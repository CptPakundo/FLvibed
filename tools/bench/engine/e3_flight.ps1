# The silent engine in flight (the native bench's unit E3, audit 326_ section 7, 338_): the chosen install's own Freelancer.exe with
# FLvibed's shipped DLL, hidden and silent (core\host\engine.cpp), held from the main menu on and stepped frame by frame through
# flight scenes; each scene's save is loaded INSIDE stepped frames (the load screen's own loop runs in one step), so from the first
# flying frame on every frame and timer is the virtual clock's (1/60 s a frame) and two runs see the same world (`seed`).
#   target_cruise  SaveC706 (Li01 free play): settle, the nearest contact made the target natively (`settarget`), cruise on and
#                  off by the game's own command (`tap USER_CRUISE`)
#   drainhit       SaveG004 (SaveC706 in Li01's badlands radiation, audit 311_): the zone's hull steps under the attackers' shield
#                  hits, godmode off; the reticle's facts traced every frame (`hud2 reticle trace`)
#   noshield       the same save with no shield mounted (its HpShield01 line left out): hull hits and the zone's steps
#   frontend       the menus before any load (326_ "MENUS"): the main menu, the Options screen's pages, the load screen with a row
#                  selected, each reached by the screen's own buttons (`frontpress`, `click`: the game's press of the control).
#                  Not walked: MULTIPLAYER (its LAN / INTERNET prompt is a modal loop of its own, docs\game\multiplayer.md "Modal
#                  dialog loops": a held engine is not stepped there); NEW GAME is its own scene, newgame
#   newgame        the main menu's NEW GAME: the intro movie skipped (`movieskip` from a helper thread), the opening's story cutscene
#                  waited out in stepped frames, then the first room as the player meets it (Manhattan's launch pad in its own
#                  scene: the news, a subtitle; or the room with its buttons); a message box first if one stands
#   windows        SaveC706 in space: the NeuroNet windows by their own commands (`tap USER_NAV_MAP` ...: the NavMap, the
#                  inventory, the player status, the Neural Net log, the help), then the pause menu (`pause`) with its load
#                  and save windows and the in-game Options (`pausepress`, `savespress close`, `click PreferencesCloseButton`)
#   saves          the save and delete dialogs (gap list unit 7): the front end's load list and its DELETE confirm, then SaveC701
#                  docked: the pause menu, the save list (and scrolled to its end), a row selected, SAVE's overwrite confirm,
#                  DELETE's and MAIN MENU's confirms (each answered NO), the docked load list (and its end); the lists' rules
#                  (rows fit the panel, the bar reaches the last save: tests\game\menu_rows.ps1's) from `menuprobe rows` into rules.txt
# Per scene the DLL writes the UI trace (the classic HUD's control records: uitrace.txt), the engine's report (draw calls:
# engine.txt), with HUD 2 its frames as the design bench replays them (`hud2 bench record`: clip\), and the reticle trace
# (reticle.tsv). Then the judges: `flbench watch <scene> --engine` (T1 / T2 on the records, as E1), `flbench seq <scene>\clip`
# (HUD 2: each frame replayed against the game's list, level 1, then B4's T1 / T3 / T4 / T5), `reticle_judge.py` (drainhit:
# every shield fall a hit; a hull fall under a standing shield or of the zone's step size the zone's drain).
#
#   e3_flight.ps1 -Instance <n> [-Hud hud2|classic] [-Scenes target_cruise,drainhit,noshield] [-Size 1280x800] [-Seed 7]
#                 [-Checkout <FLvibed folder whose release build is deployed>] [-Out <dir>] [-NoJudge] [-ClipFrames 600]
#                 [-RandWatch [-TraceFrames 30] [-ExecWatch '<module+offset>[:<n>]']]
#
# The fight scenes also write world.txt (the player's ship and every contact, at the load's first frames and every 30 frames)
# and rand.txt (the game thread's C runtime random state after every frame, `seed state`); -RandWatch adds randwatch.txt for
# the load's first -TraceFrames frames: per frame, which code drew a random number (`watch <state> 4 w game`), or with
# -ExecWatch which calls a function got (`watch <module+offset> <n> x game`), and trace.txt (from the seed on: the random state
# and `worldbits` per frame). Two runs compared by e3_agree.py: where their worlds and their random streams part (audit 338_
# part 3: the fights parted at Content.dll's tick from Server.dll, whose phase `seed` now restarts).
# Every wait is a frame budget on the game's state after a step, never time; each fails by name ("cannot judge: <what>"). The
# instance's player files (SAVE\, EXE\FLvibed\ with saves.ini, EXE\*.ini) are copied before and put back byte for byte after.
# Exit: 0 walked and judged clean, 4 a judge found something, 1 the walk failed, 6 cannot judge.
# -Instance: a number, or a named instance Get-FLInstanceRefusal admits (vanilla11, flbench prove's throw-away copy proof_<key>).
# -Capture (flbench prove's flight proof, either HUD): the reference capture of e1_walk.ps1's proof walk
# (flmptest.dll for this run only, FLVIBED_CLASSICREF) armed for two frames (black, grey backdrops) at settled moments of
# the scene: target_cruise before the target (still), the target held, at cruise speed, cruise off; drainhit / noshield every
# 150 frames of the fight from its 150th (fight150 ... : the hits, the zone's steps, the bars); written to <Out>\capture\ with
# <Out>\captures.tsv (n, moment, frame after its mark, walk frame), what tools\bench\classic\frame_check.ps1 judges.
param([Parameter(Mandatory)][string]$Instance, [ValidateSet('hud2', 'classic')][string]$Hud = 'hud2',
      [string[]]$Scenes = @('target_cruise', 'drainhit', 'noshield'), [string]$Size = '1280x800', [int]$Seed = 7,
      [string]$Checkout = '', [string]$Out = '', [int]$StartLimitSec = 300, [switch]$NoJudge, [int]$ClipFrames = 600,
      [int]$FightFrames = 900, [switch]$RandWatch, [string]$ExecWatch = '', [ValidateRange(1, 3000)][int]$TraceFrames = 30,
      [switch]$Inner, [switch]$Capture)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\test\nogames.ps1'); Assert-FLGamesAllowed "tools\bench\engine\e3_flight.ps1 -Instance $Instance"   # (the no-games mode)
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
# the scenes write saves: never outside the instance (an instance not made yet has no flplusplus.ini, so Get-FLSaveDir names the
# user's own Documents\My Games\Freelancer: 3 Dec 2026, a first walk on a new instance tried to write SaveG004 there and failed)
$saveDirAt = Get-FLSaveDir
if (-not $saveDirAt.StartsWith($inst + '\', [StringComparison]::OrdinalIgnoreCase)) { Write-Host "REFUSED: instance $Instance's saves would go to $saveDirAt, outside $inst (make the instance first: tools\test\deploy.ps1 -Instance $Instance -NoStart)"; exit 1 }
$W =[int]($Size -split 'x')[0]; $H = [int]($Size -split 'x')[1]
$tip = (git -C $Checkout rev-parse --short=8 HEAD).Trim()
$dirty = [bool](git -C $Checkout status --porcelain --untracked-files=no -- core modules)
if (-not $Out) { $Out = Join-Path $repo ("research\experience\bench\engine\{0:yyyyMMdd_HHmmss}_{1}_e3_{2}_{3}" -f (Get-Date), $tip, $Hud, $Size) }
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$log = Join-Path $Out 'run.log'
$t0 = Get-Date
function L([string]$s) { $l = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $s; Add-Content -LiteralPath $log $l; Write-Host $l }

# One engine start per scene: each scene runs as its own walk (-Inner, a child process: the engine is bound to it) into
# <Out>\<scene>. Two runs agree only so: a scene after another in the same game met what the first left behind (the second
# scene's NPCs - their names, ids, their fight - differed between two runs while each run's first scene agreed: audit 338_).
if (-not $Inner -and $Scenes.Count -gt 1) {
    $self = [Diagnostics.Process]::GetCurrentProcess().MainModule.FileName
    $codes = foreach ($sc in $Scenes) {
        $a = @('-NoProfile', '-NonInteractive', '-File', $PSCommandPath, '-Instance', "$Instance", '-Hud', $Hud, '-Scenes', $sc, '-Size', $Size,
               '-Seed', "$Seed", '-Checkout', $Checkout, '-Out', (Join-Path $Out $sc), '-StartLimitSec', "$StartLimitSec",
               '-ClipFrames', "$ClipFrames", '-FightFrames', "$FightFrames", '-Inner')
        if ($NoJudge) { $a += '-NoJudge' }
        if ($RandWatch) { $a += '-RandWatch' }
        if ($Capture) { $a += '-Capture' }
        if ($ExecWatch) { $a += '-ExecWatch', $ExecWatch }
        $a += '-TraceFrames', "$TraceFrames"
        $null = & $self @a
        $c = $LASTEXITCODE
        L "scene $sc`: exit $c ($(Join-Path (Join-Path $Out $sc) 'run.log'))"
        $c
    }
    # the worst: a walk that failed, then one that cannot judge, then a finding
    $exit = if ($codes -contains 1) { 1 } elseif ($codes | Where-Object { $_ -ge 5 }) { ($codes | Measure-Object -Maximum).Maximum } elseif ($codes -contains 4) { 4 } elseif ($codes | Where-Object { $_ -ne 0 }) { 1 } else { 0 }
    L "exit $exit"
    exit $exit
}
L "e3 flight: checkout $Checkout tip $tip$(if ($dirty) { ' (uncommitted changes in core / modules)' }) instance $Instance hud $Hud size $Size seed $Seed scenes $($Scenes -join ',')"
$bi = Join-Path $Checkout 'build\release\build_info.txt'
L "release build deployed: $(if (Test-Path -LiteralPath $bi) { (Get-Content -LiteralPath $bi -TotalCount 1) } else { 'none (tools\build\buildlock.ps1 release)' })"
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
            if (Test-Path -LiteralPath $live) { [IO.File]::Delete($live) }   # (a new file, never written through a hard link)
            if ($d -notlike 'new:*') { New-Item -ItemType Directory -Force (Split-Path $live) | Out-Null; Copy-Item -LiteralPath $saved $live; (Get-Item -LiteralPath $live).LastWriteTimeUtc = (Get-Item -LiteralPath $saved).LastWriteTimeUtc }
        }
    }
    $left = foreach ($s in $sets) { SnapDiff $s }
    if ($left) { "NOT IDENTICAL: $($left -join '; ')" } else { 'restore: identical' }
}
Take-Snap

