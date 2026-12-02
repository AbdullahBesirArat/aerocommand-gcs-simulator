# 01 — Ecosystem Research (GCS, 3D, maps, video)

Accessed: 2026-11-28. Method: live web search plus local evidence (Qt SBOM files in the installed kit). Where a
statement comes from a search summary rather than a primary document read in full, it is marked *(summary)*.
No third-party code or asset was copied into AeroCommand.

## A. Ground-control / HMI references

| # | Reference | URL | Version / activity | License | Ideas worth learning (not copying) | Must NOT copy | Fit for AeroCommand |
|---|---|---|---|---|---|---|---|
| 1 | QGroundControl | https://github.com/mavlink/qgroundcontrol · releases: https://github.com/mavlink/QGroundControl/releases | v5.0 moved to Qt 6.8.3 + CMake; v5.1.x stable line *(summary: https://discuss.px4.io/t/qgroundcontrol-v5-0-released/46454, https://discuss.ardupilot.org/t/qgroundcontrol-v5-1-stable-is-available/145227)* | Dual Apache-2.0 / GPLv3; docs and artwork CC BY 4.0 (https://docs.qgroundcontrol.com/master/en/qgc-dev-guide/contribute/licences.html) | Fly View: map or video as the main canvas with the other as an inset; instrument cluster in a compact overlay; a single dominant vehicle-status strip at the top; colour plus text for health. | QML sources, icons, artwork, layout pixel-for-pixel | Same toolkit (Qt 6.8.3), so the information hierarchy translates directly. AeroCommand stays read-only. |
| 2 | Mission Planner | https://github.com/ArduPilot/MissionPlanner · README: https://raw.githubusercontent.com/ArduPilot/MissionPlanner/master/README.md | Active C#/.NET desktop GCS, built with Visual Studio 2022 *(summary)* | GPL-3.0 (COPYING.txt; https://ardupilot.org/dev/docs/license-gplv3.html) | Dense “Flight Data” tab: HUD + map + tabbed quick values; mission list beside the map with distance totals. | Any C# code, UI assets, layout | Different technology (WinForms). Used only for operator-workflow ideas such as a waypoint table with leg distance. |
| 3 | PX4 SITL / Gazebo (gz) | https://docs.px4.io/main/en/sim_gazebo_gz/index.html · container GUI: https://docs.px4.io/main/en/simulation/gazebo_container_gui.html | Gazebo Harmonic on Windows works only through WSL2/WSLg plus Docker. WSLg is not an officially tested Gazebo platform. Camera models stream RTP/UDP on port 5600 *(summary)*. | PX4 BSD-3; Gazebo Apache-2.0 | Separating the simulator, the vehicle model and the GCS is the same layered idea AeroCommand already follows. A synthetic camera stream is a separate channel from telemetry. | Not applicable (design reference) | High setup cost on this Windows/MinGW host (WSL2, Docker, GPU passthrough). Out of scope; documented as a future, separately scoped option. |
| 4 | MAVSDK | https://github.com/mavlink/MAVSDK | Maintained; plugin-based API | BSD-3-Clause | A telemetry “subscription” API with no command path is a good model for read-only consumers. | — | Not integrated: AeroCommand keeps its own 68-byte synthetic protocol and **never** adds a vehicle command path. |
| 5 | MAVLink | https://mavlink.io | Spec LGPLv3; generated C headers MIT *(summary)* | — | Heartbeat-driven link-health semantics (alive / lost) match Waiting/Live/Stale. | — | Reference only. |

## B. Rendering and simulator alternatives

