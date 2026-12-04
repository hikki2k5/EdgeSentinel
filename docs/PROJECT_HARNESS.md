# EdgeSentinel — Systems & Edge AI Engineering Harness

**Version:** 1.0 | **Status:** implementation specification, not completed software | **Target:** Linux C/C++ systems, infrastructure, edge inference and reliability engineering

## 1. Mission, scope and engineering principles

Build a standalone industrial equipment monitoring prototype that ingests simulated vibration signals over TCP, processes them in a bounded concurrent C++ Linux service, detects anomalies using DSP and a small ONNX model, and displays equipment/service health through a Qt/QML HMI. The primary engineering challenge is dependable, measurable processing under load and failure, not achieving the highest model accuracy or collecting fashionable technologies. The repository must be separate from the existing financial risk platform.

**Phase 1 — Systems & Infrastructure (primary, roughly 60% of core effort):** C/C++, Linux/POSIX, TCP/IP sockets, epoll, multithreading, memory ownership, bounded queues, deadlines, watchdog/recovery, fault tolerance, CMake, GoogleTest, GDB, Valgrind and reproducible benchmarks.

**Phase 2 — Edge AI & DSP (remaining roughly 40% of core effort):** ONNX Runtime CPU inference, Python model export, FFT/filtering, SIMD AVX2/NEON, ARM64 cross-compilation, Qt/QML HMI, software-in-the-loop (SIL-style) testing. The 60/40 split reallocates the omitted third phase from the previous plan; it is a planning heuristic, not a schedule commitment.

**Explicitly out of scope:** 4G/5G/6G Layer 1, OFDM/MIMO, MATLAB telecom simulation, firmware/RTOS, device drivers, actual industrial actuation, Java/Spring, Kafka/Spark/Airflow, LLM/RAG/MCP, GPU/CUDA and Kubernetes. Do not add cloud services or a database merely to increase the stack. A simple Docker build is optional after native Linux works. The project is a simulated monitoring system, not a safety-certified, hard-real-time, production industrial or aviation system. Do not claim HIL without physical hardware.

**Target users:** an operator watching sensor health and an engineer running repeatable load/failure tests. Equipment is fictional; all sensor data is generated locally. The HMI is read-only. No controls for real machinery, industrial credentials, external endpoints or production data.

**Language and tool decisions:** Linux x86-64 first, Ubuntu 24.04 LTS as reference environment; C++20 for core, POSIX APIs for OS/network interaction, a small C11 scalar DSP kernel with a C++ RAII wrapper if useful in Phase 2. GCC or Clang, CMake >=3.24, Ninja, CTest, GoogleTest, Python 3.11/3.12 with a pinned environment, Qt 6 Quick/QML, ONNX Runtime CPU. Use a pinned, compatible version of each dependency and record actual versions/checksums; do not guess installed versions. Avoid heavy frameworks in the reactor and concurrency path. Qt and ORT must be optional build components so core builds/tests without them. Implement minimal code first, then optimize against measured bottlenecks.

**Target job evidence:** Systems SWE: event loop, socket correctness, ownership and concurrency; Infrastructure/ML Systems: bounded workloads, observability, failure recovery and serving performance; Embedded Linux/Edge AI: native ARM64 build, portable kernels and resource usage; Mission-critical-style software: explicit failure modes, deadline accounting, read-only HMI and SIL evidence. These are transferable skills, not claims of professional experience or eligibility for a specific job.

## 2. Architecture and data contract

```text
Python sensor simulator / replay / load generator
                 | TCP, framed requests on loopback
                 v
         edge-daemon (C++20)
  epoll reactor -> validate -> bounded priority queue
                                   |
                           worker thread pool
                                   |
             Phase 1: deterministic threshold baseline
             Phase 2: DSP -> ONNX CPU inference
                                   |
        completion queue + eventfd -> reactor -> response
                                   |
             in-memory bounded health/metric snapshot
                                   |
             read-only status queries <- Qt/QML HMI

   edge-supervisor (separate process) -> child daemon
      heartbeat pipe + monotonic timeout + restart policy
   Python SIL runner -> simulator + daemon + supervisor
```

