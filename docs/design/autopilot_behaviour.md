# The Advanced Autopilot's behaviour: the design as built

What the autopilot does in flight and the rule behind each behaviour: its rules, combat, the objective mode, travel, docking and geometry, the situation arbiter's design, the direction. The product design (what the player gets, the goal model, the planner, the UI, safety, the maintainer's decisions) is `autopilot.md`; speedrun mode and where the time goes `speedrun.md`. The code map, the situation arbiter's mechanism, diagnostics and the HUD cues are `modules\autopilot\docs\AUTOPILOT.md` (sections 2, 6-8; this page shares its numbering). Every setting with its default and meaning: `docs\data\SETTINGS.md` `[Autopilot]` (generated from `src\autopilot_settings.cpp` `kDefs`). The per-leg times: `docs\data\SPLITS.md`; the runners' verdicts per mission: `docs\game\speedrun\dossier.md`. Game facts it flies by: `docs\game\ai.md`, `flight.md`, `combat.md`, `missions.md`.

## 1. Rules it is built on
- **Predictive, not agentic** (the maintainer, 17 Oct 2026): as capable as the best behaviour the test harness has shown, with no
  agent in the loop; fast, robust, general (ship, loadout, system level and factions from the game's data); the game's
  native logic, never emulated key presses where the game has a command; works with the game out of focus.
- **Capability first** (21 Oct): speedrun-grade; every behaviour is its own `ap set` setting with a sensible default and
  stays separable, so the player UI (the AUTOPILOT tab and its presets, built 25 Oct) stays cheap.
- **One start for every device** (26 Oct: "identical across K&M and Gamepad"): `StartSmart` (`start_smart` 1) reads the
  game's live state: an objective -> the objective mode; else a waypoint list (the player's plotted route or the mission's)
  -> travel along it across systems; else the target.
- **Keeps working whenever the game is not paused** (5 Nov, issue 25): no window, menu or page stops it; each gate checks
  the pause, never what is on screen (`docs\design\modules.md`). Pad input to a window neither steers nor hands back.
  Proof: `tests\game\ap_under_window.ps1`.
- **Never fights the player**: a stick past `autopilot_cancel` hands back; triggers still fire.
- **Game time**: decision timers and rate estimates run on game time (`core\game\gameclock.h`, the sum of frame dt);
  UI animation, profiling and log stamps stay on wall time.
- **Multiplayer: the server's word** (28 Oct; `core\game\mprules.*`, `docs\design\multiplayer.md`): a server chat line
  `[flvibed autopilot=on|travel|off]` (server senders only, the tag alone on its line) decides; a silent server gets
  `mp_autopilot`.

## 3. Combat
- **Target choice** (`PickTarget`, twice a second): hostile ships by attitude; attackers of us or of the escorted ship
  first, then fighters, damaged hulls, distance, a bonus for the current one; big ships last unless `big_ships`; the
  player's ORDER is kept until it dies; `finish_target`: a hostile within 1 km stays the target until it dies. Chase
  limit: out of range 8 s -> ignored 30 s (a flank run to a big ship's side resets it).
- **Steering**: lead pursuit (`Pursue`, shared with the test bot: the nose on the lead cross, binary throttle,
  reverse when close or turning hard, afterburner to close in) or the game's Trail (`steer` 1); between targets it flies
  toward the next. Ship-adaptive duel (`adaptive`, `duel`): close turn, wide turn or slash by the turn-rate ratio
  (`space::ShipMotionOf`). `steer_level` 2: the game's mouse flight does not turn the nose in the ship's own frame, so
  the steering is corrected for the bank.
- **Evasion, reactive and blended** (the maintainer: no hits = no evasion; more damage = more evasion; never at the expense of
  tracking): pressure = shield + hull lost in 2 s over the total (6 % = full), fading over ~2 s; the pursuit weaves around
  the lead cross (`weave_radius` 0.75 of the fire cone), slide bursts above 0.5.
- **Weapons**: one fire gate (`fire_cone` 0.5, a 0.15 s hold), continuous unless `bursts`; staggered fire (`stagger` 1:
  the N non-homing guns start one by one at k*r/N, by `space::FireAt`); each gun has its world
  point in every view, never the cursor. Every gun on a static target (28 Oct, the maintainer at M13's generators: "not
  firing everything it has"): the hold keeps all guns and the turret in reach.
- **Missiles**: wanted on need (outmatched by time-to-kill against time-to-die, a big ship, a slow kill) or by the economy
  (price <= 1 % of net worth and stock + expected loot >= 10); launched only when the predicted flight (from the game's
  munition data) is <= 1.5 s, the nose is on and the seeker's cone holds; `blast_flank`: no launch while another solid is
  within the round's blast reach of the ship. At a hold on a static target they refire at the pilot's
  missile_launch_interval_time.
- **Countermeasures** (`countermeasures` 1, every mode, only with a dropper and ammo; droppers counted by their ammo): only
  against homing munitions aimed at us, at most 3 per munition; a cruise disruptor always matters while charging or
  cruising. With none possible, the **missile dodge** (`dodge_window` 0.6 s before impact: a hard slide + afterburner).
- **Repairs** (`repair` 1): a damage model (measured loss rate against the attackers' gun potential x the hit rate learned
  in the fight, homing munitions due, rounds in flight with the game's shield formula, over 2.5 s with a 0.75 s reaction);
  **hull is sacred** (the maintainer, 20 Oct: shields are the expendable pool): a battery or nanobots before the expected damage
  would reach the hull.
- **Predictive layer** (`ai::ReadSelf`, `Assess`): own hull, shield, power, gun range, consumables; the threat in fighter
  units; leaves a fight below the flee threshold or when outmatched and losing (`caution` 0..2); free roam only, never in a
  mission (`FightOdds`).
- **Loot, the player's way**: tractor all (USER_COLLECT_LOOT) whenever worthwhile loot (fits the hold, worth >=
  `loot_min_value`) is in the tractor's reach, in the fight too; after a fight fly within reach and hold still; single items
  only with the hold nearly full.
- **Hold defends itself** (`hold_defend` 1; 28 Oct, two multiplayer clients died holding under fire): a Hold the player
  started answers attackers within 3 km with a Combat run where fighting is allowed, then resumes.
- **Scenario caveat** (the maintainer, 18 Oct): the tuned numbers come from one scenario (the starter Starflier against Liberty
  police at Manhattan); judge changes across ships, loadouts, enemies and levels; compare variants with paired A/B inside
  fights (`tools\test\harness\flbench.ps1`).
- **Run statistics** (status and the stop event): hit-time, evade-time, lost, dealt, dps, gun duty and accuracy, missile
  outcomes per launch.

## 4. The objective mode (`ap start objective`; host API v11)
A supervisor above the modes doing what the current objective asks, from the player's information (the objective text,
marks, refs, the script's live triggers; no runbook at run time): fight (a mission-pointed hostile within 6 km or an
attacker within 3 km); a friendly target ship (escort words: formation, refused -> follow); a hostile target (combat); a
planet ring or station (travel, dock only when the words say so); a lane ring with a dock verb (ride toward the neighbour
`space::LaneOpen` allows); the navmarker (travel); else rest (Hold).
- **Pre-stage** (`mission::GoalsAfter`): a step whose own condition fired while the script talks flies to the next step's
  targets (destroy objects: a hold 300 m off the nearest; a distance condition: its near side, flown through).
- **Fly-through** to a condition's near side when the marker sits near its sphere's edge (0.7 R); a trip that ends
  outside its condition goes again (4x).
- **Script goals**: never beyond 85 % of an armed leash (`mission::Leashes`: Cnd_DistShip outside Player -> FAIL); a goal
  reached with the step unchanged is dead for the step; a fight step is replaced only by a goal its own chain arms.
- **Trips**: a new trip within 150 m of the running one's destination keeps it (no brake, re-plot or cancelled dock); a
  goal that arms the next inside its own sphere is flown through to that one.
- **Line of fire**: a solar hostile to us never blocks it; event `line-of-fire solar <id> ... -> fire|hold`.
- **Hold on a static target**: gap `static_hold_gap` 20 m (a loaded launcher's blast radius + 10 m), a lateral run
  `static_hold_lateral` 35 m/s along the hull; station keeping from the braking distance + 60 m.
- **Story-script readers** (`core\game\mission.h`): `StepAdvanceOf` names how a step advances (**kill**, **timer** or
  other, following the objective's setters and armed triggers up to 6 hops); `LockTrapsOfLive`; `EscortByPlace`. Switches
  built on them, each default 0 until its verdict: `timer_destroy` (a "Destroy ..." step the script ends by itself is not
  fought), `td_window`, `ally_kill` (a kill anyone may make that unlocks the next dock is not fought), `escort_by_place`
  (an escort step with a player distance goal is flown straight to 70 % of it), `lock_trap` (no entry into a sphere whose
  trigger locks the dock while its unlock is still to come), `chase_kill` (Ashcroft's chase, M02). Verdicts:
  `docs\game\speedrun\dossier.md`.

## 5. Travel, docking and geometry
- **Route** (`core\game\route.*`): the fastest path from the game's best path (lanes, gates, holes), hazard-free (zones;
  planets' lethal zones by a berth + look-ahead from the flight model, `docs\game\flight.md`); a gate or hole as the
  destination is jumped through; a ride that ends early (lane disrupted) closes the ring where it stopped and re-plans.
- **Avoidance and ways** (`core\game\avoid.*`, `autopilot_geo.cpp`): real geometry first, `avoid::RayPath` (planes per
  berth, then a lazy A* lattice over 120 m cells, at most 80 000 rays); an elbow way first, else out first, then the elbow
  (at most 1.6x the straight way); a passage beside an obstacle that is clear for a ray but not for the ship + 20 m
  (`PassageVia`); rotating parts timed (`wheel_timing`, `avoid::WheelScan` / `WheelAim`: two ray scans 0.25 s apart give
  pivot, spin and the freest ring).
- **Lethal guard** (every mode): closing on a planet or sun death zone so that the edge is reached within 3 s -> steer out
  along the tangent, no cruise or afterburner.
- **Cruise**: from an airlock transit to the next jump or dock the cruise is kept (`CruiseLock`); a charge not done in
  10 s -> 12 s afterburner; a charge reset under fire -> 8 s afterburner; the charge starts at once after a jump-in.
- **Docking**: fast dock (never at rest under fire while a dock waits: afterburner round the entrance, then the request
  again); the queue shortcut; `ring_request` (a planet ring requested at full speed); a lined-up run closing above
  100 m/s keeps its speed to the request point; the dock holds its own goal through target changes and small stick nudges.
- **Airlocks**: within 1.2 km of the door and not lined up, engine speed (at most 120 m/s), no cruise; the door's line from
  its dock bay (`AirlockStage`); a mission's grant at an airlock is flown through at once and skips the airlock the ship
  came in by.
- **Hold mode** (`autopilot_hold.cpp`): run to the point, the game's Idle stop, the nose to the hold's target or along the
  next leg of the route by steering at zero throttle; flies back past `hold_radius`.
- Reverted, not to be rebuilt: early dock requests while cruising (the game's dock drops the cruise to 80); the
  fly-through centre over an airlock; the rejoin's speed margin; "far spokes" wheel timing. Switches that lost their
  verdict are deleted; their verdicts stay in the dossier.

## 6. The situation arbiter: why it is built so (its mechanism: `modules\autopilot\docs\AUTOPILOT.md` 6)
The maintainer (29 Oct 2026): a general autopilot for every task the game sets, re-orienting itself at all times, also when toggled off and on at any moment, multi-stage and multi-system on the fly, later natural-language orders. Remembered state that is not re-proven against the world was the root of real failures (a step key stored before its decision swallowed M07's; the host's objective survived a save load), so:
- **A stateless situation assessor (A37):** a pure function from one game snapshot to the situation (story step, marks, waypoints, system, dock state, contacts, threats, affordances), run on every activation and on events, never polling. The goal queue is the only memory and each entry is re-proven against the world; goals have *achieve* semantics (one already true on activation is done); side effects (a dock request, a lane entry, a purchase) check the game first, so none is duplicated.
- **A teleo-reactive arbiter** (Nilsson 1994: the first true condition in an ordered list wins, scanned continuously, so it resumes from any state; `autopilot.md` 4.3's order), utility with hysteresis only inside the auto planner's generators; composite goals expand HTN-style into steps that carry the state they expect, and a discrepancy re-decomposes from the current state (Goal-Driven Autonomy, EISBot). Not GOAP at the top (F.E.A.R.'s plans run a few actions; a poor fit for multi-system missions); not behaviour trees (a running node holds hidden state, the resume problem).
- **One plan format and one validator (A38):** the goal panel, the auto planner and a later language layer emit the same records (`goalqueue.h`: typed subject, when / done / fail in a small `Cnd_`-like language where Unknown is never done or failed, policy, source text, display ids from the game's strings), accepted by one validator that fails closed (references resolve, knowledge scope allows, the game's locks allow: `Act_LockDock`, `PlayerCanDock`, `PlayerCanTradelane`, `LockManeuvers`, locked gates; a best path exists). Natural language later (A43): grammar first, as VoiceAttack with EDDI does for Elite Dangerous; an LLM optional and out of process (constrained decoding guarantees syntax, never meaning); the validator is the safety, the parsed plan read back for confirmation.
- **The game's goal vocabulary (A41, `objective_kinds.h`: 44 `Cnd_` rows, 40 used by HD Edition, 16 job kinds):** distance and location conditions and the navmarker -> fly to; `Cnd_BaseEnter` -> dock / travel to a base; lane conditions -> trade lane; system and jump conditions -> jump / travel; `Cnd_Destroyed` -> attack / clear (the kill count); `Cnd_HealthDec`, `Cnd_ProjHit*` -> attack until, or a defend constraint; `Cnd_PlayerManeuver` -> fly to / dock / formation; `Cnd_LootAcquired` and the loot jobs -> loot; `Cnd_CargoScanned` -> scan; comm, timer and scene conditions -> wait (Held-like, facing the scene); base-side conditions -> player-gated base actions; `Cnd_DistShip` outside -> FAIL, `TetherBroke` and the nags -> constraints, not goals (`mission::Leashes`). Job steps are known by their `objective_text` id, in any language (A40, built); story steps by the NNObjective type and the step's `Cnd_`.
- **The toggle fuzz (A42, the test of "re-orients at all times"; not built):** seeded native `ap` toggles, about half on edges (lane entry, mid-jump, the dock queue, Held, ±0.5 s round an objective change, just after a load, mid-fight), off for 0, one frame, 0.5, 5, 30 s or perturbed; the oracles: the mission succeeds, time within a bounded cost per toggle, cold / warm equivalence (the decision after a toggle equals a fresh assessor's on the same snapshot), no forbidden act, no duplicate side effect; failures shrunk by delta debugging. The host-free tier exists (`tests\unit\goalqueue_test.cpp`, `situation_exec_test.cpp`).
- State: built behind `situation_arbiter` (default 0); the gate s7arb3 flew it at parity (481 decisions agree, 0 differ), so it gains no time by design; the switch-over waits for the goal panel and planner.
## 9. Direction and open work
Success is contextual (the maintainer, 18 Oct): kill objectives = targets destroyed with the least damage taken; against
overwhelming forces still win, scaling defence with the odds; an ambush during another goal may be evaded or ignored;
consumables by difficulty and the player's means. Long term: New Game to story end with zero input, beating the 2020
playthrough's times per mission phase. Open: the between-missions part (net-worth story gates, jobs, purchases, rooms);
an experience store per context; Turret Mode (the AI flies, the player aims with RS); the fights the maintainer called
suboptimal (M09, M13's St03 entry: half the fight with the nose off the target, fights at gun reach); the escort missions'
distance rules under the engagement policy.
