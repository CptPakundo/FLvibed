// The dealer's item card after a purchase that sold the good out (core\game\itemcard_rules.h; the fork's CB-168).
#include "game/itemcard_rules.h"

#include "test.h"

void Test_itemcard_rules()
{
    using namespace itemcard;
    Slid s;
    const Row plain{10, 2, 0, false, false};
    CHECK(!s.Hides(plain, 1000)); // nothing bought
    // bought, more of it left: its own card stays
    CHECK(!s.Hides({10, 2, 10, true, false}, 1000));
    // bought to the last one: the next good stands in the row until the answer
    CHECK(s.Hides({11, 2, 10, true, true}, 1100));
    CHECK(s.Hides({11, 2, 10, true, true}, 1200));
    // the player chose another row meanwhile: his card
    CHECK(!s.Hides({12, 3, 10, true, true}, 1300));
    CHECK(!s.Hides({11, 2, 10, true, true}, 1350)); // ...and back: this row by his own choice now
    // the answer: the game's selection again
    CHECK(!s.Hides({11, 2, 10, false, true}, 1400));
    // the next purchase counts anew; an answer that never comes keeps no card away
    CHECK(s.Hides({12, 2, 11, true, true}, 9000));
    CHECK(s.Hides({12, 2, 11, true, true}, 9000 + kAnswerMs - 1));
    CHECK(!s.Hides({12, 2, 11, true, true}, 9000 + kAnswerMs));
}
