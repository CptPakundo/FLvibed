# The game nets on route 1's worlds in one command (lane fastgate, 9 Dec 2026; the maintainer's 6 Dec "How do we make them go faster?"):
# makes the worlds from the instance (the checkout's build\release deployed to it), starts each at the size its nets need, runs each net's
# OWN gate command (tools\test\nets_reach.psd1 Nets) through `flbench world nets` (tools\bench\world.cpp; the harness's world mode,
# tools\test\harness\flworld.ps1 and world_net.ps1), the worlds at once, then stops them. A net that writes a save the game reads only at
# its start (ship_buy_pad's fixtures), or asks a cold start, starts its world again inside the run (flworld.ps1 Restart-FLWorld). Prints each net's verdict, its wall time on its world
# and its last 1x time in a gate log (..\.flvibed\logs\nets_*.log: the newest END line of the same command), then the whole wall time.
#   tools\test\harness\world_gate.ps1 -Instance <n> [-Nets info_compare,nn_pages,...] [-Out <folder>]
# Never a gate: features-first (6 Dec) keeps it a tool for proving a change; its verdicts are the nets' own. Instance: the lane's own
# (never 41-44, the gate pool's). Out: world_gate\<time>\ of tools\bench\engine\world_root.ps1's folder (git-ignored): worlds.txt (the verbs), world.log (flbench's
# lines), each net's folder (run.log, verdict.tsv), summary.tsv. Exit 0 every net passed, 1 a net failed or the run failed.
param([Parameter(Mandatory)][ValidatePattern('^\d{1,2}$')][string]$Instance, [string[]]$Nets = @(), [string]$Out = '')
$ErrorActionPreference = 'Stop'
if ([int]$Instance -in 41..44) { throw "instance $Instance is the gate pool's (41-44): name the lane's own" }
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$fb = Join-Path $repo 'build\bench\flbench.exe'
if (-not (Test-Path -LiteralPath $fb)) { throw "no bench at $fb (tools\build\buildlock.ps1 bench)" }
# The worlds and what each carries, balanced on the 9 Dec times (scratch\wn\a7: base_4k 339 s, base_hd 172, nn_pages 153, ship_buy_pad
# 125 with its restart, info_compare 110, menu_pages 20-23 a size, dealer_focus 18). A menu walk goes first on a world started at its
# size (else the net's deploy starts the world again at it). hud_modules: the rows a render-off world carries (#rows). Not subs, hud,
# hooks (a game without the controller, whose channel drives a world: flworld.ps1 refuses it); not reset (the null device's Reset
# cannot fail: it passed on a world started render=1 device=real, scratch\wn\g4, but drawing at 3840x2160 made info_compare 590 s
# instead of 50); not loadswitch (the load screen's own frames count 0 on a world, drawing or not: open).
$plan = [ordered]@{
    0 = @{ Size = '3840x2160'; Nets = @('base_4k') }
    1 = @{ Size = '1280x800';  Nets = @('menu_pages@1280x800', 'base_hd') }
    2 = @{ Size = '3840x2160'; Nets = @('info_compare', 'nn_pages', 'dealer_focus', 'hud_modules#pad,nnpad,measure,dealer,idle,classic') }
    3 = @{ Size = '3840x2160'; Nets = @('menu_pages@3840x2160', 'ship_buy_pad', 'state_fixes', 'pad_moves') }
}
$map = Import-PowerShellDataFile (Join-Path $repo 'tools\test\nets_reach.psd1')
$known = @($plan.Values | ForEach-Object { $_.Nets } | ForEach-Object { ($_ -split '[@#]')[0] } | Select-Object -Unique)
foreach ($n in $known) { if (-not $map.Nets.Contains($n)) { throw "world_gate: '$n' is not a net of nets_reach.psd1 Nets" } }
if ($Nets) {
    $bad = @($Nets | Where-Object { $_ -notin $known })
    if ($bad) { throw "world_gate: not carried on worlds: $($bad -join ', ') (carried: $($known -join ', '))" }
    foreach ($k in @($plan.Keys)) { $plan[$k].Nets = @($plan[$k].Nets | Where-Object { ($_ -split '[@#]')[0] -in $Nets }) }
}
$ks = @($plan.Keys | Where-Object { $plan[$_].Nets.Count })
if (-not $ks) { throw 'world_gate: no net to run' }
. (Join-Path $repo 'tools\bench\engine\world_root.ps1')
if (-not $Out) { $Out = Join-Path (Get-FLScratchRoot $repo) "world_gate\$(Get-Date -Format yyyyMMdd_HHmmss)" }
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$verbs = [Collections.Generic.List[string]]::new()
$verbs.Add("# world_gate.ps1 $(Get-Date -Format s): the worlds 0..$(($ks | Measure-Object -Maximum).Maximum)")
$verbs.Add("make $(($ks | Measure-Object -Maximum).Maximum + 1)")
foreach ($k in $ks) { $verbs.Add("start $k size=$($plan[$k].Size)$(if ($plan[$k].Opts) { " $($plan[$k].Opts)" })") }
$verbs.Add('nets ' + (($ks | ForEach-Object { "${_}:$($plan[$_].Nets -join '+')" }) -join ' ') + " $Out")
$verbs.Add('stop all')
$script = Join-Path $Out 'worlds.txt'
[IO.File]::WriteAllLines($script, $verbs)
$sw = [Diagnostics.Stopwatch]::StartNew()
& $fb world $script --instance $Instance *>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath (Join-Path $Out 'world.log') | Where-Object { $_ -match '^(> |= |start \d|net \d|nets:|stop )' } | ForEach-Object { $_.Substring(0, [Math]::Min(200, $_.Length)) }
$code = $LASTEXITCODE
$wall = $sw.Elapsed.TotalSeconds
# each net's last 1x time: the newest gate log's END line of its command (any instance), when there is one
$logs = @(Get-ChildItem (Join-Path (Split-Path $repo -Parent) '.flvibed\logs') -Filter 'nets_*.log' -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
function Old-Time([string]$net) {
    $re = '^\[[^\]]+\] END\s+' + ([regex]::Escape("$($map.Nets[$net])") -replace '\\\{I}', '\d+') + '\s+exit=0\s+([\d.]+) min'
    foreach ($l in $logs) { $m = Select-String -LiteralPath $l.FullName -Pattern $re | Select-Object -Last 1; if ($m) { return [double]$m.Matches[0].Groups[1].Value * 60 } }
    $null
}
$rows = foreach ($v in Get-ChildItem $Out -Recurse -Filter 'verdict.tsv' -File | Where-Object { $_.Directory.Parent.FullName -eq $Out }) {
    $f = (Get-Content -LiteralPath $v.FullName)[1] -split "`t"
    $old = Old-Time $f[0]
    [pscustomobject]@{ net = $f[0]; sizes = $f[1]; exit = $f[2]; world_s = [double]$f[3]; old_1x_s = $old; folder = $v.Directory.Name }
}
$rows = @($rows | Sort-Object folder)
$rows | Format-Table -AutoSize | Out-String -Width 200
($rows | ConvertTo-Csv -Delimiter "`t") -replace '"', '' | Set-Content -LiteralPath (Join-Path $Out 'summary.tsv')
"world gate: {0} net run(s) on {1} world(s), {2:N0} s wall (make, starts and stop included); flbench exit {3}; {4}" -f $rows.Count, $ks.Count, $wall, $code, $Out
exit $(if ($code -eq 0) { 0 } else { 1 })
