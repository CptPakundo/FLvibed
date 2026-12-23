// FLvibed - THE checkout of HUD 2's dealers' page (one since 18 Dec 2026; before it a cart without places went a call at a time): the whole cart, at the
// equipment dealer with every hardpoint named by the player, at the commodity trader (`trader`) its goods: the facts read, the
// whole list checked (fit_plan.h) and the game's own calls made in one go (docs\game\bases.md "A checkout with named hardpoints").
// It needs no dealer window. On a server it sends what the window would; read from the code, not yet run against one.
#pragma once
#include "common.h"
#include "fit_plan.h"

namespace fitdirect
{
// Everything fit_plan.h asks about the player, the ship and the goods of `asks`, read now. ok false: a read or a symbol is
// missing, or not docked. `trader`: the commodity trader's goods and sales (dealers.h kCommodity), else the equipment dealer's
fitplan::Facts Read(const std::vector<fitplan::Ask>& asks, bool trader = false);
// Every call and read the checkout needs was found in this exe (and the dealers' reads are there). False: nothing can be bought
// or sold on the page there (the equipment dealer's also needs the hardpoints' calls: dealers.h HardReady)
bool Ready(bool trader = false);
// What the list would do, or why it may not go: nothing is sent
fitplan::Plan Weigh(const std::vector<fitplan::Ask>& asks, bool trader = false);
// The list, all of it or nothing: refused (Plan::no) before the first call, else every call is made in this frame. The server's
// answers (what was bought, the credits) reach the client's list one or two frames later in single player, after its round trip on
// a server: Settled says when
fitplan::Plan Checkout(const std::vector<fitplan::Ask>& asks, bool trader = false);
// The client's list and credits are what the plan came to. Asked each frame for dealers::kAnswerMs at the most, in time, never in
// frames. Still false then (no answer, or another one): the list and the credits as they then read are what the player has; show
// them and say so, and never send the same list again
bool Settled(const fitplan::Plan& p);
} // namespace fitdirect
