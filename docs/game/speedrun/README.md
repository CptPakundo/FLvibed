# Speedrunning Freelancer: records, routes, money gates and skips versus the autopilot
Status: current (re-based 29 Oct 2026 at 7518008 on SPLITS.md 29 Oct 03:41 and dossier M04's 29 Oct notes; the older dated lines below are history) (before: re-based 25 Oct 2026 at 855745b on SPLITS.md 24 Oct 23:55 and dossier M04) (before: partly stale (25 Oct 2026: the PBs moved - M04 974, M10 1124, M09 724 - and sets s12-s13 landed, `docs\data\SPLITS.md` was regenerated 24 Oct 23:55; "What it means" needs a re-base on `docs\data\SPLITS.md` and the M04 dossier before the next autopilot session - **pending**, not attempted in the 25 Oct ~07:00 UI-build check-up nor in the ~12:15 HUD 2 one) (the "What it means" section re-based on `docs\data\SPLITS.md` on 24 Oct 2026; V2 / V3's "ours" numbers are dated and marked))
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 122 watched-path commits: the module split P0-P11e (moves, comments, map rows), M02 spawn_charge parked and ash_ride BAD, the engine-kill facts, lock_trap, the leg proof runs; SPLITS 5 Nov 21:23: PB total 12,034 (+1,987), sum of best 11,258 (+1,211); this note's tables not re-based)
Watch: modules/autopilot/docs/AUTOPILOT.md, modules/autopilot/src/autopilot_*.cpp, docs/game, docs/game/missions, docs/data/LEGS.md, docs/data/SPLITS.md, docs/data/checkpoints.tsv, docs/game/speedrun/dossier.md, docs\STATE.md
Evidence: research\evidence\speedrun\ (commodity_prices.tsv; runs_all.json; **runs\** = the three recordings analysed: per run notes.md, legs.tsv, events.tsv, banners.tsv, scenes.tsv, economy.tsv, loadouts.md, splits.tsv, frames, scripts; METHOD.md = the shared brief; **topics\combat\** = 22 fights x 3 runs (fights.tsv, HUD readings); **topics\navigation\** = 619 entries (docks.tsv), sections.tsv = every mission leg in sections vs our autopilot runs)
Sources: [video] the top-3 any% recordings (research\videos\speedruns\, provided by the user 22 Oct 2026, decoded frame by frame with ffmpeg, never played, no audio) with the runners' / commenters' notes beside them; [page] speedrun.com API and the two written route guides; [data] HDE goods.ini x market_commodities.ini; [page] StrategyWiki / forum notes; [repo] LEGS.md, research\experience\legs\ (our leg runs' phases / logs)

## What it means for FLvibed

*6 Nov 2026 (3c9c1390, short form):* no autopilot speed work since 31 Oct 18:00: M02 ash_ride, M13 and the rest are parked for the module split. `docs\data\SPLITS.md` (5 Nov 21:23): PB total 12,034 s (+1,987 on par 10,047), sum of best 11,258 (+1,211); M13 PB 744 (+58), M02 1098 (+223). **M02 Ashcroft (A22):** `spawn_charge` parked after sc1-sc4 (no coast in any run, 0 chase kills in 6); the data pass (the M02 Ashcroft escalation notes, private) gave `ash_ride` (06f9f68a), and probe ar1 was run-judged BAD: no coast, kills after his run point. The "M02 PB" of 771.7 / 763.5 in those commits are UNTIL totals from Save05c7 and came from the escort fight; they are not the leg's PB. **Engine kill, measured and corrected (A36):** the engine back on after a kill at cruise does not resume cruise (300 -> ~90 m/s in 0.5-0.7 s, a new ~8.5 s charge; c2c7e26a), and the velocity cannot be redirected during the coast, vanilla and HDE alike (7851745c, the maintainer, withdrawing an OCR inference). Section 7's "engine kill at cruise, coast in" items stand as one-way moves. By the maintainer's rule (ea92edc3), an apparent HDE / vanilla difference is a misread until a probe proves it.

*31 Oct 2026 ~15:20 (32c80fce, short form):* **the battleship's escalation step 2 failed** - `strafe_pass` (4a4bd7b1, lengthwise passes 150-250 m off the hull with afterburner pulses, from the M13 battleship-down escalation notes' data pass, private) flown as probe sp1 and run-judged BAD, parked (default 0; `AUTOPILOT.md` 'Flown 31 Oct 2026 ~14:52'): S415 -> M13.bsdown 87.7-105.0 s vs kb3 70.7-76.6 (segment par 45.0), banner -> kill 60-77 s vs runners 20-31; safe (hull 1.00 in all 5) but guns on the hull 9-17 % of the time, 14-34 launches held, ~40 % of each cycle beyond the ends and in turns; the full leg hit the FAIL STATE at bsdown (171 s). M13 rests until a new idea (escalation step 3). The pre-crash batch's final verdicts (934fbaab): set ab13 / `ally_kill` BAD on time (it works: allies kill the gate battleship in 8-14 s; barrier 90.2 vs 84.9), chase_kill + spawn_stage BAD. A locked-gate loop (ak2-b_i4: 154 'found no way') got a back-off (bd5d7af6, widened to Jump trips 44659916); fx2 still STALLs in 1 of 3 - the inferred cause is `wait_for_trent` re-locking the gate when our trip skips Orillion (the runners cruise behind him; not verified). **M02 Ashcroft, escalation step 1** (the M02 Ashcroft escalation notes' consensus, private, f8e1dd31): we sit 740-1,238 m from Ashcroft at 0-186 m/s when he spawns, press cruise only once he outruns the engine, and the cruise gap freezes at 1.4-1.5 km - proposed `spawn_charge` (a point on his line 250 m behind the spawn inside every leash, King's 3 km leash Li01_03 included; cruise pressed at his spawn); A36 answered (an engine kill at full cruise holds 300 -> 287 m/s over 6.8 s in HDE). SPLITS 15:10: M13 PB 744 (+58), sum of best 692.

*Check-up 31 Oct 2026 ~05:10 (short form, HEAD 4338909; 16 watched-path commits fc379a3..4338909):* the city-hold probes: `city_hold_side` (clearance e113fa73, transit 19cf6932 / aa79f7dd) - ch1 PASS 777.6 s (+91.8 vs par, +23 vs the 754.6 PB), ch2 3/3 PASS 780.8 / 788.0 / 776.0 s with M13.end 161.1 / 158.1 / 149.7 (gold; was 150.5), ch3 i1 FAIL 96 s at the battleship (not the switch) and i2 PASS 797.9, ch4 i1 FAIL 435 s at the gate battleship. The M13 PB (755) and sum of best (703) stand; no probe closed on par. The battleship breakdown is the open part (A35); the unattended runs' playbook (private, step 13a) now escalates a section that does not improve (a new speedrun data pass is step 2).

*Check-up 31 Oct 2026 ~04:00 (short form, HEAD fc379a3; 89 watched-path commits 5eb7bcb..fc379a3, mostly handoffs):* `docs\data\SPLITS.md` (03:24): **PBs 12,046 (+1,998; was 12,153 / +2,106), golds 11,314 (+1,266; was 11,366 / +1,319)**; **M13: PB 755 s (+69 vs par 686; ab8-b_i1, 754.6 s, n=1; was 861.7), sum of best 703 (+17)** - the 'parked after three slices' line below is superseded: M13-MIMIC (the maintainer's 'mimic the runners') reopened it with the runner study (`runners\M13.md`) - kill_ahead GOOD, the battery budget and standoff hold BAD as built, the dash gained nothing measurable, kills +28-46 s once it was dropped; set ab11 BAD (3 of 5 dead at the city's first generator, +73 vs par, PB SAME); next: the city-hold rule (858c27b `city_hold_side`, default 0, probe first). A finding of the study: our guided rounds burst at the first hull on their path (median 7 m, 5,299 hits), so a safe burst is chosen by the launch site (A35). Not at par; no run-judged 'closing on par' beyond the PB.

*Check-up 30 Oct 2026 ~23:30 (short form, HEAD 5eb7bcb; 14 watched-path commits bf4d1d1..5eb7bcb):* `docs\data\SPLITS.md`
(22:46): **PBs 12,153 (+2,106; was 12,169 / +2,121)** - only M01b moved (536 -> 521), because M01b.end now ends at GAME
SAVED like the runners' split (9e4ec5b, save:32120; gold - par +41 -> +25), not by faster flying; **golds 11,366 (+1,319;
was 11,391 / +1,344)**, M13's sum of best 765 -> 755 (+70, set td1). The runners' "don't fight what the script ends by
itself" (A21) got three switches, all default 0 and run-judged GOOD: `timer_destroy` (td1: M13.sinclair 27.4 vs 57.3 s),
`escort_by_place` (mm2: M13.osiris 108.8 vs 122-141 s), `td_window` (mm3: M13.sinclair 20.5-21.1 s) - M13.sinclair +
osiris 134-141 s vs par 137, **AT PAR**, not in a PB until the gate. M02.pod's gap is the start geometry, not the follow
(LOOK L2 closed unbuilt, 1e71507; ASH-START, A22). A story-leg launch (gates exempt) now needs its runner study (`docs\game\speedrun\runners\`,
9e58722; M13 the first, ea2364d).

*Check-up 30 Oct 2026 ~19:00 (short form, HEAD bf4d1d1; 13 watched-path commits 16df8bd..bf4d1d1):* `docs\data\SPLITS.md`
(17:38, after gates s5shadow / s7arb / s7arb2 / s7arb3 and the evening's jrs / kcs runs): **PBs 12,169 (+2,121; was
12,277 / +2,229)** - M01b 564 -> 536, M02 1108 -> 1099, M03 869 -> 860, M04 956 -> 939, M08 656 -> 655, M10 1095 ->
1078, **M13 890 -> 862 scene-free (LEGS.md 864 s, kcs on 51fd767, default flight; hull 0.11 at the barrier generators,
run-judged ba1d436)**; **golds 11,391 (+1,344; was 11,517 / +1,470)**, M13's sum of best still 765 (+79). Where the
rest goes by kind: `docs\design\speedrun.md` "Where the time goes" (fights 48 %, jumps 25 %, lanes 12 % of the recent medians' +2,518 s; fight
phases: kill speed ~35 %, placement / exits ~37 % of the top-12 fight gap). The jump-entry lever measured there was
wrong (JRS parked, bb9163a: the hole's occupant decides, not the rush; A23). The arbiter (`situation_arbiter` 1)
flew gate s7arb3 at parity (481 / 0): the same decisions, so no time gain from it by design. Harness rules that guard the numbers: a
story-unfit checkpoint load ends a run at once (c1e287c), a checkpoint save above 50 m/s or in cruise is unfit
(652c3b6 / eee33b7), a skipped obj checkpoint is soft (408c85e), a docking letterbox held > 120 s ends a run STALL
(638ca29). Next per the queue: LOOK (the look-ahead plan, private), KILL (needs a fit save), CP-M01b.

*Check-up 30 Oct 2026 ~07:25 (short form, HEAD aafe41d; 44 watched-path commits 4ca36df..aafe41d, most of them
handoffs):* `docs\data\SPLITS.md` (05:56) after gate q3s2 and the M07 fix check: **PBs 12,277 (+2,229; was 12,346 /
+2,299)** - M05 1112 -> 1084, M07 1669 -> 1647, M10 1114 -> 1095; **golds 11,517 (+1,470; was 11,566 / +1,518)**, M13's
sum of best 765 (+79). The M13 battleship (Q4, A17 / A18 / A31 / A35) is **parked after three slices, 75 bsdown legs,
no verdict** (217a972 ordnance from a burst-clear site: INCONCLUSIVE; 7609f06 `static_volley`: REVERT; `blind_rush`
with the fixed reserve: INCONCLUSIVE; all OFF). What it taught, against V4.4 / V11 here: every death is one turret
volley of 3.9-5.7k on a low shield, and **the batteries left on reaching 300 m decide** (>= 7: 15 / 15 lived) - our
16-27 s crawl through the cover drains them where the runners cross it in ~7 s (dossier M13, 770f4d2). So the next M13
attempt is the runners' shape as ONE switch set (cruise in, 0 m, batteries on each shield failure), after a variance
cut: fixed dt is parked for comm-gated segments (19c034c) and seeds gave no common random numbers (10e69bd). The
battleship is a static (`nomadcap`, 15 turrets, 697 a round: FREELANCER_RE, 29b6ae2), which the ship-only survival
model had missed.
*Check-up 30 Oct 2026 ~01:50 (short form, HEAD 4ca36df; 5 watched-path commits c151f2d..4ca36df):* `docs\data\SPLITS.md`
regenerated 30 Oct 01:38 (4ca36df) folds in two 29 Oct golds not counted before: M13.battleship 49 -> **48** (-8 vs par
56), M13.bsdown 73 -> **67** (+22 vs par 45); M13's sum of best 779 -> 773 (+87), **golds 11,566 (+1,518; was 11,572 /
+1,524)**; PBs unchanged (12,346, +2,299). None comes from the fixed-dt arm. M13.bsdown drops below +28 but the list of
the largest gold-vs-par segments below (M04.mactan +104 ...) is unchanged in order. The `fixeddt` probe's 3 + 3 M13 legs
at `fpscap 60` (156-178 s to M13.bsdown) are a 60 fps group, not comparable with the PB runs (`tools\test\research.md` T2).
Carried risk, new evidence: instance 1 dies far more on M13 from Save3989 (5 of 18 runs since 29 Oct 17:43, against 0
and 1 of 18 on the other two instances; the work queue Q3 note, for Q4) - an instance difference to rule out before reading M13
death rates. The other commits (the focus gate, test pads, crawler) touch no leg. The figures below stand otherwise.

*Check-up 29 Oct 2026 ~22:30 (short form, HEAD 04b4c05; 18 M13 commits since ff9fdee, SPLITS.md unchanged):* one
reading of the runners changes: **their 0 m torpedo approach at the Nomad battleship is not evidence it is safe for us** -
they play vanilla 1.1, where explosion damage falls off in thirds; HDE's 0x960C patch makes it full at any distance
(`docs\game\README.md`, f4874b4, from Server.dll). blind_rush (the 0 m rush) was tested and not kept (89221af: 0 deaths, the
kill ~2x slower); the four shape switches stay off (eb30dcb), battery_reserve works (31d1e14); the maintainer decided
(04b4c05): full DPS always, splash avoided by where we fire from, never by holding fire - decided, not built. The figures
below stand. The same round's `tools\test\research.md` bears on how every gap below is closed (T1-T6).

*Check-up 29 Oct 2026 ~17:30 (short form, HEAD ff9fdee; gates mpb23 941da84 and mpb24 bd0d12e, `docs\data\SPLITS.md`
generated 15:51):* the figures of the re-based bullet below are superseded by these; its reasoning holds. **PBs 12,346 s
(+2,299 over par 10,047; was 12,542 / +2,494), golds 11,572 (+1,524; was 11,808 / +1,761).** By PB: M07 +419, M02 +232,
**M13 +205** (PB 890, mpb23), M10 +200, M09 +195, M06 +192, M11 +191, **M05 +160** (PB 1112, mpb24; was +251), M04 +143,
M01b +107, M03 +106 (PB 869), M08 +74, M01a +70 (PB 479), M12 +6. The largest gold-vs-par segments are unchanged in
order: M04.mactan +104, M07.sinclair +96, M02.pod +91, M03.end +74, M01b.end +52, M07.cali +46, M02.cosmo +44, M06.end
+43, M11.nygate +42, M11.osiris / M09.tekagi +41 - the gates moved PBs by consistency, not by closing these segments.
Gate mpb24: 13 / 14 PASS (M11 passes 1219 s; M13 died in its opening fight at 112 s - the carried M13 death risk; M12
424 SLOWER, a noisy leg). Code since bd0d12e: the Windows 7 fallbacks only (inactive without FLVIBED_SIM_WIN7), so
mpb24 stands as HEAD's gate.

*Check-up 29 Oct 2026 ~07:15 (short form, HEAD 067bf32; 17 watched-path commits 7518008..067bf32):* the re-based
bullet below holds; three small updates. (1) `docs\data\SPLITS.md` regenerated 29 Oct 06:58 after the M01a verification leg
(PASS 511 s): **PBs unchanged (12,542, +2,494); golds 11,808 (+1,761; was 11,813 / +1,765)** - M01a.lane1 gold 30 -> 26
(par 17), M01a.lane2 27 -> 26 (par 26). (2) **M01a.control's gap (gold 104 vs par 94) was partly the harness, not the
autopilot:** `Goto-FLRoom` clicked the Equipment room the save starts in and waited out its 15 s room-change timeout in
every recent M01a run, inside that split (3c7dec9, a harness commit outside the watched paths, fixes it: 96-192 ms) - expect the next M01a runs to drop up to ~15 s
there; M01a PBs and golds before 3c7dec9 carry the wait. (3) The handoff records `prestage_next` firing twice in that
leg, the second toward a lethal-guard zone (+13 s on a 6.6 s plan; the maintainer's feature, untested further) - one more
reason to gate 4c67fee's switches before reading their M04 effect. A12: the escape stance now keys on M04's title id
22602 (420506f), behaviour on English installs unchanged.
*Check-up 29 Oct 2026 (whole set, HEAD 7518008; 90 watched-path commits 144e362..7518008 - the 28 Oct sweep, the gates
mpb0..mpb22, the time-on-target / roll / head-on / stand-off rounds, 0332ec1, 2097d8f, 4c67fee):* **"What it means"
re-based** on `docs\data\SPLITS.md` generated 29 Oct 03:41 and dossier M04's 29 Oct key notes (first bullet); the 25 Oct
bullet is superseded.
*Check-up 26 Oct 2026 (step 3 short form, HEAD e5c02cc; 7 watched-path commits 855745b..e5c02cc):* handoffs, the docs
sweeps and the kb's display / Reset pages only - no autopilot code, `SPLITS.md`, `LEGS.md`, checkpoints or dossier change;
the re-based "Where it stands" below holds.
- **Where it stands (re-based 29 Oct 2026, HEAD 7518008, on `docs\data\SPLITS.md` generated 29 Oct 03:41 and dossier M04's 29
  Oct key notes):** par **10,047 s**; **our PBs 12,542 s (+2,494; +2,820 on 24 Oct), our golds 11,813 (+1,765; was
  +2,094)**. By PB the legs to win back are M07 +419, M02 +252, M05 +251, **M13 +221 (was +507; 4 full passes now, PB
  906 from 28 Oct)**, M10 +210, M09 +195, M06 +192, M11 +191, M04 +153, M03 +123, M01b +110, M01a +100 (PB 508, gate
  mpb21), M08 +74; M12 at par (+6, gold sum -10). **Largest gold-vs-par segments and the idea behind each (A34):**
  M04.mactan +104 (below), M07.sinclair +96 (Tau-31, dialogue-gated), M02.pod +91 (Ashcroft: A22, not built), M03.end
  +74 (A7), M10.expdone +55 (A18), M01b.end +52 (platforms only), M07.cali +46, M02.cosmo +46 (A21), M06.end +43,
  M11.nygate +42, M11.osiris +41, M09.tekagi +41 (A16), M07.end +39, M05.spraguefight +37, M09.patroldown +36. **M13
  left the top of the list:** M13.end +33 (was +114), M13.sphere +30 (+48), M13.bsdown +28 (+43); the huge-static rules
  of 28-29 Oct (`fire_covering`, `static_hold_guns`, ca3e715; `big_coast`, 4c67fee: cruise in, engine kill in cruise
  1,500 m beyond gun reach, coast in firing every launcher, stop at weapons range) are the runners' "cruise in, brake
  short, fire everything" (A16) reached by a coast instead of a 0 m hold, and the first use of engine kill from cruise
  (A36) - the city fixture passed 4/4 in 126-136 s (par M13.end 129), the full M13 leg not yet run with it (handoff NEXT
  5). **M04, read with the dossier:** the maintainer's 29 Oct rule - up to the jump after Benford no kill buys time - is the
  runners' reading too (ref.py M04: 0 / 2 Unity kills, hull lost 0-0.04) and is built (`survival_calm`,
  `survival_until_jump`, `prestage_next`: fly toward the next objective while the script talks; 4c67fee, not gated);
  M04.benford gold 8 (par 12) after `bay_arrive` (2097d8f). The mactan gap (+104) stands: the hunters / Mactan pair is
  the leg's lever, now fought by the normal rules after the first jump (A6 `pre_aggro` still 0 by default, A21, A24's
  locked dock). Combat is still the bulk, but the time-on-target round (`finish_target`, `headon_reverse`, `standoff`,
  `missile_lead`, `roll_guns`; gate mpb21: 10 of 12 legs faster, PBs M01a / M02 / M06 / M08; fight matrix 30/32) moved
  the gap on nearly every leg. Not gated yet: 4c67fee's switches (handoff NEXT 1).
- **Where it stood (re-based 25 Oct 2026, HEAD 855745b; superseded by the 29 Oct bullet above; on `docs\data\SPLITS.md` generated 24 Oct 23:55 and dossier M04
  through set s13b; no autopilot code has changed since 34ba88f, 24 Oct 23:20):** par **10,047 s**; **our PBs 12,867 s
  (+2,820), our golds 12,141 (+2,094)**. By PB the legs to win back are M13 +507 (one full pass only), M07 +419, M02 +258,
  M05 +251, M10 +210, M09 +195, M06 +193, M11 +191, M04 +158, M03 +123, M01b +110, M01a +106, M08 +94; M12 is at par (+6,
  gold sum -10). **Largest gold-vs-par segments and the idea behind each (A34):** M13.end +114 (city generators: A16, A31),
  M04.mactan +104 (below), M07.sinclair +96 (Tau-31, dialogue-gated: dossier M07), M02.pod +93 (Ashcroft: A22 after the
  A36 probe), **M03.end +74** (Willard pirates, one kept alive until the bombers: A7 - not in the 24 Oct list), M10.expdone
  +60 (A18), M07.fleetdone +58 (A18), M01b.end +52 (platforms only), M13.sphere +48 (A16, A31), M07.cali +47, M02.cosmo
  +46 (A21), M13.bsdown +43 (A18, A35), M06.end +43 (Leeds hole -> Leeds), M06.hole +42 (A18), M09.tekagi +42 (A16),
  M11.nygate +42, M11.osiris +41. **M04, read with the dossier:** M04.hunters is 47 s *under* par and M04.mactan 104
  over - the runners fly at Mactan from the Magellan gate and meet the hunters ~2 km from it, so their trip is inside
  their hunters segment; the pair together is **+57 s** (ours 26 + 126 vs 73 + 22), the real gap. `pre_aggro` (A6,
  built, off by default) already fights the hunters ~18 s before the banner; what remains is the trip the runners make
  first, blocked by Juni's tethers (`bounty_hunter_nag_*`: Cnd_TetherBroke juni 3000 m, not parsed yet) and by Mactan's
  dock, locked until Juni is within 3 km (set s13b's FAIL: 13 "no way (locked)" retries resting at the base until the
  mission's nag failed it - wait for a locked dock *with* the ship whose arrival unlocks it; A21, A24). The swallowed
  "Rheinland Assault Wing" step is fixed (34ba88f, the escort kept: M04.hole gold 43 = +6, was +31; M04.wing -11). The
  maintainer's order for the next autopilot session (handoff, 25 Oct 00:00): first a comprehensive analysis of how the
  runners ran M04, segment by segment with routes (routecmp.py (development history) needs an M04 reference trace), then fixes by
  priority; then set s12e (blast_flank A/B), the leg gate and `pre_aggro 2500` / `dock_regain 1` into the speedrun preset;
  then the legs by gap. Switches removed since this note's 24 Oct lines (244a4b7: `leave_on_kill`, `charge_cm`,
  `jumpin_burn`, `towards_nag`, `closed_lane_ahead`, `leash_follow`, `static_hold_hullgap` and nine others, all off and
  judged losers; verdicts in AUTOPILOT.md "Removed 24 Oct 2026"). New tools from the UI build that bear on this note:
  the leg boundaries fire live in game (split detector, LiveSplit, HUD timer; A10, U22).
- **Where it stood (check-up 24 Oct 2026, HEAD 1defa3f; `docs\data\SPLITS.md` generated 15:44; superseded by the bullet above):** the research's leg
  boundaries became the project's story checkpoints and splits (`docs\data\checkpoints.tsv`, `tools\research\splits.py`, LiveSplit
  files; par = per leg the fastest recording, scene-free = **10,047 s**, the 10,051 below minus rounding). **Our PBs sum to
  12,933 s (+2,886 over par), our golds to 12,204 (+2,157)** - was 14,659 (+4,600) at the video round. M12 is at par
  (PB 354 vs 348, gold sum 339 < par); M01b and M07 are split now. **Largest gold-vs-par segment gaps, with the idea that
  addresses each (A34):** M04.mactan +119 (bounty hunters fought for 140 s vs 22: A6 / A21), M13.end +114 (city: A16, A31),
  M07.sinclair +96 (dialogue-gated Tau-31 objectives; closed_lane_ahead was a dead end), M02.pod +93 (Ashcroft: A22),
  M10.expdone +67 (experimental ship from inside: A18), M07.fleetdone +58 (A18), M01b.end +52 (platforms only), M13.sphere
  +48 (A16, A31), M07.cali +47, M02.cosmo +46 (scan at once: A21), M13.bsdown +43 (Nomad battleship at 0 m: A18, A35),
  M06.hole +42 (gunboat at 0-60 m: A18), M09.tekagi +42 (generators: A16), M09.patroldown +36. Combat is still the
  bulk; objective logic (A21) has landed for distance / destroy goals and the M12 / M09 nags; the dock items moved from
  the Osiris stall to moving-ship docks (A24).
  *[648d6bd (24 Oct 2026, session 12): the runners' pre-aggro of the M04 bounty hunters is built as `pre_aggro` (off,
  in test on M04; A6); M10 PB 1125 after the Holstein script-lock retry (A24); `dock_regain` rescues M04 Benford stalls
  by handing a grant not followed to the game's own dock (A24); the M09 one-shot death was our own torpedo on the
  generator's rock -> `blast_flank` (A17). M04.mactan gold 136 (+115) is still the largest gap.]*
  *[25 Oct 2026 (abf84ac, the UI-build check-up; the re-base is pending): `docs\data\SPLITS.md` regenerated 24 Oct 23:55 -
  PBs 12,867 (+2,820), golds 12,141 (+2,094); M04 PB 974 (s13b 771c2c5: 5/6 PASS, mactan 133 s, the FAIL a script-locked
  Mactan dock waiting for Juni), M09 724, M10 1124; the user saw "numerous more problems" in s13a / s13b and asked for a
  comprehensive analysis of the runners' M04 before more M04 work (handoff 9f45cd8). New from the UI build: the leg
  boundaries this research defined now fire **live in game** - the split detector (`livesplit.cpp` over
  `checkpoints_gen.h`, generated from `docs\data\checkpoints.tsv`, mirroring `tools\research\splits.py`), the LiveSplit client (TCP
  16834), the HUD timer and the SPEEDRUN mode written on every save (13c41f0, 7383675; A10, U21, U22). Its clock is game
  time with loads excluded - the board's real time (A10) is still not it.]*
- **The benchmark, now with splits:** WR any% 4:02:48 = 14,568 s (TM4S13; reproduced from the video to 0.07 s),
  2nd 14,707 s (OldOak), 3rd 14,771 s (SydMontague). **The three runs' best legs sum to 14,002 s (3:53:22).** Leg
  boundaries are reproducible from frames (accept = the offer popup closes; land = the docking animation's last frame;
  the runners' own LiveSplit splits match them within +-2.4 s) - the same definitions apply to our leg logs (A10).
- **The gap is ~4,600 s of mission time, and it is mostly combat.** With the room scenes the runners must watch
  removed (we skip them with Esc), the runners' best mission legs sum to **10,051 s against our 14,659 s**: combat
  ~2,300 s (A16-A20), objective logic ~600-700 s (A21, A22), dock / entry handling ~350-400 s (A3, A23, A24), M07 + M01b
  unsplit ~760 s. We are equal or faster on lanes, formation phases, the long M02 cruise, the Nomad gate and base stops.
  *[Overtaken 24 Oct 2026: +2,886 s by PBs, +2,157 by golds (first bullet); M07 / M01b split; the M12 Toledo item
  fixed (A21).]*
- **One combat rule carries most of it: hold and salvo** (A16). At every static or capital target all three runners
  cruise in, brake ~100 m short, hold still at 0-100 m (inside the turrets' dead zone, or inside the model), fire
  everything, and cruise out on the banner. Never orbits, passes or stand-offs. Our static_pass / orbit, the torpedo
  "never inside radius + 150 m" ban and target hopping at static objectives are the opposite (A17, A19); capital
  ships by class, the experimental ship from inside its model (A18); leave on the banner (A20).
  *[24 Oct 2026: hold-and-salvo is built and the static_pass / orbit and torpedo ban are replaced (A16, A17); the M12
  generators are at par, the M09 / M13 ones not (+42 / +48 gold). Two limits found in our build: the hold is refused at
  an armed target since afa1754 (the M13 Nomad battleship killed a hold 42 m off its hull - the runners sit at 0 m:
  A35), and "leave on the kill" (`leave_on_kill`) gained < 1 s per generator at M12 (A20).]*
- **Objectives are triggers, not orders** (A21): M12 straight to Toledo (8 km trigger), M04 straight to Mactan, Cosmo
  scanned at once, Ashcroft chased at cruise with engine kill to fire (A22).
  *[24 Oct 2026: M12 Toledo and the M09 Tekagi nag solved (A21: script goals, stale_destroy_wait on by default); the
  limits are nags (`Act_NagDistTowards`) that fail a run leaving a step's own way (M09 towards_nag, M07 closed_lane_ahead).
  M02 Cosmo / Ashcroft untouched. Engine kill from cruise is not measured in our build (A36).]*
- **The money layer is settled by evidence** (A1, A2, A5): no jobs in any run; early gates by micro-trades on the
  story path or depot pods, FT3 by the Balboa wreck / M03 pods, later by one trade per hop, the late game by the M10 wreck
  guns. **Any dealer transaction or cargo pickup fires the level-up** (no reload needed), so the gate never costs a dock.
- **Smaller items:** companions shed by holding cruise or by engine kill at cruise 3-4.5 km out (A3, revised); no
  waits at hole entrances (A23); the M10 Osiris dock stall and Holstein refusals (A24); cruise to stopping distance
  (A25); afterburner through cruise-disruptor waves (A26); the M11 Phoenix kill (A27); shop in the accept visit (A28).
  The instant gate jump by formation is rare (1 of 47 gate entries) and our gate shortcut already covers it.
  *[24 Oct 2026: planet rings now requested at p2 at full speed (`ring_request`, speedrun preset: Toledo -6 s), the M12
  Omicron Minor hole entered at speed; the Osiris stall is not in the M10 PB (end segment 30 s vs par 19), the open dock
  item is the moving-ship stall (M04 Benford, M06 Hood: A24). Disruptor waves: afterburner fallbacks built, the
  charge_cm / jumpin_burn variants no gain (A26). The money layer (A1, A2, A5, A28) has had no work since 22 Oct: the FT
  legs have no autopilot leg yet.]*
- **Legitimacy line:** only save/load use (allowed by the board) and the vanilla autosave cutscene skip are outside the project's rules;
  everything else is game-native. The runners lose ~1,900-2,170 s per run to room scenes vanilla cannot skip; HDE's Esc
  does (FREELANCER_RE: Benford docked in 2.5 s instead of ~200 s), so a board-comparable golden run on HDE starts
  ~30 min ahead on that alone - **a board comparison must say so** (A10).

The findings (recordings frame by frame, the agent report): `docs\game\speedrun\findings.md`.
