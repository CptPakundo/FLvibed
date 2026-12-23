// FLvibed design bench - the layout lint's unbuilt contrast rule (U35 rule 5: text 4.5:1, large text 3:1, against the
// WORST background; modules\hud\src\hud2_lint.h TODO(contrast)) in a form that needs no frames (ideas bundle 5, idea 4).
//
// Over open space HUD 2's free text has no plate: what keeps it legible is the kit's navy outline (core\ui\hud2_kit.cpp
// TextDraw: four copies offset diagonally by max(1, 0.06 em), navy 0x060614 at 0.55 x the text's alpha, under the fill).
// So the worst background can be searched instead of captured: every grey from black to white (sRGB 0..255) behind the
// glyph, the fill pixel against the outline pixel beside a stroke, both blended as the device blends (source-over in sRGB
// values, as Direct3D 8 does), WCAG 2 relative luminance, the smallest ratio. Beside a vertical or horizontal stroke two
// of the four copies cover a pixel (kEdgeCopies); text drawn with no outline has a worst case of 1:1 (a backdrop of its own
// colour) by definition. Coloured backdrops (a red sun) are not searched: grey spans the luminance range, a hue does not
// add a lower ratio for a grey-ish outline but may for a saturated fill (said in the report). Report only (WARN), never a
// gate: the rule's ratchet is the maintainer's call.
#pragma once
#include <cmath>
#include <vector>

namespace benchcontrast
{
constexpr unsigned kNavy = 0x060614;  // core\ui\hud2_kit.h kNavy, the text outline
constexpr float kShadowAlpha = 0.55f; // hud2_kit.cpp TextDraw: the outline's alpha, x the text's
constexpr int kEdgeCopies = 2;        // the outline copies covering a pixel beside a stroke
constexpr float kLargePx = 18.66f;    // WCAG "large": 14 pt bold (HUD 2's text is bold) = 18.66 px
constexpr float kNeed = 4.5f, kNeedLarge = 3.0f;

inline float Lin(float c8)
{
    const float c = c8 / 255.0f;
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}
inline float Lum(float r, float g, float b) { return 0.2126f * Lin(r) + 0.7152f * Lin(g) + 0.0722f * Lin(b); }
inline float Ratio(float l1, float l2) { return l1 > l2 ? (l1 + 0.05f) / (l2 + 0.05f) : (l2 + 0.05f) / (l1 + 0.05f); }

struct Worst
{
    float ratio = 0; // the smallest contrast met
    int grey = 0;    // the backdrop that gave it (sRGB 0..255)
};
// `argb` the text's colour as drawn (its alpha the global alpha applied), `outlined` whether the kit drew its outline,
// `plates` the shapes under it in drawing order (none: open space; each translucent one is blended over the grey in turn:
// the text's backdrop is then the stack over the world). No outline and no plate: 1:1.
inline Worst WorstContrast(unsigned argb, bool outlined, const std::vector<unsigned>& plates = {})
{
    Worst w;
    w.ratio = 1e9f;
    if (!outlined && plates.empty())
        return w.ratio = 1, w;
    const float a = ((argb >> 24) & 255) / 255.0f;
    const float fr = (float)((argb >> 16) & 255), fg = (float)((argb >> 8) & 255), fb = (float)(argb & 255);
    const float nr = (float)((kNavy >> 16) & 255), ng = (float)((kNavy >> 8) & 255), nb = (float)(kNavy & 255);
    const float sa = outlined ? kShadowAlpha * a : 0;
    for (int g = 0; g <= 255; ++g)
    {
        // the backdrop: the plates over the grey
        float br = (float)g, bg = (float)g, bb = (float)g;
        for (unsigned p : plates)
        {
            const float pa = ((p >> 24) & 255) / 255.0f;
            br = pa * ((p >> 16) & 255) + (1 - pa) * br, bg = pa * ((p >> 8) & 255) + (1 - pa) * bg, bb = pa * (p & 255) + (1 - pa) * bb;
        }
        // the outline beside a stroke: kEdgeCopies navy copies over the backdrop
        float er = br, eg = bg, eb = bb;
        for (int k = 0; k < kEdgeCopies; ++k)
            er = sa * nr + (1 - sa) * er, eg = sa * ng + (1 - sa) * eg, eb = sa * nb + (1 - sa) * eb;
        // the fill over the stroke's inside: all four copies under it
        float ur = br, ug = bg, ub = bb;
        for (int k = 0; k < 4; ++k)
            ur = sa * nr + (1 - sa) * ur, ug = sa * ng + (1 - sa) * ug, ub = sa * nb + (1 - sa) * ub;
        const float pr = a * fr + (1 - a) * ur, pg = a * fg + (1 - a) * ug, pb = a * fb + (1 - a) * ub;
        const float r = Ratio(Lum(pr, pg, pb), Lum(er, eg, eb));
        if (r < w.ratio)
            w.ratio = r, w.grey = g;
    }
    return w;
}
inline float Need(float sizePx) { return sizePx >= kLargePx ? kNeedLarge : kNeed; }
} // namespace benchcontrast
