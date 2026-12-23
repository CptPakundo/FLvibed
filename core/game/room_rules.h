// A dealer's click and the room's change, pure (core\host\dealerhook.cpp; docs\game\bases.md "A dealer clicked while the room
// changes"). The nav bar takes no press of its buttons then; a dealer's click has no such test in the original 1.1.
#pragma once

namespace room
{
// The nav bar and its room, as the game's own frame reads them
struct Change
{
    bool fadingOut = false, fadingIn = false; // NavBar +0x3BC, +0x3C4
    bool cameraMoves = false;                 // RoomInfo +0x1338
    bool cursorOff = false;                   // [0x6107DC] 0: a scene, a move or a load has the screen
};
constexpr int kTrader = 2, kShipDealer = 3, kEquipmentDealer = 4; // a room character's role (+0x300)

// The room is on its way to another one: no dealer opens now
inline bool Fades(const Change& c) { return c.fadingOut || c.fadingIn; }
// This character's click is dropped: his room goes, or a scene or a load has the screen. A camera move alone drops nothing: his window
// opens when it has arrived.
inline bool DropsClick(const Change& c, int role)
{
    return role >= kTrader && role <= kEquipmentDealer && (Fades(c) || (c.cursorOff && !c.cameraMoves));
}
// A dealer of another room clicked in a camera move: the room is entered, his click not kept for it (HD Edition's rule: kept only with
// the cursor on). The game plays a kept click back after the fade, on a bare pointer (0x43EBD3).
inline bool ForgetsClick(const Change& c) { return c.cursorOff; }
} // namespace room
