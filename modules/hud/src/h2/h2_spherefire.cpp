// What flies at the own ship on the threat sphere (h2_spherefire.h).
#include "h2_spherefire.h"

#include "h2_model.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
constexpr float kPi = 3.14159265f;
float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v == v ? v : 0; }
float Grid(float v) { return exp2f(roundf(log2f(std::max(1.0f, v)) * 8) / 8); } // (the sizes a shape is painted at: few)
float Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Along(const V3& p, const V3& v, float t) { return {p.x + v.x * t, p.y + v.y * t, p.z + v.z * t}; }
float Long(const V3& v) { return sqrtf(Dot(v, v)); }
bool Read(const Vec3& v, V3& out)
{
    if (!v.x.Has() || !v.y.Has() || !v.z.Has())
        return false;
    out = {v.x.v, v.y.v, v.z.v};
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
}
// a soft light round a point: full in its middle, nothing at its edge
void Glow(Painter& q, P c, float along, float across, int fam, float white, float a, std::vector<V>& into)
{
    constexpr int kN = 8;
    const float wide = sqrtf(std::max(1.0f, q.GlowK())); // (its middle is near whole already: more glow reaches farther)
    a *= std::min(1.0f, q.GlowK()), along *= wide, across *= wide;
    if (!(a > 0))
        return;
    std::vector<P> pts{c};
    for (int i = 0; i <= kN; ++i)
        pts.push_back({c.x + cosf(2 * kPi * i / kN) * along, c.y + sinf(2 * kPi * i / kN) * across});
    const size_t from = into.size();
    q.Fill(pts, fam, white, a, into);
    for (size_t i = from; i < into.size(); ++i)
        if ((i - from) % 3)
            into[i].col &= 0xFFFFFFu;
}
std::vector<P> Round(float r, int n)
{
    std::vector<P> p;
    for (int i = 0; i <= n; ++i)
        p.push_back({r * sinf(2 * kPi * i / n), -r * cosf(2 * kPi * i / n)});
    return p;
}
// a flying drop of light, its round head's middle at 0, 0, its tail `len` behind it, thin and dark there
void Streak(Painter& q, float len, float w, int fam, float white, float a, std::vector<V>& into)
{
    std::vector<P> pts{{-len, 0}};
    for (int i = 0; i <= 6; ++i)
        pts.push_back({0.5f * w * sinf(kPi * i / 6), 0.5f * w * cosf(kPi * i / 6)});
    const size_t from = into.size();
    q.Fill(pts, fam, white, a, into);
    for (size_t i = from; i < into.size(); i += 3) // (a fan from its tail's end)
        into[i].col &= 0xFFFFFFu;
}
std::vector<P> HeadShape(float len, int kind)
{
    const float s = kind == kShotTorpedo ? 1.2f : 1.0f, l = len * s;
    if (kind == kShotMine) // (a still star)
    {
        std::vector<P> p;
        for (int i = 0; i < 12; ++i)
        {
            const float r = (i % 2 ? 0.26f : 0.5f) * l, a = kPi * i / 6;
            p.push_back({r * cosf(a), r * sinf(a)});
        }
        return p;
    }
    // (its middle at 0, 0)
    return {{0.5f * l, 0}, {-0.5f * l, 0.46f * l}, {-0.24f * l, 0}, {-0.5f * l, -0.46f * l}};
}
} // namespace

