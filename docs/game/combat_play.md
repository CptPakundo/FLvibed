# How fights are played: the autopilot's rules and the maintainer's play

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *The autopilot's fight rules*: Rules the autopilot follows · Line of sight first · Destroyable hostile solars · Missiles · The burst · Our missiles hit · Duel tactics · Big ships' bow arc · Fixed guns · The target model · No progress = invulnerable for now · The autopilot's frugal rule · Exercised in fights
- *How the maintainer fights*: The maintainer's play · Dense re-measure · Ordnance across the 2020 playlist [footage, OCR]
The game's own combat facts (targets, weapons, munitions, consumables, hull damage): `combat.md`; the autopilot's design:
`docs\design\autopilot.md`.

## The autopilot's fight rules

### Rules the autopilot follows
*19 Oct 2026.*
- **Line of sight first:** a hostile hidden behind a solar or field rock is not a target (`space::SightBlocker`,
  PhySys::FindRayCollisions, real hulls); hidden by a station it is not even flown towards (the Rogue Base launches
  its fighters from inside its bays - M01b) `[game]`. Hidden hostiles within 3 km keep a fight from ending.
- **Destroyable hostile solars** are targets when our guns' measured damage rate takes their hull in <= 90 s
  (platforms yes, armoured bases no) `[game]`.
- **Missiles** only when the target's shield is down at impact (pub::SpaceObj::GetShieldHealth now, minus its measured
  drain over the flight): a missile meeting a shield is spent on it `[game]` (user saw a Javelin swallowed, 19 Oct).
  A shield fails at its generator's `offline_threshold` (15 %), not at 0 - predictions to 0 came true 1.0-1.5 s early
  every time; to the threshold the error is ~0.3 s - and stays down for exactly its `offline_rebuild_time` (12.00 s
  measured in every case, all 123 vanilla generators), coming back at the threshold `[game]` 21 Oct 2026.
- **The burst** (user, 21 Oct 2026): a failed shield is a reason to launch on its own; inside the 12 s window the
  launcher refires at its own rate (Javelin 2 s), launches start just before the predicted failure (a pair 0.4 s
  ahead landed 0.4 s after it), each missile only if it lands with 0.5 s of window to spare, and the overkill rule
  (guns over the flight + missiles already homing) ends it. Event `missile-launch why=burst window-left=`.
- **Our missiles hit** (measured 21 Oct 2026): the tracker counted a missile that killed its target as a miss (the hull
  read 0 in the kill frame) - "1 of 6" was that bug; recounted, the planner's launches hit ~84 % in the old logs and
  30 of 30 in the day's fight matrix. NPCs barely dodge. Old misses were the slow tail chase: < 150 m/s closing under
  200 m hit 76 %, fast closing ~93-97 %, flights under 0.6 s 100 %. The run-in now learns per target type (the flight
  limit tightens after a miss, relaxes with hits; event `missile-gate`) and holds a launch while the afterburner run
  still shortens the flight fast. Each outcome logs the launch geometry (target speed, turn rate, strafe, aspect,
  crossing, escape ratio). Javelin: pure pursuit, max_angular_velocity 2.90 rad/s, refire 2 s.

### Duel tactics
*Ship-adaptive, 21 Oct 2026.*
Every ship's agility is readable (`space::ShipMotionOf`: Archetype::Ship steering torque / angular drag = the turn rate
it holds, strafe force / mass; debug `motion [id]`): our starter ship 1.67 rad/s, police light fighters 1.6, heavy
Rheinland 1.34, pirates 1.2, transports 0.28-0.5. Three ways to fly a duel against a fighter: close turn (the lead
pursuit at 40-110 m), wide turn (~180 m), slash (afterburner passes out to 700 m). A/B on the starter ship's fight
matrix, each forced (turn ratios 1.0-1.4), exchange = enemy hull taken / our points lost: **close 3.35, wide 2.52,
slash 1.38** (slash 2-4x slower, a single pirate not killed in 150 s). The NPC pilots punish passes. The autopilot
chooses by the turn-rate ratio (close first wherever we turn about as well), measures each option's exchange in the
fight and switches when another should be 25 % better, remembering per pair of ship types (event `duel-choice`,
`duel-switch`, `duel-option`; settings `adaptive`, `duel` to force one). Untested: a ship that clearly out-turns us.
Duel geometry per fight (`they-on` / `we-on`: noses within 15 deg inside 900 m): they-on 0.09-0.52, we-on 0.26-0.66.
- **Big ships' bow arc** (user, 21 Oct 2026, M04: a cruiser's main guns fire straight ahead): inside 35 deg of a
  gunboat / cruiser / capital ship's nose within 3 km the pursuit gives way to a run on the afterburner to a flank
  point beside it (>= 900 m off, perpendicular to its axis) until 50 deg off the axis, then the attack from the flank.
  The chase limit (8 s out of gun range -> given up for 30 s) must not count that run: it gave a Kusari gunboat up 8 s
  in and the ship idled ~30 s (fights +22-35 s); fixed 21 Oct 2026 (gunboat 25-40 s) `[game]`.
