// HUD 2's arch as a kind (h2_kinds.h): its geometry is the approved arch's own solve (reticleview::Solve, called through
// the host - FrameIn::archSolve - not copied: reticle_view.cpp; its few branches on a screen's height live there and are
// counted by the general check), its
// shield and hull bands drawn as meters of cells (both halves lit from the crown together: one run each), the inner meter
// the throttle's cells (a meter of the solve's own cells), the ship circle a ring with the ship's outline when the host
// hands it, the speed row (the speed, its unit, the throttle number) on the crown's baseline, the curved plate over the
// crown when a value is low or the shield down (the decided rule); with patterns handed (FrameIn::patterns) the shield and
// hull bands' cells carry the flown ship's equipment pictures (BandPattern), the throttle's cells the engine's look by its state
// (EnginePattern: its flame, the cruise charge, cruise, the thruster burning), all three moving (h2_pattern.h PatternFlow).
#include "h2_arch12.h"
#include "h2_archrim.h"
#include "h2_archsheet.h"
#include "h2_archship.h"
#include "h2_barlook.h"
#include "h2_gauge.h"
#include "h2_hudlook.h"
#include "h2_kinds.h"
#include "h2_pattern.h"

#include "../hud2_bars.h"
#include "../reticle_view.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace h2
{
namespace
{
// The plate's values now (OW 1232 12a "Keep, when low or hit"; "always / never stay the player's setting", Given::numbers):
// a value is lit when low (h2_gauge.h ShareLow, from last frame's answer) or for hud2bars::kHitHold seconds after a hit took
// of it (the rim's hits: RimWake); the plate stands while one is, or the shield is down, whatever the setting. Stepped
// with the rim (MeasureArch), read by the keys, the chrome and the live words alike
struct PlateNow
{
    bool lowS = false, lowH = false;                // (the hysteresis)
    bool shield = false, hull = false, down = false; // the values lit; the shield down
    bool gone = false; // (its generator destroyed: the wider word)
    bool Shown() const { return down || shield || hull; }
    int Bits() const { return (shield ? 1 : 0) | (hull ? 2 : 0) | (down ? 4 : 0) | (gone ? 8 : 0); }
    void Step(const Own& o, const RimWake& w, int numbers)
    {
        gone = w.gen >= 0;
        lowS = ShareLow(o.shield, lowS), lowH = ShareLow(o.hull, lowH), down = ShieldDown(o);
        shield = o.shield.Has() && (numbers == 1 || (numbers != 2 && (lowS || w.t - w.hitS < hud2bars::kHitHold)));
        hull = o.hull.Has() && (numbers == 1 || (numbers != 2 && (lowH || w.t - w.hullAt < hud2bars::kHitHold)));
    }
};
// how far the plate over the crown reaches to a side (px along its circle: PlateEndsOf): its left end with a value, with
// SHIELDS DOWN, with SHIELDS DESTROYED, its right end; "100%"'s width
struct PlateEnds
{
    float left = 0, down = 0, gone = 0, right = 0, value = 0;
};
// what the element keeps: the geometry for its screen (a solve is not cheap, and its stations are vectors), and with the
// arch finish's look handed in (h2_arch12.h) that look and its carry; the rim's wake and the plate's values
struct ArchKept
{
    reticleview::Geometry g; // (first: the state is read as its geometry too)
    const ArchFinLook* fin = nullptr;
    const EdgesLook* edges = nullptr; // (the warnings at each gauge read it: h2_gauge.h)
    ArchFinCarry carry;
    PlateEnds ends;    // the plate over the crown, solved with it
    std::string atOne; // (the slot's fit at the arch's own size, before it grew: said with the chrome)
    RimWake wake;
    PlateNow plate;
    bool downDrew = false; // SHIELDS DOWN is in its red slot as drawn now (none where the plate is too small: ArchDrewDown)
    // the moving lights' sheets (h2_archsheet.h), made with the chrome: a burst's thrown picture (a hit's of two copies, a hard
    // hit's of three, the break's of three; `light`: what a texel of 1 stands for) and the shield's cells (CellSheets)
    struct ThrownKept
    {
        uint64_t key = 0;
        Thrown shape;
        float light = 0, pic = 0; // (`pic`: the effect's picture's light over the plain shape's, in `light`; 0: plain)
    } thrown[3];
    struct CellsKept
    {
        uint64_t key = 0;   // (a sheet's: + its CellSheet)
        bool grain = false; // (the pattern's copy made: a lost cell draws it, else its body)
        ArcBox box;
    } cells;
    // the bands' cells as drawn (0 the shield, 1 the hull): the house's where it dresses the band, else the band's own; and
    // how far the dressed ones reach past the shield band's outer edge (0: none). Solved once a geometry and a dress (Geo):
    // every paint and the measuring pass read them
    struct Dressed
    {
        bool made = false;
        uint64_t key = 0; // (DressKey)
        std::vector<CellShape> cells[2];
        bool house[2] = {};
        float lift = 0;
    } dressed;
    PatternFlow flow;         // the patterns' motion, and the tiles it moves (made with the chrome; 0: none)
    uint64_t flowTile[3] = {};
    int flowTurn[3] = {}; // (CellPattern::turn)
    // the ship in the circle and the circle (h2_archnews.h, h2_archship.h), stepped with the rim
    ShipWake ship;
    ShipSheets shipPic;
    double genAt = -1e300;
    // what is new (RimStep's `fresh`): the first sight of the arch, a new objective, the arch back from a rest of kRestS or more
    static constexpr double kRestS = 10;
    bool met = false;
    double wokeAt = -1e300;
    float objAge = -1;
    bool News(const Model& m)
    {
        const bool wakes = (m.given.wake & kWakeArch) != 0;
        const float age = m.fin.objectiveAge.Has() ? m.fin.objectiveAge.v : -1;
        const bool fresh = !met || (wakes && m.given.t - wokeAt >= kRestS && wokeAt > -1e299) || (age >= 0 && age < 0.5f && (objAge < 0 || age < objAge));
        if (wakes)
            wokeAt = m.given.t;
        met = true, objAge = age;
        return fresh;
    }
    void StepShip(const Model& m, const LifeNow* life)
    {
        const Own& o = m.own;
        const RimNow n = RimNowOf(wake);
        const float gen = wake.gen;
        genAt = gen < 0 ? -1e300 : genAt > -1e299 ? genAt : gen < 1 ? m.given.t - gen : -1e300;
        ShipIn in;
        in.t = m.given.t, in.motion = wake.motion, in.fx = wake.fx;
        in.hull = o.hull.Has() && std::isfinite(o.hull.v) ? o.hull.v : -1, in.shield = o.shield.Has() && std::isfinite(o.shield.v) ? o.shield.v : -1;
        in.down = ShieldBroken(o), in.dead = gen >= 0, in.shieldGhost = n.ghost[0], in.hullGhost = n.ghost[1];
        in.at[kNewsShieldHit] = wake.hitS, in.at[kNewsWeapon] = life ? life->weaponAt : -1e300, in.at[kNewsShieldGone] = wake.brkAt;
        in.at[kNewsCruiseCut] = wake.disAt, in.at[kNewsGenerator] = genAt, in.at[kNewsHullHit] = wake.hullAt;
        if (life && life->arch)
            for (int i = 0; i < 2; ++i)
                in.low[i] = life->arch->low[i], in.warns[i] = life->arch->warns[i];
        ship.Step(in);
    }
};
ArchKept* KeptOf(const ElementOut& e) { return static_cast<ArchKept*>(e.kindState.get()); }
enum CellSheet : int
{
    kCellBodies,
    kCellRims,
    kCellDownRims,
    kCellGrain, // (the last: made only with a pattern)
    kCellSheets
};
// the shield's break's own key (PaintBreak): its age and the motion setting
void BreakHash(Hash& h, const RimNow& n)
{
    h.F(n.drop >= 0 ? roundf(n.drop * 60) : -1.0f); // (its flash: 6 a second)
    if (n.drop >= 0)
        h.I(n.motion);
    if (n.drop >= 0 && n.fx < 1) // (the flashes' share: Soft's half light)
        h.F(n.fx);
}
// the bands' life key (the ghosts, the tone's edge band, the hull's swell, the failed band's beat): its quantised lights
void LifeHash(Hash& h, const RimNow& n)
{
    h.F(roundf(n.ghost[0] * 256)).F(roundf(n.ghost[1] * 256)).F(roundf(n.toneFire * 32)).F(roundf(n.flashH * 32)).F(roundf(n.downA * 32));
    h.F(roundf(n.lift * 32)).F(roundf(n.genTry * 32));
}
// the shield's value as its band shows it: while a battery's supercharge front runs, lit only up to the front
// (reticle_view.cpp "a battery's charge fills in": bS.lit = place(eS, Least(shF, frontV)))
Fact<float> ShieldShown(const Own& o, const RimWake* w)
{
    Fact<float> s = o.shield;
    // (a failed shield shows none while it is down, its points climbing offline - reticle_view.cpp shF, proto86's: the
    // shield down, or at 0.1 % or less)
    if (s.Has() && ShieldBroken(o))
        s.v = 0;
    if (w && s.Has())
    {
        const RimNow n = RimNowOf(*w);
        if (n.charging && n.chAge < n.chRun)
            s.v = std::min(s.v, n.front);
    }
    return s;
}
// the bursts' own key: the clock while any runs (each frame its own picture), else nothing (no re-send)
void ChargeHash(Hash& h, const RimWake& w, const RimNow& n)
{
    h.I(n.charging ? 1 : 0);
    if (n.charging)
        h.F(static_cast<float>(w.t)).I(n.chSeed);
}
void BurstHash(Hash& h, const RimWake& w, const RimNow& n)
{
    h.I(n.bursts ? 1 : 0);
    if (n.bursts)
        h.F(static_cast<float>(w.t));
    if (n.bursts && n.fx < 1) // (the break's tone at the flashes' share)
        h.F(n.fx);
}
std::vector<CellShape> DressCells(const reticleview::Band& own, const reticleview::Band& shieldBand, const archdress::Row& r, float H);
std::vector<std::vector<P>> BandCells(const reticleview::Band& b);
// a band's own cells (no dress), their two ends bare
std::vector<CellShape> OwnCells(const reticleview::Geometry& g, const reticleview::Band& b)
{
    constexpr size_t kP = reticleview::kPer;
    const holo::EdgeBand& e = b.edge;
    // (the crown end of the first cell of a half: the solve has it hug the ship circle - here it runs on under it, whole, to
    // where its end lies inside the circle, and the painter's hole cuts it: HubHole)
    const float in = 0.85f * g.hubR, under = std::min(holofx::HubStart(e.cy, e.rIn, g.hubY, in), holofx::HubStart(e.cy, e.rOut, g.hubY, in));
    const std::vector<std::vector<P>> own = BandCells(b);
    std::vector<CellShape> cells;
    for (size_t i = 0; i < own.size(); ++i)
    {
        std::vector<P> q = own[i];
        const bool ring = q.size() == 2 * kP; // (BandCells': an edge along the band's rim at either side, kP points each)
        if (ring && e.hug && i % static_cast<size_t>(b.cells) == 0)
            for (const size_t from : {size_t(0), 2 * kP - 1}) // (the two, each from its crown end out)
            {
                const P out = q[from ? kP : kP - 1];
                const float rr = hypotf(out.x - e.cx, out.y - e.cy), t1 = atan2f(out.x - e.cx, e.cy - out.y), t0 = t1 < 0 ? -under : under;
                for (size_t j = 0; j + 1 < kP; ++j)
                {
                    const float th = t0 + (t1 - t0) * static_cast<float>(j) / static_cast<float>(kP - 1);
                    q[from ? from - j : j] = {e.cx + rr * sinf(th), e.cy - rr * cosf(th)};
                }
            }
        cells.push_back({{q}, q});
        if (ring) // (the two ends bare)
            cells.back().rimK.assign(q.size(), 1.0f), cells.back().rimK[kP - 1] = cells.back().rimK.back() = 0.0f;
    }
    return cells;
}
// the arch's cells and the dressed ones' lift for this dress (ArchKept::Dressed). The lift: rows whose cells grow
// (Bretonia's lancets, Kusari's fans, Rheinland's battlement) - the finish's band and the rim stand off it, so no cell
// crosses another band or the rim (his word 9 Dec: the rim the arch's outermost edge)
void Dress(ArchKept& k, const archdress::Dress* dress)
{
    const uint64_t key = DressKey(dress);
    ArchKept::Dressed& d = k.dressed;
    if (d.made && d.key == key)
        return;
    d = ArchKept::Dressed();
    d.made = true, d.key = key;
    const reticleview::Geometry& g = k.g;
    for (int band = 0; band < 2; ++band)
    {
        const reticleview::Band& b = band ? g.hull : g.shield;
        std::vector<CellShape>& cells = d.cells[band];
        if (const archdress::Row* dr = dress ? dress->RowOf(band) : nullptr)
            cells = DressCells(b, g.shield, *dr, g.edgeY + 0.5f);
        d.house[band] = !cells.empty();
        for (const CellShape& cs : cells)
            for (const P& p : cs.outline)
                d.lift = std::max(d.lift, hypotf(p.x - b.edge.cx, p.y - b.edge.cy) - (g.R + g.out));
        if (cells.empty())
            cells = OwnCells(g, b);
    }
}
// how far past the glass the rim stands off: the finish's own band (R2) and the house's dressed cells under it, or the
// dressed cells alone past the glass's pad (the rim line's width and a pixel clear of them); 0 none
float ReachOf(const ArchKept& k)
{
    const float band = k.fin ? ArchFinBandReach(*k.fin, k.g, k.dressed.lift) : 0.0f;
    // (a finish's wider rim line keeps the solve's inner edge and widens outward: the rim stands off by the difference)
    const float wide = std::max(0.0f, k.g.rimW - reticleview::RimLineSolved(k.g.H));
    return band > 0 ? band + wide : std::max(wide, k.dressed.lift + k.g.rimW + 1 - k.g.pad);
}
// the shield generator destroyed (h2_archnews.h): its row goes and the rim comes in onto the hull's row - not with the energy band
// beside it (the rim holds that too: it stays, the dead row as outlines)
bool RimComesIn(const ArchKept& k) { return k.wake.gen >= 0 && !k.g.energyBand && !(k.fin && k.fin->energy); }
bool ShieldRowGone(const ArchKept& k) { return RimComesIn(k) && RowGone(k.wake.gen, k.wake.motion); }
// the rim's outer edge off the solve's path, `in` (0 .. 1) of its way in
float RimOffOf(const ArchKept& k, float in)
{
    const float out = k.g.out + k.g.pad + ReachOf(k);
    if (!(in > 0))
        return out;
    float top = 0;
    for (const CellShape& cs : k.dressed.cells[1])
        for (const P& p : cs.outline)
            top = std::max(top, hypotf(p.x - k.g.cx, p.y - k.g.cy));
    return top > 0 ? out + (std::min(out, top - k.g.R + std::max(k.g.pad, k.g.rimW + 2)) - out) * in : out;
}
// the shield's tone as the break and its bursts flash from it (reticle_view.cpp shTone): the look's shield tone where a
// pattern is handed, else HUD 2's shield blue
uint32_t ShieldTone(const Ctx& c)
{
    const PatternIn* pS = c.in.patterns && c.in.patterns->meter[kPatShield].ok ? &c.in.patterns->meter[kPatShield] : nullptr;
    return pS && pS->tone ? pS->tone : hud2kit::kShield;
}
// a cell's outline as a closed ring wound so its inside lies at a negative offset (SoftLine's), its ends meeting in the
// middle of its longest side (at a corner a line's square end stands out past the outline: Liberty's chevrons)
std::vector<P> InsideRing(const std::vector<P>& outline)
{
    std::vector<P> ring = outline;
    const size_t n = ring.size();
    float area = 0, most = -1;
    for (size_t j = 0; j < n; ++j)
        area += ring[j].x * ring[(j + 1) % n].y - ring[(j + 1) % n].x * ring[j].y;
    if (area > 0) // (the left of the way the outside: the inside at a negative offset)
        std::reverse(ring.begin(), ring.end());
    size_t at = 0;
    for (size_t j = 0; j < n; ++j)
        if (const float l = hypotf(ring[(j + 1) % n].x - ring[j].x, ring[(j + 1) % n].y - ring[j].y); l > most)
            most = l, at = j;
    std::rotate(ring.begin(), ring.begin() + static_cast<std::ptrdiff_t>((at + 1) % n), ring.end()); // (the longest: last to first)
    const P mid = {(ring.back().x + ring.front().x) / 2, (ring.back().y + ring.front().y) / 2};
    ring.insert(ring.begin(), mid), ring.push_back(mid);
    return ring;
}
// the geometry the plate stands on: the glass's top raised by the finish's band (the rim grows round it)
reticleview::Geometry RimGeo(const ArchKept& k, const reticleview::Geometry& g)
{
    reticleview::Geometry p = g;
    p.crownY -= ReachOf(k);
    return p;
}
reticleview::Geometry RimGeo(const Ctx& c, const reticleview::Geometry& g) { return RimGeo(*KeptOf(c.e), g); }
// the speed row's measures (reticle_view.cpp Row, holo_fx.h RowPlaces): the speed's and the unit's sizes, the throttle
// number's right end, the unit's start, the figure's and the unit's middle lines
ArchRow RowOf(const reticleview::Geometry& g, Painter& p, holofx::Row18* places = nullptr, float* slotOut = nullptr)
{
    ArchRow row;
    const float sz = g.crown.sz > 1 ? g.crown.sz : 2.2f * p.Px(0), lab = g.crown.labPx > 1 ? g.crown.labPx : 0.5f * sz;
    const float slot = g.crown.slotK * sz;
    const holofx::Row18 r = holofx::RowPlaces(g.cx + g.crown.rowShift, slot, sz);
    row.wordRight = r.wordRight, row.unitX = r.unitX, row.sz = sz, row.lab = lab;
    row.x0 = r.place[0] - slot / 2, row.x1 = r.place[3] + slot / 2;
    row.yFig = g.crown.base - 0.35f * sz, row.y = g.crown.base - 0.35f * lab;
    if (places)
        *places = r;
    if (slotOut)
        *slotOut = slot;
    return row;
}
// the arch finish's solve (FrameIn::archSolveAt): its band (R1), the row moved right as its words ask (ArchRowRoom; with the
// ladder: ArchFinFit, no move), and where they are still short the arch grown until they fit (contenders.md 1.3 step 3: "the
// arch makes room", never a shortened word), by 2 % steps up to kFitMost; none that fits: the arch at its own size
bool SolveFin(const FrameIn& in, Painter& p, float W, float H, reticleview::Geometry& g, std::string& atOne)
{
    const ArchFinLook& k = *in.archFin;
    const bool band = k.energy && k.bandRim == 1;
    float fit = 1;
    if (!in.archSolveAt(W, H, fit, band, g))
        return false;
    g.crown.rowShift = 0; // (the solve's own is for the words before the finish)
    if (!k.ladder)
    {
        auto room = [&](reticleview::Geometry& q) {
            q.crown.rowShift = 0;
            const ArchRoom r = ArchRowRoom(p, q, RowOf(q, p), k, H);
            q.crown.rowShift = r.move;
            return r.shortPx <= 0;
        };
        bool ok = room(g);
        for (reticleview::Geometry q; !ok && fit < reticleview::kFitMost - 1e-3f;)
        {
            fit = std::min(reticleview::kFitMost, fit + 0.02f);
            if (!in.archSolveAt(W, H, fit, band, q))
                break;
            if (ok = room(q); ok)
                g = q;
        }
        char b[120];
        snprintf(b, sizeof b, "the words' room: the row %.0f px right, the arch at %.2f%s", g.crown.rowShift, g.fit, ok ? "" : " (STILL SHORT: a figure not drawn)");
        atOne = b;
        return true;
    }
    {
        const ArchFit f1 = ArchFinFit(p, g, RowOf(g, p), k, H, false);
        char b[160];
        snprintf(b, sizeof b, "arch12 fit %.0fx%.0f at the arch's own size (1.00): room row %.0f px, wedge %.0f px; step %d%s", W, H, f1.roomRow,
                 f1.roomUp, f1.step, f1.step == 3 ? " (the arch grows)" : "");
        atOne = b;
    }
    while (ArchFinFit(p, g, RowOf(g, p), k, H, false).step == 3 && fit < reticleview::kFitMost - 1e-3f)
    {
        reticleview::Geometry gg;
        fit = std::min(reticleview::kFitMost, fit + 0.02f);
        if (!in.archSolveAt(W, H, fit, band, gg))
            break; // (keeps the last that solved)
        g = gg;
    }
    return true;
}
// The arch's measures (the approved arch's, x H: reticle_view.cpp kPlateText / kPlateHalf / kPlateMid, Plate's gaps and
// chamfer, the ship's outline in its circle (its longer side, measured on the approved r10: 42 px at 1080); the plate shows when a value is low
// (hud2bars::kOnAt, the decided arch.plate: "Keep, when low or hit", OW 1232), a value not low at half light
// (holo_fx.h PlateQuiet)
struct ArchK
{
    float text = 0.024f, half = 0.0145f, mid = 0.011f, gapK = 0.30f, end = 0.007f, chamfer = 0.006f, lift = 0.004f, ship = 0.039f;
    float shipEdge = 1.07f; // (the outline as it was drawn reached this far past the silhouette: the same size to the eye)
    float wordGap = 0.010f; // the data-unknown stand-in's word: its lower line this far over the arch's outline (WordSlot; past
                            // the rim's dark under it, ~0.0083 H at 1080)
    float downEnd = 0.012f, downGap = 0.004f; // SHIELDS DOWN: the plate past its left end, the gap more on its right
};
constexpr ArchK kArch{};
// the plate's foot (px down the screen): over the highest of the rim and the ship circle (`g`: RimGeo's)
float PlateFoot(const reticleview::Geometry& g, float H) { return std::min(g.crownY, g.hubY - g.hubR) - kArch.lift * H; }
// ... how far it reaches to each side of the crown along its own circle, sized for "100%" a side (it does not move with the
// values)
PlateEnds PlateEndsOf(Painter& p, const reticleview::Geometry& g, float H)
{
    const ArcAs arc(p, g.cx, g.cy); // (its words' own measure: Plate)
    const float px = kArch.text * H, mid = kArch.mid * H, gap = kArch.gapK * px;
    PlateEnds e;
    {
        VoiceAs vo(p, kWide); // (the voice the values are drawn in: PlateWords)
        e.value = p.Width(L"100%", px);
    }
    e.left = mid + e.value + gap + p.Width(L"SHIELD", px) + kArch.end * H, e.right = mid + e.value + gap + p.Width(L"HULL", px) + kArch.end * H;
    e.down = mid + p.Width(L"SHIELDS DOWN", px) + kArch.downEnd * H;
    e.gone = mid + p.Width(L"SHIELDS DESTROYED", px) + kArch.downEnd * H;
    return e;
}
// the host's solve (FrameIn::archSolve; with the finish's look and FrameIn::archSolveAt: SolveFin above); none given, or one
// that fails: null (the arch not shown, said why)
const reticleview::Geometry* Geo(ElementOut& e, const FrameIn& in, float W, float H, Painter& p)
{
    const auto solve = in.archSolve;
    const bool fin = in.archFin && in.archSolveAt;
    Hash h;
    h.F(W).F(H).Bytes(&solve, sizeof solve).I(fin ? static_cast<int64_t>(ArchFinLookKey(*in.archFin)) : 0);
    // (its words' widths are their face's: a house's type makes the arch again)
    h.Bytes(p.LookOf().type, sizeof p.LookOf().type).F(p.Px(0));
    if (e.kindKey != h.h)
    {
        auto g = std::make_shared<ArchKept>();
        if (fin ? !SolveFin(in, p, W, H, g->g, g->atOne) : !solve || !solve(W, H, g->g))
            g->g.ok = false;
        else if (fin) // (the rim line's width is the finish's look's: ArchFinLook::rimPx)
            g->g.rimW = ArchRimLine(*in.archFin, H);
        if (g->g.ok)
            g->ends = PlateEndsOf(p, g->g, H);
        e.kindState = g, e.kindKey = h.h;
    }
    auto* k = static_cast<ArchKept*>(e.kindState.get());
    if (k)
        k->fin = in.archFin, k->edges = in.edges, k->wake.disHz = in.hud ? in.hud->disruptHz : 0.0f;
    if (!k || !k->g.ok)
        return nullptr;
    Dress(*k, in.dress);
    return &k->g;
}

// a band's cells: the left half from the crown out, then the right half from the crown out (a meter band's, or the inner
// meter's: its stations, its middle off the path, its width, its cells a side)
std::vector<std::vector<P>> BandCells(const std::vector<holo::Station>* st, float off, float width, int cells)
{
    std::vector<std::vector<P>> out;
    const float lo = off - width / 2, hi = off + width / 2;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < cells; ++i)
        {
            const size_t a = static_cast<size_t>(i) * reticleview::kPer;
            if (a + reticleview::kPer > st[side].size())
                break;
            std::vector<P> q;
            for (int j = 0; j < reticleview::kPer; ++j)
            {
                const holo::Station& s = st[side][a + static_cast<size_t>(j)];
                q.push_back({s.x + s.nx * lo, s.y + s.ny * lo});
            }
            for (int j = reticleview::kPer - 1; j >= 0; --j)
            {
                const holo::Station& s = st[side][a + static_cast<size_t>(j)];
                q.push_back({s.x + s.nx * hi, s.y + s.ny * hi});
            }
            // (a ring the painter's strips run round: one winding, whichever side it was solved on)
            float area = 0;
            for (size_t k = 0; k < q.size(); ++k)
                area += q[k].x * q[(k + 1) % q.size()].y - q[(k + 1) % q.size()].x * q[k].y;
            if (area < 0)
                std::reverse(q.begin(), q.end());
            out.push_back(q);
        }
    return out;
}
std::vector<std::vector<P>> BandCells(const reticleview::Band& b) { return BandCells(b.st, b.off, b.width, b.cells); }
// a band's middle line from its left end over the crown to its right end (its cells' stations, at most kMost a half): its
// part when its fact is unknown (the data-unknown stand-in, h2_standin.h kPartArc), kept out of the ship circle (its hub)
UnknownPart BandPart(const std::vector<holo::Station>* st, float off, float width, int cells, int fam, const char* label, const reticleview::Geometry& hub)
{
    constexpr size_t kMost = 24;
    UnknownPart g;
    g.kind = kPartArc, g.fam = fam, g.label = label, g.width = width;
    g.keepX = hub.hubX, g.keepY = hub.hubY, g.keepR = hub.hubR;
    for (int side = 0; side < 2; ++side)
    {
        const size_t n = std::min(st[side].size(), static_cast<size_t>(std::max(0, cells)) * reticleview::kPer);
        if (n < 2)
            continue;
        const size_t step = std::max<size_t>(1, (n + kMost - 1) / kMost);
        std::vector<P> half;
        for (size_t i = 0; i < n; i += step)
            half.push_back({st[side][i].x + st[side][i].nx * off, st[side][i].y + st[side][i].ny * off});
        const holo::Station& e = st[side][n - 1];
        if (half.size() < 2 || (n - 1) % step)
            half.push_back({e.x + e.nx * off, e.y + e.ny * off});
        if (side == 0) // (the left half from the crown out: reversed, its outer end first)
            g.path.assign(half.rbegin(), half.rend());
        else
            for (size_t i = 0; i < half.size(); ++i)
                if (i || g.path.empty() || fabsf(half[0].x - g.path.back().x) + fabsf(half[0].y - g.path.back().y) > 0.5f)
                    g.path.push_back(half[i]);
    }
    for (size_t i = 0; i < g.path.size(); ++i)
    {
        const P& q = g.path[i];
        g.x0 = i ? std::min(g.x0, q.x) : q.x, g.y0 = i ? std::min(g.y0, q.y) : q.y, g.x1 = i ? std::max(g.x1, q.x) : q.x, g.y1 = i ? std::max(g.y1, q.y) : q.y;
    }
    return g;
}

// ---- a house's cells (arch_dress.h Row): each cell's outline in its own frame - x along the arch at the band's middle
// radius, y across from the band's middle, + outward - sheared by the row's lean, cut where the ship circle crosses the
// band, laid round the arch's centre (reticle_view.cpp DressRow's outline, its geometry only: the colours stay the meter's,
// house.footprint.nofillrecolour). A lean by the distance from its pivot (a chevron) is cut there first: two convex parts.
// The cells in BandCells' order (the left half from the crown out, then the right).
using Poly = std::vector<P>;
Poly ClipHalf(const Poly& in, float nx, float ny, float c) // (the part where nx x + ny y <= c)
{
    Poly o;
    for (size_t i = 0, n = in.size(); i < n; ++i)
    {
        const P& p = in[i];
        const P& q = in[(i + 1) % n];
        const float dp = nx * p.x + ny * p.y - c, dq = nx * q.x + ny * q.y - c;
        if (dp <= 0)
            o.push_back(p);
        if ((dp < 0 && dq > 0) || (dp > 0 && dq < 0))
        {
            const float t = dp / (dp - dq);
            o.push_back({p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t});
        }
    }
    return o.size() >= 3 ? o : Poly();
}
// A simple outline's convex parts (the painter fills a part as a fan from its first point): itself, begun at a point whose
// fan is right, where it has one (no seams where parts would meet: the soft edges); else ear clipping, then each
// diagonal whose removal keeps the joined part convex taken out (Hertel-Mehlhorn: a "U" three parts). One that does not
// clip (a self-crossing outline): itself, as before.
std::vector<Poly> ConvexParts(const Poly& in)
{
    const size_t n = in.size();
    auto cross = [](const P& a, const P& b, const P& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    float area = 0;
    for (size_t i = 0; i < n; ++i)
        area += in[i].x * in[(i + 1) % n].y - in[(i + 1) % n].x * in[i].y;
    const float sg = area >= 0 ? 1.0f : -1.0f, eps = 1e-3f;
    auto convex = [&](const std::vector<size_t>& q) {
        for (size_t i = 0, m = q.size(); i < m; ++i)
            if (cross(in[q[i]], in[q[(i + 1) % m]], in[q[(i + 2) % m]]) * sg < -eps)
                return false;
        return true;
    };
    std::vector<size_t> idx(n);
    for (size_t i = 0; i < n; ++i)
        idx[i] = i;
    // Whole when its fan from one of its points is right (every triangle turning the outline's way), that point first: no
    // seams where parts would meet (each part's edge is soft: Corsairs' claws, bent in 4 degrees, showed them).
    for (size_t s = 0; s < n; ++s)
    {
        bool fan = true;
        for (size_t i = 1; fan && i + 1 < n; ++i)
            fan = cross(in[s], in[(s + i) % n], in[(s + i + 1) % n]) * sg >= -eps;
        if (!fan && n >= 4)
            continue;
        Poly o = in;
        std::rotate(o.begin(), o.begin() + static_cast<std::ptrdiff_t>(s), o.end());
        return {o};
    }
    std::vector<std::vector<size_t>> polys;
    while (idx.size() > 3)
    {
        bool cut = false;
        for (size_t k = 0, m = idx.size(); k < m && !cut; ++k)
        {
            const size_t a = idx[(k + m - 1) % m], b = idx[k], c = idx[(k + 1) % m];
            if (cross(in[a], in[b], in[c]) * sg <= eps) // (a reflex or flat corner: no ear)
                continue;
            bool inside = false;
            for (size_t j : idx)
                inside = inside || (j != a && j != b && j != c && cross(in[a], in[b], in[j]) * sg > eps && cross(in[b], in[c], in[j]) * sg > eps &&
                                    cross(in[c], in[a], in[j]) * sg > eps);
            if (inside)
                continue;
            polys.push_back({a, b, c});
            idx.erase(idx.begin() + static_cast<std::ptrdiff_t>(k));
            cut = true;
        }
        if (!cut)
            return {in};
    }
    polys.push_back(idx);
    for (bool merged = true; merged;)
    {
        merged = false;
        for (size_t i = 0; !merged && i < polys.size(); ++i)
            for (size_t j = i + 1; !merged && j < polys.size(); ++j)
            {
                const std::vector<size_t>&A = polys[i], &B = polys[j];
                for (size_t ea = 0; !merged && ea < A.size(); ++ea) // (!merged first: B is gone once joined)
                {
                    const size_t u = A[ea], v = A[(ea + 1) % A.size()];
                    for (size_t eb = 0; !merged && eb < B.size(); ++eb)
                    {
                        if (B[eb] != v || B[(eb + 1) % B.size()] != u)
                            continue;
                        std::vector<size_t> j2; // (A from v round to u, then B past u up to before v)
                        for (size_t s = 0; s < A.size(); ++s)
                            j2.push_back(A[(ea + 1 + s) % A.size()]);
                        for (size_t s = 2; s < B.size(); ++s)
                            j2.push_back(B[(eb + s) % B.size()]);
                        if (convex(j2))
                        {
                            polys[i] = j2, polys.erase(polys.begin() + static_cast<std::ptrdiff_t>(j));
                            merged = true;
                        }
                    }
                }
            }
    }
    std::vector<Poly> out;
    for (const std::vector<size_t>& q : polys)
    {
        Poly p;
        for (size_t i : q)
            p.push_back(in[i]);
        out.push_back(p);
    }
    return out;
}

std::vector<CellShape> DressCells(const reticleview::Band& own, const reticleview::Band& shieldBand, const archdress::Row& r, float H)
{
    std::vector<CellShape> out;
    const holo::EdgeBand& e = own.edge;
    const holo::EdgeBand& f = r.align ? shieldBand.edge : e;
    const float rMid = (e.rIn + e.rOut) / 2, hw = (e.rOut - e.rIn) / 2, bandOff = rMid - e.R;
    if (r.shapes.empty() || own.cells <= 0 || hw <= 0.5f || f.step <= 0)
        return out;
    const float s1080 = H / 1080, pitch = f.step * rMid;
    // (the cut between cells: the row's own, as the old builder drew it; cells "locked together with a hairline"
    // (house.OR.row) share ONE hairline - the lit cell's rim (CellRim) on the crown's side, its neighbour's edge left to
    // it (CellShape::rimK, below) - not a rim each side of a cut)
    const float gs = r.gapPx >= 0 ? std::max(0.0f, std::min(1.0f, 1 - r.gapPx * s1080 / std::max(1.0f, pitch))) : 1 - f.gap;
    const float pivot = r.pivotPx * s1080 + (r.pivotBand ? bandOff + r.pivotV * hw : 0.0f);
    auto shear = [&](Poly p) {
        if (r.lean != 0)
            for (P& q : p)
            {
                const float d = q.y + bandOff - pivot;
                q.x += r.lean * (r.leanAbs ? fabsf(d) : d);
            }
        return p;
    };
    for (int side = 0; side < 2; ++side)
    {
        const float sg = side ? 1.0f : -1.0f;
        for (int i = 0; i < own.cells; ++i)
        {
            CellShape cs;
            if (i < r.from)
            {
                out.push_back(cs);
                continue;
            }
            const size_t si = static_cast<size_t>(i) % r.shapes.size();
            const bool flip = si < r.mirror.size() && r.mirror[si] && (i & 1);
            const std::vector<float>& pts = r.shapes[si];
            const float thc = f.start + (i + 0.5f) * f.step;
            const float deg = thc * 57.2957795f;
            float grow = 0;
            if (r.growPx > 0)
            {
                const float t = std::max(0.0f, std::min(1.0f, (deg - r.growFromDeg) / std::max(0.1f, r.growDeg)));
                grow = t * t * (3 - 2 * t);
            }
            const float vk = std::max(0.05f, r.vScale0 + r.vScaleStep * i), vTop = r.vMax + r.growPx * s1080 * grow / hw;
            Poly u;
            for (size_t j = 0; j + 1 < pts.size(); j += 2)
                u.push_back({(flip ? -pts[j] : pts[j]) * pitch * gs, std::min(vTop, std::max(r.vMin, pts[j + 1] * vk)) * hw});
            auto lay = [&](const Poly& p) {
                Poly o;
                for (const P& q : p)
                {
                    const float rr = rMid + q.y, th = thc + q.x / std::max(1.0f, rMid);
                    o.push_back({e.cx + sg * rr * sinf(th), e.cy - rr * cosf(th)});
                }
                return o;
            };
            cs.outline = lay(shear(u)); // (one that meets the ship circle runs on under it: the painter's hole cuts it, HubHole)
            if (cs.outline.size() < 3)
            {
                out.push_back(CellShape());
                continue;
            }
            cs.slot = thc, cs.pitch = pitch, cs.pivotR = e.R + pivot, cs.bandR = rMid, cs.bandHalf = hw;
            // the material marks: in the cell's frame as its outline, the same lean, mirror and v scale
            for (const archdress::Mark& mk : r.marks)
                cs.marks.push_back({lay(shear(archdress::MarkAt<P>(mk, flip, pitch, gs, vk, hw))), mk.rgb, mk.alpha, mk.unlit});
            if (r.lean != 0 && r.leanAbs) // (cut at the pivot: each half sheared one way, convex)
            {
                const float c0 = pivot - bandOff;
                for (const Poly& half : {ClipHalf(u, 0, 1, c0), ClipHalf(u, 0, -1, -c0)})
                    if (!half.empty())
                    {
                        const Poly q = shear(half);
                        if (q.size() >= 3)
                            cs.parts.push_back(lay(q));
                    }
            }
            else // (a concave outline - Rheinland's lugged "U" - in convex parts, cut in the cell's flat frame; a convex one whole)
                for (const Poly& q : ConvexParts(shear(u)))
                    cs.parts.push_back(lay(q));
            out.push_back(cs);
        }
    }
    // cells locked together (an edge of the outer cell within two rims of its crown-side neighbour, both its ends): that
    // edge's rim left to the neighbour - one hairline between them, as personas_r4's Order row (the meter lights from the
    // crown out: the crown-side cell is lit whenever the outer one is)
    const float locked = std::max(1.0f, 2 * r.rimPx * s1080); // (not `near`: a Windows header's macro)
    auto dist = [](const P& p, const Poly& q) {
        float d = 1e30f;
        for (size_t i = 0, n = q.size(); i < n; ++i)
        {
            const P& a = q[i];
            const P& b = q[(i + 1) % n];
            const float ex = b.x - a.x, ey = b.y - a.y, l2 = ex * ex + ey * ey;
            const float t = l2 > 0 ? std::max(0.0f, std::min(1.0f, ((p.x - a.x) * ex + (p.y - a.y) * ey) / l2)) : 0.0f;
            d = std::min(d, hypotf(p.x - a.x - t * ex, p.y - a.y - t * ey));
        }
        return d;
    };
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i + 1 < own.cells; ++i)
        {
            const size_t ia = static_cast<size_t>(side * own.cells + i), ib = ia + 1;
            if (ib >= out.size() || out[ia].outline.size() < 3 || out[ib].outline.size() < 3)
                continue;
            CellShape& b = out[ib];
            const size_t n = b.outline.size();
            for (size_t j = 0; j < n; ++j)
                if (dist(b.outline[j], out[ia].outline) <= locked && dist(b.outline[(j + 1) % n], out[ia].outline) <= locked)
                {
                    if (b.rimK.empty())
                        b.rimK.assign(n, 1.0f);
                    b.rimK[j] = 0;
                }
        }
    return out;
}

// ---- a band's pattern (the patterns plan's slice 2, at rest; h2_pattern.h, Painter's CellPattern): the flown ship's
// equipment picture for the band (FrameIn::patterns, its meter resolved), laid in the house's form at the HoloHUD's light
// (h2_pattern.h BandMotif; FrameIn::patternMotif in its place), rasterised once into the atlas at the cells' own size: the
// band's frame from its cells (their radii and their length along, the medians: a cell cut by the ship circle or the
// screen's edge does not size it). False: none handed, the meter's chain broke or the cells too small - the band plain,
// said in `said` (a fallback) or nothing (none handed)
// (its motif, its one tile and its colours: h2_barlook.h's, every bar's)
// (a meter's cells' frame on their circle: CellPattern's centre, its radii and a cell's length along - the medians, so a cell
// cut by the ship circle or the screen's edge does not size it - and the angles from the crown's line of their inner and
// outer ends; false: no cells)
bool CellsFrame(const std::vector<CellShape>& cells, float cx, float cy, CellPattern& out)
{
    std::vector<float> r0, r1, len;
    float lo = 1e9f, hi = -1e9f;
    for (const CellShape& s : cells)
    {
        if (s.outline.size() < 3)
            continue;
        float a0 = 1e9f, a1 = -1e9f, q0 = 1e9f, q1 = -1e9f;
        for (const P& q : s.outline)
        {
            const float a = fabsf(atan2f(q.x - cx, cy - q.y)), r = hypotf(q.x - cx, q.y - cy);
            a0 = std::min(a0, a), a1 = std::max(a1, a), q0 = std::min(q0, r), q1 = std::max(q1, r);
        }
        r0.push_back(q0), r1.push_back(q1), len.push_back((a1 - a0) * (q0 + q1) / 2);
        lo = std::min(lo, a0), hi = std::max(hi, a1);
    }
    if (len.empty())
        return false;
    auto median = [](std::vector<float> v) {
        std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2), v.end());
        return v[v.size() / 2];
    };
    out.cx = cx, out.cy = cy, out.rIn = median(r0), out.rOut = median(r1), out.len = median(len), out.a0 = lo, out.a1 = hi;
    return true;
}

