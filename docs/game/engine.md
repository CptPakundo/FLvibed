# The engine: process, frame, rendering device, display

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Signatures*: Code · Data · Resolution · Fail closed · Signatures · Checks · The game's DLLs
- *Plugin loading*: The render chain under the interface
- *The crash filter*
- *Frame / game state*
- *Focus and running in the background*: The frame runs only while the byte AppActive 0x610865 is set · Activation at start · DLLs come and go during a game
- *The silent engine: the game hidden, held and stepped*: The window is never needed on screen · Sound · Held between frames · Any size, no grab, no restart · The interface's draw calls · Stepped, the docked transitions are the game's own,... · Model files · The random numbers in flight
- *Direct3D 8*
- *HD Edition*
- *Movies*
- *Display modes, resolution and DPI*: Where the settings live · Resolution · Window mode is baked into Freelancer.exe · Game facts · DPI · A DPI-unaware game process · Verified [game] · Subtitles across modes [game] · Everything scales with the height, nothing with the width · Flight since 21 Oct 2026: the top panel · Flight band · The docking letterbox · Letterbox bars are 0.140 H each at every aspect ratio · Cutscenes: only the subtitles · Death keeps the ship's id · Test instances · Device Reset · With no grab, sizes change freely · Window mode path [game] · Every mode change goes through SetupScreen 0x4249C0 · FLvibed's borderless · The interface's fit [game] · cameras.ini puts the angle back at every entry to space · The 3D views' angle [game] · Why the room camera keeps its 4:3 angle · Verified in game

## Signatures
*How FLvibed uses these addresses; 17 Oct 2026.*
FLvibed never trusts a fixed address. Every Freelancer.exe address it hooks, calls, reads or compares is a symbol
in `core\flexe.h`: name, kind, v1.1 address, signature (hex bytes, `??` = any byte) and the offset of the address
in it (`hk::Sym`, `core\hook.h`).
- **Code** (detour targets, called functions, button-class handlers, return addresses of known callers): the
  address is `off` bytes into the signature. Function entries start their signature at the entry, so the fast path
  checks exactly the bytes a detour steals.
- **Data** (globals, camera objects, vtables): the signature is an instruction that references the global; the
  value is read from its operand (`off` = the operand). The death camera is only referenced at +4 (its rotation,
  `CamDeathRotation`); some cameras (cockpit, chase, turret, reverse, static) have no immediate reference at all.
- **Resolution** (once per module part at startup, `exe::ResolveAll`, ~0.1 ms): the signature must match at the
  v1.1 location (data: and the operand must hold the v1.1 address). A detour JMP already at a code address counts
  as matching: its 5 bytes and up to 3 padding NOPs are skipped (other plugins, or FLvibed's own host when a logic
  part resolves). Otherwise the signature is searched in `.text` (~65 ms for the whole table) and must match
  exactly once; a data operand must point into the image.
- **Fail closed**: an unresolved symbol refuses its use (`hk::Detour` installs nothing, `hk::Call` returns R(),
  `Mem` reads zero and drops writes, `.is()` is false); the module log names the symbol and the feature that stays
  off (`Hook Comm (v1.1 0x4CE000) NOT installed: signature mismatch - comm subtitles off`). Groups that only make
  sense together are gated together (room character ctor + dtor, the waypoint functions, the mouse-flight
  globals of the steering override, the key-state globals of FireCommand).
- **Signatures** come from `build\sigtool\sigtool.exe gen <exe> code <va> [stolen bytes] | data <va>` (`build.cmd
  sigtool`): bytes that look like addresses (a value inside the image, the rel32 of E8 / E9 / 0F 8x) become
  wildcards, so a relinked build still matches; the shortest window with at least 12 literal bytes that is unique in
  `.text` wins; code signatures stay unique with their first 8 bytes ignored (a foreign JMP there), data signatures
  avoid the first 8 bytes of every code symbol already in the table (FLvibed's own detours overwrite them: add a new
  detour's code symbol and rebuild sigtool BEFORE generating data symbols inside that function - 30 Oct 2026, FpsCapF;
  `sigtool check` now fails a data / inner-offset signature over any detour candidate's first 10 bytes,
  HOOK-OVERLAP), code signatures stop before
  the next code symbol's entry. **Since 29 Oct 2026 `sigtool gen` writes the alignment padding as wildcards** (a
  NOP / INT3 run, or filler right after `ret` / `ret n` / `jmp`), so a signature may cross it without depending on it,
  and `sigtool check` fails on any table signature that holds padding as literals (`tools\test\drift_check.ps1`
  "signatures"); the 28 that did (research C1) were re-cut: 211 / 211 on HDE 0.7.1, upstream HDE, vanilla 1.1 and
  Discovery's hotfix exe, also `--scan --shift 16 --hooked`. One single literal NOP stays in `PendingLoadId` (between a
  jump table and code; wildcarding it leaves 11 literal bytes, under the 12 minimum).
  **Never span the alignment padding between functions** (25 Oct 2026): builds differ there without differing in
  code - HDE's exe holds NOPs, a decrypted vanilla 1.1 exe leftover `E8 rel32` / `FF 15` call bytes after the `ret`
  (1,285 of the 1,322 differing byte runs of the two `.text` sections). `sigtool gen` picks the shortest unique window
  and so often takes padding (`C3 90 90 ... <entry>`): check its output, start code signatures at the entry (or end them
  at the `ret`), and cut data signatures on another referencing instruction when the shortest one touches padding
  (`sigtool gen` on the vanilla exe often offers one). Then `check --scan` on every exe below must find every symbol (195 / 195 today).
- **Checks**: `sigtool check <exe>` resolves the table against a file; `--scan` skips the fast path, `--shift N`
  moves the whole `.text` (a stand-in for another build: code moves, globals stay), `--hooked` puts a JMP on every
  function entry. 25 Oct 2026 (da1363f), 195 symbols: `check`, `--scan` and `--shift 16 --hooked` find all 195 at
  their v1.1 addresses in HDE 0.7.1, the HDE repository's exe, a decrypted vanilla 1.1 exe (the maintainer's, read in
  place; `docs\compatibility\README.md` "The vanilla game's Freelancer.exe") and Discovery's hotfix exe
  (`docs\compatibility\discovery.md`). In game (dev, `set CL=/DFLV_SIG_SCAN_ONLY`: search only, all HDE plugins) every
  symbol was at its v1.1 address (82 then). The CD's v1.0 has none (SafeDisc-encrypted `.text`, which Windows 10/11
  cannot run: every exe in use is 1.1-based).
- **The game's DLLs** (Common.dll, Server.dll, ...) differ between builds too: Common.dll of the v1.0 CD, HDE 0.7.1 and
  the current HDE repository are three different files (all report version 1,0,0,0); their exports are stable
  (v1.0's 3856 all present in HDE, which adds 3; HDE 0.7.1 = repo). So FLvibed reaches them by name, never by offset:
  - exported functions by their mangled names (GetProcAddress); the mangled name fixes the signature;
  - **virtual functions** by name (`hk::Virtual`, table `core\fldll.h`): the slot is where the DLL's exported vtable
    (`??_7IObjInspectImpl@@6BIObjInspect@@@`, `??_7CELauncher@@6B@`) holds the method's own export, found once;
    all 11 used today matched the formerly hard-coded slots (debug `vtslots`);
  - **data and code without an export** by signature in the DLL's code (`hk::FindInModule` / `FindModuleData`, unique
    match required). The dock range float: v1.0 Common.dll +0x19B518, HDE +0x19C518 (a fixed offset read the wrong
    memory in v1.0).
  - Vtable calls inside Freelancer.exe check the slot's target against a signed symbol before the call
    (`exe::IconButtonActivate.is(vt[0xB4 / 4])`), and use exact `__thiscall` types with the argument count of the
    callee's `ret N` (the game's own call sites show the arguments; a `push 0` before a getter call is the next call's
    last argument, not the getter's).