- **Fixed guns** (station or platform firing, no ship to fight): stay 500-900 m off, random strafe reversals every
  0.4-0.8 s, drift sideways, within 1.5 km of the fight; a straight retreat (still jinking) only below 30 % hull.
  Why (mathed, `[data]` guns.tsv): NPC gunners lead a constant-velocity target, so straight flight is hit at any
  speed; shots fly ~700 m/s (median of 512 guns), a 50 m/s strafe reversal puts the ship ~19 m off at 300 m (the
  Starflier is ~10 m in radius) and ~60 m off at 700 m; under ~250 m the shot lands before a reversal acts.

### The target model
*Built 19 Oct 2026, M01b PASS: the platforms first.*
1. **Mission-pointed hostiles first:** what the mission marks (pub::Player::MarkObj) or names as the objective's
   target objects (SetObjectives 'R'), host API v10 - the player's own information. Solars among them count when
   destroyable by guns within 10 minutes (finite hit points); battle reach applies.
2. Hostile ships by threat (attackers, fighters, damaged), as before.
3. Destroyable hostile solars opportunistically (<= 90 s of guns).
- **No progress = invulnerable for now:** 6 s on target without the hull moving (and no shield taking the hits) drops
  it for 20 s - mission scripts toggle invulnerability (`Act_Invulnerable`; M01b's platforms and base,
  generated\msn_objects.tsv).
