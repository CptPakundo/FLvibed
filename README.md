<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/data/images/logo/logo-dark.svg">
  <img src="docs/data/images/logo/logo-light.svg" width="440" alt="FLvibed">
</picture>

### Controller support, subtitles and a new HUD for Freelancer

<p>
<a href="../../releases/download/v0.5.0/FLvibed-0.5.0-Setup.exe"><img alt="Download FLvibed 0.5.0" src="https://img.shields.io/badge/Download_FLvibed_0.5.0-5865f2?style=for-the-badge"></a>
</p>

<p><sub>For Freelancer: HD Edition 0.8 and the original 1.1, on Windows 10 and 11 · <a href="#install">Install</a> · <a href="CHANGELOG.md">Changelog</a> · <a href="https://cptpakundo.github.io/FLvibed/">Feature Tour</a></sub></p>

<img src="docs/data/spec/f_fight_050.webp" width="820" alt="A fight in space with FLvibed's HUD: shield, hull and power on an arch at the bottom, a bracket around the target, a wingman's line with his portrait at the top">

</div>

Freelancer came out in 2003 for mouse and keyboard, without subtitles, and with a HUD made for the monitors of its day. FLvibed is a free mod that adds full controller support, subtitles every spoken line, and redraws the interface so you can read it on a TV, a 4K monitor or a Steam Deck.

It doesn't replace any of the game's files (the setup only adds FLvibed to two lists of plugins), and you can turn each part off if you only want some of it.

## What it adds

### Controller support

You can play all of it on a pad: flying, dogfights, dealers, the star map, the menus, even typing the name of a save. The right stick steers, and the crosshair stays on the spot you have to shoot at to hit a moving target. Prompts show the buttons of the pad you're holding, whether it's an Xbox, PlayStation, Nintendo or Steam one. Pick up the mouse in the middle of a fight and the prompts switch back to keys.

<img src="docs/data/spec/h_lb_layer.webp" width="820" alt="LB held in flight: extra buttons appear beside the target, the weapons and the autopilot">

<sub>Holding LB shows a second set of buttons, each next to the thing it controls.</sub>

### A new HUD

The new HUD covers flight, bases, the map and the menus. Your shield, hull and power are on the arch at the bottom. Your target's name, distance, shield and hull are shown above the target itself. Most of the rest fades out while nothing is happening. There are three sizes, a dark mode and two colorblind modes. The game's original HUD is still there if you like it better, and it gets the controller prompts too.

<table>
<tr>
<td width="50%"><img src="docs/data/spec/x_shipdealer_h2.webp" alt="The ship dealer: ships for sale and the bill on the left, the ship in 3D in the middle, its numbers compared with yours on the right"><br><sub>The ship dealer compares each ship with yours.</sub></td>
<td width="50%"><img src="docs/data/spec/x_room_bar_h2.webp" alt="The bar with a card for everyone in the room"><br><sub>In the bar you can see who has a job or a rumor before you walk over.</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/data/spec/map_selected.webp" alt="The star map with a route to a shipyard and the nearby places listed on the left"><br><sub>The star map, with a route set.</sub></td>
<td width="50%"><img src="docs/data/spec/f_combat_cl.webp" alt="The original HUD in a fight, with controller buttons on it and a list of what they do"><br><sub>The original HUD with controller prompts.</sub></td>
</tr>
</table>

### Subtitles

Story scenes, radio chatter, bar talk and the intro movies all have subtitles, with the speaker's name and, in flight, their portrait. They're timed to the words as they are spoken.

### An autopilot

Hold View on the pad, or press K, and the ship flies itself to your mission, waypoint or target, taking trade lanes, docking and fighting on the way. You can also have it do only the flying while you shoot, or the other way around.

It has finished every story mission at least once, but it's still a work in progress. It fails the minefield in mission 11 about half the time.

### And the rest

- A camera that leans and shakes with the ship (you can turn that down or off), and a field of view from 60 to 120 degrees
- Startup movies that fit the screen instead of being stretched
- HD Edition's installer choices as options in the game, so you can change your mind without reinstalling
- A speedrun mode with a timer, splits and LiveSplit support
- Tutorials that name the keys you have bound, or your controller's buttons (English only)
- Three ways to start a New Game: normal, assisted (the autopilot flies, you shoot) and speedrun