# ---- the scenes' saves (written into the instance, taken away again by the restore): SaveG004 from the drainhit fixtures,
# SaveG004ns the same with no shield mounted
$saveDir = Get-FLSaveDir
$g004 = Join-Path $repo 'research\saves\from_instances\i3_radiation\SaveG004.fl'
if (($Scenes -contains 'drainhit' -or $Scenes -contains 'noshield') -and -not (Test-Path -LiteralPath $g004)) { L "cannot judge: no $g004 (audit 311_'s radiation save)"; exit 6 }
if (Test-Path -LiteralPath $g004) {
    $tx = [IO.File]::ReadAllText($g004, [Text.Encoding]::Latin1)
    [IO.File]::WriteAllText((Join-Path $saveDir 'SaveG004.fl'), $tx, [Text.Encoding]::Latin1)
    $ns = [regex]::Replace($tx, '(?m)^equip = \d+, HpShield01, [^\r\n]*\r?\n', '')
    if ($ns -eq $tx) { L 'cannot judge: SaveG004 has no HpShield01 line to leave out'; exit 6 }
    [IO.File]::WriteAllText((Join-Path $saveDir 'SaveG004ns.fl'), $ns, [Text.Encoding]::Latin1)
}
$perf = Join-Path $inst 'SAVE\PerfOptions.ini'
[IO.File]::WriteAllText($perf, (Set-FLPerfSizeText (Get-Content -LiteralPath $perf -Raw) "$W" "$H"))

