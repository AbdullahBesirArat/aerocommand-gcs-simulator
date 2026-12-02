# Portfolio notes

AeroCommand demonstrates how a deterministic C++20 simulation, a binary telemetry protocol, and a Qt Quick cockpit fit together in a desktop application.

| Engineering area | Where to look |
| --- | --- |
| Dependency boundaries | The CMake targets separate Qt-free Domain and Application code from Qt Quick presentation, platform sockets, and local file handling. [Architecture](architecture/SOFTWARE_ARCHITECTURE.md) |
| Protocol and concurrency | Fixed-width telemetry encoding and decoding, CRC validation, a background UDP receiver, thread-safe snapshots, and local receipt freshness. [Live telemetry](architecture/LIVE_TELEMETRY.md) |
| Human-machine interface | Reusable flight instruments, explicit telemetry states, and a provider-independent map overlay. [HMI](architecture/HMI.md) · [Navigation](architecture/NAVIGATION.md) |
| State and file boundaries | Validated mission values, stable waypoint identities, baseline-based dirty state, strict V1 JSON, and safe local file replacement. [Mission editor](architecture/MISSION.md) · [Mission Document V1](architecture/MISSION_DOCUMENT.md) |
| Real-time 3D (optional) | Procedural `QQuick3DGeometry`, texture and instancing generated in C++ with no third-party assets. Telemetry-driven attitude in a documented ENU frame, multiple cameras with eased transitions, a second real-time synthetic camera view, a 2D fallback, and a CMake option that isolates the GPL-licensed Qt Quick 3D module. [3D scene](architecture/SCENE3D.md) |
| Rendering pipeline and threads | Render-thread QRhi swapchain readback with a pipelined readback ring, a bounded `std::jthread` encoder pool with drop accounting, and per-frame timestamps. This raised genuine capture from 3.8 to 24 FPS at 1080p, and each step was measured. [Capture report](testing/P3_CAPTURE_REPORT.md) |
| Verification | Tests cover domain rules, codec and UDP behavior, mission file handling, the Qt presentation, and executable startup. [Test report](testing/TEST_REPORT.md) |

The [local demo](DEMO.md) shows telemetry flowing from the console simulator to Ground Control, walks through a local mission edit, export and reimport, and reproduces the showcase video from a scripted capture.