# The bench's transition watcher (audit 321_ B1; tools\bench\README.md "The transition watcher"): one background game, the docked set at 1x
# (fpscap 60 + fixeddt 60), every frame of the game's control tree traced by the DLL (`uitrace`), pictures at the chosen size over each open and
# close (`grab`), then `flbench watch` judges the run (T1, T2, T7) and writes its findings page. One game; about 3 minutes.
#
#   watch.ps1 -Instance <n> [-Checkout <FLvibed folder whose release build is deployed>] [-Size 1280x800] [-Step 2] [-Only a,b] [-Out <folder>]
#             [-NoAnalyze] [-KeepFrames]   (the grabbed frames, ~2 GB a run, are deleted once judged unless -KeepFrames)
#
# The docked set (SaveC701, Manhattan; the pad form, HUD 2): the five NeuroNet closes F5-F9 docked (story, map, inventory, status, help), the six
# opens (commodity, equipment, repair, ships, jobs, news) and their closes back to the room, and the ship dealer's final stage (SaveC7BP, written
# here as base_pages' Write-DerivedSave writes it: rank 10, damaged). Each transition is marked in the trace (`uitrace mark begin <tag>` / `end
# <tag>`) and grabbed from its action until it settled (closes 120 frames, opens 200). The instance's player files (SAVE\, EXE\FLvibed\,
# EXE\*.ini) are copied before the game starts and put back byte for byte after it (the run fails when they are not identical).
# Exit: 0 the run and the judge ran (the findings say what was found), 1 the run failed, 6 the game could not be judged (no trace, no frames).
param([Parameter(Mandatory)][int]$Instance, [string]$Checkout = '', [string]$Size = '1280x800', [int]$Step = 2, [string[]]$Only = @(),
      [string]$Out = '', [int]$CloseFrames = 120, [int]$OpenFrames = 200, [switch]$NoAnalyze, [switch]$KeepFrames)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $Checkout) { $Checkout = $repo }
$Checkout = (Resolve-Path $Checkout).Path
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $repo 'tools\test\harness\flctl.ps1')
. (Join-Path $repo 'tools\test\harness\flsub.ps1')
$inst = Get-FLInstallDir # (refuses the maintainer's instances: tools\test\fldata.ps1 Assert-FLNotOwnerInstance)
$W = [int]($Size -split 'x')[0]; $H = [int]($Size -split 'x')[1]
$tip = (git -C $Checkout rev-parse --short=8 HEAD).Trim()
$dirty = [bool](git -C $Checkout status --porcelain --untracked-files=no -- core modules)
if (-not $Out) { $Out = Join-Path $repo ("research\experience\bench\watch\{0:yyyyMMdd_HHmmss}_{1}_{2}" -f (Get-Date), $tip, $Size) }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'run.log'
$t0 = Get-Date
function L([string]$s) { $l = '{0:HH:mm:ss} {1}' -f (Get-Date), $s; Add-Content -LiteralPath $log $l; Write-Host $l }
function Want([string]$tag) { -not $Only -or $Only -contains $tag -or ($Only | Where-Object { $tag -like $_ }) }
L "watch: checkout $Checkout tip $tip$(if ($dirty) { ' (uncommitted changes in core / modules)' }) instance $Instance size $Size step $Step"
$bi = Join-Path $Checkout 'build\release\build_info.txt'
L "release build deployed: $(if (Test-Path -LiteralPath $bi) { (Get-Content -LiteralPath $bi -TotalCount 1) } else { 'none (tools\build\buildlock.ps1 release)' })"

# ---- the instance's player files, byte for byte
$snap = Join-Path $Out 'snap'
$sets = @(@{ src = Join-Path $inst 'SAVE'; dst = Join-Path $snap 'SAVE'; flat = $false },
          @{ src = Join-Path $inst 'EXE\FLvibed'; dst = Join-Path $snap 'FLvibed'; flat = $false },
          @{ src = Join-Path $inst 'EXE'; dst = Join-Path $snap 'EXEini'; flat = $true })
