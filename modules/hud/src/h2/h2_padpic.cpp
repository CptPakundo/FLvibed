// The pane of a pad (h2_window.h kPanePad, PadPic; docs\design\controller.md U33, the bindings screen; "Names below", OW 2347): what is in
// hand and what it does, the pad drawn with that thing's buttons lit, under it its eighteen names in two columns, a face and a name each.
// The pad is drawn as the one in use is (h2_padshapes.h: outline, buttons, their sizes and places), its shapes filled in upright strips
// (Painter::Fill takes convex shapes only) and outlined in the frame's light; its buttons' faces are the key chips' own (h2_buttons.h). Kept in
// pieces, so a hand that walks makes the head, the lit buttons and two names again.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#include "h2_buttons.h"
#include "h2_padshapes.h"
#include "h2_winkit.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
// ---- the measures (u)
constexpr float kPicHigh = 330, kPicLeast = 120; // the drawing at its highest; its least width, under which it is not drawn
constexpr float kPitch = 44, kColGap = 14, kKeyGap = 10, kMarkRoom = 22, kMarkR = 6, kRuleAir = 9, kBarHigh = 5;
// the room kept for what is said, two lines or one and the time left, so that nothing under it moves as the hand walks
constexpr int kHeadLines = 2;
float HeadHigh(const WinSizes& z) { return roundf(z.nameLine) + std::max(roundf(z.nameLine), roundf(z.labelLine) + kBarHigh * z.u); }

// ---- the shapes: the pad in use as it is (h2_padshapes.h), an unknown family's the Xbox one
const PadForm& FormOf(int family)
{
    constexpr int kForms = static_cast<int>(sizeof(kPadForms) / sizeof(kPadForms[0]));
    return kPadForms[family >= 0 && family < kForms ? family : 0];
}
P SpotOf(const PadForm& f, glyphs::Id b)
{
    switch (b)
    {
    case glyphs::LS:
    case glyphs::L3: return f.stick[0];
    case glyphs::RS:
    case glyphs::R3: return f.stick[1];
    case glyphs::VIEW: return f.mid[0];
    case glyphs::MENU: return f.mid[1];
    case glyphs::A:
    case glyphs::B:
    case glyphs::X:
    case glyphs::Y: return f.face[b - glyphs::A];
    default: return f.cross;
    }
}

