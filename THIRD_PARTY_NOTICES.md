# Third-party notices

AeroCommand’s source license status is recorded in the [README](README.md#license-status). The project’s MIT license applies only to AeroCommand’s own code. Third-party components retain their own license terms.

| Component | Version and use | License |
| --- | --- | --- |
| Catch2 | 3.8.1 exactly, test framework | Boost Software License 1.0 (BSL-1.0) |
| nlohmann/json | 3.11.3 exactly, private dependency of the mission document codec | MIT |
| Qt | CMake requests 6.8 or newer for the desktop build. The verified build used 6.8.3. | Qt open-source terms depend on the module. Check the applicable LGPLv3 or GPL terms for each module and the notices shipped with the kit. Qt also offers commercial licensing. |
| Qt Quick 3D (optional) | Used only when `AEROCOMMAND_ENABLE_QUICK3D=ON` and the module is installed. The verified build used 6.8.3. | `LicenseRef-Qt-Commercial OR GPL-3.0-only`, per the kit SBOM `qtquick3d-6.8.3.spdx`. A binary that links it under the open-source licence must be distributed under GPLv3 terms. Configure with `-DAEROCOMMAND_ENABLE_QUICK3D=OFF` to build without it. Its runtime dependency Qt Shader Tools bundles glslang (BSD-3-Clause / Apache-2.0 / GPL-3.0-or-later WITH Bison-exception-2.2 and others; see `qtshadertools-6.8.3.spdx`). |
| Godot Engine ProceduralSky (via Qt Quick 3D Helpers) | Qt's `ProceduralSkyTextureData`, used for the 3D sky and light probe, is documented by Qt as derived from Godot Engine's ProceduralSky (https://doc.qt.io/qt-6/qtquick3d-attribution-proceduralsky.html). It is part of the Qt Quick 3D binaries, not AeroCommand source. | MIT (Godot Engine contributors). It ships inside Qt Quick 3D; keep Qt's attribution when distributing binaries. |

The version declarations are in the [root CMake file](CMakeLists.txt), [test CMake file](tests/CMakeLists.txt), and [mission document CMake file](src/infrastructure/CMakeLists.txt). Refer to the installed packages or pinned release archives for their copyright and license texts.

## Assets

AeroCommand ships **no third-party 3D models, textures, HDRIs, fonts, images, audio or video**. The UAV airframe, terrain, ground texture, trees, runway and synthetic camera feed are generated at runtime by AeroCommand's own MIT-licensed code (see [3D scene](docs/architecture/SCENE3D.md)). Screenshots and demo previews in `docs/` are captures of this application rendering that synthetic content. The demo MP4s were encoded locally with FFmpeg/x264 (GPL build from the `imageio-ffmpeg` 0.8.2 wheel). The encoder is a local tool only and is not included in or required by the repository. The showcase video's captions rasterise the Windows Segoe UI system font into the frames; the font itself is not redistributed. The videos have no audio track. The UI references the Segoe UI and Consolas system fonts by name only and does not bundle them.

## Maps

The optional online map uses OpenStreetMap data, which is available under the Open Database License (ODbL). Keep OpenStreetMap and the applicable tile-provider attribution visible and follow the provider’s terms. The online background is **off by default** and is enabled only with `--online-map`. No tiles are bundled, cached into the repository or prefetched, in line with the [OSMF Tile Usage Policy](https://operations.osmfoundation.org/policies/tiles/). [Navigation design](docs/architecture/NAVIGATION.md)
