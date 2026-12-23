// HUD 2's house for the flown ship (the patterns plan slice 6; the maintainer's answer to its Q1, 5 Dec 2026 17:32:
// "Automatic + a setting (Recommended)", docs\OWNER_WORDS.md): which house's look (h2_house.h) the HoloHUD wears.
// Automatic: the designer's fail-closed method (decided.tsv house.unknown.method, faction_rnd README:34) - the ship's own
// row by its nickname, else a prefix row the nickname starts with, else the base. The rows are DATA: the built-in table
// (h2_shiphouse_table.h: every [Ship] of HD Edition 0.7.1, upstream HD Edition and vanilla 1.1 that a row names, each row
// citing its source) and, over it, the rows of a file a mod or a player writes (the game's: EXE\FLvibed\ship_houses.tsv,
// read by the looks worker, archlook.cpp; the bench's: --ship-houses). One reader for both (ShipHousesRead); a later row of
// a nickname or a prefix replaces an earlier one. No nickname, file name or house of any install is written in this code.
// Docked, a base's pages wear the house of the faction that owns it (the maintainer, 9 Dec 2026 23:22, docs\OWNER_WORDS.md), by
// the same table (PickFactionHouse): the house that makes most of the ships the faction flies, so a mod's factions answer
// too; a row `faction` only where the files name none, or two alike.
// The setting hud_house (core\ui\shared_rows.h FLV_ROW_HUD_HOUSE) overrides the pick: "auto" (the pick), "base", or a
// house's id ("LI", "OR": any id a house file declares; one with no house file draws the base, said by the frame).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include <cctype>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
// a nickname's or a prefix's row: the house's id and where the row was read ("<file>:<line>")
struct ShipHouseRow
{
    std::string house, from;
};
struct ShipHouses
{
    std::map<std::string, ShipHouseRow> ships;                    // lower-case nickname -> its row
    std::vector<std::pair<std::string, ShipHouseRow>> prefixes;   // lower-case start -> its row (the longest that fits wins)
    std::map<std::string, ShipHouseRow> factions;                 // lower-case reputation group -> its row
    int rows = 0, left = 0;                                       // rows taken, lines left out
    std::string said;                                             // each line left out and why, a line each
};

// a house's id: 1 to 8 of A-Z, 0-9 and '_' (h2_house.h HouseRow::id; the type scheme's faction keys)
inline bool HouseIdOk(const std::string& id)
{
    if (id.empty() || id.size() > 8)
        return false;
    for (char c : id)
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    return true;
}

namespace shiphousedetail
{
inline std::string Lower(const std::string& s)
{
    std::string o = s;
    for (char& c : o)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return o;
}
// a nickname or a prefix as the game's inis write one: printable, no blank, no '=' / ';' / ','
inline bool NickOk(const std::string& s)
{
    if (s.empty() || s.size() > 64)
        return false;
    for (char c : s)
        if (static_cast<unsigned char>(c) <= ' ' || static_cast<unsigned char>(c) >= 0x7F || c == '=' || c == ';' || c == ',')
            return false;
    return true;
}
} // namespace shiphousedetail

// The rows of `text` merged into `into`. A line is `ship <nickname> <house> [note...]`, `prefix <start> <house> [note...]`
// or `faction <reputation group> <house> [note...]`, its fields apart by blanks (tabs or spaces); '#' starts a comment line; a blank line is nothing. A line that
// does not read (another first word, a field missing, a nickname with a blank or '=', a house id that is not 1-8 of
// A-Z 0-9 _) is left out and said (the first 20 of a text, the rest counted), the rest read (a mod's typo costs its line,
// never the table). A UTF-8 mark at the start is skipped. `from` names the text in
// each row ("built-in", the file's path). Returns the rows taken from this text.
inline int ShipHousesRead(const std::string& text, const std::string& from, ShipHouses& into)
{
    using namespace shiphousedetail;
    constexpr int kSaidMax = 20; // (lines said per text; the rest counted: a file of junk makes no message per line)
    int taken = 0, line = 0, saidHere = 0, unsaid = 0;
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; // (a UTF-8 mark an editor wrote: not the first row's word)
    while (at <= text.size())
    {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string l = text.substr(at, end - at);
        at = end + 1, ++line;
        std::vector<std::string> f;
        for (size_t i = 0; i < l.size() && f.size() < 3;)
        {
            while (i < l.size() && (l[i] == ' ' || l[i] == '\t' || l[i] == '\r'))
                ++i;
            size_t j = i;
            while (j < l.size() && l[j] != ' ' && l[j] != '\t' && l[j] != '\r')
                ++j;
            if (j > i)
                f.push_back(l.substr(i, j - i));
            i = j;
        }
        if (f.empty() || f[0][0] == '#')
            continue;
        const std::string where = from + ":" + std::to_string(line);
        auto leave = [&](const std::string& why) {
            ++into.left;
            if (saidHere++ < kSaidMax)
                into.said += where + ": " + why + " (left out)\n";
            else
                ++unsaid;
        };
        const std::string kind = Lower(f[0]);
        if (kind != "ship" && kind != "prefix" && kind != "faction")
            leave("not a row (`ship <nickname> <house>`, `prefix <start> <house>` or `faction <group> <house>`)");
        else if (f.size() < 3)
            leave("a field missing (`" + kind + " <" + (kind == "ship" ? "nickname" : kind == "prefix" ? "start" : "group") + "> <house>`)");
        else if (!NickOk(f[1]))
            leave("\"" + f[1] + "\" is not a nickname (no blank, '=', ';' or ',')");
        else if (!HouseIdOk(f[2]))
            leave("\"" + f[2] + "\" is not a house id (1 to 8 of A-Z, 0-9, _)");
        else
        {
            const std::string key = Lower(f[1]);
            const ShipHouseRow row{f[2], where};
            if (kind == "ship")
                into.ships[key] = row;
            else if (kind == "faction")
                into.factions[key] = row;
            else
            {
                bool had = false;
                for (auto& p : into.prefixes)
                    if (p.first == key)
                        p.second = row, had = true;
                if (!had)
                    into.prefixes.push_back({key, row});
            }
            ++taken, ++into.rows;
        }
    }
    if (unsaid)
        into.said += from + ": " + std::to_string(unsaid) + " more lines left out (not listed)\n";
    return taken;
}

