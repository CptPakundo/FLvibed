# Bases: rooms, characters, dealers, the docked pages

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Base rooms / characters*: Native use · Conversation flag · Room hotspots → controls · Launch · When the NavBar acts on a room button · The NeuroNet window manager's slides drop a close
- *Equipment dealer: buying natively*: The wheel reaches almost nothing · A rich text's bar · Scroll bars · The player's equipment list
- *The docked pages*: ShipViewControl · The list rows' item models · A model drawn with no game control · The model slot's facts · A dealer row's price exists only on the game's row of five
- *The INFO page's composers*: RdlAppendCard 0x57DA40 · RdlAppendText 0x57E2C0 · InfoMarket 0x476080 · ZoneAtPoint 0x4A1B50 · SectorText 0x48DC10 · AttitudeBand 0x45A490 · ShieldLevels 0x4D4B50 · ObjectVisit 0x4D4D00 · VisitLookup 0x4C4DA0 · ObjectNameIds 0x5472A0 · InfocardMapFind 0x458890 · FindObject 0x5416C0 · WaypointShown 0x4F42A0 · BaseNameIds 0x43BBE0 · MissionSolarsLoad 0x476C40 · Verified in game 12 Nov 2026
- *Screens: the dealers, verified in game*: Objects · The market · The price · The rows · Buying · Selling · The refusals · The level the window tests · Whether the level is tested at all differs by install · Not synchronous in single player · Not run · Mount, jettison, the final stage: window vs direct · InvMount 0x47F720 · The hardpoint a mount takes · InvMount's two branches · Jettison · Final stage · The purchase 0x483AE0

## Base rooms / characters
- Bar characters are 3D objects, not UI controls. Class vtable 0x5CB930 (constructors write it at
  0x443F79 and 0x4440E0). vt slot 10 = 0x445A90 hover-enter (sets `talk_*` cursor by type,
  +0x2F8 hovered flag), slot 11 = 0x445BE0 hover-leave, slot 12 = 0x445C10 click. Cursor strings
  at 0x5CBB6C.. (`talk_story`, `talk_mission`, `talk_rumor`, `talk_bribe`, `talk_blowoff`).
- Open: the room object container / picking loop that enumerates characters.
- **The room's camera** [game, 11 Dec 2026, instance 33, HDE 0.7.1]: the player's ship in a room is one object, [0x668A9C] (0 in a room without it; `exe::RoomShipAt`, the one symbol of it; 0x446BE0 only returns it); its +8 is the room, room +0x500 the camera:
  +0x14 half angle x, +0x5C nine floats (columns right, up, back), +0x80 position. Nobody writes it while no move and no scene runs: a pose written there stands. The game's move is 0x44BA60
  thiscall(room, camera name, done, a, b) / step 0x449990: 2.0 s, (1 - cos) / 2, straight line, slerp; its fields are room +0x1338 .. +0x13A0.
- **The room camera's move** [decomp RoomControlTrackCamera 0x44BA60 and RoomControlUpdateCameraMove 0x449990; game, 18 Dec 2026, world w45_2, Manhattan,
  peek/poke]: room +0x1338 byte moving, +0x133C its length (2.0), +0x1340 byte a skip may end it, +0x1344 its clock; goal +0x1348 quaternion (w, x, y, z: the camera's
  rows are its matrix), +0x1358 place, +0x1364 view angle (degrees), +0x1368 near, +0x136C far; start +0x1370 quaternion, +0x1380 place, +0x138C angle, +0x1390 near, +0x1394
  far (each read from the camera when the move begins); +0x1398 its end's call, +0x139C/+0x13A0 its arguments. Each step adds dt to the clock, then writes the camera
  from the start and goal fields as they are then (a start written mid-move is drawn by that step; equal start and goal quaternions give the goal, no NaN); a clock past
  the length writes the goal and runs the end's call. A move does not begin while one runs, and one whose start equals its goal ends at once without its call.
  FLvibed flies every move in a room with the player's ship through these fields (`roomship.h` SteerMove, EndMove; at the end it may lower the goal's near plane and,
  where the game's own goal view is cut open, move its place along its line of sight: `h2_dockcam.cpp` Land). A game view can stand behind a wall it sees through:
  ku_harajuku_station_deck's (ku01_04_base) equipment track view 0.37 m behind one, its line of sight blocked at 1.8 % of its length, the picture's foot a black block
  [world w57_5 render, 18 Dec 2026, lane_scratch\campath\d18_goal_game.png]. br05_02_base's equipment room has one view: its CHANGE VIEW moves no camera.
- **No window of the Neural Net's is drawn while the room's camera moves** [decomp NN_MainButton::Draw 0x45CA00, HudIsMousePickBlocked 0x45A740; game, 23 Dec 2026, instance 91, by peek]: a
  move sets 0x66D359 (the open window is kept, not closed) and the cursor is off ([0x6107DC] 0), and with the cursor off the box's draw ends before its children. The nav map opened in the 0.3 s
  in which a dealer's window closes is so open and undrawn for the 2 s the camera flies home; the game refuses to open it once the move runs. HUD 2's map ends such a move (`h2_dockcam.cpp` Unseen).
- **The equipment dealer's view**: opening flies to Camera_Track_1, CHANGE VIEW steps Camera_Track_n, closing flies from wherever the camera is to Camera_0 (own room) or Camera_Equip_Desk (deck).
- **The ship's hardpoints in the room**: ship +0x74 HardpointSummary (+4 count, +8 names, +0xC infos of 0x48 bytes: +4 position, +0x10 orientation), +0x78 count, +0x7C instances (-1 empty), +0x80
  archetypes; the model stands with its HpMount on the mark. A record's place is in the frame of the ship's PART it is on (a wing, an engine), not of the ship, and its ParentInstance
  (+0x34, Freelancer-Decomp `common_goods.h:75`) reads 0: the list is the model's [game, 17 Dec 2026, instance 32, the Defender's 37]. The place in the room: the ship's file, the parts at rest, by
  the live root (`roomship.h`; 7 ships in 7 rooms, every hardpoint within 1 mm of a second reader).
- **The room camera's other fields**: +0x1C near, +0x20 far, +0x24 / +0x28 the tangents of the half angles as drawn (the wide screen's fit in them) [game, 17 Dec 2026]. +0x1C is the near plane
  drawn: written 13 m on the bench, the ship's hull and the floor before it are cut away, read back 13.00 (`hud2 core cam near 13`; lane_scratch\campath\near_ab.png) [bench, 19 Dec 2026]. The
  rooms' own views carry their own near planes: 1 m in most, 0.3 m in ku_battleship_deck's first view (with a 4000 m far plane), up to 10 m on the landing pads' track views [bench, 18 Dec 2026,
  the sweep's rooms]. The game's move starts from the
  pose the camera has, ours too: no jump. It runs to the desk and, the window refused, back, and reads as a scene (the room buttons off) while it does.
- **The room's model** [data, game, 17 Dec 2026, seven rooms]: one .cmp for walls, floor and pillars. universe.ini [Base] -> its file's [Room] -> the room file's [Room_Info] scripts (.thn) -> the names in
  them that `petaldb.ini` lists as `room = name, file`. The engine names a live model by its root part's file name in the .cmp (`Cmpnd\Root\File name`; Manhattan's `Root_equip021001181746.3db`): IEngine
  slot 52 walks the models that hang on no other (-1 starts and ends), 25 an instance's archetype (counted: 15 frees it), 16 its name. Carts and show guns are models of their own (`h2_dockroom.*`).
- **A mounted item out of the picture** [decomp EngBase.cpp; game, 17 Dec 2026]: a child's matrix (slot 39) is made anew from its joint at every update, so writing it alone does nothing. The joint's block
  (slot 49, in place: kind, +4 the point on the parent, +0x10 a fixed joint's way) counts once slot 50 sets the joint's value, here to what it is (slot 51).
- **No launch from a base with no object in space** [Server.dll 0x20830; game, 17 Dec 2026]: `Server_GetLaunchPosition` finds neither docking ring nor object, warns, then reads 0x34 off a null pointer
  (Server.dll+0x14990): a crash of the game's own. HDE: Br05_02_Base is in universe.ini with rooms but in no system file; only a hand-made save gets there.
- **Where the dealer is** [data]: 172 of 173 equipment dealers (HDE, vanilla), 775 of 777 (Frontierspace) stand in the room that has the player's ship; without: Rh02_07, Frontierspace's Br03_06.
- **The current room (from decompiled code, Ghidra 29 Oct 2026; +0x34 / +0x38 / +0x40 VERIFIED IN GAME the same day,
  Manhattan, SaveC701, instance 4: the base id 0xA7303E0D constant; +0x38 Cityscape 0xBCADD8CD (the start room), Bar
  0xA2AB334F, Trader 0x968378C9, Equipment 0x9228C24D, ShipDealer 0xA2609144 - a new id on every switch, the same one
  back in Cityscape; +0x40 a distinct RoomData per room. The +0xC nickname not yet read back in game - the probe's
  string read came back empty: research\tools\probes_2026-10-29\probe_room.ps1. **Multiplayer too** (19 Nov 2026, the bar fix,
  HDE 0.7.1 local FLServer, instance 21, Manhattan, every room and 5 display sizes): +0x34 / +0x38 carry the same ids as
  single player, while `pub::Player::GetLocation` (client 1) fails there; `pub::GetLocationNickname` / `GetBaseNickname`
  answer in the multiplayer client, so `baseinfo::RoomKey` / `RoomName` read +0x38 first in both modes):** the location controller is
  the static object at 0x668708 (flexe.h `RoomInfoOwner`; its error strings name the game's source file
  Gf\LocationController.cpp): +0x34 the
  base id, **+0x38 the current room's location id** (0 outside a base; `MakeLocationID(base, room nickname)`), +0x3C
  the base record, +0x40 the room's RoomData. Written by the set-location routine 0x43B6B0 (thiscall(0x668708, room
  id): `BaseDataList::get_unloaded_room_data`, "Could not find location %d"), cleared by 0x43B3E0 on leaving;
  `RoomInfo` 0x43A460 keys on +0x38. The hotspot builder 0x43F2E0 compares each hotspot's `room_switch` with the char*
  at RoomData +0xC - the room's nickname (Bar, Trader, Equipment, ShipDealer, Cityscape, Deck, ...; the same function
  compares that char* with the literal "Cityscape" at ~0x43F600, re-read 29 Oct 2026): a direct answer to
  "which room" in place of the hotspot-naming rule below (Goto-FLRoom). NavBar +0x370 / +0x374 (a std::string, compared
  with "Trader" / "Equipment" / "ShipDealer" at 0x441700, 0x43E700) is another candidate, writer not found. Probe: in
  each Manhattan room log +0x34, +0x38, the RoomData +0xC string; +0x38 must equal MakeLocationID(+0x34, name) and
  change on every room switch.
