# Designs: one current document per feature

Each page states the feature's current design and ends with its "Decisions" list (the maintainer's standing decisions; the latest word wins). Dated rounds, studies and finished plans are in git, not here: a study named in a row ("reticle round 14", "the HUD bench plan") is a study of the 12 Nov 2026 audit (development history only). A design states its research's conclusions where they decide something (the why), never the study; a feature too large for one page splits by sub-feature into `<feature>_<part>.md` beside it, the first page its index. A module's `docs\` keeps only its internal reference (code map, data formats, hooks, tests) and links its design; where a module page and a design share a section numbering, the design holds the what and why, the module page the how.

| Page | Feature |
|---|---|
| `hud2.md` | HUD 2, FLvibed's own interface: the direction, the decisions with frames, what the maintainer's own test decided |
| `hud2_flight.md` | HUD 2 in flight as built: principles, layout, behaviour, coverage |
| `hud2_reticle.md` | HUD 2's arch (reticle), threat scope and sphere: decisions with frames |
| `hud2_presets.md` | HUD 2's layout: the shared rules and the one layout, Corners |
| `hud2_skin.md` | HUD 2's skin over the game's menus, rooms, windows and dialogs |
| `interfaces.md` | The two interfaces, classic and HUD 2, never mixed: the zones |
| `bench.md` | The HUD Bench: state, the native bench, the window |
| `bench_takeover_gaps.md` | What the bench still lacks, and the order of work |
| `autopilot.md` | The Advanced Autopilot: what the player gets, goals, planner, UI, safety |
| `autopilot_behaviour.md` | The autopilot's behaviour as built: combat, the objective mode, travel, the arbiter's why |
| `speedrun.md` | Speedrun mode: the timer, LiveSplit, legs and splits, where the time goes |
| `controller.md` | The controller: the whole game on a pad |
| `controller_haptics.md` | The pad's haptics: rumble, trigger effects, waveform |
| `subtitles.md` | Subtitles and movies: the display, the movies module |
| `settings.md` | FLvibed's tabs in the options, the first-start card |
| `map.md` | The nav map, by mouse, keys and pad |
| `base_rooms.md` | The docked pages and base rooms |
| `neuronet.md` | The NeuroNet windows; the talking ship computer and NPC ideas |
| `multiplayer.md` | FLvibed on a server, and what server hosts can allow |
| `modules.md` | The architecture: layers, modules, how they talk, how to add one, the comment standard |
