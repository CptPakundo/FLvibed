# One build at a time: build.cmd cleans and rewrites build\<config>\, so two builds started together break each other
# (parallel agents or sessions, 24 Oct 2026). This wrapper takes a machine-wide mutex, waits for the running build if
# there is one, then runs build.cmd with the given target and prints its result and time.
# Usage (PowerShell): tools\build\buildlock.ps1 [dev|impl|implquick|release|relink|sigtool|padprobe|test|testasan|testubsan|test64|analyze|setup] [extra build.cmd argument, e.g. test's
# install folder]   exit code = build.cmd's.   tools\build\buildlock.ps1 [target] -MutexName: prints the lock name that target takes in
# this checkout, builds nothing.
param([string]$Target = 'dev', [string]$Arg = '', [switch]$MutexName)
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent

# The lock's scope (12 Nov 2026, parallel lanes: tools\test\lane.ps1). Two builds break each other only in the SAME build\
# folder, and each checkout has its own. The main checkout (and any copy outside git) keeps the one machine-wide name
# its sessions and agents share; a linked git worktree (a lane, ..\FLvibed-lane-<name>) locks its own folder only, so
# lanes build beside main and beside each other (the maintainer wants that when the machine allows it: tools\test\README.md
# section 4). tools\test\lane.ps1 Get-BuildMutexName computes the same lane name: keep them equal.
# A lane verify's fresh clone (<lane>\.lane\fresh_<8 hex>, a plain shared clone with its own build\) locks itself only too
# (22 Nov 2026, audit 333_: it queued 78-79 s behind main's builds in 2 of 6 verifies). The name only picks which builds
# wait for which; it changes nothing a build writes.
function Get-FLBuildMutexName([string]$Root) {
    $full = [IO.Path]::GetFullPath($Root).TrimEnd('\')
    $fresh = (Split-Path $full -Leaf) -match '^fresh_[0-9a-f]{8}\z' -and (Split-Path (Split-Path $full -Parent) -Leaf) -ieq '.lane'
    $gd = "$(git -C $Root rev-parse --path-format=absolute --git-dir 2>$null)"
    $cd = "$(git -C $Root rev-parse --path-format=absolute --git-common-dir 2>$null)"
    if (-not $fresh -and (-not $gd -or -not $cd -or [IO.Path]::GetFullPath($gd) -ieq [IO.Path]::GetFullPath($cd))) { return 'Global\FLvibedBuild' }
    $h = [Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($full.ToLowerInvariant()))
    'Global\FLvibedBuild_' + ([BitConverter]::ToString($h, 0, 6) -replace '-', '')
}
$lockName = Get-FLBuildMutexName $root
# The unit builds (test, testasan, testubsan, test64) write only build\<target>\ and read only the sources (build.cmd :testbuild, :testubsan:
# no build\sdl3, no other target's output; the tests' temporary files are per process), so each takes a lock of its own beside the
# checkout's: nets.ps1 runs the game-free nets side by side (22 Nov 2026, audit 333_ W1). Every other target keeps the checkout's
# lock (dev, impl, release and analyze share build\sdl3; setup reads build\release). tools\test\lane.ps1 $UnitLockTargets: keep them equal.
$UnitLockTargets = 'test', 'testasan', 'testubsan', 'test64'
if ($UnitLockTargets -contains $Target.ToLowerInvariant()) { $lockName += '_' + $Target.ToLowerInvariant() }
if ($MutexName) { $lockName; exit 0 }
# A debug-symbol server of its own per build lock (9 Dec 2026): the one machine-wide mspdbsrv.exe that every cl /Zi and every
# link writes PDBs through reached its 32-bit ceiling under the parallel lanes, and then every build failed (C1090, C2471,
# LNK1201, LNK1318); a private endpoint per checkout (main and each lane, a unit target its own) fixed it for main and two lanes.
# The compiler starts that server itself and it ends when idle; build.cmd bench records it in build\bench\core\env.txt, so the
# fast reload's compiles use the same one. (The bench's own objects carry their debug information, /Z7, and need no server to
# compile; its two links and every other target's /Zi compiles do.)
$env:_MSPDBSRV_ENDPOINT_ = ($lockName -replace '^Global\\', '') + '_pdb'

# What a build was built from (29 Oct 2026; the leg history recorded HEAD + "+dirty" from a plain git status, which the
# leg bookkeeping itself dirties - 699 of 881 rows): build\<config>\build_info.txt = "<HEAD>[+dirty] src:<hash8|clean>
# <target> <time>", where dirty / the hash cover only the build's inputs (core, the modules' src, build.cmd: uncommitted
# changes and new files). deploy.ps1 copies it next to the DLLs as FLvibed.build.txt; flleg.ps1 records it. The writer, each
# target's inputs and the freshness check: tools\build\buildinfo.ps1 (mptest's stamp from 27 Nov 2026: flbench prove checks it).
. (Join-Path $PSScriptRoot 'buildinfo.ps1')
$mutex = New-Object System.Threading.Mutex($false, $lockName)
$waited = [Diagnostics.Stopwatch]::StartNew()
try {
    if (-not $mutex.WaitOne(0)) {
        "waiting for the running build..."
        $null = $mutex.WaitOne()
    }
} catch [System.Threading.AbandonedMutexException] {
    "the previous build's process died holding the lock: taken over"   # WaitOne owns the mutex now
}
try {
    if ($waited.Elapsed.TotalSeconds -gt 1) { "waited $([int]$waited.Elapsed.TotalSeconds) s for the lock" }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $extra = if ($Arg) { " `"$Arg`"" } else { '' }
    $out = & cmd /c "`"$root\build.cmd`" $Target$extra" 2>&1 | Out-String -Stream
    $code = $LASTEXITCODE
    # The toolchain's own PDB-server faults (17 Nov 2026: C2471 "cannot update program database" on every source of 4 of 15 unit builds
    # in a row; C1090 / LNK1318 are the same server failing under load) say nothing about the code: one more try, said out loud.
    # A failure that comes again is real and stays failed. (The unit builds no longer write a compiler PDB: build.cmd :testbuild.)
    if ($code -ne 0 -and ($out | Select-String -Pattern 'error C2471|fatal error C1090|error LNK1318' -Quiet)) {
        "the PDB server failed (C2471 / C1090 / LNK1318): building once more"
        $out = & cmd /c "`"$root\build.cmd`" $Target$extra" 2>&1 | Out-String -Stream
        $code = $LASTEXITCODE
    }
    $sw.Stop()
    # the stamp before any output: a caller's `| Select-Object -First n` stops this script at its n-th line, and the stamp
    # written after the output was then never written (29 Oct 2026: four dev builds kept the 12:34 stamp of an older HEAD)
    if ($code -eq 0 -and $Target -in 'dev', 'impl', 'implquick', 'release', 'bench', 'mptest') { Write-FLBuildInfo $root $Target }
    # the unit tests' failures are their own lines (no "error" in them): show the whole run when they fail
    # (testasan too: an AddressSanitizer report is a block of lines starting with "==<pid>=="; testubsan: the trap's "UBSAN TRAP" block)
    # (the bench's incremental build says what it compiled and linked: its "benchinc:" lines, tools\build\benchinc.ps1)
    # (the unit targets linked but not run, features first: build.cmd :unitrun's line "unit tests: LINKED ONLY ...")
    if ($Target -in 'test', 'testasan', 'testubsan', 'test64' -and $code -ne 0) { $out } else { $out | Select-String -Pattern 'warning|error|^benchinc|^unit tests: ' | ForEach-Object { "$_" } }
    # a failure with no "error" line (a refused toolset, a tool that died, cmd's own messages) shows its last lines
    if ($code -ne 0 -and -not ($out | Select-String -Pattern 'error' -Quiet)) { $out | Select-Object -Last 30 }
    "$Target build: exit $code, $([int]$sw.Elapsed.TotalSeconds) s"
    exit $code
} finally {
    $mutex.ReleaseMutex()
    $mutex.Dispose()
}
