// The way ahead as points (navway.h).
#include "game/navway.h"

#include "game/avoid.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace navway
{
namespace
{
// The roll (Plan): the autopilot's steering asked every kRollDt s of a ship flying at cruise speed (at 1/6 s the planet flight's
// roll lay within 21 m of the flight, at 1/60 s within 42: world3\proto5.py; its rounds a step are framerate::Rounds' cap)
constexpr float kRollDt = 1.0f / 6;
constexpr int kRollMost = 3000;              // steps at most (a way longer than this round bodies: the rest straight)
constexpr float kAimTurned = 0.9999f;        // (cos) heading for the goal this nearly: the straight before the next body is skipped
constexpr float kBerthNear = 1.05f;          // a body is gone round when the way comes this near it (a share of its berth)
constexpr float kGoalMoved = 50;             // (m) the goal moved this far: the route is laid again
constexpr float kOffMost = 400;              // (m) its beginning this far off the route (or a cruise radius, the more): laid again
// (m) the curve into the route: so long, and so much more a metre off it (a few metres off over 150 m: a degree, seen from the chase
// camera 40 m behind as a gentle drift, not a hook)
constexpr float kLeadLeast = 150, kLeadMost = 1500, kLeadPer = 10;
constexpr float kPinM = 60;                  // (m) (the debug verb) the line's first metres move with the ship: not measured
constexpr float kSnapM = 25;                 // (m) past them, a frame's move this far is a snap (the debug verb's count; 300 m/s: 5 m a frame)

struct V
{
    float x = 0, y = 0, z = 0;
};
V Of(const float* a) { return {a[0], a[1], a[2]}; }
void To(V a, float* out) { out[0] = a.x, out[1] = a.y, out[2] = a.z; }
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V Cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float Len(V a) { return std::sqrt(Dot(a, a)); }
V Unit(V a, V other = {0, 0, -1})
{
    const float l = Len(a);
    return l > 1e-6f ? a * (1 / l) : other;
}
V Across(V a, V dir) { return a - dir * Dot(a, dir); } // the part of a square to the unit dir

uint64_t Mix(uint64_t h, const void* p, size_t n)
{
    const unsigned char* b = static_cast<const unsigned char*>(p);
    for (size_t i = 0; i < n; ++i)
        h = (h ^ b[i]) * 1099511628211ull;
    return h;
}
constexpr uint64_t kSeed = 14695981039346656037ull;
// a body known again in the next plan: its object's id, a zone's (no object) its place
uint64_t BodyKey(const space::Obstacle& o) { return (o.id ? Mix(kSeed, &o.id, sizeof o.id) : Mix(kSeed, o.pos, sizeof o.pos)) | 1 | 2; }

// how near its centre the steering comes to a body (without its shrink for an aim inside it: never less)
float Need(const space::Obstacle& o, float shipRadius, float v, float tr)
{
    return o.radius + shipRadius + avoid::Berth(o, shipRadius, v, tr, avoid::Margin(v));
}

// what the autopilot goes round on the way to `goal` (avoid::GoneRound; never the goal, nor a solid whose sphere holds
// it: autopilot_geo.cpp ApplyAvoid)
bool Rounds(const Ask& ask, const space::Obstacle& o)
{
    return !(ask.goalId && o.id == ask.goalId) && avoid::GoneRound(o) && (o.zone || !(Len(Of(ask.goal) - Of(o.pos)) < o.radius));
}
std::vector<space::Obstacle> RoundOf(const Ask& ask, const std::vector<space::Obstacle>& bodies)
{
    std::vector<space::Obstacle> round;
    for (const space::Obstacle& o : bodies)
        if (Rounds(ask, o))
            round.push_back(o);
    return round;
}
// how near the centre of `o` a point of the way may be moved that was at `p` (both raised by `lift`): never nearer than the
// steering comes to it, or than it was; and `q` held out there
float Least(const Ask& ask, const space::Obstacle& o, V lift, V p)
{
    return std::min(Need(o, ask.ship.radius, std::max(1.0f, ask.ship.speed), std::max(0.1f, ask.ship.turnRate)), Len(p - Of(o.pos) - lift));
}
V HeldOut(V q, V centre, float least)
{
    const float d = Len(q - centre);
    return d < least ? centre + Unit(q - centre, {0, 1, 0}) * least : q;
}

// The autopilot's way from `a` to `b` round `bodies` (Plan): a ship at `ask`'s cruise speed, setting out straight for the goal,
// steered every kRollDt s by avoid::Steer (the band, its window, its berths and its side; warm from step to step as in flight)
// and turning toward where it steers at no more than its turn rate. The straight stretches between bodies are skipped to where
// the next berth comes into the steering's window. Its points into `out` (not `a`, with `b`)
void Roll(const Ask& ask, const std::vector<space::Obstacle>& round, V a, V b, std::vector<V>& out)
{
    const Ship& s = ask.ship;
    const float v = std::max(1.0f, s.speed), tr = std::max(0.1f, s.turnRate);
    avoid::Input in;
    in.shipRadius = s.radius > 0 ? s.radius : 10, in.turnRate = tr, in.dt = kRollDt;
    To(b, in.aim);
    const float window = avoid::Window(v, tr, in.shipRadius);
    avoid::Memory mem;
    V p = a, dir = Unit(b - a);
    for (int k = 0; k < kRollMost; ++k)
    {
        const float left = Len(b - p);
        if (left <= v * kRollDt)
            break;
        const V u = (b - p) * (1 / left);
        if (!mem.active && Dot(dir, u) > kAimTurned)
        {
            // straight for the goal: on to where a berth comes into the window (its sphere with a margin: avoid.cpp Rounds' R and
            // more, so the step lands before it)
            float go = left;
            for (const space::Obstacle& o : round)
            {
                const V c = Of(o.pos);
                const float along = Dot(c - p, u), lat2 = Dot(c - p, c - p) - along * along;
                const float need = Need(o, in.shipRadius, v, tr);
                if (along > 0 && lat2 < need * need)
                    go = std::min(go, along - std::sqrt(need * need - lat2) - window - v * kRollDt);
            }
            if (go >= left)
                break;
            if (go > v * kRollDt)
            {
                p = p + u * go, dir = u;
                out.push_back(p);
                continue;
            }
        }
        To(p, in.pos), To(dir * v, in.vel);
        const avoid::Result r = avoid::Steer(in, round, mem);
        const V want = Unit(Of(r.steer) - p, dir);
        const float turn = std::acos(std::clamp(Dot(dir, want), -1.0f, 1.0f)), most = tr * kRollDt;
        if (turn > most)
            dir = Unit(dir * std::cos(most) + Unit(Across(want, dir), want) * std::sin(most), dir);
        else
            dir = want;
        p = p + dir * (v * kRollDt);
        out.push_back(p);
    }
    out.push_back(b);
}

// the bodies the way `w` goes round (it comes within kBerthNear of their berth): the side of each it passes, how far round (Side)
void SidesOf(const std::vector<space::Obstacle>& bodies, const Ship& s, Way& w)
{
    for (const space::Obstacle& o : bodies)
    {
        const V c = Of(o.pos);
        const float near2 = kBerthNear * Need(o, s.radius, std::max(1.0f, s.speed), std::max(0.1f, s.turnRate));
        float best = 1e30f;
        V near{}, first{}, last{};
        bool in = false;
        if (w.size() && Len(Of(&w.at[0]) - c) < near2) // (begun inside its berth: leaving it, not going round it)
            continue;
        for (size_t i = 0; i < w.size(); ++i)
        {
            const V q = Of(&w.at[3 * i]);
            const float d = Len(q - c);
            if (d < best)
                best = d, near = q;
            if (d < near2)
                last = q, first = in ? first : q, in = true;
        }
        if (!in || !(best < 1e29f))
            continue;
        Side g;
        g.body = BodyKey(o), g.R = best;
        g.arc = std::acos(std::clamp(Dot(Unit(first - c), Unit(last - c)), -1.0f, 1.0f));
        To(Unit(near - c), g.at);
        w.sides.push_back(g);
    }
}

void Put(std::vector<float>& at, V p)
{
    const size_t n = at.size();
    if (n >= 3 && Len(p - Of(&at[n - 3])) < 0.05f)
        return;
    at.push_back(p.x), at.push_back(p.y), at.push_back(p.z);
}
float Ease(float x)
{
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3 - 2 * x);
}

// a way's length at each of its points (m)
std::vector<float> Lengths(const Way& w)
{
    std::vector<float> c(w.size(), 0.0f);
    for (size_t i = 1; i < w.size(); ++i)
        c[i] = c[i - 1] + Len(Of(&w.at[3 * i]) - Of(&w.at[3 * (i - 1)]));
    return c;
}
// the piece of it `s` m along (two points at least; `c` its Lengths): the point it ends at, and how far into it (0..1)
size_t PieceAt(const std::vector<float>& c, float s, float& f)
{
    const size_t i = static_cast<size_t>(std::upper_bound(c.begin() + 1, c.end() - 1, s) - c.begin());
    const float l = c[i] - c[i - 1];
    f = l > 0 ? std::clamp((s - c[i - 1]) / l, 0.0f, 1.0f) : 0.0f;
    return i;
}
// the place `s` m along it
V AtS(const Way& w, const std::vector<float>& c, float s)
{
    if (w.size() < 2)
        return w.size() ? Of(&w.at[0]) : V{};
    float f = 0;
    const size_t i = PieceAt(c, s, f);
    const V a = Of(&w.at[3 * (i - 1)]), b = Of(&w.at[3 * i]);
    return a + (b - a) * f;
}
// its way `s` m along, turning evenly round each of its points, within kTurnM of it (two points at least). The piece's own leaps at
// every point, and a line laid on along it pivots with it (navline2 round 6: 31 m in one frame, 1.2 km from where it joins);
// turned evenly over the whole of a long piece it is off the path's for kilometres after a lane's ring
V WayAt(const Way& w, const std::vector<float>& c, float s)
{
    constexpr float kTurnM = 75;
    float f = 0;
    const size_t i = PieceAt(c, s, f);
    auto piece = [&](size_t k) { return Unit(Of(&w.at[3 * k]) - Of(&w.at[3 * (k - 1)])); }; // (the piece ending at point k)
    const V d = piece(i), a = i > 1 ? Unit(piece(i - 1) + d, d) : d, b = i + 1 < w.size() ? Unit(d + piece(i + 1), d) : d;
    const float l = c[i] - c[i - 1], r = std::min(l / 2, kTurnM), x = l * std::min(f, 1 - f); // (x: from the nearer end)
    return x < r ? Unit((f < 0.5f ? a : b) * (1 - x / r) + d * (x / r), d) : d;
}
// the point of `w` between lo and hi m along it nearest `p` (into `at`), and where along it
float FootOf(const Way& w, const std::vector<float>& c, V p, float lo, float hi, V& at)
{
    float best = 1e30f, s = std::min(lo, c.empty() ? 0.0f : c.back());
    at = AtS(w, c, s);
    // (between them alone: a line of 100 km has its hundreds of points past `hi`)
    for (size_t i = lo > 0 && w.size() > 1 ? static_cast<size_t>(std::lower_bound(c.begin() + 1, c.end() - 1, lo) - c.begin()) - 1 : 0; i + 1 < w.size() && c[i] <= hi; ++i)
    {
        const float l = c[i + 1] - c[i];
        if (c[i + 1] < lo || !(l > 0))
            continue;
        const V a = Of(&w.at[3 * i]), d = Of(&w.at[3 * (i + 1)]) - a;
        const float f = std::clamp(Dot(p - a, d) / (l * l), std::max(0.0f, (lo - c[i]) / l), std::min(1.0f, (hi - c[i]) / l));
        const V q = a + d * f;
        if (Len(p - q) < best)
            best = Len(p - q), s = c[i] + l * f, at = q;
    }
    return s;
}
// `w` from `s` m along it on
Way From(const Way& w, const std::vector<float>& c, float s)
{
    if (w.size() < 2 || !(s > 0))
        return w;
    Way out;
    memcpy(out.goal, w.goal, sizeof out.goal);
    out.riding = w.riding, out.sides = w.sides;
    float f = 0;
    const size_t i = PieceAt(c, s, f);
    Put(out.at, AtS(w, c, s));
    out.at.insert(out.at.end(), w.at.begin() + 3 * static_cast<std::ptrdiff_t>(i), w.at.end());
    out.rail = w.rail > i ? w.rail - i + 1 : 1;
    return out;
}
V Bezier(V p0, V p1, V p2, V p3, float u)
{
    const float m = 1 - u;
    return p0 * (m * m * m) + p1 * (3 * m * m * u) + p2 * (3 * m * u * u) + p3 * (u * u * u);
}
// does `b` go round other bodies than `a`, or on another side of one?
// (a body only `a` goes round is behind, or no longer among the bodies near: no change of the way ahead)
bool OtherSides(const std::vector<Side>& a, const std::vector<Side>& b)
{
    for (const Side& s : b)
    {
        bool same = false;
        for (const Side& o : a)
            same = same || (o.body == s.body && Dot(Of(o.at), Of(s.at)) > 0);
        if (!same)
            return true;
    }
    return false;
}

// the path a monorail track would take along `w`: its points again every few metres, then smoothed in place (passes
// of a quarter-half-quarter mean: a Gaussian, so the curvature runs on with no corner). It stays where the ship will fly: its
// ends, its corners and its lane's ring are where they were, and round a body, where a mean pulls it inward (by kRoundM squared
// over twice the berth's radius: 2 m of 5 km, 19 m of 600 m), it is held out where the steering flies (smoothed by 800 m it
// passed 280 m beside the ring and 50 m inside the way round a planet, and the ship, flying right, was off it: navline2
// runs_r8stray ring_rounded, round_800). `lift`: how high `w` hangs over the ship's way. Its rail starts at the same place
void Smooth(const Ask& ask, const std::vector<space::Obstacle>& bodies, V lift, Way& w)
{
    constexpr float kRoundM = 150;      // (m) the Gaussian's sd along it
    constexpr float kCornerRad = 0.35f; // a bend this sharp at one point of the way is a corner (between legs, not round a body)
    constexpr int kPer = 6;             // points to kRoundM
    constexpr float kBendRad = 0.003f;  // straight, so left as it is, where no bend of it over this ...
    constexpr float kReach = 4;         // ... is within so many kRoundM
    constexpr float kApartM = 150;      // (m) its points kept: by a corner, where it bends (over kThinRad since the last), else so far
    constexpr float kThinRad = 0.01f;   // apart where Drift may lean it (a free flight up to its rail), elsewhere none
    if (w.size() < 3)
        return;
    // no back-steps first: a point the way turns back at by more than kBackRad is dropped, until there is none (a fold no rounding
    // mends: navline2 round 4, a bend of 180 degrees where the lane's exit ring meets the leg after it, in every frame)
    constexpr float kBackRad = 2.0f;
    {
        std::vector<V> v;
        std::vector<char> railAt;
        for (size_t i = 0; i < w.size(); ++i)
            v.push_back(Of(&w.at[3 * i])), railAt.push_back(i == w.rail ? 1 : 0);
        for (size_t i = 1; i + 1 < v.size();)
        {
            const V a = v[i] - v[i - 1], b = v[i + 1] - v[i];
            if (Len(a) > 0 && Len(b) > 0 && Dot(Unit(a), Unit(b)) < std::cos(kBackRad))
            {
                railAt[i + 1] = static_cast<char>(railAt[i + 1] | railAt[i]);
                v.erase(v.begin() + static_cast<std::ptrdiff_t>(i)), railAt.erase(railAt.begin() + static_cast<std::ptrdiff_t>(i));
                i = std::max<size_t>(1, i - 1);
                continue;
            }
            ++i;
        }
        if (v.size() != w.size())
        {
            w.at.clear(), w.rail = static_cast<size_t>(-1);
            for (size_t i = 0; i < v.size(); ++i)
            {
                if (railAt[i] && w.rail == static_cast<size_t>(-1))
                    w.rail = w.size();
                w.at.push_back(v[i].x), w.at.push_back(v[i].y), w.at.push_back(v[i].z);
            }
            if (w.rail == static_cast<size_t>(-1))
                w.rail = w.size();
        }
    }
    const std::vector<float> c = Lengths(w);
    const float total = c.back();
    if (!(total > 1))
        return;
    constexpr float h = kRoundM / kPer;
    const float railS = w.rail < w.size() ? c[w.rail] : -1.0f;
    const size_t n = static_cast<size_t>(std::ceil(total / h)) + 1;
    std::vector<V> p(n);
    std::vector<float> s(n), cs;      // (cs: where along it the corners are)
    std::vector<char> bends(n, 0);    // (1: a bend within reach; 2: a corner's own point)
    for (size_t i = 0; i < n; ++i)
        s[i] = std::min(total, h * static_cast<float>(i));
    for (size_t i = 1; i + 1 < w.size(); ++i)
    {
        const V a = Of(&w.at[3 * (i - 1)]), b = Of(&w.at[3 * i]), d = Of(&w.at[3 * (i + 1)]);
        const float turn = std::acos(std::clamp(Dot(Unit(b - a), Unit(d - b)), -1.0f, 1.0f));
        const size_t k = static_cast<size_t>(std::lround(c[i] / h)), reach = static_cast<size_t>(kReach * kPer);
        if (turn > kBendRad)
            for (size_t j = k > reach ? k - reach : 0; j < std::min(n, k + reach + 1); ++j)
                bends[j] = std::max<char>(bends[j], 1);
        if (i != w.rail && turn <= kCornerRad)
            continue;
        cs.push_back(c[i]);
        if (k > 0 && k + 1 < n)
            s[k] = c[i], bends[k] = 2;
    }
    // the points that move: how strongly, and what holds them out
    struct Moving
    {
        size_t i;
        float a;
    };
    struct Held
    {
        size_t i;
        V centre;
        float least;
    };
    std::vector<Moving> moving;
    std::vector<Held> held;
    for (size_t i = 0; i < n; ++i)
    {
        p[i] = AtS(w, c, s[i]);
        float most = std::min({kRoundM, 0.5f * s[i], 0.5f * (total - s[i])});
        for (const float k : cs)
            most = std::min(most, std::fabs(s[i] - k));
        if (!bends[i] || !(most > 0) || i == 0 || i + 1 == n)
            continue;
        moving.push_back({i, 0.5f * (most / kRoundM) * (most / kRoundM)});
        for (const space::Obstacle& o : bodies)
            if (Rounds(ask, o))
                if (const float least = Least(ask, o, lift, p[i]); Len(p[i] - Of(o.pos) - lift) < least + kRoundM)
                    held.push_back({i, Of(o.pos) + lift, least});
    }
    // (passes: a Gaussian of sd h sqrt(passes / 2) where the strength is whole; kRoundM = that sd)
    constexpr int kPasses = 2 * kPer * kPer;
    std::vector<V> q = p;
    for (int k = 0; k < kPasses; ++k)
    {
        for (const Moving& m : moving)
            q[m.i] = p[m.i] + ((p[m.i - 1] + p[m.i + 1]) * 0.5f - p[m.i]) * m.a;
        for (const Held& b : held)
            q[b.i] = HeldOut(q[b.i], b.centre, b.least);
        p.swap(q);
    }
    Way out;
    memcpy(out.goal, w.goal, sizeof out.goal);
    out.riding = w.riding, out.sides = w.sides, out.rail = static_cast<size_t>(-1);
    size_t last = 0; // (the last point kept)
    for (size_t i = 0; i < n; ++i)
    {
        const bool atRail = out.rail == static_cast<size_t>(-1) && railS >= 0 && s[i] >= railS - 0.05f;
        if (i > 0 && i + 1 < n && !atRail && bends[i - 1] != 2 && bends[i] != 2 && bends[i + 1] != 2 && (w.riding || (railS >= 0 && s[i] > railS) || Len(p[i] - p[last]) < kApartM) &&
            Dot(Unit(p[last + 1] - p[last]), Unit(p[i + 1] - p[i])) > 1 - 0.5f * kThinRad * kThinRad)
            continue;
        if (atRail)
            out.rail = out.size();
        Put(out.at, p[i]), last = i;
    }
    if (out.rail == static_cast<size_t>(-1))
        out.rail = out.size();
    w = std::move(out);
}

// The way of `ask` round `bodies` as our autopilot flies it (avoid::Steer rolled forward), from the ship's place straight for
// the goal (no turn from its heading: the way is a thing in space); `legs`: and on through the waypoints after it
void Plan(const Ask& ask, const std::vector<space::Obstacle>& bodies, Way& out, bool legs)
{
    out = Way();
    memcpy(out.goal, ask.goal, sizeof out.goal);
    out.riding = ask.riding;
    const V a = Of(ask.ship.pos), b = Of(ask.goal);
    Put(out.at, a);
    if (!ask.riding)
    {
        const std::vector<space::Obstacle> round = RoundOf(ask, bodies);
        std::vector<V> pts;
        Roll(ask, round, a, b, pts);
        for (const V& p : pts)
            Put(out.at, p);
        SidesOf(round, ask.ship, out);
    }
    const size_t free = out.size();
    for (size_t i = 0; i + 2 < ask.rail.size(); i += 3)
        Put(out.at, Of(&ask.rail[i]));
    const size_t on = out.size();
    // on through the waypoints after it, each leg as the autopilot flies it, never round that leg's own object
    V from = out.size() ? Of(&out.at[out.at.size() - 3]) : a;
    for (size_t i = 0; legs && i + 2 < ask.more.size(); i += 3)
    {
        Ask leg;
        leg.ship = ask.ship;
        To(Of(&ask.more[i]), leg.goal);
        leg.goalId = i / 3 < ask.moreIds.size() ? ask.moreIds[i / 3] : 0;
        std::vector<V> pts;
        Roll(leg, RoundOf(leg, bodies), from, Of(leg.goal), pts);
        for (const V& p : pts)
            Put(out.at, p);
        from = Of(leg.goal);
    }
    out.rail = ask.riding ? on : free;
}
} // namespace

