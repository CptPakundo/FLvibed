// FLvibed - how a panel takes another size or place, shared by the subtitles, HUD 2's panels and the pad's picker. Pure.
#pragma once
#include <algorithm>
#include <cmath>

namespace uiease
{
// THE WAY OF WHAT MOVES IN HUD 2 (its panels' edges and rows, h2_grow.h; the list in hand, h2_window.cpp): a spring with no swing, so it starts and
// lands softly and turned in the middle goes on from where it is, at the speed it has; solved for any `dt`, so a slow frame lands where the fast
// ones do. Over in `over` s: what is left then is kGlideLeft of the way. Linear, so two things that stand on one another keep their distance the
// whole way. kGlideS: the panels' own, ~95 % in 0.2 s as the classic glide below, without its first frame's step
constexpr float kGlideLeft = 0.005f, kGlideRate = 7.43f; // ((1 + r) e^-r = kGlideLeft)
constexpr float kGlideS = 0.31f;
inline void Glide(float& at, float& speed, float to, float dt, float over = kGlideS)
{
    const float r = kGlideRate / over, off = at - to, e = std::exp(-r * std::max(0.0f, dt)), k = speed + r * off, t = std::max(0.0f, dt);
    at = to + (off + k * t) * e, speed = (speed - r * k * t) * e;
}

// THE CLASSIC HUD'S GLIDE (the subtitles' panel and lines, modules\subtitles\src\impl\display.cpp): each frame this share of the way left, exponential
// with kGlideTau (s): ~95 % in 0.2 s, growing and closing alike
constexpr float kGlideTau = 0.07f;
inline float GlideShare(float dt) { return 1.0f - std::exp(-std::max(0.0f, dt) / kGlideTau); }

// A PART UNDER ANOTHER PROGRAM'S WINDOW (FLUF's: core\ui\flufaware.h; the docked overlay's parts, flufaware::Dim, and the flight HUD's,
// modules\hud\src\h2\h2_frame.cpp Under): eased to kUnderAlpha while covered, back to 1 when free, kUnderS (s) each way
constexpr float kUnderAlpha = 0.15f, kUnderS = 0.15f;
inline float Under(float now, bool covered, float dt)
{
    const float target = covered ? kUnderAlpha : 1.0f, step = std::min(1.0f, std::max(0.0f, dt / kUnderS)) * (1 - kUnderAlpha);
    return now < target ? std::min(target, now + step) : std::max(target, now - step);
}
// ... toward any light `target` (0: wholly under a window of ours, h2_frame.cpp Under), at the same pace
inline float UnderTo(float now, float target, float dt)
{
    const float step = std::min(1.0f, std::max(0.0f, dt / kUnderS)) * (1 - kUnderAlpha);
    return now < target ? std::min(target, now + step) : std::max(target, now - step);
}

// A narrower content shrinks the panel only past this fraction of H (x k): a value ticking a digit does not breathe the panel. (The new
// flight HUD's: one narrower or lower by less keeps its size longer, never for good: h2_grow.h kGrowHoldSmall.)
constexpr float kContentHyst = 0.012f;

// One panel's eased width (pixels) toward `target`: grows at 14 / s (never clipped for long), shrinks at 5 / s and only when the target is the hysteresis
// below. cur 0 = no width yet: straight to the target.
inline float EaseContent(float cur, float target, float dt, float hystPx)
{
    if (target <= 0)
        return cur;
    if (cur <= 0)
        return target;
    if (target > cur)
    {
        const float n = cur + (target - cur) * std::min(1.0f, 14.0f * dt) + 0.5f; // (+ half a pixel: it arrives)
        return n > target ? target : n;
    }
    if (target < cur - hystPx)
        return cur + (target - cur) * std::min(1.0f, 5.0f * dt);
    return cur;
}
} // namespace uiease
