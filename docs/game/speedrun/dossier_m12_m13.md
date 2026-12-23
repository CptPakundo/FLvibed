# Leg dossier, part 2: M12 and M13

Part 1 (method, index, L00 to FT11): `docs\game\speedrun\dossier.md`.

## M12 - The Nomad Lair
Osiris (St02) -> launch scene (41 s) -> formation with King and Juni to the lair -> enter the lair -> destroy the 3 shield
generators (generator 1 damageable only from the "Destroy all the shield generators" banner) -> core, tractor the power
cell, exit -> Omicron Minor hole -> "Destroy all of the Nomad ships" (the trigger is within 8 km of Toledo) -> land on
Toledo. **A 600 s countdown from launch collapses the Omicron Minor hole** (`docs\game\missions\M12.md` step 2).

<!-- legtimes:M12:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 362 | 350 | 348 | 348 | 348 | 354 | 6 |

Our personal bests (full leg): 627 (10-22 13:59) -> 454 (10-23 06:26) -> 407 (10-23 06:36) -> 404 (10-23 06:46) -> 394 (10-23 07:07) -> 393 (10-23 07:27) -> 392 (10-23 13:32) -> 389 (10-23 14:23) -> 388 (10-23 18:02) -> 375 (10-23 18:12) -> 372 (10-23 19:58) -> 366 (10-23 21:07) -> 364 (10-23 22:16) -> 362 (10-23 23:47) -> 359 (10-24 02:00) -> 355 (10-24 02:00) -> 354 (10-24 06:08) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M12:end -->

**How each runner does it**
- Run 1: shop 31 s after the accept (Debilitator sold, Catapult, 40 Driller mines); cruise in formation with King / Juni
  (35-180 m); **holds at HUD 60 m from v=13348 and fires the second the banner comes (v=13360)**; still holds (< 1 m/s),
  torpedoes / missiles every 2 s, mines every 1-2 s; cruise charge on the kill, then 12 s afterburner at 199 m/s through
  the tunnels, generator 3 by cruise; n/b 29/29 untouched; interceptors never fought (BEH 1b / 5, `reference\frames\desc\
  r1_13290_M12_generators.jpg`; CMB).
- Run 2: stops beside each generator at 50-100 m (speed -10..30), weaves without net motion, empties ordnance (Slingshot /
  Catapult / torpedoes ~18 each, mines 26) (R2 P3; BEH 1b).
- Run 3: fastest generators (~72 s): short afterburner hops, holds 0-55 m (CMB).
- All three: **"Destroy all of the Nomad ships" ignored - 85-87 % cruise straight to Toledo, no launches, 63-66 s**
  (REF M12 last section; `reference\frames\r1_13515.0_M12_60s.jpg`, looked at: a steady straight cruise, Toledo growing).

