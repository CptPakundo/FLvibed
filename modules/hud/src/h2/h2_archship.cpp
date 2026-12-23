// The ship in the arch's circle, the circle, the rows' news (h2_archship.h).
#include "h2_archship.h"
#include "h2_barlook.h"
#include "h2_edges.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
constexpr float kPiA = 3.14159265f;
constexpr uint32_t kMendRgb = 0x2A5CFF, kLostShip = 0xA02A1C; // (the blue of the rim's restore; the lost slice: a dark red that is seen this small)
constexpr int kBorder = 3;                                    // (texels round the ship's drawing)
constexpr int kTears = 5;                                     // the strips its torn picture is in

// the colour a part is in, its own turned to the alarm red by `red`
uint32_t Drained(uint32_t own, float red) { return Mix(own & 0xFFFFFF, kAlarmRed, red); }
// the HUD look's own colour, whatever the situation (the words' glow ends are the house's calm: h2_paint.h Look::glow)
uint32_t LookRgb(const Look& k)
{
    return k.glow[0] || k.glow[1] ? Mix(k.glow[0], k.glow[1], 0.5f) & 0xFFFFFF : Mix(k.fam[kFamCalm][0], k.fam[kFamCalm][1], 0.5f) & 0xFFFFFF;
}
// the ship's rows `from` .. `to` of a sheet, each torn strip aside
struct ShipBrush
{
    Painter& q;
    const ShipSheets& s;
    float x, y;
    const float* aside; // (px, kTears of them; null whole)
    void Rows(int sheet, int from, int to, int fam, float a, std::vector<V>& into, float dx = 0) const
    {
        int box[4];
        from = std::max(0, from), to = std::min(s.px, to);
        if (!(a > 0.004f) || to <= from || !q.AtlasOf().SheetAt(s.key + sheet, box))
            return;
        const Atlas& at = q.AtlasOf();
        const float u0 = at.Uf(static_cast<float>(box[0])), u1 = at.Uf(static_cast<float>(box[2]));
        const uint32_t col = Argb(q.Col(fam, x), std::min(1.0f, a)), four[4] = {col, col, col, col};
        for (int k = 0; k < (aside ? kTears : 1); ++k)
        {
            const int r0 = std::max(from, aside ? s.px * k / kTears : 0), r1 = std::min(to, aside ? s.px * (k + 1) / kTears : s.px);
            if (r1 <= r0)
                continue;
            const float x0 = x + dx + (aside ? aside[k] : 0), x1 = x0 + s.px * s.each, v0 = at.Vf(static_cast<float>(box[1] + r0)), v1 = at.Vf(static_cast<float>(box[1] + r1));
            const float t = y + r0 * s.each, b = y + r1 * s.each;
            const P p[4] = {{x0, t}, {x1, t}, {x1, b}, {x0, b}};
            const float uv[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
            q.TexQuad(p, four, uv, into);
        }
    }
};
} // namespace

