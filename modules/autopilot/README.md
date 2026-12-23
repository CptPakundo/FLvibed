# FLvibed Autopilot module

Part of FLvibed: read `..\..\CONTRIBUTING.md` first. **What:** the Advanced Autopilot, its goal panel and the bar button. `EXE\FLvibed.ini`
`[Modules] autopilot` (absent = follows `controller`). Its design: `..\..\docs\design\autopilot.md` (the product design: goals, planner, UI, safety, and its decisions) and `autopilot_behaviour.md` beside it (what it does and the rule behind each behaviour); the code and mechanism: `docs\AUTOPILOT.md`.

| Path | What |
|---|---|
| `src\autopilot_module.cpp` | the table for `..\..\core\game\modslots.h`; `Attach` publishes its view before the settings load |
| `src\autopilot_view.cpp` | everything the rest may reach: `..\..\core\ui\views.h` AutopilotView |
| `src\actuator.cpp` | applies its decisions, in the frame's slot, through `..\..\core\game\flightio.h`, merged by `input_rules.h`; the pad is the view `PadFlightView` |
| `src\autopilot_impl.h` | shared state, globals and prototypes, private to the module |
| `src\autopilot.cpp` | the core: modes, settings and personality, the state, start / stop |
| `src\autopilot_frame.cpp` | Update |
| `src\autopilot_objective*.cpp`, `_behaviours.cpp`, `_target.cpp`, `_combat*.cpp`, `_dock.cpp`, `_travel.cpp` | the objective, behaviours, targets, combat, docking and the queue shortcut, travel |
| `src\autopilot_geo.cpp` | the geometry planners over the game's ray test: clear lines, arcs, passages, avoidance |
| `src\autopilot_focus.cpp`, `focus.h` | what it is after and why: one record, one rule |
| `src\autopilot_gunner.cpp`, `autopilot_guns.cpp`, `gunshare.h` | the guns: which gun shoots what, the turret helper |
| `src\autopilot_hold.cpp` | the Hold mode: keep station, the rest point, the look |
| `src\autopilot_util.h` | the shared idioms: `Throttle`, `Progress`, `Unstick`, `ChargeFallback`, `SteerTo`; vector maths in `..\..\core\game\geom.h` |
| `src\autopilot_settings.cpp` | the registry `kDefs` over `..\..\core\settings.h`, one row per `ap set` key; ini, status, the `ap` command |
| `src\situation*`, `goalqueue.*`, `lookahead.*`, `ash_ride.*`, `strafe.h`, `city_hold.h`, `dock_skip.h`, `lane_end.h`, `objective_kinds.h` | pure rules, each with its test; `docs\AUTOPILOT.md` section 6; decides only with `situation_arbiter` on |
| `src\autopilot_watch.cpp` | the own dock's cutscene skip |
| `src\goals.*`, `src\barbutton.*` | the goal panel, the bar button |
| `src\aphost.h` | host calls through `hostcalls`, failing closed |
| `src\host\main.cpp` | the host part: guns' aim, jump-in count, Evade guard, the bar's button (`router::Ap*`) |

With the controller off it runs from core's frame (`..\..\core\game\coreframe.*`, `..\..\core\logic\alone.*`), on keyboard and mouse, its verbs (`ap`, `goals`, `owners`, `mode`) on the subtitles' channel: `subtitles = 1, controller = 0, autopilot = 1`. Off, none of its hooks is in and nothing offers it. `[Autopilot]` stays in `FLController.ini`; `autopilot_cancel`, `autopilot_key`, `maneuver_button`, `ap_hints` and the flight rows it reads are in the controller's registry, and in core's table with this module without it (`..\..\core\ui\shared_rows.h`). The maneuver watchdog and the server's rule are core's (`..\..\core\game\maneuver_watchdog.*`, `mprules.*`). Multiplayer without the controller: `..\..\tests\game\mp_modules.ps1`. Tests: `..\..\tests\game\autopilot_modules.ps1`.
