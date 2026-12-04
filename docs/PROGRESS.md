# Milestone progress

| Milestone | Requirements | Status | Checkpoint/evidence | Remaining issue |
|---|---|---|---|---|
| M0 | P1-01 | PASS | `40cb536`; `evidence/2026-12-04-m0/` | Hosted CI not observed |
| M1 | P1-02, P1-03 | PASS | `evidence/2026-12-04-m1/`; checkpoint message `checkpoint: verified M1 Linux networking` | Threshold work remains synchronous until M2 |
| M2 | P1-04, P1-05 | PASS | M4 regression evidence | No cancellation of an already-running backend call; delay is bounded by configuration |
| M3 | P1-06, P1-07 | PASS | M4 regression evidence | Supervisor policy is single-child/local-only |
| M4 | P1-08 | PASS | `evidence/2026-12-04-m4/` | WSL2 measurement only; not production or hard-real-time evidence |
| M5 | P2-01 | DEFERRED | ADR-0001 | Not in approved scope |
| M6 | P2-02 | DEFERRED | ADR-0001 | Not in approved scope |
| M7 | P2-03 | DEFERRED | ADR-0001 | Not in approved scope |
| M8 | P2-04 revised | PASS | `evidence/2026-12-04-m8/`, M10 recheck | QEMU only; no hardware claim |
| M9 | P2-05, P2-06 revised | PASS | `evidence/2026-12-04-m9-qt/` | Qt/WSLg, reconnect, watchdog, screenshots and SIL verified |
| M10 | P2-07 revised | PASS | `evidence/2026-12-04-m10/`, M9 Qt addendum | Retained core, ARM/QEMU and HMI/SIL verified |

Approved execution order: M1 → M2 → M3 → M4 → M8 → M9 → M10. See ADR-0001.
