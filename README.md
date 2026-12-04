# EdgeSentinel

EdgeSentinel is a C++20/Linux portfolio system for simulated industrial telemetry monitoring. It
combines a bounded epoll TCP service, fixed worker pool, deterministic threshold backend,
independent watchdog supervisor, ARM64/QEMU portability, and a read-only Qt/QML HMI source tree.
It never controls equipment and makes no safety, hard-real-time, HIL, or physical-deployment claim.

## Verified scope

- Networking, framing, strict JSON, bounded buffers, partial I/O, and RAII FD ownership.
- Fair scheduling, BUSY backpressure, steady deadlines, and orphan-safe completions.
- Heartbeat supervisor with TERM/KILL escalation and capped rolling restarts.
- Pure C11 scalar FFT/IFFT, FIR, sine sampling, and SNR integrated into the daemon.
- Debug, Release, ASan+UBSan, and TSan: 35/35 tests each (140/140 total).
- Revised M5 Debug regression: 40/40; DSP ASan+UBSan and Valgrind checks pass.
- Valgrind: 31 unit tests, zero errors and zero bytes in use at exit.
- AArch64 cross-build plus QEMU networking, concurrency, and recovery scenarios.
- Seeded software simulation: 4/4 retained scenarios.
- Qt 6.4 HMI: compiled, QML-linted, rendered through WSLg, and verified for live
  NORMAL/WARNING/UNKNOWN, metrics, reconnect, and watchdog recovery.

M6–M7 ONNX/AI and SIMD remain deferred.

## Build and run

Prerequisites: Ubuntu 24.04, CMake 3.24+, Ninja, a C++20 compiler, Git, and Python 3.11+.

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
./build/dev/edge_daemon configs/default.conf
```

Run with recovery supervision:

```bash
./build/dev/edge_supervisor ./build/dev/edge_daemon configs/default.conf
bash scripts/verify.sh --milestone M10
```

ARM64 and optional HMI:

```bash
cmake --preset arm64 && cmake --build --preset arm64
cmake -S . -B build/hmi -G Ninja -DEDGESENTINEL_BUILD_HMI=ON
cmake --build build/hmi
QT_QPA_PLATFORM=xcb ./build/hmi/edge_hmi 127.0.0.1 9000
```

The protocol is 4-byte big-endian length plus UTF-8 JSON on loopback. Telemetry contains exactly
256 finite samples at 1024 Hz. See [architecture](docs/architecture.md) and
[verification evidence](evidence/2026-12-04-m5-dsp/SUMMARY.md).
