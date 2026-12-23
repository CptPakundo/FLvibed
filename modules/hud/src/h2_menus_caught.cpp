// A window with no page of ours, the game's or another mod's, over the flight or in a room, drawn by HUD 2 from its own controls
// (pages\menus\caught_fill.h says what of them is what): a live page of h2_menus.cpp's driver (h2_menukinds.h Page::Panels), docked a pop-up over
// the room's page. Its words, its rows and what is on in it are read from the window each frame, every press is its own control's (uiclick::Click),
// so nothing of it is copied here and none is named: which windows there are is the registry's to say (core\ui\winplates.cpp Rescan, kFamCaught).
// Whether it can be drawn here is decided before it is hidden (Fits): one that no button of its own leads out of, or with a part that takes a press we
// cannot give, stays as its maker drew it, for mouse and keyboard, holds no button and no room, and the log says why. One that cannot be read says
// so here, with the way out of it. Moving the hand presses nothing, but in a window of the game's list class, where a row or a tab is chosen to be seen.
// The pad has A, B, X, Y and the D-pad here (winplates::Caught), the ship every other button, and these too with the modifier (LB) held.
// Two at once: the last opened is drawn here, the other one waits as its maker drew it.
#include "clock.h"
#include "dimouse.h"
#include "flexe.h"
#include "game/gamekeys.h"
#include "game/baseinfo.h"
#include "game/cargoscan.h"
#include "game/coreframe.h"
#include "game/dealers.h"
#include "game/events.h"
#include "game/fl.h"
#include "game/gamemode.h"
#include "game/room.h"
#include "game/screens/modwindows.h"
#include "game/screens/nnhelp_screen.h"
#include "h2_dockhand.h"
#include "h2_game.h"
#include "h2_menukinds.h"
#include "h2_menus.h"
#include "h2_pics.h"
#include "hud2.h"
#include "log.h"
#include "pages/menus/caught_fill.h"
#include "pages/page.h"
#include "pages/page_view.h"
#include "pages/pageinput.h"
#include "pages/pagelist.h"
#include "ui/glyphs.h"
#include "ui/lbmod.h"
#include "ui/ui.h"
#include "ui/uikit.h"
#include "ui/views.h"
#include "ui/wayout.h"
#include "ui/winplates.h"

#include <windows.h>

#include <algorithm>
#include <sstream>
#include <utility>
#include <vector>

