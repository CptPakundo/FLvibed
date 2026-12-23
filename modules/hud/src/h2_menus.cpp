// The game's menus drawn by HUD 2: h2_menus.h. This is the one driver; what each menu says and does: h2_menus_columns.cpp, h2_menus_saves.cpp.
#include "h2_menus.h"

#include "binds_screen.h"
#include "dimouse.h"
#include "game/gamekeys.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/render.h"
#include "game/screens/nnhelp_screen.h"
#include "h2/h2_sight.h"
#include "h2_ask.h"
#include "h2_dockhand.h" // (a list under the mouse: WheelTop, SecondClick)
#include "h2_fronttitle.h"
#include "h2_game.h"
#include "h2_listbar.h"
#include "h2_menus_small.h"
#include "hud2.h"
#include "hud2_impl.h"
#include "log.h"
#include "pages/sight.h"
#include "skinchip.h"
#include "ui/glyphs.h"
#include "ui/hud_door.h"
#include "ui/hud_rows.h"
#include "ui/options_page.h"
#include "ui/uikit.h"
#include "str.h"
#include "ui/views.h"
#include "ui/winplates.h"
#include "uiskin.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <sstream>
#include <vector>

namespace h2menus
{
using namespace winplates;
using h2menufill::Menu;
using h2menufill::Row;

std::wstring Upper(std::wstring s)
{
    return str::Upper(std::move(s));
}
bool PlaceOf(u32 ctl, h2::WinPoint& at)
{
    Box b;
    if (!RectOf(ctl, b) || !b.box)
        return false;
    at = {b.x0, b.y0, b.x1, b.y1};
    return !at.Empty();
}
std::vector<h2::WinPara> ParasOf(u32 ctl, bool air)
{
    std::vector<inforules::Para> in;
    std::vector<h2::WinPara> out;
    if (!ctl || !infobody::ReadText(ctl, in))
        return out;
    for (const inforules::Para& p : in)
        if (!p.Empty())
        {
            const bool head = std::all_of(p.runs.begin(), p.runs.end(), [](const inforules::Run& r) { return r.heading || r.text.empty(); });
            if (head && !out.empty() && out.back().head) // (it has nothing to say under that one)
                out.pop_back();
            out.push_back({{(head && air && !out.empty() ? L"\n" : L"") + (head ? Upper(p.Text()) : p.Text()), h2::kToneWord}, head});
        }
    if (!out.empty() && out.back().head)
        out.pop_back();
    return out;
}

namespace
{
constexpr ULONGLONG kDeafMs = 250; // (h2_ask.cpp's: a press already on its way takes nothing)
constexpr float kMissS = 1.5f;      // asked for so long and never drawn: the game's window again (h2_ask.cpp's)
constexpr float kSlideS = 4;        // nothing to show for so long: the game's window again (its screen slides about 2 s, docs\game\menus.md)
constexpr ULONGLONG kBackMs = 4000; // a page's BACK: its menu stands by then (the pause menu in the same held moment, the main menu after a slide)
constexpr int kPage = 10;           // the rows Page Up and Page Down, the pad's triggers go by

const Kind* const kKinds[] = {&kPause, &kSaves, &kFrontLoad, &kMainMenu, &kOptions, &kServers,
                              // (multiplayer's other pages)
                              &kAccount, &kCharacters, &kCreate,
                              // (over the flight)
                              &kTrade};
const Kind* KindOf(u32 root)
{
    u32 vt = 0;
    if (root && R32(root, vt))
        for (const Kind* k : kKinds)
            if (k->vt->is(vt))
                return k;
    return std::any_of(g_wins.begin(), g_wins.end(), [&](const Win& w) { return w.root == root && w.fam == kFamCaught; }) ? &kCaught : nullptr;
}

bool IsLive(const Kind* k) { return k && k->page && k->page->Panels; } // (h2_menukinds.h Page)
bool Docked() { return fl::PlayerBase() != 0; }

constexpr const char* kAsked = "menus"; // (our question's name: h2_ask.h Own)
struct Left // a menu given back to the game: until its window closes, or HUD 2 could draw it again (Again; the main menu's never closes)
{
    u32 root;
    bool place; // for want of a button's place
};
struct State
{
    u32 root = 0; // the menu that stands
    const Kind* kind = nullptr;
    ULONGLONG since = 0;
    int frames = 0;
    bool drew = false, nothing = false, undrawn = false; // (undrawn: asked for, and its pass had no place of it)
    float idle = 0, miss = 0; // s with nothing to show, s undrawn
    Menu menu; // as drawn last
    int focus = -1, page = 0, lane = 0; // (which of the windows drawn its page and its prompts are)
    int head = -1;               // a table's head in hand in place of the row
    const Page* shape = nullptr; // the page that stood as the menu was read last
    float scroll = -1;
    int read = 0;                // the line at the top of a table's or a form's card
    std::wstring said;           // ... of the one it was scrolled in
    int down = -1, downAct = -1; // the row, the prompt the mouse went down on
    std::vector<Left> refused;   // those HUD 2 could not draw
    bool could = false;          // HUD 2 can draw one now and nothing of ours covers it
    std::string want;            // the row the hand goes to (HandTo)
    u32 left = 0;                // the menu that was open before, and its choice: it comes back with that one in hand
    std::string leftAt;
    u32 under = 0;               // the list that went out of sight and is not closed (under a box of the game's we could not draw), and its row:
    std::string underAt;         // ... it comes back with that one in hand
    ULONGLONG backAt = 0;  // a page's BACK (HandBack)
    std::vector<int> held; // the keys whose press was taken: their releases too
    u32 mouse = 0;
    float mx = -1, my = -1;
    void* pad = nullptr;
    bool dir[4] = {};
    float walk = 0, reel = 0; // a held direction's, the right stick's time to its next step
    h2dock::Clicks clicks;
    float clock = 0;
    bool wheel = false;
    std::vector<h2game::Box> panels; // (a live one's, as drawn last)
} g;
h2game::ListBar g_bar; // (the list's position bar under the mouse)

bool Draws() { return uiskin::On() && huddoor::FlightHud() && !h2game::StoodDown() && h2game::Stands(h2game::kPartWindows, "window0"); }
int Count() { return static_cast<int>(g.menu.rows.size()); }
// The shape of its own that stands now: a small page over the menu, or its kind's
const Page* PageNow() { return !g.root || !g.kind ? nullptr : SmallPage() ? SmallPage() : g.kind->page; }
const Row* InHand() { return g.focus >= 0 && g.focus < Count() ? &g.menu.rows[static_cast<size_t>(g.focus)] : nullptr; }
bool Refused(u32 root)
{
    return std::any_of(g.refused.begin(), g.refused.end(), [&](const Left& l) { return l.root == root; });
}
bool g_undrawnTest = false; // TEST ONLY `uiskin menus undrawn|draw`

u32 Standing()
{
    u32 live = 0; // (one that has the whole screen stands over it)
    for (size_t i = g_wins.size(); i-- > 0;)
        if (const Win& w = g_wins[i]; Valid(w.root, w.vt) && Shown(w.root) && sight::Out(w.root))
            if (const Kind* const k = KindOf(w.root); k && !IsLive(k))
                return w.root;
            else if (k && !live)
                live = w.root;
    return live;
}
bool Alive(u32 root)
{
    return std::any_of(g_wins.begin(), g_wins.end(), [&](const Win& w) { return w.root == root && Valid(w.root, w.vt); });
}
bool Follow(u32 root)
{
    if (root != g.root)
    {
        if (g.root && (g.kind == &kPause || g.kind == &kMainMenu) && InHand())
            g.left = g.root, g.leftAt = InHand()->id;
        else if (g.root && g.menu.list && InHand())
            g.under = g.root, g.underAt = InHand()->id;
        if (g.kind && g.kind->Gone)
            g.kind->Gone();
        CloseSmall();
        g.root = root, g.kind = KindOf(root), g.since = flclock::WallMs64(), g.frames = 0, g.drew = g.nothing = g.undrawn = false, g.idle = g.miss = 0;
        g.focus = g.head = g.down = g.downAct = -1, g.shape = nullptr, g.scroll = -1, g.read = 0, g.walk = g.reel = 0, g.menu = Menu(), g.want.clear(), g.panels.clear();
        h2ask::Withdraw(kAsked);
        const bool shut = g.kind == &kMainMenu && (g.leftAt == "options" || g.leftAt == "multiplayer"); // (the game's own pages: however long he was in them)
        if ((g.kind == &kPause || g.kind == &kMainMenu) && (g.left == root || g.since - g.backAt < kBackMs || shut))
            g.want = g.leftAt;
        else if (root && g.under == root)
            g.want = g.underAt;
        g.backAt = g.kind ? 0 : g.backAt;
    }
    if (g.left && g.left != g.root && !Alive(g.left)) // (closed for good: the next one at its address starts at its first choice)
        g.left = 0;
    if (g.under && (g.under == g.root || !Alive(g.under)))
        g.under = 0;
    return root != 0;
}
void Refuse(const char* why, bool place = false)
{
    Log("hud2 menus: the %s menu left to the game (%s)", g.kind ? g.kind->name : "?", why);
    if (!Refused(g.root))
        g.refused.push_back({g.root, place});
    g.drew = g.undrawn = false, g.miss = 0, g.panels.clear();
}
h2menufill::Marks MarksOf(bool pad)
{
    h2menufill::Marks k;
    k.pad = pad;
    k.glyph[h2menufill::kA] = glyphs::Menu(glyphs::A), k.glyph[h2menufill::kB] = glyphs::Menu(glyphs::B);
    k.glyph[h2menufill::kX] = glyphs::X, k.glyph[h2menufill::kY] = glyphs::Y, k.glyph[h2menufill::kStart] = glyphs::MENU, k.glyph[h2menufill::kView] = glyphs::VIEW;
    k.key[h2menufill::kA] = gamekeys::Word(fl::USER_ENTER, VK_RETURN), k.key[h2menufill::kB] = gamekeys::Word(fl::USER_CANCEL, VK_ESCAPE);
    k.key[h2menufill::kX] = L"DEL", k.key[h2menufill::kY] = L"TAB";
    return k;
}
// Something of ours that a menu opened, or that came over it, with its own prompts: the keyboard, the choice of a new game, FLvibed's options
bool Over() { return views::OskOpen() || views::StartOpen() || options_page::IsOpen(); }
// ... or the bindings screen, which takes every other window out of the frame (binds_screen.cpp Frame): not drawn under one of these is no miss
// (over the flight: a Neural Net page in the flight's place too, whose frame is its own)
bool Covered() { return Over() || h2binds::IsOpen() || (IsLive(g.kind) && !Docked() && hud2::DockStands()); }
// Those given back that are taken up again: what covered them has gone or HUD 2 can draw again (one try each time, kMissS long), or the
// button without a place has it now
void Again()
{
    const bool could = Draws() && !Covered(), came = could && !g.could;
    g.could = could;
    g.refused.erase(std::remove_if(g.refused.begin(), g.refused.end(),
                                   [&](const Left& l) {
                                       if (!std::any_of(g_wins.begin(), g_wins.end(), [&](const Win& w) { return w.root == l.root && Valid(w.root, w.vt) && Shown(w.root); }))
                                           return true;
                                       const Kind* const k = KindOf(l.root);
                                       Menu now;
                                       const bool again = came || (could && l.place && k && k->Read(l.root, {}, now) == Got::Yes);
                                       if (again)
                                           Log("hud2 menus: the %s menu taken up again", k ? k->name : "?");
                                       return again;
                                   }),
                    g.refused.end());
}
// ... or a question: it has the presses (the keyboard's are the pad's alone: Pad)
bool Elsewhere() { return h2ask::Due() || h2ask::Left() || views::StartOpen() || options_page::IsOpen(); }
// A press counts: the menu drawn for a moment, nothing over it
bool Settled() { return g.root && g.drew && Shown(g.root) && !Elsewhere() && flclock::WallMs64() - g.since >= kDeafMs; }

bool Do(const std::string& act)
{
    if (!g.root || !g.kind)
        return false;
    g.since = flclock::WallMs64(); // (one press, one choice: the window it opens may take a frame to stand)
    if (!g.menu.list && act == h2menufill::kActBack)
        g.focus = g.menu.back;
    Row head;
    head.code = g.head;
    const Row* const r = g.head >= 0 ? &head : InHand();
    if (r && r->off)
        return false;
    const Row copy = r ? *r : Row(); // (what it does may close the menu)
    if (r && !g.menu.list) // (where the hand stands again as it comes back)
        g.left = g.root, g.leftAt = copy.id;
    return g.kind->Do(g.root, g.menu.list ? act.c_str() : h2menufill::kActTake, r ? &copy : nullptr);
}
bool Give(int button)
{
    const h2menufill::Act* a = h2menufill::ActOn(g.menu, button);
    if (!a && button == h2menufill::kStart && !g.menu.list) // (the pause menu's own button closes it)
        a = h2menufill::ActOn(g.menu, h2menufill::kB);
    return a && Do(std::string(a->id));
}
int Columns() { return static_cast<int>(g.menu.cols.size()); }
void Move(int by, bool round)
{
    if (g.head >= 0) // (under the heads the first row, over them the last)
    {
        if (Count())
            g.focus = by > 0 ? 0 : Count() - 1, g.head = -1, g.scroll = -1;
        return;
    }
    if (Columns() && round && (Count() == 0 || g.focus + by < 0 || g.focus + by >= Count())) // (the heads stand between the last row and the first)
    {
        const auto by1 = std::find_if(g.menu.cols.begin(), g.menu.cols.end(), [](const h2::WinCol& c) { return c.sort != 0; });
        return void(g.head = by1 == g.menu.cols.end() ? 0 : static_cast<int>(by1 - g.menu.cols.begin()));
    }
    g.focus = h2menufill::Step(g.focus, Count(), by, round), g.scroll = -1;
}
void Across(int by) // along a table's heads
{
    if (g.head >= 0 && Columns())
        g.head = (g.head + by + Columns()) % Columns();
}
// A list moved without its hand: from the row that stands at its top
void Scroll(int notches)
{
    h2game::Box b;
    if (notches && g.menu.list && h2game::WindowBox(h2::kPartList, 0, -1, b, g.page))
        g.scroll = h2dock::WheelTop(h2::WinHitOf(b.subject).index, notches, Count());
}
// A card's words are longer than its room (it has a bar then)
bool LongCard()
{
    h2game::Box b;
    return (Columns() || g.menu.form) && h2game::WindowBox(h2::kPartTrack, 0, -1, b, g.page);
}
// ... scrolled: from the line the last frame drew at their top, so a turn past their end takes no turns back
void ReadOn(int lines)
{
    h2game::Box b;
    if (lines && h2game::WindowBox(h2::kPartText, 0, -1, b, g.page))
        g.read = std::max(0, h2::WinHitOf(b.subject).index + lines);
}
// The pad's right stick: a long card's words, else the list
void Reel(int notches) { LongCard() ? ReadOn(notches) : Scroll(notches); }
// The wheel: what the pointer is on; a form has no list to turn
void Wheel(int notches, float x, float y)
{
    h2::WinHit at;
    const bool card = g.menu.form || (notches && h2game::WindowAt(x, y, at) && at.window == g.page && (at.part == h2::kPartText || at.part == h2::kPartTrack || at.part == h2::kPartCard));
    card && LongCard() ? ReadOn(notches) : Scroll(notches);
}

constexpr float kWalkDelay = 0.4f, kWalkStep = 0.11f, kWalkFast = 0.04f, kFastAfter = 1.5f; // (a held direction, as the pad walks the game's own menus: controller_menus.cpp g_navRepeat; faster down a long list)
// The steps of a frame: a press (`fresh`), and on while held
int Walk(const bool (&dir)[4], float dt, bool& fresh)
{
    static float heldFor = 0;
    int by = 0;
    const bool on = dir[0] != dir[1];
    fresh = (dir[0] && !g.dir[0]) || (dir[1] && !g.dir[1]);
    if (fresh)
        g.walk = kWalkDelay, heldFor = 0, by = dir[0] && !g.dir[0] ? -1 : 1;
    else if (heldFor += dt; on && g.walk > 0 && (g.walk -= dt) <= 0)
        g.walk = heldFor > kFastAfter ? kWalkFast : kWalkStep, by = dir[0] ? -1 : 1;
    if (!dir[0] && !dir[1])
        g.walk = 0;
    std::copy(dir, dir + 4, g.dir);
    return by;
}
void HoldWheel(bool on) // (said again each frame: a docked page under the menu lets go of it as it stands down)
{
    if ((on || g.wheel) && hostcalls::g.HoldRealWheel)
        hostcalls::g.HoldRealWheel(on);
    g.wheel = on;
}

void Mouse(u32 went, u32 rose, float x, float y, bool moved)
{
    h2::WinHit at;
    if (g_bar.Step(went != 0 && g.drew && Settled(), (g.mouse & 1u) != 0, x, y, g.scroll)) // (a list's position bar, held)
        return void(g.down = g.downAct = -1);
    const bool on = g.drew && h2game::WindowAt(x, y, at);
    const int row = on && at.window == g.page && at.part == h2::kPartRow && at.index < Count() ? at.index : -1, act = on && at.window == g.lane && at.part == h2::kPartAct ? at.index : -1;
    if (row >= 0 && (g.menu.list ? went != 0 : moved || went))
        g.focus = row, g.head = -1;
    if (went && on && at.window == g.page && at.part == h2::kPartHead && at.index < Columns() && Settled()) // (sorted by it; the hand stays on its row)
    {
        Row head;
        head.code = at.index;
        (void)g.kind->Do(g.root, h2menufill::kActSort, &head);
    }
    if (went && Settled())
        g.down = row, g.downAct = act;
    if (!rose)
        return;
    // (taken as the button comes up where it went down: no press of it is left for what the choice leads to)
    const int took = g.down, tookAct = g.downAct;
    g.down = g.downAct = -1;
    if (took >= 0 && took == row)
    {
        // (a field's second click marks a word in it: no press of its SAVE)
        if ((!g.menu.list || (!g.menu.rows[static_cast<size_t>(row)].field && h2dock::SecondClick(g.clicks, 0, row, g.clock))) && Settled())
            (void)Give(h2menufill::kA);
    }
    else if (tookAct >= 0 && tookAct == act && tookAct < static_cast<int>(g.menu.acts.size()) && Settled())
        (void)Do(std::string(g.menu.acts[static_cast<size_t>(tookAct)].id));
}
void Pad(float dt)
{
    if (!g.pad && views::device.NewPad)
        g.pad = views::device.NewPad();
    if (!g.pad || !views::device.Poll)
        return;
    uikit::PadRead p;
    views::device.Poll(g.pad, dt, p);
    uikit::Input::PadExtra x = {};
    if (views::device.Extra)
        views::device.Extra(g.pad, x);
    if (views::OskOpen()) // (the keyboard has the pad; the press that closes it takes nothing here)
        return void(g.since = flclock::WallMs64());
    bool fresh = false;
    if (g.frames > 1 && (p.dir[2] || p.dir[3]) && !(g.dir[2] || g.dir[3]))
        Across(p.dir[2] ? -1 : 1);
    if (const int by = Walk(p.dir, dt, fresh); by && g.frames > 1)
        Move(by, fresh);
    if (g.menu.list)
    {
        if (p.pageUp || p.pageDown)
            Move(p.pageUp ? -kPage : kPage, false);
        const bool reel = fabsf(x.ry) > 0.5f;
        if (reel && (g.reel -= dt) <= 0)
            g.reel = kWalkStep, Reel(x.ry > 0 ? -1 : 1);
        g.reel = reel ? g.reel : 0;
    }
    if (!Settled())
        return;
    const bool pressed[h2menufill::kButtons] = {p.accept, p.back, x.x, x.y, x.menu, x.view};
    for (int b = 0; b < h2menufill::kButtons; ++b)
        if (pressed[b])
            return void(Give(b));
}
} // namespace

void HandTo(const std::string& row) { g.want = row; }
void HandBack() { g.backAt = flclock::WallMs64(); }
bool AskFirst(const std::wstring& title, const std::wstring& line, const std::wstring& word, std::function<void()> yes)
{
    h2ask::Own q;
    q.id = kAsked, q.title = title, q.line = line, q.risk = true;
    q.answers = {{word, std::move(yes)}, {L"CANCEL", nullptr}};
    return h2ask::Ask(std::move(q));
}

bool Due()
{
    const Kind* const k = KindOf(Standing());
    return k && !IsLive(k);
}
bool RunsOn() { return hud2::ModalUp() && !fl::GamePaused(); } // (ModalUp: a modal menu over the flight, the last under-HUD pass's, coreframe.cpp)
const std::vector<h2game::Box>& Panels() { return g.panels; }
bool Over(float x, float y)
{
    return std::any_of(g.panels.begin(), g.panels.end(), [&](const h2game::Box& b) { return x >= b.x0 && x < b.x1 && y >= b.y0 && y < b.y1; });
}

// which page a menu's middle window shows (h2_window.h Window::shows): the menu, a small page over it, its tab; the others stand over a change
static std::string PageOf(const h2::Window& w)
{
    return w.id != h2menufill::kId ? std::string() : std::string(g.kind ? g.kind->name : "") + (SmallPage() ? " small " : " ") + w.shows;
}
void Frame(h2::Model& m, bool pad)
{
    const auto mine = [](const h2::Window& w) { return w.id.compare(0, 4, h2menufill::kId) == 0; };
    m.windows.erase(std::remove_if(m.windows.begin(), m.windows.end(), mine), m.windows.end());
    if (!Follow(Standing()))
        return;
    const bool over = Over();
    if (views::device.SetPrompts && !over && !IsLive(g.kind)) // (its own lane says them)
        views::device.SetPrompts("menus", nullptr, 0, false, 20);
    Menu now;
    const Row* const had = InHand();
    const Page* const page = PageNow();
    if (page != g.shape) // (the press that closed a small page takes nothing on the menu under it)
        g.shape = page, g.since = flclock::WallMs64(), g.down = g.downAct = -1;
    std::vector<h2::Window> shape;
    const Got got = page     ? page->Frame(g.root, MarksOf(pad), static_cast<int>(m.windows.size()), shape)
                    : g.kind ? g.kind->Read(g.root, {had ? had->id : std::string(), pad, g.head}, now)
                             : Got::No;
    if (got == Got::No)
        return Refuse("it cannot be read");
    g.nothing = got == Got::Nothing;
    if (g.nothing && g.idle > kSlideS)
        return Refuse("a button of it has no place", true);
    if (g.nothing)
        return void((g.menu = Menu(), g.since = flclock::WallMs64()));
    g.idle = 0;
    if (page)
    {
        ++g.frames;
        m.input.device.Set(pad ? h2::kDevicePad : h2::kDeviceKeys), m.input.family.Set(static_cast<int>(glyphs::Current()));
        h2front::PlaceTitle(shape, h2menufill::kPlaceId);
        for (h2::Window& w : shape) // (a page of it, Options too, over a flight the game runs on behind: see-through, OW 2455)
            w.runsOn = RunsOn(), w.shows = PageOf(w);
        std::move(shape.begin(), shape.end(), std::back_inserter(m.windows));
        if (page->Says && !over)
            page->Says(m);
        return;
    }
    if (!now.list)
        h2menufill::Order(now), h2menufill::ColumnActs(now);
    // (a row that came or went keeps the hand on the one it was on; that one gone, the hand takes the one in its place)
    const std::string at = !g.want.empty() ? g.want : had ? had->id : std::string();
    const int was = g.focus;
    g.menu = std::move(now), g.focus = Count() ? std::clamp(was, 0, Count() - 1) : -1;
    for (int i = 0; i < Count(); ++i)
        if (!at.empty() && g.menu.rows[static_cast<size_t>(i)].id == at)
        {
            if (!g.want.empty())
                g.want.clear(), g.scroll = -1;
            g.focus = i;
        }
    if (g.menu.cols.size() || g.menu.form) // (another one's words start at their first line)
    {
        const std::wstring said = g.menu.card.name.s + (g.menu.card.paras.empty() ? L"" : g.menu.card.paras.front().text.s);
        g.read = said == g.said ? g.read : 0, g.said = said, g.menu.card.first = g.read;
    }
    ++g.frames;
    m.input.device.Set(pad ? h2::kDevicePad : h2::kDeviceKeys), m.input.family.Set(static_cast<int>(glyphs::Current())); // (a menu's frame has read no ship: no device either)
    if (g.kind->vt == &exe::VtGameLoadScreen && m.given.house.empty()) // (after a death, no ship and no base to say it: the lost ship's, as the LOG page under it)
        h2game::HouseFill(m);
    const int own = static_cast<int>(m.windows.size());
    h2menufill::Drawn d = h2menufill::Describe(g.menu, g.focus, !g.menu.list && g.down == g.focus ? g.down : -1, g.scroll, MarksOf(pad), own, g.head);
    g.page = own + d.page, g.lane = own + d.lane;
    if (const h2::WinHit at = h2game::PointedNow(); g.menu.list && (g_bar.Held() || (!pad && h2::IsListBar(at))))
        g_bar.Light(d.windows[static_cast<size_t>(d.page)], g.page, at, false);
    if (over)
        d.windows[static_cast<size_t>(d.lane)].acts.clear();
    h2front::PlaceTitle(d.windows, h2menufill::kPlaceId);
    const bool runsOn = RunsOn(); // (over a flight the game runs on behind - a server's: see-through, OW 2455)
    for (h2::Window& w : d.windows)
        w.runsOn = runsOn, w.shows = PageOf(w), m.windows.push_back(std::move(w));
}

void Drawn()
{
    g.panels.clear();
    if (!g.root || g.nothing || !sight::Out(g.root) || Refused(g.root))
        return void(g.drew = g.undrawn = false);
    h2game::Box b;
    const Page* const page = PageNow();
    g.drew = page ? page->Drew() : g.menu.list ? h2game::WindowBox(h2::kPartList, 0, -1, b, g.page) : Count() > 0;
    for (int i = 0; !page && !g.menu.list && i < Count(); ++i)
        g.drew = h2game::WindowBox(h2::kPartRow, 0, i, b, g.page) && g.drew;
    g.drew = g.drew && !g_undrawnTest, g.undrawn = !g.drew; // (how long: Update)
    SmallDrawn(page && g.drew);
    if (g.drew && IsLive(g.kind))
        page->Panels(g.panels);
}

void Under(void* device)
{
    // (as dark as the panes beside it over the same scene: compared, 20 Dec; Dark Mode's panes are black, and so is it)
    const u32 ground = (hudrows::darkMode ? 0xFF000000 : 0xD8000000) | h2::GroundRgb(hudrows::darkMode, 0x060D26);
    h2game::Box b;
    if (!device || !g.root || !g.drew || !g.menu.figure || !sight::Out(g.root) || !h2game::WindowBox(h2::kPartView, h2menufill::kFigureCard, 0, b, g.page))
        return;
    render::SetDevice(device);
    if (!render::BeginPlain())
        return;
    const float cut = roundf(static_cast<float>(fl::ScreenHeight()) * 0.011f); // (its frame's corners)
    render::Box(b.x0, b.y0 + cut, b.x1 - b.x0, b.y1 - b.y0 - 2 * cut, ground);
    for (float i = 0; i < cut; ++i)
        for (const float y : {b.y0 + i, b.y1 - 1 - i})
            render::Box(b.x0 + cut - i, y, b.x1 - b.x0 - 2 * (cut - i), 1, ground);
    render::End(false);
}

void Update(float dt, bool pad)
{
    const u32 buttons = (fl::MouseButtons() & 1u) | (dimouse::ButtonDown(0) ? 1u : 0u), went = buttons & ~g.mouse, rose = g.mouse & ~buttons;
    const float x = static_cast<float>(fl::MouseX()), y = static_cast<float>(fl::MouseY());
    const bool moved = x != g.mx || y != g.my;
    g.mouse = buttons, g.mx = x, g.my = y, g.clock += dt;
    const u32 stands = Standing();
    Again();
    if (stands != g.root)
        (void)Follow(0); // (a new one is Frame's to take up)
    OptionsFrame();
    const bool covered = Covered();
    const float step = std::min(dt, 0.1f); // (a load's long frame is no wait)
    g.idle = !g.nothing || covered ? 0 : g.idle + step, g.miss = !g.undrawn || covered || h2game::Waits() ? 0 : g.miss + step;
    if (g.root && g.miss > kMissS)
        Refuse("HUD 2 did not draw it");
    const Page* const page = PageNow();
    const bool live = IsLive(g.kind);
    if (live && covered) // (no frame of the flight has it, so it hears nothing)
        g.drew = false, g.panels.clear();
    const bool list = g.root && g.drew && (g.menu.list || (page && (!live || Over(x, y)))); // (beside a live one's panels the wheel is the ship's)
    const int notches = list && hostcalls::g.RealMouseWheel ? -hostcalls::g.RealMouseWheel() : 0;
    HoldWheel(list);
    if (!g.root)
        return;
    if (g.drew && (!live || Docked())) // (nothing under it gets a click; a live one's panels over the flight: hud2.cpp CorePass)
    {
        skinchip::HotBegin();
        (void)skinchip::Hot({0, 0, static_cast<float>(fl::ScreenWidth()), static_cast<float>(fl::ScreenHeight())}, [](int) {}, 0);
    }
    if (!page && g.kind && g.kind->Says && (!Elsewhere() || h2ask::OwnStands()))
        g.kind->Says();
    if (Elsewhere() || (live && covered)) // (... has every press; the one that answers it takes nothing here)
        return h2ask::Turn(notches), void((g.since = flclock::WallMs64(), g.down = g.downAct = -1, g.walk = 0));
    if (page)
    {
        if (h2binds::IsOpen()) // (opened from it: it has every press)
            return void(g.since = flclock::WallMs64());
        return page->Step(g.root, dt, pad, Settled(), notches);
    }
    if (g.kind && g.kind->Step)
        g.kind->Step(g.root, dt);
    Wheel(notches, x, y);
    if (!pad)
        return Mouse(went, rose, x, y, moved);
    g.down = g.downAct = -1;
    Pad(dt);
}

void GiveBack(const char* why) { Refuse(why); }
void Drop() { (void)Follow(0); }
bool Stands() { return g.root && !IsLive(g.kind) && sight::Out(g.root) && (g.drew || g.nothing || g.frames <= 2); }
bool HoldsRoom() { return g.root && IsLive(g.kind) && Docked() && sight::Out(g.root) && (g.drew || g.nothing || g.frames <= 2); }
bool HoldsPad() { return Stands() && !h2ask::Left() && (!h2ask::Due() || h2ask::OwnStands() || h2ask::Typing()); } // (a box of the game's is the controller's too: its B, padmenus.cpp)
bool Takes(u32 root) { return !Refused(root) && Draws(); }

bool Act(int i, const std::string& act)
{
    if (const Page* const page = PageNow())
        return page->Act(i, act);
    if (act == "wheel") // (a world has no real wheel)
        return Reel(i), g.scroll >= 0 || g.read > 0;
    if (i < 0 || i >= Count())
        return false;
    g.focus = i, g.scroll = -1;
    return act.empty() ? Give(h2menufill::kA) : Do(act);
}

bool Key(int vk, bool down)
{
    const auto held = std::find(g.held.begin(), g.held.end(), vk);
    const Page* const page = g.root && g.drew && Shown(g.root) && !Elsewhere() ? PageNow() : nullptr;
    if (!down)
    {
        const bool had = held != g.held.end();
        if (had)
            g.held.erase(held);
        return (page && page->Key(vk, false)) || had;
    }
    if (page) // (held: one that closes the page is no press of what stands then)
    {
        if (held == g.held.end())
            g.held.push_back(vk);
        return page->Key(vk, true);
    }
    if (!g.root || !g.drew || !Shown(g.root))
        return false;
    if (Elsewhere()) // (under a question of ours the game's window hears no key of it; under a box of the game's the box's rules hold)
        return h2ask::OwnStands();
    const bool enter = vk == VK_RETURN || vk == gamekeys::Vk(fl::USER_ENTER, VK_RETURN), esc = vk == VK_ESCAPE || vk == gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE);
    const bool again = held != g.held.end(), list = g.menu.list, typing = InHand() && InHand()->field;
    const auto take = [&] {
        if (!again)
            g.held.push_back(vk);
        return true;
    };
    if (vk == VK_UP || vk == VK_DOWN)
        return Move(vk == VK_UP ? -1 : 1, !again), take();
    if (enter)
        return (!again && Settled() && Give(h2menufill::kA)), take();
    if (!list)
        return (vk == VK_LEFT || vk == VK_RIGHT) && take();
    if (vk == VK_PRIOR || vk == VK_NEXT)
        return Move(vk == VK_PRIOR ? -kPage : kPage, false), take();
    if (esc || vk == VK_TAB || (vk == VK_DELETE && !typing))
    {
        const int b = esc ? h2menufill::kB : vk == VK_TAB ? h2menufill::kY : h2menufill::kX;
        if (esc && !h2menufill::ActOn(g.menu, b)) // (no way back from here: what Esc does is the game's)
            return false;
        return (!again && Settled() && Give(b)), take();
    }
    for (const h2menufill::Act& a : g.menu.acts)
        if ((a.vk == vk || a.also == vk) && !(typing && Types(vk)))
            return (!again && Settled() && Do(std::string(a.id))), take();
    if (!typing && (vk == VK_HOME || vk == VK_END))
        return Move(vk == VK_HOME ? -Count() : Count(), false), take();
    return !typing && (vk == VK_LEFT || vk == VK_RIGHT) && (Across(vk == VK_LEFT ? -1 : 1), take());
}

