// FLvibed - the one options screen as the window kit's description (modules\hud\src\h2\h2_window.h; the maintainer, 19 and 20 Dec 2026, OW 2281
// "Name over its tabs", 2368 one options menu): where it is, the strip of all its tabs - the game's, another mod's, FLvibed's, each group's
// name over them -, the open tab's settings a line each, under them the one in hand in full, the prompt line, and the question that stands
// over it all (the one question box's: h2_askfill.h). What is shown and what a press does: h2_menus_options.cpp. Pure: no game include.
#pragma once
#include "../../h2_askfill.h"
#include "../../h2_menufill.h"
#include "ui/glyphs.h"

#include <cmath>
#include <string>
#include <vector>

namespace optfill
{
constexpr const char *kStripId = "menu.tabs", *kBoxId = "menu.box"; // (the page, the place and the lane: h2_menufill.h's)
// the panel, in the words of the face in use (h2_window.h THE SIZING RULE): one size for every tab, so none of them moves it
constexpr float kChars = 92, kBriefChars = 58; // (a page of a few rows)
constexpr int kRows = 24, kFewest = 5, kHelpLines = 3;
constexpr int kSampleAt = 3; // the free pane of a sample (h2_window.h kPaneFree; its kPartView's `at`: a number no card of the page has)

struct Tab
{
    std::wstring word, over; // its own, its group's
    int group = 0;
};
struct Item
{
    std::string id;
    std::wstring name, sub; // `sub`: a word after its name; "*": it takes a restart
    bool head = false, off = false, changed = false;
    bool resets = false; // (a changed one) it can be put back to its default, it alone
    int form = h2::kSetWords;
    std::wstring value;
    float share = 0;
    // ---- a command's keys in place of a value
    bool keys = false;
    std::wstring key[2];
    int cell = -1; // the one in hand
    // ---- said under the list while it is in hand
    std::wstring all, help; // every value it can have; what it does
    std::wstring mod;       // whose it is, where that is not the tab's own: at a heading's right end and beside the values
};
// what stands beside a bar whose screen says no number: where it is, a percentage only where the bar itself goes from 0 to 100
inline std::wstring BarSays(float at, float lo, float top)
{
    return std::to_wstring(lroundf(at)) + (lo == 0 && top == 100 ? L"%" : L"");
}
struct Act : h2menufill::Act
{
    int glyph = -1; // a button of the pad that is none of h2menufill::Button's (its key's name: `key`)
    bool ofRow = false; // it is about the row in hand (h2_window.h WinAct::ofRow)
};
struct Screen
{
    std::wstring title, note;
    std::vector<Tab> tabs;
    int on = 0;
    std::vector<Item> items;
    int focus = -1;
    float scroll = -1;
    std::wstring empty;             // with no items: what stands in their place
    std::vector<h2::WinPara> paras; // ... or long words (the credits), read from the line `first` on
    int first = 0;
    std::wstring said;              // a word of the screen's own under the list ("* Needs a restart.")
    std::vector<Act> acts;
    std::wstring always;           // said under the words of the one in hand, whichever it is (a warning)
    bool brief = false;            // a page of a few rows: as high as they are
    float sample = 0;              // the room left free for a sample of what the page sets (kSampleAt), a share of the screen's height: over
    float sampleLeast = 0;         // ... the words of the one in hand, under them on a brief page. Its least where the screen is low; 0: it keeps it
    bool asks = false;
    h2askfill::Question question;
};
struct Drawn
{
    std::vector<h2::Window> windows;
    int strip = 0, page = 0, lane = 0, box = -1; // which of them
};

inline h2::Binding KeyOf(const std::wstring& name)
{
    h2::Binding k;
    k.glyph.SetNone(), k.key.Set(name);
    return k;
}
inline h2::Binding Glyph(glyphs::Id b)
{
    h2::Binding k;
    k.glyph.Set(static_cast<int>(b)), k.key.SetNone();
    return k;
}
inline h2::WinRow RowOf(const Item& i)
{
    h2::WinRow o;
    o.id = i.id, o.name.s = i.name, o.head = i.head;
    if (i.head)
        return o.sub = {i.mod, h2::kToneQuiet}, o;
    o.sub = {i.sub, h2::kToneQuiet};
    o.marks = (i.changed ? h2::kMarkChanged : 0) | (i.resets ? h2::kMarkResets : 0) | (i.off ? h2::kMarkLocked : 0);
    h2::WinCell c;
    if (i.keys)
    {
        c.kind = h2::kCellKeys, c.most = 2, c.lit = i.cell;
        for (const std::wstring& k : i.key)
            if (!k.empty())
                c.keys.push_back({KeyOf(k), L""});
    }
    else
        c.kind = h2::kCellSet, c.caret = i.form, c.text.s = i.value, c.share = i.share;
    o.cells.push_back(c);
    return o;
}
inline Drawn Describe(const Screen& s, const h2menufill::Marks& k, const h2askfill::Marks& ask, int own)
{
    Drawn d;
    const auto corner = [](const char* id, float ax, float ay, int frame) {
        h2::Window w;
        w.id = id, w.ax = ax, w.ay = ay, w.frame = frame;
        return w;
    };
    h2::Window place = corner(h2menufill::kPlaceId, 0, 0, h2::kFrameWindow);
    place.title.s = s.title, place.note = {s.note, h2::kToneQuiet};
    d.windows.push_back(place);

    h2::Window strip = corner(kStripId, 0.5f, 0, h2::kFrameWindow);
    strip.under = h2menufill::kPlaceId;
    strip.prev = k.pad ? Glyph(glyphs::LB) : KeyOf(L"Q"), strip.next = k.pad ? Glyph(glyphs::RB) : KeyOf(L"E");
    for (size_t i = 0; i < s.tabs.size(); ++i)
    {
        h2::WinTab t;
        t.id = std::to_string(i), t.word = s.tabs[i].word, t.over = s.tabs[i].over, t.group = s.tabs[i].group, t.on = static_cast<int>(i) == s.on;
        strip.tabs.push_back(t);
    }
    d.strip = static_cast<int>(d.windows.size());
    if (!s.tabs.empty())
        d.windows.push_back(strip);

    h2::Window page = corner(h2menufill::kId, 0.5f, 0, h2::kFramePanes);
    page.dim = true, page.shows = std::to_string(s.on); // (each tab a page of its own)
    if (s.brief)
        page.ay = s.sample > 0 ? 1.0f : 0.5f; // (in the middle, clear of the game's name over the main menu; with a sample's room under it at the foot, for that)
    else
        page.under = s.tabs.empty() ? h2menufill::kPlaceId : kStripId;
    h2::WinPane q;
    if (s.paras.empty())
    {
        h2::WinList l;
        l.id = "settings", l.slim = true, l.focus = s.focus, l.scroll = s.scroll, l.empty = s.empty;
        for (const Item& i : s.items)
            l.rows.push_back(RowOf(i));
        if (!s.said.empty())
            l.foot = {s.said, h2::kToneWord};
        page.lists.push_back(l);
        const float chars = s.brief ? kBriefChars : kChars;
        q.kind = h2::kPaneList, q.chars = chars, q.lines = s.brief ? static_cast<int>(s.items.size()) : kRows, q.fewest = std::min(q.lines, kFewest), q.feet = 1;
        page.panes.push_back(q);
        h2::WinPane free;
        free.kind = h2::kPaneFree, free.at = kSampleAt, free.ofH = s.sample, free.ofLeast = s.sampleLeast, free.dims = true;
        if (s.sample > 0 && !s.brief)
            page.panes.push_back(free);
        h2::WinCard c; // (the one in hand in full)
        if (s.focus >= 0 && s.focus < static_cast<int>(s.items.size()) && !s.items[static_cast<size_t>(s.focus)].head)
        {
            const Item& i = s.items[static_cast<size_t>(s.focus)];
            c.name.s = i.name, c.kind = {i.all, h2::kToneQuiet}, c.from = {i.mod, h2::kToneQuiet}, c.paras = h2::PlainParas(i.help);
        }
        for (const h2::WinPara& p : h2::PlainParas(s.always.empty() ? L"" : L"\n" + s.always)) // (a line clear over it)
            c.paras.push_back(p);
        page.cards.push_back(c);
        q = {}, q.kind = h2::kPaneCard, q.by = h2::kByText, q.chars = chars, q.lines = kHelpLines + (s.always.empty() ? 0 : kHelpLines + 1), q.fewest = s.always.empty() ? 2 : q.lines;
        page.panes.push_back(q);
        if (s.sample > 0 && s.brief)
            page.panes.push_back(free);
    }
    else
    {
        h2::WinCard c;
        c.paras = s.paras, c.first = s.first;
        page.cards.push_back(c);
        q.kind = h2::kPaneCard, q.by = h2::kByText, q.chars = kChars, q.lines = kRows + kHelpLines, q.fewest = kFewest;
        page.panes.push_back(q);
    }
    d.page = static_cast<int>(d.windows.size()), d.windows.push_back(page);

    h2::Window lane = corner(h2menufill::kLaneId, 1, 1, h2::kFrameNone);
    for (const Act& a : s.acts)
    {
        h2::WinAct o;
        o.id = a.id, o.word = a.word, o.ofRow = a.ofRow;
        const std::wstring& key = a.glyph >= 0 ? a.key : k.key[a.button];
        if (k.pad)
            o.key.glyph.Set(a.glyph >= 0 ? a.glyph : k.glyph[a.button]), o.key.key.SetNone();
        else if (o.key.glyph.SetNone(); !key.empty())
            o.key.key.Set(key);
        else
            o.key.key.SetNone();
        lane.acts.push_back(o);
    }
    d.lane = static_cast<int>(d.windows.size()), d.windows.push_back(lane);
    if (s.asks)
    {
        h2askfill::Question ours = s.question;
        h2askfill::Keys(ours, ask);
        d.box = static_cast<int>(d.windows.size());
        d.windows.push_back(h2askfill::Describe(ours, own + d.box));
        d.windows.back().id = kBoxId;
    }
    return d;
}
} // namespace optfill
