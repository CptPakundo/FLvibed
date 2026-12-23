# HUD 2's layout: the shared rules and the one layout, Corners

The layout of HUD 2's flight HUD. **One layout stands, Corners** (`standard` in the looks file), on one locked base look (PX4, 29 Nov 2026; section 3); no setting chooses a layout (section 5). Dropped: Focus, Speedrun and Guided (28 Nov 2026), Shoulders and Quiet (18 Dec 2026, OW 2135). "Standard" in section 2 is the older flight HUD: its and Focus's layout code stay for the bench's replay library only (code comments cite 2.1, 2.2). Part of HUD 2's design (`hud2.md`); the flight HUD as built `hud2_flight.md`. Code comments cite this page's sections as numbered; their ids "decision N", "A1"-"A5", "7 answer N" and the spec's `src` notes (`docs\data\UI_SPEC.json`, `core\ui_meta.h`) are mapped in `modules\hud\docs\UI_HUD2_PRESETS.md`. OW = the maintainer's words.

Sizes are fractions of the screen height H at 16:9, k = 1, from the top-left: the screen is 1.778 H wide, centre (0.889,
0.50). "Boxed" = the share of the screen under plates. The older HUD 2's numbers are in `docs\data\UI_SPEC.json`
`hud2_presets` (generated into `core\ui_meta.h` `uimeta::hud2p` by `tools\research\ui_meta.py`); Corners' in `modules\hud\data\looks\`.

## 1. The shared rules
### 1.1 The base
- The art: PX4 (3.1), navy see-through panels, the game's icons, the
  meanings cyan / active yellow / hostile red / friendly green; one plate style.
- Corners by job (`hud2.md` row 107): lower left the targets list, top right the contextual panel (the target, its parts, a
  cargo scan, allies), top left objectives / status / timers, bottom right what you fire and use, the side chat between
  the left panels. Margins 3 % W at the sides, 0.03 H top and
  bottom (the maintainer, 1 Nov 2026: PC practice, not the TV safe area); the space to the edge minimal by default (OW 1190).
- The targeting display stands at the target (`hud2_flight.md` 6.10). Off-screen
  arrows, lead mark and missile lock are HUD 2's own ("HUD 2 stands alone",
  27 Nov; arrows: section 3.2); damage arcs are hidden, a hit's side is
  HUD 2's flash (`hud2_flight.md` 1.7). Gimbal aim never steers.
- The LB hints show whenever no target is selected (45 % in calm, 100 % in combat; they never decay).
- **Every preset has its own combat layout;** none "turns everything on".
- **Glyphs** from the live bindings (section 4); a prompt glyph its pill's height minus padding (0.032-0.036), a badge on a
  panel about half the element's height. HOLD is the hold input's word, written before the glyph.
- **Cues:** one flash one meaning, never colour alone, each with an off switch; churning readouts update at 4 Hz
  at most (a range is frame-accurate: 3.3). No limit on the flash rate (OW 602, 2357).
- **Motion:** opacity keeps the single ease (tau 0.25 s panels, 0.12 s card, 0.15 s alert); a panel and its rows
  glide (`h2_grow.h`), never a crossfade. Opacity follows combat at once and lingers 2 s.
  Combat also starts on a real hit
  or an inbound missile, so capital guns and mines cannot leave the HUD calm.
- **Text:** floor 0.024 H (14 px); plates grow instead of overflowing. **Long names stand whole**, on under themselves at every
  size, never cut, never sliding (OW 2224-2231, over the older marquee, `core\game\marquee.h`).

### 1.2 Sightlines and the centre
- **Zones are data** (`UI_SPEC.json`); a plate inside a zone fails the older HUD's lint (`hud2_lint.h`). S1 is the central
  field, S2 the right rail.
