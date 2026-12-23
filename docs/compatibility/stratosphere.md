# STRATOSPHERE v4.0 (a Freelancer mod editor) against FLvibed and the HUD Bench
Status: current
Checked against: FLvibed 547c26cd (23 Nov 2026; working tree clean at check)
Watch: core/host/events.cpp, core/hook.cpp, core/game/iserver.h, core/game/neuronet_probe.cpp, tools/bench/serve.cpp, tools/bench/classic/frame_verb.cpp, tools/bench/README.md, tools/bench/installs.tsv, core/flexe.h, core/host/fixes.cpp, docs/compatibility/README.md
Evidence: `research\third_party\stratosphere_v4.0\` (git-ignored; GPL-3.0; the sources of the release the maintainer brought: Electron 22.3.27 shell, app code in `resources\app\`, the game plugin `plugins\StratMissions\` with its C++ source and two built DLLs). Read only: nothing was run, built, installed or loaded; no node, no npm, no exe, no DLL.
Evidence (Frontierspace): `research\third_party\frontierspace_1.75.6\` (git-ignored; the maintainer's FL Mod Manager package of Frontierspace 1.75.6, 6,375 files, 858 MB: `Script.xml`, `Updates.txt`, `EXE\`, `DLLS\`, `JFLP\`, `DATA\`); read only, nothing run. One game-free check with FLvibed's own tool: `build\sigtool\sigtool.exe check <its Freelancer.exe> --scan` (reads the file).
Sources: the code (paths below); the web, fetched 23 Nov 2026 (URLs in section 9). No game was started (the no-games flag stands).
FL Mod Manager itself (how it installs, backs up and restores): a separate study, `docs\compatibility\flmm.md`. This note covers only how STRATOSPHERE and Frontierspace use it.

Short names used below: **app\\** = `research\third_party\stratosphere_v4.0\resources\app\`, **plug\\** =
`research\third_party\stratosphere_v4.0\plugins\StratMissions\`, **fs\\** = `research\third_party\frontierspace_1.75.6\`,
**HDE\\** = `Install\Freelancer HD Edition\` (0.7.1). "The bench" = FLvibed's HUD Bench (`tools\bench\`).

## What it means for FLvibed (first screen)

- **What it is.** A desktop editor for a Freelancer mod's data files (Electron 22, plain JavaScript, Windows 7+ x64),
  made by "Stratobrick and Team" (`app\credits.json:9`), the maintainers of the Frontierspace mod. Every feature edits
  the game's own files: INIs (text and binary), resource DLLs (names and infocards), saves, icons, `.page` layouts,
  `patches.ini`, `dacom.ini`. It draws nothing inside the game. The one thing it puts into the game is an optional
  plugin, **StratMissions** (hand-written missions), loaded from `EXE\dacom.ini` like FLvibed.
- **Its UI editor is a look-alike, not a renderer.** It shows the game's screens as HTML boxes and web fonts over a
  plain background, with positions from the files and from measurements of HD Edition at 1920 x 1080; it says so on
  every picture (`app\ui\uiedit.js:108-109`, `app\TOOL_INFO.md:373-375`). It *edits* the front-end `.page` layouts
  (drag, resize), `fonts.ini` / `rich_fonts.ini`, `dacom.ini` and `patches.ini`; it only *shows* `hud.ini`,
  `HudShift.ini` and `navbar.ini` (markers marked approximate). No flight or docked HUD is drawn as the game draws it.
  The bench is the opposite: it edits HUD 2 and draws the game's own HUD natively, proven pixel for pixel on vanilla
  1.1 and to 97 % on HD Edition. The two meet on **fonts, rich fonts and HudShift**, which
  the bench already draws natively from the install's files.
- **Its "baseline + mod folder" is a layered read, and the baseline does get written at play time.** Editing reads
  the mod folder first, then the base game (`app\STRATOSPHERE_core.js:1627-1638`), and saves only into the mod folder
  with backups. But **Play test / Copy into the game copy the mod's files into the base game folder** (backed up there,
  with an Undo; `app\ui\togame.js:140-164, 171-196`) and start that folder's `EXE\Freelancer.exe -w`
  (`app\main.js:210-221`, `togame.js:200`). The bench's install picker refuses a mod folder today (it needs
  `EXE\Freelancer.exe`: `tools\bench\serve.cpp:1243`).
- **FLvibed and StratMissions in one game: they should load and run together, with three snags found in the code
  (none run).** (1) Both patch the same 6 entries of content.dll's import table (mission objectives, mission
  messages, NeuroNet messages, job offers). FLvibed chains over whatever is there; StratMissions only patches an entry
  that still points at the game, so **if FLvibed patches first, StratMissions' hooks of those 6 never land**
  (`plug\src\main.cpp:784-793` vs `core\host\events.cpp:1467-1482`). (2) StratMissions calls the game's functions
  directly, so **FLvibed's hooks do not see its missions' objectives, ships, loot or offers**: HUD 2 and the
  autopilot may not know a StratMissions waypoint (FLvibed's re-read of the client's objective copy may catch it: not
  verified). (3) **A play test can put back an old `dacom.ini` without FLvibed's line** (the mod's copy is taken from
  the game when the plugin is installed and copied back as a "saved" file: `app\ui\plugins.js:156-171`,
  `togame.js:186-191`). FLvibed then simply does not load (fails safe, but surprising).
- **It is a Frontierspace tool.** Its makers maintain Frontierspace, it was built on Frontierspace 1.75.7 (their
  unreleased current version) installed by FL Mod Manager over HD Edition, and it knows FLMM's layout (`flmmbak`,
  `mods\1.75.6`) and writes FLMM packages, header only (section 2.1). Frontierspace 1.75.6 is itself an FLMM
  *overlay*: only the files it changes, over vanilla 1.1 or HD Edition (`fs\Updates.txt:49-52`).
- **Frontierspace beside FLvibed holds up in the files:** its exe passes all 370 signatures of the 17 Nov sigtool;
  of its 48 Freelancer.exe hex patches, 3 fall inside FLvibed signature windows and all 3 sit on bytes those
  signatures wildcard on purpose (`core\flexe.h:243, 640-641`). Its plugins are HD Edition's set minus FLSharp, Hail,
  console, libcurl, gls_workaround, plus FLPatch (section 2.4). Two catches: **activating it replaces `dacom.ini`,
  which drops FLvibed's line** if FLvibed was installed first, and **on a vanilla base HudShift loads only at each
  game load** (through `[Initial SP DLLs]`, not DACOM: section 2.2).
- **For the bench, Frontierspace is the first real "chosen install":** its own exe (a build `installs.tsv` does not
  know), its own HUD models (the Advanced widescreen HUD), 48 runtime exe patches by FLPatch, and a result that
  depends on the base (HD Edition's render chain, fonts and HudShift, or vanilla's). Of the three game-free needs, FLPatch's
  `patches.ini` in the exe reading and plugins that really load are done; overlay installs wait (section 2.3).
- **Decided (23 Nov 2026):** the bench runs standalone and as an embedded component of STRATOSPHERE (its developers' request), once it is complete. The first step is general and game-free: **the bench opens "a base game plus overlay folders" as an install** (a STRATOSPHERE project and an FLMM mod such as Frontierspace are two cases); then a documented command-line preview contract. Details: section 6.

## 1. What it is and how it works

### 1.1 Shape
- **Program.** Electron 22.3.27 (`stratosphere_v4.0\version`), the last Electron for Windows 7 (Chromium 108;
  electronjs.org, section 9). Built only as `win32-x64` (`app\build.js:1, 15`); the README says Windows 7, 10, 11
  64-bit (`stratosphere_v4.0\README.txt:4`). Nothing in the code targets macOS or Linux; starting the game, the
  `tasklist` check and the `.strat` file type are Windows-only (`app\main.js:203-205, 299`). The pasted "macOS, Linux"
  claim is not backed by this release.
- **Code layout.** One HTML page with classic scripts in one global scope: a DOM-free core (`STRATOSPHERE_core.js`:
  INI text and binary parser / writer, resource DLL reader and writer, FRC compiler, hashes, the layered mod loader)
  plus `core\*.js` models and `ui\*.js` views (`app\TOOL_INFO.md:48-105`). One configuration file
  (`STRATOSPHERE_CONFIG.js`, 64 KB) holds every category, column, formula and option (`TOOL_INFO.md:84`).
- **Design rules it states and follows:** byte-exact round trips (unedited lines written back unchanged; edits rewrite
  only the value), every write backed up to `<mod>\_STRATOSPHERE_backups\<time>\`, edits staged until Save, offline
  (`TOOL_INFO.md:214-269`). The one network call is the Project tab's issue viewer (GitHub API or an RSS feed, https
  only: `app\main.js:310-328`).
- **File access** goes through the main process and cannot leave a folder the user picked (`app\main.js:14-15,
  49-55`); the page runs sandboxed with context isolation (`main.js:363`).
- **History.** v1.0 on 26 Oct 2026, v2.0 (desktop app) 29 Oct, v3.x through 15 Nov, v4.0.0 on 17 Nov 2026
  (`TOOL_INFO.md:414-455`): about one major version a week. It was built for Frontierspace 1.75.7 and tested on HD
  Edition with Frontierspace (`TOOL_INFO.md:3-4, 336-337`). Its notes carry sections addressed to a future developer or
  AI assistant (`TOOL_INFO.md:9-10, 114`).

### 1.2 The baseline and the mod folder (read, write, package)
- **Two folders.** The *mod folder* (the one with `EXE` and `DATA`) is opened read-write; the *Base game folder* is
  attached read-only (`STRATOSPHERE_core.js:1481-1497`). A third, the *Compare folder*, is only for comparing.
- **Reading.** A DATA file comes from the mod folder, else from the base game at the same DATA path
  (`readLayered`, `STRATOSPHERE_core.js:1627-1638`); binary assets the same way, with unsaved edits first
  (`readAsset`, `:1500-1511`). The UI tab reads `EXE` files the same way (`app\core\uidata.js:104-111`). Each file
  remembers where it came from (`source = 'mod' | 'base game' | 'new'`).
- **Writing.** Save writes only changed files, into the mod folder, after a backup; a base-game file that was edited
  is written as a new copy into the mod folder (`TOOL_INFO.md:135-138, 251-254`). Binary INIs are saved as text INIs
  (`TOOL_INFO.md:208-210`).
- **A project** (Project tab, since v3.3) = `ModProject.strat` (JSON: name, `baseGameFolder`, `compareFolder`, issues
  URL, dates), `ModHistory.txt`, `ModResources.tree` in the mod folder (`app\ui\project.js:3-22`). "Start new project"
  makes an empty mod folder holding only `EXE\freelancer.ini` and the resource DLLs; everything else is read from the
  baseline until edited (`project.js:93, 117-123`). A `.strat` opened by double-click opens all three folders
  (`app\main.js:272-296`). An established mod can use its last release as the baseline: that is just the Base game
  folder pointing at it.
- **Packaging** (since v3.5): the mod folder compared file by file with the base game (or the Compare folder), plus
  unsaved edits, written as a `.zip` and / or an FL Mod Manager folder (`Script.xml`, `Updates.txt` from
  `ModHistory.txt`, the files in game layout) (`app\ui\package.js:1-14`, `app\main_package.js:1-13`).
- **Correction to the pasted description** ("never to the baseline"): true while editing; **not true at play time**.
  *Copy into the game* and both play-test buttons write the mod's changed files into the Base game folder, after
  backing the game's originals up to `<game>\_STRATOSPHERE_backups\to-game-<time>\` with a `copy.json` and an Undo
  (`app\ui\togame.js:3-9, 129-164`); *Play test* also writes unsaved edits into the game for the session and puts them
  back when the game closes (`TOOL_INFO.md:435`, `app\ui\playtest.js:237`). It refuses while Freelancer.exe runs
  (`togame.js:132`). So the baseline is the game the user plays, kept recoverable, not untouched.

### 1.3 How it starts the game
- `app:launchGame` spawns `<Base game folder>\EXE\Freelancer.exe` (only inside a folder the user opened), detached,
  with at most 8 filtered arguments, and tells the page when it exits (`app\main.js:207-221`). Default arguments `-w`
  (windowed; `togame.js:200, 209`). After exit it opens the newest FLSpew log (`togame.js:219-232`).
- *Play test* first builds one save, `STRATOSPHERE_play_test.fl`, in the Accts folder the game really uses (read from
  `EXE\flplusplus.ini` `save_folder_name` / `save_in_directory`: `app\main.js:245-255`), docked at the changed base or
  in space near the changed object, with the changed ship, equipment and cargo, money 1,000,000, rank 30, story "open"
  (`TOOL_INFO.md:435`, `app\STRATOSPHERE_CONFIG.js:684-689`).
- With FLvibed installed in that game: `-w` plus FLvibed's Display mode (Borderless, the default there) gives a borderless window
  over the monitor (`docs\compatibility\README.md:354-356`). The launch is a normal foreground start (`windowsHide:
  false`), not one of FLvibed's background test starts.

### 1.4 What it puts into the game
- **Data only, for almost everything:** the edited INIs, DLLs, icons, `.page` files and saves.
- **`EXE\patches.ini`** (the UI tab's *Exe patches*): FLPatch hex patches from the Starport's limit-breaking list
  (575 entries with their original bytes, `app\data\limit_breaking.js`; "Safe" = interface categories only,
  `app\core\uidata.js:301-322`), applied by FLPatch.dll when the game starts. FLvibed's signatures fail closed where a
  patch hits one (as with Frontierspace's FLPatch rows: `docs\compatibility\README.md:34-40`).
- **`EXE\dacom.ini`** (the UI tab's *Plugins*): lines turned on / off (commented), reordered, removed, added
  (`app\ui\uiedit.js:582-645`). A user can turn FLvibed's line off here like any other.
- **The female player** (Saves Editor): edits of `bodyparts.ini`, `costumes.ini`, NewCharacter and the save; "not yet
  confirmed in game" by its makers (`TOOL_INFO.md:371-372`). No code in the game.
- **StratMissions 0.12.1** ("test", `plugins\plugins.json:1-60`): the only code. Section 1.5.

### 1.5 StratMissions: how it loads, what it hooks
- **Two builds, one source** (C++17, llvm-mingw i686, imports only msvcrt and kernel32: `plug\README.md:9-18, 95-98`):
  `StratMissions.dll` for single player (`EXE\dacom.ini [Libraries]`, acts only while `pub::SinglePlayer()`:
  `plug\src\main.cpp:203-209`) and `StratMissionsServer.dll` for FLServer (`EXE\dacomsrv.ini`). Missions come from
  `DATA\MISSIONS\strat_missions.ini` (format: `plug\README.md:30-90`). It exports one function,
  `StratMissionsVersion()` (`main.cpp:1227-1228`).
- **Start.** `DllMain` opens `StratMissions.log`, reads `StratMissions.cfg`, refuses the wrong host, and starts a
  loader thread (`main.cpp:1209-1226`). The thread waits (100 ms steps, up to 10 minutes) for server.dll and
  common.dll, installs, waits for content.dll, then **every 0.1 s for the rest of the session** re-checks content.dll's
  import table (content.dll is reloaded by New game) (`main.cpp:1184-1207`).
- **The interface check** (0.12): every game function by its exported name (`plug\src\fl.cpp`), and every hooked
  vtable slot must hold the server.dll export of that `IServerImpl` method, else it logs why and stays off
  (`main.cpp:1137-1182`; `plugins.json:52-133` lists the slots, the exports and the content imports). Known builds:
  server.dll of 1.1 (stamp 0x3ECBB141, HD Edition's is byte-identical) and of retail 1.0 (`main.cpp:1124-1130`).
- **Hooks, kind 1: 12 slots of server.dll's `IServerImpl` vtable** (offsets as FLHook's): Update 0x2C, BaseEnter
  0x8C, LocationEnter 0x94, PopUpDialog 0x128, DisConnect 0x40, CharacterSelect 0x50, TractorObjects 0x14,
  SPObjUpdate 0xD0, MissionResponse 0xAC, GFObjSelect 0xA4, PlayerLaunch 0xC0, BaseExit 0x90 (`main.cpp:1153-1166`),
  each written with `VirtualProtect` and calling the previous pointer (`main.cpp:779-782, 1180`). It *calls* slot 0x120
  RequestBestPath for lane routes (`main.cpp:264-276`). With `replace_rumor = true` (default) it does **not** pass a
  MissionResponse on when its own offer replaces an NPC's talk (`main.cpp:755-763`).
- **Hooks, kind 2: content.dll's import table** (its calls into server.dll), `HookContentIat` (`main.cpp:1102-1123`).
  Always (with the default cfg): CharacterBehaviorCreate, MissionVendorOfferCreate, ReportWhyMissionVendorEmpty,
  CharacterCreate. With `probe_job_board = true` (the default in the shipped cfg, `plug\StratMissions.cfg:6-7`) also
  CharacterSetBehavior, SetMsnID, SetMissionObjectives, SetMissionObjectiveState, MissionVendorAcceptance,
  MissionVendorOfferDestroy, DisplayMissionMessage, ReturnBestPath, SendNNMessage, MarkObj. **The matching rule:** an
  entry is patched only when it holds the server.dll export's own address (`main.cpp:784-793`).
- **What it calls directly** (server.dll / common.dll exports, `plugins.json:73-115`): SpaceObj Create / CreateLoot /
  Destroy, Player AdjustCash / PopUpDialog / MarkObj / SetMissionObjectives / DisplayMissionMessage, Reputation, AI
  SubmitState, GF MissionVendorOfferCreate and others. It also writes one undocumented word of a bar character's
  description (+0x4C, the briefcase flag) when `briefcase = true` (off by default; `main.cpp:807-824`,
  `StratMissions.cfg:29-32`).
- **Freelancer.exe:** nothing; no byte of the exe is patched, no detour. **Saves:** nothing written
  (`plug\README.md:26`).
- **Not verified:** that the two shipped DLLs are built from this source (not rebuilt here, not compared).

### 1.6 FLvibed and StratMissions (and HD Edition's plugins) in one game
| Where | StratMissions | FLvibed | Result (read from the code, not run) |
|---|---|---|---|
| Freelancer.exe code | nothing | detours and data reads at its signatures (`core\flexe.h`) | no overlap |
| server.dll `IServerImpl` vtable | 12 slots patched, chained (`main.cpp:1153-1180`) | product code calls slots, patches none; only the test-only `nnprobe` chains MissionResponse / PopUpDialog (`core\game\neuronet_probe.cpp:1-3, 1133-1141`) | compatible: both chain, either order. StratMissions' check keeps a slot another plugin already took (`main.cpp:1133-1143`) |
| content.dll imports of server.dll | up to 14 entries, only where the entry is still the game's (`main.cpp:784-793`), re-checked every 0.1 s from its own thread | 16 entries (`core\host\events.cpp:1444-1466`), by name, chaining over whatever is there (`core\hook.cpp:1237-1283`), re-checked every 1 s from the game's frame (`events.cpp:1488-1496`) | **6 shared**: SetMissionObjectives, SetMissionObjectiveState, DisplayMissionMessage, SendNNMessage, MissionVendorOfferCreate, MissionVendorOfferDestroy. StratMissions first (likely: 0.1 s against 1 s): FLvibed -> StratMissions -> game, both work. FLvibed first (possible after each content.dll reload): StratMissions' 6 never land; its job-board numbering (`g_vanillaSlots`, `main.cpp:616, 642, 710, 770`) and probes go blind. A lost write is also possible in theory (two threads, no lock) |
| StratMissions' own calls (objectives, ship and loot spawns, offers) | go straight to server.dll | FLvibed sees mission state through content.dll's imports (`events.cpp:596`, `:861-873` the spawns) | FLvibed misses them; its objective re-read from the client's copy (`core\game\events.h:66-68`) may still pick the objective up: **not verified**. Effect: HUD 2's objective text, the autopilot's waypoint and FLvibed's mission ship list may not follow a StratMissions mission |
| `EXE\dacom.ini` | the plugin's line written into the mod's copy, which is taken from the game's when the mod has none (`plugins.js:156-171`) | its line in the game's dacom.ini (setup) | a later play test copies the mod's (older) dacom.ini into the game as a saved file (`togame.js:186-191`): FLvibed's line can vanish (backed up, Undo). Fails safe |
| HD Edition's plugins | none touched; FLHook on a server chains the same vtable as StratMissionsServer | FLvibed's server plugin is an FLHook plugin (`server\flhook\`) | compatible by design (all chain) |

## 2. Frontierspace and FL Mod Manager
The chain the maintainer drew: Freelancer 1.1 -> (directly, or through HD Edition) -> FL Mod Manager 2.0 -> Frontierspace.
How FLMM itself works (activation, `flmmbak`, script operations): `docs\compatibility\flmm.md`.

### 2.1 How STRATOSPHERE is tied to Frontierspace and FLMM
- **Same makers.** Frontierspace 1.75.6's script names "Mace (original); stratobrick & team (current)"
  (`fs\Script.xml:6-8`); STRATOSPHERE credits "Stratobrick and Team" with "Frontierspace post 1.75 updates"
  (`app\STRATOSPHERE_CONFIG.js:859-860`).
- **Built on Frontierspace.** "Built for the 1.75.7 mod, but it works with any Freelancer folder"
  (`app\TOOL_INFO.md:3-4`); its core checks use 1.75.7 values (`TOOL_INFO.md:336`); its tests ran on
  "`Documents\MEGA\1.75.7` (alone and with `C:\Games\Freelancer HD Edition` as base game)" and on "`C:\Games\Freelancer HD
  Edition` (HDE + Frontierspace)" (`TOOL_INFO.md:336-337`). 1.75.7 is newer than any public release found (the
  `stratobrick` repositories stop at 1.75.4 / 1.75.6). So the intended **baseline is a game with Frontierspace
  installed by FLMM** (or the 1.75.7 folder itself as the mod with HD Edition as the base game).
- **What it knows of Frontierspace:** a marker (`EXE\frontier.dll` = "Frontierspace (1.75.x)",
  `STRATOSPHERE_CONFIG.js:731`); 1.75.7's open single-player start (M13, Mission_13 / 41: `STRATOSPHERE_CONFIG.js:778,
  793`); the costume options of the FLMM script as outfit presets (`STRATOSPHERE_CONFIG.js:743`); the text check that
  finds the 11 HD Edition control names `frontier.dll` replaces in resource slot 7 (`TOOL_INFO.md:439`; see 2.2).
- **What it knows of FLMM:** the package folder layout `mods\1.75.6` is opened like a mod root (`TOOL_INFO.md:447`);
  `flmmbak\<mod>\` is read for the base game's original `freelancer.ini` (`app\core\uidata.js:160-168`, shown in the
  UI tab: `app\ui\uiedit.js:575`) and listed as "mods (FLMM)" (`STRATOSPHERE_CONFIG.js:733`); *Copy into the game*
  warns that FLMM does not know about its copies (`app\ui\togame.js:105`).
- **What it writes for FLMM:** *Export mod package* makes a folder FLMM can activate: `<name>\Script.xml` with the
  **header only** (name, version, author, description: "as ... `mods\1.75.6\Script.xml` without its `<options>` /
  `<data>`"), `Updates.txt` (changelog = `ModHistory.txt` + the file list), the changed files in game layout
  (`app\ui\package.js:1-14, 106-125`). So an exported package has no install options and no section edits: FLMM just
  copies its files.
- **What it does not do:** it never applies an FLMM script's `<options>` / `<data>` operations (no code reads them;
  only the costume list is copied as presets). Opening the raw package folder shows the files *before* FLMM's option
  edits (1.75.6's 53 `sectionreplace` operations on `m13.ini` and `costumes.ini`, `fs\Script.xml`); opening the
  activated game shows them after.

### 2.2 What the 1.75.6 package is, and Frontierspace on vanilla against on HD Edition
- **An overlay**: only the files the mod changes, "compatible with Vanilla and Freelancer: HD Edition" (`fs\Updates.txt:49-52`).
  It carries its own `EXE\Freelancer.exe` (2,220,544 bytes, SHA-1 d58b4707585481c36c2034a8f39e8cb8476acb04: the HD Edition
  0.6 class, `docs\compatibility\README.md`), `Common.dll`, `Server.dll`, `DLLS\BIN\Content.dll`, the resource DLLs, `dacom.ini`,
  `freelancer.ini`, `patches.ini` with `FLPatch.dll` (85 rows, 48 in Freelancer.exe), the HUD plugins, `jflp.dll`; **no**
  `DATA\FONTS`, `hud.ini`, `navbar.ini`, `keymap.ini`, render wrapper or `EXE\HudShift.dll`.
- **Its HUD differs from classic**: the Advanced widescreen HUD mod (Jeider and Whiskas T-Mech) replaces
  `hud_shipinfo.cmp`, `hud_target.cmp`, `HUD_weaponsgroup1-3.3db` and the nav map model; `interface.generic.vms` is HD
  Edition's byte for byte. adoxa's HUD plugins load from `dacom.ini` (HudStatus, HudTarget, HudFacility and TurretZoom
  byte-identical to HD Edition 0.7.1's; HudWeaponGroups, HUDless, Zone, flplusplus older builds: MD5, 23 Nov). Its exe
  patches change what is on screen too (solid gauges 0x1D7E50, list refresh times, distances, no speed display limit,
  the main menu's click areas, no screen shake: `fs\EXE\patches.ini`).
- **On HD Edition** (FLMM copies the package over 0.7.1): the package's exe, Common, Server, Content and `dacom.ini`
  replace HD Edition's; that `dacom.ini` lists no FLSharp, Hail, console, libcurl, gls_workaround and, if FLvibed was
  installed before, **no FLvibed**. HD Edition's render chain, fonts, `hud.ini`, `navbar.ini`, `keymap.ini` and its
  `EXE\HudShift.dll` stay, the latter reading Frontierspace's `HudShift.ini` (20 groups against 24). Resource slot 7 holds
  `frontier.dll` where HD Edition has `Controls.dll`, so `keymap.ini` names 11 controls with Frontierspace's texts.
- **On vanilla 1.1**: the package's exe replaces the SafeDisc one; Direct3D 8, fonts and the interface ini are vanilla's.
  HudShift (the package's own 2.1.0.1 build in `DLLS\BIN`) is not on DACOM's path (`fl-client-errors.log:1`: "unable to
  find dll 'HudShift.dll'") but loads at each single-player game load through `[Initial SP DLLs]` (`fs\EXE\freelancer.ini:40-54`;
  the decomp's `docs\ini\server.md`; HudShift's readme: "applied every time a game is loaded"). Not seen on screen.
- **So "Frontierspace" is two games on screen**: on HD Edition dxwrapper's picture, HD Edition's fonts and HudShift build
  (once at start); on vanilla the system's Direct3D 8, vanilla fonts and the package's HudShift (at each game load).
  `flbench install` reports both HudShift routes (`tools\bench\classic\runtime.h`).

### 2.3 Frontierspace as an install for the bench
1. **The install**: an FLMM-activated game is a full folder, which `flbench install` accepts; its exe needs its row in
   `tools\bench\installs.tsv` (SHA-1 above). The raw package needs the overlay install (section 6 (a)).
2. **Plugins that really load: done** (23 Nov 2026): a plugin counts only when the game finds it on one of its routes
   (DACOM's path; `[Initial SP DLLs]` with its `path`) and finds what it imports; else "listed, not loaded" with the reason.
3. **FLPatch's runtime patches: done**: when FLPatch loads, the bench's exe reading (`model.cpp` `ExeDword`) holds
   `patches.ini`'s Freelancer.exe rows as FLPatch writes them; other modules' rows are counted, not read.
4. **The models and plugin draws**: the native drawer takes the install's own models and materials, so the Advanced HUD
   draws as it is; positions and the plugins' controls come from a capture of that install (games, after the flag).
   HudWeaponGroups, HUDless and Zone are other builds than HD Edition's and need Frontierspace's own proof set; HD Edition
   and vanilla bases need one each (the install key covers the base).

### 2.4 FLvibed beside Frontierspace
- **Already flown** (6 Nov 2026, 10 launches, the tester's full zip, instance `frontierspace`): all symbols of the day
  held, HUD 2 ran, the dock range and the throttle fix came out of it (`docs\compatibility\README.md` 7).
- **Re-checked 23 Nov, game-free, on the 1.75.6 FLMM package's exe:** sigtool (built 17 Nov) "370 right, 0 wrong,
  0 unresolved", all at the 1.1 addresses. Every one of today's 410 `core\flexe.h` entries' signature windows against
  the 48 Freelancer.exe rows of `patches.ini` (script in this session's scratch, not kept): **3 rows meet a window,
  all on wildcarded bytes, by design** - 0x480499 and 0x482E95 "Removes the level requirements" (`EB`) inside
  DealerLevelGateBuy / DealerLevelGateShow, whose jump bytes are wildcards "so every form resolves"
  (`core\flexe.h:640-641`), and 0x5ACF6A, the IPv6 filter (13 bytes), inside LanHostFilter, wildcarded, where FLvibed
  writes its fix only over vanilla's own bytes (`core\flexe.h:243`, `core\host\fixes.cpp:13-25`). Rows in Common,
  Content and Server (37) change values FLvibed reads from the game at run time (lane speed: `docs\compatibility\README.md:84`;
  dock range: `space::DockRange()`, `docs\compatibility\README.md:42`); saves without encryption pass FLvibed's save reader
  (`tools\test\flsave.js:1-4`). FLPatch's own three load hooks are clear of FLvibed's (`docs\compatibility\README.md:37`).
- **`dacom.ini` plugins:** Frontierspace's list is HD Edition 0.7.1's minus FLSharp, Hail, console, libcurl,
  gls_workaround, plus FLPatch; FLvibed's notes on each shared plugin hold (`docs\compatibility\README.md:48-68`).
  FLvibed already reads HUDless and HudStatus (7 and 2 source files name them); `frontier.dll` is a resource DLL
  (read like any slot); FLPatch, MultiIntro and HudWeaponGroups appear nowhere in FLvibed's code (grep 23 Nov), and
  need not: they patch or draw nothing FLvibed signs. Without FLSharp, FLSharp's fixes are absent; FLvibed does not
  depend on them (it ran without them on 6 Nov).
- **The three catches:** (1) activating Frontierspace with FLMM replaces `dacom.ini`: install FLvibed **after** it
  (and again after any reactivation); a setup check could say so. (2) `patches.ini` row 0x1B16CC = 1 is exclusive
  fullscreen though its comment says windowed (`docs\compatibility\README.md:36`): a test start must guard it
  (`Assert-FLNoFullscreen` does). (3) Slot 7: FLvibed shows control names the game shows, so under HD Edition +
  Frontierspace the 11 clashing names are wrong in FLvibed too (it reads text through the game's own slots; not
  checked on screen).

## 3. The UI editor in depth (the "UI" tab, since v3.4)
- **Reads** (`app\core\uidata.js:96-188`) the interface ini (`hud.ini`, `HudShift.ini`, `navbar.ini`, `keymap.ini` ...),
  `fonts.ini`, `rich_fonts.ini`, `dacom.ini`, `patches.ini`, the plugins' ini, every `INTERFACE\INTRO\*.page`, the TTF
  fonts and intro images, the resource DLLs. **Not** the interface models (`.cmp` / `.3db`, `.vms`), `cameras.ini` or the
  exe's own positions: "The window models (.cmp) are not rendered yet" (`TOOL_INFO.md:373-374`).
- **Edits** `.page` widgets (one per line, `<type> <name> <x> <y> <w> <h>`, screen-height units from the centre; only
  changed numbers rewritten in the file's own style: `uidata.js:7-90`; the game loads these five front-end pages, the
  decomp's `menu_enter_state.cpp:90-94`), fonts and rich-font styles, the `dacom.ini` list, patches, and control names
  that point into another resource slot (Frontierspace's slot 7). **Shows only**: the main menu and Options (measured on
  HD Edition at 1920 x 1080, scaled by height), New game, `hud.ini` and `navbar.ini` positions as dots ("approximate"),
  HudShift as a table, a dealer view of any item.
- **Previews** as HTML boxes in a stage of the chosen aspect ratio with the game's fonts as web fonts; every picture says
  "Simulation: positions from the files ...; frames and fonts are look-alikes" (`uiedit.js:102-148`). No Direct3D, no game
  code, no live state, no HudShift arithmetic. It marks HD Edition by FLSharp.dll / HudShift.dll / dgVoodoo.conf (outdated:
  0.7.1 uses dxwrapper) and does not know FLvibed.

| | STRATOSPHERE UI tab | HUD Bench |
|---|---|---|
| Purpose | edit the classic UI's data files | design and judge HUD 2; draw the game's own HUD 1:1; catch in-game bugs |
| Front-end `.page` screens, main menu, Options | edits / look-alike preview | not drawn |
| Flight HUD (classic) | `hud.ini` dots, approximate | native drawer from the install's models, fonts, HudShift; proven on vanilla 1.1, 97 % on HD Edition |
| Docked screens (classic) | nav bar dots, dealer card | whole frames from the engine's records, proven 180 / 180 at two sizes |
| HUD 2 | unknown to it | its home |
| Fonts / rich fonts | editable, web-font samples | the game's own text recipe, proven pixel-equal |
| Install | mod folder over a base game folder | one full game folder with `EXE\Freelancer.exe` |

## 4. The other features, briefly: use and overlap
| Feature | What it does (code) | For FLvibed |
|---|---|---|
| Error scanner | ~107 KB of rules (`app\core\scanner.js`; FLScan II rules, base requirements, rumors) with fixes | useful to check a test install or a mod before a run; no overlap (FLvibed checks code addresses, not data) |
| FLSpew processor | parses FLSpew / fl-client-errors / FLServer logs, a 55-entry knowledge base, 130 Starport crash offsets (`app\core\flspew.js`, GPL-3 data with authors) | the crash offset list could name crash sites in FLvibed's fault reports (GPL-3 data, attribution kept); FLvibed's own log is `FLController.log` |
| Hash lookup | CreateID, faction id, base-room id, model CRC, both ways (`TOOL_INFO.md:40-41, 182-185`) | overlaps FLvibed's `tools\test\flhash.ps1`; a second opinion only |
| Save editor | FLS1 decode / encode, byte-exact `[Player]` edits, dock-at / space-at, job board check (`app\core\saves.js`, `TOOL_INFO.md:419`) | could make test scene saves by hand; overlaps `tools\test\flsave.js` (read-only) and the harness's saves (`docs\game\missions\SAVES.md`) |
| Infocards / names | resource DLL rewrite (whole `.rsrc` rebuilt), FRC round trip of all 24,209 1.75.7 texts (`TOOL_INFO.md:186-203`) | FLvibed reads texts from the same DLLs (`core\text.cpp`); a mod edited here changes what HUD 2 and the subtitles' speaker names show, as intended |
| Custom missions | StratMissions (section 1.5) | the only runtime overlap (section 1.6) |

## 5. Who makes it, where it lives
- **Makers:** "Stratobrick and Team" (`app\credits.json:9`), the maintainers of Frontierspace; the GitHub account
  `stratobrick` holds two Frontierspace repositories and no STRATOSPHERE one (GitHub API, 23 Nov 2026).
- **Where it lives:** no public repository or listing; releases are shared by a MEGA link (`TOOL_INFO.md:418-420`; the
  developers' folder reached the maintainer on 23 Nov 2026), the source inside every release (`README.txt:13`).
- **Release state:** v4.0.0 of 17 Nov 2026, GPL-3.0-only since v4.0 (`app\package.json`); StratMissions 0.12.1 "test"; its
  own tests are not shipped (`TOOL_INFO.md:97-100`).
- **Extension points:** no app plugin API: the configuration file (`STRATOSPHERE_CONFIG.js`), the game plugin manifest
  `plugins\plugins.json`, the project file `.strat` (JSON) and the source. A bridge to the bench needs a change in their
  `main.js` (it spawns no program but Freelancer.exe, `reg` and `tasklist`).
- **Contact:** the Frontierspace Discord named in the mod's FLMM script (`fs\Script.xml:17`); the developers have since
  written to the maintainer themselves (23 Nov 2026).

## 6. The bench and STRATOSPHERE: decided, and the options behind it
**Decided (the maintainer, 23 Nov 2026):** the bench is built **to run both standalone and as an embedded component of
STRATOSPHERE**, at its developers' request; until the bench is complete it goes nowhere. Legally both are GPL-3.0
(STRATOSPHERE GPL-3.0-only), so code may move either way with notices kept; a command-line or file bridge keeps them
separate programs (GNU GPL FAQ, section 9).

What the embedding builds on, in order:
- **(a) A base folder plus overlay folders as one install**, game-free and general: the bench composes a throw-away copy
  (base, then the overlay's files, mapping its `DATA` by its `freelancer.ini` `data path`, skipping
  `_STRATOSPHERE_backups`, `.strat`, `ModHistory.txt`, `ModResources.tree` as `togame.js:13` does; a `.strat` names the
  pair: `app\main.js:275-284`), the way `flbench prove` already copies installs; the install key covers both folders.
  Fail closed: an overlay without `EXE\freelancer.ini` or a base without `EXE\Freelancer.exe` is refused; "unsaved edits
  in STRATOSPHERE are not on disk" is said. The same composition reads an FLMM package such as Frontierspace 1.75.6 (FLMM's
  script options are not applied by a copy: said; `docs\compatibility\flmm.md`), with FLPatch's `patches.ini` applied to
  the exe reading and a plugin counted only when its DLL is on DACOM's path (section 2.3). A bench unit after the takeover.
- **(b) The preview contract**: input = install (or base + overlay), screen size, state or capture, edits; output = a
  picture and its stamp (Proven / Not proven / Preview), from what `flbench classic frame --install ... --cap ... [--from]
  [--size] [--out] [--edits]` takes (`tools\bench\classic\frame_verb.cpp`) and the window's links; a local program call
  suits their "offline, no external libraries" rule (`TOOL_INFO.md:228`). The bench's references hold game art and stay
  private, so their users need a capture of their own install. A front-end unit (main menu, Options, the `.page` screens)
  serves their most-edited screens.
- **(c) Shared formats**: for the classic UI the game's own files (`.page`, `fonts.ini`, `rich_fonts.ini`, `HudShift.ini`,
  `hud.ini`), kept byte-exact by both; HUD 2's flat layout file (`tools\bench\variants\example.layout.json`, names from
  `flbench layout-names`) documented as a public format only after the flight HUD overhaul.
- **(d) A merge of the code bases** (the bench inside Electron, or STRATOSPHERE's JavaScript in FLvibed's tree): not done;
  embedding through (b) keeps two stacks and two release rhythms apart.
- **(e) FLvibed and StratMissions in one game**: the shared content.dll entries and the dacom.ini snag (sections 1.6, 2.4)
  belong in `docs\compatibility\README.md`; once games are allowed, a test with both DLLs in both load orders (a StratMissions
  mission flown, FLvibed's objective text and waypoint checked, both logs read for "hooked" lines). Optional, theirs:
  match imports by name (as FLvibed's `hk::ImportSlot` does) so their hook chains over another plugin's.

Open for the maintainer: which Frontierspace the bench shows first (on HD Edition or on the original game: they look
different); whether FLvibed's setup should warn when FLMM's activation puts back a plugin list without it, or a line in
the instructions ("install FLvibed after the mod") is enough; whether the bench should draw the game's menus.

## 9. Sources
*Fetched 23 Nov 2026 unless marked.*
- GNU GPL FAQ (aggregation; pipes, sockets, command lines; plug-ins): https://www.gnu.org/licenses/gpl-faq.en.html#MereAggregation
- FLHook (GPL-3.0, archived 16 Jul 2026, work moved to FLUF): https://github.com/fl-devs/FLHook
- Freelancer: HD Edition (lists Frontierspace as compatible): https://github.com/FLHDE/freelancer-hd-edition
- The Starport's tools directory (no STRATOSPHERE): https://the-starport.com/forums/topic/6106/freelancer-tools-directory
- stratobrick's Frontierspace repository: https://github.com/stratobrick/Frontierspace-1.75.4-OLD ; the account through
  the GitHub API (`gh api users/stratobrick`, `.../repos`)
- Librelancer (its own engine; LancerEdit; InterfaceEdit edits Librelancer's own XML UI, read in
  `research\repos\Librelancer\src\Editor\InterfaceEdit\Project.cs:79-128`): https://librelancer.net/
- FLPatch (BC46; MIT; archived 18 Jun 2024; `patches.ini` rows = module, hex file offset, type, value, applied while the
  game runs, so values read earlier stay unpatched; the author calls the method "too unreliable"):
  https://github.com/BC46/FLPatch
- Not reachable: adoxa's site (expired certificate; HudShift is cited from `docs\game\README.md` and the bench's
  `classic\layout.*` instead), ModDB downloads, FLAtlas and the Advanced widescreen HUD pages (403; the HUD mod is
  described from `fs\Updates.txt:59-61` and its files only).

## 10. Not verified, and not found
- **No game was run** (the no-games flag): every runtime statement about StratMissions next to FLvibed (sections
  1.5-1.6, 6e) is read from the code; the race's outcome, whether FLvibed's objective re-read picks up StratMissions
  objectives, and the dacom.ini copy-back were not seen happening.
- The shipped StratMissions DLLs were not compared with their source (not built here).
- STRATOSPHERE was not run: the UI tab's look, the accuracy of its measured main-menu positions, and its `.page`
  coordinate rule were not checked against the game (the rule is consistent with the decomp's page loading; positions
  not compared).
- No public home of STRATOSPHERE was found (repository, forum thread); the makers' identity rests on `credits.json`,
  the Frontierspace script's author line and the Frontierspace link; macOS / Linux support is not in this release.
- Its own test suite (`tests\`) is not in the release, so its "tested" statements were not checked.
- Frontierspace: the HUD's look was not seen (no game, no pictures here); the plugins' on-screen roles are from their
  names, FLvibed's notes and the HD Edition proofs, not from their sources; "HudShift loads on vanilla through
  `[Initial SP DLLs]`" (corrected 23 Nov 2026) rests on the package's `freelancer.ini`, Server.dll's loader as the
  decomp documents it and HudShift's own source and readme, not on a frame seen in flight; the slot-7 control names in FLvibed were not looked
  at on screen. The patch overlap was computed from the v1.1 addresses (sigtool found every symbol there on this exe)
  by a throw-away script; sigtool itself is the 17 Nov build (370 symbols), so the 40 newer entries rest on the script
  alone.
