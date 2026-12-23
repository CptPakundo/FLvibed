# FLUF (Freelancer Universal Framework, The Starport): status, what it patches, FLvibed co-residency
Status: current
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 29 watched-path commits: the module split P0-P11e (moves, comments, map rows) (flufaware to core\ui, c1d8288c); 88b009c9 a FLUF window counts as a window for the frame; no new shared address; overlap table and verdict unchanged)
Watch: core/fluf.cpp, core/fluf.h, core/hud_bus.h, core/ui/flufaware.cpp, core/hook.cpp, core/hook.h, core/flexe.h, modules/controller/src/host/main.cpp, core/host/input.cpp, core/host/uibtn.cpp, core/host/events.cpp, core/game/route.cpp, modules/controller/src/impl/padmap.cpp, modules/subtitles/src/host/main.cpp, docs/compatibility/README.md, tests/unit/fluf_hook_test.cpp
Evidence: research\evidence\fluf_nightly\ (the nightly: `NOTES.txt` - identity, imports / exports of FLUF.dll, FLUF_boot.dll, dacom_fix.dll and 2.0.0's FLUF.dll, the PDB publics, handler entry bytes, vanilla bytes at FLUF's patch sites, the 2.0.0 run-log lines the nightly source explains; `overlap_176c263.txt`; the issue tracker of 26 Oct 2026: `issues_open.json` (all 35), `issues_closed.json` (the 50 most recently updated of 97), `pulls_open.json` (none), `issue93_comments.json`, `issue106_comments.json`, `issue108_comments.json`, `issue111_comments.json`, `commits_head_2026-10-26.json` - upstream HEAD unchanged); research\evidence\fluf\ (Codeberg API answers repo / commits / releases / tags of 25 Oct 2026; `overlap.py` + `overlap_35b71fd.txt`: every Freelancer.exe address in FLUF's sources against every `flexe.h` signature span)
Sources: [api] Codeberg / GitHub APIs and FLUF's issue tracker; [file] the FLUF, FLSDK and imcp sources at the commits below (paths in each section); FLvibed `core\hook.cpp`, `core\flexe.h`, the hosts. The game runs: "FLUF in play".

## What it means for FLvibed
- **FLUF is the client framework that matters going forward.** Actively developed (1,325 commits, nightly builds every
  few days, stable 2.0.0 of 28 Mar 2026, three active developers); TheStarport's FLHook is archived (16 Jul 2026, "FLUF is
  intended to be a replacement"); JFLP (adoxa: JFLP 1.25, jflp.dll 1.27) is a finished patch. HD Edition ships
  FLHDE/FLHook (plugin API 4.0), the line FLvibed's server plugin (`server\flhook\`) is built for, so for HD Edition
  servers FLHook is still the live host.
- **FLUF cannot run on HD Edition.** It refuses to load beside `jflp`, `flsharp`, `delaydisplay`, `mp3codec`,
  `storyfactions`, `callsign` (all loaded by HDE 0.7.1) and six other adoxa plugins (a message box per DLL; the load is
  blocked). FLvibed + FLUF is a **vanilla 1.1 (decrypted exe) or FLUF-based-mod** combination only.
- **The target build is FLUF nightly-2026-10-16-03-03** (the maintainer, 25 Oct 2026: "the very latest tagged version").
  Run in game on 26 Oct 2026: FLvibed works beside it in both load orders (`research\experience\runs\fluf_nightly_2026-10-25\TABLE.md`),
  though in this project's run the nightly did not start on unmodified vanilla data ("FLUF in play" F).
- **How the two share hooks.** FLUF hooks six of FLvibed's detour sites (`FrameUpdate`, `UiRender`, `CursorUpdate`,
  `WinKey`, `HandleKey`, `PlayArch`) with FLSDK's `FunctionDetour`, which removes its own jump, calls the original and
  writes the jump back on every call. Loaded first, FLUF would restore the vanilla bytes over FLvibed's jump on its first
  call, so FLvibed hooks FLUF's handlers instead of chaining over FLUF's jump (section 7); for the nightly the shared
  sites are plain restore-style detours whose handler starts that decoder can move ("FLUF in play" C). The maintainer's word
  of 26 Oct 2026 stands: the co-residency code counts as proven only where a run proved it ("FLUF in play" E, Status).
- **What the nightly changes and how FLvibed answers** (all fail closed): FLUF replaces the nav map and the mission
  briefing's map with its own ImGui window (driven by the pad rule); rewrites every UI control class's message slot,
  takes six IServerImpl slots and slots of ten Common.dll vtables, patches the instruction FLvibed's lane-law signature
  starts on, and rescales `fonts.ini` from the primary monitor's height. FLvibed's native-button setters, economy hooks
  (10 of 10), virtual lookups and lane law read the game module's original image under FLUF's patches (verified in both
  orders). The pad drives every input-taking FLUF window and the game's popups; a B / A that closed a FLUF window does
  not reach the game; the classic maneuver bar does not creep under FLUF; a FLUF window counts as a window for the frame's
  row, so it gets the pad.
- **Smaller overlaps, resolved:** FLUF's jump into `UiControlRemove` at 0x59DC09 falls on wildcards of FLvibed's
  signature; FLUF owns the Evade update slot, so the autopilot dodges with its own slide bursts; FLUF's ImGui cursor
  follows the game's cursor position, which the pad drives; D3D8 hooks sit on different layers ("FLUF in play" C).
- **Recorded conflict:** FLUF's Alt+Enter on vanilla 1.1 is a D3D8 Reset the game never retries (DEVICELOST, a freeze;
  `docs\compatibility\README.md` FLUF "Alt+Enter"); FLvibed's own borderless turns FLUF's toggle into borderless <-> bordered
  windowed. Open checks for the maintainer (attended): order B's palette run, FLUF alone with Alt+Enter, the tutorial boxes on
  the pad.
