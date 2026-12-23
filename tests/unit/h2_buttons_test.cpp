// modules\hud\src\h2\h2_buttons.h and its drawing (Painter::Face, PadMark; h2_panels.cpp ButtonChip), pure: the button table
// has a row for every pad family's every button, each outline inside its box and the left / right rows each other's mirror;
// a pad button takes its family's row and word, the family unknown the Xbox pad's (never its name in a keycap: OW 2573); a key
// needs the family (unknown: today's chip), then its keycaps (a chord two, the '+' key itself one), a mouse button none. On the
// fight model: the family unknown, the setting off or on, the same frame; with the DualSense's, the list and the weapons box
// change, and with the setting on the pad too; no frame draws a keycap saying a pad button's name (Painter::padWords).
#include "../../modules/hud/src/h2/h2_buttons.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
// the glow's inside (Painter::ButtonGlow): the hull of a cap hh px tall moved in past its soonest folds (h2_buttons.h
// ButtonCore) and then in as deep as the glow is drawn (Inner's 0.45 of the box's short side, at most `safe`) keeps every
// edge's way (an edge turned round: the strip folds, a star of light). `s_`, `reach`: the cut (px) and the share of the
// depth drawn, for the caller
static bool CoreUnfolded(const h2::ButtonRow& r, float hh, float* s_ = nullptr, float* reach = nullptr)
{
    const std::vector<h2::P> hull = h2::ButtonHull(h2::ButtonOutline(r, 10, 20, hh * r.wh, hh, 3));
    if (hull.size() < 3)
        return true;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, cx = 0, cy = 0;
    for (const h2::P& p : hull)
        x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
    const float side = std::min(x1 - x0, y1 - y0), depth = 0.45f * side;
    float s = -1, safe = -1;
    const std::vector<h2::P> core = h2::ButtonCore(hull, depth, 0.25f * side, s, safe);
    const size_t n = core.size();
    if (n < 3 || !h2::ButtonConvex(core) || s < 0 || s > 0.25f * side + 1e-3f || safe < s - 1e-3f)
        return printf("  glow core of family %d button %d at %.0f px: %zu points (hull %zu), convex %d, cut %.2f, safe %.2f\n", r.set, r.id, hh, n,
                      hull.size(), h2::ButtonConvex(core) ? 1 : 0, s, safe),
               false;
    for (const h2::P& p : core)
        cx += p.x / n, cy += p.y / n;
    // (each corner moved in d along its mitre: the inward normals' sum over 1 + their dot)
    auto inward = [&](const h2::P& a, const h2::P& b) {
        const float dx = b.x - a.x, dy = b.y - a.y, l = std::sqrt(dx * dx + dy * dy);
        h2::P m{-dy / l, dx / l};
        if (m.x * (cx - (a.x + b.x) / 2) + m.y * (cy - (a.y + b.y) / 2) < 0)
            m = {-m.x, -m.y};
        return m;
    };
    const float d = std::min(depth, safe) - s;
    std::vector<h2::P> in(n);
    for (size_t i = 0; i < n; ++i)
    {
        const h2::P a = inward(core[(i + n - 1) % n], core[i]), b = inward(core[i], core[(i + 1) % n]);
        const float k = 1 + a.x * b.x + a.y * b.y;
        in[i] = {core[i].x + d * (a.x + b.x) / k, core[i].y + d * (a.y + b.y) / k};
    }
    for (size_t i = 0; i < n; ++i)
    {
        const h2::P p = core[i], q = core[(i + 1) % n], pi = in[i], qi = in[(i + 1) % n];
        if ((qi.x - pi.x) * (q.x - p.x) + (qi.y - pi.y) * (q.y - p.y) < -1e-3f)
            return printf("  glow core of family %d button %d at %.0f px: edge %zu of %zu folds moved in %.2f (cut %.2f, safe %.2f)\n", r.set, r.id, hh, i,
                          n, d, s, safe),
                   false;
    }
    if (s_)
        *s_ = s;
    if (reach)
        *reach = std::min(depth, safe) / depth;
    return true;
}

