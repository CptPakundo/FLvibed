# nogames.ps1 - the "no games" mode (22 Nov 2026, the maintainer: "What I meant from the start is for the bench to FIRST be fully
# built, and only THEN should game instances be run."). Dot-sourced by every tool that starts a game process (Freelancer.exe,
# FLServer.exe): while the environment's flag file ..\.flvibed\no_games.flag exists (beside the checkouts: main's and every
# lane's parent folder), each refuses before it does anything, with the maintainer's words from the flag. Removed only on the maintainer's word.
#
#   Get-FLNoGamesRefusal [-What <s>]   '' when games may start, else the refusal text (the flag's words in it)
#   Assert-FLGamesAllowed -What <s>    throws the refusal; the one call each start path makes (tools\test\deploy.ps1, the engine
#                                      units tools\bench\engine\e0_probe / e1_walk / e3_flight.ps1, tools\setup\round_trip.ps1,
#                                      tools\test\mptest\mptest.ps1 Start-FLMpServer, tools\bench\classic\prove_game.ps1,
#                                      tools\test\smoke.ps1;
#                                      tools\test\nets.ps1 refuses game nets up front)
#
# The scoped exception (the maintainer, 23 Nov 2026: "Yes, start proofs", to "May the bench start games now for its proof sets and the
# takeover?"). The flag STAYS; a line of it
#     EXCEPTION <purpose>[, <purpose>]: <the maintainer's word, quoted, with its date>
# lets exactly the named purposes start a game while it stands, through this one check (the hook, guard.js rule no-games, reads
# the same line by the same rule). The purposes are fixed here, never in the flag: the flag can only name one of them.
#   flbench-prove   `flbench prove <folder>`'s game half: the start runs under <checkout>\tools\bench\classic\prove_game.ps1
#                   (on this PowerShell call stack, or an ancestor process running it by -File) and that script's process was
#                   started by <checkout>\build\bench\flbench.exe (flbench prove itself; the script run by hand is refused)
#   route1_world    route 1's world (plan 3 R1-2; the maintainer, 5 Dec 2026, the card "may the bench run the game's own main program
#                   inside itself, no window, no sound, never 1x, many at once": "This is route 1: ..."): the start runs under
#                   <checkout>\tools\bench\engine\world.ps1, whose process <checkout>\build\bench\flbench.exe started (`flbench world`)
#   bench-takeover  the bench takeover script <checkout>\tools\bench\takeover.ps1 (named by the maintainer's word; not built yet)
#   smoke-test      the in-game tooling's smoke test <checkout>\tools\test\smoke.ps1 (the maintainer, 25 Nov 2026: "Allow one smoke
#                   test (Recommended)"; one game, one check; started by -File so its nets' child processes find it as their ancestor)
# A line without a quoted word and a date (e.g. 23 Nov 2026), or naming no known purpose, grants nothing. Every start the
# exception lets through is logged beside the flag (no_games_exceptions.log). Every other start is refused as before.
# An ancestor counts only when it is pwsh.exe / powershell.exe running the script as its own -File (Test-FLScriptHost: not
# "-Command ... -File <script>" text) and each process on the way up is older than its child (a reused process id breaks the
# chain). A line grants for as long as it stands: a one-time grant (the smoke test's) is used once and its EXCEPTION line is then
# removed from the flag (the maintainer's practice; the check cannot count uses).
#
# Fails closed: a flag that exists but cannot be read still refuses (with a fixed text); a process list that cannot be read
# grants no exception. FLVIBED_STATE_DIR adds a place for the flag, never removes the real one (Get-FLNoGamesFlagPaths).
# Tests only (tools\test\nogames_selftest.ps1): FLVIBED_NOGAMES_TEST = a flag path read INSTEAD of the real one, and the caller then never goes on: with that flag present it refuses as always (or, for a granted purpose, passes the
# check), without it or past a granted check Assert-FLGamesAllowed prints "NOGAMES ALLOWED (dry run...): <what>" and ends the
# process (exit 0) before anything is started. So the test switch can prove every path but can never start a game.
# The hook layer beside it: tools\ai\hooks\guard.js rule `no-games` (a command that would start a game).

