# The dealers probe's second part (audit 178_ U0; the verb `dealprobe`, core\game\dealers_probe.cpp): the direct route of three window actions
# compared with the game's own window, in the classic HUD (hud_style 0: the game's windows themselves, nothing of HUD 2 over them).
#   A mount / unmount guns docked, three ship / gun cases ($mountCases: SaveC701's ge_fighter, SaveC7M6's bh_elite twice, mixed hardpoint
#     classes): the window's InvMount (winmount) vs the direct ModifyItem (unmount, mount), the client list and the server's list
#     (`equipment`) after each; the game's hardpoint rule on the data vs the window's own 0x585F20 (`hp`).
#   B jettison 1 of N in space (SaveC706): the INVENTORY window's JettisonButton + JettisonAcceptButton (the panel's own count) vs the
#     direct slot-14 call with that count: the hold, the loot in the contacts, the NeuroNet line (EXE\FLSubtitles.log's sound start).
#   C the final stage (SaveC7BP = SaveC701 at rank 10): the window's "may" sum vs its ContinueButton at the opening, after a trade-in move,
#     with the credits at the net and one below.
# Output research\experience\runs\dealers_probe\<time>\ (steps.txt every verb and answer, verdict.txt). Exit 1 when a comparison differs or a step fails.
# Usage (PowerShell tool): tests\game\dealers_probe.ps1 -Instance <n> [-Parts mount,jettison,final]   build\release, no build.
param([string]$Instance = '', [ValidateSet('mount', 'jettison', 'final')][string[]]$Parts = @('mount', 'jettison', 'final'))
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Instance) { throw 'name the game instance: -Instance <n>' }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$dir = New-FLRunDir -Parent (Join-Path $root 'research\experience\runs\dealers_probe') -Instance $Instance
$steps = Join-Path $dir 'steps.txt'
$verdict = [Collections.Generic.List[string]]::new()
$bad = 0
function DP([string]$verb) { $out = ((Send-FL $verb) | Out-String).TrimEnd(); Add-Content -LiteralPath $steps -Value "> $verb`r`n$out`r`n" -Encoding utf8; $out }
function Note([string]$s) { Add-Content -LiteralPath $steps -Value "# $s" -Encoding utf8 }
function Verdict([bool]$ok, [string]$what) { $l = "{0,-6} {1}" -f $(if ($ok) { 'EQUAL' } else { 'DIFFER' }), $what; $verdict.Add($l); Note $l; if (-not $ok) { $script:bad++ } }
function Frames([int]$n) { $null = Wait-FLFramesPassed $n }
# The client list's items as "arch hp mounted count health" lines, sorted (ids differ between loads)
function Items([string]$state) { @([regex]::Matches($state, 'item id=\d+ arch=(\S+) count=(\d+) health=(\S+) mounted=(\d) mission=\d hp=(\S*)') | ForEach-Object { "$($_.Groups[1]) $($_.Groups[5]) m$($_.Groups[4]) x$($_.Groups[2]) h$($_.Groups[3])" } | Sort-Object) -join '; ' }
function ServerItems { ((Send-FL 'equipment') | Out-String) -replace 'id=\d+ ', '' -split "`r?`n" | Where-Object { $_ -match 'arch=' } | ForEach-Object { $_.Trim() } | Sort-Object | Join-String -Separator '; ' }
function ItemId([string]$state, [string]$arch, [string]$hp) { [regex]::Match($state, "item id=(\d+) arch=$arch count=\d+ health=\S+ mounted=\d mission=\d hp=$([regex]::Escape($hp))\b").Groups[1].Value }
function Load([string]$save) { $null = Load-FLSave $save; $null = Wait-FLUntil { (Get-FLMode) -ne 'loading' } "the save $save" 60; Frames 60; $null = Send-FL 'set hud_style 0' }

