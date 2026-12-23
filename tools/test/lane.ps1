# Parallel lanes: one git worktree per line of C++ work, beside the main checkout, each with its own branch, build\
# folder, build lock and game test instance, merged into main one at a time and removed after its merge (the maintainer,
# 12 Nov 2026). Lanes are made and removed ONLY with this tool (tools\test\README.md section 4, tools\README.md).
#
#   lane.ps1 new <name> -Instance <n> [-From <commit or branch, default main>] [-Owner <who>] [-Force]
#   lane.ps1 status
#   lane.ps1 sync <name>                    rebase lane/<name> on main (refuses uncommitted changes; stops on conflicts);
#                                           a verified lane whose sync brought in no build input (documents, game-net scripts,
#                                           PowerShell tools, the Claude harness only: Test-BuildInput) keeps its marker on the new tip;
#                                           so does one whose tip's tree differs in no build input from a tree verified before - its own
#                                           or main's tip, verified in the lane that merged it (Find-CarriedMarker; merge tries it too)
#   lane.ps1 verify <name> [-Passed 'nn_pages=<run folder>,hud_modules=<run folder>'] [-Owner <who>]
#                                           the per-change checks (the owner, 27 Nov 2026: "Too many checks"): the unit tests ONCE, the
#                                           build of what the diff changed (the release DLL for DLL inputs, the bench for the bench's
#                                           inputs: Get-VerifyPlan), the module, clock and wait lints, the decisions (with the bench: every
#                                           stored flight HUD model judged, flbench core --decisions), IN the lane on its tip; writes the marker
#                                           merge needs (.lane\verified\<commit>.json; a build or check the diff does not need is recorded
#                                           as skipped, with why). A diff with no build input (documents only) runs nothing.
#                                           It also prints a hint when the diff changes what reaches the graphics card (a proof pair owed)
#   lane.ps1 changes <name>                 what a player could notice in the lane's diff against main (tools\test\changes.py: settings,
#                                           numeric literals, new comparisons, player strings, new hooks; capped at 40 lines); verify
#                                           prints it first. The verifier marks each line "asked in the brief" or "unasked"; an
#                                           unasked one fails the unit (tools\ai\briefs\verifier.md)
#   lane.ps1 merge <name> [-Wide] [-WhatIf] fast-forwards main to the lane's verified, rebased tip; never pushes. When main moved only
#                                           in files the lane does not touch, merge rebases the lane itself and carries its marker (no new
#                                           verify; the owner, 27 Nov 2026: Invoke-DisjointRebase; -WhatIf then previews against the fork).
#                                           THE MERGE GATE (the maintainer, 4 Dec 2026: "Tests can WAIT!": verify only): the subject nets (bench
#                                           AND game) no record covers are OWED, not run: one row per net in ..\.flvibed\nets_owed.tsv (time,
#                                           lane, commit, base, net), written before main moves, run in a batch on main (nets.ps1 -Owed:
#                                           before any release or on the maintainer's word; Get-OwedRule). Refuses without the marker on that
#                                           very tip; a net a recorded nets.ps1 -Changed run (<lane>\.lane\nets\<commit>_*.json) passed on that
#                                           tip OR on an earlier tip of the lane that differs from it only by a rebase onto main (git
#                                           range-diff: the same commits, each "=": a sync forces no game rerun) OR output-equal to it
#                                           (a conflict resolution in C / C++ sources only, the nets' build outputs byte-identical with
#                                           stamps masked, this tip's own marker: Test-OutputEqual, audit 333_ W3); it prints which subject
#                                           nets stand and from which tip. The maintainer, 22 Nov 2026: "No more full nets runs. Enough. We do
#                                           them only when preparing the bench to take over." -Wide (the bench takeover only): every net of
#                                           the WIDE set must have passed on exactly this tip, as before
#                                           (the merge train or a nets.ps1 -Changed run on the tip). An UNMAPPED path in the diff
#                                           (no rule of tools\test\nets_reach.psd1 holds it) stops merge and train, -Wide too, until its
#                                           map line is written: it no longer means the full gate (the interim merge rule of 22 Nov
#                                           2026, tools\test\README.md section 3 point 4). verify runs no net (point 5).
#                                           FEATURES FIRST (the maintainer's override, 6 Dec 2026): while ..\.flvibed\features_first.flag
#                                           exists, verify runs the release + bench builds and the three lints (the lints again since his card of
#                                           9 Dec 2026) and the decisions (the lead, 10 Dec 2026: the bench plan), no unit test, and merge
#                                           needs that marker only (Test-FeaturesFirst).
#                                           A WAIVER (point 7; the driver writes <lane>\.lane\waivers\<name>.json: Test-Waiver below) stands
#                                           for missing subject nets of a change provably inert unless a test-only switch is on, with a
#                                           short check that passed; never for the marker, the lints, an unmapped path, nor under -Wide;
#                                           merge and train print it and copy it into ..\.flvibed\lane_waivers\ (the merge record).
#                                           Its second kind, "equal-swap" (the maintainer, 22 Nov 2026: "Prove equal, short check"): every
#                                           changed line replaces a call by a named equivalent of the waiver's swap table (each with the
#                                           test that proves it equal) or is a named ignored path / line; merge reads the diff again and
#                                           refuses the waiver on any other change.
#   lane.ps1 swapcheck <name> -Waiver <file> the equal-swap check of the lane's tip against main with that waiver's 'swaps' and 'ignored':
#                                           the report (every swap, every ignored path and line and why, every finding) into
#                                           .lane\swapcheck\<tip8>.txt, the waiver's swap_check.log; exit 1 on a finding
#   lane.ps1 remove <name> [-KeepBranch] [-Abandon] [-KeepScratch <folder> | -DiscardScratch] [-KillReaders] [-WhatIf]
#                                           a refusal names each holder (pid + command line); -KillReaders ends only tail.exe /
#                                           Get-Content readers (never RPCS3, Ghidra, java). NEVER pipe lane.ps1 into Select-Object -First
#                                           (a closed pipe kills it partway: a half-made lane stays registered as "creating")
#   lane.ps1 adopt <name> -Instance <n>     re-registers a lane worktree whose registry entry was lost, or finishes one left
#                                           in state 'creating' by a cut-off 'new' (same instance)
#   lane.ps1 train <a,b,...> [-Wide] [-WhatIf] [-NoRetrain]
#                                           the merge train (audit 292_ P3, 297_): verified lanes (at most 4) onto one branch, main
#                                           fast-forwarded only on a pass. By default (22 Nov 2026, the maintainer's word above) NO wide set:
#                                           each lane must pass merge's own check (its marker, its subject nets on its tip or a rebase-
#                                           equal earlier one), the lanes are taken in order (a conflict drops that lane, named), lane.ps1
#                                           verify runs on the train tip, and main moves to it. -Wide (the bench takeover only): the WIDE
#                                           set once on the train, as follows. A train worktree (a lane with no instance
#                                           of its own: its nets borrow the gate pool) takes each lane's commits in order (a conflict drops
#                                           that lane, named); then lane.ps1 verify on the train tip, the bench build and nets.ps1 -Changed
#                                           against main (the union of every lane's reach, never narrowed). Pass: main = the train tip,
#                                           each lane's branch moved to its own commit in the train (merged), the train worktree removed
#                                           (its scratch kept in research\experience\trains\; its helpers waited for, never killed). A net that
#                                           fails runs once more alone (nets.ps1, unit P5): passed alone = a FLAKE, nobody named. Fail (twice):
#                                           each failing net bisected on its own over main and the train's prefixes names the lane at the
#                                           first prefix where it fails (ledger "train failed"); it drops out and the rest train again
#                                           (-NoRetrain stops instead). Nobody is named for a failure main already has, nor for one that is
#                                           no net's verdict (both stop the train). -WhatIf runs everything but moves neither main nor a
#                                           lane and writes no ledger line. -GateArgs: extra nets.ps1
#                                           arguments (train_selftest.ps1's fake slots and pool). One background command; its log is the
#                                           train worktree's scratch\train.log, then research\experience\trains\<train>\
#   (merge and remove append one line to ..\.flvibed\lane_ledger.tsv - merged / kept / abandoned / removed: the
#   lanes' record; a dead lane goes with -Abandon so the ledger says so)
#
# A lane is the worktree ..\FLvibed-lane-<name> on the branch lane/<name>. It holds:
#   - junctions to main's git-ignored shared folders ($Shared below: the test install, the reference data, the saves, the
#     Python venv, the evidence folders), never to a tracked path (research\experience\legs\legs.tsv is tracked, so the
#     folders inside research\experience are linked one by one, legs\ excepted);
#   - its own build\ (build\sdl3 copied from main: no SDL3 rebuild) and build lock (tools\build\buildlock.ps1: a linked
#     worktree locks its own folder only, so lanes build beside main and each other);
#   - scratch\ (the worker's scratch files) and .lane\ (this tool's markers and logs), both git-ignored;
#   - a game instance reserved in ..\.flvibed\lanes.json (deploy.ps1 refuses a start there from any other checkout, and a
#     lane's start anywhere else).
# Safety: nothing is ever deleted recursively through a reparse point. remove takes every reparse point under the
# worktree out first, one by one and non-recursively ([IO.Directory]::Delete(path, $false) removes the link only), and
# compares each target's file list before and after; then git worktree remove. The main checkout and
# ..\FLvibed-public (the published clone) are refused everywhere; git worktree list and the registry must agree.
# Exit code: 0 done, 1 refused or failed (the line starting REFUSED / FAILED says why).
param([Parameter(Position = 0)][string]$Command = 'status', [Parameter(Position = 1)]$Name = '',
      [string]$Instance = '', [string]$From = 'main', [string]$Owner = '', [switch]$Force,
      [switch]$KeepBranch, [switch]$Abandon, [string]$KeepScratch = '', [switch]$DiscardScratch, [switch]$WhatIf,
      [string]$Passed = '', [switch]$KillReaders, [string[]]$GateArgs = @(), [switch]$NoRetrain, [switch]$Wide, [string]$Waiver = '')
$ErrorActionPreference = 'Stop'
trap { Write-Host "FAILED: $($_.Exception.Message) (lane.ps1 line $($_.InvocationInfo.ScriptLineNumber))"; exit 1 }
# (train a,b from PowerShell arrives as an array: the lanes' list; every other command takes one name)
if ($Name -is [array]) { if ($Command -eq 'train') { $Name = @($Name) -join ',' } else { Write-Host "REFUSED: '$Command' takes one lane name, not a list"; exit 1 } }
$Name = "$Name"

# ---------------------------------------------------------------- where things are
$Here = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent                 # the checkout this copy sits in (main or a lane)
$gitCommon = (& git.exe -C $Here rev-parse --path-format=absolute --git-common-dir 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $gitCommon) { Write-Host "FAILED: $Here is not a git checkout"; exit 1 }
$Main = [IO.Path]::GetFullPath((Split-Path ([IO.Path]::GetFullPath("$gitCommon")) -Parent)).TrimEnd('\')
$EnvDir = Split-Path $Main -Parent
$Export = Join-Path $EnvDir 'FLvibed-public'          # (the published clone; FLvibed-0.1-export until 25 Nov 2026)
# the project's local state (CONTRIBUTING.md "Local state"): $env:FLVIBED_STATE_DIR, else <environment>\.flvibed\ (from $EnvDir at
# each call: the selftests point $EnvDir at a throw-away environment)
function StateDir { if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path $EnvDir '.flvibed' } }
$Registry = Join-Path (StateDir) 'lanes.json'
# The maintainer's override of 6 Dec 2026 (<state>\features_first.flag, his words in it): while the file exists verify runs the release
# and bench builds and the three lints (back since his card of 9 Dec 2026: "Yes, only these three"; no unit test), and since 10 Dec
# the decisions (the lead's: each frame of the flight HUD judged by the maintainer's own rows, seconds on the bench just built), and
# merge needs that marker only (no nets record, no owed batch, no waiver). Get-MarkerNeed is the one list of what a marker must hold
function Test-FeaturesFirst { Test-Path -LiteralPath (Join-Path (StateDir) 'features_first.flag') -PathType Leaf }
function Get-MarkerNeed([bool]$FeaturesFirst = (Test-FeaturesFirst)) { $(if ($FeaturesFirst) { 'release', 'bench' } else { 'unit', 'release' }), 'decisions', 'module_lint', 'clock_lint', 'wait_lint' | ForEach-Object { $_ } }
$MainBranch = 'main'
$NeverInstances = @('1', '2', '3', '6', '7', '22', 'v11nightly')   # the maintainer's: never a lane's (6: the maintainer's multiplayer test saves, SAVE\mptest; 19 Nov 2026)
. (Join-Path $PSScriptRoot 'gatepool.ps1')   # the gate pool's instances (41-44): never a lane's either; status shows their leases
# The shared, git-ignored folders a lane links to main's (what the build, the unit tests, deploy.ps1, the harness,
# tests\game\nn_pages.ps1 and tools\test\module_lint.py read; checked 12 Nov 2026). Plus every folder
# inside research\experience but legs\ (added in New-Lane).
$Shared = @(
    'Install',              # the test install and its instances: deploy, the harness, the unit tests' data tests
    'research\game\Vanilla',     # vanilla 1.1 data: tests\unit\ini_test.cpp, universe_test.cpp
    'research\repos',       # reference repositories; the SDL3 source when build\sdl3's cache misses
    'research\saves',       # fixture and checkpoint saves (flleg, flsweep), the scene-save archive the harness writes
    'research\tools',       # the Python venv (module_lint, splits); deploy parses research\tools\*.ps1
    'research\evidence',    # research evidence tests and notes cite
    'research\game\disasm'       # tools\research\dis.ps1
)
# Build output a removal may delete without asking (recreatable); anything else ignored and not linked is the lane's own
$OutputRx = '^build\\(dev|release|test|sigtool|sdl3|mptest|flhook|bench)\\|^build\\setup\\(?!test\\)|(^|\\)__pycache__\\'