# ---- the engine's channel (engine_client.cs) and the stepped waits
Add-Type -Path (Join-Path $PSScriptRoot 'e0_watch.cs')
Add-Type -Path (Join-Path $PSScriptRoot 'engine_client.cs')
$script:c = $null
$script:frame = 0 # frames stepped by this walk
function S([string]$cmd) { $script:c.Send($cmd) }
function Step([int]$n = 1) { $null = $script:c.Step($n); $script:frame += $n }
function StepLong([int]$n = 1) { $null = $script:c.Step($n, 120000); $script:frame += $n }   # (a step that may run a load screen)
function StepUntil([scriptblock]$cond, [string]$what, [int]$max = 600, [int]$batch = 1) {
    for ($n = 0; $n -le $max; $n += $batch) { if (& $cond) { return $n }; Step $batch }
    throw "cannot judge: $what not reached in $max frames"
}
function Mark([string]$s) { $null = S "uitrace mark $s" }
# -Capture: two frames of the reference capture now (black, then grey backdrop), each a row of captures.tsv
$script:arm = ''; $script:captured = 0
$script:usePasses = $false   # the menu scenes: HUD 2's kit passes instead of the flight HUD's records (326_ "HUD 2 MENUS")
function Capture-Moment([string]$tag) {
    if (-not $script:arm) { return }
    if ($Hud -eq 'hud2' -and $script:usePasses) {
        # every pass the draw kit ends in the 4 frames from the one before the capture's two (`hud2 bench passes`: the skin over
        # the front end, the windows and the pause menu, any caller's pass, the flight HUD's too), judged by hud2_check.ps1 -Passes
        $r = S "hud2 bench passes 4 `"$(Join-Path $Out "rec_$tag")`" $tag"
        if ($r -notmatch '^bench passes: the kit') { throw "cannot judge: bench passes refused: $r" }
        Step 1
    }
    elseif ($Hud -eq 'hud2') {   # HUD 2's records of the same frames (the frame's record found by its layers' hashes): rec_<moment>\
        # (8 records from a frame before the capture's two. Known gap, 326_ "PROOFS 2": only the still moment's frames find
        # their record; the target, cruise and fight moments find none, with 4, 8 or 24 records round the capture - not a
        # matter of alignment; the cause is not found)
        $r = S "hud2 bench record 8 `"$(Join-Path $Out "rec_$tag")`" $tag"
        if ($r -notmatch '^bench record: the next') { throw "cannot judge: bench record refused: $r" }
        Step 1
    }
    # (flags bit 0 with HUD 2: the capture runs on through the cursor pass, so it holds HUD 2's passes too - hud2_ref.ps1's way,
    # judged by tools\bench\classic\hud2_check.ps1 -Run against the scene's clip\ records)
    # (flags bit 1 with the kit's passes: the capture cleared at the UI pass's entry, so HUD 2's under pass - the skin's glass and
    # plates over the menus and windows - is in the frame too: flmptest_classicref.h UiEntryHook)
    # (flags bit 2 in the classic flight scenes: the frame starts at WorldUpdate's HUD flushes, before the UI pass, so the target's
    # bracket, the off-screen arrows and the lead crosses - drawn there, not in the UI pass - are in it: flmptest_classicref.h
    # HudFlushHook)
    $a = S "call $($script:arm) 0x000000 0x808080 2 $(if ($Hud -eq 'hud2' -and $script:usePasses) { 3 } elseif ($Hud -eq 'hud2') { 1 } elseif (-not $script:usePasses) { 4 } else { 0 })"
    if ($a -ne 'eax=0x00000000') { throw "cannot judge: the capture refused ($a)" }
    foreach ($k in 1, 2) {
        Add-Content -LiteralPath (Join-Path $Out 'captures.tsv') ("{0}`t{1}`t{2}`t{3}" -f $script:captured, $tag, $k, ($script:frame + 1))
        $script:captured++
        Step 1
    }
    Step 2
    if ($Hud -eq 'hud2' -and $script:usePasses) {
        $null = StepUntil { (S 'hud2 bench passes') -match '\bleft=0\b' } "the passes of $tag written" 600
        L "    passes: $(S 'hud2 bench passes')"
    }
    elseif ($Hud -eq 'hud2') { $null = StepUntil { (S 'hud2 bench record') -match '\bleft=0\b' } "the records of $tag written" 600 }
}
function Mode { [regex]::Match((S 'state'), 'mode=(\S+)').Groups[1].Value }
# the cruise as the game holds it, whichever HUD draws: 0 off, 1 asked (the pilot's cruise flag; the engine charging), 2 at the
# cruise speed (the ship's speed within 5 % of the pilot's cruise speed)
function Cruise {
    $p = S 'pilot'
    if ($p -notmatch ' cruise=(\d) .* cruisespeed=(\d+)') { return -1 }
    if ($Matches[1] -eq '0') { return 0 }
    $cs = [double]$Matches[2]
    $sp = [double][regex]::Match((S 'ship'), 'speed=(-?[\d.]+)').Groups[1].Value
    if ($cs -gt 0 -and $sp -ge 0.95 * $cs) { 2 } else { 1 }
}
function Speed { [regex]::Match((S 'ship'), 'speed=(-?[\d.]+)').Groups[1].Value }
function Peek32([uint32]$a) { $x = ((S ('peek 0x{0:X} 4' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return 0 }; $b = $x[1].Trim() -split '\s+'; [Convert]::ToUInt32($b[3] + $b[2] + $b[1] + $b[0], 16) }

# A save loaded inside stepped frames (Load-FLSave's path, stepped): the load screen opened (the main menu's Load, a death dialog's,
# or the pause menu's), the world seeded, the request, then steps until the flight's first frames rest at the hold.
function Load-Stepped([string]$name, [string]$want = 'space') {   # (-want docked: a docked save's first frames rest in the base)
    if ((S 'saves') -match 'no load screen open') {
        if ((S 'uiitems') -match '(?m)^LoadSavegameButton\s') { $null = S 'click LoadSavegameButton' }
        elseif ((Mode) -eq 'menu') {
            # (after a death the game is in menu mode before its death dialog shows: the dialog's Load or the main menu's)
            $null = StepUntil {
                if ((S 'uiitems') -match '(?m)^LoadSavegameButton\s') { $null = S 'click LoadSavegameButton'; return $true }
                (S 'menu load') -match '^clicked'
            } 'the death dialog or the main menu' 1200 5
        }
        else {
            $null = StepUntil { (S 'pause') -match 'open' } 'the pause menu' 300 10
            $null = StepUntil { (S 'pausecodes') -notmatch 'not open' } 'the pause menu open' 300
            $r = S 'pauseload'; if ($r -notmatch '^clicked') { throw "cannot judge: pause menu load: $r" }
        }
        $null = StepUntil { (S 'saves') -notmatch 'no load screen open' } 'the load screen' 600
    }
    L "  seed: $(S "seed $Seed") | godmode: $(S 'godmode off')"
    $f0 = $script:c.Stepped
    Trace 'seeded'
    $r = S "loadsave $name"; if ($r -notmatch '^loading') { throw "cannot judge: $r" }
    $n = 0
    while ($true) {
        StepLong 1; $n++
        Trace "load+$n"
        if ($n -gt 1200) { throw "cannot judge: $name not loaded in 1200 frames" }
        if ($n -lt 3 -or (Peek32 0x67ECC4) -eq 7 -or (S 'saves') -notmatch 'no load screen open') { continue }
        if ((Mode) -eq $want) { break }
    }
    L "  loaded $name in $n stepped frames (stepped $f0 -> $($script:c.Stepped))"
}

# a scene's files: the trace and the report from the EXE folder into the scene's folder
function Start-Records([string]$dir) {
    New-Item -ItemType Directory -Force $dir | Out-Null
    L "  report: $(S 'engine report engine.txt')"
    $armed = S 'uitrace 200000 uitrace.txt'
    if ($armed -notmatch '^uitrace armed') { throw "cannot judge: the DLL has no UI trace ($armed)" }
    if ($Hud -eq 'hud2' -and -not $Capture) {   # (with -Capture each moment records its own frames: Capture-Moment)
        $r = S "hud2 bench record $ClipFrames `"$(Join-Path $dir 'clip')`" $(Split-Path $dir -Leaf)"
        if ($r -notmatch '^bench record: the next') { throw "cannot judge: bench record refused: $r" }
        L "  $r"
    }
}
function Stop-Records([string]$dir) {
    Step 2
    L "  uitrace: $(S 'uitrace stop')"
    L "  report: $(S 'engine report stop')"
    if ($Hud -eq 'hud2' -and -not $Capture) { L "  record: $(S 'hud2 bench record')"; $null = S 'hud2 bench record 0' }
    foreach ($n in 'uitrace.txt', 'engine.txt') { $p = Join-Path $exeDir $n; if (Test-Path -LiteralPath $p) { Move-Item -LiteralPath $p (Join-Path $dir $n) -Force } }
}

# the angle in degrees between the ship's nose and its target (180: no target), from `ship`'s pos, forward and target pos
function Front-Angle {
    $s = S 'ship'
    $p = [regex]::Match($s, 'speed=\S+ pos=\((-?[\d.]+),(-?[\d.]+),(-?[\d.]+)\)')
    $f = [regex]::Match($s, 'forward=\((-?[\d.]+),(-?[\d.]+),(-?[\d.]+)\)')
    $t = [regex]::Match($s, 'target pos=\((-?[\d.]+),(-?[\d.]+),(-?[\d.]+)\)')
    if (-not ($p.Success -and $f.Success -and $t.Success)) { return 180 }
    $num = { param($m, $i) [double]::Parse($m.Groups[$i].Value, [Globalization.CultureInfo]::InvariantCulture) }
    $d = @(1..3 | ForEach-Object { (& $num $t $_) - (& $num $p $_) })
    $fw = @(1..3 | ForEach-Object { & $num $f $_ })
    $len = [math]::Sqrt($d[0] * $d[0] + $d[1] * $d[1] + $d[2] * $d[2])
    if ($len -le 0) { return 180 }
    $c = ($d[0] * $fw[0] + $d[1] * $fw[1] + $d[2] * $fw[2]) / $len
    [math]::Acos([math]::Max(-1.0, [math]::Min(1.0, [double]$c))) * 180.0 / [math]::PI   # (doubles: (1, $c) picks Min(int, int))
}
# The target's centre on the screen, inside a tenth of each edge: `ship`'s `w2s target=(x,y,depth)` (debugverbs.cpp, fl.cpp
# WorldToScreen: pixels of the back buffer; all 0 when behind the camera or unread), so the bracket's four corners are drawn
function Target-OnScreen([double]$bottom = 0.9) {
    $m = [regex]::Match((S 'ship'), 'w2s target=\((-?[\d.]+),(-?[\d.]+),(-?[\d.]+)\)')
    if (-not $m.Success) { return $false }
    $v = @(1..3 | ForEach-Object { [double]::Parse($m.Groups[$_].Value, [Globalization.CultureInfo]::InvariantCulture) })
    $v[2] -gt 0 -and $v[0] -ge 0.1 * $W -and $v[0] -le 0.9 * $W -and $v[1] -ge 0.1 * $H -and $v[1] -le $bottom * $H
}
function Scene-TargetCruise([string]$dir) {
    $script:usePasses = $false
    Load-Stepped 'SaveC706.fl'
    Step 120   # (the HUD's entry fades settled)
    Start-Records $dir
    Step 20
    Capture-Moment 'still'
    $lines = (S 'contacts') -split "`n" | Select-Object -Skip 1 | Where-Object { $_ -match '^\d+ ' }
    if (-not $lines) { throw 'cannot judge: no contact in Li01 at SaveC706' }
    $id = [uint32]($lines[0] -split ' ')[0]
    L "  contact: $($lines[0])"
    Mark 'begin target'
    $r = S "settarget $id"; if ($r -notmatch '^target set') { throw "cannot judge: settarget: $r" }
    $n = StepUntil { (S 'targetinfo') -match "id=$id " } "the target $id" 120
    Step 90; Capture-Moment 'target'; Mark 'end target'
    L "  target: $n frames"
    Mark 'begin cruise'
    L "  $(S 'tap USER_CRUISE')"
    $n = StepUntil { (Cruise) -eq 1 } 'the cruise charge' 120
    $m = StepUntil { (Cruise) -eq 2 } 'cruise' 900 5
    Step 120; Capture-Moment 'cruise'; Mark 'end cruise'
    L "  cruise: asked after $n frames, at cruise speed $m frames later; speed $(Speed)"
    Mark 'begin cruise_off'
    L "  $(S 'tap USER_CRUISE')"
    $n = StepUntil { (Cruise) -eq 0 } 'cruise off' 600 5
    Step 120; Capture-Moment 'cruise_off'; Mark 'end cruise_off'
    L "  cruise off after $n frames; speed $(Speed)"
    # the target in front (plan_050 unit 18, hole 4: its bracket on the screen): of the targetable contacts the one nearest the
    # nose, each made the target in turn; captured once its centre is on the screen (Target-OnScreen), the game's own go-to asked
    # when it is not (in Li01 at SaveC706 the go-to did not turn the ship in 1500 frames: walk4 4 Dec, turn rates 0); last, so the
    # moments before keep their frames. Not reached in the budget: named, no capture, the walk goes on. The classic HUD's only
    # (HUD 2's flight walks keep their four moments)
    if ($Hud -ne 'classic') { Stop-Records $dir; return }
    Mark 'begin front'
    $n = -1
    try {
        $best = $null; $bestA = 999.0
        foreach ($l in ((S 'contacts') -split "`n" | Select-Object -Skip 1 | Where-Object { $_ -match '^\d+ ' } | Select-Object -First 12)) {
            $cid = [uint32]($l -split ' ')[0]
            if ((S "settarget $cid") -notmatch '^target set') { continue }
            try { $null = StepUntil { (S 'targetinfo') -match "id=$cid " } "the target $cid" 30 } catch { continue }
            # (one above the bottom panels' row - its centre in the top 70 % of the screen - before any other: its bracket not
            # under the panels; walk5 4 Dec: the nearest the nose sat at y 0.89 of the screen, its corners half under them)
            $a = Front-Angle - $(if (Target-OnScreen 0.7) { 1000 } else { 0 })
            if ($a -lt $bestA) { $best = $l; $bestA = $a }
        }
        if (-not $best) { throw 'no contact could be made the target' }
        $fid = [uint32]($best -split ' ')[0]
        L ("  front: the target {0:N1} deg off the nose{1}: {2}" -f ($bestA + $(if ($bestA -lt 0) { 1000 } else { 0 })),
           $(if ($bestA -lt 0) { ', above the bottom panels' } else { '' }), $best)
        $r = S "settarget $fid"; if ($r -notmatch '^target set') { throw "settarget: $r" }
        $null = StepUntil { (S 'targetinfo') -match "id=$fid " } "the target $fid" 120
        if (-not (Target-OnScreen)) { L "  $(S 'tap USER_MANEUVER_GOTO')" }
        $n = StepUntil { Target-OnScreen } 'the target on the screen' 1500 10
    } catch { L "  front: $_; $(Front-Angle) deg; ship: $(((S 'ship') -split "`n") -join ' | ')"; $n = -1 }
    if ($n -ge 0 -and -not (Target-OnScreen)) { L '  front: the target left the screen'; $n = -1 }
    if ($n -ge 0) {
        L ("  front: the target {0:N1} deg off the nose, on the screen after {1} frames: {2}" -f (Front-Angle), $n,
           [regex]::Match((S 'ship'), 'w2s target=\S+').Value)
        Capture-Moment 'front'
    }
    Mark 'end front'
    L "  $(S 'tap USER_MANEUVER_FREE_FLIGHT')"
    Stop-Records $dir
}

# ---- the menus (326_ "MENUS"): each screen reached by its own control, then settled; a moment that fails is named in the log
# and the scene goes on with the next (its result ERROR, so the walk's exit is not 0)
function P8([uint32]$a) { $x = ((S ('peek 0x{0:X} 1' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return -1 }; [Convert]::ToInt32($x[1].Trim(), 16) }
function Vis([string]$n) { (S "visible $n") -match '^visible' }
$script:menuErr = @()
function Try-Moment([string]$tag, [scriptblock]$body) {
    Mark "begin $tag"
    try { & $body; L "  $tag`: captured" } catch { L "  $tag ERROR: $_"; $script:menuErr += $tag; if ("$_" -match 'engine exited') { throw } }
    Mark "end $tag"
}
# the Options screen (NN_Preferences, docs\game\menus.md "NN_Preferences page switch"): each page by its own page button;
# a page's rows come up 1.5-3 s after it opens (kb menu-screens.md), so each is taken 240 frames (4 s) after its button
function Options-Pages([string]$pre, [string[]]$pages) {
    $null = StepUntil { Vis 'keymapButton' } 'the Options screen' 900 2
    Step 240; Capture-Moment "${pre}_first"
    foreach ($p in $pages) {
        Try-Moment "${pre}_$p" {
            if (-not (Vis $p)) { throw "cannot judge: no visible $p" }
            L "    $(S "click $p")"
            Step 240; Capture-Moment "${pre}_$p"
        }
    }
}
function Scene-Frontend([string]$dir) {
    $script:usePasses = $true
    $null = StepUntil { (S 'frontmodel') -match '^main' } 'the main menu' 1200 5
    Step 240   # (the main menu's buttons slide in)
    Start-Records $dir
    Step 20
    Try-Moment 'main' { Capture-Moment 'main' }
    Try-Moment 'options' {
        $r = S 'frontpress options'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        Options-Pages 'options' @('interfaceButton', 'keymapButton', 'VideoButton', 'AudioButton', 'CreditsButton')
        L "    back: $(S 'click MainMenuButton')"
        $null = StepUntil { (S 'frontmodel') -match '^main' } 'the main menu again' 900 2
        Step 120
    }
    Try-Moment 'load' {
        $r = S 'frontpress loadgame'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'frontmodel') -match '^load rows=' } 'the load screen' 900 2
        Step 120; Capture-Moment 'load'
        L "    select: $(S 'frontpress select 0')"
        Step 60; Capture-Moment 'load_selected'
        L "    back: $(S 'frontpress back')"
        $null = StepUntil { (S 'frontmodel') -match '^main' } 'the main menu again' 900 2
        Step 120; Capture-Moment 'main_again'
    }
    Stop-Records $dir
    if ($script:menuErr.Count) { throw "the moments $($script:menuErr -join ', ') failed (run.log)" }
}
function Scene-Windows([string]$dir) {
    $script:usePasses = $true
    Load-Stepped 'SaveC706.fl'
    Step 120
    Start-Records $dir
    Step 20
    Try-Moment 'flight' { Capture-Moment 'flight' }
    # the NeuroNet windows, opened and closed by their own commands; open = the manager's window set and no slide / switch
    # (e1_walk.ps1 Close-NN's rules: the NeuroNet manager 0x66D3F0, audit 316_)
    $m = Peek32 0x66D3F0
    foreach ($k in @(@('USER_NAV_MAP', 'navmap'), @('USER_INVENTORY', 'inventory'), @('USER_PLAYER_STATS', 'status'), @('USER_STORY_STAR', 'log'), @('USER_HELP', 'help'))) {
        Try-Moment $k[1] {
            $null = S "tap $($k[0])"
            $null = StepUntil { (Peek32 ($m + 0x3A8)) -and -not (P8 ($m + 0x348)) -and -not (P8 ($m + 0x368)) } "$($k[0]) open" 600
            Step 60; Capture-Moment $k[1]
            $null = S "tap $($k[0])"
            $null = StepUntil { -not (Peek32 ($m + 0x50C)) -and -not (P8 ($m + 0x348)) -and -not (P8 ($m + 0x368)) } "$($k[0]) closed" 600
            Step 60
        }
    }
    # the pause menu (`pause`: Escape's open, its refusals first) and what it opens, by its own buttons (pause_rules.h codes)
    Try-Moment 'pause' {
        $r = S 'pause'; if ($r -notmatch 'requested|already') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'pausemodel') -notmatch 'not open' } 'the pause menu' 300
        Step 60; Capture-Moment 'pause'
    }
    foreach ($w in @(@(3, 'pause_load'), @(2, 'pause_save'))) {
        Try-Moment $w[1] {
            $r = S "pausepress $($w[0])"
            # (the pause menu in space offers no SAVE: 0.7.1 1280x800, `pausepress 2` "no button with that code"; the game saves docked)
            if ($r -match 'no button with that code') { L "    $($w[1]): not offered by this pause menu ($r)"; return }
            if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
            $null = StepUntil { (S 'savesmodel') -notmatch 'not open' } "the $($w[1]) window" 600
            Step 90; Capture-Moment $w[1]
            L "    close: $(S 'savespress close')"
            $null = StepUntil { (S 'savesmodel') -match 'not open' } "the $($w[1]) window closed" 600
            Step 30
            if ((S 'pausemodel') -match 'not open') { $null = S 'pause'; $null = StepUntil { (S 'pausemodel') -notmatch 'not open' } 'the pause menu again' 300; Step 60 }
        }
    }
    Try-Moment 'pause_options' {
        $r = S 'pausepress 4'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        Options-Pages 'pause_options' @('interfaceButton', 'keymapButton', 'VideoButton', 'AudioButton')
        L "    close: $(S 'click PreferencesCloseButton')"
        $null = StepUntil { -not (Vis 'keymapButton') } 'the Options screen closed' 600
        Step 30
    }
    if ((S 'pausemodel') -notmatch 'not open') { L "  resume: $(S 'pausepress 1')"; Step 60 }
    Stop-Records $dir
    if ($script:menuErr.Count) { throw "the moments $($script:menuErr -join ', ') failed (run.log)" }
}

