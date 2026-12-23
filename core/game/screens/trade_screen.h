// FLvibed - the trade between two players in space (NN_Trade): what its window says now, and the presses of its own controls. The game's window
// keeps the trade, every check of it and every word to the server; nothing here calls the server itself. Everything is read anew at each call from
// the game's own pointer to the open window (exe::TradeWindow), so no address of it is kept over a frame or over a press.
// docs\game\multiplayer.md "The trade window".
#pragma once
#include "common.h"

#include <iosfwd>
#include <string>
#include <vector>

namespace tradescreen
{
// The window's three lists.
enum Side
{
    kTheirs, // what the other player gives
    kMine,   // what the player gives
    kCargo,  // what the player has left to give: credits, and all that is neither mounted nor a mission's
    kSides
};
struct Item
{
    u16 id = 0;   // its number in its ship's list (credits: the window's own)
    u32 arch = 0; // 0: credits
    int count = 0;
    float health = 1; // 0..1
    bool operator==(const Item& o) const { return id == o.id && arch == o.arch && count == o.count && health == o.health; }
    bool Same(const Item& o) const { return id == o.id && arch == o.arch; } // (the same entry, whatever its number)
};
struct Model
{
    u32 root = 0;
    u32 ship = 0;              // the other ship's id in space
    std::wstring name, partner; // as the window writes them. Never in a log line
    std::vector<Item> items[kSides];
    bool accepted = false, theyAccepted = false; // as the window's two texts say it
    float used = 0, theirUsed = 0, theirHold = 0; // the holds as they will be after the trade (the game's own reckoning); theirHold 0: not known
    // the window asks how many, for one entry of kCargo or kMine: from kCargo `value` are added to the offer, from kMine `value` stay in it
    bool asks = false;
    Side from = kCargo;
    Item of;
    int least = 0, most = 0, value = 0;
    bool closing = false; // CLOSE was pressed: the window goes when the server answers
};
// The open trade window, 0 none.
u32 Open();
// Which of the windows opened so far it is: the number goes up as one opens and as it goes, so two at one address are told apart. Step counts each frame.
unsigned Visit();
void Step();
// ... the open window while HUD 2 draws it in its own way over the flight (modules\hud\src\h2_menus_trade.cpp), else 0. Said by the window itself: HUD 2
// takes its "can be picked" bit while it stands for it and gives it back with it (modules\hud\src\pages\sight.h); the game never clears it. The flight
// is the flight's then; A, B, X, Y and the D-pad are the window's, every other button the ship's.
u32 OverFlight();
// The window into `m`. False: none is open, or it cannot be read (it stays the game's); `m` is of no use then.
bool Read(Model& m);

enum class Picked
{
    No,   // not done: the entry is gone, or the window is at something else
    Asks, // the window asks how many now (Model::asks)
    Full  // it asked nothing: none of it fits into the other ship (the game says so aloud)
};
// The entry `e` of kCargo or kMine pressed.
Picked Pick(Side side, const Item& e);
// The answer to how many: `value` as Model::value means it, and the window's own ACCEPT beside it; or its CANCEL.
bool Amount(int value);
bool AmountCancel();
// ACCEPT TRADE and the window's X (that ends the trade for both).
bool Accept();
bool Close();

// TEST ONLY (the test switch): the window in a world with no second player. docs\game\multiplayer.md "The trade window", its test.
std::string Command(std::istream& in);
void TestStep();  // (Step's: the server's table given back once the world it was taken in has gone)
int Blind(int n); // the next `n` reads of the window fail; the number that was left
} // namespace tradescreen
