// HUD 2's warnings at each gauge (h2_gauge.h): the states as the look reads them, the one beat, the arch plate's halves,
// the warnings' marks, the answering arm's lasting form (a missile's side: h2_sphere.h). What beats is kept
// (BeatLine), so a warning costs a block made again when it arrives, turns from new to held, or clears - never per beat.
#include "h2_gauge.h"

#include "h2_kinds.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace h2
{
namespace
{
constexpr float kPi = 3.14159265f;
// a look whose frame family is one colour (the alarm red: h2_paint.h kAlarmRed; or the amber, h2_edges.h kAmberRgb)
Look Tinted(const Painter& p, uint32_t rgb)
{
    Look lk = p.LookOf();
    lk.fam[kFamFrame][0] = lk.fam[kFamFrame][1] = rgb;
    return lk;
}
// an arc of the plate's circle, radius r, from angle a to b (radians from the crown, clockwise)
std::vector<P> Arc(const GaugePlateAt& q, float r, float a, float b)
{
    std::vector<P> out;
    constexpr int kN = 12;
    for (int i = 0; i <= kN; ++i)
    {
        const float t = a + (b - a) * i / kN;
        out.push_back({q.cx + r * sinf(t), q.cy - r * cosf(t)});
    }
    return out;
}
// a half's angles: from the plate's end (in by the chamfer) to the hairline at the crown (out by a pixel)
void HalfAngles(const GaugePlateAt& q, int half, float r, float& a, float& b)
{
    const float cut = q.ch / r, mid = 1.5f / r;
    if (half == 0)
        a = q.ta + cut, b = -mid;
    else
        a = mid, b = q.tb - cut;
}
// the install's alert pictures' texels: the square the painter takes, its lit part's side (the rest the dark border)
constexpr int kAlertPicN = 124, kAlertPicIn = 92;
} // namespace

Look GaugeAlarm(const Painter& p) { return Tinted(p, kAlarmRed); }
Look GaugeAmber(const Painter& p) { return Tinted(p, kAmberRgb); }

GaugeNow GaugeNowOf(const Model& m, const EdgesLook* k)
{
    GaugeNow g;
    if (!k)
        return g;
    for (int i = 0; i < kGaugeKinds; ++i)
    {
        const Fact<float>& f = m.edges.gauge[i].since;
        if (f.Has() && std::isfinite(f.v))
            g.held[i] = true, g.fresh[i] = f.v < k->callS;
    }
    g.down = ShieldDown(m.own);
    return g;
}

void GaugeKeys(const GaugeNow& g, Hash& k)
{
    k.I(g.down);
    for (int i = 0; i < kGaugeKinds; ++i)
        k.I(g.held[i]).I(g.fresh[i]);
}

bool AlertPicture(const std::vector<uint32_t>& argb, int w, int h, Picture& out)
{
    out = Picture();
    if (w < 2 || h < 2 || argb.size() != static_cast<size_t>(w) * h)
        return false;
    auto light = [&](int x, int y) {
        const uint32_t p = argb[static_cast<size_t>(y) * w + x];
        return static_cast<float>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF))) * static_cast<float>(p >> 24) / (255.0f * 255.0f);
    };
    int x0 = w, y0 = h, x1 = -1, y1 = -1; // (its lit part's box)
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (light(x, y) > 0.25f)
                x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    if (x1 < x0 || y1 < y0)
        return false;
    const float side = static_cast<float>(std::max(x1 - x0, y1 - y0) + 1), k = side / kAlertPicIn;
    const float ox = (x0 + x1 + 1) / 2.0f - side / 2, oy = (y0 + y1 + 1) / 2.0f - side / 2;
    out.n = kAlertPicN, out.lit = static_cast<float>(kAlertPicIn) / kAlertPicN, out.argb.assign(static_cast<size_t>(kAlertPicN) * kAlertPicN, 0xFF000000u);
    const int in = (kAlertPicN - kAlertPicIn) / 2;
    auto at = [&](float fx, float fy) { // (between the texels: a 32-texel picture grows smooth)
        const int ix = static_cast<int>(floorf(fx)), iy = static_cast<int>(floorf(fy));
        const float tx = fx - ix, ty = fy - iy;
        auto l = [&](int x, int y) { return x < 0 || y < 0 || x >= w || y >= h ? 0.0f : light(x, y); };
        return (l(ix, iy) * (1 - tx) + l(ix + 1, iy) * tx) * (1 - ty) + (l(ix, iy + 1) * (1 - tx) + l(ix + 1, iy + 1) * tx) * ty;
    };
    // (its colour where it is lit: the nearest texel's channels, each texel's light as their weight)
    auto colour = [&](float fx, float fy, float rgb[3]) {
        const int ix = std::min(w - 1, std::max(0, static_cast<int>(lroundf(fx)))), iy = std::min(h - 1, std::max(0, static_cast<int>(lroundf(fy))));
        const uint32_t p = argb[static_cast<size_t>(iy) * w + ix];
        const float l = light(ix, iy);
        rgb[0] += l * static_cast<float>((p >> 16) & 0xFF), rgb[1] += l * static_cast<float>((p >> 8) & 0xFF), rgb[2] += l * static_cast<float>(p & 0xFF);
    };
    // THE ONE RULE OF A PICTURE'S COLOURS (OW 2421: "keep the unique colors of icons like radiation, that jammer alert"): its texels keep their
    // colour, scaled to full, and their light goes into the alpha - so the light every mark is made of (Atlas::PictureUv: the brightest channel
    // x alpha) is the one it was, and a sign drawn from it can keep its colours (AlertMark). Whether it has any: the lit texels' chroma, light
    // weighted, over kHuedShare of their light (grey and white: none - a mark of one colour is as it was)
    constexpr int kSub = 4;
    constexpr float kHuedShare = 0.18f;
    out.argb.assign(static_cast<size_t>(kAlertPicN) * kAlertPicN, 0u);
    double litSum = 0, chromaSum = 0;
    for (int y = 0; y < kAlertPicIn; ++y)
        for (int x = 0; x < kAlertPicIn; ++x)
        {
            float sum = 0, rgb[3] = {};
            for (int j = 0; j < kSub; ++j)
                for (int i = 0; i < kSub; ++i)
                {
                    const float fx = ox + (x + (i + 0.5f) / kSub) * k - 0.5f, fy = oy + (y + (j + 0.5f) / kSub) * k - 0.5f;
                    sum += at(fx, fy), colour(fx, fy, rgb);
                }
            const uint32_t v = static_cast<uint32_t>(std::min(1.0f, sum / (kSub * kSub)) * 255 + 0.5f);
            const float top = std::max(rgb[0], std::max(rgb[1], rgb[2])), low = std::min(rgb[0], std::min(rgb[1], rgb[2]));
            uint32_t c = 0xFFFFFF; // (no colour read: white)
            if (top > 0)
            {
                const auto ch = [&](float f) { return static_cast<uint32_t>(std::min(255.0f, f / top * 255 + 0.5f)); };
                c = ch(rgb[0]) << 16 | ch(rgb[1]) << 8 | ch(rgb[2]);
                litSum += v, chromaSum += v * static_cast<double>((top - low) / top);
            }
            out.argb[static_cast<size_t>(y + in) * kAlertPicN + x + in] = v << 24 | (v ? c : 0u);
        }
    out.hued = litSum > 0 && chromaSum / litSum > kHuedShare;
    return true;
}

