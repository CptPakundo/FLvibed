# Which lines of the mod the game-free tests run (164_ idea 1, 17 Nov 2026): runs build\test\fltest.exe under Visual Studio's
# own coverage collector (Microsoft.CodeCoverage.Console, installed with VS 2026 Community; dynamic instrumentation of the
# 32-bit test exe, no build change; clang's coverage has no 32-bit runtime) and writes, beside the exe:
#   build\test\coverage.cobertura.xml   the collector's report
#   build\test\coverage.txt             per module and per file: lines run / not run; then the 30 largest functions the tests
#                                       never enter (by lines). A list of what is not run, no target: a percentage invites
#                                       chasing numbers (the idea's own critique). Paths relative to the checkout.
# Only sources the test exe compiles appear (build.cmd :testsources); a file the tests never compile is not "0 %", it is absent.
# The collector's telemetry is off (DOTNET_COVERAGE_TELEMETRY_OPTOUT=1, as its docs give). Game-free, about 10 s plus the build.
# Usage (PowerShell): tools\test\testcov.ps1 [-NoBuild] [-Top <n>]   exit = the tests' exit code (1 when the collector is missing)
param([switch]$NoBuild, [int]$Top = 30)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:DOTNET_COVERAGE_TELEMETRY_OPTOUT = '1'
$env:DOTNET_CLI_TELEMETRY_OPTOUT = '1'

# the collector: under the Visual Studio that build.cmd uses (vswhere), the 2026 layout
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = if (Test-Path $vswhere) { & $vswhere -latest -products * -property installationPath } else { '' }
$cc = if ($vs) { Join-Path $vs 'Common7\IDE\Extensions\Microsoft\CodeCoverage.Console\Microsoft.CodeCoverage.Console.exe' } else { '' }
if (-not $cc -or -not (Test-Path $cc)) { Write-Output "testcov: Microsoft.CodeCoverage.Console.exe not found under the latest Visual Studio ($vs)"; exit 1 }

if (-not $NoBuild) {
    & (Join-Path $PSScriptRoot '..\build\buildlock.ps1') test | Select-Object -Last 1
    if ($LASTEXITCODE) { Write-Output "testcov: the test build or its tests failed ($LASTEXITCODE): no coverage"; exit $LASTEXITCODE }
}
$exe = Join-Path $root 'build\test\fltest.exe'
if (-not (Test-Path $exe)) { Write-Output 'testcov: no build\test\fltest.exe (run without -NoBuild)'; exit 1 }
$xmlPath = Join-Path $root 'build\test\coverage.cobertura.xml'
$txtPath = Join-Path $root 'build\test\coverage.txt'
Push-Location $root
try {
    # one process, as the coverage was measured before fltest ran its tests in child processes (audit 333_, 22 Nov 2026)
    $env:FLTEST_JOBS = '1'
    $out = & $cc collect -f cobertura -o $xmlPath $exe 2>&1 | Out-String -Stream
    $env:FLTEST_JOBS = $null
    $code = $LASTEXITCODE
} finally { Pop-Location }
$tail = @($out | Where-Object { $_ -match '^\d+ tests, ' })
if (-not (Test-Path $xmlPath)) { $out | Select-Object -Last 20; Write-Output "testcov: the collector wrote no report (exit $code)"; exit $(if ($code) { $code } else { 1 }) }

# one hit count per (file, line): a header's line compiled into several objects is run when any copy is
$rootFull = [IO.Path]::GetFullPath($root).TrimEnd('\') + '\'
function Rel([string]$p) { if ($p.StartsWith($rootFull, [StringComparison]::OrdinalIgnoreCase)) { $p.Substring($rootFull.Length) } else { '<outside>\' + (Split-Path $p -Leaf) } }
$lines = @{}   # rel file -> @{ line -> hit }
$funcs = @{}   # "rel file|name" -> @{ File; Name; Lines = set; Hit }
[xml]$x = Get-Content -LiteralPath $xmlPath -Raw
foreach ($c in $x.coverage.packages.package.classes.class) {
    $rel = Rel $c.filename
    if ($rel.StartsWith('<outside>')) { continue }
    if (-not $lines.ContainsKey($rel)) { $lines[$rel] = @{} }
    foreach ($m in @($c.methods.method)) {
        if (-not $m) { continue }
        $key = "$rel|$($c.name)::$($m.name)"
        if (-not $funcs.ContainsKey($key)) { $funcs[$key] = [pscustomobject]@{ File = $rel; Name = "$($c.name)::$($m.name)"; Lines = [Collections.Generic.HashSet[int]]::new(); Hit = $false } }
        foreach ($l in @($m.lines.line)) {
            if (-not $l) { continue }
            $n = [int]$l.number; $h = [int64]$l.hits -gt 0
            $lines[$rel][$n] = $lines[$rel][$n] -or $h
            [void]$funcs[$key].Lines.Add($n)
            if ($h) { $funcs[$key].Hit = $true }
        }
    }
}
function Group-Of([string]$rel) {
    $p = $rel -split '\\'
    if ($p[0] -eq 'modules' -and $p.Count -gt 1) { "modules\$($p[1])" } else { $p[0] }
}
$files = foreach ($f in $lines.Keys) {
    $run = @($lines[$f].Values | Where-Object { $_ }).Count
    [pscustomobject]@{ File = $f; Group = (Group-Of $f); Run = $run; NotRun = $lines[$f].Count - $run }
}
$r = [Collections.Generic.List[string]]::new()
$r.Add("FLvibed game-free test coverage, $(Get-Date -Format 'yyyy-MM-dd HH:mm'), $((git -C $root rev-parse --short HEAD))$(if ($tail) { ": $($tail[-1])" })")
$r.Add('Lines the test exe compiles (build.cmd :testsources + tests\): run / not run. No target: read the "not run" lists.')
$r.Add(''); $r.Add('By module'); $r.Add(('{0,-24} {1,8} {2,8}' -f 'module', 'run', 'not run'))
foreach ($g in $files | Group-Object Group | Sort-Object Name) {
    $r.Add(('{0,-24} {1,8} {2,8}' -f $g.Name, ($g.Group | Measure-Object Run -Sum).Sum, ($g.Group | Measure-Object NotRun -Sum).Sum))
}
$r.Add(''); $r.Add('By file (most lines not run first)'); $r.Add(('{0,8} {1,8}  {2}' -f 'not run', 'run', 'file'))
foreach ($f in $files | Sort-Object @{ e = 'NotRun'; Descending = $true }, File) { $r.Add(('{0,8} {1,8}  {2}' -f $f.NotRun, $f.Run, $f.File)) }
$r.Add(''); $r.Add("The $Top largest functions the tests never enter (lines)")
foreach ($f in @($funcs.Values | Where-Object { -not $_.Hit -and -not $_.File.StartsWith('tests\') } | Sort-Object @{ e = { $_.Lines.Count }; Descending = $true }, File, Name | Select-Object -First $Top)) {
    $first = ($f.Lines | Measure-Object -Minimum).Minimum
    $r.Add(('{0,6}  {1}:{2}  {3}' -f $f.Lines.Count, $f.File, $first, $f.Name))
}
$r | Set-Content -LiteralPath $txtPath -Encoding utf8
$r | Select-Object -First 30
"testcov: build\test\coverage.txt ($($files.Count) files), build\test\coverage.cobertura.xml; tests exit $code"
exit $code
