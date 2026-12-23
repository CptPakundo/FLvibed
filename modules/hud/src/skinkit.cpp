// HUD 2's skin primitives - see skinkit.h. Nothing here reads the game: what a primitive shows is the caller's.
#include "skinkit.h"

#include "game/deckmode.h"
#include "game/hudsize.h"

#include <algorithm>
#include <cmath>

namespace skinkit
{
using namespace hud2kit;
using namespace skinrules;

namespace
{
float g_W = 0, g_H = 0;
}

void SetScreen(float W, float H) { g_W = W, g_H = H; }
float Px(float f) { return f * g_H; }
float SignH() { return hudsize::SignH(g_H); }

void Rim(float x0, float y0, float x1, float y1, float c, int corners, float a)
{
    PlateRim(x0, y0, x1, y1, c, corners, std::max(2.0f, Px(0.0013f)), Argb(kChrome, a));
}

void Plate(float x0, float y0, float x1, float y1, int corners, float fill, float rimAlpha)
{
    if (x1 - x0 < 4 || y1 - y0 < 4)
        return;
    const float c = Px(kChamfer);
    hud2kit::Plate(x0, y0, x1, y1, c, corners, fill, kChrome, 0);
    Rim(x0, y0, x1, y1, c, corners, rimAlpha);
}

void AccentEdge(float x0, float y0, float x1, float y1, Edge edge, u32 rgb)
{
    const float t = std::max(2.0f, Px(0.004f));
    if (edge == Edge::Top)
        Rect(x0, y0, x1 - x0, t, Argb(rgb, 1));
    else
        Rect(edge == Edge::Left ? x0 : x1 - t, y0, t, y1 - y0, Argb(rgb, 1));
}

void Rule(float x0, float x1, float y, float a) { Line(x0 + Px(0.020f), y, x1 - Px(0.020f), y, std::max(2.0f, Px(kHeaderRule)), Argb(kChrome, a)); }

float Header(float x0, float x1, float y, const std::wstring& title, const std::wstring& tag)
{
    const float size = Px(kHeaderTitle), left = x0 + Px(0.020f), cy = y + size / 2;
    const float w = TextMarquee(left, cy, title, size, x1 - left - Px(0.020f), Argb(kInk, 1));
    if (!tag.empty())
        Text(left + w + Px(0.016f), cy, tag, Px(kHeaderTag), Argb(kChrome, 1));
    const float under = y + size + Px(0.010f);
    Rule(x0, x1, under);
    return under + Px(kHeaderRule);
}

void Section(float x, float y, const std::wstring& text) { Text(x, y, text, Px(kSection), Argb(kChrome, 1), Left, 0.04f); }

float Body(float x, float y, float w, const std::wstring& text, int maxLines, u32 rgb, Align align)
{
    std::wstring lines[8];
    float size = Px(kBodyLow);
    const int n = FitLines(text, size, w, 0, lines, std::min(8, std::max(1, maxLines)), size);
    const float pitch = size * 1.15f;
    for (int i = 0; i < n; ++i)
        Text(align == Center ? x + w / 2 : x, y + pitch * (static_cast<float>(i) + 0.5f), lines[i], size, Argb(rgb, 1), align);
    return y + pitch * static_cast<float>(n);
}

void Row(float x0, float x1, float y, float h, const std::wstring& name, const std::wstring& value)
{
    const float rowH = std::max(h, Px(kRowMin)), cy = y + rowH / 2, size = Px(kBodyLow);
    const float valueW = value.empty() ? 0 : Text(x1, cy, value, size, Argb(kInk, 1), Right);
    TextMarquee(x0, cy, name, size, x1 - x0 - valueW - Px(0.012f), Argb(kInk, 1));
}

void ChipGlass(float x0, float y0, float x1, float y1)
{
    const float c = Px(0.010f);
    hud2kit::Plate(x0, y0, x1, y1, c, kTL | kBR, 220 / 255.0f, kChrome, 0);
    Rim(x0, y0, x1, y1, c, kTL | kBR, 120 / 255.0f);
}

void Chip(float x0, float y0, float x1, float y1, const std::wstring& word, ChipState s)
{
    ChipGlass(x0, y0, x1, y1);
    if (s.focused)
        Focus(x0, y0, x1, y1);
    const u32 rgb = s.disabled ? kDim : s.focused ? kInk : kChrome;
    TextFit((x0 + x1) / 2, (y0 + y1) / 2, word, Px(kChipWord), x1 - x0 - Px(0.016f), Argb(rgb, 1), Center);
}

void Tab(float x0, float y0, float x1, float y1, const std::wstring& word, bool current)
{
    ChipGlass(x0, y0, x1, y1);
    if (current)
        Line(x0 + Px(0.012f), y1 - Px(0.004f), x1 - Px(0.012f), y1 - Px(0.004f), Px(0.004f), Argb(kActive, 1));
    TextFit((x0 + x1) / 2, (y0 + y1) / 2, word, Px(kChipWord), x1 - x0 - Px(0.016f), Argb(current ? kActive : kChrome, 1), Center);
}

void Coats(const h2::PlateOut& o)
{
    for (const auto& coat : o.v)
        for (size_t i = 0; i + 2 < coat.size(); i += 3)
        {
            const float tri[6] = {coat[i].x, coat[i].y, coat[i + 1].x, coat[i + 1].y, coat[i + 2].x, coat[i + 2].y};
            const u32 col[3] = {coat[i].argb, coat[i + 1].argb, coat[i + 2].argb};
            TriV(tri, col);
        }
}
// HUD 2's one in hand (h2\h2_winkit.h InHand; OW 2823): the ground its neighbours' (a yellow fill over the navy glass was olive), the edge, its light
// and the bar in the hand's yellow
void Focus(float x0, float y0, float x1, float y1)
{
    h2::HandAsk a;
    a.x0 = x0, a.y0 = y0, a.x1 = x1, a.y1 = y1, a.edge = std::max(1.0f, roundf(Px(kFocusEdge))), a.reach = Px(kFocusGap), a.rgb = kActive;
    h2::PlateOut o;
    h2::HandDraw(a, o);
    Coats(o);
    const float g = Px(kFocusGap), bw = Px(kFocusBar);
    Rect(x0 - g - bw, y0, bw, y1 - y0, Argb(kActive, 1));
}

void ScrollBar(float x, float y0, float y1, float first, float span)
{
    const float w = Px(kScrollTrack), h = y1 - y0;
    Rect(x, y0, w, h, Argb(kDim, 0.5f));
    const float a = std::min(1.0f, std::max(0.0f, first)), s = std::min(1.0f - a, std::max(0.05f, span));
    Rect(x, y0 + h * a, w, h * s, Argb(kChrome, 1));
}

void Scrim(float peak, float level)
{
    if (level > 0)
        Rect(0, 0, g_W, g_H, Argb(0x060716, peak * level));
}

bool TooltipFit(const std::wstring& text, TooltipLines& out)
{
    out.n = 0;
    if (text.empty() || g_W <= 0)
        return false;
    const float size = Px(kTooltipBody), pad = Px(0.010f), side = g_W * deckmode::SideW();
    out.size = size;
    const float room = std::min(g_W * 0.4f, g_W - 2 * side - 2 * pad);
    for (size_t at = 0; at <= text.size() && out.n < 4;) // (the game's own line breaks first: a character's card is three lines)
    {
        size_t end = text.find(L'\n', at);
        if (end == std::wstring::npos)
            end = text.size();
        out.n += FitLines(text.substr(at, end - at), size, room, 0, out.lines + out.n, 4 - out.n, out.size);
        at = end + 1;
    }
    if (out.n <= 0)
        return false;
    float w = 0;
    for (int i = 0; i < out.n; ++i)
        w = std::max(w, TextWidth(out.lines[i], out.size));
    out.w = w + 2 * pad, out.h = out.size * 1.15f * static_cast<float>(out.n) + 2 * pad;
    return true;
}

void TooltipAt(float x0, float y0, const TooltipLines& t)
{
    const float pad = Px(0.010f), pitch = t.size * 1.15f;
    Plate(x0, y0, x0 + t.w, y0 + t.h, kTL | kBR, kTooltipFill);
    for (int i = 0; i < t.n; ++i)
        Text(x0 + pad, y0 + pad + pitch * (static_cast<float>(i) + 0.5f), t.lines[i], t.size, Argb(kInk, 1));
}

TipRect SafeArea() { return {g_W * deckmode::SideW(), g_H * deckmode::EdgeH(), g_W - g_W * deckmode::SideW(), g_H - g_H * deckmode::EdgeH()}; }

bool Tooltip(float x, float y, const std::wstring& text)
{
    TooltipLines t;
    if (!TooltipFit(text, t))
        return false;
    const TipRect a = SafeArea();
    TooltipAt(std::min(std::max(x, a.x0), a.x1 - t.w), std::min(std::max(y, a.y0), a.y1 - t.h), t);
    return true;
}

void Pips(float x, float y, float w, float h, float share, int n, u32 rgb)
{
    const float lit = n > 0 ? static_cast<float>(PipsLit(share, n)) / static_cast<float>(n) : 0;
    SegBar(x, y, w, h, lit, rgb, n);
}

void HoldRing(float cx, float cy, float r, float share, u32 rgb)
{
    const float width = std::max(2.0f, Px(0.003f));
    if (share > 0)
        Arc(cx, cy, r, -90, -90 + 360 * std::min(1.0f, share), width, Argb(rgb, 1));
}

u32 CursorRgb(CursorTint t)
{
    switch (t)
    {
    case CursorTint::Neutral: return kNeutral;
    case CursorTint::Hostile: return kHostile;
    case CursorTint::Friend: return kFriend;
    case CursorTint::Amber: return kAmber;
    default: return kChrome;
    }
}

namespace
{
// One of the reticle's inward triangles at angle `deg`: its point at rTip from the centre, its base at rBase, `half` across. Its shape says the attitude as the
// target's carets do (hud2_target.cpp CaretQuad): 0 hostile solid, 1 neutral hollow, 2 friendly open (the base left out); the navy keyline keeps it read on a bright sky
void InTri(float x, float y, float deg, float rTip, float rBase, float half, int attitude, float w, u32 rgb)
{
    const float rad = deg * 3.14159265f / 180.0f, c = cosf(rad), n = sinf(rad);
    const float t[2] = {x + c * rTip, y + n * rTip}, b[2] = {x + c * rBase, y + n * rBase};
    const float l[2] = {b[0] - n * half, b[1] + c * half}, r[2] = {b[0] + n * half, b[1] - c * half};
    const u32 col = Argb(rgb, 1), navy = Argb(kNavy, 0.7f);
    Line(l[0], l[1], t[0], t[1], w + 2, navy);
    Line(r[0], r[1], t[0], t[1], w + 2, navy);
    if (attitude != 2)
        Line(l[0], l[1], r[0], r[1], w + 2, navy);
    if (attitude == 0)
        Tri(l[0], l[1], r[0], r[1], t[0], t[1], col);
    Line(l[0], l[1], t[0], t[1], w, col);
    Line(r[0], r[1], t[0], t[1], w, col);
    if (attitude != 2)
        Line(l[0], l[1], r[0], r[1], w, col);
}
} // namespace

// The flight reticle, a bit closer to the game's own (DATA\screens\cursor.TXM: one thin ring, a dot, four darts on the diagonals pointing in; the maintainer, 7 Nov
// 2026: "don't just make it spin, change it to include inwards-pointing triangles. Also, make the cursor look just a bit closer to vanilla FL"): four long arcs
// on the axes that read as the ring, the dot, and over a ship four triangles in the diagonal gaps pointing at the middle, their shape the attitude (hostile
// solid, neutral hollow, friendly open, as the target's carets); firing pushes them in and draws the ring bolder (the game's hostile_fire); cannot fire = the
// bar across, no triangles. Free aim (`cross`) is the ring and the dot alone, as the game's. Everything turns with the game's spin.
void Reticle(float x, float y, float s, u32 rgb, CursorTint tint, unsigned form, float turn)
{
    const bool firing = (form & FormSpokes) != 0, noFire = (form & FormBar) != 0;
    const KeepColours own; // (as the pointer: the same in every house)
    const float r = s * 0.38f, w = std::max(2.0f, s * (firing ? 0.075f : 0.06f));
    for (int q = 0; q < 4; ++q) // four arcs on the axes, the gaps on the diagonals
        Arc(x, y, r, turn - 30.0f + 90.0f * static_cast<float>(q), turn + 30.0f + 90.0f * static_cast<float>(q), w, Argb(rgb, 1));
    if (noFire) // cannot fire: one bar across
    {
        Line(x - r * 0.72f, y + r * 0.72f, x + r * 0.72f, y - r * 0.72f, w, Argb(rgb, 1));
        return;
    }
    Disc(x, y, std::max(1.5f, s * 0.05f), Argb(rgb, 1));
    const int attitude = tint == CursorTint::Hostile ? 0 : tint == CursorTint::Neutral ? 1 : tint == CursorTint::Friend ? 2 : -1;
    if (attitude < 0)
        return;
    const float tip = firing ? r * 0.42f : r * 0.68f, base = firing ? r * 1.42f : r * 1.40f, half = s * (firing ? 0.072f : 0.058f); // (darts, as the game's: longer than wide)
    const float tw = std::max(1.5f, s * 0.04f);
    for (int q = 0; q < 4; ++q)
        InTri(x, y, turn + 45.0f + 90.0f * static_cast<float>(q), tip, base, half, attitude, tw, rgb);
}
} // namespace skinkit
