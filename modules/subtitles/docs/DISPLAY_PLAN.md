# In-game subtitle display: the module's reference

The module's reference: what goes where and the hooks it reads, performance, testing. The design (standards, layout,
timing, speaker colours, look, placement, movies) and the maintainer's decisions: `docs\design\subtitles.md`; the subtitle text's authoring: `subtitles\review\`; practices: `SUBTITLE_PRACTICES.md`; every
setting: `docs\data\SETTINGS.md` `[Subtitles]`. Movies' fit and playback: `modules\movies\`. Code comments that cite sections
of this page's earlier, dated form refer to the development history.

## 1. What goes where
- **Dialogue** (primary, centre stage): scripted story lines (the data's `story` / `unique` kinds, the missions' DX_ ids),
  comms the game opens its portrait for (to the player, from someone else, with a costume: dock replies, a wingman to
  Trent), bar and base speech, the Neural Net. Story lines hold their place until their audio ends.
- **Side chat** (secondary): everything else on the comm path: joined gcs_ chatter between others, broadcasts (to = 0), a
  story character's own chatter voice, costume-less comms. The split is the game's own decision for that comm
  (`impl.cpp` OnComm, no name lists; `docs\game\ui.md` "The comm window live"). The maintainer's reason (26 Oct 2026, M01):
  chatter replaced King's line 0.9 s after it showed; chatter must never replace or cover a story line.
- **Nothing lost**: every side-chat line goes into the game's chat log (`chat.cpp`, through ChatFlush 0x46A150, the name
  and colour as the subtitles'); under HUD 2 (its chat window hidden) HUD 2's side chat draws it, with the players' and the server's lines (`modules\hud\src\h2_chatfeed.*`). `chatter 1` takes only
  free room in the dialogue stack, never replaces a dialogue line, and pushes out only chatter.
- `chat_all_dialogue` (default off) copies the dialogue into the chat log too. The copy is made before a category's own
  switch (issue 83): with `comms 0` (or `story`, `bar`, `neural_net` 0) and the copy on, those lines stand in the chat only;
  a line also shown as a subtitle is copied once.
- Which line is which: `data/subtitles.tsv` kind column (story / unique / chunk / nn); chatter sentences are assembled at
  run time from pieces (the joining rule in `data/chatter_grammar.tsv`).

## 2. Sources (the hooks; addresses in `core\flexe.h`)
| Source | Hook |
|---|---|
| Mission comms, ATC, chatter | the comm receipt 0x4CE000 (whole message, sender, receiver) |
| Story cutscenes, room and bar scenes | PlayArchetype 0x428680 (caller 0x4575A5; the voice from the scene lookup 0x457216) |
| Chatter pieces' timing | PlayArchetype callers 0x4CB18D / 0x4CC020 |
| Neural Net | PlayArchetype caller 0x42862E (the queue player 0x489A80 starts lines through 0x4285F0) |
| Intro and story movies | Movie.dll's imports (`core\host\moviehooks.*`), lines from `data/movies.tsv` on the movie's own clock |

## 3. Performance
Measured 21 Oct 2026 (debug `perf`, the module's CPU time per frame per entry point, off / idle / panel): no measurable
frame-rate difference (4K 189-191 fps in every condition).

## 4. Testing
- Debug channel: `say`, `chat <name>|<text>`, `nn <line id>` (the game's own Neural Net queue; a first request may drop
  while its sound loads), `state`, `shown`, `layout`, `pages`, `colors`, `perf`.
- Native actions without a cursor (`core\game\room.cpp`): `talkers` / `talk`, `click <Control>`, `hotspots`, `goto
  <label>`; harness waits on the game (`Watch-FLGame`, `Wait-FLSShown`, `Close-FLModal`); `Set-FLSIntro` picks the test
  install's startup movies. How to run tests: `tools\test\README.md`.
- Fixture: Save7798 (M01 from the Donau's fall into the first dogfight) for priority and stacking; unit tests
  `stack_fit_test`, `chat_size_test`.
- Known open: two comms whose voices both still play may cross the stack's limit (the voice-hold rule wins), seen with
  FLUF's Debug Window at 1920x1080.
