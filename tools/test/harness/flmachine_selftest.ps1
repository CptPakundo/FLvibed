# Self-test of tools\test\harness\flmachine.ps1 (audit 172_ idea 1): the load sample sees other processes' CPU, the quiet wait
# says yes on a calm limit and no on a busy machine, the noisy stamp reads back, and the recorders still parse.
# No game. A few seconds of two busy processes (load the test itself makes).
# Usage (PowerShell tool): tools\test\harness\flmachine_selftest.ps1     exit 0 = PASS, 1 = FAIL.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'flmachine.ps1')
$fails = 0
function Check([string]$what, [bool]$ok) { Write-Host ("  {0}  {1}" -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what); if (-not $ok) { $script:fails++ } }
Write-Host 'stamp:'
Check 'Format-FLLoad: machine=2.1c' ((Format-FLLoad ([pscustomobject]@{ cores = 2.14 })) -eq 'machine=2.1c')
Check 'Test-FLNoisy: 4.5c is noisy' (Test-FLNoisy 'SUCCESS total 300 s machine=4.5c')
Check 'Test-FLNoisy: 2.1c is not' (-not (Test-FLNoisy 'SUCCESS total 300 s machine=2.1c'))
Check 'Test-FLNoisy: no stamp is not (old rows)' (-not (Test-FLNoisy 'SUCCESS total 300 s'))
Check 'Test-FLNoisy: a custom limit' (Test-FLNoisy 'x machine=2.1c' -QuietCores 2.0)
Write-Host 'load and wait:'
$quiet = Wait-FLMachineQuiet -Minutes 0.5 -QuietCores 1000 -SampleSec 1
Check 'Wait-FLMachineQuiet: a limit of 1000 cores is calm' $quiet
$burn = 1..2 | ForEach-Object { Start-Process -FilePath (Get-Process -Id $PID).Path -ArgumentList '-NoProfile', '-Command', '$t=[Diagnostics.Stopwatch]::StartNew(); while ($t.Elapsed.TotalSeconds -lt 8) {}' -WindowStyle Hidden -PassThru }
try {
    Start-Sleep -Milliseconds 800
    $s = Start-FLMachineSample; Start-Sleep -Seconds 3; $m = Stop-FLMachineSample $s
    Write-Host ("  (two busy processes: {0:N2} cores, top {1})" -f $m.cores, $m.top)
    Check 'Stop-FLMachineSample: two busy processes read at least 1.2 cores' ($m.cores -ge 1.2)
    $script:FLMachineLastBusy = ''
    $r = Wait-FLMachineQuiet -Minutes 0.03 -QuietCores 0.5 -SampleSec 1
    Check 'Wait-FLMachineQuiet: false while busy (limit 0.5 cores)' (-not $r)
    Check 'Wait-FLMachineQuiet: names the last busy reading' ([bool]$script:FLMachineLastBusy)
} finally { $burn | Stop-Process -Force -ErrorAction SilentlyContinue }
Write-Host 'the recorders parse:'
$root = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
foreach ($f in 'tools\build\fingerprint.ps1', 'tests\game\route_eta.ps1', 'tools\test\harness\flleg.ps1', 'tools\test\harness\flctl.ps1') {
    $e = $null; $null = [Management.Automation.Language.Parser]::ParseFile((Join-Path $root $f), [ref]$null, [ref]$e)
    Check "$f parses" (-not $e.Count)
}
if ($fails) { Write-Host "FAIL: $fails check(s)"; exit 1 }
Write-Host 'PASS'