# ---------------------------------------------------------------- small helpers
function Say([string]$s) { Write-Host $s }
function Fail([string]$s) { Write-Host "REFUSED: $s"; exit 1 }
function Full([string]$p) { [IO.Path]::GetFullPath($p).TrimEnd('\') }
# a relative path against $root (FLvibed's root); an absolute one stays as it is
function Resolve-KeepScratch([string]$p, [string]$root) {
    if ([IO.Path]::IsPathRooted($p)) { return (Full $p) }
    Full (Join-Path $root $p)
}
# A path is in a folder when it IS the folder or lies below it: a path boundary, never a bare prefix (..\FLvibed-lane-fixes3
# starts with ..\FLvibed-lane-fixes: `remove fixes` was refused for fixes3's game, 13 Nov 2026). Case-insensitive.
function Test-InFolder([string]$path, [string]$folder) {
    $f = $folder.TrimEnd('\')
    $path -ieq $f -or $path.StartsWith("$f\", [StringComparison]::OrdinalIgnoreCase)
}
# The same for a command line: the folder appears followed by a separator, a quote, a space or the end
function Test-CommandLineInFolder([string]$cmd, [string]$folder) {
    $cmd -match ('(?i)' + [regex]::Escape($folder.TrimEnd('\')) + '(?=\z|[\\/"''\s])')
}
# git in a folder; output as strings, exit code in $script:GitCode (a stderr line never throws here). Long paths on (a
# 327-character path stopped git worktree remove half-way, the breaker's test 12 Nov 2026) and paths unquoted (a quoted
# "\303\274" name was not found, so an untracked file missed the -Abandon stash)
function GitIn {
    $dir = $args[0]; $rest = @($args | Select-Object -Skip 1)
    $ErrorActionPreference = 'Continue'
    $out = @(& git.exe -c core.longpaths=true -c core.quotepath=false -C $dir @rest 2>&1 | ForEach-Object { "$_" })
    $script:GitCode = $LASTEXITCODE
    $out
}
function LanePath([string]$n) { Full (Join-Path $EnvDir "FLvibed-lane-$n") }
function Assert-Name([string]$n) {
    # (\z: $ also matches before a final newline - a name "brk`n" passed and left a ghost entry)
    if ($n -cnotmatch '^[a-z0-9][a-z0-9-]{0,23}\z') { Fail "lane name '$n': lower-case letters, digits and '-', at most 24 characters" }
}
function Assert-LanePath([string]$p) {
    $f = Full $p
    if ($f -ieq $Main) { Fail "$f is the main checkout" }
    if ($f -ieq (Full $Export)) { Fail "$f is the published clone" }
    if ((Split-Path $f -Parent) -ine (Full $EnvDir) -or (Split-Path $f -Leaf) -notmatch '^FLvibed-lane-[a-z0-9][a-z0-9-]*$') {
        Fail "$f is not a lane folder (..\FLvibed-lane-<name> beside the main checkout)"
    }
    if ((Test-Path -LiteralPath $f) -and ((Get-Item -LiteralPath $f -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        Fail "$f is itself a reparse point"
    }
}
function Assert-Instance([string]$n) {
    if ($NeverInstances -contains $n -or ($n -match '^[0-9]{1,2}\z' -and $NeverInstances -contains "$([int]$n)")) { Fail "instance $n is never to be used (the maintainer's: $($NeverInstances -join ', '))" }
    if (Get-FLGatePoolName $n) { Fail "instance $n is the gate pool's ($($script:FLGatePool -join ', '), tools\test\gatepool.ps1): nets.ps1 lends it per run; a lane never reserves one" }
    if ($n -match '^[0-9]{1,2}\z' -and $script:FLToolInstances.Contains("$([int]$n)")) { Fail "instance $n is $($script:FLToolInstances["$([int]$n)"])'s (tools\test\gatepool.ps1 FLToolInstances): a lane never reserves it" }
    if ($n -notmatch '^[0-9]{1,2}\z' -or [int]$n -lt 1 -or [int]$n -gt 99) { Fail "instance '$n': lanes use numbered instances 1-99 (the main install and the prepared named instances are not lane instances)" }
}
# every file under a folder, as full paths, never entering a reparse point
function New-WalkOptions { $o = [IO.EnumerationOptions]::new(); $o.RecurseSubdirectories = $true; $o.AttributesToSkip = [IO.FileAttributes]::ReparsePoint; $o.IgnoreInaccessible = $true; $o }
# every reparse point (folder or file) under a folder, found without entering any
function Get-ReparsePoints([string]$dir) {
    $found = [Collections.Generic.List[IO.FileSystemInfo]]::new()
    $stack = [Collections.Generic.Stack[string]]::new(); $stack.Push($dir)
    # (an unreadable folder throws: a link inside it would go unseen, and git worktree remove would meet it)
    $o = [IO.EnumerationOptions]::new(); $o.AttributesToSkip = 0; $o.IgnoreInaccessible = $false
    while ($stack.Count) {
        foreach ($e in [IO.DirectoryInfo]::new($stack.Pop()).EnumerateFileSystemInfos('*', $o)) {
            if ($e.Attributes -band [IO.FileAttributes]::ReparsePoint) { $found.Add($e) }
            elseif ($e -is [IO.DirectoryInfo]) { $stack.Push($e.FullName) }
        }
    }
    $found   # (unrolled: callers wrap the call in @())
}
# Every file of a folder (relative paths, a set) and the files of one set missing from another, for remove's proof that no link
# target lost a file. The same walk in compiled code (22 Nov 2026, audit 333_ W1: the script loop and pipeline took ~15 s for the
# test install's 372 K files, ~60 s for the 1.46 M files of a lane's 32 targets, the walk itself 3 s): the same files, the same
# comparison, every target, every file. Compiled once per run; if it cannot be, the script loop (the same result, slower).
function Get-SnapHelper {
    if ($null -eq $script:SnapHelper) {
        $script:SnapHelper = $false
        try {
            if (-not ('FLvibedLaneSnap' -as [type])) {
                Add-Type -ErrorAction Stop -TypeDefinition @'
using System; using System.IO; using System.Collections.Generic;
public static class FLvibedLaneSnap {
    public static HashSet<string> Snapshot(string dir) {
        var o = new EnumerationOptions { RecurseSubdirectories = true, AttributesToSkip = FileAttributes.ReparsePoint, IgnoreInaccessible = true };
        var set = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var f in Directory.EnumerateFiles(dir, "*", o)) set.Add(f.Substring(dir.Length));
        return set;
    }
    public static string[] Missing(HashSet<string> before, HashSet<string> after) {
        var l = new List<string>();
        foreach (var s in before) if (!after.Contains(s)) l.Add(s);
        return l.ToArray();
    }
}
'@
            }
            $script:SnapHelper = $true
        } catch { $script:SnapHelper = $false }
    }
    $script:SnapHelper
}
function Get-Snapshot([string]$dir, [switch]$Script) {
    if (-not $Script -and (Get-SnapHelper)) { return , ([FLvibedLaneSnap]::Snapshot($dir)) }
    $set = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($f in [IO.Directory]::EnumerateFiles($dir, '*', (New-WalkOptions))) { $null = $set.Add($f.Substring($dir.Length)) }
    , $set
}
function Get-MissingFiles($Before, $After, [switch]$Script) {
    # (the names, unrolled: callers wrap the call in @())
    if (-not $Script -and (Get-SnapHelper)) { return [FLvibedLaneSnap]::Missing($Before, $After) }
    $Before | Where-Object { -not $After.Contains($_) }
}
# Files other sessions' running tests make and delete themselves in the shared folders, by the full path (the one list; 22 Nov 2026:
# remove stopped on "N files gone from the link targets" while other lanes' games ran): the subtitle grabber's frames
# (instances\<n>\...\EXE\grab\f*.bmp) and the screen sampler's frames and stop files (research\experience\shots\). A file gone from
# these is not counted against the removal; it is still named. Anything else gone still counts (a delete through a link would take more).
function Test-TransientFile([string]$path) {
    $transientRx = @(
        '\\Install\\instances\\[^\\]+\\.+\\EXE\\grab\\f[^\\]*\.bmp$'
        '\\research\\experience\\shots\\'
    )
    foreach ($rx in $transientRx) { if ($path -match $rx) { return $true } }
    $false
}
# The same file lists from the Everything index (voidtools' es.exe; the maintainer, 5 Dec 2026: "Don't try to index or remove a
# large number of files and folders at once ... Use Everything"): its export of a folder's files is the walk's list without reading
# the disk (Install's 659 K files: export 0.2 s; lane holoprox's 33 targets, 1.3 M files, walked twice per removal). Fails closed
# to the walk: no es.exe ($env:FLVIBED_ES_EXE names another, 'none' none), an error, a timeout, a folder the index does not hold as
# the disk does, or an index that has not caught up. Cross-check 5 Dec 2026: each of 11 main targets, es.exe's count = the walk's
# (Install 659318 = 659318; misc 120 = 120), and Install's exported list = the walked set (SetEquals); a non-ASCII path round-trips.
function Get-EsExe {
    if ($null -eq $script:EsExe) {
        $c = if ($env:FLVIBED_ES_EXE) { $env:FLVIBED_ES_EXE } else { "$(@(Get-Command es.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source)" }
        $script:EsExe = if ($c -and $c -ne 'none' -and (Test-Path -LiteralPath $c -PathType Leaf)) { $c } else { '' }
    }
    $script:EsExe
}
# es.exe's exit code and output (trimmed), or $null: no es.exe, it did not start, or it ran past the deadline (killed: a journal
# query ran on past 120 s in the 5 Dec trial)
function Invoke-Es([string[]]$Argv, [int]$TimeoutMs = 60000) {
    $exe = Get-EsExe
    if (-not $exe) { return $null }
    try {
        $psi = [Diagnostics.ProcessStartInfo]::new($exe)
        foreach ($a in $Argv) { $psi.ArgumentList.Add($a) }
        $psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true; $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true
        $p = [Diagnostics.Process]::Start($psi)
        $out = $p.StandardOutput.ReadToEndAsync(); $null = $p.StandardError.ReadToEndAsync()
        if (-not $p.WaitForExit($TimeoutMs)) { try { $p.Kill($true) } catch { }; return $null }
        $null = $p.WaitForExit(5000)
        [pscustomobject]@{ Code = $p.ExitCode; Out = "$($out.Result)".Trim() }
    } catch { $null }
}
# True once the index holds every change made on $Near's volume before the call. The index follows the volume's change journal
# about 1 s behind (5 Dec 2026: a new file seen after 0.16-1.0 s), in the journal's order: a file written now and seen in the index
# means every earlier change (a delete through a link) is in it too. $false: no es.exe, an error, or not seen within $TimeoutS.
function Sync-EsIndex([string]$Near, [int]$TimeoutS = 15) {
    if (-not (Get-EsExe)) { return $false }
    $name = ".lane_es_sync_$([Guid]::NewGuid().ToString('N')).tmp"
    $f = Join-Path $Near $name
    try {
        [IO.File]::WriteAllText($f, 'x')
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt $TimeoutS) {
            $r = Invoke-Es @('-get-result-count', '-path', $Near, "wfn:$name") 10000
            if (-not $r -or $r.Code) { return $false }
            if ($r.Out -eq '1') { return $true }
            Start-Sleep -Milliseconds 100
        }
        $false
    } catch { $false } finally { try { [IO.File]::Delete($f) } catch { } }
}
# Folders' files as Get-Snapshot gives them (paths below each folder, a set), from the index, all in two es.exe calls (the files and
# the folders below the folders' common parent: one call per folder cost ~0.15 s each, 37 targets 8.6 s against the walk's 5.6 s).
# -> @{ <folder> = set } for each folder the index can answer for: its own entries (one listing, no walk) must be the index's, both
# exports must run, every line must lie in the common parent; any other folder is left out (walked by the caller). Call Sync-EsIndex
# first. (Neither enters a reparse point: the index holds no files behind a junction.) A common parent that is a drive's root: none.
function Get-EsLists([string[]]$Dirs, [string]$TmpDir = [IO.Path]::GetTempPath()) {
    $res = @{}
    if (-not (Get-EsExe) -or -not $Dirs.Count) { return $res }
    try {
        if (-not ('FLvibedLaneEsList' -as [type])) {
            Add-Type -ErrorAction Stop -TypeDefinition @'
using System; using System.IO; using System.Text; using System.Collections.Generic;
public static class FLvibedLaneEsList {
    // files / folders: es.exe's text exports below root; per folder of dirs: its files ("\a\b.txt") and its own entries' number
    public static bool Read(string files, string folders, string root, string[] dirs, Dictionary<string, HashSet<string>> sets, Dictionary<string, int> tops) {
        // (the folders by length: an ancestor is compared in place, no string made for it - 2.0 s for main's 1.3 M lines otherwise)
        var byLen = new Dictionary<int, List<string>>();
        foreach (var d in dirs) {
            sets[d] = new HashSet<string>(StringComparer.OrdinalIgnoreCase); tops[d] = 0;
            List<string> l; if (!byLen.TryGetValue(d.Length, out l)) byLen[d.Length] = l = new List<string>(); l.Add(d);
        }
        var pre = root + "\\";
        foreach (var list in new[] { files, folders }) {
            bool isFiles = list == files;
            foreach (var raw in File.ReadLines(list, Encoding.UTF8)) {
                if (raw.Length == 0) continue;
                var line = raw.TrimEnd('\\');
                if (!line.StartsWith(pre, StringComparison.OrdinalIgnoreCase)) return false;
                bool parent = true;
                for (int i = line.LastIndexOf('\\'); i >= root.Length; i = line.LastIndexOf('\\', i - 1)) {
                    List<string> same;
                    if (byLen.TryGetValue(i, out same))
                        foreach (var d in same)
                            if (string.Compare(line, 0, d, 0, i, StringComparison.OrdinalIgnoreCase) == 0) { if (isFiles) sets[d].Add(line.Substring(i)); if (parent) tops[d]++; }
                    parent = false;
                }
            }
        }
        return true;
    }
    // up to max of the set's files, spread over it, must be on the disk
    public static bool OnDisk(string dir, HashSet<string> set, int max) {
        int step = Math.Max(1, set.Count / Math.Max(1, max)), i = 0;
        foreach (var rel in set) if (i++ % step == 0 && !File.Exists(dir + rel)) return false;
        return true;
    }
}
'@
        }
        $Dirs = @($Dirs | ForEach-Object { $_.TrimEnd('\') } | Select-Object -Unique)
        $root = $Dirs[0]
        while ($root -and @($Dirs | Where-Object { $_ -ine $root -and -not $_.StartsWith("$root\", [StringComparison]::OrdinalIgnoreCase) }).Count) { $root = Split-Path $root -Parent }
        if (-not $root -or $root.TrimEnd('\').Length -le 2) { return $res }
        $root = $root.TrimEnd('\')
        $g = [Guid]::NewGuid().ToString('N'); $ff = Join-Path $TmpDir "lane_es_${g}_files.txt"; $fd = Join-Path $TmpDir "lane_es_${g}_folders.txt"
        try {
            $r1 = Invoke-Es @('/a-d', '-path', $root, '-export-txt', $ff) 300000
            $r2 = Invoke-Es @('/ad', '-path', $root, '-export-txt', $fd) 300000
            if (-not $r1 -or $r1.Code -or -not $r2 -or $r2.Code -or -not (Test-Path -LiteralPath $ff -PathType Leaf) -or -not (Test-Path -LiteralPath $fd -PathType Leaf)) { return $res }
            $sets = [Collections.Generic.Dictionary[string, Collections.Generic.HashSet[string]]]::new([StringComparer]::OrdinalIgnoreCase)
            $tops = [Collections.Generic.Dictionary[string, int]]::new([StringComparer]::OrdinalIgnoreCase)
            if (-not [FLvibedLaneEsList]::Read($ff, $fd, $root, [string[]]$Dirs, $sets, $tops)) { return $res }
            # (and 256 of its files on the disk: a list from an index behind a delete through a link - what the proof is for - would
            # name files that are gone. The sync makes that unlikely; one selftest run of eight, 5 Dec 2026, saw a round fail it)
            foreach ($d in $Dirs) {
                if ($tops[$d] -eq @([IO.Directory]::EnumerateFileSystemEntries($d)).Count -and [FLvibedLaneEsList]::OnDisk($d, $sets[$d], 256)) { $res[$d] = $sets[$d] }
            }
        } finally { foreach ($f in $ff, $fd) { try { [IO.File]::Delete($f) } catch { } } }
    } catch { }
    $res
}
# One folder's (Get-EsLists): the set, or $null
function Get-EsSnapshot([string]$dir) { $l = Get-EsLists @($dir); $k = $dir.TrimEnd('\'); if ($l.ContainsKey($k)) { , $l[$k] } else { $null } }
# The link targets' file lists for remove: those in $Indexed (the caller synced the index) from the index where it can answer, every
# other walked. -> @{ Sets = @{ <folder> = set }; How = @{ <folder> = 'index' | 'walk' } }
function Get-TargetLists([string[]]$Dirs, [string[]]$Indexed = @()) {
    $ix = if ($Indexed.Count) { Get-EsLists $Indexed } else { @{} }
    $sets = [ordered]@{}; $how = @{}
    foreach ($d in $Dirs) {
        if ($ix.ContainsKey($d.TrimEnd('\'))) { $sets[$d] = $ix[$d.TrimEnd('\')]; $how[$d] = 'index' } else { $sets[$d] = Get-Snapshot $d; $how[$d] = 'walk' }
    }
    @{ Sets = $sets; How = $how }
}
function Get-TreeBytes([string]$dir) {
    # (the plan's size only: from the index when it knows the folder, else counted)
    # (a size the index does not know yet reads 18446744073709551615, -1 unsigned: not a long, counted instead)
    $r = Invoke-Es @('-get-total-size', '/a-d', '-path', $dir.TrimEnd('\'))
    $n = [long]0
    if ($r -and -not $r.Code -and [long]::TryParse($r.Out, [ref]$n) -and $n -gt 0) { return $n }
    $b = [long]0
    foreach ($f in [IO.DirectoryInfo]::new($dir).EnumerateFiles('*', (New-WalkOptions))) { $b += $f.Length }
    $b
}
# copies a folder (no reparse point inside it allowed) and returns the number of files
function Copy-Tree([string]$from, [string]$to) {
    $rp = @(Get-ReparsePoints $from)
    if ($rp.Count) { Fail "will not copy ${from}: it holds a reparse point ($($rp[0].FullName))" }
    $n = 0
    foreach ($f in [IO.Directory]::EnumerateFiles($from, '*', (New-WalkOptions))) {
        $dst = $to + $f.Substring($from.Length)
        $null = [IO.Directory]::CreateDirectory((Split-Path $dst -Parent))
        [IO.File]::Copy($f, $dst, $false); $n++
    }
    $n
}
# remove -Abandon's copy of the commits main lacks, before the branch goes: one patch per commit (to read and apply) and a git
# bundle of the whole branch (to restore it exactly: format-patch writes no patch for a merge commit, so lane holoprox's 65
# commits, one a merge, gave 64 patches and stopped the removal, 5 Dec 2026). '' when both are complete, else what failed.
function Save-LaneCommits([string]$Repo, [string]$Stash, [string]$Branch, [string]$Base) {
    $o = GitIn $Repo format-patch --quiet -o $Stash "$Base..$Branch"
    if ($script:GitCode) { return "git format-patch: $($o -join ' ')" }
    $want = "$(@(GitIn $Repo rev-list --count --no-merges "$Base..$Branch")[0])".Trim()
    if ($script:GitCode -or $want -notmatch '^\d+$') { return "git rev-list --count: $want" }
    $have = @(Get-ChildItem -LiteralPath $Stash -Filter '*.patch' -File).Count
    if ($have -ne [int]$want) { return "$Stash holds $have patch(es), not the $want of the commits that are no merge" }
    $tip = "$(@(GitIn $Repo rev-parse --verify "$Branch^{commit}")[0])".Trim()
    if ($script:GitCode) { return "git rev-parse ${Branch}: $tip" }
    $bundle = Join-Path $Stash 'branch.bundle'
    $o = GitIn $Repo bundle create --quiet $bundle $Branch "^$Base"
    if ($script:GitCode) { return "git bundle create: $($o -join ' ')" }
    $o = GitIn $Repo bundle verify --quiet $bundle
    if ($script:GitCode) { return "git bundle verify: $($o -join ' ')" }
    $heads = @(GitIn $Repo bundle list-heads $bundle)
    if ($script:GitCode -or -not @($heads | Where-Object { $_ -like "$tip *" }).Count) { return "the bundle does not hold $Branch at $tip ($($heads -join '; '))" }
    ''
}
# The build lock's name for a checkout: tools\build\buildlock.ps1 Get-FLBuildMutexName says the same (keep the two equal)
function Get-BuildMutexName([string]$root) {
    $h = [Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes((Full $root).ToLowerInvariant()))
    'Global\FLvibedBuild_' + ([BitConverter]::ToString($h, 0, 6) -replace '-', '')
}
# (the unit builds take a lock each beside the checkout's: tools\build\buildlock.ps1 $UnitLockTargets, keep the two equal; a build runs when any is held)
$UnitLockTargets = 'test', 'testasan', 'testubsan', 'test64'
function Test-BuildRunning([string]$root) {
    $base = Get-BuildMutexName $root
    foreach ($name in @($base) + @($UnitLockTargets | ForEach-Object { "${base}_$_" })) {
        $m = [Threading.Mutex]::new($false, $name)
        try {
            $free = $false
            try { $free = $m.WaitOne(0) } catch [Threading.AbandonedMutexException] { $free = $true }
            if ($free) { $m.ReleaseMutex() }
            if (-not $free) { return $true }
        } finally { $m.Dispose() }
    }
    $false
}
# The lane's bench build folder seeded from main's (9 Dec 2026: every lane paid a whole bench build, 62-112 s, after each new and
# sync): tools\build\benchinc.ps1 -Seed copies each of main's bench objects whose stamp holds against the LANE's files (the source's
# and every header's content hash; the object's own hash checked after the copy), so the lane's next bench build compiles only its
# own differences. Under both build locks: main's taken only when free (a main build running: not seeded, said), the lane's
# waited for up to 2 minutes. Never fails the lane step: a seed that does not happen costs build time only.
function Copy-BenchSeed($L) {
    $tool = Join-Path (Split-Path $PSScriptRoot -Parent) 'build\benchinc.ps1'
    if (-not (Test-Path -LiteralPath $tool)) { return }
    if (-not (Test-Path -LiteralPath (Join-Path $Main 'build\bench\obj\stamps')) -and -not (Test-Path -LiteralPath (Join-Path $Main 'build\bench\core\obj\stamps'))) {
        Say '  bench objects: main has no stamped bench build yet (its next bench build makes one): not seeded'; return
    }
    $mm = [Threading.Mutex]::new($false, 'Global\FLvibedBuild')
    $lm = [Threading.Mutex]::new($false, (Get-BuildMutexName $L.Path))
    $haveM = $false; $haveL = $false
    try {
        try { $haveM = $mm.WaitOne(0) } catch [Threading.AbandonedMutexException] { $haveM = $true }
        if (-not $haveM) { Say '  bench objects: main is building: not seeded (the lane builds them itself)'; return }
        try { $haveL = $lm.WaitOne(120000) } catch [Threading.AbandonedMutexException] { $haveL = $true }
        if (-not $haveL) { Say '  bench objects: the lane was building for 2 minutes: not seeded'; return }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $out = @(& $tool -Seed -From $Main -Root $L.Path 2>&1 | ForEach-Object { "$_" })
        Say "  $($out -join ' ') ($([int]$sw.Elapsed.TotalSeconds) s)"
    } catch {
        Say "  bench objects: not seeded ($($_.Exception.Message))"
    } finally {
        if ($haveL) { $lm.ReleaseMutex() }
        if ($haveM) { $mm.ReleaseMutex() }
        $lm.Dispose(); $mm.Dispose()
    }
}

# ---------------------------------------------------------------- processes and instances
function Get-Ancestors {
    $all = @{}; foreach ($p in Get-CimInstance Win32_Process) { $all[[int]$p.ProcessId] = [int]$p.ParentProcessId }
    $ids = [Collections.Generic.HashSet[int]]::new(); $id = $PID
    while ($id -and $all.ContainsKey($id) -and $ids.Add($id)) { $id = $all[$id] }
    , $ids
}
# Freelancer.exe processes of instance <n>, started from ANY checkout (a game started through a lane's Install junction
# reports the junction's path: tested 12 Nov 2026)
function Get-InstanceGames([string]$n) {
    $rx = '\\Install\\instances\\' + [regex]::Escape($n) + '\\Freelancer HD Edition\\EXE\\Freelancer\.exe$'
    @(Get-CimInstance Win32_Process -Filter "Name='Freelancer.exe'" | Where-Object { $_.ExecutablePath -match $rx })
}
# processes whose image or command line lies in the worktree (a game, a build's cmd, a test script), not this one's
function Get-LaneProcesses([string]$p) {
    $mine = Get-Ancestors
    @(Get-CimInstance Win32_Process | Where-Object {
        -not $mine.Contains([int]$_.ProcessId) -and (
            ($_.ExecutablePath -and (Test-InFolder $_.ExecutablePath $p)) -or
            ($_.CommandLine -and (Test-CommandLineInFolder $_.CommandLine $p))) })
}
# ---- holders: who keeps a lane's files or folder busy (15 Nov 2026, unit 152B). A refusal names the holder (pid + command line),
# and -KillReaders ends the ones that only READ a file: tail.exe and a shell's Get-Content (never anything else, never RPCS3 / Ghidra).
function Format-Holder($p) {
    $c = "$($p.CommandLine)"; if ($c.Length -gt 220) { $c = $c.Substring(0, 217) + '...' }
    "$($p.Name) pid $($p.ProcessId): $c"
}
# a reader that only follows a file: tail.exe, or a PowerShell whose command line is a Get-Content / gc / type follow
function Test-ReaderProcess($p) {
    $c = "$($p.CommandLine)"; $e = "$($p.ExecutablePath)"
    if ("$c $e" -match '(?i)rpcs3|ghidra|\\java(w)?\.exe') { return $false }
    if ($p.Name -ieq 'tail.exe') { return $true }
    if ($p.Name -imatch '^(pwsh|powershell)\.exe$' -and $c -match '(?i)\b(Get-Content|gc)\b[^|;]*-(Wait|Tail|Last)') { return $true }
    $false
}
# ends the readers among the given Win32_Process objects; returns what it ended (strings)
function Stop-Readers($procs) {
    $done = @()
    foreach ($p in $procs) {
        if (-not (Test-ReaderProcess $p)) { continue }
        try { Stop-Process -Id ([int]$p.ProcessId) -Force -ErrorAction Stop; $done += (Format-Holder $p) } catch { }
    }
    if ($done.Count) { Start-Sleep -Milliseconds 500 }
    $done
}
# $true when nothing else holds the file: no other handle with data access (any share mode: ours is None) and no loaded image.
# WRITE access, not ReadWrite (5 Dec 2026, unit LANEGO): a share-None open is refused by every other data handle whatever access
# it asks, and a write open by a mapped image, so both refuse the same files (lane_selftest.ps1: a running image, a reader, a
# share-all reader and writer); but an open with READ access makes the virus scanner read the file first: lane unit4g's 5.7 K
# files, cold, 1.6 s with write access, then 56.5 s with read access. A read-only file cannot be opened for writing: Read, as before.
function Test-FileFree([string]$f) {
    try {
        $ro = ([IO.File]::GetAttributes($f) -band [IO.FileAttributes]::ReadOnly)
        [IO.File]::Open($f, 'Open', $(if ($ro) { 'Read' } else { 'Write' }), 'None').Dispose(); $true
    } catch { $false }
}
# processes that hold any of the files open (Windows Restart Manager); @() when it cannot say. Win32_Process objects.
function Get-FileHolders([string[]]$files) {
    if (-not $files.Count) { return @() }
    try {
        if (-not ('LaneRm' -as [type])) {
            Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class LaneRm {
  [StructLayout(LayoutKind.Sequential)] struct UP { public int pid; public System.Runtime.InteropServices.ComTypes.FILETIME st; }
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct PI {
    public UP Process;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 256)] public string AppName;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 64)] public string Svc;
    public int AppType; public uint Status; public uint TsSession;
    [MarshalAs(UnmanagedType.Bool)] public bool Restartable; }
  [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)] static extern int RmStartSession(out uint h, int flags, StringBuilder key);
  [DllImport("rstrtmgr.dll")] static extern int RmEndSession(uint h);
  [DllImport("rstrtmgr.dll", CharSet = CharSet.Unicode)] static extern int RmRegisterResources(uint h, uint nf, string[] files, uint na, IntPtr apps, uint ns, string[] svcs);
  [DllImport("rstrtmgr.dll")] static extern int RmGetList(uint h, out uint needed, ref uint count, [In, Out] PI[] info, out uint reasons);
  public static int[] Holders(string[] files) {
    uint h; var key = new StringBuilder(64);
    if (RmStartSession(out h, 0, key) != 0) return new int[0];
    try {
      if (RmRegisterResources(h, (uint)files.Length, files, 0, IntPtr.Zero, 0, null) != 0) return new int[0];
      uint needed = 0, count = 0, reasons;
      int r = RmGetList(h, out needed, ref count, null, out reasons);
      if (r == 0 || needed == 0) return new int[0];
      if (r != 234) return new int[0];
      var info = new PI[needed + 4]; count = (uint)info.Length;
      r = RmGetList(h, out needed, ref count, info, out reasons);
      if (r != 0) return new int[0];
      var ids = new int[count];
      for (int i = 0; i < count; i++) ids[i] = info[i].Process.pid;
      return ids;
    } finally { RmEndSession(h); }
  }
}
'@
        }
        $ids = @()
        for ($i = 0; $i -lt $files.Count; $i += 50) { $ids += [LaneRm]::Holders($files[$i..([Math]::Min($i + 49, $files.Count - 1))]) }
        $ids = @($ids | Sort-Object -Unique | Where-Object { $_ -ne $PID })
        if (-not $ids.Count) { return @() }
        @(Get-CimInstance Win32_Process | Where-Object { $ids -contains [int]$_.ProcessId })
    } catch { @() }
}
function Get-InstanceLastUse([string]$n) {
    $exe = Join-Path $Main "Install\instances\$n\Freelancer HD Edition\EXE"
    if (-not (Test-Path -LiteralPath $exe)) { return $null }
    $t = @(Get-ChildItem -LiteralPath $exe -Filter '*.log' -File -ErrorAction SilentlyContinue) +
         @(Get-ChildItem -LiteralPath (Join-Path $exe 'logs') -File -ErrorAction SilentlyContinue) | Sort-Object LastWriteTime | Select-Object -Last 1
    if ($t) { $t.LastWriteTime } else { $null }
}

# ---------------------------------------------------------------- registry (..\.flvibed\lanes.json)
function Read-Registry {
    if (-not (Test-Path -LiteralPath $Registry)) { return }
    $j = Get-Content -LiteralPath $Registry -Raw | ConvertFrom-Json -DateKind String
    $j.lanes | Where-Object { $_ }   # (unrolled: callers wrap the call in @())
}
function Write-Registry($lanes) {
    $doc = [ordered]@{
        about = 'Parallel lanes (FLvibed\tools\test\lane.ps1): written by that tool only. One entry per lane: its worktree, branch, reserved game instance, owner.'
        lanes = @($lanes)
    }
    $null = [IO.Directory]::CreateDirectory((Split-Path $Registry -Parent))
    $tmp = "$Registry.tmp"
    [IO.File]::WriteAllText($tmp, ($doc | ConvertTo-Json -Depth 6))
    # a scanner or watcher holds the file a moment after each write: "access denied" 2 times in 3 (the breaker, 12 Nov
    # 2026); retried for up to 10 s
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        try { [IO.File]::Move($tmp, $Registry, $true); break }
        catch { if ($sw.Elapsed.TotalSeconds -gt 10) { throw }; Start-Sleep -Milliseconds 200 }
    }
    # the copy at the old place, <environment>\.claude\lanes.json, while it stands: checkouts made before the local state moved
    # to ..\.flvibed\ (25 Nov 2026) read the registry there; kept equal until no such checkout is left (CONTRIBUTING.md "Local
    # state"), never made where it is gone. The move above broke a hard link, so it is written in place
    if (-not $env:FLVIBED_STATE_DIR) {
        $old = Join-Path $EnvDir '.claude\lanes.json'
        if (Test-Path -LiteralPath $old -PathType Leaf) {
            try { [IO.File]::WriteAllText($old, [IO.File]::ReadAllText($Registry)) } catch { Say "warning: the old-place registry copy $old was not updated ($($_.Exception.Message))" }
        }
    }
}
# The merge / removal ledger ..\.flvibed\lane_ledger.tsv (local, never published; audit bundle 17 idea 4, 17 Nov 2026): one line
# per merge or removal - time, lane, tip, event (merged / kept / abandoned / removed) - so health\units.js can tell a merged unit
# from an abandoned one after the registry entry is gone. Never fails the command: a write that does not succeed is a warning.
$Ledger = Join-Path (StateDir) 'lane_ledger.tsv'
function Add-LedgerLine([string]$lane, [string]$tip, [string]$evt) {
    # under the registry's machine-wide mutex (two lanes merging at once appended into a sharing violation and lost a line); the
    # mutex is per thread and recursive, so a call made while Update-Registry holds it goes straight on
    $m = [Threading.Mutex]::new($false, 'Global\FLvibedLanes')
    $got = $false
    try {
        try { $got = $m.WaitOne(30000) } catch [Threading.AbandonedMutexException] { $got = $true }
        $null = [IO.Directory]::CreateDirectory((Split-Path $Ledger -Parent))
        $new = -not (Test-Path -LiteralPath $Ledger)
        $line = "$(Get-Date -Format s)`t$lane`t$tip`t$evt`n"
        [IO.File]::AppendAllText($Ledger, $(if ($new) { "time`tlane`ttip`tevent`n" } else { '' }) + $line)
    } catch { Say "warning: the lane ledger $Ledger was not written ($($_.Exception.Message))" }
    finally { if ($got) { $m.ReleaseMutex() }; $m.Dispose() }
}
# read-modify-write under a machine-wide mutex; $Change gets the list and returns the new list (or a string = refusal)
function Update-Registry([scriptblock]$Change) {
    $m = [Threading.Mutex]::new($false, 'Global\FLvibedLanes')
    try {
        try { $null = $m.WaitOne() } catch [Threading.AbandonedMutexException] { }
        $res = & $Change ([object[]]@(Read-Registry))
        if ($res -is [string]) { return $res }
        Write-Registry $res
        ''
    } finally { $m.ReleaseMutex(); $m.Dispose() }
}
function Set-LaneField([string]$n, [string]$field, $value) {
    $r = Update-Registry {
        param($lanes)
        foreach ($l in $lanes) { if ($l.name -eq $n) { $l | Add-Member -NotePropertyName $field -NotePropertyValue $value -Force } }
        , $lanes
    }
    if ($r) { Fail $r }
}

# ---------------------------------------------------------------- the lane as git and the registry see it
function Get-Worktrees {
    $list = [Collections.Generic.List[object]]::new(); $cur = $null
    foreach ($l in (GitIn $Main worktree list --porcelain)) {
        if ($l -like 'worktree *') { if ($cur) { $list.Add([pscustomobject]$cur) }; $cur = @{ Path = (Full $l.Substring(9)); Branch = ''; Head = ''; Prunable = $false } }
        elseif ($l -like 'branch *') { $cur.Branch = $l.Substring(7) -replace '^refs/heads/', '' }
        elseif ($l -like 'HEAD *') { $cur.Head = $l.Substring(5) }
        elseif ($l -like 'prunable*') { $cur.Prunable = $true }
    }
    if ($cur) { $list.Add([pscustomobject]$cur) }
    if ($script:GitCode) { Fail "git worktree list failed" }
    $list   # (unrolled: callers wrap the call in @())
}
function Get-Lane([string]$n) {
    $p = LanePath $n
    $L = [pscustomobject]@{
        Name = $n; Path = $p; Branch = "lane/$n"
        Reg = (@(Read-Registry) | Where-Object { $_.name -eq $n } | Select-Object -First 1)
        Wt = (@(Get-Worktrees) | Where-Object { $_.Path -ieq $p } | Select-Object -First 1)
        Exists = (Test-Path -LiteralPath $p)
        Prunable = $false
        HasBranch = $(GitIn $Main show-ref --verify --quiet "refs/heads/lane/$n" | Out-Null; $script:GitCode -eq 0)
    }
    # a worktree git still lists whose folder is gone (deleted by hand): no worktree; remove prunes it
    if ($L.Wt -and -not $L.Exists) { $L.Wt = $null; $L.Prunable = $true }
    $L
}
# the worktree and the registry agree (path, branch); unregistered lanes are refused unless allowed
function Assert-Agree($L, [switch]$AllowUnregistered) {
    if ($L.Reg -and (Full $L.Reg.path) -ine $L.Path) { Fail "the registry puts lane $($L.Name) at $($L.Reg.path), not $($L.Path)" }
    if ($L.Reg -and $L.Reg.branch -ne $L.Branch) { Fail "the registry names branch $($L.Reg.branch) for lane $($L.Name), not $($L.Branch)" }
    if (-not $L.Wt) {
        if ($L.Reg) { Fail "lane $($L.Name) is in the registry but git worktree list has no worktree at $($L.Path) (lane.ps1 remove $($L.Name) clears the entry)" }
        Fail "there is no lane $($L.Name) (lane.ps1 status)"
    }
    if ($L.Wt.Branch -ne $L.Branch) { Fail (Get-BranchAdvice $L) }
    if (-not $L.Reg -and -not $AllowUnregistered) { Fail "lane $($L.Name) has a worktree but no entry in $Registry (the two disagree): lane.ps1 adopt $($L.Name) -Instance <n> re-registers it" }
}
# uncommitted changes as "XY path" lines, the path as it is on disk (-z: never quoted; a rename's old path dropped)
function Get-Dirty([string]$wt) {
    $s = GitIn $wt status --porcelain=v1 -z --untracked-files=all
    if ($script:GitCode) { Fail "git status failed in ${wt}: $($s -join ' ')" }
    $e = @((($s -join "`n") -split "`0") | Where-Object { $_ })
    for ($i = 0; $i -lt $e.Count; $i++) {
        $e[$i]   # (unrolled: callers wrap the call in @())
        if ($e[$i].Length -ge 2 -and ($e[$i][0] -in 'R', 'C' -or $e[$i][1] -in 'R', 'C')) { $i++ }
    }
}
# git is stopped in a rebase: the advice for a detached HEAD there
function Get-BranchAdvice($L) {
    $busy = Test-GitBusy $L.Path
    if ($busy -like 'rebase*') { return "a rebase is stopped in the lane (HEAD detached): finish it (git -C `"$($L.Path)`" rebase --continue) or give it up (rebase --abort)" }
    "the worktree $($L.Path) is on '$($L.Wt.Branch)' (empty = detached HEAD), not $($L.Branch): check out $($L.Branch) there first"
}
function Test-GitBusy([string]$wt) {
    foreach ($x in 'rebase-merge', 'rebase-apply', 'MERGE_HEAD', 'CHERRY_PICK_HEAD', 'REVERT_HEAD') {
        $p = (GitIn $wt rev-parse --path-format=absolute --git-path $x | Select-Object -First 1)
        if ($p -and (Test-Path -LiteralPath $p)) { return $x }
    }
    ''
}
function Get-Owner { if ($Owner) { $Owner } elseif ($env:CLAUDE_CODE_SESSION_ID) { "session $($env:CLAUDE_CODE_SESSION_ID.Substring(0, 8))" } else { 'unnamed' } }
function Get-Marker([string]$wt, [string]$sha) { Join-Path $wt ".lane\verified\$sha.json" }

# ---------------------------------------------------------------- new / adopt
function Assert-InstanceFree([string]$n, [string]$exceptLane) {
    $taken = @(Read-Registry) | Where-Object { "$($_.instance)" -eq $n -and $_.name -ne $exceptLane } | Select-Object -First 1
    if ($taken) { Fail "instance $n is reserved by lane $($taken.name) ($($taken.path))" }
    $games = Get-InstanceGames $n
    if ($games.Count) { Fail "a game runs on instance $n (pid $($games[0].ProcessId), $($games[0].ExecutablePath))" }
    $last = Get-InstanceLastUse $n
    if ($last -and $last -gt (Get-Date).AddMinutes(-30) -and -not $Force) {
        Fail "instance $n's game logs were written at $($last.ToString('HH:mm')) (under 30 min ago): another session may be using it. Pick another, or -Force when you know it is free"
    }
}
function Write-Usage($L, [string]$inst) {
    $wt = $L.Path
    $py = "& `"$wt\research\tools\ocr\.venv\Scripts\python.exe`" -I"
    Say ''
    Say "INSTANCE ${inst}: use only -Instance $inst (lane $($L.Name)'s own; copy this line into every brief for a worker of the lane)"
    Say "Lane $($L.Name): $wt, branch $($L.Branch), game instance $inst. Work, build and test ONLY there:"
    Say "  edit + commit   git -C `"$wt`" add <paths>; git -C `"$wt`" commit -m '...' -- <paths>"
    Say "  build           & `"$wt\tools\build\buildlock.ps1`" dev | release | test      (the lane's own lock: builds beside main)"
    Say "  deploy          & `"$wt\tools\test\deploy.ps1`" -Background -Release -NoBuild -Instance $inst"
    Say "  harness         `$env:FLVIBED_INSTANCE = '$inst'; . `"$wt\tools\test\harness\flctl.ps1`""
    Say "  NeuroNet net    & `"$wt\tests\game\nn_pages.ps1`" -Instance $inst"
    Say "  lint            $py `"$wt\tools\test\module_lint.py`" --enforce"
    Say "  scratch files   $wt\scratch\   (git-ignored, private to the lane)"
    Say "Then, in order:   & `"$Main\tools\test\lane.ps1`" sync $($L.Name)  ->  verify $($L.Name) [-Passed 'nn_pages=<run folder>']  ->  merge $($L.Name)  ->  remove $($L.Name)"
}
# The main-relative folders a lane (and the output-equal rule's clone) links to main's: $Shared plus every folder inside research\experience but legs\.
function Get-ShareList {
    $links = [Collections.Generic.List[string]]::new()
    foreach ($rel in $Shared) { $links.Add($rel) }
    $exp = Join-Path $Main 'research\experience'
    foreach ($d in Get-ChildItem -LiteralPath $exp -Directory -Force) {
        if ($d.Name -ne 'legs' -and -not ($d.Attributes -band [IO.FileAttributes]::ReparsePoint)) { $links.Add("research\experience\$($d.Name)") }
    }
    , $links
}
$script:MakeTrain = $false   # (Start-Train: the train's worktree is a lane with no instance of its own; its nets borrow the gate pool)
function New-Lane {
    Assert-Name $Name
    if ($script:MakeTrain) { $script:Instance = 'pool' }
    else {
        if (-not $Instance) { Fail 'new needs -Instance <n>' }
        Assert-Instance $Instance
    }
    $L = Get-Lane $Name
    Assert-LanePath $L.Path
    if ($L.Exists) { Fail "$($L.Path) exists already" }
    if ($L.Wt) { Fail "git worktree list already has $($L.Path)" }
    if ($L.HasBranch) { Fail "branch $($L.Branch) exists already (an earlier lane's, kept? delete it or pick another name)" }
    $base = (GitIn $Main rev-parse --verify --quiet "$From^{commit}" | Select-Object -First 1)
    if ($script:GitCode -or -not $base) { Fail "-From '$From' is no commit" }
    if (-not (Test-Path -LiteralPath (Join-Path $Main 'Install'))) { Fail "the main checkout has no Install folder to share" }
    $sdl3 = Join-Path $Main 'build\sdl3'
    if (-not $script:MakeTrain) { Assert-InstanceFree $Instance '' }
    $entry = [ordered]@{ name = $Name; path = $L.Path; branch = $L.Branch; instance = "$Instance"; base = $base; from = $From
                         created = (Get-Date -Format s); owner = (Get-Owner); state = 'creating' }
    if ($script:MakeTrain) { $entry['train'] = $true; if ($WhatIf) { $entry['whatif'] = $true } }   # (a -WhatIf train writes no ledger line, its removal neither)
    $r = Update-Registry {
        param($lanes)
        if ($lanes | Where-Object { $_.name -eq $Name }) { return "lane $Name is in the registry already" }
        if (-not $script:MakeTrain -and ($lanes | Where-Object { "$($_.instance)" -eq "$Instance" })) { return "instance $Instance is reserved already" }
        , (@($lanes) + [pscustomobject]$entry)
    }
    if ($r) { Fail $r }
    try {
        Say "git worktree add: $($L.Path) on $($L.Branch) from $From ($($base.Substring(0, 8)))"
        $o = GitIn $Main worktree add -b $L.Branch $L.Path $base
        if ($script:GitCode) { throw "git worktree add failed: $($o -join ' ')" }
        # junctions to main's shared folders; parents created as real folders
        $links = Get-ShareList
        foreach ($rel in $links) {
            $target = Join-Path $Main $rel
            $link = Join-Path $L.Path $rel
            if (-not (Test-Path -LiteralPath $target -PathType Container)) { Say "  (no $rel in main: not linked)"; continue }
            if ((Get-Item -LiteralPath $target -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { Say "  ($rel in main is itself a link: not linked)"; continue }
            if (Test-Path -LiteralPath $link) { throw "$link exists in the new worktree (a tracked path?): not linked" }
            $null = [IO.Directory]::CreateDirectory((Split-Path $link -Parent))
            $null = New-Item -ItemType Junction -Path $link -Target $target
            $it = Get-Item -LiteralPath $link -Force
            if ($it.LinkType -ne 'Junction' -or (Full $it.LinkTarget) -ine (Full $target)) { throw "junction $link -> $target did not come out right" }
        }
        Say "  $($links.Count) junctions into main's shared folders"
        # private: build\sdl3 (the SDL3 static library cache), scratch\, .lane\
        if (Test-Path -LiteralPath $sdl3) { $n = Copy-Tree $sdl3 (Join-Path $L.Path 'build\sdl3'); Say "  build\sdl3 copied ($n files)" }
        else { Say '  (main has no build\sdl3: the first build makes it from research\repos\SDL3-*)' }
        foreach ($d in 'scratch', '.lane\verified') { $null = [IO.Directory]::CreateDirectory((Join-Path $L.Path $d)) }
        foreach ($d in 'scratch\x', '.lane\x', 'Install\x', 'research\experience\runs\x') {
            $null = GitIn $L.Path check-ignore -q $d
            if ($script:GitCode) { throw "$d is not git-ignored in the lane" }
        }
        if (@(Get-Dirty $L.Path).Count) { throw "the new worktree is not clean: $((Get-Dirty $L.Path) -join '; ')" }
    } catch {
        Write-Host "FAILED: $($_.Exception.Message)"
        Write-Host "The lane is registered as 'creating'. First check for uncommitted work: git -C <lane path> status --short. If the worktree is whole and has work in it, finish the registration (adopt, with -Instance <n>) instead of clearing it. Only when nothing needs keeping, clear it with: & `"$PSCommandPath`" remove $Name -Abandon -DiscardScratch"
        exit 1
    }
    Set-LaneField $Name 'state' 'ready'
    if (-not $script:MakeTrain) { Copy-BenchSeed $L }
    Say "lane $Name made: build mutex $(Get-BuildMutexName $L.Path)"
    if (-not $script:MakeTrain) { Write-Usage $L $Instance }
}
function Add-Lane {   # adopt
    Assert-Name $Name
    if (-not $Instance) { Fail 'adopt needs -Instance <n>' }
    Assert-Instance $Instance
    $L = Get-Lane $Name
    Assert-LanePath $L.Path
    # A 'new' cut off partway leaves the entry in state 'creating' (status advises adopt): adopt finishes that registration
    # when the worktree is there and the entry holds the same instance.
    if ($L.Reg -and $L.Reg.state -eq 'creating') {
        Assert-Agree $L
        if ("$($L.Reg.instance)" -ne "$Instance") { Fail "lane $Name is registered on instance $($L.Reg.instance), not $Instance" }
        Set-LaneField $Name 'state' 'ready'
        foreach ($d in 'scratch', '.lane\verified') { $null = [IO.Directory]::CreateDirectory((Join-Path $L.Path $d)) }
        Say "lane ${Name}: the cut-off registration finished (state ready) on instance $Instance"
        Write-Usage $L $Instance
        return
    }
    if ($L.Reg) { Fail "lane $Name is registered already" }
    Assert-Agree $L -AllowUnregistered
    Assert-InstanceFree $Instance ''
    $base = (GitIn $Main merge-base $MainBranch $L.Branch | Select-Object -First 1)
    $entry = [ordered]@{ name = $Name; path = $L.Path; branch = $L.Branch; instance = "$Instance"; base = $base; from = '(adopted)'
                         created = (Get-Date -Format s); owner = (Get-Owner); state = 'ready' }
    $r = Update-Registry { param($lanes) if ($lanes | Where-Object { $_.name -eq $Name -or "$($_.instance)" -eq "$Instance" }) { return 'taken meanwhile' }; , (@($lanes) + [pscustomobject]$entry) }
    if ($r) { Fail $r }
    foreach ($d in 'scratch', '.lane\verified') { $null = [IO.Directory]::CreateDirectory((Join-Path $L.Path $d)) }
    Say "lane $Name adopted on instance $Instance"
    Write-Usage $L $Instance
}

# ---------------------------------------------------------------- status
function Show-Status {
    $reg = @(Read-Registry)
    $wts = @(Get-Worktrees)
    $mainTip = (GitIn $Main rev-parse --short $MainBranch | Select-Object -First 1)
    Say "main $mainTip at $Main; registry $Registry ($($reg.Count) lanes)"
    foreach ($l in (Get-FLGatePoolStatus (Get-FLGateLeaseDir $Main) (Join-Path $Main 'Install\gate_pool') -RegistryFile $Registry)) { Say "  $l" }
    $names = [Collections.Generic.List[string]]::new()
    foreach ($e in $reg) { $names.Add($e.name) }
    foreach ($w in $wts) {
        if ($w.Path -ieq $Main) { continue }
        $leaf = Split-Path $w.Path -Leaf
        if ($leaf -match '^FLvibed-lane-(.+)$' -and -not $names.Contains($Matches[1])) { $names.Add($Matches[1]) }
        elseif ($leaf -notmatch '^FLvibed-lane-') { Say "  NOT A LANE: worktree $($w.Path) on '$($w.Branch)' (made by hand? remove it by hand, junctions first)" }
    }
    if (-not $names.Count) { Say '  no lanes'; return }
    foreach ($n in $names) {
        $L = Get-Lane $n
        $flags = @()
        if (-not $L.Reg) { $flags += 'UNREGISTERED (lane.ps1 adopt)' }
        if (-not $L.Wt) { $flags += 'NO WORKTREE (lane.ps1 remove clears it)' }
        elseif ($L.Wt.Branch -ne $L.Branch) { $flags += "ON '$($L.Wt.Branch)'" }
        if ($L.Reg -and $L.Reg.state -ne 'ready') {
            $flags += "STATE $($L.Reg.state)"
            if ($L.Reg.state -eq 'creating') {
                $flags += "a 'new' was cut off partway (a closed pipe, a killed shell). No 'new' running now. First check for uncommitted work: git -C <lane path> status --short. If the worktree is whole and has work in it, finish the registration (adopt, with -Instance <n>) instead of clearing it. Only when nothing needs keeping, clear it with `"$PSCommandPath`" remove $n -Abandon -DiscardScratch, then run new again; do not pipe lane.ps1 into Select-Object -First"
            }
        }
        $line = "  $n  $($L.Branch)"
        if ($L.HasBranch) {
            $c = (GitIn $Main rev-list --left-right --count "$MainBranch...$($L.Branch)" | Select-Object -First 1) -split '\s+'
            $tip = (GitIn $Main rev-parse $L.Branch | Select-Object -First 1)
            $line += "  +$($c[1]) ahead / -$($c[0]) behind main  tip $($tip.Substring(0, 8))"
            if ($L.Wt) { $line += $(if (Test-Path -LiteralPath (Get-Marker $L.Path $tip)) { ' verified' } else { ' unverified' }) }
        }
        if ($L.Wt) {
            $d = @(Get-Dirty $L.Path).Count
            $busy = Test-GitBusy $L.Path
            $line += "  $d uncommitted" + $(if ($busy) { " ($busy in progress)" } else { '' })
            $line += '  {0:N2} GB' -f ((Get-TreeBytes $L.Path) / 1GB)
            if (Test-BuildRunning $L.Path) { $line += '  BUILDING' }
        }
        if ($L.Reg -and $L.Reg.train) { $line += "  TRAIN (no instance of its own: its nets borrow the gate pool)  owner $($L.Reg.owner), since $($L.Reg.created)" }
        elseif ($L.Reg) {
            $g = Get-InstanceGames "$($L.Reg.instance)"
            $line += "  INSTANCE $($L.Reg.instance) (use only -Instance $($L.Reg.instance)): " +$(if ($g.Count) { "game pid $($g[0].ProcessId)" + $(if ($g[0].ExecutablePath.StartsWith("$($L.Path)\", [StringComparison]::OrdinalIgnoreCase)) { ' (from the lane)' } else { ' (NOT from the lane)' }) } else { 'no game' })
            $line += "  owner $($L.Reg.owner), since $($L.Reg.created)"
        }
        Say $line
        foreach ($f in $flags) { Say "      $f" }
    }
}

# ---------------------------------------------------------------- sync
# A path the verification (unit tests, release build, module lint) does not read: documents, the test scripts of the game nets, the
# PowerShell tools (except the two the verification itself runs), the Claude harness, the handoff. Everything else - sources, the data
# the build embeds, the lint's tables, the Python tools - is a build input. Unsure = an input (the marker is dropped, never wrongly kept).
function Test-BuildInput([string]$Path) {
    $p = ($Path -replace '\\', '/').TrimStart('/')
    if ($p -match '(?i)\.md$') { return $false }
    if ($p -match '(?i)^(docs/STATE\.md|tools/ai/.*|tests/game/[^/]+\.ps1)$') { return $false }
    if ($p -match '(?i)^tools/(?!build/buildlock\.ps1$|test/lane\.ps1$)(?:(?:build|test|research)/)?[^/]+\.ps1$') { return $false }   # (tools\setup\ is the installer's: inputs)
    $true
}
# Writes the marker of $NewTip as a copy of $OldTip's (a sync that brought in no build input leaves the verified tree's inputs as they were).
# Returns a message, or '' when there was no marker to carry or main brought in a build input.
function Copy-MarkerToTip([string]$Wt, [string]$OldTip, [string]$NewTip, [string]$MainTip, [string[]]$Brought) {
    $old = Get-Marker $Wt $OldTip
    if ($OldTip -eq $NewTip -or -not (Test-Path -LiteralPath $old)) { return '' }
    try { $m = Get-Content -LiteralPath $old -Raw | ConvertFrom-Json -DateKind String } catch { return '' }
    if (-not $m.ok -or $m.commit -ne $OldTip) { return '' }
    $inputs = @($Brought | Where-Object { $_ -and (Test-BuildInput $_) })
    if ($inputs.Count) { return "" }
    $h = [ordered]@{}; foreach ($pr in $m.PSObject.Properties) { $h[$pr.Name] = $pr.Value }
    $h['commit'] = $NewTip; $h['main'] = $MainTip; $h['carried_from'] = $OldTip
    $new = Get-Marker $Wt $NewTip
    [IO.File]::WriteAllText($new, ($h | ConvertTo-Json -Depth 5))
    "the verified marker is kept for the new tip: main brought in $(@($Brought).Count) file(s), none a build input (carried from $($OldTip.Substring(0, 8)))"
}
# A verified tree carried to the tip (22 Nov 2026, audit 333_ W1: main moves every few minutes; a lane re-verified, 2-6 min each, after
# a sync that brought in C++ although its own diff touched no build input). The verify checks read only the tip's TREE (the lane's
# checkout and a fresh clone of the commit), so a marker of ANY commit whose tree differs from the tip's in no build input
# (Test-BuildInput; git diff of the two trees, renames as two paths) stands for the tip. Candidates: the lane's own markers, and the
# markers of main's tip that the lane which merged it left (its .lane\verified, or its copy kept in research\experience\lanes\). Each must
# be a passing marker of its own commit (ok, commit = its file name, Get-MarkerNeed's checks run by lane.ps1 with exit 0, a skipped one included). Anything unsure (git
# fails, a commit gone, a marker unreadable) = that candidate does not count; none counts = verify again, as before.
# -> '' or the message; writes <tip>.json with carried_from and carried_why
function Find-CarriedMarker([string]$Wt, [string]$Tip, [string]$MainTip, [string[]]$Extra = @()) {
    if (Test-Path -LiteralPath (Get-Marker $Wt $Tip)) { return '' }
    $need = Get-MarkerNeed
    $files = @(Get-ChildItem -LiteralPath (Join-Path $Wt '.lane\verified') -Filter '*.json' -File -ErrorAction SilentlyContinue | ForEach-Object FullName)
    if ($MainTip -match '^[0-9a-f]{40}$') {
        # (each folder by name, then the file by its literal path: Get-ChildItem -Path with a wildcard folder and -Filter finds nothing)
        $dirs = @(Get-ChildItem -LiteralPath $EnvDir -Directory -Filter 'FLvibed-lane-*' -ErrorAction SilentlyContinue | ForEach-Object { Join-Path $_.FullName '.lane\verified' })
        $dirs += @(Get-ChildItem -LiteralPath (Join-Path $Main 'research\experience\lanes') -Directory -ErrorAction SilentlyContinue | ForEach-Object { Join-Path $_.FullName 'verified' })
        $files += @($dirs | ForEach-Object { Join-Path $_ "$MainTip.json" } | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf })
    }
    $files += @($Extra | Where-Object { $_ })
    foreach ($f in ($files | Select-Object -Unique)) {
        $c = [IO.Path]::GetFileNameWithoutExtension($f)
        if ($c -notmatch '^[0-9a-f]{40}$' -or $c -eq $Tip) { continue }
        try { $m = Get-Content -LiteralPath $f -Raw | ConvertFrom-Json -DateKind String } catch { continue }
        if (-not $m.ok -or "$($m.commit)" -ne $c) { continue }
        $bad = @($need | Where-Object { $n = $_; -not ($m.checks | Where-Object { $_.name -eq $n -and $_.ran_by -eq 'lane.ps1' -and $_.exit -eq 0 }) })
        if ($bad.Count) { continue }
        $null = GitIn $Wt cat-file -e "$c^{tree}"; if ($script:GitCode) { continue }
        $diff = @(GitIn $Wt diff --name-only --no-renames $c $Tip); if ($script:GitCode) { continue }
        $diff = @($diff | Where-Object { $_ })
        $inputs = @($diff | Where-Object { Test-BuildInput $_ })
        if ($inputs.Count) { continue }
        $h = [ordered]@{}; foreach ($pr in $m.PSObject.Properties) { $h[$pr.Name] = $pr.Value }
        $h['commit'] = $Tip; $h['main'] = $MainTip; $h['carried_from'] = $c
        $h['carried_why'] = "the tree of $($c.Substring(0, 8)) (verified: $f) differs from the tip's in $($diff.Count) file(s), none a build input"
        $null = [IO.Directory]::CreateDirectory((Join-Path $Wt '.lane\verified'))
        [IO.File]::WriteAllText((Get-Marker $Wt $Tip), ($h | ConvertTo-Json -Depth 5))
        return "the verified marker is carried to the tip: $($h['carried_why'])"
    }
    ''
}
function Sync-Lane {
    Assert-Name $Name
    $L = Get-Lane $Name; Assert-LanePath $L.Path; Assert-Agree $L
    $busy = Test-GitBusy $L.Path
    if ($busy) { Fail "a git operation is in progress in the lane ($busy): finish or abort it first" }
    $dirty = @(Get-Dirty $L.Path)
    if ($dirty.Count) { Fail "the lane has $($dirty.Count) uncommitted change(s): commit or discard them first`n  $($dirty[0..([Math]::Min(9, $dirty.Count - 1))] -join "`n  ")" }
    $before = (GitIn $L.Path rev-parse --short HEAD | Select-Object -First 1)
    $oldTip = @(GitIn $L.Path rev-parse HEAD)[0]
    $fork = @(GitIn $L.Path merge-base $oldTip $MainBranch)[0]
    $brought = if ($fork -match '^[0-9a-f]{40}$') { @(GitIn $L.Path diff --name-only $fork $MainBranch | Where-Object { $_ }) } else { $null }
    $o = GitIn $L.Path rebase $MainBranch
    if ($script:GitCode) {
        $u = @(GitIn $L.Path diff --name-only --diff-filter=U | Where-Object { $_ })
        Say "STOPPED: the rebase of $($L.Branch) on $MainBranch hit conflicts in $($u.Count) file(s):"
        foreach ($f in $u) { Say "  $f" }
        if (-not $u.Count) { Say ($o -join "`n") }
        Say "The rebase is left stopped in the lane. Resolve, then: git -C `"$($L.Path)`" add <files>; git -C `"$($L.Path)`" rebase --continue"
        Say "or give it up:  git -C `"$($L.Path)`" rebase --abort"
        exit 1
    }
    $after = (GitIn $L.Path rev-parse --short HEAD | Select-Object -First 1)
    $c = (GitIn $Main rev-list --left-right --count "$MainBranch...$($L.Branch)" | Select-Object -First 1) -split '\s+'
    $newTip = @(GitIn $L.Path rev-parse HEAD)[0]
    $kept = if ($null -ne $brought) { Copy-MarkerToTip $L.Path $oldTip $newTip @(GitIn $Main rev-parse $MainBranch)[0] $brought } else { '' }
    if (-not $kept) { $kept = Find-CarriedMarker $L.Path $newTip @(GitIn $Main rev-parse $MainBranch)[0] }
    if ($before -ne $after) { Copy-BenchSeed $L }
    Say "lane $Name rebased on $MainBranch ($(@(GitIn $Main rev-parse --short $MainBranch)[0])): $before -> $after, +$($c[1]) ahead / -$($c[0]) behind. $(if ($kept) { $kept } else { 'Verify the new tip before merging.' })"
}

# ---------------------------------------------------------------- verify
# "A fix adds a check only when the bug could plausibly return" (the owner, 27 Nov 2026; it replaced "every fix adds its game-free
# check" of 17 Nov): a reminder only, never a refusal. A commit counts when its message names a bug, a fix or an issue, it changes C++ (core\, modules\*\src\, server\)
# and it touches no tests\ file; a message line "No-check: <reason>" answers it. Each commit: @{ Id; Message; Files }.
function Get-UncheckedFixes($Commits) {
    foreach ($c in $Commits) {
        if ($c.Message -notmatch '(?i)\b(fix(es|ed)?|bug|issue)\b|#\d+') { continue }
        if ($c.Message -match '(?im)^No-check:\s*\S') { continue }
        $files = @($c.Files | Where-Object { $_ })
        if (-not @($files | Where-Object { $_ -match '^(core|server)/.*\.(cpp|h)$|^modules/[^/]+/src/.*\.(cpp|h)$' }).Count) { continue }
        if (@($files | Where-Object { $_ -match '^tests/' }).Count) { continue }
        $c.Id
    }
}

# The marker: .lane\verified\<full commit id>.json = { lane, branch, commit, main (main's tip then), by, time, ok,
# checks: [ { name, ran_by = lane.ps1, exit, seconds, detail } | { name, ran_by = declared, evidence } ] }. merge reads it.
# A clone folder of the lane's tip (.lane\fresh_<sha>, the output-equal rule's builds) is removed junctions first, one by one and
# never recursively through one. (Verify's fresh-clone unit tests, audit 172_ idea 2, left verify on 27 Nov 2026, the owner's "Too
# many checks": a generated, git-ignored file every clean checkout lacks is caught by the release steps' export check.)
function Remove-FreshCheck([string]$dir, [string]$laneRoot) {
    if (-not (Test-Path -LiteralPath $dir)) { return }
    $full = Full $dir
    if (-not (Test-InFolder $full (Join-Path (Full $laneRoot) '.lane')) -or (Split-Path $full -Leaf) -notmatch '^fresh_[0-9a-f]{8}\z') { throw "will not delete ${full}: not a fresh check folder of this lane" }
    foreach ($rp in @(Get-ReparsePoints $full)) {
        if ($rp -is [IO.DirectoryInfo]) { [IO.Directory]::Delete($rp.FullName, $false) } else { [IO.File]::Delete($rp.FullName) }
    }
    if (@(Get-ReparsePoints $full).Count) { throw "reparse points are left in ${full}: not deleted" }
    try { [IO.Directory]::Delete($full, $true) }
    catch {   # a clone's git files can be read-only
        foreach ($f in [IO.Directory]::EnumerateFiles($full, '*', (New-WalkOptions))) { [IO.File]::SetAttributes($f, [IO.FileAttributes]::Normal) }
        [IO.Directory]::Delete($full, $true)
    }
}
# What a player could notice in the lane's diff against main (tools\test\changes.py; audit 172_ idea 3): the list a verifier marks
# "asked in the brief" / "unasked" (tools\ai\briefs\verifier.md). Advisory; the tool of THIS copy of lane.ps1 reads the lane's repository.
function Write-Changes($L) {
    $py = Join-Path $L.Path 'research\tools\ocr\.venv\Scripts\python.exe'
    $tool = Join-Path $PSScriptRoot 'changes.py'
    if (-not (Test-Path -LiteralPath $py) -or -not (Test-Path -LiteralPath $tool)) { Say '(changes: no python venv or no changes.py here: the list is not made)'; return }
    $tip = @(GitIn $L.Path rev-parse HEAD)[0]
    $base = @(GitIn $L.Path merge-base $MainBranch $tip)[0]
    $ErrorActionPreference = 'Continue'
    & $py -I $tool --repo $L.Path $base $tip 2>&1 | ForEach-Object { Say "$_" }
    $ErrorActionPreference = 'Stop'
}
function Show-Changes {
    Assert-Name $Name
    $L = Get-Lane $Name; Assert-LanePath $L.Path; Assert-Agree $L
    Write-Changes $L
}
# lane.ps1 swapcheck <name> -Waiver <file>: the equal-swap check (Test-EqualSwapDiff) of the lane's committed tip against main with the
# waiver file's 'swaps' and 'ignored'; the report goes to <lane>\.lane\swapcheck\<tip8>.txt (the waiver's swap_check.log). Exit 1 on a finding.
function Show-SwapCheck {
    Assert-Name $Name
    $L = Get-Lane $Name; Assert-LanePath $L.Path; Assert-Agree $L
    if (-not $Waiver -or -not (Test-Path -LiteralPath $Waiver)) { Fail "swapcheck needs -Waiver <a waiver JSON with 'swaps' and 'ignored'> (got '$Waiver')" }
    try { $w = Get-Content -LiteralPath $Waiver -Raw | ConvertFrom-Json } catch { Fail "the waiver $Waiver is no JSON ($($_.Exception.Message))" }
    $tip = @(GitIn $L.Path rev-parse HEAD)[0]
    $mainTip = @(GitIn $Main rev-parse $MainBranch)[0]
    $chk = Test-EqualSwapDiff @(Get-SwapDiff $L.Path $mainTip $tip) @($w.swaps) @($w.ignored)
    $head = "lane.ps1 swapcheck $Name at $tip against $MainBranch $mainTip ($(Get-Date -Format s)): $(if ($chk.Error) { "FAILED: $($chk.Error)" } else { 'PASSED: nothing but the listed swaps and the named ignored paths / lines' })"
    $lines = @($head) + $(if ($chk.Lines.Count) { $chk.Lines } else { @("  $($chk.Error)") }) + @($chk.Findings | Select-Object -Skip 40 | ForEach-Object { "  FINDING $_" })
    $dir = Join-Path $L.Path '.lane\swapcheck'; $null = [IO.Directory]::CreateDirectory($dir)
    $out = Join-Path $dir "$($tip.Substring(0, 8)).txt"
    [IO.File]::WriteAllLines($out, [string[]]$lines)
    foreach ($l in $lines) { Say $l }
    Say "report: $out"
    if ($chk.Error) { exit 1 }
}
# What verify runs for a diff (the owner, 27 Nov 2026: "Too many checks"; the lean checks): the unit tests once and the lints when
# any build input changed (Test-BuildInput); the release DLL when a path outside the tests and the game-free tools changed (fails
# closed: tools\build\, data tables, anything unsure builds it); the bench when a path it compiles or reads changed (build.cmd's
# bench target: core\, modules\hud\, tools\bench\, tools\setup\, tests\unit\bench\, the build files; the stored models it judges:
# tests\unit\fixtures\hud2core\). Nothing for documents only.
# (pure: tools\test\lane_selftest.ps1 feeds it) -> @{ Unit; Release; Bench; Why }
function Get-VerifyPlan([string[]]$Changed) {
    $ps = @($Changed | Where-Object { $_ } | ForEach-Object { ($_ -replace '\\', '/').TrimStart('/') })
    $inputs = @($ps | Where-Object { Test-BuildInput $_ })
    if (-not $inputs.Count) { return [pscustomobject]@{ Unit = $false; Release = $false; Bench = $false; Why = "no build input changed ($($ps.Count) file(s): documents and tools only)" } }
    $rel = @($inputs | Where-Object { $_ -notmatch '(?i)^(tests/|tools/(bench|test|research|ai)/)' })
    # (the bench also for every DLL input: their reach (`all`, `flight`) holds bench_level1, which runs on the prebuilt bench)
    $ben = @($inputs | Where-Object { (Test-DllInput $_) -or $_ -match '(?i)^(core/|modules/hud/|tools/bench/|tools/setup/|tests/unit/(bench|fixtures/hud2core)/|tools/build/|build\.cmd$|docs/data/UI_SPEC\.json$)' })
    [pscustomobject]@{ Unit = $true; Release = [bool]$rel.Count; Bench = [bool]$ben.Count
                       Why = "$($inputs.Count) build input(s); release: $(if ($rel.Count) { $rel[0] } else { 'no DLL input' }); bench: $(if ($ben.Count) { $ben[0] } else { 'no bench input' })" }
}
# The proof-pair rule (the owner, 27 Nov 2026; CONTRIBUTING.md section 7 "Test runs"): a proof pair (flbench prove, the affected
# screen and size only) is owed when the diff changes what reaches the graphics card: the kit's device layer, the font and glyph
# rasters, the bench's drawers, the capture. A hint, never a refusal. -> the paths that call for it
function Get-ProofPaths([string[]]$Changed) {
    @($Changed | Where-Object { $_ -and (($_ -replace '\\', '/') -match '(?i)^(core/ui/hud2_kit_d3d8\.cpp|core/game/fontraster\.(cpp|h)|core/ui/glyphs\.(cpp|h)|tools/bench/classic/(drawer[^/]*|hud2_native\.[^/]+)|tools/test/mptest/flmptest_classicref\.h)$') })
}
function Test-Lane {
    Assert-Name $Name
    $L = Get-Lane $Name; Assert-LanePath $L.Path; Assert-Agree $L
    if (Test-GitBusy $L.Path) { Fail 'a git operation is in progress in the lane' }
    $dirty = @(Get-Dirty $L.Path)
    if ($dirty.Count) { Fail "the lane has $($dirty.Count) uncommitted change(s): a verification must name a commit" }
    $sha = (GitIn $L.Path rev-parse HEAD | Select-Object -First 1)
    try { Write-Changes $L } catch { Say "(changes: $($_.Exception.Message))" }
    $commitTime = [DateTimeOffset]::FromUnixTimeSeconds([long]@(GitIn $L.Path log -1 --format=%ct HEAD)[0]).LocalDateTime
    $declared = @()
    foreach ($p in ($Passed -split ',' | Where-Object { $_.Trim() })) {
        $k, $v = $p.Trim() -split '=', 2
        if (-not $v) { Fail "-Passed '$p': write <check>=<evidence folder or file>" }
        $v = $v.Trim().Trim('"', "'")
        if (-not (Test-Path -LiteralPath $v)) { Fail "-Passed ${k}: $v does not exist" }
        $t = (Get-Item -LiteralPath $v -Force).LastWriteTime
        if ($t -lt $commitTime) { Fail "-Passed ${k}: $v was last written $t, before the tip commit ($commitTime): not evidence for it" }
        $declared += [ordered]@{ name = $k.Trim(); ran_by = 'declared'; evidence = (Full $v) }
    }
    $log = Join-Path $L.Path ".lane\verify_$($sha.Substring(0, 8))_$(Get-Date -Format yyyyMMdd_HHmmss).log"
    $null = [IO.Directory]::CreateDirectory((Split-Path $log -Parent))
    $checks = @(); $ok = $true
    $py = Join-Path $L.Path 'research\tools\ocr\.venv\Scripts\python.exe'
    # What the diff needs (Get-VerifyPlan; against the fork from main): the builds the lane's own lock runs one after the other in one
    # background process (the unit tests, then the release DLL and / or the bench when the diff changed their inputs) while the lints
    # run here. The fresh clone's second unit-test run left verify on 27 Nov 2026 (the owner: "Too many checks"; the export check of
    # the release steps still builds a clean snapshot: tools\build\export_check.ps1).
    $fork = @(GitIn $L.Path merge-base $MainBranch $sha)[0]
    if ($script:GitCode -or $fork -notmatch '^[0-9a-f]{40}$') { Fail "no merge-base of the tip with ${MainBranch}: sync the lane first" }
    $diffPaths = @(GitIn $L.Path diff --name-only --no-renames $fork $sha | Where-Object { $_ })
    if ($script:GitCode) { Fail "git diff of the lane against its fork from $MainBranch failed: not verified (fails closed)" }
    $plan = Get-VerifyPlan $diffPaths
    $ff = Test-FeaturesFirst
    $lint = $plan.Unit   # (any build input: the lints; documents only: none)
    Say "verify $Name ($($sha.Substring(0, 8))): $($plan.Why)"
    if ($ff) {   # (any build input: both builds; documents only: none, as before)
        $plan = [pscustomobject]@{ Unit = $false; Release = $plan.Unit; Bench = $plan.Unit; Why = 'features first: the builds, the lints and the decisions' }
        Say "verify $Name ($($sha.Substring(0, 8))): features first (the release and bench builds, the three lints and the decisions; no unit test: $(Join-Path (StateDir) 'features_first.flag'))"
    }
    $proof = @(Get-ProofPaths $diffPaths)
    if ($proof.Count) { Say "hint: a proof pair is owed (flbench prove, the affected screen and size only; CONTRIBUTING.md section 7 'Test runs'): the diff changes what reaches the graphics card: $(($proof | Select-Object -First 4) -join ', ')" }
    # (an array from the start: @() + 'test' + 'release' is two items, 'test' + 'release' one string, "testrelease")
    $targets = [string[]]@(@(@('test', $plan.Unit), @('release', $plan.Release), @('bench', $plan.Bench)) | Where-Object { $_[1] } | ForEach-Object { $_[0] })
    $skipped = { param([string]$n, [string]$why) [ordered]@{ name = $n; ran_by = 'lane.ps1'; exit = 0; seconds = 0; skipped = $true; detail = "skipped: $why" } }
    $bgDir = Join-Path $L.Path ".lane\verify_bg_$($sha.Substring(0, 8))"
    if (Test-Path -LiteralPath $bgDir) { [IO.Directory]::Delete($bgDir, $true) }
    $null = [IO.Directory]::CreateDirectory($bgDir)
    $q = { param($s) "'" + ($s -replace "'", "''") + "'" }
    # (FLVIBED_RUN_UNIT: a 'test' wanted here is run, not only linked: build.cmd :unitrun)
    $bgScript = "`$ErrorActionPreference = 'Continue'; `$env:FLVIBED_RUN_UNIT = '1'`n" +
        "foreach (`$t in $(if ($targets.Count) { ($targets | ForEach-Object { "'$_'" }) -join ', ' } else { '@()' })) {`n" +
        "  `$sw = [Diagnostics.Stopwatch]::StartNew()`n" +
        "  `$o = @(& $(& $q (Join-Path $L.Path 'tools\build\buildlock.ps1')) `$t 2>&1 | ForEach-Object { `"`$_`" })`n" +
        "  `$c = `$LASTEXITCODE`n" +
        "  [IO.File]::WriteAllLines((Join-Path $(& $q $bgDir) (`$t + '.out')), [string[]]`$o)`n" +
        "  [IO.File]::WriteAllText((Join-Path $(& $q $bgDir) (`$t + '.code')), `"`$c `$([int]`$sw.Elapsed.TotalSeconds)`")`n" +
        "}`n"
    $pw = (Get-Process -Id $PID).Path
    $bgp = Start-Process -FilePath $pw -ArgumentList "-NoProfile -NonInteractive -EncodedCommand $([Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($bgScript)))" -WindowStyle Hidden -PassThru
    $null = $bgp.Handle   # (keeps the exit code readable after the exit)
    Say "verify $Name ($($sha.Substring(0, 8))): $(if ($targets.Count) { "builds $($targets -join ', ') in the background (pid $($bgp.Id)), beside the lints" } else { 'no build, no lint: documents only (the commit hooks are their checks)' })"
    $bgRuns = @(
        @{ name = 'unit'; target = 'test'; want = $plan.Unit },
        @{ name = 'release'; target = 'release'; want = $plan.Release },
        @{ name = 'bench'; target = 'bench'; want = $plan.Bench }
    )
    $runs = @(
        @{ name = 'module_lint'; run = { & $py -I (Join-Path $L.Path 'tools\test\module_lint.py') --enforce 2>&1 } },
        # the one clock's ratchet and the waits with no bound (bench v2 B2 step 1, B9 day one, 22 Nov 2026); a lane from before them
        # has neither file: sync it onto main first
        @{ name = 'clock_lint'; run = { $t = Join-Path $L.Path 'tools\test\clock_lint.py'; if (Test-Path -LiteralPath $t) { & $py -I $t 2>&1 } else { 'tools\test\clock_lint.py is not in the lane: lane.ps1 sync first'; $global:LASTEXITCODE = 1 } } },
        @{ name = 'wait_lint'; run = { $t = Join-Path $L.Path 'tools\test\wait_lint.py'; if (Test-Path -LiteralPath $t) { & $py -I $t 2>&1 } else { 'tools\test\wait_lint.py is not in the lane: lane.ps1 sync first'; $global:LASTEXITCODE = 1 } } }
    )
    $got = @{}
    $note = {
        param([string]$n, [int]$code, [int]$secs, [string[]]$out)
        Add-Content -LiteralPath $log -Value (@("==== ${n}: exit $code, $secs s") + $out)
        $detail = ($out | Select-Object -Last 1)
        if ($n -eq 'release' -and $code -eq 0) {
            $info = (Get-Content -LiteralPath (Join-Path $L.Path 'build\release\build_info.txt') -ErrorAction SilentlyContinue | Select-Object -First 1)
            if ($info -notmatch "^$($sha.Substring(0, 7))[0-9a-f]* src:clean ") { $code = 99; $detail = "build_info.txt does not name the clean tip: $info" } else { $detail = $info }
        }
        Say "  ${n}: exit $code, $secs s: $detail"
        $got[$n] = [ordered]@{ name = $n; ran_by = 'lane.ps1'; exit = $code; seconds = $secs; detail = "$detail" }
    }
    foreach ($c in $runs) {
        if (-not $lint) { $got[$c.name] = & $skipped $c.name $plan.Why; continue }   # (documents only: the lints read no document)
        Say "verify $Name ($($sha.Substring(0, 8))): $($c.name) ..."
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $ErrorActionPreference = 'Continue'
        $out = @(& $c.run | ForEach-Object { "$_" })
        $code = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
        & $note $c.name $code ([int]$sw.Elapsed.TotalSeconds) $out
    }
    if ($targets.Count) { Say "verify $Name ($($sha.Substring(0, 8))): waiting for $($targets -join ', ') (pid $($bgp.Id)) ..." }
    $bgp.WaitForExit()
    foreach ($b in $bgRuns) {
        if (-not $b.want) { $got[$b.name] = & $skipped $b.name $(if ($b.name -eq 'unit') { $plan.Why } else { $plan.Why -replace '^.*?; ', '' }); continue }
        $cf = Join-Path $bgDir "$($b.target).code"; $of = Join-Path $bgDir "$($b.target).out"
        $cv = if (Test-Path -LiteralPath $cf) { ([IO.File]::ReadAllText($cf).Trim() -split ' ') } else { @() }
        $out = if (Test-Path -LiteralPath $of) { @([IO.File]::ReadAllLines($of)) } else { @() }
        if ($cv.Count -eq 2 -and $cv[0] -match '^-?\d+$' -and $cv[1] -match '^\d+$') { & $note $b.name ([int]$cv[0]) ([int]$cv[1]) $out }
        else { & $note $b.name 97 0 ($out + "the background build ended (exit $($bgp.ExitCode)) without its result file: not verified") }
    }
    try { [IO.Directory]::Delete($bgDir, $true) } catch { Say "(the background's folder was not removed: $($_.Exception.Message))" }
    # THE DECISIONS, on the bench just built: every stored scene of the flight HUD (scenes.tsv beside the models) drawn as the game
    # draws it, each frame judged against tools\bench\decided\ (tests\game\bench_decisions.ps1, the net `decisions`; this copy's, on the
    # lane's bench and scenes): exit 5 = a frame contradicts a decided row or lacks what its scene must show, named; any other failure =
    # not judged (the install, a model, the list, a lane from before it), which is no pass either
    if (-not $plan.Bench) { $got['decisions'] = & $skipped 'decisions' ($plan.Why -replace '^.*?; ', '') }
    elseif ($got['bench'].exit -ne 0) { & $note 'decisions' 96 0 @('not judged: the bench did not build') }
    elseif (-not (Test-Path -LiteralPath (Join-Path $L.Path 'tools\bench\flight\decisions.cpp'))) { & $note 'decisions' 1 0 @('flbench core --decisions is not in the lane: lane.ps1 sync first') }
    else {
        Say "verify $Name ($($sha.Substring(0, 8))): decisions ..."
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $out = @(& (Join-Path $Here 'tests\game\bench_decisions.ps1') -Root $L.Path)
        & $note 'decisions' $LASTEXITCODE ([int]$sw.Elapsed.TotalSeconds) $out
    }
    # (the marker's order: unit, release, bench, the decisions, then the lints; a skipped one is in it with why)
    # (features first: no unit test, so the full gate - the flag gone, -Wide, a train - refuses this marker)
    foreach ($n in @($(if (-not $ff) { 'unit' }), 'release', 'bench', 'decisions' | Where-Object { $_ }) + @($runs | ForEach-Object { $_.name })) {
        if (-not $got.ContainsKey($n)) { $got[$n] = [ordered]@{ name = $n; ran_by = 'lane.ps1'; exit = 96; seconds = 0; detail = 'did not run' } }
        $checks += $got[$n]
        if ($got[$n].exit -ne 0) { $ok = $false }
    }
    if (@(GitIn $L.Path rev-parse HEAD)[0] -ne $sha -or @(Get-Dirty $L.Path).Count) { Fail 'the lane changed while it was verified: run verify again' }
    if (-not $ok) { Say "FAILED: no marker written (log: $log)"; exit 1 }
    $commits = foreach ($id in @(GitIn $L.Path rev-list "$MainBranch..$sha" | Where-Object { $_ })) {
        @{ Id = $id.Substring(0, 8); Message = (@(GitIn $L.Path log -1 --format=%B $id) -join "`n"); Files = @(GitIn $L.Path diff-tree --no-commit-id --name-only -r $id) }
    }
    $unchecked = @(Get-UncheckedFixes $commits)
    if ($unchecked.Count) { Say "reminder: fix commits without a test change: $($unchecked -join ', ') (a check only if the bug could plausibly return; nothing to do otherwise)" }
    $marker = [ordered]@{ lane = $Name; branch = $L.Branch; commit = $sha; main = @(GitIn $Main rev-parse $MainBranch)[0]; by = (Get-Owner)
                          time = (Get-Date -Format s); ok = $true; checks = @($checks) + @($declared); log = $log }
    if ($ff) { $marker['features_first'] = $plan.Why }
    $mf = Get-Marker $L.Path $sha
    [IO.File]::WriteAllText($mf, ($marker | ConvertTo-Json -Depth 5))
    Say "verified: $mf"
}

# ---------------------------------------------------------------- merge
# The coverage of a merge (21 Nov 2026, the verifier of 297_, check 1: the verifier runs the subject nets only, so nothing held the wide
# set before main). -> @{ Wide; Covered; Missing; From; Error }: the nets the lane's diff against main reaches (nets.ps1 -Changed
# -Reach: each path's nets by main's map plus the lane's, so a lane narrowing its own map narrows nothing; a path either map leaves
# unmapped = every net), the ones that passed on exactly this tip (each record nets.ps1 wrote in
# <lane>\.lane\nets\<tip>_*.json after a -Changed run passed with its preflight ok; the marker's unit tests = unit_tests), and what is
# left. Missing empty = the merge may go; a train merges by itself (Start-Train), never through here.
# Without -Wide (the default since the maintainer's word of 22 Nov 2026, quoted in the header) the set is the SUBJECT nets (nets.ps1 -Changed
# -Verify -Reach: "REACH VERIFY"), and a record of an earlier tip of the lane counts when that tip differs from this one only by a rebase
# onto main (Test-RebaseEqual). With -Wide the set is the wide one and only this very tip's records count (the bench takeover).
# -> @{ Set; Wide (= Set, the old name); Covered; Missing; From; Error }
# Is $Old the same lane work as $New, rebased? git range-diff of merge-base(old, main)..old against merge-base(new, main)..new: the same
# number of commits, every pair "=" (the same patch and message; a hunk or a message that changed shows "!", a commit added or
# dropped "<" / ">"), or "!" only for moved hunk headers (Test-SameButHunkHeaders). A commit git no longer has, a git failure, an empty
# range: not equal (fails closed). -> '' equal, else the reason
function Test-RebaseEqual([string]$Wt, [string]$Old, [string]$New) {
    $null = GitIn $Wt cat-file -e "$Old^{commit}"; if ($script:GitCode) { return 'that commit is gone from the repository' }
    $bo = @(GitIn $Wt merge-base $Old $MainBranch)[0]; $bn = @(GitIn $Wt merge-base $New $MainBranch)[0]
    if ($bo -notmatch '^[0-9a-f]{40}$' -or $bn -notmatch '^[0-9a-f]{40}$') { return 'no merge-base with main' }
    $no = @(GitIn $Wt rev-list "$bo..$Old" | Where-Object { $_ }); $nn = @(GitIn $Wt rev-list "$bn..$New" | Where-Object { $_ })
    if (-not $nn.Count -or $no.Count -ne $nn.Count) { return "$($no.Count) commit(s) there, $($nn.Count) here" }
    $o = @(GitIn $Wt range-diff --no-color "$bo..$Old" "$bn..$New")
    if ($script:GitCode) { return "git range-diff failed: $(($o | Select-Object -First 1))" }
    $pairs = @($o | Where-Object { $_ -match '^\s*(\d+|-):\s+([0-9a-f]+|-+)\s+([=!<>])\s+(\d+|-):\s+([0-9a-f]+|-+)' })
    $eq = @($pairs | Where-Object { $_ -match '^\s*\d+:\s+[0-9a-f]+\s+=\s+\d+:\s+[0-9a-f]+' })
    if ($pairs.Count -ne $nn.Count -or $eq.Count -ne $nn.Count) {
        $h = Test-SameButHunkHeaders $Wt $no $nn
        if ($h) { return "range-diff: $($eq.Count) of $($nn.Count) commit(s) equal; $h" }
    }
    ''
}
# range-diff marks a commit "!" when only a hunk header moved: main edited the file elsewhere, so the "@@ ... @@ <function context>"
# line (and the blob ids of the "index" line) of the lane's patch changed while every line it adds, removes or keeps as context is the
# same (22 Nov 2026: lane benchu4, 4 commits "!" for tools\bench\README.md's headers only, and a merge asked for 14 nets again).
# Pairs the commits in order (rev-list, newest first, both sides): each pair the same author and message, one parent each, and the
# same patch once its "index" lines are dropped and its "@@" lines cut to "@@" (the files, the added, removed and context lines all
# compared). A merge commit, a binary patch (no lines to compare) or any other difference: not equal. -> '' equal, else the reason
function Get-PatchKey([string[]]$Lines) {
    foreach ($l in $Lines) {
        if ($l -match '^index [0-9a-f]+\.\.[0-9a-f]+') { continue }
        if ($l.StartsWith('@@ ')) { '@@'; continue }
        $l
    }
}
function Test-SameButHunkHeaders([string]$Wt, [string[]]$Old, [string[]]$New) {
    if (-not $New.Count -or $Old.Count -ne $New.Count) { return "$($Old.Count) commit(s) there, $($New.Count) here" }
    for ($i = 0; $i -lt $New.Count; $i++) {
        $o = $Old[$i]; $n = $New[$i]; $at = "commit $($New.Count - $i) ($($n.Substring(0, 8)))"
        $po = @(GitIn $Wt rev-list --parents -n 1 $o); $co = $script:GitCode
        $pn = @(GitIn $Wt rev-list --parents -n 1 $n); $cn = $script:GitCode
        if ($co -or $cn -or ("$($po[0])" -split ' ').Count -ne 2 -or ("$($pn[0])" -split ' ').Count -ne 2) { return "${at}: not a one-parent commit on both sides" }
        $mo = @(GitIn $Wt log -1 --format='%an <%ae>%n%B' $o); $mn = @(GitIn $Wt log -1 --format='%an <%ae>%n%B' $n)
        if (($mo -join "`n") -cne ($mn -join "`n")) { return "${at}: its author or message differs" }
        $do = @(GitIn $Wt diff-tree -p --no-commit-id --no-color --no-ext-diff $o); $c1 = $script:GitCode
        $dn = @(GitIn $Wt diff-tree -p --no-commit-id --no-color --no-ext-diff $n); $c2 = $script:GitCode
        if ($c1 -or $c2 -or -not $dn.Count) { return "${at}: git diff-tree failed or showed no patch" }
        if (@($do + $dn | Where-Object { $_ -match '^(Binary files .* differ|GIT binary patch)$' }).Count) { return "${at}: a binary patch (nothing to compare line by line)" }
        if ((@(Get-PatchKey $do) -join "`n") -cne (@(Get-PatchKey $dn) -join "`n")) { return "${at}: its patch differs beyond the hunk headers" }
    }
    ''
}
# The waiver's second tip rule, SHIPPED-EQUAL (22 Nov 2026, audit 333_ W2: three times that day - E1, B6, a sequences merge - a rebase
# onto main needed a both-sides conflict resolution in a bench-only file, tools\bench\*, the tip was no longer rebase-equal, and the
# ~6-10 min game short check ran again although no shipped file had changed). A waiver for $Old stands for $New when every path whose
# diff differs between the two (merge-base(old, main)..old against merge-base(new, main)..new, per path: the patch with its "index"
# lines dropped and its "@@" lines cut, as Test-SameButHunkHeaders compares; a binary patch is compared whole, blob ids and all) is no
# DLL input: $ShippedOf (Get-ShippedPaths; the self-test feeds its own) names none of them. And the new tip has its own fresh verify
# marker (Test-OwnMarker: unit tests, release build, lints on THIS commit, not carried). Any shipped path that differs,
# a git failure, a commit gone, an unreadable classification or a missing marker: not equal (fails closed).
# -> @{ Error ('' = equal); Rule (the merge record's line); Differ (the paths whose diff differs) }
function Get-PathPatches([string[]]$Lines) {
    $by = [ordered]@{}; $cur = ''; $buf = [Collections.Generic.List[string]]::new()
    $put = { if ($cur) { $bin = @($buf | Where-Object { $_ -match '^(Binary files .* differ|GIT binary patch)$' }).Count
                         $by[$cur] = $(if ($bin) { 'BINARY' + "`n" + ($buf -join "`n") } else { (@(Get-PatchKey $buf) -join "`n") }) } }
    foreach ($raw in @($Lines)) {
        $l = "$raw" -replace "`r$", ''
        if ($l -match '^diff --git a/(.+) b/(.+)$') { & $put; $cur = $Matches[2]; $buf = [Collections.Generic.List[string]]::new() }
        if ($cur) { $buf.Add($l) }
    }
    & $put
    $by
}
function Test-ShippedEqual([string]$Wt, [string]$Old, [string]$New, [scriptblock]$ShippedOf) {
    $res = [pscustomobject]@{ Error = ''; Rule = ''; Differ = @() }
    $null = GitIn $Wt cat-file -e "$Old^{commit}"; if ($script:GitCode) { $res.Error = 'that commit is gone from the repository'; return $res }
    $bo = @(GitIn $Wt merge-base $Old $MainBranch)[0]; $bn = @(GitIn $Wt merge-base $New $MainBranch)[0]
    if ($bo -notmatch '^[0-9a-f]{40}$' -or $bn -notmatch '^[0-9a-f]{40}$') { $res.Error = 'no merge-base with main'; return $res }
    $do = @(GitIn $Wt -c core.autocrlf=false diff --no-color --no-renames --no-ext-diff --no-textconv $bo $Old); $c1 = $script:GitCode
    $dn = @(GitIn $Wt -c core.autocrlf=false diff --no-color --no-renames --no-ext-diff --no-textconv $bn $New); $c2 = $script:GitCode
    if ($c1 -or $c2 -or -not $dn.Count) { $res.Error = 'git diff failed or the new tip has no diff'; return $res }
    $po = Get-PathPatches $do; $pn = Get-PathPatches $dn
    $paths = @(@($po.Keys) + @($pn.Keys) | Select-Object -Unique | Sort-Object)
    $res.Differ = @($paths | Where-Object { "$($po[$_])" -cne "$($pn[$_])" })
    $sh = if ($res.Differ.Count) { & $ShippedOf $res.Differ } else { [pscustomobject]@{ Error = ''; Shipped = @() } }
    if (-not $sh -or $sh.Error) { $res.Error = "the paths that differ ($($res.Differ -join ', ')) could not be classified: $(if ($sh) { $sh.Error } else { 'no answer' })"; return $res }
    if (@($sh.Shipped).Count) { $res.Error = "a shipped (DLL-input) path's diff differs: $(@($sh.Shipped | Select-Object -First 3) -join '; ')"; return $res }
    $res.Rule = "shipped-equal: the diff of every DLL-input path is the same on $($Old.Substring(0, 8)) and $($New.Substring(0, 8)); $(if ($res.Differ.Count) { "only $($res.Differ -join ', ') differ$(if ($res.Differ.Count -eq 1) { 's' }) (no build input, no game net in main's map or the lane's)" } else { 'no path differs (the commits or their messages do)' })"
    $res
}
# A passing verify marker of exactly this commit, written by verify (not carried from another tree): '' or the reason.
function Test-OwnMarker([string]$Wt, [string]$Tip) {
    $f = Get-Marker $Wt $Tip
    if (-not (Test-Path -LiteralPath $f)) { return "no verify marker of its own ($f)" }
    try { $m = Get-Content -LiteralPath $f -Raw | ConvertFrom-Json -DateKind String } catch { return "its marker does not read ($($_.Exception.Message))" }
    if ($m.PSObject.Properties['carried_from'] -and "$($m.carried_from)") { return "its marker is carried from $("$($m.carried_from)".Substring(0, [Math]::Min(8, "$($m.carried_from)".Length))), not its own verify (lane.ps1 verify)" }
    $bad = @(Get-MarkerNeed $false | Where-Object { $n = $_; -not ($m.checks | Where-Object { $_.name -eq $n -and $_.ran_by -eq 'lane.ps1' -and $_.exit -eq 0 }) })
    if (-not $m.ok -or "$($m.commit)" -ne $Tip -or $bad.Count) { return "its marker does not pass it (ok $($m.ok), commit $($m.commit), missing / failed: $($bad -join ', '))" }
    ''
}
# ---------------------------------------------------------------- the nets record's third tip rule, OUTPUT-EQUAL (audit 333_ W3)
# 22 Nov 2026: lane bench-e2's subject nets passed on c00d0b3a; its rebase onto main resolved one conflict (a header comment in
# tools\test\mptest\flmptest_classicref.h, both sides kept), so 7370feb3 was not rebase-equal and ~45 min of nets would have run again for
# no code change. A recorded run on an earlier tip $Old stands for $New when:
#   - $New has its own passing verify marker (Test-OwnMarker: not carried);
#   - every path whose diff differs between the two (merge-base(old, main)..old against merge-base(new, main)..new, per path as
#     Get-PathPatches: "index" lines dropped, "@@" lines cut) is a C / C++ source (Test-CompiledPath). Any other path (a script,
#     data, an ini, the reach map, build.cmd) is read by the nets as it is: refused;
#   - every build output the record's nets load (Get-NetOutputs: the unit exes, the bench, the dev / release / test DLLs) is
#     byte-identical between the new tip and the new tip with those paths put back as the old tip had them, built clean one after
#     the other in the same fresh clone folder (Invoke-OutputBuild), each PE file hashed with its link stamps, CodeView GUID and
#     __DATE__ / __TIME__ strings masked (Get-MaskedPeHash; audit 333_ W1's method). So the resolution changed nothing
#     the compiler kept: the nets that passed on $Old ran the same code, and the rest of the two trees differs only by main's
#     move, which rebase-equal accepts too.
# Any doubt (a git failure, a net with no known outputs, a build that fails, a file in one build only, a hash that differs, a PE
# file that does not parse): not equal, named (fails closed). $BuildOf (param($tip, $restore = @{ <path> = <commit or ''> }, $nets)
# -> @{ Error; Hashes = @{ A = @{ <file> = <hash> } (the tip); B = @{ ... } (the tip with $restore) } }) is the builder: merge's
# runs Get-NetOutputs and Invoke-OutputBuild, lane_selftest.ps1 feeds its own. -> @{ Error ('' = equal); Rule; Differ; Detail }
function Test-CompiledPath([string]$Path) { ($Path -replace '\\', '/') -match '(?i)\.(c|cc|cpp|cxx|h|hh|hpp|hxx|inl)$' }
# The outputs a net loads, by the reach map's command (main's map and the lane's: both must agree it is known). A unit net: its
# build folder; the bench net: build\bench; a game net (a command with {I}): the dev and release DLLs and the multiplayer test DLL.
# -> @{ Error; Targets = @('test', ...) }
function Get-NetOutputs([string[]]$Nets, [string[]]$Maps) {
    $res = [pscustomobject]@{ Error = ''; Targets = @() }
    $cmds = @{}
    foreach ($mp in $Maps) {
        if (-not (Test-Path -LiteralPath $mp)) { $res.Error = "the reach map $mp is missing"; return $res }
        try { $d = Import-PowerShellDataFile -LiteralPath $mp } catch { $res.Error = "the reach map $mp does not load ($($_.Exception.Message))"; return $res }
        foreach ($k in $d.Nets.Keys) { $cmds["$mp|$k"] = "$($d.Nets[$k])" }
    }
    $t = [Collections.Generic.List[string]]::new()
    foreach ($n in $Nets) {
        foreach ($mp in $Maps) {
            $c = $cmds["$mp|$n"]
            if (-not $c) { $res.Error = "the net $n is not in $mp"; return $res }
            $add = if ($c -match '^tools\\build\\buildlock\.ps1 (test|testasan|testubsan)$') { @($Matches[1]) }
                   elseif ($c -match '^tests\\game\\bench_(level1|decisions)\.ps1') { @('bench') }
                   elseif ($c -match '\{I\}') { @('dev', 'release', 'mptest') }
                   else { $null }
            if ($null -eq $add) { $res.Error = "the net $n ($c) has no known build outputs to compare"; return $res }
            foreach ($a in $add) { if (-not $t.Contains($a)) { $t.Add($a) } }
        }
    }
    $res.Targets = @($t)
    $res
}
# SHA-256 of a PE32 file with what a rebuild of the same code changes masked: the COFF TimeDateStamp, the optional header's
# CheckSum, the export directory's stamp, each debug entry's stamp, its CodeView (RSDS) GUID + age and the tool data entries
# (VC feature / POGO / repro / ex-characteristics), every __DATE__ / __TIME__ string, and every $Mask string (ASCII and UTF-16,
# case-insensitive: the clone folder's name in __FILE__ and the PDB path). Throws on a file that is no PE32.
function Get-MaskedPeHash([string]$Path, [string[]]$Mask = @()) {
    $b = [IO.File]::ReadAllBytes($Path)
    function Z([int]$o, [int]$n) { if ($o -lt 0 -or $o + $n -gt $b.Length) { throw "${Path}: an offset outside the file" }; [Array]::Clear($b, $o, $n) }
    function U16([int]$o) { [BitConverter]::ToUInt16($b, $o) }
    function U32([int]$o) { [long][BitConverter]::ToUInt32($b, $o) }
    if ($b.Length -lt 0x40) { throw "${Path}: no PE file" }
    $pe = U32 0x3C
    if ($pe + 0x80 -gt $b.Length -or (U32 $pe) -ne 0x4550) { throw "${Path}: no PE file" }
    $coff = $pe + 4; $nsec = U16 ($coff + 2); $optsz = U16 ($coff + 16)
    Z ($coff + 4) 4
    $opt = $coff + 20
    if ((U16 $opt) -ne 0x10B) { throw "${Path}: not PE32" }
    Z ($opt + 64) 4
    $ddir = $opt + 96; $so = $opt + $optsz
    $secs = @(for ($i = 0; $i -lt $nsec; $i++) { $o = $so + 40 * $i; , @((U32 ($o + 12)), [Math]::Max((U32 ($o + 8)), (U32 ($o + 16))), (U32 ($o + 20))) })
    function Off([int]$r) { foreach ($s in $secs) { if ($s[0] -le $r -and $r -lt $s[0] + $s[1]) { return $r - $s[0] + $s[2] } }; throw "${Path}: RVA $r in no section" }
    $erva = U32 $ddir
    if ($erva) { Z ((Off $erva) + 4) 4 }
    $drva = U32 ($ddir + 48); $dsz = U32 ($ddir + 52)
    if ($drva) {
        $d = Off $drva
        for ($k = 0; $k -lt [int]($dsz / 28); $k++) {
            $e = $d + 28 * $k
            Z ($e + 4) 4
            $typ = U32 ($e + 12); $size = U32 ($e + 16); $rawp = U32 ($e + 24)
            if ($typ -eq 2 -and $rawp + 24 -le $b.Length -and (U32 $rawp) -eq 0x53445352) { Z ($rawp + 4) 20 }
            elseif ($typ -in 12, 13, 16, 20 -and $size) { Z $rawp $size }
        }
    }
    $txt = [Text.Encoding]::Latin1.GetString($b)
    $rx = @('(?<![0-9:])[0-2][0-9]:[0-5][0-9]:[0-5][0-9](?![0-9:])|(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [ 0-3][0-9] 20[0-9][0-9]')
    foreach ($m in @($Mask | Where-Object { $_ })) { $rx += [regex]::Escape($m); $rx += (($m.ToCharArray() | ForEach-Object { [regex]::Escape("$_") + '\x00' }) -join '') }
    foreach ($p in $rx) { foreach ($mt in [regex]::Matches($txt, $p, 'IgnoreCase')) { Z $mt.Index $mt.Length } }
    ([BitConverter]::ToString([Security.Cryptography.SHA256]::HashData($b)) -replace '-', '').ToLowerInvariant()
}
$script:OutputDirs = @{ test = 'build\test'; testasan = 'build\testasan'; testubsan = 'build\testubsan'; bench = 'build\bench'; dev = 'build\dev'; release = 'build\release'; mptest = 'build\mptest' }
# The real builder: a fresh clone of the lane (.lane\fresh_<8 hex>: buildlock gives it its own lock), the shared folders linked as
# a new lane links them (Get-ShareList), build\sdl3 copied from main for the DLL targets; every target built clean (the unit targets each
# in its own process: their own locks; the rest one after another in one process). The two trees are built ONE AFTER THE OTHER in
# the SAME folder, made anew for each: MSVC names an anonymous namespace by a hash of the source's full path, so two folders give
# two layouts (measured 22 Nov 2026 on bench-e2: flbench.exe 89,776 bytes and the asan fltest.exe 562,986 bytes apart between two
# folders, the clang-built ubsan fltest.exe equal).
# $Trees: @{ A = @{ Commit; Restore = @{ <path> = <commit or ''> } }; B = ... } (Restore: a path taken from that commit, '' = deleted).
# -> @{ Error; Hashes = @{ A = @{ file = hash }; B = @{ ... } }; Logs }
function Invoke-OutputBuild($L, [string]$Key, $Trees, [string[]]$Targets) {
    $res = [pscustomobject]@{ Error = ''; Hashes = @{}; Logs = @() }
    $procs = @()
    $pwshExe = (Get-Process -Id $PID).Path
    $h8 = ([BitConverter]::ToString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes("output-equal $Key"))) -replace '-', '').Substring(0, 8).ToLowerInvariant()
    $dir = Join-Path $L.Path ".lane\fresh_$h8"
    $kr = Join-Path $L.Path ".lane\outeq_$($Key.Substring(0, 8))"
    try {
        if (Test-Path -LiteralPath $kr) { [IO.Directory]::Delete($kr, $true) }
        foreach ($side in 'A', 'B') {
            $procs = @()
            Remove-FreshCheck $dir $L.Path
            $o = GitIn $Main clone --shared --no-checkout --quiet $L.Path $dir
            if ($script:GitCode) { $res.Error = "git clone failed: $($o -join ' ')"; return $res }
            $o = GitIn $dir -c advice.detachedHead=false checkout --quiet $Trees[$side].Commit
            if ($script:GitCode) { $res.Error = "git checkout failed: $($o -join ' ')"; return $res }
            foreach ($p in @($Trees[$side].Restore.Keys)) {
                $from = "$($Trees[$side].Restore[$p])"
                if ($from) { $o = GitIn $dir checkout --quiet $from -- $p; if ($script:GitCode) { $res.Error = "git checkout $($from.Substring(0, 8)) -- $p failed: $($o -join ' ')"; return $res } }
                else { $f = Join-Path $dir $p; if (Test-Path -LiteralPath $f) { [IO.File]::Delete($f) } }
            }
            foreach ($rel in Get-ShareList) {
                $target = Join-Path $Main $rel
                if (-not (Test-Path -LiteralPath $target -PathType Container)) { continue }
                $link = Join-Path $dir $rel
                $null = [IO.Directory]::CreateDirectory((Split-Path $link -Parent))
                $null = New-Item -ItemType Junction -Path $link -Target $target
            }
            if (@($Targets | Where-Object { $_ -in 'dev', 'release', 'mptest' }).Count) { Copy-Tree (Join-Path $Main 'build\sdl3') (Join-Path $dir 'build\sdl3') }
            # the unit targets each alone (own locks), the others in a row (build.cmd runs a unit build's tests after it: a failing
            # test fails the build here too; the clones have no build\bench\texts.tsv, so the sweeps take their built-in texts)
            $groups = @(@($Targets | Where-Object { $_ -in 'test', 'testasan', 'testubsan' } | ForEach-Object { , @($_) })) + $(if (@($Targets | Where-Object { $_ -notin 'test', 'testasan', 'testubsan' }).Count) { , @(@($Targets | Where-Object { $_ -notin 'test', 'testasan', 'testubsan' })) } else { @() })
            $gi = 0
            foreach ($g in $groups) {
                $gi++
                $log = Join-Path $L.Path ".lane\outeq_$($Key.Substring(0, 8))_${side}_$gi.log"; $res.Logs += $log
                $cmd = "`$env:FLVIBED_RUN_UNIT = '1'; " + (@($g | ForEach-Object { "& '$(Join-Path $dir 'tools\build\buildlock.ps1')' $_ *>&1; if (`$LASTEXITCODE) { 'OUTEQ BUILD FAILED $_'; exit 1 }" }) -join '; ') + "; 'OUTEQ BUILD DONE'"
                $procs += [pscustomobject]@{ P = (Start-Process -FilePath $pwshExe -ArgumentList @('-NoProfile', '-NonInteractive', '-Command', $cmd) -RedirectStandardOutput $log -RedirectStandardError "$log.err" -WindowStyle Hidden -PassThru); Log = $log; What = "$side $($g -join ',')" }
            }
            foreach ($p in $procs) { $p.P.WaitForExit() }
            foreach ($p in $procs) {
                $t = if (Test-Path -LiteralPath $p.Log) { [IO.File]::ReadAllText($p.Log) } else { '' }
                if ($p.P.ExitCode -ne 0 -or $t -notmatch 'OUTEQ BUILD DONE') { $res.Error = "the build $($p.What) failed (exit $($p.P.ExitCode); $($p.Log))"; return $res }
            }
            $hs = @{}
            foreach ($tg in $Targets) {
                $od = Join-Path $dir $script:OutputDirs[$tg]
                $files = @(Get-ChildItem -LiteralPath $od -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.exe', '.dll' })
                if (-not $files.Count) { $res.Error = "the build $side $tg left no .exe / .dll in $od"; return $res }
                # (each output kept in .lane\outeq_<key8>\<side>\ until the next comparison: a difference can be looked at)
                $keep = Join-Path $kr "$side\$($script:OutputDirs[$tg])"
                $null = [IO.Directory]::CreateDirectory($keep)
                foreach ($f in $files) { [IO.File]::Copy($f.FullName, (Join-Path $keep $f.Name), $true); $hs["$($script:OutputDirs[$tg])\$($f.Name)"] = Get-MaskedPeHash $f.FullName }
            }
            $res.Hashes[$side] = $hs
        }
        $res
    } catch { $res.Error = "the output build failed: $($_.Exception.Message)"; $res }
    finally {
        foreach ($p in $procs) { if (-not $p.P.HasExited) { try { $p.P.Kill($true) } catch {} } }
        try { Remove-FreshCheck $dir $L.Path } catch { Write-Host "  (the output-equal clone $dir was not removed: $($_.Exception.Message))" }
    }
}
function Test-OutputEqual([string]$Wt, [string]$Old, [string]$New, [string[]]$Nets, [scriptblock]$BuildOf) {
    $res = [pscustomobject]@{ Error = ''; Rule = ''; Differ = @(); Detail = @() }
    $null = GitIn $Wt cat-file -e "$Old^{commit}"; if ($script:GitCode) { $res.Error = 'that commit is gone from the repository'; return $res }
    $mk = Test-OwnMarker $Wt $New
    if ($mk) { $res.Error = "this tip has $mk"; return $res }
    $bo = @(GitIn $Wt merge-base $Old $MainBranch)[0]; $bn = @(GitIn $Wt merge-base $New $MainBranch)[0]
    if ($bo -notmatch '^[0-9a-f]{40}$' -or $bn -notmatch '^[0-9a-f]{40}$') { $res.Error = 'no merge-base with main'; return $res }
    $do = @(GitIn $Wt -c core.autocrlf=false diff --no-color --no-renames --no-ext-diff --no-textconv $bo $Old); $c1 = $script:GitCode
    $dn = @(GitIn $Wt -c core.autocrlf=false diff --no-color --no-renames --no-ext-diff --no-textconv $bn $New); $c2 = $script:GitCode
    if ($c1 -or $c2 -or -not $dn.Count) { $res.Error = 'git diff failed or the new tip has no diff'; return $res }
    $po = Get-PathPatches $do; $pn = Get-PathPatches $dn
    $res.Differ = @(@(@($po.Keys) + @($pn.Keys) | Select-Object -Unique | Sort-Object) | Where-Object { "$($po[$_])" -cne "$($pn[$_])" })
    if (-not $res.Differ.Count) { $res.Error = 'no path differs (rebase-equal decides that case)'; return $res }
    $nb = @($res.Differ | Where-Object { -not (Test-CompiledPath $_) })
    if ($nb.Count) { $res.Error = "a path the nets read as it is differs: $(@($nb | Select-Object -First 3) -join ', ') (only C / C++ sources can be proven by their build outputs)"; return $res }
    $restore = @{}
    foreach ($p in $res.Differ) { $null = GitIn $Wt cat-file -e "${Old}:$p"; $restore[$p] = if ($script:GitCode) { '' } else { $Old } }
    $b = & $BuildOf $New $restore $Nets
    if (-not $b -or $b.Error) { $res.Error = "the build outputs could not be compared: $(if ($b) { $b.Error } else { 'no answer' })"; return $res }
    $ha = $b.Hashes['A']; $hb = $b.Hashes['B']
    if (-not $ha -or -not $hb -or -not $ha.Count) { $res.Error = 'the builds gave no hashes'; return $res }
    $names = @(@($ha.Keys) + @($hb.Keys) | Select-Object -Unique | Sort-Object)
    $bad = @($names | Where-Object { -not $ha.ContainsKey($_) -or -not $hb.ContainsKey($_) -or $ha[$_] -ne $hb[$_] })
    $res.Detail = @($names | ForEach-Object { "$_ $(if ($ha.ContainsKey($_)) { $ha[$_] } else { '(none)' }) / $(if ($hb.ContainsKey($_)) { $hb[$_] } else { '(none)' })" })
    if ($bad.Count) { $res.Error = "a build output differs: $(@($bad | Select-Object -First 3) -join ', ')"; return $res }
    $res.Rule = "output-equal: the nets record of $($Old.Substring(0, 8)) stands for $($New.Substring(0, 8)): only $($res.Differ -join ', ') differ$(if ($res.Differ.Count -eq 1) { 's' }) (C / C++ only), and the $($names.Count) build output(s) the nets load ($($names -join ', ')) are byte-identical, stamps masked, built from $($New.Substring(0, 8)) and from $($New.Substring(0, 8)) with those paths as $($Old.Substring(0, 8)) had them; this tip's own verify marker passes"
    $res
}
# Which of these paths ship: a build input of the DLL (buildlock.ps1's list, as nets.ps1's $BuildInputs: core, modules/*/src/*,
# build.cmd), or a path whose wide reach in main's map or the lane's (nets.ps1 -Files <path> -Reach -ReachFile <map>) holds a game net
# (a command with {I}) or that either map leaves unmapped. A nets.ps1 failure or a map that does not load: Error (fails closed).
# -> @{ Error; Shipped = @("<path>: why") }
function Get-ShippedPaths([string]$Wt, [string[]]$Paths) {
    $res = [pscustomobject]@{ Error = ''; Shipped = @() }
    $maps = @(@((Join-Path $Wt 'tools\test\nets_reach.psd1'), (Join-Path $Main 'tools\test\nets_reach.psd1')) | Select-Object -Unique)
    $game = @{}
    foreach ($mp in $maps) {
        if (-not (Test-Path -LiteralPath $mp)) { $res.Error = "the reach map $mp is missing"; return $res }
        try { $d = Import-PowerShellDataFile -LiteralPath $mp } catch { $res.Error = "the reach map $mp does not load ($($_.Exception.Message))"; return $res }
        $game[$mp] = @($d.Nets.Keys | Where-Object { "$($d.Nets[$_])" -match '\{I\}' })
    }
    $pwshExe = (Get-Process -Id $PID).Path
    $netsPs = Join-Path $Main 'tools\test\nets.ps1'   # (main's, as merge runs: $PSScriptRoot is empty where lane_selftest.ps1 loads this function)
    foreach ($p in $Paths) {
        $q = ($p -replace '\\', '/').TrimStart('/')
        if ($q -match '(?i)^(core/|modules/[^/]+/src/|build\.cmd$)') { $res.Shipped += "${q}: a build input of the DLL"; continue }
        if ($q.Contains(',')) { $res.Shipped += "${q}: a comma in the path (nets.ps1 -Files cannot name it)"; continue }
        foreach ($mp in $maps) {
            $ErrorActionPreference = 'Continue'
            $o = @(& $pwshExe -NoProfile -NonInteractive -File $netsPs -Lane $Wt -Changed -Files $q -Reach -ReachFile $mp 2>&1 | ForEach-Object { "$_" }); $code = $LASTEXITCODE
            $ErrorActionPreference = 'Stop'
            $rd = Read-ReachOutput $o $code 'REACH WIDE'
            if ($rd.Error) { $res.Error = "${q} by $mp`: $($rd.Error)"; return $res }
            if ($rd.Unmapped.Count) { $res.Shipped += "${q}: unmapped in $mp"; break }
            $g = @($rd.Set | Where-Object { $game[$mp] -contains $_ })
            if ($g.Count) { $res.Shipped += "${q}: reaches the game net(s) $($g -join ', ') by $mp"; break }
        }
    }
    $res
}
# nets.ps1 -Changed -Reach's output -> @{ Set (the nets of the "<tag>:" line); Unmapped (the "REACH UNMAPPED:" line's paths, 'none' =
# empty); Error }. A non-zero exit, no set line or no UNMAPPED line is an Error (fails closed: an older nets.ps1 that prints no
# UNMAPPED line cannot say a path is mapped). (Pure: tools\test\lane_selftest.ps1 feeds it lines.)
function Read-ReachOutput([string[]]$Lines, [int]$Code, [string]$Tag) {
    $res = [pscustomobject]@{ Set = @(); Unmapped = @(); Error = '' }
    $line = @($Lines | Where-Object { $_ -match "\] ${Tag}: " } | Select-Object -First 1)
    $um = @($Lines | Where-Object { $_ -match '\] REACH UNMAPPED: ' } | Select-Object -First 1)
    if ($Code -ne 0 -or -not $line.Count -or -not $um.Count) { $res.Error = "nets.ps1 -Changed -Reach exit ${Code}$(if (-not $um.Count -and $Code -eq 0) { ', no REACH UNMAPPED line' }): $(($Lines | Select-Object -Last 2) -join ' | ')"; return $res }
    $res.Set = @((($line[0] -split "\] ${Tag}: ", 2)[1] -replace '\s*\(no -Verify: the wide set\)\s*$', '' -split ',\s*') | ForEach-Object { $_.Trim() } | Where-Object { $_ } | Sort-Object -Unique)
    $u = ($um[0] -split '\] REACH UNMAPPED: ', 2)[1].Trim()
    if ($u -ne 'none') { $res.Unmapped = @($u -split ',\s*' | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
    $res
}
# The interim merge rule's point 4 (tools\test\README.md section 3, 22 Nov 2026): an unmapped path stops a merge or a train until
# its map line is written (it used to mean the full gate). -> '' or the refusal's text. (Pure: lane_selftest.ps1)
function Get-UnmappedRefusal([string]$Lane, [string[]]$Unmapped) {
    if (-not @($Unmapped | Where-Object { $_ }).Count) { return '' }
    "lane $Lane's diff has unmapped path(s): $(@($Unmapped | Select-Object -First 5) -join ', ') (the first 5): write each one's line in tools\test\nets_reach.psd1 (the nets it can reach), commit it in the lane, then merge (an unmapped path no longer means the full gate: tools\test\README.md section 3 point 4)"
}
# ---------------------------------------------------------------- the waiver (tools\test\README.md section 3 point 7, 22 Nov 2026)
# The maintainer, 22 Nov 2026, for bench v2 unit B1 (a test aid in the per-frame code that reaches every net): "Prove it's inert, short check".
# A lane tip whose subject nets did not run may merge on a WAIVER the driver writes: <lane>\.lane\waivers\<any name>.json, one JSON object
#   { "waiver": 1, "lane": "<name>", "tip": "<40-hex commit>", "waived": ["<subject net>", ...], "reason": "<why, 20+ characters>",
#     "inert_proof": { "checked": "<what was checked, 20+ characters>", "evidence": ["<path>", ...] },
#     "short_check": { "commit": "<40-hex>", "log": "<a nets.ps1 log>", "nets": ["<a command the log ran>", ...] },
#     "decided_by": "<who: the driver>", "owner_word": "<the maintainer's words, where there are some>" }
# A second kind (the maintainer, 22 Nov 2026, for B2 step 2's clock moves: "Prove equal, short check"): "kind": "equal-swap" (absent = "inert"),
# for a diff whose every changed line replaces a call by a named equivalent, with
#     "swaps": [ { "old": "<call>", "new": "<its equivalent>", "proof": { "test": "<unit test file> <what in it>", "checks": "<value,
#                units, wrap: 20+ characters>" } }, ... ],
#     "ignored": [ { "path": "<repository path, * wildcards>" | "line": "<anchored regex ^...$>", "why": "<20+ characters>" }, ... ],
#     "swap_check": { "log": "<lane.ps1 swapcheck's report>" }   (inert_proof then says what was checked of the ignored paths)
# Merge reads the diff again (Get-SwapDiff, Test-EqualSwapDiff) and refuses the waiver on any change that is neither a listed swap nor a
# named ignored path or line.
# It stands for the subject nets it names only: never for the verify marker (checked before), the lints (in the marker) or an unmapped
# path (refused before), never under -Wide (the bench takeover). Refused when a field is missing or empty, when it is another lane's, when
# its tip (or its short check's commit) is neither this tip nor one this tip equals but for a rebase onto main (Test-RebaseEqual) nor one
# it equals in every shipped path with its own fresh verify marker (Test-ShippedEqual, Test-OwnMarker: audit 333_ W2), when it
# names a net that is not a subject net of the diff or leaves a missing one out, when an evidence path or the log does not exist, and when
# the log is not a passing nets.ps1 run that counted (Read-ShortCheckLog) with at least one game net. Its copy and the log go into the
# merge record (..\.flvibed\lane_waivers\, the registry's merged line names it) and merge prints it whole.
# A nets.ps1 log's verdict (the main log and its group logs' lines) -> @{ Commit8; Ran; Starts; Error }. Passing = one "PREFLIGHT ok ...
# tree clean at <8 hex>" line, a "NETS DONE: <n> ran|groups, 0 with a non-zero exit" line, every END exit=0, and none of STOP,
# PREFLIGHT OVERRIDDEN / REFUSED, FAILED NET, FLAKE NET, FLAKY AGAIN, "failure(s) that are no net's" (a flake is never a pass). (Pure)
function Read-ShortCheckLog([string[]]$Lines) {
    $res = [pscustomobject]@{ Commit8 = ''; Ran = 0; Starts = @(); Error = '' }
    $bad = @($Lines | Where-Object { $_ -match '\] (STOP\b|PREFLIGHT OVERRIDDEN|PREFLIGHT REFUSED|FAILED NET:|FLAKE NET:|FLAKY AGAIN:)' -or $_ -match "failure\(s\) that are no net's" })
    if ($bad.Count) { $res.Error = "the log is no pass: $(($bad | Select-Object -First 2) -join ' | ')"; return $res }
    $pre = @($Lines | Where-Object { $_ -match '\] PREFLIGHT ok \([^)]*\): tree clean at ([0-9a-f]{8})\b' })
    if ($pre.Count -ne 1) { $res.Error = "the log has $($pre.Count) 'PREFLIGHT ok ... tree clean at <commit>' line(s), not one (a run that counts names its commit once)"; return $res }
    $null = $pre[0] -match 'tree clean at ([0-9a-f]{8})\b'; $res.Commit8 = $Matches[1]
    $done = @($Lines | Where-Object { $_ -match '\] NETS DONE: (\d+) (ran|groups), 0 with a non-zero exit' })
    if ($done.Count -ne 1) { $res.Error = "the log has no 'NETS DONE: <n> ran, 0 with a non-zero exit' line (the run failed or did not end)"; return $res }
    $null = $done[0] -match 'NETS DONE: (\d+) '; $res.Ran = [int]$Matches[1]
    $ends = @($Lines | Where-Object { $_ -match '\] END\s' })
    $badEnd = @($ends | Where-Object { $_ -notmatch '\sexit=0\s' })
    if ($badEnd.Count) { $res.Error = "a net ended non-zero: $($badEnd[0])"; return $res }
    $res.Starts = @($Lines | Where-Object { $_ -match '\] START\s+(.+?)\s*$' } | ForEach-Object { $null = $_ -match '\] START\s+(.+?)\s*$'; $Matches[1] })
    if ($res.Ran -lt 1 -or -not $res.Starts.Count -or $ends.Count -lt $res.Starts.Count) { $res.Error = "the log ran $($res.Ran) net(s), $($res.Starts.Count) START and $($ends.Count) END line(s): no whole run"; return $res }
    $res
}
# The equal-swap check (point 7's second kind, the maintainer 22 Nov 2026: "Prove equal, short check"): does a diff hold nothing but the listed
# swaps? $Diff: `git diff -U0 --no-color --no-renames --no-ext-diff <base> <tip>`'s lines; $Swaps: { old; new } (a call and its named
# equivalent: `old` is replaced where no identifier character stands before it, all of them in ONE pass, longest first, so A -> B, B -> C
# never makes A -> C); $Ignored: { path (a repository path, '*' wildcards) or line (an anchored regex ^...$ a changed line may match
# anywhere); why (20+ characters) }. Every hunk of a file no path entry names must pair its removed and added lines one for one (the
# ignored lines left out), each added line exactly its removed line with the swaps applied; anything else - an unpaired line, a pair the
# table does not explain, a binary or mode-only change, a pattern loose enough to match a plain code line - is a finding. In C / C++ files
# a trailing // comment is not compared and a line that is only a comment or blank is left out (counted in the report).
# -> @{ Error (the first findings); Findings; Lines (the report: what was swapped, ignored and why) }. (Pure: lane_selftest.ps1 feeds it lines)
function Test-EqualSwapDiff([string[]]$Diff, $Swaps, $Ignored) {
    $res = [pscustomobject]@{ Error = ''; Findings = @(); Lines = @() }
    function Str($v) { if ($null -eq $v) { '' } else { "$v".Trim() } }
    $sw = @(@($Swaps) | Where-Object { $null -ne $_ } | ForEach-Object { [pscustomobject]@{ Old = Str $_.old; New = Str $_.new; Used = 0 } })
    if (-not $sw.Count) { $res.Error = "'swaps' lists no swap"; return $res }
    $badSw = @($sw | Where-Object { -not $_.Old -or -not $_.New -or $_.Old -ceq $_.New })
    if ($badSw.Count) { $res.Error = "a swap needs an 'old' and a different 'new' (got '$($badSw[0].Old)' -> '$($badSw[0].New)')"; return $res }
    $dup = @($sw | Group-Object Old -CaseSensitive | Where-Object { $_.Count -gt 1 })
    if ($dup.Count) { $res.Error = "the swap '$($dup[0].Name)' is listed twice"; return $res }
    $paths = @(); $pats = @()
    # (a line pattern that matches one of these plain code lines would let any change through: refused)
    $canary = @('    x = f(y);', 'return 0;', '    if (a) b();', 'int z = 1;', '        g_state = Next(g_state, 2);', 'const u32 now = GetTickCount();')
    foreach ($i in @(@($Ignored) | Where-Object { $null -ne $_ })) {
        $p = Str $i.path; $l = Str $i.line; $why = Str $i.why
        if ([bool]$p -eq [bool]$l) { $res.Error = "an 'ignored' entry names a 'path' or a 'line', exactly one"; return $res }
        if ($why.Length -lt 20) { $res.Error = "the ignored $(if ($p) { "path $p" } else { "line $l" }) has no 'why' of 20+ characters"; return $res }
        if ($p) { $paths += [pscustomobject]@{ Path = ($p -replace '\\', '/').TrimStart('/'); Why = $why; Hits = @() }; continue }
        if ($l -notmatch '^\^.*\$$') { $res.Error = "the ignored line pattern '$l' is not anchored (^...$)"; return $res }
        try { $rx = [regex]::new($l) } catch { $res.Error = "the ignored line pattern '$l' is no regex ($($_.Exception.Message))"; return $res }
        $loose = @($canary | Where-Object { $rx.IsMatch($_) })
        if ($loose.Count) { $res.Error = "the ignored line pattern '$l' matches the plain code line '$($loose[0].Trim())': too loose"; return $res }
        $pats += [pscustomobject]@{ Rx = $rx; Text = $l; Why = $why; Hits = 0 }
    }
    # C / C++ files: a // comment is no change of behaviour, so a line is compared without its trailing one and a line that is only a
    # comment is left out of the pairing (counted). Not stripped (so still compared whole): a comment ending in '\' (it continues the
    # line), a raw string (R"), a // inside a string or character literal.
    $cxx = '(?i)\.(c|cc|cpp|cxx|h|hh|hpp|hxx|inl)$'
    $code = {
        param([string]$t)
        if ($t.Contains('R"')) { return $t.TrimEnd() }
        $q = ''
        for ($j = 0; $j -lt $t.Length - 1; $j++) {
            $ch = [string]$t[$j]
            if ($q) { if ($ch -eq '\') { $j++ } elseif ($ch -eq $q) { $q = '' }; continue }
            if ($ch -eq '"' -or $ch -eq "'") { $q = $ch; continue }
            if ($ch -eq '/' -and $t[$j + 1] -eq '/') { if ($t.TrimEnd().EndsWith('\')) { return $t.TrimEnd() }; return $t.Substring(0, $j).TrimEnd() }
        }
        $t.TrimEnd()
    }
    $cnt = [pscustomobject]@{ Comments = 0 }
    $byOld = @{}; foreach ($s in $sw) { $byOld[$s.Old] = $s }
    $alt = [regex]::new('(?<![A-Za-z0-9_])(?:' + ((@($sw | Sort-Object { $_.Old.Length } -Descending) | ForEach-Object { [regex]::Escape($_.Old) }) -join '|') + ')')
    $find = [Collections.Generic.List[string]]::new()
    $files = [ordered]@{}   # path -> @{ Ignored; Swapped; Hunks }
    $cur = $null; $rm = @(); $ad = @(); $hunk = ''
    $flush = {
        if (-not $cur -or $cur.Ignored -or (-not $rm.Count -and -not $ad.Count)) { return }
        $r2 = @($rm | Where-Object { $t = $_; -not @($pats | Where-Object { $_.Rx.IsMatch($t) }).Count })
        $a2 = @($ad | Where-Object { $t = $_; -not @($pats | Where-Object { $_.Rx.IsMatch($t) }).Count })
        foreach ($t in @($rm + $ad)) { foreach ($pt in $pats) { if ($pt.Rx.IsMatch($t)) { $pt.Hits++; break } } }
        if ($cur.Path -match $cxx) {
            $n0 = $r2.Count + $a2.Count
            $r2 = @($r2 | ForEach-Object { & $code $_ } | Where-Object { $_.Trim() })
            $a2 = @($a2 | ForEach-Object { & $code $_ } | Where-Object { $_.Trim() })
            $cnt.Comments += $n0 - $r2.Count - $a2.Count
        }
        if ($r2.Count -ne $a2.Count) { $find.Add("$($cur.Path) $hunk`: $($r2.Count) removed and $($a2.Count) added line(s) besides the ignored ones: not one for one (first: '$(@($r2 + $a2)[0].Trim())')"); return }
        for ($k = 0; $k -lt $r2.Count; $k++) {
            $usedHere = [Collections.Generic.List[object]]::new()
            $out = $alt.Replace($r2[$k], [Text.RegularExpressions.MatchEvaluator] { param($m) $s = $byOld[$m.Value]; $usedHere.Add($s); $s.New })
            if ($out -cne $a2[$k] -or -not $usedHere.Count) { $find.Add("$($cur.Path) $hunk`: '$($r2[$k].Trim())' -> '$($a2[$k].Trim())' is no listed swap"); continue }
            foreach ($s in $usedHere) { $s.Used++ }
            $cur.Swapped++
        }
    }
    foreach ($raw in @($Diff)) {
        $line = "$raw" -replace "`r$", ''
        if ($line -match '^diff --git a/(.+) b/(.+)$') {
            & $flush; $rm = @(); $ad = @(); $hunk = ''
            $path = $Matches[2]
            $hit = @($paths | Where-Object { $path -like $_.Path })
            $cur = [pscustomobject]@{ Path = $path; Ignored = [bool]$hit.Count; Swapped = 0; Hunks = 0; Other = '' }
            foreach ($h in $hit) { $h.Hits += $path }
            $files[$path] = $cur
            continue
        }
        if (-not $cur) { if ($line) { $find.Add("a diff line before any file: '$line'") }; continue }
        if ($line -match '^@@ ') { & $flush; $rm = @(); $ad = @(); $hunk = ($line -replace '^(@@ [^@]+@@).*$', '$1'); $cur.Hunks++; continue }
        if ($hunk) {
            if ($line.StartsWith('-')) { $rm += $line.Substring(1); continue }
            if ($line.StartsWith('+')) { $ad += $line.Substring(1); continue }
            if ($line -eq '\ No newline at end of file') { continue }
        }
        if ($line -match '^(index |--- |\+\+\+ )') { continue }
        if ($line -match '^(new file mode|deleted file mode|old mode|new mode|similarity index|rename |copy |Binary files|GIT binary patch)') { $cur.Other = $line; continue }
        if ($line) { $find.Add("$($cur.Path): an unread diff line '$line'") }
    }
    & $flush
    foreach ($f in $files.Values) {
        if ($f.Ignored) { continue }
        if ($f.Other -match '^(Binary files|GIT binary patch)') { $find.Add("$($f.Path): a binary change") }
        elseif (-not $f.Hunks) { $find.Add("$($f.Path): a change with no lines ($($f.Other))") }
        elseif ($f.Other -match '^(new file mode|deleted file mode)') { if (-not $f.Swapped) { $find.Add("$($f.Path): a file $(if ($f.Other -match '^new') { 'added' } else { 'deleted' }) (no swap: name it as an ignored path, with why)") } else { $find.Add("$($f.Path): added or deleted, not swapped ($($f.Other))") } }
        elseif ($f.Other) { $find.Add("$($f.Path): $($f.Other)") }
    }
    $swFiles = @($files.Values | Where-Object { -not $_.Ignored -and $_.Swapped })
    $ign = @($files.Values | Where-Object { $_.Ignored })
    $res.Findings = @($find)
    $res.Lines = @("swap check: $($files.Count) file(s) in the diff; $($swFiles.Count) swapped ($((@($swFiles | ForEach-Object { $_.Swapped }) | Measure-Object -Sum).Sum) line(s)), $($ign.Count) ignored by path; $($find.Count) other change(s)") +
        @($sw | ForEach-Object { "  swap $($_.Old) -> $($_.New): $($_.Used) line(s)$(if (-not $_.Used) { ' (unused)' })" }) +
        @($paths | ForEach-Object { "  ignored path $($_.Path): $(if ($_.Hits.Count) { $_.Hits -join ', ' } else { 'matched nothing' }) - $($_.Why)" }) +
        @($pats | ForEach-Object { "  ignored line $($_.Text): $($_.Hits) line(s) - $($_.Why)" }) +
        @("  C / C++ lines left out as only a // comment or blank: $($cnt.Comments); trailing // comments are not compared") +
        @($swFiles | ForEach-Object { "  swapped in $($_.Path): $($_.Swapped) line(s)" }) +
        @($find | Select-Object -First 40 | ForEach-Object { "  FINDING $_" })
    if ($find.Count) { $res.Error = "the diff holds $($find.Count) change(s) that are no listed swap: $((@($find) | Select-Object -First 3) -join ' | ')" }
    $res
}
# One waiver object against a tip -> @{ Error; Lines (what merge prints) }. $SameWork: { param($sha) '' when $sha is the tip or the tip is it
# rebased onto main, else the reason }; $Roots: where a relative path is looked up (the lane, main, the environment); $DiffOf: { the lane's
# diff against main, `git diff -U0` lines } (read for an equal-swap waiver only). (Pure but for Test-Path / Get-Content on the paths it
# names: lane_selftest.ps1 feeds it files in a temp folder)
function Test-Waiver($W, [string]$Lane, [string]$Tip, [string[]]$Set, [string[]]$Missing, [scriptblock]$SameWork, [string[]]$Roots, [scriptblock]$DiffOf = $null) {
    $res = [pscustomobject]@{ Error = ''; Lines = @(); Log = '' }
    function Str($v) { if ($null -eq $v) { '' } else { "$v".Trim() } }
    function PathOf([string]$p) {
        if (-not $p) { return '' }
        if ([IO.Path]::IsPathRooted($p)) { return $(if (Test-Path -LiteralPath $p) { $p } else { '' }) }
        foreach ($r in $Roots) { $q = Join-Path $r $p; if (Test-Path -LiteralPath $q) { return $q } }
        ''
    }
    $no = { param($s) $res.Error = $s; $res }
    if ($null -eq $W -or $W -isnot [pscustomobject]) { return (& $no 'not a JSON object') }
    if ((Str $W.waiver) -ne '1') { return (& $no "'waiver' must be 1 (the format)") }
    if ((Str $W.lane) -ne $Lane) { return (& $no "it is lane '$(Str $W.lane)''s, not $Lane's") }
    $t = Str $W.tip
    if ($t -notmatch '^[0-9a-f]{40}$') { return (& $no "'tip' must be a 40-hex commit (got '$t')") }
    $why = & $SameWork $t
    if ($why) { return (& $no "it is for another tip, $($t.Substring(0, 8)) ($why), not $($Tip.Substring(0, 8))") }
    $wv = @(@($W.waived) | ForEach-Object { Str $_ } | Where-Object { $_ })
    if (-not $wv.Count) { return (& $no "'waived' names no net") }
    $never = @($wv | Where-Object { $_ -in 'marker', 'verify', 'unit', 'fresh', 'release', 'decisions', 'lints', 'clock_lint', 'module_lint', 'wait_lint', 'unmapped' })
    if ($never.Count) { return (& $no "it names $($never -join ', '): a waiver never stands for the verify marker, the lints or an unmapped path") }
    $notSet = @($wv | Where-Object { $Set -notcontains $_ })
    if ($notSet.Count) { return (& $no "it waives $($notSet -join ', '), not a subject net of the diff (the subject nets: $($Set -join ', '))") }
    $left = @($Missing | Where-Object { $wv -notcontains $_ })
    if ($left.Count) { return (& $no "it leaves out subject net(s) no run passed: $($left -join ', ')") }
    $reason = Str $W.reason
    if ($reason.Length -lt 20) { return (& $no "'reason' is missing or under 20 characters") }
    $ip = $W.inert_proof
    $checked = if ($ip) { Str $ip.checked } else { '' }
    if ($checked.Length -lt 20) { return (& $no "'inert_proof.checked' (what was checked) is missing or under 20 characters") }
    $ev = @(if ($ip) { @($ip.evidence) | ForEach-Object { Str $_ } | Where-Object { $_ } })
    if (-not $ev.Count) { return (& $no "'inert_proof.evidence' names no path") }
    $gone = @($ev | Where-Object { -not (PathOf $_) })
    if ($gone.Count) { return (& $no "inert_proof evidence that does not exist: $($gone -join ', ')") }
    $sc = $W.short_check
    if (-not $sc) { return (& $no "'short_check' is missing") }
    $sha = Str $sc.commit
    if ($sha -notmatch '^[0-9a-f]{40}$') { return (& $no "'short_check.commit' must be a 40-hex commit") }
    $why = & $SameWork $sha
    if ($why) { return (& $no "its short check ran on another tip, $($sha.Substring(0, 8)) ($why)") }
    $log = PathOf (Str $sc.log)
    if (-not $log) { return (& $no "the short check's log '$(Str $sc.log)' does not exist") }
    $lines = @(Get-Content -LiteralPath $log)
    $stem = [IO.Path]::Combine([IO.Path]::GetDirectoryName($log), [IO.Path]::GetFileNameWithoutExtension($log))
    foreach ($g in @(Get-ChildItem -Path "${stem}_g*.log" -File -ErrorAction SilentlyContinue | Sort-Object Name)) { $lines += @(Get-Content -LiteralPath $g.FullName) }
    $rl = Read-ShortCheckLog $lines
    if ($rl.Error) { return (& $no "its short check did not pass ($log): $($rl.Error)") }
    if (-not $sha.StartsWith($rl.Commit8)) { return (& $no "its short check's log ran on $($rl.Commit8), not on short_check.commit $($sha.Substring(0, 8))") }
    $named = @(@($sc.nets) | ForEach-Object { Str $_ } | Where-Object { $_ })
    if (-not $named.Count) { return (& $no "'short_check.nets' names no net") }
    $unrun = @($named | Where-Object { $rl.Starts -notcontains $_ })
    if ($unrun.Count) { return (& $no "the short check's log did not run $($unrun -join ' ;; ') (it ran: $($rl.Starts -join ' ;; '))") }
    if (-not @($rl.Starts | Where-Object { $_ -match '\s-Instance\s+\S' }).Count) { return (& $no 'the short check ran no game net (none names -Instance)') }
    $by = Str $W.decided_by
    if (-not $by) { return (& $no "'decided_by' is missing") }
    # the kind: 'inert' (the default: inert unless a test-only switch is on) or 'equal-swap' (every changed line a listed swap of a call
    # for its proven equivalent, or a named ignored path / line: the diff is read again here, so a change beside the swaps refuses it)
    $kind = Str $W.kind; if (-not $kind) { $kind = 'inert' }
    $swapLines = @()
    if ($kind -eq 'equal-swap') {
        $swaps = @(@($W.swaps) | Where-Object { $null -ne $_ })
        if (-not $swaps.Count) { return (& $no "an equal-swap waiver's 'swaps' (old call -> new call, each with its proof) lists none") }
        foreach ($s in $swaps) {
            $pt = if ($s.proof) { Str $s.proof.test } else { '' }
            $pc = if ($s.proof) { Str $s.proof.checks } else { '' }
            if (-not $pt -or -not ((PathOf $pt) -or (PathOf ($pt -replace '\s.*$', '')))) { return (& $no "the swap '$(Str $s.old)' -> '$(Str $s.new)' names no proof.test file that exists ('$pt': the unit test file, then what in it)") }
            if ($pc.Length -lt 20) { return (& $no "the swap '$(Str $s.old)' -> '$(Str $s.new)' has no proof.checks of 20+ characters (what the test checks: value, units, wrap)") }
        }
        $scLog = if ($W.swap_check) { PathOf (Str $W.swap_check.log) } else { '' }
        if (-not $scLog) { return (& $no "an equal-swap waiver's 'swap_check.log' (the swap check's report, lane.ps1 swapcheck) does not exist") }
        if (-not $DiffOf) { return (& $no 'an equal-swap waiver needs the diff to check, and none was given (fails closed)') }
        $chk = Test-EqualSwapDiff @(& $DiffOf) $swaps @($W.ignored)
        if ($chk.Error) { return (& $no "its diff is not only the listed swaps: $($chk.Error)") }
        $swapLines = @('  equal-swap table (old -> new: the proof):') + @($swaps | ForEach-Object { "    $(Str $_.old) -> $(Str $_.new): $(Str $_.proof.test): $(Str $_.proof.checks)" }) +
                     @("  the diff read again at merge (the swap check's report: $scLog):") + @($chk.Lines | ForEach-Object { "  $_" })
    }
    elseif ($kind -ne 'inert') { return (& $no "'kind' must be 'inert' or 'equal-swap' (got '$kind')") }
    $res.Log = $log
    $res.Lines = @(
        "WAIVER ($kind) for $Lane's tip $($t.Substring(0, 8))$(if ($t -ne $Tip) { " (this tip $($Tip.Substring(0, 8)) stands for it: rebased onto main, or shipped-equal; the tip rule below)" }), decided by $by$(if (Str $W.owner_word) { "; the owner's word: $(Str $W.owner_word)" })"
        "  waived (subject nets that did not run): $($wv -join ', ')"
        "  reason: $reason"
        "  $(if ($kind -eq 'equal-swap') { 'proof' } else { 'inert proof' }): $checked"
        "  evidence: $($ev -join '; ')") + $swapLines + @(
        "  short check instead: $($named -join ' ;; ') on $($sha.Substring(0, 8)): passed ($($rl.Ran) net(s); $log)")
    $res
}
# The waiver of this tip, if there is one -> $null (no waiver file names this tip or a rebase-equal one, and none other is there either),
# or @{ Error; Lines; File; Log }. A waiver file that does not parse, one for another tip while none is for this one, or two for this tip:
# an Error (fails closed, never silently passed over).
function Find-Waiver([string]$Wt, [string]$Lane, [string]$Tip, [string[]]$Set, [string[]]$Missing, [string]$Base) {
    $files = @(Get-ChildItem -LiteralPath (Join-Path $Wt '.lane\waivers') -Filter '*.json' -File -ErrorAction SilentlyContinue | Sort-Object Name)
    if (-not $files.Count) { return $null }
    # the tip rules, in order: this very tip; rebase-equal (range-diff); shipped-equal (audit 333_ W2: only non-shipped paths differ, and
    # this tip has its own verify marker). Each commit's answer is kept, and the rule that applied goes into what merge prints and records.
    $how = @{}
    $same = {
        param($sha)
        if (-not $how.ContainsKey($sha)) {
            if ($sha -eq $Tip) { $how[$sha] = @('', 'this very tip') }
            else {
                $re = Test-RebaseEqual $Wt $sha $Tip
                if (-not $re) { $how[$sha] = @('', 'rebase-equal: range-diff, the same patches and messages') }
                else {
                    $se = Test-ShippedEqual $Wt $sha $Tip { param($p) Get-ShippedPaths $Wt $p }
                    $mk = if ($se.Error) { '' } else { Test-OwnMarker $Wt $Tip }
                    if (-not $se.Error -and -not $mk) { $how[$sha] = @('', "$($se.Rule); this tip's own verify marker passes") }
                    else { $how[$sha] = @("$re; not shipped-equal either: $(if ($se.Error) { $se.Error } else { "this tip has $mk" })", '') }
                }
            }
        }
        $how[$sha][0]
    }
    $diffOf = { Get-SwapDiff $Wt $Base $Tip }
    $mine = @(); $other = @()
    foreach ($f in $files) {
        try { $w = Get-Content -LiteralPath $f.FullName -Raw | ConvertFrom-Json } catch { return [pscustomobject]@{ Error = "the waiver $($f.FullName) is no JSON ($($_.Exception.Message))"; Lines = @(); File = $f.FullName; Log = '' } }
        $t = if ($w -and $w.PSObject.Properties['tip']) { "$($w.tip)".Trim() } else { '' }
        if ($t -match '^[0-9a-f]{40}$' -and -not (& $same $t)) { $mine += , @($f, $w) } else { $other += $f.Name }
    }
    if (-not $mine.Count) { return [pscustomobject]@{ Error = "the waiver(s) $($other -join ', ') in $(Join-Path $Wt '.lane\waivers') are for another tip (or name none), not $($Tip.Substring(0, 8)) or a tip it equals but for a rebase or in every shipped path ($((@($how.Values | ForEach-Object { $_[0] } | Where-Object { $_ }) | Select-Object -First 1)))"; Lines = @(); File = ''; Log = '' } }
    if ($mine.Count -gt 1) { return [pscustomobject]@{ Error = "$($mine.Count) waivers are for the tip $($Tip.Substring(0, 8)) ($(($mine | ForEach-Object { $_[0].Name }) -join ', ')): keep one"; Lines = @(); File = ''; Log = '' } }
    $r = Test-Waiver $mine[0][1] $Lane $Tip $Set $Missing $same @($Wt, $Main, $EnvDir) $diffOf
    $lines = @($r.Lines)
    if (-not $r.Error) {
        # (which tip rule let the waiver and its short check stand for this tip: the merge record says it)
        $wt8 = "$($mine[0][1].tip)".Trim(); $sc8 = "$($mine[0][1].short_check.commit)".Trim()
        $lines += "  tip rule (the waiver's tip $($wt8.Substring(0, 8)) -> this tip $($Tip.Substring(0, 8))): $($how[$wt8][1])"
        if ($sc8 -ne $wt8) { $lines += "  tip rule (the short check's commit $($sc8.Substring(0, 8)) -> this tip): $($how[$sc8][1])" }
    }
    elseif (@($how.Values | Where-Object { $_[1] -match '^shipped-equal' }).Count -and $r.Error -match 'leaves out') {
        $r.Error += " (a tip that stands for the waived one as shipped-equal runs its game-free subject nets itself: tools\test\nets.ps1 -Lane $Wt -Changed -Verify -GameFreeOnly)"
    }
    [pscustomobject]@{ Error = $(if ($r.Error) { "the waiver $($mine[0][0].FullName) is refused: $($r.Error)" } else { '' }); Lines = $lines; File = $mine[0][0].FullName; Log = $r.Log }
}
# The diff an equal-swap waiver is checked against: the tip against its merge base with $Base (main's tip at merge, the train's fork),
# zero context, no renames (a rename is an added and a deleted file), no external diff or colour. A git failure throws (fails closed).
function Get-SwapDiff([string]$Wt, [string]$Base, [string]$Tip) {
    if (-not $Base) { throw 'the swap check has no base commit' }
    $mb = @(GitIn $Wt merge-base $Base $Tip)[0]
    if ($script:GitCode -ne 0 -or "$mb" -notmatch '^[0-9a-f]{40}$') { throw "git merge-base $Base $Tip failed: $mb" }
    $d = @(GitIn $Wt -c core.autocrlf=false diff -U0 --no-color --no-renames --no-ext-diff --no-textconv $mb $Tip)
    if ($script:GitCode -ne 0) { throw "git diff $($mb.Substring(0, 8)) $($Tip.Substring(0, 8)) failed: $($d | Select-Object -First 2)" }
    $d
}
# The merge record of a waiver: ..\.flvibed\lane_waivers\<time>_<lane>_<tip8>\ (beside the ledger: it outlives the lane) with the waiver,
# its short check's log and what merge printed. -> that folder
function Save-WaiverRecord($Wv, [string]$Lane, [string]$Tip, [string]$How) {
    $dir = Join-Path (StateDir) ('lane_waivers\{0}_{1}_{2}' -f (Get-Date -Format 'yyyyMMdd_HHmmss'), $Lane, $Tip.Substring(0, 8))
    $null = [IO.Directory]::CreateDirectory($dir)
    [IO.File]::Copy($Wv.File, (Join-Path $dir 'waiver.json'), $true)
    if ($Wv.Log) { [IO.File]::Copy($Wv.Log, (Join-Path $dir ('short_check_' + [IO.Path]::GetFileName($Wv.Log))), $true) }
    [IO.File]::WriteAllText((Join-Path $dir 'merge.txt'), ((@("merged $Lane $Tip $(Get-Date -Format s) ($How)") + $Wv.Lines) -join "`r`n") + "`r`n")
    $dir
}
# The merge gate of 4 Dec 2026 (the maintainer: "Tests can WAIT!"; docs\OWNER_WORDS.md; it narrowed that of 3 Dec): merge / train need
# the verify marker only; every subject net (bench or game) no record covers is OWED: one row per net in <state>\nets_owed.tsv (Add-OwedLine), written before main moves (no
# row, no merge), run in a batch on main's tip (nets.ps1 -Owed: when the maintainer goes AFK, and a clean run before any release).
# Never under -Wide (the bench takeover runs every net). (It replaced the no-games rule of 22 / 27 Nov, which owed them only while
# the no-games flag stood and a DLL input changed.)
function Test-DllInput([string]$Path) { ($Path -replace '\\', '/').TrimStart('/') -match '(?i)^(core/|modules/[^/]+/src/|build\.cmd$|tools/build/sdl3/)' }
# the game nets of the reach maps (lane's and main's): a net whose command takes a game instance ({I})
function Get-GameNets([string]$Wt) {
    $g = @()
    foreach ($mp in @(@((Join-Path $Wt 'tools\test\nets_reach.psd1'), (Join-Path $Main 'tools\test\nets_reach.psd1')) | Select-Object -Unique)) {
        $d = Import-PowerShellDataFile -LiteralPath $mp
        $g += @($d.Nets.Keys | Where-Object { "$($d.Nets[$_])" -match '\{I\}' })
    }
    @($g | Sort-Object -Unique)
}
# (pure: tools\test\lane_selftest.ps1 feeds it) -> $null when no subject net is missing, else @{ Owed (every missing net: owed, the
# merge goes on); Rest (always empty: kept for the callers) }
function Get-OwedRule([string[]]$Missing) {
    $Missing = @($Missing | Where-Object { $_ }); if (-not $Missing.Count) { return $null }
    [pscustomobject]@{ Owed = @($Missing); Rest = @() }
}
# The owed ledger <state>\nets_owed.tsv: time, lane, commit (the merged tip), base (main's tip before that merge: the bisect range's
# start), net; one row per owed net. nets.ps1 -Owed clears the rows of the nets it passed, under the same lock (nets.ps1 Get-OwedLock:
# the same name) so a merge appending meanwhile is never lost. Throws when it cannot write (the callers: no row, no merge).
function Get-OwedLedger { Join-Path (StateDir) 'nets_owed.tsv' }
function Get-OwedLock([string]$File) {
    $h = [BitConverter]::ToString([Security.Cryptography.SHA1]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes(([IO.Path]::GetFullPath($File)).ToLowerInvariant()))).Replace('-', '').Substring(0, 16)
    $m = [Threading.Mutex]::new($false, "Local\FLvibed_nets_owed_$h")
    try { if (-not $m.WaitOne(60000)) { throw "the owed ledger's lock was not free in 60 s" } } catch [Threading.AbandonedMutexException] { }
    $m
}
function Add-OwedLine([string]$Lane, [string]$Tip, [string]$Base, [string[]]$Nets) {
    $f = Get-OwedLedger; $null = [IO.Directory]::CreateDirectory((Split-Path $f -Parent))
    $m = Get-OwedLock $f
    try {
        if (-not [IO.File]::Exists($f)) { [IO.File]::WriteAllText($f, "time`tlane`tcommit`tbase`tnet`r`n") }
        $t = Get-Date -Format s
        [IO.File]::AppendAllText($f, (@($Nets | Where-Object { $_ } | ForEach-Object { "$t`t$Lane`t$Tip`t$Base`t$_`r`n" }) -join ''))
    } finally { $m.ReleaseMutex(); $m.Dispose() }
}
# a merge that failed after its rows were written takes them back (the rows of that commit only)
function Remove-OwedLines([string]$Tip) {
    $f = Get-OwedLedger; if (-not [IO.File]::Exists($f)) { return }
    $m = Get-OwedLock $f
    try { $keep = @([IO.File]::ReadAllLines($f) | Where-Object { ($_ -split "`t")[2] -ne $Tip }); [IO.File]::WriteAllText($f, (($keep -join "`r`n") + "`r`n")) }
    finally { $m.ReleaseMutex(); $m.Dispose() }
}
function Get-MergeCoverage([string]$Wt, [string]$Tip, [string]$Against, [bool]$WideSet) {
    $res = [pscustomobject]@{ Set = @(); Wide = @(); Covered = @(); Missing = @(); From = @(); Error = ''; Unmapped = @(); OutputEqual = @() }
    $later = @()
    $pwshExe = (Get-Process -Id $PID).Path
    $rl = Join-Path $Wt ".lane\reach_$($Tip.Substring(0, 8)).log"
    $null = [IO.Directory]::CreateDirectory((Split-Path $rl -Parent))
    $tag = if ($WideSet) { 'REACH WIDE' } else { 'REACH VERIFY' }
    $ErrorActionPreference = 'Continue'
    $argv = @('-NoProfile', '-NonInteractive', '-File', (Join-Path $PSScriptRoot 'nets.ps1'), '-Lane', $Wt, '-Changed', '-Reach', '-Base', $Against, '-Out', $rl) + $(if ($WideSet) { @() } else { @('-Verify') })
    $o = @(& $pwshExe @argv 2>&1 | ForEach-Object { "$_" }); $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    $rd = Read-ReachOutput $o $code $tag
    if ($rd.Error) { $res.Error = $rd.Error; return $res }
    $res.Set = $rd.Set; $res.Wide = $res.Set; $res.Unmapped = $rd.Unmapped
    $cov = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal); $null = $cov.Add('unit_tests'); $res.From += 'unit_tests: the verify marker'
    $checked = @{}
    foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $Wt '.lane\nets') -Filter '*.json' -File -ErrorAction SilentlyContinue | Sort-Object Name)) {
        if ($f.Name -notmatch '^([0-9a-f]{40})_') { continue }
        $c = $Matches[1]
        if ($c -ne $Tip -and $WideSet) { continue }
        try { $r = Get-Content -LiteralPath $f.FullName -Raw | ConvertFrom-Json } catch { continue }
        if ("$($r.commit)" -ne $c -or "$($r.by)" -ne 'nets.ps1') { continue }
        $where = 'this tip'
        if ($c -ne $Tip) {
            if (-not $checked.ContainsKey($c)) { $checked[$c] = Test-RebaseEqual $Wt $c $Tip }
            if ($checked[$c]) { $later += [pscustomobject]@{ Commit = $c; Run = $r; File = $f; Why = $checked[$c] }; continue }
            $where = "the earlier tip $($c.Substring(0, 8)) (this tip is it rebased onto main: range-diff equal)"
        }
        foreach ($n in @($r.nets)) { $null = $cov.Add("$n") }
        $res.From += "$($r.mode) run $($f.Name) on $where$(if (@($r.flakes).Count) { " (flakes: $(@($r.flakes) -join ' ;; '))" })"
    }
    # the third tip rule (output-equal, audit 333_ W3): a record of an earlier tip that is not rebase-equal, newest first, for the
    # subject nets still missing; it builds (minutes), so only when a net is missing, never under -Wide. Since 3 Dec 2026 for the game-free
    # nets only (a missing net is owed: Get-OwedRule), and never under -WhatIf (named as not tried: merge itself would build)
    $gnOe = @(if (-not $WideSet) { Get-GameNets $Wt })
    foreach ($e in @($later | Sort-Object { $_.File.Name } -Descending)) {
        $want = @(@($e.Run.nets) | ForEach-Object { "$_" } | Where-Object { $res.Set -contains $_ -and -not $cov.Contains($_) -and $gnOe -notcontains $_ })
        if (-not $want.Count) { continue }
        if ($WhatIf) { $res.From += "not counted: under -WhatIf, output-equal of $($e.File.Name) for $($want -join ', ') (it builds; merge itself tries it)"; continue }
        $oeMaps = @(@((Join-Path $Wt 'tools\test\nets_reach.psd1'), (Join-Path $Main 'tools\test\nets_reach.psd1')) | Select-Object -Unique)
        $oeLane = [pscustomobject]@{ Path = $Wt }; $oeKey = "$($e.Commit)$Tip"
        $oeBuild = {
            param($t, $restore, $nets)
            $no = Get-NetOutputs $nets $oeMaps
            if ($no.Error) { return [pscustomobject]@{ Error = $no.Error; Hashes = @{} } }
            Say "  output-equal: building $($no.Targets -join ', ') twice (the tip, then the tip with $(@($restore.Keys) -join ', ') as $($e.Commit.Substring(0, 8)) had them) in one fresh clone folder"
            Invoke-OutputBuild $oeLane $oeKey @{ A = @{ Commit = $t; Restore = @{} }; B = @{ Commit = $t; Restore = $restore } } $no.Targets
        }
        $oe = Test-OutputEqual $Wt $e.Commit $Tip $want $oeBuild
        if ($oe.Error) { $res.From += "not counted: $($e.File.Name) ($($e.Why); not output-equal either: $($oe.Error))"; continue }
        foreach ($n in $want) { $null = $cov.Add($n) }
        $res.From += "$($e.Run.mode) run $($e.File.Name) on the earlier tip $($e.Commit.Substring(0, 8)) for $($want -join ', ') ($($oe.Rule))"
        $res.OutputEqual += [pscustomobject]@{ Old = $e.Commit; New = $Tip; Nets = $want; Rule = $oe.Rule; Detail = $oe.Detail; Run = $e.File.FullName }
    }
    $res.Covered = @($cov | Sort-Object)
    $res.Missing = @($res.Set | Where-Object { -not $cov.Contains($_) })
    $res
}
# The files both sides changed (case-insensitive: Windows paths). (pure: tools\test\lane_selftest.ps1 feeds it)
function Get-PathOverlap([string[]]$A, [string[]]$B) {
    $set = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($p in @($A | Where-Object { $_ })) { $null = $set.Add(($p -replace '\\', '/')) }
    @($B | Where-Object { $_ -and $set.Contains(($_ -replace '\\', '/')) } | Sort-Object -Unique)
}
# Merge's rebase when main moved only in files the lane does not touch (the owner, 27 Nov 2026). Needs a passing marker on the lane's
# tip (or one carried to it), the lane's and main's changes since the fork disjoint (git diff --no-renames: a rename is both paths),
# then rebases the lane onto main (a clean rebase: no shared file) and writes the new tip's marker as a copy (carried_from, carried_why).
# -WhatIf: the checks only. -> @{ Tip; Message; Error }
function Invoke-DisjointRebase($L, [string]$Tip, [string]$MainTip) {
    $r = [pscustomobject]@{ Tip = $Tip; Message = ''; Error = '' }
    $fork = @(GitIn $L.Path merge-base $Tip $MainTip)[0]
    if ($script:GitCode -or $fork -notmatch '^[0-9a-f]{40}$') { $r.Error = 'no merge-base with main'; return $r }
    $laneFiles = @(GitIn $L.Path diff --name-only --no-renames $fork $Tip); if ($script:GitCode) { $r.Error = 'git diff of the lane failed'; return $r }
    $mainFiles = @(GitIn $L.Path diff --name-only --no-renames $fork $MainTip); if ($script:GitCode) { $r.Error = 'git diff of main failed'; return $r }
    $both = @(Get-PathOverlap $laneFiles $mainFiles)
    if ($both.Count) { $r.Error = "main changed $($both.Count) file(s) the lane changes too: $(($both | Select-Object -First 5) -join ', ')"; return $r }
    $mf = Get-Marker $L.Path $Tip
    if (-not (Test-Path -LiteralPath $mf)) { $null = Find-CarriedMarker $L.Path $Tip $MainTip }
    if (-not (Test-Path -LiteralPath $mf)) { $r.Error = "no verify marker for the lane's tip $($Tip.Substring(0, 8))"; return $r }
    try { $m = Get-Content -LiteralPath $mf -Raw | ConvertFrom-Json -DateKind String } catch { $r.Error = "the marker $mf does not read"; return $r }
    $bad = @(Get-MarkerNeed | Where-Object { $n = $_; -not ($m.checks | Where-Object { $_.name -eq $n -and $_.ran_by -eq 'lane.ps1' -and $_.exit -eq 0 }) })
    if ($m.commit -ne $Tip -or -not $m.ok -or $bad.Count) { $r.Error = "the marker of $($Tip.Substring(0, 8)) does not pass ($($bad -join ', '))"; return $r }
    $why = "main moved $($mainFiles.Count) file(s) since the fork $($fork.Substring(0, 8)), none of the lane's $($laneFiles.Count)"
    if ($WhatIf) { $r.Message = "$why`: merge would rebase the lane onto main $($MainTip.Substring(0, 8)) and carry its marker (no new verify)"; return $r }
    $o = GitIn $L.Path rebase $MainTip
    if ($script:GitCode) { $null = GitIn $L.Path rebase --abort; $r.Error = "the rebase onto main failed ($(@($o)[0])), aborted"; return $r }
    $new = @(GitIn $L.Path rev-parse HEAD)[0]
    $h = [ordered]@{}; foreach ($pr in $m.PSObject.Properties) { $h[$pr.Name] = $pr.Value }
    $h['commit'] = $new; $h['main'] = $MainTip; $h['carried_from'] = $Tip; $h['carried_why'] = "$why (merge's rebase, the owner's rule of 27 Nov 2026)"
    [IO.File]::WriteAllText((Get-Marker $L.Path $new), ($h | ConvertTo-Json -Depth 5))
    $r.Tip = $new; $r.Message = "$why`: the lane is rebased onto main ($($Tip.Substring(0, 8)) -> $($new.Substring(0, 8))) and its marker carried; no new verify"
    $r
}
function Merge-Lane {
    Assert-Name $Name
    $L = Get-Lane $Name; Assert-LanePath $L.Path; Assert-Agree $L
    if (Test-GitBusy $L.Path) { Fail 'a git operation is in progress in the lane' }
    $dirty = @(Get-Dirty $L.Path)
    if ($dirty.Count) { Fail "the lane has $($dirty.Count) uncommitted change(s)" }
    $head = (GitIn $Main symbolic-ref --quiet HEAD | Select-Object -First 1)
    if ($head -ne "refs/heads/$MainBranch") { Fail "the main checkout is not on $MainBranch ($head)" }
    if (Test-GitBusy $Main) { Fail 'a git operation is in progress in the main checkout' }
    $tip = @(GitIn $L.Path rev-parse HEAD)[0]
    $mainTip = @(GitIn $Main rev-parse $MainBranch)[0]
    $against = $mainTip   # (the base the lane's diff is read against; -WhatIf before a disjoint rebase: the fork, a preview)
    $null = GitIn $Main merge-base --is-ancestor $MainBranch $tip
    if ($script:GitCode) {
        # main moved since the lane's fork (the owner, 27 Nov 2026): when main changed only files the lane does not touch, merge
        # rebases the lane onto main itself and carries its verified marker (and, by the rebase rule, its nets record) to the new
        # tip, with no new verify; any shared file, a git doubt or an unverified tip = the old refusal (sync, verify again)
        $mv = Invoke-DisjointRebase $L $tip $mainTip
        if ($mv.Error) { Fail "lane $Name is not rebased on main's tip $($mainTip.Substring(0, 8)) ($($mv.Error)): lane.ps1 sync $Name, then verify again" }
        Say $mv.Message
        if ($WhatIf) { $against = @(GitIn $Main merge-base $mainTip $tip)[0]; Say "WhatIf: nothing rebased; the checks below read the lane's diff against its fork $($against.Substring(0, 8)) (a preview)" }
        else { $tip = $mv.Tip }
    }
    if ($tip -eq $mainTip) { Fail "lane $Name has nothing main lacks" }
    $mf = Get-Marker $L.Path $tip
    if (-not (Test-Path -LiteralPath $mf)) { $carried = Find-CarriedMarker $L.Path $tip $mainTip; if ($carried) { Say $carried } }
    if (-not (Test-Path -LiteralPath $mf)) { Fail "no verification marker for the tip $($tip.Substring(0, 8)) ($mf), and no verified tree differs from it in files outside the build inputs only: lane.ps1 verify $Name" }
    $m = Get-Content -LiteralPath $mf -Raw | ConvertFrom-Json -DateKind String
    # (features first, Test-FeaturesFirst: the marker of builds and lints only; -Wide, the bench takeover, keeps the whole gate)
    $ff = (Test-FeaturesFirst) -and -not $Wide
    $need = @(Get-MarkerNeed $ff)
    $bad = @($need | Where-Object { $n = $_; -not ($m.checks | Where-Object { $_.name -eq $n -and $_.ran_by -eq 'lane.ps1' -and $_.exit -eq 0 }) })
    if ($m.commit -ne $tip -or -not $m.ok -or $bad.Count) { Fail "the marker $mf does not pass the tip $($tip.Substring(0, 8)) (commit $($m.commit), ok $($m.ok), missing / failed: $($bad -join ', '))" }
    $ng = $null; $wv = $null; $cov = [pscustomobject]@{ OutputEqual = @() }
    if ($ff) { Say "features first: merged on the builds, the lints and the decisions (the maintainer's override, $(Join-Path (StateDir) 'features_first.flag'): no nets record, no owed nets, no waiver)" }
    else {
        $what = if ($Wide) { 'wide set' } else { 'subject nets' }
        $cov = Get-MergeCoverage $L.Path $tip $against ([bool]$Wide)
        if ($cov.Error) { Fail "the $what of lane $Name could not be read ($($cov.Error)): not merged (fails closed)" }
        $um = Get-UnmappedRefusal $Name $cov.Unmapped; if ($um) { Fail $um }
        # the merge gate of 4 Dec 2026 (Get-OwedRule, above): the missing nets are owed, before any waiver; never under -Wide
        if (-not $Wide -and $cov.Missing.Count) {
            $ng = Get-OwedRule $cov.Missing
            if ($ng -and $ng.Owed.Count) {
                Say "the merge gate of 3 Dec 2026 (verify only, nets batched): the subject nets no record covers are OWED, run on main in a batch (nets.ps1 -Owed): $($ng.Owed -join ', ')"
                $cov.Missing = @($ng.Rest)
            } else { $ng = $null }
        }
        # a waiver stands for missing subject nets only (never under -Wide; the marker and an unmapped path were checked above)
        $wv = if ($cov.Missing.Count -and -not $Wide) { Find-Waiver $L.Path $Name $tip $cov.Set $cov.Missing $against } else { $null }
        if ($wv -and $wv.Error) { Fail "$($wv.Error): not merged (fails closed)" }
        if ($wv) { foreach ($l in $wv.Lines) { Say $l } }
        if ($cov.Missing.Count -and -not $wv) {
            if ($Wide) {
                Fail ("lane $Name's diff reaches $($cov.Missing.Count) net(s) no run passed on its tip $($tip.Substring(0, 8)): $($cov.Missing -join ', ') (the wide set: $(if ($cov.Set.Count) { $cov.Set -join ', ' } else { 'nothing' }); passed on this tip: $(if ($cov.Covered.Count) { $cov.Covered -join ', ' } else { 'the unit tests of the marker only' })).`n" +
                      "  -Wide: main moves only after the wide set passed on the commit it moves to: lane.ps1 train $Name -Wide, or tools\test\nets.ps1 -Lane $($L.Path) -Changed on this tip first (its pass is recorded in .lane\nets\), then merge -Wide")
            }
            Fail ("lane $Name's diff reaches $($cov.Missing.Count) subject net(s) no recorded run passed on its tip $($tip.Substring(0, 8)) or on an earlier tip it equals but for a rebase: $($cov.Missing -join ', ') (the subject nets: $($cov.Set -join ', '); passed: $(if ($cov.Covered.Count) { $cov.Covered -join ', ' } else { 'the unit tests of the marker only' }))$(@($cov.From | Where-Object { $_ -like 'not counted:*' } | ForEach-Object { ".`n  $_" }) -join '').`n" +
                  "  Run them once on the tip (tools\test\nets.ps1 -Lane $($L.Path) -Changed -Verify -BenchOnly: no game; its pass is recorded in .lane\nets\), then merge$(if ($ng) { " (the game nets $($ng.Owed -join ', ') are owed, not run)" });`n" +
                  "  or, for a change provably inert unless a test-only switch is on, the driver's waiver with a short check (.lane\waivers\, tools\test\README.md section 3 point 7)")
        }
        if ($wv) { Say "$what`: $($cov.Set -join ', ') - $(@($cov.Set | Where-Object { $cov.Missing -notcontains $_ -and -not ($ng -and $ng.Owed -contains $_) }) -join ', ') passed ($($cov.From -join '; ')); WAIVED: $($cov.Missing -join ', ')" }
        if ($ng) { Say "$what`: $($cov.Set -join ', ') - $(@($cov.Set | Where-Object { $ng.Owed -notcontains $_ -and $cov.Missing -notcontains $_ }) -join ', ') passed ($($cov.From -join '; ')); OWED (batched on main): $($ng.Owed -join ', ')" }
        elseif (-not $wv) { Say "$what$(if ($Wide) { ' (-Wide)' }): $(if ($cov.Set.Count) { "$($cov.Set -join ', ') - every one passed ($($cov.From -join '; '))" } else { 'nothing: the diff reaches no net' })" }
    }
    $changed = @(GitIn $Main diff --name-only "$against..$tip" | Where-Object { $_ })
    $mainDirty = @(Get-Dirty $Main | ForEach-Object { $_.Substring(3) -replace '^.* -> ', '' -replace '^"|"$', '' })
    $clash = @($changed | Where-Object { $mainDirty -contains $_ })
    if ($clash.Count) { Fail "the main checkout has uncommitted changes in file(s) the lane changed: $($clash -join ', ')" }
    $log = @(GitIn $Main log --oneline "$against..$tip")
    Say "merge $Name -> ${MainBranch}: fast-forward $($mainTip.Substring(0, 8))..$($tip.Substring(0, 8)), $($log.Count) commit(s), $($changed.Count) file(s); verified by $($m.by) at $($m.time) ($(($m.checks | ForEach-Object { $_.name }) -join ', '))"
    foreach ($l in $log) { Say "  $l" }
    foreach ($oe in @($cov.OutputEqual)) { Say "  tip rule (the nets record's tip $($oe.Old.Substring(0, 8)) -> this tip $($oe.New.Substring(0, 8))): $($oe.Rule)" }
    if ($WhatIf) { Say "WhatIf: nothing merged$(if ($ng) { "; it would write $($ng.Owed.Count) owed row(s) to $(Get-OwedLedger) (lane $Name, commit $($tip.Substring(0, 8)), base $($mainTip.Substring(0, 8))): $($ng.Owed -join ', ')" })"; return }
    # an output-equal record's merge record (..\.flvibed\lane_records\: the rule, both tips, every output's hashes) and the waiver's,
    # first: no record, no merge (fails closed); a merge that then fails takes them back
    $orec = ''
    if (@($cov.OutputEqual).Count) {
        try {
            $orec = Join-Path (StateDir) ('lane_records\{0}_{1}_{2}' -f (Get-Date -Format 'yyyyMMdd_HHmmss'), $Name, $tip.Substring(0, 8))
            $null = [IO.Directory]::CreateDirectory($orec)
            $txt = @("merged $Name $tip $(Get-Date -Format s) (merge from main $($mainTip.Substring(0, 8)))")
            foreach ($oe in @($cov.OutputEqual)) { $txt += "tip rule (the nets record's tip $($oe.Old) -> this tip $($oe.New)), for $($oe.Nets -join ', '): $($oe.Rule)"; $txt += "  the record: $($oe.Run)"; $txt += @($oe.Detail | ForEach-Object { "  output $_ (the tip / the tip with the old paths)" }) }
            [IO.File]::WriteAllText((Join-Path $orec 'merge.txt'), ($txt -join "`r`n") + "`r`n")
        } catch { Fail "the output-equal merge record could not be written ($($_.Exception.Message)): not merged" }
        Say "the output-equal merge record: $orec"
    }
    $wrec = ''
    if ($wv) {
        try { $wrec = Save-WaiverRecord $wv $Name $tip "merge from main $($mainTip.Substring(0, 8))" } catch { Fail "the waiver's merge record could not be written ($($_.Exception.Message)): not merged" }
        Say "the waiver's merge record: $wrec"
    }
    $nrec = ''
    if ($ng) {   # the owed merge record and the ledger rows, first: no record or row, no merge; a merge that then fails takes them back
        try {
            $nrec = Join-Path (StateDir) ('lane_records\{0}_{1}_{2}_owed' -f (Get-Date -Format 'yyyyMMdd_HHmmss'), $Name, $tip.Substring(0, 8))
            $null = [IO.Directory]::CreateDirectory($nrec)
            [IO.File]::WriteAllText((Join-Path $nrec 'merge.txt'), (@("merged $Name $tip $(Get-Date -Format s) (merge from main $($mainTip.Substring(0, 8)))",
                "the merge gate of 3 Dec 2026 (the maintainer: build + bench, game nets batched): NETS OWED, run on main by nets.ps1 -Owed: $($ng.Owed -join ', ')",
                "passed: $($cov.Covered -join ', ') ($($cov.From -join '; '))") -join "`r`n") + "`r`n")
            Add-OwedLine $Name $tip $mainTip $ng.Owed
        } catch { if ($nrec -and [IO.Directory]::Exists($nrec)) { [IO.Directory]::Delete($nrec, $true) }; Fail "the owed merge record or ledger rows could not be written ($($_.Exception.Message)): not merged" }
        Say "nets owed: $($ng.Owed -join ', ') ($(Get-OwedLedger)); the merge record: $nrec"
    }
    $frec = ''
    if ($ff) {   # the features-first merge record, first: no record, no merge; a merge that then fails takes it back
        try {
            $frec = Join-Path (StateDir) ('lane_records\{0}_{1}_{2}_features_first' -f (Get-Date -Format 'yyyyMMdd_HHmmss'), $Name, $tip.Substring(0, 8))
            $null = [IO.Directory]::CreateDirectory($frec)
            [IO.File]::WriteAllText((Join-Path $frec 'merge.txt'), (@("merged $Name $tip $(Get-Date -Format s) (merge from main $($mainTip.Substring(0, 8)))",
                "features first: merged on a build (the maintainer's override of 6 Dec 2026, $(Join-Path (StateDir) 'features_first.flag')): the marker $mf; no nets record, no owed nets, no waiver") -join "`r`n") + "`r`n")
        } catch { Fail "the features-first merge record could not be written ($($_.Exception.Message)): not merged" }
        Say "features first: merged on a build; the merge record: $frec"
    }
    $o = GitIn $Main merge --ff-only --quiet $tip
    if ($script:GitCode) { if ($frec) { [IO.Directory]::Delete($frec, $true) }; if ($wrec) { [IO.Directory]::Delete($wrec, $true) }; if ($orec) { [IO.Directory]::Delete($orec, $true) }; if ($nrec) { [IO.Directory]::Delete($nrec, $true); try { Remove-OwedLines $tip } catch { Say "WARNING: the owed rows of $tip stay in $(Get-OwedLedger) ($($_.Exception.Message)): nets.ps1 -Owed reports them as not on main" } }; Say "FAILED: git merge --ff-only: $($o -join ' ')"; exit 1 }
    if (@(GitIn $Main rev-parse $MainBranch)[0] -ne $tip) { Say 'FAILED: main is not at the lane tip after the merge'; exit 1 }
    $r = Update-Registry {
        param($lanes)
        foreach ($l in $lanes) { if ($l.name -eq $Name) { $l | Add-Member -NotePropertyName merged -NotePropertyValue (@($l.merged | Where-Object { $_ }) + "$tip $(Get-Date -Format s)$(if ($wv) { " (waiver $wrec)" })$(if ($ng) { " (nets owed, the merge gate of 4 Dec 2026: $($ng.Owed -join ', '); $nrec)" })$(if ($ff) { " (features first: merged on a build; $frec)" })") -Force } }
        , $lanes
    }
    if ($r) { Fail $r }
    Add-LedgerLine $Name $tip 'merged'
    Say "main is at $($tip.Substring(0, 8)) (fast-forward; nothing pushed). The lane may go: lane.ps1 remove $Name"
}

# ---------------------------------------------------------------- remove
function Remove-Lane {
    Assert-Name $Name
    $L = Get-Lane $Name
    Assert-LanePath $L.Path
    $wt = $L.Path
    $finish = $false
    $plan = [Collections.Generic.List[string]]::new()
    if (-not $L.Wt -and $L.Exists) {
        # an interrupted removal (git worktree remove deleted part of the tree, then stopped): the registry says removing,
        # no .git link is left and no reparse point is inside - what is left is plain files git was already deleting
        $rest = @(Get-ReparsePoints $wt)
        if ($L.Reg -and $L.Reg.state -eq 'removing' -and -not (Test-Path -LiteralPath (Join-Path $wt '.git')) -and -not $rest.Count) {
            $finish = $true
            $plan.Add("finish the interrupted removal: delete what is left of $wt ($(@([IO.Directory]::EnumerateFiles($wt, '*', (New-WalkOptions))).Count) plain files, no reparse point, no .git)")
        } else { Fail "$wt exists but git worktree list does not know it: not touched (look at it by hand)" }
    }
    if ($L.Prunable -and -not $Force) {
        Fail "git lists a worktree at $wt but the folder is gone. If it was MOVED, its junctions still point into main: move it back and run remove again. If it was deleted, -Force prunes git's record"
    }
    if (-not $L.Wt -and -not $L.Reg -and -not $L.HasBranch -and -not $L.Prunable -and -not $finish) { Fail "there is no lane $Name" }
    $abortRebase = $false
    if ($L.Wt) {
        if ($L.Reg -and (Full $L.Reg.path) -ine $wt) { Fail "the registry puts lane $Name at $($L.Reg.path), not $wt" }
        if ($L.Wt.Branch -ne $L.Branch) {
            if ($Abandon -and (Test-GitBusy $wt) -like 'rebase*') { $abortRebase = $true; $plan.Add('abort the stopped rebase (the branch keeps its commits)') }
            else { Fail (Get-BranchAdvice $L) }
        }
        if (-not $L.Reg) { Say "WARNING: lane $Name has no registry entry (its instance unknown): only processes in the worktree are checked" }
    }
    # 1. commits main lacks
    $ahead = @()
    if ($L.HasBranch) { $ahead = @(GitIn $Main log --oneline "$MainBranch..$($L.Branch)" | Where-Object { $_ }) }
    if ($ahead.Count -and -not $Abandon) { Fail "lane $Name has $($ahead.Count) commit(s) main lacks (merge first, or -Abandon writes them as patches):`n  $($ahead -join "`n  ")" }
    $dirty = @(); $untracked = @()
    if ($L.Wt) {
        $busy = Test-GitBusy $wt
        if ($busy -and -not $Abandon) { Fail "a git operation is in progress in the lane ($busy)" }
        $dirty = @(Get-Dirty $wt)
        if ($dirty.Count -and -not $Abandon) { Fail "the lane has $($dirty.Count) uncommitted change(s) (commit and merge, or -Abandon saves them as a patch):`n  $($dirty[0..([Math]::Min(9, $dirty.Count - 1))] -join "`n  ")" }
        $untracked = @($dirty | Where-Object { $_.StartsWith('?? ') } | ForEach-Object { $_.Substring(3).Trim('"') -replace '/', '\' })
    }
    # 2. nothing runs from it
    if ($L.Reg) {
        $g = Get-InstanceGames "$($L.Reg.instance)"
        if ($g.Count) { Fail "a game runs on the lane's instance $($L.Reg.instance) (pid $($g[0].ProcessId), $($g[0].ExecutablePath)): close it first" }
    }
    if ($L.Wt) {
        $procs = Get-LaneProcesses $wt
        if ($procs.Count -and $KillReaders) {
            $rd = @($procs | Where-Object { Test-ReaderProcess $_ })
            if ($WhatIf) { foreach ($p in $rd) { $plan.Add("end reader: $(Format-Holder $p)") } }
            else { foreach ($k in (Stop-Readers $rd)) { Say "ended reader: $k" } }
            $procs = @(Get-LaneProcesses $wt)
            if ($WhatIf) { $procs = @($procs | Where-Object { -not (Test-ReaderProcess $_) }) }
        }
        if ($procs.Count) {
            Fail ("process(es) run from the lane:`n  " + (($procs | ForEach-Object { Format-Holder $_ }) -join "`n  ") +
                  $(if (@($procs | Where-Object { Test-ReaderProcess $_ }).Count) { "`n(tail / Get-Content readers: -KillReaders ends them, nothing else)" } else { '' }))
        }
        if (Test-BuildRunning $wt) { Fail 'a build runs in the lane (its build lock is held)' }
    }
    # 3. what is in the worktree: reparse points, private files, locks
    $points = @(); $private = @(); $laneFiles = @(); $locked = @()
    if ($L.Wt) {
        $points = @(Get-ReparsePoints $wt)
        $tracked = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        foreach ($t in ((GitIn $wt ls-files -z) -join '') -split "`0") { if ($t) { $null = $tracked.Add(($t -replace '/', '\')) } }
        $skipUntracked = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        if ($Abandon) { foreach ($u in $untracked) { $null = $skipUntracked.Add($u) } }
        foreach ($f in [IO.Directory]::EnumerateFiles($wt, '*', (New-WalkOptions))) {
            $rel = $f.Substring($wt.Length + 1)
            if ($rel -eq '.git') { continue }
            # an open handle or a loaded image anywhere in the worktree stops git worktree remove half-way: find it first
            if (-not (Test-FileFree $f)) { $locked += $rel }
            if ($tracked.Contains($rel) -or $rel -match $OutputRx) { continue }
            if ($rel -match '^\.lane\\') { $laneFiles += $rel; continue }
            if ($skipUntracked.Contains($rel)) { continue }
            $private += $rel
        }
    }
    if ($locked.Count) {
        $hold = @(Get-FileHolders @($locked | ForEach-Object { Join-Path $wt $_ }))
        if ($hold.Count -and $KillReaders) {
            $rd = @($hold | Where-Object { Test-ReaderProcess $_ })
            if ($WhatIf) { foreach ($p in $rd) { $plan.Add("end reader: $(Format-Holder $p)") } }
            elseif ($rd.Count) {
                foreach ($k in (Stop-Readers $rd)) { Say "ended reader: $k" }
                $locked = @($locked | Where-Object { -not (Test-FileFree (Join-Path $wt $_)) })
                $hold = @(Get-FileHolders @($locked | ForEach-Object { Join-Path $wt $_ }))
            }
            if ($WhatIf) { $hold = @($hold | Where-Object { -not (Test-ReaderProcess $_) }); if (-not $hold.Count) { $locked = @() } }
        }
        if ($locked.Count) {
            Fail ("$($locked.Count) file(s) in the lane are open or loaded elsewhere: $(($locked | Select-Object -First 10) -join ', ')" +
                  $(if ($hold.Count) { "`nheld by:`n  " + (($hold | ForEach-Object { Format-Holder $_ }) -join "`n  ") + $(if (@($hold | Where-Object { Test-ReaderProcess $_ }).Count) { "`n(tail / Get-Content readers: -KillReaders ends them, nothing else)" } else { '' }) }
                  else { "`n(no holder found by name: a shell's folder, an editor or a loaded image; close it and run remove again)" }))
        }
    }
    if ($private.Count -and -not $KeepScratch -and -not $DiscardScratch) {
        Fail ("the lane holds $($private.Count) file(s) of its own that are neither tracked nor build output (scratch, evidence written inside the lane, ...). " +
              "Copy them out with -KeepScratch <folder>, or -DiscardScratch to delete them:`n  " + (($private | Select-Object -First 20) -join "`n  "))
    }
    if ($KeepScratch) {
        $ks = Full $KeepScratch
        if ($ks.StartsWith("$wt\", [StringComparison]::OrdinalIgnoreCase) -or $ks -ieq $wt) { Fail '-KeepScratch must lie outside the lane' }
    }
    # 4. the plan
    $targets = [ordered]@{}
    foreach ($p in $points) {
        $t = $p.LinkTarget
        $plan.Add("unlink $($p.FullName.Substring($wt.Length + 1)) -> $t ($($p.LinkType))")
        if ($t) {
            $tf = Full $t
            if (-not $tf.StartsWith("$wt\", [StringComparison]::OrdinalIgnoreCase) -and (Test-Path -LiteralPath $tf -PathType Container)) { $targets[$tf] = $true }
        }
    }
    $stash = ''
    if ($Abandon -and ($ahead.Count -or $dirty.Count)) {
        $stash = Join-Path $Main "research\stash_patches\lane-$Name\$(Get-Date -Format yyyyMMdd_HHmmss)"
        $plan.Insert(0, "write $($ahead.Count) commit(s) as patches and a git bundle" +$(if ($dirty.Count) { " + the uncommitted changes ($($dirty.Count))" } else { '' }) + " to $stash")
    }
    if ($private.Count) { $plan.Add($(if ($KeepScratch) { "copy $($private.Count) private file(s) to $(Full $KeepScratch)" } else { "discard $($private.Count) private file(s)" })) }
    if ($laneFiles.Count) { $plan.Add("keep .lane\ ($($laneFiles.Count) file(s): markers, verify logs) in $Main\research\experience\lanes\") }
    if ($L.Wt) { $plan.Add("git worktree remove $wt  ({0:N2} GB, junctions not followed)" -f ((Get-TreeBytes $wt) / 1GB)) }
    if ($L.HasBranch -and -not $KeepBranch) { $plan.Add("git branch $(if ($Abandon) { '-D' } else { '-d' }) $($L.Branch)") }
    if ($L.Reg) { $plan.Add("free instance $($L.Reg.instance) in the registry") }
    Say "remove ${Name}:"
    foreach ($p in $plan) { Say "  $p" }
    if ($WhatIf) { Say 'WhatIf: nothing done'; return }
    # (for the ledger: the lane's tip before anything goes; a branch -d refuses an unmerged branch, so a plain removal of a
    # lane with a branch is a merged one)
    $ledgerTip = if ($L.HasBranch) { "$(@(GitIn $Main rev-parse $L.Branch)[0])" } else { '' }
    $ledgerEvt = if ($L.Reg -and $L.Reg.train) { 'train removed' } elseif ($Abandon) { 'abandoned' } elseif ($KeepBranch) { 'kept' } elseif ($L.HasBranch) { 'merged' } else { 'removed' }

    # 5. no handle left anywhere under the worktree (a shell's current folder inside it, an open folder): Windows refuses
    # to rename a folder while anything below it is open, so a rename there and back proves git worktree remove will not
    # stop half-way. First of all, so a refusal here leaves the lane exactly as it was.
    if ($L.Wt -or $finish) {
        $probe = "$wt.lane-remove-check"
        if (Test-Path -LiteralPath $probe) { Say "FAILED: $probe exists (an earlier check's? look at it)"; exit 1 }
        try { [IO.Directory]::Move($wt, $probe) } catch { Say "FAILED: something holds a file or folder open inside $wt (a shell's current folder, an editor, Explorer): close it and run remove again ($($_.Exception.InnerException.Message))"; exit 1 }
        try { [IO.Directory]::Move($probe, $wt) } catch { Say "FAILED: the lane folder is now $probe and could not be renamed back: rename it to $wt by hand, then run remove again"; exit 1 }
    }
    if ($L.Reg) { Set-LaneField $Name 'state' 'removing' }
    # 6. keep what must be kept
    if ($stash) {
        $null = [IO.Directory]::CreateDirectory($stash)
        if ($ahead.Count) {
            $e = Save-LaneCommits $Main $stash $L.Branch $MainBranch
            if ($e) { Say "FAILED: the lane's $($ahead.Count) commit(s) not kept: $e"; exit 1 }
        }
        if ($dirty.Count) {
            # (--output: git writes the bytes itself - no stderr warning lines in it, line ends as they are)
            $o = GitIn $wt diff HEAD --binary "--output=$(Join-Path $stash 'uncommitted.patch')"
            if ($script:GitCode) { Say "FAILED: git diff: $($o -join ' ')"; exit 1 }
            foreach ($u in $untracked) {
                $src = Join-Path $wt $u
                if (Test-Path -LiteralPath $src -PathType Container) { $null = Copy-Tree $src (Join-Path $stash "untracked\$u") }
                elseif (Test-Path -LiteralPath $src) { $dst = Join-Path $stash "untracked\$u"; $null = [IO.Directory]::CreateDirectory((Split-Path $dst -Parent)); [IO.File]::Copy($src, $dst) }
            }
            $miss = @($untracked | Where-Object { -not (Test-Path -LiteralPath (Join-Path $stash "untracked\$_")) })
            if ($miss.Count) { Say "FAILED: $($miss.Count) untracked file(s) did not reach ${stash}: $($miss -join ', ')"; exit 1 }
        }
        Say "kept: $stash"
    }
    if ($private.Count -and $KeepScratch) {
        $ks = Full $KeepScratch
        foreach ($rel in $private) { $dst = Join-Path $ks $rel; $null = [IO.Directory]::CreateDirectory((Split-Path $dst -Parent)); [IO.File]::Copy((Join-Path $wt $rel), $dst, $true) }
        $miss = @($private | Where-Object { -not (Test-Path -LiteralPath (Join-Path $ks $_)) })
        if ($miss.Count) { Say "FAILED: $($miss.Count) private file(s) did not reach $ks"; exit 1 }
        Say "kept: $($private.Count) private file(s) in $ks"
    }
    if ($laneFiles.Count) {
        $keep = Join-Path $Main "research\experience\lanes\${Name}_$(Get-Date -Format yyyyMMdd_HHmmss)"
        $null = Copy-Tree (Join-Path $wt '.lane') $keep
        Say "kept: .lane\ in $keep"
    }
    # 7. every reparse point out, the link only; each target's file list before and after
    if ($points.Count) {
        # (the lists from the Everything index when it is in step with the disk on the targets' volume, each target else walked;
        # the list after is taken the same way as the one before, or walked when the index cannot answer then)
        $near = StateDir
        $useIx = @{}; foreach ($t in $targets.Keys) { $useIx[$t] = ([IO.Path]::GetPathRoot($t) -ieq [IO.Path]::GetPathRoot((Full $near))) }
        $synced = (@($useIx.Values) -contains $true) -and (Test-Path -LiteralPath $near -PathType Container) -and (Sync-EsIndex $near)
        $tl = Get-TargetLists @($targets.Keys) $(if ($synced) { @($targets.Keys | Where-Object { $useIx[$_] }) } else { @() })
        $before = $tl.Sets; $how = $tl.How
        $nIx = @($how.Values | Where-Object { $_ -eq 'index' }).Count
        Say "  file lists: $nIx of $($targets.Count) target(s) from the Everything index, $($targets.Count - $nIx) walked$(if (-not $synced) { ' (the index not in step or not there: walked)' })"
        foreach ($p in $points) {
            if ($p -is [IO.DirectoryInfo]) { [IO.Directory]::Delete($p.FullName, $false) } else { [IO.File]::Delete($p.FullName) }
            if (Test-Path -LiteralPath $p.FullName) { Say "FAILED: $($p.FullName) is still there"; exit 1 }
        }
        $left = @(Get-ReparsePoints $wt)
        if ($left.Count) { Say "FAILED: reparse point(s) left in the lane: $(($left | ForEach-Object FullName) -join ', ')"; exit 1 }
        $lost = 0; $passing = 0
        $synced = ($nIx -gt 0) -and (Sync-EsIndex $near)
        $al = Get-TargetLists @($targets.Keys) $(if ($synced) { @($targets.Keys | Where-Object { $how[$_] -eq 'index' }) } else { @() })
        foreach ($t in $targets.Keys) {
            $after = $al.Sets[$t]
            $src = if ($how[$t] -eq $al.How[$t]) { $how[$t] } else { "$($how[$t]), then $($al.How[$t])" }
            $missing = @(Get-MissingFiles $before[$t] $after)
            $trans = @($missing | Where-Object { Test-TransientFile "$t$_" })
            $real = @($missing | Where-Object { -not (Test-TransientFile "$t$_") })
            Say ("  target {0}: {1} files before, {2} after, {3} missing{4} ({5})" -f $t, $before[$t].Count, $after.Count, $missing.Count, $(if ($trans.Count) { " ($($trans.Count) of them tests' transient files, not counted)" }), $src)
            foreach ($x in ($real | Select-Object -First 20)) { Say "    MISSING $t$x" }
            foreach ($x in ($trans | Select-Object -First 3)) { Say "    gone (transient) $t$x" }
            $lost += $real.Count; $passing += $trans.Count
        }
        # A junction's removal (a non-recursive delete of the link) deletes no file in its target, so a few files gone in the seconds between the two
        # lists are other sessions' own deletions (13 Nov 2026: one file, while other lanes wrote in the shared evidence; the second call went
        # through): named above and let pass. Many gone at once is what a delete THROUGH a link would look like: stopped.
        $total = 0; foreach ($t in $targets.Keys) { $total += $before[$t].Count }
        if ($lost -gt 20 -or ($total -gt 0 -and $lost -gt 0.01 * $total)) { Say "FAILED: $lost file(s) are gone from the link targets (more than other sessions' own deletes would explain): stopped before git worktree remove; look first. The junctions are already out; running remove again goes on from here."; exit 1 }
        if ($lost) { Say "  note: $lost file(s) named above went from the shared folders meanwhile (another session's deletes: a link's removal deletes nothing behind it)" }
        Say "  $($points.Count) reparse point(s) removed (links only), $(if ($lost) { "targets intact but for the $lost file(s) named" } else { 'every target intact' })"
    }
    # 8. the worktree, the branch, the registry
    if ($finish) {
        if (@(Get-ReparsePoints $wt).Count) { Say "FAILED: a reparse point appeared in ${wt}: not deleted"; exit 1 }
        foreach ($f in [IO.Directory]::EnumerateFiles($wt, '*', (New-WalkOptions))) {   # (a read-only file stops a delete)
            $a = [IO.File]::GetAttributes($f)
            if ($a -band [IO.FileAttributes]::ReadOnly) { [IO.File]::SetAttributes($f, $a -bxor [IO.FileAttributes]::ReadOnly) }
        }
        [IO.Directory]::Delete($wt, $true)   # (checked just now: no reparse point anywhere below, so nothing outside it can go)
        Say "  the rest of the interrupted removal deleted"
    }
    if ($L.Wt) {
        if ($abortRebase) { $null = GitIn $wt rebase --abort }
        if ($Abandon -and (Test-GitBusy $wt)) { $null = GitIn $wt merge --abort; $null = GitIn $wt cherry-pick --abort; $null = GitIn $wt revert --abort }
        $args2 = @('worktree', 'remove')
        if ($Abandon) { $args2 += '--force' }   # (the uncommitted and untracked files were saved above; ignored files never need it)
        $o = GitIn $Main @args2 $wt
        if ($script:GitCode) { Say "FAILED: git worktree remove: $($o -join ' ') (no junction is left; fix the cause and run remove again)"; exit 1 }
        if (Test-Path -LiteralPath $wt) { Say "FAILED: $wt is still there after git worktree remove"; exit 1 }
    }
    $null = GitIn $Main worktree prune
    if ($L.HasBranch -and -not $KeepBranch) {
        $o = GitIn $Main branch $(if ($Abandon) { '-D' } else { '-d' }) $L.Branch
        if ($script:GitCode) { Say "FAILED: git branch delete: $($o -join ' ')"; exit 1 }
        Say "branch $($L.Branch) deleted ($($o -join ' '))"
    }
    $r = Update-Registry { param($lanes) , @($lanes | Where-Object { $_.name -ne $Name }) }
    if ($r) { Fail $r }
    if (-not ($L.Reg -and $L.Reg.train -and $L.Reg.whatif)) { Add-LedgerLine $Name $ledgerTip $ledgerEvt }
    Say ("lane $Name removed" + $(if ($L.Reg) { "; instance $($L.Reg.instance) free" } else { '' }))
}

# ---------------------------------------------------------------- train (unit P3, audit 292_ / 297_)
# The header says what it does. Each step that can fail runs as its own child process (verify, the builds, nets.ps1, remove), so a
# refusal there never ends the train half-way; every step's output goes to the train's log. Fails closed throughout: main moves only
# after the train's checks (verify; with -Wide also the wide set) passed on exactly the commit it moves to, with every lane still at the tip the train took and main still where
# the train started; anything else leaves main and the lanes as they were.
function Start-Train {
    $names = @("$Name" -split '[,\s]+' | Where-Object { $_ })
    if (-not $names.Count) { Fail 'train needs the lanes: lane.ps1 train <a,b,...>' }
    if ($names.Count -gt 4) { Fail "a train takes at most 4 lanes (audit 292_ P3: the bisect stays at 2 runs); $($names.Count) given" }
    if (@($names | Select-Object -Unique).Count -ne $names.Count) { Fail 'a lane is named twice' }
    $pwsh = (Get-Process -Id $PID).Path
    $lanes = @()
    foreach ($n in $names) {
        Assert-Name $n
        $L = Get-Lane $n; Assert-LanePath $L.Path; Assert-Agree $L
        if ($L.Reg.train) { Fail "$n is a train, not a lane" }
        if (Test-GitBusy $L.Path) { Fail "a git operation is in progress in lane $n" }
        if (@(Get-Dirty $L.Path).Count) { Fail "lane $n has uncommitted changes: a train takes commits only" }
        $tip = @(GitIn $L.Path rev-parse HEAD)[0]
        $mf = Get-Marker $L.Path $tip
        if (-not (Test-Path -LiteralPath $mf)) { Fail "lane $n's tip $($tip.Substring(0, 8)) has no verification marker ($mf): lane.ps1 verify $n first (with its verifier's narrow nets)" }
        $m = Get-Content -LiteralPath $mf -Raw | ConvertFrom-Json -DateKind String
        $bad = @(Get-MarkerNeed $false | Where-Object { $c = $_; -not ($m.checks | Where-Object { $_.name -eq $c -and $_.ran_by -eq 'lane.ps1' -and $_.exit -eq 0 }) })
        if ($m.commit -ne $tip -or -not $m.ok -or $bad.Count) { Fail "lane $n's marker $mf does not pass its tip (missing / failed: $($bad -join ', '))" }
        $fork = @(GitIn $Main merge-base $MainBranch $tip)[0]
        if (-not @(GitIn $Main rev-list "$fork..$tip" | Where-Object { $_ }).Count) { Fail "lane $n has nothing main lacks" }
        if ($Wide) {   # (the wide set runs on the train below; an unmapped path still stops it: the interim rule's point 4)
            $cov = Get-MergeCoverage $L.Path $tip $fork $true
            if ($cov.Error) { Fail "the reach of lane $n could not be read ($($cov.Error)): no train (fails closed)" }
            $um = Get-UnmappedRefusal $n $cov.Unmapped; if ($um) { Fail "$um; no train" }
        }
        else {   # (no wide set on the train: each lane brings merge's own proof, its subject nets)
            $cov = Get-MergeCoverage $L.Path $tip $fork $false
            if ($cov.Error) { Fail "the subject nets of lane $n could not be read ($($cov.Error)): no train (fails closed)" }
            $um = Get-UnmappedRefusal $n $cov.Unmapped; if ($um) { Fail "$um; no train" }
            # (the merge gate of 3 Dec 2026 as merge takes it: the missing nets owed)
            $ng = $null
            if ($cov.Missing.Count) {
                $ng = Get-OwedRule $cov.Missing
                if ($ng -and $ng.Owed.Count) { Say "lane ${n}: the merge gate of 3 Dec 2026: the nets OWED (batched on main, nets.ps1 -Owed): $($ng.Owed -join ', ')"; $cov.Missing = @($ng.Rest) } else { $ng = $null }
            }
            # (a waiver as merge takes it: the lane's own tip, its missing subject nets only)
            $wv = if ($cov.Missing.Count) { Find-Waiver $L.Path $n $tip $cov.Set $cov.Missing $fork } else { $null }
            if ($wv -and $wv.Error) { Fail "lane ${n}: $($wv.Error); no train (fails closed)" }
            if ($cov.Missing.Count -and -not $wv) { Fail "lane $n's diff reaches subject net(s) no recorded run passed on its tip $($tip.Substring(0, 8)) or on a rebase-equal earlier one: $($cov.Missing -join ', ') (tools\test\nets.ps1 -Lane $($L.Path) -Changed -Verify -BenchOnly, once; or the driver's waiver, tools\test\README.md section 3 point 7)" }
            if ($wv) { foreach ($l in $wv.Lines) { Say "lane ${n}: $l" }; Say "lane ${n}: subject nets $($cov.Set -join ', '): WAIVED $($cov.Missing -join ', '); the rest passed ($($cov.From -join '; '))" }
            else { Say "lane ${n}: subject nets $(if ($cov.Set.Count) { "$($cov.Set -join ', ') passed ($($cov.From -join '; '))" } else { 'none: the diff reaches no net' })" }
        }
        $lanes +=[pscustomobject]@{ Name = $n; Path = $L.Path; Tip = $tip; Fork = $fork; At = ''; Waiver = $(if (-not $Wide) { $wv } else { $null })
                                    Owed = $(if (-not $Wide -and $ng) { @($ng.Owed) } else { @() }) }
    }
    $head = (GitIn $Main symbolic-ref --quiet HEAD | Select-Object -First 1)
    if ($head -ne "refs/heads/$MainBranch") { Fail "the main checkout is not on $MainBranch ($head)" }
    if (Test-GitBusy $Main) { Fail 'a git operation is in progress in the main checkout' }
    # the train's worktree: a lane with no instance of its own
    $stamp = Get-Date -Format 'MMddHHmm'; $tn = "train-$stamp"; $k = 2
    # (and never the name of a train whose scratch is kept already: two trains in one minute wrote into one kept folder, 22 Nov 2026)
    while ((Get-Lane $tn).Exists -or (Get-Lane $tn).HasBranch -or @(@(Read-Registry) | Where-Object { $_.name -eq $tn }).Count -or (Test-Path -LiteralPath (Join-Path $Main "research\experience\trains\$tn"))) { $tn = "train-$stamp-$k"; $k++ }
    $script:Name = $tn; $script:From = $MainBranch; $script:MakeTrain = $true
    New-Lane
    $script:MakeTrain = $false
    $T = Get-Lane $tn
    $log = Join-Path $T.Path 'scratch\train.log'
    function TSay([string]$s) { $l = "[{0}] {1}" -f (Get-Date -Format 'HH:mm:ss'), $s; Add-Content -LiteralPath $log -Value $l; Write-Host $l }
    function Invoke-Step([string]$what, [string[]]$argv) {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $ErrorActionPreference = 'Continue'
        $o = @(& $pwsh -NoProfile -NonInteractive @argv 2>&1 | ForEach-Object { "$_" })
        $code = $LASTEXITCODE
        Add-Content -LiteralPath $log -Value (@("==== $what (exit $code, $([int]$sw.Elapsed.TotalSeconds) s)") + @($o | ForEach-Object { "    $_" }))
        [pscustomobject]@{ Code = $code; Out = $o; Secs = [int]$sw.Elapsed.TotalSeconds }
    }
    $nets = Join-Path $PSScriptRoot 'nets.ps1'   # (this copy's runner: a lane's own change to it is proven by its selftest, not trusted to judge itself)
    # resets the train to main's tip (or to $onto, a commit of main) and takes each lane's commits in order; a lane whose commits
    # conflict drops out (named)
    function Build-Train($list, [string]$onto = '') {
        $mt = if ($onto) { $onto } else { @(GitIn $Main rev-parse $MainBranch)[0] }
        $o = GitIn $T.Path reset --hard --quiet $mt; if ($script:GitCode) { throw "the train could not be reset to main: $($o -join ' ')" }
        $picked = @()
        foreach ($l in $list) {
            $o = GitIn $T.Path cherry-pick --allow-empty "$($l.Fork)..$($l.Tip)"
            if ($script:GitCode) {
                $u = @(GitIn $T.Path diff --name-only --diff-filter=U | Where-Object { $_ })
                $null = GitIn $T.Path cherry-pick --abort
                TSay "DROPPED $($l.Name): its commits do not apply on the train ahead of it ($(if ($u.Count) { "conflicts in $($u -join ', ')" } else { ($o | Select-Object -Last 2) -join ' ' })); sync it onto main after this train, then train it again"
                if (-not $WhatIf) { Add-LedgerLine $l.Name $l.Tip "train conflict ($tn)" }
                continue
            }
            $l.At = @(GitIn $T.Path rev-parse HEAD)[0]; $picked += $l
            TSay "  took $($l.Name) ($($l.Tip.Substring(0, 8))): train at $($l.At.Substring(0, 8))"
        }
        [pscustomobject]@{ Main = $mt; Picked = $picked }
    }
    # one check at a commit of the train. Without $what: the whole train check (verify, bench build, the wide nets); with the failure of
    # an earlier check: that check again (a bisect step; $what.Nets = the nets of this step). nets.ps1 runs each net that fails once more
    # ALONE (unit P5): FAILED NET = failed twice, FLAKE NET = passed alone (nobody is named for it), FLAKY AGAIN = a second flake within
    # 7 days (a fail to investigate, nobody named). -> @{ Ok; Kind; Nets (failed twice); Again; Flakes; Infra (failed with no net's
    # verdict: a refusal, a pool instance not given back - nothing to blame); Text }
    function Test-TrainAt([string]$commit, [string]$base, $what) {
        $res = [pscustomobject]@{ Ok = $false; Kind = 'nets'; Nets = @(); Again = @(); Flakes = @(); Infra = $false; Text = '' }
        $o = GitIn $T.Path reset --hard --quiet $commit; if ($script:GitCode) { throw "the train could not go to $commit" }
        if (-not $what -or $what.Kind -eq 'verify') {
            $r = Invoke-Step "verify at $($commit.Substring(0, 8))" @('-File', $PSCommandPath, 'verify', $tn)
            if ($r.Code -ne 0) { $res.Kind = 'verify'; $res.Text = "lane.ps1 verify (unit tests, the build of what changed, lints):$(($r.Out | Where-Object { $_ -match 'exit [1-9]|FAILED|REFUSED' } | Select-Object -First 3) -join ' | ')"; return $res }
            if (-not $Wide) { $res.Kind = 'verify'; $res.Ok = $true; return $res }   # (no -Wide: no bench build, no nets on the train)
            # (the wide set's game nets need the release build; verify builds it only when the diff changed a DLL input (the lean
            # checks, 27 Nov 2026): an up-to-date build is quick)
            $r = Invoke-Step "release build at $($commit.Substring(0, 8))" @('-File', (Join-Path $T.Path 'tools\build\buildlock.ps1'), 'release')
            if ($r.Code -ne 0) { $res.Kind = 'verify'; $res.Text = 'the release build failed'; return $res }
        } else {
            $r = Invoke-Step "release build at $($commit.Substring(0, 8))" @('-File', (Join-Path $T.Path 'tools\build\buildlock.ps1'), 'release')
            if ($r.Code -ne 0) { $res.Kind = $what.Kind; $res.Nets = @($what.Nets); $res.Text = 'the release build failed'; return $res }
        }
        if (-not $what -or $what.Kind -eq 'bench' -or @($what.Nets | Where-Object { $_ -match 'bench' }).Count) {
            $r = Invoke-Step "bench build at $($commit.Substring(0, 8))" @('-File', (Join-Path $T.Path 'tools\build\buildlock.ps1'), 'bench')
            if ($r.Code -ne 0) { $res.Kind = 'bench'; $res.Text = 'the bench build failed'; return $res }
        }
        if ($what -and $what.Kind -ne 'nets') { $res.Kind = $what.Kind; $res.Ok = $true; return $res }
        $nl = Join-Path $T.Path ("scratch\nets_{0}_{1}.log" -f $commit.Substring(0, 8), (Get-Date -Format 'HHmmss'))
        $argv = if ($what) { @('-File', $nets, '-Lane', $T.Path, '-Run', ($what.Nets -join ' ;; '), '-Out', $nl) + @($GateArgs) }
                else { @('-File', $nets, '-Lane', $T.Path, '-Changed', '-Base', $base, '-Out', $nl) + @($GateArgs) }
        $r = Invoke-Step "nets at $($commit.Substring(0, 8)) ($(if ($what) { 'the failing nets' } else { 'the wide set' }))" $argv
        $plan = @($r.Out | Where-Object { $_ -match '\] (FULL GATE|BY REACH|NOTHING TO RUN)' } | Select-Object -First 1)
        if (-not $what) { TSay "  wide set: $(($plan -replace '^\[[^\]]*\] ', '') -join '') (log $nl)" }
        # (nets.ps1's own verdict lines only, "[hh:mm:ss] TAG: ...": the indented lines are its groups' and retries' log tails, where a
        # group's FAILED NET may be a net that then passed alone)
        function Lines([string]$tag) { @($r.Out | Where-Object { $_ -match "^\[\d\d:\d\d:\d\d\] $tag`: " } | ForEach-Object { ($_ -split "\] $tag`: ", 2)[1].Trim() } | Select-Object -Unique) }
        $res.Nets = Lines 'FAILED NET'; $res.Again = Lines 'FLAKY AGAIN'; $res.Flakes = Lines 'FLAKE NET'
        foreach ($x in $res.Flakes) { TSay "  FLAKE at $($commit.Substring(0, 8)): $x failed in the run and passed alone (nobody named; kept in the flake log)" }
        if ($r.Code -eq 0) { $res.Ok = $true; return $res }
        $res.Infra = (-not $res.Nets.Count -and -not $res.Again.Count) -or @($r.Out | Where-Object { $_ -match "failure\(s\) that are no net's" }).Count -gt 0
        $res.Text = if ($res.Infra) { "nets.ps1 exit $($r.Code) with a failure that is no net's verdict (a refusal, a STOP, a pool instance not given back: see $nl)" }
                    elseif ($res.Nets.Count) { "failed (in the run and again alone): $($res.Nets -join ' ;; ')$(if ($res.Again.Count) { "; FLAKY AGAIN: $($res.Again -join ' ;; ')" })" }
                    else { "FLAKY AGAIN (passed alone, but a second flake within 7 days: a fail to investigate): $($res.Again -join ' ;; ')" }
        $res
    }
    # what main's commits $from..$to reach: '' = no net (each path of each commit, both sides of a rename, by the train's map and by
    # main's map at $to, each as nets.ps1 -Files reads it: no diff to narrow by, so AddsOnly / SaveNames rules take their full nets);
    # else the reason. A commit that changes the map itself, a git failure or a reach that cannot be read = a reason (fails closed)
    function Get-MainGainReach([string]$from, [string]$to) {
        $p1 = @(GitIn $Main log --no-renames -m --name-only --format= "$from..$to"); $c1 = $script:GitCode
        $p2 = @(GitIn $Main diff --no-renames --name-only $from $to); $c2 = $script:GitCode
        if ($c1 -or $c2) { return "its paths could not be listed (git log exit $c1, diff exit $c2)" }
        $paths = @(@($p1) + @($p2) | Where-Object { $_ } | Sort-Object -Unique)
        if (-not $paths.Count) { return '' }
        if ($paths -contains 'tools/test/nets_reach.psd1') { return 'it changes the reach map (tools/test/nets_reach.psd1): the train''s own reach may differ under it' }
        $mf = Join-Path $T.Path ("scratch\main_map_{0}.psd1" -f $to.Substring(0, 8))
        $mapText = @(& git.exe -C $Main show "${to}:tools/test/nets_reach.psd1" 2>$null); $sc = $LASTEXITCODE
        if ($sc -ne 0) { return "main's reach map at $($to.Substring(0, 8)) could not be read (git show exit $sc)" }
        [IO.File]::WriteAllText($mf, ($mapText -join "`r`n"))
        foreach ($m in @('', $mf)) {
            $rl = Join-Path $T.Path ("scratch\main_reach_{0}.log" -f (Get-Date -Format 'HHmmssfff'))
            $argv = @('-File', $nets, '-Lane', $T.Path, '-Changed', '-Reach', '-Files', ($paths -join ','), '-Out', $rl) + $(if ($m) { @('-ReachFile', $m) } else { @() })
            $r = Invoke-Step "the reach of main's new commits ($($from.Substring(0, 8))..$($to.Substring(0, 8)), $(if ($m) { "main's map" } else { "the train's map" }))" $argv
            $wide = @($r.Out | Where-Object { $_ -match '\] REACH WIDE: ' } | Select-Object -First 1)
            $unm = @($r.Out | Where-Object { $_ -match '\] REACH UNMAPPED: ' } | Select-Object -First 1)
            if ($r.Code -ne 0 -or -not $wide.Count -or -not $unm.Count) { return "their reach could not be read (nets.ps1 -Reach exit $($r.Code))" }
            $w = ($wide[0] -split '\] REACH WIDE: ', 2)[1].Trim(); $u = ($unm[0] -split '\] REACH UNMAPPED: ', 2)[1].Trim()
            if ($w -or $u -ne 'none') { return "its new commit(s) reach $(if ($w) { $w } else { 'no net' })$(if ($u -ne 'none') { "; unmapped: $u" })" }
        }
        ''
    }
    TSay "TRAIN $tn ($($T.Path)): $(($lanes | ForEach-Object { "$($_.Name) $($_.Tip.Substring(0, 8))" }) -join ', ')$(if ($WhatIf) { ' (WhatIf: main and the lanes stay as they are)' })"
    $active = @($lanes); $passed = $null; $base = ''; $result = ''; $flaked = @()
    try {
        while ($active.Count) {
            $b = Build-Train $active; $base = $b.Main
            $active = @($b.Picked)
            if (-not $active.Count) { $result = 'no lane left to train'; break }
            TSay "checking the train ($(($active | ForEach-Object Name) -join ' + ') on main $($base.Substring(0, 8))): $(if ($Wide) { 'verify, bench build, the wide set (-Wide)' } else { 'verify (no wide set: each lane''s subject nets stand)' })"
            $f = Test-TrainAt $active[-1].At $base $null
            if ($f.Ok) { $passed = $active; if ($f.Flakes.Count) { $flaked = @($f.Flakes) }; break }
            TSay "the train FAILED: $($f.Text)"
            # never a blame on one failure (the verifier of 297_: a flake in a bisect step named the wrong lane): nobody is named for a
            # failure that is no net's verdict, for a net that passed alone (FLAKE / FLAKY AGAIN) or for one that fails on main already
            if ($f.Infra) { $result = 'the wide run failed with no net''s verdict (see its log): nothing to bisect, nobody named, nothing merged'; break }
            if ($f.Kind -eq 'nets' -and -not $f.Nets.Count) { $result = "FLAKY AGAIN: $($f.Again -join ' ;; ') (each passed alone, but flaked twice within 7 days: a fail to investigate); nobody named, nothing merged"; break }
            # the bisect, per failing check, over the points 0 (main) .. k (the whole train): the first point where the check fails (in the
            # run and again alone) names its lane; point 0 = already on main = nobody. The checks whose next point is the same run together.
            $checks = if ($f.Kind -eq 'nets') { @($f.Nets) } else { @($f.Kind) }
            $points = @($base) + @($active | ForEach-Object At)
            $lo = @{}; $hi = @{}; foreach ($c in $checks) { $lo[$c] = 0; $hi[$c] = $active.Count }
            # (a step that fails with no net's verdict, or a check that flaked at its step, leaves ITS checks unresolved - nobody is named for them, the train stops after this
            # round - while the other checks go on: main's own tools cannot run a game net on a train worktree until the pool is on main)
            $unres = [ordered]@{}
            while ($true) {
                $open = @($checks | Where-Object { $lo[$_] -lt $hi[$_] -and -not $unres.Contains($_) }); if (-not $open.Count) { break }
                $mids = @{}; foreach ($c in $open) { $mids[$c] = [int][Math]::Floor(($lo[$c] + $hi[$c]) / 2) }
                $mid = [int]($mids.Values | Measure-Object -Maximum).Maximum   # (the latest point first: the lanes' own steps before main's)
                $batch = @($open | Where-Object { $mids[$_] -eq $mid })
                $label = if ($mid -eq 0) { "main $($base.Substring(0, 8)) alone" } else { "$(($active[0..($mid - 1)] | ForEach-Object Name) -join ' + ')" }
                $g = Test-TrainAt $points[$mid] $base ([pscustomobject]@{ Kind = $f.Kind; Nets = $(if ($f.Kind -eq 'nets') { $batch } else { @() }) })
                if ($g.Infra) {
                    foreach ($c in $batch) { $unres[$c] = "the step with $label failed with no net's verdict ($($g.Text))"; TSay "  bisect: $c with ${label}: NO VERDICT ($($g.Text)): nobody is named for it" }
                    continue
                }
                foreach ($c in $batch) {
                    # a check that flaked at this point (failed, passed alone; or FLAKY AGAIN) is no verdict either way (the second
                    # verifier of 297_: counted as "passes", an intermittent failure brought by an earlier lane was named to a later one)
                    if ($f.Kind -eq 'nets' -and ($g.Flakes -contains $c -or $g.Again -contains $c)) {
                        $unres[$c] = "it flaked at the step with $label (failed in the run, passed alone): no verdict there"
                        TSay "  bisect: $c with ${label}: FLAKE (failed in the run, passed alone): no verdict, nobody is named for it"
                        continue
                    }
                    $fails = if ($f.Kind -eq 'nets') { $g.Nets -contains $c } else { -not $g.Ok }
                    TSay "  bisect: $c with ${label}: $(if ($fails) { 'fails (in the run and again alone)' } else { 'passes' })"
                    if ($fails) { $hi[$c] = $mid } else { $lo[$c] = $mid + 1 }
                }
            }
            $onMain = @($checks | Where-Object { $lo[$_] -eq 0 -and -not $unres.Contains($_) })
            foreach ($c in $onMain) { TSay "  ALREADY ON MAIN: $c fails on main $($base.Substring(0, 8)) too: nobody is named for it" }
            $named = [ordered]@{}
            foreach ($c in $checks) { if ($unres.Contains($c)) { continue }; $i = $lo[$c]; if ($i -gt 0) { $n = $active[$i - 1].Name; if (-not $named.Contains($n)) { $named[$n] = @() }; $named[$n] += $c } }
            foreach ($n in $named.Keys) {
                $culprit = @($active | Where-Object { $_.Name -eq $n })[0]
                TSay "NAMED: lane $n brings the failure of $($named[$n] -join ' ;; ') (it passes without the lane, fails with it, twice each time); it drops out of the train"
                if ($WhatIf) { TSay "  (WhatIf: no ledger line)" } else { Add-LedgerLine $n $culprit.Tip "train failed ($tn`: $($f.Kind) $($named[$n] -join ' ;; '))" }
            }
            $active = @($active | Where-Object { -not $named.Contains($_.Name) })
            if ($unres.Count) { $result = "$($unres.Keys -join ' ;; ') could not be bisected ($(@($unres.Values)[0])): nobody named for $(if ($unres.Count -eq 1) { 'it' } else { 'them' }), the rest not trained again, nothing merged"; break }
            if ($onMain.Count) { $result = "$($onMain -join ' ;; ') already fail$(if ($onMain.Count -eq 1) { 's' }) on main: nobody named for $(if ($onMain.Count -eq 1) { 'it' } else { 'them' }), the rest not trained again, nothing merged (fix main first)"; break }
            if ($NoRetrain) { $result = "-NoRetrain: the rest ($(($active | ForEach-Object Name) -join ', ')) not trained again"; break }
            if ($active.Count) { TSay "training the rest again from the start: $(($active | ForEach-Object Name) -join ', ')" }
        }
        if ($passed) {
            $tip = $passed[-1].At
            $moved = @($passed | Where-Object { @(GitIn $_.Path rev-parse HEAD)[0] -ne $_.Tip -or @(Get-Dirty $_.Path).Count })
            $mt = @(GitIn $Main rev-parse $MainBranch)[0]
            # main moved during the train (22 Nov 2026: a HANDOFF.txt commit killed train-11211854): when every commit main gained reaches
            # no net by the map (Get-MainGainReach: the train's map and main's, as nets.ps1 unions them) the train is rebased onto the new
            # main and its verdict kept - the rebased tree may differ from the checked one only in the paths main changed; else it fails
            $why = ''
            for ($k = 0; -not $moved.Count -and $mt -ne $base -and $k -lt 3; $k++) {
                $why = Get-MainGainReach $base $mt
                if ($why) { break }
                $was = $tip
                $rb = Build-Train $passed $mt
                if (@($rb.Picked).Count -ne $passed.Count) { $why = 'a lane did not apply on the new main (named above)'; break }
                $tip = $passed[-1].At
                $gained = @(GitIn $Main diff --no-renames --name-only $base $mt | Where-Object { $_ })
                $diffT = @(GitIn $T.Path diff --no-renames --name-only $was $tip); $dc = $script:GitCode
                $extra = @($diffT | Where-Object { $_ -and $gained -notcontains $_ })
                if ($dc -ne 0 -or $extra.Count) { $why = "the rebased train differs from the checked one beyond main's own paths ($(if ($dc) { "git diff exit $dc" } else { ($extra | Select-Object -First 3) -join ', ' }))"; break }
                TSay "main moved during the train ($($base.Substring(0, 8)) -> $($mt.Substring(0, 8))): its new commit(s) reach no net ($($gained.Count) path(s)): the train rebased onto it ($($was.Substring(0, 8)) -> $($tip.Substring(0, 8))), the verdict kept"
                $base = $mt
                $mt = @(GitIn $Main rev-parse $MainBranch)[0]
            }
            if ($moved.Count) { $result = "lane(s) $(($moved | ForEach-Object Name) -join ', ') changed during the train: not merged (train them again)"; $passed = $null }
            elseif ($mt -ne $base) { $result = "main moved during the train ($($base.Substring(0, 8)) -> $($mt.Substring(0, 8))$(if ($why) { "; $why" })): not merged (train again)"; $passed = $null }
            elseif ($WhatIf) { TSay "WhatIf: $(if ($Wide) { 'the wide set' } else { 'the train (verify)' }) PASSED on $($tip.Substring(0, 8)); main would fast-forward $($base.Substring(0, 8))..$($tip.Substring(0, 8)) and $(($passed | ForEach-Object Name) -join ', ') would be merged; nothing moved" }
            else {
                $changed = @(GitIn $Main diff --name-only "$base..$tip" | Where-Object { $_ })
                $mainDirty = @(Get-Dirty $Main | ForEach-Object { $_.Substring(3) -replace '^.* -> ', '' -replace '^"|"$', '' })
                $clash = @($changed | Where-Object { $mainDirty -contains $_ })
                if ($clash.Count) { $result = "the main checkout has uncommitted changes in file(s) the train changes: $($clash -join ', ')"; $passed = $null }
                else {
                    # the owed nets' ledger rows first (the merge gate of 4 Dec 2026): no row, no merge; a merge that fails takes them back
                    $owedAt = @(); $owedErr = ''
                    foreach ($l in @($passed | Where-Object { @($_.Owed).Count })) {
                        try { Add-OwedLine $l.Name $l.At $base $l.Owed; $owedAt += $l.At; TSay "  lane $($l.Name): nets owed: $($l.Owed -join ', ') ($(Get-OwedLedger))" }
                        catch { $owedErr = "the owed ledger rows of lane $($l.Name) could not be written ($($_.Exception.Message))"; break }
                    }
                    $o = if ($owedErr) { @($owedErr) } else { GitIn $Main merge --ff-only --quiet $tip }
                    if ($owedErr -or $script:GitCode -or @(GitIn $Main rev-parse $MainBranch)[0] -ne $tip) {
                        foreach ($a in $owedAt) { try { Remove-OwedLines $a } catch { TSay "  WARNING: the owed rows of $a stay in $(Get-OwedLedger): $($_.Exception.Message)" } }
                        $result = $(if ($owedErr) { "$owedErr`: not merged" } else { "git merge --ff-only failed: $($o -join ' ')" }); $passed = $null
                    }
                    else {
                        TSay "MERGED: main fast-forwarded $($base.Substring(0, 8))..$($tip.Substring(0, 8)) (nothing pushed)"
                        foreach ($l in $passed) {
                            # the lane's branch to its own commit in the train, so it reads as merged (lane.ps1 remove <lane> as usual)
                            $o = GitIn $l.Path reset --hard --quiet $l.At
                            TSay $(if ($script:GitCode) { "  lane $($l.Name): its branch could not be moved to $($l.At.Substring(0, 8)) ($($o -join ' ')): remove it with -Abandon (main holds its commits)" } else { "  lane $($l.Name): merged as $($l.At.Substring(0, 8)); lane.ps1 remove $($l.Name)" })
                            $wrec = ''
                            if ($l.Waiver) {
                                try { $wrec = Save-WaiverRecord $l.Waiver $l.Name $l.Tip "train $tn, as $($l.At.Substring(0, 8))"; TSay "  lane $($l.Name): the waiver's merge record: $wrec" }
                                catch { $wrec = "not written: $($_.Exception.Message)"; TSay "  lane $($l.Name): warning: the waiver's merge record was not written ($($_.Exception.Message)); it stays at $($l.Waiver.File)" }
                            }
                            $null = Update-Registry { param($ls) foreach ($e in $ls) { if ($e.name -eq $l.Name) { $e | Add-Member -NotePropertyName merged -NotePropertyValue (@($e.merged | Where-Object { $_ }) + "$($l.At) $(Get-Date -Format s) (train $tn$(if ($wrec) { "; waiver $wrec" }))") -Force } }; , $ls }
                            Add-LedgerLine $l.Name $l.At "merged (train $tn)"
                        }
                    }
                }
            }
        }
    } catch { $result = "the train stopped: $($_.Exception.Message) (lane.ps1 line $($_.InvocationInfo.ScriptLineNumber))"; $passed = $null }
    # the train's worktree goes; its log and scratch are kept (its branch first back on main's tip, so nothing is stashed)
    $keep = Join-Path $Main "research\experience\trains\$tn"
    $null = GitIn $T.Path reset --hard --quiet $(if ($passed -and -not $WhatIf) { $passed[-1].At } else { @(GitIn $Main rev-parse $MainBranch)[0] })
    if ($passed) { TSay "TRAIN PASSED: $(($passed | ForEach-Object Name) -join ', ')$(if ($flaked.Count) { "; with $($flaked.Count) FLAKE(S), each failed in the run and passed alone (not a pass of the run: kept in the flake log): $($flaked -join ' ;; ')" })$(if ($WhatIf) { ' (WhatIf: nothing moved)' }); log $keep\scratch\train.log" }
    else { TSay "TRAIN FAILED: $(if ($result) { $result } else { 'see above' }); main and the lanes as they were; log $keep\scratch\train.log" }
    # Its helpers first (the verifier of 297_: the screen sampler a net's deploy started from the train worktree, which ends 60 s after
    # its game, held the worktree at the removal): every process of the worktree is waited for, at most 150 s; a sampler is asked to
    # end by the harness's own stop file (research\experience\shots\sampler<n>.stop, as deploy.ps1 asks before a new session) unless a
    # sampler of the same instance runs outside the train (it would end too: then this one's own end is waited for). Nothing is killed;
    # one still running at the end leaves the worktree in place, named, and the train's verdict stands.
    $shots = Join-Path $Main 'research\experience\shots'; $wrote = @(); $sw = [Diagnostics.Stopwatch]::StartNew()
    while (($procs = @(Get-LaneProcesses $T.Path)).Count -and $sw.Elapsed.TotalSeconds -lt 150) {
        foreach ($p in $procs) {
            $cl = "$($p.CommandLine)"; if ($cl -notmatch 'flshots\.ps1') { continue }
            $inst = if ($cl -match '-Instance\s+"?([0-9A-Za-z_]+)') { $Matches[1] } else { '' }
            # (the stop file lies beside the sampler's own -Dir: since 4 Dec 2026 a sampler is opt-in and a lane's own writes into its scratch\shots)
            $sRoot = if ($cl -match '-Dir\s+"([^"]+)"') { Split-Path $Matches[1] -Parent } else { $shots }
            $sf = Join-Path $sRoot $(if ($inst) { "sampler$inst.stop" } else { 'sampler.stop' })
            if ($wrote -contains $sf) { continue }
            $rx = if ($inst) { "-Instance\s+`"?$([regex]::Escape($inst))(\s|`"|$)" } else { '^(?!.*-Instance [1-9a-zA-Z])' }
            $others = @(Get-CimInstance Win32_Process -Filter "Name='pwsh.exe'" | Where-Object { "$($_.CommandLine)" -match 'flshots\.ps1' -and "$($_.CommandLine)" -match $rx -and -not (Test-CommandLineInFolder "$($_.CommandLine)" $T.Path) })
            if ($others.Count) { continue }
            try { $null = [IO.Directory]::CreateDirectory($sRoot); [IO.File]::WriteAllText($sf, 'stop'); $wrote += $sf; TSay "  the train's screen sampler (pid $($p.ProcessId), instance $inst) asked to end: $sf" } catch { }
        }
        Start-Sleep 2
    }
    foreach ($sf in $wrote) { try { [IO.File]::Delete($sf) } catch { } }
    $left = @(Get-LaneProcesses $T.Path)
    # (not through Invoke-Step: the log it writes to goes with the worktree; the result is added to the kept copy)
    $ErrorActionPreference = 'Continue'
    if ($left.Count) { $rc = 1; $ro = @("process(es) still run from the train worktree after $([int]$sw.Elapsed.TotalSeconds) s: " + (($left | ForEach-Object { Format-Holder $_ }) -join ' | ')) }
    else { $ro = @(& $pwsh -NoProfile -NonInteractive -File $PSCommandPath remove $tn -KeepScratch $keep 2>&1 | ForEach-Object { "$_" }); $rc = $LASTEXITCODE }
    $ErrorActionPreference = 'Stop'
    $msg = if ($rc -eq 0) { "the train worktree $tn removed$(if ($sw.Elapsed.TotalSeconds -ge 2) { " (after $([int]$sw.Elapsed.TotalSeconds) s for its helpers)" }); its scratch in $keep" } else { "the train worktree $tn NOT removed: $(($ro | Select-Object -Last 2) -join ' | ') (lane.ps1 remove $tn -KeepScratch $keep; the train's verdict stands)" }
    Write-Host $msg
    $kl = Join-Path $keep 'scratch\train.log'
    try { if (Test-Path -LiteralPath $kl) { Add-Content -LiteralPath $kl -Value (@("==== remove the train worktree (exit $rc)") + @($ro | ForEach-Object { "    $_" }) + @($msg)) } } catch { }
    if (-not $passed) { exit 1 }
}

# -WhatIf only where it is implemented (a `new -WhatIf` once made the lane: the breaker, 12 Nov 2026)
if ($WhatIf -and $Command -notin 'merge', 'remove', 'train') { Fail "-WhatIf is for merge, remove and train only; '$Command' would really run" }
if ($Wide -and $Command -notin 'merge', 'train') { Fail "-Wide is for merge and train only (the bench takeover)" }
# a relative -KeepScratch resolves against FLvibed's root ($Main), never the caller's folder (it landed in the environment root, 21 Nov 2026)
if ($KeepScratch) { $KeepScratch = Resolve-KeepScratch $KeepScratch $Main; Say "-KeepScratch resolved to $KeepScratch" }
switch ($Command) {
    'new' { New-Lane }
    'adopt' { Add-Lane }
    'status' { Show-Status }
    'sync' { Sync-Lane }
    'verify' { Test-Lane }
    'changes' { Show-Changes }
    'swapcheck' { Show-SwapCheck }
    'merge' { Merge-Lane }
    'remove' { Remove-Lane }
    'train' { Start-Train }
    default { Fail "unknown command '$Command': new, status, sync, verify, changes, merge, remove, adopt, train (the header of $PSCommandPath)" }
}
exit 0