namespace h2menus
{
bool g_blindTest = false;
namespace
{
using namespace winplates;
using caughtfill::Control;

constexpr ULONGLONG kBlindMs = 500; // not to be read for so long (it is filled a moment after it opens): it says so
constexpr ULONGLONG kCardMs = 500;  // the card's words read again
constexpr int kLines = 4;           // the card's words, a press of X
constexpr u32 kTextLit = 0x35C;     // (a text button's: bit 0x10, the row in hand: board_screen.cpp RowSelected)
constexpr u32 kIconLit = 0x330;     // (an icon button's: bit 0x40, the filter that is on: read of the scan's own, 21 Dec 2026)
constexpr u32 kBarOf = 0x330;       // (a bar's: of how much, how much; docs\game\ships_equipment.md)
uikit::Input g_input;
bool g_inputMade = false;

struct State
{
    u32 root = 0;
    caughtfill::Page m; // as read last
    bool ok = false, now = false; // read at all; read this frame
    ULONGLONG readAt = 0, cardAt = 0;
    std::wstring cardOf; // whose words the card has
    std::string why, left;    // why it was not read; what it shows and we do not say (the log's)
    bool none = false;        // ... none of its controls could be
    std::vector<std::string> acts; // its presses as drawn last, by their ids
    int hand = -1;    // the row the player put the hand on, until the window says one itself
    int pending = -1; // the row to press once the list has moved
    h2dock::Clicks clicks;
    std::vector<int> down;
    std::vector<int> keys;
    h2::WinHit hover;
    bool hovers = false, pressing = false, button = true; // (button: held as the page came, so no press of it)
    float mx = -1, my = -1;
    bool dir[4] = {};
    pageinput::RepeatState walk[2];
    int page = -1;
    bool opened = false, drawn = false; // the tab it opens on was settled; it was described once
} s;

// ---- the window's controls
// (a control that hears no press has the base control's own handler, the rich text's too)
int ClassOf(u32 vt)
{
    u32 press = 0, none = 0;
    if (exe::VtTitleText.is(vt))
        return caughtfill::kWords;
    if (exe::VtText.is(vt))
        return caughtfill::kRich;
    if (exe::VtImage.is(vt))
        return caughtfill::kImage;
    if (exe::VtBar.is(vt))
        return caughtfill::kBar;
    if (!R32(vt + 0x4C, press))
        return caughtfill::kPassive;
    if (exe::IconButtonClick.is(press) || exe::ToggleButtonClick.is(press))
        return caughtfill::kIconButton;
    return exe::TextButtonClick.is(press) ? caughtfill::kTextButton : exe::ScrollBarClick.is(press) ? caughtfill::kScroll
           : R32(exe::VtText.get() + 0x4C, none) && press == none ? caughtfill::kPassive : caughtfill::kPress;
}
void Walk(u32 parent, bool inRich, std::vector<Control>& out, int depth)
{
    u32 c = 0;
    for (R32(parent + kChild, c); c && out.size() < 400 && depth < 8;)
    {
        u32 vt = 0;
        if (Shown(c) && R32(c, vt))
        {
            Control k;
            char name[33] = {};
            RBytes(c + kName, name, 32);
            k.cls = ClassOf(vt), k.ctl = c, k.name = name, k.inRich = inRich, k.out = wayout::Rank(name), k.called = Upper(uikit::Widen(modwindows::Words(name).c_str()));
            if (ui::Item it; k.cls == caughtfill::kWords && ui::PieceRect(c, vt, it))
                k.x0 = it.x - it.hw, k.y0 = it.y - it.hh, k.x1 = it.x + it.hw, k.y1 = it.y + it.hh;
            else if (Box b; RectOf(c, b))
                k.x0 = b.box ? b.x0 : b.cx, k.y0 = b.box ? b.y0 : b.cy, k.x1 = b.box ? b.x1 : b.cx, k.y1 = b.box ? b.y1 : b.cy;
            if (k.cls == caughtfill::kWords)
                (void)TextOf(c, k.word);
            else if (k.cls == caughtfill::kIconButton)
            {
                u8 lit = 0;
                k.word = Upper(baseinfo::HintText(c)), k.picture = baseinfo::ButtonPicture(c), k.lit = R8(c + kIconLit, lit) && (lit & 0x40) != 0;
            }
            else if (float of[2] = {}; k.cls == caughtfill::kBar && RBytes(c + kBarOf, of, sizeof of) && of[0] > 0)
                k.share = std::clamp(of[1] / of[0], 0.0f, 1.0f);
            else if (k.cls == caughtfill::kImage)
                k.picture = baseinfo::ButtonPicture(c);
            else if (k.cls == caughtfill::kTextButton)
            {
                u32 lit = 0;
                k.lit = R32(c + kTextLit, lit) && (lit & 0x10) != 0;
            }
            out.push_back(k);
            Walk(c, inRich || k.cls == caughtfill::kRich, out, depth + 1);
        }
        if (!R32(c + kSibling, c))
            break;
    }
}
// A window of the game's list class: NN_Inventory's, by the virtual of its own that NN_Scanner keeps (0x478100, its controls' set-up). Its item
// buttons choose the row whose card stands (SelectRow 0x47E0E0) and its filters the class it lists (SetMode 0x47F240): neither does anything else
bool ListClass(u32 root)
{
    constexpr u32 kSetUp = 0xB4;
    u32 vt = 0, own = 0, theirs = 0;
    return R32(root, vt) && exe::VtInventory.ok() && R32(vt + kSetUp, own) && R32(exe::VtInventory.get() + kSetUp, theirs) && own == theirs;
}
// How many things each tab of a list-class window holds: its filter buttons stand at fixed places of its own, each with the class it lists (SetMode;
// UpdateFilterButtons 0x47E590), and a scan's rows are the scan's goods of that class (NN_Scanner::Update 0x4B6E30). Another one's list is not known
void CountTabs(u32 root, std::vector<caughtfill::Tab>& tabs)
{
    static constexpr u32 kFilters[5] = {0x3D4, 0x3E4, 0x3DC, 0x3D8, 0x3E0}; // (by the class it lists: weapons, ammunition, external, internal, commodities)
    u32 vt = 0;
    if (!R32(root, vt) || !exe::VtScanner.is(vt) || !cargoscan::Installed())
        return;
    int count[5] = {};
    for (const cargoscan::Good& g : cargoscan::Last())
        if (const int cls = dealers::ClassOf(g.arch); cls >= 0 && cls < 5)
            ++count[cls];
    for (int cls = 0; cls < 5; ++cls)
        for (caughtfill::Tab& t : tabs)
            if (u32 ctl = 0; R32(root + kFilters[cls], ctl) && ctl == t.ctl)
                t.count = count[cls];
}
const Win* WinOf(u32 root)
{
    const auto w = std::find_if(g_wins.begin(), g_wins.end(), [&](const Win& o) { return o.root == root && o.fam == kFamCaught; });
    return w == g_wins.end() ? nullptr : &*w;
}
std::wstring Called(u32 root)
{
    char name[33] = {};
    RBytes(root + kName, name, 32);
    return Upper(uikit::Widen(modwindows::Words(name).c_str()));
}
bool Look(u32 root)
{
    std::vector<Control> all;
    if (!g_blindTest)
        Walk(root, false, all, 0);
    caughtfill::Read r;
    std::string why = "none of its controls can be read";
    s.now = !all.empty() && caughtfill::Sort(all, Called(root), ListClass(root), r, why);
    if (!s.now)
    {
        if (why != s.why)
            Log("hud2 menus: the window %s not read: %s", uikit::Narrow(Called(root)).c_str(), why.c_str());
        s.why = why, s.none = all.empty();
        // (nothing of it to be read for a while: it stands and says so, its way out known since it opened)
        const Win* const w = WinOf(root);
        if (s.m.blind = all.empty() && w && w->close && flclock::WallMs64() - s.readAt > kBlindMs; s.m.blind)
            s.m.read = caughtfill::Read(), s.m.read.title = Called(root), s.m.read.close = w->close, s.m.focus = -1, s.m.first = 0;
        return false;
    }
    std::string left;
    for (const std::string& n : r.left)
        left += " " + n;
    if (left != s.left)
        Log("hud2 menus: the window %s is drawn from its own controls; not said of it:%s", uikit::Narrow(Called(root)).c_str(), left.empty() ? " nothing" : left.c_str());
    s.left = left, s.m.blind = false, s.m.room = fl::PlayerBase() != 0;
    s.why.clear(), s.ok = true, s.readAt = flclock::WallMs64();
    caughtfill::Page& m = s.m;
    m.read = std::move(r);
    m.pics.clear();
    int on = -1;
    for (const caughtfill::Row& row : m.read.rows)
    {
        if (row.on && on < 0)
            on = static_cast<int>(m.pics.size());
        const size_t cut = _strnicmp(row.picture.c_str(), "DATA\\", 5) ? 0 : 5; // (the list's files are under it: h2_pics.h File)
        m.pics.push_back(row.picture.empty() ? 0 : h2pics::File(row.picture.c_str() + cut));
    }
    CountTabs(root, m.read.tabs), m.most = 0;
    for (const caughtfill::Tab& t : m.read.tabs)
        m.most = t.count < 0 ? 0 : std::max({m.most, 1, t.count});
    const int n = static_cast<int>(m.read.rows.size());
    s.hand = on >= 0 ? on : std::min(s.hand, n - 1);
    m.focus = s.hand;
    m.above = m.below = 0;
    if (float least = 0, most = 0; m.read.scroll)
        if (const float at = uiclick::Scroll(m.read.scroll, 0, false, &least, &most); at >= 0)
            m.above = std::max(0, static_cast<int>(lroundf(at - least))), m.below = std::max(0, static_cast<int>(lroundf(most - at)) - n); // (its range is all the rows there are)
    // (which thing the card is about: another one starts at its first line)
    const std::wstring of = m.read.title + L"|" + m.read.cardName + L"|" + (m.focus >= 0 ? m.read.rows[static_cast<size_t>(m.focus)].name : L"");
    if (of != s.cardOf || s.readAt - s.cardAt > kCardMs)
    {
        if (of != s.cardOf)
            m.first = 0;
        s.cardOf = of, s.cardAt = s.readAt;
        m.paras = m.read.rich ? ParasOf(m.read.rich) : std::vector<h2::WinPara>();
    }
    m.act = std::clamp(m.act, 0, std::max(0, static_cast<int>(caughtfill::ActsOf(m).size()) - 1));
    return true;
}

// ---- the presses
bool Press(u32 ctl, const char* what)
{
    const bool ok = ctl && uiclick::Click(ctl);
    events::Push("menus caught %s %s", what, ok ? "ok" : "failed");
    if (!ok)
        GiveBack("a control of it takes no press"); // (its own cursor and the pad's walk work on it: nobody is held in it)
    return ok;
}
bool Close() { return Press(s.m.read.close, "close"); }
bool Give(int i)
{
    const std::vector<caughtfill::Act> acts = caughtfill::ActsOf(s.m);
    return s.now && i >= 0 && i < static_cast<int>(acts.size()) && Press(acts[static_cast<size_t>(i)].ctl, "act");
}
bool PressTab(int i) { return s.m.read.list && i >= 0 && i < static_cast<int>(s.m.read.tabs.size()) && (s.hand = -1, Press(s.m.read.tabs[static_cast<size_t>(i)].ctl, "tab")); }
bool PressRow(int i) { return s.m.read.list && i >= 0 && i < static_cast<int>(s.m.read.rows.size()) && (s.hand = i, Press(s.m.read.rows[static_cast<size_t>(i)].ctl, "row")); }
bool Turn(int by) { return s.m.read.scroll && (by < 0 ? s.m.above : s.m.below) > 0 && uiclick::Scroll(s.m.read.scroll, static_cast<float>(by), false, nullptr, nullptr) >= 0; }
// The wheel over the list: our panel's own rows first where it has room for fewer than the window shows, then the window's list; it chooses none
void Wheel(int by)
{
    h2game::Box b;
    int first = -1, last = -1;
    for (int i = 0; i < static_cast<int>(s.m.read.rows.size()); ++i)
        if (h2game::WindowBox(h2::kPartRow, 0, i, b, s.page))
            first = first < 0 ? i : first, last = i;
    if (first >= 0 && (by < 0 ? first > 0 : last + 1 < static_cast<int>(s.m.read.rows.size())))
        s.m.top = std::clamp(first + by, 0, static_cast<int>(s.m.read.rows.size()) - 1 - last + first);
    else if (Turn(by))
        s.m.top = first;
}
void StepRow(int by)
{
    const int n = static_cast<int>(s.m.read.rows.size()), to = s.m.focus < 0 ? 0 : s.m.focus + by;
    if (!n || s.pending >= 0)
        return;
    if (to < 0 || to >= n) // (its list moves a row on; the row at its end is pressed once it has)
        return void(Turn(by) && (s.pending = by < 0 ? 0 : n - 1, true));
    (void)PressRow(to);
}
void StepTab(int by)
{
    const int n = static_cast<int>(s.m.read.tabs.size());
    if (n < 2)
        return;
    const auto on = std::find_if(s.m.read.tabs.begin(), s.m.read.tabs.end(), [](const caughtfill::Tab& t) { return t.on; });
    (void)PressTab(on == s.m.read.tabs.end() ? 0 : (static_cast<int>(on - s.m.read.tabs.begin()) + by + n) % n);
}
// (what the hand does not take is the list's: its row, else its tab - a list class's alone, where choosing shows)
void Walk(caughtfill::Way w)
{
    s.m.top = -1;
    w = caughtfill::Step(s.m, w);
    if (w.down)
        StepRow(w.down);
    else if (w.right)
        StepTab(w.right);
}
// It opens on the tab the game opens it on; with nothing there, on the first that has something
void OpenOn()
{
    const std::vector<caughtfill::Tab>& t = s.m.read.tabs;
    const auto on = std::find_if(t.begin(), t.end(), [](const caughtfill::Tab& o) { return o.on; });
    if (std::exchange(s.opened, true) || on == t.end() || on->count != 0)
        return;
    if (const auto first = std::find_if(t.begin(), t.end(), [](const caughtfill::Tab& o) { return o.count > 0; }); first != t.end())
        (void)PressTab(static_cast<int>(first - t.begin()));
}
void ReadOn(int lines, bool round)
{
    h2game::Box b;
    if (!h2game::WindowBox(h2::kPartText, 0, -1, b, s.page))
        return;
    const int now = h2::WinHitOf(b.subject).index; // (as drawn: a turn past the end takes no turns back)
    int last = -1;
    for (int i = 0; round && h2game::WindowBox(h2::kPartTrack, 0, i, b, s.page); ++i)
        last = i;
    s.m.first = round && (last < 0 || now >= last) ? 0 : std::max(0, now + lines);
}

// ---- the driver's (h2_menukinds.h Page)
void Start(u32 root)
{
    s = State();
    s.root = root, s.readAt = flclock::WallMs64();
    if (!g_inputMade && views::device.NewPad)
        g_input.Init(), g_inputMade = true;
    g_input.Reset();
    s.mx = static_cast<float>(fl::MouseX()), s.my = static_cast<float>(fl::MouseY());
    s.dir[0] = s.dir[1] = s.dir[2] = s.dir[3] = true; // (a direction held as it came is no press of it)
}
Got CaughtFrame(u32 root, const h2menufill::Marks& marks, int own, std::vector<h2::Window>& out)
{
    if (s.root != root)
        Start(root);
    if (!Look(root) && !s.m.blind)
    {
        if (!s.none || flclock::WallMs64() - s.readAt > kBlindMs) // (it has a part now that we cannot give: its maker's from this frame on)
            return s.root = 0, Got::No;
        if (!s.ok)
            return Got::Nothing;
    }
    caughtfill::Keys k;
    k.pad = marks.pad;
    if (marks.pad)
    {
        k.close.glyph.Set(marks.glyph[h2menufill::kB]);
        k.give[0].glyph.Set(marks.glyph[h2menufill::kA]), k.give[1].glyph.Set(marks.glyph[h2menufill::kY]);
        k.prev.glyph.Set(glyphs::DL), k.next.glyph.Set(glyphs::DR);
        if (h2game::Box t; h2game::WindowBox(h2::kPartTrack, 0, 1, t, s.page)) // (its words run past it, as last drawn)
            k.more.glyph.Set(marks.glyph[h2menufill::kX]);
    }
    else
        k.close.key.Set(marks.key[h2menufill::kB]);
    // (where it stands is settled as it comes: the card over it may grow for a longer name, nothing else moves it)
    const float H = static_cast<float>(fl::ScreenHeight());
    if (h2game::Box b; !s.m.room && h2game::RowShare("card", b))
        s.m.under = std::max(s.m.under, b.y1 * H);
    for (const char* id : {"weapons", "pad"})
        if (h2game::Box b; !s.m.room && !s.drawn && h2game::RowShare(id, b))
            s.m.over = s.m.over > 0 ? std::min(s.m.over, b.y0 * H) : b.y0 * H;
    s.drawn = true;
    s.m.pointed = !marks.pad && s.hovers && s.hover.part == h2::kPartFilter ? s.hover.index : -1;
    h2::Window w = caughtfill::Describe(s.m, k, own);
    s.page = own, s.acts.clear();
    for (const h2::WinAct& a : w.acts)
        s.acts.push_back(a.id);
    const bool button = s.hover.part == h2::kPartRow || s.hover.part == h2::kPartFilter || s.hover.part == h2::kPartAct;
    if (!marks.pad && s.hovers && button)
        w.pointed = h2::WinSubject(s.hover), w.pressing = s.pressing;
    out.push_back(std::move(w));
    return Got::Yes;
}
bool CaughtDrew()
{
    h2game::Box b;
    const bool body = h2game::WindowBox(h2::kPartList, 0, -1, b, s.page) || h2game::WindowBox(h2::kPartGround, 0, -1, b, s.page);
    return s.root && body && (s.acts.empty() || h2game::WindowBox(h2::kPartAct, 0, 0, b, s.page));
}
void CaughtPanels(std::vector<h2game::Box>& out)
{
    h2game::Box b;
    const auto add = [&](int part, int index) {
        const bool there = h2game::WindowBox(part, 0, index, b, s.page) && b.x1 > b.x0 && b.y1 > b.y0;
        if (there)
            out.push_back(b);
        return there;
    };
    if (add(h2::kPartGround, -1)) // (a box, or the screen a pop-up has: everything of it lies in that)
        return;
    add(h2::kPartList, -1), add(h2::kPartCard, -1);
    for (int i = 0; i < static_cast<int>(s.acts.size()); ++i)
        add(h2::kPartAct, i);
}
void Mouse(const uikit::UiInput& u, bool settled, int wheel)
{
    s.mx = u.px, s.my = u.py;
    s.hovers = u.pointer && h2game::WindowAt(u.px, u.py, s.hover) && s.hover.window == s.page;
    s.pressing = s.hovers && u.held;
    if (!s.hovers)
        return;
    const h2::WinHit at = s.hover;
    if (u.held && at.part == h2::kPartTrack && !h2::IsListBar(at))
        return void(s.m.first = std::max(0, at.index));
    if (wheel)
        return void(at.part == h2::kPartCard || at.part == h2::kPartText || (at.part == h2::kPartTrack && !h2::IsListBar(at)) ? ReadOn(wheel, false) : (void)Wheel(wheel));
    if (!u.click || !settled || !(s.now || s.m.blind))
        return;
    if (at.part == h2::kPartAct && at.index >= 0 && at.index < static_cast<int>(s.acts.size()))
    {
        const std::string id = s.acts[static_cast<size_t>(at.index)];
        id == "close" ? (void)Close() : id == "read" ? ReadOn(kLines, true) : (void)Give(at.index); // (its acts stand first, in their order)
    }
    else if (at.part == h2::kPartCart)
        (void)Give(caughtfill::Given(s.m, 0));
    else if (at.part == h2::kPartFilter)
        (void)PressTab(at.index);
    else if (at.part == h2::kPartRow)
        (void)(s.m.read.list ? PressRow(at.index) : Give(at.index)); // (else its acts, a row each)
}
void Pad(float dt, const uikit::UiInput& u, const uikit::Input::PadExtra& x, bool settled)
{
    const bool dir[4] = {x.down[glyphs::DU], x.down[glyphs::DD], x.down[glyphs::DL], x.down[glyphs::DR]}; // (the stick beside it flies)
    const auto steps = [&](int a, int b, int way) {
        const int by = (dir[b] && !s.dir[b]) - (dir[a] && !s.dir[a]);
        return by + pageinput::Step(pageinput::kListRepeat, s.walk[way], dir[a] != dir[b], dt) * (dir[b] ? 1 : -1);
    };
    const int dy = steps(0, 1, 0), dx = steps(2, 3, 1);
    std::copy(dir, dir + 4, s.dir);
    // (the modifier held: its layer is the ship's, these buttons with it - controller_flight.cpp owns none of them then)
    if (lbmod::Offer layer; lbmod::view.offer && lbmod::view.offer(layer) && layer.on && layer.held)
        return void(s.walk[0] = s.walk[1] = {});
    if (!(s.now || s.m.blind))
        return;
    if (settled && u.back)
        return void(Close());
    if (settled && (u.accept || x.y))
        if (const int i = caughtfill::Given(s.m, u.accept ? 0 : 1); i >= 0)
            return void(Give(i));
    const auto one = [](int by) { return by > 0 ? 1 : by < 0 ? -1 : 0; };
    if (dx || dy)
        Walk({one(dy), one(dx)});
    if (x.x)
        ReadOn(kLines, true);
}
void CaughtStep(u32 root, float dt, bool pad, bool settled, int wheel)
{
    if (s.root != root)
        return;
    uikit::UiInput u = g_input.Poll(dt, false);
    u.held = u.held || dimouse::ButtonDown(0), u.click = u.held && !s.button, s.button = u.held; // (either way the game's button comes: h2_ask.cpp)
    const uikit::Input::PadExtra x = g_input.Extra();
    std::vector<int> keys;
    keys.swap(s.keys);
    if (!Look(root) && !s.m.blind) // (gone this moment, or filled anew: no press on what may be old)
        return;
    if (s.now && !s.opened)
        OpenOn();
    if (s.pending >= 0)
        (void)PressRow(std::exchange(s.pending, -1));
    if (pad)
        s.hovers = false, Pad(dt, u, x, settled);
    else
        Mouse(u, settled, wheel);
    for (const int vk : keys)
        if (vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT)
            Walk({(vk == VK_DOWN) - (vk == VK_UP), (vk == VK_RIGHT) - (vk == VK_LEFT)});
        else if (vk == VK_PRIOR || vk == VK_NEXT)
            ReadOn(vk == VK_NEXT ? kLines : -kLines, false);
        else if (settled)
            return void(Close());
}
bool CaughtKey(int vk, bool down)
{
    const auto held = std::find(s.down.begin(), s.down.end(), vk);
    const bool again = held != s.down.end();
    if (!down)
        return again && (s.down.erase(held), true);
    const bool esc = vk == VK_ESCAPE || vk == gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE), arrow = vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN;
    // (a key that flies the ship is the window's while the pointer is on it alone, as over the trade)
    // (docked every key is its own, as every pop-up's)
    const bool room = HoldsRoom(), over = room || Over(s.mx, s.my);
    if (!esc && !(arrow && (over || !gamekeys::Used(vk))) && !((vk == VK_PRIOR || vk == VK_NEXT) && over))
        return false;
    if (!again)
        s.down.push_back(vk);
    if (!esc || !again)
        s.keys.push_back(esc ? VK_ESCAPE : vk);
    return true;
}
std::string CaughtStatus()
{
    std::ostringstream o;
    const caughtfill::Read& r = s.m.read;
    o << " title=[" << uikit::Narrow(r.title) << "] now=" << s.now << " why=[" << s.why << "] focus=" << s.m.focus << " above=" << s.m.above << " below=" << s.m.below << " card=["
      << uikit::Narrow(r.cardName) << "] paras=" << s.m.paras.size() << " first=" << s.m.first << " foot=[" << uikit::Narrow(r.foot) << "]";
    o << " blind=" << s.m.blind << " room=" << s.m.room << " close=" << (r.close != 0) << " left=[" << s.left << "]";
    for (const std::wstring& l : r.lines)
        o << "\n  line " << uikit::Narrow(l);
    for (const caughtfill::Act& a : caughtfill::ActsOf(s.m))
        o << "\n  act " << uikit::Narrow(a.word);
    for (const caughtfill::Tab& t : r.tabs)
        o << "\n  tab " << (t.on ? "*" : " ") << uikit::Narrow(t.word) << " | " << t.icon;
    for (const caughtfill::Row& row : r.rows)
    {
        o << "\n  row " << (row.on ? "*" : " ") << uikit::Narrow(row.name);
        for (const std::wstring& c : row.cells)
            o << " | " << uikit::Narrow(c);
        o << " | " << row.share << " | " << row.picture;
    }
    return o.str();
}
bool CaughtAct(int i, const std::string& act)
{
    return act == "close" ? Close() : act == "tab" ? PressTab(i) : act == "row" ? PressRow(i) : act == "step" ? (StepRow(i), true) : act == "act" ? Give(i) : false;
}
void CaughtGone() { s = State(); }
Got CaughtRead(u32 root, const Hand&, h2menufill::Menu&) // (asked by the driver alone, of a window given back: can it be read now)
{
    std::vector<Control> all;
    caughtfill::Read r;
    std::string why;
    Walk(root, false, all, 0);
    return caughtfill::Sort(all, Called(root), ListClass(root), r, why) ? Got::Yes : Got::No;
}
bool CaughtDo(u32, const char*, const h2menufill::Row*) { return false; }
constexpr Page kCaughtPage = {CaughtFrame, CaughtDrew, CaughtStep, CaughtKey, CaughtStatus, CaughtAct, CaughtPanels};

// ---- the claim: the game's window out of sight while HUD 2 stands for it (pagerun.h Ground)
void Init(void*) {}
bool ReadNothing(void*, u32) { return true; }
void Visit(const void*, page::FieldVisitor& v) { v.Field("stands", s.root != 0); }
void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }
bool Claims(u32 root) { return TakesCaught(root); }
// ... whether it can be drawn here, asked in its first frame and before it is hidden: one that cannot never goes away for a moment. (None of it to be
// read: ours, which says so.) Asked once a frame, till it stands
bool Fits(u32 root)
{
    if (s.root == root && s.ok)
        return true;
    struct Asked
    {
        u32 root, frame;
        bool fits;
        std::string why;
    };
    static std::vector<Asked> asked;
    const u32 now = coreframe::g_frame;
    asked.erase(std::remove_if(asked.begin(), asked.end(), [&](const Asked& a) { return now - a.frame > 1; }), asked.end());
    const auto a = std::find_if(asked.begin(), asked.end(), [&](const Asked& o) { return o.root == root; });
    if (a != asked.end() && a->frame == now)
        return a->fits;
    std::vector<Control> all;
    caughtfill::Read r;
    std::string why;
    if (!g_blindTest)
        Walk(root, false, all, 0);
    const bool fits = all.empty() || caughtfill::Sort(all, Called(root), ListClass(root), r, why);
    if (!fits && (a == asked.end() || a->why != why))
        Log("hud2 menus: the window %s stays as its maker drew it: %s", uikit::Narrow(Called(root)).c_str(), why.c_str());
    if (a != asked.end())
        *a = {root, now, fits, why};
    else
        asked.push_back({root, now, fits, why});
    return fits;
}
} // namespace

