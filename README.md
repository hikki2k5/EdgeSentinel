# EdgeSentinel

EdgeSentinel is a C++20/Linux portfolio system for simulated industrial telemetry monitoring. It
combines a bounded epoll TCP service, fixed worker pool, deterministic threshold backend,
independent watchdog supervisor, ARM64/QEMU portability, and a read-only Qt/QML HMI.
It never controls equipment and makes no safety, hard-real-time, HIL, or physical-deployment claim.

## Verification results

<table>
  <tr>
    <td><strong>140/140</strong><br>Automated test executions<br><sub>Debug, Release, ASan+UBSan, and TSan</sub></td>
    <td><strong>0 errors</strong><br>Valgrind<br><sub>No memory errors or leaks in the tested unit suite</sub></td>
  </tr>
  <tr>
    <td><strong>40/40</strong><br>Post-DSP regression tests<br><sub>Complete Debug suite after C11 DSP integration</sub></td>
    <td><strong>ARM64</strong><br>QEMU validation<br><sub>Networking, concurrency, and recovery scenarios</sub></td>
  </tr>
</table>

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
bash scripts/verify.sh --all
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
[verification evidence](evidence/2026-12-04-dsp/SUMMARY.md).
