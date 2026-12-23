# classic_ref.ps1 - the classic HUD's reference frames for the native bench's drawer (audit 326_ / 328_ unit C1). TEST-ONLY.
# One background game per screen size on ONE instance, in the still sky of tests\game\classic_frames.ps1 (SaveC706 raised 25 km:
# no traffic behind the panels), the classic HUD (hud_style 0) in the pad form. In each game flmptest.dll's classic
# reference capture (tools\test\mptest\flmptest_classicref.h, FLVIBED_CLASSICREF) is armed through FLvibed's `call` verb: frames
# alternating two flat backdrops at the UI pass's entry, read back from the back buffer before Present (so before ReShade),
# with the pass's every draw call and every control record. Output: <Out>\<W>x<H>\ (frame_<n>.bmp / .draws.txt / .ui.txt,
# tex_<hash>.bin, addr.txt, done.txt, steps.txt, library.txt: the session's material library, every load and deletion).
# The instance is put back byte for byte: every file this run writes or the game rewrites (EXE\flmptest.dll, dacom.ini,
# FLvibed.ini, FLController.ini, FLSubtitles.ini, FLvibed\saves.ini, the user folder's PerfOptions.ini, the exe's display
# bytes) is saved first and restored after, each one's SHA-256 checked (a mismatch is printed as FAILED).
#   tools\bench\classic\classic_ref.ps1 -Instance <n> [-Sizes '1280, 800','1920, 1080','3840, 2160'] [-Out <folder>]
#     [-Frames 4] [-ColourA 0x000000] [-ColourB 0x808080]
# Needs: build\release (deploy -NoBuild) and build\mptest\flmptest.dll (tools\build\buildlock.ps1 mptest) of this checkout.
param([Parameter(Mandatory)][string]$Instance, [string[]]$Sizes = @('1280, 800', '1920, 1080', '3840, 2160'),
      [string]$Out = '', [int]$Frames = 4, [string]$ColourA = '0x000000', [string]$ColourB = '0x808080')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
if ($Instance -in '1', '2', '3', '6', '7', '22', 'v11nightly') { throw "instance $Instance is the maintainer's: never used by a test" }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\fldata.ps1')
$deploy = Join-Path $root 'tools\test\deploy.ps1'
if (-not $Out) { $Out = Join-Path $root ("research\experience\runs\classic_ref\" + (Get-Date -Format 'yyyy-MM-dd_HHmmss')) }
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
    $arrival = [regex]::Match("$(Send-FL 'hud2 state')", '(?m)^\s*arrival\s+want=\d now=([0-9A-F]{8})').Groups[1].Value
    $st = "$(Send-FL 'state')"
    if ($pl -and [Math]::Abs($pl.Pos[1] - $skyY) -lt 50 -and $st -match 'mode=space' -and $st -match 'paused=0' -and $st -match 'throttle=0\b' -and $arrival -eq '00000000') { 'still sky' }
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
        try { $r = & $deploy -Release -NoBuild -Background -Instance $Instance -Save $sky 2>&1 | Select-Object -Last 1 } finally { Remove-Item Env:FLVIBED_CLASSICREF }
        Say "start: $r"
        $null = Send-FL 'set hud_style 0'; $null = Send-FL 'set input_mode 1'; $null = Send-FL 'set glyph_style 1'; $null = Send-FLS 'set chatter 2'
        $s = Wait-FLUntil { Sky-Ready } 'the still sky, no arrival line' 90
        Say "state: $s"
        $addrFile = Join-Path $dir 'addr.txt'
        if (-not (Test-Path -LiteralPath $addrFile)) { throw "no ${addrFile}: flmptest.dll's capture is not on (FLVIBED_CLASSICREF)" }
        $addr = [regex]::Match((Get-Content -LiteralPath $addrFile -Raw), 'arm (0x[0-9A-F]+)').Groups[1].Value
        $a = Send-FL "call $addr $ColourA $ColourB $Frames 0"
        Say "arm: $a"
        if ($a -ne 'eax=0x00000000') { throw "arm refused: $a (EXE\..\SAVE\mptest\mptest.log says why)" }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while (-not (Test-Path -LiteralPath (Join-Path $dir 'done.txt'))) {
            if ($sw.Elapsed.TotalSeconds -gt 60) { throw "the capture wrote no done.txt in 60 s" }
            $null = Wait-FLFramesPassed 2
        }
        Say "captured: $((Get-ChildItem -LiteralPath $dir -Filter 'frame_*.bmp').Count) frames, $((Get-ChildItem -LiteralPath $dir -Filter 'tex_*.bin').Count) textures"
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
    Set-Content -LiteralPath $stop 'classic_ref'
}
Say "classic_ref exit $code -> $Out"
exit $code
