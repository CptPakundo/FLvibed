// The wire over a live ship (h2_shipwire.h).
#include "h2_shipwire.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
constexpr float kDeg = 57.2957795f;
// a face holds a line's middle: this near to its plane and this little past its sides (shares of the body's size and of the face)
constexpr float kOnFace = 0.0015f, kPast = 0.01f;
constexpr float kAlong = 0.03f; // ... and the line lies along it: the sine between them at most
// a line on no face: the faces round it are those this near at most (shares of the body's size), and those hardly farther than the nearest
constexpr float kRound = 0.03f, kHardlyFarther = 0.006f;
constexpr float kSame = 0.9998f, kBack = -0.87f; // two normals' cosine: one face; the other side of a thin plate (150 degrees), no bend
constexpr size_t kLinesAStep = 64;

float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void Less(const float* a, const float* b, float* o)
{
    for (int i = 0; i < 3; ++i)
        o[i] = a[i] - b[i];
}
void Cross(const float* a, const float* b, float* o)
{
    o[0] = a[1] * b[2] - a[2] * b[1], o[1] = a[2] * b[0] - a[0] * b[2], o[2] = a[0] * b[1] - a[1] * b[0];
}
float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
// the square of a point's distance to a segment from o along d
float ToSide(const float* q, const float* o, const float* d)
{
    float w[3];
    Less(q, o, w);
    const float n = Dot(d, d), t = n > 0 ? Clamp(Dot(w, d) / n, 0, 1) : 0;
    for (int i = 0; i < 3; ++i)
        w[i] -= d[i] * t;
    return Dot(w, w);
}
uint32_t Coloured(uint32_t rgb, float light) // premultiplied
{
    const uint32_t k = static_cast<uint32_t>(Clamp(light, 0, 1) * 255 + 0.5f);
    auto part = [&](int shift) { return ((rgb >> shift & 0xFF) * k + 127) / 255 << shift; };
    return k << 24 | part(16) | part(8) | part(0);
}
} // namespace

ShipLinesMake::ShipLinesMake(std::shared_ptr<const shipshape::Model> m, bool hull) : model_(std::move(m)), hull_(hull)
{
    if (model_ && model_->ok())
        out.file = model_->file, out.mounts = model_->mounts, out.child = model_->child;
}

void ShipLinesMake::Faces(const shipshape::Part& p)
{
    faces_.clear();
    for (size_t t = p.tri0; t + 2 < p.tri1; t += 3)
    {
        Face f;
        const float *a = model_->points[model_->tris[t]].v, *b = model_->points[model_->tris[t + 1]].v, *c = model_->points[model_->tris[t + 2]].v;
        std::copy_n(a, 3, f.a), Less(b, a, f.u), Less(c, a, f.v), Cross(f.u, f.v, f.n);
        const float n = std::sqrt(Dot(f.n, f.n));
        if (!(n > 1e-12f))
            continue;
        f.area2 = n, f.reach = 0;
        for (int i = 0; i < 3; ++i)
            f.n[i] /= n, f.mid[i] = (a[i] + b[i] + c[i]) / 3;
        for (const float* e : {a, b, c})
        {
            float d[3];
            Less(e, f.mid, d);
            f.reach = std::max(f.reach, Dot(d, d));
        }
        f.reach = std::sqrt(f.reach);
        faces_.push_back(f);
    }
}

