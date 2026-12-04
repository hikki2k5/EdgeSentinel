# EdgeSentinel — Retained Systems Engineering Harness

**Version:** 2.0

**Status:** approved implementation specification

**Reference environment:** Ubuntu 24.04 LTS / WSL2, Linux x86-64 first

## 1. Mission and approved scope

EdgeSentinel is a standalone C++20/Linux portfolio project for simulated industrial telemetry
monitoring. It demonstrates Linux networking, bounded concurrency, fault recovery, systems
verification, ARM64 portability, and a read-only Qt/QML monitoring HMI. Correctness, reliability,
maintainability, measured evidence, and interview explainability take priority over technology count.

Retained milestones:

- M0 — project bootstrap (verified)
- M1 — Linux networking
- M2 — concurrency and scheduling
- M3 — reliability and recovery
- M4 — systems verification
- M8 — reduced ARM64 cross-compilation and QEMU deployment
- M9 — threshold-based Qt/QML HMI and SIL-style testing
- M10 — final engineering audit

Deferred milestones, preserved in section 9: M5 DSP, M6 ONNX/AI inference, M7 SIMD optimization.
Deferred work is neither a dependency nor an implemented claim.

Explicit exclusions: advanced DSP/FFT/filtering, ONNX Runtime, ML/AI inference, AVX2/NEON
optimization, 4G/5G physical layer, AUTOSAR, firmware, drivers, RTOS, GPIO, Java/Spring,
Kafka/Spark/Airflow, LLM/RAG/agents, GPU/CUDA, Kubernetes, databases/microservices without a real
need, real machinery control, HIL claims without hardware, certified safety, and hard-real-time
claims.

## 2. Retained architecture

```text
Python simulator / replay / load generator
               | framed TCP on loopback
               v
        edge_daemon (C++20/Linux)
  epoll reactor -> validate -> bounded priority queue
                                  |
                           worker thread pool
                                  |
                    deterministic threshold backend
                                  |
       completion queue + eventfd -> reactor -> response
                                  |
                    bounded health/metric snapshot
                                  |
                read-only Qt/QML HMI status polling

 edge_supervisor (independent process)
   -> owns daemon child, heartbeat pipe, monotonic watchdog,
      bounded restart policy, structured recovery events

 Python SIL runner -> deterministic telemetry + controlled local faults
```

The daemon owns listener/client descriptors, reactor state, workers, and health state. Only the
reactor reads/writes sockets. Workers never own connections. Completions carry a generation token so
late work cannot reach a reused descriptor. The supervisor is outside the daemon. Qt is optional and
never leaks into `edge_core`.

## 3. Bounds, protocol, and semantics

Defaults: bind `127.0.0.1:9000`; 128 clients; 64 KiB maximum payload; 256 pending jobs; 128 KiB
input and output per client; 8 outstanding requests per client; 4 workers; 100 ms request deadline
after admission; 30 s idle timeout; 2 s drain; 500 ms heartbeat; 2 s heartbeat timeout; restart
backoff 0.5/1/2/4/8 s; at most 5 restarts in rolling 60 s. Defaults are not capacity guarantees.

Wire protocol v1 is a 4-byte unsigned big-endian payload length followed by UTF-8 JSON. Zero or
oversized lengths close the connection. Use a pinned established JSON parser. Support fragmented and
coalesced frames, short reads/writes, EOF, and out-of-order replies. Unknown message types,
non-finite values, unsafe identifiers, and schema violations are rejected. No remote commands,
paths, model URLs, crash controls, or code execution.

Telemetry request:

```json
{"version":1,"type":"telemetry","request_id":"r-001","device_id":"pump-01","sequence":42,"sample_rate_hz":1024,"samples":[0.01,0.02],"priority":"normal"}
```

The array shown above is abbreviated; a valid telemetry request contains exactly 256 finite numeric
samples, sample rate 1024 Hz, safe ASCII request/device IDs of 1–64 characters, an unsigned sequence,
and priority `normal` or `high`. Duplicate outstanding IDs on one connection are invalid.

The retained baseline computes bounded summary telemetry (RMS and peak absolute amplitude) and uses
documented deterministic thresholds: `NORMAL` when peak < warning threshold, `WARNING` when peak is
at or above it. Invalid/unavailable/expired/internal failures return `UNKNOWN` and a null score.
Thresholds are configuration, validated at startup, and are not ML accuracy claims.

Statuses: `OK`, `INVALID_REQUEST`, `BUSY`, `DEADLINE_EXCEEDED`, `UNAVAILABLE`, `INTERNAL_ERROR`.
State: daemon `STARTING → READY → DEGRADED → STOPPING`; supervisor also `RESTARTING` and `FAILED`.
A stale/disconnected HMI never presents old state as healthy.

## 4. Repository and verification contract

The repository retains the M0 layout and adds protocol/network, concurrency, supervisor, simulator,
HMI, integration/SIL tests, scripts, and evidence as milestones require. Build products, downloaded
dependencies, secrets, and large data are ignored.

