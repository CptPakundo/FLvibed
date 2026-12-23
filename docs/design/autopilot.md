# The Advanced Autopilot: the design

The Advanced Autopilot flies the player's ship: travel, docking, fights, escorts and the story's objectives, on keyboard and mouse or the pad, started by the bar button or the pad's toggle (View hold), and it keeps flying whenever the game is not paused. In speedrun mode it aims at the top speedruns' times (`speedrun.md`). It is the autopilot module (`modules\autopilot\`, `EXE\FLvibed.ini` `[Modules] autopilot`; its entry: `modules\autopilot\README.md`).

## Where things are
- This page is the product design: what the player gets, the goal model, the planner, the UI, safety; the parts not built
  yet are marked. What it does in flight and the rule behind each behaviour (combat, the objective mode, travel, the
  situation arbiter's why): `autopilot_behaviour.md`; speedrun mode and where the time goes: `speedrun.md`. The code and
  the mechanism: `modules\autopilot\docs\AUTOPILOT.md`; every setting: `docs\data\SETTINGS.md` `[Autopilot]`.
- Game facts it flies by: `docs\game\flight.md`, `ai.md`, `combat.md`, `missions.md`, `spawning.md`; the runners' routes:
  `docs\game\speedrun\`. The pad interface it shares: `controller.md`; the adaptive-UI research behind it:
  `modules\controller\docs\research\ADAPTIVE_UI_RESEARCH.md`.
- Code comments that cite sections of the former AUTOPILOT_UX.md (merged here) refer to this page.

## 1. What the player gets
*The maintainer, 17-22 Oct 2026.*
- **A toggle at any time** (the pad's View held half a second in every preset, the bar button, `autopilot_key` K). With no
  instructions it does the sensible next thing (one start for every device: the objective, else the waypoints, else the
  target; `start_smart`). Given goals (fight here, escort X, go to base Y, dock, loot, finish the objective, a trade route)
  it accomplishes them expertly; the player can queue, reorder, cancel and override at any moment. **Any stick input hands
  back.**
- **Controller UI is a primary goal** of the controller module: keyboard / mouse and pad UIs switching live with the
  last-used device, with no loss of state. **Glyph swaps are not enough:** the game's UI is mouse-led, so the pad gets UI
  designed for it (6.1).
- **Constraints:** the game's native logic only (no cursor emulation, no key presses where the game has a command); the
  player decides the specifics; parity with the test harness; predictive (no agent in the loop); general (ship, loadout,
  system level and factions from the game's data); works out of focus; resolution- and aspect-agnostic.
- **Long term:** harness and autopilot finish the whole game with zero input; everything the UI can do is also a debug
  command, and the auto planner is the code the zero-input run uses.
- **"Do it all", in two senses** (22 Oct): at all times its best and fastest play, and the bespoke tricks of story, job and
  event missions, switched automatically. **Presets:** the default knows only what the player was exposed to and does tasks
  as given; the speedrun preset knows everything; behaviour patterns (focus, aggressiveness, routes) mix and match.

## 2. States, goals, reasons
| Term | Meaning |
|---|---|
| State | `Off` (the player flies), `Auto` (no goals: the planner picks), `Goals` (works through the queue), `Paused` (handed back, goals kept), `Held` (the mission or the game has control: story lock, cutscene, pausing popup, dock queue) |
| Goal | one thing to achieve, with parameters, a completion test and a failure test from game state (4.2) |
| Queue | ordered goals, the head active; after the last one `Auto` or `Off` (`after_queue`) |
| Reflexes | always on under every goal: countermeasures against homing missiles, need-based repairs, tractoring worthwhile loot in reach, self-defence; they never change the goal |
| Interrupt | a short goal that suspends the active one and returns to it: attacked, the escorted ship attacked, a hazard ahead, low hull with no nanobots |
| Reason | every decision carries a short text ("mission objective", "2 hostiles attacking", "hull 31 %, no nanobots") on the HUD and in `ap status` |

## 3. Knowledge, presets and behaviour axes
The speedrun research (`docs\game\speedrun\README.md`) showed the top runners' edge is mostly knowledge (trigger conditions,
loot places, money gates, scripted quirks) beside a few general skills. The answer is **one decision loop with tagged
knowledge and a weighted cost**, not separate modes.
- **One loop, three kinds of knowledge:** at each decision point (objective change, arrival, dock, fight start, a queued goal)
  the plan of lowest cost wins, from (1) general skill and game behaviour (hold-and-salvo, braking short, capital ships by
  class, the engagement policy: each a behaviour with its own setting), (2) game data read live (mission scripts, markets,
  wreck loadouts, ship and weapon stats, the universe graph; never copied into code), (3) a trick catalogue of the truly
  bespoke, as data. A trick with a general mechanism behind it is promoted into (1) or (2).
- **Knowledge sources** (`Source` in `modules\autopilot\src\autopilot_impl.h`): **Seen** (what play shows: objective text,
  comms, HUD, scans, the nav map, prices at visited bases), **Skill** (what a skilled player finds alone), **Hidden** (data a
  player never sees: script triggers, turret reach, wreck contents, unvisited markets), **Meta** (community knowledge: the
  trick catalogue). The scope (`knowledge`: 0 exposed = Seen + Skill, the default; 1 everything) decides which may drive a
  decision. Under exposed an objective is done as written, companions respected, no foreknowledge; flying and fighting keep
  full skill. **The exposure model is the game's own** visit record (one flag byte per object, `visit = <id>, <flags>` in
  the save, `docs\game\README.md` "Visit record"); reading it at run time is to do (until then exposed gates Hidden and Meta
  behaviours only).
- **The trick catalogue** (not built): per trick *when* (by the game's own mission markers: `Act_Save` nickname, `Act_SetTitle`
  id, objective, system, ship class; never a mission number), *needs*, *steps* (only the general layer's actions), *success*
  (how the game shows it, a time limit), *value* (seconds saved and risk measured in our own leg runs), *source* and *side
  effects* (a preset or goal states which are acceptable), *legitimacy* (game-native only; no save / load). A trick runs under
  a watchdog: on failure the general layer takes over from the current state.
- **The cost function, where presets live:** `cost = w_time * time + w_risk * (damage + death risk) + w_consumables *
  consumables + w_money * credits - w_gain * (what the preset values) + side-effect penalties`. A preset is a set of weights,
  a scope, the allowed side effects and default policies per goal type: speedrun (time, everything, every game-native side
  effect), competent (the default: exposed, balanced, nothing against allies), cautious, trader, bounty hunter, explorer.
  Presets are bundles of settings, never new code paths. Built: `ap preset speedrun | competent` set the scope and the hold;
  the weights are implicit in the behaviours' rules.
- **Behaviour axes,** any combination valid: knowledge scope; focus with no goal given (story / trading / job board /
  explore / patrol routes / hold: each a goal generator); engagement (destroy all / defend when needed / avoid: 4.4); routes
  (official only / shortcuts); objective fidelity (as written, or by the script's real condition: Hidden, so only under
  everything).
- **Player plans** run through the same queue, loop and catalogue as story and job goals; the planner that orders the
  speedrun's money route orders a player's trade plan.
- **Rules for new work:** every behaviour names its `Source` and has its own setting; a Hidden or Meta behaviour checks
  `Knows(...)`; world-knowledge queries go through one scope-aware access point; route and engagement take their policy as
  an input; speedrun work sets scope everything, never hard-wired.

## 4. The goal model
### 4.1 The record
`Goal { type; subject (object, position + system, waypoint, mission label, base + room, or none); params (distance, radius,
engagement policy, kills, time limit, goods, budget); origin (player | auto | mission | interrupt); confirm; state (pending |
active | suspended | done | failed(reason) | cancelled); reason }`. Goals are data: each type maps to a runner over the
autopilot's modes, reporting progress (distance, kills, cargo, ETA). The queue: `goalqueue.*` (built behind
`situation_arbiter`, `autopilot_behaviour.md` 6).

### 4.2 Goal types (completion and failure from game state; timeouts only as safety limits)
| Type | Done when | Fails when |
|---|---|---|
| Fly to (object, point, waypoint) | within the game's arrival distance (waypoint 150 m, station ~360 m) | unreachable, subject gone |
| Travel to system / base | arrived / docked | a locked gate or hole (`info_access_denied`), no known route |
| Dock | docked | denied (`nnv_dock_denied_*`), hostile base |
| Trade lane (ring + direction) | the lane's exit | `nnv_trade_lane_access_denied`; interrupted: re-planned |
| Jump (gate / hole) | the system changed | `info_access_denied`, `nnv_jump_gate_access_denied` |
| Formation / follow | joined; follow: never by itself (follows through docks and jumps by a setting) | `nnv_formation_request_denied`; the ship gone |
| Escort / defend | the ship docks or reaches its destination; no attacker for a quiet period | it is destroyed |
| Attack | the target destroyed | it left, docked, or stayed out of reach past the chase limit |
| Clear area (fight here) | no hostile within the radius for a quiet period | the flee rule fires |
| Loot | no worthwhile loot left | hold full |
| Hold / face | never (cancel / next) | - |
| Repair / resupply | hull and consumables back to the setting | no friendly base reachable |
| Mission objective | the game reports it complete | the mission fails |
| Trade run, base action (later) | sold / done, as the game reports | no profit, not offered here |

Composite goals expand into a plan of primitives when active and re-plan on failure (Travel = route then Dock; Trade run =
Travel, Buy, Travel, Sell; Mission objective = what it decodes to), shown as the goal's children in the queue.

### 4.3 Arbitration (every planner tick, twice a second; the first that applies drives)
1. **Player input** hands back at once (`Paused`; 8.1).
2. **Held:** `ai::MissionHolds()` (Act_LockManeuvers, a mission directive with priority: built, it refuses to start), a story
   cutscene, the docking queue, a pausing popup, death. The queue is kept; the strip says why.
3. **Survival interrupts:** retreat (flee threshold, built), repair at a base when the hull is low and no nanobots are left,
   a hazard ahead.
4. **The active goal** with its engagement policy; loot after a fight only within the goal's detour budget (`loot_detour`).
5. **Auto,** when the queue is empty and `after_queue` is auto (section 5).
A switch needs a margin over the current choice and interrupts end after a quiet period, so the reasons do not flicker.

### 4.4 Engagement policy and what success means
*The maintainer, 18 Oct 2026.*
Each goal carries a policy, set per goal or per goal type, or left to the autopilot: `fight` (engage, then resume; combat
goals), `evade` (afterburner or cruise away along the route, countermeasures, no detour to kill), `ignore` (reflexes only),
`protect` (fight whatever threatens the escorted or defended ship), `auto` (non-combat goals' default). **`auto` decides
contextually:** on a non-combat goal success may be not to fight, when the attackers are too weak to matter or too strong to
beat; from threat against own strength (the predictive layer's fighter units, toughness, area danger), their speed against
ours (cruise disruptors), the goal's urgency and the fight's cost; later from experience per context. The reason shows
("ignoring 2 weak pirates - docking first").
**Success:** non-combat goals at the least time, damage and consumables; mission kill objectives with the least damage
taken, not "everything dead"; consumables scaled by the fight's difficulty and the player's means.

## 5. The auto planner ("no instructions")
One goal at a time from game state, with a reason, origin `auto` (shown, cancellable):
1. **Survive:** attacked → clear the area (flee when outmatched).
2. **Mission objective** (story or job) when it decodes to a goal the story allows now.
3. **Protect** a mission-labelled or allied ship under attack (random traffic only with `help_friendlies`).
4. **Loot** worth taking in reach.
5. **Repair / resupply** at a close friendly base when low and out of nanobots, batteries or ammo.
6. **The player's waypoints** (the nav map's Set Waypoint): fly to each in order, so a player gives travel instructions with
   the game's own UI.
7. **Focus** (later): the preset's generator (trade, jobs, explore what the visit record says is unknown, patrols); else Hold
   ("nothing to do").
It never invents story actions (accepting offers, talking to story characters, choosing missions) unless a queued player goal
includes them (8.3).
**Reading the objective, from game data** (no runbook at run time): the objective events (`SetMissionObjectives` /
`SetMissionObjectiveState` / `DisplayMissionMessage`), the mission's waypoint list (0x672978, refilled at 0x53C370), mission
ships by label (`core\game\mission.*`), the story state and the room's characters. Decoding by the objective's own data: a
waypoint on a base → Dock; on a ship → Formation / Follow (friendly) or Attack (hostile); on a point → Fly to; labelled
hostiles near it → Clear area; a convoy to protect → Escort. The script's rules constrain every goal (labels never to attack,
ships that must survive, `Act_LockManeuvers` windows). Not understood → "objective: <text> - not understood" and steps 3+;
never a guess. Under exposed the objective is done as its text says; under everything the step's real `Cnd_*` may drive it
(M12's "destroy all Nomad ships" advances within 8 km of Toledo). The built objective mode: `autopilot_behaviour.md` 4.
**Learning** (later): each goal's outcome per context (enemies, ship, area, mission) with the tactic used feeds the
planner's choices; without data the defaults apply.

## 6. The UI
### 6.1 One device service, two interaction layers
The active device is `Pad` or `KbMouse`, last one wins with a small hysteresis (pad: any button or a stick past its dead
zone; mouse motion or buttons; keyboard messages). Every pad-UI piece subscribes, so the whole game switches together.
Keyboard / mouse get the game's own UI plus FLvibed's additions (the goal panel, the status line), clickable; the pad gets
controller-first screens where the mouse UI does not fit (few large focus targets, lists and radial choices, everything on
D-pad / face buttons / bumpers, sorted so the likely choice is one press away, no cursor). **Shared, never duplicated:** the
game state and its logic: every pad screen acts through the same native calls the mouse UI ends in (target selection
0x54BCB0, waypoints 0x4C4780 / 0x4CEEB0, maneuvers 0x4D8E20, room actions `room::`). A switch keeps the selection, the
queue, a pending confirmation and the autopilot's state, and never releases a command the other device holds.

### 6.2 Controls (as built; `docs\data\SETTINGS.md`)
- **Toggle:** the pad's View held (every preset), `autopilot_key` (default K, refused if the game binds it), the bar button.
  With a target and an empty queue the smart start (hostile → fight, friendly ship → escort, dockable → dock, else fly to).
- **ORDER / CLEAR:** Ctrl+K, Ctrl-click on the bar button / HUD 2's chip; the pad: LB held + RS click, the picker's X. It does
  what fits the target, the smart start's rule (`focus.h` FitOf); again on it, or on nothing, clears it. Ends at its target's death;
  paused at its mission floor (OW 2131).
- **The goal panel** (`goals.cpp`, built 26 Oct 2026, identical on both devices): opened by Shift + the autopilot key or
  Shift + click on the bar button / HUD 2's autopilot icon; on the pad X while it flies, or LB's layer. Pad-first: one column,
  tabs on the bumpers (Actions, Queue, Settings), every action on a face button: A do now (the old goal suspended), X add to
  the queue, Y do next, B back. Keys: the options page's grammar (Up / Down rows, Enter / Space DO NOW or CHANGE, Left / Right
  a value, Tab / Shift+Tab / Page Up / Down the tabs, Esc / Backspace close); clicks on tabs, rows and arrows through
  FLvibed's native click box (the game's hit test arbitrates click vs fire). Its keys: keycaps in its foot, the pad's on HUD 2's
  prompt bar.
- The panel never pauses the game and never takes the sticks: both sticks keep flying, so a stick still hands back (the panel
  stays open, the state Paused). While open the D-pad, face buttons and bumpers are its; RT / LT always fire.
- **The pickers** (pad): the target picker (categories as bumper tabs: Threats, Mission, Navigation, Ships, Loot; large rows
  in the order of the game's own contact list, with distance, attitude and the action A starts; moving the focus previews the target through the
  native selection; the quick D-pad targeting stays for combat) and the destination picker (systems → bases, gates, points of
  interest from the universe data, filtered to what the player knows and can reach, with route length and danger; "Show on
  map" folds into the game's nav map; A sets the route and offers Travel to / queue). K&M targets through the game's
  contact list and HUD 2's list: the pickers keep no mouse twin.

### 6.3 Showing what it does and why
Only while the autopilot is in use (a player who never uses it sees nothing, `ap_hints`):
- **The status line:** state + active goal + progress + reason (`AUTOPILOT · Dock at Fort Bush · 4.2 km · waiting for
  clearance`), a second line with the tactic in a fight and the next queued goal; Paused `PAUSED - you have control`, Held
  `MISSION HAS CONTROL` / `DOCK QUEUE`. Under HUD 2 it is the nav's AUTOPILOT chip with mode and wait reason (`hud2_flight.md`).
- A world marker on the goal's subject (an edge arrow off screen); the game's target box is not replaced.
- Prompts for what applies now, for the active device.
- Events: refusals, failures and completions as short toasts in the game's own strings where they exist; no new sounds;
  a rumble pulse on hand-back (`rumble`) and on a confirmation request (the `confirm` effect, `modules\hud\docs\HUD_CUES.md`).
- **The panel's content:** *Actions* built from context (for the target only what applies; for here Clear area, Loot area,
  Hold; for the nav map's selection Travel to; the decoded mission objective; Repair at the nearest base), each row saying
  what it will do ("Dock at Fort Bush - 4.2 km, route avoids the minefield"); *Queue* with state icons, composite goals'
  children, failure reasons; *Settings* the few player-facing choices (engagement defaults, loot detours, after-queue,
  docking cutscenes, confirmation level).

## 7. Parity with the harness
Each ability lands in one place (`core\game\*` or the autopilot module) and both use it: the harness drives the in-game goal
queue by debug commands (`ap goal ...`) rather than re-flying, and the harness's know-how (hazard routing, jump-in cleanup,
refusal lines, docking-cutscene skip) moves into the shared code. What the UX needs beyond what stands: the objective
waypoint and hazard routes in every travel goal (`core\game\route.*`); direction-aware lane approach; the multi-system route
over the system graph with locks (`info_access_denied`, the save's `locked_gate`); Defend (stationary escort); area radius
and kill count as Clear area's parameters; Loot as a stand-alone goal; Hold position; base goals (repair, buy, launch, story
talks with confirmation); trading (the commodity dealer driven natively); Held while a popup or briefing is open.

## 8. Safety
### 8.1 Never fight the player
Hand-back on a stick past `autopilot_cancel`, a keyboard flight command, mouse flight past a threshold, a click on the game's
maneuver buttons: in the same frame, releasing every command held, the queue kept (Paused). **Not** a hand-back: firing,
target changes (a hostile pick in a fight becomes the ORDER; any other the fight takes back: 8.5), a window, the goal panel.
It never moves the cursor or presses the player's keys for UI, and never toggles a maneuver the player just started.

### 8.2 Mission scripts
Held while `ai::MissionHolds()`, a story cutscene, the docking queue or the game's pause (a window that does not pause never
holds it): a mission directive on the player ship always wins. The script's constraints bind every goal and reflex: never
target labelled friendlies or fire through them, keep must-survive ships alive, do not fly past a trigger zone ahead of the
script when the goal is only "fly to". A locked gate or refused dock fails the goal with the game's reason, no retry loop.
Never USER_CANCEL inside mission scenes. Goals clear on a load and on death; docking completes a Dock goal; a travel plan
survives a dock only when its next step starts from that base.

### 8.3 Confirmations (`confirm`: all | important | none)
Asked before attacking a non-hostile, travelling into a system far above the player's rank or into hostile space, spending
money, any story-advancing action, selling below cost, in the status line ("Attack neutral Bretonia Police? Reputation will
drop · [A] confirm [B] decline"), flying the reflexes only meanwhile. The auto planner never produces these without asking;
queued player goals ask once when they become active. (Not built.)

### 8.4 Robustness
Every runner checks the game's state each tick (subject exists, op running, system unchanged) and fails cleanly with a reason;
every op survives its target's death (`docs\game\ai.md` "AI on the player ship"); out of focus works.

### 8.5 Who owns what (OW 12 Dec 18:14)
One rule (`input_rules.h` DutiesOf), the same in every view:
| | Ship | Guns, missiles, mines | Countermeasures | Right stick (turret view: the camera) |
|---|---|---|---|---|
| Flies and shoots (default) | autopilot | autopilot | autopilot | takes the ship back |
| Flies | autopilot | player | autopilot | aims |
| Shoots (`autopilot_gunner.cpp`) | player | guns, on the hostile the player selects; `gunner_launches`: the rest too, by the first row's rules (`PlanLaunches`, `HoldMine`; a static target counts as held: `HoldFacts`), while that hostile is the selected target; not here: `missile_keep_big` (the repairs read its look-ahead). Nothing docked, in a lane, jumping, at cruise | autopilot | flies and never ends it; View held or the key does. B too (FREELANCER; ACE's fires), after the player's own maneuver and cruise |

A server's "travel" turns the first row into the second and refuses the third.
A gun that cannot bear on the first target shoots another hostile in reach (`gunshare.h`); in the first row the player's trigger fires at the first target, with the guns near it.
While the guns are the player's, `turret_helper` (off by default) gives those that cannot fire at the cursor to the same rule, the cursor as the first target
(`HelpGuns`, `MayHelpShoot`: another player only by attitude; `turret_helper` 1 any hostile in reach, 2 and in a mission to survive only attackers: `ReadAttackers`, 5 s after the last sign; no launchers); the player's trigger passes them by. Not docked, in a lane, jumping, at cruise. **Next:** marks, by the maintainer's card.

## 9. What stands and what is open
Built: the goal queue with its harness verbs (`ap goal add | next | now | list | remove | move | clear`; `Add-FLGoal`, `Get-FLGoals`,
`Wait-FLGoal`), the auto planner in space (section 5 steps 1, 3-6), the device service, status line and prompts, the goal panel
and target picker, routing and travel by lanes and gates, the objective mode, and of the knowledge K1 (`Source`, `Knows()`, `knowledge`,
presets). Open: confirmations (8.3); the between-missions part: base goals and trading; K2 the
scope-aware access point; K3 the visit-record reader; K4 the trick catalogue
(first M10 wreck loot, the CA Minor companion shed, the M11 Phoenix kill), K5 the weights as data and the focus generators;
verified by one leg under both presets (exposed never reads a Hidden source).

## 10. Settings
Designed (`[AutopilotUX]`, not built): `after_queue` (auto | off), `engage_default` per goal type, `loot_detour` (m),
`help_friendlies`, `focus` (story | trade | jobs | explore | patrol | hold), `routes` (official | shortcuts),
`confirm` (all | important | none). Built: `docs\data\SETTINGS.md`.

## 11. Open questions for the maintainer
1. After a stick hand-back: keep the queue (Paused) or clear it? After the queue: Auto or Off?
2. Confirmations: is 8.3's list right; may the auto planner ever advance the story outside test runs?
3. Trading in free roam: only continue a route the player set up, or find profitable routes itself?
4. From the adaptive-UI research: a single-press route to the panel (the pad game menu); the Actions tab as a radial with
   sticky slots (the Queue stays a list); a "status" readout button (hull, shield, cargo, objective, the autopilot's reason).

## The autopilot button on the maneuver bar
**What the player sees.** A fifth button after Formation (`mock_maneuver_bar_autopilot.png`). A click is 6.2's toggle. Lit while
the autopilot is on (the active maneuver's yellow); grey when it cannot start (the maneuvers are locked, a cutscene, the
ship is docking). The game's "Auto hide maneuver bar" option hides it with the bar. The bar's frame grows by one button
pitch; the cruise box and the tab keep their place under the bar's left end. In pad mode the pad HUD labels the bar
(`controller.md` 6.5).

**Mechanism** (facts: `docs\game\README.md` "Options screen", the maneuver bar paragraph). FLvibed makes **its own native icon
button** with the game's factory (0x5A0C90), parented to `HUD_Maneuvers` and placed after the game's pass over its four
(`exe::ManeuverLayout`), so hit test, hover, click sound and "click on UI vs fire" are the game's. The click comes by the
`IconButtonClick` / `IconButtonActivate` detours, the lit state by the game's own messages. The icon: an own `.3db` mesh
(`docs\game\menus.md` "Icon meshes") while the button rests; lit or refused, or without the file, the same picture drawn in the state's colour. Tooltip: only if a private string id can be served, otherwise none. Setting `[Controller] maneuver_button` (default 1). Any unresolved symbol = no
button; the key and the pad chord remain.

**The key** (`[Controller] autopilot_key`, shown and rebindable on the Autopilot tab; the game's Controls page cannot
list it - the command table is fixed). Checked at start against the live keymap (0x67C258): a key the game binds is
refused with a log line and the row says so. Ignored while the chat field (`CTID`) or a text field has focus.
The default is **K**, the only plain letter HDE's `keymap.ini` leaves free (every bound key: `docs\game\README.md`
"Keyboard"); rejected: F10 (a system key, Alt+F10 a debug command), Shift + A (a chord on strafe left), Caps Lock (it
toggles the OS state).


## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **A1** Between-missions layer: loot first, trades second, jobs last (Fort Bush depot pods with a Rhino = 23,040 cr per pass, M03 convoy artifact pods, M10 wrecks; one trade per hop: Optronics Leeds->Cambridge, Diamonds Cambridge->Leeds ... (adopted in part (FT1 money step Invoke-FLMoneyPlan buys a below-price ...)
- **A3** Shed the companion before single-bay docks: engine kill at 4.5-5.5 km (M03 CA Minor, M04 Magellan gate, M10 Holstein, M11 Mitchell) instead of letting it dock first (35 s lost at Willard). Revised by the videos (V5.6): hold ... (open (25-60 s per campaign). 24 Oct 2026: not built; the splits put ...)
- **A4** Lane / gate entry on the script's companion-distance condition (M01a Brandt within 2000 m; M02 "at Game Saved"), not on the comm (open in part: 1133a16 moves a followed mission lead that rests 15 s ...)
- **A5** Loot targets as mission targets: depot cargo pods (`HpCargo01..04`, 16 H-Fuel each), M03 transport 2's pods, M10 wrecks (Onyx 4C, Diamondback 5C); verify the "only 2 pods unless an enemy within 2.4 km" reputation guard. Videos ... (open (no money / loot work since 22 Oct; the only loot code is the ...)
- **A7** Softlock guards: M03 keep a Rheinlander alive until the bombers spawn; M10 dock the Osiris only after its navmarker; M13 Osiris (unknown cause, cost the record ~2 min): log objective/dock state there. Videos: the WR's M13 Osiris ... (open (log the M13 Osiris state; low priority). 24 Oct 2026: M13 has ...)
- **A9** CM dropper one-shot cases (M08 platforms, M09 battleship, M12 cruise disruptors after the 3rd generator) inside `cm_shield_fraction`. Videos: CMs only against Rheinland missiles (never Nomads); M08 platforms die in 2-6 s at 0-100 ... (open in part (24 Oct 2026: a disrupted charge under fire -> 8 s ...)
- **A11** Before changing route / dock / avoidance code, read the native behaviour: decomp `common_gotobehavior.cpp`, `common_dockbehavior.cpp`, `common_obstacleavoidance.cpp`, Content `DockQueues.cpp`, `SystemConnections.cpp`; and the ... (open; the Leeds dock timing is answered by 30e260a (the ring behind ...)
- **A12** Mission identity from the game's own markers (last `Act_Save` nickname, `Act_SetTitle` id, the save's `[TriggerSave]`), never "`Mission_13` = finale" (Crossfire keeps the state at Mission_13 for 30 missions); runbooks keyed by ... (open in part: the generic leg driver (024cf8e Leg.ps1: one set of ...)
- **A13** `state_graph.db` structure (21 states, transition matrix per FIGHTER/TRANSPORT/GUNBOAT/CRUISER x LEADER/ESCORT; combat AI overrides most) into `docs\game\ai.md` / kb (open)
- **A16** Hold-and-salvo at static targets (generators, satellites, platforms): cruise in, brake ~100 m short (1.2-1.3 s / ~90 m from cruise), hold still 30-80 m off the hull, fire every gun / missile / torpedo / mine, cruise out on the ... (adopted: built 8df84fb (tested: M13 from St03 470 / 500 s, M09 from ...)
- **A17** Point-blank launches: replace the torpedo "never inside radius + 150 m" ban (5da0a9e) with an impact-point-on-target + blast-radius check; runners fire missile / torpedo salvos from 0-100 m at every static / capital target and ... (adopted (8df84fb: real-hull blast rule, narrow corridor, no flight ...)
- **A18** Capital ships by class: experimental battleship (M10) from inside its model - engine kill at cruise, coast in along the long axis (run 2 into the gantry at ~265 m/s), sit at 0 m, zero damage taken there (all runs, 30-36 s ... (open. 24 Oct 2026 (1defa3f): not built; the splits size it - ...)
- **A19** Static-objective targeting: no target hopping (the "pressed" rule, 23855e0, switches to fighters only on a hull threat after batteries are spent); consumable policy from the runs: batteries for capital fights, shield holding and ... (adopted in part (4c7d3fe, untested: a held static target is kept ...)
- **A20** Leave on the banner: cruise out the instant the objective changes (M10 Sigma-13: 8 heavy fighters in 57 s nearest-first at 80-200 m, battleships ignored, out on BREAK OFF); start travel on the objective change and drop holds that ... (open in part; V11: the runners leave on the KILL, before the banner ...)
- **A21** An objective banner is a trigger, not an order: route by the script condition that advances the step - M12 ignore "destroy all Nomad ships" and fly to Toledo (the trigger is within 8 km; +161 s), M04 straight to Mactan after the ... (adopted in part, tested in game 23 Oct 2026: distance goals (M08 hole ...)
- **A22** Chase targets at cruise and engine kill to fire while coasting at cruise speed: M02 Ashcroft in all runs (110-230 m behind, he ejects in 6-10 s; ours travels to a point first: +102 s) (open. 24 Oct 2026 (1defa3f): not built; M02.pod (Ashcroft until he ...)
- **A23** No waits at hole entrances; at gates request at once when no NPC is going in (our runs wait 10-46 s for an NPC to follow: Sigma-13 / Tohoku 10-13, Leeds hole 22, Chugoku 46, Colorado gate 11); keep the scripted waits all runs ... (open in part (24 Oct 2026: the M12 Omicron Minor hole under fire is ...)
- **A24** Dock stalls to diagnose in our logs: M10 Osiris granted at 5 m, then 91 s before the bay took us (runners 15-18 s; ~110-125 s); Holstein refused twice ("reply 1", ~18 s) (open, changed shape (24 Oct 2026, 1defa3f): the Osiris stall is not ...)
- **A25** Late cruise cut and hop rule: hold cruise to stopping distance + hold distance; afterburner for hops under ~1 km, cruise above (also inside the lair / Dyson sphere); cruise within ~9 s of every launch / jump exit. -10..-20 s per ... (open - corrected 23 Oct 2026 (CAL #10, the user's play-by-play and ...)
- **A26** Cruise-disruptor waves: fly on the afterburner instead of fighting when the objective is a place (run 3's M09 Chugoku wave: 126 s fight + 70 s at 198 m/s; 0-60 s) (open in part (24 Oct 2026: travel burns 8 s at once on a disrupted ...)
- **A27** M11 LNS-Phoenix kill (commenter on run 2): after the Mitchell escape form up with the Phoenix, after the first Nomad wave engine kill at cruise and kill it - Walker's scene starts at once and the gate is still reached; run 2 ... (open (~30 s). 24 Oct 2026: not tried; M11 fails ~50 % at the Zone 21 ...)
- **A28** Purchases: one dock for offer + shop (runners shop after the accept: CA Minor, Cambridge, Hood, Osiris); ship path options from three runs (Defender at Missouri FT2 / Rhino at Pittsburgh for hold, Crusader at Norfolk FT4, Anubis ... (open (purchase planner; no work since 22 Oct))
- **A30** Cruise charging is a hidden cost (V11: 117-142 charges per run, 550-680 s): avoid aborted / repeated charges, start the charge on the kill (the runners: the instant the last target dies, before the banner), keep cruise through ... (in part: the cruise kept across arrivals and step changes, no charge ...)
- **A31** Battery bursts: refill a failing shield with ~9 batteries at once (generators; Nomad battleship 7-10 per shield failure) instead of spending them as the shield falls; nanobots after real hull loss (open; confirmed by the user's M12 run (batteries 29 -> 20 in one ...)
- **A32** Use the game's own autopilot where it is as fast (the runners: Goto / Dock / Formation ~27 / 18 / 21 % of non-lane space time - formation behind leading NPCs, dock approaches, long free legs); hand-fly only what decides time (open (measure vs our travel); no work since; tools\routecmp.py ...)
- **A33** Refill consumables mid-fight from loot (tractor between kills: nanobots / batteries went back up in runs 1 / 2); take damage when the clock matters (M06 Glorious ends at 0.37-0.70 hull) within the hull-is-sacred floor (open; 1defa3f: only the M12 power cell is tractored in passing ...)
- **A34** For the working session: pick targets by the gold-vs-par gap, mapped to the research idea that addresses it (`docs\data\SPLITS.md` 24 Oct 15:44; gold = our best segment in any run): M04.mactan +119 (bounty hunters, 140 s vs 22: A6 ... (open (note for target choice). 648d6bd: M04.mactan gold 136 (+115 ...)
- **A35** The hold at armed capital ships vs the runners' 0 m: afa1754 refuses the static hold at any target with 4+ guns covering us (the M13 Nomad battleship killed a hold re-anchored 42 m off its hull in a second); the runners sit at 0 ... (open (M13.bsdown +43, M10.expdone +67 gold); 29 Oct 2026 (7518008) ...)
- **A36** Engine kill from cruise is unmeasured in our build: FREELANCER_RE (54c6d9d, 6e92a92) measured engine kill after the afterburner (holds ~93-100 m/s), during a charge (cancels it, coasts ~100 m/s) and the keyboard toggle (no speed ... (open (probe first); 29 Oct 2026 (7518008): in use (4c67fee) ...)
- **A37, A38, A41-A43** The stateless situation assessor and teleo-reactive arbiter over the goal queue, one plan format and validator, the game's goal vocabulary, the toggle fuzz, natural-language orders later: designed and built in part behind `situation_arbiter` (`autopilot_behaviour.md` 6; open: the switch-over with the goal panel and planner, the toggle fuzz, the language layer).

## Decisions
The maintainer's standing decisions on the autopilot and speedrun (the latest word wins).

- Autopilot and speedrun both stay goals; every new autopilot behaviour is its own setting with a sane default and a named
  knowledge source (12 Nov; section 3).
- Predictive, not agentic; native logic only; any stick input hands back; the player can queue, reorder, cancel and
  override goals at any moment; good pad support needs pad-designed UI, not glyphs on the mouse UI (17 Oct).
- A per-goal engagement policy, `auto` by default for non-combat goals; success is contextual: kill objectives with the
  least damage taken, consumables by difficulty and means (18 Oct).
- "Do it all": its best and fastest play plus the bespoke tricks, switched automatically; the default knows only what the
  player was exposed to and does tasks as given, the speedrun preset knows everything; behaviour patterns mix and match
  (22 Oct).
- Capability first (speedrun-grade), a UI with toggles and presets later; identical on keyboard + mouse and pad; it follows
  the player's state at each activation; it keeps flying whenever the game is not paused (26 Oct-5 Nov).
- As independent of frame rate as possible (18 Nov).
- Every "time remaining" FLvibed shows (ETAs, arrival countdowns) is calculated "intelligently, and in a way that comes
  very close to what will be ground truth", each measured against real time; "Keep tuning strict": within about 1 s
  everywhere (issue 96, 17-18 Nov).
- Speedrun method: study the runners per leg first; their times are the minimum goal; HDE keeps vanilla behaviour (Oct 2026).
- A leg package needs the runners' study signed off; a stall ends it (12 Nov).
