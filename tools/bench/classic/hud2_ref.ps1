# hud2_ref.ps1 - HUD 2's reference frames for the native drawer (audit 326_ unit C6; results 341_). TEST-ONLY.
# One background game per screen size on ONE instance, in the still sky of tests\game\classic_frames.ps1 (SaveC706 raised 25 km), HUD 2
# (hud_style 1) in the pad form with one of its simulated states (`hud2 sim <state>`, as tests\game\bench_record.ps1 records them). In
# each game, in one breath: `hud2 bench record <Records> <dir>\rec <name>` (the frames' records and the game's lists, the bench's
# fixtures' format) and flmptest.dll's reference capture armed through FLvibed's `call` verb with flags 1 (through the cursor pass:
# tools\test\mptest\flmptest_classicref.h): frames over two flat backdrops, read back before Present (so before ReShade), with every
# draw call from the UI pass's start to the cursor pass's end - the game's interface, HUD 2's over pass (its under pass is drawn
# before the capture's start and cleared by it: flmptest_classicref.h, 326_ "PROOFS 3") - and
# every control record. The bench finds each captured frame's record by the layers' hashes (flbench classic hud2).
# Output: <Out>\<W>x<H>\ (frame_<n>.bmp / .draws.txt / .ui.txt, tex_<hash>.bin, loads.txt, library.txt, rec\, steps in
# <Out>\steps.txt). The instance is put back byte for byte, as classic_ref.ps1 does (each file's SHA-256 checked).
#   tools\bench\classic\hud2_ref.ps1 -Instance <n> [-Sizes '1280, 800','1920, 1080','3840, 2160'] [-State combat]
#     [-Frames 4] [-Records 10] [-Out <folder>] [-ColourA 0x000000] [-ColourB 0x808080] [-Arch]
# -Arch: HUD 2's centre setting hud_arch 1 (`hud2 arch 1`, the holographic reticle's arch; recorded in the frames' settings,
# put back to 0 before the game closes), so the frames prove the arch-on HUD as the bench draws it from those records.
# Needs: build\release (deploy -NoBuild) and build\mptest\flmptest.dll (tools\build\buildlock.ps1 mptest) of this checkout.
# -Docked: the docked frame instead (SaveC701, Manhattan; -DockedSave another): HUD 2's INVENTORY page opened by the game's own
# command (`tap USER_INVENTORY`, as tests\game\nn_pages.ps1), and `page scene <Records> <dir>\rec inv` (the view's scenes: the bench
# draws the view again, flbench classic hud2 --scenes) in place of the flight records.
param([Parameter(Mandatory)][string]$Instance, [string[]]$Sizes = @('1280, 800', '1920, 1080', '3840, 2160'),
      [string]$State = 'combat', [int]$Frames = 4, [int]$Records = 10, [switch]$Docked, [string]$DockedSave = 'SaveC701.fl',
      [string]$Out = '', [string]$ColourA = '0x000000', [string]$ColourB = '0x808080', [switch]$Arch)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
