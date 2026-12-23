// The target's wire view (h2_wire.h).
#include "h2_wire.h"
#include "h2_modelcell.h" // (Seen: the one way a model is seen)

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

namespace h2
{
namespace
{
constexpr float kRad = 0.01745329252f;
// the game's eye (0x6127B4 = 35 degrees, 0x5D8468 = 1.1): its distance from the middle over the model's radius
const float kEyeAt = 1.1f / std::tan(35 * kRad);
// a point of the unit ball at most this far from the view's middle (the ball's own outline from there): the scale's end, so no
// model is cut and none breathes as it turns
const float kMostOut = 1 / std::sqrt(kEyeAt * kEyeAt - 1);
// ---- the look; px: the screen's
constexpr float kFar = 0.26f, kNear = 1.0f; // a line's light at the far end of the model and at the near end
constexpr float kGlow = 0.42f;              // the soft light round the lines, its share of theirs
constexpr size_t kMostLines = 2600, kMostMounted = 160; // a model drawn by its hard edges: about this many at most (its sharpest)
constexpr int kBallSides = 16;              // the game's ball: 16 x 16

std::string Lower(const std::string& s)
{
    std::string o = s;
    for (char& c : o)
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    return o;
}
std::string Lower(const std::wstring& s)
{
    std::string o;
    for (wchar_t c : s)
        o += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c < 128 ? static_cast<char>(c) : '?';
    return o;
}
// about its middle (its box's, as the game's), the farthest point at 1; false: nothing with a size
bool Centred(WireModel& m)
{
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (const uint32_t i : m.lines)
        for (int k = 0; k < 3; ++k)
            lo[k] = std::min(lo[k], m.points[i].v[k]), hi[k] = std::max(hi[k], m.points[i].v[k]);
    float far2 = 0;
    for (const uint32_t i : m.lines)
    {
        float d = 0;
        for (int k = 0; k < 3; ++k)
        {
            const float v = m.points[i].v[k] - (lo[k] + hi[k]) / 2;
            d += v * v;
        }
        far2 = std::max(far2, d);
    }
    if (!(far2 > 0) || !std::isfinite(far2))
        return false;
    const float k1 = 1 / std::sqrt(far2);
    for (shipshape::P3& p : m.points)
        for (int k = 0; k < 3; ++k)
            p.v[k] = (p.v[k] - (lo[k] + hi[k]) / 2) * k1;
    return true;
}
// A part's hard edges: where two of its faces meet at an angle, and where one ends. (Meshes hold a corner once for each face
// that shades it apart: corners in one place are one here.)
struct Edge
{
    uint32_t a = 0, b = 0;
    uint16_t part = 0;
    float bend = 0; // 1 - the cosine between its faces; an end: 2
};
void HardEdges(const shipshape::Model& m, size_t most, std::vector<Edge>& out)
{
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f}, size = 0;
    for (const shipshape::P3& p : m.points)
        for (int k = 0; k < 3; ++k)
            lo[k] = std::min(lo[k], p.v[k]), hi[k] = std::max(hi[k], p.v[k]), size = std::max(size, hi[k] - lo[k]);
    if (!(size > 0))
        return;
    struct Meet
    {
        float n[3] = {};
        int faces = 0;
        float bend = 2;
    };
    for (size_t pi = 0; pi < m.parts.size() && pi < 0xFFFF; ++pi)
    {
        const shipshape::Part& part = m.parts[pi];
        std::unordered_map<uint64_t, uint32_t> place; // a spot -> the first point there
        auto at = [&](uint32_t i) {
            uint64_t key = 0;
            for (int k = 0; k < 3; ++k)
                key = key << 21 | (static_cast<uint64_t>((m.points[i].v[k] - lo[k]) / size * 100000 + 0.5f) & 0x1FFFFF);
            return place.emplace(key, i).first->second;
        };
        std::map<std::pair<uint32_t, uint32_t>, Meet> edges; // (in an order of its own, so the same file gives the same lines)
        for (size_t t = part.tri0; t + 2 < part.tri1; t += 3)
        {
            const uint32_t c[3] = {at(m.tris[t]), at(m.tris[t + 1]), at(m.tris[t + 2])};
            const float *a = m.points[c[0]].v, *b = m.points[c[1]].v, *d = m.points[c[2]].v;
            const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, w[3] = {d[0] - a[0], d[1] - a[1], d[2] - a[2]};
            float n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
            const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (!(l > 0))
                continue;
            for (float& v : n)
                v /= l;
            for (int k = 0; k < 3; ++k)
            {
                const uint32_t p = c[k], q = c[(k + 1) % 3];
                if (p == q)
                    continue;
                Meet& e = edges[{std::min(p, q), std::max(p, q)}];
                if (!e.faces++)
                    std::copy_n(n, 3, e.n);
                else // (either way round: some mods' files wind their faces both ways)
                    e.bend = std::min(e.bend, 1 - std::fabs(n[0] * e.n[0] + n[1] * e.n[1] + n[2] * e.n[2]));
            }
        }
        for (const auto& [ab, e] : edges)
            if (e.bend > 0.13f) // (30 degrees)
                out.push_back({ab.first, ab.second, static_cast<uint16_t>(pi), e.bend});
    }
    if (out.size() <= most)
        return;
    std::vector<float> bends;
    for (const Edge& e : out)
        bends.push_back(e.bend);
    std::nth_element(bends.begin(), bends.begin() + static_cast<ptrdiff_t>(most), bends.end(), std::greater<float>());
    const float least = bends[most];
    size_t kept = 0;
    for (const Edge& e : out)
        if (e.bend >= least && kept < 2 * most)
            out[kept++] = e;
    out.resize(kept);
}

float Clamp1(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
// the view's texels: each the strongest line over it, its light and its tone
struct Plane
{
    int n;
    std::vector<float> light;
    std::vector<WireTone> tone;
    explicit Plane(int side) : n(side), light(static_cast<size_t>(side) * side, 0.0f), tone(light.size(), kWireWhole) {}
    void Put(int x, int y, float a, WireTone t)
    {
        if (x < 0 || y < 0 || x >= n || y >= n)
            return;
        const size_t i = static_cast<size_t>(y) * n + x;
        if (a > light[i])
            light[i] = a, tone[i] = t;
    }
    // a line `w` px wide, its light from la to lb: stepped along its longer way, the texels its width touches at each step
    void Line(P a, P b, float la, float lb, float w, WireTone t)
    {
        const bool steep = std::fabs(b.y - a.y) > std::fabs(b.x - a.x);
        if (steep)
            std::swap(a.x, a.y), std::swap(b.x, b.y);
        if (b.x < a.x)
            std::swap(a, b), std::swap(la, lb);
        const float len = b.x - a.x, slope = len > 1e-4f ? (b.y - a.y) / len : 0, square = 1 / std::sqrt(1 + slope * slope);
        const float reach = (w / 2 + 0.5f) / square;
        const int x0 = std::max(0, static_cast<int>(std::floor(a.x - 0.5f))), x1 = std::min(n - 1, static_cast<int>(std::ceil(b.x - 0.5f)));
        for (int x = x0; x <= x1; ++x)
        {
            const float mid = std::max(a.x, std::min(b.x, x + 0.5f)), y = a.y + slope * (mid - a.x);
            const float end = Clamp1(1.5f - std::max(a.x - (x + 0.5f), (x + 0.5f) - b.x) - 0.5f); // (an end fades over its last texel)
            const float l = la + (lb - la) * (len > 1e-4f ? (mid - a.x) / len : 0.5f);
            for (int yy = static_cast<int>(std::floor(y - reach)); yy <= static_cast<int>(std::ceil(y + reach)); ++yy)
                if (const float c = Clamp1(w / 2 + 0.5f - std::fabs(yy + 0.5f - y) * square) * end * l; c > 0.004f)
                    steep ? Put(yy, x, c, t) : Put(x, yy, c, t);
        }
    }
};
// the soft light round the lines: their light spread by two passes of a box each way, in their own tones
void Spread(std::vector<float>& f, int n, int r)
{
    std::vector<float> row(static_cast<size_t>(n));
    for (int pass = 0; pass < 4; ++pass)
        for (int i = 0; i < n; ++i)
        {
            const int step = pass % 2 ? n : 1;
            float* at = &f[static_cast<size_t>(pass % 2 ? i : i * n)];
            float sum = 0;
            for (int x = 0; x < std::min(r, n); ++x)
                sum += at[x * step];
            for (int x = 0; x < n; ++x)
            {
                sum += (x + r < n ? at[(x + r) * step] : 0) - (x - r - 1 >= 0 ? at[(x - r - 1) * step] : 0);
                row[static_cast<size_t>(x)] = sum / static_cast<float>(2 * r + 1);
            }
            for (int x = 0; x < n; ++x)
                at[x * step] = row[static_cast<size_t>(x)];
        }
}
void Texels(const Plane& p, const WireLook& k, std::vector<uint32_t>& out)
{
    const size_t count = p.light.size();
    out.assign(count, 0u);
    const int r = std::max(1, static_cast<int>(std::lround(1.6f * k.line)));
    std::vector<float> glow[kWireTones];
    bool used[kWireTones] = {};
    for (size_t i = 0; i < count; ++i)
        if (p.light[i] > 0)
            used[p.tone[i]] = true;
    for (int t = 0; t < kWireTones; ++t)
        if (used[t])
        {
            glow[t].assign(count, 0.0f);
            for (size_t i = 0; i < count; ++i)
                glow[t][i] = p.tone[i] == t ? p.light[i] : 0;
            Spread(glow[t], p.n, r);
        }
    for (size_t i = 0; i < count; ++i)
    {
        float c[3] = {}, most = 0;
        auto add = [&](uint32_t rgb, float a) {
            for (int s = 0; s < 3; ++s)
                c[s] += static_cast<float>(rgb >> (16 - 8 * s) & 0xFF) / 255 * a;
        };
        add(k.tone[p.tone[i]], p.light[i]);
        for (int t = 0; t < kWireTones; ++t)
            if (used[t])
                add(t == kWireWhole ? k.light : k.tone[t], kGlow * k.glow * glow[t][i] * (1 - p.light[i]));
        for (float v : c)
            most = std::max(most, v);
        if (!(most > 0))
            continue;
        // (added light is colour x alpha: the brightest channel whole, the alpha its light)
        uint32_t px = static_cast<uint32_t>(Clamp1(most) * 255 + 0.5f) << 24;
        for (int s = 0; s < 3; ++s)
            px |= static_cast<uint32_t>(Clamp1(c[s] / most) * 255 + 0.5f) << (16 - 8 * s);
        out[i] = px;
    }
}
} // namespace

WireModel WireModelOf(const shipshape::Model& m, bool hull)
{
    WireModel w;
    w.mounts = m.mounts, w.child = m.child;
    for (const shipshape::Part& p : m.parts)
        w.part.push_back(Lower(p.object)), w.parent.push_back(p.parent), w.mounted.push_back(-1);
    if (m.wire.size() >= 2)
    {
        w.points = m.wirePoints, w.ownLines = true;
        for (size_t pi = 0; pi < m.parts.size() && pi < 0xFFFF; ++pi)
            for (size_t i = m.parts[pi].wire0; i + 1 < m.parts[pi].wire1; i += 2)
                w.lines.push_back(m.wire[i]), w.lines.push_back(m.wire[i + 1]), w.partOf.push_back(static_cast<uint16_t>(pi));
    }
    else
    {
        std::vector<Edge> edges;
        HardEdges(m, hull ? kMostLines : kMostMounted, edges);
        w.points = m.points;
        for (const Edge& e : edges)
            w.lines.push_back(e.a), w.lines.push_back(e.b), w.partOf.push_back(e.part);
    }
    return w;
}

WireModel WireWhole(const WireModel& hull, const std::vector<TargetMount>& mounts, const std::vector<const WireModel*>& models)
{
    WireModel w = hull;
    for (size_t i = 0; i < mounts.size() && i < models.size() && w.part.size() < 0xFFFF; ++i)
    {
        const WireModel* it = models[i];
        if (!it || !it->ok() || !mounts[i].place.Has())
            continue;
        auto find = [](const WireModel& m, uint32_t name) {
            return std::find_if(m.mounts.begin(), m.mounts.end(), [&](const shipshape::Mount& s) { return s.name == name; });
        };
        const auto on = find(hull, mounts[i].place.v), by = find(*it, it->child);
        if (on == hull.mounts.end()) // (no such place on this model: nothing to hang it on)
            continue;
        const shipshape::Mount own = by == it->mounts.end() ? shipshape::Mount() : *by; // (none of its own: it hangs by its origin)
        const uint32_t base = static_cast<uint32_t>(w.points.size());
        for (const shipshape::P3& p : it->points)
        {
            // (its own place laid onto the hull's: out of the one's frame by the turn's transpose, into the other's)
            float d[3], q[3];
            for (int k = 0; k < 3; ++k)
                d[k] = p.v[k] - own.at.v[k];
            for (int k = 0; k < 3; ++k)
                q[k] = own.turn[k] * d[0] + own.turn[3 + k] * d[1] + own.turn[6 + k] * d[2];
            shipshape::P3 at;
            for (int k = 0; k < 3; ++k)
                at.v[k] = on->turn[3 * k] * q[0] + on->turn[3 * k + 1] * q[1] + on->turn[3 * k + 2] * q[2] + on->at.v[k];
            w.points.push_back(at);
        }
        for (const uint32_t l : it->lines)
            w.lines.push_back(base + l);
        w.partOf.insert(w.partOf.end(), it->partOf.size(), static_cast<uint16_t>(w.part.size()));
        w.part.push_back({}), w.parent.push_back(on->part), w.mounted.push_back(static_cast<int>(i));
    }
    if (!Centred(w))
        w = WireModel();
    return w;
}

WireModel WireBall()
{
    WireModel w;
    w.part.push_back("root"), w.parent.push_back(-1), w.mounted.push_back(-1);
    auto line = [&](uint32_t a, uint32_t b) { w.lines.push_back(a), w.lines.push_back(b), w.partOf.push_back(0); };
    for (int i = 0; i <= kBallSides; ++i) // (from pole to pole)
        for (int j = 0; j < kBallSides; ++j)
        {
            const float p = 180 * kRad * static_cast<float>(i) / kBallSides, y = 360 * kRad * static_cast<float>(j) / kBallSides;
            w.points.push_back({{std::sin(p) * std::cos(y), std::cos(p), std::sin(p) * std::sin(y)}});
            const uint32_t at = static_cast<uint32_t>(i * kBallSides + j), next = static_cast<uint32_t>(i * kBallSides + (j + 1) % kBallSides);
            if (i > 0 && i < kBallSides)
                line(at, next);
            if (i < kBallSides)
                line(at, at + kBallSides);
        }
    return w;
}

float WireEyeAt() { return kEyeAt; }
bool WireRoom(const Model& m, const FrameIn& in)
{
    return in.wires && m.target.shape.Has() && !(in.wire && in.wire->none && in.wire->id == m.target.id.v);
}

float WireRoll(float yaw, float pitch, const V3& right, const V3& up)
{
    const Eye e{yaw, pitch, 0};
    const V3 u = SeenBy(e, up), r = SeenBy(e, right);
    return (std::fabs(u.z) <= 0.98f ? std::atan2(-u.x, -u.y) : std::atan2(-r.y, r.x)) / kRad;
}

bool WireAsked(const Frame& f, const Model& m, WireAsk& out)
{
    const Target& t = m.target;
    if (!t.id.Has() || !t.shape.Has() || (!t.arch.Has() && t.shape.v != kShapeBall))
        return false;
    for (const Fact<float>* v : {&t.eyeYaw, &t.eyePitch, &t.eyeRoll})
        if (!v->Has() || !std::isfinite(v->v))
            return false;
    for (const ElementOut& e : f.els)
        if (e.row && e.row->kind == kElCard && e.shown && e.ok && e.wire.n)
        {
            out.id = t.id.v, out.arch = t.arch.Has() ? t.arch.v : 0, out.shape = t.shape.v;
            out.eye.yaw = t.eyeYaw.v, out.eye.pitch = t.eyePitch.v, out.eye.roll = t.eyeRoll.v;
            out.look = e.wire, out.parts = t.parts, out.mounts = t.mounts;
            out.sub = t.sub.Has() && t.sub.v >= 0 && t.sub.v < static_cast<int>(t.mounts.size()) ? t.sub.v : -1;
            return true;
        }
    return false;
}

PartTone ToneOf(const Fact<float>& health, WireTone whole)
{
    const float lost = health.Has() ? 1 - health.v : 0;
    if (health.Has() && !(health.v > 0))
        return {whole, false, true};
    return {lost >= 0.5f ? kWireHalf : lost >= 0.25f ? kWireQuarter : whole, lost > 0.75f, false};
}
PartTone ToneOf(const TargetMount& t) { return ToneOf(t.health, t.armed.Has() && t.armed.v ? kWireGun : kWireMounted); }
// the hurt parts in a colour of their own are the same ones in the same colours (both lists in the game's order)
static bool SameParts(const std::vector<TargetPart>& a, const std::vector<TargetPart>& b)
{
    auto next = [](const std::vector<TargetPart>& of, size_t i) {
        while (i < of.size() && ToneOf(of[i].health, kWireWhole) == PartTone())
            ++i;
        return i;
    };
    size_t i = next(a, 0), j = next(b, 0);
    for (; i < a.size() && j < b.size(); i = next(a, i + 1), j = next(b, j + 1))
        if (a[i].name.v != b[j].name.v || !(ToneOf(a[i].health, kWireWhole) == ToneOf(b[j].health, kWireWhole)))
            return false;
    return i >= a.size() && j >= b.size();
}
bool WireFits(const std::vector<TargetMount>& a, const std::vector<TargetMount>& b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](const TargetMount& x, const TargetMount& y) { return x.arch.v == y.arch.v && x.place.v == y.place.v; });
}
bool WireSame(const WireAsk& a, const WireAsk& b)
{
    if (a.id != b.id || a.arch != b.arch || a.shape != b.shape || a.look.n != b.look.n || a.look.line != b.look.line || a.look.low != b.look.low || a.look.wide != b.look.wide ||
        !std::equal(a.look.tone, a.look.tone + kWireTones, b.look.tone) || a.look.light != b.look.light || a.look.glow != b.look.glow || !SameParts(a.parts, b.parts) ||
        !WireFits(a.mounts, b.mounts) || a.sub != b.sub || a.look.camTo != b.look.camTo || a.look.camFrom != b.look.camFrom || a.look.camMove != b.look.camMove ||
        a.look.camFill != b.look.camFill ||
        !std::equal(a.mounts.begin(), a.mounts.end(), b.mounts.begin(), [](const TargetMount& x, const TargetMount& y) { return ToneOf(x) == ToneOf(y); }))
        return false;
    const Seen s(a.eye), t(b.eye);
    float most = 0; // (how far the farthest point of the unit ball moves)
    for (const auto& [p, q] : {std::pair<V3, V3>{s.ax, t.ax}, {s.ay, t.ay}, {s.az, t.az}})
        most = std::max(most, std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z)));
    return most * a.look.n / 2 < 0.35f;
}

