// FLvibed - a window of the game's or another mod's with no page of ours, told as the window kit's description (modules\hud\src\h2\h2_window.h)
// from its own controls alone. No window has code of its own here, and moving in one presses nothing: every button is an act, given by the player's
// own press, but in a window of the game's list class (Sort's `list`: h2_menus_caught.cpp ListClass), whose rows and pictures only choose what it
// shows. Its close button closes it, its rich text is the card; one without a list is a box of words and acts, as every question is. A part that
// takes no press and says nothing we can read is left out and named (Read::left). No page of ours (Sort false): a window that no button of its own
// leads out of, and one with a press nobody but the mouse can give. What a press does: h2_menus_caught.cpp. Pure: no game include;
// tests\unit\caught_fill_test.cpp.
#pragma once
#include "../../h2/h2_model.h"
#include "../../h2_dockfill_shared.h" // (HealthCell)

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace caughtfill
{
constexpr const char* kPageId = "menu.caught"; // (h2_menufill.h kId: every window of the menus' driver starts so)
enum Class : int
{
    kWords = 0,
    kIconButton, // (a toggle too)
    kTextButton,
    kImage,
    kRich,
    kScroll,
    kBar,     // how much of a thing there is: its `share`
    kPassive, // shown, takes no press, and nothing here can say it
    kPress    // takes a press that is none of the buttons' above: a field to type in, a view to turn, a control of a mod's own
};
struct Control // one of the window's, as the window shows it now; px
{
    int cls = kPassive;
    unsigned ctl = 0;
    std::string name;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // (words: from the point they start at)
    std::wstring word;                    // what it says; a button's: its hint
    std::wstring called;                  // its own name as words, where nothing else says what it is
    std::string picture;
    bool lit = false;    // the game shows it as the one that is on
    int out = 0;         // (a button's) it leads out of the window (core\ui\wayout.h Rank); the highest one is the way
    bool inRich = false; // (a scroll bar's) the rich text's own
    float share = -1;    // (a bar's) 0 .. 1
    float X() const { return (x0 + x1) / 2; }
    float Y() const { return (y0 + y1) / 2; }
    float W() const { return x1 - x0; }
    // its middle stands on `b` (a button, a row), or it starts there: words whose box is wider than they are
    template <class B> bool On(const B& b, bool start = false) const
    {
        const float x = start ? x0 : X(), y = start ? y0 : Y();
        return x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1;
    }
};
struct Tab
{
    unsigned ctl = 0;
    std::wstring word;
    std::string icon;
    bool on = false;
    int count = -1; // how many things it lists; under 0 not known
};
struct Act
{
    unsigned ctl = 0;
    std::wstring word;
};
struct Row
{
    unsigned ctl = 0; // its press: the widest of its buttons
    std::wstring name;
    std::vector<std::wstring> cells; // the other words on it, left to right
    std::string picture;
    float share = -1;      // its bar's
    std::vector<Act> acts; // the other presses that stand on it
    bool on = false;
};
struct Read
{
    bool list = false; // of the game's list class: its rows and tabs are there, and choosing one only shows it
    unsigned close = 0, rich = 0, scroll = 0;
    std::wstring title, cardName, foot, closeWord;
    std::vector<std::wstring> lines; // the words of a window without a list, top to bottom
    std::vector<Tab> tabs;
    std::vector<Row> rows;
    std::vector<Act> acts;
    std::vector<std::string> left; // what it shows and we do not say
    bool Lists() const { return list; }
};

// The game numbers a list's rows (ItemButton1, ItemView01, MissionVendorSummaryBox3)
inline bool Numbered(const std::string& name) { return !name.empty() && name.back() >= '0' && name.back() <= '9'; }

// The window's parts by what they are and where they stand; `called`: the window's own name as words, its title where it shows none; `list`: it is of
// the game's list class. False (`why`): nothing of it leads out of it, or a part of it takes a press that we cannot give: it stays its own
inline bool Sort(const std::vector<Control>& all, const std::wstring& called, bool list, Read& out, std::string& why)
{
    out = Read(), out.list = list;
    int best = 0;
    for (const Control& c : all)
        if ((c.cls == kIconButton || c.cls == kTextButton) && c.out > best)
            best = c.out, out.close = c.ctl;
    if (!out.close)
        return why = "no button of it leads out of it", false;
    struct Line
    {
        float x0, y0, x1, y1;
        std::vector<const Control*> buttons, words;
        const Control *image = nullptr, *bar = nullptr;
        std::vector<Act> acts;
    };
    const auto reads = [](const Control* a, const Control* b) { return a->y0 != b->y0 ? a->y0 < b->y0 : a->x0 < b->x0; }; // (as words are read)
    std::vector<Line> lines;
    std::vector<const Control*> free, buttons; // (words on no row; the presses that are no row's own)
    const auto lineOf = [&](const Control& c) {
        const auto by = [&](bool start) { return std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return c.On(l, start); }); };
        const auto mid = by(false);
        return mid == lines.end() && c.cls == kWords ? by(true) : mid;
    };
    for (const Control& c : all)
        switch (c.cls)
        {
        case kPress: return why = "a part of it takes a press we cannot give: " + c.name, false;
        case kIconButton:
        case kTextButton:
            if (c.ctl == out.close)
                break;
            if (!list || c.cls == kIconButton || !Numbered(c.name))
                buttons.push_back(&c);
            else if (const auto same = std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return c.Y() > l.y0 && c.Y() < l.y1; }); same == lines.end())
                lines.push_back({c.x0, c.y0, c.x1, c.y1, {&c}, {}});
            else
            {
                same->x0 = std::min(same->x0, c.x0), same->x1 = std::max(same->x1, c.x1);
                same->y0 = std::min(same->y0, c.y0), same->y1 = std::max(same->y1, c.y1);
                same->buttons.push_back(&c);
            }
            break;
        case kRich: out.rich = out.rich ? out.rich : c.ctl; break;
        case kScroll:
            if (c.inRich)
                break;
            if (!list) // (a slider: how many, how loud)
                return why = "a slider of it takes a press we cannot give: " + c.name, false;
            out.scroll = c.ctl;
            break;
        default: break;
        }
    std::vector<const Control*> taken; // (words that name a button)
    const auto wordsOn = [&](const Control& b) {
        std::wstring said;
        const auto presses = [](const Control& o) { return o.cls == kIconButton || o.cls == kTextButton; };
        for (const Control& c : all)
            if (c.cls == kWords && !c.word.empty() && (c.On(b) || (c.On(b, true) && std::none_of(all.begin(), all.end(), [&](const Control& o) { return presses(o) && c.On(o); }))))
                said += (said.empty() ? L"" : L" ") + c.word, taken.push_back(&c);
        return said;
    };
    for (const Control& c : all)
        if (c.ctl == out.close)
            out.closeWord = wordsOn(c);
    std::vector<const Control*> bare;  // (buttons that show a picture and no word)
    std::vector<std::pair<const Control*, Act>> acts;
    for (const Control* b : buttons)
    {
        Act a;
        a.ctl = b->ctl, a.word = wordsOn(*b);
        const bool said = !a.word.empty();
        if (!said)
            a.word = !b->word.empty() ? b->word : b->called;
        if (const auto on = lineOf(*b); on != lines.end())
            on->acts.push_back(a);
        else if (list && !said && !b->picture.empty())
            bare.push_back(b);
        else
            acts.push_back({b, a});
    }
    for (const Control* b : bare) // (one of a list's row of pictures shows a part of it; one that stands alone does something)
        if (std::any_of(bare.begin(), bare.end(), [&](const Control* o) { return o != b && std::fabs(o->Y() - b->Y()) <= (b->y1 - b->y0) / 2; }))
            out.tabs.push_back({b->ctl, !b->word.empty() ? b->word : b->called, b->picture, b->lit});
        else
            acts.push_back({b, {b->ctl, !b->word.empty() ? b->word : b->called}});
    std::stable_sort(acts.begin(), acts.end(), [](const auto& a, const auto& b) { return std::fabs(a.first->Y() - b.first->Y()) > (a.first->y1 - a.first->y0) / 2 ? a.first->Y() < b.first->Y() : a.first->X() < b.first->X(); });
    for (const auto& a : acts)
        out.acts.push_back(a.second);
    for (const Control& c : all)
    {
        const auto on = lineOf(c);
        if (c.cls == kImage && on != lines.end() && !c.picture.empty())
            on->image = &c;
        else if (c.cls == kBar && on != lines.end() && c.share >= 0)
            on->bar = &c;
        else if (c.cls == kPassive || c.cls == kBar)
            out.left.push_back(c.name);
        else if (c.cls == kWords && !c.word.empty() && std::find(taken.begin(), taken.end(), &c) == taken.end())
            on == lines.end() ? free.push_back(&c) : on->words.push_back(&c);
    }
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.y0 < b.y0; });
    for (Line& l : lines)
    {
        Row r;
        if (l.words.empty()) // (never nothing: a row that can be pressed is a row that is seen)
            r.name = !l.buttons.front()->word.empty() ? l.buttons.front()->word : L"UNKNOWN", out.left.push_back(l.buttons.front()->name);
        else
        {
            const auto first = std::min_element(l.words.begin(), l.words.end(), reads);
            r.name = (*first)->word; // (the words at its top)
            l.words.erase(first);
        }
        std::sort(l.words.begin(), l.words.end(), [](const Control* a, const Control* b) { return a->x0 < b->x0; });
        for (const Control* w : l.words)
            r.cells.push_back(w->word);
        r.ctl = (*std::max_element(l.buttons.begin(), l.buttons.end(), [](const Control* a, const Control* b) { return a->W() < b->W(); }))->ctl;
        r.on = std::any_of(l.buttons.begin(), l.buttons.end(), [](const Control* b) { return b->lit; });
        r.picture = l.image ? l.image->picture : "", r.share = l.bar ? l.bar->share : -1, r.acts = std::move(l.acts);
        out.rows.push_back(std::move(r));
    }
    // the words on no row: the topmost is the window's title; of one with a list the next is the rich text's name (its own box is laid out only
    // as the game draws it) and the rest a line under the list, of any other each a line of its words
    std::sort(free.begin(), free.end(), reads);
    for (const Control* w : free)
        if (out.title.empty())
            out.title = w->word;
        else if (!out.Lists())
            out.lines.push_back(w->word);
        else if (out.rich && out.cardName.empty())
            out.cardName = w->word;
        else
            out.foot += (out.foot.empty() ? L"" : L"   ") + w->word;
    if (out.title.empty())
        out.title = called;
    return true;
}