void Lay(const Order& o, Laid& out)
{
    const V lift{0, o.above, 0};
    auto plan = [&](bool legs) {
        Plan(o.ask, *o.bodies, out.route, legs);
        // laid from the ship, the way it will fly, and on back past its beginning the way it sets out: so the beginning stands on the
        // route as long as the ship flies along it (laid from the beginning, behind the camera, a camera swung by a turn laid it tens
        // of metres beside the ship's way and the line joined it by a bend a kilometre long: navline world3 stay, 12 Dec)
        Way& w = out.route;
        if (w.size() >= 2)
        {
            const V a = Of(&w.at[0]), d = Unit(Of(&w.at[3]) - a);
            const V from = a - d * (Len(Of(o.from) - lift - Of(o.ask.ship.pos)) + kLeadLeast);
            w.at.insert(w.at.begin(), {from.x, from.y, from.z});
            ++w.rail;
        }
        for (size_t i = 0; i < w.size(); ++i)
            w.at[3 * i + 1] += o.above;
    };
    out.id = o.id, out.other = true;
    if (o.check)
    {
        // (asked of the way to the goal alone: the legs after it are most of the work)
        plan(false);
        out.other = OtherSides(o.sides, out.route.sides);
        if (!out.other)
            return;
    }
    if (!o.check || !o.ask.more.empty())
        plan(true);
    Smooth(o.ask, *o.bodies, lift, out.route);
}

