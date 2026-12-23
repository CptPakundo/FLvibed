// core\game\screens\motif_trace.h (a texture's pattern as shapes, the arch's traced motifs): what the trace makes of
// pictures of known structure - a ring and hairlines as lines, a soft glow as shapes (a core and a halo) - and that bad
// pictures fail closed with their reason named (blank, flat, noise; none too small or absent crashes); the same picture
// at a quarter of its size (the original game's 64 px beside HD Edition's 256) gives the same kind of motif; a smoke card
// is a material (at 64 and 512 px) with its puffs, a glow's halo is soft, a star's lines carry its light, a hexagon's loop
// runs straight where a ring's and an oval's do not; and a dress whose motif is traced draws it as shapes in the arch's own
// lists (no picture) in every cell, a blank picture drawing none, a material as its picture unless asked for its puffs
// (Motif::material); and the rules for a picture nobody has seen (Trace::form, Lay): a blob draws the soft glow, a long
// shape lies along the cell, a cornered loop keeps its corners, shapes that do not read at the cell's size (and light
// with no shape) draw the glow.
#include "../../core/game/screens/motif_trace.h"
#include "../../modules/hud/src/arch_dress_read.h"
#include "../../modules/hud/src/reticle_view.h"

#include "test.h"

#include <cmath>

namespace
{
uint32_t Grey(float v)
{
    const uint32_t c = static_cast<uint32_t>(std::fmin(1.0f, std::fmax(0.0f, v)) * 255 + 0.5f);
    return 0xFF000000u | c << 16 | c << 8 | c;
}
template <class F>
std::vector<uint32_t> Picture(int s, F f)
{
    std::vector<uint32_t> px(static_cast<size_t>(s) * s);
    for (int y = 0; y < s; ++y)
        for (int x = 0; x < s; ++x)
            px[static_cast<size_t>(y) * s + x] = Grey(f((x + 0.5f) / s - 0.5f, (y + 0.5f) / s - 0.5f));
    return px;
}
float Ring(float x, float y, float r, float w) { return std::exp(-std::pow((std::hypot(x, y) - r) / w, 2.0f)); }
} // namespace

