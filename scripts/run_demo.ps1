[CmdletBinding()]
param(
    [string]$BuildDir = 'build/dev',
    [Parameter(Mandatory = $true)]
    [string]$OutDir,
    [ValidateRange(0.25, 20.0)]
    [double]$Speed = 1.0,
    [ValidateRange(1, 65535)]
    [int]$Port = 14550,
    [string]$WindowSize = '1600x900',
    [ValidateSet('chase', 'orbit', 'nose')]
    [string]$CameraMode = 'chase',
    [ValidateSet('normal', 'expanded', 'swapped')]
    [string]$CameraInset = 'normal',
    [ValidateNotNullOrEmpty()]
    [string[]]$Snapshots = '20,40,62,85',
    [string]$CameraScript,
    [string]$InsetScript,
    [string]$CaptureWindow,
    [switch]$Frameless,
    [ValidateRange(1, 30)]
    [int]$CaptureFps = 24,
    [ValidateRange(0, 60000)]
    [int]$CaptureStaleMs = 0
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
if (![IO.Path]::IsPathRooted($BuildDir)) {
    $BuildDir = Join-Path $repo $BuildDir
}
$out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutDir)
$frameDir = Join-Path $out 'frames'
$ground = Join-Path $BuildDir 'apps/ground-control/ground-control.exe'
$sim = Join-Path $BuildDir 'apps/simulator/simulator.exe'
$groundOut = Join-Path $out 'ground-control.stdout.log'
$simOut = Join-Path $out 'simulator.stdout.log'
$groundProcess = $null
$simProcess = $null
$originalPath = $env:Path
$originalQtLogging = $env:QT_FORCE_STDERR_LOGGING
$originalRenderLoop = $env:QSG_RENDER_LOOP
$result = 1

