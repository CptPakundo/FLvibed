# The silent engine walks the docked screens (the native bench's unit E1, audit 326_ section 7, 332_): the chosen install's own
# Freelancer.exe with FLvibed's shipped DLL and every hook in place, hidden and silent (core\host\engine.cpp), loads a docked save
# and, held, is stepped frame by frame by this bench through B1's docked set (tools\bench\watch.ps1's transitions: the five
# NeuroNet closes F5-F9, the six opens and their closes, the ship dealer's final stage). Per frame the engine's DLL writes the
# game's control records (the UI trace, core\game\uitrace.h, B1's format) and its draw calls and model loads (`engine report`,
# tools\bench\README.md "The engine's report"); then `flbench watch --engine` judges the run with the watcher's rules and draws
# the flagged frames natively (the classic drawer, tools\bench\classic\). No picture is ever taken from the game.
#
#   e1_walk.ps1 -Instance <n> [-Checkout <FLvibed folder whose release build is deployed>] [-Size 1280x800] [-Only a,b] [-Out <dir>]
#               [-NoJudge]
#
# Every wait is on the engine's state after a step, never on time: a step returns when the engine rests at its hold again (its
# idle event, tools\bench\engine\engine_client.cs); each wait has a frame budget and fails by name ("cannot judge: <what>").
# The save loads (SaveC701, then SaveC7BP) run unheld: the game's load screen has its own loop. The instance's player files
# (SAVE\, EXE\FLvibed\ with saves.ini, EXE\*.ini) are copied before and put back byte for byte after (the run fails otherwise).
# Exit: 0 walked and judged (the findings say what was found), 1 the walk failed, 6 cannot judge.
#
# The proof walk (audit 326_ section 5, unit E2, 335_): -CaptureFrom <an earlier walk's run folder> adds the reference capture
# (tools\test\mptest\flmptest_classicref.h, the test DLL flmptest.dll listed in the instance's dacom.ini for this run only) and arms
# it for single frames: each transition's settled first frame, its frames around every frame that run's judge flagged (its
# findings.tsv, -2 .. +2: the hover timer's ToolTip moves by up to 3) and a settled frame before its end, counted from the
# transition's begin mark as that run's trace counts them. Each armed frame is drawn over a flat backdrop (black, grey by turns)
# and written with every draw call, the control records with the engine's pose of each control's mesh, the text calls and the
# material library into <Out>\capture\ (frame_<n>.*); <Out>\captures.tsv maps each to its transition and frame. These pictures
# are proof only, never shown (326_ N3): a normal walk takes none. flmptest.dll is removed after and the restore checks it.
#   -Instance: a number, or a named instance Get-FLInstanceRefusal admits (a prepared vanilla 1.1 install, flbench prove's
#   throw-away copy proof_<key>).
# -HudStyle 2 (the default): HUD 2's docked pages; the page waits read them (`basepage`). -HudStyle 0: the game's own classic
#   windows (326_ "PROOFS 2"; `basepage` answers nothing there - flbench prove's first trial, 23 Nov 2026: every open "not
#   reached"): a page is open when its window root is visible (`visible NN_Dealer` / NN_Repair / NN_ShipTrader /
#   NN_MissionVendor / NN_News: the roots each open adds, read from the 22 Nov proof walk's control records), the final stage
#   when the dealer's ContinueButton is; a page closes by its own close button (`click`, the game's press of that control), the
#   ship is chosen and bought the same way (a row's frame, then ShipTraderBuyButton).
# -Hud2Pages (with -CaptureFrom, -HudStyle 2): HUD 2's docked pages themselves: only each open's settled frame is captured,
#   through the cursor pass (HUD 2's pages are drawn there), with the page's scenes of that frame (`page scene`) in rec_<n>\.
# -NoRender: the engine draws nothing from its start (core\host\engine.cpp's render switch: no draws, clears, presents; route 1's
#   world, tools\bench\engine\world.ps1 -Op e1). Not with -CaptureFrom (a capture needs the drawn frame).
param([Parameter(Mandatory)][string]$Instance, [string]$Checkout = '', [string]$Size = '1280x800', [string[]]$Only = @(),
      [string]$Out = '', [int]$StartLimitSec = 300, [switch]$NoJudge, [string]$CaptureFrom = '', [ValidateSet(0, 2)][int]$HudStyle = 2,
      [switch]$Hud2Pages, [switch]$NoRender)
