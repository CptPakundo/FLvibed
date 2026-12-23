# Menus: main menu, load screens, pause menu, options, the server interface

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Main menu, load screens, pause menu*: A load from the pause menu never reaches the menu mode · Front-end buttons · Mission / tutorial message box · The mission message box's stale buttons · The cargo demand · Main menu · Main menu load screen · In-game load/save screen · Pause menu · Control state byte +0x6C · Escape · Pause menu in space · List rows · The save lists' rows · The pending load · Clicks out of focus · The main menu's buttons slide in · The death / mission-failed dialog
- *Options screen NN_Preferences*: The maneuver bar is built in code from hud.ini [Maneuvers] · FLvibed's native buttons · The icon button factory 0x5A0C90 · HUD_Maneuvers · The frame · The control state byte +0x6C · NN_Preferences page switch · NN_Preferences' questions and CONTROLS page · TextControl · NN_Pause · The text / MMOk button class · Raw keys · Icon meshes · HUD 2 hotspots · A top-level control of our own · The hit test 0x59DD80 · The click · A mesh-less icon button must have +0x338 cleared · The nav map lives under NN_MainButton
- *Screens: the menus, verified in game*: The save list needs no window · Save, overwrite, delete with no window = the window's · The gates · The load · The pause count · The options · Not run / open
- *Screens: the server interface and the shared stores*: The server interface · Seen in multiplayer · The IServer table's length, and the slots above by name · The slots · The knowledge reveal · The base's records · The dealers' sends · The save list · The pause count · Left unsigned

## Main menu, load screens, pause menu
*Verified in game 17 Oct 2026.*
- **A load from the pause menu never reaches the menu mode:** space, space-ui, game-load, space or docked (182 of the last 1,200 logs, 6 Nov 2026). What must end with a game hangs on the load count (`GameLoads`), not on Mode::Menu. The pending load's id is there for only a few frames on this way.
- **Front-end buttons** (main menu and its screens) are FlControls with their own mouse handlers; a release does
  `parent->vt[0x5C](0x3004, id, 0)` if enabled (the screen plays the click sound): handler 0x5664A0 (main menu:
  enabled byte +0xE6, id +0xEC) and 0x59A3D0 (character select etc.: enabled +0x498, id +0x4A4).
