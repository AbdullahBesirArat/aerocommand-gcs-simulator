# Test report

The coordinator ran the full Debug build and CTest on 2026-11-28. The build succeeded. The recorded CTest output shows **194 of 194 tests passed**, with zero failures and **35.79 seconds** of wall time.

| Environment | Verified configuration |
| --- | --- |
| OS | Windows 11 |
| Build system | CMake 4.1 and Ninja |
| Qt kit | Qt 6.8.3 with MinGW 13.1 |
| Build type | Debug |

## CTest labels

| Label | Passed |
| --- | ---: |
| unit | 104 |
| integration | 11 |
| presentation | 75 |
| system | 4 |
| **Total** | **194** |

## CTest name groups

| Name prefix or standalone test | Passed |
| --- | ---: |
| domain | 45 |
| hmi | 75 |
| application | 26 |
| document | 16 |
| telemetry | 13 |
| udp | 6 |
| mission-file | 5 |
| presentation | 4 |
| live-system | 2 |
| simulator | 1 |
| ground-control.qml-startup | 1 |
| **Total** | **194** |

The groups use CTest names. The presentation label and the `presentation` name prefix count different sets of tests.

## Quality gate

| Check | Status | Exit code | Scope or result |
| --- | --- | ---: | --- |
| Portfolio Debug build | PASS | 0 | Full Windows build |
| CTest | PASS | 0 | 194/194 passed |
| clang-format 23.1.2 | PASS | 0 | `format-check` target |
| Qt qmllint | PASS | 0 | `ground-control_qmllint` target |
| clang-tidy 22.1.8 | PASS | 0 | Manual run on all 20 `.cpp` files under `src/` and `apps/`, with no diagnostics |
| clang-tidy on `tests/` | NOT RUN | — | Test translation units were outside the manual run |
| Linux | NOT RUN | — | Build and tests |
| MSVC | NOT RUN | — | Build and tests |
| gitleaks | NOT RUN | — | Tool unavailable. The coordinator’s pattern-based grep scan of the tree and history found zero matches |
| Real UAV | NOT RUN | — | Simulation only |
| Flight certification | NOT RUN | — | No certification claimed |

Run the following PowerShell commands from the repository root. Substitute the local Qt SDK root, the tools root containing `Scripts/clang-format.exe` and `Scripts/clang-tidy.exe`, and the MinGW compiler kit directory. These are reproduction commands based on the local build cache and the documented MinGW include setup.

```powershell
$qtRoot = '<QT_ROOT>'
$toolsRoot = '<TOOLS_ROOT>'
$mingwKit = '<MINGW_KIT>'
$qtKit = "$qtRoot/6.8.3/mingw_64"
$env:PATH = "$mingwKit/bin;$qtKit/bin;$env:PATH"

cmake --preset dev -B build `
  "-DCMAKE_CXX_COMPILER=$mingwKit/bin/g++.exe" `
  "-DCMAKE_PREFIX_PATH=$qtKit" `
  "-DAEROCOMMAND_CLANG_FORMAT=$toolsRoot/Scripts/clang-format.exe"
cmake --build build --target format-check
cmake --build build --target ground-control_qmllint

