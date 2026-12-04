# M10 final audit

- Debug, Release, ASan+UBSan, TSan: 35/35 each; 140/140 total PASS.
- Valgrind: 31/31 unit tests, 0 errors, all heap blocks freed.
- GDB batch breakpoint/backtrace: PASS. Formatting: PASS.
- ARM64 cross-build/ELF: PASS. QEMU network/concurrency/supervisor scenarios: PASS.
- One combined ARM SIL-wrapper attempt failed because it routed the native x86 HMI unit binary
  through QEMU; the three ARM-applicable scenarios were then run separately and passed.
- SIL: 4/4 PASS. Qt compile/render/screenshot: BLOCKED by missing Qt 6 development packages.
- Release benchmark: 360.9–361.6 success/s; p50 44.06–44.07 ms; p95 47.68–47.95 ms;
  p99 48.89–49.04 ms; 0 errors/deadlines; RSS 4408–4516 KiB.

Release decision: systems core PASS; ARM64/QEMU PASS; SIL PASS; rendered HMI BLOCKED. Overall audit
is complete with split status. M5–M7 remain deferred.
