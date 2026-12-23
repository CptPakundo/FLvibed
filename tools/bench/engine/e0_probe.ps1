# The silent engine probe (the native bench's unit E0, audit 326_ section 7): does the chosen install's own Freelancer.exe run
# as an engine the bench owns? One game, hidden from its first instruction, answers the probes yes or no with evidence:
#   hidden   no window of the engine shown at any moment (a WinEvent hook on the process set while it is still suspended,
#            plus a 20 ms sample of its top-level windows and the foreground), so nothing on the taskbar or in Alt+Tab
#   silent   every audio session of the engine on every active output, its peak level sampled every 20 ms
#   held     fixeddt 60, then `engine hold`: frames stand still while held (12 s), Windows never calls the window "not
#            responding" (IsHungAppWindow), each `engine step` runs exactly one frame of exactly 1/60 s of game time
#   sizes    five sizes and two above the desktop through the game's own SetupScreen (`engine size`), no frame grab at all:
#            render size, back buffer, the device's cooperative level, frames run after each, the Reset lines of the log
#   start    the times to the debug channel, the main menu, a docked save loaded
#   tap      the draw calls of one frame (`engine tap`) at the main menu, docked, and at each size
#   bound    the engine ends itself when the bench's process ends (a stand-in process here)
# The instance's settings (every .ini of EXE and SAVE, EXE\FLvibed\) are snapshot first and restored byte for byte at the end.
# No screenshot sampler, no grab: nothing is read from the engine's picture.
#   e0_probe.ps1 -Instance <n> [-Save SaveC701.fl] [-Out <folder>]
# PowerShell tool only. Exit 0 = every probe answered (yes or no: the answers are in the report), 1 = the probe could not run.
#   -Modules: deploy.ps1's (default its own: subtitles, controller, every row on); 'subtitles,controller,hud=0' = the game's own
#   interface (the classic HUD), the HUD the tap must see
param([Parameter(Mandatory)][string]$Instance, [string]$Save = 'SaveC701.fl', [string]$Out = '', [string[]]$Modules = @())
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\test\nogames.ps1'); Assert-FLGamesAllowed "tools\bench\engine\e0_probe.ps1 -Instance $Instance"   # (the no-games mode)
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$env:FLVIBED_INSTANCE = $Instance
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\harness\flctl.ps1')
if (-not $Out) { $Out = Join-Path $root ('research\experience\runs\bench_e0_' + (Get-Date -Format 'yyyyMMdd_HHmmss') + "_i$Instance") }
$null = New-Item -ItemType Directory -Force $Out
$report = [Collections.Generic.List[string]]::new()
function Say([string]$s) { Write-Host $s; $report.Add($s) }