bool BakeWire(const WireModel& m, const WireAsk& ask, WireShot& out)
{
    const WireLook& k = ask.look;
    out.id = ask.id, out.n = 0, out.still.clear(), out.beat.clear(), out.chosen.clear();
    if (!m.ok() || k.n < 8 || k.n > 1024 || !(k.line > 0))
        return false;
    std::vector<PartTone> tone(m.part.size());
    for (size_t i = 0; i < tone.size(); ++i)
        if (const int at = m.mounted[i]; at >= 0 && at < static_cast<int>(ask.mounts.size()))
            tone[i] = ToneOf(ask.mounts[static_cast<size_t>(at)]);
    for (const TargetPart& p : ask.parts)
        if (p.name.Has())
        {
            const std::string name = Lower(p.name.v);
            for (size_t i = 0; i < m.part.size(); ++i)
                if (m.mounted[i] < 0 && m.part[i] == name)
                    tone[i] = ToneOf(p.health, kWireWhole);
        }
    for (size_t i = 0; i < tone.size(); ++i)
        for (int on = m.parent[i], depth = 0; on >= 0 && depth < 32; on = m.parent[static_cast<size_t>(on)], ++depth)
            tone[i].gone |= tone[static_cast<size_t>(on)].gone;
    const Seen s(ask.eye);
    const float pad = 2.5f * k.line + 1, scale = (k.n / 2.0f - pad) / kMostOut, mid = k.n / 2.0f;
    // (a mounted thing's parts: its own and what hangs on it)
    auto partsOf = [&](int sub, std::vector<char>& out) {
        bool any = false;
        out.assign(m.part.size(), 0);
        for (size_t i = 0; sub >= 0 && i < out.size(); ++i)
        {
            for (int on = static_cast<int>(i), depth = 0; on >= 0 && depth < 32 && !out[i]; on = m.parent[static_cast<size_t>(on)], ++depth)
                out[i] = m.mounted[static_cast<size_t>(on)] == sub;
            any |= out[i] && !tone[i].gone;
        }
        return any;
    };
    // THE PART CAMERA (WireLook::camTo; -1 and no move: the view as ever, the lines below the same). The eye's three axes in the
    // model's own numbers (rows of Seen's products); a camera is the axis toward the eye, the point it looks at and its zoom, its
    // up the player's as far as it can be. On a part: the eye comes round to the part's side of the target (its middle's
    // direction, a share of the player's own sight kept so the turn is never a flip), looks at the part's middle, and zooms
    // until the part's half size is `camFill` of the view (never under the whole's, never over kZoomMost). On its way: the axis
    // along the arc between the two, the point and the zoom between them.
    struct Cam
    {
        V3 z, c;
        float zoom = 1;
    };
    const V3 bx = {s.ax.x, s.ay.x, s.az.x}, by = {s.ax.y, s.ay.y, s.az.y}, bz = {s.ax.z, s.ay.z, s.az.z};
    auto dot = [](const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    auto cross = [](const V3& a, const V3& b) { return V3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    auto unit = [&](const V3& a, const V3& or_) {
        const float l = std::sqrt(dot(a, a));
        return l > 1e-5f ? V3{a.x / l, a.y / l, a.z / l} : or_;
    };
    const float hand = dot(cross(bx, by), bz) < 0 ? -1.0f : 1.0f;
    struct Axes
    {
        V3 x, y, z;
    };
    auto axesOf = [&](const V3& z) {
        V3 y = {by.x - dot(by, z) * z.x, by.y - dot(by, z) * z.y, by.z - dot(by, z) * z.z};
        if (dot(y, y) < 0.01f) // (looking along the player's up: the player's right holds the view)
        {
            const V3 t = cross(z, bx);
            y = {hand * t.x, hand * t.y, hand * t.z};
        }
        y = unit(y, by);
        const V3 t = cross(y, z);
        return Axes{V3{hand * t.x, hand * t.y, hand * t.z}, y, z};
    };
    constexpr float kZoomMost = 2.2f, kOwnSight = 0.45f; // (3.5 let a long thin part push the hull out of the view: too much, OW 2512)
    auto camOf = [&](int sub) {
        Cam cam{bz, {}, 1};
        std::vector<char> its;
        if (sub < 0 || !partsOf(sub, its))
            return cam;
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        std::vector<uint32_t> pts;
        for (size_t l = 0; l < m.partOf.size(); ++l)
            if (m.partOf[l] < its.size() && its[m.partOf[l]])
                for (const uint32_t at : {m.lines[2 * l], m.lines[2 * l + 1]})
                {
                    pts.push_back(at);
                    for (int a = 0; a < 3; ++a)
                        lo[a] = std::min(lo[a], m.points[at].v[a]), hi[a] = std::max(hi[a], m.points[at].v[a]);
                }
        if (pts.empty())
            return cam;
        cam.c = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
        const V3 out = unit(cam.c, bz);
        cam.z = unit({out.x + kOwnSight * bz.x, out.y + kOwnSight * bz.y, out.z + kOwnSight * bz.z}, bz);
        const Axes a = axesOf(cam.z);
        float most = 0; // (its farthest point from its middle in the view, px at zoom 1)
        for (const uint32_t at : pts)
        {
            const V3 d = {m.points[at].v[0] - cam.c.x, m.points[at].v[1] - cam.c.y, m.points[at].v[2] - cam.c.z};
            const float near1 = scale / std::max(0.2f, kEyeAt - dot(a.z, d));
            most = std::max(most, std::hypot(dot(a.x, d), dot(a.y, d)) * near1);
        }
        cam.zoom = std::max(1.0f, std::min(kZoomMost, k.camFill * k.n / std::max(1.0f, most)));
        return cam;
    };
    const bool turns = k.camTo >= 0 || k.camFrom >= 0;
    Cam cam{bz, {}, 1};
    if (turns)
    {
        const Cam a = camOf(k.camFrom), b = camOf(k.camTo);
        const float w = Clamp1(k.camMove), d = std::max(-1.0f, std::min(1.0f, dot(a.z, b.z))), ang = std::acos(d);
        if (ang < 1e-3f || w >= 1)
            cam.z = b.z;
        else
        {
            // (straight across: round by the player's up)
            const V3 perp = ang > 3.09f ? unit({by.x - dot(by, a.z) * a.z.x, by.y - dot(by, a.z) * a.z.y, by.z - dot(by, a.z) * a.z.z}, bx)
                                        : unit({b.z.x - d * a.z.x, b.z.y - d * a.z.y, b.z.z - d * a.z.z}, bx);
            const float at = ang * w;
            cam.z = unit({a.z.x * std::cos(at) + perp.x * std::sin(at), a.z.y * std::cos(at) + perp.y * std::sin(at), a.z.z * std::cos(at) + perp.z * std::sin(at)}, b.z);
        }
        cam.c = {a.c.x + (b.c.x - a.c.x) * w, a.c.y + (b.c.y - a.c.y) * w, a.c.z + (b.c.z - a.c.z) * w};
        cam.zoom = std::exp(std::log(a.zoom) + (std::log(b.zoom) - std::log(a.zoom)) * w);
    }
    const Axes ax = turns ? axesOf(cam.z) : Axes{bx, by, bz};
    std::vector<V3> seen(m.points.size());
    for (size_t i = 0; i < seen.size(); ++i)
    {
        const V3 d = {m.points[i].v[0] - cam.c.x, m.points[i].v[1] - cam.c.y, m.points[i].v[2] - cam.c.z};
        const V3 q = turns ? V3{dot(ax.x, d), dot(ax.y, d), dot(ax.z, d)} : s.At(m.points[i].v);
        const float near1 = cam.zoom * scale / std::max(0.2f, kEyeAt - q.z);
        seen[i] = {mid + q.x * near1, mid + q.y * near1, kFar + (kNear - kFar) * Clamp1(0.5f + 0.5f * q.z)};
    }
    const bool beats = std::any_of(tone.begin(), tone.end(), [](const PartTone& t) { return t.beats && !t.gone; });
    Plane still(k.n), beat(beats ? k.n : 0);
    // (the chosen part's own picture: the lines of the thing mounted there and of what hangs on it, white and as wide as a beat's)
    std::vector<char> picked;
    const bool picks = partsOf(ask.sub, picked);
    Plane chosen(picks ? k.n : 0);
    float box[4] = {1e9f, 1e9f, -1e9f, -1e9f};
    for (size_t l = 0; l < m.partOf.size(); ++l)
    {
        const PartTone t = m.partOf[l] < tone.size() ? tone[m.partOf[l]] : PartTone();
        if (t.gone)
            continue;
        const V3 &a = seen[m.lines[2 * l]], &b = seen[m.lines[2 * l + 1]];
        if (picks && m.partOf[l] < picked.size() && picked[m.partOf[l]])
        {
            chosen.Line({a.x, a.y}, {b.x, b.y}, 1, 1, 1.25f * k.line, kWireChosen); // (a little wider than its own lines: a small gun stays lines, no blob)
            box[0] = std::min({box[0], a.x, b.x}), box[1] = std::min({box[1], a.y, b.y}), box[2] = std::max({box[2], a.x, b.x}), box[3] = std::max({box[3], a.y, b.y});
        }
        const float low = t.beats ? k.low : 1; // (steady at the beat's low, so it never looks gone; its brighter copy over it)
        still.Line({a.x, a.y}, {b.x, b.y}, a.z * low, b.z * low, k.line, t.tone);
        if (t.beats)
            beat.Line({a.x, a.y}, {b.x, b.y}, a.z, b.z, k.wide, t.tone);
    }
    out.n = k.n, Texels(still, k, out.still);
    if (beats)
        Texels(beat, k, out.beat);
    if (picks && box[2] >= box[0])
        Texels(chosen, k, out.chosen), std::copy(box, box + 4, out.box);
    return true;
}
} // namespace h2
