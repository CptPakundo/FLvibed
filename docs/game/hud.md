# The flight HUD: panels, readers, a docked frame's draws, the interface's text

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *HUD 2 readers*: Weapon groups · Equipment display names · System name · Faction / level · Who ends what, under a held key · Afterburner · Tractor failure codes · Tractor · Loot into the hold · Missile lock · The trade lane run · Docking and jumps · Formation · Credits · Mission timer
- *HUD panels*: Frame profile · The HUD appears in one frame · Positions are float immediates read when the HUD is built · The comm window · The comm window live · The objective banner can be moved while it shows · Target indicators and off-screen arrows
- *A whole docked frame's draws from the game's records*: Where a control's mesh stands is the engine's, read back · The image control draws through 0x588770 · The pass's own switch · The font table holds what the next fit realises · The icon button draws through 0x55AF90 · The image control's own art · An interface model's texture as the device holds it · A material's blend and alpha test come from its opacity... · SwappedMaterial · A Cmpnd\Cons\Fix joint's 3 x 3 is stored for column vectors · The icon button's state colour reaches the draw as the... · A control's records read after the UI pass are not...
- *The interface's text*: Fonts · Measuring · A string's pages · The paint · The layout · Numbers · Rich text
- *The rich text*: A display list · The attributes · The styles · The fonts · The layout · The draw · The BigImage · From the install's strings
- *Rich text: how the game draws an infocard's styles*: Fonts · The TRA record · The styles · The faces have no italic file · Bold on a face with no bold file · In HDE 0.7.1's cards

