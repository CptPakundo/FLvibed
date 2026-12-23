# Settings: FLvibed's tabs in the options

FLvibed's settings are tabs of the game's one options screen (OW 2368), in the main menu and in game, in a simple mode that front-loads the important options; "Show all settings" opens the rest. Every setting with its range and default: `docs\data\SETTINGS.md` (generated from `core\settings.h`); the rows: `docs\data\UI_SPEC.json`; where the code lives: section 15. A claim marked *web* was fetched and checked, *measured* read from a frame or the code's sizes, *maintainer* is the maintainer's word, *judgement* this design's call.

## 1. Principles
1. **Fit the game, do not decorate it.** The mod's options live inside Freelancer's own Options screen, as more
   tabs of it, with the game's row grammar (label left, control right, ENABLED / DISABLED beside a
   checkbox, a picker with arrows, a slider with a value caption, section headers, a rollover help line at the top,
   DEFAULT and CANCEL at the bottom, instant apply).
2. **One registry drives everything** (`core\settings.h`): the page reads the rows, ranges and help from it; `set`,
   `ap set`, the ini files and `docs\data\SETTINGS.md` stay what they are. Nothing in the page is a second copy of a value.
3. **Short player tier, "Show all settings" for the rest** (GoW's 70 options "needed a break"): five tabs; a key with no
   row stays in its ini file (section 9).
4. **Presets first, rows second, CUSTOM when a row deviates** (MSFS, Forza, TLOU2, GoW); a preset never silently undoes
   a change made after it (the preset row is at the top; changing it re-applies, the rows below show the result).
5. **Every row explains itself** in the rollover line (the registry's help, written for players), marks a changed value
   with a dot (not colour alone), says "after restart" or "at the next load" where that is true, and greys out when a
   parent row disables it.
6. **Subtitles are previewed live** on their tab (XAG 104; Forza, Spider-Man): a sample line through the display's own
   code, so what the player sees is what they get.
7. **Pad-ready from the start**: the same page is walked by the D-pad (rows), LB / RB (tabs), A (toggle / open), B (back),
   left / right (values); it is the first screen of the controller-first UI (`controller.md`),
   whose glyph and prompt layer land on it later. Native game logic for the entry (the game's own button), own drawing
   for the page (the proven renderer); resolution, aspect and DPI by the UI camera, as the subtitles do.
8. **Fails closed** (`CONTRIBUTING.md` "North star"): an unresolved symbol leaves the game's screen as it is; the settings stay reachable
   through the ini files and the debug commands.

## The entry to the page
### 3.1 Entry: the one options screen
FLvibed's options tabs are "an addition to the options menu as a whole", with no FLVIBED button (OW 2368): one strip holds the game's
pages (GENERAL, CONTROLS, PERFORMANCE, AUDIO, CREDITS), another mod's page, and FLvibed's five tabs. The game's window
(`NN_Preferences`, one class for both menus) stands out of sight and does its own work; its rows are its own controls clicked
(`h2_menus_options.cpp`, `core\game\screens\prefs_screen.cpp`). A choice another mod put among the game's own pages carries that
mod's name (OW 2379). A value's bar shows its whole track with a handle and is dragged; a list's scroll bar is wide and held by
the mouse (OW 2620, 2621).

With the classic HUD the options are the game's own window, and FLvibed's tabs open by the page button FLVIBED in a free slot of
its column (made by the game's icon-button factory; no game file touched).

## 4. The simple page, tab by tab

Wording is proposed in full, because the wording is the design. Every description fits two lines at Large (options.py helpcheck (development history)). A toggle reads ENABLED or DISABLED, the game's own words, with a box. Values read in capitals, labels and descriptions in sentence case (XAG 101). **Head** marks the feature's switch; section 6.3 says what it writes.

### HUD (the HUD module, with the text sizes)
| Row | Values (default first) | Key | Says |
|---|---|---|---|
| **HUD 2** (head) | ENABLED / DISABLED | `hud_style` (+ `[Modules] hud` on ENABLED only: card N11) | The new flight display and menu look, on the pad and on keyboard and mouse. Disabled: the game's own HUD. |
| HUD size | AUTOMATIC / SMALL / NORMAL / LARGE | `hud_size`, new (the HUD 2 inputs record 7, private) | The size of the HUD's text, with the button prompts and rows that go with it. Automatic: Large on a handheld, Normal elsewhere. This page follows it. |
| HUD glow | SOME / NONE / MORE | `hud_glow` | How much the HUD glows, in flight, docked and in the menus. |
| Faction look | AUTOMATIC / each look by its name / NONE | `hud_house` | Whose look the HUD wears: automatic (the flown ship's maker, docked the base's owner), one of the looks in `EXE\FLvibed\houses` (a mod's file with them; named by the installed game where it has a name), or none, the HUD's own. |
| Dark mode | OFF / ON | `dark_mode` | Black panels with barely visible outlines; words, pictures and meters keep their full light. |
| Colorblind mode | OFF / RED-GREEN / BLUE-YELLOW | `color_blind` | Other colors for hostile, friendly, waypoints and danger. Their marks also differ by shape. |
| HUD in calm flight | FADES / ALWAYS | `hud_fade` | Fades: parts of the HUD fade out in calm flight and return when they matter. Always: everything stays. |
| Shield and hull numbers | WHEN LOW / ALWAYS | `hud_numbers` | When your shield and hull show as numbers: when low or for 3 seconds after a hit, or always. SHIELDS DOWN shows with every choice. |
| Button hints | WHEN USEFUL / ALWAYS | bundle, 6.2 | When the buttons are shown that fit the moment. |
| Navigation line | ENABLED / DISABLED | `hud_parts` `nav` | The line in space to your waypoint or objective, on by default. HUD PARTS' own switch, over that list so it is always in sight. |
| HUD parts | a list: ENABLED / DISABLED a part, four also MINIMIZED; THREAT SPHERE: ABOVE TARGETS / AROUND SHIP | `hud_parts` (`core\ui\hudparts.h`) | What the flight HUD shows. Its last three: SHIELD AND HULL NUMBERS, ALERTS, BUTTON HINTS. |

**One switch for one thing** (OW 2427): HUD PARTS alone turns a part of the HUD on or off; any other setting about it says what it shows, how or
when, and has no OFF. BUTTON HINTS off clears the hints
in flight, on both HUDs; docked, windows, the map and menus keep their row (OW 2458). No part, so with their own switch: the whole HUD hidden, the hit effects' strength, the original HUD's
cues and prompts (it has no list), subtitles, the speedrun timer.

**CUES AND TEXT** (13 Nov 2026, card Q4, "Keep, off by default" on the classic HUD): a section with no
head, so its rows stay live whichever HUD is selected; with the HUD module off they say so (HUD MODULE OFF).

| Row | Values (default first) | Key | Says |
|---|---|---|---|
| Cues on the game's own HUD | DISABLED / ENABLED | `classic_cues` | The hit effects and the reticle cue on the game's own HUD too, when HUD 2 is disabled. Off by default, so the classic HUD stays the game's own. HUD 2 shows them by the rows below. |
| Hit effects | FULL / SOFT / OFF | bundle, 6.2 | Edge and HUD 2 flashes: Soft halves, Off removes and holds blinks steady. Classic HUD: only with Cues on the game's own HUD. |
| Window text size | AUTOMATIC / NORMAL / LARGE / EXTRA LARGE | `game_text_size` (100 / 125 / 150; Automatic new) | The game's text in dealers, job boards and the Neural Net with HUD 2: the classic HUD always shows the game's own size. Automatic follows HUD size. Applies at the main menu, and at once when HUD 2 is turned on or off. |
| Hide the idle cursor | ENABLED / DISABLED | `idle_cursor` (new, 14 Nov 2026) | The mouse cursor hides after 3 seconds without the mouse in calm flight, and comes back when you move it. On both HUDs; with HUD 2 only while HUD in calm flight is Fades. |
| Hide the whole HUD | DISABLED / ENABLED | `hud_hidden` (OW 501, 2243, 2257) | In flight only subtitles and picture stay; Subtitles off: only typing. |

The Player rows of the old CUES section (shield, its strength, hull, its pattern, the reticle cue) follow in this section.

### CONTROLLER (the Controller module)
| Row | Values | Key | Says |
|---|---|---|---|
| **Controller** (head) | ENABLED / DISABLED | `[Modules] controller` | The whole game on a controller: prompts, screens, on-screen keyboard. Takes effect at the next start. |
| Layout | FREELANCER / ACE / CUSTOM | `pad_preset` | Per value, for example: Freelancer: the game's controls on a pad, the right stick steers. Press A to see every button. |
| Invert steering | DISABLED / ENABLED | `invert_y` | Stick up turns the nose down, as in a flight simulator. |
| Aim | GIMBAL / RETICLE | `aim_mode` | Gimbal: the stick steers and the reticle locks onto your target. Reticle: the stick moves the reticle, with aim assist. |
| Steering response | SOFT / LINEAR / SOFTER / SOFTEST | `steer_expo` | Softer is gentler near the centre, for fine aim. If unsure, leave it on Soft. |
| Stick dead zone | 0-90 %, steps of 2 | `stick_deadzone` | How far a stick moves before the game reacts. Raise it if the ship drifts by itself. |
| Rumble | 0-100 %, steps of 10 | `rumble` | Vibration strength for everything: your ship, weapons, hits and warnings. Zero switches it off. |
| Trigger effects, only with a pad that has triggers to drive | FULL / LIGHT / OFF | `trigger_effects` | Your triggers feel the ship: weight, vibration, a wall when you cannot fire. On Xbox: pulses, by USB or dongle. |
| Button prompts | AUTOMATIC / XBOX / PLAYSTATION / NINTENDO / STEAM | `glyph_style` | Which button pictures to show. Automatic follows the connected controller. |
| Weapon groups | CYCLE ON Y / ONE BUTTON / TWO TRIGGERS | `weapon_groups` | One button: one fire button. Cycle: Y steps through your groups. Two triggers: a group on each trigger. |
| Held buttons | HOLD / TOGGLE | `holds_as_toggles` | Toggle: boost, reverse and rear view go on with one press and off with the next. Nothing needs holding. |

**Trigger effects is the page's one row by pad** (`controller_haptics.md` 10, an interim call for the maintainer's eye). The tab stays at 10 rows, full and unscrolled at Large, on the handheld that sets Large: a Deck has no such triggers. A DualSense or an Xbox pad at Large would scroll one row. It stays Player tier in the spec, so the count of Simple rows does not move, and a changed value shows under YOU CHANGED with no such pad.

A on Layout opens the bindings screen (`controller.md` U33); on the classic HUD the read-only **layout card**, LB / RB through the layouts. Button names in any row follow the active family (Y reads as the triangle's name on PlayStation).

### SUBTITLES (the Subtitles module)
The sample stands under the rows, always (`options_kit.h` `Sample`), and changes with them (the maintainer's decision 7 of 25 Oct).

| Row | Values | Key | Says |
|---|---|---|---|
| **Subtitles** (head) | ENABLED / DISABLED | `enabled` + `[Modules] subtitles` | Spoken lines as text, in flight, in bases and in cutscenes. |
| Text size | MEDIUM / SMALL / LARGE / EXTRA LARGE / HUGE | `size` | The size of the subtitles only. The sample below shows it. |
| Background | 0-100 %, steps of 10 | `background_opacity` | How solid the panel behind the text is. More is easier to read over bright scenes. |
| Speaker names | OWN ROW / INLINE / OFF | `speaker_names` | Who is speaking: on a row of its own, in front of the line, or not at all. |
| Radio chatter | CHAT WINDOW / SUBTITLES / OFF | `chatter` | Other pilots' talk outside the story: in the chat window, as subtitles, or off. |

### AUTOPILOT (the Autopilot module)
| Row | Values | Key | Says |
|---|---|---|---|
| **Autopilot** (head) | ENABLED / DISABLED | `[Modules] autopilot` | The Advanced Autopilot, its goal panel and its button. Takes effect at the next start. |
| Autopilot style | COMPETENT / SPEEDRUN / NO CONSUMABLES / CUSTOM | `preset` | Per value, for example: Competent: flies well, and knows only what you have seen. It uses your missiles and repairs when needed. |
| What it does | FLIES AND SHOOTS / ONLY FLIES / ONLY SHOOTS | `role` | Per value, for example: Only flies: you aim and shoot. It still drops countermeasures. |
| What it fires (under ONLY SHOOTS) | GUNS ONLY / EVERYTHING | `gunner_launches` | Everything: it also launches missiles, torpedoes and mines, which spends your ammunition. Your own launch buttons still work. |
| Turret helper | OFF / ATTACKERS ONLY / ANY HOSTILE IN RANGE | `turret_helper` | Per value, for example: Attackers only: guns that can't reach where you aim shoot whoever is attacking you. The others stay yours. |
| When it starts | OBJECTIVE FIRST / TARGET ONLY | `start_smart` | Objective first: the mission, then your waypoints, then your target. Target only: just the target you picked. |
| Stick takes over | 0-100 %, steps of 5 | `autopilot_cancel` | How far to push the stick to take the ship back. Zero: only the autopilot button does. |
| Skip docking scenes | ENABLED / DISABLED | `skip_dock_scene` | When the autopilot docks, skip the docking scene. |
| Autopilot key | a key | `autopilot_key` | The keyboard key that starts and stops the autopilot. A key the game already uses is refused. |
| Autopilot hints | ENABLED / DISABLED | `ap_hints` | Show the autopilot's prompts before you first use it. Disabled: nothing about it shows until you start it once. |

### MORE (the features without a tab of their own, then the page's rows)
Each feature is a head; its rows stand under it, indented. Off greys those rows alone.

| Row | Values | Key | Says |
|---|---|---|---|
| **Movie handling** (head) | ENABLED / DISABLED | `[Modules] movies` | Movies fitted to the screen. Takes effect at the next start. |
| **Window handling** (head) | ENABLED / DISABLED | `[Modules] display` | FLvibed's borderless window, field of view and chase camera, and running in the background. Takes effect at the next start. |
| **Speedrun mode** (head) | ENABLED / DISABLED | `[Modules] speedrun` | The New Game choice, the timer, the splits and LiveSplit. Takes effect at the next start. |
| **Bug recorder** (head) | ENABLED / DISABLED | `[Modules] npc` | Writes a log when a ship near you stalls, for bug reports. Changes nothing in the game. Takes effect at the next start. |
| Field of view | 60 to the screen's highest; default 70, the game's own | `fov` | How much you see while flying. NOT AVAILABLE: another mod holds the cameras. |
| Lively chase camera; Keep my ship in view | OFF / CALM / FULL; on / off | `camera_motion`, `camera_fit` | Both off: the game's own. |
| Show all settings | DISABLED / ENABLED | `show_advanced` | Every tab also lists its less used settings. Tuning keys with no row here are set in the ini files. |
| Reset | RESET EVERYTHING | | Every FLvibed setting back to its default, hidden ones too. It asks first. |
| About | VERSION AND CREDITS | | Its version, credits, licences, and where the settings files are. |

### The install's choices, on the game's pages
What HD Edition's installer asks is not a setting of FLvibed's but a row of `core\game\choices\rows.h`, on the game's page of its subject
(`options_page.cpp` `kStands`). Its value is what the install has until the player picks, and every value is to be had whatever the
installer was told; `*` marks one that takes a restart. After a start with another renderer, display mode or refresh rate the main menu asks IS THE PICTURE RIGHT?: KEEP, REVERT, or no answer in 15
seconds, which reverts, so a player with a black screen only waits. A word beside the row says what keeps a value from being had (FILES MISSING);
a last row counts the choices this start came too late for and says why. With the game's own HUD, which has no page to stand on, the same rows
follow FLvibed's own on MORE, those of the original HUD on HUD. The renderer's refresh rate shows with the older dgVoodoo only.

| Page | Rows |
|---|---|
| GENERAL | level limits, enemy shields, jump tunnel, story scenes, console; startup movies, save folder, loading picture, logo; English, Cyrillic |
| PERFORMANCE | display mode, keep running in the background; renderer, anti-aliasing, filtering; ReShade and its effects; the distances; reflections, explosions, missiles, trails, planets |
| AUDIO | more volume settings, sound in the background, pilot voices, call sign |
| HUD | the original HUD's looks, the small text fix |

**Why this grouping.** Modules a player recognises get a tab; the small ones share MORE. HUD first (the maintainer, O1): its legibility rows matter on any device.

## 5a. The first-start card (the maintainer, O7)

One screen, once, over the main menu, in the new HUD's design. It covers what can stop someone reading, holding the pad or looking at the screen, and nothing else.

**BEFORE YOU FLY** / *Nothing here is required. It is all in OPTIONS, later too.*

| Row | Values | Writes |
|---|---|---|
| HUD size | AUTOMATIC / SMALL / NORMAL / LARGE | `hud_size`; the card follows it |
| Subtitles | MEDIUM / OFF / SMALL / LARGE / EXTRA LARGE / HUGE | the head and `size`; the live sample stands below |
| Hit effects | FULL / SOFT / OFF | the bundle; the flash warning under the rows, in sight without scrolling (OW 1074) |
| Held buttons | HOLD / TOGGLE | `holds_as_toggles` |

- **Skippable by being closable:** two chips, DEFAULT and CLOSE, B or Esc. Every row applies at once, so closing is the skip and no answer is needed. The defaults already pass every bar.
- **When:** once, on a fresh install or after an upgrade (the flash warning: OW 1088). `first_card = 2` in `[FLvibed]` of `FLvibed.ini` records it, written as the card is first drawn; 1 (a stamp from before the warning) or none shows it.
- **Where:** after the startup movies, at the first main menu, as one of HUD 2's small pages (`modules\hud\src\h2_menus_firstcard.cpp`; the classic HUD: the older page). The sample stands under the card, which no size moves. Subtitles are on by default, so the movies before it need no prompt.
- **Which four:** text size (Valve's bar), subtitles (XAG 104), flashes (XAG 118), holds (XAG 107). Volumes are the game's own page. Invert steering, a preference, stays on the page.

A card over the main menu stalls a test that starts fresh: `tools\test\deploy.ps1` writes the stamp with `settings_version`, and a test of the card clears it. A HUD preset brings no second first-run screen.

## 6. How the page behaves

### 6.1 Rows and focus
One list per tab, looping, the head first. Left / right changes the value at once; nothing waits for Apply. On return to a tab the focus is where it was. A dot marks a value away from its default (colour alone was criticised in GoW). The page's own text follows HUD size, so the page is its own preview of that row, and the subtitles' sample is the other.

### 6.2 Presets and bundles
A preset or bundle row is one word over several keys. It applies its table only when chosen; a member that differs reads **CUSTOM**, which stays in the row's cycle, so a preset is always one step away (BG3's one-way Custom is the shape to avoid; the MSFS rule holds: a preset never silently overwrites a row changed after it). The existing `presets.*` mechanism does this.

| Bundle | Value | `prompt_bar` | `hud_context` | `hud_prompts` |
|---|---|---|---|---|
| Button hints | WHEN USEFUL (all defaults) | 0 | 0 | 1 |
| | ALWAYS | 1 | 0 | 0 |

(OFF went into HUD PARTS on 20 Dec 2026, section 4. A file with `hud_context` 1 or `prompt_bar` 2 alone, a mix made by hand, keeps it and reads CUSTOM.)

| Bundle | Value | `shield_cue` | `shield_cue_intensity` | `hull_cue` |
|---|---|---|---|---|
| Hit effects | FULL (defaults) | 1 | 1.0 | 1 |
| | SOFT | 1 | 0.5 | 1 |
| | OFF | 0 | 1.0 | 0 |

### 6.3 The switch at the head (the maintainer, O4: "At each tab's head. Off means everything inside is greyed out, which is intuitive.")

**One switch in a player's eyes.** Two features have both a live switch and a module: Subtitles (`enabled`, `[Modules] subtitles`) and the HUD (`hud_style`, `[Modules] hud`). The head row is both, so the double master goes:

| Head | Off | On, feature running | On, feature off since the start |
|---|---|---|---|
| **Subtitles** | At once: `enabled` 0, and the module row written for the next start | At once: both back; nothing waits | `AT NEXT START`, rows grey until then |
| **HUD 2** | At once: `hud_style` 0, the game's HUD returns and the page goes classic. The module row is NOT written (since 13 Nov 2026, the maintainer's answer to card N11, "HUD 2 only"): the HUD module keeps running, so CUES AND TEXT stays live; the module goes off only by its own row (HUD module, Show all) | At once (and the module row on) | `AT NEXT START` |
| **Controller, Autopilot, Movie handling, Window handling, Speedrun mode, Bug recorder** | Rows grey at once; the feature runs until the next start. The row says so | Clears a waiting off | `AT NEXT START` |

So a Subtitles or HUD 2 player meets a restart in one case only: turning back on, in a later session, a feature they turned off. **The head reads ENABLED only when both keys are on.** A saved mix reads DISABLED, and the page writes nothing until the player acts; a Classic player of today, with the module on, keeps their hit effects running that way. Keys and ini files stay as they are.

**"Needs a restart" reads on the head row, and nowhere else.** Before a change, the description says *Takes effect at the next start*. After it, the value itself says so in amber: **DISABLED AT NEXT START**, **ENABLED AT NEXT START**. The tab's chip carries an amber mark until the game restarts, so it shows from any tab. Going back cancels it, with nothing waiting. The page compares the row with what is running (`hostcalls ModuleOn`). There is no restart button: the page cannot start the game again.

**The rule "one of Subtitles and Controller stays on" leaves the player's sight.** FLvibed starts only with one of those two modules on. If a player disables both, the page keeps the Subtitles module loaded with `enabled` 0: nothing shows, every gate in `display.cpp` reads `enabled` (*code*), and the head still reads DISABLED. No refusal, no explanation.

**Controller asks first**, the only switch that does. It can lock a pad-only player out of this very page, on a Deck above all: **DISABLE THE CONTROLLER?** / *From the next start the game is keyboard and mouse only.* / DISABLE IT, KEEP IT ON, the safe answer focused.

### 6.4 What off looks like
| State | The head | The rows under it |
|---|---|---|
| Off | DISABLED, box empty | Values dimmed, arrows and boxes gone (the second signal, XAG 103), still focusable. Help: *Subtitles are disabled, so this has no effect. Your setting is kept.* A or Enter moves the focus to the head |
| Going off, waiting | DISABLED AT NEXT START | Dimmed; help: *It keeps working until you restart.* |
| Coming on, waiting | ENABLED AT NEXT START | Dimmed: their owner is not running, so they cannot change (`e.def` null) |
| Stopped by a fault | STOPPED, no box. Help: *It stopped after a fault. Restart the game.* | Dimmed |

On SUBTITLES the sample reads *No subtitles*. On MORE a head greys its own rows alone. A tab never disappears, and no row hides by hardware (Valve advises against it; a pad can arrive later).

### 6.5 YOU CHANGED: nothing lost out of sight
A hidden row away from its default appears at the end of its tab, under the section label YOU CHANGED, with its dot, editable, until it is back at its default. Its home follows its owner: the tab its module has. So a player from 0.3.x sees only the rows they changed, and a row they set still does what they set. Hidden values stay in force throughout.

The keys with no row cannot be listed this way. MORE counts them, as one line above Reset, only when the count is not zero: **Other changed settings: 3 ... RESET THEM**.

*Precedent:* OpenTTD's changed-from-default filter. *Cost:* at Large such a tab may scroll, and only for that player. *Caveat:* a default changed in a later release makes the old saved value read as changed, since the ini holds every key. It is honest, if noisy.

### 6.6 DEFAULT, CANCEL, CLOSE (the maintainer, O8: the game's words, and the game's meaning)
| Chip | Pad | Keys | Does |
|---|---|---|---|
| DEFAULT | X | D | This tab's rows, head and bundles and YOU CHANGED rows included, back to default, at once |
| RESET ROW | View | R | The setting in hand alone, while it is away from its default (a module's on / off row too); with the mouse the sign on that row, not the prompt: on its way to the foot the pointer takes other rows in hand. CANCEL takes it back too. The game's own rows have none (the game tells no default for one), nor has the page in the game's look (HUD 2 off), where R is the game's |
| CANCEL | Y | C | Takes back the player's own changes on the open tab, stays on it (OW 2287-2288) |
| CLOSE | B | Esc | Leaving a changed tab (another tab, CLOSE, a game page) asks: KEEP (only its changes; whole or not at all in a crash of the game, not a power cut: `core\iniwrite.h`) / REVERT; B, Esc: REVERT, as the game's |
| RESET EVERYTHING (MORE) | A | Enter | Asks once: **RESET EVERYTHING?** / *Every FLvibed setting goes back to its default, hidden ones too.* / RESET EVERYTHING, KEEP MY SETTINGS. A plain press, the safe answer focused (XAG 115). Feature switches return to on. CANCEL, REVERT: all of it back |

DEFAULT has no dialog: the game's has none, and CANCEL takes it back. The description says what each does while its chip has the pointer.

**Against the skin's verbs** (`hud2_skin.md` 6.2): **a page keeps the game's nouns, because GENERAL, CONTROLS and the rest sit beside it and use them; a dialog that asks a question answers in verbs.** So DEFAULT, CANCEL, CLOSE on the plate; RESET EVERYTHING / KEEP MY SETTINGS, DISABLE IT / KEEP IT ON, KEEP / REVERT in its dialogs.

## 7. Pad and keyboard and mouse

| Action | Pad | Keyboard | Mouse |
|---|---|---|---|
| Next / previous row | D-pad or left stick, loops | Up / Down, loops | Hover moves the focus |
| Change the value | Left / right; held repeats | Left / Right | Click an arrow or the value |
| Toggle, open | A | Enter | Click |
| Tab | LB / RB, loops | Q / E | Click |
| DEFAULT, CANCEL, CLOSE | X, Y, B | D, C, Esc | Click the chip |
| RESET ROW (HUD 2's page) | View | R | Click the round arrow beside the row's name |

On HUD 2's page a prompt about the row in hand (CHANGE, BIND, SELECT, RESET ROW) is no place to click: the row itself is, or its arrow.

- **Single presses do everything** (XAG 107): sliders step on a press, no analogue input is needed, no hold is required.
- **Held direction:** 0.4 s, then 8 steps a second, tuned in game.
- **The chips are the prompts.** Each carries its button, and they are also what a mouse clicks, so the page needs no second lane. Glyphs show for the live device only.
- **The pad's list stays on the rows:** X, Y and B reach the chips, so nobody walks past a page of rows to a button.
- From the pause menu the same screen opens over the scene. The autopilot flies on under it, as under every window.

## 8. Legibility

Sizes are `hud2_skin.md` 3's, in fractions of H, multiplied by HUD size. 1280x800 is drawn at Large (text x 1.2), which Automatic picks on a Deck; 4K at Normal. Metrics: Agency FB Bold, from the font (*measured*). Verifier's warning: code px is em, the guidelines' px is body height, and Valve gives no method.

| Text | Size | 1280x800 Large: em / x-height / caps | 4K Normal: em / x-height / caps |
|---|---|---|---|
| Row label | 0.032 H | 30 / 15 / 23 | 69 / 34 / 53 |
| Value, description | 0.030 H | 28 / 14 / 21 | 64 / 32 / 49 |
| Section label (capitals) | 0.024 H | 23 / - / 18 | 51 / - / 39 |

- **Valve's 9 px floor and 12 px aim:** passed on the smallest character by any reading. XAG PC 36 px at 4K and console 26 / 52: passed by the rows and descriptions. Section labels sit under console's 52 at 4K: acceptable for a PC title's secondary text (*judgement*).
- **A forced Normal at 800** (the player's choice): description x-height 12.
- **Rows** 0.046 H, pitch 0.050 H at Normal; 0.053 H, pitch 0.057 H = 46 px at Large.
- **The budget (measured):** at Large, ten rows fit between the tabs and a two-line description. CONTROLLER and MORE are full. SUBTITLES holds 5 around its sample.
- **What ten rows cost:** at Large the rows' pitch is 46 px, under Microsoft's 47 px, a television figure and no rule. Any further row on CONTROLLER or MORE costs another, and YOU CHANGED or Show all settings scroll there.
- **Contrast** against the plate, computed: INK 15.8:1, CHROME (descriptions) 10.1:1, unavailable DIM 4.4:1, AMBER 11.7:1, active yellow on the focus fill 6.9:1. XAG: 4.5:1 text, 3:1 inactive. The plate is opaque, so these hold over any room. The fill itself is 2.3:1 from the plate, so the yellow word and the bar carry the focus.
- **Width at Large:** labels stay under about 24 characters beside a picker. An amber DISABLED AT NEXT START fits the head at 0.028 H.

## 9. Show all settings, and the place kept for advanced mode

Advanced mode is not designed here. The maintainer leaves it for later, and keeps **Show all settings** until then (O3): a row of MORE, DISABLED by default. Enabled, each tab also lists the rest of its rows, under the tab of their owner. The list scrolls. Since 12 Nov 2026 (the audit's decision 15)
the page is curated: a key with no row of its own is no longer listed raw; it is set in its ini file and documented in `docs\data\SETTINGS.md`, and MORE counts the ones
away from their default (Other changed settings, RESET THEM). Which of them get a row is the maintainer's call (the audit
proposed six: aim assist strength, slowdown on target, the weapon group cue, the hull damage pattern, the autopilot on servers, the
loot value the autopilot leaves). DEFAULT resets only the tab's rows, so a rowless key goes back only through RESET THEM.
A one-word picker stays off the page and YOU CHANGED, its value kept, until it has a second word (OffersChoice; `hud2_presets.md` 5).

What simple mode already gives advanced mode: the tier in the metadata, every row on a tab by its owner, YOU CHANGED, the description band. Notes for that round: search belongs there (with OpenTTD's hint when a result is hidden); a sub-level needs a default pad binding.

## 10. HUD 2, the skin, and old settings

**The skin.** The options use `hud2_skin.md` section 3's primitives; "Tooltip, pad: a fixed help line" is the description band for every device. Dialogs take the skin's verbs, the page keeps the game's words (section 6.6).

**With HUD 2 disabled** the same tabs and rows draw in the game's look at once (`views::SkinOn()` false): "off means classic". A player who set Classic keeps it, and reads DISABLED at the head.

**0.5.0 resets once** (OW 2464): older files go aside as `<name>.before-0.5.0`, the main menu says so once (`core\settings_reset.h`).

## 15. The build

Where it lives: the rows in `docs\data\UI_SPEC.json`, the rules in `core\ui\options_rules.h` (`tests\unit\options_rules_test.cpp`), the screen in `modules\hud\src\h2_menus_options.cpp` over `core\ui\options_kit.h`, the classic look's page in `core\ui\options_page.cpp`, the first-start card in `modules\hud\src\h2_menus_firstcard.cpp`, the stamp in `core\settings_reset.h`.

**Calls the design left open, made in the maintainer's absence (6 Nov 2026), theirs to overturn (reasons in brackets):**
1. **Members of a preset under YOU CHANGED.** Autopilot style SPEEDRUN would list five rows there, Button hints ALWAYS two. A member stays out while its preset reads a word, and lists once it reads CUSTOM. Section 6.5 does not say. (Decided: the preset's word is the visible statement of those values, so nothing is out of sight.)
2. **SOFTER and SOFTEST.** The design names the words, not the numbers: they took the old slider words' places, exponents 3 and 4 (LINEAR 1, SOFT 1.5). The number stays as a Show all row, Steering curve. (Decided: the old slider's own words kept their numbers.)
3. **HUD 2 off greys its whole section,** as O4 says ("everything inside is greyed out"), HUD size included, though it still acts. A saved value outside the words reads as the raw number.
4. **Order of the words.** Section 4 lists the default first. Scales stay ascending in the cycle (Text size, Steering response); the other rows follow section 4. (Decided: a scale read in order is the plainer list.)
5. **The module rows of Subtitles and the HUD** stay as Show all rows, so the mix of section 6.3 can still be made on purpose. (Decided: 6.3 needs that mix to stay valid.)
6. **RESET THEM asks nothing**: section 6.5 gives it no dialog. (CANCEL reverses it, the page's rule for DEFAULT.)
7. **Labels in the game's look** stay in capitals as the game's rows are; sentence case on the skin only. (Off means classic.)
8. **STOPPED** can only read for the HUD, Autopilot, Speedrun and NPC: core has no fault flag for the Controller, Subtitles and Movies entries. (Those three stop as their fail-safe says; a new flag is more host work than the row earns.)

## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **U36** `text_size` (max 150 %) to 200 % (XAG 101); re-measure the 0.024 H text floor as glyph body height (open; 6 Nov 2026 (3c9c1390): ranges unchanged (text_size 80-150 ...)
- **U37** Accessibility presets (Vision / Hearing / Motion / Motor, Some / Full) and a short first-launch screen (the New Game prompt could carry it); search or filters over the ~140 advanced rows (XAG 112) (open)
- **U62** 12a: two or three first-time players check the row list (O9): the pack is ready (`research\evidence\options_menu\flvibed_options_check.zip`, local), the maintainer sends it (open).
- **U79** After an update, say once what changed: (a) one main-menu line per new version pointing at Options, FLVIBED, MORE, About (smallest, the bundle's pick); (b) a card with three changelog lines and the player's carried defaults; (c) ... (later (17 Nov 2026: a feature; parked, the maintainer's card with frames when ...)

## Decisions

The maintainer's decisions on the options page (the latest word wins).

### 14. The maintainer's decisions
*6 Nov 2026.*

| # | Ruling | Where |
|---|---|---|
| O1 | Five tabs, HUD first | 4 |
| O2 | The row list, with **Aim and Numbers on the ring back**; Auto-target and Swap Y out. Fit it without scrolling at Large and say the cost | 4, 8 |
| O3 | Keep Show all settings | 9 |
| O4 | **"At each tab's head. Off means everything inside is greyed out, which is intuitive."** The sub-page is gone | 6.3, 6.4 |
| O5 | The SDL3 fallback is a must-have of 0.3.5, done there, not on this page | 5.3 |
| O6 | Yes, the two bundles | 6.2 |
| O7 | A short first-start card, one screen, skippable; HUD 2 stays the default | 5a |
| O8 | The game's words: DEFAULT, CANCEL, CLOSE | 6.6 |
| O9 | Two or three real players check the mock before the row list freezes | Open ideas, U62 |

**Left to confirm:** O8 was asked together with sentence-case labels, and the ruling names only the words. Labels stay in sentence case here (XAG 101); the game's rows are in capitals. ENABLED / DISABLED were applied to every toggle on the same ruling.

### 5. Decisions
*The maintainer, 25 Oct 2026, through the interactive mock-up; the decided spec: `docs\data\UI_SPEC.json`. What later words changed is not repeated: the tabs (O1), the entry (3.1), the module switches (O4).*
1. **The key**: **K** (`autopilot.md` "The autopilot button on the maneuver bar").
2. **The icon**: **a shipped mesh from the start** (an own `.3db` in `EXE\FLvibed\`, the bar's line-art style; the
   glyph design still open).
5. **Semantics**: the game's own (instant apply, DEFAULT per tab; CANCEL, leaving: 6.6) plus "Show advanced".
6. **The autopilot rows and their words**: as mocked. **6b open**: whether `pilot` (the game's `[Pilot]` personality the
   autopilot flies by, `DATA\MISSIONS\pilots_*.ini`; default `pilot_military_hard`) becomes a player row - the maintainer
   asked for an explanation first; the recommendation is the advanced tier only (the presets cover the player's need).
7. **Subtitles**: the new `speaker_colors` key **and** the always-visible preview line.

### 5b. The other decisions of the design round
*25 Oct 2026, the end of the design round.*
The calls of the design round's end (`docs\data\UI_SPEC.json` carries them): the maintainer's
calls through the session (LB picker / wheel, the RS click scheme, X hold turret view, Y the weapon-group cycle (now its tap: `controller.md` 6.4), no "my
attacker", the pad cursor everywhere, the HUD kept informative with badges and the button legend)
and the suggested defaults for the rest (6b `pilot` advanced only; 12 hold View; 13 automatic switching with a
lock; 14 the glyph families (Steam added 5 Nov 2026), confirm = bottom with a Nintendo swap; 17 the New Game prompt locked per save; 18
the LiveSplit client; 19 the prompt bar contextual).
The mock-up is the Feature Tour; keeping it current with a UI change is a reminder, not a duty (12 Nov 2026).
