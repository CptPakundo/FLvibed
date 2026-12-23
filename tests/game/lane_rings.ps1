# HUD 2's trade lane ring countdown and every time left it shows, against the game's own state (GitHub 96: "8 then 6, no
# 7"; the owner, 17 Nov 2026: every "time remaining" must come very close to ground truth). One background game, muted,
# godmode (on, then the save loaded again so it is in force). Flies the way a player does with the game's own maneuvers:
#   SaveC706 (Li01): a  the dock maneuver onto the lane nearest the save's position, the ride;
#                    b  a goto to 1.5 km past the last ring, the dock maneuver back onto the lane, the ride the other way;
#   -JumpSave (SaveC703, Li01, every gate open): c  the ship put 4 km from the nearest jump gate (console `pos`, not
#                    measured), the dock maneuver with the gate: its approach, then the jump countdown to the jump-in's end;
#                    d  in the new system the ship put 7 km from the nearest station when farther, the dock maneuver with
#                    it (cruise) until the base; unless -NoSecond, d2 the next nearest station from 2 km and, after
#                    c's jump, e the nearest gate of the new system as c (a second base and gate).
# Samples as fast as the channel answers (~10 Hz): the game's state (debug `pilot`), what HUD 2 draws (debug `hud2
# state`: the maneuver's name and ETA text) and hudinfo (`hudinfo`: lane rings left / ETA, jump seconds left).
# Each phase's real end is known afterwards (ride start, free flight, the jump-in's end, docked), so each sample's error
# is (shown) - (time really left). Judges: the ring count steps by one from rings - 1 to 1 both ways; per ETA phase
# on the unrounded time left (`hud2 state` eta_s; the drawn clock rounds it up) |error| <= 1 s in its first 2 s and
# <= 0.5 s after; the drawn value never rises within the phase; 0:00 at the end and never early.
# Frames: build\package\issue-frames\96\<Tag>_* (each ring count; per phase the countdown at ~1 s and at its last 3 s).
# Usage (PowerShell tool, through tools\test\nets.ps1): tests\game\lane_rings.ps1 -Instance <n> [-Save SaveC706.fl] [-JumpSave SaveC703.fl] [-Tag before] [-Record]
param([Parameter(Mandatory)][string]$Instance, [string]$Save = 'SaveC706.fl', [string]$JumpSave = 'SaveC703.fl', [string]$Tag = 'run',
      [switch]$NoStart, [switch]$NoJump, [switch]$NoSecond, [switch]$Record)
# -Record: each phase's countdown reads (`hudinfo etarec`) into tests\unit\fixtures\eta\lr_<phase>.tsv for the offline replay
# (tests\unit\arrival_replay_test.cpp; audit 157_ E); a failed phase leaves no file.
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
$dir = Join-Path $root "build\package\issue-frames\96"
New-Item -ItemType Directory -Force $dir | Out-Null
if ($Record) { New-Item -ItemType Directory -Force (Join-Path $root 'tests\unit\fixtures\eta') | Out-Null }
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }
$script:clock = [Diagnostics.Stopwatch]::StartNew()
$script:rows = [Collections.Generic.List[object]]::new()
$script:table = [Collections.Generic.List[string]]::new()
$script:queuedLegs = [Collections.Generic.List[string]]::new() # legs that waited in the game's dock queue (JudgeEta)

# The seconds an ETA text names ("9 RINGS · 0:12" / "0:12"), $null without one
function EtaSec([string]$s) { $m = [regex]::Match($s, '(\d+):(\d\d)\s*$'); if ($m.Success) { [int]$m.Groups[1].Value * 60 + [int]$m.Groups[2].Value } }

