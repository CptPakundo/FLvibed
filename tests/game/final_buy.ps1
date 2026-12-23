# BUY SHIP's direct route against the game's own window (audit 178_ U3; core\game\screens\market_screen.cpp FinalBuyDirect, its May
# final_rules.h). Each case loads SaveC7BP (SaveC701 at rank 10), opens the same ship's final stage and makes the same trade-in moves
# through the game's own window (dealprobe selectheld / selectfinal + BuySellTradeButton), then:
#   window  the classic HUD (hud_style 0): the game's own ContinueButton (uiclick, what the page's Borrowed route did);
#   direct  HUD 2 (hud_style 2): the market page's action `buyship` through the runner (`page act buyship`), single player: Direct.
# Three trade-in states: open (no move), sold (one held item to the dealer), back (two to the dealer, the first taken back: a move
# to the player's side, the state U0 did not run). In each: the credits at net - 1 first (the window hides BUY SHIP; the page must
# refuse, IDS 1584, no shadow, nothing changes), then at the net exactly (both buy). Compared window vs direct: the net before, the
# ship, cash and assets (`worth`), the server's equipment and cargo (`equipment`), the client's list (`dealprobe items`), the server
# requests the purchase sent (events `server ...`, pointers and callers dropped), the Neural Net lines started (FLSubtitles.log).
# A game that exits is recorded with its exit code (the silent-exit sighting at this stage: 90_ / 95_).
# Output research\experience\runs\final_buy\<time>\ (steps.txt, verdict.txt). Exit 1 when anything differs or a step fails.
# Usage (PowerShell tool): tests\game\final_buy.ps1 -Instance <n> [-States open,sold,back]   build\release, no build.
param([string]$Instance = '', [ValidateSet('open', 'sold', 'back')][string[]]$States = @('open', 'sold', 'back'))
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Instance) { throw 'name the game instance: -Instance <n>' }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$dir = New-FLRunDir -Parent (Join-Path $root 'research\experience\runs\final_buy') -Instance $Instance
$steps = Join-Path $dir 'steps.txt'
$verdict = [Collections.Generic.List[string]]::new()
$bad = 0
$subLog = Join-Path (Get-FLInstallDir) 'EXE\FLSubtitles.log'
function DP([string]$verb) { $out = ((Send-FL $verb) | Out-String).TrimEnd(); Add-Content -LiteralPath $steps -Value "> $verb`r`n$out`r`n" -Encoding utf8; $out }
function Note([string]$s) { Add-Content -LiteralPath $steps -Value "# $s" -Encoding utf8 }
function Verdict([bool]$ok, [string]$what) { $l = "{0,-6} {1}" -f $(if ($ok) { 'EQUAL' } else { 'DIFFER' }), $what; $verdict.Add($l); Note $l; if (-not $ok) { $script:bad++ } }
function Frames([int]$n) { $null = Wait-FLFramesPassed $n }
function Num([string]$s, [string]$k) { [int][regex]::Match($s, " $k=(-?\d+)").Groups[1].Value }
function ShipName { [regex]::Match((Send-FL 'uistrip data'), 'ship "([^"]*)" credits').Groups[1].Value }
function Worth { $w = Send-FL 'worth'; "cash=$([regex]::Match($w, 'cash=(\S+)').Groups[1].Value) assets=$([regex]::Match($w, 'assets=(\S+)').Groups[1].Value)" }
function Gear { (@(((Send-FL 'equipment') -split "`n") | Where-Object { $_ -match '^arch=' } | ForEach-Object { ($_ -replace ' id=\d+', '').Trim() }) | Sort-Object) -join '; ' }
function Items { (@([regex]::Matches((Send-FL 'dealprobe items'), 'item id=\d+ (arch=\S+ count=\d+ health=\S+ mounted=\d mission=\d hp=\S*)') | ForEach-Object { $_.Groups[1].Value }) | Sort-Object) -join '; ' }
function Seq { $l = @(Get-FLEventLog 0); if ($l.Count) { [int](($l[-1] -split ' ')[0]) } else { 0 } }
function Requests([int]$after) { (@(Get-FLEventLog $after | ForEach-Object { $m = [regex]::Match("$_", '\bserver (\w+)(.*)$'); if ($m.Success) { ("$($m.Groups[1].Value)$($m.Groups[2].Value)" -replace ' from=\S+', '' -replace ' list=\S+', '').Trim() } })) -join ' / ' }
function SubLines { @(Get-Content -LiteralPath $subLog -ErrorAction SilentlyContinue).Count }
function NewSounds([int]$from) { (@(Get-Content -LiteralPath $subLog -ErrorAction SilentlyContinue | Select-Object -Skip $from | ForEach-Object { $m = [regex]::Match($_, 'sound-start (\S+)'); if ($m.Success) { $m.Groups[1].Value } })) -join ' ' }
$script:proc = $null
function Alive {
    if ($script:proc -and $script:proc.HasExited) {
        $code = $script:proc.ExitCode
        $exits = Join-Path (Get-FLInstallDir) 'EXE\logs\game_exits.log'
        Note "THE GAME EXITED: exit code $code (0x$('{0:X8}' -f $code)); game_exits.log tail: $((Get-Content -LiteralPath $exits -Tail 3 -ErrorAction SilentlyContinue) -join ' | ')"
        throw "the game exited, exit code $code"
    }
}
$derived = @('SaveC7BP.fl')
function Write-DerivedSaves {
    $t = [IO.File]::ReadAllText((Join-Path (Get-FLSaveDir) 'SaveC701.fl'))
    $t = [regex]::Replace($t, '(?m)^rank = \d+', 'rank = 10')
    [IO.File]::WriteAllText((Join-Path (Get-FLSaveDir) 'SaveC7BP.fl'), $t, [Text.Encoding]::ASCII)
}

