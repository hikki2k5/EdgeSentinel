# HMI and software simulation

`edge_hmi` is an optional Qt 6 Quick target. Its asynchronous bridge polls at 5 Hz, marks data stale
after 2 s, uses bounded reconnect backoff, and exposes read-only equipment, telemetry, queue, and
latency fields. `HmiState` tests UNKNOWN-on-stale/disconnect and bounded histories.

The SIL runner uses seed 20261204 and executes nominal/warning/invalid, overload/deadline,
crash/watchdog/recovery, and HMI state scenarios. Final result: 4/4.

Qt 6 development packages were unavailable in WSL2, so Qt compilation, rendering, GUI
responsiveness, and screenshot evidence are BLOCKED. No rendered-HMI claim is made.
