// Where the player's guns aim while they are not the player's: one table, set each frame by whoever works them, read by the Autopilot
// module's host part (modules\autopilot\src\host\main.cpp). A gun it does not list aims where the game's own fire commands do.
#pragma once
#include "common.h"

struct GunPoints
{
    static constexpr int kMost = 16;
    // what the game's own fire commands aim at (the missile key, a launcher's slot): the cursor's ray, or with `commands` this point
    bool commands = false;
    float command[3] = {};
    // a listed gun fires at its own point only: the player's trigger, theirs for the rest, would be refused by its angle, and a refusal
    // starts the refire delay anew (CEGun::Fire 0x62976E0), so it would never fire while the trigger is held (the turret helper)
    bool ownOnly = false;
    // the player's ship (CShip, only compared) and its guns that have a point of their own
    const void* ship = nullptr;
    int n = 0;
    u16 gun[kMost] = {}; // Weapon::subObj
    float at[kMost][3] = {};
};
