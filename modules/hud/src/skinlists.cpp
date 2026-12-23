// The save lists under HUD 2: the rows that fit their panel (skinlists.h; facts docs\game\menus.md "The save lists' rows").
#include "skinlists.h"

#include "flexe.h"
#include "game/menu.h"
#include "hook.h"
#include "skin_rules.h"
#include "ui/ui.h"

#include <cmath>
#include <sstream>

namespace skinlists
{
namespace
{
// A column's box as the game made it and as this file trimmed it: a height that is not the trimmed one is the game's (a new list,
// or the game wrote it again), so nothing is assumed across windows.
struct Kept
{
    u32 list = 0;
    float gameHeight = 0, myHeight = 0;
    int fit = 0;
};
Kept g_kept[2];
int g_writes = 0;
std::string g_last = "none";

// ListBox fields (Freelancer-Decomp list_box.h): +0x88C the first row drawn, +0x89C the box's height, +0x8A8 the rows drawn.
// UIScroll (ui_scroll.h): +0x6C flags (bits 0-1: live, shown), +0x3C0 / +0x3C4 the range, +0x3C8 the value, +0x3CC the page,
// +0x428 the page its range command restores; slot 42 (vt+0xA8) command 0x38 sets the value, clamps and lays the bar out again.
template <typename T> bool Put(u32 addr, T v)
{
    __try
    {
        if (Mem<T>(addr) == v)
            return false;
        Mem<T>(addr) = v;
        ++g_writes;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
template <typename T> T Get(u32 addr, T def)
{
    __try
    {
        return Mem<T>(addr);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return def;
    }
}
bool BarValue(u32 bar, int value)
{
    typedef int(__thiscall * PropFn)(u32, u32, u32, u32);
    __try
    {
        reinterpret_cast<PropFn>((*reinterpret_cast<void***>(bar))[0xA8 / 4])(bar, 0x38, static_cast<u32>(value), 0);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

Kept* KeptFor(u32 list, float height)
{
    for (Kept& k : g_kept)
        if (k.list == list)
        {
            if (k.myHeight != height)
                k.gameHeight = height, k.myHeight = 0;
            return &k;
        }
    for (Kept& k : g_kept)
        if (!k.list)
        {
            k = {list, height, 0};
            return &k;
        }
    return nullptr;
}
bool Ours(const Kept& k, const menu::SaveLists& s) { return k.list && (k.list == s.names.list || k.list == s.dates.list); }

// The bar for `rows` of `count`: page = rows, range 0..count, the value inside it; shown with the list when the saves outnumber
// the rows (the game's own rule against its own count). The lists' first row follows the bar's value, as its move tells them (0x3E).
void Bar(const menu::SaveLists& s, int rows, bool show)
{
    const int count = s.names.count;
    if (!s.scroll)
        return;
    bool moved = Put<float>(s.scroll + 0x3CC, static_cast<float>(rows));
    moved |= Put<float>(s.scroll + 0x428, static_cast<float>(rows));
    if (count > rows)
    {
        moved |= Put<float>(s.scroll + 0x3C0, 0.0f);
        moved |= Put<float>(s.scroll + 0x3C4, static_cast<float>(count));
    }
    if (show)
    {
        const u8 flags = Get<u8>(s.scroll + 0x6C, 0), live = static_cast<u8>(Get<u8>(s.names.list + 0x6C, 3) & 3);
        Put<u8>(s.scroll + 0x6C, static_cast<u8>((flags & ~3) | live));
    }
    const float value = Get<float>(s.scroll + 0x3C8, 0.0f);
    const int want = std::min(static_cast<int>(value), skinrules::LastFirstRow(count, rows));
    if (moved || static_cast<int>(value) != want)
        BarValue(s.scroll, std::max(0, want));
    const int first = count > rows ? static_cast<int>(Get<float>(s.scroll + 0x3C8, 0.0f)) : 0;
    Put<int>(s.names.list + 0x88C, first);
    Put<int>(s.dates.list + 0x88C, first);
}

// ---- the dates' column (the maintainer, card 14, 21 Nov 2026; skinrules::FitDates). ListBox (Freelancer-Decomp list_box.*, Draw read at
// 0x5A2360): +0x60 its position (x = the left edge, where every row's text starts), +0x898 its width; the draw measures each row's
// text with the font +0x84 (vt+0x20: {w, h} in pixels) and cuts what passes the width projected at its depth. The hit test uses the
// same two fields, so a click on a date still selects its row.
// A column's place as the game made it and as this file moved it. Both windows make their lists anew at each open (in game 0x488970;
// the front list's address changed at every open, seen 21 Nov 2026), so a closed list's record is only forgotten, never written: a
// place is given back only while its window is open (HUD 2 leaving with the list open).
struct Moved
{
    u32 list = 0;
    bool moved = false;
    float gameX = 0, gameW = 0, myX = 0, myW = 0;
};
Moved g_moved[2]; // names, dates
struct Widest
{
    u32 list = 0, font = 0, hash = 0;
    int count = -1, linePx = 0, px = 0, gapPx = 0;
};
Widest g_widest;
std::string g_dates = "none";

typedef const wchar_t*(__thiscall* RowTextFn)(u32);
typedef void(__thiscall* MeasureFn)(u32, int*, const wchar_t*, int);
int MeasurePx(u32 font, const wchar_t* text)
{
    int wh[2] = {0, 0};
    __try
    {
        reinterpret_cast<MeasureFn>((*reinterpret_cast<void***>(font))[0x20 / 4])(font, wh, text, -1);
        return wh[0];
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}
const wchar_t* RowText(u32 list, int i)
{
    __try
    {
        const u32 row = Mem<u32>(list + 0x48C + 4 * i); // the row objects; vt+0x10 gives the text (Draw does the same)
        return row ? reinterpret_cast<RowTextFn>((*reinterpret_cast<void***>(row))[0x10 / 4])(row) : nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}
// The column's texts as one number, so they are measured again only when the game wrote others (a save, a delete, a refill).
bool TextsHash(u32 list, int count, u32& hash)
{
    hash = 2166136261u;
    __try
    {
        for (int i = 0; i < count; ++i)
        {
            const wchar_t* t = RowText(list, i);
            for (int j = 0; t && t[j] && j < 256; ++j)
                hash = (hash ^ static_cast<u32>(t[j])) * 16777619u;
            hash = (hash ^ 0xFFFFu) * 16777619u;
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
// The widest date in pixels with the column's own font, and a space's width (the gap the names end before the dates); false when
// anything could not be read (then the game's place stays).
bool WidestDate(const menu::SaveColumn& c, int& px, int& gapPx)
{
    const u32 font = Get<u32>(c.list + 0x84, 0u);
    const int count = std::min(std::max(c.count, 0), 256);
    u32 hash = 0;
    if (!font || !TextsHash(c.list, count, hash))
        return false;
    Widest& w = g_widest;
    // (the font object stays when the text size changes, its line height does not: seen 21 Nov 2026, 100 % -> 125 % measured stale)
    if (w.list != c.list || w.font != font || w.count != count || w.hash != hash || w.linePx != c.linePx)
    {
        int widest = 0;
        for (int i = 0; i < count; ++i)
            if (const wchar_t* t = RowText(c.list, i))
            {
                const int m = MeasurePx(font, t);
                if (m < 0)
                    return false;
                widest = std::max(widest, m);
            }
        const int gap = MeasurePx(font, L"0 0") - MeasurePx(font, L"00"); // (a space between two characters: no trimmed end)
        w = {c.list, font, hash, count, c.linePx, widest, std::max(gap, 0)};
    }
    px = w.px;
    gapPx = w.gapPx;
    return true;
}
// Pixels per unit of x at a column's depth, as ReadColumn projects its height (core\game\menu.cpp).
float PxPerUnit(u32 list)
{
    const float z = fabsf(Get<float>(list + 0x68, 0.0f));
    const float d = z < 0.001f ? -1.0f : -z;
    float x0, x1, y;
    if (!ui::Project(0, 0, d, x0, y) || !ui::Project(1, 0, d, x1, y))
        return 0;
    return fabsf(x1 - x0);
}
// The game's place back (only into the open window's list: a closed one is freed) and the record forgotten.
void Restore(Moved& m, bool open = false)
{
    if (m.moved && open && Get<float>(m.list + 0x60, 0.0f) == m.myX && Get<float>(m.list + 0x898, 0.0f) == m.myW)
    {
        Put<float>(m.list + 0x60, m.gameX);
        Put<float>(m.list + 0x898, m.gameW);
    }
    m = {};
}
// The column's place this frame: what stands there is the game's unless it is what this file wrote.
void Take(Moved& m, const menu::SaveColumn& c)
{
    if (m.list != c.list)
        m = {}, m.list = c.list;
    const float x = Get<float>(c.list + 0x60, 0.0f), w = Get<float>(c.list + 0x898, 0.0f);
    if (!m.moved || x != m.myX || w != m.myW)
        m.gameX = x, m.gameW = w, m.moved = false;
}
void Place(Moved& m, float x, float w)
{
    if (x == m.gameX && w == m.gameW)
    {
        if (m.moved)
            Put<float>(m.list + 0x60, m.gameX), Put<float>(m.list + 0x898, m.gameW);
        m.moved = false;
        return;
    }
    Put<float>(m.list + 0x60, x);
    Put<float>(m.list + 0x898, w);
    m.myX = x, m.myW = w, m.moved = true;
}
void Dates(const menu::SaveLists& s)
{
    Take(g_moved[0], s.names);
    Take(g_moved[1], s.dates);
    Moved& names = g_moved[0];
    Moved& dates = g_moved[1];
    int needPx = 0, gapPx = 0;
    const float ppu = PxPerUnit(s.dates.list);
    if (!(ppu > 0) || !WidestDate(s.dates, needPx, gapPx)) // (unread: the game's place)
    {
        Place(names, names.gameX, names.gameW);
        Place(dates, dates.gameX, dates.gameW);
        g_dates = "unread";
        return;
    }
    // (+1 px: the draw floors the box's width before it compares)
    const skinrules::DateColumns r =
        skinrules::FitDates(names.gameX, names.gameW, dates.gameX, dates.gameW, (needPx + 1) / ppu, gapPx / ppu);
    Place(names, names.gameX, r.namesW);
    Place(dates, r.datesX, r.datesW);
    std::ostringstream o;
    o << "need " << needPx << " box " << static_cast<int>(dates.gameW * ppu) << (dates.moved ? " moved " : " game's ")
      << static_cast<int>(r.datesW * ppu) << " names " << static_cast<int>(r.namesW * ppu) << " gap " << gapPx;
    g_dates = o.str();
}

// ---- the names' column (the maintainer, 21 Nov 2026: "End with \"...\""; skinrules::CutName). A name its box cuts gets the row text
// "<its start>..." while HUD 2 shows the list. Only the drawn row changes: the game keeps each save's name in its own records
// (NN_LoadSave's entries, the front page's CHARACTER_IDs) and reads a row's text in nothing but the draw and the click, whose text
// both windows' handlers ignore (they take the row's index; Freelancer.exe 0x486CA0 cases 0xF001 / 0xF002, 0x56C360; facts
// docs\game\menus.md "The save lists' rows"). The row sets its text with its own setter (vt+0x14, which copies it) as the list's
// SetItemText (0x5A1EB0) does. The game's text goes back when HUD 2 leaves the open list, or the name fits again; a row the game
// wrote anew (a refill after a save or a delete) is the game's and is cut again from its new text.
typedef void(__thiscall* SetTextFn)(u32, const wchar_t*);
bool SetRowText(u32 list, int i, const wchar_t* text)
{
    __try
    {
        const u32 row = Mem<u32>(list + 0x48C + 4 * i);
        if (!row || !exe::VtListRow.is(Mem<u32>(row)))
            return false;
        reinterpret_cast<SetTextFn>((*reinterpret_cast<void***>(row))[0x14 / 4])(row, text);
        ++g_writes;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
struct NameRow
{
    std::wstring game, mine; // the game's text; what this file wrote ("" = the row shows the game's)
    bool fresh = true;       // to cut again (new text, new room)
};
struct Names
{
    u32 list = 0, font = 0;
    int linePx = 0, gapPx = -1, boxPx = 0, roomPx = 0, cut = 0;
    std::vector<NameRow> rows;
};
Names g_names;
std::string g_cuts = "none";

// The rows' texts back as the game wrote them, where they still show this file's (only into the open window's list: a closed one is
// freed), and the record forgotten.
void RestoreNames(bool open)
{
    if (open)
        for (size_t i = 0; i < g_names.rows.size(); ++i)
        {
            const NameRow& r = g_names.rows[i];
            const wchar_t* t = r.mine.empty() ? nullptr : RowText(g_names.list, static_cast<int>(i));
            if (t && r.mine == t)
                SetRowText(g_names.list, static_cast<int>(i), r.game.c_str());
        }
    g_names = {};
    g_cuts = "none";
}
// The names' room this frame: the box as the game's draw compares it (floor of its projected width), and where a "..." ends: a
// space before the dates' column (as FitDates leaves it when the dates moved; where they kept the game's place, the names' box
// meets them), less a pixel for the projection's rounding.
void CutNames(const menu::SaveLists& s)
{
    const u32 list = s.names.list;
    if (g_names.list != list)
        g_names = {}, g_names.list = list;
    Names& n = g_names;
    const u32 font = Get<u32>(list + 0x84, 0u);
    const float ppu = PxPerUnit(list);
    const float x = Get<float>(list + 0x60, 0.0f), w = Get<float>(list + 0x898, 0.0f), datesX = Get<float>(s.dates.list + 0x60, 0.0f);
    // (a space's width: measured again with the font or its line height, which changes with the text size while the font stays)
    const int gap = !font ? -1 : font == n.font && s.names.linePx == n.linePx ? n.gapPx : MeasurePx(font, L"0 0") - MeasurePx(font, L"00");
    if (!font || !(ppu > 0) || !(w > 0) || gap < 0 || !(datesX > x)) // (unread: the game's texts)
    {
        RestoreNames(true);
        g_names.list = list;
        g_cuts = "unread";
        return;
    }
    const int boxPx = static_cast<int>(w * ppu);
    const int roomPx = std::min(boxPx, static_cast<int>((datesX - x) * ppu) - gap) - 1;
    const bool again = n.font != font || n.linePx != s.names.linePx || n.boxPx != boxPx || n.roomPx != roomPx;
    n.font = font, n.linePx = s.names.linePx, n.gapPx = gap, n.boxPx = boxPx, n.roomPx = roomPx;
    const int count = std::min(std::max(s.names.count, 0), 256);
    n.rows.resize(static_cast<size_t>(count));
    auto width = [font](const std::wstring& t) { return MeasurePx(font, t.c_str()); };
    for (int i = 0; i < count; ++i)
    {
        NameRow& r = n.rows[static_cast<size_t>(i)];
        const wchar_t* t = RowText(list, i);
        if (!t)
            continue;
        if (r.mine.empty() ? r.game != t : r.mine != t) // the game wrote this row anew: its text
            r.game = t, r.mine.clear(), r.fresh = true;
        if (!r.fresh && !again)
            continue;
        r.fresh = false;
        const std::wstring cut = skinrules::CutName(r.game, boxPx, roomPx, width);
        if (cut == r.mine)
            continue;
        if (SetRowText(list, i, cut.empty() ? r.game.c_str() : cut.c_str()))
            r.mine = cut;
    }
    n.cut = 0;
    for (const NameRow& r : n.rows)
        n.cut += r.mine.empty() ? 0 : 1;
    std::ostringstream o;
    o << "cut " << n.cut << " of " << count << " box " << boxPx << " room " << roomPx;
    g_cuts = o.str();
}
} // namespace

void Frame(bool on)
{
    menu::SaveLists s;
    if (!on || !menu::OpenSaveLists(s))
    {
        if (g_names.list) // the names' texts back into a list still open (the skin off with it up); a closed one is only forgotten
        {
            menu::SaveLists open;
            RestoreNames(!on && menu::OpenSaveLists(open) && open.names.list == g_names.list);
        }
        g_kept[0] = g_kept[1] = {};
        Restore(g_moved[0]);
        Restore(g_moved[1]);
        g_widest = {}; // (measured again at the next open)
        g_last = "none";
        g_dates = "none";
        return;
    }
    for (Kept& kept : g_kept) // another window's columns: forgotten
        if (!Ours(kept, s))
            kept = {};
    Kept* k[2] = {KeptFor(s.names.list, s.names.height), KeptFor(s.dates.list, s.dates.height)};
    const menu::SaveColumn* c[2] = {&s.names, &s.dates};
    int fit = s.gameRows;
    float room[2] = {};
    for (int i = 0; i < 2; ++i)
    {
        if (!k[i] || !(c[i]->height > 0))
            return;
        // the game's box in pixels (the trimmed one scales back), the panel's room the smaller of it and the bar
        const float box = c[i]->boxPx * k[i]->gameHeight / c[i]->height;
        room[i] = s.scrollPx > 0 ? std::min(box, s.scrollPx) : box;
        fit = std::min(fit, skinrules::RowsThatFit(room[i], c[i]->linePx, s.gameRows));
    }
    for (int i = 0; i < 2; ++i)
    {
        Put<int>(c[i]->list + 0x8A8, fit);
        // the box trimmed to the rows drawn, so the hover (rows of the line height inside the box) reaches no row below them
        // (once per fit: the box read back through the projection differs in its last bits frame to frame)
        if (k[i]->myHeight > 0 && k[i]->fit == fit)
            continue;
        const float box = c[i]->boxPx * k[i]->gameHeight / c[i]->height;
        const float h = fit * c[i]->linePx < box ? k[i]->gameHeight * (fit * c[i]->linePx) / box : k[i]->gameHeight;
        k[i]->myHeight = h;
        k[i]->fit = fit;
        Put<float>(c[i]->list + 0x89C, h);
    }
    Dates(s);
    CutNames(s); // (after the dates: the names' box as they left it)
    if (s.names.count > fit)
        Bar(s, fit, true);
    else // every save drawn: from the first (the game's bar stays as it made it, hidden)
    {
        Put<int>(s.names.list + 0x88C, 0);
        Put<int>(s.dates.list + 0x88C, 0);
    }
    std::ostringstream o;
    o << (s.front ? "front" : "game") << " fit " << fit << " of " << s.gameRows << " saves " << s.names.count << " room " << room[0];
    g_last = o.str();
}

void GiveBack()
{
    menu::SaveLists s;
    const bool open = menu::OpenSaveLists(s);
    for (Moved& m : g_moved) // the dates' and names' places
        Restore(m, open && m.list && (m.list == s.names.list || m.list == s.dates.list));
    RestoreNames(open && g_names.list && g_names.list == s.names.list);
    g_widest = {};
    g_dates = "none";
    if (open)
    {
        for (const Kept& k : g_kept)
            if (Ours(k, s) && k.myHeight > 0 && Get<float>(k.list + 0x89C, 0.0f) == k.myHeight)
            {
                Put<float>(k.list + 0x89C, k.gameHeight);
                Put<int>(k.list + 0x8A8, s.gameRows);
            }
        if (g_kept[0].list)
        {
            Bar(s, s.gameRows, false);
            if (s.scroll && s.names.count <= s.gameRows) // the game's own rule: no bar for saves that fit its rows
                Put<u8>(s.scroll + 0x6C, static_cast<u8>(Get<u8>(s.scroll + 0x6C, 0) & ~3));
        }
    }
    g_kept[0] = g_kept[1] = {};
    g_last = "given back";
}

std::string Status()
{
    std::ostringstream o;
    o << "skinlists " << g_last << " dates " << g_dates << " names " << g_cuts << " writes " << g_writes;
    return o.str();
}
} // namespace skinlists
