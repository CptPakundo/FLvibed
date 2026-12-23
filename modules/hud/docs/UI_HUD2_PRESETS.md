# HUD 2 layout presets: build state and order

The presets' design (what each preset shows, the shared rules, the controller pairing, the settings, the maintainer's decisions: sections 1-5) is `docs\design\hud2_presets.md`, same section numbers but for section 1 (this page's revision 2 had 1.1-1.8: its 1.1 and 1.2 are today's 1.1, its 1.3-1.8 today's 1.2-1.7; its section 7, the maintainer's answers, today's "Decisions"); this page keeps the build (section 6). Code comments cite today's section numbers; the ids "decision N", "A1"-"A5" and "7 answer N" name items of revision 2's section 7, kept in the private development history; the spec's `src` notes (`docs\data\UI_SPEC.json`, so the generated `core\ui_meta.h`) still cite revision 2's (development history).

## 6. Build state and order
1. **Data:** `UI_SPEC.json` `hud2_presets` (zones as rules, element rectangles per context x preset x device x target on /
   off screen, budgets, prompt caps, value ids, the controller setups' needs). Built.
2. **`hud2 sim`** states (`hud2_sim.h`, `tests\unit\hud2_sim_test.cpp`; `hud2 sim list`): ap, apwait, turret, formation, jump,
   letterbox, loot, capital, notarget, offscreen, comm, `+comm` on any. Built; not built: a mock wireframe rectangle.
3. **The lint** (`hud2_lint.h`, `tests\unit\hud2_lint_test.cpp`): FAIL a plate in a zone,
   text under the floor, centre overlaps, one value id visible twice (but the declared channels), an analog control in use
   without its readout, a latched toggle without a state word, `panel.overlap`, zone `bottom`; WARN budgets, prompt counts,
   the ship keep-out, title-safe. Built for the old flight HUD's frame, which only the
   unit tests and the bench still run. Not judged: the action-reach rule, contrast (the bench's
   `flbench contrast` measures without frames).
4. **Plumbing:** `hud2_preset.h`, `tests\unit\hud2_preset_test.cpp`: the old HUD's layouts for the bench's replays, the value
   ids' homes, the controller adaptation read. The setting that chose a layout (`hud_preset`) is gone (19 Dec 2026).
5. **The layout core** (`hud2_layout.h`, `tests\unit\hud2_layout_test.cpp`; `UI_HUD2.md` 3.4). Built; open: the rectangle ease,
   form hysteresis, combat-on-damage, `hud_frame`, `chatFree.y1` per preset, laying out the adaptation, the on / off-screen
   target state.
6. **The shared floor** (1.3, 1.6): the sub-target reader and row, the card handover, the headline-after-banner rule,
   protect alert, hand-back cue, timer field, threat sorting, ROOM on the tractor row.
7. **Prompts and reveal** (1.5): the three kinds, priority, stall preconditions, the retire store, wake triggers, the peek
   inputs, hover gating.
8. **The presets in order,** each with the maintainer's frames before the next: Corners, the one layout, is built
   as the look `standard` of `modules\hud\data\looks\layout.tsv`. Shoulders and Quiet were dropped on 18 Dec 2026 (OW 2135),
   Focus, Speedrun and Guided on 28 Nov 2026 (the old HUD 2's Focus stays for `flbench centre` and `ink`).

Verification: the lint over the sim contexts x 4 presets x the controller matrix x the display matrix (1080p, 4K, 1920x1200,
1600x1200, 1280x1024, 2560x1080, 3840x1600, 5120x1440); contrast 4.5:1 over the M03 nebula, a bright planet and sun glare
(decides a preset's scrim); motion frame by frame; cost under 0.3 ms.
