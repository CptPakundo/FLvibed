# The HUD Bench: design and state

The bench (`tools\bench\`, the `HUD Bench` shortcut) draws the game's HUD and menus, classic and HUD 2, without running the game, so that HUD work can be seen, edited and checked in seconds and in-game testing can be replaced. This page is the design, why it is so, and where it stands; how to start, use and extend it (every command): `tools\bench\README.md`. The maintainer's decisions: "Decisions" at the end.

Paths are from `FLvibed\`; a named study ("the classic renderer design") is a study of the 12 Nov 2026 audit (development history only); unit names in brackets (B2, C1, E0, M6) are the build plan's. The per-unit build and proof narratives: git (`docs/design/bench.md` before 25 Nov 2026).

## Where it stands
**Proven against the game** through `flbench prove` (throw-away hidden copies) on vanilla 1.1, HD Edition 0.7.1 and upstream, at 1024x768,
1280x800, 1920x1080, 2560x1080 and 3840x2160, 23 Nov to 5 Dec 2026: the classic HUD's walks (flight, fight, noshield, docked0, docked),
the classic menus (frontend0, windows0), and the older HUD 2's flight, docked pages and menus. Since then the base is HD Edition 0.8 and HUD 2
has been rebuilt: what is owed, what was never walked and the pieces only replayed: `bench_takeover_gaps.md`.

**The new HUD 2** is drawn from a model in text or from a world by `flbench core`, with the DLL's own renderer; the decided table
(`tools\bench\decided\`) fails a frame that lacks a decided element. The takeover from in-game checks comes after 0.5.0.

**HD darkening:** on both HD Editions the graphics card's own resolve darkens a few pixels by 3-8 levels in the bottom text
row, the same pixels every run, while the bench and a replay of the game's own calls agree. The probe ruled out a
post-process, an unlogged call and a d3d9-only state; no call sequence reproduces it (`docs\game\rendering.md`). Multisampling
is held off below the wrapper. **Decided (27 Nov):** no allowance; the bench mirrors the game 1:1 (Decisions).

Any install as it runs (FLMM-modded installs, DLL load routes, FLPatch, PerfOptions, FLRocket): `tools\bench\README.md` 5.8 (tested on
synthetic FLMM folders only; FLMM never run here). Evidence: `research\experience\bench\proof\<install key>\` (local).

**Worlds** (`flbench world`, `tools\bench\world.cpp`): the install's own game as a world the bench owns (hidden, silent, held, stepped;
no draws, clears or presents), started only through `tools\bench\engine\world.ps1`. Speeds are ratios to 60 frames a second on a busy PC.
- **R1-2, R1-3:** on a null Direct3D 8 device (`core\host\nulldev.cpp`; `device=real` keeps the install's) with the sound libraries not
  loaded (`sound=1` loads them): start 5.4 s, park 0.7 s, flight x22, docked x21, about 290 MB private. 16 worlds at once x266-285 in all, no
  plateau. `park` from in game goes through the game's own LOAD GAME, no restart. Each world's writes stay in its folder, DATA
  unchanged, no registry write. The E1 docked walk reads the same with render on and off (0 findings differ).
- **The rewind** (TEST ONLY: `engine snap | restore | hash | rewind`, `core\host\rewind.cpp`): a settled world's memory copied in
  44-177 ms, written back in 142-254 ms. Restored legs read the same frame, position and speed at 1, 60 and 600 frames, but not the same
  bytes: equal state is not proven. FLvibed's own workers write while frames step: `settle` first.
- **R1-4** (`tools\bench\worldface.cpp`): worlds held by `flbench world --host`, called by `--call` from any shell. A read by name
  22-37 ms; `buycheck` (refused at price - 1, bought at the price, credits down by it, hold +1) 40-82 ms. The refusal is the
  probe's copy of the window's rule (`dealprobe may`); the purchase the game's own requests.
- **R1-5/6** (`sweep`): every base of universe.ini, each docked by a save, on three installs (198, 198, 197 bases): dock, spend and
  undo per good, refusals before any send, each room's pages opened by their hotspots: 0 RED, planted faults all RED. Not covered: hardpoint
  goods; ship dealer, repair, jobs, jettison actions.
- **Nets on a world:** `flbench world nets` runs each owed net's own gate command on held worlds; `tools\bench\engine\world_nets.ps1`
  the rows of press_drive.ps1. What the nets lack: `bench_takeover_gaps.md` section 5.

## The native bench

### 1. Aims (the maintainer's words as rules)

- **R1 (hard, the maintainer's third word):** behaviour that lives in native functions is run by those functions:
  the dealer flash (NavBar slide 0x4424F0 -> 0x441EA0, room camera 0x44BA60, frame order against FLvibed's
  hooks) and the board's text cut are reproduced and caught on the bench.
- **R2 (hard):** 1:1 for three HUDs: the original, HUD 2, and the HUD of a **chosen install** (HD Edition 0.7.1,
  upstream, vanilla 1.1, another mod with its own plugins and data). The bench is pointed at a folder.
- **N1 Native first** for everything drawn. **N2 Behaviour from the game's own code**, not from recordings.
- **N3 Nothing shown is a recording or a screen grab.** **N4 One state file** for classic and HUD 2.
- **N5 Every picture says what it is:** proven (on dxwrapper, this card) / native, not proven / replayed / hole.

### 2. The design

#### 2.1 The shape
`state file -> engine (the game's code) -> control records + draw calls -> native drawer -> picture`. Reports
are filed under a hash of game target, FLvibed build, state, time and size, so anything asked before is drawn
with no engine running. The engine starts when a new state or sequence is asked and ends with the bench window.

#### 2.2 The native drawer (C1, C2; unchanged in kind)
- Direct3D 9 off screen on the same card; files read as the game reads them; text by the game's own GDI recipe.
- **New after M1:** the drawer applies, as tables, what stands between the game's state calls and the card:
  rp8's defaults from `dacom.ini` (alpha test GREATER 0, depth LESSEQUAL), HD Edition's rp8 patch (mip filter
  LINEAR), and dxwrapper's rewrites (MIN / MAG to anisotropic, MIP linear, MAXANISOTROPY dropped, multisampling
  off while sampler 0 is POINT). rp8.dll and Shading.dll are imported into the disassembler first (P0).
- **Replay is the agnostic guarantee:** whatever the drawer has no native path or table for (the 3D views, a
  plugin's panel, a whole unknown mod, another graphics wrapper) is drawn by replaying the engine's own draw
  calls, tapped where the game hands them to Direct3D 8 and sent through the same chain the install uses (its
  own `d3d8.dll` wrapper, or the system's). Marked "replayed": the install's own calls, at the engine's size.
  Native drawing is the fast, any-size path where its tables are proven (HD Edition first, then vanilla).
- HUD 2's list goes through the same drawer (M6); the browser view only displays.

#### 2.3 The engine (E)
- **Start:** `flbench engine --install <folder>`. The bench never writes into the chosen folder: it makes its own
  instance of it (as the harness makes instances), adds FLvibed in *engine mode* (test builds only) to that
  copy's `dacom.ini`, leaves the sound libraries out, skips the intro; the window is created but never shown.
  The install's plugins load as in play. Engine mode needs only a few game symbols (the interface pass, the
  control list, the frame, load, `SetupScreen`); an install where their signatures are not found is refused by
  name ("cannot run: <symbols>"). **Which HUD:** the install's own with FLvibed's modules off (vanilla 1.1's is
  "the original"); HUD 2 with the hud module on.
- **Loop:** after a save has loaded, engine mode holds the game between frames and runs one frame per request
  with a fixed time step, on one clock: FLvibed's timers and the game modules' imported clock calls read the
  engine's clock (B2). It pumps window messages while held. Idle costs nothing.
- **Reports, per frame:** every control's record (name, parent, state, position, matrix, layer, text, font,
  model) and the interface pass's draw calls as they leave for Direct3D 9, through shared memory. This is B1's
  trace verb grown by one level; B1 is the engine's first half.
- **No grab, ever:** so a size change is the game's own `SetupScreen` (no restart; the Reset fault of the bench v2 critique
  needs a grab first). A size larger than the desktop is a probe of E0.
