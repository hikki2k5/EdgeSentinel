#!/usr/bin/env python3
"""Deterministic software-in-the-loop orchestration for retained scenarios."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import time


SEED = 20261204


def run(name: str, command: list[str], environment: dict[str, str] | None = None) -> dict[str, object]:
    started = time.monotonic()
    result = subprocess.run(command, capture_output=True, text=True, timeout=40,
                            env=environment, check=False)
    record = {
        "scenario": name,
        "returncode": result.returncode,
        "duration_ms": round((time.monotonic() - started) * 1000, 1),
        "stdout": result.stdout.strip(),
        "stderr": result.stderr.strip(),
        "status": "PASS" if result.returncode == 0 else "FAIL",
    }
    if result.returncode != 0:
        raise RuntimeError(json.dumps(record))
    return record


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--daemon", required=True)
    parser.add_argument("--supervisor", required=True)
    parser.add_argument("--unit-tests", required=True)
    parser.add_argument("--source-dir", required=True)
    parser.add_argument("--output")
    arguments = parser.parse_args()
    source = Path(arguments.source_dir)
    python = os.environ.get("PYTHON", "python3")
    environment = dict(os.environ)
    launcher = shlex.split(environment.get("EDGESENTINEL_DAEMON_LAUNCHER", ""))

    scenarios = [
        run("nominal_warning_invalid_reconnect",
            [python, str(source / "tests/integration/network_integration.py"),
             "--daemon", arguments.daemon], environment),
        run("overload_deadline_disconnect",
            [python, str(source / "tests/integration/concurrency_integration.py"),
             "--daemon", arguments.daemon], environment),
        run("crash_watchdog_recovery",
            [python, str(source / "tests/integration/supervisor_integration.py"),
             "--supervisor", arguments.supervisor, "--daemon", arguments.daemon], environment),
        run("hmi_stale_disconnect_bounds",
            launcher + [arguments.unit_tests, "--gtest_filter=HmiStateTest.*"], environment),
    ]
    summary = {"seed": SEED, "kind": "software simulation", "scenarios": scenarios}
    serialized = json.dumps(summary, indent=2)
    if arguments.output:
        Path(arguments.output).write_text(serialized, encoding="utf-8")
    print(f"SIL seed {SEED}: {len(scenarios)}/{len(scenarios)} scenarios PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
