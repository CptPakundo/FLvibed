# The design bench's level 1 (audit 71b section 5, B5a): every recorded frame of the fixture runs is replayed by the bench
# with no game (`flbench replay`, tools\bench\replay.*: Step and Draw from the record, the host's answers from its
# tape) and the bench's display list is compared with the game's list beside the record: vertex counts per layer and
# mark, texture names, colours, positions within 0.01 px, the layers' fingerprints, the font sets' prints, the hotspots
# and Step's state. No game is started. Since 27 Nov 2026 (the owner: "Too many checks") the comparison with the recordings and
# the sweep's new findings are SHOWN, never a failing check; since 2 Dec 2026 HUD 2's drawing budgets FAIL (the maintainer: "Yes,
# budgets fail", docs\OWNER_WORDS.md; it replaced the 27 Nov word that the cost never fails). Exit 0 unless something could not
# run or judge: a replay or cost that failed (5), a state, preset or part over its budget or without one (4), the fields
# lint's finding (its code), or 1 (no build, no fixture, a judge's selftest). Crossings of the flight HUD's
# elements are judged by tests\unit\h2_frame_test.cpp and h2_house_test.cpp, its boxes' scale by `flbench core`'s box gate;
# nothing holds its area under a ceiling.
#   tests\game\bench_level1.ps1 [-NoBuild] [-Runs b4b_run1,...] [-Install <game folder>] [-Out <folder>] [-KeepLists]
# A run keeps its reports; the bench's lists only of the records not equal bit for bit (-KeepLists: every one, flbench replay
# --lists): the shared store's cap took pictures to make room for them (the maintainer, 3 Dec 2026, unit STORESLIM).
# The fixtures: research\experience\bench\record\<run> (tests\game\bench_record.ps1 makes them, one game start per size: the
# 25 simulated states, pad and K&M, 1280x800 and 3840x2160, with no 3D view, so no under pass: B4b's finding F2); the two
# verify_b4b_reload_* runs are live flight with a station targeted, 12 of their 15 frames with the under pass. A
# fixture shows what the game drew with the HUD 2 code of its build: after a change to what the flight HUD draws, record
# again (bench_record.ps1) before trusting a difference.
param(
    [switch]$NoBuild,
    # (rc047_run1: recorded 14 Nov 2026 on 0.4.7's candidate, after the rule that faded-out prompts hold no room changed
    # Step's state in the older runs b4b_run1 / b4b_run2 / b4b_sync_ef2f0afc; their drawn passes stayed equal)
    # (rc048_run2: recorded 17 Nov 2026 on main 268c98a1 for 0.4.8's NPC icons, 200 of 200 equal. 0.4.8's records carry the
    # target's archetype (frame_state t_arch), so rc047_run1 and the two live verify_b4b_reload_* runs no longer read; the live
    # runs, the only frames with the under pass, are left out until they are recorded again. rc048_run1, the first take of
    # the same day, had 12 of its 100 3840x2160 records drawn with the weapon list's text 0.01-0.06 px off the replay; a
    # second take of those states and the whole rc048_run2 replayed equal: a recording-time difference, not the code's)
    # (rc049_run2: recorded 19 Nov 2026 on main 97892854 after the holdfix merge (a hold prompt keeps HOLD: DOCK moves to the
    # right lane in pad cruise, so rc048_run2's pad_cruise frames held the old layout), 200 of 200 equal. rc049_run1, the
    # first take, had pad_alertlist 3840x2160's text 0.01-0.06 px off the replay: the same recording-time difference)
    # (the cause, bench U0, audit 276_: the text-fit cache, core\game\textfit.h, keyed its sizes and boxes to 1/8 px and
    # answered a frame with the size and cut an earlier frame had met at a nearby size or box: a text drawn up to 1/16 px
    # off, or scrolled as cut where it fit - the 7 records at 5:4 of audit 257_ whose Draw asked a marquee clock the replay
    # never asked. Keyed exactly since then; the takes above were made before. Since U0 the older runs read again as
    # PARTIAL (flbench exit 6: the members added since at their defaults, compared, never judged equal), so they stay out
    # of the default list: -Runs rc047_run1,verify_b4b_reload_184340,verify_b4b_reload_191825 shows them)
    # (ud_run1: recorded 29 Nov 2026 on lane ud b8161026 for U-D's contract (FrameIn's reticle / threat facts, required), so
    # rc049_run2 reads as PARTIAL since: the 25 states x pad, K&M x 1280x800, 3840x2160 plus bench_record -Variants arch,
    # scale80, scale130, groups2; 456 of 456 equal, bit for bit; ud_run2_arch: the same procedure on 3 Dec 2026, lane
    # archlimits 567f57026, the arch drawn live (ud_run1's 50 arch states had it off), the default since: -Runs ud_run1 shows the old)
    [string[]]$Runs = @('ud_run2_arch'),
    [string]$Install = '',
    [string]$RecordRoot = '',   # a lane-local folder holding the <run> folders (default: research\experience\bench\record, shared by every lane)
    [string]$Out = '',
    [switch]$KeepLists
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Install) { $Install = Join-Path $root 'Install\Freelancer HD Edition' }
if (-not $Out) { $Out = Join-Path $root ('research\experience\bench\level1\' + (Get-Date -Format 'yyyyMMdd_HHmmss')) }
$ownRecords = [bool]$RecordRoot
if (-not $RecordRoot) { $RecordRoot = Join-Path $root 'research\experience\bench\record' }
if (-not $NoBuild) {
    & (Join-Path $root 'tools\build\buildlock.ps1') bench | Out-Null
    if ($LASTEXITCODE -ne 0) { Write-Output "bench_level1: the bench did not build (exit $LASTEXITCODE)"; exit 1 }
}
$exe = Join-Path $root 'build\bench\flbench.exe'
if (-not (Test-Path $exe)) { Write-Output "bench_level1: no $exe (build.cmd bench)"; exit 1 }
$worst = 0
# (flbench's 6, partial records and nothing worse, ranks under every fault: a run that failed is never hidden by one that
# could not be judged; neither is a pass)
function Get-Worse([int]$a, [int]$b) { $r = { param($c) if ($c -eq 6) { 0.5 } else { $c } }; if ((& $r $b) -gt (& $r $a)) { $b } else { $a } }
foreach ($run in $Runs) {
    $folder = Join-Path $RecordRoot $run
    if (-not (Test-Path $folder)) { Write-Output "bench_level1: no fixture run $folder"; exit 1 }
    $o = Join-Path $Out $run
    New-Item -ItemType Directory -Force $o | Out-Null
    $lines = & $exe replay --install $Install --out $o --lists $(if ($KeepLists) { 'all' } else { 'differing' }) --brief $folder 2>&1
    $code = $LASTEXITCODE
    $lines | Where-Object { $_ -notmatch '^EQUAL ' } | ForEach-Object { "  $_" }
    # (the comparison with the stored recordings is shown, never a failing check: the owner, 27 Nov 2026, "I don't like the idea of
    # stored game recordings for the bench" and "Too many checks". A list or font that differs (3, 4) or partial records (6) are
    # printed; a replay that fails (5) or no build / fixture (1) still fails)
    $shown = $code -in 3, 4, 6
    Write-Output "bench_level1: $run exit $code$(if ($shown) { ', shown, not a check' }) (report $o\level1.txt)"
    if (-not $shown) { $worst = Get-Worse $worst $code }
}
# HUD 2's drawing budgets (the gate; the maintainer, 2 Dec 2026, "Yes, budgets fail": per-part budgets on the bench, which no PC
# load moves; in-game timings stay report-only): draw calls, vertices, blended area, glyph lookups and heap allocations per
# recorded state, preset and part (and the arch's), against tools\bench\cost_limits.tsv, over the records that
# file names itself ("# records:", not -Runs: the budgets hold for the records they were taken over). A state over its row or
# without one FAILS (flbench cost exit 4), a partial record cannot judge (6), a record that does not read fails (5). A budget
# is raised only by `flbench cost --retake --who <name> --why <reason>` (tools\bench\README.md "Budgets").
$folders = @($Runs | ForEach-Object { Join-Path $RecordRoot $_ }) # (an array: one string would splat by characters)
$costLines = & $exe cost --install $Install --budgets (Join-Path $root 'tools\bench\cost_limits.tsv') --out (Join-Path $Out 'cost.txt') $(if ($ownRecords) { $folders }) 2>&1
$code = $LASTEXITCODE
$costLines | Where-Object { $_ -match '^(OVER|NO BUDGET|FAILED|PARTIAL|STALE)|^cost: |^flbench' } | Select-Object -First 40 | ForEach-Object { "  $_" }
Write-Output "bench_level1: budgets exit $code$(if ($code -eq 4) { ': OVER BUDGET (a failing check since 2 Dec 2026)' }) (report $Out\cost.txt)"
$worst = Get-Worse $worst $code
# Any state (audit 321_ B5): every field of the fixture records within its range (flbench fields --lint, state_ranges.tsv), and
# the sweep (shapes x forms x longest texts and the generators) against its baseline (tools\bench\sweep_baseline.tsv, which
# names its own records: exit 4 a new finding)
$fieldLines = & $exe fields --lint $folders 2>&1
$code = $LASTEXITCODE
$fieldLines | Where-Object { $_ -match '^(NO RANGE|INVALID|KIND|STALE|RANGES|fields:)' } | ForEach-Object { "  $_" }
Write-Output "bench_level1: fields lint exit $code"
$worst = Get-Worse $worst $code
$sweepLines = & $exe sweep --install $Install --baseline (Join-Path $root 'tools\bench\sweep_baseline.tsv') --out (Join-Path $Out 'sweep.txt') 2>&1
$code = $LASTEXITCODE
$sweepLines | Where-Object { $_ -match '^(NEW|FAILED|RED|GREEN|# flbench sweep)' } | Select-Object -First 30 | ForEach-Object { "  $_" }
# (new findings against the sweep's baseline (4) are shown, never a failing check: the owner, 27 Nov 2026; a sweep that fails to
# run still fails)
Write-Output "bench_level1: sweep exit $code$(if ($code -eq 4) { ', new findings shown, not a check' }) (report $Out\sweep.txt)"
if ($code -ne 4) { $worst = Get-Worse $worst $code }
$py = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
# The parts judge's own tests (tools\bench\classic\parts_judge.py, gap list unit 5): a frame made in the test, no game, no build; a
# judge that judges wrongly fails (1)
$partsLines = & $py -I (Join-Path $root 'tools\bench\classic\parts_judge.py') --selftest 2>&1
$code = $LASTEXITCODE
$partsLines | Where-Object { "$_" -match '^(FAIL|parts_judge)' } | ForEach-Object { "  $_" }
Write-Output "bench_level1: parts judge selftest exit $code"
if ($code -ne 0) { $worst = Get-Worse $worst 1 }
# The whole-frame judge's own tests (tools\bench\classic\frame_compare.py: the pixels under a replayed draw left out, counted;
# an element with none left not proven): a made frame, no game, no build
$frameLines = & $py -I (Join-Path $root 'tools\bench\classic\frame_compare.py') --selftest 2>&1
$code = $LASTEXITCODE
$frameLines | Where-Object { "$_" -match '^(FAIL|frame_compare)' } | ForEach-Object { "  $_" }
Write-Output "bench_level1: frame judge selftest exit $code"
if ($code -ne 0) { $worst = Get-Worse $worst 1 }
Write-Output $(if ($worst -eq 0) { 'bench_level1: PASS' } elseif ($worst -eq 6) { 'bench_level1: CANNOT JUDGE (6: partial records only)' } else { "bench_level1: FAIL ($worst)" })
exit $worst