// The house's copies of a compact traced picture (archdress::Motif::copies: personas_r4's two rings a shield cell, one oval
// a hull cell, sized by EACH cell's height - arch2.py pattern, R = 0.62 hh): one tile of a part per cell number (the left
// half's cell from the crown out, the right half's where the left has none; both halves take the same part), each part
// the cells' length and a quarter of it each side, so the copies' reach past a cell's ends (a leaning chevron's) is its
// own, not the next part's; the copies laid by that cell's own radial extent (PatternTile's CellAt); the tile's rows the
// cells' whole extent. The painter picks a cell's part by its middle angle (CellPattern::along, a0 / a1 set so each cell's
// middle falls in its part's middle). A tile wider than the atlas takes (a 4K screen's shield row) is drawn with fewer
// texels a part, the same shapes. False (the caller's one tile): fewer than two cell numbers, the picture not drawn as
// compact shapes, or no part width that fits.
bool CopiesPattern(Ctx& c, const reticlelook::Tile& tile, const archdress::Motif& m, const std::vector<float>& mk, const std::vector<CellShape>& cells, float cx,
                   float cy, int w, const archdress::Row* dr, CellPattern& out, std::string& drawn)
{
    const size_t n = cells.size() / 2;
    if (n < 2)
        return false;
    // (the parts at screen size where the tile and its knock-out fit the atlas' width (Atlas::PatternPlace), else drawn
    // smaller - a 4K screen's shield row: tw texels a part for pw px, the painter's coordinates are shares of a part)
    const int pw = w + 2 * ((w + 3) / 4);
    auto fits = [&](int t) {
        const int all = t * static_cast<int>(n);
        return all <= 512 || 2 * (all + 2 * (static_cast<int>(ceilf(Atlas::kPatternMargin * t)) + 1)) <= Atlas::kW;
    };
    int tw = pw;
    while (tw > 8 && !fits(tw))
        --tw;
    if (!fits(tw))
        return false;
    const float q = static_cast<float>(tw) / static_cast<float>(pw);
    const int W = tw * static_cast<int>(n);
    struct Part
    {
        bool ok = false;
        float tc = 0, r0 = 0, r1 = 0, ts = 0; // (ts: the middle angle, signed by its side)
        const CellShape* s = nullptr;
    };
    std::vector<Part> parts(n);
    float rIn = 1e9f, rOut = -1e9f;
    int first = -1, last = -1;
    for (size_t i = 0; i < n; ++i)
    {
        const CellShape& cs = cells[i].outline.size() >= 3 ? cells[i] : cells[n + i];
        const std::vector<P>& o = cs.outline;
        if (o.size() < 3)
            continue;
        Part& p = parts[i];
        p.s = &cs;
        float lo = 1e9f, hi = -1e9f;
        p.r0 = 1e9f, p.r1 = -1e9f;
        for (const P& q : o)
        {
            const float s = atan2f(q.x - cx, cy - q.y), r = hypotf(q.x - cx, q.y - cy); // (Painter::PatFrameOf's angle)
            lo = std::min(lo, s), hi = std::max(hi, s), p.r0 = std::min(p.r0, r), p.r1 = std::max(p.r1, r);
        }
        p.ok = true, p.ts = (lo + hi) / 2, p.tc = fabsf(p.ts);
        rIn = std::min(rIn, p.r0), rOut = std::max(rOut, p.r1);
        first = first < 0 ? static_cast<int>(i) : first, last = static_cast<int>(i);
    }
    if (first < 0 || last <= first || !(parts[static_cast<size_t>(last)].tc > parts[static_cast<size_t>(first)].tc))
        return false;
    const int h = static_cast<int>(ceilf((rOut - rIn) * q));
    if (h < 3 || h > 512)
        return false;
    const float d = (parts[static_cast<size_t>(last)].tc - parts[static_cast<size_t>(first)].tc) / static_cast<float>(last - first);
    const float scale = c.H / 1080 * q, inset = std::max(1.0f, c.H / 1080) * q, len = out.len;
    const float lean = dr ? dr->lean : 0.0f;
    const bool leanAbs = dr && dr->leanAbs;
    // (each part's frame: CellAt - the copies in the cell's own leaning frame, its slot's middle where it is)
    std::vector<CellAt> fr(n);
    for (size_t i = 0; i < n; ++i)
        if (parts[i].ok)
        {
            const CellShape& s = *parts[i].s;
            CellAt& f = fr[i];
            f.len = (s.pitch > 0 ? s.pitch : len) * q, f.mid = (rOut - (parts[i].r0 + parts[i].r1) / 2) * q, f.half = (parts[i].r1 - parts[i].r0) / 2 * q;
            f.r0 = rOut * q, f.slot = s.pitch > 0 ? s.slot - parts[i].tc : 0.0f, f.lean = s.pitch > 0 ? lean : 0.0f, f.pivotR = s.pivotR * q, f.leanAbs = leanAbs;
            if (m.warp && s.bandHalf > 0) // (warped: the cell's silhouette in the tile's texels, as Painter::PatUvAt maps it)
            {
                const float sn = sinf(parts[i].ts), cs = cosf(parts[i].ts), sg = parts[i].ts < 0 ? -1.0f : 1.0f;
                for (const P& o : s.outline)
                {
                    const float dx = o.x - cx, dy = o.y - cy;
                    f.outline.push_back(tw / 2.0f + sg * (dx * cs + dy * sn) * q), f.outline.push_back((rOut - (dx * sn - dy * cs)) * q);
                }
                f.bandMid = (rOut - s.bandR) * q, f.bandHalf = s.bandHalf * q;
            }
        }
    Hash k;
    k.I(31).I(W).I(h).I(tw).F(scale).F(inset).Bytes(tile.key.data(), tile.key.size()).I(tile.w).I(tile.h);
    k.Bytes(mk.data(), mk.size() * sizeof(float));
    const bool raster = RasterOn(m);
    for (size_t i = 0; i < n; ++i) // (each part's own frame, as the tile lays it: rows from rOut)
    {
        k.I(parts[i].ok ? 1 : 0).F(fr[i].len).F(fr[i].mid).F(fr[i].half).F(fr[i].slot).F(fr[i].lean).F(fr[i].pivotR - rOut).I(fr[i].leanAbs ? 1 : 0);
        if (raster) // (the raster upright on the screen at the part's own angle)
            k.F(parts[i].tc);
        if (!fr[i].outline.empty()) // (warped: the silhouette it is warped into)
        {
            k.F(fr[i].bandMid).F(fr[i].bandHalf);
            k.Bytes(fr[i].outline.data(), fr[i].outline.size() * sizeof(float));
        }
    }
    Atlas& at = c.p.AtlasOf();
    if (!at.PatternUv(k.h, out.uv, out.knock))
    {
        // (a picture that does not draw as copies: known from its smallest part's layout, before a texel - each making of the
        // arch drew one part to find out, 0.7 ms)
        size_t least = static_cast<size_t>(first);
        for (size_t i = 0; i < n; ++i)
            least = parts[i].ok && fr[i].half < fr[least].half ? i : least;
        if (!tile.trace.done || tile.trace.kind == "material" || CopyLay(tile.trace, m, fr[least], scale).drawn != "shapes")
            return false;
        std::vector<Atlas::PatternFace> face(1);
        face[0].cov.assign(static_cast<size_t>(W) * h, 0.0f);
        bool rastered = false;
        for (size_t i = 0; i < n; ++i)
        {
            if (!parts[i].ok)
                continue;
            std::string said;
            std::vector<float> one = PatternTile(tile, m, tw, h, inset, scale, said, &fr[i]);
            if (said.find("the house's copies") == std::string::npos)
                return false;
            drawn = said;
            patterndetail::HoldCover(one, AreaOf(parts[i].s->outline) * q * q);
            const std::vector<float> lift = raster ? PatternRaster(m, tw, h, c.H / 1080, q, parts[i].tc, true) : std::vector<float>();
            for (size_t j = 0; j < lift.size() && lift.size() == one.size(); ++j) // (the dots' light in the copy, over its shapes)
                one[j] = 1 - (1 - one[j]) * (1 - lift[j]);
            if (!lift.empty())
                rastered = true;
            for (int y = 0; y < h; ++y)
                std::copy_n(one.data() + static_cast<size_t>(y) * tw, tw, face[0].cov.data() + static_cast<size_t>(y) * W + i * static_cast<size_t>(tw));
            const std::vector<float> dk = raster ? PatternRaster(m, tw, h, c.H / 1080, q, parts[i].tc) : std::vector<float>();
            if (dk.empty())
                continue;
            face[0].dark.resize(face[0].cov.size(), 0.0f), rastered = true;
            for (int y = 0; y < h; ++y)
                std::copy_n(dk.data() + static_cast<size_t>(y) * tw, tw, face[0].dark.data() + static_cast<size_t>(y) * W + i * static_cast<size_t>(tw));
        }
        if (rastered)
            drawn += ", its raster upright on the screen";
        if (!at.PatternPlace(k.h, W, h, face, 0, m.clear, tw, out.uv, out.knock))
            return false;
    }
    out.tile = k.h, out.turn = std::min(tw, static_cast<int>(lroundf(len * q))), out.rIn = rOut - static_cast<float>(h) / q, out.rOut = rOut, out.len = static_cast<float>(tw) / q, out.along = static_cast<int>(n);
    out.a0 = parts[static_cast<size_t>(first)].tc - (first + 0.5f) * d, out.a1 = out.a0 + d * static_cast<float>(n);
    drawn += ", " + std::to_string(n) + " cells' parts" + (tw < pw ? ", drawn at " + std::to_string(tw) + " of " + std::to_string(pw) + " px a part" : "");
    return true;
}

