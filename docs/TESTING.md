# Testing and verification

- Native presets: Debug, Release, ASan+UBSan, and TSan in separate directories.
- Final result: 35/35 tests per preset; 140/140 total.
- Coverage includes framing/schema, ownership, fairness/capacity, injected deadlines, overload,
  generation safety, shutdown, supervisor recovery/restart cap, HMI stale state, and SIL.
- Valgrind 3.22.0: 31 GoogleTests, 0 errors, all heap blocks freed.
- GDB 15.1: batch breakpoint/all-thread backtrace via `scripts/gdb_check.gdb`.
- Formatting: `scripts/format.sh --check` PASS.

Full logs are under `evidence/2026-12-04-m10/`. WSL2 TSan uses `setarch -R` only for test
processes because GCC TSan cannot reserve shadow memory with WSL2's default ASLR.