void Track::LetGo()
{
    route.at.clear(), cum.clear(), old = Way(), new0 = Way(), path = Way(), trail.clear();
    along = 0, leadS = -1, leadV = 0, drifting = driftWas = settled = false, To(V{}, driftV);
}

void Track::Step(const Ask& ask, const Begin& bg, const std::vector<space::Obstacle>& bodies, uint64_t bodiesKey, double t, Laid& done)
{
    const float dt = lastT >= 0 ? static_cast<float>(std::clamp(t - lastT, 0.0, 0.1)) : 0.0f;
    lastT = t;
    const V up{0, 1, 0}, goal = Of(ask.goal);
    // its beginning: the reader's, behind and over the chase camera
    const V B = Of(bg.from);
    const uint64_t mk = ask.more.empty() ? 0 : Mix(kSeed, ask.more.data(), ask.more.size() * sizeof(float));
    const bool rail = ask.rail.size() >= 3;
    const V end = rail ? Of(&ask.rail[ask.rail.size() - 3]) : V{};
    // why a route laid for that is no longer what is asked (null: it is)
    auto stale = [&](bool riding, const float* to, bool railed, const float* railTo, uint64_t through) -> const char* {
        if (ask.riding != riding)
            return ask.riding ? "the lane ridden" : "the lane left";
        if (Len(goal - Of(to)) > kGoalMoved)
            return "the goal moved";
        if (rail != railed || (rail && Len(end - Of(railTo)) > kGoalMoved))
            return "another lane";
        return mk != through ? "the waypoints after it changed" : nullptr;
    };
    // where its beginning stands to the route
    V foot{};
    float s = 0, offBy = 1e30f;
    if (route.size() >= 2)
        s = FootOf(route, cum, B, std::max(0.0f, along - 300), along + 3000, foot), offBy = Len(B - foot);
    // the route ordered, laid: taken if it is still what is asked. Until then the line goes on as it was (none yet: none), but to
    // another goal only so long (kElsewhereS, below)
    if (order.id && stale(order.ask.riding, order.ask.goal, order.rail, order.railEnd, order.moreKey))
        order = Order();
    Order was;
    if (order.id && done.id == order.id)
        std::swap(was, order);
    const bool again = was.id && done.other;
    if (was.id && !again) // (other bodies, the same way round them)
        roundKey = was.bodiesKey;
    const Way prev = std::move(ahead); // (while a record runs: the line drawn last frame, its part ahead)
    constexpr float kBehindM = 100;    // (m) the path begins so far behind the beginning's foot (a camera swinging back)
    relayed = false;
    if (again)
    {
        // (a glide's start: the PATH glides, under the join, so the join runs on over it: where it met the old one it meets the new one)
        old = old.size() >= 2 ? std::move(path) : From(route, cum, along - kBehindM), new0 = Way();
        route = std::move(done.route), roundKey = was.bodiesKey, hasRail = was.rail, moreKey = was.moreKey, ++plans, why = was.why;
        memcpy(railEnd, was.railEnd, sizeof railEnd);
        noWay = route.size() < 2;
        if (noWay) // (the ship on its goal: no way to lay, and no line for a later one to glide from)
            memcpy(noWayAt, was.ask.ship.pos, sizeof noWayAt), LetGo();
        else
        {
            // (its beginning's foot on the new route at once: the route begins behind it, so a foot left at the route's first point
            // moved the curve into it some 250 m on the next frame: navline world3 jumpprobe, 102 m in one frame)
            cum = Lengths(route), s = FootOf(route, cum, B, 0, 3000, foot), offBy = Len(B - foot);
            relayed = true, drifting = false, To(V{}, driftV);
            constexpr size_t kLaidMost = 8;
            laid.push_back({why, t, 0, 0});
            if (laid.size() > kLaidMost)
                laid.erase(laid.begin());
            // (to the same end it goes as slowly as it drifts; another end is kilometres off)
            if (old.size() >= 2)
                glideAt = t, glideS = Len(Of(&old.at[old.at.size() - 3]) - Of(&route.at[route.at.size() - 3])) < kGoalMoved
                                          ? std::max(bg.glide, 3 * bg.driftS)
                                          : bg.glide;
        }
    }
    else if (route.size() >= 2 && !ask.riding && !route.riding && Drift(ask, bg, bodies, dt))
        cum = Lengths(route), s = FootOf(route, cum, B, std::max(0.0f, along - 300), along + 3000, foot);
    done = Laid();
    // laid again only when it is truly wrong, one order at a time
    if (!order.id)
    {
        // (answered with no way: not asked again while the ship and the goal stand as they did)
        constexpr float kNoWayMoved = 5; // (m)
        const bool has = route.size() >= 2,
                   asIs = noWay && Len(Of(ask.ship.pos) - Of(noWayAt)) <= kNoWayMoved && Len(goal - Of(route.goal)) <= kNoWayMoved;
        const char* wrong = has || asIs ? stale(route.riding, route.goal, hasRail, railEnd, moreKey) : "none yet";
        if (has && !wrong && offBy > std::max(kOffMost, ask.ship.speed / std::max(0.1f, ask.ship.turnRate)))
            wrong = "its beginning far off it";
        // (other bodies near, or it drifted elsewhere: only another way round them is a change; a lane's ride goes round none)
        const bool check = has && !wrong && !ask.riding && (bodiesKey != roundKey || settled);
        if (wrong || check)
        {
            order.id = ++orders, order.why = wrong ? wrong : "another way round", order.check = check, settled = false;
            order.ask = ask, order.above = bg.above, order.bodies = std::make_shared<const std::vector<space::Obstacle>>(bodies);
            memcpy(order.from, bg.from, sizeof order.from), To(end, order.railEnd);
            order.bodiesKey = bodiesKey, order.moreKey = mk, order.rail = rail, order.sides = route.sides;
        }
    }
    // a line to another goal than the one asked: its route is late (a frame or two is usual). Past kElsewhereS it fades out where it
    // stands and is let go; the next route then fades in, gliding from nothing (landed while this one still shows: it glides)
    constexpr float kElsewhereS = 1, kFadeS = 0.4f;
    elsewhereS = route.size() >= 2 && Len(goal - Of(route.goal)) > kGoalMoved ? elsewhereS + dt : 0.0f;
    if (elsewhereS > kElsewhereS)
        light = std::max(0.0f, light - dt / kFadeS);
    else if (route.size() >= 2)
        light = std::min(1.0f, light + dt / kFadeS);
    if (!(light > 0) && elsewhereS > 0)
        LetGo();
    if (route.size() < 2)
    {
        shown = Way();
        return;
    }
    along = s;
    const bool glides = old.size() >= 2; // (else the join runs on the route itself)
    std::vector<float> cumPath;
    if (glides)
    {
        path = From(route, cum, s - kBehindM);
        Glide(path, t);
        cumPath = Lengths(path), s = FootOf(path, cumPath, B, 0, 3000, foot);
    }
    float b3[3], f3[3];
    To(B, b3), To(foot, f3);
    Join(bg, glides ? path : route, glides ? cumPath : cum, b3, s, f3, dt);
    if (record)
        offB = Len(B - foot), offUp = Dot(B - foot, up), Moved(prev), ahead = shown;
    // the way flown before it: the line's start where it was made, then where its beginning has been, back to pastM
    constexpr float kTrailStep = 8;    // (m) a point so far apart
    constexpr float kTrailJump = 2000; // (m) the beginning moved this far in a frame (a jump, a launch): the line begun anew
    if (trail.size() >= 3 && Len(B - Of(&trail[trail.size() - 3])) > kTrailJump)
        trail.clear();
    if (trail.empty())
        trail.assign(bg.from, bg.from + 3);
    if (Len(B - Of(&trail[trail.size() - 3])) >= kTrailStep)
        Put(trail, B);
    float back = Len(B - Of(&trail[trail.size() - 3]));
    for (size_t i = trail.size() / 3 - 1; i > 0; --i)
    {
        back += Len(Of(&trail[3 * i]) - Of(&trail[3 * (i - 1)]));
        if (back > bg.pastM)
        {
            trail.erase(trail.begin(), trail.begin() + 3 * static_cast<std::ptrdiff_t>(i - 1));
            break;
        }
    }
    // (its last point, nearer than kTrailStep to the beginning, left out: the beginning itself takes its place)
    const size_t kept = trail.size() / 3 - (trail.size() >= 6 && Len(B - Of(&trail[trail.size() - 3])) < kTrailStep ? 1 : 0);
    shown.at.insert(shown.at.begin(), trail.begin(), trail.begin() + 3 * static_cast<std::ptrdiff_t>(kept));
    shown.now = kept, shown.rail += kept;
}

