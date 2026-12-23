// The decisions table's account (tools\bench\decided_map.h): the real tables (decided.tsv with elements_map.tsv, every decided
// and gone row, and core_map.tsv, the meter patterns' and faction looks', as `flbench core` accounts for them) judged on real HoloHUD frames of the hud2core fixtures
// (decidedmap::CoreFrame, as flbench core reads them), the base's and every house's of h2::Houses: each passes; a house's own
// rows are drawn only in its frame; an element failed on purpose (--fail) or a frame with no text is not in the scene, an
// element failed otherwise or a voice that fell back FAILS by name. Then made-up tables where one row is dropped, a part is
// missing, a pending names nothing or a condition is unknown: each FAILS by name.
#include "../../modules/hud/src/arch_dress.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_house.h"
#include "../../modules/hud/src/h2/h2_pattern.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"
#include "../../tools/bench/decided_map.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
const h2::HouseSet& Houses(); // (h2_house_test.cpp: the house files)
}

namespace
{
bool Solve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
bool Fixture(const char* name, h2::Model& m)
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
// every house voice made (the test's box face), as the bench's GDI faces make them
bool EveryVoice(void* ctx, const char*, int, int px, render::Raster& r) { return h2test::BoxFace(ctx, px, r); }
bool Has(const std::string& s, const std::string& what) { return s.find(what) != std::string::npos; }
} // namespace

