# nets.ps1 - run a lane's test nets one after another in ONE command, waiting for a game slot INSIDE the script.
# Why (the maintainer, 13 Nov 2026: less time and fewer tokens): an agent that polls for a free game slot or for a running
# test re-reads its whole context at every poll. Start this once in the background and wait for its one notification.
#   pwsh -File <FLvibed>\tools\test\nets.ps1 -Lane <lane folder> -Run "tests\game\nn_pages.ps1 -Instance 11 ;; tests\game\base_pages.ps1 -Mode check -Instance 11 -Pages repair,prices"
# A slot = one of four lock files held for the whole run; games of lanes that hold no slot (started the old way) count too.
# The lock files live in the repository's shared git folder (<FLvibed>\.git\flvibed_slots), which every lane (a git worktree) shares,
# so a script run from any lane sees the same slots. Moved here from the audit's tools on 14 Nov 2026; its test: nets_selftest.ps1.
# Output: <Lane>\scratch\nets_<stamp>.log (the main checkout: ..\.flvibed\logs\nets_<stamp>.log) (start / end / exit code / the last lines of each net) and <log>.full (everything).
# Exit: 0 = every net ran and exited 0; 1 = a net exited non-zero or its script is missing (the log says which).
# -SlotDir, -PollSec and -NoLooseCheck exist for nets_selftest.ps1 (a test must not wait on the machine's real games).
# Parallel groups (unit 152A, 17 Nov 2026): -Groups "net ;; net || net" -Instances 9,11,12 runs each group (nets joined by ' ;; ', groups
# by ' || ') as its own nets.ps1 process on its own instance, one slot each; {I} in a net's command is that group's instance. Logs
# <log>_g1.log ..; (a net's own arguments must not contain ' || ' or ' ;; ': they split groups / nets; instance 11 is lane lanetools' reservation:
# read ..\.flvibed\lanes.json before choosing -Instances); the exit is 1 when any group's is. Checks first that no game of those instances runs.
# By reach: -Changed [-Base <ref>] [-Instances 9,11,12 | -Instance n] picks the nets a diff can reach from nets_reach.psd1 (an unmapped path = the full
# gate; documents only = nothing to run) and runs them as groups; -Files a,b names the paths instead of git; -Plan prints the plan and stops.
# The reach map is the LANE's tools\test\nets_reach.psd1 (its own rules, not those of the checkout this script was started from); -ReachFile names another.
# A lane whose map differs from the base's: each path takes both maps' nets, unmapped in either = the full gate (a lane never narrows its own reach);
# a path the base does not have (a file the lane adds) is unmapped only when the lane's map does not hold it (the base's nets still join).
# Preflight (unit P1, audit 292_, 21 Nov 2026): before any slot or game, in seconds, a run that could not count is refused (STOP, the one
# command that fixes it, exit 1; -Plan runs it too). Refused: (1) an uncommitted change a net reads (a path whose reach is not "no net");
# (2) a script with no line in the map's Builds table (each script nets.ps1 runs declares the prebuilt build it starts from, or 'none';
# audit 295_), and a declared build (release / dev / bench) missing, "+dirty", built outside buildlock.ps1, or built from a commit whose
# build inputs differ from HEAD's;
# (3) a baseline check (a script that assigns $BaselineSha256) whose shared baseline (main's research\experience\<net>\baseline.txt) has
# another hash: "sync the lane first" when main re-recorded it after the branch point; "-Baseline <file>" when this checkout's script
# records a new one itself; otherwise "changed" (no script records it).
# -AllowDirty runs past (1), a dirty / stale / unstamped build and a script outside tests\game\ with no Builds line (a scratch or capture
# script) for an author's own iteration, logged as "does NOT count"; a missing build, an undeclared tests\game\ script or a baseline stays refused.
# The gate pool (unit P2, audit 292_ / 297_, 21 Nov 2026): nets with {I} and NO -Instance / -Instances borrow a pool instance each
# (tools\test\gatepool.ps1: 41-44, leased with the game slot under the slot mutex, put back byte for byte after the run; a restore that
# does not check out takes the instance out of the pool); -Changed then runs every map group on its own pool instance at once and
# the game-free nets (no {I}: the unit builds, /analyze, the bench) as more groups that take NO slot and start at minute 0: side by
# side, up to -GameFreeWidth groups (22 Nov 2026, audit 333_ W1: in a row they took ~10.5 min, unit_asan alone 7; their builds have
# their own folders and locks, tools\build\buildlock.ps1). 0 (the default) = by the machine: one group per 4 of the cores left, at most
# half of all the cores (other sessions share the PC); 1 = one group, in a row, as before.
# -Instance / -Instances keep the old way (the tail groups in turn on the last instance). -Pool 91,92 / -PoolRoot <a fake Install>
# are for nets_selftest.ps1. Each failed net is named at the end as "FAILED NET: <its command, {I} unreplaced>" (lane.ps1 train reads it).
# Lean checks (the owner, 27 Nov 2026): -Changed -Verify then leaves out the nets the map beside this script names in NotPerChange
# (unit_tests: run once by lane.ps1 verify; unit_asan, unit_ubsan, analyze: the release steps), each named in the log.
# Verify narrow (unit P3): -Changed -Verify takes each matched rule's Verify list (its subject nets; a rule without one: its Nets)
# instead of its Nets, and the map's VerifySwap nets in place of the ones they name (base_4k -> base_hd: the pages at 1280x800 only);
# an unmapped path is a STOP (exit 1: write its map line; the interim merge rule of 22 Nov 2026, tools\test\README.md section 3).
# The author runs that once at the end; the wide set (-Changed alone) runs only for the bench takeover (lane.ps1 train -Wide). AddsOnly (unit P4): a rule with AddsOnly = '<regex>' reaches only its AddsNets when the path's diff
# removes no line and every added line matches the regex (core\flexe.h's new symbols, build.cmd's comments); -Files = its Nets.
# AddsTable = '<macro>' (the verifier of 297_): besides, the header's parsed X table must keep every old entry unchanged (a line inserted
# inside an existing multi-line signature changes that symbol) and everything outside the entries the same.
# The alone retry (unit P5, audit 292_ / 297_): at the end of a run, each net that failed runs ONCE more, alone (after every group of
# the run ended; the retries together wait up to -AloneWaitSec for a machine with no other game, then take a slot as usual; the
# default 0 retries at once, in parallel with other lanes' games: the maintainer's choice, 27 Nov 2026; a net with no game retries
# with no slot). Passed
# alone = "FLAKE NET: <command>" (never a pass: the log, the summary and research\experience\nets_flakes\flakes.tsv keep it; a second
# flake of the same command within 7 days is "FLAKY AGAIN", a fail to investigate: exit 1, no FAILED NET line); failed again =
# "FAILED NET: <command>". -NoRetry: none. The groups' own processes (-Child) never retry.
# The wide pass on record (the verifier of 297_, check 1): a -Changed run (not -Files) that passes with its preflight ok (no override)
# writes <Lane>\.lane\nets\<commit>_<time>.json (the commit, the base, wide / verify, the nets, the flakes); lane.ps1 merge reads
# it. -Reach prints the diff's wide and verify sets as "REACH WIDE: ..." / "REACH VERIFY: ..." and stops (no preflight; lane.ps1 merge).
# -Changed -Verify -GameFreeOnly (audit 333_ W2, 22 Nov 2026), also -BenchOnly: the subject nets without the game nets; its record names
# only the nets that ran. Since 3 Dec 2026 it is THE merge run (the maintainer: "Build + bench, nets batched"): lane.ps1 merge needs
# the verify marker and this record; the subject nets it leaves out (any net not recorded) are owed (..\.flvibed\nets_owed.tsv, lane.ps1 Get-OwedRule).
# -Owed (3 Dec 2026; owed bench AND game nets since 4 Dec; before any release or on the maintainer's word): -Lane <the main checkout>, on
# main; runs every net the ledger owes for commits on main's tip as the map's groups (the gate pool, or -Instance), with the alone
# retry; each net that PASSED leaves the ledger (its rows into nets_owed_done.tsv beside it); a FLAKE stays owed; a real failure
# prints "OWED, FAILED: <net> ... BISECT the first owed range <base>..<tip>" (the base before the oldest merge that owes it). -Plan
# prints the batch. Nothing is cleared for an -AllowDirty run, a STOP no net's verdict holds, or a main that moved during the run through a code change (a move by non-code commits only - Test-NonCodeRange, "docs don't void", 4 Dec 2026 - still clears). For a tip a waiver stands for as shipped-equal (lane.ps1 Test-ShippedEqual): its game nets are the waiver's short check.
param([Parameter(Mandatory)][string]$Lane, [string]$Run, [string]$Out, [int]$MaxGames = 5, [int]$Tail = 8, [Alias('BenchOnly')][switch]$GameFreeOnly,
      [string]$SlotDir, [int]$PollSec = 20, [switch]$NoLooseCheck,
      [string]$Groups, [string]$Instances, [int]$Instance, [switch]$Changed, [string]$Base, [string]$Files, [switch]$Plan, [string]$ReachFile,
      [switch]$AllowDirty, [switch]$Verify, [string]$Pool, [string]$PoolRoot, [switch]$GameFree,
      [switch]$Reach, [switch]$NoRetry, [int]$AloneWaitSec = 0, [switch]$Child, [string]$FlakeLog, [switch]$Alone, [int]$GameFreeWidth = 0,
      [switch]$Owed)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'gatepool.ps1')
