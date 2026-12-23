# The menu screens walked and recorded (audit 176_ U0): the net the menus family's moves (phase 2: pause, saves, front load, options +
# keymap, main menu, the dialogs; modules\hud\src\h2_ask.*, skinmenu.*, skinlists.*, core\ui\options_page.cpp, the controller's
# padmenus.cpp, core\game\screens\pause_* / saves_* / options_* / keymap_*, modules\hud\src\pages\menus\*) are checked with. The
# base_pages pattern (tests\game\base_pages.ps1): -Mode record writes every state's reading as text (a baseline, for the build it ran on);
# -Mode check runs the same walk and compares field by field: any difference is a FAIL naming the size, form, screen, state and field.
# What legitimately varies between starts is masked by name in $Masks, each with its reason; nothing else is skipped.
# One background game per display size (3840x2160, 1280x800); every screen in the pad form (input_mode 1) and the keyboard-and-mouse form
# (input_mode 2). The walk drives the game's own controls (`click <Control>`, `pause`, `menu <button>`, `menuprobe select`): what a move
# changes is what the fields read, not how the walk gets there.
# The walk: front end (main menu; EXIT's confirm, answered STAY; Options GENERAL / CONTROLS (the key bindings) / PERFORMANCE / AUDIO /
# CREDITS; LOAD GAME's character select), then SaveC701 (docked at Manhattan: the loading screen's register; pause; SAVE GAME's list,
# Save0e2b selected (its short description makes SAVE an overwrite: the game's confirm 1798, answered NO), DELETE's confirm (NO); LOAD
# GAME's list; Options in game; QUIT's confirm (NO)), then SaveC706 (in space: the loading register; pause; LOAD GAME's list).
# Nothing is written: every confirm is answered no; the save folder's files and the multiplayer test data (SAVE\mptest: the server test
# character) are hashed before and after, a change is a walk error; PerfOptions.ini and UserKeyMap.ini are hashed too (and put back
# byte for byte if the game rewrote them).
# Recorded per state: the controls D-pad navigation sees (`uiitems`: name, centre, half size; addresses and the hovered control dropped),
# the skin's windows and keep-outs (`uiskin`), the game art still drawn (`uiskin seams`), the pad's menu state (`menus`), the prompt lane
# (`map state` promptbar), HUD 2's hotspots (`uibtn`), the game's text controls (`gametext texts`), the pause menu's codes, the save
# lists' rows in pixels (`menuprobe rows`, without the instance's save count) and the load / save window's mode, delete and confirm;
# a frame per state for the run-judge (the CONTINUE chip, the save rows and the option values are the instance's: frames only).
# Usage (PowerShell tool): tests\game\menu_pages.ps1 -Mode check|record -Instance <n> [-Sizes 3840x2160,1280x800] [-Forms pad,kbm]
#   [-Baseline <file>]   build\release, no build. Output research\experience\runs\menu_pages\<time>\ (record.txt, steps.txt, verdict.txt,
#   <n>_<size>_<form>_<state>.jpg). Exit 0 = PASS (check) / recorded, 1 = a FAIL or a walk error, 2 = no usable baseline.
#   -Scenes <folder> (bench takeover unit 10; off by default): at every state's frame the walk takes the standing HUD 2 view's scene for the
#   design bench (`page scene take`, tests\game\scene_take.ps1: the dialogs' plate, a page with a view) into <folder>\<target>\menu_pages\;
#   `flbench pages` replays them. Nothing the walk reads or compares changes.
param([ValidateSet('record', 'check')][string]$Mode = 'check', [string]$Instance = '', [string[]]$Sizes = @('3840x2160', '1280x800'),
      [ValidateSet('pad', 'kbm')][string[]]$Forms = @('pad', 'kbm'), [string]$Baseline = '', [string]$Scenes = 'off')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Instance) { throw 'name the game instance: -Instance <n> (no default: a default instance belongs to no checkout - tools\test\README.md section 4)' }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\fldata.ps1')
. (Join-Path $root 'tests\game\scene_take.ps1')
Add-Type -AssemblyName System.Drawing

