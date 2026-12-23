# The QUIET-window timing run of HUD 2 in game (3 Dec 2026, unit QUIETPROF; the maintainer's order: all of HUD 2 at most ~0.5 ms a
# frame). One hidden, muted test game on YOUR lane's instance at 3840x2160, for each scene (docked SaveC701, in space SaveC702,
# in a fight SaveG004) the configurations of -Configs (the table $cfgDef below holds each one whole: its switches, what they read
# back, its void rules' facts, what it measures):
#   none  hud_style 0                                   (the classic HUD: the frame-time floor)
#   core  hud_style 2                                   (HUD 2's flight HUD: the headline)
# In both: hud_fade 0 (tools\test\README.md section 6).
# Per run: a FIXED warm-up (-Warmup frames), then the profile (`prof on`, `prof reset`; core\game\prof.h) over a FIXED -Frames
# frames, its dump read: the whole-root HUD 2 time per frame (mean, p50, p90, p99, max, us, every frame) and the frame's own
# (the "tail" line of `prof dump`). A run is VOID when: the render chain is not the pinned one (-Chain,
# default dxwrapper; a dgVoodoo chain crashes main, never used), in flight the renderer drew fewer than 90 % of the window's
# frames in a `core` run (`hud2 core status` drawn=), the classic HUD's run spends over half the scene's costliest HUD 2 run,
# fewer than -Frames frames were read, the screen is not -Size, or a setting read back wrong.
# The fight scene also switches the target -Switches times per run (the game's own `settarget` between hostile ships): the
# profile restarts before each switch and reads the next -SwitchFrames frames; the window's worst HUD 2 frame and worst frame are the
# spike (switch.tsv): that decides whether a card is needed.
# Load check (no timing without it): at the start and end of each scene and of each run: the Freelancer.exe count (more than this
# one = loaded), every core's load (mean, busiest); a run is "quiet" when both ends have one Freelancer.exe and a core mean at or
# below -MaxLoadPct. Under load the numbers are ratios, never ms.
# It REFUSES to start unless the quiet-window marker exists (-HoldFlag, default ..\.flvibed\lane_scratch\fanout\HOLD.flag: the lead
# makes it) and stops between runs when it is gone. Never create the real marker; a smoke test passes a marker of its own and its
# numbers are no timing result.
# Output: -OutDir (default <checkout>\scratch\quietprof\<stamp>): results.tsv (one row a run), switch.tsv, results.md, log.txt,
# dump_<scene>_<config>_<n>.txt (and dump_<scene>_<config>_<n>_switch<k>.txt: each switch window's dump).
# Usage (PowerShell tool, the lane's own instance only):
#   tools\test\quietprof.ps1 -Instance <n> [-Scenes docked,space,fight] [-Configs none,core] [-Frames 4096] [-Warmup 600]
#                            [-Switches 6] [-HoldFlag <file>] [-OutDir <folder>] [-DryRun]
# -DryRun: every piece resolves (marker, build, chain, saves, instance, parser), no game. -Configs 'none,core,none,core' repeats the pair
# (the order's drift shows). Needs a release build with the prof tail line (build\release, `-NoBuild` as every test deploy).
# Exit 1 = a failure or a VOID run.
param([string]$Instance = $(throw 'name the game instance: -Instance <n> (your lane''s; never 1 / 2 / 3 / 6 / 7 / 22 or the gate pool 41-44)'),
      [string[]]$Scenes = @('docked', 'space', 'fight'), [string[]]$Configs = @('none', 'core'),
      [int]$Frames = 4096, [int]$Warmup = 600, [int]$Switches = 6, [int]$SwitchFrames = 90,
      [string]$Size = '3840, 2160', [string]$Chain = 'dxwrapper', [double]$MaxLoadPct = 30,
      [string]$HoldFlag = '', [string]$OutDir = '', [switch]$DryRun)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $HoldFlag) { $HoldFlag = Join-Path (Split-Path $root -Parent) '.flvibed\lane_scratch\fanout\HOLD.flag' }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1') # (Send-FLS: the state's screen line)
