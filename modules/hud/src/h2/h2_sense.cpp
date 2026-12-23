// HUD 2's "entered sensor range" cue (h2_sense.h): the list's bare row (CueRow), the calm layer, and the element `sense` (kElSense) that
// draws the bracket at the object, or the chevron at the screen's edge placed by the approved edge rule (h2_edge.h).
// Decided 9 Dec 11:34 (OW): "a bracket and a bare list row".
#include "h2_sense.h"

#include "h2_edge.h"
#include "h2_kinds.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace h2
{
namespace
{
// the game's own colours through the glyph families' slots (as h2_travel.cpp: this kind draws no key glyph)
constexpr int kSlotFriendly = kFamOwn1, kSlotHostile = kFamRed, kSlotNeutral = kFamOwn3, kSlotWaypoint = kFamOwn4;
void Palette(Look& k, const GameColours& g)
{
    const uint32_t c[4] = {StandingRgb(g, kFriendly), StandingRgb(g, kHostile), StandingRgb(g, kNeutral), StandingRgb(g, kSightWaypoint)};
    const int s[4] = {kSlotFriendly, kSlotHostile, kSlotNeutral, kSlotWaypoint};
    for (int i = 0; i < 4; ++i)
        k.fam[s[i]][0] = k.fam[s[i]][1] = c[i];
}
// the cue's colour: the game's attitude colour, the waypoint's for the mission's object, loot white (the game's own)
int FamOf(const Sense& s)
{
    if (s.kind.Has() && s.kind.v == kSenseLoot)
        return kColWhite;
    if (s.cls.Has() && s.cls.v == kSClsWaypoint)
        return kSlotWaypoint;
    const int a = s.attitude.Has() ? s.attitude.v : kNeutral;
    return a == kHostile ? kSlotHostile : a == kFriendly ? kSlotFriendly : kSlotNeutral;
}
float Len(float v, float floorPx, float u) { return std::max(floorPx, v * u); }
// a line wPx wide, soft, with a line's near glow (h2_travel.cpp Stroke)
void Stroke(Painter& q, const std::vector<P>& pts, float wPx, int fam, float v, Lists& into)
{
    const float px = std::max(1.0f, wPx);
    q.LineGlow(pts, false, -px / 2, px / 2, fam, v, into.v[kLLight], kGlow.mark, false);
    q.SoftLine(pts, 0, px, fam, 0.35f, v, into.v[kLLight]);
}
// the words the cue says: its name with its group's count and the merged arrivals
std::wstring NameOf(const Sense& s)
{
    std::wstring n = s.name.Has() ? s.name.v : std::wstring();
    if (s.count.Has() && s.count.v > 1)
        n += L" \x00D7" + std::to_wstring(s.count.v);
    if (s.more.Has() && s.more.v > 0)
        n += L" +" + std::to_wstring(s.more.v);
    return n;
}
bool OnScreen(const Sense& s) { return s.x.Has() && s.y.Has() && s.x.v >= 0 && s.x.v <= 1 && s.y.v >= 0 && s.y.v <= 1; }
struct SenseState
{
    float u = 1;
    std::vector<KeepOut> keep, all; // the keep-outs: the panels' outlines, and with the moving marks
    KeptRail<EdgeArrowRails> rails; // the chevron's rails (made again only when their key changes)
    EdgeArrowState ast;
    int half = 0; // the half of the screen its bearing is on, held (BearingHalf; 0 none yet)
    uint32_t subject = 0;
    bool placed = false;
    P at{0, 0};
    float lp = 1, sw = 1, bearing = 0;
    ArrowKit kit;
    EdgeBox box; // the chevron's, its words with it (px): a click on it picks its object
    std::string said;
};
SenseState& State(ElementOut& e)
{
    if (!e.kindState)
        e.kindState = std::make_shared<SenseState>();
    return *static_cast<SenseState*>(e.kindState.get());
}
float LightOf(const SenseLook& k, const Sense& s)
{
    return SenseLight(s.age.Has() ? s.age.v : -1, s.left.Has() ? s.left.v : 0, k.rise, k.out);
}
} // namespace

bool CueLives(const Model& m)
{
    const Sense& s = m.sense;
    return SitPeace(m.given.situation) && s.id.Has() && s.age.Has() && s.age.v >= 0 && s.left.Has() && s.left.v > 0;
}

bool CueRow(const Model& m, Contact& row)
{
    if (!CueLives(m))
        return false;
    const Sense& s = m.sense;
    row = Contact();
    row.id.Set(s.id.v);
    if (s.name.Has())
        row.name.Set(NameOf(s));
    row.range = s.range, row.attitude = s.attitude;
    row.firing.Set(false), row.hitting.Set(false), row.missiles.Set(0);
    row.arrival.Set(1);
    return true;
}

const Contact* ListRowOf(const Model& m, uint32_t id, Contact& cue)
{
    const Contact* at = nullptr;
    EachRow(m, [&](const Contact& c) {
        if (!at && Listed(c) && c.id.Has() && c.id.v == id)
            at = &c;
    });
    return at ? at : CueRow(m, cue) && cue.id.v == id ? &cue : nullptr;
}

bool CalmReveals(const Model& m) { return SitPeace(m.given.situation) && m.input.device.Has() && m.input.device.v == kDeviceKeys; }

bool FreePointer(const Model& m, float& x, float& y)
{
    const Input& in = m.input;
    if (!in.device.Has() || in.device.v != kDeviceKeys || !in.mouseFlightOn.Has() || in.mouseFlightOn.v || !m.aim.x.Has() || !m.aim.y.Has())
        return false;
    x = m.aim.x.v * static_cast<float>(m.given.W), y = m.aim.y.v * static_cast<float>(m.given.H);
    return std::isfinite(x) && std::isfinite(y);
}

bool CalmPointer(const Model& m, float& x, float& y) { return CalmReveals(m) && FreePointer(m, x, y); }

bool CalmOver(const Model& m, bool circle, float cx, float cy, float r, float x0, float y0, float x1, float y1)
{
    float x = 0, y = 0;
    if (!CalmPointer(m, x, y))
        return false;
    if (circle)
        return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

bool CalmHides(const Model& m, int kind) { return kind == kElList && SitPeace(m.given.situation); }
bool CalmWakes(const Model& m) { return SitPeace(m.given.situation) && m.awake.on.Has() && m.awake.on.v && !m.awake.rows.empty(); }

Size MeasureSense(const Model& m, const Row&, ElementOut& e, const FrameIn& in, Painter& p, float u, float b, float W, float H, int)
{
    Size sz;
    if (!in.sense)
    {
        sz.none = "no sense look handed in", sz.need = "sense";
        return sz;
    }
    SenseState& st = State(e);
    if (!SitPeace(m.given.situation) || !m.sense.id.Has())
    {
        st.placed = false, st.subject = 0;
        sz.none = m.sense.id.Has() ? "not calm" : "no cue";
        return sz;
    }
    const SenseLook& k = *in.sense;
    const Sense& s = m.sense;
    st.u = u;
    st.keep.clear(), st.all.clear();
    for (const ElementOut::Other& o : e.others)
    {
        KeepOut q;
        q.x0 = o.x0, q.y0 = o.y0, q.x1 = o.x1, q.y1 = o.y1, q.circle = o.circle, q.cx = o.cx, q.cy = o.cy, q.r = o.r;
        (o.mark ? st.all : st.keep).push_back(q);
    }
    st.all.insert(st.all.end(), st.keep.begin(), st.keep.end());
    // on the screen its bracket; off it the chevron at the edge, placed by the approved edge rule (h2_edge.h) with the
    // keep-outs of the elements shown
    const bool on = OnScreen(s);
    if (st.subject != s.id.v)
        st.ast = EdgeArrowState(), st.half = 0, st.subject = s.id.v;
    st.placed = false;
    // (off the screen one pointer an object: travel, placed before sense (h2_elements.cpp), points at it already - the target,
    // by its edge arrow or, that unplaced, its small arrow; when neither found room, this chevron is its pointer)
    const bool target = std::find(e.pointed.begin(), e.pointed.end(), s.id.v) != e.pointed.end();
    if (!on && s.ang.Has() && !target)
    {
        ArrowKit& kit = st.kit;
        kit = ArrowKit();
        kit.Set(u, 1, k.dChev, 12);
        kit.lineW = std::max(1.5f / u, k.dLine), kit.px = k.dPx * u;
        if (!e.rowSays) // (else the list's row says both)
            kit.name = NameOf(s), kit.range = s.range.Has() ? Dist(s.range.v) : std::wstring(), kit.rangeRoom = DistWidest(p, kit.px);
        kit.meas = &p;
        EdgeArrowRule rule;
        const uint64_t rk = EdgeRailsKey(rule, kit, W, H, b, st.keep);
        if (st.rails.Want(rk, in.later, [=, foot = EdgeFeet(kit), keep = st.keep] { return BuildEdgeArrowRails(rule, foot, W, H, b, keep); }))
            st.ast.init = false, st.ast.gap = -2;
        st.bearing = fmodf(s.ang.v + 90 + 720, 360);
        st.half = BearingHalf(rule, st.bearing, W, H, st.half);
        const EdgeArrowOut out = st.rails.key ? PlaceEdgeArrow(rule, st.rails.rail, kit, st.bearing, st.half, 1.0f / 30, W, H, st.all, st.ast) : EdgeArrowOut();
        if (out.ok) // (its first rails still being made: no chevron yet)
        {
            st.placed = true, st.at = st.ast.at, st.lp = out.lp, st.sw = out.sw;
            const EdgeBox f = kit.Foot(st.lp, st.sw);
            st.box = {st.at.x + f.x0, st.at.y + f.y0, st.at.x + f.x1, st.at.y + f.y1};
        }
        kit.meas = nullptr;
    }
    st.said = std::string("sense: ") + (on ? "the bracket at the object" : st.placed ? "the chevron at the edge" : target ? "off the screen, the target's arrow points at it" : "off the screen, no place at the edge");
    sz.w = W, sz.h = H, sz.rows = 0;
    return sz;
}

void KeysSense(const Model& m, const ElementOut& e, Hash& kept, Hash&, Hash& live)
{
    const SenseState* st = static_cast<const SenseState*>(e.kindState.get());
    if (!st)
        return;
    kept.F(st->u);
    const Sense& s = m.sense;
    live.Fact(s.id).Fact(s.name).Fact(s.count).Fact(s.more).Fact(s.attitude).Fact(s.cls).Fact(s.kind);
    live.I(s.range.Has() ? static_cast<int64_t>(lroundf(s.range.v / 10)) : -1);
    live.I(s.x.Has() ? static_cast<int64_t>(lroundf(s.x.v * m.given.W)) : -1).I(s.y.Has() ? static_cast<int64_t>(lroundf(s.y.v * m.given.H)) : -1);
    for (const Fact<float>* g : {&s.gx0, &s.gx1})
        live.I(g->Has() ? static_cast<int64_t>(lroundf(g->v * m.given.W)) : -1);
    for (const Fact<float>* g : {&s.gy0, &s.gy1})
        live.I(g->Has() ? static_cast<int64_t>(lroundf(g->v * m.given.H)) : -1);
    NameKeys(m, live); // (the name in its standing's colour)
    live.I(e.rowSays).I(st->placed).F(roundf(st->at.x)).F(roundf(st->at.y)).F(roundf(st->bearing * 4)).F(roundf(st->lp * 64)).F(st->sw);
}

void PaintSense(Ctx& c)
{
    if (!c.in.sense || !c.e.kindState)
        return;
    const SenseLook& k = *c.in.sense;
    SenseState& st = *static_cast<SenseState*>(c.e.kindState.get());
    const Sense& s = c.m.sense;
    const float W = c.W, H = c.H, u = st.u;
    c.e.drew.erase(std::remove_if(c.e.drew.begin(), c.e.drew.end(), [](const std::string& x) { return x.rfind("sense", 0) == 0; }), c.e.drew.end());
    c.e.drew.push_back(st.said);
    if (c.chrome)
    {
        c.e.pending.clear();
        c.e.pending.push_back("a group partly off the screen: the bracket frames the ones in view only");
    }
    const float light = LightOf(k, s);
    Look lk = c.p.LookOf();
    Palette(lk,c.m.travel.colours);
    const int fam = FamOf(s);
    Hash h;
    h.I(0x5E45).I(static_cast<int64_t>(lroundf(light * 64))).I(static_cast<int64_t>(c.lookKey));
    {
        Hash x; // (the live key's parts, as KeysSense)
        KeysSense(c.m, c.e, x, x, x);
        h.I(static_cast<int64_t>(x.h));
    }
    if (light <= 0.01f)
        return; // (no slot owned this frame: nothing drawn)
    if (st.placed && !OnScreen(s) && s.id.Has())
        c.e.hits.push_back({st.box.x0, st.box.y0, st.box.x1, st.box.y1, ActionKind::Arrow, s.id.v});
    Lists* l = c.Own(h.h);
    if (!l)
        return; // (kept: unchanged since the last frame)
    Painter q = c.p.With(*l, lk);
    q.Into({0, 0, W, H});
    if (OnScreen(s))
    {
        const std::wstring name = c.e.rowSays ? std::wstring() : NameOf(s), range = !c.e.rowSays && s.range.Has() ? Dist(s.range.v) : std::wstring();
        const float hf = k.dHalf * u, arm = hf * k.dArm, lw = Len(k.dLine, 1, u);
        // (a group with two or more in view: the bracket round all of them, each side hf off the outermost - SenseGroupBox; the
        // corners' arms as the single bracket's; else round the subject)
        const bool group = s.gx0.Has() && s.gy0.Has() && s.gx1.Has() && s.gy1.Has();
        const float x0 = (group ? s.gx0.v : s.x.v) * W - hf, x1 = (group ? s.gx1.v : s.x.v) * W + hf;
        const float y0 = (group ? s.gy0.v : s.y.v) * H - hf, y1 = (group ? s.gy1.v : s.y.v) * H + hf, py = (y0 + y1) / 2;
        for (int sxn = -1; sxn <= 1; sxn += 2)
            for (int syn = -1; syn <= 1; syn += 2)
            {
                const P cnr{sxn < 0 ? x0 : x1, syn < 0 ? y0 : y1};
                Stroke(q, {{cnr.x - sxn * arm, cnr.y}, cnr, {cnr.x, cnr.y - syn * arm}}, lw, fam, 1, *l);
            }
        // its name in the one name colour rule, as its row in the list (h2_kinds.h NameWord), its range white
        const float wx = x1 + 6 * u, wpx = k.dPx * u;
        if (!name.empty())
            NameWord(q, c.m, s.attitude, s.name, wx, py, name, wpx, "lm", 0.9f);
        if (!range.empty())
            q.Word(wx + (name.empty() ? 0.0f : q.Width(name + L"  ", wpx)), py, range, wpx, "lm", 0.9f);
    }
    else if (st.placed)
    {
        EdgeBox box, lb;
        st.kit.meas = &q;
        bool own = false;
        st.kit.named = NameRgb(c.m, s.attitude, s.name, st.kit.nameRgb, own); // (the list's name colour here too)
        DrawEdgeArrow(q, st.kit, st.at, st.bearing, st.lp, st.sw, fam, false, box, lb);
        st.kit.meas = nullptr;
    }
    // the light: every vertex's alpha scaled (the rise and the fade)
    if (light < 0.999f)
        ScaleAlpha(*l, light);
    if (!q.ok)
        c.p.ok = false, c.p.why = q.why;
}
} // namespace h2
