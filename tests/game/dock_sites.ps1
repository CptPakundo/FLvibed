# HUD 2's dock countdown (GitHub 96) measured at many dock sites: every leg starts from the save loaded afresh, the ship
# put $Dists metres from the site (HDE's console `pos`, a test aid), the game's dock maneuver (USER_MANEUVER_DOCK), until
# its real end: a base docked (out of space), a lane ring's lane taken, a gate / hole's jump-in ended (is_jumping falls
# in the new system). Sites by name or type from `contacts all` (one system: no leg chains on a jump; the second gate of
# 17 Nov 2026 timed out because the ship, just jumped in, stayed frozen at the arrival point for 240 s, pos constant,
# op dock: legs after a jump now start from a fresh load).
# Each sample (~7-10 Hz): position, `pilot`, HUD 2's countdown (`hud2 state` eta_s / eta_raw, cine), the game's
# DockBehavior raw (`ai dock`: state, flags = the target's object type, speed cap, bay index, points) and the model's
# parts (`hudinfo` arrival: turn / run / seq / rest). Writes <Lane>\scratch\docksites_<Tag>.csv (every sample) and
# prints per leg the unrounded error (eta_s - time really left) on the samples HUD 2 shows (cine 0): max in the first
# 2 s / after, mean after, rises. A leg that stalls (no move for 25 s; 120 s while the dock waits on a bay), is refused or runs past -MaxSec is logged and
# skipped; the run goes on.
# Usage (PowerShell tool, through tools\test\nets.ps1): tests\game\dock_sites.ps1 -Instance <n> [-Save SaveC703.fl] [-Tag s1]
#   [-Sites 'base:Fort Bush','gate:Colorado',...] [-Dists 1800,5000] [-NoStart] [-Record [-RecDir <folder>]] [-Neutral | -Fps <n>]
# -Neutral: `fpscap 60` + `fixeddt 60` (every frame 1/60 s of game time, about 1x: docs\HARNESS.md "Fixed dt"); the
# recorder writes the game clock beside the wall time either way (`G` rows, the `S` / `E` rows' last cell).
# -Fps <n>: `fpscap n` + `fixeddt n` (the neutral setup at another frame rate: the frame-rate gate, audit 203_ Unit A);
# -Neutral is -Fps 60. Neither: normal play (the game's own cap and dt).
# -RecDir: the recordings go there instead of tests\unit\fixtures\eta (a probe that must not replace the fixtures; relative to the checkout).
param([Parameter(Mandatory)][string]$Instance, [string]$Save = 'SaveC703.fl', [string]$Tag = 'run', [string]$RecDir = '', [switch]$Neutral, [int]$Fps = 0,
      [string[]]$Sites = @('base:Fort Bush', 'base:Baltimore', 'base:Manhattan', 'base:Pittsburgh', 'base:Newark', 'gate:Colorado',
                           'gate:California', 'hole:', 'ring:near', 'ring:mid'),
      [double[]]$Dists = @(1800, 5000), [double]$MaxSec = 150, [switch]$NoStart, [switch]$Record, [string]$JudgeCsv = '',
      [switch]$SelfTest)
# -SelfTest: no game; the stall rule (Test-Stall) run on the samples of Fort Bush 5 km's queue (run n96fix), PASS / FAIL
# -JudgeCsv <docksites_*.csv>: no game; that run's samples judged again by this Judge (each leg's end: its last sample, as
# Run-Leg returned it), the table printed (a judge's change measured on a run before it)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
# -Record: each leg's countdown reads as the game made them (`hudinfo etarec`) into tests\unit\fixtures\eta\<leg>.tsv, the
# end the harness saw; tests\unit\arrival_replay_test.cpp replays them offline (audit 157_ E). A failed leg leaves no file.
$recDir = if ($RecDir) { if ([IO.Path]::IsPathRooted($RecDir)) { $RecDir } else { Join-Path $root $RecDir } } else { Join-Path $root 'tests\unit\fixtures\eta' }
if ($Record) { New-Item -ItemType Directory -Force $recDir | Out-Null }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$csv = Join-Path $root "scratch\docksites_$Tag.csv"
New-Item -ItemType Directory -Force (Split-Path $csv) | Out-Null
$inv = [Globalization.CultureInfo]::InvariantCulture
$clock = [Diagnostics.Stopwatch]::StartNew()
$rows = [Collections.Generic.List[object]]::new()
$summary = [Collections.Generic.List[string]]::new()