**Process boundaries:** the daemon owns network descriptors, worker threads and health state; the simulator produces data and measures client-side latency; the supervisor is independent of the daemon's reactor/worker pool; the HMI connects as a read-only client, never as a worker. Keep components independently testable. The core is a reusable library plus small executable entry points. Do not call Qt from core or expose ORT objects through the network layer.

**Default configuration (initial design, change only with recorded rationale):** bind 127.0.0.1:9000; 128 simultaneous clients; max frame 64 KiB (payload bytes); max pending jobs 256 globally; max buffered input/output 128 KiB each per client; max 8 outstanding requests per client; 4 worker threads (configurable); per-request deadline 100 ms after full validated frame is admitted; idle connection timeout 30 s; graceful drain 2 s; heartbeat interval 500 ms, timeout 2 s; restart backoff 0.5/1/2/4 s up to 8 s; at most 5 restarts in a rolling 60 s. Defaults are not measured capacity guarantees. Reject invalid configuration on start; do not allow unbounded memory. Use steady/monotonic clocks for local deadlines and timeouts; wall-clock UTC only for human-readable logs.

**Wire protocol v1:** TCP byte stream; each message is a 4-byte unsigned big-endian payload length followed by that many UTF-8 JSON bytes. Zero and oversized lengths are invalid; close connection on invalid framing. Support partial headers, partial bodies, coalesced frames, short writes and EOF. Use an established JSON parser with pinned dependency. Schema validation precedes job admission; reject unknown message types and invalid/non-finite numbers. Use request IDs for response correlation; replies may arrive out of order. Connection IDs include a generation/token so a late completion cannot reach a recycled file descriptor. No arbitrary remote commands, paths, model URLs or code execution.

Example request (the sample array is abbreviated here only):
```json
{"version":1,"type":"infer","request_id":"r-001","device_id":"pump-01","sequence":42,"sample_rate_hz":1024,"samples":[0.01,0.02,0.03],"priority":"normal"}
```
Actual v1 inference requests require exactly 256 finite numeric samples, sample rate 1024 Hz, device ID 1–64 safe ASCII characters, request ID 1–64 safe ASCII characters, unsigned sequence and priority normal/high. The simulator may set high priority for demonstration; not a security boundary. Duplicate outstanding request IDs on one connection are rejected. No durable deduplication or exactly-once guarantee across reconnect/restart. Request IDs are client-generated, scoped to the connection while in flight.

Example response:
```json
{"version":1,"type":"result","request_id":"r-001","status":"OK","decision":"NORMAL","score":0.12,"model_version":"baseline-v1","processing_ms":1.8}
```
Statuses: OK, INVALID_REQUEST, BUSY, DEADLINE_EXCEEDED, UNAVAILABLE, INTERNAL_ERROR. On failure decision is UNKNOWN and score null; do not fabricate a valid score. Correlate invalid requests when ID can be safely parsed. Use `type: status` with request_id to retrieve snapshot: daemon state, model readiness, queue depth/capacity, counts by outcome, per-device latest status/score, uptime and restart information when known. Cap the device registry (e.g. 128 entries with documented eviction) and snapshot size; no unbounded log/history in RAM. HMI uses the same framed protocol and polls at 5 Hz.

**State semantics:** STARTING -> READY -> DEGRADED -> STOPPING; supervisor additionally reports RESTARTING or FAILED when applicable. READY means required resources loaded; DEGRADED means processing may reject or return UNKNOWN, not silently NORMAL. A disconnected HMI must show STALE/DISCONNECTED instead of an old green health state. After reconnect it replaces snapshot; never assume lost in-flight jobs succeeded.

## 3. Repository and harness contract

