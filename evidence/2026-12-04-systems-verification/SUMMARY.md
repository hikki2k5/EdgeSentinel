# systems verification verification summary — 2026-12-04

- Debug, Release, ASan+UBSan, TSan: 32/32 tests each; 128/128 total PASS.
- Valgrind 3.22.0: 29 GoogleTests, 0 errors, 0 bytes in use at exit.
- GDB 15.1: batch breakpoint and all-thread backtrace workflow PASS.
- Release load: 16 clients, 5 s warmup, 30 s measurement, three repetitions.
- Throughput: 361.3, 361.4, 359.0 successful responses/s; zero errors/deadlines.
- p50: 44.1 ms; p95: 47.8–48.1 ms; p99: 48.9–49.8 ms.
- CPU: 8.65–9.15% of one core; RSS: 4,436–4,528 KiB; FDs: 7; queue high-water: 2.

Raw latency samples and per-run metrics are in `benchmark.json`. Full build/test output is in
`verification.log`; Valgrind and GDB output are retained beside it. Measurements are WSL2 host
results, not hard-real-time, physical-device, or production claims.