- **Mission / tutorial message box** (M01's "Enter formation with the USV Brandt" etc.): its window's vtable is 0x5D24F4
  (`exe::VtMissionMessage`, signed 2 Nov 2026 with sigtool on the 0.7.1 install; its OK button = `MMOkButton`); the HUD 2
  skin draws its plate from the box's own rect (89042a3e). Not yet checked against the upstream HDE exe.
- **The mission message box's stale buttons** (the game's bug; Ghidra and in game 17 Nov 2026, the OK box study; fixed by FLvibed the
  same day): the factory **0x48B1C0** makes every box fresh (`operator new(0x36C)`, base ctor 0x59F860, which writes up to +0x328;
  [0x671FF4] = box, +0x364 = 0, +0x368 = 0) and calls the **builder 0x48A4C0** through its vtable slot +0x24 (0x5D2518; the one
  call, 0x48B244: `bool thiscall(box, a, b) ret 8`; `exe::MissionMessageBuild`). The builder first sets the mode +0x360 from
  0x671FF8, then stores only the controls this box has: +0x330 MissionCloseButton (mode != 6, or OK), +0x334 the title, +0x338
  the text, +0x350 MMYesButton (buttons & 1), +0x354 MMNoButton (& 2), +0x358 MMLaterButton (& 4), +0x35C MMOkButton (& 8),
  +0x340..+0x34C DropCargo / its text / DCCancel / its text (mode 4); +0x33C is never written. Nobody clears +0x330..+0x35F, so
  they keep what the heap block held. The handler **0x48AF30** (message 0x26) compares the pressed control with +0x340 (jettison
  the good, close), +0x348 (close), +0x350 (PopUpDialog 1), +0x354 (2), +0x358 (4), then +0x330 / +0x35C (8, mode 6): first match
  wins. Docked, the next box comes back at the same address and its OK button at the previous box's YES button's address, so an
  OK after a YES / NO / LATER box sent **1** (instance 4, release without the fix: 24 / 24 OK boxes,
  `research\experience\runs\okyes\20261117_234209_okbox_before`). The same bug can turn an OK after a cargo demand into DROP CARGO
  (a jettison) or CANCEL (closed, nothing sent): not reproduced. **FLvibed's fix** (`core\host\fixes.cpp`): a detour at the
  builder's entry zeroes +0x330..+0x35F (missionbox::ClearControls) and calls the builder; every field the handler compares is
  then 0 unless this box made the control. Verified in game 17 Nov 2026 (instance 4, release): with it 0 / 24 OK boxes sent
  1 (all 8; the YES / NO / LATER boxes before them still sent 1 / 2 / 4; `20261117_235334_okbox_after`), and M01a's story box after
  a launch sent 8 in 5 / 5 rounds before (`20261117_234308_story2`) and after (`20261117_235419_story2`, its fields now 0). The builder, the handler and the factory are byte-identical on HDE 0.7.1, the
  upstream HDE exe and vanilla 1.1 (the `vanilla11` instance's exe; the signature resolves on all three): vanilla has the bug too.
- **The cargo demand** (GitHub issue 76; Ghidra and in game 11 Nov 2026, instance 9, SaveC706, 1280x800 and 4K): the same box in **mode 4** (box +0x360 from
  0x671FF8). The client's slot 0x53DB40 (IClient table 0x5E6828; it needs the player's ship) calls **0x48A180 `void cdecl(u32 ship, u32 good)`**
  (`exe::CargoDemandOpen`): it keeps the ship at 0x671F78 and the good at 0x671F74, counts the player's units of the good, builds the text as a FmtStr at
  0x671F98 (`exe::MissionMessageFmt`; IDS 1310 mad lib: "Hand over your Nanobots(15) or I'll open fire!") and makes `NeuroNetMissionMessage`. The builder
  0x48A4C0 then makes `MissionCloseButton` (the X), the title `MissionMessageTitle` = the ship's name ("Andrew Farhat"), the rich text `MissionMessageText`
  (formatted from 0x671F98 by exe::FmtStrFormat at 0x48ABBE), `DropCargoButton` + `DropCargoText` (IDS 1311 "DROP CARGO") and `DCCancelButton` +
  `DCCancelText` (IDS 1597 "CANCEL") - no MM* button. **Nothing pauses** (UiBusy is set only in mode 6), and the update 0x48ADF0 closes the box **20 s** after it
  opened (the seconds it has stood: the float at box +0x364), at once when the ship is gone, unknown or out of reach (0x45A490). The handler 0x48AF30: DROP CARGO jettisons the whole stack of the good (the
  player's object's vt[0x38]) and closes; CANCEL and the X close only. A second demand ends the first and makes the next box in the same call, at the same
  address as seen (the skin's registry kept the first one's record: `uiskin` HideOwn hides a rebuilt window's new mesh again). Test aid: `uiskin
  cargodemand <ship id> <good id>` with a ship spawned near (`spawn ... 1 400`).
  In game 11 Nov 2026 (instance 9, SaveC706, 1280x800 and 4K): the game **keeps its own flight HUD** under the box (`hud_style 0`: every panel shown) but
  switches the cursor to the **arrow** for it wherever the mouse is, so it read as a NeuroNet window (Mode::SpaceUi) and HUD 2 stood down: FLvibed's mode
  now counts the box as part of the flight view (`core\game\coreframe.cpp` FlightViewOnly, `missionboxscreen::IsDropForm`, which tells the form by the box's own children, never by its
  button fields +0x330..+0x35C: the game leaves them as a freed box held them, the OK box study; FLvibed zeroes them since 17 Nov 2026, "The mission message box's stale buttons" above). Under the box the game takes the
  flight commands (the throttle went 0 -> 80 m/s, the pad's left stick) but does not steer by the mouse (the pad's right stick turned nothing: the arrow is
  not the flight cursor). The opener with a spawned ship that was attacking the player closed at once (twice); a neutral one held the box its 20 s.
- **Main menu** = static object 0x67B780 (vt 0x5E27CC, handler vt[0x5C] = 0x566BD0). Unnamed buttons with ids
  0x10 New Game, 0x03 Load Game, 0x04 Multiplayer (confirmation dialog 0x4740F0), 0x0A Options, 0x0B Exit
  (0x471F30; **asks "EXIT GAME?"** - verified 28 Oct 2026, HDE and vanilla: `ExitButtonBox0` = YES (left),
  `ExitButtonBox1` = NO, the MMOk button class vt 0x5E614C; YES ends the process at once, exit code 0; the pause menu's
  Quit = the PauseButtonBox with action code 5 (`pausecodes`), asking in NN_Confirm `Confirm_delBtnYes` / `No`); ids 0x10/0x03/0x0A are acted on after a short transition (+0x568 id, +0x56C pending, then +0x80).
- **The load's frame, the save list and the menu's buttons (6 Nov 2026; decompiled and signed, not verified in game unless marked):** 0x578F70 `thiscall(float dt)`: BeginScene, 0x59E500, the bar, its text, then `exe::UiBatchClose` 0x59E5A0 from 0x5790ED with the scene open (probe 9, seen on every path). Its float is the seconds since the last tick, no progress: the bar control (vt 0x5E44A4) adds it to +0x330, wrapping at +0x338, so **no 0..1 progress exists**. Verified in game 7 Nov 2026: two controls are named `LoadingProgressBar` (the bar, vt 0x5E44A4, top-level, and its image child, vt 0x5E4D7C, which a name search may return first); the bar's +0x33C is `LoadingProgressText` (VtTitleText), text object +0x334 -> {+0 wchar_t* "LOADING", +4 8, +8 0x7FFF}, its colour set (property 0x33 from 0x679BB0) and drawn (vt+0x34 = 0x58A7F0, no visible-bit check) each load frame before the batch close; its glyphs reach the screen after anything drawn at that close, so HUD 2's loading screen sets it to a space by its setter (message 0x1D) at the frame's start (`exe::LoadFrame`; `skinload`). Writing the buffer's characters changes nothing: a TextControl draws the layout made when its text was set. `exe::SaveList` 0x67E970 (manager 0x67E7B8 + 0x1B8): node [next, prev, record]; record +0 file name, +0x200 hidden, +0x218 description, +0x224 description id, +0x228 FILETIME; filled at the startup scan, no screen needed. The menu's update 0x566510 rewrites every button through its vt[0x14] while the slide runs (a double at menu +0x560, probe 8) and leaves them alone at rest; a button draws its own caption. ToolTip and Rollover: see "The hover help's fields" (the text at +0x7C; +0x159 is a click's dismissal, not "showing"). `Version` is the TextControl at 0x67BCC8.
- **Main menu load screen** = character select, static 0x67AE10 (vt 0x5E2A84, handler 0x56C360): buttons
  LoadCharacter (+0xC8, id 0x3003), DeleteCharacter (+0xCC), MainMenu; save list = list control at +0xD8 (vt
  0x5E5CB4, also the `CharSelDesc` control): +0x8A4 rows, +0x8AC selected (-1 none), +0x8C row data (CHARACTER_ID =
  the save's file name, e.g. `SaveC702.fl`; rows in the screen's sort order), +0x48C row objects (vt[0x10] = item
  id), +0x8A2 enabled. The list's click (mouse handler 0x5A2710): selection = hovered row (+0x7C), then
  `parent->vt[0x5C](0xF001 click / 0xF002 double-click, item id, row)`; a selection enables LoadCharacter.
  **Its handler's 0x3004 branch (read 17 Nov 2026, Ghidra decompile of 0x56C360's first half, the menus plan; not traced live):** every
  0x3004 first plays `PlayUiSound(0)` (the click), whoever sent it, then acts on the id. **0x3003** (LoadCharacter): returns at once while
  the byte +0x110 is set; else hides the page's controls (+0xB8..+0xF0 lose +0x6C bits 0-1, +0xF4..+0xFC gain them), disables both lists
  (+0x8A2 = 0) and the three buttons +0xC8 / +0xCC / +0xD0 (+0x498 = 0) and goes on to the load. **0x3002** (DeleteCharacter) is a
  two-step on the byte **+0x318**: with it clear it sets it, hides the scroll bar, both lists and the three buttons, disables the buttons,
  and with a row selected (+0x8AC != -1) calls 0x488A80(this, 0x488B70(0x5A1F20(row)), 0) (the question, by its use; not read); with it
  set it clears it, shows and enables them again, copies the row's 0x200-byte record, empties both lists and calls CharDestroy (1: the
  selection cleared, the list rebuilt; else IDS 0x73B / 0x73C and the list fetched again). **0xF003** with +0x318 set clears it and shows /
  enables them, deleting nothing. 0x300C does as 0x3003's hide.
  FLvibed's front pages refuse every press while +0x318 stands (`core\game\screens\front_rules.h`).
  **The rest, read 17 Nov 2026 (U3 verifier, Ghidra MCP decompile + disassembly of 0x56C360, 0x488A80, 0x4883B0, 0x488800, 0x56B330;
  not traced live):** the controls are found by name in the screen's init 0x56B330 (vt 0x5E2A84 + 0x24): vt[0x10]("LoadCharacter") ->
  +0xC8, ("DeleteCharacter") -> +0xCC, **("MainMenu") -> +0xD0** (0x56B39C..0x56B3A6). The question 0x488A80(screen, text, 0) loads IDS
  **0x75C** (1884), formats it with the row's description (0x488B70: the record's +0x224 string id, else +0x218) and opens `NN_Confirm`
  (0x59DB20, the screen its parent); that class (vt 0x5D22E4: init 0x4883B0 = `Confirm_deleteBox`, Yes +0x338, No +0x33C; vt[0x5C]
  0x4887D0 passes 0xF003 / 0xF004 to vt[0xA8] 0x488800) answers in 0x488800 on a click (message 0x26): **`Confirm_delBtnYes` (DELETE)
  -> parent vt[0x5C](0x3006, 1, 0); `Confirm_delBtnNo` (KEEP SAVE) -> (0x3006, 0, 0)**, then closes itself. The screen's **0x3006**: 1 ->
  its own vt[0x5C](0x3004, 0x3002) = the delete's second step (CharDestroy); 0 -> (0x3004, 0xF003) = shows the controls again, deletes
  nothing; any other answer does nothing. So **any second 0x3002 while +0x318 stands deletes the selected row at once, with the question
  still on screen**, and **0x3003 does not look at +0x318** (only +0x110): a press of DELETE or LOAD by code under the question would act;
  front_rules.h's LoadMay refuses every action while `asking`. **0x3003's tail** (also 0xF002, a double-click on a selected row): +0x114 =
  1 (0x300C writes 0), +0x110 = 1 (the load started: a second 0x3003 / 0x300C / 0xF002 returns at once), +0x108 = +0x10C = 0, then
  0x564570(0x1B) plays `ui_select_item` table entry 0x1B; the load itself runs later (not read). 0xF002 is not under 0x3004, so a
  double-click plays no PlayUiSound(0). Other messages: 0xF001 (row select, range-checked against both lists' +0x8A4, then 0x56BD40 with
  the item), 0xF005 (both lists' scroll +0x88C from the bar).
- **In-game load/save screen** `NN_LoadSave` (created by 0x488970 `cdecl(mode)`: mode 1 load, 2 save; name
  0x5D1D38): save list vector at +0x344/+0x348 (36-byte entries, entry +0 -> CHARACTER_ID); load-by-index 0x4880F0
  `thiscall(index)` = what its Load button (`LoadSave_LoadGame`, +0x5B0, enabled +0x5D5, selected row +0xE88) and
  a double-click do: LoadGame, then 0x4A7690, closes the screen, 0x4120D0(1).
  **A row is selected only through its notify** (read 15 Nov 2026 in 0x486CA0 / 0x487CB0, confirmed in game, the second triage round A):
  `vt[0x5C](0xF001, 0, row)` range-checks the row against +0xE80 (the names list's count), writes +0xE88 / +0x1744 (the
  two columns' selection) and calls 0x487CB0, which fills the info panel and sets the buttons' enabled bytes +0x5D4..+0x5D8
  (SAVE, LOAD, DELETE = +0x5D6, MAIN MENU, RESUME; DELETE and SAVE stay 0 on a save marked +0x200 / +0x201). DELETE's
  click (button +0x5B4) does nothing while +0x5D6 is 0, so a write of +0xE88 alone selects a row the buttons never see
  (instance 11, SaveC702, the pad's X: `delete_on 0`, no confirm, before the fix; `delete_on 1 confirm 1` after it;
  `menuprobe window` prints both; `runs\menu_rows\20261115_040251_before`, `20261115_040939_after`).
  **Its buttons and confirms (read 17 Nov 2026 in 0x486CA0 / 0x487CB0 / 0x487550, Ghidra decompile + disassembly, the menus plan;
  `core\game\screens\saves_rules.h`):** +0x334 the mode (1 load, 2 save; the list's double-click 0xF002 loads in 1 or 3); the buttons
  at +0x5AC SAVE, +0x5B0 LOAD, +0x5B4 DELETE, +0x5B8 MAIN MENU, +0x5BC RESUME, their enabled bytes +0x5D4..+0x5D8, the X at +0x1788
  (no enabled byte: 0x4A7690(+0x330), the lists' and the window's teardown). Message 0x26 (a button's click) acts only while the
  button's byte is set: LOAD also needs +0xE88 != -1 (then 0x4880F0(+0xE88)); DELETE too, then NN_Confirm with IDS **1884** (0x75C,
  the description formatted in), state +0x338 = 1; MAIN MENU NN_Confirm with IDS 1883 (0x75B), state 2; RESUME 0x4A7690 and the
  window closed; SAVE 0x487550. 0x487CB0(-1) (no row; after a save or delete) sets SAVE / MAIN MENU / RESUME on, LOAD / DELETE off;
  a row: all five on, except a record with +0x200 or +0x201 set (the game's own saves, AutoSave / Restart): SAVE and DELETE off, LOAD
  on. **0x487550:** copies the selected row's CHARACTER_ID to +0x368, reads the edit (+0x1764; 0x57C2C0 copies the 12-byte entries'
  first wchar, at most 30) into +0x568, clears +0x368 when the row's description (entry +0x18) differs from it; an empty text then
  takes the template (+0x354 + the number +0x364); with +0x368 still set it asks NN_Confirm with IDS **1798** (0x706), state 4,
  else it saves at once through ServerIface vt[0xE8] and refetches. The confirm's YES returns as 0x3006 with the state.
  Seen in worlds, 20 Dec 2026: mode 3 is the load window after a death (LOAD and MAIN MENU alone, no X); a save's record holds its base
  at +0x264 (a CRC, 0 in space); the main menu's buttons hold their word, a `wchar_t*`, at +0x7C; the front load screen's buttons are
  shown only after its slide, about 2 s.
- **A save whose ship is not installed ends 1.1 at its start, and on both games its LOAD does** (seen 20 Dec 2026): the main menu's login
  (0x573860 -> 0x5739C0) reads every save (Server.dll 0x6D48E80 -> 0x6D48D50 -> 0x6D47120), which calls Common.dll+0x91F38 with a null
  ship. FLvibed cures both (`fixes.cpp` LostShip; HUD 2's load page offers no LOAD; the classic one still does).
- **Pause menu** `NN_Pause` (name 0x5D04D4): opened by 0x4A75C0 `cdecl()` = the Escape key's path (its single
  caller is the key dispatcher; refuses when [0x67DCC8] is set or other gates hold). Buttons `PauseButtonBox0..4` at
  +0x338+4i with action codes at +0x360+4i (per context): 1 Resume, 2 Save (docked only), 3 Load, 4 Options,
  5 Quit; action 0x4A7210 `thiscall(code)` (code 3 -> 0x488970(1), code 2 -> 0x488970(2), code 4 deletes the pause window
  and creates `NN_Preferences` at 0x4A743F; decompiled 18 Dec 2026). Where every window is made, on both versions:
  `docs\game\windows.md` "Where each window is made (the doors)".
  **Escape out of the open menu (read 17 Nov 2026, Ghidra, the menus plan; decompiled, not traced live):** the window's
  key handler at +0x32C (vtable 0x5D4614, set by the constructor at 0x4A7772) is registered by PauseInitElements for the
  commands 0x11, 0x0F and 0x14 (USER_CANCEL) through 0x5760D0 (0x4A7025..0x4A703B); HandleKey 0x576410 asks handlers newest
  first, so it answers before the key dispatcher's 0x5B2440. Its entry 0x4A7070 runs 0x4A7210(1) (Resume) for each of the
  three and returns 1: Escape = code 1, the Resume button's own call (not the 0x3006 message, which is only the quit's YES).
  NN_Pause's vt[0x2C] 0x4A70D0 (per frame) keeps the cursor shown and deletes the window once +0x331 is set.
- Death and mission failure show the same dialog, the log window `NeuroNetStoryStar` in its death mode: `LoadAutosaveButton`,
  Main Menu, `LoadSavegameButton` (text buttons, native click). The path (decompiled 18 Dec 2026, the same bytes in HDE 0.7.1
  and vanilla 1.1; not traced live): StoryStarOnMissionMessage 0x4B9C60 sets SetForceMissionLog(1) 0x45DCC0 and runs
  `RunCommand(0x67, 0)` at 0x4B9F5A, the manager opens the log, and NeuroNetStoryStar::Create 0x4BB810 reads the flag and
  builds the three buttons (`LoadAutosaveButton`'s only reference is 0x4BBA24, inside it). `NeuroNetMissionMessage` is the
  popup box, made only by 0x48A380 and 0x48A180 (`docs\game\windows.md` "Where each window is made (the doors)"). Verified 17 Oct 2026: self-destruct (death) and King
  destroyed in M01 ("Mission Failed. King has died."), then Load-FLSave from the dialog.
- Destroying a space object the game's way: server.dll `pub::SpaceObj::Destroy(u32 id, DestroyType)` (export
  `?Destroy@SpaceObj@pub@@YAHIW4DestroyType@@@Z`, Fuse = 1 explodes as if killed). Player ship id at 0x673378.
  IObjInspect `get_id()` is vtable **slot 8** (FLSDK's `// 32` comments are byte offsets: get_target 116 = slot 29).
- Mission offers (RTC CharacterEncounter, e.g. M01's offer in the Equipment room, autoplay): decision window
  `OfferDialogAcceptButton` / `OfferDialogDeclineButton` / `OfferDialogCloseButton` (the always-present BtnAccept /
  BtnDecline of `RequestDisplay` are other windows, state 0x0A when hidden).
- **Control state byte +0x6C**: bit 0 = shown (0x0B shown, 0x0A / 0x08 hidden). Room scenes (story / bar RTCs) hide
  every room button (0x08) while the NavBar itself stays shown; during an RTC that follows a room entry the NavBar
  can instead stay busy (`navbar+32C`) for the whole scene.
- `0x41A3E0` = IsPlayerInCutscene (Console plugin source; float [0x6166B0] > [0x5C7474]); the Neural Net voice
  queue waits on it. **Verified 21 Oct 2026** (`research\tools\cutscene_float_probe.ps1`): [0x6166B0] is the cinematic
  letterbox, 0..1 - 0 in a plain room, ramping to 1 within 0.6 s at a room cutscene (M01 Juni bar scene, M04 Benford's
  Van Pelt scene) and during room entry transitions, back to 0 within 0.6 s of a USER_CANCEL skip. Van Pelt's scene
  keeps the room buttons shown (and at times no NavBar), so only this tells it: `exe::IsPlayerInCutscene`, room.cpp
  NavBusy "scene" first; the harness skips it like the others (M04: Benford docked 2.5 s instead of ~200 s).
- **Escape** is the game command `USER_CANCEL` (keymap key 27; key dispatcher 0x5B2440 code 0x14 -> pause menu
  0x4A75C0 when nothing else takes it). Sent through the command system (FLController `tap USER_CANCEL`) it skips
  base animations like the key does (verified 17 Oct 2026): a room's entry transition (NavBar busy, `navbar+32C`:
  Bar ready 9.8 s -> 1.8 s) and the planet launch sequence (mode docked, NavBar gone: launch 14 s -> 3.5 s; the
  short launch cutscene after it is not shortened), and **room story scenes** (M01 Juni bar scene: skipped after 2
  of ~21 lines, room ready 0.2 s later; the mission continues normally: offer in Equipment). With nothing running it
  pauses in space; in a room it does nothing, F1 pauses (seen 22 Dec 2026). Skipping story cinematics with Esc is an
  **HD Edition feature** (its CHANGELOG v0.7): in-space mission cutscenes (Act_CallThorn, mode `cutscene`) are not skippable
  by design, nor does the pause menu open there. The docking cutscene is ("Targets, contacts, docking"; HDE v0.5 multiplied the maximum docking initiation distance by 5; HDE after 0.7.1 removes the limit, Common.dll
  0x0638AC: `docs\compatibility\README.md`). (`skip_transition_scripts`, a freelancer.ini key read at 0x5B58B0, is the
  player-facing way to drop room transitions; not used for tests.)
- Load from the main menu: the menu's own screen transition ~2.5 s, then < 1 s to space.
- Chat input: opening it (USER_CHAT) shows a control named `CTID` within a frame; it closes on Enter.
- **Pause menu in space**: four slots (Save only when docked). Quit asks in `NN_Confirm` with `Confirm_delBtnYes` /
  `Confirm_delBtnNo` (text buttons, native click).

- **Save screen, chat field, load lists on the pad (verified in game 25 Oct 2026, HDE 0.7.1, 4K and 720p; code
  `modules\controller\src\impl\padmenus.cpp`, `newgame.cpp`, `osk.cpp`):** the in-game `NN_LoadSave` in save mode (pause code 2)
  has `LoadSave_SaveGame`, `LoadSave_Delete`, `LoadSave_MainMenu`, `LoadSave_ResumeGame`, `LoadSave_Close` (the X),
  `LoadSave_DescripButton` (the description field's frame), the unnamed game list (vt `VtGameList`) + `LoadSave_Scroll`,
  and the description edit **`LoadSave_Edit2`** (vtable 0x5E5BD4, a text-edit class: its key handler object sits at +0x498
  and is the keyboard focus 0x67C3AC while the screen is up; the text = entries of 12 bytes (char + flags) in a vector at
  +0x4C8 / +0x4CC / +0x4D0, the caret +0x49C, the maximum length +0x510 (30 here), case mode +0x50C (1 upper, 2 lower), an
  allowed-character set at +0x514 when +0x52A is set, IME at +0x52C; vt[0xA8] = TextSetProperty). Its char handler
  vt[0xC8] 0x57CEB0 takes `USER_CHAR` (WM_CHAR through exe::WinKey 0x577850, iswcntrl refused, the limit enforced), its
  key handler vt[0xC4] 0x57C9B0 takes `USER_KEY`: Backspace / Delete erase, Home / End / arrows move the caret, Enter
  notifies the owner with vt[0x5C](0xF003, edit, 0), Escape 0xF004. **Typing through the game's own message handler
  works out of focus** (fl::SendChar / debug `type`): FLvibed's on-screen keyboard and the description pre-fill use it;
  the sources compile as ANSI, so a non-ASCII literal (the middle dot) arrives as two characters. The load mode has
  `LoadSave_LoadGame` instead of SaveGame. **The chat field `CTID` (vt 0x5CFEC4) is itself the edit** (key focus = CTID +
  0x498) and the mode stays `space` while it is open; Enter sends and closes it.
- **Text edits, which control takes typed text (Ghidra HDE 0.7.1, 17 Nov 2026; the menus plan, `core\game\screens\text_rules.h`):**
  every text edit class keeps the base's character handler: vt[0xC8] = **0x57CEB0** (`exe::TextEditChar`) in the base UITextEdit
  vt 0x5E4844 (constructor 0x57B8D0), LoadSave_Edit2's 0x5E5BD4 (0x59C6F0) and the chat's CTID 0x5CFEC4 (0x46BE00); only the key
  handler vt[0xC4] differs (0x57C9B0; CTID 0x45F700, whose Return / Up / Down jump-table entries 0x45F828 / 0x45F830 / 0x45F834
  console.dll re-points). The key-handler object at +0x498 has a vtable per class (0x5E4830 / 0x5E5BC0 / 0x5CFEB0). So "a text edit
  holds the focus" = [0x67C3AC] - 0x498's vt[0xC8] is 0x57CEB0 (a window's key handler, NN_Pause's +0x32C, is not). 0x57CEB0 in
  order: +0x6C bit 0 clear = returns 0 (not taken); iswcntrl = taken, nothing typed; case mode +0x50C; the character set (+0x52A,
  +0x518, the stand-in +0x528); no selection (+0x4A0 == +0x4A4) and the count >= +0x510 (0 = no limit) = refused; else inserted at
  the caret +0x49C. The plugins sit in that path: console.dll re-points the base key handler's table (0x57CE00 Backspace, 0x57CE10
  End, 0x57CE14 Home, 0x57CE18 Left, 0x57CE20 Right, 0x57CE24 Delete) and hooks 0x57BAF3 (IME); FLSharp's copy / paste replaces the
  default-key entry 0x57CE3C (`research\repos\Console\console.cpp:75-83, 164`; `research\repos\FLSharp\src\copy_paste.cpp`); the
  key table: entries 0x57CE00..0x57CE3C, chosen by the byte table 0x57CE40[key - 8], so every key without its own case (Ctrl+V 0x56,
  Ctrl+C 0x43) lands on 0x57CE3C, but only with no selection (+0x4A0 != +0x4A4 skips the table). CTID's key handler 0x45F700 takes
  Return / Escape / Up / Down only while the key is down and the edit shown, and passes every other key (and every key-up) to
  0x57C9B0 with the same event, so FLSharp's copy / paste works in the chat too (read, VERIFY U7). Return there sends through
  `ChatServerIface->vt[0]` with no single / multiplayer branch (Server.dll or RemoteServer.dll behind the same pointer, docs\game\menus.md
  "The server interface"). cyrillic_chat (FLHDE, `cyrillic_chat.c`) hooks only the window procedure's call of exe::WinKey
  (0x5B0BCE) to turn a code-page WM_CHAR into Unicode: no handler slot changes, and a direct exe::WinKey call (FLvibed's keyboard,
  Unicode already) passes after it. **Seen in
  game (instance 5, 17 Nov 2026, runs `verify_text\20261117_180510` main + `keymod`, and the lane's after-run):** keys sent through
  exe::WinKey reach them: Home + Delete + End edit the save description, console's Ctrl+Backspace erases a word when Ctrl is held in
  the game thread's own key state (`keymod`; a posted WM_KEYDOWN VK_CONTROL does not reach GetKeyState: one character went), and
  **Enter through exe::WinKey submits the chat line** (CTID closes, console stores it: Up on the reopened line recalls it).
- **List rows (both the front-end list vt 0x5E5CB4 and the game list vt 0x5E5F9C):** +0x7C = the hovered row (the data
  index the click handler selects; read it instead of computing rows from the cursor - `ui::ListHoveredRow`), +0x8A4 the
  row count, +0x8A8 the visible rows (20), +0x8AC the selected row (front; the in-game screen keeps its selection at
  NN_LoadSave +0xE88), the scroll bar's position +0x3C8 = the first visible row. The drawn row pitch is **0.029 H on
  both lists** at 4K; the first row's text centre lies 0.2486 H above the screen's middle on the front list, 0.2246 H in
  game. **The hit rows** (measured 25 Oct 2026 by sweeping the cursor down each list and reading +0x7C, 4K): the front
  list's row 0 spans 0.2639 .. 0.2343 H above the middle (centre 0.2491 = the text's), the in-game list's 0.2593 ..
  0.2296 (centre 0.2447, 0.7 row above its text); both pitch 0.0293 H (`ui::ListRows`; the 0.0318 H it had for the
  front list drifted a row after a dozen rows, the stepping re-anchors on +0x7C now).
- **The save lists' rows** (read 15 Nov 2026 from Freelancer-Decomp `list_box.*`, `nn_load_save.cpp`,
  `page_character_select_single.*`, `ui_scroll.*` and confirmed in game, `menuprobe rows`, the second triage round B): each list is two
  ListBoxes, names and dates, sharing one UIScroll. Front: CharSelDesc / CharSelTime at the page +0xD8 / +0xDC, CharScroll
  +0xD4, 20 rows (the refill writes 0x14). In game: embedded in NN_LoadSave at +0x5DC / +0xE98 (so +0xE80 / +0xE88 are the
  names list's +0x8A4 / +0x8AC), the rows +0x1754 (0x14 load, 0x10 save), LoadSave_Scroll +0x1758. ListBox: +0x84 the font,
  +0x88C the first row drawn, +0x89C the box's height (UI units; drawn at its position's z +0x68, FUN_004176c0: px = height x
  the UI camera's y scale / |z|), +0x8A8 the rows drawn. Draw steps rows by the font's line height (IFont vt[0x18]) and the
  hover divides the cursor's offset in the box by it, checking only the row count, not +0x8A8. The scroll bar's value is the
  first row (its move tells NN_LoadSave 0x3E, which writes both lists' +0x88C); +0x3C0 / +0x3C4 range, +0x3CC page, +0x428
  the page its range command 0x37 restores, command 0x38 (vt+0xA8) sets the value, clamps it to range - page and lays the bar
  out; +0x338 its height (in game; the front CharScroll's +0x338 read 6161 px at 1280x800, not its drawn height). **The rows
  do not follow the font:** the game's own line is 23 px at 1280x800 (20 rows = 460 px), HUD 2's 29 px at 1280x800 and 63 px
  at 3840x2160, against an in-game panel (the bar's height, 0.465 x the UI scale) of 459 px / 1240 px and a front box of 478 px
  / 1290 px, so at 1280x800 the last rows ran past both panels and at 3840x2160 past the in-game one (frames
  `runs\menu_rows\20261115_040251_before`). The in-game box (0.0325 x rows = 643 px at 1280x800) is itself taller than its
  panel: the bar ends where the panel's rows do. FLvibed's HUD 2 shows the rows that fit (`modules\hud\src\skinlists.cpp`).
  **The columns' widths** (read 21 Nov 2026 in ListBox::Draw 0x5A2360 and Freelancer-Decomp `list_box.cpp`, confirmed in game,
  the save dates fix): +0x60 the box's position (x = its left edge, where every row's text starts, left-aligned), +0x898 its width (UI
  units, projected like the height by FUN_004176c0); Draw measures each row's text (row vt+0x10 the text, font +0x84 vt+0x20
  `thiscall(int* wh, const wchar_t*, -1)`) and passes what exceeds floor(projected width) to the row's paint, which cuts it at the
  box's right edge, pixel by pixel; HitTest uses the same x / width. The names' box ends exactly where the dates' begins (front
  1280x800: dates 136 px; at 100 % the widest date "07/11/2026 17:44" is 140 px, so the classic HUD cuts the last digit on HD
  Edition and 1.1 alike; 168 px at 125 %, 208 at 150 %). **Both windows make their lists anew at each open**: the front
  CharSelDesc / CharSelTime changed address at every LOAD GAME (`runs\savedates\switch_hde`), as NN_LoadSave is made by 0x488970.
  Under HUD 2 the dates' box grows left to its widest date and the names' box ends a space before it (skinlists, card 14).
  **Who reads a row's text** (read 21 Nov 2026 in Freelancer.exe): the row (vt 0x5C8CB8, made by 0x417620) keeps its
  own copy: vt+0x10 (0x4313F0) returns +4, vt+0x14 (0x414920) copies a new text into its buffer (realloc) and drops its glyph
  cache; ListBox::SetItemText 0x5A1EB0 = vt+0x8 (the font) + vt+0x14. The only code that reads the rows (+0x48C, every
  instruction with that offset in the ListBox's functions) is the constructor / destructor, SetItemText, AddItem, Draw 0x5A2360 and
  MouseEvent 0x5A2710, which passes the selected row's text with its index to the parent (0xF001 click, 0xF002 double click). Both
  parents ignore the text and take the index: NN_LoadSave 0x486CA0 (the selection, SelectSave 0x487CB0 from its record, the load
  by index) and the front page 0x56C360 (GetItemData 0x5A1F20 of the index, the load of the selection). The names the game uses
  (save over: the typed text against the record's name; delete's "delete <name>?"; the next "Save N" number) are its records'
  (Freelancer-Decomp `nn_load_save.cpp` SaveGame / the delete case / the refill, matching these handlers). So the drawn text can
  change without touching any of it: HUD 2 ends a cut name with "..." (skinlists). (`exe::VtListRow`'s comment
  "vt[0x10]: item id" means this text pointer.)
- **The pending load (verified in game 25 Oct 2026, `menu::PendingLoad`, debug `pendingload`):** the CHARACTER_ID at
  **0x67EA78** (`exe::PendingLoadId`, a char buffer: "SaveC702.fl") is the save the game is about to load: 0x5B2C70
  `cdecl(const CHARACTER_ID*, bool)` copies it there (Common.dll CHARACTER_ID::operator=) and requests game state 7
  ([0x67ECC4]), the loading state machine 0x5B2A30 (case 1) loads it through 0x5AB1F0 (an FDUMP "..." and [0x67ECBD]
  when it fails). Callers: the in-game load screen's load-by-index (0x488144, i.e. `LoadSave_LoadGame` / `loadsave`)
  and the death dialog (0x4BC8D5). It is written the moment the load is requested and **never cleared afterwards** -
  not by the load, not at the main menu (0x5B0810, which zeroes its first byte, has no direct caller) - and the main
  menu's character select does not write it (its load takes another path), so only a CHANGE of the value names a load
  (newgame.cpp); a stale value is the previous in-game load.
- **Clicks out of focus:** the virtual mouse's buttons never reach the game while it is not the foreground window (its
  DirectInput mouse is read only in the foreground: dimouse stateCalls = 0), so background tests of pad flows must act
  natively (uiclick::Click, the lists' selection fields, menu::Load); the cursor position still moves.
- **The main menu's buttons slide in** from the left over ~0.3 s after the menu appears (their rect x is negative
  meanwhile): a first-focus snap must wait until the button is on screen. The front buttons never report as the
  hovered control (0x67DCD8 stays 0): find them by rectangle.
