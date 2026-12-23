// The built-in ship -> house table (h2_shiphouse.h ShipHousesRead's format; read first, a mod's file over it). Read on
// 5 Dec 2026 from the three installs' DATA: HD Edition 0.7.1 (Install\Freelancer HD Edition), upstream HD Edition
// (Install\instances\hde_upstream) and vanilla 1.1 (Install\instances\vanilla11\Freelancer; its inis are BINI, read with the
// lane's decoder, so no line numbers are cited for it). All three hold the same 115 [Ship] nicknames (freelancer.ini [Data]
// ships = shiparch.ini, rtc_shiparch.ini) and the same 32 buyable hulls (EQUIPMENT\goods.ini category = shiphull).
// The lines cited are HD Edition 0.7.1's DATA\SHIPS\shiparch.ini; the infocard words are research\game\strings\resources.tsv's.
// The method (decided.tsv house.unknown.method): a ship's own row first - every buyable hull, named by the maker its
// infocard gives ("... Liberty Light Fighter"), never by its model folder (pi_fighter loads Ships\corsair\, co_fighter
// Ships\pirate\: faction_rnd README:15-18) - then the vanilla prefixes (faction_rnd README:12-14), else the base. A ship no
// row and no prefix names (the cut-scene props rtcprop_*, PlayerShip, depot, RTC_Lifeboat; the mission ships
// large_transport_m03, mission02_burning_*, debris_tosser_200) wears the base.
#pragma once

