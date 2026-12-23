// The player's field of view (core\game\fov_rules.h) on the angles the two fitters leave in the chase camera (viewfit_rules.h's
// formula, JFLP's too): the game's own setting changes nothing, the range per screen, every flown view by one factor.
#include "game/fov_rules.h"

#include "../../modules/display/src/viewfit_rules.h"

#include "test.h"

#include <cmath>

void Test_fov()
{
    using namespace fovrules;
    // the game's own: the camera's angle bit for bit, whatever it is
    for (float own : {35.0f, 43.0335f, 27.216f, 61.9f, 0.0f, 90.0f})
        CHECK(Half(own, kGames) == own);
    CHECK(Factor(kGames) == 1.0 && std::fabs(Factor(60.0f) - 0.82453) < 1e-4);
    // no angle in the camera (not built): left as it is
    CHECK(Half(0.0f, 90.0f) == 0.0f && Half(90.0f, 90.0f) == 90.0f && Half(-3.0f, 90.0f) == -3.0f);

    // per screen: what the default, the lowest and the highest setting show across it
    const struct
    {
        int w, h, own, low;
        float top;
        int high;
    } kScreens[] = {{1024, 768, 70, 60, 120.0f, 120}, {1280, 800, 80, 69, 110.0f, 119}, {1920, 1080, 86, 75, 100.0f, 116},
                    {2560, 1080, 102, 91, 85.0f, 117}, {3840, 1080, 124, 114, 70.0f, 124}};
    for (const auto& s : kScreens)
    {
        const float own = viewfit::FitHalf(35.0f, s.w, s.h);
        CHECK(Shown(own) == s.own);
        CHECK(Shown(Half(own, kMin)) == s.low);
        CHECK(Highest(own) == s.top);
        CHECK(Shown(Half(own, Highest(own))) == s.high);
        // never past the cap, and one step more would be
        const float cap = own > kCapHalf ? own : kCapHalf;
        CHECK(Half(own, s.top) <= cap + 1e-2f);
        CHECK(s.top == kMax || Half(own, s.top + kStep) > cap);
        // a wider setting always shows more
        for (float f = kMin; f < s.top; f += kStep)
            CHECK(Half(own, f + kStep) > Half(own, f));
    }

    // a file from another screen: held to this screen's range, the game's own for nonsense
    const float wide = viewfit::FitHalf(35.0f, 1920, 1080);
    CHECK(Acting(120.0f, wide) == 100.0f && Acting(10.0f, wide) == kMin && Acting(kGames, wide) == kGames && Acting(85.0f, wide) == 85.0f);
    CHECK(Acting(std::nanf(""), wide) == kGames);
    CHECK(Highest(0.0f) == kGames); // no angle known: nothing wider

    // cameras that differ in the game's data keep their relation
    const double a = std::tan(Half(40.0f, 90.0f) * kRad) / std::tan(Half(30.0f, 90.0f) * kRad);
    CHECK(std::fabs(a - std::tan(40.0 * kRad) / std::tan(30.0 * kRad)) < 1e-6);

    // the read-back: the text's six decimals pass, another mod's own answer does not
    CHECK(Took(50.1234f, 50.1235f) && !Took(50.12f, 43.0335f));

    // the module's word for the cameras, never told from an angle: at 4:3 their own half-angle is 35, as built. There, with a
    // setting saved and another mod holding the cameras, the row is not available; unread it is, whatever was saved.
    CHECK(StateOf(true, true, true) == Cams::Others && !Free(StateOf(true, true, true)));
    CHECK(StateOf(true, true, false) == Cams::Ours && StateOf(true, false, false) == Cams::Unread);
    CHECK(Free(Cams::Ours) && Free(Cams::Unread));
    // the hook or the layout check failed: that, not another mod
    CHECK(StateOf(false, true, false) == Cams::Off && StateOf(false, false, true) == Cams::Off && !Free(Cams::Off));
    static_assert(static_cast<int>(Cams::Off) == 0, "an unset answer is Off");
    static_assert(sizeof(kCamsNames) / sizeof(*kCamsNames) == static_cast<int>(Cams::Others) + 1, "a word for each");
    // at 4:3 the angle read is taken as read, and a saved 100 stays in range; unread, the screen's own by 4:3's height
    CHECK(Own(35.0f, 1024, 768) == 35.0f && Acting(100.0f, Own(35.0f, 1024, 768)) == 100.0f);
    CHECK(Own(35.0f, 1920, 1080) == 35.0f); // (an owner that keeps 35 on a wide screen: its word stands)
    CHECK(Shown(Own(0.0f, 1024, 768)) == 70 && Shown(Own(0.0f, 1920, 1080)) == 86 && Shown(Own(0.0f, 0, 0)) == 70);

    // the flown views are the set's first four
    static_assert(viewfit::kFlownCameras == 4 && viewfit::kSetCameras[viewfit::kChase] == 0x1B0, "cockpit, chase, turret, rear");
}
