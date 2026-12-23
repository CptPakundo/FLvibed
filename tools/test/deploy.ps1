# Builds FLvibed and deploys it into the test install (FLvibed\Install\Freelancer HD Edition).
#   deploy.ps1                 dev build: FLvibed.dll + the logic, FLvibedLogic.dll; if the game runs and FLvibed.dll is
#                              unchanged, the logic hot-reloads, otherwise the game restarts
#   deploy.ps1 -Impl           build only the logic and hot-reload it in the running game
#   deploy.ps1 -Release        the player build: FLvibed.dll alone (logic linked in, no hot reload); restarts
#   deploy.ps1 -Restart        stop the game, copy, start it
#   deploy.ps1 -NoStart        do not start the game
#   deploy.ps1 -Intro          let the startup movies play (otherwise each is skipped natively: `movieskip`)
#   deploy.ps1 -Save <file>    start, then load that save by name, natively (Load-FLSave); a save from outside the
#                              save folder is copied in first (Freelancer lists saves when it starts); never as
#                              AutoSave.fl / Restart.fl, never over a different file of that name unless -ReplaceSave
#   deploy.ps1 -Modules subtitles,controller
#                              which modules FLvibed.ini enables (default: both); takes effect at game start. A row of
#                              core\modules_rules.h is written only when named: -Modules subtitles,controller,speedrun=0
#   deploy.ps1 -Background     a test start that leaves the user alone: no focus taken, runs out of focus, sound
#                              muted (FLVIBED_BACKGROUND=1 for that process only); tests go on while the user works
#   deploy.ps1 -Shots          with -Background: run the screenshot / video sampler (tools\test\flshots.ps1) for this game session;
#                              OFF unless asked (maintainer, 4 Dec 2026: "I don't mind screenshots and videos being recorded IF
#                              THEY'RE NEEDED, I only mind a huge bloat of them being kept when they're not needed."). Folder: a
#                              run from a lane writes <lane>\scratch\shots\<time>, a run from main research\experience\shots\<time>
#   deploy.ps1 -Shots -ShotsDir <root>
#                              the same, session folders under <root> instead (implies -Shots)
#   deploy.ps1 -NoBuild        use the last build as it is (a sweep builds once, then starts each section with this)
#   deploy.ps1 -Instance <n>   parallel test games (n >= 1): Install\instances\<n> (a hard-linked mirror, made when
#                              missing), its own saves / logs / screenshots; the game and the tools of this process
#                              use channel <n> (FLVIBED_INSTANCE, tools\test\fldata.ps1). Build once first (-NoBuild here).
#                              Or a prepared folder's name (Install\instances\vanilla11c: the vanilla 1.1 install).
#   deploy.ps1 -GameArgs <s>   test-only: Freelancer.exe's command line, e.g. `-s127.0.0.1:2302` (the game's own direct
#                              connect to a server - the vanilla 1.1 client lists LAN servers by IPv6 link-local only);
#                              needs a fresh pwsh (the FLVWin type of an older deploy has no arguments overload)
#   deploy.ps1 -NoTestSwitch   start the game as a player's start: without FLVIBED_TEST=1 (the test switch every other start
#                              gets, for that process only), so it opens no debug channel; the start's wait then stops at
#                              once with "the debug channel is closed" (the check that a player's game has no channel)
#   deploy.ps1 -Instance <n> -Set 'hud_style=0'
#                              test-only: start values in the numbered instance's FLController.ini [Controller], written after
#                              the copy of the main install's file (below), so this start reads them; the next start without
#                              -Set copies the main install's file back. For what no verb can set before the start (a cold
#                              start's hud_style, or any row with the controller off: its channel has no `set`)
#   deploy.ps1 -Instance <n> -Fresh
#                              test-only (tests\game\new_player.ps1): start what is already in the numbered instance's EXE, as
#                              a new player's first start: no build, no copy, no FLvibed.ini written (no stamps: the
#                              settings reset and the first-start card run as on a fresh install), no settings synced
param([switch]$Impl, [switch]$Release, [switch]$Restart, [switch]$NoStart, [switch]$Intro, [string]$Save = '',
      [string[]]$Modules = @('subtitles', 'controller'), [switch]$Background, [switch]$ReplaceSave, [switch]$NoBuild,
      [string]$Instance = '', [string]$GameArgs = '', [switch]$NoTestSwitch, [string]$BootLabel = '', [string[]]$Set = @(),
      [switch]$Fresh, [switch]$Shots, [string]$ShotsDir = '')
$ErrorActionPreference = 'Stop'
# On route 1's world (a net's own script run by flbench world's verb net, tools\bench\engine\world_net.ps1): nothing is built, copied or
# started; the world must carry what this start asks, and its save is loaded on the world (tools\test\harness\flworld.ps1 Invoke-FLWorldDeploy)
if ($env:FLVIBED_WORLD) {
    . (Join-Path $PSScriptRoot 'harness\flctl.ps1'); . (Join-Path $PSScriptRoot 'harness\flsub.ps1')
    Invoke-FLWorldDeploy $PSBoundParameters
    return
}
# The no-games mode (tools\test\nogames.ps1; the maintainer, 22 Nov 2026): while ..\.flvibed\no_games.flag exists every start is refused
# here, before any build, copy or instance is touched; -NoStart (a deploy without a game) goes on
. (Join-Path $PSScriptRoot 'nogames.ps1')
if (-not $NoStart) { Assert-FLGamesAllowed "tools\test\deploy.ps1$(if ($Instance) { " -Instance $Instance" })" }
# -Instance: a number (a hard-linked mirror, made when missing) or the name of a prepared instance folder
# (Install\instances\vanilla11c: its own install, e.g. vanilla 1.1; 29 Oct 2026). '' / 0 = the main install.
$hasInst = $Instance -and $Instance -ne '0'
# (-Fresh is tests\game\new_player.ps1's start: a numbered instance or a prepared vanilla 1.1 install, the names Get-FLInstanceRefusal admits)
if ($Fresh -and (-not $hasInst -or ($Instance -notmatch '^\d+$' -and @('vanilla11', 'vanilla11c') -cnotcontains $Instance))) { throw '-Fresh: a numbered test instance or vanilla11 / vanilla11c only (-Instance <n>)' }
if ($Fresh -and ($Impl -or $Set.Count -or $Save)) { throw '-Fresh starts what the instance holds: no -Impl, -Set or -Save' }