- **Identity and conversation (verified in game 22 Oct 2026, Manhattan bar, byte diffs idle / talking / after):** +0x160
  u32 = the character's mbases.ini `individual_name` (bartender 244609, officers 220010-220012; patrons without one 0 or
  1); byte +0x36C = 1 on the player's conversation partner while the conversation runs, 0 after (one character at a
  time). Byte +0x32C goes 0 -> 1 on the first talk and stays (not a partner flag; its word mixes other bytes).
- **Native use (verified in game 17 Oct 2026, both mods):** constructor 0x443ED0 `thiscall(this, a1, a2)` ret 8
  (object 0x3B0 bytes, created at 0x435C4C), destructor 0x4440C0 `thiscall(this)` (scalar deleting dtor 0x4440A0);
  both start `6A FF 68 C8 97 5B 00` (7-byte detours). Tracking them gives the room's live characters (Manhattan bar:
  7). Slots take two unused args (pass 0): vt[10] hover-enter sets the cursor that names the offer, read at
  [0x616858]+4; vt[11] hover-leave restores the arrow; vt[12] click starts the conversation (story scene, rumour,
  bribe, mission offer) exactly like a mouse click. Fields: +0x300 type (2 commodity, 3 ship, 4 equipment dealer),
  +0x1B0 offer key (lookup in map 0x668708; entry+0x220 offer: 0 blowoff, 1 bribe, 2 rumor, 3 mission, 4 info,
  5 story), +0x2F8 hovered flag. Cursor strings 0x5CBB6C.. include `talk_info`, `talk_*_dealer`.
- Characters are not FlControls (not in the control list 0x67DBE8).
- **The rooms' one hover** (decompiled, Freelancer-Decomp gameflow.cpp:100-160 and Ghidra agree; not verified in game): the mouse's
  move calls `exe::TrackHotspotMouseMove` 0x558E00 cdecl(const int pt[2]) (its one caller 0x437200); FindHotspotAt 0x556090 picks
  a hotspot whose +0x10 rect holds the point (the nearest its centre); the old one gets event 2 (leave, vt[11]), the new one event 1
  (enter, vt[10]: +0x2F8, the talk cursor), and `exe::HoveredHotspot` [0x679A08] holds it (+4 its owner: the character, whose
  +0x2F4 is this hotspot). `exe::TrackHotspotMouseButton` 0x558ED0 cdecl(msg, pt) moves the hover the same way, then msg 0x201
  sends event 3 (talk, vt[12]) to that same hotspot. Both refuse while the hotspots' input lock is set. Signatures scanned once
  at the same address in seven exes (HDE 0.7.1, upstream HDE, vanilla 1.1 twice, FrontierSpace, Discovery's two).
- **Screen place (verified in game 25 Oct 2026, Manhattan bar / trader / equipment at 4K, ROOMS track):** +0x2F4 -> the
  character's pick box (vt 0x5CB9EC; +4 = the character): +0x10 int x, y, w, h in screen pixels, top-left origin, kept
  current by the per-frame update 0x4449D0 (which also writes the world position +0x37C and rotation +0x388 from the
  engine); the native name card's box starts at its x (0x444C09..). `baseinfo::CharacterScreenRect`; the pad walks the
  characters left to right by its centre. Room cameras pan: the order changes with the view (the room's camera is not
  `CurrentCamera`, which reads 0 in rooms).
- **Conversation flag:** +0x36C is 1 on the partner AND on the player's own room character (Trent, talk_blowoff, no
  affiliation line) while a bar talk runs, 0 after (the rumour / job talk, 25 Oct 2026). The rumour / info answer is the
  offer dialog with `OfferDialogClose2Button` (CLOSE) and no Accept / Decline; the conversation lasts until it is closed.
- **The player's own character's click (verified in game 25 Oct 2026, Manhattan launch pad, Trent the only character):**
  vt[12] click on Trent (talk_blowoff, no affiliation line) starts nothing - no conversation flag, no line, the room
  unchanged over 3 s. The pad offers no A on him (padbases).
- **Who the player's own character is (verified in game 21 Dec 2026, a new game's Manhattan bar):** the record at +0x154 has the kind
  at +0x170: 1 on Trent, 0 on the other four; the server gives 1 to the player's own record alone and the loader 0x444290 tests it
  (1: the shared player body). His hotspot is switched off (+0xC = 0: no behaviour, +0x1B0 = -1, and no role), so the tracker never
  hovers him. A card with one line does not tell him: Jun'ko Zane's has none but her name either (faction id +0x164 set, its name
  empty; behaviour 4, talk_story). `baseinfo::CharacterIsPlayer`.
- **Room hotspots → controls (verified in game 17 Oct 2026):** `RoomControl1..9` and `ButtonControl1..9` (names
  formatted at 0x43F335 / 0x43F3B3 from 0x5CB81C / 0x5CB80C) are numbered **per room**, not by function (Manhattan:
  ButtonControl1 = Cityscape/exit in every room, but RoomControl1 = News in the bar, Repair in the ship dealer). The
  room UI builder 0x43F2E0 runs on the **NavBar** control (vt 0x5CB584) and keeps one record per hotspot in an MSVC6
  std::list at NavBar +0x37C (head node at +0x380): node +0 next, +0x10 label (std::string data, length at +0x14;
  the room switch such as `Bar`, `Trader`, `Equipment`, `ShipDealer`, `Cityscape`, else the hotspot name), +0x20
  the FlControl, +0x24 the hotspot. Hotspot (room vector at roomInfo+0x40 → +0x198/+0x19C; roomInfo =
  0x43A460 thiscall(0x668708)): +0 name (`IDS_HOTSPOT_BAR`, `IDS_HOTSPOT_NEWSVENDOR`, ...), +4 room_switch,
  +8 virtual room (`Deck` / `Planetscape` special-cased; a char* - verified 7 Nov 2026 on Br01_02: a station's
  `VirtualRoom` dealers keep the location Deck while their RoomControls read virtual `Trader` / `Equipment`, the
  deck's own `Deck`; HUD 2 lights the bar's word by it), the mission briefing's title is `MissionBriefingText` (a
  text control on NeuroNetNavMap; its rectangle stands at its top), NN_News has five headline boxes and no scroll, +0x10 behaviour (1 room switch, 2 news, 3 mission vendor,
  6 dealer front desk, 7 ship dealer, 12 repair). Clicking the record's control natively (button click, UI
  section) does what the hotspot does. FLController / FLSubtitles debug `hotspots` / `goto <label>` use it.
  **Which room the player is in** (verified in game 29 Oct 2026, Li01 Manhattan: Equipment, Trader, ShipDealer): a
  dealer room's NavBar button carries the hotspot `IDS_HOTSPOT_<X>_ROOM` and inside that room `IDS_HOTSPOT_<X>` is a
  RoomControl hotspot (behaviour 8 equipment dealer, 5 commodity trader, 7 ship dealer); the current room's own
  button stays listed and clickable (a click does nothing). The Bar has no such pair (its RoomControls are the news
  and mission vendors). `Goto-FLRoom` returns "already in <room>" by this rule.
- **Launch** is a separate record labelled `IDS_HOTSPOT_LAUNCH` (no hotspot data, behaviour 0) in the room with the
  ship (planet: Cityscape, which has `[PlayerShipPlacement] launching_script`; stations: Deck). It exists only while
  launching is allowed: absent in story mission 1 before Juni's job is accepted. Clicking it natively launches
  (docked -> cutscene -> space, verified on a free-roam Manhattan save).
- **Room buttons are hotspot behaviour 1 or 11 (read in game on Li01_12 and Ku01_05, 4 Nov 2026):** on a station the
  Trader's and the Equipment dealer's buttons are 11 in the Deck, Trader and Equipment rooms, which share a set (a move
  between them takes 1-2 s), and 1 in the Bar and at the ship dealer. Manhattan's are all 1. Entering a room with its own
  set takes 8-13 s. Other kinds: 0 launch, 2 news, 3 job board, 5 trader, 6 front desk, 7 ship dealer, 8 / 9 equipment, 12
  repair. Which room the player is in follows from those (`room_ring.h`).
