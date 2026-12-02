# Sprint 0 verification

Verified on Windows on 2026-10-02. Linux and MSVC were not executed.

## Environment and outcome

| Check | Result |
| --- | --- |
| CMake / Ninja | 4.1.0 / 1.13.1 |
| Full build compiler | Qt MinGW 13.1.0, x86_64 |
| Qt | 6.8.3, Core/Gui/Qml/Quick detected |
| Additional Qt-free compiler | Existing MinGW GCC 15.2.0 |
| Full build | All targets built successfully |
| Full CTest | 5/5 passed after review fixes |
| Qt-free build and CTest | Built successfully; 4/4 passed |
| Native QML smoke launch | Rendered a frame; exit 0 |
| Normal native launch | Window title `AeroCommand — Sprint 0`, nonzero native handle |
| Normal window close | Clean exit 0 |
| clang-format 23.1.2 | All four owned C++ files passed |
| Qt qmllint | Passed |
| clang-tidy 22.1.8 | Three owned translation units and included domain header passed |
| Git exclusions | Build cache, compile database, test binary and local presets ignored |

## Reproduce this host's commands

Replace the placeholders with the local Qt SDK root and development tools root.
The Qt SDK and development tools live outside the repository. General installation
instructions are in the developer guide.

```powershell
$qtRoot = '<QT_ROOT>'
$toolRoot = '<TOOL_ROOT>'
$kit = "$qtRoot/Tools/mingw1310_64"
$env:PATH = "$kit/bin;$qtRoot/6.8.3/mingw_64/bin;$toolRoot/Scripts;$env:PATH"

cmake --preset dev `
  "-DCMAKE_CXX_COMPILER=$kit/bin/g++.exe" `
  "-DCMAKE_PREFIX_PATH=$qtRoot/6.8.3/mingw_64" `
  "-DCMAKE_TLS_CAINFO=$toolRoot/Lib/site-packages/certifi/cacert.pem"
cmake --build --preset dev --parallel 6
ctest --preset dev
cmake --build --preset dev --target format-check ground-control_qmllint
./build/dev/apps/simulator/simulator.exe
```

The following manual analysis used the generated compile database with explicit
MinGW system include paths, because this standalone clang-tidy defaults to a
different Windows compiler environment:

```powershell
$argsTidy = @(
  '-p', 'build/dev',
  '--extra-arg=--target=x86_64-w64-windows-gnu',
  "--extra-arg=-isystem$kit/lib/gcc/x86_64-w64-mingw32/13.1.0/include/c++",
  "--extra-arg=-isystem$kit/lib/gcc/x86_64-w64-mingw32/13.1.0/include/c++/x86_64-w64-mingw32",
  "--extra-arg=-isystem$kit/lib/gcc/x86_64-w64-mingw32/13.1.0/include/c++/backward",
  "--extra-arg=-isystem$kit/x86_64-w64-mingw32/include"
)
& "$toolRoot/Scripts/clang-tidy.exe" @argsTidy `
  apps/ground-control/main.cpp apps/simulator/main.cpp tests/unit/vehicle_id_test.cpp
```

No first-party diagnostics remained. clang-tidy reported suppressed framework and
system-header warnings; those counts are not claimed to be zero. The test-only
Catch2 static-registration exception is documented in `tests/.clang-tidy`. This
was a manual analysis run, not a claim that build-integrated clang-tidy was tested
with every Windows compiler configuration.

Native launch verification used PowerShell `Start-Process -PassThru`,
`WaitForInputIdle`, `MainWindowHandle`, `MainWindowTitle`, `CloseMainWindow`, and
`WaitForExit`. A separate `--smoke-test` process, without offscreen/software
overrides, wrote `AeroCommand QML frame rendered.` and exited 0. Local native smoke
logs are in the ignored `build/dev/` directory. No screenshot or pixel-level
visual inspection is claimed.

For the independently compiled core, the environment used the pre-existing GCC
15.2 installation rather than the Qt toolchain:

```powershell
$env:PATH = "C:/mingw64/bin;$env:PATH"
cmake --preset core `
  "-DCMAKE_TLS_CAINFO=$toolRoot/Lib/site-packages/certifi/cacert.pem" `
  "-DAEROCOMMAND_CLANG_FORMAT=$toolRoot/Scripts/clang-format.exe"
cmake --build --preset core --parallel 6
ctest --preset core
```

The core compile database was also inspected: the domain test compile command
contains no Qt includes or definitions. Layer CMake files were reviewed for inward
linkage and absence of Qt in Domain. Both build/test sequences were rerun after
source and CMake review corrections.

## Problems encountered and corrections

- The workspace was empty and had no Git repository. Initialized branch `main`;
  no existing files were overwritten and no commit was made.
- No usable local Qt kit was found. Installed Qt 6.8.3 and its matching MinGW 13.1
  outside the repository using aqtinstall 3.3.0. The first mirror timed out;
  `https://ftp.fau.de/qtproject` succeeded. Hash verification remained enabled.
- An existing Python 3.10 executable could not run on this host. Used the bundled
  Python 3.12 runtime to create an isolated tools environment instead.
- CMake's HTTPS download initially failed because it lacked a trusted CA bundle.
  Setting `CMAKE_TLS_CAINFO` to certifi's bundle fixed it. TLS verification stayed on.
- The first GCC 15.2 test discovery failed with `0xc0000139`. Putting that
  compiler's runtime DLL directory first on PATH resolved the failure.
- clang-tidy initially could not find `iostream`. Explicit MinGW target/system
  includes resolved it. Header filtering was narrowed to project layers rather
  than every directory named `src`, which had included downloaded Catch2 headers.
- Catch2 macros confused optional-access analysis; the test now retains its
  mandatory presence assertion and explicitly guards access. The zero-rejection
  assertion uses `std::nullopt` equality, avoiding a framework flag-enum diagnostic.
  No test was removed or disabled.
- Qt auto-setup was moved into the presentation directory to avoid leaking Qt
  autogen settings into core/test dependencies.
- The first native process idle check rejected the console-subsystem executable,
  although its window opened and closed. Ground Control now uses the Windows GUI
  subsystem; normal window/idle/close verification subsequently passed.
- Qt reports optional Vulkan headers unavailable. Configuration, compilation,
  native rendering, and offscreen rendering still pass; Vulkan was not added.

## Scope and remaining limitations

Application and Infrastructure remain intentional interface targets without
concrete use cases/adapters. Linux, MSVC, deployment packaging, and CI services
remain unverified/unimplemented. No operational UAV functionality or excluded
technology was added. The next action is review and an atomic foundation commit;
Sprint 1 requires a separately agreed scope.
