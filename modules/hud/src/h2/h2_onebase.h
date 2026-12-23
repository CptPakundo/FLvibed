// THE ONE BASE (the maintainer, 18 Dec 2026, OW 2074-2080: "ONE base design at 1920x1080"; OW 2093: for every HUD and UI, not
// the flight HUD alone): a screen's layout is designed once at 1920 x 1080 and every screen draws it times s = H / 1080, down
// and up, as a reference-resolution scaler does (Godot, Unity, REM's dp). Boxes keep their anchor's side: a left home's x
// times s, a right home's distance from the right edge times s, a centred home's distance from the middle times s - so the
// extra width of a shape wider than the design goes to the middle. Whole pixels are the base's: a size rounded in base pixels,
// then times s, so every box at every screen is its 1080 box times s (flbench core --box-gate checks it within 1 px an edge).
// Shared by every scene (h2_frame.cpp Build: SceneType::base): the flight HUD since 18 Dec, the docked pages and menus since
// 19 Dec (OW 2172). Game-free, no state: a value the frame hands down
#pragma once

#include <algorithm>
#include <cmath>

namespace h2
{
constexpr float kOneBaseW = 1920, kOneBaseH = 1080;

// a screen's scale over the base and the base's whole pixels on it. s 1: the screen's own pixels (identity: as before)
struct OneBase
{
    float s = 1;
    float Px(float basePx) const { return basePx * s; }
    // a size of this screen's in base px, free of the float noise of x s and back (to 1/256 px: a base 17.5 stays 17.5; a room
    // between two screen positions, each a float near 4000 px, carries noise to about 1/1000 base px - 2560x1440's card name,
    // 168 base px in a room of 167.9991, was cut at 1/4096, 18 Dec)
    float Of(float px) const { return s == 1.0f ? px : roundf(px / s * 256.0f) / 256.0f; }
    // a size in this screen's px rounded up / to the nearest / down in whole base px, then times s (Of: a base value times s
    // and back rounds as the base itself did)
    float Ceil(float px) const { return s == 1.0f ? ceilf(px) : s * ceilf(Of(px)); }
    float Round(float px) const { return s == 1.0f ? roundf(px) : s * roundf(Of(px)); }
    float Floor(float px) const { return s == 1.0f ? floorf(px) : s * floorf(Of(px)); }
    // Round, never under `leastBase` whole base px (a line, a bar: at least one base pixel)
    float RoundLeast(float px, float leastBase) const { return s * std::max(leastBase, roundf(Of(px))); }
};
// the scale a screen `screenH` px high takes (a degenerate height: the base itself)
inline OneBase OneBaseOf(float screenH) { return {std::max(screenH, 1.0f) / kOneBaseH}; }

// where a box stands on its screen: by its left, its right or its middle (the home's side, h2_elements.h Home)
enum class BaseAnchor : char
{
    None = 0,
    Left = 'L',
    Right = 'R',
    Centre = 'C'
};
// an x of a screen `refW` wide on one `screenW` wide, `k` times its height, by its anchor (the base: refW kOneBaseW, k s)
inline float FromRefX(float x, BaseAnchor a, float refW, float screenW, float k)
{
    return a == BaseAnchor::Left ? x * k : a == BaseAnchor::Right ? screenW - (refW - x) * k : screenW / 2 + (x - refW / 2) * k;
}
inline float FromBaseX(float x, BaseAnchor a, float screenW, float s) { return FromRefX(x, a, kOneBaseW, screenW, s); }
struct BaseBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
// a box of a screen `refW` wide on one `screenW` wide, `k` times its height (the base's: FromBase)
inline BaseBox FromRef(const BaseBox& b, BaseAnchor a, float refW, float screenW, float k)
{
    return {FromRefX(b.x0, a, refW, screenW, k), b.y0 * k, FromRefX(b.x1, a, refW, screenW, k), b.y1 * k};
}
inline BaseBox FromBase(const BaseBox& b, BaseAnchor a, float screenW, float s) { return FromRef(b, a, kOneBaseW, screenW, s); }
// how far a box drawn on a screen is from its base box there, the worst edge (px)
inline float BaseBoxOff(const BaseBox& want, const BaseBox& got)
{
    return std::max({std::fabs(got.x0 - want.x0), std::fabs(got.y0 - want.y0), std::fabs(got.x1 - want.x1), std::fabs(got.y1 - want.y1)});
}
} // namespace h2
