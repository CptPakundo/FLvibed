// What the screen's size and the HUD's size settings alone say of the flight HUD, with nothing laid out or drawn: the ring the aim
// is picked in (TARGET AHEAD's cone, the goal panel's and the wheel's clearance), and the band the docked comm feed takes (hud2.cpp
// PublishDockedFeed; the maintainer, 21 Nov 2026: "Feed's flight spot", the bottom left). The HUD's gap from the screen's edges is
// its layout's (h2_game.h EdgeGap). Pure: no game call, no globals, no system headers (tests\unit\hud2_measure_test.cpp runs the
// same code).
#pragma once
#include "common.h"
#include "game/promptfit.h"
#include "h2/h2_onebase.h"
#include "ui_meta.h"

namespace hud2measure
{
struct In
{
    float W = 0, H = 0;
    int textSize = 100; // text_size (promptfit::Hud2ScaleOn)
    float baseK = 1.0f; // the size preset's base (core\game\hudsize.h)
    bool kbm = false;   // the keyboard-and-mouse form
    bool Ok() const { return W > 0 && H > 0; }
};
// The aim ring's radius (pixels): Standard's share of H (core\ui_meta.h) x the HUD's scale; 0 with no screen
inline float RingOf(const In& i)
{
    return i.Ok() ? uimeta::hud2p::kPresets[0].reticleR * i.H * promptfit::Hud2ScaleOn(i.W, i.H, 100, i.textSize, i.kbm, i.baseK) : 0;
}

// The docked comm feed's band in pixels, from what stands in a docked room, on HUD 2's one 1920x1080 base (h2\h2_onebase.h): left
// of the ship on its pad, which the room shows about the screen's middle; under the docked bar and the base's plate in the top
// left corner (its name, credits and cargo: four rows at 5:4, to base y 264); its foot, where the newest line stands, over the
// ship's. One place whatever the input or the HUD's size: none of the three moves with them. Empty with no screen.
struct Band
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Ok() const { return x1 > x0 && y1 > y0; }
};
constexpr float kFeedLeft = 58, kFeedWide = 576; // base px from the left edge; its width at most
constexpr float kFeedShip = 220;                 // the ship's place: kept clear left of the screen's middle
constexpr float kFeedTop = 300, kFeedFoot = 929; // base px from the top
inline Band FeedBand(float W, float H)
{
    if (!(W > 0 && H > 0))
        return {};
    const h2::OneBase b = h2::OneBaseOf(H);
    const float x0 = b.Px(kFeedLeft), x1 = std::min(x0 + b.Px(kFeedWide), W / 2 - b.Px(kFeedShip));
    return {x0, b.Px(kFeedTop), x1, b.Px(kFeedFoot)};
}
} // namespace hud2measure
