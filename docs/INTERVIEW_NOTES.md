# Interview notes

- The reactor alone owns sockets; workers return generation-tagged value completions.
- Queue admission is bounded/nonblocking. Four high jobs yield to a waiting normal job.
- Deadlines use `steady_clock`; failures are UNKNOWN, never silently NORMAL.
- `eventfd` wakes epoll; `timerfd` ties watchdog heartbeats to reactor progress.
- The supervisor reaps one child, escalates TERM to KILL, and caps restart storms.
- Sanitizers are separate because ASan/UBSan and TSan runtimes are incompatible.
- QEMU proves functional portability, not hardware performance; Qt is an explicit blocker.