$gccIncludes = "$mingwKit/lib/gcc/x86_64-w64-mingw32/13.1.0/include"
$tidyArgs = @(
  '-p', 'build',
  '--extra-arg=--target=x86_64-w64-windows-gnu',
  "--extra-arg=-isystem$gccIncludes/c++",
  "--extra-arg=-isystem$gccIncludes/c++/x86_64-w64-mingw32",
  "--extra-arg=-isystem$gccIncludes/c++/backward",
  "--extra-arg=-isystem$mingwKit/x86_64-w64-mingw32/include"
)
$sources = git ls-files -- 'src/*.cpp' 'apps/*.cpp'
& "$toolsRoot/Scripts/clang-tidy.exe" @tidyArgs @sources
```

## Showcase overhaul verification (2026-11-28)

The coordinator re-ran every gate on branch `showcase/3d-visual-overhaul` after the 3D visual overhaul. The
historical 194-test total belongs to the pre-overhaul baseline, which was re-run fresh before any change
(194/194). New tests cover the scene math, procedural geometry, launch options, simulator pacing and the 3D
fallback.

| Check | Status | Count | Evidence |
| --- | --- | --- | --- |
| Baseline build + CTest at `b838be2` | PASS | 194/194 | before any change |
| Full Debug build, Quick 3D ON | PASS | — | exit 0 |
| CTest, Quick 3D ON | PASS | 210/210 (unit 113, integration 11, presentation 82, system 4) | exit 0, about 41 s |
| Configure + build + CTest, `-DAEROCOMMAND_ENABLE_QUICK3D=OFF` | PASS | 204/204 | `objdump` shows 0 Qt Quick 3D DLL imports |
| clang-format 23.1.2 (`format-check`) | PASS | 0 | exit 0 |
| Qt qmllint 6.8.3 (`ground-control_qmllint` module target, 27 QML files) | PASS | 0 warnings | exit 0. One typed-enum change from the clang-tidy fix caused 9 warnings and was reverted with a justified `NOLINT` |
| clang-tidy 22.1.8, all 27 `.cpp` under `src/` and `apps/` | PASS | 0 | first run found 19 diagnostics in new `apps/` code. They were fixed, and the gate was re-run |
| clang-tidy on `tests/` | NOT RUN | — | outside scope, as before |
| gitleaks 8.30.1, git history (all refs) + working tree | PASS | 0 leaks | `gitleaks git --log-opts=--all`, `gitleaks dir` |
| Pattern scan for secrets and personal paths/emails, tree + history | PASS | 0 matches | regex scan |
| GPU runtime: 3D scene, Waiting → Live → Stale, capture | PASS | — | AMD Radeon (D3D11), recorded demo with both processes exiting 0 |
| Headless 3D rendering | NOT RUN | — | CTest uses the software renderer and verifies the 2D fallback instead |
| Linux, MSVC builds | NOT RUN | — | |
| Rendering FPS without capture | NOT MEASURED | — | only capture FPS (3.79) was measured |

The headless HMI tests run with `QT_QUICK_BACKEND=software`. They therefore assert that the centre canvas falls
back to 2D with the reason "software renderer". The 3D scene itself is verified by the GPU captures in
`docs/screenshots/` and [DEMO](../DEMO.md).

clang-tidy reproduction uses the same arguments as above, over
`git ls-files -co --exclude-standard -- 'src/*.cpp' 'apps/*.cpp'`.

For the standard preset workflow, see [Testing](../../TESTING.md). The [Sprint 0 verification record](SPRINT_0_VERIFICATION.md) covers an earlier revision.

## Final visual polish verification (2026-12-02)

All gates were re-run by the coordinator on the final revision of branch `showcase/3d-visual-overhaul`. The machine was on AC power (Ryzen 5 4600H, integrated Radeon, Direct3D 11).

| Check | Status | Count / value |
| --- | --- | --- |
| Configure + Debug build, Quick 3D ON | PASS | exit 0 |
| CTest, Quick 3D ON | PASS | 222/222 (unit 121, integration 11, presentation 86, system 4), 61.5 s |
| Configure + build + CTest, Quick 3D OFF | PASS | 213/213, 0 Qt Quick 3D DLL imports (`objdump`) |
| clang-format `format-check` | PASS | exit 0 |
| `ground-control_qmllint` (module target) | PASS | 0 warnings |
| clang-tidy 22.1.8, 28 `.cpp` in `src/` + `apps/` | PASS | 0 diagnostics |
| clang-tidy on `tests/` | NOT RUN | — |
| GPU runtime smoke + recorded flight | PASS | Waiting → Live → Stale. Phases observed at 5.0/25.0/55.0/75.1/95.0 s |
| Camera orientation / transitions / terrain clamp | PASS | unit + HMI tests (pure chase/orbit math, transition state, fallback chip clicks) |
| Capture lifecycle (encoder pool drain/join, bounded queue, CSV rows, option parsing) | PASS | unit tests |
| gitleaks 8.30.1, all refs + tracked tree | PASS | no leaks |
| Personal path / email pattern scan, tree + history | PASS | 0 matches |
| Media metadata (MP4, WebP, PNG) | PASS | title/comment only, no paths |
| Linux, MSVC | NOT RUN | — |

Performance (`QSG_RENDER_TIMING`, simulator `--realtime --speed 4`, CHASE, no capture, first 30 frames discarded):

| Revision | Resolution | Mean interval | FPS (mean) | p95 | Render cost |
| --- | --- | --- | --- | --- | --- |
| Before polish (`f98ed27`, AC) | 1600×900 | 16.2 ms | 61.5 | 29 ms | 11.1 ms |
| Final (AC) | 1600×900 | 18.0 ms | 55.6 | 20 ms | 13.0 ms |
| Final (AC) | 1920×1032 | 18.0 ms | 55.7 | 22 ms | 12.5 ms |
| P1 `aed36ef` vs P2 tree (battery, A/B) | 1600×900 | 77.7 / 78.5 ms | 12.9 / 12.7 | — | 66 / 72 ms |

Capture (1920×1080 frameless, speed 1, AC): 1,936 unique frames, 24.4 FPS, 0 dropped, 0 missed timer ticks. See [P3 capture report](P3_CAPTURE_REPORT.md) and [DEMO](../DEMO.md).
