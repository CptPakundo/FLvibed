# The launch check of one install (docs\compatibility\hde_upstream_research.md "What a second install needs", docs\compatibility.tsv): a background start of the
# release build, the main menu reached, every Freelancer.exe symbol resolved, both logics started, the plugin list logged, no
# crash block; a frame of the menu in research\experience\runs\launch_check\<instance>_<stamp>. The game is closed after.
# Prints what it read; exit 1 on a failure.
# Usage (PowerShell tool): tests\game\launch_check.ps1 -Instance hde_upstream [-NoBuild]
# A lane deploys only to its own instance (deploy.ps1): the shared instances (hde_upstream, vanilla11, ...) from the main checkout.
param([Parameter(Mandatory)][string]$Instance, [switch]$NoBuild)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
$deploy = Join-Path $root 'tools\test\deploy.ps1'
$dir = Join-Path $root ("research\experience\runs\launch_check\{0}_{1:yyyyMMdd_HHmmss}" -f $Instance, (Get-Date))
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }
function Log-Of([string]$name) { $p = Join-Path (Get-FLInstallDir) "EXE\$name"; if (Test-Path -LiteralPath $p) { Get-Content -LiteralPath $p -Raw } else { '' } }

try {
    $crashBefore = Log-Of 'FLvibed_crash.log'
    $start = @{ Background = $true; Release = $true; Instance = $Instance; Modules = @('subtitles', 'controller') }
    if ($NoBuild) { $start.NoBuild = $true }
    & $deploy @start | Select-Object -Last 1
    $log = Log-Of 'FLController.log'
    $sym = [regex]::Match($log, 'host: Freelancer\.exe symbols: (\d+) v1\.1, (\d+) found by signature, (\d+) unresolved')
    Check ($sym.Success -and $sym.Groups[3].Value -eq '0') ("exe symbols: " + $(if ($sym.Success) { $sym.Value.Substring(6) } else { 'no line' }))
    $started = [regex]::Matches($log, 'FLvibed [\d.]+: logic started')
    Check ($started.Count -ge 1) "logic started ($($started.Count))"
    $plugins = [regex]::Matches($log, '(?m)^\[[\d:.]+\] plugin \d+: (.+)$')
    Check ($plugins.Count -ge 1) "plugin list: $($plugins.Count) entries"
    $plugins | ForEach-Object { "     $($_.Groups[1].Value.Trim())" }
    $named = [regex]::Matches($log, '(?m)^\[[\d:.]+\] (?:plugin \d+|exe): (.+)$') | ForEach-Object { $_.Groups[1].Value }
    Check (-not ($named -match '[\\/:]\S')) 'the plugin and exe lines name no folder'
    Check ((Log-Of 'FLvibed_crash.log') -eq $crashBefore) 'no crash block'
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    Save-FLShot -Name 'menu' -Dir $dir
    Copy-Item -LiteralPath (Join-Path (Get-FLInstallDir) 'EXE\FLController.log') -Destination $dir
} finally {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
}
if ($bad.Count) { "launch check $Instance FAILED: $($bad -join '; ')"; exit 1 }
"launch check $Instance passed"