**Section-by-section playbook (study of 23 Oct 2026, session 6 - the user: "before any further testing of M12 ...
thoroughly research how speedrunners played it")** - REF `ref.py M12 <section>` for all three runs, frames cut from run
1's video (v13441-13463), our motion trace `research\experience\legs\2026-10-23_0014_M12-toledo-trace_i2\FLMotion.tsv`:

| Section | Runners (best of 3) | How (all three unless named) | Ours (23 Oct) | What to copy |
|---|---|---|---|---|
| Launch -> lair ("Fly to the Waypoint") | 68-70 s | cruise charge at the launch, 299 m/s for 28-31 s (run 1 in formation with King / Juni at 35-180 m), afterburner hops 198 m/s at the structure; straight onto generator 1 | 87 s; 30 s fighting 5 interceptors first | no fights on the way (the interceptors are never fought); arrive at generator 1 before the banner |
| Generators (3) | 80-82 s from the banner | at generator 1 before the banner (run 1 still 23 s at HUD 60 m), fire the second it shows; per generator ~28-32 s; between them (1.5-2.6 km): the cruise charge starts on the kill and **runs to completion** (run 1 v13372 13 % -> v13376 94 % -> v13378 no message, 123 m/s; frames looked at 23 Oct - the automated "dropped after 3-5 s" was wrong), then 197-199 m/s for 10-15 s while the left HUD box drains 99 -> 50 % (v13381-13388) - **cruise or afterburner here is OPEN** (the user sees cruise engines; CAL #1 reads the draining box as the afterburner; elsewhere in the lair cruise reaches 300 with the box at 100 %), hard stop, hold still; run 2 cruises the longest hop; countermeasures on the hops; nanobots / batteries untouched (run 1) | 149 s: 23 / 38 / 40 s per generator, hops at 142-176 m/s by the pursuit, afterburner 0 % | afterburner hops between static targets (A3), the banner's moment as the start |
| Generators down -> airlock -> core -> cell -> exit | 20-22 s | one straight line, no stop: afterburner dive at the airlock (191-199 m/s, v13445), cruise across the core (228 -> 299 m/s, the core waypoint 1.6 km dead ahead, v13455), **the power cell tractored in passing at 299 m/s** (v13460), out of the exit at 286 m/s (v13463); run 3 is in cruise at the section start and keeps it throughout | 55 s: each step change stops and restarts the travel (cruise lost, 5-7 s re-charge at 80 m/s), a 0.1 s guard blip cancels the cruise wish, the arrival brakes at the core point | carry speed and cruise across step changes; fly through a waypoint whose trigger radius (700 m) the line crosses; tractor in passing; no cruise cancel on a guard blip |
| Exit -> Omicron Minor hole | 47-54 s | cruise 299 m/s straight 35-40 s to the hole (run 1 by the game's own Goto 68 % of it); "Defend yourself" ignored | 109 s (the airlock out, then the hole) | as above; Goto where as fast (A32) |
| Omicron Minor -> Toledo | 63-66 s | "Destroy all of the Nomad ships" ignored: 85-87 % cruise straight to Toledo, no launches | 226 s (escorted Juni 165 s: the Toledo goal blocked - fixed 23 Oct, untested) | the script goal (within 8 km of Toledo) |

**The user's play-by-play of the lair (23 Oct 2026; outranks the table above where they differ - CAL #10):**
- The player reaches the lair and **immediately targets the generators**; each gets full attention and is destroyed
  with maximum DPS.
- On each kill: **charge the cruise**, often **countermeasures pre-emptively** (the Nomads are trigger-happy with
  cruise disruptors); **cruise most of the way to the nearest generator in a mostly straight line, smoothly round the
  geometry as needed - minimal jerky motion if any**; at the next generator maximum DPS again.
- After the last generator: **afterburner straight to the core entrance, the cruise charge engaged just before the
  entrance** (the user's guess: entering the core turns active cruise off but does not stop a running charge - to be
  verified in game).
- In the core: cruise engaged, straight ahead to the waypoint; two obstacles taken **without slowing even a bit** - a
  rotating "turbine" and beyond it a small hole flown **dead centre**; the **power cell tractored without slowing**;
  cruise on to the exit.
- Clear of the exit port: **turn at once to the waypoint and full speed to the jump hole** before it collapses.
- The user: these are the pain points now - "VERY bespoke decisions and highly reactive maneuvering that is also
  delicate to extreme levels".

Gaps this study leaves open: the runners' line *inside* the lair between generators (which tunnel) is read only for run 1
gen 1 -> 2 (BEH 5); whether the cruise survives the airlock transit in the game (run 3 suggests yes); the HUD distance
convention at the generators (CAL #4, #8).

**Our autopilot**
- PASS full leg from Save5e67 (2 of 12 full runs: 5 failed on the collapse clock, 4 deaths; LEGLOG); from the lair 322 s,
  the three generators 92 s (runner pace, session 5). Gaps of the 627 s run (NAV, 2026-10-22_1348_M12_i3): **Omicron Minor
  -> Toledo +161 s** (fought 158 s); generators +49 s (since closed); exit -> Omicron Minor +45 s; core + power cell + exit
  +33 s; formation to the lair +20 s.
- Script goal "Omicron Minor -> within 8 km of Toledo" built in 4c7d3fe; in game (23 Oct) blocked twice - by the mark
  fallback, then by "Awaiting" read as the script's placeholder objective - both fixed (c7f51cf, c162ec6), the retest
  still open. The maintainer (22 Oct): "M12 is
  ignoring the objective and throwing itself at Nomads" (AP KNOWN PROBLEMS).

**Key notes for training**
- 2026-10-23 (session 8, the user: "compare failure points to the research data"; sections_dense + trace_run1 vs ours,
  research\tools\leg_path.py): **the runners' whole leg** - hull 0.70-0.86 on arrival in Omicron Minor, then no hull
  lost and no consumables there (nanobots never in M12, run 1 9 batteries in the core), 85-100 % cruise; gens -> core
  exit 20-22 s (charge on the way to the airlock, the core at 89-100 % cruise). **The jump hole (trace run 1):** cruise
  299 m/s down to 131 m, the jump scene from there (the request from range - the game's dock autopilot keeps cruising),
  the exit at 0 m/s with the charge started within 0.5 s, 300 m/s 9 s later (docks.tsv "cruise_kept" = the approach,
  not the exit). **Ours:** the request at 400 m, the game's dock slowed to 80 then 3-6 m/s (~13-15 s to the jump), the
  charge ~5-6 s after the exit; three Omicron Minor deaths had the charge reset by disruptors for up to 41 s at 80 m/s
  among 9 attackers with nanobots / batteries at 0 (the CMs were spent one per missile as budgeted). Built: 1ef7ea1 (a
  charge not done in 10 s -> 12 s afterburner), af80aa5 (consumable reserve ~15 %), a52ecae (request a gate / hole ~1.5
  km out while cruising). Open: start the charge at once after a jump-in.
- 2026-10-23 (session 8, **30b8fb1: 3 PASS 389 (best) / 393 / 403**, gate_s8u): the planner before an "out first" elbow
  and a failed plan retried once the ship is 60 m off its start. Over 12 earlier runs gen 3 -> core entry was 21.0-21.5 s
  whenever the first plan found a way (3 of 3), 23 with an elbow, 28-45 with "out + elbow" (8 of 8: legs beside the trench
  walls at 80 m/s under the guard, planned again 1-2 times); now 22.0 / 28.4 / 22.1. Also in this set: no 1.5 s
  waypoint-list wait per trip (a5caabb / dd64b64 - every lair trip paused 1.5 s before planning), the last Dock objective
  kept under a placeholder (73e8732 - s8s-i3: "Dock with Planet Toledo" -> the `dont_run` nag -> "Awaiting", followed Juni
  5 min, FAIL 724). Sections (best run): banner 71.2, gens 81.6 from the banner (try 3 74.2), gen 3 -> core 22.1 (~9),
  core -> cell 12.8 (10.8), cell -> exit 8.8 (2.5), exit -> hole 47.4 (42.1); Omicron Minor: 4 s frozen at the jump
  exit, ~8 s cruise charge at 80 m/s, then 300 m/s straight to the ring (near the runners').
- 2026-10-23 (session 8, way following, ff430f5 - a corner skipped when the next is in plain sight): 2 PASS **392** (best)
  / 405, 1 FAIL (death in Omicron Minor, 376 s: 7 Nomads, every cruise charge disrupted, batteries 0, hull 0.95 -> 0.08 in
  1 s). Gen 3 -> core entry **21.3 / 21.5 s** (c6ad02e's pair: 45.0 / 21.3 - the slow one circled the "out" leg's end 11
  s at 78 m/s, inside the turning circle). Each skip was followed by a new plan ("off the way" judged from the skipped
  corner) - cb151aa starts the way at the ship. Next gap: cell -> core exit 14.5 / 17.5 vs 2.5: the airlock grant
  restarts the trip, the fast dock brakes for the turn (not lined up yet) and drops the cruise at 296 m/s; on the planned
  way (line to p2 not clear in the tube) the burner never lit - judged by the nose to the door, not the carrot (ece2973).
- 2026-10-23 (session 8, after the leg gate - shared fixes for other legs, none aimed at M12): 0a94207 / 38f66d5 5 PASS
  (436, 402, 399, 423, 403); 54ecc2b 1 FAIL - death by attrition (all 50 CMs, nanobots and batteries spent in the lair;
  in Omicron Minor every charge disrupted at 80 m/s); **17fd2b2 (CM budget: 1 drop per missile under 25, under 12 only vs
  a cruise disruptor while charging) 3 PASS 409 / 423 / 393 (38 CMs left)**. Gen 3 -> core entry still ~20-30 s: from the
  kill point no way plans for ~4 s (the 25 m start offset did not help - the candidates are blocked there).
- 2026-10-23 (session 8, **3 full legs of b06d0f7** - elbows each second, airlock line-up lapses, rejoin 3 s ahead,
  M12-s8-f11-a/b/c): **2 PASS (417, 407 s), 1 FAIL** (c: died at the Omicron Minor hole - the fast dock's queue shortcut
  rushed to the entrance behind a Nomad going in and parked there under 5 attackers, hull 0.56 -> dead in 4 s; now: no
  rush under fire, a running rush ends when fire comes). Core -> cell 13.6-17.9 in all 3, the lair door 6-8 s, gen 3 -> core
  entry 21.9-29.1 (the first plan at the kill point still none; elbows 2-4 s later as the ship drifts - first legs of
  150 m added: the user's slide out was 158 m). Core exit 14.6-17.6 (to read). Exit -> hole ~42 in all 3.
- 2026-10-23 (session 8, **3 full legs of 250c218** - level out-first leg, M12-s8-f10-a/b/c): **3 PASS (393 - the best -,
  491, 404 s)**. Gen 3 -> core entry 24.2 / 61.6 / 21.9: the first plan from the kill point still none, an elbow 6 s later
  at the planner's retry (now: the elbows alone each second while no way is known); b: arrived over the lair door at 300 m/s
  in cruise, "lined" 61 m above it, overshot the 90 deg turn and the sticky line-up cruised out to 1.2 km - 25 s (now: an
  airlock line-up lapses outside its cone, and lined with the nose 45 deg+ off = engine speed too). b core exit 63.9 s: at
  the cell 128 deg off the exit, a lattice way into a wall, ~20 s at 3-37 m/s in the radiation (hull 0.40) until an
  "out + elbow" replan. Core -> cell 13.8-15.3 in all 3 (the rejoin at 3 s of speed, held through one failed test - built).
- 2026-10-23 (session 8, **3 full legs of 278acc9** - out first, then the elbow, M12-s8-f9-a/b/c): **3 PASS (402, 402, 423
  s)** - the tightest set. Hops now take "out + elbow" / "elbow" ways (0.1-2.6 ms). Gen 3 -> core entry still 30-31 s: from
  the kill point no candidate cleared (only climbs of 27 deg+ were tried). Ray probe (ap ray, instance 3): our kill point
  (659, -20, -1566) -> the user's (759, -15, -1444) clear; the user's climb to (75, 398, -1410) clear; the level leg to the
  airlock top (-1058, 415, -1294) clear - so a level first leg was missing (added: 8 headings x 3 climbs incl. level).
  Core -> cell 13.9 / 21.4 / 34.1 (c: slow - to read).
- 2026-10-23 (session 8, **3 full legs of a144c01** - elbow ways + the line-of-approach rejoin, M12-s8-f8-a/b/c): **3 PASS
  (429, 415, 394 s - the best)**. Control -> 500 m of the hole 239.6-260.3 s (try 3 209.4); generators 79-82 s from the
  banner; core -> cell 14.1-16.9 (the rejoin fired past the wheel in all 3); core exit 5.6-13.4; exit -> hole 42-56; Omicron
  Minor -> landed 75-96 (a: heavy cruise-disruptor fire). Gen 3 -> core entry 22-32 s: no direct elbow cleared from beside
  generator 3 in the trench (657, -19, -1574) - the lattice way went back east first; the user's try 3 killed it from the
  far side (x ~760, sliding +z) and climbed out at ~45 deg (next, built: "out first, then the elbow" - 8 headings x 2
  climbs, 250 / 450 m, at most 1.6x the straight way). Omicron Minor: ~17.3 km in ~70 s - charge from rest after the jump
  ~8 s, cruise ~55, dock ~7; within ~10 s of the runners.
- 2026-10-23 (session 8, **3 full legs of 504d7b0** - same-object trip kept + missiles at refire at a static hold,
  M12-s8-f6-a/b/c): **3 PASS (407, 430, 411 s)**. Missile salvos 16-17 per leg (were 3); generator 1 down 12.5-14.5 s after
  the banner, banner -> gen 3 79-95 s (kill ~10 s from arrival; the hop ~19.5 s from the kill to the first torpedo at 1 km
  is now the bigger part). The hole restart is gone. Gen 3 -> core entry still 30-36 s: the straight line to the airlock
  top is blocked, the first plan finds none (77 000 rays), then a 3D lattice way of 2.6-3.3 km for 1.4-1.7 km straight;
  the user's try 3: climb ~45 deg to y ~410, level along x at 200 m/s, drop into the door at 80 (~14 s). Core -> cell
  14-24 s: past the wheel the way round the hub at y -395 met structure (295 -> 70 m/s). Next (built): an elbow way first
  (one via point at the destination's height +-150 m, both legs ray-clear) and a fly-through rejoins its line of approach.
- 2026-10-23 (session 8, **3 full legs of 1f9a39e** - fix 5, trip kept, M12-s8-f5-a/b/c): **2 PASS (404 - the best -, 421 s),
  1 FAIL** (b: died at the Omicron Minor hole - "Take the Jump Hole" came 2 s after our granted request, the objective
  restarted the trip to the same hole, the game's dock was cancelled, the ship stopped 147 m out among 10 Nomads, dead in
  4 s; EVERY run restarted there - fixed: a trip to the object the running one goes to is kept). Fix 5 fired in all 3
  ("trip kept" 40-47 m): gen 3 -> core entry 22.1 / 33.4 s (was 35), core exit 5.8 / 7.5 s (was 11-14). Generators: one
  4-missile salvo per generator - the pilot's missile_launch_interval_time (20-45 s) paced the missiles while torpedoes
  went every 2 s (fix 6: at a hold on a static target missiles refire at the launcher's 2 s; 4 x 1212 per salvo).
- 2026-10-23 (session 8, **3 full legs of a061c04** - the four fixes, M12-s8-f1-a/b/c): **3 PASS (451, 407, 429 s; baseline
  498 / 454 / 516)**. All four fired in game: the lair door entered in 6.6-6.8 s at 80 m/s (was 22-30 s of circling), the
  power cell kept the trip (no turn), the right exit airlock (out 9.5-11 s), Omicron Minor -> landed 75-92 s (was 120; a:
  cruise disruptors reset the charge again and again). Gen 3 -> core entry still 35 s (a, b): the pre-stage trip ran at
  200 m/s toward the airlock top, "Fly to the Waypoint" restarted it to a point 47 m off - braked to 80, 1.5 s plot, a 3.2
  km lattice way back (fix 5, 1f9a39e: a trip to within 150 m of the running one's destination keeps it). Core exit 11-14 s.
- 2026-10-23 (session 8, unattended, **baseline: 3 FULL legs of 84bd318 from Save5e67**, M12-s8-base-a/b/c): **3 PASS (498, 454,
  516 s; the full-leg best was 627)**. Base 58 s (accept + launch), control -> 500 m of the hole 261-305 s, Omicron Minor
  -> landed on Toledo **120 s both runs read** (runners 63-66). Sections: gen 3 -> core entry 21.5 / 53.2 s, core -> cell
  14.6-25.7, cell -> exit 8.7-14.7, exit -> hole 47-57. Read from the logs: (1) Omicron Minor: the trip to 0.7 x 8 km of
  Toledo *arrives* (52 m/s, cruise lost) and charges again for the 3 km ring trigger it armed (~20 s); the first cruise
  charge after the hole took 12.6 s under 9 attackers (cruise disruptors). (2) The lair top: the airlock run circled the
  door in cruise at 290-300 m/s, 400-740 m off its axis, 22-30 s, until it fell to 80 m/s and entered in ~7 s. (3) The
  power cell spawns ~845 m off: a trip "to" it turned the ship about at 297 m/s; the exit then 164 deg behind (r3-c: 36 s).
  (4) i3: the exit grant picked the ENTRY airlock (nearest within 3 km) - two refused requests. Fixes in a061c04.
- 2026-10-23 (session 7, **3 runs of 84bd318** - the path follow plans again when 250 m off its leg or 8 s without
  progress; M12-s7-r3-a/b/c): **3 PASS (499, 482, 477 s)** - the first fully reliable set. Generators 93-95 s from the
  banner, gen 3 -> core entry 55.4 / 45.6 / **22.0** s, core -> cell 14-17 s, cell -> exit 11.5 / 12.8 / 36.2 s, control
  -> 500 m of the hole 284-298 s (best 273.1, try 3 209.4). The core trap (z3-b) did not recur. Next gaps vs try 3:
  generators ~20 s, gen 3 -> core 13-46 s, the exit leg 9-34 s, Omicron Minor -> Toledo.
- 2026-10-23 (session 7, **3 runs of 75a2d8f** - the airlock's planned way only beyond 400 m of p2, M12-s7-z3-a/b/c):
  **2 PASS (463 s - the best from M12_ck_launch -, 485 s), 1 FAIL** (b: stuck inside the core after the wheel, the
  travel's unstick x4 at 0-2 m/s - stopped). The airlock is fixed: all three entered (gen 3 -> core entry 36.2 / 53.3 /
  33.5 s). Generators 92-96 s from the banner, hops 34-45 s, no hop stalls. Best control -> 500 m of the hole **273.1 s**
  (try 3 209.4). Core: a 14.1 + 12.5 s, c 34.5 + 9.5 s, b stuck - the core travel is the next unreliable part.
- 2026-10-23 (session 7, **3 runs of f718e4a** - the beside-the-door rule reverted, M12-s7-y3-a/b/c): 1 PASS (494 s),
  2 FAIL (b: airlock stall; c: airlock 105.6 s, then the core travel "arrived-close" 1.6 km short, a 3 km way for 890 m
  straight, the cell tractored from 600-860 m without coming in - the hole collapsed at 600 s). Generators 88-107 s from
  the banner. The circling was NOT the reverted rule: the airlock run's line check used the aim inside the airlock (never
  clear), so it always planned to p2 and, near p2, orbited it at engine speed (210-380 m from the mount = around p2, 302
  m above it). Fix built after these runs (untested): the airlock's planned way only beyond 400 m from p2, judged by the
  line to p2. Also open: the core travel (arrived-close against structure, long lattice ways).
- 2026-10-23 (session 7, **3 runs of 10bff5c at once**, M12-s7-x3-a/b/c): 1 PASS (521 s), 2 FAIL - both a 60 s STALL at
  the lair airlock. Banner -> gen 3 112.6 / 109.5 / 100.2 s (gen 1 16-19, gen 2 39-43, gen 3 39-55: the hops are
  steady now - no stalls, no wedges). **The airlock is the regression**: all three arrived at its top fast (b, c at 300
  m/s, the nose ~90 deg off the entry, 47-84 m from p2), the "clear line from beside the door - straight in" rule
  (9f8331f) took over, and the run circled the door at 77-80 m/s, 210-380 m from the mount - a got in after ~50 s
  (gen 3 -> core 65.5 s), b and c never. Core 14.3 + 13.7 s (a). Verdict: revert that rule (and its turn-speed
  companion), keep p2 as the plan target; then 3 runs again.
- 2026-10-23 (session 7, after the 480 s PASS - the gen 3 -> core work): 6 runs, 2 PASS (518, 554), 4 FAIL (hop stalls in
  the trench x2 with the 3D lattice, a 153 s generator 3 under 16 attackers with evade flips, a stall at the airlock dock).
  Gen 3 -> core entry 40.3 -> 34-35 s (airlock straight in from beside the door; the airlock plans to p2); the core 14.8 /
  13.5 s (the lattice found a way through). Hop times vary 31-86 s run to run (cruise disruptors reset the charges;
  countermeasures now drop while charging). Lesson: run-to-run variance is large - judge a change by 2-3 runs, and a
  path planner change touches every leg's travel (the decision sweep + leg gate are the guard). Uncommitted to a verdict:
  85cad5a (hops on planes again + stuck back-off) and the no-dodge-while-hopping rule, both untested.
- 2026-10-23 (session 7, last run M12-s7-holewait, 005a7bb): **PASS 480 s from M12_ck_launch** (that leg's best was 718)
  - control -> 500 m of the hole **284.1 s**: banner 71.2, generators 90.6 from the banner (18.7 / 40.7 / 31.2), gen 3 ->
  core entry 40.3, core -> cell 14.3, cell -> exit 20.9, exit -> hole 46.9; Omicron Minor -> landed on Toledo 121 s
  (was 226; the 8 km trigger, then the 3 km trigger it arms - GoalsArmedBy - then the fast dock; nothing fought). The
  run before died 440 m short of the hole: the game's dock parked the ship among 10 Nomads (now: circle the entrance).
- 2026-10-23 (session 7, the user watching every run; `research\tools\leg_sections.py M12 <log> <motion> --ref <try 3>`):
  control -> 500 m of the hole **298.6 s** (was ~386; try 3 209.4). Sections ours / try 3: banner 71.1 / 70.6 (script-
  paced), generator 1 **15.9** after the banner (pre-stage hold through the dialogue, torpedoes every 2 s), gen 1 -> 2
  46.1, gen 2 -> 3 40.5 (try 3 ~37 each), gen 3 -> core entry 41.2 / ~9, core -> cell 20.0 / 10.8, cell -> exit 16.5 /
  2.5, exit -> hole 47.3 / 42.1. Fixed this session: the lair's own hostile hull behind a generator held the guns (60 s
  STALL); fights during the 31 s dialogue and after generator 3 (pre-stage: the next step's targets); the core crawl at
  8 m/s (sphere avoidance inside the radiation zone); the staging arc over the lair (80 m/s); fake "arrived" + threat
  fights; the core exit's 4 s wait; Omicron Minor stood by Juni after the 8 km trigger (the armed 3 km trigger is the
  trip - untested). **The user's corrections:** mines add DPS but only from a lateral run along the hull at near-zero gap
  ("a pure lateral run along the hull is even better than what I did" - the reverse taps were the pad layout's
  convenience): hold gap 20 m, 35 m/s along the hull, the gap kept outside a loaded launcher's blast (+10 m - at 15 m no
  torpedo went); the pre-stage hold faces the generator (pitch too); between generators "a concave line ... within the
  trench along its inner perimeter" - try 3 dips from r 1900 (the generators, from the airlock axis) to r 1350-1500 (A
  -> B) / 1100 (B -> C), y within +-50, keeping the middle between the torus' upper and lower parts ("identical distance
  ... above and below the flight path"); the turbine: "flew too close to the turbine's center"; no fights after the
  core exit. Open: the hops still zigzag (planner: 80 m berth first + centring, untested), the airlock top overshoots
  at 300 m/s into a vertical entry, the core's planner finds no way (up to 24 000 rays - capped at 8 000), the wheel scan
  reads -48 deg/s and a 390 m ring (more than the wheel in the grid), the exit leg 16 s.
- 2026-10-23 (session 6) **TIME TO BEAT - the M12 opening, control after the launch scene -> 500 m from the Omicron
  Minor hole: ~202 s** (the user's try 3, "an excellent run": 209.4 s actual; corrected by the user's own reading:
  afterburner straight from the generator-3 kill instead of a cruise charge -2.7 s, no target selection on the two hops
  -2 s, turn to the hole at once on the core exit -2.7 s). Sections (actual / to beat): control -> generator banner 70.5
  (script-paced: the 2.7 km trigger + ~31 s dialogue; at generator 1 before the banner), banner -> core entry 83.3 / 78.6
  (generators 74.2 s from the banner - **beats all three runners' 80-82**), core 13.3 (run 1 ~13), exit -> 500 m of the
  hole 42.3 / 39.6. Our autopilot today ~386 s over the same span. Reference files `research\experience\reference\
  M12_user_2026-10-23_try3_*` (motion trace, log excerpt; video `research\experience\shots\2026-10-23_013408_user_M12_try2`).
  How: cruise hops between generators (charge on the kill - 8 s incl. the ramp - ~7-9 s of cruise over ~2.3 km, brake
  245 -> 110 m/s in 0.4 s), throttle 0 while holding at a generator, one break-off to the next generator while the last
  salvo was still in flight (the user: "the correct assumption the generator I'm leaving is going to be destroyed" -
  A30, launch / leave on the kill); afterburner to the core entrance, the charge started 1.9 s before the entry at 122
  m/s; in the core straight from the entry, out ~175-195 m left of the axis through a turbine gap at z ~400 at 240-301
  m/s (the wheel: 6 spokes, 36 deg/s - M12.md "The core"), back on the axis through the small hole at z ~-600 at 300
  m/s, 20-52 m off the axis to the exit; the active cruise survives the exit transit (59 -> 296 m/s in 1 s); out of the
  exit 3 s downward (-y, the exit's direction) before the turn, then a straight cruise to the hole. The user also: their
  shot timing at the generators was not 100 % (windows not fully used) - beatable there too.
  **Countermeasures (the user: "I spammed countermeasures so much that I actually used the last ones out of the core" -
  the Nomads persistent with cruise disruptors):** 50 at the launch -> 45 (~14 s after the banner) -> 33 (hop 1 -> 2) ->
  12 (hop 2 -> 3: 21 dropped in ~16 s) -> 7 (generator 3) -> 3 (core entry) -> 0 near the hole; batteries 29 -> 20 in one
  burst of 9, nanobots untouched. The incoming cruise disruptors are not in the log (player flight) - an autopilot run
  through the lair logs them (incoming missiles, cm outcomes): budget the 50 over the whole leg, drop only against a
  disruptor in flight toward us during a charge, keep a reserve for the exit -> hole cruise.
- 2026-10-23 (session 6, the user's own run as the reference - main install, motion trace player rows; the user: rusty
  approaches, a reversal at generator 1, "mediocre orbits", the hop to generator 2 broken by cruise disruptors - no
  countermeasures in time, **the hop 2 -> 3 "mostly on point"**, a crash into the turbine): generators **83 s** (runners
  80-82, ours 149); hop 2 -> 3 = charge 5 s + ramp ~3 s + cruise ~7 s over ~2.3 km, braked to 113 m/s at the generator;
  generators down -> out of the core 27 s **with the crash** (runners 20-22, ours 55); core entry already charging (16
  m/s), 311 m/s by z 390, the turbine hit at z ~365 ~150 m off the axis (M12.md "The core"), then the axis through the
  small hole at 260-299 m/s. Copy: cruise hops between generators with countermeasures before the charge; the turbine
  needs its real position / rotation (measured: 6 spokes, 36 deg/s, pivot on the axis at z ~400; the ray test sees it as class 0x1 hits - M12.md).
- 2026-10-23 (session 6): PASS 667 / 629 s. Fixed: the hold re-anchored on the lair's lattice 3 km short of a shield generator (8 min, the collapse clock failed it) - now only the target's own hull. Toledo: the goal was blocked twice (the mark fallback; then "Awaiting" = the script's placeholder objective) - both fixed, retest. User: travel inside the lair very sub-optimal, collisions near the base. Our sections vs best of 3: generators 149 vs 80-82, generators down -> exit 55 vs 20-22, exit -> Omicron Minor 109 vs 47-54, Omicron Minor -> Toledo 226 vs 66. Motion trace: inside the lair the cruise is wanted ~90 % at 119-198 m/s mean, p10 80 (the charge breaks on the turns), afterburner 0-1 %; runners 237-299 m/s - afterburner in tight geometry next.
- 2026-10-23 (session 9, unattended, sets s9a-s9y = 75 full legs from Save5e67; verdicts per change, git log for detail):
  **s9y 367 / 373 / 364 (best set, best 364)**; s9k-s9y means 368-431, 4 deaths in 45 legs (all in the breakout or
  Omicron Minor after a lost cruise). Kept: airlock run - no list wait under the cruise lock, the lock gives way after a
  pass beside the door (59a015d), the guard leaves a lined-up run (e1c7016); static hold - gap >= the launch need, push
  back with 8 m overshoot (223e12d, b011598), close static hull = on-line (756ea21); pursuit brakes by the model's stop
  (05f6219: was 3 brake-burn cycles per generator approach); a failed way plan retried 60 m off the nearest solid
  (d1a0705: gen 3 -> core 26-28 -> 19-20 s); lair top - the door's line read from its dock bay, staged 50 m out, the
  run curves in level with the mouth like try 3 (60e4f90, f3106c8, 3524a65); **the core exit "hit at z -1100" is a
  STATIC PLATE (probe; M12.md), not spokes** - PassageVia: the passage point 50 m to the side, then a line parallel
  through (d0df954, 3b6417a, 79ead46: 3 of 3 passed in s9x); the wheel's crossing ring = the smallest half free
  (0a40dba: the 410 m rings lost ~20 s at the hub); a charge reset under fire = 8 s afterburner at once (4e6e6ef);
  under fire a lined-up fast run keeps its speed to the hole's normal request point (bf7dc5d, untested). Reverted: the
  fly-through centre over an airlock (no cruise to the lair, +26 s), the rejoin's speed margin (hub circling), the
  "far spokes" wheel timing (wrong hypothesis: video misread - the probe settled it). Measured: the user's "burn,
  engine kill, charge" does not hold speed here (docs\game\README.md "Engine kill"). Open: Omicron Minor deaths (followers
  through the hole + batteries spent before), the lair still ~10-15 s behind try 3, consumables drained by the exit.
  Lesson (the user, 23 Oct: "drifting?"): probe a mechanism before fixing it; 54 shared commits went untested on the
  other legs - the gate s9gate ran them: 11 PASS, no regression (M11 mine, M13 / M09 known). **s9z (bf7dc5d: the hole
  at speed) 372 / 395 / 370 / 362 (best 362), no deaths.** Remaining M12 gap (s9y-s9z vs try 3): the lair 92-101 s
  vs 83 (hops lose cruise to guard swings off their way in ~2 of 3 runs - 4852aeb untested); core, exit and hole within
  ~2 s of try 3; the base (58 s) and Omicron Minor -> Toledo not yet compared with the runners.
- 2026-10-24 (session 10, the improvement session; sets M12-s10-<v>, 6 legs a side, `splits.py compare`, routes
  routecmp.py (development history)): **par's M12 split was a banner artefact** - run 3 (par) crosses door + core in cruise, the exit
  flash at v13730.2 (frames), its "Fly to the Core / Tractor / Exit / Defend" banners a ~4 s-each display queue after it;
  checkpoints.tsv now hand-reads r3 core 222.7 / cell 229.1 (estimate) / exit 231.4. Real gaps: inside the core (cell 11 vs
  ~6) and the hops, not exit -> hole (ours 54.5 = run 3's 53.8). PB 355 (s10-i), sum of golds 340 (par 348).
  **Kept (switches, off by default until the gate):** `ring_request 10` - Toledo landed at p2 at 300 m/s (probe: the scene
  0.03 s after the request, dock 25.0 vs 30.8 s; set B M12.end -6.0 s, 6 / 6); `airlock_charge_at 0.5` (the user: 50 % at
  the core entry); `wait_flies` + `airlock_burn` (the way in only: gen 3 -> core entry 17.8 -> 15.4 s, new gold 14.3);
  `tractor_exit_run` (the exit run at the cell's tractor - in its first run the core exit 5.3 s ahead of par).
  **Dropped (made it worse):** `rejoin_nearest`, `wheel_parallel` (a near-crash along the hub), `travel_passage` (dodged the
  core's ~90 m middle hole), `arc_bulge` (fired inside the core, 4.3 km arcs at the generators), `noway_climb` (never fired);
  `airlock_burn` at the core exit (7 fail states, sets C-G: the exit run circled the hub and missed the door).
  **Open:** gen 1 -> 2 route - the probe (research\experience\misc\m12_lair_wall_profile.tsv + m12_lair_scan_top.txt): the
  outer wall bulges from x -2080 (z 0) to -2666 (z -1250), pylons jut 250-450 m out at z -200 / -700 / -1100 / -2100,
  the user's try 3 runs 140-260 m outside the wall within ~50 m of the pylons. **The user chose the 3D map** - done
  (instance 4: 2,320 radial rays y -150..150 x z 600..-3000 + six along-trench scans, research\experience\misc\
  m12_lair_wall_3d.tsv / m12_lair_pylons_map.txt / m12_lair_fins_scan.txt): the "pylons" are **hoop frames** across the
  trench, 25-50 m thick, 180-240 m tall, outer posts 250-450 m off the wall, at z ~-210 / -690 / -1110 / -1575 / -2090 /
  -2260; try 3 threads every window (at z -1112 only ~60 m tall at the crossing, diagonal struts across). `hug_route` v2
  (the wall behind the posts, trench-middle heights, window search) found the first hoop's window but its legs clipped the
  struts (probes 3-4: fell back). `hop_narrow` (the 30 m berth when 12 % shorter) did not win at the first plan; the
  re-plans used it. Probes 1 / 5 (hop_cruise_hold, no hug_route): gen 1 -> 2 29.6 / 29.0 s kill to kill, on the user's
  line (mean 58 m, max 170) - the remaining hop gap is gen 2 -> 3 (30.6 s, 15 s under 100 m/s vs the user's 5). Probe 5
  also looped gen 3 -> core entry (1 km off route) and the core exit (6.1 km flown, 23 s) - open.
  **Sets J / K (~04:15):** the hop flip-flop's cause found and fixed - the game's cruise flag reads 0 while charging, the
  hop priced a fresh charge each frame (`hop_cruise_hold` now times its own charge: 2-3 toggles a leg, was 94-149);
  `passage_window` (the opening's centre: the middle hole centred, the plate's open side found); `tractor_exit_range` 600
  (the early exit run before the middle hole turned the ship about - set J fail); `hop_reset_burn`. **Set K = all kept
  switches: 6 / 6 PASS but median 379.4 vs set B's 364.2** - gen 3 -> core entry 24.4 vs 17.8 (the planner's "none" x3
  from the kill point, 2.5-3.6 km ways; `noway_climb` untested there), the core exit still looped in 2 of 6 (24 s, the
  cruise held), gen 1 -> 2 off the user's line in 4 of 6, Omicron Minor disruptors (80-88 s) in 2. **Best config so far =
  set B (ring_request 10, airlock_charge_at 0.5, rejoin_nearest 1): 6 / 6, 364.2.** M12 not at par (PB 355, +6); the
  remaining gaps need the core entry / exit flows reworked as one design (probe the core like the trench), not more
  one-switch fixes. The hop's cruise
  flip-flop (94-149 toggles in 7 of 15 legs) is intermittent; `hop_cruise_hold` did not stop it - the hop event now logs
  the plan. A death at generator 2's hold (batteries 0, the "exposed" orbit 0.3 s before the killing torpedo). Exit ->
  hole when early: a Nomad collision near the hole, the under-fire request at 80 m/s (+8 s).
- 2026-10-24 (session 11, unattended; segment practice from checkpoint saves - tools\test\README.md "The test loop" 4): **M12 checkpoint
  saves** banner..hole (label M12-s11-saves; a native save costs ~120 ms, no stall). Segment banner -> gen3 noise (set
  s11k, 18 runs, in effect A/A): medians gen1 15.4 / gen2 33.6 / gen3 28.7 s. **Generator ordnance** (the maintainer: "some
  generator runs don't quite make full use of torpedoes and mines"; holdstats.py (development history)): no mine ever dropped (the mine
  gap 40 m < the ~50 m hold the torpedoes' blast need sets); ~45 % of holds (mostly gen 3) had a 6-8 s torpedo gap -
  the hold settles at a 40-45 m hull gap there, under the launch need (~47); the 2-torpedo floor left the last ~5,000 hp
  to the guns. Set s11o (6 / arm): `leave_on_kill` v2 (finishing torpedo + the predicted kill) -0.3 / -0.8 / -0.9 s, the
  prediction right 13 of 13 (kill 0.0-2.0 s later); `static_hold_hullgap` gen 3 +1.1 s, `ready=0` 10 -> 19 (did not fix
  the settle - salvo-check now logs hold-gap / torp-need / to-point: probe before another try); `static_hold_mine_gap 60`
  ~100 mines, no gain (326 hull each: too weak to matter). Confirm set s11p (a vs b, 12 each). **Omicron Minor -> Toledo**
  (38 runs of 23-24 Oct): no charge reset - mean 65.2 s (par 63.3); with resets (13 runs) 77.7 s, ~5 s per reset: the
  Nomads' cruise disruptors (nomad_cruise_disruptor01: seeker 2.7 km, ~1,000 m/s, 3.1 s, 530 hull; refire 0.5 s) hit
  the charge right after the jump-in; the reactive CMs (one tracked missile, 192-429 m) come ~0.4 s before impact, with
  4 in flight. Set s11g (full legs, 6 / arm): `charge_cm` resets 1 / 9 Omicron runs vs 2 / 10, 8-34 CMs a leg - not
  proven, off; `jumpin_burn` never fired (the M12 hole is the objective's jump, not the travel mode's - fixed in v3).
  The M12.hole and M12.gen3 saves are unusable (tools\test\README.md "The test loop" 4). **Core fails** (the cruise dropped / the
  exit not reached): with `airlock_charge_at 0.5` 17 of 71 legs (24 %, rejoin_nearest on or off alike), without it 0 of
  6 here and 0 of ~76 gate legs before session 10. Mechanics (motion traces, s11g-b / s11h-a): after the turbine the
  rejoin leaves the ship ~200 m off the axis at the hub (the ~90 m hole at z -500) at 290 m/s - ~10 s of loops; at the
  plate the passage took the first clear opening (50 m to the horizontal side) and left the ship ~140 m off the exit
  door's axis ~150 m before its p2 (z -1235) - missed, the cruise lock dropped. Run 3 / try 3: turbine gap at r ~190,
  on the axis through the hole, over the plate at (4, 52), the door on the axis. `passage_axis` (the opening nearest the
  door's axis) did not apply in s11h (each trip resets its state; v2 keeps the last door read). s11h (27 runs from the
  banner save, all arms base in effect): 20 PASS, 5 core fails. Set s11i (9 / arm): without `airlock_charge_at` 2 / 9
  core fails as with it (the hypothesis not supported - the user's 0.5 kept); `passage_axis` (fired 6 / 9) and
  `jumpin_burn` v3 (fires at the Omicron Minor jump-in; +2 s there) no gain, off. **`ref_line` (kept, speedrun
  knowledge): the user's try-3 line through the core, pure pursuit, rotated about the exit door's axis to this run's
  turbine crossing - set s11s (banner save -> end, 12 / arm): 12 / 12 PASS vs 9 / 12 (all 3 base fails in the core),
  finishing median 238.0 vs 249.4 s; 10 of 12 crossings 13.3-14.6 s at 7-14 deg/s mean turn (try 3: 13 s).** One run
  rotated -81 deg and struck structure at z -228 (the core is not symmetric there; it looped 52 s, kept the cruise) -
  the rotation is now ray-tested and stepped back toward try 3's own azimuth until clear.
1. Toledo (+161 s): test the script goal - fly straight to Toledo, fight nothing (A21; user's report).
2. The 600 s collapse clock fails most full runs: budget the leg from launch; the runners need ~329 s launch -> Toledo
   (run 2, R2 P2).
3. Exit -> hole and core / power cell (+78 s): afterburner straight along the tunnel axes at ~200 m/s, cruise above
   ~1 km (BEH C1, A25); the geometry guard's 80-140 m/s and jitter are the known blockers (AP KNOWN PROBLEMS).
4. Generators: still at the hold (all runs: no slide here, CAL #5), fire on the banner, mines behind.

## FT12 - Toledo
Only the Toledo room scenes (landing flyover, Juni, Orillion's M13 offer) and the Accept.

| Run 1 (WR) | Run 2 | Run 3 | Best |
|---|---|---|---|
| 246.5 | 248.5 | 248.9 | 246.5 |

autopilot: not built yet (FT1 money step probe only). Our M13 leg starts at Toledo; the scenes are Esc-skipped.

**Key notes for training**
1. Esc and accept; refill batteries / nanobots full here (the Nomad battleship burns 27-29 batteries, CMB).

## M13 - Into the Dyson Sphere
Toledo -> defend the Order base: Nomad interceptors and the Nomad battleship -> Toledo docking order, dock and relaunch ->
escort Sinclair to the Osiris -> Osiris (refill) -> follow Orillion to the Nomad gate (fight at the gate) -> the barrier:
destroy the generators -> enter the Dyson sphere (airlock) -> the city generators -> the final cutscene.

**Why the sets since ab8 made no progress on the median (31 Oct 2026):** ab9 / pr1 / ab11 changed
the consumables and the launch rules, not where the time goes; ab11 died 3 / 5 at the city's first generator, holding
31-67 m off its outward face in front of the platforms. Probes ch1-ch2 (`city_hold_side`) moved the approach: ch1 picked
the side but never flew there (the pursuit kept the arrival side), the transit (19cf6932) fixed it - ch2 3 / 3 alive,
M13.end 161 / 158 / 150 (gold) vs 167. Still +90 on the leg: bsdown (+25), sphere (+20) and the city's ordnance (46 of
50 missiles spent on fighters before it: `missile_keep_big`, probe ch3) - the median moves only once the set flies them.

<!-- legtimes:M13:begin -->
| Run 1 (WR) | Run 2 | Run 3 | Best of 3 | Scene-free | Ours (best) | To go |
|---|---|---|---|---|---|---|
| 752 | 702 | 686 | 686 | 686 | 746 | 60 |

Our personal bests (full leg): 1194 (10-22 11:35) -> 909 (10-28 19:24) -> 892 (10-29 13:08) -> 879 (10-30 13:19) -> 864 (10-30 17:32) -> 785 (10-31 01:27) -> 783 (10-31 01:42) -> 756 (10-31 02:12) -> 746 (10-31 05:13) - what changed: LEGS.md "Personal-best history".
<!-- legtimes:M13:end -->

**How each runner does it**
- Run 1: 20 s of interceptors, then **cruise straight at the Nomad battleship to 0 m**; at the hull speed pulses 50-185 m/s
  with afterburner bursts every 5-7 s, **batteries 9 / 10 / 8 at once on each shield failure** (`motion\frames\
  B2_r1_m13_nomadbs.jpg` per BEH 2b); Osiris softlock 36 s after a load-skip (R1 (f)); **barrier: 4 generators in 74 s** -
  cruise cut at 188 m, stop at HUD 93-100 m, holds 60-100 m with a **one-way slide to the ship's right** (3 of 4 holds),
  torpedoes / Catapult / Slingshot every 2.0 s, Driller mines every 1-2 s only while holding, batteries 9 at once twice,
  nanobots 28 kept, afterburner hops 4-8 s (BEH 1b / 1c, CAL #1 #5 #6, `reference\frames\r1_14398_M13_barrier.jpg`);
  **city: cruise ~2 km above the towers, holds under each satellite's cone at HUD ~200 m, ~20 fighters ignored, nanobots on
  the way out** (`reference\frames\r1_14514_M13_dyson_gen1.jpg`, BEH 5).
- Run 2: Nomad battleship 0 m, batteries 29 -> 0; docks the Nomad gate while the battleship lives; barrier holds 34-60 m
  with a right slide; **city satellites from inside the model (0 m)**; ends with no batteries (R2 P3; BEH 1b).
- Run 3: no Osiris softlock; barrier ~63 s with nanobots (no batteries aboard); city ~132 s (CMB fights.tsv).

**Per segment: what / how / advantage / risk vs ours (29 Oct 2026, the maintainer: "their times are your minimum goal";
from reference\events_dense_run{1,2,3}.tsv and fights.tsv; ours = docs\data\SPLITS.md 29 Oct 15:51 and the 29 Oct probes)**
| Segment (par / our gold / our PB seg) | What and how (runners) | Advantage | Risk / why safe for them | Ours |
|---|---|---|---|---|
| bsdown (45 / 73 / 110) | R1 cruises in at 270 m/s straight to 0 m, bursts 9 batteries ON ARRIVAL, then 10 and 8 (27 -> 0 in 21 s), dead in ~39 s. R2 afterburns in at ~190 m/s firing torpedo + Slingshot + Catapult every ~2 s from 1,358 m, at 0 m keeps moving 90-199 m/s (ab pulses), mines, batteries 9 / 10 / 9 every 8-14 s, dead ~46 s after targeting. Both fire every launcher every 2-3 s | no closing time; full ordnance rate the whole fight; motion keeps turrets / fighters off; batteries hold the shield up instead of a hull loss | vanilla 1.1: their own blasts at 0 m graze for 1/3. **HDE deals them in full** (docs\game\README.md "Explosion damage") - 0 m + torpedoes is lethal for us (four deaths); the batteries they burst are full (29) on arrival | crawl 600 -> 150 m at 40-50 m/s, then a still blind-spot hold 50-100 m off (one turret still on it), batteries spent before (arrive with 3-29), launches held by self_burst or the blast rule; 4 / 13 died. shape60 (contact hold): hull 1.0 but ~no launches |
| sinclair (33 / 41 / 85) | **(TIMER-DESTROY, 30 Oct 2026, ref.py M13 "DESTROY THE NOMADS" + the section before it)** the step 24420 ends on the script's clock (cap_timer -> trent_go_back 15 s unlocks Toledo's ring -> Orillion's 0460 -> 24430 ~20 s after the banner), so **no runner ever targets NomadCap2**: they leave the first battleship for Toledo during the 25 s cap_timer and **dock the moment the ring unlocks, before 24430 shows**. R2: battleship dead 14115, banner 14141, at it 1 nanobot / 3 mines / 2 batteries, targets Toledo +6 s, afterburner 193-199 m/s, stops at the ring +11, docked +14 (= kill +40 s = the unlock), 2.0 km flown, 2 interceptors killed in passing, hull 0.955 at the end. R3: 1.4 km flown from the banner (already near Toledo), one interceptor targeted 146-736 m, "Omicron Minor Docking Ring" 0-91 m at +14..+20, docked +20, 0 launches, 0 hull lost. R1: cruises at 300 m/s toward the ring ~14 s after the battleship's last launch, stopped at it ~7 s, docked ~kill +50 s | the clock fixes the step's end; the only time to win is being at the ring at the unlock (the dock, the base scene and the relaunch make the rest of par 33) | none for them: Cap2 never fought, the wings' respawns stop at trent_go_back; vanilla 1.1 vs HDE: no ordnance used, no difference | look0 (30 Oct): fought Cap2 from 3 km with 0 batteries, died 5 s after 24430 turning for Toledo; the full PASS runs fly the 4.9 km to the ring only at 24430 (mean 57.9 s, sd 12.0 over 8). `timer_destroy` (B): stage 300 m short of go_home's point during 24420, dock at 24430 (the unlock ~5 s earlier is not read yet: the next lever). **td1 (30 Oct, run-judged GOOD): A 57.3 +- 0.4 s (Cap2 fought, never killed), B 27.4 +- 0.6 s (no shot, 0 hull lost) - about at par like-for-like (our 24440 is 0.5 s after the dock, theirs at the relaunch: ~32 vs 33.2); full leg td1full 36.3 s to the relaunch from a 0-battery entry; the 25 s cap_timer gap before 24420 still chases Cap2 (6 torpedoes) where the runners fly to Toledo** |
| osiris (104 / 119 / 119) | cruise ~105 s behind Sinclair | - | - | +15: escort pace (follow / cruise rules) |
| barrier gens (65 / 95 / 104) | R1: 4 generators in 86 s, a salvo (torpedo + 2 missiles) every ~3.5 s from 73-96 m, moving 74-198 m/s (ab), 19 mines, batteries 9 + 9. R2: 6-99 m, batteries 9 then 19. R3: missiles only, 13 nanobots at once, no batteries, 68 s | constant fire at short range while moving; consumables in bursts at need | same HDE blast risk at 6-99 m (torpedoes); the generators' own defence weak, fighters ignored | +30: still holds, hops, one battery at a time (dossier notes 23 / 29 Oct) |
| end / city (129 / 152 / 152) | cruise across at ~274 m/s (~60 s, 8-9 km) to the first generator, salvos at ~150 m (R1 15 salvos, 20 mines), batteries / nanobots in bursts (R2 10 / 8 / 3), fighters ignored | travel at cruise; no fights with fighters | the city towers: cruise ~2 km above them (R1) | +24: big_coast city fixture 126-136 s (par 129), the full leg not run with it |
**Consistency** costs more than any segment: our golds sum to 779 (+94 over par), our PB is 890 (+205) - the deaths
(battleship, generators) and the slow fights in the PB run. The HDE difference decides the battleship and generator
design: the runners' 0 m + every launcher works only where our blasts cannot reach us.

**Our autopilot**
- PASS full leg from Save3989 once in 11 runs (8 deaths) - and that 1194 s pass flew the sphere letterboxed (the airlock
  lockout, fixed session 4: airlocks are flown through). Checkpoints: from St03 470 / 500 s with hold-and-salvo (barrier 124
  s for four; 4 of 16 runs passed), from the city 255 s (runners ~120 s) (LEGS.md, LEGLOG).
- Gaps of the 1194 s run (NAV, 2026-10-22_1115_M13_i4): **Dyson city +293 s**, **Nomad battleship + Toledo stop +120 s**,
  barrier generators +87 s, Sinclair escort +36 s. Faster than the runners: the Nomad gate (73 vs 84-112), the Osiris stop.
- 4c7d3fe tested 23 Oct 2026: the re-anchor follows the **target's own** hull only (it had met the sphere's towers 2 km
  short); slide 5 deg/s, mines every 1.5 s, exposed = faster slide in use (`static-hold exposed` events).

**Key notes for training**
- 2026-10-31 (M13-MIMIC 3-6, the maintainer watching; sets mm4-mm9 from S415): **the sphere gap is the 24470 detour** -
  `kill_ahead` (fly to generator 1 at once, fight it once juni_near_center fired) closed M13.sphere by ~27 s (83.2 / 76.7
  vs 99-112). **The S415 battleship deaths are the pull-away** (the maintainer's reading): every one followed `static-pass
  out`, the afterburner exit run a shield failure starts - `blind_no_pass` alone: 0 of 9 deaths at A's ~80 s. **The crawl
  is our approach volley** (8 launches take the battleship 120k -> ~56k before 300 m): a fast rush without the volley
  (standoff_hold) was safer and ~15 s slower. The city's lever is the hold (R1 ~200 m HUD at a dead stop; ours 82-112 m
  with the launchers banned after a burst 24-32 m from us), not the battery reserve. Next: the battleship approach of
  the work queue M13-MIMIC 4c (volley from range, a nose-on dash, a blind spot whose round path first meets hull >= ~100 m).
- 2026-10-30 (Q4 parked, unattended): three battleship slices, 75 segment legs `Save3989 -> M13.bsdown`, no verdict -
  ordnance from a burst-clear site (INCONCLUSIVE; the site check fails open), `static_volley` batteries before the
  battleship's volley (REVERT: spends them sooner, both arms end at 0), `blind_rush` with the fixed reserve
  (INCONCLUSIVE). Why they failed: every death is ONE turret volley of 3.9-5.7k on a low shield, and what decides it is
  the batteries left on reaching 300 m (>= 7: 15 / 15 lived) - our 16-27 s crawl through the cover drains them where
  the runners cross it in ~7 s; and bsdown's sigma 26.6 s hides any effect under ~27 s at 12 runs a side. Next: cut the
  variance first (Q3 fixed dt + seeds), then the runners' shape as ONE switch set (cruise in, 0 m, batteries on each
  failure), not one switch at a time (the autopilot session log, private, "Q4 slice 1 and 2, judged 30 Oct 2026").
- 2026-10-29 (the maintainer, after gate mpb22 / run mpb22b): **the ship eats too many hits at the generators** - unlike M12
  the Nomads keep aggro on the player; maneuvers are needed that keep time on the generators. mpb22b: after the sphere
  3 attackers took hull 0.79 -> 0.42 and nanobots 6 -> 1 at a still hold 52-60 m off (static-hold's "exposed" wide orbit
  lasted 6 s, batteries 0), died fleeing under 4 attackers (cruise charge reset). The runners (above): never a still
  hold - a steady one-way right slide at 60-100 m (R2 34-60 m), afterburner hops every 4-8 s, batteries 9 at once on
  each shield failure (nanobots kept), mines while holding; the city held under each satellite's cone at ~200 m, the
  fighters ignored. Two earlier M13 deaths were our own torpedoes (`self_burst`). Next: the hold's slide + battery dump.
- 2026-10-23 (session 6; user: "failed as soon as the player ship targeted a nomad ship rather than fly straight at the generators in the trenches"; "did not move with intent into the airlock"; "engaged some nomad fighters after it got in the dyson sphere rather than immediately leg it to the nearest generator"): script destroy goals - straight at the barrier generators (164-202 s from "Head to the Barrier" incl. the 11 km in; runners 106-124), the airlock run no longer restarted by threats (15 s to the transit), the city's generators rushed from the entry. From St03 PASS **422** s, from the city PASS **171** s (and 174); one city run died under 12 attackers 42-119 m off a 915 m generator with 0 batteries. Next: consumables (all 28 nanobots + 29 batteries went at the barrier one at a time; run 1 bursts 9 batteries on a failing shield, keeps nanobots for the city) and the city hold position (run 1: under each generator's cone at HUD ~200 m, ~2 km above the towers).
1. City (+293 s): cruise above the clutter straight to each generator, stop 0-200 m, salvo, leave on the kill; ignore the
   fighters (user: "inside the Dyson Sphere you can bumrush the generators and ignore the fighters completely", AP).
2. Nomad battleship (+120 s): 0 m with speed pulses every 3-8 s and **battery bursts of 7-10 per shield failure**, fire
   on every alignment (BEH B2, A31); cruise to it after the first interceptors instead of fighting them 36 s.
3. Barrier (124 s vs 63-87): slide to the right, batteries in bursts (~9) instead of letting the shield fail, launch from
   ~1 km on the approach, afterburner hops (A16 / A31).
4. Survival: 8 deaths in 11 full runs (Nomad guns 1630 per bolt at 40-115 m, AP): the hull floor and battery budget come
   before speed here; test the 4c7d3fe hold rework on St03 + full M13 first.
