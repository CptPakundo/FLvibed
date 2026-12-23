# Multiplayer: the client, the server and FLHook

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Multiplayer*: server.dll in a multiplayer client · The client's objects · The player's cash · Dialogs · Modal dialog loops · The multiplayer front end's two first screens, their fields · The multiplayer character select, its fields · The multiplayer character create, its fields · The chat log's store and its writers, the CHAT and GROUP... · The chat line's recipient, the CHAT window's rows · Players and the group · The server list's REFRESH gate, SET FILTER's dialog, the... · The multiplayer front end · Table controls · Chat senders · Registry · Comms · One client interface for both modes · The client's own player data · The LAN list and IPv6 · The trade window

## Multiplayer
*Verified in game 28 Oct 2026, HDE 0.7.1 client + FLServer + HDE's FLHook on one machine; the whole picture `docs\design\multiplayer.md`.*
- **server.dll in a multiplayer client:** RemoteClient.dll imports Server.dll (Freelancer.exe does not; import tables of
  the vanilla 1.1 files), so it is always loaded there - with no world: `pub::SpaceObj::GetLocation` returns code != 0
  and **zeroed** outputs (not NaN), GetRep / GetAttitude / GetShieldHealth / GetTradelaneNextAndPrev /
  Player::InspectCash / GetJumpTarget fail; `pub::System::InZones` works (static data). Mode: Common.dll `SinglePlayer()`.
- **The client's objects** (both modes): `CObject::Find(const u32&, Class)` (AddRefs: `Release`), the non-virtual
  `EngineObject::get_position / get_orientation`, `CEqObj::attitude_towards(const CEqObj*)` (an NPC towards the player:
  0.65 friendly traffic, -0.65 / -0.30 pirates near Manhattan), `CEqObj::get_vibe` (rep id; `RepName` then gives "Ens.
  Barry Washington"), `Reputation::Vibe::GetAffiliation(rep, group, false)`, `Reputation::get_short_name(group)`,
  `CSolar::get_dest_system`, `CSolar::get_next / get_prev_trade_ring`, the ship's CEShield (equipment manager +0xE4,
  FindFirst(1 << 8): an NPC's 600/600). All exported by HDE's and the vanilla 1.1 Common.dll.
- **The player's cash:** Freelancer.exe int at 0x673364 (`exe::PlayerCash`): getter 0x4C4CE0, setter 0x4C4CF0 (arg 2 =
  set without the "cash up" sound 0x26) - the only .data int that held a new MP character's 2000.
- **Dialogs (6 Nov 2026, decompiled, not verified in game unless marked):** no dialog keeps a question or string id: a text control's ids go through 0x58A5F0 and only the text stays. `NN_Confirm` 0x5D22E4: `Confirm_deleteBox`, `Confirm_delTxt`, `Confirm_delBtnYes` / `No`, `Confirm_delBtnYesText` / `NoText`; the caller passes a raw string: 1883 "QUIT TO MAIN MENU" (pause code 5), 1884 "ARE YOU SURE YOU WANT TO DELETE %s?", 1899 multiplayer's "Do you want to leave this server and choose another?". `NN_Exit` 0x5D035C: `ExitFrame`, `ExitTextFrame`, `ExitText` 1830 "EXIT GAME?", `ExitButtonBox0 / 1`, `ExitButtonText0 / 1` (names seen in game); Alt-F4 (WM_SYSCOMMAND SC_CLOSE, 0x5B274D) and the menu's EXIT call 0x471F30(0) alike, so only the screen behind tells them apart. `NN_Error` 0x5D0634: `Frame`, `Text`, `ErrorOkayButton`, `ErrorOkayText`, `ErrorDialogTitle`. `NN_Prompt` 0x5D07BC: one class for 0x472AB0, 0x473F70, 0x474260: `PromptFrame`, `PromptText` (rich text, string not located), `PromptEdit`, `PromptNo`, `PromptOk` / `PromptYes`, `PromptExit`; +0x33C its mode. `NN_NetworkOperation` / `BlockingDialog` 0x5D0554 (0x472230): `ExitFrame`, `ExitText` 1846. Abort mission is no dialog: `NavMapAbortMissionButton`, `NavMapAbortYes / NoButton`, `NavMapAbortMissionText` are the map's, its rich text at +0x8F4. No ship purchase confirm was found.
- **Keys on NN_Exit and NN_Confirm (verified in game 14 Nov 2026, instance 12, HDE 0.7.1, real WM_KEYDOWN / UP posted to the game window, HUD 2's skin on but
  the keys not taken by FLvibed):** the game does nothing with the arrow keys on either (the dialog stays, no button acts, the cursor does not move). Escape
  closes NN_Exit (as NO). Escape on the quit question NN_Confirm over the pause menu closes the question AND the pause menu: back to flight (mode space),
  not to the pause menu as its NO button does. Enter was not measured on the game's own handling: HUD 2 takes it, the arrows and Escape
  while it draws the box (`modules\hud\src\h2_ask.cpp` Key). A virtual mouse click on a button does nothing in a background game (no hover there: the harness limit).
- **Modal dialog loops:** 0x4740F0 (the MULTIPLAYER button's "Which type of multiplayer game?" prompt: `PromptYes` =
  LAN, `PromptNo` = INTERNET, `PromptExit`) and its siblings 0x473A00..0x474600 loop on Sleep(10), 0x5B2360 (the frame timer
  0x42D770 + the up-time 0x67ECD8; not the message pump, which is 0x5B0B60 - corrected 30 Oct 2026), the UI update 0x59E080 and a render that calls UiRender (0x473DC4) and CursorUpdate (0x473F35) - never the
  frame update 0x5B2890. A click that opens one does not return until it closes. The prompt's loop leaves the game's
  keyboard focus (`exe::KeyFocus`) where it was, so a modal test by keyboard focus misses it (`docs\game\ui.md`,
  30 Oct 2026). **Its words** (seen 19 Dec 2026, held world, HD Edition): `PromptText`, `PromptYesText` and `PromptNoText` are rich text controls
  (vt 0x5E476C), not text controls; Common.dll's BinaryRDLWriter on +0x488 reads them: the question, "LAN", "INTERNET". The window parks by the controls' setter while its loop runs, and its X
  then returns to the main menu.
