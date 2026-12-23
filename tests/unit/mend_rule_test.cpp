// The repair window's charge rule (core\game\mend_rule.h, the copy dealers::Mends runs) against the game's own window: each row of
// tests\unit\fixtures\mend_window.tsv holds the inputs read in a bench world and the charge the game's window listed for them
// (docs\STOPGAPS.md: the repair copy's row). A single-precision difference from the game's x87 shows here as a row off by 1.
#include "../../core/game/mend_rule.h"

#include <cstdlib>
#include <sstream>
#include <string>

#include "test.h"

void Test_mend_rule()
{
    const std::vector<std::string> lines = ReadLines(g_test.fixtures + "\\mend_window.tsv");
    int rows = 0;
    for (const std::string& line : lines)
    {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream in(line);
        int kind = -1, count = 0, window = -1;
        float health = 0, basis = 0, scale = 0;
        in >> kind >> health >> basis >> scale >> count >> window;
        CHECK(!in.fail());
        const int rule = kind == 0   ? mendrule::Hull(health, basis, scale)
                         : kind == 1 ? mendrule::Group(health, static_cast<int>(basis), scale)
                                     : mendrule::Item(basis, scale, health, count);
        CHECK(rule == window);
        ++rows;
    }
    CHECK(rows >= 5); // (the fixture read: a missing file is no pass)
    // the floors the window keeps: a damaged hull at 0 charges 1, an undamaged one nothing; an item or a group at least 1
    CHECK(mendrule::Hull(0.9999999f, 1.0f, 0.33f) == 1);
    CHECK(mendrule::Hull(1.0f, 1100.0f, 0.33f) == 0);
    CHECK(mendrule::Item(1.0f, 0.3f, 0.99f, 1) == 1);
    CHECK(mendrule::Group(0.999f, 1, 0.33f) == 1);
}