bool BandPattern(Ctx& c, int band, const archdress::Row* dr, const std::vector<CellShape>& cells, float cx, float cy, CellPattern& out, std::string& said)
{
    if (!c.in.patterns)
        return false;
    const PatternIn& pi = c.in.patterns->meter[band ? kPatHull : kPatShield];
    const char* name = band ? "hull" : "shield";
    if (!pi.ok)
        return said = std::string("the ") + name + "'s pattern: FALLBACK " + (pi.fallback ? pi.fallback : "plain") + " (" + pi.why + ")", false;
    if (!CellsFrame(cells, cx, cy, out))
        return said = std::string("the ") + name + "'s pattern: no cells", false;
    const int w = static_cast<int>(ceilf(out.len)), h = static_cast<int>(ceilf(out.rOut - out.rIn));
    if (w < 3 || h < 3 || w > 512 || h > 512)
        return said = std::string("the ") + name + "'s pattern: its cells " + std::to_string(w) + " x " + std::to_string(h) + " px (none drawn)", false;
    const archdress::Motif m = MotifOfBand(c, band, dr, pi.tile.tex);
    const std::vector<float> mk = PatternMotifKey(m);
    std::string drawn = "kept";
    if (!(m.copies > 0 && m.trace && CopiesPattern(c, pi.tile, m, mk, cells, cx, cy, w, dr, out, drawn)))
    {
        out.fit = true;
        float area = 1; // (the fullest cell's, in the tile's texels: each cell shows the tile at its own height)
        for (const CellShape& s : cells)
        {
            float r0 = 1e9f, r1 = -1e9f;
            for (const P& q : s.outline)
                r0 = std::min(r0, hypotf(q.x - cx, q.y - cy)), r1 = std::max(r1, hypotf(q.x - cx, q.y - cy));
            if (r1 > r0)
                area = std::max(area, AreaOf(s.outline) * static_cast<float>(h * h) / ((r1 - r0) * (r1 - r0)));
        }
        if (!CellTile(c, pi, m, mk, w, h, area, nullptr, out, drawn))
            return said = std::string("the ") + name + "'s pattern: no room in the atlas", false;
    }
    said = CellInk(pi, m, name, w, h, drawn, out);
    return true;
}

// a meter's pattern where its motion has brought it (h2_pattern.h PatternFlow; 0 the shield, 1 the hull, 2 the throttle); `made`:
// with the chrome, whose pattern `pat` is (null: none)
void SlidePattern(Ctx& c, int meter, bool made, const CellPattern* pat)
{
    ArchKept* kp = KeptOf(c.e);
    if (!kp)
        return;
    if (made)
        kp->flowTile[meter] = pat ? pat->tile : 0, kp->flowTurn[meter] = pat ? pat->turn : 0;
    if (kp->flowTile[meter])
        c.p.AtlasOf().PatternSlide(kp->flowTile[meter], static_cast<int>(lroundf(kp->flow.at[meter] * static_cast<float>(kp->flowTurn[meter]))), kp->flowTurn[meter]);
}

// a band's cells as drawn (ArchKept::Dressed): the house's where it dresses the band (`dressed`: it does), else the band's own
const std::vector<CellShape>& CellsOf(const Ctx& c, int band, bool* dressed = nullptr)
{
    const ArchKept::Dressed& d = KeptOf(c.e)->dressed;
    if (dressed)
        *dressed = d.house[band];
    return d.cells[band];
}
// the ship circle as the hole every cell of the arch ends on, under its rim's line (`px` wide: the cut half way out in it):
// no outline, fill or glow of a cell inside it, no line closing a cell along it (his word, 10 Dec)
Painter::Hole HubHole(const reticleview::Geometry& g, float px) { return {g.hubX, g.hubY, g.hubR + px / 4}; }
// the side the plain cells of a band beside the shield's and hull's send their light to (CellPattern::side): away from those
// two, so it does not wash their colour out - inward (`in`: the throttle's, the energy band's inside) or outward
CellRim LightSide(const reticleview::Geometry& g, const std::vector<std::vector<P>>& cells, bool in)
{
    CellRim k;
    k.cx = g.cx, k.cy = g.cy, k.lightIn = in;
    for (const std::vector<P>& q : cells)
        for (const P& p : q)
        {
            const float r = hypotf(p.x - k.cx, p.y - k.cy);
            k.rIn = k.rIn > 0 ? std::min(k.rIn, r) : r, k.rOut = std::max(k.rOut, r);
        }
    return k;
}
// HUD 2's own lit cells (no dress): the approved base's colours (r10 PX4_rest_1920.png, measured at 1920 x 1080) in the light
// they always had (OW 1692: "keep much of the glow while also getting closer to originally approved colors") - a deep body in
// fine lines, its light round it and over its neighbours in the same hue, white only in the line along the band's two rims and
// in the equipment's own pattern
CellRim BaseCell(int band)
{
    CellRim k;
    k.px = 1.5f, k.white = band ? 0.80f : 0.45f, k.alpha = band ? 0.72f : 0.66f; // (added over the body's own light)
    k.shadeIn = k.shadeOut = 1, k.bodyRgb = band ? 0x981C1C : 0x3F6EDC;
    k.rows = true, k.lightRgb = band ? 0xFF201C : 0x2E68FF, k.lightIn = band == 1;
    return k;
}

// the shield effect's own picture for the break's thrown pictures (reticle_view.cpp PicOut and TileShare, proto86 19m: one
// tile over each picture's whole length): its texels' light (the brightest channel x alpha, of the brightest texel), row 0
// the picture's outer edge; `k` the light over the plain stand-in's (RimWakeLook picLight / the picture's lit share, at
// most 1, over picLight). False: an empty or oversized picture - the plain stand-in draws
bool BurstPicture(const reticlelook::Tile& t, std::vector<float>& cov, float& k)
{
    if (t.w < 2 || t.h < 2 || t.w > 512 || t.h > 512 || t.argb.size() != static_cast<size_t>(t.w) * static_cast<size_t>(t.h))
        return false;
    cov.assign(t.argb.size(), 0.0f);
    float top = 0;
    double sum = 0;
    for (size_t j = 0; j < t.argb.size(); ++j)
    {
        const uint32_t p = t.argb[j];
        cov[j] = static_cast<float>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF)) * (p >> 24)) / (255.0f * 255.0f);
        top = std::max(top, cov[j]), sum += cov[j];
    }
    if (!(top > 0.004f))
        return false;
    for (float& v : cov)
        v /= top;
    const float share = static_cast<float>(sum / static_cast<double>(cov.size())) / top, light = std::max(0.01f, kRimWake.picLight);
    k = std::min(1.0f, light / std::max(1e-3f, share)) / light;
    return true;
}
// a burst's thrown picture with its echoes as one sheet (h2_archsheet.h Thrown): `brk` the break's on the shield band, the
// shield effect's picture over each copy where one is handed; made once (with the chrome: no texel made in a fight) and
// found again after. Null: no room in the atlas (nothing thrown, said by the chrome)
const ArchKept::ThrownKept* ThrownOf(Ctx& c, ArchKept& kp, bool brk, int echoes, int box[4])
{
    const PatternIn* pS = brk && c.in.patterns && c.in.patterns->meter[kPatShield].ok ? &c.in.patterns->meter[kPatShield] : nullptr;
    ArchKept::ThrownKept& t = kp.thrown[brk ? 2 : echoes - 2];
    t.shape.echoes = echoes, t.shape.out = brk, t.shape.step = brk ? reticleview::BurstArcStep() : 0.0f;
    Hash h;
    h.I(0x7480).I(brk).I(echoes).F(t.shape.step);
    if (pS)
        h.Bytes(pS->tile.key.data(), pS->tile.key.size()).I(pS->tile.w).I(pS->tile.h);
    Atlas& at = c.p.AtlasOf();
    if (t.key == h.h && at.SheetAt(h.h, box))
        return &t;
    std::vector<float> light;
    ThrownPic pic;
    float k = 1;
    if (pS && BurstPicture(pS->tile, light, k))
        pic.light = &light, pic.w = pS->tile.w, pic.h = pS->tile.h;
    // (the picture's own texels under its first copy, the sheet the copies' whole reach, no more than it covers on screen -
    // a quarter of H at its largest; the plain soft shape needs few)
    const int most = std::min(512, static_cast<int>(c.H / 4));
    const int w = pic.light ? std::min(most, static_cast<int>(ceilf(pic.w * t.shape.Grow()))) : 64;
    const int hh = pic.light ? std::min(most, static_cast<int>(ceilf(pic.h * (t.shape.Top() - t.shape.Bottom()) / 2))) : 64;
    if (!at.SheetPlace(h.h, w, hh, t.shape.Sheet(w, hh, pic), box))
        return nullptr;
    t.key = h.h, t.light = t.shape.Most() * k, t.pic = pic.light ? k : 0.0f;
    return &t;
}
// the shield's cells for the break as sheets round the arch's centre (h2_archsheet.h ArcBake): their bodies, their rims for
// the catch and for the failed shield (kRimWake.catchRim, downRim), and a lost cell's grain - the shield's pattern's copy, the bodies where none is handed; made with
// the chrome (whose key holds all they are made of). False: no room in the atlas
bool CellSheets(Ctx& c, ArchKept& kp, const reticleview::Geometry& g)
{
    const std::vector<CellShape>& cells = CellsOf(c, 0);
    kp.cells.key = 0;
    if (cells.empty())
        return true;
    const float rimW[2] = {std::max(1.0f, kRimWake.catchRim * c.H), std::max(1.0f, kRimWake.downRim * c.H)};
    CellPattern grain;
    std::string said;
    kp.cells.grain = BandPattern(c, 0, c.in.dress ? c.in.dress->RowOf(0) : nullptr, cells, g.shield.edge.cx, g.shield.edge.cy, grain, said);
    grain.lit = 0xFFFFFFFFu, grain.unlit = 0;
    const ArcBox b = ArcBoxOf(cells, g.cx, g.cy, std::max(2.0f, c.u)); // (past the rims' blur)
    Atlas& at = c.p.AtlasOf();
    Hash h;
    h.I(0xCA7C).F(rimW[0]).F(rimW[1]).F(c.u).F(b.t0).F(b.t1).F(b.r0).F(b.r1).I(kp.cells.grain);
    for (const CellShape& s : cells)
        for (const P& p : s.outline)
            h.F(p.x).F(p.y);
    if (kp.cells.grain)
        h.F(grain.uv[0]).F(roundf(grain.uv[1] * at.Height()));
    const float len = (b.t1 - b.t0) * (b.r0 + b.r1) / 2;
    for (int i = 0; i < (kp.cells.grain ? kCellSheets : kCellGrain); ++i)
    {
        // (a texel a pixel; a rim two: its line is 2 px thin, and sampled between single texels it lost its white)
        const float fine = i == kCellRims || i == kCellDownRims ? 2.0f : 1.0f;
        const int w = std::min(Atlas::kW, static_cast<int>(ceilf(len * fine))), hh = static_cast<int>(ceilf((b.r1 - b.r0) * fine));
        int box[4];
        if (at.SheetAt(h.h + i, box))
            continue;
        Lists drawn;
        Painter q = c.p.With(drawn);
        PatternAs pa(q, &grain);
        for (const CellShape& s : cells)
            if (i == kCellGrain)
                q.PatternOver(s.parts, s.outline, drawn.v[kLCells], 1);
            else if (i == kCellBodies)
                for (const std::vector<P>& part : s.parts)
                    q.Fill(part, kFamFrame, 0, 1, drawn.v[kLCells]);
            else if (const float w1 = rimW[i == kCellDownRims]; s.outline.size() >= 3)
                q.SoftLine(InsideRing(s.outline), -w1 / 2, w1, kFamFrame, 0, 1, drawn.v[kLCells]);
        if (!at.SheetPlace(h.h + i, w, hh, ArcBake(drawn.v[kLCells], at.Texels(), Atlas::kW, at.Height(), b, w, hh), box))
            return false;
    }
    kp.cells.key = h.h, kp.cells.box = b;
    return true;
}
// the shield's cells from one of their sheets (CellSheets) at the light `a`: those `part` (CellsBox) covers
void CellsLit(Painter& q, const ArchKept& kp, CellSheet sheet, int fam, float a, std::vector<V>& into, const ArcBox& part)
{
    const ArcBox& b = kp.cells.box;
    const float mid = (b.t0 + b.t1) / 2, half = (b.t1 - b.t0) / 2, from = std::max(-1.0f, (part.t0 - mid) / half), to = std::min(1.0f, (part.t1 - mid) / half);
    const size_t at = into.size();
    int box[4];
    if (to > from && q.AtlasOf().SheetAt(kp.cells.key + sheet, box))
        ArcSheet(q, box, b.cx, b.cy, mid, 0, half, b.r0, b.r1, fam, a, into, kOffSoft, from, to);
    q.CutHole(into, at);
}

