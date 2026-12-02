# AeroCommand

AeroCommand is a C++20 and Qt 6.8 desktop UAV ground-control simulator. A console simulator generates deterministic synthetic flight telemetry, and a Qt Quick cockpit displays it over local UDP. The project covers Sprints 0–8, through [Mission Document V1](docs/architecture/MISSION_DOCUMENT.md), plus a 3D visual showcase built entirely from synthetic data.

**Simulation only. AeroCommand cannot control a real aircraft or upload or execute missions.**

## Features

- Deterministic synthetic flight sampled at 10 Hz of simulated time, with position, attitude, speed, battery, GPS, and aircraft state. The simulator can run unpaced (default) or in real time with `--realtime [--speed 0.25–20]`.
- Versioned binary telemetry with CRC32, optional UDP publishing, background receiving, and Waiting, Live, and Stale indicators.
- **Optional Qt Quick 3D scene.** It shows an original, procedurally generated, unarmed twin-boom pusher UAV (lofted fuselage, airfoil wing with inset control surfaces, H-tail, twisted propeller with a motion-blur disc, gimbal), posed only from telemetry. The aircraft flies over seeded synthetic terrain: fields, roads, lakes, two instanced tree types, farm buildings, a runway with markings, and a procedural sky with a light probe. CHASE, ORBIT and NOSE cameras switch with eased transitions and keep clear of the terrain. A 2D fallback is used when 3D is not built, the software renderer is active, or `--no-3d` is given. [3D scene](docs/architecture/SCENE3D.md)
- **Synthetic camera.** A second real-time render of the same scene appears as an inset that can be expanded or swapped with the main view. It has a feed-status chip (LIVE FEED / NO SIGNAL / FEED STALE) and a minimal HUD.
- **Operator cockpit.** The status bar shows **SIMULATION ONLY**, the link state, sim time and packet counters. The telemetry pane distinguishes *no data* from a real zero, tags stale values LAST KNOWN, and reports last-packet age and computed packet rate. The mission table lists WP, altitude, leg and cumulative distance, with a "planned route only" disclosure. A flight-phase strip and an event timeline complete the layout.
- **Offline map.** The backdrop is the same procedural ground texture as the 3D scene, with a scale bar, route/trail/vehicle/home hierarchy, and follow/free modes. OpenStreetMap tiles are opt-in with `--online-map` and are never cached or bundled.
- A built-in demo route with a local editor (append, update, remove, reorder, rename, revert, one-shot **Add WP on map**). Explicit local JSON import and export use the versioned `.acmission.json` format.
- **Genuine capture tooling.** Render-thread swapchain readback with a two-thread encoder pool measured 24 unique FPS at 1920×1080. `frames.csv` timestamps every frame. Camera and inset changes, capture windows and the Live → Stale transition can be scripted. `scripts/make_cinematic.py` assembles the captured frames into a timestamp-accurate video.

## Demo

![AeroCommand ORBIT segment: real application capture](docs/demo/aerocommand-showcase-preview.webp)

**Showcase video:** [docs/demo/aerocommand-showcase-1080p.mp4](docs/demo/aerocommand-showcase-1080p.mp4) (H.264, 1920×1080, 1:13, 7.6 MB).

The video is cut from one real 1920×1080 run of the application at simulation speed 1. The run captured 1,936 unique frames at 24.4 FPS with 0 dropped. The cut uses 1,889 of them, placed by their recorded capture timestamps. Editing is limited to cuts, 0.5 s cross-fades and text captions. Frames are repeated to fill a 30 FPS stream and are never interpolated. All visuals and data are synthetic: no real aircraft, imagery or video. The preview above is an 11 s excerpt at 960 px and 12 FPS. [How to reproduce](docs/DEMO.md)

## Screenshots

All images are crops of lossless snapshots from the same recorded run (AMD Radeon integrated GPU, Direct3D 11, 1920×1080, scaled to 1600 px where wider).

![Live cockpit in the gentle right turn](docs/screenshots/01-dashboard-live-turn.png)

