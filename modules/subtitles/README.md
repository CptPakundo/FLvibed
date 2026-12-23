# FLvibed subtitles module
Part of FLvibed: read `..\..\CONTRIBUTING.md` first (repository layout, build, deploy, testing rules, git, privacy).

**Goal (user):** subtitles for Freelancer (2003) / Freelancer: HD Edition 0.8 spoken dialogue, with the
speaker's name, timed to the audio, following subtitle standards (size and background options, speaker row,
contextual speaker colour, sensible defaults). Order: story cutscenes + mission comms → base/bar conversations
→ news and other dialogue → ambient radio chatter (built from short fragments; goes to the game's chat window).
Also **movie handling**: startup movies fit the screen (aspect kept, encoded black bars zoomed out of view) and
the intros (HD, original, full Bonus DVD intro) are subtitled. Any resolution, aspect ratio, DPI; Borderless
Windowed is the main mode.

Start with **`..\..\docs\design\subtitles.md`** (the standards, look, placement, decisions) and `docs\DISPLAY_PLAN.md` (the code, its hooks, testing). The subtitle
text is authored and reviewed in `..\..\subtitles\review\` (`..\..\subtitles\review\README.md`), which publishes the data here. It stays out of this folder: no part of the
DLL, and its 15 GB of git-ignored workspace, venvs and the review tool's start are tied to that path.

## Layout
| Path | What |
|---|---|
| `src\host\main.cpp` | The host part (in FLvibed.dll), a client of `..\..\core\host\router.h` (frame, comm 0x4CE000, cursor pass 0x41F150, room characters, D3D8 device, bar layout 0x4D88F0). Its own hooks: FindVoice 0x430AB0 + Voice vt[5] GetSound, PlayArchetype 0x428680, Present, the HUD's indicator parts 0x559900 (off-screen arrows) and the maneuver bar's position constants (moved / scaled); `src\host\shm.cpp` debug channel `Local\FLSubtitlesShm` |
| `tools\speaker_colors.py` | Fits the side and story colours of `data\speaker_colors.tsv` |
| `src\impl\` | Logic: `impl.cpp` (entry points, comm/sound events → lines, debug commands), `data.*` (subtitles.tsv), `display.*` (settings - the registry `kDefs` over `..\..\core\settings.h`, layout, placement, paging; the drawing itself is the shared `..\..\core\game\render.*`: GDI glyph atlas, D3D and software drawing), `chat.*` (chat window lines), `names.*` (factions, attitudes via server.dll), `speakers.*` (character name colours from `data\speaker_colors.tsv`, checked against the dialogue), `feed.*` (shown-lines feed for tests), `scenes.*` (a skipped scene takes its line), `chat_size.h`, `stack_fit.h`, `movie_words.h` (pure rules), `movie.*` (the movie lines over core's window, `..\..\core\game\moviescreen.*`; the fit and the skip are `..\..\modules\movies\`), `mixcues.*` + `mix_cues.h` (the scene mixes' lines: `data\mixes.tsv` on the mix's clock, started by the mix's sound, ended by its last line / the scene's end (`room::InScene`) / the base), `bars.*` (`cutscene_bars` 0: the game's cinematic aspect kept to the screen's, no letterbox bars; the owner's value back when on), `edition.*` (the copy's edition by the HD Edition installer's MD5 of `EXE\OfferBribeResources.dll`: a dubbed copy shows no spoken-line text unless `english_over_dubbed`) |
| `src\api.h` | Host/logic interface (HostApi, ImplApi: e.g. GetSettingsBus - the options page reads this module's registry through `..\..\core\settings_bus.h` -, GetHudBus for HUD 2, OnHudPart, OnManeuverLayout) |
| `data\subtitles.tsv`, `data\movies.tsv`, `data\word_times.tsv` | Shipped text (id, voice, kind, source, sec, speaker, text; movie lines on the movie clock) and each line's word starts (forced alignment; a row counts only while its text hash matches the line, `data.cpp` `LoadWordTimes`). **Published from `..\..\subtitles\review\FLSubtitles\data\` by `..\..\subtitles\review\tools\publish.ps1` (the pre-commit hook); never edit here** |
| `data\movie_frames.tsv` | Picture area of each movie (ffmpeg cropdetect), read by `..\..\modules\movies\` |
| `data\speaker_colors.tsv` | Name colour and stance of every story speaker (tier, family, stance, why), owned here; side / story colours fitted by `tools\speaker_colors.py`; `..\..\docs\design\subtitles.md` "Speaker colours" |
| `docs\SUBTITLE_PRACTICES.md` | Research: subtitle practice in accessible games - guidelines, options, defaults, letterboxed scenes (the letterbox decision of 21 Oct 2026) |
| `..\..\tools\test\harness\flsub.ps1` | Harness: `Send-FLS`, `Watch-FLGame`, `Wait-FLSShown` (+ `Get-FLSLast` for `-After`), `Close-FLModal` (native clicks), `Set-FLSIntro`, `Save-FLShot`, `Get-FLSLog` |
| `docs\DISPLAY_PLAN.md` | The display's reference: what goes where, sources, performance, testing |
In the game: `EXE\FLSubtitles\` (data files, copied by deploy), `EXE\FLSubtitles.ini` (settings: `config save`),
`EXE\FLSubtitles.log`. Game facts: `docs\game\README.md` ("Voices and dialogue audio", "Base rooms",
"Movies", "Saves").

## Notes
- Debug commands (`Send-FLS`; the channel answers only in a game started with `FLVIBED_TEST=1`, which `tools\test\deploy.ps1` sets - `tools\test\harness\README.md` "The test switch"): `state`, `config`, `settings` (every setting with its value and help), `set <key> <v>`, `trace 0|1`, `test`, `say <id> [voice] [hostile] [story|directed|chatter] [as <speaker>]` (another speaker name: the fit tests; " . " = " · "; a class word: the line's S10 class, else comms' directed; a line not shown names why), `edition [<md5>|-]` (the copy's edition; TEST: taken as that md5's), `bars` (the cutscene bars' state: the cinematic aspect, the bar now),
  `nn <id>` (queue a Neural Net line through the game), `soundstart <id>` (the line as if the game had just started its sound:
  the path of the Neural Net's lines from there on, for worlds with no sound; `tools\bench\engine\nn_lines.world`; replies
  `started <id> (<where it went>)` or `dropped (<why>)`), `chat`, `clear`, `reloaddata` (data + mbases.ini), `jointest` (PASS / FAIL: `JoinPieces` against `merge.render_sentence`'s rule), `controls`, `shown
  [after]`, `layout` (the last frame's geometry: screen, font and row metrics, context, the game's letterbox bar,
  every block's top / height / width, the top panel, the objective banner, the arrows moved and their keep-outs - the
  display tests read it), `comm <from> <voice> <line> [head] [body] [caption]` (a comm to the player through the game's
  SendComm with any costume; only parts the game has loaded - others crash it), `perf` (the module's CPU time per frame), `pages` (every shown line's pages, word-timed or estimated, `>` = on screen), `arrowtrace start|dump`, `colors [name]` (the speaker palette), plus the shared `click`, `hotspots`, `goto`,
  `talkers`, `talk` (`..\..\core\game\room.cpp`).
- **Letterboxed scenes** (room scenes, space cutscenes; user decision 21 Oct 2026, research `docs\SUBTITLE_PRACTICES.md`):
  the bar height is the game's own letterbox math read live (`exe::LetterboxAmount`, `exe::CinematicAspect`; no bars =
  plain placement, so a mod removing them needs nothing). Settings `[Subtitles]`: `letterbox_mode` **0 (default) = one
  speaker at a time, inline name, inside the lower bar, no backing**; 1 = resting on the bar's top edge in the picture
  with the name row and backing (Star Wars Outlaws); `cinematic_single_speaker` (1). In flight the two-speaker stack
  stays. Readability wins over the bar (user, 21 Oct 2026, the M01a Donau cutscene): a line pushed out before its
  reading minimum (0.3 s / word, at least 1.25 s; every timing on 250 ms steps) stays, stacked over the picture above the
  bar, until it has had it, and so does a comm whose voice still plays (the game plays some at once); every line
  starts with its audio (holding lines back was rejected). Verified at 4K, 1600x1200 and 2560x1080 by the sweep's `display-subtitles` section (`docs\game\engine.md`).
- **Flight: the top panel** (`space_position 2`, default; `..\..\docs\design\subtitles.md` "Placement"; under HUD 2 it is a drawer of the maneuver bar): the subtitles
  host moves the HUD's maneuver bar to the top left (HostApi v4 `ShiftManeuverBar`, HudShift's constants, at the next
  game load; not with HUD 2: display.cpp PlaceManeuverBar, decided in a base or a menu; the comm portrait and its name lines below it: v5 `ShiftCommWindow`, from the next comm) and the dialogue gets one sliding HUD panel at the top centre; the objective banner moves below it.
  While the game's comm window is open the logic places it live in a slot inside the panel (`comm_portrait`;
  `exe::HudCommInstance`, display.cpp `PlaceCommWindow`). Generic speakers are named "pilot / object · faction". Narrow
  screens (4:3, 5:4): `space_narrow` 5 (default), the name tab at the top with the rows in a body below the top HUD row.
  `background_style 1` (the HUD look) applies in flight only.
- **HUD 2**: its flight HUD's room on the HUD bus (`..\..\core\hud_bus.h`) is kept; with it the lines are drawn in its look,
  one look a line (`..\..\core\ui\subsbox.h`); debug `hud2sim on|off`.
- **Off-screen arrows clear of the HUD** (`hud_arrows 1`): the host's detour on `exe::HudDrawPart` (ImplApi v5
  `OnHudPart`) lets the logic push the target indicators' arrows inward, clear of the HUD panels and the subtitles
  (`..\..\docs\design\subtitles.md` "Placement"); debug `arrowtrace start|dump` records the current-target arrow per frame.
- The logic is loaded at the first startup movie (movie subtitles); `state` reports `frames` (the main menu has
  started) — `..\..\tools\test\deploy.ps1` waits for it.
- Hot-reload rule (dev): host and logic match exactly (`docs\design\modules.md` "Reload"): a new host function is a
  new `HostApi` field, called with no version check, and bumps `kLogicApiVersion` (`..\..\core\loader.h`).
