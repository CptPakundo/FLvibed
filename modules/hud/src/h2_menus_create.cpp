// The multiplayer character create (h2_menukinds.h): the name in the game's own field, where the character starts and with what in the game's own
// words, the body the game shows of him in a panel beside them: its own control, drawn by the game (pages\sight.h Host), its camera's picture
// moved into that panel.
#include "flexe.h"
#include "game/fl.h"
#include "game/screens/mpsession_screen.h"
#include "game/screens/text_screen.h"
#include "h2_game.h"
#include "h2_menukinds.h"
#include "hook.h"
#include "hud2_notice.h"
#include "modelslot.h"
#include "pages/sight.h"
#include "ui/views.h"
#include "ui/winplates.h"

#include <algorithm>
#include <cmath>

namespace h2menus
{
using h2menufill::Menu;
using h2menufill::Row;

namespace
{
constexpr const char* kTypes = "type";
Later g_later;

// ---- the body's picture. Its control (UIWinDeform) has a camera of its own at +0x324, whose rectangle on the screen the game sets once, as the
// page is laid out; moving the control moves the body alone (Freelancer-Decomp ui_win_deform.h, space_camera.h). The rectangle and what goes
// with it - its middle, half its size, its scale - are written as the game's own, larger or smaller as a whole: same angle, same shape
struct Lens
{
    float mid[2] = {}, half[2] = {}, scale[2] = {}; // +0x68, +0x70, +0x78
    int box[4] = {};                               // +0xAC: left, top, right, bottom, px
};
constexpr u32 kLens = 0x324, kLensMid = 0x68, kLensBox = 0xAC;
struct Figure
{
    u32 ctl = 0, vt = 0;
    Lens home, is;
    bool fits = false; // it is what we take it for
} g_figure;

bool ReadLens(u32 ctl, Lens& l) { return winplates::RBytes(ctl + kLens + kLensMid, l.mid, 24) && winplates::RBytes(ctl + kLens + kLensBox, l.box, sizeof(l.box)); }
void WriteLens(u32 ctl, const Lens& l)
{
    u32 w[10];
    memcpy(w, l.mid, 24), memcpy(w + 6, l.box, sizeof(l.box));
    for (u32 i = 0; i < 10; ++i)
        (void)winplates::W32(ctl + kLens + (i < 6 ? kLensMid + 4 * i : kLensBox + 4 * (i - 6)), w[i]);
}
// Its draw (slot 13, 0x59BDA0) sets how depth is tested, not that it is, nor that it is written: that it had from the frame drawn before it, and
// the interface's pass begins with it off (win_object.cpp, win3d_immediate.cpp). Alone, his mouth shows through his face: so it is set
// right before his draw, for as long as the panel has him
constexpr int kDrawSlot = 13;
typedef void(__thiscall* DrawFn)(void*);
DrawFn g_draw = nullptr; // the class's own, while the slot is ours
void** g_drawVt = nullptr;
void __fastcall DrawHook(void* ctl, void*)
{
    if (modelslot::Engine e; static_cast<u32>(reinterpret_cast<uintptr_t>(ctl)) == g_figure.ctl && modelslot::EngineNow(e))
        (void)modelslot::DepthClear(e, g_figure.is.box), (void)modelslot::DepthOn(e); // (a ship of the scene behind, nearer than he is, would cut him)
    g_draw(ctl);
}
void TakeDraw()
{
    void** const vt = reinterpret_cast<void**>(static_cast<uintptr_t>(g_figure.vt));
    if (g_draw || !vt || g_drawVt == vt) // (a slot that could not be written is asked once)
        return;
    g_drawVt = vt;
    g_draw = reinterpret_cast<DrawFn>(hk::PatchVtable(g_drawVt, kDrawSlot, reinterpret_cast<void*>(&DrawHook)));
}
void GiveDraw()
{
    if (g_draw && hk::UnpatchVtable(g_drawVt, kDrawSlot, reinterpret_cast<void*>(&DrawHook), reinterpret_cast<void*>(g_draw)))
        g_draw = nullptr, g_drawVt = nullptr; // (else another mod stands over it and still calls ours: it stays, and does nothing but hand on)
}
void GiveHome()
{
    GiveDraw();
    if (g_figure.fits && winplates::Valid(g_figure.ctl, g_figure.vt))
        WriteLens(g_figure.ctl, g_figure.home);
    g_figure = Figure();
}
// The game's picture of him read as the page is first seen; false: it is none (no panel for it then)
bool Take(u32 ctl)
{
    if (ctl == g_figure.ctl)
        return g_figure.fits;
    g_figure = Figure(), g_figure.ctl = ctl;
    Lens& l = g_figure.home;
    if (!ctl || !winplates::R32(ctl, g_figure.vt) || !ReadLens(ctl, l))
        return false;
    const float w = static_cast<float>(l.box[2] - l.box[0]), h = static_cast<float>(l.box[3] - l.box[1]);
    g_figure.fits = w > 8 && h > 8 && w < 16384 && h < 16384 && fabsf(2 * l.half[0] - w) < 2 && fabsf(2 * l.half[1] - h) < 2 && fabsf(2 * l.mid[0] - static_cast<float>(l.box[0] + l.box[2])) < 2;
    g_figure.is = l;
    return g_figure.fits;
}
float Shape() { return static_cast<float>(g_figure.home.box[2] - g_figure.home.box[0]) / static_cast<float>(g_figure.home.box[3] - g_figure.home.box[1]); } // (its width over its height)
void Stand()
{
    h2game::Box b;
    if (!g_figure.fits || !h2game::WindowBox(h2::kPartView, h2menufill::kFigureCard, 1, b) || !sight::Host(g_figure.ctl, true))
        return;
    TakeDraw();
    const Lens& h = g_figure.home;
    const float w = static_cast<float>(h.box[2] - h.box[0]), t = static_cast<float>(h.box[3] - h.box[1]), by = std::min((b.x1 - b.x0) / w, (b.y1 - b.y0) / t);
    Lens l = h;
    l.box[0] = static_cast<int>(lroundf((b.x0 + b.x1 - w * by) / 2)), l.box[1] = static_cast<int>(lroundf((b.y0 + b.y1 - t * by) / 2));
    l.box[2] = l.box[0] + static_cast<int>(w * by), l.box[3] = l.box[1] + static_cast<int>(t * by);
    for (int i = 0; i < 2; ++i)
        l.mid[i] = h.mid[i] - static_cast<float>(h.box[i] + h.box[i + 2]) / 2 + static_cast<float>(l.box[i] + l.box[i + 2]) / 2, l.half[i] = h.half[i] * by, l.scale[i] = h.scale[i] * by;
    if (!std::equal(l.box, l.box + 4, g_figure.is.box))
        WriteLens(g_figure.ctl, l), g_figure.is = l;
}

// where he starts, with how much and in what: a head and a value each, then words about them
void Starts(h2::WinCard& card, u32 desc)
{
    const std::vector<h2::WinPara> said = ParasOf(desc, false);
    for (size_t i = 0; i < said.size(); ++i)
    {
        if (!said[i].head || i + 1 >= said.size())
        {
            card.paras.push_back(said[i]);
            continue;
        }
        h2::WinStat fact;
        fact.label = said[i].text.s, fact.value.s = said[++i].text.s;
        while (!fact.label.empty() && (fact.label.back() == L':' || fact.label.back() == L' '))
            fact.label.pop_back();
        if (const std::wstring& n = fact.value.s; !n.empty() && n.size() < 10 && std::all_of(n.begin(), n.end(), [](wchar_t ch) { return ch >= L'0' && ch <= L'9'; }))
            fact.value.s = hud2notice::Money(static_cast<u32>(std::stoul(n))); // (the one number among them: his money)
        card.stats.push_back(fact);
    }
}
Got Read(u32 root, const Hand& hand, Menu& m)
{
    mpsession::CreateModel c;
    textscreen::Model edit;
    if (!mpsession::ReadCreate(c, root) || !textscreen::ReadEdit(c.edit, edit))
        return Got::No;
    if (c.state.leaving || g_later.action == mpsessionrules::kCreateBack) // (out of sight at once)
        return Got::Nothing;
    m.list = m.form = true, m.title = L"NEW CHARACTER", m.note = L"MULTIPLAYER", m.head = L"CHARACTER";
    Row r;
    r.id = "name", r.word = L"NAME", r.field = true, r.typed = edit.text, r.most = edit.state.maxChars, r.caret = edit.state.caret;
    m.rows.push_back(r);
    Starts(m.card, c.desc);
    m.carded = true, m.cardFacts = 3, m.cardLines = 8;
    m.figure = Take(c.figure);
    if (m.figure)
        m.figureWide = h2menufill::kFigureHigh * Shape() * static_cast<float>(fl::ScreenHeight()) / static_cast<float>(std::max(1, fl::ScreenWidth())), m.figureCard.name.s = edit.text.empty() ? m.title : edit.text;
    const bool keys = hand.pad && views::device.OpenKeyboard, named = !edit.text.empty();
    if (named)
        m.acts.push_back({"create", L"CREATE", h2menufill::kA});
    if (keys) // (no name yet: A types one)
        m.acts.push_back({kTypes, named ? L"EDIT NAME" : L"TYPE", named ? h2menufill::kY : h2menufill::kA});
    m.acts.push_back({"back", L"BACK", h2menufill::kB});
    return Got::Yes;
}
bool Do(u32, const char* act, const Row*)
{
    const std::string a = act;
    if (a == kTypes)
        return views::device.OpenKeyboard && (views::device.OpenKeyboard(), true);
    return g_later.Tell(a == "back" ? mpsessionrules::kCreateBack : mpsessionrules::kCreate);
}
void Step(u32, float)
{
    Stand();
    (void)g_later.Step("create", mpsessionrules::ActionName, [](const char** why) { return mpsession::PressCreate(g_later.action, why); });
}
void Gone() { g_later = Later(), GiveHome(); }
} // namespace

const Kind kCreate = {"create", &exe::VtMpCharCreate, Read, Do, Step, Gone};
} // namespace h2menus