function SnapFiles($s, $dir) {
    if (-not (Test-Path -LiteralPath $dir)) { return @() }
    if ($s.flat) { @(Get-ChildItem -LiteralPath $dir -File -Filter '*.ini') } else { @(Get-ChildItem -LiteralPath $dir -File -Recurse) }
}
function SnapDiff($s) {
    $a = @{}; foreach ($f in SnapFiles $s $s.src) { $a[$f.FullName.Substring($s.src.Length).TrimStart('\')] = $f.FullName }
    $b = @{}; foreach ($f in SnapFiles $s $s.dst) { $b[$f.FullName.Substring($s.dst.Length).TrimStart('\')] = $f.FullName }
    foreach ($k in $a.Keys) {
        if (-not $b.ContainsKey($k)) { "new: $k" }
        elseif ((Get-FileHash -LiteralPath $a[$k]).Hash -ne (Get-FileHash -LiteralPath $b[$k]).Hash) { "changed: $k" }
    }
    foreach ($k in $b.Keys) { if (-not $a.ContainsKey($k)) { "missing: $k" } }
}
function Take-Snap {
    foreach ($s in $sets) {
        foreach ($f in SnapFiles $s $s.src) {
            $to = Join-Path $s.dst $f.FullName.Substring($s.src.Length).TrimStart('\')
            New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
            Copy-Item -LiteralPath $f.FullName $to
            (Get-Item -LiteralPath $to).LastWriteTimeUtc = $f.LastWriteTimeUtc
        }
    }
}
function Restore-Snap {
    foreach ($s in $sets) {
        foreach ($d in @(SnapDiff $s)) {
            $k = $d -replace '^\w+: ', ''
            $live = Join-Path $s.src $k; $saved = Join-Path $s.dst $k
            if ($d -like 'new:*') { [IO.File]::Delete($live) }
            else { New-Item -ItemType Directory -Force (Split-Path $live) | Out-Null; Copy-Item -LiteralPath $saved $live -Force; (Get-Item -LiteralPath $live).LastWriteTimeUtc = (Get-Item -LiteralPath $saved).LastWriteTimeUtc }
        }
    }
    $left = foreach ($s in $sets) { SnapDiff $s }
    if ($left) { "NOT IDENTICAL: $($left -join '; ')" } else { 'restore: identical' }
}
function Stop-Game {
    try { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue } catch {}
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ((Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*\instances\$Instance\*" }) -and $sw.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 250 }
}
if (Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "*\instances\$Instance\*" }) { throw "instance $Instance runs a game already" }
Take-Snap

# ---- the game's reads
function Pass([int]$n) { $null = Wait-FLFramesPassed $n 20 }
function P8([uint32]$a) { $x = ((Send-FL ('peek 0x{0:X} 1' -f $a)) -split ':\s*'); if ($x.Count -lt 2) { return -1 }; [Convert]::ToInt32($x[1].Trim(), 16) }
function P32([uint32]$a) { try { Get-FLPeek32 $a } catch { 0 } }
function BPRaw { (Send-FL 'basepage') -replace "[\r\n]+", ' ' }
function Kind { $s = BPRaw; if ($s -match '^basepage final ') { 'final' } elseif ($s -match '^basepage (ships|repair|prices|board) ') { $Matches[1] } else { [regex]::Match($s, 'kind=(\S+)').Groups[1].Value } }
function Settled { $m = P32 0x66D3F0; -not (P32 ($m + 0x50C)) -and -not (P8 ($m + 0x348)) -and -not (P8 ($m + 0x368)) } # the NeuroNet manager: no slide, no switch (316_)
function Mark([string]$s) { $null = Send-FL "uitrace mark $s" }
$script:grabs = @()
function Grab-Arm([int]$frames) {
    $g = Join-Path $inst 'EXE\grab'
    if (Test-Path -LiteralPath $g) { [IO.Directory]::Delete($g, $true) }
    $script:grabReply = Send-FLS ("grab $frames 0 0 $W $H $Step")
}
function Grab-Collect([string]$tag) {
    $g = Join-Path $inst 'EXE\grab'; $q = Join-Path $g 'qpc.txt'
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while (-not (Test-Path -LiteralPath $q) -and $sw.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 200 }
    if (-not (Test-Path -LiteralPath $q)) { L "  grab $tag`: no frames written ($script:grabReply)"; return }
    Start-Sleep -Milliseconds 300 # (qpc.txt is the grab's last file; its handle closes right after)
    $to = Join-Path $Out "grab_$tag"
    Move-Item -LiteralPath $g $to
    L "  grab $tag`: $((Get-ChildItem $to -Filter *.bmp).Count) frames"
}
function Close-NN([string]$k, [string]$tag) {
    $m = P32 0x66D3F0
    $null = Send-FL "tap $k"
    $null = Wait-FLUntil { (P32 ($m + 0x3A8)) -and -not (P8 ($m + 0x348)) -and -not (P8 ($m + 0x368)) } "$k open" 20
    Pass 40
    Grab-Arm $CloseFrames; Mark "begin $tag"; $null = Send-FL "tap $k"
    $null = Wait-FLUntil { Settled } "$k closed" 20
    Pass 40; Mark "end $tag"
    Grab-Collect $tag
    Pass 10
}
function Open-Spot([string]$room, [string]$spot, [string]$tag) {
    Wait-FLRoomReady
    if ((Send-FL 'hotspots') -notmatch "(?m)^$spot\s") { $null = Goto-FLRoom $room; Wait-FLRoomReady }
    Pass 60
    Grab-Arm $OpenFrames; Mark "begin $tag"
    $null = Wait-FLUntil { $x = Send-FL "goto $spot"; if ($x -match '^clicked') { $x } } "the room's $spot" 15
    $null = Wait-FLUntil { (Kind) -notin '', '0', 'none', 'unknown' } "the $tag page" 20
    Pass 60; Mark "end $tag"
    Grab-Collect $tag
}
function Close-Page([string]$tag) {
    Mark "begin $tag"
    Press-FLPad @('B')
    $null = Wait-FLUntil { (((Send-FL 'hotspots') -split "`n")[-1]) -match 'ready$' } "$tag closed" 15
    Pass 40; Mark "end $tag"
}

$exit = 0
$src = Join-Path (Get-FLSaveDir) 'SaveC701.fl'
$t = [IO.File]::ReadAllText($src)
$t = [regex]::Replace($t, '(?m)^rank = \d+', 'rank = 10')
foreach ($hp in @{ 'HpShield01' = '0.5'; 'HpThruster01' = '0.4'; 'HpWeapon01' = '0.3'; 'HpWeapon02' = '0.6' }.GetEnumerator()) { $t = [regex]::Replace($t, "(?m)^(equip = \d+, $($hp.Key), )1(?=\r?$)", "`${1}$($hp.Value)") }
[IO.File]::WriteAllText((Join-Path (Get-FLSaveDir) 'SaveC7BP.fl'), $t, [Text.Encoding]::ASCII)
$perf = Join-Path $inst 'SAVE\PerfOptions.ini'
[IO.File]::WriteAllText($perf, (Set-FLPerfSizeText (Get-Content -LiteralPath $perf -Raw) "$W" "$H"))
try {
    & (Join-Path $Checkout 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save 'SaveC701.fl' | Select-Object -Last 2 | ForEach-Object { L $_ }
    Pass 200
    L "fpscap: $(Send-FL 'fpscap 60') | fixeddt: $(Send-FL 'fixeddt 60') | hud_fade: $(Send-FL 'set hud_fade 0') | input: $(Send-FL 'set input_mode 1') | style: $(Send-FL 'set hud_style 2')"
    $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
    Wait-FLRoomReady; Pass 60
    $armed = Send-FL 'uitrace 200000 uitrace.txt'
    L $armed
    if ($armed -notmatch '^uitrace armed') { throw "the DLL has no UI trace ($armed): build the checkout with B1's uitrace" }
    Pass 30
    foreach ($k in @('USER_STORY_STAR', 'USER_NAV_MAP', 'USER_INVENTORY', 'USER_PLAYER_STATS', 'USER_HELP')) {
        $tag = "close_$k"; if (-not (Want $tag)) { continue }
        try { Close-NN $k $tag } catch { L "$tag ERROR: $_"; $exit = 1 }
    }
    foreach ($d in @(@('Trader', 'IDS_HOTSPOT_COMMODITYTRADER', 'commodity'), @('Equipment', 'IDS_HOTSPOT_EQUIPMENTDEALER', 'equipment'),
                     @('Equipment', 'IDS_NN_REPAIR_YOUR_SHIP', 'repair'), @('ShipDealer', 'IDS_HOTSPOT_SHIPDEALER', 'ships'),
                     @('Bar', 'IDS_HOTSPOT_MISSIONVENDOR', 'jobs'), @('Bar', 'IDS_HOTSPOT_NEWSVENDOR', 'news'))) {
        $tag = "open_$($d[2])"; if (-not (Want $tag)) { continue }
        try { Open-Spot $d[0] $d[1] $tag; Close-Page "leave_$($d[2])" } catch { L "$tag ERROR: $_"; $exit = 1 }
    }
    if (Want 'open_final') {
        try {
            Mark 'load SaveC7BP'
            L "  $(Load-FLSave 'SaveC7BP.fl')"
            $null = Wait-FLUntil { (Get-FLMode) -eq 'docked' } 'docked after SaveC7BP' 60
            Wait-FLRoomReady; Pass 30
            $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
            Open-Spot 'ShipDealer' 'IDS_HOTSPOT_SHIPDEALER' 'open_ships2'
            $rows = @([regex]::Matches((BPRaw), '\[([^\]]*)\]') | ForEach-Object { $_.Groups[1].Value })
            $pick = -1; for ($i = 0; $i -lt $rows.Count -and $pick -lt 0; $i++) { if ($rows[$i] -match 'ref=0 ') { $pick = $i } }
            L "  ships rows=$($rows.Count) pick=$pick"
            for ($i = 0; $i -lt $rows.Count -and [int][regex]::Match((BPRaw), ' sel=(-?\d+)').Groups[1].Value -ne $pick; $i++) { Press-FLPad @('Down'); Pass 8 }
            Pass 20
            Grab-Arm $OpenFrames; Mark 'begin open_final'
            Set-FLPad -Buttons @('A')
            try { $null = Wait-FLUntil { (Kind) -eq 'final' } 'A held: the final stage' 8 } finally { Clear-FLPad }
            Pass 60; Mark 'end open_final'
            Grab-Collect 'open_final'
        } catch { L "open_final ERROR: $_"; $exit = 1 }
    }
    L "uitrace: $(Send-FL 'uitrace stop')"
} catch { L "ERROR: $_ $($_.ScriptStackTrace)"; $exit = 1 } finally {
    Stop-Game
    $tr = Join-Path $inst 'EXE\uitrace.txt'
    if (Test-Path -LiteralPath $tr) { Move-Item -LiteralPath $tr (Join-Path $Out 'uitrace.txt') -Force }
    $g = Join-Path $inst 'EXE\grab'
    if (Test-Path -LiteralPath $g) { [IO.Directory]::Delete($g, $true) }
    $r = Restore-Snap
    L $r
    if ($r -ne 'restore: identical') { $exit = 1 }
}
L ("game part: {0:N0} s" -f ((Get-Date) - $t0).TotalSeconds)
if (-not $NoAnalyze) {
    $fb = Join-Path $repo 'build\bench\flbench.exe'
    if (-not (Test-Path -LiteralPath (Join-Path $Out 'uitrace.txt'))) { L 'no trace: cannot judge'; exit 6 }
    if (-not (Test-Path -LiteralPath $fb)) { L "no $fb (tools\build\buildlock.ps1 bench)"; exit 1 }
    & $fb watch $Out | ForEach-Object { L $_ }
    $fx = $LASTEXITCODE
    L ("watch: {0:N0} s in all; findings {1} (flbench exit {2})" -f ((Get-Date) - $t0).TotalSeconds, (Join-Path $Out 'findings.md'), $fx)
    if ($fx -ge 5) { $exit = $fx }
    # the frames (about 2 GB a run) go once judged, unless -KeepFrames: the findings' pictures, the trace and each grab's qpc.txt stay
    if (-not $KeepFrames -and $fx -in 0, 4) {
        $n = 0
        foreach ($d in Get-ChildItem -LiteralPath $Out -Directory -Filter 'grab_*') { foreach ($b in @([IO.Directory]::EnumerateFiles($d.FullName, 'f*.*') | Where-Object { $_ -match '\\f\d+\.(bmp|png)$' })) { [IO.File]::Delete($b); $n++ } }
        L "frames deleted: $n (-KeepFrames keeps them for a later judge)"
    }
}
exit $exit