Live at T+62 s in the gentle right turn. The banked aircraft in the 3D view, the 6.1° roll on the attitude indicator, the heading readout and the curving map trail all come from the same telemetry sample stream.

| | |
|---|---|
| ![ORBIT view of the procedural aircraft](docs/screenshots/02-3d-orbit-aircraft.png) | ![CHASE view during the climb](docs/screenshots/03-3d-chase-climb.png) |
| ORBIT: the original procedural airframe over the runway. | CHASE during the climb, with the synthetic camera inset and HUD. |
| ![Synthetic camera swapped into the main view](docs/screenshots/04-synthetic-camera-swapped.png) | ![NOSE view](docs/screenshots/05-3d-nose-view.png) |
| Synthetic camera swapped into the main canvas. The aircraft view moves to the inset. | NOSE view over the procedural terrain. |
| ![Offline map with route and trail](docs/screenshots/06-map-route-and-trail.png) | ![Telemetry pane](docs/screenshots/07-telemetry-pane.png) |
| Offline map: planned route (local only), home pad, live trail and vehicle. | Telemetry pane with link age and computed packet rate. |

![Mission table and event timeline](docs/screenshots/08-mission-and-event-timeline.png)

![Stale: last-known values](docs/screenshots/09-stale-last-known.png)

Stale after the 95 s flight. Values are dimmed and tagged LAST KNOWN, the last-packet age keeps counting, and the camera feed is marked STALE.

![Waiting: no data](docs/screenshots/10-waiting-no-data.png)

Waiting before the first packet. Every readout shows NO DATA rather than a zero, and the camera shows NO SIGNAL.

Screenshots of the original pre-overhaul cockpit are kept in [docs/screenshots/before](docs/screenshots/before/).

## Architecture

Arrows show build-time dependencies. The executable composition roots wire the concrete UDP adapter to the byte-oriented interfaces. Domain and Application are Qt-free. The mission codec keeps JSON private, and a separate QtCore adapter handles local files.

```mermaid
flowchart TD
    G["Ground Control · Qt Quick / QML"] --> A["Application · simulation, telemetry, mission editing"]
    S["Console simulator"] --> A
    G --> F["Local mission file adapter · QtCore"]
    F --> J["Mission Document V1 codec"]
    J --> D["Domain · C++20 values and validation"]
    A --> D
    A --> T["Telemetry V1 codec"]
    T --> D
    A --> C["Datagram source and sink contracts"]
    G --> Q["Optional Qt Quick 3D scene · procedural geometry (presentation only)"]
    G --> U["UDP adapter"]
    S --> U
    U --> C
```

[Software architecture](docs/architecture/SOFTWARE_ARCHITECTURE.md) · [Telemetry protocol](docs/protocols/TELEMETRY_PROTOCOL.md) · [Mission editor](docs/architecture/MISSION.md)

## Build and test

Use CMake 3.24+, Ninja, a C++20 compiler, and a matching Qt 6.8+ desktop kit with Core, Gui, Qml, Quick, QuickControls2, QuickDialogs2, Location, Positioning, and Test. Qt Quick 3D is optional (see [3D scene](docs/architecture/SCENE3D.md) for its GPL-3.0/commercial licensing and `-DAEROCOMMAND_ENABLE_QUICK3D=OFF`). Place CMake, Ninja, and your compiler on `PATH`. In the PowerShell example, replace `<QT_KIT>` with the kit directory that contains `bin` and `lib`.

```powershell
$qtKit = '<QT_KIT>'
$env:PATH = "$qtKit/bin;$env:PATH"
cmake --preset dev "-DCMAKE_PREFIX_PATH=$qtKit"
cmake --build --preset dev --parallel 4
ctest --preset dev
```

For an offline configuration, install Catch2 3.8.1 and nlohmann/json 3.11.3 locally, make their CMake packages discoverable, and pass `-DAEROCOMMAND_FETCH_TEST_DEPENDENCIES=OFF -DAEROCOMMAND_FETCH_DOCUMENT_DEPENDENCIES=OFF` when configuring. The `core` preset builds and tests the Qt-free targets. See the [developer guide](docs/DEVELOPER_GUIDE.md) and [local demo](docs/DEMO.md).

