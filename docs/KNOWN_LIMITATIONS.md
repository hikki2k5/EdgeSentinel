# Known limitations

- M2 work is bounded and deadline-aware, but an already-running deterministic backend call is not
  preempted. Its configured test delay is capped at one second.
- The M3 supervisor owns one local daemon child. It is not a general service manager, distributed
  orchestrator, or safety-certified watchdog.
- M5–M7 DSP, ONNX/AI inference, and SIMD are deferred by ADR-0001 and are not dependencies of the
  retained project. No claim should imply those capabilities exist.
- GoogleTest v1.15.2 is fetched during test configuration, so first-time test builds require access
  to its upstream Git repository. The production targets themselves have no third-party dependency.
- WSL2's default ASLR conflicts with GCC 13 ThreadSanitizer shadow-memory reservation. The CMake
  harness detects WSL2 and disables ASLR only for the TSan test process via `setarch`; sanitizer
  instrumentation remains active. Native Linux does not use this launcher.
- Revised M8 validates AArch64 cross-build and QEMU user-mode behavior only. There is no physical
  ARM device, HIL, power, driver, or representative ARM performance evidence.
- Qt 6 development packages and `Qt6Config.cmake` were absent in WSL2. The optional HMI source was
  not compiled or rendered; headless smoke, GUI responsiveness, and screenshot remain BLOCKED.
- The release benchmark is a WSL2 loopback workload. It is not a production capacity guarantee.
- The GitHub Actions workflow is defined, but no external hosted CI run was observed in this
  uncommitted initial repository. Equivalent Linux build and sanitizer commands passed in WSL2.
- `clang-tidy` completed with exit 0 but reported advisory style warnings, principally trailing
  return types, command-line `argv` pointer arithmetic, and GoogleTest macro complexity. These are
  not compilation or correctness failures and are not configured as errors in M0.

