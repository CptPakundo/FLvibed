# HUD 2's speed on a trade lane against the game's own lane speed, at full and at low frame rates (clock audit C3, 3 Dec 2026:
# single player steps the world by at most 0.0999 s a frame, docs\game\engine.md "Frame / game state", so a rate from world
# positions divides by the world clock, core\game\gameclock.h). One background game from SaveC702 (in space near
# Manhattan), godmode, HUD 2 with no fade; the nearest lane ring, the game's own dock maneuver; once the ride holds the lane's
# full speed, per row a frame-rate cap (debug `fpscap`), the TEST ONLY per-frame recorder `steprec` (dt, both clocks, the
# clamp) for the load check, and samples of `hud2 state` (ring speed=, manRun=, nav man=) beside `hud2 range` (the game's
# own lane speed: me_lane_speed, CShip's). Judged per row: the median of HUD 2's speed / the lane speed is 1 (5 %), and on
# the lane the maneuver row lights the game's own lit button (the dock maneuver: manRun 2, clock audit C6). Each row
# records the PC's load (every core, the other games' CPU) beside its numbers: no timing conclusion without it. A frame of
# the keyboard form's row on the lane goes to the run folder.
# Lines, recordings and the frame: research\experience\runs\hud2_worldspeed\<stamp>\.
# Usage (PowerShell tool): tests\game\hud2_worldspeed_probe.ps1 -Instance <n> [-Fps 60,3] [-Samples 10]   build\release.
# Exit 1 = a failure.
param([string]$Instance = $(throw 'name the game instance: -Instance <n> (no default: never the maintainer''s 1 / 2 / 3 / 6 / 7 / 22 - tools\test\README.md section 4)'),
      [int[]]$Fps = @(60, 3), [int]$Samples = 10, [string]$Save = 'SaveC702.fl')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1') # (Save-FLShot)