if ($Instance -in '1', '2', '3', '6', '7', '22', 'v11nightly') { throw "instance $Instance is the maintainer's: never used by a test" }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\fldata.ps1')
$deploy = Join-Path $root 'tools\test\deploy.ps1'
if (-not $Out) { $Out = Join-Path $root ("research\experience\runs\hud2_ref\" + (Get-Date -Format 'yyyy-MM-dd_HHmmss')) }
New-Item -ItemType Directory -Force $Out | Out-Null
$inst = Join-Path $root "Install\instances\$Instance\Freelancer HD Edition"
$exeDir = Join-Path $inst 'EXE'
$userDir = Get-FLUserDataDir $inst
$dll = Join-Path $root 'build\mptest\flmptest.dll'
if (-not (Test-Path -LiteralPath $dll)) { throw "no $dll (tools\build\buildlock.ps1 mptest)" }
$log = Join-Path $Out 'steps.txt'
function Say([string]$s) { $l = "$(Get-Date -Format 'HH:mm:ss') $s"; Add-Content -LiteralPath $log $l; $l }

# ---- the instance's files as found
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

# The still sky (as tests\game\classic_frames.ps1 Get-SkySave): SaveC706 with its pos raised by 25 km
$src = Join-Path (Get-FLSaveDir) 'SaveC706.fl'
$text = [IO.File]::ReadAllText($src, [Text.Encoding]::Latin1)
$m = [regex]::Match($text, '(?m)^pos = ([^\r\n]*)')
$p = @($m.Groups[1].Value -split ',' | ForEach-Object { [double]$_.Trim() })
$skyY = $p[1] + 25000
$text = $text.Substring(0, $m.Index) + ('pos = {0:0}, {1:0}, {2:0}' -f $p[0], $skyY, $p[2]) + $text.Substring($m.Index + $m.Length)
$sky = Join-Path $Out 'SaveC706sky.fl'
[IO.File]::WriteAllText($sky, $text, [Text.Encoding]::Latin1)

function Sky-Ready {
    $pl = Get-FLPilot
    $st = "$(Send-FL 'state')"
    if ($pl -and [Math]::Abs($pl.Pos[1] - $skyY) -lt 50 -and $st -match 'mode=space' -and $st -match 'paused=0' -and $st -match 'throttle=0\b') { 'still sky' }
}
function Hud2-Ready {
    $h = ("$(Send-FL 'hud2 state')" -split "`n")[0]
    $d = [regex]::Match("$(Send-FL 'device')", 'device=(\S+)').Groups[1].Value
    $sim = [regex]::Match($h, '\bsim=(\S+)').Groups[1].Value
    if ($h -match '^hud2 active=1 visible=1' -and $d -eq 'pad' -and (($State -eq 'live' -and $sim -in '', '-', 'off', 'none') -or $sim -eq $State)) { "device=$d $h" }
}
# -State live: no simulated state; the nearest object that is not a ship targeted (`settarget`), so HUD 2's card shows the game's
# 3D view of it and HUD 2 draws its under pass (the view's backing) before the game's UI pass: the frame in the game's order
function Target-Nearest {
    # (space_debug.cpp `contacts`: "<id> <type> dist=<m>[ dock][ ship]... base=..."; a dockable object, nearest first)
    $c = @([regex]::Matches("$(Send-FL 'contacts')", '(?m)^(\d+) (\S+) dist=(\d+)( dock)?( ship)?') |
        Where-Object { $_.Groups[4].Success -and -not $_.Groups[5].Success } | Sort-Object { [int]$_.Groups[3].Value })
    if (-not $c.Count) { throw "no dockable object to target (contacts)" }
    $r = Send-FL "settarget $($c[0].Groups[1].Value)"
    "$($c[0].Groups[2].Value) $($c[0].Groups[1].Value) at $($c[0].Groups[3].Value) m: $r"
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
        $rec = Join-Path $dir 'rec'
        New-Item -ItemType Directory -Force $rec | Out-Null
        Say "--- $tag"
        Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
        Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
        Say (Set-FLInstanceDisplay $Instance 'borderless' $size)
        $env:FLVIBED_CLASSICREF = $dir
        $save = if ($Docked) { Join-Path (Get-FLSaveDir) $DockedSave } else { $sky }
        try { $r = & $deploy -Release -NoBuild -Background -Instance $Instance -Save $save 2>&1 | Select-Object -Last 1 } finally { Remove-Item Env:FLVIBED_CLASSICREF }
        Say "start: $r"
        $null = Send-FL 'set glyph_style 1'; $null = Send-FLS 'set chatter 2'
        $null = Send-FL 'set hud_style 1'; $null = Send-FL 'hud2 auto'; $null = Send-FL 'set input_mode 1'; Set-FLPad
        $null = Send-FL 'hud2 core 0' # (`hud2 bench record` records the old flight HUD; the new one is on by default since 18 Dec 2026)
        if ($Docked) {
            $addr = [regex]::Match((Get-Content -LiteralPath (Join-Path $dir 'addr.txt') -Raw), 'arm (0x[0-9A-F]+)').Groups[1].Value
            $null = Wait-FLUntil { if ((Send-FL 'state') -match 'mode=(docked|base)\b' -and (((Send-FL 'hotspots') -split "`n")[-1]) -match 'ready$') { 'docked' } } 'docked, the room ready' 90
            $null = Send-FL 'tap USER_INVENTORY'
            # the strip standing is not the page: until the game's inventory window shows, HUD 2 draws only the page's ground and
            # title (nnpage.cpp Draw, page None: "between two windows"; the first docked capture held only that, 341_). So the
            # page itself (nnpage page=2, tests\game\nn_pages.ps1 Wait-Tab) and the room's windows done sliding (hotspots ready)
            Say "page: $(Wait-FLUntil { $s = "$(Send-FL 'nnstrip')"; $n = "$(Send-FL 'nnpage')"; if ($s -match '\bstanding=1\b' -and $s -match '\bheld=0x0\b' -and $n -match '\bpage=2\b' -and (((Send-FL 'hotspots') -split "`n")[-1]) -match 'ready$') { "$s | $(($n -split "`n")[0])" } } 'the INVENTORY page standing with its window' 20)"
            $null = Wait-FLFramesPassed 90 # the slides and eases settle (frames, not time)
            # the capture first, the scenes after it: both log the device's draw slots, and in one breath the scenes' recorder
            # stopped writing after 3 of 10 (c6_docked5, 22 Nov: 180 s, the page standing). The page stands still once
            # settled, so its scenes after the capture are the captured frames' (flbench classic hud2 --scenes matches them
            # by their vertices: a scene that differs matches no frame, never a wrong one)
            $a = Send-FL "call $addr $ColourA $ColourB $Frames 1"
            if ($a -ne 'eax=0x00000000') { throw "arm refused: $a" }
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while (-not (Test-Path -LiteralPath (Join-Path $dir 'done.txt'))) {
                if ($sw.Elapsed.TotalSeconds -gt 60) { throw "the capture wrote no done.txt in 60 s" }
                $null = Wait-FLFramesPassed 2
            }
            $null = Wait-FLFramesPassed 4 # (the capture's slots put back)
            $rr = Send-FL "page scene $Records `"$rec`" inv"
            if ($rr -notmatch '^page scene') { throw "page scene refused: $rr" }
            Say "arm: $a; scene: $rr"
            Say "scenes: $(Wait-FLUntil { $s = "$(Send-FL 'page scene')"; if ($s -match '\bleft=0\b') { $s } } 'the scenes written' 180)" # (4K scenes and lists: tens of MB)
            Say "captured: $((Get-ChildItem -LiteralPath $dir -Filter 'frame_*.bmp').Count) frames, $((Get-ChildItem -LiteralPath $rec -Filter '*.flpage.json').Count) scenes"
            Clear-FLPad
            Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
            Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
            continue
        }
        Say "sky: $(Wait-FLUntil { Sky-Ready } 'the still sky' 90)"
        if ($State -eq 'live') { Say "target: $(Target-Nearest)" } else { $null = Send-FL "hud2 sim $State" }
        if ($Arch) {
            $ar = "$(Send-FL 'hud2 arch 1')"
            if ($ar -notmatch '^hud2 arch 1\s*$') { throw "hud2 arch 1 refused: $ar" }
            Say "arch: $ar"
        }
        Say "hud2: $(Wait-FLUntil { Hud2-Ready } "HUD 2 in state $State on the pad" 30)"
        $null = Wait-FLFramesPassed 90 # the fades and eases settle (frames, not time)
        if ($Arch) { Say "arch: $(Send-FL 'hud2 arch status')" } # (what the game built and drew, its looks)
        $addrFile = Join-Path $dir 'addr.txt'
        if (-not (Test-Path -LiteralPath $addrFile)) { throw "no ${addrFile}: flmptest.dll's capture is not on (FLVIBED_CLASSICREF)" }
        $addr = [regex]::Match((Get-Content -LiteralPath $addrFile -Raw), 'arm (0x[0-9A-F]+)').Groups[1].Value
        # the records first (they start with the next frame), the capture at once after: its frames fall inside the records'
        $rr = Send-FL "hud2 bench record $Records `"$rec`" pad_$State"
        if ($rr -notmatch '^bench record: the next') { throw "bench record refused: $rr" }
        $a = Send-FL "call $addr $ColourA $ColourB $Frames 1"
        Say "record: $rr; arm: $a"
        if ($a -ne 'eax=0x00000000') { throw "arm refused: $a (EXE\..\SAVE\mptest\mptest.log says why)" }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while (-not (Test-Path -LiteralPath (Join-Path $dir 'done.txt'))) {
            if ($sw.Elapsed.TotalSeconds -gt 60) { throw "the capture wrote no done.txt in 60 s" }
            $null = Wait-FLFramesPassed 2
        }
        $recState = Wait-FLUntil { $s = "$(Send-FL 'hud2 bench record')"; if ($s -match '\bleft=0\b') { $s } } 'the records written' 180
        Say "records: $recState"
        Say "captured: $((Get-ChildItem -LiteralPath $dir -Filter 'frame_*.bmp').Count) frames, $((Get-ChildItem -LiteralPath $dir -Filter 'tex_*.bin').Count) textures, $((Get-ChildItem -LiteralPath $rec -Filter '*.flstate.json').Count) records"
        $null = Send-FL 'hud2 sim off'
        if ($Arch) { $null = Send-FL 'hud2 arch 0' }
        Clear-FLPad
        Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
        Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    }
} catch {
    Say "ERROR: $($_.Exception.Message)"
    $code = 2
} finally {
    try { Clear-FLPad } catch { }
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    foreach ($f in $keep) {
        $b = $before[$f]
        # a just-stopped game holds its DLLs a moment: retry for up to 30 s, each file on its own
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
    Set-Content -LiteralPath $stop 'hud2_ref'
}
Say "hud2_ref exit $code -> $Out"
exit $code
