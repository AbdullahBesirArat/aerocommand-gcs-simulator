# P3 capture and cinematic tooling

Local development changes remain uncommitted. Simulation only; no external assets or changes to the Qt-free core.

## Power and method

The starting brief reported battery power. The requested `Get-CimInstance Win32_Battery` query was attempted but access was denied in this environment. Windows `GetSystemPowerStatus` instead reported **ACLineStatus=1 (AC connected)**, including at both ends of every controlled run below. These results are AC results, not battery results. No comparison is made with the earlier ~12.8 FPS battery measurements or the historical 3.79 FPS capture whose power state is unverified.

The controlled baseline executable uses the committed `HEAD` frame_capture implementation (one readback, one JPEG encoder, quality 85), rebuilt with the same current launcher, scene and map. A no-op metadata setter permits the current launcher to call that old implementation. Its source was read with `git show`; P3 sources were restored immediately after building the separate executable. No git checkout/reset/commit operation was used. The baseline encoder has no CSV support. All captures use 1600x900, chase, a requested 24 capture FPS, and simulator speed 4 unless stated otherwise. Expensive build/test/tidy work was finished before these controlled runs. Distinct frames are SHA-256-distinct JPEG files; unique FPS divides that count by the logged capture-active wall duration, rather than the requested timer rate.

The external helper `perf_measure.sh` was used with `QSG_RENDER_TIMING=1`; its stale exit delay was locally extended to 4000 ms so its scheduled Stale snapshot could complete. Render intervals exclude its first 30 samples, but still include Waiting/Live/Stale and are not isolated steady-state GPU costs. Requested 24 FPS uses the existing integer 41 ms timer interval (approximately 24.39 timer requests/s). Actual rates below are measured.

## Controlled throughput

| Version | Saved / distinct | Unique FPS | Drops / queue drops | Missed ticks | Render interval mean / p95 |
|---|---:|---:|---:|---:|---:|
| Previous capture implementation, threaded | 552 / 539 | 21.80 | 0 / 0 | 51 | 19.5 / 25 ms |
| P3 pool + readback ring, before inset warm-up | 544 / 531 | 21.47 | 2 / 0 | 57 | 19.8 / 28 ms |
| Final P3, including inset warm-up | 601 / 585 | 23.66 | 0 / 0 | 2 | 18.4 / 29 ms |

These single runs show the warm-up change removes missed startup capture opportunities; they do not establish that the encoder pool alone improves throughput. JPEG quality increased from 85 to 90. Mean JPEG size increased from 201,668 bytes in the controlled baseline to 247,352 bytes in final P3. Final P3 wrote 601 matching CSV rows. All runs used D3D11 on AMD Radeon Graphics and the threaded loop. The rendering p95 did not improve.

Current-code no-capture measurement on the same recorded AC state: mean interval **18.4 ms**, median **16.0 ms**, p95 **22.0 ms** (54.3 FPS by mean interval); mean sync/render/swap cost 13.4 ms. Capturing measured the same 18.4 ms mean and 16.0 ms median, with p95 increasing to 29.0 ms and mean sync/render/swap cost 13.6 ms. This does not establish an improvement in rendering FPS; capture increased tail latency in this sample. For the no-capture check, the external helper waited ten seconds after the socket's Listening line to allow cold scene initialization, because that line does not mean the normal window has rendered. The earlier three-second no-capture attempt overlapped cold initialization and is excluded from this comparison. Evidence: logs/p3-warm-ready-normal-perf.txt.

## First-Live stall

The historical launch transcript explicitly set `$env:QSG_RENDER_LOOP='basic'` before `run_demo.ps1` (`logs/codex-m3b.log`, line 5389 in the external work directory). Capture did not inherently require the basic loop. The application now defaults to threaded when no override is set, and `run_demo.ps1` explicitly selects threaded and restores the caller's environment afterward.

