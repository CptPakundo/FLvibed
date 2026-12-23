# rich_ref.ps1 - the rich text's reference frames for the native bench (audit 339_, unit C2b). TEST-ONLY.
# One background game per screen size on ONE instance, docked at Manhattan (SaveC701), the classic HUD (hud_style 0): the game's own
# windows with rich text opened natively one after the other, each settled, then flmptest.dll's reference capture
# (tools\test\mptest\flmptest_classicref.h with flmptest_richref.h: FLVIBED_CLASSICREF) armed through FLvibed's `call` verb for a few
# frames over flat backdrops:
#   jobs   the job board (the bar's IDS_HOTSPOT_MISSIONVENDOR), its first row clicked: MissionVendorMissionFullText
#   news   the news (IDS_HOTSPOT_NEWSVENDOR): NewsStoryText
#   chat   the chat window (top left, bottom-aligned): two lines put in by the game's own chat print (FLvibed's `chat` verb)
#   info   the NeuroNet's INFO (USER_HELP): PlayerInfoText, the base's infocard composed by the game (0x474B90)
# Each frame's draw log holds the rich text's controls, their source and laid-out display lists and the rich fonts (`richtext`,
# `richnode`, `richfont`), beside C2's text lines and C1's draws. Output: <Out>\<W>x<H>\ (C1's files) and scenes.txt (which frame
# shows which scene). The instance is put back byte for byte as classic_ref.ps1 does (the same files, each one's SHA-256 checked).
#   tools\bench\classic\rich_ref.ps1 -Instance <n> [-Sizes '1280, 800','1920, 1080','3840, 2160'] [-Out <folder>] [-Frames 2]
#     [-Scenes jobs,news,info]
# Needs: build\release (deploy -NoBuild) and build\mptest\flmptest.dll (tools\build\buildlock.ps1 mptest) of this checkout.
param([Parameter(Mandatory)][string]$Instance, [string[]]$Sizes = @('1280, 800', '1920, 1080', '3840, 2160'),
      [string]$Out = '', [int]$Frames = 2, [string[]]$Scenes = @('jobs', 'news', 'chat', 'info'), [string]$ColourA = '0x000000', [string]$ColourB = '0x808080')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