void AlertMark(Painter& q, const FrameIn& in, int id, float x, float y, float s, int fam, const uint32_t* tint)
{
    const Picture* pic = PictureOf(in, id);
    // (a picture with colours of its own keeps them, our line round it - the items' rule, OW 1713 "Outline"; one of one colour is our mark)
    if (pic && pic->hued && pic->lit > 0 && q.Item(id, pic, x, y, s, fam))
        return;
    // (... and one of one colour that the game's draw colours (its texels white, the tint its material takes: the jammer's blue, OW 2421)
    // wears that colour in our mark: the same rule, the colour read where the game adds it)
    if (pic && !pic->hued && pic->tinted && tint && pic->lit > 0 && q.Pic(id, pic, x, y, s / pic->lit, fam, kPicAsset, tint))
        return;
    if (pic && pic->lit > 0 && q.Pic(id, pic, x, y, s / pic->lit, fam))
        return;
    const float r = s / 2;
    q.Ring({{x, y - r}, {x + r * 0.95f, y + r * 0.75f}, {x - r * 0.95f, y + r * 0.75f}}, 1.6f, fam, 1.0f);
    q.Line({{x, y - r * 0.35f}, {x, y + r * 0.25f}}, 1.8f, fam, 1.0f);
    q.Line({{x, y + r * 0.42f}, {x, y + r * 0.52f}}, 1.8f, fam, 1.0f);
}