## Plugin loading
- DLLs listed in `EXE\dacom.ini` `[Libraries]` are LoadLibrary'd at engine init; no exports needed.
  - One AddLibrary per line, the first word of the line (retail DACOM.dll 0x065B2EB0); a name SearchPathA cannot find
    over `DllPath` logs "DACOM: AddLibrary: unable to find dll '%s' in path" and the loop goes on, so a line for a
    missing DLL is skipped (decomp `research\repos\Freelancer-Decomp\src\dacom\dacom.cpp:1298-1311, 1583-1642`; read
    23 Nov 2026). The file is whole in memory before the first line loads; the loop asks the parser for each line by its
    index (ReadLine 0x65B44E0, vtable 0x65B7144 slot 7, called at 0x65B2F43 and 0x65B2FD6), skips one that starts with `;`
    and ends at the answer 0. So a library that stands first can answer for the later lines (`core\host\early.cpp`; DACOM.dll
    is one file in 1.1 and HD Edition 0.7.1 / 0.8, SHA-1 30e031b7...; bench world, 19 Dec 2026: one line left out, one read as
    another, one added; the same modules, symbols and hook lines with and without it). Zone.dll finds its arguments on the
    stack by AddLibrary's return address (0x65B2689), so a plugin is loaded only by this loop.
  - `@include <file>` (string 0x065B803C): a relative name is read beside the including ini, into the section being
    read; a missing file is skipped (the parse of 0x065B17D0 calls 0x065B16F0 and ignores its result; decomp
    `dacom.cpp:701-718`). Vanilla 1.1's, HD Edition's and Frontierspace's `dacom.ini` end `[Libraries]` with
    `@include FL_DevOnlyLibs.ini`, a file none of them ships; `dacomsrv.ini` includes only `FL_Dev.ini` (before any
    section). An unexpected token in the ini hits an `int3` (decomp `dacom.cpp:683, 696, 729, 738`). How FLvibed's
    setup uses this: `docs\compatibility\README.md` "FLvibed with FLMM".
  RP8.dll (render pipeline) is loaded before plugins and imports `d3d8.dll!Direct3DCreate8`
  (HDE's d3d8.dll is a wrapper, dgVoodoo/DxWrapper). Direct3DCreate8 is called after plugin load.
- **The render chain under the interface** (read 22 Nov 2026 in rp8 / Shading / FLMaterials / the exe; decompiled, not
  captured): `docs\game\rendering.md`. Key points: rp8 defers render states to the next draw (0x6D0FA68) and takes
  `dacom.ini` `[RenderPipeline]` only for render states; 0x421ED0 is the client's glDisable emulation (FLvibed's
  `RenderZRestore` = its 0xB71 case); 0x424F30 re-sets stage 0's MIPFILTER every frame from [0x610860] (0x42506F; 1 =
  POINT in HDE 0.7.1, 2 in upstream HDE), so 0.7.1's rp8 edit does not reach stage 0; the text pass 0x417F10 draws
  with point MIN / MAG ([0x6105B5] = 1); Shading's material animations advance only by the dt 0x41B2E0 passes.
  HDE 0.7.1's FLSharp is 0.8.0 (no dealer or maneuver-frame patches); HudWeaponGroups patches 0x4DB6A5 / 0x4DB6B7.

## The crash filter
*Read 13 Nov 2026, HDE 0.7.1; the start crash study, in the development history.*
- 0x5A5910 (from WinMain, before the DACOM libraries load) copies the version text and calls
  `SetUnhandledExceptionFilter(0x5A54E0)`. 0x5A54E0 returns EXCEPTION_CONTINUE_SEARCH for a breakpoint (0x80000003) and a single
  step (0x80000004); for anything else it runs `CDPServer::CrashCleanup`, fills a shared mapping and starts the 2001 Microsoft
  reporter `dw15.exe -x -s <mapping>` (shipped in EXE\), waits for it (20 s steps) and returns EXECUTE_HANDLER: the process ends
  with the exception code, Windows Error Reporting never sees it (no Application event, no dump, even with WER LocalDumps set).
- HD Edition's `gls_workaround.dll` (dacom.ini, before FLvibed.dll) puts its old MSVC runtime's filter in front
  (gls_workaround.dll+0x4D8C, `__CxxUnhandledExceptionFilter`): a C++ exception (0xE06D7363) calls terminate, anything else goes
  to the previous filter, the game's. FLvibed's crash recorder (`core\host\crashlog.cpp`) goes in front of both at its start and
  calls the one it found (log line "crash recorder: on ... in front of gls_workaround.dll+0x00004D8C"); the filter is unchanged
  at the first frame.
- A fault on a thread with no handler of its own (a thread the mod or a DLL created) reaches this chain: verified with the dev
  build's `FLVIBED_CRASH_TEST=thread` (the block names FLvibed.dll+offset, the thread's start, exit 0xC0000005).
- Address space: HD Edition 0.7.1's `EXE\Freelancer.exe` has no large-address flag (PE characteristics 0x010F, bit 0x0020
  clear; read 17 Nov 2026 from the test install), so the game, its textures, the wrapper and FLvibed share 2 GB of user
  space (the upstream exe sets it: `docs\compatibility\README.md`). The crash block has a `memory:` line (private MB, address space,
  free, largest free block; `core\memstat.h`), and the log the same line at the first frame and at the first mode change in
  each system the player enters.

## Frame / game state
| Address | Meaning |
|---|---|
| 0x5B2890 | `void __cdecl FrameUpdate(double dt)` — prologue `51 55 56 33 ED 57` (detour 5 bytes). Two GamePaused gates: +0xA guards `Timing::UpdateGlobalTime(dt)` (the clock), +0xB9 the game state's update (0x67ECD0 vt+0x2C, then vt+0x30(dt): the in-process server's step). A request to that server (a best path, a jettison) made under the NeuroNet pause is lost unless the server steps: FLvibed opens only the +0xB9 gate for 5 frames with dt 0 (verified 7 Nov 2026: the route and the jettison came, ships nearby did not move) |
| 0x4C4EB0 | PlotBestPath `(__cdecl)(const float* from, const float* to, u32 object, u32 system)` (the map's Best Path): prologue `sub esp,80h` (6 bytes); the route comes back from the server |
| 0x42D740 | `bool __cdecl GamePaused()`: SinglePlayer() and a pause count above 0, so never in multiplayer. The game's dt runs on through a pause (read 6 Nov 2026: 1.5 s in 1.5 s; `FrameUpdate` gates what it does with it) |
| 0x42D770 | `void __cdecl FrameTimer()` (`exe::FrameTimer`): spins until dt >= 1 / [0x610A0C], then 0x667D40 = min(dt, 1 / [0x610A08]) (double, `exe::FrameDt`: the dt FrameUpdate, the getter 0x42D680's ~90 callers and Server.dll's `ElapseTime` take), 0x667D48 = the raw dt, 0x667D38 += it (the sum). 0x610A0C = float 200.0 in HDE 0.7.1 (the frame-rate cap; reset on state entry 0x558A14 / 0x558A57), 0x610A08 = 1.0 (dt at most 1 s). **Verified in game 30 Oct 2026** (instance 1, SaveC702, debug `timing`): dt 0.005 at the 200 cap; with dt forced to 1/60 and the cap lifted (debug `fixeddt 60`, TEST ONLY) the game ran 264 fps, game time x4.40 of wall time; `fpscap 60` + `fixeddt 60` x1.00. Static reads: `research\evidence\timing\probe_report.md` |
| Common.dll 0x0628CA80 | **The world's step** (HDE 0.7.1, from Common's Update 0x062899C0 with FrameDt): single player steps the physics once a frame by min(dt, 0.0999 s) (double 0x0639BAF8); multiplayer all of dt in 0.0999 s pieces. **Verified in game 3 Dec 2026** (instance 33, SaveC702 cruising, `tests\game\worldstep_probe.ps1`, `research\experience\runs\worldstep\20261203_025522`, `_025823`): the step (distance / speed) 0.0999 s at 3 and 8 fps (the world at 0.30 / 0.80 of game time), = dt at 15 and 60 fps; PC busy (2-3 other games), the step exact in both runs. `gameclock::WorldSec` reads it (`coreframe.cpp`) |
| 0x54BAF0 | `IObjRW* __cdecl GetPlayerIObj()` (null when not in space) |
| 0x673354 / 0x673358 | player system id / base id (base != 0 ⇒ docked) |
| 0x67337C / 0x673378 | ship archetype id / ship id |
| 0x679738 | current camera ptr: cockpit 0x678BA4, chase 0x678D48, turret 0x678F60, reverse 0x679098, death 0x6791A4, cutscene 0x6792F8, static 0x67953C, docking 0x679634; 0 in bases |
| 0x67ECA0 | main HWND |
| 0x6679F0 | u8 fullscreen flag (written by WindowStyle 0x424870) |
| 0x4249C0 / 0x424870 | SetupScreen(HWND, request*, applied*) - every display mode change; WindowStyle(HWND, fullscreen, w, h); settings 0x679BC0 (+8 w, +0xC h, +0x25 fullscreen); the window exists before the DACOM libraries load (`docs\game\engine.md` "Window mode path") |
| 0x610850 / 0x610854 | render width / height (ints) |
| 0x679BC8 / 0x679BCC | window width / height (flplusplus) |

