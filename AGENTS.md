# AGENTS.md — EdgeSentinel engineering harness

## Authority and scope

Read `docs/PROJECT_HARNESS.md` in full, then `docs/PROGRESS.md`,
`docs/TRACEABILITY.md`, `docs/KNOWN_LIMITATIONS.md`, and relevant ADRs. The approved retained
sequence is M0, M1, M2, M3, M4, revised M8, revised M9, and M10. M5–M7 are deferred. No DSP/FFT,
ONNX/AI inference, SIMD, telecom Layer 1, Java, Kafka, GPU, Kubernetes, firmware, drivers, AUTOSAR,
or real equipment control. Work within this repository only.

## Workflow

The approval recorded by ADR-0001 authorizes continuous advancement in this exact order:
M1 → M2 → M3 → M4 → M8 → M9 → M10. For every milestone:

1. Inspect state and requirements; give a concise plan and proposed tests.
2. Implement the smallest coherent change with tests. Preserve interfaces unless the approved
   harness requires a change. Record deliberate deviations in an ADR.
3. Run actual builds, tests, and regression gates through WSL2 Ubuntu. Use separate ASan+UBSan and
   TSan builds. Never weaken tests or fabricate evidence.
4. Review FD ownership, races, bounds, overload, deadlines, recovery, portability, and failure
   semantics as relevant. Fix findings before advancing.
5. Update progress, traceability, limitations, and evidence; create a local Git checkpoint.
6. Advance automatically only after all mandatory gates pass. Stop and report BLOCKED if an
   environmental or technical blocker cannot be safely resolved.

## Non-negotiable implementation rules

- RAII and one owner per resource; no detached threads. The reactor owns sockets and socket writes.
- Bounded buffers, queues, registries, histories, and work per event. Overload is explicit.
- Use monotonic time for deadlines/timeouts. Do not block the GUI thread.
- Unknown/degraded is never falsely normal. The independent supervisor has bounded restarts.
- Fault injection is local and test-only; no remote crash/control endpoint.
- Core builds without Qt. Pin dependency versions and record license/provenance.
- Distinguish native, cross-build, QEMU, and physical-device evidence.
- Missing tools/dependencies are BLOCKED or explicit optional SKIP, never PASS.
- No global installs, secrets, external publication, remote push, destructive Git operations, or
  unrelated repository changes without explicit authorization.

## Completion report format

Milestone and requirement IDs; changes; commands and actual results; tests
PASS/FAIL/BLOCKED/NOT RUN; evidence; limitations/risks; Git checkpoint; next milestone.
