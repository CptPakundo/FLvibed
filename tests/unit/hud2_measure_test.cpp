// What the screen's size alone says of the flight HUD (modules\hud\src\hud2_measure.h): the aim ring and the docked
// comm feed's band at the sizes the game runs at. The numbers are worked out by hand from the design: the HUD's scale is 1 at 16:9
// and wider, 0.8 at 4:3 and 5:4 (promptfit::Hud2ScaleOn); the band stands on the 1920x1080 base, whose px are H / 1080.
#include "../../modules/hud/src/hud2_measure.h"

#include "test.h"

#include <cmath>

void Test_hud2_measure()
{
    using namespace hud2measure;
    const auto is = [](float a, float b) { return std::fabs(a - b) < 0.06f; };
    struct Row
    {
        float W, H, ring, x0, x1, y0, y1; // pixels
    };
    const Row rows[] = {
        {800, 600, 48.0f, 32.2f, 277.8f, 166.7f, 516.1f},      // (the ship's place ends it: 400 - 122.2)
        {1280, 1024, 81.92f, 55.0f, 431.4f, 284.4f, 880.8f},   // (likewise: 640 - 208.6)
        {1920, 1080, 108.0f, 58.0f, 634.0f, 300.0f, 929.0f},   // (the base itself)
        {2560, 1080, 108.0f, 58.0f, 634.0f, 300.0f, 929.0f},   // (the same place: no wider line on a wider screen)
    };
    for (const Row& r : rows)
    {
        for (const bool kbm : {false, true})
        {
            In in;
            in.W = r.W, in.H = r.H, in.kbm = kbm;
            CHECK(is(RingOf(in), r.ring));
        }
        const Band b = FeedBand(r.W, r.H);
        CHECK(b.Ok());
        CHECK(is(b.x0, r.x0) && is(b.x1, r.x1));
        CHECK(is(b.y0, r.y0) && is(b.y1, r.y1));
    }
    // no screen yet: nothing, never a band of zeros taken for one
    CHECK(!FeedBand(0, 0).Ok());
    CHECK(RingOf(In()) == 0);
    // the text's size setting moves the ring with it
    In big;
    big.W = 1920, big.H = 1080, big.textSize = 110;
    CHECK(RingOf(big) > 108.0f);
}
