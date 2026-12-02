# 05 — UI Design Spec: AeroCommand Showcase Cockpit

## Principles

1. The interface is read-only for the vehicle. Mission editing is local-only and labelled so.
2. Every synthetic surface says it is synthetic.
3. Stale data must never look current.
4. One primary canvas (3D), one geographic pane (map), one numeric pane (telemetry).
5. The layout stays dense but calm: a restrained palette, with colour used only for meaning.

## Layout zones (minimum 1280×720; validated also at 1600×900 and 1920×1080)

```
┌──────────────────────────────── TopBar (48 px) ───────────────────────────────────────────┐
│ AEROCOMMAND · GCS  [SIMULATION ONLY]  [● LIVE]  T+042.3 s  seq 423  pkts 424/0  [EDIT]   │
├───────────────────────────────┬───────────────────────────┬───────────────────────────────┤
│ CENTER CANVAS (fill, ~48 %)   │ MAP PANE (fill, ~32 %)    │ TELEMETRY PANE (300–360 px)   │
│ 3D scene: UAV + terrain + WPs │ synthetic backdrop        │ attitude horizon (square)     │
│ view chips: CHASE ORBIT NOSE  │ + geo overlay: route, WP  │ ALT / GS / VS / HDG readouts  │
│ inset: SYNTHETIC CAMERA       │ labels, trail, UAV, origin│ battery, GPS, link health     │
│ label: SIMULATED UAV          │ follow/recenter, zoom     │ lat/lon (synthetic origin)    │
├───────────────────────────────┴───────────────┬───────────┴───────────────────────────────┤
│ MISSION PANE (~40 %): name, WP list, distance  │ EVENT TIMELINE (~60 %): phase bar + log  │
│ selected WP, LOCAL EDIT ONLY / editor panel    │ state transitions, packet counters       │
├────────────────────────────────────────────────┴──────────────────────────────────────────┤
│ Footer (22 px): Synthetic telemetry · localhost UDP · unauthenticated · not flight-certified│
└───────────────────────────────────────────────────────────────────────────────────────────┘
```

Responsive rules:

- Below 1500 px wide, the telemetry pane shrinks to 300 px and the readouts move to two columns.
- The bottom band is 168 px high at 720 px and grows to 220 px at 1080 px or more.
- The center canvas keeps a minimum of 480×300 px. The camera inset is 28 % of canvas width, capped at 320 px.
- Text never clips: labels use `elide` with a tooltip, or wrap. Waypoint tags use a pill shape with a fixed minimum width.

## Tokens

| Token | Value | Use |
|---|---|---|
| background | `#0b1118` | window |
| surface | `#121b24` | panes |
| surfaceRaised | `#18232f` | headers, chips |
| border | `#263646` | 1 px pane borders |
| text | `#e8eef4` | primary text (contrast ≥ 12:1 on surface) |
| muted | `#93a4b5` | labels (≥ 6:1) |
| accent | `#4fb3e8` | live trail, selection, focus |
| live | `#3ecf8e` | LIVE state |
| stale | `#f0b429` | STALE state |
| waiting | `#8aa0b4` | WAITING state |
| danger | `#ef5f5f` | receiver error, low battery |
| synthetic | `#b48cf2` | provenance chips (SIMULATION ONLY, SYNTHETIC CAMERA…) |
| route | `#e8eef4` | mission route |
| radius | 6 px | panes; chips 10 px |
| spacing | 8 / 12 / 16 | grid |
| fontFamily | Segoe UI (system, not bundled) | text |
| monoFamily | Consolas (system, not bundled) | numeric readouts (tabular digits) |
| sizes | label 12, body 14, value 22, title 18 | |

## State behaviour

| State | Badge | Readouts | 3D canvas | Camera inset | Map |
|---|---|---|---|---|---|
| WAITING | grey ○ "WAITING FOR TELEMETRY" | "—" | the UAV is parked at the scene origin, idle orbit, banner "NO TELEMETRY" | "NO SIGNAL" pattern | mission route only |
| LIVE | green ● "LIVE" | values | pose follows telemetry | moving synthetic nose view | trail + UAV follow |
| STALE | amber ▲ "STALE — LAST KNOWN" | values dimmed to 55 % + "LAST KNOWN" tag | frozen pose, amber hatched banner | frozen frame + "FEED STALE" | trail kept, UAV marker dimmed |
| Receiver error | red ✕ "RECEIVER STOPPED" | "—" | banner with error | "NO SIGNAL" | — |

## Axis and units convention (3D)

- Telemetry: heading/yaw in degrees clockwise from true north, roll positive = right wing down, pitch positive = nose up. Altitude in metres above the origin.
- Scene: Qt Quick 3D is right-handed, +Y up. Mapping: East → +X, Up → +Y, North → −Z. 1 scene unit = 1 m.
- Model rotation: `eulerRotation = Qt.vector3d(pitch, -heading, -roll)`, applied about the model origin with the
  nose pointing −Z at heading 0. This is verified against the artificial horizon by a unit test on the pure mapping function.

## Acceptance criteria

- At 1280×720 there is no overlap or clipping of waypoint tags, buttons or readouts (checked on real captures).
- Every synthetic surface is labelled.
- All existing `objectName`s used by the smoke and verify tests keep working.
- The default launch makes no Internet requests. The OSM background requires `--online-map`.
- The 3D view degrades to the 2D fallback when Quick 3D is unavailable, without crashing.
