# The multiplayer screens walked and recorded (audit 185_ U0): the net the multiplayer family's moves (phase 2: server list, account,
# character select / create / delete, the chat entry, the NeuroNet CHAT / GROUP tabs; core\game\screens\mp*, modules\hud\src\pages\mp\*,
# core\host\chatlines.*, mp_hooks.cpp, nnstrip.cpp) are checked with. The menu_pages pattern (tests\game\menu_pages.ps1): -Mode record writes
# every state's reading as text (a baseline, for the build it ran on); -Mode check runs the same walk and compares field by field.
# What legitimately varies between starts is normalised where it is read (named below), nothing else is skipped.
# The local test server and one client on this instance (tools\test\mptest\README.md); one background game per display size, every screen in
# the pad form (input_mode 1) and the keyboard-and-mouse form (input_mode 2). The walk drives the game's own controls (`click`, `table`,
# `menu`, `tap`, `textpress`, `nnstrip go`), the same in both forms: what a move changes is what the fields read.
# The walk, per form: MULTIPLAYER -> LAN -> (the account screen, the first time in a game: the run's own fresh account set) -> the server
# list (our row selected: the pad's own first-row selection in the pad form, `table` in the K&M form) -> CONNECT -> character select (empty) -> NEW CHARACTER (open, named) -> CREATE -> character select (one)
# -> LOAD -> docked (the base) -> the chat entry (open, "abc" typed, sent to the game's own default recipient; the server's echo
# awaited) -> the NeuroNet CHAT tab, GROUP tab -> the game menu's SELECT NEW CHARACTER -> DELETE's confirm (YES) -> character select
# (empty) -> back to the main menu.
# THE WIRE: the client runs with tools\test\mptest\flmptest.dll's wire tap (FLVIBED_WIRETAP): every IServer / IChatServer call (SAVE\mptest\
# wire.log). Each state records the calls made since the state before it, as "<iface>+<slot>/<argument bytes>" in order, without the
# slots that went quiet (called more than 40 times: what frames send on their own); the chat line's message bytes are recorded whole.
# The run's file guard: SAVE\mptest (server data, account sets) is copied before and put back after the server has stopped (the run's
# account and character only exist during the run); the settings files likewise. Two clients (group invitation, trade, the GROUP window
# with a member) and the death / respawn dialog are not walked here (audit 185_ U0 STATE).
# Usage (PowerShell tool): tests\game\mp_pages.ps1 -Mode check|record -Instance <n> [-Sizes 3840x2160,1280x800] [-Forms pad,kbm]
#   [-Baseline <file>]   build\release + build\mptest, no build. Output research\experience\runs\mp_pages\<time>\ (record.txt, steps.txt,
#   verdict.txt, wire.txt, <n>_<size>_<form>_<state>.jpg). Exit 0 = PASS / recorded, 1 = a FAIL or a walk error, 2 = no usable baseline.
param([ValidateSet('record', 'check')][string]$Mode = 'check', [string]$Instance = '', [string[]]$Sizes = @('3840x2160', '1280x800'),
      [ValidateSet('pad', 'kbm')][string[]]$Forms = @('pad', 'kbm'), [string]$Baseline = '', [ValidateSet('1', 'pointers')][string]$Tap = '1')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Instance) { throw 'name the game instance: -Instance <n> (the multiplayer home is 21; never 6: its SAVE\mptest holds the server test character)' }
if ("$Instance" -eq '6') { throw 'never instance 6 (its SAVE\mptest is the server test character, never reset)' }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\mptest\mptest.ps1')
Add-Type -AssemblyName System.Drawing