## Focus and running in the background
*Verified in game 17 Oct 2026.*
- **The frame runs only while the byte `AppActive` 0x610865 is set** (0x424F30 skips the frame otherwise; with an
  unusable D3D device it sleeps 1 s per pass, 0x424FBF). The window procedure's WM_ACTIVATE (0x5B264C) calls
  `SetAppActive(bool)` 0x424C60 (cdecl), which stores it and calls 0x420350: inactive = the DirectInput mouse is
  unacquired and set non-exclusive; active = exclusive + foreground again. `IsActive` 0x424CB0 = AppActive &&
  [0x610864] && [0x6679F8] (rendering, 0x578F8B).
- **A second gate steps the game:** WinMain calls FrameUpdate only while the byte `FramesRun` 0x615BA8 is set (0x5B3362). The same
  WM_ACTIVATEAPP code (0x5B264C) clears it when a single player game goes inactive, and only then (read in Ghidra 22 Dec 2026).
  HD Edition's "Keep Freelancer running when Alt-Tabbed" is one of two patches there: fullscreen, 0x5B2665 `74` -> `EB` (this gate
  stays open, the frames are not drawn); windowed, 0x5B264C `83 FF 01 0F 94 C2` -> `BA 01 00 00 00 90` (always active), and in
  jflp.dll at file offset 0x1528 `33` -> `04`: its Alt+Enter then does nothing, because a fullscreen game that is always active
  takes the focus back again and again.
- Kept open by FLvibed (the choice `run_in_background` where the exe does not do it, `core\host\focus.cpp`: the game's SetAppActive
  still runs with the real state, then both gates are set, in exclusive fullscreen the second alone): game, mod and harness run out
  of focus. The unacquired mouse is not polled at all then (GetDeviceState never
  called): the virtual cursor is written to MouseX / MouseY / MouseButtons before the cursor update 0x41F150.
- **Activation at start:** 0x4248F3 `SetWindowPos(HWND_TOPMOST)` + `ShowWindow(SW_SHOWNORMAL)`, plus the graphics
  wrappers (d3d8 / dxwrapper / d3d9 import ShowWindow, SetWindowPos, SetForegroundWindow, BringWindowToTop,
  SetActiveWindow). Made non-activating, the window still became the foreground window once at start (a path that
  imports do not show; Windows lets a process started from the foreground process activate): the host hands the
  foreground back to the user's window within 0.1 s.
- DirectInput mouse cooperative level: foreground + exclusive while active (flags 5, 0x41F782); reads only work for
  the foreground window.
- **DLLs come and go during a game** (the loader's notifications logged on a background test start, 13 Nov 2026, audit
  105): `shdocvw.dll` is loaded and freed again within the same millisecond on the main thread at the main
  menu's first frame and at every game load; DirectShow frees `dxva2.dll` at each startup movie's start and end; `callsign.dll`
  and `sensapi.dll` are freed during the start. Code that walks the process's modules from a thread of its own reads unmapped
  memory when one of these unloads in between: the focus guard patches a module's imports only at the start and in
  that module's own load notification, both under the loader lock: DllMain holds it; a start at the list's end (outside
  DllMain) takes it for that walk alone (ntdll `LdrLockLoaderLock`, `early::LoaderLock`). Held over the whole start it stopped
  one of four bench starts for good at the first LoadLibrary in it (19 Dec 2026): outside DllMain the lock's holder does not own
  the loader's work, and the two wait for each other.

## The silent engine: the game hidden, held and stepped
*Verified in game 22 Nov 2026, HDE 0.7.1, instance 16; bench unit E0.*
Code `core\host\engine.*` (TEST ONLY: `FLVIBED_ENGINE=1` beside the test switch and a background start), probe
`tools\bench\engine\e0_probe.ps1`, runs research\experience\runs\bench_e0_20261122_07*_i16\, bench unit E0.
- **The window is never needed on screen.** 0x4246E0 creates the main window with style 0 (no WS_VISIBLE); the first show
  is WindowStyle's `ShowWindow(SW_SHOWNORMAL)` (FLvibed is loaded by then). With every ShowWindow / SWP_SHOWWINDOW of the
  process's top-level windows refused, the whole game runs: CreateDevice D3D_OK on the hidden window through HDE's d3d8.dll
  (d3d8to9, DxWrapper), Present never fails, startup movies play in their VideoRenderer windows, the main menu, a save
  load, the docked room. An out-of-context WinEvent hook set while the process was still suspended saw 14 top-level windows
  created (Freelancer, VideoRenderer x3, FilterGraphWindow x3, IME x4, OLE, CTF, FLvibedRawMouse) and **0 shown**; 20 ms
  samples: never a visible top-level window, never the foreground (so nothing on the taskbar or in Alt+Tab).
- **Sound:** one audio session opens (DirectSound, the movies' DirectShow audio); with the background start's silent flag
  every sample is silence: peak 0 in every one of ~1,350 samples on 10 active outputs. The sound libraries were not left out.
- **Held between frames:** waiting before `exe::FrameTimer` 0x42D770 (the start of every main-loop frame) keeps the frame
  count still; a `PeekMessage(PM_NOREMOVE)` every 2 ms keeps Windows from calling the window hung (IsHungAppWindow false in
  ~520 of ~520 checks over a 12 s hold, three runs). One step = exactly one frame; with `fixeddt 60` each adds exactly
  1/60 s to FrameDt / FrameDtRaw / FrameDtAccum (0x667D40 / 48 / 38) whatever the wall time between steps; 600 steps add
  10.000000 s. Stepped frames ran at 73-182 per second docked at 3840x2160 (the machine shared with other games); held, the
  engine took 5.5-5.9 % of one core (the 2 ms look).
- **Any size, no grab, no restart:** SetupScreen 0x4249C0 with a windowed request resets the device (D3D_OK) and sets
  ScreenW / H 0x610850 / 54 and the back buffer to the request: 1024x768, 1280x800, 1920x1080, 2560x1080, 3840x2160 and back,
  eight in a row, three runs. Its windowed clamp ("larger than the desktop -> desktop width x 3/4 width") is
  `GetDesktopWindow` + `GetWindowRect` through Freelancer.exe's import; answering that one call with the requested size
  gives back buffers above the 3840x2160 desktop: **5120x1440 and 5120x2880, Reset D3D_OK, frames run**. So `docs\game\engine.md`'s
  Reset failure is the grab's (CopyRects), not the size change's.
- **The interface's draw calls:** every draw call of the game comes from RP8.dll through the device's vtable (the wrapper's
  IDirect3DDevice8: DrawIndexedPrimitive almost only, FVF 0x112 / 0x142 / 0x212). The interface's are issued **inside**
  UiRender 0x59E300 (not batched past it): docked at Manhattan, classic HUD, 3840x2160: 24 calls, 22 under a projection
  with _22 = 2.5926 = the UI camera's (HDE fits it to the height: its vertical half angle is the 4:3 frame's, tan =
  tan 27.216 x 3/4 = 0.3857 = 1/2.5926), 2 more under a flat projection (_22 ~ 0); the room's 383 before it (_22 3.1422). With HUD 2
  on, the docked frame has no RP8 call inside UiRender (HUD 2's skin hides the game's own) and FLvibed.dll's DrawPrimitiveUP
  calls are there instead.
