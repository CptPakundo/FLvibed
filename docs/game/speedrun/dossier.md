# Leg dossier: the top-3 any% runs vs our autopilot, leg by leg

What this is (user, 22 Oct 2026): one page per speedrun leg to steer the Advanced Autopilot's training towards the goal -
**match or beat every leg of the top any% run, per leg and run-wide**. Per leg: what happens, the times, how each
runner makes the time, what our autopilot does there, and the ranked things to copy or fix. Legs as in `docs\data\LEGS.md`
(speedrun.com IL boundaries: accept = the offer popup closes; land = the docking animation's last frame).

**Times blocks are generated - never type numbers between the `legtimes` markers.** `node tools\research\legtable.js` (run by
`tools\test\harness\flleg.ps1` after every leg) fills each mission leg's block from `docs\data\legs_reference.tsv` (the three
runs, best of 3, scene-free) and `research\experience\legs\legs.tsv` (our PASS runs from the leg's start save, with the
personal-best chain). L00 and the FT legs have no autopilot leg yet: their small tables are static (the runs' `legs.tsv`).

**Numbers in the prose are dated evidence**, not live state: section seconds come from
`research\evidence\speedrun\topics\navigation\sections.tsv` (our best leg runs as of 22 Oct 2026 vs the runs), the
autopilot's state from `modules\autopilot\docs\AUTOPILOT.md` at commit 4c7d3fe (items marked *untested* there are untested here).

**Keeping it current:** when a training result, a new leg best or a user correction changes the picture of a leg, add a
dated one-line note under that leg's "Key notes for training" (newest first) and correct the bullets it outdates. The
user's reading of footage outranks every automated reading (`reference\calib\CALIBRATION.md`); a behaviour claim from the
traces counts only after its frames were looked at (cite the sheet).

Evidence shorthand (all under `research\evidence\speedrun\` unless a path says otherwise; `v=` = video seconds of that run):
| Tag | File |
|---|---|
| R1 / R2 / R3 | `runs\run1_TM4S13\` / `run2_OldOak\` / `run3_SydMontague\` (`notes.md`, `legs.tsv`, `economy.tsv`, `loadouts.md`) |
| NAV | `topics\navigation\sections.tsv` (section gaps), `notes.md`, `docks.tsv` |
| CMB | `topics\combat\notes.md`, `fights.tsv` (22 fights x 3 runs) |
| REF | `reference\` - `ref.py <leg> [<section>]` (`research\tools\ocr\.venv\Scripts\python.exe -I`), `sections_dense.tsv`, `data\verified_desc.tsv`, `frames\` |
| BEH / CAL | `reference\motion\behaviours.md` (frame-backed manoeuvre rules) / `reference\calib\CALIBRATION.md` (user corrections) |
| SR / IDEAS | `docs\game\speedrun\README.md` (V1-V11) / `docs\design\hud2.md` (A1-A33) |
| AP / LEGLOG | `modules\autopilot\docs\AUTOPILOT.md` / `research\experience\legs\legs.tsv` and the run folders beside it |

Reading rules that apply everywhere (CAL): the HUD target distance is a **surface** distance (0-M against a hull); the
vanilla HUD's left strip box is **thruster energy**, not the throttle; "MOUSE FLIGHT" is a steering toggle, not an
autopilot state. Run 3's in-view target labels and its Catapult / mine counts are weak (REF README accuracy table):
runs 1 / 2 are used for those fields here.

## Index: the biggest lever per leg
| Leg | Title | Biggest lever (details in the leg) |
|---|---|---|
| L00 | The Freelancer Arrives | Esc every room scene; shop in the accept visit (chain not built) |
| M01a | Escort to Pittsburgh | the two fights (Order wing, Rogue lane ambush) and the last lane / ring |
| M01b | Defend XT-19, Raze the Rogue Base | unsplit (no log): rerun with logs; platforms only |
| FT1 | First Money Gate | micro-trades on M01's own path or one depot pod; level-up fires on the transaction |
| M02 | The Unity, Cosmo and Ashcroft | Ashcroft: cruise chase + engine kill to fire; scan Cosmo at once |
| FT2 | Ship and Kit for M03 | ship upgrade + level-up by a buy / sell; hold management |
| M03 | Artifact Smuggling | Willard fight, CA Minor companion shed, transport 2's artifact pods (money) |
| FT3 | Balboa Wreck and Manhattan | wreck / pod loot fires the gate in space |
| M04 | Escape from Liberty | fly straight to Mactan (hunters come to you); Leeds hole -> Leeds |
| FT4 | Optronics to Cambridge | one big trade, Crusader route choice |
| M05 | Sprague and Baxter | leave the post-Baxter fight on the kill; no hole / gate hold-shorts |
| FT5 | Diamonds, Gold and Torpedoes | trade chain + torpedo launcher / CM dropper |
| M06 | The Race and Glorious | Glorious defence and the gunboat with torpedoes, dock on the banner |
| FT6 | The Order Revealed (Leeds) | room scene only: Esc |
| M07 | Through Rheinland to Kusari | fleet fight in the battleship's lee; rerun with logs |
| FT7 | Gold to New Tokyo | one trade + Barracuda (run 1) |
| M08 | Tekagi's Transport | fly at the Honshu hole, not the waypoint (script goal) |
| FT8 | Light Arms to Kyoto | one sale fires the level-up |
| M09 | Tekagi's Arch | the Tekagi patrol and the generators (hold-and-salvo) |
| FT9 | Kyoto Restock | offer + ammo only |
| M10 | The Experimental Shipyard | experimental ship from inside its core; the Osiris dock stall |
| FT10 | Aboard the Osiris | room scene only: Esc |
| M11 | Prison Break | base stops, the satellite at 0 m, the Order ships after the prison |
| FT11 | Orillion's Briefing | room scene only: Esc |
| M12 | The Nomad Lair | ignore "destroy all Nomad ships" - fly to Toledo; the 600 s collapse clock |
| FT12 | Toledo | room scene only: Esc |
| M13 | Into the Dyson Sphere | Nomad battleship at 0 m, barrier / city generators by hold-and-salvo |

---------------------------------------------------------------------------------------------------------------------

## L00 - The Freelancer Arrives
New Game -> the Freeport 7 intro movie -> Manhattan arrival -> Juni's bar scene -> Accept "Mission 1" (Juni, Manhattan
bar). No flying. The runners' leg is mostly unskippable vanilla scenes; on HDE the intro skip and Esc on room scenes
remove almost all of it. The equipment dealer visit before the first launch belongs here or in M01a, depending on the run.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 228.7 | 139.6 | 143.0 | 139.6 |

autopilot: not built yet (FT1 money step probe only). The one chain attempt from New Game (22 Oct 09:02) failed in M01a
("You never entered formation", LEGLOG).

**How each runner does it**
- Run 1: watches the intro + arrival (v=12-170), manual save + load to skip the walk-in (v=175-187), bar scene watched,
  accept v=240; sells 3 nanobots + 3 batteries (+1,200), buys a Justice Mk II (R1 notes (c)).
- Run 2: quits to the main menu after the first loading and loads the Manhattan autosave (v=72-90) = intro skipped,
  Esc + load at the offer (v=142): the fastest L00. Sells bots / bats, Justice Mk II **and 20 Water at 15 for
  Pittsburgh** (the first micro-trade, R2 notes (c)).
- Run 3: intro unskipped (v=13-80), menu juggling, Juni scene watched; **11 Javelins right after the accept** (v=157-162,
  R3 legs.tsv).

**Our autopilot**
- Not built as a leg. The pieces exist: Esc skips room scenes natively, `Complete-FLBaseStory -AcceptStory` talks /
  accepts, the dealer is driven natively. Intro movies are optional in HDE.

**Key notes for training**
1. On HDE this leg should take seconds, not 140: skip the intro, Esc the arrival and Juni scene, accept (SR V8).
2. Shop in the same visit: sell the starter nanobots / batteries, buy the guns / launcher of the plan, and **buy the
   first trade cargo here** (run 2's Water) so FT1 needs no detour (SR V6, A1, A28).
3. Fix the M01a formation failure seen in the newgame chain before timing L00 + M01 together (LEGLOG 09:02).

## M01a - Escort to Pittsburgh
Launch from Manhattan (the 77 s M01 space-enter scene, unskippable), kill the Order wing near Manhattan, fly to the TL146
lane, form up with the transport USV Brandt, ride the lanes, kill the Rogue lane ambush, re-enter formation, take the last
lane and land on Pittsburgh. Lane entry is a race with the script (Brandt must be within 2000 m of the lane).

<!-- legtimes:M01a:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 417 | 423 | 409 | 409 | 409 | 479 | 70 |

Our personal bests (full leg): 517 (10-22 08:03) -> 515 (10-23 15:27) -> 511 (10-28 17:35) -> 509 (10-28 23:37) -> 479 (10-29 07:52) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M01a:end -->

**How each runner does it**
- Run 1: Order wing v=339-400 with the Starflier's 3 Justice guns, Fort Bush lane at v=440 straight after the last kill,
  formation with Brandt, Rogues at the lane v=544-597, dock v=640-657 (R1 notes (c)).
- Run 2: Order wing in 57 s (v=243-300) near Manhattan without a trip, lane at once (v=343), Rogue ambush 445-495, dock
  v=565 (R2 notes (c)). Carries 20 Water for Pittsburgh (sold there at 30).
- Run 3: the fastest M01a (409 s): fights 78 s / 56 s, docks v=562.5 (R3 notes (c)).
- All three: wing kill 57-61 s, waypoint cruise 17-18 s straight, Rogue ambush 53-64 s (NAV rows M01a).

**Our autopilot**
- PASS from the Manhattan accept save Save7e1c. Section gaps (NAV, AP run 2026-10-22_0755_M01a_i3): base 28.5 s
  (Juni talk, restock, launch) vs ~10-15; fight 62 s then **34 s "Awaiting"** until the waypoint (+17); the waypoint
  leg detoured (378 blocked frames, +13.5); Rogue ambush 69 s + 15 s (+31); last lane + Pittsburgh ring 61 s vs 29 (+32;
  the runners' last split may hide a lane skip - to check).
- The Pittsburgh ring has a scripted wait all runs share (16-24 s inside the ring; NAV notes rule 6).

**Key notes for training**
1. Rogue lane ambush (+31 s) and the Order wing (+17 s): fighter fights at runner pace - nearest first, afterburner
   pursuit, no 34 s idle after the last kill (start travel on the kill, A20 / A30).
2. Last lane + ring (+32 s): check in a sheet whether the runners skip the last lane; then fly the ring straight in.
3. The TL146 waypoint (+13.5 s): one straight cruise line; the detour came from blocked frames (geometry guard).
4. Lane entry on the script's distance condition (Brandt within 2000 m), not on the comm (A4).

## M01b - Defend XT-19, Raze the Rogue Base
From Pittsburgh: launch, form up with the LSF fighters, defend station XT-19, cruise toward Manhattan along the waypoints
while scripted fighter waves come (Beta-4 rescue), then the Rogue base appears: shoot only its two weapon platforms; the
base explodes in a space scene; the leg ends on "GAME SAVED". The WR's lead here is flight time between the waves.

<!-- legtimes:M01b:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 457 | 476 | 472 | 457 | 457 | 634 | 177 |

Our personal bests (full leg): 648 (10-22 05:41) -> 634 (10-30 15:11) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M01b:end -->

**How each runner does it**
- Run 1: Pittsburgh shop 19 s (sells the M01a loot, **buys a Javelin launcher + 40 missiles**), launch 16 s, to XT-19 85
  s, defend 61 s, three waypoint legs of 62 / 62 / 10 s with fighter waves of 41 / 25 / 21 s, **platforms only** 32 s
  (v=1060-1092), explosion scene 18 s (R1 P2.1 table).
- Run 2: load on landing (King's scene), sells Water (+300), **buys 20 Boron at 120 for Manhattan**; XT-19 683-750,
  Beta-4 816-858, base: scrambled fighters then only the two platforms (v=977-1005) (R2 notes (c)).
- Run 3: XT-19 fighters v=672, waypoints 775-938, platforms only v=956-1011 (R3 notes (c)). Guide: at the Beta-4 comm turn
  ~120 deg left toward the dark clouds where the base spawns (SR section 3).

**Our autopilot**
- PASS from Save5f61, = the old script's time. **No FLController.log in the best run** (transcript: base 32 + space 616),
  so the gap is not split (NAV row M01b).

**Key notes for training**
1. Rerun M01b with logs to split the gap; until then the likely causes are the same as M01a: idle after
   wave kills, slow fighter fights, waypoint legs not flown at cruise.
2. Platforms only at the base (kb and all runs): hold-and-salvo applies to weapon platforms (`static_hold`).
3. Buy the Javelin / missiles at Pittsburgh in the leg's base stop (all runs carry missiles from here).

## FT1 - First Money Gate
After "GAME SAVED": reach net worth +3,500 over the M01 end, then the M02 offer appears on the next dock (Manhattan bar,
Lonnigan / Juni). The level-up fires on the dealer transaction or the cargo pickup itself, never needing a reload (SR V6).

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 216.5 | 219.5 | 357.5 | 216.5 |

autopilot: not built yet (FT1 money step probe only).

**How each runner does it**
- Run 1: ignores "fly to Pittsburgh", lanes to Fort Bush, **shoots one pod of the DSE H-Fuel depot** (v=1240-1249, 16
  H-Fuel, LEVEL 3 at the pickup), lanes to Manhattan, buys the Patriot inside M02 (R1 notes (c), economy.tsv).
- Run 2: no depot, no ship: **the Boron bought at Pittsburgh sells at Manhattan (155) and LEVEL 3 appears at once
  (v=1245)** - two micro-trades on M01's own path (R2 notes (c)).
- Run 3: waits ~50 s in the Pittsburgh ring queue (v=1079-1134), buys a Rhino, kills a transport on the way, shoots the
  depot's pods with Rogues fighting nearby as cover (v=1262-1294, LEVEL 3 in space v=1293) (R3 notes (c), (f)).

**Our autopilot**
- Probe PASS (22 Oct 07:47, i6): Trenton Outpost, 15 Light Arms (all that fit) -> gate cleared, M02 offered; docking
  alone did not fire it, the buy did (`Invoke-FLMoneyPlan`, LEGS.md). ~170 s to Trenton.
- Depot probe (Fort Bush): the pods open, but the lawful depot's attitude fell 0.65 -> -1.00 in 7 s, police and pirates
  attacked, the Starflier died (LEGS.md "Free-time legs").

**Key notes for training**
1. Carry the trade from the previous base (run 2: Water out, Boron back): no detour, the gate fires on the sale (A1, A2).
2. Do not shoot lawful depot pods without cover (our probe); run 3 did it with Rogues fighting around (A5).
3. A buy can fire the level-up too (FT2 run 2, FT8): the cheapest dealer transaction that crosses the gate.

## M02 - The Unity, Cosmo and Ashcroft
Manhattan -> lanes -> Colorado gate (King must follow) -> scan nearby ships until Cosmo -> disable Cosmo's engines (scene)
-> lane at "GAME SAVED" -> help defend Pueblo -> the marked ship -> Rogues -> follow Ashcroft, tractor his life pod ->
the long open cruise to the New York gate -> Fort Bush Rogues -> land on Battleship Missouri.

<!-- legtimes:M02:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 876 | 928 | 896 | 876 | 876 | 1099 | 223 |

Our personal bests (full leg): 1134 (10-22 08:54) -> 1128 (10-28 23:05) -> 1109 (10-29 13:25) -> 1099 (10-30 16:28) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M02:end -->

**How each runner does it**
- Run 1: Patriot + 3 Justice Mk III bought inside the leg, launch cinematic cut by a load (v=1352); Colorado gate v=1498
  at cruise; early scan v=1553; Ashcroft 1860-1886 (26 s incl. the pod); open cruise to the NY gate 152 s; **Fort Bush
  Rogues attacked at once** (v=2110-2150) (R1 P2.1 table).
- Run 2: **Ashcroft: chase at cruise 114-180 m behind, engine kill at v=1845 (283 -> 269 m/s coast), guns online at
  cruise speed, he ejects ~v=1850** (`R2\frames\key\q_ashcroft.jpg`, R2 P4); flies the whole mission at hull 0.34.
- Run 3: Cosmo kill for artifacts tried and abandoned (v=1665-1690); Ashcroft pod tractored v=1954 (R3 notes (c)).
- All three: Ashcroft dead in 18-21 s after an engine-kill coast (CMB fights.tsv, `CMB frames\d10_r2_ashcroft_ek.jpg`).

**Our autopilot**
- PASS from Save05c7 (lead-stall nudge at the Colorado gate). Gaps (NAV, 2026-10-22_0835_M02_i3): **Ashcroft +102 s**
  (travels to a point, eta 112 s, before fighting); **scan +48 s** (holds 69 s waiting for Cosmo); marked ship ->
  Rogues +43 s (follows the marked ship 67 s, then 4.7 km into the fight); Colorado gate +30 s (shortcut-rush stopped 11 s
  at the entrance); Cosmo scene -> lane +24 s.
- Faster than every runner on the 30 km NY-gate cruise (102 vs 118-126 s) and the Cosmo fight.

**Key notes for training**
1. Ashcroft (+102 s): chase at cruise, engine kill 110-230 m behind to fire while coasting at cruise speed (A22, CMB R6).
2. Scan Cosmo at once (+48 s): the script advances on the scan (NAV rule 7, A21).
3. Marked ship / Rogues (+43 s): go to the fight at cruise; pre-aggro the Fort Bush Rogues while neutral (A6).
4. No hold-short at the Colorado gate (+30 s): request at once when no NPC is locked in (A23); King must still follow.

**Per segment: M02.ashcroft -> M02.pod (the Rogues fight's end and the follow; 30 Oct 2026, `ref.py M02`, LOOK L2's
probe, the look-ahead plan 8, private)** - our pod segment 114-131 s (sd 5.6) vs par 22; our Rogues gold 26 s UNDER
par - the runners spend those seconds placing themselves.
- WHAT: the runners do not kill the 4th escort themselves. They bring it low (r1 Dowling and r3 Harrison left at 0.09
  hull; HUD kills 1 / 2 / 1 in the section) and leave it to King and the police. **12-17 s before "Follow Ashcroft" they are
  already cruising at ~300 m/s** (r1 +29 s 17 s C, r2 +40 s 12 s C, r3 +28 s 16 s C of 46 / 52 / 60 s). When the 4th
  escort dies, Ashcroft spawns at (-28500, 0, 51100) and they are close: r3 843 m. They stay on him in cruise at 110-260 m
  (r1 98 % cruise, 213-1305 m; r2 114-214 m and an engine-kill coast at +27 s, 269 -> 218 m/s; r3 45-173 m). Javelins: r1 2,
  r3 1. Pod at +21.5 / +28.5 / +18 s.
- HOW: guns and missiles bring the escorts down from 100-700 m at engine speed and afterburner. A cruise charge (5 s at
  ~80 m/s) starts while the last escort still lives. The follow is all cruise speed, with an engine kill to fire.
- ADVANTAGE: they are in cruise near his spawn when he appears, so they catch him during his own ~8 s charge (LOOK L2's
  probe: 75 m/s at 0.8 s, 294 m/s at 9 s). After that it is a chase at equal speed: we start 4.6 km behind at rest, cannot
  close, and meet him only at his run point (~107 s).
- RISK (vanilla 1.1 vs HDE): the step waits on the 4th escort's death by anyone (`Cnd_Destroyed Escort, 4`). Left to the
  NPCs, it may take longer or stall. `nag_battle3` (`Act_NagDistLeaving` King 5 km, NAG_ALWAYS, 13093) fails a ship more
  than 5 km from King during the fight. Ashcroft has no hull floor against the player (L2 probe), so an early kill below
  35 % is safe for the script (`ashcroft_dead` fires on any death). HDE's full-damage explosions: a Javelin at 110-230 m is
  expected to be outside its blast (inferred, not tested). Unverified: who kills the 4th escort in each run (no frames read), and how far each run is from the
  spawn at the banner (r3 only).

## FT2 - Ship and Kit for M03
Missouri -> (money) -> Manhattan story step "meet Juni on CA Minor" -> California gate -> CA Minor bar -> accept M03.
Gate +5,200. The runners also buy their M03 kit here (ship, Slingshot, shield, thruster).

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 432.5 | 481.5 | 475.9 | 432.5 |

autopilot: not built yet (FT1 money step probe only). The CHAIN stalled at FT2: the hold was full of Light Arms (LEGS.md).

**How each runner does it**
- Run 1: Fort Bush depot again (25 H-Fuel fills the Patriot, LEVEL 5 v=2302), Manhattan touch with two quick loads,
  California gate, sells the H-Fuel at CA Minor x425 inside M03 (R1 notes (c)).
- Run 2: **buys 20 H-Fuel at Missouri -> LEVEL 5 -> sells them back** (v=2196-2208), buys the **Defender** (old kit sold in
  Cargo Transfer to cut the price), depot pods, Slingshot at Manhattan, CA Minor kit (R2 notes (c), P5).
- Run 3: level 5 in space after Missouri (v=2390); **the one instant gate jump by formation with a docking NPC in 47 gate
  entries** (California gate, v=2596-2600.5, `NAV frames\r3_2588_instant_gate.jpg`) (NAV notes (2)).

**Key notes for training**
1. A buy-and-sell-back at the first dock fires the gate with no travel (run 2, A2).
2. Plan the hold: sell / jettison cargo the plan no longer needs (our chain stall; run 1's Balboa hiccup, FT3).
3. The formation jump pays only at busy gates (30-75 s per campaign); our queue shortcut covers it (NAV notes (2)).

## M03 - Artifact Smuggling
CA Minor -> lane -> Magellan side: escort the transport convoy past the buoys, defend it from the Outcasts (shoot transport
2's cargo pods for artifacts - transport 1 destroyed = fail) -> Willard -> back: Valkyries, CA Minor (dock first, before
Juni) -> Walker to Willard -> the Rheinland pirates at Willard -> Juni pays in space ("MISSION RESULT: SUCCESS").

<!-- legtimes:M03:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 780 | 766 | 763 | 763 | 763 | 861 | 98 |

Our personal bests (full leg): 919 (10-22 08:20) -> 901 (10-23 08:37) -> 896 (10-24 10:34) -> 885 (10-24 14:16) -> 872 (10-29 14:23) -> 869 (10-29 15:38) -> 861 (10-30 15:10) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M03:end -->

**How each runner does it**
- Run 1: CA Minor shop inside the leg (Adv. Stunpulse + Slingshot); at the Outcast attack **parks at 7 m beside transport
  2 for 10 s and shoots 4 artifacts out** (CMB fights.tsv); Willard 8 s; CA Minor approached **holding cruise: Juni 168-345
  m -> 1.3-1.7 km behind, docks first** (v=3116-3140); then sets a waypoint on the Balboa wreck while the payment is due
  (R1 notes (c), P2.3).
- Run 2: pods shot at point blank v=2885-2914, 12 artifacts tractored; **engine kill at ~3.5 km from the CA Minor ring at
  cruise, Juni 100 m -> 1.7 km, docks first** (v=3182-3195, `R2\frames\key\ek_caminor.jpg`) (R2 notes (c), P4).
- Run 3: transport pods v=2990-3030 (+46.6k later at Manhattan; the runner's YouTube answer), Willard Rheinlanders to the
  payment in 52 s (NAV, R3 notes (c)).

**Our autopilot**
- PASS from Save1e7d (objective mode, the first mission it flew alone). Gaps (NAV, 2026-10-22_0804_M03_i5): **Willard
  Rheinlanders -> payment +96 s** (119 s fight + 30 s follow); Valkyries launch section +34 s; Willard approach +21 s;
  base stops Willard +18 s, CA Minor +16 s; **CA Minor dock +14 s (request at 354 m, reply 3 = queued, Juni in the bay
  first)**.
- No artifact pods (money layer not built).

**Key notes for training**
1. Willard fight (+96 s): fighters first, gunboats last at 0-300 m, nanobots only after real hull loss (CMB R9); keep a
   Rheinlander alive until the bombers spawn (softlock guard, A7).
2. Companion shed at CA Minor (+14 s): hold cruise to the ring or engine kill at cruise 3-4.5 km out (A3, NAV (3)).
3. Base stops (+34 s over two): launch the moment the story step allows; no room tour.
4. Run-wide: transport 2's pods (0-10 m beside it, 10 s) fund FT3 (A5); only when the money planner wants them.

## FT3 - Balboa Wreck and Manhattan
After Juni's payment: loot the Balboa wreck in the Willard ice field (20 Cardamine + Pyros guns) and/or sell the M03
artifacts at Manhattan; Manhattan's M04 offer scene (Juni, autoplay). Gate +7,000.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 473.0 | 467.5 | 339.2 | 339.2 |

autopilot: not built yet (FT1 money step probe only).

**How each runner does it**
- Run 1: Balboa: Cardamine 17 + 3, 2 Pyros Type 2 + Pyros turret; **hold full: jettisons 3 H-Fuel (~14 s hiccup,
  v=3436-3450)**; watches the Manhattan arrival scene (78 s) (R1 notes (c), (f)).
- Run 2: jettisons Oxygen / Scrap, Balboa wreck v=3485-3523, **LEVEL 7 in space within seconds of the tractor**
  (v=3512); long lane route back; offer scene played 85 s (R2 notes (c)).
- Run 3: no wreck: straight to Manhattan, artifacts + loot sold 35,570 -> 82,169 (+46,599) (R3 notes (c)) - the fastest
  FT3 because the money came from the M03 pods.

**Key notes for training**
1. Cargo picked up in space fires the gate (A2): the wreck or pods clear +7,000 without a dock.
2. Run 3's route (pods in M03, straight to Manhattan) beats the wreck detour by ~130 s.
3. Free the hold before looting (run 1 lost 14 s jettisoning).

## M04 - Escape from Liberty
Manhattan -> West Point lane with King and Juni (required for the Benford trigger) -> the Navy turns hostile (Unity) ->
Ithaca -> Benford (room scene + station attack) -> Magellan gate -> bounty hunters -> Mactan -> Rheinland assault wing ->
"Fly to the Leeds jump hole alone" -> Leeds hole -> land on Leeds. The Benford room scene (~200 s) is Esc-skippable on HDE.

<!-- legtimes:M04:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 1036 | 1014 | 1019 | 1014 | 813 | 974 | 161 |

Our personal bests (full leg): 1043 (10-22 08:42) -> 993 (10-23 16:10) -> 974 (10-24 23:38) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M04:end -->
(docs\data\SPLITS.md counts the same PB run as 970 s: the splits run from the leg's accept, the 974 s here is the leg
script's total in `legs.tsv`.)

**How each runner does it**
- Run 1: shops in the leg (sells artifacts / Cardamine, Rhino, **80 H-Fuel x360 for Mactan**), Benford watched 200 s,
  Magellan gate with **cruise held - Juni (38-58 m) brakes at the gate, he goes through alone**; bounty hunters opened
  while neutral at 192 m; **Mactan: 80 H-Fuel x516 = +41,280 in 5 s of base time** (R1 notes (c), P2.3; CMB).
- Run 2: hunters opened on at 1.9 km; no companion shed needed at Mactan - the fight separates Juni (R2 P4).
- Run 3: **engine kill at 3.1 km from the Magellan gate at cruise, coasts at ~280 m/s, Juni falls back** (v=4497-4510,
  `R3\frames\k_4500_ek.jpg`; runner's YouTube answer) (R3 notes (c)).
- All three: after the Magellan gate "Fly to Freeport 4" - **they head for Mactan**; Mactan Base is the selected target
  and the hunters meet them ~2 km from Mactan (REF M04 section targets; `reference\frames\r2_4595.0_M04_60s.jpg`).

**Our autopilot**
- PASS from Save6380 (survival stance). Gaps (NAV, 2026-10-22_0824_M04_i5): **bounty hunters -> Mactan +123 s** (escort-mode
  fight 62 s, then 60 s back to Mactan with 59 detours, 11 s hold) - although the FP4 section itself is -38 s; Leeds hole
  -> Leeds ring +48 s; assault wing -> hole +38 s; Benford / FP4 faster than the runners.
- Magellan gate: queued (reply 3) after a rush, 42 s vs 33 (+9..16 s) - no shed.

**Key notes for training**
- 2026-10-29 (the maintainer): **up to the jump after Benford no kill buys time** - survive, no hull loss, stay near the next
  objective (the lane out of Manhattan); kills matter only after that jump. The runners agree (ref.py M04): "Destroy the
  Battleship Unity" kills 0 / 2, hull lost 0.0-0.04; R1 65 % stopped at the Unity's hull (target 0 m), R2 135-139 m/s at
  280-330 m; batteries 9-10 burned, no hull. The script waits for Walker's wing to kill the Unity (`Cnd_Destroyed`) and
  its comms - our M04.unity / lane2 are at par. Benford: the fast dock rammed the station at 282-299 m/s every gate
  (`bay_arrive`, 29 Oct); lane3 +25 s: lane entries at 200 m/s bump Juni / the escorts (57-258 m).
- 2026-10-24 23:55 (set s13b, M04 x2 on 3 instances at 34ba88f: the placeholder fight keeps the escort - the user's choice):
  **5 / 6 PASS, 974 / 990 / 1026 / 1028 / 1054 - PB 974 (was 989), two runs under the old PB.** M04.mactan 133.1 (s13a
  152.6, s12d 135.8: the chase is gone - the escort killed the 8 wing ships in 41 s carried along with Juni), wing 73.0
  and hole 50.0 keep the fix's gain (s12d 77.8 / 70.7; par 83.5 / 37); no segment worse than s12d. **The FAIL (784 s):**
  arrived at Mactan 55 s after the wing, "Dock with Mactan" refused (attitude 0.20), then "no way (locked)" 13 times, 4 s
  apart, resting at the base, until the mission's own nag failed it at +80 s ("You failed to fly to Mactan Base"). The
  kb: Mactan's dock unlocks once Juni is within 3 km - she never came within it in that run (the other 11 runs of s13a /
  s13b were never refused). Next: a locked dock whose unlock is the escorted ship's arrival is waited for WITH that ship
  (escort her in, the game's own rule), not resting at the base; and the dock-retry rest must stay inside the nag's
  distance. Progress tool: median 1026 (5 / 6), no new best set; the leg's new PB stands.
- 2026-10-24 23:12 (set s13a, M04 x2 on 3 instances at f5d8d76 = the checkup's refactors + the untested session-12 end code
  cc88517 / 2b3fabd, `pre_aggro 2500,dock_regain 1`): **6 / 6 PASS, median 1032 (s12d 1012), totals 1002-1057 vs 994-1051.**
  The swallowed step is decided now: `a placeholder step with hostile marks - their fight` 3 per run (0 in s12d), so the
  Rheinland Assault Wing is fought as its own objective - **M04.hole 51.6 s (was 70.7; par 37), M04.wing 73.0 (was 77.8)**.
  The price: **M04.mactan 152.6 (was 135.8, +16.8, noise 13: WORSE)** - the wing fight runs in Combat mode, a chase away
  from Juni (8 kills in 33-38 s against the escort's 43-44 s), then `fight over` -> hold -> follow Juni ~12 s until the
  "Fly to Mactan" objective, then a 55-60 s trip (s12d's escort fought the wing while carried along and flew 49-56 s).
  Net -2 s per leg; no new best. Next: at a placeholder fight while an escort is active, fight as the escort's threats
  (keep the escort), or re-decide at once after `fight over` instead of the hold / follow interlude. Also seen: dock_regain's
  grant handover 1 per run (Benford 29.0, unchanged), lethal-guard 1 per run, hunters 30.8 (pre-aggro 8 flags per run),
  the early steps fought nothing wrongly (the one early placeholder fight is Unity's own). The day's 26 refactoring
  commits show nowhere in the splits: every other segment within noise of s12d.
- 2026-10-24 (session 12, sets s12b-s12d): **pre_aggro** finds the 8 bounty hunters (spawn positions) and, since 77384d8,
  fights them ~14 s after "Fly to Freeport 4" shows, ~18 s before the Destroy banner: mactan 135.5 / 136.2 / 138.6 s
  (was 140-171) - only a few seconds. Where the 136 s go (s12d i1, from the banner): the last kills 45 s, dialogue 13 s,
  the trip to Mactan 52 s, the dock-unlock wait (Juni within 3 km) 11 s, a queued dock 15 s. The runners' 22 s = they
  fly at Mactan from the gate and the hunters meet them ~2 km from it, so the trip is inside their hunters segment.
  Blocker for doing the same: Juni flies her own list to Freeport 4 - `bounty_hunter_nag_30/60/90` (Cnd_TetherBroke
  juni 3000 m, 30 s each -> FAIL at 90 s) and `too_far_from_bounty_hunters` (6 km 10 s in the fight). Next: a general
  "the step's meeting comes to us" rule (its advance goal is a ship that follows the player - Script::followShips) that
  flies toward the step-after-next's destination within the companion tethers (Cnd_TetherBroke not parsed yet).
  Benford stalls: dock_regain rescues them (s12b, s12c); 5843e65 hands a grant not followed to the game's dock.
  s12d: 6 / 6 PASS 1003 / 1021 / 1051 / 1028 / 999 / 994 (pre_aggro 2500, dock_regain 1).
  **The user (24 Oct 2026, watching s12d): "The autopilot is making all the wrong choices when Rheinland ships are
  attacking Mactan."** Read from the logs: "Destroy the Rheinland Assault Wing" (22685) and "Awaiting" arrive in the same
  instant; the newest ("Awaiting") equalled the step before, so the objective mode never decided again - in 12 / 12 M04
  runs of s12c / s12d - and under the survival stance it escorted Juni ~110 s while the hackers / Juni killed the
  wing (M04.hole +31 s vs par). Fixed, UNTESTED: a re-issued step whose mission marks changed is a new step, and a
  placeholder step with live hostile marked ships within 6 km is their fight (the survival threat check counts a fight
  objective's marks). Tested in s13a / s13b (above): M04.hole 51.6 / 50.0 s.
1. After the Magellan gate fly straight to Mactan (+123 s): the hunters come to you; open on them while neutral (A21, A6).
2. Leeds hole -> Leeds (+48 s) and assault wing -> hole (+38 s): leave on the kill, cruise at once, ring straight in.
3. Magellan gate: shed Juni by holding cruise or an engine kill at ~3 km (A3).
4. Run-wide: run 1's H-Fuel Manhattan -> Mactan trade (+12,480) is in this leg; the planner decides (A1).

## FT4 - Optronics to Cambridge
Leeds (M04's +25,000 at the Equipment room) -> buy Optronics -> lanes through Bretonia -> Cambridge sale -> Cambridge
bar, accept M05. Gate +10,000. Runs 2 / 3 detour via Battleship Norfolk for the Crusader.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 378.5 | 564.5 | 619.5 | 378.5 |

autopilot: not built yet (FT1 money step probe only).

**How each runner does it**
- Run 1: **80 Optronics x980 in 3 s** (all cash), straight to Cambridge; ship change later (Cavalier in M05, Crusader at
  Suffolk in FT5) (R1 notes (c)).
- Run 2: 30 Optronics, the Norfolk detour for the Crusader + class-4 shield (~370 s of lanes); "lost 4:12 against his PB:
  the Crusader switch" (R2 notes (c)).
- Run 3: Leeds dealers, Norfolk Crusader v=5375-5415, Cambridge (R3 notes (c)).

**Key notes for training**
1. The Crusader detour costs 186-241 s here: buy the next ship where the route already passes (A28; HDE markets differ
   from vanilla: plan from the test install's data).
2. Fill the hold with the one trade (run 1's x80 = +28,000).

## M05 - Sprague and Baxter
Cambridge -> lanes -> Omega-3 gate (busy: 12-13 s queue in all runs) -> Freeport 1 lanes -> Sprague fight -> Sprague
(room scenes, Esc on HDE; the dock explodes) -> Baxter -> the Rheinland wing after Baxter -> Cambridge hole -> follow the
Rheinlanders, chase and torpedo-run space scenes -> fight -> Leeds hole -> land on Leeds (only the marked lane ring works).

<!-- legtimes:M05:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 1204 | 1170 | 1198 | 1170 | 952 | 1084 | 132 |

Our personal bests (full leg): 1346 (10-22 09:05) -> 1249 (10-23 09:09) -> 1236 (10-23 15:51) -> 1203 (10-24 10:18) -> 1118 (10-29 13:22) -> 1112 (10-29 15:23) -> 1084 (10-30 02:35) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M05:end -->

**How each runner does it**
- Run 1: shops after the accept (Cavalier, 30 Diamonds, 52 s); post-Baxter wing killed nose-on in ~65 s, nanobots 11 -> 1
  mid-fight; **charges cruise the instant the last gunboat dies (v=6035.7), at cruise 19 s before the "Fly to the
  Cambridge jump hole" banner** (v=6063), straight into the hole (`reference\frames\desc\r1_5971_M05_baxter_fight.jpg`,
  REF verified_desc).
- Run 2: Sprague fight 5710-5752, Baxter fight 6114-6175, flies at hull 0.69 never repaired (CMB fights.tsv).
- Run 3: fights 39 / 60+ / 66 s with nanobots instead of batteries (CMB fights.tsv).

**Our autopilot**
- PASS from Save1d87. Gaps (NAV, 2026-10-22_0842_M05_i5): **post-Baxter fight + Cambridge hole +179 s** (307 vs 128);
  Leeds hole -> Leeds +57 s (hole rush stopped 12 s at the entrance + a 22 s request, lanes); Sprague fight +37 s; Cambridge
  hole -> follow +36 s; Baxter approach +24 s; Omega-3 gate +15 s (rush stopped 12.6 s).

**Key notes for training**
1. Post-Baxter (+179 s): fighters first, gunboat last at point blank, and **leave on the kill** - the cruise charge starts
   on the last kill, not the banner (SR V11.4, A20, A30).
2. Holes / gates (+57, +15 s): no hold-short at hole entrances; at Omega-3 queue or formation-jump (A23).
3. Sprague fight (+37 s): nearest first on the afterburner; leave for the dock on the banner.

## FT5 - Diamonds, Gold and Torpedoes
Leeds -> sell Diamonds, buy Mining Machinery -> (ship) -> New London -> Dublin -> the Hood: sell MM, buy Gold, torpedo
launcher / CM dropper -> Hovis' offer at the Hood bar. Gate +16,000.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 530.5 | 463.5 | 461.0 | 461.0 |

autopilot: not built yet (FT1 money step probe only).

**How each runner does it**
- Run 1: Diamonds x1,275 (+11,880, LEVEL 11), 30 MM; **Battleship Suffolk: Cavalier -> Crusader, Adv. Skyrail, Imp. CM
  dropper**; Hood: Starkiller + 27 torpedoes (no IMG bug) (R1 notes (c)).
- Run 2: Diamonds +13,860, 40 MM, Starkiller + Imp. CM dropper at Leeds (-31,000), ~100 s straight cruise in Dublin to
  the Hood (R2 notes (c)).
- Run 3: Leeds dealer 44,213 -> 18,714, Dublin gate, Hood (R3 notes (c)).

**Key notes for training**
1. The torpedo launcher + CM dropper bought here carry M06-M13's capital fights (SR V7): buy them, then spend them.
2. Run 1's Suffolk stop costs ~70 s over runs 2 / 3 but replaces run 2 / 3's Norfolk detour in FT4: one ship stop total.

## M06 - The Race and Glorious
Hood bar accept -> race intro scenes (75 s) -> the ring race against Hovis (bumping Hovis fails the mission; race 2
lost = fail) -> land on the Hood -> fly to Station Glorious, defend it, land -> meet near Glorious, Quintaine, destroy the
Rheinland gunboat -> Leeds hole (destroy all hostiles) -> land on Leeds. The race is level; the gap is outside it.

<!-- legtimes:M06:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 544 | 534 | 489 | 489 | 489 | 681 | 192 |

Our personal bests (full leg): 1193 (10-22 08:03) -> 719 (10-23 07:52) -> 714 (10-23 14:37) -> 710 (10-23 22:32) -> 682 (10-24 13:24) -> 681 (10-28 22:36) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M06:end -->

**How each runner does it**
- Run 1: race at cruise from GO (charging at 79 m/s, cruise 7132.5, 297-300 held, lap ~73 s; opens status screens
  mid-race) (`reference\frames\desc\r1_7127_M06_race.jpg`); **Glorious: ~44 s fight in the asteroid field with
  torpedoes every 2-3 s, docks 8 s after "LAND ON STATION GLORIOUS"** (v=7309-7361, `reference\frames\desc\
  r1_7309_M06_glorious.jpg`, looked at); ends the defence at hull 0.70 (REF M06).
- Run 2: Hood -> Glorious 121 s (40 s cruise, 53 s fight, torpedoes 50 -> 47, 19 s to the dock), Glorious -> Leeds 181 s
  (Quintaine 31 s, gunboat + escorts with torpedoes, 29 s cruise to the hole) - "cruises straight at every objective,
  fights at the objective with torpedoes, leaves the moment the banner changes" (R2 P2); takes the hull to 0.37 (REF).
- Run 3: fastest M06 (489): race 69 s, Glorious defence 47 s (REF M06; R3 notes (c)).

**Our autopilot**
- PASS full leg from Save33fa (race won, Glorious, Leeds); 1 of 8 runs passed (the others: "crossed Hovis" in the race
  before the push-off rule, a waypoint fail; LEGLOG). Race practice 74.1 s (= the user's 2020 lap).
- Gaps (NAV, 2026-10-22_0743_M06_i5): **Glorious defence 449 s vs 47 (+403)**, **gunboat 172 vs 24 (+148)**, Leeds hole ->
  Leeds +54, hole section +27; race +4.6.

**Key notes for training**
1. Glorious (+403 s): fight at the station with torpedoes, nearest first, and dock the second "Land on Station Glorious"
   appears; accept hull loss when the clock matters, within the hull-is-sacred floor (SR V11.7, A33).
2. Gunboat (+148 s): torpedoes / missiles at 0-60 m (CMB R4), leave on the banner.
3. Leeds hole -> Leeds (+54 s): straight in at cruise, lane ring straight in (A23).
4. Racing is general (user, 22 Oct): the race is the benchmark of time-optimal flight through any point sequence.

## FT6 - The Order Revealed (Leeds)
Only the Leeds M07 offer scene (Tobias / the Order, Equipment room, autoplay) and the Accept. No flying, no money gate.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 165.5 | 167.5 | 168.5 | 165.5 |

autopilot: not built yet (FT1 money step probe only). Our M07 leg starts before the offer, so its base phase already
contains this scene skipped with Esc (~5 s on HDE; NAV row FT6).

**Key notes for training**
1. Esc the scene and accept; verify the offer still appears after the skip (R1 P2.4: base RTC `m007_s037a`).

## M07 - Through Rheinland to Kusari
Leeds -> kill one Agent, lanes -> Stokes fighters -> the Rheinland blockade (fighters, gunboats, a cruiser) at the Tau-31
gate -> Tau-31 lanes -> Sinclair defence in the asteroid field -> Tau-29 hole (scripted wait) -> Shinkaku in / out ->
fleet scenes (68 s) -> the Schiller fleet fight -> Tau-23 hole -> Cali (Kress' base) -> Kyushu hole -> land on Kyushu.

<!-- legtimes:M07:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 1262 | 1266 | 1250 | 1250 | 1250 | 1648 | 398 |

Our personal bests (full leg): 1816 (10-22 06:41) -> 1721 (10-23 08:11) -> 1669 (10-23 14:52) -> 1648 (10-30 03:43) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M07:end -->

**How each runner does it**
- Run 1: blockade 72 s, **sits at 0-35 m on the cruiser and loses 28 % hull there** (v=7968-7977); fleet fight 111 s:
  fighters in **Schiller's lee** (its hull fills a third of the picture), gunboat Bietigheim at point blank, cruiser
  Nestor from range, Burghausen behind its stern, **leaves on the banner with Schiller alive** (v=8604)
  (`reference\motion\frames\B2_r1_m07_fleet_3s.jpg` per BEH 2c); spends batteries 20 -> 0, torpedoes 20 -> 1, CM 23 -> 6
  (CMB fights.tsv).
- Run 2: cruiser at 57 m: hull 0.96 -> 0.53; waits 16 s at the closed gate; fleet: Bietigheim at 51 m, Burghausen 197 m,
  Nestor 663 m, **Schiller killed at 0 m**, thruster held 180-200 m/s, every nanobot and battery spent (R2 P3).
- Run 3: **the cruiser from 165-455 m: no hull loss**; hugs Schiller at 1-45 m repeatedly (CMB fights.tsv).
- All three: Tau-29 hole is a shared scripted wait (52-60 s at 0 in runs 1 / 2), Kyushu / Tau-23 holes 3-18 s (NAV rule 4).

**Our autopilot**
- PASS full leg from Save766f (Leeds offer -> Kyushu); tail from Ku03 163 s. **The best run has no FLController.log**: split
  only at docks (NAV): Leeds -> Shinkaku 860 vs 587 (+273), Shinkaku -> Cali 597 vs 416 (+182), Cali -> Kyushu 303 vs 206
  (+97). Checkpoint runs failed on the Kyushu nag ("You failed to fly to Planet Kyushu", 4 of 5; LEGLOG).

**Key notes for training**
1. Rerun M07 with logs: +552 s with no split is the largest unknown.
2. Fleet fight (part of +182 s): fighters first in the battleship's lee (`blind_shelter`), gunboats at 0-60 m, cruisers
   from 150-450 m (CMB R4 / R9, A18). Open: the runbook says every `lbl_rh_fleet` ship must die (`docs\game\missions\M07.md`
   step "Required action"), yet run 1 left Schiller alive and the mission went on - check in our build before skipping it.
3. Blockade: the cruiser from range (run 3: no loss) - not at 0 m (runs 1 / 2 lost 28-43 %).
4. The Kyushu nag fails checkpoint runs: read its distance / timer before the next M07 test.
5. 2026-10-24 (session 11, splits): the gold gaps are systematic - M07.sinclair 187-189 s in all three full passes
   (par 91, run 3), then fleetdone +58, gate +48, cali +47, end +39. **Tau-31 (M07.sinclair)**: the objectives there
   are dialogue-gated (Juni 0595 -> lane to Holman -> Tobias exits ring 7 -> Tobias 0650 -> "take the lane to the Tau-29
   gate" (a lane the mission keeps closed both ways) -> Tobias 0680 -> "Fly to the Trade Lane" -> ... "Defend Quintaine
   and Sinclair"). We flew to the closed ring and waited (129 s from that objective to "Defend"); run 3 cruised on
   toward the mission waypoint (25 s, 93 % cruise) and reached "Defend" 44 s after it. -> `closed_lane_ahead` (a live
   flying script goal instead of the wait; with none it still waits - M04 West Point's lane opens later). Probe s11n:
   WORSE, 242 s - the goal found ("within 1000 m of Construct_A_7") is a later step's, unarmed: 50 s there, back to the
   closed ring, then "Fly to the Trade Lane" (the broken lane ~(16.9k, 0, 17.9k)) - a zigzag. Off. Next idea: pre-stage
   toward the next objective's own nag point (the 0680 comm sets "Fly to the Trade Lane" with `NagDistTowards POS 16207,
   0, 18233`) - where run 3 was heading. **v2 probe (s11q): mission FAILED** - "You failed to dock with the Trade Lane":
   that objective carries its own `NagDistTowards ... Bw10_Trade_Lane_Ring_12, 23350` toward the closed ring, so leaving
   it fails. Dead end (off). In the gate baseline that span (closed-lane objective -> "Fly to the Trade Lane") already
   takes ~31 s vs run 3's 24: the Tau-31 loss lies in the other parts of the segment (23250 -> 23255, 23260 -> 23270).

## FT7 - Gold to New Tokyo
Kyushu -> New Tokyo (sell the Hood Gold, buy Light Arms, ship) -> Shinagawa bar, accept M08. Gate +36,000.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 318.0 | 282.5 | 291.8 | 282.5 |

autopilot: not built yet (FT1 money step probe only).

**How each runner does it**
- Run 1: Gold x1,104 (+27,370, LEVEL 14), **Crusader -> Barracuda** (vanilla New Tokyo), 45 Light Arms, ammo (R1 notes (c)).
- Run 2: Gold (+27,370), 35 Light Arms; no ship (R2 notes (c)) - 35 s faster than run 1.
- Run 3: New Tokyo dealer 30,044 -> 13,333 (R3 notes (c)).

**Key notes for training**
1. One sale + one buy at New Tokyo; the gate fires on the Gold sale. A ship purchase costs ~35 s of dealer time here.

## M08 - Tekagi's Transport
Shinagawa -> lane -> "Fly to the Waypoint" (the trigger: Ozu within 9 km of the Honshu hole) -> Honshu hole -> Tekagi's
transport -> destroy the Yukawa weapon platforms -> formation with the slow transport (scripted pace) -> enemy ships ->
escort to the Chugoku hole -> land on Kyoto.

<!-- legtimes:M08:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 601 | 582 | 600 | 582 | 582 | 655 | 73 |

Our personal bests (full leg): 691 (10-22 04:52) -> 685 (10-22 07:54) -> 676 (10-22 14:03) -> 663 (10-28 23:25) -> 656 (10-29 01:38) -> 655 (10-30 16:39) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M08:end -->

**How each runner does it**
- All three: **cruise straight at the Honshu hole with the waypoint 30-40 deg off to the left; the banner flips 40-44 s in,
  5.0-5.5 km from the hole** (`reference\frames\desc\r1_9388_M08_waypoint.jpg`, BEH 6; CAL #3).
- Run 1: platforms at 19 m and 6 m, 2-4 s each (torpedoes 20 -> 10), then fighters; formation wait ~90 s (R1 (c), CMB).
- Run 2: platforms at 9-23 m, 3-6 s each; formation behind the transport ~155 s (R2 notes (c)).
- Run 3: platforms at 14-75 m; formation 168 s (R3 notes (c)).

**Our autopilot**
- PASS from Save3a48 (4 of 5 runs). Gaps (NAV, 2026-10-22_1351_M08_i1): after Chugoku -> Kyoto +45 s; platforms + Kusari
  forces +39 s; destroy enemy ships -> escort +27 s; waypoint -> Honshu hole +20 s. **Formation faster than the runners
  (116 vs 166 s)**: the trigger sets the pace.
- Script goal for the waypoint (Ozu within 9 km of the hole) built in 4c7d3fe, **verified in game 23 Oct 2026** (AP "Script goals").

**Key notes for training**
- 2026-10-23 (session 6): PASS 696 / 702 s on c7f51cf. Fixed: the no-progress rule had given up both Tekagi platforms from a blind-spot hold 400-950 m out (aimed out of gun reach) and the neutral-mark rule then shot the transport to capture (mission failed). The Ozu-within-9-km script goal verified. User: the ship still flies inefficiently close to the platforms - the motion trace shows 117 s of fight at 67 m/s mean, 63 % station keeping (the blind-spot hold); next: read the steering there.
1. Kyoto approach (+45 s): straight at cruise after the Chugoku hole; ring / dock without hold-shorts.
2. Platforms (+39 s): hold-and-salvo at 0-20 m, 2-6 s each, CMs on (one-shot missiles at low shield, A9).
3. Test the script goal (+20 s): fly at the hole, not the navmarker (A21).
4. Enemy ships after the formation (+27 s): fight them where they are and leave on the banner.

## FT8 - Light Arms to Kyoto
Kyoto: sell the Light Arms, restock, accept M09 at the Kyoto bar. Gate +30,000.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 42.5 | 44.5 | 50.0 | 42.5 |

autopilot: not built yet (FT1 money step probe only).

**How each runner does it**
- Run 1: Light Arms x770 -> **LEVEL 16 on the sale** = gate met; restock (R1 notes (c)).
- Run 2: Light Arms + M08 reward; **sells the torpedoes and buys them back** (v=9966-9968) to fire the level-up (R2 (c)).
- Run 3: torpedo buy / sell per the guide (v=9969-9989) (R3 legs.tsv).

**Key notes for training**
1. A dealer transaction fires the gate; if worth is already enough, any buy / sell-back does it (A2).

## M09 - Tekagi's Arch
Kyoto -> Tohoku hole -> to within reach of the arch past Tekagi's patrol -> destroy the arch's 4 shield generators (the
battleship Musashi and fighters around) -> dock at Tekagi's base (room scenes, Esc on HDE) -> the Rheinland forces ->
Chugoku hole -> land on Kyoto.

<!-- legtimes:M09:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 796 | 830 | 882 | 796 | 530 | 724 | 194 |

Our personal bests (full leg): 899 (10-22 07:39) -> 852 (10-22 13:47) -> 834 (10-22 18:38) -> 731 (10-24 12:17) -> 724 (10-24 12:29) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M09:end -->

**How each runner does it**
- Run 1: cruises at 300 from 9.9 km and jettisons scrap in flight; **4 generators in ~37-39 s**: cruise to 140 m, 290 -> 9
  m/s in 1 s, holds at 28-95 m with a slide to the left, afterburner hops of 400-460 m, torpedoes from ~1 km, 10 CMs
  against Musashi's missiles; fighters and Musashi ignored; hull 0.98 -> 0.96 (`reference\frames\desc\
  r1_10200_M09_generators.jpg`, BEH 1a / 1b; CMB fights.tsv).
- Run 2: lost cruise 1.1 km out (~13 s slower), guns only along the arch from 185-730 m, generators in 36 s (R2 P3, BEH 1a).
- Run 3: cruises to 14 m of generator 1 and touches it; the **Chugoku-hole bug wave with cruise disruptors** cost ~3 min:
  126 s fight, then 70 s on the afterburner at 198 m/s to the hole (R3 (f), NAV rule 10).

**Our autopilot**
- PASS full leg from Save4686 (four of six runs); from the arch 597 s (hold-and-salvo, session 5). Gaps of the 852 s run
  (NAV, 2026-10-22_1333_M09_i3): **generators -> dock +93 s** (since then: 4 generators in 131 s, `docs\data\legs_notes.tsv`;
  runners 36-40); **Tekagi patrol +75 s** (104 vs 29-52); Chugoku -> Kyoto +55 s; Tohoku -> arch +28 s; Rheinland forces
  + hole +27 s (46 s of rushes / waits at the hole); Tohoku hole +16 s (rush stopped 13 s).
- The user saw "indecisiveness while targeting the shield generators" (generator <-> fighter every ~3 s): `target_dwell`
  6 s built, *untested* (AP).

**Key notes for training**
- 2026-10-23 (session 8 leg gate + bisect): **"Destroy the Tekagi Patrol" (23690) is a kill race**: Ozu's dialogue on
  entering Ku07 ends ~66-70 s later in `commcomplete_DX_M09_0210_OZU`, which sets "Fly to the Blood Dragon Outpost" and
  `Act_NagDistTowards ... Ozu, Ku07_01, 23760` - failing at once ("You failed to fly to the Blood Dragon Hideout") unless the
  patrol's 7 ships are already dead (all 7 dead advances to 23695 first). Passes 22 Oct: 7 kills in 65 s; the gate and its
  reruns: 3-5 kills in 70 s (gun accuracy 0.17-0.23 vs 0.33), FAIL x3 at HEAD; bisect runs of older builds scattered
  (4c7d3fe / 9e10904 / 7466b45 won the race, 7466b45 by 0.17 s; 9f8331f / 84bd318 lost; target_dwell 0 lost) - a marginal
  race, not one commit. Next: a faster patrol fight (focus fire, missiles on fresh targets, the first kill ~12 s in) or
  the fight drifting toward Ku07_01; 9e10904 also failed later by the same nag in 23640 (fighting a solar, not flying).
- 2026-10-24 (session 11): **why the patrol comes at all** - it is set by `at_nebula_attack` (the player within 14.75 km
  of Tekagi's base Ku07_02), and we enter that sphere only because at the Tohoku entry, under "Awaiting", the script
  goals take the generators (a later step's destroy goal, by the last objective, unmarked) and fly "to-marks" toward the
  base (every gate since 23 Oct; probe s11n: inside the sphere at 12.8 km). The story's way - entry -> the Blood Dragon
  outpost Ku07_01 - stays ~19 km from the base; the runners spend 5-13 s in that section, no kills. `towards_nag`
  (fly on toward the nag's target) fails the other way: leaving Ozu's battle (> 3 km) -> "You fled the battle" (23793).
  -> `stale_destroy_wait` (an unmarked destroy goal only the last objective stands in for is a later step's: no trip;
  v2: nor one replacing a step's own trip - "Fly to the Blood Dragon Outpost" took the same generators). Set s11o9 (6
  full legs, one lost to a boot crash): **4 PASS of 5** (731 / 739 / 760 / 724 s - new PB 724; one death at 456 s, later
  combat) against 0 PASS in
  five gates; golds at M09.tekagi (-47.5), forces, kyotogo. The patrol still comes on the way (par has it too) and is
  now cleared before the nag fails; the patrol fight (81.5 s vs par 22) is the next gap. M13 city check (v3: never a
  mission-ending goal): the switch never acts there -> on by default (gate s11preset: M09 PASS 772). Open: a one-shot
  death at full hull at the arch generators (s11o9-i2, 456 s: hull 1.00 / shield 0.69, dead 40 ms later, a torpedo
  launched at 106 m the same instant with the paths clear; 2 s before a 1,996-point hit under 3 attackers) - **read in
  session 12: our own torpedoes.** The generator sits on a big rock; the hold stood ~15 m off the rock face (end_tail
  1:11.0 / 1:11.6: generator 68 m, the rock filling the right half). The first torpedo (12:25:45.176, 256 m) "hit" after
  0.19 s and the 1,996-point hit came 0.19 s after launch; the second killed the ship 10 ms after its launch. The centre
  rays (line, nose) were clear; the rock was beside. -> `blast_flank` (rays across the nose within the blast reach).
1. Generators (131 s vs 36-40): hold-and-salvo at runner pace - cruise in, cut 150-200 m short, hold, every launcher on
   cooldown from ~1 km, afterburner hops, never off the target (A16, BEH A1-A3, CAL #2); test the dwell.
2. Tekagi patrol (+75 s): cruise past it toward the arch; fight only what blocks (CMB R3).
3. Chugoku approach and holes (+55, +27, +16 s): no hold-shorts at holes (shared scripted wait at Chugoku 16-17 s only);
   under cruise disruption fly the afterburner (A23, A26).
4. CMs against the battleship's missiles at low shield (A9).

## FT9 - Kyoto Restock
Kyoto: accept M10 at the Kyoto bar (Ozu / Hakkera), restock ammo. No money gate.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 25.5 | 37.5 | 37.0 | 25.5 |

autopilot: not built yet (FT1 money step probe only).

**How each runner does it**
- Run 1: load, bar scene, accept (25.5 s); restock inside M10 (R1 notes (c)).
- Run 3: Kyoto dealer: 34 Slingshot, 34 Catapult, 34 torpedoes, 50 Imp. CM (42,188 -> 13,730) (R3 notes (c)).

**Key notes for training**
1. Fill every launcher here: M10's heavy fighters and experimental ship spend them (SR V4 consumables).

## M10 - The Experimental Shipyard
Kyoto -> Sigma-13 hole -> destroy the 8 Rheinland heavy fighters -> "Break off", New Berlin hole (the Old Imperial Navy
wrecks on the way) -> New Berlin -> Frankfurt gate, lanes -> Holstein (room scene; Fischer must dock after you) -> Bruchsal:
assault wing, dock, escape space scene (80 s) -> destroy one experimental battleship -> wait for Botzler's death -> Hamburg
hole within 6 km of Von Claussen -> Order forces -> land on the Osiris (only once its waypoint exists).

<!-- legtimes:M10:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 980 | 1040 | 1026 | 980 | 915 | 1079 | 164 |

Our personal bests (full leg): 1498 (10-22 08:44) -> 1379 (10-23 13:24) -> 1171 (10-23 17:07) -> 1143 (10-24 16:39) -> 1128 (10-24 16:58) -> 1125 (10-24 16:59) -> 1115 (10-29 12:53) -> 1095 (10-30 02:25) -> 1093 (10-30 11:46) -> 1090 (10-30 13:04) -> 1079 (10-30 15:56) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M10:end -->

**How each runner does it**
- Run 1: **8 heavy fighters in 47-57 s**, nose-on at 80-500 m (median ~220 m), one Slingshot / Starkiller per target, ~6 s
  per kill, CM pairs, batteries hold the shield; **cruise charge ~5 s before BREAK OFF, right after the last kill**;
  wrecks looted on the way (2 Diamondbacks); **experimental ship: cruise straight to 0 m at 296-299 m/s, stopped by contact
  inside the hull, parked 30 s firing, 10 batteries at once when the shield failed once** (`reference\frames\desc\
  r1_10893_M10_heavyfighters.jpg`, `r1_11470_M10_bruchsal_expships.jpg`; BEH 2a). Holstein scene watched (64 s).
- Run 2: wrecks looted on the way (Kyoto -> New Berlin equal to ours: 313 vs 312); **Fischer left 50 km behind by the
  Frankfurt lanes**; experimental ship: **engine-kill coast 295 -> 264 m/s along the beam into the gantry**, sits inside at
  0 m, n/b 20/20 -> 19/20 only, dead in 38 s (`CMB frames\d10_r2_m10_gantry_entry.jpg`); Osiris docked at once (R2 P2 / P3).
- Run 3: no batteries aboard, heavy fighters in 42 s; navmap wreck search 110 s; inside the experimental ship at 0 m ~33 s
  (CMB fights.tsv; R3 notes (c)).
- All three: aim at the hull's **middle, broadside**, through the open lattice (BEH 2a); the damage comes in the last
  cruise kilometre outside (hull -12-16 %), none inside (CMB).

**Our autopilot**
- PASS full leg from Save7b39 (1 of 4 full runs; 3 deaths); from Holstein 806 s (blind spots reachable through free
  space; an earlier run flew into an experimental ship and thrashed 6 min). Gaps (NAV, 2026-10-22_0818_M10_i2):
  **Bruchsal -> after the experimental ships +255 s** (485 vs 230); **Osiris dock +126 s** (granted at 5 m, then 91 s before
  the bay took it); Hamburg-hole leg +60 s (5 short travel legs); Frankfurt -> Holstein +43 s (dock refused twice, reply 1,
  ~18 s); Sigma-13 hole -> fight +33 s; New Berlin +32 s.

**Key notes for training**
- 2026-10-24 (session 12, offline log reading, no runs): **the "three stall paths" are two.** s11preset and s11q-lf
  stalled the same way: Holstein answers `dock_denied_locked` (kind 0, response 1) - the script unlocks the ring only when
  Fischer's ether comm 1370 completes (24.8 s after the player is within 5 km of the ring, runbook step 7), the cruise
  arrives in ~17 s -, the retry 4 s later found "no way" (the game routes to no locked base), the step counted as
  arrived and the ship rested 60 s to a STALL. The leash note in s11preset (navpoint_12 beyond the leash) came before
  that and was not the stall. Fixed: a dock trip to the step's base that finds no way is retried every 4 s like a refusal.
  **The exit "minefield" fail (s11gate) was the zone's damage, not a mine:** `Zone_Rh04_minefield` has `damage = 200`
  (the only minefield zone with damage in the game); the entry leg after the Bruchsal launch drains the hull 200/s
  (~1.7 %/s, shield full) - every run, PASSes too (s9gate 1.00 -> 0.62) -, and a mine 80 m off made the detector call it
  a fail. Detector fixed (a mine's blast takes the shield first). Open: where the drain applies - the fight inside the
  shipyard's exclusion and the exit along tracks 5-14 lost no hull, the entry near tracks 1-4 lost 17-38 % (probe: which
  part of the entry, and whether keeping inside the 150 m track boxes avoids it); the exit crawls at the strict cap
  (~80 m/s for ~60 s).
  **Set s12a (b22ab14 + 694fd91): PASS 1143 s - new PB (was 1171)**; Holstein: refused (response 1) at the ring at
  300 m/s, "no way (locked?)", retried, granted 13.4 s after the refusal (gold 162.9); no minefield-damage event.
  Remaining Holstein slack: up to ~4 s of retry granularity (a retry on comm 1370's end would remove it).
- 2026-10-23 (session 8, Von Claussen's 6 km leash, `too_far_from_von_claussen_*`): **PASS 1379 s** (best was 1498;
  gate_s8o, c6ad02e). Before: "You fled the battle" x4 (the anchor was the wrong ship - mission ships have runtime ids;
  matched by RepName vs IdsText now), then a ship followed while the Hamburg hole dock nagged (the leash now ends on dock /
  jump steps and when the step's navmarker lies within 2 km of a hole / gate - the Hamburg step shows a blank text), then
  a death in the exit field: the leash's follow-back used the game's follow, which hit a big asteroid at ~380 m/s (hull
  0.98 -> 0 in one frame, s8n 1239 s) - now our trip toward the ship (sphere avoidance). Open: the leash trip restarts
  every ~12 s (+1.5 s plot) and alternates with the step's own trip at ~4.5 km; the script releases the leash at
  `botzler_dies` (step 13), which we do not track (all leashes are kept until a dock / jump step).
1. Experimental ship (+255 s): broadside at mid-hull through the lattice at cruise (or an engine-kill coast), stop inside
   at the core, hold and fire everything, batteries at once on shield failure; then leave the second ship (A18, BEH B1).
2. Osiris dock (+126 s): diagnose the 91 s bay stall; dock only after the purple waypoint (softlock guard, A24, A7).
3. Hamburg leg (+60 s): one direct trip, not five short legs (A21); Holstein refusals (+18 s, A24).
4. Heavy fighters: nearest first, shield held full with batteries (`battery_mode = shield_full` idea, CMB P8), leave on the
   last kill (A20); loot the wrecks only on the way (no detour cost in runs 1 / 2; the late-game money, A5).

## FT10 - Aboard the Osiris
Only the Osiris room scenes (Orillion, the M10 end and the M11 offer on Deck2) and the Accept. Run 3 buys the Anubis here
(inside the scene's room), runs 1 / 2 inside M11.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 160.5 | 159.5 | 161.5 | 159.5 |

autopilot: not built yet (FT1 money step probe only). Our M11 leg starts from the Osiris after the offer; the scene is
Esc-skipped (~5 s on HDE; NAV row FT10).

**Key notes for training**
1. Esc the scene, accept; the Anubis purchase (wreck guns sold first) belongs to this visit (A28).

## M11 - Prison Break
Osiris (Anubis, kit) -> New York hole -> enemy ships -> Buffalo (room) -> in-system hole -> destroy the Navy satellite ->
**Rule (the user, 23 Oct 2026): any run through Zone 21 that takes hull damage from the minefield is a FAIL** - the
logic logs `autopilot minefield-damage` (hull falling in a mine-danger field, a mine within 150 m) and `flleg.ps1`
fails the leg on it, whatever the mission's outcome. **M11 is chronically unreliable: ~half its legs fail since 22 Oct
(FAIL 1237, 1208, 675, 1151, 690, 609; PASS 1196, 1214, 1169, 1229, 1242), most by one-shot mine deaths in Zone 21** -
pursuits drift into the field, and the travel to the in-system jump hole crawls through it on strict avoidance (s9m11b,
30 m/s, 20+ mines near). Needed: routes and fights kept out of mine fields by the zone's geometry (TODO).
Gate mpb23 (29 Oct 2026, 8c5c9a3): FAIL 1147 s, the same kind after the NY gate (split nygate 1,059 s, a new gold):
travel toward the line of approach, `avoid strict=1 mine_danger_objects` twice within 4 s, a bump 298 -> 220 m/s,
then `big-hit lost=3143 of 6744` at full shield / hull 0.91 and death 1 s later (nearest ships 878 m: a mine, by the
pattern). Not the 8c5c9a3 change (its zone tables are identical to before on all HDE systems: tests\unit\universe_test.cpp).
**Design for the TODO (29 Oct 2026, from the data):** Zone 21 is `Zone_Li01_zone21` in li01.ini, an ELLIPSOID 20,000 x
20,000 x 30,000 at (81640, 0, 2050) - the Li01 -> Li05 gate lies inside it, so rounding the field (the lethal-sphere
way) cannot work. Its field file (`solar\asteroids\li01_zone21_mine_field.ini`) excludes `Zone_Li01_to_Li05` (the
gate's approach) and `Zone_Li01_zone21_lane_access`: the game spawns no mines there. So the route through it is those
exclusion corridors: when a leg's line crosses a mine-danger field (space::StrictAt / ZonesAlong, the game's own zone
test) toward a goal inside one of the field's exclusions, fly to the exclusion's entry first and along it (its
geometry: pos / size / rotate in the system file; core\game\universe_data reads the field and its exclusions).
Behind its own setting, off until an M11 set and the gate show no regression.
Walker rendezvous, follow Walker into Zone 21 -> fights, defend the Order ships -> Alaska gate -> follow Walker to prison
station Mitchell (room scene, Esc on HDE) -> defend the Order ships (Walker's death scene) -> NY gate -> Omaha / Buffalo ->
the Osiris uncloaks, land on it.

<!-- legtimes:M11:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 1158 | 1224 | 1252 | 1158 | 979 | 1169 | 190 |

Our personal bests (full leg): 1196 (10-22 07:43) -> 1169 (10-23 14:57) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M11:end -->

**How each runner does it**
- Run 1: Osiris shop ~54 s inside the leg (Barracuda + 2 Diamondbacks -> Anubis, Debilitator); Navy satellite fight 42 s;
  **parks against Battleship Omaha's hull** until the Osiris scene (CMB fights.tsv); prison scene watched ~180 s (R1 (c)).
- Run 2: **satellite dead in ~6 s to torpedo + missile salvos at 0 m** (v=12447-12453); **engine kill ~4.5 km before
  Mitchell, Juni / King 200 m -> 2.6 km, then 10 s stopped 100 m off the bay** (`R2\frames\key\ek_mitchell.jpg`);
  **parks inside the Alaska -> NY gate ~32 s for Walker's scene** (v=13088-13120) (R2 notes (c), P4).
- Run 3: 1252 s, the slowest (Zone 21 and Alaska -> NY sections 68 / 211 s; NAV).
- Commenter on run 2: form up with the LNS-Phoenix after Mitchell, engine kill at cruise after the first Nomad wave and
  kill it - Walker's scene starts at once (`research\videos\speedruns\#2 ... OldOak.txt`); no run used it (A27).

**Our autopilot**
- PASS full leg from Save08f9 (2 of 4; 2 deaths); tail from Buffalo 101 s. Gaps (NAV, 2026-10-22_0723_M11_i5): **Order
  ships after the prison +89 s** (247 vs 158); NY hole -> Buffalo +52 s; Buffalo base stop +24 s; satellite +24 s and +15 s;
  in-system hole +20 s. Faster than the runners: accept / launch (no shop), NY hole (rush), Walker rendezvous; the prison
  scene is skipped.

**Key notes for training**
1. After the prison (+89 s): straight to the NY gate; try the Phoenix kill to start Walker's scene at once (~30 s, A27).
2. NY hole -> Buffalo (+52 s) and the Buffalo stop (+24 s): cruise at once, ring straight in, launch on the story step.
3. Navy satellite (+39 s over two sections): torpedo + missile salvo at 0 m, ~6 s (run 2); it is a static target for
   `static_hold`.
4. Mitchell: engine kill at ~4.5 km sheds the companions; the bay still holds ~10 s - arrive as it opens (NAV (3)).

## FT11 - Orillion's Briefing
Only the Osiris room scene after M11 (bar, Orillion: the M12 offer) and the Accept.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 126.5 | 126.5 | 128.5 | 126.5 |

autopilot: not built yet (FT1 money step probe only). Our M12 leg starts from the Osiris; the scene is Esc-skipped.

**Key notes for training**
1. Esc the scene, accept; shop for M12 in the same visit (Reaper turret, Catapult, Driller mines - all runs; A28).

Part 2 (M12, M13): `docs\game\speedrun\dossier_m12_m13.md`.
