#!/usr/bin/env python3
"""M2 bounded scheduling, deadline, orphan-completion, and shutdown checks."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shlex
import signal
import socket
import struct
import subprocess
import tempfile
import time


TIMEOUT_SECONDS = 5.0


def encode(payload: dict[str, object]) -> bytes:
    body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
    return struct.pack("!I", len(body)) + body


def receive_exact(connection: socket.socket, size: int) -> bytes:
    output = bytearray()
    while len(output) < size:
        chunk = connection.recv(size - len(output))
        if not chunk:
            raise AssertionError("connection closed before complete response")
        output.extend(chunk)
    return bytes(output)


def receive(connection: socket.socket) -> dict[str, object]:
    length = struct.unpack("!I", receive_exact(connection, 4))[0]
    return json.loads(receive_exact(connection, length))


def telemetry(request_id: str, priority: str = "normal") -> dict[str, object]:
    return {
        "version": 1,
        "type": "telemetry",
        "request_id": request_id,
        "device_id": "pump-01",
        "sequence": 1,
        "sample_rate_hz": 1024,
        "samples": [0.25] * 256,
        "priority": priority,
    }


def status(request_id: str) -> dict[str, object]:
    return {"version": 1, "type": "status", "request_id": request_id}


def reserve_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as temporary:
        temporary.bind(("127.0.0.1", 0))
        return int(temporary.getsockname()[1])


def connect(port: int) -> socket.socket:
    connection = socket.create_connection(("127.0.0.1", port), timeout=TIMEOUT_SECONDS)
    connection.settimeout(TIMEOUT_SECONDS)
    return connection


def wait_until_ready(process: subprocess.Popen[str], port: int) -> None:
    deadline = time.monotonic() + TIMEOUT_SECONDS
    while time.monotonic() < deadline:
        if process.poll() is not None:
            stdout, stderr = process.communicate(timeout=1)
            raise AssertionError(
                f"daemon exited during startup: {process.returncode}\n{stdout}\n{stderr}"
            )
        try:
            with connect(port):
                return
        except OSError:
            time.sleep(0.02)
    raise AssertionError("daemon did not accept connections before timeout")


def exercise_per_client_backpressure(port: int) -> None:
    with connect(port) as connection:
        connection.sendall(b"".join(encode(telemetry(f"cap-{index}")) for index in range(4)))
        responses = {str(response["request_id"]): response for response in
                     (receive(connection) for _ in range(4))}
    statuses = [str(response["status"]) for response in responses.values()]
    assert statuses.count("BUSY") == 2, statuses
    assert statuses.count("DEADLINE_EXCEEDED") == 2, statuses
    assert all(response["decision"] == "UNKNOWN" for response in responses.values())


def exercise_global_backpressure(port: int) -> None:
    clients = [connect(port) for _ in range(4)]
    try:
        for index, client in enumerate(clients):
            client.sendall(encode(telemetry(f"global-{index}", "high" if index == 0 else "normal")))
        responses = [receive(client) for client in clients]
    finally:
        for client in clients:
            client.close()
    statuses = [str(response["status"]) for response in responses]
    assert statuses.count("BUSY") >= 1, statuses
    assert statuses.count("DEADLINE_EXCEEDED") >= 1, statuses


def exercise_orphan_and_descriptor_reuse(port: int) -> None:
    original = connect(port)
    original.sendall(encode(telemetry("orphan-1")))
    original.close()

    with connect(port) as replacement:
        replacement.sendall(encode(status("replacement-status")))
        response = receive(replacement)
        assert response["request_id"] == "replacement-status"
        assert response["status"] == "OK"
        replacement.settimeout(0.4)
        try:
            unexpected = replacement.recv(1)
        except socket.timeout:
            unexpected = b""
        assert unexpected == b"", "orphaned completion was delivered to a replacement client"


def exercise_bounded_stop(process: subprocess.Popen[str], port: int) -> None:
    clients = [connect(port) for _ in range(3)]
    try:
        for index, client in enumerate(clients):
            client.sendall(encode(telemetry(f"stop-{index}")))
        started = time.monotonic()
        process.send_signal(signal.SIGTERM)
        stdout, stderr = process.communicate(timeout=2.0)
        elapsed = time.monotonic() - started
        if process.returncode != 0:
            raise AssertionError(
                f"daemon shutdown failed: {process.returncode}\n{stdout}\n{stderr}"
            )
        assert elapsed < 2.0, elapsed
    finally:
        for client in clients:
            client.close()


def write_config(path: Path, port: int) -> None:
    path.write_text(
        "\n".join(
            [
                "bind_address=127.0.0.1",
                f"port={port}",
                "max_clients=64",
                "worker_threads=1",
                "max_frame_bytes=65536",
                "max_input_bytes=131072",
                "max_output_bytes=65536",
                "max_pending_jobs=2",
                "max_outstanding_per_client=2",
                "request_deadline_ms=50",
                "processing_delay_ms=150",
                "warning_peak=1.0",
                "",
            ]
        ),
        encoding="utf-8",
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--daemon", required=True)
    arguments = parser.parse_args()

    port = reserve_port()
    with tempfile.TemporaryDirectory(prefix="edgesentinel-m2-") as directory:
        config = Path(directory) / "test.conf"
        write_config(config, port)
        launcher = shlex.split(os.environ.get("EDGESENTINEL_DAEMON_LAUNCHER", ""))
        process = subprocess.Popen(
            launcher + [arguments.daemon, str(config)],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            wait_until_ready(process, port)
            exercise_per_client_backpressure(port)
            exercise_global_backpressure(port)
            exercise_orphan_and_descriptor_reuse(port)
            exercise_bounded_stop(process, port)
        finally:
            if process.poll() is None:
                process.kill()
                process.communicate(timeout=TIMEOUT_SECONDS)
    print("M2 concurrency integration scenarios: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