## Test evidence

The coordinator re-ran every gate on 2026-12-02 on the final revision (Windows 11, CMake 4.1, Ninja, Qt 6.8.3 with MinGW 13.1, Debug).

| Check | Result |
| --- | --- |
| Full Debug build (Qt Quick 3D ON) | Succeeded |
| CTest, Quick 3D ON | **222/222** passed in 61.5 s (unit 121, integration 11, presentation 86, system 4) |
| Configure + build + CTest with `-DAEROCOMMAND_ENABLE_QUICK3D=OFF` | **213/213** passed; 0 Qt Quick 3D DLL imports |
| clang-format (`format-check`) | Passed |
| qmllint (official `ground-control_qmllint` module target) | 0 warnings |
| clang-tidy on all 28 `.cpp` files under `src/` and `apps/` | 0 diagnostics (`tests/` not analysed) |
| gitleaks 8.30.1 (all history + tracked tree) | No leaks; pattern scan for personal paths/emails: 0 matches |
| GPU runtime (AMD Radeon iGPU, Direct3D 11, AC power) | 3D scene, Waiting → Live → Stale, scripted cameras/inset and capture verified by recorded runs |
| Rendering, 1600×900 CHASE, no capture, AC | 18.0 ms mean frame interval (55.6 FPS), p95 20 ms, render cost 13.0 ms. Before the visual polish: 16.2 ms / 61.5 FPS / 11.1 ms |
| Capture, 1920×1080, AC | 24.4 unique FPS, 0 dropped |
| Linux, MSVC | Not run |

Headless CTest uses the software renderer, so it verifies the 2D fallback rather than the 3D scene. On battery the same machine renders only about 13 FPS: an A/B test found the older and newer builds equally limited. [Full test report](docs/testing/TEST_REPORT.md) · [Capture report](docs/testing/P3_CAPTURE_REPORT.md) · [How to run tests](TESTING.md)

## Limitations

- Simulated motion and mission route calculations are for demonstration. Mission changes have no effect on simulator flight: the simulator follows a fixed demo profile, so the flown track and the planned route differ on the map. Without `--realtime` it publishes all 951 samples at once, and the cockpit shows Live only briefly.
- Mission edits are kept in memory until explicitly exported to a local file. There is no autosave, startup loading, or database.
- The synthetic telemetry link uses unauthenticated, best-effort UDP and defaults to IPv4 loopback at `127.0.0.1:14550`. CRC32 detects accidental corruption. Replay is possible. [Security scope](SECURITY.md)
- The aircraft, terrain, ground texture, trees, sky and camera feed are synthetic and illustrative. Control surfaces are static geometry. Positions use a local equirectangular approximation around the origin. The terrain is not real geography.
- Visual limits that remain: field boundaries look blocky at shallow angles, distant runway paint can shimmer, low-altitude shadows show stepping, trees are simple instanced shapes, and from straight above the map texture looks stylised.
- Rendering and capture figures come from one machine (Ryzen 5 4600H with integrated Radeon graphics) on AC power. On battery, rendering dropped to about 13 FPS. Cold start takes about 6 s while 3D resources are created.
- The 3D scene is not exercised by headless CTest, which uses the software renderer and the 2D fallback. It is verified with GPU captures.
- Online map tiles depend on an external provider and are off by default (`--online-map` enables them). [Navigation design](docs/architecture/NAVIGATION.md)

## License status

AeroCommand source code is released under the [MIT License](LICENSE). Third-party components keep their own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Third-party software

- Qt 6.8+ for the desktop app (6.8.3 in the verified build). Qt Quick 3D is optional and licensed GPL-3.0-only or commercial.
- Catch2 3.8.1 for tests (BSL-1.0).
- nlohmann/json 3.11.3 for the mission document codec (MIT).
- OpenStreetMap data and attribution for the optional online map (off by default).
- No third-party 3D models, textures, images, fonts or video are included.

[Third-party notices](THIRD_PARTY_NOTICES.md) · [Portfolio notes](docs/PORTFOLIO_NOTES.md)
