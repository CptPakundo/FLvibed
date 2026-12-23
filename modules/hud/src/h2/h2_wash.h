// HUD 2's wash-out guard: its parameters (Wash), the device numbers of the guard over a copy of the scene (NavyK) and what a back
// end draws where there is no copy (Wash::ceiling). Apart from h2_paint.h (which includes it) so the bench's device probe of
// it (tools\bench\classic\lumgpu8.cpp, in the bench program) reads this alone: a save of h2_paint.h then reloads the bench's HUD
// library instead of building the whole bench (tools\bench\core\hot.h).
// Pure: no game, no device, no clock.
#pragma once
#include <cstdint>

namespace h2
{
// The wash-out guard (OW 4 Dec 19:16 "fix the wash-out of HUD 2 as a whole ... Smartly"): ONE pass, first in the plan, on the
// scene itself under the panels, the arch's glass and the free words (h2_frame.h Draw::wash, Frame::WashList: every body's
// dim-layer pixels of alpha >= ref and, with `outline`, the words' strokes no body covers). One fixed set of parameters
// (OW 4 Dec 21:18: "a set amount of parameters and toggles").
// THE ONE RULE (kWashNavy, everywhere): the scene goes to the navy `colour` DIMMED BY ITS OWN LIGHT, the more the brighter it is, with
// the scene bright BESIDE it too. Dark space stays what it is, a planet's blue and thin cloud go dark and blue in step with
// their light, bright cloud and white end at the navy, an orange cloud too. No threshold: the way there is one smooth curve,
// so no edge where a planet's rim crosses a panel, and what is lighter behind the glass stays lighter in it.
// HOW DARK (OW 2786, 22 Dec 2026: "Darker, as in OLD"; the arch the same, OW 2795): OLD's own, the tint of 4 Dec, on every grey to
// a luma of 0.5 within 0.02, and as blue; over it a little darker (0.32 against 0.40 on white).
// The forms before it, each seen wrong on live frames, so nobody tries them again: the ceiling a channel at a time to the navy (a
// bright orange cloud goes olive); the tint (red and green x 0.6 of EVERY scene, so black space and a dim cloud went darker for
// nothing, and orange brown); the pixel alone (an engine's flame in the dark loses its middle and keeps a red ring); both its sides and
// not itself (scraps of a bright sky stay bright along a dark hull); a cap, only what is brighter than the navy led to it (a planet's
// blue and thin cloud stayed as light and as grey as they were: 23 Dec 2026, in a fight over Manhattan); one darker navy for all (bright
// cloud darker than thin cloud).
// HOW FAR IT REACHES: the pass covers its list alone (h2_frame.h Frame::WashList: the bodies' dim-layer pixels of alpha >= `ref`,
// and the words' strokes with `outline`), at one strength; kNavySide says only where the light beside a pixel is read.
// THE FALLBACK, for a renderer that gives no copy of the scene (core\game\render_copy.h's allow-list; none that HD Edition or
// Freelancer 1.1 offers) or has not the stages (core\game\render_blocks.cpp OverRefused), draws the same look as near as blending
// can, which never mixes one channel into another: one ceiling a channel at a time, as dark
// as the navy and blue over white, grey and a planet's bright side. Its red and green stand over an orange cloud too, whose own blue is low: they are held
// near one another and near that blue, so it goes a dull grey-green and not olive (OW 1294, 1312: "no olive"). A ceiling with more red than
// green makes it brown, and white and ice violet.
enum WashMethod : int
{
    kWashOff = 0,
    kWashCeiling, // the fallback: min(the scene, `ceiling`) a channel (one draw)
    kWashNavy  // the guard: the scene copied on the card, led by its own light to `colour` dimmed by it (NavyK below; one draw)
};
struct Wash
{
    int method = kWashNavy;
    uint32_t colour = 0x3A4E96;  // the navy (0xRRGGBB): what a bright scene becomes
    uint32_t ceiling = 0x3A4E86; // the fallback's (0xRRGGBB)
    int outline = 1;             // 1: also under the words' strokes outside the bodies (each free word keeps a dark outline); 0 the bodies alone
    float ref = 0.12f;           // the alpha test: the list's pixels of alpha >= ref
};
// (Look's bytes key every block (h2_frame.cpp): no padding byte inside the set)
static_assert(sizeof(Wash) == 5 * 4, "h2::Wash: five 4-byte fields, no padding");
// kWashNavy's device numbers: fixed function on the copy of the scene t (8-bit, gamma encoded); l and r the scene kNavySide of the
// screen's height to the pixel's left and right. TFACTOR's RGB is the navy, its alpha A = 0.5 - kNavyFrom. Stage 0 SELECTARG1(l), stage 1
// ADD(r), stage 2 MULTIPLYADD(A, t, l + r): p = t (l + r) per channel, the pixel's light by that beside it, on A; stage 3
// DOTPRODUCT3(DIFFUSE): u = kNavyGain (Y'(p) - kNavyFrom), clamped 0..1, Y' the Rec. 709 luma of the encoded values; stage 4 ADDSMOOTH with
// itself: k = 1 - (1 - u)^2, how light the navy; stage 5 MODULATE, into TEMP: the navy x k; stage 6 ADDSMOOTH with itself: b = 1 - (1 - k)^2,
// how far to it, and the atlas's alpha x the vertex alpha for the alpha test; stage 7 LERP(b, the navy x k, t).
// The vertex colour's RGB holds the weights 0.5 + w_i kNavyGain / 4, its alpha the list's own. A black navy has none: tf = 0
// (fails closed). Pure numbers: tools\bench\washnavy.h emulates them.
struct NavyK
{
    uint32_t tf = 0;  // TFACTOR 0xAARRGGBB: alpha A, the navy; 0: none
    uint32_t rgb = 0; // the vertex colour's RGB (the luma weights for DOTPRODUCT3)
};
constexpr float kNavyGain = 1.7f;   // (OLD's darkness: the greys above)
constexpr float kNavyFrom = 0.014f; // (of p: an even scene under a luma of 0.08 stays what it is)
constexpr float kNavySide = 0.045f; // (the chase view's engine flames: about 0.05 wide at full throttle, the afterburner's plume 0.07 beside them)
inline NavyK NavyKOf(uint32_t navy)
{
    NavyK k;
    if (!(navy & 0xFFFFFFu))
        return k;
    k.tf = static_cast<uint32_t>((0.5f - kNavyFrom) * 255.0f + 0.5f) << 24 | (navy & 0xFFFFFFu);
    const float w[3] = {0.2126f, 0.7152f, 0.0722f};
    for (int i = 0; i < 3; ++i)
        k.rgb |= static_cast<uint32_t>((0.5f + w[i] * kNavyGain / 4) * 255.0f + 0.5f) << (16 - 8 * i);
    return k;
}
// The method a back end draws for `w`: its own, but the guard without device numbers for this colour (NavyKOf) the fallback; any
// unknown method none
inline int WashDrawn(const Wash& w)
{
    if (w.method == kWashNavy && !NavyKOf(w.colour).tf)
        return kWashCeiling;
    return w.method >= kWashOff && w.method <= kWashNavy ? w.method : kWashOff;
}
} // namespace h2
