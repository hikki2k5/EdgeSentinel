#!/usr/bin/env python3
"""M1 loopback integration checks using only the Python standard library."""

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


def encode(payload: dict[str, object] | str) -> bytes:
    body = payload if isinstance(payload, str) else json.dumps(payload, separators=(",", ":"))
    encoded = body.encode("utf-8")
    return struct.pack("!I", len(encoded)) + encoded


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
    if length == 0 or length > 65536:
        raise AssertionError(f"invalid response length: {length}")
    return json.loads(receive_exact(connection, length))


def telemetry(request_id: str, sample: float = 0.25) -> dict[str, object]:
    return {
        "version": 1,
        "type": "telemetry",
        "request_id": request_id,
        "device_id": "pump-01",
        "sequence": 42,
        "sample_rate_hz": 1024,
        "samples": [sample] * 256,
        "priority": "normal",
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


def wait_for_close(connection: socket.socket) -> None:
    deadline = time.monotonic() + TIMEOUT_SECONDS
    while time.monotonic() < deadline:
        try:
            if connection.recv(1) == b"":
                return
        except (ConnectionResetError, BrokenPipeError):
            return
        except socket.timeout:
            continue
    raise AssertionError("server did not close invalid framed connection")


def exercise_protocol(port: int) -> None:
    with connect(port) as connection:
        connection.sendall(encode(telemetry("normal-1")))
        response = receive(connection)
        assert response["status"] == "OK"
        assert response["decision"] == "NORMAL"
        assert response["request_id"] == "normal-1"

        connection.sendall(encode(telemetry("warning-1", 1.25)))
        response = receive(connection)
        assert response["decision"] == "WARNING"
        assert float(response["peak"]) == 1.25

        framed = encode(telemetry("fragmented-1"))
        connection.sendall(framed[:1])
        connection.sendall(framed[1:3])
        connection.sendall(framed[3:19])
        connection.sendall(framed[19:])
        assert receive(connection)["request_id"] == "fragmented-1"

        half_closed = connect(port)
        try:
            half_closed.sendall(encode(status("half-close-1")))
            half_closed.shutdown(socket.SHUT_WR)
            assert receive(half_closed)["request_id"] == "half-close-1"
            wait_for_close(half_closed)
        finally:
            half_closed.close()

        connection.sendall(encode(status("status-1")) + encode(telemetry("coalesced-1")))
        assert receive(connection)["request_id"] == "status-1"
        assert receive(connection)["request_id"] == "coalesced-1"

        connection.sendall(encode(status("duplicate-1")) + encode(status("duplicate-1")))
        assert receive(connection)["status"] == "OK"
        duplicate = receive(connection)
        assert duplicate["status"] == "INVALID_REQUEST"
        assert duplicate["decision"] == "UNKNOWN"

        connection.sendall(encode("{not-json"))
        response = receive(connection)
        assert response["status"] == "INVALID_REQUEST"
        assert response["decision"] == "UNKNOWN"
        assert response["score"] is None


def exercise_invalid_framing(port: int) -> None:
    with connect(port) as connection:
        connection.sendall(struct.pack("!I", 0))
        wait_for_close(connection)
    with connect(port) as connection:
        connection.sendall(struct.pack("!I", 65537))
        wait_for_close(connection)
    with connect(port) as connection:
        connection.sendall(encode(status("after-invalid")))
        assert receive(connection)["status"] == "OK"


def exercise_multiple_and_slow_clients(port: int) -> None:
    clients = [connect(port) for _ in range(16)]
    try:
        for index, client in enumerate(clients):
            client.sendall(encode(status(f"client-{index}")))
        for index, client in enumerate(clients):
            assert receive(client)["request_id"] == f"client-{index}"
    finally:
        for client in clients:
            client.close()

    with connect(port) as slow_reader:
        combined = b"".join(encode(status(f"slow-{index}")) for index in range(8))
        slow_reader.sendall(combined)
        time.sleep(0.05)
        for index in range(8):
            assert receive(slow_reader)["request_id"] == f"slow-{index}"


def exercise_output_bound(port: int) -> None:
    with connect(port) as connection:
        connection.sendall(b"".join(encode(status(f"bounded-{index}")) for index in range(100)))
        wait_for_close(connection)
    with connect(port) as connection:
        connection.sendall(encode(status("after-output-bound")))
        assert receive(connection)["status"] == "OK"


def exercise_fd_cleanup(process: subprocess.Popen[str], port: int) -> None:
    fd_directory = Path(f"/proc/{process.pid}/fd")
    baseline = len(list(fd_directory.iterdir()))
    for _ in range(64):
        with connect(port):
            pass
    deadline = time.monotonic() + TIMEOUT_SECONDS
    while time.monotonic() < deadline:
        if len(list(fd_directory.iterdir())) <= baseline:
            return
        time.sleep(0.02)
    current = len(list(fd_directory.iterdir()))
    raise AssertionError(f"descriptor count did not return to baseline: {baseline} -> {current}")


def write_config(path: Path, port: int) -> None:
    path.write_text(
        "\n".join(
            [
                "bind_address=127.0.0.1",
                f"port={port}",
                "max_clients=128",
                "worker_threads=4",
                "max_frame_bytes=65536",
                "max_input_bytes=131072",
                "max_output_bytes=32768",
                "max_pending_jobs=256",
                "max_outstanding_per_client=8",
                "request_deadline_ms=100",
                "processing_delay_ms=0",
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
    with tempfile.TemporaryDirectory(prefix="edgesentinel-m1-") as directory:
        config = Path(directory) / "test.conf"
        write_config(config, port)
        launcher = shlex.split(os.environ.get("EDGESENTINEL_DAEMON_LAUNCHER", ""))
        command = launcher + [arguments.daemon, str(config)]
        process = subprocess.Popen(
            command,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            wait_until_ready(process, port)
            exercise_protocol(port)
            exercise_invalid_framing(port)
            exercise_multiple_and_slow_clients(port)
            exercise_output_bound(port)
            exercise_fd_cleanup(process, port)
            process.send_signal(signal.SIGTERM)
            stdout, stderr = process.communicate(timeout=TIMEOUT_SECONDS)
            if process.returncode != 0:
                raise AssertionError(
                    f"daemon shutdown failed: {process.returncode}\n{stdout}\n{stderr}"
                )
        finally:
            if process.poll() is None:
                process.kill()
                process.communicate(timeout=TIMEOUT_SECONDS)
    print("M1 network integration scenarios: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
