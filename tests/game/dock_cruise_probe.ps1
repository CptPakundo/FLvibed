# Probe (not a measure of the ETA cases): at which distance the game's dock maneuver engages cruise (GitHub 96 cause a),
# and the docking geometry of the nearest station and gate. SaveC703 (New York), one background game, godmode.
param([Parameter(Mandatory)][string]$Instance, [string]$Save = 'SaveC703.fl')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
function Put-Near([double[]]$pos, [double]$dist) {
    $x = Get-FLPilot; $d = Get-FLDistance $x.Pos $pos
    $g = 0..2 | ForEach-Object { $pos[$_] + ($x.Pos[$_] - $pos[$_]) / $d * $dist }
    Send-FLConsole ([string]::Format([Globalization.CultureInfo]::InvariantCulture, 'pos {0:F0}, {1:F0}, {2:F0}', $g[0], $g[1], $g[2]))
    $null = Wait-FLUntil { $p = Get-FLPilot; $p -and (Get-FLDistance $p.Pos $g) -lt 300 } 'the ship put near its goal' 10
}
function P2s([string]$dp) { foreach ($m in [regex]::Matches($dp, 'rc=0 type=(\d+).*?\| p2 (-?[\d.]+) (-?[\d.]+) (-?[\d.]+)')) { , [double[]]@($m.Groups[2].Value, $m.Groups[3].Value, $m.Groups[4].Value) } }
function Probe($obj, [double]$D) {
    $null = Load-FLSave $Save
    $null = Set-FLTarget $obj.Id; $c = Get-FLTargetPos; Put-Near $c $D; $null = Set-FLTarget $obj.Id
    $p2 = @(P2s (Send-FL 'dockpoints'))
    $x = Get-FLPilot
    $dp2 = ($p2 | ForEach-Object { Get-FLDistance $x.Pos $_ } | Measure-Object -Minimum).Minimum
    $null = Start-FLManeuver USER_MANEUVER_DOCK dock
    $sw = [Diagnostics.Stopwatch]::StartNew(); $on = $null; $op = $null
    while ($sw.Elapsed.TotalSeconds -lt 4) {
        $y = Get-FLPilot
        if ($y -and $y.Op -eq 'dock' -and $null -eq $op) { $op = $sw.Elapsed.TotalSeconds }
        if ($y -and $y.Cruise) { $on = $sw.Elapsed.TotalSeconds; break }
    }
    '{0} centre {1:N0} m, nearest p2 {2:N0} m: op dock at {3}, cruise {4}' -f $obj.Name, (Get-FLDistance $x.Pos $c), $dp2, $op,
        $(if ($null -ne $on) { 'on at {0:N2} s' -f $on } else { 'never (4 s)' })
}
& (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Instance $Instance -Save $Save | Select-Object -Last 1
try {
    Enable-FLGodmode; $null = Load-FLSave $Save
    $st = @(Get-FLContacts -All | Where-Object { $_.Type -match '^station' -and $_.Dock } | Sort-Object Distance)[0]
    $gate = @(Get-FLContacts -All | Where-Object Type -match 'jumpgate' | Sort-Object Distance)[0]
    foreach ($o in $st, $gate) { $null = Set-FLTarget $o.Id; "--- $($o.Name) $($o.Id) at $([int]$o.Distance) m pos $((Get-FLTargetPos) -join ',')"; Send-FL 'dockpoints' }
    foreach ($D in 1500, 1800, 2100, 2400, 2700) { Probe $gate $D }
    foreach ($D in 1800, 2200, 2600, 3000) { Probe $st $D }
} finally { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue }
