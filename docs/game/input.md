# Input and cameras: mouse, keyboard, commands, cameras, the HUD's controls

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Mouse*: FLvibed's raw mouse · Hiding the arrow · FLSharp's cursor_fix · The current cursor [0x616858]
- *Keyboard / commands*: Accept / back
- *Cameras and projection*: Which camera is current, by the camera set · The game's camera sits inside a big hull · The world's depth buffer at the UI pass's start · Field of view
- *The flight HUD's controls and the pad's commands*: The HUD's named controls · Commands · Where the game's own HUD puts its warnings · Under HUD 2 · Key names · The contextual fade and the debug states · Ship outlines for the threat sphere · A model's file: ships, solars, mines, the wire lines · NPC ship and rank icons

## Mouse
| Address | Meaning |
|---|---|
| 0x616840 / 0x616844 | cursor X / Y in render pixels (FL's own software cursor) |
| 0x616848 | wheel (notches) |
| 0x616850 | buttons: bit0 L, bit1 R, bit2 M (… 8 buttons) |
| 0x616858 | ptr to current cursor; name string at +4 (`arrow`, `cross`, `talk_story`, …; see DATA\mouse.ini) |
| 0x6167B8 | mouse object (`this` for the functions below) |
| 0x6167C8 (+0x10) | `IDirectInputDevice8A*` (vtable idx 9 GetDeviceState, 10 GetDeviceData) |
| 0x6167CC (+0x14) | flags: bit0 captured, bit1 absolute axes, bit4(0x10) clamp at edges (fullscreen) instead of releasing, bit6(0x40) buffered reads give buttons only (motion from GetDeviceState) |
| +0x24 / +0x28 | DI buffer size / buffer ptr; +0x2C DIMOUSESTATE2 (immediate) |
| 0x41F150 | per-frame mouse poll + cursor draw (called inside UI rendering, before the cursor). Prologue `64 A1 00 00 00 00` (6) |
| 0x41FA10 / 0x41FD90 | buffered read / immediate read |
| 0x41F970 | edge handling: clamp (flag 0x10) or report "left window" ⇒ release |
| 0x4201A0 | (this, bool) capture/uncapture: sync with OS cursor, ShowCursor |
| 0x420350 | (bool capture, w, h, fullscreen) ; 0x424C60 `SetMouseCapture(bool)` wrapper. Each capture writes flag 0x10 from its `fullscreen` argument (0x420541: `shl bl,4` into 0x6167CC), which the callers take from the fullscreen flag 0x6679F0 - so a borderless window (fullscreen 0) releases the mouse at every screen edge and recaptures it with a jump. FLvibed sets 0x10 while the game window covers its monitor (`dimouse.cpp` ClampInBorderless; verified by the maintainer in game 26 Oct 2026) |
| 0x4207B0 | button event dispatch (key codes -1-i for button i, double-click via GetDoubleClickTime / 4 px) |
| scale | pixels = DI counts × width × 0.00125 (double 0x5C9680) × float [0x6107D0]; wheel = lZ / 120 |
- **The game's DirectInput mouse carries a speed-dependent gain (measured 14 Nov 2026 under the maintainer's hand):** against a Raw
  Input listener's counts the game's cursor travels about 3-4 px per raw mouse count at slow speed and 5.7-7 px at fast speed,
  with FLvibed's pad reading on, off, and with FLvibed.dll not loaded at all (recordings `research\experience\mouse_gain_2026-11-12\mouse_gain_4.csv`,
  `mouse_gain_5_baseline.csv`, `mouse_gain_6_no_flvibed.csv`; local, git-ignored). The cause is the lead's reading, not proven: Windows' "Enhance pointer
  precision" reaching the game's DirectInput mouse. A background game start (14 Nov 2026, instance 21, main menu and SaveC706 in space)
  found no raw input registration in the process before FLvibed's (`GetRegisteredRawInputDevices`: none), so at least while the game
  is behind DirectInput does not read the mouse through Raw Input; a game in front (device acquired) was not checked.
- **FLvibed's raw mouse** (`mouse_raw`, default 1; `core\host\dimouse.cpp`, the per-read rule `core\host\rawmouse_rules.h`): a Raw Input
  listener of the host (its own thread, a message-only window, usage page 1 usage 2 with RIDEV_INPUTSINK, never RIDEV_NOLEGACY)
  counts the mouse's own relative motion while a window of the game's process is in front; the read that carries motion
  (GetDeviceState while flag 0x40 is set, else the buffered X / Y events) takes those counts in place of the device's lX / lY,
  1 raw count = 1 DirectInput count, so the scale above still applies; lZ and the buttons stay DirectInput's. It registers only when
  nobody in the process holds the mouse's raw input, checks once a second that the registration is still its own, and falls back to
  the game's own motion on an absolute event (tablet, remote desktop, a VM's mouse), when it cannot start, and when it stays silent
  250 ms while DirectInput moved on 3 reads. Debug `state`'s `dimouse` line: `raw=`, the event counts, the reads by source.
- Freelancer reads the DirectInput mouse only while it is the foreground window (cooperative level):
  injected mouse movement needs focus, command/key injection does not. A background test game does not call GetDeviceState at
  all (`dimouse` `stateCalls=0` in the menu and in flight, 14 Nov 2026).
