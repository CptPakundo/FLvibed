# AGENTS.md: working on FLvibed (for any coding assistant, and for people in a hurry)

FLvibed is one Windows DLL (32-bit C++) for Freelancer: HD Edition 0.8 and the original Freelancer 1.1: controller
support, dialogue subtitles, HUD 2 (its own interface), movie handling, an autopilot and speedrun tools. Each feature is a
module (`modules\`) over a shared core (`core\`), working alone and together. `README.md` is the players' page,
`CONTRIBUTING.md` the full guide for contributors (where this file and it differ, CONTRIBUTING.md wins), `docs\STATE.md`
where the work stands and what comes next.

## Build and test (Windows, PowerShell 7; toolchain: CONTRIBUTING.md "Dependencies")
| What | Command (run by full path) | Expected |
|---|---|---|
| Once per clone | `tools\build\sdl3\fetch_sdl3.ps1`; `subtitles\review\tools\install-hooks.ps1` | the pinned SDL3 checked; the pre-commit chain installed |
| Unit tests (no game) | `tools\build\buildlock.ps1 test` | exit 0; `build\test\fltest.exe` the last line counts tests, checks and 0 failures (about 5 minutes with the build). Only linked while a local `..\.flvibed\features_first.flag` exists (`FLVIBED_RUN_UNIT=1` runs them) |
| One test | `build\test\fltest.exe -only flhash` | `#fltest-counts <checks> 0 0` |
| The players' DLL | `tools\build\buildlock.ps1 release` | `build\release\FLvibed.dll`, no new warnings |
| The HUD Bench (no game) | `tools\build\buildlock.ps1 bench` | `build\bench\flbench.exe`; how to use it: `tools\bench\README.md` |
| Regrowth guard, doc links | `tools\lean.ps1`; `<python> -I tools\build\docrefs.py` | lean: 0 new; docrefs: "all resolve" |

Build only through `tools\build\buildlock.ps1` (one build per checkout at a time). In-game checks need a game install and
are described in `tools\test\README.md`; they are the one part that needs a real game on a local Windows machine.

## Invariants (break none of these)
- **No game while the maintainer's local no-games switch exists** (`..\.flvibed\no_games.flag`, the local state outside the repository: `CONTRIBUTING.md` section 3 "Local state"; the
  tools refuse through `tools\test\nogames.ps1`). Without it: games only on test copies (`Install\instances\<n>`), in the
  background, windowed, muted; never the maintainer's own install.
- **Commit by explicit path** (`git commit -- <paths>`), never `-a` / `add -A`: someone may be committing beside you. One
  change per commit; a restructure keeps behaviour and is its own commit.
- **The development repository has no remote: never push it.** Nothing public (the public repository, a tag, a release, a
  GitHub post or reply, the online Feature Tour) without the maintainer's word.
- **No raw addresses:** every Freelancer.exe address is a symbol in `core\flexe.h`, checked by its byte signature at
  start-up; a module never hard-codes one.
- **Game facts are cited, never guessed:** code, data, `docs\game\`, the disassembly (`tools\research\ghidra\README.md`),
  with file:line or the run folder.
- **What the player sees changes only when asked**; a look change needs a design the maintainer approved first.
- A fix adds a check (`tests\unit\`, or a script in `tests\game\`) only when the bug could plausibly return.
- Never commit game files, audio, extracted game data beyond what the code needs, or disassembly; subtitle text only
  through `subtitles\review\` (its hook publishes `modules\subtitles\data\`).
- Documents by topic, current truth only (no dated diary); `docs\STATE.md` at most 8 KB; the pre-commit hook runs
  `tools\lean.ps1 -Staged` and the doc link check.
- Tools resolve paths from their own folder: run them by full path; `.ps1` in PowerShell 7; Python tools with the
  project's interpreter (`research\tools\ocr\.venv\Scripts\python.exe -I`).

## Your first change (a unit-tested change, end to end)
1. Read `docs\STATE.md` (what is next) and the map of the module you touch (`modules\<name>\README.md`).
2. Find the host-free test that reaches the code (`tests\unit\*.cpp`; for example `tests\unit\flhash_test.cpp` covers
   `core\game\flhash.cpp`). A new test is `void Test_<name>()` in `tests\unit\<name>_test.cpp`, listed in `tests\unit\main.cpp`'s table.
3. Write the failing check first: `tools\build\buildlock.ps1 test`, then `build\test\fltest.exe -only <name>` shows it fail.
4. Change the code until all tests pass; `tools\build\buildlock.ps1 release` builds with no new warnings.
5. Code the game runs goes through a lane (a separate working copy with its own branch, build and test copy):
   `tools\test\lane.ps1 new <name> -Instance <n>`, work there, then `lane.ps1 verify <name>` (the unit tests once, the
   build of what changed, the lints; no game), `tools\test\nets.ps1 -Lane <lane folder> -Changed -Verify -BenchOnly`
   (no game; game nets owed), `lane.ps1 merge <name>`. A small fix may go straight onto main after step 4.
6. Commit by path; the message says what changed and how it was tested. A visible change also updates its design in
   `docs\design\` and the Feature Tour (`docs\data\spec\tour.html`, then `tools\build\spec_page.py`).

## Read on
- `CONTRIBUTING.md`: the map of the tree (3), the words used (4), the rules (6-8), the standing decisions (9), the
  dependencies.
- `docs\STATE.md` (roadmap: next up, open decisions, considered and left); `docs\design\README.md` (one design per feature);
  `docs\game\README.md` (verified game facts); `tools\README.md` (every tool); `tools\test\README.md` (testing, known flaky
  checks); `tools\bench\README.md` (the HUD Bench).
- The optional assistant layer in `tools\ai\` (not in the public copy; nothing depends on it).