bool ShipSheets::Make(Atlas& at, const Picture& pic, int lit)
{
    const uint64_t k = Hash().I(0x5419).I(static_cast<int64_t>(pic.key)).I(lit).h;
    if (int had[4]; ok && key == k && at.SheetAt(key, had) && at.SheetAt(key + 1, had)) // (made: the arch's block made again makes no texel)
        return true;
    ok = false;
    const int in = static_cast<int>(pic.lit * pic.n + 0.5f), off = (pic.n - in) / 2;
    if (pic.n < 8 || in < 8 || lit < 8 || pic.argb.size() != static_cast<size_t>(pic.n) * pic.n)
        return false;
    each = static_cast<float>(lit) / std::min(lit, kMost), lit = std::min(lit, kMost);
    px = lit + 2 * kBorder;
    key = k;
    const size_t n = static_cast<size_t>(px) * px;
    std::vector<float> cov(n, 0.0f), body(n, 0.0f), line(n, 0.0f);
    constexpr int kOver = 4;
    for (int y = 0; y < lit; ++y)
        for (int x = 0; x < lit; ++x)
        {
            float sum = 0;
            for (int s = 0; s < kOver * kOver; ++s)
            {
                const int sx = off + std::min(in - 1, static_cast<int>((x + (s % kOver + 0.5f) / kOver) * in / lit));
                const int sy = off + std::min(in - 1, static_cast<int>((y + (s / kOver + 0.5f) / kOver) * in / lit));
                sum += static_cast<float>(pic.argb[static_cast<size_t>(sy) * pic.n + sx] & 0xFF) / 255.0f;
            }
            cov[static_cast<size_t>(y + kBorder) * px + x + kBorder] = sum / (kOver * kOver);
        }
    // (its outline: what lies within `w` px of the outside, the body what is left; the body in scan rows, as the panels' glass)
    const float w = std::max(1.1f, lit / 30.0f);
    const int r = static_cast<int>(ceilf(w + 0.5f)), scan = std::max(1, lit / 21);
    y0 = px, y1 = 0;
    for (int y = kBorder; y < px - kBorder; ++y)
        for (int x = kBorder; x < px - kBorder; ++x)
        {
            const size_t i = static_cast<size_t>(y) * px + x;
            float least = 1;
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx)
                {
                    const float d = sqrtf(static_cast<float>(dx * dx + dy * dy)), k = holo::Clamp01(w + 0.5f - d);
                    const int xx = x + dx, yy = y + dy;
                    const float v = xx < 0 || yy < 0 || xx >= px || yy >= px ? 0.0f : cov[static_cast<size_t>(yy) * px + xx];
                    least = std::min(least, 1 - k * (1 - v));
                }
            line[i] = cov[i] * (1 - least), body[i] = cov[i] * least * ((y / scan) % 2 ? 0.74f : 1.0f);
            if (cov[i] > 0.4f)
                y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
        }
    int box[4];
    return ok = y1 > y0 && at.SheetPlace(key, px, px, line, box) && at.SheetPlace(key + 1, px, px, body, box);
}

