#!/usr/bin/env python3
"""Small deterministic telemetry source for the local HMI demonstration."""

from __future__ import annotations

import argparse
import json
import math
import socket
import struct
import sys
import time


def exchange(port: int, request: dict[str, object]) -> dict[str, object]:
    body = json.dumps(request, separators=(",", ":")).encode()
    with socket.create_connection(("127.0.0.1", port), timeout=3.0) as connection:
        connection.sendall(struct.pack("!I", len(body)) + body)
        length = struct.unpack("!I", connection.recv(4))[0]
        response = bytearray()
        while len(response) < length:
            response.extend(connection.recv(length - len(response)))
        return json.loads(response)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=9000)
    parser.add_argument("--sample", type=float)
    parser.add_argument("--interval", type=float, default=1.0)
    parser.add_argument("--count", type=int, default=0,
                        help="zero runs continuously; otherwise send this many windows")
    arguments = parser.parse_args()

    sequence = 0
    while arguments.count == 0 or sequence < arguments.count:
        sample = arguments.sample if arguments.sample is not None else (
            0.25 if (sequence // 5) % 2 == 0 else 1.25
        )
        try:
            response = exchange(arguments.port, {
                "version": 1,
                "type": "telemetry",
                "request_id": f"demo-{sequence}",
                "device_id": "pump-demo",
                "sequence": sequence,
                "sample_rate_hz": 1024,
                "samples": [
                    sample * math.sin(2.0 * math.pi * 32.0 * index / 1024.0)
                    for index in range(256)
                ],
                "priority": "normal",
            })
        except OSError as error:
            print(f"telemetry unavailable: {error}", file=sys.stderr, flush=True)
            if arguments.count != 0:
                return 1
            time.sleep(arguments.interval)
            continue
        print(f"sequence={sequence} status={response['status']} "
              f"decision={response['decision']} peak={response.get('peak')}", flush=True)
        sequence += 1
        if arguments.count == 0 or sequence < arguments.count:
            time.sleep(arguments.interval)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