# The derived fixtures, written before the game starts (the load screen lists only the saves there at its start) and deleted at the end:
# SaveC7BP = SaveC701 at rank 10 (the ship dealer sells, as base_pages.ps1's); SaveC7M6 = SaveC706 (bh_elite: HpWeapon01-04 class 6,
# 05 / 06 class 5) docked at Manhattan (its pos / rotate lines replaced by SaveC701's base line).
$derived = @('SaveC7BP.fl', 'SaveC7M6.fl')
function Write-DerivedSaves {
    $t = [IO.File]::ReadAllText((Join-Path (Get-FLSaveDir) 'SaveC701.fl'))
    $t = [regex]::Replace($t, '(?m)^rank = \d+', 'rank = 10')
    [IO.File]::WriteAllText((Join-Path (Get-FLSaveDir) 'SaveC7BP.fl'), $t, [Text.Encoding]::ASCII)
    $t = [IO.File]::ReadAllText((Join-Path (Get-FLSaveDir) 'SaveC706.fl'))
    $t = [regex]::Replace($t, '(?m)^pos = [^\r\n]*\r?\n', '')
    $t = [regex]::Replace($t, '(?m)^rotate = [^\r\n]*', 'base = Li01_01_Base')
    [IO.File]::WriteAllText((Join-Path (Get-FLSaveDir) 'SaveC7M6.fl'), $t, [Text.Encoding]::ASCII)
}
# an item's line in the client list: waited for after each action (the state it must reach, not a time)
function Wait-Item([string]$id, [string]$mounted) {
    $null = Wait-FLUntil { if ((Send-FL 'dealprobe items') -match "item id=$id arch=\S+ count=\d+ health=\S+ mounted=$mounted ") { 1 } } "item $id mounted=$mounted" 10
    Frames 10 # (the server's copy: its list is read after the client's changed)
}
function MountedOn([string]$state, [string]$hp) { [regex]::Match($state, "item id=(\d+) arch=(\S+) count=\d+ health=\S+ mounted=1 mission=\d hp=$([regex]::Escape($hp))\s").Groups }
function Open-Equip {
    $null = Goto-FLRoom 'Equipment'; $null = Wait-FLRoomReady
    $null = Wait-FLUntil { $x = Send-FL 'goto IDS_HOTSPOT_EQUIPMENTDEALER'; if ($x -match '^clicked') { $x } } 'the equipment dealer hotspot' 15
    $null = Wait-FLUntil { if ((Send-FL 'dealprobe state') -match 'window equip\s*$') { 1 } } 'the equipment dealer window' 30
    Frames 60
}
# (the next save load closes the window anyway: a close that does not come is noted, not a failure)
function Close-Window { $null = Send-FL 'click DealerCloseButton'; try { $null = Wait-FLUntil { if ((Send-FL 'dealprobe state') -match 'window none\s*$') { 1 } } 'the window closed' 10 } catch { Note 'the window did not close by DealerCloseButton' } }