- Windowed modes release the mouse at the window edge (0x41F970).
- **Hiding the arrow (verified in game 25 Oct 2026):** 0x41F150 is two halves - the mouse
  poll (buffered / immediate reads, the edge handling, the button events, up to 0x41F30A), then the cursor draw, which
  runs only while the byte **0x6107DC** (`exe::CursorShown`; getter 0x41DD90, setter 0x41DDA0(bool)) is set: the
  cursor object [0x616858] (+0x24 its mesh, +0x50 its blend mode) drawn through the DALib pipeline's render states and
  0x41D9C0 at [0x616840]/[0x616844], then the trail. FLvibed's host clears that byte around the game's call
  and puts it back (the pad screens with the pad cursor hidden): the poll, the hit test and the hover run as before (the
  hovered control's cursor name still changes), only the arrow is not drawn.
- **FLSharp's `cursor_fix`** (HDE repository's build, not 0.7.1's) hooks 0x41F30A; its hook returns the same flag unless the cursor is outside the window (source read). `exe::CursorShown` and `exe::CurrentCursor` are anchored on the setter 0x41DDA0 and the name getter 0x41DDB0, clear of it.
- **The current cursor [0x616858]** (`exe::CurrentCursor`, read from disassembly 25 Oct 2026): the poll half never reads
  it (first read at 0x41F317, after the CursorShown gate at 0x41F30A); written at 0x41DF07 / 0x41E6FE. FLUF's ImGui
  cursor (it NOPs 0x41F33E-0x41F6E9) draws the arrow this names at [0x616840]/[0x616844] and ignores CursorShown, so
  FLvibed's hide also clears it around the call when its hook wraps FLUF's handler (`docs\compatibility\fluf.md` 8).

## Keyboard / commands
| Address | Meaning |
|---|---|
| 0x577850 | `bool __cdecl WinKey(UINT msg, WPARAM, LPARAM)` — FL's keyboard message handler (WM_KEYDOWN/UP/CHAR/SYS*) |
| 0x576410 | `bool __cdecl HandleKey(int cmd, int category)` — dispatch to registered handlers; category 1 = keyboard (respects focus handler). Prologue `81 EC 80 00 00 00` (6) |
| 0x67C290 | u8: current event is key-down (1) / key-up (0) — set this before calling HandleKey |
| 0x67C27C / 0x67C280 / 0x67C278 | current vk / modifiers (1 shift, 4 ctrl, 0x10 alt) / current cmd |
| 0x67C284/88/8C | last msg / wParam / lParam ; 0x67C291 repeat flag |
| 0x5784A0 | `bool __cdecl IsCmdHeld(int cmd)` — polls bound keys (GetKeyState / mouse bits). Prologue `8B 0D 58 C2 67 00` (6). Used e.g. for USER_FIRE_WEAPONS (0xC7) at 0x51D115 |
| 0x67C258 | keymap list sentinel; node+8 = entry {cmd, ids_name, ids_info, event mask (1 down, 2 up, 4 repeat, 8 shift_ignore), ?, keys_begin, keys_end}; key = {int key (vk, or -1 L/-2 R/-3 M mouse), u32 mods} |
| 0x614DD8 | `const char*` command name table (index = command id, 0..0xCB; USER_NONE=0 … USER_SCREEN_SHOT=0xCB) |
| 0x67C3A4 | handler registry (map cmd → handler objects; handler vt[0](cmd)) |
| 0x67C3AC | keyboard focus handler (ptr into the modal window object that owns keyboard focus) |
| 0x577F50 | translate key binding to display text (FLUF) |
| 0x576B60 / 0x5772D0 | keymap load / save (FLUF) |
- Raw keys go first to UI as `HandleKey(USER_KEY=1)` (vk in 0x67C27C); if unhandled, bound commands
  are dispatched. Menus (options, dialogs) react to raw Escape; bases have no Escape menu —
  the game menu is `USER_PAUSE` (F1). Commands with no key bound can still be fired via HandleKey.
- Send injected commands with their keymap event mask: keydown-only commands toggle twice if they
  also receive the key-up.
- **Accept / back (from decompiled code, Ghidra 29 Oct 2026; not verified in game):** there is no single accept /
  cancel routine. Command ids (the name table 0x614DD8): USER_CANCEL 0x0F (keymap key 27), USER_ENTER 0x11 (key 13),
  USER_NO 0x12, USER_YES 0x13 (all in `IDR_ALWAYS_PRESENT`). Each screen registers a key-handler object per command it
  wants (the registering member 0x5760D0, its destructor 0x576010; ~50 constructors call it); HandleKey 0x576410 asks
  them (vt[0](cmd), focus-restricted for category 1) until one returns true; an untaken USER_CANCEL pops the top of a
  stack at 0x67C270 and calls it with 0x10. The pause menu (`PauseInitElements` 0x4A6BA0) registers 0x11, 0x0F and
  0x14 (handler 0x4A7070: back to the game on any of them); the NN offer dialog registers 0x0F (0x4A6600). Buttons are
  activated by their mouse handlers (IconButtonClick / TextButtonClick / FrontButtonClick / MainMenuButtonClick in
  flexe.h), not by a key. So the one game-side place to swap accept / back would be HandleKey (cmd 0x0F <-> 0x11) -
  which would also swap flight's USER_CANCEL and the scene skip: FLvibed's `confirm_button` stays a pad-side role
  remap (the UI build record 5, private). **Who registers what** (the 52 calls of 0x5760D0 and their pushed command, 29 Oct 2026):
  USER_ENTER only in five screens - the exit (Alt+F4) dialog 0x471810 (`ExitFrame`, YES / NO / CANCEL / ENTER), the
  "please wait" box 0x472230 (NN_NetworkOperation, not an exit variant; CANCEL / ENTER), the error dialog 0x4725B0 ("Freelancer Encountered an Error",
  CANCEL / ENTER), the delete-save confirm 0x4883B0 (`Confirm_deleteBox`, YES / NO / CANCEL / ENTER) and the pause
  menu; the text prompt dialog 0x472AB0 (`PromptFrame`) takes YES / NO / CANCEL; about twenty other screens take
  USER_CANCEL alone. So Enter is no general "accept" in the game: the main menu, dealers, Options and the NeuroNet
  windows act on mouse clicks only (a probe of HandleKey(17) per screen would confirm it in game).

## Cameras and projection
- 3D camera objects (current one at [0x679738], e.g. chase 0x678D48) share the UI camera layout: +4 3x3
  rotation (columns = camera axes, looks along −z), +0x28 position, +0x68/+0x6C pixel center, +0x78/+0x7C
  scale (±2056 at 2160p), +0xA4 near plane. pixel = center + scale × (view.xy / −view.z), view = Rᵀ(p − pos).
- UI camera: see 0x67DBF8 below (same formula, scale ±2800 at 2160p).
- **Which camera is current, by the camera set** (verified in game 21 Nov 2026, HDE 0.7.1, instance 21, 1920x1080, lane sphere3,
  threat sphere step 3; `research\experience\threat_sphere\s3_facts_20261121\run.log`): [0x679738] read 0x678D48 in the chase view, 0x678BA4 after
  USER_COCKPIT_CAMERA_MODE, 0x678F60 after USER_AUTO_TURRET, 0x679098 with the rear view latched (pad RS held, holds_as_toggles):
  exe::CameraSet (0x678B98) + 0x1B0 / + 0xC / + 0x3C8 / + 0x500, the set's offsets in "Field of view" below (core\game\screens\
  threat_screen.cpp KindOf). USER_COCKPIT_CAMERA_MODE toggles cockpit and chase; USER_CHASE_CAMERA_MODE sent in the cockpit
  view left the cockpit camera current. Turret view off came back to the camera before it (the cockpit there).
- **The game's camera sits inside a big hull** (measured in game 21 Nov 2026, HDE 0.7.1, instance 4, 1920x1080; lane holoprox
  9a314fad, the threat sphere design v2.3; log `research\experience\threat_sphere\cap2.log` "giant gunboat" / "giant transport"): flying
  the Rheinland gunboat `rh_gunboat` or the armoured transport `ge_armored`, the game's own default view puts the camera
  0.5-1.2 m from the ship's middle against a physical radius of 51.1 m / 21.7 m (the log's `view=cockpit` is the prototype's distance guess, not the
  game's camera pointer at 0x679738, which was not read there);
  its other view stands about 56.6 km off (cam_dist 56625) with no ship on screen. So a "camera inside the hull" happens in
  the stock game, and a view rule that assumes the ship is seen from outside must not.
