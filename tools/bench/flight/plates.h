// EVERY ENTRY OF EVERY LIST ON A PLATE OF ITS OWN (the maintainer, 20 Dec 2026, docs\OWNER_WORDS.md 2348: "properly plated at all sizes, so the
// various entries always remain distinctly readable at all sizes"): the finished picture of a window's lists read back over a white room, the
// brightest there is, and each two entries one over the other measured between their letters, pixel by pixel - so it holds whatever draws them.
// Judged in every scene with a window by draw.h Judged, so by the single command and by --decisions (lane.ps1 verify) alike.
#pragma once
#include "../../../modules/hud/src/h2/h2_frame.h"

#include <cstdint>
#include <string>
#include <vector>

namespace flight
{
// the least a pair must show: rows of pixels between two entries with nothing in them, the edge's against them and against its own ground
// (WCAG 2's contrast), the ground's, the one in hand's edge, the rows from the edge to the nearest letter
constexpr int kPlateGap = 2, kPlateClear = 2;
constexpr float kPlateEdge = 3.0f, kPlateOwn = 3.0f, kPlateGround = 1.25f, kPlateHandEdge = 4.5f;
// THE ONE IN HAND (h2_winkit.h InHand; the maintainer, 23 Dec 2026, "gold around blue": "The row keeps the HUD's own color ... HOSTILE and FRIENDLY look
// the same as in every other row"): its ground its neighbour's, as light within kPlateHandGround of it, and its edge another colour than its
// neighbour's, their red, green and blue so far apart (a share of black to white), so it is told by more than how bright it is
constexpr float kPlateHandGround = 1.3f, kPlateHandHue = 0.2f;

struct PlatePair // two entries one over the other, as the picture shows them
{
    int gap = 0, edge = 0, clear = 0;  // rows of pixels: between the two edges, the thinner edge, the edge to the nearest letter
    float edgeK = 0, groundK = 0;      // the weaker of the two, to the gap
    float ownK = 0;                    // ... the edge's to its own ground
    float handGroundK = 0, handHue = 0; // the one in hand's ground to its neighbour's; its edge's colour from its neighbour's
    std::string wrong;                 // "" apart
};
// the pair whose border is the row `y` (the upper entry's last rows over it), read between the columns `x0` and `x1`, at most `reach` rows
// either way. `hand`: -1 neither is in hand, 0 the upper, 1 the lower; `hollow` bits 1 and 2: the upper, the lower is an outline alone
PlatePair PlatesApart(const std::vector<uint32_t>& px, int W, int H, int x0, int x1, int y, int reach, int hand, int hollow);
// Dark Mode's (h2_winparts.cpp WinPlateOf: grounds on black, no edge but the one in hand's): the gap's rows, each ground to the gap, the one in
// hand's edge to its own ground; `edge` and `clear` are not read
constexpr float kPlateDarkGround = 1.2f, kPlateDarkHand = 3.0f;
PlatePair GroundsApart(const std::vector<uint32_t>& px, int W, int H, int x0, int x1, int y, int reach, int hand, int hollow);
// the frame's lists: what they measure (a line), and in `problems` each pair that is not apart. `white`: the frame drawn over white
std::string PlatesOf(const h2::Frame& fr, const h2::Model& m, const std::vector<uint32_t>& white, int W, int H, std::string& problems);
// the check tried on pairs made up for it: two plates apart pass; touching ones, a gap of one row, a gap with light in it, an edge as dark as its
// ground and letters on the edge do not. "" as it should be, else which it got wrong
std::string PlatesSelfTest();
} // namespace flight
