# The flight HUD's deadline proved on a held world (modules\hud\src\archlook.h kStuckS): the looks worker is hung by the TEST ONLY verb
# `hud2 core hang <s>`; the game's own HUD must come back, and HUD 2 again once the job has ended.
#   tools\test\harness\hud_hang.ps1 -Instance <n> [-Mode first,flight,queue,reload] [-Out <folder>]
# first: hung before the first frame; flight: while the HUD is drawn, then another house needs a new frame; queue: twenty jobs of 1.5 s,
# none over the deadline, the wait as a whole is; reload: the logic reloaded while the job hangs (the stop leaves it, the new HUD comes).
# The checkout's own dev build on world 0 of the lane's instance (never 41-44), 1 to 3 minutes a mode; `frame` says FAILED while the
# game's HUD is back ("HUD 2 drew nothing") and still writes its picture. Out: hud_hang\<time>\ of world_root.ps1's folder: <mode>.txt,
# the pictures. Exit 0 every mode passed, 1 one did not. No source may change while it runs (the world would build and reload).
param([Parameter(Mandatory)][ValidatePattern('^\d{1,2}$')][string]$Instance, [ValidateSet('first', 'flight', 'queue', 'reload')][string[]]$Mode = @('first', 'flight', 'queue', 'reload'), [string]$Out = '')
$ErrorActionPreference = 'Stop'
if ([int]$Instance -in 41..44) { throw "instance $Instance is the gate pool's (41-44): name the lane's own" }
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$fb = Join-Path $repo 'build\bench\flbench.exe'
if (-not (Test-Path -LiteralPath $fb)) { throw "no bench at $fb (tools\build\buildlock.ps1 bench)" }
. (Join-Path $repo 'tools\bench\engine\world_root.ps1')
$root = Get-FLScratchRoot $repo
if (-not $Out) { $Out = Join-Path $root "hud_hang\$(Get-Date -Format yyyyMMdd_HHmmss)" }
$Out = (New-Item -ItemType Directory -Force $Out).FullName
$game = Join-Path $root "worlds\w$($Instance)_0\Freelancer HD Edition"
$save = 'SaveC706' # (tools\test\README.md section 6: in space, no fight: a standing ship under fire may be lost before the job ends)

function Invoke-World([string[]]$Verbs) { & $fb world --call --instance $Instance @Verbs 2>&1 | ForEach-Object { "$_" } }
function Get-Frame([string]$Name) { "frame 0 $(($Out -replace '\\', '/'))/$Name.png" }
# one mode: its lines into <mode>.txt; true when the HUD went and came as it must
function Test-Hang([string]$M) {
    $o = [Collections.Generic.List[string]]::new()
    $open = 'start 0 render=1 device=real sound=0 size=1920x1080', 'read 0 set hud_style 2'
    $back = $false; $again = $false
    if ($M -eq 'first') { Invoke-World ($open + 'read 0 hud2 core hang 60' + "park 0 $save") | ForEach-Object { $o.Add($_) } }
    else {
        Invoke-World ($open + "park 0 $save" + 'step 0 60' + 'read 0 hud2 core status') | ForEach-Object { $o.Add($_) }
        # (the hang and what needs the worker in one call: on a busy PC flbench itself takes seconds to start)
        [string[]]$hang = if ($M -eq 'queue') { @('read 0 hud2 core hang 1.5') * 20 } else { 'read 0 hud2 core hang 30' }
        if ($M -ne 'reload') { $hang += 'read 0 set hud_house liberty', 'step 0 2' }
        Invoke-World $hang | ForEach-Object { $o.Add($_) }
    }
    if ($M -eq 'reload') { # (a new logic: its own worker, its own first frame, while the old job still hangs)
        Invoke-World @('read 0 reload', 'read 0 set hud_style 2') | ForEach-Object { $o.Add($_) }
        $back = [bool](Select-String -LiteralPath (Join-Path $game 'EXE\FLController.log') -Pattern 'left to itself' -Quiet)
    }
    $t = [Diagnostics.Stopwatch]::StartNew()
    while ($t.Elapsed.TotalSeconds -lt 90 -and -not $again) {
        $s = @(Invoke-World @('step 0 40', 'read 0 hud2 core status')) # (over the 30 refused frames the rule wants, however slow the looks come)
        $o.Add("look at $([Math]::Round($t.Elapsed.TotalSeconds, 1)) s: $(@($s -match '^frames built=') -join '')")
        $stood = [bool]($s -match "the game's HUD back until one draws")
        $drew = [bool]($s -match '^frames built=\d+ drawn=[1-9]\d* .*why=""')
        if ($stood -and -not $back) {
            $back = $true
            $o.Add("== the game's HUD back $([Math]::Round($t.Elapsed.TotalSeconds, 1)) s after the first look"); $s | ForEach-Object { $o.Add($_) }
            Invoke-World @('step 0 40', (Get-Frame "${M}_back")) | ForEach-Object { $o.Add($_) }
        }
        elseif ($back -and $drew -and -not $stood) {
            $again = $true
            $o.Add("== HUD 2 drawn $([Math]::Round($t.Elapsed.TotalSeconds, 1)) s after the first look"); $s | ForEach-Object { $o.Add($_) }
            Invoke-World @('step 0 60', (Get-Frame "${M}_again")) | ForEach-Object { $o.Add($_) }
        }
        Start-Sleep -Milliseconds 200
    }
    Invoke-World @('stop all') | ForEach-Object { $o.Add($_) }
    Get-Content -LiteralPath (Join-Path $game 'EXE\FLController.log') | Where-Object { $_ -match 'hud2 (core|arch): (no frame|a frame made|made ahead|the looks worker)' } | ForEach-Object { $o.Add($_) }
    [IO.File]::WriteAllLines((Join-Path $Out "$M.txt"), $o)
    $o | Where-Object { $_ -match '^== |^\[.*(no frame|left to itself)' } | ForEach-Object { Write-Host "  $($_.Substring(0, [Math]::Min(200, $_.Length)))" }
    $back -and $again
}

$mine = $null
if (-not (Get-CimInstance Win32_Process -Filter "Name='flbench.exe'" | Where-Object { $_.CommandLine -match "--host --instance $Instance\b" })) {
    $mine = Start-Process -FilePath $fb -WorkingDirectory $repo -ArgumentList "world --host --instance $Instance --idle 10" -WindowStyle Hidden -PassThru
    Start-Sleep 3
}
$failed = 0
try {
    foreach ($m in $Mode) {
        $made = Invoke-World @('make 1 dev')
        if (-not ($made -match 'made in')) { throw "no world: $($made -join ' | ')" }
        $ok = Test-Hang $m
        "$(if ($ok) { 'PASS' } else { $failed++; 'FAILED' }) hud_hang $m"
    }
}
finally { if ($mine -and -not $mine.HasExited) { Stop-Process -Id $mine.Id -Force } }
"hud_hang: $(@($Mode).Count - $failed) of $(@($Mode).Count) modes passed; $Out"
exit $(if ($failed) { 1 } else { 0 })
