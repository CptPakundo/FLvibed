# The compatibility table (bundle 8 idea 3): when each promised install was last exercised. Writes ..\docs\compatibility.tsv,
# one row per install on this PC: its target class (CLAUDE.md "Compatibility targets": base = the released HD Edition, the
# development base; upstream = the latest HD Edition; vanilla = Freelancer 1.1; mod = other mods, mindful, not tested yet), the
# exe's size, today's `sigtool check` (right / wrong / unresolved of core\flexe.h's symbols: seconds, no game), and the last
# game start FLvibed logged there (FLController.log: date, FLvibed version, build stamp). The HD Edition 0.7.1 row takes the
# newest start over the test install and the numbered instances (all copies of it).
# The status says what was proved and when, never "ok" (17 Nov 2026, audit 164_ bundle 15 idea 1: vanilla 1.1 read "ok" for 19 days
# after a start of 0.1.0, 168 game addresses ago): "started <date> (<n> d ago, FLvibed <version>); addresses checked <today>" for an
# install a game ran on, "addresses checked <today> only, never started" for one no game ran on. A release lists every row whose
# start is older than the version it ships as "not exercised since".
# Behind by version (idea 4): the status says "last started on 0.4.8; current 0.4.9: 1 release behind" (compat_version.ps1: counts the
# CHANGELOG.md versions between the two), and package.ps1 prints the rows that are behind before it packs (advisory).
# Usage (PowerShell tool): tools\build\compat_table.ps1 [-Print]     builds the sigtool first when it is missing
param([switch]$Print)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$install = Join-Path $root 'Install'
$sig = Join-Path $root 'build\sigtool\sigtool.exe'
if (-not (Test-Path -LiteralPath $sig)) { & (Join-Path $PSScriptRoot 'buildlock.ps1') sigtool | Select-Object -Last 1 }
if (-not (Test-Path -LiteralPath $sig)) { throw "no sigtool at $sig" }

# target class per instance name; numbered instances are copies of the test install (base)
$classes = [ordered]@{ hde_upstream = 'upstream'; vanilla11 = 'vanilla'; vanilla11c = 'vanilla'; vanilla_mp = 'vanilla';
    vanilla11_fluf = 'mod'; frontierspace = 'mod'; fsflsharp = 'mod' }

function Find-Exe([string]$dir) {
    foreach ($sub in 'Freelancer HD Edition', 'Freelancer') {
        $p = Join-Path $dir "$sub\EXE\Freelancer.exe"
        if (Test-Path -LiteralPath $p) { return $p }
    }
    $null
}
function Get-Sig([string]$exe) {
    $o = (& $sig check $exe 2>&1 | Out-String)
    $m = [regex]::Match($o, 'expected addresses: (\d+) right, (\d+) wrong, (\d+) unresolved')
    if ($m.Success) { "$($m.Groups[1].Value)/$($m.Groups[2].Value)/$($m.Groups[3].Value)" } else { 'no result' }
}
function Get-LastStart([string]$exe) {
    $log = Join-Path (Split-Path $exe -Parent) 'FLController.log'
    if (-not (Test-Path -LiteralPath $log)) { return $null }
    $head = Get-Content -LiteralPath $log -TotalCount 400
    $ver = ($head | Select-String -Pattern 'FLvibed ([\d.]+\w*): logic started' | Select-Object -First 1)
    $bld = ($head | Select-String -Pattern 'host starting \(build ([^)]+)\)' | Select-Object -First 1)
    [pscustomobject]@{
        When    = (Get-Item -LiteralPath $log).LastWriteTime
        Version = if ($ver) { $ver.Matches[0].Groups[1].Value } else { '-' }
        Build   = if ($bld) { ($bld.Matches[0].Groups[1].Value -replace '\s+', ' ') } else { '-' }
    }
}

# versions behind (idea 4): the version a game last ran as against core\version.h, counted in changelog versions (compat_version.ps1)
. (Join-Path $PSScriptRoot 'compat_version.ps1')
$currentVersion = Get-CurrentVersion $root
$listedVersions = Get-ChangelogVersions ([IO.File]::ReadAllText((Join-Path $root 'CHANGELOG.md')))
$rows = [Collections.Generic.List[object]]::new()
function Add-Row([string]$name, [string]$class, [string]$exe, $start) {
    $age = if ($start) { [int]((Get-Date) - $start.When).TotalDays } else { $null }
    $rows.Add([pscustomobject]@{
        install     = $name
        target      = $class
        exe_bytes   = (Get-Item -LiteralPath $exe).Length
        sigtool     = Get-Sig $exe
        last_start  = if ($start) { $start.When.ToString('yyyy-MM-dd') } else { 'never' }
        flvibed     = if ($start) { $start.Version } else { '-' }
        build_stamp = if ($start) { $start.Build } else { '-' }
        status      = if (-not $start) { "addresses checked $(Get-Date -Format yyyy-MM-dd) only, never started" }
                      else { "started $($start.When.ToString('yyyy-MM-dd')) ($age d ago); $(Format-VersionsBehind $start.Version $currentVersion $listedVersions); addresses checked $(Get-Date -Format yyyy-MM-dd)" }
    })
}

# base: the test install and its numbered copies; the newest start among them
$baseExe = Find-Exe $install
if ($baseExe) {
    $starts = @($baseExe) + @(Get-ChildItem -LiteralPath (Join-Path $install 'instances') -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^\d+$' } | ForEach-Object { Find-Exe $_.FullName } | Where-Object { $_ }) |
        ForEach-Object { Get-LastStart $_ } | Where-Object { $_ } | Sort-Object When -Descending
    Add-Row 'HD Edition 0.7.1 (test install + numbered instances)' 'base' $baseExe ($starts | Select-Object -First 1)
}
foreach ($name in $classes.Keys) {
    $exe = Find-Exe (Join-Path $install "instances\$name")
    if ($exe) { Add-Row $name $classes[$name] $exe (Get-LastStart $exe) }
}
# the upstream repository's own exe (no game runs from it: sigtool only)
$repoExe = Join-Path $root 'research\repos\freelancer-hd-edition\EXE\Freelancer.exe'
if (Test-Path -LiteralPath $repoExe) {
    $head = "$(git -C (Join-Path $root 'research\repos\freelancer-hd-edition') log -1 --format='%h %cs' 2>$null)"
    Add-Row "HD Edition repository at $head" 'upstream' $repoExe $null
    $rows[$rows.Count - 1].status = "addresses checked $(Get-Date -Format yyyy-MM-dd) only (no game runs from a repository)"
}

$out = Join-Path $root 'docs\compatibility.tsv'
$lines = @("# generated by tools\build\compat_table.ps1 on $(Get-Date -Format yyyy-MM-dd); sigtool = right/wrong/unresolved of core\flexe.h; last_start = FLController.log there") +
    @(($rows | ConvertTo-Csv -Delimiter "`t" -UseQuotes Never))
[IO.File]::WriteAllLines($out, $lines)
if ($Print) { $rows | Format-Table -AutoSize | Out-String -Width 200 }
"$out : $($rows.Count) installs, $(@($rows | Where-Object { $_.sigtool -notmatch '/0/0$' }).Count) with a symbol not resolved, $(@($rows | Where-Object { $_.status -notmatch '^started' }).Count) never started"
