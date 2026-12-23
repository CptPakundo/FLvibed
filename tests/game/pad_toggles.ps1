# The pad's latches follow the game, and X switches the inventory's categories (GitHub issues 29, 30). One background game on the virtual pad:
#   boost      holds_as_toggles, weapon groups on triggers: LS latches the afterburner, the thrust energy runs out, the latch goes with it,
#              and one press starts it again
#   rear       RS held latches the rear view, turret view on and off ends it, the latch goes with it, one hold starts it again
#   rs         the pad's RS click finds a target
#   inventory  USER_INVENTORY in flight under HUD 2 (hud_style 2, the default: its INVENTORY page takes the pad first, padbases.cpp PageStands):
#              D-pad right steps the game's filters (inventory_page.cpp:79-82; X there is BEST PRICES, :87-88, judged by the bench:
#              tests\game\bench_press.ps1), D-pad left steps back, FILTER is on the prompt bar, nothing of the flight moves
#   inventory0 the same window on the classic HUD (hud_style 0, the game's own window under the pad's layer): X steps the filters as at the
#              dealer (padbases.cpp CycleFilter), FILTER is on the prompt bar, a reopened window's first X moves it
#   docked, docked0  the docked inventory (SaveC701): HUD 2's D-pad right / the classic window's X step the game's filters, FILTER on the bar
# hud_style is set back to 2 after each classic row (and at the end). Frames: runs\pad_toggles.
# Usage (PowerShell tool): tests\game\pad_toggles.ps1 [-Row boost,rear,rs,inventory,inventory0,docked,docked0] -Instance <n>   build\release. Exit 1 = a failure.
param([string[]]$Row = @('boost', 'rear', 'rs', 'inventory', 'inventory0', 'docked', 'docked0'), [string]$Instance = $(throw 'name the game instance: -Instance <n> (no default: never the maintainer''s 1 / 2 / 3 / 6 / 7 / 22 - tools\test\README.md section 4)'))
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
$dir = Join-Path $root 'research\experience\runs\pad_toggles'
New-Item -ItemType Directory -Force $dir | Out-Null
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }
function Burner { [regex]::Match((Send-FL 'hudinfo'), 'afterburner (\d)').Groups[1].Value -eq '1' }
function Held { (((Send-FL 'state') -split "`n" | Where-Object { $_ -match '^held:' }) -replace '^held:\s*', '') }
function Camera { [regex]::Match((Send-FL 'state'), 'camera=(\S+)').Groups[1].Value }
function Get-Filter { [regex]::Match((Send-FL 'bases'), 'gameFilter=(-?\d+)').Groups[1].Value } # (the game's own index, not the pad's count)
# $n presses of $button, each waited on; the game's filter after each. Judged: every filter of the game's reached and back where it began.
function Walk-Filters([string]$tag, [string]$button, [int]$n, [string]$how) {
    $seen = @{}; $first = Get-Filter
    "  the game's filter at the opening: $first"
    foreach ($i in 1..$n) { Press-FLPad @($button); $null = Wait-FLFramesPassed 20; $seen[(Get-Filter)] = 1; "  ${button}: filter $(Get-Filter)" }
    Check ($seen.Count -eq $n) "${tag}: $how reaches every filter of the game's ($($seen.Keys -join ' '))"
    Check ((Get-Filter) -eq $first) "${tag}: and comes round to where it started, no press dead"
}
function Set-Style([int]$s) { "  $(Send-FL "set hud_style $s")" }
function Open-Inventory([string]$what) {
    "open: $(Send-FL 'tap USER_INVENTORY')"
    $null = Wait-FLUntil { (Get-FLMode) -eq 'space-ui' } $what 15
    $null = Wait-FLFramesPassed 60
}
function Close-Inventory {
    "close: $(Send-FL 'tap USER_INVENTORY')"
    $null = Wait-FLUntil { (Get-FLMode) -eq 'space' } 'the window closed' 15
    $null = Wait-FLFramesPassed 200 # (it slides away after the mode: a command before that is lost)
}

