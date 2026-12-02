# Final Visual Reference Review

Accessed 2026-11-29. This review covers patterns and engineering techniques only. No third-party source, asset or
layout was copied. Earlier ecosystem research, with licences for QGroundControl, Mission Planner, PX4/Gazebo,
AirSim, Unity, FlightGear, OSM and the Khronos and Poly Haven assets, is in
[01_ECOSYSTEM_RESEARCH.md](01_ECOSYSTEM_RESEARCH.md). This document adds the references used for the final
polish pass.

| # | Reference | URL | Licence | Useful concept | Qt 6.8.3 fit | Integration cost | GPU / RAM / disk | Redistribution |
|---|---|---|---|---|---|---|---|---|
| 1 | QGroundControl Fly View (video switcher / PIP) | https://docs.qgroundcontrol.com/master/en/qgc-user-guide/fly_view/fly_view.html · customization: https://dev.qgroundcontrol.com/master/zh/custom_build/FlyView.html | Apache-2.0 / GPLv3 (code), CC BY 4.0 (docs) | A small "switcher" inset that swaps video and map into the main canvas, plus layering of widgets over an unobstructed central area | Same toolkit | Low: reimplemented as our own **expandable synthetic-camera inset** | none | Pattern only, no code |
| 2 | Qt Quick 3D `ProceduralSkyTextureData` | https://doc.qt.io/qt-6.8/qml-qtquick3d-helpers-proceduralskytexturedata.html (attribution page for the Godot-derived sky model: https://doc.qt.io/QT-6/qtquick3d-attribution-proceduralsky.html) | Part of Qt Quick 3D Helpers (GPL-3.0-only / commercial, same as the module already used) | HDR sky cube map + light probe with sun position, which gives sky gradients and image-based lighting with no texture files | Available in 6.8 | Low | The docs warn that light-probe generation is expensive. A one-time cost at medium quality (1024²) | Runtime-generated, nothing shipped |
| 3 | Qt Quick 3D `ExtendedSceneEnvironment` | https://doc.qt.io/qt-6.8/qml-qtquick3d-helpers-extendedsceneenvironment.html | Qt Quick 3D licence | SSAO (`aoEnabled`), glow/bloom, vignette, colour adjustments, tonemapping | Available in 6.8 | Low | Each post effect adds per-frame cost. Only cheap, measured effects are used. | — |
| 4 | Qt Quick 3D Custom Geometry / Instancing | https://doc.qt.io/qt-6.8/qtquick3d-customgeometry-example.html | Qt example (BSD-3 example code) | `QQuick3DGeometry` with normals/UVs and `QQuick3DInstancing`. The approach is already used; extended for higher-detail lofts. | Yes | Low | Geometry is built once | Own code |
| 5 | Qt `QQuickRenderControl` / threaded render loop | https://doc.qt.io/qt-6.8/qquickrendercontrol.html · render loop source: https://codebrowser.dev/qt6/qtdeclarative/src/quick/scenegraph/qsgthreadedrenderloop.cpp.html | LGPL-3.0 (Qt Quick) | Qt documents `grabWindow` as the performance-limited path. In the threaded loop, readback belongs on the render thread. `QSG_RENDER_LOOP` selects the loop. | Yes | Medium: affects capture only | none | — |
| 6 | Khronos glTF Sample Assets | https://github.com/KhronosGroup/glTF-Sample-Assets | Per model (CC0 / CC-BY / other) | Reference for PBR material parameter ranges (roughness/metalness of painted composites) | — | none: no asset imported | — | Not used |
| 7 | PX4 Gazebo camera models | https://docs.px4.io/main/en/sim_gazebo_gz/index.html | BSD-3 / Apache-2.0 | Gimbal-camera framing conventions (forward-down tilt, HUD minimalism) | — | none (concept) | — | — |
| 8 | Mission Planner Flight Data | https://github.com/ArduPilot/MissionPlanner | GPL-3.0 | Waypoint table conventions: sequence, altitude, leg distance, cumulative distance | — | none (concept) | — | Pattern only |

## Decisions

- **Aircraft:** stays original and procedural, with higher loft resolution, panel-line and detail parts, separate materials and a gimbal turret. It is not modelled on any real aircraft and carries no markings or weapons. A third-party model was not needed.
- **Sky:** `ProceduralSkyTextureData` was evaluated for sky and IBL at the same licence as the already-optional module. It is adopted only if the measured frame time stays acceptable. Otherwise the gradient sky stays.
- **Post effects:** only effects whose cost is measured with `scripts/perf` runs (SSAO and vignette candidates) are kept.
- **Camera inset:** QGC-style "switcher" concept, reimplemented. The inset can be expanded and the main and inset views can be swapped.
- **Capture:** the threaded render loop and render-thread readback are investigated. A fallback to the existing reliable path is documented if no gain is measured.
- **Rejected:** any downloaded aircraft model, HDRI or texture pack (licence and disk), and online maps by default (OSMF policy, see #13 in 01).

## Disk / resource constraint

At the start of this pass C: had **877 MB free**. All work uses the existing `build/dev` tree. A Quick 3D OFF
tree is built temporarily and deleted. Capture frames are encoded per segment and then deleted.
