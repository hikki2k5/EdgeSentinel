# EdgeSentinel

EdgeSentinel is a Linux-first C++20 prototype for simulated industrial equipment monitoring.
The repository is currently at **Milestone M0 only**: build/test infrastructure and a validated
bootstrap configuration. It does not yet open sockets, supervise processes, perform inference, or
control equipment.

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

Run the M0 bootstrap executables after a development build:

```bash
./build/dev/edge_daemon configs/default.conf
./build/dev/edge_supervisor configs/default.conf
```

These commands validate configuration and print M0 bootstrap state only. M1 networking and M3
supervisor behavior are intentionally not implemented.

## Formatting

```bash
bash scripts/format.sh --check
```

The project uses `.clang-format`, `.clang-tidy`, and `.editorconfig`. Python has no third-party M0
runtime dependencies; the empty lock records that fact.

## Cross-build preset

`cmake --preset arm64` expects `aarch64-linux-gnu-g++`. Set `AARCH64_SYSROOT` when a separate
sysroot is required. Execution/QEMU validation belongs to M8 and is not claimed by M0.

See `docs/PROJECT_HARNESS.md` for retained/deferred requirements, ADR-0001 for the approved scope,
`docs/PROGRESS.md` for actual gate state, and `docs/KNOWN_LIMITATIONS.md` for blockers.