// the y of an edge (its points rising or falling in x) at x
float EdgeAt(const PadEdge& e, float x)
{
    const bool up = e.p[e.n - 1].x > e.p[0].x;
    for (int i = 0; i + 1 < e.n; ++i)
    {
        const P &a = up ? e.p[i] : e.p[i + 1], &b = up ? e.p[i + 1] : e.p[i];
        if (x >= a.x && x <= b.x)
            return b.x > a.x ? a.y + (b.y - a.y) * (x - a.x) / (b.x - a.x) : a.y;
    }
    return (x < std::min(e.p[0].x, e.p[e.n - 1].x)) == up ? e.p[0].y : e.p[e.n - 1].y;
}
struct Pen // the drawing's box on the screen; `right`: the mirrored half
{
    float x, y, w;
    P At(float px, float py, bool right = false) const { return {x + (right ? 1 - px : px) * w, y + py * w}; } // (y in widths: round stays round)
};
// a shape between two edges, in strips from point to point of either (so its fill ends on its outline), and its outline
void Shape(Painter& q, const Pen& o, const PadEdge& top, const PadEdge& foot, bool right, int fam, float fill, float line, bool closed)
{
    std::vector<float> xs;
    for (const PadEdge* e : {&top, &foot})
        for (int i = 0; i < e->n; ++i)
            xs.push_back(e->p[i].x);
    std::sort(xs.begin(), xs.end());
    for (size_t i = 0; i + 1 < xs.size(); ++i)
    {
        const float l = xs[i], r = xs[i + 1];
        if (r - l < 0.0005f)
            continue;
        std::vector<P> s = {o.At(l, EdgeAt(top, l), right), o.At(r, EdgeAt(top, r), right), o.At(r, EdgeAt(foot, r), right), o.At(l, EdgeAt(foot, l), right)};
        if (right)
            std::reverse(s.begin(), s.end());
        q.Fill(s, fam, 0, fill, q.Out().v[kLBed]);
    }
    std::vector<P> ring;
    const auto add = [&](P t) {
        const P at = o.At(t.x, t.y, right);
        if (ring.empty() || fabsf(ring.back().x - at.x) + fabsf(ring.back().y - at.y) > 0.5f) // (an edge's end is the other's start)
            ring.push_back(at);
    };
    for (int i = 0; i < top.n; ++i)
        add(top.p[i]);
    if (closed) // (its lower edge runs the same way: back along it)
    {
        for (int i = foot.n; i-- > 0;)
            add(foot.p[i]);
        ring.push_back(ring[0]);
    }
    else
        for (int i = 0; i < foot.n; ++i)
            add(foot.p[i]);
    q.Line(ring, 2, fam, line);
}
std::vector<P> Circle(P at, float r, int n = 28)
{
    std::vector<P> o;
    for (int i = 0; i < n; ++i)
    {
        const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(n);
        o.push_back({at.x + r * cosf(a), at.y + r * sinf(a)});
    }
    return o;
}
// a box with round corners (round as half its side: a pill, a circle), turned by `deg`
std::vector<P> RoundBox(P at, P half, float r, float deg)
{
    std::vector<P> o;
    const float t = deg * 0.0174533f, c = cosf(t), s = sinf(t);
    const int n = r > 0.5f ? 7 : 1;
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < n; ++i)
        {
            const float a = 1.5707963f * (static_cast<float>(k) + static_cast<float>(i) / 6);
            const float sx = k == 0 || k == 3 ? 1.0f : -1.0f, sy = k < 2 ? 1.0f : -1.0f;
            const float x = sx * (half.x - r) + (n > 1 ? r * cosf(a) : sx * r), y = sy * (half.y - r) + (n > 1 ? r * sinf(a) : sy * r);
            const P p{at.x + x * c - y * s, at.y + x * s + y * c};
            if (o.empty() || fabsf(o.back().x - p.x) + fabsf(o.back().y - p.y) > 0.05f)
                o.push_back(p);
        }
    if (o.size() > 3 && fabsf(o.back().x - o[0].x) + fabsf(o.back().y - o[0].y) <= 0.05f)
        o.pop_back();
    return o;
}
// an arm of the D-pad round its middle: 0 up, 1 down, 2 left, 3 right (glyphs.h's order from DU); one cross, or a DualSense's four keys
std::vector<P> Arm(const PadForm& f, P c, float r, int arm)
{
    static constexpr P kKey[] = {{-0.30f, -1},     {0.30f, -1},      {0.37f, -0.92f},   {0.365f, -0.70f},  {0.31f, -0.36f},
                                 {0.06f, -0.12f}, {-0.06f, -0.12f}, {-0.31f, -0.36f}, {-0.365f, -0.70f}, {-0.37f, -0.92f}};
    const P bar[] = {{-f.arm, -1}, {f.arm, -1}, {f.arm, -f.arm}, {-f.arm, -f.arm}};
    std::vector<P> o;
    const P* p = f.keys ? kKey : bar;
    for (int i = 0; i < (f.keys ? static_cast<int>(sizeof(kKey) / sizeof(kKey[0])) : 4); ++i)
    {
        const P t = arm == 0 ? p[i] : arm == 1 ? P{-p[i].x, -p[i].y} : arm == 2 ? P{p[i].y, -p[i].x} : P{-p[i].y, p[i].x}; // (turned: every arm runs one way round)
        o.push_back({c.x + t.x * r, c.y + t.y * r});
    }
    return o;
}
// one part of the drawing in an ink: at rest the frame's, in hand the hand's yellow, pressed on the real pad white
void Part(Painter& q, const Pen& o, const PadForm& f, glyphs::Id b, int fam, float fill, float line)
{
    const P s = SpotOf(f, b), at = o.At(s.x, s.y);
    const auto solid = [&](const std::vector<P>& c, float thick) {
        q.Fill(c, fam, 0, fill, q.Out().v[kLBed]);
        q.Ring(c, thick, fam, line);
    };
    switch (b)
    {
    case glyphs::LT:
    case glyphs::RT: return Shape(q, o, f.trigTop, f.trigFoot, b == glyphs::RT, fam, fill, line, true);
    case glyphs::LB:
    case glyphs::RB: return Shape(q, o, f.bumpTop, f.bumpFoot, b == glyphs::RB, fam, fill, line, true);
    case glyphs::LS:
    case glyphs::RS: return q.Ring(Circle(at, f.stickR * o.w), 2.6f, fam, line); // (the stick moved; its click: the cap)
    case glyphs::L3:
    case glyphs::R3: return solid(Circle(at, f.capR * o.w), 1.8f);
    case glyphs::DU:
    case glyphs::DD:
    case glyphs::DL:
    case glyphs::DR: return solid(Arm(f, at, f.crossR * o.w, b - glyphs::DU), 1.6f);
    case glyphs::VIEW:
        if (f.touchTop.n) // (a DualSense's touch pad, both halves)
        {
            Shape(q, o, f.touchTop, f.touchFoot, false, fam, fill, line, false);
            return Shape(q, o, f.touchTop, f.touchFoot, true, fam, fill, line, false);
        }
        [[fallthrough]];
    case glyphs::MENU: return solid(RoundBox(at, {f.midHalf.x * o.w, f.midHalf.y * o.w}, std::min(f.midHalf.x, f.midHalf.y) * o.w, f.tilt), 1.6f);
    default: return solid(Circle(at, f.faceR * o.w), 1.8f);
    }
}
// a button with its maker's mark on it, at its own size; bare where the mark at its least size would be larger than the button: the names say the rest
void Marked(Painter& q, const Pen& o, const PadForm& f, glyphs::Id b, const Input& input, bool faces)
{
    const bool mid = b == glyphs::VIEW || b == glyphs::MENU;
    const float high = 2 * (mid ? f.midHalf.y : f.faceR) * o.w, px = high / Painter::kChipOverLetters;
    ButtonFace face;
    Binding key;
    key.glyph.Set(b), key.key.SetNone();
    if (!faces || (mid && f.tilt != 0) || q.OwnChipH(px) > high * 1.12f || !FaceOf(key, input.family, face))
        return Part(q, o, f, b, kFamFrame, 0.2f, 0.7f);
    const P at = o.At(SpotOf(f, b).x, SpotOf(f, b).y);
    q.OwnFace(at.x - q.OwnFace(0, 0, face, px, false) / 2, at.y - q.OwnChipH(px) / 2, face, px, true); // (a part of the drawing, no sign)
}