function Put-Near([double[]]$pos, [double]$dist) {
    $x = Get-FLPilot; $d = Get-FLDistance $x.Pos $pos
    $g = 0..2 | ForEach-Object { $pos[$_] + ($x.Pos[$_] - $pos[$_]) / $d * $dist }
    Send-FLConsole ([string]::Format($inv, 'pos {0:F0}, {1:F0}, {2:F0}', $g[0], $g[1], $g[2]))
    $null = Wait-FLUntil { $p = Get-FLPilot; $p -and (Get-FLDistance $p.Pos $g) -lt 300 } 'the ship put near its goal' 10
}

# The site's contact: base:<name> a dockable non-ring by name (a planet: its docking ring), gate:<name> a jump gate by
# name, hole: the nearest jump hole, ring:near / ring:mid the nearest lane ring / the median one by distance
function Find-Site([string]$spec) {
    $kind, $name = $spec -split ':', 2
    $all = @(Get-FLContacts -All)
    $c = switch ($kind) {
        'base' { @($all | Where-Object { $_.Dock -and $_.Name -match [regex]::Escape($name) -and $_.Type -notmatch 'jump|lane|trade' } |
                   Sort-Object { if ($_.Type -match 'planet') { 1 } else { 0 } }, Distance)[0] }
        'gate' { @($all | Where-Object { $_.Type -match 'jumpgate' -and $_.Name -match [regex]::Escape($name) } | Sort-Object Distance)[0] }
        'hole' { @($all | Where-Object { $_.Type -match 'jumphole' -and $_.Name -match [regex]::Escape($name) } | Sort-Object Distance)[0] }
        'ring' { $r = @($all | Where-Object { $_.Name -match 'Trade Lane' } | Sort-Object Distance)
                 if ($name -eq 'mid') { $r[[int]($r.Count / 2)] } else { $r[0] } }
    }
    # a docking ring: its planet (the contact of the same base, else by name), for the start outside the planet
    $planet = if ($c -and $c.Type -match 'dockring') {
        @($all | Where-Object { $_.Type -match 'planet' -and (($c.Base -and $_.Base -eq $c.Base) -or
            $_.Name -match [regex]::Escape(($c.Name -replace '\s*Docking Ring', ''))) })[0] }
    if ($c) { [pscustomobject]@{ Kind = $kind; Spec = $spec; Id = $c.Id; Name = $c.Name; Type = $c.Type; Planet = $(if ($planet) { $planet.Id } else { 0 }) } }
}

# The leg's start $dist m from the site: a docking ring's on the line from its planet's centre out through the ring
# (from the ship's side a 5 km start can lie inside the planet: Manhattan, run RETHINK), else toward where the ship is
function Put-Start($site, [double]$dist) {
    $null = Set-FLTarget $site.Id; $p = Get-FLTargetPos
    if ($site.Planet) {
        $null = Set-FLTarget $site.Planet; $c = Get-FLTargetPos; $null = Set-FLTarget $site.Id
        $d = Get-FLDistance $p $c
        if ($c -and $d -gt 1) {
            $g = 0..2 | ForEach-Object { $p[$_] + ($p[$_] - $c[$_]) / $d * $dist }
            Send-FLConsole ([string]::Format($inv, 'pos {0:F0}, {1:F0}, {2:F0}', $g[0], $g[1], $g[2]))
            $null = Wait-FLUntil { $q = Get-FLPilot; $q -and (Get-FLDistance $q.Pos $g) -lt 300 } 'the ship put near its goal' 10
            return
        }
    }
    Put-Near $p $dist
}

# The stall rule on one sample ($s: @{ still; waitFrom }, carried): no move for 25 s, or a wait for the grant over 120 s;
# the stall clock starts again where a wait ends (it ran on through the wait: the sample after Fort Bush 5 km's 28.6 s
# queue read as a stall, 28 Nov 2026, run n96fix). True: stalled.
function Test-Stall($s, [double]$t, [bool]$moved, [bool]$waiting, [bool]$jumping) {
    if ($waiting) { if ($null -eq $s.waitFrom) { $s.waitFrom = $t } }
    elseif ($null -ne $s.waitFrom) { $s.waitFrom = $null; $s.still = $t }
    if ($moved) { $s.still = $t; return $false }
    if ($jumping) { return $false }
    if ($waiting) { return $t - $s.waitFrom -gt 120 }
    $t - $s.still -gt 25
}

