# The two interfaces: classic and HUD 2, and their zones

Part of the architecture (`modules.md`).

The player picks one of two interfaces (`hud_style`): **HUD 2**, FLvibed's own (the HUD module), or the **classic HUD**, the game's own
interface with the Controller's pad layer on it. The two are never mixed; the direction from here on (the maintainer, 13 Nov 2026, decision 77; which of
today's touches on the classic HUD stay: the maintainer's answers below): the classic HUD is the game's own native HUD (or what a third-party mod makes of it), untouched beyond what other modules
need to function (the controller, the autopilot, ...), and HUD 2 stands on its own. A change to one must not change the other, so every source of `core\` and `modules\`
belongs to one zone, listed in `tools\test\hud_zones.tsv` (the row with the longest matching path wins). `core\game\gamedata.*` and
`equip_rules.h` moved from `hud2` to `shared` on 12 Nov 2026: plain readers of the game's data, they serve the
screen models of both interfaces (the dealers' probe first).

**What FLvibed does on the classic HUD** (the maintainer's answers of 13 Nov 2026 to the cards of the audit's un-mixing inventory, the classic / HUD 2 un-mixing inventory; each
with the switch that turns it off):
- The room characters' name card: the pad moves the game's card beside the character, clear of its prompts; with keyboard and mouse it stays
  where the game puts it (`core\ui\winplates.cpp` ClassicPass, `core\ui\gamecard.*`).
- The game's hover help in flight: with the pad it shows only after a real mouse move (the pad's aim rests the cursor on the HUD's buttons);
  with keyboard and mouse the game's own (`core\ui\hud_door.cpp` UnderBegin, the extras' rule).
- The shield, hull and reticle cues: off by default, on with `classic_cues`, then each by its own switch; the game's text is always the
  game's own size there, whatever `game_text_size` says, written at once when the style changes (`modules\hud\src\extras\extras.cpp`, `core\game\hudsize.h`).
  The options page's HUD 2 switch turns HUD 2 alone off (`hud_style` 0; the HUD module keeps running, so these stay reachable:
  `core\ui\options_rules.h` PlanHead, the maintainer's answer to card N11); the module has its own row.
- The pad's layer on the game's HUD, kept whole ("Keep all four"), each on by default with its own switch: the glyph badges on the HUD's
  buttons (`hud_glyphs`), the button legend at the right (`button_legend`), the status line under the maneuver bar (`ap_status_line`),
  the prompts by a target (`world_prompts`) (`modules\controller\src\impl\padhud.cpp`); the prompt bar, the cursor and the pad's screens
  are the controller's own and stay.
- What the subtitles move in flight, kept ("Keep the moves"), each by the switch that makes its room: the top panel (`space_position` 2,
  the default) moves the maneuver bar to the top left, the comm window below it and the objective banner below the panel; 1 and 0 move
  neither (`modules\subtitles\src\impl\display.cpp` PlaceManeuverBar, KeepBannerClear); the comm window's slot in the panel
  (`comm_portrait`; off: the game's place, below the bar when the bar moved); the off-screen target arrows kept clear (`hud_arrows`).
- The maneuver bar's fifth button, the autopilot's mouse entry, kept ("Keep it"): `maneuver_button` (on; off also narrows the bar's frame
  back to four buttons) (`core\host\uibtn.*`, `modules\autopilot\src\barbutton.*`); the FLVIBED button in the game's Options
  (every module's settings), the goal panel and the idle cursor's hide (the maintainer's decisions 62, 76) stay too.

| Zone | What | For example |
|---|---|---|
| `hud2` | HUD 2's own code | `modules\hud\src\` except the files named below; the data HUD 2's target display reads (`core\game\indicators.h`) |
| `shared` | code that runs under both interfaces | core's base, game layer and UI kit; the pad's screens and prompt bar; the extras kept on both (the shield and reticle cues, `game_text_size`, the idle cursor's hide, the hover help's rule: `modules\hud\src\extras\`) and the HUD module's table (`hud_module.cpp`); the subtitles' display; the goal panel |
| `classic` | code that runs or draws only while the game's HUD is up | the pad layer on the game's HUD (`modules\controller\src\impl\padhud.cpp`) |
| `door` | the door between core and HUD 2 | `core\ui\hud_door.*`, its pure rules `core\ui\hud_door_rules.h` |

**The door.** Core reaches HUD 2 only through `core\ui\hud_door.h` (namespace `huddoor`): core's frame and passes
(`core\game\coreframe.cpp`), the options page and the window plates call its entries, never `views::hud` or `views::skin`
themselves. The door decides which interface is selected, once a frame at the top of core's frame (`huddoor::Frame`): HUD 2 when
the HUD module runs (`huddoor::Present()`, its slot, never its views) and `hud_style` is not 0 (its two states, 0 and 2, the same on
both devices: an older release's 1 reads as 2, `core\ui\hud_rows.h` StyleOf; a device change is not a switch). The module registers two entries with the door at its Attach
(`huddoor::Register`, `modules\hud\src\hud2_entry.cpp`): **Enter**, on the first frame HUD 2 is selected, publishes its views, the
loading screen's draw and the idle cursor's feed; **Leave**, from the first classic frame on, withdraws them and gives back
everything HUD 2 changed in the game through one list it shares with the module's Shutdown and Fault (`hud2entry::GiveBack`: the
game's panels, windows, text, cursor, click box, the HUD bus's layout and the comm window), over two frames when a base page
stands, whose window closes only after its text went back. On the classic HUD no HUD 2 code runs: its views
are empty, so every entry of the door and every view the other modules call answers as with the HUD module off, and the module's
raw key passes to the game. A load runs inside one game frame, no core frame in it: the door decides each of its frames
(its load draw, registered with the host while the module runs): HUD 2's loading screen only while HUD 2 is selected, the
game's own from the frame `hud_style` turns 0 to the load's end (the maintainer's decision 63: no frame mixes the two). The decision and
a load frame's choice are pure in `core\ui\hud_door_rules.h` (unit-tested); state and calls: `hud_door.cpp`. The door's classic under pass: `winplates::ClassicPass`, the extras over it.
**HUD 2's own hooks** (audit R4c-2, 13 Nov 2026): a dealer's door (`exe::OpenDealer`), the loading screen's draw (`exe::UiBatchClose` at
`exe::LoadBracketCall`), its start (`exe::LoadFrame`) and the game's fade kept off it (`exe::DrawFade`), the target label's mute (`exe::HudVertex`, `exe::HudIndicatorDraw` and the label text's draw slot,
`uihooks::InstallTargetMute`) and the map's zone build and palette (`exe::NavMapZoneBuild`, `exe::NavMapPalette`, `uihooks::InstallMapZones`). None at the start: a session's first Enter asks the host for them
(`hostcalls::g.InstallHud2Hooks` -> `router::InstallHud2Hooks`, from the logic's frame on the game thread, where neither target is
on the stack); once in they stay and pass through on the classic HUD. The logic has one HUD 2
hook, in no host table: the game's lead cross draw (`exe::LeadCrossDraw`), installed when HUD 2 first draws its own lead marks (their points: `core\game\aimlead.h`), skipped while
it does (`hudvis::SetLeadCrossesOff`, in the give-back list), a pass-through else; nothing is read through it.
A session that never selects HUD 2 has the game's loading screen and target indicator unhooked.
The world pass's return (`exe::WorldPass`, `OnWorldDone`) is hooked by its first user (`router::InstallWorldPass`). Everything else is installed at the start, the shared base
a second module or the classic HUD needs: `uihooks::Install` (the key handler, the control registry of
`core\ui\winplates.*`, the lock answers), `uihooks::InstallHits` (the shield cue, the autopilot), `uibtn`'s click box and buttons
(the options page, the goal panel, the autopilot), the router's frame, comm, cursor, maneuver layout, character, D3D and UI-render
hooks (the classic pass among them), `input`'s hooks and the tractor hook.
The door counts every call into the HUD module made while the classic HUD is selected, from core and from the other modules
alike, the key and the idle cursor's feed included (`modslots::g_viewCalls`, less the extras' and the door's own Enter and
Leave): the debug verb `huddoor`, which `tests\game\hud_modules.ps1 -Row classic` requires to read 0. The other modules still reach
HUD 2 through `core\ui\views.h` themselves, counted below; their panels move behind the door later.

What leaving HUD 2 no longer carries over to the classic HUD (audit R4c-1, 13 Nov 2026): HUD 2's 120 ms fade-out in flight; the
HUD bus's layout and the comm window are given back at once, docked too; the reticle ring's radius and the page state the pad
reads give their classic answers (before, the ring radius stayed HUD 2's last after it had been used); a HUD 2 click, wake or map
focus queued at the switch is dropped; a base page's window closes and its rows get their names back; the test aids `uiskin hover`,
`modelprobe` and `hud2 on` do nothing on the classic HUD; the debug `layout sim` draws there in space (no layout from HUD 2 to
yield to); going back to HUD 2 in space arms its alerts 1.5 s later, as a fresh flight does; a CONTINUE that has not reached the
game's load screen is dropped (the game's own Load Game screen stays); an Enter key held across the switch gives its key-up to
the game.

**The extras.** The HUD module holds two entries side by side. The extras' (`modules\hud\src\extras\`: the shield and hull cue, the
reticle cue, `game_text_size`, the idle cursor's hide; zone `shared`) publish `views::extras` and include no file of HUD 2's. HUD 2's
(`modules\hud\src\hud2_entry.*`, zone `hud2`) publishes `views::hud` and `views::skin` at the door's Enter, and tells the idle
cursor's hide when HUD 2 lets the flight HUD rest (`extras::SetCursorFeed`, from Enter to Leave). `hud_module.cpp` is the module's table and calls both. With the module off,
neither runs (`[Modules] hud=0`). The door calls the extras through `views::extras` and does not count them as calls into HUD 2.
The door's under pass keeps the order of the passes as it was: first HUD 2's glass, then the shield cue. The overlay draws the cues
first and HUD 2's panels over them.

Since R4c-1 no HUD 2 code runs with the classic HUD selected (above). Three rules keep it so, all in `tools\test\module_lint.py --enforce`:

**Core reaches HUD 2 only through the door.** A use (below) in a `core\` file outside the door fails.

**The door's own uses may only fall** (`HUD2_DOOR_USES`, 21 at its first commit, 18 once the extras had their own view: the
cues, the game's text size and the idle cursor are not HUD 2's; 16 once it decided the interface itself: no `views::HudPresent()`,
and no device-lost entry, the draw kit's being core's since F2), counted like the uses from outside HUD 2 but apart from them.

**HUD 2's workers are given back** (mode tests I8, 17 Nov 2026): a `modules\hud\src` file that calls `CreateThread` names its
namespace's `Shutdown()` in `hud2_entry.cpp` GiveBack, the one list for Leave, Shutdown and Fault (a fourth rule beside the three), or
its `Drop()` there and its `Shutdown()` in hud2entry::Shutdown (21 Nov 2026, the command stall fix: a join at every switch-off froze the game 7-9 s
on a busy PC while mapcells' below-normal worker waited for a processor; Drop cancels without waiting, the join stays at the module's stop).

**A worker's build runs under a fault guard** (22 Nov 2026): the module guard (`core\game\modslots.h`) covers the game's
thread only, so a fault on a worker thread would end the game. Each background build (`core\game\hitlook.cpp`, `flicons.cpp`,
`space_rounds.cpp`'s round tables, `influence.cpp`'s simulation threads, `modules\hud\src\mapcells.cpp`, `npcicons.cpp`, `h2_navread.cpp`) runs through
`core\workerguard.h` (`workerguard::Run` / `Call`): a fault ends that build only, the worker hands over its own "no result" (the
not-ready answer, for the session), the game's thread logs it once. The test switch's `FLVIBED_WORKER_FAULT=<names>` plants a real
fault in the named builds. A new worker thread uses it too.

**The uses of HUD 2 from outside it may only fall** (`HUD2_USES`; 99 before the door, 73 after: the 26 uses of core's
frame, the logic's entry, the options page and the window plates went behind it; 57 once the module's table stopped
reaching HUD 2 itself: its 17 uses moved into `hud2_entry.cpp`, in the `hud2` zone, and its one include of
`hud2_entry.h` is counted: 73 - 17 + 1). The lint counts every place outside the `hud2` zone and the door that reaches HUD 2: a call
through the HUD's or the skin's view (`views::hud.<entry>(`, `views::skin.<entry>(`, `views::Hud<name>(`, `views::Skin<name>(`), a call
of HUD 2's half of the HUD bus (`ReadLayout`, `PublishLayout`), an include of a `hud2` file, a name from a `hud2` file of core, and a read
of `hud_style` or `ui_style`. Comments, strings, a null test before a call and the views' data types do not count. The count is compared
with `HUD2_USES` in the script: a rise fails (`--list` names each use); a fall fails too until that number is lowered in the same commit,
so it cannot climb back. A `classic` file includes nothing of HUD 2, its draw kit `core\ui\hud2_kit.h` included. The counter reads
names line by line, so a reviewer still reads `--list` for what it cannot see: a namespace alias, a view held under another name, a
function pointer to an entry, a call split across lines, a new wrapper in `core\ui\views.h` not named `Hud*` or `Skin*`, and a change
that removes one use and adds another.

**A change to shared code runs the classic checks.** Each zone row names the checks a change there needs (`CHECKS` in the script: the
classic HUD's frame set, `tests\game\pixels.ps1` with and without `-Classic`, the window and dealer walks, the sweep's sections that see the
classic HUD). `module_lint.py --changed <files>`, `--staged` or `--range <a>..<b>` prints them for a change. A `hud2` file names
none since R4c-1 (`HUD2_STANDDOWN` empty): it no longer runs under the classic HUD. A new file takes the zone of the longest row that matches its path:
`core\`, its subfolders and every module folder have a row, so a new file there is `shared` (in most of them with no classic check)
until a row of its own says otherwise; give it one when it is HUD 2's, classic only, or draws. Only a source no row reaches, such as one
in a new module folder, fails `--enforce`.

**The page framework** (HUD 2's full-screen pages, being built from 12 Nov 2026). A page is files, never a row in a shared table:
its description and view in `modules\hud\src\pages\<family>\` (zone `hud2`; the families `dealers`, `neuronet`, `menus`, `map`,
`mp`, each a folder `build.cmd` compiles), registered from its own file (`PAGE_REGISTER`, `pages\pagelist.h`); its model, its pure
rules and its actions' table in `core\game\screens\` (zone `shared`: nothing there draws or includes a module's header; its headers
reach every module through `core_all.h`). The runtime (`pages\pagerun.*`) claims the game's window, parks it, refreshes the model and
runs every action through one runner (`core\game\screens\action.h`). The rest of HUD 2 (the skin, the game's text, the strip, the
HUD's roots) asks the runtime whether a page stands, which game window it is and whether its controls are off the screen, and draws
the pages through its hooks; the pages not on the runtime yet (`nnpage.cpp`, `basepage.cpp`) answer through entries they register
themselves (`pages\pagelist.h` LegacyPage), so no shared file names a page's file. The lint holds four rules of its own: a view
(`pages\...\<name>_view.cpp`) includes only the draw kits (`page_view.h`, `page_kit.h`, `core\ui\hud2_kit.h`) and a screen's model
(`<window>_model.h`), and `build.cmd test` compiles each view alone. The draw kit draws and records, never reads: a view gets its box and
the hovered box in `ViewIn` and gives its clickable boxes back as records (`ViewOut` hits) that whoever runs the page hands to the mouse;
what reads the game for the same pieces (the frame's place, a hole round the game's text, the compare's numbers) and the click box
of the pages not yet moved is `nnpage_kit.h`, which includes the kit. A file name is unique in its tree (the wrappers are named by a
file's stem); a page calls the game only through its screen's table (`exe::`, `hk::Call`, a click or scroll of a game control and a
screen message are refused in `pages\`, the runtime's park aside); and the calls that work the game's own window controls from the HUD
module and the screens (`PAGES_BORROWED`) may only fall. Each family's unit tests, `core\flexe.h` symbols and `tests\unit\main.cpp` rows go
under its own `---- screens: <family>` / `---- pages: <family>` line, so families work side by side.
Until the pages have left `nnpage.cpp` and `basepage.cpp` those two files are **shells**: each decides which of its
pages stands and calls the runtime for the pages already moved (`Keep` / `Frame` / `Draw` / `Prompts` / `Pad`); each shell's `Keep`
releases only the page it opened. A moved docked page (`pages\dealers\repair_*`, `prices_*`, `market_*`, `shiptrade_*`; a pages fix round "What a
moved base page looks like"; the ship dealer's 3D view stays the game's, brought back to the screen's middle by the shell after the park) keeps its window parked by its own setter and never given back (`Park::Away`: the window closes by its own close button
when HUD 2 leaves; the dealer's partner NN_Inventory the same way, `pagerun::Frame`'s `partner`); its model holds what the window and the
ship show plus the page's focus (reset on every open, as the old statics were), read each frame because the window's texts change with no
event, and what the view shows of the game read again right before it draws (`PageInput::Prepare`). A model is plain values that a
scene can hold: no pointer into the game or into a reader's kept state; where a page keeps state across opens
(INVENTORY's `Kept`, STATUS's `Focus`, the news ticker's offset) its reader keeps the one copy, Prepare copies the view's part
into the model, the view lays out in the model's `mutable` members, and `PageInput::Drawn` takes that back right after the view
and points a list the runtime keeps past the view (its Under sends the rows' models before the next view) at the reader's live
one (`page_view.h` KeepLive: else the icons lag a frame behind a step, issue 58; `page` send_lag= counts such frames);
each model's field list and its pins are `core\game\screens\model_fields.h` (`core\fields.h` the member count). The test verb
`page scene` (`pages\page_record.*`, host code, one flag test a frame when off) writes a view's frame as the design bench draws it
again (`pages\page_scene.h`, flpage/0: what the view was given, the kit's pass as it found it, the items and hit boxes it gave back,
and the view's own slice of the pass as a display list); `flbench pages` (`tools\bench\plugins\hud2_pages.cpp`) draws the same
view source from it and compares; what the shell draws round the view (the strip, the frame, INFO's left column) and what the game
draws through its holes are named holes there, not judged. The views hold the game-free core's statics and live-read rules by name
(`tools\test\module_lint.py` VIEW_HIDDEN, VIEW_BOUND). Its prompts and pad are its own
(`page::PageInput`, `pagerun.h`), because words that change, the triggers and the sticks do not fit the bindings yet
(an action that spends or agrees is asked first: its `Asks`), walked game-free by `tests\unit\pagewalk_test.cpp` (every pad input from every
state it reaches over model fixtures: B never taken, each prompt's input acts, each acting input prompted, the focus on a real
row, the actions reached; a page with its own pad adds its adapter and fixtures); its view's hit boxes, icon sets, game lists and holes are records the
runtime hands to the click box, moves the game's icons by (a game list's five item meshes: `ViewOut::lists`, their models sent in
`pagerun::IconsUnder`) and draws the ground in; the docked pages share one ground's holes (`pagerun::DrawStart`).
The job board and the news (`pages\neuronet\board_*`, one body in two modes, two descriptions `jobs` / `news`; their reads and actions
`core\game\screens\board_*`) are `Park::Hosted` docked pages: their window stays where it stands (its picture beside it), the shell
reflows its text into the panel's column and moves its other controls off the screen before the page reads it (`basepage.cpp`
BoardPlace) and runs the news's ticker (`boardscreen::Advance`).
The question boxes (NN_Confirm, NN_Exit, NN_Error, NN_Prompt, "please wait", the mission message box and its cargo demand) are drawn by the
window kit, not by a page's view (`h2_ask.*`; what each says: `h2_askfill.h`): a claim a class puts the game's box out of sight
(`Park::Sight`), their reads are core's (`dialogscreen::Read`, `missionboxscreen::ReadDrop`), and an answer is the window's own button
(`dialogscreen::Press`), so the game's handler runs its every check. One answerer: the controller hands its A, B and X to the box
(`views::HudQuestion`, `h2ask::Pad`), which takes none before it is drawn and `screens::kDeafMs` old; its own rule
(`padmenus.cpp`) is for the game's own boxes; which button gives which answer is one rule for both (`question_rules.h`).
The bar's offer dialog (a mission, a bribe, a rumour, an info and its answer) is one of these boxes too: `h2askfill::kOffer`, who asks by
`offerscreen::Who`, its first lines ("Difficulty : 1") as facts by the answers (`h2askfill::TermsApart`).
The pause menu (NN_Pause) is a page of the Hosted kind (`pages\menus\pause_*`; model, rules and actions `core\game\screens\pause_*`;
the menus plan): its look stays the skin's family plate (`winplates.cpp` "pause"), its window where it stands; every code is the
window's own button (the game's 0x4A7130 -> 0x4A7210 runs, in multiplayer too), the pad's B is the game's Escape path (code 1), and
the verbs `pause` (the opener's refusals first), `pauseload`, `pausepress`, `pausemodel` use the same reads and actions.
The mission message box (`core\game\screens\missionbox_*`) has two forms, told by `missionboxscreen::IsDropForm` (the box's own children, never its
stale button fields: the OK box study): the story's popup (OK, YES / NO / LATER; M01's tutorial boxes) and the cargo demand (`DropFormUp`: the
frame's flight-view and pad tests, `coreframe.cpp`; `ReadDrop`: its words and how long it has stood).
What a tutorial box says is `tutorialscreen::Now` (`core\game\screens\tutorial_*`; `hud2_skin.md` 6.2), on both HUDs: HUD 2's box draws its lines, the
game's own window gets them written (`infobody::WriteText`). It asks the HUD that stands where its parts are (`views::hud` PartAt, `core\ui\hudspot.h`).
The in-game save / load window (NN_LoadSave) is a page of the Hosted kind too (`pages\menus\saves_*`; model, rules and actions
`core\game\screens\saves_*`): its look stays the skin's family plate (`winplates.cpp` "loadsave") and `skinlists.cpp`'s rows
that fit, its description edit the game's own; a row's select is the list's own message to the window (vt[0x5C](0xF001, 0, row)), every
other choice the window's own button (the handler 0x486CA0 checks the enabled bytes, the selection and opens the confirms), so the
autosave row's SAVE / DELETE stay off as the game sets them. The pad's in-game LoadGame / Save screens (`padmenus.cpp`) and the verbs
`savesmodel`, `savespress` use them; the front-end load (character select) and the harness's `loadsave` are not this page's.
The front end's main menu and its load screen (character select) are two pages of the Hosted kind (`pages\menus\front_*`; models, rules
and actions `core\game\screens\front_*`): their look stays the skin's (`winplates.cpp` "mainmenu" / "loadfront", `skinmenu.cpp`'s
CONTINUE, `skinlists.cpp`'s rows); a main menu button is the menu's own click of it (`menu::ClickMainButton`, the parent's 0x3004 with the
id), a row's select the list's own click (+0x8AC, the screen's 0xF001), the load the message LoadCharacter's release sends, DELETE and back
their buttons' clicks: the handlers 0x566BD0 / 0x56C360 run every check and play the click sound. The pad's main menu and front-end load
(`padmenus.cpp`; its A on a row and NEW GAME's prompt stay as they were), the skin's CONTINUE and the verbs `frontmodel`, `frontpress` use
them; the harness's `loadsave` / `menu::Load` are not these pages'.
The multiplayer front end's server list and account screen are two pages of the Hosted kind, the first of the multiplayer family
(`pages\mp\server_*`; models, rules and actions `core\game\screens\mpsession_*`): their look stays today's (the skin's page
rule); a row's select is the table's own press (`uiclick::SelectTableRow`, the screen's 0x300D), CONNECT / REFRESH LIST / SET FILTER /
MAIN MENU and the account screen's SELECT SERVER / BACK their buttons' clicks (the screen's 0x3004, deferred to the frame's end): the
handlers 0x5714D0 / 0x573010 run every check, so the client sends the server exactly what the game's own buttons send. The pad's server
list CONNECT / BACK (`padmenus.cpp` MpTable; its row step stays as it was) and the verbs `mpsessionmodel`,
`mpsessionpress` use them. The character select is the third (`pages\mp\charsel_*`, the same core files): a row's select
the table's own press, LOAD / NEW CHARACTER / DELETE / BACK / MAIN MENU its buttons' clicks (handler 0x569670); DELETE's question is the
game's NN_Confirm (the Dialog page's). The pad's character list LOAD / NEW CHARACTER / BACK go through it. The character create is the
fourth (`pages\mp\charcreate_*`, the same core files): CREATE / BACK its buttons' clicks (handler 0x561630), refused
while a modal dialog stands (the game's own count [0x67DCCC]); the name is typed through the text entry page into the window's own edit
(its maximum, its character handler). The pad has no screen there (unchanged). The chat log and the NeuroNet strip's CHAT / GROUP tabs
are the fifth (no page: no window class owns the tabs, and the chat window MsgWin stays hidden under HUD 2 as before; model, rules and
actions `core\game\screens\mpchat_*`): the log is the game's own store of lines `exe::ChatLog` read as it stands (every
line the CHAT history shows, whoever wrote it: received chat, the "New player:" system lines, group events, trade requests; each entry
written back by Common.dll's BinaryRDLWriter; fails closed when it does not read whole), a tab's press the box's own command (`nnwin`, Borrowed on the box's button
`nnwin::BoxButton`), refused outside multiplayer. The strip's and the room's CHAT / GROUP words (`modules\hud\src\nnstrip.cpp`) and the
verbs `mpchatmodel`, `mpchatpress` use them; the other tabs press the box's command as before.
The CHAT window and the chat line are the sixth and seventh (the maintainer's card 5: sheets 6 and 5). The CHAT page
(`pages\mp\chatwin_*`, a Page over ChatControl, `Park::Hosted`, its shell `nnpage.cpp`; reads and actions `core\game\screens\mpchat_*`
ReadWindow / SelectRecipient): the log from the game's store (a player's line split into a name column and its text, every other line
whole, each piece in the game's colour), the channels and players from the window's own two lists, a row's select the list's own press
(the window's handler sets the recipient). The chat line is no page of the runtime: its shell `modules\hud\src\chatline.*` parks the
game's CTID off the screen under the UI pass (its own position property; given back in hud2entry's GiveBack), draws its view
(`pages\mp\chatline_view.cpp`) in the strip's pass, and takes Tab / Shift+Tab in multiplayer for the recipient's steps
(`mpchat::CycleRecipient`: the game's own Up / Down functions, never left on the console); every other key, Enter and Escape among
them, reaches the game's line as before. Over a standing page (its shell set the prompt lane's floor, `winplates::g_pageFloor`) or the
full-screen map (`navskin::FullShown`) the line stands in the prompt lane, one row (`chatline::TakesLane`, `chatline_page.h` PlaceOf; the
layout sweep's data chose it: `tests\unit\pages_sweep_test.cpp`, `navmap_sweep_test.cpp` check it), its plate one of the lane's keep-outs (the
pad's pills keep off it). On the keyboard the lane is shared (the multiplayer plan STATE 6): the shells hand the views `ViewIn::share`
(`chatline::Share`; `nnpage_kit.h` LaneSharing, which also has the kit record what the page draws), the views place their lane hints
through `pages\page_kit.h` LaneRow / DrawLane by `core\game\promptfit.h` Share and give the line's place back in `ViewOut::line`
(`chatline::SetPlan`; the map's scene the same through `SceneIn::share*` / `SceneOut::line*`). The verbs `mpchatline`, `mpchatwin` and
`chatline` use them.
The game's Options screen (NN_Preferences, in game and in the front end) is a page of the Hosted kind as well (`pages\menus\prefs_*`;
model, rules and actions `core\game\screens\prefs_*`, the CONTROLS page's binder rules `keymap_rules.h`): its look stays
the skin's family plate (`winplates.cpp` "options"), FLvibed's own options page stays hosted inside it (`core\ui\options_page.cpp`,
`core\host\uibtn.cpp`: not this page), and its questions (leaving changed keys, the resolution's keep / revert countdown, the key
capture) stay the game's windows. Every choice is the window's own button (the handler PrefsMessage 0x4AC0A0 makes every check: it
ignores all clicks while the page turns and all but the question's two while one stands; the pure `prefsrules::EffectOf` says what it
will do). The pad's B on the Options screen (`padmenus.cpp`) and the verbs `prefsmodel`, `prefspress` use them.
Text entry (the game's focused text edit: the save description, the chat line, any other edit) is a page of the Hosted kind with no
window (`pages\menus\text_*`, Park::None, no class claimed: the edit is found by the keyboard focus; model, rules and actions
`core\game\screens\text_*`). The game's edit keeps the text, the caret and every keystroke; each action is what a
keyboard sends, through the game's own key handler (`exe::WinKey`: WM_CHAR, Backspace, Enter), never the edit's buffer, so the
plugins hooked into the edit's handlers (console.dll's line editing and history, FLSharp's copy / paste, cyrillic_chat:
`docs\data\PLUGIN_SCREENS.tsv`) keep working; a press is refused while no text edit holds the focus. FLvibed's on-screen keyboard
(`modules\controller\src\impl\osk.cpp`, its look unchanged), the save description's pre-fill (`padmenus.cpp`) and the verbs
`textmodel`, `textpress` use them.
A moved NeuroNet page over a window that stays on the screen (LOG and the death page, `pages\neuronet\mlog_*`, `death_*`; STATUS,
`pages\dealers\status_*`) is `Park::Hosted`: the game's journal (STATUS: the faction's card) shows through the page's hole,
which the shell cuts as before and hands in `ViewIn` (the HUD
module's windowtext places that text after the frame's update, so the hole is read at the draw); what the page read of the game while it
drew is read again right before its view (`PageInput::Prepare`), never a frame early in the update.
INVENTORY (`pages\dealers\inventory_*`, its reads and actions `core\game\screens\inventory_*`) is the same, with three
differences: its frame's reads keep their clocks in frame time (`PageInput::Tick`, in place of the wheel's hook); the game's controls
it draws round (the jettison panel's slider and buttons, the number field, BEST PRICES' hidden button and blank label) are still
placed by its shell, nnpage.cpp, before the view, since the placing is the HUD module's; and its game list is an `atSend` list
(`GameList::atSend`): nothing given or placed at draw time, the rows' meshes given, placed and sent under the next UI pass only, the
view cutting its own holes from what that pass gave (`ViewIn::sent`); its jettison panel, a state of the page, is a list of one fixed row.
