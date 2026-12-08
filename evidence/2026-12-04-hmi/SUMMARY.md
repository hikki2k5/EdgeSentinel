# HMI/SIL Qt/WSLg verification addendum

- Installed Qt 6.4.2 Core/Network/QML/Quick development and required QML runtime modules.
- HMI configure/build: PASS. `edge_hmi_qmllint`: PASS with no warnings.
- HMI build test suite: 35/35 PASS. Headless rendered PNG: PASS.
- Actual WSLg/XWayland rendering: PASS; genuine 720×420 NORMAL, WARNING, disconnected UNKNOWN,
  and final live screenshots captured.
- Live simulator: NORMAL and WARNING telemetry plus queue/latency metrics visible.
- Watchdog test: PID 16814 stalled; supervisor logged heartbeat timeout/KILL and started PID 16895.
  HMI logged disconnect, refused retry, reconnect, and resumed state changes; simulator resumed.

Actual fixes found during verification: embedded QML resource path, socket teardown signal ordering,
retry scheduling after `ConnectionRefused`, and qualified QML bridge bindings.
