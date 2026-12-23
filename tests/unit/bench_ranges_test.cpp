// HUD 2's state fields and their ranges (tools\bench\state_ranges.h, state_ranges.tsv; audit 321_ B5): the parser, the
// pattern match, the verdicts, a member set's judgement, and the lint over the shipped table and the structs' every field:
// every field has a row, every row decides a field, every range reads, a row's unit fits its fields' kind (the check that
// `flbench fields --lint` runs over recordings too). Also the generators (stategen.h): each one's sets name fields with rows.
#include "test.h"

#include "../../tools/bench/stategen.h"

#include <fstream>
#include <sstream>

void Test_bench_ranges()
{
    using namespace benchranges;
    // ---- the ranges
    Range r;
    CHECK(ParseRange("-1|0..1", r, true) && r.spans.size() == 2 && r.Holds(-1) && r.Holds(0.5) && !r.Holds(-0.5) && !r.Holds(1.5));
    CHECK(ParseRange("any", r, false) && r.any && r.Holds(1e30));
    CHECK(ParseRange("derived", r, true) && r.derived && !ParseRange("derived", r, false)); // (only a play range is derived)
    CHECK(ParseRange("options", r, false) && r.options);
    CHECK(!ParseRange("2..1", r, true) && !ParseRange("", r, true) && !ParseRange("1..", r, true) && !ParseRange("a", r, true));
    CHECK(ParseRange("3", r, true) && r.Holds(3) && !r.Holds(3.5) && r.Text() == "3");
    // ---- the patterns
    CHECK(Match("st.m.threats.#.name", "st.m.threats.7.name") && Match("st.m.threats.#.name", "st.m.threats.10.name"));
    CHECK(!Match("st.m.threats.#.name", "st.m.threats.x.name") && !Match("st.m.threats.#.name", "st.m.threats..name"));
    CHECK(Match("st.m.*.btn", "st.m.held.1.prompts.0.btn") && !Match("st.m.*.btn", "st.m.btn"));
    CHECK(Match("*.parts.opt.*", "in.parts.opt.hud_scale") && Match("st.*", "st.t") && !Match("st.*", "in.dt"));
    // ---- a table: the first row decides, a malformed row is an error, the kinds fit
    Table t = ParseTable("# c\nst.m.hull\tany\t-1|0..1\tshare\tsrc\nst.m.*\t0..1\t0..1\tbool\tsrc\nbad\tany\n st.x\t2..1\tany\tu\ts\n");
    CHECK(t.rows.size() == 2 && t.errors.size() == 2);
    CHECK(Find(t, "st.m.hull") == &t.rows[0] && Find(t, "st.m.kbm") == &t.rows[1] && !Find(t, "in.dt"));
    Leaf hull{"st.m.hull", 'f', 0.5}, odd{"st.m.hull", 'f', -0.5}, bit{"st.m.kbm", 'b', 1}, num{"st.m.speed", 'f', 3}, wide{"st.m.alert", 'w', 0, "X"};
    CHECK(Judge(t, Find(t, hull.path), hull) == Verdict::Play && Judge(t, Find(t, odd.path), odd) == Verdict::NotInPlay);
    CHECK(Judge(t, Find(t, bit.path), bit) == Verdict::Play && Judge(t, nullptr, bit) == Verdict::NoRow);
    Lint l = LintLeaves(t, {hull, bit, num, wide});
    CHECK(l.kind.size() == 2 && l.noRow.empty() && !l.Pass()); // (the bool row took a number and a text)
    {
        Leaf big{"st.m.kbm", 'b', 3};
        CHECK(LintLeaves(t, {big, hull}).invalid.size() == 1);
    }
    // a member set: within play, outside play (marked), outside valid (refused), no field, no row
    {
        std::string refuse;
        CHECK(JudgeSet(t, {hull, bit}, "st.m.hull", "0.4", refuse).empty() && refuse.empty());
        CHECK(JudgeSet(t, {hull, bit}, "st.m.hull", "-0.5", refuse).find("not reachable in play") != std::string::npos && refuse.empty());
        JudgeSet(t, {hull, bit}, "st.m.kbm", "2", refuse);
        CHECK(refuse.find("outside what the code takes") != std::string::npos);
        JudgeSet(t, {hull, bit}, "st.m.nothing", "1", refuse);
        CHECK(refuse.find("no field") != std::string::npos);
        JudgeSet(t, {hull, bit}, "st.m.hull", "x", refuse);
        CHECK(refuse.find("not a number") != std::string::npos);
    }
    // an options row: the options page's row of the leaf's name
    {
        Table o = ParseTable("in.parts.opt.*\tany\toptions\tsetting\tui_meta\n");
        benchgen::UseOptions(o);
        Leaf scale{"in.parts.opt.hud_opacity", 'i', 100}, wild{"in.parts.opt.hud_opacity", 'i', 1000}, none{"in.parts.opt.no_such_row", 'i', 0};
        CHECK(Judge(o, &o.rows[0], scale) == Verdict::Play && Judge(o, &o.rows[0], wild) == Verdict::NotInPlay);
        CHECK(Judge(o, &o.rows[0], none) == Verdict::NoRow);
    }

    // ---- the shipped table over every field the structs have
    const std::string root = g_test.fixtures + "\\..\\..\\..";
    std::ifstream f(root + "\\tools\\bench\\state_ranges.tsv", std::ios::binary);
    CHECK(f.good());
    if (!f.good())
        return;
    std::stringstream ss;
    ss << f.rdbuf();
    Table shipped = ParseTable(ss.str());
    benchgen::UseOptions(shipped);
    for (const std::string& e : shipped.errors)
        fprintf(stderr, "state_ranges.tsv: %s\n", e.c_str());
    CHECK(shipped.errors.empty());
    auto in = std::make_unique<hud2::FrameIn>();
    auto draw = std::make_unique<hud2::DrawIn>();
    auto st = std::make_unique<hud2::FrameState>();
    const std::vector<Leaf> leaves = LeavesOf(*in, *draw, *st);
    CHECK(leaves.size() > 1000);
    Lint all = LintLeaves(shipped, leaves);
    for (const std::string& s : all.noRow)
        fprintf(stderr, "state_ranges.tsv: no range for %s\n", s.c_str());
    for (const std::string& s : all.stale)
        fprintf(stderr, "state_ranges.tsv: %s decides no field\n", s.c_str());
    for (const std::string& s : all.kind)
        fprintf(stderr, "state_ranges.tsv: %s\n", s.c_str());
    CHECK(all.noRow.empty() && all.stale.empty() && all.kind.empty());

    // ---- the generators: every set names a field with a row, and a valid value
    hud2::Model m;
    m.nThreats = 2, m.nMarks = 1, m.notice.nItems = 1;
    benchgen::Texts texts{{"base", "A Base"}, {"faction", "A Faction"}, {"system", "Sys"}, {"good", "Good"}, {"ship", "Ship"}, {"resources", "Do it."}};
    for (const benchgen::Gen& g : benchgen::List())
    {
        benchgen::Sets sets;
        std::string why;
        CHECK(benchgen::Make(g.name, m, texts, sets, why) && !sets.empty());
        for (const auto& kv : sets)
        {
            std::string refuse;
            JudgeSet(shipped, leaves, kv.first, kv.second, refuse);
            if (!refuse.empty())
                fprintf(stderr, "generator %s: %s\n", g.name.c_str(), refuse.c_str());
            CHECK(refuse.empty());
        }
    }
    benchgen::Sets none;
    std::string why;
    CHECK(!benchgen::Make("longest", m, {}, none, why) && why.find("texts.tsv") != std::string::npos);
    CHECK(!benchgen::Make("no_such", m, texts, none, why));
    benchgen::Make("longest", m, texts, none, why);
    bool upper = false;
    for (const auto& kv : none)
        upper |= kv.first == "st.m.where" && kv.second == "SYS";
    CHECK(upper);
}