# Samples until $done (given the pilot state, $null out of space) is true; each row tagged with the phase name. The row
# that ends it is the phase's real end.
function Sample([string]$phase, [scriptblock]$done, [double]$maxSec = 180) {
    $t0 = $script:clock.Elapsed.TotalSeconds; $lastLeft = $null; $shots = 0; $n = 0; $etaShots = 0
    $rec = Join-Path $root "tests\unit\fixtures\eta\lr_$phase.tsv"
    if ($Record) { $null = Send-FL "hudinfo etarec $rec" }
    try { SampleLoop $phase $done $maxSec $t0; if ($Record) { $null = Send-FL 'hudinfo etarec end' } }
    catch { if ($Record) { $null = Send-FL 'hudinfo etarec off'; Remove-Item -LiteralPath $rec -ErrorAction SilentlyContinue }; throw }
}
function SampleLoop([string]$phase, [scriptblock]$done, [double]$maxSec, [double]$t0) {
    $lastLeft = $null; $shots = 0; $n = 0; $etaShots = 0
    while ($script:clock.Elapsed.TotalSeconds - $t0 -lt $maxSec) {
        if (($n++ % 10) -eq 0) { $null = Close-FLBlocker }
        $x = Get-FLPilot
        $h = Send-FL 'hudinfo'
        $s = Send-FL 'hud2 state'
        $f = Get-FLFrame
        $gc = [regex]::Match("$(Send-FL 'gameclock')", 'gameclock (\S+)') # the game clock (gameclock.h): the judge's (below)
        $t = $script:clock.Elapsed.TotalSeconds
        $mode = if ($x) { 'space' } else { Get-FLMode }
        $lm = [regex]::Match($h, 'lane rings_left (-?\d+)/(-?\d+)[^\n]*eta (-?[\d.]+) progress ([\d.]+)')
        $jm = [regex]::Match($h, 'jump seconds_left (-?[\d.]+)')
        # hudinfo::Docking's state: 1 requested, 2 queued (the server's DockReply 3), 3 granted, 4 the sequence
        $km = [regex]::Match($h, 'dock state (\d+) queue')
        $dm = [regex]::Match($s, 'dockpath (state=\d+ flags=\d+ dest=\S+ facing=\S+) intercept=(\S+)(?: spline=(\d))?')
        $nm = [regex]::Match($s, "nav objective='[^']*' man=(\d) '([^']*)' progress=(-?[\d.e-]+) eta='([^']*)'(?: eta_s=(-?[\d.e+-]+))?(?: eta_raw=(-?[\d.e+-]+))?")
        $script:rows.Add([pscustomobject]@{ Phase = $phase; T = [Math]::Round($t, 2); Frame = $f; Mode = $mode
            G = $(if ($gc.Success) { [double]::Parse($gc.Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture) } else { $null })
            Op = $(if ($x) { $x.Op } else { '-' }); Lane = $(if ($x) { $x.Lane } else { $false })
            Entry = $(if ($x) { $x.Entry } else { 0 }); Exit = $(if ($x) { $x.Exit } else { 0 })
            Jumping = $(if ($x) { $x.Jumping } else { $false }); System = $(if ($x) { $x.System } else { 0 })
            Left = $(if ($lm.Success) { [int]$lm.Groups[1].Value } else { -1 }); Total = $(if ($lm.Success) { [int]$lm.Groups[2].Value } else { -1 })
            LaneEta = $(if ($lm.Success) { [double]$lm.Groups[3].Value } else { -1 })
            Jump = $(if ($jm.Success) { [double]$jm.Groups[1].Value } else { -1 })
            DockState = $(if ($km.Success) { [int]$km.Groups[1].Value } else { 0 })
            Man = $(if ($nm.Success) { $nm.Groups[2].Value } else { '?' }); Prog = $(if ($nm.Success) { $nm.Groups[3].Value } else { '' })
            Eta = $(if ($nm.Success) { $nm.Groups[4].Value } else { '?' })
            EtaS = $(if ($nm.Success -and $nm.Groups[5].Success) { [double]$nm.Groups[5].Value } else { -1 }); Pos = $(if ($x) { $x.Pos -join ',' } else { '' })
            EtaRaw = $(if ($nm.Success -and $nm.Groups[6].Success) { [double]$nm.Groups[6].Value } else { -1 })
            Dock = $(if ($dm.Success) { "$($dm.Groups[1].Value) intercept=$($dm.Groups[2].Value) spline=$($dm.Groups[3].Value)" } else { '' }) })
        $row = $script:rows[-1]
        # a frame at every change of the ring count HUD 2 draws
        $drawn = [regex]::Match($row.Eta, '^(\d+) RINGS?')
        if ($row.Lane -and $drawn.Success -and $drawn.Groups[1].Value -ne $lastLeft) {
            $lastLeft = $drawn.Groups[1].Value
            if ($shots -lt 24) { try { $null = Save-FLShot ("{0}_{1}_{2:00}_{3}" -f $Tag, $phase, ++$shots, $lastLeft) $dir } catch { "  (no frame: $_)" } }
        }
        # the countdown: once ~1 s into the phase, once in its last 3 s
        $e = EtaSec $row.Eta
        if ($null -ne $e -and (($etaShots -eq 0 -and $t - $t0 -gt 1) -or ($etaShots -eq 1 -and $e -le 3))) {
            try { $null = Save-FLShot ("{0}_{1}_eta{2}_{3}s" -f $Tag, $phase, ++$etaShots, $e) $dir } catch { "  (no frame: $_)" }
        }
        if (& $done $x $mode) { return }
    }
    throw "$phase did not end in $maxSec s"
}