The remaining first-Live delay was independent of that setting. Before warm-up, `QSG_RENDER_TIMING` recorded a 2348 ms scene preprocessing pass and a 2403 ms GUI sync wait when the inset became visible. The inset's second View3D and MultiEffect layer were disabled throughout Waiting. It now renders behind an opaque NO SIGNAL cover during Waiting, so resource and shader creation happen before the capture launcher announces Listening. The Waiting cover preserves the visible NO SIGNAL state.

In the final 4x check, Climb was observed at **T+5.1**, and the T+8 snapshot was requested and visually verified at **T+8.2**, compared with Climb T+9.0 in the controlled old capture run and T+10.0 in P3 before inset warm-up. The largest Live GUI polling gap was **166 ms**. Cold startup still performs about six seconds of rendering initialization before Listening on this machine; this work has been moved before the simulator starts, not eliminated.

## Speed-1 cinematic runs

Both runs use `--capture-window 20-35`, camera script `0:orbit,22:nose,28:chase`, inset script `0:normal,24:expanded,30:swapped,34:normal`, snapshots at 8,25,35, and `--exit-after-stale 4000`. Waiting T=0 scripting and the Stale snapshot/exit were exercised. Frames outside the window were not saved as JPEGs; snapshots outside it still worked.

| Resolution / mode | Saved / distinct | Unique FPS | CSV rows | Drops / missed ticks | Mean JPEG | Sim range | Max Live poll gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1600x900, windowed | 368 / 364 | 24.12 | 368 | 0 / 0 | 239.2 KiB | 20.0–35.0 | 123 ms |
| 1920x1080, frameless at (0,0) | 366 / 363 | 24.19 | 366 | 0 / 0 | 318.2 KiB | 20.0–34.9 | 133 ms |

Both manifests contain all three camera modes and all three inset modes. Every indexed JPEG had exactly one CSV row, unique indexes, and matching filenames. CSV rows can finish out of order because two encoders run concurrently. The assembler sorts by wall_ms; sim_time_s and sequence are the telemetry snapshot synchronized into the rendered frame. Wall milliseconds are monotonic elapsed time measured at render synchronization, not JPEG-write completion. Repeated telemetry sequence/time values are expected between 10 Hz telemetry updates.

| Phase | Profile | GUI at 1600x900 | GUI at 1920x1080 |
|---|---:|---:|---:|
| Climb | 5.0 | 5.0 | 5.0 |
| Cruise | 25.0 | 25.1 | 25.0 |
| Turn (GentleTurn) | 55.0 | 55.0 | 55.1 |
| Descent | 75.0 | 75.0 | 75.1 |
| Landed | 95.0 | 95.0 | 95.0 |

All timestamps above are simulation seconds observed by the GUI poll, not interpolated profile labels. The final JPEG dimensions were checked as exactly 1600x900 and 1920x1080. The first frameless experiment exposed a decoration-transition sizing issue (1936x1100); setting flags before native creation and reapplying client geometry corrected it.

## Implementation and lifecycle

- Three persistent QRhi readback slots record swapchain readbacks on the render thread through direct beforeSynchronizing/afterRendering handlers. Requests and telemetry stamps cross from the GUI through a mutex. Render callbacks do not access telemetry, QML, or other GUI objects.
- Completed QByteArray allocations back QImages until encoding finishes. BGRA8 uses native RGB32 directly, avoiding the old per-frame rgbSwapped conversion. Vertical flipping, JPEG encoding and PNG encoding run on workers.
- Two std::jthread encoders start before Live. JPEG capacity is eight outstanding frames, with explicit drop accounting and a finite separate snapshot allowance. Shutdown stops acceptance, drains pending work, joins both workers, and closes the CSV. Repeated finish is safe.
- No grabWindow or explicit QRhi::finish is used in the capture path. The RHI backend may still synchronize readbacks internally; this is not a promise of zero GPU stalls on every backend.
- New launch flags validate ordered finite nonnegative script times, known modes, duplicate/missing options, and at most ten ascending inclusive disjoint capture windows. Camera changes use the existing smooth QML transition path. Frameless flags apply before native window creation and set the client rectangle to the requested size at (0,0).
- encode_demo.py uses manifest wall timestamps for variable frame durations, including gaps between capture windows. Legacy directories without a CSV retain constant-FPS behavior. Preview durations aggregate skipped frames. MP4 input uses a millisecond concat timeline and repeats frames at the requested output FPS; no interpolation is introduced. Final-frame duration is estimated from the median observed interval.
- The map gets a separate opaque square texture variant: muted colors, field rows retained, less rounded and less uniformly distributed forests, no wavy foothill transition, a crisp extent border and neutral outside fill. The existing 3D terrain texture and forest instancing are unchanged. The synthetic-geography label remains visible.

