// A window's small parts: the words every pane writes with (h2_winkit.h), the rims and plates, the tabs, the position bar, the line of
// facts, a list's cart line, the acts as plates or as the prompt line. Each measured by the pass that draws it.
#include "h2_winlay.h"

#include "h2_lb.h" // (the one hold mark: LbHoldMark)

#include <optional>

namespace h2
{
// ---- the shared words (h2_winkit.h)
float WinWidth(Painter& p, int role, const std::wstring& s, float px, int style)
{
    if (s.empty())
        return 0;
    RoleAs vo(p, role);
    std::optional<VoiceAs> slant;
    if (style & kStyleItalic)
        slant.emplace(p, kItalic);
    return p.Width(s, px);
}
float WinSay(Painter& p, int role, float x, float mid, const std::wstring& s, float px, int end, WinInk ink)
{
    if (s.empty())
        return 0;
    RoleAs vo(p, role);
    std::optional<VoiceAs> slant;
    if (ink.style & kStyleItalic)
        slant.emplace(p, kItalic);
    const StressAs stress(p, (ink.style & kStyleBold) != 0, (ink.style & kStyleUnder) != 0);
    float top = 0, foot = 0;
    const float y = p.InkRows(L"H", px, top, foot) ? mid - (top + foot) / 2 : mid - p.LineHeight(px) / 2;
    const char* anchor = end < 0 ? "la" : end > 0 ? "ra" : "ma";
    return ink.rgb ? p.WordIn(ink.own ? OwnFloor(ink.rgb) : ink.rgb, ink.lift && !ink.own, x, y, s, px, anchor, ink.tier) : p.Word(x, y, s, px, anchor, ink.tier, ink.tone);
}

std::wstring WinFit(Painter& p, int role, const std::wstring& s, float px, float room)
{
    RoleAs vo(p, role);
    if (p.Width(s, px) <= room)
        return s;
    for (size_t n = s.find_last_of(L' '); n != std::wstring::npos && n > 0; n = s.find_last_of(L' ', n - 1))
        if (const std::wstring t = s.substr(0, n) + L"..."; p.Width(t, px) <= room)
            return t;
    return p.Fit(s, px, room);
}

std::vector<std::wstring> WinWrap(Painter& p, int role, const std::wstring& s, float px, float room, int most, float end)
{
    return WordLines(p, {role}, s, px, room, room, most, end);
}

namespace
{
constexpr float kHandRim = 0.55f; // Dark Mode: the edge of the one in hand, of its colour's light (the yellow: 5 : 1 against black)
}
void CutRim(Painter& q, const Box4& b, float cut, float t, int fam, float a, int layer, bool lit)
{
    const bool quiet = q.LookOf().edge > 0 && fam != kColWhite; // (Dark Mode: an edge is a line and no light; a tick's box stays)
    if (quiet)
        a = std::min(a, fam == kFamGroup || lit ? kHandRim : q.LookOf().edge);
    const std::vector<P> o = q.CutBox(b.x0, b.y0, b.x1, b.y1, cut), n = q.CutBox(b.x0 + t, b.y0 + t, b.x1 - t, b.y1 - t, cut);
    for (size_t i = 0; i < o.size(); ++i)
        q.Fill({o[i], o[(i + 1) % o.size()], n[(i + 1) % o.size()], n[i]}, fam, 0, a, q.Out().v[layer]);
    if (!quiet)
        q.LineGlow(o, true, -t, 0, fam, a, q.Out().v[kLCells], 1, false); // (over a row's plate, which lies over the panels' light;a line as any other, kGlow; its near glow alone: a list's rows stand close, their wide ones would light every row)
}
void LitBar(Painter& q, const Box4& b, int fam, float white, float a, int light)
{
    q.Fill({{b.x0, b.y0}, {b.x1, b.y0}, {b.x1, b.y1}, {b.x0, b.y1}}, fam, white, a, q.Out().v[kLInk]);
    const bool across = b.x1 - b.x0 >= b.y1 - b.y0;
    const float half = (across ? b.y1 - b.y0 : b.x1 - b.x0) / 2, x = (b.x0 + b.x1) / 2, y = (b.y0 + b.y1) / 2;
    q.LineGlow(across ? std::vector<P>{{b.x0, y}, {b.x1, y}} : std::vector<P>{{x, b.y0}, {x, b.y1}}, false, -half, half, fam, a, q.Out().v[light], kGlow.bar, light == kLLight); // (over a list's plates its near glow alone)
}
void Diamond(Painter& q, float x, float mid, float r, int fam) { q.Fill({{x, mid - r}, {x + r, mid}, {x, mid + r}, {x - r, mid}}, fam, 0, 1, q.Out().v[kLInk]); }
namespace
{
constexpr float kTabKeyGap = 12; // a tab's button to the tabs (u)
bool Said(const Binding& b) { return b.glyph.Has() || b.key.Has(); }
} // namespace
float TabKeyRoom(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, const Binding& prev, const Binding& next)
{
    if (tabs.empty() || !Said(prev))
        return 0;
    float w = p.SignH() * 1.6f; // (a bumper's, the widest of a pad's)
    for (const Binding* b : {&prev, &next})
        w = b->key.Has() ? std::max(w, [&] { return VoiceAs(p, kBody), p.KeyW(b->key.v); }()) : w;
    return ceilf(w + kTabKeyGap * z.u);
}
// (`x`: where the tabs start, `wide` how wide they are; each button's inner side kTabKeyGap from them)
void PaintTabKeys(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Binding& prev, const Binding& next, float x, float mid, float wide)
{
    if (!Said(prev))
        return;
    WinKey(p, in, m, prev, roundf(x - kTabKeyGap * z.u - WinKey(p, in, m, prev, 0, 0, false)), mid, true);
    WinKey(p, in, m, next, roundf(x + wide + kTabKeyGap * z.u), mid, true);
}
void FillIn(Painter& q, const std::vector<P>& pts, uint32_t rgb, float a, int layer)
{
    std::vector<V>& to = q.Out().v[layer];
    const size_t from = to.size();
    q.Fill(pts, kColBlack, 0, a, to);
    for (size_t i = from; i < to.size(); ++i)
        to[i].col = (to[i].col & 0xFF000000u) | (rgb & 0xFFFFFFu);
}
void CutRimIn(Painter& q, const Box4& b, float cut, float t, uint32_t rgb, int layer)
{
    const std::vector<P> o = q.CutBox(b.x0, b.y0, b.x1, b.y1, cut), n = q.CutBox(b.x0 + t, b.y0 + t, b.x1 - t, b.y1 - t, cut);
    for (size_t i = 0; i < o.size(); ++i)
        FillIn(q, {o[i], o[(i + 1) % o.size()], n[(i + 1) % o.size()], n[i]}, rgb, 1, layer);
}
float WinContrast(uint32_t a, uint32_t b)
{
    const auto light = [](uint32_t c) {
        const auto line = [](uint32_t v) {
            const float s = static_cast<float>(v & 0xFF) / 255;
            return s <= 0.04045f ? s / 12.92f : powf((s + 0.055f) / 1.055f, 2.4f);
        };
        return 0.2126f * line(c >> 16) + 0.7152f * line(c >> 8) + 0.0722f * line(c) + 0.05f;
    };
    const float la = light(a), lb = light(b);
    return la > lb ? la / lb : lb / la;
}
float WinApart(uint32_t a, uint32_t b)
{
    float sum = 0;
    for (const int s : {16, 8, 0})
        if (const float d = (static_cast<float>(a >> s & 0xFF) - static_cast<float>(b >> s & 0xFF)) / 255; true)
            sum += d * d;
    return sqrtf(sum / 3);
}
WinPlate WinPlateOf(Painter& p, const WinLook& k, int is, float x) { return WinPlateFor(p.LookOf(), k, p.Col(kFamFrame, x), p.Col(kFamGroup, x), is); }
WinPlate WinPlateFor(const Look& look, const WinLook& k, uint32_t house, uint32_t hand, int is)
{
    // (what the bench's check asks of the picture, tools\bench\flight\plates.cpp, and over it what the resting side's veil and the light left of the
    // room behind take; the hand's edge and a resting side's ground have more: the glow lights the gap beside them)
    constexpr float kGround = 1.36f, kEdge = 3.5f; // (the ground to the gap, the edge to its own ground)
    constexpr float kRestGround = 1.42f, kHandEdge = 4.0f, kHandWhite = 0.08f; // (kHandWhite: the hand's edge this far to white, still a yellow)
    constexpr float kHandApart = 0.22f; // (the hand's edge from its neighbours' as they are drawn, WinApart: a danger's frame is a yellow too)
    constexpr uint32_t kGap = 0x07060F;
    const auto until = [&](uint32_t hue, float share, uint32_t beside, float least) {
        uint32_t c = Mix(kGap, hue, share);
        for (; share < 1 && WinContrast(c, beside) < least; c = Mix(kGap, hue, share))
            share += 0.02f;
        for (float white = 0; white < 1 && WinContrast(c, beside) < least; c = Mix(hue, 0xFFFFFF, white))
            white += 0.02f;
        return c;
    };
    if (look.edge > 0)
    {
        // (Dark Mode, on black: the ground in the look's hue alone, no edge; a resting side's, under its veil, the same light as the other's;
        // the one in hand's edge the hand's yellow, kHandRim)
        constexpr float kPlain = 1.22f, kRest = 1.28f;
        const auto on = [&](float least) {
            float s = 0;
            while (s < 1 && WinContrast(Mix(0, house, s), 0) < least)
                s += 0.01f;
            return Mix(0, house, s);
        };
        const uint32_t ground = on(is == kPlateRest ? kRest : kPlain);
        return {0, ground, is == kPlateHand ? Mix(0, hand, kHandRim) : ground, is != kPlateHand};
    }
    WinPlate o{kGap, until(house, is == kPlateRest ? 0 : k.cellGround, kGap, is == kPlateRest ? kRestGround : kGround), 0};
    o.edge = until(house, is == kPlateRest ? 0 : k.cellLine, o.ground, kEdge);
    if (is == kPlateHand)
    {
        const uint32_t beside = Mix(o.edge, look.white, std::min(1.0f, kGlow.edgeLift * look.glowK)), own = until(hand, k.handLine, o.ground, kHandEdge);
        o.edge = Mix(own, 0xFFFFFF, kHandWhite);
        for (float deep = 0; deep <= 1 && WinApart(o.edge, beside) < kHandApart; deep += 0.1f) // (beside a yellow frame a deeper gold)
            o.edge = DeepRgb(own, deep);
    }
    return o;
}
void HandLight(Painter& q, const std::vector<P>& out, float edge, float much)
{
    if (const float gold = much * HandGold(q.LookOf().edge > 0, q.GlowK()); gold > 0)
        q.LineGlow(out, true, -edge, 0, kFamGroup, 1, q.Out().v[kLCells], gold, false, false, 0.0f);
}
void InHand(Painter& q, const WinSizes& z, const std::vector<P>& out, const std::vector<P>& in, float share)
{
    if (out.size() < 3 || out.size() != in.size())
        return;
    float x0 = out[0].x, x1 = x0;
    for (const P& p : out)
        x0 = std::min(x0, p.x), x1 = std::max(x1, p.x);
    const uint32_t edge = WinPlateOf(q, z.k, kPlateHand, (x0 + x1) / 2).edge;
    for (size_t i = 0; i < out.size(); ++i)
        FillIn(q, {out[i], out[(i + 1) % out.size()], in[(i + 1) % in.size()], in[i]}, edge, 1, kLInk);
    HandLight(q, out, z.plateEdge);
    if (share > 0)
        q.LineGlow(out, true, -z.plateEdge, 0, kFamGroup, 1, q.Out().v[kLCells], 1, false, false, share * (q.LookOf().edge > 0 ? kHandDarkOut : 1.0f), false);
}
void InHand(Painter& q, const WinSizes& z, const Box4& b, float cut, float t, float share)
{
    InHand(q, z, q.CutBox(b.x0, b.y0, b.x1, b.y1, cut), q.CutBox(b.x0 + t, b.y0 + t, b.x1 - t, b.y1 - t, cut), share);
}
void ButtonPlate(Painter& q, const Box4& b, float u, int lit)
{
    const PlateBody pb = PlateBodyOf(lit, q.LookOf().edge > 0); // (the one description, h2_plate.h: a caught window's button draws the same)
    q.Fill(q.CutBox(b.x0, b.y0, b.x1, b.y1, pb.cut * u), kFamFrame, pb.white, pb.a, q.Out().v[kLBed]);
    CutRim(q, b, pb.cut * u, PlateRimPx(pb, u), kFamFrame, pb.rimA, kLInk, pb.lit);
}
float VerbPlate(Painter& q, const WinSizes& z, float w, float h, int lit, float atX, float atY)
{
    const float dy = lit == 2 ? std::max(1.0f, roundf(z.u)) : 0;
    ButtonPlate(q, {0, 1 + dy, w, h - 1 + dy}, z.u, lit);
    Plate(q, z, {0, 1 + dy, w, h - 1 + dy}, kPlateVerb, PlateOfLit(lit), atX, atY);
    return h / 2 + dy;
}
void WinRule(Painter& p, float x0, float x1, float y, float v)
{
    v = p.Quiet(v);
    const float t = std::max(1.0f, roundf(1.0f * p.U())), yy = roundf(y);
    p.Fill({{x0, yy}, {x1, yy}, {x1, yy + t}, {x0, yy + t}}, kFamFrame, 0.2f, v, p.Out().v[kLLight]);
}

float WinChars(Painter& p, int role, float px, float n)
{
    static const std::wstring words = L"the quick brown fox jumps over the lazy dog"; // (every letter once or more, a space every fifth)
    return ceilf(n * WinWidth(p, role, words, px) / static_cast<float>(words.size()));
}

// (tabs of words alone say where one is, as a head does: as large as a head, one line high, no room kept for a picture - the maintainer's
// empty room of 19 Dec 2026, OW 2309)
bool WordTabs(const std::vector<WinTab>& tabs)
{
    return std::all_of(tabs.begin(), tabs.end(), [](const WinTab& t) { return t.icon.empty(); });
}
namespace
{
IconCellLook TabLook(const WinSizes& z, bool words)
{
    IconCellLook k;
    k.name = z.k.tab;
    if (words)
        k.pic = k.gap = 0, k.name = z.act / z.u; // (a word: the label of the buttons at its row's ends)
    return k;
}
float OverH(const WinSizes& z, const std::vector<WinTab>& tabs) { return WinTabsOver(z, tabs); }
} // namespace
float WinTabsOver(const WinSizes& z, const std::vector<WinTab>& tabs) { return WinNamed(tabs) ? roundf(z.labelLine + 4 * z.u) : 0; }
float WinTabsH(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs)
{
    const bool words = WordTabs(tabs);
    const IconCellBox b = IconCellMeasure(p, TabLook(z, words), L"H", 0, 0);
    return (words ? std::max({WinLine(p, z.k, z.act), b.y1 - b.y0, p.SignH()}) : b.y1 - b.y0) + OverH(z, tabs);
}
float WinTabs(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, float x, float mid, int step, const TabsInk* draw, std::vector<Box4>* boxes, TabRound* round)
{
    if (tabs.empty())
        return 0;
    const IconCellLook look = TabLook(z, WordTabs(tabs));
    const bool named = WinNamed(tabs);
    const float over = OverH(z, tabs), first = roundf(mid - WinTabsH(p, z, tabs) / 2), top = first + over, high = WinTabsH(p, z, tabs) - over;
    const float gap = (step < 1 ? 15.0f : step < 2 ? 9.0f : step < 3 ? 6.0f : 3.0f) * z.u, line = std::max(1.0f, roundf(z.u));
    float at = x, from = x;
    int group = tabs.front().group;
    // (a group's name over its tabs, then a line to its last tab; a group narrower than its name is as wide as that: no name is cut)
    auto name = [&](size_t a, size_t b) {
        if (!named)
            return;
        const float word = WinWidth(p, kRoleMeterLabel, tabs[a].over, z.act), x0 = roundf(from + word + 7 * z.u), x1 = roundf(at), y = roundf(first + z.labelLine / 2);
        at = std::max(at, from + word);
        if (!draw)
            return;
        const bool on = std::any_of(tabs.begin() + static_cast<std::ptrdiff_t>(a), tabs.begin() + static_cast<std::ptrdiff_t>(b), [](const WinTab& t) { return t.on; });
        WinSay(p, z, kRoleMeterLabel, roundf(from), y, WinText{tabs[a].over, on ? kToneWord : kToneQuiet}, z.act, -1);
        if (x1 - x0 > 6 * z.u)
            WinRule(p, x0, x1, y, 0.6f), p.Fill({{x1 - line, y}, {x1, y}, {x1, y + roundf(6 * z.u)}, {x1 - line, y + roundf(6 * z.u)}}, kFamFrame, 0.2f, 0.6f, p.Out().v[kLLight]);
    };
    size_t opened = 0;
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        const WinTab& t = tabs[i];
        if (t.group != group)
            name(opened, i), opened = i;
        if (round && t.group != group && group == round->group) // (the stepped group ends: its last button's room, before the gap)
            round->x1 = at, at += round->room;
        if (at > x)
            at += t.group != group ? gap + 18 * z.u + line : gap;
        if (t.group != group)
            from = at;
        if (t.group != group && draw && !named) // (a thin upright between two groups, on whole pixels)
        {
            const float a = roundf(at - 9 * z.u - line), b = a + line, half = 18 * z.u;
            p.Fill({{a, mid - half}, {b, mid - half}, {b, mid + half}, {a, mid + half}}, kFamFrame, 0.2f, 0.5f, p.Out().v[kLLight]);
        }
        if (round && t.group == round->group && (i == 0 || t.group != group)) // (it begins: its first button's room, after the upright)
            at += round->room, round->x0 = at, round->mid = mid;
        group = t.group;
        IconCellBox b = IconCellMeasure(p, look, t.word, roundf(at), top);
        if (const float air = floorf((high - (b.y1 - b.y0)) / 2); air > 0) // (a word alone: in the middle of its line)
            b.y0 += air, b.y1 += air;
        if (draw && WordTabs(tabs)) // (the open one white and underlined, the others quiet: yellow is the hand's alone)
        {
            // (each on a button's plate, inside its own box, the open one lit: what is pressed is plated - the maintainer, 20 Dec 2026, OW 2454:
            // "anything clickable/that is a button is plated in some form or other")
            const float pad = std::max(roundf(2 * z.u), std::min(roundf(8 * z.u), floorf(gap / 2) - line));
            const Box4 under{roundf(b.x0 - pad), top, roundf(b.x1 + pad), top + high};
            ButtonPlate(p, under, z.u, t.on || t.hand || t.held ? 1 : 0);
            Plate(p, z, under, kPlateTab, PlateOfTab(TabLit(t))); // (the one plate's accents, h2_plate.h)
            WinSay(p, z, kRoleIconName, roundf(b.x0), top + high / 2, WinText{t.word, t.on ? kToneWord : kToneQuiet}, z.act, -1);
            if (const float y = roundf(top + high / 2 + 0.5f * WinEm(p, z.act) + 2 * z.u); t.on)
                LitBar(p, {b.x0, y, b.x1, y + 2 * line}, kColWhite, 0, 0.95f);
        }
        else if (draw)
        {
            int id = 0;
            std::string said;
            // (a tab is a button: on its plate, inside its own box, the open one lit, OW 2454)
            const float pad = std::max(roundf(2 * z.u), std::min(roundf(6 * z.u), floorf(gap / 2) - line));
            const Box4 under{roundf(b.x0 - pad), top, roundf(b.x1 + pad), top + high};
            ButtonPlate(p, under, z.u, t.on || t.hand || t.held ? 1 : 0);
            Plate(p, z, under, kPlateTab, PlateOfTab(TabLit(t))); // (the one plate's accents, h2_plate.h)
            const Picture* pic = IconPicture(draw->in, t.icon, id);
            // (under the pointer: lit, its picture pulsing, and turning where the game turns its button - WinTab::hand, pulse, turn)
            if (!IconCell(p, b, id, pic, t.word, IconOfTab(t), &said, t.turn, t.pulse))
                SayOnce(draw->drew, "tab " + t.id + (t.icon.empty() ? " (no picture named)" : " (" + t.icon + ")") + ": " + said);
        }
        if (boxes) // (half the room to its neighbours with it)
            boxes->push_back({b.x0 - gap / 2, top, b.x1 + gap / 2, top + high});
        at += b.x1 - b.x0;
    }
    if (round && group == round->group)
        round->x1 = at, at += round->room;
    name(opened, tabs.size());
    return at - x;
}
// THE STRIP of a screen too narrow for all its names (WinTab::over, TabFit::shown): the names that stand whole in the middle of `fit.room`, at
// each end an arrow and how many more there are, each end's room kept whether it has more or not. A press there is one on the next of them
float TabStripLane(Painter& p, const WinSizes& z) { return ceilf(WinWidth(p, kRoleMeterFigure, L"00", z.act)) + roundf(28 * z.u); }
float TabStrip(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, const TabFit& fit, float x, float mid, const TabsInk* draw, std::vector<Box4>* boxes)
{
    const size_t first = static_cast<size_t>(fit.first), past = first + static_cast<size_t>(fit.shown), n = tabs.size();
    const std::vector<WinTab> run(tabs.begin() + fit.first, tabs.begin() + fit.first + fit.shown);
    const float lane = TabStripLane(p, z), wide = WinTabs(p, z, run, 0, 0, fit.step, nullptr);
    const size_t base = boxes ? boxes->size() : 0;
    if (boxes)
        boxes->resize(base + first);
    WinTabs(p, z, run, roundf(x + (fit.room - wide) / 2), mid, fit.step, draw, boxes);
    if (boxes)
        boxes->resize(base + n);
    const float high = WinTabsH(p, z, tabs), over = OverH(z, tabs), top = roundf(mid - high / 2) + over, y = top + (high - over) / 2;
    for (const bool right : {false, true})
        if (const size_t more = right ? n - past : first; more > 0)
        {
            const float edge = right ? x + fit.room : x, way = right ? -1.0f : 1.0f, tip = edge + way * 2 * z.u, back = tip + way * 9 * z.u;
            if (draw)
            {
                p.Fill({{tip, y}, {back, y - 7 * z.u}, {back, y + 7 * z.u}}, kFamGroup, 0, 0.95f, p.Out().v[kLInk]);
                WinSay(p, z, kRoleMeterFigure, back + way * 6 * z.u, y, WinText{std::to_wstring(more), kToneFocus}, z.act, right ? 1 : -1);
            }
            if (boxes)
                (*boxes)[base + (right ? past : first - 1)] = right ? Box4{edge - lane, top, edge, top + high - over} : Box4{edge, top, edge + lane, top + high - over};
        }
    return fit.room;
}
int WinTabsStep(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, float room, int most)
{
    int step = 0;
    while (step < most && WinTabs(p, z, tabs, 0, 0, step, nullptr) > room)
        ++step;
    return step;
}