| # | Option | Evidence | License | Notes |
|---|---|---|---|---|
| 6 | **Qt Quick 3D** (View3D, Model, PrincipledMaterial, custom `QQuick3DGeometry`) | Custom geometry example: https://doc.qt.io/qt-6.8/qtquick3d-customgeometry-example.html; asset intro / balsam: https://doc.qt.io/qt-6.8/quick3d-asset-intro.html; RuntimeLoader (warns that assets are *not sandboxed or validated*): https://doc.qt.io/qt-6.8/qml-qtquick3d-assetutils-runtimeloader.html | **`LicenseRef-Qt-Commercial OR GPL-3.0-only`**, verified locally in the kit SBOM `sbom/qtquick3d-6.8.3.spdx` (packages `Quick3D`, `Quick3DRuntimeRender`). Qt Quick Timeline: same. Qt Shader Tools bundles glslang (BSD-3 / Apache-2.0 / GPL-3.0+ with Bison exception…). | Installed for 6.8.3 MinGW through the project’s own aqtinstall venv (`qtquick3d`, `qtshadertools`, `qtquicktimeline`, `--noarchives`, about 45 s). Embeds in the existing QML window, so it has the lowest integration risk. **Licensing impact:** AeroCommand source stays MIT (GPL-compatible), but any *binary* built with Qt Quick 3D under the open-source licence must be distributed under GPLv3 terms. Hence the CMake option and the 2D fallback. |
| 7 | Qt Quick 3D second camera / render-to-texture | Same module (multiple `View3D`s sharing an `importScene`) | as above | A synthetic camera feed with no video codec and no Qt Multimedia. |
| 8 | Gazebo / PX4 SITL | see #3 | Apache-2.0 / BSD-3 | Realistic sensors, but heavy (WSL2 + Docker + GPU), not offline-repeatable on this host, and **only 2.3 GB free disk**. Rejected for this milestone. |
| 9 | AirSim / Project AirSim | Microsoft Research says AirSim is archived with no further updates (https://www.microsoft.com/en-us/research/project/aerial-informatics-robotics-platform/); Project AirSim is the successor, MIT, community repo https://github.com/iamaisim/ProjectAirSim *(summary)* | MIT (+ Unreal EULA) | Unreal-based, many GB, GPU-heavy. Rejected. |
| 10 | Unity | Unity Personal is games/entertainment only, and industry customers may not use it (https://unity.com/products) *(summary)* | Proprietary | Licence terms don’t fit an engineering portfolio, and it is heavy. Rejected. |
| 11 | FlightGear | https://flightgear.org/about/license · 2024.1 series https://flightgear.org/download/releases/2024-1 | GPL (aircraft and scenery mostly GPL) | A real flight simulator could feed AeroCommand through a bridge, but that adds a GPL runtime plus multi-GB scenery. Possible future option, not now. |
| 12 | Pre-rendered / procedural video fixture | — | own work | Only as a fallback. A live in-app render is more honest and more impressive. |

## C. Maps / terrain

| # | Source | Evidence | Decision |
|---|---|---|---|
| 13 | OSM standard tile server | OSMF Tile Usage Policy: https://operations.osmfoundation.org/policies/tiles/ prohibits “download for offline use / save area” bulk prefetching and requires a valid User-Agent and caching. Vector policy: https://operations.osmfoundation.org/policies/vector/ | **Do not bundle or prefetch OSM tiles.** Online OSM background becomes **opt-in** (`--online-map`); the default is offline, so the app contacts no real-world network endpoint by default. |
| 14 | MapLibre Native Qt | https://github.com/maplibre/maplibre-native-qt (core BSD-2-Clause; Qt plugin parts GPL/LGPL per SPDX headers *(summary)*) | Needs tile/style data with its own licence and a new native dependency. Rejected for now. |
| 15 | Qt Location `itemsoverlay` plugin | already used by AeroCommand (LGPL-3.0 per kit SBOM `qtlocation-6.8.3.spdx`) | Keep it for geo-correct route, trail and markers over a **procedural synthetic terrain backdrop** that is clearly labelled “synthetic, not real geography”. |

## D. 3D UAV model sources

| # | Source | Evidence | Result |
|---|---|---|---|
| 16 | Khronos glTF-Sample-Assets | https://github.com/KhronosGroup/glTF-Sample-Assets: licences are per model in `metadata.json` / README; most are CC0 or CC-BY, some are restricted, some carry trademark flags | No generic fixed-wing UAV model found. Rejected (no fitting asset). |
| 17 | Poly Haven | https://polyhaven.com/license and FAQ: all assets CC0, though they removed some CC0 gun models as a legal precaution | No UAV models. Could supply CC0 HDRI/textures, but not needed. |
| 18 | Sketchfab / generic marketplaces | Per-asset terms vary, and many “drone” models depict real products or military aircraft | Rejected: provenance and trademark risk. |
| 19 | **Self-authored procedural model** | Built from code (`QQuick3DGeometry`) in this repository | **Accepted.** Original, generic, unarmed fixed-wing (twin-boom pusher), MIT, no binary asset, deterministic, unit-testable. |

## E. Video / capture

| # | Technique | Evidence | Decision |
|---|---|---|---|
| 20 | Qt frame grab (`QQuickWindow::grabWindow`) | Already used by `--verify-telemetry` in AeroCommand | Use it to capture **actual application frames**: deterministic, no screen-recorder needed. |
| 21 | ffmpeg | not installed on this host (`which ffmpeg` → none) | Encoding to MP4 needs an encoder. See `02_TECH_STACK_DECISION.md` for the measured outcome. |
| 22 | OBS | not installed | Not used. |

## Key constraints discovered locally

- Qt 6.8.3 MinGW kit at `~/.cache/aerocommand-qt` originally had **no** Qt Quick 3D, Shader Tools or Multimedia.
- **Free disk on C: about 2.3 GB.** This rules out Gazebo, Unreal and large raw video.
- FetchContent HTTPS downloads fail here with a certificate-trust error, so the pinned Catch2 3.8.1 and nlohmann_json 3.11.3 sources are reused from earlier local builds.
