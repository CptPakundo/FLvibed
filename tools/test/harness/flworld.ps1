# The harness on route 1's world (plan 3; lane fastgate, 9 Dec 2026, the maintainer's 6 Dec "How do we make them go faster?" and his
# 9 Dec "Now, beside the HUD work"): a game net's OWN script (tests\game\*.ps1) runs on a world the bench started and holds (`flbench
# world`, tools\bench\world.cpp: the install's own Freelancer.exe, hidden, silent, render off on the null device), never on a game it
# starts. Loaded at the end of flctl.ps1, flsub.ps1 and fldata.ps1 (so its definitions are the last whichever of them a net loads last);
# does nothing unless FLVIBED_WORLD is set, which only tools\test\harness\world_net.ps1 sets (run by flbench's verb `net`, its only
# caller). What changes for the net, and nothing else:
#   - the game's clock is the world's frames: the world stays held, and every wait of the harness steps it instead of letting a wall
#     clock pass (Wait-FLFramesPassed n = n frames; Wait-FLFrames one frame a look; Start-Sleep x ms = ceil(x * 60 / 1000) frames, at
#     least one: Wait-FLUntil's 50 ms look = 3 frames, as at 1x). The world's virtual clock is on (1/60 s a frame), so the game's and
#     FLvibed's timers count those frames. A load runs unheld (the load screen has its own loop) and the world is held again after it.
#   - the debug channel is the world's own (FLVIBED_INSTANCE = the world's name), each command followed by the engine's wake
#     (tools\bench\engine\engine_client.cs): a held engine answers at once; each command costs one frame first (Send-FLLocked: at 1x a
#     frame runs between two commands, its update and its draw); `fpscap <n>` is sent as `fpscap 0` (it paces the wall clock only)
#   - the install is the world's folder (Get-FLInstallDir); the game process is the world's: Stop-Process / Wait-Process on it end
#     nothing; a stop after the net's own first deploy marks a cold start, which the next deploy makes (Restart-FLWorld)
#   - deploy.ps1 starts nothing itself: Invoke-FLWorldDeploy has flbench start the world again (Restart-FLWorld: world.cpp Restart, the
#     no-games exception's own path) when the start asks what the running world is not (another module set, -Set start values, deploy
#     -Restart, a cold start after the net's stop, the main menu at another size or from a game), sets the size the net asked with
#     Set-FLInstanceDisplay through the game's own SetupScreen (`engine size`, verified after) and loads the start's save on the world;
#     anything it cannot carry (-Impl, -Fresh, -Intro, -GameArgs, -NoTestSwitch, a build other than the world's: release, or dev on a
#     `make <N> dev` world; a module set without the controller, whose channel drives the world) is REFUSED: never run as if it were the
#     same check. Load-FLSave starts the world again once for a save written after its start (the game reads its saves at its start)
#   - frames: the world draws nothing (render off), so Save-FLShot throws; each net's Shot says "not taken (world)" instead
#   - run folders: New-FLRunDir puts them under FLVIBED_WORLD_OUT (the lane's scratch), never research\experience
# Fails closed: the world's name, its game's pid and exe, and this process's parent (the checkout's build\bench\flbench.exe) are checked
# before any override; a mismatch throws, and no net runs.
if (-not $env:FLVIBED_WORLD) { return }
$script:FLWorldRoot = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
if (-not $global:FLWorldOk) {
    $name = "$env:FLVIBED_WORLD"
    if ($name -cnotmatch '^w\d{1,2}_\d{1,2}$') { throw "REFUSED (world): FLVIBED_WORLD '$name' is not a world's name (w<instance>_<k>)" }
    if ("$env:FLVIBED_INSTANCE" -cne $name) { throw "REFUSED (world): FLVIBED_INSTANCE '$env:FLVIBED_INSTANCE' is not the world's name $name (its debug channels)" }
    $wpid = 0; if (-not [int]::TryParse("$env:FLVIBED_WORLD_PID", [ref]$wpid) -or $wpid -le 0) { throw "REFUSED (world): FLVIBED_WORLD_PID '$env:FLVIBED_WORLD_PID'" }
    . (Join-Path $script:FLWorldRoot 'tools\bench\engine\world_root.ps1')
    $inst = Join-Path (Get-FLScratchRoot $script:FLWorldRoot) "worlds\$name\Freelancer HD Edition"
    $wp = Get-Process -Id $wpid -ErrorAction SilentlyContinue
    if (-not $wp -or -not $wp.Path -or $wp.Path -ine (Join-Path $inst 'EXE\Freelancer.exe')) { throw "REFUSED (world): pid $wpid is not world $name's game ($(if ($wp) { $wp.Path } else { 'no such process' }))" }
    # run under this checkout's flbench only (world_net.ps1 is its child; the net runs in that same process)
    $me = Get-CimInstance Win32_Process -Filter "ProcessId = $PID" -ErrorAction Stop
    $par = Get-CimInstance Win32_Process -Filter "ProcessId = $($me.ParentProcessId)" -ErrorAction Stop
    $fb = Join-Path $script:FLWorldRoot 'build\bench\flbench.exe'
    if (-not $par -or -not $par.ExecutablePath -or [IO.Path]::GetFullPath($par.ExecutablePath) -ine $fb -or $par.CreationDate -gt $me.CreationDate) {
        throw "REFUSED (world): a net runs on a world only under $fb (its verb net); this process's parent is $(if ($par) { $par.ExecutablePath } else { 'gone' })"
    }
    if (-not ('EngineClient' -as [type])) { Add-Type -Path (Join-Path $script:FLWorldRoot 'tools\bench\engine\engine_client.cs') }
    $global:FLWorldName = $name; $global:FLWorldPid = $wpid; $global:FLWorldInstall = $inst
    $global:FLWorldClient = [EngineClient]::new($name, $wpid)
    $global:FLWorldWake = [Threading.EventWaitHandle]::OpenExisting("Local\FLvibedEngineWake_$wpid")
    $global:FLWorldHeld = $true; $global:FLWorldFrames = 0; $global:FLWorldWantSize = ''; $global:FLWorldStopAsked = $false; $global:FLWorldRestarts = 0; $global:FLWorldDeploys = 0
    # (the world's start as flbench made it: its start values, which a deploy without -Set must find - world.ps1's start.json)
    $sj = Join-Path (Split-Path $inst -Parent) 'start.json'
    $global:FLWorldStart = if (Test-Path -LiteralPath $sj) { [IO.File]::ReadAllText($sj) | ConvertFrom-Json } else { @{ Modules = ''; SetValues = '' } }
    # (its device: a net whose check needs a real Direct3D device, a Reset, says it cannot judge on the null one - hud_modules' reset row)
    $global:FLWorldNullDevice = [bool]$global:FLWorldStart.NullDevice
    $global:FLWorldOk = $true
}
# the size the game renders at now (`winmode`: "render <w>x<h>")
function Get-FLWorldRender { [regex]::Match("$($global:FLWorldClient.Send('winmode'))", 'render (\d+x\d+)').Groups[1].Value }