void Test_motif_trace()
{
    using motiftrace::Make;
    // a ring (kioncanring's kind): lines, one closed, most of its light explained
    for (const int s : {256, 64})
    {
        const std::vector<uint32_t> ring = Picture(s, [](float x, float y) { return Ring(x, y, 0.38f, 0.03f); });
        const motiftrace::Trace t = Make(ring.data(), s, s);
        CHECK(t.done && t.fallback.empty());
        CHECK(t.kind == "lines");
        CHECK(!t.elems.empty() && t.elems[0].closed);
        CHECK(t.explained >= 0.5f);
        CHECK(motiftrace::Straight(t.elems[0]) < 0.1f); // (a ring has no straight run)
    }
    // a flat-top hexagon's outline (hexagon2's kind): a closed loop with straight sides (Straight 0.15 or more: the arch
    // fills it where its outline would read as a ring), an oval ring none
    {
        const std::vector<uint32_t> hex = Picture(256, [](float x, float y) {
            const float h = std::fmax(std::fabs(y), 0.866f * std::fabs(x) + 0.5f * std::fabs(y));
            return std::exp(-std::pow((h - 0.33f) / 0.03f, 2.0f));
        });
        const motiftrace::Trace th = Make(hex.data(), 256, 256);
        float straight = 0;
        for (const motiftrace::Element& e : th.elems)
            straight = std::fmax(straight, motiftrace::Straight(e));
        CHECK(th.kind == "lines" && straight >= 0.15f);
        // ... kept as its polygon (cornered: six corners, sharp), compact, never a blob; in a 17 px cell (1024 x 768) it is
        // drawn as shapes, its stroke thinner than a ring's there and its inside open
        bool cornered = false;
        size_t points = 999;
        for (const motiftrace::Element& e : th.elems)
            if (e.cornered)
                cornered = true, points = e.pts.size() / 2;
        CHECK(cornered);
        CHECK(points >= 6 && points <= 24); // (its vertices; a bend not found point-like keeps its own few points)
        CHECK(th.form == "compact");
        const motiftrace::Layout lh = motiftrace::Lay(th, 17, 17, 0.8f, 2);
        CHECK(lh.drawn == "shapes" && lh.stroke < 2.0f && lh.opening >= motiftrace::kOpenMin && lh.kept >= motiftrace::kKeptMin);
        const std::vector<uint32_t> oval = Picture(256, [](float x, float y) { return Ring(x, y / 0.7f, 0.38f, 0.03f); });
        const motiftrace::Trace to = Make(oval.data(), 256, 256);
        float ovalStraight = 0;
        for (const motiftrace::Element& e : to.elems)
            ovalStraight = std::fmax(ovalStraight, motiftrace::Straight(e));
        CHECK(!to.elems.empty() && ovalStraight < 0.1f);
        bool ovalCornered = false;
        for (const motiftrace::Element& e : to.elems)
            ovalCornered = ovalCornered || e.cornered;
        CHECK(!ovalCornered && to.form == "compact" && to.hullFill < motiftrace::kHullMin); // (a ring: a hole, no blob)
    }
    // THE RULES FOR A PICTURE NOBODY HAS SEEN (motif_trace.h Trace::form, Lay), on pictures of known structure:
    {
        using motiftrace::Lay;
        auto seg = [](float x, float y, float ax, float ay, float bx, float by) {
            const float dx = bx - ax, dy = by - ay, t = std::fmin(1.0f, std::fmax(0.0f, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
            return std::hypot(x - ax - t * dx, y - ay - t * dy);
        };
        // a blob - a round glow, an oval one, a hard disc, a soft bar: one lump, no arm, hole or corner - draws the soft glow
        // at every size
        const std::vector<uint32_t> glow = Picture(128, [](float x, float y) { return std::exp(-(x * x + y * y) / (2 * 0.12f * 0.12f)); });
        const std::vector<uint32_t> oval = Picture(128, [](float x, float y) { return std::exp(-(x * x / 4 + y * y) / (2 * 0.09f * 0.09f)); });
        const std::vector<uint32_t> disc = Picture(128, [](float x, float y) { return std::hypot(x, y) < 0.3f ? 1.0f : 0.0f; });
        for (const std::vector<uint32_t>* p : {&glow, &oval, &disc})
        {
            const motiftrace::Trace t = Make(p->data(), 128, 128);
            CHECK(t.form == "blob" && t.lumpShare >= motiftrace::kLumpMin && t.hullFill >= motiftrace::kHullMin);
            for (const float px : {17.0f, 24.0f, 47.0f})
            {
                const motiftrace::Layout l = Lay(t, px, px, 0.8f, px > 40 ? 4.0f : 2.0f);
                CHECK(l.drawn == "glow" && l.why == "blob" && l.els.empty());
            }
        }
        // shaped, never a blob: a filled rounded square (corners), a cross (arms), a star
        const std::vector<uint32_t> rsq = Picture(128, [](float x, float y) {
            const float d = std::hypot(std::fmax(std::fabs(x) - 0.2f, 0.0f), std::fmax(std::fabs(y) - 0.2f, 0.0f));
            return std::fmin(1.0f, std::fmax(0.0f, (0.1f - d) / 0.02f));
        });
        const motiftrace::Trace tq = Make(rsq.data(), 128, 128);
        CHECK(tq.form == "compact" && tq.hullFill >= motiftrace::kHullMin && tq.corners >= 3 && tq.straight >= motiftrace::kStraightMin);
        CHECK(Lay(tq, 17, 17, 0.8f, 2).drawn == "shapes");
        const std::vector<uint32_t> cross = Picture(128, [&](float x, float y) {
            return std::fmax(std::exp(-std::pow(seg(x, y, -0.3f, 0, 0.3f, 0) / 0.03f, 2.0f)), std::exp(-std::pow(seg(x, y, 0, -0.3f, 0, 0.3f) / 0.03f, 2.0f)));
        });
        const motiftrace::Trace tc = Make(cross.data(), 128, 128);
        CHECK(tc.form == "compact" && tc.hullFill < motiftrace::kHullMin);
        // a long shape - a wave three times as long as high, drawn diagonally or not - lies along the cell: one copy, its
        // ends at the cell's ends whatever way it lay in the picture, never stretched more across than along
        for (const float turn : {0.0f, 0.7f})
        {
            const float c = std::cos(turn), s = std::sin(turn);
            const std::vector<uint32_t> wave = Picture(128, [&](float x0, float y0) {
                const float x = x0 * c + y0 * s, y = -x0 * s + y0 * c;
                return std::fabs(x) < 0.4f ? std::exp(-std::pow((y - 0.1f * std::sin(x * 20)) / 0.015f, 2.0f)) : 0.0f;
            });
            const motiftrace::Trace t = Make(wave.data(), 128, 128);
            CHECK(t.form == "long" && t.elong >= 2.0f);
            const motiftrace::Layout l = Lay(t, 40, 17, 0.8f, 2);
            CHECK(l.drawn == "along" && l.copies == 1 && !l.els.empty());
            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            for (const motiftrace::Placed& p : l.els)
                for (size_t j = 0; j + 1 < p.pts.size(); j += 2)
                    x0 = std::fmin(x0, p.pts[j]), x1 = std::fmax(x1, p.pts[j]), y0 = std::fmin(y0, p.pts[j + 1]), y1 = std::fmax(y1, p.pts[j + 1]);
            CHECK(x1 - x0 >= 36 && x1 - x0 <= 40 && y1 - y0 <= 17 && y1 - y0 >= 6);
        }
        // shapes that do not read at the cell's size draw the glow, the failed measure named: scattered specks (their
        // light in strokes too short to draw: kept under kKeptMin) at every size; a ring whose hole would close (opening)
        uint32_t seed = 99;
        float sx[14], sy[14], sa[14];
        for (int k = 0; k < 14; ++k)
        {
            auto rnd = [&] { return (seed = seed * 1664525u + 1013904223u, static_cast<float>(seed >> 8) / 16777216.0f); };
            sx[k] = 0.7f * rnd() - 0.35f, sy[k] = 0.7f * rnd() - 0.35f, sa[k] = 3.14f * rnd();
        }
        const std::vector<uint32_t> specks = Picture(128, [&](float x, float y) {
            float v = 0;
            for (int k = 0; k < 14; ++k)
                v = std::fmax(v, std::exp(-std::pow(seg(x, y, sx[k] - 0.03f * std::cos(sa[k]), sy[k] - 0.03f * std::sin(sa[k]), sx[k] + 0.03f * std::cos(sa[k]),
                                                    sy[k] + 0.03f * std::sin(sa[k])) / 0.008f, 2.0f)));
            return v;
        });
        const motiftrace::Trace tk = Make(specks.data(), 128, 128);
        CHECK(tk.fallback.empty() && tk.form != "blob");
        for (const float px : {17.0f, 24.0f, 47.0f})
        {
            const motiftrace::Layout l = Lay(tk, px, px, 0.8f, px > 40 ? 4.0f : 2.0f);
            CHECK(l.drawn == "glow" && l.why == "illegible" && l.kept < motiftrace::kKeptMin);
        }
        const std::vector<uint32_t> ring = Picture(128, [](float x, float y) { return Ring(x, y, 0.38f, 0.03f); });
        const motiftrace::Trace tr = Make(ring.data(), 128, 128);
        CHECK(Lay(tr, 17, 17, 0.8f, 2).drawn == "shapes");
        const motiftrace::Layout tiny = Lay(tr, 6, 6, 0.8f, 2);
        CHECK(tiny.drawn == "glow" && tiny.why == "illegible");
        // light with no shape draws the glow; no light, a material and an untraced picture nothing (the caller's)
        motiftrace::Trace bad;
        bad.done = true, bad.fallback = "noise";
        CHECK(Lay(bad, 17, 17, 0.8f, 2).drawn == "glow");
        bad.fallback = "blank";
        CHECK(Lay(bad, 17, 17, 0.8f, 2).drawn.empty());
        CHECK(Lay(motiftrace::Trace(), 17, 17, 0.8f, 2).drawn.empty());
    }
    // hairlines (1 px lines on a 256 picture): lines
    {
        const std::vector<uint32_t> hair = Picture(256, [](float x, float y) {
            return (std::fabs(y - 0.25f * std::sin(x * 9)) < 0.5f / 256) || (std::fabs(x + 0.2f) < 0.5f / 256 && std::fabs(y) < 0.3f) ? 1.0f : 0.0f;
        });
        const motiftrace::Trace t = Make(hair.data(), 256, 256);
        CHECK(t.fallback.empty());
        CHECK(t.kind == "lines");
    }
    // a soft glow (planetflare's kind): shapes - a filled core (and a halo)
    {
        const std::vector<uint32_t> glow = Picture(128, [](float x, float y) { return std::exp(-(x * x + y * y) / (2 * 0.12f * 0.12f)); });
        const motiftrace::Trace t = Make(glow.data(), 128, 128);
        CHECK(t.fallback.empty());
        CHECK(t.kind == "shapes");
        bool filled = false;
        for (const motiftrace::Element& e : t.elems)
            filled = filled || e.filled;
        CHECK(filled);
    }
    // bad pictures: named fallbacks, never a motif
    {
        const std::vector<uint32_t> blank(64 * 64, 0x00000000u);
        CHECK(Make(blank.data(), 64, 64).fallback == "blank");
        const std::vector<uint32_t> flat(64 * 64, Grey(0.6f));
        CHECK(Make(flat.data(), 64, 64).fallback == "flat");
        uint32_t seed = 12345;
        const std::vector<uint32_t> noise = Picture(256, [&](float, float) {
            seed = seed * 1664525u + 1013904223u;
            return static_cast<float>(seed >> 8) / 16777216.0f;
        });
        const motiftrace::Trace tn = Make(noise.data(), 256, 256);
        CHECK(tn.fallback == "noise");
        CHECK(tn.elems.empty());
        CHECK(Make(nullptr, 64, 64).fallback == "blank");
        const uint32_t one = 0xFFFFFFFFu;
        CHECK(Make(&one, 1, 1).fallback == "blank");
    }
    CHECK(motiftrace::Summary(motiftrace::Trace()) == "not traced");

    // a material (smokecard's kind: many small puffs filling a round card): "material" at 64 px and at 512 px alike, its
    // puffs (Grain) several at any frame; the glow and the ring above are not one
    {
        constexpr int kPuffs = 60;
        float px[kPuffs], py[kPuffs];
        uint32_t seed = 777;
        auto rnd = [&] { return (seed = seed * 1664525u + 1013904223u, static_cast<float>(seed >> 8) / 16777216.0f); };
        for (int k = 0; k < kPuffs; ++k)
        {
            const float a = rnd() * 6.2832f, r = 0.32f * std::sqrt(rnd());
            px[k] = r * std::cos(a), py[k] = r * std::sin(a);
        }
        auto smoke = [&](float x, float y) {
            float v = 0;
            for (int k = 0; k < kPuffs; ++k)
                v += std::exp(-((x - px[k]) * (x - px[k]) + (y - py[k]) * (y - py[k])) / (2 * 0.03f * 0.03f));
            return 0.15f * v;
        };
        for (const int s : {64, 512})
        {
            const std::vector<uint32_t> pic = Picture(s, smoke);
            const motiftrace::Trace t = Make(pic.data(), s, s);
            CHECK(t.fallback.empty() && t.kind == "material");
            CHECK(t.field.size() == static_cast<size_t>(motiftrace::kGrid * motiftrace::kGrid) && t.elems.empty());
            CHECK(motiftrace::Grain(t, 9, 5, 0.5f).size() >= 2);
            CHECK(motiftrace::Grain(t, 1, 5, 0.5f).empty());
        }
        const std::vector<uint32_t> glow = Picture(128, [](float x, float y) { return std::exp(-(x * x + y * y) / (2 * 0.12f * 0.12f)); });
        const motiftrace::Trace tg = Make(glow.data(), 128, 128);
        CHECK(tg.kind != "material" && motiftrace::Grain(tg, 9, 5, 0.5f).empty());
        bool soft = false; // (a glow's halo: soft, never a stroke)
        for (const motiftrace::Element& e : tg.elems)
            soft = soft || (e.soft && e.closed && !e.filled);
        CHECK(soft);
    }
    // a star (misslestar's kind: four arms fading from a bright middle): its lines carry that light, brighter at the
    // middle than at the tips (drawn tapering)
    {
        const std::vector<uint32_t> star = Picture(128, [](float x, float y) {
            const float fall = std::exp(-std::hypot(x, y) / 0.15f);
            return fall * (std::exp(-std::pow(y / 0.012f, 2.0f)) + std::exp(-std::pow(x / 0.012f, 2.0f)));
        });
        const motiftrace::Trace ts = Make(star.data(), 128, 128);
        CHECK(ts.kind == "lines" && !ts.elems.empty());
        float lo = 1, hi = 0;
        for (const motiftrace::Element& e : ts.elems)
            for (const float v : e.lum)
                lo = std::fmin(lo, v), hi = std::fmax(hi, v);
        CHECK(hi > 0.9f && lo < 0.6f);
    }

    // a traced dress draws its motif as shapes in the lists (no picture); a picture traced to a fallback draws none
    {
        const char* kDress = R"({"name": "t", "rows": [{"meter": "shield", "shapes": [[-0.5, -1.2, 0.5, -1.2, 0.5, 1.4, -0.5, 1.4]],
                                 "lean": 0.8, "gapPx": 3, "motifs": [{"trace": true, "minStrokePx": 2, "contrastMin": 3}]}]})";
        archdress::Dress dz;
        std::string why;
        CHECK(archdress::Read(kDress, dz, why));
        CHECK(!dz.rows.empty() && dz.rows[0].motifs.size() == 1 && dz.rows[0].motifs[0].trace);
        reticlelook::Look look;
        look.shield.ok = true, look.shield.tone = 0x8787FF, look.shield.tile = 0;
        reticlelook::Tile tile;
        tile.tex = "ring", tile.w = tile.h = 64, tile.argb = Picture(64, [](float x, float y) { return Ring(x, y, 0.38f, 0.03f); });
        tile.light = 0.1f, tile.trace = Make(tile.argb.data(), 64, 64);
        look.tiles.push_back(tile);
        reticlemodel::Model m;
        m.flying = true, m.shield = 0.6f, m.hull = 1, m.shieldUp = true, m.power = 0.8f, m.speed = 80, m.throttle = 0.6f;
        int cells = 0, drawnCells = 0;
        auto overOf = [&](const reticlelook::Look& lk) {
            reticleview::State st;
            reticleview::Out out;
            reticleview::Settings set;
            set.dress = &dz;
            for (int f = 0; f < 3; ++f)
                reticleview::Build(m, &lk, {1920, 1080, 1, nullptr}, set, {100.0 + f}, 1, st, out);
            CHECK(out.list.pictures.empty()); // (traced: no picture, the game draws it as the bench does)
            cells = out.motifCells[0], drawnCells = out.motifDrawn[0];
            return out.list.over.size();
        };
        const size_t withRing = overOf(look);
        CHECK(cells > 0 && drawnCells == cells); // (every cell its ring: none empty at 1920)
        look.tiles[0].trace = motiftrace::Trace();
        look.tiles[0].trace.done = true, look.tiles[0].trace.fallback = "blank";
        const size_t withNone = overOf(look);
        CHECK(withRing > withNone);
        CHECK(cells == 0); // (a blank picture: no motif drawn, none counted)
        look.tiles[0].trace.fallback = "noise"; // (light with no shape: the soft glow in every cell)
        CHECK(overOf(look) > withNone && cells > 0 && drawnCells == cells);
        // a trace whose only line is shorter than two stroke widths at this size does not read there: the soft glow in
        // every cell, never an empty one
        look.tiles[0].trace = motiftrace::Trace();
        look.tiles[0].trace.done = true, look.tiles[0].trace.kind = "lines";
        motiftrace::Element dot;
        dot.pts = {0.5f, 0.5f, 0.51f, 0.5f}, dot.width = 0.02f, dot.length = 0.01f, dot.weight = 1;
        look.tiles[0].trace.elems.push_back(dot);
        overOf(look);
        CHECK(cells > 0 && drawnCells == cells);
        // a MATERIAL (a smoke card): drawn as its picture by default (no shapes counted); its puffs only when asked
        // (Motif::material, the bench's --motif-material on)
        look.tiles[0].trace = motiftrace::Trace();
        look.tiles[0].trace.done = true, look.tiles[0].trace.kind = "material";
        look.tiles[0].trace.field.resize(static_cast<size_t>(motiftrace::kGrid * motiftrace::kGrid));
        for (int y = 0; y < motiftrace::kGrid; ++y)
            for (int x = 0; x < motiftrace::kGrid; ++x)
                look.tiles[0].trace.field[static_cast<size_t>(y * motiftrace::kGrid + x)] = 0.5f + 0.5f * std::sin(0.7f * x) * std::sin(0.9f * y);
        {
            reticleview::State st;
            reticleview::Out out;
            reticleview::Settings set;
            set.dress = &dz, set.pictures = true;
            for (int f = 0; f < 3; ++f)
                reticleview::Build(m, &look, {1920, 1080, 1, nullptr}, set, {100.0 + f}, 1, st, out);
            CHECK(!out.list.pictures.empty() && out.motifCells[0] == 0);
        }
        dz.rows[0].motifs[0].material = true;
        overOf(look);
        CHECK(cells > 0 && drawnCells == cells);
    }
}
