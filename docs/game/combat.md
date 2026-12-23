# Combat: targets, weapons, munitions, consumables, damage

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *The game's own "in combat": the music's state*
- *Hostile, neutral, friendly: one band*
- *Targets, contacts, docking*: Control exclusion · Target cycling walks the HUD contact list · Selecting a target natively, filter-independent; what a selection sets · Objects of the system · Docking · Docking camera · Content.dll is unloaded and reloaded by the game
- *Weapons, munitions, countermeasures*: Who hit the player, from the game itself · A missile's own velocity · The scanner's range · Own guns / launchers · A refire timer going back is a try, not a shot · Option 0x17 flips the Y of mouse-flight steering · Munition flight · Munitions · Statics' guns · Missiles in flight · Countermeasures · Missile launch speed · Engine kill · Prices · Turret reach · Gun rounds and shield damage · Per enemy (Rounds at the player, hit or not) · A round's munition id · The tables behind it cost 13-24 ms to read · Hit effects · From a ship's own entries to its effects' .ale files
- *Combat targets*: What there is · Numbers worth knowing [gen] · Nomads and static targets · Nomad fighter guns · Generators · The 2020 playthrough at generators · Own torpedoes
- *Defensive consumables*: Mechanics · A battery ends the reboot at once · The autopilot sets the count itself · A use_item press can use nothing · Loot refused at the limit
- *Hull damage: how it looks*: Per hit: surface_hit_effects [data] · Hull condition: damage fuses [data] + [game] · Hull critical: the Neural Net's own warning [data] + code · The target view: what is hurt, what is mounted · Code

