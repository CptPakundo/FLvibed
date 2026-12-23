# The pad's moves on HUD 2's pages that no other net drives (audit 97_ "Not checked": the F5 hand-off in padbases.cpp PageBindsNow / UpdatePage;
# audit 101_ step 4): RS and a held D-pad move a docked text (LOG: read through `page`'s first= = the journal bar's position, see Row-Log), RS on the news / job board steps the page's own list, B in the gap between two
# NeuroNet pages closes the NeuroNet, B at the ship dealer's final stage steps back to the offers and a second B closes, and the jettison panel over
# INVENTORY is the pad's (RT / LT and the D-pad its quantity, Y all, B cancel). LT / RT on a dealer's quantity and A on the panel are base_pages.ps1's.
# Judged on the mod's own state: `page texts` (what the pages drew: a text that moved shows other lines), `nnpage`, `nnstrip`, `basepage`, the game's
# JettisonQuantitySlider (`scroll <name> 0`) and its hold (`equipment`). One background game, 3840x2160 borderless (the instance's size), pad form.
# INVENTORY's row icons in the frame of a step (row icons: issue 58, the runtime's `page` send_lag=; -Grab keeps every frame of the steps).
# Usage (PowerShell tool): tests\game\pad_page_moves.ps1 -Instance <n> [-Rows log,news,gap,final,jettison,icons] [-Grab]    build\release (it needs `page texts`), no build.
# Output research\experience\runs\pad_page_moves\<time>\ (steps.txt, a frame per row). Exit 0 PASS, 1 a FAIL, 2 no FAIL but a row NOT RUN.
# What it cannot drive: whether the GAME's own text bar under the job board / news stays still (no reader of a rich text's bar); a real pad's stick
# curve (the virtual pad's -RY 1 is full deflection); the job board's text side (its offers are random: base_pages.ps1 masks them).
param([string]$Instance = '', [ValidateSet('log', 'news', 'gap', 'final', 'jettison', 'icons')][string[]]$Rows = @('log', 'news', 'gap', 'final', 'jettison', 'icons'),
      [switch]$Grab)
