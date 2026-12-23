// modules\hud\src\h2\h2_lookfile.h: a draft's lines over a look file (the live editor, WP2 step 3; the `draft` row): a line
// stands in the place of the file's same line (so a look copied below it takes the draft's value), a new one joins its look,
// a new look joins at the end; a refusal names the draft's own line; twice in the draft, or a second draft row, refused. A
// draft row is read only when the reader is asked to (Drafts::Read, the bench's); by default (the game's) it is refused.
// Read through a part's ReadLook (the damage meter's: one `set` row, its id the first three cells).
#include "../../modules/hud/src/h2/h2_damage.h"

#include "test.h"

#include <string>

void Test_h2_lookfile()
{
    using namespace h2;
    const std::string file = "look\tbase\t-\tthe test's\nset\tbase\tcells\t8\nlook\tcopy\tbase\ta copy below\n";
    const Drafts read = Drafts::Read;
    DamageLook r;
    std::string why;
    CHECK(ReadLook(file, "", r, why) && r.cells == 8);
    // not asked (the default, as the game reads): a draft row refused, its line named, the look as it was
    why.clear();
    r.cells = 8;
    CHECK(!ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t5\n", "", r, why) && r.cells == 8 && why.find("line 4") != std::string::npos &&
          why.find("takes none") != std::string::npos);
    CHECK(!ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t5\n", "", r, why, Drafts::Refused) && r.cells == 8);
    // asked: the same line in its place, so the copy made below it takes it too
    CHECK(ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t5\n", "", r, why, read) && r.cells == 5);
    CHECK(ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t5\n", "copy", r, why, read) && r.cells == 5);
    // a line the file has not: after its look's last line; a new look: at the end
    CHECK(ReadLook(file + "draft\td.tsv\nset\tbase\tfam\tframe\n", "", r, why, read) && r.cells == 8 && r.fam == kFamFrame);
    CHECK(ReadLook(file + "draft\td.tsv\nlook\tnew\tbase\nset\tnew\tcells\t3\n", "new", r, why, read) && r.cells == 3);
    // refused, the draft's line named
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t5\nset\tbase\tcells\t0\n", "", r, why, read) &&
          why.find("draft d.tsv line 2") != std::string::npos);
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t0\n", "", r, why, read) && why.find("draft d.tsv line 1") != std::string::npos);
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t5\ndraft\te.tsv\n", "", r, why, read) && why.find("a second draft row") != std::string::npos);
    why.clear();
    CHECK(!ReadLook(file + "draft\n", "", r, why, read) && !why.empty());
    // the file's own lines twice: refused as ever, asked or not
    why.clear();
    CHECK(!ReadLook(file + "set\tbase\tcells\t5\n", "", r, why) && why.find("line 4") != std::string::npos);
    CHECK(!ReadLook(file + "set\tbase\tcells\t5\n", "", r, why, read));
    // `gone <row> <the cells that name a line>`: in a draft only, the file's same line taken out (the look's built value
    // again: cells 10, h2_damage.h), its copy below too
    r = DamageLook();
    CHECK(ReadLook(file + "draft\td.tsv\ngone\tset\tbase\tcells\n", "", r, why, read) && r.cells == DamageLook().cells && r.cells != 8);
    CHECK(ReadLook(file + "draft\td.tsv\ngone\tset\tbase\tcells\n", "copy", r, why, read) && r.cells == DamageLook().cells);
    // in the approved file itself (no draft row above it): refused, asked or not
    why.clear();
    CHECK(!ReadLook(file + "gone\tset\tbase\tcells\n", "", r, why, read) && why.find("line 4") != std::string::npos);
    CHECK(!ReadLook(file + "gone\tset\tbase\tcells\n", "", r, why));
    // not asked (the game): the draft refused whole, gone and all
    CHECK(!ReadLook(file + "draft\td.tsv\ngone\tset\tbase\tcells\n", "", r, why));
    // naming no line of the approved file, or naming it by fewer or more cells than its id: refused, the draft's line named
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\ngone\tset\tbase\tfam\n", "", r, why, read) && why.find("draft d.tsv line 1") != std::string::npos &&
          why.find("no such line") != std::string::npos);
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\ngone\tset\tbase\n", "", r, why, read) && why.find("the row is: gone") != std::string::npos);
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\ngone\tset\tbase\tcells\t8\n", "", r, why, read) && why.find("the row is: gone") != std::string::npos);
    // a clash: the line gone and given in the same draft, in either order, or gone twice - refused
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\ngone\tset\tbase\tcells\nset\tbase\tcells\t5\n", "", r, why, read) && why.find("draft d.tsv line 2") != std::string::npos);
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\nset\tbase\tcells\t5\ngone\tset\tbase\tcells\n", "", r, why, read) && why.find("draft d.tsv line 2") != std::string::npos);
    why.clear();
    CHECK(!ReadLook(file + "draft\td.tsv\ngone\tset\tbase\tcells\ngone\tset\tbase\tcells\n", "", r, why, read) && why.find("draft d.tsv line 2") != std::string::npos);
}
