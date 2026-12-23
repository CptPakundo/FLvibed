// modules\hud\src\h2\h2_paint.* (pure; HUD2CORE B2): HUD 2's new painter. A panel, a line, cells, marks, inks, chips and
// words make only finite vertices in whole triangles; a strip's texture coordinate is its distance across (a halo's far
// rim lies its reach from the edge); the atlas is content-keyed (the same profile, the same row; nothing new, no new
// version); digits are tabular; a font the source cannot make, or a point that is not a number, fails the painter with
// its reason; the card's panel stays inside the performance bar's kept budget (design.md section 4).
#include "../../modules/hud/src/h2/h2_elements.h" // (PanelSideAt)
#include "../../modules/hud/src/h2/h2_buttons.h"
#include "../../modules/hud/src/h2/h2_paint.h"
#include "../../modules/hud/src/h2/h2_plate.h" // (HandDraw)

#include "test.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace h2test
{
// a face of boxes: every glyph px / 2 wide and its ascent tall, advance px / 2 + 2 ('1' narrower: tabular digits matter)
// (h2_frame_test.cpp draws with it too)
bool BoxFace(void*, int px, render::Raster& r)
{
    r = render::Raster();
    r.metrics = true, r.ascent = px * 8 / 10, r.lineHeight = px * 12 / 10;
    r.texW = 1024;
    std::wstring chars;
    for (wchar_t c = 32; c < 127; ++c)
        chars += c;
    int x = 0, y = 0, rowH = 0;
    std::vector<render::RasterGlyph> gs;
    for (wchar_t c : chars)
    {
        render::RasterGlyph g{};
        g.c = c;
        const int w = c == L' ' ? 0 : c == L'1' ? px / 4 : px / 2, h = c == L' ' ? 0 : r.ascent;
        g.g.w = w, g.g.h = h, g.g.ox = 1, g.g.oy = r.lineHeight - r.ascent, g.g.advance = (c == L'1' ? px / 4 : px / 2) + 2;
        if (x + w + 2 > r.texW)
            x = 0, y += rowH + 2, rowH = 0;
        g.x = x, g.y = y;
        x += w + 2, rowH = std::max(rowH, h);
        gs.push_back(g);
    }
    r.texH = y + rowH + 2;
    r.coverage.assign(static_cast<size_t>(r.texW) * r.texH, 0);
    for (const render::RasterGlyph& g : gs)
        for (int yy = 0; yy < g.g.h; ++yy)
            for (int xx = 0; xx < g.g.w; ++xx)
                r.coverage[static_cast<size_t>(g.y + yy) * r.texW + g.x + xx] = 255;
    r.glyphs = gs;
    return px < 200; // (200 px and up: the source cannot)
}
} // namespace h2test

namespace
{
using h2test::BoxFace;

bool AllGood(const h2::Lists& l)
{
    for (int k = 0; k < h2::kLayers; ++k)
    {
        const auto& v = l.v[k];
        if (v.size() % 3)
        {
            printf("  %s: %zu vertices, not whole triangles\n", h2::LayerName(k), v.size());
            return false;
        }
        for (const h2::V& x : v)
            if (!std::isfinite(x.x) || !std::isfinite(x.y) || !std::isfinite(x.u) || !std::isfinite(x.v) || x.u < 0 || x.u > 1 || x.v < 0 ||
                x.v > 1 || x.rhw != 1)
            {
                printf("  %s: a vertex (%g, %g) uv (%g, %g)\n", h2::LayerName(k), x.x, x.y, x.u, x.v);
                return false;
            }
    }
    return true;
}
} // namespace

