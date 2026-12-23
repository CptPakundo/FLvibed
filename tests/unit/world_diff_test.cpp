// The differential world's rows (tools\bench\world\diffrows.h, bench R2-1): `flworld diff` compares route 1's rows (the
// install's DLLs, the truth) with route 2's (a rebuild's), field by field. A row route 2 lacks is "unreached", a row only it
// has counts against it, a repeated (verb, field) pairs copy by copy, and the table is per verb family.
#include "test.h"

#include "../../tools/bench/world/diffrows.h"

void Test_world_diff()
{
    using namespace worlddiff;

    // parse: only "D\t" lines with verb, field and value; the value keeps its own tabs; CR dropped
    const std::vector<Row> p = Parse("route 1: the DLLs from x\nD\tbuy:0x1\tcash\t100\r\nD\tbad\nD\tload\tcargo\ta\tb\nS\tbuy_us_mean\t2.0\n");
    CHECK(p.size() == 2);
    CHECK(p[0].verb == "buy:0x1" && p[0].field == "cash" && p[0].value == "100");
    CHECK(p[1].value == "a\tb");
    CHECK(Parse("").empty());
    CHECK(Family("buy:0x96F89B89") == "buy" && Family("load") == "load" && Family("mount:a@b:c") == "mount");

    // compare: equal, different, unreached, extra
    const std::vector<Row> truth = {{"load", "cash", "1000"}, {"buy:0x1", "cash", "985"}, {"buy:0x1", "cargo", "34:0x1x1"}, {"sell:0x1", "cash", "1000"}};
    const std::vector<Row> same = truth;
    Result r = Compare(truth, same);
    CHECK(r.fields == 4 && r.equal == 4 && r.diverged.empty());
    CHECK(r.families.size() == 3 && r.families[0].family == "load" && r.families[1].family == "buy" && r.families[1].fields == 2);

    const std::vector<Row> other = {{"load", "cash", "1000"}, {"buy:0x1", "cash", "984"}, {"buy:0x1", "cargo", "34:0x1x1"}, {"extra:1", "x", "y"}};
    r = Compare(truth, other);
    CHECK(r.fields == 5 && r.equal == 2);
    CHECK(r.diverged.size() == 3);
    CHECK(r.diverged[0].verb == "buy:0x1" && r.diverged[0].field == "cash" && r.diverged[0].truth == "985" && r.diverged[0].other == "984");
    CHECK(r.diverged[1].verb == "sell:0x1" && r.diverged[1].other == "(not reached)");
    CHECK(r.diverged[2].verb == "extra:1" && r.diverged[2].truth == "(not in route 1)");
    CHECK(r.families[2].family == "sell" && r.families[2].unreached == 1 && r.families[2].equal == 0);
    CHECK(r.families.back().family == "extra" && r.families.back().fields == 1);

    // a repeated (verb, field) pairs copy by copy, in order
    r = Compare({{"v", "f", "1"}, {"v", "f", "2"}}, {{"v", "f", "1"}, {"v", "f", "3"}});
    CHECK(r.equal == 1 && r.diverged.size() == 1 && r.diverged[0].truth == "2" && r.diverged[0].other == "3");
    r = Compare({{"v", "f", "1"}, {"v", "f", "2"}}, {{"v", "f", "1"}});
    CHECK(r.equal == 1 && r.diverged.size() == 1 && r.diverged[0].other == "(not reached)");

    // nothing reached: every field unreached, none equal
    r = Compare(truth, {});
    CHECK(r.fields == 4 && r.equal == 0 && r.diverged.size() == 4);

    // the client calls folded
    Trace t;
    CHECK(t.Take() == "(none)");
    t.Add("SetCash"), t.Add("SetCash"), t.Add("SetCash"), t.Add("SetEquipment"), t.Add("SetCash");
    CHECK(t.Take() == "SetCash*3 SetEquipment SetCash");
    CHECK(t.Take() == "(none)");
}