# ---- the world's clock: steps of the held engine
function Step-FLWorld([int]$Frames) {
    if ($Frames -lt 1) { return }
    if (-not $global:FLWorldHeld) { throw 'world: a step while the world runs unheld (inside a load)' }
    try { $null = $global:FLWorldClient.Step($Frames) } catch { throw "world: the step failed: $(Get-FLWorldError $_)" }
    $global:FLWorldFrames += $Frames
}
function Get-FLWorldError($e) { $x = $e.Exception; while ($x.InnerException) { $x = $x.InnerException }; $x.Message }
function Set-FLWorldRun { $r = $global:FLWorldClient.Send('engine run'); if ($r -notmatch '^engine: running') { throw "world: engine run: $r" }; $global:FLWorldHeld = $false }
function Set-FLWorldHold { $null = $global:FLWorldClient.Hold(); $global:FLWorldHeld = $true }

# ---- a world's start again, inside the net (a cold start as the net's deploy asks it at 1x: another module set, -Set start values, a
# size at the main menu, a stop of its game, a save written after the start). The net ends the game; flbench starts it again (world.cpp
# Restart: world.ps1 -Op start under flbench, as its `start` did, with this start's size / module lines / values over it), asked by
# restart.req in the world's folder and answered by restart.done ("pid <n>" at the main menu, or "error <why>"); then this side's channel
function Restart-FLWorld([string]$Modules = '', [string]$SetValues = '', [string]$Size = '', [string]$Why = '') {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $wdir = Split-Path $global:FLWorldInstall -Parent
    $old = $global:FLWorldPid
    Microsoft.PowerShell.Management\Stop-Process -Id $old -Force -ErrorAction SilentlyContinue
    Microsoft.PowerShell.Management\Wait-Process -Id $old -Timeout 20 -ErrorAction SilentlyContinue
    if (Get-Process -Id $old -ErrorAction SilentlyContinue) { throw "world ${global:FLWorldName}: the restart could not end pid $old" }
    try { $global:FLWorldClient.Dispose() } catch { }
    try { $global:FLWorldWake.Dispose() } catch { }
    $done = Join-Path $wdir 'restart.done'
    [IO.File]::Delete($done)
    [IO.File]::WriteAllText((Join-Path $wdir 'restart.req.tmp'), "size=$Size`nmodules=$Modules`nset=$SetValues`n")
    [IO.File]::Move((Join-Path $wdir 'restart.req.tmp'), (Join-Path $wdir 'restart.req'), $true)
    # (flbench's answer: its start waits up to 180 s for the channel and 300 s in all for the main menu)
    while (-not [IO.File]::Exists($done)) {
        if ($sw.Elapsed.TotalSeconds -gt 330) { throw "world ${global:FLWorldName}: no answer from flbench to the restart in 330 s" }
        [Threading.Thread]::Sleep(50)
    }
    $ans = [IO.File]::ReadAllText($done).Trim(); [IO.File]::Delete($done)
    if ($ans -notmatch '^pid (\d+)$') { throw "world ${global:FLWorldName}: the restart failed: $ans" }
    $new = [int]$Matches[1]
    $p = Get-Process -Id $new -ErrorAction SilentlyContinue
    if (-not $p -or $p.Path -ine (Join-Path $global:FLWorldInstall 'EXE\Freelancer.exe')) { throw "world ${global:FLWorldName}: the restart's pid $new is not the world's game" }
    $global:FLWorldPid = $new; $env:FLVIBED_WORLD_PID = "$new"; $global:FLWorldHeld = $false
    $global:FLWorldClient = [EngineClient]::new($global:FLWorldName, $new)
    $global:FLWorldWake = [Threading.EventWaitHandle]::OpenExisting("Local\FLvibedEngineWake_$new")
    Set-FLWorldHold
    $global:FLWorldStopAsked = $false; $global:FLWorldRestarts = 1 + [int]$global:FLWorldRestarts
    $global:FLWorldStart = @{ Modules = $Modules; SetValues = $SetValues }
    "world ${global:FLWorldName}: started again in {0:N1} s, pid {1} ({2})" -f $sw.Elapsed.TotalSeconds, $new, $Why
}

