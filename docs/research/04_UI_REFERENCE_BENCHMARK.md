# 04 — UI Reference Benchmark

These are patterns taken from public GCS references (see `01_ECOSYSTEM_RESEARCH.md`). They are
described in our own words and applied to AeroCommand's read-only, simulation-only scope. No layout,
icon, artwork or code is copied.

| Pattern | Seen in | Why it works | AeroCommand adaptation |
|---|---|---|---|
| One primary canvas, one secondary inset | QGC Fly View (map ↔ video swap) | The operator's attention has one anchor; the context stays visible | The 3D scene is the center canvas. The map is a full pane on the right. The synthetic camera is a small inset in the 3D canvas. |
| Persistent top status strip | QGC toolbar, Mission Planner status | Link health is a safety-critical fact and must always be visible | Top bar: product name, **SIMULATION ONLY** chip, WAITING/LIVE/STALE badge (colour + icon + text), sim time, packets, capture indicator |
| Compact attitude/heading cluster near the vehicle view | QGC instrument widget, MP HUD | Attitude cross-checks against the vehicle model | Artificial horizon + heading tape sit beside the 3D view. Both use the same telemetry roll/pitch/heading as the model. |
| Mission list with leg distances | Mission Planner flight plan grid | Route context in numbers | The mission pane lists the waypoints, total route length and the selected waypoint, with a "LOCAL EDIT ONLY" note |
| Stale data visibly degraded | Common GCS practice (link-lost overlays) | Old values must never look current | STALE darkens the readouts, adds a hatched "LAST KNOWN" banner over the 3D view and freezes the camera feed with a "FEED STALE" label |
| Event/timeline strip | Mission Planner messages tab | Shows *why* the state changed | Bottom strip: phase (Idle/Climb/Cruise/Turn/Descent/Landed), valid/invalid packets, state transitions with sim time |
| Labelled data provenance | Required by this brief | Prevents misleading screenshots | "SYNTHETIC CAMERA", "SYNTHETIC TERRAIN — NOT REAL GEOGRAPHY" and "SIMULATED UAV" labels on every synthetic surface |

## Anti-patterns avoided

- Decorative gauges with no data behind them.
- Fake "REC" or "LIVE VIDEO" badges.
- Pixel imitation of QGC or Mission Planner.
- Real-world military styling and weapon symbology.