# The baseline: git-ignored evidence (game text), one file for main and every lane: main's research\experience\menu_pages (found through
# the repository's shared git folder, since a lane's research\experience has no junction to it). This script holds its hash.
$BaselineSha256 = '14F5BB8E9B16DFB226006A3E040A4DC6774644A65B70570908D2F1115797C2D0'   # (recorded 17 Nov 2026 on lane menus0 = main b5b1dd97 + this net with the repeatable reading, release build f76d2702 src:clean, instance 6: run research\experience\runs\menu_pages\20261117_080846; the first baseline, 20261117_074348, kept beside it as baseline_20261117_074348_old.txt; audit 176_ U0. 21 Nov 2026: the 2 fields 1280x800 pad / kbm frontload open ui re-recorded from run 20261121_071845, build 9d734b9e = main 8a0a9a35 (the save dates' column under HUD 2, audit 278_; 1162 other fields equal), the 17 Nov file kept as baseline_20261117_080846_old.txt)
$gd = "$(git -C $root rev-parse --path-format=absolute --git-dir 2>$null)"; $cd = "$(git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null)"
$inLane = $gd -and $cd -and [IO.Path]::GetFullPath($gd) -ine [IO.Path]::GetFullPath($cd)
$mainRoot = if ($cd) { Split-Path ([IO.Path]::GetFullPath($cd)) -Parent } else { $root }
$sharedDir = Join-Path $mainRoot 'research\experience\menu_pages'
$defaultBaseline = Join-Path $sharedDir 'baseline.txt'
if (-not $Baseline) { $Baseline = $defaultBaseline }
$isShared = [IO.Path]::GetFullPath($Baseline) -ieq [IO.Path]::GetFullPath($defaultBaseline)
# (a lane may write the shared baseline only when there is none yet - the first record, on a lane that is main + this net; afterwards
# a record replaces it for every lane and is made on main)
if ($inLane -and $Mode -eq 'record' -and $isShared -and (Test-Path -LiteralPath $Baseline)) { throw "-Mode record from a lane ($root) would replace the shared baseline ($Baseline): record on main, or name a -Baseline of your own" }

# What legitimately varies between starts of the same build, masked by name (a regex on "screen|state|field"), each with its reason.
$Masks = @()

$dir = New-FLRunDir -Parent (Join-Path $root 'research\experience\runs\menu_pages') -Instance $Instance
$stamp = Split-Path $dir -Leaf
$recFile = Join-Path $dir 'record.txt'; $stepFile = Join-Path $dir 'steps.txt'; $verdictFile = Join-Path $dir 'verdict.txt'
$script:size = ''; $script:form = ''; $script:W = 0; $script:H = 0; $script:shot = 0
$script:recKeys = @{}; $script:errors = [Collections.Generic.List[string]]::new()
$total = [Diagnostics.Stopwatch]::StartNew()
$crashSince = Get-Date
$build = try { (Get-Content (Join-Path $root 'build\release\build_info.txt') -TotalCount 1) } catch { 'unknown' }
function Say([string]$line) { Write-Host $line; Add-Content -LiteralPath $stepFile $line }
function Note([string]$line) { Add-Content -LiteralPath $stepFile $line }

# ---- one record: "<size>|<form>|<screen>|<state>|<field> = <value>"; a repeated key gets #2, #3 (the walk's order is part of it)
function Rec([string]$screen, [string]$state, [string]$field, $value) {
    $v = ("$value" -replace '[\r\n]+', ' / ').Trim()
    $k = "$($script:size)|$($script:form)|$screen|$state|$field"
    if ($script:recKeys.ContainsKey($k)) { $n = 2; while ($script:recKeys.ContainsKey("$k#$n")) { $n++ }; $k = "$k#$n" }
    $script:recKeys[$k] = $v
    Add-Content -LiteralPath $recFile "$k = $v"
}

