# FLvibed in multiplayer

The maintainer's request of 28 Oct 2026: FLvibed as general as possible, getting the most
out of single player **and** multiplayer; everything that can work in multiplayer should; the Advanced Autopilot
technically able to run there at full capacity, **whether it may is the server's decision** (host / admins / GMs); readers
that work from the client's own state in both modes rather than a separate multiplayer path; the single-player-only
parts stand down cleanly. Vanilla Freelancer counts as much as HD Edition (the maintainer, the same day: "the more compatible
with any variation of an FL install, the better").

State (28 Oct 2026): verified on local servers - HDE 0.7.1 FLServer + HDE's FLHook, and the plain vanilla 1.1
FLServer (no FLHook) - with one HDE test client, dev and release builds. The vanilla 1.1 client could not connect to any
LAN server here: it lists the server by its IPv6 link-local address and the connect fails (vanilla's own DirectPlay
listing; HDE's Common.dll and FLUF disable IPv6 entries) - not FLvibed's. **Not run yet:** 0.5.0's new pages (docked, CHAT, GROUP, trade), an internet server, a
modded server (Discovery and the like).

## How multiplayer differs, for FLvibed
*Verified 28 Oct 2026 unless marked.*

- **server.dll is loaded but holds no world.** RemoteClient.dll (the multiplayer network layer) imports Server.dll, so
  every multiplayer client has it - vanilla too (import tables read: Freelancer.exe does not import it, RemoteClient.dll
  does; HDE's flplusplus loads it anyway). Its `pub::` API answers only for the in-process single-player server: in
  multiplayer `pub::SpaceObj::GetLocation` returns a code != 0 with **zeroed** outputs (every contact read 0 m away
  before the fix), `GetRep` / `GetAttitude` / `GetShieldHealth` / `GetTradelaneNextAndPrev` / `InspectCash` /
  `GetJumpTarget` fail. `pub::System::InZones` works (static universe data).
- **The client's own objects are the world in both modes.** Common.dll's CObject registry holds every object the client
  sees: `CObject::Find(id, class)` (adds a reference: `Release` after), `EngineObject::get_position / get_orientation`,
  `CEqObj::attitude_towards(player)` (the attitude the HUD colours come from), `CEqObj::get_vibe` (the reputation id:
  pilot name records, `Reputation::Vibe::GetAffiliation`, `Reputation::get_short_name`), `CSolar::get_dest_system`,
  `CSolar::get_next_trade_ring / get_prev_trade_ring`, the ship's `CEShield` through its equipment manager. All exported
  by the vanilla 1.1 Common.dll as well (names checked in both).
- **The player's cash** lives in Freelancer.exe at 0x673364 (`exe::PlayerCash`; getter 0x4C4CE0, setter 0x4C4CF0 - the
  dealers and the server's SetCash): both modes keep it.
- **Mode:** Common.dll `SinglePlayer()` (false in multiplayer) - `space::Multiplayer()`.
- **Modal loops:** the MULTIPLAYER button's "LAN / INTERNET" prompt, the connection's error box (`NN_Error`, e.g. "that
  account is already in use") and other dialogs run their own loop (Freelancer.exe 0x4740F0 and its siblings around
  0x473A00..0x474600) without the frame update: The
  controller host now serves frames from the render inside such loops (`modal loop:` in the log).
- **The front end's tables** (`ServerTable`, `CharacterTable`: vt 0x5E511C, `exe::TableClick`): rows from 1 (row 0 never
  selectable), selection = +0x4DC / +0x4D8 + the parent's message 0x300D; a double click also sends 0xF002 (the
  screen's action). Debug `table <name> [row [activate]]` selects natively.
- **Comms** reach the client's own comm handler (Freelancer.exe), so the subtitles hook sees them in both modes;
  chatter, dock grants and FLHook's server lines all arrived (FLSubtitles.log).
- **Chat senders:** a server's lines (FLHook's greeting, its help line) arrive with sender 65536 (0x10000); a player's
  carry their client id (small numbers).
- **The story's scripts run on the server.** Content.dll's mission code (objectives, marks, spawns, saves, job offers,
  the story's money target) never runs in a multiplayer client: FLvibed's Content.dll / server.dll hooks
  (`core\host\events.cpp`) stay installed and simply never fire.
- **Registry:** Common.dll keeps `MPAccountName`, `MPAccountNameSig` and `InstallKey` under
  `HKCU\Software\Microsoft\Microsoft Games\Freelancer\1.0` (the test setup keeps them in the instance: `tools\test\mptest`).
- **Leaving:** a killed client leaves its account "in use" on the server until a timeout (the next connect is refused);
  FLHook keeps a character that left in flight where it was (it comes back in space).

## Inventory: what each feature reads, and its state in multiplayer

Legend: ✅ works (verified on the local server) · 🟡 works with a gap · ⛔ single-player only, stands down · ❔ not verified.

| Feature | Reads | Multiplayer |
|---|---|---|
| Controller flight, gimbal aim, presets, device switch | the client's input, camera, CShip (Common.dll) | ✅ the pad flies; HUD 2 came on with it |
| HUD 2: ring, ship card, loadout, place name, credits | hudinfo (Common.dll + the server's answer where it has one) | ✅ (credits from `exe::PlayerCash`) |
| HUD 2 / classic HUD: target name, faction, attitude, shield / hull bars | contacts, `RepOf`, `AffiliationIds`, `ShieldOf` | ✅ names, factions, attitudes, shields via the client fallbacks |
| HUD 2: objective line, mission marks, protected-ship bar | the exe's client object (`Client` slots 72 / 75, both modes; Content.dll still first in single player) | ✅ job board on the server: the objective line ("Find your target, Tom Lock, by the mission waypoint."), its navmarkers, the marks (28 Oct 2026) |
| HUD 2: dock status ("replies") | the exe's client object, slot 83 (both modes) | ✅ queued (3) then granted (4) at the Manhattan ring |
| Targeting: RS click, picker, next enemy | contacts (positions, attitude) | ✅ (contacts with real distances and attitudes) |
| Space layer: contacts, distances, poses | `pub::SpaceObj::GetLocation` else `CObject::Find` + `EngineObject` | ✅ |
| Zones (danger, avoidance, HUD 2's zone names) | `pub::System::InZones` | ✅ works in multiplayer (static data) |
| Lanes (the autopilot's lane plans) | `GetTradelaneNextAndPrev` else `CSolar::get_next/prev_trade_ring` | ✅ links read; the travel's best path asked of the remote server (answered in 1.5 s), lane rides Manhattan <-> Fort Bush (the trip 69.5 s, plan 60.2 s; single player the same trip 73.6 s) |
| Gate destinations | `GetJumpTarget` else `CSolar::get_dest_system` | ✅ the autopilot jumped New York -> California through the gate (3 lanes + the gate, 175 s, every step on plan) |
| Pad menus: main menu, LAN prompt, server list, character list, new character | uiclick (deferred front-end clicks), `table`, modal frames | ✅ the two tables on the pad (screen `mptable`: D-pad up / down selects rows natively, A = CONNECT / LOAD, Y = NEW CHARACTER, B = back; verified on the virtual pad); the main menu (A = the menu's own click on the focused button, `menu::ClickMainButton`) and the LAN prompt (screen `mpprompt`: focus on LAN, A = the focused answer's click, B = PromptExit) on the virtual pad out of focus (28 Oct 2026: D-pad down x2, A -> the prompt; A -> the server list) |
| Pad in bases, dealers, NeuroNet windows | room / uiclick (client UI) | ❔ the base came up; dealers not exercised in multiplayer |
| HUD 2's dealers' page: buy, sell, mount, a checkout with named hardpoints (`core/game/dealers.*`, `core/game/screens/fit_direct.*`) | the client's own lists and market; the window's own requests | ❔ refuses nothing there (17 Dec 2026); read from the code, not yet run against a server (`docs/game/bases.md`, "On a server") |
| Docked strip / Extended HUD 2 readers (prices, hold, cargo, base names) | the client's copies first (both modes): ship [0x67337C], EquipDescList 0x672960, Common.dll universe / market data; server.dll where they have nothing | ✅ base name, ship (Starflier), hold 18 left / 2 used, prices of the held goods (debug `docked`: the server answers none of them in multiplayer); the current room since the bar fix (19 Nov 2026): the client's location controller (`exe::RoomInfoOwner` +0x38), `pub::Player::GetLocation` failing in multiplayer - before it no room word was underlined and the card had no room line |
| Death dialog (Respawn / New character / New server) | the game's UI (`RespawnButtonButton` ...) | ✅ by the harness; the pad: focus on RESPAWN, A = the focused button's own click (native), verified out of focus (28 Oct 2026) |
| Subtitles: comms, chatter, speaker names / factions / colours | Freelancer.exe comm handler; names via `RepId` / Vibe | ✅ (comms and chatter logged; NPC names resolve) |
| Subtitles: room scenes, bar characters, movies | client (FindVoice, PlayArch, Movie.dll) | ❔ same client path as single player; not exercised in multiplayer |
| Chat window lines (FLvibed's chatter, server lines) | `exe::ChatFlush`, core's for every player (`core\host\chatlines.*`) | ✅ (FLHook's lines read; the template fix fails closed; the same rule with the Controller off: `tests\game\mp_modules.ps1`) |
| The player's own name in a comm | the client's player list (`exe::PlayerList`, client id from `CSimple::GetOwnerPlayer`) | ✅ "FLvibedTester" (debug `who`) |
| Options (FLvibed's tabs) | the settings bus | ❔ client-only, should work; not opened in multiplayer |
| Movies: fit, intro subtitles | Movie.dll | ✅ unaffected (startup, before any mode) |
| Advanced Autopilot: travel, dock, evade, repairs, batteries | the space layer, the client's IServer (`use_item`) | ✅ docked at Manhattan under fire (missile dodged, battery used), Newark, Fort Bush (49 km) |
| Advanced Autopilot: combat (guns, missiles, torpedoes) | the same + mprules | ✅ server "on": 4 kills in 78 s near Manhattan, hull untouched, accuracy 0.57; "travel": a combat start refused |
| Advanced Autopilot: objective mode, story knowledge, speedrun preset | the client objective (slot 72), marks; mission scripts | ✅ objective mode on a job (plain start -> objective, lanes to the waypoint, marked targets killed); story knowledge / speedrun stay single player |
| Speedrun mode, splits, LiveSplit, run timer | per-save records, story checkpoints | ⛔ a multiplayer character has no record: normal mode (log "a game loaded without a record -> normal") |
| New Game prompt | the main menu's NEW GAME | ⛔ single player only by nature |
| Economy hooks (repair, cash, dealers: what the autopilot learns of costs) | IServerImpl slots in server.dll | ⛔ the client talks to RemoteServer.dll in multiplayer: not seen |
| Test aids (`spawn`, `selfdestruct`, `drainshield`, `comm`) | server.dll | ⛔ single player only (they need the in-process server) |
| Quitting the game from multiplayer | Quit -> main menu -> EXIT | ✅ exit code 0, no crash (dev and release) |

## Server permission for the autopilot

### Built
*28 Oct 2026; `core\game\mprules.*`, debug `mp`.*

- **Single player:** everything, always.
- **The server's sources:** the chat tag below in any server line (FLHook's banners, admin messages), or the FLHook
  plugin `flvibed_server.dll` (`server\flhook\README.md`), which sends a tag-only line at login that FLvibed hides.
- **Multiplayer:** the server says it in a **server line of the chat that is the tag alone** - `[flvibed autopilot=on]`,
  `[flvibed autopilot=travel]` or `[flvibed autopilot=off]` (case-insensitive, spaces around allowed). Only lines from a
  server sender count (0 or 0x10000 and up; FLHook's arrive as 65536), and only the whole line (
  FLHook relays a player's chat as a server line "Name: text" - two clients showed a player switching everyone off);
  a line that only mentions the tag is logged and ignored. The last tag of the
  session wins (an admin can change it live); leaving the server forgets it.
  - `on`: everything.
  - `travel`: flying, docking, lanes, gates, holding, evading, repairs, batteries, countermeasures - no shot: a combat
    start is refused, guns and missiles / torpedoes stay silent in every mode.
  - `off`: no autopilot (every start refused with the reason on the event log: "autopilot refused: the server says off").
- **A silent server:** the setting `mp_autopilot` (Autopilot): 0 off, 1 travel only, 2 everything. **Default 2
  (everything)** - the maintainer, 12 Dec 2026 ("Decisions" below).

### What exists to build on
*Research, 28 Oct 2026.*

| Channel | Who can use it | Notes |
|---|---|---|
| **A chat / system line** (built) | any server that can send a message: FLHook (greeting / standard banners of the `message` plugin, admin `msg` commands), FLHDE/FLHook, FLUF's server, Discovery's server; a plain FLServer admin only by hand | Discovery's DSAce client hook took server commands embedded in hidden chat messages the same way (`docs\compatibility\discovery.md` 3.5). Visible to players unless the server hides it (FLHook can send to one client). |
| The server's **name / description / MOTD** | every FLServer, no plugin (its "Server Configuration" dialog) | The most universal; needs the server list row's data (the row pointer at the table's flags +8) or the MOTD text read - the text controls keep no readable string (`docs\game\README.md`), so the row data is the way. Not built. |
| **FLUF payloads** (`OnPayloadReceived`, `FlufClientModule`) | servers running FLUF | Structured and invisible; only where FLUF runs on both ends (`docs\compatibility\fluf.md`). Not built. |
| **The FLHook plugin** (built 28 Oct 2026: `server\flhook\`, `flvibed_server.dll`) | FLHook 4.0 servers (HD Edition's) | Sends the rule from `EXE\config\flvibed.json` at each login as a tag-only server line, which FLvibed reads and hides. Verified on the local server with `travel` and `off`. One build per FLHook line; a two-way hello (the server seeing who runs FLvibed) not built. |
| **Server-side enforcement** | FLHook / FLUF anti-cheat | Outside FLvibed: a server that forbids automation can only trust its own checks. FLvibed's gate is courtesy, not security - a modified client ignores it. |

### The options weighed

1. **The channels** - **the maintainer, 28 Oct 2026:** not the server name / description / MOTD ("either not robust enough or
   can be abused"); **FLUF payloads** make sense where server and client both run FLUF; **an FLHook plugin** might also
   make sense. The chat tag stays beside it. The FLHook plugin is built (`server\flhook\`); a FLUF server module is not.
2. **Finer parts** beyond on / travel / off (missiles only, no torpedoes, no auto-fire but assisted aim ...), and whether
   the player sees the server's word on screen (today only the event log and the debug `mp`: a refused start shows no
   message on screen yet).
3. **The tag's text:** `[flvibed autopilot=...]` is visible in the chat when a server line carries it by hand; the FLHook plugin sends a tag-only line, which FLvibed hides.

## Several clients on one server

The maintainer's request: several client instances on one server, FLvibed reliable for each, the autopilot separate per
client, then autopilot-led PvP as a stress test. Setup: the server on test instance 21 (HDE 0.7.1 FLServer + HDE's
FLHook + `flvibed_server.dll`, `EXE\config\flvibed.json` "on"), clients on instances 21 and 22, each with its own
account set (`default`, `client22`) - `tools\test\mptest\README.md` "Several clients", the PvP driver `tools\test\mptest\pvp.ps1`.
The second client is instance 5 (account set `client5`): 22 is the maintainer's, never used by a test.

**What works (verified with two clients):**
- Per-instance everything: channels `Local\FLControllerShm_<n>`, logs, screenshot samplers (`shots\<time>_i<n>`), account
  sets (the ledger shows each instance's set; nothing in the registry). Two 4K clients + the server: ~170 fps each, the
  clients ~2 % of 32 cores each, the server 0.3 %.
- The permission per client: each client reads the plugin's tag at its own login (and again at a respawn); `ap` runs per
  client on its own channel.
- **Other players' ships:** contacts with real distances; the name is the character name (the reputation's cached name);
  attitude between players 0.9 (friendly: the server's default player reputations - PvP or not, the server's
  "Allow Players to Harm Other Players" decides who can shoot). `Contact::player` / `space::OwnerPlayer` (Common.dll
  `CSimple::GetOwnerPlayer`, +0xB4: the owning client id, 0 = NPC) marks them for the autopilot. Their faction is the
  reputation's affiliation, the server's default for new characters ("Navy" on HDE's server) - the game's own 3D target
  label shows it ("Navy - FLvibedTester"; its target panel shows the name alone, the contact list in yellow), and so
  does HUD 2's card. Targeting another player natively works (`settarget`); once at 2-4 km it was refused while NPCs as far
  were not (not reproduced: watch).
- **Visibility:** the server sends another player's ship only within ~5-7 km; beyond it leaves the contacts.
- **Death and respawn while others fly:** RESPAWN puts the ship back at its last base; **the ship comes back as the server
  saved it, damage included** (0.32 hull round after round until repaired at a base); its object id changes (24 -> 78).
- **Quitting one client while others play:** the game menu's QUIT TO MAIN MENU (confirm) then EXIT frees the account at
  once (`Exit-FLMpClient`); a server that went away first shows its error box, OK leads to the server list.
- **A player's chat never sets the permission** (fixed 28 Oct 2026): FLHook relays a player's chat to every client as a
  server line (sender 0x10000, text "Name: text"): a second client typing `[flvibed autopilot=off]` switched both
  clients off. The tag now counts only as the whole line (`core\mprules_tag.h`, unit test `mprules_tag`); verified with
  both clients typing tags: logged, ignored.

**Players as opponents:** Assess counts a player's ship as hostile when it is the
chosen target or has us targeted while we lose hull / shield. `hold_defend` (default on): a Hold the player started
fights attackers where the server allows it, then holds again. Gun accuracy counts shield damage too (`dealt-shield`;
`dealt` itself stays hull for the rate estimates).

**Autopilot PvP** (28 Oct 2026; `tools\test\mptest\pvp.ps1`, the server's "Allow Players to Harm Other Players" on, the plugin "on"):
it works end to end: both autopilots fight, kill, die, respawn and fight again, no crash, no desync. What it showed:
- Two of the same AI mirror each other: point-blank circling at 4-60 m, 38-46 s a fight, one of four deaths by ramming. The maintainer,
  watching: "Both ships just fired at each other from point-blank for most of the fight's duration."
- **Leaving a fight fails against an equal ship:** a straight flee (afterburner) was followed at a constant 200-330 m and
  shot down every time (the chaser's hull untouched); the cruise run never starts under fire.
- **The duel flight** (`pvp_duel`: jink while their guns are on us, trade fire sliding, punish with the angle, break off) lost 2 of 2
  against the plain fight: a stand-off governs only our own pursuit. **Default off (experimental).**
- **The multiplayer survival defaults** (`mp_caution` 2, `mp_flee` 0.4) make a ship leave earlier, into the failing flee: they need the
  evasive escape below to pay off.
- **Next (shelved by the maintainer, 28 Oct 2026):** separation control (turn away / reverse / afterburner out of the other's cone instead
  of a band), an evasive escape (jinks while leaving, cruise only out of the cone), engine-kill turns, and the stance axis
  from "destroy at all costs" to "survive at all costs" (`autopilot.md` 3, the behaviour axes) - the maintainer (28 Oct 2026): "PvP fights need
  to balance extreme evasive maneuvers and making full use of chances to inflict maximum damage while taking minimal
  damage in return. Human players don't always wait until their hull is under 40% to start extreme survival action."

## The local test setup

`tools\test\mptest\README.md`: FLServer.exe on a test instance (`Start-FLMpServer`), the client into it natively
(`Connect-FLMpServer`), the account key and the server's data kept inside the instance with a ledger, the server hidden.

## Not working yet / not verified

- A job's escape pod: no job type but a random vignette of a kill job (`DATA\RandomMissions\vignettecriticalloot.ini`), so it cannot be
  picked from the board; the objective mode's fix for it (ships and solars only read hostile, not a CLoot) has not been flown.
- More than two clients (the harness takes any list of instances; two verified); PvP flight quality ("Several
  clients" above); the FLHook plugin's `reloadplugin` path; the tag-only line kept out of the chat
  seen on screen (the code path ran: no frame caught the chat in time); an internet server; a vanilla 1.1 client (blocked here by its
  IPv6 listing); a modded server.
- The subtitles module's own frame logic (its debug channel) pauses inside modal dialogs (its drawing does not).

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **U3** In MP never steal keys while chat is open (`GetObjByStr("CTID")` byte +108 & 3) (later (MP); 25 Oct 2026 (073a665): the same control is now read in ...)
- **U28** Multiplayer on the FLVIBED page and the HUD: `mp_autopilot` as a player row (a MULTIPLAYER section with `mp_caution` / `mp_flee`), the row's status note saying what the current server allows (the `fluf_windows` / `borderless` ... (open - for the working session; the maintainer decides what shows ...)
- **M10** FLUF payloads as the permission channel (the maintainer, 28 Oct 2026: makes sense where both ends run FLUF): a payload is a chat RPC message whose data starts with u16 0xF10F, a one-byte-length header name, a one-byte-length request ... (open (not built; the chat tag and the FLHook plugin cover today's ...)
- **M11** The FLHook plugin's other lines: `flvibed_server.dll` is built against FLHDE/FLHook 8829534's 4.0 plugin API; Discovery runs its own fork ("FLHook Discovery 3.1.0", `discovery.md` 3.6) and TheStarport's 3.x is archived - each ... (later (the chat tag covers them))
- **M12** FLUF's `MiscFixes::StopIPV6` writes the LAN list's IPv4 bytes at Common.dll + 0x1ACF6A (the exe's offset; FLUF's `ClientPatches` writes the right site in Freelancer.exe) - a slip to report upstream beside the universe-pos bug (awaiting decision (the maintainer reports upstream, handoff decision c))

## Decisions
The maintainer's standing decisions on multiplayer (the latest word wins).

- FLvibed as general as possible in single player and multiplayer; what can work in multiplayer should; single-player-only
  parts stand down cleanly; vanilla counts as much as HD Edition ("the more compatible with any variation of an FL install,
  the better") (28 Oct 2026).
- The autopilot is technically able at full capacity; whether it may run is the server's decision (28 Oct 2026).
- A server that says nothing: `mp_autopilot` 2 ("for now we allow the entire autopilot on servers too", 12 Dec 2026).
- The server's word comes by the chat tag, an FLHook plugin or FLUF payloads; never the server name, description or MOTD
  ("either not robust enough or can be abused", 28 Oct 2026).
- Several clients on one server, each with its own autopilot; autopilot-led PvP as a stress test (28 Oct 2026).
- Open on the maintainer's word: finer permissions (missiles only, assisted aim), the server's word shown on screen; group, trade,
  respawn with Set Filter (requests of the multiplayer plan).
