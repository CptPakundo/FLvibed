# Where the test install keeps the game's user data (saves, PerfOptions.ini) - dot-source it.
# User, 18 Oct 2026: everything this project's game writes stays out of the places a personal Freelancer install uses
# (Documents\My Games\Freelancer, Pictures, the HDE uninstall entry) unless the user says otherwise. The test install's
# EXE\flplusplus.ini sets save_in_directory = true (HDE's flplusplus redirects Common.dll GetUserDataPath): the data
# lives in <install>\SAVE. The resolver reads that file, so the tools follow whatever it says.

$script:FLDataRoot = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
. (Join-Path $PSScriptRoot 'gatepool.ps1')   # the gate pool's instances and leases (Get-FLInstanceRefusal)
# Parallel test games (20 Oct 2026, user: "faster and more efficient testing is an important goal"): game instance <n>
# runs from Install\instances\<n>\Freelancer HD Edition, a hard-linked mirror of the test install (no disk cost) with
# its own SAVE folder, logs and FLvibed files; $env:FLVIBED_INSTANCE selects it for the tools AND reaches the game
# (inherited at start): its debug channels are Local\FLControllerShm_<n> / Local\FLSubtitlesShm_<n>. Unset = the
# classic single install. Freelancer's single-instance mutex (WinMain 0x5B2F8E) has an empty name in HDE's exe.
# The maintainer's instances (19 Nov 2026, tools\test\README.md section 4; 6 holds a SAVE\mptest): no tool resolves, makes or
# changes one. Get-FLInstallDir (every harness script and deploy.ps1 resolve the game through it, this file's load too),
# New-FLInstance and Set-FLInstanceDisplay refuse them, so an instance that reaches a test through a variable, a nets.ps1 plan
# or flsweep -Parallel stops it before it touches anything (the guard rule owner-instances sees only a command's own text).
$script:FLOwnerInstances = @('1', '2', '3', '6', '7', '22', 'v11nightly')
function Assert-FLNotOwnerInstance([string]$N) {
    $k = if ($N -match '^\s*\d{1,9}\s*$') { "$([int]$N)" } else { $N.Trim() }
    if ($script:FLOwnerInstances -contains $k) { throw "instance ${N} is the maintainer's (1 / 2 / 3 / 6 / 7 / 22 / v11nightly): no test or tool touches it (tools\test\README.md section 4); use your lane's instance" }
}
function Get-FLInstallDir {
    if ($env:FLVIBED_INSTANCE) { Assert-FLNotOwnerInstance $env:FLVIBED_INSTANCE; Join-Path $script:FLDataRoot "Install\instances\$($env:FLVIBED_INSTANCE)\Freelancer HD Edition" }
    else { Join-Path $script:FLDataRoot 'Install\Freelancer HD Edition' }
}
$script:FLInstallDir = Get-FLInstallDir

# The game process of this instance (by its exe path), or $null.
function Get-FLGameProcess {
    $exe = Join-Path (Get-FLInstallDir) 'EXE\Freelancer.exe'
    Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path -ieq $exe } | Select-Object -First 1
}

