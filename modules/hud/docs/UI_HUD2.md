# HUD 2 in flight: the mechanism

The flight HUD's internal reference: mechanism, data, text kit, settings, efficiency rules, checks. What HUD 2 shows and why (principles, layout, text rules, behaviour, coverage: sections 1, 2, 5.2-5.4, 6 and 9) is the design, `docs\design\hud2_flight.md`, with the same section numbers; the direction and the decisions: `docs\design\hud2.md`; the presets: `docs\design\hud2_presets.md`; the skin: `UI_HUD2_SKIN.md`; cues: `HUD_CUES.md`. Code comments cite today's sections, but two: `hud2_lint.h`'s message for the lower centre says 5.23 (today `docs\design\hud2_flight.md` 1.5), and `core\ui\hud2_kit.cpp` says "UI_HUD2.md 1.9" (today `hud2_flight.md` 1.10).

## 3. Mechanism
### 3.1 The HUD bus (`core\hud_bus.h`)
One instance in FLvibed.dll. HUD 2 publishes `HudLayout` every flight frame (active, kbm, alpha, scale, its parts'
rectangles in screen fractions, `topFree` for the dialogue panel, `chatFree` for the chat column); the subtitles read it
and publish `HudSubtitles` back (where the panel and the chat feed's cards landed, fresh within 100 ms). Stale (no publish
for over 2 frames): the partner is absent and each uses its own layout, so either module works alone.

### 3.2 The native HUD switch (`modules\hud\src\hudvis.*`)
HUD 2 hides the game's maneuver bar (with the cruise box and the autopilot button), NeuroNet box, target panel, contact
list, status / weapon panel and gauges by their root controls' state byte (+0x6C bits 0|1; `docs\game\ui.md`). The roots
are found once by name and cached, revalidated on a HUD rebuild (load, launch, entering space) and by a cheap name /
vtable check at most every 2 s; a missing root leaves that panel native. The game re-shows the maneuver bar and the contact
list every frame, so the switch is a compare and a byte write per root in `OnRenderUnderHud`. Restore puts the bits back.
While it hides the NeuroNet box it steps the Neural Net queue itself (issue 8; `docs\game\ui.md`). The comm window
(`CommText`, the HUD_Receiver) stays, hidden only under a modal menu and while a NeuroNet or base page is open
(`nnpage::On()`). The switch frame swaps at once; HUD 2 fades over `hud_transition` ms with a 0.01 H slide.

### 3.3 The views (`hudvis.cpp`)
One mechanism on HD Edition and vanilla 1.1: the ship panel draws the status panel's own 3D view through the
panel base's routines in HudStatus.dll's order (signed in `core\flexe.h`; HudStatus.dll not needed); the target card draws
the game's target view the same way. Where a view cannot be kept, the flat type icon.

### 3.4 The layout core (`modules\hud\src\hud2_layout.h`, pure; `tests\unit\hud2_layout_test.cpp`)
The one place the frame's rectangles are computed: `Compute(Frame, preset data) -> Out`. In: the screen, the scale k, the
device, the context (combat, letterbox, alert), which elements are present, the impure measures (prompt widths, content
sizes). The numbers come from `UI_SPEC.json` `hud2_presets` through the generated `core\ui_meta.h` (`uimeta::hud2p`,
`Num(preset, context, element, key, fallback)`; `tools\research\ui_meta.py`); a preset's rules (`RulesOf`) sit beside its
data. Suppression: the letterbox keeps the nav's chip and the alert; a budget rule drops elements in order while plates
pass the preset's cap.

### 3.5 Reserved areas (issues 77, 78; `hud2_layout.h` `Reserved`)
Filled as the layout is placed: nav, card, list, ship, loadout, cross, each prompt's plate, the alert cards, the subtitles'
panel, the comm feed's cards (`AChat`, from `HudSubtitles::chat`), a question's box over the flight (`ABox`, from
`h2ask::Plate`) (`quiet` = placed, not drawn). Everything that moves reads it: the context lanes (a row a panel
or the subtitles meet closes; its prompts take the other lane or give way), the alert cards, the notice, the target's name
block and the other ships' marks (not drawn on a reserved area). The alert cards do not keep off the comm feed: the feed
narrows for them. The panels draw after the centre and the targeting display (`hud2.cpp` Render), so a ship behind a
panel stays behind it. Lint `part.over` fails any part drawn over another's area (marks at the object exempt).
A cargo demand's answers stand on its box with their buttons (`h2_ask.*`); the prompt bar shows them where the game draws it
(`padmenus.cpp`), and the game's arrow hides while the pad answers (`padbases::NoteHideArrow`). Under the pad's windows and the goal panel the context
prompts step aside and the rest of the flight HUD stands.

