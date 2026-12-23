# One game net's OWN script on route 1's world (plan 3; lane fastgate, 9 Dec 2026: the maintainer's 6 Dec "Verification and nets are
# taking a very long time. How do we make them go faster?"). Run only by flbench's verbs `net` / `nets` (tools\bench\world.cpp), on a
# world it started and holds; no game is started here, so no no-games check is passed (the world's start passed it, purpose route1_world).
# The command is the gate's own: tools\test\nets_reach.psd1 Nets[<net>] (or WorldNets: the world's alone), {I} = the world's name; its script
# (tests\game\<net>.ps1, the file the game path runs) runs in this process under the harness's world mode (tools\test\harness\
# flworld.ps1: the world's frames are its clock, its deploy start loads the save on the world and sets the size with the game's own
# SetupScreen, no frames are taken). What the world cannot carry is refused by name, never run as another check.
#   world_net.ps1 -Instance <n> -World w<n>_<k> -WorldPid <pid> -Net <name> -Out <folder> [-Sizes <w>x<h>[,...]] [-Rows <row>[,...]]
# -Sizes: only those of the net's sizes, added as the net's own -Sizes in its own form ('W, H' for the scripts that take that); a main
# menu at another size is a cold start the net asks (flworld.ps1 Restart-FLWorld). -Rows: only those rows, as the net's own -Row.
# Out: <Out>\run.log (the net's output), the net's run folder under <Out>\<its runs folder> (FLVIBED_WORLD_OUT), verdict.tsv (net, sizes,
# exit, wall s, frames, game s, x of 1x). Exit: the net's own (0 pass, 1 a check failed), 1 when it could not run.
param([Parameter(Mandatory)][string]$Instance, [Parameter(Mandatory)][string]$World, [Parameter(Mandatory)][int]$WorldPid,
      [Parameter(Mandatory)][string]$Net, [Parameter(Mandatory)][string]$Out, [string]$Sizes = '', [string]$Rows = '')
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if ($World -cnotmatch "^w$([regex]::Escape($Instance))_\d{1,2}$") { throw "REFUSED: -World '$World' is not a world of instance $Instance (w<instance>_<k>)" }
$map = Import-PowerShellDataFile (Join-Path $repo 'tools\test\nets_reach.psd1')
$cmd = if ($map.Nets.ContainsKey($Net)) { "$($map.Nets[$Net])" } elseif ($map.WorldNets.ContainsKey($Net)) { "$($map.WorldNets[$Net])" }
       else { throw "net $Net is in no Nets or WorldNets line of tools\test\nets_reach.psd1" }