- Not by guns at all: objects the script destroys itself (`Act_Destroy` / `LightFuse`: M01b's Rogue Base) or with
  indestructible hit points - the generated mission table shows which.
- Still open: other means (torpedoes, cruise disruptors, sub-targets / parts) for capital-class mission targets.
- Fight entry by cruise only when the target is > 3 km beyond gun range (it cruised at 20 m beyond once).

### The autopilot's frugal rule
*The maintainer's decision of 19 Oct 2026.*
Battery "near depletion" = the fitted shield's own `offline_threshold` (st_equip.ini; 0.15 for most shields; read by
`space::ShieldOfflineThreshold`), or the shield failed, AND the damage model predicts >= 8 % of the hull getting
through within 2.5 s. (The footage showed presses up to 25 % and after a recent failure; the user chose the game's
value.) Until 19 Oct 2026 ~10:30 `ai::Self::shieldArch` was the ship's aggregate CEShield (select_equip.ini's built-in
shield), so the lookup missed and the 0.15 fallback applied; it now reads the fitted CEShieldGenerator.
**Timing (20 Oct 2026 ~23:40, b48780e):** "about to fail" is judged over the **reaction window** (0.75 s: the damage
rate, the largest recent hit, enemy rounds and munitions due), not the 2.5 s horizon - the press comes at the last
useful moment. M04 x3: batteries 4 / 11 / 8 (the user's 2020 run: 8), hull lost 0 (`docs\game\missions\M04.md`).
Repairs run in **every** autopilot mode since 20 Oct 2026 (travel, hold, docking too; not only fights).

### Exercised in fights
*19 Oct 2026, SaveC705: 3 batteries + 3 nanobots, `ap start combat`, spawned hostiles.*
- 3 Liberty police fighters: won in 41 s, shield never below 37 %: no consumable (frugal, correct).
- 4 heavy Rheinland fighters (gd_im_ge_fighter5_d12, gun potential 17485 hp/s): a lost fight both runs. Batteries at
  shield failure only (correct). Run 1: 3 nanobots at hull 0.71 for +317 each (the 2.5 s "death risk" overrode the
  no-waste rule every moment: hit-rate floor 0.05 predicted 874 hp/s), dead 30 s later with none left. Fix: the waste
  override only for death within the reaction time (0.75 s, `worst-soon` / `death-soon` in the repair event), hit-rate
  floor 0.01 (learned 0.011). Run 2: nanobots at hull 0.61-0.62 for +420 / +424 / +319 (full value); still lost.
- Deterministic incoming damage (19 Oct 2026, ~11:30): the repair model adds the gun rounds already in flight that will
  hit (space::IncomingRounds, predicted / measured 1.03), simulated in arrival order through the shield (fails at its
  offline_threshold) into the hull; repair events carry `rounds` / `rounds-hull`. Run 3 vs the 4 heavy fighters:
  nanobots at hull 0.71 with `death-soon` from 3 rounds in flight worth 563 hull (real, not a rate guess); still lost.
- Hopeless odds (user, 19 Oct 2026: missions are do-or-die; free roam retreats when winning is useless). `[game]`
  SaveC705 ship vs 4 heavy Rheinland fighters (threat 16-21x strength), survival from the fight's start: fight, then
  run at hull 0.52: 50 s (x2); run at shield failure, straight 13 s / jinking 56 s; run to a base 2.5 km away 17 s
  (the travel flies straight, no consumables); fight on, no run: 14 s; **run at first contact (before their guns
  reach; jinks while hit, cruise after 1.5 s quiet): 72 s / 48 s, the shield holds ~16 s instead of ~4 s - kept**.
  None escapes: equal-speed attackers keep the cruise engine from charging. A base right beside the ship would be
  the only real refuge (docking) - not built (needs dock refusal by reputation handled).
- **Danger by firepower (user, 19 Oct 2026: "consider the enemy's damage capabilities, in the context of what they're
  targeting"): `FightOdds`** - the race: their time to destroy us (our hull + shield + half the consumables over
  their gun potential x a 2 % prior, measured from our losses after 8 s) against ours (their hull + shield over our
  damage rate, 35 % of our potential for the first 20 s of firing, then measured). Free roam: odds < 0.25 = hopeless
  (the loadout prior decides at once; a measured verdict must hold 3 s unless < 0.05); the fighter-unit head count
  only where no loadouts are read. `[game]` SaveC705 starter ship (guns 163 hull/s): 3 level-5 pirates odds 0.54
  prior / 0.76-1.07 measured, won 3 of 3 with no retreat (equal aim assumed at first: 0.03, ran and died - NPCs land
  1-15 % of their potential); 1 level-12 heavy fighter 0.20 (4371/s potential): retreat at contact, survived 120 s
  once, caught at 99 s once; 4 heavies 0.01: retreat at contact, 18-96 s. The decision is right; escaping faster
  attackers stays open.
- **Calibrated on a matrix (user, 19 Oct 2026: "make sure the retreat does not ruin winnable fights - many
  variables")** `[game]`: 2 ships (SaveC705 starter, guns 163/s; SaveC706 bh_elite, 1633/s) x 15 kinds (pirate
  fighters d1-d6 x1-x5 at 300-1500 m, pirate elites d7/d9, pirate freighters, Liberty Navy elites, bounty hunters
  d5/d8, a Kusari gunboat, 1/2/4 level-12 heavy fighters), each flown with `caution 0` (never leaves = can it win?)
  and the normal setting. Truth: every kind winnable for both ships except 4 heavies vs the starter ship. First
  calibration (prior decides at 0.25, measured at 8 s): 3 winnable fights left and lost (prior 0.18-0.25), later 2
  more (a burst measured 0.03 at 8 s; the head-count outmatched rule at hull 0.58). Wins measured as low as 0.08.
  **Now: the loadout prior decides alone below 0.02 (0.4 x retreat_odds), the measured race (after 15 s) below
  retreat_odds 0.05 held 5 s, the outmatched rule (hull < 60 %) uses the same race line; the head count only without
  loadouts.** Final runs: every winnable fight won with no retreat (incl. the strong ship vs 4 heavies twice, the
  starter vs 2 heavies); the starter vs 4 heavies left at contact (and died, as it does fighting).
  Harness caveat found on the way: after ~2 h of spawns in one session every spawn failed (-4, the spawner's flag
  probe capped at 4095 - fixed, docs\game\spawning.md "Spawning ships").

## How the maintainer fights (the 2020 playlist)

### The maintainer's play `[footage]`
*Read 19 Oct 2026.*
*2020 playthrough, all missions.*
Method: HUD counters read per second (tools\vidspeed.js --box, templates research\videos\catalogue\countglyphs.json),
a press = a stable counter drop; shield / hull read as lit cells of the 16-cell status bar at 2 samples/s around each
press (scratchpad barcells.ps1, validated by eye). 29 drops, 11 misreads (counter blank while the bar did not move),
**18 real presses: 16 battery, 2 nanobot** (M02, M02.5, M03, M04, M04.5, M06-07, M07.5, M10, M11).
- Batteries (16): shield before the press (of 16 cells): **0 in 8** (failed), **1-4 in 7** (6-25 %), **10 in 1**.
  The shield was falling fast in the seconds before (e.g. 16 -> 0, 12 -> 0, 9 -> 3 within 6 s); the hull was full
  (16/16) in 14 and 14-15/16 in 2: batteries kept the hull untouched. 3-8 units per press (full refills).
- Nanobots (2): hull 14/16 with the shield failed (M06-07, 2 units) and hull 9/16 with the shield failed (M04.5,
  2 units -> 16/16). Rare: the shield did the work.
- Outlier: M07.5 2685 s - a battery at 10/16 shield (falling 14 -> 10 in 6 s, hull full): a pre-emptive press under
  heavy fire.
- Spec match (battery when depleted / near depletion and damage imminent; nanobot when hull damage is about to grow
  or the hull is badly damaged): 15 of 16 battery presses and both nanobot presses fit; "near depletion" in practice
  reached up to 25 % (4/16 cells).
- **Dense re-measure (user: 1-2 fps too sparse; counters 5 fps, bars 10 fps; 19 Oct 2026):** batteries: shield just
  before the press 0/16 in 9, 1-4/16 in 6, 9/16 in 1; falling 1-5 cells/s (6-31 %/s) before it; hull 14-16/16 in all.
  The 9/16 outlier (M07.5 2684 s): the shield had failed within the 8 s before, was rebuilding and falling again - a
  press against a second failure. Nanobots: both with the shield at 0, hull 12/16 and 9/16. Matches the game's own
  `offline_threshold` (0.15) region and the spec; the battery's "near depletion" in practice = <= 25 % or "failed
  recently and falling again".

### Ordnance across the 2020 playlist `[footage, OCR]`
*Read 20 Oct 2026.*
Every weapon-panel row of all 19 videos read at 2 fps (vidmissiles.py (development history) on flocr.py (development history); per video
`research\videos\catalogue\tracks\<id>.weapons.tsv` / `.ordnance.csv` / `.launches.tsv` / `.ammo_gains.tsv`). A launch =
a count drop of 1-3 holding 2 samples (5-sample median; about +-1 s); a gain = a rise (tractored loot, purchases).
Counts are per munition type (two launchers of one missile share the count). The weapon panel grows upward with the
list (a 9-10 slot list reaches y ~1033 at 1080p): a box ending at y 1010 hid the last rows - and with them every
torpedo - until it was enlarged.

| Missions | Launched | Gained |
|---|---|---|
| M01-M03.5 | Javelin 15 / 17 / 20 / 4 / 17 / 6 per mission; Windstalker 6 (M03.5) | Javelins +4..16 (loot) |
| M04 | Windstalker 6 | Countermeasures +100 (bought), Drone Mine +1 |
| M04.5-M10 | Wasp cruise disruptors 1-3, Drone Mines 1-9, countermeasures 1-7 per video | Drone Mines +4..42, CDs +1..20 (loot) |
| M11 | Starkiller torpedoes 7, Adv. countermeasures 12 | - |
| M12 | Starkiller torpedoes 17 | - |
| M13 | Starkiller torpedoes 42 (one every ~2 s on the big ships) | Starkillers +17 |

Reading: missiles while the loadout has a launcher (to M04); the middle of the game runs on guns with mines /
disruptors / CMs as utilities, mostly collected rather than bought; torpedoes against the Nomads' capital ships at the
end. Loot pickup of ammunition is a regular behaviour (the loot reflex the autopilot has, `consumables` section).

**Hull damage in the user's play** (directive "hull is sacred", user 20 Oct 2026; `research\tools\hull_footage.py`:
the HUD bar scan masked to seconds with the weapon panel on screen - the bar reader alone also "read" a bar scene and a
cutscene as hull damage, checked by eye; docking / jump animations still read hull 0 with full shields and are
discarded): **the hull stayed at >= 95 % for 86-100 % of the time in space in every mission; 9 of 19 videos show no
hull damage at all** (M01, M03.5, M04, M05, M05.5, M06-07, M07.5, M08.5, M09). Where it dropped, it stayed shallow:
lowest hull M01.5 0.54, M02 0.54, M04.5 0.52, M11 0.55, M12 0.60 (89 % of the time full), M13 0.40 (the end battle);
M08 sat at ~0.90 for a while (74 % of the time at >= 0.95, unrepaired). The directive tracks the 2020 play closely.
Our autopilot in the same mission (M04, 20 Oct 2026): 3-8 repairs per run before the stance changes - the gap to close.

**Restock at stops vs loot** (`research\tools\ammo_purchases.py`, 20 Oct 2026): a count that rose across a gap of >= 30
s in the weapon panel (docked, a scene) = bought / rewarded at a stop; a rise while the panel stays up = loot. 153 rises:
6 at stops, 147 in flight. At stops the user **filled to full** what they actively used - Javelins 44 -> 50 and
44 -> 49 (M01.5, M02), countermeasures 0 -> 50 (M04) and 0 -> 10 (M08), Starkiller torpedoes 33 -> 50 (M13): 5 of 6
reached the highest count seen (50 = the munitions' carry limit). Mines (92 loot rises, 1 small stop rise 35 -> 36)
and cruise disruptors (33 loot, 0 stop) came from tractored loot, not purchases. Caveats: few stop events (the panel
shows only in space); a gap can be a scene and its rise a mission reward. Restock policy taken from it (harness
`Invoke-FLBaseRestock`): fill the ammo of the mounted launchers to what fits; open question to the user - were mines /
disruptors left to loot on purpose?
