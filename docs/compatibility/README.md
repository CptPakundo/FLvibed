# Compatibility: installs, mods and plugins, and how FLvibed copes

**Scope** (the maintainer, 17 and 23 Nov, 19 Dec 2026; `CONTRIBUTING.md` section 9): 0.5.0 supports vanilla Freelancer 1.1 and HD
Edition 0.8, the base; 0.7.1, the base before, is dropped.
FLMM-modded installs are normal installs. flathack's tools and REM (32- and 64-bit) are crucial to the future; STRATOSPHERE
is a target. Other mods: mindful, not tested yet. Stay agnostic: take facts from the game's data at run time; a conflict
fails closed and never breaks the other mod; nothing is reported upstream without the maintainer's word.

How each install was last tried: `docs\compatibility.tsv`, one folder up (written by `tools\build\compat_table.ps1`, which has no
row for 0.8 as the base yet: section 3 says how that one was last tried). Notes a project: the other pages of this folder.

## 1. How FLvibed stays robust across executables and mods
- Every Freelancer.exe address is checked by a signature at start-up (`core\flexe.h`, `sigtool`); an address that does not
  hold fails closed (the feature it serves stands down, the rest runs). `sigtool check --scan <exe>` lists what resolves.
- Hooks chain, never exclusive: pointer swaps and detours follow a jump another plugin wrote (`hk::Detour`), read a
  class's original vtable entries from the module's file when the live slot ends at a foreign pointer (`hk::VtableSlot`),
  and read code from the file when another plugin patched it (`hk::FindInModuleOriginal`).
- Game facts are read from the game's data at run time (ships, equipment, mass, lanes, zones, missions), so a mod's data is
  taken as it is.