# ---------------------------------------------------------------- preflight
$why = Get-FLInstanceRefusal -Instance $Instance -CheckoutRoot $root -IgnoreRecentLogs
if ($why) { Write-Host "REFUSED: $why"; exit 1 }
$inst = Get-FLInstallDir
if (@(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$inst\*" }).Count) { Write-Host "REFUSED: a game of instance $Instance runs"; exit 1 }
$exeDir = Join-Path $inst 'EXE'

# ---------------------------------------------------------------- the settings snapshot
$snapDir = Join-Path $Out 'settings_before'
function Get-SettingsFiles {
    @(Get-ChildItem -LiteralPath $exeDir -Filter '*.ini' -File) + @(Get-ChildItem -LiteralPath (Join-Path $inst 'SAVE') -Filter '*.ini' -File -Recurse) +
        @(if (Test-Path (Join-Path $exeDir 'FLvibed')) { Get-ChildItem -LiteralPath (Join-Path $exeDir 'FLvibed') -File -Recurse })
}
$before = @{}
foreach ($f in Get-SettingsFiles) {
    $rel = $f.FullName.Substring($inst.Length + 1)
    $before[$rel] = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash
    $to = Join-Path $snapDir $rel
    $null = New-Item -ItemType Directory -Force (Split-Path $to)
    Copy-Item -LiteralPath $f.FullName $to
}
Say "settings snapshot: $($before.Count) files"

$code = 1
try {
    # ------------------------------------------------------------ install the build (no start)
    $depArgs = @{ Release = $true; NoBuild = $true; NoStart = $true; Instance = $Instance }
    if ($Modules.Count) { $depArgs.Modules = $Modules }
    $dep = & (Join-Path $root 'tools\test\deploy.ps1') @depArgs 2>&1 | ForEach-Object { "$_" }
    Say "modules: $(Get-Content -LiteralPath (Join-Path $exeDir 'FLvibed.ini') -TotalCount 12 | Where-Object { $_ -match '=' } | Select-Object -First 9)"
    Say "deploy: $(($dep | Select-Object -Last 1))"
    Assert-FLWillLoad $exeDir
    Assert-FLDataSeparate
    Assert-FLNoFullscreen $exeDir
    Add-Type -Path (Join-Path $PSScriptRoot 'e0_watch.cs')

    # ------------------------------------------------------------ the bench stand-in and the start
    $ping = Join-Path $env:SystemRoot 'System32\PING.EXE'
    $benchPid = [E0Watch]::StartNoWindow($ping, '-n 1800 127.0.0.1')   # 30 min at most: a probe that dies leaves no engine
    $env:FLVIBED_TEST = '1'; $env:FLVIBED_BACKGROUND = '1'; $env:FLVIBED_ENGINE = '1'; $env:FLVIBED_ENGINE_PARENT = "$benchPid"
    try { $gamePid = [E0Watch]::StartEngine((Join-Path $exeDir 'Freelancer.exe'), $exeDir) }
    finally { foreach ($v in 'FLVIBED_TEST', 'FLVIBED_BACKGROUND', 'FLVIBED_ENGINE', 'FLVIBED_ENGINE_PARENT') { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } }
    Say "engine pid $gamePid, bench stand-in pid $benchPid"
    $t = { [E0Watch]::Clock.Elapsed.TotalSeconds }
    function Alive { $c = [uint32]0; if ([E0Watch]::Exited([ref]$c)) { throw ("the engine exited (code 0x{0:X8})" -f $c) } }

    # ------------------------------------------------------------ start time
    $tChannel = $null; $tMenu = $null; $skips = 0
    while ((& $t) -lt 300) {
        Alive
        # each startup movie is skipped natively (deploy.ps1's way; the subtitles host answers inside the movie loop, the controller's channel not)
        try { if ((Send-FLS 'movieskip' 300) -match '^skipping') { $skips++ } } catch {}
        try {
            if (-not $tChannel -and (Send-FL 'ping' 300) -eq 'pong') { $tChannel = & $t; [E0Watch]::Note('channel answers') }
            if ($tChannel) {
                $f = [int]([regex]::Match((Send-FLS 'state' 300), '(?m)^frames (\d+)').Groups[1].Value)
                if ($f -gt 0) { $tMenu = & $t; break }   # (deploy.ps1's ready: the main loop's frames run, past the movies)
            }
        } catch [System.TimeoutException] { } catch { if ("$_" -match 'shared memory not found|debug channel') { } else { throw } }
        Start-Sleep -Milliseconds 50
    }
    if (-not $tMenu) { throw 'the engine did not reach the main menu in 300 s' }
    [E0Watch]::Note('main menu')
    Say ("start: channel {0:N1} s, main menu {1:N1} s after CreateProcess ({2} movie skip(s))" -f $tChannel, $tMenu, $skips)
    Say ((Send-FL 'engine state') -join "`n")
    Say ((Send-FL 'engine tap 0') -join "`n")
    $t0 = & $t
    Say ('load: ' + (Load-FLSave $Save))
    Say ("load: {0:N1} s (since CreateProcess {1:N1} s)" -f ((& $t) - $t0), (& $t))
    [E0Watch]::Note('loaded')

    # ------------------------------------------------------------ the hold and the fixed step
    function State { $s = Send-FL 'engine state'; $h = @{}
        foreach ($k in 'frames', 'stepped', 'holds', 'hold_polls', 'held') { $h[$k] = [long]([regex]::Match($s, "\b$k=(\d+)").Groups[1].Value) }
        $h.sum = [double]([regex]::Match($s, '\bsum=([\d.]+)').Groups[1].Value); $h.dt = [double]([regex]::Match($s, '\bdt=([\d.]+)').Groups[1].Value)
        $h.raw = [double]([regex]::Match($s, '\braw=([\d.]+)').Groups[1].Value)
        $m = [regex]::Match($s, 'screen (\d+)x(\d+) backbuffer (\d+)x(\d+) cooperative 0x([0-9A-F]+)')
        $h.screen = "$($m.Groups[1].Value)x$($m.Groups[2].Value)"; $h.bb = "$($m.Groups[3].Value)x$($m.Groups[4].Value)"; $h.coop = $m.Groups[5].Value
        $h.window = [regex]::Match($s, 'window ([0-9A-Fa-f]+) visible=(\d)'); $h.text = $s; $h }
    function Wait-Stepped([long]$target, [double]$limit) { $end = (& $t) + $limit
        # (`stepped` counts the steps whose frame has ended; idle=1: the reply was made at rest at the hold, so it sees whole frames only -
        # E0's verifier saw +2 / +4 frames after 3 steps when the read raced the last step, audit 330_)
        while ((& $t) -lt $end) { Alive; $s = State; if ($s.stepped -ge $target -and $s.text -match '\bidle=1\b') { return $s }; Start-Sleep -Milliseconds 5 }
        throw "the engine did not run its steps (stepped $($s.stepped), wanted $target)" }
    Say ('fixeddt: ' + (Send-FL 'fixeddt 60'))
    Say ('hold: ' + (Send-FL 'engine hold'))
    $h0 = State
    [E0Watch]::GameWindow = [IntPtr]([Convert]::ToInt64($h0.window.Groups[1].Value, 16))
    [E0Watch]::CheckHung = $true
    $holdStart = & $t
    $cpu0 = (Get-Process -Id $gamePid).TotalProcessorTime.TotalSeconds
    Start-Sleep -Seconds 12   # (a measurement window: Windows calls a thread "not responding" after 5 s without a look at its queue)
    $cpu1 = (Get-Process -Id $gamePid).TotalProcessorTime.TotalSeconds
    $h1 = State
    [E0Watch]::CheckHung = $false
    $heldFor = (& $t) - $holdStart
    Say ("held {0:N1} s: frames {1} -> {2} (stepped {3}), hold polls {4} -> {5}; IsHungAppWindow true in {6} of {7} checks; the engine's CPU while held {8:N1} % of one core" -f $heldFor, $h0.frames, $h1.frames, $h1.stepped, $h0.hold_polls, $h1.hold_polls, [E0Watch]::HungSamples, [E0Watch]::HungChecks, (100 * ($cpu1 - $cpu0) / $heldFor))
    $steps = @()
    $prev = $h1
    for ($i = 1; $i -le 10; $i++) {
        $a = & $t
        $null = Send-FL 'engine step 1'
        $s = Wait-Stepped ($prev.stepped + 1) 10
        $ms = ((& $t) - $a) * 1000
        Start-Sleep -Milliseconds 30   # (a measurement window: a second frame would show here)
        $s = State
        $steps += [pscustomobject]@{ step = $i; frames = $s.frames - $prev.frames; stepped = $s.stepped - $prev.stepped; dsum = [math]::Round($s.sum - $prev.sum, 9); dt = $s.dt; raw = $s.raw; ms = $ms }
        $prev = $s
    }
    Say ('single steps (frames run, game time added, dt, raw dt each):')
    $steps | ForEach-Object { Say ("  step {0}: frames +{1} stepped +{2} sum +{3:F9} dt {4:F9} raw {5:F9}; asked to seen {6:N1} ms" -f $_.step, $_.frames, $_.stepped, $_.dsum, $_.dt, $_.raw, $_.ms) }
    $a = & $t
    $null = Send-FL 'engine step 600'
    $s = Wait-Stepped ($prev.stepped + 600) 120
    $el = (& $t) - $a
    Say ("600 steps: {0:N2} s wall ({1:N0} frames/s), game time +{2:F6} s (600/60 = 10)" -f $el, (600 / $el), ($s.sum - $prev.sum))
    $prev = $s
    $null = Send-FL 'engine step 1'; $prev = Wait-Stepped ($prev.stepped + 1) 10
    Say ((Send-FL 'engine tap 0') -join "`n")
    [IO.File]::WriteAllText((Join-Path $Out 'tap_docked.txt'), (Send-FL 'engine tap 8192'))   # every call of that frame

    # ------------------------------------------------------------ sizes through SetupScreen, no grab
    $orig = $prev.screen
    foreach ($size in '1024x768', '1280x800', '1920x1080', '2560x1080', '3840x2160', '5120x1440', '5120x2880', $orig) {
        $w, $h = $size -split 'x'
        $r = Send-FL "engine size $w $h"
        $first = ($r -split "`n")[0]
        $null = Send-FL 'engine step 3'
        $s = Wait-Stepped ($prev.stepped + 3) 30
        $tap = ((Send-FL 'engine tap 0') -split "`n")[0]
        Say ("size {0}: {1} | after 3 steps: screen {2} backbuffer {3} cooperative 0x{4} frames +{5} | {6}" -f $size, $first, $s.screen, $s.bb, $s.coop, ($s.frames - $prev.frames), $tap)
        $prev = $s
    }
    $logLines = @(Get-Content -LiteralPath (Join-Path $exeDir 'FLController.log') | Where-Object { $_ -match 'Reset ->|CreateDevice ->|engine:|d3dreset' })
    Say "the log's device and engine lines:"; $logLines | ForEach-Object { Say "  $_" }

    # ------------------------------------------------------------ bound to the bench
    Say ('run: ' + (Send-FL 'engine run'))
    Stop-Process -Id $benchPid -Force
    $c = [uint32]0
    $a = & $t
    if ([E0Watch]::WaitExit(15000, [ref]$c)) { Say ("bench stand-in ended: the engine ended itself after {0:N2} s, exit code 0x{1:X8}" -f ((& $t) - $a), $c) }
    else { Say 'bench stand-in ended: the engine did NOT end in 15 s (killed)'; [E0Watch]::Kill() }
    $code = 0
} catch {
    Say "PROBE FAILED: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"
    try { [E0Watch]::Kill() } catch {}
    if ($benchPid) { Stop-Process -Id $benchPid -Force -ErrorAction SilentlyContinue }
} finally {
    try {
        [E0Watch]::Stop()
        Say ("hidden: top-level SHOW events {0}, samples with a visible top-level window {1} of {2}, foreground events {3}, foreground samples {4}" -f [E0Watch]::TopLevelShows, [E0Watch]::VisibleSamples, [E0Watch]::Samples, [E0Watch]::ForegroundEvents, [E0Watch]::ForegroundSamples)
        Say ("silent: audio sessions of the engine {0} (samples with one {1}), peak max {2}, samples above 0: {3}" -f [E0Watch]::AudioSessionsSeen, [E0Watch]::AudioSamples, [E0Watch]::MaxPeak, [E0Watch]::LoudSamples)
        [IO.File]::WriteAllLines((Join-Path $Out 'watch.log'), [E0Watch]::TakeLog())
    } catch { Say "watcher: $($_.Exception.Message)" }
    # the game's logs of this run
    foreach ($n in 'FLController.log', 'FLSubtitles.log') { $p = Join-Path $exeDir $n; if (Test-Path $p) { Copy-Item -LiteralPath $p (Join-Path $Out $n) } }
    # ------------------------------------------------------------ the settings back, byte for byte
    $restored = 0; $removed = 0
    foreach ($rel in $before.Keys) {
        $p = Join-Path $inst $rel
        if (-not (Test-Path -LiteralPath $p) -or (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash -ne $before[$rel]) {
            if (Test-Path -LiteralPath $p) { [IO.File]::Delete($p) }   # (a new file, never written through a hard link)
            Copy-Item -LiteralPath (Join-Path $snapDir $rel) $p; $restored++
        }
    }
    foreach ($f in Get-SettingsFiles) { $rel = $f.FullName.Substring($inst.Length + 1); if (-not $before.ContainsKey($rel)) { Copy-Item -LiteralPath $f.FullName (Join-Path $Out ('new_' + ($rel -replace '\\', '_'))); [IO.File]::Delete($f.FullName); $removed++ } }
    $bad = @($before.Keys | Where-Object { $p = Join-Path $inst $_; -not (Test-Path -LiteralPath $p) -or (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash -ne $before[$_] })
    Say ("settings: $restored restored, $removed new removed (kept in the run folder), " + $(if ($bad.Count) { "DIFFERENT: $($bad -join ', ')" } else { "all $($before.Count) byte-identical to the snapshot" }))
    [IO.File]::WriteAllLines((Join-Path $Out 'report.txt'), $report)
    Write-Host "run folder: $Out"
}
exit $code