// The one window drawn here: the last opened of those that stand and are ours to draw, over a flight or a room's page
bool TakesCaught(u32 root)
{
    const Win* const w = WinOf(root);
    if (!w || !Takes(root))
        return false;
    const gamemode::Mode m = gamemode::Detect(nullptr, nullptr);
    if (!(m == gamemode::Mode::Docked ? hud2::DockStands() : m == gamemode::Mode::Space || m == gamemode::Mode::SpaceUi))
        return false;
    const auto ours = [](const Win& o) { return o.fam == kFamCaught && Valid(o.root, o.vt) && Shown(o.root) && Takes(o.root) && Fits(o.root); };
    for (size_t i = g_wins.size(); i-- > 0;)
        if (ours(g_wins[i]))
            return g_wins[i].root == root;
    return false;
}

const Kind kCaught = {"caught", nullptr, CaughtRead, CaughtDo, nullptr, CaughtGone, &kCaughtPage};
static const page::DialogDesc kCaughtClaim = {
    {"caught", "menus", page::Kind::Dialog, {nullptr, "", Claims, nullptr}, page::Park::Sight, page::Pause::None, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr, 0, nullptr},
    {sizeof(int), Init, ReadNothing, nullptr, Visit, nullptr, 0, nullptr},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kCaughtClaim);
} // namespace h2menus