namespace h2
{
inline constexpr const char kShipHousesBuiltIn[] = R"TABLE(# kind	nickname / start	house	source
# ---- the vanilla prefixes (faction_rnd README:12-14; the makers below): a ship with no row of its own
prefix	li_	LI	Liberty (li_fighter's infocard "Liberty Light Fighter", shiparch.ini:8)
prefix	br_	BR	Bretonia (shiparch.ini:976)
prefix	ku_	KU	Kusari (shiparch.ini:1823)
prefix	rh_	RH	Rheinland (shiparch.ini:2941)
prefix	bh_	BH	Bounty Hunters (shiparch.ini:3735)
prefix	pi_	PI	Pirates (shiparch.ini:4122: pi_ ships are the pirates' though their models sit in Ships\corsair\)
prefix	co_	CO	Corsairs (shiparch.ini:4443: co_ ships are the Corsairs' though their models sit in Ships\pirate\)
prefix	ge_	CV	Civilians: the CTE fighters and the utility ships (liners, transports, trains, miners; shiparch.ini:4891)
prefix	bw_	BW	Border Worlds (shiparch.ini:5477)
prefix	or_	OR	The Order (or_elite, or_elite_msn01, or_osiris; shiparch.ini:6003)
prefix	no_	NO	Nomads (no_fighter, no_gunboat, no_battleship: "Nomad Fighter" ...)
# ---- the buyable hulls (goods.ini category = shiphull), by their infocard's maker
ship	li_fighter	LI	Patriot, "Liberty Light Fighter" (shiparch.ini:8, ids_info1 66571)
ship	li_elite	LI	Defender, "Liberty Heavy Fighter" (shiparch.ini:121, ids_info1 66568)
ship	li_freighter	LI	Rhino, "Liberty Freighter" (shiparch.ini:388, ids_info1 66574)
ship	br_fighter	BR	Cavalier, "Bretonia Light Fighter" (shiparch.ini:976, ids_info1 66509)
ship	br_elite	BR	Crusader, "Bretonia Heavy Fighter" (shiparch.ini:1063, ids_info1 66506)
ship	br_freighter	BR	Clydesdale, "Bretonia Freighter" (shiparch.ini:1194, ids_info1 66512)
ship	ku_fighter	KU	Drake, "Kusari Light Fighter" (shiparch.ini:1823, ids_info1 66559)
ship	ku_elite	KU	Dragon, "Kusari Heavy Fighter" (shiparch.ini:1933, ids_info1 66556)
ship	ku_freighter	KU	Drone, "Kusari Freighter" (shiparch.ini:2245, ids_info1 66562)
ship	rh_fighter	RH	Banshee, "Rheinland Fighter" (shiparch.ini:2941, ids_info1 66602)
ship	rh_elite	RH	Valkyrie, "Rheinland Heavy Fighter" (shiparch.ini:3053, ids_info1 66599)
ship	rh_freighter	RH	Humpback, "Rheinland Freighter" (shiparch.ini:3198, ids_info1 66605)
ship	bh_fighter	BH	Piranha, "Bounty Hunter Light Fighter" (shiparch.ini:3735, ids_info1 66501)
ship	bh_elite	BH	Barracuda, "Bounty Hunter Heavy Fighter" (shiparch.ini:3855, ids_info1 66498)
ship	bh_elite2	BH	Hammerhead, "Bounty Hunter Very Heavy Fighter" (shiparch.ini:3981, ids_info1 66495)
ship	pi_fighter	PI	Bloodhound, "Pirate Light Fighter" (shiparch.ini:4122, ids_info1 66589)
ship	pi_elite	PI	Wolfhound, "Pirate Heavy Fighter" (shiparch.ini:4215, ids_info1 66586)
ship	pi_freighter	PI	Mule, "Pirate Freighter" (shiparch.ini:4339, ids_info1 66592)
ship	co_fighter	CO	Legionnaire, "Corsair Light Fighter" (shiparch.ini:4443, ids_info1 66549)
ship	co_elite	CO	Centurion, "Corsair Heavy Fighter" (shiparch.ini:4594, ids_info1 66546)
ship	co_elite2	CO	Titan, "Corsair Very Heavy Fighter" (shiparch.ini:4726, ids_info1 66543)
ship	ge_fighter	CV	Starflier, "Civilian Light Fighter" (shiparch.ini:4891, ids_info1 66528)
ship	ge_fighter2	CV	Startracker, "Civilian Light Fighter" (shiparch.ini:4980, ids_info1 66531)
ship	ge_fighter4	CV	Hawk, "Civilian Light Fighter" (shiparch.ini:5085, ids_info1 66534)
ship	ge_fighter5	CV	Falcon, "Civilian Heavy Fighter" (shiparch.ini:5209, ids_info1 66537)
ship	ge_fighter6	CV	Eagle, "Civilian Very Heavy Fighter" (shiparch.ini:5333, ids_info1 66540)
ship	bw_fighter	BW	Dagger, "Border Worlds Light Fighter" (shiparch.ini:5477, ids_info1 66522)
ship	bw_elite	BW	Stiletto, "Border Worlds Heavy Fighter" (shiparch.ini:5573, ids_info1 66519)
ship	bw_elite2	BW	Sabre, "Border Worlds Very Heavy Fighter" (shiparch.ini:5743, ids_info1 66516)
ship	bw_freighter	BW	Dromedary, "Border Worlds Freighter" (shiparch.ini:5887, ids_info1 66525)
ship	or_elite	OR	Anubis, "The Order Very Heavy Fighter" (shiparch.ini:6003, ids_info1 66582)
ship	msn_playership	CV	the first mission's Starflier (goods.ini:745-750 gf1_hull_m01a; its name is ge_fighter's, its model Ships\civilian\cv_starflier: shiparch.ini:7343)
# ---- a ship whose prefix names another house: who flies it settles it (faction_rnd README:15-18)
ship	ku_dragon	BD	the Blood Dragons' Dragon: flown only by fc_bd_* (MISSIONS\npcships.ini:2080-2119), model Ships\kusari\ku_blood_dragon (shiparch.ini:2115-2120)
# ---- the factions the install's files do not settle (who flies what: MISSIONS\faction_prop.ini npc_ship, npcships.ini; read 9 Dec 2026)
faction	li_p_grp	LI	Liberty Police: three li_fighter and three armoured transports, two houses alike
faction	li_lsf_grp	LI	Liberty Security Force: flies none of its own there
faction	fc_or_grp	OR	The Order: flies none of its own there
faction	co_ic_grp	CV	Interspace Commerce: flies none of its own there, the other companies fly civilian ships
faction	gd_z_grp	BW	Zoners: eleven civilian ships and eleven Border Worlds ones, two houses alike; the maintainer's answer (OW 1644)
)TABLE";
} // namespace h2
