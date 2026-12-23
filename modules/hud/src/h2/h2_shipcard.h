// A ship's own model as a card's picture (a save's, the maintainer, 20 Dec 2026, OW 2352 "Right as shown"): the model as h2_modelcell.h draws it,
// in the panels' pale violet on their dark ground, a thin line round it, as large as it is shown, so texel on pixel. A picture is square
// (h2_paint.h Picture) and a card shows its middle, 4 wide and 3 high (h2_card.cpp), so the ship stands in that.
// Pure (BENCH_CORE): no game, no device, no clock; meant for a worker thread.
#pragma once
#include "game/shipshape.h"
#include "h2_paint.h"

namespace h2
{
// The most texels a side one is made: what an item's tile in the texture has room for (h2_itemlook.cpp), beside its copy. Shown larger - the
// Large size on a screen of 2160 lines and over - it is drawn up from this
constexpr int kShipCardMost = 1000;
// `side`: how wide it is shown, px. False: the model has no triangle to draw
bool ShipCard(const shipshape::Model& m, int side, Picture& out);
} // namespace h2