// ---- the throttle meter's pattern (the patterns plan's slice 3; h2_pattern.h EngineFaces): the engine's looks in the
// throttle's cells by the same CellPattern - each face (the throttle's flame, the cruise charge, cruise, the afterburner)
// its picture laid as a band's (the throttle's values: FrameIn::patternMotif[2], else BaseMotif(2)) and coloured by its
// state's ramp along each cell (its head on the crown's side), the lit body in the ramp's colour through the knock-out (the
// throttle's lit cells are white light: a colour ADDED on them is lost), all kept in one atlas box, the face of the engine's state shown (EngineFaceOf; a state change writes the box's texels again, no
// vertex sent: c.e.patternBox, KeysArch's live key). The copies are white x the values' strength: the colour is the
// texels'. False: none handed, nothing resolved for any face, the cells too small - plain, said as BandPattern says
bool EnginePattern(Ctx& c, const std::vector<CellShape>& cells, float cx, float cy, CellPattern& out, std::string& said)
{
    if (!c.in.patterns)
        return false;
    EngineFaceIn f[kFaces];
    EngineFaces(*c.in.patterns, f);
    if (!f[kFaceThrottle].from && !f[kFaceCharge].from && !f[kFaceCruise].from && !f[kFaceBurn].from)
    {
        const PatternIn &fl = c.in.patterns->meter[kPatFlame], &en = c.in.patterns->meter[kPatEngine];
        return said = std::string("the engine's pattern: FALLBACK ") + (fl.fallback ? fl.fallback : "plain") + " (flame: " + (fl.ok ? "dark" : fl.why) +
                      "; cruise: " + (en.ok ? "dark" : en.why) + ")",
               false;
    }
    if (!CellsFrame(cells, cx, cy, out))
        return said = "the engine's pattern: no cells", false;
    const int w = static_cast<int>(ceilf(out.len)), h = static_cast<int>(ceilf(out.rOut - out.rIn));
    if (w < 3 || h < 3 || w > 512 || h > 512)
        return said = "the engine's pattern: its cells " + std::to_string(w) + " x " + std::to_string(h) + " px (none drawn)", false;
    const reticlelook::Tile* first = nullptr;
    for (const EngineFaceIn& x : f)
        first = first ? first : x.tile;
    const archdress::Motif m = c.in.patternMotif[2] ? *c.in.patternMotif[2] : BaseMotif(2, first ? first->tex : std::string());
    const float scale = c.H / 1080, inset = std::max(1.0f, scale), white = std::max(0.0f, std::min(1.0f, m.white));
    const int shown = EngineFaceOf(c.m.own);
    Hash k;
    k.I(w).I(h).F(scale).F(inset).I(7);
    for (const EngineFaceIn& x : f)
    {
        k.I(x.from ? 1 : 0);
        if (x.from)
            k.Bytes(x.tile->key.data(), x.tile->key.size()).I(x.tile->w).I(x.tile->h).Bytes(x.st->ramp, sizeof x.st->ramp);
    }
    const std::vector<float> mk = PatternMotifKey(m);
    k.Bytes(mk.data(), mk.size() * sizeof(float));
    std::string drawn = "kept";
    Atlas& at = c.p.AtlasOf();
    if (at.PatternUv(k.h, out.uv, out.knock))
        at.PatternShow(k.h, shown);
    else
    {
        std::vector<Atlas::PatternFace> faces(kFaces);
        std::vector<float> one;
        const reticlelook::Tile* laid = nullptr; // (a picture rasterised once for the faces that share it)
        for (int i = 0; i < kFaces; ++i)
        {
            Atlas::PatternFace& pf = faces[static_cast<size_t>(i)];
            pf.cov.assign(static_cast<size_t>(w) * h, 0.0f);
            if (!f[i].from)
                continue;
            if (laid != f[i].tile)
            {
                std::string d;
                one = PatternTile(*f[i].tile, m, w, h, inset, scale, d);
                laid = f[i].tile;
                if (i == kFaceThrottle || drawn == "kept")
                    drawn = d;
            }
            pf.rgb.resize(pf.cov.size()), pf.knockRgb.resize(pf.cov.size());
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const size_t q = static_cast<size_t>(y) * w + x;
                    pf.cov[q] = one[q];
                    const uint32_t col = RampAt(f[i].st->ramp, (x + 0.5f) / w);
                    pf.rgb[q] = Mix(col, 0xFFFFFF, white), pf.knockRgb[q] = col;
                }
        }
        if (!at.PatternPlace(k.h, w, h, faces, shown, m.clear, w, out.uv, out.knock))
            return said = "the engine's pattern: no room in the atlas", false;
    }
    const float al = LitAlpha(m);
    out.lit = Argb(0xFFFFFF, al), out.unlit = Argb(0xFFFFFF, al * std::max(0.0f, std::min(1.0f, m.unlit)));
    out.knockOut = true, out.along = 1;
    c.e.patternBox = out.tile = k.h, out.turn = w;
    said = "engine pattern";
    for (int i = 0; i < kFaces; ++i)
        said += std::string(i ? "," : "") + " " + kEngineFaceNames[i] + " " +
                (f[i].from ? f[i].tile->tex + " (" + kPatternMeterNames[f[i].from - c.in.patterns->meter] + (f[i].from->source.empty() ? "" : " " + f[i].from->source) + ")"
                           : std::string("none"));
    char b[200];
    snprintf(b, sizeof b, "; %s shown, %d x %d px a cell, alpha %.2f, unlit %.2f, white %.2f, clear %.2f", kEngineFaceNames[shown], w, h, al, m.unlit, m.white,
             m.clear);
    said += std::string(b) + " (" + drawn + ")";
    return true;
}

constexpr int kPicOwnShip = PicId(kPicShip); // the own ship's outline (h2_pictures.h)

// the plate's values this frame (KeysArch stepped them)
PlateNow PlateNowOf(const ElementOut& e)
{
    const ArchKept* kp = KeptOf(e);
    return kp ? kp->plate : PlateNow();
}

// the plate over the crown (reticle_view.cpp Plate): a band of the arch's circle between rM +- half, its ends chamfered
struct PlateGeo
{
    float cx = 0, cy = 0, rM = 0, hh = 0, nsz = 0, mid = 0, gapw = 0, ta = 0, tb = 0, wv = 0; // (wv: "100%"'s width)
    P At(float s) const { return {cx + rM * sinf(s / rM), cy - rM * cosf(s / rM)}; } // (`s` px along its middle circle from the crown: its words' places, Painter::Arc)
};
PlateGeo PlateOf(Ctx& c, const reticleview::Geometry& g) // (`g`: RimGeo's)
{
    PlateGeo q;
    const float H = c.H;
    q.cx = g.cx, q.cy = g.cy, q.nsz = kArch.text * H, q.hh = kArch.half * H, q.mid = kArch.mid * H, q.gapw = kArch.gapK * q.nsz;
    q.rM = g.cy - (PlateFoot(g, H) - q.hh);
    const PlateEnds& e = KeptOf(c.e)->ends;
    q.wv = e.value, q.ta = -(!ShieldDown(c.m.own) ? e.left : PlateNowOf(c.e).gone ? e.gone : e.down) / q.rM, q.tb = e.right / q.rM;
    return q;
}
// the data-unknown stand-in's word place (h2_standin.h UnknownPart::slot*; the maintainer's card, 5 Dec 18:06: "Approve, move
// the word" off the arch's outline): over the crown, its lower line kArch.wordGap H above the highest of what the arch draws
// there - the glass's rim (the finish's band outside it), the ship circle's ring, the plate when it shows - so at every size
// and in every house it crosses none of them; as wide as the arch's foot. Each unknown part carries it (the stand-in takes
// the first)
RimAt RimAtOf(const Ctx& c, const reticleview::Geometry& g); // (below)
UnknownPart WordSlot(Ctx& c, const reticleview::Geometry& g, UnknownPart part)
{
    const reticleview::Geometry rg = RimGeo(c, g);
    // (the ring's line: 1.6 u wide, Plate's caller; or the look's, RimAt::hubPx)
    float top = std::min(rg.crownY, g.hubY - g.hubR - std::max(0.8f * c.u, RimAtOf(c, g).hubPx / 2));
    if (PlateNowOf(c.e).Shown())
    {
        const PlateGeo q = PlateOf(c, rg);
        if (q.rM > 4 * q.hh) // (drawn: Plate's own test)
            top = std::min(top, q.cy - q.rM - q.hh);
    }
    part.slotX = g.cx, part.slotY = top - kArch.wordGap * c.H, part.slotW = 2 * (g.rimX - g.cx);
    return part;
}
GaugePlateAt GaugeAt(Ctx& c, const reticleview::Geometry& g); // (below PlateWords)
void Plate(Ctx& c, const reticleview::Geometry& g)
{
    const PlateGeo q = PlateOf(c, g);
    if (!(q.rM > 4 * q.hh))
        return;
    const Own& o = c.m.own;
    const PlateNow lo = PlateNowOf(c.e);
    auto pt = [&](float rr, float t) { return P{q.cx + rr * sinf(t), q.cy - rr * cosf(t)}; };
    const float rO = q.rM + q.hh, rI = q.rM - q.hh, ch = kArch.chamfer * c.H, ca = ch / rO, ci = ch / rI;
    constexpr int kN = 8; // (a plate a fifth of the screen wide on the rim's circle: its steps under a fifth of a pixel off it)
    std::vector<P> top, bot;
    for (int i = 0; i <= kN; ++i)
    {
        top.push_back(pt(rO, q.ta + ca + (q.tb - ca - q.ta - ca) * i / kN));
        bot.push_back(pt(rI, q.ta + ci + (q.tb - ci - q.ta - ci) * i / kN));
    }
    // the glass: a quad a step, the chamfered ends
    std::vector<V>& dim = c.p.Out().v[kLDim];
    for (int i = 0; i < kN; ++i)
        c.p.Fill({top[static_cast<size_t>(i)], top[static_cast<size_t>(i) + 1], bot[static_cast<size_t>(i) + 1], bot[static_cast<size_t>(i)]}, kColDark, 0, 0.6f, dim);
    // (the rim's and the shield cells' light stands over that glass: part of the dark its names are read on again over it, kGlow's plateGround)
    if (const float a = kGlow.plateGround * c.p.GlowK(); a > 0)
        for (int i = 0; i < kN; ++i)
        {
            const P &t0 = top[static_cast<size_t>(i)], &t1 = top[static_cast<size_t>(i) + 1], &b0 = bot[static_cast<size_t>(i)], &b1 = bot[static_cast<size_t>(i) + 1];
            auto in = [](const P& p, const P& q2) { return P{p.x + 0.08f * (q2.x - p.x), p.y + 0.08f * (q2.y - p.y)}; };
            c.p.Fill({in(t0, b0), in(t1, b1), in(b1, t1), in(b0, t0)}, kColDark, 0, a, c.p.Out().v[kLInk]);
        }
    c.p.Fill({top.front(), bot.front(), pt(rI + ch, q.ta), pt(rO - ch, q.ta)}, kColDark, 0, 0.6f, dim);
    c.p.Fill({top.back(), pt(rO - ch, q.tb), pt(rI + ch, q.tb), bot.back()}, kColDark, 0, 0.6f, dim);
    // its outline, and the hairline between the halves (a warning lighting a half: each half its own, h2_gauge.h)
    const GaugeNow gw = GaugeNowOf(c.m, c.in.edges);
    if (GaugeHalfLit(gw, 0) || GaugeHalfLit(gw, 1))
        GaugePlateOutline(c, gw, GaugeAt(c, g));
    else
    {
        std::vector<P> ol = top;
        ol.push_back(pt(rO - ch, q.tb)), ol.push_back(pt(rI + ch, q.tb));
        ol.insert(ol.end(), bot.rbegin(), bot.rend());
        ol.push_back(pt(rI + ch, q.ta)), ol.push_back(pt(rO - ch, q.ta)), ol.push_back(top.front());
        c.p.Line(ol, 1.0f, kFamFrame, c.p.Quiet(0.55f), c.p.QuietGlow(1), c.p.QuietGlow(0.5f));
        c.p.Line({pt(rO - 0.0048f * c.H, 0), pt(rI + 0.0048f * c.H, 0)}, 0.8f, kFamIce, c.p.Quiet(0.45f), c.p.QuietGlow(1), c.p.QuietGlow(0.5f));
    }
    // the names (a value not low at half light; a half its warning lights: drawn with its value, GaugePaintArch)
    const ArcAs arc(c.p, q.cx, q.cy);
    if (ShieldDown(o) || GaugeHalfLit(gw, 0))
    {
        // (SHIELDS DOWN: its own slot, beating - PlateDownWord)
    }
    else if (o.shield.Has()) // (a value hidden: its name too)
    {
        const P at = q.At(-q.mid - q.wv - q.gapw);
        c.p.Word(at.x, at.y, L"SHIELD", q.nsz, "rm", lo.shield ? 1.0f : 0.5f, 10 + kFamShield);
    }
    if (o.hull.Has() && !GaugeHalfLit(gw, 1))
    {
        const P at = q.At(q.mid + q.wv + q.gapw);
        c.p.Word(at.x, at.y, L"HULL", q.nsz, "lm", lo.hull ? 1.0f : 0.5f, 10 + kFamHull);
    }
}
// the plate's values (live)
void PlateWords(Ctx& c, const reticleview::Geometry& g)
{
    const PlateGeo q = PlateOf(c, g);
    if (!(q.rM > 4 * q.hh))
        return;
    const Own& o = c.m.own;
    const PlateNow lo = PlateNowOf(c.e);
    VoiceAs vo(c.p, kWide); // ("Arch plate: figure" Wide)
    const ArcAs arc(c.p, q.cx, q.cy);
    const P s = q.At(-q.mid), h = q.At(q.mid);
    const GaugeNow gw = GaugeNowOf(c.m, c.in.edges); // (a half its warning lights: its value in the alarm red, GaugePaintArch)
    if (!ShieldDown(o) && o.shield.Has() && !GaugeHalfLit(gw, 0))
        c.Live(s.x, s.y, Pct(o.shield.v), q.nsz, "rm", lo.shield ? 1.0f : 0.5f);
    if (o.hull.Has() && !GaugeHalfLit(gw, 1))
        c.Live(h.x, h.y, Pct(o.hull.v), q.nsz, "lm", lo.hull ? 1.0f : 0.5f);
}
// the plate's places for the warnings at each gauge (h2_gauge.h), at the plate's geometry (`g`: RimGeo's, as Plate's)
GaugePlateAt GaugeAt(Ctx& c, const reticleview::Geometry& g)
{
    const PlateGeo q = PlateOf(c, g);
    GaugePlateAt a;
    a.shown = PlateNowOf(c.e).Shown() && q.rM > 4 * q.hh;
    a.cx = q.cx, a.cy = q.cy, a.rM = q.rM, a.hh = q.hh, a.nsz = q.nsz, a.mid = q.mid, a.gapw = q.gapw, a.ta = q.ta, a.tb = q.tb;
    a.wv = q.wv, a.ch = kArch.chamfer * c.H;
    return a;
}
// where the rim stands round this arch
RimAt RimAtOf(const Ctx& c, const reticleview::Geometry& g)
{
    const float reach = ReachOf(*KeptOf(c.e));
    RimAt a;
    const ArchKept& k = *KeptOf(c.e);
    const float in = RimComesIn(k) ? RimIn(k.wake.gen, k.wake.motion) : 0.0f;
    a.g = &g, a.off = RimOffOf(k, in), a.all = g.rOuter + reach;
    a.in = in > 0, a.ring = k.ship.now.ring;
    a.stroke = reticleview::RimLineSolved(c.H); // (the solve's line, kRimW: the look's rim_px widens the rim line)
    if (c.in.archFin)
        a.hubGlow = c.in.archFin->circleGlow, a.hubPx = g.rimW; // (the ship circle's line: the rim's, OW 1903)
    else
        a.hubPx = std::max(1.0f, roundf(1.6f * c.u * 2)) / 2; // (arch.tsv not read, the arch drawn all the same: 1.6 u)
    return a;
}
} // namespace

uint64_t DressKey(const archdress::Dress* d)
{
    if (!d)
        return 0;
    Hash h;
    h.Bytes(d->name.data(), d->name.size()).Bytes(d->file.data(), d->file.size()).I(static_cast<int64_t>(d->textKey));
    for (const archdress::Row& r : d->rows)
        for (const std::vector<float>& s : r.shapes)
            h.Bytes(s.data(), s.size() * sizeof(float));
    return h.h;
}

Size MeasureArch(const Model& m, const Row&, ElementOut& e, const FrameIn& in, Painter& p, float, float, float W, float H, int)
{
    Size s;
    const reticleview::Geometry* g = Geo(e, in, W, H, p);
    if (!g)
    {
        s.none = in.archSolve ? "the arch does not solve at this size" : "no arch solver given (FrameIn::archSolve)";
        return s;
    }
    ArchKept& kp = *KeptOf(e); // (the rim awake and the plate's values stepped to this clock; a second measure of it moves nothing)
    const Own& o = m.own;
    RimStep(kp.wake, o, m.given.t, ShieldBroken(o), m.fin.disrupt.Has(), RimMotion(e.life), RimFx(e.life), GeneratorGone(m), e.life ? e.life->arch : nullptr, kp.News(m));
    kp.StepShip(m, e.life);
    kp.plate.Step(o, kp.wake, m.given.numbers);
    if (in.patterns)
    {
        EngineFaceIn f[kFaces];
        EngineFaces(*in.patterns, f);
        const int face = EngineFaceOf(o);
        kp.flow.Step(o, face != kFaceThrottle ? f[face].st : nullptr, g->meterN / 2, m.given.t, RimMotion(e.life) == 0, m.given.flow);
    }
    const float r = g->rOuter + ReachOf(kp); // (the finish's band outside the glass: the outline the panels keep off)
    // (its box is the circle's whole width, held to the screen's: at 5:4 the circle is wider than the screen while what it draws is not -
    // its widest part is below the screen's foot; bench picture, 1280 x 1024, 21 Dec 2026: lit from x 187 on the left, the right its mirror)
    s.w = std::min(2 * r, W), s.h = H - (g->cy - r);
    s.circle = true, s.cx = g->cx, s.cy = g->cy, s.r = r;
    s.over = std::max(0.0f, g->cy - r - PlateFoot(RimGeo(kp, *g), H) + 2 * kArch.half * H), s.overW = std::max({kp.ends.left, kp.ends.down, kp.ends.gone, kp.ends.right}); // (the plate's upper edge, its ends at their widest, the destroyed generator's word too: no panel moves when that comes)
    return s;
}