function Report([string]$phase) {
    $r = @($script:rows | Where-Object Phase -eq $phase)
    if (-not $r.Count) { "${phase}: no samples"; return }
    $end = $r[-1].T; $lastDock = ''
    "--- $phase ($([Math]::Round($end - $r[0].T, 1)) s, $($r.Count) samples)"
    foreach ($x in $r) {
        $e = EtaSec $x.Eta
        '{0,7:N2} f={1} mode={2} op={3} lane={4} entry={5} exit={6} left={7}/{8} laneEta={9} jump={10} jumping={11} sys={12} man="{13}" prog={14} eta="{15}" err={16} eta_s={18:N2} uerr={19} raw={20:N2} dock={21} pos={17}' -f $x.T,
            $x.Frame, $x.Mode, $x.Op, [int]$x.Lane, $x.Entry, $x.Exit, $x.Left, $x.Total, $x.LaneEta, $x.Jump, [int]$x.Jumping, $x.System, $x.Man,
            $x.Prog, $x.Eta, $(if ($null -ne $e) { '{0:+0.0;-0.0}' -f ($e - ($end - $x.T)) } else { '' }), $x.Pos, $x.EtaS,
            $(if ($x.EtaS -ge 0) { '{0:+0.00;-0.00}' -f ($x.EtaS - ($end - $x.T)) } else { '' }), $x.EtaRaw, $x.DockState
        # the game's dock path (`hud2 state` dockpath: state, kind, dock point, intercept) where it changes
        if ($x.Dock -ne $lastDock) { "          dockpath $($x.Dock)"; $lastDock = $x.Dock }
    }
}

