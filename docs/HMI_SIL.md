# HMI and software simulation

`edge_hmi` is an optional Qt 6 Quick target. Its asynchronous bridge polls at 5 Hz, marks data stale
after 2 s, uses bounded reconnect backoff, and exposes read-only equipment, telemetry, queue, and
latency fields. `HmiState` tests UNKNOWN-on-stale/disconnect and bounded histories.

The Qt 6.4 target compiled successfully, passed `qmllint`, rendered headlessly and through WSLg,
and produced genuine 720×420 screenshots. Live tests covered NORMAL/WARNING values and metrics,
UNKNOWN on disconnect, bounded reconnect after refusal, and recovery after a supervisor heartbeat
timeout killed and restarted the stalled daemon.

The SIL runner uses seed 20261204 and executes nominal/warning/invalid, overload/deadline,
crash/watchdog/recovery, and HMI state scenarios. Final result: 4/4.

WSLg uses XWayland for this environment, so launch with `QT_QPA_PLATFORM=xcb`. Evidence and
screenshots are in `evidence/2026-12-04-m9-qt/`.

## Complete local demonstration

Build once:

```bash
cd '/mnt/d/c++/EdgeSentinel'
cmake -S . -B build/hmi -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=ON -DEDGESENTINEL_BUILD_HMI=ON
cmake --build build/hmi
```

Then use three WSL terminals:

```bash
# Terminal 1: owned daemon and watchdog
./build/hmi/edge_supervisor ./build/hmi/edge_daemon configs/default.conf

# Terminal 2: deterministic live NORMAL/WARNING telemetry
python3 scripts/demo_telemetry.py --interval 0.5

# Terminal 3: actual Qt/QML window through WSLg
QT_QPA_PLATFORM=xcb ./build/hmi/edge_hmi 127.0.0.1 9000
```

For a watchdog demo, pause the current daemon with `kill -STOP $(pgrep -n edge_daemon)`. The
supervisor kills/restarts it, while the simulator and HMI retry and reconnect automatically.
