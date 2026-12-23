// core\ui\uiscale.h (pure): the game's interface height from its UI camera, with the cameras measured in game (17 Nov 2026,
// `peekf 0x67DC60 8` on SaveC701 docked: +0x7C at 0x67DC74).
#include "test.h"

#include "../../core/ui/uiscale.h"

using namespace uiscale;

void Test_uiscale()
{
    // HD Edition 0.7.1 at 1280x800 (instance 9): its interface fits the screen's height, so every plate stands exactly where it stood
    CHECK(Scale(-1037.04f, 800) == 1.0f);
    CHECK(InterfaceHeight(-1037.04f, 800) == 800.0f);
    // HD Edition at 3840x2160 and at 4:3 (the same frame at the height): 1 exactly
    CHECK(Scale(-1037.04f * 2.7f, 2160) == 1.0f);
    CHECK(Scale(-1555.56f, 1200) == 1.0f);
    // vanilla 1.1 at 1280x800 (vanilla11c): its interface fits the width, a 960 px frame cut to 800 - the plates 1.2 x
    CHECK_NEAR(InterfaceHeight(-1244.45f, 800), 960, 0.5);
    CHECK_NEAR(Scale(-1244.45f, 800), 1.2, 0.001);
    // vanilla at 4:3 (1280x960): the width and the height agree
    CHECK(Scale(-1244.45f, 960) == 1.0f);
    // no camera yet, or a value no camera has: the screen's height (as before)
    CHECK(Scale(0, 800) == 1.0f);
    CHECK(Scale(-0.5f, 800) == 1.0f);
    CHECK(Scale(-1037.04f, 0) == 1.0f);
    CHECK(Scale(1e30f, 800) == 1.0f);

    // The pause menu's plate (core\ui\winplates.cpp family "pause": -0.318..0.312 H round PauseFrame's centre) on vanilla at 1280x800
    // (menu_pages 20261117_143232 009_: the frame's centre at y 387, RESUME GAME's box from 155, FLVIBED's to 652): in the screen's
    // height it ended at 637, through the last row; in the interface's it holds every row
    {
        const float H = 800, cy = 387, rowsTop = 155, rowsBottom = 652;
        CHECK(cy + 0.312f * H < rowsBottom); // what the frame showed
        const float s = Scale(-1244.45f, H);
        CHECK(cy - 0.318f * s * H < rowsTop && cy + 0.312f * s * H > rowsBottom);
    }
}