### 3.6 Beside FLUF (`core\ui\ease.h` `uiease::Under`, the one easing)
The docked overlay's strip, card and words (`flufaware::Dim`) and the flight HUD's panels (`h2_frame.cpp` `Frame::Under`) ease to
0.15 alpha while a FLUF ImGui window covers them (0.15 s each way), back on close; a press is a window's only where one that takes the
mouse lies (FLUF keeps it from the game itself; a toast takes none); the marks at the ships do not dim. The layout never moves (`docs\compatibility\README.md` FLUF).

## 4. Data
| Element | Source |
|---|---|
| hull, shield, power, nanobots, batteries, hold | `ai::ReadSelf` (`core\game\ai.cpp`), `space::ShieldOf`; shield rebuilding derived from the down edge + rebuild time |
| speed, throttle, cruise state and charge, burner, kill | `fl::PlayerKinematics`, `fl::GetThrottle`, `flight::ReadModel`, `core\game\hudinfo.h` |
| maneuver, lane, jump, dock, formation, maneuver lock | `space::ReadPilot`, `space::PlayerControlExclusion`, `ai::DockInProgress`, the host's `DockReply`; lock = IBehaviorManager +0xBC |
| objective | the host's `ObjectiveText` (HostApi v24): entry 0 of SetMissionObjectives formatted by the game's own formatter (`exe::FmtStrFormat`, inside the hook), so vanilla's `%M` drops as the game drops it |
| names (system, zone, target, faction, equipment) | `hudinfo::DisplayName` (as the game shows them; "Waypoint" for a route waypoint), cached by id |
| target | `fl::TargetId`, `space::Contacts`, `space::ShieldOf` |
| threats, enemies near | `space::Contacts` (attitude, targetsPlayer, distance), `ctl::NearbyEnemy` (10 km) |
| weapons, groups, ammo, CM, mines | `space::PlayerWeapons`, `PlayerCountermeasures`, `PlayerMines`, the game's group tables |
| place line | the game's arrival line (house from the game's table or HDE's Territory.dll; zone edges from Zone.dll), the native line hidden while HUD 2 shows |
| comms | the subtitles module, through the bus |

Readers fail closed: an unknown value shows nothing, never a guess.

## 5. Text
### 5.1 The fit rule (`core\game\textfit.h`; `tests\unit\textfit_test.cpp`)
A text that does not fit its box steps down, only as far as needed, to the floor; only then it wraps (where the box takes
lines: `hud2kit::FitLines`) or scrolls. Cached per string / size / box / font set (`hud2 state` kit `fits` / `fitMisses`).
Used by `hud2kit::FitText` / `TextFit` (HUD 2, uistrip, pills) and `uidraw::FitText` / `TextShadowFit` (pad screens).

### 5.5 The game's own text in windows (`windowtext.*`, setting `window_text`)
No font is resized: the game's Agency FB fonts are a ladder (0.029 ... 0.06 H, read from its list, so a mod's sizes count)
and a role climbs rungs in one window only. One table row per window (`windowtext.cpp` `kSpecs`: texts, row columns, rich
boxes, anchors); a window is found by one walk of the control list every 12 frames, watched each frame, forgotten at close
(its controls are new at every opening). Numbers climb (prices 0.045, deal numbers 0.0435), names stay at their base
because a list's longest name is unknown until it scrolls in (issue 22: sizes must not change within an opening); rich text
is one size, 115 %, per opening; the infocard boxes grow through the game's setters (`exe::RichSetSize`, the position
vt[0xA8]), the scroll bar put back after a resize. Font swap: 0x58A110's way (`docs\game\ui.md`). Cost: once per
selection, never per frame. The nav map stands 0.05 H lower so the subtitles do not jump (row `NeuroNetNavMap`).
`game_text_size` (uniform scale, `core\game\fontscale.h`) is built but off: a uniform scale broke headings; it is HUD 2's
alone and the classic HUD keeps 100 (the maintainer, 18 Nov; `hudsize::GameTextPercent`).