- **The four multiplayer pages out of sight** (seen 19 Dec 2026, HD Edition, held bench world): with the bytes [0x615B18] (LAN search) and [0x615B10]
  (internet list) set to 0 first, the dword [0x67B800] := 5 / 6 / 9 / 0xE at the main menu opens server list / account / character select / create. The
  server page still opens UDP sockets about 60 frames on: its one directly listed server is 127.0.0.1 (+0x150 of 0x67E7B8; seen 20 Dec; packets not watched). The root's drawn bit (+0x6C bit 1) cleared stays cleared, the page is gone from the frame, and a row's select (server list) and the way back
  (the other three) still act. Their setter is the front end's 0x4B5020, which does not park (character select: no change tried to the end).
- **Their words:** front rich text (vt 0x5E58D4) keeps its text list at +0x488 as vt 0x5E476C does: read `ServerDetails`, `ListServerStatus`, `Title`, `SubTitle`,
  `Explain` (account; its edit shows the player's account ID: never log it), `MOTD` (empty without a server). CONNECT on a row with a password (+0x94) opens NN_Prompt: "The server
  to which you are attempting to connect requires a password. / Please enter the proper password below (this is case sensitive):", with `PromptEdit`, `PromptOk`,
  `PromptExit`; it parks by the controls' setter and its X returns to the list.
- **Account, characters, create as our pages** (20 Dec 2026, HD Edition 0.8, held bench world; sources: Freelancer-Decomp). The account page opens by
  itself where no valid account is saved (`menu_enter_state.cpp:415-431`), also on the way BACK from the characters. `BaseCostume` (UIWinDeform) has a
  camera of its own at +0x324: middle +0x68, half size +0x70, scale +0x78, box in px +0xAC, set at the layout only, so moving the control moves the
  body without its picture. Its draw (slot 13, 0x59BDA0) sets the depth test's kind and leaves on / off and writing as it finds them: drawn without its
  window his mouth shows through his face (seen). The create's `SelectShip` loses only its shown bit (+0x6C bit 0) on an empty name; the draw asks bit 1.
  A server's ping reads "????" before its first answer (-2) and "-" without one (-1) (`page_server_select.cpp:848-866`).
- **The server list's records** (read 19 Dec 2026 in Freelancer-Decomp `login_mgr.h:46-79, 240`, `page_server_select.cpp:790-820`; seen
  with 20 records of our own written there: the page showed, sorted and selected them; NOT seen filled by a real server): the object 0x67E7B8 holds them in a
  vector at +0x140 (first +0x144, last +0x148), 0x9C bytes each: address +0x00, ping +0x2C (-2 unknown, -1 none), name +0x44, players +0x84, most
  +0x88, version +0x8C, id +0x90, password +0x94. The page filters and sorts them anew (`GetFilteredServers` 0x5ACA40) and fills only the rows in view.