```text
edge-sentinel/
  AGENTS.md                     # compact execution rules and source of truth
  README.md                     # build/run/demo/reproduce
  docs/PROJECT_HARNESS.md        # this specification
  docs/architecture.md           # diagrams, ownership, protocol, state machines
  docs/adr/                      # small architecture decision records
  docs/PROGRESS.md               # milestone state, checks, next step
  docs/TRACEABILITY.md           # requirement -> test -> evidence
  docs/BENCHMARKS.md              # methods + links to measured runs
  docs/KNOWN_LIMITATIONS.md       # honest limitations and blocked checks
  CMakeLists.txt
  CMakePresets.json
  cmake/toolchains/aarch64-linux.cmake
  include/edgesentinel/          # public core headers
  src/core/                      # protocol, config, queue, metrics, lifecycle
  src/net/                       # epoll reactor, connection, framing
  src/dsp/                       # scalar/filter/FFT/SIMD (Phase 2)
  src/inference/                 # baseline and ORT adapter
  apps/daemon/                   # main program
  apps/supervisor/               # process lifecycle and heartbeat
  apps/hmi/                      # Qt C++ bridge and QML
  python/simulator/              # signal generation, client and replay
  python/model/                  # training/export/manifest (Phase 2)
  tests/unit/                    # GoogleTest
  tests/integration/             # Python harness, TCP, restart, load
  tests/sil/                     # seeded scenarios, expected outcomes
  tests/fixtures/                # tiny golden vectors and protocol samples
  configs/                       # default and test profiles
  scripts/                       # build, verify, demo, bench, arm smoke
  models/                        # manifest and reproducible artifact instructions
  evidence/                      # dated reports/raw CSV/JSON (no huge binaries)
  .github/workflows/ci.yml
```

**Authority:** PROJECT_HARNESS is the requirements baseline; AGENTS.md is the coding-agent workflow. ADRs record deliberate deviations, never silently weaken acceptance. PROGRESS.md has one row per milestone with TODO/IN_PROGRESS/PASS/BLOCKED, commit or diff reference, commands actually executed, outcomes and unresolved issues. TRACEABILITY maps each requirement ID to tests and evidence paths. Do not commit secrets, build products, huge datasets or downloaded toolchains. Pin dependencies via explicit versions/lockfiles and verify third-party licenses; model provenance and reproducibility are required.

**API seams (illustrative names, not mandated exact implementation):** `UniqueFd` (move-only RAII), `FrameDecoder`, `Connection`, `Reactor`, `BoundedPriorityQueue<Job>`, `WorkerPool`, `CompletionQueue`, `IMonitoringBackend::evaluate(Window)`, `BaselineBackend`, `OrtBackend`, `HealthRegistry`, `MetricsSnapshot`, `SupervisorPolicy`. Prefer dependency injection of clock and backend for deterministic tests. One clear owner for each FD, buffer, thread and session. Use `std::jthread`/stop_token where suitable, scoped locking, condition-variable predicates and atomics for simple counters. Never detach threads; no holding queue locks while doing inference or network I/O. Use fixed-size arrays for windows and explicit buffer caps.

**Verification contract:** `scripts/verify.sh` is the single entry point for supported required checks; fails nonzero for required failure and reports explicit SKIP/BLOCKED for optional/unavailable environments. Presets `dev`, `release`, `asan`, `tsan`, `edge` and `arm64` must document flags. ASan/UBSan and TSan are separate builds. The first milestone must establish a runnable baseline, then every phase adds tests before claiming completion. Example commands below are the target CLI to implement; they are not commands executed when writing this document.

```bash
cmake --preset dev && cmake --build --preset dev
ctest --preset dev --output-on-failure
./scripts/verify.sh --phase 1
./scripts/verify.sh --phase 2
./scripts/demo.sh --scenario nominal
./scripts/bench.sh --profile release --clients 16 --seconds 30
./scripts/arm_smoke.sh
```

## 4. Phase 1 — Systems core requirements and milestones

### M0 — Bootstrap and test harness (P1-01)

Create project skeleton, CMake targets `edge_core`, `edge_daemon`, `edge_supervisor`, GoogleTest target, CTest presets, formatting/lint configuration, Python dependency lock, scripts and CI. Core must configure/build without ORT/Qt. Add a minimal config parser and deterministic test fixtures. CI starts with Linux build and unit tests. Record compiler/OS/CMake versions in evidence. Acceptance: clean clone can follow README to build and run tests; no placeholders marked as PASS.

### M1 — Protocol, POSIX networking and ownership (P1-02, P1-03)

