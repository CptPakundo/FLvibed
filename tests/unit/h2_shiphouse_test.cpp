// modules\hud\src\h2\h2_shiphouse.h (the patterns plan slice 6; the maintainer's Q1 answer, 5 Dec 2026: "Automatic + a
// setting"): the built-in table reads whole, every house it names is a faction of the type scheme; a ship's own row beats
// a prefix, the longest prefix wins, a ship no row names wears the base; a mod's rows merge over the table (a row of a
// nickname or prefix replaces the earlier one), its bad lines are left out and said while the rest read; the setting
// hud_house: auto (any case, or empty) takes the pick, base the base, a house id that house, anything else the base, said.
// With the test install: every `ship` row names a [Ship] of the install, and the install's ships fall 33 by row, 31 by
// prefix, 51 to the base (the same 115 nicknames in HD Edition 0.7.1, upstream HD Edition and vanilla 1.1: the table's head).
#include "../../modules/hud/src/h2/h2_shiphouse.h"
#include "../../modules/hud/src/h2/h2_shiphouse_table.h"
#include "../../core/game/flhash.h"
#include "../../core/game/screens/reticle_look.h"

#include "test.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

namespace
{
struct ShipHouseDisk : reticlelook::Files
{
    std::string root;
    bool Read(const std::string& p, std::vector<uint8_t>& out) const override
    {
        std::ifstream in(root + "\\" + p, std::ios::binary);
        if (!in)
            return false;
        out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return true;
    }
};
} // namespace

