# Evidence-backed CV bullets

- Built a C++20/Linux simulated telemetry service using epoll, bounded framed JSON I/O, RAII file
  descriptors, a fair worker pool, and explicit overload/deadline semantics.
- Implemented a fork/exec watchdog with reactor heartbeats, bounded TERM/KILL recovery, rolling
  restart limits, and deterministic crash/stall integration tests.
- Verified 140 Debug/Release/sanitizer tests, zero-error Valgrind coverage, and a controlled WSL2
  benchmark around 361 successful responses/s without workload errors.
- Cross-compiled for AArch64 and validated networking/concurrency/recovery under QEMU, while
  explicitly separating emulation from physical deployment claims.