# ---- the overrides
function Get-FLInstallDir { $global:FLWorldInstall }
$script:FLInstallDir = $global:FLWorldInstall
if (Test-Path variable:script:FLSExe) { $script:FLSExe = Join-Path $global:FLWorldInstall 'EXE' }

# the controller's channel through the engine client (the same mutex as Send-FL's; the wake makes a held engine answer at once). A
# command costs one frame, as at 1x: there the game serves its channel once a frame, so between two commands of a script a frame runs
# whole (its update and its draw). Without it a net reads a state the game has not drawn yet: info_compare's S-scroll pressed down
# past the INFO page's end and read the page's line before its view clamped it (info_view.cpp:39), first=43 of 40 (the spike of 9 Dec)
function Send-FLLocked([string]$Command, [int]$TimeoutMs = 5000) {
    if ($global:FLWorldHeld) { Step-FLWorld 1 }
    # a frame cap (`fpscap <n>`, the nets' "no more than 60 fps") paces the wall clock only (core\game\coreframe.cpp CapFrame: a
    # timer to the period's end): on a world every frame is 1/60 s of game time already (fixeddt 60), so the cap is set off, not on
    # (9 Dec: base_pages ran 45517 frames in 813 s, 56 fps, under it; info_compare, which sets none, 318 fps)
    if ($Command -match '^\s*fpscap\s+[1-9]') { $Command = 'fpscap 0' }
    try { $global:FLWorldClient.Send($Command, $TimeoutMs) }
    catch {
        $x = $_.Exception; while ($x.InnerException) { $x = $x.InnerException }
        if ($x -is [TimeoutException]) { throw [TimeoutException]::new($x.Message) }
        throw "world ${global:FLWorldName}: $($x.Message)"
    }
}
# the subtitles' channel: as flsub.ps1's, its command followed by the engine's wake and no step while it waits for the answer
function Send-FLSUnlocked([string]$Command, [int]$TimeoutMs, [string]$name) {
    if ($global:FLWorldHeld) { Step-FLWorld 1 }   # (one frame a command, as Send-FLLocked)
    $mmf =[System.IO.MemoryMappedFiles.MemoryMappedFile]::OpenExisting($name)
    $v = $mmf.CreateViewAccessor()
    try {
        if ($v.ReadUInt32(0) -ne 0x42534C46) { throw "bad magic" }
        $bytes = [Text.Encoding]::UTF8.GetBytes($Command + [char]0)
        $v.WriteArray(20, $bytes, 0, [Math]::Min($bytes.Length, 1023))
        $seq = $v.ReadUInt32(12) + 1
        $v.Write(12, [uint32]$seq)
        $null = $global:FLWorldWake.Set()
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($v.ReadUInt32(16) -ne $seq) {
            if ($sw.ElapsedMilliseconds -gt $TimeoutMs) { throw [System.TimeoutException]::new("no answer to '$Command' within $TimeoutMs ms (world $global:FLWorldName)") }
            [Threading.Thread]::Sleep(1); $null = $global:FLWorldWake.Set()
        }
        $buf = New-Object byte[] 61440
        [void]$v.ReadArray(1044, $buf, 0, $buf.Length)
        $len = [Array]::IndexOf($buf, [byte]0); if ($len -lt 0) { $len = $buf.Length }
        [Text.Encoding]::UTF8.GetString($buf, 0, $len)
    } finally { $v.Dispose(); $mmf.Dispose() }
}