void Test_h2_paint()
{
    const h2::Look& look = h2::BaseLook();
    h2::FontSource src;
    src.raster = BoxFace;
    const float u = 1080.0f / 1080.0f * 25.92f / (17.0f * 1.0f); // (1920 x 1080: floor max(14, 0.024 H) / 17 x H / 1080)
    h2::Atlas atlas;
    h2::Lists out;
    h2::Painter p(out, atlas, src, look, u, 25.92f);

    // the card's panel (r10: ~670 x 215 px at 1080, its corners cut 14 u)
    h2::Element card{1210, 40, 1880, 255};
    p.Into(card);
    p.Panel(p.CutBox(card.x0, card.y0, card.x1, card.y1));
    CHECK(p.ok);
    CHECK(AllGood(out));
    const size_t panelV = out.Count();
    printf("  card panel: %zu vertices (dim %zu light %zu), %zu profiles, atlas %d rows\n", panelV, out.v[h2::kLDim].size(),
           out.v[h2::kLLight].size(), atlas.Profiles(), atlas.Height());
    CHECK(panelV > 100 && panelV < 6000); // (design.md: kept total <= 40,000 for five elements and the arch)
    // nothing but the body, the frame's dark and the raster's light: no cells, no words
    CHECK(out.v[h2::kLCells].empty() && out.v[h2::kLWords].empty());

    // content-keyed: the same panel again adds no profile and leaves the version as it is
    const size_t profiles = atlas.Profiles();
    const uint32_t version = atlas.Version();
    out.Clear();
    p.Panel(p.CutBox(card.x0, card.y0, card.x1, card.y1));
    CHECK(atlas.Profiles() == profiles && atlas.Version() == version && out.Count() == panelV);

    // a strip's texture coordinate is its distance across: a halo round a square, its rim's vertices at the reach
    {
        h2::Lists l;
        h2::Painter q(l, atlas, src, look, u, 25.92f);
        h2::Element e{100, 100, 200, 200};
        q.Into(e);
        q.Ink({{100, 100}, {200, 100}, {200, 200}, {100, 200}});
        CHECK(q.ok && AllGood(l));
        const std::vector<h2::V>& halo = l.v[h2::kLLight];
        CHECK(!halo.empty());
        float far = 0;
        for (const h2::V& v : halo)
        {
            const float d = std::max(std::max(100 - v.x, v.x - 200), std::max(100 - v.y, v.y - 200)); // (outside a square: the mitred ring)
            far = std::max(far, d);
        }
        CHECK(fabsf(far - 8 * u) < 0.01f); // (Halo's reach: 2 sigmas of 4 u)
        CHECK(!l.v[h2::kLInk].empty());
    }

    // a house's lit cell as an outline (CellRim): a flat dark body (one fill, the meter's own colour at the shade, no scan
    // rows) and one rim strip in place of the halo - no flare, no lit top edge; every vertex finite; out of the scope the
    // plain cell again
    {
        h2::Lists l;
        h2::Look still = look;
        still.glowK = 0; // (a cell's own light, CellLight, is the player's glow since f2ed058f5, OW 2366: none here, the cell's form alone)
        h2::Painter q(l, atlas, src, still, u, 25.92f);
        q.Into({800, 900, 1120, 1060});
        const std::vector<h2::P> cell = {{900, 950}, {930, 950}, {932, 975}, {902, 975}};
        std::vector<h2::V> plain, rimmed, again;
        q.CellOf({cell}, cell, h2::kFamShield, true, plain);
        h2::CellRim rim;
        rim.shadeIn = rim.shadeOut = 0.5f, rim.cx = 916, rim.cy = 2000, rim.rIn = 1025, rim.rOut = 1050;
        {
            h2::RimAs ra(q, &rim);
            q.CellOf({cell}, cell, h2::kFamShield, true, rimmed);
        }
        q.CellOf({cell}, cell, h2::kFamShield, true, again);
        CHECK(q.ok && !rimmed.empty() && rimmed.size() % 3 == 0);
        CHECK(rimmed.size() == 6 + 4 * 6 && plain.size() > rimmed.size() && again.size() == plain.size()); // (the fill's 2 triangles, a quad an edge)
        bool finite = true, body = true;
        for (const h2::V& v : rimmed)
            finite = finite && std::isfinite(v.x) && std::isfinite(v.y);
        const uint32_t shieldAt900 = look.fam[h2::kFamShield][0] & 0xFFFFFF; // (the element's gradient at its left end)
        auto halfOf = [](uint32_t c, uint32_t got) { // (each channel of `got` half of c's, within 1)
            bool ok = true;
            for (int sh = 0; sh <= 16; sh += 8)
                ok = ok && abs(static_cast<int>((got >> sh) & 0xFF) - static_cast<int>(((c >> sh) & 0xFF) * 0.5f + 0.5f)) <= 1;
            return ok;
        };
        for (size_t i = 0; i < 6; ++i) // (the body first: whole (bodyAlpha 1), its colour the meter's x the shade, 0.5 - no white)
            body = body && (rimmed[i].col >> 24) == 255 && halfOf(h2::Mix(shieldAt900, look.fam[h2::kFamShield][1], (rimmed[i].x - 800) / 320.0f), rimmed[i].col);
        CHECK(finite && body && (rimmed[0].col & 0xFFFFFF) != 0);
        // the dress row's own body colour and strength (personas_r4's: the lit cell's colour x the shade)
        {
            h2::CellRim own = rim;
            own.bodyRgb = 0x4673E4, own.bodyAlpha = 0.95f;
            std::vector<h2::V> dressed;
            {
                h2::RimAs ra(q, &own);
                q.CellOf({cell}, cell, h2::kFamShield, true, dressed);
            }
            bool tinted = dressed.size() == rimmed.size();
            for (size_t i = 0; i < 6 && tinted; ++i)
                tinted = abs(static_cast<int>(dressed[i].col >> 24) - 242) <= 1 && halfOf(0x4673E4, dressed[i].col);
            CHECK(tinted);
        }
        // two cells locked together share one hairline (CellShape::rimK): an edge left to the neighbour draws no rim -
        // the rim along the other three as one open run, a quad an edge
        std::vector<h2::V> shared;
        const std::vector<float> k = {1, 1, 1, 0};
        {
            h2::RimAs ra(q, &rim);
            q.CellOf({cell}, cell, h2::kFamShield, true, shared, 1, &k);
        }
        CHECK(q.ok && shared.size() == 6 + 3 * 6);
    }
    // the rolloff (Painter::Roll, OW 5 Dec 18:49): every glow's profile reaches exactly 0 at its reach - a lit cell's
    // halo, a line's glow, a soft box - and an open line's glow rounds its ends
    {
        h2::Atlas at2;
        h2::Lists l1;
        h2::Painter p1(l1, at2, src, look, u, 25.92f);
        p1.Into({0, 0, 400, 300});
        const std::vector<h2::P> cell = {{100, 100}, {140, 100}, {140, 125}, {100, 125}};
        std::vector<h2::V> c1;
        p1.Cell(cell, h2::kFamShield, true, c1);
        // (one profile, its light's: no flare any more, f2ed058f5; its row lit at its start, its last texel 0)
        const std::vector<uint32_t>& t1 = at2.Texels();
        const size_t row1 = static_cast<size_t>(at2.ProfileV(0) * static_cast<float>(at2.Height())) * h2::Atlas::kW;
        CHECK(p1.ok && at2.Profiles() == 1 && (t1[row1] >> 24) && !(t1[row1 + h2::Atlas::kProfileTexels - 1] >> 24));
        { // (a width measured once and kept: asked again no letter is looked up; another size is measured on its own)
            const auto word = [](h2::Painter& q, float px) { return q.Width(L"888.8km", px); };
            const float w = p1.WidthKept(1, 20, word);
            const auto seen = at2.lookups;
            CHECK(w > 0 && w == p1.Width(L"888.8km", 20) && at2.lookups > seen);
            const auto then = at2.lookups;
            CHECK(p1.WidthKept(1, 20, word) == w && at2.lookups == then && p1.WidthKept(1, 40, word) > w);
        }
        // (the line's glow runs past both its ends, its last light there 0)
        p1.Line({{50, 200}, {300, 200}}, 2, h2::kFamFrame, 1);
        float x0 = 1e9f, x1 = -1e9f;
        for (const h2::V& v : l1.v[h2::kLLight])
            x0 = std::min(x0, v.x), x1 = std::max(x1, v.x);
        CHECK(p1.ok && x0 < 50 - 2 && x1 > 300 + 2 && fabsf((50 - x0) - (x1 - 300)) < 0.01f);
        { // (a glint: a bar across at x 40, its trail back to x 10, its front to 46; the part's half-width 6, the fade (3u
          // here) centred on its edges: the sides 0 outside, both ends 0, the inner light falling from the bar to the trail's end)
            std::vector<h2::V> gl;
            p1.Glint({10, 50}, {40, 50}, {46, 50}, {0, 6}, h2::kFamShield, 0.8f, gl);
            int outer = 0, outerLit = 0, endLit = 0, bar = 0, barOff = 0, mid = 0, midOff = 0;
            for (const h2::V& v : gl)
            {
                const int al = static_cast<int>(v.col >> 24);
                const bool in = fabsf(v.y - 50) < 6.0f;
                outer += !in, outerLit += !in && al != 0;
                endLit += (fabsf(v.x - 10) < 0.01f || fabsf(v.x - 46) < 0.01f) && al != 0;
                if (in && fabsf(v.x - 40) < 0.01f) // (at the bar: 0.8 x 255)
                    ++bar, barOff += al < 203 || al > 204;
                if (in && fabsf(v.x - 25) < 0.01f) // (halfway down the trail: half of it)
                    ++mid, midOff += al < 101 || al > 103;
            }
            // (the trail in four pieces, the front in one: 15 quads; 3 outer vertices in each of the 10 side quads)
            CHECK(gl.size() == 90 && outer == 30 && outerLit == 0 && endLit == 0 && bar > 0 && barOff == 0 && mid > 0 && midOff == 0);
        }
    }

    // a panel's outline by where it stands (h2_elements.h PanelSideAt, Painter::Stand): the left edge's form, its reflection
    // about the box's middle at the right edge (its order reversed: the same winding), the generic form anywhere else
    {
        const float gap = 18; // (the edges' gap in px: the layout's, h2_elements.h EdgeGapPx; any value, the rule is the same)
        CHECK(h2::PanelSideAt(gap, 500, 1920, gap) == h2::kSideLeft && h2::PanelSideAt(0, 500, 1920, gap) == h2::kSideLeft);
        CHECK(h2::PanelSideAt(1500, 1920 - gap, 1920, gap) == h2::kSideRight);
        CHECK(h2::PanelSideAt(gap + 5, 500, 1920, gap) == h2::kSideGeneric && h2::PanelSideAt(gap, 1920 - gap, 1920, gap) == h2::kSideGeneric);
        const std::vector<h2::P> a = {{10, 0}, {40, 0}, {40, 20}, {0, 20}};
        const std::vector<h2::P> m = h2::MirrorX(a, 0, 40);
        CHECK(m.size() == 4 && m[0].x == 40 && m[0].y == 20 && m[3].x == 30 && m[3].y == 0);
        const std::vector<h2::P> back = h2::MirrorX(m, 0, 40);
        bool same = back.size() == a.size();
        for (size_t i = 0; same && i < a.size(); ++i)
            same = back[i].x == a[i].x && back[i].y == a[i].y;
        CHECK(same);
        h2::Lists l;
        h2::Painter base(l, atlas, src, look, u, 25.92f); // (the base's: PX4's cut box at the left edge, four cuts alike elsewhere)
        const std::vector<h2::P> alike = base.Outline(100, 100, 300, 200);
        base.Stand(h2::kSideLeft);
        const std::vector<h2::P> cut = base.CutBox(100, 100, 300, 200), cut2 = base.Outline(100, 100, 300, 200);
        bool baseSame = cut.size() == cut2.size() && alike.size() == 8;
        for (size_t i = 0; baseSame && i < cut.size(); ++i)
            baseSame = cut[i].x == cut2[i].x && cut[i].y == cut2[i].y;
        CHECK(baseSame);
        // the crown: pow 1 the arch, pow 2 highest at 0.71 of the width, both ends on the box; the tab where its share says, held
        // between the corners, in the middle unless said
        h2::OutlineForm arch, crown, tab;
        arch.topCurve = h2::kCurveArch, crown.topCurve = h2::kCurveCrown, arch.topAmp = crown.topAmp = 20, arch.topN = crown.topN = 99, crown.topPow = 1;
        const std::vector<h2::P> oa = h2::OutlineOf(arch, 100, 100, 300, 200, 1), oc = h2::OutlineOf(crown, 100, 100, 300, 200, 1);
        bool arched = oa.size() == oc.size() && oa.size() == 103;
        for (size_t i = 0; arched && i < oa.size(); ++i)
            arched = fabsf(oa[i].x - oc[i].x) < 1e-3f && fabsf(oa[i].y - oc[i].y) < 1e-3f;
        crown.topPow = 2;
        h2::P top = {0, 200};
        const std::vector<h2::P> o2 = h2::OutlineOf(crown, 100, 100, 300, 200, 1);
        for (const h2::P& pt : o2)
            top = pt.y < top.y ? pt : top;
        CHECK(arched && fabsf(top.x - 241.4f) < 2.1f && fabsf(top.y - 80) < 0.1f && fabsf(o2[0].y - 100) < 1e-3f && fabsf(o2[100].y - 100) < 1e-3f);
        tab.tabHalf = 0.1f, tab.tabRise = 10;
        auto tabLeft = [&](float at) { return tab.tabAt = at, h2::OutlineOf(tab, 100, 100, 300, 200, 1)[1].x; };
        CHECK(tab.tabAt == 0.5f && fabsf(tabLeft(0.5f) - 170) < 1e-3f && fabsf(tabLeft(0.2f) - 110) < 1e-3f && fabsf(tabLeft(0) - 100) < 1e-3f);
        std::string part;
        CHECK(h2::Symmetric(h2::BaseForm().generic, part) && !h2::Symmetric(h2::BaseForm().left, part) && part == "its outline");
        h2::Look lk = look;
        h2::HouseForm hf;
        hf.left.panel.c[0].kind = h2::kCornerCut, hf.left.panel.c[0].dx = 20, hf.left.panel.c[0].dy = 10; // (the top-left cut alone: asymmetric)
        hf.left.panel.sideOut = 4, hf.left.panel.sideHalf = 10;
        lk.form = &hf, hf.left.reach[0] = 5, hf.left.reach[2] = 1;
        h2::Painter left(l, atlas, src, lk, u, 25.92f), right(l, atlas, src, lk, u, 25.92f), any(l, atlas, src, lk, u, 25.92f);
        left.Stand(h2::kSideLeft), right.Stand(h2::kSideRight);
        CHECK(any.Side() == h2::kSideGeneric && any.Outline(100, 100, 300, 200).size() == 4 && any.Reach(0) == 0);
        CHECK(right.With(l).Side() == h2::kSideRight);
        CHECK(fabsf(left.Reach(0) - 5 * u) < 1e-4f && fabsf(right.Reach(0) - 1 * u) < 1e-4f && fabsf(right.Reach(2) - 5 * u) < 1e-4f);
        const std::vector<h2::P> ol = h2::OutlineOf(hf.left.panel, 100, 100, 300, 200, u), mr = right.Outline(100, 100, 300, 200);
        const std::vector<h2::P> want = h2::MirrorX(ol, 100, 300);
        bool mirrored = mr.size() == want.size() && mr.size() >= 4, cutRight = false;
        for (size_t i = 0; mirrored && i < mr.size(); ++i)
            mirrored = mr[i].x == want[i].x && mr[i].y == want[i].y;
        for (const h2::P& pt : mr) // (the cut now at the top-right: a point on the top edge 20 u left of the right side)
            cutRight = cutRight || (fabsf(pt.y - 100) < 1e-3f && fabsf(pt.x - (300 - 20 * u)) < 1e-3f);
        CHECK(mirrored && cutRight);
        // a key chip is the controller's button in every house, never mirrored (OW 5 Dec 18:49): its dark body the same
        // points on the base, a house's left and a house's right element, whatever the house's chip outline
        hf.chip.c[0].kind = h2::kCornerRound, hf.chip.c[0].dx = 6;
        h2::Lists lb, ll, lr;
        h2::Painter cb(lb, atlas, src, look, u, 25.92f), cl(ll, atlas, src, lk, u, 25.92f), cr(lr, atlas, src, lk, u, 25.92f);
        cl.Stand(h2::kSideLeft), cr.Stand(h2::kSideRight);
        cb.Chip(100, 100, L"RB", h2::kFamKeyGrey), cl.Chip(100, 100, L"RB", h2::kFamKeyGrey), cr.Chip(100, 100, L"RB", h2::kFamKeyGrey);
        const std::vector<h2::V>&db = lb.v[h2::kLDim], &dl = ll.v[h2::kLDim], &dr = lr.v[h2::kLDim];
        bool chipSame = !db.empty() && db.size() == dl.size() && db.size() == dr.size();
        for (size_t i = 0; chipSame && i < db.size(); ++i)
            chipSame = db[i].x == dl[i].x && db[i].y == dl[i].y && db[i].x == dr[i].x && db[i].y == dr[i].y;
        CHECK(chipSame);
    }

    // cells: lit into the list asked, hollow fainter and smaller; a mark; a line
    {
        h2::Lists l;
        h2::Painter q(l, atlas, src, look, u, 25.92f);
        q.Into({800, 900, 1120, 1060});
        std::vector<h2::V> range;
        const std::vector<h2::P> cell = {{900, 950}, {912, 950}, {914, 970}, {902, 970}};
        q.Cell(cell, h2::kFamShield, true, range);
        q.Cell(cell, h2::kFamShield, false, l.v[h2::kLLight]);
        q.CellBed(cell);
        q.Mark(950, 960, 8);
        q.Mark(980, 960, 8, true);
        q.Line({{800, 1000}, {1100, 1000}}, 1.2f, h2::kFamFrame, 0.8f);
        q.InkLine({{800, 1010}, {900, 1010}}, 1.5f);
        CHECK(q.ok && AllGood(l));
        CHECK(!range.empty() && range.size() % 3 == 0 && range.size() < 400);
        printf("  lit cell %zu, hollow cell + line %zu vertices\n", range.size(), l.v[h2::kLLight].size());
    }

    // words: tabular digits, the anchors, the chips, a status, the fit
    {
        h2::Lists l;
        h2::Painter q(l, atlas, src, look, u, 25.92f);
        q.Into(card);
        CHECK(q.Width(L"111", 26) == q.Width(L"888", 26));
        CHECK(q.Width(L"I", 10) == q.Width(L"I", 25.92f)); // (never under the floor)
        const float w = q.Word(1500, 100, L"LEINENBACH", 26, "ra");
        CHECK(w > 0 && w == q.Width(L"LEINENBACH", 26));
        float right = 0;
        for (const h2::V& v : l.v[h2::kLWords])
            right = std::max(right, v.x);
        CHECK(right <= 1500 + 5); // (anchored right: nothing past its x but the glyph's pad: the stroke's 3 px + 1)
        CHECK(l.v[h2::kLWords].size() == 10 * 6 && l.v[h2::kLStroke].size() == 10 * 6 && !l.v[h2::kLGlow].empty());
        q.Word(1300, 200, L"dark", 26, "lm", 1, 1);
        CHECK(l.v[h2::kLStroke].size() == 10 * 6); // (a dark word: no stroke)
        CHECK(q.Chip(1300, 220, L"RT", h2::kFamKeyGrey) > 0 && q.Chip(1360, 220, L"A", h2::kFamOwn1) > 0);
        // A BUTTON'S SIGN stands at the frame's one height, whatever unit and least its painter has (core\\game\\signsize.h): a keycap, a pad button, the
        // yellow digit; its label is the size of its letters, and what only looks like one is not counted
        for (const float at : {signsize::Of(0), signsize::Of(1), signsize::Of(2)})
            for (const float unit : {0.6f, 1.0f, 1.7f})
            {
                h2::Lists ls;
                h2::Painter s(ls, atlas, src, look, unit, 17 * unit);
                h2::SceneType scene;
                scene.sign = at;
                s.SetScene(scene);
                const float was = s.SetLeast(40);
                h2::ButtonFace face;
                h2::Fact<int> xbox;
                xbox.Set(0);
                CHECK(h2::PadFace(h2::buttons::kRB, xbox, face) && s.SignH() == at && fabsf(s.LabelPx() * h2::Painter::kChipOverLetters - at) < 1e-3f && fabsf(17 * s.GroupU() - s.LabelPx()) < 1e-3f);
                s.OwnFace(0, 0, face, 9, true);
                CHECK(s.signs.hi == 0);
                s.Chip(10, 10, L"F5", h2::kFamKeyGrey), s.With(ls).Face(60, 10, face), s.GroupMark(132, 24, 1, true);
                CHECK(s.signs.lo == at && s.signs.hi == at);
                s.SetLeast(was);
            }
        CHECK(q.GroupW() > 0 && q.Status(1500, 220, L"KILL", 26, true) > 0);
        const std::wstring fit = q.Fit(L"Dustin Leinenbach", 26, 120);
        CHECK(q.Width(fit, 26) <= 120 && fit.size() >= 3 && fit.substr(fit.size() - 3) == L"...");
        CHECK(q.ok && AllGood(l));
        // NO WORD HAS A GROUND OF ITS OWN (kGlow.word; OW 2822): in a panel as over the open view it lays nothing under itself but its light and its
        // dark edge, both of its letters' own shape - each letter's, wordReach past it at most, none for a space - and the edge darker in a panel
        for (const bool panel : {false, true})
        {
            h2::Lists w1;
            h2::Painter one(w1, atlas, src, look, u, 25.92f);
            one.Into(card), one.StandInPanel(panel, nullptr);
            one.Word(1300, 100, L"KILL IT", 26, "la");
            size_t under = 0;
            for (const int k : {h2::kLDim, h2::kLLight, h2::kLBed, h2::kLCells, h2::kLInk})
                under += w1.v[k].size();
            const std::vector<h2::V>&light = w1.v[h2::kLGlow], &edge = w1.v[h2::kLStroke];
            CHECK(one.ok && AllGood(w1) && !under && light.size() == 6 * 6 && edge.size() == 6 * 6);
            for (size_t i = 0; i < light.size() && i < edge.size(); ++i)
                CHECK(fabsf(light[i].x - edge[i].x) <= h2::kGlow.wordReach * u + 0.01f && fabsf(light[i].y - edge[i].y) <= h2::kGlow.wordReach * u + 0.01f && light[i].u == edge[i].u);
            const float a = look.stroke * look.strokeMin * (panel ? h2::kGlow.wordDark : 1.0f);
            CHECK(!edge.empty() && fabsf(static_cast<float>(edge[0].col >> 24) - 255 * a) <= 1);
        }
        // A LIGHT IS DEEPER IN ITS COLOUR THAN ITS LINE, a red's as it is (kGlow.deep; OW 2822)
        {
            h2::Look pale = look;
            pale.fam[h2::kFamOwn1][0] = pale.fam[h2::kFamOwn1][1] = 0xFF8090, pale.fam[h2::kFamOwn3][0] = pale.fam[h2::kFamOwn3][1] = 0xFF2000;
            h2::Lists g;
            h2::Painter one(g, atlas, src, pale, u, 25.92f);
            for (const int fam : {h2::kFamOwn1, h2::kFamOwn3})
            {
                std::vector<h2::V> lit;
                one.LineGlow({{100, 100}, {300, 100}}, false, -1, 1, fam, 1, lit);
                CHECK(!lit.empty());
                for (const h2::V& v : lit)
                    if (v.col >> 24)
                        CHECK(fam == h2::kFamOwn3 ? (v.col & 0xFFFFFF) == 0xFF2000 : (v.col >> 16 & 0xFF) == 0xFF && (v.col >> 8 & 0xFF) < 0x50 && (v.col & 0xFF) < 0x60 && (v.col & 0xFF) > (v.col >> 8 & 0xFF));
            }
        }
        // THE ONE IN HAND WITHOUT A PAINTER (h2_plate.h HandDraw): its edge inside the box, its light outside it, gone at its reach, and inside it, gone
        // before the words' middle; no light inward when none is asked for (Dark Mode)
        {
            h2::HandAsk ask;
            ask.x0 = 100, ask.y0 = 100, ask.x1 = 300, ask.y1 = 140, ask.cut = 6, ask.edge = 2, ask.reach = 8, ask.bar = 3;
            h2::PlateOut o;
            h2::HandDraw(ask, o);
            CHECK(o.v[h2::kCoatInk].size() == 6 * 6 + 6 && o.v[h2::kCoatLight].size() == 4 * 6 * 6 && o.v[h2::kCoatDark].empty());
            for (const h2::PlateV& v : o.v[h2::kCoatInk])
                CHECK((v.argb >> 24) == 255 && v.x >= 100 && v.x <= 300 && v.y >= 100 && v.y <= 140 && (v.x <= 108 || v.x >= 292 || v.y <= 102 || v.y >= 138));
            for (const h2::PlateV& v : o.v[h2::kCoatLight])
                CHECK((v.x > 92.01f && v.x < 307.99f && v.y > 92.01f && v.y < 147.99f && (v.x < 116 || v.x > 284 || v.y < 116 || v.y > 124)) || !(v.argb >> 24));
            h2::PlateOut still;
            ask.dark = true, h2::HandDraw(ask, still);
            CHECK(still.v[h2::kCoatLight].size() == 2 * 6 * 6);
        }
        // live words into another list
        h2::Lists live;
        q.Word(1400, 150, L"427", 26, "ra", 1, 0, &live, false);
        CHECK(live.v[h2::kLWords].size() == 3 * 6 && live.v[h2::kLGlow].empty());
    }

    // a game asset: placed once by id, adapted (OW 1273): its light is the mask (a mid-grey picture full light, its dark
    // ground none) converted into HoloHUD (edges, scan rows), its keyline beside it; drawn as a word is (a keyline, the shape in a family's tint, a glow), never its
    // own colours; not given, false
    {
        h2::Lists l;
        h2::Painter q(l, atlas, src, look, u, 25.92f);
        h2::Picture pic;
        pic.n = 8, pic.argb.assign(64, 0xFF000000);
        for (int i = 2; i < 6; ++i)
            pic.argb[static_cast<size_t>(i) * 8 + 4] = 0xFF808080;
        CHECK(q.Pic(7, &pic, 50, 50, 32) && q.Pic(7, nullptr, 90, 50, 32) && !q.Pic(8, nullptr, 50, 50, 32));
        CHECK(l.v[h2::kLWords].size() == 12 && l.v[h2::kLStroke].size() == 12 && l.v[h2::kLInk].empty() && !l.v[h2::kLGlow].empty());
        float m4[4], s4[4];
        CHECK(atlas.PictureUv(7, nullptr, m4, s4) && s4[0] > m4[2]);
        // (the same picture as a portrait: its own set, placed apart - not the asset's texels; a kind out of range, nothing)
        const h2::PicLook& portrait = look.pic[h2::kPicPortrait];
        float p4[4], ps4[4];
        CHECK(!atlas.PictureUv(7, nullptr, p4, ps4, portrait) && atlas.PictureUv(7, &pic, p4, ps4, portrait) && (p4[0] != m4[0] || p4[1] != m4[1]));
        CHECK(!q.Pic(7, &pic, 50, 50, 32, h2::kFamFrame, h2::kPicKinds) && !q.Pic(7, &pic, 50, 50, 32, h2::kFamFrame, -1));
        // (the plain set - no edge, no ramp, no rows - is the light as it is: the line full light, its side none; it is the
        // set of a picture in its own colours, kPicOwn, OW 5 Dec 06:43)
        const h2::PicLook plain = h2::PlainLook();
        CHECK(memcmp(&plain, &look.pic[h2::kPicOwn], sizeof plain) == 0);
        float n4[4];
        CHECK(atlas.PictureUv(7, &pic, n4, nullptr, plain) && (n4[0] != p4[0] || n4[1] != p4[1]));
        const std::vector<uint32_t>& t = atlas.Texels();
        const auto alpha = [&](const float* uv, int x, int y) {
            const int ux = static_cast<int>(uv[0] * h2::Atlas::kW + 0.5f), uy = static_cast<int>(uv[1] * atlas.Height() + 0.5f);
            return t[static_cast<size_t>(uy + y) * h2::Atlas::kW + ux + x] >> 24;
        };
        // (converted into HoloHUD, OW 4 Dec 20:51: the lit line's edge full light, the line itself its fill in a dimmed scan
        // row, the black ground none)
        CHECK(alpha(m4, 3, 3) == 255);
        const uint32_t fill = alpha(m4, 4, 3);
        CHECK(fill > 0 && fill < 255);
        CHECK(alpha(m4, 0, 3) == 0);
        CHECK(alpha(n4, 4, 3) == 255 && alpha(n4, 3, 3) == 0 && alpha(n4, 0, 3) == 0);
        // (the portrait's, OW 4 Dec 23:15 "Softer HoloHUD": between the two - its fill brighter than the icon's, the line's
        // side lit by its outline)
        CHECK(alpha(p4, 4, 3) > fill && alpha(p4, 3, 3) > 0 && alpha(p4, 0, 3) == 0);
        for (const h2::V& v : l.v[h2::kLWords])
            CHECK((v.col & 0xFFFFFF) != 0x808080); // (tinted, not its own grey)
    }

    // where a word's letters stand (PenWalk): by the letters before them alone, so a running number keeps the figures it had; at the
    // base as the base's own; on another screen none touches the next, whatever the two faces' roundings
    {
        struct Face
        {
            int base[128], own[128], ink0[128], ink1[128];
        };
        const float scales[] = {1.0f, 2.0f, 4 / 3.0f, 0.75f};
        for (float s : scales)
        {
            Face f{};
            for (int c = 32; c < 127; ++c) // (true advances of 9 to 14.9 px, each face rounding its own; the ink 1 px in from both ends at the base)
            {
                const float wide = 9 + static_cast<float>(c * 37 % 60) / 10;
                f.base[c] = lroundf(wide), f.own[c] = s == 1 ? f.base[c] : lroundf(wide * s);
                f.ink0[c] = std::max(1, static_cast<int>(s)), f.ink1[c] = f.own[c] - f.ink0[c];
            }
            auto pens = [&](const std::string& w) {
                h2::PenWalk walk{s, 1};
                std::vector<int> at;
                for (char c : w)
                {
                    const bool digit = c >= '0' && c <= '9';
                    at.push_back(walk.Put({digit ? static_cast<int>(lroundf(14 * s)) : f.own[c], digit ? 14 : f.base[c], c == ' ' ? 0 : f.ink0[c], c == ' ' ? 0 : f.ink1[c], digit}));
                }
                return at;
            };
            const std::pair<const char*, const char*> grown[] = {{"99", "100"}, {"9.99", "10.0"}, {"SPEED 99", "SPEED 100"}, {"1,999 M", "1,999 MORE"}, {"x 1.99", "x 1.999"}};
            for (const auto& [a, b] : grown)
            {
                const std::vector<int> x = pens(a), y = pens(b);
                size_t same = 0; // (as far as the two are of one kind: a figure for a figure, else the same letter)
                for (; same < x.size() && same < y.size() && ((isdigit(a[same]) && isdigit(b[same])) || a[same] == b[same]); ++same)
                    CHECK(x[same] == y[same]);
                CHECK(same >= 1);
            }
            const std::vector<int> run = pens("1234567890"); // (its figures' cells the base's x s, each)
            for (size_t i = 0; i < run.size(); ++i)
                CHECK(run[i] == lroundf(15 * s * static_cast<float>(i)));
            const std::string all = "Adjusts the total number of sounds played simultaneously. DIALOGUE VOLUME Throttle";
            const std::vector<int> x = pens(all);
            float base = 0;
            for (size_t i = 0; i < all.size(); ++i)
            {
                CHECK(s != 1 || x[i] == static_cast<int>(base));
                CHECK(fabsf(static_cast<float>(x[i]) - s * base) <= 4 * std::max(1.0f, s)); // (never far from its place in the base's word x s)
                if (s >= 1 && i && all[i] != ' ' && all[i - 1] != ' ')
                    CHECK(x[i] + f.ink0[all[i]] > x[i - 1] + f.ink1[all[i - 1]]);
                if (i && all[i - 1] == ' ') // (a gap between two words stays one)
                    CHECK(x[i] - x[i - 1] >= f.own[' '] - f.own[' '] / 4);
                base += static_cast<float>(f.base[all[i]] + 1);
            }
        }
        // a small screen, each letter a third of a pixel wider there than the base's x s: the words keep their gaps, the line its width
        {
            const float s = 0.74f;
            h2::PenWalk walk{s, 0};
            const std::string all = "Destroy the Enemy Rogues before they reach the jump gate to New York";
            int was = 0;
            float base = 0;
            for (size_t i = 0; i < all.size(); ++i)
            {
                const h2::PenLetter l = all[i] == ' ' ? h2::PenLetter{4, 5} : h2::PenLetter{7, 9, 0, 6};
                const int x = walk.Put(l);
                if (i && all[i - 1] == ' ')
                    CHECK(x - was >= 3);
                CHECK(fabsf(static_cast<float>(x) - s * base) <= 5);
                CHECK(!i || all[i] == ' ' || all[i - 1] == ' ' || x - was >= 6); // (none onto the next, however long the line)
                base += static_cast<float>(l.base), was = x;
            }
        }
    }

    // where a face's letters are too wide for the base's word, the word is drawn a step smaller, as wide as before (Painter::DrawnFace)
    {
        const auto fat = [](void* c, int px, render::Raster& r) { // (a face whose 42 px letters are set for 46, and 21 px ones a px apart)
            const bool ok = BoxFace(c, px == 42 ? 46 : px, r);
            for (render::RasterGlyph& g : r.glyphs)
                g.g.advance -= px == 21 ? 2 : 0;
            return ok;
        };
        h2::FontSource wide;
        wide.raster = fat;
        h2::SceneType two;
        two.flight = true, two.base.s = 2;
        for (const bool crowded : {true, false})
        {
            h2::Atlas a;
            h2::Lists l;
            h2::Painter q(l, a, crowded ? wide : src, look, 2, 28);
            q.SetScene(two);
            const float w = q.Width(L"the last of the transports", 42);
            q.Word(10, 10, L"the last of the transports", 42, "la");
            int drawn = 0;
            for (const h2::Atlas::Font& f : a.Faces())
                drawn = f.px == 21 && !f.drawn.empty() ? f.drawn[0].px : drawn;
            CHECK(q.ok && drawn == (crowded ? 41 : 42) && q.Width(L"the last of the transports", 42) == w);
        }
    }

    // the atlas holds the type of a 2160 screen: ten sizes (PX4's 17..31 u), forty different letters each
    {
        h2::Atlas big;
        h2::Lists l;
        const float u4 = 2160 * 0.024f / 17;
        h2::Painter q(l, big, src, look, u4, 2160 * 0.024f);
        const std::wstring abc = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./m";
        for (float s : {17.0f, 20.0f, 21.0f, 22.0f, 23.0f, 24.0f, 25.0f, 26.0f, 27.0f, 31.0f})
            q.Word(10, 10, abc, s * u4, "la");
        CHECK(q.ok && big.Height() <= 4096);
        printf("  2160: ten sizes of forty letters in an atlas %d rows high\n", big.Height());
    }

    // fails with its reason: a font the source cannot make; a point that is not a number; a unit that is not one
    {
        h2::Lists l;
        h2::Painter q(l, atlas, src, look, u, 25.92f);
        q.Word(0, 0, L"BIG", 240, "la");
        CHECK(!q.ok && q.why.find("font") != std::string::npos);
        h2::Painter r(l, atlas, src, look, u, 25.92f);
        r.Into(card);
        r.Panel({{0, 0}, {NAN, 0}, {10, 10}});
        CHECK(!r.ok);
        h2::Painter s(l, atlas, src, look, NAN, 25.92f);
        CHECK(!s.ok);
    }
    // the type roles (Look::role, the maintainer's 4 Dec 18:50 "context-sensitive" modifiers): the compiled voices are the
    // scheme file's role rows, by name (tools\bench\type_scheme.tsv: the bench reads it, the game draws these)
    {
        const char* const names[h2::kVoices] = {"Body", "Quiet", "Loud", "Italic", "Wide"};
        int found = 0;
        for (const std::string& line : ReadLines(g_test.fixtures + "\\..\\..\\..\\tools\\bench\\type_scheme.tsv"))
        {
            std::vector<std::string> c;
            for (size_t s = 0, t;; s = t + 1)
            {
                t = line.find('\t', s);
                c.push_back(line.substr(s, t == std::string::npos ? std::string::npos : t - s));
                if (t == std::string::npos)
                    break;
            }
            if (c.size() < 3 || c[0] != "role")
                continue;
            for (int r = 0; r < h2::kRoles; ++r)
                if (c[1] == h2::kRoleNames[r])
                {
                    ++found;
                    const int v = h2::BaseLook().role[r];
                    const bool same = v >= 0 && v < h2::kVoices && c[2] == names[v];
                    CHECK(same);
                    if (!same)
                        printf("  role \"%s\": the file says %s, h2_paint.h Look::role %d\n", c[1].c_str(), c[2].c_str(), v);
                }
        }
        CHECK(found == h2::kRoles);
    }
    // a placed glyph's stroke copy is its coverage dilated by the stroke's disc, texel for texel the same as spreading every
    // texel over every tap (DiscSpread spreads only the taps no neighbour outdoes): speckled greys, holes, plateaus and
    // lone texels, at strokes 1, 2, 5 and 9
    {
        h2::FontSource grey;
        grey.raster = [](void*, int px, render::Raster& r) {
            if (!BoxFace(nullptr, px, r))
                return false;
            unsigned s = 12345u + static_cast<unsigned>(px);
            for (unsigned char& c : r.coverage) // (inside the boxes: a plateau of 255, greys, holes)
                if (c)
                {
                    s = s * 1103515245u + 12345u;
                    const unsigned k = (s >> 16) % 10;
                    c = static_cast<unsigned char>(k < 5 ? 255 : k < 8 ? 1 + (s >> 8) % 254 : 0);
                }
            return true;
        };
        int wrong = 0, placed = 0;
        for (int stroke : {1, 2, 5, 9})
        {
            h2::Atlas at;
            h2::Atlas::Font* f = at.FontAt(24, stroke, grey);
            CHECK(f != nullptr);
            for (wchar_t ch = L'!'; f && ch <= L'~'; ++ch)
            {
                const h2::Atlas::Glyph* g = at.Use(*f, f->Letter(ch));
                if (!g || g->w <= 0)
                    continue;
                ++placed;
                const render::RasterGlyph& rg = f->raster.glyphs[static_cast<size_t>(g->src)];
                const int w = rg.g.w, h = rg.g.h, pad = stroke + 1;
                for (int y = 0; y < g->h; ++y)
                    for (int x = 0; x < g->w; ++x)
                    {
                        float m = 0;
                        for (int gy = 0; gy < h; ++gy)
                            for (int gx = 0; gx < w; ++gx)
                            {
                                const float c = f->raster.coverage[static_cast<size_t>(rg.y + gy) * f->raster.texW + rg.x + gx] / 255.0f;
                                const int dx = gx + pad - x, dy = gy + pad - y;
                                const float wt = std::min(1.0f, std::max(0.0f, static_cast<float>(stroke) + 0.5f - sqrtf(static_cast<float>(dx * dx + dy * dy))));
                                if (c > 0 && wt > 0)
                                    m = std::max(m, wt * c);
                            }
                        const uint32_t want = static_cast<uint32_t>(m * 255.0f + 0.5f) << 24 | 0xFFFFFF;
                        wrong += at.Texels()[static_cast<size_t>(g->y + y) * h2::Atlas::kW + g->sx + x] != want;
                    }
            }
        }
        CHECK(placed > 300 && wrong == 0);
        if (wrong)
            printf("  the stroke copies: %d texels differ from the whole disc's\n", wrong);
    }
}
