# bench_prove_tree_child.ps1 - the stand-in for prove_game.ps1 in `flbench prove --tree-test <pid file>` (tests\game\bench_prove_tree.ps1;
# no game). It builds the tree prove_game.ps1 builds, the same ways: this script (depth 0) starts a walk with Start-Process
# -NoNewWindow (as prove_game.ps1 starts e3_flight.ps1 / e1_walk.ps1), the walk (depth 1) starts a "game" with E0Watch's plain
# CreateProcess (tools\bench\engine\e0_watch.cs, as the walks start Freelancer.exe; the stand-in is ping.exe waiting). Each
# writes "<role> <pid> in-job <True|False>" to the pid file (IsProcessInJob, any job), then waits (at most 10 min; the test kills
# the tree long before).
param([Parameter(Mandatory)][string]$PidFile, [int]$Depth = 0)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition 'using System; using System.Runtime.InteropServices; public static class TreeJob { [DllImport("kernel32.dll")] public static extern bool IsProcessInJob(IntPtr p, IntPtr j, out bool r); }'
function InJob([Diagnostics.Process]$p) { $r = $false; [void][TreeJob]::IsProcessInJob($p.Handle, [IntPtr]::Zero, [ref]$r); $r }
if ($Depth -eq 0) {
    Add-Content -LiteralPath $PidFile "script $PID in-job $(InJob (Get-Process -Id $PID))"
    $p = Start-Process -FilePath (Get-Process -Id $PID).Path -NoNewWindow -PassThru -ArgumentList @('-NoProfile', '-NonInteractive', '-File',
        ('"' + $PSCommandPath + '"'), '-PidFile', ('"' + $PidFile + '"'), '-Depth', '1')
    Add-Content -LiteralPath $PidFile "walk $($p.Id) in-job $(InJob $p)"
    $p.WaitForExit(600000) | Out-Null
} else {
    Add-Type -Path (Join-Path $PSScriptRoot '..\..\tools\bench\engine\e0_watch.cs')
    $g = [E0Watch]::StartNoWindow((Join-Path $env:SystemRoot 'System32\PING.EXE'), '-n 600 127.0.0.1')
    Add-Content -LiteralPath $PidFile "game $g in-job $(InJob (Get-Process -Id $g))"
    Start-Sleep -Seconds 600
}
