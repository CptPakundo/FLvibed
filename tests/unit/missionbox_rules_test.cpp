// core\game\screens\missionbox_model.h (pure): the game's stale buttons in a mission message box and their cure. Which pad button answers what:
// question_rules_test.cpp.
#include "test.h"

#include "../../core/game/screens/missionbox_model.h"

#include <cstring>

void Test_missionbox_rules()
{
    using namespace missionbox;
    CHECK(Name(-1) == nullptr);

    // The game's stale buttons (ClearControls, core\host\fixes.cpp): one heap block reused for box after box, as the run of audit
    // 191_ showed (the box at the same address, the new OK button at the old YES button's address).
    unsigned char block[0x36C];
    auto put = [&](unsigned off, unsigned v) { std::memcpy(block + off, &v, 4); };
    auto get = [&](unsigned off) { unsigned v; std::memcpy(&v, block + off, 4); return v; };
    // The handler 0x48AF30: the first field equal to the pressed control.
    auto answer = [&](unsigned control) {
        for (unsigned off : kHandlerOrder)
            if (get(off) == control)
                return off;
        return 0u;
    };
    // The builder 0x48A4C0 (mode 6 = a popup, 4 = a cargo demand; buttons = PopUpDialog's bits), writing what it writes.
    auto build = [&](bool fix, unsigned mode, unsigned buttons, unsigned base) {
        if (fix)
            ClearControls(block);
        put(0x360, mode);
        if (mode != 6)
            put(0x330, base + 1);
        put(0x334, base + 2);
        if (mode == 6 && (buttons & 1))
            put(0x350, base + 3);
        if (mode == 6 && (buttons & 2))
            put(0x354, base + 4);
        if (mode == 6 && (buttons & 4))
            put(0x358, base + 5);
        if (mode == 6 && (buttons & 8))
            put(0x330, base + 6), put(0x35C, base + 7);
        if (mode == 4)
            put(0x340, base + 8), put(0x344, base + 9), put(0x348, base + 10), put(0x34C, base + 11);
        put(0x338, base + 12);
    };
    for (int fix = 0; fix < 2; ++fix)
    {
        std::memset(block, 0xCD, sizeof block);
        // a YES / NO / LATER box, then an OK box whose OK button lands at the old YES button's address
        build(fix, 6, 1 | 2 | 4, 0x1000);
        const unsigned oldYes = get(0x350);
        build(fix, 6, 8, oldYes - 7);
        CHECK(get(0x35C) == oldYes);
        CHECK(answer(oldYes) == (fix ? 0x35Cu : 0x350u)); // without the fix: YES (1); with it: OK (8)
        // a cargo demand, then an OK box whose OK button lands at the old DROP CARGO button: a jettison without the fix
        build(fix, 4, 0, 0x2000);
        const unsigned oldDrop = get(0x340);
        build(fix, 6, 8, oldDrop - 7);
        CHECK(answer(oldDrop) == (fix ? 0x35Cu : 0x340u));
        // a YES / NO box keeps its answers either way
        build(fix, 6, 1 | 2, 0x3000);
        CHECK(answer(0x3003) == 0x350u && answer(0x3004) == 0x354u);
    }
    // only +0x330..+0x35F is cleared: the base control's fields before it and the mode / flags after it stay
    std::memset(block, 0xCD, sizeof block);
    ClearControls(block);
    CHECK(block[kControlsFirst - 1] == 0xCD && block[kControlsEnd] == 0xCD && block[kControlsFirst] == 0 && block[kControlsEnd - 1] == 0);
}