# Why a tool that MOVES or REPLACES files of a numbered game instance must not touch it, or '' when it may (17 Nov 2026,
# audit 166_ verifier: tests\game\new_player.ps1 moved lane ideas4's files before deploy.ps1's lane check ran, and its
# Get-FLGameProcess sees only this checkout's games). The same three tests as tools\test\lane.ps1 (Assert-InstanceFree) and
# tools\test\deploy.ps1 (the lanes.json block), in one place a script can call before it touches anything:
#   - never the main install, 1 / 2 / 3 / 6 / 7 / 22 (the maintainer's; 6 holds the maintainer's multiplayer test saves, SAVE\mptest, and 22 is
#     the multiplayer test's second client, started by tools\test\mptest itself; both since 19 Nov 2026), or a named instance
#     (v11nightly): numbers 4..99 only, and the named ones below
#   - ..\.flvibed\lanes.json (the local state beside the checkout; CONTRIBUTING.md "Local state"): an instance a lane reserves is that lane's, and a
#     checkout that IS a lane touches only its own instance; an unreadable registry refuses (fails closed)
#   - a Freelancer.exe running from ANY checkout's Install\instances\<n>\... (a game started through a lane's Install
#     junction reports the junction's path, so Get-FLGameProcess does not see it)
#   - a game log (EXE\*.log, EXE\logs\*) written under -RecentMinutes ago: another session may be using it (skipped when
#     the checkout's own lane reserves the instance: its logs are the lane's own; -IgnoreRecentLogs for the maintainer's word)
#   - named instances: only the prepared vanilla 1.1 installs in $FLNamedTestInstances (17 Nov 2026, audit 164_ bundle 15 idea 1:
#     the new-player net on the original game); every other name (v11nightly, hde_upstream, the mod installs) is refused.
#     The lane, game and log tests apply to them as to a number.
$script:FLNamedTestInstances = @('vanilla11', 'vanilla11c')
function Get-FLInstanceRefusal([string]$Instance, [string]$CheckoutRoot = $script:FLDataRoot, [string]$InstancesRoot = '',
                               [string]$LanesFile = '', [int]$RecentMinutes = 30, [switch]$IgnoreRecentLogs, [switch]$LaneMayUseNamed) {
    # flbench prove's throw-away copies (tools\bench\classic\prove_game.ps1: Install\instances\proof_<install key>_<n>, made
    # and deleted by it): any checkout may use one (no lane reserves it); the running-game test applies
    $proofCopy = $Instance -cmatch '^proof_[0-9a-f]{16}_\d$'
    if ($script:FLNamedTestInstances -ccontains $Instance -or $proofCopy) { $inst = $Instance }
    elseif ($Instance -notmatch '^\d{1,2}$' -or [int]$Instance -lt 4 -or [int]$Instance -gt 99 -or @(6, 7, 22) -contains [int]$Instance) {
        return "instance '$Instance': a numbered test instance 4-99 or a prepared vanilla 1.1 install ($($script:FLNamedTestInstances -join ', ')) only (never the main install, the maintainer's 1 / 2 / 3 / 6 / 7 / 22 or another named instance such as v11nightly)"
    }
    else { $inst = "$([int]$Instance)" }
    # the gate pool's (tools\test\gatepool.ps1, audit 297_): only for the checkout that holds its lease now; then the running-game test below
    # still applies, the lane and log tests do not (the lease is the reservation, the logs are the lease's own)
    $pooled = [bool](Get-FLGatePoolName $inst)
    if ($pooled) { $why = Get-FLGateLeaseRefusal $inst $CheckoutRoot; if ($why) { return $why } }
    $here = [IO.Path]::GetFullPath($CheckoutRoot).TrimEnd('\')
    if (-not $LanesFile) { $LanesFile = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $here -Parent) '.flvibed' }) 'lanes.json' }
    $mine = $pooled -or $proofCopy
    if (-not $pooled -and -not $proofCopy -and (Test-Path -LiteralPath $LanesFile)) {
        try { $lanes = @((Get-Content -LiteralPath $LanesFile -Raw | ConvertFrom-Json).lanes | Where-Object { $_ }) }
        catch { return "instance ${inst}: $LanesFile does not parse ($($_.Exception.Message)): cannot tell which lane owns it" }
        $myLane = $lanes | Where-Object { $_.path -and [IO.Path]::GetFullPath($_.path).TrimEnd('\') -ieq $here } | Select-Object -First 1
        $named = $script:FLNamedTestInstances -ccontains $inst
        # -LaneMayUseNamed (deploy.ps1, 17 Nov 2026): a lane may deploy its build to a prepared vanilla 1.1 install for a check (the
        # reservation test below still applies); the lane's own instance is otherwise its only one, and its logs are not "its own" there
        if ($myLane -and "$($myLane.instance)" -ne $inst -and -not ($LaneMayUseNamed -and $named)) { return "this checkout is lane $($myLane.name): it uses only its instance $($myLane.instance) (not $inst; tools\test\lane.ps1 status)" }
        $other = $lanes | Where-Object { "$($_.instance)" -eq $inst -and -not ($_.path -and [IO.Path]::GetFullPath($_.path).TrimEnd('\') -ieq $here) } | Select-Object -First 1
        if ($other) { return "instance $inst is reserved by lane $($other.name) ($($other.path)): it is that lane's, not this checkout's (tools\test\lane.ps1 status)" }
        $mine = [bool]$myLane -and "$($myLane.instance)" -eq $inst
    }
    # (a prepared install's game folder is `Freelancer` with a `Freelancer HD Edition` junction to it: either path may be reported)
    $rx = '\\Install\\instances\\' + [regex]::Escape($inst) + '\\Freelancer( HD Edition)?\\EXE\\Freelancer\.exe$'
    try { $games = @(Get-CimInstance Win32_Process -Filter "Name='Freelancer.exe'" -ErrorAction Stop | Where-Object { $_.ExecutablePath -match $rx }) }
    catch { return "instance ${inst}: the process list cannot be read ($($_.Exception.Message)): cannot tell whether a game runs on it" }
    if ($games.Count) { return "a game runs on instance $inst (pid $($games[0].ProcessId), $($games[0].ExecutablePath)): close it first" }
    if (-not $mine -and -not $IgnoreRecentLogs) {
        if (-not $InstancesRoot) { $InstancesRoot = Join-Path $here 'Install\instances' }
        $exe = Join-Path $InstancesRoot "$inst\Freelancer HD Edition\EXE"
        $t = @(@(Get-ChildItem -LiteralPath $exe -Filter '*.log' -File -ErrorAction SilentlyContinue) +
               @(Get-ChildItem -LiteralPath (Join-Path $exe 'logs') -File -ErrorAction SilentlyContinue)) | Sort-Object LastWriteTime | Select-Object -Last 1
        if ($t -and $t.LastWriteTime -gt (Get-Date).AddMinutes(-$RecentMinutes)) {
            return "instance $inst's game logs were written at $($t.LastWriteTime.ToString('HH:mm')) (under $RecentMinutes min ago, $($t.Name)): another session may be using it. Pick another instance (or -Force when you know it is free)"
        }
    }
    ''
}

# How this instance's game ended, as tools\test\flexitwatch.ps1 logged it (deploy.ps1 starts one per game; EXE\logs\
# game_exits.log): the line of the game -GamePid, or without it the line of the instance's latest start (its session
# stamp, EXE\logs\current-session.txt, so never an older game's); waits up to -WaitMs for the line (the watcher writes it
# a moment after the exit). '' when there is none.
function Get-FLExitLine([int]$GamePid = 0, [int]$WaitMs = 3000) {
    $exe = Join-Path (Get-FLInstallDir) 'EXE'
    $log = Join-Path $exe 'logs\game_exits.log'
    $want = if ($GamePid) { "pid $GamePid" } else {
        $cur = Join-Path $exe 'logs\current-session.txt'
        if (-not [IO.File]::Exists($cur)) { return '' }
        "session $("$(Get-Content -LiteralPath $cur -TotalCount 1)".Trim())"
    }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ([IO.File]::Exists($log)) {
            $tail = @(try { Get-Content -LiteralPath $log -Tail 50 -ErrorAction Stop } catch { })
            for ($k = $tail.Count - 1; $k -ge 0; $k--) {
                if (@($tail[$k] -split "`t") -contains $want) { return $tail[$k] }
            }
        }
        if ($sw.ElapsedMilliseconds -ge $WaitMs) { return '' }
        Start-Sleep -Milliseconds 100
    }
}

# The crash recorder's blocks written since -Since (core\host\crashlog.cpp: one block per unhandled exception, appended to the
# instance's EXE\FLvibed_crash.log, each opening "==== FLvibed crash recorder: unhandled exception, <local date and time> pid <n>").
# The nets take the time at their start and ask at their end: a run during which a game of theirs crashed is a FAIL that quotes
# the block (audit 101_, 13 Nov 2026). Chosen by the blocks' own times, not by the file's length, so a file another tool replaced
# cannot make old blocks look new; a block whose header has no readable time counts as new (fails closed). Each item: one block.
function Get-FLCrashBlocks([datetime]$Since) {
    $f = Join-Path (Get-FLInstallDir) 'EXE\FLvibed_crash.log'
    if (-not [IO.File]::Exists($f)) { return @() }
    $text = try {
        $fs = [IO.File]::Open($f, 'Open', 'Read', 'ReadWrite')   # (the game may hold it open for writing)
        try { [IO.StreamReader]::new($fs).ReadToEnd() } finally { $fs.Dispose() }
    } catch { return @("(EXE\FLvibed_crash.log could not be read: $($_.Exception.Message))") }
    $from = $Since.AddSeconds(-1)   # (the header's time is the game's GetLocalTime; this the script's Get-Date: one clock, rounding only)
    foreach ($b in ($text -split '(?m)^(?===== FLvibed crash recorder:)')) {
        if ($b -notmatch '^==== FLvibed crash recorder:') { continue }
        $m = [regex]::Match($b, '^[^\r\n]*?(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)')
        $t = [datetime]::MinValue
        if (-not $m.Success -or -not [datetime]::TryParseExact($m.Groups[1].Value, 'yyyy-MM-dd HH:mm:ss', [Globalization.CultureInfo]::InvariantCulture, 'None', [ref]$t) -or $t -ge $from) { $b.TrimEnd() }
    }
}

# The debug channels open only in a game started with FLVIBED_TEST=1 (the test switch, core\common.h TestSwitch;
# deploy.ps1 sets it for every game it starts). A game without it writes "debug channel: closed" near the top of its
# log, so a channel that is missing while this game runs is that, not a slow start: the message to throw, or $null.
# The log counts only when written since this game started (the log of the session before stays until FLvibed opens it).
function Get-FLChannelClosed {
    $p = Get-FLGameProcess
    if (-not $p) { return $null }
    $t0 = try { $p.StartTime } catch { return $null }
    foreach ($n in 'FLController.log', 'FLSubtitles.log') {
        $f = Join-Path (Get-FLInstallDir) "EXE\$n"
        if (-not [IO.File]::Exists($f) -or [IO.File]::GetLastWriteTime($f) -lt $t0) { continue }
        $s = [IO.File]::Open($f, 'Open', 'Read', 'ReadWrite')
        try { $buf = New-Object byte[] 65536; $got = $s.Read($buf, 0, $buf.Length) } finally { $s.Dispose() }
        if ([Text.Encoding]::ASCII.GetString($buf, 0, $got).Contains('debug channel: closed')) {
            return "the debug channel is closed: this game (pid $($p.Id)) was started without the test switch FLVIBED_TEST=1 (deploy.ps1 sets it for every start; tools\test\harness\README.md)"
        }
    }
    $null
}

# Before every background test start: FLvibed must load, because the background start's silence and inactive window are
# FLvibed's own (FLVIBED_BACKGROUND is read inside it). Without FLvibed.dll in EXE\ and its line in dacom.ini the game
# comes up in front with its sound - it did on 26 Oct 2026 (a test copy uninstalled by the setup, then only the DLL
# copied back: the maintainer heard and closed it). Throws instead of starting.
# FLvibed is listed either by its line in dacom.ini or, the setup's route since lane flmmsetup (docs\compatibility\README.md section 5),
# only in the game's own include EXE\FL_DevOnlyLibs.ini, which DACOM reads where dacom.ini's [Libraries] says
# "@include FL_DevOnlyLibs.ini" (Get-FLLoadRoute). A start through the include is not proven safe by this check alone: the
# first one guards itself (tools\setup\round_trip.ps1 Start-Game: killed when FLvibed's channel is not up within 5 s).
function Get-FLLoadRoute([string]$ExeDir) {   # 'dacom', 'include' or '' (not listed)
    $dacom = Join-Path $ExeDir 'dacom.ini'
    if (-not (Test-Path -LiteralPath $dacom)) { return '' }
    $lines = @(Get-Content -LiteralPath $dacom)
    if ($lines | Where-Object { $_.Trim() -ieq 'FLvibed.dll' }) { return 'dacom' }
    $inLib = $false; $included = $false
    foreach ($l in $lines) {
        $t = $l.Trim()
        if ($t -match '^\[([^\]]+)\]') { $inLib = $Matches[1].Trim() -ieq 'Libraries'; continue }
        if ($inLib -and $t -match '(?i)^@include\s+FL_DevOnlyLibs\.ini$') { $included = $true }
    }
    $inc = Join-Path $ExeDir 'FL_DevOnlyLibs.ini'
    if ($included -and (Test-Path -LiteralPath $inc) -and (Get-Content -LiteralPath $inc | Where-Object { $_.Trim() -ieq 'FLvibed.dll' })) { return 'include' }
    ''
}
function Assert-FLWillLoad([string]$ExeDir) {
    $dll = Join-Path $ExeDir 'FLvibed.dll'
    if (-not (Test-Path -LiteralPath $dll)) { throw "no FLvibed.dll in $ExeDir - a start now would be loud and in front: not started" }
    if (-not (Get-FLLoadRoute $ExeDir)) {
        throw "dacom.ini in $ExeDir does not list FLvibed.dll (nor its [Libraries] include FL_DevOnlyLibs.ini) - a start now would be loud and in front: not started"
    }
}

# Before every background test start: the game must not open exclusive fullscreen, which changes the maintainer's screen mode.
# 6 Nov 2026: FrontierSpace's patches.ini (FLPatch, run time) sets the byte Set-FLInstanceDisplay writes to 1, its comment
# calling that windowed; started with `display = 0` the game took the whole screen at 1024x768. So the mode a game will
# really start in = the patches.ini row for file offset 1B16CC when FLPatch.dll is listed, else the exe's own byte. An exe
# of another build (no `mov byte ptr [esp+79h]` there) cannot be judged: refused too. Throws instead of starting.
function Assert-FLNoFullscreen([string]$ExeDir) {
    $bytes = [IO.File]::ReadAllBytes((Join-Path $ExeDir 'Freelancer.exe'))
    if ($bytes.Length -le 0x1B16CC -or (($bytes[0x1B16C8..0x1B16CB] | ForEach-Object { $_.ToString('X2') }) -join '') -ne 'C6442479') {
        throw "Freelancer.exe in $ExeDir has no display-mode byte at 0x1B16CC: its mode cannot be read, not started in the background"
    }
    $mode = $bytes[0x1B16CC]; $from = 'the exe'
    $patches = Join-Path $ExeDir 'patches.ini'
    $dacom = Join-Path $ExeDir 'dacom.ini'
    if ((Test-Path -LiteralPath $patches) -and (Test-Path -LiteralPath $dacom) -and
        (Get-Content -LiteralPath $dacom | Where-Object { $_ -match '^\s*FLPatch\.dll\b' })) {
        $at = $false
        foreach ($l in Get-Content -LiteralPath $patches) {
            if ($l -match '^\s*\[Patch\]') { $at = $false }
            elseif ($l -match '^\s*offset\s*=\s*0*1B16CC\s*$') { $at = $true }
            elseif ($at -and $l -match '^\s*value\s*=\s*([0-9A-Fa-f]{2})\s*$') { $mode = [Convert]::ToByte($Matches[1], 16); $from = 'patches.ini' }
        }
    }
    if ($mode -ne 0) { throw "this game would open exclusive fullscreen ($from sets 0x1B16CC to $mode) and take the screen: not started in the background" }
}

# What an instance keeps as its OWN copy (relative to its Freelancer HD Edition folder), never a hard link of the test install's:
# everything a running game, ReShade's neighbours or our tools write in place. 21 Nov 2026 (the verifier of 297_; a scan of every
# instance: files linked across instances and written after the link was made): EXE\gls_workaround*.txt (HD Edition's
# gls_workaround.dll rewrites them at every start: 17 links, the maintainer's instances among them), EXE\grab\ (the subtitles' `grab`
# writes times.txt with fopen "w": 9 links), EXE\FLvibed\ (the autopilot's learned ranges.tsv, saved every 30 s of fighting -
# modules\autopilot\src\autopilot_combat_tactics.cpp:485-528; saves.ini, autopilot.3db: deploy's), EXE\FL*.txt (FLvibed.build.txt,
# FLController_ui.txt). Shared BY DESIGN and left linked: ReShade.ini / ReShade2.ini (HANDOFF: guards read only an instance's own files).
$script:FLInstanceOwnRx = '^(SAVE\\|EXE\\logs\\|EXE\\FL[^\\]*\.(dll|ini|log|tsv|txt)$|EXE\\FLSubtitles\\|EXE\\FLvibed\\|EXE\\grab\\|EXE\\gls_workaround[^\\]*\.txt$|EXE\\dacom\.ini$|EXE\\[^\\]*\.(log|tsv|csv|jsonl)$)'
# An existing instance's hard links to such files become its own copies (same bytes and time; only the link goes): deploy.ps1 at
# every start of a numbered instance, before the game runs. Never the maintainer's (Assert-FLNotOwnerInstance), never under a running
# game of the instance (a file it holds open), never a pool instance (the gate pool splits its own: gatepool.ps1 Split-FLGateLinks).
# -> the number of files split off
function Split-FLInstanceOwnLinks([string]$N, [string]$InstallRoot = (Join-Path $script:FLDataRoot 'Install')) {   # (-InstallRoot: nets_selftest's)
    Assert-FLNotOwnerInstance $N
    $dst = Join-Path $InstallRoot "instances\$N\Freelancer HD Edition"
    if (-not (Test-Path -LiteralPath $dst)) { return 0 }
    $count = 0   # (not $n: PowerShell names are case-blind, $n is the [string] $N)
    foreach ($f in Get-ChildItem -LiteralPath $dst -Recurse -File -Attributes !ReparsePoint) {
        $rel = $f.FullName.Substring($dst.Length + 1)
        if ($rel -notmatch $script:FLInstanceOwnRx -or $f.LinkType -ne 'HardLink') { continue }
        $tmp = "$($f.FullName).owncopy"
        # (a failure - a READ-ONLY linked file stops the Delete, and its attributes are the install's, so they are never cleared here -
        # throws with the temp copy removed while the linked file still stands; the second verifier of 297_ found it left behind)
        try { [IO.File]::Copy($f.FullName, $tmp, $true); [IO.File]::SetLastWriteTimeUtc($tmp, $f.LastWriteTimeUtc); [IO.File]::Delete($f.FullName); [IO.File]::Move($tmp, $f.FullName) }
        catch {
            $why = "$($_.Exception.Message)"
            if ((Test-Path -LiteralPath $f.FullName) -and (Test-Path -LiteralPath $tmp)) { [IO.File]::SetAttributes($tmp, [IO.FileAttributes]::Normal); [IO.File]::Delete($tmp) }
            throw "instance ${N}: $rel could not become its own copy ($why)$(if (Test-Path -LiteralPath $tmp) { "; its copy stays as $tmp" } else { '; nothing left behind' })"
        }
        $count++
    }
    $count
}
# Creates (or completes) instance <n>'s mirror of the test install: every file hard-linked, except what a game or a
# deploy writes per instance - the SAVE folder (copied: own saves, PerfOptions), logs, FLvibed's own files in EXE
# (deploy copies them; a linked DLL loaded by another instance could not be replaced) and the .ini files deploy and
# the modules rewrite. Returns the instance's install folder.
function New-FLInstance([int]$N) {
    Assert-FLNotOwnerInstance "$N"
    $src = Join-Path $script:FLDataRoot 'Install\Freelancer HD Edition'
    $dst = Join-Path $script:FLDataRoot "Install\instances\$N\Freelancer HD Edition"
    # the instance's own copies: everything a running game or our tools write (28 Oct 2026: EXE\FLMotion.tsv was a hard
    # link - two multiplayer clients on instances 21 / 22 wrote their motion traces interleaved into the MAIN install's
    # file; the EXE's .csv / .tsv / .jsonl recordings likewise). An existing instance's link to such a file is replaced by
    # a copy on the next call.
    $own = $script:FLInstanceOwnRx
    foreach ($f in Get-ChildItem -LiteralPath $src -Recurse -File) {
        $rel = $f.FullName.Substring($src.Length + 1)
        $to = Join-Path $dst $rel
        if (Test-Path -LiteralPath $to) {
            $it = Get-Item -LiteralPath $to
            if ($rel -match $own -and $it.LinkType -eq 'HardLink') {
                $tmp = "$to.copy"; Copy-Item -LiteralPath $to $tmp; [IO.File]::Delete($to); Move-Item -LiteralPath $tmp $to
            }
            continue
        }
        $null = New-Item -ItemType Directory -Force (Split-Path $to -Parent)
        if ($rel -match $own) { Copy-Item -LiteralPath $f.FullName $to }
        else { $null = New-Item -ItemType HardLink -Path $to -Target $f.FullName }
    }
    $dst
}

# The *.ini files the main install's EXE holds that a numbered instance's EXE lacks (names; none = complete). A mirror missing
# freelancer.ini makes the game show "Unable to read Freelancer config file (Freelancer.ini)" and exit at once, visibly (instance 21,
# 30 Nov 2026). The repair: New-FLInstance <n> (fills in what is missing, replaces nothing). deploy.ps1 refuses on a non-empty answer.
function Get-FLInstanceMissingIni([string]$MainExe, [string]$InstExe) {
    @(Get-ChildItem -LiteralPath $MainExe -Filter '*.ini' -File -ErrorAction SilentlyContinue |
        Where-Object { -not (Test-Path -LiteralPath (Join-Path $InstExe $_.Name)) } | ForEach-Object Name)
}

# PerfOptions.ini text with its size= line set to "W, H", every line keeping its own ending ($null when there is no size line).
# [^\r\n]*, not .*: `.` matches the \r of a CRLF line, and the rewrite dropped it (the file's bytes changed; 17 Nov 2026).
function Set-FLPerfSizeText([string]$Text, [string]$W, [string]$H) {
    if ($Text -notmatch '(?m)^size\s*=[^\r\n]*') { return $null }
    [regex]::Replace($Text, '(?m)^size\s*=[^\r\n]*', "size= $W, $H")
}

# Display mode and resolution of a game INSTANCE (never the main install: its options are the user's). How HD Edition
# sets them (its installer's Process_DisplayMode, read from github.com/FLHDE/freelancer-hd-edition-installer, 21 Oct 2026):
# the resolution is PerfOptions.ini [Display] size= W, H (per instance: SAVE is copied, not linked); the mode is three
# byte patches in Freelancer.exe - file 0x1B16CC = the immediate of `mov byte ptr [esp+79h], 0|1` at 0x5B16C8 (1 =
# fullscreen default, 0 = windowed), and the two high bytes of the window style pushed at 0x424777 and 0x42490A
# (`push 02CA0000h`: WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX; 0000 = borderless). The instance's
# Freelancer.exe is a hard link of the install's: the first mode change replaces it with a copy (the install keeps its
# bytes), and only an exe whose bytes at those offsets are the expected ones is patched (another build: refused).
# Fullscreen is exclusive fullscreen: it takes the screen - never for a background test while the user works.
function Set-FLInstanceDisplay([string]$N, [ValidateSet('borderless', 'windowed', 'fullscreen')][string]$Mode = 'borderless',
                               [string]$Size) {
    if (-not $N -or $N -eq '0') { throw 'Set-FLInstanceDisplay: instances only (a number >= 1 or a prepared folder''s name); the main install keeps the user''s options' }
    Assert-FLNotOwnerInstance $N
    $inst = Join-Path $script:FLDataRoot "Install\instances\$N\Freelancer HD Edition"
    $exe = Join-Path $inst 'EXE\Freelancer.exe'
    if (-not (Test-Path -LiteralPath $exe)) { throw "no instance $N at $inst (deploy.ps1 -Instance $N makes it)" }
    $item = Get-Item -LiteralPath $exe
    if ($item.LinkType -eq 'HardLink' -and @($item.Target).Count -gt 0) {   # break the link: a private copy
        $tmp = "$exe.copy"
        Copy-Item -LiteralPath $exe $tmp
        [IO.File]::Delete($exe)
        Move-Item -LiteralPath $tmp $exe
    }
    # a fresh exe copy is held briefly by the real-time scanner ("being used by another process", 21 Oct 2026): retry
    # (40 x 250 ms was too short under load: seen twice at the 1280x800 switch, 14 Nov 2026; now 60 s, and a game of this instance still running is named, not killed)
    $fs = $null
    for ($try = 0; -not $fs; $try++) {
        try { $fs = [IO.File]::Open($exe, 'Open', 'ReadWrite') }
        catch {
            if ($try -ge 240) {
                $holder = @(Get-Process -Name Freelancer -ErrorAction SilentlyContinue | Where-Object { try { $_.Path -eq $exe } catch { $false } } | ForEach-Object { "pid $($_.Id)" }) -join ', '
                throw "Set-FLInstanceDisplay: $exe stayed locked for 60 s ($($_.Exception.Message))$(if ($holder) { "; a game of this instance still runs it ($holder): stop it first" } else { '; no game of this instance runs it, so a scanner or another tool holds it' })"
            }
            Start-Sleep -Milliseconds 250
        }
    }
    try {
        $rd = { param($off, $n) $fs.Position = $off; $b = New-Object byte[] $n; [void]$fs.Read($b, 0, $n); ($b | ForEach-Object { $_.ToString('X2') }) -join '' }
        $wr = { param($off, [byte[]]$b) $fs.Position = $off; $fs.Write($b, 0, $b.Length) }
        # the sites must be what the HDE 0.7.1 exe has (either state): the opcode bytes before them, then the value
        if ((& $rd 0x1B16C8 4) -ne 'C6442479' -or (& $rd 0x1B16CC 1) -notin '00', '01') { throw "Freelancer.exe: unexpected bytes at 0x1B16C8 (not the HDE 0.7.1 build): mode not changed" }
        foreach ($o in 0x2477A, 0x2490D) {
            if ((& $rd ($o - 3) 3) -ne '680000' -or (& $rd $o 2) -notin '0000', 'CA02') { throw "Freelancer.exe: unexpected bytes at 0x$($o.ToString('X')) (not the HDE 0.7.1 build): mode not changed" }
        }
        $style = if ($Mode -eq 'windowed') { [byte[]](0xCA, 0x02) } else { [byte[]](0x00, 0x00) }
        & $wr 0x2477A $style; & $wr 0x2490D $style
        & $wr 0x1B16CC ([byte[]]@($(if ($Mode -eq 'fullscreen') { 1 } else { 0 })))
    } finally { $fs.Dispose() }
    if ($Size) {
        if ($Size -notmatch '^\s*(\d{3,4})\s*,\s*(\d{3,4})\s*$') { throw "Set-FLInstanceDisplay: -Size 'W, H' expected, got '$Size'" }
        $w = $Matches[1]; $h = $Matches[2]   # taken before the next -match overwrites $Matches (it wrote "size= ," once)
        $perf = Join-Path (Get-FLUserDataDir $inst) 'PerfOptions.ini'
        $text = Get-Content -LiteralPath $perf -Raw
        $new = Set-FLPerfSizeText $text $w $h
        if ($null -eq $new) { throw "no [Display] size in $perf" }
        [IO.File]::WriteAllText($perf, $new)
    }
    "instance ${N}: $Mode$(if ($Size) { ", $Size" })"
}

# The main install's display size (PerfOptions.ini [Display] size= W, H), the default for restoring an instance.
function Get-FLDisplaySize([string]$InstallDir = (Join-Path $script:FLDataRoot 'Install\Freelancer HD Edition')) {
    $perf = Join-Path (Get-FLUserDataDir $InstallDir) 'PerfOptions.ini'
    if ((Get-Content -LiteralPath $perf -Raw) -match '(?m)^size\s*=\s*(\d+)\s*,\s*(\d+)') { "$($Matches[1]), $($Matches[2])" } else { $null }
}

# The game's user-data folder for an install: <install>\SAVE when flplusplus saves in the game directory, else
# Documents\My Games\<save_folder_name> (the HDE default, shared with any other Freelancer).
function Get-FLUserDataDir([string]$InstallDir = (Get-FLInstallDir)) {
    $ini = Join-Path $InstallDir 'EXE\flplusplus.ini'
    $inDir = $false; $name = 'Freelancer'
    if (Test-Path -LiteralPath $ini) {
        foreach ($l in (Get-Content -LiteralPath $ini)) {
            if ($l -match '^\s*save_in_directory\s*=\s*(\S+)') { $inDir = $Matches[1] -match '^(true|1|yes)$' }
            elseif ($l -match '^\s*save_folder_name\s*=\s*(.+?)\s*$') { $name = $Matches[1] }
        }
    }
    if ($inDir) { return (Join-Path $InstallDir 'SAVE') }
    Join-Path ([Environment]::GetFolderPath('MyDocuments')) "My Games\$name"
}

# The single-player save folder (Accts\SinglePlayer under the user-data folder).
function Get-FLSaveDir([string]$InstallDir = (Get-FLInstallDir)) { Join-Path (Get-FLUserDataDir $InstallDir) 'Accts\SinglePlayer' }

# An NPC archetype by this install's name for it: the nickname itself when DATA\MISSIONS\npcships.ini has it (the main install, every numbered instance), else one of the
# same family whose level range covers it (fc_lr_pi_fighter_d1 on a mod with fc_lr_pi_fighter2_d1), else the name as given, which `spawn` refuses by name.
function Resolve-FLNpc([string]$Name, [string]$InstallDir = (Get-FLInstallDir)) {
    $ini = Join-Path $InstallDir 'DATA\MISSIONS\npcships.ini'
    if (-not (Test-Path -LiteralPath $ini) -or $Name -notmatch '^(.*?)\d*_d(\d+)') { return $Name }
    $family = $Matches[1]; $level = [int]$Matches[2]
    $all = @([regex]::Matches((Get-Content -LiteralPath $ini -Raw), '(?im)^\s*nickname\s*=\s*(\S+)') | ForEach-Object { $_.Groups[1].Value })
    if ($all -contains $Name) { return $Name }
    foreach ($n in $all) {
        if ($n -match "^$([regex]::Escape($family))\d*_d(\d+)(?:-(\d+))?$" -and $level -ge [int]$Matches[1] -and $level -le [int]$(if ($Matches[2]) { $Matches[2] } else { $Matches[1] })) { return $n }
    }
    $Name
}

# A fixture by this install's name for it. A mod's instance lacks the test install's fixtures, so tools\test\mkmodfixtures.ps1
# writes the mod's own and a map, <install>\SAVE\fixtures.map, one "SaveC702.fl<TAB>SaveF702.fl" a line. No map (every numbered instance, the main install): the name
# as given. A name the map lacks stays as given and fails where any missing save fails.
function Resolve-FLFixture([string]$Name, [string]$InstallDir = (Get-FLInstallDir)) {
    $map = Join-Path $InstallDir 'SAVE\fixtures.map'
    if (-not (Test-Path -LiteralPath $map)) { return $Name }
    $leaf = Split-Path $Name -Leaf
    if ($leaf -notmatch '\.fl$') { $leaf += '.fl' }
    foreach ($row in Get-Content -LiteralPath $map) {
        $from, $to = $row -split "`t", 2
        if ($to -and $from -ieq $leaf) { return $to }
    }
    $Name
}

# Throws when the test install would write to the shared default folder (the separation is off).
function Assert-FLDataSeparate([string]$InstallDir = (Get-FLInstallDir)) {
    $d = Get-FLUserDataDir $InstallDir
    if (-not $d.StartsWith($InstallDir, [StringComparison]::OrdinalIgnoreCase)) {
        throw "the test install's game data would go to $d (shared with personal installs): set save_in_directory = true in $InstallDir\EXE\flplusplus.ini"
    }
}
# route 1's world (harness\flworld.ps1): its definitions last, only while FLVIBED_WORLD is set (flbench world's verb net)
. (Join-Path $PSScriptRoot 'harness\flworld.ps1')
