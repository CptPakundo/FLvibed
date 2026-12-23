# Changelog

Newest version first. Numbers like #94 are the GitHub reports a change came from. For a shorter version, see the [release pages](https://github.com/CptPakundo/FLvibed/releases).

## 0.5.0 (23 Dec 2026)

The HUD has been rebuilt from scratch, and the dealers, map, menus and multiplayer pages now share its design. This version is made for HD Edition 0.8 and Freelancer 1.1.

FLvibed's own settings reset to the defaults once when you update. Your old files are kept next to the new ones as `<name>.before-0.5.0`. The game's options, key bindings, saves and your button layouts aren't touched. The uninstaller removes those backups too.

The new HUD flashes and flickers in fights. *Options > HUD > Hit effects* has a Soft setting that halves most of the flashes, and Off removes them and stops the blinking.

Most of the testing was done by a script with a simulated mouse, keyboard and controller, mainly on HD Edition 0.8 and more briefly on 1.1. A real controller was used only a little, and nobody has tried this version on a server or in exclusive fullscreen. "[check]" marks what hasn't been confirmed in a normal playthrough yet.

### HUD in flight
- Shield, hull, engine and power are on an arch at the bottom, around an outline of your own ship.
- The objective is at the top left, your target at the top right, the target list at the bottom left and your weapons at the bottom right. Panels stay in place when they open and close.
- The HUD fades out in calm flight and comes back when something happens. You can keep it on all the time, and switch off any part of it.
- Your target's name, distance, shield and hull are shown above the target itself. If it's off the screen, an arrow points to it.
- The target list uses the game's own order, so Next Target moves down the list you see. It also lists the allies who are fighting your enemies.
- A threat scope opens above the list when somebody is after you. It shows where they are and if they're getting closer.
- A line of light in space leads to your waypoint or the mission's objective. If you turn it off, you get an arrow.
- If you have to protect a ship, its name and hull are shown while it's in danger.
- Hostile targets are marked with wedges and friendly ones with arcs, so you don't have to tell them apart by color. The marks flash when that ship shoots at you.
- Each weapon has a ring that fills up while it reloads. So do mines and countermeasures.
- The cargo scan is a panel at the side, and you can keep flying while you read it (#64).
- The HUD takes its colors and shapes from the maker of your ship, and from the owner of the base when you're docked. You can also pick one look for everything.
- There's a dark mode, two colorblind modes and a setting for how much it glows.
- Enemy names are readable over planets, panels stay dark in front of bright clouds, and the selected row has a gold edge. This looks the same with every renderer.
- You can hide the whole HUD for screenshots. Subtitles stay on. [check]

### Bases, map and menus
- Rooms, dealers, the job board, news, repairs, the map, the Neural Net, the options and the menus all have the new design and one clean font (#51), and fade into each other.
- Dealers show the price of each item, what you'd have left, and arrows for better or worse than yours. The numbers are no longer repeated in the description (#40).
- When you buy or move a gun or shield, you choose the hardpoint and see what it replaces. [check]
- The map lists the bases you know, with their faction and what they think of you, and you can sort the list (#60). Waypoints can be set and removed with the mouse, the keyboard or the controller.
- New Game asks how you want to play, where to start and how difficult it should be (#53).
- The server list (with a filter, #54), characters, players, groups, chat and trading have new pages. [check: nobody has used them on a server yet]
- The story's tutorials name the keys you have bound, or your controller's buttons, and change when you switch between the two. English only. [check]
- The new HUD can show Cyrillic, Greek, Central European, Chinese, Japanese and Korean text. Bold, underlined and colored words in the game's texts are kept.
- Windows from other mods get the new design if they're made from the game's own controls. [check: tried with a test window only]

### Speech and chat
- Whoever is talking to you is shown at the top with their portrait. The panel fades in and out, and when the speaker changes, the old one fades out first.
- Neural Net messages appear in the panel at the top left, in the same style as the rest (#88).
- The side chat scrolls, has larger text and also works on bases. In multiplayer it shows what players and the server write. [check: not on a server]
- Pausing the game pauses the voice as well, and it picks up where it left off.
- The game's key for repeating the objective works with the new HUD, and the objective also comes back by itself every three minutes. [check]
- Written chat has the new design. Tab changes who the message goes to, and with a controller you get an on-screen keyboard. [check: not on a server]

### Controller
- Holding LB gives you a second set of buttons in place of the action wheel (#66), for scanning, hailing, the cockpit view, your target's parts, the autopilot, weapon groups and more. The original HUD still has the wheel.
- You can step through a target's engines, turrets and wings, in the game's own order.
- You can change what each button does and save up to three layouts. [check: not with a real controller]
- Prompts show the buttons of your own pad, in one size everywhere.
- There's a button for the cockpit view. [check: the one in the Ace layout]
- Turning a PlayStation or Switch pad like a wheel rolls the ship. This is on by default. You can also assign rolling to buttons or keys.
- The 2026 Steam Controller can be read directly, including its back buttons and gyro. This is off by default.
- The on-screen keyboard and the weapon group editor have the new design. [check: not with a real controller]
- The Assisted button layout is gone (New Game's Assisted mode is still there). The autopilot's "What it does" setting does the same job with any layout. [check]

### Autopilot
- You can let it fly and shoot, only fly, or only shoot.
- Ctrl+K, or X in the target list, makes it attack, escort, dock with or fly to whatever you selected.
- The time left to a dock, a lane or a jump is more accurate, and there's a countdown while you wait in a docking queue (#96). Some docks are still off by a few seconds.
- An optional turret helper fires the guns that can't reach where you're aiming. [check]

### Camera, display and options
- The chase camera reacts to turns, boost, hits and jumps while your aim stays steady. You can set it to full, calm or off. It also keeps your whole ship in view.
- The field of view can be set from 60 to 120 degrees.
- The choices from HD Edition's installer are now options in the game: startup movies, renderer, fullscreen, windowed or borderless, anti-aliasing, draw distances, level limits, pilot voices and more. After a change of renderer or display mode the game asks if the picture is right, and goes back if you don't answer. None of the game's files are changed. [check: not every choice was seen working]
- The warning about flashing effects is also shown once to players who update. [check]

### Original HUD
- Prompts, warnings and subtitles no longer cover its panels, the map or the autopilot's goals.
- The autopilot's button lights up while it's flying, and a line below says what it's doing and how to take over.
- The action wheel can now step to the target's next part and switch to the cockpit view.
- With a controller, the selection stays where you left it, a save name you typed isn't lost, and B means no when you're asked if you want to quit.
- Options that have no effect on this HUD are grayed out and say why.

### Freelancer 1.1 without HD Edition
- A widescreen monitor shows more at the sides. Before, the top and bottom were cut off.
- Flying past the coordinates of a waypoint no longer counts as reaching it when the waypoint is in a different system.
- Clicking a dealer too early no longer opens the window at the wrong moment or in the wrong room.
- The item card no longer shows the wrong item after a list changes.
- Text no longer overlaps in the inventory and status windows, and "Window text size" works.

### Fixed
- The map's legend no longer covers the layers (#94). The influence colors load about nine times faster and are kept while you play (#95).
- Crashes next to graphics overlays and similar programs, with four kinds of damaged mod files, and with a save whose ship isn't installed.
- After a question with YES, NO and LATER, pressing OK in the next box could count as YES, and even drop your cargo. This bug is in the original game.
- With a controller, those questions now use A for yes, X for no and B for later. B used to be a final no.
- Choosing something in an open panel no longer drops mines or fires missiles.
- The autopilot no longer stops when you start it from a Neural Net window, it turns toward a point when you play with a controller, and it watches the hull of ships that a mission needs alive.
- GOTO is only offered when the game accepts it.
- In the options, the row you press stays where it is. Before, a second press could change a different setting.
- Dates and times in the save list are no longer cut off.
- Dealers and docked pages work with the mouse on 4:3 and 5:4 screens.
- Movie subtitles stay in sync with the movie, and 70 words now light up at the right moment.
- Speedrun splits no longer miss an objective that a mission replaces right away (missions 4, 10 and 12). [check]
- HD Edition's key for hiding the HUD works with the new one [check], items no longer say NEEDS LEVEL with "Remove level requirements", and the "Original, DirectX 8" renderer keeps the display mode you chose in the setup.
- No more hitch at the first hit or when you enter a new system, and no dark frame around loading screens.

### Known problems
- The new Steam Controller, the gyro and the back buttons have only been tried with simulated pads.
- The countdown at some docks is off by a few seconds.
- RTL languages aren't officially supported yet. The on-screen keyboard only has Western letters.
- Windows that a mod draws entirely by itself keep their own look.
- With the HUD on Large and the threat scope open, the target list may only have room for three ships and a heading for the allies.

<details>
<summary>Smaller changes</summary>

- Prompts use the same words everywhere: NAVIGATE for the D-pad, SELECT and DESELECT, CHANGE ROOM, QUANTITY, SWITCH TAB. CANCEL CRUISE keeps its HOLD.
- Long questions scroll, and a button you were already holding doesn't close them. You can drag the scroll bar of a long list and the bars of settings with the mouse.
- The camera at the dealers moves between views without cutting. BUY is gray for a ship you can't have, and a mounted gun says UNMOUNT. The ship dealer's fifth tab says COMM on narrow screens too.
- Trading in multiplayer happens in a window while you keep flying, and shows both offers and what the other player changed. Invitations appear as a notice. [check: not on a server]
- The map stays full-screen when you switch HUDs in flight.
- All rows that a mod adds to the pause menu are shown, and you can type with HD Edition's "Cyrillic font and chat" switched on.
- With a controller, menus start on their first choice, opening the inventory doesn't drop a mine, and a button pressed in a window doesn't carry over when it closes.
- Prompts no longer disappear in a fight when a subtitle is at the bottom.
- "What it does" replaces the autopilot's "Fire the guns". It only treats a lane ride as interrupted when the game says so.
- The shield effect and the automatic shield batteries go by the weapon that hits you.
- On the original HUD, the FORMATION label no longer gets stuck after you switch to it, text has the game's own size, and hiding the HUD also hides the target's picture. News, jobs and dealers open on the row the game has selected.
- If the new HD Edition options replace settings you had, your values are taken over.

</details>

<details>
<summary>For modders and server hosts</summary>

- The setup adds FLvibed to the game's own plugin list (`EXE\FL_DevOnlyLibs.ini`) and keeps its first line in `dacom.ini`, so it still loads when a mod brings its own `dacom.ini`. To remove FLvibed by hand, take the line out of both files.
- The HUD's experimental Focus layout is gone.
- `chat_layout` replaces `chat_layout_narrow` and `chat_layout_wide` in `FLSubtitles.ini`.
- The log for bug reports hides your folder names (`<game>`, `%USERPROFILE%`). It lists FLvibed's version, the game's exe, Windows or Wine, other plugins, changed settings, the display size, the start time and memory.
- Mounting, jettisoning and buying a ship use the game's own code directly in single player. [check]
- On a server, the new dealer pages send the same requests as the game's window. [check: not on a server]
- HD Edition 0.7.1 still loads FLvibed but isn't tested any more.
- "Show all settings" has a few more looks: weapon energy as a third bar on the arch, the speaker as a hologram, the target's health as rings.

</details>

## 0.4.8 (15 Nov 2026)
Who operates where on the map, NPC ship icons drawn from the ships' own models, and two HUD 2 fixes (the map's cursor in flight, room scenes). How each change was checked: that version's release notes on GitHub.

Release files (from its release notes; the notes themselves: in git as docs/RELEASE_0.4.8.md before 25 Nov 2026):
- `FLvibed.dll`, from commit 2555f02c: SHA-256 a4592cd1c45b414aaf2b223d186a22dafaebcdd03e433c680ae797c2d901db1d, 6,681,600 bytes
- `FLvibed-0.4.8.zip`: SHA-256 fbe2550001f572cf5bc0204d4b5cf8285bbd1ece8fe016fe917b10fcec47a3da, 4,560,802 bytes (the DLL inside it is that file)
- `FLvibed-0.4.8-Setup.exe`: SHA-256 7f3a4dafdaadb515cbb1a0dab3326000d762e430d14adb6f8800d5de36d91571, 15,558,656 bytes; the setup test all passed

### Added

- **Influence on the map's ALL (HUD 2, #61):** on the political layer, ALL now shows who operates where as hex cells laid over the zones, each coloured by the faction that flies there. The cells come from a simulation of the game's own spawning, run on the data of your installed game, so they follow a mod's factions, zones and encounters. A zone shared by friendly and hostile ships is no longer one blurred patch, and the game's white fill of the neutral zones no longer hides the friendly and hostile ones.
- **NPC ship icons from each ship's own model, and rank marks (HUD 2, #84, #85):** the icon of another ship on the target panel, the contact list and the target card is drawn from that ship's own model, and the rank icons carry tier marks beside the rank word.

### Fixed

- **The map's cursor no longer vanishes in flight (HUD 2, #91):** the arrow stayed on the map instead of disappearing at the edge of the map window while flying.
- **Bar conversations and room scenes show only the subtitles (HUD 2, #12, #92):** like cutscenes, a conversation in a bar or a scene in a room no longer shows the chat log beside the subtitles.
## 0.4.7 (15 Nov 2026)
Bug fixes since 0.4.6 (issues 12, 87, 92 and 93 among them), raw mouse input, a calmer classic HUD, and a new page framework underneath HUD 2 that moves all its docked pages onto one
base with no change in how they look or act. How each fix was checked: that version's release notes on GitHub.

Release files (from its release notes; the notes themselves: in git as docs/RELEASE_0.4.7.md before 25 Nov 2026):
- `FLvibed.dll`, from commit 7b27dfbc: SHA-256 98ebb93c5741cb42e0aec97cb02aa86bc263f7bf4d5bc439a63993c88a6f3bab, 6,526,464 bytes
- `FLvibed-0.4.7.zip`: SHA-256 83ab452b45cbcc53bda60bf2770b6a07b8e657933ac6414b32ab299f4ce786b2, 4,479,187 bytes (the DLL inside it is that file)
- `FLvibed-0.4.7-Setup.exe`: SHA-256 f0ec180e926f0c0d058e5beb5e34aca1a3e05b2ba65d51d21774e58d2b72afd9, 15,558,656 bytes; the setup test passed (install, reinstall, uninstall, a hand-written line, a broken dacom.ini)

### Fixed

- **The pad's X deletes a save in the load and save list:** X now enables DELETE there; the game's own "DELETE THIS SAVE?" box still asks before anything goes.

- **HUD 2's load and save lists fit their panel:** they show only the rows that fit (15 at 1280x800, 19 at 4K) instead of drawing rows below the panel; scrolling reaches every save. The classic HUD keeps its 20 rows.

- **The equipment dealer's prices on your side no longer vanish while you scroll (HUD 2):** a row of your ship's list could show no sell price once it scrolled into view. Every row now shows its price, the game's own number. (#93)

- **The controller's D-pad stays inside a confirm question:** on "quit to the main menu?" and on the delete-a-save question, up and down walked the focus off the two answers onto the pause menu or screen behind the question. The D-pad now moves only between the question's answers.

- **No stray hover box on HUD 2's full-screen pages:** with the mouse resting on STATUS (on the REPUTATION heading, say) a box such as "FRIENDLY" could stand under a faction row: the help of the game's own screen hidden under the page. The game's hover help no longer shows while a HUD 2 page stands; the help of HUD 2's own words stays.

- **The maneuver key's name stays the same from start to start:** the first key of the keyboard and mouse maneuver row could read ";" at one start and "~" at the next on a PC with two keyboard layouts installed, which moved the lists beside it by a few pixels. The keys are now named by the default keyboard layout.

- **Only the subtitles in a cutscene (#12, #92):** with HUD 2, a launch, a docking or a mission's scene no longer shows the chat
  log beside the subtitles: neither the game's own chat window (it came back during a launch from a loaded game) nor HUD 2's side
  chat. The lines still go into the chat's history.
- **No radio line over the death page:** a comm line that was showing when your ship blew up no longer stays over the death page's
  buttons; the screen after your death starts clear.
- **A controller button and a mouse button held together no longer slow the game:** holding, say, the afterburner trigger on the
  controller and the left mouse button switched between controller and mouse every frame and slowed the game to a crawl. Only a
  new press or move now switches the device in use; one held down never does.
- **The loot and payout card waits for room in HUD 2:** when a button prompt holds the bottom-left corner and nothing else is
  free, the card no longer climbs above the side chat to mid-screen; it waits, and its few seconds start only once it shows. A
  prompt that has faded out (prompts shown on change) does not keep the card waiting; when it returns it takes the corner back and
  the card waits. With a prompt in that corner, the first prompt stands there and the second beside the ship panel, so they read
  left to right in order.
- **View closes a Neural Net window pressed right away:** on the pad, View pressed while the map was still sliding open at a base,
  or in the first moment after a window (STATUS, say) opened in space, left the window open or switched to the map. Both now close
  it, with or without HUD 2.
- **A long item name's price stays under it:** with the game's dealer windows in HUD 2's skin, a row whose name scrolls had its
  price drawn over the name; the price now stands at the row's foot.
- **No radio card over the options page:** with HUD 2, a radio card no longer draws over the FLVIBED options page; it waits until
  the page closes.
- **A refused job keeps its reason on screen:** at HUD 2's job board, "You already have a mission..." stays shown, as on the
  classic board, instead of vanishing when the first job is chosen again.
- **Switching to the classic HUD at a dealer:** switching to the classic HUD while one of HUD 2's dealer, ship dealer, job board,
  news or BEST PRICES pages stood no longer leaves the game's own window off screen or its title, buttons and text broken, and long
  item names are no longer left blank.
- **A screen mode change works with the HUD module off:** with `hud = 0`, Alt+Enter or a new resolution could leave the game unable
  to reset its screen with the picture frozen. FLvibed now releases its drawing state before every reset.
- **The pad keeps steering after a Neural Net window with the HUD module off:** with `hud = 0`, a bumper pressed in flight while a
  window slid open could leave the ship deaf to both sticks for the session. It steers again, and the stepped-to tab opens.
- **HUD 2's panels fit their text at every HUD size:** the target card, contact list, ship panel and loadout panel are measured in
  HUD 2's own size, so at a HUD size other than the default, or at 1280x800, they no longer come out a few pixels too narrow or wide
  (at 1280x800 they move by 5 to 22 pixels).
- **HUD 2's context prompts find another place before one is dropped:** a prompt with no room beside the bottom panels (the second
  tractor or travel prompt at 1280x800, say) takes the bottom-left corner below the comm messages, or a row above the bottom panels
  while the ship panel shows; it is left out only when neither has room.
- **The Linux script runs straight from the zip:** `flvibed-linux.sh` keeps its execute permission; the steps say `bash flvibed-linux.sh`.
- **No speaker's head through a Neural Net page (#89):** a comm's animated head no longer shows through INVENTORY's icons or other pages
  in space; with subtitles on, the speaker's name and line still show.
- **Every prompt of a HUD 2 page shows:** on the pad, pages with more than five prompts (the commodity trader with a quantity
  slider, the ship dealer's final stage, INVENTORY with a gun selected, and others) no longer cut the last ones, B CLOSE among
  them. It was in 0.4.6.
- **Goal panel buttons on the classic HUD:** on the classic HUD with the pad, the goal panel's buttons (TAB, DO NOW, QUEUE, DO NEXT /
  CHANGE, VALUE, CLOSE) stand in the panel's own foot as glyphs and words, wrapped when the width is short; HUD 2 and the keyboard
  are unchanged here (the keyboard's foot is the next entry).
- **The goal panel shows its keyboard and mouse keys:** with the keyboard and mouse, the panel's foot lists its keys: TAB, DO NOW (ENTER) and, under CLOSE, the panel's own keys, SHIFT plus the autopilot key and SHIFT+CLICK on the autopilot button, which were shown nowhere before (SHIFT plus the key is left out when the game's own command holds that key). The foot wraps onto a second line when the width is short.

- **INFO's bold lines are bold:** in HUD 2's INFO page, the game's bold runs (headings in a card) show a synthetic emphasis over the
  already bold body text.
- **The arrow keys answer HUD 2's quit and confirm boxes:** on QUIT TO THE MAIN MENU?, EXIT FREELANCER? and the other two-answer
  boxes, the arrow keys move the highlight between the answers and Enter takes the highlighted one; Escape cancels as before.

### New

- **Raw mouse input, on by default:** the game's mouse moved its cursor further per inch the faster the mouse moved (also without
  FLVIBED). FLVIBED now gives the game the mouse's own raw movement, so the cursor travels the same distance for the same hand
  movement at any speed; Windows' pointer acceleration no longer reaches the game, and the game's mouse sensitivity still sets the
  scale. A tablet, remote desktop or a virtual machine's mouse keeps the game's own. It works with any of FLVIBED's modules on or
  off. To turn it off: MORE > SYSTEM > **Raw mouse input** on the options page (with Show all settings), or `mouse_raw = 0` in
  `FLController.ini`.
- **The loot notice says when a take filled you up:** with HUD 2, `SHIELD BATTERY x7 · FULL`, `JAVELIN MISSILE x7 · FULL`, `WATER x12 · FULL`,
  counted as the game counts (shield batteries and nanobots against the ship's limit, each missile, mine and countermeasure kind against
  its own, everything else against the room left in the hold). An item with no room and no limit never says FULL; a press that takes
  nothing leaves the card as it was. A line too long for the room wraps onto a second line. (issue 87)
- **INFO is HUD 2's own page:** the Neural Net's INFO page lays out the game's text itself in HUD 2's style (the target's card, the
  zone, or the base and its market) and the game's window no longer shows behind it. The text scrolls with the wheel, the D-pad and
  the right stick, and follows a new target while open. D-pad SCROLL is offered only when the text is longer than the page. A
  base's lists (ships, equipment, commodities) stand under their headings at one indent, with prices in a right-hand column. The
  classic HUD's INFO window is unchanged.
- **A crash leaves a note:** when the game closes by itself because of a fault, FLvibed first writes `FLvibed_crash.log` in the
  game's EXE folder: where the fault happened, in a few lines a bug report can carry. Nothing changes while the game runs.

### Changed

- **The idle cursor has its own switch:** HUD > CUES AND TEXT > **Hide the idle cursor** (`idle_cursor`, on by default) turns off
  the mouse cursor hiding after 3 seconds in calm flight, also with HUD 2 disabled, where the only switch was a greyed HUD 2 row.
  On the game's own HUD, HUD in calm flight no longer decides it; with HUD 2 the cursor still hides only while that row is Fades.
- **No mouse hook for a controller mapper by default:** while FLVIBED reads a PlayStation or Switch controller itself, it still
  drops the keys a controller mapper sends for that controller, but it no longer installs a system-wide mouse hook to drop the
  mapper's mouse movement too: nothing needs that hook unless a mapper also sends mouse input for the controller, so there is one
  hook less in Windows' mouse chain. `pad_mapper_mouse = 1` in `FLController.ini` brings the mouse hook back.
- **HUD 2 is on or off, the same on every device:** the HUD 2 row is ENABLED or DISABLED; ON THE PAD is gone, and nothing switches
  between HUD 2 and the game's HUD when you change between the pad and keyboard and mouse. A file with `hud_style = 1` now starts with
  HUD 2 on both and the next save writes 2; to keep the game's own HUD, set HUD 2 to DISABLED (`hud_style 0`).
- **HUD 2 always comes with its look over the menus and dealer pages:** the settings Menus and rooms look CLASSIC (`ui_style 0`),
  Dealers and job board as pages off (`base_pages 0`) and the hidden `skin_native` are gone; a file that holds one now gets HUD 2's
  look and pages. For the game's own menus, rooms and dealer windows, set HUD 2 to DISABLED.
- **Turning HUD 2 off on the options page turns off HUD 2 only:** HUD 2: DISABLED gives the game's HUD at once and leaves the HUD
  module running, so the rows of CUES AND TEXT keep working on the classic HUD (before, it also turned the module off from the next
  start). The module has its own row, HUD module (Show all), now in CUES AND TEXT. If you turned HUD 2 off with an earlier version,
  your file still has the HUD module off; that stays (classic HUD, no cues) until you turn the HUD module row or HUD 2 on.
- **The classic HUD starts without FLvibed's hit effects and crosshair pulses:** the screen-edge hit effects and the ring pulses
  at the crosshair are off on the classic HUD unless you turn on **Cues on the classic HUD** (`classic_cues`) on the HUD tab; Window
  text size AUTOMATIC keeps the game's own text size there (it was larger on a handheld). A file from before keeps its values. The cue
  rows and the text size now sit in one section, CUES AND TEXT, that works with either HUD.
- **The classic HUD keeps the game's name card in rooms with keyboard and mouse:** the grey name card over a character in a bar or
  room stands where the game puts it. With the pad it still moves beside the character, clear of the prompts.
- **The classic HUD shows the game's tooltips in flight with keyboard and mouse:** a HUD button's tooltip and description box show as
  the game shows them, also when the mouse rests on the button (they were hidden unless the mouse moved in the last 3 seconds). With
  the pad, and with HUD 2, that rule stays.
- **The idle mouse cursor hides on the classic HUD too:** with **Hide the idle cursor** on, keyboard and mouse, the cursor hides after 3 seconds
  without movement in free flight, as with HUD 2.
- **The job board, the news and INVENTORY stand on the new page framework:** with the repair, dealer, ship dealer, BEST PRICES, LOG, death-page and STATUS pages already there, HUD 2's last Neural Net and base pages now run on the same base. Nothing changes in how they look or act; the checks that compare them field by field with the old pages found no difference.

- **A switch to the classic HUD during a load is classic at once:** the game's own loading screen shows from that moment and the game
  arrives on the classic HUD. A switch to HUD 2 during a load takes effect after it.
- **The test tools' channel is closed in a player's game:** the two shared-memory channels the project's test tools use open only when
  the game is started with `FLVIBED_TEST=1`, so no other program can drive your game through them.
- **Six settings get a row on the options page** (with Show all settings): Aim assist strength and Slowdown on target (reticle aim only, greyed while aim is Gimbal), Weapon group cue (now with an off switch), Hull damage pattern (none, plates or hexagons), Autopilot on servers (off, travel only or everything, for servers that say nothing about FLvibed; a server's own word wins) and Leave loot worth less than (0 to 10,000 credits). Before, each was set only in the ini files; defaults are unchanged.
- **The options page shows only real rows:** Show all settings no longer adds the raw list of about 170 internal keys; it adds the
  page's less used rows. Those keys still work in the ini files (`docs/data/SETTINGS.md` lists them), and MORE still says when one differs.

## 0.4.6 (11 Nov 2026)
A sweep over the players' reports: the two critical bugs first, then the other bugs, then the smaller requests. Playtesting and reports: **Shockwave** ([Shockwave508](https://github.com/Shockwave508)); every numbered issue below is one of those reports.
How each fix was found and checked: that version's release notes on GitHub.

### The two critical fixes

- **No mounting in flight:** the Neural Net inventory let you take a weapon off, or put one on, in the middle of space. MOUNT and UNMOUNT work only while docked now, as in the game's own window; JETTISON is as before. (issue 79)

- **The Intro option is gone:** the options page's Intro picker did nothing on a default HD Edition install, and on a Steam Deck its 2003 choice left the game on a black screen at every start. The intro is HD Edition's own choice again: the one its installer set up plays, with its subtitles, and an old `movie_intro` line in `FLSubtitles.ini` is ignored. The Feature Tour's row about the Bonus DVD intro went with it. (issue 80)

### Fixed

- **Nothing draws over the weapons display:** a target's name and meters could draw across the weapons and the consumables, and after a fight a long TRACTOR prompt could run across them. The panels stay clear now: the prompts stop beside the consumables and wrap, and a target's name and other ships' marks keep off the panels, the prompts and the subtitles. A target's name also no longer jumps above its ship in the gaps under the target card and between the two prompt groups. (issues 77, 78)

- **Radio chatter no longer covers prompts:** a chatter card at the lower left could cover a prompt such as TRACTOR ALL, TARGET AHEAD or CRUISE. The prompts, a target's name and other ships' marks keep clear of the chatter's cards now.

- **Clean switches between Neural Net tabs:** stepping from one tab to the next flashed the room bar, the Neural Net box and the game's old window art for about a second, and in space the reticle's ring for half a second. The page's cover now stays up and clean until the next page draws, its columns appear with its text at their final width, and no window title or mouse arrow flashes as a page opens. (issue 62)

- **Nothing reaches the room between two tabs:** while the next page loaded, the pad's prompt lane showed the room's prompts, and A could click the room behind. Only B CLOSE shows now, the bumpers keep switching tabs, and opening the Neural Net from flight takes the flight HUD away at once.

- **Mission comms in the chat only:** with Comms off and "Dialogue also in the chat window" on, mission lines vanished altogether. They appear in the lower-left chat now, as that setting says, and switched-off story, bar and Neural Net lines do the same. The Comms option's help says how to set this up (Show all settings under MORE, then both rows on the SUBTITLES tab). (issue 83)

- **Every item's icon on the inventory and at the equipment dealer:** since the lists follow the ship's hardpoints, some of your own items showed no icon until you scrolled to the right spot. Every row with an item shows its icon now, at any scroll position, docked and in flight. (issue 58)

- **Total Time counts:** STATUS showed the play time of the moment the tab opened. It ticks on while the page is open now. (issue 73)

### New

- **Payouts and loot show briefly on the flight HUD:** nothing on HUD 2 showed money coming in or what the tractor had pulled in. A small card at the lower left now shows a mission's payout in space (CREDITS $516,000 +$16,000) or the loot taken in (DRAIL x2, up to four kinds, then +1 MORE) with CARGO 12 / 45. It fades four seconds after the last arrival, and nothing else about credits or the hold stays on the HUD; docked purchases, sales and loads never show it. (issues 70, 69)

- **Cargo demands in HUD 2's look:** a pirate's or the police's demand to drop cargo came in the game's old window, and the flight HUD vanished for as long as it stood, while you could be under fire. It is HUD 2's dialog now, with the ship's name, the game's words and DROP CARGO / CANCEL (on a pad A drops, B cancels, shown in the flight HUD's prompt lanes), and the flight HUD stays up and live under it. The window's X is gone, since CANCEL does the same; as before the game does not pause and the demand closes by itself after 20 seconds. (issue 76)

- **Hover help in HUD 2's look:** with the mouse or the left stick's cursor, the hints for the room bar and the Neural Net box sat under HUD 2's top strip, and a word showed the hint of a hidden button under it, or none. Each of HUD 2's words now shows its own hint under it, and the hints in the pause menu and the windows take the same look. (issue 71)

- **Map names in HUD 2's look:** hovering a place on the map showed the game's old box, away from the place. It is a HUD 2 name tag by the cursor now, clear of the title, the chips and the cards; nearby names step aside, and the hovered place's name does not show twice. (issue 75)

- **Locked items say where you stand:** a locked item's card showed only what it needs. It reads NEEDS LEVEL 10 · YOU: LEVEL 2 now (or the same for reputation), and the ship dealer says it under the deal rows. (issue 56)

### Changed

- **Subtitles in HUD 2's font everywhere:** story cutscenes, bar conversations and the intro movies used the game's 2003 font, and only flight used HUD 2's cleaner one. Every subtitle uses HUD 2's font by default now, for existing players too unless they had picked Segoe UI; it works with the HUD module off, and the options page's preview shows the chosen font. To change it: Options, MORE, Show all settings, then SUBTITLES, Font: GAME / SEGOE UI / HUD 2. (issue 82)

- **Credits in view on the inventory:** with a weapon of many stats selected, the credits stood under the button prompts. CREDITS and CARGO stand under the ship's name now, as on the docked screens; the row of cargo pips is gone, and a full hold shows its number in the warning colour. (issue 67)

### Changed for controllers

- **Rear View off the action wheel:** hold the right stick's click for the rear view, in every layout. The wheel's version stayed on until switched off; the stick's lasts while held. The nine remaining actions spread evenly round the wheel. (issue 65)

- **X tractors in every layout:** in the Assisted layout and while the autopilot flies, X opened the autopilot's goals. It tractors everything in reach now, as it already did in the Freelancer layout, so the Assisted layout has a tractor button at last; Autopilot Goals stays on the action wheel. (issue 65)

- **Coloured button outlines:** the ring around A, B, X and Y in a prompt was the same blue on every button. It takes the button's own colour now (green A, red B, blue X, yellow Y; the PlayStation and Nintendo prompts likewise), and dims with a greyed-out prompt. Steam's plain prompts, the bumpers, triggers, sticks and D-pad keep the common outline. (the maintainer's request)

### Smaller fixes

- **The map's Legend at the right size:** its swatches and ship icon were huge and the red box ran off the screen. They stand at the game's own size now, each word beside its swatch, and the swatches stay square on every screen shape; the Bases list's words moved up to where the game puts them. (issue 59)

- **The map's title lines up with the other tabs:** at HUD size Normal on a 16:10 screen, the system's name on MAP sat further left than the titles of the other tabs. (issue 74)

- **Map names stay off the cards:** zoomed in, place names drew over the objective and route card. A name that would cross a card, the title, the tabs, the CLOSE button or the lines at the foot moves to its mark's other side now, or hides while its mark stays, with mouse and pad alike. (issue 72)

- **No cut word on STATUS:** a piece of the window's own STATUS title showed cut at the top of the faction card.

- **No window edge above the text:** a piece of the game's window frame peeked out above the text on INFO and LOG. (issue 63)

- **No yellow mark between rooms:** a yellow highlight flashed at the top right in the fade from one docked room to the next. (issue 57)

- **Durability meters line up:** at the equipment dealer each row's meter took whatever room its words left. Every meter in a list has the same width now. (issue 55)

## 0.4.5.8 (8 Nov 2026; first released as 0.4.5 on 7 Nov)
HUD 2 game-wide: the Neural Net's windows as full screens, and the bases' windows (dealers, ship dealer, repair, job board, news, best prices) as HUD 2 pages. The entries marked "Refreshed the same day" and "Refreshed again" are fixes folded into the release after it first went out on 7 Nov.
Playtesting and bug reports: **Shockwave** ([Shockwave508](https://github.com/Shockwave508)) did most of the testing behind this release, on a Steam Deck; every "(Shockwave)" below is one of those reports.

- **Refreshed again: each new card costs a fraction of what it did (issue 68):** whenever a window's text changed (each STATUS step brings a new faction card), FLvibed rebuilt all 32 of the game's rich-text fonts twice and laid the text out twice at the same size - up to 6 ms per step on a desktop. It now rebuilds them only when the size really changes (once per window opening) and lays out once: about 0.03 ms per step, the card exactly as before.

- **Refreshed again: fast walks don't rebuild every card (issue 68):** on STATUS each step had the game build a new faction card and FLvibed lay its text out again (up to 6 ms on a desktop, far more on a Steam Deck), and on INVENTORY each step changed the game's selection and its card. The highlight still moves at once and a single tap's card follows at once; during fast taps, a hold or the stick the card catches up when you pause (0.1 s) or every quarter second. MOUNT, JETTISON and BEST PRICES always act on the row you see.

- **Refreshed again: faster holds (issue 68):** a held D-pad or stick on any page's list starts sooner and moves 20 rows a second (it was 12); the right stick scrolls cards 15 lines a second (10), and a held D-pad scrolls LOG and INFO faster too (Shockwave: "could be a little faster").

- **Refreshed again: a held D-pad keeps going on every Neural Net page (issue 68):** on INVENTORY and STATUS holding up or down did nothing and on LOG and INFO it scrolled one step (Shockwave); now each keeps going after a moment, to either end. On STATUS the right stick walks the factions too: it moved nothing there, and its SCROLL CARD prompt is gone.

- **Refreshed again: the Neural Net pages answer the D-pad at once again (issue 68):** since the death screen's page, LOG, INVENTORY, STATUS and INFO looked for the death screen's button by name several times a frame, which made scrolling sluggish and dropped presses (Shockwave). It is looked up once a frame now, and only while a Neural Net window is open.

- **Refreshed again: the death and mission-failed screen in HUD 2 (issue 50):** the log that comes up when you die or fail a mission kept the game's old window, with the Neural Net's tabs over it that led nowhere. It is a HUD 2 page now: the log in the middle, LOAD AUTOSAVE, MAIN MENU and LOAD GAME as HUD 2 buttons under it. On a controller A loads the autosave, X opens the load screen and Y goes to the main menu, shown in the prompts at the bottom (it was the D-pad's focus and A SELECT).

- **Refreshed again: every hardpoint keeps its place (issue 52):** on the inventory and the equipment dealer the EMPTY rows stood under everything you carry, so a slot moved down the list when you took its gun off. Each of your ship's hardpoints now has a fixed place in the ship's own order - its kinds as the ship's data lists them, each kind by slot number - showing what is mounted there or EMPTY; what is in your hold follows.

- **Refreshed again: BEST PRICES scrolls the whole list (Shockwave):** with more bases known than fit, the list moved down one step and then stuck both ways: the page pulled its window back to keep a row of air around the highlighted base. The D-pad now walks the highlighted base, as on every other list, and the window follows; the mouse wheel scrolls the whole list on BEST PRICES, the dealers and the Neural Net's lists.

- **Refreshed again: the Neural Net box comes back after the docked map:** opening the map docked and switching from it to another Neural Net tab left the LOG MAP INVENTORY STATUS INFO box at the top right missing in the rooms after (the docked map hides the room's icons while it stands, and that switch never gave them back).

- **Refreshed again: repair, the room's camera and the Neural Net on the pad, docked (Shockwave):** X opens the repair window in the equipment room and on a station's Deck (only the left stick's cursor reached it; the bar keeps X NEWS). Y is the equipment room's CHANGE VIEW (the Deck keeps Y LAUNCH, the bar Y JOB BOARD). View opens the Neural Net on its map from any docked room, dealer or board, and closes it again from a Neural Net window, as in flight; a View badge on the Neural Net's words (the LOG MAP INVENTORY STATUS INFO box, the Neural Net's tabs) says so on every docked screen (Shockwave, the maintainer).

- **Refreshed again: B backs out of BEST PRICES in space:** opened from a commodity in the inventory while flying, the best prices page took every button but View: no B, no D-pad, no sticks, and the Neural Net had to be closed whole (Shockwave). FLvibed did not count that window as a Neural Net window, so it read the screen as flight under the paused world. Now B goes back to the inventory, docked or in space, and the page's prompts show.

- **Refreshed again: the cruise meter flashes only when cruise breaks:** with the bigger bloom, the halo that breathed with the cruise arc flashed hard all through a normal cruise (Shockwave). Charging and cruising now glow quietly and steadily, a normal end just fades, and only a disruption blooms out, red and as big as a breaking shield or hull, before the arc runs down.

- **Refreshed again: one red for a meter that hits zero:** the shield bloomed out in its own blue when it failed. Now a shield, hull or cruise that is knocked to nothing flares out in the same red, on the ring and on the target's bars alike (the maintainer).

- **Refreshed again: one name card in rooms:** highlighting yourself or someone in a room with the D-pad, the game's own name card kept flickering back over HUD 2's (Shockwave). The game's card is hidden again just before each frame draws, so a card the game shows or moves during the frame never appears. The pad also stops re-entering a highlight the game still holds and keeps its hidden cursor still on the character.

- **Refreshed again: AMMO, not AMMU., at the equipment dealer:** the game's AMMUNITION was cut to its first four letters for the tab, which read as a word sheared off (Shockwave). The tab says AMMO now.

- **Refreshed again: the compare tag works with an empty hold:** on the inventory tab only the items in your hold compared with the tagged one, so with nothing in the hold tagging did nothing (Shockwave). Your other mounted items of the same kind compare with it too now, the card saying VS ITS NAME (TAGGED), on the inventory tab and at the equipment dealer.

- **Refreshed again: bars flash and bloom bigger:** the glow of a bar running low and the bloom of a bar that breaks (the ring's arcs, the target's bars) are wider and brighter; on a Steam Deck's screen the bloom went unseen (Shockwave, the maintainer). A bloom no longer waits out the first 1.6 seconds of flight.

- **Refreshed again: your shield says when it is down (issue 47):** after it fails the shield rebuilds while every hit goes to the hull, and the meter only looked low (Shockwave). Until the game brings it back, the shield's whole arc pulses slowly in its own blue, and SHIELDS / DOWN stands at the reticle's lower left, switching between blue and red as fast as the flash limit allows (2.9 Hz; steady red under FADES or NONE motion). The words stand clear of the shield's arc (the maintainer).

- **Refreshed again: the equipment dealer's rows of your ship read right again:** your items' rows printed their class twice, one over the other, and lost the green MOUNTED (Shockwave). MOUNTED is green again, the class stands at the row's right, and a tagged item says TAGGED TO COMPARE in the class's place.

- **Refreshed again: the inventory's ship whole (issue 46):** a long ship's nose ran out of INVENTORY's ship view in space (Shockwave's Anubis). The view's box is no wider than it is tall now, so a ship that fits across fits from nose to tail.

- **Refreshed again: the job board's text can be read on a pad (issue 45):** the right stick stepped the list, so a long job description could not be scrolled (Shockwave). Now, as at the dealers, D-pad left is the list (the stick and D-pad up / down step it) and D-pad right is the description, framed, where the stick and D-pad up / down scroll it - offered only when it is longer than its box. The news board works the same way.

- **Refreshed again: the compare tag on the inventory tab too (issue 44, Shockwave):** the same RS click (or the card's COMPARE THE OTHERS WITH THIS chip with the mouse) on a mounted item in INVENTORY tags it; the items in your hold compare with it, and the one tag serves both the inventory and the equipment dealer.

- **Refreshed again: choose what the store compares with (issue 44):** at the equipment dealer every gun on sale compared itself with the weakest gun of its kind you carry, so one gun stood for all (Shockwave). Click RS on one of your mounted items (or the mouse's COMPARE THE STORE WITH THIS chip on its card) and the store's items that could replace it compare with it, the card saying VS ITS NAME (TAGGED) and your row MOUNTED, TAGGED TO COMPARE; click again to untag.

- **Refreshed again: no objective banner between NeuroNet tabs (issue 43):** after accepting a mission, stepping through LOG / MAP / INVENTORY / STATUS / INFO showed the objective big on the screen with its sound at every step, docked and in flight (Shockwave). The game made its banner again in the frame between two windows; it now waits until you are back on the HUD, where it shows once as it always did.

- **Refreshed again: INFO's text clear of the prompts (issue 42):** a long description's last lines stood under the pad's prompts at 1280x800 (Shockwave); INFO's and LOG's text now ends above them.

- **Refreshed again: a room's pad prompts stay while you use them:** with the prompt bar on CONTEXTUAL (the default), a room showed its prompts for 3 seconds the first time you saw it, then never again (the maintainer). Now they show on entering a room and while you move or act there, and fade four seconds after the last of it, as the HUD's contextual rule. Back from a window the pad closed (the map), the room's highlight returns at once.

- **Refreshed again: the D-pad always finds the room's people:** after the left stick's cursor, the mouse, or a window had moved the cursor, the D-pad's character walk could leave the highlight on nothing or on something else, and people a camera move brought in were missing from it (the maintainer). Now a D-pad press snaps to the nearest person that way from where the cursor stands, the hidden cursor stays on the highlighted person so the game's own pick agrees with it, and the list follows who is on screen.

- **Refreshed again: the ship dealer on a pad: two sides, as the dealers (issue 41):** the stick scrolled the description and also sent the game a mouse wheel, which zoomed the 3D ship (Shockwave). Now D-pad left is the ship list, where the stick and D-pad up / down step the ships; D-pad right is the ship, framed with RS TURN: the stick turns it as a mouse drag does and D-pad up / down scroll its description. The triggers zoom it smoothly on either side (RT in, LT out; HDE's ship preview zoom, within its own limits). On HUD 2's pages the stick no longer sends a wheel. With a mouse, the wheel over the ship zooms it, anywhere else it scrolls the page and no longer reaches the ship.

- **Refreshed again: a station's dealers light their own word:** a station's trader and equipment dealer are rooms inside its deck to the game, so DECK stayed lit in them (Shockwave). The docked bar now lights TRADER or EQUIPMENT there.

- **Refreshed again: the mission briefing's title on the top line:** MISSION BRIEFING stood on the map's letter row; it now stands on the top line with the system's name and LAYERS (Shockwave).

- **Refreshed again: no window X on STATUS:** the game's close button of the faction card stood cut at the page's top right; it is gone (the page closes with its own CLOSE).

- **Refreshed the same day: NeuroNet pages fit 16:10 (Shockwave, Steam Deck):** the card of STATUS, INVENTORY, LOG and INFO now ends at the screen's right edge on any aspect ratio, so the list beside it gets the room. At 1280x800 the reputation list was a thin strip, the inventory's numbers ran into each other and INFO's faction names scrolled. STATUS puts what a standing means on its own line under it, and its bars no longer run under the HOSTILE / FRIENDLY words.

- **Refreshed the same day: a station's deck actions get their plate:** where the game centres a room's actions under the bar rather than under the current room (a station's DECK at the bar's left end), they stood as bare icons; now they are words on their plate like every room's (Shockwave).

- **Refreshed the same day: HUD 2 swaps in the same frame:** where a HUD 2 element replaces one of the game's, it now comes and goes in the frame the game's would. The target display and the missile card follow a new target or missile at once instead of up to 6 frames later; the flight HUD no longer draws 3 frames over a base, menu or docking scene, and the docked strip no longer comes 3 frames late; room words, the character card and a refusal's text follow a change at once; the chat window and the cruise-disrupted line come back in their frame; a newly opened window's text is placed at once instead of after up to 12 frames; a dealer's rows show as its slide ends.

- **Refreshed the same day: commands work under the NeuroNet pause:** with the world paused under the map or the inventory, a route set from the destination list (or the map's own Best Path) and a jettison were lost: the game's in-process server that answers them was paused too (Shockwave). Now the server takes such a request on a frame with no time in it, so the world stays frozen and the command goes through.

- **Refreshed the same day: the job board shows every job's difficulty:** DIFFICULTY n on each row, the game's own number from the job's text, so you can compare jobs without opening each one (Shockwave). A bar beside the rows shows when there are more jobs than fit.

- **Refreshed the same day: lists say when they are cut:** INFO's and LOG's lists (who flies here, places found, ships near, offices) show "8 OF 20" beside their title when the page has no room for all.

- **Refreshed the same day: dealers say what you lack, at a glance:** a row you cannot buy yet says NEEDS LEVEL n or NEEDS REP n% in amber, from the base's own market data, without selecting it (Shockwave). Ammo for a launcher you have mounted says FOR MOUNTED, on both sides (Shockwave). The side prompt shows only the direction that goes over: YOUR SHIP on the dealer's side, DEALER on yours.

- **Refreshed the same day: no more TRADE ROUTES in the inventory card:** the game's label for the commodity price list stood in the card's text in space; it is gone, and X (BEST PRICES) still opens the list.

- **Refreshed the same day: the mission briefing:** the game's CONTINUE no longer stands a second time at the map's foot, and the docked strip no longer runs under the map's title (Shockwave).

- **The living spec is now the Feature Tour:** the same page, its new name throughout the README and docs.

- **Refreshed the same day: a mission offer names its giver whole:** the name takes the header's room up to the title, and MISSION steps right for a long one, never into the X ("COORDINATOR WILLIAM CAM..." before).

- **Refreshed again: the NeuroNet pages with Larger window text off:** STATUS, INVENTORY and INFO showed the game's card at its own place, its title and X over the page, and STATUS lost its faction names (Shockwave, Steam Deck). The pages now place the card whatever that setting says.

- **Refreshed again: credits on dealers and traders:** the character card (credits, cargo) was gone on every dealer, trader and job page since the briefing fix; it shows again (Shockwave).

- **Refreshed again: the docked map without the game's icons:** the full-screen map, docked, showed the room bar's icons, the room's actions and the NeuroNet box's icons over it (Shockwave, the maintainer); they are hidden while it stands.

- **Refreshed again: the tutorial box fits its text:** at 1280x800's larger text, M01's tutorial boxes took a scroll bar; the box now grows to its text, its OK button and frame with it.

- **Dealer switches:** `base_pages` and `ui_style` now apply at a dealer's next opening, so switching them with a window open strands nothing, and `ui_style` 0 gives the game's dealer windows back.

- **LOG as a full screen:** title, MISSION and JOURNAL as tabs, a RIGHT NOW card with the live objective (only with one), the game's text in a reading column. Y shows the map.

- **Dealers as pages:** the commodity and equipment dealers are HUD 2 pages below the strip and room buttons: your ship left, the dealer's whole stock right, in the middle the selected item's 3D mesh, name, trade line, compare and description. The game's icons stand in the rows (five rows a list) and its own prices show; empty hardpoints are listed, FIREPOWER stands at the foot. Pad: D-pad item and side, hold A trades, Y max, LT / RT quantity, X filter, LS mount. Mouse: rows, BUY / - / + / MAX / MOUNT chips, a CLOSE chip, the wheel.

- **Ship dealer as a page:** offers with icons, deal rows (trade-in, costs you, credits after), the game's 3D ship in the middle, numbers against your ship and the description. Hold A or the chip buys; the final stage stays the game's.

- **Job board and news as pages:** a panel in the room with the room showing beside it. Rows carry the job's type (ASSASSINATE, KILL SHIPS ...), reward, faction and system, with the game's icon, picture and text. D-pad, hold A accepts, RS scrolls; mouse rows, ACCEPT JOB and CLOSE chips, the wheel.

- **Repair as a page:** every damaged item with its tick, icon, health bar and price, the total and the credits after it, and what the item in focus does. A ticks, X ticks all or none, a held Y repairs; the mouse ticks by a click on a row.

- **The ship dealer's final stage as a page:** what goes on the new ship, what goes to the dealer, and the deal in the middle: new ship, trade-in, sold, what you pay. BUY SHIP stands between the two lists on the D-pad, a held A buys, B goes back to the offers.

- **Best prices as a page:** the bases you know by highest price, with where to sell, where to buy and the profit on a full hold named beside them.

- **Jettison panel:** a real quantity bar. The triggers stay; the mouse has the wheel, a click on the bar and chips.

- **Docked inventory:** the middle column opens with the ship's numbers, where it stood blank.

- **Room bar and NeuroNet buttons as words:** docked, the rooms, the room's actions and LOG, MAP, INVENTORY, STATUS, INFO are word tabs in HUD 2's language, the current room underlined. LB / RB and every prompt stay. `ui_style` 0 keeps the game's icons.

- **Offers under a scene:** the mission offer, rumour and bribe take HUD 2's plate in a letterboxed scene too, and the giver's name no longer runs over a bribe's text.

- **Base pages by mouse:** rows and chips of the docked pages get their click area; a page's top now follows the strip, so a third line no longer loses CREDITS.

- **`base_pages`** (default 1): 0 brings back the game's windows with the skin. The bar and the launch pad are unchanged.

- **Inventory shows what is missing and what changes:** empty hardpoints are listed (A mounts the first hold item that fits), and the selected item is compared with what it would replace (guns, shields, thrusters, mines, countermeasures; green better, red worse). In space the selected mounted item pulses on the ship view.

- **INFO says more:** docked, the system, the base, what it offers, who keeps an office (factions in standing colours, with weight) and the job board's size. In space, who flies in the system with standing and share, found places with where gates lead and what bases offer, and the ships near.

- **A text only just too wide stands whole:** it no longer scrolls (Shockwave's "Anubis" at 1280x800).

- **INVENTORY as a full screen:** one list of every row of a filter (five rows show at a time, the list scrolls), the filters in the game's own names, the game's card on the right, cargo and credits under the list. A mounts, Y jettisons. In space the ship's own 3D view stands in the middle with the loadout totals (guns, hull and shield damage a second, energy draw, cargo, credits), every gun's row says what it does, and X on a commodity shows its best prices.

- **STATUS as a full screen:** rank, worth and the next level large, the other numbers as rows; every faction on one list with a bar and its standing in words. X filters, Y sorts, The focused faction's card stays up beside the list, with no press to open it, and shows its standing and how far hostile it is.

- **INFO as a full screen:** the target's or the system's card in a reading column.

- **LOG and INFO say where you are:** the system, zone or base, and what is near; INFO adds the ships near, by faction in the colour of their standing.

- **The map on keyboard and mouse:** the selection's card opens beside the click, and a right click sets a waypoint. The ship, waypoint and mission marks stay near the game's size at every zoom.

- **Prompts stay at the bottom:** under the NeuroNet tabs they take two rows before they ever become a column.

- **One more ask for a single item:** jettisoning a single item asks once more, by a press and never a hold.

- **The NeuroNet pauses the world:** in single player, in space, the world stops while a NeuroNet window is open and PAUSED shows. `nn_pause` 0 keeps the game going behind the windows. The autopilot keeps flying.

- **Nothing flies under a NeuroNet window:** keys and mouse fly and fire nothing while any NeuroNet window is open.

## 0.4.0 (7 Nov 2026)

The star map rebuilt, haptics on every pad, HUD 2's targeting display and meters reworked, and a simple mode for the options page.
First released 6 Nov, released again 7 Nov under the same number with everything from the star map down to the Linux line below it.

- **The star map, rebuilt:** it fills the whole screen on a dark ground, with HUD 2's labels, sector marks and a yellow route line. It zooms smoothly toward the cursor (triggers, mouse wheel, two fingers on a touchpad) from the whole system down to the sector, and past the widest zoom goes to Sirius. The right stick, a mouse drag or one finger on a touchpad moves it, also beside the destination list (`map_touchpad` turns the touchpad off), and the cursor pushed against the screen's edge carries the map on. Cards appear only with something to say: the route, the selection's name, faction and distance, and the layers on D-pad right.

- **Every button has a job on the map:** A selects, A again plots the route, replacing an old one. X adds a waypoint at the cursor, on the object if it points at one; hold X removes the one you point at, or clears them all. Y flies the route. D-pad left opens the destinations; D-pad up and down walk them with or without the list, the map centred on each. A click of the left stick finds your ship, from anywhere, Sirius too; a click of the right goes to Sirius and back. The prompts say what each press does at that moment, and only what does something is listed.

- **Selecting on the map:** every object selects, big bases included. With the mouse a selection stays while you travel to its card, and the hints on the map cover keyboard and mouse too.

- **The map keeps your discoveries:** the destinations list only places you have found, by the same test as the target menu's "Unknown Jump Gate". The route card names a trade lane only when you have found both its ends, otherwise it reads Trade Lane.

- **The ship waits while you read the map:** keys and mouse no longer fly or fire it under the map. The autopilot flies on.

- **NeuroNet tabs:** they stand at the top of the screen on every NeuroNet window, sliding in from the flight HUD's NEURAL NET. LB and RB pick a tab and open it once the presses stop, and the ship takes no pad input between windows.

- **Comm portrait clear of HUD 2:** with no subtitle panel holding it (subtitles or their module off, comms lines off, the portrait row off) it stood at the game's own place, under the nav. It now stands below the nav's text and follows it, with the speaker over the faction under it in HUD 2's text, unless the panel already names the speaker.

- **Main menu CONTINUE** wears the game's own caption: the same face, weight and shadow as NEW GAME and the rest, on a plate of the same height. The FLvibed version line and the save's name follow, and the name shows only while CONTINUE is highlighted.

- **The right-stick tap is reticle first:** a tap takes the object nearest the screen centre inside the reticle ring; taps within 3 s walk the enemies (nearest not yet taken); with nothing in the ring, the nearest enemy. The legend reads TARGET AHEAD / ENEMY (with a target: AHEAD / NEXT ENEMY).

- **The target marker** is four carets on the target's diagonals pointing in, in place of the single caret over the ship: solid for hostile, hollow for neutral, open for friendly.

- **The flight cursor** is four arcs that read as the game's ring, and a dot; over a ship four darts point in from the diagonals (solid, hollow or open by attitude). Firing pushes them in and bolds the ring, a target you cannot fire at shows a bar.

- **Autopilot goals panel:** sized to its setting names and never over the reticle ring; with HUD 2 on it wears HUD 2's look (glass plate, tab plates with the current one underlined in yellow, a yellow focus fill with a bar at its left edge).

- **Action wheel:** the right stick belongs to the wheel while it is open and until you let go after it closes: it no longer steers, moves the autopilot's crosshair or takes the autopilot back. Let go, it clears the pick, a safe retreat.

- **TRAVEL flies your waypoints in order.**

- **Dealers on a pad:** D-pad left is your side, right the dealer's, without a wrap. A name too wide at the smallest size scrolls in its row. The right stick goes through every item of a list, not only the view, and scrolls what the focus is on.

- **NeuroNet inventory on a pad:** Y jettisons, the triggers set how many.

- **DualSense and DualShock 4:** View is the touchpad's click, not Share. A, B or Menu skip the startup movies on any pad.

- **Haptics:** the boost sits on the left trigger alone, and the cruise charge builds from the inside out.

- **Death / mission-failed screen:** its three buttons sit at the foot of the taller log window, clear of the text.

- **Smaller fixes:** the game's LOADING no longer stands over HUD 2's and its bar reads again; the options page hosted in the game's Options window stays inside its frame; a target's white damage trail drains to the left; the flight cursor turns at the game's own rate.

- **Linux / Wine:** the release zip carries `flvibed-linux.sh` (install and uninstall into a Wine or Proton prefix; `haptics` sets the DualSense's card to Surround 4.0 with pactl), and the waveform haptics now start under Wine / Proton, finding the pad's speaker by name. Not yet tried on Linux itself.

- **Haptics, on every pad** (built, not yet felt on a pad): one engine fed by the game. A near-quiet bed from your engine's own numbers; hits, blasts and collisions
  from the side they came; guns by their rate and damage; missiles felt before they are seen; the cruise charge and its release, lanes ring by ring, jump gates
  and holes; radiation, nebulas and asteroids. Maximum strength is kept for the biggest moments. Everything else in the mix follows Rumble.

- **Adaptive Triggers on a DualSense:** gun power and the thruster gauge are pull weight that thins as they drain, vibration while you fire and on the afterburner,
  limp when empty, a wall when you cannot fire. A held trigger settles so it does not tire the finger. **Trigger effects:** FULL, LIGHT, OFF.

- **Impulse Triggers on Xbox One and Series pads** on USB or the dongle: the trigger motors pulse with your guns and from the side of a hit. Over Bluetooth, the two
  main motors only.

- **Waveform on a USB DualSense,** on by default, off under Show all settings (Motors): its grips driven as audio, the speaker set to four channels in the Sound panel. If it cannot start, the motors take over and the log says why.

- Show all settings has a strength for each of Ship and engine, Weapons, Hits and danger, Set pieces and Prompts. Steam Input is never needed for any of it.

- Autopilot: docking at a base beyond the game's dock range no longer stops at once. It flies into range, then docks (the original game and mods built on it allow 10 km, HD Edition 50 km).

- On the original game and on mods built on it, a pad strafe up or down no longer keeps sliding after the stick is let go.

- Beside a newer FLSharp, FLvibed no longer refuses two of its cursor addresses. A game with no startup movies keeps FLvibed's core lines in `FLController.log`.

- **HUD size:** one row, AUTOMATIC, SMALL, NORMAL, LARGE. Small is close to the game's own HUD, Large is what Steam Deck mode was, and Automatic reads the
  machine. A saved Steam Deck mode moves into it.

- **Windows fit what they hold:** the dealers', ship dealer's, job board's and offer's panels are now sized from the game's own controls as they stand: side-by-side panels end level, the infocard takes the room they leave, a short list shortens its panel and an edge travels instead of jumping. A text wider than its box steps down, the job lines no longer touch, and the job board, news and inventory stand centred. Every list row places its lines by its own frame, so a price no longer crosses it and a line alone stands in the middle. Text boxes end on a whole line, the log and info text start under their title's rule, and both windows use more of the screen. Dealers refuse in HUD 2's amber line, as the ship dealer does; the ship's refusal and trade-in stand in the centre panel and its panels start at their headings. The room bar's underline stands on the current room's button and no longer slides, no highlight flashes on the bar while a window opens, and a dealer's panels and prompts no longer open offset. The prompts keep to the column beside the infocard, with a stacked pill where one is too wide.

- The native HUD no longer shows for one frame when a load reaches space, and the NeuroNet box's art no longer stands under a window in flight.

- The flight HUD covers less: hold and credits leave it, the ship panel stands only in a fight or formation, the target card is narrower and shorter, the
  consumables are small dark cells with no plate, the escorts a slim plate. A fight shows two context prompts at most.

- **The bottom of the reticle** (GitHub issue 28): the energy meter drains to the middle, the throttle sits inside the ring and fills from the middle out, and
  the speed stands under the meter. Every ring arc has a thin dark edge, so it reads over a bright planet.

- The target card and the threat list read the same distance as the game's own label, to the surface.

- Keyboard and mouse: one lit chip with its key names the running maneuver, and the whole row reads in words while the mouse is on it. The target card's
  buttons read NEXT and CLEAR, and up to four hostiles are listed while no target is held.

- The Neural Net's lines no longer run off the screen's edge at 1280x800.

- **The targeting display:** HUD 2 replaces the game's bracket, label and bars. A new target opens as a small card beside the ship, then settles into marks
  the ship wears: the attitude by shape as well as colour, two bars, name and distance. Inside the ring they move to a seat beside the cue.

- **The weapon group cue** (GitHub issue 26): a row above the ring with your groups, then M and T. The selected group is yellow; a mark fills when your target
  is in the centre and in its reach; M or T glows under a tick while locked, shows a thin bar while reloading, and goes amber with a slash when it cannot fire.
  `group_cue` turns it off.

- **Failing bars:** a bar running low breathes in its own colour, faster as it falls, always under 3 Hz; a bar that breaks blooms. The HUD's motion has a row:
  `skin_motion`, full, fades or none.

- The flight HUD's label reads NEURAL NET, the game's own name for it.

- **One strip of words on every NeuroNet window:** LOG, MAP, INVENTORY, STATUS, INFO, with CHAT and GROUP in multiplayer, in place of the box's icons. The open
  one is yellow and underlined, and a click switches straight to a window, also during a slide. A CLOSE chip stands at the lane's right end on keyboard and
  mouse. The five windows share one scrim.

- **The nav map's frame comes off, and words replace its icons:** PHYSICAL, POLITICAL, PATROLS, MINING, BASES, LEGEND, MISSION, LABELS, SYSTEM, SIRIUS and what a
  selection offers, on the map's cards, each calling the game's own button. A button the game disables shows disabled.

- **The pad on the map has two zones:** the map itself and its layers' card (the D-pad walks every word, A presses, the left stick or B returns), so a press never means
  two things.

- **The pad reaches every NeuroNet window:** under HUD 2, LB and RB step the strip from any of them, wrapping. Only the map had a pad route until now. The log's
  MISSION and LOG move to the D-pad's left and right.

- Loot the tractor refuses says why, in the game's own words (GitHub issue 33): HUD 2's card, or the Neural Net line.

- An alert card no longer lies over another part of the HUD, at any HUD size, and its words stay on it (GitHub issue 35).

- Names with an apostrophe, a curly quote or an accented letter read right on the pad's screens, not with a question mark: Death's Hand in the weapon group window (GitHub issue 37).

- Names in capitals keep their accents as capitals: GRAFENWÖHR, GROSSGLOCKNER. Unproven: not seen in game yet (`tests\manual\apostrophe_game.md`).

- Autopilot: a mission ship whose name has an accent or apostrophe is found by its name, Tekagi's Transport and the Rheinland cruisers among them. Unproven: not seen in game yet (`tests\manual\apostrophe_game.md`).

- Radiation, a ship on your tail and multiplayer lag have homes in HUD 2 (GitHub issue 27): an amber line in the nav block with the game's own radiation art,
  a mark on the ring at the ship's bearing, one small word. The game's icons no longer draw over the target card, the map or the pause menu.

- **The options page has a simple mode:** five tabs by what they belong to (HUD, CONTROLLER, SUBTITLES, AUTOPILOT, MORE) and the settings most players
  need, with no scrolling on a Steam Deck at the Large size. Your settings stay exactly as they are. A hidden setting you changed comes back on its tab under
  YOU CHANGED, and **Show all settings** on MORE lists the rest. Each feature's switch is the first row of its tab, and off greys what stands under it; a
  switch that needs a restart says so on the row, in amber. The page's text now follows HUD size, and the description stands in the page, under the rows.

- **Page controls:** DEFAULT (X / D), CANCEL (Y / C) and CLOSE (B / Esc) carry their buttons, Q / E and LB / RB change the tab, and a held direction repeats
  after 0.4 s. Esc on the hosted page now goes back to the game's Options column instead of leaving the screen.

- **New rows:** Button hints and Hit effects, one word each over several settings, reading CUSTOM when you change a part of them; Window text size. Steering
  response is a word now (the number is under Show all settings), Stick dead zone reads in percent. A on Layout shows every button of that layout.

- **Disabling the Controller and Reset Everything now ask first,** with the safe answer focused. The rule that one of Subtitles and Controller stays on no longer
  refuses you: disable both and the subtitles simply stay hidden.

- **First start:** a fresh install meets one card over the main menu with HUD size, Subtitles, Hit effects and Held buttons; closing it is the skip. A player
  upgrading never sees it.

- HUD 2: the focused word on the pause menu, the job rows and the dealers' rows now reads in the bright text colour on its yellow block, so the row you are on is as legible as the rows around it.

- HUD 2: the quit, delete and exit questions and the game's error and please-wait boxes are one centred dialog that says what it does (the multiplayer prompt keeps the game's look): QUIT ANYWAY, KEEP PLAYING, DELETE, KEEP SAVE. B and Escape answer safely. An amber edge marks what can lose progress. Any other text keeps the game's own words.

- Pad: deleting a save is a press of X into the game's confirm, no longer a one-second hold.

- HUD 2: **CONTINUE** on the main menu: one press loads your latest save. The menu's buttons are floating chips, the front load screen's too.

- HUD 2: a new loading screen: a navy screen and, where the game gives it, where you are going, else LOADING; a bar only if the load runs past a second and a half.

- HUD 2: its own cursor, an arrow, a reticle and word bubbles for all 19 of the game's cursors; tooltips and popups in HUD 2's look.

- HUD 2: at 800 lines the names in the dealers' and inventory rows stand one size larger, the same size for a whole visit. Large keeps text by role in the windows. The log, status and info windows share one top line, left edge and dimmed backdrop, and INFO's plate ends at its text.

- Pad: a tap on the dealer's own BUY or SELL does the trade, as an alternative to the hold on the row; the prompt says which.

- Pad: a ship can be bought without a mouse (GitHub issue 34). The ship dealer's final stage opens on BUY SHIP: hold A, as for any purchase. On a row the hold is the game's TRANSFER, and LB / RB reach BUY SHIP from either list.

- Pad: a button still held from the screen before no longer counts on the new one: release it first.

- Pad: at the dealers a held A on a filter no longer trades the row selected behind it. The prompt reads SELECT there.

- HUD 2: the ship dealer's final stage sets its words on a plate, and the prompts keep off them.

- Subtitles: the fonts no longer rebuild every frame while a line and the Neural Net feed show together.

- HUD 2: **a long pilot name reads whole,** past the game's own 23 characters, where the game's data can finish it.

- HUD 2: the reticle goes with the rest of the HUD in a jump, a lane's entry and a dock's scene.

- HUD 2: close to the reticle, the target's bars and words stand centred on top of it, just over the ring when no weapon group row shows, over an alert that stands there. With the ring faded they stay with the target.

- HUD 2: the panels fit what they show, with even space around it: the target card, the ship panel, the loadout, the alert card and the contact rows. The consumables stand closer to the loadout.

- HUD 2: the prompts beside the bottom panels mirror each other on the centre where the room allows, and a row of pad prompts stands centred under the screen where its band is free.

- HUD 2: the reticle's bottom is now the boost meter, always there: yellow, emptying to the middle, breathing and blooming when it runs out as the hull does. The percentage stands beside BOOST.

- HUD 2: the cruise meter stands at the reticle's top, in cyan, only while cruise charges or runs. Its glow grows as it charges; running, it breathes at 1 Hz; turned off, it blooms out gently. Disrupted, it turns red, breathes fast and empties the moment cruise can charge again.

- HUD 2: the power meter moved inside the reticle's top.

- Dealers: the stats line up with their labels and lose their scroll bars; prices, classes and long names no longer run into each other or out of their rows; the FAIR / GOOD word gives way on a long name, the coloured mark stays. The quantity block rises into the slider's room when there is no slider.

- HUD 2: the prompts stand in a centred column balanced on the dealer's bottom panel, and bottom centre in rooms where the row has the room.

- The Neural Net log, help and status windows stand centred between the docked strip and the prompts.

- HUD 2: the on-target firing cursor turns again, as the game's does, at the rate of the game's data.

- Pad: HUD FADES / HUD ALWAYS on the action wheel, the options page's setting, live and saved.

- HUD 2: the target's bars and distance no longer vanish for good after a wide alert card has gone.

- Pad: a mapper's keys are dropped again on a PC that refuses a hook by DLL.

- HUD 2: a new alert card no longer lands on the one sliding out of its place. Under `skin_motion` Fades and None nothing on the HUD pulses or slides.

- Pad: a dealer's first row is no longer missed when the window is still sliding in.

- Pad: at the dealers the D-pad no longer stops on the room's bar, the NeuroNet's box behind the window or the description's scroll bar, and LB / RB bring the focus back from a filter when the other list is empty.

- Pad: at the dealers the right stick scrolls the list you are on, by the D-pad or the cursor, and no longer the other side's (GitHub issue 36).

- HUD 2: a window the skin cannot draw keeps the game's look until it closes, and one line says so. New rows: **Menu motion** (`skin_motion`) and `skin_native`, a list of windows that keep the game's look.

## 0.3.5rc (test build)

Native PlayStation and Switch pads, FLvibed split into a core and eight modules that can each be switched off, and many fixes.
A test build of 0.3.5: every change below, not yet through the full regression sweep and gate. Short checks only: unit tests, the module matrix, one start each of flight, a dock, a subtitle and a movie.

- **PlayStation and Switch pads work natively, with no setting and no mapper:** FLvibed reads them itself through SDL3, with the right button
  prompts, rumble and hot-plug, whether or not Steam Input or a mapper is running. Their output for that pad is ignored, so each press acts once: the
  Xbox-pad copy they present and, while you use the pad, the keys and mouse they send. A real Xbox pad beside it works too: the pad in your hands is the
  pad, with its prompts and rumble. To hand the pad to Steam Input or your mapper, turn off **Read PlayStation and Switch pads natively** (Options,
  Controller, Input). A Steam Deck or Steam Controller is not touched: Steam Input is how those work.
  Known limits: what a mapper sends while the pad rests still reaches the game (Steam's gyro, macros). A mapper that outputs through a virtual device of
  its own, or as a DualShock, is not seen: turn the row off for those.
- A Bluetooth PlayStation pad's rumble switches the pad to a mode other apps may not read, as in other games that rumble it, as far as is known. If another app sees a dead pad
  after playing over Bluetooth, hold the PS button for about 10 seconds to turn the pad off.
- Windows 7: FLvibed is now built with a Microsoft compiler that still targets it, after a tester's Windows 7 needed VxKex to run 0.3.0.
  Expected to work without VxKex, not yet confirmed on a real Windows 7.
- Autopilot: stopping it during a coast gives you the engine back, and starting it again no longer sits there lit and doing nothing.
- Autopilot: loading a save, from the pause menu too, stops it. It used to fly on into the game you loaded.
- Autopilot: it keeps turning with the rear view on, and with the pause menu open in multiplayer, where the game has no pause.
- After a launch, the first press of the throttle key no longer drops the ship's speed under HUD 2 (from 80 m/s to about 30). The pad's throttle and HUD 2's throttle reading had the same stale value.
- Autopilot: **Skip docking cutscenes** now works on a trip to a station or base, not only to a planet (GitHub issue 32). In multiplayer the scenes play.
- Autopilot: a dock you made by hand no longer stops its next start for four seconds.
- Autopilot beside FLUF: FLUF's windows get the pad while it flies, and the stick there no longer takes the ship back.
- Multiplayer: a server's word changed during a flight counts at once, not at the next start.
- Restart stalled maneuvers leaves a queued dock alone: waiting for the bay is no stall.
- Pad: after using a menu with the pad, the mouse works again at once. A held A or X no longer stays pressed for the mouse.
- Pad: a worn stick resting off centre, or a wheel's axis, no longer takes the game from your mouse.
- Pad: the right stick scrolls the lists it says it does, at the dealers too (an overflowing description's own scroll bar is not reached yet).
- Pad: the ship dealer no longer sometimes opens on its final trade stage. A click from the pad could count as a double click.
- Pad: the job board's tooltip no longer flickers on a still screen. With the pad there is no cursor for it to follow, so in the docked windows it stays off (rooms keep the characters' name cards).
- Pad: the button prompts stay for as long as a window, menu or modal is open. They used to leave after 3 seconds and not come back on a later visit, as at the job board. In a base room they still fade; the Prompt bar row's Always keeps them there too.
- HUD 2: the face buttons in the prompts wear their platform's colours, in the shades of each family's latest coloured generation: the Xbox Series pad, the DualShock 4 (for the DualSense too) and the New Nintendo 3DS (for the Switch). Glyph look's HUD 2 style keeps them single-colour.
- Pad: vibration now defaults to 100 %. If your setting is the old default of 60 %, it moves to 100 % once, at the first start of this version; any other value stays. To set it back: Options, Controller, Rumble. A 60 % you set afterwards stays.
- Pad: with Weapon Groups On Triggers, both triggers fire their groups under the autopilot too, and HUD 2 shows both. LT used to light the afterburner there (GitHub issue 31).
- Pad: unplugging or alt-tabbing with the action wheel open no longer fires the highlighted action.
- Pad: the Keyboard and mouse input mode also silences Start. X in the flight inventory keeps the item's description.
- Saves: a Speedrun or Assisted save loaded from the pause menu now loads as what it is. A save folder that is out of reach for a moment no longer forgets every save's mode.
- HUD 2: an alert no longer comes back on the next flight after a dock.
- Speedrun: a best is kept when two splits land in the same frame. New Game's list also takes up, down, Enter and Escape; SPEEDRUN MODE is offered only with the module on.
- Options: Reset Everything also clears the rows of modules that are off, and the Borderless row says when your change acts. The Bindings button says plainly that the editor is not built yet.
- `EXE\FLvibed.ini`: `[Modules]` rows take `on`, `off`, `yes` and `no` as every other setting does (`hud = on` used to turn the HUD off).
- With the Autopilot off, the target picker and HUD 2 still know the mission's ships.
- Smaller logs: the stall recorder keeps to its cap, and 2,400 trace lines at every load are gone.
- Updating by hand from the zip keeps your settings. The zip's `FLvibed.ini` used to replace yours, which reset every FLvibed setting at
  the next start; the zip no longer ships that file (the game writes it at its first start).
- Uninstall: the autopilot's learned ranges (`EXE\FLvibed\ranges.tsv`) and the `*.before-0.2.0` backups go with your settings, so the
  `EXE\FLvibed` folder no longer stays behind; the dialog now names everything it removes, the speedrun bests included.
- FLvibed is now a core with eight modules: HUD, Controller, Subtitles, Movies, Autopilot, NPC, Display and Speedrun. Each has
  its row in `EXE\FLvibed.ini` `[Modules]`. A row you never set follows the module it came from (`hud`, `autopilot`, `speedrun`,
  `display` and `npc` follow `controller`, `movies` follows `subtitles`), so nothing changes on an existing install. Keyboard and
  mouse players can keep HUD 2, the autopilot or speedrun mode with the Controller off. With `subtitles = 0` and `controller = 0`
  nothing starts, and `safe = 1` turns everything off, for troubleshooting.
- Options, GENERAL: the FLVIBED page sets all eight modules, each row saying what it needs; no ini to edit. Turning the Controller
  off no longer takes the other modules with it, and one of Subtitles and Controller always stays on, because with both off
  FLvibed does not start, this page included. Reset Everything brings every module back alike.
- Options: the FLVIBED page works with the Controller module off. A setting that acts on the game stays live with what uses it:
  Text size, Steam Deck mode, FLUF's windows and Restart stalled maneuvers are core's; the window rows go with Display, the speedrun
  rows with Speedrun, the autopilot's with the Autopilot, the movie rows with Movies when Subtitles are off. A row whose module
  is off says so, shows the value in the file, and tells you where to turn the module on.
- New Game on keyboard and mouse: with the Controller off, NEW GAME offers NORMAL GAME, ASSISTED and SPEEDRUN MODE by mouse, so
  speedrun mode, its timer, splits and LiveSplit work with no pad. Saves carry their mode there too.
- Restart stalled maneuvers now protects every player, whichever modules are on.
- Multiplayer: a server's word on the autopilot reaches it with the Controller off, exactly as with it, and its tag line stays
  out of the chat whichever modules run.
- A crash in the HUD, Autopilot, Speedrun or NPC module stops that module alone, as if it were off: the pad, the options page and
  the rest play on, and the module's rows say MODULE STOPPED until you restart the game.
- Options, Autopilot tab: its rows work again. Every row was greyed, and Reset, Default and Save skipped them, in 0.2.0 to 0.3.0.
- Autopilot, goal panel: the SETTINGS tab's changes are saved.
- Autopilot: the guns are released when you stop it, whatever stopped it.
- A crash in FLvibed's own logic gives you back the game's HUD and stops the ship turning, instead of leaving the panels hidden.
- HUD 2: the keyboard's throttle keys work. With the game's maneuver bar hidden they did nothing, so the ship kept whatever speed it had
  (this fits a report of speed locked in flight while trade lanes still worked; the reported 10 m/s itself was not reproduced).
- HUD 2: your allies' health bars in the lower left have the same small pips as the rest of the HUD (GitHub issue 23).
- Pad, dealers: the QUANTITY line stands still; it moved sideways whenever its digits changed (a likely cause of GitHub issue 24, not confirmed yet).
- Pad, inventory: X steps its categories as at the Equipment Dealer, in flight and docked, and the prompt bar says FILTER (GitHub issue 30).
- HUD 2: the game's next and previous target keys work; with the contact list hidden they found nothing.
- Holds as toggles: a boost or rear view the game ended by itself no longer needs two presses to start again (GitHub issue 29).
- Autopilot: it keeps flying and fighting while the map, a NeuroNet window or the options page is open (GitHub issue 25); only the game's
  pause holds it. The window keeps your pad, keys and cursor: what you do there does not steer the ship or take it back.
- With the Controller module off: the map and inventory can be clicked while the autopilot flies, the goal panel closes at a mode
  change, turret view keeps the autopilot's gun aim, HUD 2 names your own `autopilot_key`, and the options page keeps Steam Deck
  mode and Text size.
- With `controller = 0` the game also gets the message-pump fix (`pump_no_block`) and the LAN list fix, which belong to the core
  now.
- Pad, equipment dealer: the D-pad no longer lands on a carried item's mount box, so A on your row cannot unmount it by accident (the comment on GitHub issue 10). LS click mounts and unmounts; the box stays on screen for the mouse.
- HUD 2, docked windows: text no longer changes size and weight as you use a window (GitHub issue 22). A list's names stay at the game's size, where a long name scrolling into view used to drop the whole list to a smaller, thinner font until the window closed, and a dealer's descriptions keep one size for all items instead of a size per item. A description too long for that size scrolls in its box.
- Uninstall removes `FLvibed_npc_stalls.log`.

## 0.3.0 - 5 Nov 2026
HUD 2's danger alerts beside the reticle, trading and weapon groups on the pad reworked, Steam prompts, and larger text in the game's windows.

- HUD 2, danger alerts: Shield Failing now stands by the left meter, Missile Incoming and Hull Critical by the right, level with
  the reticle, so your eyes stay near the centre (GitHub issue 21). Two dangers show together instead of one erasing the other:
  on the same side the newest stands level and pushes the older one down, and subtitles push a side's cards down when they reach
  them. The cards arrive with a burst and then glow and pulse; the words and prompts stay steady, and the Shield hit cue option
  turns the glow off. Shield Failing no longer offers FLARE.
- Pad, weapon groups on both triggers: a held trigger fires full auto. It fired one shot a pull (GitHub issue 14).
- Pad, dealers: hold A to buy or sell, one trade a hold, as you accept a job. A tap never spends money, and holding again
  repeats the trade (the comment on GitHub issue 20).
- Pad, equipment dealer: your own equipment can be sold; A was only the mount box. LS click now mounts and unmounts it (GitHub
  issue 20).
- Pad, equipment dealer: LT / RT QUANTITY and Y MAX show whenever the game offers a quantity (GitHub issue 17).
- HUD 2, loadout panel: with a weapon group on each trigger, each group's row shows its own trigger (GitHub issue 16).
- HUD 2: the shield meter drains downward, as the hull meter does (GitHub issue 18).
- Pad, the Freelancer layout: **Y tap now flips to the next weapon group and Y held is cruise**, the other way round from
  before (GitHub issue 15). The new option "Swap Y tap and hold" (`y_swap`) gives the old order back. With Weapon groups on
  Simple or Two groups, Y stays cruise on a tap. The Weapon groups choice CYCLE ON Y HOLD is now CYCLE ON Y.
- New Button prompts choice "Steam" for the Steam Deck and Steam Controller: Xbox's face buttons and View / Menu with L1 / L2 /
  R1 / R2, picked automatically on a Deck (GitHub issue 19).
- HUD 2, docked: the game's tooltip no longer flashes over a resting cursor. FLvibed's own focus check set it off four times
  a second in every docked window, the job board and the dealers included (GitHub issue 10).
- HUD 2, docked: the button prompts no longer blink on a purchase, and jump around less while a window opens.
- HUD 2, job board: the window grows to fit a long mission description instead of the text running out of it (GitHub
  issue 13).
- Steam Deck mode: at 1280x800 HUD 2's text is larger (120 % unless you chose your own size) and the safe margins at the screen's
  edge are gone, which also gives the prompts more room. The new `deck_mode` setting forces it on or off.
- HUD 2, loadout panel: a long torpedo name moves left into the empty space beside it instead of being cut.
- HUD 2, ship panel: CREDITS no longer shows as a cut, scrolling word when the panel is a fraction too narrow.
- HUD 2, docked: over a dealer the top strip keeps CARGO; the price change gives way first, since the dealer shows the total.
- HUD 2, the game's windows: text now takes the room it has. Prices and the numbers that decide a deal grow most, labels less,
  headings and buttons not at all, and a text steps up only while it fits. Dealers, ship dealer, job board, news, the NeuroNet's
  windows, save / load and the rumor dialog. Infocards take more of their plates and stay free of scroll bars where the text fits.
  New `window_text` setting ("Larger window text"), on by default.
- Options: rows for Steam Deck mode and Larger window text.
- HUD 2, nav map: it stands a little lower, so the subtitles' panel no longer covers its toolbar.
- HUD 2, pause in space: the game's comm portrait and caption no longer stand bare around the pause menu.
- PlayStation prompts: L1 / R1 no longer read as U.

## 0.2.7a - 4 Nov 2026
Two small fixes to 0.2.7: the bumpers in a Bar with no news or job board, and smoother cutscenes.

- Pad, in bases: the bumpers work in a Bar with no news or job board (two-room bases such as Ku07_02). 0.2.7 took that Bar
  for the Deck, so LB / RB seemed to do nothing there.
- Smoother cutscenes: a story line and a chat card on screen together no longer rebuild the text every frame.

## 0.2.7 - 4 Nov 2026
Fixes for the GitHub reports on 0.2.6 (issues 6 to 12): the pad in bases, HUD 2's dealer screens and chat, torpedoes in every layout.

- HUD 2: Neural Net lines (Objective Reached, Tractor Failure, the docking lines and the rest), voice and subtitle, play
  in flight. With HUD 2 on, only the first one played and the others waited until the NeuroNet opened (GitHub issue 8).
- Pad, in bases: LB / RB step through every room on stations too. The Trader and Equipment rooms dropped out of the
  bumpers there, which sent you back to the wrong room or never reached them (GitHub issue 9).
- HUD 2's dealer screens: an item you cannot buy (no free hardpoint, say) keeps the full centre panel and the infocard's
  backing, so its text fits and stays readable, and the prompts stay off it (GitHub issue 10). The comparison with your
  mounted gun uses the panel's whole width, and a long heading takes a second line instead of being cut.
- Pad, in bases: the prompts hold their place while a subtitle shows. This guards against the flicker reported with
  Neural Net subtitles at the dealers, which could not be reproduced (GitHub issue 10).
- HUD 2: the chat keeps its cards through in-flight cutscenes such as docking and launching. The game's plain chat window
  came back in them, with bare lines at the screen's edge (GitHub issue 12).
- HUD 2: the ship panel grows for a long credit count, so CREDITS stays whole and the number no longer clips. Only past
  the panel's widest does the word shorten to CR (GitHub issue 11).
- Pad: turret view follows Invert Y on the right stick; so does the aim cursor of the ASSISTED preset (GitHub issue 6).
- Pad: holding the missile button fires the torpedo in every preset and while the autopilot flies: RB in ASSISTED, B in
  ACE. Before, it only worked in FREELANCER with you flying (GitHub issue 7).
- Pad: the same hold fires a cruise disruptor when the ship has one and no torpedo, and HUD 2's row says HOLD for it
  (GitHub issue 7).
- HUD 2: with one item in reach and targeted, the prompts no longer offer it on both A and X.
- HUD 2: the tractor prompts fade like the others while you move; the changing range kept them on screen.
- HUD 2, keyboard: NEAREST ENEMY now shows the game's nearest-enemy key, not the next-enemy key.
- HUD 2: the enemies cue stays off during cinematic scenes (docking, lanes, jumps).
- Classic HUD, ASSISTED preset: no tractor prompt on A, where A starts the autopilot.
- Pad: if the game refuses the enemy the right stick picked, the next click takes another one. More than 32 enemies
  near no longer stops the clicks from moving on.

## 0.2.6 - 4 Nov 2026
Fixes for the first GitHub reports (issues 1 to 5): the Neural Net and the nav map on the pad, weapon groups, torpedoes and HUD 2's colours; and a recorder for enemies that sit idle.

- Pad: the NeuroNet box's buttons (mission log, inventory, player info, help) can be reached with the cursor in flight,
  and the nav map answers the cursor. A NeuroNet window now takes the cursor whoever flies, the pad, the autopilot or
  nobody; the HUD's cursor block for aiming stops while one is open (GitHub issue 2).
- Pad: the triggers zoom the nav map, in space and docked: RT zooms in on what lies under the cursor, LT zooms out, from
  the sector to the system to the universe. They only ever worked with something already selected (GitHub issue 2).
- Pad: weapon groups can be set up. EDIT GROUPS in the action wheel lists the ship's guns: A switches a gun on or off in
  the group, D-pad up / down picks the gun, LB / RB the group, B is done. Holding Y now skips groups without guns, so it no longer lands on a group that fires nothing (GitHub issue 4).
- HUD 2: torpedoes have their own row in the weapons list, with their count and how to fire them (HOLD on the pad, the
  key in the keyboard form). They were counted with the missiles under the missile's name. A ship with torpedoes shows
  two group rows instead of three, the active group always among them (GitHub issue 5).
- HUD 2: the hull meters are red, the game's own HUD colour, on the ring and the target card (GitHub issue 1).
- HUD 2: a low shield keeps its blue and flashes red at 25 % and below; a low hull flashes bright red with a soft bloom
  at 25 % and below. `shield_cue` and `hull_cue` switch the flashes off.
- New: when a hostile ship near you stops moving, FLvibed writes what the game says about it to
  `EXE\FLvibed_npc_stalls.log`, for reports of enemies sitting idle (GitHub issue 3). It only reads and changes nothing in
  the game; `npc_stall_log` 0 switches it off.
- Pad: the right stick's click targets the nearest enemy first. Clicking again within three seconds takes the next
  enemy, and so on through all of them; after a pause it starts again from the nearest. With no enemy near, it still
  targets what is in front of the reticle. A double click still clears the target.
- HUD 2, pad: with enemies near and nothing targeted, the top-right corner says how many enemies are near and shows the
  right stick's TARGET NEAREST.
- Pad: A tractors one item, the targeted loot or, with nothing targeted, the nearest loot. X tractors everything in
  reach. Before, both pulled everything. The prompts say which does what and name the item with its range
  (`A TRACTOR DRAIL · 730 m`, `X TRACTOR ALL 9`), in HUD 2 and the classic HUD. Loot your hold cannot take is no longer
  offered. Keyboard: HUD 2 now shows the key for one item and the key for all loot, instead of the one-item key for both.
- When a formation, goto or dock stalls, FLvibed now leaves the maneuver and starts it again, the way that got a
  player out of it. Starting the same formation again on a ship that was still in it did nothing. The cause of the stall
  is not found yet, and this has not yet met a real stall in testing.
- HUD 2: the game's NeuroNet box could stay on screen beside HUD 2 after loading a save. It now hides again. This could
  not be reproduced in 44 test loads; if it comes back, `FLController.log` names the window that kept it up.
- Autopilot: with HUD 2 on, it read the guns' fire slots from their hardpoint names, because HUD 2 hides the game's list.
  On ships where the two orders differ it could leave a gun idle or fire a launcher's slot. It now reads the game's list.

## 0.2.5 - 2 Nov 2026
The contextual HUD becomes the default, HUD 2's panels fit what they show, and the options page fits its frame.

- Note: the FLVIBED options page still needs the controller module (`controller = 1`, the default). This is
  temporary: HUD 2, the menus' look and the options page will become their own core module in a later version.
- The FLVIBED options page always shows its DEFAULT, CANCEL and CLOSE buttons, inside the Options screen too (CLOSE
  was missing there), spaced to fit the panel at any aspect ratio and text size.
- Opening the FLVIBED options page while the game's Options screen is up now shows it in the screen's panel, not as a
  second, centred panel on top of it.
- In flight the off-screen target arrows keep clear of HUD 2's comm feed cards at the left screen edge.
- Checked: with the classic HUD on 4:3 screens the flight subtitles use the name-tab layout; the display test now checks
  the classic HUD and HUD 2 separately.

- HUD 2's look now also covers the main menu and the mission / tutorial popups (same layout and controls; the classic look unchanged).
- The game's cursor now also hides in flight while you fly with the controller (after 3 s; any real mouse movement brings it back).
- HUD 2's ship panel and loadout are now only as tall as their rows (a short loadout no longer leaves an empty area).
- Contextual HUD: it now also fades in turret view, and pressing any fire button (even with nothing able to fire)
  brings back the whole HUD.
- HUD 2's NeuroNet / objectives readout and the target picker are only as large as what they show (up to their old
  sizes), easing gently; the loadout's launcher name no longer scrolls while its row has room to spare.

- Subtitles: the dialogue panel at the top of the screen in flight is a little smaller (10 %); rooms, story scenes and
  movies keep their size.

- Subtitles: the side chat is smaller by default (Normal); the old size is Large, under `chat_size`.
- HUD 2's target card, contact list, ship panel and loadout panel are only as wide as what they show (up to their old
  widths), easing gently when the content changes.
- The action wheel is more compact: two-word commands on two lines, a smaller ring whose plates clear the reticle and
  each other, and no repeated name under the reticle (both HUD looks).
- Contextual HUD: mouse steering and cursor movement in flight wake the reticle and speed, as the stick does.
- The mouse cursor also hides in flight when you leave the mouse alone, and comes back as soon as you move it.
- Formation, goto and dock no longer stay stuck: if your ship stalls during one, FLvibed restarts the maneuver and logs
  what happened (setting `maneuver_watchdog`, on by default).

- HUD 2's button prompts no longer scroll: a label too long for its place wraps onto two lines in a slightly smaller
  (still readable) font, so the whole text is always visible. Ship and weapon names keep their scrolling.
- HUD 2's context prompts now show when they change or right after you act (dock, cruise, a target, a maneuver), stay
  four seconds and fade out. The new setting `hud_prompts` (0 = always shown, as in 0.2.0) brings back the old way.
- When a mission locks your maneuvers (for example while you fly in Brandt's formation in the first mission), pressing
  free flight, formation, dock or goto now shows LOCKED BY THE MISSION at the top instead of silently doing nothing.
- **Contextual HUD (new default):** `hud_fade` now has two modes, FULL and CONTEXTUAL. Contextual fades HUD 2 out while
  you fly calmly and brings each part back for four seconds when it matters: the ring and speed when you steer or boost,
  the target card when you switch targets, the weapons when you fire, the objectives when they change. Alerts, low
  shield or hull, incoming missiles and fights always show. The old "calm dims" and "minimal" modes are gone (a saved 2
  reads as contextual).
- The action wheel matches the HUD: under HUD 2 each command sits on a HUD 2 plate over a see-through disc; under the
  classic HUD it uses the game's own panel look, lighter than before.
- Subtitles: when lines stack, the newest stays full size and only the older ones shrink, more gently.
- HUD 2 uses the room it has before shortening anything: the weapons panel grows to fit a weapon row on one line and
  only wraps it when the panel is already full width, a long missile name takes a free line above its row before it
  scrolls, and the target picker is always wide enough for its category tabs (they ran past its edges).
- The mouse cursor under the contextual HUD always comes back at once in the pause menu (and any other non-flight
  screen) and hides again only after three idle seconds back in flight.

## 0.2.0 - 1 Nov 2026 - second preview
HUD 2 and every feature on by default, multiplayer, rumble on hits, and a much stronger autopilot in fights.

- **HUD 2 is the default** with the controller and with keyboard and mouse (`hud_style = 2`), and HUD 2's look over the
  menus, bases, dealers and dialogs (Extended HUD 2 in 0.1.0) is now part of HUD 2 and on with it. `hud_style = 0`
  brings back the game's own HUD and screens everywhere; `ui_style = 0` keeps HUD 2 in flight with the game's own
  menus.
- **Every feature on by default:** the hit effects at the screen edges (`shield_cue`, `hull_cue`), the crosshair pulses
  (`reticle_cue`), the autopilot's prompts for players who have not used it yet (`ap_hints`) and the red marker before
  a hostile speaker's name in the subtitles (`hostile_marker`); each can be turned off on the options page.
- HUD 2 sits closer to the screen's edges: 3 % margins instead of 5 % (the TV safe area), more room for the view.
- **Settings reset:** the first start of 0.2.0 puts every FLvibed setting back to its default (so everyone gets the new
  defaults): `FLvibed.ini`, `FLController.ini` and `FLSubtitles.ini` are kept beside the new ones as
  `<name>.before-0.2.0`. The per-save game modes and your speedrun bests stay.
- Subtitles: every dialogue line reviewed by ear against the recordings (names, words, the bracketed sound cues).
- Subtitles: when several speakers' lines are on screen together they shrink smoothly (to 70 % at most, `stack_fit`) so
  the stack keeps about one line's height; at 4:3 and in story scenes they no longer cover large parts of the picture.
- Subtitles: loading a game clears every subtitle still on screen; a comm line from the game you left no longer stays
  stacked over the loaded game's first line.
- HUD 2: an experimental second layout, **Focus** (`hud_preset = 1`, among the options page's advanced rows): in calm
  flight no ring, two thin shield / hull arcs and the instruments at the screen's edges. The Speedrun and Guided layouts are planned; the setting no longer
  accepts their numbers (they drew as Standard).
- HUD 2 layout: nothing overlaps inside a panel or card any more; the ship and loadout panels share one height and lost
  their wasted space (the consumables sit on top of the loadout); a name too long for its room scrolls like a public
  display's marquee; prompts sit in two lanes at the bottom left and right, and the lower centre stays clear of the HUD
  so your ship is never covered (CRUISE ON and the cruise countdown now show inside the ring).
- Licence: FLvibed's source code is now licensed GPL-3.0, like the subtitle data (README "Credits and licences").
- Options page: a long help text above the page widens to the screen's left instead of losing its end (the Rumble
  row's last words were cut at 4:3).
- Autopilot: loading a save mid-session no longer leaves it with the previous mission's goal, title or mission markers.
- Autopilot: no longer writes its flight trace (`FLMotion.tsv`, several MB an hour) in the game folder while it flies;
  the debugging aid is now `motion_log = 1` in `FLController.ini` (the old `motion_trace` line is ignored).
- Pad: the controller now vibrates when your ship is hit (by the hit's weight: the hull heavier than the shield) and
  when your shield fails, and ticks twice when one of the game's boxes waits for your answer, besides the autopilot's
  hand-back pulse - all under **Rumble** (0 = off), only while you play with the controller and the game is in front,
  never in cutscenes or menus, and while paused only for those boxes. The hand-back pulse feels as before but no longer
  plays when you take the ship back from the keyboard or mouse.
- Pad: an experimental, opt-in SDL3 controller backend (`pad_backend = 1` in `FLController.ini`, or the options
  page's advanced rows): meant to read PlayStation and Switch pads as well, with their button prompts; not yet tested
  with those pads. The default stays XInput, unchanged. FLvibed.dll grows by about 1.2 MB (SDL3, zlib licence).
- Autopilot on the original Freelancer 1.1 (not HD Edition): it now knows each system's minefields, damaging and
  dense fields, the lethal cores of planets and suns and the planets' docking rings there too (it read only HD
  Edition's text data files and saw none of them in the original game's binary ones). HD Edition: unchanged.
  The rest of the game data FLvibed reads now comes from those binary files too: HUD 2's zone and lane names,
  prices, pilots, NPC ships, loot and tractor reach, shield thresholds, the bar characters.
- Pad: the options page's **Confirm with** now works: set to RIGHT BUTTON (NINTENDO), every menu, list, picker and
  popup takes the right face button as accept and the bottom one as back, and the prompts show it so; flight keeps
  its layout.
- The autopilot's own follow flight steers round what is in the way (a planet's ring, a station) and keeps out of a
  planet's danger zone, instead of stalling short of the leader.
- Pad: holding RB for a torpedo no longer also launches a missile. A tap of RB launches the missiles when the button
  is released (a hold of 0.4 s is the torpedo).
- Options page on the pad: the stick deadzone setting now applies there too.
- Subtitles with mods: a scene whose recording a mod replaced (a different file under the same sound name, as
  Crossfire ships) no longer shows the original scene's lines over it.
- Subtitles: the 19 scene mixes (room scenes recorded as one track: the landing at Manhattan, Lonnigan on the pad,
  Tekagi's garden, ...) are subtitled, with speaker names and word-timed pages; a skipped scene's lines leave with it,
  also without the letterbox bars. New data file `FLSubtitles\mixes.tsv`.
- Subtitles: the HD Edition intro now subtitles the launch radio exchange before "The war had been raging" (five
  lines that were missing, two completed).
- Turret view while the autopilot flies: hold X to look around from the turret camera while the autopilot keeps
  flying and fighting on its own; the right stick turns the camera and does not take the ship back.
- Dealers: B with the focus on the BUY / SELL button or the quantity slider goes back to the selected item instead
  of closing the dealer (B BACK on the prompt bar).
- The autopilot on the pad is always View held: the unused alternatives (both stick clicks, hold Menu) and their
  setting `autopilot_pad` are gone.
- The installer's uninstall also removes the motion trace and the speedrun bests file (kept with the settings on
  request); a hand-written `.\FLvibed.dll` line in dacom.ini is recognised.
- Windows 7: FLvibed.dll no longer imports a Windows 10 function (it kept the DLL from loading on Windows 7 without
  an extension such as VxKex); FLvibed.dll stays loaded until the game process ends (a reported crash on exit pointed
  at code of an unloaded DLL). Every release is now checked to import nothing newer than Windows 7 (the DLL, the
  installer and the server plugin), and the installer declares Windows 7 to 11. Not yet played on Windows 7.
- The chat never shows an unfilled name template ("%s0 %s1 %s2 %d0", reported from multiplayer).
- **Multiplayer:** FLvibed now works in multiplayer (tested on a local HD Edition server). Distances, attitudes, pilot names, factions, shields,
  trade lanes and credits come from the game's own client data there, so HUD 2, targeting, the subtitles' speaker
  names and the Advanced Autopilot work as in single player (missions, splits and speedrun mode stay single player).
- **The autopilot in multiplayer follows the server:** a server line `[flvibed autopilot=on]`, `=travel` (flying and
  docking, no shooting) or `=off` decides; on a server that says nothing the new setting `mp_autopilot` applies (default
  travel only).
- **Multiplayer with other players:** another player typing the server's tag in the chat can no longer change what
  the autopilot may do (the server's line must be the tag alone - server hosts: put `[flvibed autopilot=...]` on a line
  of its own); the autopilot sees a player who attacks you as a threat (it leaves a lost fight in time instead of at
  10 % hull), and on a server it leans to survival (a lost ship is lost there): new settings `mp_caution` (default
  2, leave sooner) and `mp_flee` (default: leave the fight below 40 % hull).
- Experimental, off by default: `pvp_duel`, a duel flight against other players (jinks while their guns are on you,
  trading fire while sliding out of their line, steady fire when you have the angle, breaking off before a collision).
- **The autopilot's Hold defends itself:** a Hold you started fights ships that attack it (where fighting is allowed),
  then holds again at its point (setting `hold_defend`, on by default).
- **For server hosts:** `flvibed_server.dll`, an FLHook plugin (HD Edition's FLHook) that tells FLvibed's players what
  the server allows the autopilot (`on`, `travel` or `off` in one config file); the line it sends stays out of the chat.
- The autopilot's plain start on a targeted base, jump gate or jump hole now travels there by the game's best path -
  trade lanes when they are faster - before docking or jumping, instead of flying a straight line past the lanes (or
  doing nothing when the gate was beyond the game's docking range).
- Multiplayer server and character lists on the pad: D-pad to pick, A to connect / load, Y for a new character.
- **Multiplayer missions:** objectives, mission marks and job-board missions now reach FLvibed on a server too (read
  where the game itself receives them, the same path in single player): HUD 2's objective line, the autopilot's
  objective mode (take a job, press the autopilot: it flies the job's way and fights its marked targets), dock replies
  on HUD 2, mission results.
- Multiplayer: the docked screens' strip shows the base's name, your ship, hold and prices from the game's own client
  data; your own comm lines carry your character's name.
- The pad on the main menu, the MULTIPLAYER button's LAN / INTERNET prompt (A picks, B goes back) and the multiplayer
  death dialog now presses the game's own buttons directly (no simulated mouse click).
- Pad: on the multiplayer LAN / INTERNET question the D-pad keeps the focus on its answers (it could walk onto
  the main menu's buttons behind it, where A did nothing).
- Pad in the background: while another window is in front, the controller is ignored in menus as well as in flight,
  and it does not vibrate (0.1.0 ignored it in menus always, in flight only with **Controller only while the game is
  in focus**). That setting (`focus_only`, on by default) now decides for both: off, the pad acts in the background in
  menus and flight alike. A button held when you come back to the game is ignored until you let go of it.
- The autopilot's fight odds now count the shield damage it deals (it counted only hull damage dealt, against hull and
  shield lost), so it no longer misjudges fights against shielded ships as lost.
- The autopilot no longer blinks the free-flight button while it waits behind a ship that has stopped (story scenes),
  nor while the game keeps ending a follow it asked for.
- **The autopilot uses all its guns on stations and generators:** every gun that can reach the target fires, also while
  the ship circles it with the nose elsewhere; a friendly ship behind a generator no longer stops the guns (the
  generator takes the misses); the ship holds far enough off that every gun can point at the target (settings
  `fire_covering`, `static_hold_guns`).
- **The autopilot fights for time on target:** it finishes the enemy it is on before turning to another attacker
  (`finish_target`); against a ship flying at it, it reverses, turns ahead of the pass, slides the pass wide and keeps
  firing - through incoming fire while the shield lasts (`headon_reverse`, `headon_shield`); it keeps a distance where a
  crossing target cannot outturn it, then learns the best distance for each pair of ships from its own fights
  (`standoff`, kept in `EXE\FLvibed\ranges.tsv`); missiles at moving ships aim where the target will be and leave out of
  an afterburner run (`missile_lead`); against stations, generators and capital ships every launcher fires as soon as it
  has reloaded.
- **The autopilot rolls:** toward the angle where more of its guns can reach the target (`roll_guns`), a barrel roll
  with a sideways dodge when that costs no gun (`roll_flair`), and it levels the ship smoothly by rolling instead of
  handing it to the game's Goto (`level_off`).
- **The autopilot steers true when the ship is rolled:** the game turns a ship relative to its view, not to the rolled
  ship, so a banked ship turned off its course (and banking into turns spun the ship round); the steering now accounts
  for it (`steer_level`). Banking into turns works now but stays off by default (`roll_bank`: it costs ~0.2 s a turn).
  A roll toward more guns is flown to its end instead of being reconsidered halfway (`roll_commit`).
- **Following without the flicker:** when the game keeps ending a follow near a slow leader (the free-flight button
  blinking), the autopilot keeps the follow position itself (`follow_own`; escorts too).
- **No more missiles bursting on yourself:** at targets where a launch exploded right at the ship, the autopilot no
  longer launches from that close (`self_burst`; the Dyson Sphere's last generator). A dock the game stops flying at
  a moving ship (Battleship Hood) is lined up again (`dock_regain`, now on), and the fast dock no longer rams a
  station's bay at cruise speed: it brakes to what the way in allows (`bay_arrive`; Benford Station).
- **Escapes are flown as escapes:** in an escape mission the autopilot pursues nothing until the first jump out -
  it fights only what shoots at it and waits by the mission's next place (`survival_calm`, `survival_until_jump`,
  `survival_stage`); in speedrun mode it already flies toward the next objective while the story still talks
  (`prestage_next`).
- **Huge static targets (the Dyson city's generators):** the autopilot cruises in, kills the engine while still in
  cruise and coasts in firing its missiles and torpedoes, stops at weapons range and fights close (`big_coast`); it aims
  at the hull in front of it, not the far centre. It never coasts at a moon, planet, sun, lane or gate, nor turns to a
  station while a fight on ships is on.
- A follow you start defends itself: under attack it escorts its leader (`follow_defend`).
- Fixed: the game could stop drawing for seconds to minutes (its message loop waited for a message that never came);
  FLvibed keeps it running (`pump_no_block` in FLController.ini).
- The autopilot holds fire for friendlies in the line less often: only when one is close to the line of fire (setting
  `lof_caution`, 0..1; 1 = as cautious as before).
- The autopilot levels the ship on long straight flights (the camera no longer stays tilted after a turn; setting
  `level_off`).
- Multiplayer with the original game (1.1): local servers in the LAN list are listed by their IPv4 address, so
  connecting to them works (the same fix HD Edition and FLUF apply; FLvibed leaves any existing version of it alone).
- Multiplayer: marked cargo pods no longer read as hostile ships (the autopilot fought nobody instead of shooting a
  job's pod).
- The pad and FLvibed keep working inside the game's own dialog loops (the MULTIPLAYER button's LAN / INTERNET prompt,
  connection errors), which used to freeze them.
- Robustness fixes: an error inside FLvibed's controller logic now also releases the pad's steering and held buttons;
  settings files with an unreadable value keep the previous value; subtitle data saved with a byte-order mark loads.

## 0.1.0 - 26 Oct 2026 - first preview

The first release of FLvibed: one `FLvibed.dll` for Freelancer: HD Edition 0.7.1 and the original Freelancer 1.1.
(It replaces the 0.1 files published earlier the same day, with the fixes from the first player tests below.)

**In this release**
- 🎮 Controller play everywhere (XInput pads): flight, bases, dealers, the nav map and every menu, with button prompts
  for Xbox, PlayStation and Nintendo pads, an on-screen keyboard and three flight layouts (FREELANCER, ACE, ASSISTED).
- 🎯 Gimbal aim: the right stick steers, the reticle locks onto the target's lead.
- 🛰️ HUD 2, FLvibed's own flight HUD (on by default with the pad), and glyph badges on the classic HUD.
- 🖼️ Extended HUD 2 (optional, experimental): HUD 2's look over the menus, bases, dealers and dialogs.
- 💬 Dialogue subtitles with speaker names, colours and portraits, timed on the spoken words; chatter in the chat window.
- 🎬 Movies fitted to the screen; subtitled intros (HD, original 2003, full Bonus DVD cut).
- 🤖 The Advanced Autopilot (work in progress): story missions, jobs, travel, docking and fights; the goal panel, the
  target picker and the action wheel; presets COMPETENT, SPEEDRUN and NO CONSUMABLES.
- 🏁 New Game modes: normal, assisted, or speedrun mode with an in-game timer, splits and LiveSplit.
- ⚙️ The FLVIBED page in the game's Options screen; 💥 optional hit effects; borderless windowed where the game has none.
- 📦 FLvibed-0.1.0-Setup.exe: a one-click installer that finds the game, installs or updates (keeping your settings) and
  uninstalls (also from Windows Settings > Apps); the zip stays for installing by hand.

**Fixed and changed since the first 0.1 files (player tests, 26 Oct 2026)**
- 🖱️ The mouse is yours again in flight: moving it hands control back from the pad at any frame rate (it was pulled
  back to the centre), and in a borderless window covering the monitor it stays in the game at the screen edges.
- 🎯 Target ahead (right-stick click) picks the nearest object inside HUD 2's reticle ring; the target picker's MISSION
  WAYPOINT works when your own waypoint list is empty and no longer points at the sun when a step has no marker.
- 🔭 Turret view on the pad: hold X to switch it on or off; the reticle stays centred (gimbal lock-on included) and the
  right stick turns the camera. It follows the game's own camera (windows, save loads, the H key), and the camera no
  longer keeps turning.
- 🛰️ HUD 2: the cruise engine's state always under the reticle with its button, the tractor prompt there while loot is
  in reach, the throttle and BOOST at the ring's bottom centre, LB TARGETS / WHEEL hints while no target is selected,
  and the clear-target double click in the target card's footer.
- 💾 Loading a save from inside a flight keeps HUD 2's objective, place line and protected-ship bar (M03's convoy).
- 🧰 The installer: the final folder path, a retry while the game still locks its files, the VirtualStore settings of a
  protected folder, and a clean self-delete; the intro plays its audio, the FLVIBED page button is clickable, the
  options page scrolls with a scroll bar and the wheel.

**Known limits:** see the README's "Known limits" - among them: the autopilot still fails some runs, menus and bases are
proven on a virtual pad (flight and combat on a real Elite pad), no bindings editor yet, exclusive fullscreen not
verified, XInput pads only.