void KeysArch(const Model& m, const ElementOut& e, Hash& k, Hash& w, Hash& l)
{
    const Own& o = m.own;
    k.I(static_cast<int>(o.shield.k)).I(static_cast<int>(o.hull.k)).I(static_cast<int>(o.speed.k)).Fact(o.speedUnit);
    const bool unread = o.shield.IsUnknown() || o.hull.IsUnknown() || o.speed.IsUnknown() || o.throttle.IsUnknown();
    k.I(static_cast<int>(o.throttle.k)).I(unread && PlateNowOf(e).Shown() ? 1 : 0); // (an unread part's word stands over the plate: WordSlot)
    w.I(PlateNowOf(e).Bits()).I(static_cast<int>(o.shield.k)).I(static_cast<int>(o.hull.k)).I(static_cast<int64_t>(e.kindKey)); // (the arch it stands over: Geo)
    l.Fact(o.shield).Fact(o.hull).Fact(o.speed).Fact(o.throttle);
    if (e.patternBox) // (the throttle's pattern drawn: its face by the engine's state, shown on a live paint - PaintArch)
        l.I(EngineFaceOf(o));
    if (const ArchKept* kp = KeptOf(e); kp && kp->fin) // (the arch finish's look: h2_arch12.h)
        ArchFinKeys(*kp->fin, kp->carry, m, k, l, RimFx(e.life));
    if (const ArchKept* kp = KeptOf(e); kp && kp->edges) // (the warnings at each gauge, h2_gauge.h: their lit halves stand in
    {                                                    // the kept block, what the plate leaves to them in its own)
        const GaugeNow gw = GaugeNowOf(m, kp->edges);
        GaugeKeys(gw, k), GaugeKeys(gw, w);
        k.I(PlateNowOf(e).Shown() && (GaugeHalfLit(gw, 0) || GaugeHalfLit(gw, 1)) ? 1 : 0).I(PlateNowOf(e).gone);
    }
    if (const ArchKept* kp = KeptOf(e)) // (the rim's look a live key - its own slot)
    {
        const RimNow rn = RimNowOf(kp->wake);
        RimKeys(l, rn);
        BreakHash(l, rn);
        BurstHash(l, kp->wake, rn);
        LifeHash(l, rn);
        for (int i = 0; i < 3; ++i) // (the patterns' motion: their texels, written by the paint)
            l.F(kp->flowTile[i] ? roundf(kp->flow.at[i] * 128) : 0.0f);
        ChargeHash(l, kp->wake, rn);
        l.F(roundf(rn.on * 32));
        k.I(ShieldRowGone(*kp) ? 1 : 0);
        const ShipNow& s = kp->ship.now;
        for (const float v : {s.level, s.lost, s.mend, s.mendA, s.fill, s.newsA, s.arc, s.arcLost, s.arcLight})
            l.F(roundf(v * 128));
        l.I(s.news).I(s.stutter).I((s.ship ? 1 : 0) + (s.ring ? 2 : 0) + (s.dead ? 4 : 0)).I(e.life && e.life->glitch > 0 ? e.life->tick : -1);
        for (int i = 0; e.life && e.life->arch && i < kArchRows; ++i)
            l.F(roundf(e.life->arch->low[i] * 64)).F(roundf(e.life->arch->full[i] * 64));
    }
}

// a jagged line from a to b by midpoint displacement (`depth` halvings, `rough` of the length across), deterministic by
// `seed` (reticle_view.cpp Jag: the same bits, Hash19g), and a path brought inside u in [uMin, uMax], h in [hLo, hTop] by
// scaling it toward its first point (Fit; the bound is never drawn) - the supercharge's discharges, in the arch's
// coordinates (x: u along the rim, y: h over it)
std::vector<P> ChargeJag(P a, P b, int depth, float rough, uint32_t seed)
{
    std::vector<P> buf{a, b};
    for (int lv = 0; lv < depth && 2 * buf.size() - 1 <= 65; ++lv)
    {
        std::vector<P> nb;
        for (size_t k = 0; k + 1 < buf.size(); ++k)
        {
            const P p = buf[k], q = buf[k + 1];
            const float len = hypotf(q.x - p.x, q.y - p.y);
            const float off = rough * len * (2 * holofx::Hash19g(static_cast<int>(seed * 977u + static_cast<uint32_t>(lv * 131 + static_cast<int>(k))), 31) - 1);
            const float nx = len > 1e-3f ? -(q.y - p.y) / len : 0, ny = len > 1e-3f ? (q.x - p.x) / len : 0;
            nb.push_back(p), nb.push_back({(p.x + q.x) / 2 + nx * off, (p.y + q.y) / 2 + ny * off});
        }
        nb.push_back(buf.back());
        buf = nb;
    }
    return buf;
}
void ChargeFit(std::vector<P>& q, float uMin, float uMax, float hLo, float hTop)
{
    if (q.size() < 2)
        return;
    const float us = q[0].x, hs = q[0].y;
    float k = 1;
    for (size_t i = 1; i < q.size(); ++i)
    {
        const float u = q[i].x, h = q[i].y;
        if (u > uMax && u > us)
            k = std::min(k, std::max(0.0f, uMax - us) / (u - us));
        if (u < uMin && u < us)
            k = std::min(k, std::max(0.0f, us - uMin) / (us - u));
        if (h > hTop && h > hs)
            k = std::min(k, std::max(0.0f, hTop - hs) / (h - hs));
        if (h < hLo && h < hs)
            k = std::min(k, std::max(0.0f, hs - hLo) / (hs - h));
    }
    if (k < 1)
        for (size_t i = 1; i < q.size(); ++i)
            q[i] = {us + (q[i].x - us) * k, hs + (q[i].y - hs) * k};
}

// the shield's break (reticle_view.cpp "fall" and "hot"): in its one fade and its flash, the white-hot catch on the shield's
// cells - HUD 2's own lit cells, the house's shapes where it dresses the band - the sheet from the rim out to under the
// bottom edge with its front line; the whole shield arch hot for its first two pictures; its own slot
void PaintBreak(Ctx& c, const RimAt& at, const ArchKept& kp, const RimNow& n)
{
    Hash hb = at.Key(c, 0x41A5);
    BreakHash(hb, n);
    Lists* l = c.Own(hb.h);
    if (!l || n.drop < 0 || n.motion >= 2) // (motion 2: no break drawn, as the old arch: reticle_view.cpp "fall")
        return;
    const reticleview::Geometry& g = *at.g;
    const float rimOff = at.off;
    // (a band round the arch between two offsets off the path, alpha `aIn` on its inner edge, `aOut` on its outer, over
    // |u| <= `uMax` of the half arc `rAll`'s circle shows: bands that touch are handed one `rAll`, the outermost's, so
    // their quads meet vertex to vertex, no seam pixel lit twice or left out)
    auto band = [&](Painter& q, float rAll, float lo, float hi, int fam, float aIn, float aOut, std::vector<V>& into, float uMax, float off = kOffHard) {
        if (!(hi > lo) || !(uMax > 0))
            return;
        const float eAll = at.End(rAll);
        const int nAll = ArcSteps(eAll, rAll, off);
        const float out = ArcOut(eAll, nAll), r0 = (g.R + lo) * out, r1 = (g.R + hi) * out;
        for (int i = 0; i < nAll; ++i)
        {
            float u0 = -1 + 2.0f * i / nAll, u1 = -1 + 2.0f * (i + 1) / nAll;
            if (u1 <= -uMax || u0 >= uMax)
                continue;
            u0 = std::max(u0, -uMax), u1 = std::min(u1, uMax);
            const float t0 = u0 * eAll, t1 = u1 * eAll;
            q.Fan({g.cx + r0 * sinf(t0), g.cy - r0 * cosf(t0)}, {g.cx + r0 * sinf(t1), g.cy - r0 * cosf(t1)}, {g.cx + r1 * sinf(t0), g.cy - r1 * cosf(t0)},
                  {g.cx + r1 * sinf(t1), g.cy - r1 * cosf(t1)}, fam, aIn, aOut, into);
        }
    };
    const RimWakeLook& k = kRimWake;
    const float len = std::max(0.2f, std::min(2.0f, k.brkLen)), t = n.drop / len, ease = 1 - (1 - t) * (1 - t) * (1 - t);
    // (the player's motion setting, RimMotion: 0 the approved break as it was; 1 the old arch's reduced one - reticle_view.cpp
    // "fall": the same fade, the sheet standing at dropStill of its reach in the break's own colour, no beat, catch, front line
    // or hot pictures; 2 none, above. Its strength is the approved one at every setting)
    const int motion = n.motion;
    // (the flashes' share, RimNow::fx - the setting Hit effects: its light and its flash toward the red at it; 0 has no break, RimNowOf)
    const float env = holofx::Env19l(n.drop, len, k.brkHold, k.brkPow) * n.fx, fl = n.genAge >= 0 ? -1.0f : holofx::Flash19k(n.drop, k.flashHz, motion); // (with the generator the waves are the beat: no second one)
    // (the break's own colour: the shield's blue half way to the look's tone - reticle_view.cpp "fall" own - and the alarm
    // red, flashing; its hot leaning to white early on; the catch's rims leaning on to white, holo::Lit's rimWhite)
    const uint32_t brkRgb = Mix(hud2kit::kShield, ShieldTone(c), 0.5f);
    const uint32_t own = fl < 0 ? brkRgb : Mix(k.alarm, brkRgb, 1 - fl * n.fx), hot = Mix(own, 0xFFFFFF, 0.6f * (1 - t));
    constexpr int kFOwn = kFamOwn1, kFHot = kFamRed, kFWhite = kFamOwn3, kFHotRim = kFamOwn4;
    Look fk = c.p.LookOf();
    for (int e = 0; e < 2; ++e)
        fk.fam[kFOwn][e] = own, fk.fam[kFHot][e] = hot, fk.fam[kFWhite][e] = k.hotWhite, fk.fam[kFHotRim][e] = Mix(hot, 0xFFFFFF, k.catchRimWhite);
    Painter b = c.p.With(*l, fk);
    b.Into({g.cx - at.all, g.cy - at.all, g.cx + at.all, c.H});
    if (motion == 0 && env > 0.004f) // (the catch, holo::Lit over every shield cell: its body at catchBody of the light, its rims full)
    {
        CellsLit(b, kp, kCellBodies, kFHot, k.catchBody * env, l->v[kLCells], kp.cells.box);
        CellsLit(b, kp, kCellRims, kFHotRim, env, l->v[kLCells], kp.cells.box);
    }
    const float reach = k.dropReach * c.H * (motion == 0 ? ease : k.dropStill), a = k.dropAlpha * env, lineW = std::max(1.5f, k.dropLine * c.H);
    const float rDrop = g.R + rimOff + k.dropReach * c.H; // (where it ends: one grid all its way out)
    if (reach > 0.5f)
        band(b, rDrop, rimOff, rimOff + reach, kFOwn, a, 0, l->v[kLLight], 1, kOffSoft);
    if (motion == 0 && env > 0.004f && reach > 0.5f)
        band(b, rDrop, std::max(rimOff, rimOff + reach - lineW), rimOff + reach, kFHot, env, env, l->v[kLLight], 1);
    const float hotA = (motion != 0 ? 0.0f : n.drop < 1.0f / 60 ? k.hotA[0] : n.drop < 2.0f / 60 ? k.hotA[1] : 0.0f) * n.fx;
    if (hotA > 0)
    {
        // (the shield arch alone: from its inner edge to the solve's own rim, 4 px past each - reticle_view.cpp "hot" - never
        // the finish's energy band round it)
        const float half = g.shield.edge.start + static_cast<float>(g.shield.cells) * g.shield.edge.step, px = c.H / 1080, hi = g.out + g.pad + 4 * px;
        band(b, g.R + hi, g.shield.edge.rIn - g.R - 4 * px, hi, kFWhite, hotA, hotA, l->v[kLInk], std::min(1.0f, half / std::max(1e-4f, at.End(g.R + hi))));
    }
}

// PaintArch's parts, in the order they are drawn: each only called from it, under its two guards (the glow's direction round the
// arch, the hub's hole) and its box
namespace
{
void PaintBursts(Ctx& c, const reticleview::Geometry* g, const RimAt& rim);
void PaintCharge(Ctx& c, const reticleview::Geometry* g, const RimAt& rim, const GlowDir& round);
void PaintBandsLife(Ctx& c, const reticleview::Geometry* g, const RimAt& rim, const GlowDir& round);
void PaintMeters(Ctx& c, const reticleview::Geometry* g, const int (&overs)[3]);
ArchRow PaintSpeedRow(Ctx& c, const reticleview::Geometry* g);
} // namespace

void PaintArch(Ctx& c)
{
    const reticleview::Geometry* g = Geo(c.e, c.in, c.W, c.H, c.p);
    if (!g)
    {
        c.p.ok = false, c.p.why = "the arch does not solve";
        return;
    }
    // the bands' gradient runs across the arch
    // every cell's glows and rows run along the arch round its centre (GlowDir: the source's own direction, his word 9 Dec);
    // the rim encloses every cell, their glows may spill a little past it (his word 9 Dec: the rim's own glow when it wakes
    // reads apart)
    const RimAt rim = RimAtOf(c, *g);
    const float rr0 = rim.all, hubPx = rim.hubPx;
    GlowDir round;
    round.round = true, round.x = g->cx, round.y = g->cy;
    GlowDirAs along(c.p, round);
    c.p.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
    HoleAs outside(c.p, HubHole(*g, hubPx));
    // the moving lights' sheets, with the chrome: no texel is made in a fight
    if (ArchKept* kp = KeptOf(c.e); kp && c.chrome)
    {
        int box[4];
        if (!ThrownOf(c, *kp, true, 3, box) || !ThrownOf(c, *kp, false, 2, box) || !ThrownOf(c, *kp, false, 3, box))
            c.e.pending.push_back("the bursts' thrown pictures (no room in the atlas)");
        if (!CellSheets(c, *kp, *g))
            c.e.pending.push_back("the break's light on the shield's cells (no room in the atlas)");
        if (!RimSheets(c.p.AtlasOf()))
            c.e.pending.push_back("the rim's light (no room in the atlas)");
        // the ship's own outline in the circle (a game asset, adapted: its fill is the hull, h2_archship.h); none given: a hole, said
        const Picture* ship = PictureOf(c.in, kPicOwnShip);
        if (ship && ship->lit > 0 && kp->shipPic.Make(c.p.AtlasOf(), *ship, static_cast<int>(lroundf(kArch.shipEdge * kArch.ship * c.H))))
            c.e.drew.push_back("the own ship in its circle, from its own model file: its fill the hull, the circle round it the shield");
        else
            kp->shipPic.ok = false, c.e.pending.push_back("ship outline (no picture given: the model names no ship, or its file gave none)");
    }
    // the rim (h2_archrim.h: its line, the strokes over it), then the shield's break over it
    if (ArchKept* kp = KeptOf(c.e))
    {
        const RimNow n = RimNowOf(kp->wake);
        PaintRim(c, rim, n);
        PaintCircle(c, rim, kp->ship.now);
        RimAt out = rim; // (the break's sheet leaves from where the rim stood)
        out.off = RimOffOf(*kp, 0);
        PaintBreak(c, out, *kp, n);
    }
    PaintBursts(c, g, rim);
    PaintCharge(c, g, rim, round);
    int overs[3] = {-1, -1, -1}; // (the bands' and the throttle's patterns: under what the bands' life lays over their lit cells)
    if (const Patterns* pats = c.in.patterns)
        for (int i = 0; i < 3; ++i)
            if (i == 0 ? pats->meter[kPatShield].ok : i == 1 ? pats->meter[kPatHull].ok : pats->meter[kPatFlame].ok || pats->meter[kPatEngine].ok)
                overs[i] = MeterOverSlots(c);
    PaintBandsLife(c, g, rim, round);
    PaintMeters(c, g, overs);
    if (ArchKept* kp = KeptOf(c.e); kp && c.in.archFin) // (the engine's edges first: the speed row wears the slowing cue)
        ArchFinStep(*c.in.archFin, kp->carry, c.m, RimMotion(c.e.life));
    const ArchRow arow = PaintSpeedRow(c, g);
    if (PlateNowOf(c.e).Shown())
        PlateWords(c, RimGeo(c, *g));
    // the arch finish (h2_arch12.h): the slot's words, the end flash along the meter's cells
    if (ArchKept* kp = KeptOf(c.e); kp && c.in.archFin)
    {
        std::vector<std::vector<P>> mc;
        if (ArchFinFlashAge(*c.in.archFin, kp->carry, c.m.given.t) >= 0)
            mc = BandCells(g->meter, g->meterOff, g->meterW, g->meterN);
        if (c.chrome && !kp->atOne.empty())
            c.e.drew.push_back(kp->atOne);
        ArchFinPaint(c, *g, arow, *c.in.archFin, kp->carry, mc.empty() ? nullptr : &mc);
    }
    // the warnings at each gauge (h2_gauge.h): the plate's lit halves
    if (c.in.edges)
        GaugePaintArch(c, GaugeNowOf(c.m, c.in.edges), *c.in.edges, GaugeAt(c, RimGeo(c, *g)));
}