## Validation

- `scripts/build_and_test.sh p3`: configure 0, build 0, **221/221 tests passed**. After the final initial-window-flags adjustment, Ground Control was rebuilt and its startup test passed again.
- `scripts/tidy.sh p3-tidy`: **0 diagnostics, exit 0**; the subsequently adjusted main.cpp also passed a targeted tidy run with 0 diagnostics.
- `ground-control_qmllint`: **0**; `format-check`: **0**; `git diff --check`: **0**.
- Added headless tests for writer destruction/drain/join, bounded drop accounting, snapshot preservation under JPEG backpressure, one manifest row per saved JPEG, repeat finish, and strict cinematic option parsing.
- Timestamp assembler checks covered legacy cadence, out-of-order CSV, variable durations and unsafe filename rejection. A real ffmpeg encode verified a 450 ms timeline becomes 14 output frames at 30 FPS (467 ms, the expected output-frame rounding).
- All real applications and simulators exited with status 0. PNGs were inspected for view content and dimensions. Measured JPEG files were deleted afterward; logs, CSVs, measurements and selected PNGs remain outside the repository.

## Changed files

- CMakeLists.txt; apps/ground-control/CMakeLists.txt; tests/CMakeLists.txt
- apps/ground-control/capture_writer.hpp and capture_writer.cpp (new)
- apps/ground-control/frame_capture.hpp and frame_capture.cpp
- apps/ground-control/launch_options.hpp and launch_options.cpp
- apps/ground-control/main.cpp
- apps/ground-control/scene3d/synthetic_ground.hpp and synthetic_ground.cpp
- ui/maps/SyntheticBackdrop.qml; ui/scene3d/SyntheticCameraInset.qml
- scripts/run_demo.ps1; scripts/encode_demo.py
- tests/presentation/capture_writer_test.cpp (new); tests/presentation/launch_options_test.cpp
- docs/testing/P3_CAPTURE_REPORT.md (this report)

## Evidence and limitations

Evidence root: a local evidence folder outside the repository (logs and PNG snapshots are not committed).
Controlled logs: `logs/p3-{baseline,after,warm-after}-perf.txt`, corresponding `logs/perf-p3-*/gc.{out,err}`, and frame statistics in `logs/p3-*-frames.txt` / `capture/p3-*/measurement.json`.
Eight selected PNGs were retained across the final runs. An additional 24 JPEGs left by the interrupted session under capture/p3-baseline/frames were separately counted/hashed and deleted; their unverified power/timing results are not used in comparisons.

Final cinematic evidence: `logs/p3-warm-{1600x900,1920x1080}-run.log`, `capture/p3-warm-{1600x900,1920x1080}/ground-control.stdout.log`, and each `frames/frames.csv`.

Battery performance has not been revalidated because the available live power API reports AC. These are individual local runs, not a broad hardware benchmark. Snapshot/geometry/resource changes can still cause short rendering spikes. CSV simulation timestamps have the GUI's 100 ms polling granularity; wall_ms reflects each actual render synchronization. The renderer and file system can impose further limits under different power, temperature or storage conditions.
