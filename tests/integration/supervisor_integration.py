#!/usr/bin/env python3
"""M3 supervisor crash, heartbeat-stall, recovery, and restart-cap checks."""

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


TIMEOUT = 5.0


def reserve_port() -> int:
    with socket.socket() as temporary:
        temporary.bind(("127.0.0.1", 0))
        return int(temporary.getsockname()[1])


def status_frame(request_id: str) -> bytes:
    body = json.dumps({"version": 1, "type": "status", "request_id": request_id}).encode()
    return struct.pack("!I", len(body)) + body


def request_status(port: int, request_id: str) -> None:
    with socket.create_connection(("127.0.0.1", port), timeout=0.5) as connection:
        connection.sendall(status_frame(request_id))
        header = connection.recv(4)
        if len(header) != 4:
            raise OSError("short response")
        length = struct.unpack("!I", header)[0]
        body = bytearray()
        while len(body) < length:
            body.extend(connection.recv(length - len(body)))
        response = json.loads(body)
        assert response["status"] == "OK"
        assert response["request_id"] == request_id


def wait_ready(process: subprocess.Popen[str], port: int, request_id: str) -> None:
    deadline = time.monotonic() + TIMEOUT
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise AssertionError(f"supervisor exited early: {process.returncode}")
        try:
            request_status(port, request_id)
            return
        except (OSError, AssertionError, json.JSONDecodeError):
            time.sleep(0.02)
    raise AssertionError("recovered daemon was not ready before timeout")


def child_pid(supervisor_pid: int) -> int | None:
    path = Path(f"/proc/{supervisor_pid}/task/{supervisor_pid}/children")
    try:
        children = path.read_text(encoding="utf-8").split()
    except FileNotFoundError:
        return None
    return int(children[0]) if children else None


def wait_new_child(process: subprocess.Popen[str], previous: int) -> int:
    deadline = time.monotonic() + TIMEOUT
    while time.monotonic() < deadline:
        current = child_pid(process.pid)
        if current is not None and current != previous:
            return current
        if process.poll() is not None:
            raise AssertionError(f"supervisor exited while recovering: {process.returncode}")
        time.sleep(0.02)
    raise AssertionError("supervisor did not replace child")


def launch(supervisor: str, daemon: str, config: Path) -> subprocess.Popen[str]:
    launcher = shlex.split(os.environ.get("EDGESENTINEL_DAEMON_LAUNCHER", ""))
    return subprocess.Popen(
        launcher + [supervisor, daemon, str(config)],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )


def write_config(path: Path, port: int) -> None:
    path.write_text(
        "\n".join(
            [
                "bind_address=127.0.0.1",
                f"port={port}",
                "heartbeat_interval_ms=50",
                "heartbeat_timeout_ms=200",
                "shutdown_grace_ms=100",
                "max_restarts=2",
                "restart_window_ms=10000",
                "restart_backoff_ms=50",
                "",
            ]
        ),
        encoding="utf-8",
    )


def recovery_scenarios(supervisor: str, daemon: str, config: Path, port: int) -> None:
    process = launch(supervisor, daemon, config)
    try:
        wait_ready(process, port, "initial")
        first = child_pid(process.pid)
        assert first is not None
        started = time.monotonic()
        os.kill(first, signal.SIGKILL)
        second = wait_new_child(process, first)
        wait_ready(process, port, "after-kill")
        assert time.monotonic() - started < 2.0

        started = time.monotonic()
        os.kill(second, signal.SIGSTOP)
        third = wait_new_child(process, second)
        wait_ready(process, port, "after-stall")
        assert third != second
        assert time.monotonic() - started < 2.0

        process.send_signal(signal.SIGTERM)
        stdout, stderr = process.communicate(timeout=2.0)
        if process.returncode != 0:
            raise AssertionError(f"clean supervisor stop failed\n{stdout}\n{stderr}")
    finally:
        if process.poll() is None:
            process.kill()
            process.communicate(timeout=TIMEOUT)


def restart_cap_scenario(supervisor: str, daemon: str, config: Path, port: int) -> None:
    process = launch(supervisor, daemon, config)
    try:
        wait_ready(process, port, "cap-initial")
        current = child_pid(process.pid)
        assert current is not None
        for index in range(3):
            os.kill(current, signal.SIGKILL)
            if index < 2:
                current = wait_new_child(process, current)
                wait_ready(process, port, f"cap-{index}")
        stdout, stderr = process.communicate(timeout=2.0)
        if process.returncode != 3:
            raise AssertionError(f"restart cap not enforced: {process.returncode}\n{stdout}\n{stderr}")
        assert "restart_limit_reached" in stdout
    finally:
        if process.poll() is None:
            process.kill()
            process.communicate(timeout=TIMEOUT)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--supervisor", required=True)
    parser.add_argument("--daemon", required=True)
    arguments = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="edgesentinel-m3-") as directory:
        first_port = reserve_port()
        first_config = Path(directory) / "recovery.conf"
        write_config(first_config, first_port)
        recovery_scenarios(arguments.supervisor, arguments.daemon, first_config, first_port)

        second_port = reserve_port()
        second_config = Path(directory) / "restart-cap.conf"
        write_config(second_config, second_port)
        restart_cap_scenario(arguments.supervisor, arguments.daemon, second_config, second_port)
    print("M3 supervisor integration scenarios: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