namespace
{
// the bands' bursts (reticle_view.cpp DrawBursts): each lost cell bursting away in its band's own colour - the cell
// itself, then its thrown picture and echoes laid on the cell's own axes from the band's stations (BurstCell: along the
// band and across it, turned by the burst; the plain stand-in), the break's on the shield band round the arch's centre
// (BurstArc) in the break's flash, with the shield's pattern its picture and the lost cells' grain (DrawBursts with
// pictures: proto86 19m, approved with 19o); its own slot, keyed by the clock only while a burst runs
void PaintBursts(Ctx& c, const reticleview::Geometry* g, const RimAt& rim)
{
    const float rr0 = rim.all;
    if (ArchKept* kp = KeptOf(c.e))
    {
        const RimWake& w = kp->wake;
        const RimNow n = RimNowOf(w);
        Hash h;
        h.I(0xB0257).F(c.W).F(c.H).F(roundf(g->R * 4)).F(roundf(g->cy * 4)).I(static_cast<int64_t>(c.lookKey));
        BurstHash(h, w, n);
        if (Lists* l = c.Own(h.h); l && n.bursts)
        {
            const RimWakeLook& k = kRimWake;
            // (the break's: in its flash between the shield's tone and the alarm red - reticle_view.cpp tone19k - with the
            // shield's pattern where one is handed: the effect's own picture thrown, the cells' grain on the lost cells)
            const float fl = n.drop >= 0 && n.genAge < 0 ? holofx::Flash19k(n.drop, k.flashHz, n.motion) : -1.0f; // (no beat with less motion)
            const uint32_t shTone = ShieldTone(c), tone19k = fl < 0 ? shTone : Mix(k.alarm, shTone, 1 - fl * n.fx); // (its flash at the flashes' share)
            constexpr int kFBrk = kFamOwn1;
            Look bl = c.p.LookOf();
            bl.fam[kFBrk][0] = bl.fam[kFBrk][1] = tone19k;
            Painter q = c.p.With(*l, bl);
            q.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
            // (the thrown pictures' sheets: the break's, of three copies; a hit's, of two or - a hard one - three)
            int boxB[4], boxH[2][4];
            const ArchKept::ThrownKept* thrownB = n.drop >= 0 ? ThrownOf(c, *kp, true, 3, boxB) : nullptr;
            const ArchKept::ThrownKept* thrownH[2] = {ThrownOf(c, *kp, false, 2, boxH[0]), ThrownOf(c, *kp, false, 3, boxH[1])};
            const bool grained = thrownB && thrownB->pic > 0 && kp->cells.grain;
            const double now = w.t;
            const float env19l = n.drop >= 0 ? holofx::Env19l(n.drop, k.brkLen, k.brkHold, k.brkPow) : 0.0f;
            const bool down = w.down;
            for (int band = 0; band < 2; ++band)
            {
                const reticleview::Band& b = band ? g->hull : g->shield;
                const int segs = b.cells, fam = band ? kFamHull : kFamShield;
                const Fact<float>& val = band ? c.m.own.hull : c.m.own.shield;
                const float lit = band == 0 && down ? 0.0f : val.Has() && std::isfinite(val.v) ? holo::Clamp01(val.v) : 0.0f;
                const float o0 = b.off - b.width / 2, o1 = b.off + b.width / 2, alpha = k.cellLight * n.fx; // (at the flashes' share)
                const reticleview::Burst* bs = w.burst[band];
                float from = lit;
                bool any = false;
                for (int j = 0; j < reticleview::kBursts; ++j)
                    if (bs[j].Live(now))
                        from = std::max(from, std::min(1.0f, bs[j].from)), any = true;
                if (!any || segs < 1)
                    continue;
                const std::vector<CellShape>& cells = CellsOf(c, band);
                for (int side = 0; side < 2; ++side)
                {
                    const holo::Station* st = b.st[side].data();
                    if (b.st[side].size() < static_cast<size_t>(segs * reticleview::kPer))
                        continue;
                    for (int i = 0; i < segs; ++i)
                    {
                        const bool whole = holo::SegLit(i, segs, lit, true), part = !whole && lit > st[i * reticleview::kPer].d + 1e-4f, lost = !whole && !part;
                        if (lost && (i + 0.5f) / segs > from)
                            break;
                        float amp = 0, pick = 0, fadeC = 1, ageC = 99, secsC = 1, over = 0;
                        int seedC = 0;
                        bool brkC = false;
                        for (int j = 0; j < reticleview::kBursts; ++j)
                        {
                            const reticleview::Burst& u = bs[j];
                            if (!u.Live(now) || (lost && (i + 0.5f) / segs > std::max(lit, std::min(1.0f, u.from))))
                                continue;
                            const float age = static_cast<float>(now - u.at), reach = k.patReach * powf(std::max(0.0f, u.amp), 1.5f);
                            const float back = lost ? 0.0f : std::max(0.0f, lit - (i + 0.5f) / segs), fromEnd = lit > 0.01f ? back / lit : 0.0f;
                            const float inReach = lost ? 1.0f : 1 - holo::Smooth(holo::Clamp01((back - 0.5f * reach) / std::max(1e-3f, 0.5f * reach)));
                            const float late = 0.18f * fromEnd + 0.06f * holo::Hash(i, u.seed + 3) + (lost ? u.sweep * (i + 0.5f) / segs : 0.0f);
                            const float at = age - late, sh = 0.3f + 0.7f * holo::Hash(i, u.seed);
                            const float a = u.brk ? (at < 0 ? 0.0f : std::min(1.0f, at / 0.05f)) * u.amp * sh * inReach : BurstEnvOf(at, u.secs) * u.amp * sh * inReach;
                            const float fk = u.brk ? holo::Clamp01(env19l) : 1.0f;
                            if (a * fk > pick)
                                amp = a, fadeC = fk, brkC = u.brk, pick = a * fk, seedC = u.seed, ageC = u.sweep > 0 ? at : age, secsC = u.secs, over = std::max(0.0f, u.amp - 1);
                        }
                        if (amp <= 0)
                            continue;
                        const float turn = k.patTurn * amp * (2 * holo::Hash(i, seedC + 7) - 1);
                        const size_t ci = static_cast<size_t>(side * segs + i);
                        const bool brkS = band == 0 && brkC; // (the break's on the shield band: its flash, its pictures)
                        if (lost && ci < cells.size()) // (the cell itself, in the burst alone: its own shape)
                        {
                            const float a = alpha * std::min(1.0f, 2 * amp) * fadeC;
                            if (a <= 0.01f)
                                continue;
                            if (brkS) // (its grain, the cells' own pattern copy, in the flash)
                                CellsLit(q, *kp, grained ? kCellGrain : kCellBodies, kFBrk, grained ? std::min(1.0f, a * thrownB->pic) : a, l->v[kLCells],
                                         CellsBox(cells, ci, ci + 1, kp->cells.box.cx, kp->cells.box.cy));
                            else
                            {
                                const size_t own = l->v[kLCells].size();
                                for (const std::vector<P>& pp : cells[ci].parts)
                                    q.Fill(pp, fam, 0, a, l->v[kLCells]);
                                q.CutHole(l->v[kLCells], own);
                            }
                        }
                        if (amp * fadeC <= 0.03f || k.patOut <= 0.01f)
                            continue;
                        const float across = fabsf(o1 - o0), grow = 1 + k.patOut * amp * (0.4f + 0.6f * holo::Hash(i, seedC + 17));
                        const float age01 = holo::Clamp01(ageC / std::max(0.05f, secsC)), flyK = (over + (lost ? 0.5f : 0.0f)) * (1 - (1 - age01) * (1 - age01));
                        const float dv = 0.3f * amp * (2 * holo::Hash(i, seedC + 13) - 1), hw = 1.45f * grow * across / 2;
                        const float flyN = flyK * 2.5f * across * holo::Hash(i, seedC + 19) + dv * hw, flyT = flyK * 2.0f * across * (2 * holo::Hash(i, seedC + 23) - 1);
                        const int passes = over > 0.2f ? 3 : 2;
                        const float aC = alpha * k.patOutA * amp * fadeC;
                        // (the first copy's half length and depth scaled to the sheet's: Thrown::Grow, Low, Top)
                        if (brkS) // (the break's: round the arch's centre, never turned)
                        {
                            if (!thrownB)
                                continue;
                            const Thrown& th = thrownB->shape;
                            const float flyR = flyK * 2.5f * across * holo::Hash(i, seedC + 19);
                            const reticleview::CellArc ca = reticleview::BurstArc(st, reticleview::kPer, i, o0, o1, g->cx, g->cy, grow, flyR, flyT, g->edgeY, th.Grow());
                            if (!ca.ok)
                                continue;
                            const float in = ca.re + ca.so * ca.out;
                            ArcSheet(q, boxB, ca.cx, ca.cy, ca.th, ca.ha * th.Grow(), 0, in + ca.so * ca.hw * th.Bottom(), in + ca.so * ca.hw * th.Top(), kFBrk,
                                     aC * holo::Clamp01(k.arcLight) * thrownB->light, l->v[kLCells], kOffThrown * c.H);
                            continue;
                        }
                        const ArchKept::ThrownKept* th = thrownH[passes - 2];
                        if (!th)
                            continue;
                        const float gg = th->shape.Grow();
                        const reticleview::CellQuad f = reticleview::BurstCell(st, reticleview::kPer, i, o0, o1, grow, turn, flyN, flyT, g->edgeY, gg);
                        if (!f.ok)
                            continue;
                        auto at = [&](float a, float b2) { return P{f.cx + (f.ax * f.ha * a + f.bx * f.hw * b2) * gg, f.cy + (f.ay * f.ha * a + f.by * f.hw * b2) * gg}; };
                        const P p4[4] = {at(-1, 1), at(1, 1), at(1, -1), at(-1, -1)};
                        SheetQuad(q, boxH[passes - 2], -1, 1, p4, fam, aC * th->light, l->v[kLCells]);
                    }
                }
            }
        }
    }
}

// a shield battery's supercharge (reticle_view.cpp Surge19p and Charge19o, the plain stand-in), on the shield band's own
// circle (its radii, its cells' angles from the crown), both halves: the surge - a halo of the recharge blue round the
// whole band (the lit part full, the empty a third), its two rims flaring ice-white, two waves leaving its outer edge
// (one as the battery strikes, one as the front lands) - then the front white-hot across the band from the crown with
// its trail, and a new spread of discharges every 0.05 s behind it, each kept inside the lit part and the band; its own
// slot, keyed by the clock only while it runs
void PaintCharge(Ctx& c, const reticleview::Geometry* g, const RimAt& rim, const GlowDir& round)
{
    const float rimOff = rim.off, rr0 = rim.all;
    if (ArchKept* kp = KeptOf(c.e))
    {
        const RimWake& w = kp->wake;
        const RimNow n = RimNowOf(w);
        Hash h;
        h.I(0xC4A26E).F(c.W).F(c.H).F(roundf(g->R * 4)).F(roundf(g->cy * 4)).I(static_cast<int64_t>(c.lookKey));
        ChargeHash(h, w, n);
        const reticleview::Band& sb = g->shield;
        const holo::EdgeBand& E = sb.edge;
        if (Lists* l = c.Own(h.h); l && n.charging && sb.cells > 0 && E.step > 0 && E.rOut > E.rIn)
        {
            const RimWakeLook& k = kRimWake;
            // (the recharge blue: the band as drawn - reticle_view.cpp RechargeBlue - its tone a look's where one is handed)
            const PatternIn* pS = c.in.patterns && c.in.patterns->meter[kPatShield].ok ? &c.in.patterns->meter[kPatShield] : nullptr;
            const uint32_t shieldRgb = hud2kit::kShield, tone = pS && pS->tone ? pS->tone : shieldRgb;
            const uint32_t fillB = Mix(0x000000, shieldRgb, pS ? k.toneBody : 1.0f), rimsB = Mix(tone, 0xFFFFFF, pS ? std::min(k.rimWhite, k.toneRimWhite) : k.rimWhite);
            const uint32_t blue = holofx::RechargeGlow18(holofx::DrawnBand16(Mix(0x000000, 0x060614, holo::Clamp01(k.glassAlpha)), fillB, rimsB)).rgb;
            const uint32_t ice = Mix(blue, 0xFFFFFF, 0.55f), hot = Mix(blue, 0xFFFFFF, 0.85f), warm = Mix(blue, 0xFFFFFF, 0.30f);
            const uint32_t deep = Mix(hud2kit::kShield, 0x0B2A8C, 0.45f);
            // (this painter's families: the blue, the ice, the hot, white, and the discharges' body)
            constexpr int kFB = kFamOwn1, kFIce = kFamRed, kFHot = kFamOwn3, kFW = kFamOwn4, kFBody = kFamGroup;
            Look ck = c.p.LookOf();
            for (int e = 0; e < 2; ++e)
                ck.fam[kFB][e] = blue, ck.fam[kFIce][e] = ice, ck.fam[kFHot][e] = hot, ck.fam[kFW][e] = 0xFFFFFF,
                ck.fam[kFBody][e] = Mix(Mix(blue, warm, 0.35f), deep, e ? 0.3f : 0.0f);
            Painter q = c.p.With(*l, ck);
            q.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
            GlowDirAs alongQ(q, round);
            const float px = c.H / 1080, reachG = 0.012f * c.H; // (holo::Look glowReach)
            // (the band as drawn - the house's cells where it dresses it, else the band's own; an arch finish may move them
            // off the solve's edge band - round the arch's centre: its radii, its first cell's angle and the last one's)
            const float cx = g->cx, cy = g->cy;
            const float rimOut = g->R + rimOff, rimIn = rimOut - g->rimW; // (the rim line's outer and inner edge)
            float sIn = 1e9f, sOut = 0, aStart = 1e9f, aEnd = 0;
            {
                for (const CellShape& cs : CellsOf(c, 0))
                    for (const P& x : cs.outline)
                    {
                        if (hypotf(x.x - g->hubX, x.y - g->hubY) < g->hubR) // (under the ship circle: not seen)
                            continue;
                        const float r = hypotf(x.x - cx, x.y - cy), a = fabsf(atan2f(x.x - cx, cy - x.y));
                        sIn = std::min(sIn, r), sOut = std::max(sOut, r), aStart = std::min(aStart, a), aEnd = std::max(aEnd, a);
                    }
            }
            if (!(sOut > sIn && aEnd > aStart))
                sIn = E.rIn, sOut = E.rOut, aStart = E.start, aEnd = E.start + sb.cells * E.step;
            const float aSpan = aEnd - aStart, cellA = aSpan / static_cast<float>(sb.cells);
            auto at = [&](int sg, float a, float r) { return P{cx + sg * r * sinf(a), cy - r * cosf(a)}; };
            // (an arc on side sg from a0 to a1 (radians from the crown), centred on rm, `wd` px across, flat alpha; cut at the
            // screen's bottom edge by the painter's floor)
            auto arc = [&](int sg, float rm, float a0, float a1, float wd, int fam, float a) {
                if (!(a1 > a0) || !(wd > 0) || !(a > 0.003f))
                    return;
                const float r0 = std::max(0.0f, rm - wd / 2), r1 = rm + wd / 2;
                const int steps = std::max(1, static_cast<int>(ceilf((a1 - a0) / 0.025f)));
                for (int i = 0; i < steps; ++i)
                {
                    const float t0 = a0 + (a1 - a0) * i / steps, t1 = a0 + (a1 - a0) * (i + 1) / steps;
                    q.Fan(at(sg, t0, r0), at(sg, t1, r0), at(sg, t0, r1), at(sg, t1, r1), fam, std::min(1.0f, a), std::min(1.0f, a), l->v[kLInk]); // (over, as reticle_view.cpp's list.over: not added)
                }
            };
            auto disc = [&](P o, float r, int fam, float a) {
                std::vector<P> d;
                for (int i = 0; i < 16; ++i)
                    d.push_back({o.x + r * cosf(6.2831853f * i / 16), o.y + r * sinf(6.2831853f * i / 16)});
                q.Fill(d, fam, 0, std::min(1.0f, a), l->v[kLInk]);
            };
            const float t = n.chAge, run = n.chRun, K = n.chK;
            const float dFront = t < run ? holo::Clamp01(n.front) : holo::Clamp01(n.chTo), dTo = holo::Clamp01(n.chTo);
            // ---- the surge (Surge19p)
            const float e = std::min(1.6f, n.surgeE);
            if (e > 0.01f)
                for (int sg : {-1, 1})
                {
                    const float aLit = aStart + dFront * aSpan;
                    for (int part = 0; part < 2; ++part)
                    {
                        const float a0 = part ? aLit : aStart, a1 = part ? aEnd : aLit, kk = part ? 0.33f : 1.0f;
                        static const float kHalo[2][3] = {{0.3f, 4.5f, 0.16f}, {0.2f, 1.8f, 0.20f}};
                        for (int hl = 0; hl < 2; ++hl)
                        {
                            // (a meter's glow may cross the rim a little - a glow's reach past its outer edge - never more:
                            // the rim is the arch's outermost line, the maintainer 9 Dec 06:31 / 06:40)
                            const float r0 = sIn - kHalo[hl][0] * reachG, r1 = std::min(sOut + kHalo[hl][1] * reachG, rimOut + reachG);
                            arc(sg, (r0 + r1) / 2, a0, a1, r1 - r0, hl ? kFIce : kFB, kHalo[hl][2] * e * kk * q.GlowK());
                        }
                        for (const float r : {sOut, sIn})
                        {
                            const float kr = r == sOut ? 1.0f : 0.65f;
                            arc(sg, r, a0, a1, (6.0f + 4.0f * K) * px, kFB, 0.30f * e * kk * kr);
                            arc(sg, r, a0, a1, (1.6f + 1.0f * K) * px, kFHot, 0.85f * e * kk * kr);
                        }
                    }
                    for (const float t0 : {0.0f, run})
                    {
                        const float x = (t - t0) / 0.55f;
                        if (x < 0 || x >= 1)
                            continue;
                        // (out from the band's outer edge to the rim's inner one at most, its glow's half width short of it:
                        // nothing drawn past the rim)
                        const float reach = std::min(std::min(0.095f, 0.02f + 0.075f * K) * c.H, std::max(0.0f, rimIn - 8 * px - sOut));
                        const float r = sOut + reach * (1 - (1 - x) * (1 - x));
                        const float a = (1 - x) * (1 - x) * (t0 > 0 ? 0.7f : 1.0f);
                        arc(sg, r, aStart, aEnd, (10.0f + 6.0f * (1 - x)) * px, kFB, 0.25f * a * K);
                        arc(sg, r, aStart, aEnd, std::max(1.0f, (3.5f * (1 - x) + 1.0f) * px), kFHot, 0.8f * a);
                    }
                }
            // ---- the front and the discharges (Charge19o)
            const float env = std::max(n.crackle, 0.85f * std::min(1.0f, n.surgeE / std::max(0.01f, K))) * (0.85f + 0.25f * K);
            const float lvl = std::max(0.0f, std::min(2.0f, k.chargeLight)) * env;
            const float settle = std::max(0.2f, std::min(4.0f, k.surgeSettle));
            if (lvl > 0.01f && dTo > 0.004f && t < run + settle)
            {
                const float fr = std::min(dTo, dFront), bw = sOut - sIn, rim0 = g->R + g->out + g->pad, hIn = sIn - rim0, hOut = sOut - rim0;
                const float hMid = (hIn + hOut) / 2, cellU = cellA * rim0, flash = std::max(0.0f, 1 - t / std::max(0.05f, 0.5f * run));
                const float hz = 20, life = 0.07f;
                const int setLast = static_cast<int>(floorf(t * hz)), setFirst = std::max(0, static_cast<int>(floorf((t - life) * hz)) + 1);
                for (int sg : {-1, 1})
                {
                    const float aFrom = aStart, aFront = aStart + fr * aSpan;
                    const float uA = sg * aFrom * rim0, uB = sg * aFront * rim0, uLo = std::min(uA, uB), uHi = std::max(uA, uB);
                    const float span = (uHi - uLo) / std::max(1.0f, cellU);
                    const float fs = (t < run ? 1.0f : std::max(0.0f, 1 - (t - run) / 0.15f)) * lvl;
                    if (fs > 0.01f) // (the white-hot front across the band and its trail, 1.5 cells behind it from blue to white)
                    {
                        const float aT = std::max(aFrom, aFront - 1.5f * cellA), rm = (sIn + sOut) / 2;
                        for (int s8 = 0; s8 < 8; ++s8)
                        {
                            const float f0 = s8 / 8.0f, f1 = (s8 + 1) / 8.0f, x = (f0 + f1) / 2;
                            const float b0 = aT + (aFront - aT) * f0, b1 = aT + (aFront - aT) * f1;
                            arc(sg, rm, b0, b1, bw + 2 * reachG * 0.8f, kFB, 0.30f * fs * x);
                            arc(sg, rm, b0, b1, bw, x > 0.5f ? kFHot : kFIce, 0.70f * fs * x);
                        }
                        const float hw = std::max(0.004f, 0.22f * cellA);
                        arc(sg, rm, aFront - 3 * hw, aFront + 1.5f * hw, bw + 2 * reachG * 1.5f, kFHot, 0.40f * fs);
                        arc(sg, rm, aFront - hw, aFront + 0.6f * hw, bw + 6 * px, kFW, fs);
                        const P fp = at(sg, aFront, rm);
                        disc(fp, 1.4f * bw, kFB, 0.30f * fs), disc(fp, 0.75f * bw, kFHot, 0.55f * fs), disc(fp, 0.35f * bw, kFW, 0.95f * fs);
                    }
                    if (span < 0.05f)
                        continue;
                    const int N = std::max(1, std::min(72, static_cast<int>(span * std::max(0.0f, std::min(4.0f, k.chargeDensity)) * 1.2f * K + 0.5f)));
                    for (int set = setFirst; set <= setLast; ++set)
                    {
                        const uint32_t hs = static_cast<uint32_t>(n.chSeed) * 7u + 9157u + 7919u * static_cast<uint32_t>(set) + (sg > 0 ? 3301u : 0u);
                        for (int i = 0; i <= N; ++i) // (i == N: the lead, always ending at the front)
                        {
                            auto R = [&](int kq) { return holofx::Hash19g(i * 131 + kq, static_cast<int>(hs)); };
                            const bool lead = i == N, main = lead || i % 3 == 0;
                            if (!main && R(1) < 0.25f)
                                continue;
                            const float lenU = (lead ? 1.4f + 0.8f * R(2) : 0.8f + 1.4f * R(2)) * cellU;
                            float ua, ub;
                            if (lead)
                                ub = uB, ua = uB - sg * lenU;
                            else
                                ua = uA + (uB - uA) * sqrtf(R(3)), ub = ua + (R(4) < 0.8f ? sg : -sg) * lenU;
                            const float ha = hIn + bw * (0.2f + 0.6f * R(5)), hb = hIn + bw * (0.15f + 0.7f * R(6));
                            std::vector<P> uh = ChargeJag({std::max(uLo, std::min(uHi, ua)), ha}, {ub, hb}, main ? 4 : 3, 0.20f, hs * 31u + static_cast<uint32_t>(i));
                            const float hTop = hOut + 0.25f * bw, hLo = hIn - 0.15f * bw;
                            ChargeFit(uh, uLo, uHi, hLo, hTop);
                            std::vector<P> fork;
                            if (R(7) < 0.5f && uh.size() > 4) // (one fork off its middle, out over the band or in under it)
                            {
                                const size_t bk = 1 + static_cast<size_t>((uh.size() - 2) * (0.3f + 0.4f * R(8)));
                                const float du = (ub - ua) * (0.25f + 0.35f * R(9)), th = R(10) < 0.5f ? hTop * 0.9f + hMid * 0.1f : hLo;
                                fork = ChargeJag(uh[bk], {uh[bk].x + du, th}, 3, 0.24f, hs * 37u + static_cast<uint32_t>(i));
                                ChargeFit(fork, uLo, uHi, hLo, hTop);
                            }
                            const float since = t - set / hz, dur = 0.03f, reach = since < dur ? 1 - (1 - since / dur) * (1 - since / dur) : 1.0f;
                            const float wd = (main ? 4.4f : 2.6f) * px, l2 = lvl * (lead ? 1.0f : 0.9f), fl = std::max(flash, lead ? 0.7f : 0.35f);
                            // (in the arch's coordinates - u along the rim by angle, h out from it - to the screen, up to its head)
                            auto draw = [&](const std::vector<P>& p, float wq, float aq) {
                                std::vector<P> s;
                                float tot = 0;
                                for (size_t j = 0; j < p.size(); ++j)
                                {
                                    const float ang = p[j].x / rim0, r = rim0 + p[j].y;
                                    s.push_back({cx + r * sinf(ang), cy - r * cosf(ang)});
                                    if (j)
                                        tot += hypotf(s[j].x - s[j - 1].x, s[j].y - s[j - 1].y);
                                }
                                float head = tot * reach, run2 = 0;
                                std::vector<P> cut{s[0]};
                                for (size_t j = 1; j < s.size() && run2 < head; ++j)
                                {
                                    const float d = hypotf(s[j].x - s[j - 1].x, s[j].y - s[j - 1].y);
                                    if (run2 + d > head)
                                    {
                                        const float f = (head - run2) / std::max(1e-3f, d);
                                        cut.push_back({s[j - 1].x + (s[j].x - s[j - 1].x) * f, s[j - 1].y + (s[j].y - s[j - 1].y) * f});
                                    }
                                    else
                                        cut.push_back(s[j]);
                                    run2 += d;
                                }
                                // (Layers' ribbon, plain: its glow wide and faint in the blue, the body, the hot core - a
                                // neon line splits a path this jagged at every corner into runs too short to draw)
                                if (cut.size() >= 2)
                                {
                                    const float a1 = std::min(1.0f, aq);
                                    q.SoftLine(cut, 0, wq + 2 * 0.006f * c.H, kFB, 0, 0.30f * a1 * q.GlowK(), l->v[kLGlow]);
                                    q.SoftLine(cut, 0, wq, kFBody, 0.6f * fl, 0.95f * a1, l->v[kLStroke]);
                                    q.SoftLine(cut, 0, std::max(1.0f, 0.36f * wq), kFW, 0, a1, l->v[kLStroke]);
                                }
                                return cut.back();
                            };
                            const P end = draw(uh, wd, 0.95f * l2);
                            if (since < dur) // (the head reaching: its spark)
                                disc(end, wd * 2.2f, kFB, 0.35f * l2), disc(end, wd * 0.9f, kFW, 0.95f * l2);
                            if (fork.size() > 1)
                                draw(fork, 0.6f * wd, 0.95f * l2);
                        }
                    }
                }
            }
        }
    }
}

// the bands' life (reticle_view.cpp "bands", "hub", the plate's label): the value just lost held as a dark red block;
// a hit's sparkle redder the lower the shield; under fire, a toned look's lit shield cells read blue by an edge band
// inside each cell's own outline; the hull band's glow swelling with a hull hit; the lit cells' slabs, a dark copy
// dropped toward the screen's bottom edge (HUD 2's own cells: a house's dress draws its own, as reticle_view.cpp's rowS /
// rowH); SHIELDS DOWN beating to hot white with the rim. A slot for each, keyed by what it draws alone, its fading its
// slot's light: one that moves sends none of the others again
void PaintBandsLife(Ctx& c, const reticleview::Geometry* g, const RimAt& rim, const GlowDir& round)
{
    const Own& o = c.m.own;
    const float rr0 = rim.all;
    if (ArchKept* kp = KeptOf(c.e))
    {
        const RimWake& w = kp->wake;
        const RimNow n = RimNowOf(w);
        const RimWakeLook& k = kRimWake;
        const bool down = w.down, dn = ShieldDown(o);
        // (a band's lit run as Meter draws it: whole cells to floor(v x half), the next one at the share left)
        struct Run
        {
            int whole = 0, ghostEnd = 0;
            float part = 0;
        } run[2];
        for (int band = 0; band < 2; ++band)
        {
            const reticleview::Band& b = band ? g->hull : g->shield;
            const Fact<float> val = band ? o.hull : ShieldShown(o, &w);
            const float v = band == 0 && down ? 0.0f : val.Has() && std::isfinite(val.v) ? holo::Clamp01(val.v) : 0.0f, lit = v * b.cells;
            run[band].whole = std::min(b.cells, static_cast<int>(floorf(lit)));
            run[band].part = run[band].whole < b.cells ? floorf((lit - run[band].whole) * 64) / 64 : 0.0f;
            const float gh = n.ghost[band] > v + 0.25f / std::max(1, b.cells) ? n.ghost[band] : 0.0f; // (the value just lost: past the lit cell)
            run[band].ghostEnd = gh > 0 ? std::min(b.cells, static_cast<int>(ceilf(gh * b.cells - 1e-3f))) : 0;
        }
        const archdress::Row* drS = c.in.dress ? c.in.dress->RowOf(0) : nullptr;
        const archdress::Row* drH = c.in.dress ? c.in.dress->RowOf(1) : nullptr;
        const PatternIn* pS = c.in.patterns && c.in.patterns->meter[kPatShield].ok ? &c.in.patterns->meter[kPatShield] : nullptr;
        // (the tone's gate: how far the look's shield tone has left blue - 0 for a blue one, reticle_view.cpp's hk)
        float hk = 0;
        if (pS && pS->tone)
        {
            const float tr = static_cast<float>(pS->tone >> 16 & 255), tg = static_cast<float>(pS->tone >> 8 & 255), tb = static_cast<float>(pS->tone & 255);
            hk = holo::Clamp01(((tr - tb) / std::max(1.0f, std::max(tr, std::max(tg, tb))) + 0.25f) / 0.35f);
        }
        // (a house's cells the same, by its own hold's numbers where its file has one: arch_dress.h Hold, house.underfire.*)
        const archdress::Hold* own = drS && c.in.dress->holdSet ? &c.in.dress->hold : nullptr;
        const uint32_t holdRgb = own ? own->rgb : k.toneBlue;
        const float holdPx = own ? own->bandPx : k.toneBandPx;
        const float fire = o.shield.Has() && !down ? holo::Clamp01(own ? own->alpha : k.toneBand) * (own && own->gate == 1 ? 1.0f : hk) * n.toneFire : 0.0f;
        const float swell = n.flashH; // (of k.hullSwell)
        const float downA = dn && w.hasShield ? holo::Clamp01(n.downA) : 0.0f;
        const float on = dn ? n.on : 0.0f;
        const float lift = pS && o.shield.Has() && !down ? n.lift : 0.0f; // (the grain: the shield's pattern copy)
        // (the shield's band and the ring: the down edge's beat their slots' light; the generator gone: the row burns out from the
        // crown, h2_archnews.h, so many cells a side so far)
        const bool rowGone = ShieldRowGone(*kp), failed = downA > 0.004f && !rowGone;
        const int burnt = RimComesIn(*kp) ? std::min(g->shield.cells, static_cast<int>(w.gen / kRowBurnS * static_cast<float>(g->shield.cells))) : 0;
        auto keyed = [&](int id) {
            Hash h;
            h.I(0x11FE).I(id).F(c.W).F(c.H).F(roundf(g->R * 4)).F(roundf(g->cy * 4)).I(static_cast<int64_t>(c.lookKey));
            return h;
        };
        // (this painter's own families: the sparkle's red on a lit body, the slabs' dark, the tone band's edge and blue, the
        // alarm red, the lost value's dark red)
        constexpr int kFSpark = kFamOwn1, kFSlabS = kFamOwn3, kFSlabH = kFamOwn4;
        constexpr int kFEdge = kFamGroup, kFBlue = kFamHostile, kFAlarm = kFamTrim, kFLost = kFamKeyGrey, kFLight = kFamRed; // (the hull cells' light)
        auto look = [&] {
            Look lk = c.p.LookOf();
            for (int e = 0; e < 2; ++e)
            {
                const CellRim s0 = BaseCell(0), h0 = BaseCell(1); // (the slabs and the swell: HUD 2's own cells' alone)
                lk.fam[kFSpark][e] = Mix(k.sparkRed, 0, k.sparkDark), lk.fam[kFLight][e] = h0.lightRgb;
                lk.fam[kFSlabS][e] = Mix(s0.bodyRgb, 0, k.slabDark), lk.fam[kFSlabH][e] = Mix(h0.bodyRgb, 0, k.slabDark);
                lk.fam[kFEdge][e] = Mix(holdRgb, 0xFFFFFF, own ? own->edgeWhite : 0.30f), lk.fam[kFBlue][e] = holdRgb, lk.fam[kFAlarm][e] = kAlarmRed;
                lk.fam[kFLost][e] = k.lostBlock;
            }
            return lk;
        };
        // a band's lit run in one of its lights (two slots from `id`): its whole cells at `light`, the next one at its lit share
        // of that, each its slot's light - so a light that fades and a share that creeps (a shield recharging) paint nothing;
        // painted again when the run's end crosses into another cell or the light comes or goes
        // (`slots`: its whole cells in so many, each every so-many-th cell: a run that stands lit in every frame - the slabs - sends the
        // slot of the cell that filled or emptied, not itself)
        auto runLit = [&](int id, int band, float light, auto&& cell, int slots = 1) {
            const Run& r = run[band];
            const int segs = (band ? g->hull : g->shield).cells;
            for (int slot = 0; slot <= slots; ++slot)
            {
                const int end = slot == slots, had = end ? r.whole : r.whole > slot ? (r.whole - 1 - slot) / slots + 1 : 0;
                const bool lit = light > 0.004f && (end ? r.part > 0 : had > 0);
                Lists* l = c.Own(keyed(id + end).I((band ? drH : drS) != nullptr).I(end ? 0 : slot).I(lit ? had : -1).h, end ? light * r.part : light);
                if (!l || !lit)
                    continue;
                const Look lk = look();
                Painter q = c.p.With(*l, lk);
                q.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
                GlowDirAs alongQ(q, round);
                const std::vector<CellShape>& cells = CellsOf(c, band);
                if (cells.size() < static_cast<size_t>(2 * segs))
                    continue;
                for (int side = 0; side < 2; ++side)
                    for (int i = end ? r.whole : slot; i < (end ? r.whole + 1 : r.whole); i += end ? 1 : slots)
                        cell(q, *l, cells, static_cast<size_t>(side * segs + i));
                q.CutHole(*l);
            }
        };
        // (a shield cell held blue under fire: its outline's edge, then the blue band inside it)
        auto blueBand = [&](Painter& q, const CellShape& cs, std::vector<V>& into) {
            if (cs.outline.size() < 3)
                return;
            const std::vector<P> ring = InsideRing(cs.outline);
            const float rim = std::max(1.0f, 0.0016f * c.H), bw = std::max(1.5f, holdPx * c.H / 1080);
            q.SoftLine(ring, -rim / 2, rim, kFEdge, 0, 1, into);
            q.SoftLine(ring, -(rim + bw / 2), bw, kFBlue, 0, 1, into);
        };
        for (int band = 1; band >= 0; --band) // (the shield's last: its beat and the ring's one run of the same light)
        {
            const reticleview::Band& b = band ? g->hull : g->shield;
            const archdress::Row* dr = band ? drH : drS;
            const Run& r = run[band];
            const bool red = band == 0 && failed, has = (band ? o.hull : o.shield).Has();
            // the slabs: what shows of each under its lit cell, from the cell's inner edge down - the cell's light is added, so
            // none of it lies under the body - its lowest point at most on the screen's bottom edge
            runLit(10 + band * 2, band, !dr && has ? 1.0f : 0.0f, [&](Painter& q, Lists& l, const std::vector<CellShape>& cells, size_t at) {
                constexpr size_t kP = reticleview::kPer;
                const std::vector<P>& o2 = cells[at].outline;
                if (o2.size() != 2 * kP)
                    return;
                const bool first = hypotf(o2[0].x - b.edge.cx, o2[0].y - b.edge.cy) < hypotf(o2[kP].x - b.edge.cx, o2[kP].y - b.edge.cy);
                const P* in = &o2[first ? 0 : kP];
                float low = -1e9f;
                for (size_t j = 0; j < kP; ++j)
                    low = std::max(low, in[j].y);
                const float dy = std::max(0.0f, std::min(std::max(2.0f, k.slabDeep * c.H), g->edgeY - low));
                for (size_t j = 0; j + 1 < kP; ++j)
                    q.Fill({in[j], in[j + 1], {in[j + 1].x, in[j + 1].y + dy}, {in[j].x, in[j].y + dy}}, band ? kFSlabH : kFSlabS, 0, k.slabAlpha, l.v[kLBed]);
            }, 7);
            // the value just lost (`gone`, its cells past the lit run), or the failed band
            const int gone0 = r.whole + (r.part > 0 ? 1 : 0), gone1 = std::min(b.cells, r.ghostEnd);
            const bool gone = !red && has && gone1 > gone0 && !(band == 0 && rowGone);
            // (the block just lost, edged in the alarm red - k.lostBlock - as the break's: its cells in three slots, each every third
            // one, so the cell that is lost next sends itself and not the block)
            for (int slot = 0; slot < 3; ++slot)
            {
                const int first = gone0 + ((slot - gone0) % 3 + 3) % 3, n3 = gone && gone1 > first ? (gone1 - 1 - first) / 3 + 1 : 0;
                Lists* l = c.Own(n3 ? keyed(band).I(0x60).I(dr != nullptr).I(first).I(n3).h : 1);
                if (constexpr size_t room = 4 * 2 * reticleview::kPer * 9; l && l->v[kLInk].capacity() < room) // (two cells a side, a fill and a line round each, once)
                    l->v[kLInk].reserve(room);
                const std::vector<CellShape>* cells = l && n3 ? &CellsOf(c, band) : nullptr;
                if (!cells || cells->size() < static_cast<size_t>(2 * b.cells))
                    continue;
                const Look lk = look();
                Painter q = c.p.With(*l, lk);
                q.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
                GlowDirAs alongQ(q, round);
                const float edge = std::max(1.0f, k.downRim * c.H);
                for (int side = 0; side < 2; ++side)
                    for (int i = first; i < gone1; i += 3)
                    {
                        const CellShape& cs = (*cells)[static_cast<size_t>(side * b.cells + i)];
                        if (cs.outline.size() < 3)
                            continue;
                        for (const std::vector<P>& pp : cs.parts)
                            q.Fill(pp, kFLost, 0, 1, l->v[kLInk]);
                        q.SoftLine(InsideRing(cs.outline), -edge / 2, edge, kFAlarm, 0, 1, l->v[kLInk]);
                    }
                q.CutHole(*l);
            }
            // the failed band, in two slots: its cells, all of them (or what is left of it burning), and over them the block of the value
            // lost at the break (`part2`), opaque - so that block's cells going send nothing of the others
            for (int part2 = 0; part2 < 2; ++part2)
            {
                const bool some = red && has && (!part2 || (!burnt && r.ghostEnd > 0));
                Lists* l = c.Own(some ? keyed(band).I(0x61 + part2).I(dr != nullptr).I(part2 ? r.ghostEnd : burnt).h : 1, burnt ? 1.0f : downA);
                if (!l || !some)
                    continue;
                const Look lk = look();
                Painter q = c.p.With(*l, lk);
                q.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
                GlowDirAs alongQ(q, round);
                const std::vector<CellShape>& cells = CellsOf(c, band);
                const int segs = b.cells;
                if (cells.size() < static_cast<size_t>(2 * segs))
                    continue;
                // (none of it lit) the value lost at the break, the cells next to the crown, a dark red block over everything the break lays on
                // the band (C2: opaque on every ground), every other empty cell a faint red fill; each outlined in the alarm red
                const size_t lost = static_cast<size_t>(std::min(segs, r.ghostEnd)), half = static_cast<size_t>(segs);
                auto part = [&](size_t from, size_t to) { return CellsBox(cells, from, to, kp->cells.box.cx, kp->cells.box.cy); };
                if (burnt > 0) // (what is left of it, its burning end white-hot)
                {
                    Look hot = lk;
                    hot.fam[kFSpark][0] = hot.fam[kFSpark][1] = 0xFFE6C0;
                    Painter qh = c.p.With(*l, hot);
                    qh.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
                    const size_t at = static_cast<size_t>(burnt);
                    for (size_t side = 0; side < 2 && at < half; ++side)
                    {
                        const ArcBox left = part(side * half + at, side * half + half), end = part(side * half + at, side * half + at + 1);
                        CellsLit(q, *kp, kCellBodies, kFAlarm, 0.55f, l->v[kLCells], left), CellsLit(q, *kp, kCellDownRims, kFAlarm, 1, l->v[kLCells], left);
                        CellsLit(qh, *kp, kCellBodies, kFSpark, 1, l->v[kLInk], end), CellsLit(qh, *kp, kCellRims, kFSpark, 1, l->v[kLCells], end);
                    }
                    continue;
                }
                if (part2)
                {
                    ArcBox gone = part(0, lost);
                    const ArcBox other = part(half, half + lost);
                    gone.t0 = std::min(gone.t0, other.t0), gone.t1 = std::max(gone.t1, other.t1);
                    CellsLit(q, *kp, kCellBodies, kFLost, 1, l->v[kLInk], gone);
                    CellsLit(q, *kp, kCellDownRims, kFAlarm, k.downHollow, l->v[kLInk], gone);
                }
                for (size_t side = 0; side < 2 && !part2; ++side)
                {
                    const ArcBox empty = part(side * half, side * half + half);
                    CellsLit(q, *kp, kCellBodies, kFAlarm, k.downFill, l->v[kLCells], empty);
                    CellsLit(q, *kp, kCellDownRims, kFAlarm, k.downHollow, l->v[kLCells], empty);
                }
            }
        }
        // the generator destroyed: the dead row trying to return, its cells' outlines in amber (RimNow::genTry)
        // (its row gone: so much of it from the crown, jogged aside, another each picture - h2_archnews.h TryAt)
        float reach = 1, aside = 0;
        if (rowGone && n.genTry > 0)
            TryAt(n.at, reach, aside);
        Pose jog;
        jog.x0 = aside * c.u;
        if (Lists* l = c.Own(keyed(28).I(n.genTry > 0).F(n.genTry > 0 ? reach : 0).h, n.genTry, jog); l && n.genTry > 0)
        {
            Look lk = c.p.LookOf();
            lk.fam[kFAlarm][0] = lk.fam[kFAlarm][1] = kAmberRgb;
            Painter q = c.p.With(*l, lk);
            q.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
            const size_t half = static_cast<size_t>(g->shield.cells);
            for (size_t side = 0; side < 2 && CellsOf(c, 0).size() >= 2 * half; ++side)
            {
                const size_t part = std::max<size_t>(1, static_cast<size_t>(reach * static_cast<float>(half) + 0.5f));
                const ArcBox row = CellsBox(CellsOf(c, 0), side * half, side * half + std::min(half, part), kp->cells.box.cx, kp->cells.box.cy);
                CellsLit(q, *kp, kCellDownRims, kFAlarm, 1, l->v[kLCells], row);
                CellsLit(q, *kp, kCellBodies, kFAlarm, 0.22f, l->v[kLCells], row);
            }
        }
        if (const std::vector<CellShape>& cells = CellsOf(c, 0); n.gen && rowGone && cells.size() > 1) // (its stumps' sparks: h2_archnews.h StumpAt)
        {
            const ArcBox row = CellsBox(cells, cells.size() / 2, cells.size(), g->cx, g->cy);
            PaintSparks(c, rim, n, std::max(fabsf(row.t0), fabsf(row.t1)));
        }
        else
            PaintSparks(c, rim, RimNow(), 0);
        // the rows' news (h2_archnews.h): low ones flashing, full again
        {
            const ArchBeat* beat = c.e.life ? c.e.life->arch : nullptr;
            for (int i = 0; i < kArchRows; ++i)
            {
                auto cells = [&] {
                    if (i < 2)
                        return CellsOf(c, i);
                    std::vector<CellShape> own;
                    for (const std::vector<P>& q : i == kRowEngine ? BandCells(g->meter, g->meterOff, g->meterW, g->meterN)
                                                                   : c.in.archFin->bandRim == 2 ? ArchFinBandCells(*c.in.archFin, *g, kp->dressed.lift) : BandCells(g->energy))
                        own.push_back({{q}, q});
                    return own;
                };
                const int segs = i == kRowShield ? g->shield.cells : i == kRowHull ? g->hull.cells : i == kRowEngine ? g->meterN / 2 : g->shield.cells;
                RowNews r;
                r.id = i;
                if (beat && !(i == kRowShield && rowGone) && (i < kRowEngine || c.in.archFin)) // (which rows count: h2_life.cpp RowShares)
                    r.low = beat->low[i], r.full = beat->full[i], r.lit = static_cast<int>(ceilf(std::max(0.0f, beat->row[i].last) * segs));
                PaintRow(c, rim, r, cells);
            }
        }
        PaintShip(c, kp->shipPic, rim, kp->ship.now, c.e.life);
        // the hull band's glow swelling with a hull hit
        runLit(20, 1, swell, [&](Painter& q, Lists& l, const std::vector<CellShape>& cells, size_t at) {
            q.EventGlow(cells[at].parts, kFLight, k.hullSwell, l.v[kLGlow]);
        });
        // the grain's hit lift (reticle_view.cpp grainA: the copy's light x (1 + grainLift x lift), 1 at most): a second copy
        // over the lit cells' own, at the light that brings the two to it
        float lifted = 0;
        if (lift > 0.02f)
        {
            const float a0 = LitAlpha(MotifOfBand(c, 0, drS, pS->tile.tex));
            lifted = a0 < 0.999f ? holo::Clamp01(1 - (1 - std::min(1.0f, a0 * (1 + k.grainLift * lift))) / (1 - a0)) : 0.0f;
        }
        CellPattern copy; // (read by the first cell painted with it; a frame painting none reads none)
        int copied = -1;
        auto grain = [&](Painter& q, const std::vector<CellShape>& cells, size_t at, std::vector<V>& into) {
            std::string said;
            if (copied < 0)
                copied = BandPattern(c, 0, drS, cells, g->shield.edge.cx, g->shield.edge.cy, copy, said) ? 1 : 0, copy.lit |= 0xFF000000u;
            PatternAs as(q, copied ? &copy : nullptr);
            q.PatternOver(cells[at].parts, cells[at].outline, into, 1);
        };
        runLit(22, 0, lifted, [&](Painter& q, Lists& l, const std::vector<CellShape>& cells, size_t at) { grain(q, cells, at, l.v[kLInk]); });
        // a toned shield's lit cells read blue under fire: the outline's edge, then the blue band inside it
        runLit(24, 0, fire, [&](Painter& q, Lists& l, const std::vector<CellShape>& cells, size_t at) { blueBand(q, cells[at], l.v[kLInk]); });
        // a hit's sparkle redder the lower the shield (OW 22 Nov: "make it redder the lower the shields go"; proto86 fl_sh_run:
        // toward the spark's red, mixed, from half the shield down to a quarter): the lit cells' bodies, the equipment's pattern
        // on them again, the blue band inside each (OW 29 Nov "Wide band": a cell that leaves blue under fire still reads as the
        // shield's)
        const float sv = o.shield.Has() && std::isfinite(o.shield.v) ? holo::Clamp01(o.shield.v) : 1.0f;
        const float spark = down ? 0.0f : n.lift * holo::Clamp01((k.sparkFrom - sv) / std::max(0.01f, k.sparkFrom - k.sparkFull));
        runLit(26, 0, spark, [&](Painter& q, Lists& l, const std::vector<CellShape>& cells, size_t at) {
            for (const std::vector<P>& pp : cells[at].parts)
                q.Fill(pp, kFSpark, 0, 1, l.v[kLInk]);
            if (pS)
                grain(q, cells, at, l.v[kLInk]);
            blueBand(q, cells[at], l.v[kLInk]);
        });
        // SHIELDS DOWN on the plate in the alarm red, beating to hot white with the rim's beat (holofx::Words19h): the red
        // words, then the same letters bare and hot over them, their slot's light the beat
        // (the generator destroyed: SHIELDS DESTROYED, dark words on a solid block in the alarm red, steady - OW 903)
        for (int hot = 0; hot < 2; ++hot)
        {
            const bool stand = dn && (!hot || on > 0);
            Lists* l = c.Own(keyed(3 + hot).I(stand).I(n.gen).h, stand && hot ? on : 1.0f);
            if (!hot && l) // (the red slot made again: what it holds; kept, it holds what it held)
                kp->downDrew = false;
            if (!l || !stand)
                continue;
            const PlateGeo pq = PlateOf(c, RimGeo(c, *g));
            if (!hot && pq.rM > 4 * pq.hh)
                kp->downDrew = true;
            if (pq.rM > 4 * pq.hh)
            {
                Look lk = look();
                (hot ? lk.dark : lk.tint) = hot ? holofx::kWordsHot19h : kAlarmRed; // (tone 1, the bare letters: the look's dark)
                Painter q = c.p.With(*l, lk);
                q.Into({g->cx - rr0, g->cy - rr0, g->cx + rr0, c.H});
                const ArcAs arc(q, pq.cx, pq.cy);
                const P at = pq.At(-pq.mid - kArch.downGap * c.H);
                if (n.gen)
                {
                    const float r0 = pq.rM - pq.hh * 0.82f, r1 = pq.rM + pq.hh * 0.82f, a0 = pq.ta + pq.hh * 0.4f / pq.rM, a1 = -pq.mid * 0.6f / pq.rM;
                    constexpr int kSteps = 8;
                    for (int i = 0; i < kSteps; ++i)
                    {
                        const float t0 = a0 + (a1 - a0) * i / kSteps, t1 = a0 + (a1 - a0) * (i + 1) / kSteps;
                        auto pt = [&](float r, float t) { return P{pq.cx + r * sinf(t), pq.cy - r * cosf(t)}; };
                        q.Fill({pt(r1, t0), pt(r1, t1), pt(r0, t1), pt(r0, t0)}, kFAlarm, 0, 1, l->v[kLInk]);
                    }
                    q.Word(at.x, at.y, L"SHIELDS DESTROYED", pq.nsz, "rm", 1, 1);
                    continue;
                }
                q.Word(at.x, at.y, L"SHIELDS DOWN", pq.nsz, "rm", 1, hot ? 1 : 2);
            }
        }
    }
}

// the arch at rest: its glass, the plate, the two bands' cells, the inner meter, the energy band
void PaintMeters(Ctx& c, const reticleview::Geometry* g, const int (&overs)[3])
{
    const Own& o = c.m.own;
    if (c.chrome)
    {
        // the glass (ArchFinLook::glass: dark, from the rim down to the screen's bottom edge) and its rim (the
        // calm frame's light along the path's outer offset, r10's dress: "the rim as an emitter")
        {
            const ArchKept& kk = *KeptOf(c.e); // (where the rim ends up: its way in is its own slots')
            const float o = RimOffOf(kk, ShieldRowGone(kk) ? 1.0f : 0.0f), rr = g->R + o - g->rimW / 2, ce = (g->cy - g->edgeY) / (g->R + o);
            const float te = acosf(std::max(-1.0f, std::min(1.0f, ce)));
            constexpr int kSteps = 24; // (few points, OW 1224: 48 cost 1,500 kept vertices more for no visible change at 1080)
            std::vector<P> rim;
            for (int i = 0; i <= kSteps; ++i)
            {
                const float t = -te + 2 * te * i / kSteps;
                rim.push_back({g->cx + rr * sinf(t), g->cy - rr * cosf(t)});
            }
            std::vector<V>& dim = c.p.Out().v[kLDim];
            for (int i = 0; i < kSteps; ++i)
            {
                const P a = rim[static_cast<size_t>(i)], b = rim[static_cast<size_t>(i) + 1];
                c.p.Fill({a, b, {b.x, g->edgeY}, {a.x, g->edgeY}}, kColDark, 0, c.in.archFin ? c.in.archFin->glass : ArchFinLook::kGlass, dim);
            }
            if (c.in.archFin && c.in.archFin->glassLight > 0 && c.p.LookOf().raster > 0) // (the panels' own light through it: under the cells' bodies)
                c.p.Raster(rim, true, c.in.archFin->glassLight);
            // the field under the rows in the house's material (archdress::Dress::field): the glass inside the hull row's inner
            // edge, down to the bottom edge, the ship circle cut out; laid over in the beds' layer, ahead of the cells' beds in
            // its run: never lit by the arch's life (the light layer: a hit heated it, BD's red 94 -> 148), and not in the dim
            // layer, whose bodies the wash-out guard takes (its fallback's multiply would darken the field's glass twice)
            // (Dark Mode: none, a ground of its own colour as any panel's)
            if (const archdress::Dress* d = c.in.dress; d && d->field && d->fieldAlpha > 0 && !(c.p.LookOf().edge > 0))
            {
                const holo::EdgeBand& he = g->hull.edge;
                const float fe = acosf(std::max(-1.0f, std::min(1.0f, (he.cy - g->edgeY) / he.rIn)));
                Look lk = c.p.LookOf();
                lk.fam[kFamOwn1][0] = lk.fam[kFamOwn1][1] = d->field;
                Painter q = c.p.With(lk);
                const HoleAs cut(q, HubHole(*g, 0));
                std::vector<V>& under = q.Out().v[kLBed];
                const size_t from = under.size();
                P a{he.cx + he.rIn * sinf(-fe), he.cy - he.rIn * cosf(-fe)};
                for (int i = 1; i <= kSteps; ++i)
                {
                    const float t = -fe + 2 * fe * i / kSteps;
                    const P b{he.cx + he.rIn * sinf(t), he.cy - he.rIn * cosf(t)};
                    q.Fill({a, b, {b.x, g->edgeY}, {a.x, g->edgeY}}, kFamOwn1, 0, d->fieldAlpha, under);
                    a = b;
                }
                q.CutHole(under, from);
            }
        } // (the rim's line and the ship circle's: their own slots above)
        if (!c.in.archFin)
            c.e.pending.push_back("energy band (weapon energy: its look not decided, reticle_view.h:23)");
        else if (c.in.archFin->energy && c.in.archFin->bandRim == 1 && !g->energyBand)
            c.e.pending.push_back("energy band R1 (asked: no solver handed in, FrameIn::archSolveAt)");
        if (c.in.archFin && c.in.archFin->ladder && !c.in.archSolveAt)
            c.e.pending.push_back("the slot's room (no solver handed in to grow the arch, FrameIn::archSolveAt)");
        if (!c.in.patterns) // (handed: each band says its own below, drawn or its fallback)
            c.e.pending.push_back("the cells' patterns (the flown ship's equipment effects, arch.pattern.source: none handed in, FrameIn::patterns)");
        c.e.drew.push_back("the rim awake: its heat toward the alarm red by the hits' strength, the alarm's and the restore's strokes with their blooms, the failed shield's beat and the recharge's blue from the crown (reticle_view.cpp's)");
        c.e.drew.push_back("the bands' bursts: each lost cell bursting away, the break's two waves round the arch (reticle_view.cpp DrawBursts, the plain stand-in)");
        c.e.drew.push_back("the bands' life: the value just lost as a dark red block, a hit's sparkle redder the lower the shield, a toned shield's blue edge band under fire, the hull's glow swelling, the lit cells' slabs, the shield grain's hit lift, the failed shield's beat on its band and SHIELDS DOWN; the cells ending on the ship circle's rim");
        c.e.drew.push_back("a shield battery's supercharge: the surge's halo, rims and waves, the front and its discharges, the band lit up to the front (reticle_view.cpp Surge19p, Charge19o)");
        if (!c.in.archFin) // (with the arch finish's look: the slot and the meter by the engine's state, h2_arch12.h)
        {
            c.e.pending.push_back("row state word");
        }
        if (o.speed.IsUnknown())
            c.Unknown("own.speed");
        if (o.throttle.IsUnknown())
            c.Unknown("own.throttle");
    }
    // the plate: the arch's words block, so that one coming or going sends itself and not the arch
    Ctx cw = c.Words();
    if (c.w && PlateNowOf(c.e).Shown())
        Plate(cw, RimGeo(cw, *g));
    // the bands' cells: the house's dress where it has a row for the band (its shapes), else HUD 2's own
    for (int band = 0; band < 2; ++band)
    {
        const reticleview::Band& b = band ? g->hull : g->shield;
        const archdress::Row* dr = c.in.dress ? c.in.dress->RowOf(band) : nullptr;
        std::vector<CellShape> cells;
        bool dressed = false;
        if (c.chrome)
            cells = CellsOf(c, band, &dressed);
        CellPattern pat;
        std::string said;
        const bool patterned = c.chrome && BandPattern(c, band, dr, cells, b.edge.cx, b.edge.cy, pat, said);
        if (c.chrome && band == 0 && ShieldRowGone(*KeptOf(c.e))) // (burnt out with its generator: the row is not drawn, its pattern with it)
            cells.clear(), said += said.empty() ? "" : " (the row itself gone with its generator)";
        if (!said.empty())
            (patterned ? c.e.drew : c.e.pending).push_back(said);
        SlidePattern(c, band, c.chrome, patterned ? &pat : nullptr);
        PatternAs pa(c.p, patterned ? &pat : nullptr);
        // the lit cells as outlines (CellRim: the dress row's rim, glow and body light, or HUD 2's own)
        CellRim rim = BaseCell(band);
        if (dressed)
        {
            // (the row's rim is written as paint over the body; here it is light added to it: the base's measured share of that)
            rim.px = dr->rimPx, rim.alpha *= dr->rimAlpha, rim.glowPx = dr->glowPx, rim.glowAlpha = dr->glowAlpha;
            rim.shadeIn = dr->shadeIn, rim.shadeOut = dr->shadeOut, rim.bodyRgb = dr->bodyRgb, rim.bodyAlpha = dr->bodyAlpha;
            rim.over = true, rim.bodyLight = dr->bodyLight; // (laid over, its own light: as the row says, arch_dress.h)
            rim.rows = false, rim.lightRgb = 0;
        }
        rim.cx = b.edge.cx, rim.cy = b.edge.cy, rim.rIn = b.edge.rIn, rim.rOut = b.edge.rOut;
        RimAs ra(c.p, &rim);
        const ArchKept* kw = KeptOf(c.e);
        // (the cells' material marks, CellShape::marks: laid by the meter, unlit in its kept block, lit in its slot)
        Meter(c, band, cells, true, band ? kFamHull : kFamShield, band ? o.hull : ShieldShown(o, kw ? &kw->wake : nullptr), band ? "own.hull" : "own.shield", 0, overs[band]);
        if (c.chrome && (band ? o.hull : o.shield).IsUnknown()) // (its part: the band along the arc, whatever the house's cells)
            c.UnknownAt(band ? "own.hull" : "own.shield", WordSlot(c, *g, BandPart(b.st, b.off, b.width, b.cells, band ? kFamHull : kFamShield, band ? "HULL" : "SHIELD", *g)));
    }
    // the inner meter: the throttle's cells (reverse: its share; reticle_view.cpp Emit "the meter"), with patterns handed the
    // engine's looks in them (EnginePattern: made with the chrome; another paint shows the face of the engine's state)
    Fact<float> thr = o.throttle;
    if (thr.Has())
        thr.v = fabsf(thr.v);
    // (the arch finish's look: the meter shows the engine state's own value in its family - h2_arch12.h ArchFinMeter)
    int thrFam = kFamThrottle;
    if (c.in.archFin)
        ArchFinMeter(*c.in.archFin, c.m, thr, thrFam, g->meterN, RimFx(c.e.life));
    {
        std::vector<CellShape> cells;
        CellPattern pat;
        CellRim side;
        bool patterned = false;
        if (c.chrome)
        {
            const std::vector<std::vector<P>> own = BandCells(g->meter, g->meterOff, g->meterW, g->meterN);
            side = LightSide(*g, own, true);
            for (const std::vector<P>& q : own)
                cells.push_back({{q}, q});
            c.e.patternBox = 0;
            std::string said;
            patterned = EnginePattern(c, cells, g->cx, g->cy, pat, said);
            if (!said.empty())
                (patterned ? c.e.drew : c.e.pending).push_back(said);
        }
        else if (c.e.patternBox)
            c.p.AtlasOf().PatternShow(c.e.patternBox, EngineFaceOf(o));
        SlidePattern(c, 2, c.chrome, patterned ? &pat : nullptr);
        CellPattern plain; // (no engine's look in them: their own light)
        (patterned ? pat : plain).side = &side;
        PatternAs pa(c.p, patterned ? &pat : &plain);
        // (a state of another family: the kept cells stay the throttle's, unlit, and its lit run is a live slot over them -
        // ArchFinMeterLight - so a state change never re-sends the arch)
        const bool other = c.in.archFin && thrFam != kFamThrottle;
        Fact<float> kv = thr;
        if (other && kv.Has())
            kv.v = 0;
        Meter(c, 2, cells, true, kFamThrottle, kv, "own.throttle", 0, overs[2]);
        if (c.in.archFin) // (always its slot: the slots are by place)
            ArchFinMeterLight(c, other && thr.Has() ? BandCells(g->meter, g->meterOff, g->meterW, g->meterN) : std::vector<std::vector<P>>(),
                              other ? thr : Fact<float>(), thrFam);
    }
    if (c.chrome && o.throttle.IsUnknown())
        c.UnknownAt("own.throttle", WordSlot(c, *g, BandPart(g->meter, g->meterOff, g->meterW, g->meterN, kFamThrottle, "THROTTLE", *g)));
    // the energy band (the arch finish's option, h2_arch12.h: a third band of the arch's cells, POWER, as present as the
    // others - OW 1245), solved with the arch (archSolveBand)
    if (c.in.archFin && c.in.archFin->energy && (c.in.archFin->bandRim == 2 || g->energyBand))
    {
        std::vector<std::vector<P>> cells;
        if (c.chrome)
        {
            cells = c.in.archFin->bandRim == 2 ? ArchFinBandCells(*c.in.archFin, *g, KeptOf(c.e)->dressed.lift) : BandCells(g->energy);
            char b[128];
            snprintf(b, sizeof b, "arch12 energy band R%d: %d cells a side, %.1f px high (shield band %.1f px)", c.in.archFin->bandRim,
                     static_cast<int>(cells.size() / 2), c.in.archFin->bandRim == 2 ? c.in.archFin->bandK * g->shield.width : g->energy.width,
                     g->shield.width);
            c.e.drew.push_back(b);
        }
        CellPattern glow; // (no picture: the side its cells' glow leaves to)
        const CellRim side = LightSide(*g, cells, c.in.archFin->bandRim != 2);
        glow.side = &side;
        PatternAs pa(c.p, &glow);
        Meter(c, 3, cells, true, kFamPower, o.power, "own.power");
    }
}

// the speed row (reticle_view.cpp Row, holo_fx.h RowPlaces): the speed right-aligned on its four places, the unit after
// them, the throttle number before them, all on the crown's baseline; where it stands
ArchRow PaintSpeedRow(Ctx& c, const reticleview::Geometry* g)
{
    const Own& o = c.m.own;
    holofx::Row18 r;
    float slot = 0;
    const ArchRow arow = RowOf(*g, c.p, &r, &slot);
    const float sz = arow.sz, lab = arow.lab, y = arow.yFig, yl = arow.y;
    {
        VoiceAs vo(c.p, kWide); // (type_scheme.tsv "Speed row: speed" Wide, "unit" Quiet, "throttle" Body)
        // CRUISE ENDS (h2_arch12.h ArchFinSlow, OW 1056 "on the arch's speed"): while the ship slows out of cruise the figure
        // wears cruise's own colour (its slot state's, arch.tsv) and eases back to its own with the speed - its own light and
        // the cruise colour's cross-fade, the same figure in the same place
        const ArchKept* kp = KeptOf(c.e);
        const float slow = kp && c.in.archFin ? ArchFinSlow(kp->carry, c.m) : 0.0f;
        if (o.speed.Has())
        {
            const std::wstring fig = std::to_wstring(static_cast<int>(fabsf(o.speed.v) + 0.5f));
            c.Live(r.place[3] + slot / 2, y, fig, sz, "rm", slow > 0 ? 1 - slow : 1.0f);
            if (slow > 0)
                c.Live(r.place[3] + slot / 2, y, fig, sz, "rm", slow, 10 + c.in.archFin->st[kEngCruise].fam);
        }
    }
    if (c.chrome && o.speed.IsUnknown()) // (its part: the speed's four places, a capital high on the row's middle)
        c.UnknownAt("own.speed", WordSlot(c, *g, {kPartNumber, r.place[0] - slot / 2, y - 0.36f * sz, r.place[3] + slot / 2, y + 0.36f * sz, kFamIce, "SPEED"}));
    if (c.chrome && o.speedUnit.IsUnknown())
        c.Unknown("own.speed_unit");
    if (c.chrome && o.speed.Has() && o.speedUnit.Has()) // (no speed drawn: no unit either)
    {
        VoiceAs vo(c.p, kQuiet);
        c.p.Word(r.unitX, yl, o.speedUnit.v, lab, "lm", 0.75f);
    }
    if (o.throttle.Has() && !c.in.archFin) // (the finish's look: THROTTLE n% in its slot instead)
        c.Live(r.wordRight, yl, Pct(fabsf(o.throttle.v)), lab, "rm");
    return arow;
}
} // namespace

bool ArchDrewDown(const ElementOut& e)
{
    const ArchKept* k = e.row && e.row->kind == kElArch ? KeptOf(e) : nullptr;
    return k && k->downDrew;
}
} // namespace h2