$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent                       # FLvibed
# Parallel lanes (tools\test\lane.ps1, 12 Nov 2026): a lane reserves one game instance in ..\.flvibed\lanes.json. A lane deploys
# only there, and no other checkout deploys there - a game started through a lane's Install junction reports the lane's
# path, so another checkout's Get-FLGameProcess would not see it and would start a second game on the same instance.
$lanesFile = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }) 'lanes.json'   # (the local state: CONTRIBUTING.md "Local state")
# The gate pool (tools\test\gatepool.ps1, audit 297_): instances 41-44 are lent per run by tools\test\nets.ps1; a deploy there goes ahead only
# from the checkout that holds the lease (any lane, or main), and from no checkout at all when nobody does (fails closed)
. (Join-Path $PSScriptRoot 'gatepool.ps1')
$poolInst = if ($hasInst) { Get-FLGatePoolName "$Instance" } else { '' }
if ($poolInst) {
    $why = Get-FLGateLeaseRefusal $poolInst $root
    if ($why) { throw "deploy to instance $Instance refused: $why" }
}
elseif (Test-Path -LiteralPath $lanesFile) {
    $lanes = @((Get-Content -LiteralPath $lanesFile -Raw | ConvertFrom-Json).lanes | Where-Object { $_ })
    $here = [IO.Path]::GetFullPath($root).TrimEnd('\')
    $myLane = $lanes | Where-Object { [IO.Path]::GetFullPath($_.path).TrimEnd('\') -ieq $here } | Select-Object -First 1
    $want = if ($hasInst) { "$Instance" } else { '' }
    # a lane may also deploy to a prepared vanilla 1.1 install (vanilla11 / vanilla11c) for a check; Get-FLInstanceRefusal below
    # then refuses a reserved one, a running game and recent logs (17 Nov 2026)
    # (and flbench prove's throw-away copies, proof_<key>_<n>: tools\bench\classic\prove_game.ps1's, reserved by no lane)
    $laneToNamed = $myLane -and (@('vanilla11', 'vanilla11c') -ccontains $want -or $want -cmatch '^proof_[0-9a-f]{16}_\d$')
    if ($myLane -and -not $laneToNamed -and $want -ne "$($myLane.instance)") { throw "this checkout is lane $($myLane.name): it deploys only to its instance $($myLane.instance) (-Instance $($myLane.instance); tools\test\lane.ps1 status)" }
    $owner = $lanes | Where-Object { $want -and "$($_.instance)" -eq $want } | Select-Object -First 1
    if ($owner -and ($laneToNamed -or -not $myLane)) { throw "instance $want is reserved by lane $($owner.name) ($($owner.path)): deploy from that lane, or use another instance (tools\test\lane.ps1 status)" }
}
# Parse every harness script first: one syntax slip ("$name:" in a string, twice on 20 Oct 2026) broke the whole
# dot-sourced harness and surfaced only as "Get-FLGameProcess is not recognized" inside a test.
foreach ($ps in Get-ChildItem (Join-Path $root 'tools') -Filter *.ps1 -Recurse) {
    $perr = $null
    $null = [Management.Automation.Language.Parser]::ParseFile($ps.FullName, [ref]$null, [ref]$perr)
    if ($perr) { throw "harness script does not parse: $($ps.Name) line $($perr[0].Extent.StartLineNumber): $($perr[0].Message)" }
}
if ($hasInst) { $env:FLVIBED_INSTANCE = "$Instance" }
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\harness\flctl.ps1')
if ($laneToNamed) {
    $why = Get-FLInstanceRefusal -Instance $Instance -CheckoutRoot $root -LaneMayUseNamed
    if ($why) { throw "lane deploy to $Instance refused: $why" }
}
if ($hasInst -and -not (Test-Path (Join-Path (Get-FLInstallDir) 'EXE\Freelancer.exe'))) {
    if ($Instance -notmatch '^\d+$') { throw "instance ${Instance}: no install at $(Get-FLInstallDir) (named instances are prepared by hand)" }
    "instance ${Instance}: mirror -> " + (New-FLInstance ([int]$Instance))
}
# An instance mirror that lacks an ini the main install has would start a game that shows an error dialog and exits (instance 21, 30 Nov 2026)
if ($hasInst -and $Instance -match '^\d+$') {
    $miss = @(Get-FLInstanceMissingIni (Join-Path $script:FLDataRoot 'Install\Freelancer HD Edition\EXE') (Join-Path (Get-FLInstallDir) 'EXE'))
    if ($miss.Count) { throw "instance ${Instance}: its EXE lacks $($miss -join ', ') that the main install has (the game would show 'Unable to read Freelancer config file' and exit). Repair: re-mirror from the main install: . tools\test\fldata.ps1; New-FLInstance $Instance" }
}
# what a game or a tool writes in place is the instance's own copy, never a hard link into the test install and every other instance
# (tools\test\fldata.ps1 Split-FLInstanceOwnLinks; 21 Nov 2026, the verifier of 297_: gls_workaround.txt, EXE\grab\times.txt and the
# autopilot's EXE\FLvibed\ranges.tsv were written through such links, into the maintainer's instances too). Not under a running game of
# the instance; not on a pool instance (the gate pool splits its own before its index)
if ($hasInst -and $Instance -match '^\d+$' -and -not $poolInst -and
    -not @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -match ('\\Install\\instances\\' + [regex]::Escape("$Instance") + '\\') }).Count) {   # (from any checkout)
    $nSplit = Split-FLInstanceOwnLinks "$Instance"
    if ($nSplit) { "instance ${Instance}: $nSplit linked file(s) a game or a tool writes made the instance's own copies" }
}
$exeDir = Join-Path (Get-FLInstallDir) 'EXE'
# The test install's game data stays in the install (user, 18 Oct 2026: nothing of this project's game in the places a
# personal Freelancer install uses): refuse to run it while flplusplus would write to the shared Documents folder.
Assert-FLDataSeparate
# (flsweep's attended fullscreen row sets FLVIBED_ATTENDED: the maintainer watches and the screen may be taken)
if ($Background -and -not $env:FLVIBED_ATTENDED) { Assert-FLNoFullscreen $exeDir }
if ($Impl -and $Release) { throw '-Impl hot-reloads the dev build; the release build has no separate logic DLL' }

# ---------------------------------------------------------------- build
$config = if ($Release) { 'release' } else { 'dev' }
$target = if ($Impl) { 'impl' } else { $config }
$build = Join-Path $root "build\$config"
if ($Fresh) {
    if (-not (Test-Path (Join-Path $exeDir 'FLvibed.dll'))) { throw "-Fresh: no FLvibed.dll in $exeDir (the caller puts the package there)" }
} elseif ($NoBuild) {
    if (-not (Test-Path (Join-Path $build 'FLvibed.dll'))) { throw "-NoBuild: no $config build in $build" }
    # (P11g: another session's uncommitted edit reached a build that would have counted as a check on the clean code)
    $info = Join-Path $build 'build_info.txt'
    if ((Test-Path $info) -and (Get-Content $info -Raw) -match '\+dirty') { Write-Warning "-NoBuild: the $config build is +dirty, not any commit: do not count this run ($((Get-Content $info -Raw).Trim()))" }
} else {
    # through the machine-wide build lock: a deploy beside another session's build breaks both build\ folders
    & (Join-Path $PSScriptRoot '..\build\buildlock.ps1') $target
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
}

# ---------------------------------------------------------------- install configuration
# dacom.ini [Libraries]: FLvibed.dll first and last; the old per-module host DLLs go.
$dacom = Join-Path $exeDir 'dacom.ini'
$lines = [Collections.Generic.List[string]](Get-Content $dacom)
$changed = $false
foreach ($old in 'FLSubtitles.dll', 'FLController.dll') {
    for ($k = $lines.Count - 1; $k -ge 0; $k--) { if ($lines[$k] -match "^\s*$([regex]::Escape($old))\s*$") { $lines.RemoveAt($k); $changed = $true } }
}
# (first and last, as the setup lists it: tools\setup\setup.cpp DacomPlace; a later line already there keeps its place)
$i = $lines.FindIndex({ param($l) $l.Trim() -ieq '[Libraries]' })
if ($i -lt 0) { throw "dacom.ini has no [Libraries] section: $dacom" }
$j = $i + 1
while ($j -lt $lines.Count -and $lines[$j] -notmatch '^\s*\[') { $j++ }
$entries = @(for ($k = $i + 1; $k -lt $j; $k++) { if ($lines[$k].Trim() -and $lines[$k].Trim()[0] -ne ';') { $k } })
$ours = @($entries | Where-Object { $lines[$_] -match '^\s*FLvibed\.dll\b' })
$first = $ours.Count -and $ours[0] -eq $entries[0]
if (-not ($ours | Where-Object { $_ -ne $entries[0] })) { $lines.Insert($(if ($entries.Count) { $entries[-1] + 1 } else { $i + 1 }), 'FLvibed.dll'); $changed = $true }
if (-not $first) { $lines.Insert($i + 1, 'FLvibed.dll'); $changed = $true }
if ($changed) { Set-Content $dacom $lines -Encoding ascii; 'dacom.ini: FLvibed.dll listed first and last (old module DLLs removed)' }

# FLvibed.ini: enabled modules (read once at game start)
$known = 'subtitles', 'controller'
$rows = 'hud', 'autopilot', 'speedrun', 'display', 'npc', 'movies'   # absent = inherited (core\modules_rules.h)
$named = [ordered]@{}
foreach ($m in ($Modules -split ',')) {   # (one string through pwsh -File)
    $name, $value = $m -split '=', 2
    if ($known + $rows -notcontains $name) { throw "unknown module $name (known: $(($known + $rows) -join ', '))" }
    $named[$name] = if ($null -eq $value) { 1 } else { [int]$value }
}
# + the settings stamp (core\settings_reset.h kVersion): a test start never runs the release's settings reset
# + the first card's stamp (docs\UI_OPTIONS.md 5a): a test start never stalls on the first-start card; a test of the card clears it, or opens it with `ui card`
$lines = @($known | ForEach-Object { "$_ = $([int]($named[$_] -eq 1))" }) + @($rows | Where-Object { $named.Contains($_) } | ForEach-Object { "$_ = $($named[$_])" })
$ini = "[Modules]`r`n" + ($lines -join "`r`n") + "`r`n" +
    "[FLvibed]`r`nsettings_version = 3`r`nfirst_card = 2`r`n"   # (2: the card seen with its flash warning, core\settings_reset.h kCardWithWarning; 1 shows it once more)
$iniPath = Join-Path $exeDir 'FLvibed.ini'
$iniChanged = -not $Fresh -and (-not (Test-Path $iniPath) -or ((Get-Content $iniPath -Raw) -ne $ini))
if ($iniChanged) { [IO.File]::WriteAllText($iniPath, $ini) }

# A numbered test instance plays the main install's settings: its FLController.ini / FLSubtitles.ini (written by the
# options page or `config save` in an instance game, not hard links) are made the main install's again before the
# start, the old one kept beside it as <name>.<time>.bak. Why: instance 3 flew M13 for days with its own 25 Oct
# [Autopilot] values (static_hold_gap 10, ring_request 10, ...) while 1 and 2 had none - a confound in every set that
# rotates arms over instances (run-judge, Q4 probe, 30 Oct 2026). A setting under test goes through flleg -ApSet.
# The tests never fetch a font: FLController.ini's [Controller] hud_font_source is pinned 1 over the main install's (the product's
# default is 3, the maintainer's whole order of 18 Dec 2026, and a PC without Agency FB anywhere would download it; 1 = the
# installs and the PC, no download; not 0, which a file below settings_rev 1 reads as 3: core\ui\shared_rows.h kCarry); -Set
# below may still set another level for one start.
function Pin-IniKey([string]$text, [string]$k, [string]$v) {
    $line = "$k = $v"; $rx = "(?m)^[ \t]*$([regex]::Escape($k))[ \t]*=[^\r\n]*"
    # (the head without its line end: taken with it, the line put after it made "\r\r\n", and the next pass, finding no head, wrote a second
    # [Controller] at the file's end, which nobody reads - every -Set was lost. \r*: a file broken so is found again)
    $head = [regex]::Match($text, '(?m)^\[Controller\][ \t]*(?=\r*$)')
    if (-not $head.Success) { return $text.TrimEnd() + $(if ($text.Trim()) { "`r`n" } else { '' }) + "[Controller]`r`n$line`r`n" }
    $rest = $text.Substring($head.Index + $head.Length); $next = [regex]::Match($rest, '(?m)^\[')
    $body = if ($next.Success) { $rest.Substring(0, $next.Index) } else { $rest }
    # (the key in any case, as the game's ini reads find it; the value as it is, a $ in it no group's)
    $body = if ($body -match $rx) { $body -ireplace $rx, $line.Replace('$', '$$') } else { "`r`n$line" + $body }
    $text.Substring(0, $head.Index + $head.Length) + $body + $(if ($next.Success) { $rest.Substring($next.Index) } else { '' })
}
$iniSynced = $false
if ($hasInst -and $Instance -match '^\d+$' -and -not $Fresh) {
    $mainExe = Join-Path $root 'Install\Freelancer HD Edition\EXE'
    foreach ($n in 'FLController.ini', 'FLSubtitles.ini') {
        $mine = Join-Path $exeDir $n; $theirs = Join-Path $mainExe $n
        if ($n -eq 'FLController.ini') { # (the main install's text with the pin: compared as text, written as a new file)
            $want = Pin-IniKey $(if (Test-Path $theirs) { [IO.File]::ReadAllText($theirs) } else { '' }) 'hud_font_source' '1'
            if ((Test-Path $mine) -and [IO.File]::ReadAllText($mine) -ceq $want) { continue }
            if (Test-Path $mine) { [IO.File]::Move($mine, "$mine.$(Get-Date -Format yyyyMMdd_HHmmss).bak") }
            [IO.File]::WriteAllText($mine, $want)
            "instance ${Instance}: $n set to the main install's, hud_font_source pinned 1 (the old one kept as .bak)"
            $iniSynced = $true
            continue
        }
        $same = if (Test-Path $theirs) { (Test-Path $mine) -and (Get-FileHash $mine).Hash -eq (Get-FileHash $theirs).Hash } else { -not (Test-Path $mine) }
        if ($same) { continue }
        if (Test-Path $mine) { [IO.File]::Move($mine, "$mine.$(Get-Date -Format yyyyMMdd_HHmmss).bak") }
        if (Test-Path $theirs) { [IO.File]::Copy($theirs, $mine) }
        "instance ${Instance}: $n set to the main install's (the old one kept as .bak)"
        $iniSynced = $true
    }
}
# -Set: start values written over the copy above (a numbered instance only: the main install's file is the one every instance copies)
if ($Set.Count) {
    if (-not ($hasInst -and $Instance -match '^\d+$')) { throw '-Set: a numbered test instance only (-Instance <n>)' }
    $file = Join-Path $exeDir 'FLController.ini'
    $text = if (Test-Path $file) { [IO.File]::ReadAllText($file) } else { '' }
    foreach ($kv in ($Set -split ',')) {
        $k, $v = $kv -split '=', 2
        $k = $k.Trim(); if (-not $k -or $null -eq $v) { throw "-Set: '$kv' is not key=value" }
        $text = Pin-IniKey $text $k $v.Trim()
    }
    # (a new file, never written through: the instance is a hard-linked mirror, and a link would carry the values into the main install)
    if (Test-Path $file) { [IO.File]::Delete($file) }
    [IO.File]::WriteAllText($file, $text)
    "instance ${Instance}: FLController.ini start values $($Set -join ', ') (this start only)"
    $iniSynced = $true
}

# ---------------------------------------------------------------- restart decision
$running = Get-FLGameProcess | Where-Object { -not $_.HasExited }   # this instance's game only; a game being killed is not running
$hostChanged = $false
if (-not $Impl -and -not $Fresh) {
    $deployed = Join-Path $exeDir 'FLvibed.dll'
    $hostChanged = -not (Test-Path $deployed) -or ((Get-FileHash $deployed).Hash -ne (Get-FileHash (Join-Path $build 'FLvibed.dll')).Hash)
}
# (-Impl never restarts for the ini files: the hot reload is the point, and the running game keeps its settings in memory. On 7 Nov 2026 every
# -Impl restarted: the game itself adds `settings_moved=2` to FLvibed.ini, so the file never matched, and a written FLController.ini was put
# back. A change of [Modules] needs a start: -Restart)
# (the unattended-run boot ledger that stood here was deleted with that machinery on 25 Nov 2026, the maintainer's word;
# -BootLabel is still accepted and now unused)
if ($Restart -or (($hostChanged -or (($iniChanged -or $iniSynced) -and -not $Impl)) -and $running)) {
    if ($running) {
        $running | Stop-Process -Force
        $running | Wait-Process -Timeout 10 -ErrorAction SilentlyContinue
    }
    $running = $null
}
if (-not $running) {
    # Windows releases the loaded DLLs a moment after the process ends: wait until every one of ours can be written
    # (was: FLvibed.dll only - a release deploy then failed on a hot-reload copy, FLvibedLogic.run0.dll, 19 Oct;
    # and only when deploy itself stopped the game - a game killed just before by a test script left FLvibed.dll
    # locked and the copy failed, 20 Oct 2026).
    $sw = [Diagnostics.Stopwatch]::StartNew()
    foreach ($dll in @(Get-ChildItem $exeDir -Filter 'FL*.dll' | ForEach-Object FullName)) {
        while ($sw.Elapsed.TotalSeconds -lt 15) {
            try { [IO.File]::Open($dll, 'Open', 'ReadWrite', 'None').Dispose(); break } catch { Start-Sleep -Milliseconds 100 }
        }
    }
}

# ---------------------------------------------------------------- copy
# A DLL can be locked again for a moment right after the unlock wait (seen 20 Oct 2026: the open test passed, the copy
# failed; the file was free seconds later - a scan of the just-released image is the likely holder): retry up to 15 s.
function Copy-Retry([string]$from, [string]$to) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        try { Copy-Item $from $to -Force -ErrorAction Stop; return }
        catch { if ($sw.Elapsed.TotalSeconds -ge 15) { throw }; Start-Sleep -Milliseconds 250 }
    }
}
if (-not $Fresh) {   # (-Fresh: the caller put the package's files in place; nothing of this checkout goes over them)
New-Item -ItemType Directory -Force (Join-Path $exeDir 'FLSubtitles') | Out-Null
foreach ($f in 'subtitles.tsv', 'movies.tsv', 'mixes.tsv', 'movie_frames.tsv', 'speaker_colors.tsv', 'word_times.tsv') {
    $src = Join-Path $root "modules\subtitles\data\$f"
    if (-not (Test-Path $src)) { throw "shipped file missing: $src" }   # never skipped in silence: a moved file would just not arrive
    Copy-Item $src (Join-Path $exeDir "FLSubtitles\$f") -Force
}
# FLvibed's own shipped files (EXE\FLvibed\): the maneuver bar's autopilot icon mesh (modules\autopilot\data\autopilot.3db, built by
# tools\build\mk3db.py; the host falls back to the overlay-drawn glyph when it is missing)
# (a new file, never written through: an instance's EXE\FLvibed\ and FLvibed.build.txt are hard links of the main install's until
# the first write, and Copy-Item -Force wrote INTO the link - every instance and the main install then held the last deploy's build
# stamp, which the exit watcher's -Build reads below (the preflight reads the checkout's build\<cfg>\build_info.txt, nets.ps1:166);
# found by the gate pool's byte-for-byte check, audit 297_, 21 Nov 2026)
function Copy-AsNewFile([string]$from, [string]$to) { if (Test-Path -LiteralPath $to) { [IO.File]::Delete($to) }; Copy-Item -LiteralPath $from $to }
New-Item -ItemType Directory -Force (Join-Path $exeDir 'FLvibed') | Out-Null
foreach ($f in 'autopilot.3db') {
    $src = Join-Path $root "modules\autopilot\data\$f"
    if (-not (Test-Path $src)) { throw "shipped file missing: $src" }
    Copy-AsNewFile $src (Join-Path $exeDir "FLvibed\$f")
}
# HUD 2's houses (tools\bench\houses\*.json) and the arch dress each names (tools\bench\dresses\) as EXE\FLvibed\houses\ and
# houses\dresses\ (modules\hud\src\h2_game.cpp Houses: a missing or broken one draws the base); the folders hold exactly this checkout's
$housesDir = Join-Path $exeDir 'FLvibed\houses'
New-Item -ItemType Directory -Force (Join-Path $housesDir 'dresses') | Out-Null
Get-ChildItem $housesDir, (Join-Path $housesDir 'dresses') -Filter '*.json' -File | ForEach-Object { [IO.File]::Delete($_.FullName) }
foreach ($h in Get-ChildItem (Join-Path $root 'tools\bench\houses') -Filter '*.json' -File) {
    Copy-AsNewFile $h.FullName (Join-Path $housesDir $h.Name)
    $d = (Get-Content -Raw -LiteralPath $h.FullName | ConvertFrom-Json).dress
    if (-not $d) { continue }
    $src = Join-Path $root "tools\bench\dresses\$d"
    if (-not (Test-Path -LiteralPath $src)) { throw "shipped file missing: $src (named by $($h.Name))" }
    Copy-AsNewFile $src (Join-Path $housesDir "dresses\$d")
}
# the house typefaces (modules\hud\data\typefaces\: font files, licences, typefaces.tsv) and the type scheme, for HUD 2 (h2_housetype.h)
New-Item -ItemType Directory -Force (Join-Path $exeDir 'FLvibed\typefaces') | Out-Null
foreach ($t in @(Get-ChildItem -LiteralPath (Join-Path $root 'modules\hud\data\typefaces') -File) + @(Get-Item -LiteralPath (Join-Path $root 'tools\bench\type_scheme.tsv'))) {
    $to = Join-Path $exeDir "FLvibed\typefaces\$($t.Name)"
    # (an equal file is left alone: a running game holds the fonts it loaded open, and -Impl reloads the logic under it)
    if ((Test-Path -LiteralPath $to) -and (Get-Item -LiteralPath $to).Length -eq $t.Length -and (Get-FileHash -LiteralPath $to).Hash -eq (Get-FileHash -LiteralPath $t.FullName).Hash) { continue }
    Copy-AsNewFile $t.FullName $to
}
# the flight HUD's looks (modules\hud\data\looks\*.tsv; h2_game.cpp Looks); the folder holds exactly this checkout's
$looksDir = Join-Path $exeDir 'FLvibed\looks'
New-Item -ItemType Directory -Force $looksDir | Out-Null
Get-ChildItem -LiteralPath $looksDir -Filter '*.tsv' -File | ForEach-Object { [IO.File]::Delete($_.FullName) }
foreach ($l in Get-ChildItem -LiteralPath (Join-Path $root 'modules\hud\data\looks') -File) { Copy-AsNewFile $l.FullName (Join-Path $looksDir $l.Name) }
if (-not $Impl) { Copy-Retry (Join-Path $build 'FLvibed.dll') (Join-Path $exeDir 'FLvibed.dll') }
# what the build was built from (buildlock.ps1 Write-FLBuildInfo; flleg.ps1 records it per run)
$info = Join-Path $build 'build_info.txt'
# (a new file, Copy-AsNewFile above: written through the shared hard link, a game also read another lane's build as its own in
# the scenes' head and hud2 bench record's build line - audit 306_)
if (Test-Path $info) { Copy-AsNewFile $info (Join-Path $exeDir 'FLvibed.build.txt') }
$logic = 'FLvibedLogic.dll'
foreach ($f in @($logic) + 'FLSubtitlesImpl.dll', 'FLControllerImpl.dll', 'FLSubtitles.dll', 'FLController.dll') {
    $p = Join-Path $exeDir $f
    if ($Release -or $f -ne $logic) { if (Test-Path $p) { Remove-Item -LiteralPath $p -Force } }   # not used
    else { Copy-Retry (Join-Path $build $f) $p }
}
}
# the dev build's hot-reload copies: unused in a release; before P1 each module had its own
Get-ChildItem $exeDir -Filter 'FL*Impl.run*.dll' | Remove-Item -Force
if ($Release) { Get-ChildItem $exeDir -Filter 'FLvibedLogic.run*.dll' | Remove-Item -Force }

