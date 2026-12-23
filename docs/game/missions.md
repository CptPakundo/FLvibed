# Missions: saves, the live trigger table, mission scripts and strings, the story

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Saves*: Writing a save natively · Act_NagDistTowards · The load screen lists at most 256 saves · Visit record: what the player has been exposed to · The HUD's target distance is a surface distance, clamped...
- *The live trigger table*: Root · Server.dll's controller list · Mission object · Signatures · The live list = the save's list, exactly · A load restarts every saved condition · Activation fired nothing at once on SaveS182 · Condition vtables
- *Missions, strings, saves*: A "Destroy ..." objective need not end on its kill · MissionMessageType, corrected · Objective entries · The client's copy of the objectives and save loads · Marks · Job board offers · What a job pays · Story progression by net worth · Cutscene lengths
- *Freelancer story catalogue*: Macro: the arc in one paragraph · Themes and structure · Three acts by place · Mission intents shift · Rewards track the tone · Running jokes · Accept / decline loop · Characters · Micro: missions · M01a · M01b · M02 · M03 · M04 · M05 · M06 · M07 · M08 · M09 · M10 · M11 · M12 · M13 · The world around the story · News · Rumours · Subtitle gaps
- *How a story script runs*

## Saves
*Verified in game 17 Oct 2026.*
- **Writing a save natively (18 Oct 2026):** server.dll `?Save@pub@@YAHII@Z` `pub::Save(client, ids)` - what missions'
  `Act_Save` calls (Content.dll imports it; FLvibed logs `mission-save ids=`); the game picks the file name (SaveXXXX,
  hex) and describes it by string `ids`. Returns 0. Also `?SaveGame@IServerImpl@@UAEXABUCHARACTER_ID@@PBGI@Z` (the
  save menu's path, not used). **A save made mid-mission restores the story mission at that point** (position,
  objective, its ships respawned), not at the last checkpoint. Names outside the hex pattern (`SaveS204.fl`) are listed
  and load normally. **But not every moment loads true** (session 11, 24 Oct 2026, M12): a save written while the story
  waits (at rest before a banner) does; one written **at** a trigger's moment (a generator's kill) loads stuck on the old
  objective with the target gone; and after any mid-mission load the objective reads "Awaiting" until the script sets
  the next one. The file lists the live triggers (`[TriggerSave] trigger = <CreateID>` + their condition state; read at
  run time by `mission::LiveTriggers`, "The live trigger table" below - a load restarts every saved timer). A native
  save in flight costs ~120 ms of the harness's wall time, the game drawing on (~150-190 fps: no stall).
  **A load re-sends the saved marks of every object that exists, and drops the mission solars the save did not keep**
  (observed in game 30 Oct 2026, MARKS-LOAD probe, `research\experience\runs\marksload_probe_2026-10-30\`: the
  re-marks and the missing generators below; the mechanism decompiled, not verified in game: Content.dll in Ghidra,
  `research\evidence\saves\marks_load_facts.md`). The save's `[MarkObj]` is a
  list of nicknames (the mission's `std::list` at mission +0x144, size +0x148, node +0xC the name; [MsnSolarSave]
  +0x138, [Invulnerables] +0x150, [Decloaked] +0x15C the same shape); the load reads it back and sends no mark by
  itself - a mark goes out when an object of that name is created (the mission message 0x1010 for ships, the solar
  spawner after CreateSolar), so a name with no object stays silent. SaveS418 (M02 "Destroy the Enemy Rogues"): King
  and three rogues re-marked 40-60 ms after the objective; SaveS416 (M09 "Destroy the Generators", `[MarkObj]` = Ozu,
  7 fighters, generator_1..4): only Ozu (id 15). **A spawned [MsnSolar] is saved ([MsnSolarSave], re-created at the
  load) only when its `system =` is the player's system at the save** (the writer FUN_06f130b0 compares def +0x450 with
  the player's system and needs the spawned flag def +4; decompiled; data check: all 33 `solar_name` lines of the
  catalogue's saves have a `system =` equal to the save's system, 0 against). A definition without the key never
  matches (def +0x450's default is unread - inferred from the saves: M09's S400 / S402 / S416, made with the generators
  up, have no [MsnSolarSave]). Without the key - M09 generator_1..4 and tekagi_defense_wing_battleship1 (Musashi);
  by the same rule, data only, not tried in game: M07 sluthammer1 and rh_battleship_force_wing2, M03 harmony and
  nav_buoy0..4 - or with another system (M05 rh_battleship `system = bw01`, fought in Br03; data only) the solar is not
  saved: after S416's load the 4 generator ids (CreateID of the nickname: generator_1 = 2936703366) are listed nowhere
  (`objobj` 0, no `spawn-solar`), while first_generator_dies / last_generator_dies stay armed - the step cannot finish
  from such a save (a player's own load should meet the same - inferred, no player-path run; the game's own, FLvibed
  changes no game logic). A mission's key save brings them
  back by its own script (M09 `key_save_at_ryuku`, Cnd_SpaceEnter Ku07, spawns them again). The controller's forgetting
  at the load (d488fbd) loses nothing: the re-sent marks come after it. The harness marks a save unfit at once when a
  marked mission solar it would not keep is up (`tools\test\harness\missions\Leg.ps1` LostSolars). A save during a step
  that is "Awaiting" (21660) loads story-unfit too (S404 / S405 / S417). **`GetInvincible` during M02 "Follow Ashcroft"** (30 Oct 2026,
  `look_log`): Ashcroft reads (0, 1, 0.50) - first flag 0, second 1, floor 0.50 - both after loading SaveS419 and live in
  a full leg (M02-look0c, 19:46:13 and again at "Destroy Ashcroft's Ship"), although `start_stage4_attack` sets
  `Act_Invulnerable = Ashcroft, true, true, 0.5`: the load changes nothing. **No 0.5 hull floor against the player**
  (verified in game 30 Oct 2026, LOOK L2 probe, `research\experience\runs\look2probe\`: SaveS419, the ship put beside
  him by console `pos`, the autopilot's combat mode on him): during "Follow Ashcroft" (22262) his hull fell under our
  fire (1.000 -> 0.986 before the destroy banner, ~83 s into the probe; 0.972 / 0.967 just after it; King's and the police's attacks never moved it in the A runs: 1.00 at the destroy banner); after
  "Destroy Ashcroft's Ship" (22263) it went 0.926 -> 0.609 -> 0.519 -> 0.433 and he died (pod, `ashcroft_dead`) with
  `GetInvincible` still (0, 1, 0.500) - and no script line between the two steps touches his invulnerability (m02.ini
  1612 is the only `Act_Invulnerable` on him). So the floor of `Act_Invulnerable = <ship>, true, true, f` does not stop
  the player's damage (inferred, not read in the code: the second `true` reads back as the 1 and means player damage
  allowed); NPC damage left him at 1.00.
  **`GetInvincible`'s outputs, read in the code** (19 Nov 2026, Freelancer-Decomp `server_pub.cpp:3312-3334` SetInvincible
  .text:06cf8700, `:3727-3740` GetInvincible .text:06cf88a0, `server_gameobject.cpp:803-820` the damage clamp .text:06ceed45,
  `:840-849` is_damage_blocked .text:06cef0b0, `server_gameobject.h:90-95`): `Act_Invulnerable = <ship>, a, b, f` stores
  player-damage-blocked = a && !b (byte +0x39), other-damage-blocked = a (+0x38), f (+0x3c; a = false stores 0 / 0 / 1.0);
  GetInvincible returns them in that order. f is the share of max hull that may still be LOST: the hull floor is 1 - f
  (crossing it clamps onto it, already under it takes nothing). Damage with an inflictor owner (the player's) tests the
  first byte. So Ashcroft's (0, 1, 0.5) is "true, true" (player damage allowed, the reading above); M02's / M04's escorts
  `true, false, 0.9` floor at 0.10; M04's cruisers `true, false, 0.4` (m04.ini:3066-3068) at 0.60; a script with no 4th
  argument (m01a.ini:1240) stores 0, a floor of 1.0 (no damage at all). FLvibed: `space::InvincibleHullFloor`.
  Verified in game 19 Nov 2026 (`tests\game\invincible_floor.ps1`, run `research\experience\runs\invfloor\20261119_060958`,
  BC46 Save44a6.fl = key_save_station_attack): the three cruisers read (1, 1, 0.400), Juni (1, 1, 0.900); station_cruiser1
  under the player's fire stopped at exactly 0.600 for 46 s, until `fighter_attack_init` (m04.ini:3464-3465, the step's
  end) lifted cruisers 1 and 2 (it read 0, 0, 1.0 at hull 0.598 and then fell to 0.57); cruiser 3 is never lifted.
  The same on the player's own ship (lane halo, the reticle prototype's round 7, 19 Nov 2026, reticle round 7; its test verb
  `hud2 proto86 floor 0.10` = SetInvincible(player, true, false, 0.90)): read back (1, 1, 0.900), the hull fell under
  real fire to 0.10 and stayed there while the ship burned, in both runs: a way to hold a burning hull for a test.
  **The god-mode flag is read once, at the login** (read in the code 21 Nov 2026): `exe::GodMode` (0x67ECC0, the command
  line's `-g`) has two references, its write in the command-line parse (0x5B2D3C) and one read in CLoginMgr::Login
  (0x5AA5FD in 0x5AA510; Freelancer-Decomp `src\freelancer\Client\login_mgr.cpp:844-846`), which sends the server
  ReqDifficultyScale(0) under it, else the value of performance-option slot 6 (single player only). So it takes every
  damage away from the next login on (round 7 saw it "from the load on") and has no floor: it cannot hold a hull at a
  share. Set while flying, it changes nothing until the next login: a `godmode off` after a load with it on left the
  player undamaged for the whole session (reticle round 15 capture: 4 pirates, 55 s, no loss). The server side
  (Freelancer-Decomp `Server\IServerImpl.cpp:2607-2622`): ReqDifficultyScale (IServer vtable +0x15C, Server.dll
  0x06D45A90) is single player only, clamps to 0..2 and stores the player record's +0x3C4, by which
  `server_gameobject.cpp:3450-3751` multiply every damage to the player; the Options screen sends it mid-session when
  the difficulty changes (`nn_preferences.cpp:2311-2321`). FLvibed's `godmode on|off` sends the login's own request at
  once (`PerfOptionSlot(6)`, 0x5B3510), the main menu included.
  **The difficulty** is that one option, DIFFICULTY_SCALE in PerfOptions.ini (the Options slider's God Mode 0, Easy 0.5,
  Average 1, Hard 1.5), and **the game applies it on every way into play measured** (19 Dec 2026, bench worlds, the
  server's record read after each step; HD Edition with 0.50 in the file: at the main menu after the start, a load from it,
  a load from inside a game, quit to the main menu and a load again, a new game's opening scene, all 0.50; the original 1.1
  with 1.50: menu and load 1.50). The login is made once, as the main menu comes up (its Init 0x573860 -> 0x5739C0 ->
  Login), so a load from the main menu makes none of its own and keeps what that login sent; a load from inside a game shuts
  the server down and logs in again (0x5B2A30). The record's 1.00 seen at the main menu on 21 Nov 2026 was the option's own
  value there, not a forgotten setting: only the god-mode flag, set after the login and without the request, was missed by the
  load that followed. Not measured: a death's reload, the way back from multiplayer (both log in again, read in the code).
  FLvibed keeps no difficulty of its own; `core\game\difficulty.h` sets the game's option and sends the game's request, for a
  New Game menu. In single player the client's IServer is rpclocal.dll's proxy (Freelancer-Decomp
  `rpclocal\rpclocal.cpp:1048-1052`): the request is a packet, and the server's record (+0x3C4 of the 0x418-byte
  PlayerData, base [0x06D90260], Server.dll 0x06D45AB5-0x06D4ED72) holds it a frame or so later. **Verified in game 21 Nov 2026** (`tests\game\godmode_damage.ps1`, instance 5,
  SaveC702, 4 `fc_lr_pi_fighter_d1` at 300 m; run `research\experience\runs\godmode_damage\20261121_133801`, audit
  the no-damage fix): on + load: 13 game hit reports, shield and hull 1.00; `godmode off` flying (scale 1.00 sent): first loss
  0.36 s later, shield 1.00 -> 0.76 under 14 reports in 2.4 s; `godmode on` flying (0 sent): 82 reports in 15 s, no fall.
  The damage indicator's hit reports (DmgIndSource) come with a scale of 0 too: a hit report is not a loss.
  **The follow is a tail chase at equal speed:** Ashcroft charges cruise for ~8 s (75 m/s at 0.8 s, 294 m/s at 9 s),
  cruises at ~300 m/s (our cruise speed: `flight::Model` 300) along `start_run1` for ~79 s and stops at his run point
  (-22099, 0, 75896) ~88 s after the follow starts; our ship starts 4.6 km (full leg) / 6.2 km (S419) behind at rest and
  arrives ~107 s, so no follow-time fight can begin before his stop (A runs look0b-a: FLMotion.tsv at 300 m/s throughout).
- **Act_NagDistTowards** (session 11, M09 / M07 scripts): `OBJ, <name>, <nagger>, <object>, <fail ids>` or `POS, <name>,
  <nagger>, x, y, z, <fail ids>[, <dist>][, NAG_ALWAYS]`, set together with an objective: the player not closing on the
  target draws the nagger's lines (~20 s apart in M09) and then fails the mission with the ids (M09: "You failed to fly to
  the Blood Dragon Hideout" after ~63 s held in a fight). `core\game\mission.cpp` TowardsNagOf / NextStepGoals.
  *Decompiled, not verified in game (30 Oct 2026, the look-ahead plan 4a, private):* the default distance is 4000 m
  and the default flag NAG_OUT_OF_COMBAT (its combat test applies only when the target is a ship); a 20 s sample timer;
  "closing" = 900 m nearer than the last sample, or inside the radius (both reset a 4-strike counter); each missed sample
  plays a line, the 4th fails the mission (>= ~80 s - the M09 ~63 s above is not reconciled). Content.dll parse
  0x06ecba90, logic 0x06ecf5d0. **Cnd_TetherBroke** = `shipA, shipB, dist, secs[, inner]` (Content.dll 0x06ec11c0 /
  0x06ec1330): time outside `dist` accrues on the mission clock and is **never reset on rejoin**; inside the 5th field's
  radius it accrues only while not closing; fires at accrued >= secs. **Cnd_Destroyed** = `label|nick, count[, kind]`:
  N = the N-th matching death, -1 = all of the label.
- **The load screen lists at most 256 saves** (verified 20 Oct 2026: 261 files in the folder, `saves` = 256, the
  requested one missing). Test runs keep adding the missions' own key saves (`Act_Save`), so `deploy.ps1` moves the
  oldest SaveXXXX files to `SAVE\overflow\` above 240 (never deletes).
- Freelancer reads the content of every save when it starts (the load screens list that startup scan): replacing
  a listed save's file while the game runs still loads the startup content, and a new file is not listed until a
  restart. Tools must place a save before starting the game.
- 0x5B2C70 `LoadGame(const CHARACTER_ID& cid /* char[512] file name */, bool)` only **requests** the load: copies
  the id to 0x67EA78 and sets the pending state [0x67ECC4] = 7, processed by the next frames. Called from the
  front end (main menu), the base rooms come up without characters, until a restart; in game it equals the window's load
  ("Screens: the menus, verified in game", 12 Nov 2026: the 17 Oct record did not say where it was called). Loading
  by name from any state works through those screens (verified 17 Oct 2026, both directions space/docked, < 1 s).
- **Visit record: what the player has been exposed to** (22 Oct 2026; saves decoded with `tools\test\flsave.js`, layout from
  FLSDK / FLHookSDK `FLCoreServer.h`, `Freelancer\GameData.hpp` - not yet read at runtime): the game keeps one flag
  byte per object the player has met - bases, solars, zones, factions - saved as `visit = <id hash>, <flags>` lines in
  `[Player]` (BC46 Save7e1c, the M01a start: 2 lines - Manhattan 30, a faction 65; Save3989, M13: 1,809 lines - 1,173
  x 41, 543 x 1, 43 x 65, 25 x 31, 20 x 45, ...). Bits (`VisitFlag`): 1 Known, 2 Unknown, 4 MineableZone, 8
  ActivelyVisited ("used by patrol paths and looted wrecks"), 16 Solar, 32 Zone, 64 Faction, 0x80 Unknowable; so 41 =
  a zone flown through, 31 = a solar visited, 65 = a faction met. Server side per player: `PlayerData` visit map
  `st6::map<uint, char>` at +0x3A0 (FLSDK; SetVisitedState / FLPACKET_COMMON_SET_VISITED_STATE send changes to the
  client); client side `CSolar` visit value (+121 in FLSDK's layout), `ISystem` / `IZone` visit bytes (the ini's
  initial `visit`), the known-base commodity data at 0x66DABC (prices the player has seen; FLSDK `GameData::knownBases`,
  `visitFlags` 0x673320). This is the autopilot's exposure model for the knowledge scope `exposed`
  (`docs\design\autopilot.md` 3): read it, never keep a list of our own. Before any runtime read: signed
  symbols in `core\flexe.h` and a verification against a save's lines.

- **The target indicators as data (read from the disassembly 6 Nov 2026, not verified in game):** the object is `Targetable_Objects` - 0x38 (`exe::VtHudIndicators`). Its per-contact records are a vector at +0x370 (begin +0x374, end +0x378), stride 0x34 (0x4ED180 moves them 13 dwords at a time). 0x4EF030 draws one target: `if (+0x7A0)` the corners, `test esi` on +0x7B4 at 0x4EF54A the waypoint diamond, so nulling either is safe; HudDrawPart also returns false on a null part. `get_closest_trailing_ship` (0x4F188C) returns a distance on the FPU, compared with 500 m: the game names no ship for the tail.
- **The HUD's target distance is a surface distance, clamped at 0** (22 Oct 2026, from the speedrun recordings, vanilla
  HUD): run 1 reads "0-M" on the target label and in the contact list while sitting against the cruiser RNC
  Saarbrucken's mid-hull, and a generator reads 0 as it blows (`research\evidence\speedrun\reference\frames\`). Whether
  that surface is the bounding sphere or the real hull is not yet checked in game. The vanilla HUD's left bottom box
  is the thruster / afterburner energy gauge (drains on the afterburner, refills at rest), not the throttle.
  **FireResult, seen in game** (6 Nov 2026, instance 11, Justice Mk I x2, `tests\game\haptics_game.ps1`, frames `runs\haptics_game`): `CEGun::CanFire` answers 6 `cruise` from the cruise charge on and 7 `lane` on a lane, and held fire then sends no bolt (bolts in the frame at rest, none in cruise; the capacitor dips to 0.99 at rest and stays at 1). **The launcher's refire clock runs all the same:** `refireDelayElapsed` falls as often as at rest (25 in 3 s), so it alone does not prove a shot, and under held fire `CanFire` answers 2 `refire` before it gets to `cruise`, so a lock must be read from the cruise state and the lane too.
  **Its value is Common.dll `CShip::get_thrust_power_ratio`** (6 Nov 2026, measured in game, instance 11, Starflier, `tests\game\haptics_game.ps1`; `hudinfo::ThrustGauge`): 1.00 falling linearly to 0.017 over 15.2 s of held afterburner, the burner ending there (the 15.4 s measured before), then rising linearly back to 1.00 in about 10 s at rest.

## The live trigger table
*Verified in game 29-30 Oct 2026, HDE 0.7.1, instance 9; code `core\game\mission_live.*`, debug `mission live [raw]`; IDEAS A39.*
The story mission's live triggers - what `[TriggerSave]` writes - read from Content.dll at run time. Static reading and
its review: `research\evidence\triggers\` (`probe_report.md`, `probe_critic.json`); in-game evidence:
`research\experience\runs\a39_live_triggers_2026-10-29\`. RVAs are Freelancer 1.1's Content.dll / Server.dll (vanilla 1.1
and HDE 0.7.1 / upstream: same TimeDateStamp 0x3ECBB142, same RVAs; v1.0's differ, its signatures still match once).
- **Root:** Content.dll RVA **0x12EE14** = the story mission's controller id (u32), the return of
  `pub::Controller::Create("Content.dll", "Mission_xx")` stored by the story's load path (0x6900, store 0x6A42), start
  path (0x6BA0, store 0x6C41) and 0x6280 (store 0x637D, Mission_01b). **New Game writes it through the load path**
  (hardware write watch: the one writer at RVA 0x6A42 - newplayer.fl's `[StoryInfo] Mission = Mission_01a`; verified in
  game 30 Oct). A free-roam save (`No_Mission`) never calls Create; it reloads Content.dll, so the global reads 0
  (SaveC701: "story id 0"). **Never cleared**: after the story controller dies (the player's death, M12, 29 Oct) the global
  still holds the old id (11) - the id must be checked against Server.dll's list every time.
- **Server.dll's controller list** (std::list, head pointer at RVA **0xAF644**; lookup RVA 0x63600): node +0x08 the
  instance (IDLL*), +0x0C the HMODULE, +0x18 the id. The story mission = the node with that id and Content.dll's
  module; its instance +4 holds the same id (IDLL base constructor).
- **Mission object:** +0x1C4 the active list (std::list, head pointer **+0x1C8**, size +0x1CC; node value at +8 = a
  trigger-map node), map at +0x1B0. **Trigger-map node:** +0xC id (CreateID of the nickname), +0x10 state (0 armed /
  ACTIVE, 1 inactive, 2 complete), +0x14 Condition*. **Condition:** +0 vtable, **+4 its mission** (every condition of
  M12, M01a and M01b pointed back - the reader requires it), +0xC / +0x10 per type: Cnd_Timer elapsed / duration
  (floats), Cnd_Destroyed the count.
- **Signatures** (each unique in v1.0, v1.1, HDE 0.7.1; operands from the game's code, resolved once per Content.dll /
  Server.dll load, a missing one cached as missing):
  - writer (Content.dll RVA 0x1AD8F): `8B 83 ?? ?? ?? ?? 8B 38 83 C4 0C 3B F8 74 ?? 8B FF 68 ?? ?? ?? ?? 56 FF D5 8B 47
    08 8B 48 0C 51 68 ?? ?? ?? ?? 56 FF D5 8B 47 08 83 C0 10 8B 40 04 8B 10 83 C4 14 56 8B C8 FF 52 14` - +2 the list head
    offset (u32 0x1C8), +27 the list value (8), +30 the id (0xC), +45 the record = state (0x10), +48 the Condition in the
    record (4).
  - story id store (Content.dll RVA 0x6C2F): `FF 15 ?? ?? ?? ?? 6A 00 68 00 10 00 00 68 ?? ?? ?? ?? A3 ?? ?? ?? ?? E8 ??
    ?? ?? ?? 8B 4C 24 38` - +19 the global's address.
  - controller lookup (Server.dll RVA 0x63600): `8B 15 ?? ?? ?? ?? 8B 0A 56 33 C0 3B CA 57 8B 7C 24 0C 74 16 8B 37 39 71
    18` - +2 the list head's address, +24 the id offset (0x18).
- **The live list = the save's list, exactly:** SaveS182 (M12.hole) loaded -> the same 10 ids, all armed; a native save
  (`save`) between two reads wrote the same 10 `[TriggerSave]` ids **in the live list's order** with the same condition
  values (Cnd_Destroyed = 2, Cnd_Timer = 39.066414 vs live 39.07). The key save SaveS022 (M01b, Act_Save) -> its one
  trigger `space_enter` (Cnd_SpaceEnter). The list is in activation order and the save writes it so: after a load in
  ascending id order (message 0x1000 walks the pending set, an ordered set - SaveS182's file order was another), each
  trigger armed later appended; compare a save with a live read as sets.
- **A load restarts every saved condition:** SaveS182 saved Cnd_Timer = 5.266663 for three timers; 0.57 s after the load
  all three read 0.57 (in-session reload: 0.43) and ran 1:1 with the clock - activation (RVA 0x182C0) resets each re-armed
  condition after the loader restored it (the review's static reading, confirmed). The saved timer / kill-count state is
  dead data: `tr_to_st01` (10 s) fires 10 s after the load, not 4.7 s; `decloak_vc_wing_3` counts kills from 0 again.
- **Activation fired nothing at once on SaveS182** (live set = saved set); then the chain ran as m12.ini says:
  `tr_to_st01` fired at 10 s and armed `land_on_base` (Cnd_BaseEnter), `decloak_vc_wing_2` fired at 30 s and armed
  `decloak_vc_wing_4`. New Game: M01a's prologue chain (`tr_fp7_cam_end` Cnd_Timer 68.5 = the 68.5 s Freeport 7 scene),
  at Manhattan `rtcd_cityscape` / `lce_bar` / `chs_juni_bar`. The "Awaiting" (21660) after an M12 mid-mission load: the
  objective setter `timer_setNNObj_assist_von_claussen` (Cnd_CommComplete = dx_m12_0470_von_claussen) is armed and
  waits for a comm that is not replayed - the live table shows it.
- **Condition vtables** (RVAs, Freelancer 1.1): verified in game by the trigger's ini condition - Cnd_BaseEnter
  0x115770, Cnd_CharSelect 0x1156E4, Cnd_CommComplete 0x1156B4, Cnd_Destroyed 0x115640, Cnd_DistShip 0x1155E8,
  Cnd_DistVec 0x1155C0, Cnd_LocEnter 0x1153E0, Cnd_RTCDone 0x115208, Cnd_SpaceEnter 0x1151B0, Cnd_Timer 0x115884;
  Cnd_WatchTrigger 0x115A40 static only; the other 33 scripted only (`cnd_act_vtables.txt`; the reader does not name
  them, the debug output shows `?Cnd_X` and flags a disagreement with the ini as MISMATCH).
- Not verified: the 0x6BA0 / 0x6280 writers (a mission change inside a session); Server.dll's second list (RVA 0xAF638,
  controllers created during a dispatch: the reader walks the first only - reading from the frame / a debug command is
  outside any dispatch); the thread (the reads ran on the game thread: the debug command, `OnFrame`).

## Missions, strings, saves
- **A "Destroy ..." objective need not end on its kill** (script data, 30 Oct 2026; `mission::StepAdvanceOf`, the
  install's sweep; verified in game for M13): M13 24420 "Destroy the Nomads" ends on `cap_timer` -> `trent_go_back`
  (Cnd_Timer 15; it also `Act_LockDock ... unlock`s Toledo's ring and arms `land_on_base`) -> `ether_one` (Orillion's
  0460) -> `go_home` 24430, ~20 s after 24420 shows, while `watch_cap2` (NomadCap2 destroyed) only hides the objective -
  set td1: 24420 -> 24440 took 27.4 s without a shot at Cap2. M01b 22080 "Destroy the Hostile Fighters" is the only
  other such step (the scouts flee on an 8 s Cnd_Timer).
- Mission scripts run in DLLS\bin\Content.dll and talk to the player through server.dll's pub:: API.
  IAT-hooking Content.dll's imports gives exact events: `pub::Player::SetMissionObjectives(const u32& client,
  const u32&, const MissionObjective*, u32 count, const FmtStr& title, u8, const FmtStr& text)`,
  `SetMissionObjectiveState`, `PopUpDialog(u32, const FmtStr& caption, const FmtStr& msg, u32 buttons)`,
  `DisplayMissionMessage(const u32&, const FmtStr&, MissionMessageType, bool)` (the types: below), `SendNNMessage`, `pub::SpaceObj::SendComm`. FmtStr +4 = string resource id.
  The mission results the host names SUCCESS / FAILURE in its `mission-message` event (type 1 and 3 or a
  "Mission Result" text, type 0 or a "... Failure" text) are counted as `MissionResult` (a sequence + the
  latest type 1 success / 2 failure): every leg's PASS log ends in `mission-message type=SUCCESS text=1231 "Mission
  Result: Success"`. A plain death (self-destruct outside a mission) sends no mission message, only the death dialog.
- `SendComm`'s line ids are CreateID of the dialogue line's nickname as the mission script writes it (lower-cased
  `dx_m10_0460b_botzler` = 0x899657CC, `dx_m10_0461_vonclaussen` = 0x9B942303 - the M10 log's comm events, verified 23
  Oct 2026): a script's `Cnd_CommComplete = <line>` can be matched to the comms seen (`CommHeardAt`).
- A script can set an objective and replace it in the same instant (M04 Mactan, 24 Oct 2026, every run of s12c / s12d:
  "Destroy the Rheinland Assault Wing" 22685 and "Awaiting Mission Objective" 21660 at the same millisecond, the wing
  marked by Act_MarkObj): the HUD shows the placeholder; the marks are what is left of the step. Watch the marks, not
  only the newest objective.
- The mission's own ships are told apart from encounter traffic only by where they spawn: Content.dll spawns both through
  one helper; a mission ship appears exactly at its [MsnShip] / [MsnFormation] position or its Act_SpawnShip /
  Act_SpawnFormation position (formation members as the next spawns within 1 km, in `ship =` order) - the harness's
  Get-FLMissionShips and the logic's mission::MapSpawns. Mission ships
  with `random_name = true` share no unique pilot name. **Unverified:** whether the game reuses ship space ids after a
  load (the logic's spawn list spans the process; it maps only spawns after the last menu - autopilot `NoteMenu`).
  **Verified (30 Oct 2026, A37 S1, 4 saves):** within a loaded game the space ids are stable - the contacts right after the
  load and 10 game seconds later had the same ids (49/49, 32/32, 48/48, 48/48; one fewer where a ship died). The
  controller host used to keep the objective's title and the mission marks across a load (a free-roam save loaded after a
  mission still listed that mission's marks and title); **fixed 30 Oct 2026**: they (and the comms heard) start over at
  each game load ("The client's copy of the objectives and save loads" below).
- String ids: dll index = ids >> 16 (0 resources.dll, then freelancer.ini [Resources] DLL order),
  LoadStringW(ids & 0xFFFF).
- Content.dll strings: story states `Mission_01a` ... `Mission_13`, `No_Mission` (free roam).
- Story missions have timers and nags that fail the mission (scripts: DATA\MISSIONS\Mxx\*.ini).
- Save files (HDE: plain text): `[StoryInfo] Mission`, `[MissionState]` clamps, `[TriggerSave]`/`[Msn*]`/
  `[NNObjective]` mission state, `[mPlayer] can_dock/can_tl` (missions revoke docking), `[Player] tstamp`
  (FILETIME hi,lo; load lists sort by it, AUTO SAVE always first; the list is read at game start),
  `description` = hex UTF-16. Saves/settings live in the game's user-data folder: Common.dll
  `?GetUserDataPath@@YA_NQAD@Z` (vanilla `<Documents>\My Games\Freelancer\`; HDE's flplusplus detours it:
  `save_folder_name` under My Games, or `save_in_directory` = `<install>\SAVE` - the test install uses the latter).
  The game's log goes to `%LOCALAPPDATA%\Freelancer\FLSpew.txt` regardless.
- **MissionMessageType** (in game 18 Oct 2026; the exe's reader 0x4B9C60): 0 = story failure, 1 = story success ("Mission Result:
  Success", 1231), 2 = a job's failure (13093 "...You ran from the battle"), 3 = a job's success (327731 "You have made
  %F0v1 very pleased."; no pub::Player::AdjustCash call from Content.dll for the reward), 5 = the ship lost (fails as 0 does),
  7 = an objective, 8 = a line of the history, 9 = both, 10 = the history cleared (8 and 10 come at a job's accept). The host names a message FAILURE / SUCCESS by its "Mission Result" text when the type is
  not 0 / 1.
- **Objective entries (18 Oct 2026, in game):** `MissionObjective` = 28 bytes: +0 type, +4 the argument chain, +8 the
  objective's text id. Chain node {+0 next, +4 value, +8 u16 kind} = a `FmtStr::Val` (Common.dll's `FmtStr::append_*`
  write the kinds: `S` append_system, `R` append_rep_instance, `O` append_spaceobj_id, ...; disassembly 19 Oct 2026):
  `S` system hash, `R` a **reputation instance** (pub::SpaceObj::GetRep of the object the HUD marks; small for ships and
  overlapping their small space ids - M03 Walker = 8; a job's lane ring and M03's dock ring arrived as space ids:
  resolve by rep, by id only for non-ships, `space::ObjectiveObject`), `N` a navmarker -> {+0 system, +4 ?, +8 x, +0xC y,
  +0x10 z} (the HUD's "Mission Waypoint"; a job sets no waypoint list, only these; an `N` at 0,0,0 is no marker - M01a's
  21875 "Dock with the Trade Lane" carries one beside its object TL146, read as a marker it pointed at the sun: FLvibed
  ignores it since 26 Oct 2026, `events.cpp` NavSet), `F` a number. The chain is freed
  after the call: read it inside the hook. Entry 0 is the current step, the others the plan ahead (a Kill Ships job:
  dock the marked lane -> exit ring -> "Kill all ships near the mission waypoint" at the last N). Host events
  `objective ... target= nav= system=` and `objective-step <i> ...`.
  **The entry's +4 is a FmtStr** ({+0 the Val chain, +4 the string id}: all exe::FmtStrFormat 0x41C970 reads,
  disassembly 25 Oct 2026): the game's formatter turns it into the shown text. Its codes (jump table 0x41D3B4 / index
  0x41D3E8): `%B %F %G %I %L %N %R %S %Z %d %s` (+ digits = the value's index, `v<digit>` a variant) take the chain value
  of that kind and index; any other letter, or a code without a value, is dropped. Vanilla 1.1's objective strings carry
  `%M` ("Destroy the Hostile Ships%M", 21830; HDE's strings do not): dropped, verified in game on both (host v24
  ObjectiveText, HUD 2's headline).
- **The client's copy of the objectives and save loads (25 Oct 2026, in game):** every save load reloads Content.dll
  (until 30 Oct 2026 the controller host's IAT hooks were re-applied ~0.5-1 s after each load, `events: Content.dll hooks
  installed`; now at the load itself, below), and
  the mission's objective is restored during the load, before the hooks are back: **a mission save loaded in a running
  game brings no objective event** (only the first load after the start is seen: Content.dll was hooked before it).
  The game keeps its own copy: Freelancer.exe 0x4C4FF0 `const void* cdecl(int index)` (`exe::ClientObjective`; count
  0x4C4FB0) returns entry `index` of the list at 0x672950 (first node +0x14 / +0x18 = a vector of 28-byte entries: +0 the
  FmtStr {+0 the Val chain, +4 the string id}, +0x18 the type, FLSharp: 0xA = a space objective), null past the end -
  what the NeuroNet's Current Information window (0x475A94 -> exe::FmtStrFormat) and the banner show. Read right after
  the hooks' re-install it holds the loaded save's objective (HDE: SaveC705 -> Save17f7 21830, -> Save1e7d 22425, ->
  M09_ck_arch 23635; a free-roam save: empty; vanilla 1.1 the same, "...Ships%M" formatted to "Destroy the Hostile
  Ships"). Host v25 ObjectiveReread takes it over then (event `objective-reread count= obj=`); its 'N' values are not
  read (unverified in the client copy).
  **The load's own moment (verified in game 30 Oct 2026, HDE 0.7.1, instance 2, SaveS208 -> S182, -> S010 -> S023 in one
  game, runs `research\experience\runs\loadreset_2026-10-30_0910` and the commit's re-check):** the first game after the
  start reuses the Content.dll the start loaded (no load notification for it); every later load maps a fresh copy, and the
  loader's DLL notification (LdrRegisterDllNotification, reason 1 "loaded") for `content.dll` comes **before** the new
  game's mission runs, with its server.dll imports **already bound** (3 of 3 loads) - before the load's marks (S182: 7
  marks 0.4 s later) and its SetMissionObjectives (S182: title 24200 "MISSION 12"). So the host forgets the
  title, the marks and the comms heard there, installs the Content.dll hooks at once (the load's objective, title, comms
  and spawns are seen as the first game's are) and counts the load (`GameLoads`; the logic then forgets
  mission.cpp's last script / text and shown objectives). Events `game-load <n>: Content.dll loaded - forgot title .. (imports
  bound 1, hooks 15)` and `game-load <n>: mission memory forgotten`. After the fix S182 read its own title 24200 and the
  by-title stand-in M12 (was M07's 23200), S023 no title and no marks (was M13's title and S010's marks).
- **Marks:** server.dll `pub::Player::MarkObj` forwards to the client interface (rpclocal.dll in single player,
  FLHookSDK IClient slot 75 Send_FLPACKET_SERVER_MARKOBJ); a job never calls it - its marks are the objectives' `R`
  arguments. Host event `mark id= state=` (vtable hook, found by the call's signature in Server.dll). A save load started
  inside a flight reloads rpclocal.dll (its vtable comes back unpatched; the client vtable sits at rpclocal.dll +0x33978
  in HDE 0.7.1) and the load's marks go out before the next frame: the host re-patches from a DLL load notification
  (events.cpp ClientModuleLoaded), so M03's convoy marks arrive after SaveC705 -> SaveS008 too (verified 26 Oct 2026).
- **Job board offers (18 Oct 2026):** Content.dll creates them with `pub::GF::MissionVendorOfferCreate(const
  MissionVendorOfferDescription&)` once per base (kept across save loads) and removes them with
  `MissionVendorOfferDestroy(ulong* key)` (accepted / renewed). Description: +0 base hash, +4 index, +0xC job type (1
  Kill Ships; 3 portrait icon; 6 cargo icon; 5 seen; others unconfirmed), +0x58 reward (credits). The board
  (`MissionVendorSummaryBox0..4`, `MissionVendorAcceptButton`, the Bar hotspot IDS_HOTSPOT_MISSIONVENDOR, behaviour 3)
  lists a base's live offers in key order. Difficulty is only in the text arguments: **verified in game 7 Nov 2026** (probe in
  OfferCreateHook): +0x10 / +0x28 / +0x40 are FmtStr-like blocks whose first dword heads a chain of 16-byte nodes {next, value,
  type} (type's low byte the kind: '!' 0x21 a mad-lib piece whose value is the piece's own chain, its first node's value the
  piece's IDS; 'd' 0x64 an integer; 's', 'S', 'F', 'Z', 'L' others); the +0x40 chain (IDS 0x50001 at +0x44) holds the piece
  IDS 0x50002 "Difficulty : %d0\nReward : %d1" with [d n] [d reward], the reward equal to +0x58. n is Content.dll's
  (0x06f9e9b0, decompiled): from the offer's 0..100 difficulty d, f = 6.3693 ln d + 13.668 for d >= 0.900376, else
  15.193 d^3 - 28.236 d^2 + 28.682 d - 1.0113; n = max(1, floor(f + 0.5)). FLvibed keeps n per offer (host v45 OfferDifficulties). Host events `offer key= base=
  type= reward=`, `offer-gone key=`; harness Get-FLJobOffers / Start-FLJob / Invoke-FLJob.
- **What a job pays (game data, 18 Oct 2026):** `DATA\MISSIONS\mbases.ini` [MBase] per base: [MVendor] `num_offers`,
  [BaseFaction] `faction`, `weight` (share of the board), `mission_type = DestroyMission, min difficulty, max
  difficulty, weight`; the reward is `DATA\RandomMissions\diff2money.ini` at the offer's difficulty (0 -> 1800,
  0.0821 -> 2200, 0.11238 -> 2655, 0.20513 -> 3219, 0.351 -> 3919, 0.48 -> 4792 ...; rankdiff.ini's FreeTime values
  are points on the same scale). New York: Liberty Navy at West Point (Li01_09, 70 % of offers) and Norfolk Shipyard
  (Li01_07) go to 0.21 (up to 3219); every other lawful board stops at 0.11 (2655); Buffalo / Rochester (Rogues,
  Outcasts, Junkers) go to 0.35-0.48 but are hostile to a lawful player. Observed boards matched (Manhattan
  2000-2550, Pittsburgh 2350-2550). **The story stage sets the window** (adoxa's RE in the Starport KnowledgeBase,
  research\repos\KnowledgeBase docs\guides\random-missions-editing-tutorial.md): single player, rank_diff =
  `rankdiff.ini` for the current free time (MissionNum), f = 1.3689^3; hi = the range's maxDiff, lo = max(minDiff,
  maxDiff / f) when rank_diff x f >= maxDiff, else max(minDiff, rank_diff / f); no offer when rank_diff x f <=
  minDiff; difficulty = hi - cos(rnd x pi/2) x (hi - lo). After M01b (0.112387): Manhattan 0.044-0.112 = 2013-2655
  credits (seen 2000-2550), Navy 0.08-0.205 = 2200-3219. **What a job sends:** one npcranktodiff.ini row per wave
  (NPC level), the ship count from a weighted draw (single player: 2 ships 3, 3 ships 9, 4 ships 6, 5-8 ships 2/1/1/1,
  never 1) whose column matches the difficulty. Harness: Get-FLJobBases ranks boards by this expected pay.
- **Story progression by net worth (Content.dll story object, 18 Oct 2026):** `[StoryInfo] MissionNum` counts story
  states (`mission_xx_loaded`, `_accepted`, `freetime_xx_yy`); at a mission's end the next free time sets
  `delta_worth` = net worth now + a per-free-time amount: FreeTime 01-02 **3500**, 02-03 5200, 03-04 7000, 04-05
  10000, 05-06 16000, 06-07 0, 07-08 36000, 08-09 30000, later 0 (floats written in the story object's constructor,
  Content.dll 0x06EA5E59..). Net worth = a float from one server.dll import (by its use the asset value: ship, equipment, cargo; import name not
  checked) + the player's cash (int). On the story
  object's events 0 and 0x100B, when net worth >= delta_worth (and no other mission runs), MissionNum moves on and the
  next mission loads (Mission_02 at MissionNum 7: objective 22210 "Meet Juni in the Manhattan Bar"). `delta_worth` -1
  = no free time. **Confirmed** by adoxa's StoryLvl plugin source (it patches the same table, v1.1 0x6fced28 at
  Content.dll base 0x6ea0000; same defaults); mods may change the amounts (docs\compatibility\README.md).
  The imports (Content.dll IAT, 18 Oct 2026): net worth = `pub::Player::GetAssetValue(const u32& client, float&)` +
  `pub::Player::InspectCash(const u32& client, int&)`; the target goes to `pub::Player::SetMoneyNeededToNextRank(u32
  client, int target)` (host event `worth-target <n>`; debug `worth [client]`, single-player client 1).
- **Net worth = asset value + cash, with assets valued below their price (Server.dll GetAssetValue, read 18 Oct
  2026; verified: SaveC701 6750 = 0.8 x 6000 + 0.3 x 2500 + 1200):** the ship's hull good price x 0.8; each cargo /
  equipment entry: if its good's flag at +0x70 is set (cargo, consumables), count x price; otherwise (int)(item
  health x price) x count x 0.3. So **buying equipment lowers net worth by 70 % of its price** (a ship by 20 %, damage
  lowers it further): during free time, buy only after the target is met (the next target is set at the next
  mission's end).
- **Cutscene lengths:** every mission `.thn` scene's `duration`, read with adoxa's Dethorn: docs\game\missions\CUTSCENES.md.

## Freelancer story catalogue
*Read 20 Oct 2026.*

Sources, read in full: the 14 story transcripts assembled by storydump.ps1 (development history) (script text ids incl. objectives,
offers, failure lines and the player journal; base-room scenes; space dialogue) + the story-gated news (94) and
rumours (98) of `WORLD.txt` (research\game\story\, outside the repository - game text). This page paraphrases; it quotes
nothing at length. Use: mission intent for the autopilot (what success means), who is who, what the player is told
when, and the subtitle gaps.

### Macro: the arc in one paragraph
Edison Trent, a Leeds-raised trader, survives the destruction of Freeport 7 and washes up broke on Manhattan, waiting
for his injured business partner Lonnigan to pay him. He freelances for the Liberty Security Force (Juni, King), and
the jobs escalate: Rogue convoys, an Artifact smuggler, a traitor hunt. Everyone connected to Freeport 7 starts dying
or vanishing; Lonnigan is framed as "Orillion", leader of The Order, and killed. Handed a mysterious alien Artifact by
the last survivor, Trent and Juni become Liberty's most wanted and flee through Bretonia (Quintaine, Sinclair,
Tobias), the Border Worlds (Kress) and Kusari (Hakkera, Ozu), hunted by Rheinland. At Tekagi's fortress the truth
surfaces: the Nomads, an alien species woken by a Rheinland expedition, possess leaders (the Chancellor, Tekagi,
Liberty's high command) and are driving the Houses into a war that will thin humanity out. The Order - hunted as
terrorists all game - is the resistance; it destroyed the Donau to stop a possession. Trent joins it, extracts Von
Claussen from Rheinland, rescues President Jacobi from Alaska, steals a Nomad power cell, and leads the strike into the
Nomad home system, where the activated Artifact seals the Nomads away. Pardoned and decorated, Trent is back to
freelancing - and still never got paid.

### Themes and structure (for behaviour design)
- **Three acts by place**: Liberty (M01-M04: the law's errand boy, then its fugitive), Bretonia / Border Worlds /
  Kusari (M05-M09: on the run, gathering the Artifact's meaning), The Order (M10-M13: open war against the Nomads).
- **Mission intents shift**: M01-M03 are duty jobs (escort, hunt, investigate - kills serve the job); M04, M05 and M07
  are **flight** missions (survival, low cost, speed - fights are obstacles; failure lines say "you fled the battle"
  only where standing is required); M06 is a race then an escort; M08-M09 are raids; M10-M11 are extraction / rescue
  under impossible odds; M12-M13 are suicide strikes with timers. The autopilot reads intent from the objective text
  (e.g. M04 "ESCAPE FROM LIBERTY ... escape alive ... REWARD: Your life") - see [[docs/game/missions/M04.md]].
- **Rewards track the tone**: credits early (2000-7000), then "Your life", "Survival", "Critical information", "This
  is not about money", "The survival of mankind".
- **Running jokes**: Trent never gets paid; Liberty Ale; every station he docks at blows up; Juni and Trent always
  meet in bars; Quintaine's "ME-thane".
- **Accept / decline loop**: every offer has a decline branch (journal entries for refusing, the character waits:
  Juni angry, Ozu disappointed, Hakkera patient) - the autopilot always accepts (story progress).

### Characters
| Who | Role | Arc |
|---|---|---|
| Edison Trent | player; Leeds trader, raised by Tobias | freelancer -> fugitive -> Order colonel -> pardoned hero |
| Jun'ko "Juni" Zane | LSF commander, Kusari-born (father a Liberty diplomat) | handler -> fellow fugitive -> Order colonel; partner throughout |
| Michael King | LSF pilot (Gamma 6) | M01-M02 wingman; reappears M04, M10+ with The Order |
| Marcus Walker | Liberty cruiser captain | ally M03-M04 (destroys the Unity to free them), "lost five years ago" in records; dies M11 mining two Nomad battleships |
| Sam Lonnigan | Trent's Freeport 7 deal partner | injured, paranoid, warns Trent (M03), framed as Orillion and killed |
| Brandon Rowlett / Syd | Freeport 7 survivors | executed by Navy patrols (M03, M04); Syd hands over the Artifact |
| Sean Ashcroft / Cosmo | Artifact smuggler / wrong arrest | M02 targets |
| Van Pelt | Benford scientist | hides them, identifies the Artifact as Dom'Kavash, dies (M04) |
| Tobias | Leeds equipment dealer, ex-Royal Space Force | shelter, ship money, rescues them at Glasgow (M07) |
| Vance, Sinclair, Quintaine | Quintaine's pilot; xenoarchaeologists | Sinclair found the Artifact on Pygar; Quintaine deciphers it |
| Dexter Hovis | racer on the Hood (Dublin) | race for information (M06) |
| Kress | Order cell leader (Border Worlds) | shelter, reveals The Order |
| Lord Hakkera | Order agent, Prefect of Honshu | Kusari ally; explains the Nomads (M09) |
| Ozu | Blood Dragon lieutenant | M08-M09; killed by the possessed Tekagi |
| Tekagi | Kusari governor | Nomad host, defector to Rheinland |
| Von Claussen, Botzler | Rheinland ace / Bundschuh rebel leader | M10 shipyard strike; Botzler sacrifices himself |
| Casper Orillion | real leader of The Order, ex-Liberty agent | flagship Osiris (a stolen Liberty prototype) |
| President Jacobi | Liberty president | the Artifact ban; abducted, rescued (M11), pardons the heroes |

### Micro: missions (beats, intent, set pieces the autopilot meets)
- **M01a** Manhattan: Trent meets Juni (bar scene), escort with King; the Donau assassination by The Order in front of
  Manhattan; trade lane disruption ambush; the convoy was bait for the Rogues. Intent: duty/escort.
- **M01b** Pittsburgh: prison ship XT-19 mayday, Beta 4's survivor, the Rogue base in a particle cloud (platforms, then
  torpedo bombers). Then free time in New York (no jump access).
- **M02** Manhattan -> Colorado: Lonnigan stunned on the landing pad (journal); scan ships at the lane (Cosmo, wrong
  man), Pueblo station attacked, chase into the Silverton field, Ashcroft's pod tractored in, Missouri at Zone 21.
  Reward: Liberty gate codes.
- **M03** Lonnigan holds Trent at gunpoint ("it's Liberty... the artifacts"); Rowlett executed by a Navy patrol;
  news names Lonnigan as Orillion; convoy through the Barrera passage (mines, ambush), Juni's CO arrested, Rheinland
  Valkyries in Liberty, Walker; the battle of Willard (gunboats, bombers, two cruisers lost).
- **M04** (subtitle gap: the landing pad) Syd shot, Juni kills the officer -> "ESCAPE FROM LIBERTY": surrounded at
  launch, Walker kills the Unity, West Point lane, Badlands, Benford (Van Pelt: Dom'Kavash, Quintaine) destroyed,
  hidden Magellan gate, bounty hunters, Lane Hackers' Mactan, Rheinland strike, split up; Leeds, Tobias pays for a new
  ship. Intent: survival.
- **M05** Cambridge (Vance), Sprague (Sinclair; cloaked ambush), dock ring blown, nebula, Baxter (explodes), Rheinland
  "traitors" with cloaks lead to the Leeds hole and torpedo the battleship Wotan. Intent: survival / escort Sinclair.
- **M06** Dublin: race Hovis on the Hood track; Glorious under Rheinland attack; Quintaine nearly airlocks Trent;
  escort his armoured transport through the phase-aligned hole to Leeds.
- **M07** Rheinland agents (Botzler, cloaks) block every exit of Leeds; Stokes; cruiser at the Tau-31 gate; Tobias and
  old RSF friends; Holman trap; lane under construction; intermittent hole; Shinkaku; methane field; the battleship
  Schiller ambush broken by Kress' Razor wing; Cali base (Kress reveals The Order); Proteus Tome needed; Kyushu.
- **M08** Blood Dragons (Ozu): raid the Yukawa shipyard for Tekagi's transport (platforms, then fighters, then
  escort); no Tome, no Tekagi; Kyoto base.
- **M09** (subtitle gap: inside the arch) Tekagi's arch: shield generators, landing; Ozu killed by the Nomad in
  Tekagi; Hakkera explains the Nomads and The Order (they destroyed the Donau to stop a possession).
- **M10** extraction from Rheinland: Sigma-13 Northern Fleet, the ship graveyard, New Berlin (Jonner and Blix), Fischer
  escort, Holstein, Von Claussen, Bundschuh base, the experimental Nomad shipyard through a mined radioactive passage
  (Botzler's sacrifice), the Odin decloaks, Osiris; Orillion revealed.
- **M11** rescue Jacobi: Badlands hole, Buffalo, Navy satellite, Zone 21 (prototype fighters), the Alaska gate, the
  silent prison (subtitle gap), Nomad ships block the gate, Walker's sacrifice, the Osiris.
- **M12** Nomad lair: shield generators on pylons, the radioactive core, tractor the power cell, collapsing hole timer,
  Von Claussen's rescue, Toledo.
- **M13** Toledo base defence, Nomad battleships, escort Quintaine/Sinclair to the Osiris, the Nomad gate, the Dyson
  sphere barrier generators, the Nomad city, the Artifact; epilogue on Manhattan (pardon, the Lone Star, Orillion's
  offer).

### The world around the story (news, rumours)
- **News** mirrors the plot from the public's side, gated per mission stage: Freeport 7 investigation, Schultzky's
  death, the Artifact ban, "Orillion" named, the FP7 manifest found by Junkers, the Curaçao summit (Quigley murdered,
  shots at the summit), the Kusari convoy incident, Tekagi's trip to New Berlin and "triumphant" return, Rheinland
  attacks, war, then Rheinland Ministry of Truth propaganda in Rheinland bars.
- **Rumours** (bar characters) react to the player's own deeds per stage: they know Trent was on Freeport 7, thank
  him for XT-19 / Pueblo / the Hovis race win, warn of bounty hunters, gossip about Tobias raising young "Eddie", and
  leak the conspiracy early (FP7 defences never fired; survivors dying in hospital).

### Subtitle gaps (major cutscenes without lines; journal and space dialogue bridge them)
M04 landing pad (s019, 3 lines only), M09 s051x (Tekagi's arch interior), M11 s069x (Alaska prison), M13 s072 (the
Artifact briefing). Candidates for speech-to-text, then the user's review.

## How a story script runs

**How a story script runs** (`[game]` 29-30 Oct 2026, HDE 0.7.1; "The live trigger table" above): the
mission keeps a list of armed triggers (each waits on one `Cnd_*`; firing runs its `Act_*`s, `Act_ActTrig` arms more) -
read live by debug `mission live` (`core\game\mission_live.*`). A save writes that list (`[TriggerSave]`); a load re-arms
exactly those triggers but **restarts their conditions**: a saved timer starts again from 0, a kill count from 0 (M12.hole:
`tr_to_st01`'s 10 s run again from the load). An objective that only a comm's end sets stays "Awaiting" (21660) after a
mid-mission load while that comm does not replay (M12.hole: `timer_setNNObj_assist_von_claussen` armed, waiting on
`dx_m12_0470_von_claussen`). A script often sets a step's objective and replaces it with 21660 in the **same
millisecond** (two SetMissionObjectives calls in one call chain, the client copy's rereads repeating the pair: M04
22615 / 22670, M10 23832 / 23885, M12 24260 in the legs' full PASS logs): the HUD shows only "Awaiting", and
a once-a-frame read of the current objective never sees the real one - read every step (HostApi `ObjectiveSince`,
the split fix). A key save (`Act_Save`) keeps one trigger (M01b's `space_enter`). The player's death ends the
story controller (nothing is armed until a load); a free-roam save has no story mission.