namespace
{
constexpr int kHeadClosest = 3;
}
int HeadStep(Painter& p, const WinSizes& z, const WinList& l, float wide) { return WinTabsStep(p, z, l.tabs, wide - 2 * TabKeyRoom(p, z, l.tabs, l.prev, l.next), kHeadClosest); }
float HeadNeed(Painter& p, const WinSizes& z, const WinList& l)
{
    return l.tabs.empty() ? 0 : ceilf(WinTabs(p, z, l.tabs, 0, 0, kHeadClosest, nullptr) + 2 * TabKeyRoom(p, z, l.tabs, l.prev, l.next));
}

void WinBar(Painter& p, float x, float y0, float y1, float first, float shown, float all, float last, int lit)
{
    if (!(all > shown) || !(y1 > y0))
        return;
    const float u = p.U(), w = std::max(6.0f, roundf(kBarU * u)), line = std::max(1.0f, roundf(u)), x0 = x - w, cut = 3 * u;
    const WinSpan at = BarHandleAt(y0, y1, first, shown, all, last, kBarLeastU * u);
    const int fam = lit ? static_cast<int>(kFamGroup) : static_cast<int>(kFamFrame);
    p.Fill(p.CutBox(x0, y0, x, y1, cut), kColBlack, 0, 0.45f, p.Out().v[kLBed]);
    CutRim(p, {x0, y0, x, y1}, cut, line, kFamFrame, 0.55f, kLInk);
    const Box4 b{x0, roundf(at.from), x, roundf(at.to)};
    p.Fill(p.CutBox(b.x0, b.y0, b.x1, b.y1, cut), fam, lit ? 0.0f : 0.5f, lit == 2 ? 1.0f : 0.95f, p.Out().v[kLInk]);
    // (three dark lines across its middle: a thing to take hold of)
    const float mid = roundf((b.y0 + b.y1) / 2), in = roundf(2.5f * u), pitch = std::max(line + 1, roundf(4 * u));
    for (const float by : {-pitch, 0.0f, pitch})
        p.Fill({{b.x0 + in, mid + by}, {b.x1 - in, mid + by}, {b.x1 - in, mid + by + line}, {b.x0 + in, mid + by + line}}, kColBlack, 0, 0.7f, p.Out().v[kLWords]);
}

