# HUD 2: the design

HUD 2 is FLvibed's own complete interface (the HUD module, `modules\hud\`), chosen by the player instead of the game's own classic HUD (`hud_style`); the two are never mixed (`interfaces.md`). This page is HUD 2's index, where its design is heading and the decisions taken on the way. Its parts: `hud2_flight.md` (the flight HUD as built: principles, layout, behaviour, coverage), `hud2_reticle.md` (the arch, the threat scope and sphere), `hud2_presets.md` (the layout: the shared rules and Corners), `hud2_skin.md` (the skin over the game's menus, rooms, windows and dialogs); the docked pages `base_rooms.md`, the NeuroNet windows `neuronet.md`, the map `map.md`. The mechanism: `modules\hud\docs\` (`UI_HUD2.md`, `UI_HUD2_SKIN.md`, `UI_HUD2_PRESETS.md`, `HUD_CUES.md`).

## HUD 2's design direction: the three design prototypes

The maintainer, 25 Nov 2026: "The HUD design experiments very much represent the future of HUD 2, and should be considered as
such. The rebuild of HUD 2 on the backend and the bench are simply meant to facilitate any and all future HUD work and/or
compatibility with 3rd party elements such as mods and altered game configurations."

So the three prototypes below are the design of HUD 2, not throwaway experiments. All three are built in 0.5.0's flight HUD
(`modules\hud\src\h2\`; the prototypes' working copies are gone); their frames are in `build\package\issue-frames\` (git-ignored), their
rounds in the archive. The roll-out order (the maintainer's word, 18 and 22 Nov): the arch and reticle first, then the whole flight HUD in the
same "holographic" design language, then the rest of HUD 2 (its menus, docked pages, map and windows: in it for 0.5.0).

| Prototype | What it is | Design rounds (archive numbers) | Frames | Where it stands |
|---|---|---|---|---|
| **The arch (reticle replacement, "halo")** | A curved band of meter cells at the bottom centre (shield, hull, afterburner / cruise, energy), the ship circle splitting it in the middle, a flash language (red = bad, white / blue = good) | reticle rounds 14-16 and 18, the reticle build plan, the arch flash study (r17) | reticle_v12b\ .. reticle_v14\ | Approved and KEPT whole (29 Nov): 19l + 19m's bursts + 19p's battery supercharge, `build\package\arch_v19p\`; built; its rules: `hud2_reticle.md` rows 108-112 |
| **The holo flight HUD** | The whole flight HUD (corner panels, targets, contacts, chat) in the arch's design language (PX4, `hud2_presets.md` 3.1) | the holo flight HUD design, holo flight HUD round 4, reticle round 6 | flight_hud_holo_v1\ | Built; the layout is row 107's |
| **The threat sphere** | A sphere pointing at the threats (nearest, hitting, firing, launching, locking on), replacing the holo ring | the threat sphere design, critique and build plan | threat_sphere_v1\ | Built, in two places: the threat scope over the target list (the default, shown while threats are in range: OW 2535) or round the ship (HUD PARTS, THREAT SPHERE); `hud2_reticle.md` |

Decisions taken in these rounds, with their frames: the arch and the threat sphere in `hud2_reticle.md`, the rest below.

## Design decisions with their frames

Standing direction for the flight HUD (maintainer, 19 Nov 2026): respect screen space; visible only when needed, otherwise not a nuisance; the right mix of scale, positioning, animation / flash and readability.

Each decision row: what was chosen, by whom (MAINTAINER = the maintainer's answer; INTERIM = chosen in the maintainer's place while away, reversible), why, the alternatives, and where the frames are. A frames folder written as `reticle_v12b\...`, `threat_sphere_v1\...`, `flight_hud_holo_v1\...` is under `build\package\issue-frames\` (git-ignored; kept); a named study ("the multiplayer click study") is a study of the 12 Nov 2026 audit (development history only). A design page holds what is correct and relevant now, not a diary: a row a later decision supersedes or makes irrelevant is archived (removed; a pointer row names the git history that holds it) (the maintainer, 29 Nov 2026, replacing "rows are never pruned" of 19 Nov); a later row says which earlier one it supersedes.

The arch and reticle, the threat sphere: `hud2_reticle.md`. The bench's rows: `bench.md`.

| # | Date | Area | Decision | By | Alternatives | Evidence |
|---|---|---|---|---|---|---|
| 4 | 19 Nov | Flash rates of today's HUD 2 | The five rate fixes (1 / 1.5 / 2 / 3 Hz) go in with step 2 | MAINTAINER | fix now / keep | reticle round 12b |
| 10 | 19 Nov | MP top bar at 4:3 / 5:4 (HUD 2 draws no words: its 7 words do not fit, so the game's own icon bar shows over HUD 2 pages) | Make HUD 2's top bar fit there (squeeze / shorten as the dealer tabs did, card 3b "Squeeze further"), so no game bar mixes with HUD 2 | INTERIM (the maintainer's rules: no mixing classic and HUD 2; card 26 every menu fitted at every size) | leave the mixed look | the multiplayer click study; new frames in the fix lane |
| 21 | 19 Nov | Flight HUD holo: target | Target marks crisp, never dim blobs; target bars keep cells; nothing reads worse than today's HUD 2 | INTERIM (true value at a glance) | thin-line bars | flight_hud_holo_v1\01_*, 04_* |
| 23 | 19 Nov | Flight HUD holo: overlaps | No overlaps anywhere: 5:4 arch room, target rim vs picker / editor, every menu's prompt bar off the arch; the prototype may move parts (test only) to prove the layout rule | INTERIM (card 26) | skin over today's positions | flight_hud_holo_v1\07_*, 09_* |
| 27 | 19 Nov | MP top bar, pad form at 4:3 / 5:4 (LB / RB and View badges leave the 7 words 40-80 px short) | Bumpers (LB / RB) stand under the bar's ends instead of inside its plate; the View badge moves out of the plate too if still short; badge size unchanged | INTERIM (pad glyphs keep their size and stay at the bar; no game bar mixing) | (a) drop LB / RB from the bar (the prompt lane shows them); (c) smaller badges | mptopbar\ |
| 28 | 19 Nov | MP top bar, keyboard-mouse form at 4:3 / 5:4 | HUD 2's words replace the game's icon bar, spacing narrowed down to a quarter of the text floor; the room's name card wraps to 4 lines to stay clear of LAUNCH INTO SPACE | INTERIM (row 10) | the game's icon bar | mptopbar\ |
| 31 | 19 Nov | Flight HUD holo: target marks | Sharp marks with their two bars separated, never blobs; at least as readable as today's 20 pips at 1280x800 | INTERIM (row 21 not met in round 2) | round 2's 4-cell marks | flight_hud_holo_v2\04_* |
| 32 | 19 Nov | Flight HUD holo: prompts | Prompts fixed to their own panel's foot (wheel prompts, lifted row); nothing over the ship, the target mark (EDIT GROUPS) or the arch's numbers (green arrow at 5:4); click areas follow moved parts | INTERIM (card 26) | round 2's lifted row | flight_hud_holo_v2\05_* |
| 35 | 19 Nov | Flight HUD holo: warnings | Warnings = dark cells, the beating frame AND main text, high contrast, very noticeable (rows 98, 99, 103 carry the beat and the words' floor). The curved corner frames, the dropped depth strip and "in a fight only the changed part's frame lights" are archived (PX4's frame: the pointer row) | MAINTAINER | plain boxes; today's red card | flight_hud_holo_v3\15, 16, 23, clips 31-34 |
| 65 | 21 Nov | Other mods: a design aim for HUD 2 and the bench | Recordings name the install's plugins and mods and are never compared across installs; the bench assumes nothing of HD Edition's data; another mod's HUD can plug into the bench by the same contract as ours; HUD 2's panels inside another mod's interface only later, with a real partner; a recording on a modded install is the cheap compatibility probe | INTERIM (the maintainer's note of 21 Nov) | build a two-way integration layer now (speculative: nothing would use it) | the HUD bench plan |
| 89 | 21 Nov | Flight HUD holo, round 4: a corner or edge panel's frame lines | They run all the way to the screen's edge, flush on its last pixel row / column, at all four corners and every size; nothing stops in mid-air; only the corner facing into the screen is curved. The maintainer's words: "the outlines can't just stop before the edge of the screen - if it's a corner HUD element like that then it needs to draw till the end of the screen." Checked on 1,600 frame lines at five sizes | MAINTAINER (21 Nov) | lines end at the panel's own margin on a tick (the round's first build) | flight_hud_holo_v4\00_edges_whole_*, 00_edges_close_* (before / after, close crops of every panel's edges); 06_choices_* row 3 |
| 91 | 21 Nov | Flight HUD holo, round-4: a line's end at the top and left screen edge | Drawn 2 px past the edge and clipped: a line ending exactly on the edge lit that pixel row only half under the game's multisampling | INTERIM (a fix under row 89, not a look) | end exactly on the edge | flight_hud_holo_v4\00_edges_close_* (cells After); holo flight HUD round-4, section 2 |
| 18-20, 22, 24, 29, 30, 33, 34, 38, 90, 92, 93, 95, 97, 100-102, 104, 105 (and the superseded parts of 35) | 19-21 Nov | Flight HUD holo, rounds-1-4b: domes, rims, curved corners, the depth strip, rest-frame light, panel symmetry, the warning card's first build and arrival, test-frame details | Archived: superseded by the base look PX4 (29 Nov; `hud2_presets.md` 3.1) and row 107's layout. The full rows: `git show b71aee0e^:docs/design/hud2.md` (row 38: `git show 7c10ffcc:docs/design/hud2.md`). Kept in the table: rows 21, 23, 31, 32, 35's warning rule; panels keep their own size (row 106; the nav-dome / panel-symmetry question ends here); a cue that mirrors a game event shows every time (row 96) | MAINTAINER / INTERIM | - | flight_hud_holo_v1\ to v4b\ |
| 96 | 21 Nov | Flight HUD (all of it): flash and pulse rates | Designed rhythms (a warning's beat, the danger clock, pulses) keep whole-number or simple-fraction rates; NO upper limit (the 3 a second was ours, never the maintainer's: OW:602, 2357); a cue that mirrors a game event (each hit, shot, launch) shows every time it happens at the game's own rate, never capped or thinned. The maintainer's words: the 3-a-second cap "was an accessibility guideline fact that you adopted yourself ... I don't want this limitation to prevent direct reflection of in-game data and states, like taking hits and other similar things that happen at a faster frequency." | MAINTAINER (21 Nov, 20 Dec) | everything held to at most 3 a second (rounds 1-4) | holo flight HUD round 4 |
| 98 | 21 Nov | Flight HUD holo, round-4b: one beat for every danger | The warning cards and the missile chevrons beat on one clock: a 1.5-a-second top always falls on a 3-a-second top, whenever each warning came. Rates unchanged (3 and 1.5 a second); the chevrons' phase moved onto the cards' tops. Two cards 0.4 s apart: at most 3 tops a second together, their tops together, at all five sizes | INTERIM | each card on its own arrival's clock (round-4) | flight_hud_holo_v4b\12_two_cards_frames_*, 12_clip_two_cards_*; holo flight HUD round-4 |
| 99 | 21 Nov | Flight HUD holo, round-4b: the warning words at the bottom of the beat | Lowest light 0.75 (was 0.55) and 0.20 toward white (was 0.10): 3.8 to 4.0 : 1 on their dark cell at the bottom of the beat, measured at five sizes (round-4: 2.35 to 2.39 : 1); the frame keeps its full depth (22 % to full). Amends row 93's "words 55 % to full" | INTERIM | round-4's 0.55 (under the 3 : 1 floor); words steady | flight_hud_holo_v4b\07b_warning_frames_*; holo flight HUD round-4 |
| 103 | 21 Nov | Flight HUD holo, round-4b: a warning card's words and its colour | Each card's words and mark take the colour of the plate they stand in | INTERIM (a bug found in the captures, not a look) | - | holo flight HUD round-4 |
| 106 | 21 Nov | Flight HUD holo: the top panels line up? | MAINTAINER: each keeps its own size (B), as the panels may still change in content and format; warning beat kept as built; aim point arrows until the sphere, arcs only while lit. |
| 107 | 22 Nov | Flight HUD layout for the resumed flight-HUD work (the MAINTAINER's design decision, ~03:45) | MAINTAINER, verbatim: "The targets panel moves to the lower left, like in vanilla FL. / The top-right panel becomes the "contextual" panel, which can show details about the current target, sub-systems, cargo scan contents, allied ships (like the current lower-left panel), etc. The top-right panel becomes the "I can be whatever you want me to be" panel, essentially. Very dynamic, very contextual. / The top-left panel remains the "Objectives/Current Status/Timers" panel. / The side chat needs to fit well between the left two panels, and continue to not encroach on the center of the screen. / As mentioned before - once we have the arch on lock, the design language it speaks becomes the design language for the rest of the flight hud, and once we get the flight HUD on lock - that translates to a complete overhaul of the rest of HUD 2 across the game." | The places are built; the contextual panel shows the target alone. |

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id); rows built since (U42, U43, U46-U48, U50, U52, U64, U66-U69) are in `hud2_flight.md` and `hud2_skin.md`.

- **U35** An automatic HUD layout and contrast check over FLvibed's draw rectangles per screen across the display matrix (PASS / WARN / FAIL per screen; element boxes from the HUD bus, not screenshots), built in part as HUD 2's lint (`hud2_lint.h`, the bench's `flbench contrast`).
  The rules it can enforce (XAG 101 / 102, Xbox screen areas): every rectangle inside the inner 90 % (title-safe), only clip-tolerant art in the 90-95 % band; ultrawide edge elements anchored to a centred 16:9 frame, sizes in H; text measured as body height (descender to ascender), at least 0.0167 H on PC, 0.024 H at TV distance; contrast 4.5:1 (3:1 large text, 7:1 high-contrast mode) against the worst background over several frames, outline pixels counting only above 2:1;
  an off switch for every designed cue, no limit on the flash rate (row 96); a glyph about half its element's height, never smaller than its text; no overlap between boxes, a 0.01 H gap, nothing inside the ring but ring parts; text blocks at most 80 characters a line (open: the full matrix, contrast in game).
- **U49** The base screens' text: row names one fixed rung up by resolution (800 first), ship and job rows by other means, stated in rendered cap and stem (critique R1) (open: the build).
- **U51** K&M flight: one lit chip plus key, worded row on peek, threat rows with no target held (critique R4) (decided 6 Nov: `hud2_skin.md` "Decisions"; open: the build).
- **U55** A fall to native told in one lane line (critique R11; the one registry row per root is built: `modules\hud\docs\UI_HUD2_SKIN.md` 2.2) (open: the build).
- **U56** Dialog = the alert card; selection card = the target card (critique R7; R10 overruled: the centred box stays; R12's grammar table is `hud2_skin.md` 3) (open: the build).
- **U72** The HoloHUD's key chips in their buttons' real shapes, each layout faithful to its namesake (OW 5 Dec 18:49, 19:57): one
  table per pad family (Xbox Series, DualSense, Switch Pro, Steam Deck) and keyboard keycaps, `modules\hud\src\h2\h2_buttons.h`,
  from the buttons research of 5 Dec (the makers' own pictures, measured; local notes, not in the repository); part of HUD 2's flight
  HUD (`flbench core`) (open: the maintainer approves each button on its card; the bumpers drawn in plan view from the makers'
  design patents; the mouse buttons have no reference and keep today's chip).
- **U73** The HoloHUD on small screens (OW 6 Dec 01:09): each panel trimmed to its widest row (its words at their sizes, its
  live values' widest rooms, the spacing's insets; `h2_panels_kit.h` Trim), the card as wide as its own target's words, the list's
  names measured in the held voice too; words past a panel's widest go on under themselves, whole (`h2_kinds.h` WordLines); the clear centre, the ellipse through the screen's
  quarter lines, holds no outline: a panel meeting it retracts by its own steps, never hidden
  (`h2_elements.h` kCentreClear; its size open). Everything follows one unit, the text table's, in flight, docked and in menus alike
  (`h2_elements.h` FlightTextAt; OW:2117, 2172). The weapons box (OW 6 Dec 03:07 "Each weapon/launcher gets
  its own row"; `h2_panels_weapons.cpp` RowsOf): a row for each gun and launcher - its key's chip (the
  button's true shape, its name inside, as wide as its word: OW 6 Dec), its group's mark, its name, its rounds - as wide as its widest row, growing up.
  The D-pad sub-panel keeps the mines and counter-measures with their counts (OW 6 Dec 03:46 "they should
  stay"); one dropper of a kind is the pad's only, two or more of a kind each get a row in the box too (OW 6 Dec). A fixture: it
  never gives way nor shares a row, one row per gun (OW 2018, decided weap.box.rows), however many (`h2_panels_weapons.cpp` RowsOf); its
  width keeps the list's cap beside the arch (`h2_elements.h` Row::cap), a longer name on more lines, never smaller text nor fewer rows. A destroyed weapon keeps its row, red and crossed out (OW 11 Dec 00:36). A damaged weapon's health is a thin meter under its name, never a number (OW 1810; `h2_damage.h` DamageGauge); the box as wide as its rows, no spare room (OW 1820). The pad's supplies stand
  over the box, always (the pad and the box both fixtures).
  The guns' names, groups and munitions: by each mount's sub-object id (`h2_gamefill.h` MountRead).
- **U71** The prompt bar that teaches: fixed order, unavailable verbs dim, hold on a second line, verb at the object, B names its effect (open, the maintainer decides).
- **V1** Every retail 4:3 assumption with addresses (resolution table 0x4A982F, 4:3 device filter `FUN_004af120`, camera half-angle functions `FUN_0040fd60` / `FUN_0040f8c0` / `FUN_00556ce0` / `FUN_0041a140`, font selection by surface ... (open (background for the display matrix). Correction (22 Oct 2026 ...)

## Decisions
The maintainer's standing decisions on HUD 2, the classic HUD and the pad interface (the latest word wins).

- Classic HUD and HUD 2 are never mixed: classic is the game's own HUD (or what a third-party mod makes of it), untouched
  beyond what other modules need; HUD 2 is its own thing (13 Nov).
- HUD 2 replaces the classic HUD COMPLETELY: no game window or classic remnant shows under HUD 2, menus and multiplayer
  screens included (21 Nov).
- **Dark Mode**, off and on (OW 2402, 2431-2433): black, one thin line in the look's colour, the content at full light
  (the rule: `modules\hud\src\h2\h2_sight.cpp` Suit).
- Classic stays supported as a second-class option that works with every module; both keep base functionality at least
  equal to vanilla; HUD 2 "is allowed to go wild" (12 Nov).
- **The HUD design experiments (the arch, the holo flight HUD, the threat sphere) are the future of HUD 2**; the backend
  rebuild and the bench serve all future HUD work and third-party compatibility (25 Nov; the quote above).
- **HUD 2 stands alone:** not the game's HUD nor any modded install's; it draws in the game and reads it, nothing more,
  and adapts to any HUD situation; the game parts still borrowed in flight (brackets, off-screen arrows, lead marker,
  objective banner, comm window, chat box) become its own (27 Nov).
- **HUD 2 draws the same whatever mods and configurations are installed**, unless specified otherwise or where it makes
  sense not to; first use: HD Edition's transparency supersampling is switched off for HUD 2's own draws (27 Nov).
- **The arch's design language is the one HUD 2 speaks everywhere**, rolled out from the arch to the reticle replacement,
  then the whole flight HUD, then the rest of HUD 2 (18, 22 Nov; 28 Nov: "the arch itself has a design language that I want
  the rest of HUD 2 to speak"). The parallel tracks (the arch, the holo flight HUD, the threat sphere, mockups) must not
  drift apart: each builds on the arch's last approved build (today 19p) and these Decisions, a verdict on one track reaches
  every track it touches, and each track's pictures are checked beside the others' before they are shown (27 Nov).
- Clips and stills for the maintainer: full-screen or cropped to the parts that matter, never letterboxed (27-28 Nov).
- Flight HUD layout: row 107 (22 Nov): targets lower left, the contextual panel top right, objectives / status / timers top
  left, the side chat between the left panels, never the centre. It respects screen space (19 Nov).
- Readability first: the true value readable at a glance on every bar, flashes or not (18 Nov).
- Flash language: red flashing means "bad" (hits, losses, depletion), white / blue "new/good" (new, refill), in full at
  the arch (`hud2_reticle.md` row 112) (21-22 Nov). Designed rhythms keep "simple fractions or whole numbers" ("3.0Hz is
  acceptable too", 18 Nov); the 3-a-second cap was the AI's own accessibility pick, not the maintainer's, so "it blocks
  nothing" (21, 27 Nov); hits are exempt (below).
- Units never give way to other words (21 Nov).
- Every menu and the flight HUD fitted with no overlaps or off-screen runs at any size, on any game version (18 Nov).
- HUD design principles: minimise eye travel, brief flashes and subtle colour cues, the game's look, continuous motion, size
  by importance, legible everywhere incl. 1280x800 (a Steam Deck in the hands) and 4K; sizes Small / Normal / Large (Oct-Nov).
- HUD 2 adapts to its content and uses the room there is before shortening text; equal air on both axes, symmetrical prompts,
  elements smoothly take the place of ones not shown (4, 6 Nov).
- When a game window and the subtitles collide, move the window, not the subtitles (Oct 2026).
- Player-facing defaults follow industry standards; the maintainer's taste becomes an opt-in preset; an input never fires another action
  unexpectedly (30 Oct).
- Pad: controller-first UI, not glyph swaps; Xbox glyph names (RS / LS / View / Menu); pads read natively, Steam Input only on
  request; the pad HUD stays fully informative (18-25 Oct; 6 Nov).
- The living spec / tour page: up for a redesign (a public player tour, published on the maintainer's word); keeping it current is a
  reminder, not a per-package duty; standing permission to keep it correct (12 Nov; 30 Oct).
- HUD 2 stands alone in fonts and icons too, "while still looking great" (27 Nov). Fonts (4 Dec, superseding 27 Nov's
  "Ship Agency FB anyway"): no font file shipped; sourced in his order - a Freelancer install on the PC, the PC's own
  fonts, then HD Edition's GitHub copy, then font.download's - by `core\game\fontsource.h` (setting `hud_font_source`,
  default 3, the whole order, since 18 Dec; downloads pinned by SHA-256, none yet for font.download or the house typefaces). Icons: the game's
  own.
- Every alphabet (22 Dec 2026, "Before the release"): a letter is made by the worker once a text shows it, in its own typeface or in the
  first that holds the whole word - DINish for Cyrillic, Sofia Sans for Greek and accented Latin (`tools\bench\type_scheme.tsv`
  `letters`), then the install's Arial Unicode MS, then Windows' faces; what none holds is an empty box (`core\game\letters.h`). Not
  done: joined and right-to-left scripts (the original leaves them to Windows' own text drawing), layouts of the pad's keyboard.
- The flight HUD overhaul (27 Nov, after Fable's mockups): every borrowed part becomes HUD 2's own in the arch's
  language; calm shows little, a fight lights what matters. Per part:
  - **Targets list:** the held target's row in its attitude colour (enemy red, neutral white, friendly green). A ship or
    solar on the list that hits the player flashes red and eases back to its own colour, "a temporal spectrum"; the
    flash must not read "too calm": a white-hot snap, a sideways kick, the frame bursting out, a sweep along the row,
    scaled by the damage (see Hit flashes). It stands in the lower left, per the layout; its header follows its rows ("HOSTILES" only over hostiles).
    The held target always has its row, in a fight or not.
  - **Held target's shields and hull:** primary, holo bars over the ship in the arch's cell style but straight, "only our ship gets it arched"
    (build 1's plain cell rows looked "too basic"), "as wide as the ship" between a floor and a cap. Name and bars
    stay fixed, never hopping to dodge each other (27 Nov; its "streamlined centre" is superseded: The centre below). Alternate option: a thinner holo
    ring enclosing the whole ship with room inside, depleting downwards, capped at about a quarter of the screen's height
    (260 / 1080), staying while the target is held. A red fill for a held enemy beside the red hostile marker is fine.
  - **Objective banner:** HUD 2's own, kept as built: a new objective arrives as an upside-down arch at the top centre,
    struck white, held about 4 s, then into the top-left panel; it gives way to the comm lines; progress shows only what
    the game gives (no kill count). It follows the game's own banner, each time that shows (`h2_gamefin.h Objective`): one shown again - by the
    redisplay key, by the mission after three minutes - comes as OBJECTIVE, not NEW OBJECTIVE; GAME SAVED and a new level as their words alone. In
    a base's rooms the same line stands at the top centre, under the page's panels and who speaks, and goes with its time (OW 2556).
  - **Shield break** (28 Nov): the arch keeps all five bloomouts; a break stands out "MUCH more" than a hit (27 Nov) and
    speaks the hit's own language: the row fizzles away cell by cell like hit cells, "MUCH better than the abstract shapes
    flying off", which are gone; approved as 19l (all gone in 1 s, one shared fade); 19m "looks good" (the cells burst with
    the arch's own radial curve). Lightning leaves the break: horizontal lightning "supercharges" the shield meter when a
    battery is used instead; 19p (bigger, changing the whole meter) is approved as is, and no lightning shows at shields down.
    The outline that flies off keeps the arch's radial curve (no notch or X over the centre circle, though the meter itself
    curves round it) and runs on to the screen's bottom on both sides, with no straight line at either side. SHIELDS DOWN's
    rapid blink "is urgent enough" as it is. NO SHIELD (a ship with none fitted) kept. Shield failed (it will recharge): the
    meter still seen, "just emptied-looking", the rim blinks in the existing red "immediately upon failure", and the
    recharge's blue grows out of the red blinking (a transition, not a cut); the plate's words blink in colour too, never
    dark or see-through letters. Shield generator destroyed (the game can destroy it: `docs\game\ships_equipment.md`), and a
    ship with none fitted: the row burns out, then "the arch should be pulled back, removing the gap of where the shield row
    used to be".
    Destroyed gets "extra complications" on top: it flashes, glows, "temporally unstable between red and amber", with
    further cues that say "your shields are destroyed! Serious trouble!". As chosen from the mockups
    (`build\package\arch_break_chaos\r3`): failed as mocked; destroyed pulls the rim in onto the hull row, 3 s unstable
    red / amber, then red with amber glitches for as long as the generator is gone, the plate a solid "SHIELDS DESTROYED"
    block, and all three cues (sparking stumps, the row trying to return in amber, alarm waves climbing up the screen).
    The plate widens leftward to fit its words. Under skin_motion the flicker calms (photosensitivity).
  - **The centre of the screen** (28 Nov; supersedes the "streamlined" centre under the held target and holohud build 4d's
    fade): a FUNDAMENTAL redesign of what is shown there, everything in scope; 4d "was a misunderstanding" (it only faded
    the old elements). Multiple approaches, R&D by a Fable 5.2 agent: the needs list answered
    (`build\package\centre_rnd\NEEDS.md`); one layout on the locked PX4 look, Corners (OW 2135; `hud2_presets.md` 3).
  - **The threat sphere** (28-29 Nov): it must answer "Is an enemy firing? Is an enemy hitting me? Is an enemy getting closer
    to me? Getting away from me?"; S2 (`hud2_presets.md` 3.2), by default as the threat scope over the target list (OW 2535); its readers (closing / leaving, enemy gun
    reach) and "firing at us" (Threat::firingAt) are on main.
  - **Hit flashes:** any kind of hit (the list, the arch, the target's bars, the threat sphere, the shield break it causes)
    is its own flash, exempt from the frequency limit: "ANY kind of hit is exempt from frequency limitations, because the
    information it conveys is similarly not limited." Every hit flash, on every part, is "proportional to the percentage of
    damage each hit caused our ship" (27 Nov); a big shield hit reaches the full flash as a big hull hit does.

## Performance, screen space and how rounds run (2-3 Dec; OW = the maintainer's words)
- **Negligible** = all of HUD 2 (PX4 included) about 0.5 ms a frame in game on the maintainer's PC, in a quiet window; vertex counts only a bench proxy (OW:1194). **Budgets fail**: per-part bench budgets fail a change, in-game timings stay report-only (OW:1166).
- **Hardware accelerated, portable, standalone** ("FLvibed needs to stay portable, HUD 2 must stand alone", OW:1170; today's drawing the fallback), for "ALL of HUD 2's HUD and UI elements" (OW:1186). A lighter drawing is judged against the mock-up's own render: accepted when at least as close as today's, then tested in game (OW:1167).
- **Limits ratchet down** to the mock-ups' footprint; agents may lower one, raising needs the maintainer's card (OW:1193).
- **Screen space is sacred** (OW:1172, 1988): little by default, more only when it must, briefly. **Fixed panels** (arch, target, list, weapons, supplies, Neural Net) never move or give way; at most they expand and retract (OW:1986), never by combat state (OW:2000). **Notification cards** (loot, danger, objective, comm) come and go and never push a panel (OW:1990). In the code a panel is a fixture (`h2_elements.h` `ElementDef::fixture`); cards, notices, hints and world marks give way, a warning at last stands over what is there. Symmetry never by wasted space (OW:2027). Pictures name their HUD size (OW:1987). No cue rests on an outline alone (Dark Mode to come, OW:1995).
- **Rounds:** a round reaches main only after its critic passes (OW:1196); pictures mark whatever the game cannot yet draw or know (OW:1198); each answered card is written into these pages, superseded rows go to git (OW:1195).
- **Rooms of the flight HUD (19 Dec):** one base, 1920x1080, scaled by the screen's height (OW:2080); a HUD size looks the same on every screen (OW:2117). Words are whole: past their room they go on under themselves, their panel grows; "..." only where a column is full (OW:2226). The left column: the Neural Net, the side chat growing down from it (3 lines always, the oldest go first), the typing box, the list (OW:2271). The list's limit counts ships, escorts too, not the filter icons: 8, at Large 7 (OW:2296); a name's second line takes room in that height. The top edge has the width the corner panels leave. A notice grows down, clear of the clear centre. A ship's rounds run along its row, its hits burst outside the panel, and a hit's flash lights the row's outline only (OW:2273, 2294). A turret's arc stands on its weapon's row, dim and struck through where it cannot reach (OW:2272).

## The maintainer's own test of the beta (21-22 Dec 2026)
Decided and on main:
- A drawer (the subtitles', the typing box, any other) is part of its panel: it starts at the panel's outline, behind its ornaments, with one outline and one glow, animated as one (OW 2606-2611). The typing box has a drawer's light look, not a panel's (OW 2666).
- The side chat scrolls as a modern chat, the oldest line out first, brighter and a fifth wider (OW 2632, 2645, 2666); what players and the server write stands in it.
- Dialogue uses its panel's room (OW 2641); a skipped scene takes its subtitle at once (OW 2628); every scene has its lines in the lower bar with no plate, a docking and a jump too (`core\ui\subsbox.h` InScene); the portrait keeps its background (OW 2664).
- The first start's card, the mission offer and the tutorial boxes are HUD 2's own, near square (OW 2618, 2625, 2629). Scroll bars can be held, value bars read as bars to drag (OW 2620, 2621); menu words are crisp at 4K (OW 2619).
- The navigation line shows, on by default, with a row of its own in the options, and leads to the mission's objective too (OW 2623, 2638). The target list opens under the pointer in calm flight with nothing listed (OW 2637). The scope fills its room (OW 2643). The Neural Net's meter names whose hull it is and shows only while it matters (OW 2644). The bottom prompts stand still (OW 2635).
- A push of the camera acts in the camera's own frame first, then settles back to the ship (OW 2636).
- The map: `map.md`. A paused game pauses the dialogue too (OW 2639).

- Every change of page, menu or map fades as one, with the game's own transition sound once (OW 2622, 2626, 2630).
- No frame of the game's own HUD, its "LOADING" or its pointer at a flight's start, after a cutscene or in a room; Juni can be talked to at the first bar (OW 2624, 2627, 2631).
- The held target's name (distance at its right), shield, hull and who-speaks mark stand above it and never fade under the crosshair; the meters glow a little more (OW 2634, 2642, 2646).
- The target list's foot shows only the allies who fight those hostile to us, with more than a hull meter (OW 2665); in calm flight the list wakes when anything targetable enters or leaves our weapons' range, with no switch (OW 2667, 2669-2671).
- The weapon groups' editor and the pad's on-screen keyboard in the new design.

- The crosshair's and lead marks' glow a little weaker (OW 2633; 0.5 to 0.35 of a line's).