# ---- the save lists' rules (tests\game\menu_rows.ps1's two, from the game's own numbers: `menuprobe rows`), each line into <dir>\rules.txt:
# the rows drawn fit the panel (rows x line <= the panel's room + a quarter line, both columns); -End: the bar reaches the last save
$script:ruleBad = @()
function Rules([string]$dir, [string]$where, [switch]$End) {
    $t = "$(S 'menuprobe rows')"
    $rf = Join-Path $dir 'rules.txt'
    Add-Content -LiteralPath $rf "# $where`: $($t -replace "`r?`n", ' | ')"
    $cols = @(foreach ($m in [regex]::Matches($t, '(?m)^(names|dates) count (\d+) rows (\d+) first (\d+) box [\d.]+ room ([\d.]+) line (\d+)')) {
        [pscustomobject]@{ Col = $m.Groups[1].Value; Count = [int]$m.Groups[2].Value; Rows = [int]$m.Groups[3].Value; First = [int]$m.Groups[4].Value
                           Room = [double]$m.Groups[5].Value; Line = [int]$m.Groups[6].Value }
    })
    $checks = @(, @(($cols.Count -eq 2), "$where`: both columns read"))
    foreach ($c in $cols) {
        $n = [Math]::Min($c.Rows, $c.Count)
        $checks += , @(($n * $c.Line -le $c.Room + $c.Line / 4), "$where $($c.Col): the rows drawn fit the panel ($n x $($c.Line) px vs $([Math]::Round($c.Room)) px)")
    }
    if ($End -and $cols.Count) { $c = $cols[0]; $checks += , @(($c.First + [Math]::Min($c.Rows, $c.Count) -ge $c.Count), "$where`: the bar reaches the last save (first $($c.First) + $($c.Rows) rows of $($c.Count))") }
    # (judged under HUD 2 only, whose skin draws the lists (menu_rows.ps1's subject); at hud_style 0 the list is the game's own
    # and a miss is reported as `info`: 3 Dec 2026, 3840x2160 hud_style 0, the game's own save list 16 x 63 px in its 987 px panel)
    foreach ($k in $checks) {
        $word = if ($k[0]) { 'ok' } elseif ($Hud -eq 'hud2') { 'FAIL' } else { 'info' }
        Add-Content -LiteralPath $rf ("{0,-4} {1}{2}" -f $word, $k[1], $(if ($word -eq 'info') { " (the game's own list at hud_style 0: reported, not judged)" }))
        if ($word -eq 'FAIL') { $script:ruleBad += $k[1]; L "    RULE FAILED: $($k[1])" }
        elseif ($word -eq 'info') { L "    rule (info, the game's own list): $($k[1])" }
    }
    $cols
}
function Saves-Rows { [int][regex]::Match((S 'savesmodel'), '\brows=(\d+)').Groups[1].Value }
# a confirm answered NO by its own button (NN_Confirm's Confirm_delBtnNo: nothing written, docs\game\menus.md "Save, overwrite, delete")
function Asking { (S 'visible Confirm_delBtnNo') -match '^visible' }
function Confirm-No([string]$what) {
    L "    no: $(S 'click Confirm_delBtnNo')"
    $null = StepUntil { -not (Asking) } "$what answered no" 300
    Step 30
}
# the save and delete dialogs (gap list unit 7): the front end's load list and its DELETE confirm, then SaveC701 (docked at Manhattan:
# the pause menu offers SAVE there, docs\game\menus.md "Pause menu") with its save list (scrolled to its end), a row selected, SAVE's
# overwrite confirm (IDS 1798), DELETE's confirm (IDS 1884), MAIN MENU's confirm (IDS 1883), and the docked load list (to its end).
# Every confirm answered NO; SAVE is pressed only when the window's own rule says it asks (`savesmodel` save_confirm, saves_screen.cpp:99),
# so nothing is ever written; the save count is read again after each answer. The player files are put back byte for byte anyway.
function Scene-Saves([string]$dir) {
    $script:usePasses = $true
    $null = StepUntil { (S 'frontmodel') -match '^main' } 'the main menu' 1200 5
    Step 240
    Start-Records $dir
    Step 20
    Try-Moment 'front_load' {
        $r = S 'frontpress loadgame'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'frontmodel') -match '^load rows=' } 'the load screen' 900 2
        Step 120
        $null = StepUntil { (S 'menuprobe rows') -match '^front' } 'the front list''s rows' 120
        $null = Rules $dir 'front'
        Capture-Moment 'front_load'
    }
    Try-Moment 'front_delete' {
        # the first row DELETE may act on (AutoSave / Restart are the game's own: DELETE off)
        $row = -1
        foreach ($i in 0..8) {
            $null = S "frontpress select $i"; Step 10
            if ((S 'frontmodel') -match '(?m)^DeleteCharacter named=1 shown=1 enabled=1') { $row = $i; break }
        }
        if ($row -lt 0) { throw 'cannot judge: no row of the first 9 lets DELETE act' }
        $rows0 = [int][regex]::Match((S 'frontmodel'), 'load rows=(\d+)').Groups[1].Value
        L "    row $row`: $(((S 'frontmodel') -split "`n")[0])"
        $r = S 'frontpress delete'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'frontmodel') -match 'asking=1' -and (Asking) } 'the delete question' 300
        Step 60; Capture-Moment 'front_delete'
        Confirm-No 'the front delete question'
        $rows1 = [int][regex]::Match((S 'frontmodel'), 'load rows=(\d+)').Groups[1].Value
        if ($rows1 -ne $rows0) { throw "a save went: $rows0 -> $rows1 rows" }
    }
    Load-Stepped 'SaveC701.fl' 'docked'
    Step 120
    Try-Moment 'pause_docked' {
        $r = S 'pause'; if ($r -notmatch 'requested|already') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'pausemodel') -notmatch 'not open' } 'the pause menu' 300
        L "    $(S 'pausemodel')"
        Step 60; Capture-Moment 'pause_docked'
    }
    Try-Moment 'save' {
        $r = S 'pausepress 2'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'savesmodel') -match '^mode=2 ' } 'the save list' 600
        Step 90
        $null = Rules $dir 'save'
        Capture-Moment 'save'
    }
    Try-Moment 'save_end' {
        L "    $(S 'scroll LoadSave_Scroll 999')"
        Step 30
        $null = Rules $dir 'save_end' -End
        Capture-Moment 'save_end'
        L "    $(S 'scroll LoadSave_Scroll -999')"
        Step 30
    }
    $n0 = Saves-Rows
    Try-Moment 'save_selected' {
        # Save0e2b ("Save", 2021; in the test install, so in every instance and proof copy): its description fits the edit
        $sel = S 'menuprobe select Save0e2b.fl'
        $m = [regex]::Match($sel, 'row (\d+) sent selected (\d+)')
        if (-not $m.Success -or $m.Groups[1].Value -ne $m.Groups[2].Value) { throw "cannot judge: Save0e2b.fl not selected ($sel)" }
        Step 60
        L "    $(((S 'savesmodel') -split "`n")[0])"
        Capture-Moment 'save_selected'
    }
    Try-Moment 'save_overwrite' {
        $sm = ((S 'savesmodel') -split "`n")[0]
        if ($sm -notmatch 'file=Save0e2b\.fl' -or $sm -match 'save_confirm=0\b') { throw "cannot judge: SAVE would not ask ($sm): not pressed" }
        $r = S 'savespress save'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'savesmodel') -match '\bconfirm=4\b' -and (Asking) } 'the overwrite confirm' 300
        Step 60; Capture-Moment 'save_overwrite'
        Confirm-No 'the overwrite confirm'
    }
    Try-Moment 'save_delete' {
        if ((S 'savesmodel') -notmatch 'file=Save0e2b\.fl') { throw "cannot judge: the row is no longer selected: not pressed" }
        $r = S 'savespress delete'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'savesmodel') -match '\bconfirm=1\b' -and (Asking) } 'the delete confirm' 300
        Step 60; Capture-Moment 'save_delete'
        Confirm-No 'the delete confirm'
    }
    Try-Moment 'save_mainmenu' {
        $r = S 'savespress mainmenu'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'savesmodel') -match '\bconfirm=2\b' -and (Asking) } 'the main menu confirm' 300
        Step 60; Capture-Moment 'save_mainmenu'
        Confirm-No 'the main menu confirm'
    }
    $n1 = Saves-Rows
    if ($n1 -ne $n0) { $script:menuErr += 'save_count'; L "  ERROR: the save list changed: $n0 -> $n1 rows" }
    L "    close: $(S 'savespress close')"
    $null = StepUntil { (S 'savesmodel') -match 'not open' } 'the save list closed' 600
    Step 30
    Try-Moment 'load_docked' {
        if ((S 'pausemodel') -match 'not open') { $null = S 'pause'; $null = StepUntil { (S 'pausemodel') -notmatch 'not open' } 'the pause menu again' 300; Step 60 }
        $r = S 'pausepress 3'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
        $null = StepUntil { (S 'savesmodel') -match '^mode=1 ' } 'the load list' 600
        Step 90
        $null = Rules $dir 'load'
        Capture-Moment 'load_docked'
    }
    Try-Moment 'load_end' {
        L "    $(S 'scroll LoadSave_Scroll 999')"
        Step 30
        $null = Rules $dir 'load_end' -End
        Capture-Moment 'load_end'
    }
    L "    close: $(S 'savespress close')"
    $null = StepUntil { (S 'savesmodel') -match 'not open' } 'the load list closed' 600
    Step 30
    if ((S 'pausemodel') -notmatch 'not open') { L "  resume: $(S 'pausepress 1')"; Step 60 }
    Stop-Records $dir
    if ($script:ruleBad.Count) { $script:menuErr += 'rules' }
    if ($script:menuErr.Count) { throw "the moments $($script:menuErr -join ', ') failed (run.log, rules.txt)" }
}

