// HUD 2's panels grow, shrink and move as a transition (the maintainer, 17 Dec 03:11: "I want panels growing and shrinking as a
// transition, much like how we handles subtitles and the comm panel."). ONE rule for every panel, after the placing and the painting
// (Frame::Grow, h2_grow.cpp): Frame::Place says where a panel stands and it is painted there once; each edge of its DRAWN outline goes
// to that place by the subtitles' own glide (core\ui\ease.h GlideShare). The glide is linear, so two panels that stand on one another
// keep their distance the whole way, and a change during one goes on from where the edges are.
// What is drawn meanwhile is made of the painted vertices, moved: the outline (Lists::frames) at its new size, its corners as they are;
// what it holds with its top left corner, ending at the outline's inner side while that is the smaller; the click boxes the same. Its rows,
// where its painter names them (Lists::rows), each on its own way from where it stood, so what is under a line that comes or goes makes
// room by the same glide and the line comes out from behind it; the contact list's from its foot, under its head (Framed::head). One
// that comes waits, dark, until an outline on its way out of its place is clear of it (Fade). No word is painted or looked up for a glide,
// and a panel that stands still is its painted lists, vertex for vertex.
// A DRAWER (Lists::drawer: the target card's, the Neural Net panel's, the weapons box's) shuts as it opened: its panel is painted without it
// at once, and what it held stands where it stood and goes under the outline's edge as that goes back, so it is never empty on the way.
// EVERY DRAWER'S WAY is one course with its light, Frame::Slides - not the panels' glide: LB's, the weapon groups', the scan's, who speaks, the typing
// box, the autopilot's chip. The panel who speaks hangs from is painted round it at each height on that way. What an open drawer holds next comes
// in the place of what it held, the two crossing (Growth::Gone, ElementOut::holds). A painter says what stands in a drawer (InDrawer) and what
// that is; how it moves is decided here alone.
// Not in it: the arch (a circle of one size), the windows (docked pages, pop-ups), the marks over the whole screen (but for a panel that
// is the whole of such an element: Framed::whole). What keeps clear of a panel keeps clear of the place it goes to (ElementOut::others).
// Pure: no game, no device, no clock; tools\test\module_lint.py holds it (BENCH_CORE).
#pragma once
#include "h2_frame.h"

namespace h2
{
// A size its measure no longer asks for is kept this long after anything last asked for it anew (s): a word that comes and goes does not
// make its panel breathe, one that stood a while closes at once. And under this share of the screen's height (a digit's, uiease's) longer.
// Never at the cost of a later panel: one that would give up rows or its place for it ends it (Frame::Place). Where calm keeps the
// list's place (h2_sense.h, ITS PLACE IS KEPT) what stands on it stands on that, not on a size the list keeps: ElementOut::Carries
constexpr float kGrowHold = 0.5f, kGrowHoldSmall = 5.0f;
// `size` (px; axis 0 its width, 1 its height) as `g`'s panel keeps it at time `t`; true: larger than asked
bool GrowHolds(const Growth& g, int axis, float& size, double t, float H);

// before `e`'s kept block is made again: what its open drawer holds, for its way out should it be painted shut now, or holding something else
void KeepDrawer(ElementOut& e);

// where each vertex of a list stands after its triangles were cut (a layer nothing cut: where it stood)
struct GrowMap
{
    std::vector<size_t> at[kLayers]; // by triangle, and the end
    size_t Of(int layer, size_t vertex) const
    {
        const std::vector<size_t>& a = at[layer];
        return a.empty() || vertex / 3 >= a.size() ? vertex : a[vertex / 3];
    }
};
// `from` as it is drawn at `pose` (none: null) and `by`, into `to`
void Grown(const Lists& from, const Pose* pose, const GrowBy& by, Lists& to, GrowMap& map);
} // namespace h2
