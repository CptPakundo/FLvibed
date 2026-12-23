# The hull floor of a mission's Act_Invulnerable in game (core\game\space.h InvincibleHullFloor; docs\game\README.md
# "GetInvincible's outputs"): M04 "Defend Benford Station" from BC46's key save Save44a6.fl (descrip 32405 =
# key_save_station_attack). Reads `invincible <id>` on the three cruisers (script true, false, 0.4) and Juni (0.9), lets
# the autopilot fight (combat mode, godmode on) and samples each cruiser's hull and the autopilot's target every second.
# Checks: the game reads 1,1,0.400 for a cruiser, floor 0.600; a cruiser's hull never goes under the floor; once a
# cruiser is at its floor the autopilot never picks it again (`autopilot target id=`). Evidence:
# research\experience\runs\invfloor\<stamp>\ (samples.tsv, events.txt, frames). Exit 1 on a failure.
# The instance's settings (EXE *.ini, EXE\FLvibed\saves.ini, the user-data folder: config + saves) are restored byte for byte.
# Usage (PowerShell tool): tests\game\invincible_floor.ps1 [-Instance 12] [-FightSec 300]      build\release
param([string]$Instance = 12, [int]$FightSec = 300)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
$deploy = Join-Path $root 'tools\test\deploy.ps1'
$save = Join-Path $root 'research\saves\bc46-all-missions\Save44a6.fl'
$dir = Join-Path $root ("research\experience\runs\invfloor\" + (Get-Date -Format 'yyyyMMdd_HHmmss'))
$null = New-Item -ItemType Directory -Force -Path $dir
$env:FLS_SHOTS = $dir
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }
function Stop-Game { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue; Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue }
function Read-Inv([uint32]$id) {
    $r = "$(Send-FL "invincible $id")"
    $m = [regex]::Match($r, 'game=(\d),(\d),([\d.]+) hull=(-?[\d.]+) floor=(-?[\d.]+) at_floor=(\d)')
    if (-not $m.Success) { return $null }
    [pscustomobject]@{ Id = $id; P = [int]$m.Groups[1].Value; O = [int]$m.Groups[2].Value; Loss = [double]$m.Groups[3].Value
                       Hull = [double]$m.Groups[4].Value; Floor = [double]$m.Groups[5].Value; AtFloor = $m.Groups[6].Value -eq '1'; Raw = $r }
}

# the settings backup (byte for byte, restored in finally)
$inst = Get-FLInstallDir
$user = Get-FLUserDataDir
$bk = Join-Path $dir 'backup'
$null = New-Item -ItemType Directory -Force -Path (Join-Path $bk 'exe'), (Join-Path $bk 'user')
Get-ChildItem -LiteralPath (Join-Path $inst 'EXE') -Filter *.ini -File | Copy-Item -Destination (Join-Path $bk 'exe')
$savesIni = Join-Path $inst 'EXE\FLvibed\saves.ini'
if (Test-Path -LiteralPath $savesIni) { Copy-Item -LiteralPath $savesIni -Destination (Join-Path $bk 'saves.ini') }
if (Test-Path -LiteralPath $user) { Copy-Item -LiteralPath $user -Destination (Join-Path $bk 'user') -Recurse }