void ShipLinesMake::Look(const float a[3], const float b[3], ShipLine& l) const
{
    float mid[3], d[3], near2 = kRound * size_ * kRound * size_;
    for (int i = 0; i < 3; ++i)
        mid[i] = (a[i] + b[i]) / 2, d[i] = b[i] - a[i];
    const float length = std::sqrt(Dot(d, d)), on = kOnFace * size_;
    const float* held[8];
    int n = 0;
    std::vector<std::pair<float, const Face*>> round; // (those near enough, by the square of their distance)
    for (const Face& f : faces_)
    {
        float q[3];
        Less(mid, f.mid, q);
        const float within = f.reach + kRound * size_;
        if (Dot(q, q) > within * within)
            continue;
        Less(mid, f.a, q);
        const float off = Dot(q, f.n);
        if (off * off > near2)
            continue;
        float c[3];
        Cross(q, f.v, c);
        const float u = Dot(c, f.n) / f.area2;
        Cross(f.u, q, c);
        const float v = Dot(c, f.n) / f.area2;
        if (std::fabs(off) < on && std::fabs(Dot(f.n, d)) < kAlong * length + on && u > -kPast && v > -kPast && u + v < 1 + kPast)
        {
            if (n < 8 && std::none_of(held, held + n, [&](const float* h) { return std::fabs(Dot(h, f.n)) > kSame; }))
                held[n++] = f.n;
            continue;
        }
        if (n)
            continue;
        float far2 = off * off;
        if (u < 0 || v < 0 || u + v > 1)
        {
            float e[3], o[3];
            Less(f.v, f.u, e);
            for (int i = 0; i < 3; ++i)
                o[i] = f.a[i] + f.u[i];
            far2 = std::min({ToSide(mid, f.a, f.u), ToSide(mid, f.a, f.v), ToSide(mid, o, e)});
        }
        if (far2 < near2)
            round.push_back({far2, &f});
    }
    if (!n && !round.empty())
    {
        const auto first = std::min_element(round.begin(), round.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
        const float most = std::sqrt(first->first) + kHardlyFarther * size_;
        held[n++] = first->second->n;
        for (const auto& r : round)
            if (n < 8 && r.first < most * most)
                held[n++] = r.second->n;
        l.bend = -1;
    }
    else
        l.bend = n ? 0.0f : -1.0f;
    if (!n)
        return;
    l.sure = l.bend == 0 && n < 3;
    int x = 0, y = -1;
    float least = kSame;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (const float c = Dot(held[i], held[j]); c < least && c > kBack)
                least = c, x = i, y = j;
    std::copy_n(held[x], 3, l.face[0]), l.faces = 1;
    if (y >= 0)
        std::copy_n(held[y], 3, l.face[1]), l.faces = 2;
    if (l.bend == 0 && y >= 0)
        l.bend = std::acos(Clamp(least, -1, 1)) * kDeg;
}

bool ShipLinesMake::Step()
{
    if (!begun_)
    {
        begun_ = true;
        if (!model_ || !model_->ok())
            return out.why = model_ ? std::string(shipshape::WhyName(model_->why)) + " " + model_->detail : "no model", false;
        wire_ = WireModelOf(*model_, hull_);
        out.part = wire_.part, out.ownLines = wire_.ownLines;
        out.lines.reserve(wire_.partOf.size());
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (const shipshape::P3& p : model_->points)
            for (int k = 0; k < 3; ++k)
                lo[k] = std::min(lo[k], p.v[k]), hi[k] = std::max(hi[k], p.v[k]);
        for (int k = 0; k < 3; ++k)
            size_ = std::max(size_, (hi[k] - lo[k]) / 2);
        return true;
    }
    for (size_t i = 0; i < kLinesAStep && line_ < wire_.partOf.size(); ++i, ++line_)
    {
        const int part = wire_.partOf[line_];
        const shipshape::Part& p = model_->parts[static_cast<size_t>(part)];
        if (part != part_)
        {
            for (; part_ < part; ++part_) // (the lines stand in their parts' order: WireModelOf)
                out.from.push_back(static_cast<uint32_t>(out.lines.size()));
            Faces(p);
        }
        ShipLine l;
        const float *a = wire_.points[wire_.lines[2 * line_]].v, *b = wire_.points[wire_.lines[2 * line_ + 1]].v;
        Look(a, b, l), l.part = static_cast<uint16_t>(part);
        // into the part's own frame
        auto own = [&](const float* v, bool place, float* o) {
            float d[3];
            for (int k = 0; k < 3; ++k)
                d[k] = place ? v[k] - p.at.v[k] : v[k];
            for (int k = 0; k < 3; ++k)
                o[k] = p.turn[k] * d[0] + p.turn[3 + k] * d[1] + p.turn[6 + k] * d[2];
        };
        own(a, true, l.a.v), own(b, true, l.b.v);
        for (int f = 0; f < l.faces; ++f)
        {
            float n[3];
            own(l.face[f], false, n), std::copy_n(n, 3, l.face[f]);
        }
        if (std::isfinite(Dot(l.a.v, l.a.v)) && std::isfinite(Dot(l.b.v, l.b.v)))
            out.lines.push_back(l);
    }
    if (line_ < wire_.partOf.size())
        return true;
    out.from.resize(out.part.size() + 1, static_cast<uint32_t>(out.lines.size()));
    if (out.lines.empty())
        out.why = "no line and no hard edge in " + model_->file;
    wire_ = WireModel(), faces_ = std::vector<Face>(), model_.reset();
    return false;
}

void DrawWire(const std::vector<WirePiece>& pieces, const WireView& v, const WireStyle& s, std::vector<WireVtx>& out)
{
    const float size = Clamp((v.px - WireStyle::kSmall) / (WireStyle::kBig - WireStyle::kSmall), 0, 1);
    const float depthA = v.farZ / (v.farZ - v.nearZ), least = v.nearZ * 1.001f, nearer = s.nearer * v.radius;
    std::vector<size_t> inner; // the thinned lines kept: each one's first corner in `out`
    float kept = 0;            // ... how long all of them are, on the surface
    // the hull's far end and its near one as it is seen now: what a line's light by its depth is told by
    float farthest = 1e30f, nearest = -1e30f;
    for (const WirePiece& p : pieces)
        if (p.of && !p.tone.gone && p.mount == kLineOutline && p.part >= 0 && static_cast<size_t>(p.part) + 1 < p.of->from.size())
            for (uint32_t i = p.of->from[static_cast<size_t>(p.part)]; i < p.of->from[static_cast<size_t>(p.part) + 1]; ++i)
            {
                const float z = Dot(p.turn + 6, p.of->lines[i].a.v) + p.at[2];
                farthest = std::min(farthest, z), nearest = std::max(nearest, z);
            }
    if (nearest < farthest)
        farthest = -v.middle - v.radius, nearest = -v.middle + v.radius;
    const float perDepth = 1 / std::max(nearest - farthest, 0.2f * v.radius);
    // px of the surface a metre can be, at the body's near end (a line off the picture's middle a little more)
    const float longest = 1.1f * v.focal / std::max(least, v.middle - v.radius);
    auto whiter = [](uint32_t rgb, float white) {
        for (const int shift : {16, 8, 0})
            rgb += static_cast<uint32_t>(static_cast<float>(255 - (rgb >> shift & 0xFF)) * white) << shift;
        return rgb;
    };
    uint32_t rgbs[kLineKinds], hurts[2];
    float lights[kLineKinds];
    for (int i = 0; i < kLineKinds; ++i)
        rgbs[i] = whiter(s.kind[i].rgb == kSideRgb ? v.side : s.kind[i].rgb, s.kind[i].white), lights[i] = s.kind[i].light * (s.kind[i].dim + (1 - s.kind[i].dim) * size);
    for (int i = 0; i < 2; ++i)
        hurts[i] = whiter(s.hurt[i], s.kind[kLineHurt].white);
    auto line = [&](const ShipLine& l, const WirePiece& p, const LineStyle& k, uint32_t rgb, float light, float want) {
        float e[2][3];
        for (int end = 0; end < 2; ++end)
        {
            const float* q = end ? l.b.v : l.a.v;
            for (int i = 0; i < 3; ++i)
                e[end][i] = p.turn[i * 3] * q[0] + p.turn[i * 3 + 1] * q[1] + p.turn[i * 3 + 2] * q[2] + p.at[i];
        }
        // what stands before the camera's near plane cut off
        for (int end = 0; end < 2; ++end)
            if (-e[end][2] < least)
            {
                const float* o = e[1 - end];
                if (-o[2] <= least)
                    return;
                const float t = (least + e[end][2]) / (e[end][2] - o[2]);
                for (int i = 0; i < 3; ++i)
                    e[end][i] += (o[i] - e[end][i]) * t;
            }
        float x[2], y[2], z[2], lit[2];
        for (int end = 0; end < 2; ++end)
        {
            const float w = -e[end][2], near1 = Clamp((e[end][2] - farthest) * perDepth, 0, 1);
            x[end] = v.cx + v.focal * e[end][0] / w, y[end] = v.cy - v.focal * e[end][1] / w;
            z[end] = Clamp(depthA * (1 - v.nearZ / std::max(least, w - nearer)), 0, 1);
            lit[end] = light * (k.far1 + (1 - k.far1) * near1);
            if (v.drawn <= 1)
                lit[end] *= Clamp((v.drawn * 1.25f - near1) / 0.12f, 0, 1);
        }
        const float dx = x[1] - x[0], dy = y[1] - y[0], len = std::sqrt(dx * dx + dy * dy);
        if (want > 0)
        {
            const float there = Clamp((len - want) / std::max(0.01f, s.thin.fade * v.scale), 0, 1);
            lit[0] *= there, lit[1] *= there;
        }
        if (!(len > 0.01f) || !(std::max(lit[0], lit[1]) > 0.02f) || std::max(x[0], x[1]) < v.x0 || std::min(x[0], x[1]) > v.x1 || std::max(y[0], y[1]) < v.y0 || std::min(y[0], y[1]) > v.y1)
            return;
        const float half = (k.thin + (k.wide - k.thin) * size) * v.scale / 2, nx = -dy / len * half, ny = dx / len * half;
        const uint32_t col[2] = {Coloured(rgb, lit[0]), Coloured(rgb, lit[1])};
        const WireVtx c[4] = {{x[0] + nx, y[0] + ny, z[0], 1, col[0]}, {x[1] + nx, y[1] + ny, z[1], 1, col[1]}, {x[0] - nx, y[0] - ny, z[0], 1, col[0]}, {x[1] - nx, y[1] - ny, z[1], 1, col[1]}};
        for (const int i : {0, 1, 2, 2, 1, 3})
            out.push_back(c[i]);
        if (want > 0)
            inner.push_back(out.size() - 6), kept += len * std::min(1.0f, std::max(lit[0], lit[1]) / std::max(0.01f, light));
    };
    for (const WirePiece& p : pieces)
    {
        if (!p.of || p.tone.gone || p.part < 0 || static_cast<size_t>(p.part) + 1 >= p.of->from.size())
            continue;
        float eye[3]; // in the part's frame
        for (int i = 0; i < 3; ++i)
            eye[i] = -(p.turn[i] * p.at[0] + p.turn[3 + i] * p.at[1] + p.turn[6 + i] * p.at[2]);
        const bool hurt = p.tone.tone == kWireQuarter || p.tone.tone == kWireHalf;
        for (uint32_t i = p.of->from[static_cast<size_t>(p.part)]; i < p.of->from[static_cast<size_t>(p.part) + 1]; ++i)
        {
            const ShipLine& l = p.of->lines[i];
            float to[3], sees[2] = {};
            Less(eye, l.a.v, to);
            for (int f = 0; f < l.faces; ++f)
                sees[f] = Dot(to, l.face[f]);
            const bool edge = l.faces == 2 && (sees[0] > 0) != (sees[1] > 0);
            const float bend = l.bend < 0 ? s.thin.loose : l.bend;
            if (l.faces == 2 && !edge && !(sees[0] > 0))
            {
                // both its faces look away: the body is before it. Where others may stand round it too: only if these look away by 45 degrees and more
                const float least2 = std::max(sees[0], sees[1]);
                if (l.sure || least2 * least2 > 0.5f * Dot(to, to))
                    continue;
            }
            const int kind = hurt ? kLineHurt : p.mount != kLineOutline ? p.mount : edge ? kLineOutline : kLineInner;
            const LineStyle& k = s.kind[kind];
            float want = 0; // the thinning's length, px of the surface
            if (k.need > 0 && (hurt || !edge))
            {
                want = std::max(s.thin.least * 0.5f, k.need * Clamp(s.thin.flat - s.thin.slope * bend, s.thin.least, s.thin.flat)) * v.scale;
                float d[3];
                Less(l.b.v, l.a.v, d);
                if (Dot(d, d) * longest * longest < want * want) // (it cannot be longer than at the body's near end)
                    continue;
            }
            line(l, p, k, hurt ? hurts[p.tone.tone == kWireHalf] : rgbs[kind], lights[kind] * (k.flat + (1 - k.flat) * Clamp(bend / 45, 0, 1)) * (p.tone.beats ? v.beat : 1), want);
        }
    }
    const float room = s.thin.dense * v.px * v.scale;
    if (kept > room) // (too dense a wire for its picture, a battleship's: all of it quieter, none of it picked out)
    {
        const uint32_t k = static_cast<uint32_t>(std::max(s.thin.dimmest, room / kept) * 256);
        for (const size_t at : inner)
            for (size_t i = at; i < at + 6; ++i)
            {
                const uint32_t c = out[i].col;
                out[i].col = ((c >> 8 & 0xFF00FF) * k & 0xFF00FF00) | ((c & 0xFF00FF) * k >> 8 & 0xFF00FF);
            }
    }
}
} // namespace h2