# NEW GAME (gap list unit 7, "NEW GAME rooms"): the main menu's NEW GAME by its own button, the intro movie skipped natively (Movie.dll's
# loop runs outside the frame loop, docs\game\engine.md "Movies", so a helper thread sends `movieskip` on the subtitles' channel, which
# answers inside that loop, while the walk's step waits), the mission's start loaded in stepped frames, then the first room as the
# player meets it: the game's message box when one stands (captured, then OK), the room settled. Saves the start writes are taken
# away by the restore (the player files byte for byte).
function Scene-NewGame([string]$dir) {
    $script:usePasses = $true
    $null = StepUntil { (S 'frontmodel') -match '^main' } 'the main menu' 1200 5
    Step 240
    Start-Records $dir
    Step 20
    $skips = [Management.Automation.PSDataCollection[psobject]]::new()
    $ps = [powershell]::Create()
    $null = $ps.AddScript({
        param($flsub)
        . $flsub
        $t = [Diagnostics.Stopwatch]::StartNew()
        while ($t.Elapsed.TotalSeconds -lt 1200) {
            try { if ((Send-FLS 'movieskip' 300) -match '^skipping') { "movie skipped at $([math]::Round($t.Elapsed.TotalSeconds, 1)) s" } } catch {}
            Start-Sleep -Milliseconds 250
        }
    }).AddArgument((Join-Path $repo 'tools\test\harness\flsub.ps1'))
    $null = $ps.BeginInvoke([Management.Automation.PSDataCollection[psobject]]::new(), $skips)
    try {
        Try-Moment 'newgame' {
            $r = S 'frontpress newgame'; if ($r -notmatch '^pressed') { throw "cannot judge: $r" }
            # (the opening's story cutscene in space cannot be skipped: HD Edition skips story cinematics "excluding space cutscenes",
            # tools\test\harness\flctl.rooms.ps1 Skip-FLAnimation; waited out, 10 min of game time at most)
            $n = 0; $was = ''
            while (($m = Mode) -ne 'docked') {
                if ($m -ne $was) { L "    frame $n`: mode $m ($([regex]::Match((S 'state'), 'camera=\S+').Value))"; $was = $m }
                if ($m -eq 'cutscene') { StepLong 10; $n += 10 } else { StepLong 1; $n++ }
                if ($n -gt 36000) { throw "cannot judge: not docked $n frames after NEW GAME (mode $m)" }
            }
            # (ReadAll, never an enumeration: an open PSDataCollection's enumerator waits for its end - 3 Dec 2026, a walk held forever)
            L "    docked $n frames after NEW GAME: $(($skips.ReadAll() | ForEach-Object { "$_" }) -join '; ')"
            Step 300   # (the room's entry settled)
            if ((S 'visible MMOkButton') -match '^visible') {
                Capture-Moment 'newgame_message'
                L "    ok: $(S 'click MMOkButton')"
                $null = StepUntil { (S 'visible MMOkButton') -notmatch '^visible' } 'the message box closed' 300
                Step 120
            }
            # the room as the player meets it: on 0.7.1 the opening's own scene on Manhattan's launch pad (the news: the room's
            # buttons down, the newscaster's subtitle; tests\game\mod_rows.ps1 -Case rooms' subject) - `newgame_scene`; a room
            # with its buttons up (`hotspots` ready, room.cpp NavBusy) - `newgame_room`. (3 Dec 2026: the scene still stood 7200
            # frames on, and one USER_CANCEL a second for 3600 frames did not end it; the room's buttons are the docked walks')
            $busy = (((S 'hotspots') -split "`n")[-1])
            L "    room: $busy"
            if ($busy -match 'busy: scene') { Capture-Moment 'newgame_scene' }
            elseif ($busy -match ' ready$') { Capture-Moment 'newgame_room' }
            else { throw "cannot judge: the room neither in its scene nor ready ($busy)" }
        }
    } finally { $ps.Stop(); $ps.Dispose() }
    Stop-Records $dir
    if ($script:menuErr.Count) { throw "the moments $($script:menuErr -join ', ') failed (run.log)" }
}

