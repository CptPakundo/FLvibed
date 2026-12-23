// modules\hud\src\h2\h2_damage.*: a damaged part's health is its thin meter under its name (the maintainer, 12 Dec, OW 1810: "A:
// thin meter under"): its numbers as built, read from a look file by name and family word, refused past their ends; the words of
// the percent it replaced (shows, turn_s) refused - no look file keeps them.
#include "../../modules/hud/src/h2/h2_damage.h"

#include "test.h"

#include <string>

void Test_h2_damage()
{
    using namespace h2;
    const DamageLook k;
    CHECK(k.cells == 10 && k.thick == 4.0f && k.off == 2.0f);
    CHECK(k.fam == kFamHull && k.low == kFamRed);
    const std::string look = "look\tbase\t-\tthe test's\n";
    DamageLook r;
    std::string why;
    CHECK(ReadLook(look, "", r, why) && r.cells == 10);
    CHECK(ReadLook(look + "set\tbase\tcells\t5\nset\tbase\tfam\tframe\n", "", r, why) && r.cells == 5 && r.fam == kFamFrame);
    why.clear();
    CHECK(!ReadLook(look + "set\tbase\tcells\t0\n", "", r, why) && !why.empty());
    why.clear();
    CHECK(!ReadLook(look + "set\tbase\tthick\t0\n", "", r, why) && !why.empty());
    why.clear();
    CHECK(!ReadLook(look + "set\tbase\tshows\tpercent\n", "", r, why) && !why.empty());
    why.clear();
    CHECK(!ReadLook(look + "set\tbase\tturn_s\t2.5\n", "", r, why) && !why.empty());
}
