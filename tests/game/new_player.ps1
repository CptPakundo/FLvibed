# The new-player net (audit 164_ bundle 2 idea 2, 17 Nov 2026): the packaged release as a new player meets it. Every
# other net starts with the harness's FLvibed.ini (the settings and first-card stamps), the main install's settings and
# prepared saves, so no test ever ran the first start a newcomer runs (issue 80: intro options that "do nothing", one
# that "prevents the game from booting", found by the tester, not here).
# Steps, on a numbered test instance, background and muted:
#   1. the instance's FLvibed files and every settings file and log are MOVED aside (never written: the instance is a
#      hard-linked mirror of the main install) into EXE\newplayer_<stamp>\; the release zip's EXE\ tree is unpacked into
#      EXE\ as the zip's README.txt says (dacom.ini must already list FLvibed.dll: the README's step 2; the mirror has it)
#   2. first start (tools\test\deploy.ps1 -Fresh: no build, no copy, no stamps): the first-start card opens over the main
#      menu, FLvibed.ini is written with its stamps, no symbol is refused, no error line; the card closes with B
#   3. a second start: the card does not come back (it shows once)
#   4. New Game to the first landing at Manhattan, then the first launch into space; the log checked again
#   finally: the game closed, the package's files removed, the moved files put back, the unpacked copy deleted.
# Kept as it is (said in the report): the test switch (FLVIBED_TEST=1: the harness's channel) and the native skip of the
# startup movies; the instance's saves (New Game writes the game's own).
# The original game: -Instance vanilla11c (or vanilla11), the prepared vanilla 1.1 installs (17 Nov 2026, audit 164_ bundle 15 idea 1;
# run from the main checkout, which reaches the shared named instances: a lane only its own number).
# Usage (PowerShell tool): tests\game\new_player.ps1 -Instance 4 [-Zip build\package\FLvibed-<version>.zip] [-Steps start,again,newgame]
# Frames and the log copy: research\experience\runs\new_player\<stamp>\. Exit 1 on a failure.
# Refuses (exit 1) BEFORE it moves anything when the instance is not yours to touch: never 0 / 1 / 2 / 3 / 7 or a named one
# other than vanilla11 / vanilla11c (v11nightly, hde_upstream, the mod installs); reserved by another lane in ..\.flvibed\lanes.json (this checkout being a lane: any instance but its own);
# a Freelancer.exe running from any checkout on it; game logs under 30 minutes old (unless this checkout's own lane
# reserves it, or -Force). tools\test\fldata.ps1 Get-FLInstanceRefusal; tools\test\nets_selftest.ps1 tests each refusal. -Force is
# for the logs test only: never for a reserved or running instance. Also refuses a zip that holds a name the instance's EXE
# keeps (a hard-linked mirror file would be written through to the main install).
param([Parameter(Mandatory)][string]$Instance, [string]$Zip = '', [string[]]$Steps = @('start', 'again', 'newgame'), [switch]$Force)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
$why = Get-FLInstanceRefusal -Instance $Instance -CheckoutRoot $root -IgnoreRecentLogs:$Force
if ($why) { "new_player: REFUSED, nothing touched: $why"; exit 1 }
$deploy = Join-Path $root 'tools\test\deploy.ps1'
$version = ([regex]::Match((Get-Content (Join-Path $root 'core\version.h') -Raw), '#define FLV_VERSION "([^"]+)"')).Groups[1].Value
if (-not $Zip) { $Zip = Join-Path $root "build\package\FLvibed-$version.zip" }
if (-not (Test-Path -LiteralPath $Zip)) { throw "no release zip at $Zip (tools\build\package.ps1 builds it; or -Zip <path>)" }
$Zip = (Resolve-Path -LiteralPath $Zip).Path
$exe = Join-Path (Get-FLInstallDir) 'EXE'
if (-not (Test-Path (Join-Path $exe 'Freelancer.exe'))) { throw "instance ${Instance}: no install at $exe (tools\test\deploy.ps1 -Instance $Instance -NoStart makes the mirror)" }
if (Get-FLGameProcess) { throw "instance ${Instance}: a game is running; close it first" }
$left = @(Get-ChildItem -LiteralPath $exe -Directory -Filter 'newplayer_*')
if ($left.Count) { throw "instance ${Instance}: an earlier run's restore did not finish: $($left[0].FullName) holds the instance's own files (put them back first)" }

