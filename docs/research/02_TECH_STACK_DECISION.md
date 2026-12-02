# 02 — Tech Stack Decision

Scores run from 1 (poor) to 5 (best). Weights reflect the brief: runtime reliability and licensing come before
visual quality, and the work has to be achievable on this host (Windows 11, Qt 6.8.3 MinGW, about 2.3 GB free disk).

| Criterion (weight) | A. Qt Quick 3D in-app + procedural geometry | B. Qt Quick 3D + glTF asset (RuntimeLoader/balsam) | C. Gazebo/PX4 SITL via WSL2 | D. Unreal/AirSim/Unity | E. Pre-rendered video fixture | F. 2D/2.5D QML only |
|---|---|---|---|---|---|---|
| Visual quality (3) | 4 | 5 | 5 | 5 | 3 | 2 |
| Runtime reliability (4) | 4 | 4 | 2 | 2 | 5 | 5 |
| Windows/MinGW compatibility (3) | 5 | 5 | 2 | 2 | 5 | 5 |
| Performance / footprint (2) | 4 | 4 | 1 | 1 | 4 | 5 |
| Complexity / risk (3) | 4 | 3 | 1 | 1 | 4 | 5 |
| Licensing clarity (4) | 4¹ | 2² | 4 | 2 | 5 | 5 |
| Implementation cost (2) | 4 | 3 | 1 | 1 | 4 | 5 |
| Honesty / live demo value (3) | 5 | 5 | 5 | 4 | 2 | 3 |
| **Weighted total (/120)** | **102** | 92 | 67 | 56 | 98 | 105 |

¹ The procedural geometry is our own MIT code. The only licensing consideration is the module itself
(GPL-3.0-only / commercial; see `01_ECOSYSTEM_RESEARCH.md` #6). It is handled by making the module optional.
² No suitable license-clean UAV asset was found, and RuntimeLoader does not validate assets.

F scores highest on safety but fails the brief, which asks for a real 3D showcase. E scores close to A, but it is
pre-recorded and less honest as a demonstration of the software. **A is chosen as the primary path, with F as
the built-in fallback,** which gives the robustness of F and the showcase value of A.

## Decision

- **Primary:** Qt Quick 3D, embedded in the existing QML cockpit, using
  - an original procedural fixed-wing UAV mesh from a C++ `QQuick3DGeometry` subclass, so the repository ships no binary asset;
  - procedural synthetic terrain (deterministic height field) and 3D mission waypoints placed in a local ENU frame relative to the observed origin;
  - chase / orbit / synthetic nose-camera views, and a second `View3D` used as an inset “SYNTHETIC CAMERA” feed.
- **Build option:** `AEROCOMMAND_ENABLE_QUICK3D` (default `ON`; configure continues with a status message and the
  fallback when `Qt6::Quick3D` is not found). It keeps a fully LGPL-only build possible.
- **Runtime fallback:** when 3D is compiled out or the scene cannot be created, the center canvas shows a 2D
  synthetic attitude/top-down view and a clear “3D unavailable” label. The app does not crash.
- **Map:** keep the Qt Location `itemsoverlay` for geo-correct overlays. Draw a procedural offline terrain backdrop
  under it, labelled *synthetic backdrop, not real geography*. The OSM background becomes opt-in (`--online-map`)
  because of the OSMF policy and the brief’s “no real-world endpoint by default” rule.
- **Live demo:** add an optional real-time pacing mode to the simulator (`--realtime [--speed N]`). The default
  console behaviour, the 68-byte protocol and the CRC32 checks stay unchanged.
- **Capture:** an in-app `--capture-frames DIR` option uses `QQuickWindow::grabWindow` to record genuine frames.
  The video encoder is optional and documented, and if it is unavailable the result is reported as NOT RUN.

## New dependencies

| Dependency | Benefit | License | Size | Qt/MinGW compatibility | Rollback |
|---|---|---|---|---|---|
| Qt Quick 3D 6.8.3 (+ Shader Tools, Quick Timeline) | In-app 3D | Commercial OR GPL-3.0-only (Shader Tools bundles glslang with mixed permissive licences) | Installed through aqtinstall into the user-local kit (about 45 s). Measured free-disk change: 2.4 → 2.3 GB. | Official Qt 6.8.3 `win64_mingw` binaries | Configure with `-DAEROCOMMAND_ENABLE_QUICK3D=OFF`. The module files can be removed from the user-local kit. |

## Rejected for this iteration (documented as separately scoped options)

Gazebo/PX4 SITL camera bridge, FlightGear bridge, Unreal/Project AirSim, MapLibre offline vector tiles.
