# Ships, equipment and the economy

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Ships and equipment: the meta from the game's own data*: Sources · What decides a fight · Availability follows the player, not a fixed side · What to buy, stage by stage · Open
- *Economy at a base: repairs, purchases, the ship's value*: Repairs · The repair price is not the ship value it restores · Damage does not always show in assets while in space · A destroyed item is gone for good · The window closes into a busy NavBar · The window's controls and behaviour · Purchases · Buying a ship · Net worth · Assets are valued by the goods.ini price, not by what...

## Ships and equipment: the meta from the game's own data

What a player should fly and fit at each stage of the story to win fights fast, derived from the installed game data
(HD Edition 0.7.1) - knowledge for the autopilot's purchase decisions (user, 18 Oct 2026: "know the meta-game of efficient
success"). The numbers come from `tools\research\flmeta.js` (reads the data, no game run); the full tables are generated into
`docs\data\SHIP_EQUIPMENT_TABLES.md` (`node tools\research\flmeta.js --md docs\data\SHIP_EQUIPMENT_TABLES.md --json
research\evidence\meta\meta.json`). The JSON has every ship, gun, shield, thruster, NPC and the computed loadouts for code to use.

### Sources (DATA\...)

| What | File / section | Fields used |
|---|---|---|
| Ships | `SHIPS\shiparch.ini` [Ship] | hit_pts, mass, hold_size, nanobot_limit, shield_battery_limit, hp_type (gun / shield classes per hardpoint), steering_torque / angular_drag (turn rate), linear_drag, ship_class |
| Ship prices, default loadout | `EQUIPMENT\goods.ini` [Good] category shiphull / ship | price; the package's `addon` = engine, power plant, shield, ... |
| Guns | `EQUIPMENT\weapon_equip.ini` [Gun] + its [Munition] | hp_gun_type (class), refire_delay, power_usage, muzzle_velocity; hull_damage, energy_damage, lifetime (range = speed x lifetime), weapon_type, motor / seeker (missiles) |
| Shields, power, engines, thrusters | `EQUIPMENT\st_equip.ini`, `misc_equip.ini`, `engine_equip.ini` | max_capacity, regeneration_rate, shield_type; capacity, charge_rate; max_force, linear_drag; thruster max_force, power_usage |
| Prices | `EQUIPMENT\*_good.ini` | price |
| Where sold, requirements | `EQUIPMENT\market_misc.ini`, `market_ships.ini` [BaseGood] | `MarketGood = good, level, reputation, ...` |
| Base owners | `MISSIONS\mbases.ini` [MBase] | local_faction (`fc_*` = outlaw groups) |
| Weapon vs shield | `EQUIPMENT\weaponmoddb.ini` | shield_mod per weapon type x shield type |
| Shield damage rule | `constants.ini` [ShieldEquipConsts] | HULL_DAMAGE_FACTOR = 0.5 |
| Enemies | `MISSIONS\npcships.ini` [NPCShipArch] + `SHIPS\loadouts*.ini` | level dN, ship_archetype, loadout |
| Job size | `RandomMissions\npcranktodiff.ini`, `diff2money.ini` | difficulty per NPC rank and group size; pay per difficulty |
| Names | `research\game\strings\resources.tsv` | ids_name / strid_name |