- **Known FLUF issues ("FLUF in play" F):** nothing open blocks a single-player run; what a test meets there is FLUF's.
  FLvibed must not depend on the Game Settings or character screens' layout under FLUF (#131, #73), on FLSpew alone (#45)
  or on FLUF's mangled export names alone (#141).
- **Multiplayer:** the maintainer named **FLUF payloads** as the structured channel for the server's word on the autopilot
  where both ends run FLUF (`docs\design\multiplayer.md` "Server permission"; not built). A payload is a chat RPC message
  whose data starts with the u16 0xF10F, then a one-byte-length header name, a one-byte-length request id, a compressed
  flag and the body (`FLUF\Include\Common\ClientServerCommunicator.hpp` `FlufPayload`); FLUF's client hands it to
  `FlufClientModule::OnClientPayloadReceived`, its server sends it through RemoteClient's chat send
  (`AddressList::RcSendChat`). A FLvibed reader could sit on the chat receive path it already watches.
- **The LAN list:** FLUF's `ClientPatches` writes the same 13-byte IPv4-only fix at Freelancer.exe 0x5ACF6A that HDE's
  exe carries; FLvibed's own fix writes only over vanilla's bytes, so beside FLUF it leaves FLUF's alone. FLUF's
  `MiscFixes::StopIPV6` writes those bytes at **Common.dll** +0x1ACF6A too (looks unintended: `docs\game\multiplayer.md` "The LAN
  list and IPv6"), a candidate for an upstream report when the maintainer allows one.

## FLUF in play: nightly-2026-10-16-03-03 (the target build)
Written from source, docs and static bytes; **run in game on 26 Oct 2026 (A3)**: both `[Libraries]` orders and the
boot-loader form on vanilla 1.1 against the same game without FLUF (summary: `docs\compatibility\README.md` FLUF). Confirmed:
B's windows and rectangles, C's handler hooks in both orders, the Evade slot owned by FLUF, E's fail-closed items. Seen
in that run: FLUF did not start on unmodified vanilla data (F); its first run sets the resolution to the screen size;
the chase camera follows more loosely; in a background game its palette never gets keyboard focus. Build: FLUF 627ea2c
(15 Oct 2026), FLSDK ae8c857, imcp d1afcd6; package `FLUF.tar.xz` SHA-256 74a8147d... (AGPL-3.0: nothing of it enters
the repository). Paths below are FLUF source paths (`FLUF\Source\...`) at 627ea2c.

### A. Install and flow (what a player gets)
- **Package:** `EXE\fluf\` = `FLUF.dll` (421.7 MB with DWARF sections the loader maps: about 424 MB of the 32-bit address
  space), `FLUF_boot.dll`, `dacom_fix.dll`, `freetype.dll`, `libcurl.dll`, 28 `modules\*.dll`; fonts, scripts and the flight
  manual under `DATA`; `development\` (headers incl. Dear ImGui 1.92.7 WIP docking, libs, PDBs). No `FLUF.yml` shipped.
- **dacom.ini** (docs `getting-started.mdx`): `dll_search_path = .\fluf` and `.\fluf\modules`; `[Libraries]` first
  `fluf/dacom_fix.dll`, last `fluf/FLUF.dll`. `dacom_fix.dll` (`DacomFix\DacomFix.cpp` 14-62) makes later bare-name loads
  search the application folder, System32 and those paths, process-wide (FLvibed's xinput / dwmapi loads: unaffected).
  `FLUF_boot.dll` is an alternative entry instead of `fluf/FLUF.dll` (needs `dacom_fix.dll`, loads FLUF under an SEH guard,
  explains a missing runtime): its presence tells the install form. All hooks go in at `FLUF.dll`'s DllMain (`Fluf.cpp`
  295-318), so the `[Libraries]` order decides who hooks first.
- **First run, modal dialogs:** "No ship classes" (**Cancel calls `std::abort()`**, OK writes `fluf\config\ship_classes.yml`);
  "No Fonts Loaded"; "DLL file <x> is not allowed to load alongside FLUF" for `jflp`, `flsharp`, `delaydisplay`,
  `lanespeed`, `mp3codec`, `fixedmounts`, `healing`, `storyfactions`, `nonavmap`, `equipmass`, `ammolimit`, `callsign`
  (`Fluf.cpp` 55-57: hence no HD Edition); "Key Already Registered!" when two modules claim one command. FLUF writes
  `fluf\FLUF.yml` and needs write access to `fluf\config`.
- **Every start:** `logSinks` default `[File, Console]` opens a console window that takes the foreground; `fluf.log` and
  ImGui's `imgui.ini` live in the game's user-data folder; FLSpew lines gain a `[timestamp] ` prefix; every font under
  `DATA\FONTS` is added process-private.
- **Always-on behaviour that changes play** (`ClientPatches.cpp` 143-178): with `-w` the game keeps simulating unfocused
  and Alt+Enter is FLUF's toggle; the cursor scale (`ScaleCursor`); camera acceleration x3; wheel scrolling in every list
  and a ship-dealer scroll bar; subtarget cycling; max graphics on the first launch; **unencrypted saves**; per-lane
  tradelane speed; multicruise; **`fonts.ini` rescaled on load from the primary monitor's height, not the window's**
  (`WidescreenFontScaling.cpp` 74-127: above 1400 px every size / (1 + 0.25 per full 620 px), / 1.25 at 2160; missing faces
  substituted: the fix for #93); Print Screen writes PNG (FLvibed's harness captures its own frames: unaffected). Default
  client module: `debugger.dll` only.

### B. Every FLUF UI element (default install: core + `debugger.dll`)
ImGui is drawn in three layers (`UiManager.cpp` 133-156, `ImGuiInterface.cpp` 457-591): *Under* at `UiRender`
(NewFrame, modules' `BeforeUiRender`, under the game's UI), *Over* inside `CursorUpdate` before the game's cursor code
(modules' `OnUiRender`, the palette, the options / status / char-select / nav-map windows, toasts), *Cursor* after it
(FLUF's arrow). Window rules: `FlWindow` (`Client\Ui\ImGui\FlWindow.cpp` 289-363, `FlWindow.hpp` 16-31, 88-89) =
title bar off, `ImGuiCond_Appearing` position / size, escape-closeable by default, position (0,0) pivot (0,0) unless
centred; plain `ImGui::Begin` windows (debugger, palette) are not `FlWindow`s. "W/H" = the ImGui display size = the
game's back buffer.

| Element (ImGui window name) | When / default | Where (rect rule) | Keys / input | Rect + state source |
|---|---|---|---|---|
| FLUF cursor (no window) | always; the game's own cursor drawing is NOPed (0x41F33E-0x41F6E9, `UiManager.cpp` 338-340) | at ImGui's mouse = the game's `MouseX/Y` 0x616840/44; shape = the game's current cursor 0x616858, replaced by `arrow` / `stretch` / `no_fire` while ImGui wants the mouse (`ImGuiInterface.cpp` 352-455); scale from `ReadMouseShapes` | follows whatever moves the game's cursor (FLvibed's pad cursor included) | `exe::MouseX/Y`, `exe::CurrentCursor` (FLvibed's own symbols) |
| **Command palette** `fluf_cmd_palette` - the "search" element: a fuzzy-search text box with a command list | closed; toggled by FLUF_OPEN_COMMAND_PALETTE; SP and MP contexts | top centre: pos (W/2, 0), pivot (0.5, 0), size 0.3 W x 400 px fixed (imcp `src\command_palette.cpp` 448-475) | while open: text focus (`WantTextInput`) - every key goes to it, none to the game; first Esc clears the text, Esc on an empty box or losing ImGui focus closes it (465-506); opening hides `ManeuverFrame` **and every later sibling**, disables them and suppresses their message handler; closing shows them again (`Common\Commands\CommandHandler.cpp` 24-107, 335-361) | `ImGui::FindWindowByName("fluf_cmd_palette")` -> its `Active` / `Pos` / `Size`; or the source rule from the display size |
| **Extended options menu** (the "config menu"; ImGui name `Player Status` - shared with the status window) | closed; FLUF_OPEN_EXTENDED_OPTIONS_MENU toggles; tabs Display (resolution list from `EnumDisplaySettings` >= 1280 wide; picking one calls the game's display change 0x424CE0 = a device reset) and Controls (a placeholder that draws Display again); "chore: disable unfinished options menu" (6d7d166) only removed the main menu's Options redirect (`CustomVanillaHud.cpp` 43-52) | **top-left (0,0)** (no position set: `FlWindow`'s default (0,0), pivot (0,0)), size 4:3 at 70 % of H (0.933 H x 0.7 H), movable while open, re-placed at each opening (`ImGuiCond_Appearing`; `Client\Ui\CustomHud\CustomOptionsWindow.cpp` 258-285); a resolution pick shows a "Resetting in: n" countdown (106) | Esc (USER_CANCEL) closes it; mouse over it is FLUF's | `FlWindow::IsOpen` (export) on the object (offset not public); or `FindWindowByName("Player Status")` - **the same `ImGuiWindow` as the Player Status window** (both `FlWindow`s Begin the title "Player Status", no `##` id): the name cannot tell which is open, and with both open ImGui merges them into one window (the rect is the last Begin's) |
| **Player Status** (`Player Status`) - reputation / stats | closed; opened by the **NeuroNet Player Info button** `NNPlayerInfoButtonRoot`, whose vanilla action is suppressed (`CustomVanillaHud.cpp` 12-19); F8 (USER_PLAYER_STATS) still opens the vanilla screen (FLUF's binding is commented out, `PlayerStatusWindow.cpp` 26-32) | centred, 4:3 at 70 % of H, fixed (607-619) | Esc closes; a text filter box (`WantTextInput` while typing) | as above |
| **Nav map** `NavMap` + children `NavMapObjectiveWindow`, `NavMapDescriptionWindow` (new since 2.0.0) | **replaces the vanilla nav map**: USER_NAV_MAP toggles it and is reported handled - the vanilla map never opens (`NavMapWindow.cpp` 2782-2806); the NeuroNet nav-map button sends HandleKey(99) (`CustomVanillaHud.cpp` 21-28); the **mission briefing**'s map render 0x4926D0 is replaced without calling the original and opens FLUF's map, not Esc-closeable until the briefing ends (0x43D580) - the briefing's `NavMapContinueButton` still works (`NavMap.cpp` 789-848, `NavMap.hpp` 149-162); "focus object" 0x4A2AA0 also focuses FLUF's map | map: centred, 4:3 at 70 % of H, fixed (`NavMapWindow.cpp` 2774-2780); the two children: not read (their own `Render`) | Esc closes outside the briefing; the map's own mouse handling (canvas, context menu) | `FindWindowByName("NavMap")` (+ children) |
| MP character select `Select Character` / `Character Select` | multiplayer only | centred 4:3 at 70 % H | - | - |
| **Debug Window** `Debug Window` (module `debugger.dll`, on by default) | **open at every start, single player** (main menu included); `renderDebuggerMenu = true` (`modules\debugger\Include\Debugger.hpp` 36-42, `Source\Debugger.cpp` 111-120, 248-283) | no position set: ImGui's first-use default (60, 60), then wherever the player drags it (saved in `imgui.ini`); auto-sized; menu bar Tools (Target Info, Curve Gallery) / Demo Windows | its close box hides it until the next start; not Esc-closeable; mouse over it is FLUF's | `FindWindowByName("Debug Window")`; persisted rect in `imgui.ini` `[Window][Debug Window]` |
| Debug sub-windows | off; from the Debug Window's menus | `DEBUG: Target Info` (5 %, 5 %) 500 x 800, no background; `DEBUG: Curve Visualiser` (25 %, 25 %) 1200 x 1000; ImGui / ImAnim demos | - | names as listed |
| Debug quick load | palette command `quick_load` (SP); launch argument `--save-file <name>` presses main-menu buttons through 0x5743A0 (codes 3, 2, 0x12) and loads the save (`Debugger.cpp` 185-245) | - | - | - |
| Toasts `##TOAST<n>` | only on command errors / timeouts / server messages | **top-left**: x 2 % W, y 5 % H + the stack, up to 5, 80 % opacity, no inputs (`Include\Client\UI\ImGui\ImGuiNotify.hpp` 440-503; `RenderNotifications()` is called with its default `rightAligned = false`) | - | names |
| Corner windows | module API only (`ImGuiWindowManager.cpp` 18-57; none in core) | a corner, 10 px padding, stacked | - | - |
| Main-menu button | **none**: 2.0.0's "Open FLUF Config" button is gone (the string is absent from the nightly's binary) | - | - | - |
| Console window, message boxes | section A | Win32 windows of the game process | - | `EnumWindows` |

**Hotkeys and key remaps** (`Client\KeyManager.cpp` / `.hpp`; commands are the game's `USER_*` numbers):
- FLUF_OPEN_COMMAND_PALETTE = **USER_YES (19)**, FLUF_OPEN_EXTENDED_OPTIONS_MENU = **USER_NO (18)**: `RegisterKey`
  renames the command in the INI name table 0x614DD8 (`KeyManager.cpp` 164-166), so both are **unbound** until the
  player adds them to `keylist.ini` / `keymap.ini` (docs). The palette key returns "not handled" (the game also gets
  USER_YES); the options key is handled (`CommandHandler.cpp` 335-361, `UiManager.cpp` 213-217).
- **USER_CANCEL (15)**: closes the topmost escape-closeable `FlWindow` (options, Player Status, nav map outside a
  briefing) and is then eaten; with none open it reaches the game (`UiManager.cpp` 219-233).
- **USER_BUTTON0/1/2 (6/7/8) and USER_WHEEL (4)**: eaten while the game cursor lies inside an active ImGui window
  that draws a background, or any `FlWindow` (`UiManager.cpp` 237-275) - the Debug Window included.
- **USER_NAV_MAP (99)**: FLUF's map (above). USER_PLAYER_STATS: untouched.
- Raw keys: FLUF's outer `WinKey` handler feeds every message to ImGui and, **while `io.WantTextInput`**, returns
  without calling the game (`UiManager.cpp` 115-131). Ctrl+= / - were meant to scale ImGui; the compare uses a signed
  `char`, so it never fires (`ImGuiInterface.cpp` 648-669).
- Alt+Enter: FLUF's windowed / fullscreen toggle (ScreenControl). Optional modules add FLUF_TOGGLE_AUTO_TURRETS,
  FLUF_FLIGHT_MANUAL_OPEN, FLUF_TOGGLE_RAID_UI, FLUF_ABILITIES_ACTIVATE / _DEACTIVATE (not loaded by default).
- New since 2.0.0: `KeyManager::SetKeyBlocked` (any module may block any command; `SimulateKeyPress` bypasses it),
  so with modules loaded a FLvibed command can be dropped silently by FLUF.

**Input, focus, cursor:** ImGui's mouse comes from the game's state, not Win32 (`PollInput`, `ImGuiInterface.cpp`
606-646): position always, buttons and wheel only while ImGui wants the mouse, and then FLUF zeroes the game's wheel
accumulator 0x616848 (= `exe::MouseWheel`). So FLvibed's pad cursor drives FLUF's windows like a mouse. The game
window's Win32 focus is untouched (except the console at start). ImGui focus is internal and sticky: clicks outside
FLUF's windows never reach ImGui, so its last focused window stays "focused" - **"focused" is not "owns input"**; the
two signals FLUF itself acts on are `WantTextInput` (keys) and "cursor inside a window rect" (mouse).

### C. Hook sites FLUF (nightly, core + debugger) shares with FLvibed
Re-derived from the source and the shipped `FLUF.dll` (handler RVAs from the shipped `FLUF.pdb`, entry bytes read
from the DLL; `overlap_176c263.txt` = every exe address in FLUF's sources x all 195 `flexe.h` spans: the same 24 hits
as at 35b71fd).

| FLvibed site | FLUF nightly | Form | Effect on FLvibed (from source) |
|---|---|---|---|
| FrameUpdate 0x5B2890 | `FlufClient::OnUpdate` FLUF.dll+0x3E50D0 (`55 53 57 56 83 EC 0C`) | FunctionDetour (restore per call) | hooked at the handler (da1363f), either order |
| UiRender 0x59E300 | `UiManager::UiRenderDetour` +0x558C30 (`53 57 56 8B 35 imm32`) | FunctionDetour | as above |
| CursorUpdate 0x41F150 | `UiManager::CursorRenderDetour` +0x558CB0 (`53 56 8B 35 imm32`); NOP 0x41F33E-0x41F6E9 | FunctionDetour + NOPs | as above; FLvibed's hidden cursor clears `exe::CurrentCursor` around it (da1363f) |
| WinKey 0x577850 | outer `UiManager::WinKeyDetour` +0x558B90 (`55 53 57 56 8B 6C 24 1C`), inner `MessagePumpKeyHandlerDetour` +0x40D260 (KeyManager is built first, `FlufClient.cpp` 645-646) | two nested FunctionDetours | FLvibed hooks the outer handler: it sees every key before ImGui / FLUF |
| HandleKey 0x576410 | `KeyManager::HandleKeyDetour` +0x40CDB0 (`53 57 56 83 EC 08`) | **FunctionDetour** (2.0.0's 7-byte `B9 imm32 FF E1` overwrite is gone) | handler hook; FLvibed's pad commands then pass FLUF's blocked / overridden keys (USER_CANCEL, mouse buttons, USER_NAV_MAP, 18, 19) |
| PlayArch 0x428680 | `SoundApi::CreateSoundDetour` +0x4105D0 (`55 53 57 56 83 EC 10`) | FunctionDetour | handler hook; FLUF's own sounds bypass FLvibed (section 7) |
| UiControlRemove 0x59DC00 | jump at 0x59DC09 (`OnTerminate`, `Client\Ui\Vanilla\HudManager.cpp` 228-249, 347) | 5-byte E9 | wildcarded +9..+13 (da1363f): matches either order |
| (CreateControl 0x59DB20 - FLvibed calls the factory through `CreateIconButton`) | `HudManager::CreateControlDetour` writes `PerformDetour` (+0x560350) into **vt[0xA8] of every control class it sees** (`HudManager.cpp` 301-335) | FunctionDetour + vtable writes in Freelancer.exe | **FLvibed's `SetProp` (`core\host\uibtn.cpp` 124-140) and the HUD 2 click boxes (913-920) accept only the game's setters in that slot -> refused**: the pause-menu caption, box re-pitch, bar-button show / lit / colour / position, options-button text, HUD 2 hotspots. Fails closed. Seen in the 2.0.0 run's logs ("caption text not set (setter unknown)", only with FLUF): 2.0.0 had it too. A `FlControl` whose suppression bit is set (the palette's `ManeuverFrame` and siblings) gets no messages at all |
| MainMenuButtonClick 0x5664A0 | `FrontButtonClickDetour` +0x560260 | FunctionDetour | FLvibed only calls it; passes unless a FLUF hud vetoes (none in core) |
| IServerImpl vtable (server.dll, SP too) | slots 0x78 ReqAddItem, 0x7C ReqRemoveItem, 0x84 ReqSetCash, 0x88 ReqChangeCash, 0xB4 GFGoodBuy, 0xB8 GFGoodSell and 30 others, written when content.dll loads (`Server\FlufServer.cpp` 891-903, `Include\Server\Internal\IServerHook.hpp` 212-293) | pointer swap | `core\host\events.cpp` `HookServerMethod` finds a slot only while it holds the export: **"server economy hooks 4 of 10"** (logged in both 2.0.0 orders, 10 of 10 without FLUF); SPScanCargo untouched |
| Common.dll vtables | Evade / Buzz / Face behaviour updates re-implemented; CShip, CSolar, CLoot, CMine, CCounterMeasure, CBeam, CGuided, CEShieldGenerator, CEPower, CELauncher, CEGun slots (`Common\CObjectHook.cpp` 99-172; `Fluf.cpp` 826-834) | `VTableHook` (throws "Double hooking detected" on a range patched before it) | Evade: FLvibed leaves the slot (da1363f). **`hk::Virtual` lookups** (`core\hook.cpp` `FindSlot` 960-984) end a vtable at its first entry outside the module, i.e. at FLUF's pointer: virtuals of those classes are refused - `CObject::get_surface_extents` on CShip logged in the 2.0.0 run (only with FLUF); `CELauncher::GetAmmoCount` and the CEGun / CBeam / shield ones are at risk the same way |
| common.dll LaneAction (FLvibed `core\game\route.cpp` 20-27 lane law) | `AllowAdjustableTradelaneSpeed` jumps at common+0x62043 / 0x6209E / 0x614E3 (`Common\Fixes\AllowAdjustableTradelaneSpeed.cpp` 98-108, always on) | 5-byte E9 + NOP | the lane-law signature **starts at 0x62043**: no match -> the law keeps its defaults (`fromGame` false); the speed is now per ship / lane solar (an equipment-manipulated value) |
| ScreenW 0x610850 readers in the mouse code | `ScaleCursor` points five `fild [ScreenW]` operands (0x41FB6C, 0x41FBE0, 0x41FDB9, 0x41FE25, 0x41D9C5) at its own int = primary-monitor height x 4/3 (`WidescreenFontScaling.cpp` 137-151) | operand write | FLvibed's `ScreenW` / `MouseSens` signatures intact; the game's mouse-to-cursor scaling changes - pad cursor speed / reach to test |
| MouseWheel 0x616848 | zeroed while ImGui wants the mouse | data write | wheel reads after FLUF's handler see 0 |
| D3D8 | `Direct3DCreate8` code (un-detoured at its first call), `CreateDevice` (vtable[15]) and `Reset` (vtable[14]) code in d3d8.dll (`UiManager.cpp` 158-211); rp11: its own back end | FunctionDetour | FLvibed swaps vtable / IAT pointers: chains either way |
| Freelancer.exe IClientImpl vtable | slot 0 (0x5E6668, chat payloads, `ClientServerCommunicator.cpp` 427-436) | pointer swap | FLvibed's client hooks are slots 75 / 83: no clash |
| kernel32 `LoadLibraryA/ExA/ExW`, `FreeLibrary`; dacom `FDUMP`; dacom.dll+0x2683 | FunctionDetours / pointer / call patch | - | FLvibed's dev hot reload passes FLUF's loader detours (its DLL names are not on the forbidden list) |

Not shared: FLvibed's other `flexe.h` sites (DmgInd*, Comm, JumpInComplete, IsCmdHeld, SetAppActive, MouseSteer, HitTest,
Char ctor / dtor, the maneuver bar, prefs and pause-menu functions, FindVoice, HudDrawPart) carry no FLUF patch; the
ScreenControl patches (0x5B2497, 0x5B254C, 0x5B264C, 0x5B2665) lie outside every signature.

### D. What tests must expect under the nightly
The A3 run (26 Oct 2026, both `[Libraries]` orders against the same game without FLUF: `docs\compatibility\README.md` FLUF)
confirmed these; a test that meets FLUF adapts so:
- **Loading**: `fluf/dacom_fix.dll` is the first `[Libraries]` entry; "FLUF loaded" = `FLUF.dll`, `dacom_fix.dll`,
  `freetype.dll`, `debugger.dll`. The first run asks "No ship classes" (answer OK: Cancel aborts) and its console takes the
  foreground: seed `fluf\FLUF.yml` with `logSinks: [File]`.
- **Keys and clicks**: USER_CANCEL is eaten while an escape-closeable FLUF window is open (skips and closes check that none
  is); keys do not reach the game while a FLUF text box has `WantTextInput` (FLvibed's hook still sees them first); clicks
  and pad A over any FLUF window are eaten (the Debug Window at (60, 60) by default: keep click tests away from it).
- **Screens**: `tap 99`, the hub and HUD 2's hub button open FLUF's ImGui nav map, the briefing shows it too; the NeuroNet
  Player Info button opens FLUF's Player Status (F8 stays vanilla); while the palette is open the maneuver bar is hidden and
  closing it re-shows the bar **even if HUD 2 had hidden it** (check HUD 2 after a palette open).
- **Data**: native buttons cannot be re-labelled (vt[0xA8], C: "setter unknown" lines); 6 of 10 server economy hooks are
  missing; FLSpew lines carry a `[timestamp] ` prefix; saves are plain text (tools accept both); lane travel uses default
  speeds (the lane-law signature breaks: compare a lane ride with the no-FLUF run). Comm subtitles are unchanged.

### E. The FLUF-awareness layer (A2: built, verified in game in both orders on 26 Oct 2026)
`core\fluf.*`; the user-facing behaviour: `docs\compatibility\README.md` "The FLUF-awareness layer"; result tables in the run's
`TABLE.md` (local evidence).
- **Detect**: `GetModuleHandleA("fluf.dll")` at the first frame; the version resource is always 1.0.0, so the **build id**
  decides: `FLUF.dll`'s PE `TimeDateStamp` 0x6AD1955A + `SizeOfImage` 0x1944D000 for nightly-2026-10-16 (2.0.0:
  0x69DD76EF / 0x5BB000); the capability exports (`?SetKeyBlocked@KeyManager@@...`, `?GetImGuiInterface@FlufClient@@...`)
  are only logged (FLUF's #141 may rename them); ImGui `GetVersion() == "1.92.7 WIP"`. An unknown build = co-residency
  only and one log line (fail closed).
- **Live state and rectangles**: FLUF exports Dear ImGui; after FLUF's frame (FLvibed's `CursorUpdate` hook returns after
  FLUF's handler) the window list is walked once per FLUF frame, "open" = begun this frame or the last
  (`LastFrameActive`). `DebugCheckVersionAndDataLayout` is deliberately not called (it asserts inside FLUF on a
  mismatch): each region is tied to the exports instead (io at context+48, io.Ctx, FrameCount, DisplaySize, each window's
  Ctx / Name / LastFrameActive). Offsets from the shipped headers at FLUF's pin (ImGuiContext IO 48, FrameCount 4, Windows
  5224, NavWindow 8236; ImGuiIO DisplaySize 8, WantTextInput 142, MousePos 180, Ctx 176; ImGuiWindow Name 4, Flags 12, Pos
  76, Size 84, SizeFull 92, TitleBarHeight 140, Active 245, Hidden 253, HasCloseButton 256, LastFrameActive 688,
  RootWindow 928). Served on the HUD bus (v5 `ReadFlufExtra`: names, input, focus, the close button).
- **"A FLUF window has the input"**: keys by `WantTextInput`, and while the palette is open, focused or not (the
  maintainer's rule, 26 Oct 2026: "much like a chat text box"); the mouse by FLUF's own rule over the rectangles; the pad
  on every window that takes input (FLUF's click rule, not `NoMouseInputs`; never the Debug Window or a toast). Admin
  palette commands open such windows (Move System, Adjust Cash ...); FLUF's Escape closes only its FlWindows, so the pad
  closes a command's window by its title bar's close button. Not `IsWindowFocused` (sticky, B).
- **Hotkeys**: FLUF claims USER_YES (19), USER_NO (18) (unbound by default), USER_CANCEL (15), the mouse buttons / wheel
  (conditional) and USER_NAV_MAP (99); FLvibed yields while `WantTextInput`; no rebind UI beyond `autopilot_key`.
- **Keep-outs**: HUD 2, Extended HUD 2's docked overlay, the prompt lane and the subtitles keep out of FLUF's windows; the
  uiskin plates are not moved. While FLUF's `NavMap` is open the pad drives it with the cursor and the prompt bar.
- **Fixes for FLUF's restore-style hooks** (3582c29, verified in game in both orders): the game module's original image
  read from its own file (`hk::OriginalAt` / `OriginalPointer` / `FindInModuleOriginal` / `VtableSlot`, only after a live
  read failed) gives the vt[0xA8] forwarding setter, `HookServerMethod` over FLUF's slots (10 of 10), `FindSlot` past
  FLUF's `VTableHook` pointers and the lane law behind FLUF's jump. Unit test `orig_image`; `fluf_windows` default 2.
- **Fonts**: under FLUF the game uses an in-memory `fonts.ini` with smaller sizes on monitors over 1400 px and substitutes
  missing faces (A), while `core\game\gamefont.cpp` reads the file on disk: text may differ from the no-FLUF baseline at 4K.

### F. Known issues
*FLUF's tracker (codeberg.org/TheStarport/FLUF/issues), read 26 Oct 2026: 35 open, 97 closed, no open pull request; the
newest closed activity predates the nightly, so those fixes are in it.* **Rule for tests: a symptom listed here is FLUF's,
recorded as "recorded conflict (FLUF #n)", not counted as FLvibed's failure, after checking it also happens without
FLvibed when cheap (the FLUF-only start).**

Open, with what it means for FLvibed:
- **Seen in this project's A3 run, not reported to FLUF's authors**: on unmodified vanilla 1.1 data the first start showed
  an endless chain of modal "ERROR" boxes ("header [system] value pos missing ..."): FLUF expects data it does not find.
- #111 (bug): Thorn scenes zoomed in at high resolutions; changing the resolution in FLUF's options misbehaves.
- **Steer clear**: #131 (the Game Settings screen re-implemented in ImGui) and #73 (character select / new character in
  ImGui): FLvibed's options page, New Game prompt and pad screens must not assume the vanilla screens there.
- #141 (de-friend FLUF): the exported C++ names E uses for version detection may change: build id first, capability next.
- #125 (CrashWalker into core) and #61 (a DX9 / 11 / Vulkan renderer module): another core hook on the `FrameUpdate` path,
  and a renderer that bypasses FLvibed's D3D8 vtable hooks; re-derive C for any new build.
- #45 (FLSpew may go to `fluf.log` only): tools that read FLSpew need `fluf.log` as a fallback in a later build.
- #106 (exe offsets: removable menu buttons 0x574634 / 0x5746CA / 0x574707 / 0x574744, frame-drop patches 0x42D7B8 /
  0x558A10 ...): candidate patches to keep out of FLvibed's signature windows.
- #63 (weapon group indicators: a new HUD element, to add to A2's keep-outs by name); #74 / #59 (Story Enhancements, off
  by default: the runbooks' story flow holds while it is not loaded).

Closed (fixed in the nightly) that a test could still meet, a recurrence being FLUF's: #109 (opening the nav map crashed,
`FLUF.dll!HudManager::OnUpdate`), #108 (docking in SP no longer saved), #105 (a crash loading M01's autosave in
`ResourceManager::CObjectFindDetour`), #132 / #95 (no hits after a reload), #107 (a crash on quit), #119 (FLUF closes its
windows on dock / launch / main menu: A2's keep-outs reset there), #93 / #92 (the 4K font rescale: text sizes differ from
the baseline at 4K), #117 (engine kill -> cruise server-side), #24 (adjustable lane speed: the lane-law signature, C).

