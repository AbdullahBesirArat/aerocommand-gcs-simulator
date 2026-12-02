# Developer guide

## Toolchain

Use CMake 3.24+, Ninja, C++20, and Qt 6.8+ Core/Gui/Qml/Quick/QuickControls2/QuickDialogs2/Location/Positioning development packages
and Qt Test for presentation tests.
Qt Quick 3D (with Shader Tools) is optional. When it is found, the 3D scene is built
(`AEROCOMMAND_ENABLE_QUICK3D`, default `ON`). Pass `-DAEROCOMMAND_ENABLE_QUICK3D=OFF` for a build without it. Qt Quick 3D is
licensed GPL-3.0-only or commercially; see [3D scene](architecture/SCENE3D.md) and [third-party notices](../THIRD_PARTY_NOTICES.md).
The demo capture scripts (`scripts/run_demo.ps1`, `scripts/make_cinematic.py`) additionally need Python 3 with Pillow,
and FFmpeg for MP4 output. See [DEMO](DEMO.md).
The editor imports Qt Quick Controls Basic directly; no global style override is needed.
Use a Qt kit and compiler built for the same architecture and ABI. For example,
Qt 6.8.3 `mingw_64` uses MinGW 13.1 on Windows. Do not combine MSVC Qt binaries
with MinGW. Do not copy Qt or compiler binaries into source control.

### Windows / PowerShell

Adjust these example paths to your installation:

```powershell
$env:PATH = "C:/Qt/Tools/mingw1310_64/bin;C:/Qt/6.8.3/mingw_64/bin;$env:PATH"
$env:CMAKE_PREFIX_PATH = 'C:/Qt/6.8.3/mingw_64'
cmake --preset dev -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe
cmake --build --preset dev --parallel 4
ctest --preset dev
./build/dev/apps/simulator/simulator.exe
./build/dev/apps/ground-control/ground-control.exe
```

Ninja and CMake must also be on PATH. Compiler runtime DLLs and Qt DLLs are resolved
from PATH for this development build. Qt plugins and QML imports come from that
same kit. Do not mix another kit's `QT_PLUGIN_PATH` or `QML_IMPORT_PATH` into the
environment. Run from a configured shell; a distributable package is not provided.

For MSVC, use its developer shell and the matching Qt MSVC kit. Keep a different
build directory per compiler; do not reuse a configured MinGW cache for MSVC.
Local `CMakeUserPresets.json` is ignored and can hold private kit paths.

### Linux / shell

Install a C++20 compiler, CMake, Ninja, and Qt 6.8+ development packages with Qt
Quick/QML runtime imports and platform plugins. Distribution package versions vary;
use a matching Qt SDK if the distribution Qt is older than 6.8.

```sh
export CMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/gcc_64"
export PATH="$CMAKE_PREFIX_PATH/bin:$PATH"
cmake --preset dev
cmake --build --preset dev --parallel 4
ctest --preset dev
./build/dev/apps/ground-control/ground-control
```

Native UI launch requires a working X11 or Wayland desktop and its Qt platform
plugin dependencies. Automated CTest uses offscreen software rendering. Linux
portability is intended; it must be verified on an actual Linux host before claiming
Linux support as tested.

## Tests and dependencies

CTest is enabled by default. Catch2 3.8.1 is first searched as an installed CMake
package, then fetched from a pinned release URL with a SHA-256 check into the build
tree. First configure needs HTTPS access if Catch2 is absent. No external network connection
is needed at test runtime; Sprint 2 integration tests use localhost UDP.

For offline builds, install Catch2 3.8.1 and set its prefix or `Catch2_DIR`, then
configure with `-DAEROCOMMAND_FETCH_TEST_DEPENDENCIES=OFF`. Alternatively point
`FETCHCONTENT_SOURCE_DIR_CATCH2` at a pre-extracted, trusted 3.8.1 source directory.
Missing test dependencies are an error, not a reason to disable tests.

If a CMake distribution cannot find the system's trusted CA certificates, pass
`-DCMAKE_TLS_CAINFO=/path/to/trusted/cacert.pem` during configuration. Keep TLS
verification enabled; this is an environment correction, not a project dependency.

```sh
cmake --preset core
cmake --build --preset core --parallel 4
ctest --preset core
ctest --preset dev -L unit
ctest --preset dev -L system
```

