// HUD 2's D-pad sub-panel (h2_kinds.h's pad kind): the pad's supplies as a cross or a row. What the panels share: h2_panels_kit.h.
#include "h2_panels_kit.h"
#include "h2_buttons.h"
#include "h2_gauge.h" // the answering arm lit while its warning holds (the warnings at each gauge: GaugeArm)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>

namespace h2
{
using namespace panelkit;

// ---- the D-pad sub-panel (weap.dpad, OW 1239 / 1152 / 1158; generalized, OW 4 Dec 18:55): with the pad, a CROSS with no
// outline - each D-pad direction shows the action its binding does (Input::dpad, read from the bindings: today the supplies,
// after the controller's full rebinding any action): a supply its install picture adapted to the HoloHUD (Painter::Pic, OW
// 1273; none given: its word) and its count outward of it, another action its word; a small D-pad mark in the middle; a
// supply carried that no direction holds keeps its count in the spare row beside the cross (OW 4 Dec 20:54). With
// keys, or no D-pad direction read, one thin row of the supplies: each one's key chip (its binding: OW 4 Dec 18:55 "show keys
// as well"; not read: no chip, named), its picture and its count (weap.keyboard, OW 1158). Its measures in u are data (kPad);
// its home the row's.
namespace
{
// the cross's measures (u): the middle mark, the gap round it, the picture, the gap to the count, the count's size, a word's
// size; the row's cell height, a key chip's size, the row's inset and the gap from a chip to its picture
struct PadK
{
    // (HUDSPACE, design section 2 item 4: the row's cell the picture's height, 30 u - it was 36)
    float gap = 5, pic = 30, toCount = 6, count = 25, word = 17, rowH = 30, inset = 4, toPic = 4;
    float ring = 17.5f; // (a dropper's reload ring round its picture: its outer radius; air to the middle mark and to the count)
    // the spare row's (a supply carried that no direction holds: its picture and its count, smaller, in the corner under
    // the left arm - OW 4 Dec 20:54 "Keep count elsewhere"): its picture, its count's size, a word's size, the gap between
    // its entries and to the down arm's picture
    float sparePic = 20, spareCount = 18, spareWord = 13, spareGap = 6;
};
constexpr PadK kPad{};
const wchar_t* const kSupplyWord[4] = {L"NANO", L"BATT", L"CM", L"MINE"};
const char* const kSupplyPath[4] = {"supplies.nano", "supplies.batt", "supplies.cm", "supplies.mines"};
// the supplies' pictures (FrameIn::pictures ids 1..4: nanobots, batteries, countermeasures, mines)
const Picture* SupplyPic(const FrameIn& in, int i) { return PictureOf(in, i + 1); }
const Fact<int>* SupplyFact(const Supplies& v, int i)
{
    const Fact<int>* f[4] = {&v.nano, &v.batt, &v.cm, &v.mines};
    return f[i];
}
// the supply an action shows with its picture and its count; -1: none (an action shown by its word)
int SupplyOf(int action)
{
    return action == kActNanobot ? 0 : action == kActBattery ? 1 : action == kActCm ? 2 : action == kActMine ? 3 : -1;
}
// the cross: the pad drives and a D-pad direction is read (a direction not read: its arm empty, named; none read, or the
// device not read: the row - a direction is never guessed)
bool PadCross(const Model& m)
{
    if (!(m.input.device.Has() && m.input.device.v == kDevicePad))
        return false;
    for (const PadSlot& s : m.input.dpad)
        if (s.action.Has())
            return true;
    return false;
}
// one entry of the sub-panel - a direction of the cross (0 up, 1 right, 2 down, 3 left), or a supply of the row: its supply
// (-1: an action shown by its word), its word; `on` false: nothing there (a supply not carried, or its count not given
// where the row hides unknowns - "Hide unknowns", OW 4 Dec 18:41 - a direction bound to nothing or not read, an action
// with no word)
struct Entry
{
    bool on = false;
    int supply = -1;
    std::wstring word;
};
// (a supply is on with its count known: an unknown one is not drawn)
Entry EntryOf(const Model& m, bool cross, int i)
{
    Entry e;
    if (!cross)
    {
        e.supply = i, e.on = SupplyFact(m.supplies, i)->Has();
        return e;
    }
    const PadSlot& s = m.input.dpad[i];
    if (!s.action.Has() || s.action.v == 0)
        return e;
    e.supply = SupplyOf(s.action.v);
    if (e.supply >= 0)
        e.on = SupplyFact(m.supplies, e.supply)->Has();
    else if (s.word.Has() && !s.word.v.empty())
        e.on = true, e.word = Upper(s.word.v);
    return e;
}
// the spare row (the cross only): each supply shown that no direction's action holds, in the supplies' order, into
// `out`; returns how many
int Spares(const Model& m, bool cross, int out[4])
{
    int n = 0;
    for (int s = 0; cross && s < 4; ++s)
    {
        bool held = false;
        for (const PadSlot& d : m.input.dpad)
            held = held || (d.action.Has() && SupplyOf(d.action.v) == s);
        if (!held && SupplyFact(m.supplies, s)->Has())
            out[n++] = s;
    }
    return n;
}
// the measures the sub-panel is made from - each entry's mark width (a picture's, or its word's), each row entry's key chip
// width (Painter::Chip's: its word and 16 u), the count's room ("888") - measured again only when what they are made from
// changes, kept in the element (a frame that measures again looks up no glyph)
struct PadMeasures
{
    float mid = 0, rowH = 0; // the middle mark, a button's sign; a line of the row form
    float u = 0, count = 0, mark[4] = {}, chip[4] = {};
    bool cross = false;
    bool buttons = false; // (the chips' shapes and the family they were measured in: ButtonChip)
    Fact<int> family;
    const void* pics[4] = {};
    const EdgesLook* edges = nullptr; // (the frame's, for the lit arms' key: set at every measure)
    int supply[4] = {}; // (-2: the entry is off)
    std::wstring word[4], key[4];
    char type[8] = {}; // (the house's type it was measured in)
    // the spare row: its supplies, each one's mark width, the count's room ("888" at its size), its whole width
    int spares = 0, spare[4] = {};
    float spareMark[4] = {}, spareCount = 0, spareW = 0;
    // the one mine dropper's, the one counter-measure dropper's damage (h2_damage.h; stepped at every measure): they have no
    // row in the weapons box (RowsOf), so their supply's cell shows it; id 0: none, or more than one
    struct Dropper
    {
        uint32_t id = 0;
        int stage = kDamageNone;
        int at = -1; // its place in Weapons::launchers (-1: lost)
    };
    DamageSet damage;
    const DamageLook* damageLook = nullptr;
    Dropper dropper[2];
    mutable DamagePicture picture[2]; // (each one's key chip and picture, painted with the chrome: PaintPad)
    const Dropper* Of(int s) const { return s == 3 && dropper[0].id ? &dropper[0] : s == 2 && dropper[1].id ? &dropper[1] : nullptr; } // (a supply's)
};
void StepDroppers(const Model& m, PadMeasures& pm, const DamageLook* k)
{
    pm.damageLook = k;
    const Weapons& w = m.weapons;
    for (int d = 0; d < 2; ++d)
    {
        const int kind = d ? kLaunchCm : kLaunchMine;
        int n = 0;
        uint32_t id = 0;
        float health = 1;
        int at = -1;
        for (size_t i = 0; i < w.launchers.size(); ++i)
            if (w.launchers[i].kind.Has() && w.launchers[i].kind.v == kind)
                ++n, id = WeaponId(w.launchers[i].sub, true, static_cast<int>(i)), health = w.launchers[i].health.Has() ? w.launchers[i].health.v : 1.0f, at = static_cast<int>(i);
        for (const LostWeapon& x : w.gone)
            if (x.launcher.Has() && x.launcher.v && x.kind.Has() && x.kind.v == kind)
                ++n, id = WeaponId(x.sub, true, x.at.Has() ? x.at.v : 0), health = 0, at = -1;
        pm.dropper[d] = PadMeasures::Dropper();
        if (n != 1)
            continue;
        if (k)
            pm.damage.Step(*k, id, health, m.given.t);
        pm.dropper[d].at = at, pm.dropper[d].id = id, pm.dropper[d].stage = k ? DamageStageOf(*k, health) : health <= 0 ? kDamageLost : kDamageNone;
    }
}
const PadMeasures& Measures(ElementOut& e, Painter& p, const Model& md, const FrameIn& in, float u)
{
    u = p.GroupU();
    if (!e.kindState)
        e.kindState = std::make_shared<PadMeasures>();
    PadMeasures& m = *static_cast<PadMeasures*>(e.kindState.get());
    m.edges = in.edges;
    const bool cross = PadCross(md);
    Entry en[4];
    std::wstring keys[4];
    int spare[4] = {};
    const int spares = Spares(md, cross, spare);
    bool same = m.u == u && m.cross == cross && !memcmp(m.type, p.LookOf().type, sizeof m.type) && m.spares == spares &&
                !memcmp(m.spare, spare, sizeof spare) && m.buttons == in.buttons && m.family == md.input.family;
    for (int i = 0; i < 4; ++i)
    {
        en[i] = EntryOf(md, cross, i);
        bool unk = false;
        if (!cross && en[i].on)
            keys[i] = KeyWord(md.input.slots[i], unk);
        same = same && m.pics[i] == SupplyPic(in, i) && m.supply[i] == (en[i].on ? en[i].supply : -2) && m.word[i] == en[i].word && m.key[i] == keys[i];
    }
    if (same)
        return m;
    memcpy(m.type, p.LookOf().type, sizeof m.type);
    m.mid = p.SignH(), m.rowH = kPad.rowH * u;
    m.u = u, m.cross = cross, m.buttons = in.buttons, m.family = md.input.family;
    {
        RoleAs vo(p, kRoleSupplyCount);
        m.count = p.Width(L"888", kPad.count * u);
    }
    {
        VoiceAs vo(p, kBody); // (a key chip's word: Painter::Chip in the panel's own voice, Body)
        for (int i = 0; i < 4; ++i)
            if (keys[i].empty() || !ButtonChip(p, in, md, md.input.slots[i], 0, 0, false, m.chip[i]))
                m.chip[i] = keys[i].empty() ? 0 : p.KeyW(keys[i]);
    }
    RoleAs vo(p, kRoleSupplyLabel);
    for (int i = 0; i < 4; ++i)
    {
        const int s = en[i].supply;
        m.pics[i] = SupplyPic(in, i), m.supply[i] = en[i].on ? s : -2, m.word[i] = en[i].word, m.key[i] = keys[i];
        m.mark[i] = !en[i].on ? 0 : s >= 0 ? (SupplyPic(in, s) ? kPad.pic * u : p.Width(kSupplyWord[s], kPad.word * u)) : p.Width(en[i].word, kPad.word * u);
    }
    m.spares = spares, memcpy(m.spare, spare, sizeof spare), m.spareW = 0;
    for (int k = 0; k < spares; ++k)
        m.spareMark[k] = SupplyPic(in, spare[k]) ? kPad.sparePic * u : p.Width(kSupplyWord[spare[k]], kPad.spareWord * u);
    {
        RoleAs vc(p, kRoleSupplyCount);
        m.spareCount = p.Width(L"888", kPad.spareCount * u);
    }
    for (int k = 0; k < spares; ++k)
        m.spareW += (k ? kPad.spareGap * u : 0) + m.spareMark[k] + kPad.toCount * u + m.spareCount;
    return m;
}
// the cross's half width (the middle's half and its widest arm with its count) and the arms' height out of the middle
float CrossHalf(const PadMeasures& pm, float u, float& tall)
{
    float side = 0;
    tall = kPad.gap * u + kPad.pic * u;
    for (int d = 0; d < 4; ++d)
    {
        if (pm.supply[d] == -2)
            continue;
        const float mw = pm.mark[d], cnt = pm.supply[d] >= 0 ? kPad.toCount * u + pm.count : 0; // (a word: no count)
        if (d == 1 || d == 3)
            side = std::max(side, kPad.gap * u + mw + cnt);
        else
            side = std::max(side, mw / 2 + cnt - pm.mid / 2);
    }
    return pm.mid / 2 + side;
}
// how far the spare row reaches left of the cross's middle: past the down arm's own mark (its half width; the arm off:
// none) and a gap, its width
float SpareReach(const PadMeasures& pm, float u) { return pm.spares ? pm.mark[2] / 2 + kPad.spareGap * u + pm.spareW : 0; }
// the row form's cells: each one's need (its insets, its chip and the gap after it, its mark, the gap and the count's room;
// an entry off: none), the row's width the most of its own (Row::w) and their sum, the room left shared by the cells shown
float CellNeed(const PadMeasures& pm, int i, float u)
{
    if (pm.supply[i] == -2)
        return 0;
    return 2 * kPad.inset * u + (pm.chip[i] > 0 ? pm.chip[i] + kPad.toPic * u : 0) + pm.mark[i] + kPad.toCount * u + pm.count;
}
// the row form's lines: `per` cells a line (Row::maxRows: 2, two lines of two, so it is no wider than the weapons box under it;
// the maintainer's picture of 17 Dec), the entries shown in their order; each entry's line (-1: off), the lines' count
int PadLines(const PadMeasures& pm, int per, int line[4])
{
    int k = 0;
    per = std::max(1, per);
    for (int i = 0; i < 4; ++i)
        line[i] = pm.supply[i] == -2 ? -1 : k++ / per;
    return k ? (k - 1) / per + 1 : 0;
}
// the row form's cells in columns, `per` a line, across `width` from x0 (0: the columns' own need): each entry's cell, as wide
// as its column's widest, the room left shared by the columns; the columns' need
float RowCells(const PadMeasures& pm, int per, float x0, float width, float u, float at[4], float w[4])
{
    int line[4], column[4] = {}, n = 0;
    float need[4] = {}, left[4] = {}, sum = 0;
    PadLines(pm, per, line);
    for (int i = 0, k = 0; i < 4; ++i)
        if (line[i] >= 0)
            column[i] = k++ % std::max(1, per), n = std::max(n, column[i] + 1), need[column[i]] = std::max(need[column[i]], CellNeed(pm, i, u));
    for (int c = 0; c < n; ++c)
        sum += need[c];
    const float extra = n && width > sum ? (width - sum) / static_cast<float>(n) : 0;
    for (int c = 0; c < n; ++c)
        left[c] = x0, x0 += need[c] + extra;
    for (int i = 0; i < 4; ++i)
        at[i] = left[column[i]], w[i] = line[i] >= 0 ? need[column[i]] + extra : 0;
    return sum;
}
} // namespace

// (the cross; the row form's four cells, two a line)
float TallPad(const Model& m, const FrameIn&, Painter& p, float)
{
    const float u = p.GroupU();
    return p.Base().Ceil(PadCross(m) ? p.SignH() + 2 * (kPad.gap + kPad.pic) * u : 2 * kPad.rowH * u + PanelGaps(p, u).row);
}

Size MeasurePad(const Model& m, const Row&, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float, float, int rows)
{
    u = p.GroupU();
    Size s;
    const bool cross = PadCross(m);
    int spare[4] = {};
    bool any = Spares(m, cross, spare) > 0;
    for (int i = 0; i < 4; ++i)
        any = any || EntryOf(m, cross, i).on;
    if (!any)
    {
        s.none = cross ? "nothing on the D-pad" : "no supplies";
        return s;
    }
    const PadMeasures& pm = Measures(e, p, m, in, u);
    StepDroppers(m, *static_cast<PadMeasures*>(e.kindState.get()), in.damage);
    if (!cross) // (trimmed: its widest line's chips, marks and counts, no wider - the trim, LiveEnds; a long key never
                // overlaps its picture; `rows` its cells a line: Row::maxRows, kSpacing.gap between the lines)
    {
        int line[4];
        float at[4], w[4];
        const int lines = std::max(1, PadLines(pm, rows, line));
        s.w = p.Base().Ceil(RowCells(pm, rows, 0, 0, u, at, w)), s.h = p.Base().Ceil(lines * pm.rowH + (lines - 1) * PanelGaps(p, u).row), s.rows = rows;
        return s;
    }
    // (its right half the cross's; its left the cross's, or the spare row's reach when that is wider)
    float tall = 0;
    const float half = CrossHalf(pm, u, tall);
    s.w = half + std::max(half, SpareReach(pm, u)), s.h = p.Base().Ceil(pm.mid + 2 * tall);
    return s;
}

float WidePad(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u) { return MeasurePad(m, row, e, in, p, u, 0, 0, 0, row.maxRows).w; }

void KeysPad(const Model& m, const ElementOut& e, Hash& k, Hash&, Hash& l)
{
    const Supplies& v = m.supplies;
    k.Fact(m.input.device).Fact(m.input.family);
    for (int i = 0; i < 4; ++i)
        k.Fact(m.input.slots[i].glyph).Fact(m.input.slots[i].key).Fact(m.input.dpad[i].action).Fact(m.input.dpad[i].word);
    k.I(static_cast<int>(v.nano.k)).I(static_cast<int>(v.batt.k)).I(static_cast<int>(v.cm.k)).I(static_cast<int>(v.mines.k));
    l.Fact(v.nano).Fact(v.batt).Fact(v.cm).Fact(v.mines);
    for (const Launcher& x : m.weapons.launchers)
        if (x.kind.Has() && (x.kind.v == kLaunchMine || x.kind.v == kLaunchCm))
            l.I(ReloadKey(x.refire, x.since, m.given.motion));
    if (!e.kindState)
        return;
    const PadMeasures& pm = *static_cast<const PadMeasures*>(e.kindState.get());
    GaugePadKeys(m, pm.edges, k); // (the answering arms lit: h2_gauge.h; their beat is the frame's light)
    for (const PadMeasures::Dropper& d : pm.dropper) // (damaged or lost: its stages are its picture's poses)
        k.I(d.at).I(d.id).I(d.stage == kDamageLost ? 2 : d.stage ? 1 : 0);
    if (!pm.damageLook)
        return;
    k.I(static_cast<int64_t>(DamageLookKey(*pm.damageLook)));
    l.I(static_cast<int64_t>(pm.damage.Key(*pm.damageLook, m.given.t, m.given.motion)));
}

void PaintPad(Ctx& c)
{
    Painter& p = c.p;
    const Model& md = c.m;
    const float u = c.p.GroupU(), x0 = c.e.x0, y0 = c.e.y0, x1 = c.e.x1, y1 = c.e.y1;
    const bool cross = PadCross(md);
    const PadMeasures& pm = Measures(c.e, p, md, c.in, u);
    float tall = 0;
    const float cx = cross ? x1 - CrossHalf(pm, u, tall) : (x0 + x1) / 2, cy = (y0 + y1) / 2, arm = pm.mid / 2 + kPad.gap * u;
    if (c.chrome && cross) // the middle: a small D-pad (its outline, no panel round the sub-panel)
    {
        const float a = pm.mid / 2, t = a / 3;
        if (!(c.in.buttons && md.input.family.Has() && p.PadMark(cx, cy, 2 * a, md.input.family.v, 1.4f, kFamKeyGrey, 0.8f)))
            p.Line({{cx - t, cy - a}, {cx + t, cy - a}, {cx + t, cy - t}, {cx + a, cy - t}, {cx + a, cy + t}, {cx + t, cy + t}, {cx + t, cy + a},
                    {cx - t, cy + a}, {cx - t, cy + t}, {cx - a, cy + t}, {cx - a, cy - t}, {cx - t, cy - t}, {cx - t, cy - a}},
                   1.4f, kFamKeyGrey, 0.8f);
    }
    char path[40];
    if (c.chrome && cross)
        for (int d = 0; d < 4; ++d)
            if (md.input.dpad[d].action.IsUnknown())
                snprintf(path, sizeof path, "input.dpad[%d].action", d), c.Unknown(path);
    if (c.chrome) // (a supply's count not given: named, drawn or hidden by the row's form)
        for (int s = 0; s < 4; ++s)
            if (SupplyFact(md.supplies, s)->IsUnknown())
                c.Unknown(kSupplyPath[s]);
    float cellX[4] = {}, cellW[4] = {}, lineY[4] = {};
    int line[4] = {};
    if (!cross) // (each line's cells across the box; its middle a row and a gap under the one before: MeasurePad)
    {
        PadLines(pm, c.e.rows, line);
        RowCells(pm, c.e.rows, x0, x1 - x0, u, cellX, cellW);
        for (int i = 0; i < 4; ++i)
            lineY[i] = y0 + std::max(0, line[i]) * (pm.rowH + PanelGaps(p, u).row) + pm.rowH / 2;
    }
    // (its numbers set after every cell: no number is ever covered; then what only a dropper's hit or loss shows)
    struct Num
    {
        float x, y, px, tier;
        const char* anchor;
        int supply;
        float markX, ring; // its mark's middle, and how far round it its dropper's ring stands (kPad.ring; the spare row's smaller)
    };
    struct Cell
    {
        DamagePart part;
        const DamageLife* life;
        const DamagePicture* picture;
    };
    std::vector<Num> nums;
    std::vector<Cell> hurt;
    const DamageLook& damage = DamageOf(pm.damageLook);
    auto lost = [&](int s) {
        const PadMeasures::Dropper* d = pm.Of(s);
        return d && d->stage == kDamageLost;
    };
    // (a supply's mark, `paint`ed with its key chip or without: whole, or its one dropper's as its damage has it. From bx0 - its
    // key chip's start, `key` of it px - to bx1, its middle at y; free0, free1: how far its strips may reach. Bare: it stands on
    // free ground. A lost one's: red, a stroke through it, no key)
    auto mark = [&](int s, float y, float bx0, float key, float bx1, float hy, float free0, float free1, const std::function<void(bool)>& paint) {
        const PadMeasures::Dropper* d = pm.Of(s);
        if (!d || !d->stage)
        {
            if (c.chrome)
                paint(true);
            return;
        }
        Cell cell;
        cell.life = pm.damageLook ? pm.damage.Find(d->id) : nullptr, cell.part.id = d->id, cell.part.bare = true;
        cell.part.x0 = bx0, cell.part.y0 = y - hy, cell.part.x1 = bx1, cell.part.y1 = y + hy, cell.part.name = bx0 + key;
        cell.part.free0 = free0, cell.part.free1 = free1, cell.part.letter = 1.15f * hy; // (a picture reads as letters this share of it would)
        DamagePicture& pic = pm.picture[d - pm.dropper];
        if (c.chrome)
        {
            pic = DamagePicture();
            const bool losing = cell.life && LossAge(damage, *cell.life, md.given.t, md.given.motion) >= 0;
            if (d->stage != kDamageLost || losing)
            {
                const DamageHold hold(p);
                paint(true), DamageTake(p, hold, damage, cell.part, losing, pic);
            }
            if (d->stage == kDamageLost)
            {
                const DamageHold hold(p);
                paint(false), DamageLeave(p, hold, damage, true, pic);
                StrikeOut(p, damage, {bx0 + key - 2 * u, y + hy + u}, {bx1 + 2 * u, y - hy - u}, pic);
            }
        }
        DamageStand(c, damage, cell.part, cell.life, pic);
        cell.picture = &pic, hurt.push_back(cell);
    };
    for (int i = 0; i < 4; ++i)
    {
        const int s = pm.supply[i];
        if (s == -2)
            continue;
        const float mw = pm.mark[i];
        // where its mark's middle stands, and its count's anchor
        float mx = 0, my = 0, nx = 0, ex = 0;
        const char* anchor = "lm";
        if (cross)
        {
            switch (i)
            {
            case 0: mx = cx, my = cy - arm - kPad.pic * u / 2; break;
            case 2: mx = cx, my = cy + arm + kPad.pic * u / 2; break;
            case 1: mx = cx + arm + mw / 2, my = cy; break;
            default: mx = cx - arm - mw / 2, my = cy; break;
            }
            nx = i == 3 ? mx - mw / 2 - kPad.toCount * u : mx + mw / 2 + kPad.toCount * u;
            anchor = i == 3 ? "rm" : "lm";
        }
        else
        {
            ex = cellX[i];
            const float left = ex + kPad.inset * u + (pm.chip[i] > 0 ? pm.chip[i] + kPad.toPic * u : 0);
            // (the count right after its mark, the room left at the cell's end: a count never reads as the next chip's)
            mx = left + mw / 2, my = lineY[i], nx = left + mw + kPad.toCount * u, anchor = "lm";
        }
        const float hy = (cross ? kPad.pic * u : pm.rowH) / 2 + 3 * u;
        const float gx0 = cross ? (i == 3 ? nx - pm.count - 2 * u : mx - mw / 2 - 4 * u) : ex;
        const float gx1 = cross ? (i == 3 ? mx + mw / 2 + 4 * u : nx + pm.count + 2 * u) : ex + cellW[i];
        if (c.chrome && !lost(s)) // (the warnings at each gauge, h2_gauge.h: the answering arm or key cell lit while its warning holds)
        {
            bool out = false;
            const int st = GaugeArm(md, c.in.edges, s, out);
            PaintGaugeArm(c, gx0, my - hy, gx1, my + hy, st, out);
        }
        auto paint = [&](bool withKey) {
            if (!cross && withKey) // (its key chip: the binding's key, or its button's word; not read: none, named)
            {
                bool unk = false;
                KeyWord(md.input.slots[i], unk);
                if (unk)
                    snprintf(path, sizeof path, "input.slots[%d].glyph", i), c.Unknown(path);
                if (!pm.key[i].empty())
                {
                    VoiceAs vo(p, kBody);
                    float cw = 0;
                    if (!ButtonChip(p, c.in, md, md.input.slots[i], ex + kPad.inset * u, my - p.SignH() / 2, true, cw))
                        p.Chip(ex + kPad.inset * u, my - p.SignH() / 2, pm.key[i], kFamKeyGrey);
                }
            }
            if (s >= 0)
            {
                const Picture* pic = SupplyPic(c.in, s);
                if (!(pic && p.Item(s + 1, pic, mx, my, kPad.pic * u)))
                {
                    RoleAs vo(p, kRoleSupplyLabel);
                    p.Word(mx, my, kSupplyWord[s], kPad.word * u, "mm", 0.86f);
                }
            }
            else // (an action with no picture: its word, the player's own)
            {
                RoleAs vo(p, kRoleSupplyLabel);
                p.Word(mx, my, pm.word[i], kPad.word * u, "mm", 0.86f);
            }
        };
        const float key = cross || !(pm.chip[i] > 0) ? 0 : pm.chip[i] + kPad.toPic * u, bx0 = mx - mw / 2 - key, bx1 = mx + mw / 2;
        const bool before = cross && i == 3; // (its count before it)
        mark(s, my, bx0, key, bx1, kPad.pic * u / 2, before ? nx + u : cross ? bx0 - 10 * u : ex, before ? bx1 + 10 * u : nx - u, paint);
        if (s >= 0)
            nums.push_back({nx, my, kPad.count * u, lost(s) ? damage.count : 1, anchor, s, mx, kPad.ring * u});
    }
    // the spare row: under the left arm, at the down arm's height, ending a gap left of the down arm's mark - each
    // supply's picture (none given: its word) and its count after it, smaller than the arms'
    const float sy = cy + arm + kPad.pic * u / 2;
    float sx = cx - SpareReach(pm, u);
    for (int k = 0; k < pm.spares; ++k)
    {
        const int s = pm.spare[k];
        const float mw = pm.spareMark[k], mx = sx + mw / 2;
        mark(s, sy, sx, 0, sx + mw, kPad.sparePic * u / 2, sx - kPad.spareGap * u, sx + mw + (kPad.toCount - 1) * u, [&](bool) {
            const Picture* pic = SupplyPic(c.in, s);
            if (!(pic && p.Item(s + 1, pic, mx, sy, kPad.sparePic * u)))
            {
                RoleAs vo(p, kRoleSupplyLabel);
                p.Word(mx, sy, kSupplyWord[s], kPad.spareWord * u, "mm", 0.86f);
            }
        });
        nums.push_back({sx + mw + kPad.toCount * u, sy, kPad.spareCount * u, lost(s) ? damage.count : 0.86f, "lm", s, mx, kPad.ring * u * kPad.sparePic / kPad.pic});
        sx += mw + kPad.toCount * u + pm.spareCount + kPad.spareGap * u;
    }
    RoleAs vo(p, kRoleSupplyCount);
    for (const Num& n : nums)
    {
        const Fact<int>& f = *SupplyFact(md.supplies, n.supply);
        c.Live(n.x, n.y, f.Has() ? std::to_wstring(f.v) : std::wstring(), n.px, n.anchor, n.tier);
    }
    for (const Num& n : nums) // (a dropper's reload, round its picture)
        if (const PadMeasures::Dropper* d = pm.Of(n.supply); d && d->at >= 0 && static_cast<size_t>(d->at) < md.weapons.launchers.size())
            PaintReload(c, md.weapons.launchers[static_cast<size_t>(d->at)].refire, md.weapons.launchers[static_cast<size_t>(d->at)].since, roundf(n.markX), roundf(n.y), floorf(n.ring));
    for (const Cell& d : hurt) // (last, as the weapons box's: PaintWeapons)
        DamageFlash(c, damage, d.part, d.life, *d.picture);
}
} // namespace h2
