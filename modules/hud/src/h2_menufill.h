// A menu of the game's as windows (docs\design\hud2_skin.md 4), in one of two shapes: a COLUMN of plates (h2\h2_wincol.cpp) - its choices as
// the game's own window has them, their words, their order, where they stand -, or a LIST of saves with a card of the one in hand (the kit's
// own list and card). Under either the prompts. Pure (no game include): the facts in, h2\h2_window.h's description out, so every menu of a shape
// has one look and one place to change it. Who reads the game's window and presses its buttons: h2_menus.cpp and its kinds (h2_menukinds.h).
// The keys, one rule for all of them: up and down round the rows, a held press stops at the ends, A and Enter the one in hand, B the way
// back, a click on a column's plate takes it, on a save picks it and the second one takes it, a click on a prompt gives it.
#pragma once
#include "h2/h2_model.h" // (the window's description and its buttons' names)

#include <algorithm>
#include <string>
#include <vector>

namespace h2menufill
{
constexpr const char *kId = "menu", *kPlaceId = "menu.place", *kLaneId = "menu.lane", *kFootId = "menu.foot";
constexpr float kFigureHigh = 0.52f; // a form's figure: its clear room's height, a share of the screen's (Menu::figure)
constexpr int kFigureCard = 1;       // ... its pane's `at`
constexpr const char *kActTake = "take", *kActBack = "back", *kActSort = "sort";

// the buttons an act stands on
enum Button : int
{
    kA = 0,
    kB,
    kX,
    kY,
    kStart,
    kView,
    kButtons
};
struct Act
{
    std::string id;
    std::wstring word; // one verb
    int button = kA;
    int vk = 0;        // a key of its own in place of the button's (Marks), and its name
    std::wstring key = {};
    int also = 0;      // a second key, not named; where a name is typed the letters are the name's (h2_menus.cpp Key)
};
// MAIN MENU's one key wherever it is offered: a death's page (h2_dockinput.cpp), and the menus' act
constexpr char kMainMenuKey = 'M';
inline Act MainMenuAct(const char* id) { return {id, L"MAIN MENU", kView, kMainMenuKey, std::wstring(1, static_cast<wchar_t>(kMainMenuKey))}; }
// The keys (VK_*) a list has for itself, `enter` and `cancel` the player's own for those: no act of it can be on one of them, nor on a button
// of the mouse. Backspace is a name's
inline bool ListHas(int vk, int enter, int cancel)
{
    return vk <= 0x08 || vk == 0x09 || vk == 0x0D || vk == 0x1B || (vk >= 0x21 && vk <= 0x28) || vk == 0x2E || vk == enter || vk == cancel;
}
// RESUME by the key that opens the game's menu (`vk`, `key` its name), as the pad's Menu button does both; not named where that key is the
// list's own or, a name being typed (`typing`), writes (`writes`). R does it too where no name is typed
inline Act ResumeAct(int vk, const std::wstring& key, bool taken, bool typing, bool writes)
{
    const bool named = !taken && !(typing && writes);
    return {"resume", L"RESUME", kStart, named ? vk : 0, named ? key : std::wstring(), 'R'};
}
struct Row
{
    std::string id;      // the adapter's own, handed back as it is taken
    std::wstring word;   // the game's
    std::wstring sub;    // a quiet line under it; "" none
    std::wstring date;   // ... at its right end (a list's)
    h2::WinPoint place;  // (a column's) the game's own button on the screen, px
    int code = 0;        // the adapter's: what it does
    unsigned control = 0; // ... and the game's button
    bool off = false;    // the game takes no press of it now
    // a list's row to type a name in: what stands in it, its most letters, the letters before its caret (below 0: not typed in)
    bool field = false;
    std::wstring typed;
    int most = 0, caret = -1;
    bool secret = false;            // its letters are for the screen alone (h2\h2_window.h WinCell::secret)
    std::vector<h2::WinText> cells; // (a table's) what stands in its columns after the first
};
struct Menu
{
    std::wstring title, note; // (a list's note: the place, quiet)
    std::vector<Row> rows;    // top to bottom
    std::vector<Act> acts;    // what the one in hand can be told, in the order the prompts say them
    bool panel = true;        // (a column's) one panel round them, the scene behind it darkened; else the plates stand free (the main menu)
    int back = -1;            // (a column's) the row B takes; -1: no way back from here
    std::wstring backWord;    // ... as its prompt says it: one verb
    std::wstring foot;        // a quiet line at the screen's lower left (the main menu's versions)
    // ---- a list
    bool list = false;
    std::wstring head, count, empty; // over its rows, at the left and the right; what it says with none
    h2::WinCard card;         // the one in hand's
    bool carded = false;
    int facts = 0;            // the most lines a card of it has
    float pic = 0;            // its picture's width, u
    // ---- a list that is a TABLE (h2\h2_window.h WinList::cols): its words in Row::cells, its card long words under it. What acts on a head in
    // hand is in `acts` as on a row, its Row::code the column
    std::vector<h2::WinCol> cols;
    h2::WinText said, saidNote; // the line under its rows
    int lines = 12, cardLines = 4; // its rows, its card's lines, where the screen has the room
    // ---- a list that is a FORM: fields to type in, its card (what it is about, `cardLines` long) under them in the same column; `figure`:
    // beside them a panel for a thing of the game's, with the clear room of it told (h2\h2_window.h kPaneFree), and its head's words
    bool form = false, figure = false;
    float figureWide = 0; // (the panel's clear room as a share of the screen's width; its height is the form's own: kFigureHigh)
    int cardFacts = 0; // (its card's numbers, over its words)
    h2::WinCard figureCard;
};
struct Marks // the buttons' names for the device in use
{
    bool pad = false;
    int glyph[kButtons] = {}; // glyphs.h
    std::wstring key[kButtons]; // "": no key gives it, a click does
};
// What a page owes once the player saw it (the first start's card, its stamp in the settings file): true once, at the first frame it stood
// whole on the screen. One that opened and was never drawn owes it still, so it comes again
struct SeenOnce
{
    bool seen = false;
    bool Now(bool drew, bool onScreen) { return drew && onScreen && !seen && (seen = true); }
};

// The focus `by` rows on, round the ends - a held press stops there (`round` false) -; a focus on no row starts at the first
inline int Step(int focus, int n, int by, bool round = true)
{
    if (n <= 0)
        return -1;
    if (focus < 0 || focus >= n)
        return 0;
    return round ? ((focus + by) % n + n) % n : std::clamp(focus + by, 0, n - 1);
}
// The rows as they stand on the screen, top to bottom, whatever order the window keeps them in (FLvibed's own button is added last)
inline void Order(Menu& m)
{
    const std::string back = m.back >= 0 && m.back < static_cast<int>(m.rows.size()) ? m.rows[static_cast<size_t>(m.back)].id : std::string();
    std::stable_sort(m.rows.begin(), m.rows.end(), [](const Row& a, const Row& b) { return a.place.y0 < b.place.y0; });
    m.back = -1;
    for (size_t i = 0; i < m.rows.size(); ++i)
        if (!back.empty() && m.rows[i].id == back)
            m.back = static_cast<int>(i);
}
// A column's acts: the one rule of every column
inline void ColumnActs(Menu& m)
{
    m.acts = {{kActTake, L"SELECT", kA}};
    if (m.back >= 0)
        m.acts.push_back({kActBack, m.backWord, kB});
}
inline const Act* ActOn(const Menu& m, int button)
{
    for (const Act& a : m.acts)
        if (a.button == button)
            return &a;
    return nullptr;
}

// The menu as windows, and which of them are its page and its prompts. `own`: which of the windows drawn the first is; `pressed`: the row
// held down (-1 none); `scroll`: a list's row at its top, under 0 it follows the hand; `head`: a table's head in hand, -1 a row is
struct Drawn
{
    std::vector<h2::Window> windows;
    int page = 0, lane = 0;
};
namespace menudetail
{
inline h2::WinRow RowOf(const Row& r)
{
    h2::WinRow o;
    o.id = r.id, o.name.s = r.word, o.sub = {r.sub, h2::kToneQuiet};
    if (r.off)
        o.marks = h2::kMarkLocked;
    if (r.field)
    {
        h2::WinCell c;
        c.kind = h2::kCellField, c.text.s = r.typed, c.most = static_cast<float>(r.most), c.caret = r.caret, c.secret = r.secret;
        o.cells.push_back(c);
    }
    else
        o.cells = h2::WordCells({r.date, h2::kToneQuiet});
    for (const h2::WinText& t : r.cells)
        o.cells.push_back(h2::WinCell{h2::kCellWord, t});
    return o;
}
// A table, its card under it in the same column: both as wide as the table's words, as high whatever the list holds now
inline h2::Window Table(const Menu& m, int focus, int head, float scroll)
{
    constexpr float kTableChars = 122; // (a server's name of 44 letters on one line: it is never cut, a longer one makes every row higher)
    constexpr int kTableFewest = 5, kSaidFewest = 2;
    h2::Window w;
    w.id = kId, w.frame = h2::kFramePanes, w.dim = true, w.ay = 0, w.under = kPlaceId;
    h2::WinList l;
    l.id = "table", l.title.s = m.head, l.note = {m.count, h2::kToneQuiet}, l.empty = m.empty, l.focus = focus, l.head = head, l.scroll = scroll, l.cols = m.cols;
    l.foot = m.said, l.footNote = m.saidNote;
    if (head >= 0) // (one thing is in hand: no row is lit under a lit head)
        l.focus = -1, l.scroll = std::max(0.0f, scroll);
    for (const Row& r : m.rows)
        l.rows.push_back(RowOf(r));
    h2::WinPane q;
    q.kind = h2::kPaneList, q.chars = kTableChars, q.lines = m.lines, q.fewest = kTableFewest, q.feet = 1;
    w.panes.push_back(q), w.lists.push_back(std::move(l));
    h2::WinPane c;
    c.kind = h2::kPaneCard, c.by = h2::kByText, c.chars = kTableChars, c.lines = m.cardLines, c.fewest = kSaidFewest;
    w.panes.push_back(c), w.cards.push_back(m.card);
    return w;
}
inline h2::Window Form(const Menu& m, int focus)
{
    constexpr float kFormChars = 64, kFigureLeast = 0.3f;
    constexpr int kSaidFewest = 2;
    h2::Window w;
    w.id = kId, w.frame = h2::kFramePanes, w.dim = true, w.ay = 0, w.under = kPlaceId;
    h2::WinList l;
    l.id = "form", l.title.s = m.head, l.note = {m.count, h2::kToneQuiet}, l.focus = focus, l.foot = m.said;
    for (const Row& r : m.rows)
        l.rows.push_back(RowOf(r));
    h2::WinPane q;
    q.kind = h2::kPaneList, q.chars = kFormChars, q.lines = std::max(1, static_cast<int>(m.rows.size())), q.fewest = q.lines, q.feet = m.said.s.empty() ? 0 : 1;
    w.panes.push_back(q), w.lists.push_back(std::move(l));
    h2::WinPane c;
    c.kind = h2::kPaneCard, c.by = h2::kByText, c.chars = kFormChars, c.lines = m.cardLines, c.fewest = kSaidFewest, c.facts = m.cardFacts;
    w.panes.push_back(c), w.cards.push_back(m.card);
    if (!m.figure)
        return w;
    h2::WinPane f;
    f.kind = h2::kPaneFree, f.col = 1, f.at = kFigureCard, f.ground = true, f.ofW = m.figureWide, f.ofH = kFigureHigh, f.ofLeast = kFigureLeast;
    w.panes.push_back(f), w.cards.push_back(m.figureCard);
    return w;
}
inline h2::Window Page(const Menu& m, int focus, float scroll)
{
    // (the approved picture, 20 Dec 2026, OW 2352: the list 660 u, the card beside it 473 with its picture over its words)
    constexpr float kListChars = 78, kCardChars = 55;
    constexpr int kListFewest = 5, kFactsFewest = 2;
    h2::Window w;
    w.id = kId, w.frame = h2::kFramePanes, w.dim = true, w.ay = 0, w.under = kPlaceId;
    h2::WinList l;
    l.id = "saves", l.title.s = m.head, l.note = {m.count, h2::kToneQuiet}, l.empty = m.empty, l.focus = focus, l.scroll = scroll;
    for (const Row& r : m.rows)
        l.rows.push_back(RowOf(r));
    h2::WinPane q;
    q.kind = h2::kPaneList, q.chars = kListChars, q.lines = std::max(1, static_cast<int>(m.rows.size())), q.fewest = kListFewest;
    w.panes.push_back(q), w.lists.push_back(std::move(l));
    if (!m.carded)
        return w;
    h2::WinPane c;
    c.kind = h2::kPaneCard, c.col = 1, c.by = h2::kByFacts, c.chars = kCardChars, c.lines = m.facts, c.fewest = kFactsFewest, c.feet = 1, c.pic = m.pic;
    c.upTo = kCardChars; // (no wider for a long name, which takes more lines: the page stands still as the hand walks)
    w.panes.push_back(c), w.cards.push_back(m.card);
    return w;
}
inline h2::Window Column(const Menu& m, int focus)
{
    h2::Window w;
    w.id = kId, w.title.s = m.title, w.dim = m.panel, w.frame = m.panel ? h2::kFrameWindow : h2::kFrameNone;
    h2::WinList l;
    l.id = "choices", l.focus = focus;
    for (const Row& r : m.rows)
        l.rows.push_back(RowOf(r)), l.places.push_back(r.place);
    w.lists.push_back(l);
    h2::WinPane p;
    p.kind = h2::kPaneColumn;
    w.panes.push_back(p);
    return w;
}
} // namespace menudetail
inline Drawn Describe(const Menu& m, int focus, int pressed, float scroll, const Marks& k, int own, int head = -1)
{
    Drawn d;
    auto corner = [&](const char* id, float ax, float ay, int frame) {
        h2::Window w;
        w.id = id, w.ax = ax, w.ay = ay, w.frame = frame;
        return w;
    };
    if (m.list)
    {
        h2::Window place = corner(kPlaceId, 0, 0, h2::kFrameWindow);
        place.title.s = m.title, place.note = {m.note, h2::kToneQuiet};
        d.windows.push_back(place);
    }
    if (!m.foot.empty())
    {
        h2::Window foot = corner(kFootId, 0, 1, h2::kFrameNone);
        foot.note = {m.foot, h2::kToneQuiet};
        d.windows.push_back(foot);
    }
    d.page = static_cast<int>(d.windows.size());
    d.windows.push_back(m.form ? menudetail::Form(m, focus) : m.list && !m.cols.empty() ? menudetail::Table(m, focus, head, scroll) : m.list ? menudetail::Page(m, focus, scroll) : menudetail::Column(m, focus));
    if (pressed >= 0)
        d.windows.back().pointed = h2::WinSubject({own + d.page, h2::kPartRow, 0, pressed}), d.windows.back().pressing = true;

    h2::Window lane = corner(kLaneId, 1, 1, h2::kFrameNone);
    for (const Act& a : m.acts)
    {
        h2::WinAct o;
        o.id = a.id, o.word = a.word;
        if (k.pad)
            o.key.glyph.Set(k.glyph[a.button]), o.key.key.SetNone();
        else if (o.key.glyph.SetNone(); !a.key.empty() || !k.key[a.button].empty())
            o.key.key.Set(a.key.empty() ? k.key[a.button] : a.key);
        else
            o.key.key.SetNone();
        lane.acts.push_back(o);
    }
    d.lane = static_cast<int>(d.windows.size());
    d.windows.push_back(lane);
    return d;
}
} // namespace h2menufill
