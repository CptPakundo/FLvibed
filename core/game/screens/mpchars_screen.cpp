// The character select's characters: mpchars_screen.h. The window's order and selection (Freelancer-Decomp page_character_select.cpp RebuildTable
// 0x568D10, FillRow 0x569170; docs\game\multiplayer.md): +0x390 the column, +0x394 a byte a column (1: up), +0x399 the selected CHARACTER_ID,
// +0x59C the first one in view; a row of its table (12 bytes at table +0x4C4) has at +8 an object whose CHARACTER_ID stands at +8.
#include "mpchars_screen.h"

#include "flexe.h"
#include "game/room.h"
#include "game/shipname.h"
#include "hook.h"
#include "savelist.h"
#include "ui/winplates.h"

#include <algorithm>
#include <cwchar>

namespace mpchars
{
using namespace winplates;

namespace
{
constexpr u32 kTable = 0x2B8, kScroll = 0x2BC, kColumnAt = 0x390, kUp = 0x394, kPickAt = 0x399, kTop = 0x59C;
constexpr u32 kTableRows = 0x4C4, kRowSize = 12, kRowHas = 8, kHasId = 8, kIdSize = 0x200;
constexpr u32 kSortMsg = 0xF001;

bool Page(u32 root)
{
    u32 vt = 0;
    return root && R32(root, vt) && exe::VtMpCharSelect.is(vt);
}
std::string IdAt(u32 at)
{
    char id[kIdSize + 1] = {};
    return RBytes(at, id, kIdSize) ? std::string(id) : std::string();
}
// the game's comparisons (its ten: 0x568F70 on)
int Compare(const Character& a, const Character& b, int column)
{
    switch (column)
    {
    case kRank: return static_cast<int>(a.rank - b.rank);
    case kMoney: return static_cast<int>(a.money - b.money);
    case kShip: return _wcsicoll(a.ship.c_str(), b.ship.c_str());
    case kSystem: return _wcsicoll(a.system.c_str(), b.system.c_str());
    }
    return _wcsicoll(a.name.c_str(), b.name.c_str());
}
struct Kept
{
    u32 root = 0, column = 0;
    u8 up = 0;
    unsigned long long stamp = 0;
    std::vector<Character> all;
} g;
} // namespace

bool Read(List& l, u32 root)
{
    u32 column = 0;
    u8 up = 0;
    if (!Page(root) || !R32(root + kColumnAt, column) || column >= kColumns || !R8(root + kUp + column, up))
        return false;
    // (a server's few records, read each time: the numbers of one may change under the same time and words)
    const std::vector<savelist::Row> records = savelist::Records();
    unsigned long long stamp = savelist::Stamp();
    for (const savelist::Row& r : records)
        for (const u32 v : {r.rank, r.credits, r.ship, r.system})
            stamp = (stamp ^ v) * 1099511628211ull;
    if (g.root != root || g.column != column || g.up != up || g.stamp != stamp)
    {
        g.all.clear();
        for (const savelist::Row& r : records)
        {
            Character c;
            c.id = r.file, c.name = r.name, c.ship = shipname::Name(r.ship), c.system = savelist::SystemName(r.system), c.rank = r.rank, c.money = r.credits;
            g.all.push_back(std::move(c));
        }
        const int by = static_cast<int>(column);
        std::stable_sort(g.all.begin(), g.all.end(), [&](const Character& a, const Character& b) { return up ? Compare(a, b, by) < 0 : Compare(b, a, by) < 0; });
        g.root = root, g.column = column, g.up = up, g.stamp = stamp;
    }
    l.all = g.all, l.column = static_cast<int>(column), l.up = up != 0, l.pick = IdAt(root + kPickAt);
    return true;
}

bool Sort(u32 root, int column)
{
    u32 table = 0;
    if (!Page(root) || column < 0 || column >= kColumns || !R32(root + kTable, table) || !table)
        return false;
    uiclick::PostScreenMsg(root, kSortMsg, table, static_cast<u32>(column));
    return true;
}

bool Pick(u32 root, const std::string& id)
{
    List l;
    u32 table = 0, scroll = 0, flags = 0;
    if (id.empty() || !Read(l, root) || !R32(root + kTable, table) || !R32(root + kScroll, scroll))
        return false;
    const int rows = uiclick::TableRows(table);
    if (rows < 2 || !R32(table + kTableRows, flags) || !flags)
        return false;
    const int picked = uiclick::TableSelected(table);
    for (int r = 1; r < rows; ++r) // (row 0: the heads)
    {
        u32 has = 0;
        if (!R32(flags + kRowSize * static_cast<u32>(r) + kRowHas, has) || !has || IdAt(has + kHasId) != id)
            continue;
        if (l.pick == id && picked == r)
            return true;
        return (void)uiclick::SelectTableRow(table, r, false), false; // (the page hears of it at the frame's end)
    }
    const auto at = std::find_if(l.all.begin(), l.all.end(), [&](const Character& c) { return c.id == id; });
    u32 top = 0;
    if (at != l.all.end() && R32(root + kTop, top))
        (void)uiclick::Scroll(scroll, static_cast<float>(static_cast<int>(at - l.all.begin()) - static_cast<int>(top)), false, nullptr, nullptr);
    return false;
}
} // namespace mpchars
