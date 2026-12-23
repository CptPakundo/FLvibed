# Test research: automation and efficiency

Outside research behind the test tools (`README.md` beside this file).

## Test automation: UI crawlers, layout checks, real-input tiers, attended check cards, token-lean agent loops, ratchets
Status: current
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 47 watched-path commits: the module split P0-P11e (moves, comments, map rows); new: fingerprint.ps1, sweep modules-matrix, test_lint, path_check, win7_check against real export tables; the lint at 0 FAIL; T7, T9-T12 unchanged)
Watch: modules/controller/src/impl/gamepad.*, core/ui/uikit.cpp, modules/controller/src/impl/controller*.cpp, core/game/debugverbs.cpp, tools/test/harness/README.md, tools/test/README.md, tools/test/drift_check.ps1, tools/test/harness/flsweep.ps1
Evidence: none saved (web pages read 29 Oct 2026)
Sources: a research agent's report (web + the repo); the coordinating session checked the repo findings
(`gamepad.cpp` 90-128, `controller.cpp` 2283-2295, `uikit.cpp` 178-192). Tags: [page], [file], [assumed]

### What it means for FLvibed

*6 Nov 2026 (3c9c1390, short form):* the refactor built the check this note lacked for moves: `tools\build\fingerprint.ps1` (a build's hooks, settings and perf against a baseline, dc7605e3) and the sweep section `modules-matrix` (every module off and alone, fb74b2c0). Cheap static checks grew in `drift_check`: `test_lint.ps1` (a test script's harness calls resolve before a game is spent, ca7fd127), `path_check.py` (d0e79b14), `win7_check` against Windows 7's real export tables (abcf80a7; a real Windows 7 run stays a tester's). T8: the lint's baseline is at 0 FAIL (4008c34a); the per-commit ratchet, pseudo-localisation and goldens are still open. T12's test_map.tsv does not exist. The two real-pad path gaps stand.