if ($cmd -notmatch '^tests\\game\\\w+\.ps1\b' -or $cmd -notmatch '\{I\}') { throw "net ${Net}: '$cmd' is not a game net (tests\game\<script> -Instance {I})" }
$cmd = $cmd.Replace('{I}', $World)
if ($Sizes) {
    if ($Sizes -notmatch '^\d{3,4}x\d{3,4}(,\d{3,4}x\d{3,4})*$') { throw "-Sizes <w>x<h>[,<w>x<h>], got '$Sizes'" }
    if ($cmd -match '\s-Sizes\b') { throw "net ${Net}: its gate command names its sizes ('$cmd'): no -Sizes here" }
    $script0 = ($cmd -split '\s+')[0]
    $form = [regex]::Match([IO.File]::ReadAllText((Join-Path $repo $script0)), "\[string\[\]\]\`$Sizes\s*=\s*@\('(\d+)(x|, )").Groups[2].Value
    $list = @($Sizes -split ',' | ForEach-Object { if ($form -eq ', ') { "'$($_ -replace 'x', ', ')'" } else { $_ } })
    $cmd += " -Sizes $($list -join ',')"
}
# -Rows: only those of the net's rows (its own -Row; a net whose rows a world carries only in part, hud_modules: the gate names them)
if ($Rows) {
    if ($Rows -notmatch '^[a-z0-9]+(,[a-z0-9]+)*$') { throw "-Rows <row>[,<row>], got '$Rows'" }
    if ($cmd -match '\s-Row\b') { throw "net ${Net}: its gate command names its rows ('$cmd'): no -Rows here" }
    if ([IO.File]::ReadAllText((Join-Path $repo ($cmd -split '\s+')[0])) -notmatch '\[string\[\]\]\$Row\b') { throw "net ${Net}: its script takes no -Row" }
    $cmd += " -Row $Rows"
}
# the design bench's scene takes (tests\game\scene_take.ps1, at each frame grab) are off: a world draws nothing, and the library is the
# shared research\experience\bench\scenes (9 Dec: base_pages / nn_pages on worlds wrote empty run indexes into it)
if ([IO.File]::ReadAllText((Join-Path $repo ($cmd -split '\s+')[0])) -match '\[string\]\$Scenes\b' -and $cmd -notmatch '\s-Scenes\b') { $cmd += ' -Scenes off' }
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$log = Join-Path $Out 'run.log'
$env:FLVIBED_WORLD = $World; $env:FLVIBED_WORLD_PID = "$WorldPid"; $env:FLVIBED_INSTANCE = $World; $env:FLVIBED_WORLD_OUT = $Out
# the world mode's checks first (the parent, the pid, the world's exe): a refusal there runs no net
. (Join-Path $repo 'tools\test\harness\flctl.ps1')
. (Join-Path $repo 'tools\test\harness\flsub.ps1')
Set-FLWorldHold
$f0 = [int]([regex]::Match((Send-FL 'engine state'), '\bframes=(\d+)').Groups[1].Value)
"world net $Net on $World (pid $WorldPid, now $(Get-FLWorldRender)): $cmd; fixeddt: $(Send-FL 'fixeddt 60')" | Tee-Object -FilePath $log
$t0 = [Diagnostics.Stopwatch]::StartNew()
$code = 1
try {
    # (the map's own text, this checkout's file: its script by path from the root, its arguments as the gate passes them)
    $parts = $cmd -split '\s+', 2
    $sb = [scriptblock]::Create("& '$((Join-Path $repo $parts[0]) -replace "'", "''")' $($parts[1])")
    & $sb *>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $log -Append | Out-Null
    $code = if ($null -eq $LASTEXITCODE) { 0 } else { $LASTEXITCODE }   # (a net that ends without `exit` passed)
} catch { "world net ${Net}: the run stopped: $($_.Exception.Message)" | Tee-Object -FilePath $log -Append; $code = 1 }
$wall = $t0.Elapsed.TotalSeconds
try { if (-not $global:FLWorldHeld) { Set-FLWorldHold } } catch { "world net ${Net}: the world not held again: $_" | Tee-Object -FilePath $log -Append; $code = 1 }
$f1 = [int]([regex]::Match((Send-FL 'engine state'), '\bframes=(\d+)').Groups[1].Value)
$frames = if ($global:FLWorldRestarts) { $global:FLWorldFrames } else { $f1 - $f0 }   # (a restarted game counts anew: then the net's stepped frames)
$game = $frames / 60.0
$x = if ($wall -gt 0) { $game / $wall } else { 0 }
[IO.File]::WriteAllText((Join-Path $Out 'verdict.tsv'), "net`tsizes`texit`twall_s`tframes`tgame_s`tx_of_1x`n$Net`t$(if ($Sizes) { $Sizes } else { 'the gate''s' })$(if ($Rows) { " rows $Rows" })`t$code`t$([math]::Round($wall, 1))`t$frames`t$([math]::Round($game, 1))`t$([math]::Round($x, 1))`n")
"world net {0}: exit {1}, {2:N1} s wall, {3} frames = {4:N1} s of 1x game time (x{5:N1}); {6}" -f $Net, $code, $wall, $frames, $game, $x, $Out | Tee-Object -FilePath $log -Append
if ($global:FLWorldRestarts) { "world $World started again $global:FLWorldRestarts time(s) by the net (flbench: world.cpp Restart), now pid $global:FLWorldPid" | Tee-Object -FilePath $log -Append }
exit $code
