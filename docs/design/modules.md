# How FLvibed is built

For anyone reading or changing the code. FLvibed is one DLL (`FLvibed.dll`) that the game loads through `dacom.ini`. It adds a native
controller, dialogue subtitles, a flight HUD, movie handling and an autopilot to Freelancer (2003) and Freelancer: HD Edition. It has
no prerequisite beyond Windows and the game: the C runtime is linked statically, and each feature is a module the player can turn off.

## The layers
```
Freelancer.exe and its DLLs
   |  detours and vtable / import patches, every address verified by signature (core\flexe.h)
FLvibed.dll
   HOST    core\flvibed.cpp   DllMain, the [Modules] switches
           core\host\         the router: every hook two modules share, once, in a fixed order;
                              input injection, the debug channels, game fixes, the UI hit points
           modules\*\src\host each module's own hooks, installed only when the module is on
           core\loader.*      the one owner of the logic's load, unload and reload
   LOGIC   core\game\         the shared game layer, one instance: rooms, missions, space objects, AI, routes, drawing
           core\ui\           the draw kit, glyphs, the row kit, the options page, the views
           modules\*\src      each module's logic, in its own namespace
```
**The host** never reloads. It owns everything that must outlive the logic: hooks, the buses, each module's fault flag and fail-safe.
**The start** has two stages (`core\host\early.*`). `FLvibed.dll` stands first and last in dacom.ini's `[Libraries]`. First, it only
answers for the list's other lines and hands out files by `core\game\choices\view.h` ("which file for this name": a table, empty by
default; everything as installed without it); the whole start runs when the list ends, after every plugin. With the first line gone
or a DACOM it does not know (that first load is given up and remembered for the process), the last line starts it as before, without
the choices that need the first stage, and the log says so. Both stay by design: a mod
manager's dacom.ini, a new DACOM.dll or a mod on its list reader takes the first away.
**HD Edition's choices** (OW 2313) are data: `core\game\choices\rows.h`, read by `table.h`, kept and run by `core\host\chosen.*`. What
stands installed is read from the install's files (no one value fits them all: unknown, left alone); a pick becomes file rules, library
lines, libraries loaded under another's name (copied into `EXE\FLvibed\renderer\`), edited copies (`EXE\FLvibed\view\`) and bytes checked
on both sides. A value marked `own` is FLvibed's doing where the install has it not (the borderless window, a game kept running): its module
asks `chosen::View().ours` for its deed (`does display borderless`). What the game read before any library is put where that read put it (`early::Strings`, `early::Movies`).
No file of the install is written; a pick taken back leaves nothing. A pick that can keep the game from starting (`trial`) carries a mark until the
game has run 100 frames and 5 s: a start that finds it goes back to the last good one. Where only the player can judge the picture (`asks`: the
renderer, the display mode, the refresh rate) the main menu asks, in both looks; the 15 s run in the host, and with no answer the last one
comes back, those the question named alone (`trial.h`; a start that failed takes back every one), in the running game where it can (`undo`: `chosen::OnSetUp`, the game's own display setup), else at the next start. A setting an
older release had for a choice is taken over once (`was`), and where a choice stands on the options page is its row's word (`page`). Our own readers of game files ask
`choices::FileOr`; a page asks `flv_choices()`.
**The logic** is where features live. In a release it is linked into `FLvibed.dll`. In a development build it is `FLvibedLogic.dll`,
reloaded in one act while the game runs. Both builds have the same shape on purpose: a development build shaped differently from a
release would hide exactly the state bugs a reload can cause.

**Drawing, with and without the device.** What FLvibed draws is prepared apart from the Direct3D device that shows it, so a
program with no game (the design bench) runs the same preparation: `core\game\fontraster.*` rasterises and packs the fonts
with Windows' GDI and looks glyphs up, `render.*` uploads the atlas and draws; `core\game\flicons_decode.*` decodes the
game's flat icons, `flicons.*` loads them on a thread and uploads them; `gamefont::LoadFrom` resolves the game's faces from
a given DATA folder, `Load` from the running game's. HUD 2's draw kit builds its six vertex lists in `core\ui\hud2_kit.cpp`
with no device (and a seventh, `LShip`, drawn last and never recorded: the NPC ships' outlines from the source the HUD module
sets, `modules\hud\src\npcicons.*`, which bakes them from the ships' models on a worker thread; none on the bench); the fonts, faces, icons and the draw calls are behind `hud2_kit_backend.h`, which the game's
`hud2_kit_d3d8.cpp` implements (a program with no game links its own: the design bench, `build.cmd bench`, links
`tools\bench\kitlist.cpp`, which records the lists instead of drawing them; the unit tests compile the kit with it
too, so a game header that creeps into the kit fails the build). The two sides share one copy of each rule: the atlas
image and the font fingerprint (`fontraster`), the icons' cells (`flicons_decode.h`), the glyphs' colours and look
(`glyphs.h`, as functions of the setting's value). `build.cmd bench` (`tools\bench\README.md`) builds that program.

**HUD 2's game-free core is `modules\hud\src\h2\`** (`h2_frame.h` says how a frame is made): the model in (`h2_model.h`), a plan of draws
out, each element's blocks made again only when what they were made from changes, an element that fails dropped alone. The game's side
fills the model (`h2_reads.*`, `h2_*fill.h`), makes the frame off the game's thread (`h2_making.*`) and draws the plan
(`h2_game.*`, `h2_blocks.h` over `core\game\render_blocks.h`); the bench draws the same plan (`flbench core`). Docked pages, menus and
question boxes are windows of the same core (`h2_window.h`; `h2_dock*`, `h2_menus*`, `h2_ask.*`). `tools\test\module_lint.py --enforce`
refuses a game header in the core, a mutable static and a read of what the frame hands in (`BENCH_CORE`), and the unit build links it
with no game source (`tests\unit\hud2_core_test.cpp`). Pure facts beside it, by the same rules: `core\game\alefx.h` (the game's
effect files read from bytes a caller hands in) and `core\game\screens\reticle_look.*` (the arch's looks from the flown ship's own
effects, on a worker thread; offline `tools\research\reticle_looks.cpp`, `build.cmd looks`); `reticle_model.h` / `reticle_rules.h` /
`reticle_screen.cpp` (the arch's facts, each shot, launch and fall of a meter an event of its frame); `threat_model.h` / `threat_rules.h`
/ `threat_screen.cpp` (every hit report lit on its own attacker, stamped by the host: `core\host\uihooks.cpp`); `modules\hud\src\navmap_scene.*`
(the full-screen map's furniture from a `SceneIn`).

**The older HUD 2's frame** (`hud2_frame.*`, `hud2_parts.cpp`, `hud2_target.cpp`, `hud2_cue.cpp`, `hud2_click_draw.cpp`; its state as text:
`hud2_state_io.h`) stays as pure functions of what they are given, so that the bench replays the stored records (`flbench replay`,
`tools\bench\replay.*`: every host call answered from the record's tape, the lists compared with the game's; `tests\game\bench_level1.ps1`);
no game records it any more, and it goes with the prune after 0.5.0. `hud2 bench passes` writes every pass the draw kit ends in a few
frames, whoever drew it, as bytes and textures described (flpass/0; `tools\bench\FORMAT.md`). The bench keeps these sources in a library of its own
(`build\bench\flbench_hud2.dll`, `tools\bench\core\`) that its server builds again and reloads when one is saved; a constant written
`FLV_TUNE_F(name, value)` (`core\ui\tune.h`) is `constexpr` in the game and a live value there. `hud2.cpp` is still the game's side of all
of HUD 2: the native HUD switch (`hudvis`), the HUD bus, the hotspots, the give-back. What core's frame tells HUD 2 each
frame (`views::HudContext`) is in `core\ui\hud_context.h`, which includes no game header.

## The modules
| Module | Folder | Owns | Alone it gives |
|---|---|---|---|
| Core | `core\` | DLL entry, router, input injection, buses, game layer, draw kit, options page, the multiplayer rule reader and the chat lines it reads, the play session and every save's mode, the maneuver watchdog, FLUF awareness, the focus guard, the bench's silent engine (TEST ONLY, `core\host\engine.*`) | the options menu and the watchdog on any install |
| HUD | `modules\hud\` | HUD 2, the Extended HUD 2 skin, shield and reticle cues | HUD 2 on keyboard and mouse |
| Controller | `modules\controller\` | device, presets, aim, pad screens, prompt bar, on-screen keyboard, wheel, picker, groups, haptics | the full pad game on the classic HUD |
| Subtitles | `modules\subtitles\` | dialogue, chat, speakers, the display, the shipped lines | subtitles on the classic HUD |
| Movies | `modules\movies\` | fit to screen, skip | fitted movies |
| Autopilot | `modules\autopilot\` | the autopilot, situation assessment, goal queue, goal panel, bar button | the autopilot on keyboard and mouse |
| NPC | `modules\npc\` | the stall recorder and watch | the recorder |
| Display | `modules\display\` | the borderless window an install has not itself, window fit, running out of focus | window mode without the pad |
| Speedrun | `modules\speedrun\` | clock, split detector (its rules pure in `split_rules.h`), LiveSplit client, the New Game list on keyboard and mouse | timer and splits; with the Controller on, its prompt is the one |

A module is a namespace, a folder and a switch: a row of `[Modules]` in `EXE\FLvibed.ini`. A row that is absent inherits from the
module it was cut out of (`hud`, `autopilot`, `speedrun`, `display` and `npc` from `controller`, `movies` from `subtitles`). A module
that is off installs nothing. `safe = 1` turns everything off, for troubleshooting. With both `subtitles = 0` and `controller = 0` nothing
starts, whatever the other rows say: "alone" above means with one of those two on, because the debug channels and the logs hang on them.
The options page sets every row and keeps one of those two on. Its save writes what the next start would otherwise change: an absent row
stays absent while it would inherit the value anyway, and a parent turned off writes the children that stay on (`modules::ToWrite`).

`server\` holds the optional server plugin. `subtitles\review\` is where the subtitle text is authored: speech recognition, alignment
and a review tool. It is no part of the DLL and publishes its products into `modules\subtitles\data\`.

## How the parts talk
**Dependencies point one way: a module uses core, never another module.** `tools\test\module_lint.py` fails on any include that crosses, and
the namespaces make such a call fail to link. Module to module runs through core:

| A module needs | It uses |
|---|---|
| a place in the frame, a draw pass, init, shutdown, a debug verb, a game event | a slot in `core\game\modslots.h`, called at a fixed place, so an off module is an empty slot and the order cannot drift |
| to read a module that may be off | a view in `core\ui\views.h`, with a helper that behaves as without that module when the view is null |
| a host service | `core\game\hostcalls.h` |
| settings | a registry over `core\settings.h`, shared through `core\settings_bus.*`; the options page reads every registry through the bus. A changed default reaches files saved before it through the section's `settings_rev` and its `Carry` rows (`core\settings.h`) |
| the time | `core\clock.h` (`flclock::`): game time (logic only: `core\game\gameclock.h`), wall time (in bench mode the virtual clock's: `core\host\clockhost.*`, `core\clock_virtual.h`; the logic's reader comes through `LogicApi::clock`) and cost timers. A direct clock read elsewhere is refused by `tools\test\clock_lint.py`; today's files are its baseline, which only shrinks |
| the screen layout of another part | `core\hud_bus.*`, a published read-only view; a missing publisher means stale, absent, classic behaviour |
| its lines drawn by HUD 2 | a board in `core\ui\`: `subsbox.h` (subtitles), `talk.h` (the spoken line, the side chat); what HUD 2 does not draw the module draws |
| held input | `core\game\flightio.*` over `core\host\input.*`: one slot per command, tagged with the maintainer that last claimed it (`core\game\input_rules.h` says who may); a release is for everyone, the frame claims again in the same pass |

**The autopilot keeps working if the game isn't paused.** No window, menu or page stops it: under a NeuroNet window or the options page it
flies on (`inputrules::FliesUnderWindow`, the frame row `Window`), and the window keeps the pad, the keys and the cursor. `flightio::UnderWindow`
tells the flight so: it reads no pad, moves no cursor, and gives the guns a world point. Only the pause holds it.

**One frame order.** `core\game\coreframe.*` runs the logic's frame and draw passes in one sequence for every combination of modules.
The router's table keeps the hooks in a fixed order. The mode's rules are pure in `core\game\modeflow.h` (the detection from the
frame's facts, the 3-frame debounce, what a mode change does); `core\game\gamemode.cpp` reads the facts and the frame carries out
the effects, so the unit tests hold the rules without the game.

**A fault stops one module, and gives the game back.** The Autopilot, HUD, Speedrun and NPC modules run inside the Controller's entry (or, with
the controller off, core's page host), and every way into them is guarded: a slot through `modslots::Frame` and its neighbours, a view
through `modslots::Guard`, so it makes no difference who called. A fault empties that module's slot and view at once, so the rest of the
frame behaves as with it off, and logs which module it was. At the top of the next frame its `Fault` slot gives the game back what it
changed, each step under its own guard. A fault in the entry itself stops that entry: the Controller's (or core's page host), the
Subtitles', the Movies', each with its flag and fail-safe in the host; the other entries play on. That fail-safe at once releases held
keys, steering and the cursor, and the Controller's entry or core's page host then gives back through `OnFault` what its modules changed; the
Subtitles' entry has none, so the maneuver bar and comm window it moved stay moved until a restart. `tests\game\fault_giveback.ps1` breaks both on purpose.

## How it builds
`build.cmd` is the only build; run it through `tools\build\buildlock.ps1 <target>`. It compiles every module source through a generated
wrapper: `core\pre.h` first, then the source inside `namespace flv_<module>_<host|impl>`. That has three consequences:

- Modules link into one DLL without name clashes.
- **Every system header a module uses must be in `core\pre.h`**: it is included before the namespace.
- **Never forward-declare a core type in a module header; include it.** `core\game` is one instance at global scope, and a logic wrapper
  includes every core header first, so a declaration inside a namespace would be a second, different type. `tools\build\core_once.py` proves
  the one instance from the link map.

**The toolset is pinned:** MSVC 14.44 for every target, because later toolsets no longer target Windows 7. `build.cmd` stops if it is missing, or if the toolset's
`yvals_core.h` has lost its Windows 7 level; SDL3's cached library is stamped with the toolset; `tools\build\win7_check.ps1` refuses a binary with a newer part in it.

Targets: `dev` (default), `impl` (the logic alone), `release`, `test` (the host-free unit tests in `tests\`, linked and run, no game), `sigtool`, `setup`, `flhook` (the server plugin), `mptest` (the local test server's tools), `spawnsim` (the offline encounter spawn simulator `tools\research\spawnsim\`; its core, `core\game\spawnsim.*`, also makes the map's influence cells).

## Rules the code keeps
- **No raw addresses.** Every hooked, called, read or compared Freelancer.exe address is a symbol in `core\flexe.h` with its signature.
  The host and the logic each verify the table at startup. A mismatch fails closed: that hook, call or read is refused and logged, and
  only its feature stops. The verified facts behind the symbols are in [docs\game\README.md](../game/README.md).
- **Hooks chain.** Detours follow an existing jump, and vtable and import patches call the previous pointer. Other plugins may hook the
  same address: never take one exclusively, never change game logic.
- **Reload.** The host and the logic match exactly: the loader loads only a logic built with the host's interface number
  (`kLogicApiVersion` in `core\loader.h`), and refuses any other with the log line "logic: not loaded: ... built for interface N, this
  FLvibed.dll has M (restart the game to load it)", so its modules stay off until a restart. Bump that number with every change to what
  crosses between host and logic (a module's `HostApi` or `ImplApi`, `core\logic\core_api.h`, the buses, `core\game\hostcalls.h`, a
  shared block, any host type the logic reads). A new host function is then simply a new field, called with no version check; a hot
  reload works while the host is unchanged, and a host change means a restart. Logic-side patches, window classes and threads need a
  teardown, because a reload frees that code (on that condition a module without a host part may keep a hook there: the lead crosses, `hudvis.cpp`).
- **Nothing player-facing moves.** Ini files, sections, keys, defaults, log names and folders stay as they are, whichever module owns
  them. So `[Controller]` holds rows of the HUD, Speedrun and Display modules, and one section may have several owners.
- **Comments** follow [docs\design\modules.md](modules.md); `tools\test\comment_lint.py` reports what breaks them.

## Adding a module
1. Make `modules\<name>\src\` and its `README.md` map, and add its namespace to `build.cmd` (`:wrapmodule` for logic, `:wrappart` for a host
   part) and to `MODULES` in `tools\build\core_once.py`. A host part also needs its `Start` in `core\flvibed.cpp`, under its row.
2. Add its slot to the enum and its name to `kNames` in `core\game\modslots.h`, a `<name>_module.cpp` with the slot table and `extern "C" flv_<name>_module()`, and
   fill the slot in `core\logic\modules.cpp`. `Frame` and `Draw` are called per slot: add the call in `core\game\coreframe.cpp` and in
   `core\logic\core_page.cpp`, or the module never runs. Views go in `Attach` and `Detach`; what it changes in the game goes back in
   `Shutdown` and `Fault`. A module that logs starts its `Init` with `LogJoin(hostcalls::g.LogWrite)`, or its lines vanish: it writes to
   its entry's log. Every view entry goes through `modslots::Guard<slot, fn>::Call`, or a fault there stops the whole entry; its `Fault`
   gives back what a stopped module no longer hears (the HUD's state blocks, since `DeviceLost` no longer reaches it).
3. Add its `[Modules]` row in `core\modules_rules.h` (`Row`, `kRowNames`, `kInherits`, and `tests\unit\modules_rules_test.cpp`), with a default
   that changes nothing for existing players, in `kModuleDefs` and `kModuleDefaults` of `core\flvibed.cpp`, as a `mod_<name>` row of the
   Feature Tour with its entry in `ALIASES` of `tools\research\ui_meta.py`, and in `$rows` of `tools\test\deploy.ps1`.
4. Reach the rest only through the doors above. A hook only it needs goes in its own host part; a hook a second module needs moves to
   `core\host\`. A setting whose row stays in another module's registry is a macro in `core\ui\shared_rows.h`, listed in both tables
   (`core\logic\alone.cpp` with the module that reads it), with its owner in `RowOwner` (`core\ui\options_page.cpp`) and the Feature Tour.
5. List its files, settings and verbs in `docs\data\module_map.tsv`, its folder in `FOLDER` of `tools\test\module_lint.py` and its zone in `tools\test\hud_zones.tsv`, add a test that includes its
   pure headers, and run `tools\test\module_lint.py --enforce`. A file it writes at run time goes in `tools\setup\setup.cpp` and its test. Note
   that `.gitignore` is a whitelist: check that new files are really tracked.

## Testing
Pure rules have unit tests in `tests\` (`build.cmd test`). Everything else is tested in the running game by the harness in
`tools\test\harness\` ([tools\test\harness\README.md](../../tools/test/harness/README.md)): background instances, driven by game state and the debug channels, judged on frames and
logs. Rules: [tools\test\README.md](../../tools/test/README.md). Each file's owner: `docs\data\module_map.tsv`.

## Words you will meet in these docs
| Word | Meaning |
|---|---|
| the maintainer, the user | the project's maintainer, whose decisions the docs record |
| leg | one story mission's stretch, flown by the autopilot as a timed test |
| sweep, section | the regression run `tools\test\harness\flsweep.ps1`, and one of its parts |
| gate | every mission leg once, compared with the best so far (flgate.ps1 (development history)) |
| set | several runs of one leg, to compare two settings |
| `Q<n>`, `H<n>`, `J<n>` | a package of the project's private work queue, in its tooling or its attended checks; a slice, step or probe is a part of one |
| `A37`, `A38`, `T<n>`, `U<n>`, `D<n>` | an idea's id in [docs/design/hud2.md](README.md) (T11 and T14-T35, on the assistant layer, are in a private process document); `A37` is the situation assessor and arbiter, planned in the A37 plan (a private development plan) |
| `P<n>` | a package of the split into modules, from the module split plan (a private development plan; this page is its public view) |
| the private handoff, work queue, harness notes, session hooks | files of the development repository that the public export leaves out |

## The two interfaces

Classic and HUD 2, never mixed; every source belongs to one zone (`tools\test\hud_zones.tsv`): `interfaces.md`.

## How the code comments

The standard for the source, from section 5 of the module split plan (a private development plan; `docs\design\modules.md` is its public view). Each file is read once, when it is moved: the module headers, public
APIs and the 20 largest files are rewritten by hand; the rest improves when touched. A whole-tree rewrite is not worth its tokens or
its diff noise. `tools\test\comment_lint.py` reports what breaks this; from a module's cut on, that module is what it counts first.

1. **Every file opens with a header:** what the file is and what it owns, in a line or three, before the first `#include`.
2. **Say what and why, not who and when.** A comment explains what the code cannot: the reason, the game fact behind it, the trap. It
   does not narrate how it came to be.
3. **No dated narrative, version history or owner quotes in code.** Those belong to the docs and git. A date in a comment is
   allowed where it is evidence for a measured fact a reader must weigh, and then the fact comes first.
4. **Point, do not repeat.** A game fact lives in `docs\game\README.md` or `docs\game`; the comment names the section.
5. **Public interfaces are the documentation:** a header says what each entry does, what it needs, and how it fails.
6. **Plain words.** Name things as the code does; no abbreviation a third party would have to guess.

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **C2** `hk::Detour` chains only an `E9` jump; Discovery's client hook takes `HandleKey` 0x576410 with `mov ecx,imm32; jmp ecx`. Chain that form and `push imm32; ret`, or hook one level up at `WinKey` 0x577850 (open; open. 855745b: still only an E9 is chained at an entry; da1363f ...)
- **C3** Log the exe's FileVersion at startup and refuse clearly ("unsupported exe") when it is not 1.1 (Crossfire installs require a 1.0 exe and run from a launcher-built `EXE2`) (open; open. 855745b: more relevant - FLvibed now runs on vanilla 1.1 ...)
- **C5** Save path only from `GetUserDataPath` (FLUF may redirect; Discovery's launcher deletes Accts\SinglePlayer\.fl when `Restart.fl` is present); fixtures never there on such installs (open. (Correction 24 Oct 2026, 1defa3f: the 00:10 partial check ...)
- **C6** Signature regression against the HDE upstream exe with FLSharp 0.9.2 loaded (the second compatibility target); since 21 Oct 2026 incl. `exe::HudCommInstance` (6806e2e); since 25 Oct 2026 (abf84ac) also the 24 UI-build symbols ... (open (static half done). 855745b: static 195 / 195 on the upstream ...)
- **D2** The loot freeze: the native form of adoxa's Check Loot Volume (Common.dll, one check), after a test proves it in HDE (candidate, needs the maintainer: it changes game logic)
- **D3** Dynamic difficulty as an opt-in module: recent combat outcomes in, encounter-boundary pacing levers out, story ships and timed runs untouched (awaiting the maintainer's scope)
- **D4** Take wealth out of the scene test (a job's threshold, or NPC rank at spawn), so rich players still get attacked (awaiting the maintainer's scope; the maintainer: declining is expected behaviour)

## Decisions
The maintainer's standing decisions on the architecture (the latest word wins).

- One DLL with no prerequisite beyond Windows and the game; each feature a module that works alone and together and that
  the player can turn off (Oct-Nov 2026).
- The classic HUD and HUD 2 are never mixed: `hud_style` selects one on every device (13 Nov 2026, decision 77;
  `interfaces.md`).
- Fail closed: an address that does not verify stops only its own feature; hooks chain and never change game logic
  (18 Oct 2026, the guiding principles).
- The structure stays legible to a human; a structural change updates this page and the module maps in its commit (11 Nov
  2026).
- No dated narrative, version history or owner quotes in code comments (the comment rules above).
- Changes to game logic (the loot freeze D2, dynamic difficulty D3, wealth and attacks D4) wait for the maintainer's scope.