Unmerged branches (not in the nightly): `ai` (42e60e9, 9 Oct 2026: every NPC behaviour hooked and reimplemented, Evade's
neighbours included: re-derive C before trusting FLvibed's AI reads under a build with it) and `haste/interpolation`
(multiplayer remote-object interpolation; FLvibed runs in multiplayer: `docs\design\multiplayer.md`).

## Findings

### 1. Status
*Verified 25 Oct 2026.* Home https://codeberg.org/TheStarport/FLUF (GitHub `TheStarport/FLUF` archived and migrated, 10
Nov 2025); "Freelancer Universal Framework"; GNU AGPL-3.0 (`LICENSE.md`): nothing of it enters FLvibed. 1,325 commits,
the last 627ea2c of 15 Oct 2026 (Lazrius, Aingar, Haste). Releases: 1.0.0 (6 Feb 2026), 2.0.0 stable (28 Mar 2026), then
nightlies, the newest nightly-2026-10-16-03-03 (the target build). Docs: the-starport.com/forums/docs/fluf (the same text
in the repository's `docs\content`); SDK: FLSDK on Codeberg. TheStarport's FLHook is archived (16 Jul 2026); FLHDE/FLHook
continues the server. Users: Discovery 5.3 ships a FLUF build of the 1.x layout (`discovery.md` 3.7); no other mod
confirmed [api, file, page].

### 2. What it is (from the source)
- A **client and server framework**: `FLUF.dll` (hooks, ImGui UI on D3D8 / OpenGL / D3D11 back ends, a command palette,
  infocard / territory / hardpoint / resource managers, a client-server channel) plus modules (`fluf\modules\*.dll`,
  chosen in `fluf\FLUF.yml`; 28 in the repository: autobuy, combat_ai, objective_tracker, qol_patcher, smooth_strafing,
  story_enhancements, ui_overhaul, ship_dealer_enhancements ...).
- **Install**: `dacom.ini [DACOM]` `dll_search_path = .\fluf` and `.\fluf\modules`; `[Libraries]` first `dacom_fix.dll`
  (turns `dacom.dll+0x2683`'s `LoadLibraryA` into `LoadLibraryExA` with those paths and calls `SetDefaultDllDirectories`,
  process-wide), **last `fluf/FLUF.dll`**; `FLUFBoot.dll` is an alternative loader. Needs the VS2026 x86 runtime.
- **Everything is installed in `FLUF.dll`'s DllMain**, so the `[Libraries]` order decides who hooks first. All addresses
  are hard-coded v1.1 VAs (no signatures); it also detours kernel32's `LoadLibrary*` / `FreeLibrary` and marks the version
  number (0x67ECB8) so FLUF clients and non-FLUF servers refuse each other.

### 3. The hook mechanism (FLSDK `include\Utils\Detour.hpp`, ae8c857)
`FunctionDetour<T>` writes `E9 rel32` over 5 bytes; `CallOriginalFunc()` restores the saved bytes, calls, and writes its
jump again (re-saving what it finds). `VTableHook` swaps vtable entries and **throws "Double hooking detected"** if an
entry already points outside its module. FLvibed's `hk::Detour` (`core\hook.cpp`) chains over a site that starts with
`E9`, and symbol resolution skips an `E9` at the hook offset, so a site FLUF took still resolves. With FLvibed first, every
FLUF call restores FLvibed's jump and both run; with FLUF first, FLUF's `UnDetour` writes the vanilla bytes over
FLvibed's jump and from the second call on only FLUF runs: **the reason for section 7's design** (both orders chain since
da1363f).

### 4. FLvibed's sites that FLUF touches (all `flexe.h` spans against every exe address in FLUF's sources)
`FunctionDetour` on FrameUpdate 0x5B2890, UiRender 0x59E300, CursorUpdate 0x41F150 (plus NOPs over the cursor draw,
outside FLvibed's signatures), WinKey 0x577850 (twice), HandleKey 0x576410, PlayArch 0x428680: chained in either order
since da1363f (section 7). UiControlRemove 0x59DC00: FLUF's patch at +9 lies inside FLvibed's signature, which wildcards
+9..+13, so it resolves in either order. The Evade update (Common.dll vtable slot 7): FLUF's `VTableHook`; FLvibed leaves
the slot to FLUF (its own dodges). D3D8 (`Direct3DCreate8`, `CreateDevice`, `Reset`) and server.dll function code: other
layers, they chain. Functions FLvibed only calls are unaffected. FLUF's ~100 byte patches elsewhere sit in no `flexe.h`
signature; they change values FLvibed reads at run time (max dock range Common+0x13F48C, chat counts), covered by "read
at run time, never assume".

### 5. Functional overlaps (no hook clash)
- FLUF's ImGui cursor follows the game's cursor state, which FLvibed's pad cursor drives (it draws its arrow at
  `exe::MouseX` / `MouseY`, section 7).
- `ui_overhaul` replaces the equipment dealer with an ImGui window: FLvibed's controller-first dealer (`ui_style` 1) will
  not find a vanilla dealer there. `objective_tracker`, `smooth_strafing`, `combat_ai`, `qol_patcher` overlap FLvibed
  behaviours (`starport.md` row 12).
- `setSaveDirectoryRelativeToExecutable` redirects `GetUserDataPath`: FLvibed already asks the game.
- `dacom_fix`'s `SetDefaultDllDirectories`: later bare-name `LoadLibrary` calls search only the application folder,
  System32 and the added paths; FLvibed's release build loads only system DLLs by name (an in-game item to confirm).
- FLvibed's `WinKey` hook sits in front of FLUF's and sees every key; FLUF withholds keys only from the game, only while
  `WantTextInput`. Open: FLUF over HD Edition's exe without its plugins (FLUF's fixed addresses against HD Edition's code
  edits: not checked).

