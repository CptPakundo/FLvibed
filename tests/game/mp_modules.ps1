# The server's rule reaches the Autopilot without the Controller (core\host\chatlines.*, core\game\mprules.*): a local server (tools\test\mptest), the plugin's word in
# EXE\config\flvibed.json, a client with `subtitles = 1, controller = 0, autopilot = 1`, driven through the verb `core` since its controller's channel does not
# exist. Rows: `travel` and `off` alone, `travel` with the controller, for the same answers. Judged: `mp` reads the server's word; a combat start is refused on
# travel, every start on off; a travel-class start flies on travel. Instance 21 (never the maintainer's copies). SAVE\mptest and the settings files are
# put back byte for byte at the end (judged: "files ... as before: yes").
# Usage (PowerShell tool): tests\game\mp_modules.ps1 [-Row alone-travel,alone-off,pad-travel] [-Instance 21]    build\release. Exit 1 on a failure.
param([string[]]$Row = @('alone-travel', 'alone-off', 'pad-travel'), [string]$Instance = 21)
if ("$Instance" -eq '6') { throw 'never instance 6 (its SAVE\mptest is the server test character, never reset)' }
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
. (Join-Path $root 'tools\test\mptest\mptest.ps1')
$deploy = Join-Path $root 'tools\test\deploy.ps1'
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }
$padSend = ${function:Send-FL}
$script:alone = $false
# mptest.ps1 drives the client through Send-FL: with the controller off the same verbs go through `core` on the subtitles' channel
function Send-FL([string]$Command, [int]$TimeoutMs = 5000) {
    if (-not $script:alone) { return & $padSend $Command $TimeoutMs }
    if ($Command -eq 'state') { $m = "$(Send-FLS 'mode' $TimeoutMs)"; return "mode=$m" + $(if ($m -match 'space|docked') { ' base=0x1 iobj=0x1' }) } # (`state` is the pad's verb)
    Send-FLS "core $Command" $TimeoutMs
}
function Stop-Client { Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue; Get-FLGameProcess | Wait-Process -Timeout 20 -ErrorAction SilentlyContinue }

$config = Join-Path (Get-FLMpExeDir) 'config\flvibed.json'
# what the run changes is put back byte for byte after the server has stopped (tools\test\mptest\mptest.ps1 Save-FLMpFiles: SAVE\mptest - FLServer.cfg,
# the account's .fl -, every settings *.ini - dacom.ini's SavePath and library line, which Initialize-FLMpInstance writes -, flvibed.json)
$kept = Save-FLMpFiles
try {
    foreach ($r in $Row) {
        "--- $r"
        $script:alone = $r -like 'alone*'
        $word = ($r -split '-')[1]
        Set-Content -LiteralPath $config -Value "{ `"autopilot`": `"$word`" }" -NoNewline
        Stop-FLMpServer | Out-Null
        Start-FLMpServer | Select-Object -Last 1
        Initialize-FLMpInstance | Out-Null
        $mods = if ($script:alone) { 'subtitles,autopilot=1' } else { 'subtitles,controller' }
        & $deploy -Background -NoBuild -Release -Instance $Instance -Modules $mods | Select-Object -Last 1
        Connect-FLMpServer | Select-Object -Last 1
        $until = (Get-Date).AddSeconds(20)
        do { Start-Sleep -Milliseconds 500; $mp = "$(if ($script:alone) { Send-FLS 'mp' } else { Send-FL 'mp' })" } while ($mp -notmatch 'the server says' -and (Get-Date) -lt $until)
        Check ($mp -match "multiplayer=1 autopilot: the server says $word") "the word: $(($mp -split "`n")[0])"
        $ap = { param($c) if ($script:alone) { Send-FLS "ap $c" } else { Send-FL "ap $c" } }
        $log = Join-Path (Get-FLInstallDir) $(if ($script:alone) { 'EXE\FLSubtitles.log' } else { 'EXE\FLController.log' })
        $null = & $ap 'start combat'
        Start-Sleep -Milliseconds 500
        $refused = @(Get-Content $log | Where-Object { $_ -match 'autopilot: refused combat' })
        Check ($refused.Count -ge 1) "a combat start is refused: $(($refused | Select-Object -Last 1) -replace '^.*autopilot: ', '')"
        $null = & $ap 'start hold'
        Start-Sleep -Milliseconds 500
        $held = @(Get-Content $log | Where-Object { $_ -match 'autopilot: refused hold' })
        if ($word -eq 'off') { Check ($held.Count -ge 1) 'every start is refused' } else { Check ($held.Count -eq 0) 'a travel start is not refused by the rule' }
        Stop-Client
    }
} finally {
    Stop-Client
    Stop-FLMpServer | Out-Null
    $back = @(Restore-FLMpFiles $kept)
    $back | Select-Object -SkipLast 1 | ForEach-Object { "  $_" }
    Check ($back[-1] -match 'as before: yes$') $back[-1]
}
if ($bad.Count) { "FAILED: $($bad -join '; ')"; exit 1 }
'the server''s rule with the controller off: PASS'