*31 Oct 2026 ~15:20 (32c80fce, short form):* **T8 is built in part** (32c80fce): a pure layout checker over HUD 2's drawn rectangles (`modules\hud\src\hud2_lint.h`, adapter `hud2_lint_live.cpp`, debug `hud2 lint`; 79 unit checks) with U35's measurable rules (zones, text floor, centre gaps, duplicates, prompts, budgets, title-safe) and a live baseline as the approved text dump to diff against (`docs\data\hud2_lint_baseline.txt`, FAIL in every context on today's HUD). Not yet: the dump per commit as a ratchet, pseudo-localisation, SSIM golden screens, contrast (needs frames), screens beyond the flight HUD. The T7 crawler and T10 cards are untouched.

*31 Oct 2026 ~04:00 (fc379a3, short form):* the golden / fixture pattern this note recommends reached the harness's own readers: `tools\test\fixtures\reader_rows.tsv` (8 `legs.tsv` rows with their expected class) is checked against `splits.py full_pass_row` / `stopat_row` (a planted 78752d8-style bug fails 3 rows), and `test_hooks` counts a hook's own refusal as covered, not a stumble (c6005a2 / c8c24ee). The UI side (T7 crawler, T8 layout lint, T10 cards) is untouched; the two real-pad path gaps stand.

*29 Oct 2026 (04b4c05, new; the maintainer: automate as many tests as possible, reach as many human use-case checks as
possible, at the lowest token cost and the fewest mistakes; a sweeping round of virtual and real inputs; no regression,
drift or bloat):* the harness has most of the parts already - `uiitems` (`debug.cpp` ~905, every control's name,
rectangle, depth, the hovered one), `ui options rows|press|state|focus`, the prompt bar's status, `uigen`;
`drift_check.ps1`'s ~20 fitness checks; the gate, `splits.py replay`, `fltest.ps1` run folders, the sweep's `pad-input` /
`display-matrix` sections and `-Attended`. What is missing:
- **A focus-graph crawler (T7)** over every screen with the virtual pad: reachability, no dead ends, B backs out,
  reversibility, prompts match actions.
- **A layout lint with golden dumps (T8)** from FLvibed's own draw rectangles (the rules in `docs\design\hud2.md` U35), pseudo-localisation at +30 %, then a small SSIM set; only flagged regions go to an image read.
- **Real-input tiers (T9)** - the virtual pad does **not** exercise the real-pad path (below); record / replay of the
  maintainer's pad is free, a PC-commanded Pico pad covers the USB stack.
- **Attended check cards (T10)** - the maintainer's checks at zero tokens during the session.
- **Token practices, test impact, ratchets (T11-T13).**
Two real-pad findings in the code (checked; U38; *both overtaken 30 Oct 2026, e38ca61 / 08a99a7 - see the dated line
below*):
1. The virtual pad is merged **after** the real XInput read (`gamepad.cpp` 104-124), so slot scanning, unplug /
   reconnect, the out-of-focus gate and glyph-family detection (`glyphs.cpp` 47-85) never run in a test.
2. The two pad readers gate focus differently: flight ignores the real pad out of focus only with `focus_only` on
   (`controller.cpp` 2289), the menus always (`uikit.cpp` 185). With `focus_only` off and the game in the background, the
   pad can fly while the menus ignore it - intended or not, it is written nowhere. Whether the game's own DirectInput
   also sees the Elite (double input) is unknown - only a real device shows it.
*30 Oct 2026 (12e7942, short form):* the maintainer decided the focus rule (c5900da): a background game ignores the pad, one
gate for flight and menus (U38, not built). T11's `run-judge` runs on opus now (8f32140), spawns get a model from the
routing hooks (09fe148). T7-T13 still open.
*30 Oct 2026 (4ca36df, short form):* **both real-pad findings above are overtaken.** 1: the device-layer test pads
(e38ca61, T36 slice 1) serve XInput slots 0-3 from shared memory, so slot scan (`pad_slots.h`, unit test), unplug /
replug, the focus gate, the glyph family (from the test pad's vendor id) and rumble now run in a test (sweep
`pad-device` PASS); the old virtual pad stays the focus-free harness hand. 2: one focus gate for both readers
(08a99a7, `focus_gate.h`, U38 built): `focus_only` the opt-out for flight and menus alike. Left from U38: the real pad
(J7) and the game's DirectInput double input. **T7 slice 1 built** (b376a21, `flcrawl.ps1`): baseline CRAWL PASS 5
screens / 29 controls / 116 edges, a planted dead end caught, and it found a real bug at once (the LAN / INTERNET
prompt let the focus walk onto the main menu behind it, fixed); slice 2 = bases, A / LB-RB / LT-RT, K&M. T9's
pad-slot pin exists in part: while test pads are active the system's XInput is not read (a real pad cannot feed that
instance). T13's "crawler coverage never falls" now has a baseline to ratchet. T8, T10-T13 still open.
*30 Oct 2026 (aafe41d, short form):* **T36 slice 2 built** (8e19482, the work queue Q5): with `pad_backend` 1 SDL3's
virtual Xbox Series / DualSense / Switch Pro pads run in the game by their real USB ids (host debug `sdlpad`, shm v3,
flctl `*-FLSdlPad*`), so type, glyph family, buttons / sticks / LT, the options page, hot-plug and the rumble / trigger
rumble / effect read-back are tested with no device (sweep `pad-sdl` PASS). It found a real gap at once: the options
page's own pad reader stayed on XInput - "every pad path" means every `Gamepad` reader (the slice's retro). **T7:**
harness dry-runs (8e758a7, H16: `FLV_RECORD` / `FLV_REPLAY`) replay a recorded crawl's verdict in 33 s with no game and
stop DIVERGED on a changed path - the crawler's harness bugs no longer each cost a game boot; slice 2 not started.
**T13 done in part** (0977002: `docs\data\ratchets.tsv`, the release DLL size, raised with its reason for SDL3). The
pad-slot pin (T9) holds for the SDL pads too (the newest test pad is the pad in use); the real-input tier stays open.
T8, T10-T12 still open.
*30 Oct 2026 ~11:50 (16df8bd, short form):* **recorded game state as host-free fixtures** (Q6 S1-S5, 4e1c8e7 ..
d0715f7; fafb9dd): seven `tests\unit\fixtures\situation\*.snap` snapshots recorded in game, their host-free hash equal to the
game's (13 / 13 after the v2 re-record), the arbiter's rules unit-tested over them (38 tests, 22,265 checks at S5) and checked
in game in shadow (28 / 28 agree) - the golden-dump pattern T8 proposes for layouts, applied to decisions; a changed
rule meets its fixtures before a game. The haptics rules are pure and unit-tested the same way (1893428, `haptics` 130
checks; sweep `pad-haptics` both backends; the real popup source and the feel on a real pad not verified, J8). **T13:**
doc size budgets (a125547, `doc_bytes:<path>` rows for the four always-loaded maps + docs\STATE.md). T14 complete
(fa8fc40, the SubagentStart hook; a private harness note). T7 slice 2, T8, T10-T12 still open.

### Findings