# The world as the game holds it at a frame (the player's ship, every contact): two runs' world.txt compared tell from which
# frame the world itself differs (e3_agree.py), apart from what any HUD draws of it.
function World([string]$dir, [string]$at) {
    $w = Join-Path $dir 'world.txt'
    Add-Content -LiteralPath $w "== frame $at", ((S 'seed state').Trim()), ((S 'ship').Trim()), ((S 'contacts').Trim())
}
# the game thread's random state after every frame of the fight (rand.txt: frame, holdrand): where two runs' streams part
$script:rand = [Text.StringBuilder]::new()
# -RandWatch: trace.txt, per frame from the seed through the load to the 30th flying frame: the random state and the world's exact
# bits (`worldbits`): which parts first, the stream or the world (audit 338_ part 3)
$script:traceFile = ''
function Trace([string]$tag) {
    if (-not $script:traceFile) { return }
    $wb = ((S 'worldbits') -split "`n")[0].Trim()
    Add-Content -LiteralPath $script:traceFile "$($script:frame) $tag $((S 'seed state') -replace '^seed state ', '' -replace ' at=.*', '') $wb"
}
function StepRand([int]$n) { for ($i = 0; $i -lt $n; $i++) { Step 1; $null = $script:rand.AppendLine("$($script:frame) $((S 'seed state') -replace '^seed state ', '')") } }

