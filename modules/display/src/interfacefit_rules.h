// FLvibed - the game's interface fitted to the screen's height on a screen wider than 4:3, the way HD Edition's plugins do it,
// where nothing else does (vanilla 1.1). The pure part of interfacefit.cpp, header only; unit test tests\unit\interfacefit_test.cpp.
// docs\game\README.md 0x67DBF8 (the UI camera, the two fits) and docs\game\engine.md "The interface's fit".
//
// The game lays its interface out in a 4:3 frame seen through its UI camera (field of view 27.216 degrees across the
// screen's width). Vanilla 1.1 keeps that angle at every aspect, so on a wider screen the frame fits the width and runs
// past the top and bottom (1.2 x the screen's height at 16:10: the main menu's lowest button and the room bar cut off).
// HD Edition loads two of Jason Hood's plugins that fit it to the height instead (read in their sources, research\tools\
// adoxa\jflpsrc\jflp.c 1.27 `Resolution()` and research\repos\HudShift\HudShift.cpp 2.12.1 `Shift()`), on every change of
// the display mode (the call to 0x424510 at 0x424AD4 inside SetupScreen, after the mode is set, before the fonts are
// rebuilt):
//   JFLP:      the camera's angle  atan(ratio x tan(27.216) / (4/3)); the gauges' bar width 4/3 / 8 / ratio; about 30 reads
//              of the screen's width (the fonts' size, the contact list's clip, the crosshair, the news ticker, the nav
//              map's picture) read the height x 4/3 instead; the nav map keeps the 4:3 angle.
//   HUD Shift: the HUD's side panels and the main menu's buttons moved back to the screen's edges by
//              (ratio - 4/3) x 0.3825 interface units (left items left, right items right), each item times its scale.
// FLvibed does the same, once per display mode, only when the screen is wider than 4:3 and only where every site still
// holds the game's own value (another plugin that fits the interface - JFLP, HUD Shift, FLUF - leaves it alone).
// At 4:3 or narrower every value is the game's own again (the frame already fits).
#pragma once
#include <cmath>

namespace interfacefit
{
constexpr float kFov43 = 27.216f;   // the UI camera's angle the game builds it with (0x59D5A0 pushes 0x41D9BA5E)
constexpr double kBar43 = 0.125;    // the gauges' bar width the game ships (0x5D7E58): 4/3 / 8 / (4/3)
constexpr float kShiftPerRatio = 0.3825f; // HUD Shift's auto shift per unit of ratio past 4:3 ("found from 16:9 & 16:10")

// The screen is wider than 4:3 (w / h > 4/3, in integers: no rounding).
inline bool Wider(int w, int h) { return w > 0 && h > 0 && static_cast<long long>(w) * 3 > static_cast<long long>(h) * 4; }

inline double Ratio(int w, int h) { return Wider(w, h) ? static_cast<double>(w) / h : 4.0 / 3.0; }

// The UI camera's angle across the width that makes the 4:3 frame exactly the screen's height (JFLP's calc_fovx).
inline float CameraFov(int w, int h)
{
    if (!Wider(w, h))
        return kFov43;
    const double rad = 3.14159265358979323846 / 180.0;
    return static_cast<float>(std::atan(Ratio(w, h) * std::tan(kFov43 * rad) / (4.0 / 3.0)) / rad);
}

// What the game's reads of the screen's width read: the height x 4/3 (JFLP's width43), else the width itself.
inline int Width43(int w, int h) { return Wider(w, h) ? static_cast<int>(static_cast<long long>(h) * 4 / 3) : w; }

// The gauges' bar width (a fraction of the screen's width; the bars are drawn in screen pixels).
inline double BarWidth(int w, int h) { return Wider(w, h) ? (4.0 / 3.0) / 8.0 / Ratio(w, h) : kBar43; }

// HUD Shift's horizontal shift in interface units (0 at 4:3 or narrower).
inline float ShiftDx(int w, int h) { return Wider(w, h) ? static_cast<float>((Ratio(w, h) - 4.0 / 3.0) * kShiftPerRatio) : 0.0f; }

// The 4:3 frame's height in pixels seen through a camera of angle `fovDeg` across a screen w x h (the camera's +0x7C is
// -(h/2) / (tan(fov) / ratio); the frame is 2 x |+0x7C| x 0.75 x tan(27.216)). The tests' check that CameraFov fits.
inline double FrameHeight(int w, int h, float fovDeg)
{
    const double rad = 3.14159265358979323846 / 180.0;
    const double ky = (h * 0.5) / (std::tan(fovDeg * rad) / (static_cast<double>(w) / h));
    return 2.0 * ky * 0.75 * std::tan(kFov43 * rad);
}
} // namespace interfacefit
