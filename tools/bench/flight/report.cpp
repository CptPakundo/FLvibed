// `flbench core`'s report lines on a frame as a whole (report.h).
#include "report.h"

#include "../../../modules/hud/src/h2/h2_hudlook.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace flight
{
std::string HudLine(const h2::Frame& fr, int W, int H)
{
    const h2::HudNow& hn = fr.HudNowOf();
    char buf[1024];
    std::string s;
    snprintf(buf, sizeof buf, "hudlook: frames wear %s; panel flash %.2f (the alarm red outlines' draw light), %s\n", h2::SitName(hn.sit), hn.panelHeat, hn.since >= 0 ? ("last hit " + std::to_string(hn.since).substr(0, 5) + " s ago").c_str() : "no hit");
    s += buf;
    int total = 0, boxes = 0;
    std::string per;
    std::vector<uint8_t> mask(static_cast<size_t>(W) * H, 0);
    double arch = 0;
    for (const h2::ElementOut& e : fr.els)
    {
        if (!e.shown || !e.ok || !e.row)
            continue;
        const int n = e.outlinesKept + e.outlinesWords;
        if (n)
            total += n, boxes += e.boxesKept, per += " " + std::string(e.row->id) + " " + std::to_string(n);
        const double a = (e.x1 - e.x0) * (e.y1 - e.y0);
        if (a > 0.9 * W * H)
            continue;
        if (!strcmp(e.row->id, "arch"))
        {
            arch = a / (static_cast<double>(W) * H);
            continue;
        }
        const int x0 = std::max(0, static_cast<int>(e.x0)), y0 = std::max(0, static_cast<int>(e.y0));
        const int x1 = std::min(W, static_cast<int>(ceilf(e.x1))), y1 = std::min(H, static_cast<int>(ceilf(e.y1)));
        const uint8_t bit = (e.boxesKept > 0 ? 3 : 1) | (e.row->fullW > 0 ? 4 : 0); // (1 drawn, 2 framed, 4 a panel of the share's limit)
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x)
                mask[static_cast<size_t>(y) * W + x] |= bit;
    }
    size_t on = 0, framed = 0, panels = 0;
    for (uint8_t b : mask)
        on += b & 1, framed += (b >> 1) & 1, panels += (b >> 2) & 1;
    const double sw = static_cast<double>(W) * H;
    // THE SHARE: what the panels cover AS DRAWN in this frame - his "Allow up to 25%" (docs\OWNER_WORDS.md, 5 Dec 06:39)
    snprintf(buf, sizeof buf,
             "hudlook: lit outlines %d, of them %d boxes (%s ); share of the screen: the panels' outlines drawn %.1f %% (card, list, weapons, "
             "pad: the 25 %% limit's measure, OW 5 Dec 06:39), the framed boxes' union %.1f %%, every drawn box's union %.1f %% (the arch "
             "apart: its box %.1f %%)\n",
             total, boxes, per.c_str(), 100.0 * panels / sw, 100.0 * framed / sw, 100.0 * on / sw, 100 * arch);
    return s + buf;
}
std::string PlanLine(const h2::Frame& fr)
{
    std::string s = "plan:";
    for (int L = 0; L < h2::kLayers; ++L)
    {
        int kept = 0, live = 0, host = 0;
        for (const h2::Draw& d : fr.plan)
            if (d.layer == L && !d.wash)
                (d.tex ? host : d.element < 0 ? live : kept)++;
        if (kept + live + host)
            s += std::string(" ") + h2::LayerName(L) + " " + std::to_string(kept) + (live ? "+live" : "") + (host ? "+host" : "");
    }
    for (const h2::Draw& d : fr.plan) // (the wash-out pass: its method, list and area, px, once a draw)
        if (d.wash)
        {
            static const char* const kName[] = {"off", "the fallback, a ceiling a channel", "to the navy over a copy of the scene"};
            const std::vector<h2::V>& src = fr.WashList();
            double px = 0;
            for (size_t i = d.first; i + 3 <= d.first + d.count && i + 3 <= src.size(); i += 3)
                px += 0.5 * fabs((src[i + 1].x - src[i].x) * (src[i + 2].y - src[i].y) - (src[i + 2].x - src[i].x) * (src[i + 1].y - src[i].y));
            char b[200];
            snprintf(b, sizeof b, "; wash-out pass: %s, %zu vertices, its area %.0f px", kName[h2::WashDrawn(fr.LookNow().wash)], src.size(), px);
            s += b;
        }
    return s + "\n";
}
std::string HouseTypeLine(const h2::Frame& fr, const h2::HouseSet* houses, const std::string& house, const h2::FontSource& fonts)
{
    const h2::HouseRow* hr = h2::HouseById(houses, house);
    if (!hr || hr->id.empty())
        return "";
    // (Atlas::TypeScale on an atlas of its own, the frame's not touched: the em px the painter asks and the capital H's inked
    // height in texels)
    h2::Atlas probe;
    const float k = probe.TypeScale(fonts, hr->type.c_str()), fl = h2::SmallestPx(fr.U());
    const auto capH = [](const h2::Atlas::Font* f) {
        return f && f->has['H'] && f->flat['H'].src >= 0 ? f->raster.glyphs[static_cast<size_t>(f->flat['H'].src)].g.h : 0;
    };
    const int pb = static_cast<int>(lroundf(fl)), ph = h2::TypeEm(fl, k); // (the painter's own: floor after house)
    const int base = capH(probe.FontAt(pb, 1, fonts, "", h2::kBody)), own = capH(probe.FontAt(ph, 1, fonts, hr->type.c_str(), h2::kBody));
    char buf[256];
    snprintf(buf, sizeof buf, "type scale: %s k %.3f; the smallest text: base %d px em (H %d px inked), %s %d px em (H %d px inked)\n", hr->id.c_str(), k, pb, base,
             hr->id.c_str(), ph, own);
    return buf;
}
} // namespace flight
