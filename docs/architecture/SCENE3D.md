# 3D Scene and Synthetic Camera

The Ground Control cockpit can render the simulated aircraft in an optional Qt Quick 3D scene. **Everything in the
scene is synthetic**: the airframe, the terrain, the ground texture, the trees and the camera feed are generated
by AeroCommand's own code from the existing synthetic telemetry. The repository contains no 3D model files,
textures or video.

## Build option and licensing

| Item | Value |
|---|---|
| CMake option | `AEROCOMMAND_ENABLE_QUICK3D` (default `ON`) |
| Detection | `find_package(Qt6 COMPONENTS Quick3D)`. If missing, configure continues and the 2D cockpit is built |
| Compile definition | `AEROCOMMAND_HAS_QUICK3D=1/0` |
| Qt Quick 3D licence | `LicenseRef-Qt-Commercial OR GPL-3.0-only` (from the Qt 6.8.3 kit SBOM `qtquick3d-6.8.3.spdx`) |

AeroCommand's own source remains MIT. A binary built with Qt Quick 3D under Qt's open-source terms must be
distributed under the GPLv3 (or a commercial Qt licence must be used). Configure with
`-DAEROCOMMAND_ENABLE_QUICK3D=OFF` for a build that links no Qt Quick 3D library. It keeps the 2D centre view and
every other feature, and its test suite is verified separately.

## Layering

Nothing 3D enters `src/` (domain, telemetry, communication, application). The scene lives in the presentation
layer:

```
apps/ground-control/scene3d/
  scene_frame_math.hpp          pure math: geodetic → scene, attitude → Euler, chase offset (unit tested)
  scene_frame.{hpp,cpp}         QML-callable wrapper (SceneFrame)
  procedural_uav_geometry.*     QQuick3DGeometry: original twin-boom pusher UAV, one part per instance
  terrain_geometry.*            QQuick3DGeometry: seeded height field with ridges, UVs and vertex colours
  synthetic_ground.*            aerial colour and surface grain, runway markings, instanced trees and farm buildings
  polyline_geometry.*           ribbon geometry for route and trail (bounded point count)
ui/scene3d/UavScene3D.qml           View3D, environment, lights, cameras, labels
ui/scene3d/SyntheticCameraInset.qml second View3D sharing the scene: the "SYNTHETIC CAMERA" feed
ui/components/CenterCanvas.qml      selects the 3D scene or the 2D fallback
```

The main view uses Qt Quick 3D's `ProceduralSkyTextureData` (a runtime-generated sky cube map; no image files)
for the background and image-based lighting. Qt documents that this helper is derived from Godot Engine's
ProceduralSky (MIT); see [THIRD_PARTY_NOTICES](../../THIRD_PARTY_NOTICES.md).
A directional light casts shadows, and distance fog softens the mountain silhouettes.

## Frames and conventions

- Telemetry: heading/yaw in degrees clockwise from north; roll positive means the right wing is down; pitch positive means the nose is up; altitude is in metres above the origin.
- Scene: right-handed, +Y up, **East → +X, Up → +Y, North → −Z**, 1 unit = 1 m. The origin is the first observed
  aircraft position, or the first mission waypoint while waiting.
- Position: a local equirectangular approximation around the origin (`scene_position`). This is adequate for the
  ~2 km demo area and is **not** a geodetic-grade projection.
- Attitude: `eulerRotation = (pitch, −heading, −roll)` applied to a model whose nose points to −Z. Unit tests
  check the signs against the artificial horizon convention. GPU captures show the model bank and the horizon
  tilt agree in a right turn.
- Smoothing: only the chase camera's heading is filtered (a short low-pass while the heading error is small). The
  aircraft pose is drawn exactly from the latest telemetry sample.

## Cameras and states

| Mode | Description |
|---|---|
| CHASE (default) | 9.76 m behind and 3.05 m above along the heading, pitched −17° |
| ORBIT | 10°/s automatic orbit with a slight elevation bob, drag to rotate, wheel to zoom, and terrain clearance |
| NOSE | forward/down-looking camera at the nose |
| Inset | separate `View3D` with `importScene`, forward-down gimbal view, ALT/GS/HDG/time HUD, "SYNTHETIC CAMERA" label and feed-status chip |

Mode changes use an eased 0.6–0.8 s interpolation of the active camera transform (QML animations on the GUI
thread's animation driver; nothing blocks). CHASE is clamped above `terrain.heightAt + margin`. ORBIT pauses
while the user drags and resumes after inactivity.

The synthetic camera inset has three modes (`cameraInsetMode`): **normal**, **expanded** (about half of the
canvas) and **swapped**, where the camera feed becomes the main view and the aircraft view moves to the inset.
The inset's View3D renders behind an opaque NO SIGNAL cover during Waiting, so its shaders and resources are
created before the first Live frame. This removed a ~2.4 s stall at first Live.

| Telemetry state | Scene | Inset |
|---|---|---|
| Waiting | UAV parked on the runway, slow idle orbit, "NO TELEMETRY" | "NO SIGNAL" |
| Live | pose follows telemetry, propeller speed follows ground speed | moving gimbal view |
| Stale | pose frozen at the last sample, amber "STALE — LAST KNOWN" banner | "FEED STALE", frozen |

## Fallback rules

`CenterCanvas` shows the 3D scene only if 3D was compiled in, the scene graph is not using the software
renderer, `--no-3d` was not given, and the scene component loaded without error. Otherwise it shows the 2D
synthetic top view with the reason ("3D not built", "3D unavailable: software renderer", "3D disabled
(--no-3d)", or the loader error). The headless CTest environment (`QT_QUICK_BACKEND=software`) exercises the
fallback path. The GPU path is verified by real captures (see [DEMO](../DEMO.md)).

## Capture

`--capture-frames DIR` records genuine rendered frames (see `apps/ground-control/frame_capture.*` and
`capture_writer.*`):

- **Render thread.** Direct `beforeSynchronizing` and `afterRendering` handlers schedule a swapchain back-buffer readback (`QRhiResourceUpdateBatch::readBackTexture`) into one of three persistent slots. Completion arrives on the render thread one or more frames later, so readbacks are pipelined.
- **GUI thread.** Capture requests and the telemetry stamp (sim time, sequence, state, camera and inset mode) cross from the GUI thread only through a mutex. Render-thread code never touches QML or GUI objects.
- **Encoders.** Two `std::jthread` encoders flip if needed and write JPEG (quality 90) or PNG. The queue is bounded (8 JPEGs) with explicit drop accounting. Shutdown stops acceptance, drains, joins and closes `frames.csv`.
- **Measured result.** On AC power at 1920×1080: 24.4 unique FPS, 0 drops (see [DEMO](../DEMO.md)). An earlier 3.8 FPS figure came from a run forced onto the basic render loop. `scripts/run_demo.ps1` now selects the threaded loop explicitly.
- **Cinematic control.** `--camera-script`, `--inset-script`, `--capture-window`, `--capture-stale MS` and `--frameless` script the camera and inset, limit what is saved, and record the Live → Stale transition.