void Track::Record(bool on)
{
    if (on && !record) // (what was kept of an earlier record is not last frame's)
        ahead = Way(), joinWas.clear();
    record = on;
}

void Track::Moved(const Way& prev)
{
    // (the debug verb) how far the line moved since the last frame past its first kPinM m: the farthest of some of its points
    // from the last frame's line, and the other way round (shapes, not shares: a glide's first frame is no move)
    moved = 0;
    const std::vector<float> c = Lengths(shown), cp = Lengths(prev);
    if (shown.size() < 2 || prev.size() < 2)
        return;
    auto far = [](const Way& a, const std::vector<float>& ca, const Way& b, float& r) {
        float most = 0;
        const size_t n = a.size(), every = std::max<size_t>(1, n / 64);
        for (size_t i = 0; i < n; i += every)
        {
            if (ca[i] < kPinM)
                continue;
            const V p = Of(&a.at[3 * i]);
            float best = 1e30f;
            for (size_t j = 0; j + 1 < b.size(); ++j)
            {
                const V q = Of(&b.at[3 * j]), d = Of(&b.at[3 * (j + 1)]) - q;
                const float l2 = Dot(d, d), f = l2 > 0 ? std::clamp(Dot(p - q, d) / l2, 0.0f, 1.0f) : 0.0f;
                best = std::min(best, Len(p - (q + d * f)));
            }
            if (best > most)
                most = best, r = ca.back() - ca[i];
        }
        return most;
    };
    float r0 = 0, r1 = 0;
    const float m0 = far(shown, c, prev, r0), m1 = far(prev, cp, shown, r1);
    moved = std::max(m0, m1), movedR = m0 >= m1 ? r0 : r1;
    if (moved > movedMost)
        movedMostR = movedR;
    movedMost = std::max(movedMost, moved);
    movedOver += moved > kSnapM;
    if (!laid.empty())
        laid.back().moved = std::max(laid.back().moved, moved);
    // its sharpest bend between neighbouring pieces (each at least kBendPieceM long: shorter ones are joined into one)
    constexpr float kBendPieceM = 1;
    bend = 0;
    float bendR = 0;
    V a = Of(&shown.at[0]), dPrev{};
    bool have = false;
    for (size_t i = 1; i < shown.size(); ++i)
    {
        const V b = Of(&shown.at[3 * i]);
        if (Len(b - a) < kBendPieceM)
            continue;
        const V d = Unit(b - a);
        if (have)
        {
            const float ang = std::acos(std::clamp(Dot(dPrev, d), -1.0f, 1.0f));
            if (ang > bend)
                bend = ang, bendR = c[i];
        }
        dPrev = d, a = b, have = true;
    }
    if (bend > bendMost)
        bendMost = bend, bendAt = bendR;
}