function Scene-Fight([string]$dir, [string]$save) {
    $script:usePasses = $false
    New-Item -ItemType Directory -Force $dir | Out-Null
    if ($RandWatch) { $script:traceFile = Join-Path $dir 'trace.txt' }
    Load-Stepped $save
    $watch = $RandWatch -and ((S 'seed state') -match 'at=(0x[0-9A-F]+)')
    # (-ExecWatch '<module+offset>[:<n>]': the calls of that function instead, each with its return address and its n-th stack
    #  argument, default the first)
    $wcmd = if ($ExecWatch) { $ew = $ExecWatch -split ':'; "watch $($ew[0]) $(if ($ew.Count -gt 1) { $ew[1] } else { 1 }) x game" } elseif ($watch) { "watch $($Matches[1]) 4 w game" } else { '' }
    if ($watch) { L "  watch: $wcmd -> $(S $wcmd)" }
    foreach ($k in 0..($TraceFrames - 1)) {
        if ($k -in 0, 1, 2, 5, 10, 20) { World $dir "load+$k" }
        if ($watch) { Add-Content -LiteralPath (Join-Path $dir 'randwatch.txt') "== frame $($script:frame)", (S 'watch report'); $null = S $wcmd }
        StepRand 1
        Trace "fly+$k"
    }
    $script:traceFile = ''
    if ($watch) { $null = S 'watch stop' }
    Start-Records $dir
    if ($Hud -eq 'hud2') {   # (the reticle's facts run with HUD 2 only: modules\hud\src\hud2.cpp ReticleFrame)
        $null = S 'hud2 reticle reset'
        L "  $(S "hud2 reticle trace $FightFrames $(Join-Path $dir 'reticle.tsv')")"
    }
    StepRand 120   # (the watcher's settled start: 10 traced frames before the mark, the zone's alerts armed: 1.5 s in space)
    Mark 'begin fight'
    $done = 120
    while ($done -lt $FightFrames - 30) {
        StepRand 30; $done += 30
        if ((Mode) -ne 'space') { L "  left space after $done frames (mode $(Mode))"; break }
        World $dir "fight+$done"
        if ($done % 150 -eq 0) { Capture-Moment "fight$done" }   # (-Capture: the fight's HUD every 2.5 s - hits, the zone's steps, the bars)
    }
    Mark 'end fight'   # (before the trace's end: the watcher's settled end is the 10 traced frames after the mark)
    Step 12
    if ($Hud -eq 'hud2') { L "  $(((S 'hud2 reticle') -split '\| counts ')[-1])" }
    [IO.File]::WriteAllText((Join-Path $dir 'rand.txt'), $script:rand.ToString())
    Stop-Records $dir
}

