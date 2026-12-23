# HUD 2's skin: the design (the game's menus, rooms, windows and dialogs)

With `hud_style` 2 HUD 2 is a complete skin of the game: every 2D screen, window, dialog, overlay and transition takes HUD 2's look over the game's own logic; the 3D scene and the rooms are no skin matter. With the classic HUD (`hud_style` 0) the game is exactly the game's own. This page is what each screen becomes and why; part of HUD 2's design (`hud2.md`); the flight HUD `hud2_flight.md`. The engine (how a window is skinned, the gate, the seam audit, fail-closed rules, cost, closing the NeuroNet windows, the model slot, settings, checks: sections 2, 6.8, 8-10) is `modules\hud\docs\UI_HUD2_SKIN.md`, same section numbers. The docked and NeuroNet windows as HUD 2 pages: `base_rooms.md`, `neuronet.md`; the map: `map.md`; the page framework: `modules.md` "The page framework". Game facts: `docs\game\windows.md`, `docs\game\README.md` ("Extended HUD 2: window art and events", "Extended HUD 2 readers").

Why (the research of 5 Nov 2026, sources in `research\evidence\hud2_skin\`, local): legibility and density outweigh seams (over EVE's Photon thread players named density, transparency and readability far more often than mixed styling; Apple's Liquid Glass is the public failure of new glass under old controls), so plates near opaque and measured; no Freelancer mod restyled a native screen in place (art swaps, coordinate patches, plugin controls, overlays; FLUF's map replaces the window), ElvUI is the nearest model and itself a hybrid; reversibility decides a skin (remember every write, restore on off, restore only your own value); a pad route to every target and B the safe answer, no hold to confirm a destructive action (XAG 115). The overhaul critique's balance: Freelancer decides what the player recognises and does, AAA how text, menus and input behave, FLvibed's own grammar how it looks.

## 1. The rule
- **The skin, not the screens.** The game's windows, rows, buttons, texts and flows stay; HUD 2 removes their art and draws
  its glass, words and focus round them, calling the native controls' own actions. Nothing native is re-implemented, so
  every harness path and plugin keeps working. No Freelancer mod restyled a native screen in place; the closest model is
  ElvUI's hybrid (research). Where a screen is a HUD 2 page (section 4: by now nearly all), HUD 2 draws all of it and the game's
  window stays alive out of sight, or never opens; the plates of sections 5 and 6.9 are for what is left and the fall-back.
- **Complete** (the maintainer, 5 Nov 2026: "a complete skin replace for the game when enabled"; 21 Nov: "HUD 2 is supposed to
  completely replace classic HUD"): nothing native may flash at any load, room change, menu or mission moment, and no
  classic remnant shows under HUD 2. **HUD 2's for every surface and the cursor**; the game keeps its logo and the word
  NEURAL NET (D1, D2).
- **Fails closed:** a window the skin does not know stays native and is logged; a read that fails restores that window
  (the engine's section 2.5; the gate, 2.2, and the seam audit, 2.3, make "complete" a checked claim).
- **Legibility over looks** (research: EVE's Photon drew far more complaints for density and transparency than for mixed
  styling): glass near opaque and measured, no padding that costs a row.

## 3. One language
HUD 2's as in flight: navy glass, light-blue hairline, chamfers top-left and bottom-right, Agency FB, active yellow, sizes in
fractions of H (Normal's below; `skin_rules.h` holds the numbers).

| Primitive | Rule |
|---|---|
| Plate | `GLASS` 85 % over rooms, 92 % for a dialog, rim `CHROME` 70 %; sized to its content, never empty (an empty list collapses to its header and e.g. "NOTHING TO SELL") |
| Header | title 0.040 H INK, optional small-caps tag `CHROME` 0.024 H beside it, 0.0012 H rule from the title's extent |
| Section label | small caps `CHROME` 0.024 H |
| Body | 0.030-0.032 H INK; a long text wraps, then scrolls, never cut |
| Row | one line 0.046 H min; name left, value right; one fixed size per opening (issue 22: a name never steps down by itself) |
| Chip (button) | 0.046-0.066 H tall, the game's icon over a short name, its key left or under |
| Button's sign | a key's or a pad button's: one height a HUD size everywhere, 26 / 30 / 39 px of 1080 (OW 2833, 2845; `core\game\signsize.h`), the word beside it the size of its letters |
| Tab | a chip, the current one yellow with an underline; pad: bumpers |
| Focus | one per screen (OW 2823, 2858 "C2", `h2_winkit.h` `InHand`, `h2_plate.h` `HandDraw`): the element keeps its ground, an active yellow edge, its light round it and gold light inward that ends before the words' middle, a 0.005 H bar outside its left edge, the focused word in INK (R9: `+0x348` reaches `PauseButtonText`, `ItemName`, the job rows and the skin's own chips; box buttons and rich text keep today's colour). The focus is the selected row (`+0x35C` bit 0x10), never a disabled or current-page button |
| Scroll bar | 0.005 H track, thumb from the native range (the control stays for clicks) |
| Scrim | 70 % navy for a modal, 78 % for the full map and the five NeuroNet windows |
| Dialog | a centred plate, amber top edge when it can lose progress; title, cost in one line, two chips |
| Tooltip | plate, body 0.026 H, beside its control inside the safe area; pad: a fixed help line |

**The grammar (R12): what carries HUD 2's flavour onto a new screen,** before anything else:

| Rule | Means |
|---|---|
| Pips for any quantity | a count or share is a row of segments, never a bare bar |
| The accent edge faces the eye | a plate's coloured edge on the side nearest the reticle or the reading start, saying what kind of thing it is (a dialog keeps its top edge) |
| Event, cost, answer | what happened, what it costs, what to do, in that order |
| Verbs | a button says what it does: QUIT, not YES |
| Mustard focus | one focus per screen (above) |
| The HOLD ring | a held action's hold as a ring round the glyph; a purchase or a loss gets a tap beside it (R16) |

**Sizes (D7):** `hud_size` (automatic, small, normal, large: `docs\data\SETTINGS.md`): in the new flight HUD its text's size (rule.hudsize). Floor 0.024 H on Normal, 0.021 H only on
Small (which keeps Normal's text at 1280x800); Large is the handheld's (text x 1.2, margins 0.0125 W). Glyph letters count
as text, so the lane's glyphs are 0.034 H where the row allows. Text over glass meets 4.5:1 against the worst background
behind it (3:1 for large text and inactive items); a native list keeps its pitch and row count. Nothing in a panel overlaps
(`panel.overlap`); panels side by side share a top line, each ends at its content; room first, shortening last. In flight
size is earned (the maintainer, 5 Nov 2026): this language's chips and plates are for screens the player stops to read.

## 4. Every screen
What each screen is under HUD 2. A **page** or a menu of HUD 2's own is drawn by the window kit (`h2_dock*`, `h2_menus*`; the module map in
`modules\hud\README.md`); the older pages on the runtime (`modules\hud\src\pages\`) stand behind them; **A / L / S** are the tiers of 2.1. Live state: `uiskin windows`,
`uiskin seams`.

| Screen | Under HUD 2 |
|---|---|
| Startup splash, intro movies, cutscenes, letterbox | the game's (section 11) |
| First load, front-end load, in-game load, MP connect | HUD 2's loading screen (6.4) |
| Main menu, front-end load screen | the window kit's column and list (`h2_menus.*`), the logo the game's, CONTINUE on top (6.3) |
| Version text | recoloured, its place kept; FLvibed's version beside it |
| New Game prompt, on-screen keyboard | FLvibed's own, HUD 2 |
| Options | one screen of HUD 2's own with the game's pages, FLvibed's tabs and the install's choices (`h2_menus_options.cpp`; `settings.md` 3.1, OW 2368) |
| Credits | A |
| Exit, quit, delete, overwrite, leave; NN_Error, please-wait, NN_Prompt, the mission message box and its cargo demand | HUD 2's question box (6.2) |
| Account, server list with its filter, character select, character create | HUD 2's own (`h2_menus_account.cpp`, `_servers`, `_characters`, `_create`), the game's window out of sight doing the work; never tried on a server |
| Room bar, NeuroNet box (docked) | HUD 2's own bar (`h2_dockbar.cpp`; `docs\design\base_rooms.md`); behind it the word tabs of `nnstrip::DrawRoom`, then the slim glass bar |
| Character card | HUD 2's card from the game's name-card text, attitude accent (`uistrip` PlaceBy keeps it off the other characters) |
| The docked strip | base, room, system; credits, cargo, ship; a pending purchase's deltas (the game's Total line) |
| Dealers, ship dealer, repair, job board, news, BEST PRICES | HUD 2's own pages (`docs\design\base_rooms.md`) |
| Offer, bribe, rumour, info (the bar's) | HUD 2's question box (6.2): who asks and their faction, the words, difficulty and reward as lines by the answers |
| LOG, MAP, INVENTORY (with jettison), STATUS, INFO; CHAT, GROUP | HUD 2's own pages with the strip (`docs\design\neuronet.md`, `map.md`) |
| Death, mission failed | the LOG page with its buttons (`h2_docklog.cpp`); MP death: the game's dialog, A SELECT |
| Pause, save / load in game, also after a death | the window kit's column and list (`h2_menus.*`; OW 2352); another save while a game runs asks first (OW 2353) |
| Text entry, chat line | `pages\menus\text_*`; in flight the typing box is the side chat's drawer (`h2\h2_chat.h`) |
| Player trade; group invite, disconnect | the trade HUD 2's own over the flight that goes on (`h2_menus_trade.cpp`); the others the dialog family |
| ToolTip, Rollover | Shadow (6.6) |
| Cursor | HUD 2's set (6.6) |
| Flight roots, objective banner, waypoints, alerts | the gate (2.2), `hud2_flight.md` |
| "Freelancer Encountered an Error", Windows boxes | native: a failing game shows the plainest box |

## 5. The prompt lane (every screen but flight)
FLvibed's prompts stand at the bottom of every screen, uniform, never over subtitles or other elements (the maintainer, 25 Oct
2026). Placement is `modules\controller\src\impl\promptbar.cpp` over the skin's geometry pass (`uiskin.cpp` Geometry: the
same keep-outs on the classic look, with no drawing and no write); the geometry is `core\game\promptfit.h` (`LaneLayout`,
`LaneHold`, `PageRule`, `Share`; `tests\unit\promptfit_test.cpp` across the display matrix).
1. **One row** right-aligned at the side margin in the band 0.910-0.950 H; pills 0.040 H (glyph 0.032 H, verb 0.026 H). A hold
   puts the dim word HOLD before its glyph at the floor; where that would drop a pill, the word goes above the glyph, over the
   label, as one shared word, or the outline alone, the plan cached per layout. The classic look keeps glyph +
   label + HOLD on its gradient in the same places.
2. **Keep-outs:** every open window's plates (else its rect), the tabs, the room bar and NeuroNet box, `uistrip::Drawn`, the
   QUANTITY line (`padbases::QuantityRect`), the on-screen keyboard's panel, the chat's Console field, FLUF's windows, HUD 2's
   flight panels under a menu in flight.
3. **Trim before moving:** while the lane is in use, plates ending in the band end at their content + 0.006 H.
4. **Then:** the row with labels at the floor; a column bottom-up right of the window (0.008 H apart) where it is as wide as the
   widest pill; two rows at the bottom; the column at the floor; then the last resorts: docked, the top-right lane under the
   NeuroNet box (as many rows as fit, then drops); elsewhere the nearest legal band. Nothing below 0.95 H; A and B never
   drop; a last resort is logged once per screen and size.
5. **A HUD 2 page's lane** (the maintainer, 12 Nov 2026: "Use free width, then try for a second row ... rule 2 is an absolute last
   resort"; `promptfit::PageRule`): every prompt the page sets; one row as wide as the band leaves; else two rows where the
   upper stays 0.008 H clear of the page's content (`winplates::g_pageFloor`); else the D-pad's hints give way first, then the
   page's own actions from the last, never B nor the confirm. No column, no top lane.
6. **The subtitles:** the lane in use is published on the HUD bus (v2 `HudLane`; v3 `HudFloor`, `HudDockedSubs`, the open
   windows' floor per 1/32 of the width); `display.cpp` keeps the block 0.010 H above the lane and under the windows' floor;
   where the block does not fit between window and lane, the lane yields (the block hangs under the window, the pills move to
   the column). The pills are never under the subtitles, the subtitles never over a window's buttons.
7. **A and B on every menu** (the main menu and the death dialog keep A only). Confirm: A on the focused answer, D-pad
   CHOOSE, B NO. Rooms: Y names what it does (LAUNCH where the room has the launch hotspot, else JOB BOARD); no A while Trent
   holds the focus.
8. **The chat line** over a page or the map stands in the lane, one row 0.053 H on its foot (`pages\mp\chatline_page.h`
   PlaceOf; the maintainer, 18 Nov 2026: "move it where there are fewer obstacles"). The keyboard's hints share the lane (the maintainer:
   "Keep the hints, find room"; `promptfit::Share`): hints where they stand, then closed up, then the line's keys as keycaps
   alone, then the hints one row up, then the line at its least; an overflow is a finding of the pages sweep, which draws the
   line over every page and map scene at 15 sizes x S / N / L x pad / mouse. Docked, typing never covers the game's chat
   rows ("Why not move away the typing interface so it doesn't block the chat rows?", 22 Nov): HUD 2's feed starts under
   them and the chat line ends the band (`docs\game\engine.md` "MAINTAINER ANSWER typing").

## 6. What each screen becomes
### 6.1 The nav map and the NeuroNet strip
The map: `docs\design\map.md` (the game's map with HUD 2's frame and words, `navskin.*`, and the full-screen map,
`navnew.*`). Skin-level rules that stand:
- The game keeps what only it can do (art, lanes, zones, patrols, pan, zoom, selection); HUD 2 draws what a player reads.
  A map of FLvibed's own (C) was rejected: the zone, lane and patrol containers are undecoded, JFLP and FLSharp change the
  map's content, FLUF's cost over 4,000 lines (reconsidered in `map.md`, the maintainer's call). The map is what moves for the subtitles' panel (the maintainer, 5 Nov: "Why not move the map, instead?").
- The chips call the native button by its own action (`uiclick::Click`); filters the game disables show disabled.
- **The strip:** one row of words on every NeuroNet window, the same place and order, in the game's own top-right order
  **LOG, MAP, INVENTORY, STATUS, INFO** (CHAT and GROUP join in multiplayer), the open one yellow and underlined; at the
  bottom lane's left, taking nothing from the map. Every press is `Tap(cmd)`: the game's gates, toggle and switch; a press
  during the window slide is held and sent the first frame after (`room::NNWindowBusy`), the last press winning. The strip
  follows the open window from the manager (`+0x7C`), so a window the game opens itself is right without a press. Pad: LB /
  RB step the tabs, wrapping; View opens the map. K&M: a click on a word, the keys as ever, CLOSE at the lane's right end.
  Taking the map's frame off cuts no route: the box's buttons are siblings of the windows. The new-information flash on the
  log's button was never located, so the LOG tab has no mark yet.
- The pad's map closes its inputs by two zones (canvas: sticks, triggers, A / X / Y; panel: the D-pad walks every chip, the
  left stick returns).

### 6.2 Dialogs
Every box of the game's that asks or says something (NN_Confirm, NN_Exit, NN_Error, NN_Prompt, the please-wait box, the mission
message box and its cargo demand) is HUD 2's own (the demand's look: approved 19 Dec 2026): one plate of the window kit in the
house's look (`h2\h2_winask.cpp`), as big as its words, its answers on plates with their buttons, in the game's order, action left,
safe right. The game's box stands out of sight (`Park::Sight`) and answers by its own buttons (`h2_ask.*`); where HUD 2 cannot draw
one, the game's is seen again, whole. A window with no page and no row, the game's or another mod's, is drawn from its own controls
where a button of its own leads out of it (`h2_menus_caught.cpp`): beside the flight, clear of its middle, or over a room's page as these boxes.
Moving the hand presses nothing in it. One without a way out, or with a press we cannot give, keeps its maker's drawing. One row a box (`h2_askfill.h` kRows):

| Box | Title | Line | Answer (the other: CANCEL) |
|---|---|---|---|
| Quit from a game | QUIT TO MAIN MENU? | Unsaved progress will be lost. | QUIT |
| Exit: main menu, Alt-F4 | EXIT GAME? | none; in a game the quit's | EXIT |
| Delete a save | DELETE SAVE? | the save's name | DELETE |
| Overwrite a save | OVERWRITE SAVE? | none | OVERWRITE |
| Leave a server | LEAVE SERVER? | none | LEAVE |
| Any other, a mod's, another language's | the game's words | the game's | the game's |

- **The story's tutorial boxes** (the maintainer, 22 Dec 2026) say what is true for the player now, and change while they stand: the keys bound, the
  controller's buttons while it is in use, as the prompts' pictures inside the sentence, and where a part of the HUD in use stands ("at the bottom left"),
  asked of the HUD each time and never written. The words are the table `modules\hud\data\tutorial.tsv` (format: `core\game\screens\tutorial_model.h`),
  a box known by the fingerprint of the game's own text; each box keeps its own voice (OW, 23 Dec): the game's sentence stays, taken from the box so
  that none is stored, and only what is untrue for this player is exchanged in it. A text
  the table does not know keeps its words but for a default key named as a key. An action with nothing bound says so and where to bind it. The box has
  room for both devices' words, so a switch leaves it as it stands. The classic HUD's window gets the same words, buttons by name.
- **Words** (OW 2358): one short line asks, an answer is one or two words, a second line only says what is lost; the game's own word first.
- The focus starts on CANCEL (the last answer); on EXIT at the main menu, where nothing is at risk.
- **Keys, one rule** (14 Nov, 19 Dec, OW 2428): arrows and D-pad move the seen focus (never a sign); A / Enter on the answer in focus,
  B / Escape on the one that changes nothing, X the middle of three, a click the one it is on; each plate shows its signs (`h2_askfill.h Keys`).
  An amber line where progress can be lost; red stays with hostility. Deleting a save on the pad: X opens the question.
- A press answers one question: a new text in the same box begins anew (`Asked`). Words longer than the screen scroll, the answers stay.
- **Over a flight that runs on** (the cargo demand, GitHub issue 76; the story's boxes) nothing is dimmed, and keys that fly the ship stay
  the ship's: the game's own key map slides it with the arrows, so on the keyboard DROP CARGO is the mouse's alone, Enter and Escape
  cancel ("Enter cancels"); the pad's A drops, B cancels. Its answers have pad buttons of their own, on both HUDs (`question_rules.h
  PadHandsOf`): A the first, B the one that changes nothing (LATER beside NO), X the one between. The demand shows who asks and the time left of its 20 s.
- The map's abort question is this box, docked and in flight. No ship purchase confirm was found in the game.

### 6.3 Main menu and the front-end load
- The planet scene and the game's logo stay (0x565A10, before the UI pass). Free plates on the game's own button places, its slide-in kept.
- **A page's title box: top center**, right of the logo where that reaches in (OW 2416, `h2_fronttitle.h`).
- **CONTINUE on top** (D9): one press loads the latest save (of any mode, named on its plate) through the load screen (0x5B2C70), about 2.4 s.
- The front load is the pause menu's load page; a press during the game's slide waits for it.

### 6.4 Loading
The place name at once, a bar only past 1.5 s (R17, form C): a load takes 1.08-1.22 s, so most loads show none and a slow
machine still sees one. Navy fill from the first frame with where to (base and system when the game's data gives them,
else LOADING; `uiskin loadplace` says which load paths read the right place). The draw point is the bracket 0x59E5A0
filtered on caller 0x5790F2, with 0x578F70 filling the black frames between. The game has no progress value: the bar shows
the fill held at its highest, never a loop. No tips. **The game never waits for the skin**; an unreadable flag gives the
native screen.

### 6.5 Multiplayer
HUD 2's own pages (section 4): the server list with the game's eight columns, the characters with its five, a choice always the game's own
selection. FLUF's
"Select Character" overlay draws above the list; harmless.

### 6.6 Small things
- **ToolTip and Rollover** (GitHub issue 71): on skin screens (docked, a window, a menu) both texts are read from `+0x7C`, the
  game's box hidden for one UI pass and given back after it, HUD 2's drawn at the game's place unless the strip, the room
  words, the NeuroNet box or tabs, the map's panels or the lane stand there - then the nearest free place
  (`skinrules::TipPlace`). Plain flight keeps the game's. On the full-screen map (issue 75) the name tag stands below right
  of the cursor, clear of the top row, chips and cards. **HUD 2's words** stand elsewhere than the game's buttons they stand
  for: with a cursor on one of their plates the game's help is hidden, and on a word HUD 2 shows the help of the control that
  word acts for (`nnstrip::WordAt`, `skinover::WordHelp`: the hint IDS with the command's key, the Rollover's long hint),
  after the game's quarter-second rest; the short tip only where it says more than the word (`skinrules::WordHelpText`). Under FLvibed's options page the help stays the game's.
- **Popups:** the title in INK, OK a chip; they stay until dismissed.
- **Death:** focus on LOAD AUTOSAVE, one press to retry; the buttons move to the taller window's foot with their captions
  (`StretchFoot`).
- **The cursor** (D1): HUD 2's own set for all 19 names of `DATA\mouse.ini`, one meaning each:
  an arrow for menus and `stretch`; for flight four arcs on the axes with the game's dot, and over a ship four darts pointing
  in, solid / hollow / open by attitude (7 Nov 2026, the maintainer: "a bit closer to vanilla FL"); firing pushes them in; no-fire
  a bar; a word in a bubble for the `talk_*` names (JOB, INFO, RUMOR, STORY, BRIBE, "...", GEAR, GOODS, SHIPS). At the game's
  position, the game's mesh hidden (`SetCursorHidden`), scaled with screen width as the game's; position, clicks and hover
  the game's. A name the table does not know (a mod's) stays the game's and is logged. Debug `uiskin cursorsheet 1`.

### 6.7 Transitions
| Moment | Under HUD 2 |
|---|---|
| Any screen to any screen | the registry (2.2): no native art in between |
| NeuroNet window | the game's two slides of 0.30 s (0.61 s measured), plates following; a close during a slide is held (6.8). The 0.30 is one float in .rdata (`exe::NNSlideTime`) |
| Front-end screens | the game's 0.83 s out, 1.54 s in |
| Modal open, close | the scrim eases 150 ms in, 100 ms out; input never waits |
| Reduced motion | `skin_motion`: 0 full, 1 fades, 2 none |

The skin adds no wait anywhere and no motion on a path a speedrun measures.

### 6.9 Panels fitted to what they hold
The maintainer, 6 Nov 2026: no overflow, no spill, no waste, no needless asymmetry, one mechanism. `core\ui\winfit.h` is the pure
rule (`tests\unit\winfit_test.cpp`); `winplates.cpp` feeds it the window's real controls every 6 frames once the window stands
still, only under the skin's plates. Debug `gametext fit` (each fitted panel, the air round its content, every text out of
its frame or box); `tests\game\docked_text.ps1` writes it to `fit.log`.
- Measured: text by its top and laid-out height (line pitch x lines, `TextHeightPx`), rich text by what it fills, buttons by
  their frames, the cargo bar, the skin's own words (`AddSkinItem`). `Hug` ends a panel under its content + 0.018 H; panels
  side by side within 0.05 H end level; `Level` is a neighbour whose content cannot be read (a 3D view); `Under` takes the
  room a row leaves. Edges travel at 2 H a second; the first fit of an opening does not travel.
- A text with no role wider than its box steps down at most three rungs, never under `kRowFloor`, and stays down for the
  opening (`Loose`). Rows in frames (`kFramed`) are placed by the frame as it stands; a rich box ends on a whole line
  (`kRichLine`). The log and the info window stand 0.15 H taller (`kTextWindowGrow`), centred.
- Refusals: HUD 2's amber line (`DealError`: NEEDS LEVEL n, else the game's words), the game's white line parked off the
  screen (`windowtext::Park`). Buttons move by the position property, checked to stay on their column (`MoveButton`).
- The room bar's underline stands on the current room's button as the game finds it (`CurrentRoomButton`); no focus on the
  bar for 0.3 s after it moves (`BarBusy`).
- Dealers: the filter tabs stay on one row (the maintainer: never a second row): the space between them narrows first, then the
  words step down to the floor, then the space narrows to a quarter of the floor (the maintainer, 18 Nov 2026: "squeeze
  further"), then the middle column starts later (a house's wide face at 4:3); the tabs' words are the game's own, read at each open. The trade line takes the fit rule, then its sum wraps.
  Nothing crosses into the next column; the mouse targets follow the room standing at every aspect.

### 6.10 The targeting display, 6.11 failing bars, the native alerts
Flight: `hud2_flight.md` 6.3, 6.10 and 6.11.

## 7. Pad and K&M
Both forms, the same frames; only lanes and focus differ. A accept, B back or the safe answer; prompts for the active
device only. Every chip the skin draws is reachable by D-pad (`padmenus` reads the skin's rectangles) and by mouse
(`hud2_click`), and calls the native control's action; no input is emulated. Under HUD 2 a modal menu in space hides the
whole flight HUD until it closes (`hudvis::SetMenuOver`). The pad's menu navigation caches the clickable controls and
refreshes when the clickable set changes (it once re-collected ~2,800 hit tests a frame: 7.4 ms on a dealer at 4K).

## 11. What stays the game's
| What | Why |
|---|---|
| Startup splash | before FLvibed's draw is up; low value |
| Intro movies, cutscenes, letterbox | content, not skin |
| "Freelancer Encountered an Error", Windows message boxes | a failing game shows the plainest box; OS windows are not the game's |
| The logo; region names in the universe view | the maintainer's word (D1); baked into the art |
| The 3D in windows (ship, item meshes, rooms) | no skin matter |
| The MP server table's rows | 6.5 |
| Screens a mod replaces (FLUF's map) | its owner's |

## Decisions
The maintainer's standing decisions on the skin (the latest word wins). The R / D numbers
name the maintainer's rulings of 5-6 Nov 2026 on the overhaul critique's sheets (the critique itself: git, before 25 Nov 2026); those
not stated below: K&M flight one lit chip with its key, the worded row on peek, NEXT / CLEAR on the target buttons, 2-4
threat rows with no target held (R4); a navy keyline on every ring arc (R6); one common frame for the five windows (R8);
the focused row's word in ink, the mustard block kept (R9); card and threat rows read the game's surface distance (R13);
BUY / SELL by a tap on the focused word (R16), nothing held: a question asks (OW 2358); dangers with no cure as an amber nav line, a ring
mark and one word, cards only for dangers with a cure (D6); the loading screen's place name at once, a bar only past
1.5 s (R17); the reticle's bottom in form C, the throttle inside above the meter (item 10); windows at 1280x800 Large by
default (item 7).
- HUD 2 is a complete skin when on; HUD 2's look for every surface and the cursor ("HUD 2 is HUD 2 - all new"), the logo the
  game's, the flight label NEURAL NET (5-6 Nov 2026; D1, D2; 21 Nov: no classic remnant under HUD 2).
- Classic HUD and HUD 2 never mixed; `ui_style`, `base_pages`, `skin_native` retired (13 Nov, decision 77).
- Dialogs: verbs with no setting; a centred plate (R10); exit focus on EXIT GAME at the main menu; deleting a save on the pad
  is X into the game's confirm; the arrow keys move a dialog's focus (5 Nov; 6 Nov; 14 Nov).
- The main menu: CONTINUE on top (D9, reversing 5 Nov's "later"); floating chips, no column plate (R17).
- Loading: the place name at once, a bar only past 1.5 s (R17).
- Multiplayer tables: HUD 2's own lists since 0.5.0 (R17's "no Shadow table" was the older skin's).
- The full map's scrim 78 %, judged from frames; one scrim for the five NeuroNet windows (5-6 Nov).
- The grammar (R12); the focused word in INK (R9); sizes and floors by `hud_size` (D7); the native alerts by D6 ("Cards stay
  for dangers with a cure").
- The strip in the game's own order, LOG, MAP, INVENTORY, STATUS, INFO (7 Nov).
- FLUF's windows always on top; nothing of the skin moves for them, the fade is the behaviour (26 Oct).
- The prompts at the bottom of every screen, uniform, never over subtitles (25 Oct); a page's lane: free width, then a second
  row, the top lane an absolute last resort (12 Nov); the dealer tabs on one row, squeezed further (18 Nov); the chat line
  where there are fewer obstacles, the hints kept (18 Nov).
- Panels fitted to what they hold: no overflow, no spill, no waste, no needless asymmetry, one mechanism (6 Nov).