# ---------------------------------------------------------------- hot reload or start
$on = @{ subtitles = $named['subtitles'] -eq 1; controller = $named['controller'] -eq 1 }
if ($running) {   # one reload for all the logic, through either module's channel
    if ($on.controller) { 'logic -> ' + (Send-FL 'reload') } elseif ($on.subtitles) { 'logic -> ' + (Send-FLS 'reload') }
    return
}
if ($NoStart) { return }
$saveName = ''
if ($Save) {
    $Save = Resolve-FLFixture $Save   # (a mod's own fixture; no map, the name as given)
    # Freelancer lists the saves it finds when it starts: a save from elsewhere is copied into the save folder under
    # its own name first; it is loaded by name (Load-FLSave) once the main menu runs.
    $saveDir = Get-FLSaveDir # the test install's own folder (tools\test\fldata.ps1), never a personal install's
    $saveName = Split-Path $Save -Leaf
    if ($saveName -notmatch '\.fl$') { $saveName += '.fl' }
    if (Test-Path -LiteralPath $Save) {
        $dst = Join-Path $saveDir $saveName
        if ((Resolve-Path -LiteralPath $Save).Path -ne $dst) {
            # The save folder is the user's own (shared with their play): never AutoSave.fl / Restart.fl, never replace a
            # different file of the same name unless -ReplaceSave (was: Copy-Item -Force, 18 Oct 2026).
            if ($saveName -in 'AutoSave.fl', 'Restart.fl') { throw "refused: $saveName is the player's own file name; copy it under another name" }
            $same = (Test-Path -LiteralPath $dst) -and
                    (Get-FileHash -LiteralPath $dst).Hash -eq (Get-FileHash -LiteralPath $Save).Hash
            if ((Test-Path -LiteralPath $dst) -and -not $same -and -not $ReplaceSave) {
                throw "refused: $dst exists with other content (pass -ReplaceSave to replace it)"
            }
            if (-not $same) { Copy-Item -LiteralPath $Save $dst -Force }
        }
    } elseif (-not (Test-Path -LiteralPath (Join-Path $saveDir $saveName))) { throw "save not found: $Save" }
}
# Freelancer's load screen lists at most 256 saves (verified 20 Oct 2026: 261 files, 256 listed, the requested
# Save6380 missing - "no save in the load screen"); test runs add the missions' own key saves (Act_Save) every time.
# Above 240 the oldest hex-named saves the repository does not name (the missions' own Act_Save files) move to
# SAVE\overflow\ (kept, never deleted); the requested save, every save the repository names, and AutoSave / Restart
# stay.
$fullDir = Get-FLSaveDir
$all = @(Get-ChildItem -LiteralPath $fullDir -Filter '*.fl' -ErrorAction SilentlyContinue)
if ($all.Count -gt 240) {
    $over = Join-Path (Get-FLInstallDir) 'SAVE\overflow'
    New-Item -ItemType Directory -Force $over | Out-Null
    # Never a save the repository names (fixtures, campaign saves the tests use: the CLAUDE.md files, the harness and
    # research tools, the mission docs) - only the ones the missions write themselves (20 Oct 2026: the fixtures
    # SaveC700-C704 and Save2b9b went to overflow - "C700" is hex too - and their tests found no save).
    $named = @{}
    $docs = @(Get-ChildItem -LiteralPath $root -Filter 'CLAUDE.md' -Recurse -Depth 2 -ErrorAction SilentlyContinue) +
            @(Get-ChildItem -LiteralPath (Join-Path $root 'tools\test\harness') -Filter '*.ps1' -Recurse -ErrorAction SilentlyContinue) +
            @(Get-ChildItem -LiteralPath (Join-Path $root 'research\tools') -Filter '*.ps1' -ErrorAction SilentlyContinue) +
            @(Get-ChildItem -LiteralPath (Join-Path $root 'docs\game\missions') -Filter '*.md' -ErrorAction SilentlyContinue) +
            @(Get-Item -LiteralPath (Join-Path $root 'docs\STATE.md') -ErrorAction SilentlyContinue)
    foreach ($m in ($docs | Select-String -Pattern 'Save[0-9A-Za-z]{4}\b' -AllMatches)) {
        foreach ($x in $m.Matches) { $named["$($x.Value).fl".ToLower()] = $true }
    }
    $movable = @($all | Where-Object { $_.Name -match '^Save[0-9a-fA-F]{4}\.fl$' -and -not $named[$_.Name.ToLower()] -and
                                       $_.Name -ne $saveName } | Sort-Object LastWriteTime)
    $n = [Math]::Min($movable.Count, $all.Count - 200)
    foreach ($f in $movable | Select-Object -First $n) { Move-Item -LiteralPath $f.FullName (Join-Path $over $f.Name) -Force }
    "saves: $($all.Count) in the folder (load screen limit 256): moved the $n oldest SaveXXXX to $over"
}
if (-not ('FLVWin' -as [type])) {
    Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public static class FLVWin {
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct STARTUPINFO {
    public int cb; public string r, d, t; public int x, y, w, h, cx, cy, fill, flags; public short show, r2;
    public IntPtr r3, i, o, e; }
  [StructLayout(LayoutKind.Sequential)] struct PROCESS_INFORMATION { public IntPtr hp, ht; public int pid, tid; }
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcess(
    string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, int flags, IntPtr env, string dir,
    ref STARTUPINFO si, out PROCESS_INFORMATION pi);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  // Starts a program with its first window shown inactive (SW_SHOWNOACTIVATE): it does not take the focus.
  public static int StartInactive(string exe, string dir) { return StartInactive(exe, dir, null); }
  public static int StartInactive(string exe, string dir, string args) {
    var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si); si.flags = 1; si.show = 4;
    PROCESS_INFORMATION pi;
    if (!CreateProcess(exe, string.IsNullOrEmpty(args) ? null : "\"" + exe + "\" " + args, IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, dir, ref si, out pi))
      throw new System.ComponentModel.Win32Exception();
    CloseHandle(pi.hp); CloseHandle(pi.ht); return pi.pid;
  }
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, EnumProc f, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  // A startup movie is playing: Movie.dll's DirectShow renderer window is a child of the game window.
  public static bool MoviePlaying(IntPtr game) {
    bool found = false;
    EnumChildWindows(game, (h, l) => { var s = new StringBuilder(64); GetClassName(h, s, 64);
      if (s.ToString() == "VideoRenderer") { found = true; return false; } return true; }, IntPtr.Zero);
    return found;
  }
}
'@
}
$flExe = Join-Path $exeDir 'Freelancer.exe'
# Keep the previous sessions' logs (each start rewrites them; 19 Oct 2026: a test death's evidence was lost to the next
# start): EXE\logs\<session>_<name>, the last 10 sessions. A session's stamp is its own start time, shared by its
# screenshot folder (research\experience\shots\<session>) - frames and log of one test pair up (user, 19 Oct 2026:
# read the ongoing session's log beside its frames; was: archived under the NEXT start's time). The current session's
# stamp: EXE\logs\current-session.txt; its log is the live EXE\FLController.log.
$logDir = Join-Path $exeDir 'logs'
$stamp = Get-Date -Format 'yyyy-MM-dd_HHmmss'
$null = New-Item -ItemType Directory -Force $logDir
$sessionFile = Join-Path $logDir 'current-session.txt'
$prev = if (Test-Path $sessionFile) { (Get-Content $sessionFile -TotalCount 1).Trim() } else { '' }
if (-not $running) {   # a hot reload keeps its session (and its live log)
    foreach ($n in 'FLController.log', 'FLSubtitles.log') {
        $l = Join-Path $exeDir $n
        if (Test-Path -LiteralPath $l) {
            $name = if ($prev) { $prev } else { (Get-Item -LiteralPath $l).LastWriteTime.ToString('yyyy-MM-dd_HHmmss') }
            Copy-Item -LiteralPath $l (Join-Path $logDir "${name}_$n") -Force
        }
    }
    if (-not $NoStart) { [IO.File]::WriteAllText($sessionFile, $stamp) }
}
# Test evidence is kept (user, 20 Oct 2026: no pruning for now - logs and screenshots are small and may explain a
# regression later; the passing M04 run's log was lost to the old 20-file limit, the one needed to diagnose a death):
# session logs (EXE\logs), run folders (research\experience\runs), screenshot sessions with their videos
# (research\experience\shots). Instead each start reports their size and warns above $warnGB, for the user to decide.
$warnGB = 20
$evidence = @($logDir, (Join-Path $root 'research\experience\runs'), (Join-Path $root 'research\experience\shots')) |
    Where-Object { Test-Path $_ }
