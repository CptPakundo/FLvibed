// HUD 2's subtitles (h2_subs.h): the drawer of a line and the element `subs` (kElSubs).
#include "h2_subs.h"

#include "h2_comm.h"
#include "h2_edges_kit.h" // (edgekit::Quant: the talk's light in sixteenths)
#include "h2_kinds.h"

#include <algorithm>
#include <cmath>

namespace h2
{
float SubLight(const SubLine& l, const LifeNow& life)
{
    if (l.gone.Has())
        return TalkOut(l.gone.v, life);
    return l.age.Has() ? TalkIn(l.age.v, life) : 0.0f;
}

float SubWordLight(const SubLit& w, const LifeNow& life)
{
    if (!w.k.Has() || !(w.k.v > 0))
        return 0;
    const float k = life.still ? (w.k.v >= kSubLitPlain ? 1.0f : 0.0f) : w.k.v;
    return edgekit::Quant(k * life.fx);
}

namespace
{
// a row's two parts: its first `name` letters in the speaker's colour, the rest in the look's white
std::wstring Head(const SubRow& r)
{
    if (!r.text.Has() || !r.name.Has() || r.name.v <= 0)
        return std::wstring();
    return r.text.v.substr(0, std::min(r.text.v.size(), static_cast<size_t>(r.name.v)));
}
std::wstring Tail(const SubRow& r)
{
    if (!r.text.Has())
        return std::wstring();
    const size_t n = r.name.Has() && r.name.v > 0 ? std::min(r.text.v.size(), static_cast<size_t>(r.name.v)) : 0;
    return r.text.v.substr(n);
}
bool Drawable(const SubLine& l)
{
    return l.x.Has() && l.top.Has() && l.bottom.Has() && l.px.Has() && l.px.v > 0 && !l.rows.empty();
}
} // namespace

void PaintSubLine(Painter& p, const SubLine& l, float a, float u, bool box, const LifeNow& life)
{
    if (!(a > 0) || !Drawable(l))
        return;
    const float px = l.px.v, cx = l.x.v, top = l.top.v, bottom = l.bottom.v;
    const uint32_t rgb = l.rgb.Has() ? l.rgb.v & 0xFFFFFFu : 0xFFFFFFu;
    RoleAs vo(p, kRoleListRow);
    float wMax = 0;
    std::vector<float> rowW;
    for (const SubRow& r : l.rows)
    {
        const std::wstring head = Head(r);
        rowW.push_back(p.Width(Tail(r), px) + (head.empty() ? 0 : p.Width(head, px))), wMax = std::max(wMax, rowW.back());
    }
    // a hostile speaker's line: HUD 2's hostile mark (Painter::Mark, the contact list's) before its first row, a third of the
    // text's size over and under its middle, a quarter of it from the row; the rows stay centred where the module placed them
    const bool hostile = l.hostile.Has() && l.hostile.v && l.rows.front().y.Has();
    const float ms = 0.32f * px, markW = hostile ? 1.1f * ms + 0.25f * px : 0, row0 = cx - (rowW.empty() ? 0 : rowW.front()) / 2;
    const float x0 = std::min(cx - wMax / 2, row0 - markW), x1 = cx + wMax / 2;
    // what `draw` adds, in the line's light: each of its vertices' alpha
    auto lit = [&](auto draw) {
        Lists& ls = p.Out();
        size_t from[kLayers];
        for (int L = 0; L < kLayers; ++L)
            from[L] = ls.v[L].size();
        draw();
        ScaleAlpha(ls, a, from);
    };
    if (box) // (the house's panel round the block: the spoken line's D2 inset over and under; at the sides 0.6 of the text's
    {        // size - the subtitles' type is larger than the spoken line's)
        const float inset = 12 * u, side = std::max(inset, 0.6f * px);
        p.Into({x0 - side, top - inset, x1 + side, bottom + inset});
        lit([&] { p.HousePanel(x0 - side, top - inset, x1 + side, bottom + inset); });
    }
    p.Into({x0, top, x1, bottom});
    if (hostile)
        lit([&] { p.Mark(row0 - markW, l.rows.front().y.v, ms); });
    for (size_t i = 0; i < l.rows.size(); ++i)
    {
        const SubRow& r = l.rows[i];
        if (!r.y.Has())
            continue;
        float rx = cx - rowW[i] / 2;
        const float my = r.y.v;
        if (const std::wstring head = Head(r); !head.empty()) // (the name in the speaker's colour: SayIn's, as the look's white)
        {
            Look nl = p.LookOf();
            nl.white = rgb, nl.stroke *= a;
            Painter q = p.With(nl);
            RoleAs vq(q, kRoleListRow);
            rx += q.Word(rx, my, head, px, "lm", a, 0);
        }
        const std::wstring tail = Tail(r);
        if (tail.empty())
            continue;
        Look wl = p.LookOf(); // (the player's text colour, when not white, as the look's white: the name's way)
        wl.stroke *= a;
        if (l.text.Has())
            wl.white = l.text.v & 0xFFFFFFu;
        Painter q = p.With(wl);
        RoleAs vq(q, kRoleListRow);
        std::vector<V>& ink = q.Out().v[kLWords];
        const size_t from = ink.size();
        q.Word(rx, my, tail, px, "lm", a, 0);
        // the words being spoken, brightened (OW 13 Dec 00:29 "Brighten only": no size change, no letter made at another size),
        // at the word's light (SubWordLight) times the line's: their letters whiter (the look's white cannot get brighter, only
        // whiter: h2_life.h LifeForce) and a soft light behind them in the words' glow colour (SoftOval, the comm head's
        // emitter's light: no edge, no box). Its letters are found by their quads' middles between the word's ends (Word sets a
        // letter's quad, 6 vertices, from its pen - the row's pen rounded as here; spaces ink none)
        const float pen = roundf(rx);
        const size_t n = r.text.Has() ? r.text.v.size() - tail.size() : 0;
        const int glowFam = q.GlowFam(); // (Painter::WordGlow's)
        for (const SubLit& w : r.lit)
        {
            const float k = SubWordLight(w, life) * a;
            if (!(k > 0) || !w.from.Has() || !w.to.Has() || w.from.v < static_cast<int>(n) || w.to.v <= w.from.v ||
                static_cast<size_t>(w.to.v) > n + tail.size())
                continue;
            const float xs = pen + q.Width(tail.substr(0, static_cast<size_t>(w.from.v) - n), px);
            const float xe = pen + q.Width(tail.substr(0, static_cast<size_t>(w.to.v) - n), px);
            for (size_t i = from; i + 6 <= ink.size(); i += 6)
            {
                const float mx = (ink[i].x + ink[i + 2].x) / 2;
                if (mx < xs || mx > xe)
                    continue;
                for (size_t j = i; j < i + 6; ++j)
                {
                    uint32_t& c = ink[j].col;
                    c = (c & 0xFF000000u) | (Mix(c & 0xFFFFFFu, 0xFFFFFFu, kSubLitWhite * k) & 0xFFFFFFu);
                }
            }
            SoftOval(q, (xs + xe) / 2, my, (xe - xs) / 2 + kSubLitReach * px, kSubLitReach * 2 * px, glowFam, std::min(1.0f, kSubLitGlow * k * q.GlowK()), kSubLitCore, kSubLitSides,
                     q.Out().v[kLGlow]);
        }
    }
}

// ---- the element: the whole screen its box (its lines stand where the module placed them), shown while a line has light
// (none with light: the game's adapter still tells the module its board was HUD 2's, hud2.cpp SubsDrawn)
Size MeasureSubs(const Model& m, const Row&, ElementOut& e, const FrameIn&, Painter&, float, float, float W, float H, int)
{
    Size s;
    const LifeNow still;
    const LifeNow& life = e.life ? *e.life : still;
    bool any = false;
    for (const SubLine& l : m.subs.lines)
        any = any || (Drawable(l) && SubLight(l, life) > 0);
    if (!any)
    {
        s.none = m.subs.lines.empty() ? "no subtitles" : "no subtitle with light";
        return s;
    }
    s.w = W, s.h = H;
    return s;
}

void KeysSubs(const Model& m, const ElementOut& e, Hash& kept, Hash&, Hash&)
{
    const LifeNow still;
    const LifeNow& life = e.life ? *e.life : still;
    kept.Fact(m.subs.box);
    for (const SubLine& l : m.subs.lines)
    {
        // (every fact PaintSubLine draws by: the text colour and the hostile mark too - a player's change of either while a line
        // stands paints it anew)
        kept.F(SubLight(l, life)).Fact(l.rgb).Fact(l.text).Fact(l.hostile).Fact(l.x).Fact(l.top).Fact(l.bottom).Fact(l.px);
        for (const SubRow& r : l.rows)
        {
            kept.Fact(r.text).Fact(r.name).Fact(r.y);
            for (const SubLit& w : r.lit) // (the light as drawn, in sixteenths)
                kept.Fact(w.from).Fact(w.to).F(SubWordLight(w, life));
        }
    }
}

void PaintSubs(Ctx& c)
{
    if (!c.chrome)
        return;
    const LifeNow still;
    const LifeNow& life = c.e.life ? *c.e.life : still;
    const bool box = c.m.subs.box.Has() && c.m.subs.box.v;
    for (const SubLine& l : c.m.subs.lines)
        if (const float a = SubLight(l, life); a > 0) // (a line gone dark: nothing sent)
            PaintSubLine(c.p, l, a, c.u, box, life);
    for (Framed& f : c.e.kept.frames) // (its rows are centred in it: a page of another width stays on the middle, h2_grow.h)
        f.whole = f.middle = true;
}
} // namespace h2
