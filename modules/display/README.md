# FLvibed Display module

Part of FLvibed: read `..\..\CONTRIBUTING.md` first. **What:** the borderless window covering its monitor where the install has none, the game's interface fit to the screen and its 3D views' angle (vanilla 1.1), and keep running out of focus.
`EXE\FLvibed.ini` `[Modules] display` (absent = follows `controller`). Off, it installs no hook: the game's own window modes, and a game that
pauses out of focus. It starts only with one of `subtitles` / `controller` on (both at 0 start nothing).

| Path | What |
|---|---|
| `src\display.cpp` | the host part: its start, the verb `winmode` (the controller's channel, or the subtitles' without it) |
| `src\winmode.*` | borderless windowed: `exe::SetupScreen`, `exe::WindowStyle` |
| `src\winmode_rules.h` | what a display setup becomes under it, pure (`..\..\tests\unit\winmode_test.cpp`) |
| `src\interfacefit.*` | the game's interface fitted to the screen's height wider than 4:3 where no plugin does it (vanilla 1.1): `exe::ModeSetCall`; verb `winmode fit` |
| `src\viewfit.*`, `src\viewfit_rules.h` | the 3D views' field of view kept at 4:3's height wider than 4:3 (JFLP's way), installed with the interface fit: `exe::RoomCamSetFov`, the flight cameras' fovx key, the cinematic ratio; verb `winmode view`; pure rules `..\..\tests\unit\viewfit_test.cpp` |
| `src\fov.*` | the player's field of view in the flown views (setting `fov`), on every install: the camera's own `fovx` key and the angle read back; the view fit writes it where it is active; verb `winmode fov`; rules `..\..\core\game\fov_rules.h`, its options row's side `..\..\core\game\fov.cpp` |
| `src\camerasread.*` | the one detour of the game's cameras.ini read, `exe::CamerasRead`: the interface fit and `fov` act right after it |
| `src\interfacefit_rules.h`, `src\interfacefit_sites.h` | its values, pure (`..\..\tests\unit\interfacefit_test.cpp`), and its sites (JFLP's and HUD Shift's lists, verified live) |
| `src\chasecam.*` | the chase camera: where it rests by the ship's own size (`camera_fit`), its life on top of the game's swing (`camera_motion` 0 off, 1 calm, 2 full): the distance and view by the ship's own speeds (reverse to trade lane), a lag while it speeds up, the lean of a turn (a part stays until a turn the other way or a change of view), the draw of a jump, and by cause a push, a throw, a jerk and a small quick shake (a push, a throw and a jerk go along the camera's own axes and settle back to its place by the ship), each cause a row of data, blows by the share of the ship they cost and its size; on by default, full: round the game's own solver, `exe::ChaseSolve`; verb `winmode camera` (`src\chase_trial.h` adds `turns`, the game's camera and this one in turn for the clips, in a build with FLV_BENCH_CAMERA only); rules `..\..\core\game\chase_rules.h` (`..\..\tests\unit\chase_test.cpp`) |

Host only, namespace `flv_display_host`, no logic. Keep running's hook stays in `..\..\core\host\focus.cpp`, shared with the background guard;
`focus::Start` takes this module's row. A background test start always hooks there: the test rig, not the module. The borderless window and
running in the background are values of the install's choices (`..\..\core\game\choices\rows.h` `display_mode`, `run_in_background`, marked
`own`): this module does them where the exe does not, and with it off they are not offered; HD Edition's own ways need no module. `fov` is
read from the settings bus at each read of the cameras; its row is in the controller's registry. Facts: `docs\game\engine.md`.