glyphs::Id IdOf(const PadName& n) { return n.key.glyph.Has() ? static_cast<glyphs::Id>(n.key.glyph.v) : glyphs::COUNT; }
// the names' faces' column: a bumper's width, or a wider one's (a DualSense's touch pad, a Deck's View)
float KeysWide(Painter& p, const WinSizes& z, const PadPic& k)
{
    float most = ceilf(p.SignH() * 1.6f);
    Fact<int> family;
    family.Set(k.family);
    ButtonFace f;
    for (const auto& side : k.side)
        for (const PadName& n : side)
            if (FaceOf(n.key, family, f))
                most = std::max(most, ceilf(p.Face(0, 0, f, false)));
    return most;
}
float LeastPitch(Painter& p, const WinSizes& z) { return std::max(roundf(z.nameLine), ceilf(p.SignH()) + roundf(2 * z.u)); }
size_t RowsOf(const PadPic& k) { return std::max<size_t>(1, std::max(k.side[0].size(), k.side[1].size())); }

struct PadLay
{
    float titleMid = 0, line = 0, textPx = 0, textY = 0, timeMid = 0, barY = 0, ruleY = 0;
    std::vector<WinText> said;
    float x = 0, y = 0, w = 0; // the drawing (w 0: no room for it)
    float namesY = 0, pitch = 0, keys = 0, col[2] = {}, wide = 0;
};
PadLay LayPad(Ctx& c, const WinSizes& z, const PadPic& k, const Box4& in)
{
    PadLay a;
    Painter& p = c.p;
    const float u = z.u, wide = in.x1 - in.x0, tl = WinLine(p, z.k, z.cardName), tall = FormOf(k.family).tall;
    a.titleMid = in.y0 + tl / 2;
    // what is said: at the names' size while it stands in its lines, else in the small words' size, and then as many as it needs: none is cut
    for (const float px : {z.name, z.label})
    {
        a.said.clear(), a.textPx = px;
        for (const WinText& t : k.said)
            for (const std::wstring& s : WinWrap(p, kRoleListRow, t.s, px, wide))
                a.said.push_back({s, t.tone});
        if (static_cast<int>(a.said.size()) <= kHeadLines - (k.left >= 0 ? 1 : 0))
            break;
    }
    a.line = roundf(WinLine(p, z.k, a.textPx)), a.textY = in.y0 + tl + 2 * u;
    const float kept = HeadHigh(z), used = static_cast<float>(a.said.size()) * a.line + (k.left >= 0 ? roundf(z.labelLine) + kBarHigh * u : 0);
    if (k.left >= 0) // (the time under the words, its line the last thing over the rule)
        a.timeMid = a.textY + static_cast<float>(a.said.size()) * a.line + roundf(z.labelLine) / 2, a.barY = roundf(a.timeMid + roundf(z.labelLine) / 2);
    a.ruleY = roundf(a.textY + std::max(kept, used) + kRuleAir * u);
    // the names keep their size, the drawing takes what is left
    const float room = in.y1 - a.ruleY - kRuleAir * u, n = static_cast<float>(RowsOf(k));
    a.pitch = floorf(std::min({kPitch * u, room / n, std::max(LeastPitch(p, z), (room - (kPicLeast * tall + 2 * kRuleAir) * u) / n)}));
    a.namesY = roundf(in.y1 - n * a.pitch);
    const float over = a.namesY - a.ruleY - 2 * kRuleAir * u;
    a.w = floorf(std::min({kPicHigh * u / tall, wide, over / tall}));
    if (a.w < kPicLeast * u)
        a.w = 0;
    a.x = roundf(in.x0 + (wide - a.w) / 2), a.y = roundf(a.ruleY + kRuleAir * u + (over - a.w * tall) / 2);
    a.keys = KeysWide(p, z, k);
    a.wide = floorf((wide - kColGap * u) / 2), a.col[0] = in.x0, a.col[1] = roundf(in.x1 - a.wide);
    return a;
}
constexpr int kPadHead = 60, kPadBody = 61, kPadLit = 62, kPadName = 63, kPadTime = 64; // (kept pieces' numbers, beside the window files' own)
} // namespace

