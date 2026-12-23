# The autopilot's planned times against real ones (the maintainer, 17 Nov 2026: every "time remaining" FLvibed computes must
# come very close to ground truth; audit 154_ U2, 162_). The travel logs its plan (core\game\route.cpp: each step's
# cumulative eta, `total`) and, per step, `step=` / `step-done=` / `jumped` with `at` (seconds since the plan); the fast
# dock logs `request after= predicted=` (autopilot_dock.cpp fastPredicted) and `shortcut-rush ahead-eta= our-eta=`. This
# flies route kinds with `ap start travel` from SaveC703 (Li01, every gate open; godmode, the save loaded again per case)
# and tabulates planned vs real per step and per plan:
#   dockfar  the farthest dockable base of Li01 (lanes, then a dock)     manhattan  Manhattan (a planet's ring; traffic: a queue may form)
#   goto     a point 6 km away, nodock (Arrive)                           exit       a point 4 km beside the middle of dockfar's first lane, nodock (a lane left early)
#   jump     the nearest jump gate as the destination (through it = arrived)
# A step's real end: its step-done / jumped `at`; a Dock step's: the docked mode (polled ~5 Hz, wall ticks against the
# plan event's) and, second, the autopilot's stop (why=docking: the game's docking sequence took the ship). Error = real
# duration - planned duration (+: slower than planned). Measures; judges nothing (exit 0 unless a case could not run).
# Each case waits for a quiet machine (tools\test\harness\flmachine.ps1: up to -QuietWaitMin min, limit -QuietCores cores of other
# processes), is sampled through its flight, and a case that ran busy is DISCARDED, never tabulated (exit 2).
# Usage (PowerShell tool, through tools\test\nets.ps1): tests\game\route_eta.ps1 -Instance <n> [-Save SaveC703.fl] [-Cases dockfar,goto,...] [-NoStart]
param([Parameter(Mandatory)][string]$Instance, [string]$Save = 'SaveC703.fl', [string[]]$Cases = @('goto', 'dockfar', 'exit', 'manhattan', 'jump'),
      [switch]$NoStart, [int]$CaseTimeoutSec = 300, [double]$QuietCores = 3.0, [int]$QuietWaitMin = 5)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$bad = [Collections.Generic.List[string]]::new()
$noisy = [Collections.Generic.List[string]]::new()    # cases thrown away: the machine was busy (a timing beside other load is noise)
$kinds = @('lane', 'jump', 'dock', 'arrive', 'via')
$rows = [Collections.Generic.List[object]]::new()     # one per step: case, plan, kind, planned, real, error
$extra = [Collections.Generic.List[string]]::new()    # fast-dock / rush lines
function Tick { [uint32]([Environment]::TickCount -band 0xFFFFFFFF) }
function Inv([double]$v) { $v.ToString('0.0', [Globalization.CultureInfo]::InvariantCulture) }

