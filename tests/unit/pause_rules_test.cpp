// core\game\screens\pause_rules.h (pure): the pause menu's codes per context, its Save gate, the opener's refusals in the
// game's order, the press rule and the Escape path (audit 176_ U1; 82c 2a-2c).
#include "test.h"

#include "../../core/game/screens/pause_rules.h"

#include <cstring>

using namespace pauserules;

static bool Same(const int* a, int na, const int* b, int nb)
{
    if (na != nb)
        return false;
    for (int i = 0; i < na; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}

void Test_pause_rules()
{
    // the Save gate: single player, docked and no scene, all three
    CHECK(SaveAllowed(true, true, true));
    CHECK(!SaveAllowed(false, true, true));
    CHECK(!SaveAllowed(true, false, true));
    CHECK(!SaveAllowed(true, true, false));

    // the codes 0x4A6BA0 builds
    int c[kSlots] = {};
    static const int kSp[] = {1, 2, 3, 4, 5}, kSpNoSave[] = {1, 3, 4, 5}, kMp[] = {1, 6, 7, 4, 5};
    CHECK(Same(c, ContextCodes(true, true, c), kSp, 5));
    CHECK(Same(c, ContextCodes(true, false, c), kSpNoSave, 4));
    CHECK(Same(c, ContextCodes(false, false, c), kMp, 5));
    CHECK(Same(c, ContextCodes(false, true, c), kMp, 5)); // (multiplayer never offers Save)

    // the opener's refusals, in its order
    OpenGates g;
    CHECK(OpenRefused(g) == OpenRefusal::None);
    g.menuOpen = true;
    CHECK(OpenRefused(g) == OpenRefusal::AlreadyOpen);
    g.cursorShown = true; // in a menu with no base and no ship
    CHECK(OpenRefused(g) == OpenRefusal::NoPlayer);
    g.playerObject = true;
    CHECK(OpenRefused(g) == OpenRefusal::AlreadyOpen);
    g.playerObject = false, g.playerBase = 0xC0000000u; // the top two bits are not a base
    CHECK(OpenRefused(g) == OpenRefusal::NoPlayer);
    g.playerBase = 0x12345u;
    CHECK(OpenRefused(g) == OpenRefusal::AlreadyOpen);
    g.worldLoading = true;
    CHECK(OpenRefused(g) == OpenRefusal::WorldLoading);
    g.pauseCount = 1;
    CHECK(OpenRefused(g) == OpenRefusal::Modal);
    g.uiBusy = true;
    CHECK(OpenRefused(g) == OpenRefusal::UiBusy);

    // a press: the window's own slots first, then the mode
    CHECK(CodeMay(kSp, 5, kSave, true, true) == kMay);
    CHECK(CodeMay(kSp, 5, kSave, true, false) == kSaveNotNow); // a Save slot left standing after the context changed
    CHECK(CodeMay(kSpNoSave, 4, kSave, true, true) == kNoSlot);
    CHECK(CodeMay(kSpNoSave, 4, kResume, true, false) == kMay);
    CHECK(CodeMay(kMp, 5, kResume, false, false) == kMay);
    CHECK(CodeMay(kMp, 5, kLeave, false, false) == kMay);
    CHECK(CodeMay(kMp, 5, kLoad, false, false) == kNoSlot);
    CHECK(CodeMay(kMp, 5, kLeave, true, false) == kWrongMode); // a multiplayer slot read in single player
    CHECK(CodeMay(kSp, 5, kLoad, false, false) == kWrongMode);
    CHECK(CodeMay(kSp, 5, 0, true, true) == kNoSlot);

    // Escape = code 1 (0x4A7070 -> 0x4A7210(1)), the Resume button's code
    static_assert(kCancelCode == kResume && kResume == 1, "Escape is code 1");
    CHECK(CodeMay(kSp, 5, kCancelCode, true, false) == kMay && CodeMay(kMp, 5, kCancelCode, false, false) == kMay);
    CHECK(!strcmp(CodeName(kLeave), "leave") && !strcmp(CodeName(99), "?"));
    CHECK(!strcmp(OpenRefusalName(OpenRefusal::Modal), "a modal window holds the pause count"));
}