// as wide as its two columns with the widest name any layout can show, or with the widest it has
float PadNeed(Painter& p, const WinSizes& z, const PadPic& k)
{
    float name = WinWidth(p, kRoleListRow, k.widest, z.name);
    for (const auto& side : k.side)
        for (const PadName& n : side)
            name = std::max(name, WinWidth(p, kRoleListRow, n.word, z.name));
    return ceilf(2 * (KeysWide(p, z, k) +(kKeyGap + kMarkRoom) * z.u + name) + kColGap * z.u) + 2;
}
// as high as its head and its names at their closest: the drawing stands in what the page gives it over that
float PadHigh(Painter& p, const WinSizes& z, const PadPic& k)
{
    return ceilf(WinLine(p, z.k, z.cardName) + (2 + 2 * kRuleAir) * z.u + HeadHigh(z) + static_cast<float>(RowsOf(k)) * LeastPitch(p, z)) + 1;
}

void PaintPadPane(Ctx& c, const WinSizes& z, const PadPic& k, const WinSpot& s, std::vector<std::pair<int, Box4>>& hits)
{
    const PadLay a = LayPad(c, z, k, s.in);
    const float u = z.u, wide = s.in.x1 - s.in.x0, x0 = s.in.x0, y0 = s.in.y0;
    const int family = k.family;
    const PadForm& f = FormOf(family);
    const int64_t look = static_cast<int64_t>(LookKey(z.k));
    const float tier = k.rests ? z.k.restDim : 1;

    Hash head;
    head.I(kPadHead).I(look).F(u).F(wide).F(a.ruleY - y0).F(a.textPx).S(k.title.s).I(k.title.tone).S(k.note.s);
    for (const WinText& t : a.said)
        head.S(t.s).I(t.tone);
    Kept(c, head.h, wide, a.ruleY - y0 + 2 * u, x0, y0, s.box, [&](Painter& q) {
        const float note = WinWidth(q, kRoleListRow, k.note.s, z.label);
        float px = z.cardName; // (a name longer than its line: at the next size down, whole)
        if (WinWidth(q, kRoleCardName, k.title.s, px) + (note > 0 ? note + 12 * u : 0) > wide)
            px = z.name;
        WinSay(q, z, kRoleCardName, 0, a.titleMid - y0, k.title, px, -1);
        WinSay(q, z, kRoleListRow, wide, a.titleMid - y0, WinText{k.note.s, kToneQuiet}, z.label, 1);
        float y = a.textY - y0 + a.line / 2;
        for (const WinText& t : a.said)
            WinSay(q, z, kRoleListRow, 0, y, t, a.textPx, -1), y += a.line;
        WinRule(q, 0, wide, a.ruleY - y0);
    });
    if (k.left >= 0) // what runs out: its seconds, and as a line
    {
        const float high = a.barY - a.timeMid + roundf(z.labelLine) / 2 + kBarHigh * u, top = a.timeMid - roundf(z.labelLine) / 2, fill = roundf(wide * std::min(1.0f, std::max(0.0f, k.share)));
        Hash t;
        t.I(kPadTime).I(look).F(u).F(wide).F(fill).S(k.leftWord);
        Kept(c, t.h, wide, high, x0, top, s.box, [&](Painter& q) {
            const float mid = a.timeMid - top, b = a.barY - top, h = std::max(2.0f, roundf((kBarHigh - 1) * u));
            WinSay(q, z, kRoleMeterLabel, 0, mid, WinText{L"TIME LEFT", kToneQuiet}, z.label, -1);
            WinSay(q, z, kRoleMeterFigure, wide, mid, WinText{k.leftWord, kToneWord}, z.label, 1);
            q.Fill({{0, b}, {wide, b}, {wide, b + h}, {0, b + h}}, kFamFrame, 0, 0.3f, q.Out().v[kLBed]);
            if (fill > 0)
                q.Fill({{0, b}, {fill, b}, {fill, b + h}, {0, b + h}}, kColWhite, 0, 0.95f, q.Out().v[kLInk]);
        });
    }

    if (a.w > 0)
    {
        const float tall = a.w * f.tall, air = 8 * u; // (its light past its box)
        const Pen o{air, air, a.w};
        Hash body;
        body.I(kPadBody).I(look).F(u).F(a.w).I(family).F(tier);
        Kept(c, body.h, a.w + 2 * air, tall + 2 * air, a.x - air, a.y - air, s.box, [&](Painter& q) {
            const Dimmed dim(q, tier);
            for (const glyphs::Id b : {glyphs::LT, glyphs::RT, glyphs::LB, glyphs::RB})
                Part(q, o, f, b, kFamFrame, 0.22f, 0.75f);
            for (const bool right : {false, true})
                Shape(q, o, f.top, f.foot, right, kFamFrame, 0.12f, 0.9f, false);
            for (const PadBit& b : f.bit) // (the guide button, a screen, track pads: quieter, no binding is theirs)
                if (b.half.x > 0)
                    q.Ring(RoundBox(o.At(b.at.x, b.at.y), {b.half.x * a.w, b.half.y * a.w}, b.round * a.w, b.tilt), 1.4f, kFamFrame, 0.45f);
            if (f.dish > 0)
                q.Ring(Circle(o.At(f.cross.x, f.cross.y), f.dish * a.w), 1.4f, kFamFrame, 0.45f);
            for (const glyphs::Id b : {glyphs::LS, glyphs::RS, glyphs::L3, glyphs::R3, glyphs::DU, glyphs::DD, glyphs::DL, glyphs::DR})
                Part(q, o, f, b, kFamFrame, 0.20f, 0.7f);
            for (const glyphs::Id b : {glyphs::VIEW, glyphs::MENU, glyphs::A, glyphs::B, glyphs::X, glyphs::Y})
                Marked(q, o, f, b, c.m.input, c.in.buttons);
        });
        Hash lit;
        lit.I(kPadLit).I(static_cast<int64_t>(body.h));
        bool any = false;
        for (const auto& side : k.side)
            for (const PadName& n : side)
                lit.I(n.lit).I(n.down), any = any || n.lit || n.down;
        if (any)
            Kept(c, lit.h, a.w + 2 * air, tall + 2 * air, a.x - air, a.y - air, s.box, [&](Painter& q) {
                for (const bool down : {false, true}) // (pressed now: white, over the hand's yellow)
                    for (const auto& side : k.side)
                        for (const PadName& n : side)
                            if (down ? n.down : n.lit)
                                Part(q, o, f, IdOf(n), down ? kColWhite : kFamGroup, IdOf(n) <= glyphs::Y ? 0.4f : down ? 0.85f : 0.8f, 1); // (a face button's letter stays readable)
            });
    }

    for (int side = 0; side < kPadSides; ++side)
        for (size_t i = 0; i < k.side[side].size(); ++i)
        {
            const PadName& n = k.side[side][i];
            const float y = roundf(a.namesY + static_cast<float>(i) * a.pitch), x = a.col[side];
            const bool quiet = n.off || n.word.empty();
            Hash key;
            key.I(kPadName).I(look).F(u).F(a.wide).F(a.pitch).F(a.keys).F(tier).I(static_cast<int64_t>(WinKeyOf(n))).I(family);
            Kept(c, key.h, a.wide, a.pitch, x, y, s.box, [&](Painter& q) {
                const float mid = a.pitch / 2;
                const Dimmed dim(q, n.down ? 1 : tier * (n.off ? z.k.quiet : 1));
                const float w = WinKey(q, c.in, c.m, n.key, 0, 0, false);
                BindKey(q, c.in, c.m, n.key, roundf((a.keys - w) / 2), mid);
                const float at = a.keys + kKeyGap * u, room = a.wide - at - (n.changed ? kMarkRoom * u : 0);
                // (a name longer than its column - a mod's key command - in the small words' size, then cut: the list says it whole)
                const float px = WinWidth(q, kRoleListRow, n.word, z.name) <= room ? z.name : z.label;
                const WinText word{n.word.empty() ? L"-" : WinFit(q, kRoleListRow, n.word, px, room), n.hand ? kToneFocus : quiet ? kToneQuiet : kToneWord};
                const float end = at + WinSay(q, z, kRoleListRow, at, mid, word, px, -1);
                if (n.changed)
                    Diamond(q, end + kMarkRoom * u / 2 + 2 * u, mid, kMarkR * u, n.hand ? kFamGroup : kColWhite);
            });
            hits.push_back({n.key.glyph.Has() ? n.key.glyph.v : 0, Box4{x, y, x + a.wide, y + a.pitch}});
        }
}
} // namespace h2
