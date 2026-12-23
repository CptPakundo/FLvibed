// FLvibed - route 1's rewind spike (TEST ONLY; plan 3 unit R1-3, tier T1): core\host\rewind.cpp. A held world (core\host\engine.cpp)
// keeps a copy of the game's writable memory taken at the hold and puts it back later, so the world goes on from the kept frame.
// Only in a silent engine (engine::On); a player's game never reaches any of it.
#pragma once

namespace rewind
{
enum Op
{
    kNone,
    kSnap,    // keep the writable memory now
    kRestore, // put the kept memory back: the world goes on from the kept frame
    kHashRef, // hash the kept regions now, as the reference
    kHashCmp, // hash them again and compare page by page with the reference
};
struct Keep // memory the rewind leaves as it is (the hold's own counting: the bench's steps stay counted)
{
    void* at;
    size_t size;
};
// `engine snap | restore | hash ref | hash cmp`: asked; done at the hold's next look (Point), before the next command is read.
// False (and why in `o`) when refused at once.
bool Ask(Op op, std::string& o);
// at rest at the hold, after the commands were read (the same place each time: a restore returns from here as the snapshot did)
void Point(const Keep* keeps, int n);
bool Pending();
// `engine rewind`: what the last operations did (times, bytes, regions, threads; a refusal and its reason; the last comparison)
void Status(std::string& o);
} // namespace rewind
