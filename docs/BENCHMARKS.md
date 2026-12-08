# Benchmarks

Final WSL2 release measurement used 16 persistent clients, 5 s warmup, 30 s measurement, and three
repetitions. Each client sends valid 256-sample telemetry and waits for its response.

| Run | Success/s | p50 | p95 | p99 | CPU (one core) | RSS | Errors/deadlines |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | 361.1 | 44.06 ms | 47.68 ms | 48.89 ms | 8.81% | 4516 KiB | 0/0 |
| 2 | 361.6 | 44.06 ms | 47.68 ms | 48.89 ms | 8.95% | 4408 KiB | 0/0 |
| 3 | 360.9 | 44.07 ms | 47.95 ms | 49.04 ms | 8.91% | 4516 KiB | 0/0 |

FD count was 7. Queue high-water was 14, 2, and 2 against capacity 256. Raw samples are in
`evidence/2026-12-04-final-verification/benchmark.json`. These are WSL2 host results, not ARM, physical-equipment,
production, or hard-real-time measurements.
