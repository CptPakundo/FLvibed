# Testing FLvibed: how to

The rules are in `..\..\CONTRIBUTING.md` section 7 (the words used: section 4); this page is the how-to and wins nowhere
against them. The harness functions: `harness\README.md`; the mission runbooks: `docs\game\missions\`; the speedrun method:
`docs\design\speedrun.md`. Every tool here has its row in `tools\README.md` and its usage in its own header.

## 1. The no-games mode
The rule: `CONTRIBUTING.md` section 7 "Games" (the optional local file `<root>\.flvibed\no_games.flag`). How it holds: every start path refuses before it touches anything
(`nogames.ps1` `Assert-FLGamesAllowed`: `deploy.ps1` but `-NoStart`, the bench's engine units, `tools\setup\round_trip.ps1`,
`mptest`'s server and launcher; `nets.ps1` stops a plan with a game net before its preflight), and the AI layer's hook
guard refuses the command first. Proof of coverage: `nogames_selftest.ps1`. The one exception, the flag's `EXCEPTION`
line: `flbench prove <folder>` (its game half `tools\bench\classic\prove_game.ps1`), the bench's worlds (`tools\bench\engine\world.ps1`;
both only when flbench.exe started them) and tools\bench\takeover.ps1 (to be written) start games through the same check; so does `smoke.ps1` (the purpose `smoke-test`,
25 Nov 2026: one background game, one check, the instance given back) when the line names it.

## 2. Build and deploy
- Build only through the lock: `tools\build\buildlock.ps1 <target>` (one build at a time per checkout; it stamps
  `build\<config>\build_info.txt` with what the build was made from). Targets: `dev` (default: `FLvibed.dll` with every
  module's host part + `FLvibedLogic.dll`, every module's logic, hot-reloadable), `release` (`FLvibed.dll` alone, what
  players get), `impl` (the logic only), `test` / `testasan` / `testubsan` (the host-free unit tests), `sigtool`,
  `analyze`, `setup`.
- `deploy.ps1` (PowerShell, full path): builds, writes `dacom.ini` and `FLvibed.ini`, copies the subtitle data, then
  hot-reloads (game running, DLL unchanged) or starts the game, skipping each startup movie natively. `-Background`
  (always, for a test game: windowed, muted, never taking focus), `-Release`, `-Instance <n>`, `-Save <file>`, `-NoStart`.
  It keeps the save folder under the load screen's 256-save limit (the oldest go to `SAVE\overflow`, never deleted).
- A background start never takes the screen: a mod's `patches.ini` byte 0x1B16CC = 1 is exclusive fullscreen whatever its
  comment says; deploy refuses it.
- A game in front runs no frames while another window has focus, so `Send-FL` times out with the game healthy: read
  what a player's run needs from its log. One client on the debug channel at a time.
- **Controller input without a device**: the virtual pad (`Set-FLPad`, focus-free) and the device-layer test pads
  (`Set-FLDevPad`: XInput slots from shared memory - slot scan, hot-plug, the focus gate, glyph family, rumble). A test
  game leaves the machine's own pad alone (`FLVIBED_BACKGROUND`).
- **Windows 7**: `tools\build\win7_check.ps1` (run by `package.ps1` and `drift_check`) looks every import of the release
  DLL, the setup and the server plugin up in the real Windows 7 SP1 export tables.
- **Before a game is spent on a script**: `test_lint.ps1` resolves its harness calls and parameters (in `drift_check`).
- **Session end**: `drift_check.ps1` (docs, links, lints, the ratchets in `docs\data\ratchets.tsv`).

## 3. The nets (in-game checks) and what a change needs
- **The map**: `nets_reach.psd1` maps every tracked path to the nets it can affect (`Verify` lists, the `Builds` each
  script needs). An unmapped path stops the merge: write its line in the commit that adds the path. Check it with
  `nets_reach_check.ps1`; `nets.ps1 -Changed -Plan` shows what a diff reaches. **Retiring a net** (the maintainer's word
  first): delete it from the lane map's `Nets`, `Groups`, `Aliases` and rules and name it in the map's `Retired = @{ <net> = '<reason>' }`
  table. Only a net named there with a reason, and gone from `Nets`, may be missing from the lane's map while the base's map
  still names it (`nets.ps1` leaves it out of the reach and says RETIRED); any other missing net is a STOP, as before. Its rows
  in `nets_owed.tsv` stay owed (OWED, NO COMMAND) until the maintainer clears them by hand. Main's `nets.ps1` must hold this
  support before the retiring lane merges.
- **One command, never polled**: `nets.ps1 -Lane <lane> -Run "tests\game\a.ps1 -Instance <n> ;; tests\game\b.ps1 ..."`, or
  `-Changed [-Verify]`, in the background; it waits for a game slot inside the script (four slot locks in the shared git
  folder) and writes `<lane>\scratch\nets_<stamp>.log` (run on the main checkout: `..\.flvibed\logs\`). Narrow with `-Pages`, `-Sizes`, `-Forms`, `-Row`.
- **A run that cannot count never starts**: the preflight refuses, in seconds, an uncommitted change a net reads, a stale or
  dirty build, a missing bench, a moved baseline; it names the fix. `-AllowDirty` is for your own iteration and never counts.
- **The gate pool**: with no `-Instance`, game groups borrow instances 41-44 (`gatepool.ps1`: leased per slot, given back
  byte for byte); never name a pool instance yourself. Game-free nets run beside them.
- **The alone retry**: a net that failed runs once more alone: passed alone = a FLAKE (named, never a pass; a second
  within 7 days fails), failed again = a failure.
- **What a diff needs** (the rules: `CONTRIBUTING.md` section 7 "Test runs", the three tiers of 27 Nov 2026; the maintainer,
  22 Nov 2026: "No more full nets runs"):
  0. Every change: `lane.ps1 verify` (the unit tests once, the build of what changed, the lints, the decisions); documents only:
     nothing but the commit hooks. The subject run (`-Changed -Verify`) leaves out the map's `NotPerChange` nets: the unit
     tests (verify ran them), `unit_asan`, `unit_ubsan` and `analyze` (the release steps).
  1. Bench-only diffs (HUD 2's game-free core by `module_lint.py`'s list, page views, layout headers, presets,
     `tools\bench\`): the unit tests and `bench_level1` (its recordings' comparison and sweep findings shown, never failing;
     HUD 2's drawing budgets fail, 2 Dec). No game.
  2. Diffs reaching the game: only the nets of the screens they touch, the pages at 1280x800 only (the other size is judged
     on the bench).
  3. Host-blind causes keep their named net: hooks and exe addresses, the loader, device loss and Reset, the pad device
     layer, the server plugin.
  4. An unmapped path stops the merge (`lane.ps1 merge` / `train` refuse it by name).
  5. The merge gate (4 Dec 2026, `CONTRIBUTING.md` "Test runs": verify only): the author may run the subject set's BENCH nets
     (`nets.ps1 -Lane <l> -Changed -Verify -BenchOnly`, no game) on the final tip (optional); a pass is recorded in
     `<lane>\.lane\nets\` and survives a rebase onto main. Merge writes every subject net (bench and game) no record covers as owed (one row
     per net in nets_owed.tsv in the local state: time, lane, commit, base, net) before main moves. The lead runs them in a batch on
     main, `nets.ps1 -Lane <main> -Owed` (`-Plan` shows it), before a release or on the maintainer's word: a passed net's
     rows go to nets_owed_done.tsv beside it, a flake stays owed, a failure prints `OWED, FAILED: <net> ... BISECT <base>..<tip>`.
     The verifier never repeats the author's run; it adds its own probes.
     `lane.ps1 verify` runs no net (the unit tests, the release DLL and / or bench build, the lints; a proof-pair hint when
     the diff changes what reaches the graphics card).
  6. Before a release: one in-game pass in the release build, and the slow checks (`/analyze`, the sanitizer builds, the
     full unit tests; `CONTRIBUTING.md` section 8 "Release" step 2). The full gate and the wide set (`-Changed` alone, the union of
     every lane's reach) run only to prepare the bench takeover, or on the maintainer's word.
  7. **A waiver** (the maintainer, 22 Nov 2026): a change whose shipped code is provably inert unless a test-only switch is on
     (kind `inert`), or a provably equal mechanical swap (kind `equal-swap`, with its swap table and the unit test that
     proves equality), may merge on ONE short check instead of its subject nets. The driver records it in
     `<lane>\.lane\waivers\<name>.json` (tip, nets waived, reason, proof, the short check's passing nets.ps1 log, who
     decided); `lane.ps1` `Test-Waiver` holds the format and merge refuses an incomplete one. Never for the verify marker,
     the lints, an unmapped path or `-Wide`.
- Main moved only in files the lane does not touch: `lane.ps1 merge` rebases the lane itself and carries its marker (no
  new sync or verify); a shared file still needs `sync` and `verify`.
- Trains (`lane.ps1 train`) merge several READY lanes on one verdict; a failure is bisected and a lane named only where it
  fails twice with it and passes without it. Mechanics in `lane.ps1`'s header.

### The named nets (each script's header has its states and options)
| Net | After a change to |
|---|---|
| `tests\game\nn_pages.ps1 -Instance <n>` | the NeuroNet pages (LOG, MAP, INVENTORY, STATUS, INFO), pad and K&M forms |
| `tests\game\info_compare.ps1` | the INFO page or its composers |
| `tests\game\base_pages.ps1 -Mode check` | a docked page (recorded baseline) |
| `tests\game\menu_pages.ps1 -Mode check` | a menu screen (pause, save / load, front) |
| `tests\game\mp_pages.ps1 -Mode check -Instance 21` | a multiplayer screen |
| `tests\game\final_buy.ps1` | the final stage's purchase route |
| `tests\game\ap_under_window.ps1 [-Fight]` | the autopilot's gates (issue 25: it keeps flying under any window) |
| `tests\game\pad_toggles.ps1`, `tests\game\target_keys.ps1`, `tests\game\pad_fallback.ps1` | the pad's toggles, the native target keys, PlayStation / Switch pads without a setting |
| `tests\game\new_player.ps1` (release step) | a newcomer's first start with no stamps, settings or saves |
| `tools\setup\round_trip.ps1 -Channel <instance>` (release step) | what every existing player does at a release, with the real Setups |
| sweep sections `modules-matrix`, `display-matrix`, `release-build` (`harness\flsweep.ps1`, only on the maintainer's word) | modules on and off; borderless / windowed / 4:3 / 21:9 / DPI; the release build |
The palette check (`tests\unit\palette_test.cpp`, unit tests) holds HUD 2's colour pairs under simulated colour blindness and
its text contrast as a ratchet.

## 4. Lanes (parallel C++ work)
- A lane is a git worktree `<root>\FLvibed-lane-<name>` on its own branch with its own build folder and test instance.
  Docs-only and tools-only changes stay in main, and so may a small C++ fix after its build and the unit tests
  (`CONTRIBUTING.md` section 8 "Git"). One package per lane.
- Made and removed only with `lane.ps1` (`new` / `remove`), never `git worktree` by hand: a lane holds junctions into
  main's folders.
- The cycle: `lane.ps1 new <name> -Instance <n>` prints the lane's commands; commit IN the lane (`git -C <lane> commit -m
  ... -- <paths>`); build with the lane's own `tools\build\buildlock.ps1` (lanes build beside main); deploy with the
  lane's `deploy.ps1`; `lane.ps1 verify`; the subject nets; `lane.ps1 merge` (it refuses an unverified lane or a missing
  record). `lane.ps1 sync` rebases onto main.
- Instances: numbered ones only; the registry `<root>\.flvibed\lanes.json` holds one lane per instance. Instances 1, 2, 3,
  6, 7, 22 and `v11nightly` are never reserved (6 holds the multiplayer test saves; all are the project's: the maintainer, 22 Dec 2026); 41-44 are the gate pool; 45 the world tool's.
- What an instance writes is its own (`EXE\FLvibed\` with the autopilot's learned `ranges.tsv`, `EXE\grab\`, logs).
- Private to a lane: `build\`, `scratch\`, `.lane\` (markers, verify logs, nets records, waivers).
- Who merges: an additive package may merge itself; a lane that moves or changes existing code stops at READY and the
  lead orders the merge. One merge at a time.
- A session ends its own log followers before it finishes (a leftover follower blocks `lane.ps1 remove`).
- A game that exits silently is its own finding (date, instance, build id, what ran), evidence neither for nor against
  the package.

### A lane, start to merge (all by full path; `.ps1` in PowerShell 7)
`$M = <root>\FLvibed`, `$L = <root>\FLvibed-lane-<name>`; `lane.ps1 new` prints the lane's instance: use only that one.
| Step | Command |
|---|---|
| build | `& "$L\tools\build\buildlock.ps1" test` (one test alone: `build\test\fltest.exe -only <name>`) / `release` / `dev` / `bench` |
| iterate | the unit tests and the narrowed nets of what you touched: `& "$L\tools\test\nets.ps1" -Lane $L -Changed -Plan` shows the reach; `-Pages`, `-Sizes`, `-Forms`, `-Row` narrow it |
| commit | `git -C $L add <paths>; git -C $L commit -m '...' -- <paths>` (explicit paths, never `-a`) |
| bench nets (optional) | on the final tip: `& "$L\tools\test\nets.ps1" -Lane $L -Changed -Verify -BenchOnly` (no game; all subject nets are owed at merge); recorded in `$L\.lane\nets\`, kept by a sync onto main |
| sync | `& "$M\tools\test\lane.ps1" sync <name>` (a conflict: resolve keeping both sides) |
| verify | `& "$M\tools\test\lane.ps1" verify <name>` (as rule 0 above; no net) |
| merge | `& "$M\tools\test\lane.ps1" merge <name>` (needs the verify marker; writes the owed nets: section 3) |
| owed batch (the lead) | `& "$M\tools\test\nets.ps1" -Lane $M -Owed` on main's tip, in the background, before a release or on the maintainer's word |
| remove | `& "$M\tools\test\lane.ps1" remove <name>` |

### Worked example: run one in-game test (needs games: refused while the no-games flag stands)
1. Once per machine: `tools\setup\install-hde.ps1 -Dest '<repository>\Install\Freelancer HD Edition'` (UAC prompt).
2. Pick a free instance: any number not the maintainer's (1, 2, 3, 6, 7, 22), not 41-44, and not one `lane.ps1 status` lists;
   `lane.ps1 new` refuses a taken one. Say 11.
3. Make the lane: `tools\test\lane.ps1 new demo -Instance 11` (prints the lane's commands); work and commit in
   `<root>\FLvibed-lane-demo`.
4. Run the test from the lane, one command, in the background:
   `tools\test\nets.ps1 -Lane demo -Run "tests\game\nn_pages.ps1 -Instance 11"` (it deploys, starts the game muted in the
   background, runs the script, closes the game).
5. The result: `<lane>\scratch\nets_<stamp>.log` (start, end, exit code 0 = passed, last lines of each net; `.full` has all).
   Your subject nets' record lands in `<lane>\.lane\nets\`. When done: `lane.ps1 remove demo`.

## 5. The test install and its data
- Made with the official installer and the maintainer's options: `tools\setup\install-hde.ps1 -Dest
  '<FLvibed>\Install\Freelancer HD Edition'` (Borderless Windowed, DxWrapper + d3d8to9); instances under
  `Install\instances\<n>`, mirrors of it. That install is HD Edition 0.7.1.
- **HD Edition 0.8, what FLvibed is made for** (`CONTRIBUTING.md` section 9): instance `hde08` (what bench worlds are made from; how it
  was made: `docs\compatibility\README.md` section 3), and 68 with its clones 70 to 85 for games and lanes. The original 1.1:
  `vanilla11c`. A plain number `deploy.ps1` has to make first is a 0.7.1 copy.
- Nothing of the project's game lives outside the project; the maintainer's own install is never touched.

## 6. Fixtures and saves
`Load-FLSave <file>` loads any save by file name through the game's own load screens. Pick (or build) the fixture that
reaches the subject with the least unrelated time; new fixtures are edited copies (`mkfixture.js`; `flsave.js` decodes
and catalogues saves).
| Save | State |
|---|---|
| `SaveC701` | free roam docked at Manhattan (500k credits, launch allowed); `SaveC700` a copy |
| `SaveC702` | free roam in space near Manhattan |
| `SaveC703` | as C702 with every gate and hole open |
| `SaveC705` | as C702 with the M02 loadout (guns, a Javelin launcher + 36): missile and combat tests |
| `SaveC706` | as C705 with the M09 ship (bh_elite: hull 3600, shield 2297, 4 guns, missiles, torpedo, mines) |
| `SaveG004` | a fight (valid on vanilla too) |
| `Save2b9b`, `Save4559`, `Save49c2` | M01 at Manhattan (check the objective first) |
| `Save7798` | M01 from the Donau's fall into the first dogfight (subtitles' priority) |
Campaign saves for every mission (third-party, local in `research\saves\`) and scene saves: `docs\game\missions\SAVES.md`.
Set `set hud_fade 0` first in any HUD check.

## 7. Driving a game test (the rules: `CONTRIBUTING.md` "Driving a game test")
- Wait on game state, never on time: `Wait-FLUntil` on `state` / `frame` / `ship` / `hotspots ... ready` / `visible`, the
  mod's events, `Watch-FLGame` (modal dialogs, tutorial boxes, offers, briefings), `Wait-FLSShown`.
- Skip what is not the subject, as a player's Escape does: `Load-FLSave`, `Goto-FLRoom` and `Start-FLLaunch` skip room
  entries, story scenes and the launch.
- Know the mission state before every step (`Get-FLStoryState`, the runbook in `docs\game\missions\`, events, a frame);
  only try what the story allows; read the mission's script for what comes next so it never stalls a test; end every
  script with `Step-FLPopups -Now`.
- Native interaction only (`click <Control>`, `goto <label>`, `talk`, the game's commands), never cursor or key emulation.
- Screenshots and videos only when needed (the maintainer, 4 Dec 2026: "I don't mind screenshots and videos being recorded
  IF THEY'RE NEEDED, I only mind a huge bloat of them being kept when they're not needed."; replaces the 19 / 20 Oct order
  that every unattended test samples): the sampler runs only with `deploy.ps1 -Background -Shots` (a lane's frames go to its
  `scratch\shots`, main's to `research\experience\shots`, or `-ShotsDir`); `Start-FLTest -Shots`, `flleg.ps1 -Shots`. Keep
  what a finding needs, delete the rest. Unattended tests check in with `flcheckin.ps1` (it shows a frame only if one exists).
- A stuck or known-wrong run is stopped at once, diagnosed and rerun; close the game when testing ends.
- Evidence goes under `research\experience\` (runs, legs, shots); `prune_evidence.ps1` deletes only session videos and
  keeps the three fastest runs of each leg.

## 8. Speedrun legs and the test loop
- `harness\flleg.ps1` runs one leg per instance from its start save, several at once; after every leg it writes
  `splits.txt` against par, PB and gold and runs `splits.py update` (`tools\research\splits.py`). The checkpoints, par, fail
  limits and evidence layout: `docs\design\speedrun.md`; the per-leg state: `docs\data\SPLITS.md`.
- The loop: (0) the runners' times are the minimum goal for every segment (the maintainer, 29 Oct 2026); know WHAT they do,
  HOW, where their seconds come from and what makes it safe for them (they play vanilla 1.1, the tests HD Edition);
  (1) target the segment with the largest gap the runners' data explains (`docs\data\SPLITS.md`, the dossier, our runs);
  (2) probe before a fix; (3) one change per set, behind its own `ap set` switch (A/B in one build); (4) runs per side =
  `Runs` in `docs\data\SPLITS.md`; (5) the verdict by segments (`splits.py compare <set A> <set B>`); (6) shared code
  (travel, combat, dock, objective logic) makes a leg gate due, run only when the maintainer names it; (7) behaviour that pays
  only because of one mission's script stays a speedrun switch, off in general play.
- The full sweep (`harness\flsweep.ps1 -Parallel <N>`) starts only on the maintainer's word. The leg gate (flgate.ps1) and
  the refactor check apdiff.py were archived with the leg-run machinery: legs (development history).

## 9. Not yet tried for real
- What nobody has tried in a game: `docs\STATE.md` ("Never tried by anyone").
- The nets owed on main: `nets.ps1 -Lane <main> -Owed -Plan` (108 rows on 22 Dec 2026). Some game nets still read the windows
  HUD 2's own pages have replaced (`nn_pages`, `info_compare`, `menu_pages`, `base_pages`, `pad_page_moves`, `ship_buy_pad`,
  `hud_modules`): their failures say nothing until they are taught the new pages.

## 10. Known flaky / failing checks (game-free, on main, 22 Dec 2026, each once; deterministic unless named)
| Check | Result | What it is |
|---|---|---|
| Unit tests (`buildlock.ps1 test`) | PASS | 270 tests, 0 failures |
| `nogames_selftest.ps1 -CoverageOnly` | PASS | the whole self-test was not run |
| `lane_selftest.ps1` | PASS | - |
| `nets_selftest.ps1` | FAIL, 2 of 271 | both real gaps of `nets_reach.psd1`: the 19 paths below, and no `Builds` line for `tests\game\gyro_roll.ps1` |
| `train_selftest.ps1` | FAIL, 3 | three checks still expect a merge to be refused without a subject run; since the merge gate of verify alone (section 3, rule 5) those nets are owed instead |
| `test_lint.ps1` | FAIL, 23 calls in 66 scripts | harness functions the scripts in `tests\game\` call but do not define or dot-source |
| `framerate_lint.py` | FAIL, 25 + 2 | 25 unmarked frame-count sites and 2 stale marks (`framerate_marks.tsv` behind the code) |
| `nets_reach_check.ps1` | 19 paths | tracked files no rule of `nets_reach.psd1` matches (e.g. `modules\hud\src\h2_savetext.h`): a lane that changes one stops at merge until the map has its line |
| `path_check.py` | FAIL, 318 paths | nearly all made-up fixture paths inside the self-tests |
| `bench_level1.ps1` | FAIL, 40 pad states | the older HUD's card over its letter budget (`docs\STOPGAPS.md`) |
| `tools\build\settings_table.ps1 -Check` | PASS | - |
| Bench pictures through HD Edition's chain | FLAKE (22 Nov, not run again) | the wrapper's forced 8x MSAA makes the same calls differ by 1-2 levels at panel edges between runs (`docs\game\rendering.md`); the bench's builder pair runs with it off |