void Test_bench_decided()
{
    using namespace decidedmap;
    // the real tables on real frames: every arch.pattern.* / house.* row accounted, none stale, every pending and rule named
    {
        const std::string dir = g_test.fixtures + "\\..\\..\\..\\tools\\bench\\decided\\";
        bool okT = false, okM = false;
        const Rows table = ReadTsv(dir + "decided.tsv", okT), map = ReadTsv(dir + "core_map.tsv", okM);
        CHECK(okT && okM && table.size() > 100);
        bool okE = false;
        const Rows elementsMap = ReadTsv(dir + "elements_map.tsv", okE);
        CHECK(okE);
        int inScope = 0;
        for (size_t k = 1; k < table.size(); ++k)
            inScope += table[k].size() >= 5 && (table[k][0].rfind("arch.pattern.", 0) == 0 || table[k][0].rfind("house.", 0) == 0);
        const auto waiting = std::count_if(map.begin(), map.end(), [](const auto& r) { return r.size() >= 2 && r[1] == "pending"; });
        // the known houses: the house files' rows (as flbench core reads and hands them)
        const h2::HouseSet& hs = h2test::Houses();
        std::vector<std::string> houses;
        for (const h2::HouseRow& r : hs.rows)
            houses.push_back(r.id);
        CHECK(houses.size() >= 2);
        h2::Model fight, calm, unknown;
        CHECK(Fixture("fight", fight) && Fixture("calm", calm) && Fixture("unknown", unknown));
        fight.given.situation = h2::kSitCombat; // (the file says none, which reads as calm: the contact list hidden whole, OW 1900)
        h2::FontSource src;
        src.raster = h2test::BoxFace, src.voice = EveryVoice;
        archdress::Dress dress; // (a dress row as h2_house_test's: the frame takes it, the account sees it handed in)
        dress.name = "test chevrons", dress.file = "test";
        archdress::Row row;
        row.meter = 0, row.shapes = {{-0.27f, -1, 0.27f, -1, 0.27f, 0, 0.27f, 1, -0.27f, 1, -0.27f, 0}}, row.lean = -0.95f, row.leanAbs = true;
        dress.rows.push_back(row);
        // a frame of `house` ("" the base) over a model, its dress handed in when the house's row names one; judged
        auto judge = [&](const h2::Model& model, const std::string& house, const std::vector<std::string>& fail, bool sayFail, bool dressed,
                         const h2::FontSource& fonts) {
            h2::Model m = model;
            m.given.house = house;
            h2::FrameIn in;
            in.fonts = &fonts, in.look = &h2::BaseLook(), in.archSolve = Solve, in.fail = fail, in.houses = &hs, in.area = true;
            in.layout = &ShippedLayout();
            if (dressed)
                in.dress = &dress;
            h2::Frame fr;
            std::string why;
            CHECK(fr.Build(m, in, why));
            const std::vector<std::string> said = sayFail ? fail : std::vector<std::string>();
            const Frame held = CoreFrame(fr, said, in.dress != nullptr, houses, m.target.id.Has(), false, false, "", NotHanded(in, false));
            const Account a = Judge(table, map, held, "core_map.tsv");
            // every decided and gone row accounted in the same frame, and each element it drew named with its decision
            if (fail.empty())
            {
                const Account all = Judge(table, elementsMap, held, "elements_map.tsv");
                std::string problems = all.problems;
                std::vector<std::string> approved;
                const std::string els = Elements(fr, {&all, &a}, problems, approved);
                CHECK(problems.empty() && all.rows > 100 && !Has(els, "UNACCOUNTED"));
                CHECK(Has(els, ", approved " + std::to_string(approved.size()) + "\n"));
                // of the looks, the game's own frame lacks none
                CHECK(NotHanded(in, false).size() == HandedLooks(in).size() && NotHanded(in, true).empty());
                // a look neither handed in nor said to be left out: the frame FAILS naming the look and its rows
                const std::string lacks = Judge(table, elementsMap, CoreFrame(fr, said, in.dress != nullptr, houses, m.target.id.Has(), false, false, "", {"lb"}),
                                                "elements_map.tsv").problems;
                CHECK(Has(lacks, "`edges` was not handed in, nor said to be left out; the rows it draws: nav.block") && Has(lacks, "`arch12` was not") &&
                      !Has(lacks, "`lb` was not") && Has(all.lines, "decided: nav.block | left out (edges) |"));
                if (!problems.empty())
                    fprintf(stderr, "  elements_map.tsv (house '%s'): %s\n", house.c_str(), problems.c_str());
                for (const auto& e : fr.els)
                    if (e.row && Covers(e)) // (shown with nothing to draw: no line)
                        CHECK(Has(els,std::string("element: ") + e.row->id + " | approved by "));
                // a map without one element's lines: that element is UNACCOUNTED, and the frame FAILS naming it
                std::string none;
                const Account empty;
                Elements(fr, {&empty}, none, approved);
                CHECK(fr.els.empty() || m.target.id.Has() == Has(none, "card"));
            }
            return a;
        };
        auto dressOf = [&](const std::string& house) {
            const h2::HouseRow* r = h2::HouseById(&hs, house);
            return r && !r->dress.empty();
        };
        std::vector<std::string> worn = {""};
        worn.insert(worn.end(), houses.begin(), houses.end());
        for (const std::string& house : worn)
        {
            const Account a = judge(fight, house, {}, false, dressOf(house), src);
            CHECK(a.read && a.problems.empty() && a.rows == inScope && a.rows > 100);
            if (!a.problems.empty())
                fprintf(stderr, "  core_map.tsv (house '%s'): %s\n", house.c_str(), a.problems.c_str());
            // (every row the map calls pending accounted as one: their number falls as the forms are built, 29 on 21 Dec 2026)
            CHECK(waiting > 0 && a.counts.count("pending") && a.counts.at("pending") == waiting && !a.counts.count("ABSENT"));
            CHECK(Has(a.lines, "decided: arch.pattern.source | left out (patterns) | OW 1697"));
            CHECK(Has(a.lines, "decided: house.corsairs.old | off |"));
            CHECK(Has(a.lines, "decided: house.typesteps | drawn (reference)"));
            // the house's own rows drawn only in its frame; another's never; the heavy cut only in a house's frame
            for (const std::string& other : houses)
                if (other != house)
                    CHECK(!Has(a.lines, "decided: house." + other + ".calm | drawn") && !Has(a.lines, "decided: house." + other + ".row | drawn") &&
                          Has(a.lines, "decided: house." + other + ".calm | not-in-scene (needs house:" + other + ")"));
            CHECK(Has(a.lines, house.empty() ? "decided: house.heavy | not-in-scene (needs house) (reference)" : "decided: house.heavy | drawn (reference)"));
            if (!house.empty())
                CHECK(Has(a.lines, "decided: house." + house + ".calm | drawn") && Has(a.lines, "decided: house." + house + ".face | drawn"));
        }
        // the meters' patterns handed in (the patterns plan's slice 2): a shield resolved to a picture draws its band's
        // pattern; a hull whose chain broke is not in this scene with its fallback; every meter fallen back, neither (no FAIL)
        {
            h2::Patterns pats;
            h2::PatternsOf(nullptr, "a test's reason", pats);
            auto judgeP = [&]() {
                h2::FrameIn in;
                in.fonts = &src, in.look = &h2::BaseLook(), in.archSolve = Solve, in.patterns = &pats, in.area = true;
                in.layout = &ShippedLayout();
                h2::Frame fr;
                std::string why;
                CHECK(fr.Build(fight, in, why));
                return Judge(table, map, CoreFrame(fr, {}, false, houses, fight.target.id.Has(), true, false, "", NotHanded(in, false)), "core_map.tsv");
            };
            const Account none = judgeP();
            CHECK(none.problems.empty() && Has(none.lines, "decided: arch.pattern.shield | not-in-scene (arch.pattern.shield: the shield's pattern: FALLBACK"));
            h2::PatternIn& sh = pats.meter[h2::kPatShield];
            sh.ok = true, sh.tone = 0xFF8040, sh.tile.key = "ring|test", sh.tile.tex = "ring", sh.tile.w = sh.tile.h = 8, sh.why.clear();
            sh.tile.argb.assign(64, 0xFFFFFFFFu);
            pats.print = "test";
            const Account one = judgeP();
            CHECK(one.problems.empty() && Has(one.lines, "decided: arch.pattern.shield | drawn (reference)") &&
                  Has(one.lines, "decided: arch.pattern.hull | not-in-scene (arch.pattern.hull: the hull's pattern: FALLBACK"));
            if (!one.problems.empty())
                fprintf(stderr, "  core_map.tsv (patterns): %s\n", one.problems.c_str());
        }
        const std::string li = houses[0];
        // no current target (calm): the held row's heavy cut not in this scene
        CHECK(Has(judge(calm, li, {}, false, dressOf(li), src).lines, "decided: house.heavy | not-in-scene (needs target) (reference)"));
        // a house frame whose dress did not read: its dress rows FAIL by name
        {
            const Account a = judge(fight, li, {}, false, false, src);
            CHECK(Has(a.problems, "does not draw: ") && Has(a.problems, "house." + li + ".row (arch.dress)"));
        }
        // a voice whose face could not be made (no voice source: the base face drew it): the face FAILS by name
        {
            h2::FontSource baseOnly;
            baseOnly.raster = h2test::BoxFace;
            const Account a = judge(fight, li, {}, false, dressOf(li), baseOnly);
            CHECK(Has(a.problems, "house." + li + ".face (face)") && Has(a.problems, "house.typesteps (face)"));
        }
        // failed on purpose (--fail): not in the scene with its reason, and the dress with the arch; the same failure not
        // asked for (the caller names none): FAILS
        {
            const Account a = judge(fight, li, {"arch", "card"}, true, dressOf(li), src);
            CHECK(a.problems.empty());
            if (!a.problems.empty())
                fprintf(stderr, "  --fail arch,card: %s\n", a.problems.c_str());
            CHECK(Has(a.lines, "decided: house." + li + ".calm | not-in-scene (arch: failed on purpose (--fail))"));
            CHECK(Has(a.lines, "decided: house." + li + ".row | not-in-scene (arch.dress: the arch: failed on purpose (--fail))"));
            CHECK(Has(a.lines, "decided: house.slant | not-in-scene (card: failed on purpose (--fail))"));
            const Account b = judge(fight, li, {"card"}, false, dressOf(li), src);
            CHECK(Has(b.problems, "does not draw: ") && Has(b.problems, "house.slant (card)"));
        }
        // every fact unknown: the elements hidden by their model, no text set - not in this scene, never a failure
        {
            const Account a = judge(unknown, li, {}, false, dressOf(li), src);
            CHECK(a.problems.empty());
            if (!a.problems.empty())
                fprintf(stderr, "  unknown: %s\n", a.problems.c_str());
            CHECK(Has(a.lines, "decided: house." + li + ".calm | not-in-scene (arch: "));
            CHECK(Has(a.lines, "decided: house.typesteps | not-in-scene (face: no text set)"));
        }
    }
    // made-up tables: the scope, a dropped row, a stale line, an unnamed pending, an unknown condition and disposition
    {
        const Rows table = {{"id", "element", "state", "source", "quote"},
                            {"p.a", "A", "reference", "docs\\OWNER_WORDS.md:1", "q"},
                            {"p.b", "B", "decided", "x\\y.md:2", "q"},
                            {"p.c", "C", "gone", "x\\y.md:3", "q"},
                            {"q.d", "D", "decided", "x\\y.md:4", "q"}};
        Frame f;
        f.parts = {{"arch", "holo"}, {"old", "classic"}};
        f.known = {"house:LI"};
        Rows map = {{"@scope", "prefixes=p.", "named=pending"}, {"p.a", "drawn:arch"}, {"p.b", "pending", "", "slice 2"}, {"p.c", "off"}};
        Account a = Judge(table, map, f, "m.tsv");
        CHECK(a.problems.empty() && a.rows == 3 && a.counts["drawn"] == 1 && a.counts["pending"] == 1 && a.counts["off"] == 1);
        CHECK(Has(a.lines, "decided: p.a | drawn (reference) | OW 1 | A\n") && Has(a.lines, "decided: p.b | pending | y.md:2 | B | slice 2\n"));
        CHECK(Has(Lines(a), "decided_rows: 3\ndecided_count: drawn 1, off 1, pending 1\n"));
        // a row dropped from the map
        Rows less = map;
        less.pop_back();
        CHECK(Has(Judge(table, less, f, "m.tsv").problems, "no line in m.tsv): p.c"));
        // a line with no row in scope (q.d is outside the prefixes), a pending with no note, a classic form, unknown words
        Rows bad = map;
        bad.push_back({"q.d", "pending", "", "x"});
        bad[2] = {"p.b", "pending"};
        bad[1] = {"p.a", "drawn:old"};
        a = Judge(table, bad, f, "m.tsv");
        CHECK(Has(a.problems, "q.d (not a row of the table in its scope)") && Has(a.problems, "no note naming why: p.b (pending)") &&
              Has(a.problems, "does not draw: p.a (old)"));
        bad = map;
        bad[1] = {"p.a", "drawn:arch", "when=house:XX"};
        bad[3] = {"p.c", "maybe"};
        a = Judge(table, bad, f, "m.tsv");
        CHECK(Has(a.problems, "p.a (unknown when=house:XX)") && Has(a.problems, "p.c (disposition maybe)"));
        // a condition not met: not in this scene; met: drawn
        bad[1] = {"p.a", "drawn:arch", "when=house:LI"};
        bad[3] = {"p.c", "off"};
        CHECK(Has(Judge(table, bad, f, "m.tsv").lines, "p.a | not-in-scene (needs house:LI) (reference)"));
        f.asked = {"house:LI"};
        CHECK(Has(Judge(table, bad, f, "m.tsv").lines, "p.a | drawn (reference)"));
        // a condition that waits for a look not handed in: its own answer, though the part is drawn
        f.need = {{"house:LI", "x"}};
        a = Judge(table, bad, f, "m.tsv");
        CHECK(Has(a.lines, "p.a | NOT HANDED IN (x) (reference)") && Has(a.problems, "`x` was not handed in, nor said to be left out; the rows it draws: p.a"));
        f.leftOut = {"x"};
        a = Judge(table, bad, f, "m.tsv");
        CHECK(Has(a.lines, "p.a | left out (x) (reference)") && a.problems.empty());
        f.need.clear(), f.leftOut.clear();
        // the states scope (elements_map.tsv's): only decided and gone rows
        const Rows byState = {{"@scope", "states=decided,gone"}, {"p.b", "rule"}, {"p.c", "off"}, {"q.d", "rule"}};
        a = Judge(table, byState, f, "m.tsv");
        CHECK(a.problems.empty() && a.rows == 3);
        // no scope, or a scope word it does not know: the map cannot be read
        CHECK(Has(Judge(table, {{"p.a", "rule"}}, f, "m.tsv").problems, "m.tsv cannot be read: no @scope line"));
        CHECK(Has(Judge(table, {{"@scope", "colour=red"}}, f, "m.tsv").problems, "@scope colour=red"));
        // the files: one missing is the problem alone
        const Account none = JudgeFiles(g_test.fixtures + "\\no_such_root\\", "core_map.tsv", f);
        CHECK(!none.read && Has(none.problems, "the decisions table cannot be read"));
    }
}