## HUD 2 readers
*25 Oct 2026; code core\game\hudinfo.*, debug `hudinfo [wg|engine|lock|tractor|obj <id>|sys [id]|equip <arch>]`.*
Verified in game on instance 5 (SaveC705, HDE 0.7.1, 4K) unless marked; screenshots `research\experience\runs\hud2_readers_2026-10-25\`.
- **Weapon groups** live in Freelancer.exe, not Common.dll: a manager object at **0x674C0C** (`exe::WeaponGroups`). Current
  group (0-based) at +0x28, getter 0x4F6170 (`exe::WeaponGroupCurrent`), setter 0x4F6180. Stored groups: vector of
  Group* at +0xC (begin) / +0x10 (end); Group {+4 / +8 / +0xC vector of VC6 std::string (0x10 bytes each: +4 char*, +8
  length, +0xC capacity) = the hardpoint names, +0x10 int group index}. HUD_Status's command handler (0x4DBA50, jump table
  0x4DC8A4 / byte table 0x4DC994): USER_WEAPON_GROUP1..6 (0x91..0x96, 0x4DC415..) = save the current selection into the
  current group (0x4F5580: every active gun / CM / mine, CEquipTraverser class 0xE0, by hardpoint name), set the current
  group, load group n (0x4F5920: switches the weapons on / off), HUD_Status +0x180 = n; USER_ASSIGN_WEAPON_GROUPn
  (0xB1..) = 0x4F5580(n) alone; USER_FIRE_WEAPON_GROUPn 0xAB.. -> 0x4DCC60(n). A group appears in the vector only once
  saved (SaveC705: only group 1 = HpWeapon01 + HpWeapon02; switching to 2 stored an empty group 2 and switched every
  weapon off). **The current group's stored copy is stale until the player switches away: its live membership is the
  weapons switched on now** (CEquip::IsActive). The HUD's group buttons (HudWeaponGroupButton x3) come from HDE's
  HudWeaponGroups.dll plugin; the 6 groups are the game's. Verified: `tap USER_WEAPON_GROUP2` -> group 2, the "2" lit
  yellow (group2-081150.png), back to 1 -> bits 0x1 on both group-1 weapons.
  **USER_TOGGLE_WEAPON1..10** (0x4DC252..) flip entry n of the same list USER_FIRE_WEAPONn fires (HUD_Status object
  +0x590, `space::Weapon::fireSlot`), which is neither the traverser's order nor the hardpoints' name order; both work
  with HUD 2 hiding HUD_Status, and the list stays readable by `uiclick::Find` (verified on one ship, SaveC706, 4 Nov
  2026: entry 2 = HpWeapon06, by name it read 7; the hardpoint name order did match on the M02 ship, see "Weapons").
  Verified on the same ship: a toggle in the active group survives group switches, a missile launcher's too; not
  verified: that edited groups survive a save and reload.
- **Equipment display names:** Archetype::GetEquipment(id) -> Archetype::Root, id +8 (= Root::get_id), **ids_name
  +0x14** (Azrael, Javelin Missile, Lavablade Mk II = the HUD weapon list). The archetype of a mounted item: CEquip::
  EquipArch -> Root::get_id. (Root **+4** is an unrelated field: 426997752 for the Azrael whose id is 3058004237;
  `space::Weapon::archId` read it until 25 Oct 2026 and now calls Root::get_id.)
- **System name:** Universe::get_system(id) -> ISystem: id +0x4C, **strid_name +0x68** (New York = 196609); the game's
  own string formatter (FmtStr, 0x41CC3A) calls the ISystem's vt[3], which returns the same value (checked). Zones: the
  formatter calls IZone vt[0x84] for a zone's ids_name; hudinfo takes the zones at the ship from pub::System::InZones
  and the name / size from the system file (only named zones have `ids_name`; the smallest containing zone wins).
- **Faction / level:** pub::SpaceObj::GetRep -> pub::Reputation::GetAffiliation -> GetShortGroupName ("Rogues",
  "Police" for Fort Bush). **Level = Reputation::Vibe::GetRank(rep)** (Common.dll; Freelancer.exe imports it):
  spawned fc_lr_pi_fighter_d3 = 3, matching the target panel's "LEVEL: 3" (target69-081212.png); police escort 2;
  server pub::Reputation::GetRank gives the same as a float. The target panel names a station's type itself ("Police
  Base" for Fort Bush); hudinfo's class word comes from CSimple::get_type bits (STATION, FIGHTER, ...).
- **The chosen part (subtarget) and the cargo scan** (decompiled 21 Dec 2026; both seen in bench worlds, SaveC702):
  the ship's chosen part is a sub-object id, IObjInspectImpl::get_subtarget(u16&) (Common.dll 0x62C0200; a ship: CShip::get_sub_target;
  SUBOBJ_ID_NONE none). The keys step HUD_Target's own list (SelectNext / PreviousSubTarget 0x4E4BA0 / 0x4E4CC0, from its OnEvent
  0x4E2970 on commands 0x21 / 0x22, then the panel's words: vt+0x3C 0x4E3F80 and its name control's property 0x50): RebuildSubTargets 0x4E4DD0 puts every collision group and the
  equipment of classes 0x1EE0 still attached (vt+0x58: CExternalEquip::IsConnected, slot 22 of Common.dll's table 0x639C49C - not
  CEquip::IsFunctioning, slot 3) with an ids_name of the watched object into a std::map at +0x560 by sub-object id (ascending),
  count +0x578, cursor +0x574 (++ or --, wrapping: the first NEXT lands on the second part; reset to 0 first when the list rebuilt at the
  key has another count than the one kept, a part lost). As another object comes into the view, Slot16 0x4E4690 keeps the new list's count
  and leaves the cursor (0x4E47D8), so NEXT on a new target goes on from the place in the last one's list, 0 past its end;
  the pick goes out as action 0x1C (+0x10 the object, +0x14 the sub id, ObjectAction 0x54BCB0). A group's name: the ids
  HudCollisionGroupTypeIds 0x45A7C0 gives its CArchGroup::GetCollisionGroupType ("Port Fin", "Starboard Fin"); equipment's: its
  ids_name (GetSubTargetName 0x4E49C0). It needs the target view's watched object (+0x398, a BaseWatcher set by SetViewObject
  0x4E6270): under HUD 2 it stays 0 and the hidden panel gets no key at all, so the keys did nothing; core\game\subtarget.cpp lends the panel
  the target to watch (Common.dll's BaseWatcher::set_pointer, as SetViewObject does) and calls the game's own stepper, and has the count kept
  as another target comes. While the game's HUD shows for a moment (HUD 2's first frame being made) the panel still has a word of a key (seen:
  both stepped one key; that its word comes after HandleKey returns is inferred, not traced): HUD 2 reading, subtarget.cpp alone has it step. USER_SCAN_CARGO: OpenScanner 0x4E54C0 calls
  the player's inspect table +0x120 (slot 72): the client's FClientEquippedObj::scan_cargo 0x535650 (exe::ClientScanCargo), which
  runs Common.dll's IObjInspectImpl::scan_cargo 0x62C0C00 -> CEScanner::ScanCargo 0x629F8C0 (the scanner's cargo_scan range x (1 -
  interference), then it SPENDS the scanner's power_usage from the ship's power; every CEquip's EquipDesc into the scanner's list)
  and then tells the server (ServerIface +0x104, SPScanCargo). The list goes to NN_Scanner (0x4B6B60, message 0x49): an NN_Inventory
  whose rows are every item, mounted too, of the tab's dealer class, five a page with a scroll bar (Update 0x4B6E30). FLvibed keeps
  the list (core\game\cargoscan.h) and never calls a scan itself.
- **Who ends what, under a held key (measured 5 Nov 2026, `tests\game\pad_toggles.ps1`):** the afterburner ends when its thrust energy runs out (15.4 s on the Starflier) and does not come back on the held key: it needs a new press. Leaving turret view ends the rear view the same way. The reverse survives engine kill, a refused cruise and the autopilot's hand-back. `exe::PlayerFlightState` +0x5BA is the rear view (0x54B900 fires USER_REARVIEW_CAMERA_MODE_OFF when it is 1).
- **Afterburner:** CShip::any_thrusters_on (1 while USER_AFTERBURN is held, 0 after). **Engine kill:** the player's
  CEEngine (CEquipManager::FindFirst(1 << 17), vtable ??_7CEEngine@@6BCInternalEquip@@@) - USER_MANEUVER_ENGINEKILL
  clears both CEquip::IsActive (+0x10) and CEEngine::IsControllerEnabled (+0x30); a second press restores them.
  USER_ENGINE_TOGGLE changed neither. **Cruise disruption:** CEEngine::EngageCruise(false, disrupted=true) sets the
  charge clock (+0x50, GetCruiseChargeTimeElapsed) to -CRUISE_DISRUPT_TIME (Common.dll export, 5.0 s in HDE); it counts
  up to 0 - so a negative clock = disrupted, (5 + clock) s ago (static reading of Common.dll RVA 0x36250; not yet seen
  in game: spawned fc_lr_pi_fighter_d3 never disrupted a cruising ship). The game's cruise line reads the same clock
  (ratio < 0: "Cruise Disrupted - n", HUD_CruiseProgress 0x4D5EB0). Turned off normally, EngageCruise(false, false) sets a positive clock to 0: no wait to charge again.
- **Tractor failure codes** (6 Nov 2026, GitHub issue 33; decompiled, HDE 0.7.1, **not verified in game**): CETractor::VerifyTarget (Common.dll RVA 0x3E4A0) returns
  a TractorFailureCode, asked in this order: 1 no loot; 2 beyond [Tractor] max_length; 3 the item's volume (Equipment +0x5C) > 0 and above
  CShip::get_cargo_hold_remaining; then by the item's type (vt +0x10): RepairKit 0x1A with get_repair_kit_capacity_remaining 0 = 5, ShieldBattery 0x1B with
  get_shield_battery_capacity_remaining 0 = 4, munition / mine / countermeasure 0x1F-0x21 with get_ammo_capacity_remaining 0 = 6. The limits: Archetype::Ship +0x140
  nanobot_limit, +0x144 shield_battery_limit (-1 = none); ammo the Common.dll global MAX_PLAYER_AMMO (RVA 0x18D1D4, 50 in HDE's Common.dll) minus the count of the
  stack with that archetype, and no look at what is mounted: ammo for an unmounted gun obeys the same limit, and HDE's data has no per-item `ammo_limit`.
  CETractor::AddTarget gives a non-zero code to CEquip::Notify(0x14, &code); TractorArm::Update re-verifies every frame of a pull and gives it through
  Notify(0x15, arm), the code at arm +0x20. The client's listener exe::TractorNotify (0x52F740, CliTractor; vtable only), for the player's ship with no other arm
  pulling (0x14) or this the last one (0x15): code 2 QueueNN target_out_of_range, codes 3-6 QueueNN nnv_tractor_failure; it queues nothing else. So the game knows
  the reason and says the same line for all four. No voice line exists for nanobots, batteries or ammo (subtitles.tsv nnvoice); `insufficient_cargo_space` is only
  the inventory screens' (0x47F720, 0x4C1AE0, 0x4C6530), never the tractor's. The hold-full card (CARGO HOLD FULL / NO ROOM FOR LOOT) is FLvibed's own, on the hold's
  free room falling under 1 (hud2_data.cpp), not on an attempt. Texts that exist: resources 932 / 933 / 975 "Storage capacity for Nanobots / Shield Batteries /
  this ammo is full." (the equipment dealer, 0x47FEF0), 1841 "You don't have enough cargo space."
  The client verifies first: 0x534E60 (one item) and 0x535010 (a list) call AddTarget on the client's own ship and send to the server only what passed, in
  multiplayer too, so these codes and the line reach a multiplayer client for its own ship; a refusal only the server makes (a plugin) never reaches this path.
  USER_COLLECT_LOOT (0x4DE4C0) lists the loot within 1,000 m (literal 1e6 squared, not the tractor's range), volume-0 items first, then by value, and calls AddTarget on
  each with no filter: each refusal before the first success gives a Notify, none after (arms active); QueueNN skips a line already queued. Seen in game 6 Nov 2026: a kit (200 cr) at the maximum beside a `no_thruster` (6,000 cr), both volume 0: the thruster arrived, no refusal at all.
- **Tractor:** CETractor::CountActiveArms > 0 while it pulls (USER_COLLECT_LOOT after a kill: 1 for ~1 s, then the 6
  loot objects vanished into the hold; USER_TRACTOR_BEAM with nothing targeted did nothing). Loot in reach = CLoot
  objects within the tractor's [Tractor] max_length (Starflier 1500 m). (`destroytarget` kills of spawned pirates DID
  drop loot here: 6 items.)
- **Loot into the hold** (11 Nov 2026, GitHub issue 69; decompiled HDE 0.7.1 + **verified in game**, SaveC706): the server tells the client each item
  a ship's tractor took in through IClient slot 64, Send_FLPACKET_SERVER_ITEMTRACTORED (FLHookSDK's layout; the exe's Client object's slot =
  exe::ClientItemTractored 0x53C5D0, thiscall(client, const packet*) ret 8). The packet: +0 the loot's id, +4 the ship's id, +8 u16 the tractor's equip
  id, +0xA u16 the units taken. The handler removes the arm's target (0x52F9A0 -> CETractor::RemoveTarget) and in multiplayer subtracts the units
  from the CLoot (+0xF0). It comes for every ship the client hears of, NPCs too (a police ship took one of a dead pirate's six items in the first
  try). Seen: 6 records for the player's ship (11) on USER_COLLECT_LOOT beside 6 items, each loot's good (the contact's lootGood) equal to the archetype
  whose count rose in the server's equipment list, nothing else changed; the loot object has left the contacts when it arrives. Nothing else sends it
  (a purchase, a mount, a mission's cargo, a load). core\host\events.cpp records it on the HUD bus (version 7); HUD 2's loot notice reads it.
  **The hold's change comes first** (13 Nov 2026, issue 87; decompiled HDE 0.7.1, the order not yet seen in game): Server.dll 0x06d06a40 trims the
  take to CShip::get_space_for_cargo_type, then 0x06d0ed40 calls 0x06d0e8d0 (add_cargo: CECargo::AddToStack or a new EquipDesc), which sends IClient
  slot 86 Send_FLPACKET_SERVER_OBJECTCARGOUPDATE, and only after it slot 64 ITEMTRACTORED. The client's slot 86 (exe 0x53DF80) sets the CECargo's
  count (or adds the item) in its handler, except in single player, where it skips the edit (the in-process server's edit is evidently the
  client's ship too: inferred). So a count read when ITEMTRACTORED is handled is the count after the take (seen in game for batteries and
  nanobots, 13 Nov 2026, package 1's verifier: held 43 of 43 on that record, single player and server). **The take is the same function**: Server.dll
  0x06d06a40 (case 0x18) calls CShip::get_space_for_cargo_type(the server's ship, the loot's contents arch at +0x50) and skips a result of 0;
  0x06d0ed40 takes min(the loot's units +0xF0, result) as an unsigned compare (-1 = the whole stack), calls add_cargo 0x06d0e8d0, then sends
  slot 64 (decompiled, the game-facts agent 13 Nov 2026). HUD 2's FULL on the loot line asks the same function there, on the player's CShip
  (core\game\ai.cpp CargoRoom; GitHub issue 87, the maintainer's decision 72 "any item at its limit"): a room of 0 after the take = FULL. Not read:
  whether the single-player client's CShip is the server's object or a copy (only the batteries' and nanobots' count is seen right there).
- **Missile lock:** CEGun::GetSecondsTillLock = max(0, Munition time_to_lock (+0x94) - the gun's lock clock (+0x26C)),
  only for seeker = LOCK (+0x90 = 2); every munition in HDE's data has `time_to_lock = 0`, so the lock is immediate:
  MissileLock() reads 1 with a guided launcher and a ship targeted, -1 without either and on a solar (the gun's clock
  runs on any target: a station read 1; the seekers home on ships). There is no lock-on progress to show.
- **The trade lane run** (verified 25 Oct 2026, SaveC705, the lane from Fort Bush's junction to Norfolk Shipyard, 9 rings
  in 29 s): the entrance ring stays the ring entered; the chain from the exit ring by the system file's next_ring /
  prev_ring (the side that reaches the exit from the entrance) to the last ring;
  **the destination = the last ring's `tradelane_space_name`** (only a lane's end rings carry one: the place at that end).
  **CShip::get_tradelane_exit_ring = the ring the ship last passed** (measured 17 Nov 2026, GitHub 96, SaveC706, the
  10-ring lane Fort Bush <-> Norfolk Shipyard both ways, `tests\game\lane_rings.ps1`, 10 Hz): it reads the entry ring for the
  whole first leg (6.5-7 s, the ramp to the second ring), changes as the ship passes each ring (every 3.0 s at full speed),
  reads the second-to-last ring through the slow last leg (6.5 s) and the last ring only for the ~0.8 s end phase. So the
  rings ahead = the chain from the exit ring minus that ring (hudinfo's "ship past the exit ring" step always applies),
  and during the first leg (exit = entry) the lane's direction is not in these two fields. The distance left is
  measured along the lane (a straight distance to the exit ring grew at every ring). On a lane the client's position (Pilot::pos) lags and jumps;
  the server's (pub::SpaceObj::GetLocation) is smooth: the ride's speed 2498 m/s, constant until the ship slows into the
  last ring (an ETA from the momentary speed jumped 8 -> 20 -> 2 s there; the ride's top position-delta speed read
  ~3,100 m/s, 153_ run 2: since 17 Nov 2026 hudinfo uses the lane law, "Lane ride timing", and on the first leg the
  way the ship has moved from the ride's start, > 30 m toward one of the entry ring's neighbours).
- **Docking and jumps** (verified 25 Oct 2026; the harness skips the base docking cutscene, so a base dock's sequence was
  not seen): a dock reads requested (the dock op), then granted (the server's DockReply 4: "Proceed to dock 3"), the bay
  index only while the port is held (the sequence). **A jump is a dock with the gate:** requested, **queued** (DockReply 3:
  57 s at the California gate), granted, then the sequence (the port held, control excluded: index 0) and the tunnel
  (the port still held), the system changes ~1.5 s before the effect times end (space::JumpSeconds: 12.4 s for New York
  <-> California), then the jump-in, the only part where **CShip::is_jumping** reads true, and the far gate's port held in
  the dock maneuver for a few more seconds. A load into space also reads is_jumping and a held port for ~10 s.
  **The jump's length (measured 17 Nov 2026, audit 153_ runs 1 + 2, New York -> Colorado, effect times 12.5 s):** the
  system changes 11.1 / 10.8 s after the sequence's start (1.4-1.7 s before the effect times end), is_jumping reads
  true 2.9 s after the change for ~1 s (jump_in_time 1), and the jump-in ends 3.8 / 3.9 s after the change: 14.9 /
  14.65 s in all. The game's frames ran on through the change (no load stall on the test PC). HUD 2's countdown
  (hudinfo::Jumping): to the change, then re-anchored there with 3.85 s left; held at 0:01 until the jump-in has ended.
- **Formation:** CShip::get_formation_followers of the leader lists the wing (SaveC703, a freighter's: its two escorts
  and the player). **Zone name:** verified at the Jersey Debris Field (ids_name 261210). Entering / leaving a named zone
  also shows the game's own line (NN_ArrivalText, "UI" below).
- **Credits:** pub::Player::InspectCash(client 1) (500000 on SaveC705).
- **Mission timer:** Freelancer shows no countdown: the story's timers are hidden `Cnd_Timer` conditions (381 in the
  mission files) and no Act_ shows a time. MissionTimer() is always -1.

## HUD panels
*The scanline look; verified 21 Oct 2026.*
The flight HUD's windows are UTF models (`DATA\INTERFACE\HUD\hud_shipinfo.cmp`, `hud_target.cmp`, `hud_maneuverbox*`,
`hud_nnbox*`; HDE ships `_darkhud` variants). In `hud_shipinfo.cmp`: materials `HUD_NN_tray` (base,
`backgroundpattern.tga` 1024² DXT1, Oc 0.2), `HUD_frame` (`HUD_gradientblue.tga` edge glow), `ANIM_HUD_scanline`
(`refreshtest2.tga`, 64² RGBA: colour 160, 209, 255, alpha 50 at one edge fading to 0 over a quarter of the width),
`ANIM_HUD_edgepulse` (`edgecolor.tga`), on parts `Part_scanline*` / `Part_edgepulse*`. `MaterialAnim\anim_hud_scanline`:
MACount 1, MAFlags 2, MADeltas (8, 0.25, 0, 0, 0) - the scanline texture scrolls 0.25 per second. **Measured in game**
(the empty panel at 4K, every frame for 5.6 s; `research\experience\runs\hud_scanline_1021`): a horizontal line ~6 px
thick (+26 / +35 / +41 RGB) with a glow trailing ~100 px above it, sweeping **down** the panel's full height, looping
every **4.0 s**; the base reads (13, 11, 26) over dark space, the frame's inner glow (45, 56, 73) fading over ~12 px. The
subtitles' `background_style 1` reproduces it (modules\subtitles\docs\DISPLAY_PLAN.md "Backing").
- **Frame profile** (4K, across a bottom panel's top edge): ~2 px rising, the line (118, 151, 180) ~3 px, a bevel from
  (70, 77, 98) to the base over ~16 px; corners cut 22 px wide x 45 px tall. No dark rim (a dark gap between two
  panels' lines is the space between them). The top frames (maneuver bar, NeuroNet box) differ: 45-degree corners and a
  thicker, brighter glassy edge. The edges facing the screen breathe ~+-6 % over 2 s (`edgepulse`); the side edges
  only brighten where the scanline crosses them.
- **The HUD appears in one frame** after a launch (edge brightness 23 -> 83 between two frames, ~0.24 s after space
  mode, once the letterbox bars have gone): no slide, no fade (recorded at 150 fps, `runs\hud_scanline_1021\launch_grab`).
- **Positions are float immediates read when the HUD is built** (HudShift's `position` addresses; `C7 44 24 nn imm32`,
  the float being the imm32): the maneuver bar = `ManeuverFrameX` 0x4D7BBA, `ManeuverRegionX` 0x4D9711 and the
  buttons' x, loaded by `fld dword [p]` at 0x4D8B5D (vanilla p = the shared constant 0.02 at 0x5D1FE4; HudShift
  repoints p at its own float in the filler at 0x4D8BEC). A HudShift group shift of dx moves the frame and buttons by
  dx x 0.5 (they sit at depth 0.5) and the region by dx: on screen dx x 1.2963 H pixels (the flight UI camera's x scale,
  2800 at 2160; the menus' camera reads 2742). Values written before a game load take effect at that load. 4K, 16:9:
  the frame spans 1419..2425 px (0.2329 H half width), the buttons 1506..2334; the NeuroNet box 3226..3818 (22 px from
  the right edge, its lower edge 69 px); the cruise box hangs under the bar's left end to 0.153 H.
- **The comm window** (the speaker's portrait, its name lines, the generic icon; HudShift group Comm, top left): y
  constants `CommTextY` 0x4CB7E3 (0.229, scale 1), `CommWindowY` 0x4CD7A6 (0.65; HudShift's scale 2.392 moves the frame
  12 % farther than the text - measured 158 vs 141 px at 4K - 2.135 keeps them together), `CommIconY` 0x4CD86A (0.0986,
  0.362), x beside each. **Read each time a comm window opens** (a write shows with the next comm, no reload). Native at
  4K: the portrait frame 195..440 px (0.090 H top), the name lines from ~455 px - right under the bar's left end once
  the bar is moved there (21 Oct 2026, the cruise box over the portrait).
- **The comm window live** (verified in game 21 Oct 2026 against the Freelancer-Decomp hud_comm.cpp): the HUD's comm
  receiver (`exe::HudCommInstance` 0x6748F8, null outside flight) holds the player's channel at +0xB4 (+0x1BC its caption
  control "CommText", +0x170 the head body, +0x174 no-portrait flag) and its window (FCommWindow) at +0xEC: +0 open,
  +0x24 win_pos (HDE 0.7.1: -1.4746, 0.5265, -2.392 after HudShift), +0x30 btn_pos (0, 0, -1), +0x3C win_size (0.2,
  0.2), +0x44 open fraction. **Laid out every frame** from win_pos / win_size: the head renders into the viewport between
  the window's corners, so writing them moves and scales the head live (234 px at 4K natively; a flat or narrow size
  squashes the render, down to 2 px works). Its thin outline (`DrawFrame` 0x4CC440, the HUD chrome colour, ~130, 201,
  243) is a fixed 0.207-unit square around win_pos at win_pos's depth: its size follows the depth only. In a
  letterboxed scene (dock / launch animations) Dispatch gives a comm no window at all, decided at its arrival. +0x5B4 is the generic
  icon "LowEndCommButton" (`interface\HUD\HUD_genericcomm.3db`: a radio tower in a thin frame), an icon button: its mesh
  moves only through its position setter (`SetControlPosition`), not a written +0xA8. What shows (Dispatch 0x4CE000,
  Appearance 0x4CB250, Update 0x4CD9D0): a comm to the player, not from the player, with a costume (any of head, body,
  hands, accessories non-zero) and no letterbox opens the window - the live head, or the generic icon with the caption
  when no body can be built or character detail (PerfOptions slot 5, `0x67ED24`) is 0; a comm without a costume, chatter
  between others, or one during the letterbox opens none (audio only). Stations' dock replies carry a costume (an ATC
  officer). The caption = the ship's pilot name and its group name, else the object's name, else the message's
  caption IDS (record +0x40). **Do not `pub::SpaceObj::SendComm` a costume whose parts the mission has not preloaded**
  (the M06 buoy's `no_head, robot_body_a` outside M06 crashed the game twice; subtitles debug `comm`).
- **The comm head drawn elsewhere** (read in the disassembly and proven in a held world, 10 Dec 2026, `core\game\commwin.cpp`
  DrawHead): `HUD_Receiver` (vtable 0x5D764C) ticks in Update 0x4CD9D0 and draws in Draw 0x4CD8A0; a HIDDEN receiver still
  runs Update (vt[12] 0x406D10 jumps to vt[11]), so the voice and the head's motion go on with nothing of it drawn. Draw:
  nothing in a cutscene, with the nav map open or in a trade; else, with the window open, the outline (0x4CC440), the head
  (PerfOptions slot 5 above 0 and a body: `exe::CommPortrait` 0x4CC660, thiscall on the channel at +0xB4 with the camera at
  +0x4B8, the light at `*(+0x5B0)` and the plate's texture handle, `exe::TexRefHandle` 0x425640 on +0x474), the corners
  (0x4CD160), and over it the noise while window +0x4E is set (`exe::CommStatic` 0x4CC9A0, cdecl, a rectangle in screen
  pixels). The head takes its place from the camera's rectangle (camera +0xAC, set every tick by 0x4CC140), so with that
  rectangle set to 0, 0, w - 1, h - 1 it fills any target bound. The plate writes no depth: what only it covers still has
  the clear's. The head leaves culling and depth testing on (0xB44, 0xB71), the noise turns both off. King's
  head: 9 draws (plate, 7 of the body, noise), 1,798 triangles.
  **The head relies on the outline drawn before it** (decomp `hud_comm.cpp` DrawFrame; seen in game 22 Dec 2026): that turns off
  culling and fog and empties the light list, CommPortrait itself only depth and blending. HUD 2 draws near the end of the UI
  pass (inside 0x59E300, at its cursor 0x41F150), which turned the fog off at its start but whose draws leave culling on (the
  pipeline's CULLMODE 2 at every reading): without the outline the plate, whose face is turned away, is not drawn and the picture
  is black behind the head, in clear space as in a dark field. Tried apart at New York -40794, 3000, 64563: culling off alone
  brings the plate back, fog off alone does not. Whoever draws the head alone turns culling off first.
  **A state read from the device is not the pipeline's:** RP8 keeps what is asked (vt+0xF4 reads it) until its next draw, so
  FOGENABLE still read 1 there while the pipeline had it off; the live ships HUD 2 draws at that place are not fogged.
  "LowEndCommButton" is the receiver's child from the HUD's creation, "CommText" only from the first window on.
- **The objective banner can be moved while it shows:** its control "MissionObjectiveText" (created per showing) keeps
  its position at FlControl +0xA8 and the game does not reset it; written each frame, the banner types on in the new
  place. Its text starts 0.0125 H below the control's anchor (anchor 363 px, text 390-465 px at 4K, 16:9).
- **Target indicators and off-screen arrows** (traced 21 Oct 2026 with the controller's `findvt` / `watch` / `snap` +
  `diff`): one object, vtable 0x5D950C (`exe::VtHudIndicators`; 0x93C bytes, factory 0x4F28A0 registered in a class
  table at 0x5D9678, ctor 0x4E8FE0, dtor 0x4EA7B0; an embedded control at +0x38, vt 0x5D9454, overriding slot +0x24
  with 0x4F17C0; not in the named control list). Its per-frame code 0x4EC450 calls the alerts (0x4F1800 trail -
  `get_closest_trailing_ship` -, 0x4F18D0) and the indicators. Each indicator part is drawn by `exe::HudDrawPart`
  0x559900 `bool cdecl(part record, const Vector* pos, const Matrix* rot, float scale, int, float)` with pos in UI
  camera space (`exe::UiCamera` projects it: the code calls its vt+0x34). The part records come from the HUD's data
  by name (0x55A360 looks them up) into fields +0x7A0..+0x7D8 (the map is in core\flexe.h `VtHudIndicators`); the
  arrow function (0x4F0D85-0x4F128D, `this` in ebp) pins the arrows inside a frame ~211 px from the left / right, 157 px
  from the top and 2003 px from the bottom at 4K - under the bottom panels, the maneuver bar and the NeuroNet box - and
  draws the current target's health / shield bars after the parts (0x4F1322-0x4F17A9, immediate-mode quads) from the
  same position vector. The engine instances in the model holders (+0x450.. +0x540, 0x28 bytes each, vt 0x5D2EFC) do
  not hold the positions. The bottom panels' background images (TargetBackground, StatusBackground) do not project
  like their buttons (their depth does not nest the same way): anchor on the buttons.
- **One target's draw, 0x4EF030 (decompiled 6 Nov 2026, not verified in game):** `Targetable_Objects` has exactly five
  children (ctor 0x4E8FE0): `ReticleRangeText` (HudSmall, field +0x40C), moved and redrawn per label (vt+0xA8, vt+0x34),
  so name and distance ARE that control, and the four alerts (+0x410..+0x41C). 0x4EF030 draws the corners (+0x7A0), hats
  (+0x7B0), the waypoint diamond (+0x7B4), the bars as quads (rectangles +0x780..+0x79C), the distance (0x4EEF50), the name
  (cached +0x854 / +0x888, wrapped at 0.171) and the MP level (+0x8C0), and also plays the target sound
  (`PlayUiSound(0x24)`), runs the 0.3 s zoom-in and fills the lead list: the original must run. The bracket's scale is
  1 - (1 - s/100) x 0.25 with s from 0x4ECFD0 (about 300 x radius / distance, clamped 10..100): 0.775 to 1.0 of nominal,
  never the object's real size. Clicks do not depend on the drawing (0x4ED180 tests the mouse against each record ± s px;
  0x4EC450's cursor names come from it). Other objects get line boxes (0x4EBF70 -> 0x4EADA0), no name (0x4EE260: only
  a group member's under 3,000 m). The two waypoint records (+0x380, +0x3B4) draw through 0x4EBDE0 and 0x4F0620.
- **The lead crosses and the aim snap (decompiled 28 Nov 2026; verified in game 28 Nov 2026, HDE 0.7.1 at 1920x1080, SaveG004,
  instance 16, lane centreprobe: `research\experience\runs\centreprobe_b\` .. `centreprobe_e\`, sheets
  `centreprobe_c\sheet_crosses.png`, `centreprobe_d\sheet_pinwheel.png` and `sheet_target_cross.png`,
  `centreprobe_e\sheet_reload.png`):** 0x4EC450 fills a std::list at +0x914 (count +0x918) every frame with the objects of "The lead
  points" below whose point lies inside the player's gun range (a dynamic asteroid: get_type 0x20000000, vtable 0x5DCCDC, whose RTTI
  (locator 0x5EE150, type 0x613908) is `CliAsteroid::DynamicAsteroid`; id 0; no cross). A node (0x28 bytes): +8 a
  watcher of the object (IObjInspect + 8), +0x10 the world lead point, +0x1C / +0x20 its projection in pixels (floats; off-screen
  values are kept). `exe::LeadCrossDraw` 0x4F2070 then draws two red lines per node (colour 0x679BA8; each line 0x5A2940 ->
  0x5A2A40, a quad strip), not on a lane or in cruise: half-arm W x 1/640 (0x5D966C) x 6 (0x5D4F08) on the
  player's target (IObjInspect get_target, vt slot 29), x 2 on others whose get_type has 0x55F0000 (fighter .. transport, mining;
  not capital, not asteroids), none else. Measured at 1920x1080: the target's cross 28 x 28 px
  (`centreprobe_e\reload_3_rehooked.png`: the target the only ship node, off the cursor; with HUD 2 on, the target's contact badge
  covers most of it: `centreprobe_d\sheet_target_cross.png`), the others' 9-10 px (10 crosses, runs c and d). W is not the
  screen's width on HD Edition: the file's two `fild [0x610850]` (0x4F211F, 0x4F2141) read `[0x061040C0]` in the running game,
  JFLP's DWORD of H x 4/3 (ui.md "the UI camera": JFLP re-points about 35 width reads), 1440 at 1080 (`centreprobe_f\facts.txt`,
  `centreprobe_g\facts.txt`: code peeked before any `leads`, the constants 0.0015625 and 6 as in the file). So 13.5 and 4.5 px
  half-arms: 27 and 9 px (+1 the line's own pixel) = the 28 and 10 measured; vanilla 1.1 (no JFLP) would use the width (from the file's code, not run). Skipping 0x4F2070 removes every cross (8 of 8 frames) and changes nothing
  else: 0x4F2220 still snaps - the aim point +0x91C equals the target node's world lead to the 0.1 m printed, +0x928 = 1, band
  +0x92C -1, the cursor `fire` (also on an asteroid's lead: band 0, `fire_neutral`, the aim then on the cursor ray, not the node).
  The autopilot's aim holds the cursor on the target's lead, so HUD 2's `fire` reticle (skinover.cpp DrawReticle, FormSpokes: the
  red "pinwheel") stands on the target's cross; `uiskin cursorskin 0` shows the game's own fire cursor there instead: a red ring
  with four ticks and a centre dot - the cross inside it is the lead cross (`centreprobe_d\sheet_pinwheel.png`).
- **The lead points: who gets one, where it lies, what the cursor snaps to (decompiled 9 Dec 2026; HUD 2 works the same points out itself,
  `core\game\aimlead.h`, and the TEST ONLY verb `leads` reads both: held worlds, HDE 0.7.1, 1920x1080, 9 Dec 2026, 360 frames, 2,540 readings,
  two gun sets: 0.002 px apart at worst, the same objects on both sides but a missile just fired, which HUD 2 has one frame earlier; the snap
  alike 132 of 132).** The point, Common.dll `CShip::get_tgt_lead_fire_pos` 0x62B1290:
  the shot leaves the ship's own position (never a gun's mount) with the ship's speed added, flies at the MEAN `muzzle_velocity` of the
  working guns whose munition does not seek (0x62B14F0) and meets the object's centre of mass (the selected part's when one is selected):
  |R + V t| = s t, the earlier time after now (`CEGun::ComputeTimeToTgt`); in range when the point is nearer than the LONGEST
  `CEGun::GetMunitionRange`; only launchers mounted: the object's own position against their longest range. Three places fill the list: the
  scanned contacts (0x4EBF70: centre of mass on the screen, targetable, inside the scanner's range; a ship only when hostile, a guided
  missile only when it flies at the player, a mine always), the player's target (0x4EF030: whoever it is, no base, planet, ring or gate: type
  & 0xFDFF), the dynamic asteroids (0x4F1DD0: their position on the screen, collision on). The aim snap 0x4F2220: of the points whose mark
  lies within 0.003 (the target) or 0.002 (others) of the cursor, squared, in shares of the screen, the one nearest the camera; nothing behind
  a thing slower than 5 m/s under the cursor; the guns then aim at the point itself within 0.001, else along the cursor's ray at its distance.
- **When the list is filled, against FLvibed's passes (verified in game 28 Nov 2026, HDE 0.7.1, SaveG004, instance 16, lane ud-r5s2:
  `research\experience\runs\ud_r5s2_b\order.txt`):** in 600 of 600
  flight frames the order was core's frame with HUD 2's Update, then the lead draw (inside 0x4EC450, VtHudIndicators slot 6 at 0x5D9524), then
  the under-HUD pass (HUD 2's RenderUnderHud), then the overlay (HUD 2's Render): the ships and the camera stand from the lead draw to the
  overlay, so a point worked out in Render is the game's of that frame.
- **The off-screen arrows go when their part records are null (verified in game 28 Nov 2026, same run, paused: `ud_r5s2_b\sheet_paused.png`):**
  the arrow function tests every record before use (0x4F0D85-0x4F128D, the waypoint draw 0x4F0620), so nulling +0x7A4..+0x7D8 but +0x7B0 and
  +0x7B4 (core\flexe.h VtHudIndicators) removed the target's arrow and a second marker, and the target's bars beside the arrow stayed (the
  skip lands at 0x4F1295, where the bars start); put back, both return. Those bars are quads of two rectangles of the arrow's own, hull +0x608..+0x614
  and shield +0x618..+0x624 (four floats each, written once by the ctor at 0x4E9CC5-0x4E9D1F, read only at 0x4F13DA-0x4F17A9): zeroed, they go, and
  return when put back (held world, SaveG004 and SaveC701 at 1920x1080, 9 Dec 2026). The hat +0x7B0 (0x4EF030 hands it to HudDrawPart untested; HudDrawPart
  returns at once on a null record, 0x559908) showed no hat in the frames taken, with or without it: its look is not verified.
- **What the off-screen arrows point at (decompiled 28 Nov 2026 through the shell twin, not verified in game):** the arrow code
  0x4F0D85-0x4F128D lies in `void thiscall 0x4F0900(VtHudIndicators*, IObj* obj, record* rec, bool current)`, whose one caller is the
  indicators' draw 0x4EE260. That draw hands 0x4F0900 each record of the contact list (+0x374, stride 0x34) whose on-screen byte +0x2D is 0,
  `current` set for the player's target, and the target itself once more when it is not in the list (its record built on the stack, placed by
  0x4ECFD0). Inside, the subject picks the art (core\flexe.h VtHudIndicators): the target's arrow +0x7A4 with its outline +0x7A8 and arrow hat
  +0x7AC (+0x7C8 PlayerArrow instead for a player's ship); a loot +0x7BC on +0x7D0; a player +0x7C8 on +0x7D8; a waypoint +0x7B8 on +0x7D4
  (scale 0.05, 0.1 for the target); any other listed object NSTargetArrow +0x7C0 on +0x7CC, its hat +0x7C4. For a non-target 0x4F0900 returns
  early on flags of the record and the object (record +0x2C / +0x30 / +0x31 / +0x2E, the object's type bits; a facing test against -0.6):
  which listed objects get an arrow is not read further here. The waypoints' marks are two records beside the list, rebuilt each frame by
  0x4ED180 in the list's 0x34-byte shape with a standing byte +0x2F: +0x380 the first entry of the player's waypoint list when it is in the
  player's system (at its object's position when it has one), +0x3B4 the current objective's navmarker in the player's system; 0x4EE260
  draws each on the screen by 0x4EBDE0 (the diamond) or off it by 0x4F0620 (the waypoint arrow). HUD 2 reads the target's bearing and these two
  records (core\game\indicators.h Bearing, ReadWaypoint; Model tMark.ang, wMarks). The second record takes, of the objective's current entry, its
  base ('B') or its object ('R', the object's place), else its navmarker ('N', 0, 0, 0 included: 0x4C52D0, 0x4C5110). It never enters the player's
  list, and an objective that only names an object the mission marks has no record at all (M01a "Fly to the Transport USV Brandt", type `ids`
  with Act_MarkObj: both records down in game, HD Edition 0.8, 21 Dec 2026; the classic HUD shows the object's mark alone). HUD 2's place for it:
  indicators.h ReadWay.
- **The marks on ships and loot, and who gets an arrow (decompiled and seen side by side in the bench's world, HD Edition 0.8, 1920x1080, SaveG004 and
  SaveC702, 20 Dec 2026):** 0x4EADA0 (`ContactBoxDraw`) draws the corners on every listed object in view but the target; skipped, nothing but the corners goes:
  the lead list holds the same ships and asteroids, and the aim snap still runs (15 readings of `leads`, skipped and not).
  Colour by standing; yellow under the mouse (no name is written there) and for whoever speaks on the comm now (box and arrow alike: 0x4CC880 asks both
  channels' speakers). Arrows off the screen:
  the target, every object at standing -0.6 or under, every one the mission watches, every player; never a planet, docking ring, gate or waypoint.
  HUD 2 draws all of these itself (modules\hud\src\h2\h2_marks.cpp, h2_travel.cpp) and skips the game's only while its own do (core\game\hudvis.h SetMarksOff).

## A whole docked frame's draws from the game's records
*22 Nov 2026, HDE 0.7.1, instance 14; bench unit E2, bench E2.*
- **Where a control's mesh stands is the engine's, read back:** DALib's `IEngine` (the import 0x5C6D90 holds the address of
  the exported pointer) holds each interface mesh instance's pose. The FlControl base setters hand it over: 0x5A0880 (vt+0x14)
  stores the position at +0x60 and passes +0x60, or +0x60 + +0xA8 when the byte +0x2F4 has bit 0, to vt+0x8C
  (SetInstancePosition), then vt+0x6C (UpdateInstance), then calls every child's vt+0x14 with the same position; 0x5A0950
  (vt+0x1C) copies 9 floats to +0x3C and passes them to vt+0x94 (SetInstanceOrientation) (decompiled). Classes with their own
  setters (icon button 0x55B4A0, image 0x5896B0, texts, ToolTip) hand over other values, so the bench reads the result:
  vt+0xA0 GetInstanceTransform returns 12 floats, the 3 x 3 (rows) then the position (the game's own read at 0x45DA50, which
  hands the same 12 back through vt+0x9C after a model swap). Read at the cursor pass for a control whose holder (+0x80) loaded a
  model (+0x84 its instance), it gives the WORLD of every one of the control's draws (the capture's level 2, frames of the docked
  walk). Slot numbers as the decomp's `IEngine` (`src\include\engine\engbase.h`) lists them; vt+0x88 GetInstanceExtent
  (instance, 0, &radius, &centre).
- **The image control (vt 0x5E4D7C) draws through 0x588770** (decompiled): nothing unless game options 9, 6 and 0x15 hold, nothing with
  +0x84 (its drawing's handle) -1: set for one UI pass and put back, it hides the control and leaves its state bits to whoever shows it
  (seen on a world, 20 Dec 2026). The file it was built from stands at +0xD0, as a button's;
  lights cleared; scale = +0x418 / the instance's extent (vt+0x88) when +0x418 is not 0, else 1. With +0x34B set it draws in its
  own **3D view**: the box (+0xB4 halves) around the instance's position projected through the UI camera (0x67DBF8, its
  vt+0x34), each edge truncated and moved 2 px in, is the viewport (measured: 821,208 55 x 63 for a dealer row's icon at
  1280x800, the inclusive rectangle); its camera's field of view 35 deg (`CamSetFov` with 0x420C0000), measured as P11 =
  1 / tan 35 deg and P00 = P11 x h / w; near / far the UI camera's (0x67DC9C / 0x67DCA0); the mesh moved to (0, 0, -87)
  (0x420FD0 with 0xC2AE0000) for the draw and put back after, so its WORLD is diag(s, s, -s) at z 87 (measured s 1546.5).
  The dealers' item icons are such views.
- **The pass's own switch:** UiRender reads [0x67DCF0] at 0x59E30A (`mov eax, [0x67DCF0]`, after its entry's `mov eax, 1008h` /
  `call` stack set-up) and draws nothing while it is above 0. FLvibed's HUD 2 draws its under layer in its hook at the entry
  (core\host\router.cpp UiRenderHook), so 0x59E30A is where the game's own drawing of a frame begins.
- **The font table holds what the next fit realises:** the list at [0x61651C] (an entry at node + 8: nickname + 8,
  fixed_height + 0xD0) is what FLvibed's game text size writes (modules\hud\src\extras\gametext.cpp: 125 % in the walk), so a
  docked frame's fonts realise at the table's heights, not fonts.ini's (SubHeader lfHeight 36 against 28 at 1280x800).
- **The icon button (vt 0x5E15F4) draws through 0x55AF90** (decompiled 22 Nov 2026): it returns
  before anything, its children included (their draw 0x59E5C0 comes after the checks), unless game options 6, 9 and 0x14
  are all set, state bit 1 (+0x6C & 2) is set, +0x331 bit 0x10 or state bit 0 is set, and not both +0x333 and +0x334. Then
  the children, then its own art: +0x331 bit 0 clear through 0x559AA0 in its state's colour (+0x330's bits: disabled grey
  0x808080, the rollover / selected colours of 0x561DA0, +0x336 an own colour +0x370), +0x332 turning about the upright Y axis
  (corrected 21 Dec 2026 from the decompile of 0x55AF90; it said "around Z": the draw writes the rotation vector (0, +0x33C, 0)
  through `RotateMatrix` into the mesh holder's orientation. +0x33C the angle in degrees, +0x340 the speed, 180 a second from the
  constructor 0x55A560; with +0x330 bit 0 set (the pointer on it) the angle grows by the capped frame time x the speed; off it
  the angle goes back at twice the speed the shorter way (at or under 180 down, under 1 snaps to 0; over 180 up, over 359 snaps
  to 0); wrapped at +-360. +0x332 is set by property 0x36 with value 1 in 0x55BC30, sent by `NavBar::AddButton` 0x43F8E0 (the
  call at 0x43FC30) and `NN_MainButton::Create` 0x45B8F0. AddButton sends it only when its third argument is 0 (0x43FC0F reads
  [ESP+0x188], a non-zero value skips the call); `NavBar::Rebuild` 0x43F2E0 passes 1 for a hotspot that names a room or a virtual
  room and 0 for one that names none. Read in the game's memory (bench world, HD Edition, the game's own interface, 21 Dec 2026):
  the flag is 1 on Launch, Repair and the Neural Net box's first four buttons, 0 on Cityscape, Bar, Trader, Equipment and Ship
  Dealer; with the pointer bit set by hand a room's button stands still and only pulses its colour, Launch and a Neural Net button
  turn, and the back of the turned card shows mirrored (the room bar's models are flat cards of 4 points:
  `DATA\INTERFACE\Baseside\*.3db`). A dealer's own button inside its room: not read. The pulse's round: 0.6 s
  (`UiBlinkPhase` 0x59D570 = the clock 0x67DCE8 / 0.3 s, direction byte 0x67DCE4), from the normal colour (`UiColourNormal`
  0x679BB0: 87 C3 E0, its initialiser 0x561C00) to 0xB9B9B9 (0x679B78, written by 0x561DA0) to the colour at 0x679BA4 (F5 EA 52,
  its initialiser 0x561C60; each writes R first) and back, each channel a straight line over a quarter of the round (0x561DA0's
  asm: the bytes' difference x 2 x the phase, added to the first; film: blue 133,192,223, yellow 243,231,86). Rollover colour: +0x330 bit 1, or bit 0 with +0x331 bit 8 (set by the
  constructor: +0x331 = (old & 0xEE) | 0x0E), takes the pulse blend of 0x561DA0; +0x330 bit 0x40, or +0x330 bit 4 with +0x331 bit 4, first:
  the selected yellow; the control's Flags bit 0 clear (disabled): 0x808080; +0x330 bit 0x20, Init's noColourChange: white). The lists' filter
  buttons are such icon buttons (`CreateIconButton` 0x5A0C90 with noColourChange 0 and no property 0x36: HUD_ContactList's five,
  0x4CF96C .. 0x4CFB20; the inventory's Filter_* in 0x478100, 0x478BA2 .. 0x478D5D), so they pulse under the pointer and never turn
  (read 21 Dec 2026, not filmed in the game's own interface); a table's head row is never hovered (UIFastTable 0x58E5A0 sets
  +0x4E8 / +0x4EC only on a row whose first flag byte is set). +0x331 bit 0 or +0x337 also 0x434630. **0x559AA0 draws the part record at [+0x338] first**
  (`exe::HudDrawPart` 0x559900 at the instance's position, scale = the record's +0x20 (0: the instance's extent) x sqrt 2) and
  the holder's mesh (0x59EFA0) only when that draw returns false: so a NeuroNet button such as NNInventoryButton draws a
  part, not its UI_NN_inventory mesh. In the docked walk's records (instance 14, 180 frames, the rule applied to the
  bytes) the room button of the room the player stands in (RoomControl1, state 0x0A, +0x331 0xEE) fails it in every frame,
  RoomControl2 / 3 in the frames where their state lacks bit 0; checked against the game's draw lists of 37 frames: each of
  the 51 controls the rule leaves out had no game draw (`flbench classic frame`'s level 2).
- **The image control's own art (0x588770, after the checks above):** two colours, both the normal one unless +0x348 is
  set (then +0x410 and +0x414); the second becomes the selected colour with state bit 0 clear, the first white with +0x346.
  With +0x344 clear the mesh in the first colour through 0x59EFA0 (+0x2D1 set: first 0x421DD0, and with +0x34C ZFUNC ALWAYS /
  ZWRITE on and the Renderer's vt+0x1C draw instead); then, with +0x345 clear, a second draw of the same instance in the
  second colour (0x434670, or 0x434630 with +0x2D1 set).
- **An interface model's texture as the device holds it** (22 Nov 2026, bench unit E2; the bench's
  `tools\bench\classic\texfmt.h`): Shading.dll's load_tga_mips (0x6EBF670 at Shading's base 0x6EB0000) reads a TGA level's
  source format (colour-mapped: P8; 24-bit: R8G8B8; 32-bit: A8R8G8B8) and maps it to a format class (0x6EBF110 over the table
  0x6EBEC10 builds); rp8.dll (0x6D047DF) lists each class's device formats in order and takes the first the device has: the
  opaque classes P8, R5G6B5, X1R5G5B5, A1R5G5B5, R8G8B8, A8R8G8B8 (no P8 texture on a Direct3D 9 card under dxwrapper: R5G6B5),
  'DAA1' A1R5G5B5, A4R4G4B4, A8R8G8B8; 'DAA4' A4R4G4B4 first; 'DAA8' A8R8G8B8 first. rp8's set_texture_level_data (0x6D0EA78)
  converts with its static D3DX8's D3DXLoadSurfaceFromMemory, filter NONE (TRIANGLE when the sizes differ): each channel
  rounded, c x max / 255 + 0.5, not truncated (the commodity icons' 64 x 64 textures byte-equal to that, 2,798 / 3,002 of
  4,096 texels differ with truncation). So a 24-bit or colour-mapped interface texture is R5G6B5 in the game: up to 4 levels
  off an 8-bit decode. Measured over the docked walk's model draws (proof2_1280x800): R5G6B5 136, A8R8G8B8 101, DXT1 171.
- **A material's blend and alpha test come from its opacity and its texture's format** (decomp `src\Shading\Material.cpp`
  FMaterial::ApplyOcFlag / Setup, format table `ShadingInternal.h`): Oc below 1 blends; else a texture with alpha blends unless
  its alpha is one bit (A1R5G5B5, DXT1), which alpha-tests at ALPHAREF 0x80 instead. Measured: every A8R8G8B8 draw blended
  (101 of 101, DcDt materials included: the vendors' video screen), R5G6B5 only with Oc, DXT1 at ALPHAREF 0x80 in 135 of 171.
- **SwappedMaterial (0x42D4F0, "SwappedMaterial.cpp")** sets a material's texture at run time: thiscall(this, texture,
  file), this+0 the material's name; it loads `texture` from `file` (a UTF texture library) into the texture library and
  writes the name as the material's Dt_name (0x42D1D0 through Shading's material library). Its only callers are the mission
  vendor (0x48D140: MV_vidmaterial, the mission's icon texture `MissionVendorProperties::get_icon_texture`, from
  Interface\NeuroNet\MissionVendor\MissionVendor.txm) and the news vendor (0x4A5580): the video screens' model file
  (mv_videoscreen.3db) has no Dt_name of its own.
- **A `Cmpnd\Cons\Fix` joint's 3 x 3 is stored for column vectors:** the game's WORLD of a compound interface model's part
  (ScaledBackground's INV_biginforcard_center.cmp, proof3_1280x800 frame 98) holds the file's rotation transposed in Direct3D's
  row-vector form (its off-diagonal terms, 3e-8 .. 3e-6, with the opposite sign); the offsets compose through the parent's.
- **The icon button's state colour reaches the draw as the material's ambient:** 0x559AA0 (called by the icon button's draw
  0x55AF90 only) writes the colour's bytes / 255 to the control's +0x94 / +0x98 / +0x9C / +0xA4 (the mesh holder +0x80's
  floats) and draws through 0x59EFA0; the draw's D3D material holds them as its ambient (Filter_Weapons selected: ambient 1, 1,
  0; the other filters and the mount toggles 0.529, 0.765, 0.878 = UiColourNormal), diffuse the material's own. The image
  control writes the same floats from its first colour (0x588770) before its draw.
- **Which materials take the holder's colour: those Shading makes as flmaterials.dll's HUDIconMaterial** (22 Nov 2026, audit
  bench unit E2). The mesh loader 0x59EC80 gives every engine instance of a holder's model the holder's +0x14 (the control's
  +0x94) as its user data (CompoundInstanceAnalyze with the callback 0x59EC60 -> Engine vt+0x7C SetInstanceUserData). The
  DACOM ini's `[MaterialMap]` picks a material's class (Shading's ParseMaterialMap / RemapType, decomp
  `src\Shading\MaterialLibrary.cpp`: "name = <regex> = <class>" on the lower-case name, "<regex> = <class>" on the type, the
  last line listed that matches wins); HD Edition's and vanilla's EXE\dacom.ini hold `name = ^ui_.* = HUDIconMaterial`. That
  class's bind (FLMaterials.dll 0x66F8030, read in the disassembler) reads the instance's user data (Engine vt+0x80) and puts
  its 4 floats in the D3D material's ambient and the fifth (+0xA4) in its diffuse alpha, then blends unless that alpha is 1 or
  more and the material's own flag (Oc below 1, or a texture with alpha of more than one bit) is clear; it sets no alpha test.
  Every other class keeps Shading's ambient (Dc when the file sets it: setting Dc copies it there, else white). So the job
  board's `UI_MV_*` / `UI_MIS_*` icons and the filters take the colour, ScaledBackground's `INV_*` / `HUD_frame` and
  `INV_cargofull` do not, whatever the control class. Librelancer applies an interface model's tint to its HUDIconMaterial
  materials only too (`src\LibreLancer\Interface\Rendering\DisplayModel.cs`).
  **Not the whole story: Player Status' reputation bars** (23 Nov 2026, the classic renderer design; capture
  `research\experience\bench\proof\cae54b0bc201c235\runs\1280x800_windows0\capture\frame_6.draws.txt` draws 647-679). Each
  `PlayerInfoUnfriendlyBarN` / `PlayerInfofriendlyBarN` (image control, models PSTAT_grandienthate / love.3db, one material
  PSTAT_gradienthate / love, type DcDt, no Dc / Oc, an R5G6B5 texture) is drawn TWICE, and neither draw is the image
  control's first (corrected 23 Nov 2026, the classic renderer design; MENUS 2 had read the bytes wrong). The bars' records hold
  +0x344 = 1, +0x345 = 0, +0x2D1 = 0, +0x34B = +0x34C = 0, and their holder floats +0x94 .. +0xA4 all 1.0 (the `r` / `r2`
  lines). (1) In WindowBaseDraw, 0x588770 skips its first draw (+0x344 set: 0x588A99 JNZ 0x588C29, the colour floats not
  written) and, +0x345 and +0x2D1 clear, calls 0x434670 (0x588C77), which draws the mesh twice: 0x433F40 with an
  "appearance" material the engine hands out (Engine QueryInterface 0x5CAD80, its vt+0x20 the material, vt+0x4C
  SetParameterValue(0, the colour) and (10, colour.r != 0)), in a colour 0x434670 zeroes itself (0x434697 .. 0x4346A6), its
  fifth argument 0 giving ZFUNC ALWAYS and ZWRITE 1 (0x433FB5) - the D3D material diffuse 1,1,1 alpha 0, ambient 0,0,0,1,
  ALPHABLENDENABLE 1, the mesh's own texture: no pixel - then 0x434310 the wire (VMeshWire, a line list) in the second
  colour. So pass 1's block is that appearance material's, not PSTAT's: Shading's DcDt bind and the user data were never in
  it. (2) NN_PlayerInfo's draw 0x4A8200 (nothing unless game option 0xA) after WindowBaseDraw, per shown row (scroll +0x420
  + row < count +0x41C; the table at [+0x410] = {faction, standing float} pairs): s >= 0 (or unordered: TEST AH,5 / JP)
  the friendly bar [+0x37C + 4 row], else the hostile one [+0x364 + 4 row]; ZENABLE 1, ZFUNC ALWAYS, ZWRITE 1, the bar's
  frame as the GL layer's matrix (0x422690: +0x3C, +0x60 + +0xA8), texture off, blending ONE / INVSRCCOLOR (0x4220C0(2, 4)),
  colour 0,0,0,10, one quad at z 0.001 over the EMPTY part of the bar (hx = +0xB4, hy = +0xB8: friendly x from hx - 2 hx s to
  hx, hostile from -hx to hx + 2 hx s) - no colour (black x ONE + screen x 1), only depth - then ZFUNC LESSEQUAL and Renderer
  vt+0x1C(UiCamera, the bar's +0x84, 1.0, 0, 0, 0): the bar at its own material (diffuse and ambient 1, no blending), seen
  only where the quad left the depth alone: the filled part. The bench models both (tools\bench\classic\frame_verb.cpp
  AppearanceDraw, kPlayerInfoDraw); the capture records the table (`standings` lines, flmptest_classicref.h).
- **A control's records read after the UI pass are not always what its draw saw:** in the equipment window's first drawn
  frame the mount toggle's draw (0x59EFA0, its holder +0x80's instance +0x84) holds a mount.3db instance and the records read
  at the cursor pass an unmount.3db one (the capture's `meshdraw` lines, proof6_1280x800 frame 57); the next frames agree.
  The bench's capture logs each mesh draw as 0x59EFA0 sees it (thiscall(holder, camera, char, float scale, flags), ret 10h).
- **A texture name is one texture while any loaded model holds it, and the first file loaded wins** (22 Nov 2026, bench unit E2
  "E2 part 5"). Several interface files carry a texture of the same name (`question.tga` in Inventory\question.3db,
  HUD\hud_infocard.3db - these two byte-equal, 128 x 128 in 3 levels -, NavMap\NewNavMap\nav_legendtoggle.3db - a different
  32 x 32 picture - and nav_info.cmp, multiplayer\trade\trade_question.3db and the `_flaticons` / `_darkhud` twins, not compared). A model's textures load as one group with its
  materials and are freed with them (decomp `src\freelancer\Client\client_cliobj.cpp` LoadMaterialTextures /
  DestroyMaterialEntryResources: TextureLib LoadTextureGroup; GarbageCollect, then MaterialLib DeleteGroup); the texture
  library reuses an existing name's record (`src\Shading\TextureLibrary.cpp` LoadTextureRecord, by the name's CRC), holds one
  reference per group (CreatePlaybackGroup) and destroys a record no group holds (GarbageCollect). So the equipment window's
  ShipView_Info draws Inventory\question.3db's question.tga (proof6_1280x800 frame 57: the game's texture byte-equal to it in
  all 3 levels) because the nav map's groups that loaded the name first were freed before.
- **The interface camera's projection is rp8's set_perspective of the UI camera's vertical half-angle:** 0x422820 hands
  Pipeline vt+0x94 the camera's vertical half-angle (UiCamera +0x9C: 21.092247 at every size with jflp.dll, which keeps the
  4:3 vertical), its ratio (+0xA0) and its planes 0.1 / 1000; [5] = float(1 / tan(pi / 180 x angle)) in double, [0] = [5] /
  ratio in double, the depth terms in floats with 1 / (far - near) first ([10] 1.0000999, [14] -0.100009993: the decomp's
  doubles give 1.00010002 / -0.100010008). A compound's child world is x86math's MulTransform(the parent's world, the child's
  joint) in its own x87 sum order at single precision (decomp `src\x86math\x86math.cpp`, EngBase FUN_0661F250); one ulp off in
  either moves an edge pixel at 1920 x 1080 (ScaledBackground: 1-3 pixels, max 29).
- **HD Edition's dxwrapper deletes every Direct3D 8 state block when a caller's Release looks like the app's last one**
  (dxwrapper 1.3.7700.25, d3d8to9's device Release at dxwrapper+0x12CE60, disassembled 22 Nov 2026; the chain d3d8.dll stub
  -> dxwrapper.dll -> ReShade's d3d9.dll -> the system's): it reads the proxy device's references (AddRef + Release) and, when
  they exceed its state blocks (+0xD4) + pixel shaders (+0x94) + +0xEC by exactly one, deletes every pixel shader, vertex
  shader and state block before releasing. Its state blocks hold no reference there (measured, docked: 2 references = the
  game's + a QueryInterface's, 1 state block = HUD 2's), so any balanced AddRef / Release of the device (a QueryInterface,
  GetDevice + Release) while the game holds its one reference deleted HUD 2's state block of then (core\ui\hud2_kit_d3d8.cpp
  `g_stateBlock`, kept across frames); its next CaptureStateBlock (dxwrapper+0x12EAB0 -> +0x13AE0) reads freed memory and
  faults once the heap reuses it: the reference capture's device search did exactly this. FLvibed makes no state block any more (docs\game\rendering.md "State blocks").

## The interface's text
*Read 22 Nov 2026 in HDE 0.7.1's exe; proven byte for byte, instance 14; bench unit C2, bench C2.*
Read in the disassembler (Freelancer-Decomp's `font_imp.cpp`, `font_atlas.cpp`, `font_string.cpp` as the reading aid) and
proven by the bench making the same GDI calls (`tools\bench\classic\text.*`) against the game's own text calls and
pages logged by the reference capture (`textbox` / `textpaint` / `numpaint`, `tools\test\mptest\flmptest_classicref.h`): flight,
classic HUD, at 1024x768, 1280x800, 1600x900, 1920x1080, 1600x1200, 2560x1080, 2560x1440 and 3840x2160, 4 frames each
(63 distinct string textures); every logged layout, page and quad equal; every pixel the text writes equal to the game's frame (`tools\bench\classic\text_check.ps1`).
- **Fonts:** fonts.ini (`freelancer.ini [Data] fonts`) `[TrueType]` nickname / font / fixed_height, in file order (the first
  nickname wins, 0x4177B0). The game itself registers no font file: HD Edition's flplusplus.dll adds `[FontFiles]` with
  `AddFontResourceEx(FR_PRIVATE)`. LOGFONTA: weight 400, DEFAULT_CHARSET, OUT_TT_PRECIS, ANTIALIASED_QUALITY, the face name
  (0x415B22). **The pixel height is fitted per screen** (0x415A80 / 0x416110 / 0x416F50): target = the width of "In the
  beginning the Earth was without form and void." at height round(fixed x 600), x 0.00125f; from round(fixed x H) the height
  is stepped by 1 while that sentence's width over the font code's screen width approaches the target (stop within 0.001,
  on overshoot growing, at or below shrinking, at 4 px); final lfHeight = floor(step + float(fixed x H) + 0.5). Realize
  (0x415EA0) keeps the current font when the asked height equals the last asked one or the realised tmHeight. **jflp.dll
  makes the font code read the width H x 4 / 3** (`jflp.c` ADDR_FONT0..9: the fit, the shadow offset, the contact list's
  clip), so on HD Edition the fonts follow the height alone: HudSmall (0.029) lfHeight 21 / tmHeight 20 at 800 px high.
  FLvibed's own interface fit does the same where no other plugin fits the interface (vanilla 1.1 with FLvibed's display
  module, a screen wider than 4:3: `modules\display\src\interfacefit_sites.h` 0x415C27 ..): vanilla at 1280x800 paints
  ItemName (0.035) at lfHeight 25, SubHeader (0.0385) 28, PageHeader (0.045) 35, the width's fit 28, 33, 43 (the classic renderer design
  "PROOFS 4", the proof captures of `research\experience\bench\proof\647a25d28fb1feae`).
- **The flight HUD's text sizes** `[HD Edition seen live in a held world, 9 Dec 2026; vanilla 1.1 from its own fonts.ini through the
  proven fit, not run]`: the smallest text of the classic flight HUD is HudSmall - the weapon list, the contact list, the target's
  name, range and bars' numbers. Its fixed_height is **0.030 in vanilla 1.1 (BINI decoded), 0.029 in HD Edition** (Normal 0.035 /
  0.029, NavMap1600 0.015 / 0.025; every other font the same). The cell height GDI is asked for, the em it draws and the capital
  H's ink, px (the em and the ink by GDI's own metrics; HD Edition's ink read off the frames too, equal):

  | Screen | vanilla 1.1: cell / em / capital | HD Edition: cell / em / capital | HD Edition's weapon row |
  |---|---|---|---|
  | 800x600 | 18 / 14 / 11 | 17 / 13 / 10 | 14 px |
  | 1024x768 | 23 / 18 / 14 | 21 / 16 / 12 | 18 px |
  | 1280x720 | 23 / 18 / 14 (with FLvibed's interface fit) | 17 / 13 / 10 | 17 px |
  | 1280x800 | 24 / 19 / 15 (with FLvibed's interface fit) | 21 / 16 / 12 | 18.7 px |

  An em here compares with HUD 2's sizes, which are ems; a cell height does not (Agency FB at cell 18 is em 14).
- **Measuring:** GetTextExtentPointW on the font's own DC (0x415F60; the GetCharWidthW sum only on Windows 4 and older);
  the word wrap and the single-line test use each character's GetCharWidthW (0x416DC0, 0x4172B0).
- **A string's pages (0x4127D0):** one shared GDI scratch of cap x cap (0x412670: cap = the immediate at 0x412674, 256 in
  every build read), a DDB compatible with the screen, white text on black, TRANSPARENT background; ExtTextOutW(-x, -y,
  ETO_OPAQUE, clip = the tile) then GetDIBits as 16-bit 5-5-5 (top-down), each tile copied into an A1R5G5B5 texture with the
  top bit set on every pixel that is not 0 (so any grey is opaque: the alpha test GREATER 0 keeps all of it, blending uses
  alpha 1). A string wider or taller than the cap is a grid of pages (4K: "Starkiller Torpedo Launcher" 364 px = 256 + 108).
  A page comes from a pool (0x412CC0): the first free page at least the tile's size, else a new one of the tile's size
  rounded to a power of two (x > 64 starts at 128); so the game's page is often larger than needed and its unused part keeps
  an older string's pixels (never sampled).
- **The paint (0x412E50):** per page a shadow quad then the text quad, pretransformed (XYZRHW | DIFFUSE | SPECULAR | TEX1,
  z = rhw = 1), at floor(origin) + the page's offset - 0.5, the drawn part's size, texture coordinates 0..drawn / page;
  the shadow offset by 2 px when the font code's width is above 800 (0x412E8B; jflp's H x 4 / 3), else 1; the shadow's colour
  the string's +0x24 (0xFF080808), the text's the pass's tint [0x616674], both with their red and blue bytes swapped into the
  vertex and the tint's alpha. Clipped (0x404670) on x to [0, W - 1] (or the caller's trims), on y to [0, H - 1]. States:
  LIGHTING 0, COLORVERTEX 1, CLIPPING 0, ZWRITE 0, blend SRCALPHA / INVSRCALPHA, stage 0 MODULATE(texture, diffuse) CLAMP,
  MIN / MAG POINT (so under dxwrapper no multisampling), MIP the frame's stage-0 value.
- **The layout (0x4143C0 -> 0x4142F0):** a Font::String is painted in a box {x, y, width, height} with a horizontal and a
  vertical mode (1 centre: (box - size) x 0.5 + x; 2 right / bottom: box + x - size; else left / top); single-line: the whole
  text when at least one character fits the width (truncated to an integer); multi-line: the greedy wrap 0x418180 (line i at
  y + its height x i). The flight HUD's texts are single-line (the weapon list, the counters); the wrap was not exercised.
- **Numbers (0x4137A0):** a NumberString is printf output mapped byte by byte onto a strip "-.0123456789MK%/" that each font
  draws once as a string page (with the power-of-two check: it must fit the cap); its glyphs' spans are the running sums of
  their GetCharWidthW; painted glyph by glyph (shadow quad from the box's top + offset to its bottom + offset, glyph quad
  from the top to the bottom) at floor(origin) - 0.5. **The screen quads batch by texture:** every number string of a face is
  one draw (the weapon list's numbers, 38 glyphs: one draw of 76 quads), each string page its own draw.
- **The speed unit (text 1760):** the resources' string 1760 is `" m/s"` on HDE 0.7.1 (1759 "m", 1761 "Stats"; read in a
  held world 9 Dec 2026, `read 0 uistrip research ids 1760`); its leading space is the join with a number. The game appends
  it to a float made an integer (0x5B7EC0) and printed with L"%d" (0x5D0EC4) at 0x4842FE and 0x484851 (`push 6E0h`, loaded by 0x4347E0 from the
  resource handle [0x67ECA8], at most 255 characters), both in 0x484090, whose one caller is the info card's 0x47BA90: a
  stat line of an info card (which stat each is: not identified). HUD 2's arch takes its speed unit from it
  (`modules\hud\src\h2_reads.cpp` H2Reads, blanks trimmed).
- **Rich text** (infocards, the job board, the news, the chat window: a separate GDI path) is the next section; the flight
  HUD's one rich-text page (the chat window, vt 0x5CFFC4) is empty in single player (2048 x 512 at 1280x800, all zero).

## The rich text
*Read 22 Nov 2026 in HDE 0.7.1's exe, Common.dll and ximage.dll; proven byte for byte, instance 21; bench unit C2b, bench C2b.*
Read in the disassembler (Freelancer-Decomp's `rich_text_win.cpp`, `common_renderdisplaylist.cpp`, `common_rdlnodes.cpp`,
`common_textrender.cpp`, `common_rdlio.cpp`, `ximage.cpp` as the reading aid) and proven by the bench making the same calls
(`tools\bench\classic\rich.*`) against what the reference capture logs at each rich text control's draw (`richtext`,
`richnode`, `richfont` lines: `tools\test\mptest\flmptest_richref.h`): docked at Manhattan (SaveC701), classic HUD, the job board's
description, the news story and the NeuroNet's INFO (the base's composed card, 217 source nodes laid out into 319 with a scroll
bar), at 1280x800, 1920x1080 and 3840x2160 (`tools\bench\classic\rich_ref.ps1`). Every font, layout node, height and surface
texel equal; the tile quads equal at level 2 (`flbench classic rich`).
- **A display list** (RenderDisplayList, 0xC bytes {allocator byte, sentinel, count}; cells {next, prev, node}) holds nodes known
  by their vtables (Common.dll exports `??_7TRANode@@6B@` ...): TRA {+4 attributes, +0xC mask, +0x10 default mask}, TEXT (a VC6
  wide string: +8 pointer, +0xC length), TEXTPTR (+4, +8), PARA, JUSTIFY (+4: 0 left, 1 centre, 2 right), ATTRIB (+4: 0 push the
  current attributes, 1 pop, 2 clear), POS {+4 / +5 relative, +8 V, +0xC H}, CLIP (+4 a RECT), STYLE (+4 the id), RDLREF (+4 a
  list), IMAGE. A TRA applies `((attrs & ~def) | (defaults & def)) & mask | (current & ~mask)` with `defaults` the top of the
  attribute stack or the context's default (0x063286C0); a clone keeps `attrs & mask` (0x06328710).
- **The attributes:** bit 0 bold, 1 italic, 2 underline, bits 3-7 the rich font slot, 8-31 the colour as a COLORREF (so the
  text colour is `(attrs >> 8) & 0xFFFFFF`, 0x06328240). A RichTextWin's DeviceTRC starts from 0xFFFFFF00 (white, slot 0).
- **The styles:** a STYLE node is replaced in the layout by its style's list (StyleCollection::get_style 0x0632A4D0; a miss is
  an empty list). rich_fonts.ini `[Style]` (0x57E310): id = CRC16 of the name (CCITT from 0xFFFF), the list its `justify` (a
  JUSTIFY) then one TRA {attributes, the mask of the fields named, default mask 0}. **The exe's own 29** (ChatRegisterTextStyles
  0x468C20, called by the startup 0x5B1300 at 0x5B1CA0, just before rich_fonts.ini's reader at 0x5B1CAA, so the file's style
  wins an id both have: STYLE_CONSOLE 0x73F7, STYLE_PRIVATE 0x8283, STYLE_BUTTON 0x828B, STYLE_TITLE 0x1DF5, the LOCTABLE
  three 0x5203 / 0x3DBC / 0x867F): `PUSH attrs; PUSH id; CALL ESI` with ESI = the import of StyleCollection::set_style(unsigned
  short, TextRenderAttributes const &) (0x5C6310; Common.dll 0x0632A4B0 -> 0x0632A2F0: the list emptied, then one TRA
  {attrs, mask FFFFFFFF, default mask 0}); the attribute objects 0x66D94C .. 0x66DA14 (8 apart) are made by static
  constructors 0x45DF30 .. 0x45E26B (`MOV byte [d], flags`, the colour ORed into d + 1 .. d + 3), e.g. 0xD5EC = FFFFFF10,
  0x3EA8 = 1D1DBF01 (the red system lines). Five take the interface colours, copied in by the registrar: 0x679BB4 (87 C3 E0,
  a static constructor 0x561BE0) into STYLE_NN 0x9CA4 and 0x76EC (E0C38700), 0x686C (E0C38728, slot 5), 0xF64 (E0C38701,
  bold); 0x679BA4 (F5 EA 52, 0x561C60) into 0x3D0A (52EAF500). The last, 0x4433, is a list {TRA E0C38708 (0x468E2B ..
  0x468E46), JUSTIFY 1 (0x468EC6)} through set_style(unsigned short, RenderDisplayList const &) (0x468F54). The bench reads all
  of them from the install's exe (`ExeRichStyles`); seen equal to the game's: 0x9CA4, 0xF64 and STYLE_DIALOG.
- **The fonts** (DeviceTRC::mFont, exported, 256 x 0x7C: LOGFONTA, unscaled size, HFONT +0x40, TEXTMETRICA +0x44): 32 slots x
  the 8 bold / italic / underline variants; LOGFONTA charset 1, OUT_TT_PRECIS, ANTIALIASED_QUALITY, weight 700 / 400, italic and
  underline from the variant, the face from rich_fonts.ini `[TrueType] font = slot, face, size` over the built-in defaults
  (slot i: Vibrocentric 16 / 18, Arial Unicode MS 22 / 26 by (i + 2) % 4); lfHeight = trunc(size x float(H / 768)) with H the
  back buffer's height (InitializeRichText 0x06326340, ReinitializeRichTextFonts 0x06326410), no width fit and no jflp
  effect. The drop shadow (mDropShadowX / Y) = trunc(2 x H / 768): 2 at 800 and 1080, 5 at 2160. All 256 equal at three sizes.
- **The layout** (LayoutRichText 0x06326600; RichTextWin's vt[0xB4] 0x57B320 calls it with the box's pixel width - 4,
  origin 2, 0, not single-line, the wrap flag +0x494): nodes are measured (TEXT: GetTextExtentPoint32W; PARA: one empty line,
  tmHeight with its ascent) and executed into a line while they fit; a TEXT that does not fit is cut where
  GetTextExtentExPointW stops, back to its last white space (the space stays on the left), else moved whole to the next line
  when the line holds something, else cut hard; a PARA ends the line. Each line: height = max ascent + max (height - ascent),
  x by the JUSTIFY in force (centre `(width - line) / 2 + 2`, right `width - line + 2`), each run with a width given a POS
  {x, top + max ascent - its ascent}; TRA / ATTRIB nodes are copied in place. Seen: the 5-line job text 110 px, INFO 1387 px.
- **The draw** (0x57AB10, when the layout or surface byte +0x400 / +0x401 is set): the surface (+0x3D4: a DC and a bitmap
  compatible with the screen, both sides of the box rounded up to powers of two, 0x579E90) filled black, the origin set by the
  vertical alignment +0x408 (1 top, 2 centre, 3 bottom of the laid-out height; 0 keeps the scroll's origin -scroll), the laid-out
  list executed: every run ExtTextOutW(ETO_CLIPPED) twice, the shadow in 0x0A0A0A at +shadow, then the text in its colour;
  GetDIBits 16-bit 5-5-5 top-down, the top bit set on every pixel that is not 0, handed to the BigImage (SetFromBuffer).
- **The BigImage** (ximage.dll 0x06F81180 / 0x06F82060): tiles of the device's largest texture (TextureMaxWidth / Height;
  the last column and row a power of two), A1R5G5B5; the size is rp8's QueryDeviceAbility 6 / 7 (rp8 +0x414 / +0x418), made at
  0x6D020AB: the default adapter's IDirect3D8 caps MaxTextureWidth / Height (256 when 0; 0x6D02326 .. 0x6D0239B), at most 256
  when the MGS database (dacom.ini [RenderPipeline] MGSDB, HDE's EXE\FLConfigDatabase.txt) flags the adapter LimitTextureSize
  (0x6D02D9D .. 0x6D02E75), then dacom.ini TEXTURE_MAX_WIDTH / TEXTURE_MAX_HEIGHT (strings 0x6D6B698 / 0x6D6B684) when set;
  on the test PC through HDE's own chain (dxwrapper d3d8to9) 16384 x 16384, its NVIDIA card (vendor 0x10DE) the database's
  `unknown` nVidia block, no LimitTextureSize; drawn at the control's screen rectangle (+0x348) with source
  {0, 0, R - L + 1, B - T + 1} and destination {L, T, R + 1, B + 1}, one screen quad per tile through 0x404720 at -0.5, its y
  and v given bottom first; colour white and opaque (SetColor packs 0xFFRRGGBB, SetAlpha's byte goes under it). The tile's
  draw: the text pass's states with MULTISAMPLEANTIALIAS 0, MIN / MAG POINT, CLAMP. Seen: one tile for every box up to 4K
  (4096 x 2048 the largest).
- **From the install's strings:** an infocard is resource type 23 (a BOM dropped) parsed by Common.dll's XMLReader (MSXML's
  SAX reader) and the RDLX handler 0x0632B020: TRA (`data`, `mask`, `def`, `color` - `#RRGGBB` with each byte's two digits
  swapped, a name of 8, a number minus 1, `default` -, `font` n (1-based), `bold` / `italic` / `underline` true / false /
  default), TEXT (one node, its characters appended), PARA, POS, STYLE `id`, JUST `loc`, PUSH, POP. All 5,258 of HDE 0.7.1's
  cards parse; in INFO's list the base's two cards (65759, 65760) come out node for node, its last PARA dropped (the loader's);
  the market lines, the job board and the news are composed at run time.

## Rich text: how the game draws an infocard's styles
*Audit 84_, 12-13 Nov 2026.*
Decompiled [D] (Common.dll, 12 Nov 2026), not yet seen through a hook in game: the INFO window is expected to draw this way.
- **Fonts:** per rich-font slot eight GDI fonts, one per bold / italic / underline combination (the LOGFONT builder 0x063277F0,
  `ReinitializeRichTextFonts` 0x06326410, `DeviceTRC::static_set_font` 0x06327D50, the variant table 0x063ED608), drawn with
  ExtTextOutW; `DeviceTRC::execute_text` 0x06328240 picks `HFONT[attrs & 0xFF]` (slot x 8 + variant). Italic = `lfItalic`,
  underline = `lfUnderline` (GDI's rule in the text's colour, the shadow pass underlined too), bold = weight 700 against 400.
  ANTIALIASED_QUALITY, lfHeight = size x screen height / 768; every run gets a drop shadow 0x0A0A0A at 2 x H / 768 px first.
- **The TRA record** (BinaryRDLWriter 0x0632A970): bit 0 bold, 1 italic, 2 underline, 3-7 the font slot, 8-31 the colour as a
  COLORREF shifted up (0xBBGGRR00: #FF0000 arrives as 0x0000FF00). A card's `color="default"` loses its default flag in the writer
  and arrives as colour 0 under a set mask; `font="default"` as slot 0; a card's `font="n"` is 1-based (slot n - 1).
- **The styles:** id = CRC16 of the name; STYLE_NN 0x9CA4 = slot 0 (Arial Unicode MS 22) plain in 135, 195, 224, STYLE_NN_BOLD
  0xF64 the same in bold; both built into the exe (0x468C20), not in `rich_fonts.ini`.
- **The faces have no italic file** (HDE's DATA\FONTS: AGENCYB, AGENCYR, AGENCYR_CR, ARIALUNI), so the italic is GDI's synthesized
  oblique. Measured 13 Nov 2026 through GDI on AGENCYB.TTF / AGENCYR.TTF (700 / 400, 24 to 600 px): the upright glyphs sheared
  0.34 px across per px up about the baseline, every advance unchanged (GetTextExtentPoint32 equal upright and italic), no slope
  in the outline metrics; the underline at 1/8 em below the baseline, 1/16 em thick (otmsUnderscorePosition / Size). HUD 2 draws
  the same (`core\ui\hud2_kit.h` kStyleItalic / kStyleUnderline).
- **Bold on a face with no bold file** (slot 0, ARIALUNI.TTF, regular only) is GDI's synthesized emboldening. Measured 13 Nov 2026
  through GDI on the game's ARIALUNI.TTF, 400 against 700 (an 'l' stem at 0.4 of the cell; the script, git-ignored, in
  `research\experience\lanes_notes.zip`: `fixsmall_scratch\gdi_bold.ps1 -Font <ARIALUNI.TTF>`): the left edge kept, the ink widened to
  the right by 1 px from 16 to 48 px, 2 px at 96, 3 px at 200 (about em / 64, at least 1 px); every advance 1 px wider (24
  characters: +24 px at every size). HUD 2 draws its bold runs the same way over its already bold face, wider (0.025 em, at
  least 1 px) and with the advances unchanged (`hud2_kit.h` kStyleBold; the maintainer's "Synthetic emphasis", 13 Nov 2026).
- **In HDE 0.7.1's cards** (5,258, counted from `research\game\strings\resources.tsv`): one colour, #FF0000 (bases' CLASSIFIED, the
  zones' red bold warnings), plus `default`; italic in 261 cards, underline only in system cards (with bold), never on INFO.