$exit = 0
$timing = [ordered]@{}
$results = [ordered]@{}
try {
    # ------------------------------------------------------------ the build in place, the engine started hidden
    $dep = & (Join-Path $Checkout 'tools\test\deploy.ps1') -Release -NoBuild -NoStart -Instance $Instance 2>&1 | ForEach-Object { "$_" }
    L "deploy: $(($dep | Select-Object -Last 1))"
    Assert-FLWillLoad $exeDir; Assert-FLDataSeparate; Assert-FLNoFullscreen $exeDir
    if ($Capture) {   # the flight proof: the test DLL's capture for this run only (dacom.ini is in the snapshot; the DLL is removed after)
        $mp = Join-Path $Checkout 'build\mptest\flmptest.dll'
        if (-not (Test-Path -LiteralPath $mp)) { throw "no $mp (tools\build\buildlock.ps1 mptest)" }
        Copy-Item -LiteralPath $mp (Join-Path $exeDir 'flmptest.dll') -Force
        $dacom = Join-Path $exeDir 'dacom.ini'
        $lines = [Collections.Generic.List[string]](Get-Content -LiteralPath $dacom)
        $at = $lines.FindIndex([Predicate[string]] { param($l) $l.Trim() -ieq '[Libraries]' })
        if ($at -lt 0) { throw 'dacom.ini has no [Libraries]' }
        $lines.Insert($at + 1, 'flmptest.dll'); Set-Content -LiteralPath $dacom $lines
        New-Item -ItemType Directory -Force (Join-Path $Out 'capture') | Out-Null
        $env:FLVIBED_CLASSICREF = Join-Path $Out 'capture'
    }
    $env:FLVIBED_TEST = '1'; $env:FLVIBED_BACKGROUND = '1'; $env:FLVIBED_ENGINE = '1'; $env:FLVIBED_ENGINE_PARENT = "$PID"
    try { $gamePid = [E0Watch]::StartEngine((Join-Path $exeDir 'Freelancer.exe'), $exeDir) }
    finally { foreach ($v in 'FLVIBED_TEST', 'FLVIBED_BACKGROUND', 'FLVIBED_ENGINE', 'FLVIBED_ENGINE_PARENT', 'FLVIBED_CLASSICREF') { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } }
    L "engine pid $gamePid (bound to this walk, pid $PID)"
    $clk = { [E0Watch]::Clock.Elapsed.TotalSeconds }
    $menu = $null
    while ((& $clk) -lt $StartLimitSec) {
        $code = [uint32]0; if ([E0Watch]::Exited([ref]$code)) { throw ("cannot judge: the engine exited at its start (code 0x{0:X8})" -f $code) }
        try { $null = Send-FLS 'movieskip' 300 } catch {}   # (each startup movie skipped natively: the subtitles host answers inside the movie loop)
        try { if ([int]([regex]::Match((Send-FLS 'state' 300), '(?m)^frames (\d+)').Groups[1].Value) -gt 0) { $menu = & $clk; break } } catch {}
        Start-Sleep -Milliseconds 50   # (the start has no event to wait on: the channel appears when the DLL is up)
    }
    if (-not $menu) { throw "cannot judge: the engine did not reach the main menu in $StartLimitSec s" }
    $timing.menu = [math]::Round($menu, 1)
    $style = if ($Hud -eq 'hud2') { 2 } else { 0 }
    L "fixeddt: $(Send-FL 'fixeddt 60') | hud_fade: $(Send-FL 'set hud_fade 0') | input: $(Send-FL 'set input_mode 1') | style: $(Send-FL "set hud_style $style")"
    if ($Hud -eq 'hud2') { L "old flight HUD (bench record records it; the new one on by default since 18 Dec 2026): $(Send-FL 'hud2 core 0')" }
    $script:c = [EngineClient]::new($Instance, $gamePid)
    if ($Capture) {
        $af = Join-Path $Out 'capture\addr.txt'
        if (-not (Test-Path -LiteralPath $af)) { throw "cannot judge: no $af (flmptest.dll's capture did not start)" }
        $script:arm = [regex]::Match((Get-Content -LiteralPath $af -Raw), 'arm (0x[0-9A-F]+)').Groups[1].Value
        L "capture: arm at $($script:arm)"
    }
    L "hold: $($script:c.Hold())"
    # a new ship's outline in the frame that asks for it (the worker's time otherwise: modules\hud\src\npcicons.cpp)
    if ($Hud -eq 'hud2') { $r = S 'npcicons sync on'; L "outlines: $r"; if ($r -notmatch 'sync on') { throw "cannot judge: $r" } }
    $tw = [Diagnostics.Stopwatch]::StartNew()
    foreach ($sc in $Scenes) {
        $dir = if ($Inner) { $Out } else { Join-Path $Out $sc }   # (a child walk's folder is its scene's)
        $ts = [Diagnostics.Stopwatch]::StartNew(); $f0 = $script:frame
        L "scene $sc"
        try {
            switch ($sc) {
                'target_cruise' { Scene-TargetCruise $dir }
                'drainhit' { Scene-Fight $dir 'SaveG004.fl' }
                'noshield' { Scene-Fight $dir 'SaveG004ns.fl' }
                'frontend' { Scene-Frontend $dir }
                'windows' { Scene-Windows $dir }
                'saves' { Scene-Saves $dir }
                'newgame' { Scene-NewGame $dir }
                default { throw "no scene $sc" }
            }
            $results[$sc] = 'walked'
        } catch {
            L "scene $sc ERROR: $_"; $results[$sc] = "ERROR: $_"; $exit = 1
            if ("$_" -match 'engine exited') { throw }
            try { $null = S 'uitrace stop'; $null = S 'engine report stop'; $null = S 'hud2 bench record 0'; if ($Hud -eq 'hud2') { $null = S 'hud2 bench passes 0' } } catch {}
        }
        L ("scene {0}: {1} frames in {2:N1} s" -f $sc, ($script:frame - $f0), $ts.Elapsed.TotalSeconds)
    }
    $timing.walk = [math]::Round($tw.Elapsed.TotalSeconds, 1)
    $timing.frames = $script:frame
    $timing.channel = '{0} commands {1:N2} ms each; {2} steps {3:N2} ms a frame; early wakes {4}' -f $script:c.Commands, ($script:c.CommandMs / [math]::Max(1, $script:c.Commands)), $script:c.Steps, ($script:c.StepMs / [math]::Max(1, $script:c.Steps)), $script:c.EarlyWakes
    L "clock: $((S 'wallclock state').Trim())"
    $st = (S 'engine state') -split "`n"
    L $st[0]
    $eng = [int64][regex]::Match($st[0], ' stepped=(\d+)').Groups[1].Value
    # every step counted once: the engine's ended stepped frames are the walk's (E1's verifier F1: a step never ends early)
    if ($eng -ne $script:frame) { L "STEPS DISAGREE: the walk stepped $($script:frame), the engine counts $eng"; $exit = 1 } else { L "steps agree: $eng" }
} catch { L "ERROR: $_ $($_.ScriptStackTrace)"; $exit = 1 } finally {
    if ($script:c) { try { $script:c.Dispose() } catch {} }
    try { [E0Watch]::Kill(); $code = [uint32]0; $null = [E0Watch]::WaitExit(15000, [ref]$code) } catch {}
    try {
        [E0Watch]::Stop()
        L ("hidden: top-level SHOW events {0}, samples with a visible top-level window {1} of {2}, foreground events {3}" -f [E0Watch]::TopLevelShows, [E0Watch]::VisibleSamples, [E0Watch]::Samples, [E0Watch]::ForegroundEvents)
        L ("silent: audio sessions {0}, peak max {1}, samples above 0: {2}" -f [E0Watch]::AudioSessionsSeen, [E0Watch]::MaxPeak, [E0Watch]::LoudSamples)
    } catch { L "watcher: $($_.Exception.Message)" }
    foreach ($n in 'uitrace.txt', 'engine.txt') { $p = Join-Path $exeDir $n; if (Test-Path -LiteralPath $p) { Move-Item -LiteralPath $p (Join-Path $Out $n) -Force } }
    foreach ($n in 'FLController.log') { $p = Join-Path $exeDir $n; if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p (Join-Path $Out $n) } }
    if ($Capture) {
        $mpLive = Join-Path $exeDir 'flmptest.dll'
        for ($try = 0; $try -lt 120 -and (Test-Path -LiteralPath $mpLive); $try++) { try { [IO.File]::Delete($mpLive) } catch { Start-Sleep -Milliseconds 250 } }   # (a just-ended engine holds its DLLs a moment)
        if (Test-Path -LiteralPath $mpLive) { L "NOT IDENTICAL: $mpLive left"; $exit = 1 }
        $ml = Join-Path $inst 'SAVE\mptest\mptest.log'
        if (Test-Path -LiteralPath $ml) { Copy-Item -LiteralPath $ml (Join-Path $Out 'mptest.log') }
        # (a frame as the capture wrote it, .bmp, or packed by the store's upkeep, .png: framestore.cpp; each moment once)
        $got = @(Get-ChildItem -LiteralPath (Join-Path $Out 'capture') -Filter 'frame_*' -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.bmp', '.png' } | ForEach-Object BaseName | Sort-Object -Unique).Count
        L "capture: $($script:captured) frames armed, $got written"
        if ($got -ne $script:captured) { $exit = 1 }
    }
    $r = Restore-Snap
    L $r
    if ($r -ne 'restore: identical') { $exit = 1 }
}
$timing.game = [math]::Round(((Get-Date) - $t0).TotalSeconds, 1)
L ("timing: " + (($timing.GetEnumerator() | ForEach-Object { "$($_.Key) $($_.Value)" }) -join '; '))
if (-not $NoJudge) {
    $fb = Join-Path $repo 'build\bench\flbench.exe'
    $py = Join-Path $repo 'research\tools\ocr\.venv\Scripts\python.exe'
    if (-not (Test-Path -LiteralPath $fb)) { L "no $fb (tools\build\buildlock.ps1 bench)"; exit 1 }
    $tj = Get-Date
    foreach ($sc in $Scenes) {
        $dir = if ($Inner) { $Out } else { Join-Path $Out $sc }
        if (-not (Test-Path -LiteralPath (Join-Path $dir 'uitrace.txt'))) { L "judge $sc`: cannot judge (no trace)"; if ($exit -eq 0) { $exit = 6 }; continue }
        & $fb watch $dir --engine --install $inst | ForEach-Object { L "  watch $sc`: $_" }
        L "judge $sc watch: exit $LASTEXITCODE"
        if ($LASTEXITCODE -ge 5) { $exit = [math]::Max($exit, $LASTEXITCODE) } elseif ($LASTEXITCODE -eq 4 -and $exit -eq 0) { $exit = 4 }
        if ($Hud -eq 'hud2' -and (Test-Path -LiteralPath (Join-Path $dir 'clip'))) {
            & $fb seq (Join-Path $dir 'clip') --install $inst --json --out (Join-Path $dir 'seq.json') | ForEach-Object { L "  seq $sc`: $_" }
            L "judge $sc seq: exit $LASTEXITCODE"
            if ($LASTEXITCODE -ne 0 -and ($exit -eq 0 -or $LASTEXITCODE -gt $exit)) { $exit = $LASTEXITCODE }
        }
        if (Test-Path -LiteralPath (Join-Path $dir 'reticle.tsv')) {
            & $py -I (Join-Path $PSScriptRoot 'reticle_judge.py') (Join-Path $dir 'reticle.tsv') --case $sc | ForEach-Object { L "  reticle $sc`: $_" }
            L "judge $sc reticle: exit $LASTEXITCODE"
            if ($LASTEXITCODE -ne 0 -and ($exit -eq 0 -or $LASTEXITCODE -gt $exit)) { $exit = $LASTEXITCODE }
        }
    }
    L ("judge: {0:N1} s; in all {1:N0} s" -f ((Get-Date) - $tj).TotalSeconds, ((Get-Date) - $t0).TotalSeconds)
}
L "exit $exit"
exit $exit
