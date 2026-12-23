# The world's step against the frame's dt (docs\game\engine.md "Frame / game state": single player's physics steps the world
# by min(dt, 0.0999 s), Common.dll). One background game from SaveC702 (in space near Manhattan), godmode, cruising straight
# on; per row a frame-rate cap (debug `fpscap`) and the TEST ONLY per-frame recorder `steprec` (core\game\coreframe.cpp:
# dt, FrameDt, both clocks, the clamp read from Common.dll, the position and speed at full precision). Per frame the step =
# |the position's change| / the speed. Judged per row: the median step is min(dt, clamp) (3 %), the world clock's sum is the
# summed steps (3 %), and at 3 and 8 fps the step is well under dt (the clamp shows). Each row also records the PC's load
# (every core, and the other games' CPU) beside its numbers: no timing conclusion without it.
# Lines and the recordings: research\experience\runs\worldstep\<stamp>\.
# Usage (PowerShell tool): tests\game\worldstep_probe.ps1 -Instance <n> [-Fps 60,15,8,3] [-Sec 12]   build\release. Exit 1 = a failure.
param([string]$Instance = $(throw 'name the game instance: -Instance <n> (no default: never the maintainer''s 1 / 2 / 3 / 6 / 7 / 22 - tools\test\README.md section 4)'),
      [int[]]$Fps = @(60, 15, 8, 3), [double]$Sec = 12, [string]$Save = 'SaveC702.fl')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$dir = Join-Path $root ('research\experience\runs\worldstep\' + (Get-Date -Format 'yyyyMMdd_HHmmss'))
New-Item -ItemType Directory -Force $dir | Out-Null
$inv = [Globalization.CultureInfo]::InvariantCulture
$bad = [Collections.Generic.List[string]]::new()
$lines = [Collections.Generic.List[string]]::new()
function Say([string]$s) { $s; $lines.Add($s) }
function Check([bool]$ok, [string]$what) { Say ("{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what); if (-not $ok) { $bad.Add($what) } }
function Median([double[]]$v) { if (-not $v.Count) { return [double]::NaN }; $s = $v | Sort-Object; $n = $s.Count; if ($n % 2) { $s[($n - 1) / 2] } else { ($s[$n / 2 - 1] + $s[$n / 2]) / 2 } }
function Speed { [double][regex]::Match("$(Send-FL 'ship')", 'speed=(\S+)').Groups[1].Value }
# the PC's load: every core (CIM, locale-free) and the CPU of the other games (not this instance's)
function Get-Load {
    $cores = @(Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor | Where-Object Name -ne '_Total' | ForEach-Object { [double]$_.PercentProcessorTime })
    $mine = (Get-FLGameProcess).Id
    $others = @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object Id -ne $mine)
    $cpu = @{}; foreach ($p in $others) { $cpu[$p.Id] = [double]$p.CPU }
    [pscustomobject]@{ Cores = $cores; Others = $others; Cpu = $cpu }
}
# the other games' CPU between two loads, in % of one core: only the processes alive at both (a game that starts or ends
# between them counts for none of it)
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
    # cruise straight on: the cruise engine's constant speed (300 m/s, constants.ini)
    $null = Send-FL 'tap USER_CRUISE'
    $null = Wait-FLUntil { (Speed) -gt 290 } 'cruising' 30
    foreach ($f in $Fps) {
        Say "--- $f fps"
        Say "  $(Send-FL "fpscap $f")"
        $null = Wait-FLFramesPassed 3
        $frames = [int][Math]::Ceiling($f * $Sec)
        Remove-Item $rec -ErrorAction SilentlyContinue
        $before = Get-Load
        $loads = [Collections.Generic.List[object]]::new()
        Say "  $(Send-FL "steprec $frames")"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $deadline = $Sec * 2 + 30
        while ($sw.Elapsed.TotalSeconds -lt $deadline -and -not ((Test-Path $rec) -and (Select-String -Path $rec -Pattern '^DONE' -Quiet))) {
            $loads.Add((Get-Load)); Start-Sleep -Milliseconds 700
        }
        $after = Get-Load
        $loads.Add($after)
        $null = Send-FL 'fpscap 0'
        if (-not (Select-String -Path $rec -Pattern '^DONE' -Quiet -ErrorAction SilentlyContinue)) { Check $false "$f fps: the recorder did not finish in $deadline s"; continue }
        Copy-Item $rec (Join-Path $dir "steprec_$f.tsv")
        $rows = @(Import-Csv $rec -Delimiter "`t" | Where-Object { $_.frame -ne 'DONE' -and $_.paused -eq '0' -and $_.mp -eq '0' -and [double]$_.speed -gt 0 })
        if ($rows.Count -lt $frames - 1) { Check $false "$f fps: $($rows.Count) of $frames frames recorded in flight (unpaused, single player, moving)"; continue }
        $wall = [double]$rows[-1].qpc_s - [double]$rows[0].qpc_s
        $step = [Collections.Generic.List[double]]::new(); $want = [Collections.Generic.List[double]]::new()
        $wantPrev = [Collections.Generic.List[double]]::new(); $dts = [Collections.Generic.List[double]]::new()
        $sumStep = 0.0; $sumWorld = 0.0
        for ($i = 1; $i -lt $rows.Count - 1; ++$i) {
            $a = $rows[$i]; $b = $rows[$i + 1]
            $d = [Math]::Sqrt([Math]::Pow([double]$b.x - [double]$a.x, 2) + [Math]::Pow([double]$b.y - [double]$a.y, 2) + [Math]::Pow([double]$b.z - [double]$a.z, 2))
            $s = $d / (([double]$a.speed + [double]$b.speed) / 2)
            # (the logic's frame runs before the game's step: row i's position is before frame i's step, its world_s after
            # frame i's AdvanceWorld; so frame i's step = pos(i+1) - pos(i), its world step world_s(i) - world_s(i-1))
            $w = [double]$a.world_s - [double]$rows[$i - 1].world_s
            $step.Add($s); $want.Add($w); $wantPrev.Add([double]$b.world_s - [double]$a.world_s); $dts.Add([double]$a.dt)
            $sumStep += $s; $sumWorld += $w
        }
        $clamp = [double]$rows[0].clamp
        $mStep = Median $step; $mDt = Median $dts; $mWant = Median $want
        $spread = if ($step.Count) { ($step | Measure-Object -Minimum -Maximum) } else { $null }
        $resSame = ($(for ($k = 0; $k -lt $step.Count; ++$k) { [Math]::Abs($step[$k] - $want[$k]) }) | Measure-Object -Average).Average
        $resNext = ($(for ($k = 0; $k -lt $step.Count; ++$k) { [Math]::Abs($step[$k] - $wantPrev[$k]) }) | Measure-Object -Average).Average
        $cores = @($loads | ForEach-Object { $_.Cores }) ; $coreAvg = ($cores | Measure-Object -Average).Average
        $busiest = @($loads | ForEach-Object { ($_.Cores | Measure-Object -Maximum).Maximum }) | Measure-Object -Average
        $otherCpu = Get-OtherCpu $before $after $sw.Elapsed.TotalSeconds
        Say ([string]::Format($inv, '  {0} frames in {1:F2} s wall ({2:F2} fps): dt median {3:F4} s, FrameDt {4:F4}, clamp read {5:F4}', $rows.Count, $wall, ($rows.Count - 1) / $wall, $mDt, (Median @($rows | ForEach-Object { [double]$_.frame_dt })), $clamp))
        Say ([string]::Format($inv, '  step median {0:F4} s (min {1:F4}, max {2:F4}; {3} frames), step / dt {4:F3}; world step median {5:F4}; residual same-frame {6:F5}, next-frame {7:F5}', $mStep, $spread.Minimum, $spread.Maximum, $step.Count, $mStep / $mDt, $mWant, $resSame, $resNext))
        Say ([string]::Format($inv, '  sums: steps {0:F3} s, world clock {1:F3} s, game clock {2:F3} s', $sumStep, $sumWorld, [double]$rows[-2].game_s - [double]$rows[0].game_s))
        Say ([string]::Format($inv, '  load: {0} cores, mean {1:F0} %, busiest core mean {2:F0} %; other games {3} (at the end) using {4:F0} % of a core', ($loads[0].Cores).Count, $coreAvg, $busiest.Average, $after.Others.Count, $otherCpu))
        Check ([Math]::Abs($mStep - [Math]::Min($mDt, $clamp)) -le 0.03 * [Math]::Min($mDt, $clamp)) "$f fps: the median step $([Math]::Round($mStep, 4)) s is min(dt $([Math]::Round($mDt, 4)), clamp $clamp)"
        Check ([Math]::Abs($sumStep - $sumWorld) -le 0.03 * $sumWorld) "$f fps: the world clock's sum $([Math]::Round($sumWorld, 3)) s is the steps' $([Math]::Round($sumStep, 3)) s"
        if ($mDt -gt $clamp * 1.1) { Check ($mStep -lt 0.9 * $mDt) "$f fps: the step is under dt (the clamp shows)" }
    }
} finally {
    $lines | Set-Content (Join-Path $dir 'lines.txt')
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
}
"run folder: $dir"
if ($bad.Count) { "worldstep probe: $($bad.Count) FAILED"; exit 1 }
'worldstep probe: OK'
