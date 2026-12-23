// HUD 2's navigation line as a kind (h2_navline.h): what of it the camera sees, as rungs across the ribbon no nearer together
// than the picture needs (Shape), its layers laid over them (Lay) when that changed, and its light along it each frame (Shine).
#include "h2_navline.h"

#include "h2_kinds.h"
#include "h2_thin.h"
#include "h2_travel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace h2
{
namespace
{
constexpr float kPi = 3.14159265f;
constexpr float kNear = 4, kNearFull = 14;  // (m ahead of the camera: nothing nearer, all its light from here; its beginning, above and
                                            // behind the ship, stood 30 m before HDE's chase camera, 42 m behind the ship and 13 up:
                                            // `hud2 core nav`, 12 Dec, SaveC702; in the cockpit it lies behind the eye)
constexpr float kOff = 0.25f;              // (px at 1080: a rung may be left out while the picture is this close to the same)
constexpr float kStep = 72;                 // (px: two rungs no farther apart; closer where its light falls: StepAt)
constexpr float kRatio = 1.6f;              // ... nor one so much deeper than the other: its light's place runs straight between them
constexpr float kNearS = 0.3f;              // (s) the light near a waypoint comes and goes over
constexpr float kStartW = 0.12f;            // its width where it begins (a share of the full: NavLook::startM)
constexpr uint32_t kIce = 0xBEE8FF;        // (the approved clip's (190, 232, 255): its light near the waypoint)

// ---- the place of a metre along it on the sheet: near the eye many texels a metre, far few, as the picture has px for them.
// The near kNearM (where the chevrons and the scan rows are seen) on kNearPart of it, the rest out to kMostM on its last
// texels, so a bend seen km off still shimmers (NavLook::shimmer; it held the 700th metre's light until 12 Dec: navline
// world3\farbend.txt, the bend 7.8 km off as still at 0.5 as off). The sheet is the light map's whole width: the near 700 m
// have 1/8 fewer texels than before, so the scan rows average out a little sooner (from ~400 m)
constexpr int kCols = LightMap::kW;
constexpr float kSoftM = 25, kNearM = 700, kMostM = 30000, kNearPart = 0.875f; // (m: past kMostM the sheet's end holds)
// the geometry's own: rungs added for depth (kRatio) only this far along - the sheet's fine part; past it a texel is
// hundreds of m, so its place may run straight between rungs far apart (the line's points as before the far sheet:
// world3\ptsPark / ptsPlanet)
constexpr float kDeepM = kNearM;
float PlaceOf(float s)
{
    s = std::max(0.0f, s);
    return s <= kNearM ? kNearPart * logf(1 + s / kSoftM) / logf(1 + kNearM / kSoftM) : kNearPart + (1 - kNearPart) * logf(s / kNearM) / logf(kMostM / kNearM);
}
float MetreOf(float place)
{
    return place <= kNearPart ? kSoftM * (expf(place / kNearPart * logf(1 + kNearM / kSoftM)) - 1) : kNearM * expf((place - kNearPart) / (1 - kNearPart) * logf(kMostM / kNearM));
}

struct V3n
{
    float x = 0, y = 0, z = 0;
};
V3n operator+(V3n a, V3n b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3n operator-(V3n a, V3n b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3n operator*(V3n a, float s) { return {a.x * s, a.y * s, a.z * s}; }
V3n Cross(V3n a, V3n b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float Len(V3n a) { return sqrtf(a.x * a.x + a.y * a.y + a.z * a.z); }
V3n Unit(V3n a)
{
    const float l = Len(a);
    return l > 1e-6f ? a * (1 / l) : V3n{0, 1, 0};
}
float Ease(float x)
{
    x = x > 0 ? (x < 1 ? x : 1.0f) : 0.0f;
    return x * x * (3 - 2 * x);
}
float Dist(P a, P b)
{
    const float x = a.x - b.x, y = a.y - b.y;
    return sqrtf(x * x + y * y);
}

// a place on the line
struct At
{
    V3n c, r, n;    // the camera's frame: there, the ribbon's right and its up
    float s = 0;    // m along it
    float bend = 0; // how hard it bends there (NavPoint::bend)
};
At Between(const At& a, const At& b, float f)
{
    return {a.c + (b.c - a.c) * f, a.r + (b.r - a.r) * f, a.n + (b.n - a.n) * f, a.s + (b.s - a.s) * f, a.bend + (b.bend - a.bend) * f};
}

// the camera, px
struct Eye
{
    float fx = 0, fy = 0, cx = 0, cy = 0;
    P Of(V3n q) const { return {cx + fx * q.x / q.z, cy - fy * q.y / q.z}; }
};
bool ReadEye(const NavView& v, float W, float H, Eye& e)
{
    for (const Fact<float>* f : {&v.fx, &v.fy, &v.cx, &v.cy})
        if (!f->Has() || !std::isfinite(f->v))
            return false;
    e = {v.fx.v * W, v.fy.v * H, v.cx.v * W, v.cy.v * H};
    return e.fx > 0 && e.fy > 0;
}
// where the ship's anchor stands along it, m from its first point: the way flown before it (none: 0)
float PastOf(const NavLine& l) { return l.past.Has() && std::isfinite(l.past.v) && l.past.v > 0 ? l.past.v : 0.0f; }
// the share of its light it is drawn at (NavLine::light), eased at both ends; with the motion off nothing fades: whole until it is gone
float LightOf(const NavLine& l, const LifeNow* life) { return l.light.Has() && std::isfinite(l.light.v) && !(life && life->still) ? Ease(l.light.v) : 1.0f; }
constexpr float kPastEase = 150; // (m) behind the ship's anchor the way flown dims to its own light (NavLook::past) over this
// the line's places, m along it from the ship's anchor (the way flown before it: less than 0); a fact of it unread: none (no
// part of a way is drawn)
void ReadLine(const NavLine& l, std::vector<At>& out)
{
    out.clear(), out.reserve(l.points.size());
    for (const NavPoint& p : l.points)
    {
        for (const Fact<float>* f : {&p.x, &p.y, &p.z, &p.rx, &p.ry, &p.rz})
            if (!f->Has() || !std::isfinite(f->v))
                return out.clear();
        At a;
        a.c = {p.x.v, p.y.v, p.z.v}, a.r = {p.rx.v, p.ry.v, p.rz.v};
        a.bend = p.bend.Has() && std::isfinite(p.bend.v) ? std::max(0.0f, std::min(1.0f, p.bend.v)) : 0.0f;
        a.s = out.empty() ? 0.0f : out.back().s + Len(a.c - out.back().c);
        out.push_back(a);
    }
    for (size_t i = 0; i < out.size() && out.size() > 1; ++i)
        out[i].n = Unit(Cross(out[std::min(i + 1, out.size() - 1)].c - out[i ? i - 1 : 0].c, out[i].r));
    const float past = PastOf(l);
    for (At& a : out)
        a.s -= past;
}
// its part ahead of the camera; false: none of it
bool Ahead(At& a, At& b)
{
    if (a.c.z < kNear && b.c.z < kNear)
        return false;
    if (a.c.z < kNear)
        a = Between(a, b, (kNear - a.c.z) / (b.c.z - a.c.z));
    else if (b.c.z < kNear)
        b = Between(a, b, (kNear - a.c.z) / (b.c.z - a.c.z));
    a.c.z = std::max(a.c.z, kNear), b.c.z = std::max(b.c.z, kNear);
    return true;
}
// the ribbon's scale: its cross-section grows where it would be narrower than minW
float Scale(const NavLook& k, const Eye& e, float b, float z) { return std::max(1.0f, k.minW * b * z / (e.fy * 2 * k.half)); }

// ---- the picture's line
struct Rail // one stretch of it, rung by rung
{
    std::vector<At> at;
};
struct Shape
{
    const NavLook& k;
    const Eye& e;
    float b, W, H;
    bool hasMark = false; // the waypoint's diamond is on the screen: there, kept clear so far
    P mark;
    float markR = 0;
    float railS = -1, end = 0; // where the lane starts (-1: none), where the free flight ends (m)
    float past = 0;            // the way flown's length before the ship's anchor (m; s from -past)
    float light = 1;           // LightOf

    P Point(const At& a, float across, float up) const
    {
        const float sc = Scale(k, e, b, a.c.z) * (k.startM > 0 ? kStartW + (1 - kStartW) * Ease((a.s + past) / k.startM) : 1.0f); // (it begins narrow)
        V3n q = a.c + a.r * (across * k.half * sc) + a.n * (up * k.lift * sc);
        q.z = std::max(q.z, kNear / 2);
        return e.Of(q);
    }
    // its light there, 0..1
    float LightAt(const At& a) const
    {
        const P p = e.Of(a.c);
        float l = light * k.light * Ease((a.c.z - kNear) / (kNearFull - kNear));
        l *= k.middle + (1 - k.middle) * Ease((Dist(p, {e.cx, e.cy}) - k.middlePx * b) / std::max(1.0f, k.middleOver * b));
        if (hasMark)
            l *= Ease((Dist(p, mark) - markR) / (3 * b));
        if (a.s < 0) // (the way flown: dimmer behind the ship, gone past pastM; one that is shorter fades to where it was
                     // made, else a ship that turns round sees it cut off there)
            l *= (k.past + (1 - k.past) * Ease(1 + a.s / kPastEase)) * Ease(1 + a.s / std::max(1.0f, std::min(k.pastM, past)));
        if (railS >= 0 && a.s > railS)
            return l * k.rail;
        return l * (1 - 0.35f * Ease(1 - (end - a.s) / std::max(1.0f, end)));
    }
    float StepAt(P p) const
    {
        if (hasMark && Dist(p, mark) < markR + 24 * b)
            return 9 * b;
        return Dist(p, {e.cx, e.cy}) < (k.middlePx + k.middleOver + 30) * b ? 22 * b : kStep * b;
    }
    // the sides of the picture a place is past (its light's reach over them)
    int Past(const At& a) const
    {
        const P p = e.Of(a.c);
        const float m = k.haloW * k.half * Scale(k, e, b, a.c.z) * e.fy / a.c.z + (k.haloPx + 4) * b;
        return (p.x < -m ? 1 : 0) | (p.x > W + m ? 2 : 0) | (p.y < -m ? 4 : 0) | (p.y > H + m ? 8 : 0);
    }
    // a .. b with the places between that the picture needs, after `a` (in `out` already)
    void Fill(const At& a, const At& c, std::vector<At>& out, int depth = 0) const
    {
        const P p = e.Of(a.c), q = e.Of(c.c);
        const float ratio = std::max(a.c.z, c.c.z) / std::min(a.c.z, c.c.z), run = Dist(p, q);
        if (depth < 14 && !(Past(a) & Past(c)))
        {
            const bool deep = ratio > kRatio && a.s < kDeepM;
            if (deep || run > std::min(StepAt(p), StepAt(q)) || (run > 2 * StepAt({(p.x + q.x) / 2, (p.y + q.y) / 2})))
            {
                const float z = deep ? sqrtf(a.c.z * c.c.z) : 2 * a.c.z * c.c.z / (a.c.z + c.c.z); // (even in depth, or on the screen)
                const float dz = c.c.z - a.c.z, f = fabsf(dz) > 1e-3f ? std::max(0.02f, std::min(0.98f, (z - a.c.z) / dz)) : 0.5f;
                const At m = Between(a, c, f);
                Fill(a, m, out, depth + 1), Fill(m, c, out, depth + 1);
                return;
            }
        }
        out.push_back(c);
    }
    // places the picture does not miss left out: both edges as good as straight past them (h2_thin.h)
    void Thin(std::vector<At>& v) const
    {
        if (v.size() < 3)
            return;
        std::vector<ThinPlace> places;
        places.reserve(v.size());
        for (const At& a : v)
        {
            const P mid = e.Of(a.c);
            places.push_back({mid, {Point(a, -1, 0), Point(a, 1, 0)}, StepAt(mid), a.c.z, a.s < kDeepM});
        }
        std::vector<At> out;
        for (const size_t i : Thinned(places, kOff * b, kRatio))
            out.push_back(v[i]);
        v = std::move(out);
    }
    // the stretches of the line in the picture, none behind something
    std::vector<Rail> Of(const std::vector<At>& line, const NavLine& l) const
    {
        std::vector<Rail> out;
        std::vector<std::pair<float, float>> hid;
        for (const NavHide& h : l.hides)
            if (h.from.Has() && h.to.Has() && h.to.v > h.from.v)
                hid.push_back({h.from.v - past, h.to.v - past});
        std::vector<float> cuts;
        for (const auto& h : hid)
            cuts.push_back(h.first), cuts.push_back(h.second);
        cuts.push_back(k.chevFar);
        if (past > 0) // (a rung at the ship's anchor: the chevrons begin there)
            cuts.push_back(0);
        if (railS > 0)
            cuts.push_back(railS);
        std::sort(cuts.begin(), cuts.end()), std::sort(hid.begin(), hid.end());
        size_t cut = 0, hide = 0; // (both walked along with the line)
        std::vector<At> run;
        auto close = [&] {
            if (run.size() > 1)
                Thin(run), out.push_back({std::move(run)});
            run.clear();
        };
        for (size_t i = 0; i + 1 < line.size(); ++i)
        {
            At a = line[i], d = line[i + 1];
            if (!(d.s > a.s))
                continue;
            if (!Ahead(a, d) || (Past(a) & Past(d)))
            {
                close();
                continue;
            }
            if (a.s > line[i].s) // (it comes ahead of the camera here)
                close();
            At from = a;
            for (bool last = false; !last;)
            {
                while (cut < cuts.size() && cuts[cut] <= from.s + 1e-3f)
                    ++cut;
                last = cut == cuts.size() || cuts[cut] >= d.s - 1e-3f;
                const At to = last ? d : Between(a, d, (cuts[cut] - a.s) / (d.s - a.s));
                const float mid = (from.s + to.s) / 2;
                while (hide < hid.size() && hid[hide].second <= mid)
                    ++hide;
                if (hide < hid.size() && mid > hid[hide].first)
                    close();
                else
                {
                    if (run.empty())
                        run.push_back(from);
                    std::vector<At> more;
                    Fill(from, to, more);
                    run.insert(run.end(), more.begin(), more.end());
                }
                from = to;
            }
            if (d.s < line[i + 1].s) // (it passes the camera)
                close();
        }
        close();
        return out;
    }
};

// ---- the profiles across its bands (o -1 .. 1)
float FSoft(float o, const float* k) { return 1 - Ease((fabsf(o) - k[0]) / (1 - k[0])); } // full to k[0], soft to its side
float FBase(float o, const float* k) // the glass between the edges, the halo past them: k the halo's light, the glass's
{
    return k[0] * (1 - Ease((fabsf(o) - 0.4f) / 0.6f)) + k[1] * (1 - Ease((fabsf(o) - 0.36f) / 0.12f));
}
constexpr float kEdgeWide = 7; // (an edge's band: its line this many times wide, the glow in the rest)
float FEdge(float o, const float* k) // k its line's light, its glow's
{
    const float x = fabsf(o), h = 1 / kEdgeWide;
    return std::min(1.0f, k[0] * (1 - Ease((x - 0.6f * h) / (0.8f * h))) + k[1] * (1 - x) * (1 - x));
}

struct Carry
{
    uint64_t look = 0, key = 0; // what its shape is made from
    std::vector<At> line;       // this frame's, as its measure read it
    float b = 1;
    uint32_t rgb = 0xFFFFFF;
    double lastT = -1;
    double flow = 0; // the chevrons' way so far, in their own steps
    float endS = 0;  // where the line's waypoint end stands (m from its beginning: what repeats along it is counted from there)
    std::vector<std::pair<float, float>> bends; // (NavLook::shimmer) where it bends, how hard: m along it, 0..1 (none: straight)
    float nearAt = 0, near = 0; // how near the waypoint it is (NavLook::nearM), 0..1, and in steps as drawn
    size_t rungs = 0, stretches = 0, verts = 0;
    std::string said;
};
Carry& State(ElementOut& e)
{
    if (!e.kindState)
        e.kindState = std::make_shared<Carry>();
    return *static_cast<Carry*>(e.kindState.get());
}
NavAt NavLineOf(const Model& m, const NavLook& k, float b, float W, float H, std::vector<At>& line); // (`line`: what it read)
float PaceOf(const Model& m) { return m.travel.view.pace.Has() ? std::max(0.0f, std::min(1.5f, m.travel.view.pace.v)) : 0.0f; }

// ---- a band along a way on the screen, laid rung by rung; where the way folds (a bend far off, or seen along its plane) the
// rungs of the fold that stand nearer together than the band is wide become one corner, its outer side a round join
struct Node
{
    Painter::Rung at;  // its rung as it stands in the world
    P mid, half;       // its middle, from there to its end (the ribbon's own part)
    float more = 0;    // px past that on both sides
};
void Folded(Painter& q, const std::vector<Node>& way, const char* name, Atlas::ProfileFn f, std::initializer_list<float> k, std::vector<V>& into)
{
    constexpr float kFold = 25 * kPi / 180, kJoin = 0.4f; // (a corner from here; the most of the band's width a corner takes in)
    auto turn = [](P a, P b) { return atan2f(a.x * b.y - a.y * b.x, a.x * b.x + a.y * b.y); };
    auto to = [](const Node& a, const Node& b) { return P{b.mid.x - a.mid.x, b.mid.y - a.mid.y}; };
    std::vector<const Node*> way2;
    for (size_t i = 0; i < way.size(); ++i)
    {
        if (i > 1 && i + 1 < way.size() && way2.size() > 1)
        {
            const P in = to(*way2[way2.size() - 2], *way2.back()), on = to(*way2.back(), way[i]), out = to(way[i], way[i + 1]);
            const float bent = std::max(fabsf(turn(in, on)), fabsf(turn(on, out))), wide = hypotf(way[i].half.x, way[i].half.y) + way[i].more;
            if (Dist(way[i].mid, way2.back()->mid) < wide * std::min(kJoin, bent)) // (their inner ends would cross)
                continue;
        }
        way2.push_back(&way[i]);
    }
    std::vector<Painter::Rung> band;
    auto flush = [&] { q.Band(band, name, f, k, into), band.clear(); };
    for (size_t i = 0; i < way2.size(); ++i)
    {
        const Node& n = *way2[i];
        const bool inner = i && i + 1 < way2.size();
        const P in = inner ? to(*way2[i - 1], n) : P{1, 0}, out = inner ? to(n, *way2[i + 1]) : P{1, 0};
        const float th = inner ? turn(in, out) : 0.0f;
        if (fabsf(th) < kFold)
        {
            band.push_back(n.at);
            continue;
        }
        // square to the way in and the way out, so wide
        auto square = [&](P d, float& wide) {
            const float l = std::max(1e-3f, hypotf(d.x, d.y));
            const P s{-d.y / l, d.x / l};
            wide = fabsf(n.half.x * s.x + n.half.y * s.y) + n.more;
            return s;
        };
        float w0, w1;
        const P s0 = square(in, w0), s1 = square(out, w1);
        auto rung = [&](P s, float w) {
            Painter::Rung r = n.at;
            r.a = {n.mid.x - s.x * w, n.mid.y - s.y * w}, r.b = {n.mid.x + s.x * w, n.mid.y + s.y * w};
            return r;
        };
        band.push_back(rung(s0, w0));
        flush();
        const float side = th > 0 ? -1.0f : 1.0f; // (the outer side of the corner)
        const int steps = static_cast<int>(fabsf(th) / kFold) + 1;
        for (int z = 0; z <= steps; ++z)
        {
            const float g = static_cast<float>(z) / steps, c = cosf(th * g), s = sinf(th * g), w = side * (w0 + (w1 - w0) * g);
            Painter::Rung r = n.at;
            r.a = {n.mid.x + (s0.x * c - s0.y * s) * w, n.mid.y + (s0.x * s + s0.y * c) * w}, r.b = n.mid;
            r.oa = side, r.ob = 0;
            band.push_back(r);
        }
        flush();
        band.push_back(rung(s1, w1));
    }
    flush();
}

// the line's layers into the painter's lists: first what takes its plain light, then the scan rows, then the chevrons (each a
// run of the sheet's kind)
void Lay(Painter& q, const Shape& sh, const std::vector<Rail>& rails, uint32_t rgb, Lists& l)
{
    const NavLook& k = sh.k;
    const float b = sh.b;
    std::vector<Node> way;
    struct Spot
    {
        float a = 0, place = 0, px = 0, sc = 1; // its light, its place on the sheet, a metre there (px), the ribbon's scale
        P n;                                    // across the line on the screen
        float face = 1;                         // how much of the ribbon's face shows (0: it is seen along its plane, as one line)
    };
    std::vector<std::vector<Spot>> spots;
    for (const Rail& r : rails)
    {
        std::vector<Spot> v(r.at.size());
        for (size_t i = 0; i < v.size(); ++i)
        {
            const P p = sh.e.Of(r.at[i ? i - 1 : 0].c), n = sh.e.Of(r.at[i + 1 < v.size() ? i + 1 : i].c);
            const float d = Dist(p, n);
            v[i].n = d > 1e-3f ? P{-(n.y - p.y) / d, (n.x - p.x) / d} : i ? v[i - 1].n : P{1, 0};
            v[i].a = sh.LightAt(r.at[i]), v[i].place = PlaceOf(r.at[i].s);
            v[i].sc = Scale(k, sh.e, b, r.at[i].c.z), v[i].px = sh.e.fy / r.at[i].c.z;
            const P e0 = sh.Point(r.at[i], -1, 0), e1 = sh.Point(r.at[i], 1, 0);
            v[i].face = Ease((fabsf((e1.x - e0.x) * v[i].n.x + (e1.y - e0.y) * v[i].n.y) / std::max(1e-3f, 2 * k.half * v[i].sc * v[i].px) - 0.3f) / 0.35f);
        }
        spots.push_back(std::move(v));
    }
    // a band `x` half widths to each side at `up` layers, `more` px past both. `rows`: its light has rows across the ribbon, so its
    // rungs lie as they stand in the world, as far as its face shows; else they are square to the way on the screen (laid as they
    // stand, those of a ribbon seen along its plane would lie over one another)
    auto wide = [&](size_t r, float x, float up, float more, uint32_t col, float light, bool rows) {
        way.clear();
        for (size_t i = 0; i < spots[r].size(); ++i)
        {
            const Spot& s = spots[r][i];
            const P a = sh.Point(rails[r].at[i], -x, up), c = sh.Point(rails[r].at[i], x, up), m{(a.x + c.x) / 2, (a.y + c.y) / 2};
            P h{(c.x - a.x) / 2, (c.y - a.y) / 2};
            const float w = h.x * s.n.x + h.y * s.n.y, turned = w < 0 ? -1.0f : 1.0f; // (even across: where it turns over, its sides do not cross)
            const float slant = hypotf(h.x - s.n.x * w, h.y - s.n.y * w); // (along the way: no more than it is wide)
            const float skew = rows && slant > 0 ? s.face * turned * std::min(1.0f, fabsf(w) / slant) : 0.0f;
            h = {s.n.x * fabsf(w) + (h.x - s.n.x * w) * skew, s.n.y * fabsf(w) + (h.y - s.n.y * w) * skew};
            const P to{h.x + s.n.x * more, h.y + s.n.y * more};
            const uint32_t argb = Argb(col, s.a * light * (rows ? s.face : 1.0f));
            way.push_back({{{m.x - to.x, m.y - to.y}, {m.x + to.x, m.y + to.y}, argb, argb, s.place, s.place}, m, h, more});
        }
    };
    // a band along an edge, `half` px of it each side (f of the spot), mitred where the edge turns
    auto along = [&](size_t r, float x, auto half, uint32_t col, float light) {
        way.clear();
        const std::vector<At>& at = rails[r].at;
        std::vector<P> p(at.size());
        for (size_t i = 0; i < at.size(); ++i)
            p[i] = sh.Point(at[i], x, 0);
        for (size_t i = 0; i < at.size(); ++i)
        {
            auto normal = [&](size_t a, size_t c) {
                const float d = Dist(p[a], p[c]);
                return d > 1e-3f ? P{-(p[c].y - p[a].y) / d, (p[c].x - p[a].x) / d} : spots[r][a].n;
            };
            const P n0 = normal(i ? i - 1 : 0, i ? i : 1), n1 = normal(i + 1 < at.size() ? i : i - 1, i + 1 < at.size() ? i + 1 : i);
            const float d = std::max(0.5f, 1 + n0.x * n1.x + n0.y * n1.y), h = half(spots[r][i]);
            const P n{(n0.x + n1.x) / d * h, (n0.y + n1.y) / d * h};
            const uint32_t argb = Argb(col, spots[r][i].a * light);
            way.push_back({{{p[i].x - n.x, p[i].y - n.y}, {p[i].x + n.x, p[i].y + n.y}, argb, argb, spots[r][i].place, spots[r][i].place}, p[i], {}, h});
        }
    };
    std::vector<V>& light = l.v[kLLight];
    size_t from = light.size();
    const uint32_t line = Mix(rgb, 0xFFFFFF, k.edgeWhite), core = Mix(rgb, 0xFFFFFF, 0.9f);
    auto held = [&](const Spot& s, float w, float lo, float hi) { return std::max(lo * b, std::min(hi * b, w * s.sc * s.px)); };
    for (size_t r = 0; r < rails.size(); ++r)
    {
        wide(r, 1, 0, 3 * b, 0, k.bed, false);
        Folded(q, way, "nav.bed", FSoft, {0.6f}, l.v[kLDim]);
        wide(r, k.haloW, 0, k.haloPx * b, rgb, 1, false);
        Folded(q, way, "nav.base", FBase, {k.halo * q.GlowK(), q.QuietGlow(k.glass)}, light);
        for (const float x : {-1.0f, 1.0f})
        {
            along(r, x, [&](const Spot& s) { return kEdgeWide / 2 * held(s, k.edgeW, k.edgeMin, k.edgeMax); }, line, 1);
            Folded(q, way, "nav.edge", FEdge, {k.edge, k.edgeGlow * q.GlowK()}, light);
            along(r, x, [&](const Spot& s) { return held(s, k.coreW, k.coreMin, k.coreMax); }, core, k.core);
            Folded(q, way, "nav.core", FSoft, {0.2f}, light);
        }
    }
    l.Wear(kLLight, from, kLightNav, kLightOwn);
    from = light.size();
    for (size_t r = 0; r < rails.size() && k.under > 0; ++r)
    {
        wide(r, k.underW, -1, 2 * b, rgb, k.under, true);
        Folded(q, way, "nav.under", FSoft, {0.75f}, light);
    }
    l.Wear(kLLight, from, kLightNav, kLightGlass);
    from = light.size();
    // the chevrons: two halves, each end's light read their point's length farther on than the middle's, so what runs along the
    // sheet is a V in the world
    const float len = k.chevLen, far = sh.railS >= 0 ? std::min(k.chevFar, sh.railS) : std::min(k.chevFar, sh.end);
    const uint32_t chev = Mix(rgb, 0xFFFFFF, k.chevWhite);
    for (size_t r = 0; r < rails.size() && k.chev > 0; ++r)
        for (const float x : {-1.0f, 1.0f})
        {
            std::vector<Painter::Rung> band;
            for (size_t i = 0; i < spots[r].size() && rails[r].at[i].s <= far + 1e-2f; ++i)
            {
                const At& a = rails[r].at[i];
                if (a.s < -1e-2f) // (none on the way flown)
                    continue;
                const Spot& s = spots[r][i];
                const float w = 2 * k.half * s.sc * s.px / b; // (its width, px at 1080)
                const uint32_t argb = Argb(chev, s.a * k.chev * s.face * Ease((w - 5) / 12) * Ease((far - a.s) / 120));
                band.push_back({sh.Point(a, x * k.chevW, 1), sh.Point(a, 0, 1), argb, argb, PlaceOf(a.s + len), s.place});
            }
            q.Band(band, "nav.chev", nullptr, {}, light);
        }
    l.Wear(kLLight, from, kLightNav, kLightLine);
}

// how much of [a, b] lies in the lit part (the first `on` of every `period`, from `shift` on)
float Lit(float a, float b, float period, float on, float shift)
{
    auto upTo = [&](float x) {
        const float n = floorf((x - shift) / period), r = x - shift - n * period;
        return n * on + std::min(r, on);
    };
    return (upTo(b) - upTo(a)) / std::max(1e-6f, b - a);
}

// its light along it now, as texels. What repeats along it is counted from the waypoint's end (`st.endS` m from its beginning):
// it stands in the world, however its beginning moves with the ship
void Shine(LightMap& map, const NavLook& k, const Carry& st, const Model& m, const LifeNow* life)
{
    const bool motion = life && life->moves; // (the light's moment, h2_life.h: as every element)
    const double t = m.given.t;
    const float breath = motion ? 1 + k.breath * static_cast<float>(sin(2 * kPi * fmod(t / k.breathS, 1.0))) : 1.0f;
    const float all = breath * (1 + k.nearLight * st.near);
    const float gap = k.chevGap, thick = std::min(gap, k.chevThick);
    const float shift = static_cast<float>(fmod(static_cast<double>(st.endS) + st.flow * gap, static_cast<double>(gap)));
    const float rows = static_cast<float>(fmod(static_cast<double>(st.endS), static_cast<double>(k.scan)));
    // the shimmer (NavLook::shimmer; on, his pick: OW 1821): its edges flicker where the line itself bends, by how hard (the ship's
    // turn takes no part), near or km off (PlaceOf); its waves counted from the waypoint's end, so they stand in the world; its
    // strength and tempo the HUD's life's (c.e.life: its light, stronger in a fight, and its clock; still: none)
    const bool shim = motion && k.shimmer > 0 && !st.bends.empty();
    const double lt = shim ? life->life : 0.0;
    const float shimK = shim ? k.shimmer * life->force.light : 0.0f;
    const float w0 = shim ? static_cast<float>(fmod(4 * kPi * lt, 2 * kPi)) : 0.0f, w1 = shim ? static_cast<float>(fmod(4 * lt, 2 * kPi)) : 0.0f;
    Hash h;
    h.F(all).F(gap).F(thick).F(shift).F(rows).I(static_cast<int64_t>(st.look)).F(shimK).F(w0).F(w1);
    for (const auto& b : st.bends)
        h.F(b.first).F(b.second);
    const uint64_t key = h.h;
    size_t at = 0; // (the bend at s: st.bends in order along it)
    auto bend = [&](float s) {
        while (at + 1 < st.bends.size() && st.bends[at + 1].first < s)
            ++at;
        if (at + 1 >= st.bends.size())
            return st.bends.empty() ? 0.0f : st.bends.back().second;
        const auto &a = st.bends[at], &b = st.bends[at + 1];
        return b.first > a.first ? a.second + (b.second - a.second) * std::max(0.0f, std::min(1.0f, (s - a.first) / (b.first - a.first))) : a.second;
    };
    map.WriteRows(kLightNav, [&](int, float* (&p)[kLightKinds][3]) {
        float from = 0;
        at = 0;
        for (int x = 0; x < kCols; ++x)
        {
            const float to = MetreOf((x + 0.5f) / (kCols - 1));
            float own = all;
            if (shim)
            {
                const float s = MetreOf(static_cast<float>(x) / (kCols - 1)), r = st.endS - s;
                own *= 1 + shimK * bend(s) * sinf(r / 3.1f + w0) * sinf(r / 7.7f - w1);
            }
            const float scan = all * (1 - 2 * k.scanK + 2 * k.scanK * Lit(from, to, k.scan, k.scan / 2, rows));
            const float chev = all * Lit(from, to, gap, thick, shift);
            const float v[kLightKinds] = {own, scan, chev};
            for (int i = 0; i < kLightKinds; ++i)
                p[i][0][x] = p[i][1][x] = p[i][2][x] = std::max(0.0f, std::min(LightMap::kOneCoat, v[i]));
            from = to;
        }
    }, key);
}
} // namespace

NavAt NavLineAt(const Model& m, const NavLook& k, float b, float W, float H)
{
    std::vector<At> line;
    return NavLineOf(m, k, b, W, H, line);
}
namespace
{
NavAt NavLineOf(const Model& m, const NavLook& k, float b, float W, float H, std::vector<At>& line)
{
    NavAt out;
    Eye e;
    line.clear();
    if (!k.on || !ReadEye(m.travel.view, W, H, e))
        return out;
    ReadLine(m.travel.line, line);
    float seen = 0;
    for (size_t i = 0; i + 1 < line.size(); ++i)
    {
        At a = line[i], d = line[i + 1];
        if (!Ahead(a, d))
            continue;
        const P p = e.Of(a.c), q = e.Of(d.c);
        // (its part inside the picture: f0 .. f1 of the way on the screen)
        float f0 = 0, f1 = 1;
        const float at[2] = {p.x, p.y}, way[2] = {q.x - p.x, q.y - p.y}, most[2] = {W, H};
        for (int z = 0; z < 2; ++z)
        {
            if (fabsf(way[z]) < 1e-4f)
            {
                if (at[z] < 0 || at[z] > most[z])
                    f1 = -1;
                continue;
            }
            const float lo = -at[z] / way[z], hi = (most[z] - at[z]) / way[z];
            f0 = std::max(f0, std::min(lo, hi)), f1 = std::min(f1, std::max(lo, hi));
        }
        if (!(f1 > f0))
            continue;
        if (seen <= 0 && p.y + way[1] * f0 <= 0.05f * H)
        {
            const float z = 1 / ((1 - f0) / a.c.z + f0 / d.c.z);
            out.top = true, out.x = p.x + way[0] * f0, out.half = k.half * Scale(k, e, b, z) * e.fy / z;
        }
        seen += (f1 - f0) * Dist(p, q);
    }
    out.drawn = seen >= 40 * b; // (a stub in a corner points nowhere: the waypoint's arrow stands then)
    return out;
}
} // namespace

Size MeasureNavLine(const Model& m, const Row&, ElementOut& e, const FrameIn& in, Painter& p, float, float b, float W, float H, int)
{
    Size sz;
    if (!in.travel)
    {
        sz.none = "no travel look handed in (the line is the travel look's: the shipped looks\\travel.tsv; bench --travel)", sz.need = "travel";
        return sz;
    }
    const NavLook& k = in.travel->nav;
    Carry& st = State(e);
    const bool first = st.lastT < 0;
    const double t = m.given.t, dt = first ? 0 : std::max(0.0, std::min(0.1, t - st.lastT));
    const bool moves = e.life && e.life->moves; // (the light's moment, h2_life.h: as every element)
    st.lastT = t;
    if (moves)
        st.flow = fmod(st.flow + dt * (k.flow + k.flowPace * PaceOf(m)), 1.0);
    if (!NavLineOf(m, k, b, W, H, st.line).drawn)
    {
        sz.none = k.on ? "no navigation line in the picture" : "the navigation line is off (the look)";
        return sz;
    }
    const Travel& tr = m.travel;
    st.b = b, st.look = TravelLookKey(*in.travel), st.rgb = WaypointRgb(*in.travel, tr.colours, p.LookOf());
    // what its shape is made from: the line as it stands, the camera, the waypoint's diamond, how fast the ship goes
    Hash h;
    h.I(static_cast<int64_t>(st.look)).F(b).F(W).F(H).I(st.rgb);
    h.Fact(tr.view.fx).Fact(tr.view.fy).Fact(tr.view.cx).Fact(tr.view.cy);
    h.I(static_cast<int64_t>(tr.line.points.size())).Fact(tr.line.rail).Fact(tr.line.past).F(LightOf(tr.line, e.life));
    for (const NavPoint& q : tr.line.points)
    {
        const float v[6] = {q.x.v, q.y.v, q.z.v, q.rx.v, q.ry.v, q.rz.v};
        h.Bytes(v, sizeof v);
    }
    for (const NavHide& q : tr.line.hides)
        h.F(q.from.v).F(q.to.v);
    float range = -1;
    for (const Way& w : tr.ways)
        if (w.kind.Has() && tr.lineKind.Has() && w.kind.v == tr.lineKind.v)
        {
            h.Fact(w.x).Fact(w.y);
            if (w.range.Has())
                range = w.range.v;
        }
    const float near = range >= 0 ? Ease((k.nearM - range) / std::max(1.0f, k.nearOver)) : 0.0f, most = static_cast<float>(dt) / kNearS;
    st.nearAt = first || !moves ? near : st.nearAt + std::max(-most, std::min(most, near - st.nearAt)); // (the next waypoint: no jump)
    st.near = roundf(32 * st.nearAt) / 32;
    st.key = h.F(st.near).h;
    sz.w = W, sz.h = H, sz.rows = 0;
    return sz;
}

void KeysNavLine(const Model& m, const ElementOut& e, Hash& kept, Hash&, Hash& live)
{
    const Carry* st = static_cast<const Carry*>(e.kindState.get());
    if (!st)
        return;
    kept.I(static_cast<int64_t>(st->look)).F(st->b);
    const bool moves = e.life && e.life->moves;
    live.I(static_cast<int64_t>(st->key)).F(moves ? static_cast<float>(st->flow) : 0.0f).F(moves ? static_cast<float>(fmod(m.given.t, 1000.0)) : 0.0f);
}

void PaintNavLine(Ctx& c)
{
    if (!c.in.travel || !c.e.kindState)
        return;
    const TravelLook& tk = *c.in.travel;
    const NavLook& k = tk.nav;
    Carry& st = State(c.e);
    {
        const std::vector<At>& now = st.line;
        const NavLine& l = c.m.travel.line;
        st.endS = now.empty() ? 0.0f : l.rail.Has() && l.rail.v >= 0 ? l.rail.v - PastOf(l) : now.back().s;
        st.bends.clear();
        bool bent = false;
        for (const At& a : now)
            st.bends.push_back({a.s, a.bend}), bent = bent || a.bend > 0.01f;
        if (!bent || !(k.shimmer > 0))
            st.bends.clear();
    }
    if (!c.light.Open(kLightNav, kCols, 1, kLightAll, LightPlace::Along()))
    {
        c.p.ok = false, c.p.why = "the light map has no room for the navigation line's sheet";
        return;
    }
    Shine(c.light, k, st, c.m, c.e.life);
    Hash hk;
    hk.I(0x7B0).I(static_cast<int64_t>(st.key)).I(static_cast<int64_t>(c.lookKey));
    Lists* l = c.Own(hk.h);
    if (!l)
        return;
    Painter q = c.p.With(*l);
    q.Into({0, 0, c.W, c.H});
    const Travel& tr = c.m.travel;
    Eye eye;
    st.rungs = st.stretches = 0;
    size_t hides = 0;
    const std::vector<At>& at = st.line;
    if (at.size() >= 2 && ReadEye(tr.view, c.W, c.H, eye))
    {
        Shape sh{k, eye, st.b, c.W, c.H};
        sh.past = PastOf(tr.line), sh.light = LightOf(tr.line, c.e.life);
        sh.railS = tr.line.rail.Has() && tr.line.rail.v >= 0 ? tr.line.rail.v - sh.past : -1.0f, sh.end = sh.railS >= 0 ? sh.railS : at.back().s;
        for (const Way& w : tr.ways)
            if (w.kind.Has() && tr.lineKind.Has() && w.kind.v == tr.lineKind.v && w.x.Has() && w.y.Has())
                sh.hasMark = true, sh.mark = {w.x.v * c.W, w.y.v * c.H}, sh.markR = std::max(tk.wayMarkFloor, tk.wayMark * c.u) / 2 + k.markPx * st.b;
        const std::vector<Rail> rails = sh.Of(at, tr.line);
        for (const Rail& r : rails)
            st.rungs += r.at.size();
        st.stretches += rails.size(), hides += tr.line.hides.size();
        Lay(q, sh, rails, Mix(st.rgb, kIce, k.nearIce * st.near), *l);
    }
    st.verts = l->Count();
    char buf[200];
    snprintf(buf, sizeof buf, "navline: %zu points, %zu stretches (%zu behind something), %zu rungs, %zu vertices", tr.line.points.size(), st.stretches, hides, st.rungs,
             st.verts);
    c.e.drew.assign(1, buf);
    if (!q.ok)
        c.p.ok = false, c.p.why = q.why;
}
} // namespace h2