void PaintShip(Ctx& c, const ShipSheets& s, const RimAt& at, const ShipNow& n, const LifeNow* life)
{
    const reticleview::Geometry& g = *at.g;
    const bool shown = s.ok && n.ship;
    // (its picture torn with the panels' - the same pictures, LifeNow::tick - or by itself as cruise is cut)
    const bool torn = shown && ((life && life->glitch > 0) || n.stutter >= 0);
    const int tick = !torn ? -1 : life && life->glitch > 0 ? life->tick : n.stutter;
    float aside[kTears] = {};
    if (torn)
        for (int k = 0; k < kTears; ++k)
        {
            const float a = NewsHash(tick * 8 + k, 61), strong = life && life->glitch > 0 ? std::min(1.5f, life->glitch) : 0.8f;
            aside[k] = NewsHash(tick * 8 + k, 62) < 0.35f ? 0.0f : roundf((a < 0.5f ? -1 : 1) * (0.07f + 0.10f * fabsf(2 * a - 1)) * strong * s.px * s.each);
        }
    const int tall = s.y1 - s.y0;
    auto row = [&](float v) { return s.y1 - static_cast<int>(v * tall + (v > 0 ? 0.999f : 0.0f)); };
    const uint32_t rgb = Drained(LookRgb(c.p.LookOf()), roundf(n.red * 32) / 32);
    const int cut = shown ? row(n.level) : 0;
    auto keyed = [&](int id, bool on) { return at.Key(c, 0x5410 + id).I(on).I(on ? static_cast<int64_t>(s.key) : 0).I(on ? tick : 0); };
    auto paint = [&](const Hash& key, float light, bool on, uint32_t a, uint32_t b, auto&& draw) {
        Lists* l = c.Own(Hash(key).I(on ? a : 0).I(on ? b : 0).h, light);
        if (!l || !on)
            return;
        Look wk = c.p.LookOf();
        wk.fam[kFamOwn1][0] = wk.fam[kFamOwn1][1] = a, wk.fam[kFamOwn3][0] = wk.fam[kFamOwn3][1] = b;
        Painter q = c.p.With(*l, wk);
        draw(ShipBrush{q, s, roundf(g.hubX - s.px * s.each / 2), roundf(g.hubY - s.px * s.each / 2), torn ? aside : nullptr}, *l);
    };
    // what is drained: its outline, dim
    paint(keyed(0, shown).I(cut), 1, shown, Mix(rgb, 0xFFFFFF, 0.45f), 0, [&](const ShipBrush& b, Lists& l) { b.Rows(0, 0, cut, kFamOwn1, 0.62f, l.v[kLInk]); });
    // the value just lost over the level, then the level: its body and its outline lit
    const int gone = shown && n.lost > 0 ? row(n.lost) : cut;
    paint(keyed(1, gone < cut).I(gone).I(cut), 1, gone < cut, kLostShip, 0, [&](const ShipBrush& b, Lists& l) { b.Rows(1, gone, cut, kFamOwn1, 0.95f, l.v[kLInk]); });
    paint(keyed(2, shown && cut < s.y1).I(cut), n.fill, shown && cut < s.y1, rgb, Mix(rgb, 0xFFFFFF, 0.75f), [&](const ShipBrush& b, Lists& l) {
        b.Rows(1, cut, s.px, kFamOwn1, 0.92f, l.v[kLInk]), b.Rows(0, cut, s.px, kFamOwn3, 1, l.v[kLInk]);
        b.Rows(1, cut, s.px, kFamOwn1, 0.30f, l.v[kLLight]);
    });
    // the slice just mended: dark blue, its top edge ice
    const int from = shown && n.mendA > 0 ? row(n.mend) : 0;
    const bool mends = shown && n.mendA > 0 && from > cut;
    paint(keyed(3, mends).I(from).I(cut), n.mendA, mends, kMendRgb, kRimWake.ice, [&](const ShipBrush& b, Lists& l) {
        b.Rows(1, cut, from, kFamOwn1, 1, l.v[kLInk]);
        const int edge = std::max(2, s.px / 20);
        b.Rows(1, cut, cut + edge, kFamOwn3, 1, l.v[kLInk]), b.Rows(0, cut, from, kFamOwn3, 1, l.v[kLInk]);
    });
    // the news on its outline; a hull hit: what is left of it hot too (never over what is drained: its level reads under fire)
    const bool news = shown && n.news > kNewsNone && n.news < kNewsKinds;
    uint32_t ink = news ? kNewsForms[n.news].rgb : 0;
    if (news && !ink)
        ink = Mix(c.p.LookOf().fam[kFamShield][0] & 0xFFFFFF, 0xFFFFFF, 0.35f);
    const bool hurt = news && n.news == kNewsHullHit;
    paint(keyed(4, news).I(n.news).I(hurt ? cut : 0), n.newsA, news, ink, kAlarmRed, [&](const ShipBrush& b, Lists& l) {
        if (hurt)
            b.Rows(1, cut, s.px, kFamOwn3, 0.85f, l.v[kLInk]);
        b.Rows(0, 0, s.px, kFamOwn1, 1, l.v[kLInk]), b.Rows(0, 0, s.px, kFamOwn1, 0.8f, l.v[kLLight]);
        if (torn) // (the glitching's red and blue beside it)
            b.Rows(0, 0, s.px, kFamOwn3, 0.6f, l.v[kLLight], 2);
    });
}

