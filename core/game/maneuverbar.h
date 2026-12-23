// The game's maneuver bar as facts: its buttons (hud.ini [Maneuvers], a mod's too), which one runs, which the game would take
// now, and the press. For a HUD that draws the row itself while the game's bar is hidden: docs\game\menus.md "The maneuver bar".
#pragma once
#include "common.h"

namespace maneuverbar
{
constexpr int kMost = 4; // (the game makes four buttons, whatever the file says: 0x4D7B50)
struct Button
{
    int op = -1;        // its maneuver (ai.h OpType: free flight 19, goto 2, dock 7, formation 10)
    int cmd = 0;        // its command (a key's, USER_MANEUVER_*)
    u32 ids = 0;        // its name in the game's words
    bool on = false;    // it runs now
    bool possible = false; // the game would take it now (its own question, asked each frame by its own bar)
    char mesh[0x80] = {};  // its picture's model, lit and grey, as hud.ini [Maneuvers] names them (under DATA; "" none): the
    char gray[0x80] = {};  // record's own copies (0x4D7784, 0x4D77E4: a length, then the text, 0x80 at most)
};
// The bar's buttons in its order; 0 and `why` null: no ship flies; 0 and `why`: the bar does not read
int Read(Button out[kMost], const char*& why);
// What its file says of the buttons alone (op, cmd, ids, mesh, gray): no maneuver is asked about. 0 and `why` null: the bar is
// not made yet; 0 and `why`: it does not read
int Made(Button out[kMost], const char*& why);
// Whether the game would take maneuver `op` now: the answer the bar's own picture of it has (Button::possible). Asked for one alone, by what offers it
// elsewhere (contextact.h). True where the question cannot be asked: the game answers the press itself
bool Takes(int op);
// The button pressed, as its key is: the game answers itself (its voice, a refusal), a mission's lock too. False: no such button,
// or the read faulted (logged)
bool Press(int op);
} // namespace maneuverbar
