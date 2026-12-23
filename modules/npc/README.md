# FLvibed NPC behaviour module

Part of FLvibed: read `..\..\CONTRIBUTING.md` first. **What:** the stall recorder and its rule, read only. `EXE\FLvibed.ini` `[Modules] npc`
(absent = follows `controller`). A behaviour change needs the maintainer's scope first: single player only, off by default.

| Path | What |
|---|---|
| `src\npc_module.cpp` | the module's table for `..\..\core\game\modslots.h` |
| `src\stallrec.*` | the recorder: `EXE\FLvibed_npc_stalls.log`, setting `npc_stall_log` (in `[Controller]`), debug `stalls` |
| `src\stallwatch.h` | the rule, pure (`..\..\tests\unit\stallwatch_test.cpp`) |

With the controller off it records from core's frame, with an empty objective and `device=kbm`. The verb `stalls` then has no channel of its own: with the
Autopilot, the HUD or Speedrun on it is `core stalls` on the subtitles' channel; with none of them on it has no way in. Research: `docs\game\ai.md`. It reads the rest of FLvibed only through core: `views::ApActive`, `views::DevicePad`, `hostcalls`.
