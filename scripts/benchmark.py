#!/usr/bin/env python3
"""Controlled release-load measurement for the retained telemetry path."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import signal
import socket
import struct
import subprocess
import tempfile
import threading
import time


def reserve_port() -> int:
    with socket.socket() as temporary:
        temporary.bind(("127.0.0.1", 0))
        return int(temporary.getsockname()[1])


def encode(payload: dict[str, object]) -> bytes:
    body = json.dumps(payload, separators=(",", ":")).encode()
    return struct.pack("!I", len(body)) + body


def receive(connection: socket.socket) -> dict[str, object]:
    header = connection.recv(4)
    if len(header) != 4:
        raise OSError("short response header")
    length = struct.unpack("!I", header)[0]
    body = bytearray()
    while len(body) < length:
        chunk = connection.recv(length - len(body))
        if not chunk:
            raise OSError("short response body")
        body.extend(chunk)
    return json.loads(body)


def telemetry(request_id: str) -> bytes:
    return encode({
        "version": 1, "type": "telemetry", "request_id": request_id,
        "device_id": "bench-01", "sequence": 1, "sample_rate_hz": 1024,
        "samples": [0.25] * 256, "priority": "normal",
    })


def wait_ready(process: subprocess.Popen[str], port: int) -> None:
    deadline = time.monotonic() + 5.0
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError("daemon exited during benchmark startup")
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.02)
    raise RuntimeError("daemon startup timeout")


def percentile(values: list[float], fraction: float) -> float:
    ordered = sorted(values)
    return ordered[min(int(len(ordered) * fraction), len(ordered) - 1)] if ordered else 0.0


def cpu_ticks(pid: int) -> int:
    fields = Path(f"/proc/{pid}/stat").read_text(encoding="utf-8").split()
    return int(fields[13]) + int(fields[14])


def rss_and_fds(pid: int) -> tuple[int, int]:
    status = Path(f"/proc/{pid}/status").read_text(encoding="utf-8")
    rss = int(next(line.split()[1] for line in status.splitlines() if line.startswith("VmRSS:")))
    return rss, len(list(Path(f"/proc/{pid}/fd").iterdir()))


def run_load(port: int, clients: int, duration: float, prefix: str) -> dict[str, object]:
    stop = threading.Event()
    lock = threading.Lock()
    latencies: list[float] = []
    offered = success = errors = deadlines = 0

    def client(index: int) -> None:
        nonlocal offered, success, errors, deadlines
        local_offered = local_success = local_errors = local_deadlines = 0
        local_latencies: list[float] = []
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=2.0) as connection:
                connection.settimeout(2.0)
                sequence = 0
                while not stop.is_set():
                    started = time.perf_counter_ns()
                    connection.sendall(telemetry(f"{prefix}-{index}-{sequence}"))
                    local_offered += 1
                    response = receive(connection)
                    local_latencies.append((time.perf_counter_ns() - started) / 1000.0)
                    if response["status"] == "OK":
                        local_success += 1
                    else:
                        local_errors += 1
                        local_deadlines += response["status"] == "DEADLINE_EXCEEDED"
                    sequence += 1
        except OSError:
            local_errors += 1
        with lock:
            offered += local_offered
            success += local_success
            errors += local_errors
            deadlines += local_deadlines
            latencies.extend(local_latencies)

    threads = [threading.Thread(target=client, args=(index,)) for index in range(clients)]
    for thread in threads:
        thread.start()
    time.sleep(duration)
    stop.set()
    for thread in threads:
        thread.join(timeout=3.0)
    return {
        "offered": offered, "success": success, "errors": errors, "deadlines": deadlines,
        "latency_us": latencies,
    }


def status_snapshot(port: int) -> dict[str, object]:
    with socket.create_connection(("127.0.0.1", port), timeout=2.0) as connection:
        connection.sendall(encode({"version": 1, "type": "status", "request_id": "bench-status"}))
        return receive(connection)


def repetition(daemon: str, clients: int, warmup: float, duration: float, index: int) -> dict[str, object]:
    port = reserve_port()
    with tempfile.TemporaryDirectory(prefix="edgesentinel-bench-") as directory:
        config = Path(directory) / "bench.conf"
        config.write_text(f"bind_address=127.0.0.1\nport={port}\nrequest_deadline_ms=1000\n")
        process = subprocess.Popen([daemon, str(config)], stdout=subprocess.DEVNULL,
                                   stderr=subprocess.PIPE, text=True)
        try:
            wait_ready(process, port)
            run_load(port, clients, warmup, f"warmup-{index}")
            start_ticks = cpu_ticks(process.pid)
            started = time.monotonic()
            result = run_load(port, clients, duration, f"measure-{index}")
            elapsed = time.monotonic() - started
            end_ticks = cpu_ticks(process.pid)
            rss_kib, fd_count = rss_and_fds(process.pid)
            snapshot = status_snapshot(port)
            ticks_per_second = os.sysconf("SC_CLK_TCK")
            latencies = list(result.pop("latency_us"))
            result.update({
                "elapsed_s": elapsed,
                "throughput_per_s": int(result["success"]) / elapsed,
                "p50_us": percentile(latencies, 0.50),
                "p95_us": percentile(latencies, 0.95),
                "p99_us": percentile(latencies, 0.99),
                "cpu_percent_one_core": 100.0 * (end_ticks - start_ticks) / ticks_per_second / elapsed,
                "rss_kib": rss_kib, "fd_count": fd_count,
                "queue_high_water": snapshot["queue_high_water"],
                "daemon_expired": snapshot["expired"],
                "latency_us": latencies,
            })
            return result
        finally:
            if process.poll() is None:
                process.send_signal(signal.SIGTERM)
                process.communicate(timeout=3.0)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--daemon", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--clients", type=int, default=16)
    parser.add_argument("--warmup", type=float, default=5.0)
    parser.add_argument("--duration", type=float, default=30.0)
    parser.add_argument("--repetitions", type=int, default=3)
    arguments = parser.parse_args()
    results = [repetition(arguments.daemon, arguments.clients, arguments.warmup,
                          arguments.duration, index) for index in range(arguments.repetitions)]
    document = {"clients": arguments.clients, "warmup_s": arguments.warmup,
                "duration_s": arguments.duration, "repetitions": results}
    Path(arguments.output).write_text(json.dumps(document, indent=2), encoding="utf-8")
    for index, result in enumerate(results, 1):
        print(f"rep {index}: {result['throughput_per_s']:.1f}/s "
              f"p50={result['p50_us']:.0f}us p95={result['p95_us']:.0f}us "
              f"p99={result['p99_us']:.0f}us errors={result['errors']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