// the automatic pick for a nickname: its house ("" the base) and how it was chosen
struct ShipHousePick
{
    std::string house; // "" the base
    std::string how;   // "row <from>", "prefix <start> (<from>)", or why the base
};
inline ShipHousePick PickShipHouse(const ShipHouses& t, const std::string& nickname)
{
    using namespace shiphousedetail;
    ShipHousePick p;
    if (nickname.empty())
        return p.how = "no ship nickname: the base", p;
    const std::string n = Lower(nickname);
    const auto r = t.ships.find(n);
    if (r != t.ships.end())
        return p.house = r->second.house, p.how = nickname + ": row " + r->second.from, p;
    const std::pair<std::string, ShipHouseRow>* best = nullptr;
    for (const auto& q : t.prefixes)
        if (n.size() > q.first.size() && n.compare(0, q.first.size(), q.first) == 0 && (!best || q.first.size() > best->first.size()))
            best = &q;
    if (best)
        return p.house = best->second.house, p.how = nickname + ": prefix " + best->first + " (" + best->second.from + ")", p;
    return p.how = nickname + ": no row and no prefix row: the base", p;
}
// ... for a faction (its reputation group's nickname) by the ships it flies (their nicknames, as often as the game's files
// list each): its row, else the house most of them are of; none, or two houses alike: the base, said
inline ShipHousePick PickFactionHouse(const ShipHouses& t, const std::string& group, const std::vector<std::string>& flies)
{
    ShipHousePick p;
    if (group.empty())
        return p.how = "no faction named: the base", p;
    const auto r = t.factions.find(shiphousedetail::Lower(group));
    if (r != t.factions.end())
        return p.house = r->second.house, p.how = group + ": row " + r->second.from, p;
    std::map<std::string, int> of;
    for (const std::string& ship : flies)
        ++of[PickShipHouse(t, ship).house];
    int best = 0;
    bool alike = false;
    for (const auto& h : of)
        if (h.second > best)
            best = h.second, p.house = h.first, alike = false;
        else
            alike = alike || h.second == best;
    p.how = group + ": " + std::to_string(best) + " of its " + std::to_string(flies.size()) + " ships";
    if (alike)
        p.house.clear(), p.how += " are of one house and as many of another";
    if (p.house.empty())
        p.how += ": the base";
    return p;
}

// The setting hud_house's value read: "auto" (or empty: an ini that lacks the row), "base", or a house id; any other value
// draws the base, said (the registry does not check a string: settings.h Apply). Returns the house the frame wears ("" the
// base) and, in `said`, why.
namespace shiphousedetail
{
inline std::string Trim(const std::string& s)
{
    std::string v = s;
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r'))
        v.pop_back();
    while (!v.empty() && (v[0] == ' ' || v[0] == '\t'))
        v.erase(0, 1);
    return v;
}
} // namespace shiphousedetail
// the setting asks for the automatic pick ("auto", any case, or empty): only then has the host a pick to make
inline bool HouseSettingAuto(const std::string& setting)
{
    const std::string low = shiphousedetail::Lower(shiphousedetail::Trim(setting));
    return low.empty() || low == "auto";
}
inline std::string HouseChosen(const std::string& setting, const ShipHousePick& autoPick, std::string* said)
{
    const std::string v = shiphousedetail::Trim(setting);
    const std::string low = shiphousedetail::Lower(v);
    std::string h, why;
    if (low.empty() || low == "auto")
        h = autoPick.house, why = "auto: " + (autoPick.house.empty() ? std::string("base") : autoPick.house) + " (" + autoPick.how + ")";
    else if (low == "base")
        why = "hud_house base";
    else
    {
        std::string up = v;
        for (char& c : up)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (HouseIdOk(up))
            h = up, why = "hud_house " + up;
        else
            why = "hud_house \"" + v + "\" is not auto, base or a house id: the base";
    }
    if (said)
        *said = why;
    return h;
}
} // namespace h2
