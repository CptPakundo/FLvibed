# HUD 2's model from a save, live (plan_050 unit 6): the chosen instance's own Freelancer.exe with the checkout's release build
# as the silent engine (core\host\engine.cpp: hidden, silent, held between frames; e3_flight.ps1's start), the save loaded in
# stepped frames, then after every stepped frame the game side's model of that frame (`hud2 model`: modules\hud\src\h2_gamefill.h,
# the text of h2\h2_text.h) written to <Out>\model.txt, which the bench reads into HUD 2's model (tools\bench\live.h: the window's
# Live place, `flbench live`). No game window; the player files put back byte for byte after.
#
#   live_model.ps1 -Instance <n> -List                       the saves it can load (the instance's own, then the test saves), no game
#   live_model.ps1 -Instance <n> -Save <name> [-Frames 180] [-Hold <s>] [-Parent <pid>] [-Out <dir>] [-Size 1280x800]
#
# -Frames: the frames stepped after the load (60 a second of game time). -Hold <s>: then held, waiting for the bench's
# commands in <Out>\control.txt (one a line: `step <n>`, `stop`), ending after <s> s without one; 0 ends after the frames.
# -Parent: ends when that process ends (the window's server). -MaxSec: the whole session's limit. One session per instance
# (a named mutex). Written to <Out>: status.txt (one line: state=starting|loading|stepping|held|done|failed frame=<n> ...),
# model.txt (the last frame's model; written whole, then moved into place), run.log.
# Exit: 0 done, 1 failed, 6 cannot start (refused, no such save).
param([Parameter(Mandatory)][string]$Instance, [string]$Save = '', [switch]$List, [int]$Frames = 180, [int]$Hold = 0, [int]$Parent = 0,
      [string]$Out = '', [string]$Size = '1280x800', [string]$Checkout = '', [int]$StartLimitSec = 300, [int]$MaxSec = 1800)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Checkout) { $Checkout = $repo }
$Checkout = (Resolve-Path $Checkout).Path
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $repo 'tools\test\harness\flctl.ps1')
. (Join-Path $repo 'tools\test\harness\flsub.ps1')
$inst = Get-FLInstallDir
$exeDir = Join-Path $inst 'EXE'
$saveDir = Get-FLSaveDir
# the test saves beside the instance's own: SaveC701 (docked, Manhattan) and SaveC706 (Li01, free flight) are in the test install
# (every instance has them); SaveG004 (SaveC706 in the badlands' radiation, under fire: audit 311_) comes from the fixtures
$testSaves = [ordered]@{ 'SaveG004.fl' = Join-Path $repo 'research\saves\from_instances\i3_radiation\SaveG004.fl' }

function Get-LiveSaves {
    $rows = @()
    if (Test-Path -LiteralPath $saveDir) {
        foreach ($f in Get-ChildItem -LiteralPath $saveDir -File -Filter '*.fl' | Sort-Object Name) {
            $test = $f.Name -in 'SaveC701.fl', 'SaveC706.fl'
            $rows += [pscustomobject]@{ name = $f.Name; group = $(if ($test) { 'test' } else { 'install' }); bytes = $f.Length; modified = $f.LastWriteTime.ToString('yyyy-MM-dd HH:mm') }
        }
    }
    foreach ($k in $testSaves.Keys) {
        if ((Test-Path -LiteralPath $testSaves[$k]) -and -not ($rows | Where-Object name -eq $k)) {
            $f = Get-Item -LiteralPath $testSaves[$k]
            $rows += [pscustomobject]@{ name = $k; group = 'test'; bytes = $f.Length; modified = $f.LastWriteTime.ToString('yyyy-MM-dd HH:mm') }
        }
    }
    $rows
}

