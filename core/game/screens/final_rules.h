// FLvibed - the ship dealer's final stage: may BUY SHIP go (audit 178_ U3), pure. The game's own rule, read [dis] in
// ContinueButton's message 0x26 in NN_Dealer's handler 0x4822A0 (site 0x4826DE-0x48271A) and the purchase 0x483AE0, run in
// game in audit 178_ U0 (docs\game\bases.md "Mount, jettison, the final stage"):
//   no partner window (W+0x974 == 0): the press is not this button's (nothing happens);
//   no ship (0x4C3E10 == 0): the window closes;
//   W+0x98C != 0: nothing happens (the purchase handler's gate; never seen set in game);
//   net = W+0x9F8 - W+0x9FC - ListValue(dealer side W+0x34C) + ListValue(player side P+0x34C), in the game's 32-bit
//   arithmetic; cash >= net buys (JGE at 0x483B58), else the Neural Net says no (IDS 1584 on ShipBuyProblem).
// Every number comes from the two windows' own lists as they stand (the data's whole held list valued differs: 178_ U0).
// No game include: tests\unit\final_rules_test.cpp holds them.
#pragma once
#include <cstdint>

namespace finalrules
{
// What the final stage's purchase reads, read at the view's moment (market_screen.cpp ReadFrame).
struct Deal
{
    bool read = false;     // the final stage stood and every number was read (the reads resolved)
    bool partner = false;  // W+0x974: the partner window (NN_Inventory) stands
    bool ship = false;     // the player has a ship (the client's ship archetype != 0)
    bool gate = false;     // W+0x98C, the purchase handler's gate
    int32_t price = 0;     // W+0x9F8
    int32_t tradeIn = 0;   // W+0x9FC
    int32_t dealerSide = 0; // ListValue(W+0x34C, W+0x330, P+0x3A8): what goes to the dealer
    int32_t playerSide = 0; // ListValue(P+0x34C, P+0x330, P+0x3A8): what stays with the new ship
    int32_t cash = 0;      // the client's cash (0x4C4CE0)
};

// The refusals (May's and the window's answers; 0 = may go). kNeedCredits is the game's own IDS (ShipBuyProblem's text).
enum Refusal : int
{
    kMay = 0,
    kNotRead = 1,      // nothing read yet (not the final stage, a read unresolved): fails closed
    kNoPartner = 2,    // the press would not be BUY SHIP's
    kNoShip = 3,       // the game would close the window, not buy: left to the game's own button
    kGate = 4,         // W+0x98C set: the game's handler does nothing
    kNeedCredits = 1584, // IDS 1584 "You need %s more credits to purchase the ship."
};

// The net the purchase charges, as the game sums it: ((price - tradeIn) - dealerSide) + playerSide in 32 bits.
inline int32_t Net(const Deal& d)
{
    const uint32_t n = static_cast<uint32_t>(d.price) - static_cast<uint32_t>(d.tradeIn) - static_cast<uint32_t>(d.dealerSide) +
                       static_cast<uint32_t>(d.playerSide);
    return static_cast<int32_t>(n);
}

// What a ship on sale comes to before that stage stands: what the stage will ask as it opens, the equipment staying with the player
// (its two lists valued are equal then: docs\game\bases.md "Mount, jettison, the final stage"), so the price less the old HULL's trade-in
// alone. `budget`, the ship dealer's window's +0x3A4, is the cash, the hull and the equipment together: the game's own test whether he
// could ever pay (docs\game\windows.md "The ship dealer"), never a cost. Every place that says a ship's cost asks this one.
struct Quote
{
    bool known = false;                         // the hull's trade-in was read
    long long hull = 0, equipment = 0;          // ... what selling the equipment in that stage could bring
    long long net = 0, after = 0;               // what he pays, the credits then
    bool reach = false;                         // the game lets him go on: the price within the budget
};
inline Quote QuoteOf(long long price, long long credits, long long budget, long long hull)
{
    Quote q;
    q.known = hull >= 0 && credits >= 0, q.hull = hull;
    q.equipment = budget - credits - hull > 0 ? budget - credits - hull : 0;
    q.net = price - hull, q.after = credits - q.net, q.reach = price <= budget;
    return q;
}

// May BUY SHIP go: the game's checks in the game's order.
inline int May(const Deal& d)
{
    if (!d.read)
        return kNotRead;
    if (!d.partner)
        return kNoPartner;
    if (!d.ship)
        return kNoShip;
    if (d.gate)
        return kGate;
    return d.cash >= Net(d) ? kMay : kNeedCredits;
}

// The window's own answer, from what it shows: BUY SHIP (ContinueButton) hidden is the credits' refusal (the update 0x47FEF0
// hides it when the net is over the cash and ShipBuyProblem stands); shown, the handler's own tests decide.
inline int WindowSays(bool partner, bool ship, bool gate, bool buttonShown)
{
    if (!partner)
        return kNoPartner;
    if (!ship)
        return kNoShip;
    if (!buttonShown)
        return kNeedCredits;
    return gate ? kGate : kMay;
}
} // namespace finalrules
