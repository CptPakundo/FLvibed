# The data sweep over every data root on this PC (bundle 8 idea 4): the host-free unit tests (fltest.exe, by default the
# AddressSanitizer build, so a reader that runs past a buffer on odd data stops loudly) run once per row of
# ..\tests\unit\datasets.tsv with that root as the test install. Per row: `ok` (every test passed), `differs` (only tests the row's
# `expect` names failed: their checks are written for HD Edition 0.7.1's data; `*` = any), `FAIL` (a test outside `expect`
# failed, or the run crashed / ASan stopped it: FLvibed must survive any data), `absent` (the root is not on this PC).
# Other mods' findings are theirs: FLvibed only has to survive them, nothing is reported upstream.
# Usage (PowerShell tool): tools\test\data_sweep.ps1 [-Build testasan|test] [-Only name,name]   exit 1 on any FAIL
param([ValidateSet('testasan', 'test')][string]$Build = 'testasan', [string[]]$Only = @())
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$exe = Join-Path $root "build\$Build\fltest.exe"
if (-not (Test-Path -LiteralPath $exe)) { throw "no $exe : build it first (tools\build\buildlock.ps1 $Build)" }
if ($Build -eq 'testasan') {
    # MSVC's x86 ASan runtime DLL of the toolset build.cmd pins (MSVC_PIN; another version's DLL lacks entry points)
    $pin = [regex]::Match((Get-Content -LiteralPath (Join-Path $root 'build.cmd') -Raw), '(?m)^set MSVC_PIN=(\S+)').Groups[1].Value
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $vs = if (Test-Path -LiteralPath $vswhere) { & $vswhere -latest -products * -property installationPath } else { '' }
    $bin = if ($vs) { Get-ChildItem -Path (Join-Path $vs 'VC\Tools\MSVC') -Directory | Where-Object { $_.Name -like "$pin.*" } | Sort-Object Name -Descending |
            ForEach-Object { Join-Path $_.FullName 'bin\Hostx64\x86' } | Where-Object { Test-Path (Join-Path $_ 'clang_rt.asan_dynamic-i386.dll') } |
            Select-Object -First 1 }
    if (-not $bin) { throw 'the x86 ASan runtime (clang_rt.asan_dynamic-i386.dll) was not found: -Build test runs without it' }
    $env:PATH = "$bin;$env:PATH"
}
$rows = Get-Content -LiteralPath (Join-Path $root 'tests\unit\datasets.tsv') | Where-Object { $_ -and -not $_.StartsWith('#') } |
    ConvertFrom-Csv -Delimiter "`t"
$failed = 0
foreach ($r in $rows) {
    if ($Only.Count -and $r.name -notin $Only) { continue }
    $dir = Join-Path $root $r.root
    if (-not (Test-Path -LiteralPath (Join-Path $dir 'DATA'))) { "{0,-8} {1,-14} {2}" -f 'absent', $r.name, $r.root; continue }
    $env:FLVIBED_SWEEP_BUILTIN = '1'
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $out = & $exe $dir 2>&1 | Out-String -Stream
    $code = $LASTEXITCODE
    $failedTests = @($out | Where-Object { $_ -match '^\s*(\S+)\s+FAIL\s' } | ForEach-Object { $Matches[1] })
    $summary = ($out | Where-Object { $_ -match '^\d+ tests, ' } | Select-Object -Last 1)
    $expect = @("$($r.expect)" -split '\s+' | Where-Object { $_ })
    $unexpected = @($failedTests | Where-Object { '*' -notin $expect -and $_ -notin $expect })
    $state = if ($code -ne 0 -and $code -ne 1) { 'FAIL' } elseif ($unexpected.Count) { 'FAIL' } elseif ($failedTests.Count) { 'differs' } else { 'ok' }
    "{0,-8} {1,-14} {2} ({3:n0} s, exit {4}){5}" -f $state, $r.name, $summary, $sw.Elapsed.TotalSeconds, $code,
        $(if ($failedTests.Count) { "; failed: $($failedTests -join ' ')" })
    if ($code -ne 0 -and $code -ne 1) { $out | Select-Object -Last 15 | ForEach-Object { "         $_" } }
    if ($unexpected.Count) { "         not expected for this data: $($unexpected -join ' ')" }
    if ($state -eq 'FAIL') { $failed++ }
}
if ($failed) { "data sweep: $failed root(s) FAILED"; exit 1 }
'data sweep: no failure'
exit 0
