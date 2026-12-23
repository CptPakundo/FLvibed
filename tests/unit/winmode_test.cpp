// Borderless windowed (modules\display\src\winmode_rules.h): what a display setup becomes while FLvibed provides it, the
// Alt+Enter toggle (FLUF flips a copy of the applied settings) and where the window goes.
#include "../../modules/display/src/winmode_rules.h"

#include "test.h"

void Test_winmode()
{
    using namespace winmode;
    // the first setup (the game's start): windowed or fullscreen alike -> borderless at the monitor's size
    bool bordered = false;
    Setup s = Apply({true, 1280, 960}, false, false, bordered, 3840, 2160);
    CHECK(!s.out.fullscreen && s.borderless && !s.toggled && s.out.w == 3840 && s.out.h == 2160 && !bordered);
    s = Apply({false, 1280, 960}, true, false, bordered, 3840, 2160); // differs from applied, but not started: no toggle
    CHECK(!s.out.fullscreen && s.borderless && !s.toggled && !bordered);
    // the Options screen's resolution change: the same fullscreen byte as applied -> stays borderless
    s = Apply({false, 1600, 1200}, false, true, bordered, 3840, 2160);
    CHECK(!s.toggled && s.borderless && s.out.w == 3840 && s.out.h == 2160);
    // FLUF's Alt+Enter: applied windowed, the copy flipped to fullscreen -> the bordered window, never exclusive
    s = Apply({true, 3840, 2160}, false, true, bordered, 3840, 2160);
    CHECK(s.toggled && !s.borderless && !s.out.fullscreen && bordered && s.out.w == 3840);
    // again (the applied byte stays windowed): back to borderless
    s = Apply({true, 3840, 2160}, false, true, bordered, 3840, 2160);
    CHECK(s.toggled && s.borderless && !s.out.fullscreen && !bordered);
    // a game configured fullscreen (applied byte 1): FLUF's flip is a windowed request - still a toggle
    s = Apply({false, 1920, 1080}, true, true, bordered, 1920, 1080);
    CHECK(s.toggled && !s.borderless && bordered && s.out.w == 1920);
    bordered = false;
    // the monitor unknown: the request's size stays
    s = Apply({false, 1280, 960}, false, true, bordered, 0, 0);
    CHECK(s.borderless && s.out.w == 1280 && s.out.h == 960);

    // a fullscreen mode for every size: 125 % scaling shows a 1920x1080 monitor as 1536x864; a size of a larger monitor; none listed
    const std::vector<Size> modes = {{800, 600}, {1024, 768}, {1280, 720}, {1280, 1024}, {1600, 900}, {1920, 1080}};
    const auto fits = [&](Size want, Size seen, Size is) { const Size m = Nearest(modes, want, seen, {1920, 1080}); return m.w == is.w && m.h == is.h; };
    CHECK(fits({1536, 864}, {1536, 864}, {1920, 1080}) && fits({1280, 720}, {1536, 864}, {1280, 720}));
    CHECK(fits({3840, 2160}, {1920, 1080}, {1920, 1080}) && fits({1500, 844}, {1920, 1080}, {1600, 900}) && fits({1152, 864}, {1920, 1080}, {1024, 768}));
    const Size none = Nearest({}, {1536, 864}, {1536, 864}, {1920, 1080});
    CHECK(none.w == 1536 && none.h == 864);

    // the first bordered window at the screen's own size: the free area beside a taskbar, in its shape; one with room stays
    const auto window = [](Size want, Size free, Size is) { const Size m = FitWindow(want, free); return m.w == is.w && m.h == is.h; };
    CHECK(window({3840, 2160}, {3834, 2013}, {3578, 2012}) && window({1600, 1200}, {3834, 2013}, {1600, 1200}) && window({1920, 1080}, {1000, 1040}, {1000, 562}));
    CHECK(window({1920, 1080}, {0, 0}, {1920, 1080}));

    // placement
    Rect r = Place(0, 0, 3840, 2160, 3840, 2160);
    CHECK(r.x == 0 && r.y == 0 && r.w == 3840 && r.h == 2160);
    r = Place(-1920, 0, 1920, 1080, 1280, 960); // a second monitor left of the primary, a smaller buffer: centred
    CHECK(r.x == -1920 + 320 && r.y == 60 && r.w == 1280 && r.h == 960);
}
