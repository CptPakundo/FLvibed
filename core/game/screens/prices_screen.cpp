// The BEST PRICES page's reads and actions: prices_screen.h. The reads are basepage.cpp's ReadQuotes and what its DrawPrices
// read as it drew, moved unchanged (audit 70b F3a).
#include "prices_screen.h"

#include "clock.h"

#include "parked.h"
#include "str.h"
#include "text.h"
#include "game/baseinfo.h"
#include "game/dealers.h"
#include "game/hudinfo.h"
#include "game/room.h"
#include "ui/winplates.h"

namespace pricesscreen
{
// The rows the window shows, in its own order (13 at most: RefreshRows 0x46FA80).
static std::vector<screens::Quote> WindowRows()
{
    std::vector<screens::Quote> rows;
    for (int i = 0; i < 64; ++i)
    {
        screens::Quote q;
        std::wstring price, sells;
        if (!winplates::TextOf(screens::Ctl("CommodityByBasePrice%d", i), price))
            break;
        q.price = screens::Number(price);
        winplates::TextOf(screens::Ctl("CommodityByBuySellPrice%d", i), sells);
        winplates::TextOf(screens::Ctl("CommodityByBaseBase%d", i), q.base);
        winplates::TextOf(screens::Ctl("CommodityByBaseSystem%d", i), q.system);
        q.sells = sells;
        q.buyHere = !sells.empty() && towupper(sells[0]) == L'Y';
        rows.push_back(q);
    }
    return rows;
}
static void ReadRows(Model& m)
{
    std::vector<screens::Quote> rows = WindowRows();
    screens::SortQuotes(rows);
    m.quotes.swap(rows);
    std::wstring title = screens::TextIn("CommodityByBaseTitle");
    title = str::Upper(title);
    m.title = title;
    m.list.count = static_cast<int>(m.quotes.size());
    m.list.Fit();
}

uint64_t Stamp()
{
    static uint64_t frames = 0;
    return ++frames;
}

bool Read(Model& m, u32)
{
    const u32 now = flclock::WallMs();
    bool rows = false;
    if (!room::NNWindowBusy() && (m.rowsDue == 0 || static_cast<int>(now - m.rowsDue) >= 0)) // (0: the open's first read, at once)
    {
        m.rowsDue = (now + 200) | 1;
        ReadRows(m);
        rows = true;
    }
    m.docked = baseinfo::Docked();
    m.colBase = screens::TextIn("CommodityByBaseBaseTitle"), m.colSystem = screens::TextIn("CommodityByBaseSystemTitle");
    m.colBuySell = screens::TextIn("CommodityByBaseBuySellTitle"), m.colPrice = screens::TextIn("CommodityByBasePriceTitle");
    m.here = baseinfo::BaseName();
    m.used = m.cap = 0;
    m.cargo = baseinfo::Cargo(m.used, m.cap);
    return rows;
}

std::string RowsCheck()
{
    const std::vector<screens::Quote> theirs = WindowRows();
    if (theirs.empty())
        return "prices check: no NN_CommodityByBase window open";
    // (the window's title ends with its good's name: the one of the hold it was opened for)
    const std::wstring title = str::Upper(screens::TextIn("CommodityByBaseTitle"));
    u32 arch = 0;
    for (const dealers::Desc& d : dealers::Held())
        if (const std::wstring name = str::Upper(hudinfo::EquipName(d.arch)); !name.empty() && title.size() >= name.size() && title.compare(title.size() - name.size(), name.size(), name) == 0)
            arch = d.arch;
    std::vector<baseinfo::KnownMarket> known;
    if (!arch || !baseinfo::KnownMarkets(arch, dealers::C().arch2good(arch), known))
        return "prices check: " + (arch ? std::string("the known bases were not read") : "no good of the hold is named by the title: " + text::Utf8(title));
    std::vector<screens::Quote> ours;
    for (const baseinfo::KnownMarket& m : known)
        ours.push_back({m.price, m.sells, L"", m.name, m.system});
    screens::SortQuotes(ours);
    int same = 0;
    std::string differ;
    for (size_t i = 0; i < theirs.size(); ++i)
    {
        const screens::Quote none, &a = theirs[i], &b = i < ours.size() ? ours[i] : none;
        if (a.price == b.price && a.buyHere == b.buyHere && a.base == b.base && a.system == b.system)
            ++same;
        else
            differ += "\n  row " + std::to_string(i) + " window: " + text::Utf8(a.base) + " | " + text::Utf8(a.system) + " | " + std::to_string(a.price) + (a.buyHere ? " | sold" : "") + "  rule: " + text::Utf8(b.base) + " | " +
                      text::Utf8(b.system) + " | " + std::to_string(b.price) + (b.buyHere ? " | sold" : "");
    }
    const bool equal = same == static_cast<int>(theirs.size()) && same == std::min(static_cast<int>(ours.size()), kWindowRows);
    return std::string("prices check: ") + (equal ? "EQUAL" : "DIFFER") + " (" + text::Utf8(title) + ": " + std::to_string(same) + " of the window's " + std::to_string(theirs.size()) + " rows, the rule's " + std::to_string(ours.size()) + ")" + differ;
}

// ---- the actions: the window's own buttons
static bool Close(u32, int) { return screens::PressClose(kCloseButton); }

const screens::ActionDesc kActions[] = {
    {kActClose, "close", L"CLOSE", nullptr, nullptr, nullptr, Close, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, nullptr,
     false, screens::Answer::Now, 0, nullptr, nullptr},
};
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);
} // namespace pricesscreen
