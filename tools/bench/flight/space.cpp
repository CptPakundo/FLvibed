// The screen space gate (space.h). A part's place is its outline as placed: its box, the arch its circle and the plate on its
// crown (h2_frame.h ElementOut); its light is no part of it. The subtitles' element has the whole screen for a box: their block
// is their words'. The other elements with the whole screen for a box (the crosshair's block, the travel marks, the threat
// sphere, the navigation line: marks at points of the world) are not measured: named on the line.
#include "space.h"
#include "../../../modules/hud/src/h2/h2_sphere.h" // (ScopeStands: the threat scope open, its own ceiling)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace flight
{
namespace
{
// a part's outline
struct Part
{
    const char* id;
    bool given; // another module's window, which stands where it stands (Home::Given: the pad's letter block): not the HUD's own share
    bool kept;  // nothing may stand over it, whatever else gives way
    bool circle = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float cx = 0, cy = 0, r = 0, over = 0, overW = 0;
    bool fixture = false; // a panel with a place of its own on the screen: none stands over another (Shut)
};
bool Covers(const Part& e, float x, float y)
{
    if (!e.circle)
        return x >= e.x0 && x < e.x1 && y >= e.y0 && y < e.y1;
    const float dx = x - e.cx, dy = y - e.cy;
    return dx * dx + dy * dy <= e.r * e.r || (e.over > 0 && fabsf(dx) <= e.overW && y >= e.cy - e.r - e.over && y < e.cy);
}
// the pixels of the screen it stands in
struct Px
{
    int x0, y0, x1, y1;
};
Px Within(const Part& e, int W, int H)
{
    const float wide = std::max(e.r, e.overW);
    const float x0 = e.circle ? e.cx - wide : e.x0, x1 = e.circle ? e.cx + wide : e.x1;
    const float y0 = e.circle ? e.cy - e.r - e.over : e.y0, y1 = e.circle ? static_cast<float>(H) : e.y1;
    const auto at = [](float v, int most) { return std::min(most, std::max(0, static_cast<int>(v))); };
    return {at(floorf(x0), W), at(floorf(y0), H), at(ceilf(x1), W), at(ceilf(y1), H)};
}
// a fixture's own outline, its open drawer left out: that comes and goes beside what stands there (h2_drawer.h SeatDrawer: tests\unit\padboxes_test.cpp)
Part Shut(Part p, const h2::ElementOut& e, int W)
{
    const float wide = std::max(e.drawer, e.seat.left);
    (e.x0 + e.x1 < W ? p.x1 : p.x0) += e.x0 + e.x1 < W ? -wide : wide;
    p.y0 += e.seat.rise;
    return p;
}
// the subtitles' block: their words from side to side, their lines from top to foot (the Subtitles module's, h2_model.h SubLine)
bool SubsBlock(const h2::ElementOut& e, const h2::Model& m, Part& p)
{
    bool any = false;
    const auto take = [&](float x0, float y0, float x1, float y1) {
        p.x0 = any ? std::min(p.x0, x0) : x0, p.y0 = any ? std::min(p.y0, y0) : y0;
        p.x1 = any ? std::max(p.x1, x1) : x1, p.y1 = any ? std::max(p.y1, y1) : y1;
        any = true;
    };
    for (const h2::V& v : e.kept.v[h2::kLWords])
        take(v.x, v.y, v.x, v.y);
    for (const h2::SubLine& l : m.subs.lines)
        if (any && l.top.Has() && l.bottom.Has())
            p.y0 = std::min(p.y0, l.top.v), p.y1 = std::max(p.y1, l.bottom.v);
    return any;
}
} // namespace

std::string WordsOf(const h2::Frame& fr, int W, int H, std::string& problems)
{
    std::vector<Part> outlines;
    for (const h2::ElementOut& e : fr.els)
    {
        if (!e.row || !e.shown || !e.ok || e.row->described)
            continue;
        Part p{e.row->id, false, false};
        if (e.row->home != h2::Home::Screen)
        {
            p.circle = e.circle, p.cx = e.cx, p.cy = e.cy, p.r = e.r, p.over = e.over, p.overW = e.overW;
            p.x0 = e.x0, p.y0 = e.y0, p.x1 = e.x1, p.y1 = e.y1, outlines.push_back(p);
            continue;
        }
        for (const h2::Framed& f : e.kept.frames)
            p.x0 = f.x0, p.y0 = f.y0, p.x1 = f.x1, p.y1 = f.y1, outlines.push_back(p);
    }
    size_t letters = 0;
    std::string wrong;
    const auto say = [&](const std::string& s) { // (once a kind of fault, not once a letter)
        if (wrong.find(s) == std::string::npos)
            wrong += (wrong.empty() ? "" : ", ") + s;
    };
    for (const h2::ElementOut& e : fr.els)
    {
        if (!e.row || e.row->kind != h2::kElTravel || !e.shown || !e.ok)
            continue;
        for (size_t s = 0; s < e.slotsUsed; ++s)
        {
            const std::vector<h2::V>& v = e.slots[s].Shown().v[h2::kLWords];
            for (size_t i = 0; i + 3 <= v.size(); i += 3)
            {
                const auto x = std::minmax({v[i].x, v[i + 1].x, v[i + 2].x}), y = std::minmax({v[i].y, v[i + 1].y, v[i + 2].y});
                ++letters;
                if (x.first < 0 || y.first < 0 || x.second > W || y.second > H)
                    say("off the screen");
                for (const Part& p : outlines)
                    for (int k = 0; k < 5; ++k) // (its corners and its middle: a letter is smaller than any outline)
                    {
                        const float px = k == 4 ? (x.first + x.second) / 2 : k & 1 ? x.second : x.first, py = k == 4 ? (y.first + y.second) / 2 : k & 2 ? y.second : y.first;
                        if (Covers(p, px, py))
                            say(std::string("on ") + p.id);
                    }
            }
        }
    }
    if (!wrong.empty())
        problems += "the words of the target or of a mark: " + wrong + "; ";
    return "the marks' words (" + std::to_string(letters / 2) + " letters): " + (wrong.empty() ? "whole on the screen, on no outline" : wrong) + "\n";
}

Space SpaceOf(const h2::Frame& fr, const h2::Model& m, int W, int H, std::string& problems)
{
    Space s;
    if (m.given.scene != h2::kSceneFlight || W <= 0 || H <= 0)
        return s;
    s.judged = true;
    const double screen = static_cast<double>(W) * H;
    std::vector<Part> parts, shut; // (as they stand, and with their drawers shut)
    std::string whole, each, others, crossed;
    for (const h2::ElementOut& e : fr.els)
    {
        if (!e.row || !e.shown || !e.ok)
            continue;
        const std::string id = e.row->id;
        Part p{e.row->id, e.row->home == h2::Home::Given, id == "subs" || id == "typing" || id == "letters" || id == "notice"};
        p.circle = e.circle, p.cx = e.cx, p.cy = e.cy, p.r = e.r, p.over = e.over, p.overW = e.overW;
        p.x0 = e.x0, p.y0 = e.y0, p.x1 = e.x1, p.y1 = e.y1;
        p.fixture = e.row->fixture;
        if (e.row->kind == h2::kElSubs ? SubsBlock(e, m, p) : e.circle || static_cast<double>(e.x1 - e.x0) * (e.y1 - e.y0) <= 0.9 * screen)
            parts.push_back(p), shut.push_back(p.fixture && !p.circle ? Shut(p, e, W) : p);
        else
            whole += " " + id;
    }
    std::vector<uint8_t> mask(static_cast<size_t>(W) * H, 0);
    size_t all = 0;
    char buf[300];
    for (const Part& e : parts)
    {
        const Px p = Within(e, W, H);
        size_t own = 0;
        for (int y = p.y0; y < p.y1; ++y)
            for (int x = p.x0; x < p.x1; ++x)
                if (Covers(e, x + 0.5f, y + 0.5f))
                {
                    ++own;
                    uint8_t& at = mask[static_cast<size_t>(y) * W + x];
                    if (!e.given)
                        all += at ? 0 : 1, at = 1;
                }
        snprintf(buf, sizeof buf, " %s %.1f", e.id, 100.0 * own / screen);
        (e.given ? others : each) += buf;
    }
    for (size_t i = 0; i < parts.size(); ++i)
        for (size_t j = i + 1; j < parts.size(); ++j)
        {
            const bool kept = parts[i].kept || parts[j].kept;
            if (!kept && !(parts[i].fixture && parts[j].fixture))
                continue;
            const Part &a = (kept ? parts : shut)[i], &b = (kept ? parts : shut)[j];
            const Px p = Within(a, W, H), q = Within(b, W, H);
            size_t both = 0;
            for (int y = std::max(p.y0, q.y0); y < std::min(p.y1, q.y1); ++y)
                for (int x = std::max(p.x0, q.x0); x < std::min(p.x1, q.x1); ++x)
                    both += Covers(a, x + 0.5f, y + 0.5f) && Covers(b, x + 0.5f, y + 0.5f) ? 1 : 0;
            if (!both)
                continue;
            snprintf(buf, sizeof buf, "%s%s over %s by %zu px", crossed.empty() ? "" : ", ", b.kept ? a.id : b.id, b.kept ? b.id : a.id, both);
            crossed += buf;
        }
    s.share = all / screen;
    float room[4] = {};
    bool open = false;
    for (const h2::ElementOut& e : fr.els)
        open = open || h2::ScopeStands(e, room);
    const bool lb = m.pad.on.Has() && m.pad.on.v && m.pad.shown.Has() && m.pad.shown.v, spoken = !m.edges.spoken.empty();
    s.state = lb ? open ? kLbScope : kLbHeld : spoken ? open ? kSpokenScope : kSpoken : open ? kScopeOpen : kAtRest;
    s.limit = Ceiling(s.state, m.given.hudSize, W, H);
    char of[160] = "";
    snprintf(of, sizeof of, "%s", kStateSaid[s.state]);
    if (open) // (its room, in the list's share)
        snprintf(of + strlen(of), sizeof of - strlen(of), " (the scope's room %.1f %%)", 100.0 * std::max(0.0f, room[2] - room[0]) * std::max(0.0f, room[3] - room[1]) / screen);
    snprintf(buf, sizeof buf, "screen space: %.1f %% of the screen (%zu px), at most %.1f %% at this HUD size%s; the parts, %%:", 100 * s.share, all, 100 * s.limit, of);
    s.line = buf + (each.empty() ? " none" : each) + (others.empty() ? "" : "; another module's beside it:" + others) +
             (whole.empty() ? "" : "; not measured, marks over the whole screen:" + whole) +
             "; over each other, the subtitles, the typing block or the notice: " + (crossed.empty() ? "nothing" : crossed) + "\n";
    if (s.share > s.limit)
    {
        snprintf(buf, sizeof buf, "the HUD covers %.1f %% of the screen%s, at most %.0f %% (its ceiling, the measure of 23 Dec 2026 rounded up, OW 2570: tools\\bench\\flight\\space.h kMostPc); ",
                 100 * s.share, kStateSaid[s.state], 100 * s.limit);
        problems += buf;
    }
    if (!crossed.empty())
        problems += "parts over each other: " + crossed + "; ";
    return s;
}
} // namespace flight
