// FLvibed - rules the screens' models share, pure (the HUD 2 page framework, audit 70b 2.4; moved from
// modules\hud\src\nnpage_rules.h in F3a, whose names stay as using-declarations): a list's window on its rows, a number
// out of the game's text, and a sale's credit (SaleCredit). No game include: tests\unit\nnpage_test.cpp and
// tests\unit\h2_dockbasket_test.cpp hold them.
#pragma once
#include "../../str.h"

#include <algorithm>
#include <cwctype>
#include <string>
#include <utility>

namespace screens
{
// A box or pop-up that has just come answers nothing for so long: a press already on its way (a thumb on A) is not for it
constexpr unsigned kDeafMs = 250;

// A text in capitals (str::Upper): the pages' words of the game (moved from modules\hud\src\pages\page_kit.h
// in F3d, whose name stays as a using-declaration, so a screen's read and a view say it the same way).
inline std::wstring Upper(std::wstring s)
{
    return str::Upper(std::move(s));
}

// A list's window on `count` rows: `sel` the row in focus, `first` the first shown, `rows` how many stand. The focus keeps a row of lead, so the next one is always seen.
struct List
{
    int count = 0, sel = 0, first = 0, rows = 1;
    void Fit()
    {
        sel = count > 0 ? std::max(0, std::min(sel, count - 1)) : 0;
        const int lead = rows > 2 ? 1 : 0;
        if (sel - lead < first)
            first = sel - lead;
        if (sel + lead >= first + rows)
            first = sel + lead - rows + 1;
        first = std::max(0, std::min(first, std::max(0, count - rows)));
    }
    // The focus moves; the ends stop it. True when it moved.
    bool Step(int by)
    {
        const int was = sel;
        sel += by;
        Fit();
        return sel != was;
    }
    // The wheel: the window moves, the focus stays inside it - inside Fit's lead too, or the next Fit pulls the window back
    // (Shockwave, 7 Nov 2026: BEST PRICES scrolled once, then stuck both ways).
    void Scroll(int by)
    {
        first = std::max(0, std::min(first + by, std::max(0, count - rows)));
        const int lead = rows > 2 ? 1 : 0;
        const int lo = first > 0 ? first + lead : 0, hi = first + rows < count ? first + rows - 1 - lead : count - 1;
        sel = std::max(lo, std::min(sel, hi));
        sel = count > 0 ? std::max(0, std::min(sel, count - 1)) : 0;
    }
};

// The row a list opens on: the one the game itself has chosen, else the first; -1 an empty list. (HUD 2's boards and ship dealer, the pad on
// the game's own)
inline int EntryRow(int chosen, int count) { return count <= 0 ? -1 : chosen >= 0 && chosen < count ? chosen : 0; }

// The digits of the game's text: "$1,250,000" is 1250000, "" and words are 0.
inline long long Number(const std::wstring& s)
{
    long long n = 0;
    for (wchar_t c : s)
        if (c >= L'0' && c <= L'9' && n < 100000000000000LL)
            n = n * 10 + (c - L'0');
    return n;
}

// What a sale of `count` brings, as the game's window reckons it (0x47EEA0; core\game\dealers.cpp RateOf gives the parts): the
// unit price (or, used: 0.3 x price + 0.499999) times the count, used times the health first, each step in float as the game's
// x87 code, truncated after the multiplication (so never `count` times the price of one). The one arithmetic of dealers.cpp
// Credit and the dealers' basket (modules\hud\src\h2_dockbasket.h Money).
inline int SaleCredit(float unit, float health, bool used, int count)
{
    const float n = static_cast<float>(count);
    return used ? static_cast<int>(unit * (health * n)) : static_cast<int>(unit * n);
}

// A standing as the dealers' rows say it: 0.25 is "25%", rounded half away from zero (moved from basepage.cpp in F3b).
inline std::wstring RepWord(float rep) { return std::to_wstring(static_cast<int>(rep * 100 + (rep >= 0 ? 0.5f : -0.5f))) + L"%"; }

// A list window of the game's (NN_Inventory, NN_Dealer) shows five rows with an item mesh each: mesh k shows its row first + k
// (moved from modules\hud\src\nnpage_rules.h in F3b, whose names stay as using-declarations).
constexpr int kMeshes = 5;
// Where the game's window of five should start so its own meshes show the most of the page's shown rows (game rows, -1 none): the first row of
// the best start; -1 when no shown row has a game row. (Every row it misses borrows a mesh, which the game's fill undoes each frame: a load each.)
inline int BestWindowStart(const int* gameRow, int n)
{
    int best = -1, most = 0;
    for (int i = 0; i < n; ++i)
    {
        if (gameRow[i] < 0)
            continue;
        int covered = 0;
        for (int j = 0; j < n; ++j)
            covered += gameRow[j] >= gameRow[i] && gameRow[j] < gameRow[i] + kMeshes;
        if (covered > most || (covered == most && gameRow[i] < best))
            best = gameRow[i], most = covered;
    }
    return best;
}
} // namespace screens
