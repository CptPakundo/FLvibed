// The 3D views' angle (modules\display\src\viewfit_rules.h): 4:3's vertical angle kept at every wider aspect, the game's own
// values at 4:3, JFLP's numbers (HD Edition's cameras.ini table), the letterbox's picture height, the camera set's layout.
#include "../../modules/display/src/viewfit_rules.h"

#include "test.h"

#include <cmath>
#include <set>

void Test_viewfit()
{
    using namespace viewfit;
    // 4:3 and narrower: every value the game's
    CHECK(FitHalf(35.0f, 1024, 768) == 35.0f && FitHalf(35.0f, 1280, 1024) == 35.0f && Half43(35.0f, 1280, 1024) == 35.0f);
    CHECK(CinemaRatio(1024, 768) == kCinema43 && LodTan(1024, 768) == kLodTan43 && Factor(1280, 960) == 1.0);
    // nonsense angles come back as they are
    CHECK(FitHalf(0.0f, 1920, 1080) == 0.0f && FitHalf(90.0f, 1920, 1080) == 90.0f && FitHalf(-5.0f, 1920, 1080) == -5.0f);
    // the vertical angle is 4:3's (within 0.001 degree) at every wider aspect, for the chase camera's 35, the rooms' 15..60
    const double v43 = VerticalHalf(35.0f, 4, 3); // 27.7065 (in game, vanilla at 1024x768: +0x9C 27.7065)
    CHECK(std::fabs(v43 - 27.7065) < 1e-3);
    const int sizes[][2] = {{1280, 800}, {1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1080}, {3440, 1440}, {3840, 2160}, {5120, 1440}};
    for (const auto& s : sizes)
        for (float a : {15.0f, 20.0f, 35.0f, 45.0f, 60.0f})
        {
            CHECK(std::fabs(VerticalHalf(FitHalf(a, s[0], s[1]), s[0], s[1]) - VerticalHalf(a, 4, 3)) < 1e-3);
            CHECK(std::fabs(Half43(FitHalf(a, s[0], s[1]), s[0], s[1]) - a) < 1e-4f);
            CHECK(FitHalf(a, s[0], s[1]) > a);
        }
    // JFLP's table in HD Edition's cameras.ini: 16:10 80.077 / 63.361, 16:9 86.067 / 68.878 (full angles)
    CHECK(std::fabs(2 * FitHalf(35.0f, 1280, 800) - 80.077f) < 0.002f && std::fabs(2 * FitHalf(35.0f, 1920, 1080) - 86.067f) < 0.002f);
    CHECK(std::fabs(2 * FitHalf(27.216f, 1280, 800) - 63.361f) < 0.002f && std::fabs(2 * FitHalf(27.216f, 1920, 1080) - 68.878f) < 0.002f);
    // the letterbox: the picture's height on screen is 4:3's (W / ratio over H: 0.7207 at every aspect)
    for (const auto& s : sizes)
        CHECK(std::fabs(static_cast<double>(s[0]) / CinemaRatio(s[0], s[1]) / s[1] - (4.0 / 3.0) / 1.85) < 1e-5);
    // and its vertical angle (the camera's fitted half-angle over the letterboxed rectangle) is 4:3's letterboxed one
    for (const auto& s : sizes)
    {
        const double pictureH = static_cast<double>(s[0]) / CinemaRatio(s[0], s[1]);
        CHECK(std::fabs(VerticalHalf(FitHalf(35.0f, s[0], s[1]), s[0], pictureH) - VerticalHalf(35.0f, 1.85, 1.0)) < 1e-3);
    }
    CHECK(std::fabs(LodTan(1920, 1080) - std::tan(FitHalf(35.0f, 1920, 1080) * 3.14159265358979323846 / 180.0)) < 1e-6);
    // the camera set: eight distinct cameras, the getters' three where docs\game\README.md names them (set 0x678B98)
    std::set<unsigned> seen(std::begin(kSetCameras), std::end(kSetCameras));
    CHECK(static_cast<int>(seen.size()) == kSetCameraCount);
    static_assert(sizeof(kSetCameraNames) / sizeof(kSetCameraNames[0]) == kSetCameraCount, "a name per camera");
    CHECK(0x678B98 + kSetCameras[2] == 0x678F60 && 0x678B98 + kSetCameras[5] == 0x6792F8 && 0x678B98 + kSetCameras[7] == 0x679634);
    CHECK(0x678B98 + kSetCameras[1] == 0x678D48 && 0x678B98 + kSetCameras[0] == 0x678BA4 && 0x678B98 + kSetCameras[3] == 0x679098);
}