# The final stage of ship $f (or the first that opens), in hud_style $style; the ship's index.
function Open-Final([int]$style, [int]$want) {
    $null = Load-FLSave 'SaveC7BP.fl'; $null = Wait-FLUntil { (Get-FLMode) -ne 'loading' } 'the save' 60; Frames 60
    $null = DP "set hud_style $style"; Frames 30
    $null = Goto-FLRoom 'ShipDealer'; $null = Wait-FLRoomReady
    $null = Wait-FLUntil { $x = Send-FL 'goto IDS_HOTSPOT_SHIPDEALER'; if ($x -match '^clicked') { $x } } 'the ship dealer hotspot' 15
    $null = Wait-FLUntil { (Send-FL 'visible ShipTraderCancelButton') -match '^visible' } 'the ship dealer window' 30
    Frames 60
    foreach ($f in $(if ($want -ge 0) { @($want) } else { 0..2 })) {
        $null = DP "click ShipTraderShipNameFrame$f"
        $buy = try { Wait-FLUntil { (Send-FL 'visible ShipTraderBuyButton') -match '^visible' } 'the ship''s buy button' 5; $true } catch { $false }
        if ($buy) {
            $null = DP 'click ShipTraderBuyButton'
            $ok = try { $null = Wait-FLUntil { if ((Send-FL 'dealprobe final') -match '^final ') { 1 } } 'the final stage' 15; $true } catch { $false }
            if ($ok) { Frames 60; return $f }
        }
    }
    throw "no ship opened the final stage (hud_style $style)"
}
# One trade-in move through the window's own button: select (verb, id), BuySellTradeButton, until `dealprobe final` changes.
function Trade-Move([string]$verb, [string]$id) {   # (not "Move": PowerShell's alias of Move-Item wins)
    for ($i = 0; $i -lt 3; $i++) {
        $before = DP 'dealprobe final'
        if ((DP "dealprobe $verb $id") -notmatch 'selected row') { return $false }
        Frames 6
        $null = DP 'click BuySellTradeButton'
        try { $null = Wait-FLUntil { if ((Send-FL 'dealprobe final') -ne $before) { 1 } } 'the move' 3; Frames 20; return $true } catch { Note "move $verb $id took no effect, try $($i + 2)" }
    }
    $false
}
function HeldIds { @([regex]::Matches((DP 'dealprobe state'), 'item id=(\d+) arch=\S+ count=\d+ health=\S+ mounted=\d ') | ForEach-Object { $_.Groups[1].Value }) }
# The state's moves; the ids moved, for the other route to repeat them.
function Make-State([string]$state, [string[]]$plan) {
    if ($state -eq 'open') { return @() }
    $done = @()
    $ids = if ($plan) { $plan } else { HeldIds }
    $need = if ($state -eq 'sold') { 1 } else { 2 }
    foreach ($id in $ids) { if ($done.Count -ge $need) { break }; if (Trade-Move 'selectheld' $id) { $done += $id } }
    if ($done.Count -lt $need) { throw "state ${state}: only $($done.Count) of $need items moved to the dealer" }
    if ($state -eq 'back' -and -not (Trade-Move 'selectfinal' $done[0])) { throw "state back: item $($done[0]) not taken back" }
    $done
}
function Set-Cash([int]$to) {
    $c = Num (DP 'dealprobe final') 'cash'
    if ($c -ne $to) { $null = DP "cash $($to - $c)"; $null = Wait-FLUntil { if ((Send-FL 'dealprobe final') -match " cash=$to ") { 1 } } "the credits at $to" 10 }
    Frames 30
}

