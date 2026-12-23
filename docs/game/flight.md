# Flight: objects, maneuvers, lanes, jumps, zones, hazards

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Flight*: The guns' aim point · Turret view locks the steering
- *Objects*
- *Ray test: the real hulls, moving parts included*
- *Lane permission*
- *Maneuvers, waypoints, lanes, jumps, zones*: Player maneuvers are AI directives · Goto on the target · Waypoints · Trade lanes = the dock maneuver on a lane ring · Zone damage in a minefield · How zone damage lands · Script-locked docks · Leaving a lane early = USER_MANEUVER_FREE_FLIGHT · Disruptions · Best path · Dock request range: 50 km · Zones · Waypoint arrival distances · Jumps · Locked gates and holes refuse with the NN line... · Dock replies · Formation · HD Edition console
- *Navigation and hazards*: Planets, suns, death zones · Fields · Waypoints vs navmarkers · Docking and locks · The docking / landing cutscene is skipped by the... · Planet docking rings: straight in, request early · A ring requested at p2 at full speed lands at once · A ring behind its planet · Queue shortcut · "Busy" = going in · The user's technique · Autopilot, jump gates only · Lane ambushes · A hold begun in a jump · The lock test · Lanes: no shortcut · Airlocks: fly in, never dock · The dock queues (Content.dll) · Line of sight

## Flight
| Address | Meaning |
|---|---|
| 0x4C7CB0 | mouse-flight steering, once per frame (called from 0x54B0E9). Prologue `83 EC 18 53 56` (5) |
| | active if LMB held (0x616850 bit0) or toggle u8 0x67354C; engage after timer 0x673550 ≥ 0.25 (0x612270) or drag; [0x673554] engaged flag; press pos 0x673558/5C |
| | **a hovered control refuses steering not yet engaged** (0x4C7D62: [0x673554] = 0 and 0x59DAA0 != 0 clears the timer and returns), so with a NeuroNet window under the cursor the steering is dropped unless the engaged flag is set for the call (verified in game 5 Nov 2026, `tests\game\ap_under_window.ps1 -Fight`: under the nav map 0 kills in 40 s before, 1 in 14-19 s after, as with no window). The call itself runs every frame, windows or not (0x54B0E9). A NeuroNet window opens about a second after its command (USER_NAV_MAP: ~50 frames) and does not pause the game |
| | direction = ((mx − W/2)/(W/2), (my − H/2)/(H/2), 0) (invert-Y option 0x17 via 0x5792B0) → `IBehaviorManager::update_current_behavior_direction` |
| 0x673550 / 0x673554 | float mouse-flight timer (engaged when ≥ 0.25 s) / u8 engaged flag. Code outside the steering function (e.g. 0x4C86DC, the HUD "MOUSE FLIGHT" label) treats timer ≥ 0.25 as "mouse flight on" |
| 0x4C7C80 | `bool IsMouseFlightToggleOn()` |
| 0x4C7AF0 | `void __cdecl SetPlayerThrottle(float -1..1)` — stores 0x673564, updates behavior throttle, cancels cruise at 0 |
| 0x4C7A00 | `float __cdecl` the player's throttle (`exe::GetThrottle`): no ship = a constant, else the player's inspect vt +0x4C writes the ship's own throttle into 0x673564 and returns it. So the variable alone is stale, 0 after a launch while the ship holds 1.0: a step built on it dropped the ship from 80 m/s (FrontierSpace runs 6 Nov 2026: about 30 at the first W under HUD 2). From disassembly; `fl::GetThrottle` calls it, flown on HDE 0.7.1 and FrontierSpace 6 Nov 2026 |
| 0x4E1C20 | the target panel's update: `CShip::VerifyTarget`'s three callers sit in its helper 0x4E3BD0, and it clears the player's target past 10 km in some cases. From decompiled code, not verified in game: under HUD 2 the panel is hidden and none of it runs (filed in the module split plan's "P11e's record", private) |
| 0x4D85C0 | HUD_Maneuvers window's update (vt 0x5D8344 + 0x2C): **applies the throttle keys.** USER_INC / DEC_THROTTLE (0x4D82ED / 0x4D830D) only store a rate of +/-1 per second (float 0x5D8294) at part + 0x3E8 while the key is down (0x67C290), 0 at key-up; this update adds rate x frame dt to the throttle. A hidden bar is not updated, so with the bar hidden the keys do nothing (verified in game 5 Nov 2026, `tests\game\win7_speed.ps1`: HUD 2 top speed 0 m/s, classic HUD 80; hudvis.cpp StepThrottleKeys). The mouse wheel steps 0.2 at once (0x4D8354, float 0x5D8298), no update needed |
| | after a launch the ship holds 80 m/s in free flight with the player's throttle at 0.00 until the throttle is next set (measured 5 Nov 2026, SaveC701): the throttle variable alone does not say the speed |
| 0x4C7900–0x4C7BA0 | wrappers: direction, afterburner, auto level, auto avoidance, slide strafe burst(StrafeDir), brake reverse, cruise, engage engine, throttle (+getter fld [0x673564] ~0x4C7A20) |
| 0x51A7xx | camera/turret look controller (not ship steering) |
| 0x51A7D0 | the turret camera's look update (`this` = the camera, `0x54BC50` returns the turret camera 0x678F60 = `exe::CamTurret`; turret view is on exactly when CurrentCamera 0x679738 points at it - FLvibed's turret flag follows that each frame, 26 Oct 2026): while mouse flight is engaged (LMB 0x616850 bit0 or the toggle 0x4C7C80) after its delay, yaw / pitch move by the cursor's offset ((mx - W/2)/(W/2) x [+0x128] x dt, likewise y with [+0x12C]); otherwise by the look inputs [+0x11C] / [+0x120] x the same rates; the result is smoothed toward the target angles (0x51AA47, factor dt x [+0x130]); pitch clamped to +-1.047 rad |
| 0x51AC20 | the look commands' handler (sub-object at camera +0xF8, registered for commands 0x32..0x36 at 0x51A640): USER_LOOK_ROTATE_CAMERA_LEFT / RIGHT / UP / DOWN (50..53) set the yaw (+0x24 = camera +0x11C) / pitch (+0x28 = +0x120) input to -/+ the rate [+0x2C] while the event's key is down and 0 on its key-up; RESET (54) zeroes +0x14..+0x20. keymap.ini gives them `state = keydown, keyup`. A key-up lost (sent while a window has the cursor) leaves the camera turning: FLvibed sends the four key-ups again when flight resumes and at every turret toggle (verified by the maintainer 26 Oct 2026) |
| 0x40F4F0 | WorldToScreen `(__stdcall)(*(u32*)0x6164DC, Vector& out, Vector& in)` (FLUF) — returned "not visible" for every point when called from a FrameUpdate detour (not understood); projecting with the camera fields below works |
- Steering response: turn rate = offset × 1.3 × max_rate, max_rate = steering_torque / angular_drag
  (shiparch.ini; Starflier 25000/15000 = 1.667 rad/s = 95.5 °/s, measured 91–94). Offset is
  ((mx−W/2)/(W/2), (H/2−my)/(H/2)); both axes saturate at ~0.77, linear below. Measured on the Starflier only.
- When the steering input stops, the ship keeps the last direction: send a neutral direction to stop turning.
- The steering function returns early while any UI control is hovered (0x59DAA0 returns the hovered
  control, 0x67DCD8) — also with the Space toggle (0x67354C) on, which does not disable HUD hover:
  mouse players cannot steer or aim through the HUD.
- Guns fire at the cursor (aim circle), not along the nose: with the chase camera the screen center is
  not the nose direction. Aiming = putting the cursor on the lead ("prediction") cross.
- **The guns' aim point** (verified 28 Oct 2026): every frame 0x51D163 reads one world point through **0x4F1DA0**
  (`Vector* thiscall(this = [0x674B70], Vector* out) ret 4`, returns `[this+0x91C]`; exe::GunAimPoint) and hands it to
  every gun of the player's ship (`CEGun::SetTargetPoint`, 0x51D1BB); the HUD reads the same getter (0x4DC226 ff.). It
  is the cursor's ray through the **current** camera, so in turret view it follows the turret camera. Its one writer is 0x4F2220, called only by the HUD's
  draw (0x4EC450, at 0x4EC5EE), after the lead marks of the same pass: so with the camera, the angle and the scales that picture is drawn with
  (the current camera's ray, vt+0x38 = 0x40F520); the camera's update of the next frame only reads it (disassembly, 20 Dec 2026).
- **A point per gun** (disassembly, 17 Dec 2026): each gun keeps its own `targetPoint` (+0x25C, from its turret origin) and turns to it
  in `CEGun::Update`; only that loop makes them equal, by the exe's import of SetTargetPoint (slot 0x5C6644; FLvibed's hook).
  The ship's fire call (exe::FireLaunchers) takes ids and one point; `CanFire` refuses a barrel over MUZZLE_CONE_ANGLE (constants.ini;
  40 degrees) off it; the shot flies to it, not along the barrel (0x62998D0). A frame: our step, UI commands, the guns turn, cameras
  (their next point): a shot meets the point of two frames before.
  `CEGun::Fire` (0x62976E0, class slot 36, called at 0x52D410) starts the refire delay anew for every answer but "refire", a refusal by angle too:
  `refireDelayElapsed` is no proof of a shot, and a gun asked every frame for a point off its barrel never gets to fire at another.
