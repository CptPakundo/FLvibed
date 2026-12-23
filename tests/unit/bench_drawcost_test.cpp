// The bench's cost numbers (tools\bench\drawcost.h; audit 164_ bundle 9 idea 2): draws per non-empty layer, vertices, the
// blended area in screens (overlap counted each time), the limit's verdict, the state name of a record file.
#include "test.h"

#include "../../tools/bench/drawcost.h"

void Test_bench_drawcost()
{
    using namespace benchcost;
    // a full-screen quad (two triangles) at 100 x 50, and a quarter-screen quad over it
    const float full[] = {0, 0, 100, 0, 0, 50, 100, 0, 100, 50, 0, 50};
    const float quarter[] = {0, 0, 50, 0, 0, 25, 50, 0, 50, 25, 0, 25};
    Cost c;
    AddLayer(c, full, 6, 100, 50);
    AddLayer(c, nullptr, 0, 100, 50); // an empty layer: no draw
    AddLayer(c, quarter, 6, 100, 50);
    CHECK(c.draws == 2 && c.vertices == 12);
    CHECK_NEAR(c.area, 1.25, 1e-9);
    // a clockwise triangle counts as much as an anticlockwise one
    const float cw[] = {0, 0, 0, 50, 100, 0};
    Cost d;
    AddLayer(d, cw, 3, 100, 50);
    CHECK_NEAR(d.area, 0.5, 1e-9);
    d += c;
    CHECK(d.draws == 3 && d.vertices == 15);

    Limit l;
    l.draws = 2, l.vertices = 12, l.area = 1.25;
    CHECK(Over(c, l).empty());
    l.draws = 1, l.area = 1.0;
    const std::string why = Over(c, l);
    CHECK(why.find("draws 2 > 1") != std::string::npos && why.find("blended area 1.250 > 1.000") != std::string::npos &&
          why.find("vertices") == std::string::npos);

    Measure cm;
    cm.cost = c;
    CHECK(Diff(cm, l) == "draws +1, vertices +0, area +0.250");

    // the budgets: glyph lookups and allocations over theirs, a "-" number not budgeted
    Measure m;
    m.cost = c, m.glyphs = 101, m.allocs = 15;
    Limit b;
    b.draws = -1, b.vertices = 12, b.area = -1, b.glyphs = 100, b.allocs = 15;
    CHECK(Over(m, b) == "glyph lookups 101 > 100");
    b.allocs = 14;
    CHECK(Over(m, b) == "glyph lookups 101 > 100, allocations 15 > 14");
    // the headroom: +10 % on vertices, area and glyphs (up), allocations +2, draws exact; a ratchet row none
    Measure most;
    most.cost.draws = 5, most.cost.vertices = 1000, most.cost.area = 0.5004, most.glyphs = 201, most.allocs = 12;
    const Limit h = Budget("pad_combat", 0, "*", most, false, "");
    CHECK(h.draws == 5 && h.vertices == 1100 && h.glyphs == 222 && h.allocs == 14);
    CHECK_NEAR(h.area, 0.551, 1e-9);
    const Limit r = Budget("px4_calm", -1, "px4", most, true, "over: known");
    CHECK(r.vertices == 1000 && r.glyphs == 201 && r.allocs == 12 && Over(most, r).empty());
    most.cost.vertices = 1001;
    CHECK(Over(most, r) == "vertices 1001 > 1000"); // (a ratchet: no worse than taken)
    // a part never measured gets "-" where unmeasured; a zero area reads 0.000, not -0.000
    Measure zero;
    const Limit z = Budget("kbm_ap", 1, "list", zero, false, "");
    CHECK(Row(z) == "kbm_ap\t1\tlist\t0\t0\t0.000\t-\t-\t");

    // the file: its rows, "#" lines kept as the header, the records it names; a row out of form fails closed
    const std::string file = "# HUD 2's budgets\n# records: research\\a, build\\bench\\made\\hud2\n# retake x\n" + std::string(kColumns) +
                             "\nkbm_ap\t0\t*\t3\t5000\t0.300\t250\t20\t\npx4_calm\t-1\tpx4\t5\t2268519\t3.239\t-\t-\tover: known, px4lean in progress\n";
    std::vector<Limit> rows;
    std::vector<std::string> head;
    std::string err;
    CHECK(ReadLimits(file, rows, &head, &err) && rows.size() == 2 && head.size() == 3);
    CHECK(rows[0].state == "kbm_ap" && rows[0].preset == 0 && rows[0].part == "*" && rows[0].draws == 3 && rows[0].vertices == 5000 &&
          rows[0].glyphs == 250 && rows[0].allocs == 20);
    CHECK(rows[1].preset == -1 && rows[1].glyphs == -1 && rows[1].note == "over: known, px4lean in progress");
    CHECK(Matches(rows[1], "px4_calm", -1, "px4") && !Matches(rows[0], "kbm_ap", 1, "*") && !Matches(rows[0], "kbm_ap", 0, "ring"));
    CHECK(Row(rows[1]) == "px4_calm\t-1\tpx4\t5\t2268519\t3.239\t-\t-\tover: known, px4lean in progress");
    const std::vector<std::string> recs = RecordsOf(head);
    CHECK(recs.size() == 2 && recs[0] == "research\\a" && recs[1] == "build\\bench\\made\\hud2");
    std::vector<Limit> bad;
    CHECK(!ReadLimits("kbm_ap\t0\t5\t100\t0.2\n", bad, nullptr, &err) && err.find("line 1") != std::string::npos);
    CHECK(!ReadLimits("kbm_ap\t2\t*\t5\t100\t0.2\t-\t-\n", bad));
    CHECK(!ReadLimits("kbm_ap\t0\t*\t5\tmany\t0.2\t-\t-\n", bad));

    // the parts: each cut's range to the next (the last to the end), by the tag's first word; a part's draws its layers
    {
        // two layers at 100 x 50: layer 0 a full-screen quad (6) then a quarter quad (6), layer 1 one triangle (3)
        const float l0[] = {0, 0, 100, 0, 0, 50, 100, 0, 100, 50, 0, 50, 0, 0, 50, 0, 0, 25, 50, 0, 50, 25, 0, 25};
        const float l1[] = {0, 0, 0, 50, 100, 0};
        std::vector<Cut> cuts = {{"", {0, 0}, 10}, {"ring", {0, 0}, 10}, {"ring.speed", {6, 0}, 14}, {"card.icons", {6, 0}, 20}};
        const Cut end = {"", {12, 3}, 25};
        std::map<std::string, Measure> parts;
        CHECK(Parts(cuts, end, {l0, l1}, 100, 50, parts));
        CHECK(parts.size() == 3 && parts.count("(untagged)") && parts["(untagged)"].cost.vertices == 0);
        CHECK(parts["ring"].cost.vertices == 6 && parts["ring"].glyphs == 10 && parts["ring"].cost.draws == 1);
        CHECK_NEAR(parts["ring"].cost.area, 1.0, 1e-9);
        CHECK(parts["card"].cost.vertices == 9 && parts["card"].glyphs == 5 && parts["card"].cost.draws == 2);
        CHECK_NEAR(parts["card"].cost.area, 0.75, 1e-9);
        cuts[2].counts[0] = 13; // (a cut past the end: out of order)
        std::map<std::string, Measure> bad2;
        CHECK(!Parts(cuts, end, {l0, l1}, 100, 50, bad2));
        CHECK(PartOf("") == "(untagged)" && PartOf("target.form") == "target" && PartOf("nav") == "nav");
    }
    CHECK(StateOf("kbm_combat_1280x800_f1.flstate.json") == "kbm_combat");
    CHECK(StateOf("pad_alertlistpad_3840x2160_f0.flstate.json") == "pad_alertlistpad");
    CHECK(StateOf("pad_ap") == "pad_ap");
    CHECK(StateOf("pad_turret_f2") == "pad_turret");
}
