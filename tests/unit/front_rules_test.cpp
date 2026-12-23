// core\game\screens\front_rules.h (pure): the front end's main menu and load screen (character select): which press the game's own
// handlers act on (audit 176_ U3; 0x5664A0 / 0x566BD0, 0x59A3D0 / 0x56C360).
#include "test.h"

#include "../../core/game/screens/front_rules.h"

using namespace frontrules;

void Test_front_rules()
{
    // the main menu's ids and actions, both ways
    CHECK(MainActionOf(0x10) == kNewGame);
    CHECK(MainActionOf(0x03) == kLoadGame);
    CHECK(MainActionOf(0x04) == kMultiplayer);
    CHECK(MainActionOf(0x0A) == kOptions);
    CHECK(MainActionOf(0x0B) == kExit);
    CHECK(MainActionOf(0x3003) == 0);
    for (int a = kNewGame; a <= kExit; ++a)
        CHECK(MainActionOf(kMainIds[MainSlotOf(a)]) == a);
    CHECK(MainSlotOf(kSelect) == -1);

    // a main menu button: shown and enabled (+0xE6), else the handler does nothing
    MainState m;
    CHECK(MainMay(m, kLoadGame) == kNoButton); // still sliding in / not built
    m.shown[MainSlotOf(kLoadGame)] = true;
    CHECK(MainMay(m, kLoadGame) == kDisabled);
    m.enabled[MainSlotOf(kLoadGame)] = true;
    CHECK(MainMay(m, kLoadGame) == kMay);
    CHECK(MainMay(m, kExit) == kNoButton);
    CHECK(MainMay(m, kSelect) == kNoAction);

    // the load screen: a select inside the rows held
    LoadState s;
    s.rows = 3;
    CHECK(LoadMay(s, kSelect, 0) == kMay);
    CHECK(LoadMay(s, kSelect, 2) == kMay);
    CHECK(LoadMay(s, kSelect, 3) == kNoRow);
    CHECK(LoadMay(s, kSelect, -1) == kNoRow);
    // its buttons: shown and enabled (+0x498)
    CHECK(LoadMay(s, kLoad, 0) == kNoButton);
    for (int b = 0; b < kLoadButtons; ++b)
        s.shown[b] = true;
    CHECK(LoadMay(s, kLoad, 0) == kDisabled);
    CHECK(LoadMay(s, kDelete, 0) == kDisabled);
    s.enabled[kBackButton] = true;
    CHECK(LoadMay(s, kBack, 0) == kMay);
    s.enabled[kLoadCharacter] = s.enabled[kDeleteCharacter] = true; // a row selected
    s.selected = 1;
    CHECK(LoadMay(s, kLoad, 0) == kMay);
    CHECK(LoadMay(s, kDelete, 0) == kMay);
    CHECK(LoadMay(s, kNewGame, 0) == kNoAction);
    // the delete question standing (+0x318): nothing of the screen's runs, the select neither (its list is hidden)
    s.asking = true;
    CHECK(LoadMay(s, kDelete, 0) == kAsking);
    CHECK(LoadMay(s, kLoad, 0) == kAsking);
    CHECK(LoadMay(s, kBack, 0) == kAsking);
    CHECK(LoadMay(s, kSelect, 0) == kAsking);

    // the names the verbs and the log use
    CHECK(std::string(ActionName(kExit)) == "exit");
    CHECK(std::string(ActionName(kBack)) == "back");
    CHECK(std::string(ActionName(99)) == "?");
    CHECK(std::string(RefusalName(kAsking)) == "the delete question stands");
}