# One case: the state on one route; returns what the purchase left.
function Run-Case([string]$route, [string]$state, [int]$ship, [string[]]$plan) {
    Note "---- $route / $state"
    $style = if ($route -eq 'window') { 0 } else { 2 }
    $f = Open-Final $style $ship; Alive
    $moved = Make-State $state $plan
    $fin = DP 'dealprobe final'
    $net = Num $fin 'net'
    $o = [ordered]@{ ship = $f; moved = $moved; net = $net; v = "price=$(Num $fin 'price\(\+0x9F8\)') tradein=$(Num $fin 'tradein\(\+0x9FC\)') V(dealer)=$(Num $fin 'V\(dealer\)') V(player)=$(Num $fin 'V\(player\)') net=$net" }
    $ship0 = ShipName; $w0 = Worth
    # one below the net: the window hides BUY SHIP; the page refuses, nothing changes
    Set-Cash ($net - 1)
    $o.hiddenBelow = -not ((Send-FL 'visible ContinueButton') -match '^visible')
    if ($route -eq 'direct') {
        $a = DP 'page act buyship'
        $o.refused = $a -match 'result=4 reason=1584 ' -and $a -notmatch 'new shadow'
        $o.state = DP 'page'
    } else {
        $null = DP 'click ContinueButton'
        $o.refused = $true
    }
    Frames 60; Alive
    $o.unchanged = (ShipName) -eq $ship0 -and (Num (DP 'dealprobe final') 'cash') -eq ($net - 1)
    # at the net: both buy
    Set-Cash $net
    $o.shownAt = (Send-FL 'visible ContinueButton') -match '^visible'
    $seq = Seq; $sub = SubLines
    if ($route -eq 'direct') { $a = DP 'page act buyship'; $o.direct = $a -match 'result=0 reason=0 route=1 ' -and $a -notmatch 'new shadow' } else { $null = DP 'click ContinueButton' }
    $bought = try { $null = Wait-FLUntil { if ((ShipName) -ne $ship0) { 1 } } 'the new ship' 15; $true } catch { $false }
    Alive
    $null = Wait-FLUntil { if ((Send-FL 'dealprobe final') -notmatch '^final ') { 1 } } 'the final stage gone' 15
    Frames 90; Alive
    $o.bought = $bought; $o.newShip = ShipName; $o.worth = Worth; $o.gear = Gear; $o.items = Items
    $o.requests = Requests $seq; $o.sounds = NewSounds $sub
    if ($route -eq 'direct') { $o.shadows = [regex]::Match((DP 'page'), 'shadows=(\d+)').Groups[1].Value }
    Note ("result: " + (($o.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" }) -join ' | '))
    $o
}

try {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    Set-FLInstanceDisplay $Instance 'borderless' '1280, 800'
    Write-DerivedSaves
    & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save 'SaveC701.fl' | Select-Object -Last 1
    $null = Wait-FLUntil { (Get-FLMode) -eq 'docked' } 'docked at Manhattan' 90
    $script:proc = Get-FLGameProcess | Select-Object -First 1
    $null = Send-FL 'fpscap 60'
    $ship = -1
    foreach ($s in $States) {
        try {
            $w = Run-Case 'window' $s $ship @()
            $ship = $w.ship
            $d = Run-Case 'direct' $s $ship $w.moved
            Verdict ($w.v -eq $d.v) "${s}: the deal before the purchase: window $($w.v) / direct $($d.v)"
            Verdict ($w.hiddenBelow -and $d.hiddenBelow -and $d.refused -and $w.unchanged -and $d.unchanged) "${s}: at net - 1 the window hides BUY SHIP (window $($w.hiddenBelow), direct game $($d.hiddenBelow)), the page refuses (IDS 1584, no shadow: $($d.refused)), nothing changes (window $($w.unchanged), direct $($d.unchanged))"
            Verdict ($w.shownAt -and $d.shownAt -and $d.direct -and $w.bought -and $d.bought) "${s}: at the net BUY SHIP stands (window $($w.shownAt), direct $($d.shownAt)), the page went Direct ($($d.direct)), both bought (window $($w.bought), direct $($d.bought))"
            foreach ($k in 'newShip', 'worth', 'gear', 'items', 'requests', 'sounds') { Verdict ($w[$k] -eq $d[$k]) "${s}: $k window [$($w[$k])] direct [$($d[$k])]" }
            Verdict ($d.shadows -eq '0') "${s}: page shadows after the direct case: $($d.shadows)"
        } catch { Verdict $false "$s : the step failed: $($_.Exception.Message)"; if ($script:proc -and $script:proc.HasExited) { break } }
    }
} finally {
    if ($script:proc -and $script:proc.HasExited) { Note "the game had exited: exit code $($script:proc.ExitCode)" }
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    foreach ($f in $derived) { $p = Join-Path (Get-FLSaveDir) $f; if (Test-Path -LiteralPath $p) { [IO.File]::Delete($p) } }
    $verdict | Set-Content -LiteralPath (Join-Path $dir 'verdict.txt') -Encoding utf8
    "final_buy: $(if ($bad) { "$bad DIFFER" } else { 'all EQUAL' }) - $dir"
    $verdict
}
exit $(if ($bad) { 1 } else { 0 })