# Three ship / gun cases. `off`: the hardpoints whose guns are unmounted, in order; the first one's gun is then mounted back, so the
# game picks among the free hardpoints that take it (0x585F20): the case names what that pick tests.
$mountCases = @(
    @{ save = 'SaveC701.fl'; off = @('HpWeapon01'); what = 'ge_fighter (01 / 02 class 2, 03 class 3): free 01 and 03, a lower class before a higher' },
    @{ save = 'SaveC7M6.fl'; off = @('HpWeapon05', 'HpWeapon01'); what = 'bh_elite (01-04 class 6, 05 / 06 class 5): free 01 and 05, the class-5 one first' },
    @{ save = 'SaveC7M6.fl'; off = @('HpWeapon03', 'HpWeapon02'); what = 'bh_elite: free 02 and 03 of one class, the name decides' }
)
function Part-Mount {
    foreach ($c in $mountCases) {
        Note "---- A mount / unmount ($($c.save)): $($c.what)"
        # the window's route: InvMount on the open equipment dealer, each hardpoint's gun off, then the first one's back on
        Load $c.save
        Open-Equip
        $s0 = DP 'dealprobe state'
        $guns = @(foreach ($hp in $c.off) { $g = MountedOn $s0 $hp; if (-not $g[1].Success) { Verdict $false "mount ($($c.save)): no gun on $hp"; return }; @{ id = $g[1].Value; arch = $g[2].Value; hp = $hp } })
        Note "guns: $(($guns | ForEach-Object { "$($_.hp) id $($_.id) arch $($_.arch)" }) -join ', ')"
        foreach ($g in $guns) { $null = DP "dealprobe winmount $($g.id)"; Wait-Item $g.id 0 }
        $wU = DP 'dealprobe state'; $wUs = ServerItems
        $h = DP "dealprobe hp $($guns[0].id)"
        Verdict ($h -match ' EQUAL$') "mount ($($c.save)): the hardpoint a mount takes, the game's rule on the data vs the window's 0x585F20 ($h)"
        $null = DP "dealprobe winmount $($guns[0].id)"; Wait-Item $guns[0].id 1
        $wM = DP 'dealprobe state'; $wMs = ServerItems
        Close-Window
        # the direct route: the same, by ModifyItem with no window
        Load $c.save
        $d0 = DP 'dealprobe state'
        $ids = @(foreach ($g in $guns) { ItemId $d0 $g.arch $g.hp })
        foreach ($id in $ids) { $null = DP "dealprobe unmount $id"; Wait-Item $id 0 }
        $dU = DP 'dealprobe state'; $dUs = ServerItems
        $null = DP "dealprobe mount $($ids[0])"; Wait-Item $ids[0] 1
        $dM = DP 'dealprobe state'; $dMs = ServerItems
        Verdict ((Items $wU) -eq (Items $dU)) "unmount ($($c.save)): the client list, window vs direct`r`n   window: $(Items $wU)`r`n   direct: $(Items $dU)"
        Verdict ($wUs -eq $dUs) "unmount ($($c.save)): the server's list, window vs direct`r`n   window: $wUs`r`n   direct: $dUs"
        Verdict ((Items $wM) -eq (Items $dM)) "mount ($($c.save)): the client list, window vs direct`r`n   window: $(Items $wM)`r`n   direct: $(Items $dM)"
        Verdict ($wMs -eq $dMs) "mount ($($c.save)): the server's list, window vs direct`r`n   window: $wMs`r`n   direct: $dMs"
        # a copy that only updates when the window opens: after a direct unmount, open the window and compare the list and its own answer
        $null = DP "dealprobe unmount $($ids[0])"; Wait-Item $ids[0] 0
        $dU2 = DP 'dealprobe state'
        Open-Equip
        $o = DP 'dealprobe state'
        Verdict ((Items $dU2) -eq (Items $o)) "unmount ($($c.save)): the list before the window opened = the list with it open"
        $h2 = DP "dealprobe hp $($ids[0])"
        Verdict ($h2 -match ' EQUAL$') "unmount then window ($($c.save)): the window's free hardpoint = the game's rule on the data ($h2)"
        Close-Window
    }
}