function Get-FLNoGamesFlagPaths {
    # every place the flag counts in, the project's local state (CONTRIBUTING.md "Local state"): $env:FLVIBED_STATE_DIR's
    # no_games.flag when that is set, AND always <environment>\.flvibed\no_games.flag - this file is
    # <checkout>\tools\test\nogames.ps1, the checkout's parent the environment. Every folder above the checkout is asked (a lane
    # verify's fresh clone sits in <lane>\.lane\fresh_*: its environment is higher up); the first flag found counts, else the
    # environment's path (not there). FLVIBED_STATE_DIR adds a place and never removes the real one (a stray value cannot turn
    # the switch off); only the test switch FLVIBED_NOGAMES_TEST replaces them (Get-FLNoGamesRefusal), and it never starts a game
    $out = [Collections.Generic.List[string]]::new()
    if ($env:FLVIBED_STATE_DIR) { $out.Add((Join-Path $env:FLVIBED_STATE_DIR 'no_games.flag')) }
    $checkout = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
    $d = Split-Path $checkout -Parent
    $found = ''
    while ($d) {
        $f = Join-Path $d '.flvibed\no_games.flag'
        $there = $true
        try { $there = [IO.File]::Exists($f) -or [IO.Directory]::Exists($f) } catch { $there = $true }   # (cannot check = there)
        if ($there) { $found = $f; break }
        $d = Split-Path $d -Parent
    }
    $out.Add($(if ($found) { $found } else { Join-Path (Split-Path $checkout -Parent) '.flvibed\no_games.flag' }))
    , $out.ToArray()
}
# the flag that counts: the first place where it exists, else the last place asked (the environment's, not there)
function Get-FLNoGamesFlagPath {
    $all = Get-FLNoGamesFlagPaths
    foreach ($f in $all) { $on = $true; try { $on = [IO.File]::Exists($f) -or [IO.Directory]::Exists($f) } catch { }; if ($on) { return $f } }
    $all[-1]
}

# The purposes an exception line may name, and the script each start must run under (relative to the checkout); `parent`: the
# program that must have started that script's process ('' = none required)
$script:FLGamePurposes = [ordered]@{
    'flbench-prove'  = @{ script = 'tools\bench\classic\prove_game.ps1'; parent = 'build\bench\flbench.exe' }
    'route1_world'   = @{ script = 'tools\bench\engine\world.ps1'; parent = 'build\bench\flbench.exe' }
    'bench-takeover' = @{ script = 'tools\bench\takeover.ps1'; parent = '' }
    'smoke-test'     = @{ script = 'tools\test\smoke.ps1'; parent = '' }
}

# The purposes the flag's text grants: its EXCEPTION lines that carry a quoted word and a date, each name a known purpose
function Get-FLNoGamesExceptions([string]$Text) {
    $out = [Collections.Generic.List[string]]::new()
    foreach ($l in ($Text -split "\r?\n")) {
        if ($l -notmatch '^\s*EXCEPTION\s+([\w ,-]+?)\s*:\s*(.+)$') { continue }
        $names = $Matches[1]; $word = $Matches[2]
        if ($word -notmatch '"[^"]{3,}"' -or $word -notmatch '\b\d{1,2} (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)[a-z]* \d{4}\b') { continue }
        foreach ($n in ($names -split '\s*,\s*')) { $n = $n.Trim().ToLowerInvariant(); if ($script:FLGamePurposes.Contains($n) -and -not $out.Contains($n)) { $out.Add($n) } }
    }
    , $out.ToArray()
}

# Is this process PowerShell running <File> as its own script: pwsh.exe / powershell.exe, its command line's PowerShell options
# up to `-File <File>` (or <File> as the first bare argument, which PowerShell runs as -File)? Anything else before it - a
# -Command / -EncodedCommand (the rest is a command, so a later "-File <File>" is only text in it), an unknown option, another
# script - is not (fails closed). The tokens split as Windows splits a command line ("..." quoted, else at blanks).
function Test-FLScriptHost([string]$Name, [string]$CommandLine, [string]$File) {
    if (-not $CommandLine -or $Name -notin 'pwsh.exe', 'powershell.exe') { return $false }
    $tok = @([regex]::Matches($CommandLine, '"([^"]*)"|(\S+)') | ForEach-Object { if ($_.Groups[1].Success) { $_.Groups[1].Value } else { $_.Groups[2].Value } })
    $same = { param($t) try { [IO.Path]::GetFullPath($t) -ieq $File } catch { $false } }
    $valued = 'executionpolicy', 'workingdirectory', 'configurationname', 'outputformat', 'inputformat', 'windowstyle', 'settingsfile', 'custompipename', 'configurationfile'
    $switches = 'noprofile', 'nologo', 'noninteractive', 'noexit', 'sta', 'mta', 'interactive', 'login', 'noprofileloadtime'
    for ($i = 1; $i -lt $tok.Count; $i++) {
        $t = $tok[$i]
        if ($t -notmatch '^[-/]') { return (& $same $t) }   # (the first bare argument: the script PowerShell runs)
        $n = $t.TrimStart('-', '/').ToLowerInvariant()
        if (-not $n) { return $false }
        if ($n -eq 'f' -or ($n.Length -ge 2 -and 'file'.StartsWith($n))) { return ($i + 1 -lt $tok.Count -and (& $same $tok[$i + 1])) }
        if ($n -in 'ep', 'ex', 'wd' -or ($n.Length -ge 3 -and @($valued | Where-Object { $_.StartsWith($n) }).Count -eq 1)) { $i++; continue }
        if ($n -in 'nop', 'nol', 'noni' -or ($n.Length -ge 3 -and @($switches | Where-Object { $_.StartsWith($n) }).Count -ge 1)) { continue }
        return $false   # (-Command, -c, -EncodedCommand, -e, -ec, -CommandWithArgs or anything unknown)
    }
    $false
}

