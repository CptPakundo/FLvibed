// The bindings screen over the game: binds_screen.h.
#include "binds_screen.h"

#include "clock.h"
#include "game/gamekeys.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/render.h"
#include "h2_fronttitle.h"
#include "h2_game.h"
#include "h2_listbar.h"
#include "hud2.h"
#include "log.h"
#include "pages/menus/binds_fill.h"
#include "skinchip.h"
#include "ui/bindings.h"
#include "ui/glyphs.h"
#include "ui/hud_door.h"
#include "ui/uikit.h"
#include "ui/views.h"
#include "uiskin.h"
#include "wholefile.h"

#include <windows.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace h2binds
{
namespace
{
constexpr float kMissS = 1.5f; // (h2_ask.cpp: a place's first frame of HUD 2 is made by its worker, a few tenths of a second)
struct State
{
    bool open = false, drew = false;
    binds::Hand hand;
    void (*kept)(int) = nullptr;
    uikit::Input::PadExtra raw; // the pad as of this frame's poll
    bool esc = false, clear = false, more = false, reset = false; // the keys uikit's input has no word for, since the last frame
    int tab = 0;
    float mx = -1, my = -1;
    bool mouse = false;       // the mouse moved the hand last
    ULONGLONG missFrom = 0;
    int page = -1, lane = -1, box = -1; // which of the windows drawn are its own
    std::vector<std::string> acts, boxActs; // the prompts' ids as described last: the lane's, the box's
    h2game::ListBar bar;                    // the list's position bar under the mouse ...
    float top = -1;                         // ... and the row it brought to the list's top, till the hand moves; under 0 the hand's own place
} g;
binds::Hand g_left;   // the last hand whose screen went with changes not answered for (binds_hand.h TakeUp)
uikit::Input g_input; // its pad reader is made once (Init) and kept. The options page under it reads nothing meanwhile: the readers share one memory of the directions
bool g_inputMade = false;

std::wstring ExeDir() { return wholefile::Wide(DllDir()); }
bool Draws() { return uiskin::On() && huddoor::FlightHud() && !h2game::StoodDown() && h2game::Stands(h2game::kPartWindows, "window0"); }

binds::Desk DeskNow(int preset, int weaponGroups, bool swapY, bool holdsAsToggles)
{
    binds::Desk d;
    d.preset = preset == presets::ACE || bindings::SlotOf(preset) >= 0 ? preset : static_cast<int>(presets::FREELANCER);
    for (int p = 0; p < binds::kShipped; ++p)
        d.shipped[p] = bindings::Flown(p, weaponGroups, swapY, holdsAsToggles);
    for (int i = 0; i < bindings::kSlots; ++i)
    {
        const bindings::File& f = bindings::InSlot(i);
        d.has[i] = f.status == bindings::File::Ok;
        d.unread[i] = !d.has[i] && f.status != bindings::File::Missing;
        if (d.has[i])
            d.slot[i] = f.layout;
    }
    return d;
}

// KEEP: the slots that changed, written. One that cannot be written keeps the screen open with the edits and says so; what flies is then what
// the files say, and the layout flown is not changed to one that is not there
bool Keep(const binds::Out& out)
{
    std::wstring failed;
    for (int i = 0; i < bindings::kSlots; ++i)
    {
        if (!(out.save & (1u << i)))
            continue;
        bindings::SetSlot(i, g.hand.now.slot[i]);
        std::string why;
        if (bindings::SaveSlot(ExeDir(), i, why))
            g.hand.was.slot[i] = g.hand.now.slot[i], g.hand.was.has[i] = true, g.hand.now.unread[i] = g.hand.was.unread[i] = false, g.hand.partly = true;
        else
        {
            Log("bindings: %s not saved: %s", bindings::FileName(i).c_str(), why.c_str());
            failed += (failed.empty() ? L"" : L", ") + binds::LayoutName(presets::CUSTOM + i);
        }
    }
    if (!failed.empty())
    {
        bindings::LoadSlots(ExeDir());
        g.hand.said = L"Not saved: " + failed + L". KEEP tries again.";
        return false;
    }
    if (out.preset && g.kept)
        g.kept(g.hand.now.preset);
    g.hand.was.preset = g.hand.now.preset; // (all of it kept)
    return true;
}

h2askfill::Marks MarksOf(bool pad)
{
    h2askfill::Marks k;
    k.pad = pad, k.a = glyphs::Menu(glyphs::A), k.b = glyphs::Menu(glyphs::B), k.x = glyphs::X;
    k.enter = gamekeys::Word(fl::USER_ENTER, VK_RETURN), k.esc = gamekeys::Word(fl::USER_CANCEL, VK_ESCAPE);
    return k;
}
// a prompt clicked is its press
void Click(const std::vector<std::string>& ids, int i, binds::Ins& in)
{
    if (i < 0 || i >= static_cast<int>(ids.size()))
        return;
    const std::string& id = ids[static_cast<size_t>(i)];
    (id == "accept" ? in.accept : id == "back" ? in.back : id == "clear" ? in.clear : id == "more" ? in.more : in.reset) = true;
}
void Mouse(const uikit::UiInput& u, binds::Ins& in)
{
    in.moved = u.pointer && (u.px != g.mx || u.py != g.my);
    g.mx = u.px, g.my = u.py;
    if (!u.pointer || (!in.moved && !u.click))
        return;
    g.mouse = true;
    if (g.hand.box == binds::Box::Listen) // (a click ends it, wherever it is)
        return void(in.click = u.click);
    h2::WinHit at;
    if (!h2game::WindowAt(u.px, u.py, at))
        return;
    // (a slim list's row with the cell of it: h2_window.h SlimHit)
    const h2::SlimHit row = h2::SlimHitOf(at.index);
    if (g.hand.box != binds::Box::None)
    {
        if (at.window != g.box)
            return;
        if (at.part == h2::kPartRow)
            in.boxAt = row.row, in.arrowAt = row.cell == 0 ? -1 : row.cell == 1 ? 1 : 0, in.click = u.click;
        else if (at.part == h2::kPartAct && g.hand.box != binds::Box::More)
            in.answerAt = at.index, in.click = u.click;
        else if (at.part == h2::kPartAct && u.click)
            Click(g.boxActs, at.index, in);
    }
    else if (at.window == g.lane && at.part == h2::kPartAct && u.click)
        Click(g.acts, at.index, in);
    else if (at.window == g.page)
    {
        if (at.part == h2::kPartRow)
        {
            const std::vector<binds::Row> rows = binds::Rows(g.hand.now, g.hand.tab);
            if (row.row < 0 || row.row >= static_cast<int>(rows.size()))
                return;
            const bool act = rows[static_cast<size_t>(row.row)].kind == binds::Kind::Act;
            in.rowAt = row.row, in.cellAt = act ? row.cell : -1, in.arrowAt = act ? 0 : row.cell == 0 ? -1 : row.cell == 1 ? 1 : 0;
        }
        else if (at.part == h2::kPartFilter)
            in.tabAt = at.index;
        else if (at.part == h2::kPartView)
            in.labelAt = at.index;
        else
            return;
        in.click = u.click;
    }
}
} // namespace

bool IsOpen() { return g.open; }

bool Open(int preset, int weaponGroups, bool swapY, bool holdsAsToggles, void (*kept)(int))
{
    if (g.open || !Draws())
        return false;
    g = State();
    binds::Open(g.hand, DeskNow(preset, weaponGroups, swapY, holdsAsToggles));
    g.hand.said = binds::UnreadWords(g.hand.now);
    binds::TakeUp(g.hand, g_left), g_left = binds::Hand();
    if (!g_inputMade && views::device.NewPad) // (with the controller off the keys and the mouse drive; its reader is made once it is on)
        g_input.Init(), g_inputMade = true;
    g_input.Reset();
    g.mx = static_cast<float>(fl::MouseX()), g.my = static_cast<float>(fl::MouseY()); // (a mouse that lies still moves nothing)
    g.kept = kept, g.open = true;
    return true;
}
void Close()
{
    if (g.open && binds::AnyChange(g.hand.now, g.hand.was)) // (after KEEP or REVERT there is none)
        g_left = g.hand, Log("bindings: closed with changes not answered for: the next opening has them");
    if (g.open)
        g = State();
}

void Frame(h2::Model& m, bool pad)
{
    const auto mine = [](const h2::Window& w) { return w.id.compare(0, 8, binds::kPageId) == 0; }; // (every one of its ids starts so)
    m.windows.erase(std::remove_if(m.windows.begin(), m.windows.end(), mine), m.windows.end());
    if (!g.open)
        return;
    binds::View s;
    s.marks = MarksOf(pad), s.down = g.raw.connected ? g.raw.down : nullptr, s.mouse = g.mouse;
    m.windows.clear(); // (it stands alone: a docked page's windows under it would take its rows, h2_elements.cpp has five)
    std::vector<h2::Window> own;
    binds::Describe(g.hand, s, own, 0);
    h2front::PlaceTitle(own, binds::kPlaceId);
    g.page = g.lane = g.box = -1, g.acts.clear(), g.boxActs.clear();
    for (size_t i = 0; i < own.size(); ++i)
    {
        const std::string& id = own[i].id;
        int* const at = id == binds::kPageId ? &g.page : id == binds::kActsId ? &g.lane : id == binds::kBoxId ? &g.box : nullptr;
        if (!at)
            continue;
        *at = static_cast<int>(i);
        for (const h2::WinAct& a : own[i].acts)
            (at == &g.box ? g.boxActs : g.acts).push_back(a.id);
    }
    if (g.page >= 0 && !own[static_cast<size_t>(g.page)].lists.empty())
    {
        h2::Window& w = own[static_cast<size_t>(g.page)];
        if (g.top >= 0)
            w.lists[0].scroll = g.top;
        if (const h2::WinHit at = h2game::PointedNow(); g.bar.Held() || (!pad && h2::IsListBar(at)))
            g.bar.Light(w, g.page, at, false);
    }
    m.input.device.Set(pad ? h2::kDevicePad : h2::kDeviceKeys), m.input.family.Set(static_cast<int>(glyphs::Current())); // (a menu's frame has read no ship: no device either)
    m.windows.insert(m.windows.end(), own.begin(), own.end());
    if (views::device.SetPrompts) // (its own lane says them)
        views::device.SetPrompts("binds", nullptr, 0, false, 20);
}

// The ground under it: what it was opened from (the pause menu, the game's options, a room with its bars) still stands there and would be
// read through its glass. Only while the screen itself is drawn
void Ground(void* device)
{
    int w = 0, h = 0;
    if (!g.open || !g.drew || !device)
        return;
    render::SetDevice(device);
    if (!render::ScreenSize(w, h) || !render::BeginPlain())
        return;
    for (const renderblocks::Cut& c : renderblocks::PartsOf(w, h, h2game::ModCuts())) // (it comes after the game's own UI: a mod's window stays clear of it)
        render::Box(static_cast<float>(c.x0), static_cast<float>(c.y0), static_cast<float>(c.x1 - c.x0), static_cast<float>(c.y1 - c.y0), 0xF404080F);
    render::End(false);
}

void Drawn()
{
    if (!g.open)
        return;
    h2game::Box b;
    g.drew = g.page >= 0 && h2game::WindowBox(h2::kPartList, 0, -1, b, g.page);
    if (g.drew)
        g.missFrom = 0;
}

void Update(float dt, bool pad)
{
    if (!g.open)
        return;
    const ULONGLONG now = flclock::WallMs64();
    if (!g.drew && !g.missFrom)
        g.missFrom = now;
    if (!Draws() || (!g.drew && static_cast<float>(now - g.missFrom) > kMissS * 1000))
    {
        Log("bindings: the screen is not drawn: closed");
        return Close();
    }
    if (int w = 0, h = 0; render::ScreenSize(w, h)) // (nothing of the game's under it gets a click)
        skinchip::HotBegin(), (void)skinchip::Hot({0, 0, static_cast<float>(w), static_cast<float>(h)}, [](int) {}, 0);
    const uikit::UiInput u = g_input.Poll(dt, false);
    g.raw = g_input.Extra();
    binds::Ins in;
    in.raw = &g.raw, in.escape = g.esc;
    in.tab = g.tab + static_cast<int>(u.tabNext) - static_cast<int>(u.tabPrev);
    in.clear = g.clear || g.raw.x, in.more = g.more || g.raw.y, in.reset = g.reset || g.raw.menu;
    g.esc = g.clear = g.more = g.reset = false, g.tab = 0;
    if (!g.drew) // (not seen yet: nothing is pressed on it)
        return;
    in.down = static_cast<int>(u.down) - static_cast<int>(u.up), in.across = static_cast<int>(u.right) - static_cast<int>(u.left);
    in.accept = u.accept, in.back = u.back;
    if (in.down || in.across || in.tab)
        g.mouse = false;
    if (const int wheel = hostcalls::g.RealMouseWheel ? hostcalls::g.RealMouseWheel() : 0) // (+ up: the hand goes, and the list with it, as the options page's)
        in.down -= wheel * 3, g.mouse = false;
    if (in.down || in.tab)
        g.top = -1;
    if (pad || !g.bar.Step(u.click && g.hand.box == binds::Box::None, u.held, u.px, u.py, g.top))
        pad ? void() : Mouse(u, in);
    const binds::Out out = binds::Step(g.hand, dt, in);
    if (!out.close)
        return;
    if ((out.save || out.preset) && !Keep(out))
        return; // (it says which slot is not on the disk; the next KEEP tries it again)
    Close();
}

bool Key(int vk, bool down)
{
    if (!g.open)
        return false;
    bool* const own = vk == VK_ESCAPE || vk == gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE) ? &g.esc : vk == VK_DELETE ? &g.clear : vk == VK_HOME ? &g.more : vk == VK_END ? &g.reset : nullptr;
    const bool next = vk == VK_NEXT || vk == 'E', prev = vk == VK_PRIOR || vk == 'Q'; // (the tabs: Q / E as on the options page, Page Up / Down too)
    if (!own && !next && !prev)
        return g_input.PushKey(vk, down, false);
    if (down && own)
        *own = true;
    else if (down)
        g.tab = next ? 1 : -1;
    return true;
}

