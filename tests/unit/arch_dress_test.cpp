// modules\hud\src\arch_dress.h / arch_dress_read.h (the arch's dress, read by the host) and its drawing in reticle_view.cpp:
// the reader is strict and fails closed (a bad member, kind, range or outline refuses the whole dress, and an empty
// dress is no dress); no dress builds today's list (a null pointer and an absent one alike); a dress's rows replace the
// bands they name (more triangles, nothing under the bottom edge, the same inputs the same list); a row's cells take the
// band's value (an empty shield draws no lit fill); the glass's rim takes the dress's calm colour.
#include "../../modules/hud/src/arch_dress_read.h"
#include "../../modules/hud/src/reticle_view.h"

#include "test.h"

#include <cstring>

namespace
{
reticlemodel::Model Flying(float shield)
{
    reticlemodel::Model m;
    m.flying = true, m.shield = shield, m.hull = 1, m.shieldUp = true, m.power = 0.8f, m.speed = 80, m.throttle = 0.6f;
    return m;
}
const char* kDress = R"({"_about": "a note", "name": "test", "glassRim": [110, 110, 255],
  "hold": {"gate": "fire", "bandPx": 3},
  "rows": [{"meter": "shield", "shapes": [[-0.5, -1.2, 0.5, -1.2, 0.5, 1.4, -0.5, 1.4]], "lean": 0.8, "gapPx": 3,
            "motifs": [{"tex": "kioncanring", "count": 2, "floor": 0.3, "copies": 2, "copySize": 0.87, "copyV": -0.2, "stretch": 1.45, "lean": -0.5}]},
           {"meter": "hull", "shapes": [[-0.5, -1, 0.5, -1, 0.5, 1, -0.5, 1]], "lean": -0.8, "align": true},
           {"meter": "shield", "extra": true, "from": 4, "shapes": [[-0.5, 2.3, 0.5, 2.3, 0.5, 2.7, -0.5, 2.7]]}]})";
// the list's bytes (every vertex of the three lists, the texts' strings and places)
std::string Bytes(const reticleview::Out& o)
{
    std::string b;
    for (const std::vector<holo::Vtx>* l : {&o.list.dark, &o.list.light, &o.list.over})
        b.append(reinterpret_cast<const char*>(l->data()), l->size() * sizeof(holo::Vtx)), b += '|';
    for (const reticleview::Text& t : o.list.texts)
        b.append(reinterpret_cast<const char*>(t.s.data()), t.s.size() * sizeof(wchar_t)), b.append(reinterpret_cast<const char*>(&t.x), sizeof t.x);
    return b;
}
reticleview::Out Draw(const reticlemodel::Model& m, const archdress::Dress* d, double now = 5)
{
    reticleview::State st;
    reticleview::Out out;
    reticleview::Settings set;
    set.dress = d;
    reticleview::Build(m, nullptr, {1920, 1080, 1, nullptr}, set, {now}, 1, st, out);
    reticleview::Build(m, nullptr, {1920, 1080, 1, nullptr}, set, {now + 0.5}, 1, st, out);
    return out;
}
} // namespace