The unit suite retains the nonzero identity and constexpr/type-safety tests and
adds position, attitude, velocity, sensor validation, motion, profile transitions,
fixed-step repeatability, and application output tests. Pure model/freshness tests use explicit time and no sleeps. Worker lifecycle tests
use condition variables with bounded deadlines. UDP integration tests use bounded
receive timeouts, never sleeps. The system suite exercises simulator stdout and QML rendering.
Use `ctest --preset dev -V` for diagnostics.
The integration suite exercises Windows UDP loopback on ephemeral ports, with
10-second CTest limits. Run it with `ctest --preset dev -L integration`.

The simulator now computes a full 95-second synthetic flight at 10 Hz and prints
96 snapshots, at simulated times 0 through 95 seconds. It is deliberately unpaced:
simulated duration does not equal execution duration. See
[the simulator model](architecture/SIMULATOR.md) for phases, units, and limitations.
The executable remains a thin composition root. `simulator --udp 127.0.0.1 14550`
adds 951 unpaced telemetry datagrams (initial state plus 950 steps). Start a receiver
first; UDP delivery is best-effort. Invalid options, invalid ports, encoding errors,
and socket failures produce diagnostics and a nonzero exit. Ground Control now displays received telemetry.
See [the protocol specification](protocols/TELEMETRY_PROTOCOL.md).

`ground-control --smoke-test` exits successfully after rendering a frame and fails
after ten seconds without one. CTest adds a twenty-second process timeout. A normal
launch stays open until the user closes the window. To validate native rendering,
run the smoke mode without `QT_QPA_PLATFORM=offscreen` or `QT_QUICK_BACKEND=software`.

## Formatting and analysis

Install clang-format and clang-tidy outside the repository; reconfigure after
adding them to PATH, or set `AEROCOMMAND_CLANG_FORMAT` and `AEROCOMMAND_CLANG_TIDY`
to their executable paths. The checked-in style follows LLVM with four-space
indentation and a 100-column limit. Add new owned C++ files to the explicit root
CMake formatting list.

```sh
cmake --build --preset dev --target format
cmake --build --preset dev --target format-check
cmake --build --preset dev --target ground-control_qmllint
cmake --preset dev -DAEROCOMMAND_ENABLE_CLANG_TIDY=ON
cmake --build --preset dev --clean-first --parallel 4
```

clang-tidy runs on first-party compiled targets only, not Catch2. The configuration
enables analyzer, bug-prone, performance, and selected modernization checks; emitted
warnings fail the analysis. Qt-generated sources in the presentation target may
also be seen by build-integrated analysis. Never suppress an actual project failure
just to get a passing result.

`tests/.clang-tidy` disables only `bugprone-throwing-static-initialization` for
Catch2's framework-owned `TEST_CASE` registration. Production code retains the
check. Project header filtering excludes downloaded framework headers; system
headers can still produce suppressed diagnostic counts in clang-tidy's summary.

The four validated state constructors have local, explained
`bugprone-easily-swappable-parameters` exceptions for conventional scalar ordering.
This avoids one-field wrappers for every angle and sensor reading. Other checks
remain enabled; validation rejects invalid ranges and non-finite measurements.
The `AircraftState` block exception covers only its parameter list, not validation
code. The other three exceptions apply to individual constructor signature lines.
Four negative enum checks (two Domain, two protocol) intentionally cast unknown
enumerator values; their
specific analyzer warning is suppressed at those test lines so the rejection
behavior can be exercised. The header filter includes owned test helpers too.

On Windows, a standalone clang-tidy may not infer MinGW's C++ standard-library
search paths. Use a clang-tidy compatible with your compiler or explicitly provide
its target and system include paths for a manual `clang-tidy -p build/dev` run.
Record any unsupported analysis separately from successful compilation. The
`compile_commands.json` generated for Ninja supplies project flags and includes.
Analyze all owned translation units, including the new compiled Domain/Application
libraries, Telemetry/Udp, and all owned test executables. The earlier Sprint 0 verification command
lists only files that existed in that sprint. Do not analyze downloaded Catch2
implementation files as if they were owned project code.

## Review and commit

Before committing, build all targets, run CTest, formatting and QML lint, run
available static analysis, and review dependency direction. After corrections,
rebuild and rerun tests. Verify that `git status --short --untracked-files=all`
contains no `build/`, downloaded dependencies, or local SDK binaries.