function F([string]$s, [string]$key) { $m = [regex]::Match($s, "(?:^|\s)$key=(\S+)"); if ($m.Success) { $m.Groups[1].Value } else { '' } }

# One leg: samples until $done; returns its real end time (or throws)
function Run-Leg([string]$leg, $site, [double]$dist) {
    $null = Load-FLSave $Save
    Put-Start $site $dist; $null = Set-FLTarget $site.Id
    $sys0 = (Get-FLPilot).System; $script:jin = $false
    if ($Record) { $r = Send-FL "hudinfo etarec $(Join-Path $recDir "$leg.tsv")"; if ("$r" -notmatch 'recording') { throw "the recorder: $r" } }
    $null = Start-FLManeuver USER_MANEUVER_DOCK dock
    $t0 = $clock.Elapsed.TotalSeconds; $lastPos = $null; $stall = @{ still = $t0; waitFrom = $null }; $n = 0
    while ($clock.Elapsed.TotalSeconds - $t0 -lt $MaxSec) {
        if (($n++ % 10) -eq 0) { $null = Close-FLBlocker }
        $x = Get-FLPilot; $h = Send-FL 'hudinfo'; $s = Send-FL 'hud2 state'; $a = Send-FL 'ai dock'
        $gc = [regex]::Match("$(Send-FL 'gameclock')", 'gameclock (\S+)') # the game clock (gameclock.h): the judge's under -Neutral
        $t = $clock.Elapsed.TotalSeconds
        $mode = if ($x) { 'space' } else { Get-FLMode }
        $nav = [regex]::Match($s, "nav objective='[^']*' man=\d '([^']*)' progress=(\S+) eta='([^']*)' eta_s=(\S+) eta_raw=(\S+)")
        $arr = [regex]::Match($h, 'arrival (.*)').Groups[1].Value
        $jm = [regex]::Match($h, 'jump seconds_left (-?[\d.]+)')
        $km = [regex]::Match($h, 'dock state (\d+) queue') # hudinfo::Docking: 2 queued (the server's DockReply 3)
        $rows.Add([pscustomobject]@{ leg = $leg; site = $site.Spec; dist = $dist; t = [Math]::Round($t - $t0, 3)
            pos = $(if ($x) { $x.Pos -join ' ' } else { '' }); op = $(if ($x) { $x.Op } else { '-' }); mode = $mode
            lane = $(if ($x -and $x.Lane) { 1 } else { 0 }); jumping = $(if ($x -and $x.Jumping) { 1 } else { 0 })
            sys = $(if ($x) { $x.System } else { 0 }); cruise = $(if ($x -and $x.Cruise) { 1 } else { 0 })
            man = $nav.Groups[1].Value; prog = $nav.Groups[2].Value; eta = $nav.Groups[3].Value
            eta_s = $nav.Groups[4].Value; eta_raw = $nav.Groups[5].Value; cine = (F $s 'cine')
            jump = $(if ($jm.Success) { $jm.Groups[1].Value } else { '' })
            dstate = (F $a 'state'); flags = (F $a 'flags'); cap = (F $a 'cap'); index = (F $a 'index'); term = (F $a 'term')
            radius = (F $a 'radius'); dest = (F $a 'dest'); intercept = (F $a 'intercept'); saved = (F $a 'saved')
            akind = (F $arr 'kind'); total = (F $arr 'total'); turn = (F $arr 'turn'); run = (F $arr 'run'); seq = (F $arr 'seq')
            rest = (F $arr 'rest'); short = (F $arr 'short'); cruiseoff = (F $arr 'cruiseoff'); closing = (F $arr 'closing')
            d = (F $arr 'd'); assigned = (F $arr 'assigned'); bay = (F $arr 'bay')
            dock = $(if ($km.Success) { $km.Groups[1].Value } else { '' }); gclock = $(if ($gc.Success) { $gc.Groups[1].Value } else { '' }) })
        # a wait for the grant: the dock op waiting on the bay's path animation (state 4, FREELANCER_RE.md "The lock": a busy
        # bay, Fort Bush, Unit A of audit 203_) or the dock queued (hudinfo's dock state 2: Fort Bush from 5 km waited 28 s
        # on 28 Nov 2026). Up to 120 s of it is no stall, and the stall clock starts again where it ends (it ran on
        # through the wait, so the sample after a long one read as a stall)
        $waiting = (F $a 'state') -eq '4' -or ($km.Success -and $km.Groups[1].Value -eq '2')
        if ($x) {
            $moved = $null -eq $lastPos -or (Get-FLDistance $x.Pos $lastPos) -gt 1
            if ($moved) { $lastPos = $x.Pos }
            if (Test-Stall $stall $t $moved $waiting $x.Jumping) {
                throw "stalled: no move for $([int]($t - $stall.still)) s at $($x.Pos -join ',') op $($x.Op) dock state $(F $a 'state')" }
            if ($t - $t0 -gt 3 -and $x.Op -eq 'freeflight' -and -not $x.Lane -and $site.Kind -ne 'gate' -and $site.Kind -ne 'hole') {
                throw "the dock ended in free flight (refused or cancelled)" }
        }
        $end = switch ($site.Kind) {
            'ring' { $x -and $x.Lane }
            'base' { $mode -and $mode -ne 'space' }
            default { if ($x -and $x.System -ne $sys0 -and $x.Jumping) { $script:jin = $true }; $x -and $script:jin -and -not $x.Jumping }
        }
        if ($end) { if ($Record) { $null = Send-FL 'hudinfo etarec end' }; return $t - $t0 }
    }
    throw "did not end in $MaxSec s"
}

