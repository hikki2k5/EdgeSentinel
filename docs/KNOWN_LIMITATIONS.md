# Known limitations

- M1 networking is implemented and verified. Threshold evaluation is intentionally synchronous in
  M1; bounded queues, worker scheduling, backpressure statuses, and deadlines begin in M2.
- The `edge_supervisor` target still has only its M0 bootstrap behavior. Independent watchdog and
  restart behavior begin in M3 and must not yet be claimed.
- M5–M7 DSP, ONNX/AI inference, and SIMD are deferred by ADR-0001 and are not dependencies of the
  retained project. No claim should imply those capabilities exist.
- GoogleTest v1.15.2 is fetched during test configuration, so first-time test builds require access
  to its upstream Git repository. The production targets themselves have no third-party dependency.
- WSL2's default ASLR conflicts with GCC 13 ThreadSanitizer shadow-memory reservation. The CMake
  harness detects WSL2 and disables ASLR only for the TSan test process via `setarch`; sanitizer
  instrumentation remains active. Native Linux does not use this launcher.
- The ARM64 preset cross-built all M0 targets and the two bootstrap executables ran under QEMU with
  the Ubuntu AArch64 sysroot. This validates only the scaffold. Revised M8 still requires retained
  telemetry/network/reliability evidence; no physical ARM deployment is claimed.
- The GitHub Actions workflow is defined, but no external hosted CI run was observed in this
  uncommitted initial repository. Equivalent Linux build and sanitizer commands passed in WSL2.
- `clang-tidy` completed with exit 0 but reported advisory style warnings, principally trailing
  return types, command-line `argv` pointer arithmetic, and GoogleTest macro complexity. These are
  not compilation or correctness failures and are not configured as errors in M0.