function Wait-FLFramesPassed([int]$Frames, [double]$MaxSec = 10) {
    if ($global:FLWorldHeld) { Step-FLWorld $Frames; $null = Step-FLPopups; return $true }
    $f0 = Get-FLFrame; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $MaxSec) {
        try { $f = Get-FLFrame } catch [System.TimeoutException] { continue }
        if ($f -lt $f0) { $f0 = $f }
        if ($f -ge $f0 + $Frames) { return $true }
        [Threading.Thread]::Sleep(5)
    }
    $false
}
# flctl.core.ps1's wait with its limit in game time: -TimeoutSec x 60 frames, a look every 3 frames (its 50 ms at 1x); a wall-clock limit
# would let a stepped world run minutes of game time past it (a ship left in the Badlands' nebula died so: the spike of 9 Dec)
function Wait-FLUntil([scriptblock]$Condition, [string]$What, [double]$TimeoutSec = 30) {
    $limit = [int][Math]::Ceiling($TimeoutSec * 60); $n = 0
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $silent = $null
    while ($true) {
        if ($global:FLDeadline -and (Get-Date) -gt $global:FLDeadline.at) { throw "OVER BUDGET ($($global:FLDeadline.why) $([int]$global:FLDeadline.sec) s) while waiting for $What" }
        $null = Step-FLPopups
        try { $r = & $Condition; $silent = $null } catch [System.TimeoutException] { $r = $null; $silent = $_.Exception.Message }
        if ($r) { return $r }
        if ($global:FLWorldHeld) { if ($n -ge $limit) { break }; Step-FLWorld 3; $n += 3 }
        else { if ($sw.Elapsed.TotalSeconds -ge $TimeoutSec) { break }; [Threading.Thread]::Sleep(50) }   # (inside a load: the world runs)
    }
    $state = if ($silent) { "game not answering ($silent)" } else { try { Get-FLStoryState } catch { 'game not answering' } }
    throw "$What not reached after $TimeoutSec s ($n world frames). Game state: $state"
}
function Wait-FLFrames([int]$Frames, [scriptblock]$Until, [double]$MaxSec = 5) {
    if (-not $global:FLWorldHeld) { throw 'world: Wait-FLFrames inside a load' }
    for ($n = 0; $n -lt $Frames; $n++) { if (& $Until) { return $true }; Step-FLWorld 1 }
    [bool](& $Until)
}
# a wall-clock wait is game time on the world: that many frames (at least one), real only while a load runs unheld
function Start-Sleep {
    [CmdletBinding(DefaultParameterSetName = 'Seconds')]
    param([Parameter(Position = 0, ParameterSetName = 'Seconds')][double]$Seconds,
          [Parameter(ParameterSetName = 'Milliseconds')][Alias('ms')][int]$Milliseconds,
          [Parameter(ParameterSetName = 'Duration')][timespan]$Duration)
    $ms = switch ($PSCmdlet.ParameterSetName) { 'Milliseconds' { [double]$Milliseconds } 'Duration' { $Duration.TotalMilliseconds } default { $Seconds * 1000 } }
    if ($global:FLWorldHeld) { Step-FLWorld ([Math]::Max(1, [int][Math]::Ceiling($ms * 60 / 1000))) } else { [Threading.Thread]::Sleep([int]$ms) }
}