$stamp = Get-Date -Format yyyyMMdd_HHmmss
$dir = Join-Path $root "research\experience\runs\new_player\$stamp"
New-Item -ItemType Directory -Force $dir | Out-Null
$aside = Join-Path $exe "newplayer_$stamp"
$unpacked = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }) "work\new_player_$stamp"   # (the local state)
$bad = [Collections.Generic.List[string]]::new()
function Check($ok, [string]$what) { $ok = [bool]@($ok | Where-Object { $_ }).Count; "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }
function Stop-Game { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue; Get-FLGameProcess | Wait-Process -Timeout 20 -ErrorAction SilentlyContinue }
function Shot([string]$name) { try { $null = Save-FLShot -Name $name -Dir $dir; "frame $name" } catch { "frame $name not taken: $_" } }
function Card { "$(Send-FL 'ui state')" }
# the log's verdict lines: refused symbols or signatures, unresolved counts, error lines (FLController.log is the DLL's log)
function Test-Log([string]$when) {
    $log = Join-Path $exe 'FLController.log'
    if (-not (Test-Path $log)) { Check $false "$when`: FLController.log written"; return }
    $lines = @(Get-Content $log)
    # (core\hook.cpp: a symbol "calls and reads refused", a signature "...: refused"; not the focus guard's background refusals)
    $refused = @($lines | Where-Object { $_ -match 'calls and reads refused|signature .*: refused' })
    Check (-not $refused.Count) "$when`: no refused symbol or signature ($($refused.Count)$(if ($refused.Count) { ': ' + $refused[0] }))"
    $sym = @($lines | Where-Object { $_ -match 'Freelancer\.exe symbols: .* (\d+) unresolved' })
    Check ($sym.Count -and @($sym | Where-Object { $_ -notmatch ' 0 unresolved' }).Count -eq 0) "$when`: every Freelancer.exe symbol resolved ($(if ($sym.Count) { $sym[-1].Trim() } else { 'no symbols line' }))"
    $err = @($lines | Where-Object { $_ -match '(?i)\b(error|exception|failed)\b' -and $_ -notmatch '(?i)\(0 (failed|errors?)\)|\b0 (failed|errors?)\b' })
    Check (-not $err.Count) "$when`: no error line ($($err.Count)$(if ($err.Count) { ': ' + ($err | Select-Object -First 2) -join ' | ' }))"
    Check (-not (Test-Path (Join-Path $exe 'FLvibed_crash.log'))) "$when`: no crash note (FLvibed_crash.log)"
    Copy-Item $log (Join-Path $dir "FLController_$when.log") -Force
}

# what a new player's EXE has none of: FLvibed's files and settings, and the logs (moved, never deleted or written)
$ours = 'FLvibed.dll', 'FLvibedLogic.dll', 'FLvibed.build.txt', 'FLvibed.ini', 'FLController.ini', 'FLSubtitles.ini',
        'FLController.log', 'FLSubtitles.log', 'FLvibed_crash.log', 'FLvibed_npc_stalls.log', 'FLSubtitles', 'FLvibed'
$moved = [Collections.Generic.List[string]]::new()
$placed = [Collections.Generic.List[string]]::new()
$before = @($ours | Where-Object { Test-Path -LiteralPath (Join-Path $exe $_) })
try {
    # ------------------------------------------------------------ 1. the package, as the README says
    # (unpacked and checked first, outside the instance: nothing of it moves until the zip is known to fit)
    Expand-Archive -LiteralPath $Zip -DestinationPath $unpacked
    # (the zip's one top folder, FLvibed-<version>\, holds EXE\: tools\build\package.ps1's stage)
    $pkgExe = @(Get-ChildItem -LiteralPath $unpacked -Recurse -Depth 1 -Directory -Filter 'EXE' | Select-Object -First 1 -ExpandProperty FullName)[0]
    if (-not $pkgExe) { throw "the zip holds no EXE folder ($Zip)" }
    # a zip entry whose name is in EXE and is not one of ours would be written through (hard-linked mirror) and deleted by the restore
    $willMove = @($ours + @(Get-ChildItem -LiteralPath $exe -Filter 'FL*.run*.dll' | ForEach-Object Name))
    $clash = @(Get-ChildItem -LiteralPath $pkgExe -Force | Where-Object { (Test-Path -LiteralPath (Join-Path $exe $_.Name)) -and $willMove -notcontains $_.Name } | ForEach-Object Name)
    if ($clash.Count) { throw "the zip holds $($clash -join ', '), which the instance's EXE keeps (not a FLvibed file): refused before anything moved" }
    New-Item -ItemType Directory -Force $aside | Out-Null
    foreach ($n in $ours) {
        $p = Join-Path $exe $n
        if (Test-Path -LiteralPath $p) { Move-Item -LiteralPath $p (Join-Path $aside $n); $moved.Add($n) }
    }
    Get-ChildItem $exe -Filter 'FL*.run*.dll' | ForEach-Object { Move-Item -LiteralPath $_.FullName (Join-Path $aside $_.Name); $moved.Add($_.Name) }
    Check (Test-Path (Join-Path $pkgExe 'FLvibed.dll')) "the zip holds EXE\FLvibed.dll ($([IO.Path]::GetFileName($Zip)))"
    Check (-not (Test-Path (Join-Path $pkgExe 'FLvibed.ini'))) 'the zip holds no FLvibed.ini (the DLL writes it at the first start)'
    foreach ($item in Get-ChildItem $pkgExe) {
        Copy-Item -LiteralPath $item.FullName (Join-Path $exe $item.Name) -Recurse
        $placed.Add($item.Name)
    }
    Check (@(Get-Content (Join-Path $exe 'dacom.ini')) -match '^\s*FLvibed\.dll\b') 'dacom.ini lists FLvibed.dll (the README step 2)'
    "package: $($placed -join ', ') into instance $Instance; moved aside: $($moved -join ', ')"

    if ($Steps -contains 'start') {
        # ------------------------------------------------------------ 2. the first start
        "--- start"
        & $deploy -Background -Fresh -Instance $Instance | Select-Object -Last 1
        $null = Wait-FLUntil { "$(Send-FL 'uiitems')" -match '(?m)^FrontButton' } 'the main menu' 120
        $st = Wait-FLUntil { $s = Card; if ($s -match 'open=1' -and $s -match 'card=1') { $s } } 'the first-start card' 30
        Check ($st -match 'card=1') "the first-start card opens over the main menu ($(if ($st) { [regex]::Match($st, 'host=\S+ .*?screen=\S+').Value }))"
        $null = Shot '01_first_card'
        $ini = Join-Path $exe 'FLvibed.ini'
        $iniText = if (Test-Path $ini) { Get-Content $ini -Raw } else { '' }
        Check ($iniText -match '(?m)^\s*first_card\s*=\s*2') 'FLvibed.ini: the card stamped as it stands (first_card = 2: seen with its flash warning, core\settings_reset.h)'
        Check ($iniText -match '(?m)^\s*settings_version\s*=') 'FLvibed.ini: the settings stamp written (settings_version)'
        foreach ($n in 'FLController.ini', 'FLSubtitles.ini') { "info $n at the first menu: $(if (Test-Path (Join-Path $exe $n)) { 'written' } else { 'not written (defaults in memory)' })" }
        $null = Send-FL 'uiskin menus act 0 back' # (HUD 2's main menu has it: modules\hud\src\h2_menus_firstcard.cpp)
        $closed = Wait-FLUntil { $s = Card; if ($s -match 'open=0') { $s } } 'the card closed by B' 10
        Check $closed 'its CLOSE closes the card'
        $null = Shot '02_main_menu'
        Test-Log 'first_start'
    }
    if ($Steps -contains 'again') {
        # ------------------------------------------------------------ 3. the card shows once
        "--- again"
        Stop-Game
        & $deploy -Background -Fresh -Instance $Instance | Select-Object -Last 1
        $null = Wait-FLUntil { "$(Send-FL 'uiitems')" -match '(?m)^FrontButton' } 'the main menu' 120
        # (the card opens on the first frame the main menu is visible: a few seconds past it is ample)
        $again = $null
        $until = (Get-Date).AddSeconds(8)
        while ((Get-Date) -lt $until -and -not $again) { if ((Card) -match 'card=1') { $again = $true }; Start-Sleep -Milliseconds 400 }
        Check (-not $again) 'the second start shows no card (once only)'
        $null = Shot '03_second_start'
    }
    if ($Steps -contains 'newgame') {
        # ------------------------------------------------------------ 4. New Game to the first undock
        "--- newgame"
        if (-not (Get-FLGameProcess)) {
            & $deploy -Background -Fresh -Instance $Instance | Select-Object -Last 1
            $null = Wait-FLUntil { "$(Send-FL 'uiitems')" -match '(?m)^FrontButton' } 'the main menu' 120
            if ((Card) -match 'open=1') { $null = Send-FL 'ui press b' }
        }
        $t0 = Get-Date
        "menu new: $(Send-FL 'menu new')"
        $null = Wait-FLUntil { $null = Close-FLBlocker; $null = Send-FLS 'movieskip'; (Get-FLMode) -eq 'docked' } 'docked at Manhattan' 600
        Check ((Get-FLMode) -eq 'docked') "New Game reaches the first landing ($([int]((Get-Date) - $t0).TotalSeconds) s)"
        $null = Shot '04_first_base'
        # (the first launch is behind Manhattan's story: the room tour, Juni's offer; Start-FLLaunch alone found the
        # rooms blocked by mission state, 17 Nov 2026 run 2. The campaign run's way: the story offer accepted)
        $story = Complete-FLBaseStory -AcceptStory -NoRestock -TimeoutSec 600
        $sp = Wait-FLUntil { if ((Get-FLMode) -eq 'space') { $true } } "in space after the first launch (base story: $story)" 120
        Check $sp "the first launch reaches space ($([int]((Get-Date) - $t0).TotalSeconds) s from New Game)"
        $null = Shot '05_first_undock'
        Test-Log 'first_undock'
    }
} catch {
    Check $false "the run stopped: $_"
} finally {
    Stop-Game
    # the package's files out, the instance's own back (a file the game wrote meanwhile, e.g. FLvibed.ini, goes with them)
    foreach ($n in @($placed + $ours | Select-Object -Unique)) {
        $p = Join-Path $exe $n
        # (a name that was there and never moved aside is the instance's own: left alone)
        if ((Test-Path -LiteralPath $p) -and ($placed -contains $n -or $moved -contains $n -or $before -notcontains $n)) {
            if ($n -in 'FLvibed.ini', 'FLController.ini', 'FLSubtitles.ini', 'FLController.log') { Copy-Item -LiteralPath $p (Join-Path $dir "after_$n") -Force -ErrorAction SilentlyContinue }
            # (the DLL stays locked a moment after the game ends: 17 Nov 2026 run 3 left the package's FLvibed.dll in
            # place, so the instance's own could not move back; retried up to 20 s, then the restore stops loudly)
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while (Test-Path -LiteralPath $p) {
                try { Remove-Item -LiteralPath $p -Recurse -Force -ErrorAction Stop }
                catch { if ($sw.Elapsed.TotalSeconds -ge 20) { break }; Start-Sleep -Milliseconds 250 }
            }
        }
    }
    foreach ($n in $moved) {
        $to = Join-Path $exe $n
        if (Test-Path -LiteralPath $to) { Check $false "restore: $n is still in EXE, the instance's own stays in $aside (put it back by hand)"; continue }
        Move-Item -LiteralPath (Join-Path $aside $n) $to
    }
    if (-not (Test-Path -LiteralPath $aside)) { }   # (stopped before anything moved: no aside folder)
    elseif (-not @(Get-ChildItem -LiteralPath $aside -Force).Count) { Remove-Item -LiteralPath $aside -Force }
    else { Check $false "restore: kept $aside (not empty: the next run refuses to start until it is put back)" }
    if (Test-Path -LiteralPath $unpacked) { Remove-Item -LiteralPath $unpacked -Recurse -Force }
}
"frames and logs: $dir"
if ($bad.Count) { "new_player: FAIL ($($bad.Count)): $($bad -join '; ')"; exit 1 }
'new_player: PASS'