struct Page
{
    Read read;
    int most = 0;       // (a list's) the most rows any of its tabs has, as many as it shows at once at most: its height, whichever is open; 0 not known
    int pointed = -1;   // the tab under the mouse: its word is said
    float under = 0, over = 0; // (over a flight, px) the foot of what stands over its place, the target's card, and the head of what stands under it, the weapons
    std::vector<int> pics; // (each row's: h2_pictures.h)
    std::vector<h2::WinPara> paras;
    int focus = -1, first = 0; // the row in hand; the line at the top of the card's words
    int above = 0, below = 0;  // rows the game's list has over and under those it shows
    int top = -1;              // of those it shows, the one at our panel's top where that has room for fewer; -1: it follows the hand
    int act = 0;               // of more acts than there are buttons: the one in hand
    bool acts = false;         // (a list's) the hand is on them, under its last row
    bool blind = false;        // the window stands and none of it can be read
    bool room = false;         // docked: a pop-up over the room's page, whose presses are all its own
};
constexpr int kGives = 2, kPlatesMost = 6; // (the pad's buttons for its acts; more of them than so many stand as a list)
struct Keys // what each press stands on, for the device in use; none: only a click gives it
{
    h2::Binding prev, next, close, more;
    h2::Binding give[kGives]; // an act's, from the first on
    bool pad = false;
};