- **The world's depth buffer at the UI pass's start: cleared while the game's HUD is on** (measured in game 29 Nov 2026,
  HDE 0.7.1 through dxwrapper, instance 33, 3840x2160, chase view, HUD 2; the depth probe `core\game\depthprobe.cpp`, run
  `research\experience\depthprobe\2026-11-29\`). The device's depth surface is D24X8 (format 77), 8x multisampled.
  - Two Clears a frame, each of the whole viewport (no rectangles, viewport 0,0 3840x2160, Z 1.0): target and depth at the
    frame's start, then depth only (flags 2) between the world pass's return (`exe::WorldPass` 0x51C200, back at 0x51B275)
    and 0x59E300's entry. The second is the camera draw's `0x4215E0(0x100)` while option 10 (the game's HUD) is on
    (0x51B275..0x51B288); with option 10 = 0 it does not come.
  - Opaque pre-transformed quads (XYZRHW, ZENABLE 1, ZFUNC LESSEQUAL, ZWRITE off) behind a station 3.4 km off and behind a
    fighter 150 m off: on the world pass's return the station and the fighter hide them; at 0x59E300's entry nothing does,
    not even the player's own ship (a full-screen quad at a view depth of 6 km covered it); at that entry with option 10 = 0
    the station and the ships hide them again. So a depth-tested HUD draw belongs on the world pass's return, before the
    HUD camera's draw (0x51DAA0), never at FLvibed's under-HUD point.
  - The world's projection, read on the world pass's return: VIEW = identity (the camera is folded into each object's
    WORLD), left-handed, x = sx / (W/2), y = -sy / (H/2) (1.07111, 1.90420 at 3840x2160), and a **finite** far plane:
    P[10] = f / (f - n) = 1.00007319, P[14] = -n f / (f - n) = -3.00021958 with the camera's near 3 m (+0xA4) and far 41000 m
    (+0xA8, `exe::CamSetClip`). 41000 = 1000 + the draw range [0x6164D0]: in New York in HDE 0.7.1 (29 Nov, 3840x2160)
    [0x6164D0] read 40000 and [0x6164D4] (the space draw far) 41000; the exe's own default is 20000 / 21000, and what set
    40000 is unknown (not read; the depth study's game check 1 of 29 Nov, in the design folder navline_rnd). So
    depth = f / (f - n) x (1 - n / z). A full-screen quad at 6 km built with an infinite far (depth 1 - n / z) tested about
    0.8 km too near: it wrongly covered the station in front of it (nearer than 6 km); built with the camera's far it did
    not. Build z from the camera's near and far at the draw.
  - At 0x59E300's entry the device holds the last pass's matrix: the world's only some of the time (169 of 204 frames in
    calm flight, 18 Nov), else a HUD 3D view's (x 1.62, y 2.593, near 0.1, Z off) or a flat 2D pass's (2 / W, -2 / H).
  - Issue 86's prototype frames (18 Nov, 1280x800; folder proto86 of the main checkout's build), once read as its ring behind
    the hull, are not depth (cleared here). Unexplained: the ring a band of blocks, ships in its gaps a guess.
- **Field of view** (read 18 Nov 2026 in HDE 0.7.1's exe = v1.1 code; Freelancer-Decomp `docs\re\deviations.md` WIDESCREEN as the
  lead). Every 3D camera stores its **horizontal** half-angle and takes the vertical one from its rectangle, so wider than 4:3 the
  picture keeps its width and loses top and bottom ("Vert-"). Flight cameras (the space state's set 0x678B98 = `exe::CameraSet`:
  cockpit +0xC, chase +0x1B0, turret +0x3C8, rear view +0x500, death +0x60C, cutscene +0x760, static +0x9A4, docking +0xA9C):
  +0x98 half-angle x, +0x9C y, +0xA0 aspect, the ctor 0x51B2F0 sets 35 and caches it at +0xC8; cameras.ini (0x549830, at every
  entry to space) knows only `[WinCamera]`, `[CockpitCamera]`, `[ThirdPersonCamera]` (the chase camera), `[TurretCamera]`,
  `[RearViewCamera]`, `[DeathCamera]` and hands each key to the camera's vt+0x4C (game cameras 0x51B3F0: 0x40F5F0's `fovx` /
  `fovy` / `znear` / `zfar`, then +0xC8 = the new angle); the jump tunnel's draw puts +0xC8 back (0x51C252). Vanilla 1.1's
  cameras.ini has `[ChaseCamera]` (not a header the game knows: the chase camera keeps the ctor's 35) and fovx 70 for the cockpit
  and death cameras; HDE's lists all six (fovx 70: JFLP answers every read with its angle, 0x40F617). The cutscene camera
  (ScriptCamera, 0x51E4C0) takes only the script's transform, not its fov. Room and story-scene cameras (FRoomCamera, room
  +0x500): 0x556CE0 `cdecl(camera, half x)` sets +0x14 half x, +0x24 its tangent, the vertical +0x18 / +0x28 from the rectangle
  (vt+0x14), the scales +0x38 / +0x3C; callers: the room's own angle (0x4496B0, room data +0x1FC), the Thorn camera pool
  (0x668B00, 0x40-byte slots: camera, pos, orientation, +0x34 half x; active index 0x66D100; SetFov 0x450B40 stores the slot and
  pushes it when active, GetFov 0x450C00 returns the slot; the pool's SetAspect slot is a no-op, so a scene's `hvaspect` never
  reaches the exe), the room's camera moves (start 0x44BA60 keeps the camera's current angle, vt+0x18, at +0x138C and compares
  it with the target slot's; 0x449990 interpolates), 0x44C290, 0x4554C0. 0x556E00 (near) and the room letterbox 0x41A140 rebuild
  the tangents from +0x14 / +0x18. The **letterbox** (0x41A140 room, 0x41A420 flight; amount 0x6166B0) narrows the rectangle to
  the full width and height W / [0x5C9020] (1.85, `exe::CinematicAspect`). The LOD ranges' angle is the double 0.700208 (~tan 35, a literal) at 0x5C7410
  (`exe::LodFovTan`, read at 0x401FD5 / 0x4020FB). JFLP (jflp.c 1.27) makes them all Hor+: every cameras.ini fovx answered with
  2 x atan(ratio / 2 / (4/3 / 2 / tan 35)) (unless "!"), the scripts' fovh in thorn.dll (+0x21537, +0x9367, +0x69A4) when
  hvaspect is 1.33 or 1.85, the cinematic ratio = ratio x 1.39, the LOD tangent = tan of the fitted 35. **Measured 18 Nov 2026**
  (each view's current camera, its rectangle and scales; `research\experience\runs\fovshots\before_*`): HDE 0.7.1 keeps 4:3's
  vertical angle in flight (55.4 at 16:10 and 16:9) and in room story scenes (28.3), but not in a base room's own camera (room
  data, never through cameras.ini or thorn: 59 x 38.9 at 16:10 against 59 x 46.0 at 4:3) nor on the cutscene and docking
  cameras (space story scenes, launch / dock: 70 across, 35.0 high at 16:10, 31.6 at 16:9, against 41.5 at 4:3: the ratio's
  taller bars over an unfitted angle). The room camera's angle is copied back through its getter and set again by the game
  (a camera move's start 0x44BA60 -> +0x138C, a scene's saved camera 0x455290 -> +0xA0 restored by 0x4554C0, 0x44C290,
  0x44BE5A); the projection reads vt+0x1C (+0x18) and vt+0x28 (+0x2C) (CamProject 0x422910). FLvibed's equivalent for
  vanilla 1.1: `modules\display\src\viewfit.*` (`docs\game\engine.md` "The 3D views' angle").

## The flight HUD's controls and the pad's commands
*Verified in game 25 Oct 2026, HDE 0.7.1, SaveC702.*

What the pad HUD layer (`modules\controller\src\impl\padhud.*`) and the bindings presets (`presets.*`) rely on; the
addresses and structures are in `docs\game\README.md` "UI (NeuroNet / FlControl family)".

### The HUD's named controls (`uiitems`; names as the game registers them)
| Control | What | Pad badge |
|---|---|---|
| `ManeuverButton0..3` | the maneuver bar, left to right **free flight, goto, dock, formation** (the keymap's IDR_SPACE order) | B, A (goto or dock: whichever applies to the target), A hold |
| `ManeuverCruiseButton` | the cruise box hanging under the bar's left end | Y |
| `NNNavmapButtonRoot`, `NNInventoryButtonRoot`, `NNMissionLogButtonRoot`, `NNPlayerInfoButtonRoot`, `NNHelpButtonRoot` | the NeuroNet box, top right | View on the nav map |
| `SwitchToContactList` | the contact list's expander (the target panel's right button) | LB |
| `ImportantFilterButton`, `ShipsFilterButton`, `SolarFilterButton`, `LootFilterButton`, `AllFilterButton` | the expanded list's filters | LB on the first |
| `NextEnemyButton`, `TargetCloseButton`, `StatusCloseButton` | the target panel's next-enemy and close buttons | RS click |
| `HudRepairButton`, `UseBatteryButton` | nanobots and shield batteries (the counts beside them) | D-pad up / down |
| `HudWeaponGroupButton` x3 (the same name three times, left to right groups 1 / 2 / 3) | the weapon groups; the active one lit yellow | Y above the active one |
| `HealthBar`, `ShieldBar`, `PowerBar`, `HUD_Core` | the gauges (images, not buttons) | - |
At 4K the HudShift layout puts the maneuver bar at x 111..939 (buttons 78 px half extents at depth 0.5), the NeuroNet
box at 3377..3776, the weapon group buttons at 3522..3712 (30 px half extents). Anchor on the controls by name, never
on positions: HudShift moves them.

### Commands (keymap.ini `nickname`; `fl.h` USER_*)
- A command need not be in the key map: the game takes it by id (the slide's handler at 0x4D80A4). `USER_MANEUVER_SLIDE_EVADE_UP` / `_DOWN` are in HDE's map, not vanilla's or a mod's on it; with no map row a hold still needs its key-up, or the slide stays set (0x4D812D re-reads the held commands only on a key-up). Flown on FrontierSpace (`tests\game\strafe_release.ps1`); vanilla's map read, not flown.
- `USER_AUTO_TURRET` (0xBF, the H key) = **turret view**, a toggle (keydown only). Leaving it, the game also sends
  `USER_LOOK_ROTATE_CAMERA_RESET` itself. The pad holds it: on at the hold, off at the release.
- `USER_WEAPON_GROUP1..3` (keydown) make a group the active one; the HUD's group button lights it (group 2 lit
  after the pad sent GROUP2). `USER_FIRE_WEAPON_GROUP1..3` fire one group each: keymap `state = keydown`, no repeat, and
  the handler (0x4DCC60) fires once per keydown, so the game does **not** poll them as held the way it polls fire-all
  (0x51D115). The pad sends a keydown every frame while the trigger is held (`HoldFireGroup`); the guns' own refire sets the
  rate (shot count on SaveC706, 5 Nov 2026: 12 in 3 s at refire 0.25, 24 in 3 s at 0.12; one shot a pull before; GitHub issue 14). `USER_ASSIGN_WEAPON_GROUPn` stores the current selection into a
  group. The pad sets groups with the action wheel's EDIT GROUPS (USER_TOGGLE_WEAPONn + USER_WEAPON_GROUPn;
  `docs\game\README.md` "Weapon groups"). No key is bound to any of them by default (keymap.ini).
- `USER_MANEUVER_FREE_FLIGHT` **does not disengage the cruise engine** (cruise stayed on after it, 25 Oct 2026): the
  pad's cancel button sends `USER_CRUISE` as well when the engine is engaged (`flight::ReadModel` cruiseEngaged).
- `USER_REARVIEW_CAMERA_MODE` and `USER_AFTERBURN` / `USER_MANEUVER_BRAKE_REVERSE` are keydown + keyup commands: a
  "look / thrust while held"; the game's own handler turns an afterburner press into `USER_AFTERBURN_ON` / `_OFF`.
- `USER_CLEAR_TARGET` reports handled = 0 with nothing to clear (harmless).
- `USER_RADIO` (keymap P, keydown) is the game's hail: its key name is ids 1971 "RADIO", its help 3239 "Hails the
  targeted ship." (research\game\strings\resources.tsv). The action wheel's COMMS slot sends it (phase D, 25 Oct 2026); what
  it does to a single-player target is the game's own business (not measured yet).
- The phase D flight modals (picker / wheel / goal panel, `modules\controller\src\impl\picker.*`, `wheel.*`, `goals.*`) select
  targets through `space::SetTarget` (the contact list's own USER_SET_TARGET action, filter-independent) and the objective's
  navmarker through `space::SelectFirstWaypoint`; the wheel's CONTACT FILTER clicks the HUD's own filter buttons
  (`ImportantFilterButton` .. `AllFilterButton`, `SwitchToContactList` first while the list is collapsed) through `uiclick`.
- The flight cursor's name is `cross` over nothing; over an object it names the object's relation (`hostile`, `fire`,
  `neutral`, `fire_neutral`, ...): the pad's "target the object under the reticle" (RS click) clicks only when the name is
  neither `cross` nor `arrow`, through the game's own click selection (as `fire_target` does).
- With a NeuroNet window (the map) open in flight, a FOCUSED game renames its cursor from `arrow` to `cross` about 0.85 s after
  the stick stops or moves (issue 91's video, 15 Nov 2026); a background game keeps `arrow`, so background tests never see it.
  HUD 2 reads that `cross` as the page's arrow (`core\game\hudwake.h` PageCursorName). The game's cursor table: count
  [0x616740], entries from 0x616744 (name at +4), the setter's write to exe::CurrentCursor at 0x41DF07.
- The game refuses a dock request past its range (10 km in vanilla and mods on it, 50 km in HDE 0.7.1): the autopilot flies there by the game's Goto first (`tests\game\dock_far.ps1`).
- The game's dock range (`space::DockRange`, HDE 50 km) is the world prompt's "dock in range" test; the tractor's
  reach (`ai::Self::tractorRange`) the "loot in reach" test.
- **Where the game's own HUD puts its warnings** (18 Nov 2026, the reticle replacement's round 4): its warning
  words (CRUISE ENGINE CHARGING, Cruise Disrupted) are one text control, `CruiseProgressText`, at (-0.243, -0.263),
  0.485 x 0.04, font SubHeader (Freelancer.exe 0x4D5DDE, the floats 0xBE78D4FE / 0xBE86A7F0 read in the binary 21 Nov
  2026; Freelancer-Decomp `hud_cruise_progress.cpp:55`): on the classic HUD at 1280x800 the line stands at y 690 of 800,
  **0.36 of the screen height under the middle** (`build\package\issue-frames\reticle_v4\2_warning_card_as_far_as_the_games_own_1280x800.png`;
  4K not measured apart). Its warning icons (`MissileAlert` at (0.126, 0.213, -0.6), `TrailAlert` mirrored, 0x4E9904;
  Decomp `hud_targetable_objects.cpp:201`) sit in the top corners (live x 0.183 at 16:10, 0.224 at 16:9; about 0.6 H
  out by an older measure, no frame of one). The shield and hull have no warning words at all, only voice lines (Decomp
  `client_equip_fx.cpp:1118`, `client_gameobj.cpp:3406`).

### Under HUD 2
*25 Oct 2026; `modules\hud\src\hudvis.*`, `..\UI_HUD2.md`.*
HUD 2 hides the six panel roots above (`HUD_Maneuvers`, `NN_MainButton`, `HUD_Target`, `HUD_ContactList`, `HUD_Status`,
`HUD_Core`) and the cruise line (`HUD_CruiseProgress`) by their state byte, so **none of these controls is drawn or
hit-testable while HUD 2 shows**: commands still work (the keymap and the pad send them), clicks on the hidden buttons
do not. Exceptions: the NeuroNet box returns while one of its windows is open (the nav map, inventory, log, player
info, help live under `NN<name>Button`), and it takes the cursor then: the pad's HUD hit suppression stops while a
NeuroNet window is open, whoever flies (`docs\game\README.md` "The pad's HUD hit suppression"); the cruise line stays while the engine is disrupted ("Cruise Disrupted - n").
The arrival / zone line (`NN_ArrivalText`), the comm window, the scanner window, the chat, the indicators and the damage
arcs stay native. The 3D target and ship views can be drawn without their panels (the ship's: `hudvis::DrawShipAt`). Facts:
`docs\game\README.md` "UI" > "The flight HUD's roots and hiding them".
The box returns for any shown switch button (`NN<name>Button`, bit 1), and a shown switch with no window draws its own icon
(the same mesh as the box's button): a classic nav map or log icon stood alone above HUD 2's target card after a load from the
pause menu with the map open (21 Nov 2026). The switch had been shown by FLvibed's own autopilot bar button, whose
remembered address the new HUD's switch button had taken: a native button of FLvibed's is now ours only under its window with
its name (`core\host\uibtn_rules.h`; `docs\game\README.md` "The NeuroNet windows are inside NN_MainButton"). The same
reuse reached hudvis's own cache of the box's switches and icons (the root itself rebuilt at its old address): a cached
switch read "NNNavmapButtonRoot is open" on instance 12, so the cache is now checked by name every frame
(`core\ui\hud2_roots.h` NNSwitchName / NNArtName). The maintainer's second remnant, the log's star (`NN_storystar.3db`)
above HUD 2's LB TARGETS prompt, is the same: instance 12 logged "NNMissionLogButton is open (state 0B)" one second after a
load from the pause menu (07:14:35).
A third road to the same icon needs no load: every window close ends with a second slide in which the closing window's switch
flies back to the box drawn by its own icon (`docs\game\README.md` "The NeuroNet windows are inside NN_MainButton"), so for
0.3 s after each close (F5-F9 seen) that window's classic icon crossed the top right under HUD 2. The box is kept
while a window closes (its slides step only while it shows), and the closing switch's draw bit is cleared each frame then
(`modules\hud\src\hudvis.cpp` HideClosingIcon). The close's first slide, the window's own background shrinking toward the
screen centre for 0.3 s after HUD 2's page had gone, is the box's child `ScaledBackground` (+0x508, built per slide, freed at
its end): hidden by its draw bit each frame while the box is kept (hudvis.cpp HideSlideBackground, the classic shrink fix; slides at 3 s,
F5-F9: drawn before, state 09 and no frame after). Docked the box is the game's (HUD 2's skin hides its art, UI_HUD2_SKIN.md row
27) and the switch keeps no root, but the slides are the same: the shrinking background drew after every docked close (5 of 5 at
Manhattan); it is hidden there the same way, the box taken from the manager's pointer `exe::NNManager` with its vtable checked
(hudvis.cpp HideDockedSlideBackground). The second slide docked flew the closing switch's icon over the room too (the
maintainer's find): with no cached switches there, the switch at +0x50C is taken only while it hangs under that box with a
switch's name and is not the open window's, and its draw bit is cleared each frame (hudvis.cpp HideDockedClosingIcon).
The docked room bar's and box's icons (NavBar `ButtonControlN` / `RoomControlN`, the box's `NN...ButtonRoot`) stood under HUD 2's
words only covered by their plates, and the skin left the docked frame out while a NeuroNet window closed (the empty plates of
26 Oct 2026), so the game's icons showed for the close's two slides, ~0.5 s after every F5-F9 close. Now the frame
stands through the close under the skin, and each button a word stands for loses its draw bit for the game's UI pass alone, from
the skin's under pass to the strip's slot after it (uiskin.cpp HideWordIcons / GiveWordIconsBack, nnstrip WordControls): every
read outside the pass (the words' own fit, the plates, the hit test, the harness) sees the game's own state; where the words do
not fit the game's icons stay.
The docked opens (fixed 22 Nov 2026): a docked window shows at its open's end inside the game's
update, after HUD 2's Update read the rooms, so the UI pass drew it once with its art before the page stood. `basepage::Claim`,
from the under pass (after the game's update, before its UI pass), runs that Update at once when a window stands that is not the
page's yet: the page parks it, places the board's text and draws in that frame. Nothing is hidden from the game's draw (the first
try hid the window for its first passes and the board's description came out cut). The board's rich
text has no pixel box before its first draw: it is placed from the UI camera's projection of its place (`docs\game\windows.md`
"A rich text before its first draw"). The room bar's own slide background (`docs\game\README.md` "The room bar has a slide of
its own") loses its draw bit each frame it hangs under the bar (uiskin.cpp HideBarSlideBackground). The room character card's
`ToolTip` goes back to the game before the frame's help look (uiskin.cpp ApplyTip), so a tooltip still up when the card goes is
hidden for the pass like any help (it was drawn once after each docked close and at the room bar's opens). The board's text bar is
no longer moved by its place (a scroll bar's position is an offset: `docs\game\windows.md` "A scroll bar's position"). Seen and
left: the box's `...ButtonRoot` icons below.
What the transition watcher reads frame by frame (22 Nov 2026, main 4b4b66e9, HDE 0.7.1, 1280x800, 1x, pad form; bench unit B1,
`tools\bench\watch.ps1`): the room bar's slide background (`NavBar/ScaledBackground`) is drawn 17 frames at the repair, ship
dealer, job board and news opens and closes; then the game's window is drawn for exactly one frame before HUD 2's page stands -
with its art at every open (`NN_Repair`, `NN_ShipTrader`, `NN_MissionVendor`, `NN_News`), and at the commodity and equipment
dealers and the ship dealer's final stage too (`NN_Dealer` + `NN_Inventory`, which open through the NeuroNet box, not the bar). The
game's hover `ToolTip` is drawn for one frame after every docked F5-F9 close (the pad's resting cursor; "Launch into Space" at
the launch pad) and at the room-bar opens. While the camera moves to a dealer (commodity, equipment, ships), the
NeuroNet box's `...ButtonRoot` icon buttons carry state bit 1 for about 120 frames (their meshes are not where their controls
are: why, not read); the pictures show a small cyan pill crossing the room through that camera move (which control draws it: not
read) and the five box icons at the top right for the one frame before HUD 2's strip stands (main and fixed alike: open, not
fixed). On 28c57f4e (the reverted first-frame hide) the job board and news
windows are no longer drawn, but `MissionVendorMissionFullText` and `NewsStoryText` (rich texts, `exe::VtText`) are drawn once at
the game's own place before windowtext moves them: the description cut and scrolled to its end for one frame (the dock remnants audit
2); the final stage's `NN_Dealer` + `NN_Inventory` frame stands there as on main (FAIL 1).

### Key names
*14 Nov 2026; `core\ui\keycap_name.h`.*
The game names a bound key by MapVirtualKey + GetKeyNameText (its controls screen: Freelancer-Decomp
`menu_keymap.cpp` KeyMapFormatBindingName = 0x577F50; a lead, AI-made), so a punctuation key's name follows the keyboard
layout the game's thread holds at that moment, and a new process takes whatever layout the user last switched to. With
English (US) and Hebrew installed, `USER_MANEUVER_FREE_FLIGHT` (key 192 = VK_OEM_3, the grave key) reads "`" in one start
and ";" in another (measured: `tests\unit\keycap_name_test.cpp` names it by each loaded layout). HUD 2's K&M keycaps name the
OEM keys (VK_OEM_1..8, VK_OEM_102, plus / comma / minus / period) by the default input layout (SPI_GETDEFAULTINPUTLANG)
instead, so they read the same every start; letters, digits and named keys as before. The game's own screens still
follow the moment's layout.

