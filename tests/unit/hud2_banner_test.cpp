// HUD 2's objective banner, the pure half (modules\hud\src\hud2_banner.h, the plan's D7 / unit S1): the first objective is
// no arrival, a new one starts the banner on the host's clock; the strike (0.25 s), the 4 s hold, the 0.3 s slide into the
// panel, then the panel alone; a text change restarts it, an empty one ends it; no clock, a clock gone back or the switch
// off runs none; it gives way to the subtitles and leaves at once past a quarter of the screen; the title and progress.
#include "../../modules/hud/src/hud2_banner.h"

#include "test.h"

void Test_hud2_banner()
{
    using namespace hud2banner;
    const float H = 1080, k = 1, x0 = 700, x1 = 1220;
    auto step = [&](State& s, const wchar_t* t, double now, bool on = true, const Keep* keep = nullptr, int n = 0) {
        return Step(s, t, on, now, H, k, x0, x1, keep, n);
    };
    // ---- arrival: the first text is no arrival; a new one is, on the host's clock
    {
        State s;
        Out o = step(s, L"", 10);
        CHECK(!o.up && !s.seen && o.slide == 1);
        o = step(s, L"Dock with Manhattan", 10.1);
        CHECK(!o.up && s.seen && s.arrivals == 0 && !s.run);
        o = step(s, L"Dock with Manhattan", 11);
        CHECK(!o.up);
        o = step(s, L"Fly to the Trade Lane", 20);
        CHECK(o.up && s.arrivals == 1 && s.t0 == 20 && o.age == 0 && o.strike == 0 && o.alpha == 0 && o.slide == 0);
        // the strike, then the hold: full, white back to the chrome over the first second
        o = step(s, L"Fly to the Trade Lane", 20.125);
        CHECK_NEAR(o.strike, 0.5f, 1e-4f);
        CHECK_NEAR(o.alpha, 0.5f, 1e-4f);
        o = step(s, L"Fly to the Trade Lane", 20.26);
        CHECK(o.strike == 1 && o.alpha == 1 && o.slide == 0 && o.white < 0.02f);
        o = step(s, L"Fly to the Trade Lane", 21.5);
        CHECK(o.white == 1 && o.alpha == 1 && o.slide == 0);
        // the 4 s hold: just inside 4.25 s still at the top, just past it sliding
        o = step(s, L"Fly to the Trade Lane", 24.24);
        CHECK(o.up && o.slide == 0 && o.alpha == 1);
        o = step(s, L"Fly to the Trade Lane", 24.40);
        CHECK(o.up && o.slide > 0.4f && o.slide < 0.6f && o.ease > 0.4f && o.ease < 0.6f && o.alpha < 0.6f);
        // the slide's end: just inside 4.55 s still up, past it the panel alone
        o = step(s, L"Fly to the Trade Lane", 24.54);
        CHECK(o.up && o.slide > 0.95f);
        o = step(s, L"Fly to the Trade Lane", 24.56);
        CHECK(!o.up && o.slide == 1 && o.ease == 1 && o.alpha == 0 && !s.run && s.arrivals == 1);
    }
    // ---- a text change: mid-banner it restarts (its push forgotten); empty ends it; the same text back is a new one
    {
        State s;
        step(s, L"A", 1);
        step(s, L"B", 2);
        const Keep sub{800, 0, 1100, 200};
        Out o = step(s, L"B", 3, true, &sub, 1);
        CHECK(o.up && o.by > 200);
        o = step(s, L"C", 4);
        CHECK(o.up && s.t0 == 4 && s.by == 0 && s.arrivals == 2);
        o = step(s, L"", 4.5);
        CHECK(!o.up && !s.run);
        o = step(s, L"C", 5);
        CHECK(o.up && s.arrivals == 3);
    }
    // ---- fails closed: the switch off, no clock (-1), the clock gone back
    {
        State s;
        step(s, L"A", 1);
        Out o = step(s, L"B", 2, false);
        CHECK(!o.up && s.arrivals == 0 && s.text == L"B");
        o = step(s, L"B", 3); // (on again: B was taken in, no arrival)
        CHECK(!o.up);
        o = step(s, L"C", HostNow(nullptr));
        CHECK(!o.up && s.arrivals == 0);
        o = step(s, L"D", 10);
        CHECK(o.up);
        o = step(s, L"D", 9);
        CHECK(!o.up && !s.run);
    }
    // ---- the subtitles: under a panel over its place (never back up while it shows); one to the side changes nothing;
    // past a quarter of the screen it leaves for the panel at once
    {
        State s;
        step(s, L"A", 1);
        const Keep aside{0, 0, 600, 300}, over{800, 0, 1100, 150}, low{800, 0, 1100, 400};
        Out o = step(s, L"B", 2, true, &aside, 1);
        CHECK(o.up && o.by == 0);
        o = step(s, L"B", 2.5, true, &over, 1);
        CHECK_NEAR(o.by, 150 + kGap * H, 1e-3f);
        o = step(s, L"B", 3);
        CHECK_NEAR(o.by, 150 + kGap * H, 1e-3f);
        o = step(s, L"B", 3.5, true, &low, 1);
        CHECK(o.up && s.cut == 1 && o.slide == 0 && o.by == kCut * H);
        CHECK_NEAR(o.age, kStrikeS + kHoldS, 1e-9);
        o = step(s, L"B", 3.5 + kSlideS / 2, true, &low, 1);
        CHECK(o.up && o.slide > 0.4f && s.cut == 1);
    }
    // ---- the host's clock
    {
        CHECK(HostNow(nullptr) == -1);
        CHECK(HostNow([]() { return 12.5; }) == 12.5);
    }
    // ---- the title and the progress line
    {
        CHECK(Upper(L"Dock with Manhattan \x00E9\x00F7") == L"DOCK WITH MANHATTAN \x00C9\x00F7");
        CHECK(Progress(L"", -1).empty());
        CHECK(Progress(L"TIME 1:42", -1) == L"TIME 1:42");
        CHECK(Progress(L"", 0.456f) == L"ALLY HULL 46%");
        CHECK(Progress(L"TIME 1:42", 1.2f) == L"TIME 1:42     ALLY HULL 100%");
    }
}
