# The `godmode on|off` test aid in force at once (core\game\space_debug.cpp SendDamageScale; audit 300_): the game reads
# its god-mode flag only at the login, which sends the server ReqDifficultyScale(0) under it, else the difficulty option's
# value, and the server multiplies every damage to the player by that scale (docs\game\missions.md "The god-mode flag").
# SaveC702 in space, 4 pirate fighters spawned on the player at 300 m, in four phases:
#   M  the main menu before any load (the login is made already, a main-menu load makes none): `godmode off` / `on`
#      are sent and the server holds each 10 frames later (`godmode status`: the player record's scale)
#   A  the save loaded with godmode on from the menu (the state of audit 285_'s no-damage fight): hits, no loss
#   B  `godmode off` sent while flying (before the fix it changed nothing): shield or hull falls under the game's hits
#   C  `godmode on` sent while flying: no further fall while the hits go on
# The game's own hit reports are the damage indicator's calls (`cue status` game_hits, core\host\uihooks.cpp RecordHit).
# Evidence: research\experience\runs\godmode_damage\<stamp>\ (samples.tsv, run.txt). Exit 1 on a failure.
# The instance's settings (EXE *.ini, EXE\FLvibed\saves.ini, the user-data folder: config + saves) are restored byte for byte.
# Usage (PowerShell tool, or through tools\test\nets.ps1): tests\game\godmode_damage.ps1 -Instance <n> [-PhaseSec 45]      build\release
param([Parameter(Mandatory)][string]$Instance, [int]$PhaseSec = 45)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$deploy = Join-Path $root 'tools\test\deploy.ps1'
$save = 'SaveC702.fl'
$dir = Join-Path $root ("research\experience\runs\godmode_damage\" + (Get-Date -Format 'yyyyMMdd_HHmmss'))
$null = New-Item -ItemType Directory -Force -Path $dir
$bad = [Collections.Generic.List[string]]::new()
$log = [Collections.Generic.List[string]]::new()
function Say([string]$s) { $log.Add($s); $s }
function Check([bool]$ok, [string]$what) { Say ("{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what); if (-not $ok) { $bad.Add($what) } }
function Stop-Game { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue; Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue }
function Self { $s = "$(Send-FL 'ai self')"; if ($s -match 'hull=([\d.]+).*shield=(-?[\d.]+)') { return @([double]$Matches[1], [double]$Matches[2]) }; @(-1.0, -1.0) }
function Hits { $s = "$(Send-FL 'cue status')"; if ($s -match 'game_hits=(\d+)') { return [int]$Matches[1] }; -1 }
$rows = [Collections.Generic.List[string]]::new(); $rows.Add("phase`tt`thull`tshield`tgame_hits")
# samples hull, shield and the game's hit count every 0.25 s until $Until says stop or $Sec pass; returns the samples
function Watch([string]$Phase, [double]$Sec, [scriptblock]$Until) {
    $out = [Collections.Generic.List[object]]::new()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Sec) {
        $s = Self; $h = Hits
        $r = [pscustomobject]@{ T = [Math]::Round($sw.Elapsed.TotalSeconds, 2); Hull = $s[0]; Shield = $s[1]; Hits = $h }
        $out.Add($r); $rows.Add("$Phase`t$($r.T)`t$($r.Hull)`t$($r.Shield)`t$($r.Hits)")
        if ($Until -and (& $Until @($r))) { break }
        Start-Sleep -Milliseconds 250
    }
    , $out.ToArray()
}
# the restored scope's files and hashes (relative path -> SHA256)
function Get-Scope {
    $m = @{}
    $files = @(Get-ChildItem -LiteralPath (Join-Path $inst 'EXE') -Filter *.ini -File)
    if (Test-Path -LiteralPath $savesIni) { $files += Get-Item -LiteralPath $savesIni }
    if (Test-Path -LiteralPath $user) { $files += @(Get-ChildItem -LiteralPath $user -Recurse -File) }
    foreach ($f in $files) { $m[$f.FullName] = (Get-FileHash -LiteralPath $f.FullName).Hash }
    $m
}
function Spawn { $r = "$(Send-FL "spawn $(Resolve-FLNpc 'fc_lr_pi_fighter_d1') player 4 300")"; Say "spawn: $r"; $r }

$inst = Get-FLInstallDir
$user = Get-FLUserDataDir
$bk = Join-Path $dir 'backup'
$null = New-Item -ItemType Directory -Force -Path (Join-Path $bk 'exe'), (Join-Path $bk 'user')
Get-ChildItem -LiteralPath (Join-Path $inst 'EXE') -Filter *.ini -File | Copy-Item -Destination (Join-Path $bk 'exe')
$savesIni = Join-Path $inst 'EXE\FLvibed\saves.ini'
if (Test-Path -LiteralPath $savesIni) { Copy-Item -LiteralPath $savesIni -Destination (Join-Path $bk 'saves.ini') }
if (Test-Path -LiteralPath $user) { Copy-Item -LiteralPath $user -Destination (Join-Path $bk 'user') -Recurse }
$before = Get-Scope

try {
    Say "deploy: $(& $deploy -Background -NoBuild -Release -Instance $Instance 2>&1 | Select-Object -Last 1)"
    Say "fpscap: $(Send-FL 'fpscap 60')"

    # M: the main menu before any load (the single-player server and client id exist already): nothing is sent, the
    # flag is only set; the load's login sends its own scale
    $mode = Get-FLMode
    Say "M mode: $mode"
    Check ($mode -eq 'menu') "M: the main menu before any load (mode $mode)"
    Say "M before: $(Send-FL 'godmode status')"
    foreach ($v in 'off', 'on') {
        $r = "$(Send-FL "godmode $v")"; Say "M godmode: $r"
        $ok = $r -match "^godmode $v \(damage scale ([\d.]+) sent\)"
        $want = if ($ok) { $Matches[1] } else { '?' }
        Check ($ok -and ($v -eq 'off') -eq ([double]$want -gt 0)) "M: godmode $v in the main menu is sent ($r)"
        $null = Wait-FLFramesPassed 10
        $s = "$(Send-FL 'godmode status')"; Say "M status: $s"
        Check ($s -match "^godmode $v, server scale $([regex]::Escape($want))$") "M: the server holds $want 10 frames later ($s)"
    }

    # A: the flag set in the menu and the save loaded, as Enter-P2 / flleg -Cmd do (the login sends 0)
    $null = Load-FLSave $save; $null = Wait-FLSpace 60
    $r = "$(Send-FL 'godmode status')"
    Say "A status: $r self $((Self) -join '/') hits $(Hits)"
    Check ($r -match '^godmode on, server scale 0\.00$') "A: after the load the server holds the login's scale 0 ($r)"
    $null = Spawn
    $h0 = Hits
    $a = Watch 'A' $PhaseSec { param($o) $o[0].Hits -ge $h0 + 10 }
    $aHits = $a[-1].Hits - $h0
    $aLow = ($a | ForEach-Object { [Math]::Min($_.Hull, $(if ($_.Shield -ge 0) { $_.Shield } else { 1 })) } | Measure-Object -Minimum).Minimum
    Say "A: $aHits game hits in $($a[-1].T) s, lowest hull/shield $aLow"
    Check ($aHits -gt 0) "A: the fighters hit the player ($aHits game hit reports)"
    Check ($aLow -ge 0.999) "A: godmode from the load takes no damage (lowest $aLow)"

    # B: off while flying
    $r = "$(Send-FL 'godmode off')"; Say "B godmode: $r"
    $ok = $r -match 'damage scale ([\d.]+) sent\)' -and [double]$Matches[1] -gt 0; $want = $Matches[1]
    Check $ok "B: godmode off sends a damage scale above 0 ($r)"
    $hB = Hits; $s0 = Self
    $b = Watch 'B' $PhaseSec { param($o) $o[0].Hull -ge 0 -and ($o[0].Hull -lt $s0[0] - 0.05 -or ($o[0].Shield -ge 0 -and $o[0].Shield -lt $s0[1] - 0.2) -or $o[0].Hull -lt 0.5) }
    $bHits = $b[-1].Hits - $hB
    $first = $b | Where-Object { $_.Hull -lt $s0[0] - 0.005 -or ($_.Shield -ge 0 -and $_.Shield -lt $s0[1] - 0.005) } | Select-Object -First 1
    Say "B: $bHits game hits in $($b[-1].T) s; first loss at $(if ($first) { "$($first.T) s (hull $($first.Hull) shield $($first.Shield))" } else { 'never' }); end hull $($b[-1].Hull) shield $($b[-1].Shield)"
    Check ($null -ne $first) "B: godmode off while flying: shield or hull falls under fire"
    $s = "$(Send-FL 'godmode status')"; Say "B status: $s"
    Check ($s -match "^godmode off, server scale $([regex]::Escape("$want"))$") "B: the server holds $want ($s)"

    # C: on while flying - no further fall (the shield may only rise by its regeneration)
    $r = "$(Send-FL 'godmode on')"; Say "C godmode: $r"
    Check ($r -match 'damage scale 0\.00 sent\)') "C: godmode on sends the damage scale 0 ($r)"
    Start-Sleep -Milliseconds 300   # (a shot already in flight lands under the old scale's frame at most)
    $hC = Hits
    $c = Watch 'C' 15 $null
    $cHits = $c[-1].Hits - $hC
    $drop = 0.0
    for ($i = 1; $i -lt $c.Count; $i++) {
        $drop = [Math]::Max($drop, $c[$i - 1].Hull - $c[$i].Hull)
        if ($c[$i].Shield -ge 0) { $drop = [Math]::Max($drop, $c[$i - 1].Shield - $c[$i].Shield) }
    }
    Say "C: $cHits game hits in $($c[-1].T) s, largest fall between samples $drop"
    $s = "$(Send-FL 'godmode status')"; Say "C status: $s"
    Check ($s -match '^godmode on, server scale 0\.00$') "C: the server holds 0 ($s)"
    if ($cHits -le 0) { Say 'NOT EXERCISED: no hit came in phase C' } else { Check ($drop -lt 0.005) "C: godmode on while flying: no fall under $cHits hits (largest $drop)" }
    Say "clear: $(Send-FL 'spawn clear')"
    Say "run folder: $dir"
} catch {
    Say "ERROR: $_ line $($_.InvocationInfo.ScriptLineNumber)"; $bad.Add("$_")
} finally {
    try { [IO.File]::WriteAllLines((Join-Path $dir 'samples.tsv'), $rows); [IO.File]::WriteAllLines((Join-Path $dir 'run.txt'), $log) } catch {}
    Stop-Game
    Get-ChildItem -LiteralPath (Join-Path $bk 'exe') -File | Copy-Item -Destination (Join-Path $inst 'EXE') -Force
    if (Test-Path -LiteralPath (Join-Path $bk 'saves.ini')) { Copy-Item -LiteralPath (Join-Path $bk 'saves.ini') -Destination $savesIni -Force }
    elseif (Test-Path -LiteralPath $savesIni) { Remove-Item -LiteralPath $savesIni -Force }
    $ub = Join-Path $bk ('user\' + (Split-Path $user -Leaf))
    if (Test-Path -LiteralPath $ub) { Remove-Item -LiteralPath $user -Recurse -Force; Copy-Item -LiteralPath $ub -Destination (Split-Path $user -Parent) -Recurse }
    $after = Get-Scope
    $differ = @($before.Keys | Where-Object { $after[$_] -ne $before[$_] }); $extra = @($after.Keys | Where-Object { -not $before.ContainsKey($_) })
    Check ($differ.Count -eq 0 -and $extra.Count -eq 0) "restored: $($before.Count) files checked, $($differ.Count) differ, $($extra.Count) extra $(($differ + $extra) -join ', ')"
    try { [IO.File]::WriteAllLines((Join-Path $dir 'run.txt'), $log) } catch {}
}
if ($bad.Count) { "FAILED: $($bad -join '; ')"; exit 1 }
'PASSED'
exit 0
