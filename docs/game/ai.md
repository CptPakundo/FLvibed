# AI: the player ship's AI and the NPCs'

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *AI on the player ship*: Roll / levelling · Maneuver dispatcher · Server directives · Client directives · Behaviour objects · Evade · DrasticEvade · NPC brain does not apply to the player ship · Personality · The player ship's capability · Cursors · Spawns · Loot value and room · Area danger · Slides · Loot
- *NPC AI on the player ship: research*: Short answer · 1. The AI layers and which apply to the player · 2. Native ways to give the player ship a behaviour · 2a. The game's own player-maneuver dispatcher [disasm] · 2b. Server-side directive, any parameters [exports, mod,... · Goto · Follow · Dock · Idle · Cancel · 2c. NPC brain on the player ship [SDK, mod on NPCs,... · 2d. Not recommended · 3. Risks and how to hand control back · 4. What is feasible · Controller module · Test harness · Now · Game-AI combat bot · 5. In-game test plan
- *Hostile NPCs: how they decide, why they can stall, what...*: The stall: state of the hunt · How NPCs decide · Scene test · Enemy clamp · Flee · Skill is not level · Weak by design · Damage is not the weak spot · Why fights can still feel easy with FLvibed · Dynamic difficulty: what the research supports · Levers, most native first · Signal · Rules from other games · Project conflict

## AI on the player ship
*Verified in game 17 Oct 2026; code core\game\ai.*, research docs\game\ai.md.*
- **Roll / levelling (corrected 21 Dec 2026, disassembly read; the 28 Oct "no roll" was wrong, OW 2571; notes
  `..\.flvibed\lane_scratch\steampad\roll_facts.md`):** the player's roll exists. USER_Z_ROTATE / USER_Z_UNROTATE are
  46 / 47 (0x2E / 0x2F; 60 / 61 are AFTERBURN_ON and TOGGLE_AUTO_AVOIDANCE): events of CHUDCamera::OnEvent 0x51D7F0
  (two roll floats ±1 on key down, 0 on key up; not polled, "not handled" by design), summed in 0x51D070 and sent as z
  through 0x4C78D0 to `update_current_behavior_direction`. The level camera (USER_TOGGLE_LEVEL_CAMERA 63,
  bCameraLevelStatusFlag 0x51A190 -> Common 0x62D3D60) banks it away; auto-level levels the ship back on release
  (decomp); mouse flight (0x4C7CB0) sends z = 0 from 0x4C7F14, which the HD Edition's jflp.dll overwrites with the key
  roll. Vanilla 1.1 ships the keys unbound; mods bind them in keylist.ini / keymap.ini. Flown 21 Dec 2026 (what was and
  was not: the end of this entry).
  The key halves are floats: USER_Z_ROTATE [0x675280] (+1 / 0), USER_Z_UNROTATE [0x675274] (-1 / 0) (flexe KeyRollPos /
  KeyRollNeg; MouseSteer's z is the imm32 at 0x4C7F14, flexe MouseSteerRoll). The level lock's "steering" is any non-zero
  x, y or z (Common 0x62D3690 -> [this+0x150]), so a roll counts; while steering the lock banks toward m_CameraUp
  (submit_camera_up 0x62D4330, +0x140; the camera submits it before MouseSteer's call copies it), and a zero vector
  re-levels (decomp). FLvibed's gyro roll uses all three (core\host\input.cpp; read 21 Dec 2026). **Flown 21 Dec 2026**
  (`tests\game\gyro_roll.ps1`, one background HD Edition 0.7.1 game, which has the roll keys itself, SaveC702, level lock on): a virtual
  DualSense's gyro (debug `sdlpad gyro`) turned both ways for 2 s each rolled the ship both ways, the pad turned left rolled
  it left, and the ship was level again (under 5 deg) within 12 s; the game's own roll command (`fire USER_Z_ROTATE`) did the
  same. **Not flown**: a 1.1 install without roll (the keys FLvibed adds there), a roll key a mod binds and a player holds on its own install (the held key and the gyro together: the
  gyro adds to it, built after this flight), a real gyro or a real Steam Controller, the autopilot, a turret or the rear view
  (nothing is written there by design), a lane. **Mouse flight does not turn in the ship's own frame** (measured 29 Oct 2026, instance 5, SaveC705):
  0x4C7CB0 hands (cursor x, cursor y, 0) to `update_current_behavior_direction` (Common 0x62D3690), whose target
  orientation is built with an up reference ([this+0x134], initialised to (0, 1, 0), [+0x140] the same) - with the ship
  rolled b by PhySys spin the nose turned b off a steering computed in the ship's frame (b -25 -> 8 deg, -73 -> 90,
  -113 -> 118); restated into the level frame or the chase camera's it follows (FLvibed `steer_level`). Mouse flight
  (also FLvibed's steering, which feeds it) never levels: a -56 deg bank after a turn stayed
  (0.3 deg/s back). USER_TOGGLE_AUTO_LEVEL (62, no default key) flips the byte 0x612700 (1 at the start) and calls
  0x4C79A0 = GetBehaviorManager(player)->update_current_behavior_auto_level(byte) (Common.dll 0x62D3CF0); in free flight
  it changed nothing either way. The game's Goto maneuver levels the ship (-22 -> -6 -> -1 deg in 2 s, the NPC AI's
  up reference): FLvibed's `level_off` uses that.
- **Maneuver dispatcher** 0x4D8E20 `bool thiscall(PlayerManeuvers = *(0x674A58), int op, bool flag)`, ret 8, ops
  -1..19 (jump table). Works on the current target, reports to the server like the maneuver bar. Verified: **Trail 3**
  (holds full speed toward the target; dogfights a hostile fighter at 40-150 m; a cruising patrol cannot be caught),
  **Face 15** (aligned in ~1.6 s, holds), Goto 2, Dock 7, FreeFlight 19. Strafe 13 ends at once (on a fighter).
  The dispatcher's Trail op: target +0xC, distances +0x10/+0x14 from PlayerManeuvers +0x3AC/+0x3B0 (100 / 0); Face op:
  kind +0xC (1 object, 2 point), target +0x10, point +0x14, byte +0x44 = 1; IDirectiveInfo {1, 0, op}.
- **Server directives** `pub::AI::SubmitDirective(playerShipId, op)` (server.dll; ops built with Common.dll's
  exported constructors): **1 = accepted**. Goto (point or ship, range, thrust, cruise) works; **Follow** works (op 17:
  catches up with cruise up to ~300 m/s, then holds ~400-500 m) but ends at once when the leader is already beyond
  maxDistance; **Idle = a full stop** (speed 0 in ~1 s, then free flight): this is `Act_PobjIdle` - it stops the
  player's autopilot, it does not freeze the player (SubmitDirective returns 1 for it, yet it acts; 18 Oct 2026).
  While a mission's Idle parks the player (M13 launch, ~26 s) the behaviour manager reads op freeflight, unlocked, at a
  directive priority > 0 (22 Oct 2026): the player may fly - `ai::MissionHolds` no longer counts it as a hold.
  A mission's `Act_DockRequest` (M12 core exit) holds a dock port with no request of the player's: any new directive
  in the next frames cancels it (22 Oct 2026: the ship then never left the core).
  Cancel works. **Trail / Strafe / Evade / DrasticEvade / Face return 5 (refused for the player ship)**; Face works
  through the maneuver dispatcher on the selection (it keeps tracking the object and creeps forward ~2.5 m/s until
  ended, 18 Oct 2026). Vanilla mission scripts park ships with `StayInRange = <point|object>, <radius>` (150 uses,
  a Content.dll leash) and `Idle` (m01a `stop_player`).
- **Client directives** `IBehaviorManager::set_current_directive(info {1,0,op}, op)` on the player's own manager (what
  the dispatcher does): Trail with any distance works. A Trail whose target is destroyed keeps running headless (op 3,
  no crash): re-issue it.