- **State:** the game's own means, in order: a save (docked, space), FLvibed's existing native verbs (open,
  close, click, hover, target), the server's calls FLvibed already uses (spawn, shield drain, comm, objective),
  then direct setters verified one by one. What the game cannot hold is forced at the read and marked.
- **Input (M8):** the state file's input tier: cursor place and rest time through the game's mouse ray
  (0x67DBCC), clicks through the native verbs, the pad through the controller module's own test source.
- **Failure:** an engine that hangs, crashes or misses a step answers "cannot judge: <cause>", is ended and
  replaced. Never a silent wait.

#### 2.4 How FLvibed's own code runs
In the engine, as the shipped DLL, hooks and all: nothing is ported or faked. Host-free cores (HUD 2 today)
keep running with no engine on the replayer; pulling more logic into such cores stays good practice but is no
longer a condition of the bench.

#### 2.5 Docked timing (X2) and time
The six opens, the final stage, the tooltip after a close and the board's text run in the engine on the game's
own NavBar slide, room camera, FLSharp patches and frame order, stepped frame by frame; each frame's records
and picture are kept. Comm moments gated on audio length run at 1x only (sound is off). Needs B2 step 2.

#### 2.6 HUD 2 and the state file
In the engine HUD 2's readers run for real, so a state gives both HUDs from one file. With no engine, the
replayer keeps its recorded inputs and the bench v2 design tier; a native reader twin is not bought.

