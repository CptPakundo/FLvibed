# The press drive into a held engine (the bench takeover's gap list unit 11, docs\design\bench_takeover_gaps.md): the chosen install's own
# Freelancer.exe with FLvibed's shipped DLL, hidden and silent (core\host\engine.cpp), loads a docked save and, held, is stepped frame by
# frame while the virtual pad presses or pushes a stick into the game's own window or HUD 2's page; the page's or window's state is read
# after the step (the game's logic 1:1: nothing of it is the bench's). The rows of the game nets it stands for, each judged on stepped
# frames, never on the wall clock:
#   rscard  state_fixes.ps1 rscard (hud_style 2): the D-pad walks HUD 2's equipment page to an item whose card overflows (`basepage card`),
#           RS held down 30 frames moves the card's text on, RS up 60 frames brings it back
#   rs      state_fixes.ps1 rs (hud_style 0, the game's own dealer window): RS down moves the list's bar (Inventory_Scroll), RS up brings it
#           back at least half of the way
#   dealer  dealer_focus.ps1 (hud_style 0, Save1148): the D-pad walk over the player's side stops on no mount box, reaches the rows and the
#           transfer panel, unmounts nothing; Up from the first row lands on no mount box; on a row with a box the prompt says MOUNT and LS
#           mounts or unmounts one item
#   news, log, gap, final, jettison, icons   pad_page_moves.ps1's rows (HUD 2): RS steps the news list; RS and the held D-pad move the
#           journal's bar; B in the gap between two NeuroNet pages closes it; B at the final stage steps back, again closes; the jettison
#           panel's quantity on RT / LT / D-pad / Y, B cancels with the hold unchanged; the row icons' send lag over a walk
#   stickc, sticke, single   ship_buy_pad.ps1's stick section (hud_style 0, the game's own windows; steps 14-20 of
#           tests\manual\ship_buy_pad_game.md) at the commodity (c) and equipment (e) dealers: 18 RS with the focused list fitting and the
#           other overflowing moves neither; with both overflowing (the written saves research\saves\fixtures\ship_buy_pad_<c|e>.fl, their
#           stamp checked as ship_buy_pad.ps1 Fix-Stamp: a stale one is "cannot judge", never bought here) RS moves only the list under the
#           focus (14 the dealer's, 15 the player's after LB, its row selected again), under the left stick's cursor (16), or the list last
#           focused while a filter or BUY / SELL holds the focus (17); 19 an overflowing description's text first, then the list (N/A when no
#           row's description overflows, listed, no exit code). single: step 20, RS moves the one bar of the inventory, the job board, the
#           log, help and status
#   repair, ships   base_pages.ps1 Walk-Repair, Walk-Ships, the pad form (HUD 2) on SaveC701 at rank 10 with four items damaged (written
#           here as base_pages.ps1 Write-DerivedSave writes it, every edit counted: one missing is "cannot judge"). repair: the page lists
#           the damaged items at their health, all ticked, its total their sum; the D-pad walks each row once, stops at the last, walks
#           back; A unticks the row under the focus (the total less its price, the prompt A SELECT) and ticks it again; X ticks none (total 0,
#           no Y REPAIR) and all again; Y asks, A repairs (the game charges the page's total, the page lists nothing). ships: the D-pad walks
#           every offer and stops at the last; D-pad right takes the card, RS turns the ship, RT zooms, D-pad left the list again; on the
#           first offer this player can buy A opens the final stage on BUY SHIP and buys nothing (A there asks, B buys nothing);
#           D-pad left / right walk its three stops (the new ship, BUY SHIP, the dealer) held at the ends; X steps the five filters round;
#           on the weapons filter A sells the new ship's first row, on the dealer's first row takes it back
#           (B back from the final stage: row final; the purchase itself, a spend, stays base_pages')
#   The rule rows (plan_050 unit 17: the game nets that judge game rules, not drawing; never in the default rows; `flbench rules` runs them,
#   the table tools\bench\rule_rows.tsv). Each takes the net's own readings and thresholds (cited per check), its waits counted in stepped
#   frames at fixeddt 60 (the net's seconds x 60: the controller's dt is fixeddt's, modules\controller\src\host\main.cpp:373-389):
#   owner     input_owner.ps1 (SaveC702): its lines (the pad's holds under the autopilot, the hand-backs, a posted K, the options page's and
#             the enabled gates), judged as the net judges them, equal to a fixed reference: the net's run p11e's 17 lines, held in Row-Owner
#   strafe    strafe_release.ps1 (SaveC702, pad_preset 1): RS left / up / down slides the ship (top > 5 m/s), 2.5 s after the release < 2 m/s
#   throttle  throttle_after_launch.ps1 (SaveC701 launched): the throttle reads > 0.99 straight after the launch, a short USER_INC_THROTTLE
#             keeps the speed above 90 % over 2 s
#   finalbuy  final_buy.ps1 (SaveC7BP, states open / sold / back): BUY SHIP through the game's own window (hud_style 0) against HUD 2's
#             direct route (hud_style 2): the deal, net - 1 refused, the purchase at the net, ship / worth / gear / items / server
#             requests / Neural Net lines equal (the game's sums: the purchase itself is the game's)
#   dockfar   dock_far.ps1 (SaveC701 launched): the autopilot's dock to the nearest dockable base past the game's dock range goes on and
#             docks within 260 s of game time (no base past the range: cannot judge, as the net's "nothing to judge")
#   targets   target_keys.ps1 row hud2 (SaveC702, hud_style 2, a pirate fighter spawned): the pad's RS click finds a target, the game's
#             NEXT_ENEMY / NEXT_TARGET / PREV_TARGET keys step through distinct objects, no new FATAL (its rows kbm and classic deploy
#             other module sets: one deploy a drive, not carried)
#   apwindow  ap_under_window.ps1's row matrix (SaveC702; not its -Fight): a goto off the nose under each window (page, map, inventory,
#             story, stats, turret): the clock moves, the mode stays, the ship turns and moves, the cursor stays, the pad's stick does not
#             hand back, still flying after the close; none, the control: the stick hands back. Passing since 18 Dec (tools\bench\rule_rows.tsv
#             ap_under_window: its two causes, the world pause's settle and the point goto's steer, fixed)
#   market    base_pages.ps1 Walk-Commodity / Walk-Equipment, the pad form (SaveC701, hud_style 2): a good bought one unit (a tap spends
#             nothing: it asks, A buys) and sold back, a gun unmounted and mounted, a gun bought and sold back, one unit of an old stack sold;
#             every worth / gear / pick reading equal to the net's baseline field (held by its $BaselineSha256; not at that size: cannot judge)
#   dealprobe dealers_probe.ps1 (hud_style 0): mount / unmount by the window against the direct route (three ship / gun cases, SaveC7M6
#             written as the net writes it), the final stage's sum against its BUY SHIP, a jettison by the window against the direct one
#   shipbuy   ship_buy_pad.ps1 section buy, steps 1, 3, 4, 9 (hud_style 0, its rank-4 copy): A held on the first stage opens the final
#             stage and buys nothing, A 0.3 s or two taps on BUY SHIP buy nothing, a hold buys at credits - price + trade-in (its other
#             steps, sections hold / kinds / kbm: not carried)
#   apgroups  ap_groups.ps1 (SaveC702, weapon_groups 2, the autopilot on): LT holds group 2 and not the afterburner, RT group 1 (debug
#             `owners`), after `ap stop` LT still group 2; weapon_groups put back to the copy's value after (its padhud / hud2 glyph
#             lines are printed by the net, never judged)
#   sfpause, sfrear, sfload   state_fixes.ps1's rows pause, rear, load (SaveC702 in flight, each from its own load): the game clock
#             stands under USER_PAUSE over 72 frames and moves again over 30; RS held is the rear view and a goto 40 km to the side
#             turns the ship over 45 degrees through it; a load (SaveC705) stops the objective mode and the running mode, nothing
#             flies after 200 frames, the log's session line names the save
#   lane      mod_rows.ps1 -Case lane (SaveC701 launched): the autopilot docks with the nearest Trade_Lane_Ring of Li01.ini (its id the
#             nickname's hash), enters the lane (`pilot` lane=1) and leaves it in flight within 150 s of game time
#   ptlatch, ptrs, ptfilter   pad_toggles.ps1's rows (holds_as_toggles 1; SaveC702 in flight, docked on SaveC701): boost and rear (LS
#             latches the afterburner, the latch goes with the thrust energy, one press starts it again, the next stops it; RS held
#             latches the rear view, turret view on and off ends it and the latch, one hold starts it again); rs (the pad's RS click
#             finds a target among 3 spawned pirates); inventory, inventory0, docked, docked0 (HUD 2's D-pad / the classic window's X
#             step every filter of the game's and come round, D-pad left steps back, FILTER on the prompt bar, a reopened window's
#             first press moves it; docked: 4 of 5 presses reach distinct filters); settings put back to the copy's values after
#   godmode   godmode_damage.ps1 (first in the order: its phase M needs the world at its main menu before any load, else cannot judge):
#             M `godmode off` / `on` sent in the menu, the server holding each 10 frames later; A SaveC702 loaded under it, 4 pirates
#             at 300 m hit the player, no loss; B off while flying: a loss under fire; C on again: no fall under further hits
#   nnpause   nn_pages.ps1's world-pause rule (:251-252, 556): LOG, INVENTORY, STATUS and INFO opened by the game's commands in space
#             (SaveC702: `nnpage` paused=1) and docked (SaveC701: paused=0), each closed with B (paused=0, the strip gone, the mode back)
#   invfloor  invincible_floor.ps1 (research\saves\bc46-all-missions\Save44a6.fl, M04's station attack, godmode on): the cruisers read
#             1,1,0.400 floor 0.600, Juni 0.100; the autopilot fights from begin_attacking up to 300 s of game time sampled every
#             second: no cruiser's hull under its floor while invincible, none picked again once at it (no cruiser at its floor:
#             cannot judge, where the net prints NOT REACHED)
#   launch    launch_check.ps1's checks read from the copy's own start (its FLController.log): no Freelancer.exe symbol unresolved, the
#             logic started, a plugin list naming no folder, no crash block written since the copy's process started
#   pagecursor  HUD 2's docked pages (no net's: OW 2251, 2268; SaveC701): on the bar, the news, the job board, STATUS, the LOG and the
#             equipment dealer the left stick shows and moves the pad's cursor and walks no row, the D-pad hides it and walks; LB / RB do
#             nothing on the news and the job board; the news picture opens and shuts by the right stick's press; A with the cursor takes
#             the row it points at, after the D-pad the row in hand; only where a hardpoint is being chosen does the stick walk; RB again in the slide counts;
#             STATUS in flight (SaveC702) takes the same presses with the pointer resting on it, B closes it
#   bannerwait  the objective asked for under STATUS docked (Save3a48): queued, its banner up only after the page (a dev build's `peek`)
#   deathlog  the LOG page after a death in flight (SaveC702) given back by the pages' switch: the game's own window opens in its place
#   hudgone   the game's flight HUD, a mod's art and changes with it, out of sight while HUD 2 stands (SaveC702; run on a world of each install:
#             hde08, vanilla11, frontierspace): every root HUD 2 hides is hidden, no unknown one is shown but a mod's own window
#   modwin    a window another mod made (OW 1336, 1339; a world started with testmod=1): known by its maker, gone from the list of the shown
#             when it closes; the parts under its pieces dim and the press on one is its own where HUD 2 has a button too; between them and
#             after it HUD 2's. Then over INVENTORY in flight, the pause menu and INVENTORY docked (SaveC701): each button's press its own, our
#             frame cut away over every piece, ours whole again after it, and Esc or B closes ours
#   modalert  an alert another mod put beside the game's own (OW 1243; testmod=1 too): in HUD 2 with its own picture, through a blink's dark time
#   Each row's result is a line of <Out>\rows.tsv (row, pass / fail / cannot, checks, why).
#   hollow  the drive's own fail-closed test, never in the default rows: a row that judges nothing (it must fail). -ProveFailClosed runs
#           this script twice on the instance, each child judged by its exit code and its run.log lines: rows sticke with -FixDir naming
#           written saves whose stamp no install has (exit 6, the written save never loaded), then rows hollow (exit 1)
# Every wait is on the engine's state after a step (tools\bench\engine\engine_client.cs), each with a frame budget that fails by name
# ("cannot judge: <what>"). Loads run unheld (the load screen has its own loop). The instance's player files (SAVE\, EXE\FLvibed\ with
# saves.ini, EXE\*.ini) are copied before and put back byte for byte after (the run fails otherwise). A game on the lane's own instance.
#   press_drive.ps1 -Instance <n> [-Checkout <FLvibed folder whose release build is deployed>] [-Rows rscard,news,...] [-Size 1280x800] [-Out <dir>]
#     [-FixDir <folder of the written saves, default research\saves\fixtures>] [-ProveFailClosed]
# On route 1's world (plan 3; `flbench world`'s verb `drive <k> <rows> <out>`, tools\bench\world.cpp, its ONLY caller): -World w<n>_<k>
# -WorldPid <pid> drives the rows on a world that flbench started and holds (the install's own game, hidden, silent, its render off on
# the null device): no game is started here, so no no-games check is needed and none is passed; instead the parent must be this
# checkout's build\bench\flbench.exe and the pid that world's own Freelancer.exe (world_root.ps1: worlds\<name>\), or the drive refuses. No
# deploy (world make deployed the build), no snapshot (the world's folder is its own, refreshed at each make; world.ps1 -Op check judges
# its writes), the size the world's own (its SAVE\PerfOptions.ini; -Size is not used), the world left held for flbench after the rows.
# Exit: 0 every check passed; 1 a check failed, a row judged nothing, or the drive failed; 6 cannot judge (a row's fixture not reached).
# -ProveFailClosed: 0 both children failed as they must, 1 otherwise.
param([Parameter(Mandatory)][string]$Instance, [string]$Checkout = '', [string]$World = '', [int]$WorldPid = 0,
      [string[]]$Rows = @('rscard', 'news', 'log', 'gap', 'final', 'repair', 'ships', 'jettison', 'icons', 'rs', 'dealer', 'stickc', 'sticke', 'single'),
      [string]$Size = '1280x800', [string]$Out = '', [int]$StartLimitSec = 300, [string]$FixDir = '', [switch]$ProveFailClosed,
      [string[]]$FinalStates = @('open', 'sold', 'back'))   # (finalbuy's trade-in states, final_buy.ps1 -States)