- **Behaviour objects** (Common.dll): the manager holds one per op at `+0x174 + op*4` (21), made by named factories
  (registry 0x63FC8E4[op], e.g. "Evade" = 5, "DrasticEvade" = 18). Behaviour vtable: +0x0C begin, +0x1C update
  (returns 1 running, 2 finished; also stored at +0x10), +0x28 set from the op.
  Ops (size, vtable): 1 Buzz (0x354, 0x639F564), 2 Goto (0x3FC), 3 Trail (0x248, 0x639FA6C), 4 Flee (0xE8,
  0x639F64C), 5 Evade (0x2C0, 0x639F874), 6 Idle (0x40), 7 Dock (0x470), 8 TradeLane (0x234), 9 InstantTradeLane
  (0x5C), 10 Formation (0x2B8), 11 Large Ship (0x180), 12 Cruise (0x2C), 13 Strafe (0x1BC), 14 Guide (0x124), 15 Face
  (0x1DC), 16 Loot (0x180; set-op resolves the object id at op +0xC), 17 Follow (0x2BC), 18 DrasticEvade (0x44), 19
  FreeFlight (0x400), 20 Delay (0x48). Buzz, Flee, Large Ship, Cruise ignore the op (set-op 0x62C2F40 returns 1):
  they work from the ship's own target / threat; they have no exported directive op but run client-side with a bare
  op buffer. **Crash audit (17 Oct 2026):** every op on the player ship against a live fighter, the fighter then
  destroyed mid-op: no crash (with the Evade guard). Buzz, Flee and Trail keep running headless after the target
  died (no crash in 15 s); with no target, Buzz and Flee end at once. Server directives Face and Formation return 5.
