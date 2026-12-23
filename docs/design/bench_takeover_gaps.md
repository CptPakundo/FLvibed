# Bench takeover: what is still missing

Goal (27-28 Nov): the bench replaces all in-game HUD / UI checks "All at once" once it surely replicates all of it 1:1 (`bench.md` Decisions). **Decided (OW 5 Dec): ALL in-game tests made redundant, the logic rows too ("They take too long").** This page keeps only what is missing for that. The work comes after 0.5.0 (`docs\STATE.md`).
Read from the files; where prose and a verdict differ, the verdict wins. **P** = `research\experience\bench\proof\` (local): per install one folder with its `verdict*.txt`. No verdict for a cell = unproven.

**The base has moved.** The proofs were taken on HD Edition 0.7.1 (HDE), upstream HD Edition (UP) and vanilla 1.1 (VAN), 27 Nov to 5 Dec. The base is HD Edition 0.8 now (OW 2313), and HUD 2 has been rebuilt since: a stored picture counts only for the drawer that drew it, so every HUD 2 row is to be proven again, the classic rows on 0.8.

## 1-2. Surfaces
| Surface | Proven once | Gap today |
|---|---|---|
| Classic flight, fight, noshield, docked | 40 of 40 cells on HDE, UP, VAN (8 walks x 5 sizes) | HD Edition 0.8 |
| Classic menus (frontend, windows) | 26/26 at 5 sizes, all installs | the windows' code-drawn parts: tooltip and rollover boxes, scroll bars, cargo bars drawn natively only behind `FLBENCH_CLASSIC_GL=1` (off by default); the inventory's hold-bar masks and the windows' non-GL draws still replayed (`tools\bench\classic_holes.tsv` "docked windows") |
| HUD 2 flight | the older one, which is out of the game | the new flight HUD is drawn from a model (`flbench core`), never judged against a game's picture |
| HUD 2 docked pages, front end, windows, pause | the older pages, 8 + 20 + 26 frames | HUD 2's own pages (`base_rooms.md`, `neuronet.md`): drawn by `flbench core` and on bench worlds, not judged against a game's picture |
| Kept game pieces | bracket, radiation art, icons, bars, line batches, damage arcs | names, rich text box, 3D views drawn but not judged on every install; the ship and target wires replayed, their pixels left out of the judge (owed, the maintainer 4 Dec); the comm window open: no walk opens one |
| Cursor | - | outside the judged frame |
| Prompt bar, subtitle panels | - | FLvibed's own passes in the classic HUD, not in the walks |
| SAVE / DELETE dialogs, NEW GAME | HDE: 22/22, 2/2 | UP, VAN, 0.8; NEW GAME's scene never ends there: its room unreached |
| MULTIPLAYER, SAVE in space | - | not walked (engine work) |

## 4. Order of work
The numbers are those other files cite; what is finished is gone.
- **6. Holes:** the comm window, 3D views' wires, the prompt bar and the whole pad layer (badges, legend, a window's prompts for its lifetime), subtitles, the cursor (idle hide), NPC icons.
- **7. Unwalked:** save-list rules (rows fit, scroll to the end) as rules, the docked text's steps, NEW GAME's rooms, MULTIPLAYER, a SAVE in space; saves0 and newgame0 on UP, VAN and 0.8.
- **10. Views:** menus, `pages\mp`, FLvibed's options page (`core\ui\options_page`).
- **11. Presses:** into a scene without a game: `tests\game\bench_press.ps1`; into a held engine: `tools\bench\engine\press_drive.ps1`; on worlds: `flbench world nets`. Missing: the rows below that name presses.
- **12.** The INFO text against the game's own (info_compare); the HUD 2 glyphs under the autopilot (ap_groups).
- **13. Nets that read the old windows** (HUD 2's own pages stand there now): nn_pages, info_compare, menu_pages, base_pages, pad_page_moves (icons), ship_buy_pad (prompt words), hud_modules (measure, dealer) must be taught the new pages. The game nets owed since 5 Dec: `..\.flvibed\nets_owed.tsv`.
- **9. The takeover script, last:** one full prove, every install x 5 sizes, one tip, then the drawing rows of section 5 off together [exit 0].

## 5. Net map
What each in-game net judges that no bench check judges today. Every net that mixes drawing and logic is listed for its drawing; its logic rows go to bench rows of their own (`tools\bench\rule_rows.tsv`).

**Bench checks:** **W** the walks of `tools\bench\classic\prove_game.ps1` (pixels, two-reference rule); **P** `flbench pages` (the older pages' scene library); **R** `flbench replay`, `bench_level1`; **S** `flbench sweep` layout rules; **Q** `flbench seq` and timelines; **C** `flbench core` (the new HUD 2 from a model or a world).

### A. The gate's nets (`tools\test\nets_reach.psd1`)
| Net (script) | Missing on the bench |
|---|---|
| `classic` (`classic_frames.ps1`) | the Controller's pad layer (badges, legend, prompt bar), FLvibed's options page hosted in the game's Options, the bar's room scene |
| `nn_pages` | the game's answer to a filter request, prompts per state, the world-pause rule |
| `info_compare` | the game's text as ground truth (the INFO composer run over an install's data), the scroll presses |
| `base_4k`, `base_hd` (`base_pages.ps1`) | the pages' texts, prompts, hotspots and sizes as a baseline; hotspot clicks (accept, commodity, equipment with filters, final, inventory, jettison, jobs, news, prices, repair, ships, status), the bar's rumour, best prices, the job's result. On worlds already: every base's dealer, news and job pages opened, a unit bought and sold back per good |
| `menu_pages` | items, hotspots and seams as numbers; the loading screen is not walked |
| `hud_modules` | idle (the cursor is outside the frame), measure (text size); the rest is module wiring and device life |
| `pad_moves` (`pad_page_moves.ps1`), `dealer_focus` | none: pressed on the held engine |
| `ship_buy_pad` | hold, buy, kinds (dealer rules and the server's sums) |
| `state_fixes` | pause, rear, load (game logic) |
| `bench_level1`, `unit_*` | the bench's own, no game |

### B. HUD / UI scripts outside the gate
| Script | Missing on the bench |
|---|---|
| `menu_rows.ps1` | the pad's X; the fit rule as an S or Q rule |
| `mp_pages.ps1` | a walk (engine work) and views for `pages\mp` |
| `window_prompts.ps1` | the prompt bar's pass and a timeline over a window's lifetime |
| `npc_icons.ps1` | an NPC-icon scene (a mixed spawn's list and card, tier words) |
| `pixels.ps1` | legend and prompts (pad layer), the options page |
| `docked_text.ps1` | filters twice, lists scrolled, second opening, text_size 80; the game's rich text through the page |
| `page_modules.ps1`, `page_no_controller.ps1`, `window_modules.ps1` | FLvibed's options page: a view and a scene, rows by module state |
| `loot_full.ps1` | the notice's text and its card |
| `mod_rows.ps1` | the subtitle panel |
| `pad_toggles.ps1` | the game's answer to a filter; the latches |
| `ap_groups.ps1` | the two glyphs; the held commands |
| `hud040\run.ps1` (no gate net) | alerts (radiation) and the lock; the native HUD on a load; seams; the dock text's type-on |

### C. Scripts that judge no drawing
Autopilot and input: `ap_under_window`, `autopilot_modules`, `formation_control`, `route_eta`, `strafe_release`, `throttle_after_launch`, `input_owner`, `pad_fallback`, `target_keys`, `dock_far`. Game rules: `dealers_probe`, `final_buy`, `godmode_damage`, `invincible_floor`, `win7_speed`, `launch_check`, `haptics_game`. Modules, faults, devices, installs: `watchdog_modules`, `fault_giveback`, `hud2_devref`, `modules_nothing`, `new_player`, `movie_modules`, `mp_modules`, `speedrun_modules`. Their bench rows and what stays: `tools\bench\rule_rows.tsv`; what the bench cannot carry goes onto the exception list (`plan_050.md` section E).

Not verified: the bench's real coverage of a cell beyond what the cited files say; which of the older pages' proofs a rerun on HD Edition 0.8 would still pass.
