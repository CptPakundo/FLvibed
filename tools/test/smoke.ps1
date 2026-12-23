# smoke.ps1 - the in-game tooling's smoke test: ONE background game, ONE short check, then the game closed and its instance given back.
# Why (the maintainer, 25 Nov 2026: "Allow one smoke test (Recommended)"): the cleanup of 25 Nov 2026 moved the in-game tools
# (tools\test\deploy.ps1, nets.ps1, the harness, lane.ps1, the local state <environment>\.flvibed\) while games were off; this proves
# they still work together before anything wider runs (tools\test\README.md section 9).
# What it runs, in order, each a step of the verdict:
#   build    tools\build\buildlock.ps1 release (the build the check deploys)
#   lanes    tools\test\lane.ps1 status (reads the lane registry in the local state; read-only)
#   instance nets.ps1 lends ONE gate pool instance (41-44, tools\test\gatepool.ps1: saved before, given back byte for byte after,
#            the instance's settings and EXE\FLvibed\ included)
#   deploy / start / test   tests\game\launch_check.ps1 -NoBuild on it: deploy.ps1 -Background (windowed, muted, never taking focus, never
#            fullscreen), the main menu reached, every exe symbol resolved, the logic started, no crash block, a frame of the menu
#   close    no game left on that instance        restore  nets.ps1 gave the instance back
# No retry (-NoRetry): a failure is diagnosed from the log, never run again by this script.
# No-games mode (tools\test\nogames.ps1): a start purpose of its own, `smoke-test`; it runs only while the flag's EXCEPTION line grants
# it (the maintainer's word), and only when started by -File (the nets' child processes find it as their ancestor); run any other way
# it starts itself again by -File.
# Usage (PowerShell tool, in the background): pwsh -NoProfile -File <FLvibed>\tools\test\smoke.ps1 [-Instance <n>]   exit 0 = PASS
# -Instance (the maintainer, 25 Nov 2026: "Allow it (Recommended)": one copy re-made from scratch, one re-linked): a fixed allow-list
#   only. 41-44 = that gate pool instance (nets.ps1 -Pool <n>: the same lease and byte-for-byte give-back). 4 / 5 / 8 / 11 / 12 / 21 =
#   an idle copy (dehydrated on 25 Nov 2026: its linked files removed; deploy.ps1 re-links it, New-FLInstance); refused before any
#   build or game when tools\test\fldata.ps1 Get-FLInstanceRefusal refuses it (a lane's reservation, a running game, recent logs).
#   Its settings (SAVE\ and EXE\*.ini*) are saved before and put back byte for byte after (new ones moved into the backup).
# Output: the verdict table on stdout; the nets log ..\.flvibed\logs\smoke_<stamp>.log (the local state) (+ .full: the check's whole output).
param([ValidateSet('41', '42', '43', '44', '4', '5', '8', '11', '12', '21')][string]$Instance = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
. (Join-Path $PSScriptRoot 'nogames.ps1')
Assert-FLGamesAllowed 'tools\test\smoke.ps1 (the smoke test: one game, one check)'   # first: nothing is built or started before it

# started by -File, so every child process (nets.ps1, the check, deploy.ps1) finds this script as its ancestor (nogames.ps1 Get-FLGamePurpose)
$self = [IO.Path]::GetFullPath($PSCommandPath)
$cmdLine = try { (Get-CimInstance Win32_Process -Filter "ProcessId = $PID" -ErrorAction Stop).CommandLine } catch { '' }
if ($cmdLine -notmatch ('-File\s+"?' + [regex]::Escape($self) + '"?(\s|$)')) {
    $relaunch = @('-NoProfile', '-NonInteractive', '-File', $self); if ($Instance) { $relaunch += @('-Instance', $Instance) }
    & (Get-Process -Id $PID).Path @relaunch
    exit $LASTEXITCODE
}

$pooled = $Instance -in '41', '42', '43', '44'
$copy = if ($Instance -and -not $pooled) { $Instance } else { '' }   # an idle (dehydrated) copy, used directly
$steps = [ordered]@{ build = 'not run'; lanes = 'not run'; instance = 'not run'; deploy = 'not run'; start = 'not run'; test = 'not run'; close = 'not run'; relink = 'not run'; restore = 'not run' }
if (-not $copy) { $steps.Remove('relink') }
$fail = [Collections.Generic.List[string]]::new()
function Set-Step([string]$name, [bool]$ok, [string]$detail) { $steps[$name] = "$(if ($ok) { 'PASS' } else { 'FAIL' }) $detail"; if (-not $ok) { $fail.Add($name) } }
function Write-Verdict {
    ''
    'SMOKE TEST (one game, one check; the tools moved on 25 Nov 2026):'
    foreach ($k in $steps.Keys) { "  {0,-8} {1}" -f $k, $steps[$k] }
    if ($fail.Count) { "SMOKE FAIL: $($fail -join ', ')$(if ($script:log) { "; log $script:log" })" } else { "SMOKE PASS$(if ($script:log) { "; log $script:log" })" }
}
$pw = (Get-Process -Id $PID).Path
$script:log = ''
$state = if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }   # (CONTRIBUTING.md "Local state")