## The game's own "in combat": the music's state
*Read in the code; measured in game 18 Nov 2026, HDE 0.7.1.*
The client has one battle / danger state: the music's state machine at the end of the star system's update (0x554EB0,
its tail 0x5550A0-0x555231; called from WorldUpdate 0x54B000; Freelancer-Decomp `src\freelancer\Client\star_sys.cpp`
:102-109 and :1020-1090). No FLvibed code on main reads it (the reticle prototype of GitHub 86, lane halo, did).
| Address | Meaning |
|---|---|
| 0x679958 | int, the state: 0 space, 1 danger, 2 battle, 3 a scripted track (pub::Audio::SetMusic), 4 silence |
| 0x679968 | u8, the battle hit flag: set by 0x553250 (a hit between the player and an object hostile to him, either way) and 0x5532D0 (the player's target is hostile), cleared by the update at 0x5550B4. Never seen set from the UI pass (0 of about 2000 frames in a fight): the update has taken it |
| 0x679970 | u8, danger: something on the player's scanner is hostile (0x555240, attitude <= -0.6), asked every 2.0 s (0x5D55B4) |
| 0x679960 / 0x679964 | the hold after a change of state: every change is kept MUSIC_CROSS_FADE_DELAY (Common.dll `?MUSIC_CROSS_FADE_DELAY@@3MA`; constants.ini 10 in HDE 0.7.1 and vanilla 1.1); hits during a hold are dropped unless the state is already battle (they restart it) |
Measured (lane halo, the prototype's round 2): three hostile fighters spawned 1500 m off: danger after
1.1 s, the first shield hit at 7.1 s, battle only at 11.1 s (the danger state's own hold), battle ended 9.1 s after they
were despawned (9 to 11 s over later runs). So the state comes about 4 s after the first hit: too late as a fight's
start on its own. A scripted track (state 3) hides battle and danger; the danger flag is still asked. The server's side
has its own flag (content.dll `FContentPlayerShip::bInCombat`, a hostile within 2500 m: `docs\game\spawning.md` G2),
single player only.

## Hostile, neutral, friendly: one band
*Read in the code 9 Dec 2026 (the disassembly and Freelancer-Decomp). Seen in a held world the same day, by each ship's
target (god mode on, shots not watched): seven fighters at -0.58, white brackets, did not have the player as
target, read with another foe near and again 15 s after it was gone; a fighter at -0.65, red brackets, had him at the first reading.*
An object's attitude towards the player <= -0.6 is hostile, >= 0.6 friendly, between them neutral. Our one answer: `core\game\attitude.h`.
| Who asks | Where |
|---|---|
| the HUD's colours (contact list, markers, target) | Freelancer.exe HudReputationColor 0x45A4E0 |
| the client's other tests (cursor, scanner danger, aim point, object info) | AttitudeBand 0x45A490, answers -1 / 0 / 1 |
| the enemy keys | Common.dll `CShip::next_enemy`, `previous_enemy`; the closest-enemy key through `CShip::is_enemy` (client_gameobj.cpp, PickNextTarget) |
| an NPC's choice of whom to fight, its turrets | Common.dll FindClosestHostileTarget, ScanAutoTurretTargets, GetHostilePowerRatio (common_targetmanager.cpp) |
| a dock's refusal | `flight.md` # Docking and locks |

## Targets, contacts, docking
*Verified in game 17 Oct 2026.*
- **Control exclusion** (22 Oct 2026; Common.dll `CEqObj::set_control_exclusion` 0x4C2E0 writes `CEqObj+0x190`,
  `is_control_excluded` 0x4C2F0 tests a mask - verified in the HDE 0.7.1 Common.dll; `space::PlayerControlExclusion`,
  event `control-exclusion a -> b`). The game's sequences lock the player out by it: **any** dock maneuver's start sets 4
  (space state 0x54B4A6, with the letterbox and the docking camera when the port type has 0x120 = docking ring |
  station), a launch 6, a jump and a landing 7, a trade lane 3. Its end clears it: a launch's end, a jump's state 5 -> 0
  (0x54384B), a lane's end, leaving space (DestroySpaceState 0x54AF86). With the trigger held no round of the player's leaves before that end
  (bench world, 20 Dec 2026): not while a cut lane ride loses its speed (held 3, about 1 s), not in a gate's arrival (held 7). In space the letterbox and the player's steering
  follow bit 4 (0x51D0B4: excluded -> letterbox in, cursor off; not -> out). **Airlocks** (solar type AIRLOCK_GATE, bit
  0x400; dock point type 8: the Dyson sphere door, the Nomad lair and core) switch the system without any of those
  sequences (SystemSwitchOut 0x53D63E: only gate types 0x40 / 0x800 jump out; else straight to the switch, then
  `CShip::airlock_in` = full throttle + beam): a Dock maneuver into one leaves exclusion 4 for good - letterbox, no
  steering, the ship flying straight (M13 measured 0 -> 4 at the airlock dock, 4 to the mission's end; M12's lair the
  same). The player flies into the opening door instead (2020 footage M13 19:41-19:43, M12 5:12 / 5:52: HUD up, no
  docking camera): crossing the docking sphere (`docking_sphere = airlock, HpDockMountA, 233`) under the mission's dock
  grant switches the system. Sources: Freelancer-Decomp (space_state.cpp, space_camera_game.cpp, client_gameobj.cpp,
  client_iclient_space.cpp, common_cship.cpp), FLHookSDK Enums.hpp (ObjectType, DockType Airlock = 8).
- **Target cycling walks the HUD contact list** under its current filter (`ImportantFilterButton`, `ShipsFilterButton`,
  `SolarFilterButton`, `LootFilterButton`, `AllFilterButton`): USER_NEXT/PREV_TARGET (0x1D/0x1E) are handled at
  0x4D3E87.. on the contact list control (rows: std::list at control +0xB0, row +0x10 object id), which selects a row
  with 0x4CFFA0 `thiscall(index)`. With the Important filter and nothing important around, the list is empty and the
  commands are not handled (`no target`). Never rely on the filter the player picked.
  Its order: nearest first by the surface distance, sorted at each rebuild, nobody moved up; the formation list unsorted (`docs\game\ui.md`).
- **Selecting a target natively, filter-independent; what a selection sets** (the sets: `gq.js`, 12 Dec 2026, not
  run): 0x54BCB0 `bool cdecl(action*)` (camera vt[0x70]/vt[0x74], then the ship's vt[0x1CC] = 0x544D70)
  takes a 0x28-byte action {+0 0x1C USER_SET_TARGET, +0x10 object id, +0x14 SUBOBJ_ID_NONE, byte +0x26 = 1}: sent by the
  contact list's rows (so NEXT / PREV_TARGET), a click in space (0x4ED910) and `space::SetTarget`; type-4 rows (0x4C46A0,
  0x672978) and type-3 (0x672950) are other sources. It and NEXT / PREV / CLOSEST_ENEMY (0x4E2970 -> 0x544B90) set the
  ship's target (vt+0x48) and every gun's (0x5351D0 -> `CEGun::SetTarget`; launchers too, class bit `[assumed]`);
  CLEAR_TARGET (0x23) the ship's only. A gun whose target changed costs a server call (single player too); unchanged,
  none. Readers: the lead point (fl.cpp:230), the target card, the battle
  music (0x5532D0), `aim::Current` (aim.cpp:18-41); a guided round's target comes from the server (0x53D080, 0x53EED0).
- **Objects of the system** (client side, filter-independent): Common.dll `CObject::FindFirst(Class)` / `FindNext()`
  (classes CSolar 0x303, CShip 0x503; CObject +0x50 system id), `CSimple::get_id` / `get_type` (archetype type bits:
  planet 2, docking ring 0x20, jump gate 0x40, trade lane 0x80, station 0x100, ...), `CEqObj::get_name` (string id:
  "Fort Bush"; NPC ships give a pilot-name format string), `is_dock` (dockable: bases, docking rings; not lane rings),
  `get_dock_target` (the base it leads to), `is_targetable`; position server.dll `pub::SpaceObj::GetLocation(id, Vector&,
  Matrix&)` (its result code is not 0 on success: check the vector). The player ship id at 0x673378 outlives the ship
  after a death: check GetPlayerIObj 0x54BAF0. Solar ids are fixed (Fort Bush 2661040712, Baltimore Shipyard
  3197945416, Manhattan Docking Ring 2755957258), the player ship id changes with each load.
- **Docking:** USER_MANEUVER_DOCK (0x79) on the current target is a **toggle**: a second press cancels a running dock;
  a press without a target is handled and arms nothing visible. "Handled" does not mean the request went out: the
  base answers over comms (`pub::SpaceObj::SendComm` from the base to the player ship: "Your request to dock is
  granted. Proceed to dock 1."). Then (user, 17 Oct 2026) the docking queue clears, the dock autopilot flies to the
  docking animation start point (mode space, ~80 m/s, cruise is ignored: Fort Bush from 2 km 24 s), then the docking
  cutscene runs on the **docking camera 0x679634** (IsPlayerInCutscene set; Fort Bush ~15 s) and the player is docked.
  USER_CANCEL during the docking cutscene skips it (docked 0.3 s later, room ready 0.7 s later, no pause menu).
  Planets land through their docking ring the same way (Manhattan: 8.6 s from the launch position, skipped). Neither
  the client's (`CEqObj::get_dock_target` of the player ship) nor the server's (`pub::SpaceObj::GetDockingTarget`)
  dock target changes on a request. The key is refused (not handled) while the ship is still leaving a dock after a
  launch. The base just left can be docked again at once (2.5 s).
  A bay's request granted **off its axis** costs the game's own approach to p2 [M 31 Oct 2026, M13 Battleship Osiris, a
  ship with 6 dock points, sets mm9 / ab4 / ab7]: requested ~300 m beside p2 at 70 m/s -> the docking scene 10 s later;
  requested at rest 460-622 m from p2 -> ~15-20 s; requested 12 m from p2 at 65 m/s on the axis -> the port assigned
  0.5 s later (autopilot `bay_request_lined`). Approaches from the side (way-in 94-108 deg to the bay's axis) are common
  at the Osiris, which moves.
- **Docking geometry and where the cutscene starts (research 18 Oct 2026, user idea: the player's fast dock).**
  Common.dll `IObjInspect::get_dock_hardpoints(int index, TERMINAL_TYPE*, Transform* mount, Transform* p1, Transform*
  p2, float* radius)` (virtual, by name: core\fldll.h; Transform = 3x3 rotation then position; debug `dockpoints` on
  the current target) gives every bay: a straight approach line p2 (outermost) -> p1 -> mount. Data: solararch.ini
  `docking_sphere = <type>, HpDockMount*, <radius>, <script>`. Fort Bush: 6 bays, 3 of type 1 (player berths, radius
  10, p2 ~265 m out) and 3 of type 4 (larger); Baltimore Shipyard type 1 x2 (4.5 m), type 4 x3, type 5; Manhattan's
  docking ring type 6 (40 m; p2 112 m out). Trade lane rings answer -4 (no dock hardpoints). Gates not read yet.
  IBehaviorManager::get_docking_port(IObjRW*&, int&) (debug `ai dockport`) holds the assigned bay.
  **Normal dock at Fort Bush from 2 km (SaveC702):** op 7 for 24.6 s at ~80 m/s, no port held during the approach;
  bay 2 (the one facing the ship) appears at **p2** and the docking cutscene starts 0.1 s later - 11 m from p2, 272 m
  from the mount. So the animation starts at the bay's outer approach point p2.
  **The dock maneuver's cruise (measured 17 Nov 2026, `tests\game\lane_rings.ps1`, GitHub 96):** from 2.7 km (Li01 ring) and
  3.4 km (New York -> Colorado gate) it engages cruise (300 m/s after the 5 s charge) and **leaves it ~915 m before its
  point** (910 m before the ring's lane start, 921 m before the gate's p2), the rest at ~80 m/s (~11 s); from 1.4 km
  it never engaged cruise. In the code its goto ends at 1000 m (0x063EBDB4, read at 0x062C3DAD) and cruise goes off there;
  HUD 2's ETA uses the measured 915 m (`hudinfo.cpp` kDockCruiseOff). **Leaving it** (run 3, `FLvibed-lane-issue96\scratch\nets_20261117_013309.log.full`,
  position deltas at ~15 Hz) the speed falls from 300 to ~20 m/s in ~0.7 s over ~85 m (ring: 300 -> 25 m/s, 98 m in
  0.8 s; gate: 300 -> 17 m/s, 76 m in 0.67 s), then climbs back to the engine's 80 m/s in ~0.6-0.8 s - not the engine's
  drag law from 300 m/s, which coasts and was ~1.3 s short (`flight.cpp` TimeToReach). **At a lane ring** the lane takes
  the ship at the engine's speed: 74-80 m/s at the lane's start from both sides, no stop. **Turning** (same run, the
  dock begun at 78 m/s flying away from the ring, 1.4 km): the way swings ~154 deg in ~3.1 s at the speed held, ~0.87
  rad/s = 0.52 of the Starflier's full-input turn rate (`hudinfo.cpp` kManeuverTurnShare; one ship, one turn).
  **When it engages (probe 17 Nov 2026, `tests\game\dock_cruise_probe.ps1`,
  SaveC703):** at the dock's start (cruise read engaged 0.02-0.05 s after the op), by the distance to the
  target's **centre**, not to p2: the New York -> Colorado gate 2,100 m no / 2,400 m yes (p2 1,404 / 1,703 m), Fort Bush
  2,200 m no / 2,600 m yes (p2 1,909 / 2,308 m): the threshold lies between 2,200 and 2,400 m (HUD 2 uses 2,300 m,
  kDockCruiseEngage); in the code a goto cruises from 1750 m of clearance, the sizes taken off (0x062FDB80).
  **A base's docking sequence (measured 17 Nov 2026, audit 153_ run 2, Fort Bush bay 2: mount 6221 / p1 6294 / p2 6486
  on x):** the ship slows from ~80 to ~17.7 m/s about 60 m before p2 (no stop), flies p2 -> p1 -> mount (265 m) at
  that speed and the base comes as it reaches the mount: 18.2 s from the slowing (329 m of path / 17.7 = 18.6 s). In the
  code the cap is 18 m/s (0x063EBDB8, set at 0x062C4270; HUD 2: hudinfo.cpp kBaySpeed).
  **Shortcut test:** the game's goto to 30 m outside bay 2's p2 took 20.3 s (cruise charge, slow arrival) and stopped
  161 m short (the HUD drops a waypoint within ~150 m); from there the request reached the cutscene in 4.1 s - total
  24.4 s, no gain. The gain needs a player-style approach (full throttle / afterburner, braking late, the request just
  before p2). Open: how the game picks the bay (nearest free player-size berth to the ship?), the grant's latency,
  whether a request while still moving fast keeps the speed, rings / gates / holes, occupied bays (queue).
  **Fast dock results (autopilot fast_dock, 18 Oct 2026, Fort Bush from SaveC702):** only the position at the request
  matters (user): requested early, the game's dock takes the ship and slows it (full afterburner, request 120 m before
  p2: 4.2 s to the cutscene; 80 m 3.2 s; 40 m 0.8 s; 10 m / at p2 0.3-0.4 s; 20 m past p2 2.7 s - it turns back). Best:
  full speed, request 0-10 m before p2, no braking: 10.3 s total vs the game's dock 24.6 s (Baltimore Shipyard 17.7 vs
  24.8). The game assigned the bay whose p2 is nearest every time so far. New York - Colorado gate: one bay, type 7,
  radius 225, p2 ~460 m before the mount.
- **The dock maneuver's path** (decompiled, Freelancer-Decomp `src\Common\common_dockbehavior.cpp`, 17 Nov 2026; read
  live as `hud2 state` dockpath, `ai::DockPath`). The player's dock is the behaviour manager's DockBehavior (manager
  +0xC0 = 7, +0x190 the behaviour: get_docking_port reads both); its state +0x320, flags +0x32C (0x80 a lane ring:
  get_lane_start fills the dock point +0x3CC and the way +0x38C; 0x40 a bay: get_dock_hardpoints), the intercept point
  +0x39C. States: **1** a goto (Goto behaviour, op range 1000 m) toward the dock point, in cruise; leaving 1 drops
  cruise (EnterState 909) - measured, the drop from 300 m/s begins ~950 m before a lane's start (audit 153_ run 4);
  **2** a move (range 64 m) to the intercept point = dock point - 136 m along the way + 2/3 of the target's size along
  its x axis (to the ship's side) + rand(-128..128) m along its y axis, chosen entering 2 (cpp 975-1074); **3 / 4** the
  dock request and its wait; **6** the line onto the dock point; **8** a Catmull-Rom spline from the ship (P1) into the
  dock point (P2), its ends' tangents from the ship's nose (0.5 x span) and the way (2.5 x span), rebuilt while the
  face angle is >= pi/16 (cpp 1576, 1872-1960); **9** the move into the dock point, then go_tradelane for a lane (no
  stop). Run 4 (a ring from 2.7 km): the ship came within ~15 m of dock point - 136 m x way, then curved into the
  start; the last 861 m straight were 966 m of path. HUD 2's ring ETA sums this path (hudinfo.cpp LanePathLeft).
  The spline is the ICRSplineSegment at DockBehavior **+0x348** (P0..P3, Common.dll calculate_spline_vector a plain
  Catmull-Rom; P0 = P1 + the ship's rotation column 2 (its back axis) x 0.5 span): read from state 8 as `ai::DockPath`
  `sp`, P2 within 5 m of the dock point (flight.cpp DockSpline / SplineLeft). Measured 17 Nov 2026 (audit 153_ tune run,
  `FLvibed-lane-issue96\scratch\nets_20261117_023109.log.full`): the ring dock from 2.7 km read along it within 0.41 s /
  0.56 s (the straight line from the request on read 1.15 s short). Leaving cruise in the dock maneuver, the coast on
  the drag law from 150-240 m/s read ~0.5 s short: HUD 2 flies the rest of the measured fall (flight.cpp TimeToReach).
  **Every dock kind** (decomp read + measured 17 Nov 2026, `tests\game\dock_sites.ps1`, debug `ai dock`, audit 153_ RETHINK): the flags
  +0x32C are the target's object type. State 1's goto (range 1000) flies to the dock point for 0xC0 (lane, gate) but to the OBJECT
  otherwise, ending by the box clearance (common_aiintercept.cpp GetInterceptClearanceOfIface): Fort Bush 1,272 m, Baltimore 945 m
  from p2; cruise drops there. Grant ~0.2 s after. Speed cap +0x46C: 10 m/s in state 6 for 0xC0, 18 m/s in 6 / 7 / 9 for bays
  (kBaySpeed); a jump hole (0x800) goes 6 -> 9 at once and its jump starts at the grant ~950 m out (the hole's jump ran 20.6 s).
  A berth's points from the grant on: intercept / dest / saved = the bay's p2 / p1 / mount. Leaving the goto in cruise the
  speed falls 300 -> ~44 m/s in ~0.4 s and climbs back to the engine's 80 (the exit dip, as at a gate; Fort Bush 5 km) - the
  engine can still read cruise engaged at state 3's first read. A **planet's docking ring (0x20)** is a berth, not a dock at
  the grant: 1 -> 3 / 4 -> 2 -> 6 -> 9, no 7 (UpdateApproachTail case 6 enters 9 with CombatFlag344 set; EnterState 9 then
  Mode 0 to the mount, no cap); the landing scene starts entering 9 (cine within 0.06 s), docked 4.5-4.6 s later; state 6
  (range 10, cap 18) took 2.72-2.83 s from 54-55 m (Pittsburgh from 5 / 8 km, ring type 6, I-D 77 m, D-S 35 m, radius 40).
  **Offline replay facts (17 Nov 2026, the recorded legs `tests\unit\fixtures\eta\*.tsv`, audit 153_ "STATE tune offline"):**
  a fresh dock to a **lane ring** reads no dock state through state 1 in 4 of 6 legs (ringmid 1.8 / 5 km, ringnear 1.8 km,
  lane_rings a; `ai::DockPath` false until state 2 or 6, the goto flying to the ring all the same: Op.Destination =
  DestPoint3cc is set). The two legs that read state 1 followed a dock to the same ring (likely the previous dock's points).
  Which check fails (the way +0x38C unset before EnterState 2?) is not read yet. **The stale `saved` (28 Nov 2026,
  dock_sites ringmid 1.8 / 5 km and lane_rings a's record):** a lane ring's +0x3FC holds what the behaviour held (NaN,
  7.6e9) through states 1-3 and is set entering 3 / 4 (UpdateApproachTail case 3: SavedPosition3fc = DestPoint3cc for the
  0x80 type); the old judgement refused every read then, and the countdown guessed a fresh goto through the far side's
  12 s move (6.7 s short). `ai::JudgeDockPath` (core\game\dockpath.cpp) now leaves a 0xC0 path's saved out.
  **State 6 of a lane ring (0xC0):** the face toward the dock point (pi/8, cap 10 m/s) held 2.09 / 1.65 s at ringmid from
  a nose 109 / 111 deg off (17 Nov 2026; 1.56 / 1.58 s on 28 Nov): the speed falls 80 -> 10 m/s in ~0.35 s with the nose
  barely moving, then it turns at 57-74 deg/s; state 8 starts with the nose 9-14 deg off. The move of state 2 on the far
  side ended where the ship passed the dock point's plane (`Along` 4.7 / -5.5 m), 133-143 m from the intercept.
  **A queue:** hole_5000 (28 Nov 2026) sat 9.0 s in state 4 (the request sent; 0.06-0.26 s when granted at once) before
  6 -> 9 and the jump; lane_rings e (Colorado -> New York gate, the retry of nets_20261128_030830) held still 13 s in its
  approach (the dock state not logged then: consistent with a queue, not seen as one). A lane ring's dock points lie on its
  local y axis (+252 / -254.5 m, the way -z / +z), a gate's at local z -609.5 (the way +z); the side taken is not the
  nearer one (ringmid: the ship on the far side, the game flew round). The dock's goto engaged **no cruise for ~713 m**
  to Pittsburgh's ring box (engaged 0 throughout; Li01 rings at ~900 m and Fort Bush at ~1,020 m engage it).
  **No planned detour:** the move of state 2 steers round a station's body by the AI's reactive obstacle avoidance
  (ObstacleAvoidance at PathfindManager +0x268, its tick common_obstacleavoidance.cpp 155: Active +0x2D4, the contact
  +0x2F0, AvoidDirection +0x2F4, AvoidPoint +0x300 while active); no path is planned ahead (Newark: 170-220 m off the line).
  **A jump hole's jump (28 Nov 2026, 14 legs of 7 dock_sites runs, `scratch\docksites_*.csv`):** the sequence starts at
  the grant 870-950 m out; the ship flies on at the engine's top speed (79.5 m/s fitted, the Starflier's 80) until
  ~150 m from the hole's centre (time = (d - 150) / 79.5 within 0.2 s), where the dock state reads 0 and the tunnel
  starts; the system changes 7.2-7.5 s later (once 8.2), the jump-in ends 3.8-4.05 s after that: 20.3-21.8 s from the
  first jump read, against the gates' 14.65-14.9 (`arrival.cpp` HoleFlight / JumpLeft). **A berth's points before the
  grant** (states 3 / 4) hold the last dock's or near-origin values (Newark 4 m from the origin), not the bay's.
  **The test clock:** under `fixeddt 60` a frame rate under 60 slows the game against the wall (Newark 1.8 km 0.57-0.71x
  near the station: its end 48.5 s by the wall, 40.8 s by the game); dock_sites and the replay judge on the game clock.
- **Flight model (core\game\flight.*, debug `perf`; game data, verified against real flight 18 Oct 2026):** Common.dll
  `CShip::collect_force_components(throttle, ThrustEquipType 1 normal / 2 thruster / 4 cruise, F&, drag&)` and
  `PhySys::GetMass`: m dv/dt = F - d v, top speed F / d exactly (Starflier: engine 48000 / 600 = 80 m/s, + afterburner
  120000 = 200, full reverse -9600 = -16; mass 100, tau = m / d = 0.17 s; or_elite mass 150). Measured: afterburner
  alone from rest (throttle 0: 72000 -> top 120) 111.8 at 0.42 s, model 110; full reverse from 120 m/s 63 / 29 / 6.5 at
  0.11 / 0.20 / 0.31 s, model 54 / 25 / 5 (one frame later). **Cruise does not follow the force law:** CEEngine
  GetCruiseChargeTime 5 s at the engine's top speed (IsCruiseEngaged true from the request), then linear 60 m/s^2 =
  EngineEquipConsts CRUISING_SPEED / CRUISE_ACCEL_TIME (300 / 5) to CRUISING_SPEED 300; leaving it: the force law again
  (280 -> 182 at 0.11 s, model 183). Straight runs from rest (flight::PlanRun, simulated with these laws): afterburner
  wins below ~2.5 km on the Starflier, cruise beyond (2 km 11.4 vs 12.7 s; 5 km 26.4 vs 22.7). The fast dock's
  predictions matched its runs within 0.1 s while lined up from the start; ~1 s short with a turn at the staging point
  (turns are not modelled yet). CShip::get_time_to_accelerate / get_distance_travelled take the throttle first.
- **Docking camera** (decompiled 6 Nov 2026, HDE 0.7.1; not seen in game unless marked). The 0x120 test (0x54B394 in
  0x54B230) is on the **dock object's** own type bits (the object of `get_docking_port`, its type through vt[0x88]), not
  the bay type; no object = no camera. With it, the camera still needs the hardpoint `HPDockCam` + 'A' + the bay index on
  that object (0x543F00, `sprintf "%s%c"`), else none: a mod's station without it has no scene. Exclusion 4 follows
  either way (0x54B48B). The client's land callback 0x543B40 looks up `HPDockCamA` when the camera is not on yet and ends
  with 0x54BBD0(3.0), the 3 s fade (the camera's +0xF8 / +0xFC / +0x100, counted down in 0x51EAE0). Game data
  (`docs\data\kb\solars.tsv`, solararch.ini): 224 solars have `base` and `dock_with`, all of archetype type STATION
  (battleships, liners, depots, outposts, mining bases too), 26 rings have `dock_with` only, 27 planets `base` only
  (their ring docks), and one more `base` without `dock_with`: Nomad_city (dyson_city, type SATELLITE). So every dock into a
  base passes 0x120 and carries a dock target; the inverse (gates, holes, airlocks answer 0) is not read.
  **USER_CANCEL there:** the camera refuses it (vt[0x70] / vt[0x74] = 0x53E180, return 0), so ObjectAction 0x54BCB0 hands
  it to the controller's vt[0x1CC]; **that handler is not resolved**, so whether the skip tells the server or finishes
  locally is unknown. Seen in game 6 Nov 2026: single player ends the scene at rings and stations alike (0.4 s to docked);
  on a local server two taps at a ring changed nothing (1.14 s, the scene's own length; `docs\game\flight.md`). **The lock:** Common.dll's dock op state setter
  0x62C3D10 calls `lock_maneuvers(true)` in state 9 unless the target has 0xC0 or 0x800; the op reaches 9 by 3 -> 6 ->
  (7) -> 9, or goes 3 -> 4 (waits on the bay's path animation, not followed past 4) by byte +0x334 (0x62C4900, source
  not traced). In game rings lock before the camera, stations nearly never (`docs\game\flight.md`).
- The planet launch's short cutscene after the launch sequence also uses the docking camera; a USER_CANCEL there did
  not open the pause menu (M01 launch).
- **Content.dll is unloaded and reloaded by the game** (seen when loading a game from the death dialog): IAT patches
  in it are lost and must be re-applied (FLController `events::Update` re-checks the import slot every second).

## Weapons, munitions, countermeasures
*Verified in game 17 Oct 2026 unless marked; code core\game\space.cpp.*
- **Who hit the player, from the game itself** (21 Nov 2026: Freelancer-Decomp 70a0981 read, the exe checked with
  gq.js, then in game). A round's hit is a client collision event (FUN_0052fc20, `client_objdb.cpp:800-870`): the round's slot
  101 (FClientBeamGameobj 0x53F690; a colliding missile's FClientMunitionGameobj 0x53ED80) calls the hit object's slot 105
  (+0x1A4) with (contact, sub-object, **the round's own game object**), then zeroes the round's velocity and reports the hit to
  the server with the munition, **its owner** (CProjectile +0xE4), the object and sub-object hit (`client_gameobj.cpp:4590-4721`).
  The client ship's slot 105 is 0x545ED0 (vtable 0x5DFD6C: the dword at 0x5DFF10, the one .rdata slot holding it), which for the
  player's ship feeds the damage indicator 0x4D6CD0 -> 0x4D6F10 (exe::DmgIndSource) along the munition's velocity; a blast feeds
  it from Action_Explode::Create 0x5361E0 (the exploding object its 2nd argument; `client_explosion.cpp:93-155`). The game
  object's +0x10 is its CObject. FLvibed names that object around the two calls (exe::ShipMunitionHit, exe::ExplosionCreate;
  core\host\uihooks.cpp) and stamps each report with its owner. In game (SaveC706 vs 4 pirates fc_lr_pi_fighter_d1, 1920x1080
  and 1280x800, the no-shield save, the rh_gunboat; `research\experience\threat_sphere\s3_facts_20261121\`): of 703 reports,
  689 had an owner among the system's ships, 3 were bumps (contact points), 11 came after the attackers were despawned (rounds
  still in flight: their owner gone), 0 had no source. One report per round: a frame with several hits has several reports
  (9 of the 324 frames with a report in the 1080 fight, 322 of them with one lit on its attacker). Each of the five missiles that reached the player gave one report the next frame,
  its launcher the owner. **TrackRounds' "vanished at its predicted time" against these reports**: 331 vs 333, 162 vs 171, 47
  vs 43, 138 vs 153 (the prediction loses rounds that hit before it tracks them and counts a few that vanished otherwise), so
  pairing by prediction would light wrong or no ships.
- **A missile's own velocity**: CObject::get_velocity (Common.dll `?get_velocity@CObject@@UBE?AVVector@@XZ`, not overridden by
  CGuided, called by its slot in `??_7CGuided@@6B@`) answers for every guided object homing on the player (21 Nov 2026, the
  same session: 3,404 missile frames, no fallback taken; space::Missile velOk / vel).
- **The scanner's range**: CEScanner::GetRadarRange (`?GetRadarRange@CEScanner@@QBEMXZ`, after `?cast@CEScanner@@SAPAV1@PAVCEquip@@@Z`
  on CEquipManager::FindFirst(Scanner 1 << 19)) read 2500 on SaveC706's ship, the gunboat and the no-shield save, whose scanner
  ge_s_scanner_01 has misc_equip.ini `range = 2500` (ai::ScannerRange).
- **Own guns / launchers:** `CEquipManager` at CEqObj +0xE4; Common.dll `??0CEquipTraverser@@QAE@H@Z` (thiscall,
  EquipmentClass; Gun = 1 << 7 also covers missile launchers, CM = 1 << 6, Mine = 1 << 5 - `space::PlayerMines` counts
  the mine droppers' ammo as the countermeasures are counted, verified on Save1148: HpMine01 ammo 23) + `?Traverse@CEquipManager@@QAEPAVCEquip@@AAVCEquip
  Traverser@@@Z` walk them in the ship's weapon order. CEquip archetype +0xC, isActive +0x10; CELauncher projectile
  archetype +0x4C, refireDelayElapsed +0x50 (seconds since its last shot, live); Archetype::Launcher power_usage
  +0x8C, refire_delay +0x90, muzzle_velocity +0x94 (match weapon_equip.ini for li_gun01_mark01: 5.09 / 0.12 / 750).
  `USER_FIRE_WEAPON<n>` fires one weapon alone - **not** in the traverser's order (corrected 18 Oct 2026: on the M02
  ship the traverser lists the Javelin first, the game fires it on slot 2): slot n is entry n-1 of the HUD status
  window's list. "HUD_Status" control (FlControl name +0x18; the named control is the object's sub-object at +0x38,
  vtable 0x5D8504; constructor 0x4DA170 registers the commands); its command handler 0x4DBA50 switches on cmd - 0x3A
  (byte table 0x4DC994, jump table 0x4DC8A4; USER_FIRE_WEAPON1 0xA1 -> 0x4DBEC2) and fires entry n-1 of the vector
  at object +0x590 / +0x594 = control +0x558 / +0x55C: 36-byte entries, u16 sub-object id first (M02 ship: 39 gun
  HpWeapon01, 38 Javelin HpWeapon02, 42 gun HpWeapon03, 43 other equipment). Hardpoint name order matched it there.
  CExternalEquip mountedHardpoint (char*) +0x20. **USER_FIRE_WEAPONS (fire all) fires the missile launcher too** (a
  launcher in the active group: 3 s held launched a Javelin, 18 Oct 2026) - the autopilot names its guns (`flight.md`).
- **The three launch commands (HUD_Status, 0x4DD4E0(kind); decompiled + the results verified in game with the virtual
  pad, 4 Nov 2026):** USER_LAUNCH_MISSILES (0xBC) kind 0, USER_LAUNCH_TORPEDOS (0xC0) kind 1,
  USER_LAUNCH_CRUISE_DISRUPTORS (0xC1) kind 2. Each walks the guns whose munition has a seeker: a munition with
  cruise_disruptor set is kind 2 wherever it sits; else a gun on a hardpoint the ship arch lists under hp_type 10, 0x23 or
  0x24 is kind 1 (HDE lists HpTorpedo01 under hp_torpedo_special_1 / _2), every other is kind 0. So the torpedo command
  passes over a disruptor on the torpedo hardpoint. HDE: torpedoes need hp_torpedo_special_1 (elite ships), disruptors
  fit _2 (fighters too); the disruptor's round is the Wasp Missile by name. **Nothing launches in cruise**: missiles and
  torpedoes alike, the commands reach the game and no round leaves (verified in game; the refusal's code not read).
- **A refire timer going back is a try, not a shot (21 Nov 2026):** Common.dll `CELauncher::Fire` calls `CanFire` and sets
  the refire timer (+0x50) back to 0 on every result but FireRefireDelay: also when the try fails for want of power or
  ammo, cloaked or in a trade lane (Freelancer-Decomp `src\Common\common_celauncher.cpp:235-241` Fire, `:306-331` CanFire;
  what a shot spends is `ConsumeFireResources` `:243-248`: DrawAmmoFromCargo + DrawPower per barrel). Seen in game
  (instance 14, SaveC706 bh_elite, FLvibed-lane-reticlefacts\scratch\facts_20261121_062702\run.log): at
  USER_LAUNCH_MISSILES the Slingshot launcher's timer went back (elapsed 0.716) with its 22 rounds unchanged, the Catapult
  beside it launched (17 -> 16). So a shot or launch is the timer going back AND what it spends gone (the reticle's facts,
  `core\game\screens\reticle_rules.h`). `GetAmmoCount` (`:275-293`) is the count of the first cargo whose archetype is the
  projectile, -1 when the projectile needs no ammo; mine and countermeasure droppers count theirs the same way; their
  projectile is no Munition but an `Archetype::Mine` / `Archetype::CounterMeasure` (exported vtables), and
  `space::Weapon.ammoArch` is its id all the same (space_weapons.cpp, `IsRoundArch`).
- **Option 0x17 (0x5792B0, exe::GameOption) flips the Y of mouse-flight steering** (0x4C7DCD, 0x4C7E76), so of the pad's
  steering, which goes through that code; the turret camera (0x51A7D0) and the cursor do not read it. Its menu entry is
  taken to be "Invert Mouse" (ids 1648). Decompiled, not verified in game.
- **Munition flight (live archetype, matches weapon_equip.ini, 18 Oct 2026):** Projectile lifeTime +0x70 (13.75);
  Munition motorId +0x8C, seeker +0x90, seekerRange +0x98 (1000), **seeker_fov_deg stored as its cosine** +0x9C
  (35 -> 0.819152: a half-angle), maxAngularVelocity +0xA0 (2.90333); Common.dll `?GetMotor@Archetype@@YAPBUMotorData
  @1@I@Z` (motor id) -> delay +8, accel +0xC (22), lifetime +0x10 (2.75). **Against a fleeing ship** (game data +
  ordnance::FlightTime, game-facts 31 Oct 2026; not measured in game): the HDE missile01_mark01-03 (identical flight data:
  muzzle 30.3, motor 22.04 m/s2 for 2.75 s, ammo lifetime 13.75 s) launched from a ship at ~290 m/s catches a target at
  270-300 m/s 150-250 m ahead in 2.1-4.1 s - inside its lifetime and 1 km seeker range.
- **Munitions:** Archetype::Munition hull_damage +0x80, energy +0x84, seeker +0x90 (0 none, 1 dumb, 2 seeker), hp_type +0xA8
  (a torpedo's), cruise_disruptor +0xAC (byte); Mine seek_dist +0x88; Archetype::Root explosionArchId +0x24 -> Common.dll
  `?GetExplosion@Archetype@@YAPAUExplosion@1@ABUID_String@@@Z` -> Explosion radius +0x4, hull_damage +0xC, energy +0x10
  (missiles carry their damage there). In game 10 Dec 2026: all 523 munitions and mines read as their files say.
- **A projectile's life left:** CProjectile +0xE8, seconds (these offsets: `core\game\world_objects.h:100`); it falls by the frame's time (held worlds, 10 Dec 2026: rounds
  exactly). Some rounds end at a hull with life left and no damage report (13 of 430 ends in SaveG004; why: not read).
- **Explosion damage (Server.dll, from decompiled code 29 Oct 2026, Ghidra; not verified in game):** who is hit -
  `FUN_06d0b260` calls `PhySys::FindSphereCollisions(system, explosion centre, Explosion radius, out, 60)` and hands
  every root object found (skipping the collision group the round struck) to its explosion-hit virtual (ServerGameObject
  slot 0x184; ships and solars `0x06ce9500`: the shield, hull, part and energy handlers at slots 0x204 / 0x1fc / 0x200 /
  0x208). How much - the vanilla falloff in thirds of the distance from the centre to the object's sphere
  (d^2 = |centre - sphere centre|^2 - sphere radius^2; full inside R/3, 2/3 inside 2R/3, 1/3 inside R, else none:
  `process_all_explosion_damage` 0x06ceeb80, the physical radius; `0x06ce9550` over `CEqObj::
  get_explosion_dmg_bounding_sphere`). **HD Edition 0.7.1 patches the latter's first band test** (Server.dll file offset
  0x960C `7A 0C` -> `7A 00`, HDE `FLDOCS\BinaryEdits.patch` line 135, ~M0tah: "explosions not dealing full damage to
  large ships and bases"): every object it is called for takes the explosion's full hull_damage x its
  explosion_resistance, whatever the distance. Measured beside it (M13 burst probe, modules\autopilot\docs\AUTOPILOT.md): our
  own torpedo cost us exactly its 2,424 at its impact on the Nomad battleship with its last live position 80-95 m from
  our centre - farther than its 25 m sphere should reach; the real explosion centre is not read yet (the HUD's
  explosion feed 0x5363F2 -> 0x4D6F00, "an explosion within its radius of the player, its centre", gives it).
- **Proximity fuse (detonation_dist; data + decompiled code 30 Oct 2026, Ghidra; not verified in game):** HDE 0.7.1
  `DATA\EQUIPMENT\weapon_equip.ini` [Munition] `detonation_dist`: missile01-03 (all marks) and the capital ships'
  missile turrets 4 m, torpedo01_mark01 / 02 6.25 m (explosion radius 25, hull_damage 2,424), cruise_disruptor01 12.5,
  nomad_cruise_disruptor01 6.25. `Archetype::Munition::read` (Common.dll 0x062f7090) stores it **squared** at
  Munition +0xA4 (FLHookSDK `Munition.hpp` field 41 = 0xA4; FLvibed `kMunitionDetonationSq`, `space::Weapon::
  detonationDist`). Its only runtime user found, Server.dll 0x06cf4310 (reached through a vtable slot at 0x06d666f8),
  builds `PhySys::PhantomParms` with the round's collision group, `PhySys::CreatePhantom(parms, sqrt(+0xA4))` and
  `PhySys::AttachPhantom(round, phantom)`: the fuse is a physics sphere of radius detonation_dist that travels with the
  round, tested against collision shapes - **not** a distance to the target's centre or radius (the arming path never
  reads the target). Which objects set it off (the contact callback and its collision-group filter) is not read yet;
  missiles and torpedoes carry no `owner_safe_time` (only mines, 4 s). So a round bursts once a hull comes within
  detonation_dist of it (FLvibed's model: `core\game\ordnance.h` RoundImpact stretches each ray segment by it). Open:
  the M13 muzzle bursts (pairs gone 0.01-0.18 s after launch 6-8 m from us, the hull 55 m away, `modules\controller\docs\
  AUTOPILOT.md`) are NOT explained by a 4 m sphere touching the hull - candidates: the phantom touching our own ship or
  the pair's other missile, or a hull part the rays miss; probe: log the objects within ~12 m of each round at its end,
  a single round vs a pair at 81-86 m, and decompile the phantom's contact consumer.
  **Seen in game 30 Oct 2026 (Q4 probe, `research\experience\legs\2026-10-30_0357_M13-q4s1p-1_i1`, 03:59:48):** two
  of our torpedoes (launched 2.48 s and 0.45 s before) ended together 21 / 15 m from us, 1,000 m short of the target, for
  4,547 damage - while we sped up 61 -> 80 m/s behind them. torpedo01_mark01 leaves at muzzle_velocity 16.7 m/s with a
  motor of 4.4444 m/s2 for 7.5 s (`docs\data\kb\guns.tsv`) and has hit_pts 2: a ship that accelerates after a launch
  keeps its own torpedo a few tens of metres ahead for seconds, and something set the pair off there (our guns' fire
  through it, the second torpedo, or the phantom touching our ship - not read). Rare: 23 of 2,284 own rounds in two
  days of M13 runs ended within 60 m of us and 300+ m from the target.
- **Statics' guns (Common.dll CEquipManager, verified in game 30 Oct 2026):** a CSolar carries guns in the same
  equipment manager as a CShip (CEqObj +`kEqObjEquipManager`): the CEGun traversal, `CanPointAt`, `GetTurretOrigin`,
  `GetMunitionRange` and the munition archetype's damage read the same for both (`space::GunsCovering`).
  M13's Nomad battleship `nomadcap` is such a static (an MsnSolar, M13 runbook step 2), not a CShip: anything that
  reads hostile SHIPS only (the contact list's `ship` flag, `ShipWeapons`) misses its 15 turrets (697 hull damage a
  round, refire 1 s); 1.4-4.2k of them read on us in one volley at 50-500 m (set q4s2), and single ticks of
  3.9-5.7k killed us (set q4s1).
- **Missiles in flight:** CObject class CGUIDED_OBJECT 0xA7 (FindFirst/FindNext like ships); CGuided::get_target
  (`?get_target@CGuided@@QBEPAUIObjRW@@XZ`, IObjRW vt[8] = get_id), CProjectile owner +0xE4, archetype CObject +0x88;
  position by pub::SpaceObj::GetLocation. Police missiles homing on the player read as seeker 2 (homing).
  **The target is a whole object** (Common.dll 0x062868c0 `CGuided::set_target(IObjRW*)` stores its Watchable at
  CGuided +0xF0 when the munition's seeker field +0x90 is set; no sub-object id is passed or kept - decompiled, 31 Oct
  2026, M13-MIMIC): a round cannot be aimed at a part of a ship or solar. Against M13's Nomad battleship (a single
  `.3db` mesh, no [CollisionGroup]) our rounds **burst at the first hull on their way** [M]: 5,299 logged hits ended a
  median 7 m from its hull (missile-outcome `closest`, measured to the real hull by ray for a solar), p95 63 m - so where
  a round bursts is chosen by where the launcher sits (the line its path takes), not by the aim. The seeker's per-frame
  aim point (centre vs nearest part) is not located.
- **Countermeasures** (DATA): [CounterMeasure] range 1000 m, diversion_pctg 70, lifetime 3 s; dropper refire 0.25 s.
  They divert homing munitions within their range by chance (data meaning; mines not verified). Cruise disruptors:
  seeker range 2.5-3 km, detonation 12.5 m, motor 0.9 s at 523 m/s2. (HDE ge_s_cm_03: range 1000 m, diversion 90 %.)
  The Nomads' `nomad_cruise_disruptor01` (session 11, DATA): seeker 2,700 m / 120 deg, muzzle 360 m/s + motor 1,152 m/s2
  for 0.625 s (~1,000 m/s after), lifetime 3.125 s, blast 25 m / 530 hull, gun refire 0.5 s - inside ~3 km no charging
  ship outruns it; in M12's Omicron Minor 13 of 38 runs had charge resets, ~5 s each (`docs\game\speedrun\dossier.md` M12).
  Mines `mine01_mark01` (DATA): seek_dist 400, top_speed 60, lifetime 10 s, owner_safe_time 4 s, blast 16 m / 326 hull.
- **Missile launch speed (measured 18 Oct 2026, Javelin, `missiles` positions):** the munition inherits the ship's
  velocity: v = v_ship + muzzle (30) + motor accel x t (22 m/s2 for 2.75 s), then constant (no drag): at rest 32 ->
  91 m/s; launched at 116 m/s 149 -> 207-212 m/s (116 + 30 + 60.6 = 206.6).
- **Engine kill (USER_MANEUVER_ENGINEKILL, measured 18 Oct 2026):** no drag while the engine is killed - the speed
  is held (120 m/s after the afterburner: 110-124 for ~8 s; 106 m/s from cruise: 104-108; **at full cruise speed it holds
  too: 300 -> 287 m/s over 6.8 s, HDE, the `big_coast_own` coast of M13-ab12-b_i1 05:02:39-46, measured 31 Oct 2026**);
  **and the engine back on after it does NOT resume cruise: within 0.5 s the speed falls to the throttle's ~90 m/s,
  cruise stays off - a new press (the ~8.5 s charge) is needed** (HDE, measured 31 Oct 2026: SaveS419, cruise to 300,
  USER_MANEUVER_ENGINEKILL 2 s - cruise=0 at once, ~300 m/s held -, the toggle again: 300 -> 96 m/s in 0.7 s, cruise=0;
  the same in vanilla per the maintainer, 31 Oct 2026: **while the engine is killed the velocity cannot be redirected** - the
  ship coasts on its velocity vector, turning the nose changes the aim, not the travel; a data-pass claim that vanilla
  keeps cruise through short "taps" was an OCR inference, withdrawn); engine back on at zero
  throttle: 0 within ~0.5 s. Cruise ends (cruise=False). **Engine kill and the cruise charge (measured 23 Oct 2026, M12
  ship after the Osiris launch, motion trace 0.5 s, the user's disrupted-cruise idea):** after the afterburner (160-200
  m/s), engine kill holds ~93-100 m/s; a cruise press then turns the engine back on - 89 -> 80 m/s within 0.5 s, the
  charge runs at the engine's 80 m/s (charging ~5 s, then the ramp to 300 m/s in ~3 s); an engine kill during a charge
  cancels the charge (engine state 0) and the ship coasts at ~100 m/s. The speed during a charge is the engine's,
  whatever came before (afterburner then plain charge alike: 200 -> 105 -> 80). The keyboard command USER_ENGINE_TOGGLE
  (same day) is no speed-holding kill here: after the afterburner the speed fell to the throttle's 40 m/s within 1 s; tapped
  0.3 s or 3 s into a charge it changed nothing (80 m/s, cruise speed ~8.5 s after the press as without it). Open: the afterburner held ~120 m/s by position sampling
  while `perf` gives a 200 m/s burner top (force 120000 / drag 600) - check with the flight recorder.
- **Prices:** Common.dll `?find_by_archetype@GoodList@@YAPBUGoodInfo@@I@Z` (cdecl, archetype id) -> GoodInfo, price
  float +88 (FLSDK Goods.hpp): the goods the game loaded (every goods file, mods, binary INIs). Javelin ammo
  missile01_mark01_ammo: 25 credits (vanilla weapon_good.ini), sold in 170 vanilla market entries.
- **Loot drops (HDE 0.7.1 Content.dll, disassembled 18 Oct 2026; matches adoxa's KnowledgeBase formula):**
  `[mLootProps] drop_properties = chance%, min_worth, worth_mult, min, max1, max2` loaded at 0x6F04CB0 (FLUF: content
  +0x64CB0) into 28-byte entries {id, chance x 0.01 (+4), min_worth +8, worth_mult +0xC, min +0x10, max1 +0x14,
  max2 +0x18} at the vector 0x6FD05F0; lookup by id 0x6F05060, defaults (default_equipment / default_commodity)
  0x6F05000 / 0x6F05030; the roll in 0x6F5D0F0..0x6F5D26B, per item the dying ship carries (`carried` = its count):
  `worth` = a float sum over a list (call 0x6F48070 per element; presumably the involved players' worth - not
  decoded) -> int; worth < min_worth: 0 drops; else n = worth_mult ? min((worth - min_worth) / worth_mult, carried)
  : carried (0 when worth = min_worth); n = min(n + min, max1); n = min(n, carried); p = chance x n;
  drops = floor(p) + (rand()/32768 < frac(p)); drops = min(drops, max2). Expected drops ~ min(p, max2). Javelin ammo
  `5, 5000, 500, 0, 40, 15`: 0.05 per 500 worth above 5000, up to 2 per kill (n 40) - capped by what the ship carries.

### Turret reach
*Verified in game 22 Oct 2026; space::GunsCovering, debug `cover <id> [dist..]`.*
- Common.dll `CEGun::CanPointAt(const Vector& point, float tolerance)` (0x6298860, thiscall): the direction from
  `GetTurretOrigin()` (Vector by hidden pointer) to the point in the turret frame (`ComputeTurretFrame`), its two joint
  angles against the joint limits (joints at +0x1FC / +0x218, -1 = none: the gun's axis only) widened by `tolerance`
  (rad). A first virtual call (+8) that returns true makes it false. `GetMunitionRange()` = the projectile's reach.
- Guns are found through the CEqObj equip manager (+0xE4, CEquipTraverser class bit 7) of a CShip **or a CSolar**
  (M13's `nomadcap` is a MISSION_SATELLITE solar `d_n_battleship`, 120000 hit points, 15 `nomad_turret01_mark01`).
- Measured on `nomadcap` (26 directions in its frame x 300 / 600 / 900 / 1200 m): no gun reaches 300 m out along its
  long axis (fore and aft) or 300 m up-aft; elsewhere 2-7 of the 15 at every distance - the blind spots are close in,
  as the user's 2020 M13 footage shows (parked inside the hull envelope, ~45 s kill at full hull).

### Turret arcs in the ship models
*From the game's data files, 18-19 Dec 2026 (HDE 0.7.1 `DATA\SHIPS\**\*.cmp`, read by a throw-away
script, a UTF walk as `tools\research\utf-list.ps1`); the sides and the turn's sign checked in a bench world, 19 Dec.*
- A turret hardpoint is a `Hardpoints\Revolute\HpTurret*` node of a ship's .cmp part: `Position` (3 floats), `Orientation`
  (9, by rows), `Axis` (3, the hinge in the hardpoint's frame: (0, 1, 0) on every one read), `Min` / `Max` (radians about
  that axis). The gun's own model adds a second, pitch joint (not read here: the barrel's up / down limits are unknown).
  `core\game\shipshape.cpp` reads `Position` and `Orientation` only.
- 286 turret hardpoints in all; 79 have Min -2pi / Max 2pi (720 deg: no limit); 137 of the 286 have 300 deg or more;
  arcs from 10 deg to 356 deg; 76 are not symmetric (Min != -Max).
- `cv_elite.cmp` `HpTurret01`: position (0.01, -2.28, 6.09) (under the tail: the guns `HpWeapon01/02` sit at z -4.48),
  Orientation diag(1, -1, -1) (turned 180 deg about X: hung upside down), Min / Max -90 / +90 deg: a 180 deg arc about the
  vertical centred on the tail.
- Read as: the ship's nose is -Z (its front guns' z), a gun fires along its hardpoint's -Z (the forward guns with the
  identity orientation). With that, the arcs' centres fall: 137 all round, 43 front, 27 rear, 25 / 29 the two sides, 11
  up, 14 down (the word rule of the arc drawings: 300 deg or more all round, else the axis the centre is most along).
- **+X is starboard, and a positive turn about the axis goes to port** (19 Dec 2026, proven two ways):
  (1) the code: `CEGun::CanPointAt` (Common.dll 0x6298860) compares -atan2(x, -z) of the target in the joint's frame with the
  joint's Min / Max, so a positive angle is a target at -X;
  (2) the game's own logic in a bench world (instance 49, SaveC706 with a `bw_freighter` and `li_turret01_mark01` on
  `HpTurret01/02/03`, the ship unturned at 8000, 800, -50500): `HpTurret02` (Min -100 / Max +110 deg) reaches a point 500 m to -X
  (port) and not the one 500 m to +X, `HpTurret03`, its mirror, the other way round, `HpTurret01` both (debug `gunpoint`, 5 deg
  of leeway; debug `gunarcs`, 64 bearings a gun, agrees on all eight answers).
- What a gun can SHOOT at is wider than its joint's Min / Max by its muzzle cone (`space::ConeReaches`, the 40 deg `CanFire` asks):
  the weapons box's arcs (`space::PlayerGunArcs`) are that, asked of the game and never read from the files; a fixed
  `HpWeapon01` of that ship shoots up to 84 deg either side of the nose that way.
- UNVERIFIED: the pitch limits (not read), so an arc is the level one round the ship.

### Gun rounds and shield damage
*Verified in game 19 Oct 2026; space::IncomingRounds / TrackRounds, debug `rounds`.*
- Gun rounds are CBeam objects, CObject class 0x67 (CBEAM_OBJECT = 0x60 | the projectile mask 7), in the class list
  `CObject::FindFirst/FindNext` walks - but they do NOT carry the system id at CObject +0x50 (none matched while
  firing): collect them unfiltered. Common.dll exports read them: `CBeam::get_last_pos`, `get_velocity` (by value),
  `CProjectile::get_owner`, `CBeam::munitionarch`.
- **A round's munition id** (the nickname hash every data table is keyed by) is `Archetype::Root::get_id` on the
  munitionarch (Common.dll 0x062A66A0 `mov eax, [ecx+8]`; FLHookSDK `Root.hpp`: +4 unknown, +8 archId). Root::read
  (0x062F0660) writes +8 from the "nickname" key through CreateID (0x062F068D); the Root constructor stores its
  ICliObj* argument at **+4** (0x062EFFFC), and Munition's constructor (0x062F6FA0) builds Root at offset 0, as
  `CBeam::munitionarch` returns the CObject +0x88 archetype pointer (0x06262D50, the same code as
  `CObject::get_archetype`). FLvibed's round readers read +4 from 19 Oct to 19 Nov 2026, so every round's
  shield_mod stayed 1, its energy_damage 0, and the shield cue never found the weapon's impact look. In game (19 Nov
  2026, SaveC702, a pirate fighter's fc_lr_gun01_mark02 rounds on a Starflier with shield01_mark01_lf): +4 read
  301573152 (0x11F9A420, a heap pointer), get_id 3202397707 = CreateID("fc_lr_gun01_mark02_ammo").
- A round's straight path vs the ship's own box (`CObject::get_surface_extents`, virtual - the CShip override; the
  Starflier (-5.3,-3.9,-4.2)-(5.3,3.5,9.0)) + 1 m predicts hits: 96 of 96 rounds tracked to their closest approach
  vanished then (NPC gunners aim at the centre: 0-3 m).
- **Shield damage per hit = (hull_damage x constants.ini [ShieldEquipConsts] HULL_DAMAGE_FACTOR (0.5) + energy_damage)
  x weaponmoddb.ini shield_mod (weapon_type vs the shield's shield_type, e.g. W_Laser01 vs S_Graviton01 0.8)**:
  predicted / measured shield + hull loss 796 / 823 (1.03) under 2 police fighters (hull_damage alone: 0.41) - but that
  prediction ran on the +4 read above, so it applied neither shield_mod nor energy_damage. Per hit, measured 19 Nov 2026
  (the round above): the shield fell 10.44-10.54 between consecutive hits ~0.11 s apart, + regeneration_rate
  13.3/s x the gap = 11.92-11.97 = 29.9 x 0.5 x 0.8 (shield_mod 1 would be 14.95). energy_damage is not seen in game: no
  NPC loadout in HDE 0.7.1 mounts one of the 12 guns whose munition has it (co_ / fc_c_ gun02 and turret02; loot and
  dealers only), so only another player's rounds carry it.
- **The tables behind it cost 13-24 ms to read** (weapon_equip.ini 618 KB, constants.ini, st_equip.ini, weaponmoddb.ini:
  1761 sections in HDE 0.7.1; 229 munitions with a weapon_type, 437 with energy_damage, 121 shield generators, 189
  shield_mod factors, HULL_DAMAGE_FACTOR 0.5), so they are built at launch on a worker (`core\game\round_tables.*`,
  space_rounds.cpp LoadRoundTables; until 21 Nov 2026 the first round that needed them read them on the game's thread,
  threat sphere step 3). The in-tree hash (`core\game\flhash.*`) gives the tables the game's own CreateID gives: `rounds tables`
  built them again with Common.dll's export and found them equal in 4 of 4 sessions (21 Nov 2026, lane sphere3,
  scratch\fix_ab\; the worker took 13.5-16.4 ms, the same read on the game's thread 13.4-23.6 ms).

### Per enemy: hit size, gun reach, range rate
*Verified in game 28 Nov 2026, HDE 0.7.1, instance 16, SaveG004 (a Barracuda, shield01-class 2297, hull 3600, among six Rogue
fighters; radiation zone); lane centreprobe, `research\experience\runs\centreprobe_b\`.*
- **A hit report names the ship whose round hit (verified 28 Nov 2026, lane r2attr, instance 23,
  `research\experience\runs\r2attr_2026-11-28\`: SaveG004's Rogues and Save302a's Battle of Willard, Rheinland fighters among
  gunboats):** in every frame with a game hit report (`HitReport.owner`, the damage indicator's input) the tracked round that
  hit in the same frame had that ship as its `CProjectile::get_owner`: 130 / 130 reports (four Rogues, 12.5 s) and 17 / 17
  (four Rheinland fighters, 12.6 s; 2 more reports had no tracked round, and their falls fit the reporting ship's own munition),
  430 / 431 over two longer Rogue windows into the hull (the one other: a missile's report, below). No report named a ship whose
  round did not hit; with the owners rotated among the same ships the same rule matched 0 / 130, 0 / 17, 11 / 205, 7 / 226. The
  fall's size tells the munitions apart where two ships hit within 0.1 s with different ones (Rogue gun 11.96 shield / 29.9 hull,
  auto turret 7.84 / 19.6; Rheinland gun `2203314123` 16.6 / turret `2536843597` 35.15): R2's credited ship
  (`threatmodel::Threat::hitShield / hitHull`, the report's owner) was the one whose own munition fits the fall in 175 such
  falls, the other ship's in none. A ship whose rounds fly at us but miss gets nothing (Rheinland 59: 377 frames firing, 0
  reports, 0 points); a ship with two rounds in one fall gets their sum (19.54 = 11.96 + 7.84 less regeneration). The loadouts
  were the same within each fight (`weapons <id>`: every Rogue 2 guns + turret, every Rheinland fighter 3 guns + turret), so the
  attackers differ by the round, not the ship: the per-frame owner join does not need them to differ.
- **Where R2's first tie misplaced points (seen 28 Nov 2026, same runs; the rule since changed, below):** a fall took every
  untaken report of the frames before within 0.5 s (`threat_rules.h` kFallWindowSec), but some reports get no fall of their own:
  about 15 of 208 and 23 of 228 reports in the two hull windows (reports less losses; seen: a tracked hit and a report, no loss
  after it; not explained), and a missile's report comes one frame AFTER its fall (2445 hull at once: the fall was untied, -1
  for every threat, and the late report waited). The next fall within 0.5 s then pooled them: another ship's 29.9 hull hit split
  14.95 / 14.95. Points credited on a stale (> 50 ms) or no own report: 0 of 1379, 0 of 405, 6.8 of 2151, 50.7 of 2885; a fresh
  report's age at its fall was 0-49 ms in every case. **The tie now (54d0419e, 28 Nov 2026):** a fall takes the untaken reports
  of the newest frame before it and drops the older ones (`reports_stale`); with none before, its own frame's; with none at all
  it waits one frame and the next frame's class-2 (missile / torpedo) reports take it (`falls_late`). Replayed offline on the
  same four runs (`research\experience\runs\r2tie_2026-11-28\replay.txt`): misplaced points 0 in each, the 2445 missile fall
  tied to its owner; not yet checked in game. Not
  reached: a gunboat's, a weapon platform's or a station's hit (the gunboats fought the Liberty cruisers; no hostile station or
  platform within reach of the saves used).
  Judge `r2attr_judge.py` (per report, per share, per fall size, a rotated-owner control), the tally's `wall=` stamp (debug
  `rounds hits dump`, the traces' clock) joins them per frame; a dump of more than ~30 KB is cut (one 12 s dump lost its last
  4.5 s): dump every few seconds. The tracker missed 2 of 19 rounds in one window and over-counted (393 tracked, 208 reports)
  in another.
- **A missile's report against its fall (seen 28 Nov 2026, same runs; replay `research\experience\runs\r2tie_2026-11-28\`):**
  each of the four class-2 reports (`mun=2`) in the tallies came 5-9 ms after its fall, the frame after (G004_202623 70138.7153
  -> .7203 and 70140.7328 -> .7379; G004_203038 70381.5382 -> .5456 and 70383.8209 -> .8301). It can share a frame with a
  round's report: at 70383.8301 ship 30's missile report and ship 29's gun report came together, and ship 29's 29.9 hull loss
  followed at .8351, so a late missile report is told from a round's by its class, not its frame. The tally's order within one
  frame: one TrackRounds call (`space_rounds.cpp` TrackRounds -> hits::Frame) pushes the frame's loss before its reports, so a
  round's report stamped with a loss's time belongs to the next loss, not that one (`r2tie_replay.py` truth()).
- **A hit's size per munition (verified); per shooter (verified above, 28 Nov 2026):** each round TrackRounds counts as a hit carries its owner
  (`CProjectile::get_owner`) and munition, so its damage is that munition's (the model above); the game's own hit reports (the
  damage indicator hook, `HitReport.owner`) carry an owner but no munition. Each Rogue fires two munitions:
  `fc_lr_gun01_mark02_ammo` (3202397707) 29.9 hull / 11.96 shield a hit and its auto turret's (2538754120) 19.6 / 7.84. Debug
  `rounds hits on|dump` (TEST ONLY): the game's reports x each owner's mean predicted shield damage against the measured shield
  loss, shield up: 492 / 462 (0.94), 518 / 504 (0.97), 1121 / 1095 (0.98) in three 3 s windows (the shield's regeneration is not
  subtracted). That checks the sizes per munition only: the six Rogues had the same loadout, so the totals would match with the
  owners shuffled - which shooter a hit came from is not shown. The tracker's own "hit" count differed from the reports once: 72
  tracked against 45 reports in the first window (one owner 20 tracked, 0 reported), 103 / 103 later - seen in that one window
  and not explained; until it is, count hits by the game's reports and size them by the munition.
- **Gun reach of any ship:** Common.dll `CShip::get_farthest_active_gun_range` (0x062B14B0) answers on an NPC as on the player: it
  returns `get_gun_stats` (0x062B14F0, decompiled): the largest `CEGun::GetMunitionRange` over the active unguided guns, auto
  turrets left out (a gun archetype byte +0xBA, unless the ship's byte +0x2BD; that +0xBA is auto_turret is inferred from the
  result below, not read), guided munitions counted apart. In game every Rogue read 600
  m (fc_lr_gun01_mark02: 750 m/s x 0.8 s), but its `fc_lr_turret01_mark01` (`auto_turret = true`, 700 m/s x 1.0 s) reaches 700 m:
  space::GunReach returns both (`game`, `all`). The player's Barracuda: 600 both ways.
- **Range rate of any ship:** both ships' `PhySys` velocities projected on the line of sight (space::ClosingSpeed,
  core\game\rangerate.h) against the distance difference between `rangerate` reads ~0.11 s apart: within 2-10 m/s over an
  approach from 258 m through 175 m and out to 578 m at up to 171 m/s (`rangerate.tsv`; the difference is the mean of the
  last 0.11 s, so it lags the instant value in a turn). Each call collects every ship of the system twice (ShipMotionOf for the player and
  for the ship, core\game\space_ship.cpp): a per-frame
  caller for many contacts must take one walk for all of them, not one call per contact.
- **Rounds at the player, hit or not (verified in game 28 Nov 2026, instance 16, lane firing,
  `research\experience\runs\firing_2026-11-28\`: G004_223537 SaveG004's Rogues, M03_223626 Save302a's Battle of Willard; judge
  `firing_judge.py` there):**
  - *A round has no id:* `CSimple::get_id` read 0 for every CBeam (133 / 133 and 197 / 197 rounds aimed at the player, runs
    G004_221924 / M03_222023). A round's identity is its game object and owner, and a flight that continues (the same line,
    the same way): in G004_223537 an object address came back holding another round five times.
  - *Which round hit:* a hit report names its owner (above) but, with no round id, not the round. The round that left the
    list as its owner's gun round report came (`HitReport.cls` 1, within 0.1 s) is the hit: per owner the same counts as the
    game's reports (M03_223626: 141 / 141, each of seven ships equal; G004_223537: 221 / 222, one Rogue 92 / 93).
  - *A round dies at the end of its life:* its munition's `lifetime` (the projectile archetype's +0x70, as `space_weapons.cpp`
    reads a gun's) times its speed is its path. A ship can aim rounds at the player from beyond it: in the first G004 run
    (G004_221924, before the reader asked the lifetime) two Rogues that began 1,500 m out had 735 and 471 frames of rounds
    aimed at the player and 0 reports.
  - *A miss is seen:* M03_223626: of 227 rounds followed to their end (aimed, owner hostile or targeting the player, living
    to their closest approach) 141 hit, and 79 of the other 86 flew on past it (seen in a later read moving away); 73 came
    within the ship's radius + 25 m (the closest seen between two reads; 7.3 m from the centre at the least), from 6 of the
    8 Rheinland ships; G004_223537: the Rogues hit 221 of 235, none seen flying past, 6 within the radius + 25 m. Those 6
    (and 1 of M03's 73) left the list beside the ship with no report, before their path's end (none expired): what ended
    them is not established (an unreported hit not ruled out). No path was longer than speed x lifetime (0 of 462).
    Godmode does not stop the reports (G004_223537: 157 before it came back on at 14 s, 203 at 22.6 s).
  - *Friendlies shoot past the player:* Battle of Willard's Liberty ships (attitude +0.60) and an object that is no ship (id
    2436996105, the Rheinland fighters' target) had rounds aimed within 80 m of the player in 670 traced frames (at their own
    targets beyond it); the Rheinland gunboat RNC Oder,
    targeting a cruiser, aimed rounds at the player in 79 frames and never hit it (its one arriving round passed at 41.7 m).
  - *Missiles:* a missile or torpedo locked on the player is the one whose `CGuided::get_target` is the player's ship
    (`space_rounds.cpp` Missiles: the game's own target, read every frame); one with no target that flies at the player is
    not read (dumb-fired munitions: not checked).
  - Code: `core\game\screens\threat_rules.h` "the rounds" (`threatmodel::Threat` rounds / rounds_near / near_misses /
    missiles / since_shot / firing_at; debug `hud2 threat facts`, TEST ONLY `hud2 threat rounds on|dump`). Its cost: one walk
    of the game's rounds a frame (34 walked on average, 94 at most in M03_223626) replacing the threat facts' former
    IncomingRounds walk; the threat facts' whole frame 0.044 ms on average, 0.25 ms at most there (before it, 0.069 / 0.84 in
    r2attr's M03 run).

### Hit effects
*Verified in game 19 Oct 2026; table docs\data\hit_effects.md, tools\research\hitfx.js / aledump.js.*
- A projectile hitting a shield draws the shield's `shield_hit_effects` effect (st_equip.ini, picked by the hit's
  damage: 0 / 100 / 500) AND the munition's `munition_hit_effect`; on a bare hull (shield offline) only the munition's.
  Captured at ~150-185 fps (subtitles debug `grab ... [step]`, controller debug `shot`: research\experience\shield_hits).
- **From a ship's own entries to its effects' .ale files** (HDE 0.7.1's DATA, 21 Nov 2026; followed in game by the
  GitHub 86 reticle prototype, lane halo): no file names an effect for the HUD; each chain starts at the flown ship and its
  mounted equipment and follows the game's keys through freelancer.ini's `[Data]` files. Shield: `st_equip.ini [Shield]
  shield_hit_effects`; hull: `shiparch.ini surface_hit_effects` and `fuse` (`FX\fuse.ini [start_effect]`, the damage
  stages); engine: `engine_equip.ini flame_effect` (always shown) and `trail_effect_player` (the player's only one; never
  `trail_effect`, the other ships': `FUN_00528980`, decompiled 5 Dec 2026, not seen in game); thruster: `st_equip.ini
  [Thruster] particles`. Each name is an `FX\effects.ini [Effect]` whose `vis_effect` names a `[VisEffect]`
  (`FX\*_ale.ini`) with `alchemy = <the .ale>` and its `textures` (.txm). Common.dll's `MAX_ENGINE_FX_THROTTLE` (default
  0.9, Freelancer-Decomp `src\Common\common_constants.cpp:214`) is the throttle the engine effect reaches its full look at.
- Alchemy (.ale) name hashes ("FLCRC32": Node_Name, property names, effect names = [VisEffect] `effect_crc`) are CRC-32
  (init / final xor 0xFFFFFFFF) over **alchemy.dll's own table** (t[1] = 0x09073096; the standard table's is
  0x77073096) - no standard CRC-32 matches. The KnowledgeBase's `Emitter_InitialLifeSpan` is `Emitter_InitLifeSpan`.
- **Measured offline over the three targets' files (21 Nov 2026, `tools\research\reticle_looks.cpp`):** alchemy.dll is the same
  file in HDE 0.7.1 and vanilla 1.1 (md5 426f3cda...; upstream HDE ships none, vanilla's is used) and holds the table at file
  offset 0x56D68; Common.dll exports `?MAX_ENGINE_FX_THROTTLE@EngineEquipConsts@@3MA` with 0.9 in its file data in all three
  (three different Common.dll builds). **A damage fire's flipbook starts on an empty frame:** the stage fires
  (`gf_continuous_fire`, `gf_continuous_damage`: `FX\explosions\explosions_ale.ini [VisEffect] textures = fx\standardeffects.txm`)
  draw texture `XP_HERM`, a flipbook whose first frame (its `Frame rects` entry 0) gives no light at all (mean of brightest
  channel x alpha 0.0000) and whose frame 0.4 through gives 0.26 (HDE 0.7.1 and upstream 0.2617, vanilla 0.2662): a
  picture of such an effect is taken from a later frame. The engines' `trail_effect_player` names `*_trail` effects in HDE
  0.7.1 and `*_playtrail` ones in vanilla 1.1 and upstream HDE (`EQUIPMENT\engine_equip.ini`): same chain, other files.
- **What the join costs (HDE 0.7.1, measured 21 Nov 2026, the hit look fix, `hitlook cost` with the thread's own cycles):** the
  tables (effects.ini, every `FX\**\*.ini`: 592 effects, 1231 visual effects; st_equip 123 shields; weapon_equip 437
  munitions with a hit effect; 69 ships with hull hit effects, 63 with damage fuses, 135 non-death fuses) 50-66 ms; one
  layer's texture 32-36 ms (the whole texture library parsed for one image: HDE's libraries are large), so the shield cue's
  first hit (2 layers) was a 64-76 ms frame; an .ale parse 0.3-0.4 ms. All the tables name: 1441 effect names -> 163 looks
  (129 with layers), 68 layer textures (texture x library list) in 10 distinct images, 6.0 MB of pixels (`smokecard`, one
  1024 x 1024 image, under at least 11 library lists; `small-flare`, 256 x 256, under most of the others); built on one
  worker in 0.86-2.6 s.
- server.dll `pub::SpaceObj::DrainShields(uint id)` takes a shield offline at once (GetShieldHealth: ~0, up = 0); it
  rebuilds slowly and is up again only later (not within 40 s in one test). HDE Console's `draintgt` did nothing here.
  Code space::DrainShields, debug `drainshield <id>` / `shieldof <id>` (test aids).

## Combat targets

What can be fought, how hard it is, and what decides whether the autopilot should engage it. Code: the autopilot's
`Assess` (modules\autopilot\src\autopilot.cpp); tables generated\ships.tsv, `solararch.tsv`, `guns.tsv`, `shields.tsv`.

### What there is
| Kind | How to tell (game data) | Notes |
|---|---|---|
| Ships | CShip; `type` FIGHTER / FREIGHTER / GUNBOAT / CRUISER / CAPITAL... in shiparch `[gen]` ships.tsv | attitude from the faction (pub::Reputation); toughness = hit_pts (li_elite 1600) |
| Armed mission statics | an MsnSolar with turrets, e.g. M13's Nomad battleship `nomadcap` (15 guns, 697 hull damage a round, refire 1 s) `[game]` | a static, not a ship: its guns are read through the same CEGun traversal as a ship's (`space::GunsCovering`; docs\game\README.md "Statics' guns") - readers of hostile ships only miss them; one volley of 3.9-5.7k killed us on a low shield (Q4, 30 Oct 2026) |
| Weapon platforms | solar `type = WEAPONS_PLATFORM`, hit_pts 1600 (M01b's `wplatform_m01b` 3000), radius 300, guns from the loadout `[gen]` solararch.tsv; the live type bit `1 << 12` (FLHookSDK Enums.hpp ObjectType WeaponPlatform). M13's city: 15 `dyson_city_platform` (hit_pts 150000, 8 `nomad_dyson_turret01` each: 530 hull a round, refire 0.5 s, 1,500 m/s x 2 s = 3 km reach; loadouts.ini / weapon_equip.ini), three per `final_generator` ~1.56-1.6 km out, none on the city-centre side (m13.ini 889-1106) `[gen]` | targetable and destroyable with guns; `city_hold_side` holds on the side away from them (AUTOPILOT.md) |
| Destroyable stations | solar `type = STATION` with finite hit_pts: 4 archetypes (o_osiris 100000, d_depot 400000, ...) `[gen]` | story targets; guns alone are too slow - torpedoes / the mission's own means |
| DESTROYABLE_DEPOT | 26 archetypes, all hit_pts 1e36 `[gen]` | `[assumed]` destroyed through parts (collision groups) or by script, not by hull damage - verify when a mission needs it |
| Indestructible solars | hit_pts 1e36: planets, docking rings, most stations, gates `[gen]` | never targets |
| Ships with no mounts | the Rheinland gunboat `rh_gunboat` and the armoured transport `ge_armored` have no `hp_type` line in their `[Ship]` sections (HDE 0.7.1 `DATA\SHIPS\shiparch.ini:3317-3408`, `:6917-6951`; read 21 Nov 2026) `[gen]` | flown by the player, no shield mounts: the game reports `shield=-1.00 shield_max=0` (the threat sphere design v2.3, `research\experience\threat_sphere\cap2.log` "giant gunboat self"); a HUD must draw with no shield. Their camera: `docs\game\README.md` "Cameras and projection" |
| Mission objects | spawned by the mission script (`Act_SpawnSolar` / ships), often marked (pub::Player::MarkObj) `[game]` | **the mission's targets rank first** whatever their kind (user, 19 Oct 2026; `autopilot_target.cpp`) |

### Numbers worth knowing `[gen]`
- Javelin (`missile01_mark01`): 489 hull damage, blast 16 m, muzzle 30 m/s + ship speed, motor 22 m/s², seeker 1000 m,
  half-cone 35°, 25 credits. Mark II 747, Mark III 1212.
- Liberty light gun (`li_gun01_mark01`): 16.3 per shot, 750 m/s, range 600 m, refire 0.12 s = 136 hull dps if every
  shot hits.
- Starflier (`li_elite`): 1600 hull, 150 kg, strafe 20000 N = 133 m/s², 14 nanobots / batteries, hold 30.

### Nomads and static targets
*22 Oct 2026, M12 / M13.*
- **Nomad fighter guns** (`nomad_gun01_mark02_ammo`): 1630 hull damage a bolt, refire 1 s, 750 m/s for 0.8 s = 600 m
  reach `[data]`. The "instant deaths at high hull" of the M12 / M13 legs were 3-4 such bolts at 40-115 m in < 0.3 s
  (`big-hit lost=1630`) `[game]`. A bolt from 600 m flies 0.8 s (dodgeable); from 100 m about 0.13 s.
- **Generators** (`dyson_generator` 50000 hp, the lair's shield generators, the city's `dyson_city_generator` radius 915
  m): no guns; their death fuse is effects only (no blast). The danger is the fighters around them.
- **The 2020 playthrough at generators** (catalogue c0006, c0011): attack passes - in fast, close along the hull
  firing (50-100 m), away low over the structure so the fighters lose the line, back again; batteries spent freely,
  nanobots kept (c0010). Inside the Dyson sphere: straight to the city through the fighters, the generators rushed
  (user: "bumrush the generators and ignore the fighters completely").
- **Own torpedoes**: a launch with a solid in the way or along the nose bursts beside the ship (M12, the lair lattice:
  dead at 93 % hull) - launches need a clear line through the real hulls. A guided round holds the whole target object
  (no part can be chosen) and bursts at the first hull on its way: 5,299 hits on M13's Nomad battleship ended a median
  7 m from its hull (docs\game\README.md "Missiles in flight") - a safe burst is chosen by where we launch from (M13-MIMIC,
  31 Oct 2026; at a "214 m" firing site the path's first hull lay 46-66 m ahead). Exposure at that battleship: 361 shield
  + hull points a second crawling within 700 m of its centre, 169 moving (248 traces, docs\game\speedrun\runners\M13.md Plan 4).

How the autopilot fights (its rules, duel tactics, the target model, the frugal rule for consumables,
what the fights showed): `combat_play.md`.

## Defensive consumables (nanobots, shield batteries)

### Mechanics
- One press of the repair / battery command uses **as many units as the gap needs** (up to all held) to fill the bar
  completely `[user]` 19 Oct 2026; confirmed in game: a ~895 shield gap took 3 batteries (7 -> 4), refilled +837
  `[game]`. Restore per unit ~300 shield (misc_equip.ini ShieldBattery hit_pts 300) / ~600 hull (RepairKit 600)
  `[data]` + measured; the last unit rounds up `[game]` (exact rounding: to measure).
- A failed shield reboots offline: its points build up again while it absorbs nothing (`pub` shield `up` flag)
  `[game]` 19 Oct 2026 - must not count as protection.
- **A battery ends the reboot at once** when it lifts the shield over its offline threshold: the shield comes back up
  when its rebuild time has passed AND its relative health is above `offline_threshold` (Common.dll
  CEShield::SetHitPoints / Update), and CEShield::ShieldBatteryBoost (0x0629caa0) clears the offline timer before it
  sets the points `[disasm]` 31 Oct 2026; seen in game: M13's gate battleship, a failed shield 0.08 -> 0.39 one second
  after a 3-battery press, hull 1.00 throughout, then shot down again in ~2 s (set ab11-b_i1) `[game]`. So a press on a
  failed shield under heavy fire is protection, not waste (autopilot_combat.cpp's repair line logs `raw=` / `up=`).
- So frugality is about **when** to press: late (near depletion) refills more per press; a press on a small gap spends a
  whole unit for part of its value.

- **The autopilot sets the count itself (user decision 21 Oct 2026):** "one battery per press, pressing again only
  while still needed", scaled by "incoming fire, prediction of hull damage". The game's own `use_item` with our count
  (docs\game\README.md "Using N units"): batteries = the shield the next 2.5 s would take (rate x potential,
  missiles due, one more largest hit, rounds in flight) + the offline threshold - what is left; nanobots = what keeps
  the hull above 40 % after it; at least 1, at most what the gap holds with < 30 % of a unit spilled (a failed shield /
  death soon: the gap rounded up) and what is aboard; re-checked every post_delay (2 s). Event `repair-units`. Falls
  back to the button when use_item does not verify. SaveC705 vs one gd_im_ge_fighter5_d12: 3 presses x 1 unit 2 s
  apart (+221, +274 measured), won, hull 1.00 `[game]`.
- **A use_item press can use nothing** `[game]` 21 Oct 2026 (M04 bounty hunters, 1 of 7 presses: 1 battery at shield
  0.34, the count stayed 13; the server's answer, cause not known yet - the call's return value is not read). The
  effect check then locked batteries out for 10 s at once, the shield failed inside it, hull 1.00 -> 0.66. Now: a miss
  logs `repair-miss` and is retried at the next post_delay; only two misses in a row lock out for 10 s (nanobots alike).
- **Loot refused at the limit** `[decompiled; batteries verified in game 12 Nov 2026]` 6 Nov 2026: the tractor refuses nanobots at the ship's `nanobot_limit`, batteries at its
  `shield_battery_limit`, any ammo stack at 50 (Common.dll MAX_PLAYER_AMMO, mounted gun or not), and anything with volume in a full hold, which it asks first.
  All four play the same "Tractor Failure"; FLvibed adds the game's own reason (`docs\game\README.md` "Tractor failure codes", `core\game\tractorfail.h`).
  `CShip::get_space_for_cargo_type` applies the same limits, so FLvibed's loot count and prompts (`Contact::lootFits`) leave such loot out: at a battery
  limit of 10, a battery loot read fits 0 at 10/10, 1 at 9/10, 2 at 8/10 (GitHub issue 87; `docs\game\README.md` "Loot value and room").

The autopilot's use of them and the maintainer's own play: `combat_play.md`.

## Hull damage: how it looks (game data + game)

What a ship shows when its hull takes damage, for the HUD hull cue (`modules\hud\docs\HUD_CUES.md`). HDE 0.7.1.

### Per hit: `surface_hit_effects` `[data]`
- `shiparch.ini` (every file of freelancer.ini `[Data] ships`): `surface_hit_effects = <damage>, <effect>, ...` tiers;
  the game picks one effect of the tier the hit's damage reaches.
- Stock ships (66): `0 / 150 / 300` = `small_hull_hit_light0x / medium0x / heavy0x`; Nomad ships (3): `nomad_hull_hit_0x`;
  53 more entries use `small_hull_hit`. **Every one of them shows the same visual**, `gf_br_hull_impact01`
  (`DATA\FX\hull_hits\`): the tiers and ship kinds differ only in SOUND (`hh_small_light01`...). Not unique per ship
  type or rank.
- `gf_br_hull_impact01`: a faint white expanding ring (`kioncanring`, alpha 0.29 -> 0, size 0.8 -> 1.45 m, 0.5 s) and
  a bright white flare (`small-flare`, alpha 1 -> 0, 1 s), additive. The weapon's own impact effect plays too.
  `[game]` the earlier bare-hull captures (19 Oct 2026) showed the weapon's impact clearly; the faint hull ring was not
  singled out in them.

### Hull condition: damage fuses `[data]` + `[game]`
- `shiparch.ini fuse = <name>, <t>, <hit points>`: the fuse lights when the hull drops below the hit points (death
  fuses and fuses with hit points <= 0 aside). `DATA\FX\fuse*.ini` (freelancer.ini `[Data] fuses`): `[fuse]` name /
  `death_fuse`, then its `[start_effect]` sections (effect, hardpoints, attached).
- Small ships: `intermed_damage_smallship01` = sparks (`gf_continuous_sparks`) at the weapon / shield / thruster
  hardpoints; `02` = fire (`gf_continuous_fire`, XP_HERM orange, additive) + smoke (`gf_rh_continuoussmoke`, smokecard
  grey, alpha-blended); `03` = `gf_continuous_damage` (smoke + fire + yellow sparks). The thresholds are per ship
  (li_elite 400 / 200 / 133; li_fighter only 02 / 03 at 400 / 200; the SaveC705 test ship 275 / 138 of 1100).
- `[game]` 19 Oct 2026, SaveC705 ship at hull 182 (< 275): fire on the ship model in the chase view, as the data says
  (`research\experience\shield_hits\hull_real_stage1_fire.jpg`).

### Hull critical: the Neural Net's own warning `[data]` + code
- The game plays NNVoice "HULL BREACH IMMINENT" (`hull_breach_imminent`, voices_recognizable.ini) once when the player's
  hull drops below 20 % (Freelancer.exe constant 0.2, exe::HullCriticalFrac); rearmed when it is back above. Our
  subtitles show it in the NN column with danger styling. "ENGINE CRITICAL" plays for a badly damaged engine part. So a
  "HULL CRITICAL" notice exists natively - FLvibed adds none; the hull cue's critical state uses the same point.

### The target view: what is hurt, what is mounted (code; compared with the game's card in a held world)
- The colours (Freelancer.exe `ViewPrepare` 0x4E7070), for a part and for a mounted thing by the share of its hit points lost
  (0x45A1A0): under 0.25 its own, to 0.5 orange, to 0.75 red, above that beating red; none left: not drawn.
- The parts are the collision groups (`CArchGroupManager`, CEqObj +0x144; walked at 0x4E6CB0): a group's `obj` is a part's name
  in the model's file (the group's constructor, Common.dll 0x62A0180). HDE 0.7.1: 246 of 246 ships' groups name one, 227 of 238
  solars' (the other 11: `freeport7`, `freeport7_space_dome`). The most on one object: 22 (`freeport7`).
- The mounted things (0x4E6EC0, `CEquipTraverser(0x1FE0)`) are all that is mounted outside, a depot's cargo pods and a station's
  annexes too, each its own model where it hangs, a gun as it is turned now: blue; an active gun that is no auto turret yellow.
  The most one loadout hangs: 58 (`space_station_old_co_01`; Frontierspace 62).
- A planet, moon or sun is a ball of 16 x 16 lines. The eye stands 1.1 / tan 35 deg of the model's radius away, loot's four
  times that; up is the player's own up (Common.dll `GetDirectionMatrix` 0x6303C10). A part whose mesh has no `VWireData` draws nothing.
- Code: `core\game\space_parts.cpp` (`ShapeOf`), `modules\hud\src\h2\h2_wire.h`.

### Code
`core\game\hitlook` `Hull(shipArch, damage)` and `DamageStages(shipArch)`; debug `hitlook hull [damage]`,
`hitlook stages`.
