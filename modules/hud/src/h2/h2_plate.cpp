// The one plate's accents (h2_plate.h) in HUD 2's own windows: the look's values of a frame, and its triangles into the painter's lists.
#include "h2_plate.h"

#include "h2_winlay.h"

namespace h2
{
PlateInk PlateInkOf(Painter& q, const WinSizes& z, float x)
{
    PlateInk k;
    k.look = q.LookOf().edge > 0 ? 0 : static_cast<int>(z.k.plate + 0.5f); // (Dark Mode keeps its own plates: black grounds and thin lines, OW 2432-2434)
    k.u = z.u, k.H = z.H;
    k.frame = q.Col(kFamFrame, x), k.white = q.LookOf().white, k.dark = q.LookOf().dark;
    return k;
}
bool Plate(Painter& q, const WinSizes& z, const Box4& b, int kind, int state, float atX, float atY)
{
    PlateOut o;
    if (!PlateDraw({b.x0 + atX, b.y0 + atY, b.x1 + atX, b.y1 + atY, kind, state}, PlateInkOf(q, z, (b.x0 + b.x1) / 2), o))
        return false;
    // (over today's plate, drawn by the caller just before: the shade over its ground, the light added over that - lit as the panels'
    // own light is, under the words - the lines with its edge)
    static constexpr int kLayerOf[kCoats] = {kLBed, kLCells, kLInk};
    const float wu = q.AtlasOf().WhiteU(), wv = q.AtlasOf().WhiteV();
    for (int c = 0; c < kCoats; ++c)
        for (const PlateV& v : o.v[c])
            q.Out().v[kLayerOf[c]].push_back(V{v.x - atX, v.y - atY, 0.0f, 1.0f, v.argb, wu, wv});
    return true;
}
} // namespace h2