if ($Instance -in '1', '2', '3', '6', '7', '22', 'v11nightly') { throw "instance $Instance is the maintainer's: never used by a test" }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
$deploy = Join-Path $root 'tools\test\deploy.ps1'
if (-not $Out) { $Out = Join-Path $root ("research\experience\runs\classic_ref\" + (Get-Date -Format 'yyyy-MM-dd_HHmmss') + '_rich') }
New-Item -ItemType Directory -Force $Out | Out-Null
$inst = Join-Path $root "Install\instances\$Instance\Freelancer HD Edition"
$exeDir = Join-Path $inst 'EXE'
$userDir = Get-FLUserDataDir $inst
$dll = Join-Path $root 'build\mptest\flmptest.dll'
if (-not (Test-Path -LiteralPath $dll)) { throw "no $dll (tools\build\buildlock.ps1 mptest)" }
$log = Join-Path $Out 'steps.txt'
function Say([string]$s) { $l = "$(Get-Date -Format 'HH:mm:ss') $s"; Add-Content -LiteralPath $log $l; $l }
function Vis([string]$name) { (Send-FL "visible $name") -match '^visible' }

# ---- the instance's files as found (classic_ref.ps1's set)
$keep = @('flmptest.dll', 'dacom.ini', 'FLvibed.ini', 'FLController.ini', 'FLSubtitles.ini', 'FLvibed\saves.ini', 'Freelancer.exe') |
    ForEach-Object { Join-Path $exeDir $_ }
$keep += Join-Path $userDir 'PerfOptions.ini'
$saved = Join-Path $Out '_instance_saved'
New-Item -ItemType Directory -Force $saved | Out-Null
$before = @{}
$i = 0
foreach ($f in $keep) {
    if (Test-Path -LiteralPath $f) {
        $copy = Join-Path $saved ("{0:d2}_{1}" -f $i, (Split-Path $f -Leaf))
        Copy-Item -LiteralPath $f $copy
        $before[$f] = @{ copy = $copy; hash = (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash }
    } else { $before[$f] = @{ copy = $null; hash = $null } }
    $i++
}
Say "saved $($keep.Count) instance files into $saved"
$save = Join-Path (Get-FLSaveDir) 'SaveC701.fl'

# One scene's frames: armed for $Frames frames, waited on the capture's done.txt (each arm writes it anew), the frames named in scenes.txt
function Capture-Scene([string]$dir, [string]$scene, [string]$addr, [int]$n = $Frames, [scriptblock]$During = $null) {
    $done = Join-Path $dir 'done.txt'
    if (Test-Path -LiteralPath $done) { Remove-Item -LiteralPath $done }
    $had = @(Get-ChildItem -LiteralPath $dir -Filter 'frame_*.bmp' | ForEach-Object Name)
    $a = Send-FL "call $addr $ColourA $ColourB $n 0"
    if ($a -ne 'eax=0x00000000') { throw "arm refused: $a (EXE\..\SAVE\mptest\mptest.log says why)" }
    if ($During) { & $During }   # (what happens while the frames are taken: an opening, its first frames among them)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while (-not (Test-Path -LiteralPath $done)) {
        if ($sw.Elapsed.TotalSeconds -gt 60) { throw "the capture wrote no done.txt in 60 s ($scene)" }
        $null = Wait-FLFramesPassed 2
    }
    $new = @(Get-ChildItem -LiteralPath $dir -Filter 'frame_*.bmp' | ForEach-Object Name | Where-Object { $had -notcontains $_ })
    $nums = @($new | ForEach-Object { [regex]::Match($_, '\d+').Value } | Sort-Object { [int]$_ })
    Add-Content -LiteralPath (Join-Path $dir 'scenes.txt') "$scene $($nums -join ' ')"
    Say "  $scene captured: frames $($nums -join ' ')"
}
function Open-Room([string]$room, [string]$spot, [string]$window) {
    Wait-FLRoomReady
    if ((Send-FL 'hotspots') -notmatch "(?m)^$spot\s") { $null = Goto-FLRoom $room; Wait-FLRoomReady }
    $null = Wait-FLUntil { $x = Send-FL "goto $spot"; if ($x -match '^clicked') { $x } } "the room's $spot" 15
    $null = Wait-FLUntil { Vis $window } "the game's $window" 15
    $null = Wait-FLFramesPassed 45   # (the window's slide in: the game's own animation, its controls placed after it)
}
function Close-Window([string]$close, [string]$window) {
    $null = Send-FL "click $close"
    $null = Wait-FLUntil { -not (Vis $window) } "the game's $window closed" 15
    Wait-FLRoomReady
}

$code = 0
try {
    Copy-Item -LiteralPath $dll (Join-Path $exeDir 'flmptest.dll') -Force
    $dacom = Join-Path $exeDir 'dacom.ini'
    if (-not (Select-String -LiteralPath $dacom -Pattern '^\s*flmptest\.dll\s*$' -Quiet)) {
        $lines = [Collections.Generic.List[string]](Get-Content -LiteralPath $dacom)
        $at = $lines.FindIndex([Predicate[string]] { param($l) $l.Trim() -ieq '[Libraries]' })
        if ($at -lt 0) { throw "dacom.ini has no [Libraries]" }
        $lines.Insert($at + 1, 'flmptest.dll'); Set-Content -LiteralPath $dacom $lines
        Say 'dacom.ini: flmptest.dll listed for this run'
    }
    foreach ($size in $Sizes) {
        $tag = $size -replace '[ ,]+', 'x'
        $dir = Join-Path $Out $tag
        New-Item -ItemType Directory -Force $dir | Out-Null
        Say "--- $tag"
        Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
        Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
        Say (Set-FLInstanceDisplay $Instance 'borderless' $size)
        $env:FLVIBED_CLASSICREF = $dir
        try { $r = & $deploy -Release -NoBuild -Background -Instance $Instance -Save $save 2>&1 | Select-Object -Last 1 } finally { Remove-Item Env:FLVIBED_CLASSICREF }
        Say "start: $r"
        $null = Send-FL 'set hud_style 0'; $null = Send-FL 'set input_mode 1'; $null = Send-FL 'set glyph_style 1'; $null = Send-FLS 'set chatter 2'
        $null = Wait-FLUntil { if ((Get-FLMode) -eq 'docked') { 'docked' } } 'docked after SaveC701' 90
        Close-FLBlocker | Out-Null
        Wait-FLRoomReady
        $addrFile = Join-Path $dir 'addr.txt'
        if (-not (Test-Path -LiteralPath $addrFile)) { throw "no ${addrFile}: flmptest.dll's capture is not on (FLVIBED_CLASSICREF)" }
        $addr = [regex]::Match((Get-Content -LiteralPath $addrFile -Raw), 'arm (0x[0-9A-F]+)').Groups[1].Value
        foreach ($scene in $Scenes) {
            try {
                switch ($scene) {
                    'jobs' {
                        Open-Room 'Bar' 'IDS_HOTSPOT_MISSIONVENDOR' 'NN_MissionVendor'
                        if (Vis 'MissionVendorSummaryBox0') {
                            $null = Send-FL 'click MissionVendorSummaryBox0'
                            $null = Wait-FLUntil { Vis 'MissionVendorMissionFullText' } 'the job''s description' 10
                            $null = Wait-FLFramesPassed 30
                        } else { Say '  jobs: no job row (the board is empty)' }
                        Capture-Scene $dir 'jobs' $addr
                        Close-Window 'MissionVendorCloseButton' 'NN_MissionVendor'
                    }
                    'news' {
                        Open-Room 'Bar' 'IDS_HOTSPOT_NEWSVENDOR' 'NN_News'
                        Capture-Scene $dir 'news' $addr
                        Close-Window 'NewsCloseButton' 'NN_News'
                    }
                    'jobsopen' {
                        # the job board's opening on HUD 2 (hud_style 2): every frame from the click, so the one frame of the
                        # game's own description the dock remnants audit saw (316_ FAIL 2: cut at its left, scrolled to its end) is among them
                        $null = Send-FL 'set hud_style 2'
                        Wait-FLRoomReady
                        if ((Send-FL 'hotspots') -notmatch "(?m)^IDS_HOTSPOT_MISSIONVENDOR\s") { $null = Goto-FLRoom 'Bar'; Wait-FLRoomReady }
                        Capture-Scene $dir 'jobsopen' $addr 45 { $null = Wait-FLUntil { $x = Send-FL 'goto IDS_HOTSPOT_MISSIONVENDOR'; if ($x -match '^clicked') { $x } } "the room's job board" 15 }
                        $null = Send-FL 'set hud_style 0'
                    }
                    'chat' {
                        # the chat window (class 0x5CFFC4, bottom-aligned): two lines through the game's own chat print
                        # (0x46A150, FLvibed's subtitles verb `chat <name>|<text>`), the second long enough to wrap
                        Wait-FLRoomReady
                        $null = Send-FLS 'chat Juni|Trent, we have word of Liberty Rogues gathering near the Badlands.'
                        $null = Send-FLS 'chat King|The Order has been watching the Nomads for a long time now, and what we found in the Omicron systems changes everything we thought we knew about this war.'
                        $null = Wait-FLFramesPassed 20
                        Capture-Scene $dir 'chat' $addr
                    }
                    'info' {
                        Wait-FLRoomReady
                        $null = Send-FL 'tap USER_HELP'
                        $up = try { $null = Wait-FLUntil { Vis 'PlayerInfoText' } 'the INFO window' 6; $true } catch { $false }
                        if (-not $up) { $null = Send-FL 'tap USER_HELP' }   # (the game may drop the first one: info_compare.ps1)
                        $null = Wait-FLUntil { Vis 'PlayerInfoText' } 'the INFO window' 15
                        $null = Wait-FLFramesPassed 45
                        Capture-Scene $dir 'info' $addr
                        Close-Window 'PlayerInfoCloseButton' 'PlayerInfoText'
                    }
                }
            } catch { Say "  $scene FAILED: $($_.Exception.Message)"; $code = 2 }
        }
        Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
        Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    }
} catch {
    Say "ERROR: $($_.Exception.Message)"
    $code = 2
} finally {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    foreach ($f in $keep) {
        $b = $before[$f]
        for ($try = 0; $try -lt 120; $try++) {
            try {
                if ($b.copy) { Copy-Item -LiteralPath $b.copy $f -Force -ErrorAction Stop } elseif (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force -ErrorAction Stop }
                break
            } catch { Start-Sleep -Milliseconds 250 }
        }
        $now = if (Test-Path -LiteralPath $f) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash } else { $null }
        if ($now -ne $b.hash) { Say "FAILED to restore $f"; $code = 2 }
    }
    Say "instance $Instance restored ($($keep.Count) files checked)"
    $stop = Join-Path $root "research\experience\shots\sampler$Instance.stop"
    Set-Content -LiteralPath $stop 'rich_ref'
}
Say "rich_ref exit $code -> $Out"
exit $code