# The unrounded error on what HUD 2 shows (cine 0, a time shown): first 2 s / after / mean after / rises
function Judge([string]$leg, [double]$endT) {
    # The clock: the game's (the `gclock` column, gameclock.h) where every sample of the leg has it, else the wall's. The
    # model counts game seconds; under -Neutral (fixeddt 60) a frame rate under 60 runs the game slower than the wall
    # (28 Nov 2026, baseNewark_1800: 0.57-0.71x from 20 s on, its end 48.5 s by the wall and 40.8 s by the game: 7.7 of
    # the 10 s it read early). Each leg's end: its last sample (Run-Leg returns its time).
    $legRows = @($rows | Where-Object { $_.leg -eq $leg })
    $game = $legRows.Count -gt 0 -and -not @($legRows | Where-Object { "$($_.gclock)" -notmatch '^\d' }).Count
    $g0 = if ($game) { [double]::Parse($legRows[0].gclock, $inv) } else { 0 }
    foreach ($x in $legRows) { $x | Add-Member -Force tg $(if ($game) { [double]::Parse($x.gclock, $inv) - $g0 + [double]$legRows[0].t } else { [double]$x.t }) }
    if ($legRows.Count) { $endT = $legRows[-1].tg }
    # a leg cut short (a stall, a refusal: -JudgeCsv sees its samples all the same) has no real end to judge against
    $z = if ($legRows.Count) { $legRows[-1] }
    $ended = $z -and $(switch -Regex ($z.site) { '^ring' { "$($z.lane)" -eq '1' } '^base' { $z.mode -and $z.mode -ne 'space' }
                                                  default { $z.sys -ne $legRows[0].sys -and "$($z.jumping)" -ne '1' } })
    if (-not $ended) { return "| $leg | no real end (the leg was cut short) |" }
    # (a lane ring's end row reads the ride, lane 1, and its row time, rounded, can fall under $endT: 28 Nov 2026,
    # ringnear_5000's last sample showed the ride's 0:36, read as an error of 35 s and a rise; the ride is not the dock's)
    # (and the chip reads the ride, TRADE LANE, a sample before the pilot's lane flag: run n96b, ringnear_5000's 0:36)
    $r = @($legRows | Where-Object { $_.cine -eq '0' -and $_.eta -match '\d:\d\d$' -and [double]$_.eta_s -ge 0 -and $_.tg -lt $endT -and "$($_.lane)" -ne '1' -and $_.man -notmatch '^TRADE LANE' })
    # a gate / hole: the approach only (until the jump countdown, hudinfo's first jump read). The jump reads under the
    # sequence's cutscene (cine 1), so it is looked for in all the leg's samples (run impl1: among the cine-0 ones it
    # never was, and the gates were judged to the jump-in's end)
    $j = @($legRows | Where-Object { $_.jump -ne '' } | Select-Object -First 1)
    if ($j.Count) { $r = @($r | Where-Object { $_.tg -lt $j[0].tg }); $endT = $j[0].tg }
    if (-not $r.Count) { return "| $leg | no countdown shown |" }
    # a wait for the grant: the game's dock state 4 (the request sent, ai dock; 0.06-0.26 s when granted at once) or
    # hudinfo's queued (the server's DockReply 3) for more than 1 s in all: a queue or a busy dock, which no countdown model
    # knows (28 Nov 2026: hole_5000 sat 9.0 s in state 4, read as 9.6 s off). Such a leg is judged before its wait (the
    # countdown then knows nothing of it: the time left counted without the waits), its verdict naming the wait.
    $all = @($legRows | Where-Object { $_.tg -lt $endT })
    $waits = @(for ($i = 0; $i -lt $all.Count - 1; ++$i) { if ($all[$i].dstate -eq '4' -or $all[$i].dock -eq '2') { [pscustomobject]@{ a = $all[$i].tg; b = $all[$i + 1].tg } } })
    $wait = ($waits | ForEach-Object { $_.b - $_.a } | Measure-Object -Sum).Sum
    $queued = $wait -gt 1
    if ($queued) {
        # the wait's start: the first run of wait samples lasting over 1 s (a grant at once passes state 4 in 0.06-0.26 s)
        $from = $null; $runA = $null; $runB = $null
        foreach ($w in $waits) { if ($null -eq $runA -or $w.a -gt $runB + 0.001) { $runA = $w.a }; $runB = $w.b; if ($runB - $runA -gt 1) { $from = $runA; break } }
        if ($null -eq $from) { $from = $waits[0].a }
        $r = @($r | Where-Object { $_.tg -lt $from })
    }
    if (-not $r.Count) { return "| $leg | no countdown shown before the wait ($([Math]::Round($wait, 1)) s) |" }
    $t0 = $r[0].tg
    $e = @($r | ForEach-Object { $t = $_.tg; $w = if ($queued) { ($waits | Where-Object a -ge $t | ForEach-Object { $_.b - $_.a } | Measure-Object -Sum).Sum } else { 0 }
        [pscustomobject]@{ s = $t - $t0; e = [double]$_.eta_s - ($endT - $t - $w); v = [double]$_.eta_s } })
    $a = @($e | Where-Object s -lt 2); $b = @($e | Where-Object s -ge 2)
    $ma = if ($a.Count) { ($a | ForEach-Object { [Math]::Abs($_.e) } | Measure-Object -Maximum).Maximum } else { 0 }
    $w = $b | Sort-Object { [Math]::Abs($_.e) } -Descending | Select-Object -First 1
    $mean = if ($b.Count) { ($b | Measure-Object e -Average).Average } else { 0 }
    $ups = 0; for ($i = 1; $i -lt $e.Count; ++$i) { if ([Math]::Ceiling($e[$i].v) -gt [Math]::Ceiling($e[$i - 1].v)) { ++$ups } }
    $verdict = if ($ma -le 1 -and (-not $w -or [Math]::Abs($w.e) -le 0.5) -and $ups -eq 0) { 'pass' } else { 'FAIL' }
    if ($queued) { $verdict += " before a wait of $([Math]::Round($wait, 1)) s" }
    if (-not $game) { $verdict += ' (wall clock)' }
    [string]::Format($inv, '| {0} | {1:F1} s shown of {2:F1} | {3:F2} | {4:F2} at {5:F1} s | {6:+0.00;-0.00} | {7} | {8} |', $leg,
        $endT - $t0, $endT, $ma, $(if ($w) { [Math]::Abs($w.e) } else { 0 }), $(if ($w) { $w.s } else { 0 }), $mean, $ups, $verdict)
}