`scripts/verify.sh` is the required entry point and returns nonzero on mandatory failure. Debug,
Release, ASan+UBSan, and TSan use separate build directories. `dev`, `release`, `asan`, `tsan`,
`edge`, and `arm64` presets remain supported. M0–M4 tests run without Qt. Qt is optional until M9.
ARM cross-build and QEMU are distinct from physical deployment.

Tests do not use sleeps for unit-test correctness. Integration tests use bounded polling and assured
cleanup. Every accepted job has exactly one terminal accounting outcome. Missing optional
environments are explicit SKIP; missing mandatory environments are BLOCKED.

## 5. Systems milestones

### M0 — Bootstrap (P1-01) — verified

C++20 targets, CMake/CTest presets, GoogleTest, formatting/lint configuration, dependency records,
CI definition, minimal bounded configuration parser, deterministic fixtures, and evidence.

### M1 — Linux networking (P1-02, P1-03)

Implement move-only `UniqueFd`; nonblocking loopback listener; level-triggered epoll reactor;
connection generation tokens; bounded frame decoder and output buffers; pinned JSON parsing;
protocol/schema validation; deterministic threshold response and read-only status response. Handle
EINTR, EAGAIN/EWOULDBLOCK, HUP/RDHUP, EPIPE/SIGPIPE, partial/coalesced I/O, EOF, reconnect, and
bounded per-event work. Close/deregister exactly once. No inference or blocking work in the reactor.

Acceptance: unit tests for FD ownership, framing, schema, and baseline calculation; integration tests
for nominal, fragmented, coalesced, malformed, oversized, short-write/slow-reader, reconnect, and
multiple clients; deterministic shutdown; no FD leak or response misdelivery.

### M2 — Concurrency and scheduling (P1-04, P1-05)

Add a bounded high/normal priority work queue with starvation protection, fixed worker pool,
completion queue plus eventfd wakeup, stable connection tokens, explicit BUSY backpressure,
per-client outstanding cap, steady-clock deadlines at admission/dispatch/completion, and bounded
shutdown. The reactor never blocks on the queue or writes from a worker. Queue locks are never held
during processing/network I/O. Late/orphaned completions are safe and explicitly counted.

Acceptance: deterministic queue capacity/fairness tests, injected clock/slow backend deadline tests,
saturation, concurrent disconnect/reused FD, overload, completion accounting, and sanitizer stress.

### M3 — Reliability and recovery (P1-06, P1-07)

Implement an independent supervisor that forks/execs the owned daemon, receives heartbeats tied to
useful reactor progress through an inherited pipe, reaps children, distinguishes expected shutdown,
uses SIGTERM then bounded SIGKILL escalation, and applies capped rolling restart/backoff policy.
Expose or explicitly mark restart metadata. Missing/stalled processing degrades to UNKNOWN or
UNAVAILABLE. Fault injection is local test-only. Emit structured recovery events.

Acceptance: child kill, heartbeat stall, processing stall, restart-cap, clean shutdown, overload,
missing backend/failure path, and post-recovery request tests with actual recovery durations.

### M4 — Systems verification gate (P1-08)

Add bounded structured logging and counters for received, invalid, admitted, completed, error, BUSY,
expired, orphaned, queue high-water, workers, and latency. Measure release builds under controlled
load: offered/success throughput, p50/p95/p99 latency, CPU, RSS, FD count, deadline misses, queue
maximum, and recovery time. Run unit/integration/regression tests, separate ASan+UBSan and TSan,
Valgrind on unsanitized representative tests, and a documented GDB workflow. Preserve raw data and
methodology; never invent or cherry-pick results.

Gate: retained Phase 1 requirements pass, no unexplained sanitizer/Valgrind findings, queues and
memory are bounded, supervisor recovery is verified, README demo works, and evidence is recorded.

## 6. Revised deployment and HMI milestones

### M8 — ARM64 Embedded Linux (P2-04, reduced)

Cross-build retained core, daemon, and supervisor with a pinned AArch64 Linux toolchain/sysroot.
Validate ELF architecture/dependencies with `file`/`readelf`. Run QEMU user-mode smoke for config,
telemetry/networking, and reliability-policy behavior where user-mode process constraints permit.
Document deployment and distinguish compile, QEMU, and hardware evidence.

Excluded from M8: DSP, NEON/AVX2, ONNX, drivers, GPIO, RTOS, firmware, and physical integration.

Acceptance: all retained non-Qt targets cross-build; AArch64 binaries have no host-architecture
linkage; QEMU exercises telemetry/networking and supervisor policy/recovery logic, or a precise
user-mode process limitation is recorded. No physical-device or representative-performance claim.

### M9 — Qt/QML HMI and SIL-style testing (P2-05, P2-06, revised)

Implement a lightweight read-only Qt 6 Quick/QML HMI with an asynchronous C++ client bridge. Show
connection/stale state, equipment NORMAL/WARNING/UNKNOWN, telemetry summaries, request/latency and
deadline metrics, queue utilization, heartbeat, and bounded failure/recovery events. Poll at 5 Hz,
mark stale after 2 s, use bounded reconnect backoff, cap histories, and update QML only on the GUI
thread. No controls and no web frontend.