$evidenceGB = (($evidence | ForEach-Object { Get-ChildItem $_ -Recurse -File -ErrorAction SilentlyContinue } |
                Measure-Object Length -Sum).Sum) / 1GB
if ($evidenceGB -gt $warnGB) { "WARNING: test evidence (logs, runs, shots) is {0:N1} GB (> {1} GB): ask the user about pruning" -f $evidenceGB, $warnGB }
# The test switch (core\common.h TestSwitch): FLVIBED_TEST=1 opens the debug channels, in the game's environment only
# (taken out of this process again in the same statement's finally: never stored, the player's own starts never have it).
$testSwitch = if ($NoTestSwitch) { $null } else { '1' }
Assert-FLGamesAllowed 'tools\test\deploy.ps1 (its game start)'   # (again at the start itself: no path below reaches it unchecked)
if ($Background) {
    # A background test start: FLVIBED_BACKGROUND=1 in the game's environment only (never stored, the user's own starts
    # are unaffected): the host (core\host\focus.cpp, any module) keeps it running out of focus, keeps its window from taking the focus and
    # mutes its sound in the Windows mixer (inside the game all sound runs as always). Plus an inactive first window.
    $env:FLVIBED_BACKGROUND = '1'; $env:FLVIBED_TEST = $testSwitch
    try { $proc = Get-Process -Id ($(if ($GameArgs) { [FLVWin]::StartInactive($flExe, $exeDir, $GameArgs) } else { [FLVWin]::StartInactive($flExe, $exeDir) })) }
    finally { Remove-Item Env:FLVIBED_BACKGROUND; Remove-Item Env:FLVIBED_TEST -ErrorAction SilentlyContinue }
    # The screenshot sampler (tools\test\flshots.ps1) is OPT-IN (-Shots / -ShotsDir). The 19 / 20 Oct 2026 standing order (every
    # unattended test samples, all kept) is replaced by the maintainer's word of 4 Dec 2026: "I don't mind screenshots and
    # videos being recorded IF THEY'RE NEEDED, I only mind a huge bloat of them being kept when they're not needed."
    # One sampler per game session either way: one left from the last session is stopped even when none is asked for now
    # (two captured the same window). Default folder: a lane's own scratch\shots (dies with the lane), main's research\experience\shots.
    $shotRoot = if ($ShotsDir) { [IO.Path]::GetFullPath($ShotsDir) }
                elseif ($myLane) { Join-Path $root 'scratch\shots' }
                else { Join-Path $root 'research\experience\shots' }
    # this instance's sampler only (parallel test games: one sampler per game, -Instance in its command line)
    $mine = if ($hasInst) { "-Instance $([regex]::Escape($Instance))(\s|$)" } else { '^(?!.*-Instance [1-9a-zA-Z])' }
    $samplers = @(Get-CimInstance Win32_Process -Filter "Name='pwsh.exe'" | Where-Object { $_.CommandLine -match 'flshots\.ps1' -and $_.CommandLine -match $mine })
    foreach ($s in $samplers) {   # asked to stop (its video file finished), killed only if it has not ended within 10 s
        # its stop file lies beside its own -Dir (flshots.ps1), wherever an earlier run put it (main, a lane's scratch, -ShotsDir)
        $theirRoot = if ($s.CommandLine -match '-Dir\s+"([^"]+)"') { Split-Path $Matches[1] -Parent } else { $shotRoot }
        $null = New-Item -ItemType Directory -Force $theirRoot
        $stopFile = Join-Path $theirRoot $(if ($hasInst) { "sampler$Instance.stop" } else { 'sampler.stop' })
        [IO.File]::WriteAllText($stopFile, 'stop')
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 10 -and (Get-Process -Id $s.ProcessId -ErrorAction SilentlyContinue)) {
            Start-Sleep -Milliseconds 200
        }
        Stop-Process -Id $s.ProcessId -Force -ErrorAction SilentlyContinue
        [IO.File]::Delete($stopFile)
    }
    if ($Shots -or $ShotsDir) {
        # a stop request left from an interrupted deploy would end the new sampler at once (instance 3: none from 24 to 28
        # Oct 2026); the sampler also ignores one older than itself
        $leftover = Join-Path $shotRoot $(if ($hasInst) { "sampler$Instance.stop" } else { 'sampler.stop' })
        if ([IO.File]::Exists($leftover)) { [IO.File]::Delete($leftover) }
        $shotDir = Join-Path $shotRoot $(if ($hasInst) { "${stamp}_i$Instance" } else { $stamp })
        Start-Process pwsh -WindowStyle Hidden -ArgumentList (@('-NoProfile', '-File', ('"' + (Join-Path $PSScriptRoot 'flshots.ps1') + '"'),
            '-Dir', ('"' + $shotDir + '"')) + $(if ($hasInst) { @('-Instance', "$Instance") } else { @() })) # quoted: spaces
        "screenshot sampler on: $shotDir"
    }
} else {
    $env:FLVIBED_TEST = $testSwitch
    try {
        $proc = if ($GameArgs) { Start-Process -FilePath $flExe -WorkingDirectory $exeDir -ArgumentList $GameArgs -PassThru }
                else { Start-Process -FilePath $flExe -WorkingDirectory $exeDir -PassThru }
    } finally { Remove-Item Env:FLVIBED_TEST -ErrorAction SilentlyContinue }
}
# The game's exit code is recorded (13 Nov 2026; audit 95_silent_exits.md: a crash of this game leaves no Windows event
# and no dump, and nothing kept the code): tools\test\flexitwatch.ps1 holds a handle on the game, appends one line to
# EXE\logs\game_exits.log when it ends (time, instance, pid, build, exit code, how long it lived) and ends itself. Started
# hidden and broken away from this process's job where Windows allows it (a stopped Claude task ends the game with
# code 1: the watcher must outlive it to say so). Never blocks this start: a watcher that cannot start is a warning.
$exitLog = Join-Path $logDir 'game_exits.log'
try {
    if (-not ('FLVDetach' -as [type])) {
        Add-Type @'
using System; using System.Runtime.InteropServices;
public static class FLVDetach {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct STARTUPINFO {
    public int cb; public string r, d, t; public int x, y, w, h, cx, cy, fill, flags; public short show, r2;
    public IntPtr r3, i, o, e; }
  [StructLayout(LayoutKind.Sequential)] struct PROCESS_INFORMATION { public IntPtr hp, ht; public int pid, tid; }
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcess(
    string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, int flags, IntPtr env, string dir,
    ref STARTUPINFO si, out PROCESS_INFORMATION pi);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  // Starts a windowless process outside the caller's job when the job allows it (CREATE_BREAKAWAY_FROM_JOB), else in it.
  public static int Start(string exe, string cmd) {
    var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si);
    PROCESS_INFORMATION pi;
    const int NoWindow = 0x08000000, Breakaway = 0x01000000;
    if (!CreateProcess(exe, cmd, IntPtr.Zero, IntPtr.Zero, false, NoWindow | Breakaway, IntPtr.Zero, null, ref si, out pi) &&
        !CreateProcess(exe, cmd, IntPtr.Zero, IntPtr.Zero, false, NoWindow, IntPtr.Zero, null, ref si, out pi))
      throw new System.ComponentModel.Win32Exception();
    CloseHandle(pi.hp); CloseHandle(pi.ht); return pi.pid;
  }
}
'@
    }
    $buildTxt = Join-Path $exeDir 'FLvibed.build.txt'
    $buildId = if (Test-Path -LiteralPath $buildTxt) { "$(Get-Content -LiteralPath $buildTxt -TotalCount 1)".Trim() } else { '?' }
    $pwshExe = (Get-Process -Id $PID).Path
    $q = { param($s) '"' + ($s -replace '"', '') + '"' }   # (no argument here holds a quote; any would be dropped)
    $watchCmd = (& $q $pwshExe) + ' -NoProfile -NonInteractive -File ' + (& $q (Join-Path $PSScriptRoot 'flexitwatch.ps1')) +
        " -GamePid $($proc.Id) -StartUtcTicks $($proc.StartTime.ToUniversalTime().Ticks) -Log " + (& $q $exitLog) +
        ' -Instance ' + (& $q $(if ($hasInst) { "$Instance" } else { 'main' })) + ' -Build ' + (& $q $buildId) + ' -Session ' + (& $q $stamp)
    $null = [FLVDetach]::Start($pwshExe, $watchCmd)
} catch { Write-Warning "the exit-code watcher did not start ($($_.Exception.Message)): this game's exit code will not be in $exitLog" }
# Skips the playing startup movie natively: the subtitles host reports it finished to the game's movie loop
# (`movieskip`; no key input, works out of focus). Without the subtitles module (no movie hooks): one Escape message.
function Skip-Movie {
    if ($on.subtitles) { try { if ((Send-FLS 'movieskip' 1000) -match '^skipping') { return } } catch {} }
    [void][FLVWin]::PostMessage($proc.MainWindowHandle, 0x100, [IntPtr]0x1B, [IntPtr]0x00010001)
    [void][FLVWin]::PostMessage($proc.MainWindowHandle, 0x101, [IntPtr]0x1B, [IntPtr]0xC0010001)
}
# The subtitles logic's frame count; a short stall (loading) is waited out, up to 60 s (Send-FLS throws a
# TimeoutException when the game does not answer in time, and a plain error when it exited).
function Get-Frames {
    $t = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        try { return [int]([regex]::Match((Send-FLS 'state' 300), '(?m)^frames (\d+)').Groups[1].Value) }
        catch [System.TimeoutException] { if ($t.Elapsed.TotalSeconds -gt 60) { throw } }
    }
}
# Ready = the game's main loop runs (the frame hook; startup movies run their own loop). The subtitles logic loads at
# the first movie, so its `state` reports `frames`; the controller logic loads at the first frame, so its answer means
# the same. -Intro returns as soon as subtitles answer (movie tests wait on subtitle lines while it plays). Without
# -Intro each movie is skipped (Skip-Movie), only while a movie window exists.
$sw = [Diagnostics.Stopwatch]::StartNew()
$escaped = 0
$ready = $false
while ($sw.Elapsed.TotalSeconds -lt 300) {
    try {
        if ($Intro -and $on.subtitles -and (Send-FLS 'ping' 300) -eq 'pong') { "game started, subtitles responding after {0:n1}s" -f $sw.Elapsed.TotalSeconds; $ready = $true; break }
        if ($on.subtitles -and (Get-Frames) -gt 0) { "main menu after {0:n1}s ($escaped movies skipped)" -f $sw.Elapsed.TotalSeconds; $ready = $true; break }
        if (-not $on.subtitles -and $on.controller -and (Send-FL 'ping' 300) -eq 'pong') { "main menu after {0:n1}s ($escaped movies skipped)" -f $sw.Elapsed.TotalSeconds; $ready = $true; break }
    } catch {
        # a game without the test switch never opens its channels: stop now, not after the 300 s below
        if ($closed = Get-FLChannelClosed) { throw $closed }
    }
    $proc.Refresh()
    if ($proc.HasExited) {
        $exitLine = Get-FLExitLine -GamePid $proc.Id
        if ($exitLine) { Write-Host "game exit: $exitLine" }
        throw "the game exited during its start (exit code $(try { $proc.ExitCode } catch { '?' })) - see EXE\FLSubtitles.log / FLController.log" }
    if (-not $Intro -and $proc.MainWindowHandle -ne [IntPtr]::Zero -and [FLVWin]::MoviePlaying($proc.MainWindowHandle)) {
        Skip-Movie; $escaped++
        while ([FLVWin]::MoviePlaying($proc.MainWindowHandle) -and $sw.Elapsed.TotalSeconds -lt 300) { Start-Sleep -Milliseconds 50 }
    }
    Start-Sleep -Milliseconds 50
}
# fail closed (29 Oct 2026: the loop ran out silently and the next step failed on a game that never got ready; no
# module on = nothing to ask, the old pass-through)
if (-not $ready -and ($on.subtitles -or $on.controller)) { throw "the game did not reach the main menu in 300 s (no module answered)" }
if (-not $Intro -and $on.subtitles) {
    # Safety net (state, not time): once the menu has run 30 frames, any input posted during the movies has been
    # handled; an Exit dialog then would be ours (ExitButtonBox1 = No, clicked natively).
    $f0 = Get-Frames
    while ((Get-Frames) -lt $f0 + 30) { Start-Sleep -Milliseconds 50 }
    if ((Send-FLS 'visible ExitButtonBox1') -match '^visible') { $null = Send-FLS 'click ExitButtonBox1'; 'closed an Exit dialog opened by a late Escape' }
}
if ($saveName) {
    if ($on.controller) {
        'loaded ' + $saveName + ': ' + (Load-FLSave $saveName)
    } else {
        # subtitles module alone: the same native steps through its channel
        $r = Send-FLS 'menu load'; if ($r -notmatch '^clicked') { throw "main menu: $r" }
        $t = [Diagnostics.Stopwatch]::StartNew()
        # a timeout while the game's thread is busy loading is "not yet" (as in Get-Frames), inside the same deadlines
        while ($true) {
            try { if ((Send-FLS 'saves') -notmatch 'no load screen open') { break } } catch [System.TimeoutException] { }
            if ($t.Elapsed.TotalSeconds -gt 15) { throw 'load screen did not open' }; Start-Sleep -Milliseconds 50
        }
        $f0 = Get-Frames
        $r = Send-FLS "loadsave $saveName"; if ($r -notmatch '^loading') { throw $r }
        # loaded = frames past the request, load screen closed, and in a base with its room built or in space
        while ($true) {
            if ($t.Elapsed.TotalSeconds -gt 60) { throw 'load did not finish' }
            try {
                $st = Send-FLS 'state'
                $base = [regex]::Match($st, '(?m)^base (\d+)').Groups[1].Value; $ship = [regex]::Match($st, '(?m)^player_ship (\d+)').Groups[1].Value
                if ((Get-Frames) -ge $f0 + 3 -and (Send-FLS 'saves') -match 'no load screen open' -and
                    (($base -ne '0' -and (Send-FLS 'hotspots') -match 'hotspots [1-9]') -or ($base -eq '0' -and $ship -ne '0'))) { break }
            } catch [System.TimeoutException] { }   # the load holds the game's thread: not yet
            Start-Sleep -Milliseconds 50
        }
        "loaded $saveName ($(if ($base -ne '0') { 'docked' } else { 'space' }))"
    }
}