void Test_h2_shiphouse()
{
    using namespace h2;
    // ---- the built-in table: whole, its houses the type scheme's factions
    ShipHouses t;
    CHECK(ShipHousesRead(kShipHousesBuiltIn, "built-in", t) == 49);
    CHECK(t.left == 0 && t.said.empty() && t.ships.size() == 33 && t.prefixes.size() == 11 && t.factions.size() == 5);
    {
        std::set<std::string> factions; // (tools\bench\type_scheme.tsv `faction <key> ...` rows)
        std::ifstream in(g_test.fixtures + "\\..\\..\\..\\tools\\bench\\type_scheme.tsv");
        std::string line;
        while (std::getline(in, line))
            if (line.compare(0, 8, "faction\t") == 0)
                factions.insert(line.substr(8, line.find('\t', 8) - 8));
        CHECK(factions.size() == 13 && factions.count("BASE"));
        for (const auto& r : t.ships)
            CHECK(factions.count(r.second.house) && r.second.house != "BASE");
        for (const auto& p : t.prefixes)
            CHECK(factions.count(p.second.house) && p.second.house != "BASE");
        for (const auto& f : t.factions)
            CHECK(factions.count(f.second.house) && f.second.house != "BASE");
    }
    // ---- the pick
    auto pick = [&](const ShipHouses& tab, const char* n) { return PickShipHouse(tab, n).house; };
    CHECK(pick(t, "li_fighter") == "LI" && pick(t, "LI_FIGHTER") == "LI" && pick(t, "li_cruiser") == "LI");
    CHECK(pick(t, "pi_fighter") == "PI" && pick(t, "co_fighter") == "CO"); // (by the infocard's maker, not the model's folder)
    CHECK(pick(t, "ku_elite") == "KU" && pick(t, "ku_dragon") == "BD" && pick(t, "ku_battleship") == "KU");
    CHECK(pick(t, "msn_playership") == "CV" && pick(t, "ge_liner") == "CV" && pick(t, "or_osiris") == "OR" && pick(t, "no_fighter") == "NO");
    CHECK(pick(t, "rtcprop_l_fighter").empty() && pick(t, "PlayerShip").empty() && pick(t, "").empty() && pick(t, "li_").empty());
    CHECK(PickShipHouse(t, "li_fighter").how.find("row built-in:") != std::string::npos);
    CHECK(PickShipHouse(t, "li_cruiser").how.find("prefix li_") != std::string::npos);
    CHECK(PickShipHouse(t, "depot").how.find("the base") != std::string::npos);
    // ---- a faction's: its row, else the house of most of its ships; two alike, none or only unknown ones: the base
    {
        auto of = [&](const char* group, const std::vector<std::string>& flies) { return PickFactionHouse(t, group, flies).house; };
        CHECK(of("fc_c_grp", {"co_elite", "co_fighter"}) == "CO" && of("co_me_grp", {"ge_transport", "li_freighter", "ge_transport"}) == "CV");
        CHECK(of("FC_OR_GRP", {}) == "OR" && of("gd_z_grp", {"ge_fighter", "bw_elite"}) == "BW"); // (a row answers before the ships)
        CHECK(of("x_grp", {"li_elite", "ku_elite"}).empty() && of("x_grp", {}).empty() && of("", {"li_elite"}).empty() && of("x_grp", {"mod_ship"}).empty());
    }
    // ---- a mod's rows over it: rows replace, a longer prefix wins, bad lines cost their line only
    {
        ShipHouses m = t;
        const char* mod = "# a mod's rows\r\n"
                          "ship  li_fighter  KU   a typo'd note is fine\r\n"
                          "prefix\tdsy_\tRH\n"
                          "prefix li_ OR\n"
                          "prefix li_elite BR\n"
                          "\n"
                          "ship lonely\n"          // a field missing
                          "row x LI\n"             // not a row
                          "ship a=b LI\n"          // not a nickname
                          "ship x_fighter li\n"    // not a house id
                          "ship y_fighter TOOLONGID\n"
                          "ship z_fighter MYHOUSE"; // (no newline at the end; an id no house file has yet: the frame says so)
        CHECK(ShipHousesRead(mod, "mod.tsv", m) == 5);
        CHECK(m.left == 5 && m.rows == 49 + 5 && m.said.find("mod.tsv:7:") != std::string::npos && m.said.find("mod.tsv:11:") != std::string::npos);
        CHECK(pick(m, "li_fighter") == "KU" && pick(m, "LI_Cruiser") == "OR" && pick(m, "li_elite2") == "BR" && pick(m, "li_elite") == "LI");
        CHECK(pick(m, "dsy_bigship") == "RH" && pick(m, "z_fighter") == "MYHOUSE" && pick(m, "x_fighter").empty());
        CHECK(m.prefixes.size() == 13); // (li_ replaced in place, dsy_ and li_elite added)
        ShipHouses bom; // (a UTF-8 mark an editor wrote: the first row still reads)
        CHECK(ShipHousesRead("\xEF\xBB\xBFship bom_ship KU\n", "bom.tsv", bom) == 1 && bom.left == 0 && pick(bom, "bom_ship") == "KU");
        ShipHouses junk; // (a file of junk: every line left out, 20 said, the rest counted)
        std::string many;
        for (int i = 0; i < 1000; ++i)
            many += "junk line\n";
        CHECK(ShipHousesRead(many, "junk.tsv", junk) == 0 && junk.left == 1000);
        CHECK(std::count(junk.said.begin(), junk.said.end(), '\n') == 21 && junk.said.find("980 more lines left out") != std::string::npos);
        ShipHouses empty;
        CHECK(ShipHousesRead("", "e", empty) == 0 && empty.left == 0 && ShipHousesRead("\n\n# only notes\n", "e", empty) == 0);
    }
    // ---- the setting over the pick
    {
        ShipHousePick li{"LI", "li_fighter: row built-in:15"}, none{"", "depot: no row"};
        std::string said;
        CHECK(HouseChosen("auto", li, &said) == "LI" && said.find("auto: LI") == 0);
        CHECK(HouseChosen("", li, nullptr) == "LI" && HouseChosen(" Auto\r", li, nullptr) == "LI" && HouseChosen("AUTO", none, nullptr).empty());
        CHECK(HouseChosen("base", li, &said).empty() && said == "hud_house base");
        CHECK(HouseChosen("or", li, &said) == "OR" && said == "hud_house OR" && HouseChosen("KU", none, nullptr) == "KU");
        CHECK(HouseChosen("not a house", li, &said).empty() && said.find("not auto, base or a house id") != std::string::npos);
        CHECK(HouseChosen("TOOLONGID", li, nullptr).empty());
        CHECK(HouseSettingAuto("auto") && HouseSettingAuto("") && HouseSettingAuto(" AUTO ") && !HouseSettingAuto("base") && !HouseSettingAuto("LI"));
    }
    // ---- the test install's ships
    if (!NeedInstall("the ship table over the install's [Ship]s"))
        return;
    ShipHouseDisk disk;
    disk.root = g_test.install;
    reticlelook::Data d;
    CHECK(reticlelook::ReadData(disk, reticlelook::Inputs(), d));
    for (const auto& r : t.ships)
    {
        const auto s = d.ships.find(flhash::CreateId(r.first.c_str()));
        CHECK(s != d.ships.end());
    }
    int byRow = 0, byPrefix = 0, toBase = 0;
    for (const auto& s : d.ships)
    {
        const ShipHousePick p = PickShipHouse(t, s.second.nick);
        if (p.house.empty())
            ++toBase;
        else if (p.how.find(": row ") != std::string::npos)
            ++byRow;
        else
            ++byPrefix;
    }
    if (g_test.verbose)
        printf("  ship houses over %s: %d ships, %d by row, %d by prefix, %d the base\n", g_test.install.c_str(), static_cast<int>(d.ships.size()), byRow, byPrefix, toBase);
    CHECK(d.ships.size() == 115 && byRow == 33 && byPrefix == 31 && toBase == 51);
}