void Track::Measure(size_t curve, const float way[3])
{
    const size_t n = shown.size();
    const V B = Of(&shown.at[0]), J = Of(&shown.at[3 * (n - 1)]), tJ = Of(way);
    std::vector<float> join;
    joinL = nearL = turnJ = 0;
    for (size_t i = 1; i < n; ++i)
    {
        const V p = Of(&shown.at[3 * i]), d = p - Of(&shown.at[3 * (i - 1)]);
        joinL += Len(d);
        if (i > curve)
            continue;
        join.insert(join.end(), {p.x - B.x, p.y - B.y, p.z - B.z}), nearL = joinL;
        turnJ = std::max(turnJ, std::acos(std::clamp(Dot(Unit(d), tJ), -1.0f, 1.0f)));
    }
    joinMoved = 0;
    if (join.size() == joinWas.size())
        for (size_t i = 0; i + 2 < join.size(); i += 3)
            joinMoved = std::max(joinMoved, Len(Of(&join[i]) - Of(&joinWas[i])));
    if (joinMoved > joinMost) // (and why: its beginning's move, where it joins's move)
        joinMost = joinMoved, joinMostB = Len(B - Of(lastB)), joinMostJ = Len(J - Of(lastJ));
    if (relayed)
        laid.back().join = joinMoved;
    joinWas = std::move(join);
    To(B, lastB), To(J, lastJ);
}

void Track::Glide(Way& line, double t)
{
    // a change glides: a point so far from the waypoint's end stands where the line now has it, moved by (1 - the ease) of the old
    // line less the first new one. Its points: the line's own and those where the old and the first new one had theirs, so its first
    // frame IS the old line, bends and all. The two are matched as many metres along, so where they run alike nothing moves (by
    // shares of their lengths a new waypoint set on a lane dragged the path 3 km behind the ship); past the shorter's end it grows
    // out of that end, or the longer's rest draws in
    const std::vector<float> c = Lengths(line);
    const float L = c.empty() ? 0.0f : c.back();
    if (glideAt == t && old.size() >= 2)
        new0 = line;
    const float e = Ease(static_cast<float>(t - glideAt) / std::max(0.05f, glideS));
    if (old.size() < 2 || new0.size() < 2 || e >= 1 || !(L > 0))
        return old = Way(), new0 = Way(), void();
    const std::vector<float> co = Lengths(old), cn = Lengths(new0);
    const float Lo = co.back(), Ln = cn.back();
    if (!(Lo > 0) || !(Ln > 0))
        return old = Way(), new0 = Way(), void();
    // where on the old line the point `x` m along the first new one was (m along it). The old line's longer rest is drawn in ahead
    // of where the line begins NOW, not of where the glide began: else, flown on along a short new route, the line's own start
    // was drawn along the old one, 1.3 km ahead of the ship at a lane's exit (navline2 tpl_snap, 17 Dec)
    const float from = std::max(0.0f, Ln - L);
    auto was = [&](float x) {
        const float u = std::clamp((x - from) / std::max(1.0f, Ln - from), 0.0f, 1.0f);
        return Lo < Ln ? std::min(x, Lo) : x + (Lo - Ln) * u * u * u;
    };
    std::vector<float> rs; // (m from the end)
    for (const float x : c)
        rs.push_back(L - x);
    for (const float x : cn)
        rs.push_back(Ln - x);
    for (const float x : co) // (the old one's where they are drawn in from: was() there is x; else its far corners were cut at once)
    {
        float lo = 0, hi = Ln;
        for (int k = 0; Lo > Ln && k < 20; ++k)
            (was((lo + hi) / 2) < x ? lo : hi) = (lo + hi) / 2;
        rs.push_back(Ln - (Lo > Ln ? hi : x));
    }
    std::sort(rs.begin(), rs.end(), std::greater<float>());
    const float railR = line.rail < line.size() ? L - c[line.rail] : -1.0f;
    Way out;
    memcpy(out.goal, line.goal, sizeof out.goal);
    out.riding = line.riding, out.sides = line.sides, out.rail = static_cast<size_t>(-1);
    float last = 1e30f;
    for (const float r0 : rs)
    {
        const float r = std::clamp(r0, 0.0f, L);
        if (last - r < 0.05f)
            continue;
        last = r;
        const float x = std::clamp(Ln - r, 0.0f, Ln);
        const V p = AtS(line, c, L - r) + (AtS(old, co, was(x)) - AtS(new0, cn, x)) * (1 - e);
        if (out.rail == static_cast<size_t>(-1) && railR >= 0 && r <= railR + 0.05f)
            out.rail = out.size();
        out.at.push_back(p.x), out.at.push_back(p.y), out.at.push_back(p.z);
    }
    if (out.rail == static_cast<size_t>(-1))
        out.rail = out.size();
    line = std::move(out);
}

