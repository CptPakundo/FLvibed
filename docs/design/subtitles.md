# Subtitles: the design

Subtitles for Freelancer's spoken dialogue with the speaker's name, timed to the audio, following subtitle standards (size and background options, a speaker row, contextual speaker colour, sensible defaults): story cutscenes and mission comms, base and bar conversations, news, and the ambient radio chatter (built from short fragments, shown in the game's chat window). Any resolution, aspect ratio and DPI; Borderless Windowed is the main mode. It is the subtitles module (`modules\subtitles\`; its entry: `modules\subtitles\README.md`).

## Where the design lives
- The display: "The display" below; the module's reference (what goes where, the hooks, performance, testing): `modules\subtitles\docs\DISPLAY_PLAN.md`; the practice of accessible games: `modules\subtitles\docs\SUBTITLE_PRACTICES.md`.
- The subtitle text is authored and reviewed in `subtitles\review\` (`subtitles\review\docs\REVIEW_PROCESS.md`, `SUBTITLE_WORKFLOW.md`), which publishes the data into `modules\subtitles\data\`.
- Movies (fit, skip, the intros' lines): "Movies" below. Game facts: `docs\game\audio.md`, `docs\game\engine.md` (display modes).

## The display

### Standards followed
XAG 101 / 104, the Game Accessibility Guidelines, the BBC guidelines, and Ubisoft's recent games as the maintainer's
reference: sizes scalable well past the menu text; an adjustable backing; the speaker on its own row with a colour as a
second cue, never alone; at most 2 lines of about 40 characters, broken at sensible points; 160-180 wpm, about 0.3 s per
word minimum; categories toggled separately; a preview in game context.

### Layout and timing
- **Size** as a share of the render height: Small 3.0 %, **Medium 3.6 % (default)**, Large 4.4 %, Extra large 5.4 %,
  Huge 7.2 % (font em; Medium ~39 px at 1080p).
- **Lines**: the speaker's name on its own row (or inline `Name:`, or off); at most 2 text lines, the top one shorter,
  never broken after an article or preposition or between two capitalised words; whole sentences per page while two rows
  fit; longer lines become consecutive pages timed by character share. Inside a letterbox bar every page starts with
  `Name:`.
- In a panel up to three filled rows: `linebreak.h` `FillPages`. A skipped scene: `scenes.h`.
- **Timing**: shown when the clip starts, for the clip's length plus `linger` 1.0 s, at least the reading minimum
  (0.3 s per word, at least 1.25 s); every timing rounded up to 250 ms steps (the maintainer, 22 Oct 2026).
- **Typefaces** (`font 0`, the game's own): `DATA\FONTS\fonts.ini` [FontFiles] loaded privately (`AddFontResourceExW`
  FR_PRIVATE): names in Agency FB Bold at 1.2x, text in Arial Unicode MS.
- **Fit**: names take the one fit rule (`core\game\textfit.h` via `uidraw::FitText`), floor 0.024 H.

### Speaker colours (`src\impl\speakers.cpp`, `display.cpp` `SpeakerColor`)
The maintainer, 21 Oct 2026: "each character keeps one consistent colour everywhere, and characters who appear together get
clearly different colours". Trent is always the player's amber (FFD27A). Three tiers: important characters a colour
unique to them, lesser ones (by importance, then word count) may share, generic NPCs close to their relation's colour. A
stance column per speaker (`friendly` / `neutral` / `hostile`) where the game's reputation does not say it (the Order in
M01). Fitted by `modules\subtitles\tools\speaker_colors.py` (OKLCH anchors, moved as little as possible; `--check` only checks).
At every data load the table is checked against the data's who-speaks-near-whom graph (characters together closer than
0.10 are flagged). Debug `colors [name]`; `layout` reports each block's `name=RRGGBB`. A shift toward red for hostile intent
was tried and rejected (it fails on a cool cast).

### Look and motion
The maintainer's aim (19 Oct 2026): "dynamic, legible, visually appealing and in keeping with the game's tone".
Studied from The Last of Us Part II, Star Wars Outlaws, Cyberpunk 2077 and Spider-Man 2.
- **Backing**: one panel per speaker; `background_style 1` (default) is the game's own space-HUD panel (violet-navy base
  13, 11, 26, scanline, chamfered frame; measured in `docs\game\hud.md`); `background_opacity` 60 % keeps white text at
  >= 5.1:1 over any scene. Text white (option yellow), drop shadow on.
- **Motion** (`motion 1`; 0 = instant): fade in 0.125 s (the maintainer, 22 Oct 2026), fade out 0.5 s in its slot, then the stack
  glides (exponential ease, tau 0.07 s); one speaker by default (S10), in Expanded at most two, a third retires the oldest. A fading line counts no more
  toward the stack's height, and when the stack would pass its limit the fading lines go at once; a comm whose voice is
  still heard holds its place (also against the same speaker's next line).
- **Stack fit** (`src\impl\stack_fit.h`, `tests\unit\stack_fit_test.cpp`; the maintainer, 2 Nov 2026: "shrink the older lines, never
  the newest"): the newest block is drawn at scale 1; the older ones shrink to one common scale clamped to [`stack_fit`,
  1] (default 0.7) so the stack stays about the tallest block's height; each block eases on its own (tau 0.5 s) about its
  own anchor (`render::ZoomBegin` / `ZoomEnd`). `layout` reports `fit=` per block.
- **Neural Net severity** (`neural_net_severity 1`): the column's colour by the line id's severity
  (`display::NnSeverity`; ids are language-neutral): info green, warning amber, failure red; a pulse at 2 Hz.

### Placement
- **Flight, the top panel** (`space_position 2`, default; the maintainer, 21 Oct 2026: "space subtitles to the very top ... no
  HUD element when there are no subtitles"): one HUD panel at the top centre holds the dialogue (Expanded: a divider between
  speakers) and the comm portrait; it slides down from the top edge while fading in (0.25 s) and back up after the last
  line; width and height glide as speakers come and go. The game's objective banner moves below it while it is out. The
  classic HUD's maneuver bar moves to the top left to make room (the host's HudShift, mirroring the NeuroNet box). Neural
  Net lines keep their column at the top right, under the NeuroNet box.
- `space_position 1`: hanging below the maneuver bar (0.162 H), below the objective banner while it shows; `0`: lower
  centre above the bottom HUD, the free band from the HUD controls' projected rectangles.
- `3` (CHAT, OW 2053): among the side chat's lines and in its log (`talk.h` Box::inChat); a long line turns pages there.
- **Speaker names** (the maintainer, 21 Oct 2026: "the name of the NPC ... not just their faction"): a generic speaker is named
  as the game names the ship or base (`space::SpeakerName`), the faction beside it.
- **Cutscenes and bases**: bottom, 2.5 % up, inside the lower letterbox bar; on a docked or Neural Net page of HUD 2, the bar's and the rooms' too, in the flight's own drawer at the top (`talk.h` `Box::page`): of the rooms' tabs where those stand in the middle of the top edge, else of that edge, between the page's title and its tabs, over the page's panels; a Neural Net line there waits until the speaker is done (`talk.h` `Next`). **Movies**: always at the bottom, 2.5 % up (`bottom_movie`).
- **Off-screen arrows clear of the HUD** (`hud_arrows 1`; the maintainer: "dynamically confined between the static HUD
  elements (and subtitles too)"): every arrow of the target indicators is kept out of the HUD's and the subtitles'
  rectangles.
- **The comm window** with no panel holding it (`enabled 0`, the module off, `comms 0`, `comm_portrait 0`):
  `core\game\commwin.*` holds the mover (`Put` each frame, `Let`, `HeldBy`), and under HUD 2 `modules\hud\src\hud2_comm.*`
  keeps it below the nav whenever the panel does not hold it (with HUD 2's own talk up the window is hidden, `h2_head.*` beside it draws the head).

#### Under HUD 2 (`core\hud_bus.h`; `modules\hud\docs\UI_HUD2.md` section 3.1)
When the bus's layout advanced within the last 2 frames and says `active` (else every placement as without HUD 2):
- `space_position 2`: who speaks, the portrait and the words are a drawer of the maneuver bar, else of the top edge (OW 2606;
  `drawerDown`), one outline and one glow with its panel (OW 2607-2611). `1`: the same band without the panel. `0`: between HUD 2's ship panel and loadout.
- The words fill the panel's rows and a page turns when its first word is said (OW 2641); a skipped scene takes its line in the next
  frame (OW 2628); a paused game pauses the voice and its words (`neuronet.md` "Pause").
- The Neural Net column under HUD 2's target card, in its width; with no card, top right (while HUD 2's Neural
  Net panel stands, in it: `core\ui\talk.h`).
- The side chat as HUD 2's comm feed (`DrawHud2Feed`): `chat_size` 0 Normal (default; line em 0.027 H, name 0.0238 H)
  or 1 Large (0.034 / 0.030 H) (`src\impl\chat_size.h`); the feed narrows for HUD 2's alert cards. With HUD 2's chat
  window hidden the game's chat rows wrap inside `chatFree`.
- HUD 2's scrolling side chat (the newest at the foot, all fading together after the quiet; OW 2645) and its typing drawer: `h2_chat.h`, `talk.h`; what players and the server write in it: `h2_chatfeed.h`.
- Published back every flight frame (`HudSubtitles`): the dialogue panel as drawn (with its slide), the chat feed's cards
  (HUD 2 reserves both).
- The arrows' keep-outs are HUD 2's parts plus the subtitles.
- Debug `hud2sim on|off` publishes a mock layout for tests; `layout` reports `hud2`, `hud2-subs`, `hud2-place`.

#### Beside FLUF
The HUD bus (`ReadFluf`) names FLUF's open ImGui windows; the panel moves below a window that covers its place
(`docs\compatibility\README.md` FLUF). FLUF leaves the chat path 0x46A150 alone.

### Movies (the lines; the fit and playback: `modules\movies\`)
- Drawn by the software renderer into a child window above the video renderer's (`core\game\moviescreen.*`; lines in
  `src\impl\movie.cpp`).
- **The movie's own clock** (17 Nov 2026): `moviescreen::Clock` reads the graph's IMediaSeeking::GetCurrentPosition each
  tick, so a slow decoder start or a stall shifts no line. Movie.dll's `UpdateMovie` sleeps 300 ms per pass
  (0x10001730), so the lines run on their own timer between passes.
- **Word-timed pages**: the intro lines are force-aligned by the review's aligner inside each line's window of the audio.
- **The box only where the picture needs it** (the maintainer, 25 Oct 2026): a line wholly on the letterbox bars has none;
  inside the picture a 64 x 36 luminance grid of the current frame (`IBasicVideo::GetCurrentImage`, read off the game
  thread) decides.

**The movies module.** Start-up movies fit the screen (aspect kept, encoded black bars zoomed out of view), the native skip works, and the intros (HD, original, the full Bonus DVD intro) are subtitled. Which intro plays is the install's (HD Edition's installer): the `movie_intro` override was removed in 0.4.6 (issue 80). It is the movies module (`modules\movies\`; its entry: `modules\movies\README.md`); the lines and their word times are the subtitles module's.

- Core carries what movies and subtitles both need, so each works alone: Movie.dll's imports, the graph and the skip (`core\host\moviehooks.*`), which movie plays and the fitted rectangle (`core\game\moviescreen.*`).
- Alone, the module paints the margins and no lines; subtitles alone show the lines over the picture as Movie.dll draws it, about three times a second (the movie loop's wait slices are the module's).
- Row `movie_fit` (section `[Subtitles]`); whether the startup movies play: the choice `startup_movies`; `movie_frames.tsv` in `modules\subtitles\data\`.
- Facts: `docs\game\engine.md` "Movies (Movie.dll".

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **S4** Letterbox bar maths (1.85 aspect, round-half-up, slide 3.0/s, shared camera slot) lets the panel track the bar during the slide (mostly done: 906c8ef "letterbox read from the game's own math" ...)
- **S5** Foreign voice banks (Crossfire's robot banks, other mods): a mod-supplied text table keyed by msg id; unknown ids show nothing (fail closed, already the behaviour). Crossfire's licence forbids shipping its transcripts (awaiting decision (new scope))
- **S10** Overlapping comm speakers (decided 30 Oct 2026; built). `space_single_speaker` 1 (Focused, default) / 0 (Expanded: two stacked). One rule, `core\ui\talk.h` `Takes` (its comment lists rules 1-7, built and not built: 5, 7), for HUD 2's top slot and the subtitles' panel, in flight and, with `cinematic_single_speaker`, in letterboxed scenes (new there: a lesser class gives way). Departs from (4): the displaced line goes to the log only while its voice plays or before it was readable. Why, with sources: `research\evidence\subtitles_overlap\` (local).
- **S11** Subtitle language packs, Russian first (its GPL text is in the archive): a "Subtitle language" row (default the detected game language, else English); Cyrillic in each font option or a stand-in face; the speaker-name rule ... (later (17 Nov 2026: a feature, public; parked, the maintainer's card when features ...)

## Decisions
The maintainer's standing decisions on subtitles (the latest word wins).

- English subtitles over dubbed voices: off, with a setting; an unknown copy shows subtitles (18 Nov). Built:
  `english_over_dubbed` 0; the edition by the HD Edition installer's own MD5 of `EXE\OfferBribeResources.dll`
  (`src\impl\edition.h`); German, French and Russian copies count as dubbed (the installer's words, ui.iss:483), every other
  or unknown copy shows; the HD Edition's English intro (`fl_intro`) shows on every copy. Not tried on a real dubbed copy.
- Late subtitle words are fixed automatically (18 Nov).
- One actor's takes of a repeated line read the same (the majority read wins); proper nouns follow the game files when an actor says them differently ("Prison station Fuchu" becomes "Fuchu Prison"); guesses are flagged in the review tool, never applied silently (16 Oct).
- Overlapping comm speakers: no stacking by default, one speaker at a time, priority to the more important or the later one; industry standards over the maintainer's own taste; an "Expanded" preset keeps the stacking (30 Oct; S10).
- The intro is the install's choice; FLvibed only fits, skips and subtitles it (0.4.6, issue 80).
- Cutscene bars on 1.1 "like HD Edition", and an option "to completely remove the letterboxing altogether" (18 Nov). The
  option: `cutscene_bars` 0 sets the game's cinematic aspect to the screen's (`src\impl\bars.h`;
  FLUF's and ChaosMod's widescreen write the same value); on again, K goes back to its owner (the view fit refits it,
  `router::CinemaRefit`, else the game's or JFLP's value); from the next scene.