bool Solve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
bool Load(const char* name, h2::Model& m)
{
    const std::string path = g_test.fixtures + "\\hud2core\\" + name + ".txt";
    FILE* f = nullptr;
    std::string text;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    std::string err;
    return h2text::Read(text, m, err);
}
bool SameLists(const h2::Lists& a, const h2::Lists& b)
{
    for (int L = 0; L < h2::kLayers; ++L)
        if (a.v[L].size() != b.v[L].size() || (!a.v[L].empty() && memcmp(a.v[L].data(), b.v[L].data(), a.v[L].size() * sizeof(h2::V))))
            return false;
    return true;
}
// the element `id` drawn the same in both frames (its kept and its words blocks, to the byte)
bool SameEl(const h2::Frame& a, const h2::Frame& b, const char* id)
{
    const h2::ElementOut* x = a.Find(id);
    const h2::ElementOut* y = b.Find(id);
    return x && y && x->shown == y->shown && SameLists(x->kept, y->kept) && SameLists(x->words, y->words);
}
// ... or the same but for where each frame's atlas holds its texels (others baked before them): every vertex's place and colour to
// the byte, and each triangle's texels the same, only elsewhere
bool SameButAtlas(const h2::Frame& a, const h2::Frame& b, const char* id)
{
    const h2::ElementOut* x = a.Find(id);
    const h2::ElementOut* y = b.Find(id);
    if (!x || !y || x->shown != y->shown)
        return false;
    auto texels = [](const h2::Frame& f, const h2::V* t) {
        float u0 = t[0].u, u1 = u0, v0 = t[0].v, v1 = v0;
        for (int i = 1; i < 3; ++i)
            u0 = std::min(u0, t[i].u), u1 = std::max(u1, t[i].u), v0 = std::min(v0, t[i].v), v1 = std::max(v1, t[i].v);
        const std::vector<uint32_t>& all = f.atlas.Texels();
        const int H = f.atlas.Height(), W = H ? static_cast<int>(all.size()) / H : 0;
        const int c0 = std::max(0, static_cast<int>(lroundf(u0 * W))), c1 = std::min(W, static_cast<int>(lroundf(u1 * W)));
        std::vector<uint32_t> out = {static_cast<uint32_t>(c1 - c0)};
        for (int r = std::max(0, static_cast<int>(lroundf(v0 * H))); r < std::min(H, static_cast<int>(lroundf(v1 * H))); ++r)
            for (int c = c0; c < c1; ++c)
                out.push_back(all[static_cast<size_t>(r) * W + c]);
        return out;
    };
    for (const auto& [p, q] : {std::pair(&x->kept, &y->kept), std::pair(&x->words, &y->words)})
        for (int L = 0; L < h2::kLayers; ++L)
        {
            const std::vector<h2::V>&s = p->v[L], &t = q->v[L];
            if (s.size() != t.size())
                return false;
            for (size_t i = 0; i < s.size(); ++i)
                if (memcmp(&s[i], &t[i], offsetof(h2::V, u)))
                    return false;
            for (size_t i = 0; i + 2 < s.size(); i += 3)
                if (memcmp(&s[i], &t[i], 3 * sizeof(h2::V)) && texels(a, &s[i]) != texels(b, &t[i]))
                    return false;
        }
    return true;
}
bool Mirrored(const h2::ButtonRow& l, const h2::ButtonRow& r)
{
    if (l.n != r.n || l.wh != r.wh)
        return false;
    for (int i = 0; i < l.n; ++i)
    {
        bool found = false;
        for (int j = 0; j < r.n && !found; ++j)
            found = fabsf(l.pts[i].x - (1 - r.pts[j].x)) < 1e-4f && fabsf(l.pts[i].y - r.pts[j].y) < 1e-4f;
        if (!found)
            return false;
    }
    return true;
}
} // namespace