$BaselineSha256 = 'A6BFD7340E943E9F387EE43D497CF1AD51D4D8FB4FDC47367060282710CE74C4'   # (slice of 38 fields re-recorded 18 Nov 2026 on lane mp6 a29008a0 release, instance 21, for U5's chat line and CHAT page, audit 185_ U5 STATE 9 / 10: chat entry / typed (ui: CTID parked; pad lane / lane.area: the line's), neuronet chat (ui, skin.keep, lane, lane.items, lane.area, hot, hot.head, nnstrip: the CHAT page); both sizes; the pad neuronet group lane stays U0's (STATE 10: the room's prompts do not come back after the CHAT page, promptbar.cpp); run research\experience\runs\mp_pages\20261118_214249; the file research\experience\mp_pages\baseline_u5.txt becomes baseline.txt at the merge (the old one kept as baseline_<time>_old.txt); earlier: recorded 17 Nov 2026 on lane mp1 = main b4a6b555 + this net, release build b4a6b555 src:clean, instance 21: run research\experience\runs\mp_pages\20261117_202409; audit 185_ U0)
$gd = "$(git -C $root rev-parse --path-format=absolute --git-dir 2>$null)"; $cd = "$(git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null)"
$inLane = $gd -and $cd -and [IO.Path]::GetFullPath($gd) -ine [IO.Path]::GetFullPath($cd)
$mainRoot = if ($cd) { Split-Path ([IO.Path]::GetFullPath($cd)) -Parent } else { $root }
$defaultBaseline = Join-Path $mainRoot 'research\experience\mp_pages\baseline.txt'
if (-not $Baseline) { $Baseline = $defaultBaseline }
$isShared = [IO.Path]::GetFullPath($Baseline) -ieq [IO.Path]::GetFullPath($defaultBaseline)
if ($inLane -and $Mode -eq 'record' -and $isShared -and (Test-Path -LiteralPath $Baseline)) { throw "-Mode record from a lane ($root) would replace the shared baseline ($Baseline): record on main, or name a -Baseline of your own" }

# The server slots every frame calls, whatever the screen (Freelancer.exe's frame update 0x5B2890 steps the server: vt+0x2C, then
# vt+0x30(dt); docs\game\README.md): never part of a state's wire (the quiet rule would drop them only after their 40th call)
$FrameSlots = @('server+2c', 'server+30')
$Account = 'mppages'         # the run's own account set: no key at each game start (the account screen), the server's account removed after
$Character = 'FLvPages'       # the run's character: made and deleted in every form
$dir = New-FLRunDir -Parent (Join-Path $root 'research\experience\runs\mp_pages') -Instance $Instance
$stamp = Split-Path $dir -Leaf
$recFile = Join-Path $dir 'record.txt'; $stepFile = Join-Path $dir 'steps.txt'; $verdictFile = Join-Path $dir 'verdict.txt'; $wireFile = Join-Path $dir 'wire.txt'
$script:size = ''; $script:form = ''; $script:W = 0; $script:H = 0; $script:shot = 0
$script:recKeys = @{}; $script:errors = [Collections.Generic.List[string]]::new()
$script:wirePos = 0; $script:wirePid = 0; $script:quiet = @{}
$total = [Diagnostics.Stopwatch]::StartNew()
$crashSince = Get-Date
$build = try { (Get-Content (Join-Path $root 'build\release\build_info.txt') -TotalCount 1) } catch { 'unknown' }
function Say([string]$line) { Write-Host $line; Add-Content -LiteralPath $stepFile $line }
function Note([string]$line) { Add-Content -LiteralPath $stepFile $line }
function Rec([string]$screen, [string]$state, [string]$field, $value) {
    $v = ("$value" -replace '[\r\n]+', ' / ').Trim()
    $k = "$($script:size)|$($script:form)|$screen|$state|$field"
    if ($script:recKeys.ContainsKey($k)) { $n = 2; while ($script:recKeys.ContainsKey("$k#$n")) { $n++ }; $k = "$k#$n" }
    $script:recKeys[$k] = $v
    Add-Content -LiteralPath $recFile "$k = $v"
}