if ($List) {
    # (no game: the list only; refused like a session when the instance is not one to use)
    $why = Get-FLInstanceRefusal -Instance "$Instance" -CheckoutRoot $repo -IgnoreRecentLogs
    if ($why) { Write-Output "REFUSED: $why"; exit 6 }
    if (-not $saveDir.StartsWith($inst + '\', [StringComparison]::OrdinalIgnoreCase)) { Write-Output "REFUSED: instance $Instance's saves would be $saveDir, outside $inst"; exit 6 }
    foreach ($r in Get-LiveSaves) { Write-Output ("save`t{0}`t{1}`t{2}`t{3}" -f $r.name, $r.group, $r.bytes, $r.modified) }
    exit 0
}

. (Join-Path $PSScriptRoot '..\..\test\nogames.ps1'); Assert-FLGamesAllowed "tools\bench\engine\live_model.ps1 -Instance $Instance"
if (-not $Save) { Write-Host 'REFUSED: -Save <name> (or -List)'; exit 6 }
if ($Save -notmatch '\.fl$') { $Save += '.fl' }
if ($Save -match '[\\/:]') { Write-Host "REFUSED: -Save takes a save's file name ($Save)"; exit 6 }
$tip = (git -C $Checkout rev-parse --short=8 HEAD).Trim()
if (-not $Out) { $Out = Join-Path $repo ("research\experience\bench\live\{0:yyyyMMdd_HHmmss}_{1}_{2}" -f (Get-Date), $tip, ($Save -replace '\.fl$', '')) }
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$log = Join-Path $Out 'run.log'
$statusFile = Join-Path $Out 'status.txt'
$modelFile = Join-Path $Out 'model.txt'
$control = Join-Path $Out 'control.txt'
function L([string]$s) { $l = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $s; Add-Content -LiteralPath $log $l; Write-Host $l }
function Write-Whole([string]$path, [string]$text) {   # (a reader never sees half a file: written beside, then moved over)
    $tmp = "$path.tmp"
    [IO.File]::WriteAllText($tmp, $text, [Text.UTF8Encoding]::new($false))
    for ($try = 1; ; $try++) {   # (the bench may hold the old file open a moment: tried again, never half written)
        try { [IO.File]::Move($tmp, $path, $true); return } catch { if ($try -ge 50) { Add-Content -LiteralPath $log "  could not replace $path`: $($_.Exception.Message)"; return }; Start-Sleep -Milliseconds 10 }
    }
}
$script:state = 'starting'; $script:frame = 0; $script:msg = ''
function Status([string]$state, [string]$msg = '') {
    $script:state = $state; if ($msg) { $script:msg = $msg }
    Write-Whole $statusFile ("state={0} frame={1} save={2} instance={3} pid={4} msg={5}`n" -f $state, $script:frame, $Save, $Instance, $PID, ($script:msg -replace '[\r\n]+', ' '))
}
Status 'starting'

$why = Get-FLInstanceRefusal -Instance "$Instance" -CheckoutRoot $repo -IgnoreRecentLogs
if ($why) { L "REFUSED: $why"; Status 'failed' "refused: $why"; exit 6 }
if (-not $saveDir.StartsWith($inst + '\', [StringComparison]::OrdinalIgnoreCase)) { L "REFUSED: instance $Instance's saves would go to $saveDir, outside $inst"; Status 'failed' 'refused: saves outside the instance'; exit 6 }
$known = @(Get-LiveSaves | ForEach-Object name)
if ($Save -notin $known) { L "REFUSED: no save $Save (the instance's and the test saves: $($known -join ', '))"; Status 'failed' "no save $Save"; exit 6 }
# one session per instance; a game of the instance already running refuses
$mutex = [Threading.Mutex]::new($false, "Local\FLbenchLive_$Instance")
$owned = $false
try { $owned = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $owned = $true }
if (-not $owned) { L "REFUSED: a live session of instance $Instance runs"; Status 'failed' 'refused: a session of this instance runs'; exit 6 }
if (Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$inst\*" }) { L "REFUSED: a game of instance $Instance runs"; Status 'failed' 'refused: a game of this instance runs'; $mutex.ReleaseMutex(); exit 6 }
L "live model: checkout $Checkout tip $tip instance $Instance save $Save frames $Frames hold $Hold parent $Parent size $Size"
$bi = Join-Path $Checkout 'build\release\build_info.txt'
L "release build deployed: $(if (Test-Path -LiteralPath $bi) { (Get-Content -LiteralPath $bi -TotalCount 1) } else { 'none (tools\build\buildlock.ps1 release)' })"

# ---- the instance's player files, byte for byte (e3_flight.ps1's sets)
$snap = Join-Path $Out 'snap'
$sets = @(@{ src = Join-Path $inst 'SAVE'; dst = Join-Path $snap 'SAVE'; flat = $false },
          @{ src = Join-Path $exeDir 'FLvibed'; dst = Join-Path $snap 'FLvibed'; flat = $false },
          @{ src = $exeDir; dst = Join-Path $snap 'EXEini'; flat = $true })
function SnapFiles($s, $dir) {
    if (-not (Test-Path -LiteralPath $dir)) { return @() }
    if ($s.flat) { @(Get-ChildItem -LiteralPath $dir -File -Filter '*.ini') } else { @(Get-ChildItem -LiteralPath $dir -File -Recurse) }
}
function SnapDiff($s) {
    $a = @{}; foreach ($f in SnapFiles $s $s.src) { $a[$f.FullName.Substring($s.src.Length).TrimStart('\')] = $f.FullName }
    $b = @{}; foreach ($f in SnapFiles $s $s.dst) { $b[$f.FullName.Substring($s.dst.Length).TrimStart('\')] = $f.FullName }
    foreach ($k in $a.Keys) {
        if (-not $b.ContainsKey($k)) { "new: $k" }
        elseif ((Get-FileHash -LiteralPath $a[$k]).Hash -ne (Get-FileHash -LiteralPath $b[$k]).Hash) { "changed: $k" }
    }
    foreach ($k in $b.Keys) { if (-not $a.ContainsKey($k)) { "missing: $k" } }
}
function Take-Snap {
    foreach ($s in $sets) {
        foreach ($f in SnapFiles $s $s.src) {
            $to = Join-Path $s.dst $f.FullName.Substring($s.src.Length).TrimStart('\')
            New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
            Copy-Item -LiteralPath $f.FullName $to
            (Get-Item -LiteralPath $to).LastWriteTimeUtc = $f.LastWriteTimeUtc
        }
    }
}
function Restore-Snap {
    foreach ($s in $sets) {
        foreach ($d in @(SnapDiff $s)) {
            $k = $d -replace '^\w+: ', ''
            $live = Join-Path $s.src $k; $saved = Join-Path $s.dst $k
            if (Test-Path -LiteralPath $live) { [IO.File]::Delete($live) }
            if ($d -notlike 'new:*') { New-Item -ItemType Directory -Force (Split-Path $live) | Out-Null; Copy-Item -LiteralPath $saved $live; (Get-Item -LiteralPath $live).LastWriteTimeUtc = (Get-Item -LiteralPath $saved).LastWriteTimeUtc }
        }
    }
    $left = foreach ($s in $sets) { SnapDiff $s }
    if ($left) { "NOT IDENTICAL: $($left -join '; ')" } else { 'restore: identical' }
}

Add-Type -Path (Join-Path $PSScriptRoot 'e0_watch.cs')
Add-Type -Path (Join-Path $PSScriptRoot 'engine_client.cs')
$script:c = $null
$t0 = [Diagnostics.Stopwatch]::StartNew()
function Gone {   # the session's end by its limits: the window's server gone, the whole time used
    if ($Parent -and -not (Get-Process -Id $Parent -ErrorAction SilentlyContinue)) { return "the parent process $Parent ended" }
    if ($t0.Elapsed.TotalSeconds -gt $MaxSec) { return "the session's limit of $MaxSec s" }
    ''
}
function S([string]$cmd) { $script:c.Send($cmd) }
function Step([int]$n = 1) { $null = $script:c.Step($n); $script:frame += $n }
function StepLong([int]$n = 1) { $null = $script:c.Step($n, 120000); $script:frame += $n }
function StepUntil([scriptblock]$cond, [string]$what, [int]$max = 600, [int]$batch = 1) {
    for ($n = 0; $n -le $max; $n += $batch) { if (& $cond) { return $n }; Step $batch }
    throw "cannot load: $what not reached in $max frames"
}
function Mode { [regex]::Match((S 'state'), 'mode=(\S+)').Groups[1].Value }
function Peek32([uint32]$a) { $x = ((S ('peek 0x{0:X} 4' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return 0 }; $b = $x[1].Trim() -split '\s+'; [Convert]::ToUInt32($b[3] + $b[2] + $b[1] + $b[0], 16) }
# the save loaded inside stepped frames from the main menu (e3_flight.ps1 Load-Stepped's path); its first frames rest in space
# or docked, whichever the save is (a save in neither after 1200 frames fails by name)
function Load-Stepped([string]$name) {
    $null = StepUntil { (S 'frontmodel') -match '^main' } 'the main menu' 1200 5
    if ((S 'uiitems') -match '(?m)^LoadSavegameButton\s') { $null = S 'click LoadSavegameButton' }
    else { $r = S 'frontpress loadgame'; if ($r -notmatch '^pressed') { throw "cannot load: the main menu's load: $r" } }
    $null = StepUntil { (S 'saves') -notmatch 'no load screen open' } 'the load screen' 600
    $r = S "loadsave $name"; if ($r -notmatch '^loading') { throw "cannot load: $r" }
    $n = 0
    while ($true) {
        StepLong 1; $n++
        if ($n -gt 1200) { throw "cannot load: $name not in space or docked 1200 frames after the request (mode $(Mode))" }
        if ($n -lt 3 -or (Peek32 0x67ECC4) -eq 7 -or (S 'saves') -notmatch 'no load screen open') { continue }
        if ((Mode) -in 'space', 'docked') { break }
    }
    L "  loaded $name in $n stepped frames (mode $(Mode))"
}
# one stepped frame's model: the game side's text, whole (its end line counts its lines), into model.txt
$script:bad = 0
function Model-Frame {
    $t = S 'hud2 model'
    if ($t -match '^no frame drawn') { $script:msg = $t; return }   # (docked with no page open, a fade: the status says so, the last model stays)
    $script:msg = ''
    $m =[regex]::Match($t, '(?m)^# end lines=(\d+)\s*$')
    $lines = @(($t -split "`n") | Where-Object { $_ -ne '' -and $_ -notmatch '^#' }).Count
    if (-not $m.Success -or [int]$m.Groups[1].Value -ne $lines) {
        $script:bad++
        L "  frame $($script:frame): the model's text is not whole ($(if ($m.Success) { "end says $($m.Groups[1].Value) lines, $lines came" } else { 'no end line' }): $(($t -split "`n")[0]))"
        if ($script:bad -ge 3) { throw 'the game side gives no whole model (hud2 model): is the release build deployed from this checkout?' }
        return
    }
    Write-Whole $modelFile ("# frame {0} of save {1}, instance {2}`n{3}" -f $script:frame, $Save, $Instance, $t)
}
function Step-Model([int]$n) {
    for ($i = 0; $i -lt $n; $i++) {
        $g = Gone; if ($g) { throw "ended: $g" }
        Step 1
        Model-Frame
        if ($i % 10 -eq 9 -or $i -eq $n - 1) { Status $script:state }
    }
}

$exit = 0
Take-Snap
try {
    if ($testSaves.Contains($Save)) {   # (a test save from the fixtures: into the instance's saves, taken away by the restore)
        [IO.File]::WriteAllBytes((Join-Path $saveDir $Save), [IO.File]::ReadAllBytes($testSaves[$Save]))
    }
    $W = [int]($Size -split 'x')[0]; $H = [int]($Size -split 'x')[1]
    $perf = Join-Path $inst 'SAVE\PerfOptions.ini'
    [IO.File]::WriteAllText($perf, (Set-FLPerfSizeText (Get-Content -LiteralPath $perf -Raw) "$W" "$H"))
    $dep = & (Join-Path $Checkout 'tools\test\deploy.ps1') -Release -NoBuild -NoStart -Instance $Instance 2>&1 | ForEach-Object { "$_" }
    L "deploy: $(($dep | Select-Object -Last 1))"
    Assert-FLWillLoad $exeDir; Assert-FLDataSeparate; Assert-FLNoFullscreen $exeDir
    $env:FLVIBED_TEST = '1'; $env:FLVIBED_BACKGROUND = '1'; $env:FLVIBED_ENGINE = '1'; $env:FLVIBED_ENGINE_PARENT = "$PID"
    try { $gamePid = [E0Watch]::StartEngine((Join-Path $exeDir 'Freelancer.exe'), $exeDir) }
    finally { foreach ($v in 'FLVIBED_TEST', 'FLVIBED_BACKGROUND', 'FLVIBED_ENGINE', 'FLVIBED_ENGINE_PARENT') { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } }
    L "engine pid $gamePid (bound to this session, pid $PID)"
    $menu = $false
    while ([E0Watch]::Clock.Elapsed.TotalSeconds -lt $StartLimitSec) {
        $code = [uint32]0; if ([E0Watch]::Exited([ref]$code)) { throw ("the engine exited at its start (code 0x{0:X8})" -f $code) }
        $g = Gone; if ($g) { throw "ended: $g" }
        try { $null = Send-FLS 'movieskip' 300 } catch {}
        try { if ([int]([regex]::Match((Send-FLS 'state' 300), '(?m)^frames (\d+)').Groups[1].Value) -gt 0) { $menu = $true; break } } catch {}
        Start-Sleep -Milliseconds 50   # (the start has no event to wait on: the channel appears when the DLL is up)
    }
    if (-not $menu) { throw "the engine did not reach the main menu in $StartLimitSec s" }
    L "fixeddt: $(Send-FL 'fixeddt 60') | hud_fade: $(Send-FL 'set hud_fade 0') | style: $(Send-FL 'set hud_style 2')"
    $script:c = [EngineClient]::new($Instance, $gamePid)
    L "hold: $($script:c.Hold())"
    Status 'loading'
    Load-Stepped $Save
    L "the flight HUD draws, so the model is the drawn frame's: $(S 'hud2 core')"
    Step 1
    Status 'stepping'
    Model-Frame
    Step-Model $Frames
    L "stepped $Frames frames after the load; the model of frame $($script:frame) in $modelFile"
    if ($Hold -gt 0) {
        Status 'held' "waiting for commands in control.txt (idle limit $Hold s)"
        $done = 0; $idle = [Diagnostics.Stopwatch]::StartNew(); $stop = $false
        while (-not $stop) {
            $g = Gone; if ($g) { L "ended: $g"; break }
            if ($idle.Elapsed.TotalSeconds -gt $Hold) { L "no command for $Hold s: the session ends"; break }
            $lines = if (Test-Path -LiteralPath $control) { @(Get-Content -LiteralPath $control) } else { @() }
            if ($lines.Count -le $done) { Start-Sleep -Milliseconds 100; continue }   # (the bench writes its commands to the file)
            foreach ($cmd in $lines[$done..($lines.Count - 1)]) {
                $done++
                $idle.Restart()
                if ($cmd -match '^\s*stop\s*$') { L 'stop asked'; $stop = $true; break }
                if ($cmd -match '^\s*step\s+(\d+)\s*$' -and [int]$Matches[1] -ge 1 -and [int]$Matches[1] -le 36000) {
                    Status 'stepping' "step $($Matches[1])"; Step-Model ([int]$Matches[1]); Status 'held' "at frame $($script:frame)"
                } else { L "unknown command ignored: $cmd" }
            }
        }
    }
} catch { L "ERROR: $_ $($_.ScriptStackTrace)"; $script:msg = "$_"; $exit = 1 } finally {
    if ($script:c) { try { $script:c.Dispose() } catch {} }
    try { [E0Watch]::Kill(); $code = [uint32]0; $null = [E0Watch]::WaitExit(15000, [ref]$code) } catch {}
    try {
        [E0Watch]::Stop()
        L ("hidden: top-level SHOW events {0}, samples with a visible top-level window {1} of {2}, foreground events {3}" -f [E0Watch]::TopLevelShows, [E0Watch]::VisibleSamples, [E0Watch]::Samples, [E0Watch]::ForegroundEvents)
        L ("silent: audio sessions {0}, peak max {1}, samples above 0: {2}" -f [E0Watch]::AudioSessionsSeen, [E0Watch]::MaxPeak, [E0Watch]::LoudSamples)
    } catch { L "watcher: $($_.Exception.Message)" }
    $r = Restore-Snap
    L $r
    if ($r -ne 'restore: identical') { $exit = 1 }
    $left = @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$inst\*" })
    L "games of instance $Instance left: $($left.Count)"
    if ($left.Count) { $exit = 1 }
    Status $(if ($exit -eq 0) { 'done' } else { 'failed' })
    if ($owned) { try { $mutex.ReleaseMutex() } catch {} }
}
L "exit $exit"
exit $exit