void Test_arch_dress()
{
    // the reader
    archdress::Dress d;
    std::string why;
    CHECK(archdress::Read(kDress, d, why));
    CHECK(d.rows.size() == 3 && d.name == "test" && d.glassRim == 0x6E6EFF && d.holdSet && d.hold.gate == 1);
    CHECK(d.RowOf(0) == &d.rows[0] && d.RowOf(1) == &d.rows[1]); // (an extra row is not the meter's band)
    CHECK(d.rows[0].motifs.size() == 1 && d.rows[0].motifs[0].count == 2 && d.rows[0].motifs[0].floor > 0.29f);
    CHECK(d.rows[0].motifs[0].copies == 2 && d.rows[0].motifs[0].stretch == 1.45f && d.rows[0].motifs[0].lean == -0.5f); // (the HoloHUD's copies)
    CHECK(d.rows[0].motifs[0].copySize == 0.87f && d.rows[0].motifs[0].copyV == -0.2f && d.rows[0].motifs[0].size == 1.6f); // (their own keys)
    CHECK(d.rows[1].align && d.rows[2].extra && d.rows[2].from == 4);
    { // the field under the rows and a row's material marks (HUD 2's arch draws both: h2_arch.cpp the glass's block, Meter)
        archdress::Dress f;
        const char* text = R"({"field": [255, 65, 47], "fieldAlpha": 0.35, "rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]],
            "marks": [{"_": "a knot", "outline": [0, 0, 0.1, 0, 0.1, 0.1], "rgb": [240, 206, 128], "alpha": 0.85, "unlit": 0.45},
                      {"outline": [0, 0, 0.1, 0, 0.1, 0.1, 0, 0.1]}]}]})";
        CHECK(archdress::Read(text, f, why));
        CHECK(f.field == 0xFF412F && f.fieldAlpha == 0.35f && d.field == 0 && d.fieldAlpha == 0); // (none named: none)
        CHECK(f.rows[0].marks.size() == 2 && f.rows[0].marks[0].outline.size() == 6 && f.rows[0].marks[0].rgb == 0xF0CE80);
        CHECK(f.rows[0].marks[0].alpha == 0.85f && f.rows[0].marks[0].unlit == 0.45f);
        CHECK(f.rows[0].marks[1].alpha == 0 && f.rows[0].marks[1].unlit == 1 && f.rows[0].marks[1].rgb == 0xFFFFFF); // (unset)
        CHECK(d.rows[0].marks.empty());
        archdress::Dress f2; // (the text's key: another text, another key; the same, the same)
        CHECK(archdress::Read(text, f2, why) && f2.textKey == f.textKey && f.textKey != d.textKey && f.textKey != 0);
    }
    { // the HoloHUD's own strength and raster: their own keys (unset: below 0 and none)
        archdress::Dress hd;
        CHECK(archdress::Read(R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "motifs": [{
            "holoClear": 0.55, "raster": "grid", "rasterPx": 3, "rasterOffPx": 1.5, "rasterDark": 0.25, "nest": 2, "nestStep": 0.4, "taper": 0.6},
            {"tex": "smokecard"}]}]})",
                              hd, why));
        const archdress::Motif &a = hd.rows[0].motifs[0], &b = hd.rows[0].motifs[1];
        CHECK(a.holoClear == 0.55f && a.alpha == 0.85f && a.white == 0.30f && a.clear == 1.0f);
        CHECK(a.raster == 3 && a.rasterPx == 3 && a.rasterOffPx == 1.5f && a.rasterDark == 0.25f && a.nest == 2 && a.nestStep == 0.4f && a.taper == 0.6f);
        CHECK(b.holoClear < 0 && b.raster == 0 && b.rasterDark == 0 && b.nest == 1 && b.taper == 0);
        CHECK(!a.warp && !b.warp && a.rasterLift == 0);
        archdress::Dress wd; // (the dots and the warp: their own keys)
        CHECK(archdress::Read(R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "motifs": [{"raster": "dots", "rasterLift": 0.4,
            "warp": true}]}]})",
                              wd, why));
        CHECK(wd.rows[0].motifs[0].raster == 4 && wd.rows[0].motifs[0].rasterLift == 0.4f && wd.rows[0].motifs[0].warp);
    }
    const char* bad[] = {
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "motifs": [{"raster": "stripes"}]}]})", // no such raster
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "motifs": [{"holoClear": 2}]}]})",       // out of range
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 1]]}]})",                                // an outline of two points
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "leen": 0.8}]})",              // an unknown member
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "lean": 9}]})",                // out of its range
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "motifs": [{"copies": 9}]}]})", // copies out of range
        R"({"rows": [{"meter": "core", "shapes": [[0, 0, 1, 0, 1, 1]]}]})",                             // no such meter
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]]}, {"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]]}]})", // two
        R"({"name": "no rows"})",
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]]}]} trailing)",
        R"({"glassRim": [300, 0, 0], "rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]]}]})",
        R"({"fieldAlpha": 2, "rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]]}]})", // the field's alpha out of 0 .. 1
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "marks": [{"outline": [0, 0, 1, 0, 0.5, 0.2, 1, 1, 0, 1]}]}]})", // concave
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "marks": [{"rgb": [1, 2, 3]}]}]})",   // a mark without its outline
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "marks": [{"outline": [0, 0, 1, 0, 1, 1], "unlit": 2}]}]})", // out of range
        R"({"rows": [{"meter": "shield", "shapes": [[0, 0, 1, 0, 1, 1]], "mark": [0, 0, 1, 0, 1, 1]}]})", // the one mark of before: refused
    };
    for (const char* b : bad)
    {
        archdress::Dress x;
        x.name = "left over";
        why.clear();
        CHECK(!archdress::Read(b, x, why) && !why.empty() && x.rows.empty() && x.name.empty());
    }
    // no dress: today's list, bit for bit (the default Settings and an explicit null alike)
    const reticlemodel::Model m = Flying(0.47f);
    {
        reticleview::State s1, s2;
        reticleview::Out o1, o2;
        reticleview::Settings set;
        set.dress = nullptr;
        for (double now : {5.0, 5.5}) // (the first frame only starts the appear)
            reticleview::Build(m, nullptr, {1920, 1080, 1, nullptr}, {}, {now}, 1, s1, o1),
                reticleview::Build(m, nullptr, {1920, 1080, 1, nullptr}, set, {now}, 1, s2, o2);
        CHECK(o1.drawn && Bytes(o1) == Bytes(o2));
    }
    // a dress: other triangles, the same inputs the same list, nothing under the bottom edge
    const reticleview::Out plain = Draw(m, nullptr), dressed = Draw(m, &d), again = Draw(m, &d);
    CHECK(dressed.drawn && Bytes(dressed) != Bytes(plain) && Bytes(dressed) == Bytes(again));
    float lowest = 0;
    for (const std::vector<holo::Vtx>* l : {&dressed.list.dark, &dressed.list.light, &dressed.list.over})
        for (const holo::Vtx& v : *l)
            lowest = std::max(lowest, v.y);
    CHECK(lowest <= 1080.0f);
    CHECK(dressed.list.pictures.empty()); // (no look, no pictures: nothing to draw a motif from)
    // the value: a full shield draws more lit fill than an empty one (the cells lit to the band's own place)
    const reticleview::Out full = Draw(Flying(1.0f), &d), low = Draw(Flying(0.05f), &d);
    CHECK(full.list.dark.size() != low.list.dark.size());
    // the glass's rim in the dress's calm colour: its colour is in the light list with the dress, not without
    auto has = [](const reticleview::Out& o, uint32_t rgb) {
        for (const holo::Vtx& v : o.list.light)
            if ((v.col & 0xFFFFFF) == rgb)
                return true;
        return false;
    };
    CHECK(has(dressed, 0x6E6EFF) && !has(plain, 0x6E6EFF));
}