& (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save SaveC702.fl | Select-Object -Last 1
try {
    "$(Send-FL 'set holds_as_toggles 1')"
    Clear-FLPad; Set-FLPad -LX 0.01; $null = Wait-FLFramesPassed 20; Clear-FLPad; $null = Wait-FLFramesPassed 20
    if ('boost' -in $Row) {
        "--- boost: $(Send-FL 'set weapon_groups 2')"
        Press-FLPad @('LS'); $null = Wait-FLFramesPassed 10
        Check (Burner) 'LS starts the afterburner'
        $null = Wait-FLUntil { -not (Burner) } 'the thrust energy out' 30
        $null = Wait-FLFramesPassed 60
        Check ((Held) -notmatch 'USER_AFTERBURN') "the latch went with it: held [$(Held)]"
        Start-Sleep -Seconds 6 # (the energy back in part: a press with none is refused)
        Press-FLPad @('LS'); $null = Wait-FLFramesPassed 20
        Check (Burner) 'one press starts it again'
        Press-FLPad @('LS'); $null = Wait-FLFramesPassed 20
        Check (-not (Burner) -and (Held) -notmatch 'USER_AFTERBURN') 'the next press stops it, as a toggle'
        # engine kill under a latched boost, for the record: the latch follows whatever the game does
        Press-FLPad @('LS'); $null = Wait-FLFramesPassed 20
        $null = Send-FL 'tap USER_MANEUVER_ENGINEKILL'; $null = Wait-FLFramesPassed 120
        "  engine kill: burner $(Burner), held [$(Held)]"
        $null = Send-FL 'tap USER_MANEUVER_ENGINEKILL'; $null = Wait-FLFramesPassed 120
        "  engine on: burner $(Burner), held [$(Held)]"
        if (Burner) { Press-FLPad @('LS'); $null = Wait-FLFramesPassed 20 }
    }
    if ('rear' -in $Row) {
        "--- rear: $(Send-FL 'set weapon_groups 0')"
        $chase = Camera
        Set-FLPad -Buttons RS; Start-Sleep -Milliseconds 700; Clear-FLPad; $null = Wait-FLFramesPassed 20
        $rear = Camera
        Check ($rear -ne $chase) "RS held starts the rear view ($chase -> $rear)"
        $null = Wait-FLFramesPassed 90
        Check ((Held) -match 'REARVIEW') "the latch stands while the game's view does: held [$(Held)]"
        $null = Send-FL 'tap USER_AUTO_TURRET'; $null = Wait-FLFramesPassed 30
        $null = Send-FL 'tap USER_AUTO_TURRET'; $null = Wait-FLFramesPassed 90
        Check ((Camera) -eq $chase) 'turret view on and off ended the rear view'
        Check ((Held) -notmatch 'REARVIEW') "the latch went with it: held [$(Held)]"
        Set-FLPad -Buttons RS; Start-Sleep -Milliseconds 700; Clear-FLPad; $null = Wait-FLFramesPassed 20
        Check ((Camera) -eq $rear) 'one hold starts it again'
        Set-FLPad -Buttons RS; Start-Sleep -Milliseconds 700; Clear-FLPad; $null = Wait-FLFramesPassed 20
    }
    if ('rs' -in $Row) {
        "--- rs: $(Send-FL "spawn $(Resolve-FLNpc 'fc_lr_pi_fighter_d1') player 3 1500")"
        $null = Wait-FLFramesPassed 200
        Clear-FLPad; Set-FLPad -LX 0.01; $null = Wait-FLFramesPassed 20; Clear-FLPad; $null = Wait-FLFramesPassed 20
        Press-FLPad @('RS'); $null = Wait-FLFramesPassed 150 # (a tap is delivered when the double tap's window closes)
        $t = [regex]::Match((Send-FL 'pilot'), 'target=(\d+)').Groups[1].Value
        Check ($t -ne '0') "the pad's RS click finds a target ($t)"
        "  $(Send-FL 'spawn clear')"
    }
    # the inventory rows: HUD 2 (the default) steps the filters on the D-pad's sides, the classic window (hud_style 0) on X
    foreach ($r in @(@('inventory', 2, 'Right', 'D-pad right'), @('inventory0', 0, 'X', 'X'))) {
        $tag = $r[0]; $button = $r[2]; $how = $r[3]
        if ($tag -notin $Row) { continue }
        "--- $tag (hud_style $($r[1]))"
        Set-Style $r[1]
        Open-Inventory "the inventory ($tag)"
        $names = @((Send-FL 'uiitems') -split "`n" | Where-Object { $_ -match '^\s*Filter_' } | ForEach-Object { ($_.Trim() -split '\s+')[0] })
        "filters: $($names -join ' ')"
        Check ($names.Count -ge 2) "${tag}: the window has its filters in flight"
        $null = Save-FLShot -Name $tag -Dir $dir
        $before = Held
        Walk-Filters $tag $button $names.Count $how
        Check ((Held) -eq $before -and (Get-FLMode) -eq 'space-ui') "${tag}: $how does nothing else: the window stays, no command held"
        if ($button -eq 'Right') {   # (HUD 2's page: the left side steps back, as nn_pages.ps1:322-324 walks it)
            $was = [int](Get-Filter); Press-FLPad @('Left'); $null = Wait-FLFramesPassed 20
            Check ([int](Get-Filter) -eq ($was + $names.Count - 1) % $names.Count) "${tag}: D-pad left steps back ($was -> $(Get-Filter))"
            Press-FLPad @('Right'); $null = Wait-FLFramesPassed 20
        }
        Check ("$(Send-FL 'bases')" -match 'FILTER') "${tag}: the prompt bar says so"
        $null = Save-FLShot -Name "${tag}_filtered" -Dir $dir
        Close-Inventory
        Open-Inventory "the inventory again ($tag)"
        $was = Get-Filter
        Press-FLPad @($button); $null = Wait-FLFramesPassed 20
        Check ((Get-Filter) -ne $was) "${tag}: a reopened window: the first $how moves it ($was -> $(Get-Filter))"
        $null = Send-FL 'tap USER_INVENTORY'; $null = Wait-FLFramesPassed 90
        if ($r[1] -ne 2) { Set-Style 2 }
    }
    $docked = @(@(@('docked', 2, 'Right', 'D-pad right'), @('docked0', 0, 'X', 'X')) | Where-Object { $_[0] -in $Row })
    if ($docked.Count) {
        Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
        Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
        & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save SaveC701.fl | Select-Object -Last 1
        $null = Wait-FLFramesPassed 200
        Set-FLPad -RY 0.6; $null = Wait-FLFramesPassed 30; Clear-FLPad; $null = Wait-FLFramesPassed 30
    }
    foreach ($r in $docked) {
        $tag = $r[0]; $button = $r[2]; $how = $r[3]
        "--- $tag (hud_style $($r[1]))"
        Set-Style $r[1]
        "open: $(Send-FL 'tap USER_INVENTORY')"
        $null = Wait-FLUntil { (Get-Filter) -ne '-1' } "the docked inventory ($tag)" 15
        $null = Wait-FLFramesPassed 60
        $seen = @{}
        foreach ($i in 1..5) { Press-FLPad @($button); $null = Wait-FLFramesPassed 20; $seen[(Get-Filter)] = 1 }
        Check ($seen.Count -ge 4) "${tag}: $how steps the game's filters ($($seen.Keys -join ' '))"
        Check ("$(Send-FL 'bases')" -match 'FILTER') "${tag}: the prompt bar says so"
        $null = Save-FLShot -Name "inventory_$tag" -Dir $dir
        "close: $(Send-FL 'tap USER_INVENTORY')"
        $null = Wait-FLUntil { (Get-Filter) -eq '-1' } "the docked inventory closed ($tag)" 15
        $null = Wait-FLFramesPassed 90
        if ($r[1] -ne 2) { Set-Style 2 }
    }
} finally {
    try { $null = Send-FL 'set hud_style 2' } catch { }   # (a classic row that failed half way: the deployed style back)
    Clear-FLPad
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
}
if ($bad.Count) { "pad toggles: $($bad.Count) FAILED"; exit 1 }
'pad toggles: OK'