- Start (CreateProcess to the main menu's first frame, the startup movies skipped natively): 6.7-16.8 s over four runs; a
  docked save (SaveC701) then loads in 3.7-4.1 s. The engine ends itself 0.13-0.28 s after the bench's process ends.
- **Stepped, the docked transitions are the game's own, frame for frame** (bench unit E1, bench unit E1, 22 Nov 2026, instance
  13, `tools\bench\engine\e1_walk.ps1`, runs `research\experience\bench\engine\`): B1's docked set walked on the held
  engine (each action between two frames, `fixeddt 60`) gives the same transition findings as B1's game at 1x with pictures
  (bench unit B1 main_1, c28_2: `flbench watch --agree`, 0 differ): the room bar's slide background 17 frames and each docked
  window drawn 1 frame at the repair, ship dealer, job board and news opens, the commodity and equipment dealers'
  windows 1 frame, the final stage's 1 frame, the game's ToolTip 1 frame after the closes and at the room-bar opens; with the
  A4 fix series of 21 Nov re-applied, the job board's and the news's text drawn 1 frame at the game's own place. **Wall-clock
  timers decide frame counts:** stepped as fast as it draws (~130 frames/s) with FLvibed's timers on the wall clock, HUD 2's
  ship dealer page shows "choose a ship" for 9 frames; with the virtual clock (1/60 s a frame, the game modules' imports too:
  27 patched, 0 foreign) for 4, as in the game at 1x (B1: 3-4).
- **Model files:** the mesh holder's loader 0x59EC80 is asked for ~25 interface models before a docked room (the first ask
  order the session's libraries resolve by); one call at the start hands bytes that are no file name. The commodity and
  equipment icons (`DATA\EQUIPMENT\MODELS\COMMODITIES\NN_ICONS\*.3db`) carry their own VMeshLibrary (no .vms), and their
  textures (and a few NeuroNet inventory marks: check, unmount, the deal squares) are not the plain 24 / 32-bit type-2 TGA:
  the bench's reader of colour-mapped and run-length TGA (types 1 / 9 / 10) reads every one of them (which type each is: not
  listed). Their place on the screen comes from the parent chain and the box (+0xB4), not the control's own record alone.
- **The random numbers in flight** (read and measured 22 Nov 2026, HDE 0.7.1, instance 5; bench unit E3, part 2, the engine's
  `seed state` / `watch <state> 4 w game` per frame, evidence `research\experience\bench\engine\e3p2_2026-11-22\rw_*`, `na_*`):
  the client, the single-player server and Content.dll draw from **one** stream, the game thread's MSVCRT `rand` (per-thread
  `_holdrand`). Seeders: Freelancer.exe srand(timeGetTime()) at 0x5B1B66; Server.dll's `IServerImpl::Startup` (RVA 0x64B70)
  srand(timeGetTime()) - before the main menu's hold in the engine (no call through a pinned srand during a stepped load:
  0 calls in 12 scene walks); Content.dll (`DLLS\bin\`, outside `EXE\`) srand([obj+0x64]) at 0x6EF0A53 / 0x6EF1CA1. Consumers seen in the
  first 30 frames after a load in the badlands: Common.dll physics / AI (+0x8AA79, +0x8E8C2, +0x7E7E2 25 a frame), the
  **dynamic asteroids** round the camera (Freelancer.exe 0x525C80, CliAsteroid.cpp: a rock past 1.05 x the field's radius is
  placed again, `random_on_unit_sphere` + 0x525200: 8 draws), Content.dll 0x6EEA890 (event 0x20: a 1-in-120 draw per listed
  item). Two runs from the same seed and the same frames drew Content's one at another frame (179 in one run only; 181 / 186,
  188 / 194): from there the server's AI draws other numbers and the fights part (the world equal for 150 to 500 frames, then
  metres apart; the asteroids' draws at other frames were a consequence). **The cause (found 22 Nov 2026, bench unit E3, part 3,
  evidence `research\experience\bench\engine\e3p3_2026-11-22\`):** Content.dll's event 0x20 is the **controller tick** of
  Server.dll's update (RVA 0x63680, the Server.dll of 1.1 / HDE 0.7.1): Server keeps a list of its controller plugins
  (head pointer at RVA 0xAF644; node +0x8 the controller, +0x10 its period in seconds, +0x14 an accumulator, +0x1C its order);
  each update adds the frame's seconds to every accumulator and, past the period, calls the controller's first method with
  0x20 and takes the period off (`floor`). Content's period is 1 s (ticks 60 frames apart). The accumulators' phase is what
  the unheld start left (the main menu, real time), so the first tick after a load lands at a run-dependent frame (seen 177
  to 194 after a load ending at 170; a tick inside the load changes the state at the load's end: part 2's rw_j). 7
  controllers in HDE 0.7.1. The `seed` verb (TEST ONLY) now also restarts every accumulator at 0: two runs then drew the same
  random stream for 930 frames of drainhit and the same world bits every frame (pair t7). Not the cause: the load (no random
  draw during its 25 frames until the world appears), the clocks' origin, Server.dll's own srand, the `Asteroids` option.

## Direct3D 8
- Device reachable via RP8.dll IAT → `IDirect3D8` vt 15 `CreateDevice` → device vt 14 `Reset`.
- IDirect3DDevice8 vtable indices (from memory of d3d8.h — verify before relying on them):
  3 TestCooperativeLevel, 14 Reset, 15 Present, 20 CreateTexture(w,h,levels,usage,fmt,pool,out),
  34 BeginScene, 35 EndScene, 40 SetViewport, 41 GetViewport, 50 SetRenderState,
  52 BeginStateBlock, 53 EndStateBlock, 54 ApplyStateBlock(DWORD), 55 CaptureStateBlock(DWORD),
  56 DeleteStateBlock(DWORD), 57 CreateStateBlock(type, DWORD*), 61 SetTexture(stage, tex),
  63 SetTextureStageState, 72 DrawPrimitiveUP, 76 SetVertexShader(FVF), 88 SetPixelShader.
  IDirect3DTexture8: 16 LockRect, 17 UnlockRect. The Windows SDK has no d3d8.h.
- Reference overlay implementation: `repos\FLUF\FLUF\Source\Client\Ui\ImGui\ImGuiD3D8.cpp`.

## HD Edition
- Console plugin (console.dll): commands are typed in chat, e.g. `launch` (did nothing in story mission 1,
  blocked by the mission), `rep l H`. (Corrected 17 Nov 2026, the menus plan: an Enter tapped through FL's own key handler
  exe::WinKey DOES submit the chat line - the on-screen keyboard's SEND closed CTID and console stored the line in its history,
  run `verify_text\20261117_180510`; the old note said a real window message was needed. The harness's Send-FLConsole posts one
  either way. docs\game\README.md "Text edits, which control takes typed text".)
- HudShift.dll moves HUD elements (`repos\HudShift`).
- Tutorial popups reference keyboard keys ("N key", "F5 key", "press F1").

## Movies
*Movie.dll, verified in game 17 Oct 2026.*
- Startup movies: `freelancer.ini` `[Startup] movie_file` lines, the first three. HD Edition 0.8 ships all three active, as the
  original 1.1; its installer's "Skip startup intros" (ticked by default, mod_options.iss Process_SkipIntros) comments all three out,
  the intro too: then Movie.dll is never asked and `FLSubtitles.log` has no `PlayMovie` line. WinMain reads them (0x5621A0) before
  DACOM's list into three `{int length, char text[0x104]}` at 0x679F10, a commented file's stay empty; InitializeEngine's loop 0x5B18C0
  plays those with a length after the libraries and the device, so FLvibed can change them in memory in between (`early::Movies`).
  Freelancer.exe imports `PlayMovie(HWND, bool, const char* path)`, `UpdateMovie()` (polled in a loop while it
  plays; the game frame loop does not run), `StopMovie()` from Movie.dll.
- Threads (disassembly and thread ids in game, 5 Nov 2026): Movie.dll creates no thread and calls `Sleep` at two sites,
  `Sleep(300)` at the start of `UpdateMovie` (RVA 0x1735) and `Sleep(0)` in `PlayMovie`'s message pump (RVA 0x21A5); the
  game's thread runs both. Only the video itself plays on DirectShow's thread.
- Movie.dll (2003) plays through DirectShow: `CoCreateInstance(CLSID_FilterGraph)` (its own IAT), the old Video
  Renderer as a child window of class `VideoRenderer` inside the game window, stretched to the whole client area
  (aspect not kept). The picture placement can be changed without touching any window through the graph's
  `IBasicVideo` (IDispatch-based vtable): 28 SetSourcePosition(l,t,w,h) in native video pixels (crops), 31
  SetDestinationPosition(l,t,w,h) in renderer-window pixels, 32 GetDestinationPosition, 33
  SetDefaultDestinationPosition, 34 GetVideoSize; verified 17 Oct 2026 (S_OK, takes effect at once, Movie.dll does
  not reset it). Resizing the child window instead (SetWindowPos) needs SetDefaultDestinationPosition afterwards,
  leaves stale pixels around a smaller window, and disturbs capture tools.
- Intro files: HDE `fl_intro.wmv` = HD intro (1440x960, 104 MB, 223.6 s), `fl_intro_vanilla.wmv` = 2003 intro
  (720x480, 39 MB, 226.8 s); Bonus DVD full intro 720x480, ~451 s. Encoded bars (cropdetect): HD picture
  1438x594 at y 182, vanilla 718x296 at y 92; DA logo 1440x838 at y 60; MGS logo 1280x960 without bars.

## Display modes, resolution and DPI

How HD Edition 0.7.1 chooses the window mode and resolution, what DPI scaling does to the game, and how FLvibed's test
instances switch them (sweep section `display-matrix`, `tools\test\fldata.ps1 Set-FLInstanceDisplay`). Started 21 Oct 2026.

### Where the settings live
- **Resolution:** `PerfOptions.ini` `[Display] size= W, H` (in the install's `SAVE\` with flplusplus
  `save_in_directory`; the game writes it back on exit) `[data]`. FL# (`FLSharp.ini better_resolutions = true`) builds
  the resolution list from the main monitor's modes.
- **Window mode is baked into `Freelancer.exe`** by HDE's installer (`Process_DisplayMode` in its `mod_options.iss`,
  github.com/FLHDE/freelancer-hd-edition-installer, read 21 Oct 2026) `[community, verified against the install]`:
  - file offset `0x1B16CC` (code `0x5B16C8`, `mov byte ptr [esp+79h], 0|1`): `01` fullscreen (the vanilla default),
    `00` windowed; the installer's comment says the `-f` command-line flag still forces fullscreen;
  - file offsets `0x2477A` and `0x2490D` (code `0x424777` / `0x42490A`, `push 02CA0000h` = WS_CAPTION | WS_SYSMENU |
    WS_MINIMIZEBOX | WS_MAXIMIZEBOX): the two high bytes `CA 02` give a bordered window, `00 00` the borderless one.
  - Nothing in `dxwrapper.ini` (its d3d9 wrapper is off in the DxWrapper + d3d8to9 setup; `d3d8.dll` = d3d8to9,
    `d3d9.dll` = ReShade), nothing in `freelancer.ini`, no registry key.
- **Game facts:** the fullscreen flag at `0x6679F0` (written at `0x424891`, read by the mouse capture at `0x424C33` /
  `0x424C60`); render size `0x610850` / `0x610854`; window size `0x679BC8` / `0x679BCC` (`docs\game\README.md`).

### DPI
- HDE's exe carries a DPI-aware manifest (HDE changelog) `[community]`: at any Windows scaling the game renders at the
  physical size, so a 200 % desktop and a 100 % desktop give the same back buffer (3840x2160 here). FLvibed reads
  nothing from desktop metrics (no GetSystemMetrics / GetDpi* / MonitorFrom* calls, audited 21 Oct 2026): placement
  comes from the back buffer (`render::ScreenSize`) and the game's UI camera.
- **A DPI-unaware game process** (an exe without the manifest, or `__COMPAT_LAYER=DPIUNAWARE` in its environment, which
  is how the test runs it without changing any Windows setting) sees a logical desktop: at 200 % on 3840x2160 the
  game gets a 1920x1080 desktop, FL# clamps the resolution to it and the back buffer is 1920x1080, stretched by Windows
  to the screen; `GetDpiForWindow` 96, awareness 0 `[game, 21 Oct 2026]`. Both modules answered in that state. An
  aware process reading the unaware window's rects gets them scaled to physical pixels.

### Verified `[game]`
*Display-matrix, 21 Oct 2026.*
| Configuration | Back buffer | Window | Result |
|---|---|---|---|
| borderless 3840x2160 | 3840x2160 | = client | HUD 28 items inside, pad flies, subtitle in place |
| windowed 1600x1200 (4:3) | 1600x1200 | 1606x1251 (border) | same |
| windowed 2560x1080 (21:9) | 2560x1080 | 2566x1131 (border) | same |
| borderless 1280x720 | 1280x720 | = client | same |
| DPI-unaware process | 1920x1080 | 3840x2160 as read by an aware process | same; a PrintWindow capture by an aware process shows the buffer in the top-left quarter |

Seen on the way: a bordered window asked to be 3840x2160 on a 3840x2160 desktop gets a 3840x2139 client (Windows
fits the frame on the screen) while the back buffer stays 3840x2160; a size line the game cannot parse falls back to
the desktop size with FL#'s `better_resolutions` on and to 1024x768 with it off; ReShade's "update available" banner
appears in the first seconds of a windowed start (ReShade's own, not FLvibed's).

Not yet covered: exclusive fullscreen (`tools\test\harness\flsweep.ps1 -Attended`: it takes the screen), the real pad and the mouse hand-back in those modes, the movie
overlay in exclusive fullscreen (verified at 4K borderless and 1600x1200 / 1280x960 windowed).

### Subtitles across modes `[game]`
*`display-subtitles`, 21 Oct 2026.*
Real dialogue, judged by the module's own `layout` report (debug command: screen, font and row metrics, the placement
context and anchor, every block's top / height / widest row) and screenshots (`research\experience\runs\display_subs_*`):
Juni's room scene on Manhattan (letterboxed), the M01a opening cutscene in space (cutscene camera, letterboxed), King's
flight comms; at 1600x1200, 2560x1080, 1280x720 and 3840x2160.
- **Everything scales with the height, nothing with the width** (as designed): font 43 / 39 / 26 / 78 px = 3.6 % H;
  rows 0.98 of the font's line height, the name row 1.02 of the condensed name font, 0.35 of a row between speakers;
  rows at most 0.5 W wide in 4:3, 0.3 W in 21:9 (cap 0.8 W). Legible at 720p.
- **Flight since 21 Oct 2026: the top panel** (`space_position 2`) at 16:9 / 16:10 / 21:9 - the maneuver bar moved to
  the top left, one sliding HUD panel at the top centre between it and the NeuroNet box (its room: 0.80 H half at 4K
  16:9 less the gap, wider at 21:9); 4:3 / 5:4 have only ~0.18 H of room there (rows of one or two words): they use the
  name-tab layout (`space_narrow 5`, the user's pick): the name in a tab at the top, the rows in a body below the top
  HUD row under the bar's lower right (modules\subtitles\docs\DISPLAY_PLAN.md).
- **Flight band (`space_position 1`):** hangs from 0.162 H (0.235 H under the objective banner), ends at 0.26-0.31 H, well above the 0.44 H
  limit; clear of the comm portrait (top left), the maneuver bar and the bottom panels in every aspect ratio.
- **The docking letterbox** (control-exclusion 4, the player's controls taken for a dock / jump animation) lasts seconds
  when a dock goes through and at most 78 s in a passing leg (M12's scripted entry; 1,109 leg logs, 30 Oct 2026); held
  longer it is a hang (M13 after the SaveS409 load: the sphere entry never finished) - the harness ends it after 120 s
  (`tools\test\harness\README.md`).
- **Letterbox bars are 0.140 H each at every aspect ratio** (the game letterboxes by a fraction of the height, not to
  a cinema ratio; measured in the room-scene captures). Room scenes (base context, letterbox flag) and space cutscenes
  (cutscene camera) both place the stack with its bottom at 0.975 H:
  - a name row + one text row (0.875-0.975 H) sits inside the bar;
  - a name row + two text rows (0.828-0.975 H) reaches 0.03 H above the bar: the name and the top of the navy panel
    lie over the picture's bottom edge (visible in both the room scene and the space cutscene);
  - a second speaker still showing (room scenes: Juni and the diplomat answer each other) stacks above the first at
    0.71-0.86 H: entirely over the picture, with its navy backing across the actors. This is the flight design (two
    speakers, TLOU2 queue) carried into letterboxed scenes; DISPLAY_PLAN's intent was "inside the lower letterbox bar".
  **Built 21 Oct 2026 (906c8ef, verified in Juni's scene at 4K):** the bar is read from the game's own math each frame
  (`exe::LetterboxAmount` 0..1 and `exe::CinematicAspect` K: bar = floor((H - W / (A + (K - A) * amount)) / 2 + 0.5);
  the game computed 303 px at 2160 = the measured 0.140 H), so bars removed by a mod give 0 and the plain placement.
  JFLP writes K per resolution (1.853 / 2.471 / 3.295 at 4:3 / 16:9 / 21:9), which is why the bars are 0.14 H
  everywhere; the vanilla exe has 1.85. `letterbox_mode` 0 = inside the bar, inline name, no backing (one 2-row line
  spans 0.881-0.975 H); 1 = resting on the bar's top edge in the picture with the name row and backing (Outlaws);
  `cinematic_single_speaker` = one speaker at a time in letterboxed scenes. **Default: bar mode (user, 21 Oct 2026).**
  What other games do: `..\..\modules\subtitles\docs\SUBTITLE_PRACTICES.md`.
- **Cutscenes: only the subtitles** `[game + FLvibed, 14 Nov 2026, lane cutsub]`: the game shows its chat window (`MsgWin`)
  during an in-flight cutscene (Mode::Cutscene). A launch from a save loaded docked is such a cutscene before any flight:
  HUD 2 had no layout yet, its hold of the chat window was tied to one, and `MsgWin` stood visible with its bare lines
  beside the subtitles (issue 12's frame; measured: `visible MsgWin` during the launch, scratch\cut_before\ of the lane).
  A docking enters the base (`exe::PlayerBase` set: Mode::Docked) about 2 s before its shots end: the current camera is
  still `exe::CamDocking` (then 0 in the room), and `exe::LetterboxAmount` stays 1.0 in the base, so it cannot tell the
  tail (scratch\cut_dockend2\record.txt); the window came back over those shots (`cut_dockend\docked3`).
  Since 0.4.7 HUD 2 holds the window hidden in every cutscene and on through that camera's tail, and publishes no comm
  feed (issue 92; `hud2_frame.cpp` StepStart, `hud2.cpp` Update, `hudvis::HoldChat`); the lines go to the chat's log only.
  The classic HUD keeps the game's own window.
  A scene in a base is never Mode::Cutscene (`exe::PlayerBase` set: Mode::Docked), so that rule missed every room scene:
  a bar character's talk runs letterboxed (`exe::LetterboxAmount` 1.0 from ~0.4 s after `talk`, and while its offer
  dialog stands) with `MsgWin` visible beside the subtitles (issue 92; 15 Nov 2026).
  Since then HUD 2 holds it there too; since the classic remnants audit (21 Nov 2026) on every base frame, not only in a scene: the
  player on a base (`fl::PlayerBase`, the mode's Docked test) or `room::InScene` (asked without the base: a launch clears
  the base a few frames before the mode reads Cutscene) (`hud2.cpp` RoomScene). The classic HUD keeps the game's window.
  Docked, its lines show in HUD 2's comm feed at the feed's flight spot (the maintainer's choice): `HudLayout::feed`
  (logic interface 13); the game's own received lines (console replies such as "Godmode: on", multiplayer lines) come from
  core's ChatFlush ring (`core\host\chatlines.cpp`), FLvibed's chatter by Hud2Feed (its ring serials marked and skipped).
  The nav map is no page (`pagerun::Standing` false): the docked feed also waits while `nnwin::OpenCommand` names a window
  (`[game, 21 Nov 2026]`: the cards stood over the map).
  A job board's or news's opening: from the click to the board's window (~0.6 s) the only signal is the NavBar's two
  transitions (+0x32C, +0x34C), set in the click's own frame; the board is no NeuroNet-manager window (`OpenCommand` 0
  throughout) and its window registers (`winplates::g_wins`) only at ~0.6 s, after HUD 2's plate has grown over the band.
  While the transitions run the band is held (`HudLayout::feed` 2, logic interface 14): the cards wait unseen; a room
  switch gives them back, a board's window then withholds the band (`[game, 22 Nov 2026]`, lane msgwin `scratch\fix4\trace`,
  `scratch\fix4\run2`). While the player types, the band begins 0.01 H under the game's rows (the chat window `MsgWin`'s
  projected foot, 0.68 H where unread) and on the keyboard ends over HUD 2's chat line, the band's last row (the docked message window fix
  MAINTAINER ANSWER typing); on the pad the line, the on-screen keyboard and its pills stand as one block at the bottom right
  (`core\ui\typeblock.h`).
- **Death keeps the ship's id** `[game, 14 Nov 2026]`: after the player's ship is destroyed (`selfdestruct`), the death camera
  and then the death page (mode `menu`) follow while `exe::PlayerShipId` stays set, so "no ship and no base" never reads as
  the menu there; a launch comm's subtitle stood over the death page's buttons (`pages` listed it at age 5.7 s). The
  subtitles treat the death camera being current (`fl::CamDeath`, as core's `player-death` event) as the menu and clear
  (`impl.cpp` TrackMenu); the death page's MAIN MENU then counts a game load, which clears too.

### Test instances
- An instance mirror hard-links `EXE\Freelancer.exe` to the install's; `Set-FLInstanceDisplay` replaces it with a copy
  before patching (the install keeps the user's mode) and refuses an exe whose bytes at the three sites are not the
  0.7.1 build's. The main install (instance 0) is never changed: a serial sweep runs the matrix on instance 9.
- Exclusive fullscreen takes the screen: the matrix includes it only with `flsweep.ps1 -Attended`.

### Device Reset
*26 Oct 2026.*
- HD Edition's `d3d8.dll` (d3d8to9 inside the game folder): after one `CopyRects` from the back buffer to a system-memory
  surface, every later device Reset fails D3DERR_INVALIDCALL for good (the game's own recovery retries every second and
  never comes back: a mode change or Alt+Tab out of fullscreen hangs it). FLvibed reads the back buffer only on the
  system's own Direct3D 8 (`core\game\render.cpp` ReadbackSafe). Vanilla 1.1 does not retry a failed Reset at all (one
  D3DERR_DEVICELOST and the game hangs: the shape of the FLUF Alt+Enter freeze). Test-only host command `d3dreset`
  (`tools\test\harness\README.md`); evidence `research\experience\runs\pad_fluf_popup_2026-10-26\run.log`.
- **With no grab, sizes change freely** (22 Nov 2026, HDE 0.7.1, the silent engine of bench E0, its window never shown):
  eight SetupScreen calls in a row (1024x768 to 5120x2880 and back), each a device Reset D3D_OK with the back buffer at the
  request, three runs. A size above the desktop needs the windowed clamp's desktop read answered larger (that one call:
  `docs\game\README.md` "The silent engine"); then 5120x1440 and 5120x2880 run on the 3840x2160 desktop.
- **The Options screen's NO and its countdown leave the tried size** (SEEN 19 Dec 2026, HD Edition, fresh worlds from 1280x800, 1024x768 tried through the picker: NO 3 times untouched and 2 times
  with the pokes named below, the countdown 2 times, alike): one `D3D8 device Reset` (the try), none after; the screen and 0x679BC0 stay 1024x768; the window's old width +0x8B8 is **overwritten with the tried one**
  (1280 -> 1024): the revert call 0x4B1C00 ran (it stores the current width there first) and applied nothing. Round one's "a revert lands on 1280x960" is refuted (1280x960 was the size tried);
  an earlier note that 1024x768 "came back" was not reproduced (no start at 1024x768). `exe::SetupScreen` with the old size brings it back (SEEN, three sizes): **FLvibed does that since
  20 Dec 2026 (`core\game\screens\prefs_screen.cpp` GiveSizeBack), with HUD 2 on.** READ (0x4B1C00, 0x4AF120): it takes a mode only with its flag byte +0x944 + i set and in the adapter's
  4:3 list, so 1280x800 cannot be found. UNDECIDED: the flag bytes read 0 in every look at the HD window, before the try too, though that try applied 1024x768 by the same function; flag 7 or 6 set and
  +0x8B8 poked to 1280 / 1152 before NO: no change. 1.1 (1920x1080 world; flags set for the 32-bit entries 5, 6, 8, 9): the try asks but the screen stays 1920x1080; NO 2 times, the countdown 2 times:
  +0x330 back to 1920, +0x8B8 and the screen as before. (The question and the countdown: `docs\game\menus.md` "The menus parked".)

### Window mode path `[game]`
*26 Oct 2026, read from the code and verified in game.*
- The game creates its window at 0x5B32E5 (0x4246E0: `CreateWindowExA`, the style from the display settings' fullscreen
  byte: WS_POPUP or the windowed style; the HWND at `0x6679F4` and `exe::MainHwnd` 0x67ECA0) **before** 0x5B1300 loads the
  DACOM libraries (FLvibed, FLUF): a DLL cannot change the window's DPI awareness (fixed at creation); the exe's own
  awareness (HDE's manifest, the HIGHDPIAWARE compatibility flag, `__COMPAT_LAYER`) decides.
- **Every mode change goes through SetupScreen 0x4249C0** (`exe::SetupScreen`, `bool cdecl(HWND, request*, applied*)`):
  the start (0x424DD0, three fallback sizes), the Options screen and the restore path (0x424CE0 with the applied
  settings `exe::DisplaySettings` 0x679BC0), FLUF's Alt+Enter (a copy of 0x679BC0 with +0x25 flipped, applied = 0x679BC0).
  The settings: 0x28 bytes, +8 width, +0xC height, +0x25 fullscreen. Windowed: a request larger than the desktop is
  clamped (width x 3/4 width). The renderer's mode call (vt+0x30 of [0x5C6DE0]) writes what it applied into `applied`;
  then WindowStyle 0x424870 (`cdecl(HWND, bool fullscreen, w, h)`: render size 0x610850/54, fullscreen flag 0x6679F0;
  fullscreen = WS_POPUP + topmost at least the desktop's size, windowed = the style immediate at 0x42490A +
  AdjustWindowRectEx + `SetWindowPos(HWND_NOTOPMOST, size only)`). The applied settings feed the mouse capture (0x41E9EB,
  0x4201BF) and the window procedure's activation (0x5B2671): they must stay the real mode.
- InitializeEngine writes the applied size into PerfOptions.ini right after the first setup (0x5B1885, `exe::PerfOptionsWrite`; seen on HD
  Edition 0.8, 22 Dec 2026), so a size FLvibed set stays there: `chosen::KeepSize` holds the player's until a new mode has their word.
- **HD Edition's three modes** are the bytes above ("Window mode is baked into Freelancer.exe"); the choice `display_mode`
  (`core\game\choices\rows.h`) sets them in memory before the first display setup, so each can be had whatever the setup left.
- **A fullscreen size the monitor has no mode of** makes the start fall to 800x600 (the ladder in 0x424DD0). The options can hold one: the
  size of a borderless window under Windows' scaling (1536x864 for 1920x1080 at 125 %, a game without the DPI manifest). FLvibed asks for
  the nearest real mode instead (`winmode_rules.h` `Nearest`; unit test, never started in exclusive fullscreen).
- **A bordered window at the desktop's own size** hangs over the monitor's lower edge by its caption (3840x2160 at 200 %: 27 rows of the
  client): the game shrinks only a larger request. HD Edition's Windowed does the same. A capture of the window shows those rows of a movie
  white; at 1600x1200 there are none (22 Dec 2026). The first start with Windowed just picked takes the desktop's free area instead
  (`winmode_rules.h` `FitWindow`); a resolution picked after that stays as picked.
- **The mode can change in the running game:** SetupScreen called between two frames with the applied settings and another fullscreen
  byte or style (`winmode::Again`); windowed <-> borderless verified on HD Edition 0.8 with DxWrapper, Reset D3D_OK (22 Dec 2026).
- **FLvibed's borderless** (`display_mode` borderless where the exe is not so itself; `modules\display\src\winmode.cpp`, decisions
  `modules\display\src\winmode_rules.h`): the default on an install that is no HD Edition and has no d3d8.dll of its own beside the exe.
  Every request becomes windowed at the monitor's size and, after WindowStyle, the window becomes WS_POPUP at the monitor's
  rectangle (centred when smaller). A request whose fullscreen byte differs from the applied one is a toggle (FLUF's Alt+Enter):
  borderless <-> the game's bordered window. Verified (`research\experience\runs\borderless_2026-10-26\`, release, background; the
  provider as the setting of then, `borderless` 0 off / 1 auto / 2 always, chose it):

| Configuration | Provider | Window / render |
|---|---|---|
| vanilla 1.1, DPI-unaware, PerfOptions 1280x960 | flvibed | 1920x1080 logical = the whole 3840x2160 monitor, style 0x96000000, render 1920x1080 |
| vanilla 1.1 + FLUF order A / B, DPI-aware (`__COMPAT_LAYER=HighDpiAware`) | flvibed | 3840x2160 = client = render; two Alt+Enter setups: bordered 3846x2190 (client 3840x2139) -> borderless, Resets D3D_OK; M01 in space, HUD 2, FLUF's Debug Window in place |
| vanilla 1.1 + FLUF order A, unaware | flvibed | 1920x1080 logical, the toggles the same |
| vanilla 1.1, `borderless 0` | off | the game's bordered 1286x989 (client 1280x960) as before |
| HDE 0.7.1 instance 1 (borderless exe) | game | untouched 3840x2160, style 0x14000000 |
| HDE 0.7.1 instance 9 (bordered exe, 1600x1200) | wrapper (d3d8.dll, DxWrapper) | untouched 1606x1251 |
| HDE instance 9, `borderless 2` | flvibed | 3840x2160 borderless; HDE stored 3840x2160 in PerfOptions (restored by hand) |

### The interface's fit `[game]`
*18 Nov 2026, read in the code and the plugins' sources.*
- The game draws its whole interface (menus, docked screens, the flight HUD) through one UI camera 0x67DBF8 at a fixed
  angle of 27.216 degrees across the screen's width (FREELANCER_RE 0x67DBF8). Vanilla 1.1 keeps that angle at every aspect:
  wider than 4:3, its 4:3 frame fits the width and runs past the top and bottom (1.2 x at 16:10: the Options screen's MAIN MENU,
  the room bar and the flight HUD's bottom row cut off).
- HD Edition fits it to the height with two of Jason Hood's plugins, at run time (sources: research\tools\adoxa\jflpsrc\jflp.c
  1.27, `research\repos\HudShift\HudShift.cpp`; HDE's exe file still holds 27.216): both redirect the call at 0x424AD4 inside
  SetupScreen (after the mode is set, before the fonts and the camera's rectangle are rebuilt). JFLP: the camera's angle
  atan(ratio x tan 27.216 / (4/3)) written into 0x59D5A0's push, the gauges' bar width 4/3 / 8 / ratio, about 30 reads of the
  screen's width (the fonts' size, the contact list's clip, the crosshair, the news ticker, the nav map's picture) pointed at
  height x 4/3, the nav map kept at 27.216, and the cameras.ini read answered with the fitted angle. HUD Shift: the HUD's left
  and right groups and the main menu's buttons moved to the screen's edges by (ratio - 4/3) x 0.3825 interface units
  (`DATA\INTERFACE\HudShift.ini`: each item's address, side and scale).
- **cameras.ini puts the angle back at every entry to space**: 0x54AB40 calls 0x549830, which reads `[WinCamera]` into the UI
  camera through its vt+0x4C (0x40F5F0: `fovx` x 0.5 -> +0x98, the scales recomputed). A fit that only rewrites the build's
  push holds in the menus and docked until the first launch, then not in space nor anywhere after (seen 18 Nov 2026 on vanilla
  1.1, `research\experience\runs\fitshots\smoke1`: the flight HUD 1.2 x and pushed past both sides).
- FLvibed (`modules\display\src\interfacefit.*`) does the same where no plugin does (vanilla 1.1): the same values on every
  display mode wider than 4:3, the angle again after 0x549830; it leaves everything alone when the call at 0x424AD4 already
  leads elsewhere (JFLP / HUD Shift: HD Edition) or a site differs (FLUF writes the same ones). Not done: JFLP's five mouse
  reads (the cursor's speed by width; FLvibed's own cursor uses the same formula), its 3D cameras' angles, the cinematic
  ratio and the resolution list; HUD Shift's vertical shifts. (The 3D cameras and the cinematic ratio: next section.)

### The 3D views' angle `[game]`
*18 Nov 2026, read in the code, JFLP's source and measured in game.*
- Every 3D camera keeps its horizontal angle and takes the vertical one from the screen's aspect (docs\game\README.md "Cameras and
  projection" "Field of view"), so vanilla 1.1 wider than 4:3 shows the 4:3 picture's width and cuts its top and bottom
  ("Vert-"): the chase camera 70 degrees across at every size, 55.4 high at 4:3, 47.3 at 16:10, 43.0 at 16:9 (vanilla11c,
  `research\experience\runs\fovshots\before_vanilla`, the camera's own rectangle and scales). The letterboxed views (story
  cutscenes on the cutscene camera, room scenes, the dock / launch camera) keep 4:3's picture whole on vanilla: the bars stand
  at W / 1.85, so on a wider screen they are thinner and the same 1.85 picture is taller on screen (vertical 41.5 at every size).
- HD Edition (JFLP) makes every view "Hor+": the vertical angle of 4:3, the picture widened at the sides, the letterbox's bars
  as high as at 4:3 (cinematic ratio 1.85 x ratio / (4/3)) and the picture between them widened too.
- FLvibed (`modules\display\src\viewfit.*`) does the same for vanilla 1.1, only where the interface fit is FLvibed's (no JFLP /
  HUD Shift / FLUF) and the cameras' fovx read and JFLP's thorn.dll sites are the files' own: the flight cameras through their
  own `fovx` key (as cameras.ini sets them, the resting angle +0xC8 with it) at every display mode and after every cameras.ini
  read; the room / script camera's projection after each of the game's three rebuilds (its angle 0x556CE0, near 0x556E00,
  the letterbox 0x41A140), its stored angle +0x14 left the game's 4:3 one; the cinematic ratio and the LOD tangent as JFLP.
- **Why the room camera keeps its 4:3 angle** (found in game 18 Nov 2026, first build): the game copies that camera's angle
  back through its getter (vt+0x18) and later sets it again - a camera move's start (0x44BA60 -> +0x138C, also compared with
  the target slot's), a scene's saved camera (0x455290 -> +0xA0, restored at the scene's end by 0x4554C0), 0x44C290, 0x44BE5A.
  With the fitted angle stored, the copy came back fitted twice: Manhattan's room after the arrival scene 78.3 x 54.0 degrees at
  1280x800 instead of 68.3 x 46.0. The game's projection reads the vertical angle and the aspect (CamProject 0x422910:
  vt+0x1C, vt+0x28), not +0x14. Freelancer-Decomp's own Hor+ port gives +0x14 the same meaning (`room_camera.cpp`
  RebuildPlaneX, "+0x14 is the 4:3 angle the widened +0x24 came from"); picking (Unproject 0x556950) uses the scales.
- **Verified in game** (18 Nov 2026, vanilla11c, release build; `research\experience\runs\fovshots\after_vanilla`): at
  1280x800 and 1920x1080 every view's vertical angle equals 4:3's within 0.07 degree (flight 55.413; base rooms 45.986;
  cutscene and docking camera 41.42 / 41.44 against 41.50 and room scenes 28.27 / 28.28 against 28.32 - the bars' whole
  pixels), 1024x768 unchanged, the guns' aim point on the cursor within 0.1 px (chase, cockpit, turret). HD Edition: not
  installed, its values unchanged. Frames: `build\package\issue-frames\vanillafix_v3\`.
- HD Edition itself (JFLP, measured, not changed by FLvibed): a base room's own camera (room data, never through
  cameras.ini or thorn.dll) stays Vert- (59 x 38.9 at 16:10), and the cutscene / docking cameras (not in cameras.ini) keep
  70 degrees under the taller bars (35.0 high at 16:10, 31.6 at 16:9, against 41.4 at 4:3).
- **The player's own angle** (setting `fov`, 19 Dec 2026; the rules `core\game\fov_rules.h`, the writer
  `modules\display\src\fov.cpp`, on the original `viewfit.cpp`): the cockpit, chase, turret and rear cameras alone, their
  tangents times tan(fov / 2) / tan 35 over the angle their owner left in them, through the same `fovx` key. The number is
  followed by "!": the game's atof stops there and JFLP takes such a number as it stands (`jflp.c` Fovx). Then +0x98 is read
  back: another answer means another mod sets the angle (FLUF's jump at 0x40F617, JFLP's `nofovx`), the cameras already written go back, and the setting does
  nothing. A change in flight calls 0x549830 again (it only hands cameras.ini's keys to the cameras; JFLP calls it at a
  change of resolution), so the owner's angles come back first and one detour serves every moment. The LOD tangent follows
  on the original; on HD Edition it stays JFLP's.
