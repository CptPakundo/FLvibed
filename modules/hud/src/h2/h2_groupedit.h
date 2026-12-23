// THE WEAPON GROUPS' EDITOR as the weapons box's own drawer (h2_model.h GroupEdit; the maintainer: "Weapon group, edit groups ... At weapons
// box", OW 1288; every drawer an extension of its panel, one outline and one light, OW 2609-2611). It stands where the LB drawer of that box
// stands (h2_lb.h WeaponsDrawer, LbBand: the same band, the same glide): the group shown between the two buttons that change it and what the
// other buttons do, and the ship's guns in one list, each with a box ticked while it is in that group. The list stands beside those words, as
// high as they are (four rows). The drawer is as high as its box, so beside a high one (a ship with many weapons) the list stands under the
// words instead, in the room that is there, and the drawer is half as wide: the HUD's share of the screen holds with ten guns too (OW 1166).
// More guns than rows: the list goes with the gun in hand (GunsFrom) and has the windows' position bar at its right (h2_winparts.cpp WinBar).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_buttons.h"
#include "h2_elements.h"
#include "h2_frame.h"

#include <algorithm>

namespace h2
{
bool GroupsOpen(const Model& m);
// its place at the weapons box `b` (while it is open), its paint in the band (x0, y0)-(x1, y1) inside the outline, what it reads for the
// box's kept key
DrawerSeat GroupsSeat(Painter& p, const Model& m, float u, const DrawerBox& b);
void GroupsBand(Ctx& c, float x0, float y0, float x1, float y1);
void GroupsKeys(const Model& m, Hash& k);

// the button that does what `glyph` (h2_buttons.h) does in the menus: A accepts and B goes back, as the player has them (none said: those two), any other itself
inline int GroupsButton(const GroupEdit& e, int glyph)
{
    const Fact<int>* f = glyph == buttons::kA ? &e.accept : glyph == buttons::kB ? &e.back : nullptr;
    return f && f->Has() ? f->v : glyph;
}
// the first of `n` guns shown in `lines` rows while the gun `hand` is in hand: one before it stays in sight, and the list's ends stay at its ends
constexpr int GunsFrom(int n, int lines, int hand)
{
    return std::max(0, std::min(hand - 1, n - lines));
}
} // namespace h2