- Inside r 0.045 only markers; the 6 o'clock sector (±55°) is the ship's.
- The RS-click pick radius = the radius the reticle draws (`RingRadius()`).
- **The lower centre stays clear** (the maintainer, 31 Oct 2026: "devoid of HUD elements (unless they're diegetic)"): measured
  from the older ring (lint zone `bottom` from the layout's `clearY0`). The arch replaced that ring and stands there itself (OW 1232 "Keep, bottom middle").

### 1.3 The functional floor
What a fight or a flight must never lose. Built: the chosen sub-target (a card row "PART Heavy Turret 2 · bar · 40 %", then the part
itself lit in the card's view: OW 2096, 2505-2512), the ship to protect and its hull, the mission's timer that never drops, the
autopilot's goals. Proposals, not built as drawn: "YOU HAVE CONTROL · <reason>" at the autopilot's hand-back; "REAR VIEW" while
latched and EXIT TURRET; "TRACTOR 3 · ROOM 2" (a full hold's refusal is said: `neural_net_reason`); "LANE DISRUPTED" with the CRUISE answer (the result code unverified).

### 1.4 Alerts
Dangers: beside the arch, a stack per side, all shown (`hud2_flight.md` 6.3). Letterbox, hidden HUD: only
subtitles, the Neural Net's line (OW 1794, 2266), hidden: typing; an alert wakes its answer's panel.

### 1.5 Prompts and reveal
| Kind | What | Where |
|---|---|---|
| State word | what is happening now (CRUISE, AUTOPILOT, KILL, LOOT n); no glyph | at the instrument it describes |
| Answer | the input that resolves a live situation (FLARE on MISSILE INCOMING, an abort in combat, CRUISE after a disruption, the LB hints); stays while it lasts | the alert, the context lanes |
| Teaching glyph | "this button does that here" (DOCK, LANE, JUMP, TRACTOR, CRUISE in calm) | the context lanes, or a badge on its element |

- **Lanes:** two **context lanes** hugging the bottom-left and bottom-right (the ship's movement and control left, what you fire /
  use / target right; the maintainer, 31 Oct 2026); the target lane; the alert answers. No lane under the reticle. They never
  jitter sideways (OW 2635).
- **Reveal, three ways back** (29 Oct); built is the first, by context: only the changed element wakes for 4 s: a hit, credits or cargo, a count change, a group switch, a new
  target, a maneuver, a new objective; the hidden target list opens under the pointer, and is to wake for a target that crosses our weapons
  range (`hud2_flight.md`). `hud_fade` 0 hides nothing. **Proposals, not built** (29 Oct): teaching glyphs that retire after n real
  uses.

### 1.6 One value, one place
The rule (the maintainer): **one value, one place at a time.** A value may move (handover), never show in two places at once.
Exceptions: a second channel for a critical state (the FLARE answer on the alert, the hull flash beside HULL CRITICAL); the
target's name and distance on the card and at the target, one surface value in both (R13); the selected weapon group on the cue
and in the loadout (R3, `hud2_flight.md` 6.6).

| Pair | Decision |
|---|---|
| 1 Target card vs the target's own marks | the targeting display (`hud2_flight.md` 6.10) replaces the game's bracket, label and bars; name and distance on both |
| 2 Nav headline vs the objective banner | the banner owns the event, the headline is the standing home; no NEW OBJECTIVE alert |
| 3 Off-screen direction | HUD 2's own edge arrow, only for a target off camera (3.2) |
| 4 Own ship | exact values only on the arch; a hit's direction is an arc segment at its bearing |
| 5 Ammo | one home per count |

### 1.7 K&M and aspect
- K&M keeps the click-pinned contact list (header, 5 filters) and the maneuver row (top centre,
  11 Dec; one line where it fits, OW 1847, [P] else held under the pointer); keycaps from the keymap.
- 4:3 / 5:4: k = 0.8, text clamped at the floor, rows per 1.2; 16:10: k = 0.9. 21:9 / 32:9: the corners anchored
  to a centred 16:9 frame.

## 2. The older flight HUD (the bench's replay library)
### 2.1 Standard: "the data ring"
The ring carried the ship's state (r 0.10, arcs 0.007, numbers below 40 %), the corners a calm and a fight form. Its numbers are
data (`UI_SPEC.json`) and the literals the layout core keeps (`hud2_layout.h` `std_ov`, each naming its gap); a bottom panel grown to
fit its words cuts S1 and S2 by its rectangle (`hud2_lint.h` `CutByPanel`). Budgets: calm 5.9 % without a target, 7.6 / 8.3 %
with one on / off screen; combat steady 13.5 %, peak 15.9 % (K&M 16.9 %). It is no design to build on.

### 2.2 Focus (dropped)
Dropped on 28 Nov 2026 and no longer offered; its layout code stays for the bench only.

## 3. Corners (decisions of 28-29 Nov 2026)
Panels low in the corners beside the arch, in the arch's own language (OW 1013, 1014). Records: `build\package\centre_rnd\phase2\`
(local; its `DECISIONS_2026-11-28` file wins there). Where these rules differ from section 1, they win.

### 3.1 The look: PX4 is the base (locked 29 Nov)
- **One BASE look: PX4**, `holo_rnd\r10` (named parts and what a personality may swap:
  `build\package\centre_rnd\phase2\holo_rnd\r10\README_r10.md` 1), with the calm life A and r10's own palette. Its choices: the glass look was
  rejected (r6 "lifeless or too slab-y"), the projected look kept (a neon prism frame mixed with an emitted image, r7 "PX is
  pretty good"); r8: key chips boxed in the glyph's own colour on letter and frame, the active group chip a FILLED yellow
  box, status words over a bright planet accepted as is; r9: one calm blue on every panel, violet kept for "scanned".
- **No bed behind words** (r7): a status word sits on a small tablet in the panel's own language; white names and numbers.
- **Colour pass rejected** (r11, 29 Nov: "overzealous, does not fit"); the locked palette stands. The lesson: colour sharing
  between HUD parts is allowed where separating them would drift from intuitive, by-design colours.
- **Colour model** (28-29 Nov): calm base blue (one gradient, run across each panel), one situation colour over it,
  short overlays for hits and good events, words white; each purpose is a SPECTRUM, not one value. Travel cyan, scanned
  violet, danger orange, combat weaker red, damage the arch's own red (hue ~8), good green, weapon tag yellow; the
  autopilot shows the full RGB wheel within each element. Colour-blind presets move the meanings (`color_blind`), Dark Mode the ground (`dark_mode`).
- **Faction looks** (R&D on PX4, NOT decided then; decided since: `hud_house`, the flown ship's maker by default, OW 1362): they
  may go further than shape and trim (material, typeface, motion), within readability floors and colour meanings, and cover every
  art family; unknown ships from every source (mod, lore, data).
- **The arch is kept** (29 Nov): 19l + 19m's bursts + 19p's battery supercharge (approved) survive every material and
  personality: the look dresses it (the rim as an emitter), never redraws it. **No lightning at shields down** (19n dropped;
  lightning is the battery's, 19p). Never paste arch_v19m or older captures that show strikes.
- **Outline "bumps" dropped** (r7): no small perpendicular ticks on panel and arch outlines.
- **Carried by every look:** word colour two-tier (white words, lightly tinted status tablets, hostile marks deeper red under fire);
  reactive instability, dynamic (calm flight at level 1; a hit, damage, collision, sudden combat, shields failing, subsystems
  destroyed raise it, quiet lowers it); **the stronger, less-than-safe tier is the DEFAULT**, with a photosensitivity warning at first
  start and one clear switch to the safe (REDUCED) tier; strobing stops with the last hit, deeper red from level 6; a damaged
  part sputters ~10 s, then settles until repaired (a weapon's: `h2_damage.h`); no word or number is spared (hull, shield, range
  included); "<ITEM> LOST" in place of the text, one gun lost naming the item, GUN LOST only for a whole row; K1 (3.3); the
  navigation ribbon, depth-aware; the sphere S2 and the list's threat scope; the edge arrow; the "firing at us" cue; the 19p arch.

### 3.2 Layout rules
- **Draw order:** the panels (the arch, the target card, Corners' frames, list plates) draw last, everything
  in-world (brackets, lead and aim rings, ship markers, the threat sphere) before them. Every panel is see-through: marks show
  through, dimmed, never cut or moved. HUD effects (the arch's glows and waves) may cross our own ship. HUD 2's own edge arrow,
  at the screen edge nearest the target, bigger and brighter than the panels' red, its label always on screen, never over a
  HUD element, is only for a target off camera.
- **List and sphere:** the enemy list in the order of the installed game's own contact list, as often as the game sorts it (OW 2821, over A1's arrival order); the sphere shows every threat, no limit (A2): S2,
  wedges on stalks round the ship (no surface, no ring), and a panel version; crowded arrows keep the
  threat with the most damage done, damage potential against us, nearness (S1).
- **Firing at us:** a cue for a ship firing at us, hit or miss (rounds in flight toward us, near misses), apart from damage
  taken, in the list (a reserved slot before the range), the sphere and the arch; reader: Threat::firingAt.
- **Weapon tags at the crosshair: NOT APPROVED** (the maintainer, 3 Dec: "I never approved of the giant "GUNS, READY" things in the
  center"; every HUD 2 element needs their word, element by element: OW 1226).
- **The guide line (D1):** a world-space RIBBON from the ship to the waypoint, full strength whenever there is a
  waypoint, along a trade lane's rail (OW "navline"). A thing in space (OW 11 Dec 03:49): it begins behind and over the chase
  camera (all of it: what else was tried, `navway.h` Hang), ends as high over the last waypoint. A FIXED PATH like a monorail (OW 1960): only the join near the ship moves; it
  drifts back to a strayed ship. N4 LAYERED: OUR autopilot's bends, banked; hidden behind planets, ships. "Cruise
  ends" goes on the arch's speed (OW 1056). `core\game\navway.h`, `h2_navread.h`, `h2\h2_navline.h`, its look `looks\travel.tsv`
  `nav_` (`nav_shimmer` on its bends, OW 1821). On by default, to the objective too, in the waypoint's colour (OW 2623, 2638).
- **PX4's panels (2-3 Dec cards):**
  - Panels stand low in the corners beside the arch, the list's top may sit above the arch's top, every fact kept at every size ("Low corners", OW 1156; this answers "No panel starts above the arch", OW 1152; panels compact "without losing their legibility or the information", OW 1146). The free room inside is used (OW 1313).
  - The list is as wide as its longest name asks, up to its cap beside the arch (ListWidth); a longer name goes on under itself, whole, never cut nor scrolled (OW 2226, over 1157 and 1189). A row's icon is the contact's own outline; under its name its shield's meter above its hull's, across the row (OW 1743).
  - Consumables (BAT / NANO / CM / MINE): icons only, from the game's own files so mods change them, legible (OW 1158), as every item's picture in its own colours with a thin line in the faction's colour and a dark edge outside it (OW 1714); the controller keeps a D-pad sub-panel above and right of the weapons panel (OW 1148), no outline, a cross shaped more d-pad-like (OW 1152, 1158), each direction the action its binding does and a supply the bindings leave off the D-pad keeping its picture and count in a small spare row beside the cross (OW 1299, 1314; ACE's cruise on R3 tap, OW 1314); K&M the supplies two by two over the box (proposal).
  - The target card's words clear of its outline, its status lines as far from a flat capital's top as from its baseline (OW 1295); a panel whose facts are all unknown is not drawn, and no unknown fact draws (OW 1280, 1300).
  - A row a gun, always (OW 2018); the held target and one attacker always have a row, then the other attackers, then the first of the rest (`h2_panels_list.cpp` PlanRows). No panel's text steps down to fit: a bottom corner's box keeps its cap beside the arch (`h2_elements.h` Row::cap; OW 2117); `hud2.md`, "Rooms of the flight HUD".
  - **HUD size** is the size of the text and of what hangs on it: prompts, icons beside words, rows; panels widen a little with it; arch, sphere, crosshair and world marks keep Normal's (OW 2020, 2028); no separate text size for the panels (OW 1190).
  - A drawer is part of its panel, one outline and one light with it (OW 2609-2611); the target card's opens to its left, shut while LB's stands (OW 2524).

### 3.3 The target card, K1
- **Range for every target** (ships and non-ships): its distance to the nearest surface plus the 3 s trend, from one shared source so card, list and bracket agree ("Surface range, all", OW 1164).
- The NUMBER is frame-accurate (no averaging window, no lag), unsigned, updating every frame but readable (rolling digits,
  fades: smooth the DISPLAY, never the value); the side is the mark's.
- The mark (closing_rnd): candidate 3, range + trend: the target's range on a line with our gun reach marked, a bar to where it
  will be in 3 s, a head showing the side. Its own card row (README_r10 1, "K1").

## 4. HUD x controller preset
Controller presets (`ui_meta.h` kBind_*, `presets.h`): FREELANCER (default; LS throttle lever, LT afterburner, LS click engine
kill, LB the target picker and, held, the modifier), ACE (LS steers, the triggers throttle levers, RS strafes, A fires), CUSTOM;
options `weapon_groups`, `holds_as_toggles`.
1. **Never block a combination** (XAG 107): the HUD decides where and how; the controller setup decides what must be there.
2. **Glyphs from the live table** every frame (preset, weapon groups, toggles, stick layout); a moved action moves its glyph.
3. **Standard pad first:** every required input exists on a plain Xbox pad, the DualSense (Create = View) and K&M.
4. **A needed reading never disappears behind a preset's quietness:**

| Controller setup | Required |
|---|---|
| FREELANCER / CUSTOM | the throttle word on change; KILL while engine kill holds |
| ACE | a continuous throttle reading while a lever rests between 1 and 99 %; CM's answer on LB and D-pad left, cruise's glyph R3 (4 Dec 22:06) |
| weapon_groups 2 | the two group rows with RT / LT badges in the fight form |
| holds_as_toggles | a state word for every latched action while latched |
| K&M | keycaps, the contact list, the maneuver row |

## 5. Settings
- No setting chooses a layout: `hud_preset` and its options-page row are gone since 19 Dec 2026 (OW 2135). A player's file that
  still names it is read past and left as it stands. (The bench's replays of the old flight HUD keep the name for their own
  input: 0 Standard, 1 Focus.) Should a second layout ever come, it gets a row of its own then.
- The renderer's places: `modules\hud\data\looks\layout.tsv` (`h2_elements.h` Layout),
  the look named `standard` (`h2_game.cpp` kLayoutKey): 3.2's panels, the pad on the weapons box (OW 1148, 1239); another on the
  bench by `--layout-look`. No such look: the new HUD off, the game's own HUD up, the reason in `hud2 core status`.
- What a player sets: `hud_fade`, `hud_numbers`, `hud_parts` (each part on or off, four that close to their title), `hud_size`,
  `hud_house`, `hud_glow`, `skin_motion`, `dark_mode`, `color_blind` and the rest of `docs\data\SETTINGS.md`.

## Open
The lane-disrupted result code; the DualSense Create button as View under Steam Input; the power arc while cruising.

## Decisions
The maintainer's decisions on the layout (the latest word wins).
- Standard pad first; the HUD adapts to the controller preset and never blocks a combination (29 Oct 2026).
- One value, one place; a chosen sub-target shown (29 Oct). A peek on View double-tap was dropped by the maintainer on 22 Dec 2026.
- The lower centre devoid of HUD elements but diegetic ones; the cruise prompt to the bottom-left lane ("Yes, move it"); launchers'
  marks hidden while LOCKED; prompts tight to the bottom corners; no overlaps inside cards (31 Oct).
- The targeting display replaces the game's bracket, label and bars; name and distance on the card too (6 Nov; R13).
- "Presets stay": the presets design stays public (the maintainer's list of plans and working records).
- Focus, Speedrun and Guided dropped; the arch's setting is named `hud_arch` (28 Nov). Shoulders and Quiet dropped (18 Dec, OW 2135).
- PX4 is the base look; the r11 colour pass rejected; the arch (19p) is kept whole in every look, with no lightning at shields
  down (29 Nov; section 3.1).
- Reactive instability: the stronger tier is the default, with a first-start warning and one clear switch to the safe
  tier; outline "bumps" dropped (28-29 Nov; 3.1).