float BeatLight(const Model& m, const LifeNow& life, const EdgesLook* k, double ago)
{
    // (the flashes' share, LifeNow::fx - the setting Hit effects: Off holds the beat steady as less motion does, Soft halves its dip)
    if (!k || !(k->beatHz > 0) || !life.moves || !(life.fx > 0))
        return 1;
    const float b = 0.5f + 0.5f * cosf(2 * kPi * static_cast<float>(fmod(std::max(0.0, m.given.t - ago) * k->beatHz, 1.0)));
    return FlashShare(1, b, life.fx);
}

void BeatLine(Ctx& c, const Look& lk, const std::vector<P>& pts, bool closed, float w, float a, bool beats, const EdgesLook& k, float held)
{
    const Element screen{0, 0, c.W, c.H};
    BeatPart(c, c.p.Out(), screen, lk, pts, closed, w, a, beats, false, k);
    if (beats)
        BeatPart(c, held < 0 ? c.e.beat : c.p.Out(), screen, lk, pts, closed, w, held < 0 ? a : a * held, beats, true, k);
}
void BeatPart(Ctx& c, Lists& into, const Element& box, const Look& lk, const std::vector<P>& pts, bool closed, float w, float a, bool beats, bool copy,
              const EdgesLook& k)
{
    const float low = std::max(0.0f, std::min(1.0f, k.beatLow));
    size_t was[kLayers];
    for (int L = 0; L < kLayers; ++L)
        was[L] = into.v[L].size();
    Painter q = c.p.With(into, lk);
    q.Into(box);
    // (the copy: together with the steady line at the peak a little over the full light, the added width the copy's)
    const float ww = copy ? w + k.beatW : w, v = copy ? a * (1 - 0.4f * low) : beats ? a * low : a;
    if (closed)
        q.Ring(pts, ww, kFamFrame, v);
    else
        q.Line(pts, ww, kFamFrame, v);
    if (!q.ok)
        c.p.ok = false, c.p.why = q.why;
    for (int L = 0; L < kLayers && copy; ++L) // (its light alone: a second dark under it would darken with the beat)
        if (L != kLLight)
            into.v[L].resize(was[L]);
}

void GaugePlateOutline(Ctx& c, const GaugeNow& g, const GaugePlateAt& q)
{
    const float rO = q.rM + q.hh, rI = q.rM - q.hh, ch = q.ch;
    auto pt = [&](float r, float t) { return P{q.cx + r * sinf(t), q.cy - r * cosf(t)}; };
    for (int half = 0; half < 2; ++half)
    {
        if (GaugeHalfLit(g, half))
            continue;
        float a0, b0, a1, b1;
        HalfAngles(q, half, rO, a0, b0);
        HalfAngles(q, half, rI, a1, b1);
        // (its outline closed: the outer arc, the cut end, the inner arc back, the hairline at the crown)
        std::vector<P> ol = Arc(q, rO, a0, b0);
        const std::vector<P> in = Arc(q, rI, a1, b1);
        if (half == 0)
        {
            ol.push_back(pt(rI, b1));
            ol.insert(ol.end(), in.rbegin(), in.rend());
            ol.push_back(pt(rI + ch, q.ta)), ol.push_back(pt(rO - ch, q.ta)), ol.push_back(ol.front());
        }
        else
        {
            ol.push_back(pt(rO - ch, q.tb)), ol.push_back(pt(rI + ch, q.tb));
            ol.insert(ol.end(), in.rbegin(), in.rend());
            ol.push_back(ol.front());
        }
        c.p.Line(ol, 1.0f, kFamFrame, c.p.Quiet(0.55f), c.p.QuietGlow(1), c.p.QuietGlow(0.5f));
    }
    c.p.Line({pt(rO - 0.0048f * c.H, 0), pt(rI + 0.0048f * c.H, 0)}, 0.8f, kFamIce, c.p.Quiet(0.45f), c.p.QuietGlow(1), c.p.QuietGlow(0.5f));
}

