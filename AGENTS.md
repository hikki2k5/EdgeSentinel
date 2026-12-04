# AGENTS.md — EdgeSentinel engineering harness

## Authority and scope
Read `docs/PROJECT_HARNESS.md` in full, then `docs/PROGRESS.md`, `docs/TRACEABILITY.md` and relevant ADRs (create progress/traceability in M0 if absent). Only Phase 1 Systems & Infrastructure and Phase 2 Edge AI & DSP. No 4G/5G Layer 1, LLM, Java, Kafka, GPU or Kubernetes. Simulated equipment monitoring, not safety-certified/hard-real-time/HIL. No real device control. Work within this repo only.

## Workflow (one milestone per approved turn)
1. Inspect repo/git status and environment; identify requested milestone and requirement IDs. Give a concise plan and proposed tests. Do not advance to later milestones without explicit approval.
2. Implement smallest coherent change, including tests; preserve existing behavior and interfaces. Record intentional design deviations as proposed ADRs; seek approval before changing requirements.
3. Run actual build/tests and regression gates. Use `scripts/verify.sh` and CMake/CTest presets once available. Use separate ASan/UBSan and TSan builds. No weakening tests to pass. Never fabricate output, timings, screenshots or deployment.
4. Inspect diff for FD ownership, race conditions, memory bounds, queue saturation, deadline semantics, failure handling, model parity and portability as relevant. Fix findings or mark blockers.
5. Update PROGRESS and TRACEABILITY with commands, evidence, actual pass/fail/blocked status and remaining risk. Report changed files, test counts/outcomes, evidence paths and next milestone. Stop for review.

## Non-negotiable implementation rules
- RAII, one owner per resource, no detached threads, reactor owns sockets, bounded buffers/queues and explicit overload errors. Use monotonic time for deadlines. Do not call inference from the reactor or block GUI thread.
- Unknown/degraded is never falsely normal. Independent supervisor detects failure and caps restart attempts. Local-only test fault injection; no remote crash or control endpoint.
- Keep core buildable without ORT/Qt; pin dependency versions and model manifest. Scalar reference must remain valid; guard ISA dispatch and test tails. Distinguish ARM cross-build, QEMU smoke and actual physical deployment.
- Actual measurements only; state machine, failure recovery, tests and evidence matter more than feature count. Missing tools/deps = BLOCKED or explicit optional SKIP, not PASS.
- No global installs, secrets, external publication, remote push, destructive git operations or unrelated repo changes without explicit authorization.

## Completion report format
Milestone / requirement IDs; changes; commands executed and actual results; tests PASS/FAIL/BLOCKED/NOT RUN; evidence paths; limitations/risks; next milestone (not implemented yet).
