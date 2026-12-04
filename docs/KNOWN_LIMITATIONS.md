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
- ARM64 evidence before revised M8 validates only the earlier scaffold; no physical ARM deployment
  or representative ARM performance is claimed.
- The GitHub Actions workflow is defined, but no external hosted CI run was observed in this
  uncommitted initial repository. Equivalent Linux build and sanitizer commands passed in WSL2.
- `clang-tidy` completed with exit 0 but reported advisory style warnings, principally trailing
  return types, command-line `argv` pointer arithmetic, and GoogleTest macro complexity. These are
  not compilation or correctness failures and are not configured as errors in M0.

