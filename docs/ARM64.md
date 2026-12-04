# ARM64 and QEMU

The `arm64` preset uses `aarch64-linux-gnu-g++`. Daemon and supervisor build as dynamically linked
AArch64 ELF PIE executables. QEMU 8.2.2 user mode passed networking, concurrency/deadline,
child-kill, heartbeat-stall, restart-cap, and post-recovery requests.

This proves cross-compilation and functional emulation only—not physical deployment, device
integration, real-time behavior, power use, or representative ARM performance.