function Part-Jettison {
    Note '---- B jettison 1 of N (SaveC706)'
    Load 'SaveC706.fl'
    $null = Wait-FLUntil { (Get-FLMode) -eq 'space' } 'in space' 60
    $s0 = DP 'dealprobe items'
    $m = [regex]::Matches($s0, 'item id=(\d+) arch=(\S+) count=(\d+) health=\S+ mounted=0 mission=0 hp=(\S*)') | Where-Object { [int]$_.Groups[3].Value -ge 2 } | Select-Object -First 1
    if (-not $m) { Verdict $false 'jettison: no unmounted stack of 2 or more on SaveC706'; return }
    $arch = $m.Groups[2].Value; $n0 = [int]$m.Groups[3].Value
    Note "stack: arch $arch x$n0 (id $($m.Groups[1].Value))"
    $results = @{}
    $count = 0
    # the NeuroNet line: the subtitles' trace of the line's sound start (EXE\FLSubtitles.log "sound-start cargo_jettisoned (nnvoice)")
    $subLog = Join-Path (Get-FLInstallDir) 'EXE\FLSubtitles.log'
    function NNLines { @(Select-String -LiteralPath $subLog -Pattern 'sound-start cargo_jettisoned ' -SimpleMatch -ErrorAction SilentlyContinue).Count }
    function Loot { @((Send-FL 'contacts all') -split "`r?`n" | Where-Object { $_ -match '(?i)loot' }).Count }
    foreach ($route in 'window', 'direct') {
        if ($route -eq 'direct') { Load 'SaveC706.fl'; $null = Wait-FLUntil { (Get-FLMode) -eq 'space' } 'in space' 60 }
        $s = DP 'dealprobe items'
        $id = [regex]::Match($s, "item id=(\d+) arch=$arch count=$n0 ").Groups[1].Value
        $loot0 = Loot; $nn0 = NNLines
        if ($route -eq 'window') {
            # (in space the game may drop the first command after a load: sent once more when the window did not come, as base_pages does)
            $null = Send-FL 'tap USER_INVENTORY'
            $came = try { $null = Wait-FLUntil { (Send-FL 'visible NN_Inventory') -match '^visible' } 'the inventory window' 4; $true } catch { $false }
            if (-not $came) { Note 'the game dropped the inventory command: sent again'; $null = Send-FL 'tap USER_INVENTORY'; $null = Wait-FLUntil { (Send-FL 'visible NN_Inventory') -match '^visible' } 'the inventory window' 10 }
            # the window's own filter and row (invselect), then the row's own click: the selection alone does not stand the game's
            # JettisonButton up, the click does (17 Nov 2026); the button is waited for, not a time
            $sel = DP "dealprobe invselect $id"
            $view = [regex]::Match($sel, ' view=(ItemView0\d)').Groups[1].Value
            if (-not $view) { throw "the row is not on the window's page ($sel)" }
            $null = DP "click $view"
            $null = Wait-FLUntil { (Send-FL 'visible JettisonButton') -match '^visible' } 'the game''s jettison button' 10
            $null = DP 'click JettisonButton'
            $null = Wait-FLUntil { (Send-FL 'visible JettisonAcceptButton') -match '^visible' } 'the jettison panel' 10
            $c = DP 'dealprobe invcount'
            $count = [int][regex]::Match($c, 'count\(\+0x93C\)=(\d+)').Groups[1].Value
            Note "the panel's count at its opening: $count (of $n0)"
            $null = DP 'click JettisonAcceptButton'
            $null = Wait-FLUntil { (Send-FL 'visible JettisonAcceptButton') -notmatch '^visible' } 'the panel closed by its accept' 10
            $null = Send-FL 'tap USER_INVENTORY'
            $null = Wait-FLUntil { (Send-FL 'visible JettisonButton') -notmatch '^visible' } 'the inventory closed' 15
        } else { $null = DP "dealprobe jettison $id $count" }
        # the server takes the units out once the world runs: waited for on the list, then the loot and the line
        $n1 = try { Wait-FLUntil { $v = [regex]::Match((Send-FL 'dealprobe items'), "item id=$id arch=$arch count=(\d+) ").Groups[1].Value; if ($v -ne "$n0") { if ($v) { $v } else { 'gone' } } } 'the stack changed' 15 } catch { "$n0 (unchanged)" }
        $loot1 = try { Wait-FLUntil { $l = Loot; if ($l -gt $loot0) { $l } } 'the loot in the contacts' 10 } catch { Loot }
        $nn1 = try { Wait-FLUntil { $k = NNLines; if ($k -gt $nn0) { $k } } 'the NeuroNet line' 10 } catch { NNLines }
        $null = DP 'dealprobe items'
        $results[$route] = "count $n0 -> $n1, loot contacts +$($loot1 - $loot0), NN line cargo_jettisoned +$($nn1 - $nn0)"
        Note "$route : $($results[$route])"
    }
    Note "the window jettisoned the panel's own count ($count); the direct route sent the same"
    Verdict ($results.window -eq $results.direct) "jettison: window vs direct`r`n   window: $($results.window)`r`n   direct: $($results.direct)"
}