# The purpose this start runs under ('' = none), from the call stack and the process tree only (never from an argument)
function Get-FLGamePurpose {
    $checkout = [IO.Path]::GetFullPath((Split-Path (Split-Path $PSScriptRoot -Parent) -Parent)).TrimEnd('\')
    $procs = $null
    foreach ($name in $script:FLGamePurposes.Keys) {
        $p = $script:FLGamePurposes[$name]
        $file = Join-Path $checkout $p.script
        $holder = 0
        if (@(Get-PSCallStack | Where-Object { $_.ScriptName -and [IO.Path]::GetFullPath($_.ScriptName) -ieq $file }).Count) { $holder = $PID }
        if (-not $holder -or $p.parent) {
            if ($null -eq $procs) {
                try { $procs = @{}; foreach ($x in Get-CimInstance Win32_Process -ErrorAction Stop) { $procs[[int]$x.ProcessId] = $x } }
                catch { return '' }   # (no process list: no exception)
            }
        }
        if (-not $holder) {   # an ancestor process running the script by -File (the purpose's child walks)
            $id = $PID
            for ($k = 0; $k -lt 16 -and $procs.ContainsKey($id); $k++) {
                $x = $procs[$id]
                if (Test-FLScriptHost $x.Name $x.CommandLine $file) { $holder = $id; break }
                $up = [int]$x.ParentProcessId
                if ($up -eq $id -or $up -le 0 -or -not $procs.ContainsKey($up)) { break }
                # a parent id that a newer process took over (the real parent ended, its id reused) ends the walk
                if (-not $procs[$up].CreationDate -or -not $x.CreationDate -or $procs[$up].CreationDate -gt $x.CreationDate) { break }
                $id = $up
            }
        }
        if (-not $holder) { continue }
        if ($p.parent) {
            $h = $procs[$holder]
            $par = if ($h) { $procs[[int]$h.ParentProcessId] } else { $null }
            $want = Join-Path $checkout $p.parent
            # the parent must still run and be the checkout's own program, started before the holder (a reused id is not it)
            if (-not $par -or -not $par.ExecutablePath -or [IO.Path]::GetFullPath($par.ExecutablePath) -ine $want -or $par.CreationDate -gt $h.CreationDate) { continue }
        }
        return $name
    }
    ''
}

function Get-FLNoGamesRefusal([string]$What = 'a game start') {
    $flag = if ($env:FLVIBED_NOGAMES_TEST) { $env:FLVIBED_NOGAMES_TEST } else { Get-FLNoGamesFlagPath }
    $on = $true
    try { $on = [IO.File]::Exists($flag) -or [IO.Directory]::Exists($flag) } catch { $on = $true }   # (unreadable = on)
    if (-not $on) { return '' }
    $text = ''
    try { $text = [IO.File]::ReadAllText($flag) } catch { }
    $granted = Get-FLNoGamesExceptions $text
    if ($granted.Count) {
        $purpose = Get-FLGamePurpose
        if ($purpose -and $granted -contains $purpose) {
            $script:FLGameException = $purpose
            try { Add-Content -LiteralPath (Join-Path (Split-Path $flag -Parent) 'no_games_exceptions.log') ("{0:yyyy-MM-dd HH:mm:ss} {1} pid {2}: {3}" -f (Get-Date), $purpose, $PID, $What) } catch { }
            return ''
        }
    }
    $words = ($text -replace '\s+', ' ').Trim()
    if (-not $words) { $words = 'NO GAME INSTANCES until the bench is fully built (the maintainer, 22 Nov 2026).' }
    $exc = if ($granted.Count) { " (The flag's exception admits only: $($granted -join ', '), each through its own script; this start is none of them.)" } else { '' }
    "REFUSED (no-games mode): $What would start a game instance, and $flag exists. $words$exc " +
        "Game-free work goes on (unit tests, the bench, nets.ps1 -GameFreeOnly, lane.ps1 verify). No brief, agent or override grants a game; only the maintainer removes the flag or words its exception."
}

function Assert-FLGamesAllowed([Parameter(Mandatory)][string]$What) {
    $script:FLGameException = ''
    $why = Get-FLNoGamesRefusal $What
    if ($why) { throw $why }
    if ($env:FLVIBED_NOGAMES_TEST) {   # the selftest's dry run: the check passed, nothing is started
        $how = if ($script:FLGameException) { "dry run, exception $($script:FLGameException)" } else { 'dry run' }
        [Console]::Out.WriteLine("NOGAMES ALLOWED ($how): $What")   # (straight to stdout: the pipeline is not flushed by Exit)
        [Console]::Out.Flush()
        [Environment]::Exit(0)
    }
}