# One travel: start it, collect events and the docked moment until it stops (or docks), then the per-step table.
function Fly-Case([string]$name, [string]$arg) {
    $seq = Get-FLEventSeq; $null = Get-FLEvents -After $seq
    $ev = [Collections.Generic.List[string]]::new()
    $r = Send-FL "ap start travel $arg"
    "[$name] ap start travel $arg -> $("$r".Substring(0, [Math]::Min(80, "$r".Length)))"
    if ("$r" -match '^refused|^travel:') { $bad.Add("${name}: refused"); return }
    $t0 = Get-Date; $dockedTick = $null; $stop = $null; $n = 0; $f0 = try { Get-FLFrame } catch { 0 }
    while (((Get-Date) - $t0).TotalSeconds -lt $CaseTimeoutSec) {
        if (($n++ % 10) -eq 0) { $null = Close-FLBlocker }
        foreach ($l in @(Get-FLEvents)) { if ("$l" -match 'autopilot |nn-message') { $ev.Add("$l") } }
        $mode = Get-FLMode
        if ($mode -eq 'docked' -or $mode -eq 'cutscene') { if (-not $dockedTick) { $dockedTick = Tick } }
        if (-not $stop) { $s = $ev | Where-Object { $_ -match 'autopilot stop mode=travel why=(\S+)' } | Select-Object -First 1; if ($s) { $stop = $s } }
        if ($dockedTick -or ($stop -and $stop -notmatch 'why=docking')) { break }
        Start-Sleep -Milliseconds 150
    }
    foreach ($l in @(Get-FLEvents)) { if ("$l" -match 'autopilot |nn-message') { $ev.Add("$l") } }
    if (-not $stop -and -not $dockedTick) { $bad.Add("${name}: no end in $CaseTimeoutSec s"); $null = Send-FL 'ap stop' }
    "  stop: $(if ($stop) { ($stop -split ' ', 3)[2] -replace ' kills=.*', '' } else { '-' }); docked tick: $dockedTick"
    if ($stop -match 'destination is hostile') { $script:hostile = $true; return }
    # per plan: steps (cumulative planned eta), real ends (the harness's Get-FLTravelSteps, flctl.travel.ps1)
    $m = Get-FLTravelSteps -Events $ev -Case $name -DockedTick $dockedTick
    foreach ($n in $m.Notes) { $n; if ($n -like '`[*') { $extra.Add($n) } }
    foreach ($r in $m.Rows) { $rows.Add($r) }
    $fps = try { [int]((Get-FLFrame - $f0) / ((Get-Date) - $t0).TotalSeconds) } catch { '' }
    Add-FLTravelRows -Rows $m.Rows -Suite 'route_eta' -Fps "$fps"
}

