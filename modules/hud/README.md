# FLvibed HUD module

Part of FLvibed: read `..\..\CONTRIBUTING.md` first. **What:** HUD 2 (FLvibed's own flight HUD), Extended HUD 2 (its skin over the game's menus, rooms and windows), the shield, hull and reticle cues, and the game's text sizes. `EXE\FLvibed.ini` `[Modules] hud` (absent = follows `controller`). HUD 2 and the classic HUD (the game's own) are never mixed: `hud_style` selects one on every device (`docs\design\modules.md` "The two interfaces").

Docs here (the internal reference): `docs\UI_HUD2.md` (the flight HUD's mechanism), `docs\UI_HUD2_SKIN.md` (the skin's engine), `docs\UI_HUD2_PRESETS.md` (the presets' build state), `docs\HUD_CUES.md` (the cues). The design: `..\..\docs\design\hud2.md` (the index and decisions) and its parts `hud2_flight.md`, `hud2_skin.md`, `hud2_presets.md`, `hud2_reticle.md` beside it.

## Where is what (one HUD 2 element: code, how it is built, why)
`UI` = the flight HUD, one numbering over two pages: `..\..\docs\design\hud2_flight.md` (sections 1, 2, 5.2-5.4, 6, 9) and `docs\UI_HUD2.md` (3, 4, 5.1, 5.5, 7, 8, 10); `SKIN` = the skin, likewise: `..\..\docs\design\hud2_skin.md` (1, 3-7, 11) and `docs\UI_HUD2_SKIN.md` (2, 6.8, 8-10); `hud2.md` = `..\..\docs\design\hud2.md` (its parts: "Three design prototypes", "Design decisions with their frames" by row, "Decisions").

| Element | Source (`src\`) | Built: section | Designed: `hud2.md` part |
|---|---|---|---|
| Target panel (the targeting display) | `hud2_target.*` | UI 6.10 (6.4 picking) | decisions rows 21, 31 (holo target) |
| Failing bars | `hud2_bars.h` | UI 6.11 | decisions (bars: row 19) |
| Flight notice (payout, loot) | `hud2_notice.h` | UI 6.5 | decisions |
| Weapon group cue, weapons | `hud2_cue.*`, `hud2_parts.cpp` | UI 6.6 | decisions |
| Alerts, warning cards | `hud2_parts.cpp`, `hud2_layout.h` | UI 6.3 | rows 93-103 |
| Context prompts | `hud2_layout.h`, `hud2.cpp` | UI 6.2 | row 32 |
| Layout, reserved areas, presets | `hud2_layout.h`, `hud2_preset.h`; the new flight HUD's places: `data\looks\layout.tsv` (`h2\h2_elements.*` Layout: missing or refused, the new HUD stays off) | UI 2, 3.4-3.5; `..\..\docs\design\hud2_presets.md` | decisions row 107 |
| Reticle arch | `h2\h2_arch*`, `archlook.*`; its first form: `reticle_view.*`, `holo_kit.h`, `holo_fx.h` (the rules `h2\` still takes; drawn by the bench alone) | drawn with the flight HUD | "Three design prototypes": the arch; `hud2_reticle.md` |
| Threat sphere | `h2\h2_sphere.*` (its numbers: `data\looks\sphere.tsv`; its facts: `h2_gamefill.h` from `core\game\screens\threat_model.h`) | drawn with the flight HUD | `hud2_reticle.md` "The threat sphere", rows 66-115 |
| A damaged or destroyed part (signal loss; red and crossed out) | `h2\h2_damage.*` (its numbers: `data\looks\damage.tsv`), used by `h2\h2_panels_weapons.cpp`, `_pad.cpp` | drawn with the flight HUD | `h2\h2_damage.h` (how another part uses it) |
| Holographic parts (rims, glow) | `holo_kit.h` | not wired yet | "Three design prototypes": holo flight HUD |
| Shield, hull, reticle cues | `extras\*` | `HUD_CUES.md` | none |
| NPC icons, ranks | `npcicons.*` | `..\..\docs\game\input.md` "NPC ship and rank icons" | none |
| Nav map, NeuroNet strip, chips | `navskin.*`, `navnew.*`, `nnstrip.*` | SKIN 6.1 | `..\..\docs\design\map.md` |
| NeuroNet pages (INFO, LOG, STATUS, INVENTORY) | `nnpage.*`, `pages\` | SKIN 6; `..\..\docs\design\neuronet.md` | `neuronet.md` |
| Docked pages (rooms, dealers, boards, INVENTORY, LOG, STATUS, INFO, MAP, CHAT, GROUP) | `h2_dock*`; the older pages behind them: `basepage.*`, `pages\dealers\` | SKIN 4; `..\..\docs\design\base_rooms.md` | `base_rooms.md` |
| Question boxes, main menu, loading, pause, load, save | `h2_ask.*`, `h2_menus*`, `skinload.*` | SKIN 6.2-6.4 | decisions |
| Side chat, who speaks, the typing box | `h2\h2_chat.h`, `h2\h2_edges_talk.cpp`, `h2_chatfeed.*`; `chatline.*` | drawn with the flight HUD | none |
| Navigation line | `h2\h2_navline.*`, `h2_navread.*` | drawn with the flight HUD | none |
| Bindings screen | `binds_screen.*`, `pages\menus\binds_*.h` | none | `..\..\docs\design\controller.md` U33 |
| 3D model in a page | `modelslot.*` | SKIN 8 | none |

## The files (one line each)
| Path | What |
|---|---|
| `hud_module.cpp` | the module's table for `..\..\core\game\modslots.h`; splits `gametext` between the two entries |
| `hud2_entry.*` | HUD 2's entry: publishes its views at the door's Enter, withdraws at Leave; the verbs |
| `extras\` | what both interfaces keep: cues (`shieldcue`, `reticlecue`), `gametext` size, hover help, idle cursor |
| `hud2.*`, `hud2_data.cpp`, `hud2_click.*` | the game's side: reads for the frame, the native HUD switch, the bus, verb, clicks |
| `hud2_frame.*` | the frame as pure functions (`Step`, `Draw`) of host, inputs and state; `hud2.cpp` is the game's host |
| `hud2_parts.cpp`, `hud2_click_draw.cpp`, `hud2_impl.h` | the components and the keyboard form's clickable parts; the model and layout header |
| `hud2_state_io.h` | the frame's inputs and state as text (`flstate/0`), pins that fail the build on drift |
| `hud2_measure.h` | what the screen's size and the HUD's size settings alone say: the margins, the aim ring, the docked comm feed's band on the 1920x1080 base; pure |
| `hud2_record.*` | `hud2 bench passes`, every kit pass of a few frames whoever drew it (flpass/0) |
| `hud2_layout.h`, `hud2_preset.h`, `hud2_lint.h`, `hud2_sim.h` | layout core, presets, layout lint, debug states |
| `hud2_sweep.h` | the layout sweep's checker (drawn items and keep-outs in, findings out) |
| `hud2_target.*`, `hud2_bars.h`, `hud2_cue.*`, `hud2_notice.h` | target display, failing bars, weapon cue, flight notice: pure rules, each tested |
| `hud2_comm.*` | the game's comm window under HUD 2 when the subtitles do not hold it and the flight HUD's own talk failed (else the window is hidden: `h2_head.*` draws the head) |
| `reticle_view.*`, `reticle_geometry.h`, `holo_kit.h`, `holo_fx.h` | the holographic arch (tag proto-arch-19m's default path, without the break's strikes; a shield battery's supercharge from proto-arch-19p) and shared parts; the arch's drawing rules as numbers (`holo_fx.h`); pure; the game draws `h2\h2_arch*`, which takes its geometry and rules from here |
| `px4_model.h` | the facts PX4's first panels read, kept as the old frame's records hold them (`hud2_state_io.h`). The panels are gone: where `h2\` names `px4_panels.cpp` or `holo_panel.cpp`, `git show 932bae006:modules/hud/src/<file>` |
| `archlook.*` | the arch's looks (the flown ship's shield and hull effects, `reticle_look.h`) resolved on a worker thread; null until answered (the plain bands), no thread with the classic HUD while the dealer's camera reads no model (`h2_dockcam.*`) (the flight HUD's meter patterns, `h2\h2_pattern.h`, asked through `h2_game.cpp`) |
| `h2\`, `h2_game.*`, `h2_*fill.h`, `..\data\looks\` | HUD 2's flight HUD (and the dealers' page, `h2_dock.*`), no switch of its own: it draws every approved part in its approved look; the looks of the middle, travel, left bumper layer, edges and arch finish are files (`data\looks\*.tsv`, shipped to `EXE\FLvibed\looks\`); a part that fails is switched off and its game piece drawn again (`hud2.cpp` kCarried); the test verbs are listed once, in `hud2_command.cpp` |
| `core\ui\hud2_roots.h`, `hudvis.*` | the registry of the game's HUD roots and the switch that hides them |
| `h2_dockcam.*`, `h2_dockroom.*` | the equipment dealer's hardpoint camera (setting `dock_camera`, default on since 18 Dec 2026; its rules `core\game\dockcam.h`): the dealers' page feeds it every frame something with a place on the ship is in hand (`h2_dockdealer.cpp` FeedCamera; the test word `hud2 core cam`, `h2_dockcam_test.cpp`, stands in where no page does); the room's walls, read from the install (`core\game\dockroom.h`) |
| `h2_reads.*`, `h2_*fill.*`, `h2_gamefin.*`, `h2_navread.*` | the flight HUD's game side: the reads and the fills of its model (`h2\h2_model.h`) |
| `h2_making.*`, `h2_ahead.h`, `h2_blocks.h`, `h2_washblocks.h` | the frame made off the game's thread, its letters made ahead, its layers |
| `h2_head.*`, `h2_livecells.*`, `h2_shipcopy.*`, `h2_pics.*`, `h2_housetype.*` | the speaker's head, the live ships, the own ship docked, the pictures, the house typefaces |
| `h2_chatfeed.*`, `h2_playerink.h` | players' and the server's lines in the side chat; a player's colour |
| `h2_dock*` | the docked pages and the Neural Net's: facts (`h2_dockfacts.h`), one `h2_dockfill_*.h` a page, input (`h2_dockinput.cpp`), words (`h2_dockwords.h`) |
| `h2_listbar.h` | a long list's position bar under the mouse |
| `modelslot.*`, `modelslot_rules.h`, `modelprobe.*` | the model slot (SKIN 8), its pure rules, a test probe |
| `npcicons.*`, `npcicons_rules.h` | NPC ship icons baked from model outlines on a worker thread |
| `uiskin.*`, `skin_rules.h`, `skinkit.*` | the skin's writes, glass, sizes and primitives |
| `h2_ask.*`, `h2_askfill.h` | every question box of the game's, drawn by the window kit: which stands, its words and keys, its answers |
| `data\tutorial.tsv` | what the story's tutorial boxes say, for keyboard and controller: the table (read by `core\game\screens\tutorial_*`) |
| `h2_where.*` | where a part of the HUD stands now, for those words |
| `h2_menus.*`, `h2_menukinds.h`, `h2_menufill.h` | the game's menus by the window kit: the one driver (what stands, the hand, pad, mouse, keys), one `Kind` a menu, a menu as windows |
| `h2_menus_columns.cpp`, `h2_menus_saves.cpp`, `h2_savetext.*` | pause and main menu; load, save and the front load (`BackToPause`: the one way back to the pause menu); a save's words |
| `h2_menus_options.cpp`, `h2_menus_newgame.cpp`, `h2_menus_firstcard.cpp`, `h2_menus_small.*`, `h2_menus_caught.cpp` | options, NEW GAME, the first start's card, the small pages, a mod's window caught |
| `h2_menus_account.cpp`, `_characters.cpp`, `_create.cpp`, `_servers.cpp`, `_trade.cpp` | multiplayer's pages, the trade window |
| `skinmenu.*`, `skinload.*`, `skinover.*`, `skinlists.*` | CONTINUE's load, loading screen, cursor and tooltip, save lists |
| `skinchip.*`, `chiplook.*`, `uistrip.*`, `windowtext.*` | chips, docked strip and character card, the game's text by role |
| `nnpage.*`, `nnpage_rules.h`, `nnstrip.*` | NeuroNet pages' shell and the strip of words |
| `pages\` | the page framework: `pagerun.*` runtime, one folder per family (`neuronet`, `dealers`, `menus`, `mp`), `page_kit.h` / `page_scene.h` what a view draws with |
| `basepage.*`, `nnpage_kit.h` | the docked pages' shell and what they share |
| `chatline.*` | the chat line (the game's parked off screen) |
| `navskin.*`, `navnew.*`, `navmap_labels.h`, `navmap_layout.h`, `navmap_scene.*` | the nav map's words, cards, layout and scene |
| `mapcells.*`, `mapcells_keep.h` | the map's influence cells (worker thread) |
| `hudhost.h` | host calls through `hostcalls`, failing closed |

Game-free core (`BENCH_CORE`, `..\..\tools\test\module_lint.py`): `hud2_frame`, `hud2_parts`, `hud2_target`, `hud2_cue`, the view builders, `holo_kit.h`, `holo_fx.h`, `chiplook`, `navmap_scene`, `hud2_state_io.h`: no game header, no mutable static; the unit build links them. Their tests are in `..\..\tests\`.

No host part: every hook it needs serves a second module, so they are core's (`..\..\core\host\uihooks.*`, `uibtn.*`, `..\..\core\host\router.h` InstallHud2Hooks, `docs\design\modules.md` "HUD 2's hooks"); the window registry and prompt lane (`..\..\core\ui\winplates.*`) and the name card (`..\..\core\ui\gamecard.*`) are core's too. Its rows stay in `[Controller]` of `FLController.ini` (`..\..\core\ui\hud_rows.h`; moving them would change the ini and `docs\data\SETTINGS.md`).

Off: the game's own HUD and the classic look, no verb, no hook of its own; with it go the cues, `game_text_size`, `window_text` and the idle cursor's hide. With the controller off it runs from core's frame in its keyboard-and-mouse form: `subtitles = 1, controller = 0, hud = 1`.
