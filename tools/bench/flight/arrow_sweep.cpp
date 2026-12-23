// `flbench core --arrow-sweep <n> --frames-out <folder>` (studies.h): the check of the edge arrow's path, the only one until
// PlaceEdgeArrow has its unit test (docs\STOPGAPS.md, the 9 Dec row). The target's bearing turned 360 degrees clockwise from
// up in n frames (30 a second; a negative n: |n| frames counter-clockwise) through HUD 2's own rule and code (h2_edge.h
// PlaceEdgeArrow; the v9 copy that stood here was removed when the rule moved there, plan_050 unit 9), over the frame as
// drawn: the goal's rail dashed, a dial at the middle (its hand the bearing), a caption. `title`: the clip's title words' box;
// with the caption's line under it, a keep-out like any part (the arrow never runs over the clip's own words).
// The rule's numbers and the arrow's sizes are the travel look's (--travel; none given: the built-in ones, the game's too).
// Not covered: what the travel element decides before this rule (h2_travel.cpp MeasureTravel) - the top edge's place with the
// words under the chevrons, the blocked bottom, the shorter forms of the arrow: a target's bearing in a --timeline shows those.
// The report: the rule, the keep-outs, the footprints and rails, the gaps; per frame the goal, the arrow, its sizes, travel,
// edge distance, clearance and overlaps; the totals.
#include "studies.h"

#include "program.h"

