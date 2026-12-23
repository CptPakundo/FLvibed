# One way to start any test, the cheapest probe included (user, 20 Oct 2026: logging in every test): the game in the
# background on a fixture, the event log, and at the end one run folder research\experience\runs\<session>_<name>\ with
# the test's own notes, the full event stream and a manifest naming the session's archived logs (EXE\logs\<session>_*.log)
# and, with -Shots, the sampler's frames. Screenshot sampling is opt-in (maintainer, 4 Dec 2026: "I don't mind screenshots
# and videos being recorded IF THEY'RE NEEDED, I only mind a huge bloat of them being kept when they're not needed.");
# -Shots passes deploy.ps1 -Shots and checks the sampler (a test without frames stops at once).
# Optional benchmark rows (tools\test\flbenchhist.ps1).
# Usage (dot-source in the PowerShell tool):
#   . tools\test\fltest.ps1
#   $t = Start-FLTest repair-probe -Save SaveC707.fl [-NoBuild] [-Shots]
#   Write-FLTest $t "note"                 # timestamped line in the run's notes.txt (and the console)
#   Stop-FLTest $t [-KeepGame]             # saves events + manifest, closes the game (the standing rule)
$script:FLTestRoot = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
. (Join-Path $script:FLTestRoot 'tools\test\harness\flctl.ps1')
. (Join-Path $script:FLTestRoot 'tools\test\harness\flsub.ps1')
. (Join-Path $script:FLTestRoot 'tools\test\flbenchhist.ps1')

function Get-FLSession {
    $f = Join-Path (Get-FLInstallDir) 'EXE\logs\current-session.txt'
    if (Test-Path $f) { (Get-Content $f -TotalCount 1).Trim() }
}

# The sampler of this session writes frames into shots\<session>: wait (state, not a fixed delay) for its first one.
# -Dir: the folder deploy.ps1 reported ("screenshot sampler on: <dir>": a lane's scratch\shots or main's research\experience\shots).
function Assert-FLShots([string]$Session, [int]$TimeoutSec = 30, [string]$Dir = '') {
    $dir = if ($Dir) { $Dir } else { Join-Path $script:FLTestRoot "research\experience\shots\$Session" }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $TimeoutSec) {
        if (Test-Path $dir) { if (Get-ChildItem $dir -Filter '*.jpg' -ErrorAction SilentlyContinue | Select-Object -First 1) { return $dir } }
        if (-not @(Get-CimInstance Win32_Process -Filter "Name='pwsh.exe'" | Where-Object { $_.CommandLine -match 'flshots\.ps1' }).Count) {
            throw "screenshot sampler is not running (session $Session)"
        }
        Start-Sleep -Milliseconds 250
    }
    throw "no screenshot frame within $TimeoutSec s ($dir)"
}

function Start-FLTest([Parameter(Mandatory)][string]$Name, [string]$Save, [switch]$NoBuild, [switch]$Release, [switch]$Shots) {
    $a = @{ Background = $true; Restart = $true }
    if ($Shots) { $a.Shots = $true }
    if ($Save) { $a.Save = $Save }
    if ($NoBuild) { $a.NoBuild = $true }
    if ($Release) { $a.Release = $true }
    $deployOut = & (Join-Path $script:FLTestRoot 'tools\test\deploy.ps1') @a 2>&1
    $session = Get-FLSession
    $run = Join-Path $script:FLTestRoot "research\experience\runs\${session}_$Name"
    $null = New-Item -ItemType Directory -Force $run
    $t = [pscustomobject]@{ Name = $Name; Session = $session; Run = $run; Save = $Save; Start = Get-Date
                            Commit = Get-FLBenchCommit; Shots = $null; EventSeq = 0 }
    $deployOut | ForEach-Object { "$_" } | Set-Content (Join-Path $run 'deploy.txt')
    if ($Shots) {
        $on = @($deployOut | ForEach-Object { "$_" } | Where-Object { $_ -match '^screenshot sampler on: (.+)$' })
        $t.Shots = Assert-FLShots $session -Dir $(if ($on.Count) { ($on[-1] -replace '^screenshot sampler on: ', '').Trim() } else { '' })
    }
    $t.EventSeq = Start-FLEventLog
    Write-FLTest $t "start $Name save=$Save commit=$($t.Commit) mode=$(Get-FLMode)"
    $t
}

function Write-FLTest($T, [string]$Line) {
    $l = "{0:HH:mm:ss} {1}" -f (Get-Date), $Line
    Add-Content (Join-Path $T.Run 'notes.txt') $l
    Write-Host $l
}

function Stop-FLTest($T, [switch]$KeepGame) {
    try { Get-FLEventLog $T.EventSeq | ForEach-Object { "$_" } | Set-Content (Join-Path $T.Run 'events.txt') }
    catch { Write-FLTest $T "events not read: $_" }
    $logs = Join-Path (Get-FLInstallDir) 'EXE'
    @("name     $($T.Name)", "session  $($T.Session)", "commit   $($T.Commit)", "save     $($T.Save)",
      "start    $($T.Start.ToString('s'))", "end      $((Get-Date).ToString('s'))",
      "shots    $($T.Shots)",
      "log      $logs\FLController.log (archived as EXE\logs\$($T.Session)_FLController.log at the next start)") |
        Set-Content (Join-Path $T.Run 'manifest.txt')
    if (-not $KeepGame) { Get-FLGameProcess | Stop-Process -Force }
    $T.Run
}
