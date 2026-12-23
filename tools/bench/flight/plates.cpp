// The lists' plates read back from the picture (plates.h).
#include "plates.h"

#include "../../../modules/hud/src/h2/h2_window.h"
#include "../../../modules/hud/src/h2/h2_winkit.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace flight
{
namespace
{
constexpr float kSame = 1.12f; // (two pixels closer than this are one surface)

// one column read from the border outward: the gap's rows on this side, the edge's after them, the ground's clear rows after that
struct Side
{
    int gap = 0, edge = 0, clear = 0;
    float edgeK = 0, groundK = 0, ownK = 0;
    uint32_t ground = 0, edgeRgb = 0;
};
// how far two colours stand apart, a share of black to white
float ApartOf(uint32_t a, uint32_t b)
{
    float sum = 0;
    for (const int s : {16, 8, 0})
        if (const float d = (static_cast<float>(a >> s & 0xFF) - static_cast<float>(b >> s & 0xFF)) / 255; true)
            sum += d * d;
    return sqrtf(sum / 3);
}
float LightOf(uint32_t c) { return h2::WinContrast(c, 0); }
// `x0` to `x1`: the columns read; `flat`: how light the plate's own ground is (FlatOf); `own`: how light it is in its middle, where the
// edge's glow has ended (OwnOf)
Side ReadSide(const std::vector<uint32_t>& px, int W, int H, int x, int x0, int x1, int from, int dir, int reach, float flat, float own)
{
    Side s;
    const auto of = [&](int i, int c) { return px[static_cast<size_t>(std::min(H - 1, std::max(0, from + dir * i))) * static_cast<size_t>(W) + static_cast<size_t>(c)]; };
    const auto at = [&](int i) { return of(i, x); };
    const uint32_t dark = at(0);
    int i = 0;
    while (i < reach && h2::WinContrast(at(i), dark) < kSame)
        ++i;
    s.gap = i;
    if (i >= reach)
        return s;
    const uint32_t edge = at(i);
    s.edgeK = h2::WinContrast(edge, dark), s.edgeRgb = edge;
    while (i < reach && h2::WinContrast(at(i), edge) < kSame)
        ++i, ++s.edge;
    if (i >= reach)
        return s;
    s.ground = at(i), s.groundK = h2::WinContrast(s.ground, dark);
    const float lit = LightOf(edge);
    if (own <= 0) // (letters in every column: the row beside the edge)
        own = LightOf(s.ground);
    s.ownK = std::max(lit, own) / std::min(lit, own);
    if (LightOf(s.ground) > std::max(LightOf(at(i - 1)), flat) * kSame)
    {
        // (lighter than the edge and than the plate's own ground: the edge's glow, which lights the whole row alike, or a letter at once, lighter
        // than the columns beside it)
        int darker = 0;
        for (int c = x0; c < x1; ++c)
            darker += LightOf(of(i, c)) * kSame < LightOf(s.ground) ? 1 : 0;
        if (darker * 4 > x1 - x0)
            return s;
    }
    // (darker than a ground that bears light letters: a letter's soft shadow, no letter. On a light ground the dark is the letter)
    const bool lightInk = h2::WinContrast(0xFFFFFF, s.ground) >= h2::WinContrast(s.ground, 0);
    // (the edge's glow on the plate in hand makes its ground light there: it falls from row to row, never under the plate's own ground - what
    // is darker than that, or lighter than the row before it, is the letter)
    const auto falls = [&](int k) { return LightOf(at(k)) * kSame > flat && LightOf(at(k)) < LightOf(at(k - 1)) * kSame; };
    while (i < reach && (h2::WinContrast(at(i), s.ground) < kSame || (lightInk ? LightOf(at(i)) < LightOf(s.ground) : falls(i))))
        ++i, ++s.clear;
    return s;
}
// the middle of all the pixels on one side of the border, by their light: letters, the edge and its glow are the smaller part of them
float FlatOf(const std::vector<uint32_t>& px, int W, int H, int x0, int x1, int from, int dir, int reach)
{
    std::vector<float> all;
    for (int i = 0; i < reach; ++i)
        for (int x = x0; x < x1; ++x)
            all.push_back(LightOf(px[static_cast<size_t>(std::min(H - 1, std::max(0, from + dir * i))) * static_cast<size_t>(W) + static_cast<size_t>(x)]));
    if (all.empty())
        return 0;
    std::nth_element(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(all.size() / 2), all.end());
    return all[all.size() / 2];
}
// the colour most pixels of the plate's middle (the half of it away from both its edges; `reach`: half the plate) have where no letter stands:
// blocks of one surface, three rows high and wider than a letter's stem. Letters, their haze and their dark stroke fill more of a short row than its ground does, so no middle and no share of all its pixels
// finds it. 0: no such place
float OwnOf(const std::vector<uint32_t>& px, int W, int H, int x0, int x1, int from, int dir, int reach)
{
    const auto of = [&](int i, int x) { return px[static_cast<size_t>(std::min(H - 1, std::max(0, from + dir * i))) * static_cast<size_t>(W) + static_cast<size_t>(x)] & 0xFFFFFF; };
    std::map<uint32_t, int> seen;
    uint32_t own = 0;
    int most = 0;
    const int wide = std::max(3, reach / 4);
    for (int i = reach / 2; i + 3 <= reach * 3 / 2; ++i)
        for (int x = x0; x + wide <= x1; ++x)
        {
            float low = 1e9f, high = 0;
            for (int c = 0; c < 3 * wide && high < low * kSame; ++c)
                low = std::min(low, LightOf(of(i + c % 3, x + c / 3))), high = std::max(high, LightOf(of(i + c % 3, x + c / 3)));
            if (high < low * kSame)
                if (const int n = ++seen[of(i + 1, x)]; n > most)
                    most = n, own = of(i + 1, x);
        }
    return most ? LightOf(own) : 0;
}
} // namespace

PlatePair PlatesApart(const std::vector<uint32_t>& px, int W, int H, int x0, int x1, int y, int reach, int hand, int hollow)
{
    PlatePair o;
    o.gap = o.edge = o.clear = reach, o.edgeK = o.groundK = o.ownK = 1e9f;
    float handEdge = 1e9f;
    o.handHue = 1e9f;
    x0 = std::max(0, x0), x1 = std::min(W, x1);
    const float flatUp = FlatOf(px, W, H, x0, x1, y - 1, -1, reach), flatDown = FlatOf(px, W, H, x0, x1, y, 1, reach);
    const float ownUp = OwnOf(px, W, H, x0, x1, y - 1, -1, reach), ownDown = OwnOf(px, W, H, x0, x1, y, 1, reach);
    for (int x = x0; x < x1; ++x)
    {
        const Side up = ReadSide(px, W, H, x, x0, x1, y - 1, -1, reach, flatUp, ownUp), down = ReadSide(px, W, H, x, x0, x1, y, 1, reach, flatDown, ownDown);
        // (the border stands in the gap: both sides start on the same dark, else the two entries touch there)
        const uint32_t a = px[static_cast<size_t>(std::max(0, y - 1)) * static_cast<size_t>(W) + static_cast<size_t>(x)], b = px[static_cast<size_t>(std::min(H - 1, y)) * static_cast<size_t>(W) + static_cast<size_t>(x)];
        o.gap = std::min(o.gap, h2::WinContrast(a, b) < kSame ? up.gap + down.gap : 0);
        o.edge = std::min({o.edge, up.edge, down.edge}), o.clear = std::min({o.clear, up.clear, down.clear});
        o.edgeK = std::min({o.edgeK, up.edgeK, down.edgeK});
        if (!(hollow & 1))
            o.groundK = std::min(o.groundK, up.groundK), o.ownK = std::min(o.ownK, up.ownK);
        if (!(hollow & 2))
            o.groundK = std::min(o.groundK, down.groundK), o.ownK = std::min(o.ownK, down.ownK);
        if (hand >= 0)
            handEdge = std::min(handEdge, hand ? down.edgeK : up.edgeK), o.handHue = std::min(o.handHue, ApartOf(up.edgeRgb, down.edgeRgb));
    }
    // (their middles, where neither edge's light lies; an outline alone, or letters everywhere: no ground to compare)
    if (hand >= 0 && !hollow && ownUp > 0 && ownDown > 0)
        o.handGroundK = std::max(ownUp, ownDown) / std::min(ownUp, ownDown);
    char said[240] = "";
    if (o.gap < kPlateGap)
        snprintf(said, sizeof said, "%d clear rows between them, at least %d", o.gap, kPlateGap);
    else if (o.edge < 1 || o.edgeK < kPlateEdge)
        snprintf(said, sizeof said, "an edge %.2f : 1 to the gap, at least %.1f", o.edgeK, kPlateEdge);
    else if (o.groundK < kPlateGround)
        snprintf(said, sizeof said, "a ground %.2f : 1 to the gap, at least %.2f", o.groundK, kPlateGround);
    else if (o.ownK < kPlateOwn)
        snprintf(said, sizeof said, "an edge %.2f : 1 to its own ground, at least %.1f", o.ownK, kPlateOwn);
    else if (hand >= 0 && (handEdge < kPlateHandEdge || o.handHue < kPlateHandHue || o.handGroundK > kPlateHandGround))
        snprintf(said, sizeof said, "the one in hand's edge %.2f : 1, at least %.1f, its colour %.2f from its neighbour's, at least %.1f, its ground %.2f : 1 to its neighbour's, at most %.1f", handEdge,
                 kPlateHandEdge, o.handHue, kPlateHandHue, o.handGroundK, kPlateHandGround);
    else if (o.clear < kPlateClear)
        snprintf(said, sizeof said, "letters %d rows from the edge, at least %d", o.clear, kPlateClear);
    o.wrong = said;
    return o;
}

PlatePair GroundsApart(const std::vector<uint32_t>& px, int W, int H, int x0, int x1, int y, int reach, int hand, int hollow)
{
    PlatePair o;
    o.gap = reach, o.groundK = 1e9f;
    float handK = 1e9f;
    x0 = std::max(0, x0), x1 = std::min(W, x1);
    const auto at = [&](int x, int row) { return px[static_cast<size_t>(std::min(H - 1, std::max(0, row))) * static_cast<size_t>(W) + static_cast<size_t>(x)]; };
    const float own[2] = {OwnOf(px, W, H, x0, x1, y - 1, -1, reach), OwnOf(px, W, H, x0, x1, y, 1, reach)};
    for (int x = x0; x < x1; ++x)
    {
        const uint32_t dark = at(x, y);
        int gap = 0;
        for (int side = 0; side < 2; ++side) // (a hollow one's ground is the gap's black: its outline ends the gap)
        {
            int i = 0;
            while (i < reach && h2::WinContrast(at(x, side ? y + i : y - 1 - i), dark) < kSame)
                ++i;
            gap += i;
            if (hand == side) // (its edge, the lightest of the first rows past the gap: the neighbours have none)
            {
                float edge = 0;
                for (int e = i; e < std::min(reach, i + 3); ++e)
                    edge = std::max(edge, LightOf(at(x, side ? y + e : y - 1 - e)));
                handK = std::min(handK, own[side] > 0 ? edge / own[side] : 0.0f);
            }
            // (beside the one in hand its yellow light lies in the gap: the other's ground is judged against black, the gap's own colour)
            const float gapLight = hand < 0 || hand == side ? LightOf(dark) : 1.0f;
            if (!(hollow >> side & 1))
                o.groundK = std::min(o.groundK, own[side] > 0 ? std::max(own[side], gapLight) / std::min(own[side], gapLight) : 0.0f);
        }
        o.gap = std::min(o.gap, gap);
    }
    char said[240] = "";
    if (o.gap < kPlateGap)
        snprintf(said, sizeof said, "%d clear rows between them, at least %d", o.gap, kPlateGap);
    else if (o.groundK < kPlateDarkGround)
        snprintf(said, sizeof said, "a ground %.2f : 1 to the gap, at least %.2f", o.groundK, kPlateDarkGround);
    else if (handK < kPlateDarkHand)
        snprintf(said, sizeof said, "the one in hand's edge %.2f : 1 to its own ground, at least %.1f", handK, kPlateDarkHand);
    o.wrong = said;
    return o;
}

std::string PlatesOf(const h2::Frame& fr, const h2::Model& m, const std::vector<uint32_t>& white, int W, int H, std::string& problems)
{
    PlatePair least;
    least.gap = least.edge = least.clear = 1 << 20, least.edgeK = least.groundK = least.ownK = 1e9f;
    int pairs = 0;
    float row = 0;
    size_t from = 0; // (under a pop-up the page is darkened as a whole: its entries are not what is read)
    for (size_t i = 0; i < m.windows.size(); ++i)
        if (m.windows[i].top)
            from = i;
    for (const h2::ElementOut& e : fr.els)
        for (size_t i = 0; e.shown && i + 1 < e.hits.size(); ++i)
        {
            const h2::HitBox &a = e.hits[i], &b = e.hits[i + 1];
            const h2::WinHit ha = h2::WinHitOf(a.subject), hb = h2::WinHitOf(b.subject);
            if (a.kind != h2::ActionKind::Window || b.kind != h2::ActionKind::Window || ha.part != h2::kPartRow || hb.part != h2::kPartRow || ha.window != hb.window || ha.at != hb.at || hb.index != ha.index + 1)
                continue;
            const size_t w = static_cast<size_t>(ha.window);
            if (w < from || w >= m.windows.size() || static_cast<size_t>(ha.at) >= m.windows[w].lists.size())
                continue;
            const h2::WinList& l = m.windows[w].lists[static_cast<size_t>(ha.at)];
            if (static_cast<size_t>(hb.index) >= l.rows.size() || a.x0 != b.x0 || a.y1 != b.y0 || b.y1 - b.y0 < a.y1 - a.y0 - 1) // (cards side by side; a row cut by the list's foot)
                continue;
            if (h2::FieldOf(l.rows[static_cast<size_t>(ha.index)]) || h2::FieldOf(l.rows[static_cast<size_t>(hb.index)])) // (a form's field: its box is its plate, its name over it)
                continue;
            const auto hollow = [&](int r) { return (l.rows[static_cast<size_t>(r)].marks & (h2::kMarkEmpty | h2::kMarkPicked)) == h2::kMarkEmpty ? 1 : 0; };
            const int hand = l.resting ? -1 : ha.index == l.focus ? 0 : hb.index == l.focus ? 1 : -1;
            // (clear of the plate's cut corners and of its sides, and of the rows' pictures, at most as wide as a row is high: no letters)
            const float wide = a.x1 - a.x0, pic = l.rows[static_cast<size_t>(ha.index)].pic || l.rows[static_cast<size_t>(hb.index)].pic ? 1.25f * (a.y1 - a.y0) : 0;
            const int x0 = static_cast<int>(a.x0 + std::max(0.15f * wide, std::min(pic, 0.5f * wide))), x1 = static_cast<int>(a.x0 + 0.85f * wide);
            const PlatePair p = (m.given.dark > 0 ? GroundsApart : PlatesApart)(white, W, H, x0, x1, static_cast<int>(roundf(a.y1)), static_cast<int>((a.y1 - a.y0) / 2), hand, hollow(ha.index) | (hollow(hb.index) << 1));
            ++pairs, row = a.y1 - a.y0;
            least.gap = std::min(least.gap, p.gap), least.edge = std::min(least.edge, p.edge), least.clear = std::min(least.clear, p.clear);
            least.edgeK = std::min(least.edgeK, p.edgeK), least.groundK = std::min(least.groundK, p.groundK), least.ownK = std::min(least.ownK, p.ownK);
            if (!p.wrong.empty())
                problems += "entries not apart (" + m.windows[w].id + " " + l.id + " " + std::to_string(ha.index) + " and " + std::to_string(hb.index) + "): " + p.wrong + "; ";
        }
    if (!pairs)
        return "plates: no two entries one over the other\n";
    char buf[240];
    if (m.given.dark > 0)
    {
        snprintf(buf, sizeof buf, "plates: %d pairs of entries, Dark Mode's: gap %d px, ground %.2f : 1; a row %.0f px\n", pairs, least.gap, least.groundK > 1e8f ? 0.0f : least.groundK, row);
        return buf;
    }
    snprintf(buf, sizeof buf, "plates: %d pairs of entries, over white: gap %d px, edge %d px %.2f : 1, ground %.2f : 1, letters %d px from the edge; a row %.0f px; the edge to its own ground %.2f : 1\n",
             pairs, least.gap, least.edge, least.edgeK, least.groundK > 1e8f ? 0.0f : least.groundK, least.clear, row, least.ownK > 1e8f ? 0.0f : least.ownK);
    return buf;
}

std::string PlatesSelfTest()
{
    constexpr int W = 40, H = 60, kBorder = 30;
    struct Made
    {
        const char* what;
        int gap, edge, clear;
        uint32_t dark, rim, ground;
        bool apart;
        uint32_t ink = 0xFFFFFF;
        int shadow = 0; // (rows of a letter's soft shadow before it)
        uint32_t glow = 0; // (not 0: the edge's light on the ground beside it, gone seven rows in)
        int hand = -1;     // (1: the lower is in hand, its edge and its ground these)
        uint32_t handRim = 0, handGround = 0;
    };
    constexpr Made kMade[] = {
        {"two plates apart", 2, 1, 4, 0x07060F, 0x6863D6, 0x252254, true},
        {"two that touch", 0, 1, 4, 0x07060F, 0x6863D6, 0x252254, false},
        {"one row between", 1, 1, 4, 0x07060F, 0x6863D6, 0x252254, false},
        {"a room's light between", 4, 1, 4, 0x6A6A6A, 0x6863D6, 0x252254, false},
        {"no edge", 4, 1, 4, 0x07060F, 0x252254, 0x252254, false},
        {"no ground", 4, 1, 4, 0x07060F, 0x6863D6, 0x07060F, false},
        {"an edge near its ground", 4, 1, 4, 0x07060F, 0x5E59C4, 0x252254, false},
        {"an edge near its ground, under its glow", 4, 1, 4, 0x07060F, 0x5E59C4, 0x252254, false, 0xFFFFFF, 0, 0x5550B0},
        {"an edge near its ground, beside a letter's dark stroke", 4, 1, 4, 0x07060F, 0x5E59C4, 0x252254, false, 0xFFFFFF, 12},
        {"an edge clear of its ground, under its glow", 4, 1, 8, 0x07060F, 0x6863D6, 0x252254, true, 0xFFFFFF, 0, 0x5550B0},
        {"letters at the edge", 4, 1, 1, 0x07060F, 0x6863D6, 0x252254, false},
        {"a letter's shadow at the edge, the letter clear", 4, 1, 1, 0x07060F, 0x6863D6, 0x252254, true, 0xFFFFFF, 3},
        {"dark letters on a light plate", 4, 1, 4, 0x07060F, 0x5A55C8, 0xC8C6F0, true, 0x101018},
        {"dark letters at a light plate's edge", 4, 1, 1, 0x07060F, 0x5A55C8, 0xC8C6F0, false, 0x101018},
        {"one in hand, yellow round its neighbour's ground", 4, 1, 4, 0x07060F, 0x6863D6, 0x252254, true, 0xFFFFFF, 0, 0, 1, 0xF5D24A, 0x252254},
        {"one in hand with its neighbour's edge", 4, 1, 4, 0x07060F, 0x8A86F0, 0x252254, false, 0xFFFFFF, 0, 0, 1, 0x8A86F0, 0x252254},
        {"one in hand on a ground of its own", 4, 1, 4, 0x07060F, 0x6863D6, 0x252254, false, 0xFFFFFF, 0, 0, 1, 0xF5D24A, 0x5C4F1E},
        // (a yellow plate's colours: a light ground's glow and letters)
        {"the glow's slope on a yellow plate", 4, 1, 4, 0x07060F, 0xDFD497, 0x60521D, true, 0xFFFFFF, 0, 0xFBD94F},
        {"a dark letter in the glow at the edge", 4, 1, 1, 0x07060F, 0xDFD497, 0x60521D, false, 0x101018, 0, 0xFBD94F},
        {"a light letter in the glow at the edge", 4, 1, 1, 0x07060F, 0xDFD497, 0x60521D, false, 0xFFFFFF, 0, 0xFBD94F},
    };
    for (const Made& m : kMade)
    {
        std::vector<uint32_t> px(static_cast<size_t>(W) * H, m.ground);
        const int over = m.gap / 2, under = m.gap - over; // (rows from the border down, from it up)
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const int d = y >= kBorder ? y - kBorder - over : kBorder - 1 - y - under; // (into the plate)
                const bool hand = m.hand == (y >= kBorder ? 1 : 0);
                uint32_t& c = px[static_cast<size_t>(y) * W + static_cast<size_t>(x)];
                if (hand)
                    c = m.handGround;
                if (d < 0)
                    c = m.dark;
                else if (d < m.edge)
                    c = hand ? m.handRim : m.rim;
                else if (d >= m.edge + m.clear && d < m.edge + m.clear + m.shadow + 8 && x % 4 < 2)
                    c = d < m.edge + m.clear + m.shadow ? m.dark : m.ink;
                else if (m.glow && d < m.edge + 7)
                    c = h2::Mix(m.glow, m.ground, static_cast<float>(d - m.edge) / 7);
            }
        if (PlatesApart(px, W, H, 0, W, kBorder, 25, m.hand, 0).wrong.empty() != m.apart)
            return std::string("the plates' check (plates.cpp) takes ") + m.what + (m.apart ? " for none" : " for plates apart");
    }
    // (Dark Mode's: two grounds and the gap between them, the lower one in hand)
    struct Grounds
    {
        const char* what;
        uint32_t dark, upper, lower, edge; // (`edge`: the lower one's, a row)
        bool apart;
    };
    for (const Grounds& g : {Grounds{"two grounds on black", 0, 0x171747, 0x171747, 0x8C7C23, true}, Grounds{"a gap as light as the ground", 0x171747, 0x171747, 0x171747, 0x8C7C23, false},
                             Grounds{"a hand with no edge", 0, 0x171747, 0x171747, 0x171747, false}, Grounds{"a ground hardly off black", 0, 0x05050C, 0x171747, 0x8C7C23, false}})
    {
        std::vector<uint32_t> px(static_cast<size_t>(W) * H, g.dark);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W && (y < kBorder - 2 || y >= kBorder + 2); ++x)
                px[static_cast<size_t>(y) * W + static_cast<size_t>(x)] = y < kBorder ? g.upper : y == kBorder + 2 ? g.edge : g.lower;
        if (GroundsApart(px, W, H, 0, W, kBorder, 25, 1, 0).wrong.empty() != g.apart)
            return std::string("the plates' check of Dark Mode (plates.cpp) takes ") + g.what + (g.apart ? " for none" : " for plates apart");
    }
    return "";
}
} // namespace flight