- **Turret view locks the steering** (verified 28 Oct 2026): mouse-flight steering (0x4C7CB0) hands a ship-frame
  direction to `IBehaviorManager::update_current_behavior_direction` (camera-free), but skips it (0x4C7ECD) while
  `[[0x674AA0]+0x5B9]` (exe::PlayerFlightState; +0x5BA, the rear view, the same gate: 0x4C7ECD) is set - 1 in turret view, 0 otherwise (sampled):
  the ship flies straight. FLvibed's steering hook lifts both for its own call while the autopilot flies (rear view shown 6 Nov 2026, `tests\game\state_fixes.ps1`), and the
  autopilot projects in the ship's frame outside the chase view (`fl::WorldToFlightScreen`): measured on M01's fight, turret view with
  the camera swinging = the baseline (on target 20.7 / 19.2 s, gun shots 244 / 249).
- Cursor over a space HUD button (maneuver bar etc.) switches the cursor to `arrow`; held fire there
  clicks the button (e.g. Cruise).
- **The chase camera's place** (disassembly and bench world, 19 Dec 2026; exe::ChaseSolve 0x518F20, camera 0x678D48): place = ship +
  swung axes x (HpCockpit +0x100, (0, 0, -4) with none, + camera_offset +0x140 + a spare offset +0x14C + back by speed x 0.05 + slack). A ship
  with no `camera_offset` gets 0, 0: a camera in its hull. The attach (0x518AF0: launch, view change) clears +0x14C and solves at once; nothing else
  touches +0x14C. Written there, the camera moves by just that and the axis turns 0.00000 degrees. The view's axis stays on the nose; the swing (+0x158) moves the place only.
  +0x140 itself may be rewritten before any solve (the attach copies it from the ship, the solver only reads it): the swing's travel stays the game's.
- **Who writes that camera's place** (disassembly, 19 Dec 2026): two spots, both with the solver's own answer: the update (0x518E40: solve, then 12 floats
  to +4, so the axes at +4 and the place at +0x28) and the attach (0x518AF0: the base's answer first, then a solve with `reset`). What follows
  in the update reads it only: HudCameraUpdate 0x51D070 (letterbox, the last picture's aim point to the guns, steering) and GameCameraUpdate 0x51B650 (copies it to +0xD0, the speed
  from it to +0xDC). A hit's shake (0x51DBD0, amount 0x675294: hull .02, shield .005, a jump's own) turns the axes INSIDE the solver and leaves the place. Every
  change of camera goes through InstallSpaceCamera 0x549BC0, which tells the old camera (vt+0x68, the chase camera's 0x51B0B0: exe::CameraLeave, 20 Dec 2026) and
  attaches the new one: a solve with `reset`. The first update after an attach is skipped (+0x214). So
  +0x28 found other than the solver left it was written by another mod; a jump, a cruise start, a collision or a teleport cannot do it.
- **Its fields** (the same code in HD Edition 0.7.1's Freelancer.exe and vanilla 1.1's, `Install\instances\vanilla11`, compared 19 Dec 2026: the attach, the update, the solver, both camera updates, the shake, CamSetFovX and the install
  routine are equal byte for byte, so the offsets are too; [x] how it is known): +0x28 the place [written at 0x518E40, read by the getter 0x40F370]; +0x68 / +0x6C the
  picture's centre and +0x78 / +0x7C the scales, pixels [0x40F8C0, the projection; `input.md`]; +0x98 half the angle across now, +0xC8 the same at rest, which only its
  setter writes (0x51B3F0) and a jump tunnel's draw puts back (0x51C252) [`input.md`]; +0x158 nine floats, the swung axes of the last call; +0x1A0 the level axis, +0x1AC
  the turn's last rate [the solver's reads and writes]; +0x1D4 / +0x1D8 the swing's two numbers (below); +0x1EC the last call's speed, +0x1FC the slack [stored at 0x51A061, 0x5191E4].
- **Scenes shown through it**: the ones where the game holds the controls and leaves the camera. HudCameraUpdate brings the bars in while the ship's control
  exclusion has bit 4 (0x51D0B4: `combat.md` "Control exclusion") and takes them out after. Read frame by frame in a bench world (19 Dec 2026, 60 steps a second): a
  jump gate from the last of its approach through the jump to the arrival (bars in over 19 frames, 940 frames), and a launch's last 26 frames, after its docking camera. Never with
  bars: a trade lane (it holds bits 1 and 2 only). Story scenes, a station's dock and the death have cameras of their own.
- **The aim with the place moved** (the same day; 20 Dec 2026 with lean, widening and shake on): the aim point is made in the HUD's draw (above), after the solver. Cursor 340 to 440 pixels
  off the middle of 1280x720, camera_motion 2: at rest, leaning, in a full turn, on the afterburner (view 86 to 95 degrees) and through a cut lane ride (106 to 88 degrees, shake on) the
  point stood within 0.11 pixel of the cursor (0.01 degrees, 0.2 m at 1 km), by the camera's numbers of that frame; the stars of the same pictures stood within 0.04 pixel of where those
  numbers put them. The player's rounds passed the point by the same angle with FLvibed's camera and with the game's own (ten rounds each, rest view: straight .76 to 1.66 and .76 to 1.65 degrees, leaning
  .93 to 5.25 and .92 to 5.24). The spread is the reading's: the ship's speed, taken from two places a frame apart, came out 60 or 120 for 80 m/s; 20 too few makes .73 of the straight .76 (computed). Snapped to an enemy's
  lead mark it stays on the enemy (camera moved up to 9 m: within 0.05 m, the measure's own error .05 to .11 m; the mark moved up to 38 px on
  the screen). Free aim (no mark under the cursor, 600 m ahead) moves by just as many metres as the camera.
- **The swing** (Patriot, Starflier, Clydesdale, full stick at 60 steps a second): turning right the ship slides LEFT, .35 to .40 of the screen's height, left
  right; a tenth of it after 10 to 15 frames, nine tenths after 70, back within .05 in 55 to 60 after letting go. It follows the turn alone, never a target.
  It runs by the FRAME, not by time: a call takes at most +0x1D8 (.04, no ship key) of the angle left (0x519DE5) and its rate grows by at most +0x1D4
  (`camera_angular_acceleration`, .05) a call (0x519D9C). The same flight, the ship turning alike: nine tenths after .77 s at 90 steps a second, .44 s at 180.
- **What that camera does when something happens to the ship** (bench world, 19 Dec 2026, 60 steps a second, FLvibed's camera off; Patriot, the lane Starflier). The
  distance is all that answers: rest + speed x .05 + a slack that grows while the speed rises and is dropped the moment it falls (0x519196 to
  0x5192D1). Its angle of view never changes.
  - Brought up short (200 m/s, then brakes): the speed falls by about 1000 m/s a second, 29.0 to 23.9 m in 8 frames, 17.8 after 1.5 s.
  - Cruise: 5 s of charge, nothing. Then 60 m/s a second to 300: 23, 33.6, 31.7, 39.0, 33.4 m, the slack pumping. Let go: 300 to 149 m/s in 10 frames, 33.4 to 25.2 m with it.
  - A trade lane moves the ship by position: its velocity reads 1 m/s from the first ring to the last (`CShip::get_tradelane_speed` has the true
    one: 312 m/s a second up to 2500, 400 in the last segment, then .9 s to free flight; left early or disrupted, evenly 2500 to 0 in about 1 s). So the camera stands still at 31.5 m all the way.
    The slowing begins a ring BEFORE the last: 2500 to 400 in 6.5 s, about a quarter of it less every second, then 400 past the last ring and to nothing in .9 s (bench world, Li01, 20 Dec 2026).
  - A jump gate: the ship at rest before it, bars in, 700 frames at 40.0 m and nothing but the tunnel's shake.
- **A jump's stages** (the ship object, Freelancer.exe: the state at +0x158, its FJumpShipEffect at +0x188 with the clock of the state at +0x70 and the times at +0x04 to
  +0x10, from DATA\FX\jumpeffect.ini; the steps in the ship's update 0x545050, read from the code and seen in a bench world, 19 Dec 2026): 1 gathered before the gate (`jump_out_time`,
  1.5 to 2 s; 0 for a hole, whose type has bit 0x800, so it starts at 2), 2 the tunnel (`jump_out_tunnel_time` 5 s, its last 1.5 fading to white), 3 the tunnel in the new system (5 s or
  until the server has let the ship in), 4 coming out (`jump_in_time` 1 s, at +0x10), 5 out (1 s, in the code), 0. The ship stands still in all of them.
  Measured in a bench world (20 Dec 2026, a gate in Li01 and a hole): state 2 lasts 7.0 and 7.1 s and 3 lasts 3 s, though the data says 5 and 5; the effect's time at
  +0x08 runs out with state 2 (a camera that falls back by it stops in the picture state 3 begins). The flash that ends 2 is the move to the other system.
  What is seen of the last two (film, gate and hole, 20 Dec 2026): in the first picture of 4 the tunnel is gone and the new system stands there, under its last light (a white flash, streaks, a ring
  of points that runs outwards, lens flares across the picture); in the picture the gate runs back past the ship, slower and slower, and stands as 4 ends, while the
  ship's own speed still reads none (what moves it there was not read); in 5 nothing moves and the flares fade.