Implement move-only RAII for descriptors. Create nonblocking TCP listener, `accept4` or equivalent, epoll level-triggered reactor (start level-triggered for correctness), buffered frame decoder and per-client output buffer. Use `EPOLLOUT` only when data pending. Handle EINTR, EAGAIN/EWOULDBLOCK, HUP/RDHUP, EPIPE and SIGPIPE safely. Remove registrations/close descriptors exactly once. Handle partial reads/writes and multiple messages; bounded read work per event prevents one peer monopolizing reactor. Reactor never performs model inference. Implement a deterministic baseline echo/status and threshold calculation, with validation and client limits. If experimenting with edge-triggered mode later, drain to EAGAIN and verify fairness. Acceptance: unit tests for framing and parser; integration tests for split/coalesced frames, malformed/oversized input, reconnect and many clients; no daemon crash or descriptor leak.

### M2 — Concurrency, backpressure and deadlines (P1-04, P1-05)

Add bounded work queue with high/normal priority and starvation protection (e.g. at most 4 consecutive high jobs when normal jobs wait). Reactor validates and submits without blocking; worker consumes, evaluates and sends result via completion queue, wakes reactor with eventfd. Completion queue is bounded by global in-flight accounting (e.g. accepted outstanding jobs <= queue cap + active workers; release accounting exactly once at terminal completion). Reactor is the only socket writer. Worker results carry stable connection token and request ID; drop orphaned completions safely. At overload, return BUSY promptly or close a slow client if output cap is exceeded; account for every accepted job in internal metrics, and never silently discard successful-looking data. Deadline checks at admission/dispatch/completion; expired queued work skips computation, running tasks cannot generally be force-cancelled safely; late results become DEADLINE_EXCEEDED. Use steady_clock. Bounded shutdown closes admission, drains up to configured budget, signals workers; supervisor can terminate hung process after grace period. Acceptance: deterministic queue/fairness tests, forced saturation, deadline with injected slow backend, concurrent disconnects, sanitizer stress, no unexplained outcome counts.

### M3 — Fault tolerance, supervisor and health (P1-06, P1-07)

Implement separate supervisor process to launch/reap child, receive heartbeat through an inherited pipe, monitor progress and process state, and restart with bounded backoff. Heartbeat must come from useful reactor progress (not a standalone thread that reports health despite a stuck reactor). Track worker progress separately: if all workers are stuck or required processing is unhealthy beyond a documented threshold, mark DEGRADED and have supervisor recycle daemon when policy requires. Startup grace is configurable. Distinguish expected shutdown from crash, use SIGTERM then SIGKILL only after grace for the owned child, reap child and prevent restart storms. Supervisor logs restart reason and count; expose count to snapshot via startup metadata or explicitly mark it unknown. No shell command execution from network messages. Implement failure paths: missing backend, exceptions, timeouts, disconnection, worker stall, queue saturation and child crash. Fail closed to UNKNOWN/UNAVAILABLE. Acceptance: process-kill and heartbeat-stall scenarios, restart-cap test, clean stop, new requests work after recovery, no misleading old success; keep logs with measured recovery duration.

### M4 — Phase 1 release gate (P1-08)

Add structured logs (timestamp, level, event, request/connection ID where useful), counters for received/invalid/accepted/completed/error/busy/expired/orphaned, queue high-water mark, worker status, and latency metrics. Bound/log sample repetitive errors; never log full sample arrays by default. Report process CPU, RSS and FD count from external harness (Linux /proc or documented tool). Benchmark release build with controlled inputs. Run GoogleTest, integration suite, ASan+UBSan, TSan (separate), Valgrind on representative unsanitized debug tests, demonstrate GDB stack trace on intentional test failure. Fix real races/leaks; do not suppress reports without explanation. Add README demo and architecture notes. Gate: core mandatory tests pass, zero unexplained sanitizer findings, bounded queues, verified supervisor recovery, evidence saved. Phase 2 cannot start until this gate is reviewed; missing tooling is BLOCKED, not PASS.

## 5. Phase 2 — Edge AI, DSP and portable deployment

### M5 — Signal pipeline and golden reference (P2-01)