std::string Status(const std::string& test)
{
    if (test == "undrawn" || test == "draw" || test == "blind")
        g_undrawnTest = test == "undrawn", g_blindTest = test == "blind";
    std::ostringstream o;
    o << (g_undrawnTest ? "TEST undrawn " : g_blindTest ? "TEST blind " : "") << "menus: " << (g.root && g.kind ? g.kind->name : "none") << " drew=" << g.drew << " nothing=" << g.nothing << " focus=" << g.focus << " of " << Count() << " ask=" << h2ask::OwnStands(kAsked)
      << " refused=" << g.refused.size() << " due=" << Due() << " title=[" << uikit::Narrow(g.menu.title) << "]";
    if (const Page* const page = PageNow())
        o << page->Status();
    for (const h2menufill::Act& a : g.menu.acts)
        o << " (" << a.id << " " << uikit::Narrow(a.word) << ")";
    for (int i = 0; g.root && i < Count(); ++i)
    {
        const Row& r = g.menu.rows[static_cast<size_t>(i)];
        h2game::Box b = {};
        if (!h2game::WindowBox(h2::kPartRow, 0, i, b, g.page))
            continue; // (off a list's top or foot)
        o << "\n  " << i << (i == g.focus ? " *" : "  ") << "[" << r.id << " | " << uikit::Narrow(r.word) << " | " << uikit::Narrow(r.sub) << " | " << (r.secret ? std::to_string(r.typed.size()) + " letters" : uikit::Narrow(r.field ? r.typed : r.date)) << " | "
          << lroundf(b.x0) << " " << lroundf(b.y0) << " " << lroundf(b.x1) << " " << lroundf(b.y1) << "]";
    }
    return o.str();
}
} // namespace h2menus