// Where the trade between two players stands (trade_fill.h), for the same reasons: the ship and its arch stay seen, the chat and the target's
// card keep their places
constexpr float kChars = 34, kCardChars = 37, kAcross = 1, kDown = 0.42f;
constexpr int kRows = 5, kFewest = 2, kCardLines = 4, kRowsBeside = 3, kLinesBeside = 2; // (... beside a flight: what stands whole between the target's card and the weapons, so no panel widens for a line that has no room)
constexpr const wchar_t* kBlindWords = L"This window cannot be read.";

// The window's acts now: its own, then those of the row in hand
inline std::vector<Act> ActsOf(const Page& p)
{
    std::vector<Act> out = p.read.acts;
    if (p.focus >= 0 && p.focus < static_cast<int>(p.read.rows.size()))
        for (const Act& a : p.read.rows[static_cast<size_t>(p.focus)].acts)
            out.push_back(a);
    return out;
}
// The act a pad's button gives (0 A, 1 Y); -1 none. More of them than buttons: A gives the one in hand; over a list the first two are A's and Y's
// until the hand comes down to them
inline bool HandOnActs(const Page& p) { return static_cast<int>(ActsOf(p).size()) > kGives && (p.acts || !p.read.list); }
inline int Given(const Page& p, int button)
{
    const int n = static_cast<int>(ActsOf(p).size());
    return HandOnActs(p) ? button == 0 ? std::clamp(p.act, 0, n - 1) : -1 : button < std::min(n, kGives) ? button : -1;
}
// The D-pad's step, pressing nothing: `down` and `right` the ways, each 0 or one step. What is left for the list - its row, its tab - comes back;
// (0, 0): the hand moved along the acts, or nowhere
struct Way
{
    int down = 0, right = 0;
};
inline Way Step(Page& p, Way w)
{
    const int n = static_cast<int>(ActsOf(p).size()), rows = static_cast<int>(p.read.rows.size());
    const auto along = [&](int by) { p.act = std::clamp(p.act + by, 0, std::max(0, n - 1)); };
    if (!p.read.list)
        return along(w.right ? w.right : w.down), Way();
    if (!p.acts)
    {
        const bool foot = !rows || (p.below == 0 && p.focus >= rows - 1);
        if (w.down > 0 && foot && n > kGives)
            return p.acts = true, p.act = 0, Way();
        return w;
    }
    if (n <= kGives) // (another row in hand, with fewer)
        return p.acts = false, w;
    if (w.down < 0)
        return p.acts = false, Way();
    return along(w.right ? w.right : w.down), Way();
}