Python simulator generates deterministic 256-point windows at 1024 Hz with seeded healthy sine components + Gaussian noise and synthetic anomalies (extra harmonic, amplitude spike, intermittent impulse, noise burst). Nominal windows represent 250 ms of signal; overlapping windows optional only if documented. Send windows from a real-time-paced mode and a separate unpaced load mode. Do not confuse window duration with processing latency. Split generated datasets by device/session/seed, not random overlapping windows; document synthetic limitations. Feature pipeline: DC removal, configurable low-pass FIR (e.g. 31 taps with documented cutoff), Hann window, rFFT magnitude, RMS, peak-to-peak, dominant frequency and spectral band energy. Fix order, normalization, edge handling, numerical precision and units in a versioned feature spec. Python NumPy reference and C++ scalar path must match on golden fixtures (use documented absolute/relative tolerances, e.g. 1e-5/1e-4 for features after FP32 conversion). Prefer a vetted FFT library with pinned license/version or a simple educational radix-2 implementation validated against reference; do not claim library internals as own work. Acceptance: impulse, DC, pure tone, zero/noise, invalid input, golden features; deterministic seeds reproduce data.

### M6 — ONNX inference and model correctness (P2-02)

Train a small CPU-friendly classifier (e.g. logistic regression or small MLP) on extracted features using Python; choose one and document why. Export ONNX with pinned exporter/opset, manifest containing SHA-256, input names/shapes/types, exact feature version/order, output semantics, threshold, training seed and package versions. Store a tiny model if license/size appropriate or reproducible export script. Validate held-out synthetic sessions with precision/recall/F1 and confusion matrix; no real equipment accuracy claim. C++ `OrtBackend` loads session once, validates model IO/manifest at startup, runs typed tensors and maps probability to NORMAL/ANOMALY. Explicitly configure intra/inter-op threads to avoid oversubscription with worker pool. Share only thread-safe ORT objects; verify concurrent calls or use documented per-worker sessions. Model unavailable/corrupt/mismatch => unhealthy and UNKNOWN; no silent replacement with healthy baseline. Python-versus-C++ inference agreement on golden feature vectors (e.g. abs probability diff <=1e-4, label agreement except documented threshold boundary). Test malformed models, shape mismatch, concurrency and repeated runs. Optional quantization only after FP32 parity: choose supported INT8 path; report accuracy and latency change, do not promise speedup or force unsupported operators. Acceptance: reproducible export, manifest and model tests plus full Phase 1 regression.

### M7 — SIMD and profiling (P2-03)

Optimize one meaningful kernel (FIR dot product, RMS or window multiplication), not the entire application. Implement scalar reference plus x86 AVX2 and ARM NEON variants using intrinsics in separate translation units with per-target flags. Runtime dispatch: check supported CPU/OS features before AVX2 (e.g. compiler builtin); NEON path only on supported AArch64 target; scalar always available. Do not compile whole binary with unconditional `-mavx2`. Handle tails and unaligned inputs safely. Compare optimized kernels against scalar with tolerance for floating-point reordering, including random lengths, lengths shorter than vector width, NaN rejection upstream and non-multiple tails. Provide forced scalar/SIMD modes for tests, reject unsupported forced SIMD cleanly. Microbenchmark with warmed caches, multiple input sizes, stable compiler flags, no dead-code elimination, repeated trials; report median and variability, even if slower. Profile daemon separately using Linux perf where allowed; if unavailable report blocked and use supported alternative. Acceptance: numerical parity, supported dispatch and reproducible benchmark artifacts. Never invent acceleration numbers.

### M8 — ARM64 cross-compilation (P2-04)

Provide `aarch64-linux.cmake` with compiler, sysroot and target dependency discovery; build core with CMake preset on x86-64 host using a pinned AArch64 toolchain. Avoid linking host x86 binaries into ARM build. Verify executable architecture (`file`/`readelf`), then run smoke tests using QEMU user-mode with correct target sysroot or real ARM Linux if available. Build and test NEON path on target; attempt ORT ARM64 integration with matching prebuilt/source artifact and license. If ORT or Qt ARM libraries unavailable, report core ARM gate separately and mark full ARM inference/HMI as BLOCKED; do not imply all modules were tested. QEMU verifies functional behavior, not representative latency, power or hardware performance. Real hardware optional: Raspberry Pi-class ARM64 Linux device, record device/OS/thermal conditions if used. Acceptance: ARM core build plus executable smoke and NEON parity, or explicit blocker with exact error. No claim of actual device deployment without evidence.

