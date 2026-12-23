# The controller: the design

The whole game on a pad, with glyphs and prompts instead of mouse and keyboard UI, at any resolution, aspect ratio and DPI: a standard pad (Xbox / DualSense layout; pro pads' paddles only as optional binds), read natively (XInput; SDL3 for PlayStation and Switch pads, and for a 2026 Steam Controller by `pad_steam_direct`, not tried on a real one) rather than through Steam Input. The feel is casual and assistive: never auto-steer the ship. Base and NeuroNet screens are driven natively (the game's own logic), not by moving the cursor. Development and tests need no device (device-layer injection). It is the controller module (`modules\controller\`; its entry: `modules\controller\README.md`).

## Where the design lives
- This page: the controller UI, device switching, glyphs, the presets, the pad HUD, New Game and speedrun mode. Haptics: `controller_haptics.md`. The flight HUD under HUD 2: `hud2_flight.md`; the skin's prompt lane and screens: `hud2_skin.md`.
- The module's reference: the pad layouts of 12 games behind the presets `modules\controller\docs\BINDINGS.md`; flight, aim and the test bot `FLIGHT_AIM.md`; the haptics mechanism `HAPTICS.md`; the research on adaptive UIs `research\ADAPTIVE_UI_RESEARCH.md` (all in `modules\controller\docs\`). The built binds: `docs\data\UI_SPEC.json`, `docs\data\SETTINGS.md`.
- Game facts: `docs\game\input.md`, `ui.md`, `windows.md`, `menus.md`.

## The controller UI
*The maintainer's brief, 25 Oct 2026: "nothing must only work with keyboard and mouse".*
**Not glyph swaps** (the maintainer, 17 Oct 2026): Freelancer's UI is mouse-led, and strong pad UIs keep the game's logic and data and replace the interaction surface (Diablo II: Resurrected swaps its whole HUD for a pad HUD in one frame, Baldur's Gate 3 drops its hotbar for radials and world prompts). Two layers, one state: switching device changes the view, never the state (a selection, an open screen's context, the autopilot queue). The design was decided in an interactive mock-up (its page kept as
`research\evidence\controller_ui\mockup_v2_index.html`, local) and read back into `docs\data\UI_SPEC.json`; the research behind it: `research\evidence\controller_ui\`.

#### 6.1 Principles added by the brief
1. **Seamless replacement**: the controller UI replaces the game's UI the moment pad input registers (one frame), and
   the game's UI returns on a mouse move or a key; both devices always work; a sticky Input device setting locks it.
2. **Everything interactable works on the pad**: every screen in the screen audit has a pad flow that ends in the game's
   own logic (native clicks, the hotspot records, the action dispatchers); nothing is cursor emulation.
3. **Intuitive and ergonomic first**: the default preset borrows the strongest reflexes (RT fire, LT boost, RS click lock-on,
   D-pad consumables, A context, B cancel), the most functions with the fewest presses, chords only for rare actions.
4. **Glyphs for Xbox, PlayStation and Switch**, chosen by the connected pad (HID ids) and overridable; confirm positional
   with a Nintendo swap.
5. **With and without the autopilot**: every preset has the autopilot one hold away and the hand-back on any stick; whether it flies,
   shoots or both is its own setting, with any preset (`autopilot.md` 8.5).

#### 6.2 Device switching (decision 13)
Last valid input wins on unpaused game time: pad = any button, D-pad, a trigger past 0.5, a stick past ~0.25 (above the
XInput dead zone, so drift never counts); keyboard and mouse = any key, ~8-10 px of mouse motion at 1080p in one frame
(scaled by DPI) or a wheel notch. After a switch the other device's axis-only signals are ignored for 300-500 ms;
buttons and keys switch at once. Only a new input switches: a button, trigger or mouse button going down, never one held
(holding a pad trigger and a mouse button together swapped the device every frame and slowed the game, 14 Nov 2026). The HUD and prompts swap in one frame; the cursor is hidden and hover disabled in pad
mode. Settings: Input device Automatic / Controller / Keyboard and mouse (`input_mode`); a pad unplugged in flight pauses the game (`pause_on_disconnect`). Built (`device.*`): the axis grace is 0.4 s (`kAxisGrace`), mouse motion is the host's real-mouse reading over consecutive frames, keyboard the raw `WinKey` hook (injected keys never count), and a stick takes the device back only by moving, so a worn stick never takes it from the mouse. Why the rules: no studio publishes thresholds; Burke's "5 golden rules of input" (last valid input wins, noise floors) and Unreal CommonUI's thrashing window are the engineering rules on record, and Ubisoft's auto-detect is the cautionary tale (prompts flickering with a drifting stick). One focus gate: a game in the background ignores the physical pad, menus and flight alike (`focus_only` the opt-out).

#### 6.3 Glyphs (decision 14)
Families Xbox / PlayStation / Nintendo / Steam over one positional layout (south = confirm, a Nintendo swap by setting; Sakurai calls south-confirm near-universal). Detection: the HID vendor id (Sony 054C, Nintendo 057E, else Xbox; a Valve device or `SteamDeck=1` gives Steam), with `pad_backend` 1 SDL's gamepad type; Steam Input's type is not read. Settings: `glyph_style` Automatic / Xbox / PlayStation / Nintendo / Steam, `confirm_button`, `glyph_look` (AUTOMATIC / COLOURED / HUD 2 GLYPHS, the maintainer's mix of both kits); the D-pad's directions always show as their icons, never as letters ("DL", "DR": OW 2573). Art: drawn by FLvibed itself (`core\ui\glyphs.*`: shapes and letters, 4x supersampled per needed size into one atlas per family; no art file, sharp at any size); Kenney's CC0 Input Prompts stay a possible swap. Elite paddles: U76.

**The face buttons' colours** (`glyphs::FaceRgb`; the maintainer's rule): each family takes the colours of its latest generation with coloured buttons, legibility on HUD 2's plates over an exact match: Xbox the Series pad (A 78BE04, B D84830, X 0D7CD5, Y D3C906), PlayStation the DualShock 4 (the DualSense dropped them; cross 8698BF, circle C37162, square CD94B7, triangle 57AB94), Nintendo the New 3DS (the Switch is monochrome; A F04050, B D7A44C, X 4075E2, Y 268E71). No maker publishes these: each was measured from one photo (the most saturated 5 % round each button, the channel medians), and B, X (Xbox) and X (3DS) raised in brightness alone to 4.5:1 against the glyph's body 0D0B1A. A face button's ring takes the same shade since 0.4.6 (`glyphs::OutlineRgb`; Steam keeps the chrome; a lit badge's ring stays yellow): over black every shade holds 4.6:1 or more; over white six fall to 2.1-2.5:1, under WCAG 1.4.11's 3:1 (the chrome ring held 5.0); no shade changed without the maintainer's word. Evidence: `research\evidence\glyph_colours\` (local).

#### 6.4 The presets (decisions 11, 12)
**FREELANCER (default)**: RS steer (gimbal lock on the target), RS click tap = the object under the reticle (the screen
centre with the reticle off), else the nearest enemy / tap again = the next of that kind / double tap = clear / hold =
rear view (the maintainer's scheme, 25 Oct; the double tap costs the cycle a double-tap window - B when nothing is running is
the fallback home for "clear");
LS throttle lever + strafe; LS click engine kill; RT fire; LT afterburner (hold); LB tap the target picker / hold **the LB
layer**: LB + a button does what the action wheel did (scan cargo, weapon group, edit groups, cruise disruptor, formation, comms,
contact filter, autopilot goals, HUD always / fades, engine kill, the autopilot's order, LB + B the cockpit view, LB + A the target's next part, held the whole ship, LB + X held the part before: OW 1232, 2096, 2564, 23 Dec 2026;
`core\ui\lbmod.h`), each hint standing by the panel it acts on. On the classic HUD LB held is the action wheel with the same actions
(picked with the right stick, dead-zoned; let go back to the middle it picks nothing; the right stick is the wheel's alone while it is
open and after it closes until let go, never steering, the autopilot's aim or its take-back). The maintainer's calls of
25 Oct: Freelancer needs no "my attacker"
bind, nearest enemy plus firing-selects-the-target cover it. RB missile / hold torpedo or cruise disruptor; A context
(dock, lane, jump, fly to; loot in reach) / hold formation; B cancel (free flight, drop cruise, cancel dock) / hold
reverse; X tractor loot / **hold turret view**; Y next group / hold cruise (0.3.0); D-pad nanobot / battery / countermeasure / mine; View
NeuroNet hub (map first) / hold
half a second = Advanced Autopilot on / off; Menu pause. **ACE** (arcade flight, for Ace Combat / Rogue Squadron / Star Fox hands): LS
steers (gimbal lock on the target), RS strafes, RT throttle up with afterburner at full pull, LT throttle down / brake
with reverse at full pull (the lever persists, as Ace Combat's accelerate / decelerate), A guns, B missile / hold
torpedo, Y nearest enemy / hold the target picker, X context / hold go to, RB next enemy / hold the target's next part, LB countermeasure, RS click
cruise / hold rear view (the maintainer, 4 Dec 2026 22:06: off the D-pad); no LB layer, no turret view, L3 engine kill / hold cockpit view, D-pad nanobot / battery / countermeasure / mine, View hub / hold autopilot, Menu pause. Favours one
thumb flying and aiming with the other free for the weapons; sets aside the finger throttle lever and the D-pad's
cheapness (the left thumb steers, so a nanobot mid-fight costs steering). A third, ASSISTED (the autopilot flies, you aim), is gone ("Drop it", OW 17 Dec
14:56: "Players choose the autopilot's role instead, with any button layout"): settings that held it (`pad_preset` 2) become
FREELANCER with the role Only flies (a chosen Only shoots stays) and its toggles back to HOLD (0.5.0's reset, `settings_reset.h`). Shared situations: menus
(D-pad / LS focus, A accept, B back / hold close all, X context, Y secondary, LB / RB tabs, LT / RT pages, RS scroll (what the focus is on: the list whose row the D-pad or cursor is on, or that text; Shockwave, 7 Nov 2026), RS click
reset view, LS click pad cursor), bases (LB / RB rooms, D-pad left / right characters, A talk, Y launch or job board, X
news, LS cursor), dealers (LB / RB side, D-pad rows, LT / RT quantity, A buys or sells after a question, never held: OW 2358; LS click mount, Y all, X filter), nav map
(`map.md` "The controls"), text entry (an own on-screen keyboard; A type, X space, B backspace, Menu done).
**Weapon groups**: a tiered setting
`weapon_groups`. **SIMPLE (0)**: RT fires the active group, group switching under LB;
**CYCLE ON Y (1, the default)**: Y tap flips to the next group, Y held is cruise (0.3.0; `y_swap` the old
order), **TWO GROUPS ON THE TRIGGERS**: RT fires group 1, LT group 2
(the Armored Core / MechWarrior pattern; afterburner moves to the LS click, engine kill under LB; ACE: A / B). In every
mode launchers fire only on their own buttons; groups are assigned with EDIT GROUPS (`wgroups.*`,
`hud2_flight.md` 6.6). The editor and the on-screen keyboard in the new HUD's design are `hud2_flight.md` 6.6's.
**Turret view** (the game's H): in FREELANCER **X held** (the maintainer's call) and under the
autopilot in every layout; not in ACE's own table (RS aims, RT fires, LS keeps the throttle and strafes, the ship flies straight on, B exits).
What the right stick does with the autopilot on: `autopilot.md` 8.5.

#### 6.5 The pad HUD and the screens (decisions 15, 16, 19)
**The flight HUD stays informative in pad mode** (the maintainer, 25 Oct: as with keyboard and mouse). Under HUD 2 (`hud_style` 2, the default) HUD 2 is the pad HUD: a device change switches only its prompts (`hud2_flight.md`). Under the classic HUD (`hud_style` 0) nothing of the game's HUD is hidden and the pad layer labels it (`src\impl\padhud.*`, `glyphs.*`; the pattern of Diablo II: Resurrected's labelled slots, BG3's world prompts and the shared prompt bar):
- **Badges on the HUD's own elements** a button acts on: the maneuver bar's buttons and the autopilot button (B free flight, A goto or dock, whichever applies, A held formation, View held autopilot), the cruise box (Y), the NeuroNet box (View), the contact list's expander (LB, the picker) and next enemy (R3), both over their header's line, the D-pad over each consumable (the direction highlighted), Y-hold over the active weapon group. **Size:** 0.45 of the control's height, 0.022-0.036 H, times `text_size`, never a fixed pixel size. **Placement, one rule:** centred on the control, half across the frame line of its panel that faces the open screen (where the HUD's own frames put their tabs); never over a control, never on a corner. The controls come by name (`ui::Collect`, visible only), so a hidden control has no badge, HudShift layouts hold, and the layer vanishes the frame the device switches. **Lit with the element:** the game's active yellow while the control is lit (the running maneuver, cruise, the active group, the autopilot), else the HUD's chrome blue. **Style:** the HUD's own chrome, the body in the panel base at 0.8 coverage (no plates or discs), letters in Agency FB, the face buttons in their family colours (6.3).
- A **contextual button legend** in the empty right-middle (the Lost Judgment / RGG pattern; `button_legend`, default on) listing only the actions that apply now with their counts (a dockable target: DOCK, CRUISE, TARGETS, MAP; a fight: FIRE, AFTERBURNER, MISSILE 24, NEXT ENEMY, NANOBOT 3, ...; the autopilot: HAND BACK, GOALS, AUTOPILOT OFF held), glyphs at the HUD font's height, stepping aside while a panel has its own prompt bar; an **autopilot status line** under the maneuver bar while the autopilot flies, cruise charges or turret view is on (`ap_status_line`; with keyboard and mouse too while the autopilot flies, with the key that takes control back); **world prompts** only when they add information now (`{A} DOCK` in range, `{A} / {X} LOOT`; `world_prompts`); the autopilot's prompts only for players who use it (`ap_hints`).
- **Who stands where on the classic HUD** has one owner, `core\ui\hudplaces.h`: the game's panels (measured from its live controls), the badges, an open window (the game's, a mod's, FLUF's), the goal panel, the pad's picker, wheel and groups, who speaks, the warnings, the status line, a pad screen's prompts, the legend, in this order of the right of way. Each asks it for a free place and says where it stands; none knows another. The prompts of the picker, the wheel, the groups' editor and the map stand on the game's bottom panels there.
- In both styles: the **target picker** on LB tap (its rows in the target list's order, the installed game's: OW 2831; X: the autopilot's order), the LB layer (HUD 2) or the **action wheel** (classic) on LB hold, the **goal panel** (AUTOPILOT GOALS), the **speedrun timer** under the NeuroNet box in speedrun mode. The prompts: one right-aligned lane at the bottom of every screen, contextual by default (every window, menu and modal while it is open; a base room when new or a decision is pending), never over the subtitles (`hud2_skin.md` 5; a departure from the first design's "bottom right, at most five"). The **pad cursor is on everywhere by default** (the maintainer, 25 Oct: rooms, the bar's characters, menus, dealers, the map), coexisting with focus navigation on every screen: the left stick shows it and the game reacts as to the mouse, it slows over its target (never below a third of the stick's speed, so it can always leave; panels and lists give no pull), a D-pad or bumper press hides it and focus carries on from there; A = click either way; the game's own arrow hides while the pad is the device; Off = focus only. A press belongs to the consumer that had the pad when it went down (`core\press_gate.h`: the B that closes a window never reaches flight). Every other screen has its focus and prompts in `hud2_skin.md` 4-7, `base_rooms.md`, `neuronet.md` and `map.md`.

#### 6.6 New Game and speedrun mode (decisions 17, 18)
NEW GAME (pad mode) opens a short list: NORMAL GAME (default) / ASSISTED (the autopilot ready from the first mission, its role Only flies set once at the start) / SPEEDRUN MODE (the in-game timer and a split per story checkpoint, the autopilot's speedrun preset, LiveSplit fed over TCP); one description line for the highlighted entry, A starts, B backs out; the mode is written beside every save (a sidecar record with the speedrun clock and checkpoint index), tagged on the load screens and locked per save (Mario Kart's "Smart Steering OK" flag; Celeste's and Hollow Knight's mode lists). With keyboard and mouse the game's own New Game runs (NORMAL). What speedrun mode does (the timer, splits, LiveSplit): `speedrun.md`.

**Open:** the Smart-Steering tick (a lamp on the reticle while the autopilot's aim corrects, as Mario Kart's), Steam Input's pad type, the maintainer's real-pad pass.

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **U1** Treat the key-command table, HUD colour bytes (0x679B84..) and HUD visibility bytes (0x679C0C..) as data: Discovery's client hook renames unused `USER_MANEUVER_` slots and rewrites them; `KeyMap.ini` is the truth per install (open (verify KeyCmdNames / KeyCommands point at the live table) ...)
- **U2** Camera switch function Freelancer.exe 0x549BC0 (esp+4 = camera object: 0x678BA4 first person, 0x678D48 third) into `docs\game\README.md` (open)
- **U4** FLSharp 0.9.2 mouse/cursor fixes (hooks at 0x41F30A, 0x420335, Acquire 0x41F7D3, byte patch 0x41EA9B) vs FLvibed's background virtual cursor: one test on the upstream HDE install (open; grew on 25 Oct 2026 (abf84ac): both now touch the cursor-shown ...)
- **U5** FLSharp 0.9.2 third-person camera motion fix (frame-rate decoupled) vs aim cues / projection timing: test (open; 29 Oct 2026 (7518008): more relevant: the turret view under the ...)
- **U6** Key-slot reuse: new `USER_` ids by renaming unused `USER_MANEUVER_` entries, handled in `HandleKeyCmd`, visible in the vanilla options screen: a path for pad chords in the controller-first UI (later)
- **U7** The decomp's nn_.cpp, `wincontrol_base.cpp`, `win3d.cpp` map the ~98 WinControl classes and NeuroNet message ids: the foundation for pad-native screens over the game's own controls (later; 25 Oct 2026 (abf84ac): the UI build mapped the classes it ...)
- **U8** QoL-patcher constant catalogue (contact refresh, damage-indicator fade, brackets, auto-level default, FPS cap, shake) as a checklist of settings to expose (later)
- **U29-U32** Built in 0.4.0: SDL3 linked statically as the second input backend (`pad_backend`; native first: SDL reads a PlayStation or Switch pad whether or not XInput answers), the haptics engine with Xbox impulse triggers, DualSense adaptive triggers and USB waveform haptics: `controller_haptics.md`. Open: feel on real pads (the maintainer's card), Bluetooth waveform (later), the probes owed (`modules\controller\docs\HAPTICS.md` 11).
- **U33** The Bindings screen (OW 2106; "Names below", OW 2347), for flight and the autopilot (menus, bases, dealers, nav map, text entry optional: OW 2107). Opened by A on the layout's row. Left the actions with their buttons, right the pad in use off its maker's drawing (`h2_padshapes.h`; only the make is known: an older model is drawn as the current one) and its eighteen names. A listens at once; a button in use asks SWAP / REPLACE / CANCEL; X clears; Y has the press (tap, hold, double tap), TOGGLE (fire's too, OW 2110), the prompts' button, the reset; leaving asks KEEP / REVERT. Nothing is locked (OW 2136; refused: an axis off the sticks, but the throttle on RT; an axis in the LB layer; a press on a stick's movement; the layer's one button in it). One line names what no button reaches, Menu held 2 s for the menu while that is Pause (OW 2142). Edits only in the three slots, a shipped layout is copied first; the file is the export, no device id in it; an unreadable one is said at the start and stays. The pad flies a slot whole (`core\ui\bindings.h`, dispatcher `presets.h`): the layer its second table, what a trigger has beside the throttle at full pull, toggles end at a death, a pause, a dock, lane or jump and when the autopilot takes or returns the ship. On the classic HUD the old card stays. Code: `binds_screen.cpp`.
- **U34** Beside the presets: stick layout Default / Southpaw (an axis sits on either stick or both), per-action Hold / Toggle and the timings are a slot's (U33); an ACE "Type B" (Ace Combat 7's trigger-throttle / bumper swap); no third preset (a trigger-thrust layout fights Freelancer's persistent throttle) (open).
- **U36** `text_size` stops at 150 %: XAG's 200 % is out of reach; the 0.024 H floor to be re-measured as glyph body height (open).
- **U37** Accessibility presets (Vision / Hearing / Motion / Motor, each Some / Full, as God of War Ragnarök) and a short first-launch screen of grouped shortcuts (Far Cry 6; the New Game prompt could carry it); search or filters over the ~140 advanced rows (XAG 112) (open).
- **U38** Real-pad path gaps found in the code: the virtual pad merges after the real read (`gamepad.cpp`), so slots, hot-plug, the focus gate and glyph detection never run in a test (the focus rule decided by the maintainer, 29 Oct 2026: a game in the background ignores the physical pad, `focus_only` the opt-out).
- **U76** Back paddles and grips as real buttons (Xbox Elite, DualSense Edge, Steam Deck L4/L5/R4/R5, Ally): P1-P4 rows in every pad layout, unbound by default; two routes (SDL's paddle buttons, "paddle keys" F13-F16 counted as pad input ... . Bindable already: the back buttons and grips of a 2026 Steam Controller read directly (`pad_steam_direct`) (later).
- **U77** The gyro steers as a wheel does (`gyro_roll`, `gyro_pitch`, `gyro_yaw`, `gyro_sensitivity`), only while the player steers. Not built: gyro aiming, an offset on the reticle added to the right stick, 1:1, off by default; a pause input; smoothing for tiny motion only; Steam's "gyro as mouse" taken as the same offset; two options rows; offline tuning from recorded ... (later (17 Nov 2026: a feature; parked, the maintainer's card when features are ...)
- **U78** Mission timers the game keeps but does not show (e.g. M12's 600 s collapse clock): read only if a client-visible timer exists, else leave (audit an audit note (development history) U4) (later (17 Nov 2026: a feature, research first; parked, the maintainer's card when ...)

## Decisions

The maintainer's standing decisions on the pad interface are in `hud2.md` "Decisions" (HUD 2, the classic HUD and the pad interface); the pad's own rules (binds, prompts, glyph names, native pads over Steam Input, testing without hardware): `CONTRIBUTING.md` sections 6-7.
