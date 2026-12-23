# HUD 2 against another plugin's balanced device reference (audit 340): one background game, the docked save, then the
# space save. Before each step the host's test-only `d3dref` asks the device for itself and releases it at once (the
# pattern of a plugin's GetDevice + Release, an overlay's or a capture tool's QueryInterface); HD Edition's dxwrapper
# 1.3.7700.25 then deletes every live state block; the first one docked and the one in flight also poison the deleted
# blocks (written as the heap's reuse would: whoever still holds one faults on its next use, not only by chance). Docked:
# the NeuroNet opened and closed -Opens times (a state block HUD 2 kept between frames faulted there, dxwrapper.dll+0x13AEF,
# once the heap reused it); in flight: -FlightFrames frames of HUD 2. Checks: the game alive, no crash block, no module
# fault the host caught (before the fix: "FATAL: exception 0xC0000005 in the hud module" right after the poisoned
# reference), no state block alive between frames (`d3dref`'s count before the release is 0; -1 on another Direct3D 8:
# not judged). Frames: one docked with the NeuroNet
# open, one in flight. build\release, no build.
#   tests\game\hud2_devref.ps1 -Instance <n> [-DockedSave SaveC701.fl] [-SpaceSave SaveC706.fl] [-Opens 8] [-FlightFrames 300]
param([string]$Instance = '', [string]$DockedSave = 'SaveC701.fl', [string]$SpaceSave = 'SaveC706.fl', [int]$Opens = 8,
      [int]$FlightFrames = 300)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Instance) { throw 'name the game instance: -Instance <n> (no default: a default instance belongs to no checkout - tools\test\README.md section 4)' }
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\fldata.ps1')
$dir = New-FLRunDir -Parent (Join-Path $root 'research\experience\runs\hud2_devref') -Instance $Instance
$checks = Join-Path $dir 'checks.txt'
$script:pass = 0; $script:failed = [Collections.Generic.List[string]]::new(); $script:ctx = 'start'
$crashSince = Get-Date
function Say([string]$line) { Write-Host $line; Add-Content -LiteralPath $checks $line }
function Check([bool]$ok, [string]$what) {
    $line = '{0} [{1}] {2}' -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $script:ctx, $what
    if ($ok) { $script:pass++ } else { $script:failed.Add($line) }
    Say $line
}
function KV([string]$s) { $h = @{}; foreach ($m in [regex]::Matches($s, '(\w+)=(\S*)')) { if (-not $h.ContainsKey($m.Groups[1].Value)) { $h[$m.Groups[1].Value] = $m.Groups[2].Value } }; $h }
function Strip { KV (Send-FL 'nnstrip') }
function Alive { [bool](Get-FLGameProcess) }
# a module's fault the host caught ("FATAL: exception ... in the hud module: it is stopped"): the game lives on, HUD 2 not
function ModuleFaults { @(Select-String -LiteralPath (Join-Path (Get-FLInstallDir) 'EXE\FLController.log') -Pattern 'FATAL: ' -ErrorAction SilentlyContinue | ForEach-Object { $_.Line }) }
# the balanced reference; its reply judged: the QueryInterface answered and no state block alive between frames
# (`poison`: the blocks the release deleted written as a reuse of the heap would, so a pointer kept to one faults on its
# next use - the latent fault made certain; core\host\router.cpp D3dRefReply)
function DevRef([string]$when, [switch]$Poison) {
    $r = "$(Send-FL $(if ($Poison) { 'd3dref poison' } else { 'd3dref' }))"
    Say "  $when`: $r"
    $m = [regex]::Match($r, 'QueryInterface 0x([0-9A-F]{8}), Release (\d+), state blocks (-?\d+) -> (-?\d+)')
    Check ($m.Success -and $m.Groups[1].Value -eq '00000000') "$when`: the device answers its own QueryInterface"
    if (-not $m.Success -or $m.Groups[3].Value -eq '-1') { Say "  $when`: the state blocks not counted (not HD Edition's dxwrapper 1.3.7700.25): not judged" }
    else { Check ($m.Groups[3].Value -eq '0') "$when`: no state block alive between frames (dxwrapper's count $($m.Groups[3].Value))" }
}
try {
    $script:ctx = 'docked'
    & (Join-Path $root 'tools\test\deploy.ps1') -Background -NoBuild -Release -Instance $Instance -Save $DockedSave | Select-Object -Last 1 | ForEach-Object { Say "  $_" }
    $null = Wait-FLUntil { (Get-FLMode) -eq 'docked' } "docked after $DockedSave" 60
    $null = Wait-FLUntil { (((Send-FL 'hotspots') -split "`n")[-1]) -match 'ready$' } 'the room ready (no window sliding)' 15
    $null = Wait-FLFramesPassed 30
    for ($i = 1; $i -le $Opens -and (Alive); $i++) {
        DevRef "open $i" -Poison:($i -eq 1)
        $null = Wait-FLUntil { (((Send-FL 'hotspots') -split "`n")[-1]) -match 'ready$' } "the room ready ($i)" 15
        $null = Send-FL 'tap USER_INVENTORY'
        # (the game drops the inventory command while a window slides: sent once more, as nn_pages.ps1 does)
        try { $null = Wait-FLUntil { (Strip).standing -eq '1' } "the NeuroNet open ($i)" 4 } catch { Say "  open $i`: the command dropped, sent again"; $null = Send-FL 'tap USER_INVENTORY' }
        $null = Wait-FLUntil { (Strip).standing -eq '1' } "the NeuroNet open ($i)" 15
        $null = Wait-FLFramesPassed 20
        if ($i -eq 1) { $null = Save-FLShot -Name 'docked_neuronet' -Dir $dir }
        $null = Send-FL 'nnstrip close'
        $null = Wait-FLUntil { (Strip).standing -eq '0' } "the NeuroNet closed ($i)" 15
        $null = Wait-FLFramesPassed 10
    }
    Check (Alive) "the game alive after $Opens NeuroNet opens, each after a balanced device reference"
    $f = ModuleFaults; Check ($f.Count -eq 0) "no module fault docked$(if ($f.Count) { ': ' + ($f -join ' | ') })"
    $script:ctx = 'flight'
    Say "  $(Load-FLSave $SpaceSave)"
    $null = Wait-FLUntil { (Get-FLMode) -eq 'space' } "space after $SpaceSave" 60
    $null = Wait-FLFramesPassed 30
    DevRef 'in flight' -Poison
    $null = Wait-FLFramesPassed $FlightFrames 60
    $null = Save-FLShot -Name 'flight' -Dir $dir
    Check (Alive) "the game alive after $FlightFrames frames of HUD 2 in flight"
    $f = ModuleFaults; Check ($f.Count -eq 0) "no module fault in flight$(if ($f.Count) { ': ' + ($f -join ' | ') })"
} catch {
    $script:failed.Add("FAIL [$($script:ctx)] the run stopped: $($_.Exception.Message)"); Say "FAIL [$($script:ctx)] the run stopped: $($_.Exception.Message) (game alive: $(Alive))"
    foreach ($l in ModuleFaults) { Check $false "module fault: $l" }
} finally {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    Get-FLGameProcess | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue
    Copy-Item -LiteralPath (Join-Path (Get-FLInstallDir) 'EXE\FLController.log') -Destination $dir -ErrorAction SilentlyContinue # (the run's evidence)
    Get-CimInstance Win32_Process -Filter "Name='pwsh.exe'" | Where-Object { $_.CommandLine -match 'flshots\.ps1' -and $_.CommandLine -match "-Instance $([regex]::Escape($Instance))(\s|$)" } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
}
$script:ctx = 'run'
foreach ($c in @(Get-FLCrashBlocks $crashSince)) { Check $false "a game crashed during the run (EXE\FLvibed_crash.log):`n$c" }
Say ''
Say ("hud2 devref: {0} checks passed, {1} failed - {2}" -f $script:pass, $script:failed.Count, $dir)
if ($script:failed.Count) { $script:failed | ForEach-Object { Say $_ }; Say 'HUD2 DEVREF: FAIL'; exit 1 }
Say 'HUD2 DEVREF: PASS'
exit 0