void GaugePaintArch(Ctx& c, const GaugeNow& g, const EdgesLook& k, const GaugePlateAt& q)
{
    const Own& o = c.m.own;
    const Look al = GaugeAlarm(c.p); // (alive while the painters draw: Painter::With)
    const ArcAs arc(c.p, q.cx, q.cy); // (its painters' words too)
    auto failed = [&](const Painter& p) {
        if (!p.ok)
            c.p.ok = false, c.p.why = p.why;
    };
    for (int half = 0; half < 2; ++half)
    {
        const int kind = half ? kGaugeHull : kGaugeShield;
        const bool lit = q.shown && GaugeHalfLit(g, half);
        const Fact<float>& v = half ? o.hull : o.shield;
        const bool words = lit && !(half == 0 && g.down) && v.Has(); // (the shield down: SHIELDS DOWN, the arch's own word)
        const float side = half ? 1.0f : -1.0f;
        const P nameAt = q.At(side * (q.mid + q.wv + q.gapw)), valueAt = q.At(side * q.mid);
        if (c.chrome && lit)
        {
            for (float r : {q.rM + q.hh, q.rM - q.hh})
            {
                float t0, t1;
                HalfAngles(q, half, r, t0, t1);
                BeatLine(c, al, Arc(q, r, t0, t1), false, 1.6f, 1.0f, g.fresh[kind], k);
            }
            if (words)
            {
                Painter p = c.p.With(c.p.Out(), al);
                p.Into({0, 0, c.W, c.H});
                p.Word(nameAt.x, nameAt.y, half ? L"HULL" : L"SHIELD", q.nsz, half ? "lm" : "rm", 1.0f, 10 + kFamFrame);
                failed(p);
            }
        }
        const std::wstring val = words ? Pct(v.v) : std::wstring();
        Hash h;
        h.I(0x4757).I(half).I(words);
        if (words)
            h.S(val).F(valueAt.x).F(q.cy).F(q.rM).F(q.nsz).I(static_cast<int64_t>(c.lookKey));
        Lists* out = c.Own(h.h);
        if (out && words)
        {
            Painter p = c.p.With(*out, al);
            p.Into({0, 0, c.W, c.H});
            VoiceAs vo(p, kWide); // (the plate's figure, as PlateWords)
            p.Word(valueAt.x, valueAt.y, val, q.nsz, half ? "lm" : "rm", 1.0f, 10 + kFamFrame);
            failed(p);
        }
    }
}

int GaugeArm(const Model& m, const EdgesLook* k, int supply, bool& out)
{
    out = false;
    if (!k || supply < 0 || supply > 2)
        return 0;
    const GaugeNow g = GaugeNowOf(m, k);
    int state = 0;
    for (int kd : {kGaugeMissile, kGaugeHull, kGaugeShield})
        if (g.held[kd] && GaugeSupplyOf(kd) == supply)
            state = std::max(state, g.fresh[kd] ? 2 : 1);
    if (!state)
        return 0;
    const Fact<int>& n = supply == 0 ? m.supplies.nano : supply == 1 ? m.supplies.batt : m.supplies.cm;
    out = !n.Has() || n.v <= 0;
    return state;
}

void PaintGaugeArm(Ctx& c, float x0, float y0, float x1, float y1, int state, bool out)
{
    if (!c.chrome || !state || !c.in.edges)
        return;
    const Look lk = out ? GaugeAmber(c.p) : GaugeAlarm(c.p);
    for (float y : {y0, y1})
        BeatLine(c, lk, {{x0, y}, {x1, y}}, false, 1.6f, 1.0f, state == 2, *c.in.edges);
}

void GaugePadKeys(const Model& m, const EdgesLook* look, Hash& k)
{
    for (int s = 0; s < 3; ++s)
    {
        bool out = false;
        const int st = GaugeArm(m, look, s, out);
        k.I(st).I(st && out);
    }
}
} // namespace h2
