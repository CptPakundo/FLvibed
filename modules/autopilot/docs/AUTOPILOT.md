# The Advanced Autopilot: the mechanism

The autopilot's internal reference: the code (section 2), the situation arbiter and the look-ahead (6), out of focus and diagnostics (7), the HUD cues (8). What it does and the rule behind each behaviour (sections 1, 3-5, the arbiter's why in 6, the direction in 9) is `docs\design\autopilot_behaviour.md`, same numbering; the product design and the maintainer's decisions `docs\design\autopilot.md`.

## 2. Code
One file per job, shared types in `src\autopilot_impl.h` (the module map: `..\README.md`): `autopilot.cpp` (modes,
settings, personality, start / stop), `autopilot_frame.cpp` (Update), `autopilot_objective*.cpp`,
`autopilot_behaviours.cpp`, `autopilot_target.cpp` (target choice, situation, odds, missile economy and geometry),
`autopilot_combat*.cpp`, `autopilot_dock.cpp` (fast dock, queue shortcut, airlocks), `autopilot_travel.cpp`,
`autopilot_geo.cpp` (planners over the game's ray test), `autopilot_hold.cpp`, `autopilot_settings.cpp` (ini, status, the
`ap` command), `actuator.cpp` (applies the decisions through `core\game\flightio.h`). Core readers: `core\game\ai.*`
(the game's AI on the player ship: maneuver dispatcher, directives, the [Pilot] personalities with every field settable;
debug `ai ...`), `space.*`, `route.*`, `avoid.*`, `flight.*`, `mission*.*`. The game's Evade needs the host's guard (host API
v6 `GuardEvade`: a missing threat finishes it as for NPCs instead of crashing Common.dll; `docs\game\ai.md`).

Modes: goto, dock, follow, formation, face, escort, combat, hold, travel, objective, gunner (`role` 2: the player flies;
`autopilot_gunner.cpp`, stepped by core through `Guns`). Start / stop: View held 0.5 s on the pad; K, the maneuver bar's
button or HUD 2's chip on keyboard and mouse.

**The focus** (`src\focus.h` record and pure `Decide`, `src\autopilot_focus.cpp`): the mission's constraint, the
player's ORDER (until its target dies; `OrderToggle`: Ctrl + autopilot key, Ctrl-click, pad LB held + RS click, picker X; on what is
no enemy the order is a run: escort, dock, fly there, `FitOf`), a start's held
target, the ranking. The selection is written only through `SelectAs`; a fight adopts a hostile pick as the order and
takes any other back (its flight and missiles go for the selection; the guns: `src\gunshare.h`). Who owns the ship, the guns and the
countermeasures: `OwnDuties`, over `core\game\input_rules.h` DutiesOf.

Frame rate ("as independent of frame rates as possible", 18 Nov 2026): per-frame work steps by `g.dt`. Steering: a turn
rate per angle (`core\game\steer_law.h`), its proportional zone at least two frames' full turn (`steer_floor`); the
carrot's centring and the avoidance band run per second (`core\game\framerate.h`, anchored at 144 fps: "Tight, like fast
PCs", 30 Nov). Tests: `tests\unit\steer_rate_test.cpp` (30-240 fps); frame counters left: `tools\test\framerate_marks.tsv`.

## 6. The situation arbiter and the look-ahead (built behind switches, off)
- **Situation assessor** (`src\situation*`): a pure `situation::Assess(Snapshot)` over one snapshot of the facts the
  objective mode reads (`situation_snap.cpp`, the only impure part, reads only); the snapshot as text `snap v1`
  (`situation_io.h`, exact round trip) for fixtures. Taken on events (objective, marks, system, dock, launch, death, load).
- **Arbiter** (`situation_arbiter`, default 0; with it 0 nothing changes, `tools\test\decision_check.ps1`): the objective
  body runs in plan mode (it decides and plans but records its starts), `situation::Arbitrate` decides over the goal queue
  (`goalqueue.*`), and the executor (`situation_exec.*`, `ArbiterExecute`) starts the body's plan when the arbiter agrees,
  else the rules' plan. Side effects check the game first (`CheckSideEffect`). `situation_shadow` logs the arbiter's
  verdict beside today's decision without acting. Not yet judged in game.
- **Look-ahead** (`src\lookahead.*`, `look_log` default 0, logging only): at each objective decision `LookTarget` names
  the next step's goal while the current step only waits. Acting on it (L2) was not built: no case reached an effect a
  12-run comparison can detect (M02 Ashcroft ~0-3 s, M06 holers ~0 s, M02 escort unsafe).

## 7. Out of focus and diagnostics
- `deploy.ps1 -Background` (and a player's choice `run_in_background`): `core\host\focus.cpp` (frame gates, watchdog, focus guard, a virtual
  cursor written into the game's cursor state); `focus_only` drops only the physical pad (`src\impl\focus_gate.h`). The
  focus guard's thread snapshot runs every 1 s for the first 30 s, then every 10 s (0.7 % of a core).
- Events: `autopilot bump` (40 m/s lost in 0.2 s, not braking: the nearest objects); `autopilot minefield-damage`;
  `path ... rays .. ms`; `decide`; the maneuver lock refusal. Debug: `ap`, `ap set`, `ai ...`, `gunpoint`, `route ...`.

## 8. HUD cues
The shield and reticle cues it shares with the HUD (`modules\hud\src\extras\shieldcue.cpp`, `reticlecue.cpp`): design
and status in `modules\hud\docs\HUD_CUES.md`. Test aids: `drainshield <id>`, `shieldof <id>`, `laneopen <ring> [toward]`.