if ($SelfTest) {
    # Fort Bush 5 km, run n96fix: the last move at 17.3 s, queued 17.3-45.8 s, granted at 45.9 s (the ship still there):
    # no stall at the grant (the old rule threw there, 28.6 s "without a move"), one 25 s after it
    $s = @{ still = 0.0; waitFrom = $null }; $bad = @()
    if (Test-Stall $s 17.3 $true $false $false) { $bad += 'moving' }
    for ($t = 17.4; $t -lt 45.85; $t += 0.1) { if (Test-Stall $s $t $false $true $false) { $bad += "queued at $t" } }
    if (Test-Stall $s 45.9 $false $false $false) { $bad += 'the sample after the wait' }
    if (Test-Stall $s 70.0 $false $false $false) { $bad += 'within 25 s of the wait' }
    if (-not (Test-Stall $s 71.0 $false $false $false)) { $bad += 'no stall 25 s after the wait' }
    $s = @{ still = 0.0; waitFrom = $null }; $null = Test-Stall $s 1.0 $false $true $false
    if (-not (Test-Stall $s 121.5 $false $true $false)) { $bad += 'no stall after 120 s queued' }
    if ($bad.Count) { "dock_sites self-test FAIL: $($bad -join '; ')"; exit 1 }
    'dock_sites self-test PASS'; return
}
if ($JudgeCsv) {
    foreach ($x in (Import-Csv -LiteralPath $JudgeCsv)) { $x.t = [double]::Parse($x.t, $inv); $rows.Add($x) }
    if (-not ($rows | Get-Member -Name dock)) { foreach ($x in $rows) { $x | Add-Member dock '' } } # (a run before the column)
    if (-not ($rows | Get-Member -Name gclock)) { foreach ($x in $rows) { $x | Add-Member gclock '' } } # (the wall clock then)
    "=== | leg | shown / length | max |err| first 2 s | max |err| after | mean after | rises | verdict |  (judged again: $JudgeCsv)"
    foreach ($g in ($rows | Group-Object leg)) { Judge $g.Name $g.Group[-1].t }
    return
}
if (-not $NoStart) { & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Instance $Instance -Save $Save | Select-Object -Last 1 }
try {
    # godmode is typed in space (in the menus it throws) and read at a load: the save, godmode, the save again
    $null = Load-FLSave $Save; Enable-FLGodmode; $null = Load-FLSave $Save
    "$(Send-FL 'set hud_style 2')"; "$(Send-FL 'set hud_fade 0')"
    if ($Neutral -and -not $Fps) { $Fps = 60 }
    if ($Fps -gt 0) { "$(Send-FL "fpscap $Fps")"; "$(Send-FL "fixeddt $Fps")" }
    "dock contacts: " + ((Get-FLContacts -All | Where-Object { $_.Dock -or $_.Type -match 'jump' } | Sort-Object Distance |
        ForEach-Object { "$($_.Name) [$($_.Type)] $($_.Distance)" }) -join '; ')
    $found = foreach ($sp in $Sites) { $f = Find-Site $sp; if ($f) { "site $sp -> $($f.Name) [$($f.Type)] id $($f.Id)"; $f } else { "site ${sp}: not found" } }
    $found | Where-Object { $_ -is [string] }
    foreach ($site in @($found | Where-Object { $_ -isnot [string] })) {
        foreach ($dist in $Dists) {
            $leg = "{0}_{1}" -f ($site.Spec -replace '[^A-Za-z0-9]', ''), $dist
            try { $endT = Run-Leg $leg $site $dist; $line = Judge $leg $endT; $summary.Add($line); "$line" }
            catch { $summary.Add("| $leg | $($_.Exception.Message) |"); "leg ${leg}: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"
                    if ($Record) { $null = Send-FL 'hudinfo etarec off'; Remove-Item -LiteralPath (Join-Path $recDir "$leg.tsv") -ErrorAction SilentlyContinue } }
            $rows | Export-Csv -NoTypeInformation -Path $csv   # kept current: a later failure loses nothing
        }
    }
} catch { "run stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))" }
finally { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue }
$rows | Export-Csv -NoTypeInformation -Path $csv
"=== | leg | shown / length | max |err| first 2 s | max |err| after | mean after | rises | verdict |"
$summary
"samples: $csv"