try {
    & $deploy -Background -NoBuild -Release -Instance $Instance -Save $save | Select-Object -Last 1
    $null = Wait-FLSpace 60
    Enable-FLGodmode -Reload -Save (Split-Path $save -Leaf)
    $null = Wait-FLSpace 60
    "story: $(Get-FLStoryState)"
    # the cruisers and Juni: the mission's own spawns, else the contact list's cruiser-class ships
    $ships = @(Get-FLMissionShips M04)
    $cruisers = @($ships | Where-Object { $_.Nickname -like 'station_cruiser*' -and $_.Alive } | ForEach-Object { [uint32]$_.Id })
    $juni = @($ships | Where-Object { $_.Nickname -eq 'juni' -and $_.Alive } | ForEach-Object { [uint32]$_.Id }) | Select-Object -First 1
    "mission ships: $(($ships | ForEach-Object { "$($_.Nickname)=$($_.Id)" }) -join ' ')"
    if (-not $cruisers) {
        $cruisers = @([regex]::Matches("$(Send-FL 'contacts ships')", '(?m)^(\d+) cruiser\b') | ForEach-Object { [uint32]$_.Groups[1].Value })
        "cruisers from contacts: $($cruisers -join ' ')"
    }
    Check ($cruisers.Count -ge 1) "the station attack's cruisers are up ($($cruisers.Count))"
    if (-not $cruisers) { throw 'no cruiser' }
    foreach ($c in $cruisers) {
        $r = Read-Inv $c
        "  $($r.Raw)"
        Check ($r -and $r.P -eq 1 -and $r.O -eq 1 -and [Math]::Abs($r.Loss - 0.4) -lt 0.001 -and [Math]::Abs($r.Floor - 0.6) -lt 0.001) "cruiser $c reads 1,1,0.400 floor 0.600"
    }
    if ($juni) { $r = Read-Inv $juni; "  juni: $($r.Raw)"; Check ($r -and [Math]::Abs($r.Floor - 0.1) -lt 0.001) "Juni (0.9) floor 0.100" }
    # the fight starts at begin_attacking (hostile vibes, after the dialogue and the scenes)
    $null = Wait-FLUntil { ($cruisers | Where-Object { "$(Send-FL "attitude $_")" -match 'attitude \d+ (-[\d.]+)' }).Count -gt 0 } 'a cruiser hostile' 240
    $null = Wait-FLSpace 120
    Save-FLShot 'fight_start' | Out-Null
    $seq = Get-FLEventSeq
    # started on the first cruiser: the step ends ~110 s into the fight (run 20261119_055753: the fighters first left the
    # cruisers at 0.90 by then); at its floor the autopilot must give it up and not pick it again
    $null = Start-FLAutopilot combat -Target $cruisers[0]
    $rows = [Collections.Generic.List[string]]::new(); $rows.Add("t`tap_target`t" + (($cruisers | ForEach-Object { "hull_$_`tfloor_$_`tgame_$_" }) -join "`t"))
    $events = [Collections.Generic.List[string]]::new()
    $atFloorSince = @{}; $minHull = @{}; $repicks = @{}; $last = @{}; $notes = [Collections.Generic.List[string]]::new()
    $sw = [Diagnostics.Stopwatch]::StartNew(); $shot = 0
    while ($sw.Elapsed.TotalSeconds -lt $FightSec) {
        $t = [Math]::Round($sw.Elapsed.TotalSeconds, 1)
        $mode = Get-FLMode
        if ($mode -in 'space', 'space-ui' -and (Get-FLAutopilot).Mode -eq 'off') { $null = Start-FLAutopilot combat }
        $ap = (Get-FLAutopilot).Target
        $cells = foreach ($c in $cruisers) {
            $r = Read-Inv $c
            if ($r -and $r.Hull -ge 0) {
                # only while invincible: fighter_attack_init (m04.ini:3464-3465) lifts cruisers 1 and 2 when the step ends
                if ($r.P -eq 1 -and (-not $minHull.ContainsKey($c) -or $r.Hull -lt $minHull[$c])) { $minHull[$c] = $r.Hull }
                if ($r.AtFloor -and -not $atFloorSince.ContainsKey($c)) { $atFloorSince[$c] = $t; $notes.Add("  $t s: cruiser $c at its floor ($($r.Raw))"); Save-FLShot "floor_$c" | Out-Null }
                if ($last.ContainsKey($c) -and $last[$c] -ne "$($r.P),$($r.O),$($r.Loss)") { $notes.Add("  $t s: cruiser $c invincibility changed $($last[$c]) -> $($r.P),$($r.O),$($r.Loss) at hull $($r.Hull)") }
                $last[$c] = "$($r.P),$($r.O),$($r.Loss)"
                "$($r.Hull)`t$([int]$r.AtFloor)`t$($last[$c])"
            } else { "-1`t-`t-" }
        }
        $rows.Add("$t`t$ap`t$($cells -join "`t")")
        foreach ($l in (Get-FLEvents -After $seq)) {
            $events.Add("$t $l")
            if ($l -match 'autopilot target id=(\d+)' -and $atFloorSince.ContainsKey([uint32]$Matches[1]) -and "$($last[[uint32]$Matches[1]])" -like '1,*') { $repicks[[uint32]$Matches[1]]++ }
        }
        $seq = $script:FLEventSeq
        if ($t -ge $shot) { Save-FLShot ("t{0:000}" -f [int]$t) | Out-Null; $shot += 30 }
        if ($events | Where-Object { $_ -match 'player-death|mission-message type=FAILURE' }) { 'the player died or the mission failed'; break }
        # every cruiser at its floor for 60 s, or gone: enough
        $done = @($cruisers | Where-Object { $atFloorSince.ContainsKey($_) -and $t - $atFloorSince[$_] -ge 60 }).Count
        if ($done -eq $cruisers.Count) { break }
        Start-Sleep -Milliseconds 1000
    }
    $null = Send-FL 'ap stop'
    [IO.File]::WriteAllLines((Join-Path $dir 'samples.tsv'), $rows)
    [IO.File]::WriteAllLines((Join-Path $dir 'events.txt'), $events)
    $notes
    $cre = "id=($($cruisers -join '|'))\b"
    "picks of a cruiser: $(($events | Where-Object { $_ -match 'autopilot target' -and $_ -match $cre }) -join ' | ')"
    foreach ($c in $cruisers) {
        $mh = if ($minHull.ContainsKey($c)) { '{0:0.000}' -f $minHull[$c] } else { 'unread' }
        "cruiser $c min hull $mh, at floor since $(if ($atFloorSince.ContainsKey($c)) { "$($atFloorSince[$c]) s" } else { 'never' }), picked again after: $([int]$repicks[$c])"
        if ($minHull.ContainsKey($c)) { Check ($minHull[$c] -ge 0.595) "cruiser $c never under its floor 0.600 while invincible (min $mh)" }
        if ($atFloorSince.ContainsKey($c)) { Check ([int]$repicks[$c] -eq 0) "cruiser $c never picked again once at its floor" }
    }
    if ($atFloorSince.Count -eq 0) { 'NOT REACHED: no cruiser came to its floor within the fight (the floor rule was not exercised)' }
    "run folder: $dir"
} catch {
    "ERROR: $_"; $bad.Add("$_")
} finally {
    Stop-Game
    Get-ChildItem -LiteralPath (Join-Path $bk 'exe') -File | Copy-Item -Destination (Join-Path $inst 'EXE') -Force
    if (Test-Path -LiteralPath (Join-Path $bk 'saves.ini')) { Copy-Item -LiteralPath (Join-Path $bk 'saves.ini') -Destination $savesIni -Force }
    elseif (Test-Path -LiteralPath $savesIni) { Remove-Item -LiteralPath $savesIni -Force }
    $ub = Join-Path $bk ('user\' + (Split-Path $user -Leaf))
    if (Test-Path -LiteralPath $ub) { Remove-Item -LiteralPath $user -Recurse -Force; Copy-Item -LiteralPath $ub -Destination (Split-Path $user -Parent) -Recurse }
}
if ($bad.Count) { "FAILED: $($bad -join '; ')"; exit 1 }
'PASSED'
exit 0
