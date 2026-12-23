# Contributing to FLvibed

Thanks for looking. FLvibed is one DLL for Freelancer: HD Edition 0.8 and the original Freelancer 1.1: controller
support, subtitles, HUD 2, movies and the autopilot, each a module that works alone and together. Pull requests are
welcome; the maintainer reviews each one.

## 1. Start here
- Reading order: `README.md` (what the mod does, for players), this file (sections 1-5 to build and find your way, 6-8
  the project's rules), `docs/STATE.md` (where the work stands and what comes next), then the design of the feature you
  touch (`docs/design/`, index in its `README.md`) and the verified game facts it rests on (`docs/game/`).
- The Feature Tour (every feature with its pictures): `docs/data/spec/index.html` (open it in a browser; its words are
  `tour.html` beside it, `tools/build/spec_page.py` makes the page anew); online with each release:
  https://cptpakundo.github.io/FLvibed/.
- Reports: bug reports and ideas are the most useful contribution. Open an issue (the bug form asks for what helps): what
  you did, saw and expected; your game (HD Edition 0.8 or Freelancer 1.1), device (pad model, keyboard and mouse, Steam
  Deck), resolution and window mode, and `EXE/FLController.log` from the game folder.

## 2. Build and test
Every need with its version, source and stand-in: section 11. The short version for a coding assistant: `AGENTS.md`.

**Build.** Windows, Visual Studio with the C++ desktop tools and the MSVC v143 **14.44** toolset (an individual component
in the Visual Studio Installer): newer toolsets no longer target Windows 7, which FLvibed still supports, so `build.cmd`
pins 14.44 and refuses to build without it. On a fresh clone, once: `tools\build\sdl3\fetch_sdl3.ps1` (PowerShell) fetches
the pinned SDL3.
- One rule: build with `tools\build\buildlock.ps1 <target>` (PowerShell). It runs `build.cmd <target>` under a lock, so two
  builds in one checkout (two terminals, a script, a parallel lane) never overwrite each other's `build\` folder; plain
  `build.cmd <target>` does the same build without the lock and is fine when nothing else builds.
- Targets: `release` (`build\release\FLvibed.dll`, what players get), `dev` (the default: the DLL plus the hot-reloadable
  `FLvibedLogic.dll`), `test` (the unit tests), `bench` (the HUD Bench); the rest: `tools\test\README.md` section 2.

**Unit tests** (no game): `tools\build\buildlock.ps1 test` builds and runs them (only links while a local `features_first.flag` exists: section 7). Expected: exit code 0 and
"... tests, ... checks, 0 failures"; about 5 minutes with the build. The warnings C4127 at the end are harmless. One test alone: `build\test\fltest.exe -only <name>`.

**Try it in a game.** Copy `build\release\FLvibed.dll` into your game's `EXE\` and add `FLvibed.dll` to `EXE\dacom.ini`
`[Libraries]` (README, "Install by hand").

**The test install and its copies** (needs the game): the scripted tests never use your own game. Once:
`tools\setup\install-hde.ps1 -Dest '<repository>\Install\Freelancer HD Edition'` installs HD Edition 0.7.1 with the
project's options (the official installer, a UAC prompt). Each test game then runs on a copy, an *instance*:
`tools\test\deploy.ps1 -Instance <n> -Background` makes `Install\instances\<n>` on first use (a hard-linked mirror, no
disk cost), builds, deploys and starts it windowed and muted. The script knows 0.7.1 only: the
copies of 0.8, and the in-game checks (the *nets*): `tools\test\README.md`.

**Git hooks**, once per clone: `subtitles\review\tools\install-hooks.ps1` installs the pre-commit chain (the privacy guard,
the regrowth guard `tools\lean.ps1 -Staged`, the doc link check `tools\build\docrefs.py --staged` on the lines a commit adds
to documents, a refusal of tagged debug probes - an added line with an opening bracket and `DEBUG-` outside .md / .txt -,
the subtitle publishing step).

**The HUD Bench** (no game): `tools\bench\README.md`.

## 3. Where things are
| Path | What |
|---|---|
| `README.md`, `CHANGELOG.md` | The players' page; every release's changes (and its files' hashes) |
| `CONTRIBUTING.md` | This file: start, build, this map, the words used, the rules (sections 6-8), the maintainer's decisions (9), the dependencies (11) |
| `AGENTS.md` | The short entry for any coding assistant: build and test, the invariants, a first change |
| `CLAUDE.md` (root, modules, `subtitles/review/`) | One-line pointers to `AGENTS.md` for one assistant that looks for that name (not in the public copy) |
| `build.cmd` | The build script (MSVC 14.44); run it through `tools\build\buildlock.ps1` |
| `.github/` | The issue form (`ISSUE_TEMPLATE/bug.yml`); the check every push and pull request runs (`workflows/check.yml`: build, unit tests, doc checks through `tools/build/export_check.ps1`; no game) |
| `.clang-format`, `.gitattributes`, `.gitignore` | Code format; line endings and what the public export leaves out; the ignore list (a whitelist: only what is named is tracked) |
| `LICENSES/` | The licence texts (GPL-3.0: the code and the subtitle data's timings and annotations; the notices of what is bundled) |
| `docs/STATE.md` | Where things stand and the ordered work queue (rewritten, never appended; 8 KB) |
| `docs/design/` | One current design per feature, each ending with its "Decisions" list (index: `README.md` there); `modules.md` the architecture (`tools/test/module_lint.py --enforce` holds it); a large feature splits into `<feature>_<part>.md` pages beside it (HUD 2, the controller, the autopilot) |
| `docs/game/` | How the game works: verified facts by subsystem (index: `README.md` there), the mission runbooks (`missions/`), the speedruns (`speedrun/`) |
| `docs/compatibility/README.md` | HD Edition versions and options, FLMM, flathack, REM, STRATOSPHERE, FLUF and other mods (notes in `docs/compatibility/`; `docs/compatibility.tsv` when each install was last tried) |
| `docs/data/` | Tables, generated pages and images that tools, tests and docs read (`module_map.tsv` gives every source file its owner; `SETTINGS.md` every setting; `spec/` the Feature Tour's page and pictures) |
| `core/` | The DLL's core: the loader (`loader.cpp`), `host/` (router, commands, input, UI hooks), `game/` (rooms, missions, space, AI, the frame), `logic/` (the hot-reloadable logic DLL's entry), `ui/` (draw kit, options page); `core/flexe.h` every Freelancer.exe address, each checked by a signature at start-up |
| `modules/` | `autopilot`, `controller`, `display`, `hud`, `movies`, `npc`, `speedrun`, `subtitles`: each with `src/`, `docs/`, `data/` where it has them (`subtitles/tools/` its data tools); each module's `README.md` is its map |
| `subtitles/review/` | The subtitle text's authoring; publishes into `modules/subtitles/data/` |
| `server/` | The FLHook plugin; multiplayer: `docs/design/multiplayer.md` |
| `tests/` | `unit/`: the host-free unit tests (`buildlock.ps1 test`: every `*_test.cpp`, `main.cpp`'s table, the sources `sources.d/*.lst` adds, their `fixtures/` and the recorded bench frames `bench/`); `game/`: the test scripts the nets run (`*.ps1`, mostly in a game; the `bench_*` ones drive the HUD Bench with no game); `manual/`: the cards a person follows by hand; `tests/fingerprints/`: `tools/build/fingerprint.ps1`'s labels (`baseline` and the newest) |
| `tools/` | Every tool in one table (`tools/README.md`): `build/`, `test/` (how to test: `tools/test/README.md`; the harness: `harness/README.md`), `bench/` (the HUD Bench), `research/`, `setup/`, `ai/` (the optional AI-assistant layer; nothing depends on it) |
| `research/` | Local only, not in git: big data under a few headings (`research/README.md`): the game's own files and extracts, the disassembler, third-party releases, cloned repositories, reference videos, evidence, the test loop's run history, saves, local helpers |
| `Install/`, `build/` | Local only, not in git: the test install and its instances (section 2); the build output. Tools' throw-away output and logs go to the local state below (a lane keeps its own scratch folder); the regrowth guard refuses any other folder on disk at the top of the main checkout |
| `.backup_dir` | Local only, not in git: one line, the folder `tools\build\backup.ps1` writes its bundles to |
| `..\.flvibed\` | **Local state**: beside the checkouts, outside every one (main and each lane share it; no git command touches it); `FLVIBED_STATE_DIR` names another folder (the no-games flag here still counts). It holds the switches `no_games.flag` and `features_first.flag` (section 7; neither set since 21 Dec), `no_games_exceptions.log`, the lane registry `lanes.json` and ledger `lane_ledger.tsv`, the merge records `lane_records\`, `lane_waivers\`, the owed nets nets_owed.tsv / nets_owed_done.tsv, the review stamps `drift_last.txt`, `launchcheck_last.txt`, the tools' logs `logs\` and work folders `work\` (each tool deletes its own). A fresh clone has none and needs none. `..\.claude\` (the optional AI layer's own) keeps copies of `no_games.flag` and `lanes.json` (`lane.ps1` keeps them equal) for checkouts made before 25 Nov 2026 |
| `%LOCALAPPDATA%\FLvibed\` | **Local apps**, outside the tree so they do not count in it: `env\ocr` (the project's Python environment), `env\subs-asr` and `env\subs-aligner` (the subtitle pipeline's uv environments). Each old path (`research\tools\ocr\.venv`, `subtitles\review\FLSubtitles\asr\.venv`, `...\aligner\.venv`) is a junction to it, so every command stays the same; `tools\setup\dev_env.ps1` makes the environments and the junctions (`-Check` reports) |

History before 25 Nov 2026 (dated plans, audits, results) is kept in the development repository only (a git tag there);
the public copy carries current files only.

## 4. Words used
- **The maintainer**: the project's author; the only one who decides direction, anything public and anything irreversible.
- **Instance**: one test copy of the game, `Install\instances\<n>` (section 2). **Test game**: the game started on one.
- **Lane**: a separate working copy (a git worktree `..\FLvibed-lane-<name>`, made by `tools\test\lane.ps1`) with its own
  branch, build folder and instance, so several changes build and test at once. **Merge**: `lane.ps1 merge`, which brings a
  checked lane into `main`. **READY**: a lane that is built and checked and waits only for its game check or merge.
- **Nets**: the automated in-game checks (`tests\game\*.ps1`), run by `tools\test\nets.ps1`. **Subject nets**: only the checks the
  changed files can affect (the map `tools\test\nets_reach.psd1`). **Wide set / full gate**: every check at once (about an
  hour). **Full sweep**: every mode at once (`tools\test\harness\flsweep.ps1`). **FLAKE**: a check that failed and then
  passed when run alone.
- **The bench (HUD Bench)**: the stand-alone program in `tools\bench\` that draws the game's HUD and menus (classic and
  HUD 2) without the game. **The takeover**: the step where the bench replaces the in-game checks.
- **HUD 2**: FLvibed's own complete interface; **classic HUD**: the game's own. **Design prototypes**: the three
  lanes (halo, holohud, holoprox) HUD 2's look came from (`docs\design\hud2.md`).
- **No-games flag**: an optional local file, `no_games.flag` in the local state folder (section 3 "Local state"); while it exists the tools
  refuse to start a game (section 7 "Games").
- **Card**: a multiple-choice question put to the maintainer, the recommended answer first.
- **Legs, checkpoints, splits**: the story cut at its accepts into legs, each with a start save; checkpoints end a leg's
  segments; splits are the times per checkpoint against the top speedruns' (`docs\design\speedrun.md`). **Par**: the
  runners' time to beat.
- **Gate pool**: test instances 41-44, lent to `nets.ps1` for its runs, never named by hand. **Test saves**: `SaveC706` (free
  play with the M09 ship) and `SaveG004` (a fight): `tools\test\README.md` section 6.
- **Arch, threat sphere, holo**: HUD 2's parts from those prototypes: the curved meter band at the bottom centre (replacing
  the reticle), the sphere round the ship pointing at threats, and the whole HUD in their lit "holographic" look
  (`docs\design\hud2.md`, `hud2_reticle.md`). **HD darkening**: the graphics card's own resolve darkening a few pixels on
  HD Edition, the one class of bench miss (`docs\design\bench.md`).
- **BENCH_CORE**: the marker for source files of the game-free core the bench links (no game header, no mutable static;
  held by `tools\test\module_lint.py`). **kb**: the generated tables of the game's data, `docs\data\kb\` (local).
- **Feature Tour**: the page showing every feature with pictures (section 1). **Ratchet**: a recorded limit (the DLL's size) that changes only with a
  written reason.
- **Game facts**: verified facts about the game's code and data (`docs\game\`), each with its source tag.
- **Lead, helper**: an AI session that steers the work, and one that does a piece of it; their page: `tools\ai\README.md` (not in the public copy).
- `<root>`: the folder that holds the repository (`..\` from it).

## 5. A pull request
- One change per pull request; a restructure separate from a behaviour change.
- The unit tests pass and `release` builds without new warnings.
- Say how you tested it in game (HD Edition or 1.1, device, resolution).
- Never commit game files, audio, extracted game data beyond what the code needs, or disassembly. Subtitle text comes
  only from `subtitles/review/` (its tools publish the data files through the pre-commit hook); the copies under
  `modules/subtitles/data/` are never edited by hand.
- Contributions are licensed GPL-3.0, like the project.

## 6. How the work is done
The maintainer's decisions (each design's "Decisions" list, and section 9; the latest wins) win over the rules here, which
win over everything else; a conflict elsewhere is fixed by pointing that place here, never by a second copy. One statement per
rule with its date (2026 unless a year is given).

### North star
- Every design and fix is judged by the maintainer's guiding words (18 Oct; eleven since 22 Dec, the same in all their projects): generalized, robust, efficient,
  effective, modular, integrated (as if planned from the start, never one more layer on top), native-feeling, context-aware, dynamic, no jank, and
  wanted by the people who play. Here that means: fails closed, never silently wrong; the game's own logic and data, one rule per feature, set
  parameters, no switch on a switch; event-driven, cheap in run time and in people's time; verified in game, and widening what is possible.
- A repeated mistake becomes a check (a lint, a guard, a test) (29 Oct).
- The order of work: `docs\STATE.md`. Within any stage: bugs, then changes, then features (14 Nov).

### Scope of a change
- A bug fix is the smallest change that fixes the cause (11 Nov).
- What the player sees or does changes only when asked; a restructure keeps behaviour and is its own commit; every
  unasked change is named, small ones too (11 Nov).
- The structure stays legible: the layers of `docs\design\modules.md` and plain names; a structural change updates
  `modules.md` and the module maps in the same commit (11 Nov).
- A look or behaviour change gets a design sheet (bench images, crowded cases first) approved by the maintainer before code (13 Nov).
- A fix adds a check only when the bug could plausibly return (27 Nov).

### Sources and faults
- Game facts come from the code, the data, `docs\game\`, the disassembly (`tools\research\ghidra\README.md`), then ONE
  confirmation in game; cite file:line or the run folder; never guess (13 Nov; 18 Oct).
- Reference order: Librelancer (read only, never post there) first; then Freelancer-Decomp (AI-made), chaosgrid's
  fork (OW:2350).
- Decide and verify from several in-game sources (objectives, marks, comms, contacts, frames and the live log) (Oct).
- A fault is reproduced and measured before a fix: a measure independent of hand and eye, baselines with the feature off
  and without the mod, the same measure after the fix (14 Nov).
- Speed work: measure where the time goes, fix the measured bottleneck, re-measure (20 Oct).
- A numeric model (arrival times, physics) is tuned offline on a recorded trace; the game only records and confirms (17 Nov).
- After 2-3 failed attempts at one sub-problem: stop, write down what was learned, change route (18 Oct).
- A shortcut replacing an official process (an installer, an ISO) is audited for side effects first (Oct).

### Research and references
- The maintainer's reading of footage outranks automated data reads: verify on frames before claiming a behaviour; to
  understand a moment, study dense high-resolution frames, not only traces (Oct).
- References: the maintainer's 2020 4K playthrough (one video per mission; the benchmark for mission times and behaviour), the
  top-3 speedrun recordings (`docs\game\speedrun\README.md`), Jason Hood's (adoxa) tools site (trusted; HD Edition ships
  many of the maintainer's plugins), Freelancer-Decomp, the community mods (`docs\compatibility\README.md`) (Oct).

### Documents
- One home per design: `docs\design\<feature>.md` is the design of each feature; a module's `docs\` keeps only its
  internal reference (code map, formats, hooks, tests) and links the design, never restates it.
- Maps stay maps (a module's `README.md`, short, no status); rules go here, designs to `docs\design\`, facts and numbers to
  their topic document, the current work to `docs\STATE.md` (15, 25 Nov).
- A fact is written once, where it belongs, and linked, not retold (13 Nov).
- Documents are organised by topic, not by date, and state current truth: what is, how it works, why, the decisions; no
  session narrative, superseded rounds or dated files (git keeps them) (22, 25 Nov).
- Size limits are there to keep the project's own pages readable and editable. Pages for players (`README.md`, `CHANGELOG.md`) have none, and true text is never left out only to fit a limit: split the
  page, or ask (22 Dec).
- Texts for players (front page, changelog, release notes, replies) read as if a person wrote them (the maintainer's wish, 24 Dec; the points are from research that day):
  - First what the player gets, in one concrete sentence; then who it is for, what it can't do, and how to install it. Explanations in prose, lists only for things that are a list.
  - A fact in place of an adjective ("the minefield in mission 11 beats it about half the time", not "still a work in progress" alone). The plain verb: a panel is at the top, it doesn't "stand" there; a HUD doesn't "wear", "speak" or "feel".
  - No bold phrase at the start of every list item, no emoji, no strings of three for the rhythm, no "not X but Y", no clever last line, no "honestly" or "really".
  - Replies: what changed, where to find it, what is missing. Never an experience, opinion or motive the maintainer hasn't stated; what is untested is said as plainly as what works.
  - Last step: read it aloud, then compare every claim with its source. Signs of machine writing: Wikipedia's "Signs of AI writing". They are a mirror for the writer, no list to game.
- A research note is re-checked when work touches its area (`tools\research\research_check.ps1`) (12 Nov).
- A user-visible change reaches the Feature Tour (`docs\data\spec\tour.html`, then `tools\build\spec_page.py`) (25 Nov, 24 Dec).
- Doc citations in code comments (a path and a section, as `UI_HUD2.md 5.40`) that no longer resolve refer to the
  pre-cleanup docs. A new comment cites the current doc; a comment edit in a DLL source keeps its line count and is
  proven by a byte-identical release build (25 Nov).

### Code pitfalls (each broke builds or runs before; 29-30 Oct)
- C++: SEH `__try` (C2712) only in a small `static` helper whose locals are all trivially destructible (no `std::` objects
  or temporaries, no RAII guards); the C++ objects stay in the caller (pattern: `core\game\space_rays.cpp` `ReadObstacle`).
- C++: system headers only in `core\pre.h`: every module source compiles inside `namespace flv_<module>_<part>`, so an
  `#include <...>` in a source lands in that namespace; for the same reason never forward-declare a core type in a module
  header (it becomes a second, empty type): include the core header.
- C++: "identifier not found" (C3861): helpers are declared in the module's own headers; host and logic are separate
  parts, so a host function the logic calls goes through `HostApi` (add the field, bump `kLogicApiVersion` in
  `core\loader.h`: host and logic must match exactly). Brace a `case` body that declares a variable (C2360). String and
  char literals in ASCII (MSVC reads the sources in the ANSI code page): escapes for the rest. A pure source a unit test
  needs goes into a new `tests\unit\sources.d\<name>.lst`, never into `build.cmd`.
- PowerShell: `"${name}:"`, never `"$name:"` (a drive-qualified variable). Variable names ignore case: a script's `$g` is
  a dot-sourced `$G` (a dot-sourced file's globals get long names). A function's output is its return value: a logging
  helper inside a function that returns `$true` / `$false` never writes to the pipeline (`$null =` it, or `Add-Content` +
  `Write-Host`). Test a `-Check` call's `$LASTEXITCODE` or whole output, never its first line.
- PowerShell: `Start-Process pwsh` for a long run takes one `-ArgumentList` string with the script path quoted inside; a
  comma or array argument goes through `-Command "& '<path>' -Order 'a,b'"`, every comma value quoted (`-File` splits at
  spaces, `-Command` turns an unquoted `a,b` into an array); stderr to a file, and check the process lives.

### A new Freelancer.exe symbol (the "no raw addresses" rule)
1. The address from evidence: `docs\game\README.md`, then the disassembly (`tools\research\ghidra\README.md`; `node
   tools\research\ghidra\gq.js exe dec|callers|xto|find ...`): decompile the candidate, read its callers and fields, start
   from the nearest named symbol; fallbacks: the static listing in `research\game\disasm\`, `docs\game\references.md`.
2. `tools\build\buildlock.ps1 sigtool` when `core\flexe.h` is newer than the tool; then `build\sigtool\sigtool.exe gen
   "<test install>\EXE\Freelancer.exe" code <va> [stolen bytes]` (`data <va>` for data; no padding bytes as literals). A
   detour and data in one function: add the code symbol and rebuild sigtool first, then generate the data symbols.
3. The symbol in `core\flexe.h` beside its family, with a one-line comment (what it is, where verified); used as
   `exe::Name` (`hk::Detour`, `hk::Call<F>`, `Mem<T>(sym)`, `.is(v)`).
4. `sigtool.exe check <exe> --scan` (every symbol by its signature alone; `check` reports a HOOK-OVERLAP), also against an
   upstream HD Edition install when there is one.
5. The fact into `docs\game\README.md` in the same commit ("not verified in game" until it is); re-seed the disassembler
   project (`tools\research\ghidra\ghidra.ps1 -Seed`). Hooks chain: a detour follows an existing JMP, a vtable or IAT
   patch calls the previous pointer; never take an address exclusively, never change game logic.

### The regrowth guard (`tools\lean.ps1`, 25 Nov)
- Run by the pre-commit hook (`lean.ps1 -Staged`) and by hand (`lean.ps1`: a report of the whole tree). It refuses what a
  commit ADDS: a top-level folder missing from the map in section 3; a file under `tools\` without its row in
  `tools\README.md` (under `tools\bench\` each file by name, there or in its folder's README); a dated diary heading; session
  narrative in a document (an italic date line, "on `<date>` we ...", "round `<n>`", the reports of agents: a date on a fact,
  "verified 25 Oct 2026", is fine); a `.md` over its cap (`docs\STATE.md` 8 KB, `docs\game\**` and `docs\data\**` 80 KB, every other
  40 KB); a folder of `.md` files (each one, the root's own files too) over its file-count or total-size budget, or a new one, or a folder on disk in `research\` under no heading of `research\README.md` (the budgets: the table in `lean.ps1`; raising one is a maintainer decision, made only
  on the maintainer's word); an image over 300 KB; a new BMP writer call or definition in code. `CHANGELOG.md` and the
  maintainer's words file (private, not in the public copy) are exempt from the document checks.
- What stood before is reported (`OLD`), never refused; a file over its cap is refused only when the change makes it larger
  (a line added or over 64 bytes net: an in-place fix passes) or pushes it over,
  a line check only when the change raises the file's count. A git error stops it (exit 2), never a clean report.
  `lean.ps1 -SelfTest` checks the guard itself.

## 7. Testing
The how-to: `tools\test\README.md` and the harness `tools\test\harness\README.md`; where they differ from this section,
this section wins.

### Games
- **No-games flag** (22 Nov; lifted 21 Dec, OW 2590: games "on test copies"): while `..\.flvibed\no_games.flag` exists (only the maintainer sets or
  removes it), `tools\test\nogames.ps1` refuses every game start but those its EXCEPTION line names: `flbench prove`, the bench's
  worlds, the bench takeover script (not written yet), `smoke-test`. Merges go on (the merge gate below runs no game); the owed
  batch waits.
- At most 5 test games on the PC at once (21 Nov); a timing recording runs alone (17 Nov).
- A test uses only the instance its lane got (`lane.ps1 new`) or one `nets.ps1` lends (the gate pool 41-44, never named by
  hand); the tools refuse the maintainer's own copies (`tools\test\fldata.ps1` lists them) (19 Nov).
- Every test game: in the background (`deploy.ps1 -Background`), windowed (never exclusive fullscreen), muted, never taking
  focus; closed when testing ends (17 Oct; 6 Nov). A program-driven game in front mutes every active output and restores
  each after (14 Nov).
- A test restores an instance's settings byte for byte, `EXE\FLvibed\saves.ini` included (21 Nov).
- Real devices (mouse, pad, a game in front) are tested by hand; controller work otherwise runs at full scope with the
  virtual pads (29 Oct; 14 Nov).

### Test runs
- "Fewer tests during the work, leave them to the end" (22 Dec, OW 2673).
- The merge gate is `lane.ps1 verify`: the unit tests once (again since 21 Dec, OW 2591), the release and bench builds, the three
  lints and the decisions (10 Dec). The nets a change owes, bench and game, run in one batch on main (`nets.ps1 -Owed`) before
  a release or on the maintainer's word, failures bisected and fixed, flakes stay owed. While
  `features_first.flag` exists (6 Dec), verify leaves the unit tests out.
- Documents: the commit hooks only (27 Nov: "Too many checks"); one proof pair
  for what reaches the graphics card (verify names it). Shown, never failing: `bench_level1`, PAGES_BORROWED, DLL size;
  budgets FAIL (2 Dec). When main moved only in other files, merge rebases the lane; no full gate but for the bench takeover.
- A FLAKE is reported as one, never as a pass; `-AllowDirty` runs never count (21 Nov).

### Choosing a test
- Test what the change can reach, nothing it cannot; say in one line why the test covers it and what it leaves out (21 Oct).
- Cheap test first, sized to the change; bundle small changes into one run (19, 21 Oct). Tests judge quality, not
  completion (20 Oct).
- Overlap and placement tests hold the HUD up (`set hud_fade 0`) and sample every state the rule covers (7 Nov).
- Pick the fixture that reaches the subject fastest; check a practice save is representative before trusting it (18, 24 Oct).

### Driving a game test (needs games)
- Driven by game state, events and data: no fixed delays, guessed positions or screen coordinates; native interaction,
  never cursor or key emulation (17 Oct).
- Know the mission and save state before every step; never send USER_CANCEL blindly; mission scripting never stalls a
  test; every script ends with `Step-FLPopups -Now` (tutorial boxes) (17, 28 Oct; 4 Nov).
- Watch every test you started: a stuck or known-wrong run is stopped at once, diagnosed and rerun (22-23 Oct).
- Harness changes update the mission runbooks' harness lines in the same commit (17 Oct).
- Tests wait on game events the mod reports, never on round trips for real-time decisions (16 Oct).
- Verify in the release build before calling a stage done.

### Evidence
- Evidence stays in `research\experience\` (local); prune only in rounds the maintainer orders; of leg videos keep the three
  fastest runs of each leg (24 Oct; 14 Nov).

## 8. Git, privacy, releases, downloads
### Git
- Branch `main`; the development repository has no remote and is never pushed (26 Oct).
- Commit after every finished change, explicit paths only (never `-a` / `add -A`: someone may commit beside you);
  `tools\build\backup.ps1` at the end of a work package (29 Oct).
- C++ work runs in lanes, made and removed only with `tools\test\lane.ps1`; never edit another's lane (12, 13 Nov). A small
  fix (a few lines, one cause, no look change) may go straight onto main after its build and the unit tests pass (27 Nov).
- No destructive git (`reset --hard`, `clean -f`, `checkout -- <path>`, `branch -D`, `stash drop`, `-Force`) on work you
  did not make (12 Nov).
- `.gitignore` is a whitelist: never commit game files, audio, disassembly, repositories, installs, recordings.

### Privacy
- Identity `FLvibed <dev@flvibed.invalid>` (repository-local); the pre-commit hook refuses e-mail addresses, the developer's
  user name and user-profile paths; tools resolve paths from their own folder (`$PSScriptRoot`).
- Repository links stay relative; the account name appears only as the published commits' author (25 Oct) and in the project's two public addresses, where a page needs them (24 Dec; `tools/build/privacy_allow.tsv`).
- No private links of other teams (the STRATOSPHERE developers' folder) in the repository (23 Nov).

### The public repository and releases
- The public GitHub repository gets clean `git archive` exports of the development `main` (the private files are
  export-ignored in `.gitattributes`: the assistant files, the maintainer's words, the private bench folders), committed in
  `<root>\FLvibed-public` under the maintainer's identity set only there.
- Nothing public without the maintainer's word for it: push, tag, release (create or delete), GitHub post or reply, the
  Feature Tour; never a force push unless the maintainer names one (26 Oct; 12 Nov). The word "Publish" covers the release, the
  replies on fixed issues and the feature page (21 Dec, OW 2603).
- Routine without asking: local commits, package and setup builds, the privacy scan, drafting notes and the changelog (26 Oct).
- Release, in order:
  1. One in-game pass in the release build, after the last code change.
  2. The slow checks (27 Nov): `nets.ps1 -Owed` until nothing is owed (3 Dec); the full unit tests (`FLVIBED_RUN_UNIT=1 FLVIBED_SWEEP_FULL=1 buildlock.ps1 test`, after `flbench texts`), `/analyze`
     (`tools\build\analyze_check.ps1`), the sanitizers (`buildlock.ps1 testasan`, `testubsan`); optionally the proof sweep.
  3. `tools\build\package.ps1`: runs the unit tests and shows the DLL size against its reference, then builds the zip and
     the installer (`FLvibed-<version>-Setup.exe`) into `build\package\`.
  4. `tools\setup\test_setup.ps1` and `tools\setup\round_trip.ps1`: the setup installs, upgrades and uninstalls cleanly.
  5. `tools\build\compat_table.ps1`: the compatibility table of what was tried.
  6. The player notes: `tools\test\changes.py --since <last release's commit>` into `CHANGELOG.md`, with the release files'
     SHA-256 under the version.
  7. `tools\build\private_check.py` and `tools\build\export_check.ps1`: the export holds nothing private; its snapshot in a
     temp folder fetches SDL3, builds, passes the unit tests and the doc checks (what the GitHub check runs).
  8. On the maintainer's word: the export commit in the public clone, the push, the tag and the release with the installer
     beside the zip (a re-release deletes and re-creates the release) (7 Nov).
  9. Reply on the fixed GitHub issues and close them in the same pass, each reply with a frame of the fix; issues waiting
     on a reporter stay open (6 Nov).
- Taking a bad release back (each GitHub step on the maintainer's word): check the way back with `tools\setup\round_trip.ps1 -From
  <good>`; mark `<good>` latest and `<bad>` a withdrawn prerelease; never delete a tag, release or file; the fix ships as
  the next number (18 Nov).
- Copyright: ship only spoken lines and speaker names, free and non-commercial, with the Microsoft Game Content Usage Rules
  notice; never game files or audio. The dialogue text is Microsoft's; FLvibed's timings and annotations are GPL-3.0.

### Downloads and installs
- Without asking: Freelancer tools and repositories, adoxa's site, the dependencies the work needs (SDL3-class),
  flathack's and REM's releases and sources (28-29 Oct; 23 Nov).
- How: the official source, a pinned version, checksums where published, into its own empty git-ignored folder (11 Nov).
- Ask first: drivers, system-wide installs, system settings, anything else; never run an installer silently (11 Nov).
- The upstream HD Edition clone `research\repos\freelancer-hd-edition\` is kept current by fetch + fast-forward only
  (17 Nov); other cloned reference repositories are not pulled without the maintainer's word (12 Nov).

## 9. Decisions (the maintainer's standing decisions that cut across the project)
Design decisions sit at the end of the design they govern, in `docs/design/` (HUD 2, the bench, the autopilot and
speedrun, subtitles, settings, movies). Every design decision or thought of the maintainer's goes, in the same commit,
both verbatim into the maintainer's private words file and into the design file it governs, keeping their key phrases (27 Nov). In the
design file it is folded into the rule it changes (edited in place, the superseded wording removed), never appended as
a dated log: no diaries; the lean limits and the organization rules stand (27 Nov).

### The project
- Judged against the maintainer's own project and play, pad and Steam Deck players, wider adoption (users, other mod developers); not
  a showcase of the AI method: process work must earn its keep (12 Nov).
- Not to be proposed again without new evidence: removing or parking the autopilot or speedrun; removing the classic HUD,
  FLUF, multiplayer, Windows 7 or vanilla support; release channels or a fixed rhythm; deleting the routing layer (12 Nov).
- The project's layout: "as condensed, as organized and as hierarchal as possible. The fewest duplicated, the leanest
  archiving", friendly to a human with or without AI help; by topic, not by date; history lives in git (the
  development repository), not in archive folders (22, 25 Nov). The maintainer's verbatim words stay in the development
  repository's tree (25 Nov).
- Screenshots: delete as many as possible, keeping the few that represent a version; no compression (25 Nov).

### Compatibility
- 0.5.0 supports vanilla 1.1 and HDE 0.8, the base; 0.7.1 is dropped, its install expendable; HDE's
  install choices become options in the game (19 Dec, OW 2313). Other mods: mindful, not tested yet (17 Nov).
- flathack's tools and the REM mod are crucial to the mod's future: support everything relevant from both (23 Nov).
- REM: target its 32-bit and 64-bit builds; the maintainer contacts REM's team; no REM install until the maintainer says so; every module
  as natively compatible as possible, fewest conflicts (23 Nov).
- FLMM-modded installs are normal installs: support all FLMM options, natively and user-friendly (23 Nov).
- Stay agnostic and open to two-way support of other mods; take facts from the game's data at run time; a conflict fails
  closed and never breaks the other mod (21 Nov).
- Also in scope: Steam Deck / Proton, multiplayer, Windows 7 (12 Nov).

### Releases and issues
- Release rhythm is the maintainer's on-the-spot decision (12 Nov); 0.5.0, the major release, is the next one: a beta the
  maintainer tests in their own game before anything is published (19 Nov; 21 Dec, OW 2604, 2612).
- **Issue 96's fix (arrival times as close to ground truth as possible) is a fix to merge and keep as part of the mod**
  (25 Nov).
- Requests 53 / 60 / 66: after the HUD 2 rebuild (18 Nov).
- No bug reports to other projects' repositories for now (30 Oct).
- No Windows 7 VM for now; real pads only when the maintainer says one is connected (30 Oct).

## 10. How this project is made
Made with an AI coding assistant under the maintainer's direction (`README.md` names it); contributions are reviewed by the
maintainer. Any assistant starts at `AGENTS.md`; a tool that looks for its own file name finds a one-line pointer there.

## 11. Dependencies
| Need | Version | Where to get it | Scripted | What stands in for it in tests |
|---|---|---|---|---|
| Windows | 11 (development); the DLL also targets Windows 7 to 11 and Proton | - | no | nothing: every build and tool is Windows-only |
| Visual Studio 2022, C++ desktop workload, MSVC v143 **14.44** toolset | 14.44 exactly (`build.cmd` refuses others: newer ones drop Windows 7) | Visual Studio Installer, "Individual components" | no | nothing: every target needs it |
| PowerShell | 7.x | Microsoft (winget `Microsoft.PowerShell`) | no | - |
| Node.js | a current release | nodejs.org | no | - (small tools: save codec, data tables, the disassembly shell) |
| Python | 3.13, a virtual environment at `research\tools\ocr\.venv` (local, not in git; it may be a junction to `%LOCALAPPDATA%\FLvibed\env\ocr`, section 3); the standard library, plus numpy and Pillow for the picture tools | uv | yes: `tools\setup\dev_env.ps1` (all three environments from their lock files; `-Check` reports) | - |
| SDL3 | 3.4.18, SHA-256 pinned | github.com/libsdl-org/SDL release zip | yes: `tools\build\sdl3\fetch_sdl3.ps1` | - |
| Freelancer: HD Edition (the test install) | 0.7.1 by the script, over an original Freelancer in `research\game\Vanilla\`; 0.8 by hand (`tools\test\README.md` section 5) | your own Freelancer copy and the official HD Edition installer | yes: `tools\setup\install-hde.ps1` (a UAC prompt) | the unit tests (`tests\`), the HUD Bench, offline replays (the decision check, splits, the spawn simulator, recorded traces) |
| Test copies of the game (instances) | - | made from the test install | yes: `tools\test\deploy.ps1` | **needs a real game on a local machine**: the in-game checks (nets), timing recordings, the release's in-game pass |
| A real pad, mouse, a game in front | - | - | no | the virtual pads for controller logic; **needs real hardware on a local machine** for haptics, Bluetooth and feel |
| Ghidra (research only) | 12.1.4 with JDK 21 and GhidraMCP 7.0.0 | the NSA's release zip, SHA-256 checked | no: the steps in `tools\research\ghidra\README.md` | `docs\game\` and `core\flexe.h`'s signatures |

**A remote or cloud machine:** a Windows virtual machine with Visual Studio 2022 and the 14.44 toolset can build every
target, run the unit tests, the lints, the doc checks (`tools\build\docrefs.py`, `tools\lean.ps1`), the export check and the
game-free nets (`nets.ps1 -BenchOnly`); a Linux container can only run the Python and Node tools and the doc checks. Neither
can run the game (it is not redistributable, needs your own copy installed, a graphics card and a desktop session), so the in-game
checks, the bench's pictures of a real install, real devices and the release's in-game pass stay on a local Windows PC.