# ---- readings: menu_pages' (tests\game\menu_pages.ps1 Read-State, the same normalisations) plus the multiplayer ones
function Lines([string]$s) { @(($s -split "`r?`n") | Where-Object { $_.Trim() }) }
function NoAddr([string]$s) { $s -replace '\b(ctl|vt|root|partner|text|parent|hovered)=[0-9A-Fa-f]{8}\b', '$1=<addr>' -replace '\([0-9a-f]{8}\)', '(<addr>)' }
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
    $sk = SkinLines
    $h = "$($sk[0])"
    $head = foreach ($f in 'on', 'style', 'pad', 'modal', 'docked', 'scene', 'cursor', 'windows', 'page') { "$f=$([regex]::Match($h, "\b$f=(\S+)").Groups[1].Value)" }
    $sm = [regex]::Match($h, 'skinmenu save=\S+ (chip=\S+ placed=\S+ wait=\S+ rect=\S+)')
    $smv = if ($sm.Success) { $sm.Groups[1].Value } else { '' }
    if ($smv -match '^chip=0 ') { $smv = $smv -replace ' rect=\S+$', '' }
    $o['skin.head'] = ($head -join ' ') + $(if ($smv) { " skinmenu $smv" } else { '' })
    # (the hover help's rest= is its timer, counting while the cursor rests on a hotspot: dropped; its word and rects stay)
    $o['skin.windows'] = (@($sk | Select-Object -Skip 1 | Where-Object { $_ -notmatch '^\s*keep ' } | ForEach-Object { (NoAddr ($_.Trim() -replace '\s+', ' ')) -replace ' st=[0-9A-Fa-f]+\b', '' -replace ' rest=\S+', '' }) -join ' / ')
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
    foreach ($t in 'ServerTable', 'CharacterTable') { if ($ui.list -match "^$t ") { $o["table.$t"] = (Lines (Send-FL "table $t") | ForEach-Object { NoAddr ($_.Trim() -replace '\s+', ' ') }) -join ' / ' } }
    $tm = "$(Send-FL 'textmodel')"
    # (the account screen's key is the run's fresh one: its text is the only part not recorded)
    if ($tm -match '^edit=') { $o.text = (NoAddr ($tm.Trim() -replace '\s+', ' ')) -replace '^(edit=AccountID .*text=\[)[^\]]*\]', '$1<the run''s new key>]' }
    $o.nnstrip = NoAddr (((Lines (Send-FL 'nnstrip')) | ForEach-Object { $_.Trim() -replace '\s+', ' ' }) -join ' / ')
    $o
}
function Same($a, $b) { if ($a.Count -ne $b.Count) { return $false }; foreach ($k in $a.Keys) { if ("$($a[$k])" -cne "$($b[$k])") { return $false } }; $true }
function Stable {
    $a = Read-State
    $p = $a
    for ($i = 0; $i -lt 16; $i++) {
        $null = Wait-FLFramesPassed 30
        $b = Read-State
        if (Same $a $b) { return $b }
        $p = $a; $a = $b
    }
    $a['unsteady'] = "the reading changed in every window of 0.5 s for 8 s: $(@($a.Keys | Where-Object { "$($a[$_])" -cne "$($p[$_])" }) -join ', ')"
    $a
}
function Shot([string]$name) {
    $script:shot++
    $base = '{0:d3}_{1}_{2}_{3}' -f $script:shot, $script:size, $script:form, ($name -replace '[^\w]+', '_')
    $png = Save-FLShot -Name $base -Dir $dir
    $img = [Drawing.Image]::FromFile($png)
    try {
        $enc = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'
        $ps = New-Object Drawing.Imaging.EncoderParameters 1
        $ps.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), 88L
        $img.Save((Join-Path $dir "$base.jpg"), $enc, $ps)
    } finally { $img.Dispose() }
    [IO.File]::Delete($png)
    $base
}
# ---- the wire: this client's lines of SAVE\mptest\wire.log since the last state (the tap writes "<pid> t=<ms> wire ...")
function Wire-Since {
    $f = Join-Path (Get-FLMpRoot) 'wire.log'
    if (-not (Test-Path -LiteralPath $f)) { return @() }
    $fs = [IO.File]::Open($f, 'Open', 'Read', 'ReadWrite')
    try { $null = $fs.Seek($script:wirePos, 'Begin'); $text = (New-Object IO.StreamReader($fs)).ReadToEnd(); $script:wirePos = $fs.Length } finally { $fs.Dispose() }
    $mine = @(Lines $text | Where-Object { $_ -match "^$($script:wirePid) " })
    if ($mine.Count) { Add-Content -LiteralPath $wireFile $mine }
    foreach ($l in $mine) { $q = [regex]::Match($l, 'wire (\w+) \+0x([0-9a-f]+) quiet:'); if ($q.Success) { $script:quiet["$($q.Groups[1].Value)+$($q.Groups[2].Value)"] = 1 } }
    $mine
}
function Wire-Fields($o) {
    $calls = @(Wire-Since | ForEach-Object { [regex]::Match($_, 'wire (\w+) \+0x([0-9a-f]+) bytes=(-?\d+) .*?(?: message=([0-9a-f]+))?$') } | Where-Object { $_.Success })
    $seq = @($calls | Where-Object { $FrameSlots -notcontains "$($_.Groups[1].Value)+$($_.Groups[2].Value)" -and -not $script:quiet.ContainsKey("$($_.Groups[1].Value)+$($_.Groups[2].Value)") } | ForEach-Object { "$($_.Groups[1].Value)+$($_.Groups[2].Value)/$($_.Groups[3].Value)" })
    $o.wire = $seq -join ' '
    $msg = @($calls | Where-Object { $_.Groups[4].Success } | ForEach-Object { $_.Groups[4].Value })
    if ($msg.Count) { $o['wire.chat'] = $msg -join ' ' }
}
# One state: wait for the screen named by $ready (a regex on the skin's lines or the controls), read it until it holds, the wire since the
# state before, a frame
function State([string]$screen, [string]$state, [string]$ready) {
    if ($ready) { $null = Wait-FLUntil { $t = "$((SkinLines) -join "`n")`n$((Lines (Send-FL 'uiitems')) -join "`n")"; if ($t -match $ready) { 1 } } "$screen $state ($ready)" 20 }
    $s = Stable
    # (NOT EXPLAINED, the one normalisation without a cause found: on the two tables' screens in the pad form, which of the front-end
    # buttons (vt 0x005E5AF4: MAIN MENU, CONNECT, NEW CHARACTER ...) count as seams differs between starts with everything else equal -
    # their state bit 1, core\ui\winplates.cpp FullyShown (runs mp_pages\20261117_194825 .. 201916); the K&M form never differs. Those
    # buttons are left out of that reading in the pad form (the boxes stay; uiitems still lists every button); for the prove)
    if ($script:form -eq 'pad' -and $screen -in 'servers', 'charsel') {
        $kept = @($s.seams -split ' / ' | Select-Object -Skip 1 | Where-Object { $_ -notmatch ' vt 0x005E5AF4$' })
        $s.seams = (@("seams $($kept.Count) (front-end buttons not read in the pad form)") + $kept) -join ' / '
    }
    Wire-Fields $s
    foreach ($e in $s.GetEnumerator()) { Rec $screen $state $e.Key $e.Value }
    $f = Shot "${screen}_$state"
    Note "STATE $($script:size) $($script:form) $screen $state ($f.jpg): wire='$($s.wire)'"
}
function Click([string]$name) {
    $r = Wait-FLUntil { $x = Send-FL "click $name"; if ($x -match '^clicked') { $x } } "click $name" 10
    Note "  click $name ($r)"
}
function Visible([string]$name) { (Send-FL "visible $name") -match '^visible' }
# The first row of a front-end table selected as each form selects it: in the pad form the pad itself selects the first row once the
# screen settles (padmenus.cpp MpTable: StepMpRow, `menus` focused=1), so the walk waits for that and selects nothing (a `table` select
# of its own raced the pad's: focused 0 or 1 and the buttons' art by which came first); in the K&M form `table <name> 1` (the row's click)
function Select-First([string]$table, [int]$sec) {
    if ($script:form -eq 'pad') {
        $null = Wait-FLUntil { (Send-FL 'menus') -match 'screen=mptable .*focused=1' -and (Send-FL "table $table") -match 'selected=1\b' } "the pad's own first row in $table" $sec
    } else {
        $null = Wait-FLUntil { (Send-FL "table $table 1") -match '^selected' } "the first row of $table selected" $sec
    }
}
function Set-Form([string]$form) {
    $null = Send-FL "set input_mode $(if ($form -eq 'pad') { 1 } else { 2 })"
    Clear-FLPad
    $null = Wait-FLFramesPassed 30
}

# ---- the walk (one form)
function Walk-Mp {
    $null = Send-FL 'menu multiplayer'
    $null = Wait-FLUntil { Visible 'PromptYes' } 'the LAN / INTERNET prompt' 15
    $null = Wait-FLUntil { if (Visible 'PromptYes') { $null = Send-FL 'click PromptYes'; $false } else { $true } } 'LAN chosen' 15   # (a click while it comes up is dropped)
    $null = Wait-FLUntil { (Send-FL 'uiitems') -match '(?m)^(SelectServer|ServerTable)\s' } 'the account screen or the server list' 20
    if (Visible 'SelectServer') {
        State 'account' 'open' 'SelectServer'
        Click 'SelectServer'
    }
    # (no state before the row is selected: `table` reports the rows that fit, not the servers found, so an empty list cannot be told
    # from a full one; and the pad selects the first server itself as the list settles)
    # an empty LAN list (seen in 2 of 9 runs on 17 Nov 2026, for a whole run, both forms: the enumeration answered by Windows' DirectPlay
    # helper dpnsvr.exe, shared by every test server's start and kill; not explained): the list's own REFRESH LIST, as a player would,
    # up to three times, each noted in steps.txt
    $found = $false
    for ($try = 0; $try -lt 4 -and -not $found; $try++) {
        if ($try) { Note "  the LAN list is empty after 20 s: REFRESH LIST ($try)"; Click 'Refresh' }
        try { Select-First 'ServerTable' 20; $found = $true } catch { if ($try -eq 3) { throw } }
    }
    $null = Wait-FLUntil { Visible 'Connect' } 'CONNECT enabled' 10
    State 'servers' 'selected' ''
    Click 'Connect'
    $null = Wait-FLUntil { (Send-FL 'uiitems') -match '(?m)^(NewCharacter|ErrorOkayButton)\s' } 'the character list' 30
    if (Visible 'ErrorOkayButton') { throw 'the server refused the connection (NN_Error)' }
    State 'charsel' 'empty' 'NewCharacter'
    if ((Send-FL 'table CharacterTable 1') -match '^selected') { throw "the run's fresh account has a character already" }
    Click 'NewCharacter'
    State 'charcreate' 'open' '(?m)^CharacterName\s'
    $null = Send-FL "type $Character"
    $null = Wait-FLUntil { Visible 'SelectShip' } 'CREATE enabled' 10
    State 'charcreate' 'named' ''
    Click 'SelectShip'
    Select-First 'CharacterTable' 20
    $null = Wait-FLUntil { Visible 'LoadCharacter' } 'LOAD enabled' 10
    State 'charsel' 'one' ''
    Click 'LoadCharacter'
    $null = Wait-FLUntil { (Send-FL 'state') -match 'base=0x[1-9a-f]' } 'docked on the server' 90
    Wait-FLRoomReady
    State 'docked' 'base' ''
    # the chat entry: the game's own line (CTID), typed through the game's key path, sent with its Enter
    $null = Send-FL 'tap USER_CHAT'
    $null = Wait-FLUntil { Visible 'CTID' } 'the chat line' 10
    State 'chat' 'entry' ''
    $null = Send-FL 'textpress type abc'
    $null = Wait-FLUntil { (Send-FL 'textmodel') -match 'text=\[abc\]' } 'abc in the chat line' 10
    State 'chat' 'typed' ''
    $null = Send-FL 'textpress enter'
    $null = Wait-FLUntil { -not (Visible 'CTID') } 'the chat line closed' 10
    $null = Wait-FLUntil { (Send-FL 'mp') -match "$Character\b.*abc|abc" } 'the line back from the server' 15
    State 'chat' 'sent' ''
    # the NeuroNet's multiplayer tabs: the game's own INVENTORY command opens it (as nn_pages does), then a press on the strip's tab, as a click
    $null = Send-FL 'tap USER_INVENTORY'
    $null = Wait-FLUntil { (Send-FL 'nnstrip') -match 'standing=1' } 'the NeuroNet open' 10
    foreach ($tab in 'chat', 'group') {
        $null = Wait-FLUntil { (Send-FL "nnstrip go $tab") -match 'pressed' } "the $tab tab pressed" 10
        $null = Wait-FLFramesPassed 30
        State 'neuronet' $tab ''
    }
    Close-Windows
    # back to character select through the game menu (SELECT NEW CHARACTER) and DELETE
    $null = Wait-FLUntil { $r = Send-FL 'pause'; if ($r -match 'open|requested') { $r } } 'pause' 10
    $null = Wait-FLUntil { if ((Send-FL 'pausecodes') -notmatch 'not open') { 1 } } 'the game menu' 10
    State 'pause' 'mp' ''
    $box = [regex]::Match("$(Send-FL 'uiitems')", '(?m)^(PauseButtonBox1)\s').Groups[1].Value
    if (-not $box) { throw 'the game menu has no PauseButtonBox1 (SELECT NEW CHARACTER)' }
    Click $box
    $null = Wait-FLUntil { (Send-FL 'uiitems') -match '(?m)^(CharacterTable|Confirm_delBtnYes)\s' } 'character select or its confirm' 20
    if (Visible 'Confirm_delBtnYes') { State 'pause' 'newchar_confirm' 'Confirm_delBtnYes'; Click 'Confirm_delBtnYes' }
    $null = Wait-FLUntil { (Send-FL 'table CharacterTable') -match 'rows=' } 'character select' 30
    Select-First 'CharacterTable' 30
    State 'charsel' 'back' ''
    Click 'DeleteCharacter'
    State 'charsel' 'delete_confirm' 'Confirm_delBtnYes'
    Click 'Confirm_delBtnYes'
    $null = Wait-FLUntil { (Send-FL 'table CharacterTable 1') -notmatch '^selected' -and -not (Visible 'Confirm_delBtnYes') } 'the character deleted' 20
    State 'charsel' 'deleted' ''
    To-MainMenu
    # what leaving sent (the disconnect), read here rather than in the next form's first state
    $null = Wait-FLFramesPassed 30
    $w = [ordered]@{}; Wire-Fields $w; foreach ($e in $w.GetEnumerator()) { Rec 'main' 'left' $e.Key $e.Value }
}
function Close-Windows { if ((Send-FL 'nnstrip') -match 'standing=1') { $null = Send-FL 'nnstrip close'; $null = Wait-FLUntil { (Send-FL 'nnstrip') -match 'standing=0' } 'the NeuroNet closed' 15 } }
# out to the main menu from wherever the walk stopped: confirms answered, the game menu's QUIT TO MAIN MENU, the screens' MAIN MENU
function To-MainMenu {
    $null = Wait-FLUntil {
        $u = Send-FL 'uiitems'
        if ($u -match '(?m)^FrontButton') { return $true }
        foreach ($b in 'Confirm_delBtnYes', 'ErrorOkayButton', 'MainMenu', 'PauseButtonBox4') { if ($u -match "(?m)^$b\s" -and (Visible $b)) { $null = Send-FL "click $b"; return $false } }
        if ((Send-FL 'state') -match 'mode=(space|docked)') { $null = Send-FL 'pause' }
        $false } 'the main menu' 60
}
function Run-Walk([string]$screen, [scriptblock]$walk) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    try { & $walk; Rec $screen 'walk' 'end' 'completed' }
    catch {
        $msg = "$($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"
        Rec $screen 'walk' 'end' "ERROR: $msg"
        $script:errors.Add("[$($script:size) $($script:form) $screen] $msg"); Say "ERROR [$($script:size) $($script:form) $screen] $msg"
        try { $null = Shot "${screen}_error" } catch { }
        try { Clear-FLPad; if (Visible 'CTID') { $null = Send-FL 'tap USER_CANCEL' }; Close-Windows; To-MainMenu } catch { }
    }
    Say ("  {0} {1} {2}: {3:n1} s" -f $script:size, $script:form, $screen, $sw.Elapsed.TotalSeconds)
}
function Run-Size([string]$size) {
    $wh = $size -split 'x'; $script:W = [int]$wh[0]; $script:H = [int]$wh[1]; $script:size = $size
    Stop-Client
    Set-FLInstanceDisplay $Instance 'borderless' "$($script:W), $($script:H)"
    $set = Join-Path (Get-FLMpRoot) "accounts\$Account"
    if (Test-Path -LiteralPath $set) { [IO.Directory]::Delete($set, $true) }   # (a fresh key at each start: the account screen shows)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $old = @{ acc = $env:FLVIBED_MPACCOUNT; tap = $env:FLVIBED_WIRETAP }
    try {
        $env:FLVIBED_MPACCOUNT = $Account; $env:FLVIBED_WIRETAP = $Tap
        & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance | Select-Object -Last 1 | ForEach-Object { Say "  $_" }
    } finally { $env:FLVIBED_MPACCOUNT = $old.acc; $env:FLVIBED_WIRETAP = $old.tap }
    $null = Wait-FLUntil { if ((Get-FLMode) -eq 'menu' -and (SkinLines) -match 'mainmenu\s+root=\S+ shown=1') { 1 } } 'the main menu' 90
    $script:wirePid = (Get-FLGameProcess).Id; $script:quiet = @{}
    $wl = Join-Path (Get-FLMpRoot) 'wire.log'
    if (-not (Test-Path -LiteralPath $wl) -or -not (Select-String -LiteralPath $wl -Pattern "^$($script:wirePid) t=\d+ wire: on" -Quiet)) { throw "the client (pid $($script:wirePid)) has no wire tap (FLVIBED_WIRETAP; build\mptest\flmptest.dll current?)" }
    $script:wirePos = (Get-Item -LiteralPath $wl).Length
    $null = Send-FL 'fpscap 60'
    $null = Send-FL 'set hud_style 2'
    $render = [regex]::Match((Send-FL 'winmode'), 'render (\d+)x(\d+)')
    if ($render.Groups[1].Value -ne "$($script:W)" -or $render.Groups[2].Value -ne "$($script:H)") { throw "the game renders at $($render.Value), not $size" }
    Say ("  {0} ready in {1:n1} s (client pid {2})" -f $size, $sw.Elapsed.TotalSeconds, $script:wirePid)
    foreach ($form in $Forms) { $script:form = $form; Set-Form $form; Run-Walk 'mp' { Walk-Mp } }
    try { Clear-FLPad; $null = Send-FL 'set input_mode 0'; Say "  $(Exit-FLMpClient)" } catch { Say "  the client did not leave cleanly: $($_.Exception.Message)" }
}
function Stop-Client { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue; Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue }

# ---- what the run must leave as it was: SAVE\mptest (server data, account sets; the ledger and the wire log only grow), the settings files
$mpRoot = Get-FLMpRoot
function Files([string]$base) { $h = [ordered]@{}; if (Test-Path -LiteralPath $base) { foreach ($f in @(Get-ChildItem -LiteralPath $base -Recurse -File -Force | Where-Object { $_.Name -notin 'mptest.log', 'wire.log' })) { $h[$f.FullName.Substring($base.Length)] = $f.FullName } }; $h }
$mpDirs = @{}; foreach ($d in @(Get-ChildItem -LiteralPath $mpRoot -Recurse -Directory -Force)) { $mpDirs[$d.FullName] = 1 }
$mpCopy = @{}; foreach ($e in (Files $mpRoot).GetEnumerator()) { $mpCopy[$e.Key] = [IO.File]::ReadAllBytes($e.Value) }
$install = Get-FLInstallDir
$saveRoot = Get-FLUserDataDir $install
$settings = @(Get-ChildItem -LiteralPath $saveRoot -Filter '*.ini' -File) + @(Get-ChildItem -LiteralPath (Join-Path $install 'EXE') -Filter '*.ini' -File)
$setCopy = @{}; foreach ($f in $settings) { $setCopy[$f.FullName] = [IO.File]::ReadAllBytes($f.FullName) }
function Put-Back {
    $now = Files $mpRoot
    foreach ($k in @($now.Keys)) { if (-not $mpCopy.ContainsKey($k)) { [IO.File]::Delete($now[$k]); Note "  removed $k (made by the run)" } }
    foreach ($k in $mpCopy.Keys) { $p = Join-Path $mpRoot $k; if (-not (Test-Path -LiteralPath $p) -or -not [Linq.Enumerable]::SequenceEqual([byte[]][IO.File]::ReadAllBytes($p), [byte[]]$mpCopy[$k])) { $null = New-Item -ItemType Directory -Force (Split-Path $p -Parent); [IO.File]::WriteAllBytes($p, $mpCopy[$k]); Note "  put back $k" } }
    foreach ($d in @(Get-ChildItem -LiteralPath $mpRoot -Recurse -Directory -Force | Where-Object { -not $mpDirs.ContainsKey($_.FullName) } | Sort-Object { $_.FullName.Length } -Descending)) { if (-not (Get-ChildItem -LiteralPath $d.FullName -Force)) { [IO.Directory]::Delete($d.FullName); Note "  removed empty folder $($d.FullName.Substring($mpRoot.Length))" } }
    foreach ($f in $setCopy.Keys) { if (-not [Linq.Enumerable]::SequenceEqual([byte[]][IO.File]::ReadAllBytes($f), [byte[]]$setCopy[$f])) { [IO.File]::WriteAllBytes($f, $setCopy[$f]); Say "  put back $([IO.Path]::GetFileName($f)) (rewritten during the run)" } }
    $bad = @($mpCopy.Keys | Where-Object { $p = Join-Path $mpRoot $_; -not (Test-Path -LiteralPath $p) -or (Get-FileHash -LiteralPath $p).Hash -ne [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($mpCopy[$_])).Replace('-', '') })
    $bad += @($setCopy.Keys | Where-Object { (Get-FileHash -LiteralPath $_).Hash -ne [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($setCopy[$_])).Replace('-', '') })
    $extra = @((Files $mpRoot).Keys | Where-Object { -not $mpCopy.ContainsKey($_) })
    Say "  files: $($mpCopy.Count) of SAVE\mptest and $($setCopy.Count) settings files as before: $(if ($bad.Count -or $extra.Count) { "NO ($($bad.Count) differ, $($extra.Count) extra)" } else { 'yes' })"
    if ($bad.Count -or $extra.Count) { $script:errors.Add("files not as before after the put-back: $(@($bad) + @($extra) -join ', ')") }
}

# ---- the comparison (menu_pages')
function Read-Records([string]$file) {
    $h = [ordered]@{}
    foreach ($l in [IO.File]::ReadAllLines($file)) {
        if ($l -match '^#' -or -not $l.Trim()) { continue }
        $i = $l.IndexOf(' = '); if ($i -lt 0) { continue }
        $h[$l.Substring(0, $i)] = $l.Substring($i + 3)
    }
    $h
}
function InRun([string]$key) { $p = $key -split '\|'; $p[0] -in $Sizes -and $p[1] -in $Forms }

# ---- run
$initial = Get-FLDisplaySize $install
Add-Content -LiteralPath $recFile "# mp_pages record, build $build, $(Get-Date -Format s), sizes $($Sizes -join ','), forms $($Forms -join ',')"
Say "mp_pages $Mode on instance $Instance, build: $build"
if ($Mode -eq 'check') {
    if (-not (Test-Path -LiteralPath $Baseline)) { Say "NO BASELINE: $Baseline (record one with -Mode record)"; exit 2 }
    $have = (Get-FileHash -LiteralPath $Baseline -Algorithm SHA256).Hash
    if ($BaselineSha256 -and $isShared -and $have -ne $BaselineSha256) { Say "BASELINE CHANGED: $Baseline has sha256 $have, the script records $BaselineSha256"; exit 2 }
    Say "baseline: $Baseline (sha256 $have)"
}
try {
    Stop-Client
    Say "  $(Stop-FLMpServer)"
    Say "  $(Start-FLMpServer | Select-Object -Last 1)"
    foreach ($size in $Sizes) { Run-Size $size }
} catch { $script:errors.Add("[$($script:size)] the walk stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"); Say "ERROR $($script:errors[-1])" }
finally {
    Stop-Client
    Get-CimInstance Win32_Process -Filter "Name='pwsh.exe'" | Where-Object { $_.CommandLine -match 'flshots\.ps1' -and $_.CommandLine -match "-Instance $([regex]::Escape($Instance))(\s|$)" } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    Say "  $(Stop-FLMpServer)"
    if ($initial) { Set-FLInstanceDisplay $Instance 'borderless' $initial }
    Put-Back
}
foreach ($c in @(Get-FLCrashBlocks $crashSince)) { $script:errors.Add("a game crashed during the run (EXE\FLvibed_crash.log):`n$c") }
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
$fails = [Collections.Generic.List[string]]::new(); $same = 0
foreach ($k in $base.Keys) {
    if (-not (InRun $k)) { continue }
    $p = $k -split '\|'
    if (-not $now.Contains($k)) { $fails.Add("FAIL $($p[0]) $($p[1]) screen=$($p[2]) state=$($p[3]) field=$($p[4]): missing now (baseline '$($base[$k])')"); continue }
    if ($now[$k] -cne $base[$k]) { $fails.Add("FAIL $($p[0]) $($p[1]) screen=$($p[2]) state=$($p[3]) field=$($p[4]): baseline '$($base[$k])' now '$($now[$k])'") } else { $same++ }
}
foreach ($k in $now.Keys) {
    if ($base.Contains($k)) { continue }
    $p = $k -split '\|'
    $fails.Add("FAIL $($p[0]) $($p[1]) screen=$($p[2]) state=$($p[3]) field=$($p[4]): new now ('$($now[$k])'), not in the baseline")
}
[IO.File]::WriteAllLines($verdictFile, [string[]]@($fails))
Say ''
foreach ($f in $fails | Select-Object -First 60) { Say $f }
if ($fails.Count -gt 60) { Say "... $($fails.Count - 60) more in $verdictFile" }
foreach ($e in $script:errors) { Say "  ERROR $e" }
Say ("mp pages check: {0} fields equal, {1} FAIL, {2} walk errors, {3} frames, {4} s - {5}" -f $same, $fails.Count, $script:errors.Count, $script:shot, $secs, $dir)
Add-Content -LiteralPath $verdictFile ("SUMMARY {0} equal, {1} FAIL, {2} walk errors, {3} s" -f $same, $fails.Count, $script:errors.Count, $secs)
if ($fails.Count -or $script:errors.Count) { Say 'MP PAGES: FAIL'; exit 1 }
Say 'MP PAGES: PASS'
exit 0
