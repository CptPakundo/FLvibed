// The chase camera (settings `camera_fit`, `camera_motion`, both on at a player's first start; the rules: core\game\chase_rules.h). One hook round
// the game's own solver (exe::ChaseSolve), which the camera's attach and its update both call.
// - `camera_fit`, before the solver: the ship's rest offset by its true size, so no camera stands in a hull and the ship stands under the
//   crosshair and over the arch at any field of view. The game's swing works on it as on any ship's.
// - `camera_motion` (1 calm, 2 full), after it: the place moves aside, up, down, nearer and further and the view widens and closes, each by its cause
//   (kSteady, kBlow): turns, speed and its changes, the cruise engine's charge, its firing and its steady run, trade lanes and their rings, jumps, bumps,
//   blasts, hits and a shield's end. The hits are taken from the game's shake, which turns the view's axis and so throws the aim; a jump's shake is ours too.
// - either: the game's swing, which eases by the frame, goes by time (chaserules::PaceOf), its shape its own.
// The axis stays the game's but for the shake in cruise, a lane and a jump, and for a moment after a lane was cut. The shot goes where the cursor stands in the
// picture shown, all that on: the game makes the aim point, the lead marks and the snap in the HUD's draw, from this camera as the hook left it and at the angle
// it is drawn with (docs\game\flight.md "The aim with the place moved"). The chase camera alone: cockpit, turret, rear, docking, death, cutscene and static cameras have their own code. A scene the game shows through this one (a
// jump, a launch's end: its bars in) goes on with ours. A setting switched in flight comes and goes over half a second. What a reading fails to
// say is no cause (Failed, logged once). Both off: the game's camera, its numbers and its hits are left alone; the hook on its solver stands and
// reads the two settings each frame, and the hit reports' hooks stand too (uihooks.h: the HUD's and the rumble's as well).
// Another mod on this camera, the one place this is said:
// - its place or its spare offset written: after a sixth of a second of it in a row FLvibed leaves the camera alone, and is back after five quiet
//   seconds (chaserules::Watch), each change logged; its solver hooked before FLvibed: the camera stays that mod's (Install);
// - FLSharp 0.9.2 (HD Edition 0.8 brings it): its camera_motion_fix paces the swing's two numbers round the update's call. FLvibed sees them changed
//   and leaves the pace to it (Paced), all else goes on. Its camera_switch_fix adds the offset at a view change, inside the solver and the attach:
//   it reads the offset FLvibed put there. Neither touches what the Watch looks at.
#pragma once

namespace chasecam
{
void Install();
// `winmode camera`: one line of the last frame. A build with FLV_BENCH_CAMERA adds `turns <today> <new>` (chase_trial.h).
void Command(const char* args, char* out, size_t len);
// In a jump's tunnel the camera's resting angle (+0xC8) is FLvibed's widened one for the frame's draw (chasecam.cpp Widen), and its own
// again when the chase view is left (Leave): what watches that number (fov.cpp) waits.
bool HoldsRest();
} // namespace chasecam