### 3. Proof

1. **Tree and calls are the game's own** in way E: no proof needed for layout or behaviour. What needs proof is
   the drawer: its calls for an element against the engine's calls for it (exact: vertices, textures, states
   after the wrapper), then pixels.
2. **Pixels, once per install (`flbench prove <folder>`, automatic):** the proof set is taken from that install
   itself, so an install nobody has frames of proves itself: screen grabs in a *separate* throw-away game of it
   (grabs break Reset, so one start per size: five starts), flat backdrop in two colours, ReShade off,
   animation time pinned. Per element at 1024x768, 1280x800, 1920x1080, 2560x1080, 3840x2160: no channel off by
   more than 2, at most 0.05 % of pixels above that, each exception class named (edges under anti-aliasing,
   transform precision under mixed vertex processing, text edges).
3. **Marks:** "proven" names the renderer (dxwrapper) and the card. dgVoodoo, plain Direct3D 8 and vanilla 1.1
   are their own targets, unproven until run. ReShade's effects are outside (the maintainer's answer 3); a later
   post step with the same shader files is possible.

### 4. What stays out, and the remainder

- Recorded or grabbed: only the pixel reference of section 3 (proof, never shown).
- Not judged by the bench: real pads, the Steam Deck, the maintainer's install; loading hitches and device loss
  (B9); story timing beyond what a save and a step reproduce.
- With no engine (stored reports only): states never asked before.

## The bench window

### 1. The order of work, and where each step lives
1. **Which game, which HUD** (picture 5). A page on first start, and any time from the first two words of the
   sentence. Games found on the PC are rows: name, folder, what is in it, how far the bench's pictures are proven
   for it, with "Prove it" right beside the status. "Add a game folder" is the one place a folder is chosen.
   Under it the HUDs for that game: **the game's own HUD** (in the original game the original HUD; in a modded one
   whatever its mods draw) and **HUD 2** (a plug-in), each with a real picture; "Other HUDs: none found".
2. **Which moment or sequence** (left). Grouped by where the player is; a search box; a filter (All, Moments,
   Sequences, New). A variant of yours hangs under its moment.
3. **Look** (middle). "One picture" at whole steps of size, rulers in the picture's pixels, the caption, the stamp.
4. **Compare** (pictures 3, 3b). One control, "with ...": before your changes; the game's own drawing of this
   moment (the proof); the game's own HUD in this moment; a saved variant; an earlier kept look; another HUD or
   game. Shown side by side, by Flip, by a slider, or as only what differs (white where they differ). Under the
   halves the places that differ at true pixels. For a finding in a sequence the partner is "the frames before
   and after".
5. **Find faults.** The checks run by themselves on what is shown.
6. **Change** (pictures 1, 4). Drag a panel or an edge with Handles on, type a number, or save a code file. "Your
   changes" lists each with its old value and its own Undo; a changed field is listed once. "Used in this moment"
   comes first, the rest by search. The State tab (not drawn) builds any state the same way: ready-made cases
   first ("longest names", "no shield"), then this moment's fields, then search over all.