### 7. The hook study and the co-residency design
*25 Oct 2026, FLvibed da1363f; read from the clone at upstream HEAD.*
- **No hook or event API usable from a foreign DLL**: FLUF's extension point is a FLUF *module* (a C++ class derived from
  `FlufModule`, loaded from `fluf\modules`, sharing FLUF's C++ ABI and dynamic CRT); FLvibed (static CRT, one DLL) would
  have to become one.
- **`FunctionDetour` restores and re-saves per call** (section 3): a jump written over FLUF's is erased by FLUF's first
  call; a jump written before FLUF's becomes FLUF's saved bytes and survives; FLUF's handler code is never rewritten.
  "FLvibed first" was only half working: called from `CallOriginalFunc`, FLvibed's hooks saw FLUF's code as the caller,
  so the controller counted every real key as injected and the subtitles lost comm and scene lines (they compare the
  caller with `exe::RetComm*` / `RetSceneSound`). FLUF's handlers jump to the game function (no call).
- **The design (`hk::Detour`, `core\hook.cpp`)**: follow a target's `E9` while it leads into restore-style code (`FLUF.dll`
  or a module importing it) and hook FLUF's handler there, moving its first whole instructions into the trampoline (a
  small x86-32 length decoder; rel32 / rel8 jumps relocated; jcc, loops, int3, far transfers, unknown 0F refused). A jump
  that leads elsewhere is chained as before. `hk::AdoptRestoreStyle` (each host, once, after its first frame) moves a hook
  FLUF wrapped later. The chain is the same in both orders: FLvibed, FLUF's handler, the game. Rejected: rewriting
  FLvibed's jump after every FLUF call, editing FLUF's detour objects on the heap, patching every caller.
