# Requirements traceability

| Requirement | Milestone | Planned implementation/tests | Evidence/status |
|---|---|---|---|
| P1-01 bootstrap | M0 | CMake targets/presets, config parser, 9 tests, sanitizers, clean build | PASS — `evidence/2026-12-04-m0/` |
| P1-02 ownership/framing | M1 | UniqueFd; bounded FrameDecoder; fragmented/coalesced/invalid/half-close/FD cleanup tests | PASS — `evidence/2026-12-04-m1/` |
| P1-03 epoll/protocol | M1 | level-triggered reactor; bounded I/O; strict JSON; TCP, slow-reader/output-cap/reconnect/multi-client integration | PASS — `evidence/2026-12-04-m1/` |
| P1-04 bounded concurrency | M2 | bounded fair priority queue, fixed `jthread` workers, eventfd completions; unit/integration saturation tests | PASS — M4 evidence |
| P1-05 deadlines/backpressure | M2 | steady deadlines, BUSY, per-client/global caps, generation-token orphan test | PASS — M4 evidence |
| P1-06 supervisor | M3 | fork/exec ownership, reactor heartbeat, TERM/KILL, reap and capped rolling restarts | PASS — M4 evidence |
| P1-07 degradation/recovery | M3 | structured events; kill/stall/restart-cap/post-recovery tests | PASS — M4 evidence |
| P1-08 systems gate | M4 | counters; 128 preset tests; Valgrind/GDB; 3x30 s release benchmark | PASS — `evidence/2026-12-04-m4/` |
| P2-01 DSP | M5 | preserved deferred specification | DEFERRED — ADR-0001 |
| P2-02 ONNX/AI | M6 | preserved deferred specification | DEFERRED — ADR-0001 |
| P2-03 SIMD | M7 | preserved deferred specification | DEFERRED — ADR-0001 |
| P2-04 ARM64 retained | M8 | AArch64 daemon/supervisor ELF; QEMU networking/concurrency/recovery | PASS — M8/M10 evidence |
| P2-05 HMI retained | M9 | optional Qt bridge/QML; dependency-free stale/bounds tests | BLOCKED — Qt sources not compiled/rendered; Qt 6 dev packages absent |
| P2-06 SIL retained | M9 | seeded nominal/warning/fault/recovery scenarios | PASS — 4/4, seed 20261204 |
| P2-07 final audit | M10 | clean presets, sanitizers, Valgrind/GDB, ARM/QEMU, SIL, benchmark, deliverables | COMPLETE — core/ARM PASS; HMI release BLOCKED |

Retained test IDs T01–T09, T13R–T15R are defined in `PROJECT_HARNESS.md`. No deferred test is
reported as retained PASS.
