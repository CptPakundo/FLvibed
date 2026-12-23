# The HUD Bench

The bench draws the game's HUD and menus, the classic HUD and HUD 2, **without running the game**, and proves that what it
draws is what the game draws. HUD work is seen, edited and checked in seconds; in-game testing is to be replaced by it. Why
it is built this way, where it stands and the maintainer's decisions: `docs\design\bench.md`. The formats it reads and writes:
`FORMAT.md`. Everything it reads and writes stays on this PC: recordings hold the game's names, fonts and art, so nothing
under `build\bench\` or `research\experience\bench\` is ever published.

Two halves:
- **HUD 2** is drawn by its own game-free code (`modules\hud\src\h2\`) from made facts (`flbench core`). The older HUD 2, out of
  the game since 19 Dec (`hud2_frame.*`, `hud2_parts.cpp`, the page views), is replayed from recorded frames, its
  draw list compared vertex for vertex (section 3.1).
- **The game's own HUD** is drawn natively: the chosen install's models, textures, fonts and render chain, from the records
  of the game's control tree; proven per install against frames of that install (sections 3.3, 3.4).

## 1. Start it
Double-click **HUD Bench** (the shortcut beside FLvibed): one window; closed, nothing keeps running. A bench older than the
HUD code is rebuilt first (~30 s; a failed build shows its last lines). A lost shortcut: `tools\bench\app\make_shortcut.ps1`
(the lead's). The first start opens the game picker: which game folder, which HUD.

Build it by hand: `tools\build\buildlock.ps1 bench` (-> `build\bench\flbench.exe`). Its test: `tests\game\bench_level1.ps1`
(no game).

## 2. The window in five minutes
The window's design: `docs\design\bench.md` "The bench window". In use:
- **Top line:** Workbench, Review (with the count of runs waiting for you) and Design, **Find or do anything** (Ctrl K: every place,
  view and act; with a word typed every moment, sequence, page, run and layout number; beside each its key, **Copy as
  command** and **Copy a link**), Keys, Settings.
- **Left, the library:** moments grouped by where the player is. *In space*: the recording's moments (most crowded first),
  then the sequences (clips, the last seconds kept, timelines; a run with findings wears a red-orange triangle). *On a
  base* / *Neural Net*: HUD 2's docked and NeuroNet pages from the scene library, and the watcher's and engine's runs. *The
  game's own HUD*: every capture holding the game's interface records. A click draws one.
- **Middle, the picture,** under one sentence of choices: "Showing [HUD 2] in [the game] on [a 1280 x 800 screen] at [100 %]
  HUD size, in the [Standard] layout, with [a pad] over [black]" (the screens: the recorded sizes and eight shapes from
  1024 x 768 to 5120 x 1440). Views: **One picture** (with your change, or before), **Compare** (with before, the exact
  picture, a saved variant or the game's own frame; side by side, flip, slider, or only what differs), **All sizes**,
  **Handles**, zoom in whole steps, **Exact picture** (through the game's own graphics chain, ~1.3 s: the truth; the rest is
  the fast preview). Under it the size and the trust stamp: Proven / Not proven / Preview. A sequence adds the time strip:
  transport, the whole run as one line with every finding, one lane per check that found something, the frames worth a look;
  Compare there shows a finding's frames before, flagged and after.
- **Right:** the verdict line ("Equal to the game · 1 change"; "3 new · 106 frames"), then three tabs. **Findings** (what
  changed, a value not reachable in play, a sequence's findings in time order, **Not judged here**). **Change** (your
  changes with their own Undo; the picked part's numbers; every setting the recording carries and every layout number;
  saved variants). **State** (ready-made cases: the longest real names, lists empty or full, every alert, three stacked, no
  shield, no target, hull 1 %; and every field of the state with its range). **Under the pointer**: a magnifier at true
  pixels, the place, the colour, the part. Then **Keep...** and **Save as a variant...**.
- **Review:** every run of checks, from the command line or the window, with no hand step: "Waiting for you" (the newest run
  of each kind with something undecided), then "Finished". A run's findings fold into things to look at (`folds.tsv`), each
  with its picture, **Open** and **Accept as known...** (asks the reason; `known.tsv`; Undo). **Kept looks** (`flbench
  looks`): a look that draws differently from the one kept last, with its cause, **Keep this look** / **Put the old look
  back** (only the maintainer keeps an unasked change). For agents: `flbench review --json`.
- **Design** (`web\bench_design.js`): the flight HUD over a made-up situation (5.2), a draft's places and every look file's numbers (`do places`, `placeset`, in a game `looktry`, live `looksave`: `decided\live_presses.tsv`), knobs, Copy as command (`do arch`);
  a save redraws it (~2 s); Not proven; link `#place=design&arch=<lines>`.
