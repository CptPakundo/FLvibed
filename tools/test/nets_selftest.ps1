# Self-test of tools\test\nets.ps1 without a game (14 Nov 2026): a temporary "lane" holds tiny scripts, a temporary slot folder stands in for the shared one.
# Cases: (1) a net that passes, one that exits 3 and one that is missing: the log names each and the exit is 1; (2) all pass: exit 0, the slot is freed;
# (3) one slot only: a second run waits ("waiting for a game slot"), takes the slot after the first ends, and both exit 0;
# (5b) the preflight (audit 292_ P1): each refusal stops before any slot or net, under 30 s, its fix named.
# Usage (PowerShell tool): tools\test\nets_selftest.ps1     exit 0 = PASS, 1 = FAIL.
$ErrorActionPreference = 'Stop'
Remove-Item Env:FLVIBED_STATE_DIR -ErrorAction SilentlyContinue   # (the throw-away environments' own .flvibed\, never the real local state)
# The no-games mode's test switch (tools\test\nogames.ps1): a flag path that does not exist, so the stand-in game nets below ({I},
# -Instance: tiny scripts, no game) run while the maintainer's flag stands; a real start under this switch ends at its own check
$env:FLVIBED_NOGAMES_TEST = Join-Path ([IO.Path]::GetTempPath()) "nets_selftest_no_flag_$PID.absent"
$nets = Join-Path $PSScriptRoot 'nets.ps1'
$pwshExe = (Get-Process -Id $PID).Path
$base = Join-Path ([IO.Path]::GetTempPath()) ("nets_selftest_" + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$lane = Join-Path $base 'lane'; $slots = Join-Path $base 'slots'
$null = [IO.Directory]::CreateDirectory((Join-Path $lane 'tests')); $null = [IO.Directory]::CreateDirectory($slots)
# the runs' own map (outside the lane, so the reach plans below still read the real one): the preflight refuses a script with no Builds line
$fakeMap = Join-Path $base 'fake_reach.psd1'
[IO.File]::WriteAllText($fakeMap, "@{ Nets = @{}; Groups = @(); Aliases = @{}; Rules = @(); Builds = @{ 'tests\ok.ps1' = 'none'; 'tests\bad.ps1' = 'none'; 'tests\slow.ps1' = 'none'; 'tests\absent.ps1' = 'none'; 'tests\g.ps1' = 'none'; 'tests\flaky.ps1' = 'none' } }")
$flakes = Join-Path $base 'flakes.tsv'
$fails = 0
function Check([string]$what, [bool]$ok, [string]$seen = '') { Write-Host ("  {0}  {1}{2}" -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what, $(if ($seen) { "   [$seen]" })); if (-not $ok) { $script:fails++ } }
function Put([string]$name, [string]$body) { [IO.File]::WriteAllText((Join-Path $lane "tests\$name"), $body) }
function Start-Nets([string]$run, [string]$log, [int]$max = 1, [string[]]$more = @()) {
    $q = Start-Process -FilePath $pwshExe -WindowStyle Hidden -PassThru -RedirectStandardOutput "$log.stdout" -ArgumentList (@('-NoProfile', '-NonInteractive', '-File', "`"$nets`"",
        '-Lane', "`"$lane`"", '-Run', "`"$run`"", '-Out', "`"$log`"", '-SlotDir', "`"$slots`"", '-MaxGames', "$max", '-PollSec', '1', '-NoLooseCheck', '-ReachFile', "`"$fakeMap`"", '-FlakeLog', "`"$flakes`"") + $more)
    $null = $q.Handle; $q
}
function Log-Of([string]$log) { if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Raw } else { '' } }
try {
    Put 'ok.ps1' "'fine'; exit 0"
    Put 'bad.ps1' "'a failure line'; exit 3"
    Put 'slow.ps1' "param([string]`$Until = ''); Start-Sleep 6; if (`$Until) { `$t0 = Get-Date; while (-not (Test-Path `$Until) -and ((Get-Date) - `$t0).TotalSeconds -lt 120) { Start-Sleep -Milliseconds 200 } }; 'slow done'; exit 0"
    # (the preflight refuses a lane that is not a git checkout or holds uncommitted net files: the temporary lane is one, its scripts committed)
    $tGit = @('-c', 'core.hooksPath=', '-c', 'user.name=t', '-c', ('user.email=t' + [char]64 + 'selftest.invalid'), '-c', 'core.autocrlf=false')   # (no literal address: the pre-commit hook)
    function Commit-In([string]$dir, [string]$msg) { & git -C $dir @tGit add -A 2>$null; & git -C $dir @tGit commit -q -m $msg 2>$null }
    & git -C $lane @tGit init -q -b main 2>$null; Commit-In $lane 'nets'
    Write-Host 'nets.ps1:'
    # 1. pass, fail, missing
    $l1 = Join-Path $base 'one.log'
    $p = Start-Nets 'tests\ok.ps1 ;; tests\bad.ps1 ;; tests\absent.ps1' $l1
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Check 'run 1 ends' $false }
    $t = Log-Of $l1
    Check 'a net that exits 3 makes the run exit 1' ($p.ExitCode -eq 1) "exit $($p.ExitCode)"
    Check 'the log has the passing net with exit=0' ($t -match 'END\s+tests\\ok\.ps1\s+exit=0')
    Check 'the log has the failing net with exit=3 and its last line' ($t -match 'END\s+tests\\bad\.ps1\s+exit=3' -and $t -match 'a failure line')
    Check 'a missing script is named' ($t -match 'MISSING .*absent\.ps1')
    Check 'the summary counts 2 ran, 2 bad' ($t -match 'NETS DONE: 2 ran, 2 with a non-zero exit or missing')
    # 2. all pass, slot freed
    $l2 = Join-Path $base 'two.log'
    $p = Start-Nets 'tests\ok.ps1 ;; tests\ok.ps1' $l2
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Check 'run 2 ends' $false }
    Check 'all nets pass: exit 0' ($p.ExitCode -eq 0 -and (Log-Of $l2) -match 'NETS DONE: 2 ran, 0 with') "exit $($p.ExitCode)"
    $free = try { $h = [IO.File]::Open((Join-Path $slots 'slot1.lock'), 'Open', 'ReadWrite', 'Read'); $h.Close(); $true } catch { $false }
    Check 'the slot is freed when the run ends' $free
    # 3. one slot: the second run waits for the first
    $l3a = Join-Path $base 'three_a.log'; $l3b = Join-Path $base 'three_b.log'
    # (the first run holds its slot until the second says it waits, not for a fixed 6 s: under load a run's start takes 30 s, 3 Dec 2026)
    $rel3 = Join-Path $base 'release_three.flag'
    $a = Start-Nets "tests\slow.ps1 -Until $rel3" $l3a
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ((Log-Of $l3a) -notmatch 'START' -and $sw.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 300 }
    $b = Start-Nets 'tests\ok.ps1' $l3b
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ((Log-Of $l3b) -notmatch 'waiting for a game slot' -and $sw.Elapsed.TotalSeconds -lt 120) { Start-Sleep -Milliseconds 300 }
    [IO.File]::WriteAllText($rel3, 'go')
    foreach ($q in $a, $b) { if (-not $q.WaitForExit(120000)) { Stop-Process -Id $q.Id -Force; Check "run 3 ends" $false } }
    $ta = Log-Of $l3a; $tb = Log-Of $l3b
    Check 'both runs exit 0' ($a.ExitCode -eq 0 -and $b.ExitCode -eq 0) "exits $($a.ExitCode), $($b.ExitCode)"
    Check 'the second run said it was waiting for a game slot' ($tb -match 'waiting for a game slot \(1 slots held')
    Check 'the second run took the slot only after waiting' ($tb -match 'slot taken after [1-9]\d* s')
    Check 'the first run took its slot at once' ($ta -match 'slot taken after 0 s')
    Check 'the second run started its net after the first ended' ($tb -match 'START tests\\ok\.ps1')
    # 3b. the alone retry (unit P5, audit 292_ / 297_): a net that fails in the run runs once more alone; passed alone = a FLAKE (never a
    # pass: named, counted, in the flake log), a second flake of the same command within 7 days = FLAKY AGAIN (exit 1); failed again = FAILED
    Write-Host 'nets.ps1 alone retry:'
    Check 'run 1''s real failure ran again alone and failed again: FAILED NET, the missing script too' ((Log-Of $l1) -match 'RETRY ALONE: tests\\bad\.ps1 failed again' -and (Log-Of $l1) -match 'FAILED NET: tests\\bad\.ps1' -and (Log-Of $l1) -match 'FAILED NET: tests\\absent\.ps1' -and (Log-Of $l1) -match 'alone retries: 2 failed again, 0 passed alone') ((Log-Of $l1) -split "`n" | Where-Object { $_ -match 'RETRY|NETS DONE' } | Select-Object -First 4)
    Put 'flaky.ps1' "param([string]`$Tag); `$m = Join-Path '$base' (`"flaky_`$Tag.txt`"); if (-not (Test-Path `$m)) { Set-Content `$m once; 'flaking once'; exit 6 }; 'fine now'; exit 0"
    Commit-In $lane 'flaky'
    $lf1 = Join-Path $base 'flake1.log'; $p = Start-Nets 'tests\flaky.ps1 -Tag a' $lf1
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Check 'flake run ends' $false }
    $t = Log-Of $lf1
    Check 'a net that fails once and passes alone: FLAKE NET, named and counted, exit 0, no FAILED NET' ($p.ExitCode -eq 0 -and $t -match 'END\s+tests\\flaky\.ps1 -Tag a\s+exit=6' -and $t -match 'RETRY ALONE: tests\\flaky\.ps1 -Tag a passed alone: a FLAKE' -and $t -match 'FLAKE NET: tests\\flaky\.ps1 -Tag a' -and $t -match '1 passed alone \(FLAKE\)' -and $t -notmatch 'FAILED NET') "exit $($p.ExitCode)"
    Check 'the flake is in the flake log (time, lane, commit, command, the retry''s log)' ((Test-Path $flakes) -and (Get-Content $flakes -Raw) -match "\ttests\\flaky\.ps1 -Tag a\t") (Get-Content $flakes -Raw -ErrorAction SilentlyContinue)
    Check 'the retry ran alone, in its own run after the run''s own slot was given back; a net with no game takes no slot there' ((Log-Of $lf1) -match 'RETRY ALONE: tests\\flaky\.ps1 -Tag a \(it failed in the run; once more with no other game of this run up, no game: no slot' -and (Log-Of ($lf1 -replace '\.log$', '_retry1.log')) -match 'game-free: no game slot taken' -and (Log-Of ($lf1 -replace '\.log$', '_retry1.log')) -match 'END\s+tests\\flaky\.ps1 -Tag a\s+exit=0')
    # a game net's retry waits for a machine with no other game (the selftest's slot folder: one slot held = "another game"), within the
    # retry phase's one budget (-AloneWaitSec), then takes a slot as any run
    Put 'flakyg.ps1' "param([string]`$Instance); `$m = Join-Path '$base' 'flakyg.txt'; if (-not (Test-Path `$m)) { Set-Content `$m once; exit 6 }; exit 0"
    Commit-In $lane 'flakyg'
    [IO.File]::WriteAllText($fakeMap, ([IO.File]::ReadAllText($fakeMap) -replace "'tests\\flaky\.ps1' = 'none'", "'tests\flaky.ps1' = 'none'; 'tests\flakyg.ps1' = 'none'"))
    $held4 = [IO.File]::Open((Join-Path $slots 'slot3.lock'), 'OpenOrCreate', 'ReadWrite', 'Read')   # (another run's game, all along)
    try {
        $lf4 = Join-Path $base 'flake4.log'; $p = Start-Nets 'tests\flakyg.ps1 -Instance 9' $lf4 3 @('-AloneWaitSec', '6')
        if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force }
    } finally { $held4.Close() }
    $r4 = Log-Of ($lf4 -replace '\.log$', '_retry1.log')
    Check 'a game net''s retry waited for the other game (a held slot) until its budget ran out, then ran: FLAKE' ($p.ExitCode -eq 0 -and (Log-Of $lf4) -match 'after up to 6 s waiting for a machine with no other game' -and $r4 -match 'waiting for a game slot \(1 slots held' -and $r4 -match 'slot taken after [1-9]' -and (Log-Of $lf4) -match 'FLAKE NET: tests\\flakyg\.ps1 -Instance 9') "exit $($p.ExitCode); $(($r4 -split "`n" | Where-Object { $_ -match 'waiting|slot taken' }) -join ' / ')"
    [IO.File]::Delete((Join-Path $base 'flaky_a.txt'))
    $lf2 = Join-Path $base 'flake2.log'; $p = Start-Nets 'tests\flaky.ps1 -Tag a' $lf2
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Check 'flake run 2 ends' $false }
    $t = Log-Of $lf2
    Check 'the same command flakes again within 7 days: FLAKY AGAIN, a fail to investigate (exit 1), still no FAILED NET (it passed alone)' ($p.ExitCode -eq 1 -and $t -match 'FLAKY AGAIN: tests\\flaky\.ps1 -Tag a' -and $t -notmatch 'FAILED NET') "exit $($p.ExitCode)"
    $lf3 = Join-Path $base 'flake3.log'; $p = Start-Nets 'tests\flaky.ps1 -Tag b' $lf3 1 @('-NoRetry')
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force }
    Check '-NoRetry: no retry, the first failure stands' ($p.ExitCode -eq 1 -and (Log-Of $lf3) -match 'FAILED NET: tests\\flaky\.ps1 -Tag b' -and (Log-Of $lf3) -notmatch 'RETRY ALONE') "exit $($p.ExitCode)"
    # 4. nets by reach (-Changed -Files -Plan: no game, no git) against the real map nets_reach.psd1
    Write-Host 'nets.ps1 -Changed:'
    function PlanOf([string[]]$files, [int[]]$ids = @(9, 11, 12)) {
        $fl = "'" + ($files -join ',') + "'"; $il = $ids -join ','
        (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Changed -Plan -NoLooseCheck -Files $fl -Instances '$il' -Out '$base\plan.log'" *>&1 | Out-String)
    }
    $t = PlanOf @('modules/hud/src/hud2_frame.cpp', 'modules\hud\src\hud2_layout.h')
    Check 'flight layout only = unit tests (plain, ASan, UBSan) + /analyze + bench_level1, one group, no game net' ($t -match 'BY REACH: analyze, bench_level1, unit_asan, unit_tests, unit_ubsan' -and $t -match 'GROUP 1 \(instance 9\): tools\\build\\buildlock\.ps1 test ;; tools\\build\\buildlock\.ps1 testasan ;; tools\\build\\buildlock\.ps1 testubsan ;; tools\\build\\analyze_check\.ps1 ;; tests\\game\\bench_level1\.ps1' -and $t -notmatch 'GROUP 2' -and $t -notmatch '-Instance') $t.Trim()
    $t = PlanOf @('modules/hud/src/hud2_frame.cpp') @()
    Check '-Changed -Plan with no instance plans (no "null array" stop; the game-free nets as the slot-free group)' ($t -match 'BY REACH' -and $t -match 'GROUP 1 \(game-free: no slot, starts at once\):' -and $t -notmatch 'Cannot index') $t.Trim()
    # the game-free nets side by side (22 Nov 2026, audit 333_ W1): -GameFreeWidth n deals them round into n slot-free groups in the
    # map's order; 1 = one group in a row (as before); 0 = by the machine, named in the log
    function FreePlan([int]$w) { (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Changed -Plan -NoLooseCheck -Files 'modules/hud/src/hud2_frame.cpp' -GameFreeWidth $w -Out '$base\plan.log'" *>&1 | Out-String) }
    $t = FreePlan 4
    Check '-GameFreeWidth 4: four slot-free groups, unit_asan alone, bench_level1 after the unit tests' ($t -match 'GROUP 1 \(game-free: no slot, starts at once\): tools\\build\\buildlock\.ps1 test ;; tests\\game\\bench_level1\.ps1 -NoBuild' -and $t -match 'GROUP 2 \(game-free: no slot, starts at once\): tools\\build\\buildlock\.ps1 testasan\s' -and $t -match 'GROUP 3 \(game-free: no slot, starts at once\): tools\\build\\buildlock\.ps1 testubsan\s' -and $t -match 'GROUP 4 \(game-free: no slot, starts at once\): tools\\build\\analyze_check\.ps1\s' -and $t -notmatch 'GROUP 5') $t.Trim()
    $t = FreePlan 1
    Check '-GameFreeWidth 1: one group, the five in a row (as before)' ($t -match 'GROUP 1 \(game-free: no slot, starts at once\): tools\\build\\buildlock\.ps1 test ;; tools\\build\\buildlock\.ps1 testasan ;; tools\\build\\buildlock\.ps1 testubsan ;; tools\\build\\analyze_check\.ps1 ;; tests\\game\\bench_level1\.ps1' -and $t -notmatch 'GROUP 2') $t.Trim()
    $t = FreePlan 9
    Check '-GameFreeWidth above the nets: one group per net, no empty group' ($t -match 'GROUP 5 \(game-free' -and $t -notmatch 'GROUP 6') $t.Trim()
    $t = FreePlan 0
    Check '-GameFreeWidth 0: the width by the machine, named (cores, load, at most half the cores)' ($t -match 'game-free nets: up to \d+ side by side \(\d+ cores, load (\d+ %|unknown)' -and $t -match 'GROUP 1 \(game-free') $t.Trim()
    $t = (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Groups 'tests\ok.ps1 || tests\ok.ps1' -Plan -NoLooseCheck -ReachFile '$fakeMap' -Out '$base\gp.log'" *>&1 | Out-String)
    Check '-Groups "a || b" -Plan with no instance plans two groups' ($t -match 'GROUP 1:' -and $t -match 'GROUP 2:' -and $t -notmatch 'Cannot index') $t.Trim()
    $t = PlanOf @('docs/TESTING.md', 'tools/ai/README.md')
    Check 'documents only = nothing to run' ($t -match 'NOTHING TO RUN' -and $t -notmatch 'GROUP') $t.Trim()
    $t = PlanOf @('brand_new_folder/space.cpp')
    Check 'an unmapped path = the full gate in 3 groups on instances 9, 11, 12' ($t -match 'FULL GATE' -and $t -match 'GROUP 1 \(instance 9\):.*base_pages\.ps1.*-Instance 9 -Sizes 3840x2160' -and $t -match 'GROUP 2 \(instance 11\):.*-Instance 11 -Sizes 1280x800' -and $t -match 'GROUP 3 \(instance 12\):.*hud_modules\.ps1 -Instance 12.*state_fixes') $t.Trim()
    $t = PlanOf @('modules/hud/src/basepage.cpp', 'docs/TESTING.md')
    Check 'a docked-page file = the HUD 2 page nets (both base-page sizes among them) + hud_modules (its dealer row), not menu_pages or the classic page nets' ($t -notmatch 'ship_buy_pad|dealer_focus|state_fixes' -and $t -match 'GROUP 1.*nn_pages' -and $t -match 'Sizes 3840x2160' -and $t -match 'Sizes 1280x800' -and $t -match 'hud_modules' -and $t -notmatch 'classic_frames|menu_pages') $t.Trim()
    # the full gate's groups balanced by time (audit 290_ W1, 291_): every net exactly once, the base pages in groups 1 and 2 with nets beside them
    $map = Import-PowerShellDataFile (Join-Path $PSScriptRoot 'nets_reach.psd1')
    $inGroups = @($map.Groups | ForEach-Object { $_ })
    Check 'the groups hold every net exactly once' ((@($inGroups | Select-Object -Unique).Count -eq $inGroups.Count) -and (@($map.Nets.Keys | Where-Object { $_ -notin $inGroups }).Count -eq 0) -and $inGroups.Count -eq $map.Nets.Count) ($inGroups -join ',')
    Check 'the groups are balanced: base_4k with nn_pages + info_compare, base_hd with ship_buy_pad, the rest from the game-free nets' ((($map.Groups[0]) -join ',') -eq 'nn_pages,info_compare,base_4k' -and (($map.Groups[1]) -join ',') -eq 'ship_buy_pad,base_hd' -and $map.Groups[2][0] -eq 'unit_tests' -and $map.Groups.Count -eq 3) (($map.Groups | ForEach-Object { $_ -join ',' }) -join ' | ')
    $t = PlanOf @('modules/hud/src/hud2_frame.cpp', 'brand_new_folder/x.cpp')
    Check 'one unmapped path among mapped ones still means the full gate' ($t -match 'FULL GATE') $t.Trim()
    $t = PlanOf @('brand_new_folder/space.cpp') @(9)
    Check 'the full gate on one instance runs its groups in turn on it' ($t -match 'GROUP 1 \(instance 9\):.*Sizes 3840x2160 ;; .*Sizes 1280x800 ;; .*state_fixes' -and $t -notmatch 'GROUP 2') $t.Trim()
    # 4b. fail-open regressions (verifier 17 Nov 2026): data files nets read are never "documents"; a git failure never means "nothing to run"
    foreach ($f in 'tools/test/decision_baseline.txt', 'docs/data/legs_reference.tsv','docs/data/UI_SPEC.json', 'research/experience/base_pages/baseline.txt') {
        $t = PlanOf @($f)
        Check "a data file a net reads ($f) reaches a net, never nothing" ($t -match 'FULL GATE|BY REACH' -and $t -notmatch 'NOTHING TO RUN') $t.Trim()
    }
    # 4c. the complete map (21 Nov 2026): a core file is every net by name; a Not exception keeps its narrower rule
    $t = PlanOf @('core/game/space.cpp')
    Check 'a core file = every net by reach (base_4k, menu_pages and state_fixes among them)' ($t -match 'BY REACH:.*base_4k.*menu_pages.*state_fixes' -and $t -notmatch 'FULL GATE') $t.Trim()
    $t = PlanOf @('core/game/alefx.h')
    Check 'core/game/alefx.h keeps its flight-layout rule (Not on the core rule): no game net' ($t -match 'BY REACH: analyze, bench_level1, unit_asan, unit_tests, unit_ubsan' -and $t -notmatch 'GROUP 2') $t.Trim()
    $t = PlanOf @('modules/hud/src/navskin.cpp')
    Check 'the nav map = flight + pages, not menu_pages' ($t -match 'BY REACH:.*base_4k.*hud_modules.*nn_pages' -and $t -notmatch 'menu_pages') $t.Trim()
    # 4d. the review's under-reach items (audit 289_, 21 Nov 2026)
    $t = PlanOf @('modules/hud/src/skinkit.cpp')
    Check 'skinkit (the main menu and the load screen draw with it) = every net, menu_pages among them' ($t -match 'BY REACH:.*hud_modules.*menu_pages') $t.Trim()
    $t = PlanOf @('docs/data/SETTINGS.md')
    Check 'docs/data/SETTINGS.md (settings_test.cpp reads it) = the unit nets' ($t -match 'BY REACH: unit_asan, unit_tests, unit_ubsan') $t.Trim()
    $t = PlanOf @('tools/ai/README.md')
    Check 'the rest of tools/ai stays nothing to run' ($t -match 'NOTHING TO RUN') $t.Trim()
    foreach ($f in 'modules/hud/src/skinchip.cpp', 'modules/hud/src/chiplook.cpp', 'modules/hud/src/navmap_layout.h') {
        $t = PlanOf @($f)
        Check "$f (the nav map draws with it) = flight + pages" ($t -match 'BY REACH:.*base_4k.*bench_level1.*hud_modules.*nn_pages') $t.Trim()
    }
    foreach ($f in 'core/game/screens/brand_new_model.h', 'core/game/screens/brand_new_screen.cpp') {
        $t = PlanOf @($f)
        Check "a new screens file ($f) is unmapped = the full gate" ($t -match 'FULL GATE') $t.Trim()
    }
    $t = PlanOf @('core/game/screens/reticle_screen.cpp')
    Check 'the reticle facts reader = the flight nets' ($t -match 'BY REACH:.*bench_level1.*hud_modules.*nn_pages' -and $t -notmatch 'menu_pages|FULL GATE') $t.Trim()
    $t = PlanOf @('core/game/screens/market_model.h')
    Check 'a named page model = the page nets' ($t -match 'BY REACH:.*base_4k.*nn_pages' -and $t -notmatch 'menu_pages|FULL GATE') $t.Trim()
    # 4f. the HUD 2 page files reach only the nets that run HUD 2 (audit 290_ W2, 291_): not the three classic-HUD nets; a file the classic path reaches keeps them
    foreach ($f in 'modules/hud/src/pages/dealers/market_page.cpp', 'modules/hud/src/nnstrip.cpp', 'core/game/screens/market_model.h') {
        $t = PlanOf @($f)
        Check "a HUD 2 page file ($f) = the HUD 2 page nets, not ship_buy_pad / dealer_focus / state_fixes" ($t -match 'BY REACH:.*base_4k.*base_hd.*info_compare.*nn_pages.*pad_moves' -and $t -notmatch 'ship_buy_pad|dealer_focus|state_fixes|FULL GATE') $t.Trim()
    }
    foreach ($f in 'core/game/screens/offer_model.h', 'core/game/screens/market_screen.cpp', 'modules/hud/src/navskin.cpp') {
        $t = PlanOf @($f)
        Check "a file the classic HUD's pad layer can reach ($f) keeps the classic page nets" ($t -match 'BY REACH:.*dealer_focus.*ship_buy_pad.*state_fixes') $t.Trim()
    }
    # 4e. SaveNames through git (not -Files): a CLAUDE.md edit reaches every net only when its changed lines name a save
    $sv = Join-Path $base 'savenames'; $null = [IO.Directory]::CreateDirectory($sv)
    $svGit = @('-C', $sv, '-c', 'core.hooksPath=', '-c', 'user.name=t', '-c', ('user.email=t' + [char]64 + 'selftest.invalid'), '-c', 'core.autocrlf=false')   # (no literal address: the pre-commit hook)
    & git @svGit init -q -b main 2>$null; [IO.File]::WriteAllText((Join-Path $sv 'CLAUDE.md'), "map`nuse SaveC706 here`n")
    & git @svGit add CLAUDE.md 2>$null; & git @svGit commit -q -m base 2>$null
    function SvPlan([string]$text) {
        [IO.File]::WriteAllText((Join-Path $sv 'CLAUDE.md'), $text)
        (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$sv' -Changed -Plan -NoLooseCheck -Base main -Instances 9 -Out '$base\sv.log'" *>&1 | Out-String)
    }
    $t = SvPlan "map`nuse SaveC706 here`nplain words`n"
    Check 'SaveNames by git: an edit naming no save = nothing to run' ($t -match 'NOTHING TO RUN') $t.Trim()
    $t = SvPlan "map`nuse SaveC707 here`n"
    Check 'SaveNames by git: an edit changing a save name = every net' ($t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    $t = SvPlan "map`n"
    Check 'SaveNames by git: a removed save name = every net' ($t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    $chk = & $pwshExe -NoProfile -File (Join-Path $PSScriptRoot 'nets_reach_check.ps1'); $ec = $LASTEXITCODE
    Check 'nets_reach_check: every tracked file matches a rule' ($ec -eq 0) "exit $ec; $(@($chk) | Select-Object -Last 3)"
    $t = PlanOf @('CHANGELOG.md', 'docs/game/spawning.md', 'docs/design/bench.md', 'LICENSES/GPL-3.0.txt')
    Check 'exact doc locations stay "nothing to run"' ($t -match 'NOTHING TO RUN') $t.Trim()
    foreach ($f in 'docs/game/missions/M01a.md', 'docs/STATE.md', 'modules/hud/CLAUDE.md', 'CLAUDE.md') {
        $t = PlanOf @($f)
        Check "a doc deploy reads ($f) is not nothing to run" ($t -notmatch 'NOTHING TO RUN') $t.Trim()
    }
    $out = (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Changed -Plan -NoLooseCheck -Base no_such_ref -Out '$base\git.log'" *>&1 | Out-String); $ec = $LASTEXITCODE
    Check 'a bad -Base (git fails) exits non-zero and never says NOTHING TO RUN' ($ec -ne 0 -and $out -notmatch 'NOTHING TO RUN' -and $out -match 'STOP') "exit $ec; $($out.Trim())"
    # 5. three groups at once: one slot each, per-group logs, merged exit code
    Write-Host 'nets.ps1 -Groups:'
    Put 'g.ps1' "param([int]`$Id, [int]`$I, [int]`$Code = 0); `$f = Join-Path '$base' (`"g`$Id.txt`"); Set-Content `$f `"`$I `$([DateTime]::UtcNow.Ticks)`"; Start-Sleep 8; Add-Content `$f `"`$([DateTime]::UtcNow.Ticks)`"; exit `$Code"
    Commit-In $lane 'g'
    $l5 = Join-Path $base 'five.log'
    $p5 = Start-Process -FilePath $pwshExe -WindowStyle Hidden -PassThru -RedirectStandardOutput "$l5.stdout" -ArgumentList @('-NoProfile', '-NonInteractive', '-File', "`"$nets`"",
        '-Lane', "`"$lane`"", '-Run', '"x"', '-Groups', '"tests\g.ps1 -Id 1 -I {I} || tests\g.ps1 -Id 2 -I {I} -Code 3 || tests\g.ps1 -Id 3 -I {I}"', '-Instances', '9,11,12',
        '-Out', "`"$l5`"", '-SlotDir', "`"$slots`"", '-MaxGames', '3', '-PollSec', '1', '-NoLooseCheck', '-ReachFile', "`"$fakeMap`"", '-NoRetry')
    if (-not $p5.WaitForExit(120000)) { Stop-Process -Id $p5.Id -Force; Check 'groups run ends' $false }
    $t = Log-Of $l5
    $rec = 1..3 | ForEach-Object { $f = Join-Path $base "g$_.txt"; if (Test-Path $f) { $x = @(Get-Content $f); $h = $x[0] -split ' '; [pscustomobject]@{ I = $h[0]; S = [long]$h[1]; E = [long]$x[1] } } }
    Check 'all 3 groups ran, each with its own instance (9, 11, 12)' ((@($rec).Count -eq 3) -and (($rec.I -join ',') -eq '9,11,12')) ($rec.I -join ',')
    Check 'the 3 groups ran at once (each started before any ended)' ((@($rec).Count -eq 3) -and (($rec.S | Measure-Object -Maximum).Maximum -lt ($rec.E | Measure-Object -Minimum).Minimum))
    Check 'a failing group makes the merged exit 1, the others still ran' ($p5.ExitCode -eq 1 -and $t -match 'GROUP 2 exit=1' -and $t -match 'GROUP 1 exit=0' -and $t -match 'GROUP 3 exit=0' -and $t -match '3 groups, 1 with') "exit $($p5.ExitCode)"
    Check 'per-group logs exist and each group held a slot' ((1..3 | Where-Object { (Log-Of "$base\five_g$_.log") -match 'slot taken after' }).Count -eq 3)
    # 5c. the gate pool (unit P2, audit 292_ / 297_): no instance named = each game group borrows a pool instance (a fake Install with
    # instances 91 / 92), it is given back byte for byte, the game-free nets take no slot; deploy's lease test; a dead run's instance
    Write-Host 'nets.ps1 gate pool:'
    . (Join-Path $PSScriptRoot 'gatepool.ps1'); Initialize-FLGateFs
    $pr = Join-Path $base 'poolroot'; $pinst = Join-Path $pr 'Freelancer HD Edition\EXE'
    $null = [IO.Directory]::CreateDirectory($pinst); [IO.File]::WriteAllText((Join-Path $pinst 'Freelancer.exe'), 'the game'); [IO.File]::WriteAllText((Join-Path $pinst 'data.ini'), 'shared data')
    foreach ($n in '91', '92') {
        $ie = Join-Path $pr "instances\$n\Freelancer HD Edition\EXE"; $null = [IO.Directory]::CreateDirectory((Join-Path $ie 'logs')); $null = [IO.Directory]::CreateDirectory((Join-Path $pr "instances\$n\Freelancer HD Edition\SAVE"))
        [FLGateFs]::HardLink((Join-Path $ie 'Freelancer.exe'), (Join-Path $pinst 'Freelancer.exe')); [FLGateFs]::HardLink((Join-Path $ie 'data.ini'), (Join-Path $pinst 'data.ini'))
        [IO.File]::WriteAllText((Join-Path $ie 'FLvibed.ini'), "[Modules]`nhud = 1`n"); [IO.File]::WriteAllText((Join-Path $ie 'logs\old.log'), "an older run`n")
    }
    function TreeSig([string]$n) {   # every path, its size, its bytes and whether it is a hard link: equal = byte for byte
        $r = Join-Path $pr "instances\$n"
        (@(Get-ChildItem -LiteralPath $r -Recurse -Force | Sort-Object FullName | ForEach-Object {
            $rel = $_.FullName.Substring($r.Length)
            # (the link type only for the game's .exe: the lease makes EXE\'s other linked files the instance's own copies first, same bytes)
            if ($_.PSIsContainer) { "D $rel" } else { "F $rel $($_.Length) $(Get-FLGateSha $_.FullName) $(if ($_.Extension -eq '.exe') { $_.LinkType }) $($_.LastWriteTimeUtc.Ticks)" } })) -join "`n"
    }
    $sig91 = TreeSig '91'; $sig92 = TreeSig '92'
    # a "game net": it writes into its instance as a game and deploy do (a log, a changed ini, the exe replaced by a patched copy, a save,
    # and data.ini - a hard link of the install's - written IN PLACE, as deploy wrote FLvibed.build.txt and ReShade writes ReShade.ini)
    Put 'pn.ps1' ("param([string]`$Instance, [int]`$Code = 0, [int]`$Wait = 0, [string]`$Until = '')`n`$e = Join-Path '$pr' `"instances\`$Instance\Freelancer HD Edition\EXE`"`n" +
        "Add-Content (Join-Path `$e 'data.ini') 'written in place'`n" +
        "Add-Content (Join-Path '$base' 'pn_ran.txt') `"`$Instance `$([DateTime]::UtcNow.Ticks)`"`n[IO.File]::WriteAllText((Join-Path `$e 'logs\run.log'), 'this run')`n" +
        "[IO.File]::WriteAllText((Join-Path `$e 'FLvibed.ini'), 'changed')`n[IO.File]::Delete((Join-Path `$e 'Freelancer.exe')); [IO.File]::WriteAllText((Join-Path `$e 'Freelancer.exe'), 'patched')`n" +
        "[IO.File]::WriteAllText((Join-Path `$e '..\SAVE\new.fl'), 'a save')`nStart-Sleep `$Wait`nif (`$Until) { `$t0 = Get-Date; while (-not (Test-Path `$Until) -and ((Get-Date) - `$t0).TotalSeconds -lt 120) { Start-Sleep -Milliseconds 200 } }`nAdd-Content (Join-Path '$base' 'pn_ran.txt') `"end `$Instance `$([DateTime]::UtcNow.Ticks)`"`nexit `$Code`n")
    Put 'free.ps1' "param([int]`$Wait = 0); Add-Content (Join-Path '$base' 'free_ran.txt') `"start `$([DateTime]::UtcNow.Ticks)`"; Start-Sleep `$Wait; exit 0"
    Commit-In $lane 'pool nets'
    $poolMap = Join-Path $base 'pool_reach.psd1'
    [IO.File]::WriteAllText($poolMap, "@{ Nets = @{ freenet = 'tests\free.ps1 -Wait 2'; gamea = 'tests\pn.ps1 -Instance {I} -Wait 3'; gameb = 'tests\pn.ps1 -Instance {I} -Code 4' }; Groups = @(@('freenet', 'gamea'), @('gameb')); Aliases = @{}; Rules = @(@{ Globs = @('*'); Nets = @('freenet', 'gamea', 'gameb') }); Builds = @{ 'tests\pn.ps1' = 'none'; 'tests\free.ps1' = 'none'; 'tests\ok.ps1' = 'none'; 'tests\slow.ps1' = 'none' } }")
    function Start-Pool([string[]]$a, [string]$log, [int]$max = 3) {
        $q = Start-Process -FilePath $pwshExe -WindowStyle Hidden -PassThru -RedirectStandardOutput "$log.stdout" -ArgumentList (@('-NoProfile', '-NonInteractive', '-File', "`"$nets`"",
            '-Lane', "`"$lane`"", '-Out', "`"$log`"", '-SlotDir', "`"$slots`"", '-MaxGames', "$max", '-PollSec', '1', '-NoLooseCheck', '-ReachFile', "`"$poolMap`"", '-Pool', '91,92', '-PoolRoot', "`"$pr`"") + $a)
        $null = $q.Handle   # (kept, so ExitCode reads after the exit)
        $q
    }
    # (-GameFreeWidth 1: the game-free nets as one group, so the plan does not depend on this machine's cores; the widths: section 4)
    $t = (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Changed -Plan -NoLooseCheck -Files 'brand_new_folder/x.cpp' -GameFreeWidth 1 -Out '$base\poolplan.log'" *>&1 | Out-String)
    Check 'no instance named: the full gate plans the game-free nets as a group with no slot, every game group on a pool instance at slot time' ($t -match 'GROUP 1 \(game-free: no slot, starts at once\): tools\\build\\buildlock\.ps1 test ;; tools\\build\\buildlock\.ps1 testasan ;; tools\\build\\buildlock\.ps1 testubsan ;; tools\\build\\analyze_check\.ps1 ;; tests\\game\\bench_level1\.ps1' -and $t -match 'GROUP 2 \(a gate pool instance at slot time: 41, 42, 43, 44\): .*nn_pages.*Sizes 3840x2160' -and $t -match 'GROUP 3 \(a gate pool instance.*Sizes 1280x800' -and $t -match 'GROUP 4 \(a gate pool instance.*hud_modules.*menu_pages' -and $t -notmatch 'GROUP 5' -and $t -notmatch 'GROUP 4.*buildlock') $t.Trim()
    $mapR = Import-PowerShellDataFile (Join-Path $PSScriptRoot 'nets_reach.psd1')
    $gameNets = @($mapR.Aliases['game'])
    $wrong = @($mapR.Nets.Keys | Where-Object { ($mapR.Nets[$_] -match '\{I\}') -ne ($gameNets -contains $_) })
    Check 'the map: a net takes {I} exactly when it starts a game (the game alias), so the game-free group never holds a game' (-not $wrong.Count) ($wrong -join ', ')
    Check 'the pool is 41-44: never the maintainer''s, never flsweep''s 31-40 or the multiplayer 5 / 21' ((($script:FLGatePool) -join ',') -eq '41,42,43,44')
    # one run: the pool lends 91, the net writes into it, the instance comes back byte for byte, its log kept as evidence
    $lp = Join-Path $base 'pool1.log'
    $p = Start-Pool @('-Run', '"tests\pn.ps1 -Instance {I}"') $lp
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Check 'pool run 1 ends' $false }
    $t = Log-Of $lp
    Check 'a run with {I} and no instance borrows pool instance 91 and runs its net there' ($p.ExitCode -eq 0 -and $t -match 'INSTANCE 91 lent by the gate pool' -and $t -match 'START tests\\pn\.ps1 -Instance 91' -and (Get-Content (Join-Path $base 'pn_ran.txt') -Raw) -match '^91 ') "exit $($p.ExitCode)"
    Check 'the instance is given back byte for byte (every path, size, bytes, time; the exe a hard link again; the new save and log gone)' ($t -match 'INSTANCE 91 given back' -and $t -match 'restored byte for byte and checked' -and (TreeSig '91') -ceq $sig91) ($t -split "`n" | Where-Object { $_ -match 'given back|NOT given' } | Select-Object -First 1)
    $evd = @(Get-ChildItem -LiteralPath (Join-Path $pr 'evidence') -Recurse -File -ErrorAction SilentlyContinue | ForEach-Object Name)
    Check 'the run''s new log and changed files are kept as evidence (not its saves)' (($evd -contains 'run.log') -and ($evd -contains 'FLvibed.ini') -and -not ($evd -contains 'new.fl')) ($evd -join ', ')
    Check 'the lease is free again after the run' (-not (Get-FLGateLeaseHolder '91' $slots))
    Check 'a linked EXE file the net wrote in place: split off before the run, so the test install''s file is untouched (and the instance''s put back)' ((Get-Content -LiteralPath (Join-Path $pinst 'data.ini') -Raw) -ceq 'shared data' -and $t -match '1 linked file\(s\) in EXE\\ made its own copies') ($t -split "`n" | Where-Object { $_ -match 'linked file' } | Select-Object -First 1)
    # two runs, one pool instance (92 broken): the second waits for the lease, then takes the same instance; a broken one is never lent
    Set-FLGateState (Join-Path $pr 'gate_pool\92') "broken`tselftest"
    [IO.File]::Delete((Join-Path $base 'pn_ran.txt'))
    $la = Join-Path $base 'pool2a.log'; $lb = Join-Path $base 'pool2b.log'
    # (the first run holds the instance until the second says it is waiting, not for a fixed 6 s: under load a run's start took 30 s, the first
    # run was long done and the second never waited: 4 of 4 full self-test runs failed on busy lanes, 3 Dec 2026)
    $relF = Join-Path $base 'release_a.flag'
    $pa = Start-Pool @('-Run', "`"tests\pn.ps1 -Instance {I} -Until $relF`"") $la
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ((Log-Of $la) -notmatch 'START' -and $sw.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 300 }
    Check 'while a run holds it, deploy''s lease test admits only the holder: this checkout yes, another no, and nobody when free' (((Get-FLGateLeaseRefusal '91' $lane $slots) -eq '') -and ((Get-FLGateLeaseRefusal '91' (Join-Path $base 'other') $slots) -match 'lent to') -and ((Get-FLGateLeaseRefusal '92' $lane $slots) -match 'none does now'))
    $pb = Start-Pool @('-Run', '"tests\pn.ps1 -Instance {I}"') $lb
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ((Log-Of $lb) -notmatch 'every instance lent' -and $sw.Elapsed.TotalSeconds -lt 120) { Start-Sleep -Milliseconds 300 }
    [IO.File]::WriteAllText($relF, 'go')
    foreach ($q in $pa, $pb) { if (-not $q.WaitForExit(120000)) { Stop-Process -Id $q.Id -Force; Check 'pool run 2 ends' $false } }
    $tb = Log-Of $lb; $ran2 = @(Get-Content (Join-Path $base 'pn_ran.txt'))
    Check 'one free pool instance, two runs: the second waits ("every instance lent"), then runs on 91 after the first gave it back' ($pa.ExitCode -eq 0 -and $pb.ExitCode -eq 0 -and $tb -match 'every instance lent, broken or running a game' -and $tb -match 'INSTANCE 91 lent' -and $ran2.Count -eq 4 -and $ran2[1] -match '^end 91' -and $ran2[2] -match '^91 ') ("exits $($pa.ExitCode) / $($pb.ExitCode); " + ($ran2 -join ' | ') + ' || ' + (($tb -split "`n" | Where-Object { $_ -match 'waiting|INSTANCE|STOP' }) -join ' / '))
    Check 'broken instance 92 was never lent, and 91 is still byte for byte as before' (((Log-Of $la) + $tb) -notmatch 'INSTANCE 92' -and (TreeSig '91') -ceq $sig91)
    Set-FLGateState (Join-Path $pr 'gate_pool\91') "broken`tselftest"
    $l3 = Join-Path $base 'pool3.log'; $p = Start-Pool @('-Run', '"tests\pn.ps1 -Instance {I}"') $l3
    if (-not $p.WaitForExit(60000)) { Stop-Process -Id $p.Id -Force }
    Check 'every pool instance broken: STOP, exit 1, no net ran (never a wait without end)' ($p.ExitCode -eq 1 -and (Log-Of $l3) -match 'STOP: every gate pool instance' -and (Log-Of $l3) -notmatch 'START') "exit $($p.ExitCode)"
    [IO.File]::Delete((Join-Path $pr 'gate_pool\91\state.txt')); [IO.File]::Delete((Join-Path $pr 'gate_pool\92\state.txt'))
    # a run that died with its instance lent: the next lease puts it back first
    $null = Save-FLGateInstance (Join-Path $pr 'instances\92') (Join-Path $pr 'gate_pool\92') 'a run that died'
    [IO.File]::WriteAllText((Join-Path $pr 'instances\92\Freelancer HD Edition\EXE\FLvibed.ini'), 'left by the dead run'); [IO.File]::WriteAllText((Join-Path $pr 'instances\92\Freelancer HD Edition\EXE\logs\dead.log'), 'x')
    $pin = Join-Path $base 'pin.lock'; $hold91 = [IO.File]::Open((Join-Path $slots 'pool91.lock'), 'OpenOrCreate', 'ReadWrite', 'Read')   # 91 held, so 92 is the one
    try {
        $l4 = Join-Path $base 'pool4.log'; $p = Start-Pool @('-Run', '"tests\ok.ps1 {I}"') $l4
        if (-not $p.WaitForExit(60000)) { Stop-Process -Id $p.Id -Force }
    } finally { $hold91.Close() }
    $t = Log-Of $l4
    Check 'a pool instance a dead run left lent: put back first (named), then lent again; byte for byte after' ($p.ExitCode -eq 0 -and $t -match 'pool instance 92: an earlier run died with it.*restored byte for byte' -and (TreeSig '92') -ceq $sig92) ($t -split "`n" | Where-Object { $_ -match 'earlier run|STOP' } | Select-Object -First 2)
    # -Changed with no instance: the game-free group starts at once although every slot is held; the game groups on two pool instances at once
    [IO.File]::Delete((Join-Path $base 'pn_ran.txt')); if (Test-Path (Join-Path $base 'free_ran.txt')) { [IO.File]::Delete((Join-Path $base 'free_ran.txt')) }
    $held = [IO.File]::Open((Join-Path $slots 'slot1.lock'), 'OpenOrCreate', 'ReadWrite', 'Read')
    $l5 = Join-Path $base 'pool5.log'
    try {
        $p = Start-Pool @('-Changed', '-Files', 'x.txt') $l5 1
        $sw = [Diagnostics.Stopwatch]::StartNew(); while (-not (Test-Path (Join-Path $base 'free_ran.txt')) -and $sw.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 300 }
        $freeFirst = (Test-Path (Join-Path $base 'free_ran.txt')) -and -not (Test-Path (Join-Path $base 'pn_ran.txt'))
        Start-Sleep 2
    } finally { $held.Close() }
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Check 'pool -Changed run ends' $false }
    $t = Log-Of $l5; $g1 = Log-Of ($l5 -replace '\.log$', '_g1.log')
    Check 'the game-free group took no slot and ran while the only game slot was held' ($freeFirst -and $g1 -match 'game-free: no game slot taken' -and $g1 -notmatch 'slot taken after') $g1.Trim()
    Check 'a failing net is named with its command as the map writes it ({I} unreplaced), in the run log' ($p.ExitCode -eq 1 -and $t -match 'FAILED NET: tests\\pn\.ps1 -Instance \{I\} -Code 4' -and $t -notmatch 'FAILED NET: tests\\pn\.ps1 -Instance \{I\} -Wait') "exit $($p.ExitCode)"
    [IO.File]::Delete((Join-Path $base 'pn_ran.txt'))
    $l6 = Join-Path $base 'pool6.log'
    $p = Start-Pool @('-Run', '"x"', '-Groups', '"tests\pn.ps1 -Instance {I} -Wait 4 || tests\pn.ps1 -Instance {I} -Wait 4"') $l6 3
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Check 'pool -Groups run ends' $false }
    $rec = @(Get-Content (Join-Path $base 'pn_ran.txt') -ErrorAction SilentlyContinue)
    $starts = @($rec | Where-Object { $_ -match '^\d' } | ForEach-Object { ($_ -split ' ')[0] } | Sort-Object)
    Check 'two game groups at once ran on two pool instances (91, 92)' ($p.ExitCode -eq 0 -and ($starts -join ',') -eq '91,92') ($rec -join ' | ')
    Check 'both instances given back byte for byte after the group runs' ((TreeSig '91') -ceq $sig91 -and (TreeSig '92') -ceq $sig92)
    # Get-FLInstanceRefusal (new_player's guard) and lane.ps1 never take a pool instance without its lease
    . (Join-Path $PSScriptRoot 'fldata.ps1')
    $w = Get-FLInstanceRefusal -Instance '41' -CheckoutRoot $lane -InstancesRoot (Join-Path $base 'none') -LanesFile (Join-Path $base 'no_lanes.json')
    Check 'Get-FLInstanceRefusal: pool instance 41 with no lease held is refused' ($w -match 'gate pool') $w
    # what an instance writes in place is its own (the verifier of 297_: gls_workaround.txt, EXE\grab\times.txt, EXE\FLvibed\ranges.tsv were
    # hard links written through into the test install and the maintainer's instances): deploy's split, ReShade.ini left shared by design
    $sr = Join-Path $base 'splitroot'; $si = Join-Path $sr 'Freelancer HD Edition\EXE'; $se = Join-Path $sr 'instances\77\Freelancer HD Edition\EXE'
    $sfiles = 'gls_workaround.txt', 'grab\times.txt', 'FLvibed\ranges.tsv', 'ReShade.ini', 'Freelancer.exe', 'FLController_ui.txt'
    foreach ($f in $sfiles) {
        foreach ($d in $si, $se) { $null = [IO.Directory]::CreateDirectory((Split-Path (Join-Path $d $f) -Parent)) }
        [IO.File]::WriteAllText((Join-Path $si $f), "the install's $f"); [FLGateFs]::HardLink((Join-Path $se $f), (Join-Path $si $f))
    }
    $nSplit = Split-FLInstanceOwnLinks '77' $sr
    $links = @{}; foreach ($f in $sfiles) { $c = [uint32]0; $null = [FLGateFs]::Id((Join-Path $se $f), [ref]$c); $links[$f] = $c }
    [IO.File]::WriteAllText((Join-Path $se 'grab\times.txt'), 'this instance wrote it')
    Check 'deploy''s split: gls_workaround.txt, grab\times.txt, FLvibed\ranges.tsv, FLController_ui.txt become the instance''s own (same bytes); ReShade.ini and the exe stay linked' ($nSplit -eq 4 -and $links['gls_workaround.txt'] -eq 1 -and $links['grab\times.txt'] -eq 1 -and $links['FLvibed\ranges.tsv'] -eq 1 -and $links['FLController_ui.txt'] -eq 1 -and $links['ReShade.ini'] -eq 2 -and $links['Freelancer.exe'] -eq 2 -and (Get-Content (Join-Path $se 'gls_workaround.txt') -Raw) -ceq "the install's gls_workaround.txt") "split $nSplit; links $(($sfiles | ForEach-Object { "$_=$($links[$_])" }) -join ', ')"
    Check 'a write in the instance''s own copy leaves the test install''s file as it was' ((Get-Content (Join-Path $si 'grab\times.txt') -Raw) -ceq "the install's grab\times.txt")
    $thrown = try { $null = Split-FLInstanceOwnLinks '6' $sr; '' } catch { "$($_.Exception.Message)" }
    Check 'the split refuses the maintainer''s instance 6' ($thrown -match "the (owner|maintainer)'s") $thrown
    # a READ-ONLY linked own file (the second verifier of 297_): its link's attributes are the install's, so the split throws (fails closed),
    # leaves no <file>.owncopy behind and the file still linked
    $ro = Join-Path $sr 'Freelancer HD Edition\EXE\FLvibed\ro.tsv'; $roI = Join-Path $sr 'instances\78\Freelancer HD Edition\EXE\FLvibed\ro.tsv'
    $null = [IO.Directory]::CreateDirectory((Split-Path $roI -Parent)); [IO.File]::WriteAllText($ro, 'read only'); [FLGateFs]::HardLink($roI, $ro)
    [IO.File]::SetAttributes($ro, [IO.FileAttributes]::ReadOnly)
    $thrown = try { $null = Split-FLInstanceOwnLinks '78' $sr; '' } catch { "$($_.Exception.Message)" }
    $c = [uint32]0; $null = [FLGateFs]::Id($roI, [ref]$c)
    Check 'a read-only linked own file: the split throws, no .owncopy left, the file still linked with its bytes' ($thrown -and -not (Test-Path -LiteralPath "$roI.owncopy") -and $c -eq 2 -and (Get-Content -LiteralPath $roI -Raw) -ceq 'read only') "thrown '$thrown'; links $c; owncopy $(Test-Path -LiteralPath "$roI.owncopy")"
    [IO.File]::SetAttributes($ro, [IO.FileAttributes]::Normal)
    # the Copy fails (the verifier of 297_ FIX advisories): a stale READ-ONLY <file>.owncopy of an earlier run beside a linked file; the
    # split throws, removes that temp (its own), the file still linked with its bytes
    $st = Join-Path $sr 'Freelancer HD Edition\EXE\FLvibed\stale.tsv'; $stI = Join-Path $sr 'instances\78\Freelancer HD Edition\EXE\FLvibed\stale.tsv'
    [IO.File]::WriteAllText($st, 'stale'); [FLGateFs]::HardLink($stI, $st)
    [IO.File]::WriteAllText("$stI.owncopy", 'an older temp'); [IO.File]::SetAttributes("$stI.owncopy", [IO.FileAttributes]::ReadOnly)
    $thrown = try { $null = Split-FLInstanceOwnLinks '78' $sr; '' } catch { "$($_.Exception.Message)" }
    $c = [uint32]0; $null = [FLGateFs]::Id($stI, [ref]$c)
    Check 'a stale read-only .owncopy beside a linked file (the Copy fails): the split throws, the temp gone, the file still linked with its bytes' ($thrown -match 'stale\.tsv could not become its own copy' -and -not (Test-Path -LiteralPath "$stI.owncopy") -and $c -eq 2 -and (Get-Content -LiteralPath $stI -Raw) -ceq 'stale') "thrown '$thrown'; links $c; owncopy $(Test-Path -LiteralPath "$stI.owncopy")"
    if (Test-Path -LiteralPath "$stI.owncopy") { [IO.File]::SetAttributes("$stI.owncopy", [IO.FileAttributes]::Normal) }
    $lo =(& $pwshExe -NoProfile -NonInteractive -File (Join-Path $PSScriptRoot 'lane.ps1') new pooltry -Instance 42 *>&1 | Out-String)
    Check 'lane.ps1 new -Instance 42: refused (the gate pool''s), nothing made' ($lo -match 'REFUSED: instance 42 is the gate pool' -and -not (Test-Path (Join-Path (Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent) 'FLvibed-lane-pooltry'))) $lo.Trim()
    # the lane registry (the verifier of 297_: main's lane.ps1 registered lane nodamage on 41 and the pool lent 41 beside it): a lease skips
    # a number a lane reserves and says so; -Pool refuses the maintainer's instances, a reserved one, and other numbers than 41-44 without -PoolRoot
    $regT = Join-Path $base 'reg_test.json'; [IO.File]::WriteAllText($regT, '{ "lanes": [ { "name": "busy", "instance": "91" } ] }')
    $ldT = Join-Path $base 'leasetest'
    $lease = Enter-FLGateLease $ldT 'selftest' (Join-Path $base 'no_store') @('91', '92') $regT
    $skipped = @($script:FLGateSkipped)
    if ($lease) { $lease.Handle.Close() }
    Check 'a lease skips the pool number a lane reserves (91, lane busy) and lends the next (92), naming the skip' ($lease -and $lease.N -eq '92' -and ($skipped -join ',') -eq '91 (lane busy)') "lease $($lease.N); skipped $($skipped -join ',')"
    [IO.File]::WriteAllText($regT, '{ "lanes": [ { "name": "busy", "instance": "91" }, { "name": "busy2", "instance": "92" } ] }')
    $lease = Enter-FLGateLease $ldT 'selftest' (Join-Path $base 'no_store') @('91', '92') $regT
    Check 'every pool number reserved: no lease at all' (-not $lease) "lease $($lease.N)"
    if ($lease) { $lease.Handle.Close() }
    [IO.File]::WriteAllText($regT, '{ "lanes": [ { "name": ')
    $thrown = try { $null = Enter-FLGateLease $ldT 'selftest' (Join-Path $base 'no_store') @('91', '92') $regT; '' } catch { "$($_.Exception.Message)" }
    Check 'a registry that does not read: the lease throws, nothing lent (fails closed)' ($thrown -match 'does not read') $thrown
    $regReal = Join-Path $base '.flvibed\lanes.json'   # (the registry nets.ps1 reads for this throw-away lane: beside its main checkout)
    $null = [IO.Directory]::CreateDirectory((Split-Path $regReal -Parent)); [IO.File]::WriteAllText($regReal, '{ "lanes": [ { "name": "nodamage", "instance": "92" } ] }')
    function PoolTry([string]$list, [switch]$Real) {
        $a = "-Lane '$lane' -Run 'tests\pn.ps1 -Instance {I}' -Out '$base\pooltry.log' -SlotDir '$slots' -NoLooseCheck -ReachFile '$poolMap' -Pool '$list'" + $(if (-not $Real) { " -PoolRoot '$pr'" } else { '' })
        $o = (& $pwshExe -NoProfile -Command "& '$nets' $a" *>&1 | Out-String); [pscustomobject]@{ Text = $o; Exit = $LASTEXITCODE }
    }
    $r = PoolTry '91,92'; Check '-Pool 91,92 with 92 reserved by a lane: STOP, exit 1, no net ran' ($r.Exit -eq 1 -and $r.Text -match 'STOP: -Pool 92: lane nodamage reserves it' -and $r.Text -notmatch 'START') $r.Text.Trim()
    [IO.File]::Delete($regReal)
    foreach ($bad in '6', '22', 'v11nightly', '1') { $r = PoolTry "91,$bad"; Check "-Pool with the maintainer's instance $bad (even with a fake -PoolRoot): STOP, exit 1" ($r.Exit -eq 1 -and $r.Text -match "STOP: -Pool ${bad}: the maintainer's instance" -and $r.Text -notmatch 'START') $r.Text.Trim() }
    $r = PoolTry '77' -Real; Check '-Pool 77 without -PoolRoot (not 41-44): STOP, exit 1' ($r.Exit -eq 1 -and $r.Text -match 'STOP: -Pool 77: not a gate pool instance') $r.Text.Trim()
    # the end of a run on a lent instance (the verifier of 297_: Stop-Process on a game that had just ended turned a passing run into exit 1)
    $gone = Start-Process -FilePath (Join-Path $env:SystemRoot 'System32\cmd.exe') -ArgumentList '/c', 'exit 0' -WindowStyle Hidden -PassThru; $null = $gone.Handle; $gone.WaitForExit()
    $said = try { Stop-FLGateGame $gone } catch { "THREW: $($_.Exception.Message)" }
    Check 'closing a game that ended by itself is no error' ($said -match 'ended by itself') $said
    $live = Start-Process -FilePath (Join-Path $env:SystemRoot 'System32\PING.EXE') -ArgumentList '-n', '60', '127.0.0.1' -WindowStyle Hidden -PassThru; $null = $live.Handle
    $said = try { Stop-FLGateGame $live } catch { "THREW: $($_.Exception.Message)" }
    Check 'a game still running is closed' ($said -match 'closed' -and $live.HasExited) $said
    # 5d. verify narrow, the wide set for the train (unit P3), and the adds-only rules (P4), on the real map
    Write-Host 'nets.ps1 -Changed -Verify and AddsOnly:'
    function VPlan([string[]]$files, [switch]$V) { $fl = "'" + ($files -join ',') + "'"; (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Changed -Plan -NoLooseCheck -Files $fl -Instances '9,11,12' $(if ($V) { '-Verify' }) -Out '$base\vplan.log'" *>&1 | Out-String) }
    $t = VPlan @('modules/hud/src/skinmenu.cpp') -V
    # (the lean checks, 27 Nov 2026: the unit nets, the sanitizers and analyze are not per change (NotPerChange): named, left to
    # lane.ps1 verify and the release steps; the wide set still holds them)
    Check 'a menus file, -Verify: menu_pages and the witness pad_moves only; the unit nets and analyze not per change; the rest named as the train''s' ($t -match 'BY REACH \(VERIFY: the subject nets\): menu_pages, pad_moves\r?\n' -and $t -match 'not per change: unit_tests' -and $t -match 'not per change: analyze' -and $t -match 'the wide set adds analyze, base_4k, base_hd, bench_level1' -and $t -notmatch 'base_pages\.ps1') $t.Trim()
    $t = VPlan @('modules/hud/src/skinmenu.cpp')
    Check 'the same file without -Verify: the wide set (every net)' ($t -match 'BY REACH: analyze, base_4k, base_hd, bench_level1, bench_press, dealer_focus, decisions, hud_modules, info_compare, menu_pages, nn_pages, pad_moves, ship_buy_pad, state_fixes, unit_asan') $t.Trim()
    $t = VPlan @('modules/hud/src/uiskin.cpp') -V
    Check 'HUD 2''s skin, -Verify: base_hd (its base_4k at 1280x800: VerifySwap), nn_pages, menu_pages, hud_modules (not 4K, not the classic nets, not the unit nets)' ($t -match 'VERIFY: the subject nets\): base_hd, hud_modules, menu_pages, nn_pages\r?\n' -and $t -notmatch 'Sizes 3840x2160') $t.Trim()
    $t = VPlan @('core/game/space.cpp') -V
    Check 'a core file stays every net under -Verify (no Verify list) but the pages at 1280x800 only (VerifySwap: the wide set adds base_4k)' ($t -match 'VERIFY: the subject nets\): base_hd, bench_level1.*state_fixes\r?\n' -and $t -notmatch 'VERIFY: the subject nets\):[^\r\n]*(base_4k|unit_tests|analyze)' -and $t -match 'the wide set adds analyze, base_4k, decisions, unit_asan, unit_tests, unit_ubsan:') $t.Trim()
    $t = VPlan @('modules/hud/src/h2/h2_frame.cpp')
    Check 'the new flight HUD''s drawing = the decisions (its scenes drawn and judged), not the old HUD''s recordings' ($t -match 'BY REACH: decisions, unit_asan, unit_tests, unit_ubsan\r?\n') $t.Trim()
    $t = VPlan @('modules/hud/src/h2/h2_frame.cpp') -V
    Check 'the same under -Verify: named as lane.ps1 verify''s, never silently left out' ($t -match 'not per change: decisions \(lane\.ps1 verify runs them') $t.Trim()
    $t = VPlan @('brand_new_folder/x.cpp') -V
    Check 'an unmapped path under -Verify is a STOP, not the full gate (the interim merge rule, point 4)' ($t -match 'STOP: unmapped path\(s\) brand_new_folder/x\.cpp' -and $t -cnotmatch 'FULL GATE') $t.Trim()
    $t = VPlan @('modules/speedrun/src/livesplit.cpp')
    Check 'the speedrun module''s game side: unit, analyze, pad_moves, hud_modules (P4; no gate net plays speedrun mode)' ($t -match 'BY REACH: analyze, hud_modules, pad_moves, unit_asan, unit_tests, unit_ubsan' -and $t -notmatch 'base_4k') $t.Trim()
    $t = VPlan @('tools/test/harness/flsweep.ps1')
    Check 'a harness script by -Files (no diff to read for its save names): every net (SaveNames fails closed)' ($t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    $t = VPlan @('tools/test/harness/mkships.py')
    Check 'a harness Python file no net calls (mkships.py): nothing to run' ($t -match 'NOTHING TO RUN') $t.Trim()
    $t = VPlan @('tools/test/harness/flctl.core.ps1')
    Check 'the harness the nets load (flctl.core.ps1) stays every net' ($t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    $t = VPlan @('core/flexe.h')
    Check 'core/flexe.h by -Files (no diff to read) = every net (fails closed)' ($t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    # nets named by their map names (the driver's finding, 21 Nov 2026: "-Groups 'unit_tests || analyze'" was refused as an undeclared script)
    $t = (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Groups 'unit_tests || analyze' -Run x -Plan -NoLooseCheck -Out '$base\names.log'" *>&1 | Out-String); $ec = $LASTEXITCODE
    Check '-Groups with net names: each name stands for its map command, the preflight passes (no "declares no build")' ($ec -eq 0 -and $t -match 'GROUP 1: tools\\build\\buildlock\.ps1 test' -and $t -match 'GROUP 2: tools\\build\\analyze_check\.ps1' -and $t -match 'PREFLIGHT ok' -and $t -notmatch 'declares no build') $t.Trim()
    $t = (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$lane' -Run 'nn_pages ;; unit_tests' -Plan -NoLooseCheck -Out '$base\names2.log'" *>&1 | Out-String)
    Check '-Run with net names: the map commands, {I} kept for the pool' ($t -match 'RUN: tests\\game\\nn_pages\.ps1 -Instance \{I\} ;; tools\\build\\buildlock\.ps1 test') $t.Trim()
    # AddsOnly through git: a temporary repository with the two files and the real map
    $ao = Join-Path $base 'addsonly'; $null = [IO.Directory]::CreateDirectory((Join-Path $ao 'core')); $null = [IO.Directory]::CreateDirectory((Join-Path $ao 'tools\test'))
    [IO.File]::Copy((Join-Path $PSScriptRoot 'nets_reach.psd1'), (Join-Path $ao 'tools\test\nets_reach.psd1'))
    $fx0 = "#define FLV_EXE_SYMBOLS(X) \`n    X(FrameUpdate, Code, 0x5B2890, 0, 0, \`n      `"51 55 56 33 ED`") /* the frame */ \`n    /* end */`n"
    [IO.File]::WriteAllText((Join-Path $ao 'core\flexe.h'), $fx0); [IO.File]::WriteAllText((Join-Path $ao 'build.cmd'), "@echo off`nrem build`ncl %CFLAGS% a.cpp`n")
    $hs0 = "# the sweep`n`$fixture = 'SaveC706'`nfunction Step { 'a step' }`n"
    $null = [IO.Directory]::CreateDirectory((Join-Path $ao 'tools\test\harness')); [IO.File]::WriteAllText((Join-Path $ao 'tools\test\harness\flsweep.ps1'), $hs0)
    & git -C $ao @tGit init -q -b main 2>$null; Commit-In $ao 'base'
    function AoPlan([string]$fx, [string]$bc, [string]$hs = $hs0) {
        [IO.File]::WriteAllText((Join-Path $ao 'core\flexe.h'), $fx); [IO.File]::WriteAllText((Join-Path $ao 'build.cmd'), $bc); [IO.File]::WriteAllText((Join-Path $ao 'tools\test\harness\flsweep.ps1'), $hs)
        (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$ao' -Changed -Plan -NoLooseCheck -Base main -Instances 9 -Out '$base\ao.log'" *>&1 | Out-String)
    }
    $bc0 = "@echo off`nrem build`ncl %CFLAGS% a.cpp`n"
    $add = $fx0 -replace '    /\* end \*/', "    X(NewSym, Data, 0x66D3FC, 0x465145, 1, `"A1 ?? ?? ?? ?? 89 45`") /* a new address */ \`n    X(Two, Code, 0x45E800, 0, 0, \`n      `"83 EC 10`") /* two lines */ \`n    /* end */"
    $t = AoPlan $add $bc0
    Check 'flexe.h: only new symbols added = the unit nets + analyze, no game net (adds only)' ($t -match 'BY REACH: analyze, unit_asan, unit_tests, unit_ubsan' -and $t -match 'adds only' -and $t -notmatch 'base_4k') $t.Trim()
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    Check 'flexe.h: one existing line changed (a comment) = every net' ($t -match 'BY REACH:.*base_4k.*menu_pages' -and $t -notmatch 'adds only') $t.Trim()
    $t = AoPlan ($add -replace '    /\* end \*/', "#define NDEBUG 1`n    /* end */") $bc0
    Check 'flexe.h: an added line that is not a symbol, signature or comment (#define) = every net' ($t -match 'BY REACH:.*base_4k') $t.Trim()
    $t = AoPlan $fx0 "@echo off`nrem build`nrem the new target, explained`n`ncl %CFLAGS% a.cpp`n"
    Check 'build.cmd: only comments and blank lines added = nothing to run' ($t -match 'NOTHING TO RUN') $t.Trim()
    $t = AoPlan $fx0 "@echo off`nrem build`nset CFLAGS=%CFLAGS% /fp:fast`ncl %CFLAGS% a.cpp`n"
    Check 'build.cmd: an added command (a flag) = every net' ($t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    $t = AoPlan $fx0 "@echo off`nrem build`n"
    Check 'build.cmd: a removed line = every net' ($t -match 'BY REACH:.*base_4k') $t.Trim()
    # the parsed table (the verifier of 297_): a line inserted INSIDE an existing entry's continued signature is a string piece that the
    # compiler joins to that symbol's signature: it passes the line test, never the table's
    $inside = $fx0 -replace '(X\(FrameUpdate, Code, 0x5B2890, 0, 0, \\\n)', "`$1      `"00 00 `" \`n"
    $t = AoPlan $inside $bc0
    Check 'flexe.h: an added line inside an existing symbol''s two-line signature changes that symbol = every net (the parsed table, not the line test)' ($inside -ne $fx0 -and $t -match 'BY REACH:.*base_4k.*menu_pages' -and $t -notmatch 'adds only') $t.Trim()
    $dup = $fx0 -replace '    /\* end \*/', "    X(FrameUpdate, Code, 0x5B2891, 0, 0, `"51 55`") /* the same name again */ \`n    /* end */"
    $t = AoPlan $dup $bc0
    Check 'flexe.h: an added entry with an existing symbol''s name = every net' ($t -match 'BY REACH:.*base_4k') $t.Trim()
    $outside = $fx0 + "X(Loose, Code, 0x401000, 0, 0, `"90`")`n"
    $t = AoPlan $outside $bc0
    Check 'flexe.h: an entry added outside the table''s #define = every net' ($t -match 'BY REACH:.*base_4k') $t.Trim()
    foreach ($bad in 'rem %~z0 size', ':: a label comment', 'rem the next line ^') {
        $t = AoPlan $fx0 "@echo off`nrem build`n$bad`ncl %CFLAGS% a.cpp`n"
        Check "build.cmd: an added '$bad' (cmd can read it as code) = every net" ($t -match 'BY REACH:.*base_4k') $t.Trim()
    }
    # deploy keeps the saves a tools\test\harness\*.ps1 names out of SAVE\overflow: a harness change naming a save reaches every net
    $t = AoPlan $fx0 $bc0 ($hs0 + "function Step2 { 'another step' }`n")
    Check 'a harness script no gate net loads (flsweep.ps1), an edit naming no save: the witness pad_moves only' ($t -match 'BY REACH: pad_moves' -and $t -notmatch 'base_4k|unit_tests') $t.Trim()
    $t = AoPlan $fx0 $bc0 ($hs0 -replace 'SaveC706', 'SaveC707')
    Check 'flsweep.ps1, an edit changing a save name (deploy keeps the named saves out of the overflow move): every net' ($t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    # an entry ends at a line end the preprocessor keeps (the second verifier of 297_: a blank line or a // line without "\" inside an
    # entry ends the #define there; the parser joined the entry across it and passed the diff as adds only)
    $blank = $fx0 -replace '    /\* end \*/', "    X(NewSym, Data, 0x66D3FC, 0x465145, 1, \`n`n      `"A1 ?? ?? ?? ?? 89 45`") /* a new address */ \`n    /* end */"
    $t = AoPlan $blank $bc0
    Check 'flexe.h: a new symbol with a blank line inside its entry (the #define ends there) = every net' ($blank -ne $fx0 -and $t -match 'BY REACH:.*base_4k.*menu_pages' -and $t -notmatch 'adds only') $t.Trim()
    $slash = $fx0 -replace '    /\* end \*/', "    X(NewSym, Data, 0x66D3FC, 0x465145, 1, \`n    // a note`n      `"A1 ?? ?? ?? ?? 89 45`") /* a new address */ \`n    /* end */"
    $t = AoPlan $slash $bc0
    Check 'flexe.h: a new symbol with a // line without "\" inside its entry = every net' ($slash -ne $fx0 -and $t -match 'BY REACH:.*base_4k.*menu_pages' -and $t -notmatch 'adds only') $t.Trim()
    # the reach of a lane that changes its own map (the second verifier of 297_: a lane narrowing tools\test\nets_reach.psd1 merged with no
    # run): a path reaches the base's rules' nets plus the lane's; a path the base's map does not hold is unmapped (the full gate)
    $mapF = Join-Path $ao 'tools\test\nets_reach.psd1'; $mapT = [IO.File]::ReadAllText($mapF)
    $narrowT = $mapT.Replace("@{ Globs = @('core/flexe.h'); Nets = @('all');", "@{ Globs = @('core/flexe.h'); Nets = @('unit_tests');")
    [IO.File]::WriteAllText($mapF, $narrowT)
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    Check 'a lane whose own map narrows flexe.h to unit_tests: a changed line still reaches every net (the base''s rule)' ($narrowT -ne $mapT -and $t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    $wideT = $mapT.Replace("@{ Globs = @('build.cmd'); Nets = @('all'); AddsNets = @();", "@{ Globs = @('build.cmd'); Nets = @('all'); AddsNets = @('pad_moves');")
    [IO.File]::WriteAllText($mapF, $wideT)
    $t = AoPlan $fx0 "@echo off`nrem build`nrem a comment`ncl %CFLAGS% a.cpp`n"
    Check 'a lane whose own map widens build.cmd''s comments to pad_moves: a comment line reaches pad_moves (the lane''s rule too)' ($wideT -ne $mapT -and $t -match 'BY REACH: pad_moves' -and $t -notmatch 'base_4k') $t.Trim()
    # (22 Nov 2026, 306_ FINISH: a file the lane ADDS can never be held by the base's map, so "write the map line in the lane" could not
    # pass) a path the base does not have is judged by the lane's map alone; a path the base has keeps both maps' rule
    $newT = $mapT.Replace("    Rules = @(", "    Rules = @(`n        @{ Globs = @('newdir/*'); Nets = @('pad_moves') }`n        @{ Globs = @('olddir/*'); Nets = @('pad_moves') }")
    [IO.File]::WriteAllText($mapF, $newT); $null = [IO.Directory]::CreateDirectory((Join-Path $ao 'newdir')); [IO.File]::WriteAllText((Join-Path $ao 'newdir\x.txt'), 'x')
    $t = AoPlan $fx0 $bc0
    Check 'a NEW path only the lane''s own map holds (newdir/*, pad_moves): the lane''s map alone judges it (pad_moves, no full gate)' ($newT -ne $mapT -and $t -match 'newdir/x\.txt: new on this lane' -and $t -match 'BY REACH: pad_moves' -and $t -notmatch 'FULL GATE') $t.Trim()
    $null = [IO.Directory]::CreateDirectory((Join-Path $ao 'brand_new_folder')); [IO.File]::WriteAllText((Join-Path $ao 'brand_new_folder\y.cpp'), 'y')
    $t = AoPlan $fx0 $bc0
    Check 'a NEW path neither map holds (brand_new_folder/y.cpp, beside a held one): still unmapped = the full gate' ($t -match 'FULL GATE: unmapped path\(s\) brand_new_folder/y\.cpp' -and $t -notmatch 'unmapped path\(s\)[^\r\n]*newdir') $t.Trim()
    [IO.Directory]::Delete((Join-Path $ao 'brand_new_folder'), $true); [IO.Directory]::Delete((Join-Path $ao 'newdir'), $true)
    # a path the base has (olddir/y.txt committed on main, which the base's map does not hold): the lane's new line does not map it
    [IO.File]::WriteAllText($mapF, $mapT); $null = AoPlan $fx0 $bc0
    $null = [IO.Directory]::CreateDirectory((Join-Path $ao 'olddir')); [IO.File]::WriteAllText((Join-Path $ao 'olddir\y.txt'), 'y'); Commit-In $ao 'olddir at the base'
    [IO.File]::WriteAllText($mapF, $newT); [IO.File]::WriteAllText((Join-Path $ao 'olddir\y.txt'), 'y2')
    $t = AoPlan $fx0 $bc0
    Check 'a path the BASE HAS that only the lane''s own map holds (olddir/y.txt): unmapped in the base''s = the full gate (as before)' ($t -match 'FULL GATE: unmapped path\(s\) olddir/y\.txt' -and $t -notmatch 'olddir/y\.txt: new on this lane') $t.Trim()
    [IO.File]::WriteAllText($mapF, $mapT); [IO.Directory]::Delete((Join-Path $ao 'olddir'), $true); Commit-In $ao 'olddir gone'
    # (the verifier of 297_ FIX advisories) the base's rules expand by the base's ALIASES (a lane narrowing the alias `all` narrows nothing),
    # and a net the base's rules name that the lane's map renamed (no command for it there) = unmapped, the full gate
    $aliasT = $mapT.Replace("        all        = @('unit_tests', ", "        all        = @('unit_tests'); all_before = @('unit_tests', ")
    [IO.File]::WriteAllText($mapF, $aliasT)
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    Check 'a lane whose own map narrows the alias all to unit_tests: a changed flexe.h line still reaches every net (the base''s alias)' ($aliasT -ne $mapT -and $t -match 'BY REACH:.*base_4k.*menu_pages') $t.Trim()
    $renT = $mapT.Replace("        base_4k      = 'tests", "        base_4k_v2   = 'tests").Replace("'base_4k'", "'base_4k_v2'")
    [IO.File]::WriteAllText($mapF, $renT)
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    # (22 Nov 2026: was "unmapped, the full gate"; but the full gate's record named base_4k passed with no command to run it: now a STOP)
    Check 'a lane whose own map renames net base_4k: a path the base''s rules send to base_4k = STOP "no command in Nets" (never recorded as run)' ($renT -ne $mapT -and $t -match 'has no command for \(base_4k\)' -and $t -match 'STOP: the reach map .* names net\(s\) it cannot run: base_4k \(no command in Nets\)' -and $t -notmatch 'GROUP 1') $t.Trim()
    # (3 Dec 2026) the same lane map with base_4k named in its Retired table, with a reason: the net is left out of the reach, no STOP
    # (the plan still reaches the other nets); with an empty reason, or named but still in Nets, it stays a STOP as above
    $retRx = '(?m)^    Retired = @\{[^\r\n]*\}'   # (the map's own Retired line, whatever it lists now)
    $retT = [regex]::Replace($renT, $retRx, "    Retired = @{ base_4k = 'a self-test retirement' }")
    [IO.File]::WriteAllText($mapF, $retT)
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    Check 'a lane map that lists base_4k in Retired (with a reason) and has no command for it: left out, "RETIRED" said, no STOP, the other nets planned' ($retT -ne $renT -and $t -match 'net base_4k is RETIRED by the lane''s map \(a self-test retirement\)' -and $t -notmatch 'names net\(s\) it cannot run' -and $t -notmatch 'has no command for' -and $t -match 'BY REACH:.*menu_pages' -and $t -notmatch 'BY REACH:.*\bbase_4k\b') $t.Trim()
    $retE = [regex]::Replace($renT, $retRx, "    Retired = @{ base_4k = '' }")
    [IO.File]::WriteAllText($mapF, $retE)
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    Check 'a Retired entry with no reason is no retirement: still STOP "no command in Nets"' ($retE -ne $renT -and $t -match 'names net\(s\) it cannot run: base_4k \(no command in Nets\)' -and $t -notmatch 'RETIRED') $t.Trim()
    $retK = [regex]::Replace($mapT, $retRx, "    Retired = @{ base_4k = 'kept in Nets' }")
    [IO.File]::WriteAllText($mapF, $retK)
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    Check 'a net named in Retired but still in the lane''s Nets is not retired: it runs as usual' ($retK -ne $mapT -and $t -notmatch 'RETIRED' -and $t -match 'BY REACH:.*base_4k') $t.Trim()
    # (22 Nov 2026, the advisory of 297_'s verifier of FIX advisories) a lane that drops base_4k from its Groups but keeps its command: the
    # plan selected base_4k, no group ran it, and the record named it passed. Now a reached net in no group (or with no command) = STOP
    $grpT = $mapT.Replace("            'base_4k'         #", "            # 'base_4k'         #")
    [IO.File]::WriteAllText($mapF, $grpT)
    $t = AoPlan ($fx0 -replace 'the frame', 'the frame, once') $bc0
    Check 'a lane whose own map drops base_4k from Groups (its command kept): a path reaching it = STOP "in no group", exit 1, no group planned' ($grpT -ne $mapT -and $t -match 'STOP: the reach map .* names net\(s\) it cannot run: base_4k \(in no group of Groups\)' -and $t -notmatch 'GROUP 1' -and $t -notmatch 'BY REACH') $t.Trim()
    [IO.File]::WriteAllText($mapF, $mapT)
    # (22 Nov 2026, 306_ verifier 5 R1) a rename lists both paths (git diff --no-renames): a core file moved to modules\speedrun\src\ (a
    # weaker rule: no base page net) still reaches the core rule's nets by its old path. Before: only the new path, base_4k lost
    & git -C $ao @tGit reset -q --hard main 2>$null
    $cs = Join-Path $ao 'core\game\screens\compare_screen.cpp'; $null = [IO.Directory]::CreateDirectory((Split-Path $cs -Parent)); [IO.File]::WriteAllText($cs, "// the compare screen`nint x;`n")
    Commit-In $ao 'a core file to rename'
    $null = [IO.Directory]::CreateDirectory((Join-Path $ao 'modules\speedrun\src'))
    & git -C $ao @tGit mv core/game/screens/compare_screen.cpp modules/speedrun/src/compare_screen.cpp 2>$null; $mvc = $LASTEXITCODE
    $st = (& git -C $ao @tGit diff --cached --name-status main 2>$null) -join ' '
    $t = AoPlan $fx0 $bc0
    Check 'a real git mv of core/game/screens/compare_screen.cpp into modules/speedrun/src/ (git sees a rename): the old path''s nets still reached (base_4k, base_hd)' ($mvc -eq 0 -and $st -match '^R100' -and $t -match 'BY REACH:.*base_4k.*base_hd' -and $t -match 'hud_modules') "$st | $($t.Trim())"
    & git -C $ao @tGit reset -q --hard main 2>$null
    # 5b. the preflight (unit P1, audit 292_): a run that cannot count stops in seconds, before any slot or game, the fix named.
    # A temporary git lane: a "game net" (declared 'release'), a bench net ('bench if -NoBuild'), a baseline check (it records
    # $BaselineSha256 of research\experience\pagecheck\baseline.txt), a net that builds its own unless -NoBuild (launch_check's form, its
    # usage comment naming -NoBuild: audit 295_ verifier), stub builds with buildlock-style stamps, its own reach map with the Builds lines.
    # Each net writes pf_ran.txt when it runs: a refusal must leave it absent.
    Write-Host 'nets.ps1 preflight:'
    $pf = Join-Path $base 'pf'; $ran = Join-Path $base 'pf_ran.txt'
    foreach ($d in 'tests\game', 'core', 'tools\test', 'build\release', 'build\bench', 'research\experience\pagecheck') { $null = [IO.Directory]::CreateDirectory((Join-Path $pf $d)) }
    function PfPut([string]$rel, [string]$body) { [IO.File]::WriteAllText((Join-Path $pf $rel), $body) }
    function Sha([string]$t) { ([BitConverter]::ToString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($t))) -replace '-', '') }
    PfPut '.gitignore' "build/`nresearch/`nscratch/`n"
    $null = [IO.Directory]::CreateDirectory((Join-Path $pf 'scratch')); PfPut 'scratch\cap.ps1' "Set-Content '$ran' ran; exit 0`n"
    PfPut 'CHANGELOG.md' "log`n"
    PfPut 'core\a.cpp' "int a;`n"
    PfPut 'tools\test\nets_reach.psd1' "@{ Nets = @{ gamenet = 'tests\game\gamenet.ps1 -Instance {I}' }; Groups = @(, @('gamenet')); Aliases = @{}; Rules = @(@{ Globs = @('CHANGELOG.md'); Nets = @() }, @{ Globs = @('core/*', 'tests/*', 'tools/*'); Nets = @('gamenet') }); Builds = @{ 'tests\game\gamenet.ps1' = 'release'; 'tests\game\bench_level1.ps1' = 'bench if -NoBuild'; 'tests\game\pagecheck.ps1' = 'release'; 'tests\game\selfbuild.ps1' = 'release if -NoBuild'; 'tests\game\ana.ps1' = 'refuse if -NoBuild'; 'tests\game\badline.ps1' = 'releas' } }"
    PfPut 'tests\game\selfbuild.ps1' "# Usage: tests\game\selfbuild.ps1 -Instance <n> [-NoBuild]`nparam([string]`$Instance, [switch]`$NoBuild)`n`$start = @{ Release = `$true }; if (`$NoBuild) { `$start.NoBuild = `$true }`nSet-Content '$ran' ran; exit 0`n"
    PfPut 'tests\game\undeclared.ps1' "param([string]`$Instance)`nSet-Content '$ran' ran; exit 0`n"
    PfPut 'tests\game\ana.ps1' "param([switch]`$NoBuild)`nSet-Content '$ran' ran; exit 0`n"
    PfPut 'tests\game\badline.ps1' "Set-Content '$ran' ran; exit 0`n"
    PfPut 'tests\game\gamenet.ps1' "param([string]`$Instance)`n# starts: tools\test\deploy.ps1 -Background -NoBuild -Release -Instance `$Instance`nSet-Content '$ran' ran; exit 0`n"
    PfPut 'tests\game\bench_level1.ps1' "param([switch]`$NoBuild)`n# replays with build\bench\flbench.exe`nSet-Content '$ran' ran; exit 0`n"
    function PfPage([string]$hash) { PfPut 'tests\game\pagecheck.ps1' "param([string]`$Mode = 'check', [string]`$Instance)`n`$BaselineSha256 = '$hash'`nSet-Content '$ran' ran; exit 0`n" }
    PfPage (Sha 'v1'); PfPut 'research\experience\pagecheck\baseline.txt' 'v1'
    & git -C $pf @tGit init -q -b main 2>$null; Commit-In $pf 'c1'
    function PfHead { "$(& git -C $pf rev-parse --short HEAD)".Trim() }
    function PfStamp([string]$cfg, [string]$sha) {   # a build as buildlock.ps1 leaves it: the binary, then its stamp
        PfPut "build\$cfg\$(if ($cfg -eq 'bench') { 'flbench.exe' } else { 'FLvibed.dll' })" 'bin'
        PfPut "build\$cfg\build_info.txt" "$sha src:clean $cfg $(Get-Date -Format s)`n"
    }
    PfStamp 'release' (PfHead); PfStamp 'bench' (PfHead)
    $pfAll = 'tests\game\gamenet.ps1 -Instance 97 ;; tests\game\bench_level1.ps1 -NoBuild ;; tests\game\pagecheck.ps1 -Mode check -Instance 97'
    function PfRun([string]$run = $pfAll, [string[]]$more = @()) {   # -> @{ Text; Exit; Secs; Ran }
        if (Test-Path -LiteralPath $ran) { [IO.File]::Delete($ran) }
        $log = Join-Path $base ('pf_' + [Guid]::NewGuid().ToString('N').Substring(0, 6) + '.log'); $sw = [Diagnostics.Stopwatch]::StartNew()
        $o = (& $pwshExe -NoProfile -NonInteractive -File $nets -Lane $pf -Run $run -Out $log -SlotDir $slots -MaxGames 1 -PollSec 1 -NoLooseCheck @more *>&1 | Out-String); $ec = $LASTEXITCODE
        [pscustomobject]@{ Text = $o; Exit = $ec; Secs = $sw.Elapsed.TotalSeconds; Ran = (Test-Path -LiteralPath $ran) }
    }
    function Refused($r, [string]$why, [string]$fix) {
        $ok = $r.Exit -eq 1 -and $r.Text -match 'PREFLIGHT REFUSED' -and $r.Text -match $why -and $r.Text -match $fix -and $r.Text -notmatch 'slot taken after' -and -not $r.Ran -and $r.Secs -lt 30
        if (-not $ok) { Write-Host "      (seen: $($r.Text.Trim()))" }
        $ok
    }
    $r = PfRun
    Check 'all current: PREFLIGHT ok (tree, release + bench builds = HEAD, the baseline), then the nets run, exit 0' ($r.Exit -eq 0 -and $r.Text -match 'PREFLIGHT ok' -and $r.Text -match 'release build' -and $r.Text -match 'bench build' -and $r.Text -match 'pagecheck baseline' -and $r.Text -match 'slot taken' -and $r.Ran) "exit $($r.Exit)"
    $t = (& $pwshExe -NoProfile -Command "& '$nets' -Lane '$pf' -Changed -Plan -NoLooseCheck -Files 'core/a.cpp' -Instance 97 -Out '$base\pfplan.log'" *>&1 | Out-String)
    Check 'the reach map is the lane''s own tools\test\nets_reach.psd1' ($t -match [regex]::Escape("reach map: $pf\tools\test\nets_reach.psd1") -and $t -match 'BY REACH: gamenet') $t.Trim()
    # (0) the declarations: no line = refused (fails closed), a line that does not read = refused, a refused form = refused; none overridable
    $r = PfRun 'tests\game\undeclared.ps1 -Instance 97'
    Check 'a script with no Builds line: refused, the line to add named' (Refused $r 'tests\\game\\undeclared\.ps1 declares no build' 'add its line to Builds') "exit $($r.Exit)"
    $r = PfRun 'tests\game\undeclared.ps1 -Instance 97' @('-AllowDirty')
    Check 'an undeclared script is not covered by -AllowDirty' ($r.Exit -eq 1 -and -not $r.Ran) "exit $($r.Exit)"
    $r = PfRun 'scratch\cap.ps1'
    Check 'a lane''s scratch / capture script with no Builds line: stopped, -AllowDirty named' (Refused $r 'scratch\\cap\.ps1 declares no build \(not a tests\\game\\ script\)' '-AllowDirty runs it') "exit $($r.Exit)"
    $r = PfRun 'scratch\cap.ps1' @('-AllowDirty')
    Check 'the same with -AllowDirty: runs, labelled as not counting (never silently)' ($r.Exit -eq 0 -and $r.Ran -and $r.Text -match 'declares no build' -and $r.Text -match 'does NOT count') "exit $($r.Exit)"
    $old = Join-Path $base 'old_map.psd1'; [IO.File]::WriteAllText($old, "@{ Nets = @{}; Groups = @(); Aliases = @{}; Rules = @() }")
    $r = PfRun 'tests\game\gamenet.ps1 -Instance 97' @('-ReachFile', $old)
    Check 'a map with no Builds table at all (a lane older than this nets.ps1): refused, "sync the lane first"' (Refused $r 'has no Builds table' 'sync the lane first') "exit $($r.Exit)"
    $r = PfRun 'tests\game\badline.ps1'
    Check 'a Builds line that does not read (''releas''): refused' (Refused $r 'does not read' 'write it as') "exit $($r.Exit)"
    $r = PfRun 'tests\game\ana.ps1 -NoBuild'
    Check 'a form its line refuses (''refuse if -NoBuild''): refused; without it the script runs' ((Refused $r 'reads a build no stamp describes' 'without that argument') -and (PfRun 'tests\game\ana.ps1').Exit -eq 0) "exit $($r.Exit)"
    # (1) a dirty tree
    PfPut 'core\a.cpp' "int a = 2;`n"
    $r = PfRun
    Check 'dirty tree (core/a.cpp uncommitted): refused before any slot or game, under 30 s, the fix named' (Refused $r 'uncommitted change\(s\) a net reads: core/a\.cpp' 'commit them') ("exit $($r.Exit), $([int]$r.Secs) s, ran=$($r.Ran)")
    $r = PfRun $pfAll @('-Plan')
    Check 'dirty tree: -Plan says the same and exits 1' ($r.Exit -eq 1 -and $r.Text -match 'STOP \(preflight\): 1 uncommitted' -and -not $r.Ran) "exit $($r.Exit)"
    $r = PfRun $pfAll @('-AllowDirty')
    Check 'dirty tree + -AllowDirty: runs, logged as not counting' ($r.Exit -eq 0 -and $r.Text -match 'PREFLIGHT OVERRIDDEN by -AllowDirty' -and $r.Text -match 'does NOT count' -and $r.Ran) "exit $($r.Exit)"
    & git -C $pf checkout -q -- core/a.cpp 2>$null; PfPut 'CHANGELOG.md' "log 2`n"
    $r = PfRun
    Check 'an uncommitted file that reaches no net (CHANGELOG.md) is not refused' ($r.Exit -eq 0 -and $r.Text -match 'PREFLIGHT ok') "exit $($r.Exit)"
    & git -C $pf checkout -q -- CHANGELOG.md 2>$null
    # (2) stale and dirty build stamps
    $c1 = PfHead; PfPut 'core\a.cpp' "int a = 3;`n"; Commit-In $pf 'c2 core'
    $r = PfRun
    Check 'stale build (stamp names the commit before a core change): refused, rebuild named' (Refused $r "the release build is stale: built from $c1" 'buildlock\.ps1" release') ("exit $($r.Exit), $([int]$r.Secs) s")
    Check 'stale build: the bench build too' ($r.Text -match "the bench build is stale" -and $r.Text -match 'buildlock\.ps1" bench')
    # a net that builds its own unless -NoBuild (launch_check.ps1's form): its usage comment's "-NoBuild" does not count, its call does
    $r = PfRun 'tests\game\selfbuild.ps1 -Instance 97'
    Check 'a self-building net (''release if -NoBuild'') without -NoBuild: no build check, it runs (a stale release does not matter)' ($r.Exit -eq 0 -and $r.Text -match 'PREFLIGHT ok' -and $r.Text -notmatch 'build is stale|dev build' -and $r.Ran) "exit $($r.Exit)"
    $r = PfRun 'tests\game\selfbuild.ps1 -Instance 97 -NoBuild'
    Check 'the same net with -NoBuild: the stale RELEASE build refused (never a dev build asked for)' ((Refused $r 'the release build is stale' 'buildlock\.ps1" release') -and $r.Text -notmatch 'dev build') "exit $($r.Exit)"
    $r = PfRun $pfAll @('-AllowDirty')
    Check 'stale build + -AllowDirty: runs, logged as not counting' ($r.Exit -eq 0 -and $r.Text -match 'does NOT count' -and $r.Ran) "exit $($r.Exit)"
    $c2 = PfHead; PfStamp 'release' $c2; PfStamp 'bench' $c2; PfPut 'CHANGELOG.md' "log 3`n"; Commit-In $pf 'c3 docs'
    $r = PfRun
    Check 'a commit after the build that changes no build input (CHANGELOG.md): the build still counts' ($r.Exit -eq 0 -and $r.Text -match "release build $c2 = HEAD's build inputs") "exit $($r.Exit)"
    PfPut 'build\release\build_info.txt' "$c2+dirty src:0b34a942 release $(Get-Date -Format s)`n"
    $r = PfRun
    Check 'a +dirty build stamp: refused' (Refused $r 'the release build is \+dirty' 'buildlock\.ps1" release') "exit $($r.Exit)"
    PfPut 'build\release\build_info.txt' "deadbeef src:clean release $(Get-Date -Format s)`n"
    $r = PfRun
    Check 'a stamp naming no commit of the checkout: refused' (Refused $r 'cannot be compared with HEAD' 'buildlock\.ps1" release') "exit $($r.Exit)"
    PfStamp 'release' (PfHead); (Get-Item -LiteralPath (Join-Path $pf 'build\release\FLvibed.dll')).LastWriteTimeUtc = [DateTime]::UtcNow.AddMinutes(10)
    $r = PfRun
    Check 'a binary newer than its stamp (built outside buildlock.ps1): refused' (Refused $r 'newer than its stamp' 'buildlock\.ps1" release') "exit $($r.Exit)"
    PfStamp 'release' (PfHead)
    # (3) a missing bench build
    [IO.File]::Delete((Join-Path $pf 'build\bench\flbench.exe'))
    $r = PfRun
    Check 'no build\bench\flbench.exe with bench_level1 -NoBuild planned: refused, the bench build named' (Refused $r 'no bench build' 'buildlock\.ps1" bench') "exit $($r.Exit), $([int]$r.Secs) s"
    $r = PfRun $pfAll @('-AllowDirty')
    Check 'a missing bench is not covered by -AllowDirty' ($r.Exit -eq 1 -and $r.Text -match '1 not covered by -AllowDirty' -and -not $r.Ran) "exit $($r.Exit)"
    $r = PfRun 'tests\game\gamenet.ps1 -Instance 97'
    Check 'no bench net planned: no bench build needed' ($r.Exit -eq 0 -and $r.Text -notmatch 'bench build') "exit $($r.Exit)"
    PfStamp 'bench' (PfHead)
    # (4) baselines. First the lane's own new recording (its script's hash changed since the branch point, main's file unchanged):
    # the truth, never "sync" (a sync does not bring it)
    & git -C $pf @tGit branch -q lane 2>$null; & git -C $pf checkout -q lane 2>$null
    PfPage (Sha 'v9'); Commit-In $pf 'the lane records its own'
    $r = PfRun
    Check 'the lane re-records its own baseline: refused, "-Baseline <file>" named, no "sync"' ((Refused $r 'records a new baseline' '-Baseline <that file>') -and $r.Text -notmatch 'sync') "exit $($r.Exit)"
    & git -C $pf reset -q --hard HEAD~1 2>$null; & git -C $pf checkout -q main 2>$null
    # then main re-records after the lane branched
    PfPage (Sha 'v2'); Commit-In $pf 'main re-records'; PfPut 'research\experience\pagecheck\baseline.txt' 'v2'
    & git -C $pf checkout -q lane 2>$null
    $r = PfRun
    Check 'a baseline main re-recorded since the lane branched: refused, "sync the lane first" named' (Refused $r 'BASELINE MOVED: main re-recorded' 'sync the lane first: .*lane\.ps1" sync pf') "exit $($r.Exit), $([int]$r.Secs) s"
    $r = PfRun 'tests\game\pagecheck.ps1 -Mode check -Instance 97 -Sizes a ;; tests\game\pagecheck.ps1 -Mode check -Instance 97 -Sizes b'
    Check 'two nets of one baseline (base_4k + base_hd): the STOP line once' ((Refused $r 'BASELINE MOVED' 'sync the lane first') -and ([regex]::Matches($r.Text, 'BASELINE MOVED')).Count -eq 1) "$(([regex]::Matches($r.Text, 'BASELINE MOVED')).Count) lines"
    $r = PfRun $pfAll @('-AllowDirty')
    Check 'a moved baseline is not covered by -AllowDirty' ($r.Exit -eq 1 -and -not $r.Ran) "exit $($r.Exit)"
    $r = PfRun 'tests\game\pagecheck.ps1 -Mode record -Instance 97'
    Check 'a record (not a check) is not held to the old hash' ($r.Exit -eq 0 -and $r.Text -notmatch 'BASELINE') "exit $($r.Exit)"
    PfPut 'research\experience\pagecheck\baseline.txt' 'v3'
    $r = PfRun
    Check 'a baseline no script records: refused as CHANGED (neither the lane''s nor main''s)' (Refused $r 'BASELINE CHANGED: .* neither' 'set \$BaselineSha256 on main') "exit $($r.Exit)"
    PfPut 'research\experience\pagecheck\baseline.txt' 'v2'; PfPage (Sha 'v9'); Commit-In $pf 'the lane records its own, main moved too'
    $r = PfRun
    Check 'the lane re-records while main re-recorded too: "-Baseline" and "sync first" both named' (Refused $r 'records a new baseline.*main re-recorded it too' '-Baseline <that file>.*sync first') "exit $($r.Exit)"
    # every test script of this checkout declares its build, and no line names a script that is gone (a new test cannot slip past)
    $realMap = Import-PowerShellDataFile (Join-Path $PSScriptRoot 'nets_reach.psd1')
    $tests = @(Get-ChildItem -LiteralPath (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'tests\game') -Filter *.ps1 -File | ForEach-Object { "tests\game\$($_.Name)" })
    $missing = @($tests | Where-Object { -not $realMap.Builds.ContainsKey($_) })
    $gone = @($realMap.Builds.Keys | Where-Object { -not (Test-Path -LiteralPath (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) $_)) })
    Check "every tests\game\*.ps1 ($($tests.Count)) has a Builds line in nets_reach.psd1" ($tests.Count -gt 0 -and -not $missing.Count) ($missing -join ', ')
    Check 'every Builds line names a script that exists' (-not $gone.Count) ($gone -join ', ')
    $badLines = @($realMap.Builds.Keys | Where-Object { @($realMap.Builds[$_]) | Where-Object { "$_" -notmatch '^(release|dev|bench|none|refuse)(\s+if\s+.+)?$' } })
    Check 'every Builds line reads' (-not $badLines.Count) ($badLines -join ', ')
    # the build inputs nets.ps1 compares are the ones buildlock.ps1 stamps
    # (the stamp's inputs live in tools\build\buildinfo.ps1 Get-FLBuildInputs; the DLL targets' default list; the bench adds tools/bench, which nets.ps1 adds itself)
    . (Join-Path $PSScriptRoot '..\build\buildinfo.ps1')
    $bl = (@(Get-FLBuildInputs 'release') | ForEach-Object { "'$_'" }) -join ', '
    $nl = ([regex]::Match((Get-Content -LiteralPath $nets -Raw), "\`$BuildInputs = @\(([^)]*)\)").Groups[1].Value).Trim()
    Check 'nets.ps1''s build inputs = buildinfo.ps1 Get-FLBuildInputs''s (what buildlock.ps1 stamps)' ($bl -and $bl -eq $nl) "$bl | $nl"
    # (6) New-FLRunDir (audit 156_): two runs in the same second get different folders, on different instances and on the same one
    . (Join-Path $PSScriptRoot 'harness\flrundir.ps1')
    $rp = Join-Path $base 'rundirs'; $at = Get-Date
    $d1 = New-FLRunDir -Parent $rp -Instance 9 -At $at; $d2 = New-FLRunDir -Parent $rp -Instance 11 -At $at
    $d3 = New-FLRunDir -Parent $rp -Instance 11 -At $at; $d4 = New-FLRunDir -Parent $rp -Instance 11 -At $at -Suffix '_t'
    Check 'run folders: same second, instances 9 and 11 -> two folders, the first keeps the plain stamp' (($d1 -ne $d2) -and (Split-Path $d1 -Leaf) -eq $at.ToString('yyyyMMdd_HHmmss') -and (Split-Path $d2 -Leaf) -match '_i11$') "$d1 | $d2"
    Check 'run folders: same second, same instance again -> a third, numbered folder' (($d3 -ne $d2) -and (Split-Path $d3 -Leaf) -match '_i11_2$') $d3
    Check 'run folders: all exist, distinct, and a suffix keeps the readable name' ((@($d1, $d2, $d3, $d4 | Select-Object -Unique).Count -eq 4) -and (Test-Path -LiteralPath $d3) -and (Split-Path $d4 -Leaf) -eq ($at.ToString('yyyyMMdd_HHmmss') + '_t'))
    $jobs = 1..6 | ForEach-Object { Start-ThreadJob -ScriptBlock { param($f, $rp, $at, $i) . $f; New-FLRunDir -Parent $rp -Instance $i -At $at } -ArgumentList (Join-Path $PSScriptRoot 'harness\flrundir.ps1'), (Join-Path $base 'race'), $at, 4 -ErrorAction SilentlyContinue }
    if ($jobs) { $res = @($jobs | Receive-Job -Wait -AutoRemoveJob); Check 'run folders: 6 simultaneous claims -> 6 distinct folders' (@($res | Select-Object -Unique).Count -eq 6) "$(@($res | Select-Object -Unique).Count) distinct" }
    # (7) Get-FLInstanceRefusal (tests\game\new_player.ps1's guard, 17 Nov 2026): no game, a fake environment folder with its own lanes.json,
    # a copy of ping.exe named Freelancer.exe under a fake Install\instances\97 for the running-game case
    Write-Host 'Get-FLInstanceRefusal (what new_player.ps1 checks before it moves a file):'
    . (Join-Path $PSScriptRoot 'fldata.ps1')
    $fe = Join-Path $base 'fakeenv'; $fmain = Join-Path $fe 'FLvibed'; $flane = Join-Path $fe 'FLvibed-lane-t'
    $null = [IO.Directory]::CreateDirectory((Join-Path $fe '.flvibed')); $null = [IO.Directory]::CreateDirectory($fmain); $null = [IO.Directory]::CreateDirectory($flane)
    $lj = Join-Path $fe '.flvibed\lanes.json'
    [IO.File]::WriteAllText($lj, (@{ lanes = @(@{ name = 't'; path = $flane; instance = '94' }, @{ name = 'o'; path = (Join-Path $fe 'FLvibed-lane-o'); instance = '95' }) } | ConvertTo-Json -Depth 4))
    $inst = Join-Path $base 'fakeinst'
    function ExeOf([string]$n) { Join-Path $inst "$n\Freelancer HD Edition\EXE" }
    function Why([string]$n, [string]$co = $fmain, [string]$lf = $lj, [switch]$Ign) { Get-FLInstanceRefusal -Instance $n -CheckoutRoot $co -InstancesRoot $inst -LanesFile $lf -IgnoreRecentLogs:$Ign }
    foreach ($n in '0', '1', '2', '3', '6', '06', '7', '22', 'v11nightly', 'hde_upstream', 'Vanilla11c', 'vanilla11c2', 'abc', '100', '') { Check "refused: instance '$n' (never the main install, 1 / 2 / 3 / 6 / 7 / 22, another named or a non-numeric one)" ([bool](Why $n)) }
    Check 'ok: instance 93 from main (an ordinary numbered instance, no game, no logs, no lane)' ((Why '93') -eq '')
    # the maintainer's instances in fldata.ps1 itself (19 Nov 2026): Get-FLInstallDir / New-FLInstance / Set-FLInstanceDisplay refuse
    # them whatever path the number took (a variable, a plan, flsweep -Parallel); nothing is created
    $envOld = $env:FLVIBED_INSTANCE
    try {
        foreach ($n in '1', '2', '3', '6', '06', '7', '22', 'v11nightly', 'V11NIGHTLY') {
            $env:FLVIBED_INSTANCE = $n; $r = try { Get-FLInstallDir; 'resolved' } catch { "$_" }
            Check "refused: Get-FLInstallDir with FLVIBED_INSTANCE=$n (the maintainer's)" ($r -match "the (owner|maintainer)'s") $r
        }
        foreach ($n in '5', '11', '21', '93', 'vanilla11') {
            $env:FLVIBED_INSTANCE = $n; $r = try { Get-FLInstallDir } catch { "$_" }
            Check "ok: Get-FLInstallDir with FLVIBED_INSTANCE=$n" ($r -like "*\Install\instances\$n\Freelancer HD Edition") $r
        }
    } finally { $env:FLVIBED_INSTANCE = $envOld }
    $r = try { New-FLInstance 6; 'made' } catch { "$_" }; Check 'refused: New-FLInstance 6 (before it makes anything)' ($r -match "the (owner|maintainer)'s") $r
    $r = try { Set-FLInstanceDisplay '22' 'borderless' '1280, 800'; 'set' } catch { "$_" }; Check 'refused: Set-FLInstanceDisplay 22' ($r -match "the (owner|maintainer)'s") $r
    # the prepared vanilla 1.1 installs (bundle 15 idea 1): admitted by name, and the lane guard holds for them as for a number
    Check 'ok: instance vanilla11c from main (a prepared vanilla 1.1 install, no game, no logs)' ((Why 'vanilla11c') -eq '')
    Check 'refused: instance vanilla11c from lane t (a lane uses only its own: 94)' ((Why 'vanilla11c' $flane) -match 'uses only its instance 94')
    # deploy.ps1 from a lane (17 Nov 2026): -LaneMayUseNamed admits the prepared vanilla installs, nothing else
    function WhyL([string]$n, [string]$lf = $lj) { Get-FLInstanceRefusal -Instance $n -CheckoutRoot $flane -InstancesRoot $inst -LanesFile $lf -LaneMayUseNamed }
    Check 'ok: vanilla11 from lane t with -LaneMayUseNamed (no game, no logs)' ((WhyL 'vanilla11') -eq '')
    Check 'refused: instance 95 (another lane''s number) from lane t even with -LaneMayUseNamed' ((WhyL '95') -match 'uses only its instance 94')
    foreach ($n in '1', '2', '3', '6', '7', '22', 'v11nightly', 'hde_upstream') { Check "refused: instance $n from lane t with -LaneMayUseNamed" ([bool](WhyL $n)) }
    $ljv = Join-Path $base 'lanes_vanilla.json'
    [IO.File]::WriteAllText($ljv, (@{ lanes = @(@{ name = 'v'; path = (Join-Path $fe 'FLvibed-lane-v'); instance = 'vanilla11' }) } | ConvertTo-Json -Depth 4))
    Check 'refused: instance vanilla11 from main while a lane reserves it' ((Why 'vanilla11' $fmain $ljv) -match 'reserved by lane v')
    Check 'refused: instance vanilla11 from lane t (-LaneMayUseNamed) while lane v reserves it' ((WhyL 'vanilla11' $ljv) -match 'reserved by lane v')
    $vexe = Join-Path $inst 'vanilla11c\Freelancer\EXE'; $null = [IO.Directory]::CreateDirectory($vexe)
    $null = [IO.Directory]::CreateDirectory((Join-Path $inst 'vanilla11c\Freelancer HD Edition\EXE')); [IO.File]::WriteAllText((Join-Path $inst 'vanilla11c\Freelancer HD Edition\EXE\FLController.log'), 'x')
    Check 'refused: a fresh game log on vanilla11c (under 30 min)' ((Why 'vanilla11c') -match 'under 30 min')
    Check 'refused: a fresh game log on vanilla11c from lane t (not the lane''s own logs)' ((WhyL 'vanilla11c') -match 'under 30 min')
    # Set-FLPerfSizeText (Set-FLInstanceDisplay's size= rewrite): each line keeps its own ending
    $crlf = "[Display]`r`nsize= 1280, 720`r`nfoo=1`r`n"; $lf1 = "[Display]`nsize= 1280, 720`nfoo=1`n"
    Check 'Set-FLPerfSizeText keeps CRLF line endings' ((Set-FLPerfSizeText $crlf '3840' '2160') -ceq "[Display]`r`nsize= 3840, 2160`r`nfoo=1`r`n")
    Check 'Set-FLPerfSizeText keeps LF line endings' ((Set-FLPerfSizeText $lf1 '3840' '2160') -ceq "[Display]`nsize= 3840, 2160`nfoo=1`n")
    Check 'Set-FLPerfSizeText: no size line -> $null' ($null -eq (Set-FLPerfSizeText "[Display]`r`nfoo=1`r`n" '1' '2'))
    Check 'refused: instance 95 from main (reserved by lane o)' ((Why '95') -match 'reserved by lane o')
    Check 'refused: instance 95 from lane t (another lane''s; a lane uses only its own)' ((Why '95' $flane) -match 'uses only its instance 94')
    $lj2 = Join-Path $base 'lanes_nolane.json'
    [IO.File]::WriteAllText($lj2, (@{ lanes = @(@{ name = 'o'; path = (Join-Path $fe 'FLvibed-lane-o'); instance = '95' }) } | ConvertTo-Json -Depth 4))
    Check 'refused: instance 95 from a lane that is not in the registry''s list (another checkout), reserved by lane o' ((Why '95' $flane $lj2) -match 'reserved by lane o')
    Check 'refused: instance 96 from lane t (a lane uses only its own: 94)' ((Why '96' $flane) -match 'uses only its instance 94')
    Check 'refused: instance 94 from main (lane t''s)' ((Why '94') -match 'reserved by lane t')
    Check 'ok: instance 94 from lane t itself (no game, no logs)' ((Why '94' $flane) -eq '')
    Check 'ok: an unreserved instance 96 from main (no game, no logs)' ((Why '96') -eq '')
    $bad = Join-Path $base 'bad_lanes.json'; [IO.File]::WriteAllText($bad, '{ not json')
    Check 'refused: an unreadable lanes.json (fails closed)' ((Why '96' $fmain $bad) -match 'does not parse')
    $null = [IO.Directory]::CreateDirectory((Join-Path (ExeOf '96') 'logs'))
    $lg = Join-Path (ExeOf '96') 'FLController.log'; [IO.File]::WriteAllText($lg, 'x')
    Check 'refused: a fresh game log on an unreserved instance (under 30 min)' ((Why '96') -match 'under 30 min')
    $la = Join-Path (ExeOf '96') 'logs\a.txt'; [IO.File]::WriteAllText($la, 'x')
    (Get-Item -LiteralPath $lg).LastWriteTime = (Get-Date).AddHours(-3)
    Check 'refused: a fresh log under EXE\logs too' ((Why '96') -match 'under 30 min')
    Check 'ok: -IgnoreRecentLogs (the maintainer''s word) passes the same instance' ((Why '96' $fmain $lj -Ign) -eq '')
    (Get-Item -LiteralPath $la).LastWriteTime = (Get-Date).AddHours(-3)
    Check 'ok: logs older than 30 min pass' ((Why '96') -eq '')
    $null = [IO.Directory]::CreateDirectory((Join-Path (ExeOf '94') 'logs')); [IO.File]::WriteAllText((Join-Path (ExeOf '94') 'FLController.log'), 'x')
    Check 'ok: a fresh log on lane t''s own instance (its own logs) passes from lane t' ((Why '94' $flane) -eq '')
    $gexe = Join-Path $base 'Install\instances\97\Freelancer HD Edition\EXE\Freelancer.exe'
    $null = [IO.Directory]::CreateDirectory((Split-Path $gexe)); [IO.File]::Copy((Join-Path $env:SystemRoot 'System32\PING.EXE'), $gexe)
    $gp = Start-Process -FilePath $gexe -ArgumentList '-n 60 127.0.0.1' -WindowStyle Hidden -PassThru
    try {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        # a process can be listed before its ExecutablePath is: wait for the path, which the refusal matches on (17 Nov 2026: 2 of 20 loop runs failed here)
        while (-not (Get-CimInstance Win32_Process -Filter "ProcessId=$($gp.Id)").ExecutablePath -and $sw.Elapsed.TotalSeconds -lt 10) { Start-Sleep -Milliseconds 100 }
        $w97 = Why '97'
        Check 'refused: a Freelancer.exe running from another checkout''s Install\instances\97' ($w97 -match "a game runs on instance 97 \(pid $($gp.Id)") $w97
        $w97b = Why '97' $fmain $lj -Ign
        Check 'refused: the running game even with -IgnoreRecentLogs' ($w97b -match 'a game runs') $w97b
        # (never "-eq ''": another lane's real game may run on instance 9 right now, which is a true refusal of 9 and not this test's business: 17 Nov 2026,
        # 17 of 20 loop runs failed here while a lane tested on instance 9. The boundary is that OUR game on 97 is not named for 9 or 98.)
        $w98 = Why '98'; $w9 = Why '9'
        Check 'ok: a game on 97 does not block 9 or 98 (path boundary)' (($w98 -notmatch "pid $($gp.Id)\b") -and ($w9 -notmatch "pid $($gp.Id)\b") -and ($w98 -eq '')) "$w98 | $w9"
        # a prepared install's game runs from its `Freelancer` folder (the `Freelancer HD Edition` name is a junction to it)
        $vg = Join-Path $base 'Install\instances\vanilla11\Freelancer\EXE\Freelancer.exe'
        $null = [IO.Directory]::CreateDirectory((Split-Path $vg)); [IO.File]::Copy((Join-Path $env:SystemRoot 'System32\PING.EXE'), $vg)
        $vp = Start-Process -FilePath $vg -ArgumentList '-n 60 127.0.0.1' -WindowStyle Hidden -PassThru
        try {
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while (-not (Get-CimInstance Win32_Process -Filter "ProcessId=$($vp.Id)").ExecutablePath -and $sw.Elapsed.TotalSeconds -lt 10) { Start-Sleep -Milliseconds 100 }
            $wv = Why 'vanilla11' $fmain $lj -Ign
            Check 'refused: a Freelancer.exe running from Install\instances\vanilla11\Freelancer (the prepared install''s own folder)' ($wv -match "a game runs on instance vanilla11 \(pid $($vp.Id)") $wv
        } finally { if (-not $vp.HasExited) { Stop-Process -Id $vp.Id -Force } }
    } finally { if (-not $gp.HasExited) { Stop-Process -Id $gp.Id -Force } }
    # -Owed (the merge gate of 3 Dec 2026): the batch of the owed nets on main's tip; passed rows cleared, a failure names its bisect
    # range, a flake and a row whose commit is not on main stay owed; a throw-away state folder (FLVIBED_STATE_DIR), never the real ledger
    Write-Host 'nets.ps1 -Owed (the owed ledger batch):'
    $ost = Join-Path $base 'owedstate'; $null = [IO.Directory]::CreateDirectory($ost); $env:FLVIBED_STATE_DIR = $ost
    try {
        $oMap = Join-Path $base 'owed_reach.psd1'
        [IO.File]::WriteAllText($oMap, "@{ Nets = @{ o_ok = 'tests\ok.ps1'; o_bad = 'tests\bad.ps1'; o_flaky = 'tests\flaky.ps1 -Tag o' }; Groups = @(@('o_ok', 'o_bad'), @('o_flaky')); Aliases = @{}; Rules = @(); Builds = @{ 'tests\ok.ps1' = 'none'; 'tests\bad.ps1' = 'none'; 'tests\flaky.ps1' = 'none' } }")
        $oh = "$(& git -C $lane rev-parse HEAD)".Trim(); $ob = "$(& git -C $lane rev-parse HEAD~1)".Trim(); $gone = 'a' * 40
        $led = Join-Path $ost 'nets_owed.tsv'
        [IO.File]::WriteAllText($led, "time`tlane`tcommit`tbase`tnet`r`nt1`tla`t$ob`t$ob`to_ok`r`nt1`tla`t$ob`t$ob`to_bad`r`nt2`tlb`t$oh`t$ob`to_ok`r`nt2`tlb`t$oh`t$ob`to_flaky`r`nt3`tlc`t$gone`t$oh`to_ok`r`nt4`tld`t$oh`t$ob`to_retired`r`n")
        $lo = Join-Path $base 'owed.log'
        $o = (& $pwshExe -NoProfile -NonInteractive -File $nets -Lane $lane -Owed -Out $lo -SlotDir $slots -MaxGames 1 -PollSec 1 -NoLooseCheck -ReachFile $oMap -FlakeLog (Join-Path $base 'owed_flakes.tsv') *>&1 | Out-String); $ec = $LASTEXITCODE
        $t = Log-Of $lo; $left = @([IO.File]::ReadAllLines($led) | Select-Object -Skip 1)
        $done = Join-Path $ost 'nets_owed_done.tsv'; $dl = @(if (Test-Path $done) { [IO.File]::ReadAllLines($done) | Select-Object -Skip 1 })
        Check '-Owed: a real failure makes the run exit 1' ($ec -eq 1) "exit $ec"
        Check '-Owed: the row whose commit is not on main is named and not run' ($t -match "OWED, NOT RUN: o_ok of lane lc aaaaaaaa")
        Check '-Owed: the passed net''s rows on main leave the ledger, into nets_owed_done.tsv (2)' (-not @($left | Where-Object { $_ -match "`to_ok$" -and $_ -notmatch $gone }).Count -and $dl.Count -eq 2 -and $t -match 'OWED, PASSED: o_ok') ($left -join ' | ')
        Check '-Owed: the failed net stays owed and names its first owed range to bisect' (@($left | Where-Object { $_ -match "`to_bad$" }).Count -eq 1 -and $t -match "OWED, FAILED: o_bad .*BISECT the first owed range $($ob.Substring(0, 8))\.\.$($oh.Substring(0, 8))")
        Check '-Owed: a flake stays owed (never a pass)' (@($left | Where-Object { $_ -match "`to_flaky$" }).Count -eq 1 -and $t -match 'OWED, FLAKE: o_flaky')
        Check '-Owed: the row not on main stays' (@($left | Where-Object { $_ -match $gone }).Count -eq 1)
        Check '-Owed: a net the map no longer runs is named, stays owed, the rest still ran (two groups: the child path)' ($t -match 'OWED, NO COMMAND: o_retired' -and @($left | Where-Object { $_ -match "`to_retired$" }).Count -eq 1 -and $t -match 'NETS DONE: 2 groups')
        [IO.File]::WriteAllText($led, "time`tlane`tcommit`tbase`tnet`r`n")
        $o = (& $pwshExe -NoProfile -NonInteractive -File $nets -Lane $lane -Owed -Out (Join-Path $base 'owed2.log') -SlotDir $slots -NoLooseCheck -ReachFile $oMap *>&1 | Out-String); $ec = $LASTEXITCODE
        Check '-Owed: an empty ledger runs nothing, exit 0' ($ec -eq 0 -and $o -match 'NETS DONE: nothing owed') "exit $ec"
        # "docs don't void" (4 Dec 2026): main moves DURING the run (tests\mv.ps1 commits the file env MV_FILE into the lane): a docs-only move
        # still clears the pass, a code move (or a docs + code one) leaves the rows owed
        $mvMap = Join-Path $base 'owed_mv_reach.psd1'
        [IO.File]::WriteAllText($mvMap, "@{ Nets = @{ o_mv = 'tests\mv.ps1' }; Groups = @(@('o_mv')); Aliases = @{}; Rules = @(@{ Globs = @('docs/*.md'); Nets = @() }); Builds = @{ 'tests\mv.ps1' = 'none' } }")
        Put 'mv.ps1' "foreach (`$f in (`$env:MV_FILE -split ',')) { `$d = Join-Path (Split-Path `$PSScriptRoot -Parent) (Split-Path `$f -Parent); [void][IO.Directory]::CreateDirectory(`$d); Set-Content -LiteralPath (Join-Path (Split-Path `$PSScriptRoot -Parent) `$f) -Value `"moved `$(Get-Random)`" }; git -C (Split-Path `$PSScriptRoot -Parent) add -A 2>`$null; git -C (Split-Path `$PSScriptRoot -Parent) -c core.hooksPath= -c user.name=t -c user.email=`$env:MV_MAIL commit -q -m mv 2>`$null; exit 0"
        $env:MV_MAIL = 't' + [char]64 + 'selftest.invalid'
        Commit-In $lane 'mv script'
        foreach ($case in @(@('docs', 'docs/note.md', $true), @('docs + code', 'docs/note.md,core/x.cpp', $false), @('code', 'core/y.cpp', $false))) {
            $env:MV_FILE = $case[1]; $mh = "$(& git -C $lane rev-parse HEAD)".Trim()
            [IO.File]::WriteAllText($led, "time`tlane`tcommit`tbase`tnet`r`nt9`tlm`t$mh`t$mh`to_mv`r`n")
            $ml = Join-Path $base "owed_mv_$($case[0] -replace '\W', '_').log"
            $o = (& $pwshExe -NoProfile -NonInteractive -File $nets -Lane $lane -Owed -Out $ml -SlotDir $slots -MaxGames 1 -PollSec 1 -NoLooseCheck -ReachFile $mvMap -FlakeLog (Join-Path $base 'owed_flakes.tsv') *>&1 | Out-String); $ec = $LASTEXITCODE
            $left = @([IO.File]::ReadAllLines($led) | Select-Object -Skip 1 | Where-Object { $_ })
            $mvd = "$(& git -C $lane rev-parse HEAD)".Trim() -ne $mh
            if ($case[2]) { Check "-Owed: main moved by $($case[0]) commits only during the run: the pass clears its row" ($mvd -and -not $left.Count -and $o -match 'OWED, PASSED: o_mv' -and $o -match 'the pass stands') "moved $mvd, left $($left.Count), exit $ec" }
            else { Check "-Owed: main moved by $($case[0]) commits during the run: the row stays owed" ($mvd -and $left.Count -eq 1 -and $o -match "OWED: nothing cleared: main's tip moved during the run.*code changed after the tip") "moved $mvd, left $($left.Count), exit $ec" }
        }
        Remove-Item Env:MV_FILE, Env:MV_MAIL -ErrorAction SilentlyContinue
        & git -C $lane @tGit checkout -q -b side 2>$null
        $o = (& $pwshExe -NoProfile -NonInteractive -File $nets -Lane $lane -Owed -Out (Join-Path $base 'owed3.log') -SlotDir $slots -NoLooseCheck -ReachFile $oMap *>&1 | Out-String); $ec = $LASTEXITCODE
        & git -C $lane @tGit checkout -q main 2>$null
        Check '-Owed: refused off main (main''s tip only)' ($ec -eq 1 -and $o -match "STOP: -Owed runs on main's tip") "exit $ec"
    } finally { Remove-Item Env:FLVIBED_STATE_DIR -ErrorAction SilentlyContinue }
    # the net itself: refuses before it makes a run folder or reads a zip (instance 1, a named one, and a non-number: no game, nothing moved)
    $runs = Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'research\experience\runs\new_player'
    $nRuns = if (Test-Path -LiteralPath $runs) { @(Get-ChildItem -LiteralPath $runs).Count } else { 0 }
    foreach ($n in '1', 'v11nightly', 'abc') {
        $o = (& $pwshExe -NoProfile -NonInteractive -File (Join-Path $PSScriptRoot '..\..\tests\game\new_player.ps1') -Instance $n *>&1 | Out-String); $ec = $LASTEXITCODE
        # (the maintainer's 1 / v11nightly: fldata.ps1's load refuses them first, 19 Nov 2026 - before Get-FLInstanceRefusal is asked)
        Check "new_player.ps1 -Instance $n : exit 1, REFUSED, nothing touched" ($ec -eq 1 -and $o -match "REFUSED, nothing touched|is the (owner|maintainer)'s \(1 / 2 / 3") "exit $ec; $($o.Trim())"
    }
    $nRuns2 = if (Test-Path -LiteralPath $runs) { @(Get-ChildItem -LiteralPath $runs).Count } else { 0 }
    Check 'new_player.ps1 refusals made no run folder' ($nRuns2 -eq $nRuns)
} finally {
    foreach ($q in $p, $a, $b) { if ($q -and -not $q.HasExited) { Stop-Process -Id $q.Id -Force } }
    Start-Sleep -Milliseconds 300
    # (git writes its objects read-only: clear that first, or the delete stops at the first one)
    Get-ChildItem -LiteralPath $base -Recurse -Force -File -ErrorAction SilentlyContinue | Where-Object { $_.IsReadOnly } | ForEach-Object { $_.IsReadOnly = $false }
    try { [IO.Directory]::Delete($base, $true) } catch { Write-Host "  (temp folder $base not removed: $($_.Exception.Message))" }
}
if ($fails) { Write-Host "nets_selftest: $fails FAILED"; exit 1 }
Write-Host 'nets_selftest: PASS'
exit 0
