# HUD 2 in flight: the design

What HUD 2's flight HUD shows, where and by which rules. Part of HUD 2's design: `hud2.md` (the direction, the decisions with frames, the maintainer's "Decisions"); the arch and threat sphere `hud2_reticle.md`; the layout `hud2_presets.md`; the skin over the game's other screens `hud2_skin.md`; the cues `modules\hud\docs\HUD_CUES.md`. The code: `modules\hud\src\h2\` (its looks: `modules\hud\data\looks\`). The older flight HUD (`hud2_frame.*`, `hud2_parts.cpp`, `hud2_layout.h`, `hud2_target.*`, `hud2_cue.*`) is out of the game and kept as the bench's replay library; its mechanism: `modules\hud\docs\UI_HUD2.md`, whose section numbers this page shares: sections 3, 4, 5.1, 5.5, 7, 8 and 10 are there. Settings: `docs\data\SETTINGS.md`.

The maintainer's brief (25 Oct 2026): "a modern looking and feeling HUD that has the Freelancer flavor ... simple, intuitive yet completely and utterly fully functional"; "HUD 2 must support the entire game AND all new features!"; "keep things light and efficient". Since 13 Nov 2026 the classic HUD and HUD 2 are never mixed: `hud_style` picks one on every device; a device change switches only the prompts (glyphs or keycaps).

## 1. Principles
1. **One HUD.** HUD 2 hides the game's flight panels and draws its own, by one registry row per root (`UI_HUD2_SKIN.md`
   2.2); the targeting display takes the place of the game's bracket corners, label and bars (6.10); off-screen arrows,
   lead marks, crosshair and comm panel are HUD 2's own too; the game's damage arcs are hidden (`hud2_roots.h`), a hit's
   side is HUD 2's own flash (7).
2. **Status where the eye is.** Shield, hull and power are the arch's cells, bottom centre (`hud2_reticle.md`);
   detail goes to the corners. Meters drain downward (issue 18).
3. **Subtraction.** Each value in one place; plates only where text must hold over bright scenery; no permanent credits or
   hold (the maintainer, 31 Oct, B9): a payout or new loot is a notice that fades (section 6.5). The wash-out guard's one rule: `h2_wash.h`.
4. **Corners by job.** Top-left where you are going, top-right what you look at, bottom-left who is near (targets, allies),
   bottom-right what you fire and use; the side chat between the left panels; a danger at its own gauge (6.3).
5. **The lower centre is the arch's** (OW 1232 "Keep, bottom middle"); nothing else stands there (the maintainer, 31 Oct:
   "devoid of HUD elements (unless they're diegetic)"). The game's own reticle and brackets
   are not drawn.
6. **Freelancer's own art and language**: the install's button icons, the bracket and arrow art,
   the game's wireframe views, the palette (navy glass, light-blue chrome, cyan, active yellow, hostile red, friendly green),
   Agency FB.
7. **Symbols with one meaning**: a diamond is an objective or waypoint, an arrow at the screen's edge what lies off it, a
   missile its own model on the threat scope or sphere; a hit's side a transient flash.
8. **Shape is the label; glyphs only where they teach.** One glyph per cluster; a hold shows as a broken ring and the dim
   word HOLD before the glyph (26 Oct).
9. **State shapes the HUD** (`hud_fade` 1 CONTEXTUAL, section 6.1): parts wake on what concerns them and rest after 4 s.
10. **Sizes**: no text under 0.024 H (26 px at 1080p), glyphs 0.032-0.036 H, all scaled by `hud_size` and `text_size`
    through `promptfit::Hud2Scale`, which carries the aspect factor (16:10 costs a tenth). No size in percent: `hud_scale` is gone (OW 2326). Steam Deck mode: section 5.4.

## 2. Layout (its rules and the look: `hud2_presets.md` 3)
**Size by importance** (the maintainer, 5 Nov 2026: "only as big as they need to be, and only as big as their importance"). For
every flight element: rank it against what stands near it; start at the text floor; a plate must earn its area (if the
text reads over the worst background without it, it goes); a column exists only for content that is there now; state what
it covers in percent of the screen; the limits stand (`tools\bench\flight\space.h`: the fullest scenes rounded up, OW 2570;
only the maintainer raises one, OW 1193, as for the one size of a button's sign, OW 2833). Consumables on small dark cells, escorts as rows of the list; the target's view
stays in the target card. Panels never move and never overlap; at most they widen and retract, by one glide (OW 1986,
2000, 2530).

| Zone | Element | Contents |
|---|---|---|
| top-left | NEURAL NET | the objective as the headline, with the protected ship's name and hull and the mission's timer; system + zone; lane rings and time left, a dock queue, the waypoint's distance; the Neural Net's key and news dot. Under it the side chat, growing down, and the typing box |
| top-right | TARGET card | the live ship under its wire, the wire alone while it loads (OW 1788) (else its flat icon), attitude, class, level, name, faction, distance on the K1 line, shield and hull (only for what can be damaged); one drawer at its left for the parts, the cargo scan and the prompts (OW 2506, 2524); without a target ENEMIES NEARBY |
| bottom centre | ARCH | shield, hull, afterburner / cruise (weapon energy as an option), speed and throttle, the ship circle (`hud2_reticle.md`); a warning at its own gauge (6.3) |
| crosshair | aim | the cursor, the lead marks, the weapon group's number, the launchers' icons (6.6) |
| world | target and travel marks | the target's name, range, bracket and bars (6.10), a mark on every object in view, edge arrows, the navigation line, a bracket on ships that enter sensor range |
| top centre | maneuvers, speech | the maneuver row (K&M; its chips click), a new objective, the autopilot's chip and goals; the spoken line and portrait as a drawer of the panel that stands there, else of the screen's edge (OW 2606-2611) |
| bottom-left | TARGET LIST | targets in the installed game's own order (its contact list's rows, which NEXT / PREVIOUS TARGET walk; what it lacks after them) with their meters, five filters, escorts at its foot; the threat scope over the rows while a threat is in range (OW 2535-2536; round the ship by choice) |
| bottom-right | WEAPONS, SUPPLIES | a row for each gun and launcher (key, group, name, rounds, health); over it the D-pad cross with nanobots, batteries, countermeasures, mines (K&M two by two) |
| bottom corners | CONTEXT lanes | at most three prompts in two lanes beside the bottom panels (6.2), never in the lower centre |
| lower left | NOTICE | a payout or the loot taken in (6.5) |

Panels take the size of their content (the maintainer, 2 Nov: "they only need to be as big as the content they display"):
each panel's room and cap in `h2_elements.h`, its content in `h2_panels_*.cpp`; every change of size is one eased
glide (`h2_grow.h`), never by the state of the fight (OW 2000). The target picker takes the widest row over every category and the
fullest category's rows (floor 3, at most 7), so switching categories never resizes it.

## 5. Text (the fit rule, 5.1, and the game's own text in windows, 5.5: `modules\hud\docs\UI_HUD2.md`)

### 5.2 Real room, then more lines
The rule: "make full use of horizontal and vertical space" (the maintainer, 2 Nov 2026).
A panel sizes to its content up to its cap; a longer name goes on under itself, whole and at the same size, and the panel
grows. Nothing is cut with dots, nothing slides, no text steps down to fit (OW 2117, 2224-2231). The older marquee
(`core\game\marquee.h`, `tests\unit\marquee_test.cpp`) serves the older pages and the replay library. Spoken words use
their panel's whole room (OW 2641).

### 5.3 Prompts never marquee (`core\game\promptfit.h`)
A context prompt's label too long for its lane: one line; one line shrunk to 0.85 x nominal; two lines at the best word
split, shrunk to the floor; the ellipsis only as the last resort (`FitLabel`, `LabelMinWidth`). The action wheel's labels (classic HUD)
of two or more words take two lines too (`promptfit::SplitLabel`).

### 5.4 Steam Deck mode (`core\game\deckmode.h`)
On by itself at exactly 1280x800 (the maintainer: "1280x800 is a handheld"); `deck_mode` 1 / 2 forces it on / off. `text_size`
100 reads as 120 (a size the player chose stays); every safe margin reads from it (flight 0.03 and docked 0.05 become
0.0125 W / 0.015 H). Read by `hud2_layout.h`, `promptfit.h`, `promptbar`, `uiskin::LaneLeft`. Option row "Steam Deck mode".
## 6. Behaviour
### 6.1 Contextual HUD (`hud_fade`; `core\game\hudwake.h`, `tests\unit\hudwake_test.cpp`)
0 FULL, 1 CONTEXTUAL (default; 2 Nov). Per-element wake timers (the arch, the list, the weapons, the target card,
nav), 4 s after the last trigger, then the ease. Triggers: steering past 0.15 on the pad, or the mouse flight engaged with
the cursor 0.03 H off centre; boost; fire; a hit; a change in what the part shows. Each meter rests alone in calm (below
full 40 %, full 0). The game's cursor hides after 3 s without mouse input in flight, with the pad in control too
(`hudwake::CursorStep`), only when this frame and the debounced mode are space and the game is not paused, so every other
screen shows it at once. The hidden target list opens under the pointer (OW 2637). It wakes in calm whenever anything targetable enters or leaves our weapons range, no switch (OW 2667-2671).

### 6.2 Context prompts (`hud2.cpp`, `promptfit.h` `ContextLanes` / `PlaceLanes` / `FitLanes`, `hud2_layout.h`)
Two lanes beside the bottom panels: the left (the ship's movement: CRUISE, DOCK, GO TO) and the right (TRACTOR, TARGET
AHEAD); a prompt with no place beside the panels first takes the room under the side chat while the ship panel does not
show (the maintainer, 13 Nov: "I see some empty room below the side chat, why not make use of that?"; "Yes, merge it";
`hud2_layout.h`); where no lane has room, the same lanes above the panels (`LanesAbove`), else the last prompts give way. `CtxSide`
assigns the side. A prompt applies as long as its situation does (`hud2_data.cpp`); with `hud_prompts` 1, the default, the prompts show 4 s from a change of their set or
a player action (any that a shown prompt names too), then fade out where they stand, 0 keeps them (OW 2324; `promptshow.h`, `h2\h2_rules.h` PromptsRest). Cruise: `[Y] CRUISE` in calm after an actionable target's DOCK / TRACTOR, `[Y] CANCEL
CRUISE` while charging. A modal's prompt bar takes precedence (the lanes step aside); a cargo demand's answers stand on its own box (`hud2_skin.md` 6.2). The lanes never move sideways (OW 2635).

### 6.3 Alerts (issue 21; `hud2_layout.h`)
SHIELD FAILING, MISSILE INCOMING and HULL CRITICAL stand at their own gauge (`h2\h2_gauge.h`), the answer's box on the D-pad
cross with the button really bound (OW 1282). Two lines (the event over its answers), the accent on the edge facing the
gauge. A stack per side: the newest level, older ones a place down, each kept until faded. A dialogue reaching
a stack pushes that side's top card under it. Urgency: a 0.4 s burst, then a bloom on `LowPulse`
(1.5 Hz); off with `shield_cue`. The D-pad slot an alert names lights while its condition holds (amber `kWarn` when used up
or not fitted). Other alerts: a top-centre card for 3 s, skipped when a comm line says it.
The game's own alerts each have a home before they hide (the maintainer, D6: "Cards stay for dangers with a cure"; `hud2_roots.h`):
radiation is one standing amber line in the Neural Net panel (RADIATION · LEAVE THE ZONE)
with a card once on entry; the tail warning an unlabelled mark at its bearing, no stack slot; lag one small word
there, multiplayer only. A warning at its instrument:
"Once per session, then mark" (18 Nov; not built).

### 6.4 Targeting
RS: enemies first (`target_cycle.h`, `tests\unit\target_cycle_test.cpp`; `controller.cpp` SmartTarget): with a hostile within
10 km a cold press takes the nearest, a press within 3 s the next; else the nearest object in the ring. RS twice clears.
The enemies cue (`h2\h2_lb.h` `nearest`): pad, no target, enemies near, not the autopilot or turret: `n ENEMIES
NEARBY` and what the targeting press does, where the card stands. What stands at the target: 6.10.

### 6.5 The flight notice (issues 69, 70; `hud2_notice.h`, `tests\unit\hud2_notice_test.cpp`)
The maintainer, 11 Nov: "Credit payouts and new loot lists are notifications ... a piece of new information that pops up for a
bit, then fades away." One card at the lower left: appears on its event, holds 4 s from the last event that fed it, fades
in 0.15 s and out 0.4 s; a second event feeds the same card. Keyboard and pad, FULL and CONTEXTUAL; not in the letterbox
or under a modal; a dock, a load or the menu clears it. Placed by `PlaceNotice` off every reserved area; too wide for
every place it wraps ("Keep the wrap"); with no free place (a radio card there) it and its clock wait ("Wait for room").
A line whose take brought that item to the ship's limit says so, "SHIELD BATTERY x7 · FULL", for "Any item at its limit"
(13 Nov; `hud2_notice.h` AtLimit).

### 6.6 Weapons and consumables
Weapon groups on the pad (`wgroups.*`): EDIT GROUPS (LB's layer; the wheel with the classic HUD) lists the guns of the active group; A toggles a gun
(USER_TOGGLE_WEAPONn), D-pad up / down moves, LB / RB the group (USER_WEAPON_GROUPn), B done; the game stores the groups. The editor is a drawer of the weapons box; it and the on-screen keyboard are in HUD 2's design (OW 2618).
Group fire (issue 14): `USER_FIRE_WEAPON_GROUPn` fires once per keydown, so `HoldFireGroup` (`controller.cpp`) sends one
per frame while held and the guns' refire sets the rate. Y: tap = next group, hold = cruise, or the reverse
(`presets::Effective`, `y_swap`; issue 15). Torpedoes have their own row. Launchers hide while LOCKED.

**The weapon group cue** (`h2\h2_middle.h`): the chosen group's number at the cursor is solid while its guns reach the target or none is targeted, hollow when they do not (OW 2325 "Solid or hollow"; `h2\h2_model.h` GroupReaches: the longest reach of the guns switched on, as the target card's range line); `group_cue` 0: always solid; a launcher's lock, refill and last rounds stand at its icon under it (`h2\h2_middle.cpp` LauncherIcon). Only the older HUD had, since
6 Nov 2026, a row of marks above the ring, one per weapon group (`hud2_cue.*`, `tests\unit\hud2_cue_test.cpp`).

### 6.7 Tractor (`controller.cpp` ContextAction, `hud2.cpp` TractorCtx, right lane)
A on targeted loot in reach tractors it (USER_TRACTOR_BEAM); with no target A takes the nearest loot in reach; out of reach
GO TO. X tractors all. Prompts: `[A] TRACTOR <ITEM> · <range>` and `[X] TRACTOR ALL n` (the maintainer, 4 Nov: name and range,
which button does what).

### 6.8 The maneuver lock
While the game locks maneuvers (Act_LockManeuvers, IBehaviorManager +0xBC) a pad or key maneuver is refused with a log line
`event maneuvers locked: <action> refused` and a short answer on screen, instead of nothing.

### 6.9 LB's layer and the action wheel (`core\ui\lbmod.h`, `h2\h2_lb.h`, `wheel.cpp`)
Under HUD 2 a tap of LB opens the target picker over the list, LB held is a modifier: its chords stand in the drawers of the panels they
belong to, ENGINE KILL and COCKPIT VIEW over the arch (OW 1232, 1287-1289, 2564, 2576, 2598); every action can sit on any button (OW 2108). The wheel serves the classic HUD.

### 6.10 The targeting display (`h2\h2_travel.h`, `h2\h2_marks.h`; `modules\hud\data\looks\travel.tsv`)
It replaces the game's bracket corners, label, bars and arrows. No line to the target card (too far for the eye).
- **At the target:** the name on top, the range under it, the bracket's corners, then the bars below it, shield over hull, in the
  arch's cells, for every target (OW 1227, 1231); an unknown value is not drawn. As a choice the bars are two rings round it
  that deplete from top to bottom (`target_rings`, OW 2509). A low one beats as every low shield or hull bar of the HUD, the own ship's among them: whole for 6 s after its last loss, then on at 40 % of its light, a new loss brings the whole beat back (OW 2810, over 2412; `hud2_bars.h` LowBar).
- **The held target's block:** everything stands above the target: the name at the very top with the distance right of
  it, the shield's bar, the hull's; strongly visible, never hidden while the crosshair is on it; the talking mark on the selected target too (OW 2634, 2646).
- **A chosen part** breathes in its health's colour in the card's view, which swings round to it (OW 2508, 2511-2512, 2530).
- **Off the screen:** HUD 2's edge arrow with name and range on the nearest edge, clear of every panel (OW 1228, 1326-1336); small
  arrows for loot, other players, hostile ships near (one for a direction, with their number) and what the mission watches.
- **The navigation line** runs to the waypoint or objective, in the world, on by default (`hud2_presets.md` 3.2); while it is off an arrow points there.
- **A waypoint target** stays its type; being the waypoint adds its diamond; its distance once, by the bracket (OW 1944). Waypoints are violet.
- **Every object in view** has a small mark; none stands on a panel, a prompt or the subtitles (issue 77). The card keeps name
  and distance too (R13: one surface distance in both).
- Why: a stable place over a clever one, a layout solved rarely, a selected label that does not move (Eurocontrol EEC Note 21/00,
  Azuma and Furmanski 2003, Madsen et al. 2016); outlined text reads as well as a plate (Gabbard et al. 2007).
- The older display (`hud2_target.*`, 7 Nov, replay library only): four attitude carets on its diagonals pointing in the ship's
  place, each other ship takes the richest form that touches nothing, being the waypoint adds a small diamond round the caret.

### 6.11 Failing bars (`hud2_bars.h`, `tests\unit\hud2_bars_test.cpp`)
Every shield and hull bar (the arch, the target's bars, the list's rows). **A bar never changes colour:** both
effects stay in its own colour.
- **Breathing** from 25 % down, stopping above 30 %: a glow of fixed depth, 1.5 a second at 24 %, 2 at 17, 3 at 10,
  4 at 5, 6 at 2 % (OW 2361), the phase integrated and the rate low-passed over 0.2 s, centred on what is left with a
  short roll-off. No further loss for 6 s: depth falls to 40 %. Escorts: pips only, half depth.
- **The bloom** at zero, 600 ms from the frame of the break: the whole bar lights, the halo bursts outward, spreads and fades,
  the empty pips come up under it; words and numbers draw above it. A target's waits 60 ms behind the player's; at most two at
  once; the same bar at most once a second. A shield triggers on its `up` flag falling (a failed shield's value climbs
  offline); a hull keeps a ghost for the 600 ms.
- `skin_motion` 1: a steady glow rising as the value falls, a break fading in place; 2: steady, a break cuts. Pips, numbers and
  the alert card carry the state in all three. Beside the shield cue's edge flash (`HUD_CUES.md`) the bloom must not double it.
- Why: pulse rate is the strongest urgency lever in the warning research (Hellier and Edworthy; van Erp et al. 2015 across
  sound, sight and touch), and equal steps want a geometric curve; the rate
  says "worse", the pips and numbers say how much; the 6 s quiet state answers nuisance alarms (14 CFR 25.1322). Games
  read: a depleted bar goes red and blinks, a separate brief event (about 0.5-0.8 s) marks the break.
- No flash limit (OW 602, 2357: "Nope, that's your invented rule"); the warning at first start stands (OW 1074). The hull's hot
  colour's red share is 0.785, never toward pure red. No Harding or PEAT analysis was run.

### 6.12 What the ship does and what hits it (`tests\unit\h2_arch_test.cpp`; bench: `tools\bench\timelines\core_flight_life.tsv`)
No panel moves. `skin_motion` 1 and 2 and Hit effects (`LifeNow::fx`) take each to its steady form.
- **The rim** (`h2\h2_archrim.h` kRimWake; OW 623, 1678): a kick as the burner lights; dashes to both ends, faster as the cruise
  charges; a white run as it is reached, red ends as it is called off; a red run with the hull low; white for something new.
- **The circle**: the ship the hull, the ring the shield; low and full rows: all rules `h2\h2_archnews.h` (OW 640, 2346).
- **The patterns** (`h2\h2_pattern.h` PatternFlow; OW 562-564, 1993): a slow flow inward for 4 s after a change, then still; faster while
  a shield fills; the engine's charge, cruise and burner at their effect's own speed. Under fire the shield's cells keep their tone and
  take a blue edge (OW 1119-1121). The hull's broken ends give off embers under 60 %, more as it falls (OW 561).
- **Glitching** (`h2\h2_life.h` LifeNow::glitch, `h2\h2_grow.cpp` Tear; OW 903, 1679 "Between the two", 1739): under heavy fire each hit
  tears every panel for 0.08 s, then it stands whole for 0.11 s at least, to be read: strips and outline, 8 to 26 u aside, a third to a half of its
  height, red and blue beside its words. As the shield breaks (0.45 s), a weapon (0.35 s) or the
  generator (1.2 s) is lost up to half as much again and the arch too, at most three torn pictures in a row. The light
  drops by up to 45 % in every second picture, so once a hit. None goes white or black; the crosshair and its block stay whole.
  A lost weapon flashes its box white. A load or a launch tears nothing.
- **The shield generator destroyed** (OW 893, 903): its row burns out, the rim comes in, red and amber; waves, sparks.
- **A launcher at the cursor** (`h2\h2_middle.cpp`; OW 1231): broken, dim lines while the target is beyond its seeker's range; shot off
  it flies apart and its place stays empty.

## 9. Coverage (everything the game's flight HUD does)
| Function | HUD 2 |
|---|---|
| Maneuvers (free flight, goto, dock, formation, lane, jump) | the maneuver row at the top centre; the pad's prompts; progress and time in the Neural Net panel |
| Cruise | the arch's afterburner / cruise band charges, a white run as it is reached, a slowing cue on the speed as it ends (OW 1056); the prompt; an alert on disruption |
| FLvibed autopilot | the autopilot chip and goal panel, top centre; its mode and wait reason in the Neural Net panel |
| NeuroNet + news | the View chip (pad), five keyed buttons (K&M); news dot |
| Target and cycling | the card, RS (6.4), the LB picker; list rows click |
| Contact list with filters | the target list: the picker and a chord (pad), five filter tabs (K&M) |
| Hail, scan, tractor, formation request | LB's layer (pad), keys (K&M), the tractor prompts (6.7) |
| Own hull, shield, power; speed, throttle, burner, kill | the arch |
| Weapons, groups, ammo; consumables | the weapons box and the supplies (6.6) |
| Damage direction | the hit flash at its bearing (1.7; the game's arcs hidden), the threat scope or sphere |
| Brackets, off-screen arrows, lead | HUD 2's own (6.10, `h2\h2_middle.h`) |
| Objective banner and objectives | HUD 2's own line at the top centre, then the headline |
| Comms, portraits, chat, Neural Net lines | the spoken line's drawer, the side chat, which scrolls as a modern chat does (OW 2645) |
| Turret view, rear view | turret view named in the Neural Net panel; the reticle stays centred and RS turns the camera |
| Escorts, group | rows at the foot of the target list. Only allies who fight those hostile to us, more than a lone hull meter (OW 2665) |
| Payouts, loot | the notice (6.5) |
| Trade lane, jump, dock approach | the nav's bar: rings left, ETA, queue position, countdown; a queue reads QUEUED in place of the countdown, every dock kind (18 Nov; the word QUEUED 28 Nov, the chip already names the dock; built 28 Nov: eta::QueuedWords, the countdown afresh after the wait); a lone NPC holding the terminal: its release and our leg as one countdown, single player ("Yes, build it", 28 Nov; `hudinfo::QueueWait`), for proven kinds (`dockq::Proven`: a gate's spline and line, steering, hidden while disturbed) and entries seen out of formation (`dockq::FormationMemory`); else QUEUED, already before the answer when the queue is certain (`hudinfo::QueuePredicted`) |
| Speedrun timer | under the target card |
