# FLvibed tools

Every tool resolves its paths from its own location; run it by full path from anywhere. PowerShell scripts (`.ps1`) in
PowerShell 7; Python tools with the project's interpreter (`research\tools\ocr\.venv\Scripts\python.exe -I`); JavaScript
with Node. Most tools print their own usage in the comment at their top. The groups: `build\` (build, package, release,
backup), `test\` (deploy, the game-test harness, the nets and lanes, the lints), `bench\` (the HUD Bench), `research\`
(the game's data, the disassembly, offline studies), `setup\` (the players' installer and the test install), `ai\` (the
optional AI-assistant layer; nothing else depends on it). Every file under `tools\` is named below (`tools\lean.ps1`
checks it on every commit). A tool's throw-away output and logs go to the local state (`..\.flvibed\work\`, `..\.flvibed\logs\`;
`CONTRIBUTING.md` section 3), never into the checkout; the test scripts it runs are in `tests\game\`, the unit tests in `tests\unit\`.

| Tool | What it is for | How to run |
|---|---|---|
| `lean.ps1` | The regrowth guard (its checks: CONTRIBUTING.md "The regrowth guard") | `lean.ps1` (report), `-Staged` (the pre-commit hook), `-Only tools`, `-Strict`, `-SelfTest` |
| `tooling_ledger.tsv` | What each tool change up to 22 Dec 2026 brought (no longer kept: a tool is described in this table) | - |
| **build\\** | | |
| `build/buildlock.ps1`, `build/logic_quick.ps1` | The only way to build (one per checkout at a time): `..\build.cmd <target>`, stamped; implquick's stale sources | `buildlock.ps1 <target>` (list: `build.cmd`'s head) |
| `build/benchinc.ps1` | The bench's incremental build; a lane's seed from main | `buildlock.ps1 bench`; `lane.ps1` |
| `build/buildinfo.ps1` | The build stamp (`build\<config>\build_info.txt`, mptest's with the DLL's sha256), each target's inputs, `Test-FLBuildCurrent` (does the build match the tree; `flbench prove` refuses a stale capture DLL) | dot-sourced by `buildlock.ps1`, `bench\classic\prove_game.ps1` |
| `build/buildinfo_selftest.ps1` | Self-test of `buildinfo.ps1` (a temp repository: current passes, stale refused, mptest's inputs) | `buildinfo_selftest.ps1` |
| `build/package.ps1` | The player package `build\package\FLvibed-<version>.zip` and the installer, with every release check | `package.ps1 [-NoBuild] [-CheckSize] [-CheckChangelog]` |
| `build/zip_package.py` | Writes the package zip with Unix file modes (the Linux script stays executable) | (by `package.ps1`) |
| `build/export_check.ps1` | The published set builds and passes alone: `git archive` of the export in a temp folder, SDL3, the unit tests, the release (`build/same_code.py`: this checkout's code), private_check, lean, docrefs; a release step; GitHub's check runs it with `-NoCompare` | `export_check.ps1 [-Ref HEAD] [-Keep] [-NoCompare] [-FetchSdl3] [-Python <exe>]` |
| `build/private_check.py`, `build/privacy_allow.tsv` | The export's privacy scan (e-mail, user names, profile paths, private folders); the commit guard's exceptions, by exact bytes | `private_check.py [--head-only]` |
| `build/spec_page.py` | The Feature Tour: `docs\data\spec\index.html` from the hand-written `tour.html`, with the version, the logo and the list of all options filled in (`UI_SPEC.json`, `rows.h`); `--check` its pictures and that it is up to date | `spec_page.py [--check]` |
| `build/readme_check.py` | The front page `README.md` reads as finished text | `readme_check.py` |
| `build/docrefs.py` | Every document link resolves; `--export`: none points at a file the export leaves out; `--staged`: only the lines a commit adds to documents (the pre-commit hook, a few seconds) | `docrefs.py [--export] [--staged]` |
| `build/compat_table.ps1` | The compatibility table `docs\compatibility.tsv`: when each promised install was last exercised | `compat_table.ps1 [-Print]` |
| `build/compat_version.ps1` | How far behind each compatibility row is, by version (`package.ps1` uses it) | `compat_version.ps1 -Check` |
| `build/win7_check.ps1` | Windows 7 load check of a binary's imports against the real Windows 7 export tables | `win7_check.ps1 -Files <dll>,<exe>` |
| `build/win7_exports.tsv`, `build/win7_imports.tsv` | Windows 7 SP1 x86 export tables, and the allowed exceptions (data of `win7_check.ps1`) | (data) |
| `build/analyze_check.ps1`, `build/analyze_baseline.txt` | MSVC /analyze over the DLL's sources as a ratchet: only new warnings fail | `analyze_check.ps1 [-NoBuild] [-Update]` |
| `build/coverage.ps1`, `build/coverage_skip.lst` | HUD 2's core coverage, made set vs recordings | `coverage.ps1` |
| `build/format.ps1` | clang-format over the C++ sources by the repository's `.clang-format` | `format.ps1 [-Check]` |
| `build/crashsym.ps1` | Names the FLvibed.dll addresses of a crash block (`EXE\FLvibed_crash.log`) from the filed symbols | `crashsym.ps1 -Log <file> [-Symbols <dir>]` |
| `build/crashsym_selftest.ps1` | Self-test of `crashsym.ps1` on made-up symbols | `crashsym_selftest.ps1` |
| `build/fingerprint.ps1` | The refactor freeze: what must not change while code moves (settings, commands, perf), compared against a label | `fingerprint.ps1 -Label <l>` / `-Compare <l> -Against baseline` |
| `build/core_once.py` | Proof from the release link map that `core\game` is one instance | `core_once.py` |
| `build/settings_table.ps1` | The settings reference generated from `core\settings.h` | `settings_table.ps1 [-Check] [-Out <file>]` |
| `build/checkpoints_gen.py` | Generates `modules\speedrun\src\checkpoints_gen.h` from `docs\data\checkpoints.tsv` | `checkpoints_gen.py [--check]` |
| `build/mk3db.py` | Builds FLvibed's icon mesh for the maneuver bar's autopilot button | `mk3db.py` |
| `build/backup.ps1` | The backup to another drive: a git bundle (all branches, tags and stashes), a dated zip of what lives outside git once (local state, `research\saves`, the memory folder, the root `CLAUDE.md`), the single-copy zips mirrored; restore steps at its top | `backup.ps1 [-DryRun] [-Keep 10]` |
| `build/sdl3/` | Fetches (`fetch_sdl3.ps1`, once per clone) and builds (`build_sdl3.cmd`, by `build.cmd`) the pinned SDL3 | `sdl3\fetch_sdl3.ps1` |
| `build/ubsan/` | The undefined-behaviour build of the unit tests: `compile.ps1` (clang-cl, 8 at a time) and `trapmap.cpp` | (by `buildlock.ps1 testubsan`) |
| `build/sigtool/` | `sigtool.cpp`: Freelancer.exe signatures for `core\flexe.h`; `remresolve.py` (+ self-test): REM's symbols | `buildlock.ps1 sigtool` |
| `build/logo/` | `make_logo.py`: the logo and the installer icon | `logo\make_logo.py` |
| **test\\** | | |
| `test/deploy.ps1` | Builds FLvibed and deploys it into a test instance, then starts the game in the background (refused while the no-games flag stands) | `deploy.ps1 -Instance <n> -Background [-Impl] [-NoBuild] [-NoStart] [-Save <file>]` |
| `test/fltest.ps1` | One way to start any test with logging (`-Shots`: sampling) | (dot-source; see its top) |
| `test/fldata.ps1` | Where a test install keeps its user data (saves, PerfOptions.ini); dot-sourced by the harness | (dot-source) |
| `test/flshots.ps1` | Screenshot sampler, only on `deploy.ps1 -Shots` (4 Dec 2026) | `flshots.ps1 -Dir <dir>` |
| `test/flsheet.ps1` | Contact sheet of the sampler's frames | `flsheet.ps1 -Dir <dir> [-Last 40]` |
| `test/flcheckin.ps1` | Test check-in: periodic log and frame sampling of running games | `flcheckin.ps1 -Instances <n,...>` |
| `test/flexitwatch.ps1` | Records how a test game ended (started by `deploy.ps1`, detached) | (by `deploy.ps1`) |
| `test/flexitwatch_selftest.ps1` | Self-test of `flexitwatch.ps1` without a game | `flexitwatch_selftest.ps1` |
| `test/instance_guard_selftest.ps1` | `deploy.ps1`'s refusal of an instance lacking an ini of the main install (no game) | `instance_guard_selftest.ps1` |
| `test/flfreeze.ps1` | Freeze watchdog of a running test game | (see its top) |
| `test/flbenchhist.ps1` | Benchmark history: times of every repeated test's sub-sections in context | (see its top) |
| `test/flhash.ps1` | Freelancer's nickname hash (`Get-FLHash <string>`) | (dot-source) |
| `test/flsave.js` | Decodes and encodes Freelancer saves (FLS1) | `node flsave.js <save>` |
| `test/flmarket.js` | Commodity market table from the install's own data | `node flmarket.js [<install>]` |
| `test/mkfixture.js` | Builds a free-roam test fixture save from a plain fixture save | `node mkfixture.js ...` (see its top) |
| `test/mkmodfixtures.ps1` | A mod's own test fixtures on a prepared instance | `mkmodfixtures.ps1 -Instance <n>` |
| `test/launchcheck.ps1` | Live-state read of every test run started in the last 30 minutes | `launchcheck.ps1 [-WindowMin 30]` |
| `test/prune_evidence.ps1` | Prunes the test evidence's videos | `prune_evidence.ps1 [-OlderThanDays 3] [-Apply]` |
| `test/README.md`, `test/research.md` | How changes are tested (the nets, lanes, deploy, the test loop); the outside research behind the test tools | (read) |
| `test/harness/` | The in-game test harness (`flctl.ps1` and its parts, the mission scripts, legs, sweeps, races): `tools\test\harness\README.md` | `. harness\flctl.ps1` |
| `test/fixtures/` | Fixture tables the readers' tests use | (data) |
| `test/mptest/`, `test/padprobe/` | TEST-ONLY: multiplayer helpers (`mptest\README.md`); SDL's virtual pads (`gyro_probe.cpp`, `steam_probe.cpp`) | `buildlock.ps1 mptest` / `padprobe`; `mptest\pvp.ps1` |
| `test/nets.ps1` | Runs a lane's test nets in one command, waiting for game slots inside; `-Changed` picks the nets a diff reaches | `nets.ps1 -Lane <l> -Changed -Verify [-GameFreeOnly]`, `-Plan`, `-Run <test>` |
| `test/nets_reach.psd1` | Which nets each path can reach (the map `nets.ps1 -Changed` reads; every tracked file must match a rule) | (data) |
| `test/nets_reach_check.ps1` | Lists tracked files no rule of the map matches | `nets_reach_check.ps1` |
| `test/nets_selftest.ps1` | Self-test of `nets.ps1` without a game | `nets_selftest.ps1` |
| `test/gatepool.ps1` | The gate pool (instances 41-44 that `nets.ps1` lends); dot-sourced | (dot-source) |
| `test/lane.ps1` | Parallel lanes: one git worktree per line of work with its own build and instance | `lane.ps1 new <name> -Instance <n>`, `status`, `verify`, `merge`, `remove` |
| `test/lane_selftest.ps1` | Self-test of `lane.ps1` (no lane, no game) | `lane_selftest.ps1` |
| `test/train_selftest.ps1` | Self-test of `lane.ps1 train` in a throw-away environment | `train_selftest.ps1` |
| `test/nogames.ps1` | The no-games mode: every game start path calls `Assert-FLGamesAllowed` while `..\.flvibed\no_games.flag` stands (the local state: `CONTRIBUTING.md` section 3 "Local state") | (dot-source) |
| `test/nogames_selftest.ps1` | The no-games mode's own check (starts no game) | `nogames_selftest.ps1 [-CoverageOnly]` |
| `test/smoke.ps1` | The in-game tooling's smoke test: release build, `lane.ps1 status`, one gate pool instance, `tests\game\launch_check.ps1` in one background muted game, closed and given back; PASS / FAIL per step, its log in `..\.flvibed\logs\`. While the no-games flag stands it runs only if the EXCEPTION line names `smoke-test` | `pwsh -NoProfile -File <FLvibed>\tools\test\smoke.ps1` |
| `test/drift_check.ps1` | The periodic drift check: documents, generated tables, lints, the AI layer's hook tests | `drift_check.ps1` |
| `test/drift_selftest.ps1` | Self-test of `drift_check.ps1`'s control-byte scanner | `drift_selftest.ps1` |
| `test/test_lint.ps1` | Every harness call in `tests\game\*.ps1` resolves, before a game is spent | `test_lint.ps1 [-Files ...]` |
| `test/testcov.ps1` | Which lines of the mod the game-free tests run | `testcov.ps1 [-NoBuild]` |
| `test/runbook-coverage.ps1` | Mission runbooks against the harness | `runbook-coverage.ps1 [-Mission <m>]` |
| `test/data_sweep.ps1` | The unit tests over every data root on this PC | `data_sweep.ps1 [-Build test]` |
| `test/decision_check.ps1` | The offline decision check (mission goal resolver against its baseline) | `decision_check.ps1 [-Update]` |
| `test/decision_baseline.txt` | Its baseline (data) | (data) |
| `test/resolver_check.py` | Offline port of the mission goal resolver, used by `decision_check.ps1` | (by `decision_check.ps1`) |
| `test/quietprof.ps1` | HUD 2 in game: quiet timing (HOLD.flag) | `quietprof.ps1 -Instance <n>` |
| `test/module_lint.py` | The module boundaries: a module includes only core and its own files; no ini file written in place | `module_lint.py [--enforce]` |
| `test/hud_zones.tsv` | The interface zones `module_lint.py` reads (data) | (data) |
| `test/clock_lint.py`, `test/clock_reads.tsv` | Direct clock reads in the code against their baseline | `clock_lint.py` |
| `test/wait_lint.py`, `test/wait_marks.tsv` | Waits with no timeout in the code against their marks | `wait_lint.py` |
| `test/framerate_lint.py`, `test/framerate_marks.tsv` | Frame-rate dependent code against its marks | `framerate_lint.py` |
| `test/comment_lint.py` | The comment standard (`docs\design\modules.md`) as a report | `comment_lint.py` |
| `test/path_check.py` | Scripts naming a repository path that is not there | `path_check.py` |
| `test/move_check.py` | A code move kept every line (the module split's moves) | `move_check.py` |
| `test/map_lines.py`, `test/map_paths.py` | `docs\data\module_map.tsv` re-derived from the tree (lines, paths) | `map_lines.py`, `map_paths.py` |
| `test/changes.py` | What a player could notice in a diff, for the verifier of a unit | `changes.py [--selftest]` |
| `test/digest.py` | A deterministic digest of leg / set / gate output | `digest.py <run folder>` |
| `test/reach.py` | The smallest effect a set can detect on one segment, from the history | `reach.py` |
| `test/reader_fixtures.py` | Golden fixtures for the `legs.tsv` readers | `reader_fixtures.py` |
| **bench\\** | | |
| `bench/` | The HUD Bench: draws the game's HUD and menus (classic and HUD 2) without the game: `bench\README.md` | `buildlock.ps1 bench`; `build\bench\flbench.exe` |
| `bench/world/` | The rules world: `world.cpp` (use: its head; `--dlls` and `flworld diff`: route 2 beside it), `iclient_slots.h`, `confine.h`, `diffrows.h` | `buildlock.ps1 world` |
| `bench/` app files | Parts not in `bench\README.md`: pad layouts held `binds.cpp`; failed writes `files.cpp`; hand edits `edit.cpp` `edit.h`; decisions (OW 1251) `decided/rows.txt` `decided/decided.tsv` `decided/build_decided.py` `decided/elements_map.tsv` `decided/core_map.tsv` `decided_map.h`; films `film.cpp` `film.h`; display list writer `fldl_write.cpp` `fldl_write.h`; draw kit's list `kitlist.cpp` `kitlist.h`; long messages `safefmt.h`; Review `review.cpp` `review.h`; `timeline.h`; a saved source redrawn `core/hot.cpp` `core/hot.h`; `plugins/hud2_pages.h`; timelines `drainhit.timeline.json` `promptlay_settle.timeline.json` `arch_hits.timeline.json` `arch_break.timeline.json` `arch_battery.timeline.json` `arch_hold.timeline.json` `arch_sweep.timeline.json`, core's (`h2timeline.h`) `timelines/core_arch_underfire.tsv` `timelines/core_arch_battery.tsv` `timelines/core_arch_break.tsv` `timelines/core_arch_sweep.tsv` `timelines/life_good.tsv`; arch dresses (`--dress`, arch_dress.h) `dresses/liberty_closed.json` `liberty_chevrons.json` `order_keystones.json`, traced `liberty_traced.json` `liberty_traced_star_bolt.json` `liberty_chevrons_traced.json` `order_keystones_traced.json` `bretonia_lancets_traced.json` `kusari_fan_traced.json` `rheinland_battlement_traced.json` `borderworlds_daggers_traced.json` `corsairs_claws_traced.json` `blooddragons_scales_traced.json` `civilian_plates_traced.json` `pirates_scrap_traced.json` `bountyhunters_brackets_traced.json` `nomads_pods_traced.json` `base_traced.json`; HoloHUD houses (h2_house.h) `houses/LI.json` `OR.json` `BR.json` `KU.json` `RH.json` `BW.json` `CO.json` `BD.json` `CV.json` `PI.json` `BH.json` `NO.json`; rules `flbench motifs` (situation.h), `--motif-picture`; the replayer page `web/app.js` `web/replay.css` `web/test.html`; `replay`'s alloc count `allocount.h`; the flight HUD's one drawing `flbench core` `h2core.cpp` (`core/h2_lib.cpp` `live_model.h` `typescheme.h` `situation.cpp`; a timeline `h2timeline.h`; run by the window and the sheet `core_run.h`; `flbench sheet` `sheet.cpp`), its speed `--time` `h2time.h` `h2time_baseline.tsv`, its windows' cost steps `dockcase.h`, its growing panels' `growcase.h`, wash-out `washnavy.h` `classic/lumgpu8.cpp` | (compiled in / by the bench) |
| `bench/` made set and agreement | The bench's own states under the recordings' case names (U12a): `madeset.cpp` `madeset.h` (`flbench made --install <game> [--set hud2] [--sizes WxH,..] [--cases ..] [--variants] [--save] [--seconds] [--period] [--dt]`: bench_record.ps1's 114 cases x 2 sizes as its session (one frame state a size, live ship before / between forms), each the game's `hud2 sim` fill through StepStart / Step / Draw, two frames by the game's recorder `hud2_record.cpp` in `build\bench\made\<set>\<WxH>\`, `made.txt`), with Slow's prompts and filter word (twins), the recordings' ship, place, clocks, save's loadout (made by data); the keys `kbm_keys.h` (the live keymap's twin: `keymap.ini`, `SAVE\UserKeyMap.ini` over it) | `flbench made` |
| `bench/classic/` sources | The native classic drawer (`flbench classic ...`): `classic.cpp`, `drawer.cpp`, the store `framestore.cpp`, verbs `frame_verb.cpp` `hud2_native.cpp` `hud2_native.h` `rich_verb.cpp` `text_verb.cpp`, captures `capture.cpp` `capture.h` `records.h`, art `model.cpp` `model.h` `texfmt.h` `engmath.h`, text `text.cpp` `text.h` `rich.cpp` `rich.h`, the install `install.cpp` `install.h` `layout.cpp` `layout.h` `runtime.cpp` `runtime.h`, darkening probe `d9probe.h`; the proofs' device `gpuchain8.cpp`, the head's `headgpu8.cpp`; comparers `frame_compare.py` `probe_compare.py`; holes `holes_census.py` `classic_holes.tsv` | (compiled in; `.py` by `*_check.ps1`) |
| `bench/plugins/hud2_press.cpp` `bench/plugins/hud2_press.h` | A press into a recorded page scene, no game (bench logic units 1-2): the page's own input (PageInput, or the runtime's own bindings walk, `pages\pagepad.h`) on the scene's model at 60 fps (`name@seconds` a hold, `name*n` repeats); the mouse `click#<box>` / `click:<x>:<y>` through the runtime's HitClick on the scene's boxes, `hover#<box>` lights one (STALE after a model change; an edge, an overlap, no page box: `need_game`); its view drawn again. What it sends the game is recorded, never run (`need_game`); its game reads are the scene's (`notes`, STALE once the focus moved). Pages: inventory, status (the game's own ShowRepsOf), prices, log, jobs, news, info, market (its view laid out every frame: the card's clamp); repair, ship dealer refused (their Pad's game reads). `--expect <scene>` compares model fields and drawing with another scene. The window: the Press bar under a scene. Tested: `bench_press_test.cpp`, `bench_parity.ps1` | `flbench press <scene rel> <input>... [--expect <scene rel>] [--out <f>]` = `flbench do press scene=... keys=... [expect=...]` |
| `bench/` agreement | Each made state against the game's record of it (U12b): `agree.cpp` `agree.h` (`flbench agree [--records <run>] [--made <set folder>] [--out <file>]`, default ud_run2_arch against `made\hud2`: every input the bench does not make, named with its states and its known gap - keys, ship, tape, history, age - or NOT A KNOWN GAP; MADE BY DATA, carried state, pictures apart; array items past their `n_<name>` on both sides compared apart; per record in `<made>\agree.txt`; exit 0 / 4 differs / 2 cannot judge) | `flbench agree` |
| `bench/classic/invoke_drawer.ps1` | `Invoke-Drawer`: one drawer run, run once more after 5 s when it ended 5 (device or picture refused), 7 (out of memory) or crashed, the first try's lines kept | dot-sourced by `frame_check.ps1`, `hud2_check.ps1` |
| `bench/classic/prove_source_selftest.ps1` | Self-test of `flbench prove`'s "the source stood still" listing (`prove_source.ps1`) on a made-up install | `prove_source_selftest.ps1` |
| `bench/engine/` | Probe `e0_probe.ps1`, watcher `e0_watch.cs`; `press_drive.ps1`: pad, stick, rules; Live: `live_model.ps1` `live.h` `web/bench_live.js`; Rules: `rules.h` `rule_rows.tsv` `web/bench_rules.js`; `nn_lines.world`; `dockcam_sweep.py` `caption_clip.py`: dealer camera sweep, clip; `oldnew_sheet.py`: OLD/NEW sheet | `press_drive.ps1 -Instance <n>`, `flbench rules` (games) |
| **research\\** | | |
| `research/ghidra/` | The disassembly project and its query shell (`gq.js`): `ghidra\README.md` | `node research\ghidra\gq.js ...`; `ghidra\ghidra.ps1 -Serve` |
| `research/dis.ps1` | Prints a range of the plain disassembly dumps | `dis.ps1 -From <addr> -To <addr> [-File Freelancer]` |
| `research/kbgen.ps1` | The game knowledge base tables (`docs\data\kb\`) from the test install's data | `kbgen.ps1 [-Check]` |
| `research/aledump.js` | Freelancer Alchemy effects (.ale): each effect's node tree | `node aledump.js <file>` |
| `research/utf-list.ps1` | Lists (and extracts) the tree of a Freelancer UTF file: voice banks, models | `utf-list.ps1 -File <file> [-Extract <dir>]` |
| `research/dump-resources.ps1` | Every string and infocard of the game's resource DLLs as one table (game content: written outside the repository) | `dump-resources.ps1` (see its top) |
| `research/flmeta.js` | The player's ships and equipment from the game's own data | `node flmeta.js` |
| `research/hitfx.js` | The look of every shield hit and weapon impact from the game's data | `node hitfx.js` |
| `research/reticle_looks.cpp` | The holographic reticle's looks resolved offline over an install | `buildlock.ps1 looks`; `build\looks\flreticlelooks.exe --install <dir>` |
| `research/ship_shapes.cpp` | Every ship, solar and mine model read offline | `buildlock.ps1 looks`; `build\looks\flshipshapes.exe --install <dir>` |
| `research/spawnsim/` | The offline encounter spawn simulator (`main.cpp`) and its validation (`validate.py`) | `buildlock.ps1 spawnsim` |
| `research/splits.py` | Speedrun splits: checkpoints, runners' splits, ours, par, LiveSplit files | `splits.py replay` (see its top) |
| `research/legtable.js` | The speedrun comparison table in `docs\data\LEGS.md` from the leg history | `node legtable.js` |
| `research/travel_report.py` | The autopilot's planned against real times, per step kind per commit | `travel_report.py` |
| `research/ui_meta.py` | Generates `core\ui_meta.h` (the options pages' tables, presets) from `docs\data\UI_SPEC.json` | `ui_meta.py [--check]` |
| `research/vidsheet.ps1` | Contact sheet of successive frames of a gameplay video (no playback) | `vidsheet.ps1 -Video <file> -From <s>` |
| `research/research_check.ps1` | Staleness check of the outside research notes (`docs\compatibility\`, `docs\game\speedrun\`) | `research_check.ps1 [-All]` |
| `research/docindex.py` | The document graph; `--orphans`: documents nothing links to | `docindex.py [--orphans]` |
| **setup\\** | | |
| `setup/setup.cpp`, `setup/setup.rc`, `setup/setup.manifest`, `setup/flvibed.ico` | The players' installer / uninstaller (carries the release DLL and data) | `buildlock.ps1 setup` (after `release`) |
| `setup/flmm_state.cpp`, `setup/flmm_state.h` | FL Mod Manager's state reader, shared by the installer and the bench | (compiled in) |
| `setup/linux/` | `flvibed-linux.sh`: install on Linux / Steam Deck (Proton) | (shipped in the package) |
| `setup/test_setup.ps1` | The installer's own test in a scratch folder | `test_setup.ps1` |
| `setup/round_trip.ps1` | Install, upgrade and uninstall round trip on a test copy | `round_trip.ps1 [-SelfTest]` |
| `setup/install-hde.ps1` | Installs Freelancer: HD Edition 0.7.1 as the test install with the official installer | `install-hde.ps1` |
| `setup/dev_env.ps1`, `setup/ocr_env/` | Makes or repairs the Python environments in `%LOCALAPPDATA%\FLvibed\env\` from their lock files (the OCR one's in `ocr_env\`) and the junctions at their old paths | `dev_env.ps1 [-Check] [-Only ocr]` |
| `setup/hde_options.ps1` | The HD Edition installer's options against FLvibed (no game) | `hde_options.ps1 [-Print]` |
| **ai\\** | | |
| `ai/` | The optional AI-assistant layer: helpers, guards, rules, skills and their installer: `ai\README.md` | `ai\install.ps1 [-Check]`; `node ai\hooks\test_project_guards.js` |