## 7. Settings (`[Controller]`; the full table `docs\data\SETTINGS.md`)
| Key | Default | Meaning |
|---|---|---|
| `hud_style` | 2 | 0 the classic HUD, 2 HUD 2 on every device (1 retired 13 Nov; an old 1 reads as 2: `core\ui\hud_rows.h` StyleOf) |
| `hud_fade` | 1 | 0 FULL, 1 CONTEXTUAL (a stored 2 clamps to 1) |
| `hud_prompts` | 1 | 1 the context prompts show 4 s from a change of their set or a player action, then fade where they stand; 0 always (`h2\h2_rules.h` PromptsRest) |
| `group_cue` | 1 | 1 the chosen group's number at the cursor is hollow while its guns do not reach the target, 0 always solid (`h2\h2_model.h` GroupReaches) |
| `energy_band` | 0 | 1 the weapon energy as the arch's third band of cells outside the rim, as present as shield and hull (OW 1245; `h2\h2_arch12.h`) |
| `comm_hologram` | 0 | 1 the speaker beside the spoken line is a free bust of light (OW 1277 "B2"; `h2\h2_comm.h`), 0 the game's head on its plate |
| `hud_glow` | 1 | the HUD's glow (OW 2360, 2366, 2370): 0 none, 1 some, 2 more (x 2, up to 1.5 times as far, its root where lights overlap; a stored 3 reads as 2). "Some" is ONE balance: a line, a lit cell and a word each have one strength everywhere, the table `kGlow` (`h2\h2_paint.h`), drawn by `Painter::LineGlow`, `CellLight` and `Word`, a new part's too. `Look::glowK` scales every glow: panels, lines, meters, words, icons, live ships, docked windows. Bodies, lines and event flashes stay, so each state is told at 0. No space beside a light is kept black (OW 2392): `kGlow.cross` says how much. A light is deeper in its colour than its line (`kGlow.deep`), so lights that meet stay the house's; a word has no ground: its light and its dark edge follow its letters (`Painter::Word`; OW 2822) |
| `dark_mode` | 0 | Dark Mode (OW 1995, 2203, 2402, 2431-2433): 0 off, 1 on (2 reads as 1): black panels, one thin outline, the content whole; laid over any faction's look (`h2\h2_sight.h` Suit) |
| `pattern_flow` | 0 | 1 the meters' patterns never rest (OW 550) |
| `target_rings` | 0 | 1 the held target's shield and hull as two rings round it, not two bars (OW 2509) |
| `color_blind` | 0 | 0 off, 1 red-green, 2 blue-yellow (`h2\h2_sight.cpp`); preset or not, standings have a shape and danger, combat, damage and scan a word |
| `hud_parts` | empty | the parts that are off (OW 2065; `core\ui\hudparts.h`, the one table the options' list reads too): a part's place stays empty (nothing moves there) and the game's own does not come back; Neural Net, target card, target list and weapons can also close to their title, by the option or a click on it. With the target list goes the sensor cue's bare row; with the navigation line off the waypoint has its arrow (OW 1228). What answers a press (picker, typing, tooltip, the LB layer) has no switch |
| `hud_opacity` | 100 | 40..100 %: one factor over the whole flight HUD, its hoops in the world and the subtitles' comm feed; the dark ground the wash-out guard lays under the words stays whole |
| `hud_numbers` | 0 | ring numbers: 0 when low or for 3 s after a hit, 1 always; off: `hud_parts` nums (OW 2427); SHIELDS DOWN shows with each while the shield is down (OW 1232 12a) |
| `hud_info`, `hud_wireframes` | 1 | contextual information, the wire views (the warning cards: `hud_parts` alerts) |
| `hud_context` | 0 | no row on the page: 1 in the file leaves out the flight's button hints alone; all of them: `hud_parts` keys |
| `hud_transition` | 120 | ms (advanced): the flight HUD's fade as flight starts and as a Neural Net window opens and closes in space, as it last stood, the subtitles' with it; 0 at once. Under a launch's letterbox it runs unseen: the HUD stands as the bars end |
| `deck_mode` | 0 | Steam Deck mode: 0 auto at 1280x800, 1 on, 2 off |
| `window_text` | 1 | larger window text by role (5.5) |
| `game_text_size` | 100 | uniform game font scale (off at 100) |

## 8. Efficiency rules (the maintainer: "keep things light and efficient")
- No per-frame searches: roots and windows are found once and cached, revalidated on rebuilds or every few seconds.
- Data at its own rate: speed, throttle, shield, hull, power, cruise per frame; contacts, names, weapons, cargo, escorts at
  10 Hz; names cached by id.
- One render pass (Begin .. End), fonts built once per size, text widths and fits cached, arcs as quad strips; nothing
  drawn at alpha 0; fades are per-element multipliers.
- Budget: HUD 2 update + render under 0.3 ms per frame at 4K (`perf cpu`). Per surface (TEST ONLY, off by default):
  `prof on`, `prof reset`, a few seconds, `prof dump <file>` (next to the DLL): each surface's median / p90 per frame, its
  submit part, vertices and passes, the HUD 2 total and build against submit, and a tail line over every frame (mean, p50,
  p90, p99 and worst of the HUD 2 total and the frame: a quiet-window timing reads it) (`core\game\prof.h`).

## 10. Verification
- Unit tests (`build.cmd test`): `hud2_layout_test`, `hud2_focus_test`, `hud2_lint` (`hud2_lint.h`: zones, `panel.overlap`
  with a 0.01 H gap, `part.over`, `zone bottom`), `textfit`, `marquee`, `promptfit`, `hudwake`, `hud2_notice`,
  `target_cycle`, `hud2_state_test` (the recorded frames).
- The bench (`tools\bench\`) draws HUD 2 in any state without the game: the first check of any look change.
- In game (when games are allowed): the HUD held up (`set hud_fade
  0`); the sizes 3840x2160, 1920x1080, 1280x800 (the Steam Deck), 1280x720, 1600x1200, 2560x1080; the release build last.
- Known open: a reduced-motion switch for the marquee; the blank-UI event seen once on
  5 Nov (`window_text`, cause not read).