# a load runs unheld (its own loop), the world held again after it, whatever the load did
if ("${function:Load-FLSave}" -and "${function:Load-FLSave}" -notmatch 'FLWorldLoadOrig') { $global:FLWorldLoadOrig = ${function:Load-FLSave} }
function Load-FLSave([string]$Save, [int]$TimeoutSec = 60, [switch]$Watch) {
    if (-not $global:FLWorldLoadOrig) { throw 'world: no Load-FLSave (flctl.saves.ps1 not loaded)' }
    for ($try = 0; ; $try++) {
        Set-FLWorldRun
        try { return (& $global:FLWorldLoadOrig -Save $Save -TimeoutSec $TimeoutSec -Watch:$Watch) }
        catch {
            # a save the net wrote after the world's start is not in the game's list (core\game\menu.cpp: "saves are read at game
            # start"): the world starts again as it runs now (its module lines and start values) and the load is tried once more
            if ($try -gt 0 -or "$_" -notmatch 'saves are read at game start') { throw }
            try { Set-FLWorldHold } catch { }
            $ini = [IO.File]::ReadAllText((Join-Path $global:FLWorldInstall 'EXE\FLvibed.ini'))
            $mods = @([regex]::Match($ini, '(?s)\[Modules\]\r?\n(.*?)(\r?\n\[|$)').Groups[1].Value -split '\r?\n' | Where-Object { $_.Trim() }) -join '|'
            Write-Host (Restart-FLWorld -Modules $mods -SetValues "$(if ($global:FLWorldStart) { $global:FLWorldStart.SetValues })" -Size $global:FLWorldWantSize -Why "$Save written after the world's start")
        } finally { if (-not $global:FLWorldHeld) { try { Set-FLWorldHold } catch { } } }
    }
}