void PaintFire(Painter& q, const FirePart& p, float u, Lists& o)
{
    const float edge = std::max(1.5f, 1.5f * u);
    // (its dark edges in its own layer, under its light: in the dim one the wash-out guard would hold them at full over a bright scene)
    // (what lands and the missiles lie over the threats' models, whose layer is drawn after the inks': in the words')
    std::vector<V>& ink = o.v[p.kind >= kFireSpark ? kLWords : kLInk];
    switch (p.kind)
    {
    case kFireBolt: // its head at 0, 0
    case kFireHollow:
    {
        const float l = p.a, w = p.b;
        Glow(q, {-0.25f * l, 0}, 0.85f * l, 1.6f * w + 3 * u, kFamFrame, 0, 0.75f, o.v[kLLight]);
        Streak(q, l + edge, w + 2 * edge, kColDark, 0, 0.8f, ink); // (its tail runs out: a streak, not a bar)
        Streak(q, l, w, kFamFrame, 0.10f, 1, ink);
        if (p.kind == kFireHollow) // (dark inside: it burns shields)
            Streak(q, 0.6f * l, 0.45f * w, kColDark, 0, 0.9f, ink);
        else
            Streak(q, 0.7f * l, 0.6f * w, kColWhite, 0, 1, ink);
        break;
    }
    case kFireSpark:
    {
        const float r = p.a, e = std::max(1.2f, 0.13f * r);
        Glow(q, {}, 1.15f * r, 1.15f * r, kFamFrame, 0.2f, 0.9f, o.v[kLLight]);
        for (int i = 0; i < 4; ++i)
        {
            const P g{cosf(kPi * (i / 2.0f + 0.25f)), sinf(kPi * (i / 2.0f + 0.25f))};
            const float l = i % 2 ? r : 0.7f * r;
            q.Fill({{-g.y * e, g.x * e}, {g.x * l, g.y * l}, {g.y * e, -g.x * e}}, kColWhite, 0, 1, ink);
        }
        break;
    }
    case kFireHead:
    {
        const std::vector<P> s = HeadShape(p.a, static_cast<int>(p.b));
        Glow(q, {}, 1.1f * p.a, 1.1f * p.a, kFamFrame, 0.3f, 0.7f, o.v[kLLight]);
        if (static_cast<int>(p.b) == kShotMine)
            q.Fill(Round(0.42f * p.a, 8), kColWhite, 0, 1, ink);
        else if (static_cast<int>(p.b) != kShotDisruptor) // (a disruptor: hollow)
        {
            q.Fill({s[0], s[1], s[2]}, kColWhite, 0, 1, ink);
            q.Fill({s[0], s[2], s[3]}, kColWhite, 0, 1, ink);
        }
        break;
    }
    case kFireHeadRim:
    {
        const int kind = static_cast<int>(p.b);
        std::vector<P> s = HeadShape(p.a, kind);
        s.push_back(s[0]), s.push_back(s[1]);
        const float w = std::max(2.0f, 1.8f * u);
        q.SoftLine(s, 0, w + 2 * edge, kColDark, 0, 0.7f, ink);
        q.SoftLine(s, 0, w, kFamFrame, 0, 1, ink);
        if (kind == kShotTorpedo) // (a bar across its tail)
            q.SoftLine({{-0.62f * p.a, 0.4f * p.a}, {-0.62f * p.a, -0.4f * p.a}}, 0, 1.4f * w, kFamFrame, 0, 1, ink);
        break;
    }
    case kFireGhost:
    {
        const std::vector<P> s = HeadShape(p.a, static_cast<int>(p.b));
        if (s.size() > 4)
            break;
        q.SoftLine({s[1], s[0], s[3]}, 0, std::max(2.0f, 2.0f * u) + 2 * edge, kColDark, 0, 0.5f, ink);
        q.SoftLine({s[1], s[0], s[3]}, 0, std::max(2.0f, 2.0f * u), kColWhite, 0, 1, ink);
        break;
    }
    case kFireEcho:
        q.SoftLine(Round(p.a, 22), 0, std::max(2.0f, 2.2f * u) + 2 * edge, kColDark, 0, 0.5f, ink);
        q.SoftLine(Round(p.a, 22), 0, std::max(2.0f, 2.2f * u), kColWhite, 0, 1, ink);
        break;
    default: break;
    }
}

std::vector<SphereFire::Kept>::iterator SphereFire::Of(int serial)
{
    return std::lower_bound(kept_.begin(), kept_.end(), serial, [](const Kept& s, int n) { return s.serial < n; });
}
void SphereFire::Clear() { kept_.clear(), under.clear(), over.clear(), ping_ = -1e9, count_ = 0; }

