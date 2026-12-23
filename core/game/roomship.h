// The player's ship in a base's room and that room's camera (docs\game\bases.md "The room's camera", "The ship's hardpoints in the
// room"): read fresh at every call, nothing of the game's kept here. False: no room, no ship in it, no camera, or a read that does
// not hold together. Writes: the camera's pose and near plane (Write, WriteNear), which stand while no move of the game's own runs
// (Now::moving), and during such a move its start fields and its end (SteerMove, EndMove: the move flown by us on its own way).
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace roomship
{
struct Pose // the room's: by rows (a camera's columns: right, up, back), and the place
{
    float r[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, p[3] = {};
};
struct Now
{
    u32 room = 0, camera = 0, ship = 0, summary = 0; // whose facts these are: compared, never followed
    Pose eye;                   // the camera
    float tanX = 0, tanY = 0;   // the tangents of its half angles, as its picture is drawn (the wide screen's fit in them)
    float nearZ = 0, farZ = 0;
    bool moving = false;        // the game flies it
    Pose body;                  // the ship: its place is its mark's
    int instance = -1;          // its engine instance
};
bool Read(Now& out);
struct Hardpoint
{
    // (the game's place for it is left out: it is in the frame of the ship's PART it is on - a wing, an engine - and the part's
    // instance reads 0 here, the list is the model's. Where it stands: the ship's file, shipshape.h Model::mounts)
    std::string name;   // as the ship's file has it
    int instance = -1;  // what is mounted there; -1 nothing
};
// Every hardpoint of the ship of `n`; false: none, or the summary does not read
bool Hardpoints(const Now& n, std::vector<Hardpoint>& out);
// The camera's pose, where `n` was read this frame; not while a move of the game's runs, unless `during` (the move's own next step
// writes over it: it reads its own fields, never the camera's pose). False: not written
// `nearZ` over 0: the camera's near plane too (+0x1C, read by the room's draw each frame: docs\game\bases.md; the game's own move
// starts from it)
bool Write(const Now& n, const Pose& eye, bool during = false, float nearZ = 0);
// The game's own move of the camera (docs\game\bases.md "The room camera's move": room +0x1338 .. +0x13A0, step 0x449990): its
// clock, its start and its goal (poses, the view's angle, near and far plane). False: none runs, or it does not read
struct Move
{
    float length = 0, elapsed = 0;
    Pose from, to;
    float fromFov = 0, fromNear = 0, fromFar = 0, toFov = 0, toNear = 0, toFar = 0;
};
// `running` given: its fields read also when none runs (the last move's, for a status), and whether one runs
bool ReadMove(const Now& n, Move& out, bool* running = nullptr);
// Its next step, `dt` from now, draws `eye` with that angle and those planes: its start written so (made up for the share of the way
// that step takes), its clock set back to 0, its goal and its end untouched. Left alone after, it flies straight from there to its own
// goal in its own time and ends as it would have (fails open). False: not written
bool SteerMove(const Now& n, const Pose& eye, float fov, float nearZ, float farZ, float dt);
// Its clock at its end: its next step lands on its own goal and runs its own end (the dealer's window opens ...); `nearZ` over 0: the
// goal's near plane that it lands with; `place` (3 floats): the goal's place it lands on (its turn and angle the game's own)
bool EndMove(const Now& n, float nearZ = 0, const float* place = nullptr);
// The near plane alone, where `n` was read (also while the game's move runs: it starts from the camera's own fields and ends on its
// goal's near plane). False: not written
bool WriteNear(const Now& n, float nearZ);
} // namespace roomship
