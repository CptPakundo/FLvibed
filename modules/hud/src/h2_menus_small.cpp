// The small page over a menu: h2_menus_small.h.
#include "h2_menus_small.h"

#include "game/fl.h"
#include "h2_game.h"
#include "str.h"
#include "ui/uikit.h"
#include "ui/views.h"

#include <algorithm>
#include <sstream>

namespace h2menus
{
namespace
{
struct State
{
    bool open = false;
    Small s;
    int focus = 0, page = -1, lane = -1;
    std::vector<optfill::Item> items;
    std::wstring said;
    float mx = -1, my = -1, sinceMove = 1;
    h2menufill::SeenOnce seen;
} p;
uikit::Input g_input;
bool g_inputMade = false;

int Count() { return static_cast<int>(p.items.size()); }
void Items()
{
    p.items.clear(), p.said.clear();
    p.s.Items(p.items, p.said);
    p.focus = std::clamp(p.focus, 0, std::max(0, Count() - 1));
}
void Change(int at, int dir)
{
    if (at < 0 || at >= Count())
        return;
    const optfill::Item& i = p.items[static_cast<size_t>(at)];
    if (i.off || (dir && i.form == h2::kSetGoes))
        return;
    p.s.Change(std::string(i.id), dir); // (it may close the page)
}

void Says(h2::Model& m)
{
    if (p.s.sample)
        SampleSays(p.page, m);
}
Got Frame(u32, const h2menufill::Marks& marks, int own, std::vector<h2::Window>& out)
{
    Items();
    if (!Count())
        return Got::No;
    optfill::Screen d;
    d.title = p.s.title, d.note = p.s.note, d.items = p.items, d.focus = p.focus, d.brief = true, d.said = p.said, d.always = p.s.warning;
    if (p.s.sample) // (the largest one's room, so no size chosen here moves the page)
        d.sample = SampleRoom(true), d.sampleLeast = SampleRoom();
    const optfill::Item& in = p.items[static_cast<size_t>(p.focus)];
    optfill::Act a;
    a.id = "change", a.word = in.form == h2::kSetGoes ? in.name : L"CHANGE", a.button = h2menufill::kA, a.ofRow = true;
    d.acts.push_back(a);
    a.ofRow = false;
    if (p.s.Defaults)
    {
        a.id = "default", a.word = L"DEFAULT", a.button = h2menufill::kX, a.glyph = glyphs::X, a.key = L"D";
        d.acts.push_back(a);
    }
    a = optfill::Act(), a.id = "back", a.word = p.s.backWord, a.button = h2menufill::kB;
    d.acts.push_back(a);
    optfill::Drawn w = optfill::Describe(d, marks, {}, own);
    p.page = own + w.page, p.lane = own + w.lane;
    out = std::move(w.windows);
    return Got::Yes;
}
bool Drew()
{
    h2game::Box b;
    return h2game::WindowBox(h2::kPartList, 0, -1, b, p.page);
}
void Step(u32, float dt, bool pad, bool settled, int wheel)
{
    uikit::UiInput u = g_input.Poll(dt, false);
    if (settled)
        uikit::Input::TakeTest(u);
    const uikit::Input::PadExtra x = g_input.Extra();
    p.sinceMove += dt;
    if (p.s.Each)
        p.s.Each(dt);
    if (!Count())
        return;
    const bool moved = u.pointer && (u.px != p.mx || u.py != p.my);
    p.mx = u.px, p.my = u.py;
    h2::WinHit at;
    if (!pad && u.pointer && (moved || u.click) && h2game::WindowAt(u.px, u.py, at))
    {
        if (const h2::SlimHit hit = h2::SlimHitOf(at.index); at.window == p.page && at.part == h2::kPartRow && hit.row < Count())
        {
            p.focus = hit.row;
            if (u.click && settled)
                return Change(hit.row, hit.cell == 0 ? -1 : hit.cell == 1 ? 1 : 0);
        }
        else if (at.window == p.lane && at.part == h2::kPartAct && u.click && settled)
            return at.index == 1 && p.s.Defaults ? p.s.Defaults() : CloseSmall();
    }
    if (u.up || u.down || wheel)
        p.focus = h2menufill::Step(p.focus, Count(), u.up || wheel < 0 ? -1 : 1, !wheel && p.sinceMove > 0.25f), p.sinceMove = 0;
    if (!settled)
        return;
    if (u.back)
        CloseSmall();
    else if (p.s.Defaults && (u.defaultKey || x.x))
        p.s.Defaults();
    else if (u.left || u.right)
        Change(p.focus, u.right ? 1 : -1);
    else if (u.accept)
        Change(p.focus, 0);
}
bool Key(int vk, bool down)
{
    (void)g_input.PushKey(vk, down, false);
    return true;
}
std::string Status()
{
    std::ostringstream o;
    o << " small page [" << str::Narrow(p.s.title) << "]: focus=" << p.focus;
    for (const optfill::Item& i : p.items)
        o << "\n  [" << i.id << " | " << str::Narrow(i.name) << " | " << str::Narrow(i.value) << " | " << str::Narrow(i.all) << "]";
    return o.str();
}
bool Act(int i, const std::string& act)
{
    if (act == "back")
        return CloseSmall(), true;
    if (act == "default")
        return p.s.Defaults && (p.s.Defaults(), true);
    if (i < 0 || i >= Count())
        return false;
    p.focus = i;
    if (!act.empty())
        Change(i, act == "-" ? -1 : act == "+" ? 1 : 0);
    return true;
}
constexpr Page kSmall = {Frame, Drew, Step, Key, Status, Act, nullptr, Says};
} // namespace

void OpenSmall(const Small& s)
{
    CloseSmall();
    p = State(), p.open = true, p.s = s;
    if (!g_inputMade && views::device.NewPad)
        g_input.Init(), g_input.SetRepeat(0.4f, 0.09f), g_input.SetPageKeys(true), g_inputMade = true;
    g_input.Reset();
    p.mx = static_cast<float>(fl::MouseX()), p.my = static_cast<float>(fl::MouseY());
    Items();
    for (int i = 0; i < Count(); ++i)
        if (p.items[static_cast<size_t>(i)].id == s.focus)
            p.focus = i;
}
void CloseSmall()
{
    const bool was = p.open;
    p.open = false;
    if (was && p.s.Gone)
        p.s.Gone();
}
void SmallDrawn(bool drew)
{
    if (p.open && p.s.Seen && p.seen.Now(drew && p.page >= 0, h2game::OnScreen())) // (no page yet: opened while this very frame was made)
        p.s.Seen();
}
const Page* SmallPage() { return p.open ? &kSmall : nullptr; }
} // namespace h2menus
