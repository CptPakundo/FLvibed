# How Freelancer works: the game facts

One home for verified facts about the game's code and data (Freelancer 1.1 as shipped by HD Edition 0.7.1, the test base till
19 Dec 2026, unless a fact says otherwise; what 0.8 changes: `docs\compatibility\README.md` section 3), for anyone writing hooks, features or tests. Look a fact up here first; when work verifies a new
one, add it to its subsystem's page in the same commit.

## Conventions
- **Addresses** are virtual addresses in `Freelancer.exe` (image base 0x400000; file offset = VA - 0x400000 for
  .text / .rdata / .data), verified in game against the HD Edition binary unless marked ("(FLUF)" etc.).
  `core\flexe.h` holds every address FLvibed uses, each checked by a signature at start-up ("Signatures" in
  `engine.md`). Read disassembly ranges with `tools\research\dis.ps1 -From 0x.. -To 0x..`; query the disassembly
  project with `node tools\research\ghidra\gq.js`. The CD's v1.0 binary (`Vanilla\Freelancer\EXE\Freelancer.exe`)
  has other addresses and its code is SafeDisc-encrypted on disk: it cannot be read or matched statically.
- **Provenance on every fact:** `[game]` measured or seen in game (with its date), `[data]` read from the install's
  files, `[gen]` a generated table, `[community]` a wiki / forum / other project (named), `[footage]` the maintainer's 2020
  playlist, `[assumed]` not verified (say so; verify before relying on it). Cite file:line or the run folder.
- **Matches the test install.** Generated tables carry the install's fingerprint; hand-written facts name the build
  they were verified on when it matters.
- **Short and findable:** one topic per section, a table where a table fits, links instead of copies. Each page opens with
  a "Where is what" list (its sections, then the headings and bold lead-ins inside each): a new fact with a bold lead-in
  gets its name there too.
- Credits: FLUF / FLSDK / ChaosMod (The Starport), flplusplus, FLHDE windowed-mode-mouse-fix, Freelancer-Decomp and
  Librelancer (`references.md`).

