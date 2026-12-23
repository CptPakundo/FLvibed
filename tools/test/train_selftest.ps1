# Self-test of `lane.ps1 train` (unit P3, audit 292_ / 297_, 21 Nov 2026) in a throw-away environment: no game, no real lane, no
# real registry, slot or pool instance. A temporary environment folder holds its own FLvibed repository (this checkout's lane.ps1,
# nets.ps1 and gatepool.ps1; a stand-in buildlock.ps1 that stamps its builds as the real one does; module_lint.py that passes; a copy of
# the Python venv's launcher), its own .flvibed\lanes.json and ledger, an Install with two pool instances (91, 92) and a reach map
# whose nets are small scripts: a game-free one and a "game" one that runs on {I} and fails when the file planted.txt exists (and a
# second "game" one for case 7).
# Cases: (1) refusals before anything is made (an unverified lane, 5 lanes, a lane named twice); (2) a train of d1 + d2 where d2
# plants the failure: the wide run fails, the bisect names d2 (ledger "train failed"), d1 trains again alone and merges: main holds
# d1's commit and not d2's, d1's branch reads as merged, the pool instances are byte for byte as before, the train worktree is gone;
# (3) a lane whose commits conflict with main: dropped, named, nothing merged; (4) -WhatIf: the train passes, main and the lane stay,
# no ledger line, a helper left running from the train worktree is waited for (not killed) before the removal; (5) a planted flake: a
# FLAKE, nobody named, the train passes naming it; (6) a failure already on main: the bisect tests main itself, nobody named;
# (0) lane.ps1 merge (22 Nov 2026, the maintainer: no wide set by default) refuses a lane with no recorded subject run, goes after a recorded
# -Changed -Verify run on its tip, goes for a lane that reaches no net; -Wide still needs the wide set on exactly the tip; after a pure
# rebase (sync) the earlier tip's subject record stands, after a rebase that changed a hunk it does not; a train without -Wide refuses
# a lane with no subject record and passes on verify alone (no bench build, no nets); cases 1-10 run the train with -Wide; (7) a bisect step with no net's verdict (its
# pool instance not given back) leaves only its own check unresolved, nobody named for it, while the other check's bisect goes on and
# names its lane (the second verifier of 297_); (8) a check that FLAKES at a bisect step (an intermittent failure) stays unresolved there:
# nobody named, never the later lane; (9) a check that flakes at a step leaves only itself unresolved: the other check of the same
# step goes on and names its lane (the verifier of 297_ FIX advisories); (10) main moves during the train: by a commit that reaches no
# net, the train is rebased onto it and merges; by one that reaches nets, "main moved during the train", not merged (22 Nov 2026);
# (11) lane.ps1 merge rebases a lane itself when main moved only in files the lane does not touch, its marker carried; refuses a
# shared file, a rename of the lane's file and an unverified tip (27 Nov 2026).
# Usage (PowerShell tool): tools\test\train_selftest.ps1     exit 0 = PASS, 1 = FAIL. About 4 minutes.
$ErrorActionPreference = 'Stop'
Remove-Item Env:FLVIBED_STATE_DIR -ErrorAction SilentlyContinue   # (the throw-away environment's own .flvibed\, never the real local state)
$pwshExe = (Get-Process -Id $PID).Path
$fails = 0
function Check([string]$what, [bool]$ok, [string]$seen = '') { Write-Host ("  {0}  {1}{2}" -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what, $(if ($seen -and -not $ok) { "   [$seen]" })); if (-not $ok) { $script:fails++ } }
$envd = Join-Path ([IO.Path]::GetTempPath()) ("train_selftest_" + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$main = Join-Path $envd 'FLvibed'
$tGit = @('-c', 'core.hooksPath=', '-c', 'user.name=t', '-c', ('user.email=t' + [char]64 + 'selftest.invalid'), '-c', 'core.autocrlf=false')   # (no literal address: the pre-commit hook)
function G([string]$dir) { $o = @(& git -C $dir @tGit @args 2>&1 | ForEach-Object { "$_" }); $script:gc = $LASTEXITCODE; $o }
function W([string]$path, [string]$text) { $null = [IO.Directory]::CreateDirectory((Split-Path $path -Parent)); [IO.File]::WriteAllText($path, $text) }
$lanePs = Join-Path $main 'tools\test\lane.ps1'
function LaneCmd([string]$cmdText) { $o = (& $pwshExe -NoProfile -NonInteractive -Command "& '$lanePs' $cmdText" *>&1 | Out-String); [pscustomobject]@{ Text = $o; Exit = $LASTEXITCODE } }
$gateArgs0 = "-GateArgs @('-NoLooseCheck', '-PollSec', '1', '-Pool', '91,92', '-PoolRoot', '$main\Install')"
$gateArgs = "-Wide $gateArgs0"   # (cases 1-10 test the wide train, the bench takeover's; the default train runs no wide set: case 0)
try {
    # ---- the environment
    foreach ($f in 'lane.ps1', 'nets.ps1', 'gatepool.ps1', 'nogames.ps1') { W (Join-Path $main "tools\test\$f") (Get-Content -LiteralPath (Join-Path $PSScriptRoot $f) -Raw) }
    W (Join-Path $main 'tools\build\buildlock.ps1') @'
param([string]$Target)
# the stand-in build: release / bench / dev stamp their folder as tools\build\buildlock.ps1 Write-FLBuildInfo does; test passes
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$sha = "$(git -C $root rev-parse HEAD)".Trim()
$dirty = @(git -C $root status --porcelain --untracked-files=no).Count
if ($Target -in 'release', 'bench', 'dev') {
    $d = Join-Path $root "build\$Target"; $null = [IO.Directory]::CreateDirectory($d)
    [IO.File]::WriteAllText((Join-Path $d $(if ($Target -eq 'bench') { 'flbench.exe' } else { 'FLvibed.dll' })), 'bin')
    [IO.File]::WriteAllText((Join-Path $d 'build_info.txt'), "$sha$(if ($dirty) { '+dirty' }) src:clean $Target $(Get-Date -Format s)`n")
}
"stand-in build $Target at $($sha.Substring(0, 8)): exit 0"
exit 0
'@
    # (the three lints verify runs, stand-ins that pass; the clock and wait lints came on 22 Nov 2026 and this environment lacked
    # them until 27 Nov: verify refused every lane here, "not in the lane: lane.ps1 sync first")
    foreach ($lint in 'module_lint.py', 'clock_lint.py', 'wait_lint.py') { W (Join-Path $main "tools\test\$lint") "import sys`nsys.exit(0)`n" }
    W (Join-Path $main 'tools\test\nets_reach.psd1') @'
@{
    Nets = @{ unitnet = 'tests\unit.ps1'; gamenet = 'tests\game.ps1 -Instance {I}'; gamenet2 = 'tests\game2.ps1 -Instance {I}' }
    Groups = @(, @('unitnet', 'gamenet', 'gamenet2'))
    Aliases = @{}
    Rules = @(@{ Globs = @('*'); Not = @('notes/*', 'vdocs/*', 'a2/*'); Nets = @('unitnet', 'gamenet') }
              @{ Globs = @('notes/*'); Nets = @() }
              @{ Globs = @('vdocs/*'); Nets = @('unitnet', 'gamenet'); Verify = @('unitnet') }
              @{ Globs = @('a2/*'); Nets = @('gamenet2') })
    Builds = @{ 'tests\unit.ps1' = 'none'; 'tests\game.ps1' = 'release'; 'tests\game2.ps1' = 'release' }
}
'@
    W (Join-Path $main 'tests\unit.ps1') "'unit fine'; exit 0`n"
    # the "game" net: planted.txt = a real failure (every time); flake.txt = a flake (fails the first time its tag is seen in this
    # environment, then passes); helper.txt = it leaves a helper running from the checkout for 12 s (as deploy's screen sampler does)
    W (Join-Path $main 'tests\game.ps1') @'
param([string]$Instance)
$root = Split-Path $PSScriptRoot -Parent   # (tests\ is one level down: the 25 Nov cleanup's two levels looked for planted.txt beside the checkouts)
$e = Join-Path $root "Install\instances\$Instance\Freelancer HD Edition\EXE"
[IO.File]::WriteAllText((Join-Path $e 'logs\game.log'), "a game on $Instance")
if (Test-Path -LiteralPath (Join-Path $root 'helper.txt')) { $null = Start-Process (Get-Process -Id $PID).Path -WindowStyle Hidden -ArgumentList "-NoProfile -Command `"Start-Sleep 12; '$root' | Out-Null`"" }
# mm\*.txt = "<tag> <path>": main moves during the train - once per tag in this environment, the net commits <path> to the main
# checkout (case 10)
foreach ($mm in @(Get-ChildItem -LiteralPath (Join-Path $root 'mm') -Filter '*.txt' -File -ErrorAction SilentlyContinue)) {
    $tag, $p = -split (Get-Content -LiteralPath $mm.FullName -Raw); $mk = Join-Path (Split-Path $root -Parent) "mainmoved_$tag.txt"
    if (Test-Path -LiteralPath $mk) { continue }
    [IO.File]::WriteAllText($mk, 'x'); $md = Join-Path (Split-Path $root -Parent) 'FLvibed'; $f = Join-Path $md $p
    $null = [IO.Directory]::CreateDirectory((Split-Path $f -Parent)); [IO.File]::WriteAllText($f, "main moved ($tag)`n")
    $null = & git -C $md add -- $p 2>&1; $null = & git -C $md commit -q -m "main moves: $p" -- $p 2>&1
    "main moved: $p committed"
}
if (Test-Path -LiteralPath (Join-Path $root 'planted.txt')) { 'the planted failure'; exit 3 }
if (Test-Path -LiteralPath (Join-Path $root 'flake.txt')) {
    $m = Join-Path (Split-Path $root -Parent) ('flaked_' + (Get-Content -LiteralPath (Join-Path $root 'flake.txt') -Raw).Trim() + '.txt')
    if (-not (Test-Path -LiteralPath $m)) { [IO.File]::WriteAllText($m, 'x'); 'a planted flake: fails this once'; exit 5 }
}
'game fine'; exit 0
'@
    # the second "game" net (case 7): a2\fail.txt = a real failure; a2\bad.txt without a2\fix.txt = the net passes but leaves a reparse
    # point in its pool instance, so the instance is NOT given back: a run with no net's verdict (as a pool STOP is in a real train)
    W (Join-Path $main 'tests\game2.ps1') @'
param([string]$Instance)
$root = Split-Path $PSScriptRoot -Parent   # (tests\ is one level down: the 25 Nov cleanup's two levels looked for planted.txt beside the checkouts)
$e = Join-Path $root "Install\instances\$Instance\Freelancer HD Edition\EXE"
[IO.File]::WriteAllText((Join-Path $e 'logs\game2.log'), "a game2 on $Instance")
if ((Test-Path -LiteralPath (Join-Path $root 'a2\bad.txt')) -and -not (Test-Path -LiteralPath (Join-Path $root 'a2\fix.txt'))) {
    $null = New-Item -ItemType Junction -Path (Join-Path $e 'loop') -Target (Join-Path $e 'logs'); 'game2 fine, but its instance will not go back'; exit 0
}
if (Test-Path -LiteralPath (Join-Path $root 'a2\fail.txt')) { 'the planted failure of game2'; exit 3 }
# a2\intermittent.txt = "<tag> <n>": a real failure that shows only sometimes: game2 fails its first n runs under that tag in this
# environment (counted beside the checkouts), then passes (case 8)
$im = Join-Path $root 'a2\intermittent.txt'
if (Test-Path -LiteralPath $im) {
    $tag, $n = -split (Get-Content -LiteralPath $im -Raw); $cf = Join-Path (Split-Path $root -Parent) "intermittent_$tag.txt"
    $c = 1 + $(if (Test-Path -LiteralPath $cf) { [int](Get-Content -LiteralPath $cf -Raw) } else { 0 }); [IO.File]::WriteAllText($cf, "$c")
    if ($c -le [int]$n) { "the intermittent failure of game2 (run $c of $n failing)"; exit 6 }
}
'game2 fine'; exit 0
'@
    W (Join-Path $main 'docs\a.md') "line one`n"; W (Join-Path $main 'docs\b.md') "b`n"; W (Join-Path $main 'vdocs\q.md') "1`n2`n3`n4`n5`n"
    W (Join-Path $main '.gitignore') "/scratch/`n/.lane/`n/Install/`n/research/`n/build/`n"
    $null = [IO.Directory]::CreateDirectory((Join-Path $main 'research\experience\runs'))
    $venv = Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'research\tools\ocr\.venv'
    W (Join-Path $main 'research\tools\ocr\.venv\pyvenv.cfg') (Get-Content -LiteralPath (Join-Path $venv 'pyvenv.cfg') -Raw)
    $null = [IO.Directory]::CreateDirectory((Join-Path $main 'research\tools\ocr\.venv\Scripts'))
    [IO.File]::Copy((Join-Path $venv 'Scripts\python.exe'), (Join-Path $main 'research\tools\ocr\.venv\Scripts\python.exe'))
    $inst = Join-Path $main 'Install\Freelancer HD Edition\EXE'; W (Join-Path $inst 'Freelancer.exe') 'the game'
    . (Join-Path $PSScriptRoot 'gatepool.ps1'); Initialize-FLGateFs
    foreach ($n in '91', '92') {
        $ie = Join-Path $main "Install\instances\$n\Freelancer HD Edition\EXE"; $null = [IO.Directory]::CreateDirectory((Join-Path $ie 'logs'))
        [FLGateFs]::HardLink((Join-Path $ie 'Freelancer.exe'), (Join-Path $inst 'Freelancer.exe')); W (Join-Path $ie 'FLvibed.ini') "own`n"
    }
    function TreeSig([string]$n) {
        $r = Join-Path $main "Install\instances\$n"
        (@(Get-ChildItem -LiteralPath $r -Recurse -Force | Sort-Object FullName | ForEach-Object { $rel = $_.FullName.Substring($r.Length); if ($_.PSIsContainer) { "D $rel" } else { "F $rel $($_.Length) $(Get-FLGateSha $_.FullName) $($_.LinkType)" } })) -join "`n"
    }
    $sig = (TreeSig '91') + (TreeSig '92')
    $null = G $envd init -q -b main FLvibed
    # (the repository's own identity, as FLvibed's is repo-local: a train's picks commit under it)
    & git -C $main config user.name t; & git -C $main config user.email ('t' + [char]64 + 'selftest.invalid'); & git -C $main config core.hooksPath ''
    & git -C $main config core.autocrlf false   # (every worktree checks out what was committed: a CRLF checkout made every lane's commit touch every file)
    $null = G $main add -A; $null = G $main commit -q -m 'the environment'
    $null = [IO.Directory]::CreateDirectory((Join-Path $envd '.flvibed'))
    # ---- four lanes, each one commit, verified (d5: not verified)
    function New-Dummy([string]$n, [int]$inst, [hashtable]$files, [switch]$NoVerify) {
        $r = LaneCmd "new $n -Instance $inst -Owner selftest"
        if ($r.Exit -ne 0) { throw "lane $n not made: $($r.Text)" }
        $lp = Join-Path $envd "FLvibed-lane-$n"
        foreach ($k in $files.Keys) { W (Join-Path $lp $k) $files[$k] }
        $null = G $lp add -A; $null = G $lp commit -q -m "lane $n"
        if (-not $NoVerify) { $v = LaneCmd "verify $n"; if ($v.Exit -ne 0) { throw "lane $n not verified: $($v.Text)" } }
        # (the release build the "game" nets' preflight needs: verify builds only what the diff changed (the lean checks, 27 Nov
        # 2026), so a lane of documents has none; its author builds it, as here, when its subject nets need it)
        $null = & $pwshExe -NoProfile -NonInteractive -File (Join-Path $lp 'tools\build\buildlock.ps1') release *>&1
        $lp
    }
    Write-Host 'lane.ps1 train (a throw-away environment):'
    $d1 = New-Dummy 'd1' 61 @{ 'docs\a.md' = "line one, by d1`n" }
    $d2 = New-Dummy 'd2' 62 @{ 'docs\b.md' = "b, by d2`n"; 'planted.txt' = "fails the game net`n" }
    $d3 = New-Dummy 'd3' 63 @{ 'docs\a.md' = "line one, by d3`n" }
    $d4 = New-Dummy 'd4' 64 @{ 'docs\c.md' = "c`n"; 'helper.txt' = "a helper`n" }
    $d5 = New-Dummy 'd5' 65 @{ 'docs\d.md' = "d`n" } -NoVerify
    $d6 = New-Dummy 'd6' 66 @{ 'docs\e.md' = "e`n"; 'flake.txt' = "t1`n" }
    $d7 = New-Dummy 'd7' 67 @{ 'docs\f.md' = "f`n" }
    $d8 = New-Dummy 'd8' 68 @{ 'vdocs\v.md' = "v`n" }
    $d9 = New-Dummy 'd9' 69 @{ 'notes\n.md' = "n`n" }
    $main0 = "$(G $main rev-parse main)".Trim()
    # (0) lane.ps1 merge and the wide set (the verifier of 297_, check 1): a lane merges by itself only when every net its diff reaches
    # passed on its very tip (a recorded nets.ps1 -Changed run, or nothing to reach); else through a train
    $netsPs = Join-Path $main 'tools\test\nets.ps1'
    function NetsIn([string]$lp, [string]$more) { $o = (& $pwshExe -NoProfile -NonInteractive -Command "& '$netsPs' -Lane '$lp' -Changed -Base main -NoLooseCheck -PollSec 1 -Pool '91,92' -PoolRoot '$main\Install' $more -Out '$lp\scratch\nets_wide.log'" *>&1 | Out-String); [pscustomobject]@{ Text = $o; Exit = $LASTEXITCODE } }
    # Since the maintainer's word of 22 Nov 2026 ("No more full nets runs"): merge needs the SUBJECT nets (vdocs/*: unitnet), on the tip or
    # on an earlier tip equal but for a rebase; -Wide (the bench takeover) the wide set on exactly this tip, as before
    $r = LaneCmd 'merge d8 -WhatIf'
    Check 'merge of a lane with no recorded subject run: REFUSED, the subject net unitnet named, the -Verify run named' ($r.Exit -eq 1 -and $r.Text -match "REFUSED: lane d8's diff reaches 1 subject net\(s\) no recorded run passed on its tip [0-9a-f]{8} or on an earlier tip it equals but for a rebase: unitnet" -and $r.Text -match '-Changed -Verify') $r.Text.Trim()
    $n = NetsIn $d8 '-Verify'
    $r = LaneCmd 'merge d8 -WhatIf'
    Check 'after its subject run (-Changed -Verify: unitnet, recorded): merge goes (WhatIf), no wide set asked, the tip named' ($n.Exit -eq 0 -and $n.Text -match 'RECORD: the subject nets passed' -and $r.Exit -eq 0 -and $r.Text -match 'subject nets: unitnet - every one passed \(.*verify run [0-9a-f]{40}_\d+_\d+\.json on this tip' -and $r.Text -notmatch 'gamenet' -and $r.Text -match 'WhatIf: nothing merged') ("nets exit $($n.Exit); " + $r.Text.Trim())
    $r = LaneCmd 'merge d8 -Wide -WhatIf'
    Check '-Wide still enforces the wide set: REFUSED, gamenet missing on this tip' ($r.Exit -eq 1 -and $r.Text -match 'reaches 1 net\(s\) no run passed on its tip [0-9a-f]{8}: gamenet' -and $r.Text -match 'train d8 -Wide') $r.Text.Trim()
    $n = NetsIn $d8 ''
    $r = LaneCmd 'merge d8 -Wide -WhatIf'
    Check '-Wide after a wide run on the tip (recorded in .lane\nets\): merge goes (WhatIf), the record named' ($n.Exit -eq 0 -and $n.Text -match 'RECORD: the wide set passed' -and $r.Exit -eq 0 -and $r.Text -match 'wide set \(-Wide\): gamenet, unitnet - every one passed' -and $r.Text -match 'WhatIf: nothing merged') ("nets exit $($n.Exit); " + $r.Text.Trim())
    $r = LaneCmd 'merge d9 -WhatIf'
    Check 'a lane whose diff reaches no net (notes only): merge goes without any run (WhatIf)' ($r.Exit -eq 0 -and $r.Text -match 'subject nets: nothing: the diff reaches no net' -and $r.Text -match 'WhatIf: nothing merged') $r.Text.Trim()
    $r = LaneCmd "train d1 -WhatIf $gateArgs0"
    Check 'a train without -Wide takes a lane only with its subject nets recorded: d1 REFUSED before anything is made' ($r.Exit -eq 1 -and $r.Text -match "REFUSED: lane d1's diff reaches subject net\(s\) no recorded run passed" -and -not @(Get-ChildItem $envd -Directory -Filter 'FLvibed-lane-train-*').Count) $r.Text.Trim()
    # a sync: r1's rebase onto main is pure (main changed another line far from it... and another file): the earlier tip's subject
    # record stands; r2's rebase changed its hunk's context (main changed line 4, r2 line 2 of vdocs/q.md): its record does NOT
    $r1 = New-Dummy 'r1' 82 @{ 'vdocs\r.md' = "r`n" }
    $r2 = New-Dummy 'r2' 83 @{ 'vdocs\q.md' = "1`n2 by r2`n3`n4`n5`n" }
    $n1 = NetsIn $r1 '-Verify'; $n2 = NetsIn $r2 '-Verify'
    $r1old = "$(G $r1 rev-parse HEAD)".Trim()
    W (Join-Path $main 'vdocs\q.md') "1`n2`n3`n4 by main`n5`n"; $null = G $main add vdocs/q.md; $null = G $main commit -q -m 'main changes line 4'
    $s1 = LaneCmd 'sync r1'; $s2 = LaneCmd 'sync r2'
    $r1new = "$(G $r1 rev-parse HEAD)".Trim()
    Check 'r1 and r2 recorded their subject runs, then synced cleanly onto the new main (their markers carried: no build input)' ($n1.Text -match 'RECORD: the subject nets passed' -and $n2.Text -match 'RECORD: the subject nets passed' -and $s1.Exit -eq 0 -and $s2.Exit -eq 0 -and $s1.Text -match 'marker is kept' -and $s2.Text -match 'marker is kept' -and $r1old -ne $r1new) ($s1.Text.Trim() + ' || ' + $s2.Text.Trim())
    $r = LaneCmd 'merge r1 -WhatIf'
    Check 'merge after a pure rebase: the earlier tip''s subject record stands, named (no rerun)' ($r.Exit -eq 0 -and $r.Text -match "subject nets: unitnet - every one passed \(.*on the earlier tip $($r1old.Substring(0, 8)) \(this tip is it rebased onto main: range-diff equal\)" -and $r.Text -match 'WhatIf: nothing merged') $r.Text.Trim()
    $r = LaneCmd 'merge r2 -WhatIf'
    Check 'merge after a rebase that changed a hunk: the earlier record is NOT reused, REFUSED (unitnet)' ($r.Exit -eq 1 -and $r.Text -match "lane r2's diff reaches 1 subject net\(s\) no recorded run passed .*: unitnet") $r.Text.Trim()
    $r = LaneCmd "train r1 -WhatIf $gateArgs0"
    Check 'a train without -Wide: r1''s subject nets stand (its earlier tip), verify on the train, no bench build and no nets, PASSED (WhatIf)' ($r.Exit -eq 0 -and $r.Text -match 'lane r1: subject nets unitnet passed' -and $r.Text -match 'verify \(no wide set' -and $r.Text -match 'WhatIf: the train \(verify\) PASSED' -and $r.Text -notmatch '\]\s+wide set: ' -and $r.Text -notmatch 'the wide set PASSED') $r.Text.Trim()
    $trains0 = @(Get-ChildItem (Join-Path $main 'research\experience\trains') -Recurse -Filter 'train.log' -ErrorAction SilentlyContinue).Count
    $ledger0 = @(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv') -ErrorAction SilentlyContinue).Count
    # (1) refusals
    $r = LaneCmd "train d5 $gateArgs"
    Check 'an unverified lane: REFUSED before anything is made' ($r.Exit -eq 1 -and $r.Text -match 'REFUSED: lane d5''s tip .* has no verification marker' -and -not @(Get-ChildItem $envd -Directory -Filter 'FLvibed-lane-train-*').Count) $r.Text.Trim()
    $r = LaneCmd "train d1,d2,d3,d4,d5 $gateArgs"
    Check 'five lanes: REFUSED (at most 4 a train)' ($r.Exit -eq 1 -and $r.Text -match 'at most 4 lanes') $r.Text.Trim()
    $r = LaneCmd "train d1,d1 $gateArgs"
    Check 'a lane named twice: REFUSED' ($r.Exit -eq 1 -and $r.Text -match 'named twice') $r.Text.Trim()
    # (2) d1 + d2, d2 plants the failure
    $d1tip = "$(G $d1 rev-parse HEAD)".Trim(); $d2tip = "$(G $d2 rev-parse HEAD)".Trim()
    $r = LaneCmd "train d1,d2 $gateArgs"
    $t = $r.Text
    Check 'train d1 + d2: the wide run fails (in the run and again alone), the bisect names d2 (with d1 alone it passes)' ($t -match 'the train FAILED: failed \(in the run and again alone\): tests\\game\.ps1 -Instance \{I\}' -and $t -match 'bisect: tests\\game\.ps1 -Instance \{I\} with d1: passes' -and $t -match 'NAMED: lane d2 brings the failure of tests\\game\.ps1') $t.Trim()
    Check 'then d1 trains again alone, passes and merges: exit 0' ($r.Exit -eq 0 -and $t -match 'training the rest again from the start: d1' -and $t -match 'MERGED: main fast-forwarded' -and $t -match 'TRAIN PASSED: d1') "exit $($r.Exit)"
    $log = @(G $main log --format=%s main)
    Check 'main holds d1''s commit and not d2''s; planted.txt is not in main' (($log -contains 'lane d1') -and -not ($log -contains 'lane d2') -and -not (Test-Path (Join-Path $main 'planted.txt')) -and (Get-Content (Join-Path $main 'docs\a.md') -Raw) -match 'by d1') ($log -join ' | ')
    $null = G $main merge-base --is-ancestor lane/d1 main; $anc = $gc -eq 0
    Check 'lane d1''s branch is merged (an ancestor of main: lane.ps1 remove d1 works as after a merge)' $anc
    Check 'lane d2 is untouched (its tip as verified)' ("$(G $d2 rev-parse HEAD)".Trim() -eq $d2tip)
    $ledger = Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv') -Raw
    Check 'the ledger: d2 "train failed", d1 "merged (train ...)", the train "train removed"' ($ledger -match "d2\t$d2tip\ttrain failed \(train-" -and $ledger -match "d1\t[0-9a-f]{40}\tmerged \(train train-" -and $ledger -match "train-[0-9-]+\t[0-9a-f]{40}\ttrain removed") $ledger
    Check 'the pool instances are byte for byte as before the train (three lent runs)' (((TreeSig '91') + (TreeSig '92')) -ceq $sig)
    Check 'the train worktree is removed, its log kept in research\experience\trains\' ((-not @(Get-ChildItem $envd -Directory -Filter 'FLvibed-lane-train-*').Count) -and @(Get-ChildItem (Join-Path $main 'research\experience\trains') -Recurse -Filter 'train.log').Count -eq $trains0 + 1) "train logs $trains0 -> $(@(Get-ChildItem (Join-Path $main 'research\experience\trains') -Recurse -Filter 'train.log').Count); worktrees left $(@(Get-ChildItem $envd -Directory -Filter 'FLvibed-lane-train-*').Count)"
    $reg = Get-Content (Join-Path $envd '.flvibed\lanes.json') -Raw | ConvertFrom-Json
    Check 'the registry holds no train entry' (-not @($reg.lanes | Where-Object { $_.train }).Count)
    # (3) d3 conflicts with main now (d1 changed the same line)
    $mainA = "$(G $main rev-parse main)".Trim()
    $r = LaneCmd "train d3 $gateArgs"
    Check 'a lane whose commits conflict: DROPPED, named with the file; nothing merged, exit 1' ($r.Exit -eq 1 -and $r.Text -match 'DROPPED d3: .*conflicts in docs/a\.md' -and $r.Text -match 'TRAIN FAILED: no lane left' -and "$(G $main rev-parse main)".Trim() -eq $mainA) $r.Text.Trim()
    # (4) -WhatIf; d4's game net leaves a helper running from the train worktree for 12 s: the removal waits for it, nothing killed
    $d4tip = "$(G $d4 rev-parse HEAD)".Trim()
    $ledgerA = @(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count
    $r = LaneCmd "train d4 -WhatIf $gateArgs"
    Check '-WhatIf: the train passes, main and the lane stay where they were' ($r.Exit -eq 0 -and $r.Text -match 'WhatIf: the wide set PASSED' -and "$(G $main rev-parse main)".Trim() -eq $mainA -and "$(G $d4 rev-parse HEAD)".Trim() -eq $d4tip) $r.Text.Trim()
    Check 'a helper running from the train worktree: the removal waited for it (bounded) and then removed the worktree' ($r.Text -match 'the train worktree train-[0-9-]+ removed \(after \d+ s for its helpers\)' -and -not @(Get-ChildItem $envd -Directory -Filter 'FLvibed-lane-train-*').Count) ($r.Text -split "`n" | Where-Object { $_ -match 'worktree' } | Select-Object -Last 2)
    Check '-WhatIf writes no ledger line (not even the train worktree''s removal)' (@(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count -eq $ledgerA) "lines $ledgerA -> $(@(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count)"
    # (5) a planted flake (P5): the net fails in the wide run, passes alone: a FLAKE, nobody named, the train passes and says so
    $r = LaneCmd "train d6 -WhatIf $gateArgs"
    Check 'a flake in the wide run: FLAKE (passed alone), nobody named, the train passes naming the flake' ($r.Exit -eq 0 -and $r.Text -match 'FLAKE at [0-9a-f]{8}: tests\\game\.ps1 -Instance \{I\} failed in the run and passed alone' -and $r.Text -cnotmatch 'NAMED: lane' -and $r.Text -match 'TRAIN PASSED: d6; with 1 FLAKE\(S\)') $r.Text.Trim()
    # (6) a failure already on main: the bisect reaches main itself, nobody is named
    W (Join-Path $main 'planted.txt') "main is broken`n"; $null = G $main add planted.txt; $null = G $main commit -q -m 'main plants the failure'
    $r = LaneCmd "train d7 -WhatIf $gateArgs"
    Check 'a failure already on main: the bisect tests main itself, ALREADY ON MAIN, nobody named, exit 1' ($r.Exit -eq 1 -and $r.Text -match 'bisect: tests\\game\.ps1 -Instance \{I\} with main [0-9a-f]{8} alone: fails' -and $r.Text -match 'ALREADY ON MAIN: tests\\game\.ps1' -and $r.Text -cnotmatch 'NAMED: lane' -and $r.Text -match 'already fails on main: nobody named') $r.Text.Trim()
    $ledgerB = Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv') -Raw
    Check 'the WhatIf trains of d4, d6 and d7 wrote no ledger line' (@(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count -eq $ledgerA -and $ledgerB -notmatch "\td[467]\t") "lines $ledgerA -> $(@(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count)"
    $held = @(G $main reflog --format=%H main | Where-Object { $_ -match '^[0-9a-f]{40}$' } | Where-Object { @(G $main log --format=%s $_) -contains 'lane d2' })
    Check 'main never held d2''s commit at any point (its reflog: its train failed)' (-not $held.Count) ($held -join ', ')
    # (7) a bisect step with no net's verdict leaves only ITS checks unresolved, the latest point first (a298f033; added by the second
    # verifier of 297_). Main repaired; e1 plants gamenet's failure, e2 is neutral, e3 makes gamenet2's run lose its pool instance (no
    # verdict), e4 plants gamenet2's failure and lifts e3's trigger. Bisect over main, e1, e1+e2, e1+e2+e3, all four: the step at e1 + e2
    # runs both (gamenet fails, gamenet2 passes); then gamenet2 at e1 + e2 + e3 (the latest point first): NO VERDICT, unresolved, nobody
    # named for it; gamenet goes on (e1: fails, main: passes) and names e1. A stop at the first step with no verdict would name nobody.
    $null = G $main rm -q planted.txt; $null = G $main commit -q -m 'main repaired'
    $null = New-Dummy 'e1' 71 @{ 'docs\g1.md' = "g1`n"; 'planted.txt' = "fails the game net`n" }
    $null = New-Dummy 'e2' 72 @{ 'docs\g2.md' = "g2`n" }
    $null = New-Dummy 'e3' 73 @{ 'a2\bad.txt' = "game2 loses its instance`n" }
    $null = New-Dummy 'e4' 74 @{ 'a2\fix.txt' = "game2 keeps its instance`n"; 'a2\fail.txt' = "game2 fails`n" }
    $ledgerC = @(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count
    $r = LaneCmd "train e1,e2,e3,e4 -WhatIf $gateArgs"
    $t = $r.Text
    $g2 = 'tests\\game2\.ps1 -Instance \{I\}'; $g1 = 'tests\\game\.ps1 -Instance \{I\}'
    $iNo = $t.IndexOf('bisect: tests\game2.ps1 -Instance {I} with e1 + e2 + e3: NO VERDICT'); $iE1 = $t.IndexOf('bisect: tests\game.ps1 -Instance {I} with e1: fails')
    Check 'a bisect step with no verdict: gamenet2 at e1 + e2 + e3 NO VERDICT, nobody named for it, main never run for it' ($t -match "the train FAILED: failed \(in the run and again alone\): .*$g2" -and $iNo -ge 0 -and $t -cnotmatch "NAMED: lane e[34]" -and $t -notmatch "bisect: $g2 with main" -and $t -match "$g2 could not be bisected") $t.Trim()
    Check 'the other check goes on after it (the latest point first): gamenet at e1 fails, at main passes, NAMED e1; exit 1' ($iE1 -gt $iNo -and $t -match "bisect: $g1 with main [0-9a-f]{8} alone: passes" -and $t -match "NAMED: lane e1 brings the failure of $g1" -and $t -match 'TRAIN FAILED: ' -and $r.Exit -eq 1) "exit $($r.Exit); at $iNo / $iE1"
    Check 'that WhatIf train wrote no ledger line' (@(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count -eq $ledgerC)
    # (8) a flake INSIDE a bisect step (the second verifier of 297_): f1 brings a real failure of gamenet2 that shows only sometimes (its
    # first 3 runs fail), f2 is neutral. The train tip: fails in the run and again alone (runs 1, 2); the bisect step at f1: fails, passes
    # alone (runs 3, 4) = a FLAKE there. Counted as "passes" it named f2; now that check stays unresolved and nobody is named.
    $null = New-Dummy 'f1' 75 @{ 'a2\intermittent.txt' = "c8 3`n" }
    $null = New-Dummy 'f2' 76 @{ 'docs\h.md' = "h`n" }
    $ledgerD = @(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count
    $r = LaneCmd "train f1,f2 -WhatIf $gateArgs"
    $t = $r.Text
    Check 'a flake inside a bisect step: gamenet2 at f1 FLAKE, unresolved, nobody named (not f2), exit 1' ($t -match "the train FAILED: failed \(in the run and again alone\): .*$g2" -and $t -match "bisect: $g2 with f1: FLAKE" -and $t -cnotmatch 'NAMED: lane' -and $t -match "$g2 could not be bisected" -and $r.Exit -eq 1) $t.Trim()
    Check 'that WhatIf train wrote no ledger line' (@(Get-Content (Join-Path $envd '.flvibed\lane_ledger.tsv')).Count -eq $ledgerD)
    # (9) a flake beside a real failure in one bisect step (the verifier of 297_ FIX advisories): h1 brings gamenet2's intermittent failure
    # (3 failing runs), h2 neutral, h3 gamenet's real failure. The step at h1 runs both: gamenet2 flakes there (unresolved), gamenet passes
    # at h1 and at h1 + h2 and is NAMED to h3 alone (before the fix: h3 named for both)
    $null = New-Dummy 'h1' 77 @{ 'a2\intermittent.txt' = "c9 3`n" }
    $null = New-Dummy 'h2' 78 @{ 'docs\i.md' = "i`n" }
    $null = New-Dummy 'h3' 79 @{ 'docs\j.md' = "j`n"; 'planted.txt' = "fails the game net`n" }
    $r = LaneCmd "train h1,h2,h3 -WhatIf -NoRetrain $gateArgs"
    $t = $r.Text
    Check 'a flake beside a real failure: gamenet2 at h1 FLAKE (unresolved); gamenet passes at h1 and h1 + h2, NAMED h3 for gamenet only; exit 1' ($t -match "bisect: $g2 with h1: FLAKE" -and $t -match "$g2 could not be bisected" -and $t -match "bisect: $g1 with h1 \+ h2: passes" -and $t -match "NAMED: lane h3 brings the failure of $g1 \(" -and $t -cnotmatch 'NAMED: lane h[12]' -and $r.Exit -eq 1) $t.Trim()
    # (10) main moves during the train (22 Nov 2026: a HANDOFF.txt commit failed train-11211854). m1's wide run commits notes/handoff.md
    # to main (the map: notes/* reaches no net): the train rebases onto the new main, keeps its verdict and merges; main holds both. m2's
    # commits docs/k.md (it reaches unitnet and gamenet): "main moved during the train", not merged, as before
    $null = New-Dummy 'm1' 80 @{ 'docs\m1.md' = "m1`n"; 'mm\a.txt' = "c10a notes/handoff.md`n" }
    $null = New-Dummy 'm2' 81 @{ 'docs\m2.md' = "m2`n"; 'mm\b.txt' = "c10b docs/k.md`n" }
    $r = LaneCmd "train m1 $gateArgs"
    $t = $r.Text; $log = @(G $main log --format=%s main); $mtip = "$(G $main rev-parse main)".Trim()
    $null = G $main merge-base --is-ancestor lane/m1 main; $anc = $gc -eq 0
    Check 'main moved during the train by a commit that reaches no net: rebased onto it, the verdict kept, MERGED; main holds both commits; exit 0' ($r.Exit -eq 0 -and $t -match 'main moved during the train \([0-9a-f]{8} -> [0-9a-f]{8}\): its new commit\(s\) reach no net \(1 path\(s\)\): the train rebased onto it' -and $t -match 'MERGED: main fast-forwarded' -and ($log -contains 'lane m1') -and ($log -contains 'main moves: notes/handoff.md') -and $anc -and (Test-Path (Join-Path $main 'notes\handoff.md'))) "exit $($r.Exit); $($log -join ' | '); $($t.Trim())"
    $before = "$(G $main rev-parse main)".Trim()
    $r = LaneCmd "train m2 -WhatIf $gateArgs"
    $t = $r.Text; $after = "$(G $main rev-parse main)".Trim()
    Check 'main moved by a commit that reaches nets (docs/k.md: gamenet, unitnet): "main moved during the train", the reach named, not merged, exit 1' ($r.Exit -eq 1 -and $t -match 'main moved during the train \([0-9a-f]{8} -> [0-9a-f]{8}; its new commit\(s\) reach gamenet, unitnet\): not merged' -and $t -notmatch 'the train rebased onto it' -and @(G $main log --format=%s main) -notcontains 'lane m2') $t.Trim()
    # (11) merge's own rebase when main moved only in files the lane does not touch (the owner, 27 Nov 2026: Invoke-DisjointRebase).
    # j1 (vdocs/j1.md: documents only, its verify all skipped; its subject run unitnet recorded) merges after main moved in notes/:
    # rebased by merge, its marker carried (carried_from), its earlier tip's record standing, main fast-forwarded. Refused, the old
    # refusal with why, nothing rebased: j2 (main changed the same file), j3 (no verify marker), j4 (main renamed the file j4 edits)
    W (Join-Path $main 'notes\ren.md') "r`n"; W (Join-Path $main 'vdocs\shared.md') "1`n2`n3`n4`n5`n"
    $null = G $main add -A; $null = G $main commit -q -m 'two files the lanes of case 11 edit'
    $j1 = New-Dummy 'j1' 84 @{ 'vdocs\j1.md' = "j1`n" }
    $j2 = New-Dummy 'j2' 85 @{ 'vdocs\shared.md' = "1 by j2`n2`n3`n4`n5`n" }
    # (j3's file a build input: a lane of documents only would take a carried marker, Find-CarriedMarker, and merge rightly)
    $j3 = New-Dummy 'j3' 86 @{ 'notes\j3.txt' = "j3`n" } -NoVerify
    $j4 = New-Dummy 'j4' 87 @{ 'notes\ren.md' = "r by j4`n" }
    $nj = NetsIn $j1 '-Verify'
    $j1old = "$(G $j1 rev-parse HEAD)".Trim(); $j2old = "$(G $j2 rev-parse HEAD)".Trim()
    $mj = Get-Content -LiteralPath (Join-Path $j1 ".lane\verified\$j1old.json") -Raw | ConvertFrom-Json
    Check 'j1''s verify (documents only): every check recorded as skipped, exit 0, ok' ($mj.ok -and @($mj.checks | Where-Object { $_.skipped -and $_.exit -eq 0 }).Count -ge 5 -and $nj.Text -match 'RECORD: the subject nets passed') ($mj | ConvertTo-Json -Depth 4 -Compress)
    W (Join-Path $main 'notes\other.md') "o`n"; W (Join-Path $main 'vdocs\shared.md') "1`n2`n3`n4 by main`n5`n"; $null = G $main mv notes/ren.md notes/ren2.md
    $null = G $main add -A; $null = G $main commit -q -m 'main moves: notes/other.md, vdocs/shared.md, notes/ren.md renamed'
    $r = LaneCmd 'merge j1 -WhatIf'
    Check 'merge -WhatIf of j1 (main moved in other files only): says it would rebase and carry the marker; nothing rebased' ($r.Exit -eq 0 -and $r.Text -match 'merge would rebase the lane onto main [0-9a-f]{8} and carry its marker' -and "$(G $j1 rev-parse HEAD)".Trim() -eq $j1old) $r.Text.Trim()
    $r = LaneCmd 'merge j1'
    $j1new = "$(G $j1 rev-parse HEAD)".Trim(); $mtip = "$(G $main rev-parse main)".Trim()
    $mn = try { Get-Content -LiteralPath (Join-Path $j1 ".lane\verified\$j1new.json") -Raw | ConvertFrom-Json } catch { $null }
    Check 'merge j1: rebased by merge, the marker carried, the earlier tip''s subject record standing, main fast-forwarded to the new tip' ($r.Exit -eq 0 -and $r.Text -match "the lane is rebased onto main \($($j1old.Substring(0, 8)) -> $($j1new.Substring(0, 8))\) and its marker carried" -and $r.Text -match "on the earlier tip $($j1old.Substring(0, 8))" -and $j1new -ne $j1old -and $mtip -eq $j1new -and $mn -and $mn.carried_from -eq $j1old -and $mn.commit -eq $j1new -and (Test-Path (Join-Path $main 'vdocs\j1.md'))) "exit $($r.Exit); $($r.Text.Trim())"
    $r = LaneCmd 'merge j2 -WhatIf'
    Check 'merge j2 (main changed vdocs/shared.md too): REFUSED, the shared file named, nothing rebased' ($r.Exit -eq 1 -and $r.Text -match 'not rebased on main''s tip [0-9a-f]{8} \(main changed 1 file\(s\) the lane changes too: vdocs/shared\.md\)' -and "$(G $j2 rev-parse HEAD)".Trim() -eq $j2old) $r.Text.Trim()
    $j3old = "$(G $j3 rev-parse HEAD)".Trim()
    $r = LaneCmd 'merge j3'
    Check 'merge j3 (a build input, no verify marker): REFUSED, nothing rebased' ($r.Exit -eq 1 -and $r.Text -match 'no verify marker for the lane''s tip' -and "$(G $j3 rev-parse HEAD)".Trim() -eq $j3old) $r.Text.Trim()
    $r = LaneCmd 'merge j4'
    Check 'merge j4 (main renamed the file j4 edits: both paths count): REFUSED, notes/ren.md named' ($r.Exit -eq 1 -and $r.Text -match 'the lane changes too: notes/ren\.md') $r.Text.Trim()
} catch { Write-Host "  FAIL  the selftest stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"; $fails++ }
finally {
    Start-Sleep -Milliseconds 300
    # (every junction inside points into this environment; .NET removes a junction as a link, never through it)
    Get-ChildItem -LiteralPath $envd -Recurse -Force -File -Attributes !ReparsePoint -ErrorAction SilentlyContinue | Where-Object { $_.IsReadOnly } | ForEach-Object { $_.IsReadOnly = $false }
    try { [IO.Directory]::Delete($envd, $true) } catch { Write-Host "  (temp folder $envd not removed: $($_.Exception.Message))" }
}
if ($fails) { Write-Host "train_selftest: $fails FAILED"; exit 1 }
Write-Host 'train_selftest: PASS'
exit 0
