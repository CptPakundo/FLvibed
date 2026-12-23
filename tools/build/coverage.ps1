# coverage.ps1 - how much of HUD 2's core the bench's made set reaches, against the game's recordings (U12c, 2 Dec 2026):
# clang source coverage of the bench's core library (build.cmd BENCH_CORE, built here with clang-cl and the profile
# runtime under the checkout's build lock, 32-bit like the bench: below) under three runs of the ordinary flbench.exe (FLBENCH_CORE names the library):
#   made          `flbench made --set cov`: the 228 states made, at the recorder's frame and age (build\bench\made\cov)
#   made_replay   `flbench replay` over those 456 records (what the bench's default check runs once it reads the made set)
#   <run>         `flbench replay` over each recording run (default ud_run2_arch, research\experience\bench\record\<run>)
# The "made set" is made + made_replay. Per file: lines and regions reached (llvm-cov's summary); then every code region a
# recording reaches and the made set does not (and the reverse), as file:line ranges by function. Labels, never filters:
# nothing is left out of a count; a row inside a known gap ($known: the run's history, live reads) says so;
# tools\build\coverage_skip.lst lists the functions compiled with no coverage.
# Usage (PowerShell): tools\build\coverage.ps1 [-Runs ud_run2_arch,...] [-Install <game folder>] [-Out <folder>] [-NoBuild]
#   [-Against <an earlier -Out folder>] [-RecordRoot <a lane-local folder holding the runs>]
#   -Out      default build\benchcov\report\ (emptied first when it holds an earlier report; any other files: refused): report.txt, files.tsv, gaps.tsv, covered_<profile>.txt,
#             <profile>.json (llvm-cov export), the replays' folders
#   -Against  compares the regions reached with an earlier run's covered_<profile>.txt (the numbers must repeat): exit 7 if not
# Exit: 0 done; 1 no build / tool / fixture; 2 a run failed or wrote no profile; 3 llvm-cov could not read the library;
# 4 the core's Step reached in no profile (a run that did not reach the library is never a number); 7 not reproducible.
param(
    [string[]]$Runs = @('ud_run2_arch'),
    [string]$Install = '',
    [string]$Out = '',
    [switch]$NoBuild,
    [string]$Against = '',
    [string]$RecordRoot = ''   # a lane-local folder holding the <run> folders (default: research\experience\bench\record, shared by every lane)
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Install) { $Install = Join-Path $root 'Install\Freelancer HD Edition' }
if (-not $Out) { $Out = Join-Path $root 'build\benchcov\report' }
function Stop-Cov([int]$code, [string]$text) { Write-Output "coverage: $text"; exit $code }

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = if (Test-Path $vswhere) { "$(& $vswhere -latest -products * -property installationPath)".Trim() } else { '' }
$llvm = Join-Path $vs 'VC\Tools\Llvm\x64\bin'
foreach ($t in 'llvm-profdata.exe', 'llvm-cov.exe') { if (-not $vs -or -not (Test-Path (Join-Path $llvm $t))) { Stop-Cov 1 "no $t in Visual Studio's LLVM ($llvm): the component `"C++ Clang Compiler for Windows`"" } }
if (-not (Test-Path (Join-Path $Install 'DATA'))) { Stop-Cov 1 "no game install at $Install (-Install)" }

# build.cmd's own values, read (never copied: one list): the core's sources, the pinned toolset, the libraries. Each line once.
function Get-BuildSet([string]$name) {
    $m = @(Select-String -LiteralPath (Join-Path $root 'build.cmd') -Pattern "^set $name=(.+)$")
    if ($m.Count -ne 1) { Stop-Cov 1 "build.cmd: 'set $name=' stands $($m.Count) times, not once (the coverage build reads it there)" }
    $m[0].Matches[0].Groups[1].Value.Trim()
}
$pin = Get-BuildSet 'MSVC_PIN'
$libs = Get-BuildSet 'LIBS'
if ($pin -notmatch '^\d+\.\d+$' -or $libs -match '[%&|<>^"]') { Stop-Cov 1 "build.cmd's MSVC_PIN / LIBS are not plain values: read again" }
# The core's sources as the bench build listed them (build\bench\core\recipe.txt "src" lines: BENCH_CORE and every .cpp of its
# glob folders, modules\hud\src\h2\ since hotcore, 9 Dec 2026; a reload's promotion writes the list again with what it has)
function Get-BenchCore {
    $r = Join-Path $root 'build\bench\core\recipe.txt'
    if (-not (Test-Path -LiteralPath $r)) { Stop-Cov 1 "no build\bench\core\recipe.txt (the bench build writes it)" }
    $s = (@(Get-Content -LiteralPath $r | Where-Object { $_ -like 'src *' } | ForEach-Object { $_.Substring(4).Trim() }) -join ' ')
    if (-not $s -or $s -match '[%&|<>^"]') { Stop-Cov 1 "build\bench\core\recipe.txt's sources are not plain values: read again" }
    $s
}

$exe = Join-Path $root 'build\bench\flbench.exe'
$lib = Join-Path $root 'build\benchcov\flbench_hud2.dll'
if (-not $NoBuild) {
    $b = & (Join-Path $root 'tools\build\buildlock.ps1') bench 2>&1
    if ($LASTEXITCODE -ne 0) { $b | Select-Object -Last 15 | ForEach-Object { "  $_" }; Stop-Cov 1 "the bench build failed (exit $LASTEXITCODE)" }
    # The coverage library: BENCH_CORE compiled by clang-cl with source coverage, linked against the bench's program
    # (build\bench\flbench.lib). Built here, not in build.cmd: a build.cmd change reaches every game net (nets_reach.psd1),
    # and this build ships nothing and no net builds it. Under the checkout's build lock (the one buildlock.ps1 takes for
    # `bench`: one build per checkout at a time), the toolset pinned as build.cmd pins it. 32-bit like the bench: clang-cl
    # (the VS component "C++ Clang Compiler for Windows") instruments; the profile runtime is the pinned MSVC's own i386 one
    # (VS's LLVM folder ships only x86_64's), /NODEFAULTLIB drops the name clang-cl asks for. SSE2 and no contraction: the
    # floats as cl computes them, so the replay judges the instrumented core as it judges build\bench's (456 of 456 records
    # bit for bit, made set and ud_run1, 2 Dec 2026). coverage_skip.lst names the functions left uninstrumented and why.
    $cc = Join-Path $vs 'VC\Tools\Llvm\x64\bin\clang-cl.exe'
    if (-not (Test-Path $cc)) { Stop-Cov 1 "no clang-cl ($cc): Visual Studio Installer, Individual components, `"C++ Clang Compiler for Windows`"" }
    if (-not (Test-Path (Join-Path $root 'build\bench\flbench.lib'))) { Stop-Cov 1 'no build\bench\flbench.lib after the bench build' }
    $benchCore = Get-BenchCore
    $cmdFile = Join-Path $root 'build\benchcov\build_cov.cmd'
    New-Item -ItemType Directory -Force (Join-Path $root 'build\benchcov\obj') | Out-Null
    @(
        '@echo off', 'setlocal', "cd /d `"$root`"", 'set "VCToolsVersion="',
        "call `"$vs\VC\Auxiliary\Build\vcvarsall.bat`" x86 -vcvars_ver=$pin >nul 2>nul",
        "echo %VCToolsVersion%| findstr /b /c:`"$pin.`" >nul || (echo the pinned toolset $pin is not installed & exit /b 1)",
        'set "COV_RT=%VCToolsInstallDir%lib\x86\clang_rt.profile-i386.lib"',
        'if not exist "%COV_RT%" (echo no profile runtime: %COV_RT% & exit /b 1)',
        'del /q build\benchcov\obj\*.obj build\benchcov\flbench_hud2.dll 2>nul',
        "`"$cc`" --target=i686-pc-windows-msvc /nologo /std:c++17 /O2 /MT /EHsc /D_CRT_SECURE_NO_WARNINGS /Icore /DFLV_BENCH_TUNE /arch:SSE2 -ffp-contract=off -w -fprofile-instr-generate -fcoverage-mapping -fprofile-list=tools\build\coverage_skip.lst /c /Fo:build\benchcov\obj\ $benchCore || exit /b 1",
        "link /nologo /DLL /INCREMENTAL:NO /OPT:NOREF /OPT:NOICF /NODEFAULTLIB:clang_rt.profile.lib /OUT:build\benchcov\flbench_hud2.dll build\benchcov\obj\*.obj build\bench\flbench.lib `"%COV_RT%`" $libs || exit /b 1",
        'exit /b 0'
    ) | Set-Content -LiteralPath $cmdFile -Encoding ascii
    $lockName = "$(& (Join-Path $root 'tools\build\buildlock.ps1') bench -MutexName)".Trim()
    if (-not $lockName) { Stop-Cov 1 'buildlock.ps1 -MutexName named no lock' }
    $mutex = New-Object System.Threading.Mutex($false, $lockName)
    try { if (-not $mutex.WaitOne(0)) { Write-Output '  waiting for the running build...'; $null = $mutex.WaitOne() } }
    catch [System.Threading.AbandonedMutexException] { Write-Output '  the previous build died holding the lock: taken over' }
    try { $b = & cmd /c "`"$cmdFile`"" 2>&1 | ForEach-Object { "$_" }; $code = $LASTEXITCODE }
    finally { $mutex.ReleaseMutex(); $mutex.Dispose() }
    if ($code -ne 0) { $b | Select-Object -Last 15 | ForEach-Object { "  $_" }; Stop-Cov 1 "the coverage library's build failed (exit $code; $cmdFile)" }
}
foreach ($f in $exe, $lib) { if (-not (Test-Path $f)) { Stop-Cov 1 "no $f (leave out -NoBuild)" } }
if ((Get-Item $lib).LastWriteTimeUtc -lt (Get-Item $exe).LastWriteTimeUtc) { Stop-Cov 1 "$lib is older than flbench.exe: build again (leave out -NoBuild)" }

if ($Against -and [IO.Path]::GetFullPath($Against).TrimEnd('\') -ieq [IO.Path]::GetFullPath($Out).TrimEnd('\')) { Stop-Cov 1 '-Against names -Out itself: give this run another -Out' }
# (only an earlier report's folder is emptied: a folder of anything else is refused)
if ((Test-Path $Out) -and @(Get-ChildItem $Out -Force).Count -and -not (Test-Path (Join-Path $Out 'report.txt'))) { Stop-Cov 1 "$Out holds files and no report.txt: not a coverage folder, left alone (another -Out)" }
if (Test-Path $Out) { Get-ChildItem $Out -Force | Remove-Item -Recurse -Force }
New-Item -ItemType Directory -Force $Out | Out-Null
$made = Join-Path $root 'build\bench\made\cov'
$plan = [Collections.Generic.List[object]]::new()
$plan.Add(@{ Name = 'made'; Args = @('made', '--install', $Install, '--set', 'cov') })
$plan.Add(@{ Name = 'made_replay'; Args = @('replay', '--install', $Install, '--out', (Join-Path $Out 'made_replay'), '--brief', $made) })
foreach ($r in $Runs) {
    if ($r -notmatch '^[A-Za-z0-9_.-]+$' -or $r -in 'made', 'made_replay', 'made_set') { Stop-Cov 1 "-Runs: '$r' is not a run name" }
    $folder = Join-Path $(if ($RecordRoot) { $RecordRoot } else { Join-Path $root 'research\experience\bench\record' }) $r
    if (-not (Test-Path $folder)) { Stop-Cov 1 "no recording run $folder" }
    $plan.Add(@{ Name = $r; Args = @('replay', '--install', $Install, '--out', (Join-Path $Out $r), '--brief', $folder) })
}

# ---- the runs: each writes its profile at its exit (the library's runtime, %p = the process)
$keep = @{ FLBENCH_CORE = $env:FLBENCH_CORE; LLVM_PROFILE_FILE = $env:LLVM_PROFILE_FILE }
$report = [Collections.Generic.List[string]]::new()
$report.Add("# coverage of HUD 2's core (build.cmd BENCH_CORE), $(Get-Date -Format s), $(git -C $root rev-parse --short=8 HEAD)$(if (git -C $root status --porcelain -- core modules tools/bench tools/build build.cmd) { '+dirty' })")
$report.Add("# install $Install; library $lib")
try {
    $env:FLBENCH_CORE = $lib
    foreach ($p in $plan) {
        $env:LLVM_PROFILE_FILE = Join-Path $Out "$($p.Name)_%p.profraw"
        $lines = & $exe @($p.Args) 2>&1 | ForEach-Object { "$_" }
        $code = $LASTEXITCODE
        $lines | Out-File (Join-Path $Out "$($p.Name).log") -Encoding utf8
        $sum = @($lines | Where-Object { $_ -match '^(made: |flbench replay: )' }) -join ' '
        $report.Add("# run $($p.Name): exit $code; $sum")
        Write-Output "  $($p.Name): exit $code; $sum"
        # (replay: 0 equal, 3 / 4 a list or font differs, 6 partial records: the code ran; 5 failed, 1 refused)
        $ok = if ($p.Args[0] -eq 'made') { $code -eq 0 } else { $code -in 0, 3, 4, 6 }
        if (-not $ok) { $lines | Select-Object -Last 10 | ForEach-Object { "  $_" }; Stop-Cov 2 "the $($p.Name) run failed (exit $code; $Out\$($p.Name).log)" }
        if (-not (Get-ChildItem $Out -Filter "$($p.Name)_*.profraw")) { Stop-Cov 2 "the $($p.Name) run wrote no profile (did flbench load $lib?)" }
    }
} finally { $env:FLBENCH_CORE = $keep.FLBENCH_CORE; $env:LLVM_PROFILE_FILE = $keep.LLVM_PROFILE_FILE }

# ---- profiles: each run's, and the made set (made + made_replay)
$profiles = [ordered]@{}
foreach ($p in $plan) { $profiles[$p.Name] = @(Get-ChildItem $Out -Filter "$($p.Name)_*.profraw" | ForEach-Object FullName) }
$profiles['made_set'] = @($profiles['made'] + $profiles['made_replay'])
$data = [ordered]@{}
foreach ($n in $profiles.Keys) {
    $pd = Join-Path $Out "$n.profdata"
    & (Join-Path $llvm 'llvm-profdata.exe') merge -o $pd @($profiles[$n]) 2>&1 | ForEach-Object { "  $_" }
    if ($LASTEXITCODE -ne 0) { Stop-Cov 2 "llvm-profdata could not merge $n's profile" }
    $json = Join-Path $Out "$n.json"
    $errFile = Join-Path $Out "$n.err"
    & (Join-Path $llvm 'llvm-cov.exe') export $lib "-instr-profile=$pd" > $json 2> $errFile
    if ($LASTEXITCODE -ne 0) { Get-Content $errFile | ForEach-Object { "  $_" }; Stop-Cov 3 "llvm-cov could not read $lib with $n's profile (a new function for tools\build\coverage_skip.lst?)" }
    $data[$n] = (Get-Content $json -Raw | ConvertFrom-Json).data[0]
}

# ---- the regions each profile reaches: code regions (kind 0) by file and place, reached when any instance ran them
function Get-Short([string]$path) { $p = $path; if ($p.StartsWith($root, [StringComparison]::OrdinalIgnoreCase)) { $p = $p.Substring($root.Length).TrimStart('\') }; $p }
function Get-FunctionName([string]$m) {
    $m = $m -replace '^[^:?]*\.(cpp|h):', ''
    if ($m -match '^\?\?R(<lambda_\d+>)@\?\d+\?\?([A-Za-z_]\w*)@') { return "$($Matches[2])::$($Matches[1])" }
    if ($m -match '^\?__impl@(<lambda_\d+>)@\?\d+\?\?([A-Za-z_]\w*)@') { return "$($Matches[2])::$($Matches[1])" }
    if ($m -match '^\?\?\$([A-Za-z_]\w*)@') { return "$($Matches[1])<>" }
    if ($m -match '^\?([A-Za-z_]\w*(?:@[A-Za-z_]\w*)*)@@') { $a = $Matches[1] -split '@' | Where-Object { $_ -notmatch '^\?A0x' }; [array]::Reverse($a); return $a -join '::' }
    if ($m.Length -gt 60) { $m.Substring(0, 60) + '...' } else { $m }
}
$regions = @{}     # profile -> key -> count
$owner = @{}       # key -> function
foreach ($n in $data.Keys) {
    $set = @{}
    foreach ($fn in $data[$n].functions) {
        $fname = Get-FunctionName $fn.name
        foreach ($r in $fn.regions) {
            if ($r[7] -ne 0) { continue }
            $file = Get-Short $fn.filenames[$r[5]]
            if ($file -match '^[A-Za-z]:\\') { continue } # (the compiler's and SDK's headers)
            $k = "$file|$($r[0])|$($r[1])|$($r[2])|$($r[3])"
            if (-not $set.ContainsKey($k)) { $set[$k] = 0 }
            $set[$k] += [long]$r[4]
            if (-not $owner.ContainsKey($k)) { $owner[$k] = $fname }
        }
    }
    $regions[$n] = $set
    @($set.Keys | Where-Object { $set[$_] -gt 0 } | Sort-Object) | Set-Content (Join-Path $Out "covered_$n.txt") -Encoding utf8
}

# ---- fail closed: a profile in which the core's Step never ran measured nothing
foreach ($n in $data.Keys) {
    $step = @($data[$n].functions | Where-Object { $_.name -match '^\?Step@hud2@@' -and $_.count -gt 0 })
    if (-not $step.Count) { Stop-Cov 4 "hud2::Step never ran in the $n profile: no number from it" }
}

# ---- the table: per file, lines and regions reached in each profile (the core's own sources first, then its headers)
$names = @($data.Keys)
if (-not $benchCore) { $benchCore = Get-BenchCore } # (-NoBuild: the last build's list)
$core = @($benchCore -split '\s+' | Where-Object { $_ })
$tsv = [Collections.Generic.List[string]]::new()
$tsv.Add("file`tprofile`tlines`tlines_reached`tregions`tregions_reached`tbranches`tbranches_reached")
$sum = @{}
foreach ($n in $names) {
    foreach ($f in $data[$n].files) {
        $s = $f.summary; $file = Get-Short $f.filename
        if ($file -match '^[A-Za-z]:\\') { continue }
        $tsv.Add("$file`t$n`t$($s.lines.count)`t$($s.lines.covered)`t$($s.regions.count)`t$($s.regions.covered)`t$($s.branches.count)`t$($s.branches.covered)")
        $g = if ($core -contains $file) { $file } else { '(the core''s headers)' }
        foreach ($k in "$g|$n", "TOTAL|$n") {
            if (-not $sum.ContainsKey($k)) { $sum[$k] = [long[]]@(0, 0, 0, 0) }
            $sum[$k][0] += $s.lines.count; $sum[$k][1] += $s.lines.covered; $sum[$k][2] += $s.regions.count; $sum[$k][3] += $s.regions.covered
        }
    }
}
$tsv | Set-Content (Join-Path $Out 'files.tsv') -Encoding utf8
function Get-Pct($a, $b) { if ($b) { '{0,5:N1}%' -f (100.0 * $a / $b) } else { '    -' } }
$report.Add('')
$report.Add('## lines reached / regions reached, per file (llvm-cov summary; made_set = made + made_replay)')
$report.Add(('{0,-40}' -f 'file') + (($names | ForEach-Object { '{0,-30}' -f $_ }) -join ''))
foreach ($g in @($core) + '(the core''s headers)', 'TOTAL') {
    $row = '{0,-40}' -f ($g -replace '^.*\\', '')
    foreach ($n in $names) {
        $v = $sum["$g|$n"]
        $row += if ($v) { '{0,-30}' -f ("L $(Get-Pct $v[1] $v[0]) R $(Get-Pct $v[3] $v[2])") } else { '{0,-30}' -f '-' }
    }
    $report.Add($row)
}

# ---- the difference: regions one side reaches and the other does not, as line ranges by function
$gapRows = [Collections.Generic.List[string]]::new()
$gapRows.Add("direction`tfile`tline_from`tline_to`tfunction`tregions`tknown_gap")
# Known gaps (labels, never filters): what a recording reaches and a made case cannot yet - the run's history (a made case
# runs from what the case before left, madeset.h Carry; the game's ran on from its earlier states) and Slow's live reads the debug states'
# fill leaves (tests\unit\bench_reach_test.cpp holds the same names as gates). A row of the difference inside one says so;
# a label that names no such row is listed (its code moved, or the made set now reaches it: move the label).
$known = @(
    @{ File = 'modules\hud\src\hud2_frame.cpp'; Fn = 'hud2::ComputeLayout'; From = 168; To = 168; Label = 'run history: the alert''s side' }
    @{ File = 'modules\hud\src\hud2_frame.cpp'; Fn = 'hud2::Step'; From = 505; To = 508; Label = 'run history: the wake' }
    @{ File = 'modules\hud\src\hud2_bars.h'; Fn = 'hud2bars::Breath::Step'; From = 146; To = 149; Label = 'run history: the breaths'' quiet' }
    @{ File = 'modules\hud\src\hud2_click_draw.cpp'; Fn = 'hud2::DrawManeuverRow'; From = 23; To = 23; Label = 'live read: the maneuver''s run (man_run)' }
    # (an empty contact list, hud2_click_draw.cpp:226: reached since U12d-prep - the list mode the game's run carried)
)
$knownHit = @{}
function Get-Known($row) {
    foreach ($k in $known) {
        if ($k.File -eq $row.File -and $k.Fn -eq $row.Fn -and $row.From -le $k.To -and $row.To -ge $k.From) { return $k }
    }
    $null
}
function Add-Diff([string]$a, [string]$b) {
    $only = @($regions[$a].Keys | Where-Object { $regions[$a][$_] -gt 0 -and -not ($regions[$b].ContainsKey($_) -and $regions[$b][$_] -gt 0) })
    $report.Add('')
    $report.Add("## reached by $a, not by $b`: $($only.Count) regions")
    $items = $only | ForEach-Object { $p = $_ -split '\|'; [pscustomobject]@{ File = $p[0]; From = [int]$p[1]; To = [int]$p[3]; Fn = $owner[$_] } } |
        Sort-Object File, From, To
    $cur = $null
    $flush = {
        if ($cur) {
            $ke = if ($a -in $Runs) { Get-Known $cur } else { $null }
            $kg = if ($ke) { $ke.Label } else { '' }
            if ($ke -and $b -eq 'made_set') { $knownHit["$($ke.File)|$($ke.From)"] = $true }
            $report.Add("  $($cur.File):$($cur.From)-$($cur.To)  $($cur.Fn)  ($($cur.N) regions)$(if ($kg) { "  [known gap: $kg]" })")
            $gapRows.Add("$a not $b`t$($cur.File)`t$($cur.From)`t$($cur.To)`t$($cur.Fn)`t$($cur.N)`t$kg")
        }
    }
    foreach ($i in $items) {
        if ($cur -and $cur.File -eq $i.File -and $cur.Fn -eq $i.Fn -and $i.From -le $cur.To + 1) { $cur.To = [Math]::Max($cur.To, $i.To); $cur.N++; continue }
        & $flush
        $cur = [pscustomobject]@{ File = $i.File; From = $i.From; To = $i.To; Fn = $i.Fn; N = 1 }
    }
    & $flush
}
foreach ($r in $Runs) { Add-Diff $r 'made_set'; Add-Diff 'made_set' $r; Add-Diff $r 'made_replay' } # (made_replay: what a replay of the made records alone reaches)
$gapRows | Set-Content (Join-Path $Out 'gaps.tsv') -Encoding utf8
$stale = @($known | Where-Object { -not $knownHit.ContainsKey("$($_.File)|$($_.From)") } | ForEach-Object { "$($_.File):$($_.From)-$($_.To) $($_.Fn) ($($_.Label))" })
$report.Add('')
$report.Add("## known-gap labels naming no region a recording reaches and the made set does not: $($stale.Count)")
$stale | ForEach-Object { $report.Add("  $_") }
$skip = @(Get-Content (Join-Path $PSScriptRoot 'coverage_skip.lst') | Where-Object { $_ -match '^function:' })
$report.Add('')
$report.Add("## not measured (tools\build\coverage_skip.lst, compiled with no coverage): $($skip.Count) pattern(s)")
$skip | ForEach-Object { $report.Add("  $_") }

# ---- the same numbers again? (-Against: the regions reached, profile by profile)
$code = 0
if ($Against) {
    $report.Add('')
    $report.Add("## against $Against")
    foreach ($n in $names) {
        $old = Join-Path $Against "covered_$n.txt"
        if (-not (Test-Path $old)) { $report.Add("  $n`: no $old"); $code = 7; continue }
        $d = @(Compare-Object @(Get-Content $old) @(Get-Content (Join-Path $Out "covered_$n.txt")))
        if ($d.Count) { $code = 7; $report.Add("  $n`: $($d.Count) regions differ (e.g. $($d[0].InputObject))") } else { $report.Add("  $n`: the same regions reached") }
    }
}
$report | Set-Content (Join-Path $Out 'report.txt') -Encoding utf8
$report | Where-Object { $_ -notmatch '^  \S+:\d+-\d+  ' } | ForEach-Object { $_ }
Write-Output "coverage: $Out\report.txt$(if ($code) { ' NOT REPRODUCIBLE' })"
exit $code