### M9 — Qt/QML HMI and SIL integration (P2-05, P2-06)

Qt 6 QML GUI with C++ QObject bridge for status messages; network work asynchronous or on appropriate worker thread; UI updates through queued signals on GUI thread. Read-only views: connection banner, overall health, per-device NORMAL/ANOMALY/UNKNOWN, latest score/sequence, queue pressure, rolling latency and event log. Poll every 200 ms, cap chart samples (e.g. 300 points) and log rows; stale after 2 s no snapshot, retry with bounded backoff. Show degraded/error states visibly; reconnect replaces stale state. No industrial control. Test bridge decoding and stale/reconnect transitions; QML headless smoke where supported, manual visual inspection and real screenshot evidence. SIL runner launches simulator, daemon, supervisor, optionally HMI; runs nominal/anomaly, disconnect, malformed frame, overload, slow backend, crash/restart, missing/corrupt model, stale UI scenarios. Seeded inputs and independent expected outcomes (not simply same implementation as oracle). Save scenario JSON, timestamps, logs and result summary. Explicitly call this SIL-style software simulation; HIL and certified real-time out of scope. Acceptance: end-to-end tests prove failure states and recovery, GUI remains responsive and stale state visible; manual screenshot plus automated checks where feasible.

### M10 — Phase 2 final release gate (P2-07)

Run all Phase 1 and Phase 2 tests, optional component builds, release benchmark and ARM smoke. Include model metrics and parity, scalar vs SIMD, baseline vs ORT and recovery evidence. Deliver reproducible README, architecture/protocol docs, tradeoffs/ADRs, known limitations, screenshot(s) and short demo script. No test evidence fabricated; report environment failures verbatim with reproduction instructions. Core, inference and GUI readiness are distinct gates. Do not call release complete when required checks are blocked. A portfolio-ready core may be tagged separately with its actual scope.

## 6. Test matrix and acceptance harness

| ID | Test stimulus | Expected observable outcome |
|---|---|---|
| T01 | Valid and fragmented/coalesced frame | Correct parse, one response per accepted request |
| T02 | Zero/oversize length, invalid JSON/schema, non-finite data | Safe rejection/close; daemon stays alive |
| T03 | Short writes, slow reader, disconnect/reused FD | Bounded output; no misdelivered response or crash |
| T04 | 1/16/64 clients and queue saturation | BUSY under overload, bounded queue, no deadlock |
| T05 | High + normal jobs, injected slow backend | Fair dispatch; expired jobs produce explicit deadline status |
| T06 | Stop during load | Stop accepting, bounded drain, clean exit or supervisor escalation |
| T07 | Kill child / stall reactor | Supervisor detects failure, restarts, reconnect works |
| T08 | Repeat crash > restart budget | Supervisor stops restart storm, reports FAILED |
| T09 | Repeated connect/disconnect + sanitizer runs | No unexplained leaks, races, UB or FD growth |
| T10 | DSP golden fixtures + edge cases | Scalar features meet documented numerical tolerances |
| T11 | Valid/corrupt model, mismatched input | Correct parity; unhealthy/UNKNOWN on invalid artifact |
| T12 | Scalar vs AVX2/NEON, vector tails | Parity; unsupported ISA never executed |
| T13 | ARM cross-build + QEMU/real target | Correct architecture and functional smoke evidence |
| T14 | HMI disconnect/reconnect and stale timer | Stale visible, no false healthy status, bounded UI state |
| T15 | Seeded SIL healthy/fault/anomaly scenarios | Expected state/outcome trace and reproducible report |

**Harness details:** unit tests should not rely on sleeps for correctness; use injected clocks, latches and barriers. Integration tests may use real process/socket operations but use bounded polling with timeout and guaranteed cleanup in finally/traps. Bind ephemeral test ports where feasible and record chosen port. Fault injection is test-only/local, through injected backend or controlled process fixture; never expose public crash commands. Use deterministic seeds and independent reference outputs. Add negative and regression tests for each fixed bug; no deleting/weakening tests to make CI green. Use distinct failure/skip/pass counts. Tests needing Qt/ORT/ARM must not silently pass when unavailable. CI matrix: core debug/release, ASan/UBSan, TSan if supported, Python tests, optional ORT/Qt, ARM compile/smoke if toolchain available. All required jobs use nonzero exit on failure; optional limitations clearly visible.