bool Track::Drift(const Ask& ask, const Begin& bg, const std::vector<space::Obstacle>& bodies, float dt)
{
    constexpr float kRestShare = 0.25f;   // it comes to rest with the ship this share of bg.driftFrom off it, and lies still again
    constexpr float kLeanMost = 0.25f;    // it never leans steeper than this (too near its end: it stays)
    constexpr float kLine = 0.7f;         // straight over this share of the way to what stays, then easing into it
    const V lift{0, bg.above, 0}, P = Of(ask.ship.pos) + lift; // (the SHIP's place, not the camera's: a ship turning moves nothing)
    V foot{};
    const float s = FootOf(route, cum, P, std::max(0.0f, along - 300), along + 3000, foot);
    const V off = P - foot;
    strayed = Len(off);
    // what stays: from the waypoint (or the lane's start) on. It leans toward that, not toward the first body on the way: the
    // autopilot flies straight for its goal until the body is near (a lean ending at the body stood 8 degrees off the way flown
    // and followed the ship 20 m beside it: navline2 runs_r8stray body_lean)
    // (0: the ship is past it, at a lane's ring flown by or a waypoint with more behind it: nothing left to lean)
    const float lean = std::max(0.0f, cum[route.rail < route.size() ? route.rail : route.size() - 1] - s);
    drifting = strayed <= lean * kLeanMost && strayed > bg.driftFrom * (drifting ? kRestShare : 1.0f);
    // critically damped (half way after driftS) toward the ship, no faster than driftMost; at rest again what speed is left runs out
    const float w = 1.678f / std::max(0.05f, bg.driftS), e = std::exp(-w * dt);
    const V was = Of(driftV), y = drifting ? off * -1.0f : V{}, k = was + y * w;
    // (a ship in cruise: as fast as it flies, or the path would be laid again; and never so fast that it leans too steep within
    // the spring's time, so what speed is left ends where there is nothing left to lean)
    const float most = std::min(std::max(bg.driftMost, ask.ship.now), lean * kLeanMost / std::max(0.05f, bg.driftS));
    V go = (y + k * dt) * e - y;
    if (Len(go) > most * dt)
    {
        const V d = Unit(go);
        go = d * (most * dt), To(d * most, driftV);
    }
    else
        To((was - k * (w * dt)) * e, driftV);
    if (!drifting && Len(Of(driftV)) < 0.1f)
        go = V{}, To(go, driftV);
    const bool moves = Len(go) > 0, rest = !drifting && !(Len(Of(driftV)) > 0);
    settled = rest && driftWas, driftWas = !rest;
    // (how near each body's centre the way may come, worked out once: a point is held out only where it stands nearer than that)
    struct Held
    {
        V centre;
        float need;
    };
    std::vector<Held> round;
    if (moves)
        for (const space::Obstacle& o : bodies)
            if (Rounds(ask, o))
                round.push_back({Of(o.pos) + lift, Need(o, ask.ship.radius, std::max(1.0f, ask.ship.speed), std::max(0.1f, ask.ship.turnRate))});
    float fastest = 0;
    for (size_t i = 0; moves && i < route.size() && cum[i] < s + lean; ++i)
    {
        // straight stays straight: the whole way behind the ship moves as one, ahead it leans evenly less, eased at its end
        const float x = std::max(0.0f, (cum[i] - s) / lean), m = 2 / (1 + kLine);
        const V p = Of(&route.at[3 * i]);
        V q = p + go * (x < kLine ? 1 - m * x : m * (1 - x) * (1 - x) / (2 * (1 - kLine)));
        for (const Held& h : round)
            if (const V d = q - h.centre; Dot(d, d) < h.need * h.need) // (never nearer than the steering comes to it, or than it was)
                q = HeldOut(q, h.centre, std::min(h.need, Len(p - h.centre)));
        To(q, &route.at[3 * i]);
        fastest = std::max(fastest, Len(q - p));
    }
    if (record)
    {
        driftNow = dt > 0 ? fastest / dt : 0.0f, ++(rest ? restFrames : driftFrames);
        float& top = rest ? restTop : driftTop;
        top = std::max(top, driftNow);
    }
    return moves;
}

void Track::Join(const Begin& bg, const Way& on, const std::vector<float>& c, const float at[3], float s, const float at0[3], float dt)
{
    constexpr float kLeadMoveMost = 600;       // (m/s) where it joins moves along the path at most so fast (past the path's own)
    constexpr int kSteps = 24;                 // the bend's points
    const V B = Of(at), foot = Of(at0);
    shown = Way();
    memcpy(shown.goal, on.goal, sizeof shown.goal);
    shown.riding = on.riding, shown.sides = on.sides;
    if (on.size() < 2)
        return;
    const float total = c.back(), railS = on.rail < on.size() ? c[on.rail] : 1e30f;
    // the spring (critically damped: half there after `lag`), stepped by this frame's time; the first frame where it wants to be
    const float w = 1.678f / std::max(0.05f, bg.lag);
    const float e = std::exp(-w * dt);
    // where it joins: so far ahead of the beginning's foot (more as the beginning stands farther off the path)
    const float wantLead = std::clamp(kLeadLeast + kLeadPer * Len(B - foot), kLeadLeast, kLeadMost);
    if (leadS < 0 || dt <= 0)
        leadS = wantLead, leadV = 0;
    else
    {
        const float y = leadS - wantLead, k = leadV + w * y, was = leadS;
        leadS = wantLead + (y + k * dt) * e, leadV = (leadV - w * k * dt) * e;
        leadS = std::clamp(leadS, was - kLeadMoveMost * dt, was + kLeadMoveMost * dt);
    }
    const float sJ = std::min(total, s + std::max(kLeadLeast * 0.5f, leadS));
    const V J = AtS(on, c, sJ), tJ = WayAt(on, c, sJ), chord = Unit(J - B, tJ);
    // THE BEND CLOSE TO THE SHIP (his card of 13 Dec 02:06, "Bend close to the ship"): all the join's turning in its first
    // bg.bend m. It leaves its beginning along the path's own way at J and steps across onto the straight line the path runs
    // along there (an S: it never swings out past the line between the ship and the path), then runs straight along that line
    // into J, so its far part is straight and meets the path along the path's own way, no corner. A turn far down a line seen
    // nearly end-on is drawn as a V however gentle in space (about atan(tan(turn) x its distance / the line's height over the
    // eye): round 5's 1-1.5 km joins, navline2 README round 5); near the camera it is drawn gently. Its length grows with how far
    // across it steps (bg.bendPer x that, to J at the most). Where J's line runs back past the beginning (the path behind it), it
    // leaves along the straight way to J instead (round 5's join), eased between the two over half the bend
    const float u = -Dot(B - J, tJ);                        // the beginning so far before J along J's line
    const V across = (B - J) + tJ * u;                       // ... and off that line
    const float bendL = std::max(bg.bend, bg.bendPer * Len(across));
    const float f = std::clamp((u / bendL - 0.5f) / 0.5f, 0.0f, 1.0f); // (1: the whole S; 0: round 5's join)
    const V E = J - tJ * std::max(0.0f, u - bendL);          // the bend's end on J's line (J itself at the latest)
    const V d0 = Unit(chord * (1 - f) + tJ * f, tJ);
    const float L = Len(E - B), h = L / 3;
    Put(shown.at, B);
    for (int k = 1; k <= kSteps && L > 0.15f; ++k)
        Put(shown.at, Bezier(B, B + d0 * h, E - tJ * h, E, static_cast<float>(k) / kSteps));
    if (Len(J - E) > 0.5f) // (the straight on to J: its points every kStraightM, so the glide and the ribbon have points to hold)
    {
        constexpr float kStraightM = 100;
        const float n = std::ceil(Len(J - E) / kStraightM);
        for (float k = 1; k < n; ++k)
            Put(shown.at, E + (J - E) * (k / n));
    }
    Put(shown.at, J);
    if (record)
    {
        float w3[3];
        To(tJ, w3), Measure(kSteps, w3);
    }
    shown.rail = sJ >= railS ? shown.size() - 1 : static_cast<size_t>(-1);
    // the path past there, as it is
    const size_t i = static_cast<size_t>(std::upper_bound(c.begin(), c.end(), sJ + 0.05f) - c.begin()), n = shown.size();
    shown.at.insert(shown.at.end(), on.at.begin() + 3 * static_cast<std::ptrdiff_t>(i), on.at.end());
    if (shown.rail == static_cast<size_t>(-1))
        shown.rail = n + (std::clamp(on.rail, i, on.size()) - i);
}

void Hang::Step(const float ship[3], const float nose[3], const float* eye, const float* axis, float back, float up, float behind, float above, float dt)
{
    constexpr float kOverS = 0.3f; // (s) another view: the beginning goes over from where it stood
    const V Y{0, 1, 0}, a = eye ? Of(axis) : Of(nose) * -1, at = eye ? Of(eye) : Of(ship) + a * back + Y * up;
    // behind it along its axis, and over it along space's up; so much farther back as that up leans forward (a climb): never before the camera's plane
    const V raw = at + a * (behind + std::max(0.0f, -above * a.y)) + Y * above;
    const bool now = eye != nullptr;
    To(!had ? V{} : now != eyed ? Of(from) - raw : Of(off) * std::exp(-dt / kOverS), off);
    To(raw + Of(off), from), had = true, eyed = now;
}