- **A jump's tunnel** (Freelancer.exe, FGateTunnel at the effect's +0x24; DATA\FX\gate_tunnel.ini; its draw 0x4FFAB0, a layer 0x4FFE50, its step 0x4FF3C0, Freelancer-Decomp
  `gate_tunnel.cpp`): the ship is put along a path (`z_range` long) at the place +0x270 (0..1, from 0; `min_speed` to `max_speed` in `time_to_max_speed`), and the two layers are drawn
  from .01 of the path behind it, never before its start, to .1 ahead. So its back opens right behind a ship that has just gone in and 178 m behind it after .96 s (the shipped
  data); the rim's radius is the curve at +0x140 (random, `min_radius` 50 to `max_radius` 100) by the narrower layer's `radius_factor`. Past the rim: the other layer's bare blue and
  `jump_background_color`. (A film agrees: the rim 85 m by the first and by the last picture that shows it.) The tunnel and the ship in it are drawn at the camera's resting
  angle +0xC8, not the +0x98 it has then (0x51C252): a view widened in +0x98 alone does not show there.
- **Which way a hit came** (HitReport, `core\game\events.h`; bench world, 20 Dec 2026, shots from behind, ahead, both sides and above against the shooter's bearing: most within 6 degrees, one 13, the gun not being the ship's middle): a round's or
  missile's `point` is the hit point less 1000 times its velocity, a blast's its middle, so from `point` to the ship is the way it pushes. What it took of hull and shield shows in the ship one step after the report (145 hits, the same day).
- **Its shake** (0x51DBD0 turns the axes, after 0x51DB00 has set the amount at 0x675294, `exe::CameraShake`; white noise on the view's axes, so on the aim). The ship object's byte +0x18C, set by its slot 105
  (0x545ED0): bit 0 a hull hit (.02 rad), bit 1 a shield hit (.005); the shake, their only reader, takes both bits and lowers the amount by .001 a CALL, so it lasts a third as long at
  180 frames a second. A collision sets neither. A blast pushes the ship (Action_Explode::ApplyImpulse 0x5366A0). A jump sets the amount itself (FJumpShipEffect::ShakeAmplitude
  0x503E20 by the ship state +0x158): .0002 to .015 in 90 frames, held, gone in 50 at the arrival.
- **The cruise engine's clock** (Common.dll CEEngine, `core\game\ride_read.h`): IsCruiseEngaged from the request on; GetCruiseChargeTimeElapsed runs 0 to GetCruiseChargeTime (5 s) while it
  charges, and a disruption sets it to minus the disruption's time (0x06296250).

## Objects (IObjInspect / CShip)
- IObjInspect vtable: vt[0] get_position, vt[1] get_velocity, vt[2] get_angular_velocity, vt[3]
  get_orientation (Matrix, columns = ship axes, forward = −z), vt[11] `get_physical_radius(float&, Vector&)`
  (police fighters ~8–10 m), vt[26] `get_attitude_towards(float&, const IObjInspect*)` (target → player;
  hostile police after console `rep l H` read −0.60..−0.90, friendlies +0.65), vt[29] get_target(IObjRW*&)
  (the IObjRW* doubles as a target identity), vt[84] cobject().
- Vector returns are thiscall with a hidden result pointer (call as `__fastcall(this, edx, out)`).
- vt[23] is NOT is_cruise_active(bool&) (overload order differs; calling it faulted). vt[66]
  get_tgt_lead_fire_pos(u16 gun sub-obj id, Vector&) → −2 with id 0.
- Lead point (HUD red prediction cross): Common.dll `?get_tgt_lead_fire_pos@CShip@@QBE_NAAVVector@@@Z` on
  the CShip from cobject(); returns false when out of gun range.

## Ray test: the real hulls, moving parts included
*Verified in game 23 Oct 2026; code core\game\space.cpp.*
- Common.dll `PhySys::FindRayCollisions(system, from, to, RayHit*, n)` returns hits {CObject*, position, velocity, crc}
  on the real collision hulls (`space::RayHitDistance`, `SightBlocker`; debug `ap ray`, `ap scan`, `ap rayraw` = every
  raw hit with its object class, id and crc).
- A solar's **moving part** (a `Cons\Rev` joint driven by the model's animation script) answers as **its own object of
  class 0x1** (CObject +0x4C), not as the solar (0x303): the M12 core's reactor wheel gave id 4284637536, crc
  0x02CE3710. Its hits follow the animation in real time (rings of rays 1 s apart: the six spokes moved ~37 deg/s =
  the keyframes' 36 deg/s). Before 23 Oct 2026 the filters kept only 0x303 / 0x1003 and the wheel was invisible - the
  user's ship struck a spoke where the scan read "clear". Class 0x1 now counts as solid.
- Animation keyframes are in the .cmp: `Animation\Script\<name>\Joint map N\Channel\Header` = (frame count, interval,
  type) and `Frames` = (time, angle in rad) pairs for a Rev joint; `Cmpnd\Cons\Rev` = parent[64], child[64], origin,
  offset, rotation (3x3), axis, min / max (`tools\research\utf-list.ps1 -Extract`).

## Lane permission
*Act_PlayerCanTradelane; code 19 Oct 2026, space::LaneOpen, debug `laneopen <ring> [toward]`.*
- A lane request reaches Content.dll's handler (HDE 0.7.1: 0x06F6FCB0, called from the server-event switch at
  0x06F5E07E) with `{ship id, ring id, toward ring id}`. It gets the mission's per-player state by ship id
  (0x06F49BC0, cdecl(const uint*), null = no mission state: granted) and asks `check(state, ring, toward)`
  (0x06F47EE0, thiscall, ret 8); 1 or 2 -> it answers `pub::SpaceObj::LaneResponse(ship, 1)` = denied, else it
  schedules the dock (response 4). FLvibed finds the handler by signature and takes both helpers from its own call
  operands (space::LaneOpen).
- `check`: the result starts from the state's byte +0x34 (the mission's global "player can tradelane"): false -> 1
  (denied). A ring-pair list at +0x3C..+0x40 (8-byte entries, filled by `Act_PlayerCanTradelane = false, A, B`)
  inverts that for a listed pair: **`false, A, B` = all lanes closed EXCEPT A <-> B** (read from the code; the runbooks'
  open question). Verified in game: free roam (SaveC705) every ring 1; M03 SaveS009 every one of 51 rings 0 (the scene
  where a lane to California Minor was denied); **M03 step 5** (campaign Save1e7d, after objective 22430, the mission's
  `false, Ring_42, Ring_43`): 42 -> 43 = 1, 43 -> 42 = 0, every other lane 0 - the exception is one direction, A -> B.
- The travel planner leaves out a lane whose every ring pair (its direction) is denied (route.cpp Closed): S009 plans
  a direct flight, free roam still uses lanes.

## Maneuvers, waypoints, lanes, jumps, zones
*Verified in game 17 Oct 2026 unless marked.*
- **Player maneuvers are AI directives.** The player ship's maneuver handler 0x4D8E20 (thiscall(action, ..), a switch
  over the maneuver) builds a `pub::AI::Directive*Op` (Goto 0x4D902F, Face, Trail, Strafe, Formation 0x4D91E5) and
  calls `IBehaviorManager::set_current_directive` on the ship's behaviour manager (`CEqObj::get_behavior_interface` of
  the player CShip). **Autopilot state:** IBehaviorManager +0xC0 = `pub::AI::OpType` of the running behaviour (FLSDK
  AIEnums: 2 Goto, 7 Dock, 9 InstantTradeLane, 10 Formation, 19 FreeFlight), +0xBC = maneuvers locked. The op changes
  in the frame of the key press. Seen: free flight 19 at rest; **Goto 2** while the goto runs (the autopilot switches
  cruise on and off itself), back to 19 on arrival; **Dock 7** from the dock request through the whole approach and
  **the whole trade lane ride**; Formation 10 (see below). Harness: debug `pilot`, `Get-FLPilot`.
- **Goto (USER_MANEUVER_GOTO) on the target** flies there with cruise and ends by itself: ~140 m from a waypoint
  (stop distance 100 m for waypoints, type 0x200, 0x4D9111), ~360 m from a station's centre (Missouri, from 6 km:
  31 s). Without a target the handler builds a goto to a point ahead of the ship. The goto flies **straight through
  hazards** (no zone avoidance seen). **Its range (read 17 Nov 2026, 0x4D9049-0x4D913C):** the target's radius (IObjRW
  vt +0x2C) times a factor by its type (vt +0x88): 0x30000 x 5, 0x140000 x 2, 0x680000 x 1, 0xF (moon, planet, sun,
  black hole) x 0.5, else x 1, at least 100 m (0x5CA320); a waypoint (0x200) 100 m, a trade lane ring (0x80; a docking
  ring is 0x20) 750 m; no target: a point 100 km ahead, range 500 m. The ship ends ~40 m before its range (140 m for a waypoint), the slop
  HUD 2's goto ETA adds (hudinfo.cpp kGotoOvershoot; unmeasured for an object).