std::string Status()
{
    std::ostringstream o;
    o << "binds: open=" << g.open << " drew=" << g.drew;
    if (!g.open)
        return o.str();
    const binds::Hand& h = g.hand;
    o << " preset=" << h.now.preset << " tab=" << h.tab << " row=" << h.row[h.tab] << " cell=" << h.cell << " word=\"" << str::Narrow(binds::InHand(h).word) << "\" box=" << static_cast<int>(h.box)
      << " line=" << h.boxRow << " answer=" << h.answer << " changed=" << binds::AnyChange(h.now, h.was) << " said=\"" << str::Narrow(h.said) << "\"";
    const auto box = [&o](const char* name, int window, int part, int at, int index)
    {
        if (h2game::Box b; window >= 0 && h2game::WindowBox(part, at, index, b, window))
            o << " [" << name << ":" << index << " " << lroundf(b.x0) << " " << lroundf(b.y0) << " " << lroundf(b.x1) << " " << lroundf(b.y1) << "]";
    };
    for (int t = 0; t < binds::kTabs; ++t)
        box("tab", g.page, h2::kPartFilter, 0, t);
    box("row", g.page, h2::kPartRow, 0, h.row[h.tab]);
    for (int k = 0; k <= 4; ++k)
        box("cell", g.page, h2::kPartRow, 0, h2::SlimIndex(h.row[h.tab], k));
    for (int b = 0; b < glyphs::COUNT; b += 5)
        box("name", g.page, h2::kPartView, 0, b);
    for (int i = 0; i < static_cast<int>(g.acts.size()); ++i)
        box(g.acts[static_cast<size_t>(i)].c_str(), g.lane, h2::kPartAct, 0, i);
    for (int i = 0; i < static_cast<int>(g.boxActs.size()); ++i)
        box(g.boxActs[static_cast<size_t>(i)].c_str(), g.box, h2::kPartAct, 0, i);
    return o.str();
}
} // namespace h2binds