## The pages
| Page | Covers |
|---|---|
| `engine.md` | signatures, plugin loading, the crash filter, the frame and game state, focus and the background, the silent (hidden, stepped) engine, Direct3D 8, HD Edition, Movie.dll; display modes, resolution and DPI |
| `input.md` | mouse, keyboard and the command table, cameras and projection; the flight HUD's named controls and the pad's commands |
| `flight.md` | flight, objects, the ray test, lane permission, maneuvers, waypoints, lanes, jumps, zones; navigation and hazards |
| `ai.md` | the AI on the player ship; NPC AI (state graph, behaviours) |
| `combat.md` | the game's "in combat", targets, contacts, docking, weapons, munitions, countermeasures; what can be fought, consumables, hull damage |
| `combat_play.md` | how fights are played: the autopilot's fight rules and the maintainer's play in the 2020 playlist |
| `spawning.md` | spawning ships; encounter spawning from Content.dll |
| `rendering.md` | the interface art's draw calls; the render chain (rp8, filters, the wrapper) |
| `hud.md` | the HUD 2 readers, the HUD panels, a whole docked frame's draws, the interface's text and rich text |
| `ui.md` | the interface family (NeuroNet / FlControl): controls, messages, the NeuroNet windows, the menu screens on the pad |
| `menus.md` | main menu, load screens, pause menu, the options screen, the server interface |
| `bases.md` | base rooms and characters, the equipment dealer, the docked pages, the INFO page, the dealers |
| `windows.md` | base and NeuroNet windows: control names, window art and readers, the NeuroNet windows' facts |
| `missions.md` | saves, the live trigger table, missions, strings, how a story script runs; the story catalogue |
| `missions\` | one runbook per story mission (`M01a.md` .. `M13.md`: steps, blocks, fails, harness calls, set pieces), `SAVES.md`, `CUTSCENES.md` |
| `audio.md` | voices and dialogue audio |
| `multiplayer.md` | the client, FLServer and FLHook in multiplayer (the feature: `docs\design\multiplayer.md`) |
| `ships_equipment.md` | the player's ships and equipment (reading guide of `docs\data\SHIP_EQUIPMENT_TABLES.md`), the economy |
| `speedrun\` | the top speedruns: the study (`README.md`, `findings.md`), the leg dossier (`dossier.md`, `dossier_m12_m13.md`), the runners' per-mission studies (`runners\`) |
| `references.md` | Freelancer-Decomp: what it is and how it is used (Librelancer is the more faithful reference) |
| `world\`, `footage_scans.md` | the world-lore compendium and the footage OCR notes (private: not in the public copy) |

## Topic finder
| Topic | Page # heading |
|---|---|
| Trade lanes (riding, direction, permission) | `flight.md` # Maneuvers, waypoints, lanes, jumps, zones ("Trade lanes = ..."); # Lane permission |
| Lane spawns, patrol paths | `spawning.md` # 10. Trade lanes and patrol paths |
| Docking, dock replies and range | `flight.md` # Docking and locks; `combat.md` # Targets, contacts, docking |
| Jumps, gates, holes | `flight.md` # Maneuvers, waypoints, lanes, jumps, zones |
| Waypoints, navmarkers | `flight.md` # Waypoints vs navmarkers |
| Planets, suns, death zones, fields | `flight.md` # Navigation and hazards |
| Ray test, ship hulls | `flight.md` # Ray test |
| Targeting, contacts | `combat.md` # Targets, contacts, docking |
| Weapons, turrets, munitions | `combat.md` # Weapons, munitions, countermeasures |
| Shield and hull damage, hit effects | `combat.md` # Gun rounds and shield damage; # Hull damage |
| Nanobots, shield batteries | `combat.md` # Defensive consumables |
| How fights are played | `combat_play.md` |
| Player-ship AI, autopilot facts | `ai.md` # AI on the player ship |
| NPC AI, stalls, difficulty | `ai.md` # Hostile NPCs |
| Spawning ships, encounters, despawn | `spawning.md` |
| Saves | `missions.md` # Saves; `missions\SAVES.md` |
| Missions, triggers, story scripts | `missions.md` # The live trigger table; # How a story script runs; `missions\` |
| The story's catalogue and characters | `missions.md` # Freelancer story catalogue |
| Mouse, keyboard, commands | `input.md` # Mouse; # Keyboard / commands |
| Cameras, projection | `input.md` # Cameras and projection |
| The world's depth for a depth-tested draw (the world pass, the HUD's depth clear, the far plane) | `input.md` # Cameras and projection, "The world's depth buffer" |
| The flight HUD's panels and roots | `hud.md` # HUD panels; `ui.md` # The flight HUD's roots and hiding them |
| Text, rich text | `hud.md` # The interface's text; # The rich text |
| Interface art, the render chain | `rendering.md` |
| NeuroNet windows | `windows.md` # NeuroNet windows: what each really is; `ui.md` |
| Base rooms, dealers, docked pages | `bases.md` |
| Main menu, options, pause, load screens | `menus.md` |
| Ships, equipment, economy | `ships_equipment.md` |
| Signatures, plugin loading, crashes | `engine.md` # Signatures; # Plugin loading; # The crash filter |
| Window mode, resolution, DPI | `engine.md` # Display modes, resolution and DPI |
| Hidden / stepped engine | `engine.md` # The silent engine |
| Movies | `engine.md` # Movies |
| Voices, dialogue audio | `audio.md` |
| Multiplayer, FLHook | `multiplayer.md` |
| Speedruns | `speedrun\README.md` |

Generated tables (the game's own data; git-ignored, regenerate locally with `tools\research\kbgen.ps1`, check with
`-Check`): `docs\data\kb\` (hazards, solars, solar archetypes, guns, shields, engines, ships, loot, mission objects,
objectives and triggers; `SOURCE.txt` records the install's fingerprint). Hit effects: `docs\data\hit_effects.md`
(`tools\research\hitfx.js`). Ship and equipment tables: `docs\data\SHIP_EQUIPMENT_TABLES.md` (`tools\research\flmeta.js`).

## Older names
Until 25 Nov 2026 these facts lived in docs\FREELANCER_RE.md, docs\FREELANCER_RE_PART2.md and the knowledge base
docs\kb\ (development history only); code comments may still cite them. A section name cited from those files is a heading of the page above that covers its
subject (search the folder for the heading: `git grep -n "## <name>" docs/game`).

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **K1** Annotate `flexe.h` and the fact pages' addresses with the decomp's names (109 of 123 symbols mapped: `research\evidence\decomp\flexe_xref.txt`); grep the clone for callers/callees before reading disassembly (open; the first decomp-named entry landed ...)
- **K2** Mission opcode semantics for all 44 `Cnd_` / 85 `Act_` (decomp `docs/re/content_mission_opcodes.md`) into the kb's `msn_triggers` semantics; chapter numbers / completion codes / money table (open; more pressing since 24 Oct 2026 (1defa3f): sessions 8-11 ...)
- **K3** The decomp's `docs/ini/` (every key the code reads, with defaults) as a check source for `kbgen.ps1 -Check` (open)
- **K4** Crash-offset table (KnowledgeBase payload, 130 entries, plus the 2026 forum additions: Content 0x5ED9A, Common 0x401af, exe 0xb3ae1, DACOM 0x5e6c) for harness crash triage (open; 30e260a's freeze watchdog (tools\test\flfreeze.ps1: per-thread ...)
- **K5** FLSharp's 193 Freelancer.exe / Common.dll addresses (10 shared with `flexe.h`, all reads/calls) into the compatibility matrix and the fact pages (open; 25 Oct 2026 (abf84ac): one more shared address - FLvibed's ...)
- **K6** Discovery's public DSAce half and TargetScreen sites (HUD colour/visibility bytes, chat limits, background-run 0x5B264C, HUD_Target creation/destroy, control-factory args) into the fact pages (`ui.md`, `hud.md`) marked "from source, not verified ... (later)
- **K7** The decomp's typed headers (`common_iface.h` IObjInspect slots match `fldll.h`; `rpc_iclient.h` 126 slots; `rpc_iserver.h` 92) as the layout reference instead of FLHookSDK/FLSDK copies (later; 29 Oct 2026 (7518008): raised to open: the multiplayer readers ...)
- **K8** A consolidated address index (the fact pages' addresses + decomp names + KnowledgeBase offsets + Discovery patch sites) as the project's own "limit breaking" page (later)
- **K9** Probe the lane ride's cruise charge (Ghidra: no LaneAction code touches it; `flight.md` "The ride and the cruise charge"): if a charge survives the dock request and the ride, the autopilot can charge during the ride and leave ... (open: probe first)
- **K10** Read the current room directly (location controller 0x668708 +0x38 / the RoomData +0xC nickname; `bases.md`) instead of the hotspot-naming rule in room.cpp / Goto-FLRoom: probe, then a flexe.h symbol (probed 29 Oct 2026: +0x38 the room id verified in game (5 Manhattan ...)
- **K12** Seed the Ghidra project with more names: fldll.h's virtuals by slot, the fact pages' named addresses (a script reading their tables), K1's decomp names - every lookup starts from more anchors (partly done 29 Oct 2026: 634 exe addresses of the old address table as ...)