- **When the NavBar acts on a room button:** its click handler 0x43EE80 (vt 0x5CB584 slot 0xA8, message 0x26)
  returns without acting while [0x67DCC8] is set (written at 0x45C914/0x45C921), while NavBar +0x32C or +0x34C
  is busy (byte +0x18, read by 0x55E280; set during a room's entry transition, up to ~9 s), or while the room
  info's byte +0x1338 is set (0x44C4A0). Then it finds the record by control: dealers (record +0x30 = 5/7/8)
  open their windows via 0x449D10, room switches go through 0x441700 (transition lookup "%d," in the current
  hotspot's +0x1C..+0x28 strings, camera `Camera_Track_1`). Open: in the M01 save, the Bar refused re-entry
  with every gate clear (likely the M01 bar cutscenes queued at the first entry, `Act_AddRTC`).
- **A dealer clicked while the room changes** (disassembly; HD Edition 0.8's FLSharp cures it, `dealer_menu_open_fix`, `dealer_crash_fix`): a
  character's click (0x445C10) goes to the NavBar's 0x441C70 and, not taken there, to 0x442200, as do his script's end (0x445D30) and BACK in
  the ship dealer's final stage (0x4826CA, type 7). None asks what 0x43EE80 and 0x43E700 ask before the bar's own buttons act: +0x3BC / +0x3C4
  (the room fades out / in), the room's +0x1338 (its camera moves), [0x6107DC] (the cursor off). A dealer of another room is held as a bare
  pointer (+0x3E0, flag +0x3E4, 0x441D28) and clicked again when the fade is over (0x43EBD3); a second click in the fade sets +0x3B8 anew, the
  button the fade reads unasked (0x43FFB8, 0x43E9CA). In a camera move 0x44BA60 answers false, which 0x441700 takes for "no such camera": the
  window opens at once. `core\host\dealerhook.cpp`: a click in a fade is dropped, one in a camera move opens the window at its end.
  Seen in the game (vanilla11c, Li01_12, 22 Dec 2026): the equipment dealer from the Deck, a click on the way back to the desk, BACK; +0x3B8 set to 0 in a
  fade ends the original at 0x43FFB8 and not the cured one. No click of ours brought that null about.
- **A board's opening, frame by frame (verified in game 22 Nov 2026, HDE 0.7.1 1280x800, Manhattan bar, lane msgwin
  `scratch\fix4\trace`):** a click on the job board or the news sets NavBar +0x32C busy in the click's own frame
  (~0.3 s), then +0x34C (~0.3 s); the board's window (`NN_MissionVendor` / `NN_News`) exists in the control list only
  ~0.6 s after the click and its page stands a frame later. Neither board is a NeuroNet-manager window: `exe::NNManager`
  +0x3A8 / +0x524 stay 0 and no slide runs. Closing it runs +0x34C, then +0x32C again (~0.6 s). `room::NavBarMoving`.
- **The NeuroNet window manager's slides drop a close** (verified 26 Oct 2026, HDE 0.7.1 4K / 4:3 and vanilla 1.1 with
  and without FLUF; `core\flexe.h` NNManager / NNWindowClose / TransitionRunning, `room::NNWindowBusy`): the docked
  windows (dealers, job board, news, ship dealer, repair) are opened and closed by the object at [0x66D3F0] (+0x3A8 the
  open window, +0x3AC its kind 0x63..0x6A; the equipment dealer = 0x66). The dealer's close button (`Inventory_Close`, an
  icon button) reaches NN_Dealer's message handler 0x4822A0 (0x26: the id at +0x4D8) -> 0x45A460 -> the manager's close
  0x45CF60, which **returns doing nothing** while its transition objects +0x330 or +0x350 run (0x55E280 = byte +0x18)
  or no window is open. Right after a window's controls show, both run in turn for ~0.5 s (the open slide; the first
  ~0.3 s at 190 fps measured: B / Escape / the close click at 10-60 frames after `ItemButton1` showed = lost, at 150+
  frames = closed); a close clears +0x3A8 at once and runs +0x350 then +0x330 (~0.25 s) while the room's camera move
  starts. A press in a slide is lost, not queued - the game's own Escape too (vanilla behaviour). A dealer hotspot
  click during the close slide opens nothing (`goto` now answers `busy: nn-window`). In that close frame the game
  stops drawing the room bar's and the NeuroNet box's art while their controls still read shown.
  The same holds for a second MAP command in the map's open slide (13 Nov 2026, release, SaveC701 docked, pad, 3 of 3: the
  map stays open): the pad's View sends `nnwin::Close` there, which holds the close to the slide's end (padbases DockedView).
  While the slide runs the manager already reports the window (+0x524 / +0x528 pending, `nnwin::OpenCommand`), but FLvibed's
  mode still reads flight for up to ~100 ms + 3 frames after a window settles in space (`core\game\gamemode.cpp`'s cached
  window test): a View there was flight's (5-7 of 10 tries left STATUS open, one switched to the map, both HUD styles), so
  `controller.cpp` PadRest closes an open window on View in that gap too.

## Equipment dealer: buying natively
*Verified in game 20 Oct 2026, Manhattan; code core\game\room.cpp, flctl Invoke-FLBaseRestock.*
- Opened by the Equipment room's hotspot `IDS_HOTSPOT_EQUIPMENTDEALER` (`goto`; every room's NavBar also lists the
  room button `IDS_HOTSPOT_EQUIPMENTDEALER_ROOM`: match the exact name). Controls: filters `Filter_Weapons`,
  `Filter_Ammo`, `Filter_Equipment`, `Filter_CargoBay`; rows `ItemButton1..5` / `ItemView01..05` (vt 0x5E614C,
  clickable like text buttons), `Inventory_Scroll`, `Inventory_Close`. Manhattan lists: Weapons 18, Ammo 31,
  Equipment 7 (shields, thruster), **Cargo Bay 2 = nanobots `ge_s_repair_01`, shield batteries `ge_s_battery_01`**.
- The rows' parent is the **dealer list** (vt 0x5D192C): +0x3A4 selected row index in the whole filtered list
  (-1 none), +0x978 side (3 here). `exe::DealerSelectedGood` 0x483580 `u32 thiscall(list)` = that row's good id (walks
  the base market [0x66873C] via 0x43A510). The dealer's buy 0x47EAB0 `thiscall(window, count)` buys it: GFGoodBuy
  wrapper 0x438220(base, good, count) (server [0x67ECD0], client [0x673344]), then the stock, the client's cargo.
- A selected row that can be bought shows `QuantitySlider` (a scroll bar, vt 0x5E55AC) and `BuySellTradeButton`
  (vt 0x5E614C); the slider position is the quantity, range 1 .. n with its top position = n - 1 page = what fits.
  Nothing more fits = neither control appears. Clicking BuySellTradeButton buys: the game sends GFGoodBuy
  {base, 0, good, count}, ReqAddItem(good, "BAY", count, 1.0, unmounted), ReqChangeCash(-price) itself (3 nanobots:
  -600). About 0.5 s after a purchase the dealer clears the selection (+0x3A4 = -1, slider hidden): a row clicked
  before that is deselected again.
- **Where the quantity opens** [dis, not run]: a dealer's row selected (`SelectDealerRow` 0x482120, nn_dealer.cpp:1272)
  sets W+0x988 = 1 and the slider to 1: a purchase opens on ONE. A row of the player's selected (`InvSelectRow` 0x47E0E0)
  sets the slider's range 1..n and W+0x988 = n, n the item's count (EquipDesc +0x14; 1 with none): a sale opens on ALL of
  that stack. Both dealers (the trader and the equipment dealer share the window).
