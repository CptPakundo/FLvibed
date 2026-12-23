// The bases the player knows, as the nav map's own base list has them (layer 7, BuildBaseList 0x4A2370), with what that list does not say: who each
// belongs to. And another system opened on the map, as a press on that list's row or on a gate opens it. Fails closed: nothing read, no list.
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace mapbases
{
struct Base
{
    u32 id = 0, object = 0, system = 0; // the base, its object in space, the system's id
    u32 nameIds = 0, systemIds = 0;
    float pos[3] = {};                  // the object's place, metres
    std::string faction;                // the reputation group of the object as the game loaded it (its nickname), "" none
};
// Every visited base of a visited system, in the universe's order. False: not read (a symbol missing, or bad memory: logged once)
bool Read(std::vector<Base>& out);
// The map at `root` opens this system: the map's own pending switch (+0x878), which its update takes when nothing moves - out of the universe's
// view it flies in, from another system it changes at once. False: no such system, or the field does not read
bool OpenSystem(u32 root, u32 system);
// The base behind an object of a system (0x497870: the record whose nickname hashes to it), 0 none
u32 BaseBehind(u32 system, u32 object);
// The zone at the map's selected point whose card the player may read, as the map's own INFO offers it (0x493924, 0x49ED29): the smallest zone
// there with an infocard that they have found. False: none, the universe's view, or not read
struct Zone
{
    u32 id = 0, nameIds = 0, infoIds = 0; // (a zone with a card can have no name)
    u8 visit = 0;                         // (its own byte; the player's visit map is another)
};
bool ZoneAt(u32 root, Zone& out);
// The other members of the player's group as the open map has them from the server (one who is docked stands at their base). In the game's
// map each is a mark; who it is only its tip said
struct Member
{
    float pos[3] = {};
    u32 base = 0, system = 0;
    int rep = 0; // (space::RepName)
};
std::vector<Member> Members();
} // namespace mapbases
