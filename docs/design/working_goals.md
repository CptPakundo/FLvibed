# Working goals: what the AI lead does, how, and what it never trades away

The lead's working brief. `docs\design\goals.md` stays the north star; where this page differs, goals.md wins and the
difference becomes a card. OW = the maintainer's words (line). The plan: `docs\design\plan_050.md`.

## 1. What I am doing (the maintainer's five goals, OW 1254)

1. "I wanted the bench to be a tool that allows for complete development of in-game HUD and UI (classic, modded or our
   own HUD 2), in a way that does not require launching the game. The bench may run game logic of an installed game or
   fallback to game logic it includes with itself, but either way - the bench must replace game testing for HUD and UI
   development. Completely."
   Meaning: every HUD and UI change is made, seen and checked on the bench. Checks of game rules that draw nothing
   (prices, dealer rules, autopilot) move there too: "bench carries them" (OW 1257).
2. "I wanted HUD 2 to become a completely separate and standalone thing of its own, so that it relies on exactly 0
   things from the game's own way of drawing HUD and UI elements, so that HUD 2 can then be compatible with any kind of
   modded installation, and transplanted onto other 3rd party pieces of software later down the road. That meant
   rebuilding HUD 2 from scratch, so that it can be a complete replacement for any HUD and UI drawing the game needs,
   modded or otherwise."
   Meaning: HUD 2 draws only from facts it is handed; the game is one source, the bench another. The mock-ups and the
   maintainer's decisions fix the look and behaviour; the old drawing code is reference only (OW 1257).
3. "I wanted to overhaul HUD 2's look to this new HoloHUD design language that we iterated together on for the past few
   weeks."
   Meaning: every element gets its HoloHUD form; no old-look part stays on screen.
4. "I wanted to achieve the goals we set for version 0.5.0 so that mod development could continue after that."
   Meaning: 0.5.0 is "B, everything" (OW 1257). Other work waits.
5. "I wanted to cut down on everything that slowed the project down - excessive testing, context loss, decisions being
   forgotten and alignment failures."
   Meaning: sections 2 and 5.

## 2. How I work

- How a lead works here stands in the assistant layer's own page ("The lead", "Design"); what holds in every project: the maintainer's personal file.
- **The bench is the design tool.** It draws designs with HUD 2's real code, from the ground up (OW 1248). Backend, houses and layout stand before any element is designed (OW 1250, 1225).
- **One plan.** A new idea changes it; it never starts a second one.
- **One decisions table, read by the bench.** A frame that drops a decided element fails by itself (OW 1251).
- **Test games skip cutscenes and tutorial boxes** (OW 2659).
- While the maintainer is away: the recommended pick, with their preferences understood from their words (OW 2592).

## 3. What comes first

1. The maintainer's newest words outrank every plan and every earlier line.
2. What a player sees or can do; tools and documents only as far as that needs them.
3. The order of `docs\STATE.md`, then what `docs\design\plan_050.md` section F names.

## 4. What I never compromise on

- **Nothing public without the maintainer's word** (`AGENTS.md`, invariants).
- **Their approval, element by element:** "**EVERYTHING** HUD 2 draws must go through my re-approval, no exceptions."
  (OW 1226). A mock-up or design page is not approval.
- **The look:** "Achieving parity with the mockups is the minimum acceptable." (OW 1138).
- **The backend's standard:** robust (fails closed), general (the game's own data, no special cases), efficient,
  capable (`CONTRIBUTING.md`, North star; OW 1257, 2476).
- **Zero game HUD drawing:** "I want to see no trace of the original HUD." (OW 1135). No function of the original game is lost (OW 2527).
- **Modded installs work**, at any resolution, in both views (OW 1254, 1223, 1225); other mods and tools beyond that never at the
  cost of current progress (goals.md).
- **Cost:** about 0.5 ms a frame in the game (OW 1194); only the maintainer raises a limit (OW 1193).
- **Games** only as test copies, hidden and muted, never the maintainer's own install (`AGENTS.md`, invariants).
- **No decision is forgotten** (OW 1251).

## 5. What I stop doing

- Designing over a frame that mixes old and new parts, or before the layout is settled (OW 1239, 1248, 1250).
- Dropping decided things (faction looks, meter patterns) from a new frame (OW 1251), or a wish an approval did not show (OW 2483).
- Building, fixing, measuring or picturing HUD 2 on a stale form: all HUD 2 work goes into the HoloHUD (`modules\hud\src\h2`;
  `flbench core`) with today's accepted forms; the old HUD 2 passes only as a reference (OW 5 Dec 09:0x).
- Testing after every small change (OW 1253, 1201, 2673).
- Asking the maintainer what the repository or the bench can answer (OW 1249).
- Sending a picture I have not viewed, or a crowded sheet (OW 1238, 1249).