- **Space in the docked keys** (the HD Edition's default `DATA\INTERFACE\keymap.ini`, read 12 Dec 2026): key 32 is bound to
  `USER_TURN_SHIP` (keymap.ini:744-748; also the debug `DBG_FIRE_FORWARD`, 1016-1019), the mouse-flight toggle, a command
  that flies the ship (core\game\fl.h FlightCommand): docked it should do nothing (inferred from that, not read in the
  disassembly, not run), so a docked page may take Space unless the player bound a docked command to it (the page asks
  the binding: hud2 KeyVk).
- **The wheel reaches almost nothing:** the dispatcher (0x59D2FE-0x59D342) calls vt[0x48] once on the capture or hit control, with no bubbling; on rows, rich text and scroll bars vt[0x48] is 0x53F330, `return 0`. Held 1.5 s on the dealer's list: position 0 (6 Nov 2026). The pad moves the bar itself.
- **A rich text's bar** (+0x3F0, ScrollV_n, made on overflow) counts pixels (seen: 0..260, page 236). `uiclick::Scroll` on it did not move it (position 0 after 16 px steps; why not read): a list's bar counts rows and does move.
- **Scroll bars** (vt 0x5E55AC, mouse handler `exe::ScrollBarClick` 0x596D30): range +0x3C0 .. +0x3C4, position
  +0x3C8, page +0x3CC; its page click = position += page, `ScrollBarClamp` 0x595CA0, `ScrollBarLayout` 0x595840,
  parent vt[0x5C](0xF005, bar, 0), window vt[0xA8](0x3E, bar, (int)position). `uiclick::Scroll` does exactly that
  (debug `scroll <Control> <delta> [page]`); one unit = one list row. The controller's D-pad navigation uses it: up /
  down on a list's edge row scrolls the row's sibling scroll bar one row (verified on Manhattan's 31-row Ammo list).
- **The player's equipment list (server side, readable docked):** server.dll `pub::Player::EnumerateCargo` (export
  0x74D20 in this build) walks it and reports only UNMOUNTED items to its CargoEnumerator. Its code gives the layout:
  player records = [global array] with [global count], stride 0x418, "in use" +0x348 of record (client-1); the list
  (MSVC6 std::list) at array + client * 0x418 - 0x1A0, head at +4; node +0x0A u16 sub-object id, +0x0C archetype id,
  +0x10 CacheString hardpoint (char*), +0x14 bool mounted, +0x18 float health, +0x1C int count. Debug `equipment`
  (core\game\space.cpp) reads it after checking every instruction byte it relies on. Mounted launchers + ammo
  counts (verified 20 Oct 2026, Save1148: torpedo / 2 missile / mine / CM launchers mounted, their ammo as cargo).
- Purchases are net-worth neutral: cash -x, ship assets +x (verified at 4 bases), so the story's net-worth gates do not
  move; restock fills what fits (the slider's top = capacity minus carried: br_elite empty -> 20 = its capacity).
  Verified at Li01_01 (Manhattan), Br05_01, Ku01_05, Li01_12 (nanobots + batteries under Cargo Bay at every one).

## The docked pages
*7 Nov 2026; docs\design\base_rooms.md keeps the list, read in game unless marked.*
- The save lists: visible rows = list +0x8A8 (20, written by setup 0x56B330 and read each frame; decompiled, and a write of 16 took in game). The pitch is no field: the list font's line height, so game_text_size 125 runs the 20 rows past the frame. Each screen has two column lists. Front: screen +0xD8 and +0xDC (VtFrontList; 16 written to both, read back). NN_LoadSave: +0x5E4 (VtGameList) is the date column, its scroll bar +0xEA0 (min +0x3C0, max +0x3C4 = rows - 20, position +0x3C8, page +0x3CC); the names column is not among the screen's fields up to +0xF00: not found.
- NN_Repair: `RepairCheckBoxN` toggle +0x3A0 is 0 ticked, 1 not; `RepairSmallIconsN` are image controls (PlaceAt moves them); `RepairPlayerCash`, `RepairTotalCost`; `RepairItemDamageN` holds no readable share. The client's equipment list node holds the health at +0x18.
- NN_Repair's rows and REPAIR (decompiled, 18 Dec 2026; copied with no window in `core\game\dealers.cpp` Mends / Repair, signed in
  `core\flexe.h`; bench world SaveC701: hull 0.5 + gun 0.6 = 181 + 59 = 240, hull 0.37 + guns 0.83 / 0.915 = 228 + 25 + 12 = 265,
  equal to the window's): PopulateList 0x4B39B0, scale = [0x43B630(RoomInfoOwner) + 0xC] (the docked base's record); the hull row
  (ids 0x428) ftol((1 - [0x673380]) x Ship +0x1C hit_pts x scale), 1 while damaged at 0; each collision group (ClientCollisionGroups
  node +8 id, +0xC health) not at 1.0: ids 0x45A7C0(CollisionGroup +0xC type), ftol((1 - h) x (int) +0x10 x scale), at least 1 (no
  ship: ids 0x429, 1); each item not of 0x5835F0 class 1, with an Equipment and its ids_name +0x14, health not 1.0:
  ftol(float(ftol(ftol(MarketGoodPrice) x 0.3f [0x5D51B4]) x (1 - health) x count)), at least 1; all ticked. DoRepair 0x4B40D0:
  the ticked total over the cash (0x4C4CE0) does nothing; else SendCashSub(total), the hull's SendHullStatus(1.0), a copy of the
  groups with the ticked ids' health 1 and one SendCollisionGroups, a copy of the equipment list with EquipDesc::set_status(1.0)
  on the ticked ids (+0xA) and one SendEquipment; no Neural Net line in it: its one caller, the OK button in NN_Repair::SetProperty
  0x4B3530, queues QueueNN([0x67220C], 0) after it, whatever it sent.
- The final stage: `InvSelected` works on both windows (each its own +0x34C list; 0x47E790 with +0x35C and +0x978 == 2). ShipDealerShipPrice is net of the dealer's side; the charge is that less NN_Dealer +0x9FC. Same-named controls of the two lists stand in no fixed order: tell them by the +4 parent chain.
- NN_CommodityByBase vt 0x5D027C; rows `CommodityByBasePriceN`, `CommodityByBuySellPriceN`, `CommodityByBaseBaseN`, `CommodityByBaseSystemN`, its button `CommodityByBaseCloseButton`. The inventory closes while it stands and comes back after; it can be moved off the screen.
  Its rows' rule (decompiled 19 Dec 2026; Create 0x46EF80, BuildCommodityByBaseRows 0x46F6D0, RefreshRows 0x46FA80, 13 a page, sort 0x470040: the highest price first, equal ones by the base's name with no case (_wcsicmp);
  copied with no window in `core\game\baseinfo.cpp` KnownMarkets; a bench world, Save3a48, Shinagawa Station: 17 bases each for Food Rations and
  H-Fuel, the docked base's price the dealer's row's, 65 and 108): every base of Universe GetFirstBase / GetNextBase with a space object
  (IBase vt +0x5C) and a system (vt +0x10, Universe::get_system) whose name ids (vt +8) pass 0x4A2310 (false for 0 and ten ids: 0x3FC27,
  0x3FC28, 0x3FC2E, 0xEB3F, 0xEB41, 0x30052, 0x3009C, 0x3009D, 0x300BF, 0x300EA) and whose visit state, the space object's or the base's own
  (vt +0x60), has bit 4. The price: BaseDataList get_base_data(base) +0x10, the market's map: the good's node +0x14 a float, cut to whole;
  node +0x1C its stock, 0 = the base does not sell it. No node: the good's own price (GoodInfo +0x58), not sold there.
- **ShipViewControl** (`exe::VtShipView` 0x5E4BCC, ctor 0x5836A0; NN_ShipTrader keeps it at +0x370; decompiled and seen in
  game 7 Nov 2026): the dealer's update 0x4B9260 drags it (0x584C80, the cursor in the rect +0x494..+0x4A0, a button down):
  yaw +0x520 / pitch +0x524 in degrees (a rect's width = 180), wrapped to +-360, copied to the live YPR +0x37C / +0x380, the
  matrix +0x358 (9 floats, Ry then Rx) rebuilt; no easing pair, so a write stands (basepage ShipTurn). The game has no zoom
  (wheel slot vt[0x48] returns 0): HDE's flplusplus puts its handler there and adds speed x notches to +0x3EC (negative =
  farther, clamped by flplusplus.ini; about -30 for a new ship) - basepage ShipZoom writes it. Yaw, pitch and zoom reset per ship.
- ShipView_Control (Inventory +0x330, vt 0x5E4BCC as ShipTrader3DShip): hidden by the builder 0x478100 (+0x6C bits 0 and 1 cleared), companions ShipView_Toggle / _DamageBar / _Name, Shipview_Frame fetched in 0x47B410 (decompiled; what sets its ship unread). The status panel's own ship view (hudvis) needs the ship in space.
- The dealer's whole stock: write +0x3A4 = k, `exe::DealerSelectedGood`, restore; `exe::InvSelectRow` selects on either window, row counted from +0x3C4, and clears the other window's +0x3A4.
- A window moved off the screen (+4 on its position through vt[0x14], as `windowtext`'s Place) goes on working: clicks by name, the slider, filters, buying and selling. An image control (vt 0x5E4D7C, a row's mesh) moves by position property 6 through vt[0xA8]; its parent's bar: +0x3D0.
- **The list rows' item models** (NN_Inventory, NN_Dealer and its partner; decompiled 0x47B410 / 0x47C740 / 0x47D2F0 / 0x589050 /
  0x5A13C0 / 0x59FBD0, verified in game 11 Nov 2026, instance 4, HDE 0.7.1, 1280x800 and 3840x2160, docked and in space; issue 58,
  `modules\hud\src\nnpage_kit.h` RowIcons): each window has five image controls `ItemMesh1..5` at +0x44C + 4k (0x47B410; vt 0x5E4D7C,
  `exe::ImageSetProperty`), and its list update 0x47D2F0 runs **every frame** from the window's update (a write watch on mesh +0x2EC:
  317 writes in 311 frames, eip 0x47D091, caller 0x47D7BB): the row fill 0x47C740 gives mesh k = (game row - +0x3C4) its row's icon,
  rows outside the window of five are skipped. The game's rows count the ship's **empty hardpoints** too (InvSelected answers 0 for
  them; their fill sends (0x17, -1) and the mesh drops its model). The fill's messages through vt[0xA8]: mesh +0x2EC = k; (4, GoodInfo
  +0x78, 0) when not 0; (0x19, 0x10000, 0x10000); (0xC, row == +0x3A4, 0); (0x17, -1, 0) for a row with no GoodInfo. GoodInfo +0x78 is
  the good's `item_icon` file name (a `const char*`: the mesh then holds "equipment\models\commodities\nn_icons\EQUIPICON_gun.3db";
  every gun shares that file, launchers have their own). Message 4 goes to ControlSetProperty, which calls vt[0x98] = 0x59FBD0: it
  returns at once when the control holds a model (+0x84 != -1) of the same name (stricmp with +0xD0), else copies the name to +0xD0,
  drops the old model and loads the new one. 0xC sets +0x347; 0x17 sets +0x84 = -1. Sent from outside, a model takes **only between
  the fill and the UI pass** (the pages' Under, `views` UnderBegin): sent after the UI pass (the overlay) it was undone by the next
  fill before it was ever drawn (a Javelin launcher's row stayed blank, gun rows looked right only because the game's own model was
  the same file). A load costs about 10 us at 1280x800 and up to about 360 us at 3840x2160 when two models alternate on one mesh
  every frame (the fill's and the page's), so the page moves the window (its scroll bar +0x3D0) to cover the most
  shown rows and lends a mesh only to the rest. The list update keeps +0x3C4 inside the list (start <= count - 5).
  A lent model can stay without a load a frame (verified in game 11 Nov 2026, instance 4, both sizes; `nn.RowModel` 49 / 22 us a frame at
  1280x800 / 3840x2160 -> 0.6 us, the game's frame rate 55 / 45 -> 60 under fpscap 60): with its name +0xD0 set to the model the fill sends
  that mesh, 0x59FBD0 finds that name with a model held and returns, and the lent model is drawn. A model's load or drop goes through
  0x59EEE0 -> 0x420F70, which destroys the instance (Engine vt[0x60]) before 0x59EC80 makes the new one (Engine vt[0x44] finds the archetype
  by name, vt[0x5C] makes an instance); the engine **reuses instance handles**, so a new model can come back under the old +0x84: tell a
  model by handle and name together. (0x17, h) puts handle h at +0x84 after destroying the old instance. A mesh whose own row the fill sends
  (0x17, -1) (an EMPTY hardpoint) keeps nothing: lent last (`nnpage_kit.h` LentModel).
- **A model drawn with no game control** (audit R3b, verified in game 12 Nov 2026, HDE 0.7.1, instance 5, docked at 3840x2160 with
  no window open; `modules\hud\src\modelprobe.cpp`, the `modelprobe` test verb; evidence `research\experience\runs\r3b_probe_20261112_095514`):
  the ship view's draw 0x584470 works with the mod's own objects. A 0x28-byte holder (0x420D40, +0x10 = -1, five 1.0 floats at +0x14)
  loaded by 0x59EC80(holder, file, 0, 0) (thiscall, ret 0Ch: the third argument keeps the archetype forever when non-zero) gives an
  instance handle at +4 (EQUIPICON_gun.3db: 0.84 ms for the first load); a camera from 0x40F150 (no destructor, nothing registered) with
  clip 0x40FB60(0.1, 10000); three lights as the ship view's ctor builds them (0x410CA0(-1), 0x4110C0(3, 0), 0x411470(negated unit
  direction), 0x4114F0(rgba), then the light's vt[1]); each frame: Engine vt[0x9C](h, float[12] 3x3 + position) and vt[0x6C](h, 0, 0) place
  the model in front of the camera (the camera stays at the origin looking down -Z), 0x4101E0 / 0x410240 / 0x4102C0 the lights,
  0x40FA10 the field of view then 0x40FB80 the rectangle (the ship view's order), 0x422610 the viewport, Pipeline vt[0x3C](2, the local
  rect) the square's depth, 0x422910 the projection, Pipeline vt[0xF0] (7, 1) (0x17, 4) (0xE, 1), Renderer vt[0x1C](camera, h, 1.0,
  0x300, 0, 0), 0x421ED0(0xB71); afterwards the Z states (7, 0) (0x17, 8) (0xE, 0), 0x421ED0(0xB71), RenderSetCamera(UiCamera),
  RenderSetViewport(saved), the lights cleared and the ambient white. The model is drawn lit, only inside its rectangle, over the room's
  3D scene with correct depth; the viewport reads back unchanged (RenderGetInt 0xBA2 and the device's); nothing stays drawn after it
  stops. The engine interfaces come from the import slots 0x5C6D90 (Engine), 0x5C6DE0 (Pipeline), 0x5C6DF0 (Renderer), each `**slot`.
  CPU time per frame: 1 model 0.011-0.021 ms, 12 models 0.031-0.033 ms (submission only). The nn_icons models are flat cards with a
  black backdrop drawn with back faces culled (invisible for half a turn). The same in flight (HUD 2 drawn over the squares) and at
  1280x800; two hot reloads of the logic with the probe drawing left the game and its lighting as before (the lights taken out of the
  Pipeline's list by their destructor vt[0](0) at shutdown). Engine vt[0x88](h, 0, A, B): B is a centre the model turns about well
  (the Starflier centred with it), A[0] is SMALLER than the model's reach (the Starflier reaches about 1.4 x A[0] from B: it clipped at a
  computed fill of 0.85 and fitted at 0.6); li_auto_cannon.cmp turns about its mount; br_railgun.cmp and ge_mine_dropper.3db load (a
  handle, no fault) but draw nothing: not diagnosed there. **A model draws nothing while its material file is not loaded** (seen in a
  held world, 20 Dec 2026: the Starflier's hull in the trader's room, where no ship stands; there with the file held): the ini's
  `material_library` lines, at the archetype's client part (root +4) +0x24 first, +0x28 end, {file, level} each. 0x420F30 holds one
  in a mesh holder (+8 or +0xC, read once and counted: 0x41AA50), 0x420F70 gives it back. Not verified: flags 0x300's meaning (no visible difference against 0), vanilla 1.1
  in game (its exe has every signature at the same address: `sigtool check`). Runs: `research\experience\runs\r3b_probe2_20261112_100403`,
  `r3b_probe3_20261112_102048`.
- **The model slot's facts** (`modules\hud\src\modelslot.*`; decompiled 13 Nov 2026, HDE 0.7.1, not verified in game
  unless marked): **CamSetFov 0x40FA10** stores its degrees as the VERTICAL half angle (+0x9C; the top and bottom planes' slope is
  their tan) and derives the horizontal one +0x98 = atan(tan x aspect +0xA0); **CamSetRect 0x40FB80** stores the inclusive
  rectangle (+0xAC..+0xB8), the aspect, half sizes and centre, KEEPS the horizontal angle and derives the vertical one from the new
  aspect. So with rectangles of different shapes on one camera the field of view drifts unless the rectangle is set first and
  the field of view after it (the slot's order; for squares both orders give the same camera). **Instances** (EngBase.dll, the
  Engine component): a handle is the instance object's pointer; vt[0x60] (0x6621830 -> 0x6621710) checks only 0 and -1, then
  destroys children, erases the instance from the engine's set (+0x10), releases its archetype references (+8, +0xC) and returns
  the object to a LIFO pool (0x661EB70), which is why handles come back reused. Nothing in the engine destroys instances
  wholesale or purges archetypes: only owners (`~CObject` Common 0x62AF440, the ship view's destructor 0x583C30, the image
  control 0x59FA50 / 0x59FB60) and the engine's own destructor 0x661F750 at `DALib::Shutdown`. Each instance holds its archetype
  by its own reference (vt[0x38] at create; MeshLoad drops its find reference when its fourth argument is 0). MeshFree 0x59EEE0
  frees the anim handle and the instance only when set and clears +4 / +0x10 itself, so a second free of one holder is
  harmless; a free of a handle the engine already destroyed is NOT (no generation check). How a device Reset touches instances,
  lights and cameras is unread (rp8.dll is not in the Ghidra project). **Verified in game 13 Nov 2026** (HDE 0.7.1, instance 9,
  1280x800 and 3840x2160, the slot through `modelprobe`; run `research\experience\runs\f7_slot_20261113`): a holder freed and
  loaded again gets the SAME handle back (the pool), and the slot's holders freed and reloaded over HUD 2's leave, a forced
  device Reset (`d3dreset`), a launch, two save loads and two hot reloads left the game running and the models drawn lit.
