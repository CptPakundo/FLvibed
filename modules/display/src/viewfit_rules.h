// FLvibed - the 3D views' field of view kept at 4:3's height on a screen wider than 4:3 ("Hor+"), the way HD Edition's
// JFLP does it, where nothing else does (vanilla 1.1). The pure part of viewfit.cpp, header only; unit test
// tests\unit\viewfit_test.cpp. docs\game\input.md "Cameras and projection" and docs\game\engine.md "The 3D views' angle".
//
// Every 3D camera of the game stores its horizontal half-angle and takes the vertical one from its rectangle's aspect
// (0x40F8C0 for the flight cameras, 0x556CE0 for the room camera), so on a wider screen the picture keeps its width and
// loses its top and bottom (vanilla 1.1 at 16:10: the chase camera's 70 degrees across, 47.3 high instead of 55.4).
// JFLP (research\tools\adoxa\jflpsrc\jflp.c 1.27, calc_fovx) answers every angle the game is given with the angle that
// keeps 4:3's height: tan(half) x ratio / (4/3); the cinematic ratio 0x5C9020 (the letterbox's 1.85) grows by the same
// factor, so the bars stand where they stand at 4:3 and the picture between them widens; the LOD ranges' angle 0x5C7410
// (0.700208, ~tan 35) grows with it, so a model switches detail where it does at 4:3. At 4:3 or narrower every value is the game's.
#pragma once
#include <cmath>

namespace viewfit
{
constexpr double kRatio43 = 4.0 / 3.0;
constexpr float kCinema43 = 1.85f;           // the cinematic ratio the game ships (0x5C9020 = 0x3FECCCCD)
constexpr double kLodTan43 = 0.700208; // the LOD ranges' tangent the game ships (0x5C7410: the literal 0.700208, ~tan 35 degrees)

// The screen is wider than 4:3 (w / h > 4/3, in integers: no rounding).
inline bool Wider(int w, int h) { return w > 0 && h > 0 && static_cast<long long>(w) * 3 > static_cast<long long>(h) * 4; }

// The factor the tangents grow by: ratio / (4/3), 1 at 4:3 or narrower.
inline double Factor(int w, int h) { return Wider(w, h) ? (static_cast<double>(w) / h) / kRatio43 : 1.0; }

// The horizontal half-angle (degrees) that shows 4:3's vertical angle on this screen, given the half-angle the game
// means for 4:3 (JFLP's calc_fovx). 0 < half < 90 only; anything else comes back as it is.
inline float FitHalf(float half43, int w, int h)
{
    if (!(half43 > 0.0f && half43 < 90.0f) || !Wider(w, h))
        return half43;
    const double rad = 3.14159265358979323846 / 180.0;
    return static_cast<float>(std::atan(std::tan(half43 * rad) * Factor(w, h)) / rad);
}

// Its inverse: the 4:3 half-angle a fitted one stands for.
inline float Half43(float half, int w, int h)
{
    if (!(half > 0.0f && half < 90.0f) || !Wider(w, h))
        return half;
    const double rad = 3.14159265358979323846 / 180.0;
    return static_cast<float>(std::atan(std::tan(half * rad) / Factor(w, h)) / rad);
}

// The vertical half-angle a camera of horizontal half-angle `half` shows on a w x h rectangle.
inline double VerticalHalf(float half, double w, double h)
{
    const double rad = 3.14159265358979323846 / 180.0;
    return std::atan(std::tan(half * rad) * h / w) / rad;
}

// The cinematic ratio: the letterbox's picture keeps 4:3's height (1.85 at 4:3 -> 1.85 x ratio / (4/3)).
inline float CinemaRatio(int w, int h) { return static_cast<float>(kCinema43 * Factor(w, h)); }

// The LOD ranges' tangent: the game's grown by the same factor (JFLP: tan(calc_fovx(35)), within 1e-6).
inline double LodTan(int w, int h) { return kLodTan43 * Factor(w, h); }

// The flight cameras: the space state's camera set (0x678B98) and where each camera stands in it (read in its cameras.ini
// reader 0x549830 and the camera getters; docs\game\README.md 0x679738): cockpit, chase, turret, rear view, death,
// cutscene (scripts: trade lanes, jumps), static, docking. Every one is a game camera (its fovx key re-caches +0xC8).
constexpr unsigned kSetCameras[] = {0xC, 0x1B0, 0x3C8, 0x500, 0x60C, 0x760, 0x9A4, 0xA9C};
constexpr const char* kSetCameraNames[] = {"cockpit", "chase", "turret", "rear", "death", "cutscene", "static", "docking"};
constexpr int kSetCameraCount = sizeof(kSetCameras) / sizeof(kSetCameras[0]);
// The first of them are the views the player flies in: the only ones the setting `fov` widens or narrows (core\game\fov_rules.h).
constexpr int kFlownCameras = 4, kChase = 1;

// JFLP's patch sites in thorn.dll (relative to its base): a plugin that fits the scripts' cameras there writes them.
struct ThornSite
{
    unsigned rva, len;
};
constexpr ThornSite kThornSites[] = {{0x21537, 8}, {0x9367, 4}, {0x69A4, 4}};
} // namespace viewfit
