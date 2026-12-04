# EdgeSentinel retained architecture

## Component view

```mermaid
flowchart LR
  SIM[Python telemetry simulator] -->|framed TCP loopback| R[epoll reactor]
  HMI[Qt/QML read-only HMI] -->|status polling| R
  R --> V[protocol validation]
  V --> Q[bounded priority queue]
  Q --> W[fixed worker pool]
  W --> B[threshold backend]
  B --> C[bounded completion queue]
  C -->|eventfd| R
  R --> S[bounded health snapshot]
  SUP[edge_supervisor] -->|owned child + heartbeat| R
  SIL[Python SIL runner] --> SIM
  SIL --> SUP
```

The reactor is the sole owner of listener/client sockets and socket writes. Workers receive value
jobs and produce value completions carrying connection generation tokens. The supervisor is an
independent process. The HMI is read-only and never participates in processing.

## State and ownership invariants

- Every FD has one RAII owner and is deregistered/closed once.
- Input/output, queues, in-flight work, device snapshots, logs, and HMI histories are bounded.
- The reactor never blocks on workers, inference, GUI, or queue capacity.
- Workers never access connections or perform network I/O.
- Deadlines and watchdog timeouts use monotonic clocks.
- Invalid, expired, unavailable, and degraded work is UNKNOWN, never silently NORMAL.
- Deferred DSP/AI/SIMD components are absent from the retained architecture.

Detailed milestone acceptance and protocol semantics are in `PROJECT_HARNESS.md`.