- **The game's own HUD** (the sentence's first choice): the picture is `flbench classic frame --records-only` for the chosen
  game and size (run as its own process, focus-safe), stamped Proven only where that game has a proof set. Its Change tab says
  the game draws it (edit the mod's files, then Read the game folder again); its State tab edits by part: hide a part, change
  a text box's string (a Preview, never proven).
- **Links** open the window at exactly a view: `#rec=<moment>`, `#seq=<sequence>&k=<frame>&f=<finding>`, `#page=<scene>`,
  `#cap=<capture>&cf=<frame>`, `#hud=game|hud2`, `#place=review&run=<run>`, `#gen=no_shield,longest&size=2560x1080`, with
  `#view`, `#cmp`, `#partner`, `#zoom`, `#size`, `#tab`.

**Edit, see, keep.** Save a HUD source and the picture follows: a file of HUD 2's core (build.cmd BENCH_CORE) in ~2 s, a
header the bench reads too (`hud2_layout.h`, `ui_meta.h`) in ~23 s (`tests\game\bench_hot.ps1 [-Full]`); in a live world's `frame` ~17 s; a failed build
shows its error over the last good picture. With **Handles** every drawn panel is outlined: drag to move, drag an edge
to resize, arrows to nudge (Shift 10 px) while "Moving: ..." shows; what a drag changes is a layout number or a live constant,
listed in Change ("Used in this moment" first, in plain words from `names.json`). **Keep** (Ctrl Enter) shows the change in
words, what was checked, **the exact lines** of `docs\data\UI_SPEC.json` / `core\ui_meta.h` or a constant's source line, then
writes them into the working tree as a hand edit would (never a commit; a record in the private bench folder's `keep`) and
rebuilds; **Undo keep** writes the old values back.

## 3. How a proof works
### 3.1 HUD 2: replay, level 1
(Pictures with no record at all: `flbench core`, 5.2; not a proof.)
A recorded frame of the old flight HUD (stored; no game records more; format `FORMAT.md` "Written by the game")
holds what HUD 2's two halves took in that frame: the inputs and state for Step (layout, fades) and for Draw, and every answer
the game gave them while they ran, in order (clocks, the typing state, the hotspot under the cursor). `flbench replay`
(`replay.cpp`):
1. runs Step from the recorded state with the recorded inputs, answering each question from the recording in order;
2. draws the under pass (the backing under the game's 3D views) when the game drew one;
3. runs Draw from the state the game's Draw took, into a pass at the game's size and text size;
4. writes the passes as a display list with the game's own writer and compares it with the game's list: per layer the vertex
   counts at each cut mark, each vertex's texture, colour and place (within 0.01 px), each layer's and font's fingerprint, the
   hotspots, Step's results.
Answers that run out or are left over fail the replay: the code asked something the game's code did not, so a change of the
code since the recording is caught. The verdict's first word: `EQUAL ... (bit for bit)`; `EQUAL` (within 0.01 px; the largest
move named); `DIFFERS`, `FONT` or `FAILED`; `PARTIAL` (a record older than a member the structs gained: read with the member at
its default, compared, never judged equal - record again for a proof).

The frame reads a preset's numbers through its host (`hud2_frame.h` FrameHost `preset`): the game never sets it; the bench
gives copies with the run's numbers. That member is the bench's only change to the game DLL's sources.

**Not drawn by the replay (holes, never counted):** the comm caption, the game's 3D views of target and ship, the
radiation art, the comm portrait, the game's target bracket, the pad's prompt bar (another module's pass), the subtitles'
panels, ship outlines.

### 3.2 HUD 2's pages
`flbench pages` draws the docked and NeuroNet page views again from the scenes the game recorded (`page scene`,
`modules\hud\src\pages\page_record.cpp`; `tests\game\base_pages.ps1` and `tests\game\nn_pages.ps1` take one at every state they walk,
into `research\experience\bench\scenes\<target>\<walk>\<size>\`) and compares each with the game's slice of the pass: every
vertex, the kit recorder's items, the hit boxes, the clock's tape used up. What the shell draws round the view and what the
game draws through it are named holes. The views are the DLL's own sources, linked by `plugins\hud2_pages.cpp`.

### 3.3 The classic HUD: the native drawer
`classic\` draws the game's interface art with no game: the chosen install's `.cmp` / `.3db` models, meshes, materials,
textures and material animations, through Direct3D 9 off screen, with the install's own state tables (`dacom.ini
[RenderPipeline]`, the exe's stage-0 mip filter, `cameras.ini [WinCamera]`, jflp's fit) and its graphics wrapper. By default
every picture goes through **the install's own Direct3D 8 chain** (`classic\drawer8.cpp`: a copy of its `d3d8.dll`,
`dxwrapper`, `d3d9.dll`, `dacom.ini`, the device made as rp8.dll makes it; the system's `d3d8.dll` where the install has none),
so whatever the wrapper does reaches the picture without a table; `-Device d3d9` uses the bench's own device with the wrapper
as a table. The drawer takes draw commands (`classic\cmd.h`) from the native builder (`model.*`) or a capture's replay
(`capture.*`). The game's text recipe runs natively through the same GDI calls (`classic\text.*`: fonts.ini fitted per screen,
A1R5G5B5 pages, the Font::String layout); rich text likewise (`classic\rich.*`: rich_fonts.ini, the exe's styles, the wrap,
the BigImage tiles). The session's material library is replayed from the capture's `library.txt`, so a name several files
define draws with the definition the game held. Game facts: `docs\game\README.md` "The interface's text", "The rich text", "A
whole docked frame's draws", `docs\game\rendering.md`.

A pixel check (`classic_compare.py`, `frame_check.ps1`) judges per element: a pixel is off only when off from both the game's
frame and the replay of the game's own calls (**the two-reference rule**), by more than 2 per channel; edges a named class.
The card's own resolve can shade a few pixels otherwise from run to run (`classic\resolve_states.py`, `two_ref.py`): counted as
the card's spread, not a miss.

### 3.4 Proof per install: `flbench prove`
`flbench prove <game folder> [--plan-only] [--sizes WxH,...] [--keep] [--code-exe <exe>]`: the proof set is taken from that
install itself, so an install nobody has frames of proves itself. It plans the set and its place in the store
(`research\experience\bench\proof\<key>\`, keyed by what decides the picture and the adapter), then, detached from
the foreground (`classic\nofocus.h`), `classic\prove_game.ps1` makes throw-away copies of the folder
(`Install\instances\proof_<key>_<n>`, deleted after; the source's file list checked unchanged by size and time, `ReShade.ini` /
`ReShade2.ini` (every HDE game rewrites them through hard links) by content: `classic\prove_source.ps1`, self-test
`prove_source_selftest.ps1`), runs per size one hidden
engine walk in flight and one docked (two games at most at once), judges each with `frame_check.ps1` and writes `verdict.txt`
(PROVEN only when every judged frame of every size is). While `..\.flvibed\no_games.flag` stands it runs only by the flag's
`flbench-prove` exception (`tools\test\nogames.ps1`). Exit 7 refused, 0 proven, 4 not all, 1 failed. A stored picture counts
only for the drawer that drew it (flbench.exe's SHA-256).

### 3.5 Frames on disk: PNG, a size cap, an expiry
Every picture is a lossless PNG (`classic\framestore.cpp`, Windows' WIC; a `.bmp` name written as `.png`); readers take
PNG or 32-bit BMP and a name's `.png` / `.bmp` twin; the judges pack the game's frames as PNG (1280 x 800: 4.1 MB BMP,
3-300 KB PNG). `flbench classic`, `watch`, `prove` keep `research\experience\bench` in bounds (`flbench store upkeep |
size | pack | slim | roundtrip`, cmd.h): a proof's earlier runs lose their pictures, keep their text; proof pictures expire
(`FLBENCH_PROOF_DAYS`, 3); over `FLBENCH_STORE_CAP_GB` (100) level 1 runs' lists (and older runs' `space_*.tsv`) go first (oldest run
first), then the oldest disposable pictures (proofs, grabs, `check`, sheets; never a reference). A level 1 run keeps lists
only of records not equal bit for bit (`-KeepLists`); `store slim
<folder> [--apply]` slims older runs. Log: `upkeep.log`; check: `tests\game\bench_store.ps1`.

## 4. How to ...
### 4.1 Try a setting, a layout number, a constant
```
tools\bench\show.ps1 pad_combat -Set hud_scale=130
tools\bench\show.ps1 pad_combat -Layout tools\bench\variants\example.layout.json -Size 3840x2160
```
`show.ps1 <state>` draws a recorded state (`-List`: 25 states, each `pad_...` and `kbm_...`) at 1280 x 800 (`-Size WxH`,
`-Record WxH` the recording, `-Frame n`) into `build\bench\show\<folder>\` and says first whether the unchanged frame is still
EQUAL to the game's, then what a change moved and where (per layer). To look: open `web\index.html`, **Folder**,
pick `build\bench\show`, A and B beside two files, **Flip** (F), "A | B" or "Difference".
- **Settings** by the names a record writes (`modules\hud\src\hud2_state_io.h`): `hud_scale`, `hud_preset`, `hud_fade`,
  `hud_opacity`, `text_size`, `hud_threats`, `glyph_look`, `family=playstation`, `rows.shield.on=0`, ...; a name sets every copy
  ending in it; `hud_size=small|normal|large` resolves as the game does; several with commas. A value the options page cannot
  choose is drawn and said ("OUTSIDE"). `hud_style` and `hud_transition` act before the recorded state starts: no effect.
- **Layout numbers** (`core\ui_meta.h` from `UI_SPEC.json` `hud2_presets`) in a small JSON file (`"standard.combat.loadout.h":
  0.12`; names starting with `_` skipped); `flbench layout-names` lists all 341. Which numbers today's code reads by name:
  Standard `combat.loadout.h`, `calm.context.y`; Focus's card, nav, hints, hold, ship, loadout, context and reticle numbers and
  its reveal timings (`hud2_layout.h` FocusCorners, ComputeWith, RevealRulesOf; `hud2_parts.cpp` FocusNum); Speedrun and Guided
  draw as Standard. "changed: NOTHING" means the number is not read in that state.
- **Live constants:** a constant written `FLV_TUNE_F(name, value)` (`core\ui\tune.h`: `constexpr` in the game, live in the
  bench) is a layout line `tune.<name>@<file>:<line>` (`flbench tune-names`; e.g. `"tune.kLoadPadX@modules/hud/src/hud2_parts.cpp:976":
  0.03`); Keep writes it into that line. Other `k...` constants, the margins and aspect factors in `ui_meta.h` and literals:
  change them in the source (the window redraws by itself) or wrap one in `FLV_TUNE_F`.
  The flight HUD's (`modules\hud\src\h2`, `reticle_view.cpp`, `reticle_geometry.h`) too: `flbench do arch`.
- **Another screen size** with no recording of it: the text is measured anew, values the recording carries in its own pixels
  are scaled (so it is the first frame after a resize), eases snap, the hotspots are the bench's, the list's rows as recorded.

### 4.2 Add a page
1. The page itself is HUD 2's (`docs\design\interfaces.md` "The page framework"): a folder per family under
   `modules\hud\src\pages\`, the page's files registering themselves (`PAGE_REGISTER`, `pagelist.h`), its view a pure function
   of its model (`page_view.h`, `page_kit.h`), so the bench can link it.
2. Let the bench draw it: declare the view (`FLV_VIEW(<ns>)`) and map the page's id to it in `plugins\hud2_pages.cpp`
   `ViewOf`.
3. Record its scenes: the walk that reaches it (`tests\game\base_pages.ps1`, `tests\game\nn_pages.ps1`) takes one scene per state; the
   library's own check `scene_check.py [--library <root>] [--exe <file>]` wants every expected page at both sizes and forms,
   and marks scenes OLD when a change reaches its walk's net (`tools\test\nets.ps1 -Changed -Base <build> -Reach`).
4. Check: `flbench pages --install <game folder> <scene or folder>...` (exit 0 every scene equal, 4 differs, 5 failed, 7 OLD:
   another schema id, 6 nothing worse than partial; `pages --schemas` this bench's schema ids). A view-only change is checked
   by replaying the last recorded scenes: the pictures it changes are the differences, nothing else may move.

### 4.3 Add a check
- **A layout rule** for single frames: `modules\hud\src\hud2_sweep.h` (pure, `tests\unit\hud2_sweep_test.cpp`), run by `flbench
  sweep` over every case. Its baseline (`sweep_baseline.tsv`) **may only shrink**: a new finding is RED;
  `--write-baseline <file>` refuses to add a key unless `--grow "<reason>"`.
- **A rule over time:** `sequence.h` (pure; plant its fault in `tests\unit\bench_sequence_test.cpp`), then name it in `--rules` /
  a timeline's `rules`; a timeline RED with the fix reverted, GREEN on main (`timelines\promptlay_settle`, `drainhit`).
- **A state case:** a generator in `stategen.h` (member sets over the record, the editor's own lines).
- **A field's range:** a row in `state_ranges.tsv` (valid and play ranges, unit, source); `flbench fields --lint` and
  `tests\unit\bench_ranges_test.cpp` fail a field with no row or a row that decides none.
- **A budget:** `cost_limits.tsv` (per state and part: over fails; only `cost --retake --who --why` writes it).
- **A window action:** a row in `actions.tsv` (its request, what the window does) and its handler in `serve.cpp`;
  `tests\game\bench_parity.ps1 [-Window]` checks the server's and the command's answers byte for byte.

### 4.4 Add a game install
`flbench installs --add <game folder>` (refused unless it is a game), then `flbench prove <folder>` (3.4). What the bench knows
of it: `flbench install <folder>` (4.5's reference).

## 5. Reference
### 5.1 The replay and its variants
- `flbench replay --install <game folder> [--out <folder>] [--brief] [--looks] <record or folder>...`: exit 0 equal, 1 an error,
  2 install refused (no game font), 3 a font differs, 4 a list, hotspot or Step's state differs, 5 failed, 6 partial (no pass).
- With `--set <name>=<value>`, `--layout <file>`, `--size WxH`, `--name <word>`: a variant (`replay.h` ReplayVariant), per record
  the unchanged and changed frame, `variant.txt`; exit 4 the unchanged frame differs (record again), 5 an override cannot
  apply. With a change the clock's questions are answered leniently (counted).
- `flbench diff <a.fldl.json> <b.fldl.json>`: two lists as sets of corners; exit 0 same picture, 4 not.
- `flbench do <action> [key=value ...] [--body <file> | --body-text <text>]`: any window action with no window (the same
  server code; `do --list`; JSON; exit 0 answered, 5 refused). E.g. `do reads --body-text "rec <record>"` (which numbers move
  each panel, measured by drawing a step either side), `do drag panel=loadout edge=top dx=0 dy=24 ...`, `do keep --body-text
  "layout standard.combat.loadout.h=0.12"` (`write=1` writes). Keep alone: `keep.py [--dry] [--json] <name>=<value> ...`.
- `tests\game\bench_keep.ps1` (Keep vs a hand edit, byte for byte, in `scratch\` copies).

### 5.2 Any state: fields, generators, the sweep
Every field HUD 2's frame takes or carries (2,294: `in.`, `draw.`, `st.`, `st.m.`, the names of `hud2_state_io.h`) has a row in
`state_ranges.tsv`: **valid** (outside, refused), **play** (outside, drawn and marked "not reachable in play"), unit, source; `*`
any run, `#` an index, the first match decides. `flbench fields [--lint] [--json] [<record or folder>...]` lists them (`--lint`
exits 4). Any field is set with `--set` (`st.m.threats.3.name=`; a `st.` set holds for the frame drawn).
**Generators** (`flbench sweep --gens` lists the 18): `longest` (the install's longest names per slot, `flbench texts`), `empty`,
`full`, `no_shield`, `no_target`, `hull_1`, the `alert_*` kinds, `alerts_stacked`, the `shield_*` states.
**The sweep:** `flbench sweep --install <game folder> --baseline tools\bench\sweep_baseline.tsv [--only <text>] [--json]` draws
1,500 cases (a full recording's first 50 frames x 8 shapes x {recorded texts, `longest`}, every other generator at 1280 x
800), judged by `hud2_sweep.h`'s rules (overlap, keepout, cut, offscreen, floor, untagged, badbox; titlesafe
counted), contrast, required elements, the arch. Key: case, rule, tags. Exit 0 green, 4 red, 5 not drawn. Cost over
`cost_limits.tsv`: shown. `flbench texts --install <game folder>`: the longest texts per kind to
`build\bench\texts.tsv` (private; made if missing).

**The flight HUD made from nothing:** `flbench core --model <file.txt>[+<more.txt>] --install <game folder> [--size WxH]...
[--out <folder>]` (every option: the head of `h2core.cpp`): the HUD as the game draws it (`--without <part>`: less) over a model in text
(`tests\unit\fixtures\hud2core\`), a PNG a size and `core_report.txt`, each element with its decision (none, or past `space.h`: exit 5).
`--decisions <folder>`: its `scenes.tsv` judged, also over time (`clips.tsv`; `lane.ps1 verify`), a frame's build time too (`overtime.h` kBuildMostMs). `--line-ahead <m>`: a navigation line so long. Design, Live, `sheet` draw by it in their process (`core_run.h`; same bytes). `--timeline <tsv> --at <s>`: facts changing over
time (`--middle-clip <tsv> --film <mp4>`); `--equip A..E`; `--tune <id>=<v>`; `--dock-page`: `dockpage.h`.
`flbench sheet --out <new folder> [--looks A,..] [--states ..] [--sizes WxH,..] [--clips ..] [--clip-size WxH]` (`sheet.cpp`):
looks x arch states (`core_run.h`) x sizes as one labelled `sheet.png` cut to the arch; per clip state the looks' grid as
`clip_<s>.mp4` (ffmpeg) and a six-moment strip; the times in `sheet.png.report.txt`.
`flbench type fit|sheet --install <game> [--data <tsv>] [--out <dir>] [--faction K,..] [--size WxH,..] [--watch <s>]` (U4):
five voices by role per faction, data in `type_scheme.tsv` (`--watch`: a save redraws), via the kit's ladder
(`hud2_kit.h`); the faces the game ships, `modules\hud\data\typefaces` (`--fonts`: another folder). `fit`: GDI per style; `sheet`: roles x sizes.

### 5.3 Sequences: clips, the last seconds, timelines
`flbench seq [--install <game folder>] [--rules T1,T3,T4,T5] [--json] [--frames] [--items <text>] [--out <file>] [--look A..E]
<timeline.json | clip folder | records...>` (`timeline.cpp`, `sequence.h`): exit 0 GREEN, 4 RED, 5 FAILED, 6 CANNOT JUDGE, 1 bad
arguments.
- **A clip:** one state's records in a row (`tests\game\bench_record.ps1 -Frames <n>`, up to 3600), each replayed against the
  game's list, then the rules; an event: a frame whose discrete inputs changed.
- **A timeline** (`*.timeline.json` in `tools\bench\timelines\` or the private timelines folder): a stage, a time step, events,
  expectations, on the bench's own clock. Keys: `about`, `subject` (`hud2`: Step / Draw from the `stage` record; `reticle`:
  `core\game\screens\reticle_rules.h` from `base`; `arch` too), `dt`, `seconds` or `frames`, `set`, `events` (`t`, `every`,
  `until`, `label`, `set`, `add`, `ease` s, `expect`), `rules`, `settle_seconds`, `judge_from`, `couple.subtitles`.
- **The rules** (the kit recorder's items, linked into tracks): **T1** anything a quarter opaque shown under 3 frames; **T3** a
  jump over 0.02 H in a frame, four times the frames around it, no event; **T4** past the 2 s settle window still changing in
  its last second; **T5** each part's most flashes in one second: told, never a finding (no limit: OW 2357). Items
  tied to the scene skip T3 / T4; a timeline at another size than its stage skips its first 0.5 s.

### 5.4 The transition watcher (a game: one background instance)
`tools\bench\watch.ps1 -Instance <your lane's instance> [-Checkout <folder>] [-Only <transitions>] [-KeepFrames]` (~2 min):
deploys the checkout's release build, loads SaveC701 (HUD 2, pad) at 1x (`fpscap 60` + `fixeddt 60`), arms `uitrace`, runs the
docked set (NeuroNet closes F5-F9, the six opens and closes, the ship dealer's last stage, SaveC7BP), each transition grabbed
every frame at 1280 x 800. Player files put back byte for byte (`run.log`); frames deleted once judged unless `-KeepFrames`.
`flbench watch <run folder>` judges (a kept run too, no game):
- **T2** a game control drawn (its bit 1 and every parent's, its centre on screen) in a state neither settled end shows (10
  frames each from the same trace: the design's own record, no hand list); **T1** such a state, or a game text at a place
  neither end draws it, for fewer than 3 frames; **T7** an open's page differing from its settled picture inside a settled
  text box (12 % of the box's pixels off by more than 40); a control on its own beat is the game's blink (`watch_blink.h`).
- Writes `findings.md`, `findings.tsv`, `t7_<open>.tsv`; exit 0 nothing, 4 findings, 6 cannot judge. `--agree <run>` compares
  two runs' keys (exit 5 disagree; a finding in other transitions is "intermittent"). `--frame <n>` lists a traced frame.
  Trace: `FORMAT.md` "The UI trace". Limits: one size a game (a back-buffer read breaks later Resets under HD Edition's
  wrapper, `docs\game\engine.md`); T2 cannot see HUD 2's own drawing or the 3D.

### 5.5 The silent engine
The install's Freelancer.exe with the checkout's release build as the **silent engine** (`core\host\engine.cpp`, test builds:
`FLVIBED_ENGINE=1`, the test switch, a background start): never shown, silent, held between frames, stepped by the walk
(`engine step`, `engine\engine_client.cs`); every wait a frame budget on the game's state, never time. Per frame the UI trace
and the engine's report (`FORMAT.md`). Player files put back byte for byte.
- **Docked (E1):** `tools\bench\engine\e1_walk.ps1 -Instance <n>` walks the docked set, about a minute; `flbench watch <run>
  --engine --install <the instance's game folder>` judges T1 / T2, T7 on the strings each text drew, each flagged frame drawn
  natively beside the settled one ("not proven").
- **Flight (E3):** `tools\bench\engine\e3_flight.ps1 -Instance <n> -Hud classic [-Scenes target_cruise,drainhit,noshield|saves,newgame]`:
  held from the main menu, each scene's save loaded in stepped frames; per scene the trace and report, HUD 2's frames as clips
  (`clip\`), the reticle's facts, for fights `world.txt` and the random state `rand.txt`. Judges: `flbench watch --engine`, `flbench seq`, `reticle_judge.py`. `e3_agree.py <run A> <run B>` compares two
  runs part by part. `seed` restarts the server's controller ticks so two runs draw the same random stream (`docs\game\README.md`
  "The random numbers in flight"); `-RandWatch` / `-ExecWatch '<module+offset>[:<n>]'` name the code behind the draws.
- **Whole frames (E2):** `e1_walk.ps1 -Instance <n> [-Size WxH] -CaptureFrom <an earlier E1 walk> -Out <run>` loads the reference
  capture (`flmptest.dll`) and logs, at the planned frames, every draw call, the whole control tree, the font and option
  tables, and the frame read back before ReShade; `classic\frame_check.ps1 -Run <run> -Install <folder> -Plan <that E1 walk>`
  judges each element by the two-reference rule. `flbench classic frame --install <game> --cap <capture> --frame n [--chain
  <folder>] [--records-only]` draws it from the records. `engine\store.ps1 put | list | draw -Key <key> | replay -Run <run>`
  files a frame's records under the key of what decides its picture and draws it later with no engine.
- What is proven: `docs\design\bench.md` "Where it stands". The docked windows' GL draws (tooltip, rollover, scroll and cargo
  bars) drawn natively with `FLBENCH_CLASSIC_GL=1` (default off), the rest replayed: `classic_holes.tsv` "docked windows".

### 5.6 The classic drawer's verbs
- `classic\classic_ref.ps1 -Instance <n>`: reference frames, a background game per size (~30 s; the test DLL
  `tools\test\mptest\flmptest_classicref.h` by FLvibed's `call` verb).
- `flbench classic draw --install <folder> --cap <capture>\<W>x<H> [--frame n] [--controls a,b] [--size WxH] [--chain <folder>]`
  (level 2 vs the game's calls at the capture's size); `flbench classic replay --cap ...` redraws the game's own calls.
- `classic\classic_check.ps1 -Cap <capture> -Install <folder> [-Device chain|d3d9]`: the pixel check per size and frame.
- `flbench classic text --install <folder> --size WxH --font <nickname> (--text <UTF-8> | --ids <n>)`: one string's fit and
  pages; `... --cap <capture>\<W>x<H> [--frame n]` the judge; `classic\text_check.ps1 -Cap ... -Install ... [-Verb rich]`.
- `classic\rich_ref.ps1 -Instance <n> [-Sizes ...] [-Scenes jobs,news,info]`; `flbench classic rich --install ... --cap ...`.
- `flbench classic frame --install <target> --cap <capture> --from <the capture's install> [--size WxH] [--code-exe ..]`: a
  frame drawn for another install or size from the records alone (`classic\layout.*`: HudShift v2.12's rules, else the exe's
  own floats; a control that cannot be placed is refused by name); `--edits <file>` (`hide <part>` / `text <box> <string>`).
- Focus: every classic draw starts out of the foreground (`classic\nofocus.h`, `tests\game\bench_nofocus.ps1 -Path
  classic|serve`); the capture never asks the device for itself (HDE's dxwrapper then deletes HUD 2's state block).
- `classic\grabgpu.ps1` (`grabgpu8.cpp`): portrait_gpu's card copy, six renderers.

### 5.7 HUD 2 through the same drawer
HUD 2's passes drawn by the classic drawer through the install's own chain exactly as the game's kit submits them
(`core\ui\hud2_kit_d3d8.cpp` Submit; `classic\hud2_native.*`), with the game's interface between the under and over pass: the
bench's truth for HUD 2 (the window's **Exact picture**, `/api/native`); WebGL the fast preview.
- `flbench classic hud2 --install <folder> --records <folder | record> [--size WxH] [--clear RRGGBB] [--chain <folder> | system]`;
  `... --cap <capture>\<W>x<H> [--frame n] [--scenes <folder>]`: the capture's frame finds its record by the layers'
  fingerprints (docked: its page scene), level 2 against the game's calls, then the frame with the other calls replayed;
  exit 0, 4 a level-2 difference, 6 no record. Every native picture is drawn after a warm-up of the same draws (`--cold`
  without): a fresh device shades a few glyph columns otherwise.
- `classic\hud2_ref.ps1 -Instance <n> [-State combat|live|<sim>] [-Docked]`, `classic\hud2_check.ps1 -Cap ... -Install ...
  [-Docked]`, `classic\two_ref.py <runs root> <group>=<cap>[:<check>],...` (exit 0: all proven); `-Passes`: each kit part too (`parts_judge.py`, `parts_judge_selftest.py`).
- Probes of the card (drawers settle each draw; `FLBENCH_SETTLE_TRIANGLES=1` each triangle, bench vs bench; `_CARD_SPREAD=1` none): `classic
  replay --rs-draws a,b|all --rs s=v,..`, `--warm-n N`, `--warm-present`; `FLBENCH_FPU=24|53|64`, `FLBENCH_NO_SSAA=1`, `_NO_MSAA=1`,
  `FLBENCH_REPEAT=n`, `_PRESENT=1`, `_DUMP=<path>`, `FLBENCH_CHUNK=n`, `FLBENCH_REREAD=1`; `classic\resolve_states.py <game
  bmp> <bench bmp or glob>... [--tol 2]` (the card's two resolves); `classic\nvdrs_read.py <exe>...` (NVIDIA profile, read only).

### 5.8 Installs
- `flbench installs [--add <folder>] [--packages <folder>]`: every game folder known (its own install, `game_places.tsv`, the
  folders added), each identified (product, version, Freelancer.exe's SHA-1 and FileVersion, the build `installs.tsv` names,
  the install key, its parts) with its proof state; JSON, as `flbench do installs` and the picker.
- **What runs with a game** (the maintainer, 23 Nov 2026: "the bench should preview the way a current game install behaves in
  actuality"): the folder as it stands is the install. The mods in it, in order (FL Mod Manager's own record,
  `tools\setup\flmm_state.*`, else a mod package matched file for file: `mod_places.tsv`, `--packages`); each DLL by the route
  the game loads it on (`classic\runtime.*`: `dacom.ini [Libraries]`, `freelancer.ini [Initial SP / MP DLLs]`, `[Resources]`,
  DLLs beside the exe with a system DLL's name), a listed DLL that does not load named with the reason; FLPatch's
  `EXE\patches.ini`; the settings it starts with (flplusplus's `PerfOptions.ini`); text overlays (FLRocket).
- `flbench install <folder> [--code-exe <exe>] [--packages <folder>] [--out <file>]`: the version (Common.dll's build), the exe
  (SHA-1, known builds, SafeDisc: `--code-exe` a decrypted exe of the same build), its patches (HD Edition's
  `FLDOCS\BinaryEdits.patch`), the render chain, the plugins (which the bench models: jflp, HudShift, flplusplus, FLvibed), the
  HUD's positions, the fonts, then per part native / PARTLY / NOT DRAWN and PROVEN or NOT PROVEN.
- `classic\install_check.ps1 [-Out <folder>]`: the three targets (HD Edition 0.7.1, upstream, vanilla), flight and the job
  board, and the rebase against frames of another size.

### 5.9 Measures (reports, never gates, unless named)
`flbench centre` (centre cover in the disc r 0.25 H round the crosshair, eye travel to shield, hull, speed, target, alert),
`flbench ink` (ink split into tied and fixed, the lower-centre band, the reading ratio per text group), `flbench contrast` (each
text's worst ratio over grey backdrops: the lint's contrast rule without frames), `flbench cost --budgets <tsv>` (A GATE, 2 Dec, the maintainer's words:
draws, vertices, area, glyph lookups, allocations per state, preset, part, arch;
over a row or none: exit 4; its own `# records:`; tag cuts, not marks; `--retake --who --why` raises); all `--install <game folder> [--out <file>] <record or folder>...`, drawing each record as Standard
and Focus (pure headers). `backdrop.py sample|sheet|measure` (`--selftest`): how hard a backdrop
HUD 2's places stand on, from flight frames on disk.

### 5.10 The window's server
`flbench serve [--parent <pid>] [--portfile <file>] [--port <n>]` (`serve.cpp`): 127.0.0.1 only, a port the system picks, the
page `web\bench.html` and its requests (each a row of `actions.tsv`; `/api/arch`'s report in an `X-Bench-Report` header), one draw in
0.1-0.4 s. A POST (what writes or starts) is taken from that page alone (its key, `Serve`). It ends with `--parent`, the window's
process, the page's goodbye (3 s: a reload survives) or 15 s without its ping. The launcher `app\bench_app.ps1`
(the shortcut's, by `conhost --headless`) builds when stale, starts the server and opens the window (`app\browser.ps1`: a
Chromium browser in app mode, a profile per start, else a tab), and on close ends both and deletes the profile. Saved variants:
`research\experience\bench\variants\`.

### Causes outside the picture (B9, 22 Nov 2026)

Faults no frame shows: a freeze, a hitch, a press that went to the wrong handler, a focus written by two owners (audit `321_`
sections 4 and 9, results `343_`). One scenario a run, the silent engine with the fault watch on, then the judge:

```
tools\bench\engine\b9_faults.ps1 -Instance <your lane's instance> -Scenario hold|zones|padgap|focus
```

| Scenario | Plays | Rule (`b9_judge.py`) | Re-finds |
|---|---|---|---|
| `hold` | HUD 2, FLvibed's workers held from the main menu, SaveC701 loaded docked, then `set hud_style 0` (HUD 2's give-back) | **held**: the game's thread waited past the limit (2 s) while the workers were held; waits, T6 listed | `312_` |
| `zones` | SaveC706 in space with the pad; past the load's entry the pad connects (its haptics read the zone fields 10 times a second), 300 frames | **files**: FLvibed's file calls on the game's thread in a frame of play (not a load's frame, not the 60 frames after one: `--entry-frames`); waits, T6 listed | `317_` |
| `padgap` | SaveC706 in space, stepped: INVENTORY asked, the D-pad's right pressed 0, 3 ... 48 frames later, the window stood, closed, again | **t8**: a press that reached an acting owner other than the one the screen settled on, the window already announced | `313_` |
| `focus` | SaveC701 docked with the pad, stepped on the virtual clock at 3 frames a second (`-Fps`): the pause menu opened and resumed 10 times | **t9**: a cursor target one owner set and another dropped before the game read it | `315_` |

A run takes 20-45 s; player files put back byte for byte; `findings.md` in the run folder
(`research\experience\bench\b9\`) names each finding with the stack's FLvibed functions (the build's map file). Exit 0 green, 1
findings, 6 cannot judge. A site fine by design goes into `engine\b9_allow.tsv`, with a reason.

**The fault watch** (`core\host\faultwatch.cpp`, TEST ONLY; the verb `faultwatch`), **its record** (`faultwatch dump <file>`) and
**the pad's owner trace** (`inputtrace`): what each taps, holds and writes, line by line, stands at the head of
`engine\b9_faults.ps1` (moved there whole, 21 Dec 2026).

## 6. Not yet
A reload of only what changed when a header the bench reads changes (today a bench build of what it reaches); the page views as a
reloadable library; handles on the docked pages; the shells' own drawing as views; T2 / T6-T9 in timelines; host timelines in
the game; the world and forced tiers (the bench's states are the model tier);
the takeover from in-game checks (`docs\design\bench.md`).

## 7. Files
| File | What |
|---|---|
| `bench.cpp` | the program `flbench` |
| `flight\` | `flbench core`: `scene.*` (what is shown) `draw.*` `decisions.cpp` `plates.cpp` `plates.h` `overtime.cpp` `overtime.h` `host.*` `raster.*` `report.*` `space.cpp` `clips.*` `studies.h` `insets.cpp` `arrow_sweep.cpp` `*_study.cpp` `program.h`, `--places` `places.*`, `--numbers` `looknumbers.cpp` `looknumbers.h`, `flbench models` `models_sheet.cpp`, `flbench icons` `icon*` |
| `core\` | HUD 2's core as the reloadable `build\bench\flbench_hud2.dll`: `core_api.h` its table, `core_dll.cpp`, `core_proxy.cpp`, `exports.ps1`, `hot.*` the watcher and rebuilds, `tune.cpp` the live constants |
| `replay.*` | a recorded frame replayed and compared (3.1) |
| `kitlist.*`, `fldl_write.*`, `FORMAT.md` | the draw kit's list back end; the list, atlas and fingerprint writers; the formats |
| `plugins\hud2_pages.*` | `flbench pages` (3.2, 4.2) |
| `state_ranges.*`, `stategen.h`, `sweep.cpp`, `sweep_baseline.tsv` | ranges, generators, `fields`, `sweep`, baselines |
| `sequence.h`, `timeline.*`, `timelines\` | the rules T1 to T5; `core_arch_low.tsv`, `core_damage*.tsv`, `core_demand.tsv`, `core_flight_life.tsv`, `core_line_ahead.tsv`, `core_prompts_rest.tsv` |
| `watch.*`, `watch_*.h` | the transition watcher and its judge; the window's view of runs |
| `engine\` | the silent engine's walks (`e1_walk.ps1`, `e3_flight.ps1`), client, store, judges; `world.ps1` `world_root.ps1` `world_host.cs` `world.cpp` `world_nets.ps1` (nets on a world): route 1 (`worldface.cpp`, `world_mcp.js`: agents), `flbench scene`; `backdrop_gate.h` |
| `classic\` | the native drawer, text, rich text, layout rebase, runtime, prove, the checks (`classic_all.cpp` builds it in) |
| `review.*`, `folds.tsv`, `known.tsv` | Review: runs, folding, accepted findings |
| `edit.*`, `keep.py`, `actions.tsv`, `names.json` | measured reads and drags; Keep; every window action and its command; the window's words |
| `drawcost.h`, `cost_limits.tsv`, `centre.h`, `contrast.h`, `backdrop.py` | the measures (5.9) |
| `installs.tsv`, `game_places.tsv`, `mod_places.tsv` | known builds; where games are found; mod packages |
| `texts.cpp`, `resdlls.h`, `record_check.py`, `scene_check.py` | `flbench texts`, its string reader; a recording's files checked against each other; the scene library's check |
| `show.ps1`, `serve.cpp` `placeset.*` `looklive.cpp` `looklive.h`, `app\` | the command line; the window's server, its drafts' writer; the launcher and shortcut |
| `web\` | window `bench.*` `bench_*.js` `bench_looks.js`, replayer `index.html` `fldl.js` `gl.js`, hidden browsers `drive_window.js` `drive_places.js` `shoot_window.js` |
| `typeroles.cpp` | `flbench type` (5.2) |
| `synth_fixture.js`, `test_replayer.js` | the replayer's tests (`FORMAT.md` "Testing it") |
| `variants\` | layout files; `example.layout.json` the worked example |
