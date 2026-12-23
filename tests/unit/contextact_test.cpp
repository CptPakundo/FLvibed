// core\game\contextact.h: what the context button does is what its prompt, the legend and the badge name, and a goto among them only where the game's
// own answer (the maneuver bar's picture of it, handed in) takes one.
#include "../../core/game/contextact.h"
#include "test.h"

void Test_contextact()
{
    using namespace contextact;
    int asked = 0;
    const auto of = [&](const Seen& s, bool possible) { return Of(s, [&] { return ++asked, possible; }); };
    // a target at rest, one that flies (the bar's goto grey), one held in a trade lane (grey as well): the row and what is offered agree in each
    struct
    {
        const char* what;
        bool possible;
    } const ships[] = {{"at rest", true}, {"flying", false}, {"in a trade lane", false}};
    for (const auto& ship : ships)
    {
        const Does does = of({true, false, false, false}, ship.possible);
        CHECK((does == Does::Goto) == ship.possible && (ship.possible || does == Does::Nothing));
        CHECK(of({true, false, false, true}, ship.possible) == does); // (loot near by takes nothing from the target)
    }
    CHECK(asked == 6);
    // what does not hang on it never asks the game
    asked = 0;
    for (const bool possible : {true, false})
    {
        CHECK(of({true, true, false, false}, possible) == Does::Dock);
        CHECK(of({true, false, true, true}, possible) == Does::Tractor);
        CHECK(of({false, false, false, true}, possible) == Does::TractorNearest);
        CHECK(of({false, false, false, false}, possible) == Does::Nothing);
    }
    CHECK(asked == 0);
}
