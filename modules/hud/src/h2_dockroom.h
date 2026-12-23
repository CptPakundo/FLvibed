// The dealer's room round the ship, for the hardpoint camera (h2_dockcam.h): its model's triangles, read from the install and placed
// where the engine has it now (core\game\dockroom.h Walls). How the model is found, with no name of any install written here: the base
// (universe.ini) -> its rooms' files -> the room's scripts -> the models petaldb.ini lists as rooms that a script names; of those the
// one the engine holds now, told by its root part's file name, which is the engine's name for it (Things). See-through materials
// (a type with Ot: light shafts, glass) are no wall.
// The carts and the dealer's own show pieces on the floor are not read; nor is anything that moves.
#pragma once
#include "game/dockroom.h"
#include "game/roomship.h"
#include "game/screens/reticle_look.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace h2dockroom
{
struct Thing
{
    std::string name; // its archetype's in the engine: the root part's file name in its model's file
    roomship::Pose at;
    int instance = -1;
};
// Every model the engine holds now that hangs on no other: the room's, the ship, the interface's
void Things(void* engine, std::vector<Thing>& out);

// A room's walls, read on the looks' worker (archlook.h); not touched by the game's thread until `back`
struct Read
{
    unsigned base = 0;             // universe.ini's nickname, as its id
    std::string room;              // the room's nickname less the base's (baseinfo.h RoomKey)
    dockcam::V3 mid;               // the ship's mark
    std::vector<Thing> things;     // as the room was entered
    dockcam::Walls walls;          // not ok: `why`
    std::string file, why;
    std::atomic<bool> back{false};
};
void Job(const reticlelook::Files& files, Read& r);
} // namespace h2dockroom
