# The plan to 0.5.0: goals, method, scope decisions

The one plan (adopted 4 Dec 2026 on the maintainer's card, OW 1257): a new idea changes this page, never starts a second one.
OW n = line n of the maintainer's words (`docs\OWNER_WORDS.md`, private). `lane_scratch\` = `..\.flvibed\lane_scratch\`. How the work is
done: `docs\design\working_goals.md`. What is open this week: `docs\STATE.md`.
Three words: the **model** is one plain list of facts (ship, target, cargo...); the **renderer** turns the model into
the picture; an **adapter** fills the model from one source (the game, a save, another program).

0.5.0 is **"B, everything"** (flight HUD, docked windows, menus, the bench's classic and modded holes). Game-rule checks:
**"No, bench carries them"**. The backend: **"Reimplement it from the beginning to be performant, generalized, robust and
capable"**; the mock-ups and the maintainer's decisions fix look and behaviour; the old drawing code is reference only.

## A. The five goals and what DONE means

**1. The bench replaces game testing for HUD and UI work. Completely.** DONE: flight, docked pages, menus, the classic HUD and a
modded HUD are built, seen and checked on the bench, from a made-up case or a real save; rule checks run there through the hidden
game copy (buying and selling live inside the game's exe); no in-game HUD, UI or rule check is left, except a short list the
maintainer approves (section E). What is missing: `docs\design\bench_takeover_gaps.md`.

**2. HUD 2 stands alone: "exactly 0 things from the game's own way of drawing"; any mod; movable.** DONE: while HUD 2 shows, no
game HUD or window drawing is called, in flight, docked and in menus, in both views, on HD Edition and one modded install. A tiny
program with no game draws it from a text file. Every exception is a row of `docs\STOPGAPS.md`.

**3. The HoloHUD look, everywhere.** DONE: every element in HoloHUD form with the maintainer's approving quote, at parity with the
mock-ups or better (OW 1138); both views; the one layout, Corners (Shoulders, Quiet dropped: OW 2135); Small / Normal / Large down
to 800x600; bench report "pending: 0"; game equal.

**4. Reach 0.5.0.** DONE: goals 1-3, one clean run of the approved exception list, a quiet in-game timing near 0.5 ms a frame,
default on at the maintainer's word.

**5. Stop what slows the project.** DONE: one plan, one table of decisions in git (`tools\bench\decided\`) that the bench reads, a
frame that fails by itself when it forgets a decision (`tools\bench\decided_map.h`).

## B. The architecture

```
 the game (any mod) ----------\               +----------------+ --kept shapes + changed words--> screen back end
 bench: hidden game copy ------+--> ADAPTER ->| MODEL (memory; |    (game's Direct3D 8 / bench's own / other)
 bench: made-up case or record (text) ------->|  text on bench)|
 other software, later (its own adapter) ---->| HoloHUD        | <--actions out-- "target this", "buy", "open page"
                                              | RENDERER       |    (the adapter performs them in the game)
                                              +----------------+
```

The backend's four principles:
- **Robust:** a fact that was not read draws as "unknown"; a part that fails goes off alone and the rest draws on.
- **General (binding, OW 2476: a "UI factory" for anything drawn, nothing by hand):** one kit for flight, docked pages and menus; an
  element is data (what it shows, its home, how it gives way). A lint finds no branch on screen size or on install in the renderer.
  Buttons, pop-ups and windows are made from a description, so any install is served. A mod's native windows are caught at the game's
  one control list and redrawn in the HoloHUD look (OW 5 Dec "Also catch mod windows"); ImGui / own-Direct3D windows are kept clear
  of unless a way to replace them is found.
- **Performant:** shapes stay on the graphics card, only changed words are re-sent (OW 1220); in the game the model is memory, never text.
- **Capable:** facts in, actions out. One action ("target this") leaves through the boundary and is performed.

Kept: the bench's text state (one field list for writer, reader and checks: `modules\hud\src\hud2_state_io.h`, the NEW model's) and
the seam to the screen (`core\ui\hud2_kit_backend.h`).

Honest costs: lead marks are HUD 2's own (`core\game\aimlead.h`); world things arrive as screen points; 3D pictures become
outlines; fonts and icon sheets are the install's (`modules\hud\src\h2_picread.h`), house typefaces ship with the mod (licences
checked); hiding the game's HUD stays in the adapter (`modules\hud\src\hudvis.h`).

## C. The road to 0.5.0

**"Build first, fix later, test last"** (OW 2330-2331), in three phases; one starts when the one before it is whole.
1. **BUILD.** A package is whole when everything it names is there, works once in a bench scene or bench world, and `lane.ps1 verify`
   is green. One fresh review a package, at its end. It holds the merge only for: a crash, a save or a file of the player's harmed, a
   function lost, a decision of the maintainer's broken, the next package blocked. Everything else is one line in the FIX LIST
   (`lane_scratch\fix_list_050.md`). An approval covers what was shown, never drops a wish (OW 2483).
2. **FIX.** The fix list, worst first; the rows of `docs\STOPGAPS.md` with an exit before the release; the looks not yet approved.
3. **TEST.** All tests at the end (OW 2673): the unit tests and nets, the in-game checks, speed; what they find is fixed; player
   notes; the maintainer tests the build in their own game (OW 2612); the release on their word "Publish" alone (OW 2593).

**Where the phases stand (22 Dec 2026).** BUILD is whole: all 16 packages (F1-F3 flight HUD, W1-W3 and M1-M3 windows and menus, H1-H2
installs, B1-B2 bindings, X1-X3 bench and mod windows) and those added later. The beta of 21 Dec went into the maintainer's game;
their 30 findings (OW 2616-2651) and later notes are packages of FIX. On main: the way in the world, the map, the
list in calm flight, the side chat, menu parts, the last older boxes, the camera's jerks, the held target's block, the allies' list, the pad's
boxes, the pages' fades. What is left: `docs\STATE.md`.

**The unit numbers in code comments** ("plan_050 unit 5") are this plan's first units: 1 net map, R research, 2 model and
renderer, 3 houses and typefaces, 5 the game's adapter, 8 the middle of the screen, 9 target and travel marks, 10 edges, 11 LB, 12 the
arch's finish, 13 the window kit, 14 docked pages, 15 Neural Net pages, 16 menus, 17-20 bench checks, P speed.

## D. Decisions stop being forgotten (light)

Every answer is quoted in OW; the decided table is in git (`tools\bench\decided\`) and the bench reads it.

## E. The exception list

"Try all first" (4 Dec; `lane_scratch\research_050\report.md` section 6): every in-game check (multiplayer screens, network log, fault
and device checks, the player's own start) is tried as a bench row, then ONE card with what failed; the rest stays a short check
before a release (`docs\design\goals.md`). Unsure: how well an unseen modded HUD hides.

## F. After 0.5.0
- **An unforgiving prune and refactor** ("no stone unturned"; OW 6 Dec 03:28), the older HUD 2's code first.
- **Checks on specific mods and tools** (flathack's tools, REM, STRATOSPHERE...): never support by hand (OW 2476), ideally after the
  refactor. **REM's Modern windows** (OW 2159) are carried by HUD 2's pages, in a later REM version.
- **The rebuilt game**, the Freelancer-Decomp fork (OW 2354). **FLRocket and other languages** (OW 1130).
- **Sound-off cues, tap-once LB** (OW 2102): design only, not promised. **Lock-LB setting** (OW 2109): not in 0.5.0.
- A playthrough on a real gamepad (OW 1127).

## Forgotten features
The wishes approved and then forgotten (OW 1992-1993, 2479) are all built: whole HUD hidden, no cutscene bars, whole names, launcher
marks, LB extras, the slowing cue as cruise ends (OW 1056), flicker warning, glitching (OW 1679), generator lost, low-hull heartbeat, afterburner flare
(OW 1678), shield flowing back (OW 1712), the target's own patterns (OW 1362), the contextual panel with cargo scan (OW 652), the
two rings (OW 2509), the threat scope in the target list (OW 1163, 1172, 2536), lane rings and time (OW 961), one radio speaker,
English over dubs (OW 488), energy band and the speaker as a hologram as settings (OW 1245, 1276).

## Scope decisions of 18 Dec
- **Difficulty** (OW 2100): New Game choice of the game's four levels (`core\game\difficulty.h`); every load has it.
- **Repeated stat lines** in item cards: no setting (OW 2378, over 2101).
- **Field of view** (OW 2102-2104): `core\game\fov_rules.h`.
- **Calm HUD motion** (OW 2102, 2105, 2165): subtitles cut, names stay; news ticker unaffected. Target list names: whole at every
  size, none cut or sliding (OW 2224-2231, over 2129).
- **Controller bindings screen** (OW 2106): flight + autopilot rebindable (OW 2107; menus, bases, dealers, map optional);
  LB-layer actions on any button (OW 2108); the LB layer itself movable, nothing locked: defaults, custom presets, reset (OW 2136);
  fire toggle as an option (OW 2110); Menu held 2 s opens the game menu only while no button reaches Pause (OW 2142).
- **Subsystem targeting** (OW 2096): in HUD 2's contextual top-right panel, K&M buttons, pad binds.
- **Colour-blind presets, Dark Mode** (OW 2096; Off and On only: OW 2434). Other accessibility after careful study (OW 2102).
- **Four REM ideas** (OW 2065): retract to title, switch any element, refire time by ammo, colour-blind presets.
- **Docked pages: no fallback to the game's windows** (OW 2148) (multiplayer: on, logged untried, OW 2147).
- **A mod changes a function a page needs** (OW 2158): adapt first; HUD 2's own copy as fallback.
- **HD Edition 0.8 the base; its install choices as options in the game** (OW 2313).