$dir = Join-Path $root ('research\experience\runs\hud2_worldspeed\' + (Get-Date -Format 'yyyyMMdd_HHmmss'))
New-Item -ItemType Directory -Force $dir | Out-Null
$inv = [Globalization.CultureInfo]::InvariantCulture
$bad = [Collections.Generic.List[string]]::new()
$lines = [Collections.Generic.List[string]]::new()
function Say([string]$s) { $s; $lines.Add($s) }
function Check([bool]$ok, [string]$what) { Say ("{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what); if (-not $ok) { $bad.Add($what) } }
function Median([double[]]$v) { if (-not $v.Count) { return [double]::NaN }; $s = $v | Sort-Object; $n = $s.Count; if ($n % 2) { $s[($n - 1) / 2] } else { ($s[$n / 2 - 1] + $s[$n / 2]) / 2 } }
function Num([string]$text, [string]$key) { $m = [regex]::Match($text, "(?<![\w])$key=(-?[\d.]+)"); if ($m.Success) { [double]::Parse($m.Groups[1].Value, $inv) } else { [double]::NaN } }
# the game's lane speed of the player's ship (CShip's, beside the surface range to any object: the lane's exit ring here)
function LaneSpeed([uint32]$Id) { if (-not $Id) { return [double]::NaN }; Num "$(Send-FL "hud2 range $Id")" 'me_lane_speed' }
function Get-Load {
    $cores = @(Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor | Where-Object Name -ne '_Total' | ForEach-Object { [double]$_.PercentProcessorTime })
    $mine = (Get-FLGameProcess).Id
    $others = @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object Id -ne $mine)
    $cpu = @{}; foreach ($p in $others) { $cpu[$p.Id] = [double]$p.CPU }
    [pscustomobject]@{ Cores = $cores; Others = $others; Cpu = $cpu }
}
function Get-OtherCpu($a, $b, [double]$sec) {
    $sum = 0.0; foreach ($id in $b.Cpu.Keys) { if ($a.Cpu.ContainsKey($id)) { $sum += $b.Cpu[$id] - $a.Cpu[$id] } }
    $sum / [Math]::Max($sec, 0.001) * 100
}

& (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save $Save | Select-Object -Last 1
$rec = Join-Path (Get-FLInstallDir) 'EXE\FLStepRec.tsv'
try {
    $null = Wait-FLUntil { "$(Send-FL 'ship')" -match 'speed=' } 'in space' 60
    Enable-FLGodmode
    Say "start: $(Send-FL 'timing')"
    $null = Send-FL 'set hud_style 2'; $null = Send-FL 'set hud_fade 0'
    $null = Send-FL 'post 126' # (a key: the keyboard-and-mouse form, whose maneuver row this reads)
    $ring = @(Get-FLContacts -All | Where-Object { $_.Name -match 'Trade Lane' } | Sort-Object Distance)[0]
    Say "ring: $($ring.Name) ($($ring.Id)) at $([int]$ring.Distance) m"
    # the game's own dock maneuver on the ring (-Native), not the autopilot's entry: the row lights AUTOPILOT while it runs
    $p = Start-FLTradeLane $ring.Id -NoWait -Native
    Say "on the lane: entry $($p.Entry) exit $($p.Exit) op $($p.Op)"
    # the lane's full speed (past the entry ramp, 0.125 of it a second of world time: docs\game\flight.md "Lane ride timing")
    Say "  $(Send-FL "hud2 range $($p.Exit)")"
    $full = Wait-FLUntil {
        $x = Get-FLPilot
        if ($x -and -not $x.Lane) { throw "the ride ended before the lane's full speed: $(Send-FL "hud2 range $($p.Exit)")" }
        $v = LaneSpeed $x.Exit; if ($v -ge 2400) { $v } else { $null }
    } 'the lane''s full speed' 60
    Say "lane speed $full m/s"
    foreach ($f in $Fps) {
        Say "--- $f fps"
        Say "  $(Send-FL "fpscap $f")"
        $null = Wait-FLFramesPassed 3 -MaxSec 20
        Remove-Item $rec -ErrorAction SilentlyContinue
        $before = Get-Load
        $loads = [Collections.Generic.List[object]]::new()
        Say "  $(Send-FL "steprec $([Math]::Max(8, $f * 4))")"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $ratios = [Collections.Generic.List[double]]::new(); $runs = [Collections.Generic.List[string]]::new()
        for ($i = 0; $i -lt $Samples; ++$i) {
            $pl = Get-FLPilot
            $st = "$(Send-FL 'hud2 state')"
            $lane = LaneSpeed $pl.Exit
            $hud = Num $st 'speed'
            $run = [regex]::Match($st, 'manRun=(-?\d+)').Groups[1].Value
            $man = [regex]::Match($st, "man=\d '([^']*)'").Groups[1].Value
            $man += " ap=$([regex]::Match($st, ' ap=(\d)').Groups[1].Value)"
            if ($pl -and $pl.Lane -and $lane -gt 0) { $ratios.Add($hud / $lane); $runs.Add($run) }
            Say ([string]::Format($inv, '  hud speed {0:F1}, lane speed {1:F1}, ratio {2:F3}; manRun {3}, chip ''{4}'', op {5}, lane {6}', $hud, $lane, $hud / $lane, $run, $man, $pl.Op, $pl.Lane))
            if ($i -eq 0 -and $f -eq $Fps[0]) { $null = Save-FLShot -Name "lane_row_${f}fps" -Dir $dir }
            $loads.Add((Get-Load))
        }
        $null = Wait-FLUntil { (Test-Path $rec) -and (Select-String -Path $rec -Pattern '^DONE' -Quiet) } 'the step recorder' 60
        $after = Get-Load; $loads.Add($after)
        $null = Send-FL 'fpscap 0'
        Copy-Item $rec (Join-Path $dir "steprec_$f.tsv")
        $rows = @(Import-Csv $rec -Delimiter "`t" | Where-Object { $_.frame -ne 'DONE' })
        $wall = [double]$rows[-1].qpc_s - [double]$rows[0].qpc_s
        $world = [double]$rows[-1].world_s - [double]$rows[0].world_s
        $game = [double]$rows[-1].game_s - [double]$rows[0].game_s
        $cores = @($loads | ForEach-Object { $_.Cores }); $coreAvg = ($cores | Measure-Object -Average).Average
        $busiest = @($loads | ForEach-Object { ($_.Cores | Measure-Object -Maximum).Maximum }) | Measure-Object -Average
        Say ([string]::Format($inv, '  steprec: {0} frames in {1:F2} s wall ({2:F2} fps), dt median {3:F4} s, clamp {4:F4}; world {5:F3} s, game {6:F3} s (world / wall {7:F3})', $rows.Count, $wall, ($rows.Count - 1) / $wall, (Median @($rows | ForEach-Object { [double]$_.dt })), [double]$rows[0].clamp, $world, $game, $world / $wall))
        Say ([string]::Format($inv, '  load: {0} cores, mean {1:F0} %, busiest core mean {2:F0} %; other games {3} using {4:F0} % of a core', ($loads[0].Cores).Count, $coreAvg, $busiest.Average, $after.Others.Count, (Get-OtherCpu $before $after $sw.Elapsed.TotalSeconds)))
        $m = Median $ratios.ToArray()
        Say ([string]::Format($inv, '  hud speed / lane speed: median {0:F3} over {1} samples on the lane', $m, $ratios.Count))
        Check ($ratios.Count -ge [Math]::Ceiling($Samples / 2)) "$f fps: $($ratios.Count) of $Samples samples on the lane"
        Check ([Math]::Abs($m - 1) -le 0.05) "$f fps: HUD 2's speed is the lane's (median ratio $([Math]::Round($m, 3)))"
        Check (@($runs | Where-Object { $_ -ne '2' }).Count -eq 0) "$f fps: the maneuver row lights the dock maneuver on the lane (manRun $(@($runs | Sort-Object -Unique) -join ','))"
    }
    $null = Send-FL 'ap stop'
} finally {
    $lines | Set-Content (Join-Path $dir 'lines.txt')
    $null = try { Send-FL 'fpscap 0' } catch { }
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
}
"run folder: $dir"
if ($bad.Count) { "hud2 worldspeed probe: $($bad.Count) FAILED"; exit 1 }
'hud2 worldspeed probe: OK'