# 0. an idle copy: refused before anything when the instance rules refuse it; its dehydrated state and its settings recorded
if ($copy) {
    . (Join-Path $PSScriptRoot 'fldata.ps1')
    $why = Get-FLInstanceRefusal -Instance $copy -CheckoutRoot $root
    if ($why) { Set-Step 'instance' $false "instance $copy refused: $why"; Write-Verdict; exit 1 }
    $inst = Join-Path $root "Install\instances\$copy\Freelancer HD Edition"
    $exeOf = Join-Path $inst 'EXE\Freelancer.exe'
    $note = Join-Path (Split-Path $inst -Parent) 'dehydrated.txt'
    $wasDry = -not (Test-Path -LiteralPath $exeOf)
    $hadNote = Test-Path -LiteralPath $note
    $filesBefore = if (Test-Path -LiteralPath $inst) { @(Get-ChildItem -LiteralPath $inst -Recurse -File -Force).Count } else { 0 }
    # the settings: SAVE\ and EXE\*.ini* (FLController.ini and its backups, FLvibed.ini, ...), copied with their hashes
    $bk = Join-Path $state ("smoke_backup\{0}_{1:yyyyMMdd_HHmmss}" -f $copy, (Get-Date))
    function Get-SettingFiles { @(Get-ChildItem -LiteralPath (Join-Path $inst 'SAVE') -Recurse -File -Force -ErrorAction SilentlyContinue) + @(Get-ChildItem -LiteralPath (Join-Path $inst 'EXE') -Filter '*.ini*' -File -Force -ErrorAction SilentlyContinue) }
    $saved = @{}
    foreach ($f in Get-SettingFiles) {
        $rel = $f.FullName.Substring($inst.Length + 1); $to = Join-Path $bk "files\$rel"
        $null = [IO.Directory]::CreateDirectory((Split-Path $to)); [IO.File]::Copy($f.FullName, $to, $true)
        $saved[$rel] = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash
    }
    "instance ${copy}: $(if ($wasDry) { 'dehydrated (EXE\Freelancer.exe missing)' } else { 'NOT dehydrated (EXE\Freelancer.exe present)' }), note dehydrated.txt $(if ($hadNote) { 'present' } else { 'absent' }), $filesBefore files; $($saved.Count) setting files saved to $bk"
}

# 1. the build
$t0 = Get-Date
$b = @(& (Join-Path $root 'tools\build\buildlock.ps1') release 2>&1 | ForEach-Object { "$_" })
$bc = $LASTEXITCODE
$info = Join-Path $root 'build\release\build_info.txt'
$stamp = if (Test-Path -LiteralPath $info) { (Get-Content -LiteralPath $info -TotalCount 1) } else { 'no build_info.txt' }
Set-Step 'build' ($bc -eq 0) ("buildlock.ps1 release exit $bc, {0:N0} s ({1})" -f ((Get-Date) - $t0).TotalSeconds, $stamp)
if ($bc -ne 0) { $b | Select-Object -Last 8 | ForEach-Object { "  build: $_" }; Write-Verdict; exit 1 }

