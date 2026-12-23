# The gyro rolls the ship by the game's own roll, and the game's level lock levels it again (OW 2567, 2575). One background game, a virtual DualSense whose gyro
# turns (debug `sdlpad gyro`): + (SDL: the pad turned left like a wheel) and - for 2 s each, then the pad held still. Judged: the ship rolls, the two ways are
# opposite, the pad turned left rolls the ship left (its right wing up), and it is level again (under 5 deg) within 12 s. The game's own roll command (a
# mod's or the player's roll key held) the same, before any pad and with the pad in use.
# Usage (PowerShell tool): tests\game\gyro_roll.ps1 -Instance <n> [-Save SaveC702.fl]   build\release. Exit 1 = a failure.
param([string]$Instance = $(throw 'name the game instance: -Instance <n> (never the maintainer''s: tools\test\README.md section 4)'), [string]$Save = 'SaveC702.fl')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = $Instance
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }
# debug `ship`: the roll rate about the ship's own z (backward: + = its right wing up, a roll to the left) and up.y / right.y through the roll angle
function Get-Roll { $s = "$(Send-FL 'ship')"; [pscustomobject]@{ rate = [double][regex]::Match($s, 'z\(roll\)=(-?[\d.]+)').Groups[1].Value; deg = [double][regex]::Match($s, 'roll=(-?[\d.]+) deg').Groups[1].Value } }
function Watch-Roll([double]$sec) {
    $t = [Diagnostics.Stopwatch]::StartNew(); $peak = 0.0; $deg = 0.0
    while ($t.Elapsed.TotalSeconds -lt $sec) { $r = Get-Roll; if ([Math]::Abs($r.rate) -gt [Math]::Abs($peak)) { $peak = $r.rate }; if ([Math]::Abs($r.deg) -gt [Math]::Abs($deg)) { $deg = $r.deg }; Start-Sleep -Milliseconds 100 }
    [pscustomobject]@{ rate = $peak; deg = $deg }
}
function Wait-Level { $t = [Diagnostics.Stopwatch]::StartNew(); do { $d = (Get-Roll).deg; Start-Sleep -Milliseconds 200 } while ([Math]::Abs($d) -ge 5 -and $t.Elapsed.TotalSeconds -lt 12); [pscustomobject]@{ deg = $d; sec = $t.Elapsed.TotalSeconds } }
# a mod's or the player's roll key held (USER_Z_ROTATE rolls right), the level lock on
function Test-Key([string]$who) {
    $null = Send-FL 'fire USER_Z_ROTATE 1'
    $r = Watch-Roll 1.2
    $null = Send-FL 'fire USER_Z_ROTATE 0'
    $l = Wait-Level
    "$who, USER_Z_ROTATE held: peak rate $($r.rate) deg/s, furthest bank $($r.deg) deg; level after: $($l.deg) deg in $([Math]::Round($l.sec, 1)) s"
    Check ($r.rate -lt -5 -and [Math]::Abs($r.deg) -gt 10) "${who}: the roll key rolls the ship right"
    Check ([Math]::Abs($l.deg) -lt 5) "${who}: level again after the key"
}
& (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save $Save | Select-Object -Last 1
try {
    Test-Key 'keyboard' # (no pad yet: the game's own keys steer)
    "backend: $(Send-FL 'set pad_backend 1')"
    Start-Sleep -Seconds 2
    Set-FLPad -RX 0.8; Start-Sleep 1; Clear-FLPad # (a stick steered: the pad is the device in use)
    "attach: $(Send-FL 'sdlpad attach ps5 0')"
    $null = Wait-FLFramesPassed 60
    "at rest: $(Watch-Roll 1)"
    foreach ($way in 62, -62) {
        "gyro ${way}: $(Send-FL "sdlpad gyro 0 0 $way")"
        $r = Watch-Roll 2
        $null = Send-FL 'sdlpad gyro 0 0 0'
        $l = Wait-Level
        "  peak rate $($r.rate) deg/s, furthest bank $($r.deg) deg; level after the stop: $($l.deg) deg in $([Math]::Round($l.sec, 1)) s"
        Check ([Math]::Abs($r.rate) -gt 5) "gyro $way deg/s rolls the ship"
        Check ([Math]::Sign($r.rate) -eq [Math]::Sign($way)) "gyro $way deg/s: the ship rolls the way the pad turns"
        Check ([Math]::Abs($l.deg) -lt 5) "gyro ${way}: level again after the stop"
    }
    Test-Key 'pad'
} finally {
    $null = Send-FL 'sdlpad detach all' -ErrorAction SilentlyContinue
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
}
if ($bad.Count) { "gyro roll: $($bad.Count) FAILED"; exit 1 }
'gyro roll: OK'