void ToCam(const Cam& cam, const float world[3], float out[3])
{
    const float d[3] = {world[0] - cam.pos[0], world[1] - cam.pos[1], world[2] - cam.pos[2]};
    for (int i = 0; i < 3; ++i)
        out[i] = cam.rot[i] * d[0] + cam.rot[3 + i] * d[1] + cam.rot[6 + i] * d[2];
    out[2] = -out[2];
}

void See(const Way& way, const Cam& cam, const Bank& bank, Seen& out)
{
    out = Seen();
    if (way.size() < 2 || !(std::fabs(cam.sy) > 1e-3f))
        return;
    auto at = [&](size_t i) { return Of(&way.at[3 * i]); };
    std::vector<V> p;
    std::vector<float> s;
    size_t rail = static_cast<size_t>(-1);
    auto put = [&](V world, bool isRail) {
        float w[3], c[3];
        To(world, w);
        ToCam(cam, w, c);
        const V q = Of(c);
        if (!p.empty() && Len(q - p.back()) < 0.05f)
            return;
        if (isRail && rail == static_cast<size_t>(-1))
            rail = p.size();
        s.push_back(p.empty() ? 0.0f : s.back() + Len(q - p.back()));
        p.push_back(q);
    };
    size_t now = static_cast<size_t>(-1); // (the ship's anchor)
    for (size_t i = 0; i < way.size(); ++i)
    {
        put(at(i), i >= way.rail);
        if (way.now && i == way.now)
            now = p.size() - 1;
    }
    if (p.size() < 2)
        return;
    // the bank needs points where it eases out along a straight: only where a bend is near that banks it so much as an eye sees, the bank being gone
    // beyond. A turn no larger than single floats make of a straight way that far from the system's middle and from the camera is none (100 km off a
    // point stands on 8 mm: 0.0002 rad between pieces of 133 m)
    std::vector<char> eases(p.size(), 0);
    constexpr float kSeenBank = 0.01f; // (of the full one)
    constexpr float kFloat = 1.0f / (1 << 23);
    const auto most = [](const float* a) { return std::max({std::fabs(a[0]), std::fabs(a[1]), std::fabs(a[2])}); };
    const float world = most(cam.pos);
    const float reach = 8 * bank.ease;
    const auto banks = [&](size_t i) {
        const V a = p[i] - p[i - 1], b = p[i + 1] - p[i];
        const float ds = std::max(1e-3f, std::min(Len(a), Len(b))), q[3] = {p[i].x, p[i].y, p[i].z};
        const float noise = 4 * kFloat * (world + 2 * most(q)) / ds; // (its place in the world, no farther out than the camera's and its own together; in the camera's frame)
        return Len(Unit(b) - Unit(a)) > std::max(kSeenBank * ds / std::max(1.0f, bank.radius), noise);
    };
    std::vector<char> bent(p.size(), 0);
    float from = -1e30f;
    for (size_t i = 0; i < p.size(); ++i) // (along it, then back: each point within `reach` of a bend)
    {
        if (i && i + 1 < p.size() && banks(i))
            bent[i] = 1, from = s[i];
        eases[i] = s[i] <= from + reach;
    }
    from = 1e30f;
    for (size_t i = p.size(); i-- > 0;)
    {
        if (bent[i])
            from = s[i];
        eases[i] = eases[i] || s[i] >= from - reach;
    }
    std::vector<V> q;
    size_t qrail = static_cast<size_t>(-1), qnow = static_cast<size_t>(-1);
    for (size_t i = 0; i < p.size(); ++i)
    {
        if (i == rail)
            qrail = q.size();
        if (i == now)
            qnow = q.size();
        q.push_back(p[i]);
        if (i + 1 == p.size() || !(bank.most > 0) || !(bank.ease > 0.5f) || !(eases[i] || eases[i + 1]))
            continue;
        const V d = p[i + 1] - p[i];
        const float l = Len(d);
        if (l < 8 * bank.ease)
            continue;
        for (const float k : {0.5f, 1.0f, 2.0f, 3.5f})
            q.push_back(p[i] + d * (k * bank.ease / l));
        for (const float k : {3.5f, 2.0f, 1.0f, 0.5f})
            q.push_back(p[i + 1] - d * (k * bank.ease / l));
    }
    const size_t n = q.size();
    out.at.resize(n);
    std::vector<V> dir(n - 1), right(n);
    std::vector<float> roll(n, 0.0f);
    for (size_t i = 0; i + 1 < n; ++i)
        dir[i] = Unit(q[i + 1] - q[i]);
    const V up{cam.rot[3], cam.rot[4], -cam.rot[5]}; // (space's up, world +y, in the camera's frame: ToCam of it)
    for (size_t i = 0; i < n; ++i)
    {
        To(q[i], out.at[i].at);
        out.at[i].s = i ? out.at[i - 1].s + Len(q[i] - q[i - 1]) : 0.0f;
        const V t = Unit(dir[i ? i - 1 : 0] + dir[i + 1 < n ? i : i - 1], dir[i ? i - 1 : 0]);
        const V level = Cross(up, t); // (level to space: its up x the line; a line straight up keeps the last)
        right[i] = Len(level) > 1e-3f ? Unit(level) : i ? right[i - 1] : V{1, 0, 0};
    }
    out.rail = qrail == static_cast<size_t>(-1) ? -1.0f : out.at[qrail].s;
    out.now = qnow == static_cast<size_t>(-1) ? -1.0f : out.at[qnow].s;
    if (bank.most > 0)
    {
        for (size_t i = 1; i + 1 < n; ++i) // (the bend at a point: the turn there over the shorter way beside it)
        {
            const float ds = std::min(Len(q[i] - q[i - 1]), Len(q[i + 1] - q[i]));
            roll[i] = ds > 1e-3f ? std::clamp(Dot(dir[i] - dir[i - 1], right[i]) / ds * bank.radius, -1.0f, 1.0f) * bank.most : 0.0f;
        }
        std::vector<float> on = roll, back = roll;
        const float e = std::max(1.0f, bank.ease);
        for (size_t i = 1; i < n; ++i)
            on[i] = on[i - 1] + (roll[i] - on[i - 1]) * (1 - std::exp(-(out.at[i].s - out.at[i - 1].s) / e));
        for (size_t i = n - 1; i-- > 0;)
            back[i] = back[i + 1] + (roll[i] - back[i + 1]) * (1 - std::exp(-(out.at[i + 1].s - out.at[i].s) / e));
        for (size_t i = 0; i < n; ++i)
        {
            const float a = (on[i] + back[i]) / 2;
            out.at[i].bend = std::min(1.0f, std::fabs(a) / bank.most);
            const V t = Unit(dir[i ? i - 1 : 0] + dir[i + 1 < n ? i : i - 1], dir[i ? i - 1 : 0]);
            right[i] = Unit(right[i] * std::cos(a) - Cross(t, right[i]) * std::sin(a));
        }
    }
    for (size_t i = 0; i < n; ++i)
        To(right[i], out.at[i].right);
}