7. **Keep** (picture 4). In the Change tab: the change in plain words; what was checked just now; the exact
   lines to be written; what happens after. "Keep this change" writes, "Save as a variant" does not.

### 2. The areas
- **Top line:** the name, the two places (Review with a count of what waits), "Find or do anything" (Ctrl K), Keys,
  Settings (theme, text size, where recordings live, plug-ins).
- **Left, 264 px:** the library. A red triangle and a number mark **new** findings only; known ones are a quiet
  "3 known". **Right, 344 px:** a verdict line in one fixed form ("0 new · 3 known") that never scrolls away; the
  tabs Findings, Change, State in every view (what differs and which parts differ are sections of Findings while
  comparing); "Under the pointer" pinned at the bottom; the act buttons under it.
- **Middle:** the sentence, each choice carrying its own article so it always reads ("on [a 1280 x 800 screen]",
  "on [every screen size]"); "over [black]" is what is behind the HUD. The view line: One picture, Compare, All
  sizes; that view's own choices; zoom; "Around the picture" (five greys); Exact picture. Then the picture and
  the caption (size and scale left, the stamp right).
- **Bottom line:** left, what the bench is doing (code watched and the last build's seconds; the game's engine;
  a run with its progress); right, "Pictures stay on this PC".
- **Narrower windows:** under 1500 px the sentence wraps at its choices and the right column becomes a drawer
  that opens on a finding or a change; under 1200 the sentence becomes labelled choices and the library shrinks
  to its search box. Not drawn.

### 3. The time strip and the findings (picture 2)
- **Transport:** first, back, play, forward; the frame as a field ("19 of 0 to 105"); previous / next finding; speed.
- **Overview:** the whole sequence as one thin line with every finding on it. At 106 frames that is all of it; a
  3,600-frame clip or the 5,093-frame base walk is zoomed with the wheel; marks on one pixel merge with a count.
- **Lanes:** the ruler in frames; "What happened" (a diamond per press or event, a pale bar for the settled end);
  then **one lane per check that found something**, a bar for a stretch and a pointer for a single frame, each
  with its finding's number; checks that found nothing are one quiet line each.
- **A finding that comes and goes** is shown as three frames: before, flagged, after, the place outlined in each,
  and under them the same place enlarged. The frames worth a look sit under the lanes, the place outlined.
- **Right column:** findings numbered **in time order**, each a sentence: what, which frames, why it counts, where
  else it happens; "Checked and clean"; **"Not judged here"** (what these checks cannot see, always shown);
  "This run" (how it was made, and whether a second run agrees).
- Selecting a finding in either place moves the line and outlines the thing in the pictures.

### 4. Review: runs from the command line and by you (pictures 7, 7b)
Every run writes one small result file into one folder; the window lists them with no hand step: what ran, the
run's own name, the day, how much, the result. "Waiting for you" on top, then "Finished, nothing to decide".
- **Findings** are folded into things to look at (38 findings were 5), each with its picture (the place outlined),
  where it happens, Open (the workbench at that frame) and "Accept as known..." (asks the reason). A decided thing
  greys out with its reason and an Undo; the row says "1 of 5 decided".
- **A look that changed unasked** (7b): the look you kept last beside what it draws now, at true pixels, the
  cause where the bench can name it, and "Keep this look" / "Put the old look back" (the HUD bench plan, answer 8: only you).
- A run leaves "Waiting for you" when each of its things is accepted, kept, or gone in a later run.
- For agents the same list is `flbench review --json`; every row has a link that opens exactly that view.

### 5. Keys
| Where | Keys |
|---|---|
| Anywhere | Ctrl K find or do anything; / find a moment; ? keys; F6 next area; Tab inside an area; Esc back |
| Picture area has the focus | 1 with your change (A), 2 before (B), F flip, S side by side, X slider, D only what differs, G all sizes, E exact picture, H handles; N and Shift N next / previous finding or place that differs |
| Sequence | Space play, Left / Right one frame (Shift: 10), Home / End |
| Handles on, a part picked | arrows move the part (Shift: 10 px) while the view line shows "Moving: Loadout panel"; Esc lets go |
| Change | Ctrl Z undoes one step ("Undo all" has no key); Ctrl S save as a variant; Ctrl Enter Keep |
| Review | J / K down / up, Enter open |