# One ETA leg judged: $r its samples (in order), $endT its real end. A table line and the checks. -EndHidden: the
# player does not see the leg's end (HUD 2 is away then), so its samples stop earlier and 0:00 is not judged.
function JudgeEta([string]$label, [object[]]$r, [double]$endT, [switch]$EndHidden) {
    $t0 = $r[0].T
    # a queued dock (hudinfo's dock state 2, the server's DockReply 3 "dock in use - entering queue": docs\game\hud.md
    # "Docking and jumps", docs\game\flight.md "Dock replies") waits on other ships, which no countdown model knows (the
    # owner's word for it, QUEUED, shows in place of the countdown: docs\design\hud2_flight.md). Such a
    # leg is judged before its wait (the time left counted without the wait), its 0:00 not (the end lies past the wait).
    $waits = @(for ($i = 0; $i -lt $r.Count - 1; ++$i) { if ($r[$i].DockState -eq 2 -and $r[$i].T -lt $endT) { [pscustomobject]@{ A = $r[$i].T; B = $r[$i + 1].T } } })
    $wait = ($waits | ForEach-Object { $_.B - $_.A } | Measure-Object -Sum).Sum
    $queued = $wait -gt 1
    $from = if ($queued) { $waits[0].A } else { $endT }
    $after = { param($t) ($waits | Where-Object A -ge $t | ForEach-Object { $_.B - $_.A } | Measure-Object -Sum).Sum }
    $pts = @(foreach ($x in $r) { $e = EtaSec $x.Eta; if ($null -ne $e -and $x.T -lt $endT -and $x.T -lt $from) {
        $left = $endT - $x.T - $(if ($queued) { & $after $x.T } else { 0 })
        [pscustomobject]@{ Since = $x.T - $t0; Left = $left; Shown = $e; Err = $e - $left
            UErr = $(if ($x.EtaS -ge 0) { $x.EtaS - $left } else { $null }) } } })
    if ($queued) { $label = "$label (QUEUED $([Math]::Round($wait, 1)) s: judged before it)" }
    if (-not $pts.Count) { $script:table.Add("| $label | no ETA shown | | | | |"); Check $false "${label}: an ETA is shown"; return }
    $early = @($pts | Where-Object Since -lt 2); $late = @($pts | Where-Object Since -ge 2)
    $maxE = if ($early.Count) { ($early | ForEach-Object { [Math]::Abs($_.Err) } | Measure-Object -Maximum).Maximum } else { 0 }
    $worst = if ($late.Count) { $late | Sort-Object { [Math]::Abs($_.Err) } -Descending | Select-Object -First 1 }
    $maxL = if ($worst) { [Math]::Abs($worst.Err) } else { 0 }
    $mean = if ($late.Count) { ($late | ForEach-Object { $_.Err } | Measure-Object -Average).Average } else { 0 }
    $ups = 0; for ($i = 1; $i -lt $pts.Count; ++$i) { if ($pts[$i].Shown -gt $pts[$i - 1].Shown) { ++$ups } }
    $zero = @($pts | Where-Object Shown -eq 0 | Select-Object -First 1)
    $zeroEarly = if ($zero.Count) { $zero[0].Left } else { $null }
    $lastShown = $pts[-1].Shown
    $when = if ($worst) { 'at {0:N1} s ({1:N1} s left, shown {2})' -f $worst.Since, $worst.Left, $worst.Shown } else { '-' }
    $line = '| {0} | {1:N1} s, {2} pts | {3:N1} | {4:N1} {5} | {6:+0.00;-0.00} | ups {7}; last {8} s; 0:00 {9} |' -f $label, ($endT - $t0), $pts.Count,
        $maxE, $maxL, $when, $mean, $ups, $lastShown, $(if ($null -ne $zeroEarly) { '{0:N1} s before the end' -f $zeroEarly } else { 'never' })
    # the unrounded time left (`hud2 state` eta_s; the drawn clock rounds it up): the pass rule
    $uE = @($early | Where-Object { $null -ne $_.UErr }); $uL = @($late | Where-Object { $null -ne $_.UErr })
    $umaxE = if ($uE.Count) { ($uE | ForEach-Object { [Math]::Abs($_.UErr) } | Measure-Object -Maximum).Maximum } else { 0 }
    $uworst = if ($uL.Count) { $uL | Sort-Object { [Math]::Abs($_.UErr) } -Descending | Select-Object -First 1 }
    $umaxL = if ($uworst) { [Math]::Abs($uworst.UErr) } else { 0 }
    $umean = if ($uL.Count) { ($uL | ForEach-Object { $_.UErr } | Measure-Object -Average).Average } else { 0 }
    $uwhen = if ($uworst) { 'at {0:N1} s ({1:N1} s left, {2:+0.00;-0.00})' -f $uworst.Since, $uworst.Left, $uworst.UErr } else { '-' }
    $line += ' unrounded: {0:N2} | {1:N2} {2} | {3:+0.00;-0.00} |' -f $umaxE, $umaxL, $uwhen, $umean
    $script:table.Add($line); $line
    if ($queued) { $script:queuedLegs.Add($label); "WAIT ${label}" }
    Check ($uE.Count + $uL.Count -gt 0) "${label}: the unrounded time left is logged"
    Check ($umaxE -le 1) "${label}: unrounded |error| <= 1 s in the first 2 s (max $([Math]::Round($umaxE, 2)))"
    Check ($umaxL -le 0.5) "${label}: unrounded |error| <= 0.5 s after 2 s (max $([Math]::Round($umaxL, 2)))"
    Check ($ups -eq 0) "${label}: the shown time never rises ($ups rises)"
    if ($queued) { return }
    if ($EndHidden) { Check ($null -eq $zeroEarly) "${label}: never 0:00 while shown (the end is not seen)" }
    else { Check ($lastShown -le 1 -and ($null -eq $zeroEarly -or $zeroEarly -le 1)) "${label}: 0:00 at the end, never early (last shown $lastShown)" }
}
function JudgePhase([string]$phase) { $r = @($script:rows | Where-Object Phase -eq $phase); if ($r.Count) { JudgeEta $phase $r $r[-1].T } }