# the net never ends the world: a stop or wait of the world's game does nothing; any other process as the cmdlets do
function Stop-Process {
    [CmdletBinding(DefaultParameterSetName = 'Input')]
    param([Parameter(ParameterSetName = 'Input', ValueFromPipeline, Position = 0)][object]$InputObject,
          [Parameter(ParameterSetName = 'Id')][int[]]$Id, [switch]$Force, [switch]$PassThru)
    process {
        $ps = if ($PSCmdlet.ParameterSetName -eq 'Id') { @($Id | ForEach-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue }) } else { @($InputObject) }
        foreach ($p in $ps) {
            if (-not $p) { continue }
            # (a stop before the net's first deploy is its clean start: the world it got is one already, at the menu or in the game a
            # previous net left, which the deploy's load replaces as before; a stop after a deploy of its own is a cold start asked)
            if ($p.Id -eq $global:FLWorldPid) {
                if ([int]$global:FLWorldDeploys -gt 0) { $global:FLWorldStopAsked = $true; Write-Host "world ${global:FLWorldName}: the net's stop of its game: the next deploy starts the world again (a cold start, as at 1x)" }
                continue
            }
            Microsoft.PowerShell.Management\Stop-Process -InputObject $p -Force:$Force -PassThru:$PassThru
        }
    }
}
function Wait-Process {
    [CmdletBinding()]
    param([Parameter(ValueFromPipeline, Position = 0)][object]$InputObject, [int]$Timeout = -1, [int[]]$Id)
    process {
        $ps = if ($Id) { @($Id | ForEach-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue }) } else { @($InputObject) }
        foreach ($p in $ps) {
            if (-not $p -or $p.Id -eq $global:FLWorldPid) { continue }
            if ($Timeout -ge 0) { Microsoft.PowerShell.Management\Wait-Process -InputObject $p -Timeout $Timeout } else { Microsoft.PowerShell.Management\Wait-Process -InputObject $p }
        }
    }
}

# the size the net sets is the one the next deploy must find on the world (the world's size is fixed at its start: `start <k> size=WxH`)
function Set-FLInstanceDisplay([string]$N, [string]$Mode = 'borderless', [string]$Size) {
    if ($Size) {
        if ($Size -notmatch '^\s*(\d{3,4})\s*[,x]\s*(\d{3,4})\s*$') { throw "Set-FLInstanceDisplay (world): -Size 'W, H' expected, got '$Size'" }
        $global:FLWorldWantSize = "$($Matches[1])x$($Matches[2])"
    }
    "world ${global:FLWorldName}: display $Mode $Size asked (set at the next deploy, with the game's own SetupScreen)"
}
function Save-FLShot { throw "frame not taken: world $global:FLWorldName draws nothing (render off)" }

# run folders under FLVIBED_WORLD_OUT (the lane's scratch), never the shared research\experience
if ("${function:New-FLRunDir}" -and "${function:New-FLRunDir}" -notmatch 'FLWorldRunDirOrig') { $global:FLWorldRunDirOrig = ${function:New-FLRunDir} }
function New-FLRunDir([Parameter(Mandatory)][string]$Parent, [string]$Format = 'yyyyMMdd_HHmmss', [string]$Suffix = '', [string]$Instance = $env:FLVIBED_INSTANCE, [datetime]$At = (Get-Date)) {
    if (-not $env:FLVIBED_WORLD_OUT) { throw 'world: no FLVIBED_WORLD_OUT (world_net.ps1 sets it)' }
    & $global:FLWorldRunDirOrig -Parent (Join-Path $env:FLVIBED_WORLD_OUT (Split-Path $Parent -Leaf)) -Format $Format -Suffix $Suffix -Instance $Instance -At $At
}

