# Requirements traceability

| Requirement | Milestone | Planned implementation/tests | Evidence/status |
|---|---|---|---|
| P1-01 bootstrap | M0 | CMake targets/presets, config parser, 9 tests, sanitizers, clean build | PASS — `evidence/2026-12-04-m0/` |
| P1-02 ownership/framing | M1 | UniqueFd; bounded FrameDecoder; fragmented/coalesced/invalid/half-close/FD cleanup tests | PASS — `evidence/2026-12-04-m1/` |
| P1-03 epoll/protocol | M1 | level-triggered reactor; bounded I/O; strict JSON; TCP, slow-reader/output-cap/reconnect/multi-client integration | PASS — `evidence/2026-12-04-m1/` |
| P1-04 bounded concurrency | M2 | priority queue, workers, eventfd completions, fairness/saturation | TODO |
| P1-05 deadlines/backpressure | M2 | steady deadlines, BUSY, per-client cap, disconnect/orphan tests | TODO |
| P1-06 supervisor | M3 | child ownership, heartbeat, stop/reap/restart policy tests | TODO |
| P1-07 degradation/recovery | M3 | structured faults, UNKNOWN semantics, crash/stall/recovery scenarios | TODO |
| P1-08 systems gate | M4 | logs/metrics, regression, sanitizers, Valgrind/GDB, load/bench evidence | TODO |
| P2-01 DSP | M5 | preserved deferred specification | DEFERRED — ADR-0001 |
| P2-02 ONNX/AI | M6 | preserved deferred specification | DEFERRED — ADR-0001 |
| P2-03 SIMD | M7 | preserved deferred specification | DEFERRED — ADR-0001 |
| P2-04 ARM64 retained | M8 | cross-build, ELF validation, QEMU telemetry/network/reliability smoke | TODO |
| P2-05 HMI retained | M9 | Qt bridge/QML state, stale/reconnect/bounds tests | TODO |
| P2-06 SIL retained | M9 | seeded nominal/warning/fault/recovery scenarios | TODO |
| P2-07 final audit | M10 | retained requirements/evidence/clean-source audit and deliverables | TODO |

Retained test IDs T01–T09, T13R–T15R are defined in `PROJECT_HARNESS.md`. No deferred test is
reported as retained PASS.