function JudgeRide([string]$phase) {
    $r = @($script:rows | Where-Object { $_.Phase -eq $phase -and $_.Lane })
    # the count HUD 2 draws (hudinfo::Lane's)
    $shown = @($r | ForEach-Object { [regex]::Match($_.Eta, '^(\d+) RINGS?') } | Where-Object Success | ForEach-Object { [int]$_.Groups[1].Value })
    $steps = @(); for ($i = 1; $i -lt $shown.Count; ++$i) { if ($shown[$i] -ne $shown[$i - 1]) { $steps += "$($shown[$i - 1])->$($shown[$i])" } }
    $exits = @(); foreach ($x in $r) { if (-not $exits.Count -or $exits[-1] -ne $x.Exit) { $exits += $x.Exit } }
    $total = @($exits.Count)   # every ring of the lane, the entry ring included (the game's exit ring: the ring last passed)
    "${phase}: rings $total (hudinfo ringsTotal $(@($r | Where-Object Total -gt 0 | Select-Object -First 1 | ForEach-Object Total))); counts $(if ($shown.Count) { $shown[0] }) $($steps -join ' '); exit rings in order: $($exits -join ' ')"
    Check ($shown.Count -gt 0 -and @($steps | Where-Object { $a, $b = $_ -split '->'; [int]$a - [int]$b -ne 1 }).Count -eq 0) "${phase}: every step of the count is one"
    Check ($total.Count -and $shown.Count -and $shown[0] -eq $total[0] - 1) "${phase}: the count starts at rings - 1"
    Check ($shown.Count -and $shown[-1] -eq 1) "${phase}: the count ends at 1"
    $script:exits = @($exits | Where-Object { $_ -and $_ -ne $r[0].Entry })
}

# Puts the ship $dist m from $pos on the line toward where it is (HDE's console `pos`; a test aid, never measured).
function Put-Near([double[]]$pos, [double]$dist) {
    $x = Get-FLPilot; $d = Get-FLDistance $x.Pos $pos
    $g = 0..2 | ForEach-Object { $pos[$_] + ($x.Pos[$_] - $pos[$_]) / $d * $dist }
    Send-FLConsole ([string]::Format([Globalization.CultureInfo]::InvariantCulture, 'pos {0:F0}, {1:F0}, {2:F0}', $g[0], $g[1], $g[2]))
    $null = Wait-FLUntil { $p = Get-FLPilot; $p -and (Get-FLDistance $p.Pos $g) -lt 300 } 'the ship put near its goal' 10
}