$inv = [Globalization.CultureInfo]::InvariantCulture
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
if (-not $OutDir) { $OutDir = Join-Path $root "scratch\quietprof\$stamp" }
$sceneDef = @{
    docked = @{ Save = 'SaveC701.fl'; Fight = $false; Flight = $false }
    space  = @{ Save = 'SaveC702.fl'; Fight = $false; Flight = $true }
    fight  = @{ Save = (Join-Path $root 'research\saves\from_instances\i3_radiation\SaveG004.fl'); Fight = $true; Flight = $true }
}
# The configurations, each its whole description (no rule below names a config): Cmds its switches (every one set in every
# config, so the order of -Configs changes nothing); Want what each switch must read back (a mismatch voids the run);
# Draws: what proves HUD 2 drew in flight ('core': its renderer drew frames; '': nothing, the classic HUD); Floor: the classic HUD's run, voided when it still spends HUD 2's time; FlightOnly: not applicable out of
# flight (the pair skipped, said in log.txt and results.md); Measures: what the run times.
$cfgDef = [ordered]@{
    none = @{ Cmds = @('set hud_style 0'); Want = @{ Core = 0 }; Draws = ''; Floor = $true
              Measures = 'the classic HUD (hud_style 0): the frame-time floor (retained draws move cost to the driver / card, which only frame time shows)' }
    core = @{ Cmds = @('set hud_style 2'); Want = @{ Core = 1 }; Draws = 'core'; Floor = $false; FlightOnly = $true
              Measures = 'HUD 2''s flight HUD (modules\hud\src\h2_game.h; scope hud2.core); not run docked: it draws in flight only (hud2.cpp Render)' }
}
$common = @('set hud_style 2', 'set hud_fade 0')
$logLines = [Collections.Generic.List[string]]::new()
function Say([string]$s) { Write-Host $s; $logLines.Add($s) }
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { Say ("{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what); if (-not $ok) { $bad.Add($what) } }
function Num([string]$s) { [double]::Parse($s, $inv) }

# ---- pieces (each is also what -DryRun resolves)
function Get-ChainName {  # the render chain of this instance: the d3d8.dll's bytes against the install's variants (HDE_OPTIONS.tsv Process_Win10)
    $exe = Join-Path (Get-FLInstallDir) 'EXE'
    $dll = Join-Path $exe 'd3d8.dll'
    if (-not (Test-Path -LiteralPath $dll)) { return 'none' }
    $h = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    foreach ($v in 'dgvoodoo_new', 'dgvoodoo_old', 'legacy') {
        $f = Join-Path $exe "d3d8_$v.dll"
        if ((Test-Path -LiteralPath $f) -and (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash -eq $h) { return $v }
    }
    if (Test-Path -LiteralPath (Join-Path $exe 'dxwrapper.dll')) { return 'dxwrapper' }
    'unknown'
}
function Get-ChainFacts {  # recorded per run: the name, the d3d8.dll / dxwrapper.dll hashes (8 chars), the modules the process holds
    $exe = Join-Path (Get-FLInstallDir) 'EXE'
    $h8 = { param($f) if (Test-Path -LiteralPath $f) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash.Substring(0, 8) } else { '-' } }
    $mods = ''
    $p = Get-FLGameProcess
    if ($p) { try { $mods = (@($p.Modules | ForEach-Object { $_.ModuleName } | Where-Object { $_ -match '^(d3d8|d3d9|dxwrapper|dgvoodoo|ddraw|dxgi)' } | Sort-Object -Unique) -join '+') } catch { $mods = 'modules unreadable' } }
    "$(Get-ChainName) (d3d8 $(& $h8 (Join-Path $exe 'd3d8.dll')), dxwrapper $(& $h8 (Join-Path $exe 'dxwrapper.dll'))); modules $mods"
}
function Get-LoadSnap {
    $cores = @(Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor | Where-Object Name -ne '_Total' | ForEach-Object { [double]$_.PercentProcessorTime })
    [pscustomobject]@{ Games = @(Get-Process Freelancer -ErrorAction SilentlyContinue).Count
                       Mean = [Math]::Round(($cores | Measure-Object -Average).Average, 1); Max = [Math]::Round(($cores | Measure-Object -Maximum).Maximum, 1) }
}
function Format-Snap($s) { "games=$($s.Games) coreMean=$($s.Mean)% coreMax=$($s.Max)%" }
function Test-Hold { Test-Path -LiteralPath $HoldFlag }
function Read-Dump([string]$t) {  # the numbers of a `prof dump` (core\game\prof.cpp Dump): $null where a line is missing
    $r = [ordered]@{ Frames = $null; Fps = $null; Ring = $null; HudMean = $null; HudP50 = $null; HudP90 = $null; HudP99 = $null; HudMax = $null
                     FrMean = $null; FrP50 = $null; FrP90 = $null; FrP99 = $null; FrMax = $null; Px4 = $null; Rest = $null; Clean = 'n/a' }
    $m = [regex]::Match($t, 'prof (?:on|off): (\d+) frames over [\d.]+ s \(([\d.]+) fps\)')
    if ($m.Success) { $r.Frames = [int]$m.Groups[1].Value; $r.Fps = Num $m.Groups[2].Value }
    $m = [regex]::Match($t, 'tail, every frame \((\d+) frames\): HUD 2 total us mean ([\d.]+) p50 ([\d.]+) p90 ([\d.]+) p99 ([\d.]+) max ([\d.]+); frame us mean (\d+) p50 (\d+) p90 (\d+) p99 (\d+) max (\d+)')
    if ($m.Success) {
        $g = $m.Groups; $r.Ring = [int]$g[1].Value
        $r.HudMean = Num $g[2].Value; $r.HudP50 = Num $g[3].Value; $r.HudP90 = Num $g[4].Value; $r.HudP99 = Num $g[5].Value; $r.HudMax = Num $g[6].Value
        $r.FrMean = Num $g[7].Value; $r.FrP50 = Num $g[8].Value; $r.FrP90 = Num $g[9].Value; $r.FrP99 = Num $g[10].Value; $r.FrMax = Num $g[11].Value
    }
    $m = [regex]::Match($t, 'PX4 \(hud2\.px4\.\*\) ([\d.]+) / ([\d.]+) us; without PX4 ([\d.]+) / ([\d.]+) us')   # build / submit means, the lines' frames
    if ($m.Success) { $r.Px4 = (Num $m.Groups[1].Value) + (Num $m.Groups[2].Value); $r.Rest = (Num $m.Groups[3].Value) + (Num $m.Groups[4].Value) }
    $m = [regex]::Match($t, 'undisturbed frames \((\d+) of (\d+)\)')
    if ($m.Success) { $r.Clean = "$($m.Groups[1].Value)/$($m.Groups[2].Value)" } elseif ($t -match 'undisturbed frames (\d+) of (\d+): too few') { $r.Clean = "few $($Matches[1])/$($Matches[2])" }
    [pscustomobject]$r
}
# The renderer's own counter (cumulative; a run reads the growth)
function Get-CoreCounters {
    $core = "$(Send-FL 'hud2 core status')"
    $g = { param($t, $rx, $i = 1) $m = [regex]::Match($t, $rx); if ($m.Success) { [long]$m.Groups[$i].Value } else { -1 } }
    [pscustomobject]@{ Raw = $core; Core = (& $g $core 'hud2 core (\d) why='); CoreDrawn = (& $g $core 'frames built=\d+ drawn=(\d+) refused=')   # (`hud2 core status`, hud2.cpp / h2_game.cpp Status)
                       CoreWhy = ([regex]::Match($core, 'hud2 core \d why="([^"]*)"').Groups[1].Value) }
}
function Find-Gaps($d) { @($d.PSObject.Properties | Where-Object { $null -eq $_.Value } | ForEach-Object Name) }
$sampleDump = @"
prof on: 3010 frames over 50.10 s (60 fps); medians / p90 over the last 3010 frames
frame: median 16667 us, p90 16800 us (wall, frame start to frame start)
tail, every frame (3010 frames): HUD 2 total us mean 410.5 p50 400.2 p90 450.0 p99 600.5 max 900.0; frame us mean 16667 p50 16660 p90 16800 p99 17500 max 30000
undisturbed frames 2900 of 3010: too few, the lines
build / submit (means per frame): all 17576.4 / 986.4 us (submit 5 %); PX4 (hud2.px4.*) 10.0 / 5.0 us; without PX4 3.0 / 4.0 us (submit 21 %)
"@

if ($DryRun) {
    Say "quietprof -DryRun, instance $Instance, $stamp"
    $null = Assert-FLNotOwnerInstance $Instance
    Check ([int]$Instance -ge 4 -and [int]$Instance -notin 41..44) "instance $Instance is a lane's own (not the maintainer's, not the gate pool)"
    Check ((Split-Path $root -Leaf) -match '^FLvibed' ) "checkout $root"
    Say "info: hold marker $HoldFlag is $(if (Test-Hold) { 'PRESENT (a real run may start)' } else { 'ABSENT (a real run refuses until the lead makes it)' })"
    $dll = Join-Path $root 'build\release\FLvibed.dll'
    Check (Test-Path -LiteralPath $dll) "release build $dll"
    if (Test-Path -LiteralPath $dll) {
        $txt = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($dll))
        Check ($txt.Contains('tail, every frame (%d frames)')) 'the build holds the prof dump''s tail line'
        $info = Join-Path $root 'build\release\build_info.txt'
        if (Test-Path $info) { Say "info: $((Get-Content $info -Raw).Trim())" }
    }
    $mainExe = Join-Path (Split-Path $root -Parent) 'FLvibed\Install\Freelancer HD Edition\EXE'
    foreach ($f in 'd3d8.dll', 'd3d8_dgvoodoo_new.dll', 'd3d8_dgvoodoo_old.dll', 'd3d8_legacy.dll', 'dxwrapper.dll', 'dxwrapper.ini') { Check (Test-Path -LiteralPath (Join-Path $mainExe $f)) "install EXE\$f (the render chain's files)" }
    $mh = (Get-FileHash (Join-Path $mainExe 'd3d8.dll') -Algorithm SHA256).Hash
    $variants = foreach ($v in 'dgvoodoo_new', 'dgvoodoo_old', 'legacy') { if ((Get-FileHash (Join-Path $mainExe "d3d8_$v.dll") -Algorithm SHA256).Hash -eq $mh) { $v } }
    Check (-not $variants) "the install's d3d8.dll is the dxwrapper chain (it equals variant: $(@($variants) -join ',' ))"
    foreach ($s in $Scenes) {
        Check ($sceneDef.ContainsKey($s)) "scene '$s' is known"
        if ($sceneDef.ContainsKey($s)) {
            $sv = $sceneDef[$s].Save
            $found = if ($sv -match '[\\/]') { Test-Path -LiteralPath $sv } else { Test-Path -LiteralPath (Join-Path $mainExe "..\SAVE\Accts\SinglePlayer\$sv") }
            Check $found "scene $s save $sv"
        }
    }
    foreach ($c in $Configs) { Check ($cfgDef.Contains($c)) "config '$c' is known: $($cfgDef[$c].Cmds -join '; ') ($($cfgDef[$c].Measures))" }
    foreach ($s in $Scenes) { foreach ($c in $Configs) { if ($sceneDef.ContainsKey($s) -and $cfgDef.Contains($c) -and $cfgDef[$c].FlightOnly -and -not $sceneDef[$s].Flight) { Say "info: $s / ${c}: not applicable (draws in flight only): skipped" } } }
    foreach ($k in $cfgDef.Keys) { $cd = $cfgDef[$k]; Check ($cd.Cmds.Count -gt 0 -and $cd.Want.Count -eq 1 -and $cd.Draws -in '', 'core' -and $null -ne $cd.Floor -and $cd.Measures) "config table row '$k' complete" }
    Check ($Frames -ge 100 -and $Frames -le 4096) "-Frames $Frames fits the profile's 4096-frame ring (the tail reads the ring: 4096 is exact)"
    $ng = Join-Path (Split-Path $root -Parent) '.flvibed\no_games.flag'
    Say "info: no-games flag $ng is $(if (Test-Path -LiteralPath $ng) { 'PRESENT (deploy refuses every start)' } else { 'absent' })"
    Check ($SwitchFrames -ge 30 -and $SwitchFrames -le 1000) "-SwitchFrames $SwitchFrames"
    $d = Read-Dump $sampleDump
    Check ((Find-Gaps $d).Count -eq 0 -and $d.HudP99 -eq 600.5 -and $d.FrMax -eq 30000 -and $d.Px4 -eq 15 -and $d.Rest -eq 7 -and $d.Clean -eq 'few 2900/3010') 'the dump parser reads every field of a sample line set'
    $ls = Get-LoadSnap
    Say "info: load now $(Format-Snap $ls)"
    Check ($Size -match '^\s*\d{3,4}\s*,\s*\d{3,4}\s*$') "size '$Size'"
    foreach ($f in 'Send-FL', 'Set-FLInstanceDisplay', 'Get-FLGameProcess', 'Get-FLContacts', 'Enable-FLGodmode', 'Get-FLFrame') { Check ([bool](Get-Command $f -ErrorAction SilentlyContinue)) "harness function $f" }
    Check (Test-Path -LiteralPath (Join-Path $root 'tools\test\deploy.ps1')) 'deploy.ps1'
    Say "wall-time estimate: see the hand-back; out dir would be $OutDir"
    if ($bad.Count) { "quietprof dry run: $($bad.Count) FAILED"; exit 1 }
    'quietprof dry run: OK'
    return
}

# ---- a real run
if (-not (Test-Hold)) { throw "REFUSED: the quiet-window marker $HoldFlag does not exist (the lead makes it when the machine is quiet; no timing without it)" }
foreach ($s in $Scenes) { if (-not $sceneDef.ContainsKey($s)) { throw "unknown scene '$s' (docked, space, fight)" } }
foreach ($c in $Configs) { if (-not $cfgDef.Contains($c)) { throw "unknown config '$c' ($(@($cfgDef.Keys) -join ', '))" } }
if ($Frames -lt 100 -or $Frames -gt 4096) { throw "-Frames ${Frames}: 100 .. 4096 (the profile's ring holds 4096)" }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$deploy = Join-Path $root 'tools\test\deploy.ps1'
$resultsTsv = Join-Path $OutDir 'results.tsv'; $switchTsv = Join-Path $OutDir 'switch.tsv'
$cols = 'scene', 'config', 'run', 'void', 'void_reason', 'quiet', 'chain', 'screen', 'warmup_frames', 'frames', 'fps', 'hud_mean_us', 'hud_p50_us', 'hud_p90_us', 'hud_p99_us', 'hud_max_us',
        'frame_mean_us', 'frame_p50_us', 'frame_p90_us', 'frame_p99_us', 'frame_max_us', 'core_frames_drawn', 'run_seconds', 'px4_us', 'rest_us', 'at_engine_cap', 'undisturbed', 'load_start', 'load_end'
# results.tsv is written whole after every run (a later run of the scene can void an earlier one: the floor check below)
function Write-ResultsTsv { Set-Content $resultsTsv (@($cols -join "`t") + @($rows | ForEach-Object { $r = $_; ($cols | ForEach-Object { "$($r.$_)" }) -join "`t" })) }
Set-Content $resultsTsv ($cols -join "`t")
Set-Content $switchTsv (('scene', 'config', 'switch', 'target', 'hud_max_us', 'hud_p50_us', 'frame_max_us', 'frame_p50_us', 'frame_p99_us', 'frames') -join "`t")
$rows = [Collections.Generic.List[object]]::new(); $swRows = [Collections.Generic.List[object]]::new(); $na = [Collections.Generic.List[string]]::new()
function Cmd([string]$c) { $r = "$(Send-FL $c)"; Say "  > $c -> $($r.Split("`n")[0])"; $r }
function Wait-ProfFrames([int]$N, [double]$MaxSec) {  # one `prof status` a second (the harness's own frame polling would load the game thread)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $MaxSec) {
        if (-not (Test-Hold)) { throw 'the quiet-window marker is gone: stopped' }
        $r = "$(Send-FL 'prof status')"
        if ($r -match '(\d+) frames in the window' -and [int]$Matches[1] -ge $N) { return $true }
        Start-Sleep -Milliseconds ([Math]::Max(200, [Math]::Min(1000, $N)))
    }
    $false
}
function Wait-Frames([int]$N, [double]$MaxSec) {  # the fixed warm-up: the game's own frame counter, polled each second
    $f0 = Get-FLFrame; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $MaxSec) {
        if (-not (Test-Hold)) { throw 'the quiet-window marker is gone: stopped' }
        Start-Sleep -Milliseconds 1000
        $f = Get-FLFrame; if ($f -lt $f0) { $f0 = $f }
        if ($f -ge $f0 + $N) { return $true }
    }
    $false
}
function Start-Scene([string]$scene) {
    $def = $sceneDef[$scene]
    Stop-MyGame
    $null = & $deploy -NoStart -NoBuild -Release -Instance $Instance 2>&1                       # (makes the instance when missing)
    $cn = Get-ChainName
    if ($cn -ne $Chain) { throw "the instance's render chain is '$cn', pinned '$Chain': no game started (a dgVoodoo chain crashes main)" }
    Say (Set-FLInstanceDisplay -N $Instance -Mode borderless -Size $Size)
    $null = & $deploy -Background -Restart -NoBuild -Release -Instance $Instance -Save $def.Save 2>&1
    $null = Wait-FLUntil { "$(Send-FL 'state')" -match 'frame=\d+' } 'the game answering' 120
    if ($def.Fight) { Enable-FLGodmode }
}
function Get-Hostiles { @(Get-FLContacts -Hostile | Sort-Object Distance | Select-Object -First 4) }
function Get-SwitchTargets { $h = @(Get-Hostiles); if ($h.Count -ge 2) { $h } else { @(Get-FLContacts | Where-Object Ship | Sort-Object Distance | Select-Object -First 4) } }
# this instance's games by path (a game started through a lane's Install junction reports the junction's path, which Get-FLGameProcess does not match)
function Stop-MyGame {
    $pat = '\\instances\\' + [regex]::Escape("$Instance") + '\\'
    Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path -match $pat } | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 1500
}

$anyVoid = $false
try {
    foreach ($scene in $Scenes) {
        if (-not (Test-Hold)) { throw 'the quiet-window marker is gone: stopped before the scene' }
        Say "=== scene $scene ($($sceneDef[$scene].Save)) $(Get-Date -Format 'HH:mm:ss')"
        Start-Scene $scene
        $chainFacts = Get-ChainFacts; $chainName = Get-ChainName
        $scr = [regex]::Match("$(Send-FLS 'state')", '(?m)^screen (\d+)x(\d+)'); $screen = "$($scr.Groups[1].Value)x$($scr.Groups[2].Value)"
        Say "chain: $chainFacts; screen $screen"
        $refresh = (@(Get-CimInstance Win32_VideoController | ForEach-Object { $_.CurrentRefreshRate }) | Where-Object { $_ }) -join '/'
        $tm = "$(Send-FL 'timing')"
        Say "pacing: display refresh $refresh Hz; vsync: dxwrapper EnableVSync is $((Select-String -Path (Join-Path (Get-FLInstallDir) 'EXE\dxwrapper.ini') -Pattern '^EnableVSync' | Select-Object -First 1).Line); $tm; $(Send-FL 'fpscap')"
        $engineCap = if ($tm -match 'cap=([\d.]+)') { Num $Matches[1] } else { 0 }   # the game's own frame limiter (exe FpsCapF): a run whose frame time sits on it cannot show a saving in frame time
        foreach ($c in $common) { $null = Cmd $c }
        $sceneStart = Get-LoadSnap; Say "scene start load: $(Format-Snap $sceneStart)"
        $n = 0
        foreach ($cfg in $Configs) {
            if (-not (Test-Hold)) { throw 'the quiet-window marker is gone: stopped before the run' }
            if ($cfgDef[$cfg].FlightOnly -and -not $sceneDef[$scene].Flight) { $na.Add("$scene / ${cfg}: not applicable (draws in flight only)"); Say "--- $scene / ${cfg}: not applicable (draws in flight only): skipped"; continue }
            $n++
            $reasons = [Collections.Generic.List[string]]::new()
            Say "--- $scene / $cfg #$n $(Get-Date -Format 'HH:mm:ss')"
            # a fight does not stay a fight (the player dies, the fight ends: HUD 2 then draws nothing): each run after the first starts from the save again
            if ($sceneDef[$scene].Fight -and $n -gt 1) {
                $null = Load-FLSave (Split-Path $sceneDef[$scene].Save -Leaf)
                foreach ($c in $common) { $null = Cmd $c }
            }
            $def = $cfgDef[$cfg]
            foreach ($c in $def.Cmds) { $null = Cmd $c }
            # read every switch back (the reply of a refused `set` is not trusted): a mismatch voids the run
            $tRun = [Diagnostics.Stopwatch]::StartNew()
            $rb = Get-CoreCounters
            $off = @($def.Want.Keys | Where-Object { $rb.$_ -ne $def.Want[$_] } | ForEach-Object { "$_=$($rb.$_) (wanted $($def.Want[$_]))" })
            if ($off.Count) { $reasons.Add("settings read back $($off -join ', ')") }
            $null = Send-FL 'prof off'
            $f0 = Get-FLFrame
            if (-not (Wait-Frames $Warmup 300)) { $reasons.Add("warm-up of $Warmup frames not reached") }
            $warmDone = (Get-FLFrame) - $f0
            $startLoad = Get-LoadSnap
            $null = Send-FL 'prof on'; $null = Wait-Frames 3 30; $null = Send-FL 'prof reset'
            $k0 = Get-CoreCounters
            $reached = Wait-ProfFrames $Frames 900
            if (-not $reached) { $reasons.Add("$Frames frames not reached in 900 s") }
            $k1 = Get-CoreCounters
            $endLoad = Get-LoadSnap
            Set-Content (Join-Path $OutDir "status_${scene}_${cfg}_$n.txt") "before:`n$($k0.Raw)`nafter:`n$($k1.Raw)"
            $text = "$(Send-FL 'prof dump')"
            Set-Content (Join-Path $OutDir "dump_${scene}_${cfg}_$n.txt") $text
            $null = Send-FL 'prof off'
            $d = Read-Dump $text
            $gaps = Find-Gaps $d | Where-Object { $_ -notin 'Px4', 'Rest' }
            if ($gaps) { $reasons.Add("dump fields missing: $($gaps -join ',') (a build without the tail line?)") }
            if ($chainName -ne $Chain) { $reasons.Add("render chain is '$chainName', pinned '$Chain'") }
            if ($screen -ne ($Size -replace '\s', '' -replace ',', 'x')) { $reasons.Add("screen $screen, wanted $Size") }
            if ($null -ne $d.Ring -and $d.Ring -lt $Frames) { $reasons.Add("only $($d.Ring) frames read") }
            $dCore = $k1.CoreDrawn - $k0.CoreDrawn
            # the renderer's drawn frames prove flight themselves (hud2.cpp Render returns before CorePass outside space)
            if ($sceneDef[$scene].Flight -and $def.Draws -and ($k0.CoreDrawn -lt 0 -or $dCore -lt 0.9 * $Frames)) { $reasons.Add("the renderer drew $dCore of $Frames frames (hud2 core why=`"$($k1.CoreWhy)`")") }
            $quiet = $startLoad.Games -eq 1 -and $endLoad.Games -eq 1 -and $startLoad.Mean -le $MaxLoadPct -and $endLoad.Mean -le $MaxLoadPct
            $void = $reasons.Count -gt 0; if ($void) { $anyVoid = $true }
            $row = [ordered]@{ scene = $scene; config = $cfg; run = $n; void = $(if ($void) { 'VOID' } else { '' }); void_reason = ($reasons -join ' | '); quiet = $(if ($quiet) { 'yes' } else { 'NO (loaded: ratios only)' })
                               chain = $chainFacts; screen = $screen; warmup_frames = $warmDone; frames = $d.Ring; fps = $d.Fps; hud_mean_us = $d.HudMean; hud_p50_us = $d.HudP50; hud_p90_us = $d.HudP90
                               hud_p99_us = $d.HudP99; hud_max_us = $d.HudMax; frame_mean_us = $d.FrMean; frame_p50_us = $d.FrP50; frame_p90_us = $d.FrP90; frame_p99_us = $d.FrP99; frame_max_us = $d.FrMax
                               core_frames_drawn = $dCore; run_seconds = [int]$tRun.Elapsed.TotalSeconds; px4_us = $d.Px4; rest_us = $d.Rest
                               at_engine_cap = $(if ($engineCap -gt 0 -and $d.FrP50 -le 1.03 * 1e6 / $engineCap) { 'AT ENGINE CAP' } else { '' }); undisturbed = $d.Clean; load_start = (Format-Snap $startLoad); load_end = (Format-Snap $endLoad) }
            $rows.Add([pscustomobject]$row); Write-ResultsTsv
            # the floor (the classic HUD) must not spend HUD 2's time: against the scene's costliest HUD 2 run, whichever ran first
            $sc = @($rows | Where-Object { $_.scene -eq $scene }); $hud2 = @($sc | Where-Object { -not $cfgDef[$_.config].Floor -and -not $_.void -and $_.hud_p50_us -gt 0 })
            if ($hud2.Count) {
                $top = ($hud2 | Sort-Object hud_p50_us -Descending)[0]
                foreach ($fr in @($sc | Where-Object { $cfgDef[$_.config].Floor -and -not $_.void -and $_.hud_p50_us -gt 0.5 * $top.hud_p50_us })) {
                    $fr.void = 'VOID'; $fr.void_reason = (@($fr.void_reason, "classic HUD run still spends $($fr.hud_p50_us) us ($($top.config) run: $($top.hud_p50_us) us): HUD 2 not removed") | Where-Object { $_ }) -join ' | '
                    $anyVoid = $true; Say "  $($fr.config) #$($fr.run) VOID: $($fr.void_reason)"; Write-ResultsTsv
                }
            }
            Say "  hud mean $($d.HudMean) p50 $($d.HudP50) p90 $($d.HudP90) p99 $($d.HudP99) max $($d.HudMax) us; frame p99 $($d.FrP99) max $($d.FrMax) us; $($row.void) $($row.void_reason)"
            # the target switch (the fight only): the spike of the first frames after a switch, the profile restarted before each
            if ($sceneDef[$scene].Fight -and -not ($reasons -match 'render chain')) {
                $hs = Get-SwitchTargets
                if ($hs.Count -lt 2) { Say "  switch: only $($hs.Count) ship(s): no switch measured"; $swRows.Add([pscustomobject]@{ scene = $scene; config = $cfg; switch = 0; target = 'none'; hud_max_us = ''; hud_p50_us = ''; frame_max_us = ''; frame_p50_us = ''; frame_p99_us = ''; frames = 0 }) }
                else {
                    $null = Send-FL 'prof on'; $null = Wait-Frames 3 30
                    for ($k = 1; $k -le $Switches; $k++) {
                        if (-not (Test-Hold)) { throw 'the quiet-window marker is gone: stopped' }
                        $tSw = [Diagnostics.Stopwatch]::StartNew()
                        $cur = [regex]::Match("$(Send-FL 'targetinfo')", 'id=(\d+) ').Groups[1].Value
                        $t = @(Get-SwitchTargets | Where-Object { "$($_.Id)" -ne $cur })[0]   # (fresh each time: ships die; never the current target; hostile ships, else any ship)
                        if (-not $t) { Say "  switch ${k}: no other ship"; break }
                        $tPick = $tSw.Elapsed.TotalSeconds
                        $null = Send-FL 'prof reset'; $null = Wait-ProfFrames 5 20; $null = Send-FL 'prof reset'
                        $r = "$(Send-FL "settarget $($t.Id)")"
                        $null = Wait-ProfFrames $SwitchFrames 60
                        $tWin = $tSw.Elapsed.TotalSeconds
                        $st = "$(Send-FL 'prof dump')"; Set-Content (Join-Path $OutDir "dump_${scene}_${cfg}_${n}_switch$k.txt") $st   # (the spike's own scopes: what it was)
                        $sd = Read-Dump $st
                        Say ([string]::Format($inv, '  switch {0} took {1:F1} s: pick {2:F1}, window {3:F1}, dump {4:F1}', $k, $tSw.Elapsed.TotalSeconds, $tPick, $tWin - $tPick, $tSw.Elapsed.TotalSeconds - $tWin))
                        $now = [regex]::Match("$(Send-FL 'targetinfo')", 'id=(\d+) ').Groups[1].Value
                        $ok = $now -eq "$($t.Id)"
                        $sw = [ordered]@{ scene = $scene; config = $cfg; switch = $k; target = "$($t.Id) $($t.Name) ($($r.Split("`n")[0]))$(if (-not $ok) { ' VOID: target did not change' })"; hud_max_us = $sd.HudMax; hud_p50_us = $sd.HudP50; frame_max_us = $sd.FrMax
                                          frame_p50_us = $sd.FrP50; frame_p99_us = $sd.FrP99; frames = $sd.Ring }
                        Add-Content $switchTsv ((@('scene', 'config', 'switch', 'target', 'hud_max_us', 'hud_p50_us', 'frame_max_us', 'frame_p50_us', 'frame_p99_us', 'frames') | ForEach-Object { "$($sw[$_])" }) -join "`t")
                        $swRows.Add([pscustomobject]$sw)
                        Say "  switch $k -> $($t.Name): HUD 2 worst $($sd.HudMax) us (p50 $($sd.HudP50)), frame worst $($sd.FrMax) us (p50 $($sd.FrP50))"
                    }
                    $null = Send-FL 'prof off'
                }
            }
        }
        $sceneEnd = Get-LoadSnap; Say "scene end load: $(Format-Snap $sceneEnd)"
        $rows | Where-Object { $_.scene -eq $scene } | ForEach-Object { $_ | Add-Member -NotePropertyName sceneLoad -NotePropertyValue "start $(Format-Snap $sceneStart); end $(Format-Snap $sceneEnd)" -Force }
    }
} catch {
    Say "STOPPED: $($_.Exception.Message)"; $bad.Add("stopped: $($_.Exception.Message)")
} finally {
    $null = try { Send-FL 'prof off' } catch { }
    Stop-MyGame
    $logLines | Set-Content (Join-Path $OutDir 'log.txt')
    # the short table
    $md = [Collections.Generic.List[string]]::new()
    $md.Add("# quietprof $stamp (instance $Instance, $Size, warm-up $Warmup frames, $Frames frames a run; chain pinned '$Chain')")
    $md.Add(''); $md.Add('HUD 2 whole-root time per frame, us, every frame (budget about 500 us). VOID rows are not results. A row marked loaded is ratios only.'); $md.Add('')
    $md.Add('Configurations:'); foreach ($c in @($rows | ForEach-Object config | Select-Object -Unique)) { $md.Add("- $c ($($cfgDef[$c].Cmds -join '; ')): $($cfgDef[$c].Measures)") }; $md.Add('')
    $md.Add('| scene | config | run | status | mean | p50 | p90 | p99 | max | frame mean | frame p99 | frame max | renderer frames | fps | undisturbed | frame limiter |'); $md.Add('|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|')
    foreach ($r in $rows) { $md.Add("| $($r.scene) | $($r.config) | $($r.run) | $(if ($r.void) { 'VOID: ' + ($r.void_reason -replace '\|', ';') } elseif ($r.quiet -ne 'yes') { 'LOADED' } else { 'quiet' }) | $($r.hud_mean_us) | $($r.hud_p50_us) | $($r.hud_p90_us) | $($r.hud_p99_us) | $($r.hud_max_us) | $($r.frame_mean_us) | $($r.frame_p99_us) | $($r.frame_max_us) | $($r.core_frames_drawn) | $($r.fps) | $($r.undisturbed) | $($r.at_engine_cap) |") }
    $md.Add(''); $md.Add("Frame pacing: the game's own limiter (timing cap, $engineCap fps = $(if ($engineCap -gt 0) { [int](1e6 / $engineCap) } else { '?' }) us) is on; vsync is off in dxwrapper.ini. A run marked AT ENGINE CAP has its frames held at the limiter: its frame time cannot show a saving, only HUD 2's own CPU time can. The none run (classic HUD) is the frame-time floor.")
    if ($swRows.Count) {
        $md.Add(''); $md.Add("Target switches (fight): the $SwitchFrames frames after each switch, us"); $md.Add('')
        $md.Add('| config | switch | target | HUD 2 worst | HUD 2 p50 | frame worst | frame p50 |'); $md.Add('|---|---|---|---|---|---|---|')
        foreach ($s in $swRows) { $md.Add("| $($s.config) | $($s.switch) | $($s.target) | $($s.hud_max_us) | $($s.hud_p50_us) | $($s.frame_max_us) | $($s.frame_p50_us) |") }
        foreach ($cf in ($swRows | Where-Object { $_.hud_max_us -ne '' } | Group-Object config)) {
            $md.Add(''); $md.Add("config $($cf.Name): worst HUD 2 frame in any switch window $(($cf.Group | Measure-Object hud_max_us -Maximum).Maximum) us, worst frame $(($cf.Group | Measure-Object frame_max_us -Maximum).Maximum) us")
        }
    }
    if ($na.Count) { $md.Add(''); $md.Add("Not run (not applicable): $($na -join '; ').") }
    $md.Add(''); $md.Add('Load (Freelancer.exe count, cores) per run: results.tsv load_start / load_end.')
    $md | Set-Content (Join-Path $OutDir 'results.md')
}
"out dir: $OutDir"
if ($bad.Count -or $anyVoid) { "quietprof: $($bad.Count) failure(s), void runs: $anyVoid"; exit 1 }
'quietprof: OK'