- **The death / mission-failed dialog** after `selfdestruct`: `LoadAutosaveButton`, `LoadSavegameButton` (MMOk text
  buttons) appear ~2 s after the death camera, children of the log window `NeuroNetStoryStar` with `MainMenuButton`, each with a
  caption of its own (`LoadAutosaveText`, `MainMenuText`, `LoadSavegameText`: vt 0x5E4F24 texts, read 7 Nov 2026 by `uinames`); the pause menu's quit asks in `NN_Confirm` (`Confirm_delBtnYes` / `No`),
  the front-end DELETE asks in the same `NN_Confirm`.

## Options screen `NN_Preferences`
*Verified in game 25 Oct 2026, HDE 0.7.1, 4K 16:9; screenshots `research\experience\ui_2026-10-25\`.*
- One class for both entries (the main menu's Options and the pause menu's code 4). Page buttons are icon buttons
  (vt 0x5E15F4) named `interfaceButton` (GENERAL), `keymapButton` (CONTROLS), `VideoButton` (PERFORMANCE),
  `AudioButton` (AUDIO), `CreditsButton` (main menu only), `MainMenuButton` (MAIN MENU / in game RETURN TO GAME); the
  selected page's caption is yellow. **Main menu**: centres x 996, y 492 + 238 i (i = 0..4), MainMenuButton y 1920, half
  364 x 73: **one free slot at y 1682**. **In game**: x 1080, y 506 + 216 i (i = 0..3), MainMenuButton y 1800: **two free
  slots (1369, 1585)**; a close X `PreferencesCloseButton` (3124, 433). Page title centred at x ~2340 (y 346 / 432 in
  game). Rows: label x 1619, pitch 98 px; `opt_toggle N` (vt 0x5E1764 ToggleButtonControl, centre x 3082, half 42, with
  ENABLED / DISABLED text ending x ~3010), `opt_scroll N` (vt 0x5E55AC ScrollControl, centre x 2781, half 351 x 27, a
  value caption to its left: 0.30 / Average / 120), the resolution picker (a box x 2458..3140 with up / down arrows);
  `opt_set_defaults_btn` (1878, 1906) and `opt_cancel_btn` (2763, 1906) (MMOk text buttons vt 0x5E614C). The Controls
  page: three sub-tab buttons across the top (SHIP CONTROLS 1655..2029 x 503..586, USER INTERFACE, MULTIPLAYER) over a
  PRIMARY / SECONDARY key table. Rollover help: one small Arial line at the top right of the screen ("Activates cruise
  engines."). Semantics: no OK / Apply - values apply as they change; CANCEL reverts; DEFAULT resets the page.
- **The maneuver bar is built in code from `hud.ini [Maneuvers]`** (read 25 Oct 2026 in the disassembly, 0x4D7B50..):
  the frame = the static-control factory 0x5A0DB0 with name "ManeuverFrame" (0x5CB68C) and its mesh (0x5D81E0); then
  one icon button per record through the button factory **0x5A0C90**, named `ManeuverButton%d` (0x5D8430); the records
  are 0x148 bytes each at HUD_Maneuvers +0x380 (+0x138 the maneuver op: 2 Goto, 7 Dock, 10 Formation, 19 Free Flight;
  the lit / grey meshes), the button pointers at +0x36C + 4 i - **four slots, fixed**. The per-frame layout
  `exe::ManeuverLayout` 0x4D88F0 walks a constant table {0, 2, 1, 3}, sets each button's state from
  `IBehaviorManager::external_player_evaluate` and the current op (+0xC0), places the shown buttons at x = base -
  count / 2 x pitch + i x pitch (pitch = the float at 0x5D845C; vt[0xA8] msg 6 = set position, msg 0xC = lit, 0x33 =
  colour 0x679B94), then the tab / cruise button (0x4D8BF0). In space at 4K (bar moved top-left by the subtitles):
  `ManeuverButton0..3` centres x 189 + 224 i, y 85, half 78 at depth 0.5; `ManeuverCruiseButton` (189, 248) half 39.
  A fifth button is therefore not a data change: FLvibed creates its own control with the same factory, parents it to
  `HUD_Maneuvers`, places it in its `ManeuverLayout` observer after the game's pass, and routes its click.

### FLvibed's native buttons
*Verified in game 25 Oct 2026, HDE 0.7.1; code `core\host\uibtn.cpp`.*
- **The icon button factory 0x5A0C90** (`exe::CreateIconButton`, `ret 3Ch`, `this` = the parent control; the argument
  list from the game's call sites 0x4D7C49 (maneuver buttons), 0x4A9C62 (page buttons) and FLUF's declaration):
  `FlControl* thiscall(parent, const char* name, const char* mesh, const char* mesh2, const char* clickSound, const
  char* action, const Vector* pos, const char* hardpoint, const Vector* mouseHalf, bool noMeshRender, bool actionButton,
  bool noColourChange, bool noZEnable, u32 tipIds, u32 tip2, u32 command)`. It is `CreateControl(name, "ButtonControl",
  parent)` (0x59DB20: the class registry [0x67DCEC], the name copied into +0x18, at most 31 chars) plus the button's
  Init 0x55AC30 with arguments 3..16: the mesh name is copied into +0xD0 and looked up in the mesh table [0x679A48]
  (0x24-byte entries, name at +4; loaded through vt[0x98] when missing), `clickSound` becomes the std::string at +0x360
  (its buffer pointer at +0x364) and the sound id at +0x374 (-1 = none; "ui_select_item" for the HUD and page buttons),
  `action` is parsed by 0x55A490 into the command +0x34C / hint +0xCC, `pos` -> +0xA8, `mouseHalf` -> +0xB4 (the hit
  half extents: the maneuver buttons 0.014 x 0.014 at depth 0.5 = 78 px at 2160p; the page buttons 0.13 x 0.013),
  `tipIds` -> +0xCC, `tip2` -> +0x32C, `command` -> +0x34C (the maneuver buttons: their maneuver's command; the cruise
  button 0x45), the bools into +0x330 / +0x331 bits (actionButton = +0x331 bit 0; the maneuver buttons pass 1, the page
  buttons 0). A null mesh is fine (no mesh at all: the control is hit-testable and invisible). The maneuver records are
  0x148 bytes: the mesh name string at +0x28, the grey mesh at +0xAC, the tip ids at +0x12C, the command at +0x134,
  the op at +0x138. The mesh name is relative to DATA, and the loader resolves `..`: **a mesh outside DATA loads**
  (`..\EXE\FLvibed\autopilot.3db`, verified with a copy of `mnvr_goto.3db` and with FLvibed's own file).
- **HUD_Maneuvers** is a HUD part object whose window (the FlControl named "HUD_Maneuvers", class vtable 0x5D8344 =
  `exe::VtManeuvers`) sits at part + 0x38; `ManeuverLayout` 0x4D88F0 takes the part, the window's own methods take the
  window: vt[9] = the builder 0x4D7B50 (InitElements), vt[0xA8] = `exe::ManeuversMessage` 0x4D8DA0. Window-relative:
  the four buttons +0x334 + 4 i, the records vector +0x348 / +0x34C, the frame-size cache +0x37C, the frame +0x380,
  the tab +0x384, the cruise button +0x38C (part-relative = + 0x38: +0x36C, +0x380, +0x3B4, +0x3B8, +0x3BC, +0x3C4).
  The message handler acts on 0x26 only: it finds the button among the four (+0x334) and runs its record's maneuver
  (0x4D9470); an id it does not know does nothing - so a fifth button's own action message is harmless, and FLvibed's
  detour on the handler takes 0x26 / 0x27 for its control first (the icon button sends 0x27 when its hover bit 0x80 is
  set, else runs vt[0xB4] -> 0x26: "Room buttons ignored" above).
- **The frame** (`ManeuverFrame`, a static image) is sized by `exe::ManeuverFrameSize` 0x4D95B0 `thiscall(part, int
  shown)` (-1 = count the applicable records itself), called by the layout every frame: it switches the mesh to
  `Interface\HUD\HUD_maneuverbox<n>.cmp` (n = 2..9, the table at 0x612654, 9 for more) when the count differs from the
  cache (+0x37C), through msg 4 (set mesh by name) and re-reads the mesh box into +0x3D0. The layout's x pattern for n
  shown buttons: `base(n) - n/2 x pitch + i x pitch` with base = the (HudShift-relocated) float of `ManeuverBarXRef`
  (0.02) for even n, 0.0 for odd, pitch = `exe::ManeuverPitch` 0.04 (224 px at 2160p: buttons and frame both at depth
  0.5); adding a button on the right therefore shifts a centred group left by half a pitch, so FLvibed instead keeps
  the game's four where they are, asks the sizer for n + 1 (a detour adds one when its button is shown) and moves the
  frame right by half a pitch (its position through msg 6; idempotent over HudShift's / the subtitles' rewrites).
  The tab (`ManeuverTab`, 0x4D8BF0) follows the current maneuver's button (its position read with msg 7, x doubled for
  depth 1) and the cruise button hangs under the tab (x - 0.032).
- **The maneuver bar read while it is hidden** (`core\game\maneuverbar.cpp`; held world SaveC702, 11 Dec 2026: the lit
  and the possible buttons equal the game's own bar's): the layout 0x4D88F0 stops with the bar, so its question is asked
  directly - the records (+0x380 / +0x384, 0x148 each: ids +0x12C, command +0x134, op +0x138; ops -1 and 0x12 never
  offered), the running op from the behaviour manager, and `IBehaviorManager::external_player_evaluate(op)` (2 = refused:
  a mission's lock, a maneuver switched off), as the bar greys a button and 0x4D9470 turns a press away. A press is the
  record's command fired as its key (the game answers itself). Hidden and shown again by its root's state byte (above), the
  bar comes back wherever its x constants put it at the HUD's build: the subtitles' top panel moves it to the top left, not with HUD 2
  (`space_position 2`; seen 12 Dec 2026 in a held world: `hud2 tree maneuvers`, the buttons at x -0.309 .. -0.189).
- **The control state byte +0x6C:** bit 1 (0x02) is what the UI pass tests - 0x59E300 draws every root with bit 1 set
  through its vt[0x34], and a window's draw skips children without it; bit 0 alone is the "listed / hit" bit (a text with
  bit 0 cleared and bit 1 set still draws: the Options page's labels stayed on screen until both were cleared). The
  game's own hide (`and 0xFC`) clears both; show = `or 3`. Bit 3 (0x08) = enabled (hit-testable).
- **NN_Preferences page switch:** vt[9] = `exe::PrefsInitElements` 0x4A9790 builds the screen; the page buttons sit at
  +0x34C keymapButton (page 0, CONTROLS), +0x350 interfaceButton (page 1, GENERAL), +0x354 VideoButton (2),
  +0x358 AudioButton (3), +0x35C CreditsButton (4, main menu only), +0x360 MainMenuButton, +0x348 PreferencesCloseButton
  (in game only); +0x32D = 1 in game (0 in the main menu); the title text ("Screen Title") +0x344; the captions are
  TextControls (`InterfaceText` +0x368, `keymapText`, `VideoText`, `AudioText`, `CreditsText`, `mainMenuText`); the
  current page +0x7F4, the page being switched to +0x7F8. The page buttons are made with mesh
  `Interface\NeuroNet\Inventory\FRONT_button.cmp`, x -0.30 (in game) / -0.33 (main menu), the first at y 0.205 / 0.21,
  pitch 0.077 / 0.085, mouse half 0.13 x 0.013, then 0x55BFC0(1) sets +0x335 = 1 (that is all it does). **+0x331 bit 1
  (0x02) set = the button takes the mouse:** its mouse handler 0x55B950 starts `test [ebx+331h],2 / je` (skips
  everything); the factory sets it (0x0E), the current page's button has it clear (the selected look, not clickable).
  Hover works without it (0x2C enter, 0x25 each hovered frame, 0x2D leave to the owner's vt[0xA8]); the click does not
  (verified 26 Oct 2026: FLvibed had it backwards and its FLVIBED page button took no mouse click on any install). The handler vt[0xA8] =
  `exe::PrefsMessage` 0x4AC0A0 (`u32 thiscall(msg, FlControl* id, int)`): in the normal state msg 0x26 compares `id`
  with the page buttons (0x4AD2A1..), sets +0x7F8, hides the old page through the per-page function (0x4AEAB0 /
  0x4AEBB0 / 0x4AECA0 / 0x4AED70; credits inline) and shows the new one through 0x4AEE30 (sounds 2 and 5, the per-page
  show 0x4AE4B0.. which also sets +0x7F4 and the title via 0x4347E0(ids) + msg 0x1D); msg 0x25 / 0x46 = hover enter /
  leave for the rollover help (0x4B2130), 0x29 / 0x3E the sliders and toggles, 0x4F the gamma. `exe::PrefsShowPage`
  0x4ABDF0 `thiscall(bool hide)` is the game's own hide (1) / show (0) of the current page's interactive controls (used
  around the key-capture overlay); it leaves the labels (`opt_text N`, `opt_titleText N`, `opt_toggleText N`,
  `opt_smallText N`) and `video_mode_*` alone, and the game re-shows the page's texts each frame - FLvibed's page
  switch therefore also clears bits 0|1 of every visible child of NN_Preferences except the furniture
  (`Options_BlackPlane`, `OptionsBox`, the page buttons and their captions, the close X) and re-clears them at the
  start of every UI pass; any other 0x26 (a page button, RETURN TO GAME / MAIN MENU, the X) restores first. The page
  content controls are named `opt_toggle N` / `opt_toggleText N`, `opt_scroll N` / `opt_smallText N`, `opt_text N`,
  `opt_titleText N`, `opt_set_defaults_btn` / `_txt`, `opt_cancel_btn` / `_txt`, `video_mode_cycle` / `_box` / `_box2`
  / `_text`. The free slot: after CREDITS in the main menu (y 1682 at 2160p), after AUDIO in game.
- **NN_Preferences' questions and CONTROLS page** (read 17 Nov 2026 in Ghidra, decompile, HDE 0.7.1; the menus plan; not yet
  watched in game): PrefsMessage 0x4AC0A0 first returns 0 for every message while **+0x8A0** is set (the front end's page turn,
  set by the page show 0x4AE4B0, cleared by the frame 0x4AB6E0), then tests three questions in this order, each answered by
  **+0x4F4** (YES / OK / CLEAR) and **+0x4F8** (NO / CANCEL) only (any other click: 0): **+0x84A** leaving a page with changes
  (+0x848, any page: see the correction below; 0x4AEAB0.. -> 0x4B2540(1): text 0x778, buttons 0x4DC / 0x4DD; YES on page 0 writes the key map 0x5772D0, then the
  page asked for +0x7F8 and PerfOptions.ini; NO = CANCEL's 0x4B2700), **+0x84D** the resolution's keep / revert countdown (YES
  keeps, NO 0x4B1C00 back to +0x8B8 / +0x8BC; the frame counts +0x8C0 (double, seconds) down and runs 0x4B2700 at 0), **+0x84C**
  the key capture (0x4AFB80: opened only for a record with kind +0x24 != 0 and editable +0x28; copies the 0x2C-byte record to
  +0x850 (its command +0x870), +0x87C = secondary; text 0x5E6 on +0x4E8, the command's name on +0x4EC; CLEAR (+0x4F4, word 0x698)
  shown for the primary unless kind 3, for the secondary only with kind 2). The question box +0x4E4, texts +0x4E8 / +0x4EC / +0x4F0,
  captions +0x4FC / +0x500 (0x4ABFB0 shows it through PrefsShowPage(1)). The binder 0x4AD600 (through the window's button hook
  0x4ADA40 "OnButton") ignores the 8 keys at 0x611E28 (Shift, Ctrl, Alt, Escape, F1, mouse -1, both Windows keys); a key + mods
  that another command holds (searched in the four groups, primary then secondary: +0x880 row, +0x884 group, +0x888 its command,
  +0x87D secondary) sets +0x87E and asks text 0x5EB (YES overwrites); else it binds at once (0x578220) and sets **+0x848** (keys
  changed: CANCEL +0x7A8 lit through +0x37C / +0x388 bit 2, leaving asks +0x84A). Page 0's controls: the three group buttons
  +0x4C4 + 4 i (0x4AE260(i)), the key buttons +0x450 + 4 row (primary) / +0x484 + 4 row (secondary), 13 rows, the list +0x4B8 (its
  msg 0x3B = the top row); its DEFAULT +0x7B0 = the default key map (0x576F40), CANCEL = the key map at entry. The close (+0x348 X
  or +0x360) and the page buttons act only with no question and no page turn; the current page's button does nothing.
  **Corrected and completed by the verifier** (17 Nov 2026, Ghidra MCP decompile + `research\game\disasm\Freelancer.asm`, agreeing with
  Freelancer-Decomp `nn_preferences.h` lines 138-196): **+0x848 is the page's "changed" flag on every page, not
  the keys only** (Decomp `bDirty`): set by the binder 0x4AD600 (0x4AD7B2), the conflict's overwrite and DEFAULT on CONTROLS (0x4AC6EF,
  0x4AC806, 0x4ACC1B), and on GENERAL / PERFORMANCE / AUDIO by 0x4B1F30 (each option row of the page's table +0x508 / +0x548 / +0x528
  against its value, or the resolution +0x330 / +0x334 against +0x8B8 / +0x8BC; 0x4B20DA writes the result, CANCEL lit or not); cleared
  by YES (0x4AC27C) and CANCEL 0x4B2700. **All four hides ask the leave question**: 0x4AEAB0 / 0x4AEBB0 / 0x4AECA0 / 0x4AED70 each
  start `if (+0x848) { 0x4B2540(1); return; }`. 0x4B2540(1) sets +0x84A; when the resolution differs it also applies it (0x4B1C00) and
  sets +0x84D with text 0x779 (on failure 0x4B0920(0x536)); then text 0x778, 0x4ABFB0, YES 0x4DC / NO 0x4DD. Its YES (0x4AC205):
  page 0 writes the key map (0x575D70 / 0x575D60 -> 0x5772D0); other pages keep a new resolution (+0x8B8 / +0x8BC := current, +0x84D
  = 0, 0x4B0920(0x536)) and take the snapshot 0x4B0530; then +0x848 = 0, 0x4B2540(0), the page's hide, and the page asked for.
  **+0x849 = building** (Decomp `bCreating`): PrefsInitElements 0x4A9790 sets it 1 first (0x4A97B3) and 0 before Win3D create
  (0x4AB608); 0x4B2540 does nothing while it is set (the build calls every page's hide). **The current group +0x838** (0..2) is
  written by 0x4AE260(group) first; it then sets the scroll range (0x37: 0 .. rows - 1), shows row i's five controls while i < the
  group's rows, the scroll bar only for more than 13 rows, fills from row 0 (0x4AF900(0)) and colours the group's caption +0x4D4 + 4 i
  (0x679BA4 for the current, UiColourNormal else). The groups' records (0x2C bytes): +0x7FC / +0x80C / +0x81C (vectors at +0x800 /
  +0x810 / +0x820; names +0x82C); 0x4AE030 copies the current group's, 0x4ADE00(g) any. **The fourth group the binder searches**
  (g = 3) is the static vector at 0x6721C0..0x6721CC: its only writes are the static initialiser 0x4ADDB0 (begin = end = 0) and its
  atexit free 0x4ADDE0, so it is always empty and the fourth pass finds nothing. **A row's controls** (0x4AF900(top), row i =
  record top + i): +0x37C + 4 i the command's name (msg 0x1D with the IDS at record +0x18; Decomp `ICommand_Row%d`), +0x3B0 + 4 i
  the primary key's text (`IKey_Row%d`), +0x3E4 + 4 i the secondary's (`IKey_alt_Row%d`; empty for kind 1, both empty for a kind
  other than 1 / 2; both in UiColourSelected when the record's +0x28 is 0, not editable), +0x450 / +0x484 + 4 i the key buttons
  (+0x384 := 10). **The list +0x4B8 is a UIScroll** (`keymap_scroll`, made by 0x5A17E0 with 13 rows a page); its value +0x3C8 is the
  top row (msg 0x3B returns it, 0x38 sets it); its move reaches PrefsMessage as 0x3E with the value, which on page 0 calls
  0x4AF900(value) (0x4AC9EC).
- **TextControl** (class vtable 0x5E4F24 `exe::VtTitleText`, the factory 0x5A0E30 `exe::CreateTextControl`, `ret 2Ch`:
  `thiscall(parent, name, fontNickname, const Vector* pos, int, float, float, float, u32 ids, int, int, int)` - the page
  captions pass ("ButtonText", pos, 0, 0.258, 0.015, 1.25, ids, 1, 0, 1), the pause captions (0, 0.27, 0.015, 1.5, 0, 1,
  0, 0)): vt[0xA8] = `exe::TextCtlSetProperty` 0x58B360, msg 0x1D = raw text (`const wchar_t*`), 0x1E = a string id,
  6 = the position; the caption colour at +0x348 (the globals 0x679B94 `UiColourSelected` = the selected page's yellow,
  0x679BB0 `UiColourNormal`). So an added button can carry a caption without a string id.
- **NN_Pause** (vtable 0x5D462C): vt[9] = `exe::PauseInitElements` 0x4A6BA0 builds `Pause_BlackPlane`, `PauseFrame`
  (`Interface\NeuroNet\Options\escapewindow2.cmp`), `PauseTitle`, then n boxes `PauseButtonBox%d` (the text / MMOk
  button class 0x5E614C through the factory 0x5A0D00 `exe::CreateWireControl`, `ret 24h`: `thiscall(parent, name,
  sound, const Vector* pos, const Vector* dims, hardpoint, int, u32 hint, int, int)` with no sound, dims (0.175, 0.014,
  0) -> +0xB4, the last box flagged +0x35D bit 0) at +0x338 + 4 i and captions `PauseButtonText%d` at +0x34C + 4 i
  (+0.005 above the box), action codes +0x360 + 4 i. The layout depends on the count: 4 boxes at y 0.1284 - 0.0963 i,
  5 (docked, with Save) at 0.149 - 0.0825 i - one more box moves the first up by 0.0206 and tightens the pitch by
  0.0138, and the same step once more (0.1696 - 0.0687 i) seats six inside the frame (a sixth simply appended fell
  below it). The handler vt[0xA8] = `exe::PauseMessage` 0x4A7130: 0x26 finds the box among the five (+0x338) and runs
  its code through 0x4A7210 (an unknown box does nothing); 0x42 = set position; 0x3006 with 1 = the quit confirm's YES (USER_EXIT_GAME 0xC5), with 0 nothing. (Corrected 17 Nov 2026:
  Escape is not 0x3006 but the window's key handler +0x32C, 0x4A7070 -> 0x4A7210(1): `docs\game\README.md` "Pause menu".)
  Captions: msg 0x1E with ids 0x71D.. on the texts, msg 3 with 0x33A.. on the boxes (the rollover help).
- **The text / MMOk button class** (vtable 0x5E614C: `PauseButtonBox%d`, `opt_set_defaults_btn`, `opt_cancel_btn`):
  vt[0xA8] = `exe::TextButtonSetProperty` 0x5A4690 (id 0x2E its own, 6 = the position through ControlSetProperty).
- **Raw keys:** `exe::WinKey` 0x577850 `bool cdecl(UINT msg, WPARAM, LPARAM)` handles WM_KEYDOWN..WM_SYSKEYUP (a jump
  table on msg - 0x100): it stores the vk in 0x67C27C, the repeat flag 0x67C291 (bit 30 of lParam), the down flag
  0x67C290, the modifiers 0x67C280 from GetKeyState, then HandleKey(USER_KEY = 1 or USER_CHAR = 2, category) and, when
  not handled, the bound commands. FLvibed's detour knows its own injected keys by a mark in lParam
  (`input_rules.h` kOwnKeyMark), never by the caller: cyrillic_chat.dll hands the player's keys on from its own code. **Keyboard focus:** a window takes it with 0x577B40(&window + 0x32C) (NN_Pause at 0x4A701D); a text
  edit (class "UITextEdit", factory 0x5A1900) takes it with its handler at edit + 0x498 (0x57C750); HandleKey hands
  category-1 keys only to the handler that equals [0x67C3AC] when one holds the focus. So "a text field has the focus"
  = [0x67C3AC] - 0x498 is a live control.
- **Icon meshes** (`tools\build\mk3db.py`, verified 25 Oct 2026 with `autopilot.3db` on the bar): a HUD icon
  `.3db` is a UTF with `VMeshPart\VMeshRef` (60 bytes: headerSize 0x3C, VMeshLibId, startVertex, vertexCount,
  startIndex, indexCount, startMesh, meshCount, bbox max/min xyz, centre, radius), `VMeshWire\VWireData`, `Material
  library\<name>\{Type "DcDtOcOt", Dt_name "<x>.tga", Dt_flags 0x40}` + `Material count`, `Texture library\<x>.tga\MIP0`
  (an uncompressed 32-bit TGA). The game's icons keep their vertices in the shared `DATA\INTERFACE\interface.generic.vms`
  (`VMeshLibrary\interface.generic-102.vms\VMeshData`: 479 meshes of 4 vertices, FVF 0x102); a self-contained 3db
  embeds its own `VMeshLibrary\<lib>.vms\VMeshData` (meshType 1, surfaceType 4, meshCount, indexCount, FVF 0x112 =
  XYZ|NORMAL|TEX1 32-byte vertices, vertexCount; per mesh {materialCrc, startVertex, endVertex, refVertexCount,
  0xCC}; the u16 indices; the vertices), and the VMeshRef's library id is the CRC of that node's name. **The CRC is
  Freelancer's own CRC-32** (DACOM GetCRC32: a table that is not the standard polynomial's, over the lower-cased name,
  init and final xor 0xFFFFFFFF; FLUF's `Utf::Crc32` reproduces it; `mk3db.py crc`): crc("interface.generic-102.vms")
  = 0x1351B6D4 (the goto icon's library id), crc("HUD_MNVR_goto") = 0x1B3E1E7C (its mesh's material id); with the
  standard CRC the mesh loads but nothing draws (no material match). A quad of half size 0.0155 matches the game's
  icons (their bbox +-0.016). Only a `ui_*` material takes the state's colour (msg 0x33, 0xC):
  lit, pointed at or refused the layout swaps to `*_gray.3db` (`UI_MNVR_*`, msg 4); ours has none. **Its montage tile wins** (Ghidra, 0x559DB0):
  the first `ButtonMontage.ini` key equal to its path (any case); `size` 32: 8 a row, 64: 4; sheets `ButtonTextures.ini`
  `tex_shape`; a tile's first stored row on top (by the art; TGA loader unread). mouse.ini's `[Shape]` pieces of cursor.txm the same
  (19 Dec 2026, by the art: counted or turned otherwise talk_bribe is no $); a library picture shown whole on the boards' windows has
  its first stored row at the foot. One rule for both: `montage::Piece`, `h2_picread.h` Texture.

### HUD 2 hotspots
*Verified in game 25 Oct 2026, HDE 0.7.1, 4K and 1280x720; code `core\host\uibtn.cpp` "HUD 2's hotspots".*
- **A top-level control of our own.** The icon button factory 0x5A0C90 with `this` = 0 makes a root like the HUD's: it
  passes the parent to `CreateControl` 0x59DB20 (registry by type name at [0x67DCEC] +0xC, then the class's create with
  (parent, 0)), whose vt[0x24] (0x55A6B0 for the icon button) calls `SetParent` 0x59DD00 (null parent: +4 = 0, no child
  link) and adds the control to the flat list (0x59DBF0). Roots are updated each frame by the UI update 0x59E080 (every
  list entry with +4 == 0: vt[0x2C] when bit 0 is set, else vt[0x30]) and drawn by the UI pass when bit 1 is set.
- **The hit test 0x59DD80** takes a control only with bits 0, 1 and 3 of +0x6C set **and bit 1 on every ancestor**
  (the +4 chain); the winner is the highest vt[0x6C] priority, else the deepest (ancestor count), ties by the frame z
  +0x68. So the children of a hidden HUD root can never be hit, and a root with bit 3 clear and a zero box is never hit
  itself but lets its children be. The icon button's box test (vt[0x10] 0x5A0340 -> 0x5A1130) uses frame +0x60 + pos
  +0xA8 (+ +0xC0) and the half extents +0xB4 (all three zero = never hit); a hit sends msg 0x25 to the parent.
- **The click** (the icon button's mouse handler 0x55B950): a press (event {-1, 2}; {-1, 3} = a double click, sets
  +0x330 bit 0x80) sends 0x28 to the parent and captures; the release ({-1, 1}) re-runs the hit test with the cursor
  ray, plays the click sound (+0x374, or the std::string at +0x364), then sends **0x27** to the parent after a double
  click or runs vt[0xB4] (`exe::IconButtonActivate` 0x55A660: the command +0x34C through 0x5763B0, else **0x26** (id =
  the button, 0) to the parent's vt[0xA8]). With no parent both are dropped, so the hotspots sit in a box that owns
  them; the box's vt[0xA8] is ours through a private copy of the icon button's vtable (46 slots, 0x5E15F4..0x5E16A8,
  vt[-1] copied too; slot 0 the scalar deleting destructor, slot 42 = 0xA8 `IconButtonSetProperty` 0x55BC30, slot 45 =
  0xB4 Activate). A control under a modal window (0x59E6A0: some control's vt[8]() object has +0x2D0 set) takes clicks
  only when its parent's vt[8]() object has +0x2D0 set - the HUD's own rule, so the hotspots ignore clicks under a
  NeuroNet window as the HUD does. Click-vs-fire: while a control is hovered (0x67DCD8, 0x59DAA0) the steering (0x4C7D62)
  and the HUD's other mouse users (0x4EC6B9, 0x4ED91F) stand down and the mouse button goes to the control - the same
  for these buttons as for the game's (not verified with a physical click: a background instance reads no mouse).
- **A mesh-less icon button must have +0x338 cleared.** The Init 0x55AC30 sets +0x338 (the mesh table entry, 0x24-byte
  entries at [0x679A48]) only inside `if (mesh)` (0x55AC69 / 0x55ACEC); the ctor 0x55A560 leaves it, so a button made
  without a mesh keeps the allocation's garbage there, and its draw (0x55B3EF -> 0x559AA0 reads [+0x338]+0x20) faults
  on the first UI pass (seen: AV at 0x559ABB). 0 = no entry, which the draw handles. (The bar button always has a mesh.)
- `exe::MouseWheel` 0x616848: the wheel's accumulated position in notches (the poll adds each read's lZ / 120;
  0x41FC6A / 0x41FC9A); a frame's turn = the change since the last read (0x41F282 / 0x41F296 do the same).
- **The nav map lives under NN_MainButton** (the NeuroNet box root, `NavMap*` controls with root NN_MainButton in
  `uiitems`): USER_NAV_MAP opens it (mode space-ui) with the root shown; with the root hidden by HUD 2's switch the same
  command leaves the mode `space` and nothing visible (25 Oct 2026, instance 6).

### The menus parked: what stays alive out of sight
*Seen 19 Dec 2026 in held bench worlds at 1280x800 (the test verb `menupark`, a throwaway kept out of the tree); HD Edition 0.7.1 unless a line says 1.1.*
- **NN_Preferences parks** (main menu): its vt[0x14] is the controls' own `exe::ControlSetPosition`; moved 4 units right it
  stays there with every child, undrawn (frame), takes each press, turns pages, asks, captures a key and runs the countdown.
- **A toggle whose drawn bit (+0x6C bit 1) is clear does not count** (0x4B1F30): the changed flag +0x848 goes 0 at the next
  change (under FLVIBED none comes: it asks). So that bit goes for the draw alone; bit 3 alone keeps off the pointer.
- **Rows from the controls** (member arrays, 14 each): head +0x574, caption +0x5AC, toggle +0x5E4 (state +0x3A0: 0 = ENABLED)
  with its word +0x61C, slider +0x654 (value +0x3C8, range +0x3C0 .. +0x3C4, the end one past the last value), its number +0x6FC,
  the picker +0x564 (class 0x5E5684, not the sliders') with its words +0x570. The page's records: vectors at +0x504 / +0x524 /
  +0x544, 0x18 bytes each. A row is what is shown: record 13 of [video] (1663, 16-BIT DITHER) had no caption there.
- **Lines past the 14th never show:** HD Edition's [video] has 17 records; a blank, 1914 and 1915 (the two sound rows) have no control; set through
  the option object (vt[0], vt[1], `exe::PerfOptionsWrite`) both reach PerfOptions.ini. Its [audio] shows five rows (DIALOGUE, SOUND EFFECTS, MUSIC, TOTAL SOUND ELEMENTS, USE 3D SOUND).
- **A slider reads one lower than its value:** 0.35 shows as 34; a press that sends 34 writes 0.34. Never write back a row that was not moved.
  SOUND EFFECTS sets audio_interface, MUSIC audio_ambient, DETAIL at 40 changed 15 options (every PERFORMANCE row).
- **A page turn is 30 frames (0.5 s)** at the main menu, from the press (or the YES) until +0x8A0 clears; the rows are filled then. In game it takes 1 frame (no flip).
- **Leaving a changed page** asks "DO YOU WANT TO KEEP THESE SETTINGS?" (parked too). YES keeps and writes PerfOptions.ini; **Esc is NO**:
  back, and on to the page asked for. CANCEL takes back the open page only: what a page step's YES kept stayed.
- **The key map:** a bind is in memory only; UserKeyMap.ini changes at the leave question's YES; CANCEL on CONTROLS reads the file again.
- **A picked resolution is applied by the leave question itself**, which then shows "REVERTING IN:" and the seconds (third line); at 0 (600
  frames) it turns the page by itself; YES keeps it and writes `size`. **NO and the countdown leave the tried size** (SEEN, HD Edition; `docs\game\engine.md` "Device Reset").
  Mended with HUD 2 on (`prefs_screen.cpp` GiveSizeBack): `exe::DisplaySettings`' 0x28 bytes, kept, go to `exe::SetupScreen` after either.
- **Who made a control is told at the factory:** the four factories 0x5A0C90, 0x5A0D00, 0x5A0DB0, 0x5A0E30 open alike, so in a watch on
  `CreateControl` 0x59DB20 the factory's own caller stands 0x18 above the return address (Freelancer.exe, FLvibed.dll, a second DLL's button
  all told apart). The bars' and wire frames' factories (returns 0x5A1832, 0x5A18C2, 0x5A0D73) open differently: a mod's control made there reads as the game's.
- **The windows that park, on both games** (HD Edition and 1.1, by the controls' setter): NN_Preferences at the main menu and from the pause, NN_Pause.
  On HD Edition also NN_LoadSave and NN_Prompt. Pressed out of sight (1.1: the pause's OPTIONS only): the pause's codes 1 to 5, a save row's select, DELETE, RESUME,
  the prompt's X. NN_Confirm is made where its parent stands: under a parked window it is out of sight too, and answers.
  A window opened from a parked one opens at home: park it too. **Moved in its first frames it loses its layout** (frames): the front end's Options put
  its captions and picker back on screen, the in-game load's rows went to the top left. The drawn bit (below) does not.
- **The front-end pages do not park** (main menu 0x67B780, character select 0x67AE10): their setter 0x4B5020 only stores the position; children moved one by one
  were back within 60 frames. **Their drawn bit does it:** +0x6C bit 1 cleared on the page alone (0x0B -> 0x09) stays; the game's words and buttons leave the frame, rows and buttons still act (both games).
- **NEW GAME has no window** (HD Edition): button 0x10 keeps the main menu for the slide, then the game loads (cutscene within 172 frames).
- **Where each answer lands:** a page step, YES or NO: the page asked for. The close in game: the room, running again (HD Edition, docked). The close at the front end:
  the main menu (YES: 1.1; NO: both, options and file as before). The words: +0x4E8 the question, +0x4EC "REVERTING IN:", +0x4F0 the seconds (empty in the first frame).
  1.1 asks, counts 600 frames and turns the same way; its [video] has 19 records; 1671, 1914, 1915 and 1407 (DIFFICULTY) never show.
- **One control alone on the screen:** with the window parked, GAMMA's bar moved by its own setter 0x595F90 draws whole where it is put (frame); the hit test, the pad and a queued
  mouse press find it. The credits text (0x57B0A0) scrolls on there, clipped (frame). Both setters add the control's own offset (credits -0.113, 0.208, -1): pass z 0, read +0x60 back.
- **A control hosted alone takes real clicks** (SEEN, events queued by 0x41F850 move / 0x41F8A0 button (button, down, twice; ret 0xC): an unfocused game polls no device):
  bar and toggle by the mouse (both games) and the pad's A (HD Edition; 1.1: no effect); a second DLL's icon button by the mouse (1.1, message 26) and the pad's A (HD Edition; the mouse
  there only hovered). Not seen: the D-pad moving between hosted controls. A button made with no mesh has no size and takes none.
- **The page asked for (+0x7F8) is not set until a page button is pressed** (0x3F800000 in one fresh window): read +0x7F4.

## Screens: the menus, verified in game
*Audit 82_, 12 Nov 2026.*
The in-game load / save window `NN_LoadSave`, the pause count, the options and the load were reproduced with no window by
the test verb `menuprobe` (`core\game\menus_probe.cpp`, behind the test switch) and compared with the game's own window on
the same saves, single player, HDE 0.7.1 release build, Manhattan / free flight (runs
`research\experience\runs\menuprobe_20261112_2217\`, the independent check `menuprobe_check_20261112_2238\`; the reads:
the audit's notes 82a, 82b and 82c, its results 82, outside the repository).
**Verified in game** unless marked:
- **The save list needs no window.** `SaveList` (CharSession +0x1B8; its value is the first record's node, none of them a sentinel) holds every save the window lists, in the window's
  order (newest first, not by name): the window skips the Restart record (+0x200), shows at most 256 rows, column 1 the
  description (the IDS at +0x224 when set: the autosave's 1628 "AUTO SAVE", a mission save's; else the typed text at
  +0x218), column 2 the time = Common.dll filetime_to_wstring of +0x228 (the user's short date, a space, 24-hour HH:mm,
  no seconds, no UTC conversion: the server stores local time). **+0x234 is the money and +0x270 the rank** (34_ had them
  the other way round; checked against the files' [Player] lines), +0x260 the system, +0x230 the ship. 235 rows EQUAL
  line by line in both the load and the save mode.
- **Save, overwrite, delete with no window = the window's.** A new save is `IServer::SaveGame` (vt+0xE8, thiscall:
  `&CHARACTER_ID` all zero, the description, OwnClientId), then `CharListFetch`: the server names the file `Save%04x` of
  `rand()` (random, retried while the name exists) and the next fetch lists it at once (no restart needed for a file
  the game itself saved). An empty description becomes "save" (IDS 1629) + one more than the highest "save<N>" row
  (the window's numbering continued the probe's), cut at 30 characters. An overwrite is the same call with the row's own
  CHARACTER_ID and its own description (the window first asks NN_Confirm IDS 1798): same file, newer tstamp, no new file.
  A delete is `CharDestroy` (IServer DestroyCharacter) then the fetch. The window's row click is its own
  `vt[0x5C](0xF001, 0, row)` (p3 = the row, p2 unused; 0x487CB0 fills the panel and, in save mode, the edit field with the
  row's description). In SP the list fetch's wait returns at once (the server answers inside the call; read, 82a 5).
- **The gates.** The window is reached only through the pause menu (0x4A7210 codes 2 / 3), so its gates are the pause
  menu's: it opens only with PauseCount 0, UiBusy and WorldLoading clear (0x4A75C0); it offers Save only in single player,
  docked (`DockedBaseId` 0x66873C non-zero) and with no scene running (`ScriptsIdle` 0x4568A0); the window greys SAVE and
  DELETE on the autosave row. Seen: docked codes 1-5; in space 1,3,4,5; during the launch animation Save offered; during
  the docking cutscene not; with the game's Options open (UiBusy, a count) the pause menu does not open. The probe's
  refusals agreed in every state. **At the front end `DockedBaseId` keeps the last base's id**, so "docked" there must
  come from the game mode, not this byte. The server's SaveGame also needs a docked player (+0x3E4 = 0: read, not run).
- **The load.** `LoadGame` 0x5B2C70(record, record +0x201) **in game** leaves exactly what the window's load leaves (the
  landing room 1 character, the Bar 7, pause count 0, cursor shown, no window left), with nothing open, with a pause count
  taken and released after the call (as the window's 0x4880F0 does with LeaveModal) and from space. With a count still
  held the next room change waits until it is released, then the rooms fill normally. **From the front end (main menu)
  the same call brings every room up without characters** (pause count 0 before and after), and afterwards even loads
  through the window stay empty until the game restarts: the front end loads through its character select (0x56C360 ->
  0x5743A0 -> CharacterSelect), never LoadGame. This is the failure recorded on 17 Oct 2026 (12e55943).
- **The pause count.** A window's count = EnterModal 0x4A7670 (+1, cursor shown, returns the cursor's old state) /
  LeaveModal 0x4A7690(that state) (-1, no clamp): the same PauseCount, GamePaused and cursor as the pause menu open (1, 1, 1).
- **The options.** `OptionList` 0x67ED00 (+4 the head; option {vt, +4 name, +8 ids, +0x10 pending, +0x14 value}) holds the
  36 values of `SAVE\PerfOptions.ini` (EQUAL line by line). Setting one as the screen does (pending := v; vt[0](v); value
  := pending and vt[1](v) when it changed) and `PerfOptionsWrite` 0x5B3EC0("PerfOptions.ini") wrote a file byte-identical
  to the Options screen's own (toggle, close, YES on its keep / revert question); only that line changed. No restart rule
  was found in the code (read: every option applies at once; resolution with its 10 s revert countdown).
- **Not run / open:** multiplayer (no Save / Load there: read); the front end's own Load window (character select:
  delete and load stay the game's); Alt+F8 USER_SAVE_GAME (no handler found: read); the identity of the scene holder's
  flags; after a direct load from space one Bar frame still showed a space comm subtitle (the window's load from space
  did not, but nothing was being said then: unexplained); one unexplained game exit in free flight after read-only
  commands (run 1).

## Screens: the server interface and the shared stores
*12 Nov 2026.*
Read in the disassembly (Ghidra, HDE 0.7.1; the exports of Server.dll), **not yet run in game**; signed in `core\flexe.h`
"screens: shared / dealers / menus" (`sigtool check --scan`: found at v1.1 in HDE 0.7.1, the HDE repository's exe, the
decrypted vanilla 1.1 and Discovery's hotfix exe), the slots in `core\game\iserver.h`. Nothing calls them yet (the page
framework and the families' probes will; sources: the audit's notes 31 to 35 with their independent checks, outside the repository).
- **The server interface.** `ServerIface` [0x67ECD0] and `ChatServerIface` [0x67ECD4] are set by 0x5A8080, which loads
  Server.dll in single player and RemoteServer.dll in multiplayer (0x5A8129 / 0x5A8133); other writers clear or replace
  them (0x5A8260, 0x5A8770, 0x5A8840), so a caller tests for null. Every request is `(*ServerIface)->vt[slot](...,
  OwnClientId)`. `OwnClientId` [0x673344] is a dword (written by 0x5A881F, 0x5A8914, 0x5A82AF; 0x5A80DE zeroes it
  when the server goes); most sites read 32 bits, the chat and trade
  sites its low 16 (0x45F77B, 0x45E36F, 0x462C1F). Chat is `ChatServerIface->vt[0]` SubmitChat(CHAT_ID from, size,
  rdl, CHAT_ID to, -1) (0x45F77B-0x45F7AB).
- **Seen in multiplayer** (17 Nov 2026, HDE 0.7.1, local server, tools\test\mptest\flmptest.dll's wire tap, runs
  `research\experience\runs\mp_pages\20261117_19*`..`2035*`): 0x5A8080 fills the pointers at every connect AND at every return to the
  main menu (then from rpclocal.dll, the in-process server); 0x5B6F40 = LoadLibrary + GetServerInterface / GetChatServerInterface,
  0x5B6FD0 FreeLibrary: RemoteServer.dll came back at a new base on the second connect of one process. Its IChatServer object is the
  IServer object + 4 (one class; the chat vtable sits 8 bytes before the IServer one: SubmitChat, then a zero dword), its
  IServer vtable 98 code slots (the whole table: next entry); SubmitChat calls the IServer's +0x170 inside the DLL. What each step sends (slot / argument bytes, no
  other call): CONNECT +0x24/4 (a path), +0x3C/8 Connect ("tcpip, <host>:2302"), +0x48/8 Login, +0x4C/8 CharacterInfoReq; CREATE
  +0x58/8, then +0x4C/8; LOAD +0x50/8 CharacterSelect, +0x124/12, +0x8C/8, +0x9C/12, +0x11C/12 SetVisitedState, +0x94/8, +0xA0/12;
  the chat line's Enter: chat +0x0/20 (the message: RDL 06000000 02000000 01d80200 0000 0800 0000 then "abc" UTF-16 + 0); the game
  menu's SELECT NEW CHARACTER: +0xA0/12, +0x98/8, +0x9C/12, +0x90/8, +0x4C/8 twice; DELETE (confirmed) +0x5C/8 DestroyCharacter;
  leaving the server list for the main menu +0x40/8 Disconnect, +0x28/0. Every frame: +0x2C/0 and +0x30/4 (dt). The account screen,
  the server list, character select, the new character screen, the chat line's typing and the NeuroNet's CHAT / GROUP tabs send
  nothing.
- **The IServer table's length, and the slots above by name** (17 Nov 2026, read from the files: HDE 0.7.1's RemoteServer.dll and
  Server.dll, sha256 of RemoteServer.dll ffc0f102..., its export table and relocations). **IServer has 93 slots, +0x000 FireWeapon ..
  +0x170 PushToServer**: Server.dll's exported `??_7IServerImpl@@6BIServer@@@` ends there (the next dword is IChatServer's RTTI
  locator), and RemoteServer.dll's exported `??_7IServerImpl@@6BIServer@@@` (RVA 0x3B4A0) holds the same 93 exports in the same order.
  (The "188 slots" written for Server.dll below and in `core\game\iserver.h` is not the table's length: 93.) The object a multiplayer
  client holds is not that class: it is a static object in RemoteServer.dll's .data (RVA 0x43A08 at the measured base) of an unexported
  class derived from IServerImpl, whose table sits at **RVA 0x3B8D8** (its IChatServer table at RVA 0x3B8D0: SubmitChat, then a zero
  dword, no RTTI in this DLL), written by its constructors at RVA 0x9847 / 0x9916. It overrides +0x24..+0x40 (Startup .. DisConnect)
  and +0x170, and adds **5 slots of its own (+0x174..+0x184)**: **98 slots**, the table ends where a UTF-16 string begins
  ("x-directplay:/hostname=%S;port=%d", RVA 0x3BA60). So the wire tap's 98 is the whole table (its stop at the first non-code dword
  ended at the string); Freelancer.exe calls IServer through [0x67ECD0] up to +0x16C (Dock) at most (every `call/jmp [reg+n]` after a
  load of 0x67ECD0 in the disassembly). Slots by RemoteServer.dll's exports (the argument bytes the tap measured agree with each
  mangled signature): +0x24 Startup(const SStartupInfo&) /4, +0x28 Shutdown() /0, +0x2C Update() /0, +0x30 ElapseTime(float) /4,
  +0x8C BaseEnter(base, client) /8, +0x90 BaseExit(base, client) /8, +0x94 LocationEnter(location, client) /8, +0x98
  LocationExit(location, client) /8, +0x9C BaseInfoRequest(u32, u32, bool) /12, +0xA0 LocationInfoRequest(u32, u32, bool) /12,
  +0x11C SetVisitedState(client, u8*, int) /12, +0x124 RequestPlayerStats(client, u8*, int) /12.
- **The slots** were read from Server.dll's files, HDE 0.7.1 and vanilla 1.1 alike: the exported vtable
  `??_7IServerImpl@@6BIServer@@@` (93 slots; "188" before 17 Nov 2026 was a miscount) holds each method's export; `tests\unit\iserver_test.cpp` checks all 27 of
  `iserver.h` against the test install's Server.dll on every unit-test run. Connect and ReqCargo share one body (slots
  0x3C and 0x74), placed by FLHook's SDK order. CreateNewCharacter is (info, client), StopTradeRequest takes one argument
  (the requester). A direct slot call skips the game's gates: trade's one-pending byte [0x674B00] (0x4E2CC5), save's
  single-player and docked tests, a PopUpDialog the server did not open (`34_`, `35_` checks).
- **The knowledge reveal.** `RevealText` 0x459950 cdecl(FmtStr*): when the knowledge map [0x66D334] exists, each value
  of the text (base 0x42, faction 0x46, system 0x53, zone 0x5A, string id 0x73; nested 0x21 recursed) goes to 0x459210,
  which reads the visit byte (`VisitLookup`), ORs the value's `KnowledgeMap.ini` flags and stores it with `VisitStore`
  (send = 1). The base value goes to Universe::get_base **with no null check** (the zone has one): never pass resolved log
  entries. Each reveal may send a SetVisitedState a server sees. `VisitStore` 0x4C4E00 cdecl(id, u8 flags, bool send)
  **stores** the byte (no OR) unless the stored byte already holds every flag, then sends SetVisitedState(client, {1, id,
  flags}, 9). (`31_` check 6: held; the INFO page never reveals, above.)
- **The base's records.** `BaseRecord` 0x43A8D0 and `MarketOf` 0x43A510 are thiscall on `RoomInfoOwner` (0x668708) with a
  base id, ret 4: the record P (`BaseRecord`; the job board's offers mirror at +0x10 -> +4 -> +4), P + 0x18 (0x43A630, the
  news) and P + 0x30 (`MarketOf`, the market; a good's MarketGoodInfo through 0x437D90(market, good), stock +0x1C). An
  unknown id logs "Could not find base id" and reads address 4: a crash. Call them only with the docked base. (`31_`
  check 4 held; `32_`'s "the map node" was wrong: 0x43A510 returns the market inside the record. MarketGoodInfo's +4,
  +0x14 and +0x18 were `32_`'s: verified in game since, "Screens: the dealers" below.)
- **The dealers' sends** (no window, no change to the client's cash): `SendGoodBuy` 0x438220 and `SendGoodSell` 0x438270
  stdcall(base, good, count) ret 0xC (GFGoodBuy {base, 0, good, count}, GFGoodSell {base, good, count});
  `SendAddCargo` 0x4C4230 cdecl(arch, count, health) = ReqAddItem(arch, the cargo bay, count, health, unmounted) and
  leaves the client's list to the server's answer; `SendRemoveItem` 0x4C4260 cdecl bool(u16 id, count) sends ReqRemoveItem
  and removes the item from the client's list (0x672960) at once (then [0x673384] + 1 and 0x446BE0 / 0x447850, unread); `SendCashAdd` 0x4C4D30 / `SendCashSub` 0x4C4D50
  cdecl(amount) = ReqChangeCash(+ / -amount). The window's own buy is 0x47EAB0, its sale 0x47EEA0. (Run in game since
  for a commodity and a battery bought and a commodity and a shield sold: "Screens: the dealers" below.)
- **The save list.** `CharSession` 0x67E7B8 is a static object (`mov ecx, 0x67E7B8`, never a pointer read), `this` of
  `CharListFetch` 0x5AA680 (clears the list +0x1B8, CharacterInfoReq(client, 0), blocks in 0x5A89B0 for the answer; 0
  when ServerIface is null) and `CharDestroy` 0x5AA8F0(&CHARACTER_ID) ret 4 (DestroyCharacter, then the same wait).
  Who constructs the object and whether it is live in space: not read.
- **The pause count.** `PauseCount` 0x667D54 (int), written only by 0x42D6F0(bool on) (read by 0x42D730 and GamePaused
  0x42D74A): the first +1 pauses single player
  (0x428550), the last -1 resumes (0x428580); a window's close (0x4A7690) passes 0.
- **Left unsigned:** 0x43A630 (the news record; no probe needs it yet). (0x47F040 and MarketGoodInfo's fields: the next
  section, verified in game.)