if ($Owed -and ($Run -or $Groups -or $Changed)) { throw '-Owed takes no -Run, -Groups or -Changed: it runs the owed nets of the ledger' }
if (-not ($Run -or $Groups -or $Changed -or $Owed)) { throw 'give -Run, -Groups, -Changed or -Owed' }
$script:slotDirGiven = $PSBoundParameters.ContainsKey('SlotDir')
if (-not $SlotDir) {
    $common = & git -C $PSScriptRoot rev-parse --path-format=absolute --git-common-dir 2>$null
    $SlotDir = if ($LASTEXITCODE -eq 0 -and $common) { Join-Path $common 'flvibed_slots' } else { Join-Path ([IO.Path]::GetTempPath()) 'flvibed_slots' }
}
$slotDir = $SlotDir; New-Item -ItemType Directory -Force $slotDir | Out-Null
$Lane = (Resolve-Path -LiteralPath $Lane).Path.TrimEnd('\')
# (a lane's own scratch\; the main checkout (its .git a folder, a lane's a file) has none: the local state's logs\, CONTRIBUTING.md "Local state")
if (-not $Out) {
    $outDir = if (Test-Path -LiteralPath (Join-Path $Lane '.git') -PathType Container) { Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $Lane -Parent) '.flvibed' }) 'logs' } else { Join-Path $Lane 'scratch' }
    $Out = Join-Path $outDir ("nets_{0}.log" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
}
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null
function Say($s) { $line = "[{0}] {1}" -f (Get-Date -Format 'HH:mm:ss'), $s; Add-Content -LiteralPath $Out -Value $line; Write-Output $line }
# The no-games mode (tools\test\nogames.ps1; the maintainer, 22 Nov 2026): while ..\.flvibed\no_games.flag exists a plan holding a game net
# (one that takes a game instance: {I} or -Instance) stops here, before the preflight, a slot or a pool instance; the game-free
# nets run as always (-GameFreeOnly leaves the game nets out; a -Plan / -Reach only prints). deploy.ps1 refuses again below it.
. (Join-Path $PSScriptRoot 'nogames.ps1')
function Stop-ForNoGames([string[]]$cmdList) {
    if ($Plan -or $Reach) { return }
    $games = @($cmdList | Where-Object { $_ -match '\{I\}|(^|\s)-Instances?\b' })
    if (-not $games.Count) { return }
    $why = Get-FLNoGamesRefusal "tools\test\nets.ps1 (game net(s): $(($games | Select-Object -First 3) -join ' | '))"
    if ($why) { Say "STOP (no-games mode): $why"; Say '      fix: tools\test\nets.ps1 -Lane <lane> -Changed -Verify -GameFreeOnly (the game-free subject nets), or the unit tests'; exit 1 }
    # (under the test switch FLVIBED_NOGAMES_TEST with no flag the run goes on: nets.ps1 starts no game itself, and every start
    # path below it ends at its own check in the same switch's dry run - nets_selftest.ps1's stand-in nets run so)
    # (no "start" in the line: run logs are read for START, case-blind - nets_selftest's lease and pool cases)
    if ($env:FLVIBED_NOGAMES_TEST) { Say "NOGAMES ALLOWED (test switch, no flag): the game nets go on; each launcher ends at its own check" }
}
# the main checkout of the lane's repository (its shared git folder's parent) and the lane registry beside it
$commonDir = "$(& git -C $Lane rev-parse --path-format=absolute --git-common-dir 2>$null)".Trim()
$mainRoot = if ($commonDir) { Split-Path ([IO.Path]::GetFullPath($commonDir)) -Parent } else { $Lane }
$registryFile = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $mainRoot -Parent) '.flvibed' }) 'lanes.json'   # (CONTRIBUTING.md "Local state")
if (-not $FlakeLog) { $FlakeLog = if ($PoolRoot) { Join-Path $PoolRoot 'nets_flakes.tsv' } else { Join-Path $mainRoot 'research\experience\nets_flakes\flakes.tsv' } }
# -Pool (nets_selftest / train_selftest): never the maintainer's instances, never a lane's, and other numbers than 41-44 only with -PoolRoot
if ($Pool) {
    $why = try { Get-FLGatePoolListRefusal @($Pool -split '[,\s]+' | Where-Object { $_ }) $registryFile ([bool]$PoolRoot) } catch { "$($_.Exception.Message)" }
    if ($why) { Say "STOP: $why; no net ran"; exit 1 }
}
# the lane's own map (21 Nov 2026, audit 281_: a lane run with main's nets.ps1 read main's rules, not the lane's)
$reachPath = if ($ReachFile) { $ReachFile } elseif (Test-Path -LiteralPath (Join-Path $Lane 'tools\test\nets_reach.psd1')) { Join-Path $Lane 'tools\test\nets_reach.psd1' } else { Join-Path $PSScriptRoot 'nets_reach.psd1' }
$map = $null; $mapError = ''
try { $map = Import-PowerShellDataFile $reachPath } catch { $mapError = "$($_.Exception.Message)" }
# ---------------------------------------------------------------- -Owed: the batch of the owed nets (bench and game) (see the header)
# the ledger lane.ps1 merge / train write (lane.ps1 Get-OwedLedger, Add-OwedLine: time, lane, commit, base, net) and its lock (the same
# name as lane.ps1 Get-OwedLock: a merge appending during the batch is never lost)
$script:owedFile = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $mainRoot -Parent) '.flvibed' }) 'nets_owed.tsv'
$script:owedRows = @(); $script:owedNets = @(); $script:owedNoCmd = @()
function Get-OwedLock([string]$File) {
    $h = [BitConverter]::ToString([Security.Cryptography.SHA1]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes(([IO.Path]::GetFullPath($File)).ToLowerInvariant()))).Replace('-', '').Substring(0, 16)
    $m = [Threading.Mutex]::new($false, "Local\FLvibed_nets_owed_$h")
    try { if (-not $m.WaitOne(60000)) { throw "the owed ledger's lock was not free in 60 s" } } catch [Threading.AbandonedMutexException] { }
    $m
}
# the ledger's rows (the header out) -> objects; Line = the row as written (the clear removes exactly those)
function Read-OwedRows([string[]]$Lines) {
    foreach ($l in @($Lines | Where-Object { $_ -and $_ -notlike "time`t*" })) {
        $f = $l -split "`t"
        if ($f.Count -ge 5) { [pscustomobject]@{ Time = $f[0]; Lane = $f[1]; Commit = $f[2]; Base = $f[3]; Net = $f[4]; Line = $l } }
        else { [pscustomobject]@{ Time = ''; Lane = ''; Commit = ''; Base = ''; Net = ''; Line = $l } }   # (unreadable: kept, reported)
    }
}
# a failed or flaked command back to its map net name ({I} unreplaced in pool mode, a number with -Instance)
function Get-NetOfCommand([string]$Cmd) {
    @($map.Nets.Keys | Where-Object { $c = "$($map.Nets[$_])"; $Cmd -ceq $c -or $Cmd -cmatch ('^' + ([regex]::Escape($c) -replace '\\\{I}', '\d+') + '$') }) | Select-Object -First 1
}
if ($Owed -and -not $Child) {
    if (-not $map) { Say "STOP: the reach map $reachPath does not load ($mapError)"; exit 1 }
    # main's tip only (the maintainer, 3 Dec 2026: "game nets run on main in batches"): the main checkout, on main
    $br = "$(& git -C $Lane symbolic-ref --quiet HEAD 2>$null)".Trim()
    if (-not (Test-Path -LiteralPath (Join-Path $Lane '.git') -PathType Container) -or $br -ne 'refs/heads/main') { Say "STOP: -Owed runs on main's tip: give -Lane the main checkout ($mainRoot), on main (here: $(if ($br) { $br } else { 'no branch' }))"; exit 1 }
    $headNow = "$(& git -C $Lane rev-parse HEAD 2>$null)".Trim()
    $lines = @(if ([IO.File]::Exists($script:owedFile)) { $m0 = Get-OwedLock $script:owedFile; try { [IO.File]::ReadAllLines($script:owedFile) } finally { $m0.ReleaseMutex(); $m0.Dispose() } })
    $rows = @(Read-OwedRows $lines)
    $anc = @{}
    foreach ($c in @($rows | Where-Object { $_.Commit -match '^[0-9a-f]{40}$' } | ForEach-Object Commit | Select-Object -Unique)) { $null = & git -C $Lane merge-base --is-ancestor $c $headNow 2>$null; $anc[$c] = ($LASTEXITCODE -eq 0) }
    $bad = @($rows | Where-Object { -not $_.Net -or -not $anc[$_.Commit] })
    foreach ($r in $bad) { Say "OWED, NOT RUN: $(if ($r.Net) { "$($r.Net) of lane $($r.Lane) $($r.Commit.Substring(0, [Math]::Min(8, $r.Commit.Length))): its commit is not on main's tip $($headNow.Substring(0, 8)) (a merge that failed, or main moved back): it stays in the ledger" } else { "an unreadable ledger row '$($r.Line)': it stays" })" }
    $script:owedRows = @($rows | Where-Object { $_.Net -and $anc[$_.Commit] })
    $script:owedNets = @($script:owedRows | ForEach-Object Net | Select-Object -Unique)
    # (a net the map no longer runs - retired or renamed - stays owed and fails the batch, named; the others still run)
    $script:owedNoCmd = @($script:owedNets | Where-Object { -not $map.Nets.ContainsKey($_) })
    foreach ($n in $script:owedNoCmd) { Say "OWED, NO COMMAND: $n is in no Nets line of $reachPath (retired or renamed?): its rows stay owed and the batch fails; the maintainer's word clears them by hand" }
    $script:owedNets = @($script:owedNets | Where-Object { $script:owedNoCmd -notcontains $_ })
    if ($script:owedNoCmd.Count -and -not $script:owedNets.Count) { Say 'NETS DONE: no owed net the map can run'; exit 1 }
    Say "OWED: $($script:owedRows.Count) row(s) in $($script:owedFile), $($script:owedNets.Count) net(s) to run on main's tip $($headNow.Substring(0, 8)): $(if ($script:owedNets.Count) { $script:owedNets -join ', ' } else { 'none' })"
    if (-not $script:owedNets.Count) { Say 'NETS DONE: nothing owed'; exit 0 }
    # the map's groups, in its order (a net in no group: a group of its own)
    $og = @(foreach ($g in $map.Groups) { $n = @($g | Where-Object { $script:owedNets -contains $_ }); if ($n.Count) { $n -join ' ;; ' } })
    $og += @($script:owedNets | Where-Object { $n = $_; -not @($map.Groups | Where-Object { @($_) -contains $n }).Count })
    $Groups = $og -join ' || '
}
# after the batch (Close-Run): the rows of each net that PASSED on this tip leave the ledger (under the lock, re-read: rows a merge added
# meanwhile stay), into nets_owed_done.tsv beside it; a real failure names the first owed range to bisect; a flake stays owed (never a pass)
function Close-OwedBatch([string[]]$FailedCmds, [string[]]$FlakeCmds, [int]$Infra) {
    $failed = @($FailedCmds | ForEach-Object { Get-NetOfCommand $_ } | Where-Object { $_ } | Select-Object -Unique)
    $flaked = @($FlakeCmds | ForEach-Object { Get-NetOfCommand $_ } | Where-Object { $_ } | Select-Object -Unique)
    $h = "$(& git -C $Lane rev-parse HEAD 2>$null)".Trim(); $mt = "$(& git -C $Lane rev-parse main 2>$null)".Trim()
    # main moved since the tip the nets ran on: the pass stands when every commit after it changed non-code paths only (Test-NonCodeRange)
    $drift = ''
    if ($script:headAtStart -and ($h -ne $script:headAtStart -or $h -ne $mt)) {
        $nc = Test-NonCodeRange $script:headAtStart $h
        if ($nc.Ok -and $h -ne $mt) { $nc = Test-NonCodeRange $script:headAtStart $mt }
        $drift = if ($nc.Ok) { "main moved during the run ($($script:headAtStart.Substring(0, 8)) -> $($mt.Substring(0, 8))): $($nc.Text); the pass stands" } else { "main's tip moved during the run ($($script:headAtStart) -> $h, main $mt): $($nc.Text)" }
        if ($nc.Ok) { Say "OWED: $drift"; $drift = '' }
    }
    $why = if (-not $script:preflightCounted) { 'the preflight was overridden (-AllowDirty): the run does not count' } elseif ($Infra) { "$Infra failure(s) no net's verdict holds (a STOP): nothing can be attributed" } elseif (-not $script:headAtStart) { 'the tip the run started on is unknown' } elseif ($drift) { $drift } elseif (@($FailedCmds + $FlakeCmds | Where-Object { $_ -and -not (Get-NetOfCommand $_) }).Count) { 'a failed command is no owed net of the map' } else { '' }
    $passed = if ($why) { @() } else { @($script:owedNets | Where-Object { $failed -notcontains $_ -and $flaked -notcontains $_ }) }
    if ($why) { Say "OWED: nothing cleared: $why" }
    foreach ($n in $flaked) { Say "OWED, FLAKE: $n passed only alone: its rows stay owed (a flake is never a pass)" }
    foreach ($n in $failed) {
        $rs = @($script:owedRows | Where-Object { $_.Net -eq $n })
        $from = if ($rs.Count -and $rs[0].Base -match '^[0-9a-f]{40}$') { $rs[0].Base } else { '' }
        Say "OWED, FAILED: $n on main's tip $($h.Substring(0, 8)); BISECT the first owed range $(if ($from) { "$($from.Substring(0, 8))..$($h.Substring(0, 8))" } else { "(no base recorded)..$($h.Substring(0, 8))" }) (git bisect start $($h.Substring(0, 8)) $(if ($from) { $from.Substring(0, 8) } else { '<last good>' })); its owed merges, oldest first: $(($rs | ForEach-Object { "$($_.Lane) $($_.Commit.Substring(0, 8))" }) -join ', ')"
    }
    if (-not $passed.Count) { return }
    try {
        $m = Get-OwedLock $script:owedFile
        try {
            $all = @([IO.File]::ReadAllLines($script:owedFile))
            $clear = @{}; foreach ($r in @($script:owedRows | Where-Object { $passed -contains $_.Net })) { $clear[$r.Line] = $true }
            $keep = @($all | Where-Object { -not $clear.ContainsKey($_) }); $gone = @($all | Where-Object { $clear.ContainsKey($_) })
            $done = Join-Path (Split-Path $script:owedFile -Parent) 'nets_owed_done.tsv'
            if (-not [IO.File]::Exists($done)) { [IO.File]::WriteAllText($done, "time`tlane`tcommit`tbase`tnet`tpassed_at`tpassed_on`tlog`r`n") }
            $stamp = Get-Date -Format s
            [IO.File]::AppendAllText($done, (@($gone | ForEach-Object { "$_`t$stamp`t$h`t$Out`r`n" }) -join ''))
            [IO.File]::WriteAllText($script:owedFile, (($keep -join "`r`n") + "`r`n"))
            Say "OWED, PASSED: $($passed -join ', ') on main's tip $($h.Substring(0, 8)): $($gone.Count) row(s) cleared (kept in $done); $(@(Read-OwedRows $keep).Count) row(s) still owed"
        } finally { $m.ReleaseMutex(); $m.Dispose() }
    } catch { Say "OWED: the ledger could not be cleared ($($_.Exception.Message)): its rows stay owed" }
}
# SaveNames rules (21 Nov 2026): a file deploy.ps1 reads only for the save names it protects reaches its nets only when its
# changed lines (against $against) name a save; no $against (-Files), a git failure or an unreadable new file reaches them (fails closed)
function NamesASave([string]$p, [string]$against) {
    if (-not $against) { return $true }
    $o = @(& git -C $Lane diff --no-color -U0 $against -- $p 2>&1); if ($LASTEXITCODE -ne 0) { return $true }
    $o = @($o | Where-Object { $_ -is [string] })
    $lines = @($o | Where-Object { "$_" -match '^[+-]' -and "$_" -notmatch '^(\+\+\+|---) ' })
    if (-not $o.Count) { $q = Join-Path $Lane $p; if (-not (Test-Path -LiteralPath $q)) { return $true }; $lines = @(Get-Content -LiteralPath $q) }
    return [bool](@($lines | Where-Object { "$_" -match 'Save[0-9A-Za-z]{4}\b' }).Count)
}
# AddsOnly rules (unit P4, audit 292_ / 297_): the path's diff (against $against) removes no line and every line it adds matches $rx.
# Read from the hunks only (a removed line "-- x" must never pass for a file header); no $against (-Files), a git failure, no diff
# text (an untracked file) or a removed line = $false (the rule's full Nets: fails closed)
function AddsOnlyHolds([string]$p, [string]$against, [string]$rx) {
    if (-not $against) { return $false }
    $o = @(& git -C $Lane diff --no-color -U0 $against -- $p 2>&1); if ($LASTEXITCODE -ne 0) { return $false }
    $o = @($o | Where-Object { $_ -is [string] }); $inHunk = $false; $added = 0
    foreach ($l in $o) {
        if ($l -like '@@*') { $inHunk = $true; continue }
        if (-not $inHunk -or $l -like '\*') { continue }
        if ($l -like '-*') { return $false }
        if ($l -like '+*') { if ($l.Substring(1) -notmatch $rx) { return $false }; $added++ }
    }
    $added -gt 0
}
# The X table of a C header as the preprocessor sees it: lines spliced at "\", comments out, then every X(...) entry (its name, the
# #define it stands in, its tokens with adjacent string literals joined) and the tokens outside the entries. -> @{ Entries; Rest }
function Read-XTable([string]$text) {
    $t = $text -replace '\\\r?\n', ''
    $tok = [Collections.Generic.List[string]]::new()
    foreach ($m in [regex]::Matches($t, '"(?:\\.|[^"\\\r\n])*"|/\*[\s\S]*?\*/|//[^\r\n]*|\r?\n|[ \t\f\v]+|[A-Za-z_]\w*|0[xX][0-9A-Fa-f]+|\d+|.')) {
        $v = $m.Value
        if ($v.StartsWith('/*') -or $v.StartsWith('//') -or $v -match '^[ \t\f\v]+$') { continue }
        if ($v -match '^\r?\n$') { if ($tok.Count -and $tok[$tok.Count - 1] -ne "`n") { $tok.Add("`n") }; continue }
        $tok.Add($v)
    }
    $entries = [Collections.Generic.List[object]]::new(); $rest = [Collections.Generic.List[string]]::new(); $where = ''
    for ($i = 0; $i -lt $tok.Count; $i++) {
        $v = $tok[$i]
        if ($v -eq "`n") { $where = '' }
        elseif ($v -eq 'define' -and $i -gt 0 -and $tok[$i - 1] -eq '#' -and $i + 1 -lt $tok.Count) { $where = $tok[$i + 1] }
        if ($v -ceq 'X' -and $i + 1 -lt $tok.Count -and $tok[$i + 1] -eq '(' -and $i + 2 -lt $tok.Count -and $tok[$i + 2] -match '^[A-Za-z_]\w*$') {
            # (an entry ends at a line end: one left after the splice ends the #define, so an entry across it - a blank line or a // line
            # without "\" inside it, the second verifier of 297_ - is no entry, and the rest then differs)
            $depth = 0; $j = $i + 1; $parts = [Collections.Generic.List[string]]::new()
            for (; $j -lt $tok.Count; $j++) {
                $w = $tok[$j]
                if ($w -eq "`n") { break }
                if ($w -eq '(') { $depth++ } elseif ($w -eq ')') { $depth-- }
                if ($w -match '^".*"$' -and $parts.Count -and $parts[$parts.Count - 1] -match '^".*"$') { $parts[$parts.Count - 1] = $parts[$parts.Count - 1].Substring(0, $parts[$parts.Count - 1].Length - 1) + $w.Substring(1) }
                else { $parts.Add($w) }
                if ($depth -eq 0) { break }
            }
            if ($depth -ne 0) { $rest.Add($v); continue }   # (no closing parenthesis on its line: not an entry; the rest then differs)
            $entries.Add([pscustomobject]@{ Name = $tok[$i + 2]; Where = $where; Text = ($parts -join ' ') }); $i = $j; continue
        }
        $rest.Add($v)
    }
    [pscustomobject]@{ Entries = $entries; Rest = ($rest -join ' ').Trim() }   # (Trim: git show's text ends without the file's last newline)
}
# AddsTable (the verifier of 297_): the path's X table (old = $against's version, new = the working file) keeps every old entry
# unchanged in its #define and in its order, names no entry twice, and leaves everything outside the entries as it was. A new file, a
# git failure or an unreadable file = $false (fails closed)
function AddsTableHolds([string]$p, [string]$against) {
    if (-not $against) { return $false }
    $old = @(& git -C $Lane show "${against}:$p" 2>$null); if ($LASTEXITCODE -ne 0) { return $false }
    $q = Join-Path $Lane $p; if (-not (Test-Path -LiteralPath $q)) { return $false }
    $a = Read-XTable ($old -join "`n"); $b = Read-XTable ([IO.File]::ReadAllText($q))
    if ($a.Rest -cne $b.Rest) { return $false }
    $byName = @{}
    foreach ($e in $b.Entries) { if ($byName.ContainsKey($e.Name)) { return $false }; $byName[$e.Name] = $e }
    foreach ($e in $a.Entries) { $n = $byName[$e.Name]; if (-not $n -or $n.Where -cne $e.Where -or $n.Text -cne $e.Text) { return $false } }
    $tables = @($a.Entries | ForEach-Object Where | Where-Object { $_ } | Select-Object -Unique)   # (a new entry only inside a table that was one)
    foreach ($e in $b.Entries) { if ($tables -cnotcontains $e.Where) { return $false } }
    $oldNames = @($a.Entries | ForEach-Object Name); $kept = @($b.Entries | ForEach-Object Name | Where-Object { $oldNames -ccontains $_ })
    ($oldNames -join ',') -ceq ($kept -join ',')
}
# a net given by its map name in -Groups / -Run ("unit_tests || analyze", "nn_pages ;; menu_pages") stands for the map's command (21 Nov
# 2026, the driver's finding: the preflight read the name as a script path and refused "unit_tests declares no build"); anything else is a command
function Expand-NetName([string]$list) {
    (@($list -split '\s+;;\s+' | ForEach-Object { $x = $_.Trim(); if ($map -and $x -match '^[A-Za-z0-9_]+$' -and $map.Nets.ContainsKey($x)) { $map.Nets[$x] } else { $x } } | Where-Object { $_ })) -join ' ;; '
}
function Expand-Nets($list, $m = $map) { foreach ($x in $list) { if ($m.Aliases.ContainsKey($x)) { $m.Aliases[$x] } else { $x } } }
# ---------------------------------------------------------------- the alone retry, the end of a run, its record (see the header)
$script:retryFlakes = @(); $script:retryAgain = @(); $script:recordNets = @(); $script:recordFull = $false; $script:recordBase = ''
$script:preflightCounted = $false; $script:headAtStart = ''
# each failed command once more, alone, one after another (this process holds no slot or lease by now) -> $script:retryStill, the ones
# that failed again (called as a statement: its lines are the run's own output, never a return value)
function Invoke-AloneRetries([string[]]$tpls) {
    $still = @(); $k = 0; $quiet = [Diagnostics.Stopwatch]::StartNew()
    foreach ($t in @($tpls | Select-Object -Unique)) {
        $k++
        $rl = if ($Out -match '\.log$') { $Out -replace '\.log$', ("_retry{0}.log" -f $k) } else { "$Out" + ("_retry{0}.log" -f $k) }
        # (-AloneWaitSec is the whole retry phase's wait for a machine with no other game, not each retry's: three retries on a busy machine
        # waited 3 x 10 min in the first real train; a net with no game runs as the game-free group does, with no slot)
        $left = [int][Math]::Max(0, $AloneWaitSec - $quiet.Elapsed.TotalSeconds)
        $noGame = $t -notmatch '\{I\}' -and $t -notmatch '(^|\s)-Instance\b'
        Say "RETRY ALONE: $t (it failed in the run; once more with no other game of this run up$(if ($noGame) { ', no game: no slot' } else { ", after up to $left s waiting for a machine with no other game" }); log $rl)"
        $a = @('-NoProfile', '-NonInteractive', '-File', "`"$PSCommandPath`"", '-Lane', "`"$Lane`"", '-Run', "`"$t`"", '-Out', "`"$rl`"", '-MaxGames', "$MaxGames",
               '-Tail', "$Tail", '-PollSec', "$PollSec", '-NoRetry', '-Alone', '-AloneWaitSec', "$left")
        if ($noGame) { $a += '-GameFree' }
        if ($script:slotDirGiven) { $a += @('-SlotDir', "`"$SlotDir`"") }
        if ($NoLooseCheck) { $a += '-NoLooseCheck' }
        if ($AllowDirty) { $a += '-AllowDirty' }
        if ($ReachFile) { $a += @('-ReachFile', "`"$ReachFile`"") }
        if ($Pool) { $a += @('-Pool', "`"$Pool`"") }
        if ($PoolRoot) { $a += @('-PoolRoot', "`"$PoolRoot`"") }
        $p = Start-Process -FilePath (Get-Process -Id $PID).Path -WindowStyle Hidden -PassThru -RedirectStandardOutput "$rl.stdout" -ArgumentList $a
        $null = $p.Handle; $p.WaitForExit(); $code = $p.ExitCode
        if (Test-Path -LiteralPath $rl) { Get-Content -LiteralPath $rl | Select-Object -Last ($Tail + 2) | ForEach-Object { Add-Content -LiteralPath $Out -Value ("      " + $_); Write-Output ("      " + $_) } }
        if ($code -ne 0) { $still += $t; Say "RETRY ALONE: $t failed again (exit $code): a real failure"; continue }
        # passed alone: a flake, kept as one; the second of the same command within 7 days is a fail to investigate (292_ P5)
        $script:retryFlakes += $t
        $prior = 0
        try {
            if (Test-Path -LiteralPath $FlakeLog) {
                $since = (Get-Date).AddDays(-7)
                foreach ($l in [IO.File]::ReadAllLines($FlakeLog)) { $f = $l -split "`t"; $tt = [datetime]::MinValue; if ($f.Count -ge 4 -and $f[3] -ceq $t -and [datetime]::TryParse($f[0], [ref]$tt) -and $tt -gt $since) { $prior++ } }
            }
            $null = [IO.Directory]::CreateDirectory((Split-Path $FlakeLog -Parent))
            Add-Content -LiteralPath $FlakeLog -Value ("{0}`t{1}`t{2}`t{3}`t{4}" -f (Get-Date -Format s), $Lane, $script:headAtStart, $t, $rl)
        } catch { Say "(the flake log $FlakeLog could not be read or written: $($_.Exception.Message))" }
        if ($prior) { $script:retryAgain += $t; Say "RETRY ALONE: $t passed alone, but it flaked $prior time(s) more in the last 7 days ($FlakeLog): FLAKY AGAIN, a fail to investigate" }
        else { Say "RETRY ALONE: $t passed alone: a FLAKE (kept in $FlakeLog; not a pass)" }
    }
    $script:retryStill = @($still)
}
# the run's record, when a -Changed run on a commit passed with its preflight ok (lane.ps1 merge reads it)
function Write-NetsRecord {
    if (-not $Changed -or $Files -or $Child -or $Plan -or -not $script:preflightCounted -or -not $script:headAtStart) { return }
    $h = "$(& git -C $Lane rev-parse HEAD 2>$null)".Trim()
    if ($h -ne $script:headAtStart) { Say "no record written: HEAD moved during the run ($($script:headAtStart.Substring(0, 8)) -> $h)"; return }
    try {
        $dir = Join-Path $Lane '.lane\nets'; $null = [IO.Directory]::CreateDirectory($dir)
        $f = Join-Path $dir ("{0}_{1}.json" -f $h, (Get-Date -Format 'yyyyMMdd_HHmmss'))
        $rec = [ordered]@{ commit = $h; base = $script:recordBase; mode = $(if ($Verify) { 'verify' } else { 'wide' }); full = $script:recordFull
                           nets = @($script:recordNets); flakes = @($script:retryFlakes); log = $Out; time = (Get-Date -Format s); by = 'nets.ps1' }
        [IO.File]::WriteAllText($f, ($rec | ConvertTo-Json -Depth 4))
        Say "RECORD: $(if ($Verify) { 'the subject nets' } else { 'the wide set' }) passed on $($h.Substring(0, 8)): $f"
    } catch { Say "(no record written: $($_.Exception.Message))" }
}
# the end of every top-level run: the alone retries, the verdict lines, the record, the exit
function Close-Run([string[]]$failedTpls, [int]$infra, [string]$summary) {
    $failedTpls = @($failedTpls | Where-Object { $_ } | Select-Object -Unique)
    $still = $failedTpls
    if ($failedTpls.Count -and -not $Child -and -not $NoRetry) { Invoke-AloneRetries $failedTpls; $still = @($script:retryStill) }
    foreach ($f in $still) { Say "FAILED NET: $f" }
    foreach ($f in $script:retryFlakes) { Say "FLAKE NET: $f" }
    foreach ($f in $script:retryAgain) { Say "FLAKY AGAIN: $f" }
    $retried = if ($failedTpls.Count -and -not $Child -and -not $NoRetry) { "; alone retries: $($still.Count) failed again, $($script:retryFlakes.Count) passed alone (FLAKE)$(if ($script:retryAgain.Count) { ", $($script:retryAgain.Count) of them FLAKY AGAIN" })" } else { '' }
    $code = if ($still.Count -or $infra -or $script:retryAgain.Count) { 1 } else { 0 }
    Say "$summary$retried$(if ($infra) { "; $infra failure(s) that are no net's (a STOP above)" }); log $Out"
    if ($Owed -and -not $Child) { Close-OwedBatch $still @($script:retryFlakes) $infra; if (@($script:owedNoCmd).Count) { $code = 1 } }
    if ($code -eq 0) { Write-NetsRecord }
    exit $code
}
# what one path reaches by the map: Hit = a rule matched (no hit = unmapped = the full gate), Nets = the net names (aliases expanded),
# Verify = the subject nets the verifier runs (each rule's Verify list, else its Nets), AddsOnly = an AddsOnly rule's narrow reach applied
function ReachOf([string]$path, [string]$against, $m = $map) {
    $n = $path -replace '\\', '/'; $hit = $false; $nets = @(); $ver = @(); $adds = $false
    foreach ($r in $m.Rules) {
        # a rule matches when one of its Globs does and none of its Not globs (the exceptions other rules name)
        if (@($r.Globs | Where-Object { $n -like $_ }).Count -and -not @($r.Not | Where-Object { $_ -and $n -like $_ }).Count) {
            $hit = $true
            if ($r.SaveNames -and -not (NamesASave $n $against)) { continue }
            $wide = @($r.Nets); $narrow = if ($r.ContainsKey('Verify')) { @($r.Verify) } else { $wide }
            if ($r.AddsOnly -and (AddsOnlyHolds $n $against $r.AddsOnly) -and (-not $r.AddsTable -or (AddsTableHolds $n $against))) { $wide = @($r.AddsNets); $narrow = $wide; $adds = $true }
            $nets += @(Expand-Nets $wide $m); $ver += @(Expand-Nets $narrow $m)
        }
    }
    [pscustomobject]@{ Path = $n; Hit = $hit; Nets = @($nets | Select-Object -Unique); Verify = @($ver | Select-Object -Unique); AddsOnly = $adds }
}
# "Docs don't void" (the maintainer, 4 Dec 2026): a game-test pass stays valid when the only commits after the tip it ran on change
# non-code paths. THE definition of non-code, in this one place: a path the reach map (nets_reach.psd1, ReachOf) holds with NO net (a rule
# matches and its Nets are empty: the documents, tools of the Claude harness, subtitle authoring - what -Changed already runs nothing for;
# docs\STATE.md and CLAUDE.md files count only while the diff names no save, their SaveNames rule). Anything the map leaves unmapped, any
# path that reaches a net (core, modules, data, build.cmd, the tests, the map itself) is code. Fails closed: a git failure, a From that is not
# an ancestor of To (main moved back / was rewritten) or a path list that cannot be read is "not non-code".
# -> @{ Ok; Text } (Text: what was seen, for the log). From = To is Ok (nothing after the tip).
function Test-NonCodeRange([string]$From, [string]$To) {
    if ($From -eq $To) { return [pscustomobject]@{ Ok = $true; Text = 'no commit after the tip' } }
    $null = & git -C $Lane merge-base --is-ancestor $From $To 2>$null
    if ($LASTEXITCODE -ne 0) { return [pscustomobject]@{ Ok = $false; Text = "the tip $($From.Substring(0, 8)) is not an ancestor of $($To.Substring(0, 8)) (cannot tell what changed)" } }
    $d = @(& git -C $Lane diff --no-renames --name-only $From $To -- 2>&1)
    if ($LASTEXITCODE -ne 0) { return [pscustomobject]@{ Ok = $false; Text = "git diff $($From.Substring(0, 8)) $($To.Substring(0, 8)) failed (exit $LASTEXITCODE)" } }
    $paths = @($d | Where-Object { $_ -is [string] -and $_ })
    $code = @($paths | Where-Object { $r = ReachOf $_ $From; -not $r.Hit -or $r.Nets.Count })
    if ($code.Count) { return [pscustomobject]@{ Ok = $false; Text = "code changed after the tip: $(($code | Select-Object -First 3) -join ', ')$(if ($code.Count -gt 3) { " (+$($code.Count - 3) more)" })" } }
    [pscustomobject]@{ Ok = $true; Text = "the $($paths.Count) path(s) changed after the tip are all non-code (no net reaches them)" }
}
# ---------------------------------------------------------------- preflight (see the header)
# The build's inputs, as tools\build\buildlock.ps1 Write-FLBuildInfo stamps them (nets_selftest.ps1 checks the two lists agree).
$BuildInputs = @('core', 'modules/*/src/*', 'build.cmd')
$script:preflown = $false
function Invoke-Preflight([string[]]$cmdList) {
    $script:preflown = $true; $sw = [Diagnostics.Stopwatch]::StartNew()
    $stops = [Collections.Generic.List[object]]::new(); $oks = [Collections.Generic.List[string]]::new()
    # (one line per reason: base_4k and base_hd are one script, one baseline)
    function Stop-For([string]$why, [string]$fix, [bool]$dirty) { if (-not @($stops | Where-Object { $_.Why -eq $why }).Count) { $stops.Add([pscustomobject]@{ Why = $why; Fix = $fix; Dirty = $dirty }) } }
    $nets = @($cmdList | ForEach-Object { $_ -split '\s+;;\s+' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
    $head = "$(& git -C $Lane rev-parse HEAD 2>$null)".Trim()
    if ($LASTEXITCODE -ne 0 -or $head -notmatch '^[0-9a-f]{40}$') {
        Stop-For "$Lane is not a git checkout (git rev-parse HEAD failed): a run counts only for a commit" 'give -Lane a checkout of FLvibed (a lane folder or the main checkout)' $false
    } else {
        $h8 = $head.Substring(0, 8); $script:headAtStart = $head
        # (1) uncommitted changes a net reads
        $d1 = @(& git -C $Lane diff --no-renames --name-only HEAD -- 2>&1); $c1 = $LASTEXITCODE
        $d2 = @(& git -C $Lane ls-files --others --exclude-standard 2>&1); $c2 = $LASTEXITCODE
        if ($c1 -ne 0 -or $c2 -ne 0) { Stop-For "git could not list the uncommitted changes (diff exit ${c1}, ls-files exit ${c2})" "look at git -C `"$Lane`" status" $false }
        else {
            $dirty = @(@($d1) + @($d2) | Where-Object { $_ -is [string] -and $_ } | Where-Object { -not $map -or -not ($r = ReachOf $_ 'HEAD').Hit -or $r.Nets.Count })
            if ($dirty) {
                Stop-For ("{0} uncommitted change(s) a net reads: {1}{2}" -f $dirty.Count, (($dirty | Select-Object -First 4) -join ', '), $(if ($dirty.Count -gt 4) { ', ...' })) "commit them (git -C `"$Lane`" commit -- <paths>), or -AllowDirty for your own iteration (the run then does not count)" $true
            } else { $oks.Add("tree clean at $h8") }
        }
        # (2) the builds the nets start from, as each script DECLARES it in the map's Builds table (audit 295_: reading the script's
        # text took a usage comment's "-NoBuild" for a deploy call); a script with no line is refused (fails closed)
        $need = [ordered]@{}
        if (-not $map) { Stop-For "the reach map $reachPath does not load ($mapError): no script's build can be read" 'fix the map, or give -ReachFile' $false }
        elseif (-not $map.ContainsKey('Builds')) {
            $ln = (Split-Path $Lane -Leaf) -replace '^FLvibed-lane-', ''
            $cdir = "$(& git -C $Lane rev-parse --path-format=absolute --git-common-dir 2>$null)".Trim()
            $mr = if ($cdir) { Split-Path ([IO.Path]::GetFullPath($cdir)) -Parent } else { Split-Path (Split-Path $PSScriptRoot -Parent) -Parent }
            Stop-For "the reach map $reachPath has no Builds table (older than this nets.ps1): no script's build can be read" "sync the lane first: & `"$mr\tools\test\lane.ps1`" sync $ln" $false
        }
        else {
            foreach ($c in $nets) {
                $script0, $cargs = $c -split '\s+', 2; $key = $script0 -replace '/', '\'
                $decl = if ($map.Builds -and $map.Builds.ContainsKey($key)) { @($map.Builds[$key]) } else { $null }
                if (-not $decl) {
                    # a test script must have its line (the selftest holds every tests\game\*.ps1 to it); a lane's scratch or capture script may run
                    # without one only as an iteration that does not count (-AllowDirty), its build unchecked
                    if ($key -match '^tests\\game\\[^\\]+\.ps1$') { Stop-For "$script0 declares no build: nets.ps1 cannot tell which build it starts" "add its line to Builds in $reachPath ('release', 'release if -NoBuild', 'bench if -NoBuild', 'none', ...)" $false }
                    else { Stop-For "$script0 declares no build (not a tests\game\ script): its build is not checked" "-AllowDirty runs it as an iteration that does not count; a check that counts needs its line in Builds in $reachPath" $true }
                    continue
                }
                foreach ($d in $decl) {
                    $dm = [regex]::Match("$d", '^(release|dev|bench|none|refuse)(?:\s+if\s+(.+))?$')
                    if (-not $dm.Success) { Stop-For "the Builds line of $script0 does not read ('$d')" "write it as 'release', 'dev', 'bench' or 'none', each optionally '<build> if <regex on the arguments>', or 'refuse if <regex>'" $false; continue }
                    if ($dm.Groups[2].Success -and "$cargs" -notmatch $dm.Groups[2].Value) { continue }
                    switch ($dm.Groups[1].Value) {
                        'none' { }
                        'refuse' { Stop-For "$c reads a build no stamp describes (its Builds line refuses '$($dm.Groups[2].Value)')" "run it without that argument (it then builds its own)" $false }
                        default { $need[$_] = $true }
                    }
                }
            }
        }
        foreach ($cfg in $need.Keys) {
            $dir = Join-Path $Lane "build\$cfg"; $exe = Join-Path $dir $(if ($cfg -eq 'bench') { 'flbench.exe' } else { 'FLvibed.dll' })
            $fix = "& `"$Lane\tools\build\buildlock.ps1`" $cfg"
            $info = Join-Path $dir 'build_info.txt'
            if (-not (Test-Path -LiteralPath $exe)) { Stop-For "no $cfg build: $exe is missing" $fix $false; continue }
            if (-not (Test-Path -LiteralPath $info)) { Stop-For "the $cfg build has no build_info.txt (not built through buildlock.ps1)" $fix $true; continue }
            $stamp = "$(Get-Content -LiteralPath $info -TotalCount 1)".Trim()
            if ((Get-Item -LiteralPath $exe).LastWriteTimeUtc -gt (Get-Item -LiteralPath $info).LastWriteTimeUtc.AddMinutes(2)) { Stop-For "the $cfg build is newer than its stamp ($stamp): built outside buildlock.ps1" $fix $true; continue }
            $bsha = ($stamp -split '\s+')[0]
            if ($bsha -match '\+dirty$') { Stop-For "the $cfg build is +dirty, built from uncommitted code ($stamp)" $fix $true; continue }
            $paths = @($BuildInputs) + @(if ($cfg -eq 'bench') { 'tools/bench' })
            & git -C $Lane diff --quiet $bsha HEAD -- @paths 2>$null; $dc = $LASTEXITCODE
            if ($dc -eq 1) { Stop-For "the $cfg build is stale: built from $bsha, and the build inputs ($($paths -join ', ')) changed between it and HEAD $h8" $fix $true }
            elseif ($dc -ne 0) { Stop-For "the $cfg build's commit $bsha cannot be compared with HEAD (git diff exit $dc): its stamp names no commit of this checkout" $fix $true }
            else { $oks.Add("$cfg build $bsha = HEAD's build inputs") }
        }
        # (3) baselines: a check against main's shared baseline file that the net would refuse after its start (exit 2)
        $common = "$(& git -C $Lane rev-parse --path-format=absolute --git-common-dir 2>$null)".Trim()
        $mainRoot = if ($common) { Split-Path ([IO.Path]::GetFullPath($common)) -Parent } else { $Lane }
        $mb = "$(& git -C $Lane merge-base main HEAD 2>$null)".Trim()
        $recRx = "(?m)^\s*\`$BaselineSha256\s*=\s*'([0-9A-Fa-f]{64})'"   # the script's assignment, not a comment
        function RecordedIn([string]$text) { $x = [regex]::Match($text, $recRx); if ($x.Success) { $x.Groups[1].Value.ToUpperInvariant() } else { '' } }
        foreach ($c in $nets) {
            $script0 = ($c -split '\s+', 2)[0]; $sp = Join-Path $Lane $script0
            if ($c -match '(^|\s)-Baseline\b' -or $c -match '(^|\s)-Mode\s+(record|slice)\b' -or -not (Test-Path -LiteralPath $sp)) { continue }
            $want = RecordedIn (Get-Content -LiteralPath $sp -Raw); if (-not $want) { continue }
            $name = [IO.Path]::GetFileNameWithoutExtension($sp)
            $bf = Join-Path $mainRoot "research\experience\$name\baseline.txt"
            if (-not (Test-Path -LiteralPath $bf)) { Stop-For "no shared baseline for ${name}: $bf" "record it from the main checkout: $script0 -Mode record -Instance <n>" $false; continue }
            $have = (Get-FileHash -LiteralPath $bf -Algorithm SHA256).Hash
            if ($have -eq $want) { $oks.Add("$name baseline $($have.Substring(0, 8))"); continue }
            $rel = $script0 -replace '\\', '/'
            $mainWant = RecordedIn (@(& git -C $Lane show "main:$rel" 2>$null) -join "`n")
            $mbWant = if ($mb) { RecordedIn (@(& git -C $Lane show "${mb}:$rel" 2>$null) -join "`n") } else { '' }
            $ln = (Split-Path $Lane -Leaf) -replace '^FLvibed-lane-', ''
            $sync = "& `"$mainRoot\tools\test\lane.ps1`" sync $ln"
            if ($mbWant -and $want -ne $mbWant) {
                # this checkout changed the recorded hash itself: a new recording of its own, which a sync does not bring
                Stop-For ("this checkout's $script0 records a new baseline ($($want.Substring(0, 8))) that the shared $bf ($($have.Substring(0, 8))) does not hold" + $(if ($mainWant -ne $mbWant) { '; main re-recorded it too since the branch point' })) ("check against the checkout's own recording: $script0 -Baseline <that file> (the shared one is written on main, at the merge)" + $(if ($mainWant -ne $mbWant) { "; sync first: $sync" })) $false
            } elseif ($mainWant -eq $have) {
                Stop-For "BASELINE MOVED: main re-recorded $bf (sha256 $($have.Substring(0, 8))) after this checkout branched; its $script0 expects $($want.Substring(0, 8))" "sync the lane first: $sync" $false
            } else {
                Stop-For "BASELINE CHANGED: $bf has sha256 $($have.Substring(0, 8)), which neither this checkout's $script0 ($($want.Substring(0, 8))) nor main's ($(if ($mainWant) { $mainWant.Substring(0, 8) } else { 'none' })) records" "find the recording (the newest baseline_*_old.txt beside it) and set `$BaselineSha256 on main in the commit that says why" $false
            }
        }
    }
    foreach ($s in $stops) { Say "STOP (preflight): $($s.Why)"; Say "      fix: $($s.Fix)" }
    $hard = @($stops | Where-Object { -not $_.Dirty })
    $secs = '{0:N1} s' -f $sw.Elapsed.TotalSeconds
    if (-not $stops.Count) { Say "PREFLIGHT ok ($secs): $(($oks | Select-Object -Unique) -join '; '); reach map $reachPath"; $script:preflightOk = $true; $script:preflightCounted = $true }
    elseif ($AllowDirty -and -not $hard.Count) { Say "PREFLIGHT OVERRIDDEN by -AllowDirty ($secs): $($stops.Count) reason(s) above: this run does NOT count as a check"; $script:preflightOk = $true }
    else { Say "PREFLIGHT REFUSED ($secs): $($stops.Count) reason(s), $($hard.Count) not covered by -AllowDirty; no slot taken, no game started"; $script:preflightOk = $false }
}
if ($Changed -or $Groups) {
    $cmds = @(); $gameFree = $false; $gameFreeN = 0
    if ($Changed) {
        if (-not $map) { Say "STOP: the reach map $reachPath does not load ($mapError): fix it, or give -ReachFile"; exit 1 }
        $baseMap = $null
        if (-not $Files) {
            # (fail closed: any git failure stops with exit 1, never an empty list that reads as "nothing to run")
            $bs = if ($Base) { $Base } else { (& git -C $Lane merge-base main HEAD 2>$null) }
            if (-not $bs) { Say 'STOP: no base (give -Base <ref>; merge-base with main not found): run the full gate'; exit 1 }
            # (--no-renames: a renamed file is its old path AND its new one; with git's rename detection only the new path was listed,
            # and the old path's nets were lost - a rename into a weaker rule skipped them; 306_ verifier 5, R1)
            $d1 = @(& git -C $Lane diff --no-renames --name-only $bs -- 2>&1); $c1 = $LASTEXITCODE
            $d2 = @(& git -C $Lane ls-files --others --exclude-standard 2>&1); $c2 = $LASTEXITCODE
            if ($c1 -ne 0 -or $c2 -ne 0) { Say "STOP: git failed (diff exit ${c1}, ls-files exit ${c2}; $((@($d1) + @($d2) | Select-Object -First 2) -join ' | ')): run the full gate"; exit 1 }
            # only git's output lines are paths: its stderr (an LF / CRLF warning) came in through 2>&1 and read as an unmapped path (21 Nov 2026)
            $fl = @(@($d1) + @($d2) | Where-Object { $_ -is [string] })
            # the base's map too (the second verifier of 297_: merge and the train read the lane's own map, so a lane that narrowed it
            # merged with no run): each path reaches the base's rules' nets plus the lane's, and a path either map leaves unmapped is the
            # full gate. Not with -ReachFile (the caller names the map). A base whose map does not load stops (fails closed)
            if (-not $ReachFile) {
                $bt = @(& git -C $Lane show "${bs}:tools/test/nets_reach.psd1" 2>$null); $bc = $LASTEXITCODE
                $laneT = if (Test-Path -LiteralPath $reachPath) { [IO.File]::ReadAllText($reachPath) -replace '\r\n', "`n" } else { '' }
                # (a base with no map of its own reads as this script's, as the lane's does: $reachPath's fallback)
                if ($bc -ne 0) { $bt = @([IO.File]::ReadAllText((Join-Path $PSScriptRoot 'nets_reach.psd1')) -split '\r?\n') }
                if ((($bt | ForEach-Object { "$_".TrimEnd("`r") }) -join "`n").TrimEnd("`n") -cne $laneT.TrimEnd("`n")) {   # (the same map: nothing to add)
                    $bf = Join-Path ([IO.Path]::GetTempPath()) ("nets_basemap_{0}.psd1" -f [Guid]::NewGuid().ToString('N').Substring(0, 8))
                    try { [IO.File]::WriteAllText($bf, ($bt -join "`r`n")); $baseMap = Import-PowerShellDataFile $bf }
                    catch { Say "STOP: the base's reach map ($bs) does not load ($($_.Exception.Message)): give -ReachFile, or run the full gate"; exit 1 }
                    finally { if (Test-Path -LiteralPath $bf) { [IO.File]::Delete($bf) } }
                    # the paths the base has (22 Nov 2026, 306_ FINISH: a file the lane ADDS could never be held by the base's map, so
                    # point 4's "write the map line in the lane" could not pass): a path absent at the base is judged by the lane's map
                    # alone (the base's nets still join when its map holds it); a path the base has keeps both maps' rule
                    $bl = @(& git -C $Lane ls-tree -r --name-only $bs 2>&1); $blc = $LASTEXITCODE
                    if ($blc -ne 0) { Say "STOP: git ls-tree of the base ($bs) failed (exit ${blc}; $(@($bl | Select-Object -First 1))): run the full gate"; exit 1 }
                    $baseFiles = [Collections.Generic.HashSet[string]]::new([string[]]@($bl | Where-Object { $_ -is [string] }), [StringComparer]::Ordinal)
                }
            }
        }
        else { $fl = @($Files -split ',' | ForEach-Object { $_.Trim() }) }
        $sel = @{}; $unmapped = @(); $wideSel = @{}; $addsOnly = @()
        Say "reach map: $reachPath$(if ($baseMap) { " together with the base's ($bs; the lane changed its map: each path takes both maps' nets)" })"
        foreach ($f in ($fl | Where-Object { $_ })) {
            $r = ReachOf $f $(if ($Files) { '' } else { $bs })
            if ($baseMap) {
                $q = ReachOf $f $bs $baseMap
                $un = @(@($r.Nets) + @($q.Nets) | Select-Object -Unique)
                # a net the lane's map retires on purpose: named in its Retired table with a reason AND gone from its Nets (maintainer, 3 Dec 2026).
                # Only this lets a base-map net go missing; any other missing net is a STOP below, as before. A retired net is dropped from the
                # reach (it has no command), its rows in nets_owed.tsv stay owed (OWED, NO COMMAND) until the maintainer clears them by hand.
                $retired = @($un | Where-Object { $map.Retired -is [hashtable] -and $map.Retired.ContainsKey($_) -and "$($map.Retired[$_])".Trim() -and -not $map.Nets.ContainsKey($_) })
                foreach ($x in $retired) { Say "  $f`: net $x is RETIRED by the lane's map ($($map.Retired[$x])): left out of the reach" }
                $un = @($un | Where-Object { $retired -notcontains $_ })
                $lost = @($un | Where-Object { -not $map.Nets.ContainsKey($_) })   # (a net the base names that the lane's map no longer runs)
                if ($lost.Count) { Say "  $f`: the base's map names net(s) the lane's map has no command for ($($lost -join ', ')): unmapped (and a STOP below: a net that cannot run)" }
                $newAtBase = -not $baseFiles.Contains($r.Path)
                if ($newAtBase -and $r.Hit -and -not $q.Hit) { Say "  $f`: new on this lane (not at the base): judged by the lane's map alone" }
                $r = [pscustomobject]@{ Path = $r.Path; Hit = ($r.Hit -and ($q.Hit -or $newAtBase) -and -not $lost.Count); Nets = $un; Verify = @(@($r.Verify) + @($q.Verify) | Where-Object { $retired -notcontains $_ } | Select-Object -Unique); AddsOnly = ($r.AddsOnly -and $q.AddsOnly) }
            }
            foreach ($y in $(if ($Verify) { $r.Verify } else { $r.Nets })) { $sel[$y] = $true }
            foreach ($y in $r.Nets) { $wideSel[$y] = $true }
            if ($r.AddsOnly) { $addsOnly += $r.Path }
            if (-not $r.Hit) { $unmapped += $r.Path }
        }
        if ($unmapped) { foreach ($x in $map.Groups) { foreach ($y in $x) { $sel[$y] = $true; $wideSel[$y] = $true } } }
        # the interim merge rule's point 2 (tools\test\README.md section 3, 22 Nov 2026): the subject nets judge the pages at 1280x800
        # only, the second size on the bench; the map's VerifySwap names each net -Verify runs in another's place (base_4k -> base_hd)
        elseif ($Verify -and $map.VerifySwap) {
            foreach ($k in @($map.VerifySwap.Keys)) { if ($sel[$k]) { $sel.Remove($k); $sel["$($map.VerifySwap[$k])"] = $true } }
        }
        # the lean checks (the owner, 27 Nov 2026: "Too many checks"; CONTRIBUTING.md section 7): a subject run leaves out the nets the
        # map's NotPerChange names (the unit tests: lane.ps1 verify ran them once; the sanitizer builds and /analyze: the release steps).
        # Read from the map beside THIS script, never the lane's (a lane cannot narrow its own subject set: merge runs main's copy)
        if ($Verify -and -not $unmapped) {
            $npc = $null
            try { $npc = (Import-PowerShellDataFile -LiteralPath (Join-Path $PSScriptRoot 'nets_reach.psd1')).NotPerChange } catch { Say "(NotPerChange: this script's map does not load ($($_.Exception.Message)): nothing left out)" }
            if ($npc) {
                $npcLeft = @(@($sel.Keys) | Where-Object { $npc.ContainsKey($_) } | Sort-Object)   # (not $out: that is $Out, the log)
                foreach ($k in $npcLeft) { $sel.Remove($k); Say "  not per change: $k ($($npc[$k]))" }
            }
        }
        # a reached net the map cannot run - no command in its Nets, or in none of its Groups - would be selected, never run, and
        # recorded as passed (the verifier of 297_ FIX advisories: a lane that dropped base_4k from its Groups): a STOP (fails closed)
        $inGroup = @{}; foreach ($x in $map.Groups) { foreach ($y in $x) { $inGroup[$y] = $true } }
        $norun = @(@($sel.Keys) + @($wideSel.Keys) | Select-Object -Unique | Where-Object { -not $map.Nets.ContainsKey($_) -or -not "$($map.Nets[$_])".Trim() -or -not $inGroup[$_] } | Sort-Object)
        if ($norun.Count) {
            Say "STOP: the reach map $reachPath names net(s) it cannot run: $(($norun | ForEach-Object { "$_ ($(if (-not $map.Nets.ContainsKey($_) -or -not "$($map.Nets[$_])".Trim()) { 'no command in Nets' } else { 'in no group of Groups' }))" }) -join ', '): fix the map (every reached net needs its command in Nets and a place in Groups)"
            exit 1
        }
        # -GameFreeOnly (the header): the game nets leave the plan and the record
        if ($GameFreeOnly) {
            if (-not $Verify -or $Files -or $unmapped) { Say 'STOP: -GameFreeOnly runs with -Changed -Verify on a diff with no unmapped path, never with -Files'; exit 1 }
            $drop = @(@($sel.Keys) | Where-Object { "$($map.Nets[$_])" -match '\{I\}' } | Sort-Object)
            foreach ($k in $drop) { $sel.Remove($k) }
            Say "GAME-FREE ONLY: left out the game net(s) $(if ($drop) { $drop -join ', ' } else { '(none)' }): not run, not in the record"
        }
        # what a passing run of this plan proves, for its record (lane.ps1 merge)
        $script:recordNets = @($sel.Keys | Sort-Object); $script:recordFull = [bool]$unmapped
        $script:recordBase = if ($Files) { '' } else { "$(& git -C $Lane rev-parse $bs 2>$null)".Trim() }
        if ($Reach) {
            Say "REACH WIDE: $(@($wideSel.Keys | Sort-Object) -join ', ')"
            Say "REACH VERIFY: $(@($sel.Keys | Sort-Object) -join ', ')$(if (-not $Verify) { ' (no -Verify: the wide set)' })"
            Say "REACH UNMAPPED: $(if ($unmapped) { ($unmapped | Select-Object -First 5) -join ', ' } else { 'none' })"
            exit 0
        }
        # (the interim merge rule's point 4, 22 Nov 2026: an unmapped path stops the merge until its map line is written; it used to
        # mean the full gate. The subject run stops the same way: it would run the full gate and still not let the lane merge)
        if ($Verify -and $unmapped) {
            Say "STOP: unmapped path(s) $(($unmapped | Select-Object -First 5) -join ', '): write their lines in tools\test\nets_reach.psd1 (which nets each can reach), commit, then run again (no full gate: tools\test\README.md section 3 point 4)"
            exit 1
        }
        $ids = @(if ($Instances) { @($Instances -split '[,\s]+' | Where-Object { $_ } | ForEach-Object { [int]$_ }) } elseif ($Instance) { @($Instance) })
        # the pool's way (no instance named): the game-free nets of every group as a group of their own, first (no slot, at once)
        $free = @(); $gameFree = $false; $gameFreeN = 0
        foreach ($g in $map.Groups) {
            $names = @($g | Where-Object { $sel[$_] })
            if (-not $ids.Count) { $free += @($names | Where-Object { $map.Nets[$_] -notmatch '\{I\}' }); $names = @($names | Where-Object { $map.Nets[$_] -match '\{I\}' }) }
            if ($names) { $cmds += ($names | ForEach-Object { $map.Nets[$_] }) -join ' ;; ' }
        }
        if ($free) {
            # side by side (the header): the width by the machine unless given; the nets dealt round in the map's order (unit_asan, the
            # longest, gets a group of its own from a width of 2 up). A load that cannot be read = one group (as before).
            $width = $GameFreeWidth
            if ($width -le 0) {
                $cores = [Environment]::ProcessorCount; $load = -1
                try { $load = [int](@(Get-CimInstance Win32_Processor -ErrorAction Stop | Measure-Object -Property LoadPercentage -Average).Average) } catch { }
                $width = if ($load -lt 0) { 1 } else { [Math]::Max(1, [int][Math]::Floor([Math]::Min($cores * (100 - $load) / 100.0, $cores / 2.0) / 4)) }
                Say "game-free nets: up to $width side by side ($cores cores, load $(if ($load -lt 0) { 'unknown' } else { "$load %" }): one group per 4 free cores, at most half the cores)"
            }
            $width = [Math]::Min($width, $free.Count)
            $fg = @(for ($w = 0; $w -lt $width; $w++) { , @() })
            for ($k = 0; $k -lt $free.Count; $k++) { $fg[$k % $width] += $free[$k] }
            $cmds = @($fg | ForEach-Object { (@($_) | ForEach-Object { $map.Nets[$_] }) -join ' ;; ' }) + @($cmds)
            $gameFreeN = $width; $gameFree = $true
        }
        $why = if ($unmapped) { "FULL GATE: unmapped path(s) $(($unmapped | Select-Object -First 5) -join ', ')" } elseif ($sel.Count) { "BY REACH$(if ($Verify) { ' (VERIFY: the subject nets)' }): $(($sel.Keys | Sort-Object) -join ', ')" } else { 'NOTHING TO RUN: no changed path reaches a net' }
        Say $why
        if ($addsOnly) { Say "adds only (their AddsNets): $(($addsOnly | Select-Object -First 5) -join ', ')" }
        if ($Verify -and -not $unmapped) {
            $left = @($wideSel.Keys | Where-Object { -not $sel[$_] } | Sort-Object)
            Say "the wide set adds $(if ($left) { $left -join ', ' } else { 'nothing' }): it runs only for the bench takeover (lane.ps1 train -Wide / merge -Wide), never in this run"
        }
        if (-not $cmds) { Say 'NETS DONE: 0 ran, 0 with a non-zero exit or missing'; exit 0 }
    } else { $cmds = @($Groups -split '\s+\|\|\s+' | ForEach-Object { Expand-NetName $_.Trim() } | Where-Object { $_ }) }
    # (@() around the if: an empty array out of an if-expression is $null, and $null[-1] stops "Cannot index into a null array" - -Plan with no instance, 21 Nov 2026)
    $ids = @(if ($Instances) { @($Instances -split '[,\s]+' | Where-Object { $_ } | ForEach-Object { [int]$_ }) } elseif ($Instance) { @($Instance) })
    # no instance named and nets that need one: each group borrows a pool instance at slot time ({I} stays until then)
    $poolMode = -not $ids.Count -and ($cmds -join ' ') -match '\{I\}'
    if ($ids.Count -and $cmds.Count -gt $ids.Count) {   # more groups than instances: the tail groups run in turn on the last instance
        $k = $ids.Count
        $head = if ($k -gt 1) { @($cmds[0..($k - 2)]) } else { @() }
        $cmds = @($head) + @($cmds[($k - 1)..($cmds.Count - 1)] -join ' ;; ')
    }
    if (-not $poolMode) { for ($i = 0; $i -lt $cmds.Count; $i++) { $cmds[$i] = $cmds[$i] -replace '\{I\}', "$($ids[[Math]::Min($i, $ids.Count - 1)])" } }
    $poolNames = if ($Pool) { @($Pool -split '[,\s]+' | Where-Object { $_ }) } else { $script:FLGatePool }
    for ($i = 0; $i -lt $cmds.Count; $i++) {
        $where = if ($ids.Count) { " (instance $($ids[[Math]::Min($i, $ids.Count - 1)]))" } elseif ($i -lt $gameFreeN) { ' (game-free: no slot, starts at once)' } elseif ($cmds[$i] -match '\{I\}') { " (a gate pool instance at slot time: $($poolNames -join ', '))" } else { '' }
        Say ("GROUP {0}{1}: {2}" -f ($i + 1), $where, $cmds[$i])
    }
    Stop-ForNoGames $cmds
    Invoke-Preflight $cmds; if (-not $script:preflightOk) { exit 1 }
    if ($Plan) { exit 0 }
    if (-not $NoLooseCheck -and -not $poolMode) {
        foreach ($id in ($ids | Select-Object -Unique)) {
            $busy = @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -match "\\instances\\$id\\" })
            if ($busy) { Say "STOP: a game of instance $id is running (pid $($busy[0].Id)): not starting"; exit 1 }
        }
    }
    if ($cmds.Count -eq 1) { $Run = $cmds[0]; if ($gameFree) { $GameFree = [switch]$true } }
    else {
        $ps = @()
        for ($i = 0; $i -lt $cmds.Count; $i++) {
            $gl = if ($Out -match '\.log$') { $Out -replace '\.log$', ("_g{0}.log" -f ($i + 1)) } else { "$Out" + ("_g{0}.log" -f ($i + 1)) }
            $a = @('-NoProfile', '-NonInteractive', '-File', "`"$PSCommandPath`"", '-Lane', "`"$Lane`"", '-Run', "`"$($cmds[$i])`"", '-Out', "`"$gl`"", '-MaxGames', "$MaxGames", '-Tail', "$Tail", '-PollSec', "$PollSec", '-Child')
            if ($PSBoundParameters.ContainsKey('SlotDir')) { $a += @('-SlotDir', "`"$SlotDir`"") }
            if ($NoLooseCheck) { $a += '-NoLooseCheck' }
            # (each group checks again in its own process: seconds; the override, when given, goes with it)
            if ($AllowDirty) { $a += '-AllowDirty' }
            if ($ReachFile) { $a += @('-ReachFile', "`"$ReachFile`"") }
            if ($Pool) { $a += @('-Pool', "`"$Pool`"") }
            if ($PoolRoot) { $a += @('-PoolRoot', "`"$PoolRoot`"") }
            if ($i -lt $gameFreeN) { $a += '-GameFree' }
            $ps +=[pscustomobject]@{ P = (Start-Process -FilePath (Get-Process -Id $PID).Path -WindowStyle Hidden -PassThru -RedirectStandardOutput "$gl.stdout" -ArgumentList $a); Log = $gl; N = $i + 1 }
        }
        $badG = 0; $failedNets = @(); $infraG = 0
        foreach ($g in $ps) {
            $g.P.WaitForExit(); $code = $g.P.ExitCode; if ($code -ne 0) { $badG++ }
            Say ("GROUP {0} exit={1}; log {2}" -f $g.N, $code, $g.Log)
            $gtext = @(Get-Content -LiteralPath $g.Log -ErrorAction SilentlyContinue)
            if ($gtext.Count) { $gtext | Select-Object -Last ($Tail + 2) | ForEach-Object { Add-Content -LiteralPath $Out -Value ("      " + $_); Write-Output ("      " + $_) } }
            # (the group's own lines "[hh:mm:ss] ...", never a net's output echoed below them)
            $named = @($gtext | Where-Object { $_ -match '^\[\d\d:\d\d:\d\d\] FAILED NET: ' } | ForEach-Object { ($_ -split '\] FAILED NET: ', 2)[1].Trim() })
            $failedNets += $named
            # (a group that died before naming its nets: every net of it counts as failed, so a train's bisect never misses one)
            if ($code -ne 0 -and -not @($gtext | Where-Object { $_ -match '^\[\d\d:\d\d:\d\d\] (FAILED NET|NETS DONE): ' }).Count) { $failedNets += @($cmds[$g.N - 1] -split '\s+;;\s+' | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
            # a group that failed for a reason no net's verdict holds (a pool instance not given back, a STOP): the run fails, whatever the retries say
            if ($code -ne 0 -and ($named.Count -eq 0 -or @($gtext | Where-Object { $_ -match '^\[\d\d:\d\d:\d\d\] STOP' }).Count)) { $infraG++ }
        }
        Close-Run $failedNets $infraG "NETS DONE: $($ps.Count) groups, $badG with a non-zero exit"
    }
}
if (-not $script:preflown) {   # a plain -Run (and each group's own process)
    $Run = Expand-NetName $Run
    Say "RUN: $Run"
    Stop-ForNoGames @($Run)
    Invoke-Preflight @($Run); if (-not $script:preflightOk) { exit 1 }
    if ($Plan) { exit 0 }
}
# the game-free group: no game, so no slot (it starts at minute 0 beside the games); a net that names an instance is refused (fails closed)
if ($GameFree -and ($Run -match '\{I\}' -or $Run -match '(^|\s)-Instance\b')) { Say "STOP: -GameFree, but a net names a game instance: $Run"; exit 1 }
# the pool: this run borrows an instance when its nets need one ({I}) and none was named
$usePool = -not $GameFree -and $Run -match '\{I\}'
$poolNames = if ($Pool) { @($Pool -split '[,\s]+' | Where-Object { $_ }) } else { $script:FLGatePool }
$poolInstall = if ($PoolRoot) { $PoolRoot } else { Join-Path $mainRoot 'Install' }   # holds instances\<n>, gate_pool\<n>, Freelancer HD Edition
$template = $Run; $lease = $null
function HeldLanes {   # one entry per slot another run holds: its lane folder, or '?' when it cannot be read
    foreach ($i in 1..$MaxGames) {
        $p = Join-Path $slotDir "slot$i.lock"; if (-not (Test-Path -LiteralPath $p)) { continue }
        try { $h = [IO.File]::Open($p, 'Open', 'ReadWrite', 'Read'); $h.Close() }
        catch { try { $r = [IO.File]::Open($p, 'Open', 'Read', 'ReadWrite'); $sr = New-Object IO.StreamReader($r); $t = $sr.ReadToEnd(); $sr.Close(); if ($t.Trim()) { $t.Trim() } else { '?' } } catch { '?' } }
    }
}
# (the mutex name follows the slot folder, so a test with its own folder never queues behind the real one)
$mutexName = 'Global\FLvibedGameSlot' + $(if ($PSBoundParameters.ContainsKey('SlotDir')) { '_' + ($slotDir -replace '[^A-Za-z0-9]', '_') } else { '' })
$mutex = New-Object Threading.Mutex($false, $mutexName)
$slot = $null; $waited = 0; $poolBusy = 0; $leaseError = ''; $skipSaid = [Collections.Generic.HashSet[string]]::new()
while (-not $slot -and -not $GameFree) {
    try { [void]$mutex.WaitOne() } catch [Threading.AbandonedMutexException] { }
    try {
        $held = @(HeldLanes)
        $games = if ($NoLooseCheck) { @() } else { @(Get-Process Freelancer -ErrorAction SilentlyContinue | ForEach-Object { $_.Path } | Where-Object { $_ }) }
        $loose = @($games | Where-Object { $g = $_; -not ($held | Where-Object { $_ -ne '?' -and $g.StartsWith("$_\", [StringComparison]::OrdinalIgnoreCase) }) }).Count
        # (an alone retry: no other game and no other slot held, for up to -AloneWaitSec; then as any run)
        $cap = if ($Alone -and $waited -lt $AloneWaitSec) { 1 } else { $MaxGames }
        if ($held.Count + $loose -lt $cap) {
            # (the pool instance in the same turn of the mutex: a slot without an instance is not taken, so the cap and the pool stay one count)
            if ($usePool) {
                try { $lease = Enter-FLGateLease $slotDir $Lane (Join-Path $poolInstall 'gate_pool') $poolNames $registryFile }
                catch { $leaseError = "$($_.Exception.Message)" }
                foreach ($s in $script:FLGateSkipped) { if (-not $skipSaid.Contains($s)) { $null = $skipSaid.Add($s); Say "gate pool: instance $s reserved in $registryFile`: never lent while a lane holds it" } }
            }
            if ($usePool -and -not $lease) { $poolBusy++ }
            else {
                foreach ($i in 1..$MaxGames) { $p = Join-Path $slotDir "slot$i.lock"; try { $slot = [IO.File]::Open($p, 'OpenOrCreate', 'ReadWrite', 'Read'); break } catch { } }
                if ($slot) { $slot.SetLength(0); $b = [Text.Encoding]::UTF8.GetBytes($Lane); $slot.Write($b, 0, $b.Length); $slot.Flush() }
                elseif ($lease) { $lease.Handle.Close(); $lease = $null }
            }
        }
    } finally { $mutex.ReleaseMutex() }
    if ($leaseError) { Say "STOP: $leaseError; no net ran"; exit 1 }
    $reservedNow = @($script:FLGateSkipped | ForEach-Object { ($_ -split ' ', 2)[0] })
    if ($poolBusy -and -not @($poolNames | Where-Object { (Get-FLGateState (Join-Path $poolInstall "gate_pool\$_")) -notlike 'broken*' -and $reservedNow -notcontains $_ }).Count) {
        Say "STOP: every gate pool instance ($($poolNames -join ', ')) is out of the pool (broken: its state.txt under $(Join-Path $poolInstall 'gate_pool') says why; or reserved by a lane: $(if ($reservedNow) { $reservedNow -join ', ' } else { 'none' })); no net ran"; exit 1
    }
    if (-not $slot) { if ($waited % 300 -eq 0) { Say "waiting for a game slot ($($held.Count) slots held, $loose other games$(if ($usePool) { "; gate pool $($poolNames -join ', '): $(if ($poolBusy) { 'every instance lent, broken or running a game' } else { 'ok' })" }))" }; $poolBusy = 0; Start-Sleep $PollSec; $waited += $PollSec }
}
$ran = 0; $bad = 0; $failed = @(); $poolN = ''
try {
    if ($GameFree) { Say "game-free: no game slot taken; lane $Lane" } else { Say "slot taken after $waited s; lane $Lane" }
    if ($lease) {
        # the lent instance: made if it was never made, put back first if a run before died with it, then indexed and copied
        $poolN = $lease.N; $root = Join-Path $poolInstall "instances\$poolN"; $store = Join-Path $poolInstall "gate_pool\$poolN"
        $t0 = Get-Date
        if (-not (Test-Path -LiteralPath (Join-Path $root 'Freelancer HD Edition\EXE\Freelancer.exe'))) {
            if ($PoolRoot) { throw "pool instance $poolN has no game at $root (the test's -PoolRoot must hold it)" }
            $mk = @(& pwsh -NoProfile -NonInteractive -Command ". '$(Join-Path $Lane 'tools\test\fldata.ps1')'; New-FLInstance $poolN" 2>&1 | ForEach-Object { "$_" })
            if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath (Join-Path $root 'Freelancer HD Edition\EXE\Freelancer.exe'))) { throw "pool instance $poolN could not be made: $($mk | Select-Object -Last 2)" }
            Say "pool instance $poolN made (a hard-linked mirror of the test install)"
        }
        $st = Get-FLGateState $store
        if ($st -like 'lent*') {
            $rr = Restore-FLGateInstance $root $store $poolInstall (Join-Path $(if ($PoolRoot) { Join-Path $PoolRoot 'evidence' } else { Join-Path $mainRoot 'research\experience\gate_pool' }) ("${poolN}_recovered_" + (Get-Date -Format 'yyyyMMdd_HHmmss')))
            Say "pool instance ${poolN}: an earlier run died with it ($($st -replace "`t", ' ')): $(if ($rr.Ok) { $rr.Detail } else { "NOT restored: $($rr.Detail)" })"
            if (-not $rr.Ok) { throw "pool instance $poolN is broken now (out of the pool): run again to take another" }
        }
        $split = Split-FLGateLinks (Join-Path $root 'Freelancer HD Edition\EXE')
        if ($split) { Say "pool instance ${poolN}: $split linked file(s) in EXE\ made its own copies (a write in place would reach the test install through the link)" }
        $sv = Save-FLGateInstance $root $store $Lane
        $Run = $Run -replace '\{I\}', $poolN
        Say ("INSTANCE {0} lent by the gate pool ({1:N1} s: {2}); nets: {3}" -f $poolN, ((Get-Date) - $t0).TotalSeconds, $sv, $Run)
    }
    $tpls = @($template -split '\s+;;\s+' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
    $k = -1
    foreach ($c in ($Run -split '\s+;;\s+')) {
        $c = $c.Trim(); if (-not $c) { continue }
        $k++; $tpl = if ($k -lt $tpls.Count) { $tpls[$k] } else { $c }
        $script, $rest = $c -split '\s+', 2
        $full = Join-Path $Lane $script
        if (-not (Test-Path -LiteralPath $full)) { Say "MISSING $full"; $bad++; $failed += $tpl; continue }
        Say "START $c"; $t0 = Get-Date
        # (the child's exit code is passed on as it is: -Command alone would turn every non-zero exit into 1; a stale $LASTEXITCODE of a native call inside a script that ends well is ignored through $?)
        # (FLVIBED_RUN_UNIT: a unit net that only linked would pass having run nothing: build.cmd :unitrun)
        $o = & pwsh -NoProfile -Command "`$env:FLVIBED_RUN_UNIT = '1'; & '$full' $rest; if (`$?) { exit 0 } else { exit `$(if (`$LASTEXITCODE) { `$LASTEXITCODE } else { 1 }) }" *>&1 | Out-String -Stream
        $code = $LASTEXITCODE; $ran++; if ($code -ne 0) { $bad++; $failed += $tpl }
        Add-Content -LiteralPath ($Out + '.full') -Value (@("===== $c") + $o)
        Say ("END   {0}  exit={1}  {2:N1} min" -f $c, $code, ((Get-Date) - $t0).TotalMinutes)
        $o | Where-Object { $_ -and $_.Trim() } | Select-Object -Last $Tail | ForEach-Object { Add-Content -LiteralPath $Out -Value ("      " + $_); Write-Output ("      " + $_) }
    }
} catch { Say "STOP: $($_.Exception.Message)"; $bad++ }
finally {
    if ($lease) {
        try {
            # a game a net left running on the lent instance is this run's own: closed before the files go back
            # (one that ends by itself between the list and the stop is no error: Stop-FLGateGame; one that will not end keeps the instance
            # lent - never restored under a running game - and the next lease, which skips an instance with a game, puts it back later)
            foreach ($gp in @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -match ('\\Install\\instances\\' + [regex]::Escape($lease.N) + '\\') })) {
                Say "closing the game a net left on pool instance $($lease.N): $(Stop-FLGateGame $gp)"
            }
            if ((Get-FLGateState (Join-Path $poolInstall "gate_pool\$($lease.N)")) -like 'lent*') {
                $t0 = Get-Date
                $ev = Join-Path $(if ($PoolRoot) { Join-Path $PoolRoot 'evidence' } else { Join-Path $mainRoot 'research\experience\gate_pool' }) ("$($lease.N)_" + (Get-Date -Format 'yyyyMMdd_HHmmss'))
                $rr = Restore-FLGateInstance (Join-Path $poolInstall "instances\$($lease.N)") (Join-Path $poolInstall "gate_pool\$($lease.N)") $poolInstall $ev
                if ($rr.Ok) { Say ("INSTANCE {0} given back ({1:N1} s): {2}" -f $lease.N, ((Get-Date) - $t0).TotalSeconds, $rr.Detail) }
                else { Say "STOP: pool instance $($lease.N) NOT given back as it was: $($rr.Detail); it is out of the pool until a person looks (the nets' own verdicts above stand)"; $bad++ }
            }
        } catch { Say "STOP: pool instance $($lease.N) NOT given back: $($_.Exception.Message)"; $bad++ }
        finally { $lease.Handle.Close() }
    }
    if ($slot) { $slot.Close() }
}
# (the retries run after this run's slot and lease are given back; a group's own process leaves them to its parent)
Close-Run $failed ([Math]::Max(0, $bad - $failed.Count)) "NETS DONE: $ran ran, $bad with a non-zero exit or missing"