**Metrics and initial engineering targets (not achieved claims):** no unexplained crashes/data misdelivery; queue <= configured cap; bounded per-client memory; nominal workload of 16 clients x 4 windows/s for 30 s, p95 end-to-end <100 ms target on declared reference host, no BUSY in nominal run if target hardware can sustain it; under overload preserve correctness rather than throughput. Recovery target <=5 s from a single injected failure on reference host (including supervisor detection and startup), configurable; report actual duration even if target missed. Report deadline miss ratio and reason counts separately; 100 ms internal deadline starts after admission, client latency includes network and admission. No hard-real-time claim. Sustained memory test 5 min or more, compare post-warmup RSS/FD trend; explain caching and any growth rather than arbitrary no-growth assertion.

**Benchmark method:** release build, host/CPU/RAM/OS/compiler/build flags/ORT version, thread counts, model checksum, input seed, clients, offered rate and sample counts. Warmup 5 s, measure 30 s or more, at least 3 repetitions. Record successful throughput, offered requests/s, p50/p95/p99, error and deadline counts, CPU/RSS, queue max, recovery time. Use identical payloads and settings when comparing scalar vs SIMD or baseline vs ORT; baseline and model may perform different work, so do not present comparison as equivalent model speedup. For a true Python vs C++ inference comparison use identical model, features, ORT provider and thread settings, and separate inference-only from end-to-end measurements. Save raw CSV/JSON plus summarized markdown; don't report emulator timings as physical ARM performance. No cherry-picking, fabricated percentages or claimed production load.

## 7. Delivery workflow, evidence and portfolio readiness

Each milestone follows PLAN -> IMPLEMENT -> VERIFY -> REVIEW -> RECORD. Before edits, inspect repository and git status, list requirement IDs, proposed files, test strategy and risks. Keep changes scoped. After implementation, inspect diff, run the relevant unit/integration tests plus prior gate regression, record real outputs and note skipped checks. Review ownership/races, failure paths, memory caps, portability and docs. Update PROGRESS and TRACEABILITY. Stop at the milestone boundary for explicit approval; don't implement later modules in advance. No destructive git commands, publishing, remote pushes or installing global software without user permission. Do not read or modify unrelated repos; keep dependencies local. If an environment blocker occurs, provide exact command/error and next practical option instead of fabricating results.

**Required final artifacts:** source and tests; README with one reproducible native demo; CMake presets and dependency lock; architecture and protocol docs; ADRs (reactor mode, queue/backpressure, supervisor policy, model feature contract, SIMD/ARM decisions); traceability and progress; benchmark data and summaries; synthetic model manifest and export instructions; genuine HMI screenshot(s); final audit with all commands/results and known limitations. Optional Docker image only if native build already reliable. Keep test artifacts free of credentials and oversized binaries. Include short interview notes explaining why epoll, RAII, bounded queues, eventfd, monotonic clocks, watchdog independence, ORT thread settings, scalar/SIMD parity, cross-compilation and SIL were selected, plus alternatives and trade-offs.

**CV evidence template — use only after corresponding gates pass:**
- Implemented a C++20/Linux event-driven TCP service with epoll, bounded concurrent processing, explicit backpressure and deadline accounting; verified [actual scenario/test evidence].
- Built an independent watchdog supervisor and recovery harness; measured [actual recovery result] under [documented injected failure].
- Integrated DSP feature extraction and ONNX Runtime CPU inference; verified [actual reference parity] and benchmarked [actual result] with a reproducible methodology.
- Implemented portable scalar/AVX2/NEON kernel dispatch and cross-built for ARM64; validated [actual target: QEMU or hardware], not both unless both verified.
- Developed a read-only Qt/QML HMI and SIL-style scenario tests for anomaly detection, fault recovery and stale data.

Only use bullets backed by actual results. Do not write 'mission-critical certified', 'production-grade', 'hard real-time', 'HIL', 'deployed on hardware' or 'faster by X%' without appropriate evidence. The portfolio is meant to demonstrate engineering decisions and reproducibility, not a guarantee of a job offer.