# deploy.ps1's start on a world (deploy.ps1 calls this first when FLVIBED_WORLD is set, and returns): see the header
function Invoke-FLWorldDeploy([hashtable]$Bound) {
    $why = @()
    foreach ($k in 'Impl', 'Fresh', 'Intro', 'NoTestSwitch', 'Shots') { if ($Bound.ContainsKey($k) -and $Bound[$k]) { $why += "-$k" } }
    foreach ($k in 'GameArgs', 'ShotsDir') { if ($Bound[$k]) { $why += "-$k" } }
    # the build: the one `world make` deployed (a dev world, `make <N> dev`, has the logic library beside the host)
    $devWorld = Test-Path -LiteralPath (Join-Path $global:FLWorldInstall 'EXE\FLvibedLogic.dll')
    if (-not $Bound['Release'] -and -not $devWorld) { $why += 'the dev build (the world runs the release build world make deployed)' }
    if ($Bound['Release'] -and $devWorld) { $why += 'the release build (the world runs the dev build world make dev deployed)' }
    if ($Bound['Instance'] -and "$($Bound['Instance'])" -cne $global:FLWorldName) { $why += "-Instance $($Bound['Instance']) (the world is $global:FLWorldName)" }
    # (a -NoStart deploy installs a build for a later start: on a world nothing is installed or started - hud_modules' last deploy puts the
    # instance back on the release build after its dev reload row, r1 9 Dec)
    if ($Bound['NoStart'] -and -not ($why | Where-Object { $_ -notmatch ' build \(the world runs' })) { return "world ${global:FLWorldName}: nothing started or installed (deploy -NoStart; the world holds its build)" }
    if ($why.Count) { throw "REFUSED (world): deploy.ps1 $($why -join ', '): not carried on a world" }
    # the build: the world's FLvibed.dll is this checkout's release build (a dev world: its dev build)
    $mine = Join-Path $script:FLWorldRoot "build\$(if ($devWorld) { 'dev' } else { 'release' })\FLvibed.dll"; $theirs = Join-Path $global:FLWorldInstall 'EXE\FLvibed.dll'
    if (-not (Test-Path -LiteralPath $mine) -or -not (Test-Path -LiteralPath $theirs) -or (Get-FileHash $mine).Hash -ne (Get-FileHash $theirs).Hash) { throw "REFUSED (world): the world runs another build than $mine (flbench world: stop, make, start)" }
    # the modules: deploy.ps1's [Modules] lines (its rules, written the same way) against the world's FLvibed.ini
    $mods = if ($Bound.ContainsKey('Modules')) { @($Bound['Modules']) } else { @('subtitles', 'controller') }
    $named = [ordered]@{}
    foreach ($m in ($mods -join ',' -split ',')) { $n, $val = $m -split '=', 2; $named[$n] = if ($null -eq $val) { 1 } else { [int]$val } }
    $want = @(@('subtitles', 'controller') | ForEach-Object { "$_ = $([int]($named[$_] -eq 1))" }) + @(@('hud', 'autopilot', 'speedrun', 'display', 'npc', 'movies') | Where-Object { $named.Contains($_) } | ForEach-Object { "$_ = $($named[$_])" })
    $ini = [IO.File]::ReadAllText((Join-Path $global:FLWorldInstall 'EXE\FLvibed.ini'))
    $have = @([regex]::Match($ini, '(?s)\[Modules\]\r?\n(.*?)(\r?\n\[|$)').Groups[1].Value -split '\r?\n' | Where-Object { $_.Trim() })
    # (the world is held, stepped and asked through the controller's debug channel, tools\bench\engine\engine_client.cs: a game without
    # the controller cannot be a world - f1, 9 Dec: no channel in 180 s)
    if ($want -notcontains 'controller = 1') { throw "REFUSED (world): the module set '$($want -join ', ')' has no controller: a world is driven through the controller's channel" }
    if ($Bound['NoStart']) { return "world ${global:FLWorldName}: nothing started (deploy -NoStart; the world holds the build)" }
    # a start the running world is not: the world starts again with what this start asks (another module set, other -Set start values or
    # none after some, deploy -Restart, the net's stop of its game, a size at the main menu) - a cold start, as the net's deploy at 1x
    $set = (@($Bound['Set']) | Where-Object { $_ }) -join ','
    $setNow = if ($global:FLWorldStart) { "$($global:FLWorldStart.SetValues)" } else { '' }
    $restart = @()
    if (($have -join '|') -ne ($want -join '|')) { $restart += "modules '$($want -join ', ')' (the world's: '$($have -join ', ')')" }
    if ($set -ne $setNow) { $restart += "start values '$set'" }
    if ($Bound['Restart']) { $restart += 'deploy -Restart' }
    if ($global:FLWorldStopAsked) { $restart += "the net's stop of its game" }
    $now = Get-FLWorldRender
    if (-not $Bound['Save'] -and $global:FLWorldWantSize -and $global:FLWorldWantSize -ne $now) { $restart += "the main menu at $global:FLWorldWantSize" }
    elseif (-not $Bound['Save'] -and (Get-FLMode) -ne 'menu') { $restart += 'the main menu (the world is in a game)' }
    if ($restart) {
        $r = Restart-FLWorld -Modules ($want -join '|') -SetValues $set -Size $global:FLWorldWantSize -Why ($restart -join '; ')
        Write-Host $r
    }
    $global:FLWorldDeploys = 1 + [int]$global:FLWorldDeploys
    $mode = Get-FLMode
    if (-not $Bound['Save'] -and $mode -ne 'menu') { throw "cannot judge (world): a start with no save wants the main menu, the world is in '$mode' (one size a fresh world: world_net.ps1 -Sizes)" }
    # the size the net set before this start (Set-FLInstanceDisplay), through the game's own SetupScreen (`engine size`, core\host\engine.cpp),
    # where a game at 1x is started anew at that size; a size the game does not take is refused
    $now = Get-FLWorldRender; $sized = ''
    # (not at the main menu: the front end laid out after a runtime size change is not a cold start's at that size - menu_pages on a
    # world resized 3840x2160 -> 1280x800, 9 Dec: the main menu's buttons 70 px left of the cold start's; a menu walk takes a world
    # started at its size, world.cpp `start <k> size=<w>x<h>`)
    if ($global:FLWorldWantSize -and $global:FLWorldWantSize -ne $now -and -not $Bound['Save']) { throw "REFUSED (world): a start at the main menu at $global:FLWorldWantSize on a world started at $now (start a world at that size: start <k> size=$global:FLWorldWantSize)" }
    if ($global:FLWorldWantSize -and $global:FLWorldWantSize -ne $now) {
        $wh = $global:FLWorldWantSize -split 'x'
        $r = "$($global:FLWorldClient.Send("engine size $($wh[0]) $($wh[1])"))"
        Step-FLWorld 10
        $got = Get-FLWorldRender
        if ($r -notmatch 'SetupScreen ok' -or $got -ne $global:FLWorldWantSize) { throw "REFUSED (world): the size $global:FLWorldWantSize not taken (engine size: $(($r -split "`n")[0]); render $got)" }
        $sized = ", sized $now -> $got"
    }
    if ($Bound['Save']) { $r = Load-FLSave $Bound['Save']; return "world ${global:FLWorldName}: $($Bound['Save']) loaded ($r), held$sized" }
    "world ${global:FLWorldName}: at the main menu, held$sized"
}