inline h2::Window Describe(const Page& p, const Keys& k, int own = 0)
{
    h2::Window w;
    w.id = kPageId;
    p.room ? void(w.top = true) : void((w.ax = kAcross, w.ay = kDown, w.live = w.solid = true));
    const auto pane = [&](int kind) {
        h2::WinPane q;
        q.kind = kind, w.panes.push_back(q);
    };
    const bool lists = p.read.Lists() && !p.blind;
    const std::vector<Act> acts = p.blind ? std::vector<Act>() : ActsOf(p);
    const bool many = !lists && static_cast<int>(acts.size()) > kPlatesMost; // (too many for plates: a row each, moving the hand presses none)
    bool card = false;
    if (lists)
    {
        // (over a flight at the right, under the target's card, one panel under another and no wider than a row: the middle, where the player aims, is
        // the flight's - OW 1172, 1988)
        w.frame = h2::kFramePanes;
        if (!p.room)
            w.ay = 0, w.below = p.under, w.above = p.over;
        h2::WinList l;
        l.id = "rows", l.title.s = p.read.title, l.empty = L"NOTHING", l.focus = p.focus, l.scroll = static_cast<float>(p.top);
        // (its tabs their pictures alone, as the game's: what is open, or under the pointer, is named at the head's right end)
        const bool pictures = std::none_of(p.read.tabs.begin(), p.read.tabs.end(), [](const Tab& t) { return t.icon.empty(); });
        std::wstring open;
        for (size_t i = 0; i < p.read.tabs.size(); ++i)
        {
            const Tab& t = p.read.tabs[i];
            h2::WinTab tab;
            tab.id = std::to_string(i), tab.word = pictures ? std::wstring() : t.word, tab.icon = t.icon, tab.on = t.on, tab.empty = t.count == 0;
            l.tabs.push_back(tab);
            if (pictures && (static_cast<int>(i) == p.pointed || (t.on && open.empty() && p.pointed < 0)))
                open = t.word;
        }
        if (l.tabs.size() > 1)
            l.prev = k.prev, l.next = k.next;
        for (size_t i = 0; i < p.read.rows.size(); ++i)
        {
            const Row& r = p.read.rows[i];
            h2::WinRow row;
            row.id = std::to_string(i), row.name.s = r.name, row.pic = i < p.pics.size() ? p.pics[i] : 0;
            l.pics = l.pics || row.pic != 0;
            if (r.share >= 0 && r.share < 1)
                row.cells.push_back(h2dock::HealthCell(r.share));
            for (const std::wstring& c : r.cells)
                for (h2::WinCell& cell : h2::WordCells({c, h2::kToneWord}))
                    row.cells.push_back(cell);
            l.rows.push_back(row);
        }
        if (p.above || p.below)
            l.note = {std::to_wstring(p.above + 1) + L"-" + std::to_wstring(p.above + static_cast<int>(p.read.rows.size())) + L" OF " +
                          std::to_wstring(p.above + static_cast<int>(p.read.rows.size()) + p.below),
                      h2::kToneQuiet};
        l.note.s += (l.note.s.empty() || open.empty() ? L"" : L"  ") + open, l.note.tone = h2::kToneQuiet;
        l.foot = {p.read.foot, h2::kToneQuiet};
        const int rows = p.room ? kRows : kRowsBeside;
        const bool foot = !p.read.foot.empty();
        w.lists.push_back(std::move(l));
        w.panes.push_back({h2::kPaneList, 0, 0, h2::kByRows, kChars, p.most > 0 ? std::min(p.most, rows) : rows, std::min(kFewest, p.most > 0 ? p.most : kFewest), foot ? 1 : 0});
        card = p.read.rich && !p.paras.empty();
        if (card)
        {
            h2::WinCard c;
            c.name.s = p.read.cardName, c.paras = p.paras, c.first = p.first;
            w.cards.push_back(std::move(c));
            w.panes.push_back({h2::kPaneCard, 0, 0, h2::kByText, kCardChars, p.room ? kCardLines : kLinesBeside, p.room ? kFewest : kLinesBeside});
        }
        w.panes.push_back({h2::kPaneActs, 0, 0});
    }
    else if (many)
    {
        w.frame = h2::kFramePanes;
        h2::WinList l;
        l.id = "acts", l.title.s = p.read.title, l.focus = k.pad ? Given(p, 0) : -1;
        for (const Act& a : acts)
        {
            h2::WinRow row;
            row.id = std::to_string(l.rows.size()), row.name.s = a.word, l.rows.push_back(row);
        }
        if (k.pad)
            l.cartAct = {"give", L"SELECT", k.give[0], false};
        w.lists.push_back(std::move(l));
        w.panes.push_back({h2::kPaneList, 0, 0, h2::kByRows, kChars, std::min(static_cast<int>(acts.size()), 2 * kRows), kFewest, k.pad ? 1 : 0});
        h2::WinCard c;
        c.first = p.first;
        for (const std::wstring& line : p.read.lines)
            c.paras.push_back({{line, h2::kToneWord}, false});
        c.paras.insert(c.paras.end(), p.paras.begin(), p.paras.end());
        if (card = !c.paras.empty(); card)
            w.cards.push_back(std::move(c)), w.panes.push_back({h2::kPaneCard, 0, 0, h2::kByText, kChars, kCardLines, kFewest});
        w.panes.push_back({h2::kPaneActs, 0, 0});
    }
    else // (a box of words, as every one that asks or says something: h2\h2_winask.cpp)
    {
        w.title.s = p.read.title, w.first = p.first;
        if (p.blind)
            w.paras.push_back({{kBlindWords, h2::kToneWord}, false});
        for (const std::wstring& s : p.blind ? std::vector<std::wstring>() : p.read.lines)
            w.paras.push_back({{s, h2::kToneWord}, false});
        if (!p.blind)
            w.paras.insert(w.paras.end(), p.paras.begin(), p.paras.end());
        if (!w.paras.empty())
            pane(h2::kPaneText);
        pane(h2::kPaneActs);
    }
    for (int i = 0; !many && i < static_cast<int>(acts.size()); ++i)
    {
        h2::Binding key;
        for (int b = 0; b < kGives; ++b)
            if (Given(p, b) == i)
                key = k.give[b];
        w.acts.push_back({"act" + std::to_string(i), acts[static_cast<size_t>(i)].word, key, false});
    }
    if (k.pad && !many && !p.blind && HandOnActs(p))
        w.pointed = h2::WinSubject({own, h2::kPartAct, 0, Given(p, 0)});
    w.acts.push_back({"close", p.read.closeWord.empty() ? L"CLOSE" : p.read.closeWord, k.close, false});
    if (k.more.glyph.Has() && (card || !lists)) // (while its words run past it, as the trade's: the mouse has its wheel and the bar)
        w.acts.push_back({"read", L"SCROLL", k.more, false});
    return w;
}
} // namespace caughtfill