### The contextual fade and the debug states
*14 Nov 2026; `modules\hud\src\hud2_sim.h` Wake.*
Under `hud_fade 1` an element shows only after one of its triggers (`core\game\hudwake.h`), so a `hud2 sim` state whose
model holds no trigger fades to an empty pass: `lowenergy` and `disrupt` had `wake_shown 0` in every bench record
(`research\experience\bench\record\rc047_run1`). The real states are not empty: the energy meter falls only while guns
fire or the afterburner burns (Fire / Boost wake the ring), and a disruption ends a cruise (the Cruise edge wakes the
ring and the ship panel; CRUISE DISRUPTED shows). Both can outlast the 4 s linger (energy refills over seconds,
`CRUISE_DISRUPT_TIME = 5` in constants.ini), so the ring may fade before the meter refills or the run-down ends: by
design today, not changed. The two sims now carry their cause's trigger.

### Ship outlines for the threat sphere
*21 Nov 2026; `core\game\shipshape.*`, the threat sphere build plan / threat sphere step 4.*
The same model reading in 3D (every Level0 vertex placed by its joints; the box and the extreme vertex along 96 directions),
offline over all three targets (`tools\research\ship_shapes.cpp`): HDE 0.7.1, vanilla 1.1 and upstream HDE each have 115 `[Ship]`s in
two `[Data] ships` files and all 115 resolve; the boxes equal the threat sphere prototype's in-game log for the Starflier,
Defender, Humpback, Barracuda (`bh_elite`) and Titan (`co_elite2`), vertex counts too. Every vertex library's size gives the
stride its declared vertex format (FVF) does (0 of 115 ships differ). Read cost about 1-14 ms a ship off the game thread
(the table 5-25 ms). Scanners: two in the data, `ge_s_scanner_01` 2500 m on all 31 ship packages, `ge_s_scanner_02` 5000 m
(only NPC loadouts, `loadouts.ini`); the same in the three targets.