try {
    foreach ($executable in @($ground, $sim)) {
        if (!(Test-Path -LiteralPath $executable -PathType Leaf)) {
            throw "Executable not found: $executable"
        }
    }
    $null = New-Item -Path $out -ItemType Directory -Force

    # Use the Qt and compiler runtime from the selected build when available.
    $cache = Join-Path $BuildDir 'CMakeCache.txt'
    if (Test-Path -LiteralPath $cache -PathType Leaf) {
        $runtimePaths = foreach ($line in Get-Content -LiteralPath $cache) {
            if ($line -match '^Qt6_DIR:[^=]+=(.+)$') {
                [IO.Path]::GetFullPath((Join-Path $Matches[1] '../../../bin'))
            } elseif ($line -match '^CMAKE_CXX_COMPILER:[^=]+=(.+)$') {
                Split-Path -Parent $Matches[1]
            }
        }
        $env:Path = (@($runtimePaths) + $originalPath) -join ';'
    }

    $commit = & git -C $repo rev-parse HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Could not read git commit' }
    $speedText = $Speed.ToString('G', [Globalization.CultureInfo]::InvariantCulture)
    $camera = $CameraMode.ToLowerInvariant()
    $snapshotList = $Snapshots -join ','
    try {
        $adapters = @(Get-CimInstance Win32_VideoController -ErrorAction Stop |
            Select-Object -ExpandProperty Name)
        $adapterSource = 'Win32_VideoController'
    } catch {
        $adapters = @(Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Video\*\0000' `
            -ErrorAction SilentlyContinue | ForEach-Object { $_.DriverDesc } |
            Where-Object { $_ } | Sort-Object -Unique)
        $adapterSource = 'video registry, Win32_VideoController unavailable'
    }
    if (!$adapters.Count) { $adapters = @('unavailable') }
    Write-Output "Date (UTC): $([DateTime]::UtcNow.ToString('o'))"
    Write-Output "Git commit: $commit"
    Write-Output "Speed: $speedText"
    Write-Output "Window size: $WindowSize"
    Write-Output "Camera mode: $camera"
    Write-Output "Camera inset: $CameraInset"
    Write-Output 'Simulator seed: deterministic profile, no RNG'
    Write-Output "GPU adapter(s): $($adapters -join ', ') ($adapterSource)"
    Write-Output 'Known non-determinism: frame timing vs. telemetry arrival'

    # Start-Process joins ArgumentList into one Windows command line.
    $groundArgs = @('--listen', '127.0.0.1', "$Port", '--window-size', ('"{0}"' -f $WindowSize),
        '--camera-mode', $camera, '--camera-inset', $CameraInset, '--capture-frames', ('"{0}"' -f $frameDir),
        '--snapshot-at', ('"{0}"' -f $snapshotList), '--exit-after-stale', "$([Math]::Max(4000, $CaptureStaleMs + 1500))")
    if ($CaptureStaleMs -gt 0) { $groundArgs += @('--capture-stale', "$CaptureStaleMs") }
    $groundArgs += @('--capture-fps', "$CaptureFps")
    foreach ($entry in @(@('--camera-script', $CameraScript), @('--inset-script', $InsetScript),
                         @('--capture-window', $CaptureWindow))) {
        if ($entry[1]) { $groundArgs += @($entry[0], ('"{0}"' -f $entry[1])) }
    }
    if ($Frameless) { $groundArgs += '--frameless' }
    try {
        Write-Output "BatteryStatus: $((Get-CimInstance Win32_Battery -ErrorAction Stop).BatteryStatus)"
    } catch { Write-Output 'BatteryStatus: unavailable (CIM access denied)' }
    if (!('AeroCommandPower' -as [type])) {
        Add-Type 'using System; using System.Runtime.InteropServices; public class AeroCommandPower { [DllImport("kernel32.dll")] public static extern bool GetSystemPowerStatus(out Power status); [StructLayout(LayoutKind.Sequential)] public struct Power { public byte ACLineStatus, BatteryFlag, BatteryLifePercent, SystemStatusFlag; public uint BatteryLifeTime, BatteryFullLifeTime; } }'
    }
    $power = New-Object AeroCommandPower+Power
    if ([AeroCommandPower]::GetSystemPowerStatus([ref]$power)) {
        Write-Output "Power ACLineStatus: $($power.ACLineStatus) (0=battery, 1=AC, 255=unknown)"
    }
    $env:QSG_RENDER_LOOP = 'threaded'
    Write-Output 'Capture render loop: threaded'
    $env:QT_FORCE_STDERR_LOGGING = '1'
    $groundProcess = Start-Process -FilePath $ground -ArgumentList $groundArgs -PassThru `
        -RedirectStandardOutput $groundOut -RedirectStandardError (Join-Path $out 'ground-control.stderr.log')
    $null = $groundProcess.Handle

    $ready = [Diagnostics.Stopwatch]::StartNew()
    while (!(Select-String -LiteralPath $groundOut -Pattern '^Listening ' -Quiet)) {
        if ($groundProcess.HasExited) { throw 'Ground Control exited before listening' }
        if ($ready.Elapsed.TotalSeconds -ge 30) { throw 'Timed out waiting for Ground Control to listen' }
        Start-Sleep -Milliseconds 100
    }

    $simArgs = @('--udp', '127.0.0.1', "$Port", '--realtime', '--speed', $speedText)
    $simProcess = Start-Process -FilePath $sim -ArgumentList $simArgs -PassThru -WindowStyle Hidden `
        -RedirectStandardOutput $simOut -RedirectStandardError (Join-Path $out 'simulator.stderr.log')
    $null = $simProcess.Handle

    while (!$simProcess.WaitForExit(100)) {
        if ($groundProcess.HasExited) { throw 'Ground Control exited before the simulator finished' }
    }
    if ($simProcess.ExitCode -ne 0) { throw 'Simulator failed' }
    if (!$groundProcess.WaitForExit(20000)) {
        throw 'Ground Control did not exit after the simulator finished'
    }
    if ($groundProcess.ExitCode -ne 0) { throw 'Ground Control failed' }
    $result = 0
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
} finally {
    foreach ($entry in @(@{ Name = 'Ground Control'; Process = $groundProcess },
                         @{ Name = 'Simulator'; Process = $simProcess })) {
        $process = $entry.Process
        if ($null -ne $process) {
            if (!$process.HasExited) {
                Stop-Process -InputObject $process -ErrorAction SilentlyContinue
            }
            $process.WaitForExit()
            Write-Output "$($entry.Name) exit code: $($process.ExitCode)"
            $process.Dispose()
        }
    }
    if ('AeroCommandPower' -as [type]) {
        $endPower = New-Object AeroCommandPower+Power
        if ([AeroCommandPower]::GetSystemPowerStatus([ref]$endPower)) {
            Write-Output "End power ACLineStatus: $($endPower.ACLineStatus)"
        }
    }
    $env:Path = $originalPath
    $env:QT_FORCE_STDERR_LOGGING = $originalQtLogging
    $env:QSG_RENDER_LOOP = $originalRenderLoop
}
exit $result