- **Evade (op 5)**: op +0xC = threat id; set-op (0x62C8630) resolves it in the system's object table into a watcher
  at behaviour +0x2A0 (0 / 8 = no object; cleared when the object goes). The update (0x62C7D60, vtable 0x639F874 slot
  7) checks the threat (exists, in range) **only for NPC ships** (`[mgr]->vt+0xBC` = player-controlled skips it) and
  finishes (2) otherwise; for the player ship a missing threat reaches 0x62E4500 with null = **AV at
  Common.dll+0x84509** (the crash seen 17 Oct 2026: the autopilot's threat died 0.4 s into the Evade). FLvibed's host
  guard (the host; code verified by signature) applies the NPC rule to the player: null
  threat = finished. With it, verified 17 Oct 2026: Evade on a live fighter runs ~2.6 s (the personality's dodge on
  the manager's personality) then free flight; threat destroyed mid-Evade x3: guard ends it, no crash. Without the
  guard ai.cpp refuses client Evade (-104); a threat id that resolves to nothing: -105.
- **DrasticEvade (op 18)** has no threat: op +0xC mode (0 = slide along x/y at +0x10, 1 = full reverse; any other
  value fails at once), +0x1C seconds (ctor default 1.0; behaviour default 4). Verified: mode 0 x=1 -> strafes right
  at the ship's strafe speed (50 m/s) for the time; mode 1 -> reverse (16 m/s); then free flight. The old "crash" was
  the target id written into the mode field (failed at once).
- The manager's personality (`set_personality`, [manager+8]+0x1584) drives the player ship's own behaviours (Evade's
  dodge thresholds at +0x230.. are read from it): ai::ApplyShipPersonality / RestoreShipPersonality.
- **NPC brain does not apply to the player ship.** `pub::AI::SubmitState(SetPersonalityParams)` on the player returns
  0 and changes nothing (server get_state_graph_id(player) = 0: the server does not own the client-created manager;
  "PLAYER" graph id = 1). Client-side `set_personality` (copies 0xF6 dwords = 0x3D8 bytes to [manager+8]+0x1584;
  verified by read-back) + `set_state_graph` + `refresh_state_graph` take, but nothing evaluates the state graph for
  the player: no autonomous behaviour switching. The AI **never fires for the player** (disassembly, 17 Dec 2026,
  not watched in game): its guns, missiles and mines (Common.dll 0x62EB670) run only under bit 0 of [manager]+0x1C8, which
  `set_state_graph` clears for the player's ship (0x62D28EF), its turrets never for a player (0x62EA050); left is Buzz's mine
  drop (0x62EB550). So every shot is the client input's (USER_FIRE_*). Against it: 18 Oct's stray missiles (autopilot.cpp Start), put down to the behaviours then.
- **Personality** (pub::AI::Personality, 0x3D8 bytes, FLSDK layout matches: trail_distance at 0x140, Job at 0x2A0);
  `DATA\MISSIONS\pilots_population.ini` + `pilots_story.ini`: 319 [Pilot] (with `inherit`) and 603 sections of style
  blocks referenced by `*_id`; the field names in the blocks are the struct's field names.
- Hull: `CSimple::get_relative_health` (Common.dll) 0..1, for NPCs (contacts `health=`) and the player.
- Attitude of any ship towards the player by id: server.dll `pub::SpaceObj::GetRep(id, int&)` +
  `pub::Reputation::GetAttitude(rep, playerRep, float&)` (-1 hostile .. 1 friendly; police after `rep l H` -0.9,
  friendly traffic 0.65); a ship's target: `CShip::get_target` -> IObjRW, id at vt[8] (attackers of the player).
  A story script's words for it (`Act_SetVibe*`; floats at Content.dll 0x6FB4658, HD Edition 0.7.1, read in the file 19 Dec 2026):
  REP_HOSTILE_MAXIMUM -1, REP_HOSTILE_THRESHOLD -0.6, REP_NEUTRAL_HOSTILE -0.2, REP_NEUTRAL 0, REP_NEUTRAL_FRIENDLY 0.2,
  REP_FRIEND_THRESHOLD 0.6, REP_FRIEND_MAXIMUM 1: the thresholds are the band of `combat.md`. Allies get the friend's
  threshold (Juni, King, Ozu, the convoys; M03's Willard and Walker's fleet: 0.6 read in a held world, SaveS010 to the battle);
  0.2 is M03's survivor, navy patrol and Valkyries at first, M04's ice platforms and Mactan (1 from its battle's start to the wing's end, m04.ini 4334, 4390).
- **The player ship's capability** (Common.dll, verified 17 Oct 2026): `CShip::get_farthest_active_gun_range(float&)`
  (Justice Mk I: 600 m), `CEqObj::get_power_ratio`, `CShip::get_repair_kit_capacity_remaining` /
  `get_shield_battery_capacity_remaining` (free room) + `CShip::shiparch()` Archetype::Ship +0x140 / +0x144 (nanobot /
  battery limits; ge_fighter = Starflier 10 / 10, matches shiparch.ini) = the counts aboard; the shield: equipment
  manager at CEqObj +0xE4, `CEquipManager::FindFirst(1 << 8)` -> `CEShield::GetHitPoints` / `GetMaxHitPoints`
  (Starflier 600). Repairs: the commands USER_REPAIR_HEALTH / USER_REPAIR_SHIELD (the HUD's buttons).
  **Using N units (verified 21 Oct 2026):** the buttons end in the client ship's `IObjAffect::use_item(u16 cargo id, u32
  amount, u32 ship id or -1)` - IObjRW + 4, vtable slot 22 (+0x58), Freelancer.exe 0x535470 (`exe::UseItem`, in the
  vtables at 0x5DE1BC / 0x5DFCEC / 0x5E0284) - with the count that fills the bar. It finds the cargo (CEquipManager
  FindByID, CECargo::cast), takes min(amount, held = CECargo +0x28), checks the archetype class (vtable +0x10:
  Archetype::AClassType RepairKit 26 / ShieldBattery 27) and sends `IServer::SPRequestUseItem({ship, id, amount},
  client)` through the server pointer [0x67ECD0] (0x5355ED, vtable +0xE0). Called with amount 1: batteries 3 -> 2,
  shield 0.47 -> 0.90 of 600 (`ai::UseConsumable`, debug `usebattery <n>` / `usenano <n>`). A kit at hull 1: the call goes out and the count stays 10 (6 Nov 2026, `tests\game\loot_full.ps1`).
- **Cursors:** `DATA\mouse.ini` [Cursor] (read by Freelancer.exe 0x41DF30, its floats kept raw): `spin = 10` on `fire`, `fire_neutral`, `fire_friendly`, 0 or none on the rest, every cursor one frame. The unit is radians a second (decompiled 7 Nov 2026): the cursor object keeps spin at +0x5C and its angle at +0x58 (the constructor 0x41E550 zeroes both, scale +0x54 = 1); per frame 0x41F339 calls 0x41DAE0(cursor, 0x616728, the frame clock's summed seconds 0x667D38), which sets angle = seconds x spin when spin is not 0, and the quad builder 0x41D9C0 feeds the angle to fsin / fcos: spin 10 = 573 degrees a second, 1.6 turns. Not yet seen in game by a probe.
- **Spawns:** Content.dll spawns every NPC in single player (random encounters and mission ships alike) through
  pub::SpaceObj::Create (ShipInfo: system +4, archetype +8, position +0xC; the FLHookSDK offsets of the later fields do
  not match this version), one spawn helper (Content.dll +0x936A0) and one caller of it: no in-game flag tells a
  mission ship apart (verified 17 Oct 2026 with M01a). Mission ships spawn exactly at the mission ini's [MsnShip] /
  [MsnFormation] position or the position of their Act_SpawnShip / Act_SpawnFormation line (harness
  Get-FLMissionShips). Loot: CreateLoot; mission solars: CreateSolar.
- **Loot value and room:** CLoot::contents_arch (Archetype::Equipment; its id via Archetype::Root::get_id) and
  get_units; CShip::get_space_for_cargo_type(arch) = units the ship takes: the hold's room by volume (0x7FFFFFFF for a
  volume-0 item), then by the item's class (Root::get_class_type, vt +0x10, the classes CETractor::VerifyTarget asks:
  RepairKit 0x1A, ShieldBattery 0x1B, Munition / Mine / CounterMeasure 0x1F-0x21) no more than the room under the limit:
  the ship's nanobot_limit (Archetype::Ship +0x140) or shield_battery_limit (+0x144) minus the hold's stack, or for ammo
  get_ammo_capacity_remaining (the global MAX_PLAYER_AMMO minus the stack of that archetype, mounted gun or not); a
  limit of -1 (none) returns -1 (Common.dll RVA 0x532E0, its class jump table at RVA 0x53610; checked by a second reader
  12 Nov 2026). **Its answers, exactly** (13 Nov 2026, issue 87 package 2; decompiled HDE 0.7.1, the game-facts agent):
  it starts from the volume (Equipment +0x5C): > 0 gives floor(get_cargo_hold_remaining / volume) through a float and
  ftol (the room clamped to 0 when the hold is full; mounted equipment's volume counts against it, as in
  get_cargo_hold_remaining RVA 0x53040), <= 0 gives 0x7FFFFFFF. Classes RepairKit 0x1A / ShieldBattery 0x1B: the ship's
  limit (+0x140 / +0x144); -1 returns -1 whatever the volume; else min(the volume's answer, max(0, limit - the hold's
  first stack of that class at CECargo +0x28), the limit itself with no stack), so a limit of 0 gives 0. Classes Munition
  0x1F / Mine 0x20 / CounterMeasure 0x21: min(the volume's answer, get_ammo_capacity_remaining(arch id), RVA 0x53220;
  the Equipment* overload 0x53210): MAX_PLAYER_AMMO with no stack of that id, else MAX - the stack's count clamped to 0;
  only the cargo traverser (0x10000) is walked, so the launcher's mounted ammo does not count, only the hold's stack;
  -1 for id 0 or a stack of another class. Every other class (commodities, guns, thrusters): the volume's answer. No
  other negative than -1; no null check (the arch is read at +0x5C and vt +0x10 at once: a caller must not pass null).
  So for every class **0 = not one more unit**, -1 = no limit, 0x7FFFFFFF = a volume-0 item with no limit of its own.
  The tractor's own check (CETractor::VerifyTarget, codes 3-6 below) agrees with it but for range (code 2): a volume
  above the room is code 3, as floor(room / volume) = 0. HDE 0.7.1 data: ge_s_battery_01 and ge_s_repair_01 volume 0
  (DATA\EQUIPMENT\misc_equip.ini), missile ammo (missile01_mark01_rtc_ammo) and countermeasure ammo volume 0
  (weapon_equip.ini, misc_equip.ini), commodity_water volume 1 (select_equip.ini); no `ammo_limit` key anywhere in DATA.
  Verified in game for batteries
  (12 Nov 2026, GitHub issue 87, SaveC701's Starflier, limit 10, a 7-unit battery loot beside a Nomad Thruster): fits 0
  at 10/10, 1 at 9/10, 2 at 8/10, 3 at 7/10, the thruster 2147483647; kits and ammo by the static reading only. A
  stack taken in part reports what came in: at 9/10 Tractor All took 1 of the 7 (`loot-tractored ... units=1`, the
  stack left at 6) and the tractor then refused the rest (code 4). CShip::get_cargo_hold_remaining (volume),
  Archetype::Ship +0x100 hold size (Starflier 20); base prices from goods.ini [Good] by CreateID(nickname).
  Tractor reach: the mounted tractor (equipment class 1 << 20, CEquip::EquipArch) -> [Tractor] max_length in
  DATA\EQUIPMENT (Starflier 1500 m). USER_COLLECT_LOOT = "Tractor Beam (All Items)", USER_TRACTOR_BEAM = one item:
  the targeted loot (verified in game 4 Nov 2026, SaveC705, ship beside 12-18 items: the target set frames before the
  command, it pulled that item in 3 of 4 trials within 4 s - the fourth, the farthest, had not arrived after 4 s; the
  target set in the same frame as the command, 3 of 3, once with a second item; UI_HUD2.md 5.31).
- **Area danger:** pub::System::InZones at the ship + the system file's `encounter = <name>, <level>, <chance>` (zone
  nickname -> CreateID; universe.ini [system] file); pub::Player::GetRank(client 1) (near Fort Bush: level 2, rank 0).
- **Slides:** USER_MANEUVER_SLIDE_EVADE_UP / DOWN work (33 m/s on the Starflier) as LEFT / RIGHT; HDE's keymap lists
  them unbound.
- **Loot** objects are CObject class 0x803 (CLoot, a CSimple: not a CEqObj), found with `CObject::FindFirst(0x803)`;
  `CLoot::get_name` gives the item's name (Shield Battery, Justice Mk II, Water...). The game's **Loot behaviour
  (op 16) works on the player ship** (client directive, loot id at op +0xC): it flies to the loot and tractors it
  (a battery from ~1 km in 6 s; the count went up). `destroytarget` kills drop no loot; real kills do.
- Combat numbers (starter Starflier, 2x Justice Mk I, near Fort Bush vs police Patriots, godmode): lead pursuit at
  ~150 m kills ~2.7 fighters / min; the game's Trail at the personality distance (~290 m) with gimbal aim 0 in 90 s.
- Dock refusal NN lines seen as `nn-message <hash>`: 2430537031 `nnv_dock_denied_destination_hostile` (the base's
  faction is hostile, e.g. after the console `rep l H`).

## NPC AI on the player ship: research
*17 Oct 2026.*
Status: answered; the outcomes moved to `docs\game\README.md` "AI on the player ship"
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 4 watched-path commits: 37639266, 59e4a130 and 2a397ff6 what a stop or a fault gives back (engine, guns, HUD), 0cf1500b comments; the answer stands)
Watch: core/game/ai.cpp, modules/autopilot/src/autopilot.cpp
See also: `docs\game\ai.md` (how hostile NPCs decide; this note asks whether the game's AI can fly the player's ship)

> **In-game results (17 Oct 2026, later the same day):** see `docs\game\README.md` "AI on the player ship".
> Summary: maneuvers (Trail, Face, Goto, Dock) and server Goto / Follow / Idle work; the server refuses Trail / Strafe /
> Evade for the player, the client manager accepts them but **Evade / DrasticEvade crash Common.dll**; the **NPC brain
> (state graph + personality) does not drive the player ship** and the AI never fires for it. Built on that:
> `core\game\ai.*` (debug `ai ...`) and the **Advanced Autopilot** `modules\autopilot\src\autopilot.*` (debug `ap ...`),
> a FLvibed-side tactical loop in the role of the state graph. The desk research below is kept as written.

Question (user, 17 Oct 2026): can Freelancer's own NPC AI (role behaviours, combat maneuvers, scripted behaviour)
drive the player ship in ways richer than single-target autopilot? Desk research only: no game run, no mod code.
Sources: the annotated HDE Freelancer.exe disassembly (`tools\research\dis.ps1`), the export tables of the test install's
`server.dll` / `common.dll` / `content.dll`, FLSDK + FLHookSDK headers (`research\repos\FLSDK\include\FLCore\Common\AI\`),
ChaosMod (a single-player client mod that already puts the player ship under AI), FLUF `combat_ai`, HDE's mission
scripts and git history, `docs\game\missions\` runbooks.

Legend: **[disasm]** read in Freelancer.exe code, **[exports]** seen in the DLL export/import tables, **[SDK]** from the
community headers (layouts partly guessed by their authors), **[mod]** used by another mod that works in single
player, **[script]** used by the game's own mission scripts, **[untested]** needs the in-game test at the end.

### Short answer
- Yes. The player ship has the same `IBehaviorManager` as every NPC ship (Common.dll); the game itself puts it under
  AI directives all the time: the maneuver bar (goto, dock, formation, free flight), and mission scripts
  (`Act_GiveObjList = Player, ...`: Follow, GotoVec/GotoShip/GotoSpline, Idle, Avoidance) [disasm, script].
- The difference from an NPC is the **state graph**: the player's behaviour manager is created with state graph
  **`PLAYER`**, NPC fighters with `FIGHTER` (also `LEADER`, `ESCORT`, `TRANSPORT`, `GUNBOAT`, `CRUISER`, `NOTHING`,
  `DATA\AI\state_graph.db`) [disasm 0x544834]. The state graph is what turns a pilot personality (evade, buzz, trail,
  strafe, guns, missiles from `pilots_population.ini` / `pilots_story.ini`) into autonomous combat. Directives (one
  maneuver at a time, ordered from outside) work with the PLAYER graph; autonomous role behaviour needs a combat graph.
- Most promising for the controller: **one-shot native maneuvers through the game's own maneuver dispatcher**
  (0x4D8E20), including three the HUD never offers: **Trail** (stay behind the target), **Face** (turn to the target or
  a point) and **Strafe** (attack run). They report to the server like a maneuver-bar click, so mission conditions
  (`Cnd_PlayerManeuver`) still see them, and the player's own input takes over again (USER_CANCEL / free flight).
- Most promising for the test harness: a **game-AI combat bot**: `SubmitDirective` (server.dll) on the player ship for
  scripted flight (goto, follow, dock) right away, and a swap of the player's state graph to `FIGHTER` plus a pilot
  personality for a real NPC dogfighter [untested: the riskiest part, see Risks].

### 1. The AI layers and which apply to the player

| Layer | What | Where | Player ship in single player |
|---|---|---|---|
| **Behaviour manager** `IBehaviorManager` (0x1CC bytes [SDK]) | Per ship. Holds 21 behaviour objects (`behaviourArray` +0x174, one per `pub::AI::OpType`), the current behaviour index (+0xC0), the current directive (+0xC4), its priority (+0xC8), lock flag (+0xBC), enabled-maneuver mask (+0xB8), the steering inputs (direction, throttle, cruise, afterburner, strafe). Runs the active behaviour each frame. | Common.dll; created by `CEqObj::create_behavior_interface(IObjRW*, int stateGraph)`, fetched by `CEqObj::get_behavior_interface()` or the free function `GetBehaviorManager(IObjRW*)` | **Yes, client-side.** Freelancer.exe creates it at 0x544846 when the ship's owner (`[CShip+0xB4]`) is the local player (0x673344), with `pub::StateGraph::get_state_graph("Player", 0)` [disasm]. All player flight goes through it: mouse steering 0x4C7CB0 → `update_current_behavior_direction`; 0x4C7900–0x4C7BA0 wrappers for throttle, cruise, afterburner, strafe, auto level/avoidance (`docs\game\README.md` "Flight"). |
| **Behaviours** (OpType) | `-1` None, 0 NullOp, 1 Buzz, 2 Goto, 3 Trail, 4 Flee, 5 Evade, 6 Idle, 7 Dock, 8 Launch, 9 InstantTradeLane, 10 Formation, 11 LargeShipMove, 12 Cruise, 13 Strafe, 14 Guide, 15 Face, 16 Loot, 17 Follow, 18 DrasticEvade, 19 FreeFlight, 20 Delay [SDK `AIEnums.hpp`] | Common.dll behaviour classes (FLUF hooks Buzz, Evade, Face updates) | **FreeFlight (19) is the player's normal state**: user steering is just input to the FreeFlight behaviour. The client dispatcher uses Goto, Trail, Dock, Formation, Cruise, Strafe, Face, Loot, FreeFlight (table below). |
| **Directives** (`pub::AI::Directive*Op`, base `BaseOp {vtable, OpType op_type, int fireWeapons}`) | An order from outside: "do this behaviour with these parameters". `IBehaviorManager::set_current_directive(const IDirectiveInfo&, const BaseOp*)` applies one; `set_directive_priority`, `lock_maneuvers(bool)`, `enable_maneuver(int,bool)`, `cancel_behavior(CancelRequestType)`, `external_player_evaluate(int op)` (2 = maneuver not possible now, used to grey the maneuver bar) | Common.dll (exports); server-side wrapper `pub::AI::SubmitDirective(uint shipId, BaseOp*)` in server.dll, which itself imports `GetBehaviorManager` + `set_current_directive` [exports] | **Yes.** The client's maneuver dispatcher calls `set_current_directive` on the player's manager directly [disasm]; mission scripts and ChaosMod call `pub::AI::SubmitDirective(playerShipId, op)` [script, mod]. |
| **ObjLists** (mission scripts) | A queue of directives in `DATA\MISSIONS\Mxx\*.ini`: `GotoVec` (195 uses), `GotoShip` (145), `StayInRange`, `BreakFormation`, `SetPriority` (`ALWAYS_EXECUTE`), `Follow` (72), `MakeNewFormation`, `Avoidance`, `Delay`, `Dock`, `GotoSpline`, `FollowPlayer`, `StayOutOfRange`, `Idle`, `SetLifeTime` | Content.dll, `Act_GiveObjList = <ship>, <objlist>`; `Act_PobjIdle` = Idle on the player | **Yes, by design.** Examples: M02 `follow_king` (Follow King 1500 m, avoidance off), `stop_player` (Idle); M10 `follow_von_claussen_tight` (`SetPriority = ALWAYS_EXECUTE`, `Follow = Von_Claussen, 3000, 30, -5, 20`), M01b `King_and_Player_goto_gmg_patrol` (GotoVec). Mission actions `LockManeuvers true/false` lock the maneuver bar (e.g. during lane rides). |
| **Personality** (`pub::AI::Personality`, ~0x3F0 bytes of sub-structs) | Combat style: EvadeDodge, EvadeBreak, BuzzHeadToward, BuzzPassBy, Trail, Strafe, EngineKill, Repair, Gun, Mine, Missile, DamageReaction, MissileReaction, Countermeasure, Formation, Job (target preferences). Loaded per `[Pilot]` from `pilots_population.ini` (64) / `pilots_story.ini` (255) with `*_id` references to the style blocks | Set with `pub::AI::SubmitState(shipId, SetPersonalityParams*)` {BaseOp, int stateGraph, ContentCallback*, DirectiveCallback*, bool stateId, Personality} [SDK, mod: ChaosMod spawns NPCs this way]; `IBehaviorManager::get_personality` / `set_personality` | **Exists but is mostly idle on the player**: the PLAYER state graph does not choose combat behaviours by itself (inference: the player ship never evades on its own). |
| **State graph** | Table: situation → weighted choice of behaviours (switch ratios +0x10, `BehaviorSwitchRatios[21]`). Decides *when* to buzz, trail, evade, flee. | `DATA\AI\state_graph.db` (22.7 KB); `pub::StateGraph::get_state_graph(const char*, Type)` (Common.dll), `IBehaviorManager::set_state_graph(int, bool)`, `refresh_state_graph()`; `pub::AI::get_state_graph_id(shipId)` | **PLAYER graph** on the player [disasm]. Swapping it is the step from "directive" to "NPC brain" [untested]. |
| **Target / job selection** | Who to attack: `TargetManager::submit_forced_target`, `pub::AI::submit_forced_target(ship, target)` / `remove_forced_target`, `set_player_enemy_clamp` (missions' `PlayerEnemyClamp`), Job struct in the personality | server.dll / Common.dll | The player picks targets himself (`docs\game\README.md` "Targets"). An AI-driven player ship would need a forced target or the server's NPC scanner [untested]. |

Client vs server in single player: the game runs server.dll in-process. NPC AI is decided server-side (server.dll
calls the same Common.dll behaviour managers through `GetBehaviorManager`); the player ship is simulated by the
client, its behaviour manager is created by Freelancer.exe. `pub::AI::SubmitDirective(playerShipId, ...)` still
reaches it (mission scripts, ChaosMod "Assuming Direct Control" passes the client `CShip::id`) — how server.dll finds
the client's manager was not traced [mod, script]. Directives applied directly on the client manager
(`set_current_directive`) are **not** seen by the server unless the client also sends `IServer::SetManeuver`
(next section).

### 2. Native ways to give the player ship a behaviour

#### 2a. The game's own player-maneuver dispatcher (best for the controller) [disasm]
`bool __thiscall PlayerManeuvers::Execute(int opType, bool flag)` at **0x4D8E20** (`ret 8`), `this = *(void**)0x674A58`
(0x463EE5 calls it that way). It reads the player ship (0x54BAF0 → CShip, class bits 0x503), its behaviour manager,
the ship's current target (`CShip::get_target`), builds the directive, calls `set_current_directive`, then tells the
server: `IServer vt[0x108] = SetManeuver(client 0x673344, XSetManeuver{shipFrom, targetId, opType})` (0x4D93AC; slot
matches FLHookSDK `IServerImpl::SetManeuver`), which is what mission conditions such as `Cnd_PlayerManeuver formation
transport1` react to.

| opType | Directive built | Needs a target | Notes |
|---|---|---|---|
| -1, 19 FreeFlight | none (IDirectiveInfo op 19, op NULL) | no | then 0x4C7950 = `reset_current_behavior_direction` (no turn left over). This is the "cancel autopilot" path. |
| 2 Goto | `DirectiveGotoOp`, gotoType 0 = ship | optional (what it refuses: below) | target: range by target type (100 m for type 0x200, 750 m for trade-lane rings 0x80, else type-dependent constants); **no target: gotoType 1 = a point straight ahead** (ship position + forward × const), range 500 m |
| 3 Trail | `DirectiveTrailOp` on the target, distance from `this+0x3AC` | yes | USER_MANEUVER_TRAIL_CLOSER / _FARTHER (handled at 0x4D800F / 0x4D804E while Trail is active) change the distance via 0x4C78D0 |
| 7 Dock | `DirectiveDockOp` on the target | yes | the normal dock autopilot (verified path, `Start-FLDock`) |
| 10 Formation | flag 1: `DirectiveFormationOp`; flag 0: watch the target (`this+0x390`) and send a formation **request** | yes (flag 0) | the reply comes back through 0x4D9410 (arg 1 = reply, 0 = accepted → `Execute(10, true)`) |
| 12 Cruise, 16 Loot | none (op NULL) | no | |
| 13 Strafe | `DirectiveStrafeOp` on the target | yes | an NPC attack-run behaviour; not on any player key by default |
| 15 Face | `DirectiveFaceOp` on the target, or a point ahead if none | no | turn to face |
| 1 Buzz, 4 Flee, 5 Evade, 6 Idle, 8, 9, 11, 14, 17 Follow, 18 DrasticEvade, 20 | **no directive** (jump to the end: only the SetManeuver report) | — | e.g. `USER_MANEUVER_CORKSCREW_EVADE` calls `Execute(5)` (0x4D808D) and therefore does nothing locally: a cut feature |

How the keys reach it [disasm]: the player command handler (switch at 0x4D7FF5 on command − 4) maps
`USER_MANEUVER_TRAIL, _EVADE, _DOCK, _GOTO, _FACE, _DRASTIC_EVADE, _FORMATION, _STRAFE, _FREE_FLIGHT` to 0x4D83D1,
which looks the command up in the **four maneuver-bar slots** (records of 0x148 bytes, +0x134 command id, +0x138
op type) and calls 0x4D9470 with the slot: `external_player_evaluate(op)` → 2 = not possible, else `Execute(op, 0)`.
**When a Goto is refused** (Common.dll 0x62FDA60 behind that call) [disasm, not tried in game]: no target = allowed; refused when the player's ship or the
target is in a trade lane, when a target SHIP's running behaviour is 8 (trade lane), 14 (guide) or 17 (follow), and when the target moves faster than 5 m/s
(its speed squared over 25.0; loot exempt). No test of distance or attitude. The bar's grey picture, a click and the key all go by it; a refused press does
nothing, without a word. Ours ask the same call (`core\game\maneuverbar.h`), never a copy of the rule.
So a maneuver key only works if the HUD bar currently has that slot (vanilla: free flight, goto, dock, formation).
`USER_CANCEL` (0x4D81D9 → 0x4D8216) switches any running maneuver back to FreeFlight (19). Calling **0x4D8E20
directly** bypasses the bar lookup: Trail, Face and Strafe become usable although the HUD has no button for them
[untested]. The controller's LB+A (goto) / LB+B (formation) / A (dock) already use the bar commands.

#### 2b. Server-side directive, any parameters [exports, mod, script]
`pub::AI::SubmitDirective(uint shipId, pub::AI::BaseOp*)` — server.dll
`?SubmitDirective@AI@pub@@YA?AW4OP_RTYPE@12@IPAVBaseOp@12@@Z`. Construct the op with its Common.dll constructor
(exported, e.g. `??0DirectiveGotoOp@AI@pub@@QAE@XZ`, which Freelancer.exe imports at 0x5C6520) so the vtable and
defaults are right, then fill the fields:
- **Goto** [SDK, ChaosMod]: `gotoType` (0 ship, 1 vector, 2 spline), `pos`, `targetId`, `spline[4]`, `range`,
  `thrust` (0–100, −1 = max), `shipMoves`/`shipMoves2` = true, `goToCruise` xor `goToNoCruise`, x60 200, x64 500.
  ChaosMod: `range 500, targetId = nearest dockable solar, shipMoves = shipMoves2 = true, gotoType 0, goToCruise`.
- **Follow** [SDK, ChaosMod on NPCs; M02/M10 on the player]: `followSpaceObj`, `maxDistance`, `offset` (formation
  offset, Vector), `dunno2` 400. Mission form: `Follow = <ship>, maxDistance, x, y, z[, ?]`.
- **Dock** [SDK, ChaosMod on the player]: `DockSpaceObj`, x14 0xbb83, x18 −1, x20 200, x24 500.
- **Idle** (`DirectiveIdleOp`, no fields) = `Act_PobjIdle`: stops the current maneuver. HDE commit c3c68fd (M08) adds
  `Act_PobjIdle` exactly to "break the player's flight" (waypoint + cruise) "and await the next orders" [script].
- **Cancel** (`DirectiveCancelOp`), **Delay** (`DelayTime`), **Trail**, **InstantTradelane** (`ringFrom`, `ringTo`,
  3750), **Launch**, **Evade / DrasticEvade / Strafe / Face / Formation / Guide / Ram / TractorBeam** (layouts unknown
  in the SDK: use the exported constructor and leave the defaults, or read the client dispatcher, which fills Trail,
  Strafe, Face from the target id at op+0xC).
- `pub::AI::lock_maneuvers(ship, bool)`, `set_directive_priority(ship, prio)`, `enable_maneuver(ship, op, bool)`,
  `submit_forced_target(ship, target)` / `remove_forced_target`, `update_formation_state`, `get_behavior_id(ship)`
  (current OpType) are server.dll exports too.

#### 2c. NPC brain on the player ship (state graph + personality) [SDK, mod on NPCs, untested on the player]
`pub::AI::SetPersonalityParams p;` (exported ctor) → `p.personality` = a pilot's personality (read the `[Pilot]` and
style blocks as ChaosMod's `PersonalityHelper` does, or `IBehaviorManager::get_personality` from an NPC),
`p.stateGraph = pub::StateGraph::get_state_graph("FIGHTER", TYPE_STANDARD)`, `p.stateId = true`;
`pub::AI::SubmitState(playerShipId, &p)`. Alternative on the client manager: `set_personality` +
`set_state_graph(get_state_graph("FIGHTER", 0), true)` + `refresh_state_graph()`. Restore with the `"Player"` graph.
This is the only route to the NPC combat maneuvers as *autonomous* behaviour (evade dodge/break, buzz pass-by,
trail, strafe, engine kill, missile/mine/countermeasure use by the personality's timing). Whether the PLAYER-owned
ship then picks targets and fires on its own is unknown (target choice is server-side scanner/job logic;
`submit_forced_target` is the fallback).

#### 2d. Not recommended
- Writing the behaviour manager's fields (ChaosMod "Sleepy Player" pokes the FreeFlight steering vector at
  manager+292): the controller already steers through 0x4C7CB0 natively.
- Calling `set_current_directive` directly on the client manager for maneuvers the dispatcher already builds: the
  server is not told (no `SetManeuver`), so mission conditions and the HUD maneuver state can disagree.

### 3. Risks and how to hand control back

| Risk | Detail | Mitigation |
|---|---|---|
| Fighting the player's input | A steer reaches the directive's `set_direction`: **a point goto then flies straight on the nose, a zero steer too** (+0x2EA, till the next directive; an object's: zero clears it; `common_gotobehavior.cpp`; verified 4 Dec 2026, `press_drive\unit17e_steerprobe7_i88`). Stick cancelling one: unknown | Decide in the controller: any firm stick/throttle input → `Execute(19)` (FreeFlight), exactly what USER_CANCEL does. Never re-issue a maneuver the player cancelled. |
| Stuck states | `LockManeuvers true` (lane rides, convoys) and `SetPriority = ALWAYS_EXECUTE` ObjLists (M10 Bruchsal follow) are the mission's own locks; a mod directive could override a mission directive or be overridden; `Act_PobjIdle` without a visible un-idle (M01a/M01b/M02 runbooks: "Uncertain") | Read `get_current_directive()->op`, `bLockManeuvers` (+0xBC) and the priority (+0xC8) before acting; **never submit anything while a mission directive with priority or a lock is active**, or during cutscenes/lane rides/docking (`IsPlayerInCutscene`, `is_using_tradelane`, `is_launching`, `is_jumping`). Hand back with FreeFlight (19), not Cancel, so the player ends in the state the game expects. |
| Mission scripts | Conditions like `Cnd_PlayerManeuver` need the server report; scripts that `GiveObjList` the player expect their directive to stay | Use 0x4D8E20 (reports `SetManeuver`) for player-facing maneuvers; keep mod directives out of missions entirely unless the user asks (assist modes off while a mission ObjList is active). |
| State graph swap | The player ship as FIGHTER may keep NPC behaviour after a load/death/system change, may react to the HUD/target code differently, may not fire (player weapons are client-fired) | Harness only. Restore `"Player"` on every exit path (bot off, death event, mode change); test on the free-roam saves only; close the game after. |
| Struct layouts | Only Goto/Follow/Dock/Trail/InstantTradelane/Launch fields are known [SDK]; the rest are byte blobs | Always use the exported constructors; leave unknown fields at their defaults; prefer 0x4D8E20, which fills them itself. |
| Hot reload | Ops have vtables in Common.dll (fine), but a directive holding pointers into FLvibedLogic.dll (callbacks) would dangle after `reload` | No callbacks from the logic DLL; callbacks only in the host. |

### 4. What is feasible

#### Controller module (assistive, opt-in, never against the stick)
Ranked by value for a casual pad player who loves gimbal aim:
1. **Trail target** (op 3 via 0x4D8E20): one button, the ship stays on the selected target's six at the trail
   distance; the player only fires (gimbal aim keeps working). D-pad up/down while trailing = closer/farther (the
   game's own TRAIL_CLOSER/FARTHER). Cancelled by any firm stick input or the same button. This is the most "NPC
   combat maneuver" the game offers the player without touching the state graph. Low risk: the game's own code path.
2. **Face target / face point** (op 15): snap-to-face for turrets, docking alignment, or "look at objective".
3. **Strafe run** (op 13): an NPC attack pass on the target (for larger targets), cancelled by input.
4. Goto with no target = "cruise straight ahead" (already reachable via the bar's goto with no target).
5. An "escort/follow" assist (Follow directive on a friendly, e.g. wingman in free roam) via `SubmitDirective`:
   only outside missions; useful for long cruises.
Not recommended for the controller: Evade/DrasticEvade/Buzz on the player (cut features, no client path), or the
FIGHTER state graph (that is auto-steer).

#### Test harness
- **Now (low risk):** native goto/follow/dock/formation by `SubmitDirective` or 0x4D8E20 replace hand-steering in
  runbooks (M01a step "Harness gap: flying to a position or object"). The parallel session builds these in `flctl.ps1`;
  the dispatcher/direct-op details above are for that work.
- **Game-AI combat bot:** `bot npc <pilot>`: state graph FIGHTER + a pilot personality from `pilots_population.ini`
  (e.g. `light_fighter_default`) + `submit_forced_target` on the hostile target. If it works, it fights exactly like
  an NPC of that rank (evades, buzzes, uses missiles per the personality), which is a better "realistic opponent
  behaviour on our side" reference than the mod-side bot, and it frees the bot from aim code. The mod-side `bot
  fight` stays the reference for the pad pipeline (it drives the real input path; the NPC bot bypasses it).
- Middle ground if the swap fails: a mod-side state machine that issues native directives in a loop (Trail while
  far / Strafe when closing / Goto a point to break off), with the controller's own fire logic.

### 5. In-game test plan (run later, when the test install is free)
Prerequisites: debug commands in src\impl\debug.cpp (logic only, hot-reloadable) — `ai state` (current op
`get_current_directive()->op`, behaviour index +0xC0, lock +0xBC, priority +0xC8, state graph id), `ai man <op> [0|1]`
(calls 0x4D8E20 with `this = *(void**)0x674A58`), `ai dir <goto|follow|dock|idle|cancel> <id|x y z> [range]`
(server.dll `SubmitDirective` with exported constructors), `ai graph <name>` / `ai personality <pilot>` (2c),
`ai target <id>` (`submit_forced_target`). Save: `SaveC702` (free roam in space near Manhattan, traffic). Drive with
`Wait-FLUntil` on `ai state` / `ship`; no fixed delays; close the game at the end.

1. **Baseline:** `ai state` in free flight → op 19 (FreeFlight), state graph = PLAYER id. Press the bar's goto on a
   target (`Set-FLTarget`, USER_MANEUVER_GOTO) → op 2; USER_CANCEL → 19.
2. **Trail (op 3):** target a friendly police ship, `ai man 3` → op 3, distance to the target converges and holds
   (`Get-FLContacts`); TRAIL_CLOSER/FARTHER change it; stick input: does the directive survive, blend or cancel?
   (decides the controller's cancel rule); `ai man 19` returns control.
3. **Face (15) / Strafe (13):** same, with a station (face) and a hostile fighter after `Start-FLCombatTest` (strafe).
   Check that `Execute(5)` (corkscrew evade) really does nothing.
4. **Server directives:** `ai dir goto <Manhattan ring id> 500` (ChaosMod parameters) → op 2, arrives;
   `ai dir follow <npc id>` → op 17, follows with the offset; `ai dir idle` → stops (the HDE "full stop");
   after each, stick input and `ai man 19` hand back.
5. **Mission safety:** on an M02 save during `follow_king` (runbook M02) read `ai state` only: op 17, priority and lock
   values = the pattern the controller must leave alone.
6. **NPC brain (2c):** `Start-FLCombatTest`, `ai personality light_fighter_default`, `ai graph FIGHTER`,
   `ai target <hostile>`: does the ship maneuver on its own (evade on damage, buzz, trail)? does it fire? Then
   `ai graph Player` and verify normal flight, also after a death (`selfdestruct`) and a reload. Record kills/min for
   comparison with `bot fight` (3–4/min).
Add every verified fact to `docs\game\README.md` (a new "AI / behaviour manager" section) and update this file.

## Hostile NPCs: how they decide, why they can stall, what a difficulty system could pull
Status: current
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 34 watched-path commits: the module split P0-P11e (moves, comments, map rows) (the NPC module, 68dc8f32), 07ac7595 the recorder; no real stall recorded yet, issue 3 open; D2-D4 still the maintainer's), HDE 0.7.1 (the test install), upstream HDE main c0c70a1924, FLSharp 0.9.x
Watch: core/game/ai.cpp, core/game/spawn.cpp, modules/npc/src, modules/controller/src/host/main.cpp, docs/game/README.md
See also: `docs\game\ai.md` (can the game's AI fly the player's ship)

Why: GitHub issue 3 (two players) and the maintainer (4 Nov 2026): enemies sometimes sit at 0 speed, seen at the start of M01's
Donau fight, not every run. The maintainer's scope: **declining a fight the NPC judges too tough is expected game behaviour; the
bug is a stall.** The maintainer also sees an avenue to dynamic difficulty, scope undefined. Raw notes, tables and sources:
`research\evidence\npc_ai_2026-11-04\` (`mechanics.md`, `community_and_dda.md`, `hde_upstream.md`, `footage_baseline.md`,
`idle_fights.tsv`, `toughness.tsv`, `stalls_fights.tsv`, `stalls_donau.tsv`). Standing of each claim: in those files.

### The stall: state of the hunt
**Not reproduced, cause not found.** A stall = a hostile ship moving under 2 m across 3 s or more, sampled at 2 Hz by debug
`track`. Positive control: pausing the game flagged all three test ships; running it flagged none.

| Test | Runs | Stalls |
|---|---|---|
| M01a from Save7e1c through the Order fight, autopilot flying, dev build f2cede02 | 7 | 0 |
| Six pirates d5, autopilot fighting, kills leaving loot | 6 | 0 |
| Three pirates, idle player, pad and keyboard (flat range only) | 2 + 12 | 0-6 % of samples, no freeze |

Seven clean Donau runs still allow a rate up to about a third (95 %). None of them is a human or an idle player.

**Ruled out for the Donau fight:** the loot freeze below: Order fighters use `story_job_fighter_a`, `loot_preference =
LT_NONE`. **Ruled out as a cause of the stall in general:** HDE data (0 of 301 population pilot sections differ from vanilla,
`state_graph.db` identical, no hull / weapon / shield stat changes, M01A's Order sections equal), upstream HDE and FLSharp
(all issues, PRs and commits since 0.7.1: no NPC stall, no AI change), and FLvibed writes to NPC state in default play (none
found: `hooks` are client side or pass-through observers; the Evade guard installs only for the autopilot's `dodge 2`).

**Open leads, best first:**
1. **Donau script order** (`hde_upstream.md`, not proven): `ol_order_donau_dead` has BreakFormation after StayInRange, the
   reverse of the other lists, and goes to `badboys` 2 s after the Donau's first hit, whose time depends on the AI: the one
   run-to-run variable found. A wingman broken off without a list would idle. Also `o_hostile4/5` exist only in the first of
   two `badboys` definitions. Settled by logging each fighter's directive.
2. **The loot freeze, for ordinary fights** (the GitHub report): stock Common.dll bug, an NPC trying to tractor loot it cannot
   take stands still until the loot goes. adoxa's Check Loot Volume patches it (Common.dll 0x62CE8E8, 0x62CE9D9; Crossfire
   and Discovery load it). HDE, upstream included, does not. 31 of 51 job blocks loot. Not reproduced here: the fights above
   kept every NPC busy with the player; the test wants a looting NPC free of targets beside oversize loot.
3. **Frame rate:** the project's own data shows step-dependent physics (`tools\test\research.md`); untested for stalls.

**The stall recorder is built** (`modules\npc\src\stallrec.*`, rule `stallwatch.h`, setting `npc_stall_log`, on by default,
read only): a hostile within 6 km that stays within 2 m for 3 s of game time gets a record in `EXE\FLvibed_npc_stalls.log`: its
running behaviour, job, target, neighbours with their behaviours, loot within 2.5 km, objective, device, fps, then how it
ended. It tells the leads apart: `op=loot` is lead 2, a formation wingman with no running behaviour lead 1. Proven on a live
NPC by `stalls hold` (the sample held, not the ship: a brain overrides `ai` directives). Up to 200 records a session.

**Next:** a record from a real session; Donau runs with an idle player; the loot test.

### How NPCs decide
- **Scene test (verified in game 4 Nov 2026, `toughness.tsv`):** an NPC computes hostile / (own + hostile) from ranks and commits
  to no target above its job's `scene_toughness_threshold`: EASIEST 0.15, EASY 0.35, EQUAL 0.65, HARD 0.85, HARDEST 1.0. An
  NPC's rank is its template level; **the player's is wealth** through `PTough.ini` (rank 25 at about 433k, 40 at 3.13M). A
  lone HARD pirate: 1,000 credits, engages at every level; 500k, from level 5; 5M, at 8 (level 7 untested). It keeps flying
  when it declines. Story jobs are all HARDEST. So the game goes easier on the rich, a hidden difficulty running backwards.
- **Enemy clamp:** about two NPCs attack the player at once (`PlayerEnemyClamp` 2,2, global); story scripts set it per scene.
- **Flee:** hull under 10-20 % (fighters) to 75 % (traders), a fleeing leader, no weapons.
- **Skill is not level:** pilot tier is mixed at every level. Level picks the template, so hull, shield and guns, and its rank.
- **Weak by design:** gun cone median 5 degrees, fire duty 44-80 %, most missiles every 60 s, NPC shields regenerate 1/s
  against the player's 13-96/s, no countermeasures. `constants.ini` has no difficulty key.
- **Damage is not the weak spot:** idle players died in 7-21 s in 10 of 12 spawned fights (HARDEST job, one run per case,
  pad and keyboard alike). A moving player is another matter: not measured.

### Why fights can still feel easy with FLvibed (nothing here is a stall)
Pad only: `aim_mode` 1 snaps the reticle onto the selected hostile's lead anywhere on screen; a test bot was on target 25-28 s
of 45 with it, 6 with stick and assists, 1 with neither (`..\..\modules\controller\docs\FLIGHT_AIM.md`; no human data). Both devices:
HUD 2's cues and alerts. Footage (the maintainer's 2020 playthrough, runner, autopilot runs; M01a, M02): levels, hull and shields read the same,
damage intake about equal, no NPC holding still in any era, but no pad play is recorded and no run compares mod on and off.

### Dynamic difficulty: what the research supports
Not designed: the maintainer has set no scope. Community: no plugin adjusts skill during a fight. Match Player, Post Story Diff and
Match Job act at spawn or on the job board, and none ships with HDE.
- **Levers, most native first:** encounter level and density (system ini, or adoxa's Content.dll hook), the enemy clamp (live),
  a live pilot override (`core\game\ai.cpp`), spawn level or rank, the job's threshold, template or loadout. Avoid damage
  multipliers: they are symmetric with the player.
- **Signal:** a short window of recent combat outcomes, never worth or level. Elite Dangerous made the same move to combat rank.
- **Rules from other games:** change at encounter boundaries, never mid-fight (God Hand); zone bands and caps, not matching
  the player (Skyrim, Everspace 2); pacing levers before stat changes; leave scripted story ships alone; off in timed
  categories, and log every change, because hidden rank becomes a route step (RE4, shmups) and would void par and splits;
  optional and disclosed, default vanilla, separate knobs (Celeste, Hades); higher pay for harder play; in multiplayer
  server-side, per group, at spawn or not at all.
- **Project conflict:** `docs\design\modules.md` says hooks never change game logic; difficulty does, so it needs the maintainer's word and its own
  opt-in module.
