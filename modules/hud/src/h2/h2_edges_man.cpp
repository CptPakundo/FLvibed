// HUD 2's edges (h2_edges.h): the rows of the game's buttons the player at the mouse presses. With a controller the buttons and
// the action wheel have them, as the HUD before it: no row stands.
// The maneuver row - Free Flight, Goto, Dock, Formation, as the game's own bar has them (its records and its answers:
// core\game\maneuverbar.h), and the autopilot's button after them: the game's bar is hidden while the new HUD stands.
// The Neural Net's windows under its panel's title - Log, Map, Inventory, Status, Info, in the game's order (the maintainer,
// 17 Dec 14:46: "Keyboard and mouse get the five icons, each clickable and with its own key, and the single chip goes").
// An entry is the game's picture of the button over its short name, its key (the key really bound) left of the name or under
// it by the row's one rule (h2_iconcell.h IconCell, IconRowKey: the maintainer, 12 Dec 19:22 and 22:42); the one that runs
// current, one the game would refuse dim with its grey picture, key and all; the one under the pointer lit, a line under its
// name. Every cell keeps the current one's room, so nothing moves when another one runs. A press goes through the action
// boundary (h2_input.h PerformManeuver, PerformNnWindow).
#include "h2_edges_kit.h"

#include "h2_iconcell.h"
#include "h2_input.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace edgekit
{
namespace
{
constexpr float kManGap = 4, kManAir = 10; // (u: one line of a row from the next, one entry from the next)
constexpr float kManDim = 0.62f;           // (how far a refused one goes toward the dark)
constexpr float kNnOver = 2, kNnUnder = 6; // (u: the Neural Net's row from its panel's title, the panel's words from it)
// the look a refused entry is set in: its key's light and its letters toward the dark
Look Refused(const Look& k)
{
    Look q = k;
    q.white = Mix(k.white, k.dark, kManDim), q.chipFill *= 1 - kManDim;
    for (int i = 0; i < 2; ++i)
        q.fam[kFamKeyGrey][i] = Mix(k.fam[kFamKeyGrey][i], k.dark, kManDim);
    q.glowK *= 1 - kManDim; // (a dim thing gives dim light)
    return q;
}
bool Is(const Fact<bool>& f, bool v) { return f.Has() && f.v == v; }
bool AtMouse(const Model& m) { return m.input.device.Has() && m.input.device.v == kDeviceKeys; }
// one button of a row: what it shows, then its cell as measured (at 0, 0)
struct Entry
{
    ActionKind kind; // what a press on it does, and to what
    int subject;
    const std::wstring* word;
    const Binding* key;
    IconState s = kIconRest;
    int id = 0;
    const Picture* pic = nullptr;
    IconCellBox b;
    float W() const { return b.x1 - b.x0; }
};
// a row's entries measured, the key beside every name where the row so holds one line in `room`, else under every name
// (IconRowKey); the row's height
float MeasureRow(Env& v, const IconCellLook& look, std::vector<Entry>& all, float air, float room)
{
    std::vector<IconRowCell> row;
    Env dry = v;
    dry.draw = false;
    const float chipH = v.p.SignH();
    for (const Entry& e : all)
        row.push_back({*e.word, Chip(dry, *e.key, 0, 0), chipH}); // (the chip's height for every cell: the row stands level)
    const IconKeyAt key = IconRowKey(v.p, look, row, air, room);
    float pitch = 0;
    for (size_t i = 0; i < all.size(); ++i)
    {
        all[i].b = IconCellMeasure(v.p, look, row[i].name, 0, 0, row[i].keyW, row[i].keyH, key);
        pitch = std::max(pitch, all[i].b.y1 - all[i].b.y0);
    }
    return pitch;
}
// an entry at (x, y) in its row `pitch` high: drawn, and its box for the mouse - the cell and half the room to the next one
void PutEntry(Env& v, const IconCellLook& look, const Entry& e, float x, float y, float pitch, float air)
{
    IconCellBox b = e.b; // (the cell at its place: its own measure moved)
    b.x0 += x, b.x1 += x, b.y0 += y, b.y1 += y;
    if (v.draw && v.c)
    {
        Painter q = v.p.With(v.c->e.kept, v.p.LookOf());
        q.Into({v.c->e.x0, v.c->e.y0, v.c->e.x1, v.c->e.y1});
        std::string said;
        IconCell(q, b, e.id, e.pic, *e.word, e.s, &said);
        if (!said.empty()) // (no picture: its name alone, said why)
            SayOnce(v.c->e.drew, std::string(ActionName(e.kind)) + " " + std::to_string(e.subject) + ": " + said);
        if (float kx = 0, ky = 0; b.KeyAt(kx, ky)) // (its key's chip; a refused one's toward the dark, as the cell)
        {
            const Look keyLook = e.s == kIconRefused ? Refused(v.p.LookOf()) : v.p.LookOf(); // (alive while r draws)
            Painter r = v.p.With(v.c->e.kept, keyLook);
            r.Into({v.c->e.x0, v.c->e.y0, v.c->e.x1, v.c->e.y1});
            Env one{v.m, v.in, v.k, v.el, r, v.u, v.rows, true, v.c, v.st, v.life};
            Chip(one, *e.key, kx, ky);
            if (!r.ok)
                q.ok = false, q.why = r.why;
        }
        if (!q.ok)
            v.p.ok = false, v.p.why = q.why;
    }
    if (v.c) // (a refused one's too: the game says why itself)
        v.c->e.hits.push_back({b.x0 - air / 2, y, b.x1 + air / 2, y + pitch, e.kind, static_cast<uint32_t>(e.subject)});
}
} // namespace

bool ManeuversShown(const Model& m)
{
    return AtMouse(m) && std::any_of(m.edges.maneuvers.begin(), m.edges.maneuvers.end(), [](const Maneuver& a) { return a.op.Has() && a.word.Has(); });
}

const std::wstring kNoName; // (a button by its picture and its key alone)
float BodyManeuvers(Env& v, float x0, float y0, float x1)
{
    if (!ManeuversShown(v.m))
        return 0;
    const float u = v.u, air = kManAir * v.p.GroupU();
    const IconCellLook look = GroupCell(v.p); // (a cell with its key's sign: h2_iconcell.h)
    std::vector<Entry> all;
    for (const Maneuver& a : v.m.edges.maneuvers)
        if (a.op.Has() && a.word.Has())
        {
            Entry e{ActionKind::Maneuver, a.op.v, &a.word.v, &a.key};
            const bool on = Is(a.on, true), no = !on && Is(a.possible, false), hot = v.m.edges.manHover.Has() && v.m.edges.manHover.v == a.op.v;
            e.s = on ? kIconCurrent : no ? kIconRefused : hot ? kIconHover : kIconRest;
            // (its picture as the game's bar shows it: a refused one by its grey picture, else the lit one)
            e.pic = no ? IconPicture(v.in, a.gray, e.id) : nullptr;
            if (!e.pic)
                e.pic = IconPicture(v.in, a.icon, e.id);
            all.push_back(e);
        }
    float pitch = MeasureRow(v, look, all, air, x1 - x0);
    const float lineGap = v.p.Base().Round(kManGap * u);
    // the entries of the line from `i` in `room`, as many as it holds, one at the least: the first not in it, its width
    auto line = [&](size_t i, float room, float& w) {
        size_t n = i;
        for (w = 0; n < all.size() && (n == i || w + air + all[n].W() <= room); ++n)
            w += (n > i ? air : 0) + all[n].W();
        return n;
    };
    auto lines = [&](float room) {
        int n = 0;
        float w = 0;
        for (size_t i = 0; i < all.size(); ++n)
            i = line(i, room, w);
        return n;
    };
    // (as few lines as the room takes, and those as even as they come: the narrowest that still makes as few)
    float room = x1 - x0 + 0.5f;
    int least = lines(room);
    // (NO ROOM FOR ONE LINE between the panels beside it, a large HUD on a narrow screen: the pictures and their keys alone where they then stand in
    // one - what each does its hover help says -, so the row keeps the width the line spoken under it needs; not while a picture is unknown)
    if (least > 1 && std::all_of(v.m.edges.maneuvers.begin(), v.m.edges.maneuvers.end(), [](const Maneuver& a) { return !a.op.Has() || !a.word.Has() || a.icon.Has(); }))
    {
        std::vector<Entry> named = all;
        for (Entry& e : all)
            e.word = &kNoName;
        const float bare = MeasureRow(v, look, all, air, x1 - x0);
        lines(room) == 1 ? static_cast<void>(pitch = bare, least = 1) : all.swap(named);
    }
    for (size_t i = 0; i < all.size() && least > 1; ++i)
    {
        float w = 0;
        for (size_t n = i; n < all.size(); ++n)
            if (w += (n > i ? air : 0) + all[n].W(); w + 0.5f < room && lines(w + 0.5f) == least)
                room = w + 0.5f;
    }
    float y = y0;
    for (size_t i = 0; i < all.size();)
    {
        float w = 0;
        const size_t n = line(i, room, w);
        v.need = std::max(v.need, w);
        float x = x0 + (x1 - x0 - w) / 2;
        for (; i < n; ++i)
            PutEntry(v, look, all[i], x, y, pitch, air), x += all[i].W() + air;
        y += pitch + (i < all.size() ? lineGap : 0);
    }
    return y - y0;
}

void ManeuverKeys(const Model& m, Hash& k)
{
    k.I(ManeuversShown(m)).Fact(m.edges.manHover);
    for (const Maneuver& a : m.edges.maneuvers) // (its pictures' paths: the pictures themselves are in the kind's key, kPicIcon)
        k.Fact(a.op).Fact(a.word).Fact(a.key.glyph).Fact(a.key.key).Fact(a.on).Fact(a.possible).I(a.icon.Has() ? IconKey(a.icon.v) : 0).I(a.gray.Has() ? IconKey(a.gray.v) : 0);
}

bool NnWindowsShown(const Model& m)
{
    const std::vector<NnWindow>& all = m.edges.nn.windows;
    return AtMouse(m) && std::any_of(all.begin(), all.end(), [](const NnWindow& a) { return a.tab.Has() && a.word.Has(); });
}

float BodyNnWindows(Env& v, float x0, float y0, float x1)
{
    if (!NnWindowsShown(v.m))
        return 0;
    const NeuralNet& n = v.m.edges.nn;
    const float u = v.u, air = kManAir * v.p.GroupU();
    const IconCellLook look = GroupCell(v.p);
    std::vector<Entry> all;
    for (const NnWindow& a : n.windows)
        if (a.tab.Has() && a.word.Has())
        {
            Entry e{ActionKind::NnWindow, a.tab.v, &a.word.v, &a.key};
            e.s = n.hover.Has() && n.hover.v == a.tab.v ? kIconHover : kIconRest;
            e.pic = IconPicture(v.in, a.icon, e.id);
            all.push_back(e);
        }
    // (every key under its name, whatever is bound: no room beside it. The maintainer, 17 Dec, of this form and not the flatter
    // one, key beside icon: "Icon, name and key under each other")
    const float pitch = MeasureRow(v, look, all, air, 0);
    float w = (static_cast<float>(all.size()) - 1) * air;
    for (const Entry& e : all)
        w += e.W();
    v.need = std::max(v.need, w), v.whole = std::max(v.whole, w);
    // (evenly across the panel's width, the first at its left edge and the last at its right: no empty room beside them - the
    // maintainer, 17 Dec 20:21: "the content inside to be centered against the panel edges")
    const float y = y0 + kNnOver * u, over = std::max(0.0f, x1 - x0 - w);
    const float pace = air + (all.size() > 1 ? over / static_cast<float>(all.size() - 1) : 0);
    float x = x0 + (all.size() > 1 ? 0 : over / 2);
    for (const Entry& e : all)
        PutEntry(v, look, e, x, y, pitch, pace), x += e.W() + pace;
    return kNnOver * u + pitch + kNnUnder * u;
}

void NnWindowKeys(const Model& m, Hash& k)
{
    k.I(NnWindowsShown(m)).Fact(m.edges.nn.hover);
    for (const NnWindow& a : m.edges.nn.windows)
        k.Fact(a.tab).Fact(a.word).Fact(a.key.glyph).Fact(a.key.key).I(a.icon.Has() ? IconKey(a.icon.v) : 0);
}
} // namespace edgekit
} // namespace h2