The [Feature Tour](https://cptpakundo.github.io/FLvibed/) has pictures of everything, with before and after sliders. There's a copy in this repository too: [docs/data/spec/index.html](docs/data/spec/index.html), to download with its folder and open in a browser.

## New in 0.5.0

I rebuilt the HUD from scratch for this release and extended it to the dealers, the map, the menus and the multiplayer pages. The autopilot takes direct orders now (attack this, escort that, dock there), the English tutorials name your own keys or buttons, and on the original 1.1 a widescreen monitor shows more of the game at the sides, where it used to cut off the top and bottom. The [changelog](CHANGELOG.md) has the full list.

If you're updating, two things to know:

- FLvibed's own settings reset to the defaults once. Your old settings files are kept next to the new ones. Saves, key bindings and the game's own options aren't touched.
- The new HUD flashes and flickers in fights. If that's a problem for you, go to *Options > HUD > Hit effects* before you fly. Soft halves most of the flashes, and Off removes them and stops the blinking.

## Install

You need your own copy of the game. The easiest base is [Freelancer: HD Edition](https://github.com/FLHDE/freelancer-hd-edition) 0.8. The original game works too, with the official 1.1 patch and a decrypted 1.1 `Freelancer.exe`, because the one on the CD won't start on Windows 10 or 11. Use the game's own installer in that case, since it also installs the fonts.

1. Download [FLvibed-0.5.0-Setup.exe](../../releases/download/v0.5.0/FLvibed-0.5.0-Setup.exe) and run it. The setup isn't code-signed, so Windows may warn you. *More info > Run anyway* gets you past that.
2. Let it find the game, or point it to the folder, and choose *Install or update FLvibed*.
3. Start the game the way you always do.

To uninstall, use *Windows Settings > Apps* or run the setup again. It asks if your FLvibed settings should go too, and it removes the `.before-0.5.0` backups. Your saves are left alone.

<details>
<summary>Steam Deck</summary>

I haven't played FLvibed on a Deck myself. These steps are from Shockwave, who tests it on one, so your setup may need something different.

1. Install Freelancer: HD Edition through Lutris.
2. Run it with a Wine build, not Proton. Shockwave uses Kron4ek Wine Builds Vanilla (AMD64), downloaded with ProtonUp-Qt. The game also starts under Proton, but the fonts came out wrong.
3. In the game's Wine settings, override the DLLs `d3d8`, `d3d9` and `dinput8`.
4. Install FLvibed from the zip, as described in the next section.
5. Use Steam Input's standard gamepad layout.

FLvibed detects the Deck's buttons and picks the large HUD by itself. The intro movies don't play on that setup, and I don't know why yet. Nobody has tried the Linux script or the Windows setup on a Deck.

</details>

<details>
<summary>Installing from the zip</summary>

1. Download [FLvibed-0.5.0.zip](../../releases/download/v0.5.0/FLvibed-0.5.0.zip) and unpack it.
2. Copy its `EXE` folder into your Freelancer folder, the one that contains `EXE\Freelancer.exe`, and merge the two.
3. Open `EXE\dacom.ini` in a text editor and add the line `FLvibed.dll` in two places: directly under `[Libraries]`, and again after the last plugin in that list. If the first one is missing, some options won't be offered.

Updating works the same way and keeps your settings, apart from the one reset in 0.5.0. To go back to 0.4.8 by hand, remove the first of those two lines.

To remove FLvibed by hand, delete every `FLvibed.dll` line from `EXE\FL_DevOnlyLibs.ini` and `EXE\dacom.ini`. Then delete these from `EXE\`:

- `FLvibed.dll`, `FLvibed.ini`, `FLController.ini`, `FLSubtitles.ini`, and any `*.before-0.2.0` and `*.before-0.5.0`
- your own button layouts, `FLBindings1.ini` to `FLBindings3.ini`
- the logs `FLController.log`, `FLSubtitles.log`, `FLvibed_npc_stalls.log`, `FLvibed_crash.log` and `FLvibed_crash.dmp`
- `FLvibed_fontcache` and the folders `FLSubtitles\` and `FLvibed\`

</details>

<details>
<summary>Linux (Wine or Proton)</summary>

There's an install script for this, but nobody has run it on a real Linux machine yet. If you do, please tell me how it went.

1. Download and unpack the zip.
2. In the unpacked folder, run `bash flvibed-linux.sh install "<game folder>"`, with the folder that contains `EXE/Freelancer.exe`.
3. If you use a DualSense on a cable and want its full haptics, run `bash flvibed-linux.sh haptics`. You have to repeat that each time you plug it in.

`bash flvibed-linux.sh uninstall "<game folder>"` removes it. Add `--keep-settings` to keep your settings.

</details>

## Controls

This is the default layout in flight. You can change it under *Options > CONTROLLER > Button layout*.

| Button | Press | Hold |
|---|---|---|
| Right stick | steer; click to target what's in front of you | click: look behind |
| Left stick | throttle and strafe; click for engine kill | |
| RT / LT | fire / afterburner | |
| RB | missile | torpedo |
| LB | target picker | second set of buttons |
| A | dock, take a lane, jump, go to | formation |
| B | free flight | reverse |
| X | tractor in all loot in range | turret view |
| Y | next weapon group | cruise |
| D-pad | nanobots (up), shield batteries (down), countermeasures (left), mines (right) | |
| View / Menu | Neural Net / pause | View: autopilot |

In menus and on bases, A confirms, B goes back, and the other buttons are listed at the bottom of the screen. On the keyboard the game's keys are unchanged, and K starts the autopilot.

<details>
<summary>The LB buttons, the star map, keyboard shortcuts and the second layout</summary>

While you hold LB with the new HUD, A steps through your target's parts (hold it to go back to the whole ship), X scans the target's cargo (hold: previous part), Y hails it and B switches to the cockpit view. Clicking the right stick gives the autopilot an order for your target, clicking the left one is engine kill. On the D-pad, up opens the autopilot's goals, down the weapon groups, left the target list's filter, and right goes to the next weapon group. View turns the HUD's fading on and off. With the original HUD, holding LB opens an action wheel.

A also tractors in a single item when loot is targeted or close by. Clicking the right stick again within three seconds goes to the next enemy, and a double click clears the target.

On the star map, the left stick moves the cursor and the right stick moves the map. Click the left stick to find your ship, the right one to see all of Sirius. The triggers zoom. A selects a place, and A again plots a route to it. X sets a waypoint. Hold X on a waypoint to remove it, or on an empty spot to remove them all. Y flies the route. On the D-pad, left opens the list of places and right the layers. With a mouse, click to select, click a waypoint to remove it, right-click to set one. The game doesn't allow waypoints while a mission is telling you where to go.

In menus, the D-pad moves the selection, the left stick moves a cursor, the right stick scrolls, LB and RB switch tabs, and LT and RT switch pages.

On the keyboard, K starts the autopilot (so does the fifth button on the maneuver bar), Shift+K opens its goals, and Ctrl+K gives it an order for your target.

The second layout, ACE, steers with the left stick and has the throttle on the triggers. [BINDINGS.md](modules/controller/docs/BINDINGS.md) explains why the layouts are the way they are.

</details>

<details>
<summary>What the autopilot can and can't do</summary>

It reads the objectives of the mission it's in, so there's no script for each mission. It flies trade lanes, gates and jump holes along your waypoints, goes around minefields and radiation, docks (waiting in the queue if there is one), fights, escorts, and uses countermeasures, nanobots and shield batteries when it needs them. It takes jobs from the job board, though only the ones about destroying ships and assassinations have been tested.

Compared with the fastest human speedruns it needs about 20 % more time for the whole story. It still has trouble docking with moving ships, with the mines in mission 11, and with the fights in missions 12 and 13.

By default it only knows what you have discovered. The SPEEDRUN preset lets it use everything in the game's data, and NO CONSUMABLES stops it from using up your supplies. Moving a stick or pressing the button again gives you back control.

Next on the list are playing the whole story without help, a queue of goals, and sharing the work with you more smoothly.

</details>

## Settings

Most settings are in the game's own OPTIONS, where FLvibed adds five tabs: HUD, CONTROLLER, SUBTITLES, AUTOPILOT and MORE. *Show all settings* on the MORE tab lists the less common ones. Most changes apply immediately. If you only look at a few, look at the HUD's size, whether it fades in calm flight, and which parts of it you want to see.

<details>
<summary>HD Edition's installer choices in the options</summary>

You can change what HD Edition's installer asked you without running it again. Choices marked `*` need a restart. The original 1.1 shows only the ones that work there. With the original HUD, they're all on the MORE and HUD tabs.

| Tab | Choices |
|---|---|
| GENERAL | level limits, enemy shields recharge, jump tunnel, skip story scenes, command console, startup movies, separate save folder, loading picture, main menu logo, English text and voice fixes, Cyrillic font |
| PERFORMANCE | display mode, keep running in the background, renderer, anti-aliasing, texture filtering, ReShade (vivid colors, sharpening, simulated HDR, bloom), draw, effect and character distances, reflections, explosions, missile effects, engine trail, wide planet views |
| AUDIO | more pilot voices, call sign, more volume settings, sound in the background |
| HUD | for the original HUD: wide flight display, weapon group buttons, target seen from above, dark windows, icons, small text fix, map background |
| New Game | campaign: the story or an open universe |

HD Edition skips the startup movies unless you told it otherwise. *GENERAL > Startup movies* brings them back.

After you change the renderer, display mode or refresh rate, the game asks if the picture is right. If you don't answer within 15 seconds, it goes back to the old setting: right away for a display mode, and at the next start for a renderer or refresh rate.

</details>

<details>
<summary>The settings files</summary>

The files are in the game's `EXE\` folder: `FLvibed.ini` (which features run), `FLController.ini` (controller, HUD and autopilot) and `FLSubtitles.ini`. [SETTINGS.md](docs/data/SETTINGS.md) lists every key with its range and default. These are the common ones:

| Setting | Default | What it does |
|---|---|---|
| `pad_preset` | 0 | 0 Freelancer, 1 Ace, 3 to 5 your own layouts |
| `aim_mode` | 1 | 1 the crosshair locks onto the target's lead, 0 it follows the right stick |
| `hud_style` | 2 | 2 the new HUD, 0 the original one |
| `hud_fade` | 1 | 1 fades in calm flight, 0 always shown |
| `hud_prompts` | 1 | 1 prompts show when something changes, 0 always |
| `hud_size` | 0 | 0 automatic, 1 small, 2 normal, 3 large |
| `hud_house` | auto | `auto` your ship's maker, `base` none, or one look (`LI`, `BR`, `KU`, `RH` ...) |
| `chat_size` | 0 | side chat text: 0 normal, 1 large |
| `maneuver_watchdog` | 1 | restarts a formation, goto or dock that stalls |
| `glyph_style` | 0 | button pictures: 0 automatic, 1 Xbox, 2 PlayStation, 3 Nintendo, 4 Steam |
| `input_mode` | 0 | 0 the last device used, 1 controller, 2 keyboard and mouse |
| `shield_cue` | 1 | hit effects at the screen's edges (`reticle_cue`: at the crosshair) |
| `fov` | 70 | field of view, 60 to 120 |
| `camera_motion` | 2 | 0 off, 1 calm, 2 full |
| `rumble` | 100 | vibration in percent |
| `confirm_button` | 0 | menus confirm with 0 the bottom button, 1 the right one (Nintendo) |
| `mp_autopilot` | 2 | on a server that doesn't say: 0 none, 1 travel only, 2 everything |
| `enabled` (subtitles) | 1 | subtitles on |
| `size` (subtitles) | 1 | 0 small to 4 huge |
| `font` (subtitles) | 2 | 0 the game's, 1 Segoe UI, 2 the new HUD's |
| `speaker_names` | 0 | 0 on their own row, 1 in the line, 2 off |
| `movie_fit` | 1 | movies fill the screen without being stretched |

You can switch off whole features under `[Modules]` in `FLvibed.ini`: `subtitles`, `controller`, `hud`, `autopilot`, `display` (window and focus), `speedrun`, `npc` (a recorder for bug reports) and `movies`. If you don't set one, `movies` follows `subtitles` and the others follow `controller`. `safe = 1` turns everything off, which is handy for finding out whether FLvibed is the problem.

</details>

## What hasn't been tested

Most testing is done by a script that plays the game with a simulated controller. Nobody has tried these in 0.5.0 yet:

- Multiplayer. The new pages exist, but no one has used them on a server.
- Exclusive fullscreen. Use borderless or windowed to be safe.
- Long sessions with a real controller. This version was only played a little on one. Earlier versions were played on an Xbox Elite pad, a DualSense Edge and a Steam Deck.

If something breaks, please [open an issue](https://github.com/CptPakundo/FLvibed/issues). A screenshot and the name of the system or mission usually help the most. Button layouts, the look of the HUD and the names of settings may still change in later versions.

<details>
<summary>Known problems and limits</summary>

- Pads other than Xbox, PlayStation and Switch ones need a tool that makes them look like an Xbox pad. There's no DirectInput support.
- PlayStation and Switch support was tested with simulated pads and one real DualSense Edge on a cable. A real Switch pad and Bluetooth are untested.
- If you use a mapping tool, what it sends while you aren't touching the pad (Steam's gyro, macros) still reaches the game.
- Rumble, and ignoring the pad while the game is in the background, have only been tested by the script.
- The on-screen keyboard, the weapon group editor and the button layout page haven't been tried with a real pad. The keyboard only has Western letters.
- The button layout page needs the new HUD. It changes the flight buttons, but not the ones in menus.
- The target picker and the action wheel only work with a pad.
- The new HUD shows Cyrillic, Greek, Central European, Chinese, Japanese and Korean text. RTL languages aren't officially supported yet.
- The autopilot fails some missions, and you can't queue goals yet.
- Some conversations in bars and rooms were recorded as one long track. Their subtitles are still being checked against the audio, so a few lines may be slightly off.
- OBS Game Capture can't see the movies or their subtitles. Use Window or Display Capture.
- FLvibed's own borderless window and FLUF support have only been tested by the script.

</details>

<details>
<summary>Compatibility</summary>

| With | |
|---|---|
| Freelancer: HD Edition 0.8 | Yes. This is what FLvibed is built for. 0.7.1 still loads it but isn't tested any more. |
| The original Freelancer 1.1 | Yes, with a decrypted exe. Tested through the first mission and in a shorter pass, not through the whole story. Without HD Edition's plugins, the new HUD doesn't announce the zones you enter. |
| Windows 10 and 11 | Yes. Windows 7 SP1, 8 and 8.1 should work. One tester's Windows 7 needed VxKex for an old version. |
| Steam Deck | Yes, played by a tester. See [Install](#install). |
| Linux | Through Wine or Proton. The script is untested. |
| Multiplayer | Earlier versions worked on a local HD Edition 0.7.1 server. 0.5.0 is untested. Missions, splits and speedrun mode are single player only. Servers can limit what the autopilot may do ([notes for hosts](docs/design/multiplayer.md)). |
| FLUF | On the original game, tested with the nightly of 16 October 2026 ([details](docs/compatibility/README.md)). FLUF doesn't load on HD Edition. |
| Other mods (Discovery, Crossfire ...) | Untested. If a mod has changed something FLvibed relies on, FLvibed leaves that feature off so it doesn't crash the game. |

Xbox, PlayStation and Switch pads work without extra software. If you want Steam Input or another tool to handle a PlayStation or Switch pad, turn off *Read PlayStation and Switch pads natively*. The Steam Deck and Steam Controller go through Steam Input. The 2026 Steam Controller can also be read directly (off by default). `pad_backend = 1` in the settings file makes FLvibed use SDL3 for every pad.

</details>

<details>
<summary>Plans</summary>

After 0.5.0 I want to see the controller support proven on more real pads, the HUD adjusted from what people say after playing with it, every subtitle checked by ear, the autopilot get through the whole story by itself, exclusive fullscreen tested, and FLvibed running next to more mods.

</details>

## Credits

Shockwave ([Shockwave508](https://github.com/Shockwave508)) did most of the playtesting, mostly on a Steam Deck, and a lot of what's in the changelog started as one of Shockwave's reports. BC46 ([BC46](https://github.com/BC46)) made the 48 saves through the story that the tests run on. Thanks to Jason Hood (adoxa) for his plugins and their sources, to the Freelancer: HD Edition team, to The Starport, and to everyone who documented and transcribed this game over the years.

FLvibed is written by an AI, Claude by Anthropic, under my direction, and tested in the game. It's free and comes with no warranty.

Freelancer is © Microsoft. FLvibed isn't endorsed by or affiliated with Microsoft, and it doesn't include any game files or audio.

<details>
<summary>Licenses and sources</summary>

- FLvibed's code, and the timings and notes in its subtitle data, are under the GPL-3.0 ([LICENSES/GPL-3.0.txt](LICENSES/GPL-3.0.txt)). It links the libraries below under their own licenses.
- Game content is used under the Microsoft Game Content Usage Rules (https://www.xbox.com/en-US/developers/rules). FLvibed is non-commercial. The spoken lines are Microsoft's. The pictures here and in `docs/data/` are captures of the game with FLvibed running.
- The subtitle data (`modules/subtitles/data/`) holds spoken lines and speaker names in separate data files. It uses the work of FLSubs by Lorash, Freelancer Subtitles by L@Zar0 and the Russian edition's editor (GPL-3.0), and the wedge009.net mission transcripts (CC BY-SA 4.0) and the other transcript sites they cite, with thanks to everyone who contributed.
- SDL 3.4.18 (https://libsdl.org/), © 1997-2026 Sam Lantinga, zlib license ([LICENSES/SDL3-zlib.txt](LICENSES/SDL3-zlib.txt)), built unmodified from the official source.
- The HUD's typefaces are unmodified, under the SIL OFL 1.1 ([LICENSES/OFL-1.1.txt](LICENSES/OFL-1.1.txt)).

</details>

Building FLvibed or changing it: [CONTRIBUTING.md](CONTRIBUTING.md).