A blast's shield damage = (hull_damage x HULL_DAMAGE_FACTOR + energy_damage) x the shield's explosion_resistance x 1, 2/3 or 1/3
by the distance (under 1/3, 2/3, 1 of its radius, from the shield's sphere): Server.dll `explosion_hit_shield` 0x06CE9A90
`[disasm]` 20 Dec 2026. So the Drone Mine's 326 hull damage costs a standing shield 163, as the game's card says.

A shield takes `max_capacity` x (1 - offline_threshold) before it fails (`combat_play.md`: it fails at 15 %, not at 0). HD Edition
0.8's card says that number (FLSharp 0.9), vanilla's the whole max_capacity; FLvibed's CAPACITY is what the shield takes.

The rule for shields was checked against the modding community: a hit on a shield deals `energy_damage + hull_damage x
HULL_DAMAGE_FACTOR` and no hull damage while the shield is up ([The Starport wiki, weapon_equip.ini](https://the-starport.net/modules/mediawiki/index.php/MDB:weapon_equip.ini);
[Starport forum on HULL_DAMAGE_FACTOR](https://the-starport.net/freelancer/forum/viewtopic.php?topic_id=4611&start=0)); HD
Edition keeps the factor at 0.5 and every energy gun here has energy_damage 0, so **a gun hits shields for half its hull
damage** (x the weapon / shield type factor: lasers 0.8 vs Graviton shields, 1.2 vs Positron, ...). Stats pages online
are mostly vanilla 1.0 (the fan wiki refuses automated reads). **Vanilla vs HD Edition** (vanilla DATA decoded with
adoxa's TINI, `node tools\research\flmeta.js --data research\game\vanilla_text`): every player ship, gun, shield and price is the
same; HDE stopped selling the Starflier and changed 242 of 404 NPC loadouts' shields (docs\compatibility\README.md).

### What decides a fight (the findings)

1. **Every ship is power-limited.** The best guns a ship can mount draw 2-3x what its power plant recharges (Defender:
   5 guns want 374 energy/s, the plant gives 157). The capacitor carries a full-rate burst of about 10-20 s, then the
   output falls to *charge rate x damage per energy*. So for anything longer than one burst, **damage per energy beats
   raw damage per second**, and a ship's power plant (fixed per hull in vanilla / HDE) is as important as its gun slots.
   `tools\research\flmeta.js` chooses loadouts by the damage dealt over a 20 s fight: `min(dps x T, efficiency x (capacity +
   charge x T))`.
2. **Damage per energy is a property of the gun family**, the same for every mark: Vulture 6.0; Angelito, Reaper,
   Protector, Scrambler 5.0; Lavablade / Magma Hammer, Pyros / Kraken, Flamecurse / Firekiss, Scorpion 4.8; Sunblast,
   Skyrail, Dragoon 4.0; Justice 3.2; pulse guns 0.4-0.5 (shield breakers, not killers). The mark only sets the class
   (and with it the raw damage). Choosing the family is the efficiency decision.
3. **Hit chance is not in these numbers.** Plasma guns (Lavablade, Flamecurse) fly at 500 m/s with a 0.5 s refire;
   lasers at 750 m/s with 0.12 s. Against agile fighters the faster, more frequent shots land more often; the autopilot's
   own hit statistics should weight the families per target class.
4. **Every ship has the same top speed (80 m/s; engines 48000 N / 600 drag) and the same cruise (300 m/s).** Ships differ
   in hull, gun slots, power, shield class, hold and **turn rate**: Starflier 95 deg/s, Drake 95, Patriot 92,
   Barracuda / Hawk / Falcon 77, Defender 72, most heavy fighters 60, freighters 52 and the Humpback 23. A high turn rate
   keeps the nose on target (time on target was the autopilot's main loss in the studies).
5. **Reputation gates the best guns.** Vulture (Kagoshima Depot), Pyros / Kraken (Outcast bases), Scorpion (Xenos) and
   the other `fc_*` families are sold only at outlaw bases a lawful story player cannot dock at. The tables give both
   "lawful bases" and "any base" loadouts; the story path uses the lawful one.
6. **Enemy toughness by level** (npcships.ini medians, fighters): d1-d3 ~1300-1900 hull and 620 shield; d4-d7
   1800-1900 hull and 840-1540 shield; d8-d11 3300 hull and 1700-2360 shield; d12-d14 6200 / 3100-3200; d15+ 9900-10800
   / 4400-8300. NPC loadouts carry no power plant (their guns are not power-limited in the data; their fire is limited by
   their pilots' accuracy and bursts instead).
7. **Jobs tell their size**: each wave is one `npcranktodiff.ini` row (an NPC level) at the column (ship count) matching
   the job's difficulty, the count drawn by weight (single player: 3 ships most often, never 1; adoxa's RE in the
   Starport KnowledgeBase), so a 0.11 job (the top of the lawful New York boards) is about 3 level-2 or 2 level-4
   fighters per wave. With the pay
   table (`diff2money.ini`) this gives pay per expected enemy - part of choosing jobs.

**Model check against a real fight:** the stock Starflier (2x Justice Mk I: 272 dps, not power-limited) needs 620 /
(272 x 0.5) + 1600 / 272 = ~10.5 s per d3 fighter at perfect accuracy; after the cruise fix the autopilot measured ~13 s
per kill (18 Oct 2026, job board, level-1 Rogues) - the model holds, at ~80 % effective accuracy.

### Availability follows the player, not a fixed side
*User, 18 Oct 2026.*

The player can switch the autopilot off and on at any time; at every activation it takes the player as they are.
What the player can buy is decided by **their reputation at that moment**: a base sells only to a player its owner
faction lets dock, and each `MarketGood` asks a reputation with that faction. The JSON carries both per sale
(`sold[]: base, faction, level, rep`), so the runtime filter is: player level >= level, player's reputation with
`faction` >= rep (and high enough to dock). The "lawful bases" tables below are the story path's example of that filter
(a player in good standing with the houses, hostile to the `fc_*` groups); a player allied with, say, the Outcasts gets
the Pyros / Kraken line instead, with the same optimizer.

### What to buy, stage by stage (lawful story path)

Levels per story stage from the campaign saves (the scene-save catalogue, private): M01 0-1, M02 3, M03 5, M04 7, M05 9, M06 11,
M07 12, M08 14, M09 16, M10-M13 17, after the story 21+. Free time between missions asks for more net worth (Content.dll
story rule: +3500 after M01b, +5200, +7000, +10000, +16000, 0, +36000, +30000; docs\game\README.md).

| Stage (level) | Best value | Why (numbers from the tables) |
|---|---|---|
| M01 -> M02 (1-3) | **3x Lavablade Mk II on the Starflier** (860 each, Manhattan / Missouri / Norfolk / West Point / Fort Bush) | burst 272 -> 734 dps, sustained 272 -> 456 (+68 %); a d3 fighter in ~3.9 s instead of ~10.5 s (perfect hits); cheapest gain per credit |
| same, more money | **Defender** (li_elite, level 2, Battleship Missouri, hull 10400) with 5x Lavablade Mk III, Guardian H.F. shield | 5 slots (4/4/3/3/3), power 1500 / 157, hull 1600, elite shield class 4: sustained 754, 22 300 damage in 20 s (Starflier 13 900); turns 72 deg/s vs 95. The Patriot (Manhattan, level 1, 6600) is the cheap step: 4 slots, 605 sustained, keeps the 92 deg/s turn |
| M03-M04 (5-7) | Magma Hammer Mk I (class 4, level 6) in the Defender's class-4 slots; Adv. Guardian shield (level 6) | same efficiency (4.8), more damage per slot; shield 1225 -> 1678 |
| M05-M06 (9-11) | **Crusader** (br_elite, level 8, Bretonia battleships, 31 400) or **Cavalier** (br_fighter, level 6, 22 000, turns 69) | Crusader: 6 slots (5/5/5/5/4/4), 248 charge: sustained 1191 with Lavablade Mk III (lawful), 2600 hull |
| M06-M08 (11-14) | **Drake** (ku_fighter, level 10, Kusari planets, 44 500): turns 95 deg/s, 4 slots 6/6/5/5, charge 290; or **Dragon / Barracuda** (level 13, 63 200, 6 slots, charge 345; the Barracuda turns 77) | Drake keeps the Starflier's agility with 3x its power; Barracuda: sustained 1698 lawful, 3600 hull |
| M09-M13 (16-17) | Barracuda / Dragon with Sunblast A (Gas Miners, guild-owned) or Magma Hammer; Adv. Sentinel shield (level 16) | the Anubis (Order, level 16) is the strongest at 16 (6x class 6, charge 395, 4200 hull) |
| after the story (20+) | Falcon (level 24, 227 000, turns 77, charge 645), then Eagle / Sabre / Titan (level 30-32, 505 000-658 000) | Titan: charge 1190, 12 600 hull; class 10 shields 8280 |

Rules the autopilot can apply from this data:
- Fill every slot with the most damage-per-energy family the bases allow; take the highest mark that fits the slot.
  More guns of a lower class rarely help once the plant is the limit (the burst gets shorter, the sustained rate stays).
- Upgrade the ship when its *power charge* (not its slot count) is the limit: sustained damage scales with the charge.
- Prefer agile hulls (turn rate) at equal power; the autopilot's lead pursuit is limited by time on target.
- Shield class follows the ship; buy the highest the level allows (capacity grows ~37 % per class).
- Against a known shield type, pick a weapon type with a factor above 1 (weaponmoddb.ini).

### Open (not verified)

- ~~Whether buying equipment lowers net worth~~ **Settled (Server.dll GetAssetValue, verified):** equipment counts
  0.3 x price (x its health), the hull 0.8 x price, cargo and consumables full price. A purchase during free time
  delays the next mission by 70 % of its price in extra earnings: buy once the free time's target is met.
- Ship trade-in value (selling the old ship when buying a new one).
- Hit chance per gun family vs target class (needs the autopilot's in-game statistics).
- Missiles, torpedoes, mines, countermeasures: listed in the JSON (`guns` with `missile` / `ammo`), not ranked yet.
- Thrusters (afterburner force and its power use: the thrust capacity of the plant) - in the JSON, not ranked.
- Mods that sell power plants separately (the user's note): `powerSold` in the JSON lists them (none here); the
  optimizer reads the plant from the ship's package, so such mods need a plant choice added.
- Reputation needs per item: `MarketGood` reputation is in the JSON (`sold[].rep`); the tables only separate lawful and
  outlaw bases.

## Parts destroyed in flight

Seen live 9 Dec 2026 in held worlds of the HD Edition install (the maintainer's fight save SaveG004 on an Order Elite, 7
guns and a torpedo launcher; FLvibed's debug `partshot <sub-object id> <shots>`). The damage was laid the way the game does
it: the client's own hit report, `IServer::SPMunitionCollision`, one call a shot, on the part's sub-object id.

- **What happens** [seen live]: a part at 0 health reads 0 for one frame and is then off the ship. The weapon list
  (`space::PlayerWeapons`) drops it one frame before the client's equipment traverser does. So the mounted list DOES change in
  flight; the part does not stay listed at health 0.
- **Every class tells its loss** [seen live, each by itself]: gun, launcher (the gun's event), shield generator, thruster, mine dropper,
  countermeasure dropper and engine each queue the Neural Net's "destroyed" line (`core\game\equiplost.h`) within 3 frames.
  Two guns lost together give two events. The event names the class only, never which part. FLvibed reads them by a
  pass-through detour of the Neural Net's queue, put in on the first flying frame HUD 2's core draws, with or without the
  arch finish's look (before 9 Dec 2026 only with that look), and retired at a logic reload.
- **The shield** [seen live]: with its generator destroyed the ship's shield reads 0.
- **The engine** [seen live]: 5000 hits took it off the ship and its event fired. Whether an enemy's shot ever reaches the
  engine in a fight is [not seen].
- Slow wear is ordinary: a radiation zone took every mounted part from 1.000 to 0.998 in 7 s [seen live].
- The game's bands for a worn part [decompiled, 21 Dec 2026]: the inventory's row (NN_Inventory::FillItemRow 0x47C740) sets
  its `ItemDamageN` bar (+0x474 + 4 x row; the transfer window's `TransferItemDamage` the same) to the health in percent of 100
  (message 0x40), its colour (message 0x3F) green 0x30C24B (byte order 0x00BBGGRR inferred: so the three read green, yellow, red) at 70 and over, yellow 0x26EAF5 under 70, red
  0x2626FF under 30. HUD 2's worn stage starts at the first band (h2_damage.h kWornUnder).

## Economy at a base: repairs, purchases, the ship's value

What the game charges and what it counts as the player's net worth, as measured through FLvibed's own reads (debug
`worth`: `cash` and `assets` = the ship with its equipment and cargo, as the server values them; `equipment`: the
server's equipment list). Started 21 Oct 2026 from the sweep's `base-repair` section; grow it with every measured fact.

### Repairs (the base's "Repair your ship" window, `IDS_NN_REPAIR_YOUR_SHIP`, native `RepairOkButton`)
- **The repair price is not the ship value it restores** `[game, 21 Oct 2026, Manhattan, SaveC705 Starflier]`: 207
  credits charged for a value rise of 56; 398 charged for a rise of 201; 172 charged for a rise of 3 (with a destroyed
  shield generator, see below). The repair price and the net-worth value of hull / part points are different formulas.
  A test must not expect cash -> value 1:1 (purchases are 1:1, below).
- **Damage does not always show in `assets` while in space** `[game]`: after the same deliberate fight the value read
  7908 (= full), 7852 and 7605 on different runs; docked, after the repair, it was always consistent. Read the value
  docked when it matters.
- **A destroyed item is gone for good** `[game, 21 Oct 2026]`: pirates destroyed the fitted shield generator (`self`
  event reads `shield=-1.00` from then on, as with no generator fitted); the repair window does not list it, the value
  stays short by its price (7608 of 7908) until one is bought at a dealer. The server's equipment list (`equipment`,
  `mounted=1` rows) before and after a fight shows what was destroyed.
- **The window closes into a busy NavBar** `[game, 21 Oct 2026]`: a second `goto REPAIR` right after the first window
  closed answers `busy: navbar+34C`; wait for the room to be ready (`Wait-FLRoomReady`) as for every room click. A
  second visit with nothing damaged shows the toggle alone: `Invoke-FLBaseRepair` returns `nothing to repair`.
- **The window's controls and behaviour** `[game, 25 Oct 2026, PADFIX, SaveC707 hull 50 %]`: `NN_Repair` is a root of
  its own over the room (the NavBar stays visible and navigable beside it); hit-testable are `RepairCheckBox<n>` per
  damaged item (ticked on opening), `RepairToggleChecks` (tick / untick all), `RepairOkButton` (only with something
  damaged) and `RepairCancelButton`. OK charges (`ReqChangeCash -181`, `ReqHullStatus 1.000` for the hull alone) and the
  window **stays open** (closed by Cancel). The room's repair hotspot clicked again while the window is open closes it
  (a toggle). The pad (`padbases` screen `repair`): its own D-pad ring over those four kinds of control (the generic
  focus left the window for the NavBar), A = the focused control's own click, X tick all, Y repair, B cancel.

### Purchases (equipment dealer, native `BuySellTradeButton`)
- A purchase moves cash into ship value 1:1 `[game, 20 Oct 2026]`: cash -2800, assets +2800 (restock of nanobots and
  batteries); net worth - the story's money gates - is unchanged by restocking, only liquidity changes.
- Mounted launchers' ammo, nanobots and batteries are what the player refills at stops (`docs\game\combat.md` "Restock at
  stops vs loot"); the ship's `nanobots` / `batteries` limits are in generated\ships.tsv.

### Buying a ship (ship dealer, then the final stage: native `ContinueButton`, caption BUY SHIP)
Two stages. The first (`NN_ShipTrader`) refuses by level, reputation, or a price over the credits plus the trade-in with the equipment. The second is `NN_Dealer` in its ship mode: moving items to the dealer's list lowers the cost, and BUY SHIP stands only while the player can pay. Facts and sites: `docs\game\README.md` "The ship dealer's final stage" (the window seen in game; the sums read from decompiled code). The pad's way: `tests\manual\ship_buy_pad_game.md`, not run yet.

### Net worth
- The story's level gates (+3500 / 5200 / 7000 / 10000 ...) are net worth = cash + assets (`worth total`); the restock
  budget keeps `-Reserve` cash for the next repair (`Complete-FLBaseStory`).
- **Assets are valued by the goods.ini price, not by what was paid** `[game, 22 Oct 2026, Manhattan, SaveC701]`
  (`docs\game\README.md` "Net worth = asset value + cash" has the formula): 1 Water bought at the local 15 credits ->
  cash -15, assets +30 (goods.ini price 30): **net worth +15**. A li_gun01_mark01 bought for 500 -> assets +150 (0.3 x
  price): **net worth -350**. Consumables / ammo / cargo count at full price (the restock line above: 1:1 because their
  local price was the goods.ini price). Consequences for the money gates (speedrun plan, `docs\data\LEGS.md`):
  - buying a commodity where it sells **below** its goods.ini price raises net worth at once by the difference x
    units (`tools\test\flmarket.js --sells`: e.g. Light Arms at li01_10 140 under price, Diamonds at Freital / Ronneburg 462,
    H-Fuel at gas miners up to 294); above it lowers it;
  - selling cargo above its goods.ini price raises it by the difference; a trade's whole profit = sell - buy, split
    between the buy (price - buy) and the sale (sell - price);
  - equipment and ships cost net worth (70 % / 20 % of their price) - buy them after the gate has fired (the next target
    is set at the next mission's end). Resale price of equipment not measured yet (StrategyWiki: 30 %, = its value).
