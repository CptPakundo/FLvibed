// The head of who speaks to the player: h2_comm.h.
#include "h2_comm.h"

#include "h2_kinds.h"
#include "h2_life.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace h2
{
namespace
{
constexpr float kCut = 10;         // the box's cut corners (u)
constexpr float kInset = 3;        // the picture from the outline's middle (u)
constexpr float kPictureCut = 8.2f; // ... and its own cut corners
constexpr float kEmitterY = 8, kEmitterRoom = 14; // the emitter's middle under the bust, the room it takes (u)

float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

// a convex outline's span at y (false: y outside it)
bool SpanAt(const std::vector<P>& q, float y, float& l, float& r)
{
    l = 1e30f, r = -1e30f;
    const size_t n = q.size();
    for (size_t i = 0; i < n; ++i)
    {
        const P a = q[i], b = q[(i + 1) % n];
        if ((y < a.y && y < b.y) || (y > a.y && y > b.y))
            continue;
        if (a.y == b.y)
            l = std::min(l, std::min(a.x, b.x)), r = std::max(r, std::max(a.x, b.x));
        else
        {
            const float x = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
            l = std::min(l, x), r = std::max(r, x);
        }
    }
    return r >= l;
}
} // namespace

void SoftOval(Painter& p, float cx, float cy, float rx, float ry, int fam, float a, float core, int n, std::vector<V>& into)
{
    if (!(a > 0) || !(rx > 0) || !(ry > 0) || n < 3)
        return;
    auto pt = [&](int i, float r) {
        const float t = 6.28318531f * static_cast<float>(i % n) / static_cast<float>(n);
        return P{cx + rx * r * cosf(t), cy + ry * r * sinf(t)};
    };
    const float rs[3] = {core, core + (1 - core) * 0.5f, 1}, as[3] = {a, 0.4f * a, 0};
    if (core > 0)
    {
        std::vector<P> in;
        for (int i = 0; i < n; ++i)
            in.push_back(pt(i, core));
        p.Fill(in, fam, 0, a, into);
    }
    for (int k = 0; k < 2; ++k)
        for (int i = 0; i < n; ++i)
            p.Fan(pt(i, rs[k]), pt(i + 1, rs[k]), pt(i, rs[k + 1]), pt(i + 1, rs[k + 1]), fam, as[k], as[k + 1], into);
}

namespace
{
// the emitter under the bust and the fan of light from it up to the bust's foot, all soft-edged
void Emitter(Ctx& c, Painter& p, const HeadLook& k, float x0, float y1, float side, float a)
{
    const float u = c.u, cx = x0 + side / 2, ey = y1 + kEmitterY * u, ex = 0.35f * side, s = a * std::min(1.0f, c.in.look->emitter * k.emitter);
    std::vector<V>& light = p.Out().v[kLLight];
    if (const float cone = k.cone * a; cone > 0)
    {
        const float ix0 = cx - 0.6f * ex, ix1 = cx + 0.6f * ex, tx0 = x0 + 0.25f * side, tx1 = x0 + 0.75f * side, x1 = x0 + side;
        p.Fan({ix0, ey}, {ix1, ey}, {tx0, y1}, {tx1, y1}, kFamFrame, cone, 0, light);
        p.Fan({ix0, ey}, {ix0, ey}, {cx - ex, ey}, {x0, y1}, kFamFrame, cone, 0, light); // (two corners the same: one triangle)
        p.Fan({ix0, ey}, {ix0, ey}, {x0, y1}, {tx0, y1}, kFamFrame, cone, 0, light);
        p.Fan({ix1, ey}, {ix1, ey}, {cx + ex, ey}, {x1, y1}, kFamFrame, cone, 0, light);
        p.Fan({ix1, ey}, {ix1, ey}, {x1, y1}, {tx1, y1}, kFamFrame, cone, 0, light);
    }
    SoftOval(p, cx, ey, 1.15f * ex, 7 * u, kFamFrame, std::min(1.0f, 0.30f * s * p.GlowK()), 0, 12, light);
    SoftOval(p, cx, ey, ex, 2 * u, kFamFrame, s, 0.5f, 12, light);
    SoftOval(p, cx, ey, 0.85f * ex, 0.9f * u, kColWhite, 0.7f * s, 0.5f, 12, light);
}
} // namespace

float HeadRoom(const HeadLook& k, float u) { return k.Light() && k.emitter > 0 ? kEmitterRoom * u : 0; }

float TalkOut(float since, const LifeNow& life) { return life.moves ? Clamp01(1 - since / kTalkOutS) : 0.0f; }
float TalkIn(float age, const LifeNow& life) { return life.moves ? Clamp01(age / kTalkInS) : 1.0f; }
float HeadLight(const Comm& c, const LifeNow& life) { return c.gone.Has() ? TalkOut(c.gone.v, life) : 1.0f; }

bool HeadOwner::Shows(bool stands, const ChatLine* line, uint32_t now)
{
    const bool said = line && line->who.Has() && line->text.Has() && line->age.Has() && line->live.Has() && line->age.v < line->live.v;
    if (said && (line->who.v != who || line->text.v != text))
        last = lined && line->who.v != who ? face : 0, face = 0, who = line->who.v, text = line->text.v;
    if (!stands)
        return lost = false;
    if (line && line->portrait.Has())
        lost = !line->portrait.v;
    if (lost)
        return false;
    if (said && face && now != face && !waits)
        return false;
    waits = said && now == last && (!face || waits), face = now, lined = said;
    return true;
}

int HeadRows(const HeadLook& k, const Comm& c, const LifeNow& life, float side, int period)
{
    if (!k.Light() || !(k.openS > 0) || !life.moves || !c.t.Has() || c.t.v >= k.openS)
        return -1;
    return static_cast<int>(std::max(0.0f, c.t.v) / k.openS * side / static_cast<float>(std::max(1, period)));
}

void OpenHead(Ctx& c, float y0, int rows)
{
    std::vector<V>& host = c.e.host;
    c.e.hostDrawn = host.size();
    if (rows < 0)
        return;
    const float end = y0 + static_cast<float>(rows * c.p.RowPeriod());
    for (size_t i = 0; i < host.size(); i += 6) // (a quad's six; they stand from the top down)
        if (host[i].y >= end)
            return void(c.e.hostDrawn = i);
}

void PaintHead(Ctx& c, const HeadLook& k, int picture, float x0, float y0, float side, float a)
{
    const bool light = k.Light();
    Look cool = c.p.LookOf(); // (the light form's hue: the base's calm blue, never the situation's or the house's)
    if (light)
        for (int i = 0; i < 2; ++i)
            cool.fam[kFamFrame][i] = BaseLook().fam[kFamCalm][i];
    Painter p = c.p.With(cool);
    if (light) // (its hue runs across the head itself, wherever in a line's box it stands)
        p.Into({x0, y0, x0 + side, y0 + side});
    const float u = c.u, in = light ? 0 : kInset * u, hw = roundf(side - 2 * in), hh = hw; // (whole pixels: a texel of the picture each)
    const float hx0 = roundf(x0 + in), hy0 = roundf(y0 + in), hx1 = hx0 + hw, hy1 = hy0 + hh;
    if (!picture || !(hw > 0) || !(a > 0))
        return;
    std::vector<P> poly = {{hx0, hy0}, {hx1, hy0}, {hx1, hy1}, {hx0, hy1}};
    if (!light)
    {
        const std::vector<P> outline = p.CutBox(x0, y0, x0 + side, y0 + side, kCut);
        p.LookOf().edge > 0 ? p.EdgeLine(outline, kFamFrame, a) : p.Ring(outline, 2, kFamFrame, a);
        ++c.p.outlines, ++c.p.boxes; // (a lit outline: h2_hudlook.h's count)
        poly = p.CutBox(hx0, hy0, hx1, hy1, kPictureCut);
    }
    // strips of its outline, cut where its light changes: the outline's corners; the scan rows (a row's last pixel at 1 - gap); its
    // kind's set's bands (h2_paint.h PicLook: a colour head plain, a light head the portrait's, medium). A strip's share in its
    // colour (over a bright scene a dark row), its foot's and sides' fade and its light in both, as the picture is premultiplied;
    // a light head's strip in three pieces, its sides' fades and the middle
    const int kind = light ? kPicPortrait : kPicOwn, pp = p.RowPeriod();
    Painter::HostRows set;
    if (!p.HostRowsOf(kind, hh, set))
        return c.Unknown("comm.head");
    std::vector<float> cut = {hy0, hy1};
    for (const P& v : poly)
        cut.push_back(v.y);
    if (light)
        for (int r = static_cast<int>(floorf(hy0 / pp)); static_cast<float>(r * pp) < hy1; ++r)
            cut.push_back(static_cast<float>(r * pp)), cut.push_back(static_cast<float>(r * pp + pp - 1));
    if (set.band > 0)
        for (float y = floorf(hy0 / set.band) * set.band; y < hy1; y += set.band)
            cut.push_back(y);
    std::sort(cut.begin(), cut.end());
    cut.erase(std::unique(cut.begin(), cut.end()), cut.end());
    const float soft = light ? std::min(0.5f, k.fade) * hw : 0;
    auto lit = [&](const P& q) {
        return soft > 0 ? a * Clamp01((hy1 - q.y) / soft) * Clamp01(std::min(q.x - hx0, hx1 - q.x) / soft) : a;
    };
    for (size_t i = 0; i + 1 < cut.size(); ++i)
    {
        const float ya = std::max(cut[i], hy0), yb = std::min(cut[i + 1], hy1), ym = (ya + yb) / 2;
        float la, ra, lb, rb;
        if (yb <= ya || !SpanAt(poly, ya, la, ra) || !SpanAt(poly, yb, lb, rb))
            continue;
        const bool dark = light && fmodf(ym, static_cast<float>(pp)) >= static_cast<float>(pp - 1);
        const float share = (dark ? 1 - k.gap : 1) * set.At(ym);
        auto piece = [&](const P(&q)[4]) {
            uint32_t col[4];
            float uv[8];
            for (int v = 0; v < 4; ++v)
            {
                const float l = lit(q[v]);
                col[v] = Argb(Mix(0, p.HostInk(kind, kFamFrame, q[v].x, !light), share * l), l);
                uv[2 * v] = (q[v].x - hx0) / hw, uv[2 * v + 1] = (q[v].y - hy0) / hh;
            }
            p.TexQuad(q, col, uv, c.e.host);
        };
        if (soft > 0)
            for (const auto& x : {std::pair{la, la + soft}, {la + soft, ra - soft}, {ra - soft, ra}})
                piece({{x.first, ya}, {x.second, ya}, {x.second, yb}, {x.first, yb}});
        else
            piece({{la, ya}, {ra, ya}, {rb, yb}, {lb, yb}});
    }
    c.e.hostTex = picture, c.e.hostLayer = kLInk;
    if (light && k.emitter > 0)
        Emitter(c, p, k, x0, y0 + side, side, a);
    if (!p.ok)
        c.p.ok = false, c.p.why = p.why;
}
} // namespace h2
