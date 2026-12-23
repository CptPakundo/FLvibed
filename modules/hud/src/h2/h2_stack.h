// The place of the held target's block (h2_travel.h: its name, range and bars) round its bracket. Pure: boxes in, a box out.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_edge.h"

#include <vector>

namespace h2
{
// whether a box lies on the screen, `edge` px or more within it, and `off` px or more from every outline
bool ClearOf(const EdgeBox& q, const std::vector<KeepOut>& keep, float off, float edge, float W, float H);
// THE PLACE OF THE TARGET'S BLOCK (its name, range and bars) round its bracket: above it; short of room there - the screen's top, a
// panel - the nearest free place to that: slid aside, a little higher, under the bracket. It keeps clear of the panels
// and of a window over the flight (`keep`), never of the crosshair: that passes over it all the time, and it stands still. IT NEVER
// SHUTTLES BETWEEN TWO PLACES: `was`, how it stood the frame before (another target's: StackAt()), is kept while it is free; another place
// is taken only when it is `back` px nearer and has `back` px to spare, to the outlines and to every edge of the screen. Its own place
// lost, the nearest is, with none to spare.
// ON THE BRACKET it lies only where a large one (a ship at point-blank range) leaves it no place over it, the screen's top or a panel in its
// way: then as high on it as there is room, with twice its own height of the bracket left under it at least - one and a half times where it
// lies there already, so a target that trembles at that limit never has it hop -, so the target that comes near, fills the screen and
// goes by has it in one place. A bracket no higher than two of it has no such room: there it goes under it, or aside
enum StackSide : int
{
    kStackNone = 0, // no free place: not drawn (never on a panel)
    kStackAbove,
    kStackUnder,
    kStackFree,
};
struct StackAsk
{
    float x = 0, y = 0, half = 0; // the bracket: its middle, half its side (px)
    float w = 0, h = 0, gap = 0;  // the block, and what stands between it and the bracket (px)
    float off = 0, back = 0;      // its least distance from an outline; see above (px)
    float edge = 0;               // ... and from an edge of the screen (px)
    float W = 0, H = 0;           // the screen
};
struct StackAt
{
    int side = kStackNone;
    float x0 = 0, y0 = 0;   // its box's corner (px)
    float to = 0, down = 0; // how far it stands off its place over the bracket's middle (px)
};
// whether a block at x0, y0 lies on the bracket at all (there the caller gives it a dark ground: the bracket's lines pass under its words)
bool OnBracket(const StackAsk& a, float x0, float y0);
StackAt PlaceStack(const StackAsk& a, const std::vector<KeepOut>& keep, const StackAt& was);
} // namespace h2
