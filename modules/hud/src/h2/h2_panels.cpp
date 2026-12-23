// What HUD 2's panels as kinds (h2_kinds.h) share: the parts (meters, moving parts) and the panels' own helpers. The panels, a
// file each: the target card with K1 (h2_panels_card.cpp), the contact list (h2_panels_list.cpp), the weapons box
// (h2_panels_weapons.cpp), the pad's supplies (h2_panels_pad.cpp). Where they sit and what they hold follow PX4 as px4_panels.cpp
// builds it (Build: the card; List; Weapons; Consumables), drawn from h2_model.h's facts: a fact the model does not know
// shows the row's unknown form (h2_elements.cpp), a fact that is none shows nothing.
#include "h2_panels_kit.h"
#include "h2_archnews.h" // (the low rows' warning)
#include "h2_buttons.h"
#include "h2_edges.h" // (a closed panel's title: the Neural Net's)

#include "str.h"
#include "ui/linebreak.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwctype>

namespace h2
{
// A RANGE IN WORDS (the maintainer, 18 Dec 17:25, OW 2155: "no space between the number and the unit ... three digits: 1650
// meters is now 1.65km, 250 m is now 250m"): three significant figures, the unit against them - 640m, 1.65km, 9.90km, 98.0km,
// 250km; each form chosen by the value rounded as it shows, so 999.6 m reads 1.00km, never 1000m
std::wstring Dist(float metres)
{
    wchar_t b[32];
    const float m = std::max(0.0f, metres);
    if (m < 999.5f)
        swprintf(b, 32, L"%.0fm", m);
    else if (m < 9995)
        swprintf(b, 32, L"%.2fkm", m / 1000);
    else if (m < 99950)
        swprintf(b, 32, L"%.1fkm", m / 1000);
    else
        swprintf(b, 32, L"%.0fkm", m / 1000);
    return b;
}
std::wstring DistWidest(Painter& p, float px, int role)
{
    if (role >= 0)
    {
        RoleAs vo(p, role);
        return DistWidest(p, px);
    }
    wchar_t d = L'0';
    float most = -1;
    for (wchar_t c = L'0'; c <= L'9'; ++c) // (the font's widest figure: a modded font's need not share one width)
        if (const float w = p.Width(std::wstring(1, c), px); w > most)
            most = w, d = c;
    // (Dist's forms to 999 km, each figure the widest: the widest of them)
    const std::wstring all[4] = {std::wstring{d, d, d} + L"m", std::wstring{d, L'.', d, d} + L"km", std::wstring{d, d, L'.', d} + L"km",
                                 std::wstring{d, d, d} + L"km"};
    std::wstring wide;
    for (const std::wstring& s : all)
        if (wide.empty() || p.Width(s, px) > p.Width(wide, px))
            wide = s;
    return wide;
}

std::wstring Upper(const std::wstring& s)
{
    return str::Upper(s);
}
std::vector<std::wstring> WordLines(Painter& p, std::initializer_list<int> roles, const std::wstring& s, float px, float first, float room, int most, float end)
{
    const OneBase& o = p.Base();
    const auto wide = [&](const std::wstring& t) {
        float w = 0;
        for (const int role : roles)
        {
            RoleAs vo(p, role);
            w = std::max(w, o.Of(p.Width(t, px)));
        }
        return w;
    };
    std::vector<std::wstring> out = linebreak::Rows(s, o.Of(first), o.Of(room), static_cast<size_t>(std::max(0, most)), wide);
    if (most > 0 && !out.empty())
    {
        RoleAs vo(p, *roles.begin());
        out.back() = p.Fit(out.back(), px, (out.size() == 1 ? first : room) - end);
    }
    return out;
}
float LineStep(Painter& p, int role, float px)
{
    RoleAs vo(p, role);
    float top = 0, foot = p.Px(px), low = 0, deep = 0;
    if (p.InkRows(L"H", px, top, foot) && p.InkRows(L"gjpqy", px, low, deep))
        return p.Base().Ceil(foot - top + std::max(0.0f, deep - foot));
    return p.Base().Ceil(foot - top);
}

// ---- shared parts
std::vector<std::vector<P>> BarCells(float x0, float y, float x1, float h, int n, float gap, float slant)
{
    std::vector<std::vector<P>> out;
    if (n <= 0)
        return out;
    const float step = (x1 - x0) / n;
    for (int i = 0; i < n; ++i)
    {
        const float a = x0 + step * i + (step > 0 ? gap / 2 : -gap / 2), b = x0 + step * (i + 1) - (step > 0 ? gap / 2 : -gap / 2);
        const float l = std::min(a, b), r = std::max(a, b);
        out.push_back({{l + slant, y}, {r + slant, y}, {r, y + h}, {l, y + h}});
    }
    return out;
}

Lists* LowSlot(Ctx& c, uint64_t key, uint64_t bar)
{
    // (nothing left: nothing to paint)
    const bool low = c.e.lows && c.e.lows->Low(bar);
    Lists* const out = c.Own(low ? key : 1, 1);
    c.e.slots[c.e.slotsUsed - 1].lowBar = low ? bar : 0;
    if (out && out->v[kLCells].capacity() < 160) // (room for a bar's light and its cells once: one that drops low in a fight allocates nothing)
        out->v[kLCells].reserve(160), out->v[kLInk].reserve(72);
    return low ? out : nullptr;
}
void LowPaint(Ctx& c, Lists& out, const std::vector<std::vector<P>>& cells, float lit, int fam)
{
    Look k = c.p.LookOf();
    for (int e = 0; e < 2; ++e)
        k.fam[kFamOwn1][e] = Mix(k.fam[fam][e], 0xFF5A38, kRowWarn[kRowHull].red); // (the arch's low row: h2_archship.cpp PaintRowCells)
    Painter q = c.p.With(out, k);
    q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
    for (size_t i = 0; i < cells.size() && static_cast<float>(i) < lit; ++i)
        q.Fill(cells[i], kFamOwn1, 0, 0.85f * std::min(1.0f, lit - static_cast<float>(i)), out.v[kLInk]);
    q.EventRowGlow(cells, lit, kFamOwn1, out.v[kLCells]);
    if (!q.ok)
        c.p.ok = false, c.p.why = q.why;
}

void Meter(Ctx& c, int id, const std::vector<std::vector<P>>& cells, bool mirror, int fam, const Fact<float>& value, const char* fact, uint64_t bar)
{
    std::vector<CellShape> s;
    if (c.chrome)
    {
        s.reserve(cells.size());
        for (const std::vector<P>& q : cells)
            s.push_back({{q}, q});
    }
    Meter(c, id, s, mirror, fam, value, fact, bar);
}

// a meter's passes, each a block of n + 1 starts in ElementOut::cells: the black cover under its lit cells where their bodies are
// laid over (MeterAt::cover, in the bed layer: under the adding cells), the lit cells, their pattern over them (MeterAt::over)
static int MeterLayers(bool cover, bool over, int (&layers)[3])
{
    int n = 0;
    if (cover)
        layers[n++] = kLBed;
    layers[n++] = kLCells;
    if (over)
        layers[n++] = kLInk;
    return n;
}
// the covers' block is laid from the crown out (j-th: the cell at() index), so the lit ones are its first cells: one copy into
// the meter's slot, drawn with every element's live slots in the bed layer (a mirrored meter: left, right, left ..). Kept in the
// bed layer instead, the unlit covers between the lit ones and the beds after them cut that layer's run: a draw more a meter
// (the fight frame 24 where the slot's live draw makes it 23; h2_frame.cpp Plan)
static int CoverAt(int j, bool mirror, int half)
{
    return !mirror || j >= 2 * half ? j : (j & 1) ? half + j / 2 : half - 1 - j / 2; // (an odd count's last: never lit, itself)
}
int MeterOverSlots(Ctx& c)
{
    const size_t at = c.e.slotsUsed;
    c.e.slotsUsed += kOverSlots;
    if (c.e.slots.size() < c.e.slotsUsed)
        c.e.slots.resize(c.e.slotsUsed);
    return static_cast<int>(at);
}
// a meter's pattern where it is laid in slots (MeterAt::overIn): its first `lit` cells of each half, the pattern as it was made. Each
// slot holds every so-many-th cell, so a cell that fills or empties sends its own slot and not the run; none lit: emptied
static void MeterOvers(Ctx& c, const ElementOut::MeterAt* mt, const size_t* st, int lit, uint64_t key, int overAt)
{
    const int slots = overAt < 0 ? 1 : kOverSlots, per = mt && mt->mirror ? 2 : 1;
    const size_t was = c.e.slotsUsed;
    if (overAt >= 0)
        c.e.slotsUsed = static_cast<size_t>(overAt);
    for (int j = 0; j < slots; ++j)
    {
        const int n = lit > j ? (lit - 1 - j) / slots + 1 : 0; // (its cells of a half)
        Lists* out = c.Own(n ? Hash().I(0x4F56).I(static_cast<int64_t>(key)).I(j).I(n).h : 1);
        for (int i = 0; out && i < n; ++i)
        {
            const size_t a = st[(j + i * slots) * per], b = st[(j + i * slots) * per + per];
            out->v[kLInk].insert(out->v[kLInk].end(), mt->overs.begin() + static_cast<ptrdiff_t>(a), mt->overs.begin() + static_cast<ptrdiff_t>(b));
        }
    }
    if (overAt >= 0)
        c.e.slotsUsed = was;
}
void Meter(Ctx& c, int id, const std::vector<CellShape>& cells, bool mirror, int fam, const Fact<float>& value, const char* fact, uint64_t bar, int overAt)
// (`cells` read only with the chrome: the callers hand an empty list otherwise, so a frame that only moves a range makes none)
{
    ElementOut& e = c.e;
    if (c.chrome)
    {
        const int n = static_cast<int>(cells.size()), half = mirror ? n / 2 : n;
        auto at = [&](int i) -> const CellShape& {
            return mirror ? (i < half ? cells[static_cast<size_t>(half - 1 - i)] : cells[static_cast<size_t>(i)]) : cells[static_cast<size_t>(i)];
        };
        ElementOut::MeterAt mt;
        mt.id = id, mt.at = e.cells.size(), mt.n = n, mt.mirror = mirror, mt.known = value.Has();
        const bool hidden = value.IsUnknown(); // (no cells, no beds: nothing for a fact not given)
        for (int i = 0; i < n && !hidden; ++i)
        {
            for (const std::vector<P>& q : at(i).parts)
                c.p.CellBed(q);
            c.p.CellOf(at(i).parts, at(i).outline, fam, false, e.kept.v[kLLight]);
        }
        // (the cover under the lit cells where their bodies are laid over, the lit cells, then a pattern laid over them in its
        // own colour: CellPattern::over)
        // (the pattern laid in slots: a straight bar's; the arch's where its caller kept places for it, but not over a house's marks,
        // which lie on it)
        mt.over = c.p.PatternIsOver(), mt.cover = c.p.CellCovers();
        mt.overIn = mt.over && (c.p.PatternIsStraight() || (overAt >= 0 && std::all_of(cells.begin(), cells.end(), [](const CellShape& s) { return s.marks.empty(); })));
        int layers[3];
        const int passes = MeterLayers(mt.cover, mt.over, layers);
        // (its cells' vertices are kept apart, the lit ones drawn alone: a straight row's one light is the slot's, below; an arch's each cell's)
        const bool joined = !mirror && n > 0 && c.p.CellsJoin();
        const int lightWas = c.p.SetCellLight(joined ? Painter::kLightNone : Painter::kLightEach);
        mt.along = c.p.CellsAlong(), mt.fam = fam;
        for (int i = 0; i < n && joined && value.Has(); ++i)
        {
            mt.glows.emplace_back();
            for (const std::vector<P>& part : at(i).parts)
                mt.glows.back().insert(mt.glows.back().end(), part.begin(), part.end());
        }
        for (int pass = 0; pass < passes; ++pass)
        {
            const bool bed = layers[pass] == kLBed, in = bed || (mt.overIn && layers[pass] == kLInk); // (in: laid in the slot)
            std::vector<V>& v = bed ? mt.covers : in ? mt.overs : e.kept.v[layers[pass]];
            Span reg;
            reg.layer = layers[pass], reg.first = v.size();
            for (int j = 0; j < n; ++j)
            {
                const int i = in ? CoverAt(j, mirror, half) : j;
                e.cells.push_back(v.size());
                if (!value.Has())
                    continue;
                if (bed)
                    c.p.CellCover(at(i).parts, v, 1);
                else if (layers[pass] == kLCells)
                    c.p.CellOf(at(i).parts, at(i).outline, fam, true, v, 1, &at(i).rimK);
                else
                    c.p.PatternOver(at(i).parts, at(i).outline, v, 1);
            }
            e.cells.push_back(v.size());
            reg.count = v.size() - reg.first;
            if (!in) // (the covers and a straight bar's pattern: no region, nothing of them in the kept lists)
                e.regions.push_back(reg);
        }
        c.p.SetCellLight(lightWas);
        // the cells' material marks (CellShape::marks, a house's): every cell's in its unlit light in the kept ink, after the
        // meter's regions (before them, the ink's run breaks: a draw more); the lit light a template from the crown out as the
        // covers (the slot lays the lit cells' over them, below). Over its unlit self (alpha a, its colour x u) the lit mark
        // at a (1 - u) / (1 - u a) shows its colour at a, as one lit mark would (what lay under it shows a little less:
        // (1 - a) (1 - that) of it, not 1 - a)
        const CellShape* marked = nullptr;
        for (int i = 0; i < n && !marked && !hidden; ++i)
            marked = at(i).marks.empty() ? nullptr : &at(i);
        if (marked)
        {
            auto as = [&](uint32_t rgb) {
                Look lk = c.p.LookOf();
                lk.fam[kFamOwn1][0] = lk.fam[kFamOwn1][1] = rgb;
                return c.p.With(lk);
            };
            auto scaled = [](uint32_t rgb, float f) {
                uint32_t o = 0;
                for (int s = 0; s < 24; s += 8)
                    o |= static_cast<uint32_t>(std::min(255.0f, ((rgb >> s) & 0xFF) * f + 0.5f)) << s;
                return o;
            };
            std::vector<V>& ink = e.kept.v[kLInk];
            bool lit = false;
            for (size_t m = 0; m < marked->marks.size(); ++m)
            {
                const CellShape::Mark& mk = marked->marks[m];
                lit = lit || mk.unlit < 1;
                Painter q = as(scaled(mk.rgb, mk.unlit));
                const size_t from = ink.size();
                for (int i = 0; i < n; ++i)
                    if (m < at(i).marks.size())
                        q.Fill(at(i).marks[m].pts, kFamOwn1, 0, mk.alpha, ink);
                q.CutHole(ink, from);
            }
            for (int j = 0; j < n && lit; ++j)
            {
                const CellShape& cs = at(CoverAt(j, mirror, half));
                mt.markAt.push_back(mt.marks.size());
                for (size_t m = 0; m < cs.marks.size() && value.Has(); ++m)
                {
                    const CellShape::Mark& mk = cs.marks[m];
                    const float a = mk.alpha * (1 - mk.unlit) / std::max(1e-3f, 1 - mk.unlit * mk.alpha);
                    if (a <= 0)
                        continue;
                    Painter q = as(mk.rgb);
                    const size_t from = mt.marks.size();
                    q.Fill(mk.pts, kFamOwn1, 0, a, mt.marks);
                    q.CutHole(mt.marks, from);
                }
            }
            if (lit)
                mt.markAt.push_back(mt.marks.size());
        }
        e.meters.push_back(std::move(mt));
        if (value.IsUnknown())
            c.Unknown(fact);
    }
    const ElementOut::MeterAt* mt = nullptr;
    for (const ElementOut::MeterAt& x : e.meters)
        if (x.id == id)
            mt = &x;
    if (!mt || !mt->known || !value.Has())
        return overAt >= 0 ? MeterOvers(c, nullptr, nullptr, 0, 0, overAt) : void();
    mirror = mt->mirror;
    const int half = mirror ? mt->n / 2 : mt->n; // (the cells are made only with the chrome: their count is the meter's)
    const float v = std::max(0.0f, std::min(1.0f, value.v)), lit = v * half;
    const int k = std::min(half, static_cast<int>(floorf(lit)));
    const float f = lit - k;
    int layers[3];
    const int a = mirror ? half - k : 0, b = mirror ? half + k : k, passes = MeterLayers(mt->cover, mt->over, layers);
    auto starts = [&](int pass) { return e.cells.data() + mt->at + static_cast<size_t>(pass) * static_cast<size_t>(mt->n + 1); };
    for (int pass = 0; pass < passes && b > a; ++pass)
    {
        if (layers[pass] == kLBed || (mt->overIn && layers[pass] == kLInk)) // (the covers, a straight bar's pattern: the slot's, below)
            continue;
        const size_t* st = starts(pass);
        Span s;
        s.layer = layers[pass], s.first = st[a], s.count = st[b] - st[a];
        e.spans.push_back(s);
    }
    // its slots, each made again only for what it holds:
    // - the covers from the crown out - the lit ones the block's first b - a, the partial cells' next to them once more than half lit
    //   (under one less lit what lies under shows as before) - and the lit cells' marks. Why half: a cover is whole or none (it was a
    //   cell of the kept run before the slot held it), and from half lit the partial body is the larger share of what the cell
    //   shows, so it is laid over as a lit one is; under half, the dark under it would read as a hole. (Scaled by q / 64 in the
    //   slot instead it would fade with the body at no draw more: not done, a picture change.)
    // - its pattern (MeterOvers)
    // - a straight row's one light, made again when the share moves a 64th
    // - the partial cell(s): the next cell's overlay, whole, its share the slot's LIGHT - a value that creeps sends nothing until it
    //   passes into another cell
    const int q = static_cast<int>(f * 64), covered = mt->cover ? (b - a) + (k < half && q >= 32 ? (mirror ? 2 : 1) : 0) : 0;
    const bool partial = k < half && q > 0, marked = !mt->markAt.empty();
    Hash h;
    h.I(id).I(static_cast<int64_t>(mt->at)).F(c.W).F(c.H).I(static_cast<int64_t>(c.lookKey));
    const int seat = mt->overIn ? passes - 2 : passes - 1; // (a pass of the kept lists)
    const std::vector<V>& at0 = e.kept.v[layers[seat]]; // (where its cells stand: they move with the rows over them)
    if (const size_t first = starts(seat)[0]; first < at0.size())
        h.F(at0[first].x).F(at0[first].y);
    if (!mt->overs.empty()) // (which picture: a bar of the same cells and another ship)
        h.F(mt->overs[0].u).F(mt->overs[0].v).I(mt->overs[0].col);
    const bool glows = !mt->glows.empty() && (k > 0 || q > 0);
    h.I(mt->fam);
    if (bar) // (the arch's rows have theirs: h2_archnews.h)
        if (Lists* const red = LowSlot(c, Hash(h).I(k).I(q).I(0x4C4F57).h, bar))
            LowPaint(c, *red, mt->glows, static_cast<float>(k) + static_cast<float>(q) / 64, mt->fam);
    const std::vector<size_t>& ms = mt->markAt;
    if (Lists* out = c.Own(covered > 0 || (marked && b > a) ? Hash(h).I(1).I(b - a).I(covered).h : 1))
    {
        if (covered > 0)
        {
            const size_t* st = starts(0);
            std::vector<V>& to = out->v[kLBed];
            if (to.capacity() < mt->covers.size()) // (room for the row once: another cell lit allocates nothing)
                to.reserve(mt->covers.size());
            to.insert(to.end(), mt->covers.begin() + static_cast<ptrdiff_t>(st[0]), mt->covers.begin() + static_cast<ptrdiff_t>(st[covered]));
        }
        if (marked && b > a) // (the template's first b - a)
            out->v[kLInk].insert(out->v[kLInk].end(), mt->marks.begin(), mt->marks.begin() + static_cast<ptrdiff_t>(ms[static_cast<size_t>(b - a)]));
    }
    if (mt->overIn || overAt >= 0)
        MeterOvers(c, mt, starts(passes - 1), mt->overIn ? k : 0, h.h, overAt);
    if (!mt->glows.empty())
        if (Lists* out = c.Own(glows ? Hash(h).I(2).I(k).I(q).h : 1); out && glows)
        {
            Painter r = c.p.With(*out);
            r.Into({e.x0, e.y0, e.x1, e.y1});
            r.SetGlowDir(mt->along);
            r.RowGlow(mt->glows, static_cast<float>(k) + static_cast<float>(q) / 64, mt->fam, out->v[kLCells]);
            if (!r.ok)
                c.p.ok = false, c.p.why = r.why;
        }
    Lists* out = c.Own(partial ? Hash(h).I(3).I(k).h : 1, partial ? q / 64.0f : 1.0f);
    if (!out || !partial)
        return;
    const int next = std::min(mt->n, b - a + (mirror ? 2 : 1)); // (the templates from the crown out: the partial cells' stand after the lit ones')
    if (marked)
        out->v[kLInk].insert(out->v[kLInk].end(), mt->marks.begin() + static_cast<ptrdiff_t>(ms[static_cast<size_t>(b - a)]),
                             mt->marks.begin() + static_cast<ptrdiff_t>(ms[static_cast<size_t>(next)]));
    for (int pass = 0; pass < passes; ++pass)
    {
        if (layers[pass] == kLBed)
            continue;
        const size_t* st = starts(pass);
        std::vector<V>& to = out->v[layers[pass]];
        if (mt->overIn && layers[pass] == kLInk)
        {
            to.insert(to.end(), mt->overs.begin() + static_cast<ptrdiff_t>(st[b - a]), mt->overs.begin() + static_cast<ptrdiff_t>(st[next]));
            continue;
        }
        const std::vector<V>& src = e.kept.v[layers[pass]];
        size_t most = 0; // (room for the largest cell twice once: the partial cell moving on allocates nothing)
        for (int i = 0; i < mt->n; ++i)
            most = std::max(most, st[i + 1] - st[i]);
        if (to.capacity() < 2 * most)
            to.reserve(2 * most);
        for (int pos : {mirror ? half - 1 - k : k, mirror ? half + k : -1})
            if (pos >= 0)
                to.insert(to.end(), src.begin() + static_cast<ptrdiff_t>(st[pos]), src.begin() + static_cast<ptrdiff_t>(st[pos + 1]));
    }
}

Lists* PartTemplate(Ctx& c, int id)
{
    if (c.e.parts.size() <= static_cast<size_t>(id))
        c.e.parts.resize(static_cast<size_t>(id) + 1);
    if (!c.chrome)
        return nullptr;
    ++c.e.partsMade;
    c.e.parts[static_cast<size_t>(id)].Clear();
    return &c.e.parts[static_cast<size_t>(id)];
}

void PartAt(Ctx& c, int id, float dx, float dy)
{
    // (its copy as painted, standing at its slot's pose: a part that moves makes and sends nothing again)
    Hash h;
    h.I(1000 + id).I(c.e.partsMade); // (the template's making: a copy of an old template never stands)
    Lists* out = c.Own(h.h, 1, Pose::At({dx, dy}));
    if (!out || c.e.parts.size() <= static_cast<size_t>(id))
        return;
    const Lists& t = c.e.parts[static_cast<size_t>(id)];
    for (int L = 0; L < kLayers; ++L)
        out->v[L].insert(out->v[L].end(), t.v[L].begin(), t.v[L].end());
}

namespace panelkit
{
// a binding's word: the pad's button, else the key's name; empty: none or unknown (`unknown` set)
std::wstring KeyWord(const Binding& k, bool& unknown)
{
    unknown = false;
    if (k.glyph.Has())
        return GlyphWord(k.glyph.v);
    if (k.key.Has())
        return Upper(k.key.v);
    unknown = k.glyph.IsUnknown() && k.key.IsUnknown();
    return std::wstring();
}

// a binding's chip in its button's own shape (h2_buttons.h ChipFace: a pad button always, OW 2573; a key with FrameIn::buttons
// and the family known), drawn or, with `draw` false, only measured, its width in `w` - the one path and the one size of
// every key chip; false: the caller's Painter::Chip, today's, with the key's word (a key with the setting off or the family
// unknown; never a pad button)
bool ButtonChip(Painter& p, const FrameIn& in, const Model& m, const Binding& b, float x, float y, bool draw, float& w)
{
    ButtonFace f;
    if (!ChipFace(in.buttons, b, m.input.family, f))
        return false;
    w = p.Face(x, y, f, draw);
    return true;
}

// a fact's word: its value, or nothing (unknown: noted; none)
std::wstring Said(Ctx& c, const Fact<std::wstring>& f, const char* path, bool upper)
{
    if (f.Has())
        return upper ? Upper(f.v) : f.v;
    if (f.IsUnknown())
        c.Unknown(path);
    return std::wstring();
}

Cap CapOf(Painter& p, int role, float px, const wchar_t* letters)
{
    RoleAs vo(p, role);
    Cap c;
    if (!p.InkRows(letters, px, c.top, c.foot))
        c.top = 0, c.foot = p.Px(px);
    return c;
}
// how far inside its right end (the x a word is set "ra" at) a word's ink ends, px: its last letters `tail` in the voice of
// `role` (InkCols; a slanted letter that inks past its advance: negative) - a word set by its right end is set at the ink's
// end plus this, so its ink, not its advance, keeps the inset (an italic "85 m/s" leaned 2.2 u past it, PANELPAD 5 Dec)
float EndBearing(Painter& p, int role, const std::wstring& tail, float px)
{
    RoleAs vo(p, role);
    float l = 0, r = 0;
    return p.InkCols(tail, px, l, r) ? p.Width(tail, px) - r : 0;
}
LiveEnds& EndsOf(ElementOut& e)
{
    if (!e.kindState)
        e.kindState = std::make_shared<LiveEnds>();
    return *static_cast<LiveEnds*>(e.kindState.get());
}
// a word's width in a role's voice (empty: 0)
float WidthAs(Painter& p, int role, const std::wstring& s, float px)
{
    if (s.empty())
        return 0;
    RoleAs vo(p, role);
    return p.Width(s, px);
}
// how much further in than the insets a row's two ends stand on the house's outline of a box w x h (KeepIn at both ends of
// rows y0..y1 from its top: a cut corner's slant)
float CornerIn(Painter& p, const std::vector<P>& outline, float w, float y0, float y1, float in)
{
    return (p.KeepIn(outline, in, y0, y1, in, 1) - in) + ((w - in) - p.KeepIn(outline, w - in, y0, y1, in, -1));
}
// a key chip's width as the panels draw it (ButtonChip, else Painter::Chip's in the panel's voice, Body: its word and 16 u);
// none or unknown: 0
float ChipW(Painter& p, const FrameIn& in, const Model& m, const Binding& b)
{
    bool unk = false;
    const std::wstring k = KeyWord(b, unk);
    if (k.empty())
        return 0;
    float w = 0;
    VoiceAs vo(p, kBody);
    if (!ButtonChip(p, in, m, b, 0, 0, false, w))
        w = p.KeyW(k);
    return w;
}
float RowMost(const Row& row, Painter& p, float u, float least)
{
    const float full = row.w * u;
    return row.cap > 0 ? std::min(full, std::max(p.Base().Floor(row.cap * p.Base().s) - p.Reach(0) - p.Reach(2), least)) : full;
}
float BesideArch(Painter& p, const FrameIn& in, const Model& m, const Row& row, const ElementOut& e)
{
    constexpr float kNoEnd = 1e9f;
    float edge = 0;
    const float W = static_cast<float>(m.given.W), H = static_cast<float>(m.given.H);
    if ((row.home != Home::BottomRight && row.home != Home::BottomLeft) || !(e.rim.r > 0) || !EdgeGap(*in.layout, row.home, H, edge))
        return kNoEnd;
    const float foot = H - edge;
    const auto stands = [&](float w) { return (row.home == Home::BottomRight ? BoxFoot(e.rim, W - edge - w, W - edge, foot) : BoxFoot(e.rim, edge, edge + w, foot)) >= foot; };
    float lo = 0, hi = W - edge; // (lo a width that stands in the corner, hi one that does not)
    if (stands(hi))
        return kNoEnd;
    for (int i = 0; i < 12; ++i)
    {
        const float mid = (lo + hi) / 2;
        (stands(mid) ? lo : hi) = mid;
    }
    return floorf(lo) - p.Reach(0) - p.Reach(2);
}
float WidestWord(Painter& p, int role, const std::wstring& s, float px)
{
    float most = 0;
    for (size_t at = 0; at < s.size();)
    {
        size_t end = s.find_first_of(L" \n", at);
        end = end == std::wstring::npos ? s.size() : end;
        if (end > at)
            most = std::max(most, WidthAs(p, role, s.substr(at, end - at), px));
        at = end + 1;
    }
    return most;
}
Reload ReloadOf(const Fact<float>& refire, const Fact<float>& since, int motion)
{
    if (!refire.Has() || !since.Has() || !(refire.v > 0))
        return {};
    const float rests = since.v - refire.v - kRingRests;
    return {std::min(1.0f, since.v / refire.v), rests <= 0 ? 1.0f : motion >= 2 ? 0.0f : std::max(0.0f, 1 - rests / kFadeOut)};
}
int ReloadKey(const Fact<float>& refire, const Fact<float>& since, int motion)
{
    const Reload r = ReloadOf(refire, since, motion);
    return r.light > 0 ? 1 + static_cast<int>(r.share * 255) * 32 + static_cast<int>(r.light * 31) : 0;
}
void PaintReload(Ctx& c, const Fact<float>& refire, const Fact<float>& since, float x, float y, float r)
{
    constexpr float kTurn = 6.2831853f, kTrack = 0.25f; // (kTrack: the light of what is not filled yet)
    const Reload now = ReloadOf(refire, since, c.m.given.motion);
    const float wide = std::max(2.0f, roundf(2.6f * c.p.GroupU()));
    const int most = std::max(12, static_cast<int>(ceilf(kTurn * r))), to = static_cast<int>(now.share * most); // (a step a pixel of its way round)
    // (two slots: the faint circle painted once for its place, and the fill, sent again as it goes round)
    const auto part = [&](int id, int step, auto&& paint) {
        const bool any = now.light > 0 && step > 0;
        Lists* const l = c.Own(any ? Hash().I(id).F(x).F(y).F(r).I(step).I(static_cast<int64_t>(c.lookKey)).h : 1, now.light);
        if (l && any)
        {
            Painter q = c.p.With(*l);
            paint(q, l->v[kLInk]);
        }
    };
    part(0x5254, 1, [&](Painter& q, std::vector<V>& ink) {
        q.Dial(x, y, r, wide, 1, kColDark, 0, 0.6f, ink, true), q.Dial(x, y, r, wide, 1, kFamFrame, 0.3f, kTrack, ink);
    });
    part(0x5246, to, [&](Painter& q, std::vector<V>& ink) { q.Dial(x, y, r, wide, static_cast<float>(to) / most, kFamFrame, 0.8f, 1, ink); });
}
// a weapon's own number, its life's (h2_damage.h DamageLife): its place on the ship, the same when the game has taken it off
// (LostWeapon::sub); not read: its place in its list
uint32_t WeaponId(const Fact<int>& sub, bool launcher, int at)
{
    return sub.Has() ? 0x1000000u + static_cast<uint32_t>(sub.v) : (launcher ? 0x3000000u : 0x2000000u) + static_cast<uint32_t>(std::max(0, at));
}
// the look of the frame, or (none given) its numbers as they stand in the code: a lost one is red and crossed out either way
const DamageLook kPlainDamage;
const DamageLook& DamageOf(const DamageLook* look) { return look ? *look : kPlainDamage; }
const wchar_t* StandingWord(int attitude) { return attitude == kHostile ? L"HOSTILE" : attitude == kFriendly ? L"FRIENDLY" : L"NEUTRAL"; }
} // namespace panelkit
using namespace panelkit;

// ---- A PANEL CLOSED TO ITS TITLE BAR (h2_kinds.h)
namespace
{
constexpr float kBarTitle = 22, kBarMark = 13; // (u: the list's own header's)
float BarInk(Painter& p, float u)
{
    return std::max({p.SignH(), CapOf(p, kRolePanelTitle, kBarTitle * u).H(), CapOf(p, kRoleStatus, kBarTitle * u).H() + 2 * p.StatusReach()});
}
void ClosedKeys(const Model& m, const ElementOut& e, Hash& k, Hash&, Hash&)
{
    k.I(0x434C).I(e.row->kind);
    switch (e.row->kind)
    {
    case kElCard: k.Fact(m.target.name).Fact(m.target.attitude), NameKeys(m, k); break;
    case kElList: k.Fact(m.input.targets.glyph).Fact(m.input.targets.key).Fact(m.input.family).Fact(m.hostiles); break;
    case kElWeapons: k.Fact(m.weapons.active); break;
    default: k.Fact(m.edges.nn.news).S(TitleWord(m) ? TitleWord(m) : L""); break;
    }
}
void ClosedPaint(Ctx& c)
{
    if (!c.chrome)
        return;
    Painter& p = c.p;
    const Model& m = c.m;
    const float u = c.u, x0 = c.e.x0 + p.Reach(0), y0 = c.e.y0 + p.Reach(1), x1 = c.e.x1 - p.Reach(2), y1 = c.e.y1 - p.Reach(3), mid = (y0 + y1) / 2;
    const Gaps g = PanelGaps(p, u);
    const ElementKind kind = c.e.row->kind;
    const bool foot = c.e.row->home == Home::BottomLeft || c.e.row->home == Home::BottomRight;
    p.HousePanel(x0, y0, x1, y1);
    const std::vector<P> outline = p.Outline(x0, y0, x1, y1);
    const float ink = BarInk(p, u) / 2, px = kBarTitle * u;
    float x = p.KeepIn(outline, x0 + g.inset, mid - ink, mid + ink, g.inset, 1), end = p.KeepIn(outline, x1 - g.inset, mid - ink, mid + ink, g.inset, -1);
    // (where it opens: down from the top, up from the foot)
    const float r = kBarMark * u / 2, dir = foot ? -1.0f : 1.0f;
    p.Fill({{x, mid - dir * 0.6f * r}, {x + 2 * r, mid - dir * 0.6f * r}, {x + r, mid + dir * 0.9f * r}}, kFamFrame, 0.6f, 1.0f, p.Out().v[kLInk]);
    x += 2 * r + 1.5f * g.iconWord;
    const auto right = [&](const std::wstring& s, const Look& look) { // (a status word at the right end; the title's room ends before it)
        const float w = WidthAs(p, kRoleStatus, s, px) + 2 * Painter::kStatusOver * u;
        if (x + g.C * 4 > end - w)
            return;
        const Cap cap = CapOf(p, kRoleStatus, px);
        Painter q = p.With(look);
        RoleAs vo(q, kRoleStatus);
        q.Status(end - Painter::kStatusOver * u, mid - (cap.top + cap.foot) / 2, s, px, true);
        if (!q.ok)
            p.ok = false, p.why = q.why;
        end -= w + g.wordNumber;
    };
    // (its words in one line whole: smaller where the room asks it)
    const auto title = [&](int role, const std::wstring& s, bool name) {
        const float w = WidthAs(p, role, s, px), size = w > end - x && w > 0 ? std::max(px * (end - x) / w, p.FloorPx()) : px;
        const Cap cap = CapOf(p, role, size);
        const float y = mid - (cap.top + cap.foot) / 2;
        RoleAs vo(p, role);
        name ? NameWord(p, m, m.target.attitude, m.target.name, x, y, s, size, "la", 0.9f) : p.Title(x, y, s, size, "la", 0.86f);
        x += p.Width(s, size);
    };
    switch (kind)
    {
    case kElCard:
    {
        Look look = p.LookOf();
        if (m.target.attitude.Has())
            TagRgb(m, m.target.attitude, look.tint), right(StandingWord(m.target.attitude.v), look);
        title(kRoleCardName, m.target.name.Has() ? m.target.name.v : L"TARGET", m.target.name.Has());
        break;
    }
    case kElList:
    {
        bool unk = false;
        float w = 0;
        const float top = mid - p.SignH() / 2;
        const std::wstring key = KeyWord(m.input.targets, unk);
        if (!key.empty() && !ButtonChip(p, c.in, m, m.input.targets, x, top, true, w))
            w = p.Chip(x, top, key, kFamKeyGrey);
        x += w > 0 ? w + 10 * u : 0;
        if (m.hostiles.Has())
            right(std::to_wstring(m.hostiles.v) + L" HOSTILE", p.LookOf());
        title(kRolePanelTitle, L"TARGETS", false);
        break;
    }
    case kElWeapons:
        if (m.weapons.active.Has())
        {
            RoleAs vo(p, kRoleGroupDigit);
            p.GroupMark(end - p.GroupW() / 2, mid, m.weapons.active.v, true);
        }
        title(kRolePanelTitle, L"WEAPONS", false);
        break;
    default:
        if (const wchar_t* const sit = TitleWord(m))
        {
            RoleAs vo(p, kRoleStatus);
            const Cap cap = CapOf(p, kRoleStatus, px);
            end -= p.Word(end, mid - (cap.top + cap.foot) / 2, sit, px, "ra", 1, 10 + kFamFrame) + 12 * u;
        }
        title(kRolePanelTitle, c.in.edges ? c.in.edges->nnTitle : L"NEURAL NET", false);
        if (m.edges.nn.news.Has() && m.edges.nn.news.v)
        {
            const float d = (c.in.edges ? c.in.edges->dot : 8) * u, cx = x + 6 * u + d / 2;
            p.Cell(p.CutBox(cx - d / 2, mid - d / 2, cx + d / 2, mid + d / 2, 1.5f), kFamGroup, true, p.Out().v[kLCells]);
        }
        break;
    }
}
} // namespace
float ClosedHeight(Painter& p, float u) { return p.Base().Ceil(2 * PanelGaps(p, u).inset + BarInk(p, u)) + p.Reach(1) + p.Reach(3); }
const KindFns& ClosedKind()
{
    static const KindFns k = {nullptr, ClosedKeys, ClosedPaint, false};
    return k;
}

// the windows' key chip (h2_winkit.h): the panels' own
float WinKey(Painter& p, const FrameIn& in, const Model& m, const Binding& b, float x, float mid, bool draw)
{
    float w = ChipW(p, in, m, b);
    if (!draw || !(w > 0))
        return w;
    bool unk = false;
    VoiceAs vo(p, kBody);
    if (!ButtonChip(p, in, m, b, x, mid - p.SignH() / 2, true, w))
        w = p.Chip(x, mid - p.SignH() / 2, KeyWord(b, unk), kFamKeyGrey);
    return w;
}
} // namespace h2