Rules: Tab is only ever focus. Single-letter keys work only while the picture area has the focus, and Keys has a
switch to turn them off and a way to change them (WCAG 2.1.4). The arrows never change the HUD unless
Handles is on and the sign is showing. The magnifier follows the pointer; a click holds it. Keys are shown in
tooltips, in the Keys sheet and beside each command in Ctrl K, not as sentences on screen.

### 6. Empty, loading, failed (picture 6)
Six states, each: one sentence of cause in the UI's words, what is kept, at most two buttons. First time with a
game ("Not proven for Freelancer 1.1": prove it now, about 15 minutes by itself, or carry on without). A save that
does not build (the error's lines; the last good picture dimmed). The engine stopped mid-sequence (what was
judged, that the run is not a pass, "Play it again from the start"). A long build (seconds of about how many;
"your open moment and your change are kept"). An old recording (the Not proven stamp, why, "Record it again").
A search with no result (the nearest name). Not drawn: no game found; nothing waits in Review; the bench program
gone (today's banner). A picture that takes under 0.3 s shows no progress at all.

### 7. Names (the window's words; the code's in brackets for the sessions)
| Word | Means |
|---|---|
| Game | one installation folder (HD Edition 0.7.1, the original 1.1, any other) |
| HUD | what draws: the game's own, or a plug-in such as HUD 2 |
| Moment | one situation, still (a recorded state, a docked page scene) |
| Sequence | a moment over time: recorded in a game, the last seconds kept, scripted, or played by the game's engine (clip, timeline, walk) |
| Check, finding | a rule; what it found, at a place and a time. A finding is **new** until it is **known** (accepted with a reason: the baseline) |
| Shown too briefly / Game window showing through / Jumps / Never settles / Flashes too fast / Text changes after opening | T1 / T2 / T3 / T4 / T5 / T7 |
| Overlap, Cut off, Off the screen, Too close to the kept-clear area, Text too small, Low contrast, A needed part is missing, Costs too much to draw | the sweep's rules |
| Change, variant, Keep | an edit; a named set of edits kept in the bench; writing them into the HUD's files |
| Run | one go of checks over many moments, by a person or from a command line |

**The trust stamp: three states, each always with its word, and nothing else wears the square.**
| Stamp | Means |
|---|---|
| filled square, **Proven** | equal to the game's own drawing of this moment at this size |
| empty square, **Not proven** | drawn by the bench and never compared, or compared and found different; a number says how much |
| dashed square, **Preview** | your unsaved change, drawn fast; a change is never Proven before it is kept and built |

Where a picture came from ("a frame from the game") and a value outside play are said in words, with no stamp.
A part that differs wears "≠".

### 8. The look
- **Type:** the system's face (Segoe UI Variable on Windows), 13 px text on 20 px lines, 12 px for captions, 15 px
  semibold for the app name and a sheet's title, 20 px for a page title; tabular figures; sentence case.
- **Colour:** neutral greys, no tint. **One fault colour** (red-orange `#ff7a5c` on dark, `#c2371a` on light; the
  review worked out 6.0:1 and 5.1:1 from the values) for new findings in the strip, the lists and the library,
  and for a failed build: never on the picture, never alone (always a triangle and a word).
- **Chosen things** look the same everywhere: a quiet fill and a short accent mark at the left edge (Windows 11's
  own list style, from memory), in the library, the tables and the picker.
- **On the picture:** drafting marks only, white with a black casing: dashed = changed by you; a numbered tag =
  a finding; four corner brackets = picked or pointed at (with Handles on they gain four edge grips); a thin
  outline = can be moved; dotted = fixed here.
- **Density:** 28 px rows, 24 to 28 px controls, a 4 px grid (8 between controls, 12 between groups, 16 at edges).
- **Dark and light:** follows Windows, a switch in Settings (picture 1 in both).
- **Motion:** none for its own sake; reduced-motion honoured.

### 9. As a stand-alone tool
- The core's words (7) name nothing of FLvibed. "HUD Bench" is the title; the game and HUD are in the sentence.
- **A HUD plug-in** brings: its drawing code for the preview, its settings and layout numbers, its state fields
  with ranges, its own checks, and where Keep writes. The game's own HUD needs none of that: it can be looked at,
  compared and checked, and its Change tab says "This HUD is drawn by the game itself. Edit the mod's files;
  press Read the game folder again (about 20 s)."
- First start is the picker; nothing is assumed about where a game is. No network; pictures stay local. The
  command line does everything the window does (`actions.tsv` stays the one list); "Copy as command" and "Copy a
  link" sit beside every action in Ctrl K. A run's name is whatever the command gave it.

## Design decisions with their frames

Each decision row: what was chosen, by whom (MAINTAINER = the maintainer's answer; INTERIM = chosen in the maintainer's place while away, reversible), why, the alternatives, and where the frames are. A frames folder written as `reticle_v12b\...`, `threat_sphere_v1\...`, `flight_hud_holo_v1\...` is under `build\package\issue-frames\` (git-ignored; kept); a named study ("the multiplayer click study") is a study of the 12 Nov 2026 audit (development history only). A design page holds what is correct and relevant now, not a diary: a row a later decision supersedes or makes irrelevant is archived (removed; a pointer row names the git history that holds it) (the maintainer, 29 Nov 2026, replacing "rows are never pruned" of 19 Nov); a later row says which earlier one it supersedes.

| # | Date | Area | Decision | By | Alternatives | Evidence |
|---|---|---|---|---|---|---|
| 47 | 21 Nov | HUD bench: how its window is built | Kept as it is today: plain HTML / CSS / JavaScript pages served by the bench program itself on this PC only; no framework, no package manager, no build step, no network; controls generated from what a HUD plug-in declares | INTERIM (bench planner, the HUD bench plan, section 4.2; a proposal until the maintainer answers the HUD bench plan, question 6) | a native Dear ImGui program (one exe, but a vendored library, its own text and zoom, no links into a view); Electron / React / Storybook itself (a package chain that breaks with time); a WebView2 host window (drops the browser's app mode, adds an SDK) | the HUD bench plan "Durable"; build\package\issue-frames\hudbench_plan\ |
| 48 | 21 Nov | HUD bench: what a recording holds | The game's facts as HUD-neutral models (a "scene": context, screen, device, settings, clocks, one model per standing screen, holes), not HUD 2's own inner structs; a HUD's private carried state only as an optional part for exact proof | INTERIM (the HUD bench plan, section 2.1-2.2; the maintainer's "ANY custom HUD, ours simply being AN option") | keep recording each HUD's own structs (cheap today, but one recording serves one HUD and dies with any struct change) | the HUD bench plan, 3 |
| 49, 51 | 21 Nov | HUD bench: the classic HUD; the window's look | Archived: superseded by rows 59, 60. Full rows: `git show 7c10ffcc:docs/design/bench.md` | | | |
| 50 | 21 Nov | HUD bench window: layout (**amended by row 61**) | Picture first: states at the left in plain words by where the player is, one bar over the picture for HUD / screen / HUD size / input / backdrop, compare modes on the picture, changes and the picked part at the right, the verdict as sentences below; two more pages: all sizes at once, and what waits for the maintainer's look | INTERIM (open as the HUD bench plan, question 6) | today's one left column of five stacked sections; a dashboard of result tiles; tabs per tool (inspect / compare / settings) | mock-ups 1_workbench.png, 2_all_sizes.png, 3_waiting_for_your_look.png |
| 52 | 21 Nov | HUD bench: who makes a changed look the reference (**amended by row 62**) | Never the run that found the change: it goes to the "waiting for your look" list; the maintainer keeps the new look or the old one; whoever runs the bench may accept only a change the maintainer already asked for, with the reason written | INTERIM (open as the HUD bench plan, question 7) | runs re-pin by themselves; the maintainer accepts everything, always | mock-up 3_waiting_for_your_look.png |
| 53 | 21 Nov | HUD bench: what is compared | Draw lists, exactly, wherever a list exists; pixels only for pictures of the game's own drawing; a result that cannot be proven (old header, partial scene, unrecorded size, made-up value) reads "cannot judge" and never counts as a pass | INTERIM (3.3; fail closed) | pixel comparison with tolerances throughout (graphics cards and capture add noise); counting unproven results as passes | the HUD bench plan |
| 59 | 21 Nov | HUD bench: the game's own (classic) HUD. **Supersedes row 49** (which read as a decision; it is the maintainer's question 1 of the HUD bench plan revision 1, open) | Proposed, not decided: pictures taken in the game with the game's control rectangles (a), together with a geometry model of where the classic panels stand at any size and HudShift setting, from the exe's constants, HudShift.ini and the camera's scale, trusted only at screen shapes checked against pictures (b); the mod's layers drawn live on top; a hidden game that fetches a missing picture (c) afterwards, if asked for often | INTERIM (bench planner, revision 1 after the HUD bench plan critique, findings 1 to 3; open as the HUD bench plan, question 1) | pictures only (a alone: nothing at an unrecorded size); the hidden game first (c: exact, a game start each time); Freelancer-Decomp as a stand-in renderer (d: vanilla 1.1 only, HD Edition's jflp.dll / HudShift.dll crash it, never checked against retail); a hand-built copy of the classic drawing (months, never provably equal) | the HUD bench plan; FLvibed\build\package\issue-frames\hudbench_plan\r1\5_classic_three_ways.png |
| 60 | 21 Nov | HUD bench window: look, revision 1. **Supersedes row 51** (its square controls with ruled lines, dark with one amber accent and left accent bar are on the AI-default lists it cited) | No colour of its own: neutral greys with no tint and no accent; the selected row in Windows' own selection colour; the browser's own controls, following Windows' light or dark; regions by surface tone and space, not ruled lines; marks on the picture as black-cased white lines told apart by style (dashed = changed by you, solid with a numbered triangle = a note, hatched = the game's own drawing); the picked part in the game's own target brackets; the bar over the picture reads as a sentence; rulers, a caption strip, a magnifier; every state a shape and a word | INTERIM (the maintainer's "least AI slop"; open as the HUD bench plan, question 5) | the first round's look (row 51); a full Freelancer skin on the tool (it would compete with the HUD it shows); a custom-drawn control set (ages, and is what the slop lists describe) | r1\1_workbench_dark.png, 1_workbench_light.png, 7_dark_and_light_side_by_side.png, bench.css |
| 61 | 21 Nov | HUD bench window: layout, revision 1. **Amends row 50** | As row 50, with: the notes and their Show buttons beside the picture at the top right (not a strip along the bottom); the magnifier and the part under the pointer in one place; Fit as the largest whole step that fits, with 1:1 and 2:1; the surround's shade as five swatches; "All sizes" with two marks per picture (the layout's notes, and whether that size is proven against the game); a Clips page; designed states for nothing recorded, building and failed | INTERIM (after the HUD bench plan critique, finding 11; open as the HUD bench plan, question 5) | the magnifier floating over the picture (the maintainer's to pick); one glass with a switch instead of two | r1\1_workbench_dark.png, 2_magnifier_4k.png, 3_all_sizes.png, 6_states_and_clip.png |
| 62 | 21 Nov | HUD bench: "Changes to look at", revision 1. **Amends row 52** (the first mock-up said agents never keep a look, against this row) | Only real changes are listed, never equal pictures; pictures with the same change are one entry and one decision; an entry is either "kept by the lead, because you asked for it" with the maintainer's words, shown for the maintainer to undo, or "not asked for: waiting for you", which only the maintainer may keep; crops at 2:1; a history of kept looks by date | INTERIM (open as the HUD bench plan, question 6) | only the maintainer keeps, always; every picture its own entry | r1\4_changes_to_look_at.png |
| 63 | 21 Nov | HUD bench: how the time saving is stated | As a range until the first measuring step has timed every walk step: the automatic round from 64.7 game-minutes to between 27.4 and about 50 (15 to 20 minutes on the clock), with what a test change alone saves (about 2.5: one game reused) apart from what the bench saves; the per-change saving (about 51 game-minutes to about 2 for a look-only change to a docked screen) as the main claim; the measuring step is a hard gate before the page units | INTERIM (the HUD bench plan and 7 revision 1, after the HUD bench plan critique, findings 4 and 5) | the first version's single figure "about 25" (did not add up: its own column gives 27.4) | the HUD bench plan |
| 64 | 21 Nov | HUD 2 and the bench "made for each other": the order of adapting what is already rebuilt | Proposed: now, the pages' facts made writable and the pages recorded (the small gap; it is what moves the docked screens' checks off the game); later, one at a time by test minutes saved once measured: the map's scene, the prompt bar, the strips and frames round the pages, the goal panel, the pad's layer on the game's HUD, the subtitles' panels; menus only on the maintainer's word. Each is a restructure with no visible change, in its own commit. Where the two pull apart: the game's speed wins over the bench's wish for data; the HUD's freedom to change wins over the bookkeeping; the maintainer's parked redesigns win over full coverage; neutral facts win over HUD 2's private structs; the draw kit must record all it draws | INTERIM (the maintainer's note of 21 Nov; open as the HUD bench plan, question 8) | adapt everything before the rebuild goes on; adapt nothing until the rebuild ends | the HUD bench plan (the inventory table, counted from the code on 21 Nov) |

## Decisions
The maintainer's standing decisions on the bench (the latest word wins).

- FIRST priority since 22 Nov: the bench simulates classic and HUD 2 1:1 in any state, catches every in-game bug, makes HUD
  edits easy, and replaces (almost) all in-game iteration; tools and workflow before features (22 Nov). Its INITIAL
  purpose "is fast HUD 2 design iteration with pictures and clips"; every other aim stays (27 Nov).
- 1:1 for three HUDs: the original, HUD 2, and the HUD of any chosen install as it actually runs (its mods, plugins, patches)
  (22-23 Nov).
- Native first: RE how the game draws and draw it in the bench; no hidden background game as the renderer; as little
  recording or pixel capture as possible; engine: try the silent engine, "Inside the bench" as contingency (22 Nov).
- One click to start, close the window to stop, no scripts or prompts for the maintainer; usable by the maintainer, agents and scripts alike (13, 22 Nov).
- The window: extremely usable, intuitive, not "AI slop", researched and critiqued; it will be spun out as a standalone tool
  and also embedded in STRATOSPHERE (22-23 Nov).
- The takeover from in-game checks: "All at once" at the end, not family by family (22 Nov); and only once the bench is
  known for sure to replicate all HUD and all UI 1:1 (27 Nov); the takeover script waits for that too.
- The tools write no uncompressed screenshots: frames are lossless PNG under a size cap, proof pictures expire after 3 days,
  a re-run replaces the earlier frames and keeps its verdict text (`tools\bench\README.md` 3.5); the HUD test
  (`tests\game\hud_modules.ps1`) follows the same rule.
- Grabs from a hidden test copy for HUD 2 design pictures (27 Nov) ended 30 Nov: the bench draws them (U1b, e1f2af58);
  the aim stays a fully self-sufficient bench "reliant on exactly zero bits of static evidence" (27 Nov).
- The HD darkening and any stray pixel: no allowance in the judge (no second-run, level or named-exception rule); the bench
  is to be a 1:1 mirror of the in-game HUD "under all circumstances": a miss is fixed at its cause (27 Nov).
- HUD 2's drawing budgets fail (2 Dec, "Yes, budgets fail"; was 27 Nov's "never a failing check").
- HUD 2 without recordings: the bench makes the ship's situation itself (27 Nov): the flight HUD from a model in text (`flbench
  core --model`; the bench's one drawing of it since 9 Dec), the older HUD 2's made set from the game's own `hud2 sim` fill
  (`hud2_simfill.h`); fonts and icons still from the game folder given. Its pictures are "not re-proven" until a game run checks them.
- "The bench needs to be able to run on its own, as well as work with whatever game folder given to it" (27 Nov): no
  install needed once HUD 2 has its own fonts and icons; a given folder is read, nothing of it kept.
- Game logic (2 Dec, OW:1153): the bench may use a local game installation, modded or otherwise, to simulate game logic 1:1
  where relevant, with its own implementation as the fallback (like HUD drawing), so any HUD or UI element of any game, classic,
  HUD 2 or a mod's, can be viewed, edited and simulated by humans and agents alike.
- What the bench "can't know" (2 Dec, OW:1165): the bench learns the save's ship and replays the session, so it mirrors 1:1 any
  HUD with any data and any in-game change; the baseline does not move.