- **A live object's model drawn again** (`modules\hud\src\h2_livecells.cpp`, through the slot's shared draw in `modelslot.h`; read
  in the disassembly 12 Dec 2026, HDE 0.7.1's DLLs; "trial" = seen in game 10-11 Dec 2026 on instance 34, HDE 0.7.1 through
  dxwrapper, dgVoodoo and vanilla 1.1 on Direct3D 8, pictures in the lane's `tronmodels\trial\`). A ship's or solar's engine
  instance is Common.dll `?get_index@EngineObject@@QBEJXZ` on the CObject (trial). **Engine (EngBase.dll IEngine, vtable
  0x6629630, stored at 0x66253F3; all stdcall, the interface first; an instance -1 is none)**: slot 26 (+0x68, 0x6622530)
  `(out {const char* text, u32 crc}*, instance)` a part's name in its model's file (empty for a root: trial); slot 34 (+0x88,
  0x6621AB0) the extent `(instance, flags, float* radius, float centre[4])`, the slot's vt[0x88] above (an instance 0 or -1
  writes radius -1 and a centre 0); slot 40 (+0xA0, 0x6621C00) the instance's world transform now (nine floats by rows, then
  its place; trial: parts shot off and turned turrets as they are); slot 54 (+0xD8, 0x66224D0) `(parent, flags, cursor)`
  related instances: with flag 1, cursor -1 gives the first child (+0x1C), any other the cursor's next sibling (+0x14), -1 at
  the end (a fighter: 25 instances with its guns and mounts: trial). **CEquip vt[0x84]** (thiscall) is a mounted thing's own
  instance, -1 none (the target view's 0x4E6EC0 calls it at 0x4E700F to colour that instance's wire). **Renderer vt[0x1C]**
  draws an instance with every child unless flags 0x2000; 0x8 picks the level by the camera's distance times its third
  argument (trial: none = level 0). What it draws waits in **DALib's material batcher** (dalib.dll exports the variable
  `?MaterialBatcher@DALib@@3PAUIMaterialBatcher2@@A`; the object is Shading.dll's, vtable 0x6ED2C40): its slot 10 (+0x28,
  0x6EC9350 FlushAll(this, clear)) draws both bins in their order; a picture drawn into a target of ours flushes before the
  target goes back. **DrawColorized 0x433F40** (cdecl `(camera, instance, front, rgba*, depth, scale, flag, flags)`, asm
  0x433F40..0x434262): `front` 0 adds flags 0x2000; `depth` 0 sets ZFUNC ALWAYS and ZWRITE 1, else LESSEQUAL and ZWRITE 0
  (0x433FB5), both put back after; the colour is the IFLAppearance override material 0's parameter 0 (rgba / 255) and `flag`
  its parameter 10; `scale` other than 1.0 draws through a scaled identity with flags | 0x30 (0x43415E..0x434211); the renderer
  gets flags | 0x100 and ALWAYS 1.0 as its level factor (0x43422D), so a level picked by distance is the near one. Not
  verified: flag 0x80 (the level as last drawn: the own ship's draw 0x539980 uses it) for a wash over a coarse picture.
- **The item card after the list changed** (disassembly; the dealer's seen in the game, vanilla11c, 22 Dec 2026; FLSharp's `equip_stat_flicker_fix`): the player's list 0x47D2F0 finds the
  selected row's item, then, its row count changed, runs itself again (0x47DF94), and goes on to show the item it had found before. The
  dealer's 0x482A90 shows the card of whatever stands in the selected row: a good bought to the last one is gone from the next frame on, the
  selection stays until the player's equipment came changed (NN_Inventory +0x3B9 / +0x3C0 / +0x3C1, the good +0x3BC). `core\host\itemcardhook.cpp`.
- **A dealer row's price exists only on the game's row of five** (decompiled 14 Nov 2026, 0x47D2F0 / 0x47C740; GitHub issue 93): the list update hands the row
  fill an int price (its 6th argument), which formats it into ItemPrice0N (control +0x410 + 4k, 0x4779A0) or writes "" when it is < 1 or the row's flag
  (10th argument) is set; rows outside the window (+0x3C4) are skipped. For the ship's items: `ftol(MarketGoodPrice(base market, good +0x48) * health
  (EquipDesc +0x10))`, 0 when the base's market has no entry of kind 0 or 1 (0x438100); with kind 0, GoodInfo +0x70 clear and the item's sub id found in
  the window's EquipDescList +0x3A8, `ftol(price * 0.3 + 0.49999)` (0x5D0E2C, 0x5D1910): the resale. Nothing else keeps a row's number, so HUD 2's dealer
  page (rows in hardpoint order, often outside the game's five) keeps the last number read per row and steers the game's window over a row not read yet
  (`core\game\screens\market_screen.cpp` Read / ReadFrame), reading only a window that has stood a frame (the game refills the texts in its next update).
  Before the fix, Save1148 at Buffalo, weapons filter, walked with the pad: Drone Mine and Adv. Countermeasure Dropper showed no price at 2 stops of 24;
  after, none of 14 rows at either size (`FLvibed-lane-dialogs\scratch\probe93_*`, 14 Nov 2026).
- ItemPrice0N holds a visible row's own number; `pub::Market::GetPrice` does not answer a launcher's or a sale's price. NN_ShipTrader +0x414 holds indices, not ships: offers are matched by their name to shiparch.ini. ShipTrader3DShip has no rectangle and follows its window by its own vt[0x14]: after the window goes off the screen a call with x = 0 brings it back.
- A row's mesh is drawn in the game's own pass: a page of ours over the list needs a hole in its ground there, and a ground under that pass. Five per list, for the rows the game's list shows: the list is scrolled in step (+0x3C4).
- The ship view's selected part (decompiled, 0x4E6EC0, 0x4E6CB0): `ViewPrepare` colours the watched ship's equipment and armour groups; the one whose id equals the short at owner +0x3B4 pulses (0x561F20). `FUN_00405a00(list, root, flag, argb)` sets a part's vertex colour.
- HD Edition's base infocards list ships and commodities.

## The INFO page's composers (R3)
The NeuroNet INFO window's text is composed by 0x474B90 (docked / in space) and 0x4754A0 (a target); `core\flexe.h` signs what HUD 2's INFO page
(`core\game\screens\nnhelp_screen.*` and `modules\hud\src\pages\neuronet\info_*`) calls. All cdecl unless marked; read in Ghidra 12 Nov 2026 (HDE 0.7.1; the same addresses in upstream HDE and vanilla 1.1
by `sigtool check`): **decompiled, not verified in game**. The text helpers share the scratch buffers 0x66FC60 / 0x66DC60: game thread only.
- **RdlAppendCard 0x57DA40** `bool (uint ids, RenderDisplayList*)`: XML infocard (resource type 0x17) or string-table text; false when the DLL / block is absent.
- **RdlAppendText 0x57E2C0** `void (const wchar_t* text, int count, RenderDisplayList*, int ptrMode)`: XML first, else the plain parser 0x57DB50.
- **InfoMarket 0x476080** `void (RenderDisplayList*, uint base, int commodities, int equipment, int ships)`: the market sections (low byte of each flag); nothing when all are 0.
- **ZoneAtPoint 0x4A1B50** `IZone* (ISystem*, const Vector* pos, int needName, int needInfo, int ignoreVisit)`; the page passes (sys, pos, 1, 0, 0).
- **SectorText 0x48DC10** `void (const float* pos, wchar_t* out, int count)`: the grid sector of pos (x [0], z [2]) by IDS 1357 (the
  window passes the count of its buffer as the third argument, 0x475221).
- **AttitudeBand 0x45A490** `int (IObjRW* player, void* target)`: -1 / 0 / 1 at -0.6 / 0.6 (target vt 0x68).
- **ShieldLevels 0x4D4B50** `void (CSimple*, float* max, float* cur, byte* anyFlag)`.
- **ObjectVisit 0x4D4D00** `byte (CSolar*)`: GetVisitValue | the visit map's byte; 1 for non-solars.
- **VisitLookup 0x4C4DA0** `bool (uint id, byte* out)`: `out` is not written when absent.
- **ObjectNameIds 0x5472A0** `uint (CSimple*)`. **PilotName 0x5472D0** `size_t (CShip*, struct { wchar_t* buf; uint cap; }*)`: buf malloc-ed, the caller frees it.
- **InfocardMapFind 0x458890** `bool (uint ids_info, Entry** out)`, Entry {+0 second card, +4 equipment, +8 commodities, +0xC ships}.
- **FindObject 0x5416C0** `void* (uint id, int kind)`: kind 0 searches every list; vt 0x150 gives the CSimple*.
- **WaypointShown 0x4F42A0** `bool __thiscall (manager, byte* isPlayer, int* index)`, `this` = the pointer in **WaypointManager 0x674BC8** (data).
- **BaseNameIds 0x43BBE0** `uint __thiscall (RoomInfoOwner 0x668708)`: the docked base's name IDS; a base id missing from its map is a null read, so docked only.
- **MissionSolarsLoad 0x476C40** `void ()`: loads `Universe\MissionCreatedSolars.ini` once into **MissionSolarTable 0x66DC0C** (data: the vector's begin, end at +4),
  records of 0x14 bytes {+0 base id, +4 pos, +0x10 ids_info}. 0x476FE0 `bool (uint base, Vector* pos, uint* ids_info)` is the game's own lookup in it (unsigned).
- Already signed: 0x54BAF0 is `exe::GetPlayerIObj`; 0x4C4830 returns `exe::PlayerSystem`, 0x4C4810 tests `exe::PlayerBase` & 0x3FFFFFFF, 0x4C4900 returns &`exe::PlayerBase`.
- **Verified in game 12 Nov 2026** (HDE 0.7.1, instance 5, SaveC706 / SaveC701, `nnpage info`; run `research\experience\runs\r3_probe\20261112_160819`):
  these called in the window's order (0x474B90 docked / space, 0x4754A0 a target) into a RenderDisplayList the mod owns (Common.dll
  `??0RenderDisplayList@@QAE@XZ`, 0xC bytes) and written out by `BinaryRDLWriter::write_buffer` give the window's own text paragraph
  for paragraph: no target in space, docked at Manhattan (57 paragraphs with the market), Fort Bush, Planet Manhattan, Baltimore
  Shipyard, a storage depot, a lane ring, the sun, two NPC ships, three unknown objects. The player's waypoint differed (the window:
  WAYPOINT, "Player Waypoint 1"; the composition: UNKNOWN OBJECT): open. A RichTextWin keeps its list embedded at +0x488 (12 bytes);
  write_buffer reads it without changing it. "Health: 100": MSVCRT's swprintf prints the card's "%d%\n" without the stray %.
  **The refresh** (0x4E4690): with the classic HUD a new target with the window open rebuilt it, a cleared target left the card; with
  HUD 2 the window was not rebuilt (its target panel is hidden and the world paused under the page: not separated).
  **No knowledge reveal:** opening and closing INFO left the visit bytes of Fort Bush, Baltimore, the depot (1) and Manhattan (30)
  unchanged; the builders reach neither 0x459950, 0x459210 nor 0x4C4E00 (decompiled, direct calls).

## Screens: the dealers, verified in game
*Audit 78_, 12 Nov 2026.*
The commodity trader and the equipment dealer were reproduced with no window by the test verb `dealprobe`
(`core\game\dealers_probe.cpp`, behind the test switch) and compared with the game's window on the same saves, single
player, HDE 0.7.1 release build, Manhattan (run `research\experience\runs\dealprobe_20261112_1955\`; the reads:
the audit's notes 78a and 78b, its results 78, outside the repository). **Verified in game**
unless marked. Multiplayer: not run ("On a server" below).
- **Objects.** The window pair: NN_Dealer `W` (vt 0x5D192C; a control named `NN_Dealer`; +0x978 mode 1 commodity trader,
  3 equipment dealer, 2 the ship dealer's final stage; +0x3A4 the selected dealer row, -1 none; +0x988 the quantity;
  +0x32C its class filter; +0x990 the standing taken when it is built) and the player's NN_Inventory `P` = W+0x974
  (P+0x360 = W; +0x32C the filter 0 weapons, 1 ammo, 2 external, 3 cargo bay, 4 commodities; +0x330 its ship model, whose
  +0 is the ship viewer; +0x34C a sorted copy of the client list; +0x394 the hardpoint name chosen for a purchase; +0x3A8
  the visit's snapshot, below). The handler 0x4822A0's BuySellTradeButton case sells (0x47EEA0) when W+0x3A4 == -1, else
  buys (0x47EAB0), both thiscall(P, count = W+0x988) [dis, held by the runs].
- **The market.** `MarketOf` -> `MarketGood` 0x437D90 thiscall(market, good) -> MarketGoodInfo: +4 float price (already
  the base's: Water 15 = goods.ini 30 x the market line's 0.5), +0x14 float level required, +0x18 float standing required
  (-1 none), +0x1C int stock (0x437DE0 fills 0 or 0x7F000000 (unlimited), never a count; only the window's own code lowers / raises
  it), +0x20 float factor (1.0 for all 7 goods read), +0x24 byte the row's availability, written by the window's row
  build (unset before any window: 25, 224, 160, 148, 15 were read). The market is an MSVCP60 map (market +4 its head; node +0xC good id, +0x10 the
  MarketGoodInfo); the rows walk it in ascending good id.
- **The price.** `MarketGoodPrice` 0x438060 = (float)(int)(MGI+4 x MGI+0x20), clamped to 9,999,999, below 0 -> 1.
  `DealerPrice` 0x47F040 thiscall(W or P, good) ret 4: `this` is either window (a byte +0x35C = 1 marks the dealer, which
  then uses its +0x974); it returns that price plus a launcher's free ammo (GoodInfo +0xB8 / +0xBC) at the ammo's price,
  capped by the ammo's stock, the hold room after the launcher (the window's hold copy) and MAX_PLAYER_AMMO (50) minus the
  held stack: Javelin launcher row 750 = 500 + 10 x 25. Reproduced from data to the credit on every row of both dealers.
  Standing and level never change a price.
- **The rows.** Market entries with stock > 0 and GoodInfo +0x4C = 0 (trader) / 1 (equipment dealer), the latter of the
  filter's class (`DealerClassOf` 0x47E460 cdecl(arch): 0 weapons, 1 ammo, 2 external, 3 cargo bay, 4 commodity, 5 not
  listed). Order (stable: ties keep the map order): the trader by name (`_wcsicmp`); the equipment dealer by availability
  (available first), the equipment's type (vt +0x10), a launcher / munition flag, then price. Availability = 0 when the
  standing or the single-player level falls short, when no hardpoint takes it (filters 0 / 2), or for ammunition (filter
  1) when no held launcher, mine dropper or CM dropper (types 0x11-0x13, mounted or not) fires it (0x482D80). An
  unavailable ammo row is still buyable (0x4837A0 does not test it). Equal row for row: trader 8, weapons 18, ammo 31,
  external 7, cargo bay 2.
- **Buying** (0x47EAB0, run directly): count capped at the stock, the stock lowered (not by us), `SendGoodBuy`
  (base, good, count), `SendAddCargo`(arch, count, 1.0) (the equipment dealer then QueueNN("loaded_into_cargo_hold");
  a single cargo-bay item other than nanobots / batteries goes in mounted by 0x4C4200, a hardpoint item by 0x4C41D0 onto
  P+0x394's hardpoint), `SendCashSub`(DealerPrice x count); for a launcher a second GFGoodBuy and ReqAddItem of its ammo,
  whose count is capped by its own hold rule, which can differ from the price's. The buy itself checks
  nothing else: the refusals are the window's, below. Water x1 and a shield battery x1 bought directly equalled the
  window's purchase in cash, list, stock and the window's rows afterwards.
- **Selling** (0x47EEA0): count capped at the stack, the stock raised, `SendCashAdd`(credit), `SendGoodSell`(base, good,
  count), `SendRemoveItem`(id, count) (a weapon also leaves the HUD's weapon groups first, 0x4F6380).
  **The credit**: full (ftol(price x count)) for a commodity, a combinable good, or an item NOT in the window's snapshot
  P+0x3A8; reduced, ftol((price x 0.3 + 0.499999) x health x count), for an item IN it. The snapshot is a copy of the
  client list taken when the **window is built** (0x479D10 message 0x48, sent by 0x477AB0 at the opening), not at
  docking: so equipment owned when the window opened sells used, an item bought in the same opening sells back at full
  price (a used shield, health 0.6, held at the opening: +180 both ways = (0.3 x 1000 + 0.499999) x 0.6; a Lavablade
  bought and sold in one opening: 500 paid, 500 credited). `32_`'s first draft had this inverted. The player-side row's
  shown price uses another constant (0.49999, health before the 0.3) [dis]: compare credits, not the row text.
- **The refusals** (the window hides BuySellTradeButton, the slider and the quantity and shows ErrorHelp for every one:
  none is only informative). Buy, from `DealerBuyMost` 0x4837A0 thiscall(W, good, int* reason) ret 8 then 0x47FEF0:
  no ship 3 (IDS 1152, not run); credits / price < 1 -> 2 (1151); the hardpoint path (filters 0 / 2 with a free
  hardpoint: at most 1, the hold not asked); else room = ftol((hold - occupied cargo) / volume) (volume 0 -> the stock),
  at most 1 for filters 0 / 2 / 3 except nanobots / batteries, which stop at Ship +0x140 / +0x144 minus the held stack
  -> 9 / 10 (932 / 933), ammunition at MAX_PLAYER_AMMO minus the held stack -> 11 (975), a hold room < 1 -> 1 (1150);
  then, after 0 or 2 only, the level (single player, the level 0..998 and below MGI+0x14, equal passes) -> 5 (1563),
  else the standing W+0x990 below MGI+0x18 -> 6 (458782); then for filters 0 / 2 `DealerHardpointFor` 0x585F20
  thiscall(viewer, good, any) ret 8: no hardpoint takes it -> 7 (1591, overriding 2 / 5 / 6), none free (with a
  quantity) -> 8 (1599). Sale: mission cargo (EquipDesc +0x18) -> 1397, an engine -> 1324 (not reached: no engine is in
  any filter's list), nothing else (a mounted item sells: it is unmounted by the sale). Each was brought about in game
  and the data's answer equalled the window's (1151, 1150, 1563, 458782, 932, 933, 975, 1591, 1599, 1397's hidden
  button); volume-0 goods (ammo, nanobots, batteries in HDE) are never stopped by a full hold.
- **The level the window tests** is `ClientRank` [0x67338C], the client's copy, which the window resets to -1 and re-asks
  the server for when it is built (0x4C55F0); before any window it is stale (0 on a fresh start of a rank-2 save; after
  a window, a later rank-0 save kept 2). A route with no window takes the server's rank (pub::Player::GetRank). The
  standing is `BaseOwnerStanding` 0x483DF0 cdecl() -> float, the player's feeling toward the group of the docked base's
  system object (1.0 if none; 0.65 at Manhattan in SaveC701); lowering li_p_grp alone (Manhattan's own) to -0.3 brought the
  refusal (an independent check's run).
- **Whether the level is tested at all differs by install** (17 Nov 2026; [dis] HDE 0.7.1 + in game, instance 4).
  Three level tests sit behind one 2-byte jump after `SinglePlayer()` (IAT [0x5C60D0], Common.dll ?SinglePlayer@@YA_NXZ):
  the purchase check 0x47FEF0 at 0x480499 (74 28: JZ past the test to the standing test 0x4804C3), the row availability
  0x482E00 at 0x482E95 (74 0A: JZ past `return false`; its standing test 0x482E5B comes first and is untouched), the ship
  dealer's offer status at 0x4B948D (74 1B: JZ past status 1 AND past the standing test, status 2, to the next ship).
  HD Edition's installer option "Remove level requirements" (`mod_options.iss` Process_LevelRequirements, off in the
  recommended set) writes EB at file offsets 0x080499 / 0x082E95 / 0x0B948D (= VA - 0x400000) and swaps dacom.ini's
  `MPRep.dll` for `MPRep_no_level_reqs.dll`. **MPRep.dll itself rewrites the three displacements to 00 at load** (peeked in
  the running game: EB 00 with the exe bytes alone - the jump lands on the test, which then runs in single player AND
  multiplayer: that is the plugin's MP level requirement). So the exe bytes alone change nothing; the whole option (bytes +
  dll swap) leaves EB 28 / EB 0A / EB 1B: SaveC701 (rank 0) at Manhattan, Lavablade Mk III (level 2) moves up to the
  available rows (+0x24 = 1), BUY stands, no ErrorHelp. A quirk of the ship site: with the option a ship below the level
  is offered even when the standing falls short (the jump skips both; [dis] only, not seen in game). FLvibed reads the two equipment jumps live
  (`DealerLevelGateBuy` / `DealerLevelGateShow`, `core\game\screens\levelgate.h`); the ship page reads the window's own status.
- **Not synchronous in single player.** When the direct calls return, only what the client edits itself has changed
  (the stock; a sale's item removal by `SendRemoveItem`); cash and a bought item arrive 1-2 frames later through the
  server's answers (the window's own purchase shows the same: stock at once, the rest within 15 frames). A page re-reads
  cash and the list on a later frame, never straight after its call.
- **Not run**: the no-ship refusal, the engine refusal, multiplayer.

### Mount, jettison, the final stage: window vs direct
*17 Nov 2026; `dealprobe`, tests\game\dealers_probe.ps1.*
Read [dis] (disassembly reads), then run in game, classic HUD, single player: runs
`research\experience\runs\dealers_probe\20261117_084121\` (all three parts, release at commit e6f97f2a), all EQUAL.
- **InvMount 0x47F720** thiscall(P, node of the window copy P+0x34C, mountedNow) ret 8. Mounting takes a FREE hardpoint only
  (0x585EF0 -> `DealerHardpointFor` 0x585F20(viewer, good, 0); none: NN line `no_place_to_mount`); it sets hardpoint and
  mounted on the copy, queues `mounted`, and docked at a dealer sends ReqEquipment(the copy) (0x4C4040). Unmounting checks
  room: ftol(max(count, 1) x volume) against ftol(hold - occupied), unsigned, equal passes, else `insufficient_cargo_space`;
  a gun leaves the HUD's weapon groups (0x4F6380). **ModifyItem 0x4C4540** = ReqModifyItem + 0x4C43D0 (the client list
  edited at once): the direct route (no window) gave the window's client list and server list exactly, mount and unmount,
  on three cases; the list before any window opened equals the list with one open (no copy refreshed only at an opening).
- **The hardpoint a mount takes** (0x585F20 with any 0, [dis] 0x585F20-0x58630A; verified in game on three cases). It walks
  the ship archetype's hp_type entries (Ship +0x134..+0x138, 20 bytes: type +0, names vector +8..+0xC) in the data's order,
  keeps an entry whose type the item takes (equal to its family value from 0x5835F0, or in the Gun's hp-type list
  0x586038, or the shield generator's 0x586086), matches each of its names to the model's HardpointSummary names
  **without case** (DACOM stricmp 0x586123) and keeps the free ones (0x457F00 == -1). Not a gun: the first free one at
  once (0x586208). A gun (Gun archetype: gun, turret and torpedo types): every free one is gathered; one alone is the pick,
  else the one first in the ship viewer's hardpoint list (+0x564, 32-byte entries; 0x586220-0x5862D9). That list is built by
  0x586B70: each model hardpoint's accepted types (0x586560: the hp_type entries naming it, stricmp) give it the table
  index (table 0x615240: 60 x {HpAttachmentType, IDS}) of the **largest type value** it takes; the list is that index
  ascending, then the name ascending without case (bubble sort descending 0x586DF7, pushed in reverse 0x586E7D). The table
  order is gun 1..10, hp_turret, turret 1..10, hp_torpedo, torpedo 1 (value 36), torpedo 2 (35), mine dropper, CM dropper,
  fighter shield 1..10, fighter shield generator, elite 1..10, elite generator, freighter 1..10, freighter generator,
  thruster. The values (Common.dll's name table, HDE 0.7.1 RVA 0x18CA40, {name, value}): hp_gun 4, shield generators 5-8,
  hp_thruster 9, hp_torpedo 10, hp_mine_dropper 11, hp_countermeasure_dropper 12, hp_turret 13, hp_cargo_pod 14,
  gun_special_N 14+N, turret_special_N 24+N, torpedo_special_1 36 / _2 35, fighter / elite / freighter shield_special_N
  36+N / 46+N / 56+N. So a gun goes to the **lowest-class** free hardpoint that takes it, ties by name: ge_fighter (01 / 02
  class 2, 03 class 3) with 01 and 03 free took HpWeapon01; bh_elite (01-04 class 6, 05 / 06 class 5) with 01 and 05 free
  took HpWeapon05; with 02 and 03 free, HpWeapon02. The window answers the name in lower case (`hpweapon01`), as FLvibed's
  data keeps it; the game never compares hardpoint names with case. A data order by class descending (gamedata
  FreeHardpoints) picks differently: a direct mount must follow this rule (dealers_probe.cpp GameHardpoint).
- **InvMount's two branches** ([dis] 0x47F720-0x47FB30, the dealers plan; not yet verified in game as a whole). Dealer class
  (0x47E460) 0 or 2: the hardpoint branch: +0x948 = the item's id (the row the window keeps after its rebuild); a mount takes
  0x585EF0's pick, sets it on the copy, QueueNN([0x671C70] `mounted`, 0), 0x4C6860(Arch2Good(arch)) (stdcall, takes an arch: the same id; the mount's sound
  by the equipment type, PlayUiSound 0x12..0x16), a type 0x11 gun whose munition (GetEquipmentByName(+0x98)) has +0x78 == 0
  joins the weapon groups (0x4F6200 thiscall(0x674C0C, 0, hardpoint)); an unmount checks the room by 0x4C63E0 (thiscall(window
  +0x330, float* hold = Ship(+0x348)+0x100, float* occupied of the copy +0x34C)), plays PlayUiSound(0x11), a weapon (class 0)
  leaves the groups (0x4F6380 thiscall(0x674C0C, the copy's hardpoint name)), make_internal; then 0x4C6A50 (the viewer) and,
  with no partner window or at a dealer of kind 3, ReqEquipment(the copy). Any other class (the holder branch): one equipment
  of each type (vt+0x10) mounted: the others come off (kind 3: ModifyItem(.., 0); else only the copy's flag), then the item
  (kind 3: ModifyItem(.., 1)). The lines: [0x671C68] no_place_to_mount, [0x671C78] insufficient_cargo_space. The window's copy
  follows the client list by itself: 0x47D2F0 (every frame) rebuilds it (0x4C6B80) and the viewer when the client list's
  count 0x673384 (0x4C4F90) moved, which 0x4C43D0 (ModifyItem's client edit) bumps. FLvibed: core\game\screens\mount_direct.cpp.
- **A checkout with named hardpoints** (17 Dec 2026, HDE 0.7.1, single player; core\game\screens\fit_direct.cpp; run in a held
  world by tests\game\fit_checkout.py: ge_fighter and li_freighter, each at Li01_01 and Li01_02). The game takes any
  hardpoint it is named. **The window's purchase** 0x47EAB0 sends whatever name P+0x394 holds by 0x4C41D0 (ReqAddItem(arch, name, 1,
  1.0, mounted)), and with an EMPTY name puts a gun in the hold by 0x4C4230, also with a hardpoint free [dis]; run: both.
  **The server checks nothing**: ReqAddItem -> 0x6D4EFC0, ReqModifyItem -> 0x6D4F170, ReqRemoveItem -> 0x6D4F100
  (Server.dll) write the item, hardpoint, count and mounted flag as sent: no type, no free place, no room, no price. Every
  refusal is the client's. So: onto a taken hardpoint = ModifyItem(old, BAY, not mounted), then the purchase; a mounted gun to
  another hardpoint = ONE ModifyItem(id, new name, mounted); two that change places: one waits in the bay between. All of it may go
  in one frame (a sale, two moves, two purchases: run); the bought items and the credits reach the client's list within 2
  frames. Client list = server list (ids too) = the save's `equip` / `cargo` / `money` / `wg` lines = the list after a load and in space.
  - **The room's ship** does not follow ModifyItem alone: 0x4C43D0 calls FObjectShip::UnmountEquipment 0x447850 with the NEW name,
    so the model on the hardpoint left stays (seen: an unmount with no window left it) until something rebuilds the ship (InvMount
    and the window's list refresh call 0x447210), and a new gun there would not show (Attach 0x457FE0 only on an empty hardpoint).
    Calling 0x447850 (thiscall on the room's ship: "The room's camera" above) with the OLD name first is enough. `dealers::Mount` with no window does not (its ship keeps the old model).
  - **Weapon groups** go by hardpoint name, so a moved gun loses its group in the game's own unmount and mount (0x4F6380 takes
    the name out of every group, 0x4F6200(0, name) puts it in the first). The checkout puts a moved gun back in the groups it had
    and gives a gun bought onto a taken hardpoint the old one's (both of the kind the game groups by itself); else the game's rule.
  - **Room**: no gun a player's ship mounts has a volume in HDE's data (only the transport turrets, 50), so a swap never fails for
    room there; the refusal was run with a volume written into the archetype in memory (+0x5C; client and server share it).
  - **On a server** [dis, NOT run against one] (dealers.cpp's Buy, Sell, Mount and this checkout refuse nothing for being in
    multiplayer; the maintainer, 17 Dec 2026). The same requests as the window's own go out, in the same order; a checkout sends
    its whole list in one frame, where the window sends one thing a press. The server takes them only while the player's record
    +0x3F4 is not 0 (IServerImpl 0x6D17460..; which state that is was not read) and with its byte +0x64 set (its writer not
    read), else it drops them with no word; it checks no type or place. What a server plugin (FLHook, MPRep) adds is unknown.
    Every read is the client's own: the list 0x672960, the credits, the ship, the market, the weapon groups, the room's ship.
    The client edits its own list at once for a sale, a mount and an unmount, so a dropped request leaves that until the server sends
    the list again; a purchase shows only when answered. A wait ends when the credits and the item are there, or after
    `dealers::kAnswerMs` (5 s, wall time) with "may have gone", the list as it then reads, and nothing sent again.
    The level: the window tests it on a server only where MPRep.dll opened its jump, with a rank it asks the server for
    (0x4C55F0, IServer vt[0x138]); FLvibed has no such answer without the window, so it does not test the level there.
- **Jettison** (the INVENTORY's JettisonAcceptButton, 0x47A9F2): P+0x3A4 != -1, +0x4E3 == 0 (no non-zero writer found:
  always 0), the item not mounted, a player object; then IObjRW+4 vtable slot 14 (+0x38) = 0x5467E0 -> IServer
  JettisonCargo(id, count, client), then NN line `cargo_jettisoned`. The panel's count (+0x93C) opens at 1. The window's
  row selection by InvSelectRow alone does not show `JettisonButton`: the row's own click does (ItemView0N). Window and
  direct (the same calls, no window, in space unpaused): a stack of 15 went to 14, one loot more in the contacts, the line
  once (EXE\FLSubtitles.log `sound-start cargo_jettisoned`), EQUAL.
  The way to the panel is the test of mission cargo, not the panel: `JettisonButton` is dead ([dis] 0x47DDE7-0x47DE77) for a
  mounted item, mission cargo (EquipDesc +0x18) and an archetype that is no loot (+0x6C 0). FLvibed: `dealers::MayThrow`.
  The whole branch ([dis] the dealers plan, 17 Nov 2026; not yet verified in game as a whole): NN_Inventory's control handler
  `InvControlMsg` 0x479D10 (thiscall(window, msg, control, arg) ret 0xC), message 0x1A / 0x26 with the control = +0x934
  (JettisonAcceptButton): `JettisonPanelShow` 0x4795F0(0) FIRST (the panel's controls +0x91C..+0x938 hidden, +0x4BC / +0x944
  shown), then the checks above in that order (InvSelected's answer is read without a null test), then [IObjRW +4] vt+0x38
  (id zero-extended, the count +0x93C as it stands: no range test, OwnClientId), +0x914 = 1.0f (a timer the window's update
  0x47B310 counts down by the frame time; its reader not traced), QueueNN([0x671C64] cargo_jettisoned, 0). Cancel (+0x92C):
  0x4795F0(0) only. The JettisonButton (+0x4B0, 0x47E650) sets +0x93C = 1, +0x940 = the item's count and opens the panel
  (0x4795F0(1), the slider's range 1..+0x940); a count of 1 skips the panel and runs the same calls at once. The slider's
  message 0x3E writes +0x93C (a negative value as 0). FLvibed: core\game\screens\jettison_rules.h, inventory_screen.cpp.
- **Final stage** 0x483AE0: net = W+0x9F8 (the price) - W+0x9FC (the trade-in) - ListValue 0x4C6F70(dealer side W+0x34C) +
  ListValue(player side P+0x34C), both valued against P+0x3A8; ContinueButton (W+0x9E0, +0x6C bits) is shown iff net <=
  cash and W+0x98C == 0. Equal in game at the opening, after one trade-in move (BuySellTradeButton: dealer side 0 -> 150),
  with the credits at the net and one below (the button hidden). `ShipBuyProblem` was shown in all four states.
  Precisely ([dis] 0x4826DE-0x48271A): ContinueButton's 0x26 in 0x4822A0 needs the partner (W+0x974); no ship
  (0x4C3E10 == 0) closes the window (0x45A460); W+0x98C != 0 returns at once (nothing, no line); else 0x483AE0. The button's
  visibility (0x47FEF0) is net > cash AND ShipBuyProblem standing -> hidden: +0x98C does not hide it.
- **The purchase 0x483AE0** ([dis] 0x483AE0-0x483D3E): the sum in 32-bit ints, cash >= net buys (JGE 0x483B58),
  else QueueNN([0x671C74]) only. Buying, in this order: MarketOf(DockedBaseId) (its answer unused) and SendGoodBuy(base, W+0x97C
  the package, 1); a copy of the player side's list P+0x34C (Common.dll's list<EquipDesc> copy, import 0x5C6190); a copy of the
  client's collision groups (0x4C3F00 -> 0x67296C) with every health (node +0xC) set to 1, sent by 0x4C3F10 (IServer vt[0x6C]
  ReqCollisionGroups); 0x4C6250 on W+0x330 and P+0x330 (each window's list emptied, its viewer reset); 0x4C4CC0(cash - net)
  (vt[0x84] ReqSetCash); 0x4C4040(the list copy) (vt[0x70] ReqEquipment); 0x4C3DF0(W+0x348) (vt[0x64] ReqShipArch);
  0x4C4F50(1.0) (vt[0x68] ReqHullStatus); 0x4427E0(1) (the NavBar's kind-0xC entry set again, 0x43E570); 0x4F6190 on
  WeaponGroups (every group freed); 0x5763B0(0x6B, 0) (the command dispatcher); QueueNN([0x671C60], 0), the line
  `ship_purchase_complete`. FLvibed's BUY SHIP makes these calls itself in single player (market_screen.cpp FinalBuyDirect,
  flexe.h "the final stage's purchase"): in game, against the window's own button, the same server requests with the same
  arguments, ship, cash, assets, equipment and cargo, client list and NN line (tests\game\final_buy.ps1, run in the dealers plan).
  The data's stand-ins: ShipTradeIn 0x4C6E90(old ship, true) = +0x9FC and the hull's price = +0x9F8 (equal); the player's
  whole held list valued (1950 in SaveC7BP) is **not** the window's player side (1000): a direct final stage reads the
  window's two lists.