namespace
{
constexpr int kFactBlock = 30; // (a kept piece's number, beside h2_list.cpp's and h2_card.cpp's)
} // namespace
// ---- the small parts' measures: each drawn by the pass that measures it (`draw` false: measured only)
// (the facts in one line: each piece its own small block, so a price that changes beside the credits sends itself. `c` null:
// measured only, each change as wide as it gets, so the panel round it holds still whichever row is in hand)
float FactsRow(Painter& p, const WinSizes& z, const Window& w, float x, float mid, Ctx* c)
{
    const float high = z.nameLine, y = floorf(mid - high / 2);
    const float x0 = x;
    for (const WinStat& f : w.facts)
    {
        if (x > x0)
            x += 18 * z.u;
        auto say = [&](const WinText& t, int role, float px, float gap) {
            if (t.s.empty())
                return;
            const float wide = WinWidth(p, role, t.s, px), at = floorf(x);
            if (c)
            {
                Hash k;
                k.I(kFactBlock).I(static_cast<int64_t>(LookKey(z.k))).F(z.u).I(role).F(px).F(x - at).F(mid - y).S(t.s).I(t.tone).I(t.rgb);
                Kept(*c, k.h, ceilf(wide) + 1, high, at, y, {at - 4 * z.u, y - high, x + wide + 4 * z.u, y + 2 * high}, [&](Painter& q) { WinSay(q, z, role, x - at, mid - y, t, px, -1); });
            }
            x += wide + gap;
        };
        say(WinText{f.label, kToneQuiet}, kRoleMeterLabel, z.label, 7 * z.u);
        if (!f.was.empty()) // (what it was, then what it will be: no sum that reads as still owed; OW 2137, the critique's 6)
        {
            say(WinText{f.was, kToneQuiet}, kRoleMeterFigure, z.name, 6 * z.u);
            say(WinText{L">", kToneQuiet}, kRoleMeterFigure, z.name, 6 * z.u);
            say(f.value, kRoleMeterFigure, z.name, 0);
            continue;
        }
        const bool widest = !c && !f.widest.empty() && WinWidth(p, kRoleMeterFigure, f.widest, z.label) > WinWidth(p, kRoleMeterFigure, f.change.s, z.label);
        const WinText change = widest ? WinText{f.widest, f.change.tone} : f.change;
        say(f.value, kRoleMeterFigure, z.name, change.s.empty() ? 0 : 7 * z.u);
        say(change, kRoleMeterFigure, z.label, 0);
    }
    return x - x0;
}
// a list's cart line (WinList::cart, cartAct) between `x0` and `x1`: a rule over it, what the cart holds at the left (the window's
// words), "[Y] CHECKOUT" at the right, a button (CartButton)
// (`button`: where that starts, 0 none. Never under it: with no room for both the sum alone is said, how many stands on the rows' chips)
void CartRow(Painter& p, const WinSizes& z, const WinList& l, float x0, float x1, float mid, float button)
{
    WinRule(p, x0, x1, roundf(mid - z.nameLine / 2 - 4 * z.u), 0.3f);
    WinText said = l.cart;
    if (const size_t dot = said.s.rfind(L" \x00B7 "); button > 0 && dot != std::wstring::npos && x0 + WinWidth(p, kRoleMeterFigure, said.s, z.name) + z.gap > button)
        said.s.erase(0, dot + 3);
    WinSay(p, z, kRoleMeterFigure, x0, mid, said, z.name, -1);
}
// its CHECKOUT, a button as the card's verb is, ending at `x1`: where it stands (what a click presses); `lit` (PointedAt) and
// `draw`: drawn too, as a block of its own (the pointer on it makes no other word again). An empty cart's word is quiet and
// presses nothing (h2_dockhand.h Step: a checkout with nothing picked is not asked), so it is no button
Box4 CartButton(Ctx& c, const WinSizes& z, const WinList& l, float x1, float mid, const Box4& cut, int lit, bool draw)
{
    const bool button = l.cart.tone != kToneQuiet; // (no button, no key: the key would press nothing)
    const float u = z.u, word = WinWidth(c.p, kRolePanelTitle, l.cartAct.word, z.act), key = button ? WinKey(c.p, c.in, c.m, l.cartAct.key, 0, 0, false) : 0;
    const float pad = roundf(8 * u), gap = key > 0 ? key + roundf(7 * u) : 0, bw = roundf(pad + gap + word + pad), nl = roundf(z.nameLine);
    const Box4 b{roundf(x1 - bw), roundf(mid - nl / 2), roundf(x1), roundf(mid - nl / 2) + nl};
    if (draw)
    {
        lit = button ? lit : 0;
        Hash k;
        k.I(9).I(static_cast<int64_t>(LookKey(z.k))).F(u).F(bw).F(nl).F(key).S(l.cartAct.word).Fact(l.cartAct.key.glyph).Fact(l.cartAct.key.key).I(button ? 1 : 0).I(lit);
        Kept(c, k.h, bw, nl, b.x0, b.y0, cut, [&](Painter& q) {
            const float midY = button ? VerbPlate(q, z, bw, nl, lit, b.x0, b.y0) : nl / 2;
            if (key > 0)
                WinKey(q, c.in, c.m, l.cartAct.key, pad, midY, true);
            WinSay(q, z, kRolePanelTitle, pad + gap, midY,WinText{l.cartAct.word, button ? kToneWord : kToneQuiet}, z.act, -1);
        });
    }
    return button ? Box4{b.x0, b.y0 + 1, b.x1, b.y1 - 1} : Box4{};
}
// a window's acts as a strip of plates across `in` (a kPaneActs pane's clear room), each as wide, in their
// order: its button's glyph and its word in the middle of a button plate (the card's verb's and CHECKOUT's, ButtonPlate), the word
// cut hard where the plate is short; `lit` of each PointedAt. Where each stands: what a click presses (kPartAct, its index)
// (a plate's height: its glyph and its word, clear of its rim; between two; the width at which no word of them is cut)
static float PlateHigh(Painter& p, const WinSizes& z) { return std::max(p.SignH(), z.nameLine) + 2 * z.gap; }
float ActsGap(const WinSizes& z) { return roundf(z.inset); }
namespace
{
float ActPad(const WinSizes& z) { return roundf(8 * z.u); }
// a plate's button, and the second that does the same beside it (WinAct::also): how wide, drawn from `x` where `draw`
float PlateKey(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const WinAct& a, float x, float mid, bool draw)
{
    const float one = WinKey(p, in, m, a.key, x, mid, draw), gap = one > 0 ? roundf(4 * z.u) : 0;
    const float two = a.also.glyph.Has() || a.also.key.Has() ? WinKey(p, in, m, a.also, x + one + gap, mid, draw) : 0;
    return two > 0 ? one + gap + two : one;
}
} // namespace
float ActsWide(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w)
{
    float most = 0, all = 0;
    if (Asks(w)) // (a question's signs go from answer to answer with the hand: each plate has room for all of them, so the box keeps its size)
        for (const WinAct& a : w.acts)
            if (const float key = PlateKey(p, in, m, z, a, 0, 0, false); key > 0)
                all += (all > 0 ? roundf(4 * z.u) : 0) + key;
    for (const WinAct& a : w.acts)
    {
        const float key = std::max(all, PlateKey(p, in, m, z, a, 0, 0, false));
        most = std::max(most, ceilf((key > 0 ? key + roundf(7 * z.u) : 0) + WinWidth(p, kRolePanelTitle, a.word, z.act)) + 1 + 2 * ActPad(z));
    }
    return most;
}
// (the one rule of every row of plates, a page's pane and a question's box: a plate is as wide as the widest of its words, so none cuts its
// own; those that do not stand beside each other go on in a second row, as even as they go)
size_t ActsPer(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float wide)
{
    const size_t n = w.acts.size();
    if (n < 2 || !(wide > 0))
        return std::max<size_t>(1, n);
    const float gap = ActsGap(z), most = ActsWide(p, in, m, z, w);
    const size_t fit = std::clamp<size_t>(static_cast<size_t>(std::max(0.0f, (wide + gap + 0.5f) / (most + gap))), 1, n), rows = (n + fit - 1) / fit;
    return (n + rows - 1) / rows;
}
float ActsHigh(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float wide)
{
    const size_t per = ActsPer(p, in, m, z, w, wide), rows = std::max<size_t>(1, (w.acts.size() + per - 1) / per);
    return static_cast<float>(rows) * (PlateHigh(p, z) + ActsGap(z)) - ActsGap(z);
}
std::vector<Box4> ActsPlates(Ctx& c, const WinSizes& z, const Window& w, const Box4& in, const Box4& cut, int own)
{
    std::vector<Box4> at;
    const size_t n = w.acts.size();
    if (!n || !(in.x1 > in.x0 && in.y1 > in.y0))
        return at;
    // (the room was made for so many of them before its edges went onto whole pixels: where that pixel would turn the count, its height says which it was)
    const auto off = [&](float wide) { return std::abs(ActsHigh(c.p, c.in, c.m, z, w, wide) - (in.y1 - in.y0)); };
    float made = in.x1 - in.x0;
    for (const float by : {-1.0f, 1.0f})
        if (off(in.x1 - in.x0 + by) < off(made))
            made = in.x1 - in.x0 + by;
    const size_t per = ActsPer(c.p, c.in, c.m, z, w, made);
    const float u = z.u, gap = ActsGap(z), pad = ActPad(z), rows = static_cast<float>((n + per - 1) / per);
    const float h = roundf((in.y1 - in.y0 - gap * (rows - 1)) / rows);
    const float pw = floorf((in.x1 - in.x0 - gap * static_cast<float>(per - 1)) / static_cast<float>(per));
    for (size_t i = 0; i < n; ++i)
    {
        const WinAct& a = w.acts[i];
        const float x0 = roundf(in.x0 + static_cast<float>(i % per) * (pw + gap)), y0 = roundf(in.y0 + static_cast<float>(i / per) * (h + gap));
        const Box4 b{x0, y0, x0 + pw, y0 + h};
        const int lit = PointedAt(w, {own, kPartAct, 0, static_cast<int>(i)});
        const float key = PlateKey(c.p, c.in, c.m, z, a, 0, 0, false), kg = key > 0 ? key + roundf(7 * u) : 0;
        const std::wstring word = WinFit(c.p, kRolePanelTitle, a.word, z.act, std::max(0.0f, pw - 2 * pad - kg));
        const float x = roundf((pw - kg - WinWidth(c.p, kRolePanelTitle, word, z.act)) / 2);
        Hash k;
        k.I(43).I(static_cast<int64_t>(LookKey(z.k))).F(u).F(pw).F(h).F(key).S(word).Fact(a.key.glyph).Fact(a.key.key).Fact(a.also.glyph).Fact(a.also.key).I(lit);
        Kept(c, k.h, pw, h, b.x0, b.y0, cut, [&](Painter& q) {
            const float midY = VerbPlate(q, z, pw, h, lit, b.x0, b.y0);
            if (key > 0)
                (void)PlateKey(q, c.in, c.m, z, a, x, midY, true);
            WinSay(q, z, kRolePanelTitle, x + kg, midY,WinText{word, kToneWord}, z.act, -1);
        });
        at.push_back({b.x0, b.y0 + 1, b.x1, b.y1 - 1});
    }
    return at;
}
// the prompt line: "HOLD [A] BUY" (OW: the word before the button), each apart from the next. `W` the screen's width: where all of them
// have no room across it the spare ones (WinAct::spare) are left out, each an empty box; one about the row in hand (WinAct::ofRow) has an empty one too
float ActsRow(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float x, float mid, bool draw, std::vector<Box4>* boxes, bool all)
{
    const float x0 = x;
    all = all || std::none_of(w.acts.begin(), w.acts.end(), [](const WinAct& a) { return a.spare; }) ||
          ActsRow(p, in, m, z, w, W, 0, 0, false, nullptr, true) <= W - 2 * z.edge;
    for (const WinAct& a : w.acts)
    {
        if (a.spare && !all)
        {
            if (boxes)
                boxes->push_back({});
            continue;
        }
        if (x > x0)
            x += 22 * z.u;
        const float from = x;
        // (no plate of its own: a prompt is a button's sign already - the maintainer, 21 Dec 2026: "Actual button prompt hit themselves
        // don't need extra plating because they, themselves, are button prompts")
        if (a.hold) // (the one hold mark HUD-wide: h2_lb.h)
        {
            const float w2 = LbHoldW(p), ch = p.SignH();
            if (draw)
                LbHoldMark(p, x + w2, mid - ch / 2, WinKey(p, in, m, a.key, 0, 0, false), ch, w2);
            x += w2;
        }
        if (const float k = PlateKey(p, in, m, z, a, x, mid, draw); k > 0) // (its second beside it: the shoulders' LB and RB)
            x += k + 7 * z.u;
        x += draw ? WinSay(p, z, kRolePanelTitle, x, mid, WinText{a.word, kToneWord}, z.act, -1) : WinWidth(p, kRolePanelTitle, a.word, z.act);
        if (boxes)
            boxes->push_back(a.ofRow ? Box4() : Box4{from - 6 * z.u, mid - z.row / 4, x + 6 * z.u, mid + z.row / 4});
    }
    return x - x0;
}
} // namespace h2
