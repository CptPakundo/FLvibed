#pragma once
// The game's interface scale (pure): how tall the game lays its interface out, read from its UI camera.
//
// The game projects its interface through the UI camera (exe::UiCamera, ui.cpp Project): pixel = centre + k * (pos / -z),
// k = +0x78 / +0x7C. It builds that camera at 0x59D5A0 with a field of view of 27.216 degrees (push 0x41D9BA5E into
// 0x40F8C0, which sets +0x78 = half the width / tan(fov) and +0x7C = -(half the height / (tan(fov) / aspect))). So
// one interface unit is |+0x7C| pixels, and the interface's 4:3 frame is 2 * |+0x7C| * 0.75 * tan(27.216 deg) pixels tall.
// HD Edition fits that frame to the screen's height at every aspect (measured 17 Nov 2026 at 1280x800: |+0x7C| = 1037.04,
// frame 800 px). Vanilla 1.1 fits it to the screen's width (fov 27.216 at the real aspect: |+0x7C| = 1244.45 at 1280x800,
// frame 960 px), so at a screen wider than 4:3 its interface stands 1.2 x taller than the screen and its top and bottom
// are cut (the game's own room bar above the top at a dealer, the Options screen's MAIN MENU under the bottom).
// FLvibed's plates and offsets round the game's controls are measured in fractions of the screen's height on HD
// Edition; times Scale they follow the game's controls wherever its interface stands. Since 18 Nov 2026 the Display
// module fits vanilla's interface to the height too (modules\display\src\interfacefit.*), so Scale is 1 there as well;
// it stays the guard wherever that fit is off (the module off, an exe or plugin it leaves alone).
#include <cmath>

namespace uiscale
{
constexpr float kFovDeg = 27.216f; // the UI camera's field of view, Freelancer.exe 0x59D5A0 (vanilla 1.1 and HD Edition 0.7.1)

// The interface's 4:3 frame's height in pixels for the UI camera's +0x7C `ky` on a screen `H` pixels tall: H itself
// when it is within 0.1 % of H (float rounding of the same frame: HD Edition's numbers stay exactly what they were) or
// when ky cannot be a camera's (fails closed: the screen's height, as before).
inline float InterfaceHeight(float ky, float H)
{
    const float k = std::fabs(ky);
    if (!(H > 0) || !(k > 1) || !(k < 1e6f))
        return H;
    const float h = 2.0f * k * 0.75f * std::tan(kFovDeg * 3.14159265f / 180.0f);
    return std::fabs(h - H) <= 0.001f * H ? H : h;
}

// The factor from the screen's height to the interface's: exactly 1 where the interface fits the screen's height.
inline float Scale(float ky, float H)
{
    const float h = InterfaceHeight(ky, H);
    return h == H ? 1.0f : h / H;
}
} // namespace uiscale