#### 1. Automated UI testing in the industry
- Unity's Game Crawler: screen-to-screen randomised interaction, errors / warnings recorded, stuck detection, soak runs,
  fed by a scripted run to its start (https://docs.unity3d.com/Packages/com.unity.automated-testing@0.7/manual/GameCrawler.html).
- stb-tester "Smart Navigation": learns a menu by exploring with only a reader that names the focused item; relearns on
  change (https://stb-tester.com/blog/2024/02/29/smart-navigation).
- Bevy's focus-graph properties: fully connected, reversible, intuitive (moves follow the screen direction), forgiving
  (octant tolerance) (https://hackmd.io/@bevy/BJeSeclbSkg).
- Unreal: the Automation Driver (UI by element id / path), Gauntlet sessions, a Screenshot Comparison browser
  (https://dev.epicgames.com/documentation/unreal-engine/screenshot-comparison-tool-in-unreal-engine; details from a
  summary).
- Rare, Sea of Thieves: gameplay tests built in from the start, every check-in passing them
  (https://gdcvault.com/play/1026366/Automated-Testing-of-Gameplay-Features).
- EA SEED: curiosity-driven RL agents for coverage are costly (days); imitation learning far cheaper (20 min vs 5 h)
  (https://www.ea.com/seed/news/cog2021-curiosity-driven-rl-agents) - for menus a graph search is the right tool.
- Visual regression in practice: SSIM with a threshold (~0.98), ignore masks for dynamic regions, a baseline per
  platform, a human approves every baseline change (https://bugnet.io/blog/how-to-build-a-screenshot-comparison-tool-for-qa).
- Pseudo-localisation (doubled vowels, +30 % length) exposes overflow; Godot ships it
  (https://docs.godotengine.org/en/stable/tutorials/i18n/pseudolocalization.html).

#### 2. Real-input options
- **ViGEmBus is retired** (archived 2 Nov 2023; its updater contacts a domain the project no longer owns - a security
  risk; the Legacinator tool fixes the config; the successor VirtualPad announced, no release found):
  https://docs.nefarius.at/projects/ViGEm/End-of-Life/.
- GP2040-CE (RP2040) presents as XInput / PS4 / PS5 / Xbox One / Switch, buttons from wired pins
  (https://github.com/OpenStickCommunity/GP2040-CE); a PC-commanded Pico pad from TinyUSB's community XInput driver plus a
  serial command parser like pts-pico-firmware (https://github.com/calebccff/pts-pico-firmware), ~$5-10 in parts.
- Windows' `InputInjector.InitializeGamepadInjection` needs a restricted UWP capability; whether desktop XInput games
  see it is unverified (https://learn.microsoft.com/en-us/uwp/api/windows.ui.input.preview.injection.inputinjector.injectgamepadinput).
- vJoy makes DirectInput devices only [assumed]; Titan Two record / replay unverified.
- Tiers (T9): **T0** the shared-memory virtual pad (exists, logic only); **T1** record / replay - a record mode in the real
  read writes the Elite's states to TSV in attended play, replay through the shared-memory pad (human timing and stick
  noise; free, ~half a day); **T2** a virtual XUSB device (ViGEmBus: a kernel driver, UAC, the updater fix - the maintainer's
  call - or Windows' injection if it works); **T3** a Pico with custom TinyUSB XInput firmware over serial (no driver;
  the real USB stack, hot-plug, a PS5 vendor id for glyphs; 1-2 days of firmware) - preferred over a retired driver.
  T2 / T3 need a test-only pad-slot pin from the environment so the maintainer's own pad never feeds a test instance; menu runs
  with real devices are attended slots unless a test-only flag relaxes the menus' focus gate. Human only: feel, rumble,
  paddles and Xbox Accessories profiles, Bluetooth, ergonomics.

#### 3. Cheap human checks (T10)
- In-game reporters: one hotkey captures the frame, the log before the press, the build and the state; some attach the
  last seconds of video (https://docs.accelbyte.io/development-toolkit/developer-guides/blackbox-error-reporter/Issue%20Reporter/,
  https://bugnet.io/blog/how-to-build-an-in-game-bug-report-button).
- Design: tools\flcheck.ps1 + a DLL overlay. A card file, one row per step: id, fixture, setup commands, instruction,
  expected result, an optional automatic assert (an event or a `uiitems` match), what to capture. The game in front and
  unmuted (the standing rule); the automatic assert runs first, the human judges only what machines cannot; holding
  LS + RS: A pass, B fail, Y note (marks the moment), X redo; each verdict writes a TSV row (build, device, state), an
  in-process frame, a log mark and the last 10 s of `flshots` (the sampler is opt-in since 4 Dec 2026: this tool turns it on itself, `deploy.ps1 -Shots`; the maintainer: "I don't mind screenshots and videos being recorded IF THEY'RE NEEDED, I only mind a huge bloat of them being kept when they're not needed."). No tokens during the session; afterwards only the failed
  rows and their crops are read.

#### 4. Token-lean agent loops (T11, T12)
- Subagents take a `model:` field and return only a summary; the docs advise routing tasks to Haiku for cost and warn
  that detailed reports from many subagents fill the main context (https://code.claude.com/docs/en/sub-agents).
  `run-judge` is `model: inherit` today (a private session agent; game-facts and docs-auditor are `sonnet`).
- Tools should return token-efficient output (https://www.anthropic.com/engineering/writing-tools-for-agents). Prompt
  caching hits only an exact prefix: editing the assistant's instruction file, adding an MCP server or tool, or injecting timestamps mid-session
  invalidates it [page, third-party].
- Test selection: Meta's predictive selection halved test cost while reporting > 95 % of failures and > 99.9 % of faulty
  changes (https://ar5iv.arxiv.org/html/1810.05286); Google TAP selects by reverse dependencies of the changed files
  (https://huang.isis.vanderbilt.edu/cs8395-f23/paper/google-testing-icse-seip-17.pdf). For FLvibed a dependency map is
  enough: docs\test_map.tsv (path glob -> sweep sections, crawler screens, unit tests, apdiff segments) and
  `tools\flimpact.ps1 <rev range>` printing the smallest set (the memory rule "test scope by reach" made a tool).
- Practices: every tool ends with one verdict line + a path and writes summary.json; agents read summaries, never raw
  logs; deterministic checks (log greps, crawler, lint) before any image read; images only on failure, cropped; judges
  and check-in monitors on `sonnet` / `haiku` with a fixed short report (verdict, evidence paths, at most 10 lines);
  waits in the background.

#### 5. Ratchets and fitness functions (T13)
- Fitness functions = automated checks of architectural characteristics, run continuously
  (https://thoughtworks.com/radar/techniques/architectural-fitness-function); `drift_check.ps1` is FLvibed's.
- Google: ~1.5 % of test runs flaky, ~16 % of tests with some flakiness, larger tests flakier; rerun and track, never
  ignore (https://testing.googleblog.com/2016/05/).
- New rows for drift_check: the release DLL's size budget (+3 % needs a note); `perf cpu` ms per frame on each pad screen;
  crawler coverage never falls; the layout golden files; a size budget per doc beside the handoff's; a flaky-test
  quarantine list with an owner and an expiry (flake rates logged, never silently retried; the hover-A gap held there).

## Test efficiency: sequential verdicts, tuning under noise, game-time acceleration, offline routes
Status: current
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 22 watched-path commits: the module split P0-P11e (moves, comments, map rows); 2 lines each in splits.py / apdiff.py (paths); T1-T6 and the reach rule unchanged; no effect)
Watch: tools/research/splits.py, tools/flset.ps1, tools/flarms.ps1, tools/flgate.ps1, tools/apdiff.py, tools/test/README.md, modules/controller/src/host/main.cpp, core/host/input.cpp, core/game/flight.*
Evidence: none saved (web pages read 29 Oct 2026; the disassembly reads below cite `research\game\disasm\` lines)
Sources: a research agent's report (web + repo greps), the coordinating session's checks against the repo. Tags: [page] a web
source, [file] the repo or the disassembly, [calc] arithmetic in this note, [assumed] not verified

### What it means for FLvibed

*31 Oct 2026 ~04:00 (fc379a3, short form):* T1 matured by M13-MIMIC's use: a segment's failure is its own DNF - a run that timed the segment and failed later is a timed sample (0ba9c25, after fd58d51 dropped runs that never reached it); the history's sigma is capped at the sets' pooled sd's upper 90 % bound from df 4 on (5790994: M13.sinclair mm2 -> mm3 LLR 0.12 -> 2.45, was CONTINUE for the wrong reason); and the lesson of the Q4 sets (a set's smallest detectable effect first) is now a guard: `tools\test\reach.py` (2.5 x sd x sqrt(2 / cap)) behind `reach-short` (ed05c01) - the Q4 sets (sd 26.6 s, 12 a side ~27 s vs +8 s expected) would be refused. Nothing in T2-T6 changed.

*29 Oct 2026 (04b4c05, new; the maintainer's priority: the best leg times for the least testing time and effort):* the test
loop (`tools\test\README.md` "The test loop") already does segment runs from checkpoint saves, runs per side from the spread
and a noise-aware `splits.py compare`. Four things would cut the time it costs most:
- **Fixed-dt time acceleration (T2)** - the game has one variable frame dt that FLvibed's `FrameUpdate` detour already
  sees; feeding it a fixed 1/60 s with the fps cap raised runs the game at fps / 60 of real time (~2.4x at the measured
  ~147 fps) with steps identical to the `fpscap 60` runs. Its runs are the 60 fps group (PBs and golds were set at
  ~147 fps, and the physics is step-dependent), so it decides A/B and the final word stays a real-speed run. A probe
  first (below).
- **Common random numbers (T3)** - with fixed dt and fixed seeds (`srand(timeGetTime())` at 0x5B1B66, FLvibed's own RNG
  seeds), A and B may see the same encounter; if σ falls k-fold, runs needed fall k². Probe: 5 same-seed runs vs 5 normal.
- **A batched sequential verdict (T1)** replaces the fixed runs per side: clear wins and losses stop after 1-2 batches
  of 3, close calls run to a cap. The current rule is underpowered [calc]: n = (2σ/g)² per side gives a standard error
  of the difference of 0.71·g, i.e. ~29 % power to see a true gain g at two-sided α 0.05.
- **Offline route ranking (T4)** from the already-fitted flight model (docs\game\README.md "Flight model": first-order drag,
  tau 0.17 s, turn cap, piecewise cruise; `flight::PlanRun` predicted the fast dock within 0.1 s) - fly only the top 1-2
  candidate routes, then routecmp.py (development history) against the runners.
Tuning (T5): no global Bayesian optimisation at 20-60 runs an hour; booleans and presets by racing with the T1 test,
1-3 continuous values per segment by SPSA-style paired perturbations. Pairing by instance and batch, and a regression
adjustment on the start state (speed, position) cut the variance further (T6).
*30 Oct 2026 (12e7942, short form):* T1 built (1da113b, `splits.py sprt`; tools\test\README.md test loop 4-5): replayed, leg totals
decide 3 of 53 past pairs (none early - target segments), segments 196 of 576 with 10 % of B's runs saved; not yet
looped by `flset` / `flarms`. **Contradicted in part (T6):** pairing by instance alone buys nothing (sd ratio 0.99 over
47 pairs); the start-state adjustment is untested.
*30 Oct 2026 (4ca36df, short form):* T2 slice 1 built and probed (4ca36df, the work queue Q3): debug `fixeddt <fps>`
detours the frame timer 0x42D770 itself (not FrameUpdate's argument, as the T2 bullet above put it) and overwrites the
clamped / raw / summed dt; measured **x4.40 game time at 264 fps** uncapped (the ~2.4x at ~147 fps above was an
estimate), x1.00 with `fpscap 60`; at 1x on M13 3 + 3 legs show no detectable difference (2 passes in the fixed-dt arm:
not proof of neutrality). Above 1x the runs are not comparable yet (the server clock, its damage timestamps, audio,
comm lengths, FLvibed's ~40 wall timers: slice 2). T3's fixed-dt half now exists; its seeds are still open. The six new symbols
(217 in all) match statically on four exes (`discovery.md`).
*30 Oct 2026 (aafe41d, short form):* **T1 is in the set driver** (1cf549b: flarms.ps1 -Sprt [-SprtSeg] (development history), opt-in; 351cd96 `-SprtA` after a rotated order inverted arm A) and ran three live Q4 sets - q4s1 INCONCLUSIVE, q4s2 REVERT
(the fails guard), q4s3 INCONCLUSIVE, each to the 12-a-side cap (no early stop seen yet). Their lesson (afc495d,
tools\test\README.md test loop 4): compute a set's smallest detectable effect before running it - M13.bsdown's sigma 26.6 s
hides any effect under ~20-27 s at 12 a side, which is why the variance cut (T2 / T3) comes first. **T2 slice 2 built**
(ee25e00: FLvibed's decision timers on one game clock, `game_ms` in FLMotion, Server.dll's clock follows fixed dt);
**probe 4 FAILS for comm-gated segments** (19c034c: 3 uncapped M13 legs hit the game-time fail state before the
battleship objective - the story's comms stay on wall time): T2 is parked there; a fight-only segment from a save past
the comms is the open use (the speed-up only). **T3 probed, negative** (e0e291e / 10e69bd: `seed <n>` at the harness's
moment, sd 12.0 vs 14.9 s, same-seed runs 70-103 s apart - no common random numbers); next would be a seed at a fixed
game event plus a determinism check of the motion trace. So the "runs fall k²" saving above is unrealised; T6's
start-state adjustment is the variance lever not yet tried. A leg's best is now the best FULL leg everywhere
(78752d8, d9f445a, 8278963 `splits.py full_pass_row`).
*30 Oct 2026 ~11:50 (16df8bd, short form):* **T1 is in both set drivers now**: `flset.ps1 -Sprt -SprtA <ref> [-SprtB]
[-SprtSeg]` (bd80303, the two-instance form: after every third run the pair is judged from the shared history; a final
verdict or ERROR ends the set, `-Runs` stays the cap) - argument checks and the verdict parse verified, a live early
stop still not seen. flgate.ps1 -ApSet (development history) (0ce1b2b) sends switches after each boot, so a whole gate can run a
measurement-only setting (the A37 shadow gate s5shadow); shadow_digest.py (development history) reads its agree / differ per rule and
fails closed. The variance levers (T2's fight-only segment, T3's seed at a game event, T6's start-state adjustment) are
unchanged.

### Findings

#### 1. Sequential A/B for noisy runs
- **SPRT / GSPRT (fishtest)** [page]: sum the log-likelihood ratio of H1 (gain = elo1) vs H0 (elo0); stop at
  ln((1-β)/α) and ln(β/(1-α)) (±2.94 at α = β = 0.05: https://talkchess.com/viewtopic.php?p=682938). Stockfish's bounds,
  e.g. gainers [0, 2], non-regression [-1.75, 0.25] (https://www.chessprogramming.org/Sequential_Probability_Ratio_Test).
  Typical saving 40-60 % of a fixed-n test with the same errors (https://metricgate.com/docs/power-sprt-sequential/); a
  proven 36-75 % reduction for symmetric error bounds (https://arxiv.org/abs/2603.00216). Fishtest's pentanomial model
  pairs games to cut variance (https://github.com/vdbergh/pentanomial) - the analogue here is pairing A and B by instance
  and batch.
- **mSPRT / always-valid p-values** (https://arxiv.org/abs/1512.04922): free peeking, less power per sample than an SPRT
  tuned to a known gain - FLvibed knows its gain (max(5 s, 2 % PB) today), so SPRT fits better.
- **Bayesian expected loss** (https://www.chrisstucchio.com/blog/2014/bayesian_ab_decision_rule.html): optional
  stopping still inflates errors (2.5 % -> 11.8 % wrong picks in one simulation:
  https://www.r-bloggers.com/2015/08/is-bayesian-ab-testing-immune-to-peeking-not-exactly/amp/).
- **Racing / bandits** (F-Race, irace: https://iridia.ulb.ac.be/IridiaTrSeries/link/IridiaTr2016-004.pdf): drop an arm
  once significantly worse than the best; helps only with 3+ arms. Thompson sampling minimises regret, not
  best-arm identification - the wrong objective here.
- **Expected runs per side** in units of (σ/g)² [calc]: equal-error fixed test at α = β = 0.05 ~21.6; SPRT at a true gain
  of 0 or g ~10.6, at g/2 ~17.3, at 2g ~3.9. The noise ratio matters more than the rule: at σ/g ~6.7 (M12's full leg) no
  test is affordable - test segments.
- **Recommended rule (T1)** - a batched two-sample GSPRT per target segment:
  - value y = the segment time on a PASS; a DNF counts as the checkpoint's fail limit from `docs\data\SPLITS.md` [refined 31 Oct 2026: a segment's failure is its own DNF, 0ba9c25]
    (pessimistic censoring); winsorise at median + 3·MAD;
  - σ = max(the history sd of the last 10 passes, the pooled sd within the set);
  - d = ȳA − ȳB, V = σ²(1/nA + 1/nB), **LLR = g·(d − g/2) / V** (paired by instance and batch: V = s_d² / n);
  - KEEP at LLR ≥ ln((1−β)/α) = 2.77 (α 0.05, β 0.2), REVERT at ≤ ln(β/(1−α)) = −1.56, else one more batch of 3; at 12
    per side stop "inconclusive" and revert;
  - g = max(2 s, 2 % of the segment PB) (elo1; elo0 = 0);
  - guards: a reversed SPRT on the leg total (H1 "worse by g", at α/k for k segments) and a revert when B has 2+ more
    fails than A;
  - batch-wise checks overshoot the bounds a little: slightly conservative, acceptable.
  - Build: `splits.py sprt <A> <B> --seg CP --gain g --alpha --beta` printing LLR, bounds and CONTINUE / KEEP / REVERT;
    `flset` / `flarms` loop on it. Measure first by replaying past sets in `splits.tsv` offline (runs used, verdicts
    flipped). Cost ~1 day; risk low; confidence high.

#### 2. Tuning with expensive noisy evaluations
- Optuna / BO documentation warns against noisy objectives (https://arxiv.org/pdf/2111.14756); TPE needs retuning under
  noise (https://arxiv.org/pdf/2304.11127). SMAC's intensification is aggressive racing on shared seeds / instances
  (https://arxiv.org/pdf/2109.09831). Stockfish tunes dozens of numbers with SPSA - perturb all at once, play θ+ vs θ−
  (https://chessprogramming.org/SPSA). CMA-ES needs adaptive re-evaluation under noise (https://arxiv.org/abs/2409.16757).
- For FLvibed (T5, confidence medium): racing for switches and presets, SPSA pairs for 1-3 continuous numbers per
  segment; SMAC3 over Optuna if a library is ever wanted.

#### 3. Game-time acceleration
- Web [page]: Cheat Engine's speedhack hooks timeGetTime / GetTickCount / RtlQueryPerformanceCounter. Unity ML-Agents
  scales fixedDeltaTime with timeScale (default 20); its staff warn of tunnelling and check trained policies at scale 1
  (https://forum.unity.com/threads/can-the-timescale-be-used-for-an-training-acceleration.919295/). No Freelancer
  community knowledge on timing or speedhacks was found.
- The game's frame timing [file; disassembly read by the agent, not verified in game - *verified in game 30 Oct 2026
  (4ca36df, `docs\game\README.md` the 0x42D770 row): cap 200.0, the clamp 0x610A08 = 1.0 (dt at most 1 s), dt 0.005 at
  the cap*]: the frame timer at 0x42D770
  (`Freelancer.ann.asm` 64650-64727) spins in Common.dll `Timing::Delta::calc_dt` until dt ≥ 1/[0x610A0C] (the fps cap,
  set from `RtcSlider::get_default_fps_cap`; HDE's `flplusplus.ini` `max_fps = 200`), clamps dt ≤ 1/[0x610A08] (value
  unknown), stores raw dt at 0x667D48, clamped at 0x667D40, accumulates 0x667D38. The main loop passes 0x667D40 to
  `FrameUpdate(double dt)` 0x5B2890 (`docs\game\README.md` line 87, checked), which calls `Timing::UpdateGlobalTime(dt)`,
  0x59E080(dt) and the game state's vtable +0x30 with a float dt: **one variable step per frame from one source.**
  FLvibed detours FrameUpdate already (`modules\controller\src\host\main.cpp` 506-517, checked).
- Real-time clocks that ignore dt: `timeGetTime` at 0x566544 / 0x566A98 (a 1000 ms timer) and 0x5AC2DD-0x5ACE46;
  `srand(timeGetTime())` 0x5B1B66; audio and voice lines; ~106 GetTickCount / QPC uses in `modules\controller\src\impl` (e.g.
  `autopilot.cpp` 312 / 327, `autopilot_combat.cpp` 342 / 1274 / 1845 an RNG seed). `livesplit.cpp` 521 sums game dt.
- The physics is step-dependent: the 60 fps runs are their own group (`AUTOPILOT.md` "60 fps runs", 5234017 `fpscap`).
- **The probe (T2)** (*built 30 Oct 2026, the work queue Q3 slice 1: a detour of the frame timer 0x42D770 itself, not
  FrameUpdate's argument - `tools\test\harness\README.md` "Fixed dt"; probe steps 1 and 3 done, 4 needs slice 2*): read
  0x610A08 / 0x610A0C live; a debug `fixeddt 60` passing 1/60 into the original FrameUpdate and
  writing 0x667D40 / 0x667D48, the cap raised; 3 baseline runs of 2-3 short segments at `fpscap 60`, the same at 2x and
  3x, apdiff.py (development history) against the baseline; comms and objectives in the same order (audio stays real time: comm-gated
  triggers may shift); FLvibed's own timers and the harness timeouts on game time. Cost 2-3 days, risk medium.
- **Determinism (T3)**: fix srand and FLvibed's seeds, fly 5 identical runs; coinciding traces = common random numbers.
  Open: whether the SP server's `IServerImpl::ElapseTime(float)` gets the client's dt (*answered 30 Oct 2026, 4ca36df /
  FREELANCER_RE: it takes 0x667D40, so `fixeddt` reaches it; the server's own clock stays on wall time*); Server.dll /
  NPC randomness.
- Measure CPU vs GPU limits per instance first (memory rule "measure the bottleneck first"); if GPU-bound, lower the
  background instances' resolution.

#### 4. Offline trajectory optimisation
- Foehn et al.'s time-optimal planning beats human pilots but takes up to an hour per plan
  (https://rpg.ifi.uzh.ch/docs/ScienceRobotics21_Foehn.pdf, https://arxiv.org/abs/2108.04537); car racing uses
  minimum-curvature QPs or minimum-time optimal control (https://github.com/TUMFTM/global_racetrajectory_optimization).
- Freelancer's flight is simpler and already fitted: a point-mass model with speed modes (engine, afterburner, cruise
  charge then 60 m/s² to 300 m/s) and turn arcs, plus dynamic programming over mode switches, ranks candidate routes per
  leg (T4). It cannot model combat or scripts. Cost 3-5 days; risk low; confidence medium.

#### Ranked by expected saving
| # | Change | Expected saving | How to measure |
|---|---|---|---|
| 1 | Fixed-dt acceleration (T2) | 50-65 % wall clock | game time / wall time per leg; apdiff clean |
| 2 | Seeded RNG + fixed dt (T3) | runs fall k² if σ falls k-fold (2-10x possible) | sd of 5 same-seed vs 5 normal runs |
| 3 | Batched GSPRT with censored DNFs (T1) | 40-60 % fewer runs than an equal-power fixed test | replay past sets offline |
| 4 | Pairing + start-state adjustment (T6) | variance cut, size unknown | paired vs unpaired sd |
| 5 | Offline route ranking (T4) | fewer route sets | route experiments per leg |

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **T36** Hardware-free controller testing at full scope (the maintainer, 29 Oct 2026; memory `controller_testing_without_hardware`): inject at the device layer, never above it - a test XInput backend serving shared-memory states per slot with ... (slice 1 built 30 Oct 2026 (the work queue Q2): XInput slots 0-3 served ...)
- **T37** A human use-case scenario library (the maintainer's expanded test scope: HUD, gameplay flow, human player use cases): scripted native-interaction scenarios with oracles - a new player's first hour, a pad-only player through every ... (open - the private work queue H13)
- **T38** Gameplay-flow checks by the story state: expected `mission live` trigger sets per checkpoint save (A39), docking / lane / jump / trade / job-board flows by their native end states; a flow completed by the wrong path is a finding (open - the private work queue H14)
- **T2** Fixed-dt time acceleration: the game has one variable frame dt (timer 0x42D770 -> 0x667D40 -> `FrameUpdate` 0x5B2890, FLvibed's detour); a `fixeddt 60` with the fps cap (0x610A0C) raised runs at fps / 60 (~2.4x at ~147 fps) with ... (parked for comm-gated segments 30 Oct 2026 (19c034c, probe 4); slice ...)
- **T3** Common random numbers: fixed dt + fixed seeds (`srand(timeGetTime())` 0x5B1B66, FLvibed's RNG seeds) -> A and B meet the same encounter; runs fall k² if σ falls k-fold (probed 30 Oct 2026, negative (e0e291e debug seed <n>: srand in the ...)
- **T4** Offline route ranking: a point-mass model with the fitted speed modes and turn arcs + dynamic programming over mode switches ranks candidate routes per leg; fly the top 1-2, then routecmp (later)
- **T5** Tuning: racing (with T1) for switches and presets, SPSA-style paired perturbations for 1-3 continuous values per segment; no global Bayesian optimisation at 20-60 runs an hour (open)
- **T6** Pair A / B runs by instance and batch; adjust for the start state (speed, position) (pairing measured 29 Oct 2026: the sd of same-instance differences ~ ...)
- **T7** A focus-graph crawler (`flcrawl.ps1` + a DLL command): BFS over D-pad / A / B / LB-RB / LT-RT with the virtual pad from the main menu, SaveC701 docked and SaveC702 in flight; reachability of every `uiitems` control, no dead ends ... (slice 1 built 30 Oct 2026 (the work queue Q2b) ...)
- **T8** A layout lint with golden dumps: a `uilayout` dump of every drawn rectangle checked by U35's rules, pseudo-localisation at +30 %, the dumps as approved text files diffed per commit; then ~15 SSIM golden screens at 4K / 720p, only ... (open (with U35); 31 Oct 2026 (32c80fce): built in part - the lint ...)
- **T9** Real-input tiers: T1 record / replay of the maintainer's pad through the shared-memory pad (free); a PC-commanded Pico running TinyUSB XInput firmware (no driver; USB stack, hot-plug, a PS5 vendor id) over the retired ViGEmBus ... (open; the pin in part 30 Oct 2026 (e38ca61, T36 slice 1): while a ...)
- **T10** Attended check cards (flcheck.ps1 + an overlay): a card file of steps with optional automatic asserts; LS + RS held: A pass / B fail / Y note / X redo; a TSV row + a frame + a log mark + the last 10 s per verdict; zero tokens ... (open)
- **T12** A test-impact map: docs\test_map.tsv (path glob -> sweep sections, crawler screens, unit tests, apdiff segments) + `flimpact.ps1 <rev range>` printing the smallest set - "test scope by reach" as a tool (open)

