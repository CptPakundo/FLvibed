// core\game\screens\final_rules.h (pure): may BUY SHIP go at the ship dealer's final stage (audit 178_ U3), the game's checks
// in the game's order, the net in its 32-bit sum, the window's own answer.
#include "test.h"

#include "game/screens/final_rules.h"

#include <climits>

using namespace finalrules;

namespace
{
Deal Ready(int price, int tradeIn, int dealerSide, int playerSide, int cash)
{
    Deal d;
    d.read = d.partner = d.ship = true;
    d.price = price, d.tradeIn = tradeIn, d.dealerSide = dealerSide, d.playerSide = playerSide, d.cash = cash;
    return d;
}
} // namespace

void Test_final_rules()
{
    // The net: price - trade-in - what goes to the dealer + what stays (U0's run: 17020 - 4800 - 150 + 1000)
    CHECK(Net(Ready(17020, 4800, 150, 1000, 0)) == 13070);
    CHECK(Net(Ready(9170, 4800, 0, 0, 0)) == 4370); // (the purchase charged 4370 exactly, 6 Nov 2026)
    // the credits at the net buy (cash >= net, JGE), one below refuses with the game's IDS
    CHECK(May(Ready(17020, 4800, 150, 1000, 13070)) == kMay);
    CHECK(May(Ready(17020, 4800, 150, 1000, 13069)) == kNeedCredits);
    CHECK(May(Ready(17020, 4800, 150, 1000, 500000)) == kMay);
    // a trade-in move to the dealer lowers the net, one back raises it
    CHECK(May(Ready(17020, 4800, 1150, 1000, 12070)) == kMay);
    CHECK(May(Ready(17020, 4800, 150, 2000, 13070)) == kNeedCredits);
    // a net under 0 (the trade-in worth more than the ship): any cash buys
    CHECK(Net(Ready(1000, 4800, 0, 0, 0)) == -3800 && May(Ready(1000, 4800, 0, 0, 0)) == kMay);
    // the game's 32-bit sum: wraps, never undefined
    CHECK(Net(Ready(INT_MAX, -1, 0, 0, 0)) == INT_MIN);
    // the order: not read, no partner, no ship, the gate, then the credits
    {
        Deal d = Ready(17020, 4800, 0, 0, 0);
        d.gate = true;
        CHECK(May(d) == kGate);
        d.ship = false;
        CHECK(May(d) == kNoShip);
        d.partner = false;
        CHECK(May(d) == kNoPartner);
        d.read = false;
        CHECK(May(d) == kNotRead);
        CHECK(May(Deal()) == kNotRead);
    }
    // the window's answer: BUY SHIP hidden is the credits' refusal; shown, the gate decides
    CHECK(WindowSays(true, true, false, true) == kMay);
    CHECK(WindowSays(true, true, false, false) == kNeedCredits);
    CHECK(WindowSays(true, true, true, true) == kGate);
    CHECK(WindowSays(false, true, false, true) == kNoPartner);
    CHECK(WindowSays(true, false, false, true) == kNoShip);
    // the two agree where the game's own pair does: the button stands exactly when the credits cover the net (no shadow)
    for (int cash = 13060; cash <= 13080; ++cash)
    {
        const Deal d = Ready(17020, 4800, 150, 1000, cash);
        const bool shown = cash >= 13070;
        CHECK((May(d) == 0) == (WindowSays(true, true, false, shown) == 0));
    }
}