Drawn AsDrawn(const Seen& line, const Cam& cam, float nearPlane, float nearL)
{
    Drawn d;
    if (line.at.empty())
        return d;
    const float* b = line.at[0].at;
    const float bx = cam.cx + cam.sx * b[0] / std::max(0.01f, b[2]), by = cam.cy + cam.sy * b[1] / std::max(0.01f, b[2]);
    d.start = b[2] > nearPlane && bx >= 0 && bx <= cam.W && by >= 0 && by <= cam.H;
    constexpr float kPiecePx = 8;
    constexpr float kNearM = 2000; // (m from its beginning) the near stretch only: the wedge, the join and where it meets the path
                                   // (farther a way round a body seen from afar folds on the screen as it truly goes: 180 degrees)
    const float s0 = std::max(0.0f, line.now); // (from the ship's anchor; the way flown behind it left out)
    constexpr float kEyeAtM = 1000; // (m from its beginning) where its height over the camera's eye is read
    float ax = 0, ay = 0, dx = 0, dy = 0, vertexS = 0;
    bool have = false, dir = false, eyeRead = false;
    std::vector<Seen::P> at; // (its near stretch, a point at least every kStepM: a long piece is seen too)
    constexpr float kStepM = 25;
    for (size_t i = 0; i < line.at.size() && (!i || line.at[i - 1].s <= s0 + kNearM); ++i)
    {
        const Seen::P q = line.at[i], o = i ? line.at[i - 1] : q;
        for (float s = std::max(o.s, s0) + kStepM; i && s < std::min(q.s, s0 + kNearM + 2 * kStepM); s += kStepM)
        {
            Seen::P m = q;
            for (int k = 0; k < 3; ++k)
                m.at[k] = o.at[k] + (q.at[k] - o.at[k]) * ((s - o.s) / (q.s - o.s));
            m.s = s, at.push_back(m);
        }
        at.push_back(q);
    }
    for (const Seen::P& p : at)
    {
        if (p.s < s0)
            continue;
        if (!eyeRead && p.s - s0 >= kEyeAtM) // (camera space: y up)
            d.eyeH = p.at[1], eyeRead = true;
        if (p.s - s0 > kNearM)
            break;
        const bool in = p.at[2] > std::max(1.0f, nearPlane);
        const float px = in ? cam.cx + cam.sx * p.at[0] / p.at[2] : 0, py = in ? cam.cy + cam.sy * p.at[1] / p.at[2] : 0;
        if (!in || px < 0 || px > cam.W || py < 0 || py > cam.H)
        {
            have = dir = false;
            continue;
        }
        if (!have)
        {
            ax = px, ay = py, have = true, vertexS = p.s;
            continue;
        }
        const float l = std::hypot(px - ax, py - ay);
        if (l < kPiecePx)
            continue;
        const float ux = (px - ax) / l, uy = (py - ay) / l;
        if (dir)
        {
            const float ang = std::acos(std::clamp(ux * dx + uy * dy, -1.0f, 1.0f));
            if (ang > d.bend) // (where: its corner)
                d.bend = ang, d.bendS = vertexS - s0;
            d.measured = true;
            float& part = vertexS - s0 <= nearL ? d.nearBend : d.farBend; // (the corner on its near stretch or past it)
            part = std::max(part, ang);
        }
        dx = ux, dy = uy, ax = px, ay = py, dir = true, vertexS = p.s;
    }
    return d;
}

void Hide(Seen& line, const Cam& cam, const std::vector<Body>& bodies, const std::function<bool(const float at[3])>& hull, int& asks)
{
    line.hidden.clear();
    constexpr float kNear = 3; // (m: nothing nearer is drawn)
    const float px = std::max(std::fabs(cam.sx), std::fabs(cam.sy));
    if (line.at.size() < 2 || bodies.empty() || !(px > 0))
        return;
    // the line's box on the screen, in shares of depth: a body whose disc never meets it hides none of it
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, far = 0;
    for (size_t i = 0; i < line.at.size(); ++i)
    {
        const float* a = line.at[i].at;
        const float z = std::max(a[2], kNear);
        x0 = std::min(x0, a[0] / z), x1 = std::max(x1, a[0] / z), y0 = std::min(y0, a[1] / z), y1 = std::max(y1, a[1] / z);
        far = std::max(far, Len(Of(a)));
    }
    std::vector<const Body*> in;
    for (const Body& b : bodies)
    {
        const V c{b.x, b.y, b.z};
        const float d = Len(c);
        if (!(b.r > 0) || b.z + b.r < kNear || d - b.r > far || (b.round && d <= b.r))
            continue;
        if (b.z > 1.5f * b.r)
        {
            const float w = 1.5f * b.r / b.z, x = b.x / b.z, y = b.y / b.z; // (wider than its disc: the rim's slant)
            if (x + w < x0 || x - w > x1 || y + w < y0 || y - w > y1)
                continue;
        }
        in.push_back(&b);
    }
    if (in.empty())
        return;
    enum class Is
    {
        Shown,
        Hidden,
        Unasked // inside a hull's sphere: only `hull` knows
    };
    auto spheres = [&](V p) {
        const float d = Len(p);
        const V u = p * (1 / std::max(d, 1e-3f));
        Is is = Is::Shown;
        for (const Body* b : in)
        {
            const V c{b->x, b->y, b->z};
            const float t = Dot(c, u), h2 = Dot(c, c) - t * t, w2 = b->r * b->r - h2;
            if (w2 <= 0 || t + std::sqrt(w2) < 0 || t - std::sqrt(w2) >= d)
                continue;
            // (a round body - a planet, a star, h2_navread.cpp Read: kCelestial - on the ray to the point and before it hides it:
            // the line beyond a planet stops at its limb, navline world3 strip_planet097)
            if (b->round || !hull)
                return Is::Hidden;
            is = Is::Unasked;
        }
        return is;
    };
    auto asked = [&](V p) {
        if (asks <= 0)
            return Is::Unasked;
        --asks;
        float at[3];
        To(p, at);
        return hull(at) ? Is::Hidden : Is::Shown;
    };
    auto point = [&](float s) {
        const auto after = std::upper_bound(line.at.begin() + 1, line.at.end() - 1, s, [](float v, const Seen::P& q) { return v < q.s; });
        const Seen::P &a = *(after - 1), &b = *after;
        return Of(a.at) + (Of(b.at) - Of(a.at)) * (b.s > a.s ? (s - a.s) / (b.s - a.s) : 0.0f);
    };
    // looked at every 16 px
    struct Look
    {
        float s;
        Is is;
    };
    std::vector<Look> looks;
    int wanted = 0;
    for (size_t i = 0; i + 1 < line.at.size(); ++i)
    {
        const V a = Of(line.at[i].at), b = Of(line.at[i + 1].at);
        const float s0 = line.at[i].s, s1 = line.at[i + 1].s;
        if (a.z < kNear && b.z < kNear)
            continue;
        const float za = std::max(a.z, kNear), zb = std::max(b.z, kNear);
        const float run = px * std::hypot(a.x / za - b.x / zb, a.y / za - b.y / zb);
        const int n = std::clamp(static_cast<int>(run / 16) + 1, 1, 48);
        for (int k = looks.empty() ? 0 : 1; k <= n; ++k)
        {
            // (steps even on the screen: 1 / z runs straight along it)
            const float g = static_cast<float>(k) / n, f = g * za / (g * za + (1 - g) * zb);
            looks.push_back({s0 + (s1 - s0) * f, spheres(a + (b - a) * f)});
            wanted += looks.back().is == Is::Unasked;
        }
    }
    // the questions spread evenly over where they are wanted, a third kept for the edges
    const int most = std::max(1, asks * 2 / 3), every = std::max(1, (wanted + most - 1) / most);
    int nth = 0;
    for (Look& l : looks)
        if (l.is == Is::Unasked && nth++ % every == 0)
            l.is = asked(point(l.s));
    // what was not asked takes the answers beside it; between two that differ stands an edge
    const Look* last = nullptr;
    float from = 0;
    for (const Look& l : looks)
    {
        if (l.is == Is::Unasked)
            continue;
        if (!last)
            from = l.s;
        else if (l.is != last->is)
        {
            float lo = last->s, hi = l.s; // (halved to 1/32 of a step, as long as questions are left)
            for (int z = 0; z < 5; ++z)
            {
                const float m = (lo + hi) / 2;
                const V p = point(m);
                Is is = spheres(p);
                if (is == Is::Unasked)
                    is = asked(p);
                if (is == Is::Unasked)
                    break;
                (is == last->is ? lo : hi) = m;
            }
            const float e = (lo + hi) / 2;
            if (last->is == Is::Hidden)
                line.hidden.push_back({from, e});
            from = e;
        }
        last = &l;
    }
    if (last && last->is == Is::Hidden)
        line.hidden.push_back({from, line.at.back().s});
}
} // namespace navway
