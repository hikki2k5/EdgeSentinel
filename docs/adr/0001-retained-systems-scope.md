# ADR-0001: Retain systems engineering scope and defer DSP/AI/SIMD

- Status: Accepted
- Date: 2026-12-04

## Context

The verified M0 baseline preceded implementation of the larger original plan. The approved project
objective is now a focused C++/Linux industrial telemetry, fault-tolerance, ARM portability, and
real-time monitoring portfolio. Engineering depth and evidence are more valuable than adding
unrelated technologies.

## Decision

Retain M0–M4, reduced M8, revised M9, and M10. Defer M5 DSP, M6 ONNX/AI, and M7 SIMD. Replace model
inference in retained flows with a deterministic threshold backend. Remove deferred dependencies
from ARM, HMI, SIL, and final audit gates. Preserve deferred specifications in the harness.

Continuous advancement M1 → M2 → M3 → M4 → M8 → M9 → M10 is approved when each milestone passes
all mandatory gates and receives a local checkpoint. An unresolved mandatory blocker stops work.

## Consequences

- The core remains independently buildable without Qt/ORT and has a smaller trusted dependency set.
- ARM and HMI evidence represents retained telemetry/reliability behavior, not AI/DSP capability.
- Protocol terminology changes from inference-oriented to telemetry/health-oriented before M1, so
  no implemented network compatibility is broken.
- Future M5–M7 work requires new explicit approval and regression against the retained release.