- **The multiplayer front end's two first screens, their fields** (read 17 Nov 2026 in Freelancer.exe, the multiplayer plan; checked in game:
  lane mp2 `runs\verify_mpsession\`): the **server list** (vt 0x5E2BDC, constructor 0x5723B0; its controls bound by 0x56DBF0 through the
  find-by-name +0x7C vt[0x10]) +0xB8 `Connect`, +0xBC `MainMenu`, +0xC0 `SetFilter`, +0xC4 `ServerTable`, +0xC8 `ServerScroll`, +0xCC
  `ListServerStatus`, +0xD0 `ServerDetails`, +0xD4 `Refresh`, +0xD8 `Title`, +0xDC `SubTitle`, +0xE0 `ServerInfoBox`, +0xE4
  `ServerSelectBox`, +0xE8 `Legend`, +0xEC the version text; +0x2A4 the filter, +0x2C8 the selected server's id, +0x110 leaving, +0x114
  the result (1 connect, -1 back). Its handler 0x5714D0: 0x3004 plays the click sound, then by id - 0x3003 (CONNECT) the selected row's
  server data to 0x572100 (0x5A9C30 validates; a passworded server, +0x94, asks with 0x473F70(IDS 0x60071); 0x5A8770 connects; "Failed
  to connect" 0x5AB4C0), on success leaving; 0x3E9 leaving with -1 (back); 0x3EA the filter dialog 0x5637B0 over +0x2A4; 0x3EB (REFRESH)
  only while [0x67E9F4] is 0: every row emptied, the search restarted (0x5ABC80, 0x5AC240). 0xF002 from the table (double click) = CONNECT;
  0x300D from the table = the selection changed (details shown 0x571BD0 / 0x570040); 0xF001 from the table with a column (< 8) = the
  sort (the same column twice flips +0x29C + column); 0xF003 (Escape) back. The **account screen** (vt 0x5E2EF4, constructor 0x5726C0,
  controls 0x5727F0): +0xE0 `AccountID` (the edit), +0xE4 `SelectServer`, +0xE8 `Back`, +0xEC `Explain`, +0xF0 `AccountBoxShort`; +0xC0
  leaving, +0xC4 the result. Handler 0x573010: 0x3004 id 0x3E9 back (-1); id 0x3EA and 0xF004 (Enter) take the edit's text, lowercased,
  to CPlayerAccount::SetTextKey (refused: the message IDS 0x76A, the screen stays); 0xF003 (Escape) back. Both screens' buttons are
  front text buttons (+0x498 enabled, +0x4A4 id; 0x59A3D0 sends the parent 0x3004 with the id).
- **The multiplayer character select, its fields** (read 17 Nov 2026, HDE 0.7.1 Freelancer.exe, Ghidra decompile + disassembly, audit
  the multiplayer plan; in game: the U2 STATE's run): vt **0x5E2934** (constructor 0x567020 stores it at 0x567221; +0x24 = the bind 0x5674A0, +0x5C =
  the handler 0x569670; not the single-player load screen 0x5E2A84). The bind finds by name through +0x7C vt[0x10]: +0x2B8
  `CharacterTable`, +0x2BC `CharacterScroll`, +0x2C0 `LoadCharacter`, +0x2C4 `NewCharacter`, +0x2C8 `DeleteCharacter`, +0x2CC `Back`,
  +0x2D0 `MainMenu`, +0x2D4 `CharacterBox`, +0x2D8 `MOTDBox`, +0x2DC `ServerDetailsBox`, +0x2E0 `Title`, +0x2E4 `ServerDetails`, +0x2E8
  `MOTD`; +0x399 the selected CHARACTER_ID (0x200 bytes); +0x5F0 leaving (0 at the bind), +0x5F4 the result (-1 at the bind). Read in
  game (lane mp3 `runs\verify_charsel\20261117_233804`): the buttons' ids +0x4A4 LoadCharacter 0x3003, NewCharacter 0x3001,
  DeleteCharacter 0x3002, Back 0x3E9, MainMenu 0x3EA; LOAD and DELETE hidden (+0x6C bit 0 clear) until a row is selected. It sets LOAD's and DELETE's
  +0x498 / +0x6C bit 0 only while a character is selected, NEW CHARACTER's while 0x575950() (the account's character count) < 5; the
  table's 0x300D selection redoes both. The handler's 0x3004 plays the click (PlayUiSound 0), then by id: **0x3003** LOAD, **0x3001** NEW
  CHARACTER, **0x3E9** and **0x3EA** each set +0x5F0 = 1, turn the five buttons' +0x498 off, hide the boxes and slide out, with the result
  1 / 2 / -1 / -2; **0x3002** DELETE with a row selected opens the question 0x488A80(screen, the character's text, 0) (NN_Confirm) and
  changes nothing else (no two-step byte as the single-player load screen's +0x318); the question's answer **0x3006**: 1 -> the row's
  record to CharDestroy (1: the selection cleared; else IDS 0x73B and the list fetched again, 0x73C if that fails), 0 -> the screen's own
  0x3004 with 0xF003. **The table helpers** (read 18 Nov 2026, the multiplayer plan VERIFY): 0x58D540 (thiscall, the table) = its selected row:
  `if (+0x4D8) { *out = +0x4DC; return 1 } return 0`; 0x58D0B0(row) = the row's 12-byte record `+0x4C4 + 12 row` while row < the rows
  (+0x4A8 - +0x4A4) / 4, else 0 (byte 0 / 1 the selectable flags, +8 the entry, its CHARACTER_ID at +8); 0x58D4B0(row) selects a
  selectable row and tells the parent 0x300D when it changed; 0x58D4A0 clears the selection (+0x4D8 = 0). **While the question stands**:
  0x488A80 makes no second one (0x59D9C0 finds a control named `NN_Confirm` first: a second DELETE does nothing); NN_Confirm's init
  0x4883B0 counts [0x67DCCC] up, and while that counter is not 0 the UI update 0x59E080 runs only the modal control and returns - the
  screen under it gets no update, so an unmodded client cannot press its buttons or rows meanwhile. The answer's 0x3006 1 takes the row
  selected **at the answer** (0x58D540, its result unchecked: with no selection the row index stays 1) and destroys that record's
  character: a row selected while the question stood would be deleted instead of the named one, and a LOAD / NEW CHARACTER / BACK / MAIN
  MENU pressed meanwhile (the handler's 0x3004 still acts: 0x3003 sends the load) would leave with the question still answerable. So
  FLvibed's page refuses every character-select press while an NN_Confirm whose parent is the screen stands (mpsession_rules.h kAsking).
  0xF002 from the table (a double click) = the load (0x56AD40); 0xF001 with a column < 5 = the sort; 0xF005 refills
  the list (0x568D10).
- **The multiplayer character create, its fields** (read 18 Nov 2026, HDE 0.7.1 Freelancer.exe, Ghidra decompile + disassembly, audit
  the multiplayer plan; in game: the U3 STATE's run): vt **0x5E1A4C** (constructors 0x5600C0 / 0x55FEA0 store it; +0x24 = the bind 0x560310, +0x2C =
  the update 0x561790, +0x5C = the handler 0x561630). The bind finds by name through +0x7C vt[0x10]: +0x100 `DataFrame`, +0x104
  `BaseCostume` (the 3D costume), +0x108 `Back`, +0x10C `SelectShip` (= CREATE), +0x110 `CharacterName` (the edit), +0x114
  `StartingDesc`, +0x118 `Title`, +0x11C `NameLabel`; on the edit 0x57BDB0(0x17) = its maximum +0x510 = **23 characters**, 0x57C860(" \t\r\n",
  5) its character set (whether allowed or refused not read), 0x57BDD0(1) +0x4F8. +0xB8 points at the create info (its name first:
  0x57C2C0(+0xB8, 24) copies at most 23 characters and the terminator from the edit's 12-byte entries +0x4C8 .. +0x4CC); +0xE0 leaving,
  +0xE4 the result. **The update** 0x561790 every frame: SelectShip's +0x6C bit 0 and +0x498 = the edit holds a character (its display
  list's element count), so CREATE is hidden and off on an empty name. **The handler**: 0x3004 plays the click (0x5645C0(0)), copies the
  name, then by the button's id (+0x4A4) 0x300C BACK -> result -1 and the slide out (0x561B20: +0xE0 = 1, both buttons' +0x498 off);
  0x300D CREATE -> 0x561560; 0xF003 (Escape) = BACK; 0xF004 (Enter from the edit) = 0x561560. **0x561560**: the name copied again (a name
  "higeneko" becomes U+3072 3052 306D 3053, an easter egg at 0x5E1B7C / 0x614344); an **empty name does nothing** (no message);
  else `CharCreate` 0x5AA750 (thiscall on `CharSession` 0x67E7B8, ret 4): ServerIface+0x58 CreateNewCharacter(info, own client id), the
  wait 0x5A89B0(+0x1D4, 5.0, 60.0); answered and the list +0x1B8 still empty -> +0x4C CharacterInfoReq(client, 0) and the wait again, its
  1 -> 4. 0x561560 then: 1 -> result 1, leave; 4 -> the message 0x473CB0(IDS 0x738) and stay; anything else -> result 2, leave.
  0x473CB0 makes `NN_Error` (0x59DB20, parent 0) and runs its own loop (Sleep 10, the pump 0x5B0B60, ServerIface+0x2C, the UI update)
  until it closes. **No account count here**: the five-character limit is the character select's NEW CHARACTER (0x575950() < 5) and the
  server's. **The modal count** [0x67DCCC] (`exe::UiModal`): the modal dialogs' inits count it up (NN_Confirm 0x4883B0, NN_Error's
  constructor 0x4748F0 at 0x47495B, the network wait box 0x474670 at 0x4746DB, ...), and while it is not 0 the UI update 0x59E080 runs only the modal control; FLvibed's create page
  refuses its presses meanwhile (mpsession_rules.h kModal). **In game** (lane mp4 `runs\verify_charcreate\20261118_113829`, the wire
  tap, release): ids SelectShip 0x300D, Back 0x300C; CREATE hidden and off on an empty name, shown with one character; 30 characters
  typed -> the edit holds 23 (`textmodel` max=23, next_char=full); CREATE (page and the game's own click alike) sends +0x58/8 then
  +0x4C/8; a name already on the server: the same two, then NN_Error (IDS 0x738) with [0x67DCCC] = 1, the screen stays; BACK (page and
  click alike) sends +0x4C/8 (the character select shown again asks for its list); five characters -> NEW CHARACTER hidden and off.
- **The chat log's store and its writers, the CHAT and GROUP tabs** (read 18 Nov 2026, HDE 0.7.1 Freelancer.exe and Common.dll, Ghidra
  decompiles of every reference to [0x66DA60] and every caller of 0x4683B0, the multiplayer plan rework; corrects the U4 entry of 6f7976ae,
  which had "a group event never enters the chat log": wrong, 0x463630 writes it; Freelancer-Decomp's `chat_init.*` / `nn_group_control.*`
  agree and were the lead). **The store** `exe::ChatLog` [0x66DA60] (0x44 bytes, built by ChatInit 0x4690C0 through 0x4699D0(capacity,
  0x20, 10000); freed by 0x469B30 alone, at the client's exit 0x5B2190, the pointer then 0: between two servers it stands, empty): +4 the active entries' std::list sentinel (node {+0 next, +4 prev, +8 entry}), oldest first, +8 their
  count; +0x10 / +0x14 the free pool and its count; +0x18 the **CHAT history's snapshot** (a generation, then a display list:
  0x4686E0 rebuilds it from every active entry in order, an RDLRefNode + a ParagraphNode each; the CHAT window's history control draws
  it, Freelancer-Decomp `chat_control.cpp`); +0x28 the chat feed's snapshot (0x4684E0: the newest within +0x40 = 32 lines and +0x3C =
  10 s; MsgWin [0x66DA80] draws it). An entry is a RenderDisplayList with `clock()` rounded down to the second at +0xC. Capacity: the
  pushes at 0x4691CE / 0x4691D0, **127 on HDE 0.7.1 and upstream, 32 on vanilla 1.1** (bytes `6A 20 6A 7F` / `6A 20 6A 20`, the three exes compared).
  A taken entry is the pool's first (with the pool empty the oldest active one is cleared and pooled first), stamped, appended to the
  active list's end; a writer that has nothing to say unlinks it again. 0x46B170 / 0x46B2B0 (multiplayer only, from 0x5A8080,
  0x5A8260, 0x5A8770, 0x5A8840, 0x56A360: a server connected or left) pool every active entry: the store is the session's. **The
  writers** (every line the CHAT history shows is one of these):

  | Writer | Take | What it writes |
  |---|---|---|
  | ChatFlush 0x46A150 (every received chat line) | inline 0x46A1AE-0x46A2D5 (0x46A300 recycles) | the line's RDL as sent (`BinaryRDLReader::read_buffer`); a line that does not decode is unlinked again ("Failed to decode a chat message!"). Sender [0x66DA34] (0x10004, the group channel) goes to 0x463630 instead, while NN_GroupControl [0x66DA84] exists |
  | the group handler 0x463630 (NN_GroupControl, from ChatFlush) | 0x4683B0 at 0x4636B9, before the switch 0x4636DA (types 0..0x14) | a composed group line: the player's name from the channel table [0x66DA7C] (0x46CD50) with the window's text for the event (invitation from / sent, joined, new member, left, member left, group full, player died, ...); types 0-2, 0x11, 0x13, above 0x14 or an unknown player unlink it (0x463706 -> 0x464C83); written ones are rebuilt at 0x464B5B |
  | PLAYERLIST add 0x46AA10 (IClient slot 110, 0x5A6380) | 0x4683B0 | when its flag byte is set: an RDLRefNode to [0x66D424] (style 0x3EA8 + IDS 0x60052 "New player:") + the name - the red **"New player: <name>"**, the player's own join included |
  | PLAYERLIST remove 0x46AEB0 (slot 111, 0x5A64F0) | 0x4683B0 | when flagged and the player is known: [0x66D418] (style 0x3EA8 + IDS 0x60053 "Departing player:") + the name |
  | the chat window's update 0x46C1D0 (Reputation's changed-affiliation map, the own client) | 0x46A4D0 / 0x46A770 -> 0x4683B0 | [0x66D400] (IDS 0x60050 "Lost affiliation:") / [0x66D40C] (IDS 0x6004F "New affiliation:") + the faction's name |
  | a trade request from a ship 0x4632F0 (from 0x46B500, IClient slot 107 0x5A61C0) | 0x4683B0 at 0x463422 | style 0x3EA8 + the group window's trade text (+0x378, IDS 0x6006F) + the maintainer's name; unlinked again without a known name (0x463590) |
  | the HUD's own trade request 0x4E2D69 (sets [0x674B00]) | 0x468A80 | the HUD's style list + the target owner's name; rebuilt by 0x468C00 |

  Common.dll's `BinaryRDLWriter::write_buffer` (0x0632A970) writes an entry back as records {u32 type, u32 length, payload}: 1 TRA
  {attributes, mask}, 2 TEXT, 4 JUSTIFY, 5 PARA, 6 STYLE u16; an RDLRefNode (vt+0x60) is written inline as the list it refers to, so the
  "New player:" prefix reads as its text. **FLvibed**: the chat log's model (`core\game\screens\mpchat_*`, verb `mpchatmodel`) walks the
  active list and writes each entry so - text, first STYLE, first TRA, the stamp - and fails closed (no lines, a reason) when the store,
  its counts or the walk do not read whole; FLvibed's host ring (`core\host\chatlines.cpp`) is ChatFlush's lines only (group events
  included, the system lines above not) and keeps the plugin's tag-only line out of the game's log. **In game** (FLServer + HDE's
  FLHook): a player's own line comes back as a server line, sender 0x10000, text "FLvChat: abc" (FLHook's relay; the send is
  IChatServer +0x0/20, the U0 baseline's); FLHook's login banner 'To get a list of available commands, type "/help" in chat.' follows
  the player's own red "New player:" line. Two clients (lane mp5 `runs\verify_mpchat2\20261118_142315`, release, 1280x800; A on
  instance 21, B on 5): A's CHAT history and A's model hold the same five lines in the same order - red "New player: FLvChat" (style
  0x3EA8), the banner (green, TRA 0x00FF0090), red "New player: FLvChatB" (B's arrival, no join line on B for A, already present),
  "FLvChat: abc" (white, TRA 0xFFFFFF00), red "You have received a group invitation from: FLvChatB" (group event 4, after B typed "/i
  FLvChat" in the game's chat line: the server's group invite, FLHook's `/i`); B's history shows red "Group invitation sent to:
  FLvChat" (event 3) and FLHook's green echo "/i FLvChat". The store's capacity read 127; its history generation counts each rebuild.
  **The tabs**: the box's buttons of 0x68 (CHAT) and 0x69 (GROUP) exist only in
  multiplayer (nnwin's Roots slots 5 / 6; their hint IDS +0xCC set, so `nnwin::BoxButton` finds them); a press on either (the strip's
  word, FLvibed's action, the game's own NNChatButtonRoot / NNGroupButtonRoot click) opens its window and sends **nothing** to the
  server; the open window's own tab from the strip only cancels a hold (the window stays).
- **The chat line's recipient, the CHAT window's rows** (read 18 Nov 2026, HDE 0.7.1 Freelancer.exe, Ghidra decompile + disassembly,
  the multiplayer plan; Freelancer-Decomp `chat_text_input.*`, `chat_control.*`, `chat_init.h` the lead; signatures right on HDE 0.7.1,
  hde_upstream and vanilla 1.1). **CTID** (ChatTextInputDisplay, vt 0x5CFEC4, a RichTextEditWin): +0x4DC its prefix list (0x45EAF0 writes
  a STYLE, " ", the channel's or player's name and "->": what the line shows before the text, " System->", " Console->"), +0x530 the
  channel table (Create 0x45EEE0 copies [0x66DA7C]), +0x568 the recipient (CHAT_ID). **0x46A3C0(open)** makes CTID once (by name,
  0x59DB20) and places it only then (vt+0x14 with {[0x66DA30], -0.265, -1.0}); a close only clears and hides it (0x57BFF0,
  0x57C7D0(1)), so the object and its place live on (FLvibed's park puts the place back at every close). Its key handler 0x45F700, key down with +0x6C bit 0:
  Enter 0x45F73A (text not empty -> the writer at +0x564 -> IChatServer vt[0](own, size, 0x66D4E0, +0x568, -1); cleared; closed), Escape
  0x45F7D6, **Up 0x45F7EE = 0x45E940 then 0x57D330, Down 0x45F803 = 0x45E800 then 0x57D330** (the recipient one back / on, the display
  rebuilt). console.dll re-points both entries (0x45F830 / 0x45F834) to its history, which answers only for a line starting '/' or '.'
  in multiplayer (every line in single player) and otherwise jumps to the game's cycle (`research\repos\Console\console.cpp:4176-4181,
  4211-4242`). **The channel table** [0x66DA7C] (0x469760): +0 a std::map<CHAT_ID, RenderDisplayList*> ordered by descending id; ChatInit
  adds system 0x10001 (IDS 0x6003D), group 0x10003 (0x60036) and **the console {0, 0} (0x60035)** at 0x4697F7 / 0x469849 / 0x46989B;
  PLAYERLIST add 0x46AA10 adds each player (byte 2 clear). So the console sorts last, and the game's own cycle can land on it: 0x45E800
  from system takes the first entry with byte 2 clear that is not the player - the console when no other player is on the server -
  and 0x45E940 from system outside a group walks from the end and stops on the first such entry, the console at once. FLvibed's Tab /
  Shift+Tab (`mpchat::CycleRecipient`) call the same two functions and step once more while the recipient is the console (never a
  console target in multiplayer; a second step always leaves it: 0x45E800 from the console runs past the end to group, system without
  one; 0x45E940 to the last other player or system), multiplayer only (single player's line is the console's). 0x46B400(id) = the
  table's name of an id (no null test of the table). **ChatControl** (vt 0x5CFAC4, ctor 0x464DC0, the CHAT tab's window, a top-level
  control named `ChatControl`): its lists `BroadcastList` / `PrivateList` (UIScrollTable: rows +0x4A4..+0x4A8, records +0x4C4 + 12 row,
  bytes 0 / 1 selectable, +8 the row's data whose +8 is its CHAT_ID); **a row's select (0x300D from either list) = 0x467FFF**: the
  selected row's id (system without one) becomes [0x66D3FC] (the line's remembered recipient, which an open restores) and, with the line
  open, CTID's via 0x45EAF0 + 0x57D330 (0x468038-0x468063). FLvibed's CHAT page selects through the list's own press, so this handler runs.
  **Colours**: a TRA record's attributes are 0xBBGGRRff (flags low), applied where its mask covers the colour bits; the chat's styles
  (ChatRegisterTextStyles 0x468C20) are TRA attributes too, e.g. 0x3EA8 = 0x1D1DBF01 (the red system lines); Common.dll
  `StyleCollection::get_style` (0x0632A4D0) is a find (an unknown id gives an empty static list, nothing inserted).
- **The server list's REFRESH gate, SET FILTER's dialog, the LAN search** (read 17 Nov 2026, HDE 0.7.1 Freelancer.exe, the multiplayer plan
  VERIFY). **[0x67E9F4]** (REFRESH acts only while 0, 0x5716F4 `cmp dword [0x67E9F4], ebx`): a bss dword (past .data's 0x8000 file
  bytes: 0 at load) whose ONLY reference in Freelancer.exe is that read (a scan of .text for every absolute 0x67E9C0..0x67EA20 found
  0x5716F6 alone; the address bytes occur in no other EXE \ DLL of the instance's EXE folder) - nothing in the game writes it, so
  REFRESH always acts (a dead gate; what it once guarded is not known). REFRESH (0x3EB) then: every row emptied (0x571B50) and made
  unselectable (flags bytes 0 and 1 = 0), the status text (0x56F610), and on the network object at 0x67E7B8 (CDPClient at +4):
  0x5ABC80 = `CDPClient::CancelEnums` + the host lists +0x144 / +0x164 / +0x174 emptied, then 0x5AC240 (the internet list server's
  request 0x65 through +0x234's CGunWrapper only while it is connected). **The LAN search** (0x5AC2B0, each front-end frame through
  0x5AC9D0 from 0x56F6E0): while [0x615B18] (written only to 1, by the MULTIPLAYER handler 0x566D6B, and 1 in the file) and +0x7C
  (CDPClient +0x78, its pending async handle; cleared by DPN_MSGID_ASYNC_OP_COMPLETE) is 0, `CDPClient::EnumerateHosts` (DALib.dll):
  `IDirectPlay8Client::EnumHosts` with a TCP/IP host address carrying no host and no port and an endless count (Freelancer-Decomp
  `src\DALib\CDPClient.cpp` EnumerateHosts, CancelEnums; `src\include\dalib_net.h` the layout) - so one endless enumeration runs, and a
  new one starts only after the old one completed (REFRESH's CancelEnums is the game's way to restart it). A host row not answered for
  5 s is marked (+0x2C = -1), after 30 s removed. FLServer hosts with `dwFlags` 1 (client / server, no DPNSESSION_NODPNSVR:
  Freelancer-Decomp `src\DALib\CDPServer.cpp` BeginHosting), so it registers with Windows' DPNSVR (dpnsvr.exe), which answers the
  well-known port 6073 that a port-less enumeration goes to and forwards each query to the registered hosts (Microsoft, MC-DPLHP
  "Initialization", "EnumResponse"; DirectX 9 SDK "Using the DirectPlay DPNSVR Application": a host tells DPNSVR its port when it starts
  hosting; DPNSVR exits 30 s after no application uses it - documentation.help/DirectPlay/usingdpnsvrapplication.htm, read through a
  search engine's copy: the page refused a direct fetch). Not read (no source): how DPNSVR treats a host that was killed (it never
  unregistered). **SET FILTER** (0x3EA): 0x5637B0 creates `ServerFilterDialog` (RTTI 0x614910; 0x59DB20 by name) and runs its own modal
  loop (0x59D9C0 / the window pump 0x5B0B60 / 0x59E080) until it closes; a pump that reports the window quit makes the server list
  `exit(0)` the game. Its controls (0x5631C0): `Filter_BG` (MULTI_attentionreq'd.cmp), `FilterTitle` (RichTextWin, MiscTextInfo2 121
  "SELECT FILTER OPTIONS"), `FilterCancel` (an icon button, X.3db, the value 0x409 where the other buttons carry their id), `FilterOk`
  (a text button, resources 3035, 0x411) and five rows from the table 0x614828 (0x20 each, filled by 0x562750; per row 0x562A60:
  `FilterCheck<n>` a check box check.3db, `FilterLabel<n>` RichTextWin, and on row 0 only `FilterData<n>` a RichTextEditWin): 0 "HIDE
  SERVERS WITH PING TIMES ABOVE:" + the number field (0x60078, 0x1B58), 1 "HIDE SERVERS I'VE NEVER USED" (0x60074, 0x1B59), 2 "HIDE
  SERVERS WITH INCOMPATIBLE BUILDS" (0x60073, 0x1B5A), 3 "HIDE LOCKED SERVERS" (0x60077, 0x1B5C), 4 "HIDE INTERNET SERVERS" (0x60075,
  0x1B5D) - the texts are MiscTextInfo2.dll's HTML 115..121 (DLL 6 of freelancer.ini [Resources]: Freelancer-Decomp
  `src\Resources\MiscTextInfo2`); 118 "HIDE SERVERS THAT DISALLOW NEW ACCOUNTS" exists but no row uses it (0x1B5B skipped too). The
  0x1B58.. values are read as the rows' ids from their place in the argument list, not seen in game. Not opened in game.
- **The multiplayer front end:** account screen `AccountID` / `SelectServer` / `Back` (only while no account key
  exists); server list `ServerTable` (+ `MainMenu`, `SetFilter`, `Refresh`, `Connect` once a row is selected); character
  list `CharacterTable`, `NewCharacter`, `LoadCharacter`, `DeleteCharacter`, `Back`, `MainMenu`, texts `MOTD`,
  `ServerDetails`; new character `CharacterName` (the edit has the focus: typed characters land), `SelectShip` = CREATE,
  `Back`; refusal `NN_Error` + `ErrorOkayButton` ("I'm sorry, but that account is already in use on this server" after a
  killed client); death `RespawnButtonButton`, `NewPlayerButtonButton`, `NewServerButtonButton`, `MainMenuButton`; the
  pause menu's codes 1, 6, 7, 4, 5 (5 = Quit, NN_Confirm).
- **Players and the group** (read 20 Dec 2026, HD Edition's Freelancer.exe in Ghidra, Freelancer-Decomp `chat_init.*`, `chat_control.cpp`,
  `nn_group_control.cpp` the lead; seen in held worlds with players made by the game's own functions, NOT with a second client): the chat's
  **channel table** [0x66DA7C] holds at +0x18 a map client id -> {group number, rank, system}, filled by 0x46AD60 / 0x46ADD0 / 0x46AE40 as the
  server sends them; every change counts up +0x14. The CHAT window's order (0x4669C0): yourself, then your group, then the rest, each sorted alone.
  **NN_GroupControl** [0x66DA84] (vt 0x5CF124) is built hidden with the chat, alone too: +0x340 the members' set (event 5 and 6 add, 8 takes one,
  7 empties it), +0x358 the open requests' list, its count +0x35C, oldest first (node: +8 `clock()`, +0xC from, +0x10 ship, 0 = an invitation). While
  the window is shut a request dies after 20 s (0x462AB0). Its buttons +0x490 LEAVE, +0x494 ACCEPT, +0x498 DECLINE act on the list's FRONT; each request
  lights the box's GROUP button. 0x45E360(order, id) sends a group order: 0 invite, 1 leave, 2 accept; a declined invitation sends nothing. A trade is
  asked by command 0xCA on the target's ship (IServer RequestTrade; none while [0x674B00] is set), accepted the same way, declined by
  StopTradeRequest. ACCEPT of one (0x462C5E) needs both ships: either missing, the request goes and nothing is sent; the player's object no ship
  (docked), it calls through null. [0x674B00] is set by 0x4E2D39 alone, cleared by the server's StopTradeRequest (0x5A6238) and TerminateTrade
  (0x5A60F0), and as the target changes or is over 1500 m away (0x4E49B0, 0x4E2901); by no disconnect. **A ship is of your group** when its +0x1B4 is not 0 and the player's ship's own (0x45A4E0); its colour then is [0x679B88].
  A member's place comes only while a map stands (list 0x672048); his hull only as a ship in sensor range. FLvibed: `core\game\mpgroup.*`.
- **Table controls** (vt 0x5E511C, mouse handler 0x58F230 = `exe::TableClick`): visible rows = (+0x4A8 - +0x4A4) / 4,
  row flags at +0x4C4 + 12 * row (bytes 0 and 1 set = selectable; row 0 = never), hovered +0x4E8 / +0x4EC, selected
  +0x4D8 / +0x4DC; a press selects and sends parent vt[0x5C](0x300D, table, row) on a change, a double click also
  0xF002 (the screen's action). Setting the selection the same way enabled `Connect` / `LoadCharacter`.
- **Chat senders** (`exe::ChatFlush` arg 1): FLHook's server lines 65536 (0x10000); players' lines their client ids.
- **Registry** (Common.dll, HKCU `...\Freelancer\1.0`): `MPAccountName`, `MPAccountNameSig` (35 bytes each), `InstallKey`
  (written on the first multiplayer session). FLServer.exe resolves its data folder (Common.dll GetUserDataPath, which
  calls SHFOLDER's SHGetFolderPathA) in its own start-up, before DACOM's libraries; HDE's FLHook resolves the save folder
  itself (`[DACOM] SavePath` in dacom.ini, else `%UserProfile%\My Documents\My Games\Freelancer`, created).
- **Comms** in multiplayer arrive at Freelancer.exe's comm receipt (0x4CE000) as in single player (chatter, dock grants).
- **A patrol's scan of the player** is a state machine of the server's (Content.dll PatrolGuides: a ship to scan within 2500 m): no
  message and no state of it reach the client, in either mode. What does: the patrol's radio lines to the player's ship
  (`gcs_scan_announce_NN-`, then `gcs_scan_nothingfound_NN-` or `gcs_scan_orderdrop_NN-`, later `_comply_`, `_refuse_`, `_happy_`,
  `_angry_`, `_lootdestroyed_`) and the demand's box (0x48A180). Only the navies and the police announce (`scan_announce = true` in the
  factions' data: br_n, br_p, ku_n, ku_p, li_lsf, li_n, li_p, rh_n, rh_p): **an outlaw's scan that finds nothing cannot be
  known there**. The reader: `core\game\patrolscan.*` (HUD 2's violet).
- **One client interface for both modes** (28 Oct 2026; static + verified in game, multiplayer): Freelancer.exe exports
  its client object `Client` (0x67EA64; vtable 0x5E6674 stored at 0x5B084A; `GetClientInterface` 0x5B0860 returns it,
  `GetChatClientInterface` 0x5B0870 its chat sibling 0x67EA68). **Single player:** Server.dll calls rpclocal.dll's
  IClient (vtable rpclocal +0x33978), whose methods pack each call into a packet (objectives type 0x35, a mark 0x5B) and
  send it through its own slot 9; rpclocal fetches the exe's object by `GetProcAddress(exe, "GetClientInterface")`
  (rpclocal 0x6D8EED0) and delivers there. **Multiplayer:** RemoteServer.dll imports `Client` (and
  `HandleConnectError`) from FreeLancer.exe and calls its virtuals from the network's packets. The exe's vtable follows
  the FLHookSDK IClient layout (0-based): **72** SETMISSIONOBJECTIVES = 0x5A5BC0 (thiscall(client, packet) ret 8:
  rebuilds the client's objective list at [0x672950] - what `exe::ClientObjective` reads), **75** MARKOBJ = 0x5A5ED0
  ((client, obj, state) ret 0xC), **83** REQUEST_RETURNED = 0x53BF80, **110** PLAYERLIST = 0x5A6380 ((client, wchar_t*
  name, u32 client id, char flag) -> the player map 0x67E770), **21** SETSHIPARCH = 0x437510 -> 0x4C3E20 (stores
  [0x67337C]), **22** SETHULLSTATUS -> 0x4C4F80 ([0x673380]), **24** SETEQUIPMENT = 0x437540 -> 0x4C4070 (the
  EquipDescList at 0x672960: head +4, count +8); slots 18-20 are the CDPClientProxy stubs. FLvibed patches slots 72 /
  75 / 83 there (`core\host\events.cpp` HookExeClient) instead of rpclocal's: verified in multiplayer - a job
  taken from the server's board gave the objective ("Launch into Space", then "Find your target, Tom Lock, by the
  mission waypoint." with its navmarker), the job's marks (ids 59, 60), the dock replies (3 queued, then 4 granted at the
  Manhattan ring) and the autopilot's objective mode (travel by lanes to the waypoint, the marked target destroyed).
  Single player through the same slots (leg gate mpb1, M10): the client copy's navmarkers equal the Content.dll hook's
  for every step (7962,0,2831; the 0,0,0 one dropped by both), the packet arrives just after the hook's event, no reread
  takes over; marks come twice per call in both paths (the game's own, the baseline shows the same).
- **The client's own player data** (both modes): the player map 0x67E770 (`exe::PlayerList`, MSVCP60 map: +4 head;
  node +0 left / +4 parent / +8 right, +0xC client id, +0x10 the name wstring {+4 ptr, +8 length}; nil links 0) holds
  every player by client id, the client's own entry included - a player's own reputation has no name the client can
  format ("%s0 %s1 %s2 %d0"), the map has the character name (verified: "FLvibedTester", client id 1 =
  `CSimple::GetOwnerPlayer` of our ship). Ship archetype [0x67337C] (an HDE plugin detours its getter 0x4C3E10: its ret
  is a jmp in memory, so `exe::PlayerShipArch` is signed at 0x4C3ED7), equipment `EquipDescList` at 0x672960 (17 items on
  the starter ship in multiplayer; Common.dll `EquipDescList::get_cargo_space_occupied` gives the hold used). Common.dll's
  static data answers in both modes: `Universe::get_base(id)` (IBase +4 id, +0xC strid_name), `BaseDataList_get()->
  get_base_data(base)` (+0x10 the market map, head +0x14; node +0xC good, +0x10 MarketGoodInfo {+0 good, +4 price}).
- **The LAN list and IPv6** (verified 28 Oct 2026): the vanilla 1.1 client lists a LAN server by its IPv6 link-local
  address only and the connect fails. Freelancer.exe 0x5ACF6A (after an import that returns -1 for a non-IPv4 address
  string) is where HD Edition's exe skips such entries: `40 74 63 48 51 8D 54 E4 20 52 83 E9 08` over vanilla's `51 8D
  4C 24 20 51 8D 8C 24 C8 00 00 00` (FLUF's ClientPatches "Prevent ipv6 address from appearing", Freelancer.exe +
  0x1ACF6A; FLUF's MiscFixes::StopIPV6 adds the same offset to Common.dll - a slip there). Applied in memory by the test
  helper, the vanilla 1.1 client connected to the vanilla server. `Freelancer.exe -s<ip>:<port>` (Discovery's
  launcher, `docs\compatibility\discovery.md`) changed nothing in the LAN list. HDE's Common.dll differs from vanilla 1.1's
  in 4 bytes only (a `jl` -> `jmp` at file 0xE698E, 0x634698E, float code; 3 bytes of .rdata).
- **Who is who by colour** (20 Dec 2026, static: HD Edition's exe, the decompiled `chat_init.cpp:64-124`, `chat_control.cpp`). The CHAT window colours by channel, not by player: every
  player's row #87C3E0 (styles 0x69F5, 0x5203), the player's own #B6B6B6 (0xBB80), the one a line goes to #F5EA52, the system channel #87C3E0 (0xD801), the group's a pink square #FF7EFD;
  a received line has the sender's name white and its words in the channel's colour (Server.dll 0x6D191B0). In flight a player's ship goes by its group first (#FF7EFD), then its
  standing to the player (0x45A4E0). Another player's faction and standing are known only of a ship in sensor range (it comes with the ship): the player list has a name, a group, a
  rank and a system. CHAT and GROUP have their own pictures (`NN_Chat.3db`, `NN_request.3db`; `nn_main_button.cpp:230-247`), GROUP's is `NN_traderequest.3db` or
  `NN_grouprequest.3db` while a request waits (0x45DA50). HUD 2's one rule: `modules\hud\src\h2_playerink.h`. Not seen: a real player's ship with a faction (needs two clients).
- **The trade window** (NN_Trade, 20 Dec 2026: the decompiled sources `nn_trade.*`, `trade_equip_list.*`, `client_iclient.cpp:519-650`, `IServerImpl.cpp:2211-2640`,
  checked on the bytes of the 1.1 exe and HD Edition's two, 0x4BE670-0x4C3910 and 0x5A5FC0-0x5A61C0: the same but for padding; read by `core\game\screens\trade_screen.*`).
  `exe::TradeWindow` [0x6724B4] is the open one, vt 0x5D62AC, 0x440 bytes. The server opens it (IClient slot +0x194 InitiateTrade, 0x5A5FC0: client, ship) and closes it
  (+0x198 TerminateTrade, 0x5A6070: reason 1 the trade was made, 2 nothing offered, 3 money or goods gone, 4 / 6 one is busy, 5 a hold is full), then 0xEF02 takes it apart.
  **What goes out** (IServer, each by one of its buttons): X 0x340 = TerminateTrade(client, 0), the button then off until the answer; ACCEPT TRADE 0x41C = AcceptTrade(client, 1),
  the own text turned green at once; the amount's ACCEPT 0x354 = SetTradeMoney(client, all the credits offered now), AddTradeEquip(client, entry) or DelTradeEquip(client, entry),
  nothing for an amount that changes nothing. A row of one's own cargo or offer asks how many (mode 3 at +0x390; 2 is the plain window): from the cargo the bar's value is
  what is ADDED, from the offer what STAYS; the most is what the other hold, its nanobot, battery or ammunition limit takes, and with none of it fitting the window says
  so aloud and goes back. **Any change of an offer takes both acceptances back** (SetTradeMoney, AddTradeEquip, DelTradeEquip on both clients and the server); both accepted: the
  server checks and ends it. The other side's change while the window asks how many sets the bar to its new most. HUD_Target ends the trade at 1500 m or with another target,
  the opening of a Neural Net window too (OpenPanel 0x45CCF0 reads [0x6724B4] and presses the window's X). A hold counts only what lies in the cargo bay (an entry whose
  hardpoint is `EquipDesc::CARGO_BAY_HP_NAME`).
  HUD 2's page for it: `modules\hud\src\h2_menus_trade.cpp`; Esc, B and END TRADE ask first when either side offers something (OW 2420). Its test in a world: `uiskin trade open` (the target; `core\game\screens\trade_test.cpp`), the partner's side through
  the same IClient slots; only in a game started for a test (`FLVIBED_TEST`: `modules\controller\src\host\shm.cpp`).
