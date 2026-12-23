// core\game\screens\jettison_rules.h (pure): the jettison panel's JETTISON (audit 178_ U2), in the order of the game's
// JettisonAcceptButton branch 0x47A9F2: the panel hides first, then the silent checks, then the throw.
#include "test.h"

#include "game/screens/jettison_rules.h"

using namespace jettisonrules;

namespace
{
Ask Ready()
{
    Ask a;
    a.read = true;
    a.row = 2, a.item = true, a.player = true;
    a.count = 1, a.stack = 15; // (U0's case: 1 of 15)
    return a;
}
} // namespace

void Test_jettison_rules()
{
    // the ready press throws; May lets it through
    CHECK(Decide(Ready()) == kThrow);
    CHECK(May(Ready()) == 0);
    // nothing read: refused by May (the runner does nothing), Decide agrees
    Ask a;
    CHECK(May(a) == kNotRead && Decide(a) == kNotRead);
    // the game's silent checks: the panel hides, nothing more - May does NOT refuse them (the game's button still hides its panel)
    a = Ready(), a.row = -1;
    CHECK(Decide(a) == kHideOnly && May(a) == 0);
    a = Ready(), a.busy = true;
    CHECK(Decide(a) == kHideOnly && May(a) == 0);
    a = Ready(), a.item = false;
    CHECK(Decide(a) == kHideOnly);
    a = Ready(), a.mounted = true;
    CHECK(Decide(a) == kHideOnly && May(a) == 0);
    a = Ready(), a.player = false; // (docked: no player object)
    CHECK(Decide(a) == kHideOnly && May(a) == 0);
    // the game's order: a silent check comes before the count (a mounted item with a bad count only hides the panel)
    a = Ready(), a.mounted = true, a.count = 0;
    CHECK(Decide(a) == kHideOnly);
    // the count: 1..the stack throws; outside goes to the window's own button
    a = Ready(), a.count = 15;
    CHECK(Decide(a) == kThrow);
    a = Ready(), a.count = 16;
    CHECK(Decide(a) == kToWindow);
    a = Ready(), a.count = 0;
    CHECK(Decide(a) == kToWindow);
    a = Ready(), a.count = -3;
    CHECK(Decide(a) == kToWindow);
    a = Ready(), a.count = 1, a.stack = 1;
    CHECK(Decide(a) == kThrow);
    a = Ready(), a.stack = 0;
    CHECK(Decide(a) == kToWindow);
    // row 0 is a row (only -1 is none)
    a = Ready(), a.row = 0;
    CHECK(Decide(a) == kThrow);
}
