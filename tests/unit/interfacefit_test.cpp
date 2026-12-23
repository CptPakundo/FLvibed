// The interface fit (modules\display\src\interfacefit_rules.h, interfacefit_sites.h): the UI camera's angle that makes the 4:3
// frame the screen's height, JFLP's width and bar values, HUD Shift's auto shift, and the site tables' shape.
#include "../../modules/display/src/interfacefit_rules.h"
#include "../../modules/display/src/interfacefit_sites.h"

#include "test.h"

#include <cmath>
#include <set>

void Test_interfacefit()
{
    using namespace interfacefit;
    // wider than 4:3 only, in integers
    CHECK(Wider(1280, 800) && Wider(1920, 1080) && Wider(3440, 1440) && Wider(1366, 768));
    CHECK(!Wider(1024, 768) && !Wider(1280, 960) && !Wider(1280, 1024) && !Wider(0, 800) && !Wider(1280, 0));
    // 4:3 and narrower: the game's own values
    CHECK(CameraFov(1024, 768) == kFov43 && CameraFov(1280, 1024) == kFov43);
    CHECK(Width43(1280, 1024) == 1280 && Width43(1024, 768) == 1024);
    CHECK(BarWidth(1024, 768) == kBar43 && ShiftDx(1280, 1024) == 0.0f && ShiftDx(1024, 768) == 0.0f);
    // vanilla's own fit at 1280x800 (27.216 at 16:10): the frame 960 px tall (measured in game: |+0x7C| 1244.45)
    CHECK(std::fabs(FrameHeight(1280, 800, kFov43) - 960.0) < 0.1);
    // the fit: the frame is the screen's height at every wider aspect (HD Edition measured 1037.04 -> 800 at 1280x800)
    const int sizes[][2] = {{1280, 800}, {1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1080}, {3440, 1440}, {3840, 2160}, {5120, 1440}};
    for (const auto& s : sizes)
        CHECK(std::fabs(FrameHeight(s[0], s[1], CameraFov(s[0], s[1])) - s[1]) < 0.01 * s[1] / 100.0);
    CHECK(std::fabs(CameraFov(1280, 800) - 31.679f) < 0.01f); // tan = 0.5143 x 1.6 / 1.3333
    // JFLP's values: the width reads read the height x 4/3; the bar 4/3 / 8 / ratio
    CHECK(Width43(1280, 800) == 1066 && Width43(1920, 1080) == 1440 && Width43(3840, 2160) == 2880);
    CHECK(std::fabs(BarWidth(1280, 800) - (4.0 / 3.0) / 8.0 / 1.6) < 1e-12 && BarWidth(1280, 800) < kBar43);
    // HUD Shift's auto shift: its ini's own numbers (16:9 0.17, 16:10 0.102, 15:9 0.1275)
    CHECK(std::fabs(ShiftDx(1920, 1080) - 0.17f) < 1e-4f && std::fabs(ShiftDx(1280, 800) - 0.102f) < 1e-4f &&
          std::fabs(ShiftDx(1280, 768) - 0.1275f) < 1e-4f);

    // the tables: unique sites, every width read a 2-byte opcode tail the game uses with a 32-bit operand, sides and groups
    std::set<uint32_t> seen;
    for (const WidthSite& s : kWidthSites)
    {
        CHECK(seen.insert(s.va).second);
        CHECK(s.va > 0x400000 && s.va < 0x5D0000);
        const bool known = (s.op[0] == 0x8B) || (s.op[1] == 0x68) || (s.op[1] == 0xA1) || (s.op[0] == 0xDB && s.op[1] == 0x05);
        CHECK(known);
    }
    static_assert(sizeof(kWidthSites) / sizeof(kWidthSites[0]) == 32, "JFLP's width reads less its five mouse reads");
    int perGroup[kShiftGroups] = {};
    for (const ShiftSite& s : kShiftSites)
    {
        CHECK(seen.insert(s.va).second);
        CHECK(s.group < kShiftGroups && (s.side == -1 || s.side == 1) && s.scale > 0 && s.scale < 3);
        // a left item stands left of the middle, a right one right of it (the main menu's slide-in end is subtracted)
        CHECK(s.va == 0x5E28D0 || (s.side < 0 ? s.original < 0 : s.original > 0));
        ++perGroup[s.group];
    }
    for (int g = 0; g < kShiftGroups; ++g)
        CHECK(perGroup[g] > 0);
    static_assert(sizeof(kShiftSites) / sizeof(kShiftSites[0]) == 150, "HDE's HudShift.ini left / right positions");
    CHECK(seen.count(kFovPush) == 0 && seen.count(kBarWidth) == 0 && seen.count(kNavFovLoad) == 0);
}
