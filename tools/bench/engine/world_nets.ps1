# The game nets the bench carries on route 1's world (plan 3; the maintainer's no-games rule of 5 Dec 2026 and its one exception, route
# 1): each net's rows driven by press_drive.ps1 on ONE world the bench starts, parks and holds (`flbench world`, tools\bench\world.cpp:
# make, start, park, drive, check, stop), never a Freelancer.exe started as a game. The nets' own scripts (tests\game\state_fixes.ps1,
# pad_page_moves.ps1) keep their game path, refused while the no-games flag stands (their deploy.ps1 start: tools\test\nogames.ps1).
#   state_fixes  the gate's `-Row rs` (nets_reach.psd1 Nets): press_drive row rs (state_fixes.ps1 rs, the same reads and thresholds)
#   pad_moves    pad_page_moves.ps1's six rows: press_drive rows log, news, gap, final, jettison, icons (the same reads and thresholds)
# The world is made from HD Edition 0.8's install (world make: the checkout's build\release in it, no build), started on the null
# device with no sound, parked at SaveC701 (each row then loads its own save through the game's LOAD GAME: the pool, no restart), its
# writes checked at the end (world.ps1 -Op check). Each row is judged on stepped frames at fixeddt 60; a net passes when its drive exits
# 0 and every row of its rows.tsv passes (a cannot-judge row fails it: never a pass).
#   world_nets.ps1 -Instance <n> [-Nets state_fixes,pad_moves] [-Out <folder>]
# Out: world_nets\<time>\ of world_root.ps1's folder (git-ignored; research\experience is shared through a lane's junction): world.log (flbench's
# lines), <net>\run.log and rows.tsv (the drive's), verdict.tsv (net, rows, state, wall s, checks). Exit 0 every net passed; 1 a net
# failed or the run failed; 7 the world's start refused (the no-games mode without the route1_world exception).
param([Parameter(Mandatory)][string]$Instance, [string[]]$Nets = @('state_fixes', 'pad_moves'), [string]$Out = '')
$ErrorActionPreference = 'Stop'
$Nets = @($Nets | ForEach-Object { "$_" -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$carried = [ordered]@{ state_fixes = 'rs'; pad_moves = 'log,news,gap,final,jettison,icons' }
foreach ($n in $Nets) { if (-not $carried.Contains($n)) { throw "net $n is not carried on the world (carried: $($carried.Keys -join ', '))" } }
if ($Instance -notmatch '^\d{1,2}$') { throw "-Instance: a lane's numbered instance (world.ps1 checks it)" }
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$fb = Join-Path $repo 'build\bench\flbench.exe'
foreach ($f in $fb, (Join-Path $repo 'build\release\FLvibed.dll')) { if (-not (Test-Path -LiteralPath $f)) { throw "no $f (tools\build\buildlock.ps1 bench / release)" } }
. (Join-Path $PSScriptRoot 'world_root.ps1')
if (-not $Out) { $Out = Join-Path (Get-FLScratchRoot $repo) ("world_nets\{0:yyyyMMdd_HHmmss}" -f (Get-Date)) }
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
if ($Out -match '[\r\n]') { throw '-Out: one line' }
$lines = @('load', 'make 1', 'clock -', 'start 0', 'clock start', 'park 0 SaveC701.fl', 'clock park')
foreach ($n in $Nets) { $lines += "drive 0 $($carried[$n]) $(Join-Path $Out $n)"; $lines += "clock $n" }
$lines += 'check 0', 'load', 'stop 0'
$script = Join-Path $Out 'nets.world'
[IO.File]::WriteAllLines($script, $lines)
$wlog = Join-Path $Out 'world.log'
$t0 = [Diagnostics.Stopwatch]::StartNew()
& $fb world $script --instance $Instance 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $wlog | Out-Null
$code = $LASTEXITCODE
$all = $t0.Elapsed.TotalSeconds
$text = [IO.File]::ReadAllText($wlog)
$rows = [Collections.Generic.List[string]]::new()
$failed = 0
foreach ($n in $Nets) {
    $m = [regex]::Match($text, "(?m)^drive 0 $([regex]::Escape($carried[$n])) \(exit (\d+), ([\d.]+) s wall\)")
    $tsv = Join-Path (Join-Path $Out $n) 'rows.tsv'
    $got = if (Test-Path -LiteralPath $tsv) { @(Import-Csv -LiteralPath $tsv -Delimiter "`t") } else { @() }
    $want = @($carried[$n] -split ',')
    $why = @()
    if (-not $m.Success) { $why += 'no drive line (the run ended before it)' } elseif ($m.Groups[1].Value -ne '0') { $why += "the drive exited $($m.Groups[1].Value)" }
    foreach ($r in $want) {
        $row = $got | Where-Object { $_.row -eq $r } | Select-Object -First 1
        if (-not $row) { $why += "row ${r}: no line" } elseif ($row.state -ne 'pass') { $why += "row ${r}: $($row.state) ($($row.why))" }
    }
    $checks = ($got | Measure-Object -Property checks -Sum).Sum
    $state = if ($why.Count) { 'FAIL' } else { 'PASS' }
    if ($why.Count) { $failed++ }
    $wall = if ($m.Success) { $m.Groups[2].Value } else { '' }
    $rows.Add("$n`t$($carried[$n])`t$state`t$wall`t$checks`t$($why -join '; ')")
    "world net {0}: {1} ({2} checks, {3} s wall; rows {4}){5}" -f $n, $state, $checks, $wall, $carried[$n], $(if ($why.Count) { ": $($why -join '; ')" } else { '' })
}
[IO.File]::WriteAllText((Join-Path $Out 'verdict.tsv'), "net`trows`tstate`twall_s`tchecks`twhy`n" + (($rows -join "`n") + "`n"))
foreach ($k in 'start', 'park') { $c = [regex]::Match($text, "(?m)^clock ${k}: ([\d.]+) s wall"); if ($c.Success) { "world ${k}: $($c.Groups[1].Value) s wall" } }
foreach ($l in @([regex]::Matches($text, '(?m)^(load: .*|check w\S+ .*)$') | ForEach-Object { $_.Groups[1].Value })) { "  $l" }
"world nets: flbench exit $code, $([math]::Round($all, 1)) s wall in all; $Out"
if ($code -eq 7) { exit 7 }
if ($code -or $failed) { exit 1 }
exit 0