### A model's file: ships, solars, mines, the wire lines
*10 Dec 2026, data; the one reader `core\game\shipshape.*`, run by `tools\research\ship_shapes.cpp`.*
An archetype's model is its row's `DA_archetype` under `DATA\`: a ship's `[Ship]` in the `[Data] ships` files, a solar's
`[Solar]` (station, weapons platform, depot, gate, satellite ...) in the `[Data] solar` files, a mine's `[Mine]` in the
`[Data] equipment` files. An id is the nickname's CreateID, so it does not say its kind: `depot` is a ship and a solar in
HDE 0.7.1 (Frontierspace: `imp_battleship` too), so the reader's call names the kind beside the id. HDE 0.7.1: 115 of 115 ships, 262 of 321 solars, 10 of 10 mines have a mesh
(none: 54 planets, 2 suns, `nomad_dome_shield`, `m10_buoy`, `waypoint`); at most 10,344 triangles; 1-14 ms a model.
The wire lines the game's target view draws are in the file too, one `VMeshWire\VWireData` a part, in the part's own space with
no levels of detail: header size 16, library CRC +4, first vertex +8, vertices +10, indices +12, highest index +14, then the
indices (u16), two a line (none: `rtcprop_p_elite_akira`, `debris_med01`; 458 of Frontierspace's 772 ships).
Some mods' files count 0 vertices and 0 indices in the `VMeshRef` and draw right (97 of Frontierspace's 772 ships): what is
drawn is the reference's meshes (each: first vertex +4, indices +8), so a reader takes the vertices the triangles name.
Two `VMeshData` of one name: the game keeps the first (RendComp.dll 0x6C2DD20, from the decompiled code, not verified in
game); no file of the four installs read has two.
What hangs on a model stands at its hardpoints: `<part>\Hardpoints\Fixed` or `\Revolute`, then `\<name>\Position` (3 floats, in
the part's space) and `\Orientation` (3 x 3 by rows). The mounted thing's own model hangs by its row's `HP_child` hardpoint.
What the target view makes of them: `combat.md` "The target view".

### NPC ship and rank icons
*15 Nov 2026; `modules\hud\src\npcicons.*`, the NPC icons sheet / the NPC icons build.*
A contact's ship archetype: the exported `CObject::get_archetype` + `Archetype::Root::get_id` (= CreateID of the shiparch.ini
nickname; `space::Contact::arch`); its model: shiparch.ini `DA_archetype` (every `[Data] ships` file: 115 rows in HDE 0.7.1,
read in 4 ms). The model's top-down outline is read from the file itself (UTF: `Cmpnd\Cons\Fix|Rev|Pris|Sph` records of
176 / 208 / 208 / 212 bytes - parent and child name 64 bytes each, origin at +128, rotation at +140, +152 for the moving
joints; each part's Level0 `VMeshRef`: library CRC +4, start vertex +8, start index +12, first mesh +16, mesh count +18;
`VMeshData`: mesh count +8, index count +10, vertex count +14, 12-byte mesh records from +16; the library id is
Freelancer's model CRC of the lower-cased `.vms` name, `tools\build\mk3db.py` fl_crc), 3 ms per ship on a worker thread, and baked
per pixel size into one managed 1024 px atlas (no read-back: HDE's D3D9 wrapper breaks every later Reset after one,
`core\game\render.cpp` ReadbackSafe). Rank words: faction_prop.ini `rank_desig` low / mid / high string ids (the last two
numbers are level thresholds, unused here): 18 distinct words in HDE 0.7.1, 3 of them at different tiers in two factions
(no mark for those). A pilot spawned without an encounter carries no rank word in its name (seen: "Andrew Farhat", a
spawned pirate); the escort list's names carry it after "Escort 1 ". The game caches a pilot's name cut at 23 characters
(`docs\game\README.md` NPC names), so an over-long name and tier 2 / 3 words need the test verb's fixtures: `npcicons name
<ship nickname> <text>` (that archetype's NPC ships shown under the text), `npcicons fail <ship nickname>` (drawn as a model
with no outline: the class icon), `npcicons sync on|off` (an outline answered in the frame that first asks for it: the worker
waited for, every cell baked at once; the silent engine's walks, so two runs draw a new ship's outline from the same frame),
`npcicons clear`. The card's and the list's content widths count the rank mark, so the
rank word gives way only once the panel reaches its cap (`hud2layout::kCardGrow`).