# 2. the lane registry through lane.ps1 (the local state)
$l = @(& $pw -NoProfile -NonInteractive -File (Join-Path $PSScriptRoot 'lane.ps1') status 2>&1 | ForEach-Object { "$_" })
$lc = $LASTEXITCODE
Set-Step 'lanes' ($lc -eq 0) "lane.ps1 status exit $lc ($($l.Count) lines)"
if ($lc -ne 0) { $l | Select-Object -Last 5 | ForEach-Object { "  lanes: $_" } }

# 3-8. the one check through nets.ps1 (one slot, no retry): on a lent gate pool instance (one lease), or on the idle copy
$script:log = Join-Path $state ("logs\smoke_{0:yyyyMMdd_HHmmss}.log" -f (Get-Date))
$null = [IO.Directory]::CreateDirectory((Split-Path $script:log))
$na = @('-Lane', $root, '-Out', $script:log, '-NoRetry')
if ($copy) { $na += @('-Run', "tests\game\launch_check.ps1 -Instance $copy -NoBuild") }
else { $na += @('-Run', 'tests\game\launch_check.ps1 -Instance {I} -NoBuild'); if ($pooled) { $na += @('-Pool', $Instance) } }
$out = @(& $pw -NoProfile -NonInteractive -File (Join-Path $PSScriptRoot 'nets.ps1') @na 2>&1 | ForEach-Object { "$_" })
$nc = $LASTEXITCODE
$text = if (Test-Path -LiteralPath $script:log) { @(Get-Content -LiteralPath $script:log) } else { @() }
$full = if (Test-Path -LiteralPath "$($script:log).full") { [IO.File]::ReadAllText("$($script:log).full") } else { '' }
$stops = @($text | Where-Object { $_ -match '\] STOP' })
if ($copy) {
    $began = [bool]($text | Where-Object { $_ -match '\] slot taken' })
    $n = if ($began) { $copy } else { '' }
    Set-Step 'instance' $began $(if ($began) { "idle copy $copy ($(if ($wasDry) { 'was dehydrated' } else { 'was NOT dehydrated' })), a game slot taken" } else { "no slot taken$(if ($stops) { ": $($stops[0])" })" })
} else {
    $lent = $text | Where-Object { $_ -match '\] INSTANCE (\S+) lent by the gate pool' } | Select-Object -First 1
    $n = if ($lent -and $lent -match 'INSTANCE (\S+) lent') { $Matches[1] } else { '' }
    $made = $n -and ($text | Where-Object { $_ -match "\] pool instance $n made" })
    Set-Step 'instance' ([bool]$n) $(if ($n) { "gate pool instance $n lent$(if ($made) { ' (it was absent: made from scratch)' } else { ' (it existed)' })" } else { "none lent$(if ($stops) { ": $($stops[0])" })" })
}
$end = $text | Where-Object { $_ -match '\] END\s+tests\\game\\launch_check\.ps1.*exit=(-?\d+)' } | Select-Object -First 1
$tc = if ($end -and $end -match 'exit=(-?\d+)') { [int]$Matches[1] } else { $null }
if ($n) {
    # deploy.ps1 ended without throwing and the game reached the menu: the check's own lines (tests\game\launch_check.ps1)
    $deployed = $full -match '(?m)^(ok|FAIL)\s+exe symbols' -or $full -match 'launch check \S+ (passed|FAILED)'
    Set-Step 'deploy' $deployed $(if ($deployed) { 'deploy.ps1 -Background -NoBuild -Release ran to the game start' } else { "deploy did not get the game to its first check (see $($script:log).full)" })
    $started = $full -match '(?m)^ok\s+logic started' -and $full -match '(?m)^ok\s+exe symbols'
    Set-Step 'start' $started $(if ($started) { 'the game ran in the background: exe symbols resolved, logic started' } else { 'no "logic started" / "exe symbols" ok line' })
    Set-Step 'test' ($tc -eq 0) $(if ($null -eq $tc) { 'the check never ended (no END line)' } else { "tests\game\launch_check.ps1 exit $tc$(if ($full -match '(launch check \S+ (passed|FAILED)[^\r\n]*)') { ": $($Matches[1])" })" })
    $left = @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -match ('\\Install\\instances\\' + [regex]::Escape($n) + '\\') })
    Set-Step 'close' (-not $left.Count) $(if ($left.Count) { "a game still runs on instance $n (pid $($left[0].Id))" } else { "no game left on instance $n" })
    if (-not $copy) {
        $back = $text | Where-Object { $_ -match "\] INSTANCE $n given back" } | Select-Object -First 1
        Set-Step 'restore' ([bool]$back) $(if ($back) { ($back -replace '^\[[\d:]+\]\s*', '') } else { "instance $n NOT given back$(if ($stops) { ": $($stops[-1])" })" })
    }
}
if ($copy -and $n) {
    # re-linked: the exe a hard link of the test install's again (deploy.ps1 -> New-FLInstance); the note then no longer true
    $ex = Get-Item -LiteralPath $exeOf -Force -ErrorAction SilentlyContinue
    $linked = $ex -and $ex.LinkType -eq 'HardLink'
    $filesAfter = @(Get-ChildItem -LiteralPath $inst -Recurse -File -Force).Count
    if ($linked -and (Test-Path -LiteralPath $note)) { [IO.File]::Delete($note) }
    Set-Step 'relink' $linked $(if ($linked) { "EXE\Freelancer.exe hard-linked again; $filesBefore -> $filesAfter files$(if ($hadNote) { '; dehydrated.txt removed' })" } else { "EXE\Freelancer.exe $(if ($ex) { 'is not a hard link' } else { 'still missing' })" })
    # the settings put back byte for byte (only under no running game of the copy)
    if ($left.Count) { Set-Step 'restore' $false 'not put back: a game still runs on the copy' }
    else {
        $moved = 0; $put = 0
        foreach ($f in Get-SettingFiles) {
            $rel = $f.FullName.Substring($inst.Length + 1)
            if (-not $saved.ContainsKey($rel)) { $to = Join-Path $bk "new\$rel"; $null = [IO.Directory]::CreateDirectory((Split-Path $to)); [IO.File]::Move($f.FullName, $to, $true); $moved++ }
            elseif ((Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash -ne $saved[$rel]) { [IO.File]::Copy((Join-Path $bk "files\$rel"), $f.FullName, $true); $put++ }
        }
        foreach ($rel in $saved.Keys) { if (-not (Test-Path -LiteralPath (Join-Path $inst $rel))) { $p = Join-Path $inst $rel; $null = [IO.Directory]::CreateDirectory((Split-Path $p)); [IO.File]::Copy((Join-Path $bk "files\$rel"), $p, $true); $put++ } }
        $now = @{}; foreach ($f in Get-SettingFiles) { $now[$f.FullName.Substring($inst.Length + 1)] = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash }
        $same = $now.Count -eq $saved.Count -and -not @($saved.Keys | Where-Object { $now[$_] -ne $saved[$_] }).Count
        Set-Step 'restore' $same $(if ($same) { "$($saved.Count) setting files byte for byte as before ($put put back, $moved new moved to $bk\new)" } else { "settings differ from before (see $bk)" })
    }
}
if ($nc -ne 0 -and -not $fail.Count) { $fail.Add("nets.ps1 exit $nc") }
''
'nets.ps1 log (last lines):'
$text | Select-Object -Last 14 | ForEach-Object { "  $_" }
Write-Verdict
exit [int][bool]$fail.Count
