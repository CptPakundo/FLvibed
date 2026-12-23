# analyze_check.ps1 - MSVC /analyze over the DLL's own sources as a RATCHET (offline unit C, 17 Nov 2026): today's warnings
# are recorded in tools\build\analyze_baseline.txt; the check fails only when a warning is NEW (or a known one occurs more often).
# Usage (PowerShell): tools\build\analyze_check.ps1 [-NoBuild] [-Update]
#   (no switch)  builds `buildlock.ps1 analyze` (build\analyze\analyze.log, about a minute), compares, exit 0 / 1 (new warnings)
#   -NoBuild     compares the log already there
#   -Update      writes the baseline from the log (after fixing warnings, so the ratchet tightens; or to accept one on purpose:
#                say why in the commit). A count below the baseline is printed as "fewer" and passes.
# A warning's key is its file, code and message with every number replaced by '#' (line numbers move with every edit);
# the same warning seen from several translation units (a header) counts once per line. Exit 2: the analyze build failed.
param([switch]$NoBuild, [switch]$Update)
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$log = Join-Path $root 'build\analyze\analyze.log'
$base = Join-Path $PSScriptRoot 'analyze_baseline.txt'
if (-not $NoBuild) {
    & (Join-Path $PSScriptRoot 'buildlock.ps1') analyze
    if ($LASTEXITCODE -ne 0) { "ANALYZE FAILED: the analyze build did not compile (see above)"; exit 2 }
}
if (-not (Test-Path -LiteralPath $log)) { "ANALYZE FAILED: no $log (run without -NoBuild)"; exit 2 }

$rx = '^(?<file>.+?)\s?\((?<line>\d+)\)\s?:\s+warning (?<code>C\d+):\s*(?<msg>.*)$'
$rootFull = [IO.Path]::GetFullPath($root).TrimEnd('\') + '\'
$seen = @{}; $counts = @{}
foreach ($l in [IO.File]::ReadLines($log)) {
    $m = [regex]::Match($l, $rx)
    if (-not $m.Success) { continue }
    $file = $m.Groups['file'].Value.Trim() -replace '/', '\'
    if (-not [IO.Path]::IsPathRooted($file)) { $file = Join-Path $root $file }
    $file = [IO.Path]::GetFullPath($file)
    if (-not $file.StartsWith($rootFull, [StringComparison]::OrdinalIgnoreCase)) { continue }   # (a system header)
    $rel = $file.Substring($rootFull.Length)
    if ($rel -like 'build\*') { continue }                                                      # (the generated wrappers)
    $msg = $m.Groups['msg'].Value -replace '\s*\(compiling source file [^)]*\)', '' -replace '\s*:?\s*Lines:.*$', ''
    # (a message can quote the file's absolute path, e.g. "previous declaration at line N of '<path>'": strip the checkout
    #  root so the key is the same in a lane's worktree and in main)
    $msg = $msg -replace '/', '\'
    $msg = [regex]::Replace($msg, [regex]::Escape($rootFull), '', 'IgnoreCase')
    $msg = ($msg -replace '\d+', '#').Trim()
    $key = "$rel|$($m.Groups['code'].Value)|$msg"
    $one = "$key|$($m.Groups['line'].Value)"
    if ($seen.ContainsKey($one)) { continue }
    $seen[$one] = $true
    $counts[$key] = 1 + [int]$counts[$key]
}
$total = ($counts.Values | Measure-Object -Sum).Sum

if ($Update) {
    $lines = $counts.Keys | Sort-Object | ForEach-Object { "$($counts[$_])`t$_" }
    $head = @('# MSVC /analyze baseline (tools\build\analyze_check.ps1 -Update): count<TAB>file|code|message, numbers as #. A NEW key or a',
              '# higher count fails the check. Written from build\analyze\analyze.log; do not edit by hand.')
    [IO.File]::WriteAllLines($base, [string[]]($head + $lines))
    "ANALYZE BASELINE written: $($counts.Count) keys, $total warnings"
    exit 0
}
if (-not (Test-Path -LiteralPath $base)) { "ANALYZE FAILED: no baseline $base (run -Update once)"; exit 2 }
$known = @{}
foreach ($l in [IO.File]::ReadLines($base)) {
    if ($l -match '^(\d+)\t(.+)$') { $known[$Matches[2]] = [int]$Matches[1] }
}
$new = @(); $fewer = 0
foreach ($k in $counts.Keys | Sort-Object) {
    $b = [int]$known[$k]
    if ($counts[$k] -gt $b) { $new += "NEW ($($counts[$k]) > $b): $k" }
}
foreach ($k in $known.Keys) { if ([int]$counts[$k] -lt $known[$k]) { $fewer++ } }
$new
if ($fewer) { "fewer than the baseline in $fewer key(s): tighten with -Update" }
if ($new.Count) { "ANALYZE: $($new.Count) new warning key(s) ($total warnings; baseline keys $($known.Count))"; exit 1 }
"ANALYZE OK: no new warnings ($total warnings, $($counts.Count) keys)"
exit 0
