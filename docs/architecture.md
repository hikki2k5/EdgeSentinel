# EdgeSentinel architecture

## System flow

```mermaid
flowchart TB
  SIM["① Python Simulator<br/>Generate telemetry"]
  HMI["⑨ Qt/QML HMI<br/>Display live results"]

  subgraph DAEMON["edge_daemon"]
    direction TB
    R["② epoll Reactor<br/>Network communication"]
    V["③ Protocol Validation<br/>Validate incoming data"]
    Q["④ Bounded Priority Queue<br/>Schedule tasks"]
    W["⑤ Fixed Worker Pool<br/>Concurrent processing"]
    DSP["⑥ Threshold + C11 DSP<br/>Analyze signals · FIR / FFT"]
    C["⑦ Completion Queue<br/>Store processing results"]
    E["⑧ eventfd<br/>Notify reactor"]

    R --> V --> Q --> W --> DSP --> C
    C -.-> E
    E -.-> R
  end

  SUP["⑩ Watchdog · edge_supervisor<br/>Monitor heartbeat<br/>Detect failure<br/>Automatic restart"]

  SIM -->|TCP| R
  HMI <-->|Status polling| R
  R -.->|Heartbeat| SUP
  SUP -->|Restart daemon| R

  classDef processing fill:#eef3ff,stroke:#2563a6,stroke-width:1.5px,color:#172033;
  classDef result fill:#eaf8f5,stroke:#00897b,stroke-width:1.5px,color:#172033;
  classDef recovery fill:#fff6ea,stroke:#e56f00,stroke-width:1.5px,color:#172033;
  class SIM,R,V,Q,W processing;
  class HMI,DSP,C,E result;
  class SUP recovery;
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
- AI inference and SIMD-specific paths are outside the current architecture.

Build, test, sanitizer, benchmark, and runtime results are retained under `evidence/`.

## Component ownership

```mermaid
classDiagram
  class Reactor { owns sockets; owns scheduler; writes responses }
  class WorkScheduler { bounded priority queue; fixed jthreads; eventfd completions }
  class ThresholdBackend { deterministic RMS and peak }
  class Supervisor { owns daemon child; heartbeat watchdog; restart budget }
  class MonitorClient { async status polling; stale/reconnect state }
  Reactor *-- WorkScheduler
  WorkScheduler *-- ThresholdBackend
  Supervisor --> Reactor : process/heartbeat
  MonitorClient --> Reactor : read-only TCP
```

## Request sequence

```mermaid
sequenceDiagram
  participant C as Client/HMI
  participant R as epoll reactor
  participant Q as bounded queue
  participant W as worker
  C->>R: framed request
  R->>R: validate generation/deadline
  alt capacity available
    R->>Q: nonblocking admission
    Q->>W: fair dispatch
    W->>R: completion + eventfd
    R->>R: validate generation/deadline
    R-->>C: terminal response
  else saturated
    R-->>C: BUSY / UNKNOWN
  end
```