void PaintCircle(Ctx& c, const RimAt& at, const ShipNow& n)
{
    const reticleview::Geometry& g = *at.g;
    const bool shown = at.ring && n.ring;
    const float r = g.hubR, half = std::max(0.5f, at.hubPx / 2), hw = half / kStrokeHalfAt;
    // (a level's height round the circle: the half angle from its foot, in steps of half a pixel of its line)
    auto turn = [&](float v) {
        const float a = v <= 0 ? 0.0f : v >= 1 ? kPiA : acosf(1 - 2 * v);
        return roundf(a * r * 2) / (r * 2);
    };
    const float on = shown ? std::min(kPiA, turn(n.arc)) : 0, was = shown && n.arcLost > 0 ? std::min(kPiA, turn(n.arcLost)) : 0;
    const uint32_t own = Mix(c.p.LookOf().fam[kFamShield][0], c.p.LookOf().fam[kFamShield][1], 0.5f), rgb = Drained(own, roundf(n.arcRed * 32) / 32);
    // `t` the arc's middle, `turned` its half angle
    auto paint = [&](int id, float key, float light, bool lit, uint32_t ink, auto&& draw) {
        Lists* l = c.Own(at.Key(c, 0x5420 + id).I(lit).F(lit ? key : 0).I(lit ? ink : 0).h, light);
        int box[4];
        if (!l || !lit || !RimStrokeSheet(c.p.AtlasOf(), box))
            return;
        Look wk = c.p.LookOf();
        wk.fam[kFamOwn1][0] = wk.fam[kFamOwn1][1] = ink, wk.fam[kFamOwn3][0] = wk.fam[kFamOwn3][1] = Mix(ink, 0xFFFFFF, 0.35f);
        Painter q = c.p.With(*l, wk);
        q.Into({g.hubX - 3 * r, g.hubY - 3 * r, g.hubX + 3 * r, c.H});
        draw(q, *l, box);
    };
    auto arc = [&](Painter& q, const int (&box)[4], float t, float half2, float wide, int fam, float a, std::vector<V>& into) {
        ArcSheet(q, box, g.hubX, g.hubY, t, 0, half2, r - hw * wide, r + hw * wide, fam, a, into, 0.1f);
    };
    // what is drained: a dark groove, so that the level reads by its light and not by its colour alone (the rim's glow beside it stays)
    paint(3, on, 1, shown && on < kPiA, 0x0C060C, [&](Painter& q, Lists& l, const int (&box)[4]) {
        arc(q, box, 0, kPiA - on, 1.15f, kFamOwn1, 1.5f, l.v[kLInk]);
    });
    paint(0, was, 1, was > on, kLostShip, [&](Painter& q, Lists& l, const int (&box)[4]) {
        for (const float side : {-1.0f, 1.0f})
            arc(q, box, kPiA + side * (on + was) / 2, (was - on) / 2, 1, kFamOwn1, 1, l.v[kLInk]);
    });
    paint(1, on, n.arcLight, on > 0, rgb, [&](Painter& q, Lists& l, const int (&box)[4]) {
        arc(q, box, kPiA, on, 1, kFamOwn3, 1, l.v[kLInk]); // (the rim's own width; its wide glow is the rim's: h2_archrim.cpp Hub)
        arc(q, box, kPiA, on, 1.8f, kFamOwn1, 0.45f, l.v[kLLight]);
    });
    // its generator gone: the ring in pieces, dead
    paint(2, 1, 1, shown && n.dead, 0x8A3A30, [&](Painter& q, Lists& l, const int (&box)[4]) {
        for (int i = 0; i < 7; ++i)
            arc(q, box, 2 * kPiA * (i + 0.6f * NewsHash(i, 71)) / 7, 0.10f + 0.16f * NewsHash(i, 72), 1, kFamOwn1, 0.9f, l.v[kLInk]);
    });
}

uint64_t RowKey(const Ctx& c, const RimAt& at, const RowNews& r, bool full)
{
    const bool on = (full ? r.full : r.low) > 0;
    return at.Key(c, 0x5430 + 2 * r.id + (full ? 1 : 0)).I(on).I(on && !full ? r.lit : 0).h;
}
void PaintRowCells(Ctx& c, const RimAt& at, Lists& l, const RowNews& r, bool full, const std::vector<CellShape>& cells)
{
    const reticleview::Geometry& g = *at.g;
    int box[4];
    if (cells.size() < 2 || !RimStrokeSheet(c.p.AtlasOf(), box))
        return;
    constexpr int kFWash = kFamOwn1, kFHot = kFamOwn3, kFEdge = kFamOwn4; // (this painter's own)
    Look wk = c.p.LookOf();
    constexpr int kOwn[kArchRows] = {kFamShield, kFamHull, kFamGroup, kFamPower}; // (the rows' own: h2_arch12.cpp, the burner's the group's)
    for (int e = 0; e < 2; ++e)
    {
        const uint32_t own = c.p.LookOf().fam[kOwn[r.id]][e];
        auto toRed = [&](uint32_t red) { return Mix(own, red, kRowWarn[r.id].red); };
        wk.fam[kFWash][e] = full ? kMendRgb : toRed(kAlarmRed), wk.fam[kFHot][e] = full ? kRimWake.ice : toRed(0xFF5A38), wk.fam[kFEdge][e] = full ? kRimWake.ice : toRed(0xFFE6DA);
    }
    Painter q = c.p.With(l, wk);
    q.Into({g.cx - at.all, g.cy - at.all, g.cx + at.all, c.H});
    const size_t half = cells.size() / 2;
    for (size_t side = 0; side < 2; ++side) // (the wash: one soft band a side over the whole row)
    {
        const ArcBox b = CellsBox(cells, side * half, side * half + half, g.cx, g.cy);
        const float mid = (b.r0 + b.r1) / 2, deep = (b.r1 - b.r0) * 0.85f;
        if (b.r1 > b.r0)
            ArcSheet(q, box, g.cx, g.cy, (b.t0 + b.t1) / 2, 0, (b.t1 - b.t0) / 2, mid - deep, mid + deep, kFWash, full ? 1.0f : 0.75f, l.v[kLLight]);
    }
    const float edge = std::max(1.0f, 0.0016f * c.H);
    // (the cells covered, not only lit: blue light over the hull's red is pink)
    for (size_t side = 0; side < 2; ++side)
        for (size_t i = 0; i < (full ? half : std::min(half, static_cast<size_t>(std::max(0, r.lit)))); ++i)
        {
            const CellShape& cs = cells[side * half + i];
            for (const std::vector<P>& pp : cs.parts)
                q.Fill(pp, kFHot, 0, 0.85f, l.v[kLInk]);
            if (r.id == kRowShield || r.id == kRowHull) // (its glow brighter with it)
                q.EventGlow(cs.parts, kFHot, 1, l.v[kLLight]);
            if (cs.outline.size() >= 3)
            {
                std::vector<P> ring = cs.outline;
                ring.push_back(ring.front());
                q.SoftLine(ring, 0, edge, kFEdge, 0, 1, l.v[kLInk]);
            }
        }
    q.CutHole(l);
}

