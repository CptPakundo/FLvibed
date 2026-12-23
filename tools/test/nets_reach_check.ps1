# nets_reach_check.ps1 - list every tracked file that matches no rule of nets_reach.psd1 (21 Nov 2026).
# Why: an unmapped path makes nets.ps1 -Changed run the FULL gate (fails closed, by design); a reach map with gaps turned small
# changes into hours of test time. Keep the map complete: run this after adding files or folders, add a rule for what it prints.
#   pwsh -File <FLvibed>\tools\test\nets_reach_check.ps1 [-Repo <worktree>] [-ReachFile <psd1>]
# Exit: 0 = every tracked file matches a rule; 1 = some do not (printed, one per line) or git failed.
# (The matching is nets.ps1's own: forward slashes, PowerShell -like on every glob of a rule, none of its Not globs.)
param([string]$Repo, [string]$ReachFile)
$ErrorActionPreference = 'Stop'
if (-not $Repo) { $Repo = Split-Path (Split-Path $PSScriptRoot -Parent) }
if (-not $ReachFile) { $ReachFile = Join-Path $PSScriptRoot 'nets_reach.psd1' }
$map = Import-PowerShellDataFile $ReachFile
$files = @(& git -C $Repo ls-files 2>&1)
if ($LASTEXITCODE -ne 0) { Write-Output "STOP: git ls-files failed: $($files | Select-Object -First 1)"; exit 1 }
$bad = @(foreach ($f in $files) {
    $n = "$f" -replace '\\', '/'
    $hit = $false
    foreach ($r in $map.Rules) {
        if (@($r.Globs | Where-Object { $n -like $_ }).Count -and -not @($r.Not | Where-Object { $_ -and $n -like $_ }).Count) { $hit = $true; break }
    }
    if (-not $hit) { $n }
})
foreach ($b in $bad) { Write-Output $b }
Write-Output ("{0} tracked file(s), {1} unmapped" -f $files.Count, $bad.Count)
if ($bad.Count) { exit 1 } else { exit 0 }