$ErrorActionPreference = 'Stop'
if (-not $Instance) { throw 'name the instance: -Instance <n> (tools\test\README.md section 4)' }
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\fldata.ps1')
$dir = New-FLRunDir -Parent (Join-Path $root 'research\experience\runs\pad_page_moves') -Instance $Instance
$steps = Join-Path $dir 'steps.txt'
$bad = [Collections.Generic.List[string]]::new(); $notRun = [Collections.Generic.List[string]]::new()
$crashSince = Get-Date   # (a crash recorder block written after this is the run's: Get-FLCrashBlocks at the end)
function Say([string]$l) { Write-Host $l; Add-Content -LiteralPath $steps $l }
function Check([bool]$ok, [string]$what) { Say ("{0,-5} {1}" -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $what); if (-not $ok) { $bad.Add($what) } }
function NotRun([string]$what) { Say "NOT RUN $what"; $notRun.Add($what) }
function KV([string]$s) { $h = @{}; foreach ($m in [regex]::Matches($s, '(\w+)=(\S*)')) { if (-not $h.ContainsKey($m.Groups[1].Value)) { $h[$m.Groups[1].Value] = $m.Groups[2].Value } }; $h }
function NN { KV (Send-FL 'nnpage') }
function Strip { KV (Send-FL 'nnstrip') }
function Kind { $s = "$(Send-FL 'basepage')"; if ($s -match '^basepage (ships|repair|prices|board) ') { $Matches[1] } elseif ($s -match '^basepage final ') { 'final' } elseif ($s -match '^basepage kind=(\d+)') { @{ '0' = 'none'; '1' = 'commodity'; '2' = 'equipment' }[$Matches[1]] } else { 'unknown' } }
function Sel { [int][regex]::Match("$(Send-FL 'basepage')", ' sel=(-?\d+)').Groups[1].Value }
# the pages' drawn texts without their boxes' header line (`page texts`, pagerun.cpp)
function Texts { $t = "$(Send-FL 'page texts')"; ((($t -split "`n") | Select-Object -Skip 1) -join "`n") }
function Shot([string]$n) { try { $null = Save-FLShot -Name $n -Dir $dir } catch { Say "  (no frame ${n}: $($_.Exception.Message))" } }
# (true once the condition holds within the time, false when it did not: `until` itself is a PowerShell keyword)
function Holds([scriptblock]$c, [string]$what, [double]$sec = 8) { try { $null = Wait-FLUntil $c $what $sec; $true } catch { if ($_.Exception.Message -match 'not reached') { $false } else { throw } } }
function Gear { (@([regex]::Matches("$(Send-FL 'equipment')", 'arch=(\d+) id=\d+ count=(\d+)') | ForEach-Object { "$($_.Groups[1].Value)x$($_.Groups[2].Value)" } | Sort-Object)) -join ' ' }
# the page's text scroll (the page runtime's state, `page`: first = its first line shown; pagerun.cpp Pad scrolls it by the D-pad and RS)
function LogPos { $m = [regex]::Match("$(Send-FL 'page')", '^page id=\S+ .*? first=(-?\d+)'); if ($m.Success) { [int]$m.Groups[1].Value } else { $null } }
# the game's clock in seconds (`gameclock`, core\game\gameclock.h: the sum of the frames' dt), $null when the build has none
function GameClock { $m = [regex]::Match("$(Send-FL 'gameclock')", '^gameclock (\d+(?:\.\d+)?)'); if ($m.Success) { [double]::Parse($m.Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture) } else { $null } }
function Slider { $r = "$(Send-FL 'scroll JettisonQuantitySlider 0')"; [regex]::Match($r, 'pos=(\S+) range=(\S+)\.\.(\S+)') }
function Load([string]$save, [string]$mode) {
    Clear-FLPad
    Say "  $(Load-FLSave $save)"
    $null = Wait-FLUntil { (Get-FLMode) -eq $mode } "$mode after $save" 60
    if ($mode -eq 'docked') { Wait-FLRoomReady } else { $null = Wait-FLFramesPassed 30 }
    $null = Send-FL 'set input_mode 1'; $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'the pad form' 10
}
# INVENTORY opened from flight, ready for the pad. HUD 2's page stands (`nnpage` page=2) as soon as the window's root does; the pad's presses
# reach it only once the frame's mode reads the window (space-ui: gamemode's window test cached 100 ms, then 3 frames) and the pad's screen
# names it (padbases' 10 Hz detection: `bases` screen=inventory). A press before that went to the flight - the D-pad's right dropped a mine,
# so the jettison row's hold changed - or nowhere (13-21 Nov 2026, audit 313_). $true once the pad's screen is INVENTORY.
function Open-Inventory {
    $null = Send-FL 'tap USER_INVENTORY'
    if (-not (Holds { (NN).page -eq '2' } 'the inventory page' 6)) { $null = Send-FL 'tap USER_INVENTORY'; $null = Holds { (NN).page -eq '2' } 'the inventory page' 10 }
    Holds { "$(Send-FL 'bases')" -match ' screen=inventory ' } "the pad's INVENTORY screen" 10
}
# INVENTORY's next filter by the pad's Right: $true once the filter changed and its rows were read (the page reads them at its next update after
# the filter's change, inventory_screen.cpp SetFilter: itemRead = 0), $false when the press did not step it
function Next-Filter {
    $f = (NN).filter; Press-FLPad @('Right')
    if (-not (Holds { (NN).filter -ne $f } 'the next filter' 5)) { return $false }
    $null = Wait-FLFramesPassed 2; $true
}
function Close-NN { for ($i = 0; $i -lt 3 -and (Strip).standing -eq '1'; $i++) { Press-FLPad @('B'); $null = Holds { (Strip).standing -ne '1' } 'the NeuroNet closed' 6 } }
function Open-Spot([string]$room, [string]$spot, [string]$kind) {
    Wait-FLRoomReady
    if ((Send-FL 'hotspots') -notmatch "(?m)^$spot\s") { $null = Goto-FLRoom $room; Wait-FLRoomReady }
    $null = Wait-FLUntil { $x = Send-FL "goto $spot"; if ($x -match '^clicked') { $x } } "the room's $spot" 15
    $null = Wait-FLUntil { (Kind) -eq $kind } "the $kind page" 20
    $null = Wait-FLFramesPassed 60
}