void PaintSparks(Ctx& c, const RimAt& at, const RimNow& n, float end)
{
    const reticleview::Geometry& g = *at.g;
    static constexpr float kSites[kStumps] = {-0.62f, 0.34f, 0.80f}; // (shares of the half row: none under the ship circle)
    const float px = c.H / 1080, r = g.R + at.off;
    for (int back = 0; back < 2; ++back)
    {
        const Stump s = StumpAt(SparkTime(n.at), n.genAge, back);
        const bool on = s.age >= 0;
        Lists* l = c.Own(at.Key(c, 0x5440 + back).I(on).F(on ? s.age : 0).I(on ? s.seed : 0).h, n.fx);
        int box[4];
        if (!l || !on || !RimEmberSheet(c.p.AtlasOf(), box))
            continue;
        Look wk = c.p.LookOf();
        wk.fam[kFamOwn1][0] = wk.fam[kFamOwn1][1] = 0xFFF0C8, wk.fam[kFamOwn3][0] = wk.fam[kFamOwn3][1] = kAmberRgb, wk.fam[kFamOwn4][0] = wk.fam[kFamOwn4][1] = kAlarmRed;
        Painter q = c.p.With(*l, wk);
        q.Into({g.cx - at.all, 0, g.cx + at.all, c.H});
        const float t = kSites[s.site % kStumps] * end;
        const P from = {g.cx + r * sinf(t), g.cy - r * cosf(t)};
        auto dot = [&](P o, float along, float across, float way, int fam, float a) {
            const float cs = cosf(way), sn = sinf(way);
            auto p = [&](float x, float y) { return P{o.x + x * cs - y * sn, o.y + x * sn + y * cs}; };
            const P q4[4] = {p(-along, -across), p(along, -across), p(along, across), p(-along, across)};
            SheetQuad(q, box, -1, 1, q4, fam, a, l->v[kLLight]);
        };
        if (s.age < 0.14f) // (the short itself)
            dot(from, 34 * px * (1 - s.age / 0.18f), 34 * px * (1 - s.age / 0.18f), 0, kFamOwn1, 2.5f);
        for (int j = 0; j < kSparks; ++j)
        {
            const int id = s.seed * 40 + j;
            const float life = 0.35f + 0.55f * NewsHash(id, 70), u = s.age / life;
            if (u >= 1)
                continue;
            const float way = -2.8f + 2.45f * NewsHash(id, 73), v = px * (160 + 400 * NewsHash(id, 76)), fall = 330 * px;
            const float vx = cosf(way) * v, vy = sinf(way) * v + fall * s.age;
            const P o = {from.x + vx * s.age, from.y + sinf(way) * v * s.age + 0.5f * fall * s.age * s.age};
            dot(o, 9 * px * (1 - 0.4f * u), 4 * px * (1 - 0.5f * u), atan2f(vy, vx), u < 0.3f ? kFamOwn1 : u < 0.65f ? kFamOwn3 : kFamOwn4, 3 * (1 - u * u));
        }
    }
}
} // namespace h2