$free = { param($x, $mode) $x -and -not $x.Lane -and $x.Op -eq 'freeflight' }
if (-not $NoStart) { & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Instance $Instance -Save $Save | Select-Object -Last 1 }
try {
    # godmode is typed in space (in the menus it throws: the run of 17 Nov 2026 stopped there) and read at a load:
    # the save loaded, godmode, the save again (main's Enable-FLGodmode -Reload does the second load)
    $null = Load-FLSave $Save; Enable-FLGodmode; $null = Load-FLSave $Save
    "$(Send-FL 'set hud_style 2')"
    "$(Send-FL 'set hud_fade 0')"
    $ring = @(Get-FLContacts -All | Where-Object { $_.Name -match 'Trade Lane' } | Sort-Object Distance)[0]
    "nearest ring: $($ring.Name) id $($ring.Id) at $([int]$ring.Distance) m"
    # a: the game's dock maneuver on the nearest ring (its approach shows as LANE with an ETA), then the ride
    $null = Set-FLTarget $ring.Id
    $null = Start-FLManeuver USER_MANEUVER_DOCK dock
    Sample 'a_approach' { param($x, $mode) $x -and $x.Lane }
    Sample 'a_ride' $free
    JudgeRide 'a_ride'
    $exA = $script:exits
    if ($exA.Count -ge 2) {
        # b: a goto to 1.5 km beyond the last ring (away from the ring before it), then the dock maneuver back
        $null = Set-FLTarget $exA[-2]; $tp = Get-FLTargetPos
        $null = Set-FLTarget $exA[-1]; $rp = Get-FLTargetPos
        $d = Get-FLDistance $rp $tp
        $beyond = 0..2 | ForEach-Object { $rp[$_] - ($tp[$_] - $rp[$_]) / $d * 1500 }
        $null = Start-FLGoto -Position $beyond -Direct -NoWait
        Sample 'b_goto' $free
        $null = Set-FLTarget $exA[-1]
        $null = Start-FLManeuver USER_MANEUVER_DOCK dock
        Sample 'b_approach' { param($x, $mode) $x -and $x.Lane }
        Sample 'b_ride' $free
        JudgeRide 'b_ride'
    } else { Check $false 'ride a saw two exit rings: no way back' }
} catch { Check $false "the lane cases stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))" }
if (-not $NoJump) {
    try {
        $null = Load-FLSave $JumpSave
        # d: the nearest station's dock maneuver with cruise (from 7 km when farther), until the base; then the launch
        $st = @(Get-FLContacts -All | Where-Object { $_.Type -match '^station' -and $_.Dock } | Sort-Object Distance)[0]
        "nearest station: $($st.Name) id $($st.Id) at $([int]$st.Distance) m"
        $null = Set-FLTarget $st.Id
        if ($st.Distance -gt 9000) { Put-Near (Get-FLTargetPos) 7000; $null = Set-FLTarget $st.Id }
        $null = Start-FLManeuver USER_MANEUVER_DOCK dock
        Sample 'd_dock' { param($x, $mode) $mode -and $mode -ne 'space' } 150
        $null = Start-FLLaunch
        $null = Wait-FLUntil { $p = Get-FLPilot; $p -and $p.Op -eq 'freeflight' } 'free flight after the launch' 30
        if (-not $NoSecond) {
            # d2: a second base (the next nearest station, from 2 km as d, without cruise): the model is not one base's
            $st2 = @(Get-FLContacts -All | Where-Object { $_.Type -match '^station' -and $_.Dock -and $_.Id -ne $st.Id } | Sort-Object Distance)[0]
            "second station: $($st2.Name) id $($st2.Id) at $([int]$st2.Distance) m"
            $null = Set-FLTarget $st2.Id; Put-Near (Get-FLTargetPos) 2000; $null = Set-FLTarget $st2.Id
            $null = Start-FLManeuver USER_MANEUVER_DOCK dock
            Sample 'd2_dock' { param($x, $mode) $mode -and $mode -ne 'space' } 150
            $null = Load-FLSave $JumpSave
        }
    } catch { Check $false "the base dock stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"; $null = Load-FLSave $JumpSave }
    # c: a gate's dock maneuver from 4 km (its approach, then the jump countdown until the jump-in ends); e: the same at
    # the nearest gate of the system it jumped to (a second gate)
    foreach ($ph in @('c_gate') + $(if ($NoSecond) { @() } else { @('e_gate') })) {
        try {
            # after c's jump the ship holds the arrival gate's dock maneuver (its tail) for a few seconds: e_gate's
            # placement and dock order went to a ship still in it and it sat frozen (240 s timeouts, 17 Nov 2026)
            if ($ph -eq 'e_gate') { $null = Wait-FLUntil { $p = Get-FLPilot; $p -and $p.Op -eq 'freeflight' } 'free flight after the jump-in' 60 }
            $gate = @(Get-FLContacts -All | Where-Object Type -match 'jumpgate' | Sort-Object Distance)[0]
            "${ph}: nearest gate: $($gate.Name) id $($gate.Id) at $([int]$gate.Distance) m"
            $null = Set-FLTarget $gate.Id; Put-Near (Get-FLTargetPos) 4000; $null = Set-FLTarget $gate.Id
            $script:sys0 = (Get-FLPilot).System; $script:jin = $false
            $null = Start-FLManeuver USER_MANEUVER_DOCK dock
            Sample $ph { param($x, $mode)
                if ($x -and $x.System -ne $script:sys0 -and $x.Jumping) { $script:jin = $true }
                $x -and $script:jin -and -not $x.Jumping } 240
        } catch { Check $false "${ph}: the jump stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"; break }
    }
}
# Judged on the game clock (gameclock.h; as dock_sites): the model counts game seconds, and the game's physics step is
# clamped to 0.1 s (research\evidence\timing\probe_report.md), so on a loaded machine a frame over 0.1 s runs the game
# slower than the wall (28 Nov 2026: d_dock's sequence-to-base 17.6-18.8 s in most runs, 20.5 / 21.6 s in the two that
# read 2.5 / 3.4 s short). Each row's T becomes its game time from the first row on (the wall's kept as TW); a run whose
# build has no `gameclock` verb is judged on the wall as before.
if ($script:rows.Count -and -not @($script:rows | Where-Object { $null -eq $_.G }).Count) {
    $g0 = $script:rows[0].G; $w0 = $script:rows[0].T
    foreach ($x in $script:rows) { $x | Add-Member -Force TW $x.T; $x.T = [Math]::Round($x.G - $g0 + $w0, 3) }
    'judged on the game clock'
} else { 'judged on the wall clock (no game clock read on every sample)' }
foreach ($ph in 'a_approach', 'a_ride', 'b_goto', 'b_approach', 'b_ride', 'd_dock', 'd2_dock', 'c_gate', 'e_gate') { Report $ph }
Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
'=== ETA table: | case | length, samples | max |err| first 2 s | max |err| after (when) | mean err after | shown |'
foreach ($ph in 'a_approach', 'a_ride', 'b_goto', 'b_approach', 'b_ride') { JudgePhase $ph }
# the base dock: the approach to the bay's p2, then the docking sequence carries the ship into the bay at ~18 m/s for
# ~15 s before the base (docs\FREELANCER_RE.md "Docking"); the countdown is judged to the base. The sequence's start
# (reported): the first sample after which the ship's speed over 1 s falls below 35 m/s, having flown faster.
function JudgeDock([string]$phase) {
$d = @($script:rows | Where-Object { $_.Phase -eq $phase -and $_.Mode -eq 'space' -and $_.Pos })
if ($d.Count) {
    $endT = $null; $fast = $false; $j = 0
    for ($i = 0; $i -lt $d.Count -and $null -eq $endT; ++$i) {
        while ($j -lt $d.Count -and $d[$j].T - $d[$i].T -lt 1) { ++$j }
        if ($j -ge $d.Count) { break }
        $v = (Get-FLDistance ([double[]]($d[$i].Pos -split ',')) ([double[]]($d[$j].Pos -split ','))) / ($d[$j].T - $d[$i].T)
        if ($v -gt 60) { $fast = $true } elseif ($fast -and $v -lt 35) { $endT = $d[$i].T }
    }
    # (a queued dock - hudinfo's dock state 2 - stops the ship at the request: not the sequence. 28 Nov 2026, the retry of
    # nets_20261128_064131: d2_dock at Baltimore queued 15.5 s, the stop was read as the sequence's start and the samples
    # before it judged without the wait - 17.6 s "off". The sequence is the slowing after the last queued sample.)
    $lastQ = -1; for ($k = 0; $k -lt $d.Count; ++$k) { if ($d[$k].DockState -eq 2) { $lastQ = $k } }
    if ($lastQ -ge 0) {
        $endT = $null; $fast = $false; $j = $lastQ + 1
        for ($i = $lastQ + 1; $i -lt $d.Count -and $null -eq $endT; ++$i) {
            while ($j -lt $d.Count -and $d[$j].T - $d[$i].T -lt 1) { ++$j }
            if ($j -ge $d.Count) { break }
            $v = (Get-FLDistance ([double[]]($d[$i].Pos -split ',')) ([double[]]($d[$j].Pos -split ','))) / ($d[$j].T - $d[$i].T)
            if ($v -gt 60) { $fast = $true } elseif ($fast -and $v -lt 35) { $endT = $d[$i].T }
        }
    }
    if ($null -eq $endT) { $endT = $d[-1].T }
    # the countdown runs to the base (the docked moment: the phase's first row out of space), the sequence included
    $docked = @($script:rows | Where-Object { $_.Phase -eq $phase -and $_.Mode -ne 'space' } | Select-Object -First 1)
    $baseT = if ($docked.Count) { $docked[0].T } else { $d[-1].T }
    "${phase}: the docking sequence starts at $([Math]::Round($endT - $d[0].T, 1)) s, the base $([Math]::Round($baseT - $endT, 1)) s later"
    # the player sees HUD 2 only until the sequence: its docking camera makes the mode Cutscene (core\game\gamemode.cpp
    # Detect) and HUD 2 is away in a cutscene (hud2_frame.cpp StepStart). (This test's `mode` is not the game's mode:
    # 'space' while `pilot` answers.) The countdown is judged to the base on the samples before the sequence.
    JudgeEta $phase @($d | Where-Object { $_.T -lt $endT }) $baseT -EndHidden
}
}
# the gate: its approach ends where the jump countdown starts (hudinfo's first jump read), the jump at the jump-in's end.
# The jump's countdown is judged from the first sample HUD 2 itself draws it (its progress -1: the jump chip): HUD 2's
# model refreshes at 10 Hz (hud2.cpp Slow), so a sample right after hudinfo's first read can still show the approach's
# 0:01 (verify run of 17 Nov 2026: one sample, read as an error of 14.6 s and a rise). The other way too: `hud2 state` is
# read after `hudinfo`, so a sample can draw the jump chip before its hudinfo reads the jump (28 Nov 2026, c_gate: the
# approach's last sample showed the jump's 0:15, read as an error of 14.7 s and a rise): the approach ends at the first
# sample that reads the jump or draws its chip.
function JudgeGate([string]$phase) {
$g = @($script:rows | Where-Object Phase -eq $phase)
if ($g.Count) {
    $js = @($g | Where-Object { $_.Jump -ge 0 } | Select-Object -First 1)
    if ($js.Count) {
        $i = [array]::IndexOf($g, $js[0])
        $chip = @($g[0..$i] | Where-Object { $_.Prog -ne '' -and [double]$_.Prog -lt 0 } | Select-Object -First 1)
        $a = if ($chip.Count) { [array]::IndexOf($g, $chip[0]) } else { $i }
        if ($a -gt 0) { JudgeEta "${phase}_approach" $g[0..($a - 1)] $g[$a].T }
        $jd = @($g[$a..($g.Count - 1)] | Where-Object { $_.Prog -ne '' -and [double]$_.Prog -lt 0 } | Select-Object -First 1)
        $k = if ($jd.Count) { [array]::IndexOf($g, $jd[0]) } else { $i }
        JudgeEta "${phase}_jump" $g[$k..($g.Count - 1)] $g[-1].T
        "${phase} jump countdown: first read $($js[0].Jump) s, measured sequence start to jump-in end $([Math]::Round($g[-1].T - $js[0].T, 2)) s"
    } else { Check $false "${phase}: the jump countdown was read" }
}
}
JudgeDock 'd_dock'; JudgeDock 'd2_dock'
JudgeGate 'c_gate'; JudgeGate 'e_gate'
$script:table
if ($script:queuedLegs.Count) { "QUEUED (not judged): $($script:queuedLegs.Count)"; $script:queuedLegs }
if ($bad.Count) { "FAILED: $($bad.Count)"; $bad; exit 1 }
'all checks passed'