# ---- rows
function Row-Log {
    $null = Send-FL 'nnstrip tab 0'
    if (-not (Holds { (NN).page -eq '1' } 'the LOG page' 15)) { NotRun 'log: the LOG page did not open'; return }
    $null = Wait-FLFramesPassed 60
    # The reader (main a745b1bd): LOG runs on the page runtime and `page` prints first= for it = the journal bar's position (the bar's own
    # unit: a second of RS moved it 0 -> 1170). `page texts` cannot judge it (the journal's text is drawn clipped, which it does not record).
    # A build whose `page` prints no first= for LOG is a NOT RUN (fails closed), never a pass.
    $t0 = LogPos
    if ($null -eq $t0) { Set-FLPad -RY -1; $null = Wait-FLFramesPassed 60; Clear-FLPad; Shot 'log_rs_down'; NotRun "log: this build's `page` prints no first= for LOG (frame log_rs_down)"; Close-NN; return }
    # RS held down for about a second (kPagePadRsDown: ry < -0.3): the bar must go on from the top; then RS up: it must come back
    Set-FLPad -RY -1; $null = Wait-FLFramesPassed 60; Clear-FLPad; $null = Wait-FLFramesPassed 20
    $t1 = LogPos
    Shot 'log_rs_down'
    Check ($null -ne $t1 -and $t1 -gt $t0) "log: RS held down moves the journal's text on (bar $t0 -> $t1)"
    if (-not ($null -ne $t1 -and $t1 -gt $t0)) { Close-NN; return }
    Set-FLPad -RY 1; $null = Wait-FLFramesPassed 60; Clear-FLPad; $null = Wait-FLFramesPassed 20
    $t2 = LogPos
    Shot 'log_rs_up'
    # (held as long as the way down, so it must come back at least half of the way: any small decrease is no pass)
    Check ($null -ne $t2 -and ($t1 - $t2) -ge ($t1 - $t0) / 2) "log: RS held up moves it back at least half of the way (bar $t0 -> $t1 -> $t2)"
    # the held D-pad: one step a press, then on while held (0.3 s, then about 14 steps a second: padbases.cpp kTextBarDelay / kTextBarStep, a
    # step each frame at most, on the frame's dt). Judged on the game's clock and the bar's distance in presses, never on the wall clock or on how
    # many positions this script's polls saw: on 21 Nov 2026 (audit 319_, a loaded machine: two other games, the analyze build) one run saw 2
    # positions in 1.5 s of wall time where every other run of the week saw 7-16. The hold lasts 1.5 s of game time (`gameclock`) and 45 game
    # frames (a long frame adds one step at most), so the game itself gave it 4 steps or more whatever the machine's load.
    Set-FLPad -RY 1; $null = Wait-FLFramesPassed 120; Clear-FLPad; $null = Wait-FLFramesPassed 20   # (back to the top)
    $top = LogPos
    Press-FLPad @('Down'); $null = Wait-FLFramesPassed 20
    $one = LogPos
    if (-not ($null -ne $top -and $null -ne $one -and $one -gt $top)) { Check $false "log: one D-pad press moves the text (bar $top -> $one)"; Close-NN; return }
    $c0 = GameClock; $f0 = Get-FLFrame
    if ($null -eq $c0) { NotRun "log: this build answers no ``gameclock`` (the held D-pad's hold is timed by it)"; Close-NN; return }
    $wall = [Diagnostics.Stopwatch]::StartNew()
    Set-FLPad -Buttons @('Down')
    $held = Holds { $c = GameClock; $null -ne $c -and $c -ge $c0 + 1.5 -and (Get-FLFrame) -ge $f0 + 45 } 'the D-pad held for 1.5 s of game time and 45 frames' 30
    $c1 = GameClock; $f1 = Get-FLFrame; $wallSec = $wall.Elapsed.TotalSeconds
    Clear-FLPad; $null = Wait-FLFramesPassed 20
    $end = LogPos
    Shot 'log_dpad_held'
    $how = "held {0:n2} s of game time, {1} frames, {2:n2} s wall" -f ($c1 - $c0), ($f1 - $f0), $wallSec
    if (-not $held) { NotRun "log: the held D-pad: the game did not run 1.5 s and 45 frames within 30 s ($how)"; Close-NN; return }
    $presses = if ($null -ne $end) { ($end - $one) / ($one - $top) } else { 0 }
    Check ($presses -ge 4) ("log: a held D-pad keeps moving the text (bar $top -> $one by one press, -> $end held: {0:n1} presses; $how)" -f $presses)
    Close-NN
}
function Row-News {
    Open-Spot 'Bar' 'IDS_HOTSPOT_NEWSVENDOR' 'board'
    $s0 = Sel
    Set-FLPad -RY -1; $null = Wait-FLFramesPassed 40; Clear-FLPad; $null = Wait-FLFramesPassed 20
    $s1 = Sel
    Shot 'news_rs'
    Check ($s1 -ne $s0) "news: RS steps the page's own list (sel $s0 -> $s1; the game's text bar under it is not read: no reader)"
    Press-FLPad @('B'); $null = Holds { (Kind) -in 'none', 'unknown' } 'the news closed' 10
}
function Row-Gap {
    for ($try = 1; $try -le 3; $try++) {
        $null = Send-FL 'tap USER_INVENTORY'
        if (-not (Holds { (NN).page -eq '2' } 'the inventory page' 6)) { $null = Send-FL 'tap USER_INVENTORY'; $null = Holds { (NN).page -eq '2' } 'the inventory page' 10 }
        $null = Wait-FLFramesPassed 30
        $null = Send-FL 'nnstrip tab 0'   # INVENTORY -> LOG: the old window closes, the new one opens about a second later
        $inGap = Holds { $n = NN; $s = Strip; $n.page -eq '0' -and $s.standing -eq '1' } 'the gap between the two pages' 3
        if (-not $inGap) { Say "  gap try ${try}: the gap was not seen (page=$((NN).page))"; Close-NN; continue }
        Press-FLPad @('B')
        $closed = Holds { (Strip).standing -ne '1' -and (NN).page -eq '0' } 'the NeuroNet closed after B in the gap' 6
        $log = (NN).page -eq '1'
        Shot 'gap_b'
        Check ($closed -and -not $log) "gap: B between INVENTORY and LOG closes the NeuroNet (closed=$closed, LOG opened=$log, try $try)"
        Close-NN
        return
    }
    NotRun 'gap: the gap between two pages was not caught in 3 tries'
}
function Row-Final {
    # SaveC7PM.fl: rank 10 so the dealer sells (as base_pages.ps1's SaveC7BP), written before the game started (Make-PM below:
    # the game lists the saves at its start - 13 Nov 2026 a copy written here was not in the load screen)
    try {
        Load 'SaveC7PM.fl' 'docked'
        Open-Spot 'ShipDealer' 'IDS_HOTSPOT_SHIPDEALER' 'ships'
        Set-FLPad -Buttons @('A'); try { $null = Wait-FLUntil { (Kind) -eq 'final' } 'A held: the final stage' 8 } finally { Clear-FLPad; $null = Wait-FLFramesPassed 10 }
        $null = Wait-FLFramesPassed 60
        Press-FLPad @('B')
        $back = Holds { (Kind) -eq 'ships' } 'B: back to the offers' 8
        Shot 'final_b1'
        Check $back "final: B at the final stage steps back to the ship offers (now $(Kind))"
        if ($back) {
            $null = Wait-FLFramesPassed 30
            Press-FLPad @('B')
            $gone = Holds { (Kind) -in 'none', 'unknown' } 'a second B: closed' 8
            Check $gone "final: a second B closes the ship dealer (now $(Kind))"
        }
    } finally { }   # (SaveC7PM.fl is deleted at the run's end)
}
# INVENTORY's row icons in the frame of a step (issue 58; audit 296_ VERIFIER F2): the runtime's Under sends the shown rows' models before the
# UI pass from the list the page's input moved, so the view that frame finds its rows sent for the first row it shows and cuts their icon holes.
# Judged frame by frame on the runtime's own count (`page` send_lag=: a view whose list's rows Under sent for another first row; pagerun.cpp
# Draw): it must not grow over a walk down the list and back. -Grab keeps every frame of each step (EXE\grab, `grab`, the subtitles' channel)
# in the run folder for a look. A build whose `page` prints no send_lag= is a NOT RUN for the count (fails closed).
$script:W = 3840; $script:H = 2160   # (the run's size: the header's 3840x2160 borderless; the grab keeps every 4th pixel)
function Grab-Step([string]$name, [string[]]$button) {
    $gdir = Join-Path (Get-FLInstallDir) 'EXE\grab'; $times = Join-Path $gdir 'times.txt'
    $t0 = if (Test-Path -LiteralPath $times) { (Get-Item -LiteralPath $times).LastWriteTimeUtc } else { [datetime]::MinValue }
    $r = Send-FLS "grab 10 0 0 $($script:W) $($script:H) 4"
    if ($r -notmatch '^grabbing') { Say "  (no grab: $r)"; Press-FLPad $button; return }
    Press-FLPad $button
    $done = Holds { (Test-Path -LiteralPath $times) -and (Get-Item -LiteralPath $times).LastWriteTimeUtc -gt $t0 } 'the frames written' 10
    if (-not $done) { Say "  (the grab of $name was not written)"; return }
    $null = Wait-FLFramesPassed 2
    $to = Join-Path $dir "grab_$name"; $null = New-Item -ItemType Directory -Path $to -Force
    Get-ChildItem -LiteralPath $gdir -File | Where-Object { $_.Name -match '^(f\d{3}\.bmp|times\.txt)$' -and $_.LastWriteTimeUtc -ge $t0 } | Copy-Item -Destination $to
}
function Row-Icons {
    Load 'SaveC706.fl' 'space'
    if (-not (Open-Inventory)) { NotRun "icons: the pad's INVENTORY screen did not come ($(Send-FL 'bases'))"; Close-NN; return }
    # the filter with the most rows (a list longer than its window scrolls on a step): every filter once round, each press seen to step it
    # (a lost press skipped a filter and the scan missed the longest: 13-21 Nov 2026 "best: 5", audit 313_)
    $f0 = (NN).filter; $best = $f0; $bestN = [int](NN).items
    for ($i = 0; $i -lt 8; $i++) {
        if (-not (Next-Filter)) { NotRun "icons: Right did not step INVENTORY's filter (filter $((NN).filter))"; Close-NN; return }
        $s = NN; if ($s.filter -eq $f0) { break }
        if ([int]$s.items -gt $bestN) { $bestN = [int]$s.items; $best = $s.filter }
    }
    for ($i = 0; $i -lt 8 -and (NN).filter -ne $best; $i++) { if (-not (Next-Filter)) { break } }
    $items = [int](NN).items
    Say "  filter $((NN).filter) (the longest: $best), $items rows"
    if ($items -lt 8) { NotRun "icons: no list of 8 rows or more in SaveC706 (best: $items)"; Close-NN; return }
    $lag = { $m = [regex]::Match("$(Send-FL 'page')", ' send_lag=(\d+)'); if ($m.Success) { [int]$m.Groups[1].Value } else { $null } }
    $s0 = & $lag
    $moved = 0
    for ($i = 0; $i -lt $items - 1 -and $i -lt 12; $i++) {
        $was = (NN).itemSel
        if ($Grab) { Grab-Step "down$i" @('Down') } else { Press-FLPad @('Down') }
        $null = Wait-FLFramesPassed 4
        if ((NN).itemSel -ne $was) { $moved++ }
    }
    for ($i = 0; $i -lt $moved; $i++) { if ($Grab -and $i -lt 3) { Grab-Step "up$i" @('Up') } else { Press-FLPad @('Up') }; $null = Wait-FLFramesPassed 4 }
    $s1 = & $lag
    Shot 'icons_walked'
    Say "  $moved steps down and back, send_lag $s0 -> $s1"
    if ($null -eq $s0 -or $null -eq $s1) { NotRun "icons: this build's ``page`` prints no send_lag=" }
    else { Check ($moved -ge 7 -and $s1 -eq $s0) "icons: every step's view found its rows sent for the first row it shows ($moved steps down and back over $items rows; send_lag $s0 -> $s1)" }
    Close-NN
}
$pmSave = $null
function Make-PM {
    $src = Join-Path (Get-FLSaveDir) 'SaveC701.fl'; $script:pmSave = Join-Path (Get-FLSaveDir) 'SaveC7PM.fl'
    [IO.File]::WriteAllText($script:pmSave, [regex]::Replace([IO.File]::ReadAllText($src), '(?m)^rank = \d+', 'rank = 10'), [Text.Encoding]::ASCII)
}
function Row-Jettison {
    Load 'SaveC706.fl' 'space'
    if (-not (Open-Inventory)) { NotRun "jettison: the pad's INVENTORY screen did not come ($(Send-FL 'bases'))"; Close-NN; return }
    for ($i = 0; $i -lt 6 -and (NN).filter -ne '1'; $i++) { if (-not (Next-Filter)) { break } }
    $null = Holds { (Send-FL 'visible JettisonButton') -match '^visible' } 'the game''s jettison button' 5
    if ((Send-FL 'visible JettisonButton') -notmatch '^visible') { NotRun 'jettison: no ammunition to jettison in SaveC706'; Close-NN; return }
    $g0 = Gear
    Press-FLPad @('Y')
    if (-not (Holds { (Send-FL 'visible JettisonAcceptButton') -match '^visible' } 'the jettison panel' 8)) { Check $false 'jettison: Y opens the panel'; Close-NN; return }
    $null = Wait-FLFramesPassed 30
    $m = Slider
    if (-not $m.Success) { NotRun "jettison: the panel's quantity bar was not read ($(Send-FL 'scroll JettisonQuantitySlider 0'))" }
    else {
        $p0 = [double]$m.Groups[1].Value; $hi = [double]$m.Groups[3].Value
        Say "  panel: quantity pos $p0, range $($m.Groups[2].Value)..$hi"
        if ($hi -le [double]$m.Groups[2].Value) { NotRun "jettison: one unit only (range $($m.Groups[2].Value)..$hi): the quantity moves cannot show" }
        else {
            Set-FLPad -RT 1; $null = Holds { [double](Slider).Groups[1].Value -ne $p0 } 'RT: the quantity moved' 4; Clear-FLPad; $null = Wait-FLFramesPassed 10
            $p1 = [double](Slider).Groups[1].Value
            Check ($p1 -ne $p0) "jettison: RT moves the panel's quantity ($p0 -> $p1)"
            Set-FLPad -LT 1; $null = Holds { [double](Slider).Groups[1].Value -ne $p1 } 'LT: the quantity moved' 4; Clear-FLPad; $null = Wait-FLFramesPassed 10
            $p2 = [double](Slider).Groups[1].Value
            Check ($p2 -ne $p1) "jettison: LT moves it back ($p1 -> $p2)"
            Press-FLPad @('Right'); $null = Holds { [double](Slider).Groups[1].Value -ne $p2 } 'D-pad right: the quantity moved' 3
            $p3 = [double](Slider).Groups[1].Value
            Check ($p3 -ne $p2) "jettison: the D-pad moves the quantity ($p2 -> $p3)"
            # all = the bar's last position, which RT held cannot pass (the game's bar reads range 1..count+1 with its last
            # position at count: 13 Nov 2026, 20 torpedoes read range 1.0..21 and the page drew 20 of 1..20)
            Press-FLPad @('Y'); $null = Holds { [double](Slider).Groups[1].Value -gt $p3 } 'Y: all' 3
            $p4 = [double](Slider).Groups[1].Value
            Set-FLPad -RT 1; $null = Wait-FLFramesPassed 40; Clear-FLPad; $null = Wait-FLFramesPassed 10
            $p5 = [double](Slider).Groups[1].Value
            Check ($p4 -gt $p3 -and $p5 -eq $p4) "jettison: Y sets all ($p3 -> $p4; RT held after it: $p5, so $p4 is the last position)"
        }
    }
    Shot 'jettison_panel'
    Press-FLPad @('B')
    $shut = Holds { (Send-FL 'visible JettisonAcceptButton') -notmatch '^visible' } 'B: the panel closed' 6
    $null = Wait-FLFramesPassed 30
    $still = (NN).page -eq '2'
    Close-NN
    $null = Wait-FLFramesPassed 60   # (the world runs again after the close: a jettison would show in the hold now)
    # (waits on the state, not on the frames: the equipment list read right after the close can still be mid-update on a loaded machine - a hold that
    # stays changed for 6 s is a jettison that happened)
    $null = Holds { (Gear) -eq $g0 } 'the hold as it was before the panel' 6
    $g1 = Gear
    # (a changed hold names what changed: arch x count before and after; the gate of 15 Nov 2026 failed here with no way to tell a jettison from a misread)
    $diff = if ($g1 -ne $g0) { $a = @($g0 -split ' '); $b = @($g1 -split ' '); "; before only: $(@($a | Where-Object { $_ -notin $b }) -join ' '); after only: $(@($b | Where-Object { $_ -notin $a }) -join ' ')" } else { '' }
    Check ($shut -and $still -and $g1 -eq $g0) "jettison: B cancels the panel (closed=$shut, INVENTORY still open=$still, hold unchanged=$($g1 -eq $g0)$diff)"
}

