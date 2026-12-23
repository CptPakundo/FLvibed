// The button as the game's picture over its name: h2_iconcell.h.
#include "h2_iconcell.h"
#include "h2_winkit.h" // (LitBar)

namespace h2
{
namespace
{
constexpr float kRestTier = 0.86f; // (a list row's rest light: h2_edges_man.cpp, h2_panels_list.cpp ListTabs)
constexpr float kRefusedDim = 0.62f; // (how far a refused one goes toward the dark: h2_edges_man.cpp kManDim)
// the look a refused cell is set in: its letters and its frame family toward the dark (the maneuver row's Refused)
Look RefusedLook(const Look& k)
{
    Look q = k;
    q.white = Mix(k.white, k.dark, kRefusedDim);
    for (int i = 0; i < 2; ++i)
        q.fam[kFamFrame][i] = Mix(k.fam[kFamFrame][i], k.dark, kRefusedDim);
    q.glowK *= 1 - kRefusedDim; // (a dim thing gives dim light)
    return q;
}
uint32_t Scaled(uint32_t rgb, float t)
{
    auto c = [&](int sh) { return static_cast<uint32_t>(lroundf(static_cast<float>(rgb >> sh & 0xFF) * t)) << sh; };
    return c(16) | c(8) | c(0);
}
} // namespace

IconCellBox IconCellMeasure(Painter& p, const IconCellLook& k, const std::wstring& name, float x0, float y0, float keyW, float keyH, IconKeyAt key)
{
    const float u = k.unit > 0 ? k.unit : p.U();
    IconCellBox b;
    b.x0 = x0, b.y0 = y0;
    // (whole pixels of the one base, h2_onebase.h: x s on this screen; s 1 off it)
    const OneBase& o = p.Base();
    b.pic = o.Round(k.pic * u), b.px = k.name * u, b.gap = o.Round(k.gap * u), b.drop = o.Round(k.barDrop * u), b.bar = o.RoundLeast(k.bar * u, 1);
    b.key = key, b.keyW = keyW, b.keyH = keyH, b.keyGap = o.Round(k.keyGap * u);
    RoleAs vo(p, kRoleIconName);
    b.nameW = name.empty() ? 0 : p.Width(name, b.px);
    float top = 0, foot = 0;
    if (!p.InkRows(L"H", b.px, top, foot))
        top = 0, foot = p.Px(b.px);
    b.capTop = top, b.capH = foot - top;
    if (b.Line())
    {
        b.pic = k.pic > 0 ? keyH : 0, b.x1 = x0 + keyW + (b.pic > 0 ? 2 : 1) * b.keyGap + b.pic + b.nameW, b.y1 = y0 + keyH;
        return b;
    }
    const IconExtent e = IconCellExtent(b.pic, b.nameW, b.gap, b.capH, b.drop, b.bar, b.keyW, b.keyH, b.key, b.keyGap);
    b.gap = o.Round(e.nameGap), b.x1 = x0 + e.w, b.y1 = y0 + e.h;
    return b;
}

IconKeyAt IconRowKey(Painter& p, const IconCellLook& k, const std::vector<IconRowCell>& cells, float air, float room)
{
    float w = 0;
    for (size_t i = 0; i < cells.size(); ++i)
    {
        const IconCellBox b = IconCellMeasure(p, k, cells[i].name, 0, 0, cells[i].keyW, cells[i].keyH, kKeyLeft);
        w += (i ? air : 0) + b.x1 - b.x0;
    }
    return w <= room + 0.5f ? kKeyLeft : kKeyUnder;
}

// the game's card of a button that turns, half its side, at the bar's depth 1 from the interface's camera (take_off.3db, repair.3db,
// salesman.3db: +-0.020; navbar.ini [BaseFrame] offset z -1): its edge comes that much nearer and goes that much further as it turns
constexpr float kCardHalf = 0.020f;
// the game's colour pulse of a button under the pointer (NnUiPulseBlendArgb 0x561DA0): its normal colour, the grey, the far colour,
// each channel a straight line between two of them over a quarter of the round (the asm: the bytes' difference x 2 x the blink
// phase, added to the first). The game's three colours, 0xRRGGBB (each initialiser writes R first): UiColourNormal 0x679BB0 (87 C3 E0,
// 0x561C00), GPulseMidArgb 0x679B78 (B9 B9 B9, written by 0x561DA0 itself), the far colour 0x679BA4 (F5 EA 52, 0x561C60). Constants:
// a mod that rewrites those bytes in the exe is not followed (none known).
constexpr uint32_t kPulseNormal = 0x87C3E0, kPulseGrey = 0xB9B9B9, kPulseFar = 0xF5EA52;

constexpr float kEmptyTier = 0.32f; // (a picture with nothing behind it, of the look's white)
bool IconCell(Painter& p, const IconCellBox& b, int id, const Picture* pic, const std::wstring& name, IconState s, std::string* said, float turn, float pulse)
{
    const Look look = s == kIconRefused ? RefusedLook(p.LookOf()) : p.LookOf();
    Painter q = p.With(look);
    const float cx = b.PicCx(), nx = b.NameCx(), capTop = b.NameCapTop(), capFoot = capTop + b.capH;
    const bool current = s == kIconCurrent, lit = s == kIconHover || current;
    const float rest = s == kIconEmpty ? kEmptyTier : kRestTier;
    // the picture: in the focus family when current, else the look's white (at rest a little down); a cell without one has none missing
    bool drawn = !(b.pic > 0);
    if (!drawn && pic && pic->lit > 0 && !pic->argb.empty())
    {
        uint32_t rgb = Scaled(look.white, lit || s == kIconRefused ? 1.0f : rest);
        const bool pulsing = pulse >= 0; // (which pulses is the caller's TabPulses: h2_winkit.h PointTabs)
        if (pulsing) // (the game's pulse, in the game's colours: normal, grey, far, grey, normal)
            rgb = TabPulseRgb(pulse);
        size_t from[kLayers];
        drawn = TabPic(q, id, pic, cx, b.PicCy(), b.pic / pic->lit, current ? kFamGroup : kFamFrame, current ? nullptr : &rgb, pulsing, from);
        if (turn != 0) // (turned about its upright axis: what it drew, as the camera sees the card - each point as wide as the turn's
        {              // cosine round the middle, and larger or smaller by how near the turn has brought it)
            const float wide = cosf(turn * 0.0174532925f), deep = sinf(turn * 0.0174532925f) * kCardHalf / std::max(1.0f, b.pic / 2), cy = b.PicCy();
            for (int l = 0; l < kLayers; ++l)
                for (size_t i = from[l]; i < q.Out().v[l].size(); ++i)
                {
                    V& v = q.Out().v[l][i];
                    const float seen = 1 / (1 + (v.x - cx) * deep); // (the side that goes back: smaller; the standard turn about +Y, not confirmed by eye)
                    v.x = cx + (v.x - cx) * wide * seen, v.y = cy + (v.y - cy) * seen;
                }
        }
        if (!drawn && said)
            *said += "picture " + std::to_string(id) + " not placed; ";
    }
    else if (said && !drawn)
        *said += "picture " + std::to_string(id) + (pic ? " has no light" : " not read") + ": its name alone; ";
    // the name under it, its capital's top at the cell's name row
    if (!name.empty())
    {
        RoleAs vo(q, kRoleIconName);
        q.Word(nx, capTop - b.capTop, name, b.px, "ma", lit ? 1.0f : rest, current ? 10 + kFamGroup : 0);
        const float x0 = nx - b.nameW / 2, x1 = nx + b.nameW / 2;
        if (current) // (the yellow bar, as a picked window tab's)
        {
            const float y = roundf(capFoot + b.drop);
            LitBar(q, {x0, y, x1, y + b.bar}, kFamGroup, 0, 0.95f);
        }
        else if (s == kIconHover) // (the thin line under the name, as the maneuver row's under the pointer)
        {
            const float yl = roundf(capFoot) + q.StatusGap() + q.StatusLine() / 2;
            q.Line({{x0, yl}, {x1, yl}}, 1.5f, kFamFrame, 1.0f, 0.4f, 0.4f);
        }
    }
    if (!q.ok)
        p.ok = false, p.why = q.why;
    return drawn;
}

float TabPulsePhase(double t) { return std::isfinite(t) && t >= 0 ? static_cast<float>(fmod(t, static_cast<double>(kTabPulse)) / kTabPulse) : 0.0f; }
uint32_t TabPulseRgb(float phase)
{
    const float up = 1 - fabsf(2 * (phase - floorf(phase)) - 1); // (0 .. 1 .. 0 over the round)
    return up < 0.5f ? Mix(kPulseNormal, kPulseGrey, 2 * up) : Mix(kPulseGrey, kPulseFar, 2 * up - 1);
}
namespace
{
void TabPulseInk(Painter& q, const size_t* from, uint32_t rgb);
}
bool TabPic(Painter& q, int id, const Picture* pic, float cx, float cy, float size, int fam, const uint32_t* rgb, bool pulsing, size_t* from)
{
    for (int l = 0; l < kLayers; ++l)
        from[l] = q.Out().v[l].size();
    if (!q.Pic(id, pic, cx, cy, size, fam, kPicAsset, rgb))
        return false;
    if (pulsing && rgb)
        TabPulseInk(q, from, *rgb);
    return true;
}
namespace
{
void TabPulseInk(Painter& q, const size_t* from, uint32_t rgb)
{
    rgb &= 0xFFFFFFu;
    std::vector<V>& glow = q.Out().v[kLGlow];
    for (size_t i = from[kLGlow]; i < glow.size(); ++i) // (its glow drawn in the frame's blue whatever its ink: the pulse's colour, its light kept)
        glow[i].col = (glow[i].col & 0xFF000000u) | rgb;
    std::vector<V>& ink = q.Out().v[kLWords];
    const size_t inkTo = ink.size();
    for (size_t i = from[kLWords]; i < inkTo; ++i) // (Pic took its ink a share of the way to the look's white: set back to the pulse's colour itself)
        ink[i].col = (ink[i].col & 0xFF000000u) | rgb;
    ink.reserve(2 * inkTo - from[kLWords]);
    for (size_t i = from[kLWords]; i < inkTo; ++i) // (its body's light rows let the lit tab's blue through: a second coat)
        ink.push_back(ink[i]);
}
} // namespace
} // namespace h2
