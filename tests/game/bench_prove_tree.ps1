# Killing `flbench prove` ends its whole tree (326_ "PROOFS 2"; tools\bench\classic\install.cpp RunHeld). No game.
# `flbench prove --tree-test <pid file>` runs the same detached start (nofocus.h lock 1) and the same job as `flbench prove`, its
# script the stand-in tests\game\bench_prove_tree_child.ps1, which builds prove_game.ps1's tree the same ways: a walk by Start-Process,
# a "game" (ping.exe waiting) by the walks' own CreateProcess. Two cases, each a fresh tree:
#   outer:    the flbench process this script started is killed (as a caller's timeout or a user's stop does)
#   detached: the detached flbench child (WMI's, lock 1) is killed
# Each passes when, within 15 s, none of the tree is left: the detached child, the script, the walk, the game.
#   tests\game\bench_prove_tree.ps1 [-Out <folder>]
# Exit 0 pass; 1 a process left (each named); 5 the run could not run (no bench build, the tree never built).
param([string]$Out = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$exe = Join-Path $root 'build\bench\flbench.exe'
if (-not (Test-Path -LiteralPath $exe)) { Write-Output "bench_prove_tree: missing $exe (tools\build\buildlock.ps1 bench)"; exit 5 }
if (-not $Out) { $Out = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }) ('logs\prove_tree_' + (Get-Date -Format 'yyyyMMdd_HHmmss')) }   # (the local state)
New-Item -ItemType Directory -Force $Out | Out-Null
$fail = 0
foreach ($case in 'outer', 'detached') {
    $pf = Join-Path $Out "$case.pids.txt"
    Remove-Item -LiteralPath $pf -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath $exe -ArgumentList @('prove', '--tree-test', ('"' + $pf + '"')) -NoNewWindow -PassThru `
        -RedirectStandardOutput (Join-Path $Out "$case.stdout.txt") -RedirectStandardError (Join-Path $Out "$case.stderr.txt")
    $t0 = Get-Date
    while (-not ((Test-Path -LiteralPath $pf) -and @(Get-Content -LiteralPath $pf | Where-Object { $_ -match '^game \d+' }).Count) -and
           -not $p.HasExited -and ((Get-Date) - $t0).TotalSeconds -lt 60) { Start-Sleep -Milliseconds 250 }
    $pids = [ordered]@{}
    if (Test-Path -LiteralPath $pf) { foreach ($l in Get-Content -LiteralPath $pf) { if ($l -match '^(\w+) (\d+)') { $pids[$Matches[1]] = [int]$Matches[2] } } }
    # the detached child: an flbench.exe running this pid file's tree test, not the one started here
    $kid = @(Get-CimInstance Win32_Process -Filter "Name = 'flbench.exe'" | Where-Object { $_.ProcessId -ne $p.Id -and $_.CommandLine -like "*--tree-test*$pf*" })
    if ($kid.Count -eq 1) { $pids['detached'] = [int]$kid[0].ProcessId }
    if (-not $pids['game'] -or -not $pids['detached']) {
        Write-Output "bench_prove_tree $case`: the tree was not built ($(($pids.GetEnumerator() | ForEach-Object { "$($_.Key) $($_.Value)" }) -join ', '); flbench exited: $($p.HasExited)); $(Get-Content -LiteralPath (Join-Path $Out "$case.stderr.txt") -Raw)"
        foreach ($v in $pids.Values) { Stop-Process -Id $v -Force -ErrorAction SilentlyContinue }
        Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
        exit 5
    }
    $victim = if ($case -eq 'outer') { $p.Id } else { $pids['detached'] }
    Stop-Process -Id $victim -Force
    $t1 = Get-Date
    do {
        Start-Sleep -Milliseconds 250
        $left = @($pids.GetEnumerator() | Where-Object { Get-Process -Id $_.Value -ErrorAction SilentlyContinue })
    } while ($left.Count -and ((Get-Date) - $t1).TotalSeconds -lt 15)
    if ($left.Count) {
        $fail++
        Write-Output "bench_prove_tree $case`: FAIL: killed pid $victim; left after 15 s: $(($left | ForEach-Object { "$($_.Key) $($_.Value)" }) -join ', ')"
        foreach ($x in $left) { Stop-Process -Id $x.Value -Force -ErrorAction SilentlyContinue }
    } else {
        Write-Output ("bench_prove_tree {0}: PASS: killed pid {1}; the tree ({2}) gone in {3:N1} s" -f $case, $victim,
            (($pids.GetEnumerator() | ForEach-Object { "$($_.Key) $($_.Value)" }) -join ', '), ((Get-Date) - $t1).TotalSeconds)
    }
    Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
}
exit $(if ($fail) { 1 } else { 0 })
