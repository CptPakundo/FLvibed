# The bench's detectors of causes outside the picture (bench v2 unit B9, audit 321_ sections 4 and 9, 343_): the chosen install's own
# Freelancer.exe with FLvibed's release build, hidden and silent (the silent engine, core\host\engine.cpp), started with the fault watch
# (FLVIBED_FAULTWATCH=1, core\host\faultwatch.h), plays one scenario and the judge (b9_judge.py) reads what it recorded. No picture.
#
#   b9_faults.ps1 -Instance <n> -Scenario hold|zones|padgap|focus [-Checkout <FLvibed folder whose release build runs>] [-Out <dir>]
#                 [-Fps <n>] [-Reps <n>] [-Offsets <frames,...>] [-NoJudge]
#
#   hold    HUD 2, FLvibed's workers held from the main menu, the docked save SaveC701 loaded, then HUD 2 left for the classic HUD
#           (`set hud_style 0`, its give-back): does the game's thread wait for a held worker? (audit 312_) Rules: held, waits, t6.
#   zones   the space save SaveC706 loaded with the pad, held; 120 frames past the load's entry the virtual pad connects (its haptics
#           read the zone fields every 0.1 s), 300 frames: does FLvibed read a file on the game's thread in a frame of play? (audit
#           317_) Rules: files, waits, t6.
#   padgap  SaveC706 in space, held and stepped: INVENTORY asked (the game's command), the D-pad's right pressed 0, 3, ... 48 frames
#           later, the window let stand, closed, again: does a press reach the flight dispatch while the window is on its way?
#           (audit 313_) Rule: t8 (the pad's trace, inputtrace.h).
#   focus   SaveC701 docked, pad, held and stepped on the virtual clock at -Fps frames a second (default 3: 333 ms frames, as on
#           315_'s loaded machine, so the menus' 250 ms first focus and the generic snap's 120 ms hold end in the same frame; fixeddt
#           takes only 10 .. 1000, below that the game's dt follows the virtual clock), the pause menu opened and resumed -Reps times:
#           is a cursor target one owner set dropped by another before the game read it? (audit 315_: the menus' RESUME snap
#           released by the generic auto-focus) Rule: t9.
#
# Every wait is on the game's state, never on time; a stepped wait has a frame budget and fails by name ("cannot judge: <what>").
# The instance's player files (SAVE\, EXE\FLvibed\ with saves.ini, EXE\*.ini) are copied before and put back byte for byte after.
# Exit: the judge's (0 green, 1 findings), 6 cannot judge, 1 also when the run itself failed.
#
# (The three notes below stood in tools\bench\README.md "Causes outside the picture" until 21 Dec 2026: moved here whole for that file's size.)
# THE FAULT WATCH (core\host\faultwatch.cpp, TEST ONLY: FLVIBED_FAULTWATCH=1 with the test switch and a background start; the verb
# `faultwatch state | hold on [ms] | hold off | budget <ms> | waits <us> | mark <text> | threads | dump <file>`). It taps FLvibed's
# own image's kernel32 imports (the game's modules are not tapped): on the game's thread every file call (CreateFile, FindFirstFile,
# GetFileAttributes, LoadLibrary, ReadFile) and every wait over the threshold (WaitForSingleObject, Sleep, the condition variable, a
# lock not free at once); `CreateThread`, so each FLvibed thread is known and, held, starts suspended. A running worker is held only
# when caught inside one of ntdll's waits (it holds no lock the game could need then). A watchdog thread wakes at every frame's begin
# and samples the game thread's stack every 20 ms while a frame runs over the budget (50 ms); with the workers held, a game thread
# found waiting past the limit is recorded (`X`) and every worker let go. A frame is a run of the main loop (the frame timer's hold to
# the next); one with no interface pass is a load's. Stacks are return-address candidates (a scan for values just after a call: the
# build has no frame pointers), `module+offset`, resolved by the judge.
# THE RECORD (`faultwatch dump <file>`): a header, `self <FLvibed's image name>`, `m <module> <base> <size>`, then lines in time
# order: `E|T <frame> <wall us> <cycles> load=<0|1>` a frame with records or over the budget (T); `F <frame> <call> v=<in a verb>
# f=<in a frame> <path or bytes>` TAB stack; `W <frame> <call> <us> v= f= hold=` TAB stack; `S <frame> <ms into it> wait=<0|1>` TAB
# the sampled stack (EIP first); `X <frame> <ms> held-worker wait` TAB stack; `H born|held|release|on ...` the workers; `P <frame>
# to|release|by <x> <y> <caller>` TAB stack, a cursor target written; `R <frame>` its first read by the game; `M <frame> <text>` a mark.
# THE PAD'S OWNER TRACE (`inputtrace on | stop <file> | state`, the controller's verb, TEST ONLY): `I <pad frame> <owner> <pressed>
# <the window manager's open command> <its slide> <mode>`, a line per press or owner change; owners none, fluf, menus, screens,
# flight, flight-held, view, cutscene (modules\controller\src\impl\inputtrace.h).
param([Parameter(Mandatory)][int]$Instance, [Parameter(Mandatory)][ValidateSet('hold', 'zones', 'padgap', 'focus')][string]$Scenario,
      [string]$Checkout = '', [string]$Out = '', [int]$StartLimitSec = 300, [int]$Fps = 3, [int]$Reps = 10, [int[]]$Offsets = @(),
      [switch]$NoJudge)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\test\nogames.ps1'); Assert-FLGamesAllowed "tools\bench\engine\b9_faults.ps1 -Instance $Instance -Scenario $Scenario"   # (the no-games mode)
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Checkout) { $Checkout = $repo }
$Checkout = (Resolve-Path $Checkout).Path
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $repo 'tools\test\harness\flctl.ps1')
. (Join-Path $repo 'tools\test\harness\flsub.ps1')
$why = Get-FLInstanceRefusal -Instance "$Instance" -CheckoutRoot $repo -IgnoreRecentLogs
if ($why) { Write-Host "REFUSED: $why"; exit 1 }
$inst = Get-FLInstallDir
$exeDir = Join-Path $inst 'EXE'
$tip = (git -C $Checkout rev-parse --short=8 HEAD).Trim()
$dirty = [bool](git -C $Checkout status --porcelain --untracked-files=no -- core modules)
if (-not $Out) { $Out = Join-Path $repo ("research\experience\bench\b9\{0:yyyyMMdd_HHmmss}_{1}_{2}{3}" -f (Get-Date), $Scenario, $tip, $(if ($dirty) { '_dirty' })) }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'run.log'
$t0 = Get-Date
function L([string]$s) { $l = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $s; Add-Content -LiteralPath $log $l; Write-Host $l }
L "b9 $Scenario`: checkout $Checkout tip $tip$(if ($dirty) { ' (uncommitted changes in core / modules)' }) instance $Instance"
$bi = Join-Path $Checkout 'build\release\build_info.txt'
L "release build: $(if (Test-Path -LiteralPath $bi) { (Get-Content -LiteralPath $bi -TotalCount 1) } else { 'none (tools\build\buildlock.ps1 release)' })"
if (Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$inst\*" }) { L "REFUSED: a game of instance $Instance runs"; exit 1 }

# ---- the instance's player files, byte for byte (e1_walk.ps1's sets)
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
foreach ($s in $sets) {
    foreach ($f in SnapFiles $s $s.src) {
        $to = Join-Path $s.dst $f.FullName.Substring($s.src.Length).TrimStart('\')
        New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
        Copy-Item -LiteralPath $f.FullName $to
        (Get-Item -LiteralPath $to).LastWriteTimeUtc = $f.LastWriteTimeUtc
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

# ---- the engine's channel and the stepped waits (e1_walk.ps1's)
Add-Type -Path (Join-Path $PSScriptRoot 'e0_watch.cs')
Add-Type -Path (Join-Path $PSScriptRoot 'engine_client.cs')
$script:c = $null
$script:frame = 0
function S([string]$cmd) { $script:c.Send($cmd) }
function Step([int]$n = 1) { $null = $script:c.Step($n); $script:frame += $n }
function StepUntil([scriptblock]$cond, [string]$what, [int]$max = 600, [int]$batch = 1) {
    for ($n = 0; $n -le $max; $n += $batch) { if (& $cond) { return $n }; Step $batch }
    throw "cannot judge: $what not reached in $max frames"
}
$FLB = $script:FLButtons
function P8([uint32]$a) { $x = ((S ('peek 0x{0:X} 1' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return -1 }; [Convert]::ToInt32($x[1].Trim(), 16) }
function P32([uint32]$a) { $x = ((S ('peek 0x{0:X} 4' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return 0 }; $b = $x[1].Trim() -split '\s+'; [Convert]::ToUInt32($b[3] + $b[2] + $b[1] + $b[0], 16) }
function SMode { [regex]::Match((S 'state'), 'mode=(\S+)').Groups[1].Value }
function NNOpen { $m = P32 0x66D3F0; [bool](P32 ($m + 0x3A8)) }
function NNSettled { $m = P32 0x66D3F0; -not (P32 ($m + 0x50C)) -and -not (P8 ($m + 0x348)) -and -not (P8 ($m + 0x368)) } # (e1_walk's Settled: no slide, no switch)
function FWFrames { [int]([regex]::Match((Send-FL 'faultwatch'), 'frames (\d+)').Groups[1].Value) }

$rules = switch ($Scenario) { 'hold' { 'held,waits,t6' } 'zones' { 'files,waits,t6' } 'padgap' { 't8' } 'focus' { 't9' } }
$exit = 0
try {
    $dep = & (Join-Path $Checkout 'tools\test\deploy.ps1') -Release -NoBuild -NoStart -Instance $Instance 2>&1 | ForEach-Object { "$_" }
    L "deploy: $(($dep | Select-Object -Last 1))"
    Copy-Item -LiteralPath (Join-Path $Checkout 'build\release\FLvibed.map') (Join-Path $Out 'FLvibed.map')   # (the judge resolves this build's addresses, later too)
    Assert-FLWillLoad $exeDir; Assert-FLDataSeparate; Assert-FLNoFullscreen $exeDir
    $env:FLVIBED_TEST = '1'; $env:FLVIBED_BACKGROUND = '1'; $env:FLVIBED_ENGINE = '1'; $env:FLVIBED_ENGINE_PARENT = "$PID"; $env:FLVIBED_FAULTWATCH = '1'
    try { $gamePid = [E0Watch]::StartEngine((Join-Path $exeDir 'Freelancer.exe'), $exeDir) }
    finally { foreach ($v in 'FLVIBED_TEST', 'FLVIBED_BACKGROUND', 'FLVIBED_ENGINE', 'FLVIBED_ENGINE_PARENT', 'FLVIBED_FAULTWATCH') { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } }
    L "engine pid $gamePid (bound to this run, pid $PID)"
    $clk = { [E0Watch]::Clock.Elapsed.TotalSeconds }
    $menu = $null
    while ((& $clk) -lt $StartLimitSec) {
        $code = [uint32]0; if ([E0Watch]::Exited([ref]$code)) { throw ("cannot judge: the engine exited at its start (code 0x{0:X8})" -f $code) }
        try { $null = Send-FLS 'movieskip' 300 } catch {}
        try { if ([int]([regex]::Match((Send-FLS 'state' 300), '(?m)^frames (\d+)').Groups[1].Value) -gt 0) { $menu = & $clk; break } } catch {}
        Start-Sleep -Milliseconds 50   # (the start has no event to wait on: the channel appears when the DLL is up)
    }
    if (-not $menu) { throw "cannot judge: the engine did not reach the main menu in $StartLimitSec s" }
    $fw = Send-FL 'faultwatch'
    L "menu after $([math]::Round($menu, 1)) s; $fw"
    if ($fw -notmatch 'taps (\d+) missing 0' -or [int]$Matches[1] -lt 20) { throw "cannot judge: the fault watch is not whole ($fw)" }

    if ($Scenario -eq 'hold') {
        L "style: $(Send-FL 'set hud_style 2')"
        L (Send-FL 'faultwatch hold on 2000')
        L ('load: ' + (Load-FLSave 'SaveC701.fl'))
        Wait-FLRoomReady
        $null = Send-FL 'faultwatch mark play'
        L ((Send-FL 'faultwatch threads') -replace "`n", '; ')
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $r = try { Send-FL 'set hud_style 0' 15000 } catch { "THREW: $_" }
        L ("set hud_style 0 answered in {0:N0} ms: {1}" -f $sw.Elapsed.TotalMilliseconds, $r)
        $f0 = FWFrames; $null = Wait-FLUntil { (FWFrames) -ge $f0 + 120 } '120 frames after the switch' 60
        L (Send-FL 'faultwatch hold off')
    }
    elseif ($Scenario -eq 'zones') {
        L "input: $(Send-FL 'set input_mode 1')"
        $null = Send-FL 'faultwatch mark play'   # (from here: the load's own frames are told by their missing interface pass)
        L ('load: ' + (Load-FLSave 'SaveC706.fl'))
        $null = Wait-FLUntil { (Get-FLMode) -eq 'space' } 'space after SaveC706' 60
        $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
        L "hold: $(Send-FL 'engine hold')"
        $script:c = [EngineClient]::new($Instance, $gamePid)
        Step 120           # (past the load's entry: the judge's --entry-frames)
        $script:c.Pad(0)   # (the virtual pad connected, at rest: the pad's haptics read the space around the ship, FieldAt 10 times a second)
        Step 300
        L "haptics: $(((S 'haptics') -split "`n")[0])"
    }
    elseif ($Scenario -eq 'padgap') {
        L ('load: ' + (Load-FLSave 'SaveC706.fl'))
        $null = Wait-FLUntil { (Get-FLMode) -eq 'space' } 'space after SaveC706' 60
        L "fixeddt: $(Send-FL 'fixeddt 60') | input: $(Send-FL 'set input_mode 1')"
        $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
        L "hold: $(Send-FL 'engine hold')"
        $script:c = [EngineClient]::new($Instance, $gamePid)
        $script:c.Pad(0)
        Step 30
        L (S 'inputtrace on')
        $offs = if ($Offsets) { $Offsets } else { 0..16 | ForEach-Object { $_ * 3 } }
        foreach ($k in $offs) {
            $null = S "faultwatch mark offset $k"
            $null = S 'tap USER_INVENTORY'
            if ($k) { Step $k }
            $before = SMode
            $script:c.Pad([uint32]$FLB['Right']); Step 2; $script:c.Pad(0); Step 2
            $n = StepUntil { (SMode) -eq 'space-ui' -and (NNOpen) -and (NNSettled) } "INVENTORY open (offset $k)" 400 2
            Step 10
            $null = S 'tap USER_INVENTORY'
            $m = StepUntil { (SMode) -eq 'space' -and -not (NNOpen) -and (NNSettled) } "INVENTORY closed (offset $k)" 400 2
            Step 20
            L ("  offset {0,2}: pressed in mode {1}, window stood {2} frames later, closed in {3}" -f $k, $before, $n, $m)
        }
        L (S 'inputtrace stop inputtrace.txt')
    }
    elseif ($Scenario -eq 'focus') {
        L ('load: ' + (Load-FLSave 'SaveC701.fl'))
        Wait-FLRoomReady
        L "input: $(Send-FL 'set input_mode 1')"
        $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
        # the clock first (the engine's hold keeps a clock already on), then the game's dt: both one 1/<fps> step a frame
        L "clock: $(((Send-FL "wallclock virtual $Fps imports") -split "`n")[0]) | fixeddt: $(if ($Fps -ge 10) { Send-FL "fixeddt $Fps" } else { 'none (10 .. 1000 only): the game''s dt follows the virtual clock' })"
        L "hold: $(Send-FL 'engine hold')"
        $script:c = [EngineClient]::new($Instance, $gamePid)
        $script:c.Pad(0)
        Step 8
        for ($i = 1; $i -le $Reps; $i++) {
            $null = S "faultwatch mark rep $i"
            $null = S 'pause'
            $n = StepUntil { (S 'pausecodes') -notmatch 'not open' } "the pause menu (rep $i)" 40
            Step 6   # (the menus' first focus at 250 ms and the generic snap's hold both over)
            $box = [regex]::Match((S 'pausecodes'), '(?m)^(PauseButtonBox\d+) ctl \S+ code 1\s*$').Groups[1].Value
            if (-not $box) { throw "cannot judge: no RESUME in the pause menu (rep $i)" }
            $null = S "click $box"
            $m = StepUntil { (S 'pausecodes') -match 'not open' } "the pause menu closed (rep $i)" 40
            Step 4
            L ("  rep {0}: the pause menu stood after {1} frames, closed in {2}" -f $i, $n, $m)
        }
    }
    $dumpVia = if ($script:c) { { param($x) S $x } } else { { param($x) Send-FL $x } }
    L (& $dumpVia 'faultwatch')
    L (& $dumpVia 'faultwatch dump faultwatch.txt')
} catch { L "ERROR: $_ $($_.ScriptStackTrace)"; $exit = 6 } finally {
    if ($script:c) { try { $script:c.Dispose() } catch {} }
    try { [E0Watch]::Kill(); $code = [uint32]0; $null = [E0Watch]::WaitExit(15000, [ref]$code) } catch {}
    try {
        [E0Watch]::Stop()
        L ("hidden: top-level SHOW events {0}, foreground events {1}; silent: audio sessions {2}, peak max {3}" -f [E0Watch]::TopLevelShows, [E0Watch]::ForegroundEvents, [E0Watch]::AudioSessionsSeen, [E0Watch]::MaxPeak)
    } catch { L "watcher: $($_.Exception.Message)" }
    foreach ($n in 'faultwatch.txt', 'inputtrace.txt') { $p = Join-Path $exeDir $n; if (Test-Path -LiteralPath $p) { Move-Item -LiteralPath $p (Join-Path $Out $n) -Force } }
    foreach ($n in 'FLController.log') { $p = Join-Path $exeDir $n; if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p (Join-Path $Out $n) } }
    $r = Restore-Snap
    L $r
    if ($r -ne 'restore: identical') { $exit = 1 }
}
L ("game part {0:N0} s" -f ((Get-Date) - $t0).TotalSeconds)
if ($NoJudge -or $exit -eq 6) { exit $exit }
$py = Join-Path $repo 'research\tools\ocr\.venv\Scripts\python.exe'
$map = Join-Path $Out 'FLvibed.map'   # (the map of the build that ran: copied at the deploy)
& $py -I (Join-Path $PSScriptRoot 'b9_judge.py') $Out --map $map --rules $rules | ForEach-Object { L $_ }
$jx = $LASTEXITCODE
L ("judge exit {0}; in all {1:N0} s; {2}" -f $jx, ((Get-Date) - $t0).TotalSeconds, (Join-Path $Out 'findings.md'))
if ($exit -eq 0) { $exit = $jx }
exit $exit