void SphereFire::Step(const Threats& f, const FireIn& in)
{
    const SphereLook& k = in.k;
    const double t = in.t;
    if (in.first)
        Clear();
    under.clear(), over.clear();
    const float hull = in.globe ? k.hullLineGlobe : k.hullLine;
    const float own = f.radius.Has() && std::isfinite(f.radius.v) ? std::max(0.0f, f.radius.v) : 0.0f;
    // ---- the one place rule: how far out (of the shell) a distance is on a way begun `far` metres off at `out`
    auto wayOut = [&](float d, float far, float out) { return hull + (out - hull) * Clamp01((d - own) / std::max(1.0f, far - own) / 1.25f) * 1.25f; };
    auto place = [&](const Kept& s, const V3& p) {
        const float d = std::max(0.01f, Long(p)), w = wayOut(d, s.far, s.out), by = Clamp01((w - hull) / std::max(0.01f, s.out - hull));
        const P q = in.at.At({p.x / d, p.y / d, p.z / d}, w);
        return P{q.x + s.off.x * by, q.y + s.off.y * by};
    };
    auto behind = [&](const V3& p) { return in.at.Seen(p).z < 0 ? k.back : 1.0f; };
    // the way it goes on the screen, one long; how much of its speed lies across the line of sight
    auto heading = [&](const Kept& s, const V3& p, const V3& v, float& across) {
        const float h = 0.012f;
        const P a = place(s, Along(p, v, -h)), b = place(s, Along(p, v, h));
        const float n = hypotf(b.x - a.x, b.y - a.y);
        const V3 seen = in.at.Seen(v);
        across = Clamp01(hypotf(seen.x, seen.y) / std::max(0.01f, Long(v)));
        if (n > 1e-3f)
            return P{(b.x - a.x) / n, (b.y - a.y) / n};
        const P c = place(s, p);
        const float m = std::max(0.01f, hypotf(in.at.cx - c.x, in.at.cy - c.y));
        return P{(in.at.cx - c.x) / m, (in.at.cy - c.y) / m};
    };
    // what dies away (1 .. 0); with the motion off it stands plain for half its time, then is gone (as LifeNow::Flash)
    auto fades = [&](float left) { return in.life.still ? (left > 0.5f ? 0.7f : 0.0f) : Clamp01(left); };
    const int cap = in.globe ? k.shotCapGlobe : k.shotCap;
    int flying = 0;
    shooters_.clear();
    auto shooter = [&](uint32_t id) -> Shooter& {
        for (size_t i = shooters_.size(); i > 0; --i) // (the last first: one's rounds come together)
            if (shooters_[i - 1].id == id)
                return shooters_[i - 1];
        shooters_.push_back({id});
        return shooters_.back();
    };
    auto count = [&](const Kept& s) {
        Shooter& o = shooter(s.owner);
        ++flying, ++o.shown, o.born = std::max(o.born, s.born);
    };
    for (Kept& s : kept_)
    {
        s.live = false;
        if (s.round && s.shown && s.flying)
            count(s);
    }
    std::vector<Spark>& sparks = sparks_;
    std::vector<Missile>& ms = missiles_;
    sparks.clear(), ms.clear();
    // ---- the rounds
    for (const ThreatShot& x : f.shots)
    {
        V3 p, v;
        if (!x.serial.Has() || !Read(x.pos, p))
            continue;
        const bool round = !x.kind.Has() || x.kind.v == kShotRound, flies = Flies(x);
        const uint32_t owner = x.owner.Has() ? x.owner.v : 0;
        auto its = Of(x.serial.v);
        const bool isNew = its == kept_.end() || its->serial != x.serial.v;
        if (isNew)
            its = kept_.insert(its, Kept());
        Kept* s = &*its;
        if (isNew)
        {
            s->serial = x.serial.v, s->owner = owner, s->born = t - (in.first && x.age.Has() ? x.age.v : 0), s->round = round, s->shown = flies;
            if (round && flies)
            {
                // (guns fired together are one volley: one bolt of it for all)
                const Shooter& his = shooter(owner);
                s->shown = flying < cap && (!owner || (t - his.born >= 0.03 && his.shown < k.shotOwner));
                if (s->shown)
                    count(*s);
            }
            s->far = std::max(own + 10, x.first.Has() ? x.first.v : Long(p));
            for (const FireMark& m : in.marks)
                if (owner && m.id == owner)
                    s->off = m.off;
        }
        s->live = true, s->flying = flies;
        const float since = x.since.Has() ? x.since.v : 0.0f;
        if (!flies && x.end.v == kShotHit && since < k.sparkS * (round ? 1 : 2.5f) && in.life.fx > 0) // (a hit's star: at the flashes' share, as the pings below)
        {
            const float d = std::max(0.01f, Long(p)), light = fades(1 - since / (k.sparkS * (round ? 1 : 2.5f))) * in.life.fx;
            const P at = in.at.At({p.x / d, p.y / d, p.z / d}, hull);
            const float size = k.sparkH * in.H * (round ? 1 : 2.4f);
            Spark* one = nullptr;
            for (Spark& e : sparks)
                if (hypotf(e.at.x - at.x, e.at.y - at.y) < size)
                    one = &e;
            if (one)
                ++one->n, one->light = std::max(one->light, light), one->size = std::max(one->size, size);
            else
                sparks.push_back({at, size, light, 1});
        }
        if (!round)
        {
            Missile n;
            n.x = &x, n.p = p;
            ms.push_back(n);
            continue;
        }
        if (!s->shown || !Read(x.vel, v))
            continue;
        const float vv = std::max(1.0f, Dot(v, v)), nearest = -Dot(p, v) / vv; // (seconds to where it is nearest; under 0: past it)
        const bool lands = !x.forecast.Has() || x.forecast.v == kShotArrives;
        const float out = wayOut(Long(p), s->far, s->out), least = wayOut(Long(Along(p, v, nearest)), s->far, s->out);
        float light = (lands ? 1.0f : x.forecast.v == kShotPassesNear ? k.nearA : k.wideA) * behind(p);
        if (nearest < 0)
            light *= Clamp01(1 - (out - least) / k.pastOut);
        if (!flies) // (one that hit: its spark; else it fades where it ended)
            light *= x.end.v == kShotHit ? 0 : fades(1 - since / 0.12f);
        if (!(light > 0.01f))
            continue;
        float across = 1;
        const P head = place(*s, p), way = heading(*s, p, v, across);
        const float strong = Clamp01(sqrtf(std::max(0.0f, std::max(x.hull.Has() ? x.hull.v : 0.0f, x.energy.Has() ? x.energy.v : 0.0f)) / k.heavy));
        const float w = Grid(std::max(k.boltWPx, (k.boltW0 + (k.boltW1 - k.boltW0) * strong) * in.H));
        const float l = Grid(std::max(k.boltPx, (k.boltL0 + k.boltL1 * (x.speed.Has() ? x.speed.v : 0.0f) / 1000) * in.H));
        const bool hollow = x.energy.Has() && x.hull.Has() && x.energy.v > x.hull.v;
        under.push_back({hollow ? kFireHollow : kFireBolt, l, w, light, Pose::Turn(head, way, 0.5f + 0.5f * across)});
    }
    // ---- the missiles: which come, how soon the first
    float soonest = 1e9f;
    for (Missile& m : ms)
    {
        m.s = &*Of(m.x->serial.v); // (kept above; kept_ grows no more)
        if (!Read(m.x->vel, m.v))
            m.v = {-m.p.x, -m.p.y, -m.p.z};
        m.known = m.x->tti.Has();
        m.T = m.known ? m.x->tti.v : 99.0f;
        m.comes = Flies(*m.x) && (Homes(*m.x) || (m.x->forecast.Has() && m.x->forecast.v == kShotArrives)) && (m.x->kind.v != kShotMine || m.T < 4);
        if (m.comes)
            soonest = std::min(soonest, m.known ? m.T : 2.7f);
    }
    // ---- the one beat (a sooner missile shortens the one under way)
    const bool any = soonest < 1e8f;
    const float every = any ? std::min(k.pingMost, std::max(k.pingLeast, k.pingK * soonest)) : 0;
    const bool beat = any && !(t - ping_ >= 0 && t - ping_ < every);
    if (beat)
        ping_ = t, ++count_;
    std::sort(ms.begin(), ms.end(), [](const Missile& a, const Missile& b) { return a.T != b.T ? a.T > b.T : a.s->serial < b.s->serial; }); // (the soonest on top)
    const float len = k.headH * in.H * (in.globe ? k.headGlobe : 1.0f);
    for (Missile& m : ms)
        m.s->out = k.headOut; // (a missile starts outside the marks)
    for (size_t i = 0; i < ms.size(); ++i)
        for (size_t j = i + 1; j < ms.size() && ms[i].alone; ++j)
        {
            const P a = place(*ms[i].s, ms[i].p), b = place(*ms[j].s, ms[j].p);
            ms[i].alone = !ms[j].comes || hypotf(a.x - b.x, a.y - b.y) > 1.4f * len;
        }
    for (const Missile& m : ms)
    {
        Kept& s = *m.s;
        const bool flies = Flies(*m.x);
        const float since = m.x->since.Has() ? m.x->since.v : 0.0f;
        const int kind = m.x->kind.Has() ? m.x->kind.v : kShotMissile;
        if (!flies && m.x->end.v == kShotHit)
            continue; // (its spark)
        float across = 1;
        const P way = heading(s, m.p, m.v, across), mid = in.clear(place(s, m.p), way, len);
        const float d = std::max(0.01f, Long(m.p)), out = wayOut(d, s.far, s.out);
        float seen = flies ? 1.0f : fades(1 - since / 0.35f);
        if (!m.comes) // (it has lost us, or never homed: still there, going by)
        {
            const float n = -Dot(m.p, m.v) / std::max(1.0f, Dot(m.v, m.v));
            if (n < 0)
                seen *= Clamp01(1 - (out - wayOut(Long(Along(m.p, m.v, n)), s.far, s.out)) / 0.9f);
        }
        if (!(seen > 0.01f))
            continue;
        const bool steady = m.comes && m.known && m.T < k.pingNow;
        const int nth = m.T < 2 ? 1 : m.T < 4 ? 2 : 4;
        if (m.comes && beat && (s.beats == 0 || count_ % nth == 0))
        {
            for (int i = 2; i > 0; --i)
                s.was[i] = s.was[i - 1], s.wasWay[i] = s.wasWay[i - 1];
            s.was[0] = {m.p.x / d * out, m.p.y / d * out, m.p.z / d * out}, s.wasWay[0] = way;
            ++s.beats, s.beat = t, s.every = every;
        }
        const float b = static_cast<float>(t - s.beat);
        // its light: up at the beat, then down to a third; the last second steady
        // (the flashes' share, LifeNow::fx - the setting Hit effects: Soft its ping's dip, ghosts and ring at half, Off none of
        // them: the warning stays, steady, as with the motion off)
        const float fx = in.life.fx;
        const bool pings = in.life.moves && fx > 0;
        float light = 1;
        if (m.comes && !steady && pings)
            light = b < 0.04f ? k.pingLow + (1 - k.pingLow) * b / 0.04f : k.pingLow + (1 - k.pingLow) * expf(-(b - 0.04f) / std::max(0.05f, k.pingDecay * s.every));
        light = FlashShare(1, light, fx);
        if (m.comes && m.alone && pings)
        {
            static constexpr float kGhost[3] = {0.60f, 0.36f, 0.18f};
            for (int i = std::min(3, s.beats) - 1; i >= 0; --i)
            {
                const P g = in.at.At(s.was[i]);
                if (hypotf(g.x - mid.x, g.y - mid.y) > 0.45f * len)
                    over.push_back({kFireGhost, 0.8f * len, static_cast<float>(kind), kGhost[i] * fx, Pose::Turn(g, s.wasWay[i])});
            }
            const float ring = 0.62f * len, age = s.every > 0 ? b / (k.pingRingS * s.every) : 1;
            if (steady)
                over.push_back({kFireEcho, 1.6f * ring, 0, 1, Pose::At(mid, (1 + (k.pingRing - 1) * Clamp01(m.T / k.pingNow)) / 1.6f)});
            else if (age < 1)
                over.push_back({kFireEcho, 1.6f * ring, 0, 0.9f * (1 - age) * fx, Pose::At(mid, (1 + (k.pingRing - 1) * age) / 1.6f)});
        }
        const float grow = m.comes ? 1.0f : 0.7f;
        const Pose pose = Pose::Turn(mid, way, grow, grow);
        over.push_back({kFireHeadRim, len, static_cast<float>(kind), (m.comes ? 1.0f : 0.6f) * seen, pose});
        if (m.comes) // (one that no longer comes: its outline alone, smaller)
            over.push_back({kFireHead, len, static_cast<float>(kind), light * seen, pose});
    }
    for (const Spark& s : sparks)
        over.push_back({kFireSpark, Grid(s.size * (1 + 0.35f * log2f(static_cast<float>(s.n)))), 0, s.light, Pose::At(s.at)});
    kept_.erase(std::remove_if(kept_.begin(), kept_.end(), [](const Kept& s) { return !s.live; }), kept_.end());
}
} // namespace h2