function Part-Final {
    Note '---- C the final stage (SaveC7BP: SaveC701 at rank 10)'
    Load 'SaveC7BP.fl'
    $null = Goto-FLRoom 'ShipDealer'; $null = Wait-FLRoomReady
    $null = Wait-FLUntil { $x = Send-FL 'goto IDS_HOTSPOT_SHIPDEALER'; if ($x -match '^clicked') { $x } } 'the ship dealer hotspot' 15
    $null = Wait-FLUntil { (Send-FL 'visible ShipTraderCancelButton') -match '^visible' } 'the ship dealer window' 30
    Frames 60
    $opened = $false
    foreach ($f in 0..2) {
        $null = DP "click ShipTraderShipNameFrame$f"
        $buy = try { Wait-FLUntil { (Send-FL 'visible ShipTraderBuyButton') -match '^visible' } 'the ship''s buy button' 5; $true } catch { $false }
        if ($buy) {
            $null = DP 'click ShipTraderBuyButton'
            $opened = try { $null = Wait-FLUntil { if ((Send-FL 'dealprobe final') -match '^final ') { 1 } } 'the final stage' 15; $true } catch { $false }
            if ($opened) { Note "ship $f bought into the final stage"; break }
        }
    }
    if (-not $opened) { Verdict $false 'final: no ship opened the final stage'; return }
    Frames 60
    $a = DP 'dealprobe final'
    Verdict ($a -match '-> EQUAL') "final at the opening: $a"
    # a trade-in move: the player's first row that the dealer takes, through the window's own button
    $st = DP 'dealprobe window'
    $moved = $false
    # (any held item: the final stage's player side lists the mounted equipment too; run 20261117_082357 found neither unmounted stack in its rows)
    foreach ($m in [regex]::Matches((DP 'dealprobe state'), 'item id=(\d+) arch=\S+ count=\d+ health=\S+ mounted=\d ')) {
        if ((DP "dealprobe selectheld $($m.Groups[1])") -match 'selected row') {
            Frames 10
            $before = DP 'dealprobe final'
            $null = DP 'click BuySellTradeButton'; Frames 30
            $after = DP 'dealprobe final'
            if ($after -ne $before) { $moved = $true; break }
        }
    }
    Note "trade-in move: $(if ($moved) { 'done' } else { 'none took effect' })"
    $b = DP 'dealprobe final'
    Verdict ($b -match '-> EQUAL') "final after a trade-in move ($(if ($moved) { 'moved' } else { 'none' })): $b"
    # the credits at the net (equal passes), then one below
    foreach ($delta in 0, -1) {
        $f = DP 'dealprobe final'
        $net = [int][regex]::Match($f, ' net=(-?\d+)').Groups[1].Value; $cash = [int][regex]::Match($f, ' cash=(-?\d+)').Groups[1].Value
        $null = DP "cash $($net + $delta - $cash)"
        $null = Wait-FLUntil { if ((Send-FL 'dealprobe final') -match " cash=$($net + $delta) ") { 1 } } 'the credits arrived' 10
        Frames 30
        $c = DP 'dealprobe final'
        Verdict ($c -match '-> EQUAL') "final with credits = net $(if ($delta) { $delta } else { '' }): $c"
    }
}

try {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    Set-FLInstanceDisplay $Instance 'borderless' '1280, 800'
    Write-DerivedSaves
    & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save 'SaveC701.fl' | Select-Object -Last 1
    $null = Wait-FLUntil { (Get-FLMode) -eq 'docked' } 'docked at Manhattan' 90
    $null = Send-FL 'fpscap 60'
    $null = Send-FL 'set hud_style 0'
    foreach ($p in $Parts) {
        try { & "Part-$($p.Substring(0,1).ToUpper())$($p.Substring(1))" } catch { Verdict $false "$p : the step failed: $($_.Exception.Message)" }
    }
} finally {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    foreach ($f in $derived) { $p = Join-Path (Get-FLSaveDir) $f; if (Test-Path -LiteralPath $p) { [IO.File]::Delete($p) } }
    $verdict | Set-Content -LiteralPath (Join-Path $dir 'verdict.txt') -Encoding utf8
    "dealers_probe: $(if ($bad) { "$bad DIFFER" } else { 'all EQUAL' }) - $dir"
    $verdict
}
exit $(if ($bad) { 1 } else { 0 })