#include "../../../modules/hud/src/h2/h2_edge.h"
#include "../../../modules/hud/src/h2/h2_kinds.h"
#include "../fldl_write.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace flight
{
namespace
{
// the anchor's distance from a rail (its nearest point: every segment walked): the sweep's own measure, never the game's
// (h2_edge.h EdgeArrowOut)
float RailNearest(const h2::EdgeRail& R, h2::P p, float& dist)
{
    float best = 1e30f, s = 0;
    const size_t N = R.pts.size();
    for (size_t i = 0; i < N; ++i)
    {
        const h2::P a = R.pts[i], c = R.pts[(i + 1) % N];
        const float ex = c.x - a.x, ey = c.y - a.y, l2 = ex * ex + ey * ey;
        const float t = l2 > 0 ? std::fmax(0.0f, std::fmin(1.0f, ((p.x - a.x) * ex + (p.y - a.y) * ey) / l2)) : 0;
        const float d = hypotf(a.x + ex * t - p.x, a.y + ey * t - p.y);
        if (d < best)
            best = d, s = R.cum[i] + t * (R.cum[i + 1] - R.cum[i]);
    }
    dist = best;
    return s;
}

void WriteSweepFrame(const h2::Lists& ls, const h2::Atlas& at, const std::vector<uint32_t>& base, int W, int H, const std::string& path, std::string& undone)
{
    Image im;
    im.W = W, im.H = H, im.px.resize(base.size() * 3);
    for (size_t i = 0; i < base.size(); ++i)
        im.px[i * 3] = ((base[i] >> 16) & 0xFF) / 255.0f, im.px[i * 3 + 1] = ((base[i] >> 8) & 0xFF) / 255.0f, im.px[i * 3 + 2] = (base[i] & 0xFF) / 255.0f;
    ExecuteLists(ls, at, im);
    std::vector<uint32_t> out(base.size());
    for (size_t i = 0; i < out.size(); ++i)
    {
        auto c8 = [&](int c) { return static_cast<uint32_t>(std::min(1.0f, std::max(0.0f, im.px[i * 3 + c])) * 255.0f + 0.5f); };
        out[i] = 0xFF000000u | c8(0) << 16 | c8(1) << 8 | c8(2);
    }
    if (!fldl::WriteFile(path, fldl::PngBytes(W, H, out, "flbench core arrow sweep (STAND-IN)")))
        undone += "cannot write " + path + "; ";
}
} // namespace
std::string EdgeArrowSweepFrames(const h2::TravelLook& look, int& placed, const h2::Frame& fr, const std::vector<uint32_t>& base, int W, int H, int n, const std::wstring& name,
                                 const std::wstring& range, bool hostile, const h2::FontSource& fonts, float u, float b, float captionY, Box title,
                                 const std::string& dir, std::string& undone)
{
    CreateDirectoryA(dir.c_str(), nullptr);
    const int turn = n < 0 ? -1 : 1; // (+1 clockwise)
    n = std::abs(n);
    const float Wf = static_cast<float>(W), Hf = static_cast<float>(H), dt = 1.0f / 30, k = Hf / 1080;
    const h2::EdgeArrowRule& rule = look.rule; // (HUD 2's own rule and code: h2_edge.h; this sweep draws it)
    const float in = std::fmax(rule.insetB * b, rule.marginU * k);
    h2::Atlas at0;
    h2::Lists ls0;
    h2::Painter p0(ls0, at0, fonts, fr.LookNow(), u, 17 * u, b);
    p0.SetScene(fr.SceneNow()); // (the frame's scene: its one base, its words' floor)
    { // (the title strip: the title's words and the caption's line, its widest form)
        const float cw = p0.Width(L"000 DEG   ON THE EDGE   LABEL SLIDING", 20 * u);
        title = {std::fmin(title.x0, Wf / 2 - cw / 2), std::fmin(title.y0, captionY), std::fmax(title.x1, Wf / 2 + cw / 2),
                 std::fmax(title.y1, captionY + p0.LineHeight(20 * u))};
    }
    // every shown element with a place of its own (the arch's disc a circle), as the game's arrow keeps clear of them (h2_frame.cpp
    // Place, ElementOut::others): one of the whole screen - the middle, the travel marks - is no outline, and left no place at all
    std::vector<h2::KeepOut> parts;
    auto box = [](float x0, float y0, float x1, float y1, const std::string& id) {
        h2::KeepOut o;
        o.x0 = x0, o.y0 = y0, o.x1 = x1, o.y1 = y1, o.id = id;
        return o;
    };
    for (const h2::ElementOut& e : fr.els)
        if (e.shown && e.row && e.row->home != h2::Home::Screen)
        {
            h2::KeepOut o = box(e.x0, e.y0, e.x1, e.y1, e.row->id);
            o.circle = e.circle, o.cx = e.cx, o.cy = e.cy, o.r = e.r;
            parts.push_back(o);
        }
    parts.push_back(box(title.x0, title.y0, title.x1, title.y1, "title"));
    h2::ArrowKit kit;
    kit.Set(u, look.chevrons, look.chevSize, look.chevStep);
    kit.lineW = std::max(2.5f / u, look.chevW), kit.fade = look.chevFade, kit.px = look.arrowPx * u, kit.rangeTier = look.arrowRangeTier;
    kit.meas = &p0, kit.name = h2::Upper(name), kit.range = range, kit.rangeRoom = L"99.9 km";
    const h2::EdgeArrowRails rails = h2::BuildEdgeArrowRails(rule, h2::EdgeFeet(kit), Wf, Hf, b, parts);
    std::string rep;
    char buf[560];
    snprintf(buf, sizeof buf,
             "arrow sweep: %d frames %s, u %.3f, ONE rule (PlaceEdgeArrow, v9, one form): insetB %.0f b, marginU %.0f u, gapH %.3f, cornerRadius %.0f px, seekPx %.0f px, "
             "glideSpeed %.0f px/s, labelFlipEase %.2f s, hysteresisPx %.0f, inOutSpeed %.0f px/s, inOutSlope %.2f (px at 1080); "
             "on the edge: within %.0f px of the screen edge\n",
             n, turn > 0 ? "clockwise" : "counter-clockwise", u, rule.insetB, rule.marginU, rule.gapH, rule.cornerRadius, rule.seekPx, rule.glideSpeed, rule.labelFlipEase,
             rule.hysteresisPx, rule.inOutSpeed, rule.inOutSlope, in + 3 * k);
    rep += buf;
    for (const h2::KeepOut& kp : parts)
    {
        if (kp.circle)
            snprintf(buf, sizeof buf, "keep-out %-10s circle %.0f,%.0f r %.0f\n", kp.id.c_str(), kp.cx, kp.cy, kp.r);
        else
            snprintf(buf, sizeof buf, "keep-out %-10s %.0f,%.0f-%.0f,%.0f\n", kp.id.c_str(), kp.x0, kp.y0, kp.x1, kp.y1);
        rep += buf;
    }
    for (int si = 0; si < 2; ++si)
    {
        const h2::EdgeBox& f = rails.foot[si];
        const h2::EdgeRail& R = rails.rail[si];
        int edgePts = 0;
        for (float pl : rails.place[si])
            edgePts += pl >= 0;
        snprintf(buf, sizeof buf, "label %s: footprint %.0f,%.0f-%.0f,%.0f; rail %s, %zu points (%d on the edge), %.0f px\n", si ? "right" : "left", f.x0, f.y0, f.x1,
                 f.y1, R.why.empty() ? "made" : R.why.c_str(), R.pts.size(), edgePts, R.len);
        rep += buf;
    }
    for (size_t g = 0; g < rails.gapPts.size(); ++g) // each gap: its label side, its span along the edge, as bearings
    {
        const std::vector<float>& pl = rails.place[rails.gapSide[g]];
        const float p0g = pl[rails.gapPts[g][0]];
        float lo = 0, hi = 0;
        for (int i : rails.gapPts[g])
            lo = std::fmin(lo, h2::EdgeFrom(pl[i], p0g, rails.L)), hi = std::fmax(hi, h2::EdgeFrom(pl[i], p0g, rails.L));
        snprintf(buf, sizeof buf, "gap %zu (label %s): %.0f px along the edge (bearings %.1f..%.1f deg), %zu points\n", g, rails.gapSide[g] ? "right" : "left", hi - lo,
                 h2::EdgeBearing(p0g + lo, Wf, Hf), h2::EdgeBearing(p0g + hi, Wf, Hf), rails.gapPts[g].size());
        rep += buf;
    }
    h2::EdgeArrowState st;
    int half = 0; // (the half of the screen held: BearingHalf)
    int onEdge = 0, hudOver = 0, titleOver = 0, offRail = 0, waited = 0, stall = 0, longestStall = 0, hugging = 0, failed = 0, sliding = 0;
    int onChevrons = 0, slides = 0, turnsBack = 0, slideDir = 0; // (the label on the chevrons' lines; slides begun; slides turned back)
    float maxTravel = 0, minClear = 1e9f, maxSeek = 0, minChevGap = 1e9f, lastLp = -1;
    for (int f = 0; f < n; ++f)
    {
        const float bearing = turn > 0 || f == 0 ? 360.0f * f / n : 360.0f - 360.0f * f / n;
        h2::Atlas at;
        h2::Lists ls;
        h2::Painter p(ls, at, fonts, fr.LookNow(), u, 17 * u, b);
        h2::Painter q(ls, at, fonts, h2::BaseLook(), u, 17 * u, b);
        p.SetScene(fr.SceneNow()), q.SetScene(fr.SceneNow());
        q.Into({0, 0, Wf, Hf});
        const float a = bearing * 3.14159265f / 180, dx = sinf(a), dy = -cosf(a);
        { // (the dial at the middle: 46 u, its hand along the target's direction)
            std::vector<h2::P> ring;
            for (int j = 0; j < 40; ++j)
                ring.push_back({Wf / 2 + 46 * u * cosf(j * 6.2831853f / 40), Hf / 2 + 46 * u * sinf(j * 6.2831853f / 40)});
            q.Ring(ring, 1.2f, h2::kFamIce, 0.35f);
            q.Line({{Wf / 2, Hf / 2}, {Wf / 2 + dx * 46 * u, Hf / 2 + dy * 46 * u}}, 2.0f, h2::kFamIce, 0.8f);
        }
        half = h2::BearingHalf(rule, bearing, Wf, Hf, half);
        const h2::EdgeArrowOut o = h2::PlaceEdgeArrow(rule, rails, kit, bearing, half, dt, Wf, Hf, parts, st);
        std::string line;
        if (!o.ok)
        {
            ++failed;
            snprintf(buf, sizeof buf, "frame %05d bearing %5.1f  NO PLACE: no arrow drawn", f, bearing);
            line = buf;
            snprintf(buf, sizeof buf, "%03.0f DEG   NO PLACE", bearing);
        }
        else
        {
            const h2::EdgeRail& R = rails.rail[o.side > 0 ? 1 : 0];
            float onRail = 0; // (the anchor's distance from its rail: the sweep's own measure, h2_edge.h EdgeArrowOut)
            RailNearest(R, st.at, onRail);
            for (float s = 0; s < R.len; s += 18 * k) // (the winner's rail: dashes 10 px, gaps 8 px)
            {
                std::vector<h2::P> dash;
                for (float t = 0; t <= 10 * k && s + t < R.len; t += 2.5f * k)
                    dash.push_back(h2::RailAt(R, s + t));
                if (dash.size() > 1)
                    q.Line(dash, 1.2f, h2::kFamIce, 0.30f);
            }
            h2::EdgeBox o2, lb;
            p.Into({st.at.x - 600 * k, st.at.y - 200 * k, st.at.x + 600 * k, st.at.y + 200 * k});
            h2::DrawEdgeArrow(p, kit, st.at, bearing, o.lp, o.sw, hostile ? h2::kFamHostile : h2::kFamFrame, hostile, o2, lb);
            const bool edge = o.edge <= in + 3 * k, slide = o.lp > 0.001f && o.lp < 0.999f;
            const float chevGap = h2::ChevronGap(kit, st.at, bearing, lb);
            sliding += slide, onChevrons += chevGap <= 0, minChevGap = std::fmin(minChevGap, chevGap);
            if (lastLp >= 0 && o.lp != lastLp) // (the slide's way: a change of way before the label is at rest is a turn back)
            {
                const int d = o.lp > lastLp ? 1 : -1;
                slides += lastLp <= 0 || lastLp >= 1, turnsBack += d == -slideDir && lastLp > 0 && lastLp < 1, slideDir = d;
            }
            lastLp = o.lp;
            onEdge += edge, offRail += onRail > 3 * k, hugging += o.gap < 0, waited += o.waited, maxTravel = std::fmax(maxTravel, o.travel);
            maxSeek = std::fmax(maxSeek, o.seek);
            stall = o.waited && o.travel < 0.5f && o.toGoal > 1 ? stall + 1 : 0, longestStall = std::max(longestStall, stall);
            std::string shares;
            bool hud = false;
            float clear = 1e9f;
            for (const h2::KeepOut& kp : parts)
            {
                if (kp.circle)
                    continue; // (the discs: by their shared area, below)
                const float ox = std::fmin(o2.x1, kp.x1) - std::fmax(o2.x0, kp.x0), oy = std::fmin(o2.y1, kp.y1) - std::fmax(o2.y0, kp.y0);
                if (ox > 0.5f && oy > 0.5f)
                    shares += " " + kp.id + " " + std::to_string(static_cast<long long>(ox * oy + 0.5f)), hud = hud || kp.id != "title";
                clear = std::fmin(clear, hypotf(std::fmax(0.0f, -ox), std::fmax(0.0f, -oy)));
            }
            for (const h2::ElementOut& e : fr.els)
                if (e.shown && e.row && e.circle)
                    if (const double sa = SharedArea(Box{o2.x0, o2.y0, o2.x1, o2.y1}, e); sa > 0)
                        shares += " " + std::string(e.row->id) + " " + std::to_string(static_cast<long long>(sa + 0.5)), hud = true;
            if (o2.x0 < -0.5f || o2.y0 < -0.5f || o2.x1 > Wf + 0.5f || o2.y1 > Hf + 0.5f)
                shares += " OFF-SCREEN", hud = true;
            hudOver += hud, titleOver += shares.find(" title ") != std::string::npos, minClear = std::fmin(minClear, clear);
            char goal[16];
            snprintf(goal, sizeof goal, o.gap >= 0 ? "gap %d" : "hug", o.gap);
            snprintf(buf, sizeof buf,
                     "frame %05d bearing %5.1f goal %s side %s seek %.0f at %.1f,%.1f onrail %.1f togoal %.0f travel %4.1f sizes chev 1.00 name %.1f range %.1f "
                     "swing %.3f way %s label %.1f,%.1f-%.1f,%.1f chevgap %.1f%s box %.0f,%.0f-%.0f,%.0f edge %.0f%s clear %.0f%s",
                     f, bearing, goal, o.side > 0 ? "right" : "left", o.seek, st.at.x, st.at.y, onRail, o.toGoal, o.travel, kit.name.empty() ? 0.0f : kit.px,
                     kit.range.empty() ? 0.0f : kit.px, o.lp, o.sw > 0 ? "below" : "above", lb.x0, lb.y0, lb.x1, lb.y1, chevGap, chevGap <= 0 ? " ON-CHEVRONS" : "",
                     o2.x0, o2.y0, o2.x1, o2.y1, o.edge, edge ? " ON-EDGE" : "", clear, o.waited ? " WAITED" : "");
            line = buf;
            line += shares.empty() ? "  clear" : "  OVERLAPS (px2):" + shares;
            snprintf(buf, sizeof buf, "%03.0f DEG   %s%s", bearing, edge ? "ON THE EDGE" : o.gap >= 0 ? "TO A GAP" : "HUGGING", slide ? "   LABEL SLIDING" : "");
        }
        if (!p.ok || !q.ok)
            line += "  (not drawn whole: " + (p.ok ? q.why : p.why) + ")";
        rep += line + "\n";
        q.Word(Wf / 2, captionY, std::wstring(buf, buf + strlen(buf)), 20 * u, "ma", 0.86f); // (ASCII)
        char nm[32];
        snprintf(nm, sizeof nm, "\\frame_%05d.png", f);
        WriteSweepFrame(ls, at, base, W, H, dir + nm, undone);
    }
    if (failed == n)
        undone += "--arrow-sweep: no frame has a place for the arrow; ";
    snprintf(buf, sizeof buf,
             "totals: %d frames, no place %d, on the screen edge (inset) %d, overlapping a HUD element %d, overlapping the title %d, hugging the outline %d, "
             "off the goal's rail (> 3 px) %d, waited %d (longest stall %d frames), max travel %.1f px a frame, label sliding %d frames, "
             "max seek %.0f px along the edge, least clearance %.0f px; label slides %d, turned back %d, on the chevrons' lines %d frames "
             "(least gap %.1f px)\n",
             n, failed, onEdge, hudOver, titleOver, hugging, offRail, waited, longestStall, maxTravel, sliding, maxSeek, minClear, slides, turnsBack,
             onChevrons, minChevGap);
    rep += buf;
    placed = n - failed;
    return rep;
}
} // namespace flight