- Adoxa's (Jason Hood's) classic plugins are read from their sources, not guessed (`research\tools\adoxa\`).

## 2. HD Edition 0.7.1 (the base till 19 Dec 2026)
Loaded by its `EXE\dacom.ini` / `freelancer.ini`: jflp, console, HudShift, HUDless, MP3codec, MPRep, numeric, ranks,
storyfactions, Territory, TurretZoom, WheelScroll, Zone, Hail, MultiIntro, callsign; HDE's own flplusplus, FLSharp,
HudFacility / HudWeaponGroups / HudTarget / HudStatus, DelayDisplay, gls_workaround. FLvibed works beside all of them; HUD
2 draws the status view itself, so HudStatus.dll is not needed (`modules\hud\docs\UI_HUD2.md` 3.3). With all of them on
(bench world, 20 Dec 2026, flight and docked) none is taken for a mod's own window: the one control of theirs the watch
saw (`TargetCommButton`) hangs under the game's `HUD_Target`, out of sight with it. HDE's dxwrapper
(d3d8to9) has a device Release that checks its own reference count: FLvibed keeps its device references balanced. It
hooks GetTickCount and 10 message / wait / clock calls with a Sleep(0) every 3 M thread cycles: FLvibed's game thread reads
its wall clock through GetTickCount64 (`docs\compatibility\hde_upstream_research.md (dxwrapper section)`).
The installer's options (`docs\data\HDE_OPTIONS.tsv`, `tools\setup\hde_options.ps1`): no option breaks an address; the
options that change files FLvibed reads (the flat icon sheet `buttontextures.txm`, text IDs) are read at run time.

## 3. HD Edition 0.8 (the base)
**Last tried** 22 Dec 2026 with FLvibed 0.5.0 (builds of that day, on several test copies): menus, docked pages, flight, a fight.
**Instance `hde08`** (19 Dec 2026) is what bench worlds are made from (`install=instance`: the old base): `hde_upstream` copied, then 13 files from tag 0.8 (the 5 that work:
`li_rad_launcher.cmp`, `faction_prop.ini`, `s019a_offer_syd_li_01_cityscape_01.thn`, `FLSharp.ini`, the DxWrapper `d3d8.dll`; the rest
licences and readmes). Every file of the tag compared by hash: 2,967 equal, 38 stand under the name an installer's choice gives
them, 3 gave theirs to such a one (theirs: `_vanilla`), 10 are edited by the installer's choices (its exe bytes, `dacom.ini`,
`flplusplus.ini`, `keymap.ini`, ...). It holds none of FLvibed's files but the line in `dacom.ini`.
The clone `research\repos\freelancer-hd-edition\` is kept current by fetch + fast-forward; instance `hde_upstream` is
built from it with FLSharp 0.9.2. Rebuilt from `adbef1a` 3 Dec 2026: the launch check, Assert-FLNoFullscreen and
Assert-FLDataSeparate pass; sigtool check --scan: 410 of 410 addresses right. At `935a9c7` (17 Nov 2026): Freelancer.exe is
patched from `FLDOCS\BinaryEdits.patch` (FLStaticPatch: ~25 small code edits, the 4 GB flag); DALib's change does not touch
the `Engine` export FLvibed reads; DxWrapper 1.9 adds keys, all 0; the FLHook binaries still export all 9 names `server\flhook\FLHook.def` imports; Common.dll drops the
docking initiation distance limit (0.7.1 multiplies it by 5). Mission script changes: the end of each runbook
in `docs\game\missions\`. Details:
`compatibility\hde_upstream_research.md`.
**The installer's choices from the game** (19 Dec 2026; how: `docs\design\modules.md`, "HD Edition's choices"): 42 rows in
`core\game\choices\rows.h`, none needs a file of HD Edition's changed or renamed. Facts they stand on:
- Windows gives RP8's `d3d8.dll` to a library of that name already loaded: each of HD Edition's four works from a folder of FLvibed's
  under its plain name, ReShade as `d3d9.dll` (DxWrapper) or `dxgi.dll` (dgVoodoo) too. ReShade writes its own `ReShade.ini` again.
- `dxwrapper.ini` and `dgVoodoo.conf` are read through kernel32, `ReShadePreset.ini` through ReShade's import of CreateFileW.
- MPRep.dll writes the level gate's jump anew as it loads: level limits apply at the next start. HD Edition's setup does it for
  multiplayer too; a server may refuse a ship or part below its level.
- On 1.1 these stand: anti-aliasing, filter, the three distances, level limits, scene skip, saves' folder, sound in the
  background, target view (19 Dec 2026), and since 22 Dec the display mode, running in the background and the startup movies;
  the others' files are not there and they are not offered.

## 4. Vanilla Freelancer 1.1
- The CD install (1.0) with the official 1.1 patch (it replaces Common, Server, Content, RemoteClient, DALib and the exe);
  instance `vanilla11`. A player needs only the official installer and patch.
- Signatures: all resolve (13 re-cut to code identical in both exes; 2 found by search).
- Last full run, 17 Nov 2026 on 0.4.8: the launch check, the new-player net and the station pages (NeuroNet pages 122 /
  122 against HD Edition's baselines) pass.
- What differs (25 Oct 2026, release build): no HudShift, so the classic maneuver bar cannot move (refused, logged); the
  game's universe files are BINI (read since 29 Oct 2026); the flat icon sheet is vanilla's smaller one; vanilla's mission
  strings carry a `%M` the formatter drops (HUD 2 formats objectives through the game, `UI_HUD2.md` 4); at 4:3 the comm
  portrait goes beside its line. Everything else (movies, subtitles, rooms on the pad, HUD 2, the classic HUD, the
  autopilot and harness, the pause menu, sound) works.
- Vanilla 1.0 against HD Edition 0.7.1 data: `node tools\research\flmeta.js --data research\game\vanilla_text`.

## 5. FLMM (FL Mod Manager 2.0e; the note `compatibility\flmm.md`)
The maintainer, 23 Nov 2026: "Let's support all FLMM options ... natively, intuitively and be user-friendly at it".
- The facts: FLvibed loads only through `EXE\dacom.ini [Libraries]`; FLMM switching a mod on moves the game's file into
  `flmmbak\<mod>\<path>` and copies (or hard-links) the mod's; switching off deletes and moves back with no comparison; a
  `[Libraries]` line naming a missing DLL is skipped (DACOM logs it and goes on); DACOM's `@include` reads beside the
  including file and skips a missing one.
- Built in the setup (`tools\setup\setup.cpp`; 144 checks in `tools\setup\test_setup.ps1`): the line goes into every
  saved copy `flmmbak\<mod>\EXE\dacom.ini`, so any switch-off order, a reorder or "Restore backups" keeps FLvibed; dacom.ini
  is written as a new file (a hard-linked mod's own copy stays untouched); read-only is kept; an uninstall takes the line
  out of every copy; a mod (or STRATOSPHERE's play test) that replaces dacom.ini is mended by running the setup again,
  which says why in plain words; broken copies are warnings; with FLMM present the setup explains it in one paragraph.
- Parked in lane flmmsetup (waits for a game check): listing FLvibed in the game's own `FL_DevOnlyLibs.ini` include, so a
  mod's dacom.ini keeps loading it.
- Not chosen: FLvibed as an FLMM package (a conflict on dacom.ini with every mod that ships one); mending at run time.

## 6. FLUF (the note `compatibility\fluf.md`)
Tested build nightly-2026-10-16, both load orders (26 Oct 2026). The FLUF-awareness layer (`core\fluf.*`, served on the
HUD bus as `ReadFluf`; rules in `core\fluf_rules.h`, unit tests `fluf_hooks`, `fluf_probe`):
- Detect once by FLUF.dll's PE stamp + size; read FLUF's open ImGui windows through its exported ImGui for the known build.
- Keep-outs: the docked overlay's parts and the flight HUD's panels ease to 0.15 alpha under a FLUF window; the prompt lane and the
  subtitles keep clear. `fluf_windows` 0 IGNORE, 1 PLAYER WINDOWS, 2 ALL (default).
- Input: while FLUF's text box has the keys or its command palette is open, FLvibed's keys yield. FLvibed binds no key
  FLUF claims.
- Hooks: FLvibed and FLUF's detours both run in either order; Evade's vtable slot is FLUF's (FLvibed leaves it and dodges
  with its own slides); the economy hooks chain over FLUF's server pointers; the lane law is read from the original code.
- Recorded FLUF effects (not FLvibed's): its universe cache reads 2-value `pos` lines as 3-value vectors (endless error
  boxes on some data); its first run sets the resolution to the screen; looser chase camera; its Debug Window covers the top
  left. FLUF's Alt+Enter flips the fullscreen byte.

## 7. Other mods and plugins
| Mod / plugin | What it changes | FLvibed |
|---|---|---|
| StoryLvl (adoxa) | the money a story level needs (Content.dll table) | read from the game |
| EngClass | engines and power plants as mountable classed equipment | handled in `tools\research\flmeta.js` and the fit rules |
| Moors | player ships may use moors | the game's dock rule from `mission_property` and the docking spheres |
| Lane Speed | `lane_speed` per lane ring archetype | the autopilot learns each lane's speed (`route::LearnLaneSpeed`) |
| Match Job | job difficulty by level | the offers seen are the truth; unvisited boards estimated |
| Equip Mass | equipment and cargo add mass | the flight model reads the mass at run time |
| Damage Per Fire, Critical Hit, Healing, Random Damage | damage rules | not modelled in the combat model |
| Trade Lane Fail, Jump Out Point, Random Jumps, Dock Key | lane failures, jump exits, locked docks | travel re-plans on disruption and after jumps (not tested) |
| The LAN list's IPv6 fix (HDE's exe, FLUF) | Freelancer.exe 0x5ACF6A | FLvibed writes the same fix only over vanilla 1.1's own bytes |
| Mods replacing recordings | intro movies, scene mixes | recognised by the file (duration and size; `movie.cpp`, `mixcues.cpp`), not only the name: a replaced recording gets no wrong subtitles |
| FrontierSpace 1.75.6 (built on HDE 0.6) | its `patches.ini` 0x1B16CC = 1 is exclusive fullscreen; dock range 10 km; no startup movies | `deploy.ps1` refuses a fullscreen start; the autopilot flies the game's Goto to the dock range (`DockBeyondRange`, `tests\game\dock_far.ps1`); its FLPatch rows and plugins meet no FLvibed symbol but the LAN filter. On a bench world, 20 Dec 2026: HUD 2 stands, the mod's HUD is out of sight (drive row `hudgone`), the five Neural Net windows, the ship, equipment and commodity dealers, the job board and the news open with the mod's data |
| A mod's own window made of the game's controls | a top-level control of a name the game has no piece of, made by another module | known by its maker (`core\game\screens\modwindows.h`; debug `modwindows`); it stays as the mod made it, HUD 2's parts under its pieces dim and the presses on them are its own, the room between them HUD 2's; a docked page, a Neural Net page and a menu leave the screen free where its pieces stand, with a margin (`modwindows.h` Panels), and take no press there; each such panel of a window that takes presses stands in HUD 2's frame, its ground under the mod's controls (`h2_game.cpp` ModFrames) (drive row `modwin`, with a test window: neither Freelancer 1.1 nor HD Edition 0.8 has a mod with one). Not seen: what a mod draws itself (ImGui, its own Direct3D); a window of models alone counts only with its texts and buttons |
| A mod's own alert beside the game's four | a picture put under the game's `Targetable_Objects`, of a name the game has no piece of, made by another module | HUD 2 shows it as a row of the Neural Net panel with the mod's own picture (its `.3db`'s) and its control's name as words, for as long as the mod shows it, a blink bridged; the game's drawing of it is off meanwhile (drive row `modalert`, with a test alert: no install on disk is known to have one). A text alone, or a picture of another file kind, stays as the mod made it |
| flathack, REM, STRATOSPHERE, Crossfire, Discovery, Starport, FLSharp | see their notes | after 0.5.0 (`docs\design\plan_050.md` F); no REM install until the maintainer says |

## 8. Player installs
The published files installed the way a player does (the setup and the zip by hand, into folders stripped of every FLvibed
file) start on HD Edition 0.7.1 and vanilla 1.1, write only their own settings files, and uninstall cleanly (first done on
v0.1, 26 Oct 2026; the release steps repeat it: `tools\setup\round_trip.ps1`, `tests\game\new_player.ps1`).

## Open ideas
- FLSharp 0.8.0 (the test install) against 0.9.2 (upstream): the biggest plugin change between the two HD Edition targets.
- Crossfire (a launcher-built exe, a packed anticheat that enumerates modules: a multiplayer ban risk) and Discovery: scope
  waits for the maintainer (regression and caveats, or support).
- Read at run time, never assume: cruise speed per engine (MultiCruise), NPC rank (MatchPlayer), docking types and cargo
  volume rules (Discovery).
- The upstream exe is large-address aware (4 GB) while 0.7.1's is not: a constraint on anything that loads models.
- A REM build of the bench; the bench embedded in STRATOSPHERE; FLUF's `ui_overhaul` dealer against FLvibed's pad screens
(not checked); Discovery's FLUF build; FLUF on HDE's exe without HDE's plugins.