# ---- run
$build = try { Get-Content (Join-Path $root 'build\release\build_info.txt') -TotalCount 1 } catch { 'unknown' }
Say "pad_page_moves on instance $Instance, build $build, rows $($Rows -join ',')"
try {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    if ('final' -in $Rows) { Make-PM }
    & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save 'SaveC701.fl' | Select-Object -Last 1 | ForEach-Object { Say "  $_" }
    $null = Wait-FLUntil { (Get-FLMode) -eq 'docked' } 'docked at Manhattan' 90
    $null = Send-FL 'fpscap 60'; $null = Send-FL 'set hud_fade 0'
    # HUD 2 whatever the main install's settings file says (its skin and its pages come with it: ui_style and base_pages were retired 13 Nov 2026)
    $null = Send-FL 'set hud_style 2'
    $arm = Send-FL 'page texts'
    if ($arm -notmatch 'armed|^page texts n=') { throw "the build has no 'page texts' verb ($arm)" }
    Wait-FLRoomReady
    $null = Send-FL 'set input_mode 1'; $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'the pad form' 10
    # (news first: the board's own rows exist in the game's first load)
    foreach ($r in @('news', 'log', 'gap', 'final', 'jettison', 'icons')) {
        if ($r -notin $Rows) { continue }
        Say "--- $r"
        try { & "Row-$((Get-Culture).TextInfo.ToTitleCase($r))" } catch { Check $false "${r}: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"; try { Clear-FLPad; Close-NN } catch { } }
    }
} finally {
    try { if (Get-FLGameProcess) { Clear-FLPad; $null = Send-FL 'set input_mode 0' } } catch { }
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    # (the game log goes with the frames: the next net's game start overwrites the install's copy)
    try { Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue; Copy-Item -LiteralPath (Join-Path (Get-FLInstallDir) 'EXE\FLController.log') -Destination $dir -ErrorAction Stop } catch { Say "  (game log not kept: $($_.Exception.Message))" }
    if ($pmSave -and (Test-Path -LiteralPath $pmSave)) { [IO.File]::Delete($pmSave) }
}
foreach ($c in @(Get-FLCrashBlocks $crashSince)) { Check $false "a game crashed during the run (EXE\FLvibed_crash.log):`n$c" }
if ($bad.Count) { Say "pad_page_moves: $($bad.Count) FAIL ($dir)"; exit 1 }
if ($notRun.Count) { Say "pad_page_moves: no FAIL, $($notRun.Count) NOT RUN ($dir)"; exit 2 }
Say "pad_page_moves: PASS ($dir)"
exit 0