# (a list may come as one comma string: `pwsh -File` passes no arrays, `flbench rules run` starts it so; each name checked below)
$Rows = @($Rows | ForEach-Object { "$_" -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$FinalStates = @($FinalStates | ForEach-Object { "$_" -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $FinalStates) { if ($s -notin 'open', 'sold', 'back') { throw "-FinalStates: $s is none of open, sold, back" } }
$script:FbStates = $FinalStates
$ErrorActionPreference = 'Stop'
$rowOrder = @('godmode', 'launch', 'owner', 'strafe', 'apgroups', 'sfpause', 'sfrear', 'sfload', 'ptlatch', 'ptrs', 'ptfilter', 'nnpause', 'invfloor', 'throttle', 'dockfar', 'lane', 'targets', 'apwindow', 'finalbuy', 'market', 'dealprobe', 'shipbuy', 'rscard', 'news', 'log', 'gap', 'final', 'repair', 'ships', 'jettison', 'icons', 'rs', 'dealer', 'stickc', 'sticke', 'single', 'pagecursor', 'bannerwait', 'deathlog', 'hudgone', 'modwin', 'modalert', 'hollow')   # (the order they run in: the rule rows first, on the copy's own HUD style as their nets run)
foreach ($r in $Rows) { if ($r -notin $rowOrder) { throw "row $r has no place in the drive's order" } }
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if ($World) {
    # route 1's world: run by this checkout's flbench only, on that world's own process (fails closed: no process list, another parent,
    # a reused id, a pid that is not the world's game); never with -ProveFailClosed (its children start games)
    if ($ProveFailClosed) { throw 'REFUSED: -ProveFailClosed starts games of its own: never with -World' }
    if ($World -cnotmatch "^w$([regex]::Escape($Instance))_\d{1,2}$") { throw "REFUSED: -World '$World' is not a world of instance $Instance (w<instance>_<k>)" }
    $me = Get-CimInstance Win32_Process -Filter "ProcessId = $PID" -ErrorAction Stop
    $par = Get-CimInstance Win32_Process -Filter "ProcessId = $($me.ParentProcessId)" -ErrorAction Stop
    $fb = Join-Path $repo 'build\bench\flbench.exe'
    if (-not $par -or -not $par.ExecutablePath -or [IO.Path]::GetFullPath($par.ExecutablePath) -ine $fb -or $par.CreationDate -gt $me.CreationDate) {
        throw "REFUSED: press_drive.ps1 -World runs only under $fb (flbench world's verb drive); its parent is $(if ($par) { $par.ExecutablePath } else { 'gone' })"
    }
    . (Join-Path $PSScriptRoot 'world_root.ps1')
    $inst = Join-Path (Get-FLScratchRoot $repo) "worlds\$World\Freelancer HD Edition"
    $wp = Get-Process -Id $WorldPid -ErrorAction SilentlyContinue
    if (-not $wp -or -not $wp.Path -or $wp.Path -ine (Join-Path $inst 'EXE\Freelancer.exe')) { throw "REFUSED: pid $WorldPid is not world $World's game ($(if ($wp) { $wp.Path } else { 'no such process' }))" }
} else {
    . (Join-Path $PSScriptRoot '..\..\test\nogames.ps1'); Assert-FLGamesAllowed "tools\bench\engine\press_drive.ps1 -Instance $Instance"
}
if (-not $Checkout) { $Checkout = $repo }
$Checkout = (Resolve-Path $Checkout).Path
$env:FLVIBED_INSTANCE = if ($World) { $World } else { "$Instance" }   # (the channel's name: the world's is its own name, world.ps1 FLVIBED_INSTANCE)
. (Join-Path $repo 'tools\test\harness\flctl.ps1')
. (Join-Path $repo 'tools\test\harness\flsub.ps1')
if ($World) {
    # the harness reads its install from FLVIBED_INSTANCE as a numbered instance (fldata.ps1 Get-FLInstallDir); a world's lies in its own folder.
    # Redefined here (a function is looked up at each call), and the two values the harness took when it was loaded set again
    function Get-FLInstallDir { $inst }
    $script:FLInstallDir = $inst; $script:FLSExe = Join-Path $inst 'EXE'
    $pp = Join-Path $inst 'SAVE\PerfOptions.ini'
    $m = [regex]::Match([IO.File]::ReadAllText($pp), '(?m)^\s*size\s*=\s*(\d+)\s*,\s*(\d+)')
    if (-not $m.Success) { throw "cannot judge: no size line in $pp" }
    $Size = "$($m.Groups[1].Value)x$($m.Groups[2].Value)"
} else {
    $why = Get-FLInstanceRefusal -Instance "$Instance" -CheckoutRoot $repo -IgnoreRecentLogs
    if ($why) { Write-Host "REFUSED: $why"; exit 1 }
    $inst = Get-FLInstallDir
}
$exeDir = Join-Path $inst 'EXE'
$W = [int]($Size -split 'x')[0]; $H = [int]($Size -split 'x')[1]
$tip = (git -C $Checkout rev-parse --short=8 HEAD).Trim()
if (-not $Out) { $Out = Join-Path $repo ("research\experience\runs\press_drive\{0:yyyyMMdd_HHmmss}_{1}_{2}" -f (Get-Date), $tip, $Size) }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'run.log'
function L([string]$s) { $l = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $s; Add-Content -LiteralPath $log $l; Write-Host $l }
$bad = [Collections.Generic.List[string]]::new(); $cannot = [Collections.Generic.List[string]]::new()
$na = [Collections.Generic.List[string]]::new(); $script:checks = 0   # (N/A: the fixture has no such row, listed, no exit code; checks: a row that judged nothing fails)
function Check([bool]$ok, [string]$what) { $script:checks++; L ("{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what); if (-not $ok) { $bad.Add($what) } }
L "press drive: checkout $Checkout tip $tip instance $Instance$(if ($World) { " world $World pid $WorldPid (route 1)" }) size $Size rows $($Rows -join ',')"
if (-not $World -and (Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$inst\*" })) { L "REFUSED: a game of instance $Instance runs"; exit 1 }
if (-not $FixDir) { $FixDir = Join-Path $repo 'research\saves\fixtures' }

# ---- -ProveFailClosed: this drive's two fail-closed paths fired for real, each a child drive (its own game, one after the other), judged by
# its exit code and its run.log, so the exit's precedence (a failure 1 before cannot judge 6) is the script's own
if ($ProveFailClosed) {
    $stale = Join-Path $Out 'stale_fixtures'   # (stand-ins with a stamp no install has: research\saves\fixtures is never touched)
    New-Item -ItemType Directory -Force $stale | Out-Null
    foreach ($k in 'c', 'e') {
        [IO.File]::WriteAllBytes((Join-Path $stale "ship_buy_pad_$k.fl"), [byte[]]@())
        [IO.File]::WriteAllText((Join-Path $stale "ship_buy_pad_$k.txt"), 'build=none (press_drive.ps1 -ProveFailClosed: a stamp no install has)')
    }
    $cases = @(
        @{ Id = 'stale'; Rows = 'sticke'; Extra = @('-FixDir', $stale); Want = 6
           Present = @('fixture e: the written save .*ship_buy_pad_e\.fl is stale for this install', 'cannot judge: steps 14e-17e, 19e: the written save', 'press drive: cannot judge: ')
           Absent = @('fixture e: the written save as ', '  step fixe', 'press drive: \d+ FAILED') },
        @{ Id = 'nothing'; Rows = 'hollow'; Extra = @(); Want = 1
           Present = @('FAIL hollow: the row judged nothing', 'press drive: 1 FAILED: hollow: the row judged nothing'); Absent = @('press drive: all checks passed') })
    $failed = @()
    foreach ($case in $cases) {
        $o = Join-Path $Out $case.Id
        $childArgs = @('-NoProfile', '-File', $PSCommandPath, '-Instance', $Instance, '-Checkout', $Checkout, '-Rows', $case.Rows, '-Size', $Size, '-Out', $o) + $case.Extra
        L "fail-closed $($case.Id): press_drive.ps1 -Rows $($case.Rows) $($case.Extra -join ' ') (must exit $($case.Want))"
        & (Join-Path $PSHOME 'pwsh.exe') @childArgs *> (Join-Path $Out "$($case.Id)_console.txt")
        $code = $LASTEXITCODE
        $text = if (Test-Path -LiteralPath (Join-Path $o 'run.log')) { [IO.File]::ReadAllText((Join-Path $o 'run.log')) } else { '' }
        $why = @(@($case.Present | Where-Object { $text -notmatch $_ } | ForEach-Object { "no line /$_/" }) + @($case.Absent | Where-Object { $text -match $_ } | ForEach-Object { "a line /$_/" }))
        if ($code -ne $case.Want) { $why = @("exit $code") + $why }
        L ("{0,-4} fail-closed {1}: exit {2} (want {3}){4}" -f $(if ($why.Count) { 'FAIL' } else { 'ok' }), $case.Id, $code, $case.Want, $(if ($why.Count) { ": $($why -join '; ')" } else { '' }))
        if ($why.Count) { $failed += $case.Id }
    }
    if ($failed.Count) { L "press drive fail-closed: FAILED: $($failed -join ', ')"; exit 1 }
    L 'press drive fail-closed: both paths failed as they must (a stale stamp: cannot judge, exit 6; a row that judged nothing: exit 1)'
    exit 0
}

# ---- the instance's player files, byte for byte (e1_walk.ps1's sets)
$snap = Join-Path $Out 'snap'
$sets = @(@{ src = Join-Path $inst 'SAVE'; dst = Join-Path $snap 'SAVE'; flat = $false },
          @{ src = Join-Path $exeDir 'FLvibed'; dst = Join-Path $snap 'FLvibed'; flat = $false },
          @{ src = $exeDir; dst = Join-Path $snap 'EXEini'; flat = $true })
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
            if (Test-Path -LiteralPath $live) { [IO.File]::Delete($live) }   # (a new file, never written through a hard link)
            if ($d -notlike 'new:*') { New-Item -ItemType Directory -Force (Split-Path $live) | Out-Null; Copy-Item -LiteralPath $saved $live; (Get-Item -LiteralPath $live).LastWriteTimeUtc = (Get-Item -LiteralPath $saved).LastWriteTimeUtc }
        }
    }
    $left = foreach ($s in $sets) { SnapDiff $s }
    if ($left) { "NOT IDENTICAL: $($left -join '; ')" } else { 'restore: identical' }
}

# ---- the engine's channel and the stepped waits (e1_walk.ps1's)
Add-Type -Path (Join-Path $PSScriptRoot 'e0_watch.cs')
Add-Type -Path (Join-Path $PSScriptRoot 'engine_client.cs')
$script:c = $null; $script:frame = 0
function S([string]$cmd) { $script:c.Send($cmd) }
function Step([int]$n = 1) { if ($n -lt 1) { return }; $null = $script:c.Step($n); $script:frame += $n }   # (the engine steps 1..100000)
function StepUntil([scriptblock]$cond, [string]$what, [int]$max = 600, [int]$batch = 1) {
    for ($n = 0; $n -le $max; $n += $batch) { if (& $cond) { return $n }; Step $batch }
    throw "cannot judge: $what not reached in $max frames"
}
# The virtual pad (Set-FLPad's fields, the pad left on): a press is 2 frames down, then rest; a stick its frames, then rest
function Rest { Set-FLPad }
function Press([string]$b, [int]$after = 8) { Set-FLPad -Buttons @($b); Step 2; Rest; Step $after }
function Stick([double]$ry, [int]$frames, [int]$after = 20) { Set-FLPad -RY $ry; Step $frames; Rest; Step $after }
function RoomLine { ((S 'hotspots') -split "`n")[-1] }
function RoomReady([int]$max = 1200) {
    $st = @{ skipped = $false }
    $null = StepUntil {
        if ((S 'visible MMOkButton') -match '^visible') { $null = S 'click MMOkButton'; return $false }
        $r = RoomLine
        if ($r -match 'hotspots [1-9]\d* ready$') { return $true }
        if ((S 'visible OfferDialogAcceptButton') -match '^visible') { return $true }
        if (-not $st.skipped -and $r -match 'busy: (navbar|no navbar|scene)') { $null = S 'tap USER_CANCEL'; $st.skipped = $true }
        $false
    } 'the room ready' $max 2
}
function GotoRoom([string]$label) {
    RoomReady
    $before = (((S 'hotspots') -split "`n") | Where-Object { $_ -notmatch '^hotspots ' }) -join "`n"
    $null = StepUntil { (S "goto $label") -match '^clicked' } "the room button $label" 120 6
    $null = StepUntil { ((((S 'hotspots') -split "`n") | Where-Object { $_ -notmatch '^hotspots ' }) -join "`n") -ne $before } "the room $label" 1200 2
    RoomReady
}
# A save loaded under a style (unheld: the load screen's own loop), then held again at rest (docked: in the room), the pad the device in use
function Load([string]$save, [int]$style, [string]$mode = 'docked') {
    $fx = Resolve-FLFixture $save   # (the project's fixture into the instance's saves; the restore takes it away again)
    $to = Join-Path (Get-FLSaveDir) (Split-Path $fx -Leaf)
    if (-not (Test-Path -LiteralPath $to)) {
        if (-not (Test-Path -LiteralPath $fx)) { throw "cannot judge: no save $save (fixture or the instance's)" }
        Copy-Item -LiteralPath $fx $to
    }
    if ($style -ge 0) { L "style: $(S "set hud_style $style")" } else { L 'style: the copy''s own (a rule row: as its net runs)' }
    L "run (the load has its own loop): $(S 'engine run')"
    L "  $(Load-FLSave $save)"
    $null = Wait-FLUntil { (Get-FLMode) -eq $mode } "$mode after $save" 60
    if ($mode -eq 'docked') { Wait-FLRoomReady } else { $null = Wait-FLFramesPassed 30 }
    # (the pad the device in use: its layout and room; in space the nets' own nudge, input_owner.ps1:23: a right stick would slide the ship)
    if ($mode -eq 'docked') { Set-FLPad -RY 0.6 } else { Set-FLPad -LX 0.01 }
    $null = Wait-FLFramesPassed 30; Rest; $null = Wait-FLFramesPassed 30
    $null = Wait-FLUntil { (Send-FL 'device') -match '^device=pad ' } 'pad form' 10
    L "hold: $($script:c.Hold())"
    Step 30
}
function OpenSpot([string]$room, [string]$spot, [string]$what, [scriptblock]$open) {
    RoomReady
    if ((S 'hotspots') -notmatch "(?m)^$spot\s") { GotoRoom $room }
    Step 30
    $null = StepUntil { (S "goto $spot") -match '^clicked' } "the room's $spot" 120 1
    $n = StepUntil $open $what 1500 5
    L "  $what after $n frames"
}
function OpenDealer([string]$what, [scriptblock]$open) { OpenSpot 'Equipment' 'IDS_HOTSPOT_EQUIPMENTDEALER' $what $open }
# the mod's own readers (pad_page_moves.ps1's): `nnpage`, `nnstrip`, `basepage`, `page`, the jettison slider, the hold
function KV([string]$s) { $h = @{}; foreach ($m in [regex]::Matches($s, '(\w+)=(\S*)')) { if (-not $h.ContainsKey($m.Groups[1].Value)) { $h[$m.Groups[1].Value] = $m.Groups[2].Value } }; $h }
function NN { KV (S 'nnpage') }
function Strip { KV (S 'nnstrip') }
function BKind { $s = "$(S 'basepage')"; if ($s -match '^basepage (ships|repair|prices|board) ') { $Matches[1] } elseif ($s -match '^basepage final ') { 'final' } elseif ($s -match '^basepage kind=(\d+)') { @{ '0' = 'none'; '1' = 'commodity'; '2' = 'equipment' }[$Matches[1]] } else { 'unknown' } }
function Sel { [int][regex]::Match("$(S 'basepage')", ' sel=(-?\d+)').Groups[1].Value }
function LogPos { $m = [regex]::Match("$(S 'page')", '^page id=\S+ .*? first=(-?\d+)'); if ($m.Success) { [int]$m.Groups[1].Value } else { $null } }
function Slider { [regex]::Match("$(S 'scroll JettisonQuantitySlider 0')", 'pos=(\S+) range=(\S+)\.\.(\S+)') }
function SliderPos { [double](Slider).Groups[1].Value }
function Gear { (@([regex]::Matches("$(S 'equipment')", 'arch=(\d+) id=\d+ count=(\d+)') | ForEach-Object { "$($_.Groups[1].Value)x$($_.Groups[2].Value)" } | Sort-Object)) -join ' ' }
function CloseNN { for ($i = 0; $i -lt 3 -and (Strip).standing -eq '1'; $i++) { Press 'B' 0; try { $null = StepUntil { (Strip).standing -ne '1' } 'the NeuroNet closed' 360 2 } catch { } } }
function OpenInventory {
    $null = S 'tap USER_INVENTORY'
    $null = StepUntil { (NN).page -eq '2' } 'the inventory page' 600 2
    $null = StepUntil { "$(S 'bases')" -match ' screen=inventory ' } "the pad's INVENTORY screen" 600 2
}
function NextFilter { $f = (NN).filter; Press 'Right' 0; $null = StepUntil { (NN).filter -ne $f } 'the next filter' 300 2; Step 2 }

# ---- the rows
function Row-Rscard {
    L '--- rscard (state_fixes.ps1 rscard: HUD 2''s equipment page, its card under RS)'
    Load 'SaveC701.fl' 2
    OpenDealer 'the equipment page' { (S 'basepage') -match '^basepage kind=2 ' }
    Step 120
    function Card { $m = [regex]::Match((S 'basepage card'), 'first=(-?\d+) lines=(\d+) room=(\d+)'); if ($m.Success) { [pscustomobject]@{ First = [int]$m.Groups[1].Value; Lines = [int]$m.Groups[2].Value; Room = [int]$m.Groups[3].Value } } }
    Press 'Down' 30
    $k = Card
    for ($i = 0; $i -lt 30 -and $k -and $k.Lines -le $k.Room; $i++) { Press 'Down' 20; $k = Card }
    if (-not ($k -and $k.Lines -gt $k.Room)) { $cannot.Add("rscard: no item whose card overflows ($(S 'basepage card'))"); L "cannot judge: rscard: no overflowing card in 30 steps"; return }
    L "  focused: $(S 'basepage card')"
    $a = $k.First
    Stick -1 30
    $b = (Card).First
    Check ($b -gt $a) "rscard: RS down 30 frames moves the card's text on ($a -> $b of $($k.Lines - $k.Room))"
    Stick 1 60
    $c = (Card).First
    Check ($b -gt $a -and $c -lt $b) "rscard: RS up 60 frames brings it back ($a -> $b -> $c)"
}
function BarPos { [double]([regex]::Match((S 'scroll Inventory_Scroll 0'), 'pos=(-?[\d.]+)').Groups[1].Value) }
function BarText { [regex]::Match((S 'bases'), 'stickBar=(\S+)').Groups[1].Value }
function Row-Rs {
    L '--- rs (state_fixes.ps1 rs: the game''s own dealer window on the classic HUD, its list under RS)'
    Load 'SaveC701.fl' 0
    OpenDealer 'the dealer window' { (S 'visible Filter_Weapons') -match '^visible' }
    Step 300
    $null = S 'click Filter_Weapons'
    Step 40
    Press 'Down' 20
    $a = BarPos
    Stick -1 18
    $b = BarPos
    Check ($b -gt $a) "rs: RS down 18 frames moves the bar ($a -> $b of $(BarText))"
    Stick 1 30
    $c = BarPos
    Check ($b -gt $a -and ($b - $c) -ge ($b - $a) / 2) "rs: RS up 30 frames brings it back at least half of the way ($a -> $b -> $c)"
}
function Focus { [regex]::Match("$(S 'bases')", 'focused=(\S*)').Groups[1].Value }
function Mounted { @([regex]::Matches("$(S 'equipment')", 'arch=(\d+) id=\d+ count=\d+ mounted=1') | ForEach-Object { $_.Groups[1].Value } | Sort-Object) -join ' ' }
function FirstRow {
    Press 'Right'; Press 'Left' 20
    if ("$(S 'bases')" -notmatch ' side=2 ') { Press 'Right' 20 }
    foreach ($i in 1..6) { if ((Focus) -eq 'ItemView01') { break }; Press 'Up' }
}
function Row-Dealer {
    L '--- dealer (dealer_focus.ps1: the pad''s focus over the game''s own dealer window, the player''s side)'
    Load 'Save1148.fl' 0
    OpenDealer 'the dealer window' { (S 'uiitems') -match '(?m)^\s*ItemButton1\s' }
    Step 120
    Press 'Right' 30
    $toggles = @([regex]::Matches("$(S 'uiitems')", '(?m)^\s*(EquipToggle\d+)\s') | ForEach-Object { $_.Groups[1].Value })
    Check ($toggles.Count -gt 0) "dealer: the player's side shows mount boxes: $($toggles -join ' ')"
    $before = Mounted
    $stops = [Collections.Generic.List[string]]::new()
    foreach ($b in @('Up') * 3 + @('Down') * 40 + @('Up') * 12) { Press $b; $stops.Add((Focus)) }
    $seen = @($stops | Sort-Object -Unique)
    L "  stops: $($seen -join ' ')"
    Check (@($seen | Where-Object { $_ -match '^EquipToggle' }).Count -eq 0) 'dealer: the walk stops on no mount box'
    Check (@($seen | Where-Object { $_ -match '^ItemView' }).Count -ge 3) 'dealer: the rows are reached'
    Check (@($seen | Where-Object { $_ -match '^BuySell' }).Count -ge 1) 'dealer: the transfer panel is reached'
    FirstRow
    Press 'Up'
    $landed = Focus
    Check ($landed -notmatch '^EquipToggle') "dealer: Up from the first row stops on no mount box: $landed"
    Check ((Mounted) -eq $before) 'dealer: the walk unmounted nothing'
    FirstRow
    $row = $null
    for ($i = 0; $i -lt 8 -and -not $row; $i++) {
        $f = Focus
        if ($f -match '^ItemView0?(\d+)$' -and $toggles -contains "EquipToggle$([int]$Matches[1])") { $row = $f } else { Press 'Down' }
    }
    Check ([bool]$row) "dealer: a row with a box under the focus: $row"
    if ($row) {
        Step 20
        $lane = [regex]::Match("$(S 'bases')", "items='([^']*)'").Groups[1].Value
        Check ($lane -match 'MOUNT') "dealer: the prompt says MOUNT: '$lane'"
        $now = Mounted
        Press 'LS' 30
        $after = Mounted
        Check ([Math]::Abs(($after -split ' ').Count - ($now -split ' ').Count) -eq 1) "dealer: LS click mounts or unmounts one item: $(($now -split ' ').Count) -> $(($after -split ' ').Count) mounted"
    }
}

# ship_buy_pad.ps1's stick section (steps 14-20), its readers on the engine's channel. Each step stands alone as there (a step's failure
# is its own and the row goes on); a wait over its frame budget is "cannot judge", as every wait here.
$stickSave = 'SaveC701.fl'; $stickRank = 4    # ship_buy_pad.ps1's -Save and -Rank defaults (its copies' [Player] rank)
$stickCopy = 'SaveB7A4.fl'                     # its stick copy
$fixCopies = @{ c = 'SaveB7A5.fl'; e = 'SaveB7A6.fl' }
$script:FixReady = @{ c = $false; e = $false }; $script:FixWhy = @{ c = 'not prepared'; e = 'not prepared' }
$rxRow = '^Item(View|Button)\d'
# What a written fixture depends on (ship_buy_pad.ps1 Fix-Stamp, the same line): the game's build, server.dll and common.dll, the source
# save, the rank written into it, every equipment file
function FixStamp {
    $h = { param($p) (Get-FileHash -LiteralPath $p).Hash.Substring(0, 12) }
    $dlls = @('server.dll', 'common.dll' | ForEach-Object { "$_=$(& $h (Join-Path $inst "EXE\$_"))" }) -join ' '
    $eq = @(Get-ChildItem -LiteralPath (Join-Path $inst 'DATA\EQUIPMENT') -Filter '*.ini' -File | Sort-Object Name | ForEach-Object { "$($_.Name)=$(& $h $_.FullName)" }) -join ' '
    "build=$(Get-FLGameBuild) $dlls source=$stickSave@$(& $h (Join-Path $saves $stickSave)) rank=$stickRank $eq"
}
function TryUntil([scriptblock]$cond, [int]$max, [int]$batch = 2) { for ($n = 0; $n -le $max; $n += $batch) { if (& $cond) { return $true }; Step $batch }; $false }
function SVis([string]$name) { (S "visible $name") -match '^visible' }
function BField([string]$name, [string]$text = '') { if (-not $text) { $text = "$(S 'bases')" }; [regex]::Match($text, "(?:^|\s)$name=(\S*)").Groups[1].Value }
function Cash { [int][regex]::Match((S 'worth'), 'cash=(-?\d+)').Groups[1].Value }
function Peek32([uint32]$a) { $x = ((S ('peek 0x{0:X} 4' -f $a)) -split ':\s*')[1].Trim() -split '\s+'; [Convert]::ToUInt32($x[3] + $x[2] + $x[1] + $x[0], 16) }
function CtlOf([string]$name) { $m = [regex]::Match((S "ctlinfo $name"), '^control ([0-9A-F]{8})'); if ($m.Success) { [Convert]::ToUInt32($m.Groups[1].Value, 16) } else { [uint32]0 } }
# The side of a control by its parent chain, as padbases.cpp SideOf: 1 under NN_Dealer, else 2
function SideOf([uint32]$ctl) {
    $dealer = CtlOf 'NN_Dealer'
    if (-not $dealer) { throw 'NN_Dealer is not visible' }
    $inv = CtlOf 'NN_Inventory'
    $p = $ctl
    for ($i = 0; $i -lt 12 -and $p; $i++) { if ($p -eq $dealer) { return 1 }; if ($inv -and $p -eq $inv) { return 2 }; $p = Peek32 ($p + 4) }
    2
}
function YourRows { $n = 0; foreach ($m in [regex]::Matches("$(S 'uiitems')", '(?m)^ItemView\d+\s+ctl=([0-9A-F]{8})')) { if ((SideOf ([Convert]::ToUInt32($m.Groups[1].Value, 16))) -ne 1) { $n++ } }; $n }
function BarPosOf([string]$name) { $m = [regex]::Match((S "scroll $name 0"), 'pos=(-?[\d.]+) range='); if ($m.Success) { [double]$m.Groups[1].Value } else { $null } }
# Both list bars by side; a bar is hidden while its list fits, so a missing key means that
function SBars {
    $b = @{}
    foreach ($t in '', '#2') {
        $n = "Inventory_Scroll$t"
        $m = [regex]::Match((S "scroll $n 0"), 'pos=(-?[\d.]+) range=(-?\d+\.\d)\.\.(-?\d+\.\d)')
        if (-not $m.Success) { continue }
        $key = if ((SideOf (CtlOf $n)) -eq 1) { 'dealer' } else { 'yours' }
        if ($b.ContainsKey($key)) { throw "cannot judge: both shown bars read as the $key side: the map of bars to sides is wrong" }
        $b[$key] = [pscustomobject]@{ Name = $n; Pos = [double]$m.Groups[1].Value; Hi = [double]$m.Groups[3].Value }
    }
    $b
}
function SBarsText($b) { (@('dealer', 'yours') | ForEach-Object { if ($b[$_]) { "$_ $($b[$_].Name)=$($b[$_].Pos) of $($b[$_].Hi)" } else { "$_ hidden" } }) -join ', ' }
function SBarsTop { $b = SBars; foreach ($k in @($b.Keys)) { $null = S "scroll $($b[$k].Name) -1000" }; Step 10 }
function NeedBoth { $b = SBars; if (-not ($b.dealer -and $b.yours)) { throw "cannot judge: both lists must overflow: $(SBarsText $b)" } }
# `bases`' stickBar: the bar the stick means now, pos(lo..hi,page=p,name)
function StickBar {
    $m = [regex]::Match((BField 'stickBar'), '^(-?[\d.]+)\((-?[\d.]+)\.\.(-?[\d.]+),page=(-?[\d.]+),(.*)\)$')
    if (-not $m.Success) { return $null }
    [pscustomobject]@{ Pos = [double]$m.Groups[1].Value; Lo = [double]$m.Groups[2].Value; Hi = [double]$m.Groups[3].Value; Page = [double]$m.Groups[4].Value; Name = $m.Groups[5].Value }
}
function EvMark { [int]([regex]::Match((S 'events 999999999'), '^last (\d+)').Groups[1].Value) }
function EvCount([int]$after, [string]$rx) {
    $n = 0; $seq = $after
    for ($page = 0; $page -lt 100; $page++) {
        $lines = @((S "events $seq") -split "`n" | Where-Object { $_ } | Select-Object -Skip 1)
        if (-not $lines.Count) { break }
        foreach ($l in $lines) { if ($l -match $rx) { $n++ } }
        $seq = [int](($lines[-1] -split ' ')[0])
    }
    $n
}
function WaitStill { $null = StepUntil { (RoomLine) -notmatch 'nn-window' } 'the window''s slide' 480 2; Step 10 }   # (the game drops what comes during a slide)
function CloseWin([string]$button) { $null = StepUntil { $null = S "click $button"; (BField 'screen') -eq 'room' } "$button closed" 900 6; WaitStill }
function StickOpen([string]$room, [string]$spot, [string]$ready, [string]$filter, [string]$what) {
    OpenSpot $room $spot $what { SVis $ready }
    WaitStill
    if ($filter) { $null = S "click $filter"; Step 30 }
    $null = StepUntil { SVis 'ItemButton1' } 'the dealer''s rows' 480 2
}
# The list on that side (1 dealer, 2 the player's) under the focus, by the side keys (dealer_rules.h NextStop: a plain dealer's side keys do not wrap)
function SideTo([int]$side) {
    $key = if ($side -eq 2) { 'LB' } else { 'RB' }
    foreach ($i in 0..4) {
        $s = "$(S 'bases')"
        if ((BField 'side' $s) -eq "$side" -and (BField 'focused' $s) -match $rxRow) { return }
        if ($i -lt 4) { Press $key }
    }
    throw "no row on side $side by $key (side=$(BField 'side') focused=$(BField 'focused'))"   # (a failure: the fixture has rows on both sides)
}
# RS full down until a bar moves (3 s of game time), 12 frames more (a second bar moving by the same stick shows), then rest
function DriveStick {
    $b0 = SBars
    Set-FLPad -RY -1
    try {
        $null = TryUntil { foreach ($k in @($b0.Keys)) { $p = BarPosOf $b0[$k].Name; if ($null -ne $p -and $p -ne $b0[$k].Pos) { return $true } }; $false } 180 1
        Step 12
    } finally { Rest }
    Step 10
    SBars
}
# Issue 36: both moving is reported with both readings
function JudgeStick([string]$id, [string]$want, $b0, $b1) {
    $moved = @('dealer', 'yours' | Where-Object { $b0[$_] -and $b1[$_] -and $b0[$_].Pos -ne $b1[$_].Pos })
    $read = "before: $(SBarsText $b0); after: $(SBarsText $b1)"
    if ($moved.Count -eq 2) { Check $false "stick ${id}: BOTH lists moved, the cause of issue 36 is still open: $read"; return }
    if ($want -eq 'none') { Check ($moved.Count -eq 0) "stick ${id}: neither moves: $read"; return }
    Check ($moved.Count -eq 1 -and $moved[0] -eq $want) "stick ${id}: only the $want list moves: $read"
}
# One of each dealer row bought by clicks until $until holds (ship_buy_pad.ps1 Buy-Kinds; step 18 only: a row on the player's side)
function BuyKinds([scriptblock]$until, [int]$max) {
    $done = 0; $row = 0
    while ($done -lt $max -and -not (& $until)) {
        $row++
        if ($row -gt 5) {
            $b = SBars
            if (-not $b.dealer) { break }
            $p0 = $b.dealer.Pos
            $null = S "scroll $($b.dealer.Name) 1"; Step 6
            if ((SBars).dealer.Pos -le $p0) { break }
            $row = 5
        }
        if (-not (SVis "ItemButton$row")) { if ($row -le 5) { $row = 5 }; continue }
        $null = S "click ItemButton$row"
        if (-not (TryUntil { SVis 'BuySellTradeButton' } 60)) { continue }   # (no panel: a row the ship cannot mount)
        $cash = Cash
        $null = S 'click BuySellTradeButton'
        if (-not (TryUntil { (Cash) -ne $cash } 240)) { continue }
        $done++
        $null = TryUntil { -not (SVis 'BuySellTradeButton') } 90   # (the equipment dealer clears its selection after a purchase; the commodity trader keeps it)
        WaitStill
    }
    $done
}
# The left stick's cursor to the other list's rows, no D-pad press (full deflection; the first way, then the other)
function CursorTo([int]$side) {
    $first = if ($side -eq 1) { 1 } else { -1 }
    foreach ($x in $first, (-$first)) {
        Set-FLPad -LX $x
        try { if (TryUntil { $s = "$(S 'bases')"; (BField 'side' $s) -eq "$side" -and (BField 'focused' $s) -match $rxRow } 720 2) { return $true } }
        finally { Rest; Step 2 }
    }
    $false
}
function WalkFocus([string]$rx, [string[]]$keys) { foreach ($k in $keys) { if ((BField 'focused') -match $rx) { return $true }; Press $k }; (BField 'focused') -match $rx }
function SStep([string]$id, [scriptblock]$body) {
    L "  step $id"
    try { $null = & $body }
    catch {
        $m = "$_"
        if ($m -match '^cannot judge') { $cannot.Add("step ${id}: $m"); L "cannot judge: step ${id}: $m" }
        elseif ($m -like 'N/A: *') { $na.Add("step ${id}: $($m.Substring(5))"); L "N/A  step ${id}: $($m.Substring(5))" }
        else { Check $false "step ${id}: $m (line $($_.InvocationInfo.ScriptLineNumber))" }
        if ($m -match 'engine exited') { throw }
    } finally { Rest; Step 4 }
}
function StickDealer([string]$k, [string]$what, [string]$room, [string]$spot, [string]$ready, [string]$filter) {
    Load $stickCopy 0
    SStep "18$k" {
        StickOpen $room $spot $ready $filter "the $what"
        if ((YourRows) -lt 1 -or -not (SVis 'ItemButton1#2')) { L "  step 18${k}: $(BuyKinds { SVis 'ItemButton1#2' } 3) kinds bought for a row on the player's side" }
        $b = SBars
        if (-not $b.dealer -or $b.yours) { throw "cannot judge: the dealer's list must overflow and the player's fit: $(SBarsText $b)" }
        SideTo 2
        JudgeStick "18$k" 'none' $b (DriveStick)
    }
    if (-not $script:FixReady[$k]) { $cannot.Add("steps 14$k-17$k, 19${k}: $($script:FixWhy[$k])"); L "cannot judge: steps 14$k-17$k, 19${k}: $($script:FixWhy[$k])"; return }
    $script:fixOk = $false
    SStep "fix$k" {
        if ((BField 'screen') -ne 'room') { CloseWin 'Inventory_Close' }
        Load $fixCopies[$k] 0
        StickOpen $room $spot $ready $filter "the $what"
        if ($filter) {   # (a filter holds the player's list to its kind: another shows more of it)
            foreach ($f in 'Filter_Equipment', 'Filter_Ammo', 'Filter_CargoBay', 'Filter_Commodity') {
                $b = SBars
                if ($b.dealer -and $b.yours) { break }
                if (-not (SVis $f)) { continue }
                $null = S "click $f"; Step 30
                L "  fixture ${k}: ${f}: $(SBarsText (SBars))"
            }
        }
        $b = SBars
        if (-not ($b.dealer -and $b.yours)) { throw "cannot judge: the written save $($fixCopies[$k]) does not overflow both lists: $(SBarsText $b)" }
        L "  fixture ${k}: the written save $($fixCopies[$k]): $(SBarsText $b)"
        $script:fixOk = $true
    }
    if (-not $script:fixOk) { return }
    SStep "14$k" { NeedBoth; SideTo 1; SBarsTop; $b0 = SBars; JudgeStick "14$k" 'dealer' $b0 (DriveStick) }
    SStep "15$k" {
        NeedBoth; SideTo 2; SBarsTop
        $b0 = SBars; $ev = EvMark
        JudgeStick "15$k" 'yours' $b0 (DriveStick)
        $sel = EvCount $ev 'pad (commodity|equipment): selected'
        Check ($sel -ge 1 -and (BField 'side') -eq '2') "stick 15${k}: the focused list's row selected again: $sel events, side=$(BField 'side')"
    }
    SStep "16$k" {
        NeedBoth; SideTo 2; SBarsTop
        if (-not (CursorTo 1)) { throw "cannot judge: the cursor did not reach a dealer's row (side=$(BField 'side') focused=$(BField 'focused'))" }
        $s = "$(S 'bases')"
        L "  step 16${k}: cursorShown=$(BField 'cursorShown' $s) focused=$(BField 'focused' $s) side=$(BField 'side' $s)"
        $b0 = SBars; JudgeStick "16$k" 'dealer' $b0 (DriveStick)
    }
    SStep "17$k" {
        NeedBoth; SideTo 2; SBarsTop
        if (-not (WalkFocus '^(Filter_|BuySell)' (@('Up') * 8 + @('Down') * 12))) { throw "cannot judge: no filter or BUY / SELL by the D-pad ($(BField 'focused'))" }
        $want = if ((BField 'side') -eq '2') { 'yours' } else { 'dealer' }
        L "  step 17${k}: focused=$(BField 'focused'), the list last focused: $want"
        $b0 = SBars; JudgeStick "17$k" $want $b0 (DriveStick)
    }
    SStep "19$k" {
        NeedBoth; SideTo 1; SBarsTop
        $t = $null
        foreach ($i in 1..30) {
            $x = StickBar
            if ($x -and $x.Name -notmatch '^(Inventory_Scroll|-)?$') { $t = $x; break }
            Press 'Down' 20
        }
        if (-not $t) { throw 'N/A: no row with an overflowing description in 30 rows at this size (the save has none: not a defect)' }
        SBarsTop; Step 15
        $b0 = SBars; $t = StickBar
        Set-FLPad -RY -0.4   # (gently: the stick steps a whole line, and a text overflowing by less ends in one tick)
        try {
            $text = TryUntil { $x = StickBar; $x -and $x.Pos -ne $t.Pos } 240 1
            $b1 = SBars
            Check ($text -and $b1.dealer.Pos -eq $b0.dealer.Pos) "stick 19${k}: the text first: text $($t.Pos) -> $((StickBar).Pos) of $($t.Hi), the list stands: $(SBarsText $b1)"
            $list = $text -and (TryUntil { (BarPosOf $b0.dealer.Name) -ne $b0.dealer.Pos } 1500 1)
        } finally { Rest }
        $b2 = SBars
        Check ($list -and $b2.yours.Pos -eq $b0.yours.Pos) "stick 19${k}: then the focused list (moved=$list): $(SBarsText $b2); text at $((StickBar).Pos)"
    }
    SStep "x$k" { CloseWin 'Inventory_Close' }
}
function OpenNN([string]$cmd, [string]$button, [string]$screen) {
    WaitStill
    $said = @()
    foreach ($how in "tap $cmd", "tap $cmd", "click $button") {   # (a press during a slide is lost; only after 3 s, as a second press closes an open window)
        $said += "$how -> $(S $how)"
        if (TryUntil { (BField 'screen') -eq $screen } 180 2) { return }
    }
    throw "cannot judge: the window did not open: screen=$(BField 'screen'); $($said -join ' | ')"
}
# Step 20, one single list: whatever bar the stick means there must move
function SingleList([string]$id, [string]$what, [scriptblock]$open, [string]$screen, [string]$close, [scriptblock]$prep = { }) {
    SStep $id {
        & $open
        $null = StepUntil { (BField 'screen') -match "^($screen)$" } "screen $screen" 720 2
        WaitStill
        & $prep
        $b = StickBar
        if (-not $b -or $b.Name -match '^-?$' -or $b.Hi - $b.Page -le $b.Lo) { throw "cannot judge: nothing here overflows: stickBar=$(BField 'stickBar')" }
        Set-FLPad -RY -1
        try { $moved = TryUntil { $x = StickBar; $x -and $x.Pos -ne $b.Pos } 180 1 } finally { Rest }
        Check $moved "stick ${id}: RS moves $($b.Name) in $what`: $($b.Pos) -> $((StickBar).Pos) of $($b.Hi)"
    }
    if ((BField 'screen') -ne 'room') { try { CloseWin $close } catch { Check $false "stick ${id}: its window did not close: $_" } }
}
function Row-Stickc {
    L '--- stickc (ship_buy_pad.ps1 stick, steps 14c-19c: the right stick over the commodity trader''s two lists, the classic HUD)'
    StickDealer 'c' 'commodity dealer' 'Trader' 'IDS_HOTSPOT_COMMODITYTRADER' 'ItemButton1' ''
}
function Row-Sticke {
    L '--- sticke (ship_buy_pad.ps1 stick, steps 14e-19e: the right stick over the equipment dealer''s two lists, the classic HUD)'
    StickDealer 'e' 'equipment dealer' 'Equipment' 'IDS_HOTSPOT_EQUIPMENTDEALER' 'Filter_Weapons' 'Filter_Weapons'
}
function Row-Single {
    L '--- single (ship_buy_pad.ps1 stick, step 20: RS moves the one list of a window, the classic HUD)'
    Load $(if ($script:FixReady.e) { $fixCopies.e } else { $stickCopy }) 0   # (ship_buy_pad.ps1 runs it on the state its equipment steps left)
    SingleList '20inv' 'the inventory alone' { OpenNN 'USER_INVENTORY' 'NNInventoryButtonRoot' 'inventory' } 'inventory' 'Inventory_Close' {
        foreach ($i in 1..5) { $x = StickBar; if ($x -and $x.Name -notmatch '^-?$') { break }; Press 'X' 20 }
    }
    SingleList '20job' 'the job board' { OpenSpot 'Bar' 'IDS_HOTSPOT_MISSIONVENDOR' 'the job board' { SVis 'MissionVendorCloseButton' }; WaitStill } 'jobboard' 'MissionVendorCloseButton'
    SingleList '20log' 'the log' { OpenNN 'USER_STORY_STAR' 'NNMissionLogButtonRoot' 'missionlog' } 'missionlog' 'StoryStarCloseButton'
    SingleList '20help' 'help' { OpenNN 'USER_HELP' 'NNHelpButtonRoot' 'help' } 'help' 'PlayerInfoCloseButton'
    SingleList '20stat' 'status' { OpenNN 'USER_PLAYER_STATS' 'NNPlayerInfoButtonRoot' 'playerinfo' } 'playerinfo' 'PlayerInfoCloseButton'
}

# pad_page_moves.ps1's rows (HUD 2, hud_style 2)
function Row-News {
    L '--- news (pad_page_moves.ps1 news: RS steps the news page''s own list)'
    Load 'SaveC701.fl' 2
    OpenSpot 'Bar' 'IDS_HOTSPOT_NEWSVENDOR' 'the news page' { (BKind) -eq 'board' }
    Step 60
    $s0 = Sel
    Stick -1 40 20
    $s1 = Sel
    Check ($s1 -ne $s0) "news: RS 40 frames steps the page's own list (sel $s0 -> $s1)"
}
function Row-Log {
    L '--- log (pad_page_moves.ps1 log: RS and the held D-pad move the journal''s text, the pad''s own bar)'
    Load 'SaveC701.fl' 2
    $null = S 'nnstrip tab 0'
    $null = StepUntil { (NN).page -eq '1' } 'the LOG page' 900 2
    Step 60
    $t0 = LogPos
    if ($null -eq $t0) { throw "cannot judge: log: this build's ``page`` prints no first= for LOG" }
    Stick -1 60 20
    $t1 = LogPos
    Check ($t1 -gt $t0) "log: RS held down 60 frames moves the journal's text on (bar $t0 -> $t1)"
    Stick 1 60 20
    $t2 = LogPos
    Check ($t1 -gt $t0 -and ($t1 - $t2) -ge ($t1 - $t0) / 2) "log: RS held up 60 frames moves it back at least half of the way (bar $t0 -> $t1 -> $t2)"
    Stick 1 120 20
    $top = LogPos
    Press 'Down' 20
    $one = LogPos
    Check ($one -gt $top) "log: one D-pad press moves the text (bar $top -> $one)"
    if ($one -le $top) { CloseNN; return }
    # (90 frames at the engine's 1/60 s: 1.5 s of game time, the net's hold; padbases.cpp kTextBarDelay 0.3 s, then about 14 steps a second)
    Set-FLPad -Buttons @('Down'); Step 90; Rest; Step 20
    $end = LogPos
    $presses = ($end - $one) / ($one - $top)
    Check ($presses -ge 4) ("log: the D-pad held 90 frames keeps moving the text (bar $top -> $one by one press, -> $end held: {0:n1} presses)" -f $presses)
    CloseNN
}
function Row-Gap {
    L '--- gap (pad_page_moves.ps1 gap: B between two NeuroNet pages closes the NeuroNet)'
    Load 'SaveC701.fl' 2
    $null = S 'tap USER_INVENTORY'
    $null = StepUntil { (NN).page -eq '2' } 'the inventory page' 600 2
    Step 30
    $null = S 'nnstrip tab 0'   # INVENTORY -> LOG: the old window closes, the new one opens about a second later
    $n = StepUntil { $p = NN; $p.page -eq '0' -and (Strip).standing -eq '1' } 'the gap between the two pages' 180 1
    L "  the gap after $n frames"
    Press 'B' 0
    $closed = $true; try { $null = StepUntil { (Strip).standing -ne '1' -and (NN).page -eq '0' } 'the NeuroNet closed after B' 360 2 } catch { $closed = $false }
    Step 60
    $log = (NN).page -eq '1'
    Check ($closed -and -not $log) "gap: B between INVENTORY and LOG closes the NeuroNet (closed=$closed, LOG opened=$log)"
    CloseNN
}
function Row-Final {
    L '--- final (pad_page_moves.ps1 final: B at the ship dealer''s final stage steps back, a second B closes)'
    Load 'SaveC7PM.fl' 2
    OpenSpot 'ShipDealer' 'IDS_HOTSPOT_SHIPDEALER' 'the ship dealer' { (BKind) -eq 'ships' }
    Step 60
    Set-FLPad -Buttons @('A'); try { $null = StepUntil { (BKind) -eq 'final' } 'A held: the final stage' 480 2 } finally { Rest; Step 10 }
    Step 60
    Press 'B' 0
    $back = $true; try { $null = StepUntil { (BKind) -eq 'ships' } 'B: back to the offers' 480 2 } catch { $back = $false }
    Check $back "final: B at the final stage steps back to the ship offers (now $(BKind))"
    if ($back) {
        Step 30
        Press 'B' 0
        $gone = $true; try { $null = StepUntil { (BKind) -in 'none', 'unknown' } 'a second B: closed' 480 2 } catch { $gone = $false }
        Check $gone "final: a second B closes the ship dealer (now $(BKind))"
    }
}
# base_pages.ps1's repair and ship dealer pages, the pad form; readers of `basepage` (basepage.cpp Command: the repair and ships lines)
$dealerSave = 'SaveC7BP.fl'; $script:DealerWhy = 'not prepared'
function LaneItems { [regex]::Match("$(S 'bases')", "items='([^']*)'").Groups[1].Value }
function HasPrompt([string]$text, [string]$p) { $text -match "(^|, )$([regex]::Escape($p))(,|$)" }
function RepairPage {   # (not RP / SP: those are aliases, which win over a function)
    $s = "$(S 'basepage')" -replace "[\r\n]+", ' '
    if ($s -notmatch '^basepage repair ') { return [pscustomobject]@{ Kind = 'other'; Sel = -1; Can = ''; Total = $null; Rows = @(); Raw = $s } }
    $head = ($s -split ' \[', 2)[0]
    $tt = [regex]::Match($head, 'total=(.*)$').Groups[1].Value -replace '[^\d]', ''   # (the game's total text, its digits)
    $rows = @([regex]::Matches($s, '\[(\d+) (.*?) \$(\d+) tick=(\d) health=(\S+) arch=(\d+)\]') | ForEach-Object {
        [pscustomobject]@{ Slot = [int]$_.Groups[1].Value; Price = [int]$_.Groups[3].Value; Tick = $_.Groups[4].Value; Health = $_.Groups[5].Value } })
    [pscustomobject]@{ Kind = 'repair'; Sel = [int][regex]::Match($head, ' sel=(-?\d+)').Groups[1].Value; Can = [regex]::Match($head, ' can=(\S+)').Groups[1].Value
                       Total = $(if ($tt) { [int]$tt } else { $null }); Rows = $rows; Raw = $s }
}
# HUD 2's repair page (the dock pages, on by default: h2_dockrepair.cpp RepairSaid): its rows [id name cost health/1000 TICKED|LEFT], the row in
# hand (mendRow), the ask-once pop-up (mendPop), the total and the prompts' words (acts=[..]); the same fields as RepairPage, Can = a total
# to pay and REPAIR among the prompts
function KitRepair {
    $s = "$(S 'hud2 core dock status')" -replace "[\r\n]+", ' '
    if ($s -notmatch ' page=4 ' -or $s -notmatch ' mendRow=') { return [pscustomobject]@{ Kind = 'other'; Sel = -1; Can = ''; Total = $null; Rows = @(); Acts = @(); Pop = ''; Raw = $s } }
    $rows = @([regex]::Matches($s, '\[(\S+) (.+?) (\d+) (\d+)/1000 (TICKED|LEFT)\]') | ForEach-Object {
        [pscustomobject]@{ Slot = $_.Groups[1].Value; Price = [int]$_.Groups[3].Value; Tick = $(if ($_.Groups[5].Value -eq 'TICKED') { '1' } else { '0' })
                           Health = ([double]$_.Groups[4].Value / 1000).ToString([Globalization.CultureInfo]::InvariantCulture) } })
    $acts = @([regex]::Matches([regex]::Match($s, ' acts=((\[[^\]]*\])*)').Groups[1].Value, '\[([^\]]*)\]') | ForEach-Object { $_.Groups[1].Value })
    $total = [int][regex]::Match($s, ' total=(-?\d+)').Groups[1].Value
    [pscustomobject]@{ Kind = 'kit'; Sel = [int][regex]::Match($s, ' mendRow=(-?\d+)').Groups[1].Value; Total = $total; Rows = $rows; Acts = $acts
                       Can = $(if ($total -gt 0 -and $acts -contains 'REPAIR') { '1' } else { '0' }); Pop = [regex]::Match($s, ' mendPop=(\d+)').Groups[1].Value; Raw = $s }
}
function ShipPage {
    $s = "$(S 'basepage')" -replace "[\r\n]+", ' '
    if ($s -notmatch '^basepage ships ') { return [pscustomobject]@{ Kind = 'other'; Sel = -1; Side = ''; Zoomable = ''; Zoom = $null; Yaw = $null; Offers = @() } }
    $h = KV (($s -split ' \[', 2)[0])
    [pscustomobject]@{ Kind = 'ships'; Sel = [int]$h.sel; Side = $h.side; Zoomable = $h.zoomable
                       Zoom = $(if ($h.zoom) { [double]$h.zoom } else { $null }); Yaw = $(if ($h.yaw) { [double]$h.yaw } else { $null })
                       Offers = @([regex]::Matches($s, '\[([^\]]*)\]') | ForEach-Object { $_.Groups[1].Value }) }
}
# A press (released 6 frames before anything else: a next press with no released frame between is one long hold to the game, no new edge),
# then up to $max frames for the page to show $want: $true when it did. The page's rows follow its total a few frames later: one condition holds both
function PressUntil([string]$b, [scriptblock]$want, [int]$max = 60) { Press $b 6; TryUntil $want $max 2 }
# One D-pad press, then up to 40 frames for the selection to move: $true when it moved
function PadStep([string]$dir, [scriptblock]$selOf) { $was = & $selOf; PressUntil $dir { (& $selOf) -ne $was } 40 }
# The D-pad down over every row once, a press past the last, then back up: the selections seen
function WalkRows([string]$id, [int]$n, [scriptblock]$selOf) {
    $seq = @(& $selOf)
    for ($i = 0; $i -lt $n - 1; $i++) { if (-not (PadStep 'Down' $selOf)) { break }; $seq += & $selOf }
    $past = PadStep 'Down' $selOf
    Check (($seq -join ' ') -eq ((0..($n - 1)) -join ' ') -and -not $past) "${id}: the D-pad down walks each of the $n rows once and stops at the last (sel $($seq -join ' '); a press past the last: $(& $selOf))"
    for ($i = 0; $i -lt $n -and (& $selOf) -gt 0; $i++) { $null = PadStep 'Up' $selOf }
    Check ((& $selOf) -eq 0) "${id}: the D-pad up walks back to the first row (sel $(& $selOf))"
}
# The repair row on HUD 2's own repair page (the dock pages on: h2_dockfill.h's repair lane, h2_dockhand.h MendStep): the same checks as
# the old page's, in its words (NAVIGATE, SELECT / DESELECT, SELECT ALL / DESELECT ALL, REPAIR); its REPAIR asks once (Y, then A CONFIRM)
function Row-RepairKit {
    L '  (HUD 2''s repair page stands: the kit form)'
    $r0 = KitRepair; $n = $r0.Rows.Count
    $sum = [int](($r0.Rows | Measure-Object Price -Sum).Sum)
    $healths = @($r0.Rows | ForEach-Object Health | Sort-Object) -join ' '
    Check ($n -eq 4 -and $healths -eq '0.3 0.4 0.5 0.6') "repair (kit): the page lists the four items the save damaged at their health ($n rows, health $healths)"
    Check ($r0.Can -eq '1' -and $r0.Total -eq $sum -and @($r0.Rows | Where-Object Tick -ne '1').Count -eq 0) "repair (kit): opened with every row selected, the total their sum ($($r0.Total) = $sum, can=$($r0.Can))"
    Check ($r0.Acts -contains 'NAVIGATE') "repair (kit): the D-pad's prompt says NAVIGATE ('$($r0.Acts -join ', ')')"
    $b0 = DockPage; Press 'RB' 90; $b1 = DockPage; Press 'LB' 90; $b2 = DockPage
    Check ($b0.Page -eq '4' -and $b1.Page -eq '4' -and $b2.Page -eq '4' -and $b2.Drawn -eq '1') "repair (kit): LB and RB step no room while the page is open (page $($b0.Page) -> $($b1.Page) -> $($b2.Page))"
    $s0 = (KitRepair).Sel; StickL 0.4 -0.5; $c1 = DockPage
    Check ($c1.Cursor -eq '2' -and (BField 'cursorShown') -eq '1' -and (KitRepair).Sel -eq $s0) "repair (kit): the left stick shows the cursor and walks no row (cursor $($c1.Cursor), row $s0 -> $((KitRepair).Sel))"
    WalkRows 'repair (kit)' $n { (KitRepair).Sel }
    $ok = PressUntil 'A' { $r = KitRepair; $r.Sel -eq 0 -and $r.Rows[0].Tick -eq '0' -and $r.Total -eq $sum - $r.Rows[0].Price }
    $r1 = KitRepair
    Check $ok "repair (kit): A deselects the row in hand, the total less its price ($sum -> $($r1.Total), row 0 `$$($r1.Rows[0].Price) tick=$($r1.Rows[0].Tick))"
    Check (TryUntil { (KitRepair).Acts -contains 'SELECT' } 60) "repair (kit): the prompt on an unselected row says SELECT ('$((KitRepair).Acts -join ', ')')"
    $ok = PressUntil 'A' { $r = KitRepair; $r.Rows[0].Tick -eq '1' -and $r.Total -eq $sum }
    Check $ok "repair (kit): A again selects it, the total whole again ($((KitRepair).Total), row 0 tick=$((KitRepair).Rows[0].Tick))"
    Check ((KitRepair).Acts -contains 'DESELECT') "repair (kit): on a selected row the prompt says DESELECT ('$((KitRepair).Acts -join ', ')')"
    $ok = PressUntil 'X' { $r = KitRepair; $r.Total -eq 0 -and @($r.Rows | Where-Object Tick -ne '0').Count -eq 0 }
    $r3 = KitRepair
    Check $ok "repair (kit): X deselects all (total $($r3.Total), ticks $(@($r3.Rows | ForEach-Object Tick) -join ''))"
    Check (($r3.Acts -contains 'SELECT ALL') -and -not ($r3.Acts -contains 'REPAIR')) "repair (kit): with none selected the prompts offer SELECT ALL and no REPAIR ('$($r3.Acts -join ', ')')"
    $ok = PressUntil 'X' { $r = KitRepair; $r.Total -eq $sum -and @($r.Rows | Where-Object Tick -ne '1').Count -eq 0 }
    $r4 = KitRepair
    Check ($ok -and $r4.Can -eq '1' -and ($r4.Acts -contains 'DESELECT ALL')) "repair (kit): X again selects all, DESELECT ALL and REPAIR offered (total $($r4.Total), '$($r4.Acts -join ', ')')"
    $cash0 = Cash
    $asked = PressUntil 'Y' { (KitRepair).Pop -ne '0' }
    Check ($asked -and ((KitRepair).Acts -contains 'CONFIRM') -and $cash0 -eq (Cash)) "repair (kit): Y asks once before it spends (pop $((KitRepair).Pop), '$((KitRepair).Acts -join ', ')', cash unchanged)"
    $null = PressUntil 'A' { (KitRepair).Pop -eq '0' }
    $done = TryUntil { (Cash) -ne $cash0 } 600 2
    $cash1 = Cash
    Check ($done -and $cash0 - $cash1 -eq $sum) "repair (kit): A CONFIRM repairs, the game charges the page's total (cash $cash0 -> $cash1, total $sum)"
    $null = TryUntil { (KitRepair).Rows.Count -eq 0 } 120
    $r5 = KitRepair
    Check ($r5.Rows.Count -eq 0) "repair (kit): after the repair the page lists nothing ($($r5.Rows.Count) rows, total $($r5.Total))"
}
function Row-Repair {
    L '--- repair (base_pages.ps1 Walk-Repair, the pad form: HUD 2''s repair page under the D-pad, A, X and Y held)'
    if ($script:DealerWhy) { throw "cannot judge: repair: $script:DealerWhy" }
    Load $dealerSave 2
    OpenSpot 'Equipment' 'IDS_NN_REPAIR_YOUR_SHIP' 'the repair page' { (RepairPage).Rows.Count -gt 0 -or (KitRepair).Rows.Count -gt 0 }
    Step 60
    if ((KitRepair).Rows.Count -gt 0) { Row-RepairKit; return }
    $r0 = RepairPage; $n = $r0.Rows.Count
    $sum = [int](($r0.Rows | Measure-Object Price -Sum).Sum)
    $healths = @($r0.Rows | ForEach-Object Health | Sort-Object) -join ' '
    Check ($n -eq 4 -and $healths -eq '0.3 0.4 0.5 0.6') "repair: the page lists the four items the save damaged at their health ($n rows, health $healths)"
    Check ($r0.Can -eq '1' -and $r0.Total -eq $sum -and @($r0.Rows | Where-Object Tick -ne '1').Count -eq 0) "repair: opened with every row ticked, the total their sum ($($r0.Total) = $sum, can=$($r0.Can))"
    WalkRows 'repair' $n { (RepairPage).Sel }
    $ok = PressUntil 'A' { $r = RepairPage; $r.Sel -eq 0 -and $r.Rows[0].Tick -eq '0' -and $r.Total -eq $sum - $r.Rows[0].Price }
    $r1 = RepairPage
    Check $ok "repair: A unticks the row under the focus, the total less its price ($sum -> $($r1.Total), row 0 `$$($r1.Rows[0].Price) tick=$($r1.Rows[0].Tick))"
    Check (TryUntil { HasPrompt (LaneItems) 'A SELECT' } 60) "repair: the prompt on an unselected row says A SELECT ('$(LaneItems)')"
    $ok = PressUntil 'A' { $r = RepairPage; $r.Rows[0].Tick -eq '1' -and $r.Total -eq $sum }
    Check $ok "repair: A again ticks it, the total whole again ($((RepairPage).Total), row 0 tick=$((RepairPage).Rows[0].Tick))"
    $ok = PressUntil 'X' { $r = RepairPage; $r.Total -eq 0 -and $r.Can -eq '0' -and @($r.Rows | Where-Object Tick -ne '0').Count -eq 0 }
    $r3 = RepairPage
    Check $ok "repair: X ticks none (total $($r3.Total), can=$($r3.Can), ticks $(@($r3.Rows | ForEach-Object Tick) -join ''))"
    Check (TryUntil { $p = LaneItems; (HasPrompt $p 'X SELECT ALL') -and -not (HasPrompt $p 'Y REPAIR') } 60) "repair: with none selected the prompts offer X SELECT ALL and no Y REPAIR ('$(LaneItems)')"   # (an empty bar is no pass)
    $ok = PressUntil 'X' { $r = RepairPage; $r.Total -eq $sum -and $r.Can -eq '1' -and @($r.Rows | Where-Object Tick -ne '1').Count -eq 0 }
    $r4 = RepairPage
    Check $ok "repair: X again ticks all (total $($r4.Total), can=$($r4.Can), ticks $(@($r4.Rows | ForEach-Object Tick) -join ''))"
    Check (TryUntil { HasPrompt (LaneItems) 'Y REPAIR' } 60) "repair: with rows ticked the prompts offer Y REPAIR ('$(LaneItems)')"
    $cash0 = Cash
    Check ((PressUntil 'Y' { Asked }) -and (Cash) -eq $cash0) "repair: Y asks before it spends (cash $cash0 -> $(Cash))"
    Step 30; Press 'A' 6
    $done = TryUntil { (Cash) -ne $cash0 } 600 2
    $cash1 = Cash
    Check ($done -and $cash0 - $cash1 -eq $sum) "repair: A CONFIRM repairs, the game charges the page's total (cash $cash0 -> $cash1, total $sum)"
    $null = TryUntil { (RepairPage).Rows.Count -eq 0 } 120
    $r5 = RepairPage
    Check ($r5.Rows.Count -eq 0 -and $r5.Can -eq '0') "repair: after the repair the page lists nothing and can mend nothing ($($r5.Rows.Count) rows, can=$($r5.Can))"
}
function Row-Ships {
    L '--- ships (base_pages.ps1 Walk-Ships, the pad form: HUD 2''s ship dealer under the D-pad, RS, RT and a tap of A)'
    if ($script:DealerWhy) { throw "cannot judge: ships: $script:DealerWhy" }
    Load $dealerSave 2
    OpenSpot 'ShipDealer' 'IDS_HOTSPOT_SHIPDEALER' 'the ship dealer' { (ShipPage).Offers.Count -gt 0 }
    Step 60
    $n = (ShipPage).Offers.Count
    if ($n -lt 2) { throw "cannot judge: ships: fewer than two offers ($n)" }
    $null = TryUntil { $script:laneNow = LaneItems; (HasPrompt $script:laneNow 'DR VIEW SHIP') -and (HasPrompt $script:laneNow 'A BUY SHIP') } 60
    Check ((HasPrompt $script:laneNow 'DR VIEW SHIP') -and (HasPrompt $script:laneNow 'A BUY SHIP')) "ships: the list's prompts offer DR VIEW SHIP and A BUY SHIP ('$($script:laneNow)')"
    WalkRows 'ships' $n { (ShipPage).Sel }
    $card = PressUntil 'Right' { (ShipPage).Side -eq '1' }
    Check $card "ships: D-pad right takes the focus to the ship's card (side=$((ShipPage).Side))"
    if ($card) {
        Check (TryUntil { HasPrompt (LaneItems) 'RS ROTATE' } 60) "ships: the card's prompts offer RS ROTATE ('$(LaneItems)')"
        # (a selection moves the view's zoom on its own: the readings before the stick when two 10 frames apart agree)
        $still = TryUntil { $a = ShipPage; Step 10; $b = ShipPage; $null -ne $a.Yaw -and $a.Yaw -eq $b.Yaw -and $a.Zoom -eq $b.Zoom } 600 2
        if (-not $still) { throw "cannot judge: ships: the ship's view never stood still (yaw $((ShipPage).Yaw), zoom $((ShipPage).Zoom))" }
        $y0 = (ShipPage).Yaw
        Set-FLPad -RX 1; try { $turned = TryUntil { (ShipPage).Yaw -ne $y0 } 120 1 } finally { Rest; Step 4 }
        Check $turned "ships: RS turns the ship (yaw $y0 -> $((ShipPage).Yaw))"
        if ((ShipPage).Zoomable -ne '1') { $cannot.Add('ships: RT zoom: this ship''s view is not zoomable'); L 'cannot judge: ships: RT zoom: not zoomable' }
        else {
            $z0 = (ShipPage).Zoom
            Set-FLPad -RT 1; try { $zoomed = TryUntil { (ShipPage).Zoom -ne $z0 } 120 1 } finally { Rest; Step 4 }
            Check $zoomed "ships: RT zooms the ship's view (zoom $z0 -> $((ShipPage).Zoom))"
        }
        Check (PressUntil 'Left' { (ShipPage).Side -eq '0' }) "ships: D-pad left takes the focus back to the list (side=$((ShipPage).Side))"
    }
    # the first offer this player can buy (base_pages.ps1 :1078-1082: ref=0), the D-pad to it
    $offers = (ShipPage).Offers
    $pick = -1; for ($i = 0; $i -lt $offers.Count -and $pick -lt 0; $i++) { if ($offers[$i] -match ' ref=0 ') { $pick = $i } }
    if ($pick -lt 0) { throw "cannot judge: ships: no offer this player can buy ($($offers -join ' | '))" }
    for ($i = 0; $i -lt $n -and (ShipPage).Sel -ne $pick; $i++) { $null = PadStep 'Down' { (ShipPage).Sel } }
    $c0 = Cash; $g0 = Gear
    if (-not $g0) { throw 'cannot judge: ships: the equipment list reads empty' }
    # A: the final stage (market_page.cpp Pad, the final stage's rules; market_screen.cpp:305 opens it on BUY SHIP), nothing bought
    $fin = PressUntil 'A' { (FinalPage).Kind -eq 'final' } 480; Step 10
    $f0 = FinalPage
    Check ($fin -and $f0.Stop -eq '1' -and (Cash) -eq $c0 -and (Gear) -eq $g0) "ships: A opens the final stage on BUY SHIP and buys nothing (page $(BKind), stop=$($f0.Stop), can=$($f0.Can), cash $c0 -> $(Cash))"
    if (-not $fin) { return }
    if ($f0.Can -ne '1') { throw "cannot judge: final: the player cannot buy this ship (can=$($f0.Can)): BUY SHIP is no stop" }
    $ask = PressUntil 'A' { Asked }; Step 30; Press 'B' 10
    Check ($ask -and -not (Asked) -and (FinalPage).Kind -eq 'final' -and (Cash) -eq $c0 -and (Gear) -eq $g0) "final: A on BUY SHIP asks, B CANCEL buys nothing and the page stays (asked $ask, page $(BKind), cash $c0 -> $(Cash))"
    # the three stops (the new ship 0, BUY SHIP 1, the dealer 2), the D-pad's left and right clamped at the ends
    $seq = @("$((FinalPage).Stopno)")
    foreach ($k in 'Left', 'Right', 'Right', 'Right', 'Left', 'Left') { $was = (FinalPage).Stopno; $null = PressUntil $k { (FinalPage).Stopno -ne $was } 30; $seq += "$k $((FinalPage).Stopno)" }
    Check (($seq -join ', ') -eq '1, Left 0, Right 1, Right 2, Right 2, Left 1, Left 0') "final: D-pad left and right walk the new ship, BUY SHIP and the dealer, held at the ends ($($seq -join ', '))"
    # X steps the five filters (base_pages.ps1 :1095-1103), back to the first
    $fs = @((FinalPage).Filter)
    for ($k = 0; $k -lt 5; $k++) { $was = (FinalPage).Filter; $null = PressUntil 'X' { (FinalPage).Filter -ne $was } 60; $fs += (FinalPage).Filter }
    $stepOk = $true; for ($k = 1; $k -lt $fs.Count; $k++) { if ($fs[$k] -eq '' -or[int]$fs[$k] -ne ([int]$fs[$k - 1] + 1) % 5) { $stepOk = $false } }
    Check ($stepOk -and $fs[0] -eq $fs[5]) "final: X steps the five filters one a press and comes round ($($fs -join ' '))"
    # on the weapons filter, the new ship's first row: A sells it to the dealer; the dealer's first row, A takes it back (no question: they undo each other)
    for ($k = 0; $k -lt 5 -and (FinalPage).Filter -ne '0'; $k++) { $was = (FinalPage).Filter; $null = PressUntil 'X' { (FinalPage).Filter -ne $was } 60 }
    $null = TryUntil { $a = (FinalPage); Step 30; "$a" -eq "$(FinalPage)" } 300 2   # (the rows are re-read a moment after a filter: basepage g_tradeWait)
    for ($k = 0; $k -lt 40 -and (FinalPage).Sel -gt 0; $k++) { $null = PadStep 'Up' { (FinalPage).Sel } }
    $f1 = FinalPage
    if ($f1.Side -ne '0' -or $f1.CanTrade -ne '1') { throw "cannot judge: final: nothing on the new ship's weapons filter to sell (side=$($f1.Side), sel=$($f1.Sel), canTrade=$($f1.CanTrade))" }
    $sold = PressUntil 'A' { (FinalPage).Theirs -gt $f1.Theirs } 300; Step 10
    Check $sold "final: A sells the row to the dealer (theirs $($f1.Theirs) -> $((FinalPage).Theirs))"
    if (-not $sold) { return }
    for ($k = 0; $k -lt 3 -and (FinalPage).Stopno -ne 2; $k++) { $was = (FinalPage).Stopno; $null = PressUntil 'Right' { (FinalPage).Stopno -ne $was } 30 }
    for ($k = 0; $k -lt 40 -and (FinalPage).Sel -gt 0; $k++) { $null = PadStep 'Up' { (FinalPage).Sel } }
    $f2 = FinalPage
    $back = PressUntil 'A' { (FinalPage).Theirs -lt $f2.Theirs } 300; Step 10
    Check ($f2.Stopno -eq 2 -and $back) "final: on the dealer's first row A takes it back (stop $($f2.Stopno), theirs $($f2.Theirs) -> $((FinalPage).Theirs))"
}
# The final stage's two lines (basepage.cpp Command: `basepage final stop= can= ... ` then the market's `basepage kind=7 side= ...`)
function FinalPage {
    $s = "$(S 'basepage')" -replace "[\r\n]+", ' '
    $m = [regex]::Match($s, '^basepage final stop=(\S+) can=(\S+) .*? basepage kind=\d+ side=(\d+) yours=(\d+) theirs=(\d+) sel=(-?\d+)(?: filter=(\S+) rowY=\S+ rowT=\S+ canTrade=(\S+))?')
    if (-not $m.Success) { return [pscustomobject]@{ Kind = 'other'; Stop = ''; Stopno = -1; Side = ''; Sel = -1; Yours = -1; Theirs = -1; Filter = ''; CanTrade = '' } }
    $g = $m.Groups
    [pscustomobject]@{ Kind = 'final'; Stop = $g[1].Value; Can = $g[2].Value; Side = $g[3].Value; Yours = [int]$g[4].Value; Theirs = [int]$g[5].Value; Sel = [int]$g[6].Value
                       Filter = $g[7].Value; CanTrade = $g[8].Value; Stopno = $(if ($g[1].Value -eq '1') { 1 } elseif ($g[3].Value -eq '0') { 0 } else { 2 }) }
}
function Row-Hollow { L '--- hollow (the drive''s own fail-closed test, never in the default rows: a row that judges nothing must fail)' }
function Row-Jettison {
    L '--- jettison (pad_page_moves.ps1 jettison: the jettison panel over INVENTORY is the pad''s)'
    Load 'SaveC706.fl' 2 'space'
    OpenInventory
    for ($i = 0; $i -lt 6 -and (NN).filter -ne '1'; $i++) { NextFilter }
    try { $null = StepUntil { (S 'visible JettisonButton') -match '^visible' } "the game's jettison button" 300 2 } catch { throw 'cannot judge: jettison: no ammunition to jettison in SaveC706' }
    $g0 = Gear
    Press 'Y' 0
    $null = StepUntil { (S 'visible JettisonAcceptButton') -match '^visible' } 'Y: the jettison panel' 480 2
    Step 30
    $m = Slider
    if (-not $m.Success -or [double]$m.Groups[3].Value -le [double]$m.Groups[2].Value) { throw "cannot judge: jettison: the quantity bar ($(S 'scroll JettisonQuantitySlider 0'))" }
    $p0 = [double]$m.Groups[1].Value
    Set-FLPad -RT 1; try { $null = StepUntil { (SliderPos) -ne $p0 } 'RT: the quantity moved' 240 2 } catch { }; Rest; Step 10
    $p1 = SliderPos
    Check ($p1 -ne $p0) "jettison: RT moves the panel's quantity ($p0 -> $p1)"
    Set-FLPad -LT 1; try { $null = StepUntil { (SliderPos) -ne $p1 } 'LT: the quantity moved' 240 2 } catch { }; Rest; Step 10
    $p2 = SliderPos
    Check ($p2 -ne $p1) "jettison: LT moves it back ($p1 -> $p2)"
    Press 'Right' 0; try { $null = StepUntil { (SliderPos) -ne $p2 } 'D-pad right: the quantity moved' 180 2 } catch { }
    $p3 = SliderPos
    Check ($p3 -ne $p2) "jettison: the D-pad moves the quantity ($p2 -> $p3)"
    Press 'Y' 0; try { $null = StepUntil { (SliderPos) -gt $p3 } 'Y: all' 180 2 } catch { }
    $p4 = SliderPos
    Set-FLPad -RT 1; Step 40; Rest; Step 10
    $p5 = SliderPos
    Check ($p4 -gt $p3 -and $p5 -eq $p4) "jettison: Y sets all ($p3 -> $p4; RT held after it: $p5, so $p4 is the last position)"
    Press 'B' 0
    $shut = $true; try { $null = StepUntil { (S 'visible JettisonAcceptButton') -notmatch '^visible' } 'B: the panel closed' 360 2 } catch { $shut = $false }
    Step 30
    $still = (NN).page -eq '2'
    CloseNN
    Step 60   # (the world runs again after the close: a jettison would show in the hold now)
    try { $null = StepUntil { (Gear) -eq $g0 } 'the hold as it was' 360 6 } catch { }
    $g1 = Gear
    Check ($shut -and $still -and $g1 -eq $g0) "jettison: B cancels the panel (closed=$shut, INVENTORY still open=$still, hold unchanged=$($g1 -eq $g0))"
}
function Row-Icons {
    L '--- icons (pad_page_moves.ps1 icons: each step''s view finds its rows sent for the first row it shows)'
    Load 'SaveC706.fl' 2 'space'
    OpenInventory
    $f0 = (NN).filter; $best = $f0; $bestN = [int](NN).items
    for ($i = 0; $i -lt 8; $i++) { NextFilter; $s = NN; if ($s.filter -eq $f0) { break }; if ([int]$s.items -gt $bestN) { $bestN = [int]$s.items; $best = $s.filter } }
    for ($i = 0; $i -lt 8 -and (NN).filter -ne $best; $i++) { NextFilter }
    $items = [int](NN).items
    if ($items -lt 8) { throw "cannot judge: icons: no list of 8 rows or more in SaveC706 (best: $items)" }
    $lag = { $m = [regex]::Match("$(S 'page')", ' send_lag=(\d+)'); if ($m.Success) { [int]$m.Groups[1].Value } else { $null } }
    $s0 = & $lag
    if ($null -eq $s0) { throw "cannot judge: icons: this build's ``page`` prints no send_lag=" }
    $moved = 0
    for ($i = 0; $i -lt $items - 1 -and $i -lt 12; $i++) { $was = (NN).itemSel; Press 'Down' 4; if ((NN).itemSel -ne $was) { $moved++ } }
    for ($i = 0; $i -lt $moved; $i++) { Press 'Up' 4 }
    $s1 = & $lag
    Check ($moved -ge 7 -and $s1 -eq $s0) "icons: every step's view found its rows sent for the first row it shows ($moved steps down and back over $items rows; send_lag $s0 -> $s1)"
    CloseNN
}

# ---- the rule rows (plan_050 unit 17): each net's readings and thresholds as its own (file:line beside each), waits in stepped frames
# A launch in stepped frames (flctl.rooms.ps1 Start-FLLaunch's path): the launch area if the room has no Launch, popups closed natively,
# the room's transition and the launch's docking camera skipped once each, until in flight
function LaunchStepped {
    RoomReady
    $hs = S 'hotspots'
    if ($hs -notmatch 'IDS_HOTSPOT_LAUNCH') {
        $area = @('Cityscape', 'Planetscape', 'Deck') | Where-Object { $hs -match "(?m)^$_\s" } | Select-Object -First 1
        if (-not $area) { throw "cannot judge: no launch area among the room's buttons" }
        GotoRoom $area
        if ((S 'hotspots') -notmatch 'IDS_HOTSPOT_LAUNCH') { throw 'cannot judge: no Launch button (launching not allowed here now)' }
    }
    $null = StepUntil { (S 'goto launch') -match '^clicked' } 'the Launch button' 120 6
    $st = @{ room = $false; cam = $false }
    $n = StepUntil {
        foreach ($b in 'MMOkButton', 'NavMapContinueButton') { if ((S "visible $b") -match '^visible') { $null = S "click $b"; return $false } }
        $s = S 'state'
        if (-not $st.cam -and $s -match 'mode=cutscene' -and $s -match 'camera=0x679634\b') { $null = S 'tap USER_CANCEL'; $st.cam = $true; return $false }
        if (-not $st.room -and $s -match 'mode=docked' -and (RoomLine) -match 'busy: (navbar|no navbar|scene)') { $null = S 'tap USER_CANCEL'; $st.room = $true; return $false }
        $s -match 'mode=(space|space-ui)\b'
    } 'flight after the launch' 3600 2
    L "  launched: in flight after $n frames"
}
function ShipReading([string]$key) { [double][regex]::Match("$(S 'ship')", "$key=(\S+)").Groups[1].Value }   # (throttle_after_launch.ps1:14 Get-Reading)
function Row-Throttle {
    L '--- throttle (throttle_after_launch.ps1: the throttle after a launch, a short press of USER_INC_THROTTLE)'
    Load 'SaveC701.fl' -1
    LaunchStepped
    $speed = ShipReading 'speed'; $throttle = ShipReading 'throttle'
    Check ($throttle -gt 0.99) "throttle: the throttle reads the ship's own after a launch ($throttle at $speed m/s) (throttle_after_launch.ps1:19)"
    $null = S 'fire USER_INC_THROTTLE 1'
    $low = $speed
    for ($i = 0; $i -lt 18; $i++) { Step 1; $low = [Math]::Min($low, (ShipReading 'speed')) }    # (0.3 s, :22)
    $null = S 'fire USER_INC_THROTTLE 0'
    for ($i = 18; $i -lt 120; $i++) { Step 1; $low = [Math]::Min($low, (ShipReading 'speed')) }  # (to 2 s, :24)
    Check ($low -gt $speed * 0.9) "throttle: a short press keeps the speed (lowest $low of $speed m/s) (throttle_after_launch.ps1:25)"
}
function Slide { $s = "$(S 'ship')"; [Math]::Max([Math]::Abs([double][regex]::Match($s, 'right=(-?[\d.]+)').Groups[1].Value), [Math]::Abs([double][regex]::Match($s, 'local vel: right=\S+ up=(-?[\d.]+)').Groups[1].Value)) }   # (strafe_release.ps1:15 Get-Slide)
function Row-Strafe {
    L '--- strafe (strafe_release.ps1: a held strafe ends with its release)'
    Load 'SaveC702.fl' -1 'space'
    L "  preset: $(S 'set pad_preset 1')"
    Set-FLPad -LX 0.01; Step 20; Rest; Step 20
    foreach ($t in @(@('left', -1, 0), @('up', 0, 1), @('down', 0, -1))) {   # (strafe_release.ps1:31-33)
        Set-FLPad -RX $t[1] -RY $t[2]
        $top = 0.0; for ($i = 0; $i -lt 15; $i++) { Step 6; $top = [Math]::Max($top, (Slide)) }   # (1.5 s sampled every 0.1 s, :18)
        Rest
        Step 150; $end = Slide   # (2.5 s after the release, :21)
        Check ($top -gt 5) "strafe: $($t[0]): the stick slides the ship (top $top m/s) (strafe_release.ps1:22)"
        Check ($end -lt 2) "strafe: $($t[0]): it stops after the release ($end m/s 2.5 s later) (strafe_release.ps1:23)"
    }
}
function Row-Apgroups {
    L '--- apgroups (ap_groups.ps1: with weapon_groups 2 the triggers hold their groups under the autopilot as in free flight)'
    Load 'SaveC702.fl' -1 'space'
    function Owners { "$(S 'owners')" }
    $was = [regex]::Match("$(S 'set weapon_groups')", 'weapon_groups=(\d+)')
    if (-not $was.Success) { throw 'cannot judge: apgroups: `set weapon_groups` reads no value (the row puts it back after)' }
    L "  $(S 'set weapon_groups 2') (was $($was.Groups[1].Value))"   # (:18)
    Set-FLPad -RY 0.6; Step 20; Rest; Step 20   # (:19, Wait-FLFramesPassed 20 each)
    L "  $("$(S 'ap start auto')" -replace '^(autopilot mode=\S+).*$', '$1')"   # (:20)
    Step 60   # (:21)
    L "  owners idle: $(Owners)"
    Set-FLPad -LT 1; Step 20   # (:23)
    $o = Owners; L "  LT held: $o"
    Check ($o -match 'GROUP2|GROUP_2|WEAPON_GROUP2') "apgroups: LT under the autopilot holds group 2 ($o) (ap_groups.ps1:26)"
    Check ($o -notmatch 'AFTERBURN') "apgroups: and not the afterburner (ap_groups.ps1:27)"
    Rest; Step 10
    Set-FLPad -RT 1; Step 20   # (:29)
    $o = Owners; L "  RT held: $o"
    Check ($o -match 'GROUP1|GROUP_1|WEAPON_GROUP1') "apgroups: RT under the autopilot holds group 1 ($o) (ap_groups.ps1:31)"
    Rest; Step 10
    L "  $("$(S 'ap stop')" -replace '^(autopilot mode=\S+).*$', '$1')"   # (:36)
    Step 30
    Set-FLPad -LT 1; Step 20   # (:38)
    $o = Owners; L "  LT after the hand-back: $o"
    Check ($o -match 'GROUP2|GROUP_2|WEAPON_GROUP2') "apgroups: handed back: LT still group 2 ($o) (ap_groups.ps1:39)"
    Rest; Step 5
    L "  $(S "set weapon_groups $($was.Groups[1].Value)") (put back: live only, as the net's game ends with it)"
}
# state_fixes.ps1's rows pause, rear and load (SaveC702 in flight, as the net deploys it, :35-37): its readers, line for line
function SfShip {
    $s = "$(S 'ship')"
    $p = [regex]::Match($s, 'speed=(\S+) pos=\((-?\d+),(-?\d+),(-?\d+)\)')
    $f = [regex]::Match($s, 'forward=\((\S+?),(\S+?),(\S+?)\) throttle=(\S+)')
    if (-not $p.Success -or -not $f.Success) { throw "cannot judge: state_fixes: ``ship`` reads no position or heading ($s)" }
    [pscustomobject]@{ Pos = [double[]]($p.Groups[2].Value, $p.Groups[3].Value, $p.Groups[4].Value); Fwd = [double[]]($f.Groups[1].Value, $f.Groups[2].Value, $f.Groups[3].Value) }
}   # (state_fixes.ps1:22-28 Ship)
function SfDeg([double[]]$a, [double[]]$b) { [Math]::Acos([Math]::Max(-1, [Math]::Min(1, $a[0] * $b[0] + $a[1] * $b[1] + $a[2] * $b[2]))) * 57.29578 }   # (:29)
function SfCamera { [regex]::Match("$(S 'state')", 'camera=(\S+)').Groups[1].Value }   # (:30)
function SfClock { $m = [regex]::Match("$(S 'gameclock')", 'gameclock (\S+)'); if (-not $m.Success) { throw 'cannot judge: state_fixes: `gameclock` reads no time' }; [double]$m.Groups[1].Value }   # (:31)
function SfStart { Load 'SaveC702.fl' -1 'space'; Rest; Set-FLPad -LX 0.01; Step 20; Rest; Step 20 }   # (:37-38, Settle = 20 frames)
function Row-Sfpause {
    L '--- sfpause (state_fixes.ps1 pause: game time stands still under the pause, the game''s own dt runs on)'
    SfStart
    $null = S 'tap USER_PAUSE'
    $null = StepUntil { "$(S 'state')" -match 'paused=1' } 'paused' 600 3   # (:42, 10 s)
    $a = SfClock; Step 72; $b = SfClock   # (1200 ms, :43)
    Check ([Math]::Abs($b - $a) -lt 0.05) "sfpause: game time stands still under the pause ($a -> $b over 72 frames) (state_fixes.ps1:44)"
    $null = S 'tap USER_PAUSE'
    $null = StepUntil { "$(S 'state')" -match 'paused=0' } 'resumed' 600 3   # (:46)
    $a = SfClock; Step 30; $b = SfClock   # (500 ms, :47)
    Check ($b - $a -gt 0.2) "sfpause: and moves again after it ($a -> $b over 30 frames) (state_fixes.ps1:48)"
}
function Row-Sfrear {
    L '--- sfrear (state_fixes.ps1 rear: the autopilot turns with the rear view held on the pad)'
    SfStart
    $chase = SfCamera
    $a = SfShip; $side = [double[]]($a.Fwd[2], 0, -$a.Fwd[0])
    $g = 0..2 | ForEach-Object { [Math]::Round($a.Pos[$_] + 40000 * $side[$_]) }   # (:32 Sideways)
    $b = SfShip
    $r = "$(S "ap start goto $($g -join ' ')")"
    if ($r -match '^refused|unknown mode') { throw "cannot judge: sfrear: the goto refused ($r)" }
    Set-FLPad -Buttons @('RS'); Step 42   # (700 ms, :56)
    $rear = SfCamera
    Step 300   # (Settle 300, :58)
    $c = SfShip
    $deg = [Math]::Round((SfDeg $b.Fwd $c.Fwd))
    Check ($rear -ne $chase) "sfrear: RS held is the rear view ($chase -> $rear) (state_fixes.ps1:60)"
    Check ($deg -gt 45) "sfrear: the autopilot turned through it ($deg deg) (state_fixes.ps1:61)"
    Rest; Step 20; $null = S 'ap stop'; Step 100
}
function Row-Sfload {
    L '--- sfload (state_fixes.ps1 load: a load stops the objective mode and any running mode and reads the save''s mode)'
    SfStart
    $s = "$(S 'ap start objective')"
    Step 60
    $ap = "$(S 'ap status')"
    L "  $($s -replace '^(\S+ mode=\S+).*$', '$1') | $(($ap -split "`n")[0] -replace '^(autopilot mode=\S+ tactic=\S+ objective=\S+).*$', '$1')"
    Check ($ap -notmatch 'objective=off') "sfload: the objective mode is on before the load (state_fixes.ps1:70)"
    # (the log's length before the load: on a world driven again its last 400 lines may hold an earlier drive's session line)
    $p = Join-Path $exeDir 'FLController.log'
    $fs = [IO.FileStream]::new($p, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try { $before = $fs.Length } finally { $fs.Dispose() }
    Load 'SaveC705.fl' -1 'space'   # (Load-FLSave, :71; this drive's Load holds the engine again after it)
    Step 30   # (Settle 60 with Load's own 30, :72)
    $after = "$(S 'ap status')"
    $mode = [regex]::Match($after, 'mode=(\S+)').Groups[1].Value
    Check ($mode -eq 'off') "sfload: a load stopped the running mode ($mode) (state_fixes.ps1:75)"
    Check ($after -match 'objective=off') "sfload: and the objective mode (state_fixes.ps1:76)"
    Step 200
    $m2 = [regex]::Match("$(S 'ap status')", 'mode=(\S+)').Groups[1].Value
    Check ($m2 -eq 'off') "sfload: nothing flies the new game unasked ($m2 after 200 frames) (state_fixes.ps1:78)"
    $fixture = [IO.Path]::GetFileNameWithoutExtension((Resolve-FLFixture 'SaveC705.fl')).ToLower()   # (:79)
    # (the copy's log written since the load (the net: its last 400 lines, :80); read shared: the held game keeps it open for writing)
    $fs = [IO.FileStream]::new($p, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try { if ($fs.Length -lt $before) { $before = 0 }; $null = $fs.Seek($before, [IO.SeekOrigin]::Begin); $rd = [IO.StreamReader]::new($fs); $lines = $rd.ReadToEnd() -split "`r?`n" } finally { $fs.Dispose() }
    $line = @($lines | Where-Object { $_ -match "session: .*$fixture" }) | Select-Object -Last 1
    Check ([bool]$line) "sfload: the session read the save with no menu on the way ($line) (state_fixes.ps1:81)"
}
if (-not ('FLKeyWin' -as [type])) { Add-Type -Name FLKeyWin -Namespace '' -MemberDefinition '[DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);' }
function Row-Owner {
    L '--- owner (input_owner.ps1: who owns the input in flight, its lines against the net''s pinned reference)'
    Load 'SaveC702.fl' -1 'space'
    $said = [Collections.Generic.List[string]]::new()   # (never $out: variables ignore case, $Out is the run folder)
    function Note([string]$line) { $said.Add($line); L "  $line" }
    function Held { (((S 'state') -split "`n" | Where-Object { $_ -match '^held:' }) -replace '^held:\s*', '' -split ' ' | Where-Object { $_ } | Sort-Object) -join ' ' }
    function Mode { (Get-FLAutopilot).Mode }
    function ApTime { (Get-FLAutopilot).Time }
    function Settle { Step 20 }   # (Wait-FLFramesPassed 20, input_owner.ps1:20)
    # the net's walk, line for line (input_owner.ps1:29-85)
    Clear-FLPad
    Set-FLPad -LX 0.01; Settle; Clear-FLPad; Settle
    Note "start: mode $(Mode), held [$(Held)]"
    $null = S 'ap start hold'; Settle
    Note "ap hold: mode $(Mode), held [$(Held)]"
    Set-FLPad -RT 1; Settle
    Note "ap + RT: held [$(Held)]"
    Set-FLPad -LT 1; Settle
    Note "ap + LT: held [$(Held)]"
    L "  $(S 'owners') (not in the compare)"
    Set-FLPad -Buttons @('RB'); Step 90; Settle   # (1.5 s past the dispatcher's hold time, :43; the dispatcher counts dt, fixeddt's)
    Note "ap + RB held: held [$(Held)]"
    Set-FLPad; Settle
    Note "ap, pad let go: held [$(Held)]"
    Set-FLPad -LX 0.1; Settle
    Note "ap, small stick: mode $(Mode)"
    Set-FLPad -LX 1; Settle
    Note "hand-back by the left stick: mode $(Mode), held [$(Held)]"
    Clear-FLPad; Settle
    $null = S 'ap start hold'; Settle
    Set-FLPad -RX 1; Settle
    Note "hand-back by the right stick: mode $(Mode), held [$(Held)]"
    Clear-FLPad; Settle
    # (a posted key on the game's own key path, as the net, :59-62: the hidden engine's own window, as `engine state` names it, e0_probe.ps1:118)
    $wm = [regex]::Match("$(S 'engine state')", 'window ([0-9A-Fa-f]+) visible=')
    $game = if ($wm.Success) { [IntPtr][Convert]::ToInt64($wm.Groups[1].Value, 16) } else { [IntPtr]::Zero }
    if ($game -eq [IntPtr]::Zero) { throw 'cannot judge: owner: the hidden game window''s handle is not known (`engine state` names none; key K is posted to it)' }
    [void][FLKeyWin]::PostMessage($game, 0x100, [IntPtr]0x4B, [IntPtr]0x00250001)
    [void][FLKeyWin]::PostMessage($game, 0x101, [IntPtr]0x4B, [IntPtr]0xC0250001)
    Settle
    $m = Mode
    Note "key K: mode $(if ($m -eq 'off') { 'off' } else { 'on' })"
    if ($m -ne 'off') {
        Set-FLPad -LY 1; Settle
        Note "the pad takes a keyboard start back: mode $(Mode), held [$(Held)]"
        Clear-FLPad; Settle
    }
    $null = S 'ap start hold'; Settle
    $t0 = ApTime; Step 30
    Note "gate check, ap time moves: $((ApTime) -gt $t0)"
    $null = S 'ui options open'; Settle
    $t1 = ApTime; Step 40
    Note "the page open: ap time moves: $((ApTime) -gt $t1), mode $(Mode)"
    $null = S 'ui options close'; Settle; Settle
    $t2 = ApTime; Step 30
    Note "the page closed: ap time moves: $((ApTime) -gt $t2)"
    $null = S 'set enabled 0'; Settle
    $t3 = ApTime; Step 40
    Note "enabled 0: ap time moves: $((ApTime) -gt $t3), mode $(Mode)"
    $null = S 'set enabled 1'; Settle
    $t4 = ApTime; Step 30
    Note "enabled 1: ap time moves: $((ApTime) -gt $t4)"
    $null = S 'ap stop'; Settle
    Note "ap stop: mode $(Mode), held [$(Held)]"
    Clear-FLPad
    $said | Set-Content -LiteralPath (Join-Path $Out 'owner.txt')
    # the net's judge (input_owner.ps1:90-92: Compare-Object against a named run's lines), line by line, against a fixed reference: the net's
    # run p11e (research\experience\runs\input_owner\p11e.txt, 5 Nov 2026, build 1AB0CB3541E4ABFE, sha256 c065368b...cd06d7), its 17 lines held
    # here so no newer file in that untracked folder moves the reference (p11e_a.txt is byte-equal; p11b.txt differs only in "the page open")
    $want = @('start: mode off, held []', 'ap hold: mode hold, held []', 'ap + RT: held [USER_FIRE_WEAPONS]', 'ap + LT: held [USER_AFTERBURN]',
              'ap + RB held: held [USER_LAUNCH_TORPEDOS]', 'ap, pad let go: held []', 'ap, small stick: mode hold',
              'hand-back by the left stick: mode off, held [USER_MANEUVER_SLIDE_EVADE_RIGHT]', 'hand-back by the right stick: mode off, held []',
              'key K: mode on', 'the pad takes a keyboard start back: mode off, held []', 'gate check, ap time moves: True',
              'the page open: ap time moves: True, mode hold', 'the page closed: ap time moves: True', 'enabled 0: ap time moves: False, mode hold',
              'enabled 1: ap time moves: True', 'ap stop: mode off, held []')
    L "  against the pinned reference p11e ($($want.Count) lines)"
    Check ($said.Count -eq $want.Count) "owner: as many lines as the net's p11e ($($said.Count) / $($want.Count))"
    for ($i = 0; $i -lt [Math]::Max($said.Count, $want.Count); $i++) {
        $a = if ($i -lt $said.Count) { $said[$i] } else { '(none)' }; $b = if ($i -lt $want.Count) { $want[$i] } else { '(none)' }
        Check ($a -eq $b) "owner: line $($i + 1) '$a'$(if ($a -ne $b) { " (the net's: '$b')" })"
    }
}
# pad_toggles.ps1's rows (SaveC702 in flight; docked, docked0 on SaveC701): its readers, line for line (:17-20), its settings set as it
# sets them and put back to the copy's values after (live only: the net's game ends with them)
function PtBurner { [regex]::Match("$(S 'hudinfo')", 'afterburner (\d)').Groups[1].Value -eq '1' }
function PtHeld { (("$(S 'state')" -split "`n" | Where-Object { $_ -match '^held:' }) -replace '^held:\s*', '') }
function PtFilter { [regex]::Match("$(S 'bases')", 'gameFilter=(-?\d+)').Groups[1].Value }
function PtSet([string]$key, [string]$v) {
    $was = [regex]::Match("$(S "set $key")", "$key=(\S+)")
    if (-not $was.Success) { throw "cannot judge: pad_toggles: ``set $key`` reads no value (the row puts it back after)" }
    L "  $(S "set $key $v") (was $($was.Groups[1].Value))"
    $was.Groups[1].Value
}
function PtTap([string]$b, [int]$after) { Set-FLPad -Buttons @($b); Step 2; Rest; Step (2 + $after) }   # (Press-FLPad: 2 frames down, 2 up, flctl.core.ps1:310)
function PtStart { Load 'SaveC702.fl' -1 'space'; Rest; Set-FLPad -LX 0.01; Step 20; Rest; Step 20 }   # (:49)
function Row-Ptlatch {
    L '--- ptlatch (pad_toggles.ps1 boost, rear: the pad''s latches follow the game)'
    PtStart
    $tog = PtSet 'holds_as_toggles' '1'   # (:48)
    $wg = PtSet 'weapon_groups' '2'   # (:51)
    try {
        PtTap 'LS' 10
        Check (PtBurner) "ptlatch: boost: LS starts the afterburner (pad_toggles.ps1:53)"
        $n = StepUntil { -not (PtBurner) } 'the thrust energy out' 1800 3   # (30 s, :54)
        Step 60
        $h = PtHeld
        Check ($h -notmatch 'USER_AFTERBURN') "ptlatch: boost: the energy out after $n frames, the latch went with it: held [$h] (pad_toggles.ps1:56)"
        Step 360   # (6 s: the energy back in part, :57)
        PtTap 'LS' 20
        Check (PtBurner) "ptlatch: boost: one press starts it again (pad_toggles.ps1:59)"
        PtTap 'LS' 20
        $h = PtHeld
        Check (-not (PtBurner) -and $h -notmatch 'USER_AFTERBURN') "ptlatch: boost: the next press stops it, as a toggle: held [$h] (pad_toggles.ps1:61)"
        L "  $(S 'set weapon_groups 0')"   # (the rear row's, :70)
        $chase = SfCamera
        Set-FLPad -Buttons @('RS'); Step 42; Rest; Step 20   # (700 ms held, :72)
        $rear = SfCamera
        Check ($rear -ne $chase) "ptlatch: rear: RS held starts the rear view ($chase -> $rear) (pad_toggles.ps1:74)"
        Step 90
        $h = PtHeld
        Check ($h -match 'REARVIEW') "ptlatch: rear: the latch stands while the game's view does: held [$h] (pad_toggles.ps1:76)"
        $null = S 'tap USER_AUTO_TURRET'; Step 30
        $null = S 'tap USER_AUTO_TURRET'; Step 90
        $cam = SfCamera; $h = PtHeld
        Check ($cam -eq $chase) "ptlatch: rear: turret view on and off ended the rear view ($cam) (pad_toggles.ps1:79)"
        Check ($h -notmatch 'REARVIEW') "ptlatch: rear: the latch went with it: held [$h] (pad_toggles.ps1:80)"
        Set-FLPad -Buttons @('RS'); Step 42; Rest; Step 20
        $cam = SfCamera
        Check ($cam -eq $rear) "ptlatch: rear: one hold starts it again ($cam) (pad_toggles.ps1:82)"
        Set-FLPad -Buttons @('RS'); Step 42; Rest; Step 20
    } finally { Rest; $null = S "set weapon_groups $wg"; $null = S "set holds_as_toggles $tog" }
}
function Row-Ptrs {
    L '--- ptrs (pad_toggles.ps1 rs: the pad''s RS click finds a target)'
    PtStart
    $tog = PtSet 'holds_as_toggles' '1'   # (:48)
    try {
        L "  spawn: $(S "spawn $(Resolve-FLNpc 'fc_lr_pi_fighter_d1') player 3 1500")"   # (:88)
        Step 200
        Set-FLPad -LX 0.01; Step 20; Rest; Step 20
        PtTap 'RS' 150   # (a tap is delivered when the double tap's window closes, :92)
        $t = [regex]::Match("$(S 'pilot')", 'target=(\d+)').Groups[1].Value
        Check ($t -and $t -ne '0') "ptrs: the pad's RS click finds a target ($t) (pad_toggles.ps1:94)"
    } finally { L "  $(S 'spawn clear')"; $null = S "set holds_as_toggles $tog" }
}
function Row-Ptfilter {
    L '--- ptfilter (pad_toggles.ps1 inventory, inventory0, docked, docked0: the game''s answer to a filter request)'
    PtStart
    $tog = PtSet 'holds_as_toggles' '1'   # (:48)
    $style = PtSet 'hud_style' '2'   # (the net's deployed style; the rows set theirs, :102)
    function OpenInv([string]$what) { $null = S 'tap USER_INVENTORY'; $null = StepUntil { (Get-FLMode) -eq 'space-ui' } $what 900 3; Step 60 }   # (:37-41)
    function CloseInv { $null = S 'tap USER_INVENTORY'; $null = StepUntil { (Get-FLMode) -eq 'space' } 'the window closed' 900 3; Step 200 }   # (:42-46)
    try {
        foreach ($r in @(@('inventory', 2, 'Right', 'D-pad right'), @('inventory0', 0, 'X', 'X'))) {   # (:98-130)
            $tag = $r[0]; $button = $r[2]; $how = $r[3]
            L "  ${tag}: $(S "set hud_style $($r[1])")"
            OpenInv "the inventory ($tag)"
            $names = @("$(S 'uiitems')" -split "`n" | Where-Object { $_ -match '^\s*Filter_' } | ForEach-Object { ($_.Trim() -split '\s+')[0] })
            L "  filters: $($names -join ' ')"
            Check ($names.Count -ge 2) "ptfilter: ${tag}: the window has its filters in flight (pad_toggles.ps1:106)"
            $before = PtHeld
            $seen = @{}; $first = PtFilter
            foreach ($i in 1..$names.Count) { PtTap $button 20; $seen[(PtFilter)] = 1 }   # (Walk-Filters, :27-35)
            Check ($seen.Count -eq $names.Count) "ptfilter: ${tag}: $how reaches every filter of the game's ($($seen.Keys -join ' ')) (pad_toggles.ps1:33)"
            Check ((PtFilter) -eq $first) "ptfilter: ${tag}: and comes round to where it started ($first), no press dead (pad_toggles.ps1:34)"
            Check ((PtHeld) -eq $before -and (Get-FLMode) -eq 'space-ui') "ptfilter: ${tag}: $how does nothing else: the window stays, no command held (pad_toggles.ps1:110)"
            if ($button -eq 'Right') {
                $was = [int](PtFilter); PtTap 'Left' 20
                $now = PtFilter
                Check ([int]$now -eq ($was + $names.Count - 1) % $names.Count) "ptfilter: ${tag}: D-pad left steps back ($was -> $now) (pad_toggles.ps1:113)"
                PtTap 'Right' 20
            }
            Check ("$(S 'bases')" -match 'FILTER') "ptfilter: ${tag}: the prompt bar says so (pad_toggles.ps1:116)"
            CloseInv
            OpenInv "the inventory again ($tag)"
            $was = PtFilter
            PtTap $button 20
            $now = PtFilter
            Check ($now -ne $was) "ptfilter: ${tag}: a reopened window: the first $how moves it ($was -> $now) (pad_toggles.ps1:123)"
            $null = S 'tap USER_INVENTORY'; Step 90
            $null = S 'set hud_style 2'
        }
        Load 'SaveC701.fl' -1   # (the net's second deploy, docked, :128-133)
        foreach ($r in @(@('docked', 2, 'Right', 'D-pad right'), @('docked0', 0, 'X', 'X'))) {   # (:134-152)
            $tag = $r[0]; $button = $r[2]; $how = $r[3]
            L "  ${tag}: $(S "set hud_style $($r[1])")"
            $null = S 'tap USER_INVENTORY'
            $null = StepUntil { (PtFilter) -ne '-1' } "the docked inventory ($tag)" 900 3
            Step 60
            $seen = @{}
            foreach ($i in 1..5) { PtTap $button 20; $seen[(PtFilter)] = 1 }
            Check ($seen.Count -ge 4) "ptfilter: ${tag}: $how steps the game's filters ($($seen.Keys -join ' ')) (pad_toggles.ps1:143)"
            Check ("$(S 'bases')" -match 'FILTER') "ptfilter: ${tag}: the prompt bar says so (pad_toggles.ps1:144)"
            $null = S 'tap USER_INVENTORY'
            $null = StepUntil { (PtFilter) -eq '-1' } "the docked inventory closed ($tag)" 900 3
            Step 90
            $null = S 'set hud_style 2'
        }
    } finally { Rest; $null = S "set hud_style $style"; $null = S "set holds_as_toggles $tog" }
}
function Row-Godmode {
    L '--- godmode (godmode_damage.ps1: `godmode on|off` in force at once: the menu, the load''s login, off and on while flying)'
    function GSelf { $s = "$(S 'ai self')"; if ($s -match 'hull=([\d.]+).*shield=(-?[\d.]+)') { return @([double]$Matches[1], [double]$Matches[2]) }; @(-1.0, -1.0) }   # (:28)
    function GHits { $s = "$(S 'cue status')"; if ($s -match 'game_hits=(\d+)') { return [int]$Matches[1] }; -1 }   # (:29)
    # (Watch, :32-43: hull, shield and the game's hit count every 0.25 s = 15 frames until $until or $frames pass)
    function GWatch([string]$phase, [int]$frames, [scriptblock]$until) {
        $o = [Collections.Generic.List[object]]::new()
        for ($n = 0; $n -le $frames; $n += 15) {
            $s = GSelf; $r = [pscustomobject]@{ T = [Math]::Round($n / 60, 2); Hull = $s[0]; Shield = $s[1]; Hits = (GHits) }
            $o.Add($r)
            if ($until -and (& $until $r)) { break }
            Step 15
        }
        , $o.ToArray()
    }
    # M: the main menu before any load (:69-82): only a world at its main menu can show it (this row runs first in the drive's order)
    $mode = Get-FLMode
    L "  M mode: $mode"
    if ($mode -ne 'menu') { throw "cannot judge: godmode: phase M needs the world at its main menu before any load (mode $mode): drive this row on a world just started" }
    L "  hold (the menu's frames stepped, as Load holds after a load): $($script:c.Hold())"
    $was = "$(S 'godmode status')"; L "  M before: $was"
    foreach ($v in 'off', 'on') {
        $r = "$(S "godmode $v")"; L "  M godmode: $r"
        $ok = $r -match "^godmode $v \(damage scale ([\d.]+) sent\)"
        $want = if ($ok) { $Matches[1] } else { '?' }
        Check ($ok -and ($v -eq 'off') -eq ([double]$(if ($ok) { $want } else { 0 }) -gt 0)) "godmode: M: godmode $v in the main menu is sent ($r) (godmode_damage.ps1:78)"
        Step 10
        $s = "$(S 'godmode status')"
        Check ($s -match "^godmode $v, server scale $([regex]::Escape($want))$") "godmode: M: the server holds $want 10 frames later ($s) (godmode_damage.ps1:81)"
    }
    try {
        # A: the flag set in the menu, the save loaded (the login sends 0) (:85-96)
        Load 'SaveC702.fl' -1 'space'
        $r = "$(S 'godmode status')"
        Check ($r -match '^godmode on, server scale 0\.00$') "godmode: A: after the load the server holds the login's scale 0 ($r) (godmode_damage.ps1:88)"
        L "  spawn: $(S "spawn $(Resolve-FLNpc 'fc_lr_pi_fighter_d1') player 4 300")"   # (:53 Spawn)
        $h0 = GHits
        $a = GWatch 'A' 2700 { param($o) $o.Hits -ge $h0 + 10 }   # (PhaseSec 45)
        $aHits = $a[-1].Hits - $h0
        $aLow = ($a | ForEach-Object { [Math]::Min($_.Hull, $(if ($_.Shield -ge 0) { $_.Shield } else { 1 })) } | Measure-Object -Minimum).Minimum
        L "  A: $aHits game hits in $($a[-1].T) s, lowest hull/shield $aLow"
        Check ($aHits -gt 0) "godmode: A: the fighters hit the player ($aHits game hit reports) (godmode_damage.ps1:95)"
        Check ($aLow -ge 0.999) "godmode: A: godmode from the load takes no damage (lowest $aLow) (godmode_damage.ps1:96)"
        # B: off while flying (:99-108)
        $r = "$(S 'godmode off')"; L "  B godmode: $r"
        $ok = $r -match 'damage scale ([\d.]+) sent\)' -and [double]$Matches[1] -gt 0; $want = if ($ok) { $Matches[1] } else { '?' }
        Check $ok "godmode: B: godmode off sends a damage scale above 0 ($r) (godmode_damage.ps1:101)"
        $hB = GHits; $s0 = GSelf
        $b = GWatch 'B' 2700 { param($o) $o.Hull -ge 0 -and ($o.Hull -lt $s0[0] - 0.05 -or ($o.Shield -ge 0 -and $o.Shield -lt $s0[1] - 0.2) -or $o.Hull -lt 0.5) }
        $first = $b | Where-Object { $_.Hull -lt $s0[0] - 0.005 -or ($_.Shield -ge 0 -and $_.Shield -lt $s0[1] - 0.005) } | Select-Object -First 1
        L "  B: $($b[-1].Hits - $hB) game hits in $($b[-1].T) s; first loss at $(if ($first) { "$($first.T) s (hull $($first.Hull) shield $($first.Shield))" } else { 'never' })"
        Check ($null -ne $first) "godmode: B: godmode off while flying: shield or hull falls under fire (godmode_damage.ps1:106)"
        $s = "$(S 'godmode status')"
        Check ($s -match "^godmode off, server scale $([regex]::Escape("$want"))$") "godmode: B: the server holds $want ($s) (godmode_damage.ps1:108)"
        # C: on while flying, no further fall (:111-127)
        $r = "$(S 'godmode on')"; L "  C godmode: $r"
        Check ($r -match 'damage scale 0\.00 sent\)') "godmode: C: godmode on sends the damage scale 0 ($r) (godmode_damage.ps1:113)"
        Step 18   # (300 ms: a shot already in flight, :114)
        $hC = GHits
        $c = GWatch 'C' 900 $null   # (15 s)
        $cHits = $c[-1].Hits - $hC
        $drop = 0.0
        for ($i = 1; $i -lt $c.Count; $i++) {
            $drop = [Math]::Max($drop, $c[$i - 1].Hull - $c[$i].Hull)
            if ($c[$i].Shield -ge 0) { $drop = [Math]::Max($drop, $c[$i - 1].Shield - $c[$i].Shield) }
        }
        L "  C: $cHits game hits in $($c[-1].T) s, largest fall between samples $drop"
        $s = "$(S 'godmode status')"
        Check ($s -match '^godmode on, server scale 0\.00$') "godmode: C: the server holds 0 ($s) (godmode_damage.ps1:125)"
        if ($cHits -le 0) { throw 'cannot judge: godmode: no hit came in phase C (the net: NOT EXERCISED, :126)' }
        Check ($drop -lt 0.005) "godmode: C: godmode on while flying: no fall under $cHits hits (largest $drop) (godmode_damage.ps1:126)"
    } finally {
        L "  clear: $(S 'spawn clear')"
        if ($was -match '^godmode off') { L "  put back: $(S 'godmode off')" }   # (the copy's own state before the row)
    }
}
function Row-Nnpause {
    L '--- nnpause (nn_pages.ps1 the world-pause rule: a NeuroNet page pauses the world in space only; closed, it runs)'
    # (the pages by the game's commands, the page and strip ids: nn_pages.ps1:101-102; USER_* as the drive's OpenNN opens them)
    $words = @(@('LOG', 'USER_STORY_STAR', '1', '0x67'), @('INVENTORY', 'USER_INVENTORY', '2', '0x66'), @('STATUS', 'USER_PLAYER_STATS', '3', '0x65'), @('INFO', 'USER_HELP', '4', '0x6a'))
    foreach ($place in @(@('space', 'SaveC702.fl'), @('docked', 'SaveC701.fl'))) {
        Load $place[1] -1 $place[0]
        $mode0 = Get-FLMode
        foreach ($w in $words) {
            $word = $w[0]
            $null = S "tap $($w[1])"
            if (-not (TryUntil { (NN).page -eq $w[2] -and (Strip).open -eq $w[3] } 240 2)) {   # (a press during a slide is lost: sent once again, nn_pages.ps1:505)
                L "  ${word}: the game dropped the command (a slide): sent again"; $null = S "tap $($w[1])"
                $null = StepUntil { (NN).page -eq $w[2] -and (Strip).open -eq $w[3] } "$word's page in $($place[0])" 600 2
            }
            # (Wait-Tab, nn_pages.ps1:142-151: the strip standing, nothing held; STATUS: the server's answer in, the pause after it)
            $null = StepUntil { $s = Strip; $n = NN; $s.standing -eq '1' -and $s.held -eq '0x0' -and ($word -ne 'STATUS' -or ([int]$n.reps -gt 0 -and $n.s0)) } "$word's page standing" 1200 2
            Step 4   # (Settle, :141)
            $want = if ($place[0] -eq 'space') { '1' } else { '0' }   # (nn_pages.ps1:251)
            $p = (NN).paused
            Check ($p -eq $want) "nnpause: $($place[0]) ${word}: the world is $(if ($want -eq '1') { 'paused in space' } else { 'running docked' }) under the page (paused=$p) (nn_pages.ps1:252)"
            # (the net presses B after Check-Common's reads and its frame, each read a frame at 1x: tens of frames after the page stands;
            # a press 4 frames after it can fall in the window's slide, which the game drops: seen 18 Dec, one close in two drives)
            Step 30
            Press 'B' 0   # (the pad form closes with B, nn_pages.ps1:551)
            $null = StepUntil { $s = Strip; $s.standing -eq '0' -and $s.open -eq '0x0' -and (NN).page -eq '0' } 'the NeuroNet closed' 900 2   # (:552)
            $null = StepUntil { (Get-FLMode) -eq $mode0 } "back to $mode0" 900 3   # (:553)
            Step 20   # (Settle)
            $p = (NN).paused
            Check ($p -eq '0') "nnpause: $($place[0]) ${word}: closed: the strip and the page are gone, the game back in $mode0, the world running (paused=$p) (nn_pages.ps1:556)"
            Step 60   # (the window's slide away before the next command)
        }
    }
}
# The top-level controls as HUD 2's hiding reads them: name, whether drawn (bit 1), what is done with it
function HudRoots {
    foreach ($m in [regex]::Matches("$(S 'hud2 tree roots')", '(?m)^[0-9A-F]{8} vt=[0-9A-F]{8} state=([0-9A-F]{2}) (\S*) +(\S[^\r\n]*?)\s*$')) {
        [pscustomobject]@{ Name = $m.Groups[2].Value.Trim(); Shown = [bool]([Convert]::ToInt32($m.Groups[1].Value, 16) -band 2); Rule = $m.Groups[3].Value }
    }
}
function Row-Hudgone {
    L '--- hudgone (the game''s flight HUD, as the install has it, out of sight while HUD 2 stands)'
    Load 'SaveC702.fl' 2 'space'
    $null = StepUntil { (S 'hud2 state') -match '(?m)^hud2 active=1 visible=1 t=1 ' } 'HUD 2 standing' 600 4
    Step 60
    $roots = @(HudRoots)
    $hide = @($roots | Where-Object { $_.Rule -eq 'hide' })
    $seen = @($hide | Where-Object { $_.Shown } | ForEach-Object { $_.Name })
    Check ($hide.Count -ge 7) "hudgone: the roots HUD 2 hides are found ($($hide.Count): $($hide.Name -join ' '))"
    Check ($seen.Count -eq 0) "hudgone: none of them is drawn ($(if ($seen.Count) { $seen -join ' ' } else { 'none' }))"
    $mods = "$(S 'modwindows')"
    $odd = @($roots | Where-Object { $_.Rule -eq 'unknown' -and $_.Shown -and -not $mods.Contains(" $($_.Name) ctl=") } | ForEach-Object { "'$($_.Name)'" })
    Check ($odd.Count -eq 0) "hudgone: no other control of the game's is drawn unasked ($(if ($odd.Count) { $odd -join ' ' } else { 'none' }))"
}
function Row-Modwin {
    L '--- modwin (a window another mod made, the test DLL''s: caught, room made for it, its presses its own)'
    Load 'SaveC702.fl' 2 'space'
    $call = 'call flmptest.dll!TestWindow'
    $was = S "$call 2"
    if ($was -notmatch '^eax=') { throw "cannot judge: modwin: the world has no test DLL (start <k> testmod=1): $was" }
    $null = S 'set input_mode 2'   # (HUD 2's own buttons stand with the mouse)
    try {
        $null = S "$call 0"; Step 60
        Check ((S 'modwindows') -match '^modwindows \d+ shown 0 ') 'modwin: closed, no mod''s window is shown'
        $null = S "$call 1"; Step 60
        $said = "$(S 'modwindows')"
        $one = [regex]::Match($said, '(?m)^  TestModWindow ctl=[0-9a-f]+ maker=flmptest takes=1 pieces((?: \d+,\d+\.\.\d+,\d+\*?-?)+)\s*$')   # (*: a button; -: it shows nothing itself)
        Check ($one.Success -and ([regex]::Matches($one.Value, '\*')).Count -eq 3) "modwin: open, it is caught with its maker, piece by piece, three of them buttons ($($one.Value.Trim()))"
        # (its third button stands in the bottom left corner: one box round the three would cover the Neural Net panel, the chat and the arch)
        $dim = [regex]::Match("$(S 'hud2 core status')", '(?m)^dimmed: [^\r\n]*own light:([^\r\n;]*)').Groups[1].Value
        Check ($dim.Trim() -eq 'maneuvers 0.00') "modwin: what its panel covers of HUD 2 is gone, and nothing else is dimmed ($($dim.Trim()))"
        $nn = [regex]::Match("$(S 'hud2 hot')", '(?m)nn window \d+ \((\d+),(\d+)\)-\((\d+),(\d+)\)')
        if (-not $nn.Success) { throw 'cannot judge: modwin: the Neural Net panel has no button' }
        $mid = @((([int]$nn.Groups[1].Value + [int]$nn.Groups[3].Value) / 2), (([int]$nn.Groups[2].Value + [int]$nn.Groups[4].Value) / 2)) | ForEach-Object { [int]$_ }
        $null = S "mouse $($mid[0]) $($mid[1])"; Step 2
        $hit = "$(S "hit $($mid[0]) $($mid[1])")"
        Check ($hit -match ' FLvibedHud2Hot\d+\s*$') "modwin: open, a press between its pieces is HUD 2's: $hit"
        $at = foreach ($n in 'TestModYes', 'TestModNo') {
            $m = [regex]::Match("$(S "ctlrect $n")", 'center=\(([\d.]+),([\d.]+)\)')
            if (-not $m.Success) { throw "cannot judge: modwin: $n has no place" }
            , @([int][double]$m.Groups[1].Value, [int][double]$m.Groups[2].Value, $n)
        }
        foreach ($p in $at) {
            $null = S "mouse $($p[0]) $($p[1])"; Step 2   # (HUD 2's button steps aside under the pointer)
            $hit = "$(S "hit $($p[0]) $($p[1])")"
            Check ($hit -match " $($p[2])\s*$") "modwin: open, a press at $($p[0]),$($p[1]) is the window's: $hit"
        }
        # (the press itself: the button's own action, as the game runs it on the release, core\flexe.h IconButtonActivate)
        $null = S "mouse $($at[0][0]) $($at[0][1])"; Step 2
        $before = [Convert]::ToInt32(((S "$call 2") -replace '^eax=0x', '').Trim(), 16)
        $ctl = [regex]::Match("$(S "hit $($at[0][0]) $($at[0][1])")", '= ([0-9A-F]+) ').Groups[1].Value
        $null = S "callt 0x$ctl 0x55A660"; Step 2
        $after = [Convert]::ToInt32(((S "$call 2") -replace '^eax=0x', '').Trim(), 16)
        Check ($after -eq $before + 1) "modwin: the window's own handler heard it ($before -> $after)"
        $null = S "$call 0"; Step 60
        $hit = "$(S "hit $($at[0][0]) $($at[0][1])")"
        Check ($hit -match ' FLvibedHud2Hot\d+\s*$') "modwin: closed, the same press is HUD 2's again: $hit"
        Check ((S 'hud2 core status') -notmatch '(?m)^dimmed: [^\r\n]*own light: *\w+ 0\.') 'modwin: closed, nothing stays dimmed for it'
        # (over a page or a menu of ours: drawn after the window, so its frame is cut away there and its one box over the screen steps aside)
        $over = {
            param([string]$what)
            $ours = { param($p) $null = S "mouse $($p[0]) $($p[1])"; Step 3; "$(S "hit $($p[0]) $($p[1])")" }
            $h = & $ours $at[1]
            Check ($h -match ' FLvibedHud2Hot\d+\s*$') "modwin: ${what}, no window: the press is ours: $h"
            $null = S "$call 1"; Step 60
            foreach ($b in 'TestModYes', 'TestModNo', 'TestModCorner') {
                $m = [regex]::Match("$(S "ctlrect $b")", 'center=\(([\d.]+),([\d.]+)\)')
                if (-not $m.Success) { throw "cannot judge: modwin: $what, $b has no place" }
                $p = @([int][double]$m.Groups[1].Value, [int][double]$m.Groups[2].Value)
                $h = & $ours $p
                Check ($h -match " $b\s*$") "modwin: ${what}, the press at $($p[0]),$($p[1]) is the window's: $h"
            }
            $boxes = { param([string]$text, [string]$line) foreach ($m in [regex]::Matches([regex]::Match($text, $line).Groups[1].Value, '(\d+),(\d+)\.\.(\d+),(\d+)')) {
                    [pscustomobject]@{ x0 = [int]$m.Groups[1].Value; y0 = [int]$m.Groups[2].Value; x1 = [int]$m.Groups[3].Value; y1 = [int]$m.Groups[4].Value } } }
            $cut = @(& $boxes "$(S 'hud2 core status')" '(?m)^cut away:([^\r\n]*)')
            $pieces = @(& $boxes ("$(S 'modwindows')" -replace ' \d+,\d+\.\.\d+,\d+\*?-', '') '(?m)^  TestModWindow [^\r\n]* pieces([^\r\n]*)')   # (those that show something)
            $under = 0
            foreach ($q in $pieces) { if (-not ($cut | Where-Object { $_.x0 -le $q.x0 -and $_.y0 -le $q.y0 -and $_.x1 -ge $q.x1 -and $_.y1 -ge $q.y1 })) { $under++ } }
            Check ($pieces.Count -gt 0 -and $under -eq 0) "modwin: ${what}, nothing of ours is drawn over what it shows ($($pieces.Count) pieces, $($cut.Count) places cut away, $under pieces not in one)"
            $null = S "$call 0"; Step 60
            $h = & $ours $at[1]
            Check ($h -match ' FLvibedHud2Hot\d+\s*$' -and "$(S 'hud2 core status')" -notmatch '(?m)^cut away:') "modwin: ${what}, closed: ours again, whole: $h"
        }
        $page = { [regex]::Match("$(S 'hud2 core dock status')", ' page=(\d+) drawn=(\d)') }
        $null = S 'tap USER_INVENTORY'; $null = StepUntil { (& $page).Groups[2].Value -eq '1' } 'INVENTORY in flight' 600 2
        & $over 'a Neural Net page in flight'
        $null = S 'post 27'
        Check (TryUntil { (& $page).Groups[1].Value -eq '0' } 300 2) 'modwin: the page closes by Esc after it'
        $null = S 'pause'; $null = StepUntil { "$(S 'uiskin menus')" -match '^menus: pause drew=1' } 'the pause menu' 300 2
        & $over 'the pause menu'
        $null = S 'post 27'
        Check (TryUntil { "$(S 'uiskin menus')" -match '^menus: none' } 300 2) 'modwin: the pause menu closes by Esc after it'
        $null = S 'set input_mode 1'   # (Load waits for the pad's form)
        Load 'SaveC701.fl' 2 'docked'
        $null = S 'set input_mode 2'
        $null = S 'tap USER_INVENTORY'; $null = StepUntil { (& $page).Groups[2].Value -eq '1' } 'INVENTORY docked' 600 2
        & $over 'a docked page'
        $held = (& $page).Groups[1].Value   # (the room's own page stands after it)
        $null = S 'set input_mode 1'; Press 'B' 30
        Check (TryUntil { (& $page).Groups[1].Value -ne $held } 300 2) 'modwin: the docked page closes by B after it'
    } finally { $null = S "$call 0"; $null = S 'set input_mode 1' }
}
function Row-Modalert {
    L '--- modalert (an alert another mod put beside the game''s own, the test DLL''s: in HUD 2 with its picture, the game''s drawing of it off)'
    Load 'SaveC702.fl' 2 'space'
    $call = 'call flmptest.dll!TestAlert'
    $was = S "$call 0"
    if ($was -notmatch '^eax=') { throw "cannot judge: modalert: the world has no test DLL (start <k> testmod=1): $was" }
    $line = { [regex]::Match("$(S 'modwindows')", '(?m)^  alert HUD_TestJammerAlert [^\r\n]*').Value.Trim() }
    $model = { [regex]::Matches("$(S 'hud2 model')", '(?m)^edges\.mods\[[^\r\n]*') | ForEach-Object { $_.Value.Trim() } }
    try {
        Step 160
        Check (@(& $model).Count -eq 0) 'modalert: off, HUD 2 shows none'
        $null = S "$call 1"; Step 60
        $said = & $line
        Check ($said -match ' on=1 drawn=0 picture=DATA\\Interface\\hud\\hud_shieldgaugeicon\.3db tint=[0-9a-f]+ maker=flmptest$') "modalert: on, it is caught with its maker and picture, the game's drawing of it off ($said)"
        $m = @(& $model)
        Check (($m -match '\.name = "Test Jammer Alert"').Count -eq 1 -and ($m -match '\.icon = "DATA').Count -eq 1) "modalert: on, HUD 2 has its words and its picture's file ($($m -join '; '))"
        $pics = [regex]::Match("$(S 'hud2 core status')", '(?m)^pictures: [^\r\n]*').Value   # (those read, then "none for <id>: <file>: why")
        Check ($pics -match ' 200\d\d=' -and $pics -notmatch '(?i)hud_shieldgaugeicon') "modalert: its picture's file gave a picture ($($pics -replace '^.*(; none for .*)?$', '$1'))"
        $mesh = "$(S "$call 2")".Trim()
        Check ($mesh -match '^eax=0x[0-9A-Fa-f]{8}$' -and $mesh -notmatch '(?i)0x(FFFFFFFF|00000000)$') "modalert: between the frames its control has its own drawing ($mesh)"
        $null = S "$call 0"; Step 30
        Check (@(& $model).Count -gt 0) 'modalert: dark for half a second (a blink), it stays'
        Step 140
        Check (@(& $model).Count -eq 0 -and (& $line) -match ' on=0 ') "modalert: off, HUD 2 drops it ($(& $line))"
    } finally { $null = S "$call 0" }
}
function Row-Invfloor {
    L '--- invfloor (invincible_floor.ps1: Act_Invulnerable''s hull floor in M04, the station attack; the autopilot gives a cruiser at its floor up)'
    # (the net's save, research\saves\bc46-all-missions\Save44a6.fl: descrip 32405 = key_save_station_attack, invincible_floor.ps1:1-3)
    $src = Join-Path $repo 'research\saves\bc46-all-missions\Save44a6.fl'
    if (-not (Test-Path -LiteralPath $src)) { throw "cannot judge: invfloor: no save $src" }
    $to = Join-Path (Get-FLSaveDir) 'Save44a6.fl'
    if (-not (Test-Path -LiteralPath $to)) {
        # (the game reads its saves at its start: a save copied now is not in its load screen until the copy starts again)
        Copy-Item -LiteralPath $src $to
        throw "cannot judge: invfloor: Save44a6.fl was not in the copy's saves at its start: copied now to $to; start the copy again (a world: start, no make) and drive the row"
    }
    function ReadInv([uint32]$id) {   # (:24-30 Read-Inv)
        $r = "$(S "invincible $id")"
        $m = [regex]::Match($r, 'game=(\d),(\d),([\d.]+) hull=(-?[\d.]+) floor=(-?[\d.]+) at_floor=(\d)')
        if (-not $m.Success) { return $null }
        [pscustomobject]@{ Id = $id; P = [int]$m.Groups[1].Value; O = [int]$m.Groups[2].Value; Loss = [double]$m.Groups[3].Value
                           Hull = [double]$m.Groups[4].Value; Floor = [double]$m.Groups[5].Value; AtFloor = $m.Groups[6].Value -eq '1'; Raw = $r }
    }
    $gm = "$(S 'godmode status')"
    L "  godmode: $(S 'godmode on') (was: $gm)"   # (Enable-FLGodmode -Reload, :43: the flag set, then the load's login sends scale 0)
    try {
        Load 'Save44a6.fl' -1 'space'
        L "  story: $(Get-FLStoryState)"
        $ships = @(Get-FLMissionShips M04)
        $cruisers = @($ships | Where-Object { $_.Nickname -like 'station_cruiser*' -and $_.Alive } | ForEach-Object { [uint32]$_.Id })
        $juni = @($ships | Where-Object { $_.Nickname -eq 'juni' -and $_.Alive } | ForEach-Object { [uint32]$_.Id }) | Select-Object -First 1
        L "  mission ships: $(($ships | ForEach-Object { "$($_.Nickname)=$($_.Id)" }) -join ' ')"
        if (-not $cruisers) { $cruisers = @([regex]::Matches("$(S 'contacts ships')", '(?m)^(\d+) cruiser\b') | ForEach-Object { [uint32]$_.Groups[1].Value }); L "  cruisers from contacts: $($cruisers -join ' ')" }
        Check ($cruisers.Count -ge 1) "invfloor: the station attack's cruisers are up ($($cruisers.Count)) (invincible_floor.ps1:56)"
        if (-not $cruisers) { throw 'cannot judge: invfloor: no cruiser' }
        foreach ($c in $cruisers) {
            $r = ReadInv $c; L "  $($r.Raw)"
            Check ($r -and $r.P -eq 1 -and $r.O -eq 1 -and [Math]::Abs($r.Loss - 0.4) -lt 0.001 -and [Math]::Abs($r.Floor - 0.6) -lt 0.001) "invfloor: cruiser $c reads 1,1,0.400 floor 0.600 (invincible_floor.ps1:61)"
        }
        if ($juni) { $r = ReadInv $juni; L "  juni: $($r.Raw)"; Check ($r -and [Math]::Abs($r.Floor - 0.1) -lt 0.001) "invfloor: Juni (0.9) floor 0.100 (invincible_floor.ps1:63)" }
        # the fight starts at begin_attacking (:65: a cruiser hostile within 240 s; :66 Wait-FLSpace: through the scenes)
        $null = StepUntil { ($cruisers | Where-Object { "$(S "attitude $_")" -match 'attitude \d+ (-[\d.]+)' }).Count -gt 0 } 'a cruiser hostile' (240 * 60) 30
        $null = StepUntil { (Get-FLMode) -in 'space', 'space-ui' } 'space after the scenes' (300 * 60) 30
        $seq = Get-FLEventSeq
        $null = Start-FLAutopilot combat -Target $cruisers[0]   # (:71)
        $atFloorSince = @{}; $minHull = @{}; $repicks = @{}; $last = @{}; $events = [Collections.Generic.List[string]]::new()
        for ($n = 0; $n -lt 300 * 60; $n += 60) {   # (FightSec 300, sampled every second, :75-104)
            $t = $n / 60
            if ((Get-FLMode) -in 'space', 'space-ui' -and (Get-FLAutopilot).Mode -eq 'off') { $null = Start-FLAutopilot combat }
            foreach ($c in $cruisers) {
                $r = ReadInv $c
                if ($r -and $r.Hull -ge 0) {
                    if ($r.P -eq 1 -and (-not $minHull.ContainsKey($c) -or $r.Hull -lt $minHull[$c])) { $minHull[$c] = $r.Hull }
                    if ($r.AtFloor -and -not $atFloorSince.ContainsKey($c)) { $atFloorSince[$c] = $t; L "  $t s: cruiser $c at its floor ($($r.Raw))" }
                    if ($last.ContainsKey($c) -and $last[$c] -ne "$($r.P),$($r.O),$($r.Loss)") { L "  $t s: cruiser $c invincibility changed $($last[$c]) -> $($r.P),$($r.O),$($r.Loss) at hull $($r.Hull)" }
                    $last[$c] = "$($r.P),$($r.O),$($r.Loss)"
                }
            }
            foreach ($l in (Get-FLEvents -After $seq)) {
                $events.Add("$t $l")
                if ($l -match 'autopilot target id=(\d+)' -and $atFloorSince.ContainsKey([uint32]$Matches[1]) -and "$($last[[uint32]$Matches[1]])" -like '1,*') { $repicks[[uint32]$Matches[1]]++ }
            }
            $seq = $script:FLEventSeq
            if ($events | Where-Object { $_ -match 'player-death|mission-message type=FAILURE' }) { L '  the player died or the mission failed'; break }
            if (@($cruisers | Where-Object { $atFloorSince.ContainsKey($_) -and $t - $atFloorSince[$_] -ge 60 }).Count -eq $cruisers.Count) { break }
            Step 60
        }
        $null = S 'ap stop'
        [IO.File]::WriteAllLines((Join-Path $Out 'invfloor_events.txt'), $events)
        foreach ($c in $cruisers) {
            $mh = if ($minHull.ContainsKey($c)) { '{0:0.000}' -f $minHull[$c] } else { 'unread' }
            L "  cruiser $c min hull $mh, at floor since $(if ($atFloorSince.ContainsKey($c)) { "$($atFloorSince[$c]) s" } else { 'never' }), picked again after: $([int]$repicks[$c])"
            if ($minHull.ContainsKey($c)) { Check ($minHull[$c] -ge 0.595) "invfloor: cruiser $c never under its floor 0.600 while invincible (min $mh) (invincible_floor.ps1:117)" }
            if ($atFloorSince.ContainsKey($c)) { Check ([int]$repicks[$c] -eq 0) "invfloor: cruiser $c never picked again once at its floor (invincible_floor.ps1:118)" }
        }
        if ($atFloorSince.Count -eq 0) { throw 'cannot judge: invfloor: no cruiser came to its floor within the fight (the net: NOT REACHED, :120)' }
    } finally { if ($gm -match '^godmode off') { L "  put back: $(S 'godmode off')" } }
}
function Row-Launch {
    L '--- launch (launch_check.ps1: the copy''s start: every Freelancer.exe symbol resolved, the logic started, the plugin list, no crash block)'
    # (the copy's own start, read from its log as the net reads it after its deploy, launch_check.ps1:22-34; read shared: the game writes it)
    $p = Join-Path $exeDir 'FLController.log'
    if (-not (Test-Path -LiteralPath $p)) { throw "cannot judge: launch: no log $p" }
    $fs = [IO.FileStream]::new($p, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try { $text = [IO.StreamReader]::new($fs).ReadToEnd() } finally { $fs.Dispose() }   # (never $log: L writes to the script's $log)
    $sym = [regex]::Match($text,'host: Freelancer\.exe symbols: (\d+) v1\.1, (\d+) found by signature, (\d+) unresolved')
    if (-not $sym.Success) { throw "cannot judge: launch: the log holds no symbols line (its start not in it: $p)" }
    Check ($sym.Groups[3].Value -eq '0') "launch: exe symbols: $($sym.Value.Substring(6)) (launch_check.ps1:26)"
    $started = [regex]::Matches($text, 'FLvibed [\d.]+: logic started')
    Check ($started.Count -ge 1) "launch: logic started ($($started.Count)) (launch_check.ps1:28)"
    $plugins = [regex]::Matches($text, '(?m)^\[[\d:.]+\] plugin \d+: (.+)$')
    Check ($plugins.Count -ge 1) "launch: plugin list: $($plugins.Count) entries ($((@($plugins | ForEach-Object { $_.Groups[1].Value.Trim() })) -join '; ')) (launch_check.ps1:30)"
    $named = @([regex]::Matches($text,'(?m)^\[[\d:.]+\] (?:plugin \d+|exe): (.+)$') | ForEach-Object { $_.Groups[1].Value })
    Check (-not ($named -match '[\\/:]\S')) "launch: the plugin and exe lines name no folder (launch_check.ps1:33)"
    # (the net: the crash log unchanged over its start; here: none written since this copy's process started)
    $cp = Join-Path $exeDir 'FLvibed_crash.log'
    $since = (Get-Process -Id $gamePid -ErrorAction Stop).StartTime
    $crash = (Test-Path -LiteralPath $cp) -and (Get-Item -LiteralPath $cp).LastWriteTime -ge $since
    Check (-not $crash) "launch: no crash block since the copy's start at $($since.ToString('HH:mm:ss')) (launch_check.ps1:34)"
}
function Row-Lane {
    L '--- lane (mod_rows.ps1 -Case lane: the autopilot rides a trade lane: it enters and leaves it in flight)'
    Load 'SaveC701.fl' -1
    LaunchStepped
    # the nearest ring by the system's own file, its id its nickname's hash (mod_rows.ps1:59-71)
    . (Join-Path $repo 'tools\test\flhash.ps1')
    $ini = Get-ChildItem -LiteralPath (Join-Path $inst 'DATA\UNIVERSE\SYSTEMS\LI01') -Filter 'Li01.ini' | Select-Object -First 1
    if (-not $ini) { throw 'cannot judge: lane: no Li01.ini in the copy''s DATA' }
    $at = [regex]::Match("$(S 'ship')", 'pos=\((-?\d+),(-?\d+),(-?\d+)\)')
    $near = 1e12; $nick = ''
    foreach ($b in ((Get-Content -LiteralPath $ini.FullName -Raw) -split '(?m)^\[') | Where-Object { $_ -match '(?im)^archetype\s*=\s*Trade_Lane_Ring' }) {
        $n = [regex]::Match($b, '(?im)^nickname\s*=\s*(\S+)').Groups[1].Value
        $q = [regex]::Match($b, '(?im)^pos\s*=\s*(-?[\d.]+)\s*,\s*(-?[\d.]+)\s*,\s*(-?[\d.]+)')
        $dx = [double]$q.Groups[1].Value - [double]$at.Groups[1].Value; $dz = [double]$q.Groups[3].Value - [double]$at.Groups[3].Value
        $d = [Math]::Sqrt($dx * $dx + $dz * $dz)
        if ($d -lt $near) { $near = $d; $nick = $n }
    }
    if (-not $nick) { throw 'cannot judge: lane: no Trade_Lane_Ring in the system file (mod_rows.ps1:68)' }
    $id = Get-FLHash $nick
    L "  ring $nick ($id) at $([int]$near) m: $("$(S "ap start dock $id")" -replace '^(autopilot mode=\S+).*$', '$1')"
    $rode = $false; $n = 0
    for (; $n -lt 150 * 60; $n += 24) {   # (150 s polled every 0.4 s, :72-79)
        if ("$(S 'pilot')" -match ' lane=1') { if (-not $rode) { L "  in the lane after $([int]($n / 60)) s of game time" }; $rode = $true }
        elseif ($rode) { break }
        Step 24
    }
    Check $rode "lane: the autopilot entered the lane (mod_rows.ps1:80)"
    $mode = Get-FLMode
    Check ($mode -eq 'space') "lane: it left the lane in flight (mode $mode, $([int]($n / 60)) s of game time) (mod_rows.ps1:81)"
}
function Row-Dockfar {
    L '--- dockfar (dock_far.ps1: the autopilot''s dock past the game''s dock range)'
    Load 'SaveC701.fl' -1
    LaunchStepped
    $range = [double][regex]::Match("$(S 'pilot')", 'dockrange=(\d+)').Groups[1].Value
    $far = @(Get-FLContacts -Dock -All) | Where-Object { -not $_.Ship -and $_.Type -notmatch 'lane|ring|gate|hole' -and $_.Distance -gt $range } | Sort-Object Distance | Select-Object -First 1   # (dock_far.ps1:16)
    if (-not $far) { throw "cannot judge: dockfar: no base past the dock range of $range m here (the net: nothing to judge, dock_far.ps1:17)" }
    L "  range $range m, target $($far.Id) at $([int]$far.Distance) m: $("$(S "ap start dock $($far.Id)")")"
    Step 180   # (3 s, :19)
    $st = "$(S 'ap status')"
    Check ($st -match 'mode=dock') "dockfar: the dock goes on past the range ($([regex]::Match($st, 'mode=\S+').Value)) (dock_far.ps1:21)"
    $mode = ''; $n = 0
    for (; $n -lt 260 * 60; $n += 30) { $mode = Get-FLMode; if ($mode -ne 'space') { break }; Step 30 }   # (260 s polled, :22-27)
    Check ($mode -eq 'docked' -or $mode -eq 'cutscene') "dockfar: it docks ($mode after $([int]($n / 60)) s of game time) (dock_far.ps1:28)"
}
function Row-Targets {
    L '--- targets (target_keys.ps1 row hud2: the game''s target keys under HUD 2, the pad''s RS click)'
    Load 'SaveC702.fl' 2 'space'
    function Target { [regex]::Match((S 'pilot'), 'target=(\d+)').Groups[1].Value }   # (target_keys.ps1:21)
    function Walk([string]$cmd, [int]$n) {   # (:22-26: a tap, 12 frames, the target)
        $ids = foreach ($i in 1..$n) { $null = S "tap $cmd"; Step 12; Target }
        L "  ${cmd}: $($ids -join ' ')"
        @($ids | Where-Object { $_ -ne '0' } | Sort-Object -Unique).Count
    }
    $logFile = Join-Path $exeDir 'FLController.log'
    $fatal0 = @(Select-String -LiteralPath $logFile -Pattern 'FATAL' -ErrorAction SilentlyContinue).Count   # (this drive's own game: earlier rows' lines not counted)
    try {
        Step 400   # (the list's first build, :33)
        L "  $(S "spawn $(Resolve-FLNpc 'fc_lr_pi_fighter_d1') player 3 1500")"; Step 300
        Clear-FLPad; Set-FLPad -LX 0.01; Step 20; Clear-FLPad; Step 20
        Set-FLPad -Buttons @('RS'); Step 2; Rest; Step 2; Step 150   # (Press-FLPad RS, then 150 frames: the double tap's window closes, :40)
        Check ((Target) -ne '0') "targets: the pad's RS click finds a target ($(Target)) (target_keys.ps1:41)"
        $en = Walk 'USER_NEXT_ENEMY' 4
        Check ($en -ge 1) "targets: USER_NEXT_ENEMY finds a ship ($en) (:44)"
        $next = Walk 'USER_NEXT_TARGET' 6
        Check ($next -ge 3) "targets: USER_NEXT_TARGET steps through $next objects (:46)"
        $prev = Walk 'USER_PREV_TARGET' 5
        Check ($prev -ge 3) "targets: USER_PREV_TARGET steps through $prev objects (:48)"
        $fatal = @(Select-String -LiteralPath $logFile -Pattern 'FATAL' -ErrorAction SilentlyContinue).Count - $fatal0
        Check ($fatal -eq 0) "targets: no fault in the log ($fatal new FATAL lines in FLController.log) (:50)"
    } finally { $null = S 'spawn clear' }
}
# final_buy.ps1's cases on the engine's channel (its readers, :25-37, and steps, :55-139, the waits as frames: its seconds x 60)
$fbSave = 'SaveC7FB.fl'   # (final_buy.ps1 Write-DerivedSaves' SaveC7BP: SaveC701 at rank 10; another name, the repair row's SaveC7BP is damaged)
function Row-Finalbuy {
    L '--- finalbuy (final_buy.ps1: BUY SHIP through the game''s own window against HUD 2''s direct route, three trade-in states)'
    if ($script:FbWhy) { throw "cannot judge: finalbuy: $script:FbWhy" }
    $steps = Join-Path $Out 'finalbuy_steps.txt'
    $subLog = Join-Path $exeDir 'FLSubtitles.log'
    function DP([string]$verb) { $o = ((S $verb) | Out-String).TrimEnd(); Add-Content -LiteralPath $steps -Value "> $verb`r`n$o`r`n" -Encoding utf8; $o }
    function FNote([string]$s) { Add-Content -LiteralPath $steps -Value "# $s" -Encoding utf8 }
    function Num([string]$s, [string]$k) { [int][regex]::Match($s, " $k=(-?\d+)").Groups[1].Value }
    function ShipName { [regex]::Match((S 'uistrip data'), 'ship "([^"]*)" credits').Groups[1].Value }
    function Worth { $w = S 'worth'; "cash=$([regex]::Match($w, 'cash=(\S+)').Groups[1].Value) assets=$([regex]::Match($w, 'assets=(\S+)').Groups[1].Value)" }
    function FGear { (@(((S 'equipment') -split "`n") | Where-Object { $_ -match '^arch=' } | ForEach-Object { ($_ -replace ' id=\d+', '').Trim() }) | Sort-Object) -join '; ' }
    function Items { (@([regex]::Matches((S 'dealprobe items'), 'item id=\d+ (arch=\S+ count=\d+ health=\S+ mounted=\d mission=\d hp=\S*)') | ForEach-Object { $_.Groups[1].Value }) | Sort-Object) -join '; ' }
    function Seq { $l = @(Get-FLEventLog 0); if ($l.Count) { [int](($l[-1] -split ' ')[0]) } else { 0 } }
    function Requests([int]$after) { (@(Get-FLEventLog $after | ForEach-Object { $m = [regex]::Match("$_", '\bserver (\w+)(.*)$'); if ($m.Success) { ("$($m.Groups[1].Value)$($m.Groups[2].Value)" -replace ' from=\S+', '' -replace ' list=\S+', '').Trim() } })) -join ' / ' }
    function SubLines { @(Get-Content -LiteralPath $subLog -ErrorAction SilentlyContinue).Count }
    function NewSounds([int]$from) { (@(Get-Content -LiteralPath $subLog -ErrorAction SilentlyContinue | Select-Object -Skip $from | ForEach-Object { $m = [regex]::Match($_, 'sound-start (\S+)'); if ($m.Success) { $m.Groups[1].Value } })) -join ' ' }
    function Alive { $code = [uint32]0; if ([E0Watch]::Exited([ref]$code)) { throw ("the engine exited (code 0x{0:X8})" -f $code) } }
    function Open-Final([int]$style, [int]$want) {
        Load $fbSave $style; Step 60
        GotoRoom 'ShipDealer'
        $null = StepUntil { (S 'goto IDS_HOTSPOT_SHIPDEALER') -match '^clicked' } 'the ship dealer hotspot' 900 6
        $null = StepUntil { (S 'visible ShipTraderCancelButton') -match '^visible' } 'the ship dealer window' 1800 2
        Step 60
        foreach ($f in $(if ($want -ge 0) { @($want) } else { 0..2 })) {
            $null = DP "click ShipTraderShipNameFrame$f"
            if (TryUntil { (S 'visible ShipTraderBuyButton') -match '^visible' } 300) {
                $null = DP 'click ShipTraderBuyButton'
                if (TryUntil { (S 'dealprobe final') -match '^final ' } 900) { Step 60; return $f }
            }
        }
        throw "no ship opened the final stage (hud_style $style)"
    }
    function Trade-Move([string]$verb, [string]$id) {
        for ($i = 0; $i -lt 3; $i++) {
            $before = DP 'dealprobe final'
            if ((DP "dealprobe $verb $id") -notmatch 'selected row') { return $false }
            Step 6
            $null = DP 'click BuySellTradeButton'
            if (TryUntil { (S 'dealprobe final') -ne $before } 180) { Step 20; return $true }
            FNote "move $verb $id took no effect, try $($i + 2)"
        }
        $false
    }
    function HeldIds { @([regex]::Matches((DP 'dealprobe state'), 'item id=(\d+) arch=\S+ count=\d+ health=\S+ mounted=\d ') | ForEach-Object { $_.Groups[1].Value }) }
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
        if ($c -ne $to) { $null = DP "cash $($to - $c)"; $null = StepUntil { (S 'dealprobe final') -match " cash=$to " } "the credits at $to" 600 2 }
        Step 30
    }
    function Run-Case([string]$route, [string]$state, [int]$ship, [string[]]$plan) {
        FNote "---- $route / $state"
        $style = if ($route -eq 'window') { 0 } else { 2 }
        $f = Open-Final $style $ship; Alive
        $moved = Make-State $state $plan
        $fin = DP 'dealprobe final'
        $net = Num $fin 'net'
        $o = [ordered]@{ ship = $f; moved = $moved; net = $net; v = "price=$(Num $fin 'price\(\+0x9F8\)') tradein=$(Num $fin 'tradein\(\+0x9FC\)') V(dealer)=$(Num $fin 'V\(dealer\)') V(player)=$(Num $fin 'V\(player\)') net=$net" }
        $ship0 = ShipName
        Set-Cash ($net - 1)
        $o.hiddenBelow = -not ((S 'visible ContinueButton') -match '^visible')
        if ($route -eq 'direct') { $a = DP 'page act buyship'; $o.refused = $a -match 'result=4 reason=1584 ' -and $a -notmatch 'new shadow'; $o.state = DP 'page' }
        else { $null = DP 'click ContinueButton'; $o.refused = $true }
        Step 60; Alive
        $o.unchanged = (ShipName) -eq $ship0 -and (Num (DP 'dealprobe final') 'cash') -eq ($net - 1)
        Set-Cash $net
        $o.shownAt = (S 'visible ContinueButton') -match '^visible'
        $seq = Seq; $sub = SubLines
        if ($route -eq 'direct') { $a = DP 'page act buyship'; $o.direct = $a -match 'result=0 reason=0 route=1 ' -and $a -notmatch 'new shadow' } else { $null = DP 'click ContinueButton' }
        $bought = TryUntil { (ShipName) -ne $ship0 } 900
        Alive
        $null = StepUntil { (S 'dealprobe final') -notmatch '^final ' } 'the final stage gone' 900 2
        Step 90; Alive
        $o.bought = $bought; $o.newShip = ShipName; $o.worth = Worth; $o.gear = FGear; $o.items = Items
        $o.requests = Requests $seq; $o.sounds = NewSounds $sub
        if ($route -eq 'direct') { $o.shadows = [regex]::Match((DP 'page'), 'shadows=(\d+)').Groups[1].Value }
        FNote ("result: " + (($o.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" }) -join ' | '))
        $o
    }
    $ship = -1
    foreach ($s in $script:FbStates) {   # (final_buy.ps1:151-162, its verdicts as checks)
        try {
            $w = Run-Case 'window' $s $ship @()
            $ship = $w.ship
            $d = Run-Case 'direct' $s $ship $w.moved
            Check ($w.v -eq $d.v) "finalbuy: ${s}: the deal before the purchase: window $($w.v) / direct $($d.v) (final_buy.ps1:156)"
            Check ($w.hiddenBelow -and $d.hiddenBelow -and $d.refused -and $w.unchanged -and $d.unchanged) "finalbuy: ${s}: at net - 1 the window hides BUY SHIP (window $($w.hiddenBelow), direct $($d.hiddenBelow)), the page refuses ($($d.refused)), nothing changes (window $($w.unchanged), direct $($d.unchanged)) (:157)"
            Check ($w.shownAt -and $d.shownAt -and $d.direct -and $w.bought -and $d.bought) "finalbuy: ${s}: at the net BUY SHIP stands (window $($w.shownAt), direct $($d.shownAt)), the page went Direct ($($d.direct)), both bought (window $($w.bought), direct $($d.bought)) (:158)"
            foreach ($k in 'newShip', 'worth', 'gear', 'items', 'requests', 'sounds') { Check ($w[$k] -eq $d[$k]) "finalbuy: ${s}: $k window [$($w[$k])] direct [$($d[$k])] (:159)" }
            Check ($d.shadows -eq '0') "finalbuy: ${s}: page shadows after the direct case: $($d.shadows) (:160)"
        } catch { Check $false "finalbuy: $s : the step failed: $($_.Exception.Message) (:161)"; if ("$_" -match 'engine exited') { throw } }
    }
}

# base_pages.ps1 Walk-Commodity (:678-743) and Walk-Equipment (:797-918), the pad form, their spends and results only: each reading the net
# records (Rec page state field) taken with the net's own reader and judged as its -Mode check judges it, equal to its baseline's field
# (research\experience\base_pages\baseline.txt, held by base_pages.ps1's $BaselineSha256; a file that differs, or a key it lacks: cannot judge)
function MarketPage {   # (base_pages.ps1:124-147 BP, the market line: kind, side, rows, the focus, the trade fields)
    $s = "$(S 'basepage')" -replace "[\r\n]+", ' '
    $h = @{ kind = 'unknown'; raw = $s }
    $m = [regex]::Match($s, '^basepage kind=(\d+) side=(\d+) yours=(\d+) theirs=(\d+) sel=(-?\d+)(?: filter=(\S+) rowY=(\S+) rowT=(\S+) canTrade=(\S+) qty=(\S+) credits=(\S+))?(?: item=(.*?) card=(\S+) mounted=(\S+) tagged=(\S+))?')
    if (-not $m.Success) { if ($s -match '^basepage (ships|repair|prices|board|final) ') { $h.kind = $Matches[1] } elseif ($s -match '^basepage none') { $h.kind = 'none' }; return $h }
    $h.kind = @{ '0' = 'none'; '1' = 'commodity'; '2' = 'equipment' }[$m.Groups[1].Value]; if (-not $h.kind) { $h.kind = "k$($m.Groups[1].Value)" }
    $names = 'k', 'side', 'yours', 'theirs', 'sel', 'filter', 'rowY', 'rowT', 'canTrade', 'qty', 'credits', 'item', 'card', 'mounted', 'tagged'
    for ($i = 2; $i -le 15; $i++) { if ($m.Groups[$i].Success) { $h[$names[$i - 1]] = $m.Groups[$i].Value } }
    $h
}
function MWorth { $w = "$(S 'worth')"; "cash=$([regex]::Match($w, 'cash=(\S+)').Groups[1].Value) assets=$([regex]::Match($w, 'assets=(\S+)').Groups[1].Value)" }   # (base_pages.ps1:258)
function MGear {   # (base_pages.ps1:259-263: arch:count:mounted:hp:health, sorted)
    (@(("$(S 'equipment')" -split "`n") | Where-Object { $_ -match '^arch=' } | ForEach-Object {
        $m = [regex]::Match($_, 'arch=(\d+) id=\d+ count=(\d+) mounted=(\d) hp=(\S+) health=(\S+)')
        "$($m.Groups[1].Value):$($m.Groups[2].Value):$($m.Groups[3].Value):$($m.Groups[4].Value):$($m.Groups[5].Value)" }) | Sort-Object) -join ' '
}
function MAwait([scriptblock]$cond, [string]$what, [int]$max = 480) { $null = StepUntil $cond $what $max 2 }   # (base_pages.ps1:483 Await, 8 s)
# A press that spends (base_pages.ps1 Hold): held until it is done or the page's question stands, then A confirms it (deaf its first 0.25 s)
function Asked { "$(S 'uiskin ask')" -match ' own=page' }
function MHold([string]$b, [scriptblock]$done, [string]$what) {
    Set-FLPad -Buttons @($b); try { $null = StepUntil { (& $done) -or (Asked) } $what 480 2 } finally { Rest; Step 3 }
    if (Asked) { Step 30; Press 'A' 6; $null = StepUntil $done "$what (confirmed)" 480 2 }
}
function MTrigger([string]$which, [scriptblock]$done, [string]$what, [int]$max = 360) { if ($which -eq 'LT') { Set-FLPad -LT 1 } else { Set-FLPad -RT 1 }; try { $null = StepUntil $done $what $max 2 } finally { Rest; Step 3 } }   # (:478-481 Trigger, 6 s)
function MFocusRow([int]$to) {   # (base_pages.ps1:535-553 Focus-Row, the pad: the D-pad a row a press)
    for ($g = 0; [int](MarketPage).sel -ne $to -and $g -lt 60; $g++) {
        $sel = [int](MarketPage).sel
        if (-not (PadStep $(if ($to -gt $sel) { 'Down' } else { 'Up' }) { [int](MarketPage).sel })) { throw "the focus did not move off row $sel toward $to" }
    }
    if ([int](MarketPage).sel -ne $to) { throw "the focus did not reach row $to" }
}
function MSide([string]$side) { if ((MarketPage).side -ne $side) { Press $(if ($side -eq '0') { 'Left' } else { 'Right' }) 6 }; MAwait { (MarketPage).side -eq $side } "side $side" }
function MOpen([string]$room, [string]$spot, [string]$kind) { OpenSpot $room $spot "the $kind page" { (MarketPage).kind -eq $kind }; Step 30 }
function MClose([string]$what) { Press 'B' 6; MAwait { (MarketPage).kind -in 'none', 'unknown' } "$what closed" 900; RoomReady }   # (:493-497 Close-Page, the pad)
function Row-Market {
    L '--- market (base_pages.ps1 Walk-Commodity / Walk-Equipment, the pad form: the market''s buy, sell, mount and the sums, against the net''s baseline)'
    $bpNet = Join-Path $repo 'tests\game\base_pages.ps1'
    $pin = [regex]::Match([IO.File]::ReadAllText($bpNet), '(?m)^\$BaselineSha256 = ''([0-9A-Fa-f]{64})''').Groups[1].Value
    $basePath = Join-Path $repo 'research\experience\base_pages\baseline.txt'
    if (-not $pin) { throw "cannot judge: market: no `$BaselineSha256 line in $bpNet" }
    if (-not (Test-Path -LiteralPath $basePath)) { throw "cannot judge: market: no baseline $basePath (base_pages.ps1 -Mode record writes it)" }
    $sha = (Get-FileHash -LiteralPath $basePath -Algorithm SHA256).Hash
    if ($sha -ne $pin.ToUpper()) { throw "cannot judge: market: the baseline's sha256 $sha is not the one base_pages.ps1 holds ($pin)" }
    $base = @{}
    foreach ($l in [IO.File]::ReadAllLines($basePath)) { $i = $l.IndexOf(' = '); if ($i -gt 0 -and $l.StartsWith("$Size|pad|")) { $base[$l.Substring(0, $i)] = $l.Substring($i + 3) } }
    if (-not $base.Count) { throw "cannot judge: market: the baseline has no $Size pad form (base_pages.ps1 -Sizes: 3840x2160, 1280x800)" }
    L "  baseline $basePath (sha256 $sha, as base_pages.ps1 holds it; $($base.Count) keys at $Size pad)"
    $got = [ordered]@{}
    function MRec([string]$page, [string]$state, [string]$field, $v) { $got["$page|$state|$field"] = "$v" }   # (:112 Rec)
    Load 'SaveC701.fl' 2
    # ---- the commodity trader (:678-743): the first good this player can buy, one more / less / the most / one, a tap, A held buys, sold back
    MOpen 'Trader' 'IDS_HOTSPOT_COMMODITYTRADER' 'commodity'
    $start = MWorth; $gear0 = MGear
    MRec 'commodity' 'open' 'worth' $start; MRec 'commodity' 'open' 'gear' $gear0
    MSide '1'
    $pick = -1; $n = [int](MarketPage).theirs
    for ($i = 0; $i -lt $n -and $pick -lt 0; $i++) { MFocusRow $i; Step 6; if ((MarketPage).canTrade -eq '1' -and (SVis 'QuantitySlider')) { $pick = $i } }   # (:688)
    if ($pick -lt 0) { MRec 'commodity' 'trade' 'pick' 'none: no good this player can buy' }
    else {
        MFocusRow $pick; $good = (MarketPage).item
        MRec 'commodity' 'trade' 'pick' "$pick $good"
        $q0 = (MarketPage).qty; MTrigger 'RT' { (MarketPage).qty -ne $q0 } 'RT: one more'
        $q1 = (MarketPage).qty; MTrigger 'LT' { (MarketPage).qty -ne $q1 } 'LT: one less'
        MRec 'commodity' 'qty_less' 'qty' (MarketPage).qty
        Press 'Y' 6; MAwait { $q = (MarketPage).qty -split '/'; $q[0] -eq $q[1] } 'the most'
        MTrigger 'LT' { (MarketPage).qty -match '^1/' } 'LT: down to one' 900
        MRec 'commodity' 'qty_one' 'qty' (MarketPage).qty
        if ((MarketPage).qty -notmatch '^1/') { throw "cannot judge: market: the quantity is not one before the buy ($((MarketPage).qty))" }
        $c0 = (MarketPage).credits
        Press 'A' 20   # (a tap spends nothing, :712-713: Press-FLPad, 20 frames)
        MRec 'commodity' 'tap_a' 'credits' "$((MarketPage).credits) (a tap spends nothing: was $c0)"
        MHold 'A' { (MarketPage).credits -ne $c0 } 'A held: bought'
        MAwait { [int](MarketPage).yours -ge 1 } 'the good on your side'
        MRec 'commodity' 'bought' 'worth' (MWorth); MRec 'commodity' 'bought' 'gear' (MGear)
        MClose 'commodity'
        MOpen 'Trader' 'IDS_HOTSPOT_COMMODITYTRADER' 'commodity'   # (sell it back: the trader again, your side, :727-737)
        MSide '0'
        MAwait { (MarketPage).side -eq '0' -and (MarketPage).item -eq $good } 'your side on the good'
        $c1 = (MarketPage).credits
        MHold 'A' { (MarketPage).credits -ne $c1 } 'A held: sold'
        MAwait { [int](MarketPage).yours -eq 0 } 'the hold empty of it'
        $end = MWorth
        MRec 'commodity' 'sold' 'worth' $end; MRec 'commodity' 'sold' 'gear' (MGear)
        MRec 'commodity' 'sold' 'restored' "$(if ($end -eq $start -and (MGear) -eq $gear0) { 'yes' } else { "no: $start -> $end" })"
    }
    MClose 'commodity'
    # ---- the equipment dealer (:797-918): the first mounted gun unmounted and mounted, the first gun this player may buy bought and sold back,
    # one unit of a stack owned before the visit sold (the internal filter's first stack)
    MOpen 'Equipment' 'IDS_HOTSPOT_EQUIPMENTDEALER' 'equipment'
    $start = MWorth; $gear0 = MGear
    MRec 'equipment' 'open' 'worth' $start; MRec 'equipment' 'open' 'gear' $gear0
    for ($i = 0; $i -lt 4 -and (MarketPage).filter -ne '0'; $i++) { $f = (MarketPage).filter; Press 'X' 6; MAwait { (MarketPage).filter -ne $f } 'the next filter' }
    MAwait { (MarketPage).filter -eq '0' } 'the weapons filter'
    MSide '0'
    $gun = -1
    for ($i = 0; $i -lt [int](MarketPage).yours -and $gun -lt 0; $i++) { MFocusRow $i; Step 6; if ((MarketPage).mounted -eq '1') { $gun = $i } }
    MRec 'equipment' 'gun' 'row' $gun
    if ($gun -ge 0) {
        $guns0 = @((MGear) -split ' ' | Where-Object { $_ -match ':1:HpWeapon' }).Count
        Press 'LS' 6; MAwait { @((MGear) -split ' ' | Where-Object { $_ -match ':1:HpWeapon' }).Count -eq $guns0 - 1 } 'a gun unmounted'
        MAwait { (MarketPage).mounted -eq '0' } 'the focus on the unmounted gun'
        MRec 'equipment' 'unmounted' 'gear' (MGear)
        Press 'LS' 6; MAwait { @((MGear) -split ' ' | Where-Object { $_ -match ':1:HpWeapon' }).Count -eq $guns0 } 'the gun mounted again'
        MAwait { (MarketPage).mounted -eq '1' } 'the focus on the mounted gun'
        MRec 'equipment' 'mounted' 'gear' (MGear)
        MRec 'equipment' 'mounted' 'restored' "$(if ((MGear) -eq $gear0) { 'yes' } else { 'no' })"
    }
    MSide '1'
    $pick = -1
    for ($i = 0; $i -lt [int](MarketPage).theirs -and $pick -lt 0; $i++) { MFocusRow $i; Step 6; if ((MarketPage).canTrade -eq '1') { $pick = $i } }
    MRec 'equipment' 'trade' 'pick' "$pick $(if ($pick -ge 0) { (MarketPage).item })"
    if ($pick -ge 0) {
        $item = (MarketPage).item; $c0 = (MarketPage).credits
        MHold 'A' { (MarketPage).credits -ne $c0 } 'A held: bought'
        MAwait { (MGear) -ne $gear0 } 'the equipment list after the buy' 300
        MRec 'equipment' 'bought' 'worth' (MWorth); MRec 'equipment' 'bought' 'gear' (MGear)
        MSide '0'
        $mine = -1; $n = [int](MarketPage).yours
        for ($i = $n - 1; $i -ge 0 -and $mine -lt 0; $i--) { MFocusRow $i; Step 6; if ((MarketPage).item -eq $item -and (MarketPage).canTrade -eq '1') { $mine = $i } }
        MRec 'equipment' 'sell' 'row' $mine
        if ($mine -ge 0) {
            $c1 = (MarketPage).credits
            MHold 'A' { (MarketPage).credits -ne $c1 } 'A held: sold'
            MAwait { (MGear) -eq $gear0 } 'the equipment list as it began' 300
            $end = MWorth
            MRec 'equipment' 'sold' 'worth' $end; MRec 'equipment' 'sold' 'gear' (MGear)
            MRec 'equipment' 'sold' 'restored' "gear $(if ((MGear) -eq $gear0) { 'as it began' } else { 'changed' }); $start -> $end"
        }
    }
    for ($i = 0; $i -lt 4 -and (MarketPage).filter -ne '3'; $i++) { $f = (MarketPage).filter; Press 'X' 6; MAwait { (MarketPage).filter -ne $f } 'the next filter' }
    MAwait { (MarketPage).filter -eq '3' } 'the internal filter'
    Step 60
    MSide '0'
    MFocusRow 0; Step 60
    $p = MarketPage
    MRec 'equipment' 'old' 'item' "$($p.item) qty=$($p.qty) trade=$($p.canTrade)"
    if ($p.canTrade -eq '1' -and $p.qty -notmatch '^1/' -and (SVis 'QuantitySlider')) { MTrigger 'LT' { (MarketPage).qty -match '^1/' } 'LT: down to one' 900 }
    if ((MarketPage).canTrade -eq '1') {
        $g1 = MGear; $c2 = (MarketPage).credits
        MHold 'A' { (MarketPage).credits -ne $c2 } 'A held: one old unit sold'
        MAwait { (MGear) -ne $g1 } 'the equipment list after the sale' 300
        MRec 'equipment' 'old_sold' 'worth' (MWorth); MRec 'equipment' 'old_sold' 'gear' (MGear)
    }
    MClose 'equipment'
    # the net's judge (base_pages.ps1 -Mode check: each recorded field equal to the baseline's), field by field
    $got.GetEnumerator() | ForEach-Object { "$($_.Key) = $($_.Value)" } | Set-Content -LiteralPath (Join-Path $Out 'market.txt')
    $missing = @($got.Keys | Where-Object { -not $base.ContainsKey("$Size|pad|$_") })
    if ($missing.Count) { throw "cannot judge: market: the baseline lacks $($missing -join ', ')" }
    foreach ($k in $got.Keys) {
        $a = $got[$k]; $b = $base["$Size|pad|$k"]
        $show = if ($a.Length -gt 90) { $a.Substring(0, 90) + '...' } else { $a }
        Check ($a -eq $b) "market: $k = '$show'$(if ($a -ne $b) { " (the net's baseline: '$b')" }) (base_pages.ps1 -Mode check)"
    }
}
# dealers_probe.ps1's three parts on the engine's channel (its readers :22-28, its parts :67-207; each wait as stepped frames, its seconds x 60),
# the classic HUD (hud_style 0) as the net: A mount / unmount (its three cases, :62-66), B jettison 1 of N (SaveC706), C the final stage ($fbSave:
# SaveC701 at rank 10, the net's SaveC7BP). Each verdict of the net a check; a part that throws is the net's "the step failed" (:220), a failure.
$dpM6 = 'SaveC7M6.fl'   # (dealers_probe.ps1 Write-DerivedSaves :36-44: SaveC706 docked at Manhattan, its pos / rotate lines replaced)
function Row-Dealprobe {
    L '--- dealprobe (dealers_probe.ps1: the direct route of three window actions against the game''s own window, hud_style 0)'
    if ($script:DpWhy) { throw "cannot judge: dealprobe: $script:DpWhy" }
    $steps = Join-Path $Out 'dealprobe_steps.txt'
    function DPv([string]$verb) { $o = ((S $verb) | Out-String).TrimEnd(); Add-Content -LiteralPath $steps -Value "> $verb`r`n$o`r`n" -Encoding utf8; $o }
    function DNote([string]$s) { Add-Content -LiteralPath $steps -Value "# $s" -Encoding utf8 }
    function Verdict([bool]$ok, [string]$what) { DNote "$(if ($ok) { 'EQUAL ' } else { 'DIFFER' }) $what"; Check $ok "dealprobe: $($what -replace "`r`n\s*", ' | ')" }
    function DItems([string]$state) { @([regex]::Matches($state, 'item id=\d+ arch=(\S+) count=(\d+) health=(\S+) mounted=(\d) mission=\d hp=(\S*)') | ForEach-Object { "$($_.Groups[1]) $($_.Groups[5]) m$($_.Groups[4]) x$($_.Groups[2]) h$($_.Groups[3])" } | Sort-Object) -join '; ' }   # (:25)
    function ServerItems { ("$(S 'equipment')" -replace 'id=\d+ ', '' -split "`r?`n" | Where-Object { $_ -match 'arch=' } | ForEach-Object { $_.Trim() } | Sort-Object) -join '; ' }   # (:26)
    function ItemId([string]$state, [string]$arch, [string]$hp) { [regex]::Match($state, "item id=(\d+) arch=$arch count=\d+ health=\S+ mounted=\d mission=\d hp=$([regex]::Escape($hp))\b").Groups[1].Value }
    function MountedOn([string]$state, [string]$hp) { [regex]::Match($state, "item id=(\d+) arch=(\S+) count=\d+ health=\S+ mounted=1 mission=\d hp=$([regex]::Escape($hp))\s").Groups }
    function WaitItem([string]$id, [string]$mounted) { $null = StepUntil { (S 'dealprobe items') -match "item id=$id arch=\S+ count=\d+ health=\S+ mounted=$mounted " } "item $id mounted=$mounted" 600 2; Step 10 }   # (:46-49, 10 s)
    function OpenEquip { OpenSpot 'Equipment' 'IDS_HOTSPOT_EQUIPMENTDEALER' 'the equipment dealer window' { (S 'dealprobe state') -match 'window equip\s*$' }; Step 60 }   # (:51-56)
    function CloseEquip { $null = S 'click DealerCloseButton'; if (-not (TryUntil { (S 'dealprobe state') -match 'window none\s*$' } 600)) { DNote 'the window did not close by DealerCloseButton' } }   # (:58)
    $cases = @(   # (:62-66)
        @{ save = 'SaveC701.fl'; off = @('HpWeapon01'); what = 'ge_fighter: free 01 and 03, a lower class before a higher' },
        @{ save = $dpM6; off = @('HpWeapon05', 'HpWeapon01'); what = 'bh_elite: free 01 and 05, the class-5 one first' },
        @{ save = $dpM6; off = @('HpWeapon03', 'HpWeapon02'); what = 'bh_elite: free 02 and 03 of one class, the name decides' })
    # ---- A mount / unmount (:67-105)
    try {
        foreach ($c in $cases) {
            DNote "---- A mount / unmount ($($c.save)): $($c.what)"
            Load $c.save 0; OpenEquip
            $s0 = DPv 'dealprobe state'
            $guns = @(foreach ($hp in $c.off) { $g = MountedOn $s0 $hp; if (-not $g[1].Success) { throw "mount ($($c.save)): no gun on $hp" }; @{ id = $g[1].Value; arch = $g[2].Value; hp = $hp } })
            foreach ($g in $guns) { $null = DPv "dealprobe winmount $($g.id)"; WaitItem $g.id 0 }
            $wU = DPv 'dealprobe state'; $wUs = ServerItems
            $h = DPv "dealprobe hp $($guns[0].id)"
            Verdict ($h -match ' EQUAL$') "mount ($($c.save)): the hardpoint a mount takes, the game's rule on the data vs the window's 0x585F20 ($h) (dealers_probe.ps1:79)"
            $null = DPv "dealprobe winmount $($guns[0].id)"; WaitItem $guns[0].id 1
            $wM = DPv 'dealprobe state'; $wMs = ServerItems
            CloseEquip
            Load $c.save 0
            $d0 = DPv 'dealprobe state'
            $ids = @(foreach ($g in $guns) { ItemId $d0 $g.arch $g.hp })
            foreach ($id in $ids) { $null = DPv "dealprobe unmount $id"; WaitItem $id 0 }
            $dU = DPv 'dealprobe state'; $dUs = ServerItems
            $null = DPv "dealprobe mount $($ids[0])"; WaitItem $ids[0] 1
            $dM = DPv 'dealprobe state'; $dMs = ServerItems
            Verdict ((DItems $wU) -eq (DItems $dU)) "unmount ($($c.save)): the client list, window vs direct`r`n   window: $(DItems $wU)`r`n   direct: $(DItems $dU) (:91)"
            Verdict ($wUs -eq $dUs) "unmount ($($c.save)): the server's list, window vs direct`r`n   window: $wUs`r`n   direct: $dUs (:92)"
            Verdict ((DItems $wM) -eq (DItems $dM)) "mount ($($c.save)): the client list, window vs direct`r`n   window: $(DItems $wM)`r`n   direct: $(DItems $dM) (:93)"
            Verdict ($wMs -eq $dMs) "mount ($($c.save)): the server's list, window vs direct`r`n   window: $wMs`r`n   direct: $dMs (:94)"
            $null = DPv "dealprobe unmount $($ids[0])"; WaitItem $ids[0] 0
            $dU2 = DPv 'dealprobe state'
            OpenEquip
            $o = DPv 'dealprobe state'
            Verdict ((DItems $dU2) -eq (DItems $o)) "unmount ($($c.save)): the list before the window opened = the list with it open (:100)"
            $h2 = DPv "dealprobe hp $($ids[0])"
            Verdict ($h2 -match ' EQUAL$') "unmount then window ($($c.save)): the window's free hardpoint = the game's rule on the data ($h2) (:102)"
            CloseEquip
        }
    } catch { if ("$_" -match 'cannot judge|engine exited') { throw }; Check $false "dealprobe: mount : the step failed: $($_.Exception.Message) (dealers_probe.ps1:220)" }
    # ---- C the final stage (:161-207)
    try {
        DNote '---- C the final stage'
        Load $fbSave 0
        GotoRoom 'ShipDealer'
        $null = StepUntil { (S 'goto IDS_HOTSPOT_SHIPDEALER') -match '^clicked' } 'the ship dealer hotspot' 900 6
        $null = StepUntil { (S 'visible ShipTraderCancelButton') -match '^visible' } 'the ship dealer window' 1800 2
        Step 60
        $opened = $false
        foreach ($f in 0..2) {
            $null = DPv "click ShipTraderShipNameFrame$f"
            if (TryUntil { (S 'visible ShipTraderBuyButton') -match '^visible' } 300) {
                $null = DPv 'click ShipTraderBuyButton'
                if (TryUntil { (S 'dealprobe final') -match '^final ' } 900) { $opened = $true; DNote "ship $f bought into the final stage"; break }
            }
        }
        if (-not $opened) { throw 'final: no ship opened the final stage' }
        Step 60
        $a = DPv 'dealprobe final'
        Verdict ($a -match '-> EQUAL') "final at the opening: $a (:181)"
        $moved = $false
        foreach ($m in [regex]::Matches((DPv 'dealprobe state'), 'item id=(\d+) arch=\S+ count=\d+ health=\S+ mounted=\d ')) {
            if ((DPv "dealprobe selectheld $($m.Groups[1])") -match 'selected row') {
                Step 10
                $before = DPv 'dealprobe final'
                $null = DPv 'click BuySellTradeButton'; Step 30
                if ((DPv 'dealprobe final') -ne $before) { $moved = $true; break }
            }
        }
        $b = DPv 'dealprobe final'
        Verdict ($b -match '-> EQUAL') "final after a trade-in move ($(if ($moved) { 'moved' } else { 'none' })): $b (:197)"
        foreach ($delta in 0, -1) {
            $f = DPv 'dealprobe final'
            $net = [int][regex]::Match($f, ' net=(-?\d+)').Groups[1].Value; $cash = [int][regex]::Match($f, ' cash=(-?\d+)').Groups[1].Value
            $null = DPv "cash $($net + $delta - $cash)"
            $null = StepUntil { (S 'dealprobe final') -match " cash=$($net + $delta) " } 'the credits arrived' 600 2
            Step 30
            $cc = DPv 'dealprobe final'
            Verdict ($cc -match '-> EQUAL') "final with credits = net $(if ($delta) { $delta } else { '' }): $cc (:206)"
        }
    } catch { if ("$_" -match 'cannot judge|engine exited') { throw }; Check $false "dealprobe: final : the step failed: $($_.Exception.Message) (dealers_probe.ps1:220)" }
    # ---- B jettison 1 of N in space (:107-159)
    try {
        DNote '---- B jettison 1 of N (SaveC706)'
        $subLog = Join-Path $exeDir 'FLSubtitles.log'
        function NNLines { @(Select-String -LiteralPath $subLog -Pattern 'sound-start cargo_jettisoned ' -SimpleMatch -ErrorAction SilentlyContinue).Count }
        function Loot { @("$(S 'contacts all')" -split "`r?`n" | Where-Object { $_ -match '(?i)loot' }).Count }
        Load 'SaveC706.fl' 0 'space'
        $s0 = DPv 'dealprobe items'
        $m = [regex]::Matches($s0, 'item id=(\d+) arch=(\S+) count=(\d+) health=\S+ mounted=0 mission=0 hp=(\S*)') | Where-Object { [int]$_.Groups[3].Value -ge 2 } | Select-Object -First 1
        if (-not $m) { throw 'jettison: no unmounted stack of 2 or more on SaveC706' }
        $arch = $m.Groups[2].Value; $n0 = [int]$m.Groups[3].Value
        DNote "stack: arch $arch x$n0"
        $res = @{}; $count = 0
        foreach ($route in 'window', 'direct') {
            if ($route -eq 'direct') { Load 'SaveC706.fl' 0 'space' }
            $s = DPv 'dealprobe items'
            $id = [regex]::Match($s, "item id=(\d+) arch=$arch count=$n0 ").Groups[1].Value
            $loot0 = Loot; $nn0 = NNLines
            if ($route -eq 'window') {
                $null = S 'tap USER_INVENTORY'
                if (-not (TryUntil { (S 'visible NN_Inventory') -match '^visible' } 240)) { DNote 'the game dropped the inventory command: sent again'; $null = S 'tap USER_INVENTORY'; $null = StepUntil { (S 'visible NN_Inventory') -match '^visible' } 'the inventory window' 600 2 }
                WaitStill   # (the window's slide: the game drops what comes during it; the net's round trips let frames pass here, held ones do not)
                $sel = DPv "dealprobe invselect $id"
                $view = [regex]::Match($sel, ' view=(ItemView0\d)').Groups[1].Value
                if (-not $view) { throw "the row is not on the window's page ($sel)" }
                Step 10
                $null = DPv "click $view"
                $null = StepUntil { (S 'visible JettisonButton') -match '^visible' } 'the game''s jettison button' 600 2
                $null = DPv 'click JettisonButton'
                $null = StepUntil { (S 'visible JettisonAcceptButton') -match '^visible' } 'the jettison panel' 600 2
                $count = [int][regex]::Match((DPv 'dealprobe invcount'), 'count\(\+0x93C\)=(\d+)').Groups[1].Value
                DNote "the panel's count at its opening: $count (of $n0)"
                $null = DPv 'click JettisonAcceptButton'
                $null = StepUntil { (S 'visible JettisonAcceptButton') -notmatch '^visible' } 'the panel closed by its accept' 600 2
                $null = S 'tap USER_INVENTORY'
                $null = StepUntil { (S 'visible JettisonButton') -notmatch '^visible' } 'the inventory closed' 900 2
            } else { $null = DPv "dealprobe jettison $id $count" }
            $script:dpN1 = "$n0 (unchanged)"
            $null = TryUntil { $v = [regex]::Match((S 'dealprobe items'), "item id=$id arch=$arch count=(\d+) ").Groups[1].Value; if ($v -ne "$n0") { $script:dpN1 = $(if ($v) { $v } else { 'gone' }); $true } else { $false } } 900
            $null = TryUntil { (Loot) -gt $loot0 } 600; $loot1 = Loot
            $null = TryUntil { (NNLines) -gt $nn0 } 600; $nn1 = NNLines
            $res[$route] = "count $n0 -> $($script:dpN1), loot contacts +$($loot1 - $loot0), NN line cargo_jettisoned +$($nn1 - $nn0)"
            DNote "$route : $($res[$route])"
            # (the drive's own guard, not the net's: a window route that took nothing out would make an equal of two nothings)
            if ($route -eq 'window' -and $script:dpN1 -match 'unchanged') { throw "cannot judge: dealprobe: jettison: the window route left the stack at $n0" }
        }
        Verdict ($res.window -eq $res.direct) "jettison: window vs direct`r`n   window: $($res.window)`r`n   direct: $($res.direct) (:158)"
    } catch { if ("$_" -match 'cannot judge|engine exited') { throw }; Check $false "dealprobe: jettison : the step failed: $($_.Exception.Message) (dealers_probe.ps1:220)" }
}
# ap_under_window.ps1's row matrix (not -Fight) on the engine's channel (SaveC702, the copy's own style): a goto off the nose flown under each
# window (page, map, inventory, story, stats, turret; none the control), its readers (:19-29) and checks (:60-86), its settles as frames
function Row-Apwindow {
    L '--- apwindow (ap_under_window.ps1: the autopilot flies on under each window; the pad''s stick goes to the window)'
    Load 'SaveC702.fl' -1 'space'
    function AShip {   # (ap_under_window.ps1:19-26)
        $s = "$(S 'ship')"
        $p = [regex]::Match($s, 'speed=(\S+) pos=\((-?\d+),(-?\d+),(-?\d+)\)')
        $f = [regex]::Match($s, 'forward=\((\S+?),(\S+?),(\S+?)\) throttle=(\S+)')
        [pscustomobject]@{ Speed = [double]$p.Groups[1].Value; Pos = [double[]]($p.Groups[2].Value, $p.Groups[3].Value, $p.Groups[4].Value)
                           Fwd = [double[]]($f.Groups[1].Value, $f.Groups[2].Value, $f.Groups[3].Value); Throttle = [double]$f.Groups[4].Value }
    }
    function Dist([double[]]$a, [double[]]$b) { [Math]::Sqrt(($a[0] - $b[0]) * ($a[0] - $b[0]) + ($a[1] - $b[1]) * ($a[1] - $b[1]) + ($a[2] - $b[2]) * ($a[2] - $b[2])) }
    function Deg([double[]]$a, [double[]]$b) { [Math]::Acos([Math]::Max(-1, [Math]::Min(1, $a[0] * $b[0] + $a[1] * $b[1] + $a[2] * $b[2]))) * 57.29578 }
    function Mouse { [regex]::Match("$(S 'state')", 'mouse=\((-?\d+),(-?\d+)\)').Value }
    $opens = @{ none = 'version'; turret = 'tap USER_NAV_MAP'; map = 'tap USER_NAV_MAP'; inventory = 'tap USER_INVENTORY'; story = 'tap USER_STORY_STAR'; stats = 'tap USER_PLAYER_STATS'; page = 'ui options open' }   # (:32-33)
    $closes = @{ none = 'version'; turret = 'tap USER_NAV_MAP'; map = 'tap USER_NAV_MAP'; inventory = 'tap USER_INVENTORY'; story = 'tap USER_STORY_STAR'; stats = 'tap USER_PLAYER_STATS'; page = 'ui options close' }
    Clear-FLPad; Set-FLPad -LX 0.01; Step 20; Clear-FLPad; Step 20   # (:39)
    foreach ($r in 'page', 'map', 'inventory', 'story', 'stats', 'turret', 'none') {   # (the net's -Row default, :8)
        L "  -- $r"
        if ($r -eq 'turret') { L "  turret: $(S 'tap USER_AUTO_TURRET')"; Step 10 }
        L "  open: $(S $opens[$r])"
        if ($r -notin 'page', 'none') { $null = StepUntil { (Get-FLMode) -eq 'space-ui' } "$r open" 900 2 }   # (15 s, :45)
        Step 10
        $mode = Get-FLMode
        $a = AShip
        $side = [double[]]($a.Fwd[2], 0, -$a.Fwd[0])   # (a goal sideways of the nose, :49-51)
        $goal = 0..2 | ForEach-Object { [Math]::Round($a.Pos[$_] + 40000 * $side[$_]) }
        # Fails closed on what the last row left: a goto the game still flies would pass this row with no start of its own
        # (a stop with no cancel leaves the game's directive, 4 Dec 2026: every other row passed falsely)
        $pre = Get-FLAutopilot
        if ($pre.Mode -ne 'off' -or $pre.Op -ne 'freeflight') {
            Check $false "apwindow: ${r}: not started: the last row left the autopilot $($pre.Mode), the game's op $($pre.Op) (free flight wanted)"
            $null = S $closes[$r]
            if ($r -notin 'page', 'none') { $null = StepUntil { (Get-FLMode) -eq 'space' } "$r closed" 900 2 }
            if ($r -eq 'turret') { $null = S 'tap USER_AUTO_TURRET' }
            $null = S 'ap stop'; Step 200
            continue
        }
        $st = "$(S "ap start goto $($goal -join ' ')")"
        if ($st -match '^refused|unknown mode') { throw "apwindow: ${r}: the autopilot: $st" }
        L "  goto $($goal -join ' '): $st | $(S 'ap status')"
        $m0 = Mouse
        $b = AShip; $t = (Get-FLAutopilot).Time
        Step 400
        $c = AShip; $ap = Get-FLAutopilot
        L "  mode $mode, ap $($ap.Mode) op $($ap.Op), speed $($b.Speed) -> $($c.Speed), throttle $($c.Throttle), turned $([Math]::Round((Deg $b.Fwd $c.Fwd), 1)) deg, moved $([Math]::Round((Dist $b.Pos $c.Pos))) m, cursor $m0 -> $(Mouse)"
        Check ($r -in 'page', 'none' -or $mode -eq 'space-ui') "apwindow: $r open: the game says a window has the cursor ($mode) (ap_under_window.ps1:60)"
        Check ($ap.Time -gt $t) "apwindow: $r open: the autopilot's clock moves (:61)"
        Check ($ap.Mode -eq 'goto') "apwindow: $r open: the mode stays ($($ap.Mode)) (:62)"
        Check ((Dist $b.Pos $c.Pos) -gt 30) "apwindow: $r open: the ship moves ($([Math]::Round((Dist $b.Pos $c.Pos))) m) (:63)"
        if ($r -ne 'none') { Check ((Deg $c.Fwd $side) -lt 12) "apwindow: $r open: the ship has turned to the goal ($([Math]::Round((Deg $c.Fwd $side))) deg off) (:64)" }
        Check ((Mouse) -eq $m0) "apwindow: $r open: the cursor stays the window's ($m0 -> $(Mouse)) (:65)"
        $m1 = Mouse
        Set-FLPad -LX 1; Step 30; Clear-FLPad; Step 5   # (:68)
        $ap = Get-FLAutopilot
        if ($r -eq 'turret') {
            Set-FLPad -RX 0.8 -RY 0.5; Step 40; Clear-FLPad; Step 30
            Check ((Mouse) -ne $m1) "apwindow: turret under the map: the pad's cursor stays where it was moved ($m1 -> $(Mouse)) (:72)"
            $null = S 'tap USER_AUTO_TURRET'
        }
        if ($r -eq 'none') {
            Check ($ap.Mode -eq 'off') "apwindow: control, no window: the pad's stick hands back ($($ap.Mode)) (:76)"
            $null = S 'ap stop'; Step 200
            continue
        }
        Check ($ap.Mode -eq 'goto') "apwindow: $r open: the pad's stick does not hand back ($($ap.Mode)) (:80)"
        L "  close: $(S $closes[$r])"
        if ($r -notin 'page', 'none') { $null = StepUntil { (Get-FLMode) -eq 'space' } "$r closed" 900 2 }
        Step 20
        Check ((Get-FLAutopilot).Mode -eq 'goto') "apwindow: $r closed: the autopilot still flies (:86)"
        $null = S 'ap stop'; Step 200   # (Stop-Row, :31)
        Clear-FLPad
    }
}
# ship_buy_pad.ps1 section buy (:424-638), its steps 1, 3, 4 and 9 (A held on BUY SHIP and the purchase's sum) on the engine's channel: the
# game's own windows (hud_style 0), the net's rank-4 copy of SaveC701 (the stick copy, its Make-Copies line), its readers (:120-147) and the
# finding of a ship row the game sells (:269-311), each wait in stepped frames (its seconds x 60). A step that throws is the net's FAIL (:96);
# its Skip (NOT RUN) is "cannot judge" here.
function Row-Shipbuy {
    L '--- shipbuy (ship_buy_pad.ps1 section buy, steps 1, 3, 4, 9: A held on BUY SHIP, the purchase''s sum; hud_style 0)'
    Load $stickCopy 0
    $rxBuy = '^Continue'; $rxShipRow = '^ShipTraderShipName(Icon)?Frame\d'; $rxItem = '^Item(View|Button)\d'   # (:58-61)
    function AHeld { [double](BField 'aHeld') }   # (:123)
    function ShipName { [regex]::Match((S 'uistrip data'), 'ship "([^"]*)" credits').Groups[1].Value }   # (:126)
    function IsFinal { (SVis 'ContinueButton') -or (SVis 'BackToShipDealer') }   # (:141)
    function ReadOffer {   # (:128-133)
        $m = [regex]::Match((S 'uistrip data'), 'ship sel=(-?\d+) refusal=(\d+) level=(-?\d+) price=(-?\d+) budget=(-?\d+) credits=(-?\d+)')
        if (-not $m.Success) { return $null }
        [pscustomobject]@{ Sel = [int]$m.Groups[1].Value; Refusal = [int]$m.Groups[2].Value; Level = [int]$m.Groups[3].Value; Price = [int]$m.Groups[4].Value
                           Budget = [int]$m.Groups[5].Value; Credits = [int]$m.Groups[6].Value }
    }
    function FindRow {   # (:269-288; a level refusal left over cleared at +0x3FC as the net does, said in the log)
        foreach ($k in 'Down', 'Down', 'Down', 'Up', 'Up', 'Up', 'Up', 'Up', 'Up') {
            if ((BField 'focused') -match $rxShipRow) {
                Step 10
                $o = ReadOffer
                if (-not $o) { Press 'A'; Step 10; $o = ReadOffer }
                if ($o -and $o.Refusal -eq 1) {
                    $at = (CtlOf 'NN_ShipTrader') + 0x3FC + 4 * $o.Sel
                    L "  the row's level refusal (level $($o.Level)) stood with the copy's rank: +0x3FC poked to 0: $(S ('poke 0x{0:X} 00 00 00 00' -f $at))"
                    Press 'A'; Step 10; $o = ReadOffer
                }
                if ($o -and $o.Refusal -eq 0 -and (SVis 'ShipTraderBuyButton')) { return $o }
                $script:sbLast = $o
            }
            Press $k
        }
        $null
    }
    function PickShip {   # (:289-298)
        foreach ($try in 1..3) {
            if (-not (SVis 'ShipTraderShipName0')) {
                RoomReady
                if ((S 'hotspots') -notmatch '(?m)^IDS_HOTSPOT_SHIPDEALER\s') { GotoRoom 'ShipDealer' }
                $null = StepUntil { (S 'goto IDS_HOTSPOT_SHIPDEALER') -match '^clicked' } 'the ship dealer hotspot' 900 6
                $null = StepUntil { SVis 'ShipTraderShipName0' } 'ShipTraderShipName0 open' 1500 2
                WaitStill
            }
            $o = FindRow
            if ($o) { return $o }
            CloseWin 'ShipTraderCancelButton'
        }
        throw "cannot judge: shipbuy: no ship row without a refusal in 3 openings (last read: $($script:sbLast))"
    }
    function ToFinal {   # (:299-305: A let go the moment the final stage stands)
        Set-FLPad -Buttons @('A'); try { $null = StepUntil { IsFinal } 'the final stage' 720 2 } finally { Rest }
        WaitStill
        $null = StepUntil { (BField 'focused') -match "$rxBuy|$rxItem" } 'the final stage''s entry focus' 300 2
    }
    function EnsureFinal { if (IsFinal) { return }; try { $script:sbOffer = PickShip; ToFinal } catch { if ("$_" -match 'cannot judge') { throw }; throw "cannot judge: shipbuy: the final stage not reached: $_" } }   # (:306-311)
    function FreshHold([string]$rx) {   # (:312-322: A down until the line comes or 4 s are out; how many lines came)
        $m = EvMark; Set-FLPad -Buttons @('A')
        try { $null = TryUntil { (EvCount $m $rx) -gt 0 } 240 2 } finally { Rest }
        Step 10; EvCount $m $rx
    }
    function SumFields([int]$price) {   # (:324-331: NN_Dealer +0x9F8, +0x9FC, the trade-in under the price)
        $c = CtlOf 'NN_Dealer'; if (-not $c) { return $null }
        $p = Peek32 ($c + 0x9F8); $t = Peek32 ($c + 0x9FC)
        L "  NN_Dealer +0x9F8 $p, +0x9FC $t; the ship costs $price"
        if ($t -le 0 -or $t -ge $price) { return $null }
        [pscustomobject]@{ Price = $price; Trade = [double]$t }
    }
    # step 1 (:426-440): the first stage, A held on BUY and kept down 2 s more: the final stage, no purchase
    $script:sbOffer = PickShip
    L "  the row: $($script:sbOffer)"
    $ship0 = ShipName; $c = Cash; $m = EvMark
    Set-FLPad -Buttons @('A')
    try {
        $null = StepUntil { (EvCount $m 'pad ship buy: clicked ShipTraderBuyButton') -gt 0 } 'pad ship buy' 360 2
        Check $true 'shipbuy: step 1: pad ship buy: clicked ShipTraderBuyButton (ship_buy_pad.ps1:432)'
        $null = StepUntil { (IsFinal) -and (BField 'screen') -match '^(equipment|commodity)$' -and (AHeld) -ge 2 } 'the final stage, A counted 2 s there' 960 2
    } finally { Rest; Step 10 }
    Check ((EvCount $m 'pad ship trade') -eq 0) 'shipbuy: step 1: no pad ship trade line (:436)'
    Check ((ShipName) -eq $ship0 -and (Cash) -eq $c) "shipbuy: step 1: the ship '$(ShipName)' and credits $(Cash) unchanged (:437)"
    WaitStill
    # step 3 (:450-459): A down 0.3 s on BUY SHIP and let go: nothing
    EnsureFinal
    if ((BField 'focused') -notmatch $rxBuy) { throw "cannot judge: shipbuy: step 3: focused=$(BField 'focused'), not BUY SHIP" }
    $ship0 = ShipName; $c = Cash; $m = EvMark
    Set-FLPad -Buttons @('A'); try { $null = StepUntil { (AHeld) -ge 0.3 } 'A counted 0.3 s on this screen' 618 2 } finally { Rest }
    Step 10
    Check ((EvCount $m 'pad ship trade') -eq 0) 'shipbuy: step 3: no click line (:456)'
    Check ((ShipName) -eq $ship0 -and (Cash) -eq $c) 'shipbuy: step 3: credits and ship unchanged (:457)'
    Check ((AHeld) -eq 0 -and (IsFinal)) "shipbuy: step 3: the count back at 0 ($(AHeld)), the window open (:458)"
    # step 4 (:460-467): a tap, then a second tap: BUY SHIP has no tap
    EnsureFinal
    if ((BField 'focused') -notmatch $rxBuy) { throw "cannot judge: shipbuy: step 4: focused=$(BField 'focused'), not BUY SHIP" }
    $ship0 = ShipName; $c = Cash; $m = EvMark
    Set-FLPad -Buttons @('A'); Step 3; Rest; Step 8; Set-FLPad -Buttons @('A'); Step 3; Rest; Step 8   # (Tap: 3 frames down, 8 after, :108)
    Check ((EvCount $m 'pad ship trade|ContinueButton') -eq 0) 'shipbuy: step 4: BUY SHIP has no tap: no click line (:465)'
    Check ((ShipName) -eq $ship0 -and (Cash) -eq $c -and (IsFinal)) 'shipbuy: step 4: credits, ship and window unchanged (:466)'
    # step 9 (:550-571): a real purchase, nothing transferred: the credits are the game's sum
    EnsureFinal
    $null = WalkFocus $rxBuy @('LB', 'LB', 'RB', 'RB')
    if ((BField 'focused') -notmatch $rxBuy) { throw "cannot judge: shipbuy: step 9: focused=$(BField 'focused'), not BUY SHIP" }
    $ship0 = ShipName; $c = Cash
    $sum = SumFields $script:sbOffer.Price
    $n = FreshHold 'pad ship trade: clicked ContinueButton'
    Check ($n -eq 1) "shipbuy: step 9: pad ship trade: clicked ContinueButton ($n lines) (:558)"
    if (-not $n) { return }
    $null = StepUntil { (BField 'screen') -eq 'room' } 'screen room' 1200 2
    $null = StepUntil { (Cash) -ne $c } 'the credits moved' 600 2
    Check ((ShipName) -ne $ship0) "shipbuy: step 9: uistrip data names the new ship '$(ShipName)', was '$ship0' (:562)"
    if ($sum) {
        $want = $c - $sum.Price + $sum.Trade
        Check ([Math]::Abs((Cash) - $want) -lt 1) "shipbuy: step 9: credits $c - price $($sum.Price) + trade-in $($sum.Trade) = $want, worth reads $(Cash) (:565)"
    } else { $cannot.Add("shipbuy: step 9 sum: NN_Dealer +0x9FC read no trade-in under the ship's price $($script:sbOffer.Price): the sum not judged; credits $c -> $(Cash) (:566)") }
    Step 60
    $s = "$(S 'bases')"
    Check ((BField 'screen' $s) -eq 'room' -and (BField 'count' $s) -ne '0') "shipbuy: step 9: the room back, the pad's prompts back: screen=$(BField 'screen' $s) count=$(BField 'count' $s) (:569)"
}

# HUD 2's docked pages under the pad's cursor (`hud2 core dock status`: page=, row=, cursor= 0 none 1 hidden 2 shown, pointer=, place=)
function DockPage {
    $s = "$(S 'hud2 core dock status')" -replace "[\r\n]+", ' '
    $f = { param($k) [regex]::Match($s, "(?<!\w)$k=(\S+)").Groups[1].Value }
    $acts = [regex]::Match($s, ' basket=(\S*)').Groups[1].Value
    [pscustomobject]@{ Page = & $f 'page'; Drawn = & $f 'drawn'; Row = [int](& $f 'row'); Cursor = & $f 'cursor'; Pointer = ((& $f 'pointer') -split ',at=')[0]
                       Place = & $f 'place'; Text = & $f 'textFirst'; Basket = $acts }
}
function DockUp([string]$page, [string]$what) { $null = StepUntil { $d = DockPage; $d.Page -eq $page -and $d.Drawn -eq '1' } $what 1500 5; Step 60 }
function StickL([double]$lx, [double]$ly, [int]$frames = 20) { Set-FLPad -LX $lx -LY $ly; Step $frames; Rest; Step 20 }
function CursorOn([string]$what, [string]$dir = 'Down') {
    Press $dir 20
    $a = DockPage
    Check ($a.Cursor -eq '1' -and (BField 'cursorShown') -eq '0') "pagecursor: ${what}: the D-pad drives the rows, no cursor (row $($a.Row), cursor $($a.Cursor))"
    StickL 0.4 -0.5
    $b = DockPage
    Check ($b.Cursor -eq '2' -and (BField 'cursorShown') -eq '1' -and (BField 'arrowHidden') -eq '0' -and $b.Pointer -ne $a.Pointer) "pagecursor: ${what}: the left stick shows the cursor and moves it ($($a.Pointer) -> $($b.Pointer))"
    Check ($b.Row -eq $a.Row) "pagecursor: ${what}: ... and walks no row (row $($a.Row) -> $($b.Row))"
    Press $(if ($dir -eq 'Down') { 'Up' } else { 'Left' }) 20
    $d = DockPage
    Check ($d.Cursor -eq '1' -and (BField 'cursorShown') -eq '0') "pagecursor: ${what}: the D-pad hides it again (row $($d.Row))"
}
function Row-Pagecursor {
    L '--- pagecursor (HUD 2''s docked pages: one rule of the left stick, the D-pad and A)'
    Load 'SaveC701.fl' 2
    GotoRoom 'Bar'
    DockUp '3' 'the bar''s page'
    $null = S 'mouse 1200 60'
    CursorOn 'the bar' 'Right'
    foreach ($p in @(@('8', 'IDS_HOTSPOT_NEWSVENDOR', 'the news'), @('7', 'IDS_HOTSPOT_MISSIONVENDOR', 'the job board'))) {
        $null = StepUntil { (S "goto $($p[1])") -match '^clicked' } "the room's $($p[1])" 120 1
        DockUp $p[0] $p[2]
        CursorOn $p[2]
        $was = DockPage
        Press 'RB' 60; Press 'LB' 60
        $now = DockPage
        Check ($now.Page -eq $was.Page -and $now.Row -eq $was.Row) "pagecursor: $($p[2]): LB and RB step no room while it is open (page $($was.Page) -> $($now.Page))"
        if ($p[0] -eq '8') {
            Press 'RS' 60; $o = (DockPage).Text
            Press 'RS' 60; $c = (DockPage).Text
            Check ($o -eq '-1' -and $c -eq '0') "pagecursor: the news: the right stick's press opens the picture and shuts it (textFirst $o, $c)"
        }
        Press 'B' 10
        DockUp '3' 'the bar''s page again'
    }
    foreach ($p in @(@('5', 'status', 'STATUS'), @('6', 'log', 'the LOG'))) {
        $null = S "nnprobe open $($p[1])"
        DockUp $p[0] $p[2]
        CursorOn $p[2]
        Press 'B' 10
        DockUp '3' 'the bar''s page again'
    }
    # a second RB while the first one's window slides in (INVENTORY, RB, RB): it counts, STATUS's page standing in for the window meanwhile
    $null = S 'tap USER_INVENTORY'
    $null = StepUntil { $n = "$(S 'nnwin')"; $n -match ' open=0x66 ' -and $n -match ' busy=0 ' } 'the inventory' 600 5; Step 20
    $at = { "$([regex]::Match("$(S 'nnwin')", 'open=\S+ held=\S+ busy=\S+').Value) page=$((DockPage).Page)" }
    Press 'RB' 36; L "  36 frames after RB: $(& $at)"
    Press 'RB' 4; L "  4 frames after the second RB: $(& $at)"
    $info = TryUntil { "$(S 'nnwin')" -match ' open=0x6a ' } 400 5
    Check $info "pagecursor: RB, and RB again in the slide: both count, from INVENTORY over STATUS to INFO ($([regex]::Match("$(S 'nnwin')", 'open=\S+ held=\S+').Value))"
    WaitStill
    if ($info) { $null = S 'tap USER_HELP' }
    $null = StepUntil { $n = "$(S 'nnwin')"; $n -match ' open=0x0 ' -and $n -match ' busy=0 ' } 'INFO closed' 600 5
    DockUp '3' 'the bar''s page again'
    OpenDealer 'the equipment dealer''s page' { $d = DockPage; $d.Page -eq '2' -and $d.Drawn -eq '1' }
    Step 60
    CursorOn 'the dealer'
    # STATUS and the LOG over the dealer's page: X filters, Y sorts, B and View close them, and the dealer's page stands again as it was
    Press 'Down' 20
    $was = DockPage
    $null = S 'nnprobe open status'
    DockUp '5' 'STATUS over the dealer'
    $said = { param($k) [regex]::Match(("$(S 'hud2 core dock status')" -replace "[\r\n]+", ' '), "(?<!\w)$k=(\S+)").Groups[1].Value }
    $s0 = "$(& $said 'groups') $(& $said 'byName')"
    Press 'X' 30; Press 'Y' 30
    $s1 = "$(& $said 'groups') $(& $said 'byName')"
    Press 'Y' 30; Press 'X' 30; Press 'X' 30; Press 'X' 30
    $s2 = "$(& $said 'groups') $(& $said 'byName')"
    Check ($s0 -eq '0 0' -and $s1 -eq '1 1' -and $s2 -eq '0 0') "pagecursor: STATUS: X walks its groups round, Y its order ($s0 -> $s1 -> $s2)"
    Press 'B' 10
    DockUp '2' 'the dealer again after STATUS'
    Check ((DockPage).Row -eq $was.Row) "pagecursor: STATUS over the dealer: closed, the dealer's page stands again with its row (row $($was.Row) -> $((DockPage).Row))"
    $null = S 'nnprobe open log'
    DockUp '6' 'the LOG over the dealer'
    Press 'Back' 10
    DockUp '2' 'the dealer again after the LOG'
    Check ((DockPage).Row -eq $was.Row -and "$(S 'nnwin')" -match ' open=0x0 ') "pagecursor: the LOG over the dealer: View closes it, no map opens, the dealer's page stands again (row $((DockPage).Row))"
    # A with the cursor: the row it points at; after the D-pad: the row in hand, whatever the hidden pointer rests on
    $at = [regex]::Match("$(S 'hud2 core dock where 2 1 4')", 'at (-?\d+) (-?\d+)')
    if (-not $at.Success) { throw 'cannot judge: pagecursor: the dealer''s fifth row is not drawn' }
    $null = S "mouse $($at.Groups[1].Value) $($at.Groups[2].Value)"
    StickL 0.3 0 3
    Press 'A' 30
    Check ((DockPage).Row -eq 4) "pagecursor: the dealer: A takes the row the cursor points at (row $((DockPage).Row), pointed 4)"
    Press 'Up' 20
    $r = DockPage
    Press 'A' 40
    $k = DockPage
    Check ($r.Row -eq 3 -and $k.Row -eq 3 -and ($k.Place -ne '-1' -or $k.Basket)) "pagecursor: the dealer: after the D-pad A is the row in hand's, not the resting pointer's (row $($r.Row) -> $($k.Row), place $($k.Place), basket '$($k.Basket)')"
    if ($k.Place -eq '-1') { throw 'cannot judge: pagecursor: no hardpoint was asked for this item' }
    $seen = @($k.Place)
    foreach ($y in 1, -1) { StickL 0 $y 20; $seen += (DockPage).Place }
    Check ($seen[1] -ne $seen[0] -or $seen[2] -ne $seen[1]) "pagecursor: choosing a hardpoint: the left stick walks the places ($($seen -join ' -> ')), no cursor (cursor $((DockPage).Cursor))"
    # in flight, the pointer resting on the page (the game's arrow is up over it, the mode reads space-ui): its presses are the page's still
    Load 'SaveC702.fl' -1 'space'
    $null = S 'nnprobe open status'
    DockUp '5' 'STATUS in flight'
    CursorOn 'STATUS in flight'
    Press 'B' 30
    Check ((DockPage).Page -eq '0') "pagecursor: STATUS in flight: B closes it (page $((DockPage).Page))"
    $null = S 'nnprobe open log'
    DockUp '6' 'the LOG in flight'
    Press 'Back' 30
    Check ((DockPage).Page -eq '0' -and "$(S 'nnwin')" -match ' open=0x0 ') "pagecursor: the LOG in flight: View closes it, nothing else opens (page $((DockPage).Page))"
    $null = S 'nnprobe open status'
    DockUp '5' 'STATUS in flight again'
    Press 'Start' 60
    $menu = { "$(S 'bases')" -match '(?<!\w)modal=1' -or "$(S 'uiitems')" -match '(?m)^\S*(Resume|LoadGame|Quit)\S*\s' }
    $up = & $menu
    Check $up "pagecursor: STATUS in flight: Start opens the game's menu over it"
    if ($up) { Press 'Start' 60 }
}
# A value of the game's own (the dev build's `peek`): '' where the build has no such command
function Peek4([string]$at) { $m = [regex]::Match("$(S "peek $at 4")", ':\s*((?:[0-9A-Fa-f]{2} ){3}[0-9A-Fa-f]{2})'); if ($m.Success) { [BitConverter]::ToUInt32([byte[]]@($m.Groups[1].Value -split ' ' | ForEach-Object { [Convert]::ToByte($_, 16) }), 0) } else { '' } }
function Row-Bannerwait {
    L '--- bannerwait (the objective banner waits under a docked page of HUD 2, and comes after it)'
    Load 'Save3a48.fl' 2
    if ("$(Peek4 '0x67232C')" -eq '') { throw 'cannot judge: bannerwait: this build has no peek (a dev build does)' }
    $null = S 'nnprobe open status'
    DockUp '5' 'STATUS'
    $null = S 'tap USER_DISPLAY_LAST_OBJECTIVE'
    Step 60
    $shown = Peek4 '0x672400'; $queued = Peek4 '0x67232C'
    if ($queued -eq 0 -and $shown -eq 0) { throw 'cannot judge: bannerwait: the save queued no objective' }
    Check ($shown -eq 0 -and $queued -ge 1) "bannerwait: under STATUS the objective is queued, its banner not up (banner $shown, queue $queued)"
    Press 'B' 10
    $up = TryUntil { (Peek4 '0x672400') -ne 0 } 300
    Check $up 'bannerwait: STATUS closed: the banner comes'
    $done = TryUntil { (Peek4 '0x672400') -eq 0 -and (Peek4 '0x67232C') -eq 0 } 1800 5
    Check $done 'bannerwait: ... and goes when it has been read, the queue empty'
}
function Row-Deathlog {
    L '--- deathlog (the log after a death: HUD 2''s page, and the game''s own window when the pages give back)'
    Load 'SaveC702.fl' 2 'space'
    $null = S 'selfdestruct'
    DockUp '6' 'the LOG after the death'
    $null = S 'hud2 core dock off'
    $own = TryUntil { "$(S 'nnwin')" -match ' open=0x67 ' } 300
    $null = S 'hud2 core dock on'
    Check $own "deathlog: the page given back: the game's own window stands, with its buttons ($([regex]::Match("$(S 'nnwin')", 'open=\S+').Value))"
}

# A row's line in rows.tsv: fail when a check of it failed, cannot when it could not judge, pass otherwise (a row judging nothing has failed)
function RowLine([string]$r, [int]$c0, [int]$k0, [int]$b0) {
    $state = if ($bad.Count -gt $b0) { 'fail' } elseif ($cannot.Count -gt $k0) { 'cannot' } else { 'pass' }
    $why = if ($state -eq 'fail') { @($bad)[$b0..($bad.Count - 1)] } elseif ($state -eq 'cannot') { @($cannot)[$k0..($cannot.Count - 1)] } else { @() }
    Add-Content -LiteralPath $rowsTsv ("{0}`t{1}`t{2}`t{3}" -f $r, $state, ($script:checks - $c0), (($why -join '; ') -replace '[\t\r\n]+', ' '))
}

$exit = 0
$t0 = Get-Date
# the build in place first (a new instance is made by it), then the player files as they stand, which the drive puts back
if ($World) { L "world: the build its make deployed ($exeDir), no snapshot (the world's own folder)" }
else {
    $dep = & (Join-Path $Checkout 'tools\test\deploy.ps1') -Release -NoBuild -NoStart -Instance $Instance 2>&1 | ForEach-Object { "$_" }
    L "deploy: $(($dep | Select-Object -Last 1))"
}
Assert-FLWillLoad $exeDir; Assert-FLDataSeparate; Assert-FLNoFullscreen $exeDir
$saves = Get-FLSaveDir
if (-not $saves.StartsWith($inst, [StringComparison]::OrdinalIgnoreCase)) { L "REFUSED: the instance's saves are not inside it ($saves): a fixture is never copied outside the instance"; exit 1 }
if (-not $World) { Take-Snap }
if ('final' -in $Rows) {   # SaveC7PM: SaveC701 at rank 10, so the ship dealer sells (pad_page_moves.ps1 Make-PM); written before the game lists its saves
    [IO.File]::WriteAllText((Join-Path $saves 'SaveC7PM.fl'), [regex]::Replace([IO.File]::ReadAllText((Join-Path $saves 'SaveC701.fl')), '(?m)^rank = \d+', 'rank = 10'), [Text.Encoding]::ASCII)
}
if (@($Rows | Where-Object { $_ -in 'repair', 'ships' }).Count) {
    # SaveC7BP as base_pages.ps1 Write-DerivedSave writes it (rank 10: the ship dealer sells; four items damaged: repair has rows), every edit
    # counted (each line exactly once, or the rows cannot judge: never a save with fewer damaged items); bytes through Latin-1, only those lines change
    $enc = [Text.Encoding]::GetEncoding(28591)
    $src = Join-Path $saves 'SaveC701.fl'
    if (-not (Test-Path -LiteralPath $src)) { $script:DealerWhy = "no SaveC701.fl in $saves" }
    else {
        $t = $enc.GetString([IO.File]::ReadAllBytes($src))
        $miss = @()
        $edits = [ordered]@{ '(?m)^rank = \d+' = 'rank = 10' }
        foreach ($hp in @(@('HpShield01', '0.5'), @('HpThruster01', '0.4'), @('HpWeapon01', '0.3'), @('HpWeapon02', '0.6'))) { $edits["(?m)^(equip = \d+, $($hp[0]), )1(?=\r?$)"] = "`${1}$($hp[1])" }
        foreach ($rx in $edits.Keys) { $n = [regex]::Matches($t, $rx).Count; if ($n -ne 1) { $miss += "/$rx/ $n times" } else { $t = [regex]::Replace($t, $rx, $edits[$rx]) } }
        if ($miss.Count) { $script:DealerWhy = "SaveC701.fl does not take the derived save's edits once each: $($miss -join '; ')" }
        else { [IO.File]::WriteAllBytes((Join-Path $saves $dealerSave), $enc.GetBytes($t)); $script:DealerWhy = '' }
    }
    L "dealer save: $(if ($script:DealerWhy) { $script:DealerWhy } else { "$dealerSave (SaveC701 at rank 10, four items damaged)" })"
}
if (@($Rows | Where-Object { $_ -in 'finalbuy', 'dealprobe' }).Count) {   # (final_buy.ps1 Write-DerivedSaves, :48-52: SaveC701 at rank 10, as ASCII; dealers_probe.ps1's SaveC7BP, :37-39, the same)
    $src = Join-Path $saves 'SaveC701.fl'
    if (-not (Test-Path -LiteralPath $src)) { $script:FbWhy = "no SaveC701.fl in $saves" }
    else { [IO.File]::WriteAllText((Join-Path $saves $fbSave), [regex]::Replace([IO.File]::ReadAllText($src), '(?m)^rank = \d+', 'rank = 10'), [Text.Encoding]::ASCII); $script:FbWhy = '' }
}
if ('dealprobe' -in $Rows) {   # (dealers_probe.ps1 Write-DerivedSaves, :40-43: SaveC706 docked at Manhattan, as ASCII; each edit counted: one missing is cannot judge)
    $src = Join-Path $saves 'SaveC706.fl'
    $script:DpWhy = $script:FbWhy
    if (-not $script:DpWhy -and -not (Test-Path -LiteralPath $src)) { $script:DpWhy = "no SaveC706.fl in $saves" }
    if (-not $script:DpWhy) {
        $t = [IO.File]::ReadAllText($src)
        $np = [regex]::Matches($t, '(?m)^pos = [^\r\n]*\r?\n').Count; $nr = [regex]::Matches($t, '(?m)^rotate = [^\r\n]*').Count
        if ($np -ne 1 -or $nr -ne 1) { $script:DpWhy = "SaveC706.fl does not take the derived save's edits once each (pos $np, rotate $nr)" }
        else {
            $t = [regex]::Replace([regex]::Replace($t, '(?m)^pos = [^\r\n]*\r?\n', ''), '(?m)^rotate = [^\r\n]*', 'base = Li01_01_Base')
            [IO.File]::WriteAllText((Join-Path $saves $dpM6), $t, [Text.Encoding]::ASCII)
        }
    }
    L "dealprobe saves: $(if ($script:DpWhy) { $script:DpWhy } else { "$fbSave and $dpM6" })"
}
if (-not $World) {   # (a world runs at its own size, read above: its game has read the file already)
    $perf = Join-Path $inst 'SAVE\PerfOptions.ini'
    [IO.File]::WriteAllText($perf, (Set-FLPerfSizeText (Get-Content -LiteralPath $perf -Raw) "$W" "$H"))
}
$rowsTsv = Join-Path $Out 'rows.tsv'   # (one line a row: what `flbench rules` and the window's Rules list read)
[IO.File]::WriteAllText($rowsTsv, "row`tstate`tchecks`twhy`n")
try {
    if (@($Rows | Where-Object { $_ -in 'stickc', 'sticke', 'single', 'shipbuy' }).Count) {   # (shipbuy: the stick copy is ship_buy_pad.ps1's buy copy too, the source at rank 4)
        # ship_buy_pad.ps1 Make-Copies: the stick copy (the source save at its rank, bytes through Latin-1: only that line changes) and the
        # written fixtures whose stamp is this install's, all before the game lists its saves (the restore takes them away again)
        $enc = [Text.Encoding]::GetEncoding(28591)
        $src = Join-Path $saves $stickSave
        if (-not (Test-Path -LiteralPath $src)) { throw "cannot judge: no $stickSave in $saves" }
        $text = $enc.GetString([IO.File]::ReadAllBytes($src))
        if ($text -notmatch '(?m)^rank = \d+') { throw "cannot judge: no rank line in $src" }
        [IO.File]::WriteAllBytes((Join-Path $saves $stickCopy), $enc.GetBytes(([regex]'(?m)^rank = \d+').Replace($text, "rank = $stickRank", 1)))
        $stamp = FixStamp
        foreach ($k in 'c', 'e') {
            $f = Join-Path $fixDir "ship_buy_pad_$k.fl"; $t = Join-Path $fixDir "ship_buy_pad_$k.txt"
            if (-not ((Test-Path -LiteralPath $f) -and (Test-Path -LiteralPath $t))) { $script:FixWhy[$k] = "no written save $f (ship_buy_pad.ps1 writes it)" }
            elseif ([IO.File]::ReadAllText($t).Trim() -ne $stamp) { $script:FixWhy[$k] = "the written save $f is stale for this install (its stamp differs: ship_buy_pad.ps1 writes it again)" }
            else { [IO.File]::WriteAllBytes((Join-Path $saves $fixCopies[$k]), [IO.File]::ReadAllBytes($f)); $script:FixReady[$k] = $true; $script:FixWhy[$k] = '' }
            L "fixture ${k}: $(if ($script:FixReady[$k]) { "the written save as $($fixCopies[$k])" } else { $script:FixWhy[$k] })"
        }
    }
    if ($World) {
        # the world flbench started (main menu) or parked (held): its channel through the engine client, which wakes a held engine (the
        # harness's Send-FL would wait for a frame that never comes); each row's Load runs it again for the load and holds it after
        $gamePid = $WorldPid
        $script:c = [EngineClient]::new($World, $gamePid)
        L "world $World pid ${gamePid}: $(S 'engine rest')"
        L "fixeddt: $(S 'fixeddt 60') | hud_fade: $(S 'set hud_fade 0') | input: $(S 'set input_mode 1')"
    } else {
        $env:FLVIBED_TEST = '1'; $env:FLVIBED_BACKGROUND = '1'; $env:FLVIBED_ENGINE = '1'; $env:FLVIBED_ENGINE_PARENT = "$PID"
        try { $gamePid = [E0Watch]::StartEngine((Join-Path $exeDir 'Freelancer.exe'), $exeDir) }
        finally { foreach ($v in 'FLVIBED_TEST', 'FLVIBED_BACKGROUND', 'FLVIBED_ENGINE', 'FLVIBED_ENGINE_PARENT') { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } }
        L "engine pid $gamePid (bound to this drive, pid $PID)"
        $clk = { [E0Watch]::Clock.Elapsed.TotalSeconds }
        $menu = $null
        while ((& $clk) -lt $StartLimitSec) {
            $code = [uint32]0; if ([E0Watch]::Exited([ref]$code)) { throw ("cannot judge: the engine exited at its start (code 0x{0:X8})" -f $code) }
            try { $null = Send-FLS 'movieskip' 300 } catch {}   # (each startup movie skipped natively)
            try { if ([int]([regex]::Match((Send-FLS 'state' 300), '(?m)^frames (\d+)').Groups[1].Value) -gt 0) { $menu = & $clk; break } } catch {}
            Start-Sleep -Milliseconds 50   # (the start has no event to wait on: the channel appears when the DLL is up)
        }
        if (-not $menu) { throw "cannot judge: the engine did not reach the main menu in $StartLimitSec s" }
        L ("menu after {0:N1} s" -f $menu)
        L "fixeddt: $(Send-FL 'fixeddt 60') | hud_fade: $(Send-FL 'set hud_fade 0') | input: $(Send-FL 'set input_mode 1')"
        $script:c = [EngineClient]::new($Instance, $gamePid)
    }
    foreach ($r in $rowOrder) {
        if ($r -notin $Rows) { continue }
        $c0 = $script:checks; $k0 = $cannot.Count; $b0 = $bad.Count
        try { & "Row-$((Get-Culture).TextInfo.ToTitleCase($r))" }
        catch { if ("$_" -match 'cannot judge') { $cannot.Add("${r}: $_"); L "${r}: $_" } else { Check $false "${r}: $_ (line $($_.InvocationInfo.ScriptLineNumber))" }; if ("$_" -match 'engine exited') { RowLine $r $c0 $k0 $b0; throw } }
        if ($script:checks -eq $c0 -and $cannot.Count -eq $k0) { Check $false "${r}: the row judged nothing" }
        RowLine $r $c0 $k0 $b0
    }
    L ('channel: {0} commands {1:N1} ms each; {2} steps {3:N2} ms a frame; early wakes {4}; frames {5}' -f $script:c.Commands, ($script:c.CommandMs / [math]::Max(1, $script:c.Commands)), $script:c.Steps, ($script:c.StepMs / [math]::Max(1, $script:c.Steps)), $script:c.EarlyWakes, $script:frame)
} catch { L "ERROR: $_ $($_.ScriptStackTrace)"; $exit = 1 } finally {
    try { Clear-FLPad } catch {}
    if ($World) {
        # the world stays flbench's: held at rest for its next verb (a row may end it running), never ended here
        if ($script:c) { try { L "world held for flbench: $($script:c.Hold())" } catch { L "ERROR: the world not held again: $_"; $exit = 1 }; try { $script:c.Dispose() } catch {} }
        # (the world's game holds its log open for writing: read it shared)
        $p = Join-Path $exeDir 'FLController.log'
        try {
            $fs = [IO.FileStream]::new($p, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
            try { $to = [IO.File]::Create((Join-Path $Out 'FLController.log')); try { $fs.CopyTo($to) } finally { $to.Dispose() } } finally { $fs.Dispose() }
        } catch { L "log not copied: $($_.Exception.Message)" }
    } else {
        if ($script:c) { try { $script:c.Dispose() } catch {} }
        try { [E0Watch]::Kill(); $code = [uint32]0; $null = [E0Watch]::WaitExit(15000, [ref]$code) } catch {}
        try {
            [E0Watch]::Stop()
            L ("hidden: top-level SHOW events {0}, samples with a visible top-level window {1} of {2}, foreground events {3}" -f [E0Watch]::TopLevelShows, [E0Watch]::VisibleSamples, [E0Watch]::Samples, [E0Watch]::ForegroundEvents)
            L ("silent: audio sessions {0}, peak max {1}, samples above 0: {2}" -f [E0Watch]::AudioSessionsSeen, [E0Watch]::MaxPeak, [E0Watch]::LoudSamples)
        } catch { L "watcher: $($_.Exception.Message)" }
        $p = Join-Path $exeDir 'FLController.log'; if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p (Join-Path $Out 'FLController.log') }
        $r = Restore-Snap
        L $r
        if ($r -ne 'restore: identical') { $exit = 1 }
    }
}
L ("in all {0:N0} s" -f ((Get-Date) - $t0).TotalSeconds)
if ($na.Count) { L "press drive: N/A, the fixture has no such row (no exit code): $($na -join '; ')" }
if ($bad.Count) { L "press drive: $($bad.Count) FAILED: $($bad -join '; ')"; exit 1 }
if ($exit) { exit $exit }
if ($cannot.Count) { L "press drive: cannot judge: $($cannot -join '; ')"; exit 6 }
L 'press drive: all checks passed'
exit 0