if ($Hud2Pages -and $HudStyle -ne 2) { Write-Host 'REFUSED: -Hud2Pages needs -HudStyle 2 (HUD 2 draws the pages)'; exit 1 }
if ($NoRender -and $CaptureFrom) { Write-Host 'REFUSED: -NoRender draws no frame for -CaptureFrom to capture'; exit 1 }
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\test\nogames.ps1'); Assert-FLGamesAllowed "tools\bench\engine\e1_walk.ps1 -Instance $Instance"   # (the no-games mode)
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
$W = [int]($Size -split 'x')[0]; $H = [int]($Size -split 'x')[1]
$tip = (git -C $Checkout rev-parse --short=8 HEAD).Trim()
$dirty = [bool](git -C $Checkout status --porcelain --untracked-files=no -- core modules)
if (-not $Out) { $Out = Join-Path $repo ("research\experience\bench\engine\{0:yyyyMMdd_HHmmss}_{1}_{2}" -f (Get-Date), $tip, $Size) }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'run.log'
$t0 = Get-Date
function L([string]$s) { $l = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $s; Add-Content -LiteralPath $log $l; Write-Host $l }
function Want([string]$tag) { -not $Only -or $Only -contains $tag -or ($Only | Where-Object { $tag -like $_ }) }
L "e1 walk: checkout $Checkout tip $tip$(if ($dirty) { ' (uncommitted changes in core / modules)' }) instance $Instance size $Size"
$bi = Join-Path $Checkout 'build\release\build_info.txt'
L "release build deployed: $(if (Test-Path -LiteralPath $bi) { (Get-Content -LiteralPath $bi -TotalCount 1) } else { 'none (tools\build\buildlock.ps1 release)' })"
if (Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$inst\*" }) { L "REFUSED: a game of instance $Instance runs"; exit 1 }

# ---- the instance's player files, byte for byte (watch.ps1's sets: SAVE\, EXE\FLvibed\ with saves.ini, EXE\*.ini)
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

# ---- the engine's channel (engine_client.cs) and the stepped waits
Add-Type -Path (Join-Path $PSScriptRoot 'e0_watch.cs')
Add-Type -Path (Join-Path $PSScriptRoot 'engine_client.cs')
$script:c = $null
$script:frame = 0 # frames stepped by this walk
function S([string]$cmd) { $script:c.Send($cmd) }
# the proof walk's plan: per transition the frames (counted from its begin mark) to capture
$script:plan = @{}; $script:capTag = ''; $script:off = 0; $script:arm = ''; $script:captured = 0
if ($CaptureFrom) {
    $ref = (Resolve-Path $CaptureFrom).Path
    $begin = @{}; $end = @{}; $f = 0
    foreach ($l in [IO.File]::ReadLines((Join-Path $ref 'uitrace.txt'))) {
        if ($l.StartsWith('F ')) { $f = [int]($l.Split(' ')[1]) }
        elseif ($l -match '^M begin (\S+)') { $begin[$Matches[1]] = $f }
        elseif ($l -match '^M end (\S+)') { $end[$Matches[1]] = $f }
    }
    $script:settledAt = @{}
    foreach ($t in $begin.Keys) { $script:plan[$t] = [Collections.Generic.HashSet[int]]::new(); $null = $script:plan[$t].Add(1); if ($end[$t]) { $null = $script:plan[$t].Add($end[$t] - $begin[$t] - 3); $script:settledAt[$t] = $end[$t] - $begin[$t] - 3 } }
    foreach ($row in (Import-Csv -LiteralPath (Join-Path $ref 'findings.tsv') -Delimiter "`t")) {
        if (-not $begin.ContainsKey($row.transition)) { continue }
        $k = [int]$row.picture - $begin[$row.transition]
        foreach ($d in -2..2) { if ($k + $d -ge 1) { $null = $script:plan[$row.transition].Add($k + $d) } }
    }
    $n = 0; foreach ($t in $script:plan.Keys) { $n += $script:plan[$t].Count }
    L "proof walk: $n frames planned from $ref"
}
function Step([int]$n = 1) {
    if (-not $script:arm) { $null = $script:c.Step($n); $script:frame += $n; $script:off += $n; return }
    for ($i = 0; $i -lt $n; $i++) {   # one frame at a time: a planned frame is armed just before its own step
        $script:off++
        $want = $script:capTag -and $script:plan.ContainsKey($script:capTag) -and $script:plan[$script:capTag].Contains($script:off)
        # -Hud2Pages: HUD 2's docked pages proven instead - only each page's settled frame (the plan's last of an open), the
        # capture through the cursor pass (flags 1: HUD 2's pages are drawn there) and the page's scenes of that frame
        # (`page scene`, hud2_ref.ps1 -Docked's way) into rec_<n>\ for hud2_check.ps1 -Run -Docked
        if ($want -and $Hud2Pages) { $want = $script:capTag -like 'open_*' -and $script:off -eq $script:settledAt[$script:capTag] }
        if ($want) {
            if ($Hud2Pages) {
                $rr = S "page scene 2 `"$(Join-Path $Out "rec_$($script:captured)")`" $($script:capTag)"
                if ($rr -notmatch '^page scene') { throw "cannot judge: page scene refused ($rr)" }
            }
            $a = S "call $($script:arm) 0x000000 0x808080 1 $(if ($Hud2Pages) { 1 } else { 0 })"
            if ($a -ne 'eax=0x00000000') { throw "cannot judge: the capture refused ($a)" }
            Add-Content -LiteralPath (Join-Path $Out 'captures.tsv') ("{0}`t{1}`t{2}`t{3}" -f $script:captured, $script:capTag, $script:off, ($script:frame + 1))
            $script:captured++
            if ($Hud2Pages) {   # the scenes written before the walk goes on (frames stepped here count as the walk's)
                $null = $script:c.Step(1); $script:frame++   # (the armed frame itself)
                for ($w = 0; $w -lt 600 -and (S 'page scene') -notmatch '\bleft=0\b'; $w++) { $null = $script:c.Step(1); $script:frame++; $script:off++ }
                if ((S 'page scene') -notmatch '\bleft=0\b') { throw 'cannot judge: the page scenes not written in 600 frames' }
                continue
            }
        }
        $null = $script:c.Step(1); $script:frame++
    }
}
# The rest of a transition once its page settled: $min frames, or on to the plan's end of this transition if that is later (a
# transition shorter than the plan walk's - the classic windows open and buy at once - still reaches every planned frame)
function RestOf([int]$min) {
    $e = if ($script:settledAt -and $script:capTag -and $script:settledAt.ContainsKey($script:capTag)) { $script:settledAt[$script:capTag] + 3 - $script:off } else { 0 }
    Step ([math]::Max($min, $e))
}
# Steps until $cond holds (checked before each step), at most $max frames: the frames it took; throws "cannot judge: <what>".
function StepUntil([scriptblock]$cond, [string]$what, [int]$max = 600, [int]$batch = 1) {
    for ($n = 0; $n -le $max; $n += $batch) { if (& $cond) { return $n }; Step $batch }
    throw "cannot judge: $what not reached in $max frames"
}
$FLB = $script:FLButtons
function Press([string]$b, [int]$hold = 2) { $script:c.Pad([uint32]$FLB[$b]); Step $hold; $script:c.Pad(0); Step 2 }
function P8([uint32]$a) { $x = ((S ('peek 0x{0:X} 1' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return -1 }; [Convert]::ToInt32($x[1].Trim(), 16) }
function P32([uint32]$a) { $x = ((S ('peek 0x{0:X} 4' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return 0 }; $b = $x[1].Trim() -split '\s+'; [Convert]::ToUInt32($b[3] + $b[2] + $b[1] + $b[0], 16) }
function BPRaw { (S 'basepage') -replace "[\r\n]+", ' ' }
function Kind {
    if ($HudStyle -eq 0) {   # the classic windows by their roots (the final stage first: it stands in NN_Dealer)
        if ((S 'visible ContinueButton') -match '^visible') { return 'final' }
        foreach ($k in @(@('NN_Dealer', 'dealer'), @('NN_Repair', 'repair'), @('NN_ShipTrader', 'ships'), @('NN_MissionVendor', 'board'), @('NN_News', 'news'))) {
            if ((S "visible $($k[0])") -match '^visible') { return $k[1] }
        }
        return ''
    }
    $s = BPRaw; if ($s -match '^basepage final ') { 'final' } elseif ($s -match '^basepage (ships|repair|prices|board) ') { $Matches[1] } else { [regex]::Match($s, 'kind=(\S+)').Groups[1].Value }
}
# the classic windows' own close buttons (-HudStyle 0), by the root that stands
$closeOf = @{ dealer = 'Inventory_Close'; repair = 'RepairCancelButton'; ships = 'ShipTraderCancelButton'; board = 'MissionVendorCloseButton'; news = 'NewsCloseButton' }
function Settled { $m = P32 0x66D3F0; -not (P32 ($m + 0x50C)) -and -not (P8 ($m + 0x348)) -and -not (P8 ($m + 0x368)) } # the NeuroNet manager: no slide, no switch (316_)
function Mark([string]$s) {
    $null = S "uitrace mark $s"
    if ($s -match '^begin (\S+)') { $script:capTag = $Matches[1]; $script:off = 0 } elseif ($s -match '^end ') { $script:capTag = '' }   # ($tag is the walk's own loop variable)
}
function RoomLine { ((S 'hotspots') -split "`n")[-1] }
# the room ready for input (Wait-FLRoomReady's rules, stepped): a mission popup closed natively, the room's entry skipped once as Escape does
function RoomReady([int]$max = 1200) {
    $st = @{ skipped = $false }
    $null = StepUntil {
        if ((S 'visible MMOkButton') -match '^visible') { $null = S 'click MMOkButton'; return $false }
        $r = RoomLine
        if ($r -match 'hotspots [1-9]\d* ready$') { return $true }
        if ((S 'visible OfferDialogAcceptButton') -match '^visible') { return $true }
        if (-not $st.skipped -and $r -match 'busy: (navbar|no navbar|scene)') { $null = S 'tap USER_CANCEL'; $st.skipped = $true }
        $false
    } 'the room ready' $max 2
}
# a room by its button (Goto-FLRoom's rules, stepped)
function GotoRoom([string]$label) {
    RoomReady
    $before = (((S 'hotspots') -split "`n") | Where-Object { $_ -notmatch '^hotspots ' }) -join "`n"
    $null = StepUntil { (S "goto $label") -match '^clicked' } "the room button $label" 120 6
    $null = StepUntil { ((((S 'hotspots') -split "`n") | Where-Object { $_ -notmatch '^hotspots ' }) -join "`n") -ne $before } "the room $label" 1200 2
    RoomReady
}
function Close-NN([string]$k, [string]$tag) {
    $m = P32 0x66D3F0
    $null = S "tap $k"
    $null = StepUntil { (P32 ($m + 0x3A8)) -and -not (P8 ($m + 0x348)) -and -not (P8 ($m + 0x368)) } "$k open" 600
    Step 40
    Mark "begin $tag"; $null = S "tap $k"
    $n = StepUntil { Settled } "$k closed" 600
    RestOf 40; Mark "end $tag"
    L "  $tag`: closed in $n frames"
    Step 10
}
function Open-Spot([string]$room, [string]$spot, [string]$tag) {
    RoomReady
    if ((S 'hotspots') -notmatch "(?m)^$spot\s") { GotoRoom $room }
    Step 60
    Mark "begin $tag"
    $null = StepUntil { (S "goto $spot") -match '^clicked' } "the room's $spot" 120 1
    $n = StepUntil { (Kind) -notin '', '0', 'none', 'unknown' } "the $tag page" 1200
    RestOf 60; Mark "end $tag"
    L "  $tag`: page after $n frames"
}
function Close-Page([string]$tag) {
    Mark "begin $tag"
    if ($HudStyle -eq 0) {
        $k = Kind
        if (-not $closeOf.ContainsKey($k)) { throw "cannot judge: $tag - no classic window stands (Kind '$k')" }
        $null = StepUntil { (S "click $($closeOf[$k])") -match '^clicked [^(]*$' } "$tag`: the $($closeOf[$k]) press" 120 1   # (a press in a slide is dropped: again)
    } else { Press 'B' }
    $n = StepUntil { (RoomLine) -match 'ready$' } "$tag closed" 900
    RestOf 40; Mark "end $tag"
    L "  $tag`: room ready after $n frames"
}

# ---- the saves: SaveC7BP written as watch.ps1 writes it (rank 10, damaged); the picture size in PerfOptions
$src = Join-Path (Get-FLSaveDir) 'SaveC701.fl'
$tx = [IO.File]::ReadAllText($src)
$tx = [regex]::Replace($tx, '(?m)^rank = \d+', 'rank = 10')
foreach ($hp in @{ 'HpShield01' = '0.5'; 'HpThruster01' = '0.4'; 'HpWeapon01' = '0.3'; 'HpWeapon02' = '0.6' }.GetEnumerator()) { $tx = [regex]::Replace($tx, "(?m)^(equip = \d+, $($hp.Key), )1(?=\r?$)", "`${1}$($hp.Value)") }
[IO.File]::WriteAllText((Join-Path (Get-FLSaveDir) 'SaveC7BP.fl'), $tx, [Text.Encoding]::ASCII)
$perf = Join-Path $inst 'SAVE\PerfOptions.ini'
[IO.File]::WriteAllText($perf, (Set-FLPerfSizeText (Get-Content -LiteralPath $perf -Raw) "$W" "$H"))

$exit = 0
$timing = [ordered]@{}
try {
    # ------------------------------------------------------------ the build in place, the engine started hidden
    $dep = & (Join-Path $Checkout 'tools\test\deploy.ps1') -Release -NoBuild -NoStart -Instance $Instance 2>&1 | ForEach-Object { "$_" }
    L "deploy: $(($dep | Select-Object -Last 1))"
    Assert-FLWillLoad $exeDir; Assert-FLDataSeparate; Assert-FLNoFullscreen $exeDir
    if ($CaptureFrom) {   # the proof walk: the test DLL's capture for this run only (dacom.ini is in the snapshot; the DLL is removed after)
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
    if ($NoRender) { $env:FLVIBED_ENGINE_RENDER = '0' }
    try { $gamePid = [E0Watch]::StartEngine((Join-Path $exeDir 'Freelancer.exe'), $exeDir) }
    finally { foreach ($v in 'FLVIBED_TEST', 'FLVIBED_BACKGROUND', 'FLVIBED_ENGINE', 'FLVIBED_ENGINE_PARENT', 'FLVIBED_CLASSICREF', 'FLVIBED_ENGINE_RENDER') { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } }
    L "render: $(if ($NoRender) { 'OFF (no draws, clears, presents)' } else { 'on' })"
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
    L ('load: ' + (Load-FLSave 'SaveC701.fl'))
    $timing.docked = [math]::Round((& $clk), 1)
    L "fixeddt: $(Send-FL 'fixeddt 60') | hud_fade: $(Send-FL 'set hud_fade 0') | input: $(Send-FL 'set input_mode 1') | style: $(Send-FL "set hud_style $HudStyle")"
    $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
    Wait-FLRoomReady
    $script:c = [EngineClient]::new($Instance, $gamePid)
    if ($CaptureFrom) {
        $af = Join-Path $Out 'capture\addr.txt'
        if (-not (Test-Path -LiteralPath $af)) { throw "cannot judge: no $af (flmptest.dll's capture did not start)" }
        $script:arm = [regex]::Match((Get-Content -LiteralPath $af -Raw), 'arm (0x[0-9A-F]+)').Groups[1].Value
        L "capture: arm at $($script:arm)"
    }
    L "hold: $($script:c.Hold())"   # (returns at rest: the report's first frame is whole)
    $tw = [Diagnostics.Stopwatch]::StartNew()
    Step 1
    L "report: $(S 'engine report engine.txt')"
    $armed = S 'uitrace 200000 uitrace.txt'
    L $armed
    if ($armed -notmatch '^uitrace armed') { throw "cannot judge: the DLL has no UI trace ($armed)" }
    Step 30
    foreach ($k in @('USER_STORY_STAR', 'USER_NAV_MAP', 'USER_INVENTORY', 'USER_PLAYER_STATS', 'USER_HELP')) {
        $tag = "close_$k"; if (-not (Want $tag)) { continue }
        try { Close-NN $k $tag } catch { L "$tag ERROR: $_"; $exit = 1; if ("$_" -match 'engine exited') { throw } }
    }
    foreach ($d in @(@('Trader', 'IDS_HOTSPOT_COMMODITYTRADER', 'commodity'), @('Equipment', 'IDS_HOTSPOT_EQUIPMENTDEALER', 'equipment'),
                     @('Equipment', 'IDS_NN_REPAIR_YOUR_SHIP', 'repair'), @('ShipDealer', 'IDS_HOTSPOT_SHIPDEALER', 'ships'),
                     @('Bar', 'IDS_HOTSPOT_MISSIONVENDOR', 'jobs'), @('Bar', 'IDS_HOTSPOT_NEWSVENDOR', 'news'))) {
        $tag = "open_$($d[2])"; if (-not (Want $tag)) { continue }
        try { Open-Spot $d[0] $d[1] $tag; Close-Page "leave_$($d[2])" } catch { L "$tag ERROR: $_"; $exit = 1; if ("$_" -match 'engine exited') { throw } }
    }
    if (Want 'open_final') {
        try {
            Mark 'load SaveC7BP'; Step 1
            L "run (the load screen has its own loop): $(S 'engine run')"
            L "  $(Load-FLSave 'SaveC7BP.fl')"
            $null = Wait-FLUntil { (Get-FLMode) -eq 'docked' } 'docked after SaveC7BP' 60
            Wait-FLRoomReady
            $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
            L "hold: $($script:c.Hold())"
            Step 30
            Open-Spot 'ShipDealer' 'IDS_HOTSPOT_SHIPDEALER' 'open_ships2'
            if ($HudStyle -eq 0) {
                # the classic ship dealer: each row's frame pressed in turn until its buy button is pressable, then the buy
                Mark 'begin open_final'
                $n = -1
                for ($i = 0; $i -lt 3 -and $n -lt 0; $i++) {
                    $r = S "click ShipTraderShipNameFrame$i"; Step 8
                    L "  ships row $i`: $r; buy: $(S 'click ShipTraderBuyButton')"
                    try { $n = StepUntil { (Kind) -eq 'final' } "row $i bought: the final stage" 240 } catch { if ("$_" -notmatch 'cannot judge') { throw } }
                }
                if ($n -lt 0) { throw 'cannot judge: no ship row led to the final stage' }
            } else {
            $rows = @([regex]::Matches((BPRaw), '\[([^\]]*)\]') | ForEach-Object { $_.Groups[1].Value })
            $pick = -1; for ($i = 0; $i -lt $rows.Count -and $pick -lt 0; $i++) { if ($rows[$i] -match 'ref=0 ') { $pick = $i } }
            L "  ships rows=$($rows.Count) pick=$pick"
            for ($i = 0; $i -lt $rows.Count -and [int][regex]::Match((BPRaw), ' sel=(-?\d+)').Groups[1].Value -ne $pick; $i++) { Press 'Down'; Step 8 }
            Step 20
            Mark 'begin open_final'
            $script:c.Pad([uint32]$FLB['A'])
            try { $n = StepUntil { (Kind) -eq 'final' } 'A held: the final stage' 480 } finally { $script:c.Pad(0) }
            }
            RestOf 60; Mark 'end open_final'
            L "  open_final: the final stage after $n frames"
        } catch { L "open_final ERROR: $_"; $exit = 1 }
    }
    Step 2
    L "uitrace: $(S 'uitrace stop')"
    L "report: $(S 'engine report stop')"
    $timing.walk = [math]::Round($tw.Elapsed.TotalSeconds, 1)
    $timing.frames = $script:frame
    $timing.channel = '{0} commands {1:N1} ms each; {2} steps {3:N2} ms a frame; early wakes {4}' -f $script:c.Commands, ($script:c.CommandMs / [math]::Max(1, $script:c.Commands)), $script:c.Steps, ($script:c.StepMs / [math]::Max(1, $script:c.Steps)), $script:c.EarlyWakes
    L ((S 'engine state') -split "`n")[0]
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
    if ($CaptureFrom) {
        $mpLive = Join-Path $exeDir 'flmptest.dll'
        for ($try = 0; $try -lt 120 -and (Test-Path -LiteralPath $mpLive); $try++) { try { [IO.File]::Delete($mpLive) } catch { Start-Sleep -Milliseconds 250 } }   # (a just-ended engine holds its DLLs a moment)
        if (Test-Path -LiteralPath $mpLive) { L "NOT IDENTICAL: $mpLive left"; $exit = 1 }
        $ml = Join-Path $inst 'SAVE\mptest\mptest.log'
        if (Test-Path -LiteralPath $ml) { Copy-Item -LiteralPath $ml (Join-Path $Out 'mptest.log') }   # (the test DLL's log; the restore takes it away)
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
    if (-not (Test-Path -LiteralPath (Join-Path $Out 'uitrace.txt'))) { L 'cannot judge: no trace'; exit 6 }
    if (-not (Test-Path -LiteralPath $fb)) { L "no $fb (tools\build\buildlock.ps1 bench)"; exit 1 }
    $tj = Get-Date
    & $fb watch $Out --engine --install $inst | ForEach-Object { L $_ }
    $fx = $LASTEXITCODE
    L ("judge: {0:N1} s; in all {1:N0} s; findings {2} (flbench exit {3})" -f ((Get-Date) - $tj).TotalSeconds, ((Get-Date) - $t0).TotalSeconds, (Join-Path $Out 'findings.md'), $fx)
    if ($fx -ge 5) { $exit = $fx }
}
exit $exit
