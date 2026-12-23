// The bars the mouse holds in a window (h2\h2_window.h): a list's position bar (BarHandleAt, BarRowAt) and a setting's (SetHandleMid,
// SetShareAt); a window's words a px further apart (h2\h2_paint.h PenTrack).
#include "../../modules/hud/src/h2/h2_model.h"
#include "../../modules/hud/src/h2/h2_paint.h"
#include "../../modules/hud/src/pages/menus/options_fill.h"

#include "test.h"

#include <cmath>

void Test_h2_listbar()
{
    using namespace h2;
    const float y0 = 100, y1 = 900;
    const int last = 98;
    { // the handle reaches both ends of its lane, and is never too short to take hold of
        const WinSpan top = BarHandleAt(y0, y1, 0, 9, 108, 98, 68), foot = BarHandleAt(y0, y1, 98, 9, 108, 98, 68);
        CHECK(top.from == y0 && fabsf(foot.to - y1) < 0.01f && fabsf(top.to - top.from - 68) < 0.01f);
        CHECK(BarHandleAt(y0, y1, 0, 50, 100, 50, 68).to == 500); // (else as long as its share)
    }
    for (int row = 0; row <= last; ++row) // (put where a row's stands, it gives that row back: every one can be reached)
    {
        const WinSpan at = BarHandleAt(y0, y1, static_cast<float>(row), 9, 108, static_cast<float>(last), 68);
        CHECK(BarRowAt(y0, y1, at.to - at.from, at.from, last) == row);
    }
    CHECK(BarRowAt(y0, y1, 68, -500, last) == 0 && BarRowAt(y0, y1, 68, 5000, last) == last); // (past its ends)
    CHECK(BarRowAt(y0, y1, 800, 300, last) == 0);                                            // (no way to go)
    { // a setting's bar from zero to full, its handle whole inside it at both
        const float x0 = 2200, x1 = 2640, half = (x1 - x0) * kSetHandleU / kSetBarU / 2;
        CHECK(SetShareAt(x0, x1, x0) == 0 && SetShareAt(x0, x1, x1) == 1 && SetShareAt(x0, x1, x0 - 900) == 0 && SetShareAt(x0, x1, x1 + 900) == 1);
        for (const float share : {0.0f, 0.25f, 0.5f, 1.0f})
            CHECK(fabsf(SetShareAt(x0, x1, SetHandleMid(x0, x1, share)) - share) < 0.001f);
        CHECK(fabsf(SetHandleMid(x0, x1, 0) - half - x0) < 0.01f && fabsf(SetHandleMid(x0, x1, 1) + half - x1) < 0.01f);
    }
    { // a list's bar is told from a card's and from a row
        const WinHit bar = WinHitOf(WinSubject({2, kPartTrack, kBarList + 1, last | kBarHandle}));
        CHECK(IsListBar(bar) && bar.at - kBarList == 1 && (bar.index & ~kBarHandle) == last);
        CHECK(!IsListBar({2, kPartTrack, 0, 5}) && !IsListBar({2, kPartRow, kBarList, 0}));
    }
    { // the wheel changes no setting in a list that scrolls
        CHECK(WheelIn(true, true) == WheelDoes::Scroll && WheelIn(true, false) == WheelDoes::Scroll);
        CHECK(WheelIn(false, true) == WheelDoes::Change && WheelIn(false, false) == WheelDoes::Walk);
    }
    { // a held bar is let go with the button, and by a frame nobody asked in: the button may have come up in it
        BarHold h;
        CHECK(!h.Step(7, true));
        h.on = true;
        CHECK(h.Step(8, true) && h.Now(8) && h.Now(9) && !h.Now(10) && h.Step(9, true));
        CHECK(!h.Step(11, true) && !h.Step(12, true));
        h.on = true;
        CHECK(!h.Step(13, false) && !h.Step(14, true));
    }
    { // a bar with no number of the game's: a percentage only where it goes from 0 to 100
        CHECK(optfill::BarSays(50, 0, 100) == L"50%" && optfill::BarSays(120, 32, 120) == L"120" && optfill::BarSays(2, 0, 3) == L"2");
    }
    SceneType flight; // the flight's words as they were; a window's of 29 to 39 px a px further apart
    flight.flight = true;
    SceneType window = flight;
    window.reads = true;
    CHECK(PenTrack(flight, 27) == 1 && PenTrack(flight, 31) == 0 && PenTrack(flight, 35) == 0);
    CHECK(PenTrack(window, 27) == 1 && PenTrack(window, 31) == 1 && PenTrack(window, 35) == 1 && PenTrack(window, 42) == 0);
}
