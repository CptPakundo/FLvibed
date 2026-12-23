# The test harness: flctl.ps1, flsub.ps1, the debug channels

A reference of the harness functions and the in-game debug commands. How and when to test: `..\README.md`; the rules:
`..\..\..\CONTRIBUTING.md` section 7. Each function's parameters are in its own source; each debug verb's exact syntax is
its usage line (`core\game\debugverbs.*`, the pad's `modules\controller\src\impl\pad_verbs.cpp`, the shared ones
`core\game\room.cpp`, each module's `Command()`).

## 1. Loading it
- PowerShell only, never from Bash; dot-source `flctl.ps1` in every call (each call is a new process).
- `$env:FLVIBED_INSTANCE = '<n>'` points the session's harness at instance n. Instances 41-44 are the gate pool's
  (`..\gatepool.ps1`): `deploy.ps1` refuses them to a checkout that does not hold the lease.
- `deploy.ps1 -Instance <n>` gives an instance its own copies of what a game writes in place (`EXE\FLvibed\`, `EXE\grab\`,
  `EXE\FL*.txt`; `..\fldata.ps1` Split-FLInstanceOwnLinks) before the game starts.
- `flctl.ps1` holds the shared variables and dot-sources its parts in order (one scope; never load a part alone; a new
  function goes into the part of its topic; `deploy.ps1` parse-checks every `*.ps1`):
| Part | Holds |
|---|---|
| `flctl.core.ps1` | the debug channel, the pad, frames, the log, deadlines, waits |
| `flctl.rooms.ps1` | story state, blockers, rooms, launch, repair / restock, base stories, space waits |
| `flctl.space.ps1` | contacts, targets, docks, the game's maneuvers, cruise and teleport aids |
| `flctl.missions.ps1` | the event log, objectives, mission fights, dialogue, plan B, stalls, jobs |
| `flctl.travel.ps1` | travel, jumps, joining, formation, stop |
| `flctl.ui.ps1` | Goto-FLRoom, Select-FLItem, events |
| `flctl.saves.ps1` | scene saves (every write of `scene_saves.tsv` under `Enter-FLSceneLock`), Load-FLSave, frames, peeks, console, godmode |
| `flctl.autopilot.ps1` | combat test setup, mission ships, the autopilot, focus |

## 2. The functions (by job)
- **Core**: `Send-FL <cmd>` (a named mutex per channel: one client at a time), `Wait-FLUntil` (polls a state condition; a
  timeout prints `Get-FLStoryState`), `Get-FLMode`, `Get-FLFrame`, `Get-FLLog`, `Get-FLEvents` / `Wait-FLEvent`,
  `Set-FLDeadline`. A command is never dropped: the game answers at its next frame (`core\host\commands.cpp` Poll, in a
  dialog's own loop too), so "no answer within N ms" means the game is not running frames.
- **Boxes**: tutorial boxes, mission popups and the launch briefing are dismissed natively from every wait (`Step-FLPopups`,
  at most every 0.4 s); every script ends with `Step-FLPopups -Now`.
- **The virtual pad**: `Set-FLPad`, `Press-FLPad`, `Clear-FLPad` (merged after the pad's read, focus-free, no slot). Never
  screen coordinates: named controls, D-pad navigation, values from `state`.
- **Device-layer test pads** (`modules\controller\src\shm.h`): `Enable-FLDevPads [-Foreground]`, `Disable-FLDevPads`,
  `Set-FLDevPad -Slot 0-3 [-Connected $false] [-Buttons ..] [-LX ..]` (XInput slots: scan, hot-plug, the focus gate,
  glyph family, rumble). With `pad_backend` 1, SDL virtual pads: `Connect-FLSdlPad -Type xbox|ps5|switch ...` (test only;
  refused in multiplayer).
- **Rooms and story**: `Load-FLSave <file>` (native, by file name, from any state; saves are read at start-up, so
  `deploy.ps1 -Save` prepares one), `Goto-FLRoom <label>`, `Start-FLLaunch`, `Complete-FLBaseStory`, `Get-FLStoryState`,
  `Select-FLItem` (native click first).
- **Space**: `Get-FLContacts [-Hostile]`, `Set-FLTarget <name|id>`, `Start-FLDock [name]` (the request, the base's reply,
  the docking scene skipped), the game's maneuvers, cruise and teleport aids.
- **Autopilot**: `Start-FLTravel <object> | -Position x,y,z [-System s [-Object o]]` (the autopilot's route; no
  destination = the mission's markers), `Start-FLAutopilot`, `Save-FLSituation -Path <file> [-Expect ...]` (the arbiter's
  snapshot, `ap situation snap`).
- **Missions**: `Update-FLPlanB` (the next action from the objective text and spoken lines), `Update-FLStall`
  (`research\experience\stalls.jsonl`), the jobs' functions.
- **Speedrun legs**: `missions\Leg.ps1` (one leg from its save: the base story, then space by the objective mode;
  `-BudgetSec`, `-StallSec`), run by `flleg.ps1`; the leg history records the build from `build_info.txt`.
- **Benchmarks**: `flbench.ps1` (`Enter-FLStream`, `Invoke-FLBenchRun`, `Invoke-FLABRun` / `Invoke-FLABBench`: paired
  A/B inside a fight; `Enter-FLScenario`; results in `research\evidence\bench`).
- **Sweeps**: `flsweep.ps1 [-Parallel <N>]` (sections split over N games by their median times; only on the maintainer's word).
- **Others**: `flroute.ps1` (zones for the route planner), `flcrawl.ps1 [-PlantCheck] [-Space]` (walks every screen's
  D-pad focus graph from the main menu), `flfights.ps1`, `flrace.ps1`, `flmachine.ps1` (+ selftest), `flrundir.ps1`,
  `make-testsaves.ps1`, `mkships.py`, `mousegain\` (a read-only recorder of the game's cursor against the mouse's raw
  counts).
- **Subtitles** (`flsub.ps1`): `Send-FLS`, `Watch-FLGame` (`-LinePattern`, `-ShotMs`), `Wait-FLSShown` + `Get-FLSLast`
  (works during movies and across restarts), `Close-FLModal`, `Set-FLSIntro`.
- **Route 1's world** (`flworld.ps1`, loaded last by `flctl.ps1` / `flsub.ps1` / `fldata.ps1`, only when `FLVIBED_WORLD` is set by
  `world_net.ps1`, which flbench's world verb `net` runs): a game net's own script on a held world, the world's frames its clock;
  a net's cold start (another module set, `-Set`, a main menu at another size) is made by flbench at the net's request.
  `world_gate.ps1 -Instance <n> [-Nets ...]`: the carried game nets on four worlds in one command (about 7 min), a table of verdicts.
  `hud_hang.ps1 -Instance <n> [-Mode first,flight,queue,reload]`: the flight HUD's deadline (its worker hung on purpose): PASS a mode.
- **Dry runs**: `$env:FLV_RECORD = <file>` records every `Send-FL` command with its reply and every pad state;
  `$env:FLV_REPLAY = <file>` answers them with no game.

## 3. The debug channels and logs
- Two channels (shared memory `Local\FLControllerShm[_n]` and `Local\FLSubtitlesShm[_n]`) and two logs
  (`EXE\FLController.log`, `EXE\FLSubtitles.log`).
- **The test switch**: both channels exist only in a game started with `FLVIBED_TEST=1` in its environment (`TestSwitch`,
  `core\common.h`, read once). `deploy.ps1` sets it for the games it starts; `-NoTestSwitch` starts a player's game. A game
  without it makes the harness fail at once (`Get-FLChannelClosed`, `..\fldata.ps1`). For a support session a player can
  open it: in the game's `EXE` folder `set FLVIBED_TEST=1` then `Freelancer.exe` (PowerShell `$env:FLVIBED_TEST='1';
  .\Freelancer.exe`; Proton: `FLVIBED_TEST=1 %command%`); any program of the same user can then drive the game, so it is
  for that session only.
- `FLVIBED_WORKER_FAULT=<name>[,...]` (with the switch) plants a real fault in a worker for tests; `fault frame|draw`,
  `fault <module> frame|draw`, `fault status` test the fault isolation (`tests\game\fault*`).
- **Start values**: an instance's `FLController.ini` is the main install's copy at every start; set a value for one run
  with `deploy.ps1 -Instance <n> -Set 'hud_style=0'` (the deploy's header has the rest).
- **How a game ended**: Freelancer's crash filter ends a crashed game with the exception code as its exit code and no
  Windows event or dump. An unhandled exception also appends a block to `EXE\FLvibed_crash.log` (code, faulting address,
  the stack as module + offset, the thread; its header names the version and the DLL's link stamp). A player's block:
  `tools\build\crashsym.ps1 <log>` names every FLvibed.dll address from that release's filed symbols
  (`research\game\symbols\<version>\`, filed by `package.ps1`). `Get-FLCrashBlocks -Since <time>` returns the blocks written since a
  time; the interface nets read it from their own start.

## 4. Debug commands (the families; exact syntax from each usage line)
- **Both channels** (`core\game\`): `click <Control>`, `visible <Control>`, `hotspots`, `goto <label>`, `talkers`,
  `talk <n|offer>`, `menu <new|load|options|exit>`, `pause`, `pauseload`, `saves`, `loadsave <file>`, `pendingload`,
  `ctlinfo <Control>`; controller only: `prompttrace [reset]` (every change of the pills' decision, per frame),
  `uiskin seams` (shown controls still drawing art nobody claimed; `UI_HUD2_SKIN.md`), `uiskin jobheight`, `uiskin
  loadplace`.
- **Controller** (`debugverbs.cpp`, `pad_verbs.cpp`): `state`, `ship`, `uiitems`, `set <name> <v>` (live; `config save`
  writes the ini), `config [settings]`, `ap settings`, `bot`, `events`, `peek` / `poke` (a range with any unreadable byte
  answers "read failed"), `snap` / `diff`, `findvt <value>` (objects by vtable), `watch <addr> [len] [w|rw] [game] |
  report | stop` (a hardware data breakpoint on the game thread), `uigen` (the UI generation counter), `ai ...`, `ap ...`,
  `goals`, `owners`, `mode`, `haptics [status|table|play <effect>|stop]`, `padfallback hid|0|1|rumble`, `cue ...`, `perf
  cpu`, `hud2` (its state), `hud2 core status`, `hud2 sim`, `nnpage ...`, `page scene take`.
- **Test only** (the switch, single player): `fixeddt <fps> | off` (each frame advances 1/fps of game time, as fast as it
  draws); `wallclock virtual [fps] | off | state` (a virtual wall clock); `uitrace <frames> [file]` / `uitrace mark
  <text>` (the per-frame UI trace, `core\game\uitrace.h`).
- **UI**: `ui options [open|close|cancel] | tab <n|name> | rows | press <...> | focus <key> | default | card | state`
  (the options page; `deploy.ps1` writes `first_card = 2` so a test never stalls on the first-start card); `uibtn` (the
  native buttons; `uibtn click <1 bar|2 options page|3 pause>` through the game's own release path); `device`; `huddoor
  [reset]` (`core\ui\hud_door.h`).
- **Subtitles** (`Send-FLS`): `state`, `config`, `settings`, `set <key> <v>`, `trace 0|1`, `test`, `say <id> [voice]`,
  `nn <id>`, `chat <name>|<text>`, `clear`, `reloaddata`, `controls`, `shown [after]`, `grab` (back-buffer frames, 400 MB
  cap), `movieskip`, `layout`, `pages`, `colors [name]`, `perf`, `hud2sim on|off`, `arrowtrace start|dump`.

## 5. The interface nets' options
- `tests\game\nn_pages.ps1 [-Instance n] [-Sizes 3840x2160,1280x800] [-Forms pad,kbm] [-Places docked,space]`: LOG (against the
  game's own byte at root+0x37C), MAP, INVENTORY, STATUS, INFO.
- `tests\game\classic_frames.ps1` is RETIRED (3 Dec 2026, the maintainer: "Retire it"; the script is in git history, its
  pinned frames stay under `research\experience\runs\classic_frames\pinned\`). The bench covers its main pictures. What it
  judged that no other net does, and that is now a bench-takeover gap (`docs\design\bench_takeover_gaps.md`): the pad layer on
  the classic HUD (button badges, the legend, the prompt bar), FLvibed's options page inside the game's Options, the bar room.
- `tests\game\info_compare.ps1 [-Instance n] [-Sizes ...] [-Forms ...] [-Places ...]`: HUD 2's INFO page line by line against
  the game's NN_Help window (`nnpage info`).
- `tests\game\base_pages.ps1 -Mode check|record [-Instance n] [-Sizes ...] [-Forms pad,kbm] [-Pages ...] [-Baseline <file>]`:
  the docked pages against the recorded baseline. The walks record each page's scene at every frame grab for the bench.

## 6. Events the harness observes
Objectives, popups, comms, the mission result, death, mode, dock replies (host API v14 DockReply: 3 = queued), the
autopilot's events (target, target destroyed, decide, path, bump), the maneuver lock refusal. Read with `Get-FLEvents` /
`Wait-FLEvent`; the format in `core\host\events.*`.