void Test_h2_buttons()
{
    // the table: every family's 18 buttons once, every outline inside its box, L and R each other's mirror
    {
        for (int f = 0; f < h2::kPadFamilies; ++f)
            for (int id = 0; id < 18; ++id)
            {
                int n = 0;
                for (const h2::ButtonRow& r : h2::buttons::kRows)
                    n += r.set == f && r.id == id;
                CHECK(n == 1);
            }
        for (const h2::ButtonRow& r : h2::buttons::kRows)
        {
            CHECK(r.form == h2::kFormNone || r.wh > 0.3f);
            CHECK(r.form != h2::kFormPoly || (r.pts && r.n >= 3));
            for (int i = 0; i < r.n; ++i)
                CHECK(r.pts[i].x >= 0 && r.pts[i].x <= 1 && r.pts[i].y >= 0 && r.pts[i].y <= 1);
            CHECK((r.mark == h2::kMarkWord) == (r.word != nullptr));
        }
        using namespace h2::buttons;
        for (int f = 0; f < h2::kPadFamilies; ++f)
            for (int pair : {kLB, kLT})
            {
                const h2::ButtonRow* l = h2::PadButton(f, pair);
                const h2::ButtonRow* r = h2::PadButton(f, pair + 1);
                CHECK(l && r && l->form == r->form);
                if (l && r && l->form == h2::kFormPoly)
                    CHECK(Mirrored(*l, *r));
            }
        // the D-pad's outline closed and inside its box; a concave one cut into parts covering its area
        const h2::ButtonRow* x = h2::PadButton(h2::kPadXbox, kDU);
        const std::vector<h2::P> cross = h2::ButtonOutline(*x, 10, 20, 100, 100, 3);
        CHECK(cross.size() >= 12 && !h2::ButtonConvex(cross));
        float area = 0, parts = 0;
        for (size_t i = 0; i < cross.size(); ++i)
            area += cross[i].x * cross[(i + 1) % cross.size()].y - cross[(i + 1) % cross.size()].x * cross[i].y;
        for (const std::vector<h2::P>& p : h2::ButtonParts(cross))
        {
            CHECK(h2::ButtonConvex(p));
            for (size_t i = 0; i < p.size(); ++i)
                parts += p[i].x * p[(i + 1) % p.size()].y - p[(i + 1) % p.size()].x * p[i].y;
        }
        CHECK(fabsf(fabsf(area) - fabsf(parts)) < 1.0f);
        for (const h2::P& p : cross)
            CHECK(p.x >= 10 - 1e-3f && p.x <= 110 + 1e-3f && p.y >= 20 - 1e-3f && p.y <= 120 + 1e-3f);
        // every outline's glow ring (its convex hull: convex, holding every point) and its stroke (one open path round it,
        // ends meeting, the outside on the left of every edge: Strip's polyline side)
        for (const h2::ButtonRow& r : h2::buttons::kRows)
        {
            const std::vector<h2::P> o = h2::ButtonOutline(r, 10, 20, 40 * r.wh, 40, 3);
            if (o.size() < 3)
                continue;
            const std::vector<h2::P> hull = h2::ButtonHull(o);
            CHECK(hull.size() >= 3 && h2::ButtonConvex(hull));
            float ha = 0;
            for (size_t i = 0; i < hull.size(); ++i)
                ha += hull[i].x * hull[(i + 1) % hull.size()].y - hull[(i + 1) % hull.size()].x * hull[i].y;
            bool in = true;
            for (const h2::P& q : o)
                for (size_t i = 0; i < hull.size(); ++i)
                {
                    const h2::P a = hull[i], b = hull[(i + 1) % hull.size()];
                    in = in && ((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x)) * (ha > 0 ? 1 : -1) >= -1e-3f;
                }
            CHECK(in);
            // (the glow's ring: convex, no turn over 0.8 rad)
            const std::vector<h2::P> ring = h2::ButtonGlowRing(o, 1);
            CHECK(ring.size() >= hull.size() && h2::ButtonConvex(ring));
            float worst = 0;
            for (size_t i = 0; i < ring.size(); ++i)
            {
                const h2::P a = ring[i], b = ring[(i + 1) % ring.size()], c = ring[(i + 2) % ring.size()];
                const float t = fabsf(atan2f((b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x), (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y)));
                worst = std::max(worst, t);
            }
            CHECK(worst <= 0.81f);
            if (worst > 0.81f || !h2::ButtonConvex(ring))
                printf("  glow ring of family %d button %d: %zu points (hull %zu), sharpest turn %.3f rad\n", r.set, r.id, ring.size(), hull.size(), worst);
            CHECK(CoreUnfolded(r, 40) && CoreUnfolded(r, 14));
            const std::vector<h2::P> path = h2::ButtonPath(o);
            CHECK(path.size() == o.size() + 2 && fabsf(path.front().x - path.back().x) + fabsf(path.front().y - path.back().y) < 1e-4f);
            float pa = 0; // (the path's shoelace sum: negative, the outside on its left in y-down screen space)
            for (size_t i = 0; i + 1 < path.size(); ++i)
                pa += path[i].x * path[i + 1].y - path[i + 1].x * path[i].y;
            CHECK(pa < 0);
        }
    }
    // a binding's face
    {
        h2::Fact<int> fam;
        h2::Binding rt;
        rt.glyph.Set(h2::buttons::kRT);
        h2::ButtonFace f;
        // (the family unknown: the Xbox pad's face, never the button's name in a keycap - OW 2573; ChipFace the same with the
        // shapes off)
        CHECK(h2::FaceOf(rt, fam, f) && f.n == 1 && f.cap[0].set == h2::kPadXbox && f.word[0] == L"RT");
        CHECK(h2::ChipFace(false, rt, fam, f) && f.cap[0].set == h2::kPadXbox);
        CHECK(h2::PadWord(L"DL") && h2::PadWord(L"LB+DL") && h2::PadWord(L"VIEW") && !h2::PadWord(L"SHIFT+S") && !h2::PadWord(L"S") && !h2::PadWord(L""));
        fam.Set(h2::kPadXbox);
        CHECK(h2::FaceOf(rt, fam, f) && f.n == 1 && f.word[0] == L"RT" && f.cap[0].form == h2::kFormPoly);
        fam.Set(h2::kPadPlayStation);
        CHECK(h2::FaceOf(rt, fam, f) && f.word[0] == L"R2");
        fam.Set(h2::kPadNintendo);
        CHECK(h2::FaceOf(rt, fam, f) && f.word[0] == L"ZR");
        h2::Binding a;
        a.glyph.Set(h2::buttons::kA);
        CHECK(h2::FaceOf(a, fam, f) && f.word[0] == L"B" && f.cap[0].form == h2::kFormCircle); // (Nintendo's south button)
        h2::Binding lb;
        lb.glyph.Set(h2::buttons::kLB);
        CHECK(h2::FaceOf(lb, fam, f) && f.cap[0].form == h2::kFormPoly && f.cap[0].wh == h2::buttons::kBarWh && f.word[0] == L"L"); // (every family's bumper one compact bar: the maintainer, 6 Dec, "somewhat more compact")
        fam.Set(7);
        CHECK(h2::FaceOf(rt, fam, f) && f.cap[0].set == h2::kPadXbox); // (no such family: the Xbox pad's too)
        fam.Set(h2::kPadXbox);
        h2::Binding k;
        k.key.Set(L"SHIFT+K");
        CHECK(h2::FaceOf(k, fam, f) && f.n == 2 && f.word[0] == L"SHIFT" && f.cap[0].wh == 2.25f && f.word[1] == L"K" && f.cap[1].wh == 1);
        k.key.Set(L"+");
        CHECK(h2::FaceOf(k, fam, f) && f.n == 1 && f.word[0] == L"+");
        k.key.Set(L"SPACE");
        CHECK(h2::FaceOf(k, fam, f) && f.cap[0].form == h2::kFormKeycap && f.cap[0].wh == 6.25f);
        {
            // (a keycap's rounded corners cut from the glow's inside: it reaches the whole of Inner's depth, unfolded)
            float s = 0, reach = 0;
            CHECK(CoreUnfolded(f.cap[0], 25, &s, &reach) && s > 0 && reach > 0.99f);
        }
        if (const h2::ButtonRow* pl = h2::PadButton(h2::kPadNintendo, h2::buttons::kLB))
        {
            // (a word's place from its letters' own ink: the Switch Pro L's bar with its tapering end, a cap 12 px tall, holds no
            // capital 9 px tall clear of its outline - beside; a pixel of ink does fit, inside the cap)
            const float hh = 12, w = hh * pl->wh;
            float wx = -1;
            CHECK(pl->form == h2::kFormPoly && !h2::ButtonWordPlace(*pl, w, hh, 6, -3, 3, 1.5f, 10.5f, 1.5f, wx));
            CHECK(h2::ButtonWordPlace(*pl, w, hh, 2, -0.5f, 0.5f, 5.5f, 6.5f, 0.5f, wx) && wx > 0 && wx < w);
        }
        else
        {
            CHECK(false);
        }
        // (the mouse's buttons by their place on it: the maintainer, 6 Dec, "give LMB, RMB and even MMB uniquely recognizable shapes")
        k.key.Set(L"LMB");
        CHECK(h2::FaceOf(k, fam, f) && f.n == 1 && f.word[0] == L"LMB" && f.cap[0].form == h2::kFormPoly && f.cap[0].pts == h2::buttons::kMouseL);
        k.key.Set(L"CTRL+RMB");
        CHECK(h2::FaceOf(k, fam, f) && f.n == 2 && f.cap[0].form == h2::kFormKeycap && f.word[1] == L"RMB" && f.cap[1].pts == h2::buttons::kMouseR);
    }
    // a button's colour: its maker's (core\ui\glyphs.h FaceRgb, by the pad's place: a Nintendo pad's lower button its yellow
    // B), none for a plain maker, a shoulder, the D-pad and a key; a cap drawn in it, the next one of the chord in its own
    {
        auto rgb = [](int family, int id) {
            const h2::ButtonRow* r = h2::PadButton(family, id);
            return r ? h2::ButtonRgb(*r) : 1u;
        };
        for (int id : {h2::buttons::kA, h2::buttons::kB, h2::buttons::kX, h2::buttons::kY})
        {
            CHECK(rgb(h2::kPadSteam, id) == 0);
            for (int fam : {h2::kPadXbox, h2::kPadPlayStation, h2::kPadNintendo})
                CHECK(rgb(fam, id) == glyphs::FaceRgb(static_cast<glyphs::Family>(fam), static_cast<glyphs::Id>(id)) && rgb(fam, id) > 1);
        }
        CHECK(rgb(h2::kPadNintendo, h2::buttons::kA) == 0xD7A44C && rgb(h2::kPadXbox, h2::buttons::kRT) == 0 && rgb(h2::kPadXbox, h2::buttons::kDU) == 0);
        CHECK(h2::ButtonRgb(h2::ButtonRow{h2::kSetKeys, -1, L"A", h2::kFormKeycap, 1, nullptr, 0, 0, 0, 0, h2::kMarkWord, 0}) == 0);
        h2::FontSource src;
        src.raster = h2test::BoxFace;
        h2::ButtonFace f;
        const h2::ButtonRow *lb = h2::PadButton(h2::kPadXbox, h2::buttons::kLB), *b = h2::PadButton(h2::kPadXbox, h2::buttons::kB);
        CHECK(lb && b);
        if (lb && b)
        {
            f.cap[0] = *lb, f.word[0] = L"LB", f.cap[1] = *b, f.word[1] = L"B", f.n = 2;
            auto has = [&](int on, uint32_t c) { // (a vertex of exactly that colour in the light's list)
                h2::Atlas at;
                h2::Lists ls;
                h2::Look lk = h2::BaseLook();
                lk.faceColours = on;
                h2::Painter p(ls, at, src, lk, 1, 17);
                p.Into({0, 0, 400, 100});
                p.Face(20, 20, f);
                bool any = false;
                for (const h2::V& v : ls.v[h2::kLLight])
                    any = any || (v.col & 0xFFFFFF) == c;
                return any;
            };
            const uint32_t red = h2::ButtonRgb(*b), grey = h2::BaseLook().fam[h2::kFamKeyGrey][0];
            CHECK(has(1, red) && has(1, grey) && !has(0, red) && has(0, grey));
        }
    }
    // the frame: the family unknown, today's to the vertex; the family alone (`buttons` off), the weapons box's keys alone take their
    // shapes (the maintainer, 6 Dec: "the button prompt for any weapon on the weapons panel gets the true shape of that button"); on,
    // only the chips' elements change
    {
        h2::Model m;
        CHECK(Load("fight", m));
        m.given.situation = h2::kSitCombat; // (the file says none, which reads as calm: the contact list hidden whole, OW 1900)
        h2::FontSource src;
        src.raster = h2test::BoxFace;
        h2::FrameIn in;
        in.fonts = &src, in.look = &h2::BaseLook(), in.archSolve = Solve, in.layout = &ShippedLayout();
        std::string why;
        h2::Frame today, nofam, on;
        CHECK(today.Build(m, in, why));
        h2::FrameIn bin = in;
        bin.buttons = true;
        CHECK(nofam.Build(m, bin, why));
        for (const char* id : {"arch", "card", "list", "weapons", "pad"})
            CHECK(SameEl(today, nofam, id));
        h2::Model fm = m;
        fm.input.family.Set(h2::kPadPlayStation);
        h2::Frame famOff;
        CHECK(famOff.Build(fm, in, why));
        for (const char* id : {"arch", "card"})
            CHECK(SameEl(today, famOff, id));
        // (a pad button is its face whatever `buttons` says, the family unknown the Xbox pad's: the list's LB a bumper, the
        // DualSense's L1 another - OW 2573; no keycap anywhere says a pad button's name)
        CHECK(!SameEl(today, famOff, "list") && !SameEl(today, famOff, "weapons"));
        for (const h2::Frame* fr : {&today, &nofam, &famOff})
            for (const h2::ElementOut& e : fr->els)
                CHECK(e.padWordsKept + e.padWordsWords == 0);
        // (the D-pad sub-panel neither moves nor draws differently; its soft light's and glow's texels alone stand elsewhere in the
        // atlas, and are equal: flbench core, 1920x1080, 408 vertices' places and colours the same, 22 quads' texels 9 rows lower)
        CHECK(SameButAtlas(today, famOff, "pad"));
        CHECK(on.Build(fm, bin, why));
        CHECK(SameEl(today, on, "arch") && SameEl(today, on, "card"));
        CHECK(!SameEl(today, on, "list") && !SameEl(today, on, "weapons") && !SameEl(today, on, "pad"));
        // the keyboard form: keycaps in the pad's row, the mouse's fire key today's
        h2::Model km = fm;
        km.input.device.Set(h2::kDeviceKeys);
        km.input.fire.glyph.SetNone(), km.input.fire.key.Set(L"LMB");
        for (int i = 0; i < 4; ++i)
            km.input.slots[i].glyph.SetNone(), km.input.slots[i].key.Set(std::wstring(1, static_cast<wchar_t>(L'1' + i)));
        h2::Frame kt, kon;
        CHECK(kt.Build(km, in, why) && kon.Build(km, bin, why));
        CHECK(SameEl(kt, kon, "arch") && !SameEl(kt, kon, "pad"));
    }
}