- **Cursor**: FLUF's `CursorRenderDetour` reads the game's `0x616840` / `0x616844` / `0x616850` (= `exe::MouseX` / `MouseY` /
  `MouseButtons`, which the pad cursor drives) and draws the arrow named by `0x616858`; FLvibed's hidden cursor clears
  `exe::CurrentCursor` around FLUF's handler.
- **Evade**: FLUF's `EvadeBehaviorUpdate` keeps the vanilla player-ship path without the threat check (the crash FLvibed's
  guard exists for), and `VTableHook::Init` throws on a range patched before it: FLvibed never touches a slot another
  module owns (logged once); the autopilot uses its own dodges.
- **In game only**: each decoder refusal is logged with its bytes; FLUF's own direct `CallOriginalFunc` calls (its sounds)
  do not pass FLvibed's hook (not the game's lines).

### Sources
*Checked 25 Oct 2026; the issue tracker and HEAD 26 Oct 2026.*
https://codeberg.org/TheStarport/FLUF ; https://codeberg.org/api/v1/repos/TheStarport/FLUF (/commits, /releases,
/tags, /issues) ; https://codeberg.org/TheStarport/FLUF/releases ; https://codeberg.org/api/v1/repos/TheStarport/FLSDK ;
https://api.github.com/repos/TheStarport/FLUF ; /TheStarport/FLHook ; /TheStarport/FLHookSDK ; /FLHDE/FLHook ;
https://the-starport.com/forums/docs/fluf ; http://adoxa.altervista.org/freelancer/ . Source files: the clone at
627ea2c (verified equal to upstream HEAD via the API) and FLSDK ae8c857.