# ---- readings (heap addresses never recorded: they differ at every start)
function Lines([string]$s) { @(($s -split "`r?`n") | Where-Object { $_.Trim() }) }
function NoAddr([string]$s) { $s -replace '\b(ctl|vt|root|partner|text|parent|hovered)=[0-9A-Fa-f]{8}\b', '$1=<addr>' -replace '\([0-9a-f]{8}\)', '(<addr>)' }
# The reading made repeatable (VERIFY U0, run 20261117_075154: 116 of 1164 fields differed between two starts of one build). No mask:
# each changing part is normalised or dropped here, where it is read, and only parts that carry no layout:
# - skinmenu rect: the main menu chip's last slide position, left off screen when the chip hides; read only while chip=1 (shown).
# - a game button's rect of zero extent (half 0x0): the control's last placed spot while its window is closed (the pause menu's
#   button on the save / load / options screens): "none", as when it was never placed. A shown button keeps its rect and size.
# - the rollover's hovered control: its heap address (NoAddr) and its state bits st= (hover / press flags of the moment) dropped;
#   its name and the rollover's text and rects stay.
# - menus / lane screen= in the K&M form: the pad's screen tracker, not run while the pad form is off, keeps the last screen it saw
#   (mainmenu / load / pause / room / none by the run's history): dropped in kbm only; its counts (nothing drawn in kbm) stay.
# - the save lists' unnamed parts in `ui`: the names column is read either by the tree walk (its scrolled content, 197x2673 at
#   depth 1.047) or by the hit probe (the visible 513x459 at depth 0), by what the game's hit test answers at the content's centre
#   at that moment (core\ui\ui.cpp CollectAllFrom); with a save list open the unnamed parts are counted, not measured. The list's
#   geometry is held by list.rows (box, line, rows that fit, the bar) and the skin's window lines; named controls keep theirs.
function UiItems {
    $l = Lines (Send-FL 'uiitems')
    $items = @($l | Select-Object -Skip 1 | ForEach-Object { (($_ -replace ' ctl=\S+ vt=\S+ root=\S+', '') -replace '\s+', ' ').Trim() })
    @{ count = [regex]::Match("$($l[0])", 'items=(\d+)').Groups[1].Value; list = $items }
}
function SkinLines { Lines (Send-FL 'uiskin') }
function Read-State {
    $o = [ordered]@{}
    $o.mode = Get-FLMode
    $ui = UiItems
    $o.ui = "$($ui.count): $($ui.list -join ' / ')"
    $o.buttons = (@($ui.list | Where-Object { $_ -match 'Button|Btn|^LoadSave_|^FrontButton|^LoadCharacter|^DeleteCharacter|^MainMenu' }) -join ' / ')
    $sk = SkinLines
    $h = "$($sk[0])"
    $head = foreach ($f in 'on', 'style', 'pad', 'modal', 'docked', 'scene', 'cursor', 'windows', 'page') { "$f=$([regex]::Match($h, "\b$f=(\S+)").Groups[1].Value)" }
    $sm = [regex]::Match($h, 'skinmenu save=\S+ (chip=\S+ placed=\S+ wait=\S+ rect=\S+)')
    $smv = if ($sm.Success) { $sm.Groups[1].Value } else { '' }
    if ($smv -match '^chip=0 ') { $smv = $smv -replace ' rect=\S+$', '' }
    $o['skin.head'] = ($head -join ' ') + $(if ($smv) { " skinmenu $smv" } else { '' })
    $o['skin.windows'] = (@($sk | Select-Object -Skip 1 | Where-Object { $_ -notmatch '^\s*keep ' } | ForEach-Object { (NoAddr ($_.Trim() -replace '\s+', ' ')) -replace ' st=[0-9A-Fa-f]+\b', '' }) -join ' / ')
    $o['skin.keep'] = (@($sk | Where-Object { $_ -match '^\s*keep ' } | ForEach-Object { $_.Trim() -replace '^keep ', '' }) -join ' / ')
    $o.seams = (Lines (Send-FL 'uiskin seams') | ForEach-Object { $_.Trim() }) -join ' / '
    $m = "$((Lines (Send-FL 'menus'))[0])"
    $o.menus = ($m -replace ' last=\S+', '').Trim()
    if ($script:form -eq 'kbm') { $o.menus = $o.menus -replace ' screen=\S+', '' }
    $pb = "$((Lines (Send-FL 'map state') | Where-Object { $_ -match '^promptbar ' } | Select-Object -First 1))"
    $o.lane = @(foreach ($f in @($(if ($script:form -ne 'kbm') { 'screen' })) + 'count', 'visible', 'drawn', 'rows', 'dropped', 'lane', 'column') { "$f=$([regex]::Match($pb, "\b$f=(\S+)").Groups[1].Value)" }) -join ' '
    $o['lane.items'] = [regex]::Match($pb, "items='([^']*)'").Groups[1].Value
    $o['lane.area'] = [regex]::Match($pb, "items='[^']*' area=(\S+)").Groups[1].Value
    $ub = Lines (Send-FL 'uibtn')
    $o.hot = (@($ub | Where-Object { $_ -match '^\s*\d+ [0-9A-F]+ want ' } | ForEach-Object { ($_.Trim() -replace '^(\d+) [0-9A-F]+ ', '$1 ') -replace '\s+', ' ' }) -join ' / ')
    $o['hot.head'] = ([regex]::Match("$($ub | Where-Object { $_ -match '^hud2 hotspots:' })", 'failed=\S+ shown=\S+')).Value
    $o['hot.buttons'] = (@($ub | Where-Object { $_ -match '^(bar|options page|pause menu) button:' } | ForEach-Object { (($_ -replace ' (ctl|text|parent)=[0-9A-F]{8}', '') -replace 'rect=\S*\([^)]*half 0x0\)', 'rect=none').Trim() }) -join ' / ')
    $o.texts = (@(Lines (Send-FL 'gametext texts')) | ForEach-Object { NoAddr ($_.Trim() -replace '\s+', ' ') }) -join ' / '
    $pc = "$(Send-FL 'pausecodes')"
    if ($pc -notmatch 'not open') { $o.pause = (@([regex]::Matches($pc, '(PauseButtonBox\d+) ctl \S+ code (\d+)') | ForEach-Object { "$($_.Groups[1].Value)=$($_.Groups[2].Value)" }) -join ' ') }
    $rows = "$(Send-FL 'menuprobe rows')"
    if ($rows -notmatch '^menuprobe: no save list') {
        # (the instance's save count and the bar's range are the instance's, not the screen's: dropped)
        $o['list.rows'] = ((Lines $rows | ForEach-Object { $_ -replace ' count \d+', '' -replace ' range \S+', '' -replace ' value \S+', '' }) -join ' / ')
        $named = @($ui.list | Where-Object { $_ -notmatch '^center=' })
        $o.ui = "$($ui.count): $($named -join ' / ') / unnamed list parts $($ui.list.Count - $named.Count)"   # (the ui key keeps its place)
    }
    $win = "$((Lines (Send-FL 'menuprobe window'))[0])"
    if ($win -match '^mode ') { $o['list.window'] = "mode=$([regex]::Match($win, 'mode (\d+)').Groups[1].Value) delete_on=$([regex]::Match($win, 'delete_on (\d+)').Groups[1].Value) confirm=$([regex]::Match($win, 'confirm (\d+)').Groups[1].Value) selected=$(if ([int][regex]::Match($win, 'selected (-?\d+)').Groups[1].Value -ge 0) { 'a row' } else { 'none' })" }
    $o
}
function Same($a, $b) { if ($a.Count -ne $b.Count) { return $false }; foreach ($k in $a.Keys) { if ("$($a[$k])" -cne "$($b[$k])") { return $false } }; $true }
# Read until two readings 30 frames apart (0.5 s at the test's 60 fps cap) are equal: the slides of the menus end inside 2 s
function Stable {
    $a = Read-State
    for ($i = 0; $i -lt 16; $i++) {
        $null = Wait-FLFramesPassed 30
        $b = Read-State
        if (Same $a $b) { return $b }
        $a = $b
    }
    $a['unsteady'] = 'the reading changed in every window of 0.5 s for 8 s'
    $a
}
function Shot([string]$name) {
    if ($env:FLVIBED_WORLD) { return "frame not taken: route 1's world draws nothing ($name)" }   # (tools\test\harness\flworld.ps1)
    $script:shot++
    $base = '{0:d3}_{1}_{2}_{3}' -f $script:shot, $script:size, $script:form, ($name -replace '[^\w]+', '_')
    if ($name -notmatch '_error$') { Request-FLScene $script:size $script:form ($name -split '_')[0] $name '' }   # (the state's scene: scene_take.ps1, with -Scenes)
    $png = Save-FLShot -Name $base -Dir $dir
    $img = [Drawing.Image]::FromFile($png)
    try {
        $enc = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'
        $ps = New-Object Drawing.Imaging.EncoderParameters 1
        $ps.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 88L
        $img.Save((Join-Path $dir "$base.jpg"), $enc, $ps)
    } finally { $img.Dispose() }
    [IO.File]::Delete($png)
    Complete-FLScene
    $base
}
# One state: wait for the screen named by $ready (a regex on the skin's window lines or the controls; never a fixed delay), read it until
# it holds, record it with a frame
function State([string]$screen, [string]$state, [string]$ready) {
    if ($ready) { $null = Wait-FLUntil { $t = "$((SkinLines) -join "`n")`n$((Lines (Send-FL 'uiitems')) -join "`n")"; if ($t -match $ready) { 1 } } "$screen $state ($ready)" 20 }
    $s = Stable
    foreach ($e in $s.GetEnumerator()) { Rec $screen $state $e.Key $e.Value }
    $f = Shot "${screen}_$state"
    Note "STATE $($script:size) $($script:form) $screen $state ($f.jpg): lane='$($s['lane.items'])' windows='$($s['skin.windows'])'"
}
function Click([string]$name) {
    $r = Wait-FLUntil { $x = Send-FL "click $name"; if ($x -match '^clicked') { $x } } "click $name" 10
    Note "  click $name ($r)"
}
function Set-Form([string]$form) {
    $null = Send-FL "set input_mode $(if ($form -eq 'pad') { 1 } else { 2 })"
    Clear-FLPad
    $null = Wait-FLFramesPassed 30
}
# ---- the pause menu: opened as Escape opens it; its buttons by the game's action code (+0x360: 1 resume, 2 save, 3 load, 4 options, 5 quit)
function Open-Pause {
    $null = Wait-FLUntil { $r = Send-FL 'pause'; if ($r -match 'open|requested') { $r } } 'pause' 10
    $null = Wait-FLUntil { if ((Send-FL 'pausecodes') -notmatch 'not open') { 1 } } 'the pause menu' 10
}
function Pause-Box([int]$code) {
    $box = [regex]::Match("$(Send-FL 'pausecodes')", "(?m)^(PauseButtonBox\d+) ctl \S+ code $code\s*$").Groups[1].Value
    if (-not $box) { throw "the pause menu has no button of code $code" }
    Click $box
}
function Close-List { Click 'LoadSave_Close'; $null = Wait-FLUntil { if ((Send-FL 'menuprobe window') -match '^menuprobe: no') { 1 } } 'the list closed' 10 }
function Resume { if ((Send-FL 'pausecodes') -notmatch 'not open') { Pause-Box 1 }; $null = Wait-FLUntil { if ((Send-FL 'pausecodes') -match 'not open') { 1 } } 'the pause menu closed' 10 }
function Confirm-No([string]$button = 'Confirm_delBtnNo') { Click $button; $null = Wait-FLUntil { if ((Send-FL "visible $button") -notmatch '^visible') { 1 } } "$button answered" 10 }

# ---- the walks (one screen group each; an error is the group's ERROR record and the walk goes on from a known screen)
function Walk-Front {
    State 'main' 'open' 'mainmenu\s+root=\S+ shown=1'
    $null = Send-FL 'menu exit'
    State 'exit' 'confirm' 'ExitButtonBox1'
    Confirm-No 'ExitButtonBox1'   # (STAY: the box's second button; the first exits the game)
    $null = Send-FL 'menu options'
    State 'options' 'general' 'opt_cancel_btn'
    foreach ($t in @(@('keymapButton', 'controls', 'IBtn_Row0'), @('VideoButton', 'performance', ''), @('AudioButton', 'audio', ''))) {
        Click $t[0]; $null = Wait-FLFramesPassed 20
        State 'options' $t[1] $t[2]
    }
    Click 'CreditsButton'
    State 'credits' 'open' 'CreditsButton'
    Click 'MainMenuButton'
    $null = Wait-FLUntil { if ((SkinLines) -match 'mainmenu\s+root=\S+ shown=1' -and -not ((SkinLines) -match '^\s*options\s')) { 1 } } 'back at the main menu' 15
    $null = Send-FL 'menu load'
    State 'frontload' 'open' 'LoadCharacter'
    Click 'MainMenu'
    $null = Wait-FLUntil { if (-not ((SkinLines) -match '^\s*loadfront\s+root=\S+ shown=1')) { 1 } } 'the character select closed' 15
}
function Walk-Docked {
    Open-Pause
    State 'pause' 'docked' 'pause\s+root=\S+ shown=1'
    Pause-Box 2
    State 'save' 'open' 'LoadSave_SaveGame'
    # Save0e2b ("Save", 2021; in every numbered instance) selected: its description fits the edit, so SAVE asks to overwrite (82_ C2b)
    $sel = Send-FL 'menuprobe select Save0e2b.fl'
    Note "  $sel"
    $row = [regex]::Match($sel, 'row (\d+) sent selected (\d+)')
    if (-not $row.Success -or $row.Groups[1].Value -ne $row.Groups[2].Value) { throw "the fixture row Save0e2b.fl is not selected ($sel): no SAVE is pressed" }
    State 'save' 'selected' ''
    Click 'LoadSave_SaveGame'
    $null = Wait-FLUntil { if ((Send-FL 'menuprobe window') -match ' confirm 4 ') { 1 } } 'the overwrite confirm' 5
    State 'save' 'overwrite_confirm' 'Confirm_delBtnNo'
    Confirm-No
    Click 'LoadSave_Delete'
    $null = Wait-FLUntil { if ((Send-FL 'menuprobe window') -match ' confirm 1 ') { 1 } } 'the delete confirm' 5
    State 'save' 'delete_confirm' 'Confirm_delBtnNo'
    Confirm-No
    Close-List
    Open-Pause; Pause-Box 3
    State 'load' 'docked' 'LoadSave_LoadGame'
    Close-List
    Open-Pause; Pause-Box 4
    State 'options' 'game' 'PreferencesCloseButton'
    Click 'PreferencesCloseButton'
    $null = Wait-FLUntil { if (-not ((SkinLines) -match '^\s*options\s+root=\S+ shown=1')) { 1 } } 'the options closed' 10
    Open-Pause; Pause-Box 5
    State 'quit' 'confirm' 'Confirm_delBtnNo'
    Confirm-No
    Resume
}
function Walk-Space {
    Open-Pause
    State 'pause' 'space' 'pause\s+root=\S+ shown=1'
    Pause-Box 3
    State 'load' 'space' 'LoadSave_LoadGame'
    Close-List
    Resume
}
function Run-Walk([string]$screen, [scriptblock]$walk) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    try { & $walk; Rec $screen 'walk' 'end' 'completed' }
    catch {
        $msg = "$($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"
        Rec $screen 'walk' 'end' "ERROR: $msg"
        $script:errors.Add("[$($script:size) $($script:form) $screen] $msg"); Say "ERROR [$($script:size) $($script:form) $screen] $msg"
        try { $null = Shot "${screen}_error" } catch { }
        try {   # (back to a known screen: every confirm answered no, every list and window closed)
            Clear-FLPad
            foreach ($c in 'Confirm_delBtnNo', 'ExitButtonBox1', 'LoadSave_Close', 'PreferencesCloseButton', 'MainMenu') { if ((Send-FL "visible $c") -match '^visible') { $null = Send-FL "click $c"; $null = Wait-FLFramesPassed 40 } }
            if ((Send-FL 'pausecodes') -notmatch 'not open') { Resume }
        } catch { }
    }
    Say ("  {0} {1} {2}: {3:n1} s" -f $script:size, $script:form, $screen, $sw.Elapsed.TotalSeconds)
}
# The loading screen (M11, a register): after a load, whether the skin drew it (its frame count since the load) and its bar
function Loaded([string]$save, [string]$state) {
    Note "  $(Load-FLSave $save)"
    $null = Wait-FLUntil { if ((Get-FLMode) -eq $state) { 1 } } "$state after $save" 60   # (the count is read once the load has ended)
    $u = "$((SkinLines)[0])"
    $m = [regex]::Match($u, 'skinload frames=(\d+) bar=(\S+)')
    foreach ($form in $Forms) { $script:form = $form; Rec 'loading' $state 'skinned' "drawn=$(if ($m.Success -and [int]$m.Groups[1].Value -gt 0) { 1 } else { 0 }) bar=$($m.Groups[2].Value)" }
}
function Run-Size([string]$size) {
    $wh = $size -split 'x'; $script:W = [int]$wh[0]; $script:H = [int]$wh[1]; $script:size = $size
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    Set-FLInstanceDisplay $Instance 'borderless' "$($script:W), $($script:H)"
    $sw = [Diagnostics.Stopwatch]::StartNew()
    & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance | Select-Object -Last 1 | ForEach-Object { Say "  $_" }
    $null = Wait-FLUntil { if ((Get-FLMode) -eq 'menu' -and (SkinLines) -match 'mainmenu\s+root=\S+ shown=1') { 1 } } 'the main menu' 90
    $null = Send-FL 'fpscap 60'
    $null = Send-FL 'set hud_style 2'   # (HUD 2, the default, whatever the instance's settings file says: no mixed style, decision 77)
    $render = [regex]::Match((Send-FL 'winmode'), 'render (\d+)x(\d+)')
    if ($render.Groups[1].Value -ne "$($script:W)" -or $render.Groups[2].Value -ne "$($script:H)") { throw "the game renders at $($render.Value), not $size" }
    Say ("  {0} ready in {1:n1} s" -f $size, $sw.Elapsed.TotalSeconds)
    foreach ($form in $Forms) { $script:form = $form; Set-Form $form; Run-Walk 'front' { Walk-Front } }
    Loaded 'SaveC701.fl' 'docked'
    $null = Wait-FLUntil { if ((Get-FLMode) -eq 'docked') { 1 } } 'docked after SaveC701' 60
    Wait-FLRoomReady
    foreach ($form in $Forms) { $script:form = $form; Set-Form $form; Run-Walk 'docked' { Walk-Docked } }
    Loaded 'SaveC706.fl' 'space'
    $null = Wait-FLUntil { if ((Get-FLMode) -eq 'space') { 1 } } 'space after SaveC706' 60
    $null = Wait-FLFramesPassed 60
    foreach ($form in $Forms) { $script:form = $form; Set-Form $form; Run-Walk 'space' { Walk-Space } }
}

# ---- what the walk must leave as it was: the save files, the multiplayer test data (the server test character), the settings files
function Snapshot {
    $saveRoot = Split-Path (Split-Path (Get-FLSaveDir) -Parent) -Parent   # (SAVE: Accts\SinglePlayer's grandparent)
    $h = [ordered]@{}
    # (not compared: AutoSave.fl and Restart.fl, which the game itself writes at every load; mptest.log, the multiplayer test hook's
    # own log (tools\test\mptest\flmptest.cpp), seen written by a game start of this walk on 17 Nov 2026. The server's data and the account keys are compared.)
    foreach ($f in @(Get-ChildItem -LiteralPath (Get-FLSaveDir) -Filter '*.fl' -File | Where-Object { $_.Name -notin 'AutoSave.fl', 'Restart.fl' })) { $h["sp\$($f.Name)"] = "$($f.Length) $($f.LastWriteTimeUtc.Ticks)" }
    $mp = Join-Path $saveRoot 'mptest'
    if (Test-Path -LiteralPath $mp) { foreach ($f in @(Get-ChildItem -LiteralPath $mp -Recurse -File -Force | Where-Object { $_.Name -ne 'mptest.log' })) { $h["mp\$($f.FullName.Substring($mp.Length))"] = "$($f.Length) $($f.LastWriteTimeUtc.Ticks)" } }
    $h
}
$saveRootNow = Split-Path (Split-Path (Get-FLSaveDir) -Parent) -Parent
$settingsFiles = @('PerfOptions.ini', 'UserKeyMap.ini') | ForEach-Object { Join-Path $saveRootNow $_ } | Where-Object { Test-Path -LiteralPath $_ }
$settingsCopy = @{}; foreach ($f in $settingsFiles) { $settingsCopy[$f] = [IO.File]::ReadAllBytes($f) }
$before = Snapshot

# ---- the comparison
function Read-Records([string]$file) {
    $h = [ordered]@{}
    foreach ($l in [IO.File]::ReadAllLines($file)) {
        if ($l -match '^#' -or -not $l.Trim()) { continue }
        $i = $l.IndexOf(' = '); if ($i -lt 0) { continue }
        $h[$l.Substring(0, $i)] = $l.Substring($i + 3)
    }
    $h
}
function Mask([string]$key) {
    $p = $key -split '\|', 3
    $rest = ($p[2] -replace '#\d+$', '')
    foreach ($m in $Masks) { if ($rest -match $m.Key) { return $m.Why } }
    $null
}
function InRun([string]$key) { $p = $key -split '\|'; $p[0] -in $Sizes -and $p[1] -in $Forms }

# ---- run
$initial = Get-FLDisplaySize (Get-FLInstallDir)
Add-Content -LiteralPath $recFile "# menu_pages record, build $build, $(Get-Date -Format s), sizes $($Sizes -join ','), forms $($Forms -join ',')"
Say "menu_pages $Mode on instance $Instance, build: $build"
if ($Mode -eq 'check') {
    if (-not (Test-Path -LiteralPath $Baseline)) { Say "NO BASELINE: $Baseline (record one with -Mode record)"; exit 2 }
    $have = (Get-FileHash -LiteralPath $Baseline -Algorithm SHA256).Hash
    if ($BaselineSha256 -and $isShared -and $have -ne $BaselineSha256) { Say "BASELINE CHANGED: $Baseline has sha256 $have, the script records $BaselineSha256"; exit 2 }
    Say "baseline: $Baseline (sha256 $have)"
}
if ($Scenes -ne 'off') { Say (Start-FLScenes -Walk 'menu_pages' -Run $stamp -Root $Scenes) }
try {
    foreach ($size in $Sizes) { Run-Size $size }
} catch { $script:errors.Add("[$($script:size)] the walk stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"); Say "ERROR $($script:errors[-1])" }
finally {
    try { $sl = Stop-FLScenes; if ($sl) { Say $sl } } catch { Say "scenes: the summary failed: $($_.Exception.Message)" }
    try { if (Get-FLGameProcess) { Clear-FLPad; $null = Send-FL 'set input_mode 0' } } catch { }
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    Get-CimInstance Win32_Process -Filter "Name='pwsh.exe'" | Where-Object { $_.CommandLine -match 'flshots\.ps1' -and $_.CommandLine -match "-Instance $([regex]::Escape($Instance))(\s|$)" } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    if ($initial) { Set-FLInstanceDisplay $Instance 'borderless' $initial }
    # (the settings files as they were: the game may rewrite them on a close even with nothing changed; the display size is set back above first)
    foreach ($f in $settingsFiles) { if (-not [Linq.Enumerable]::SequenceEqual([byte[]][IO.File]::ReadAllBytes($f), [byte[]]$settingsCopy[$f])) { [IO.File]::WriteAllBytes($f, $settingsCopy[$f]); Say "  put back $([IO.Path]::GetFileName($f)) (rewritten during the run)" } }
}
$after = Snapshot
foreach ($k in $before.Keys) { if (-not $after.Contains($k)) { $script:errors.Add("a file the walk must not touch is gone: $k") } elseif ($after[$k] -ne $before[$k]) { $script:errors.Add("a file the walk must not touch changed: $k") } }
foreach ($k in $after.Keys) { if (-not $before.Contains($k)) { $script:errors.Add("a file appeared during the walk: $k") } }
foreach ($c in @(Get-FLCrashBlocks $crashSince)) { $script:errors.Add("a game crashed during the run (EXE\FLvibed_crash.log):`n$c") }
foreach ($e in $script:errors) { if ($e -match '^a (file|game)') { Say "ERROR $e" } }
$secs = [int]$total.Elapsed.TotalSeconds
$count = $script:recKeys.Count
if ($Mode -eq 'record') {
    if ($script:errors.Count) {
        Say ''; Say "NOT RECORDED: $($script:errors.Count) walk errors ($count fields, $secs s); $Baseline left as it was. This run's records: $recFile"
        foreach ($e in $script:errors) { Say "  ERROR $e" }
        Add-Content -LiteralPath $verdictFile "NOT RECORDED: $($script:errors.Count) walk errors"
        exit 1
    }
    $bdir = Split-Path $Baseline -Parent
    New-Item -ItemType Directory -Force $bdir | Out-Null
    if (Test-Path -LiteralPath $Baseline) { Copy-Item -LiteralPath $Baseline (Join-Path $bdir ('baseline_{0}_old.txt' -f $stamp)) }
    Copy-Item -LiteralPath $recFile $Baseline -Force
    $sha = (Get-FileHash -LiteralPath $Baseline -Algorithm SHA256).Hash
    $states = @($script:recKeys.Keys | ForEach-Object { ($_ -split '\|')[0..3] -join '|' } | Sort-Object -Unique).Count
    Say ''; Say "RECORDED $count fields in $states states, $($script:shot) frames, $secs s -> $Baseline (sha256 $sha)"
    Add-Content -LiteralPath $verdictFile "RECORDED $count fields, $states states, $secs s, sha256 $sha"
    exit 0
}
$base = Read-Records $Baseline
$now = Read-Records $recFile
$fails = [Collections.Generic.List[string]]::new(); $masked = [Collections.Generic.List[string]]::new(); $same = 0
foreach ($k in $base.Keys) {
    if (-not (InRun $k)) { continue }
    $p = $k -split '\|'
    $why = Mask $k
    if ($why) { $masked.Add("MASKED $k ($why)"); continue }
    if (-not $now.Contains($k)) { $fails.Add("FAIL $($p[0]) $($p[1]) screen=$($p[2]) state=$($p[3]) field=$($p[4]): missing now (baseline '$($base[$k])')"); continue }
    if ($now[$k] -cne $base[$k]) { $fails.Add("FAIL $($p[0]) $($p[1]) screen=$($p[2]) state=$($p[3]) field=$($p[4]): baseline '$($base[$k])' now '$($now[$k])'") } else { $same++ }
}
foreach ($k in $now.Keys) {
    if ($base.Contains($k) -or (Mask $k)) { continue }
    $p = $k -split '\|'
    $fails.Add("FAIL $($p[0]) $($p[1]) screen=$($p[2]) state=$($p[3]) field=$($p[4]): new now ('$($now[$k])'), not in the baseline")
}
[IO.File]::WriteAllLines($verdictFile, [string[]](@($fails) + @($masked | Sort-Object -Unique)))
Say ''
foreach ($f in $fails | Select-Object -First 60) { Say $f }
if ($fails.Count -gt 60) { Say "... $($fails.Count - 60) more in $verdictFile" }
foreach ($e in $script:errors) { Say "  ERROR $e" }
Say ("menu pages check: {0} fields equal, {1} FAIL, {2} masked, {3} walk errors, {4} frames, {5} s - {6}" -f $same, $fails.Count, $masked.Count, $script:errors.Count, $script:shot, $secs, $dir)
Add-Content -LiteralPath $verdictFile ("SUMMARY {0} equal, {1} FAIL, {2} masked, {3} walk errors, {4} s" -f $same, $fails.Count, $masked.Count, $script:errors.Count, $secs)
if ($fails.Count -or $script:errors.Count) { Say 'MENU PAGES: FAIL'; exit 1 }
Say 'MENU PAGES: PASS'
exit 0