if (-not $NoStart) { & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Instance $Instance -Save $Save | Select-Object -Last 1 }
try {
    $null = Load-FLSave $Save; Enable-FLGodmode -Reload
    $start = Get-FLPilot
    $all = @(Get-FLContacts -All)
    $bases = @($all | Where-Object { $_.Dock -and -not $_.Ship -and $_.Type -notmatch 'lane|ring|gate|hole' -and $_.Attitude -gt -0.6 } | Sort-Object Distance)
    $gate = @($all | Where-Object { $_.Type -match 'gate' } | Sort-Object Distance)[0]
    $man = @($all | Where-Object Name -match 'Manhattan' | Where-Object Dock)[0]
    "start: system $($start.System) pos $($start.Pos -join ','); bases $($bases.Count) (farthest $($bases[-1].Name) $($bases[-1].Distance) m); gate $($gate.Name) $($gate.Distance) m; manhattan $($man.Id)"
    $firstLane = $null
    foreach ($c in $Cases) {
        try {
            $null = Load-FLSave $Save
            $null = Wait-FLUntil { Get-FLPilot } 'in flight' 30
            # a time taken beside other load is noise (issue 96: legs 1.7-3.6 s long beside four games): wait for a calm
            # machine, sample it through the case, and throw a case away that ran busy (tools\test\harness\flmachine.ps1)
            if (-not (Wait-FLMachineQuiet -Minutes $QuietWaitMin -QuietCores $QuietCores)) { "[$c] the machine did not go quiet in $QuietWaitMin min (last $script:FLMachineLastBusy): flown anyway, its load is stamped" }
            $n0 = $rows.Count; $e0 = $extra.Count; $mach = Start-FLMachineSample
            switch ($c) {
                'goto' { $p = $start.Pos; Fly-Case $c ("{0} {1} {2} nodock" -f ($p[0] + 6000), $p[1], $p[2]) }
                'dockfar' {
                    # the farthest base that is not hostile (the travel refuses those: tried from the farthest down)
                    for ($i = $bases.Count - 1; $i -ge 0; --$i) {
                        $script:hostile = $false
                        "[dockfar] $($bases[$i].Name) $($bases[$i].Distance) m"
                        Fly-Case $c "$($bases[$i].Id)"
                        if (-not $script:hostile) { break }
                        $null = Load-FLSave $Save; $null = Wait-FLUntil { Get-FLPilot } 'in flight' 30
                    }
                }
                'manhattan' { if ($man) { Fly-Case $c "$($man.Id)" } else { "[manhattan] not in this system" } }
                'jump' { Fly-Case $c "$($gate.Id)" }
                'exit' {
                    # the longest lane an earlier case planned
                    $lp = $rows | Where-Object { $_.Kind -eq 'lane' -and $_.Text -match 'length=([\d.]+)' } | Sort-Object { [double]([regex]::Match($_.Text, 'length=([\d.]+)').Groups[1].Value) } -Descending | Select-Object -First 1
                    if (-not $lp -or $lp.Text -notmatch 'enter=(\d+) toward=\d+ end=(\d+)') { "[exit] no lane in an earlier plan"; break }
                    $null = Set-FLTarget ([uint32]$Matches[1]); $a = Get-FLTargetPos
                    $null = Set-FLTarget ([uint32]$Matches[2]); $b = Get-FLTargetPos
                    $d = @(0..2 | ForEach-Object { $b[$_] - $a[$_] }); $len = [Math]::Sqrt($d[0] * $d[0] + $d[2] * $d[2])
                    $perp = @((-$d[2] / $len), 0, ($d[0] / $len))   # level, square to the lane
                    $g = @(0..2 | ForEach-Object { ($a[$_] + $b[$_]) / 2 + 4000 * $perp[$_] })
                    Fly-Case $c ("{0:F0} {1:F0} {2:F0} nodock" -f $g[0], $g[1], $g[2])
                }
            }
            $m = Stop-FLMachineSample $mach
            for ($i = $n0; $i -lt $rows.Count; ++$i) { $rows[$i] | Add-Member -NotePropertyName Machine -NotePropertyValue $m.cores -Force }
            if ($m.cores -gt $QuietCores -and $rows.Count -gt $n0) {
                $rows.RemoveRange($n0, $rows.Count - $n0); if ($extra.Count -gt $e0) { $extra.RemoveRange($e0, $extra.Count - $e0) }
                $noisy.Add("${c}: machine $(Inv $m.cores) cores (top: $($m.top))")
                "[$c] DISCARDED: the rest of the machine used $(Inv $m.cores) cores during the case (limit $QuietCores, top: $($m.top)): not a timing"
            } else { "[$c] machine load $(Inv $m.cores) cores (limit $QuietCores)" }
        } catch { $bad.Add("${c}: $($_.Exception.Message)"); "[$c] stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"; try { $null = Send-FL 'ap stop' } catch { } }
    }
} catch { $bad.Add("setup: $($_.Exception.Message)"); "setup stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))" }
finally {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
}
''
'| case | plan | step | kind | planned s | real s | error s | end by | step |'
'|---|---|---|---|---|---|---|---|---|'
foreach ($r in $rows) { '| {0} | {1} | {2} | {3} | {4} | {5} | {6} | {7} | {8} |' -f $r.Case, $r.Plan, $r.Step, $r.Kind, (Inv $r.Planned), $(if ($null -ne $r.Real) { Inv $r.Real } else { '-' }), $(if ($null -ne $r.Err) { '{0:+0.0;-0.0}' -f $r.Err } else { '-' }), $r.How, $r.Text }
''
'per kind (error = real - planned):'
foreach ($g in ($rows | Where-Object { $null -ne $_.Err } | Group-Object Kind)) {
    $e = @($g.Group | ForEach-Object { $_.Err })
    '{0,-7} n={1} mean={2:+0.0;-0.0} min={3:+0.0;-0.0} max={4:+0.0;-0.0} rel-mean={5:P0}' -f $g.Name, $e.Count, ($e | Measure-Object -Average).Average,
        ($e | Measure-Object -Minimum).Minimum, ($e | Measure-Object -Maximum).Maximum, (($g.Group | ForEach-Object { if ($_.Planned -gt 0) { $_.Err / $_.Planned } else { 0 } }) | Measure-Object -Average).Average
}
if ($extra.Count) { ''; 'fast dock / rush:'; $extra }
if ($bad.Count) { "route eta: $($bad.Count) case(s) did not run: $($bad -join '; ')"; exit 1 }
if ($noisy.Count) { "route eta: $($noisy.Count) case(s) DISCARDED, the machine was busy (limit $QuietCores cores): $($noisy -join '; '). Run them again beside nothing else."; exit 2 }
'route eta: measured'