- **Waypoints:** the player's waypoint list is a global array of 24-byte entries at 0x672978 (position, +0xC system
  id, +0x10 object id or 0, +0x14 sequence number), count 0x673374, at most 99. `0x4C4780 bool cdecl(const Vector*, u32
  system, u32 object)` appends (the nav map's Set Waypoint: 0x493A7C, system = the shown system), `0x4C46C0` clears all
  (also drops the waypoint object, 0x4F4CD0), `0x4C46E0 void cdecl(int index)` removes one (0 <= index < count; the
  later entries move down - `exe::RemoveWaypoint`, `space::RemoveWaypoint`, verified 25 Oct 2026: a plotted 3-entry
  route to the Colorado gate -> 2 on the pad's X), `0x4C46A0` returns entry i,
  `0x4C4690` the count. `0x4CEEB0 void cdecl(int index)` selects entry i the way a click on its contact list row does:
  with an object id it targets that object, otherwise the HUD waypoint manager ([0x674BC8], 0x4F42E0) creates a client
  solar of archetype `waypoint` named `waypoint_target%d` (id = its CreateID, %d from -1; type 0x200) and
  targets it (action 0x1C). On arrival the HUD removes the reached entry, queues an NN line and selects the next one
  (0x4F4058..0x4F4116). Mission waypoints arrive through 0x53C370 (clears the list, then appends). Server-side
  `pub::SpaceObj::GetLocation` does not know the waypoint object (its contacts distance is wrong): use the target's
  position (`targetinfo`). Harness: debug `waypoint x y z` / `waypoint clear`.
- **Trade lanes = the dock maneuver on a lane ring** `[game]` (a lane ring's `is_dock` is false, the dock maneuver still works):
  op 7 during the approach (cruise on), then `CShip::is_using_tradelane` true with
  `get_tradelane_entrance_ring` = the ring entered and `get_tradelane_exit_ring` = the ring the ship last passed, the
  start of the leg it rides (measured 17 Nov 2026, below "The trade lane run"); at the end of the lane both go to 0 and the op to
  free flight. No comm reply to the player for a lane. Li01 ring 178 -> 169: approach from 3.7 km 37 s, ride 35 s.
  **Direction (user, 17 Oct 2026): set by the angle from which the ship docks once in range of the docking animation
  start point**: approaching ring 170 from the side away from 171 rode 170 -> 178, ring 177 from the side away from
  176 rode 177 -> 169 (verified both ways). Code: `IObjInspectImpl::get_lane_direction(const Transform& ship, bool*)` on
  the ring = the sign of (ring - ship) . ring z axis (Common.dll RVA 0x60E30).
- **Lane ride timing (research 18 Oct 2026, flight recorder `rec`, matches Common.dll's LaneAction update RVA
  0x619D0):** lanes = system file `[Object]`s with `Archetype = Trade_Lane_Ring`, `prev_ring` / `next_ring` (chain; an
  end ring lacks one), rings ~7.5 km apart. The ride moves the ship by position (`get_velocity` reads ~2 m/s: use
  position deltas). Constants in Common.dll .rdata (community limit-breaking table, values confirmed in the HDE file):
  lane speed 2500 m/s (RVA 0x13F3CC float), entry ramp 0.125 of it per second (0x13F440), exit speed 400 m/s (exit
  distance constant 400 at 0x13F448), 0.4 (0x13F458, the end phase). Measured, Li01 174 -> 169 (30 km): the game's dock
  approach ends with the ship nearly stopped at the entry ring (20.3 s from ~1.4 km at 80 m/s); ramp linear 312.5 m/s^2
  (0 -> 2500 in 8 s, 10 km; 174 -> 173 6.68 s); full speed 7.5 km in 3.00 s; the last segment slows linearly with
  distance 2500 -> 400 (6.52 s, model L / 2100 x ln 6.25 = 6.55 s); then 0.87 s to free flight, 213 m past the end
  ring. Ride 23 s vs ~100 s by cruise. `get_tradelane_exit_ring` = the ring last passed (not the lane's end; "The trade lane run").
  Checked again 17 Nov 2026 (Li01 178 -> 169, ten rings, 67.5 km, 36 s; audit 153_ run 2, server positions ~2.5 Hz):
  the law's time left (route::RideTimeLeft) at every sampled place lands within 1 s of the real end; the ramp's late
  part (5-9 s) ran ~0.5 s behind v = a t, so from the start the law is ~0.8 s short (`tests\unit\route_test.cpp`). HUD 2's
  lane ETA and its ring count on the first leg read this law and the ride's direction (hudinfo::Lane).
  **The ride and the cruise charge (from decompiled code, Ghidra 29 Oct 2026; not verified in game):** no LaneAction
  code touches the engine's cruise state. Start (go_tradelane 0x062B1960 -> 0x062C1220 -> 0x062C1490): CShip +0x2BC =
  1, state 1 (ramp) / 2 / 3, collisions off, `CEqObj::set_control_exclusion(3)` (+0x190), the PhySys controller
  registered. The update 0x062C19D0 moves the ship by position at ramp x 2500 m/s and calls set_tradelane_speed; it
  never reads or writes the CEEngine. The charge clock is `CEEngine::Update` 0x06295FA0's (+0x54 engaged, +0x50 the
  clock, counting up to the archetype's charge time +0x80 while engaged; a negative = disrupted clock counts up to 0)
  and it does not read the exclusion; inside Common.dll only `CEEngine::Activate(false)` calls EngageCruise. End
  0x062C2350 (state 5; `stop_tradelane` passes 1): exclusion 0, collisions on, then (normal end only) two calls of the
  ship's second base in Freelancer.exe (vtable 0x5DFCEC): +0x68 = stop_tradelane 0x546F80 (tells the behaviour manager and
  the server, stops the ring's effects 0x515E20) and slot 0 = set_throttle(1.0) 0x546640. Neither touches cruise. The dock
  manoeuvre does: it turns cruise off where its goto ends (`ThrustManager::engage_cruise` 0x062E90A0, called at
  0x062C3D59), so a ride begun by docking starts without it. Not seen in a game yet; the probe: log `is_cruise_active` + `GetCruiseChargeTimeElapsed` per frame (flight.cpp reads both) from a dock
  request with a charge running, through the ride, to 3 s after the exit.
- **Lane entry geometry and the fast entry (18 Oct 2026, Li01 rings 177 / 178, autopilot fast_dock on a ring):** a ride
  starts at a ring hardpoint, `HpLeftLane` / `HpRightLane` (254 m below / 252 m above the ring's centre on Li01, one
  track per direction): `IObjInspect::get_lane_start(ring, next&, start&, dir&)` called on the PLAYER ship (on the ring
  it answers -4) returns that point, the lane direction and the next ring for the ship as it is; `get_lane_direction(
  shipTransform, bool*)` on the ring is the side test (the sign of (ring - ship) . the ring's z axis; the bool's meaning
  differs per ring - relative to its orientation). Both flip in the same frame as the ship crosses the ring's plane;
  the nose does not matter (tested at rest on one side with the nose either way). After a dock request the game stops
  the ship (like full reverse: ~45 m from 293 m/s) and starts the ride once it rests within ~15 m of the start;
  stopped 40 m short it creeps forward (2.2 s), stopped past the plane it backs up (3.8 s). From 2.7 km (SaveC703 start,
  ring 178): the game's own entry 24.5 s; fast entry (cruise straight at a point 10 m short of the start, request when
  the predicted stop lands there and get_lane_start picks the wanted way) 15.3 s, request -> ride 0.8 s. From the far
  side (ring 177 towards 178): fly through the ring, request on the first frame the game picks the wanted way (just past
  the plane): right direction, request -> ride 3.4 s (stopped ~50 m past, crept back). The run plan (flight::PlanRun
  with the turn at the top turn rate, the cruise charge during it) predicted the requests within 0.1 s.
- **Obstacles and avoidance (18 Oct 2026; code core\game\space Obstacles / StrictAt, core\game\avoid):** field rocks and
  mines are client objects: Common.dll CObject::FindFirst / FindNext class 0x1003 (CAsteroid; `is_mine`), 0x4001
  (CDynamicAsteroid); position EngineObject::get_position, size CSimple::get_physical_radius_r (rocks 2-62 m, Li01
  mines 60 m, the Starflier 10 m). The game creates field objects only ~1.5 km around the ship. The player's auto
  avoidance toggle (u8 0x674AA4, setter 0x4C79D0, USER_TOGGLE_AUTO_AVOIDANCE) is off by default; the native goto's
  avoidance lives in Common.dll's goto behaviour. **Planets (measured 19 Oct 2026, flight recorder):** the native goto
  from SaveC702 to a point straight behind planet Manhattan (death zone SPHERE r 4100, damage 2000000) flies straight
  in at cruise until ~600 m from the death zone's surface, brakes hard (300 -> ~78 m/s), then slides along the sphere at
  a steady 600 m (590-603 m, cruise speed) and peels off to the target (closest 515 m); identical with the auto
  avoidance toggle on (0x674AA4 = 1). FLvibed treats lethal zone spheres (damage >= 1000) as obstacles with the same
  600 m berth (or 2 s of travel), planned ahead instead of braking. FLvibed's own: one smooth path through everything ahead (elastic band,
  25 m points over ~5 s of travel, pushed out of each clearance and pulled straight; bends vs the turning circle speed /
  turn rate). Pittsburgh high-density debris, 12 km (SaveC703 + console pos, godmode): 4/4 runs 0 contacts, 46.0 s at
  cruise; straight 11 contacts, 47.1 s. Strict fields (slowing allowed) from the field files' flags
  `mine_danger_objects`, `gas_danger_objects`, `object_density_high`, `DAMAGING` and zones with `damage` (minus the
  field's exclusion corridors): Zone 21 minefield 9.5 km: 0 mine contacts after the start, 64 s; straight 10 mine
  contacts, 40 s. Mines drift towards the ship.
- **Zone damage in a minefield (24 Oct 2026, data + logs):** `Zone_Rh04_minefield` (M10's shipyard field, SPHERE 7000,
  `damage = 200`, `edge_fraction = 0.05`, mines `mine_radiate`) is the only minefield zone with `damage` in HDE 0.7.1.
  Measured: the hull falls exactly 200 points/s (~1.7 %/s on the M10 ship) at a full, steady shield - zone damage skips
  the shield - on the entry leg after the Bruchsal launch (-17700 .. -19600 x); none during the fight inside
  `Zone_Rh04_nomad_shipyard_exclusion` (SPHERE 3500, flags 196608) nor on the exit along tracks 5-14 (BOX 150 x 150, flags
  131072, the field file's exclusions). **Uncertain:** whether the exclusions cut the damage (the entry flew near tracks 1-4
  too) - probe in game.
- **How zone damage lands (21 Nov 2026, code read + in game):** Server.dll `Ship::tick_zone_damage`
  (Freelancer-Decomp `server_gameobject.cpp:4942-5000`, .text 06d01150, last in Ship::update) gathers the ship's zone's
  `damage` x its interference x dt each frame and, once the gathered damage is over 1 % of the ship's total hit points,
  lays it at once (`apply_damage_ratio`: the hull and the equipment, never the shield; `damage_hull` scales it by the
  player's difficulty scale and divides it by armour) with no hit report. So the drain is a **staircase of equal steps**,
  not a per-frame fall: Li01 badlands radiation 1 (damage 50; SaveG004 from `research\saves\from_instances\i3_radiation\`):
  a 61.7-point step (0.0171 of a 3600-point hull) ~5.2 s apart, seen three times, all under a standing shield. The zone flag bit 0x40000 is the zone's
  `damage` > 0 (`common_universe.cpp:459-466`), so `exe::RadiationZone` stands in every damaging zone, Rh04's minefield
  too. A standing shield takes a whole round or blast (`EqObj::munition_hit` / `explosion_hit`, `:2926-3002`): in that
  fight (~10 shield hits a second, 4.5 s) the hull fell only by the zone's steps while the shield stood. The damage
  indicator's report (`exe::DmgIndSource`) comes a frame before its round's fall of the meters (5-25 ms at ~200 fps),
  so under fire a report is nearly always in a 0.5 s window: pairing a fall with "a report in the window" makes every
  zone step a hit there (`core\game\screens\reticle_rules.h` ties each report to one fall since).
  Runs: `FLvibed-lane-drainhit\scratch\probe_*` (git-ignored; instance 23).
- **Script-locked docks (M10 Holstein, 24 Oct 2026):** `Act_LockDock = Player, <base>, lock` makes a dock request answer
  kind 0 response 1 (`dock_denied_locked`) and the game's best-path plot to that base return no way at all (the waypoint
  list stays empty) until the unlock.
- **Leaving a lane early = USER_MANEUVER_FREE_FLIGHT** (op 19 at once): the ride decelerates linearly 2500 -> 0 in
  ~1.0 s over ~1.25 km, then free flight from rest (Li01 146 -> 141, exited at 142). The dock toggle (USER_MANEUVER_
  DOCK again) does nothing during a ride (6 s tested). Freelancer.exe never calls CShip::request_exit_tradelane.
- **Disruptions:** twice on Li01 174 / 175 a ride stopped the same way (2500 -> 0 in ~1 s) mid-lane where hostiles
  (attitude -0.3 / -0.65, a fight with police) were within 1-5 km; no NN line was caught. Planner: re-plan after any
  unplanned lane end. `CShip::request_exit_tradelane` (Common.dll 0x62B1870), called on the player's ship in the bench world between two
  rings, ends a ride alike: 41 m/s less a frame, 2500 to free flight in 1 s (20 Dec 2026).
- **Best path (the nav map's, and the source of objective routes):** Freelancer.exe 0x4C4EB0 `void cdecl(const
  Vector* start, const Vector* end, u32 end object, u32 end system)` (signed `exe::PlotBestPath`; FLUF uses it) sends
  IServer RequestBestPath (0x34 bytes: start / end system + position); the server's answer **replaces the player's
  waypoint list** (exe::Waypoints): lane pairs (entry ring, exit ring), gates, the destination; across systems too
  (Li01 -> Li02: rings 141 / 146, 147 / 154, 127 / 133, Li01_to_Li02, then Li02 rings 1 / 6, the point). It respects the
  save's locked gates: SaveC702 (story locks) gave an empty list to Li02, SaveC703 (all open) the route above. Debug
  `bestpath <object> | <x> <y> <z> [system]`, `routes` (waypoint list + the contact list's type-3 list, raw).
- **Dock request range: 50 km.** Common.dll compares the squared distance with the float at Common.dll+0x19C518
  (2.5e9; code at RVA 0x63880..0x638AC, the site HDE patches; vanilla 10 km). A request from farther is handled but
  starts nothing (Texas gate at 58 km); the server's answer reaches the player ship through 0x547250 (response 0 queues
  the NN line `nnv_dock_too_far`, id at 0x678B1C). Jump gates and holes from within the range: the dock autopilot
  cruises there (Alaska gate from 34 km).
- **Zones:** server.dll `pub::System::InZones(system, const Vector&, float radius, u32* ids, u32 max, u32& count)`
  lists the zones containing a point with the game's own geometry; zone ids = CreateID of the zone nickname (verified:
  `Zone_Li01_zone21` 2820208901). `pub::Zone::InZone(zone, pos, radius)` tests one. Hazards come from the system files:
  a field (`[Asteroids]` / `[Nebula]` `file`, `zone`) is dangerous when its field file's `[properties] flag`s include
  `danger_density_*`, `*_danger_objects` or `DAMAGING` (Zone 21: `mine_danger_objects`, `danger_density_high`), and its
  `[Exclusion Zones]` are free of it (Zone 21 excludes `Zone_Li01_to_Li05` around the Alaska gate and the corridor
  `Zone_Li01_zone21_lane_access`, a BOX rotated -70° about y whose long axis ends at the gate: zone `rotate` yaw maps
  local z to (sin θ, 0, cos θ)); zones with `damage` > 0 hurt (planet / sun cores 2000000 / 10000, radiation 40..50).
  **Reading those tables costs a frame:** a system file and its fields' files parsed on the game's thread took 7.5-18.3 ms
  wall / 7.5-13.7 ms of the thread's own cycles for Li01 (li01.ini 252 KB) and 4.0-5.4 / 3.9-5.3 ms for Li02 (3 fresh
  sessions, 22 Nov 2026, lane zonehitch scratch\ab1\). So they are built on a worker when the player's system changes
  (`space_universe.cpp` PrepareSystemZones; docked too: 0x673354 holds the base's system), with the systems the system's
  `[Object] goto = <system>, <object>, <tunnel>` lines lead to (Li01: Li02-Li05, Iw03; 6 systems in 28.6-45.0 ms on the
  worker, Li01's own published after 11.3-17.8 ms): 0 first uses found them missing in 3 sessions, and the tables built
  with the in-tree hash equal those built with Common.dll's CreateID (`zones tables check`, 7 of 7 systems, 3 sessions).
  **The Goto and dock autopilots fly straight into them:** the dock autopilot to the Alaska gate from Missouri crossed
  Zone 21 and the mines killed the ship (17 Oct 2026). Harness: `flroute.ps1` plans around them (via the lane-access
  corridor the ship reached the Alaska gate unharmed).
- **Waypoint arrival distances** (HUD, 0x4F3DE0): while the waypoint is the ship's target, within 150 m (0x5D97B4) the NN says
  "reached" and, for one of the player's list, it and those before it are removed and the next is selected; with no waypoint object alive, the first of
  the list within 300 m does the same for itself and those before it (0x5CA230 = 100 is the goto stop distance). A Goto whose
  target disappears keeps running and flies straight ahead (seen: op 2 with target 0, the ship far past the point).
  **No system is asked** in the original 1.1 (disassembly; seen in the game, vanilla11c, 22 Dec 2026): both reads of the list, 0x4F4141 (near enough?) and 0x4F40F6 (the next
  one), go by coordinates alone, so a waypoint of another system is reached or put up here. HD Edition 0.8's FLSharp (`waypoint_fixes`) takes
  the first call; `core\host\waypointhook.cpp` takes each that is still the game's own.
- **Jumps:** the dock maneuver on a gate keeps op 7 through the approach; the jump tunnel follows (vanilla 10 s), then
  the system id 0x673354 changes. **After the jump-in the op still reads 7 (dock) with no target** until the next
  maneuver; a dock press then would toggle it off (the harness ends it with free flight first). New York -> Texas
  from 1.7 km: 16 s to flying in Li04; the arrival point (70959, -83, 67090) is 175 km from the Texas gate back
  (`Li04_to_Li01` at 12436, 0, -91073).
- **Locked gates and holes refuse with the NN line `info_access_denied`** (`nn-message` event, hash 2261456396): the
  gate stays closed, op back to free flight. The locks belong to the story runtime: Content.dll keeps them
  (`Act_LockDock = Player, <gate>, lock|unlock`, list `HClocked_gates`) and saves them as `[Player] locked_gate =
  <id>` (`[locked_gates] npc_locked_gate` for NPCs). A free-roam save made from an early story state locks every
  New York gate and hole. Other refusal lines (voices ini): `nnv_dock_too_far`, `nnv_jump_gate_access_denied`,
  `nnv_trade_lane_access_denied`, `nnv_formation_request_denied`, `nnv_dock_denied_destination_hostile`,
  `nnv_trade_lane_end_docking_not_allowed`; `nnv_dock_denied_standing_by` exists in voices_recognizable.ini but no code
  names it (nor its hash 0x933DDC45) - the queue line the game plays is `waiting_to_dock` ("DOCK IN USE - ENTERING QUEUE").
- **Dock replies (20 Oct 2026, static + verified in game):** the server answers every player request through the
  client interface, FLHookSDK IClient slot 83 `Send_FLPACKET_SERVER_REQUEST_RETURNED(client, ship, kind, response, x)`
  (exe vtable 0x5E6674, the client object's - set at 0x5B084A; slot 83 = 0x53BF80, which finds the ship and calls its
  handler 0x546D00: a listener at ship+0xEC first, then the player's NN line from two tables by response). Kind 0 =
  dock (rings, bases, gates), kind 2 = lane, kind 1 = formation (response 0 seen). Kind 0 responses: 0
  `dock_denied_hostile`, 1 `dock_denied_locked`, 2 / 5 `cannot_dock`, **3 `waiting_to_dock` = queued** (x = -1), 4
  `dock_granted`; kind 2: 0-2 / 5 `cannot_dock`, 3 none, 4 granted. Seen: the reply ~15 ms after the request; a queue
  at the Li01->Li02 gate = 3 then 4 after 2 s .. 27 s. Event `request-reply`. The
  maneuver results go elsewhere (0x547250, by code: 0 `nnv_dock_too_far`, 1 `nnvoice_trade_lane_disrupted`, 5
  `nnv_formation_lost`). It is `u32 thiscall(this, int code, int) ret 8` with this = a ship's IObj + 4 (it returns at
  once unless that IObj is GetPlayerIObj's), reached only through one vtable slot (v1.1 0x5DFD58, the one pointer to it in
  the image): `exe::ManeuverResult`, listened to by `core\host\events.cpp` (event `maneuver-result code=`). **Verified
  in game 17 Nov 2026** (instance 12, Li01): code 1 arrived 1.0 s before the autopilot saw the ride end (and
  `nnvoice_trade_lane_disrupted` came 1.0 s before the ride end in all 4 early ends of the autopilot arrival-time work); code 5 when a
  formation on a ship at a dock ended (the leader docked); then code 4 (no NN line) every frame for 1.1 s (188 results):
  its meaning is not established.
- **Formation (USER_MANEUVER_FORMATION on a ship):** op 10 at once when accepted; the player joins the target's wing,
  so `IObjInspect::get_formation_leader` reports the **wing leader** (target 117 -> leader 116), and cruise is shared
  with the wing. Some ships do not accept (two fighters: the op stayed 19, no NN line seen). Free flight
  (USER_MANEUVER_FREE_FLIGHT) leaves it (leader 0). **Issued again while in formation** (op still 10): reply kind 1
  `-1` and nothing changes (the maintainer's M01a report, 4 Nov 2026, twice); free flight then formation in the same frame
  (debug `ai man 19` / `ai man 10`, M01a SaveB001 on the Brandt): both accepted, reply 0, still formed 4 s later
  (verified in game 4 Nov 2026). Replies found in the code: 0 accepted, -2 add_formation_follower refused, -3 no such
  ship (decompiled: Common 0x062b4810, Server 0x06d5d7a0); what sends -1 is not established. **Decompiled, not
  verified in game:** op 10's per-frame function (Common 0x062cb700, vtable 0x0639fb64 slot 7) steers through two owned
  sub-behaviours, a Goto on the leader (100 m) and a Dock copied from the leader's own dock target - a follower docks
  where its leader docks (the convoy's trade lanes); it ends (state 3) when the leader is gone, its op is 0x11 or 8, or
  its leader chain reaches the follower. The maintainer's stall (formation joined as the convoy neared TL34, 0 m/s, a constant
  hard turn) was not reproduced in two harness runs of the same steps (keyboard device, pad device): both rode TL34.
- **HD Edition console (single player, chat):** `cspd <speed>` sets `EngineEquipConsts::CRUISING_SPEED` (Common.dll
  export, vanilla 300) and raises `PhySys::ANOM_LIMITS_MAX_VELOCITY` (the autopilots use the new value; faster cruise
  overshoots more); `pos x, y, z` relocates the ship; `jump [nickname]` relocates it next to an object (with no
  argument the target; after it relocated the ship to the Texas gate the ship died within 11 s without godmode,
  cause not confirmed: the harness places the ship itself, `Move-FLShipNear`). Source: research\repos\Console.

## Navigation and hazards

### Planets, suns, death zones
- Every planet and sun sits inside a **death zone**: a `[zone]` with `damage` (2000000/s for planets, 10000/s for the
  Li01 sun) - contact kills at once. All 119 lethal zones of the install are SPHEREs `[gen]` hazards.tsv. The visible
  planet is smaller than its zone (Manhattan: zone r 4100) `[data]`.
- The **native goto** flies straight in, brakes hard ~600 m from the zone's surface and slides along it at 600 m
  until it can turn to the target (auto avoidance toggle irrelevant) `[game]` 19 Oct 2026, flight recorder.
- FLvibed (since 20 Oct 2026, user): lethal spheres are avoidance obstacles only (never "strict" fields), with a berth
  from the ship's own flight model - max(2 ship radii, 0.5 s of travel + half the turning radius) ~244 m for the
  Starflier at cruise (was the game goto's 600 m: stations sit closer to the atmosphere, e.g. Trenton) - planned ahead
  `[game]` M01b passes the Pittsburgh leg since 19 Oct (it died twice before on a straight leg through the zone).
- Radiation zones (damage 40-50) are crossable but "strict" (slow, careful) `[data]`.
- A planet is not docked with: its dock is a separate ring (Manhattan Docking Ring) `[game]`. Arrivals at a
  non-dockable object stop outside its radius and costly zones + 300 m `[game]`.

### Fields
- Danger fields by their file's `[Properties] flag`: mine_danger_objects, gas_danger_objects, object_density_high,
  DAMAGING; exclusion zones carve lanes and gates out of them `[data]` hazards.tsv.
- Field rocks (class 0x1003) are solid; dynamic asteroids (0x4001, debris < 40 m) break harmlessly and drop loot -
  not avoided (user, 19 Oct 2026) `[game]`.

### Waypoints vs navmarkers
- The player's waypoint list (HUD "Player Waypoint n") and the mission's **navmarker** ("Mission Waypoint") are
  different: an objective's navmarker comes with the objective (SetObjectives 'N' entry) and may never enter the
  list (M01b "Fly to the Waypoint") `[game]`. The 2020 footage shows only the Mission Waypoint `[footage]` c0003.
- Never add a player waypoint on top of the mission's (no duplicates); FLvibed plans with the game's best path and
  restores the player's list at once `[game]`.

- An objective's `target=` ('R' entry) is a **reputation instance**: Common.dll `FmtStr::append_rep_instance` writes
  kind 'R' (`append_spaceobj_id` writes 'O') `[game]` disassembly 19 Oct 2026. For mission ships it is small (M03 "Fly
  to Walker" target=8) and **overlaps the small space ids of ships** in single player (S010: reps 2-20 = ships 13-31);
  M03 "Fly to Planet California Minor" sent the docking ring's space id (a nickname hash). Resolve by the contacts'
  `pub::SpaceObj::GetRep`, by id only for non-ships: `space::ObjectiveObject`, debug `objobj <ref>`, harness
  `Resolve-FLObjectiveTarget`; the HUD mark + the objective's name (`Get-FLMarkedFriendly`) stays the cross-check.
  Host API v11 hands marks (space ids) and objective refs over apart `[game]` 19 Oct 2026.
- A mission navmarker can sit **just outside** a lethal zone (M01 "Meet King": 129 m off Manhattan's 4100 m death
  zone): the avoidance's berth (shrunk to the aim's clearance) left a sliver and the ship swerved 22 s. An arrival at a
  point inside or within 300 m of a lethal zone ends at the zone's surface + 300 m, out from the zone's centre
  (route.cpp `StandOff`) `[game]` 21 Oct 2026.

### Docking and locks
- **The docking / landing cutscene is skipped by the autopilot itself** (user, 21 Oct 2026: "the planet landing
  animation could be skipped just the same as the launch animation"): USER_CANCEL on the docking camera
  (exe::CamDocking) right after the autopilot's own dock (or under the objective mode), once, again after 1 s if it
  still runs; story cutscenes in space are never sent it. Before, only some harness calls skipped it: the objective
  mode's docks played 5-6 s, M03's Willard 14 s. Now 0.4 s cutscene to docked (Manhattan ring). Setting
  `skip_dock_scene`; event `dock-cutscene skipped` `[game]`.
  **Rings and stations reach the docking camera differently** `[game]` (414 objective-mode docks in the leg logs, 25 Oct -
  5 Nov 2026): at a ring (0x20, bay type 6) the game locks the maneuvers a frame or two before the camera, so the
  autopilot stops "docking" first: 132 of 132. At a station (0x100, bays 4 / 5; Osiris too) no lock comes first: 277 of
  282 show the camera with the run still on, stopped "docked" after the scene (the other 5 locked first; why not traced:
  Common.dll's dock op locks in its state 9, reached by two routes, docs\game\README.md "Docking camera"). So nothing may
  hang on the lock: `OwnDock` counts the stop, **or** the run still flying the dock it asked for
  (`modules\autopilot\src\dock_skip.h`, `OurDock`). Only the stop counted until 6 Nov 2026, which the objective mode hid
  (it counts every dock): a plain autopilot trip to a station or base played its full scene (GitHub issue 32, a tester on
  0.3.5rc; reproduced 6 Nov 2026 on main's build, frames and log: Baltimore Shipyard 13.0 s, Fort Bush 14.3 s, no skip event,
  the Manhattan ring skipped in 0.4 s; the fixed build 0.4 s at all three). The skip's own tap at stations is proven: all 524 objective-mode docks
  of those logs, both kinds, skipped, 0.6 s on average from the camera to docked. What it decides on is the dock's own object (`OwnDockObject`), not the
  current target, which the player may change during the game's dock; its `get_dock_target` must name a base.
  Not skipped: a dock the player makes by hand, on the keyboard's dock command or the pad's A (both are the game's own
  USER_MANEUVER_DOCK; 6 Nov 2026, `runs\dock_skip_2026-11-06`: Fort Bush 15.5 s on both; the option says "the autopilot's own
  dock"). A ring's own scene is short anyway: 1.1 s from the camera to docked on both, against 0.4 s skipped, which is why
  planets look skipped by hand; only stations show the difference. Also not skipped: gates, holes, lanes (no docking camera:
  the gate's control exclusion runs on `camera=other`, `[game]`); airlocks (no base). **Multiplayer:** every scene plays. On a local server (6 Nov 2026, `runs\dock_skip_2026-11-06\branch_4103fba9_mp`) the
  old rule's taps at the Manhattan ring did nothing: the scene ran its natural 1.14 s, and try 2 landed 38 ms before docked, where
  an Escape would open the pause menu (it did not, by luck of timing). Fort Bush played 14.6 s and docked. One ring, one base; what
  USER_CANCEL does on the server's side is still not read. So `Own` counts nothing there.
- During the game's own docking sequence the ship is locked (mission-hold flags) a frame before the docking cutscene:
  after our own dock request that is the dock going through, not a mission takeover `[game]` 19 Oct 2026.
- Hostile bases refuse docking (attitude <= -0.6) `[game]`.
- **Planet docking rings (dock type 6): straight in, request early** (user, 20 Oct 2026, M04 Leeds: "swerve sideways
  and up before finally landing"; the 2020 footage: straight at the ring at ~300 m/s, 299 -> 35 -> 4 m/s in the last
  2 s, the game's dock taking over). A ring has 2 dock points, parallel 112 m lines that enter at 106 deg (Manhattan)
  to 160 deg (Leeds, coming from the Leeds hole) to a straight approach: lining up on one was the swerve, and slow
  (requested at p2: 16-28 s more to docked). The fast dock aims straight at p2 and requests 1.4 s out, at least
  400 m (a 200 m floor deadlocked: slowed beside the Leeds ring, 300 m from p2, at rest 3 min); requested that way
  the game docked us 6-7 s later. Any lined-up approach at rest 3 s without a request requests (failsafe).
  **Measured, not copied** (user: fast and normal docks stay distinct, the fast one is whatever is fastest - the 2020
  footage mixes both): A/B at the Manhattan ring from 5 km (`research\tools\ringdock_ab.ps1`, 3 games x 3 rounds,
  9/9 docked each): straight in **31.2 s** median (31.1-31.5), line-up on the dock point (`ap set ring_lineup 1`)
  36.4 s, the game's own dock (`ap set fast_dock 0`) 37.9 s `[game]` 20 Oct 2026. The line-up switch was removed on
  24 Oct 2026 (244a4b7, the slower variant); straight in and the game's own dock stay selectable.
- **A ring requested at p2 at full speed lands at once** `[game]` 24 Oct 2026: the archive's 80+ ring landings
  requested at ~400 m took 6.6-7.0 s from the request to the landing scene whatever the speed (194-300 m/s) or the angle
  (way-in 6-162 deg) - the game's dock drops the cruise at once (300 -> 83 m/s) and flies the rest itself. Requested
  10-11 m before p2 at 293 m/s, straight in from way-in 120 deg (no line-up), the landing scene started 0.03 s later:
  the dock from 5 km 25.0 s vs 30.8-30.9 s (Manhattan ring, `research\tools\ringdock_p2.ps1`). The top-3 any% runs land
  so at Toledo (M12: 299 m/s into the ring, HUD up, the scene at the ring - REF run 3 v13840-13847). Setting
  `ring_request` (m before p2; a pass beyond p2 requests at once).
- **A ring behind its planet** (21 Oct 2026, M04): Planet Leeds' ring (13215, 0, 35862) sits ~150 m outside the
  planet's 3100 m death zone (centre 16369, 0, 36660) on the far side from the Iw03 hole (33043, 0, 50098): the
  straight line hole -> ring passes ~1.2 km from the planet's centre, inside the zone. The avoidance flies round the
  zone's berth (~1.5 km more at cruise), so every M04 Leeds dock was 4.7-4.9 s over the straight-line plan (28.3 vs
  23.5 s, 6 of 6 runs; the request then at the normal 400 m). The flown path (recorded): straight until the zone's
  clearance is inside the steering's ~5 s look-ahead, then hugging the zone at ~305 m off its surface into p2. Plans
  now measure that way (`avoid::PathLength`: straight to that bend point, then tangent - arc - tangent round each lethal
  zone / planet / big station with the steering's berth; a planet inside its own zone counts once - counted twice it
  said 2046 m for ~1470 flown), in the fast dock's plan and the travel planner's free-flight legs. From 20 km off
  (4 km past the hole): ideal tangent alone 900 m extra, with the late bend 1236 m, flown ~1220; plan 76.4 s ->
  request at 77.4 s `[game]`.
- One ship per bay: a request while another ship is docking puts us in the game's queue ("dock in use, entering
  queue"); mission companions dock at the same moment as the player (M03 Willard: Juni first, our fast dock planned
  7.6 s, docked after ~35 s) `[game]` 19 Oct 2026. Harmless; a companion could be let in first.
  The hold-short wait for a single bay flickered at Planet Leeds' ring (M05, 21 Oct 2026: ships 46 / 47 read busy and
  free by turns - 12 wait starts, the 10 s cap never ran, the approach burned between waits: "tapped the afterburner
  several times"). The wait gained nothing: the request at 400 m was granted at once (reply 4) and the dock took
  31.7 s vs 19.4 planned; the 2020 playthrough (its M05 video, 29:57-30:15) cruised straight to the ring and docked in
  ~18 s `[game]` `[footage]`. **Now (user decision, 21 Oct 2026): no hold short at bases** - the request goes in at
  the normal point and the server's answer decides (3 = queued: the game's own dock waits for its turn; logged as
  "fast-dock queued at a base"). Gates keep the queue shortcut. Not yet seen queued at a base since.
- **Queue shortcut (user's trick, 20 Oct 2026; footage not checked yet):** at a jump gate's or trade lane's entrance
  while a non-hostile NPC is in its docking animation, "Enter Formation" on it starts the player's jump / ride at once -
  no queue. User: "valid for jump gates and trade lanes for sure, jump holes maybe too. Definitely not docking or
  landing" (3 tries at the Manhattan docking ring: no effect). `[game]` 20 Oct 2026, navigation sweep x15 (Li01->Li02
  gate): 2 of ~6 gate tries took us in within 4 s (jump sequence, NPC chatter "not the only ones headed to the California
  system"); the misses targeted ships arriving out of the gate, the docking one already gone, or a patrol idling at a
  lane ring. Lane tries so far: none on a real entering ship.
- **"Busy" = going in:** a ship near the entrance blocks it (and is a shortcut candidate) only when it is slow (not a
  lane rider at ~2500 m/s) and closing on the entrance or inside it (< 60 m) - velocity from positions between frames.
  Gate arrivals spawn at the gate (Li01->Li02: -76629, 255, 42487) and fly out: not busy. `[game]` 20 Oct 2026.
- The formation is itself a priority directive: `ai::MissionHolds` reads true while it runs - never take it as "the
  game took us in"; the real signs are a dock port (`ai::DockInProgress`), a jump or a lane ride. A formation left
  running flies the player wherever its leader goes (a police leader took us into its fight with Rogues: death)
  `[game]` 20 Oct 2026. A miss sends the dock request at once (it replaces the formation).
- **The user's technique (20 Oct 2026):** "idle my ship right at the physical entrance to the jump gate, maybe even
  a little bit further in (as the gate opens), and then as the NPC is locked in the docking animation (their docking
  lights flash red)" hit formation - the jump starts at once; lanes alike from very close to the ring, like a fast
  dock. **Only a shortcut when the queue is not empty** - else the normal fast dock is optimal (user).
  User: **a race, never a wait** - "It's either a fast-dock or quickly ascertaining an NPC will hit the dock queue
  first, and then the player rushes in to the perfect spot to then toggle formation and instantly jump. The focus is
  to get the jump going as fast as possible."
- **Autopilot (`fast-dock shortcut-rush` events), jump gates only:** on the fast approach, an NPC going in whose ETA
  to the entrance (distance / closing speed, scanned within 2 km; locked in = 0) beats ours starts the rush - full
  speed to the entrance (p2 + 10 % of the approach line, max 30 m), no request, braking as late as the flight model
  allows; formation the moment a ship is **locked in** = on the docking animation's path (within 40 m of the bay line
  p2 -> mount, moving in or past p2: the client's NPC copies hold no dock port - probe 20 Oct 2026) and we are within
  80 m (the lock is tested on every dock point's path: the Li01->Li02 gate has one, others may have large berths).
  Called off when no ship is ahead any more (the fast dock goes on); at the entrance it stays while the ship ahead is
  still coming (up to 10 s: its queue would cost the same, leaving gives the moment away - 20 Oct 2026, the lock came
  3.4 s after our arrival, past the old 2 s cap that had sent 2 rushes into the queue), 2 s with none; 30 s in all.
  Queued while still at the entrance: the lock is watched there too.
  The server's "queued" (docs\game\README.md "Dock replies", host v14) starts the same rush once, if a ship going in
  is in sight. The Li01->Li02 gate's approach line p2 -> mount is 463 m. `[game]` 20 Oct 2026, 2 rounds x 3 sweeps:
  rushes with a lock 4 of 4 taken in (1.7-4.9 s; gate legs 113-118 s vs plan 112 - no queue cost), no lock 2 (queued
  20-24 s), called off 2 (no cost). Earlier tries from 100-635 m on ships merely closing (or a convoy's escort: the
  formation charged the cruise engine) 0 of ~9.
- **Lane ambushes (Rogue lane hackers):** Li01's lanes from Manhattan toward the California gate are disrupted often
  (about every other navigation run, 20 Oct 2026; rings 2256551873, 2256027521, 2793212811, 2793235339, ... at 12-35 km):
  "trade lane disrupted", Rogue Bloodhounds beside the ring - the game's encounter, not a fault; 0-3 hits, no deaths.
  The game reports it at once (maneuver result code 1, `docs\game\README.md` "Dock replies"; the NN line ~1 s before the
  ride's end shows, 4 of 4 times on 17 Nov 2026; it names the re-plan's reason, other codes are only logged). The ring where the ride stopped is closed for the trip and the lane is **split** there: the re-plan re-enters past
  the ambush (was: the whole lane dropped, ~27 km cruise to the gate, +72 s); legs then match the re-plan (83.6 vs 84.1 s).
  `[game]` route.cpp Make. The split segments only served legs to a fixed point (gate, base); when the **next item
  is another lane** the best path's lane was still dropped whole and the ship cruised beside its rest (user saw it
  twice; 21 Oct 2026 Li01 147 -> 154 cut at 150: ~130 s cruise). Now the best path's lane keeps the part beyond its
  last closed ring as its item: `route 2793737163` from beside ring 150 = enter 151, ride to 154, next lane, gate:
  128 s (the live re-plan: 176 s). Debug `route [ring ...]` plans with those rings closed `[game]` 21 Oct 2026.
- **A hold begun in a jump** (21 Oct 2026, M05 at the hole to Leeds: the objective mode swapped the travel for a hold
  on the tunnel's objective " "): a "restart" stop keeps the cruise engine for the next mode and the game's Idle does
  not end it - the ship cruised 28 s at 299 m/s away from Juni; repro (research\tools\hold_after_jump.ps1, Li01 -> Li02
  gate): the start point came from the old system's coordinates and the hold flew at it 30 s, 1.2 km. Now a hold never
  cruises, has no point while `jumping`, and starts over in a new system: 0 m/s, 0 m drift at the exit. The 2020
  playthrough (its M05 video, 28:00-28:22): speed 0 at the hole's exit, turret view on the Rheinland ships `[game]`
  `[footage]`.
- **The lock test** wants a docker moving in: arrivals spawn in the gate's mouth and fly out along the same path
  (3 false locks before, 20 Oct 2026).
- **Lanes: no shortcut.** Every lane request today was granted at once (40+ replies kind 2 response 4, never queued;
  the user does not remember lane queues either) - a lane rush only cost time (+4 s, never a lock); lanes keep the
  plain fast entry and no hold-short. Holes: untested.
- **Airlocks: fly in, never dock** (22 Oct 2026; solar type AIRLOCK_GATE: the Dyson sphere door St03 -> St03b, the
  Nomad lair entry / core enter / exit in St02 / St02c; dock point type 8). Crossing the docking sphere
  (`docking_sphere = airlock, HpDockMountA, 233` outside, 100 inside) under the mission's dock grant switches the system
  at once and `CShip::airlock_in` places the ship inside at full throttle. A Dock maneuver there locks the player out
  for good: its start sets control exclusion 4 (letterbox + no steering), and an airlock's switch - unlike a gate's or
  hole's jump - has nothing that clears it (`docs\game\README.md` "Control exclusion") `[game]` + `[decomp]`. The 2020
  playthrough flies straight into the opening door (M13 19:41-19:43, M12 5:12 / 5:52, HUD up) `[footage]`. A later jump
  (M12's jump hole) clears a lockout left earlier; M13 has none, so its whole sphere was flown locked out.
- **The dock queues (Content.dll)** (read live 28 Nov 2026, HDE 0.7.1, instance 27, three runs at the Li01 -> Li02 gate,
  `research\experience\runs\queueread_2026-11-28\run{1,2,3}_FLController.log`; reader `core\game\dockqueue.h`, verb
  `dockq`). Single player: Content.dll keeps two global std::lists, the waiting ships (answered 3) and the docking ones
  (holding a terminal), node value {system +8, ship +0xC, target +0x10, terminal index +0x14, "inside" byte +0x18,
  entry time double +0x20, "never times out" byte +0x28} (Freelancer-Decomp `Content\DockQueues.h`; the offsets read
  from the tick 0x6F6C28A, the cancel 0x6F6E830 and the grant 0x6F6EA4F by signature: list heads RVA 0x131BBC /
  0x131BCC, sizes +4, the clock double RVA 0x12F430, the time-out 90.0 at 0x6FBBD20; the same in the vanilla 1.1 file).
  Content.dll loads at another base on every save load (seen 0x19650000, 0x13370000, 0x025C0000); the RVAs hold.
  Seen `[game]`:
  - The Content clock steps in whole seconds (every value read was an integer; its writer 0x6EFEC50 adds a message's
    float), so an entry's age is to 1 s; time a wait with the frame clock.
  - A waiting entry's index is -1 (the player's too); the gate has one terminal, 0, `GetTerminalInfo` type 7.
  - `ahead=0` in all 3, but the waiting list was empty each time we asked, so arrival order gives the same: players
    first is static only (`DockQueues.cpp` 1350-1449), not shown. **Shown 29 Nov** (R =
    `research\experience\runs\queuecd_2026-11-29`, R\2026-11-29_072004_FLController.log): NPC 199 waited from Content
    clock 33; ours went in at 45, granted at 53, 199 at 68.
  - **The grant is the holder's release, in the same frame**: the holder's docking entry erased and ours added
    together (3 of 3). Our waits 5.8 s and 7.0 s (lone NPCs 73 and 76, each 7 s into a 13-14 s hold), 20.1 s (a
    convoy of 4, held 13-27 s).
  - Release at the docking sphere, shown for the two followers only: their centres were 223.0-223.1 m from the bay
    mount (radius 225). The lone ships and the leader (73, 76, 124; dock state 9 for the last 1.49-1.69 s) released
    at 283.5-285.2 m by centre, at one fixed point: an `hpmount` ahead of the centre would explain it (not checked).
    **Checked 29 Nov** (R\q{2,3}\queue_*.tsv `H` rows): `hpmount` 60 m ahead of the centre on 201, 202, 262 (reach
    285.1-285.3 m), about at it on 254, 313 (224.1-224.7 m); each released where its hpmount met the sphere
    (`EqObj::process_dock_queue`): its last line at its speed read 0.00 s off 6.1-6.2 s before the grant, within
    0.02 s over the last 2 s (`tests\unit\fixtures\eta\queue_lone_{a,b}.tsv`).
  - A convoy holds the gate as one: leader and 3 followers granted the same frame on terminal 0 (DockFormationFollowers);
    the followers had no dock behaviour (behaviour id 10) until the leader's release, then flew their own (states
    1, 2, 3, 6, 8, 9); two released 1 s after the leader, the last 14 s after.
    29 Nov (R\q2, q3): `CShip::get_formation_follower_count` reads 2 / 1 on leaders 345, 549, 0 on the others; a
    follower's `get_formation_leader` reads **none once its leader has gone** (202 in q2 queue_3, 314 / 315 in queue_5:
    lone-looking from the leader's release, their own dock from state 1, our grant 0.7-1.0 s later; the calculator read
    16-21 s) (`dockq::FormationMemory`).
  - A straight line to the mount can mislead: a fresh holder gathers speed (R\q5\queue_3: 7.3 to 79 of 80 m/s in
    1.5 s); its spline can curve (R\q6\queue_4, R\q7b\queue_7: 1000 m of path vs 676 m straight, 71.5-79.8 m/s);
    a push (R\q7\queue_5: 80.0 m/s on a straight spline 7 s, one refresh 102.5, rebuilds, 49, 12.5 m/s at 8 -> 9)
    cost 2.6 s nothing before foretold. HUD: the follower's throttle flown on (`dockq::LastPhase`).
  - Server.dll's objects fail the exported `IObjInspectImpl` class test (their vtable is in Server.dll: run q1, every
    holder unread); `dockqueue_game.cpp` ServerIObj tests the vtable's module.
  - The holder's jump start: not measured (`CShip::is_jumping` reads true only on a jump-in: its 0 says nothing); its
    object is gone 1.51-1.55 s after its release (6 of 6).
  - The holder's dock behaviour reads on either side: Server.dll's object lookup 0x6D00670 (signature) ->
    `GetBehaviorManager` and the client's `CObject::Find` -> `get_behavior_interface` give **the same manager**
    (holder 76, run 3: one object in single player; the IObjRW and CObject pointers differ); state, dest and radius
    read equal on both sides for 73, 76 and 124.
  Not seen: the 90 s kick, a moor, a moving target's reply 3, a base queue, a lane ring's or a hole's queue.

### Line of sight
- `PhySys::FindRayCollisions` (Common.dll) tests the real hulls in the physics world; FLvibed's `space::SightBlocker`
  wraps it (debug `sight <id>`) `[game]` + `[community]` FLUF uses it for explosion line of sight.
  `space::RayHitDistance` returns the nearest solid's distance (hits in a ray's last 3 % are its own end point, not a
  surface); the autopilot's geometry guard, launch checks, blind-spot reachability and pass exits all use it.
