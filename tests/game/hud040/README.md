# 0.4.0, phase 2: what a running game must show

**Start only on the maintainer's word that the games are free.** Everything here runs one background game on one instance, muted, never the maintainer's screen. `run.ps1` is the driver of it; `frames.py` reads its frames. Phase 2 ran on instance 7 on 6 Nov 2026: what it showed is in the 0.4.0 release notes (private), "Checked for this build" and "Known limits".

**First, once:** a working copy made by `tools\test\lane.ps1 new` has the links to the test install and the saves. `tools\build\buildlock.ps1 release` builds; `tools\test\deploy.ps1 -NoBuild -Release -Instance <n>` carries the DLL into that instance alone (never `v11nightly`) and writes the first card's stamp.

Run: `tests\game\hud040\run.ps1 -Label p2a -Only sizes` (PowerShell tool, in the background, one section at a time; read each before the next). Frames: `research\experience\runs\hud040_<Label>\`. `# budget: hud040 n/N` goes on every launch.

| # | Section | What runs | Pass | Games, minutes |
|---|---|---|---|---|
| 1 | `sizes` | `hud_size` 1-3 at 4K and 1280x800, 15 sims taken, five read | no sim refused, no fault; Small at 800 equal to Normal; the log's `hud_size:` line right on this machine (the sizes and the room: `flbench core`) | 2, 25 |
| 2 | `first` | A load into space, three times, 240 frames of the top strip | `frames.py native` names no frame with the native HUD | 1, 5 |
| 3 | `alerts` | `SaveG004` in the radiation zone, map, inventory, pause | A1: `radiation=1` in 70 of 80 samples through the blink. A3: 0 once out of the zone. Issue 27 gone. `hud2 tree roots`: each unknown name gets a row | 2, 10 |
| 5 | `motion` | The clip on real motion: 600 consecutive frames at every 6th pixel (T3), then the game's record against the projection (T4) | run-judge: the marks on the ship under 1 px or a measured lag, no flicker at the screen's edge; T4: the median within 0.2 % of the width, also in turret and rear view (by hand) | 1, 10 |
| 6 | `flash` | `hud2 sim critical`, 480 frames, `frames.py rate` | it flashes (how fast is told, with no limit); `skin_motion 2` steady; `hull_cue 0`, `shield_cue 0` no breath | 1, 5 |
| 7 | `lock` | A real lock sought in a fight | W6: a lock seen, or the launcher row's lock stays unproven and says so | 1, 5 |
| 8 | `menus` | Options' five tabs, `uiskin seams` per window | seam list empty or each line owned; no word cut at 800 | 2, 15 |
| 8a | `dock` | A skipped dock at Baltimore, a frame a second for 8 s | The green line (`NN_ArrivalText`, a type-on) reaches its whole text and goes: if it stands cut, fix it. A space comm does not stand on in the base past its voice: if it does, end it at the dock | 1, 5 |
| 9 | `captures` | 4K and 1280x800 for the spec and the maintainer | read at full resolution before anyone calls them good | 2, 5 |
| 10 | `fingerprint` | `tools\build\fingerprint.ps1 -Label p40 -Live`, `-Compare p40 -Against p11e2` | every difference named in the 0.4.0 HUD 2 build record (private); perf only from a quiet machine, flight within 5 %, skinned screens under 150 us, the map under 300 us (`UI_HUD2_SKIN.md` 10) | 1, 10 |
| 11 | sections | `tools\test\harness\flsweep.ps1 -Only` the sections that read HUD 2: on the maintainer's word | as each section | n, 30-60 |
| 12 | Module matrix | `tests\game\page_modules.ps1`, `tests\game\page_no_controller.ps1`, `tests\game\window_modules.ps1`, `[Modules]` hud 0 | off states valid, HUD 2 off frames equal classic (`tests\game\pixels.ps1 -Classic`, `tests\game\pixels_compare.py` against main's build) | 6, 20 |

**Budget:** sections 1-10, 16 games, about 110 minutes of background time; 11 and 12 on the maintainer's word, up to 80 more. A section that fails stops there: read the evidence, fix, rerun that section alone (one retry each, then report). Moments of `UI_HUD2_SKIN.md` 3.1 not reached by these (Alt-Tab, device Reset, mission failure, a story cutscene) are a section of their own once 1-9 stand.

**Not in the scripts, by hand or by another session:** T6 (other plugins on 0x4EF030, 0x421CC0: a second install pass, on the maintainer's word), T7 (longest names at 0.024 H), a Proton run, 4:3 and 21:9 frames (add them to `-Sizes`), a real pad on the maintainer's prompt. The other workers' checks are listed in the 0.4.0 HUD 2 build record (private).