Keep source files and CMake scripts in version control. Keep generated outputs in
`build/` (ignored). No PostgreSQL, Docker services, media libraries, simulation,
telemetry, maps, mission planning, or dashboard belongs to Sprint 0.

## Sprint 3 live monitor

Start Ground Control first (`ground-control --listen 127.0.0.1 14550`), then run
`simulator --udp 127.0.0.1 14550` in a second configured shell. Expected states are
Waiting -> Live -> Stale. The simulator is unpaced, so Live is brief; no real-time
95-second run is required. Missing data does not prevent UI startup.

Ports 0..65535 are accepted; zero requests an ephemeral port, printed as
`Listening ADDRESS:PORT`. Numeric IPv4 only; default is loopback. Invalid CLI
syntax exits nonzero. Address/bind errors open a Stopped UI displaying the error
and return nonzero when it closes. `--smoke-test --listen 127.0.0.1 0` checks a
rendered frame without port contention. `--verify-telemetry --listen 127.0.0.1 0`
requires Waiting, Live, then Stale within ten seconds and checks rendered QML
state/altitude/sequence/simulation-time bindings in Live and Stale frames; direct
simulator publishing to the printed port. Both modes close the window and report
receiver shutdown time. The timer context is destroyed before its captured state.

`presentation-tests` exists only in the full Qt build. `live-udp-tests` runs in
both builds and sends a controlled small set of simulator snapshots through OS
UDP to the actual Application service. It does not assume all 951 unpaced packets
will survive. Worker tests prove timeout classification, malformed recovery,
fatal-error visibility, idempotent stop, and join-before-source-destruction.
See [live telemetry design](architecture/LIVE_TELEMETRY.md).

## Sprint 4 instrument verification

`hmi-tests` builds only with Ground Control enabled. It loads the production QML
sources using a QGuiApplication/Catch2 runner; Qt Quick Test is not an added
dependency. Ground Control separately compiles its QML cache and exercises that
path in its runtime smoke/verification modes. CTest uses offscreen software
rendering. Run:

```sh
ctest --preset dev -L presentation --output-on-failure
cmake --build --preset dev --target hmi-tests_qmllint ground-control_qmllint
```

Set `AEROCOMMAND_RENDER_ARTIFACT_DIR` to an ignored directory such as
`build/dev/hmi-frames`, then run `hmi-tests` to save PNGs for visual review. Frames
cover Waiting/Live at four desktop sizes, attitude extremes, north wrap and
simulator phase samples. Never commit those PNGs. Native Windows rendering can
be checked by running the same executable with offscreen/software variables unset.
Windows CTest derives `QT_QPA_FONTDIR` from `WINDIR/Fonts` for the offscreen
plugin; this adds no private kit path. When running `hmi-tests` manually with
offscreen rendering, set that variable to your system font directory too.
Tests use bounded event-loop deadlines, real OS UDP, and deterministic selected
simulator states. They do not assume the GUI displays every unpaced datagram.
`--verify-telemetry` checks all instrument bindings during the actual simulator
executable's Waiting→Live→Stale run. Component contracts and conventions are in
[HMI design](architecture/HMI.md).

## Sprint 5 navigation verification

Install Location and Positioning matching the existing Qt kit before configuring.
See [navigation design](architecture/NAVIGATION.md) for the isolated 6.8.3 module
installation used during Windows development. No kit paths are committed.

`hmi-tests` now includes navigation model, provider-free geographic map, pointer
interaction, layout and UDP-to-map tests. Production resources still compile QML
caches. Both QML lint targets cover the map and marker files. CTest startup passes
`--offline-map`, and HMI fixtures disable the OSM background, so automated test
results do not depend on Internet/DNS/provider uptime. Runtime `--smoke-test` without
that flag exercises the real OSM composition; it does not assert successful tiles.

Use the existing render artifact variable only with a directory under `build/`.
Inspect native frames as well as offscreen item geometry. Native 1920x1080 tests
may need a temporary DPI scale to fit the available desktop; record that adjustment.
Keep generated test frames, QML caches, tool installs and runtime logs out of Git.

The existing `--verify-telemetry` path checks navigation coordinates after the same
completed telemetry refresh used by the instruments. The new UDP map test also
checks Stale recovery, session-origin retention and bounded display history.
Telemetry reception remains best effort; map trail samples the GUI's latest values,
not every datagram. Background failure does not change the telemetry badge.

