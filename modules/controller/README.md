# FLvibed Controller module

Part of FLvibed: read `..\..\CONTRIBUTING.md` first and `tools\test\README.md` before testing. **What:** the whole game on a pad, with glyphs and prompts
instead of mouse and keyboard UI, at any resolution, aspect ratio and DPI. Design target: a standard pad (Xbox / DualSense layout; pro pads' paddles
only as optional binds); development and tests work with no device connected (device-layer injection). The feel is casual and assistive: never auto-steer
the ship. Planet-side UI is driven natively (the game's own logic), not by moving the cursor. `EXE\FLvibed.ini` `[Modules] controller`.

## Layout
| Path | What |
|---|---|
| `src\host\main.cpp` | the host part, a client of `..\..\core\host\router.h`: logic start and stop, its verbs, its own hooks |
| `src\host\sdlpad.*`, `src\pad_backend.h` | the SDL3 gamepad backend on its own thread (SDL3 static, host only: `..\..\tools\build\sdl3\`): PlayStation and Switch pads natively (`pad_sdl_fallback`), a Steam Controller (2026) with `pad_steam_direct` (SDL's four Triton ids only; proof: `tools\test\padprobe\steam_probe.cpp`, built by `buildlock padprobe`), every pad with `pad_backend` 1; the hooks that drop a mapper's input, its virtual test pads, its pure rules (`Hands`: which reader the player's hands are on) |
| `src\host\shm.cpp`, `src\shm.h`, `src\impl\shims.cpp` | the debug channel `Local\FLControllerShm`: virtual pad, test pads, command mailbox; the logic's forwarders. Opened only when the game starts with `FLVIBED_TEST=1` (since C1, 12 Nov 2026; `tools\test\deploy.ps1` sets it; `tools\test\harness\README.md` "The test switch") |
| `src\api.h`, `src\impl\host.h` | HostApi / ImplApi, their wrappers |
| `src\impl\controller*.cpp`, `controller.h` | the pad: options, mappings, the test bot, its places in core's frame (`..\..\core\game\coreframe.*`, `views::PadFrameView`) |
| `src\impl\pad_verbs.cpp` | its debug verbs |
| `src\impl\gamepad.*`, `pad_slots.h`, `focus_gate.h` | XInput, the test pads and SDL beside them, one reader a frame; the slot scan; the one focus gate |
| `src\impl\impl.cpp` | the logic's entry: ImplApi, start, stop |
| `src\impl\device.*`, `device_rules.h`, `device_view.*` | pad or keyboard-and-mouse by the last new input, its pure rule; the view other modules read |
| `src\impl\padhud.*`, `promptbar.*` | the pad layer on the HUD: badges, legend, status line, world prompts; the prompt bar of every pad screen |
| `src\impl\padbases.*`, `padmap.*`, `padmap_zones.h`, `padmenus.*`, `newgame.*`, `osk.*` | the pad in bases, dealers and NeuroNet windows; the nav map and its two zones; the menus; the New Game prompt and the load screens' tags (the modes: `..\..\core\game\session.*`); the on-screen keyboard |
| `src\impl\wgroups.*`, `wgroups_rules.h`, `picker.*`, `lbpad.*`, `wheel.*`, `room_ring.h` | group editor and its pure rules, target picker, LB held as a second set of buttons (HUD 2; rules `..\..\core\ui\lbmod.h`), action wheel (classic HUD), the ring of a room's items |
| `src\impl\arrow_rules.h`, `dealer_rules.h`, `inputtrace.*` | pure rules: the game's arrow under the pad layer, the held A and the dealers' lists; test only: which handler a press reached |
| `src\impl\haptics_rules.h`, `haptics_render.h`, `haptics.*`, `src\wave_synth.h`, `src\host\hapticwave.*` | haptics (design `..\..\docs\design\controller_haptics.md`, mechanism `docs\HAPTICS.md`): the engine, the renderers per pad, the game side, the grips' synth and stream |

Core owns what other modules also need: `..\..\core\ui\` (glyphs, presets, bindings (the player's pad layouts), bindcapture, uikit, options_page, uiopt, flightmodal, ui, hud2_kit, flufaware), `..\..\core\host\` (uibtn, input injection, the economy hooks in `events.cpp`), `..\..\core\game\aim.*` (the aim modes' target facts), `..\..\core\game\input_rules.h` (who owns the input in flight). The harness: `..\..\tools\test\harness\`, `tools\test\harness\README.md`.

In the game: `EXE\FLController.ini` (`set <name> <v>` live, `config save` writes), `EXE\FLController.log`. That file and section also hold rows of the HUD, Display, Speedrun and NPC modules: nothing player-facing moved.

## Docs
- `docs\BINDINGS.md` the pad layouts of 12 games, behind the presets. The built binds: `docs\data\UI_SPEC.json`, `docs\data\SETTINGS.md`.
- The design: `..\..\docs\design\controller.md` (the controller UI, glyphs, presets, the pad HUD) and `controller_haptics.md` beside it. `docs\HAPTICS.md` the haptics mechanism (readers, the waveform stream, faults, tests, probes), `docs\FLIGHT_AIM.md` flight, aim, test bot, test saves, `docs\TESTPLAN_AIM.md`, `docs\RE_NOTES.md` which game facts this module hooks, `docs\research\ADAPTIVE_UI_RESEARCH.md`.
- The options page: `..\..\docs\design\settings.md`. Modes verified: `docs\game\engine.md`.
- Game facts: `docs\game\README.md` (add new ones there), `docs\game\`; runbooks `docs\game\missions\`.

## Rules
- Player-facing text uses the active glyph family's names (Xbox: RS / LS, View / Menu), never R3 / L3.
- Hot reload: host and logic match exactly (`docs\design\modules.md` "Reload"): a new host function is a new `HostApi` field, called with no version check, and bumps `kLogicApiVersion` (`..\..\core\loader.h`); the logic API (`kImplApiVersion`) also matches exactly.

## Gotchas
Read `docs\RE_NOTES.md` "Gotchas" before pad, menu, targeting, event or harness-flight work: command event masks,
raw keys in menus, the UI camera, bar hotspots, the HUD's filtered next / previous target, Content.dll reloads,
mission timers, maneuvers and the game's autopilots, the quick-load routine, fire slots.
