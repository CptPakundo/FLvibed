// Where a window's pieces stand (Lay), and what the window's own files give each other: h2_window.cpp (the kind: measure, keys,
// paint), h2_winparts.cpp (the small parts: tabs, facts, acts), h2_winplace.cpp (where everything stands), h2_winsize.cpp (the
// measured panes), h2_winask.cpp (a question's box). What the list and the card share with them: h2_winkit.h.
#pragma once
#include "h2_winkit.h"

namespace h2
{
// (a window's tabs: how close they stand, WinTabs' step, and whether each group has its own line; a strip of named groups the screen does not
// hold: the first of the names that stand and how many do - 0: all -, in how much room)
struct TabFit
{
    int step = 0;
    bool lines = false;
    int first = 0, shown = 0;
    float room = 0;
    float in = 0;    // how far in they start, the same free after them (Window::prev, next)
    float round = 0; // ... or that room round the group the buttons step (Window::keysGroup), `in` 0: the row as wide either way
};
// ---- h2_winparts.cpp
float TabStripLane(Painter& p, const WinSizes& z);
float TabStrip(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, const TabFit& fit, float x, float mid, const TabsInk* draw, std::vector<Box4>* boxes);
float FactsRow(Painter& p, const WinSizes& z, const Window& w, float x, float mid, Ctx* c);
void CartRow(Painter& p, const WinSizes& z, const WinList& l, float x0, float x1, float mid, float button);
Box4 CartButton(Ctx& c, const WinSizes& z, const WinList& l, float x1, float mid, const Box4& cut, int lit, bool draw);
float ActsHigh(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float wide); // (its plates in a room so wide; 0: in one row)
size_t ActsPer(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float wide); // (... how many side by side)
float ActsGap(const WinSizes& z);
float ActsWide(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w);
std::vector<Box4> ActsPlates(Ctx& c, const WinSizes& z, const Window& w, const Box4& in, const Box4& cut, int own);
float ActsRow(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float x, float mid, bool draw, std::vector<Box4>* boxes = nullptr, bool all = false);

// ---- where everything stands
struct Lay
{
    Box4 box;                    // the window
    std::vector<WinSpot> spots;  // its panes (an empty box: given way)
    float titleMid = 0, factsMid = 0, tabsMid = 0, actsMid = 0;
    Box4 in;
    Box4 plates; // where its acts stand on plates (Plated; actsMid is 0 then)
    TabFit tabs;
    float tabsPitch = 0; // from a line of tabs to the next
    float ruleY = 0;     // a boxed window's (Boxed): the line over its facts; the upright between its lists (x 0: none)
    float uprightX = 0, uprightY0 = 0, uprightY1 = 0;
    bool cut = false;    // some word of it has no room, the screen being too narrow
    float least = 0, most = 0; // a page whose list in hand grows: a list's clear room at its narrowest and at its widest (0: none grows)
    // a question's (h2_winask.cpp): its title's lines and its words', each line's height
    std::vector<std::wstring> title;
    std::vector<WinText> text;
    std::vector<int> textOf; // ... of which of its paragraphs each is (their buttons: WinPara::keys)
    float titleLine = 0, textLine = 0;
    int textFirst = 0, textShown = 0; // ... which of its words' lines stand, all of them where the screen has the room
    Box4 textTrack;                   // ... else their bar's lane (kPartTrack's bands)
    int factStep = 2; // the size of its stat rows, which its panes were measured with: what is painted takes it (WinSizes::Facts)
};
// the room a boxed window has on the screen (its house's ornaments on the screen with it), `pad` its clear room inside its outline
struct BoxRoom
{
    float side[4] = {}, pad = 0, w = 0, h = 0;
};
// `f(q)` for each window `w` hangs under: the one it names (a docked page: the place card) and any other at that same edge (the
// rooms' tabs), so it keeps clear of the lowest. By place, not by name: a page is as wide as the screen, so whatever stands along
// that edge is over it. One that hangs under another itself (the options' strip under their place card) names one whose place is the screen's
template <class F> void EachAbove(const Model& m, const Window& w, F f)
{
    const Window* named = nullptr;
    for (const Window& q : m.windows)
        if (!w.under.empty() && q.id == w.under && (q.under.empty() || std::any_of(m.windows.begin(), m.windows.end(), [&](const Window& r) { return r.id == q.under && r.under.empty(); })))
            named = &q;
    for (const Window& q : m.windows)
        if (named && (&q == named || (named->under.empty() && q.under.empty() && q.panes.empty() && !q.top && q.ay == named->ay)))
            f(q);
}
// ---- h2_winplace.cpp
bool Boxed(const Window& w);
bool Plated(const Window& w); // a small window's acts with no key said are buttons for the mouse: each on a plate (Lay::plates), as a question's answers
float HeadPx(const WinSizes& z, const Window& w);
const WinList* ListOf(const Window& w, const WinPane& q);
const WinList* CardsOf(const Window& w);
const WinCard* FoldCard(const Window& w);
float TabsBlock(Painter& p, const WinSizes& z, const Window& w, TabFit fit, float x, float mid, float pitch, const TabsInk* draw, std::vector<Box4>* boxes = nullptr,
                TabRound* round = nullptr);
TabFit TabsOf(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W);
// (`hand`, `fold`, `foldHigh`: WinState's)
// (a page's measured panes on their way to what it counts now from what it counted before: STATUS's list as the server's answer comes)
struct Grown
{
    const std::vector<int>* from = nullptr;
    float open = 1;
};
Lay LayOf(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H, float hand = -1, float fold = -1, float foldHigh = 0,
          const Grown& grown = Grown());
Box4 CoverOf(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H);
BoxRoom BoxRoomOf(Painter& p, const WinSizes& z, float W, float H);
Box4 BoxAt(const Window& w, const BoxRoom& r, float W, float H, float bw, float bh); // (a panel of that size at its place: Window::ax, ay)
// The outline of a panel of `box` as Ctx::PlacedPanel stands it (its look's version for that side): the ground of a free pane's
std::vector<P> GroundOf(const Look& look, const Box4& box, float W, float gap, float u);
// ... and the room in it, from `top` down, of the thing it stands for: as near its line as the look's lower corners let a box come, from
// `least` px to `most`, so what is cut at that box is cut under the frame's own light and nothing of it stands past a corner
Box4 ThingIn(const std::vector<P>& edge, const Box4& box, float top, float least, float most);
// ---- h2_winask.cpp: a question's box
bool Asks(const Window& w);
Lay AskLay(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H);
void AskWords(Painter& q, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, const Lay& a);
void AskFacts(Ctx& c, const WinSizes& z, const Window& w, const WinSpot& s);
// ---- h2_winkeys.cpp: the pad's keyboard (kPaneLetters)
const LetterPad* LettersOf(const Window& w); // null: it has none
Lay LettersLay(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H);
void PaintLetters(Ctx& c, const WinSizes& z, const Window& w, const LetterPad& k, const WinSpot& s);
// ---- h2_wincol.cpp: a menu's column of plates (kPaneColumn)
const WinList* ColumnOf(const Window& w); // null: it has none
std::vector<Box4> ColumnPlates(Painter& p, const WinSizes& z, const WinList& l, float W);
Lay ColumnLay(Painter& p, const WinSizes& z, const Window& w, float W, float H);
void ReadyColumn(Painter& p, const WinSizes& z, const WinList& l);
std::vector<Box4> PaintColumn(Ctx& c, const WinSizes& z, const WinList& l, int pressed, bool free);
// ---- h2_winsize.cpp
bool Measured(const Window& w);
std::vector<int> LinesOf(const Window& w);
// the free pane that is a panel (WinPane::ground) whose head says the name and class of the card `at`; null: none does, the card has its own
const WinPane* HeadOver(const Window& w, int at);
void PlacePanes(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float between, const Grown& g, Lay& a);
} // namespace h2