For a manual native attribution audit only, set `AEROCOMMAND_AUDIT_OSM=1` and run
`hmi-tests "Navigation cockpit*"`. This opt-in checks the real provider copyright
item bounds at all desktop sizes; save frames under `build/` to inspect the actual
notice. CTest explicitly resets this variable to 0 so its tests stay provider-free.
Do not interpret provider initialization or attribution as successful tile delivery.

## Sprint 6 mission verification

Domain/Application tests include mission
validation, independent spherical distance vectors and demonstration/read-model
checks; these run in both full and Qt-free core builds. HMI tests add Qt model/view
contract checks (including QAbstractItemModelTester and maximum-size replacement),
actual geographic mission items, pointer read-only behavior and telemetry/layout
independence. Run the existing full/core build/test presets and both QML lint targets.

Production embeds MissionSummary and WaypointMarker along with NavigationMap.
`ground-control --offline-map --smoke-test --listen 127.0.0.1 0` checks the composed
demo without provider traffic; run from an empty directory to check resources.
The smoke hook also enables the local editor and verifies its compiled QML panel,
adapter binding, latitude field and Revert control in a rendered frame. It makes no
mission changes. Ordinary application startup leaves editing disabled.
Native screenshot checks should keep artifacts under ignored `build/` directories.
Sprint 5's scoped OpenGL stress-verification and OSM availability limitations remain.
The complete native HMI screenshot suite includes 126 horizon stress frames and
can exceed a one-minute aggregate deadline. Use a bounded 120-second budget for
that manual all-case audit and report timeouts separately. This does not change
CTest's individual offscreen test timeouts or disable any assertions.

Mission IDs, bounds, ordering, role units and loading boundaries are documented in
[Mission design](architecture/MISSION.md). MissionViewModel remains read-only.
The demo's fixed route is not uploaded or used to steer the simulator.

## Sprint 7 editing verification

Qt Quick Controls 2 and its Basic QML module supply editor widgets. Core tests cover
immutable Domain edits, failed-edit rollback, typed errors, baseline replacement,
dirty round trips, route updates and deterministic IDs including UINT32_MAX.
Presentation tests cover stable-ID selection, reset/persistent index semantics and
Fatal-mode QAbstractItemModelTester. Provider-free map tests use actual QTest mouse
click/drag and keyboard events; capacity and invalid text must preserve mission data.
The editor scrolls at every supported size while errors remain outside the scroll area.

Use EDIT MISSION, then select a marker or list row. Apply changes the stable ID's
fields; Up/Down use final ordered rows. Append adds manual fields. Add WP on map
uses one-shot placement (40 m, 15 m/s, PASS). Failed placement retains mode for retry
or Cancel. Marker clicks only select. Revert restores the adopted baseline and clears
selection; Reset demo adopts the original demo. Local changes disappear on close.
Sprint 8 adds separate explicit local file controls. Editing itself still performs
no aircraft transmission or execution.

Run fresh full/core configure, all targets/tests, format-check, both qmllint targets
and clang-tidy after changes. Keep native screenshots/logs in ignored build directories.

## Sprint 8 mission document verification

The Infrastructure codec uses nlohmann/json 3.11.3 (exact package or version/hash
pinned FetchContent). `AEROCOMMAND_FETCH_DOCUMENT_DEPENDENCIES=OFF` requires that
installed exact package. Offline builds may supply a previously verified release
source with `FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON`; keep dependency sources under
ignored build/ or an external cache. TLS must remain enabled. If a CMake distribution
lacks a usable certificate bundle, supply a trusted bundle with `CMAKE_TLS_CAINFO`
in local configuration; never commit machine-specific certificate/SDK paths.

Core includes mission-document-tests and does not locate Qt. Full adds the QtCore
local file adapter, local-mission-file-tests, document ViewModel and Qt Quick Dialogs.
Golden bytes, roundtrip/strict schema, escaped duplicate keys, UTF-8, uint32 IDs,
precision, locale, 256/257 count and bounds are covered. Temporary directories
contain file tests; no Desktop path is baked into them. Presentation tests verify
dirty cancel/confirm, failed dirty imports, export/reimport, model consistency,
dialog cancellation, supported resolutions and telemetry/navigation separation.

Use IMPORT/EXPORT in the scrollable editor. Export does not mark dirty edits clean.
Imported content is passive data only. QSaveFile direct-write fallback is disabled;
safe replacement is not a power-loss durability claim. See
[Mission document architecture](architecture/MISSION_DOCUMENT.md).