## 8. Master prompt — copy into your coding agent

Save this specification as `docs/PROJECT_HARNESS.md` in a new repository named `edge-sentinel`. Place the companion `AGENTS.md` at repository root. Then use the following prompt as the first coding-agent instruction:

```text
You are the principal C++/Linux systems engineer and implementation agent for EdgeSentinel, a standalone industrial equipment monitoring and Edge AI prototype. Read AGENTS.md and docs/PROJECT_HARNESS.md completely before changing any files. Treat them as the requirements and verification harness, not as suggestions to implement every feature in one shot.

Scope: implement only Phase 1 (Systems & Infrastructure) and Phase 2 (Edge AI & DSP). No telecom Layer 1, OFDM, MIMO, Java, Kafka, Spark, RAG, LLM, GPU, Kubernetes or real equipment control. Maintain an independently buildable Linux C++20 core. Respect the explicit interfaces, resource bounds, error semantics, portability, milestones and test matrix. Do not claim hard real-time, HIL or certified safety.

For this session, execute M0 ONLY. Inspect the current directory, existing files, git status and available compiler/CMake/Python tools. First return a concise plan with requirements, files, tests and environment blockers. Then implement M0, create the required harness scaffolding, build and run actual tests. Do not install global software or change unrelated repos. If dependencies are absent, use a reproducible local approach or report the blocker. Do not fabricate outputs.

When done, review your own diff, record exact commands and actual outputs, update docs/PROGRESS.md and docs/TRACEABILITY.md, and provide a report: milestone, changes, tests (pass/fail/blocked), risks, evidence paths, and recommended next milestone. Stop before M1. Wait for my explicit approval before implementing another milestone. Never mark a gate PASS without required evidence. Do not edit the specification silently. If an architectural change is necessary, propose an ADR with impact and request approval.
```

**Continuation prompt (replace Mx):** `Read AGENTS.md, docs/PROJECT_HARNESS.md, docs/PROGRESS.md and relevant ADRs. Verify the previous milestone's evidence and repository state. Implement Mx only, with its acceptance tests and regression checks. Review, record evidence, update progress and traceability, then stop. Do not change scope or fabricate results.`

**Independent review prompt:** `Act as a skeptical C++/Linux systems reviewer, not the implementer. Inspect the actual diff and test evidence for milestone Mx. Check correctness, FD ownership, races, bounded resources, deadline/error semantics, failure recovery, portability and whether tests can detect regressions. Re-run relevant checks if available. List findings P0/P1/P2 with file/line, reproduction, impact and minimal fix. Approve only when required checks pass; otherwise request changes. Do not modify files unless explicitly instructed.`

**Final audit prompt:** `Audit Phase 1 and Phase 2 against every requirement and T01-T15. Run supported checks from a clean build; verify actual results, model and dependency manifests, README reproducibility, benchmarks, ARM status, HMI screenshots and SIL scenarios. Separate PASS, FAIL, BLOCKED and NOT RUN. Verify claims in docs/CV bullets against raw evidence. Provide release decision per component (core, DSP/ORT, ARM, HMI), known limitations and exact reproduction commands. Never invent a test result or deployment.`

## 9. Technical references and assumptions

The two-phase scope comes from the user's screenshot and prior project design discussion. Concrete protocol, sample rate, queue limits, milestones and initial targets are engineering defaults proposed for this project; adjust via ADR after measurements. This is a design and prompting package, not an implemented or benchmarked system. APIs and compatibility must be checked against pinned versions at implementation.

- Linux epoll manual: https://man7.org/linux/man-pages/man7/epoll.7.html
- Linux eventfd manual: https://man7.org/linux/man-pages/man2/eventfd.2.html
- CMake cross-compilation: https://cmake.org/cmake/help/latest/manual/cmake-toolchains.7.html
- ONNX Runtime C++ API: https://onnxruntime.ai/docs/get-started/with-cpp.html
- ONNX Runtime quantization: https://onnxruntime.ai/docs/performance/model-optimizations/quantization.html
- Qt threading: https://doc.qt.io/qt-6/thread-basics.html
- GoogleTest primer: https://google.github.io/googletest/primer.html
