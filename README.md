# EdgeSentinel

EdgeSentinel is a Linux-first C++20 prototype for simulated industrial equipment monitoring.
**M1 Linux networking is verified:** the daemon accepts bounded framed telemetry/status requests on
loopback using nonblocking sockets and level-triggered epoll. Concurrency and the independent
supervisor are introduced in M2 and M3; the current M1 threshold evaluation is synchronous and
bounded. The project never controls equipment.

The approved retained roadmap is Linux networking, bounded concurrency, independent recovery,
systems verification, ARM64/QEMU portability, and a read-only Qt/QML HMI with SIL-style tests.
DSP, ONNX/AI inference, and SIMD are deferred by ADR-0001 and are not implemented dependencies.

## Prerequisites

- Ubuntu 24.04 or another recent Linux distribution
- CMake 3.24 or newer
- Ninja
- GCC or Clang with C++20 support
- Git (CMake fetches pinned GoogleTest v1.15.2 for test builds)

No Qt or ONNX Runtime installation is needed for the core build.

## Build and test

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
bash scripts/verify.sh --phase 1
```

The verification entry point builds/tests Debug, Release, ASan+UBSan, and TSan in separate build
directories. A missing required tool or unsupported environment is reported as `BLOCKED` with a
nonzero exit status.

On WSL2, the TSan test process is launched through `setarch <machine> -R` because GCC TSan cannot
reserve its shadow-memory layout with WSL2's default ASLR. This changes only the test process memory
layout; TSan instrumentation and failure reporting remain enabled.

Run the M1 daemon after a development build:

```bash
./build/dev/edge_daemon configs/default.conf
```

Stop it with `SIGINT`/Ctrl-C or `SIGTERM`. The server listens only on `127.0.0.1` and uses a 4-byte
big-endian JSON payload length. Telemetry requests require 256 finite samples at 1024 Hz; status
requests are read-only. See `docs/PROJECT_HARNESS.md` for the exact schema and bounds.

Run the verified M1 gate with:

```bash
bash scripts/verify.sh --milestone M1
```

## Formatting

```bash
bash scripts/format.sh --check
```

The project uses `.clang-format`, `.clang-tidy`, and `.editorconfig`. Python has no third-party M0
runtime dependencies; the empty lock records that fact.

## Cross-build preset

`cmake --preset arm64` expects `aarch64-linux-gnu-g++`. Set `AARCH64_SYSROOT` when a separate
sysroot is required. Retained networking/reliability QEMU validation belongs to revised M8.

See `docs/PROJECT_HARNESS.md` for retained/deferred requirements, ADR-0001 for the approved scope,
`docs/PROGRESS.md` for actual gate state, and `docs/KNOWN_LIMITATIONS.md` for blockers.