The deterministic Python SIL runner launches retained processes, sends seeded simulated telemetry,
and covers nominal/warning, invalid input, disconnect/reconnect, overload/deadline, process crash,
watchdog recovery, and HMI stale/reconnect scenarios with independent expectations.

Acceptance: bridge/state unit tests, headless QML smoke where supported, real rendering screenshot
when supported (otherwise explicit blocker), deterministic SIL scenario summary, responsive GUI, and
full M4 regression. This is software simulation, not HIL.

### M10 — Final engineering audit (P2-07, revised)

Audit every retained requirement and evidence claim. Run clean Debug/Release, sanitizer, Valgrind,
ARM64/QEMU, Qt/HMI, SIL, benchmark, and recovery gates. Validate ignored artifacts/secrets and
clean-source instructions. Deliver professional README, Mermaid architecture, UML component and
sequence diagrams, testing/benchmark/recovery/ARM/HMI documentation, screenshots if renderable,
technical interview notes, and truthful evidence-backed CV bullets. Release decisions are separate
for systems core, ARM/QEMU, and HMI/SIL. Deferred functionality is never implied.

## 7. Retained test matrix

| ID | Stimulus | Required result |
|---|---|---|
| T01 | valid fragmented/coalesced frames | one correlated response per admitted request |
| T02 | zero/oversized length, invalid JSON/schema/non-finite | safe rejection/close; daemon alive |
| T03 | short writes, slow reader, disconnect/reused FD | bounded output; no misdelivery/crash |
| T04 | 1/16/64 clients and saturation | explicit BUSY, bounded queue, no deadlock |
| T05 | mixed priority and slow backend | fair dispatch; explicit deadline result |
| T06 | stop during load | closed admission, bounded drain/escalation |
| T07 | child kill/heartbeat stall | bounded restart and usable reconnect |
| T08 | repeated crash over budget | restart storm stops in FAILED |
| T09 | repeated connect/disconnect and sanitizers | no unexplained leaks/races/UB/FD growth |
| T13R | retained ARM cross-build and QEMU | correct AArch64 binaries and functional smoke |
| T14R | HMI disconnect/reconnect/stale | stale visible; no false healthy; bounded UI state |
| T15R | seeded SIL retained scenarios | reproducible independent outcome trace |

## 8. Benchmark and evidence rules

Use release build, declared host/CPU/RAM/OS/compiler/flags, fixed seed, client/rate/window counts,
5 s warmup, at least 30 s measurement, and at least three repetitions for final M4/M10 evidence.
Record raw JSON/CSV and summaries: offered/success throughput, p50/p95/p99, errors/deadlines, CPU,
RSS, FDs, queue maximum, and recovery. QEMU timing is not hardware performance. Portfolio/CV claims
must link to actual evidence and must not say production-certified, hard real time, HIL, physical
deployment, or measured improvement without the corresponding proof.

## 9. Deferred scope preserved for future approval

The following original milestones remain specified but are not dependencies and must not be
implemented under the current approval.

### Deferred M5 — Signal pipeline and golden reference (P2-01)

Python simulator generates deterministic 256-point windows at 1024 Hz with seeded healthy sine
components plus Gaussian noise and synthetic anomalies. The deferred feature pipeline is DC removal,
configurable low-pass FIR, Hann window, rFFT magnitude, RMS, peak-to-peak, dominant frequency, and
spectral band energy with a versioned numerical contract. Python NumPy and C++ scalar results must
match golden impulse, DC, tone, zero/noise, invalid, and seeded fixtures within documented tolerance.

### Deferred M6 — ONNX inference and model correctness (P2-02)

Train/export a small CPU model with pinned exporter/opset and a manifest containing SHA-256, typed
I/O, feature version/order, output semantics, threshold, seed, and package versions. Validate held-out
synthetic sessions; configure ORT threading; verify concurrent safety and Python/C++ parity. Missing,
corrupt, or mismatched artifacts must be unhealthy/UNKNOWN. Quantization is optional only after FP32
parity. No real-equipment accuracy claim.

### Deferred M7 — SIMD and profiling (P2-03)

Optimize one measured kernel using separate scalar, x86 AVX2, and ARM NEON translation units with
guarded runtime dispatch. Scalar remains authoritative. Test short lengths, unaligned input, tails,
random data, unsupported forced ISA, and numerical tolerance. Benchmark warmed repeated trials and
report variability even if slower. Never compile the whole binary for an unconditional ISA or invent
speedup.

## 10. Delivery policy

Follow PLAN → IMPLEMENT → VERIFY → REVIEW → RECORD → CHECKPOINT for each retained milestone.
ADR-0001 records approval to advance continuously in the retained order. Any unresolved mandatory
failure stops advancement and is recorded BLOCKED. No remote push or publication is authorized.
