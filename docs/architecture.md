# Architecture status

M0 establishes an independently buildable C++20 `edge_core` library and thin `edge_daemon` and
`edge_supervisor` executable targets. The only implemented core seam is a strict bootstrap
configuration parser. It accepts bounded numeric values, rejects unknown and duplicate keys, and
restricts the bootstrap bind address to loopback. Configuration input is capped at 16 KiB before
parsing, so malformed input cannot cause unbounded parser allocation.

No file descriptors, threads, queues, inference sessions, network endpoints, or process ownership
exist in M0. Their ownership and state-machine designs remain requirements for later explicitly
approved milestones. The target architecture and protocol are defined in `PROJECT_HARNESS.md`.

