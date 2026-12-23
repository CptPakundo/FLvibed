# instance_guard_selftest.ps1 - deploy.ps1's instance guard (fldata.ps1 Get-FLInstanceMissingIni) on scratch folders; starts no game.
# A numbered instance whose EXE lacks an ini the main install's EXE has is refused (instance 21 lacked freelancer.ini: the game showed
# "Unable to read Freelancer config file" and exited; 30 Nov 2026). Also reads the real instances (no write) and lists the incomplete ones.
#   tools\test\instance_guard_selftest.ps1        exit 0 = PASS
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
. (Join-Path $root 'tools\test\fldata.ps1')
$bad = 0
function Check([bool]$ok, [string]$what, [string]$detail = '') { if ($ok) { "ok   $what" } else { $script:bad++; "FAIL $what $detail" } }
$tmp = Join-Path ([IO.Path]::GetTempPath()) ("flguard_" + [guid]::NewGuid().ToString('N').Substring(0, 8))
try {
    $main = Join-Path $tmp 'main\EXE'; $inst = Join-Path $tmp 'inst\EXE'
    $null = New-Item -ItemType Directory -Force $main, $inst
    foreach ($n in 'freelancer.ini', 'dacom.ini', 'Freelancer.exe') { Set-Content (Join-Path $main $n) 'x' }
    foreach ($n in 'freelancer.ini', 'dacom.ini', 'Freelancer.exe', 'extra.ini') { Set-Content (Join-Path $inst $n) 'x' }
    Check (@(Get-FLInstanceMissingIni $main $inst).Count -eq 0) 'complete instance (and an extra ini of its own): nothing missing'
    Rename-Item (Join-Path $inst 'freelancer.ini') 'freelancer.ini.off'
    $m = @(Get-FLInstanceMissingIni $main $inst)
    Check ($m.Count -eq 1 -and $m[0] -eq 'freelancer.ini') 'freelancer.ini renamed: named as missing' ($m -join ',')
    Remove-Item (Join-Path $inst 'dacom.ini')
    $m = @(Get-FLInstanceMissingIni $main $inst)
    Check ($m.Count -eq 2) 'a second ini gone: both named' ($m -join ',')
    Check (@(Get-FLInstanceMissingIni (Join-Path $tmp 'nowhere') $inst).Count -eq 0) 'no main EXE: nothing to compare (no false refusal)'
} finally { Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue }
$mainExe = Join-Path $script:FLDataRoot 'Install\Freelancer HD Edition\EXE'
$incomplete = @()
foreach ($d in Get-ChildItem (Join-Path $script:FLDataRoot 'Install\instances') -Directory | Where-Object { $_.Name -match '^\d+$' }) {
    $e = Join-Path $d.FullName 'Freelancer HD Edition\EXE'
    if (Test-Path -LiteralPath $e) { $m = @(Get-FLInstanceMissingIni $mainExe $e); if ($m.Count) { $incomplete += "$($d.Name): $($m -join ', ')" } }
}
Check ($incomplete.Count -eq 0) 'every numbered instance on disk is complete' ($incomplete -join '; ')
if ($bad) { "FAIL: $bad"; exit 1 } else { 'PASS'; exit 0 }
