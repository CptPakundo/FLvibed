// FLvibed - the time left of a goto or a dock (HUD 2's maneuver chip; hudinfo::ArrivalEta) as a pure function of what it
// reads per refresh (GitHub 96; audit 157_ E, the replay of recorded game state): `In` holds every read (the ship's place,
// way and back axis, its flight model, the game's dock state, the target's pose, box, radius and bays, the clock), `Memo`
// what it carries between refreshes (the dock's first read, the dock state's clock). hudinfo.cpp fills `In` from the game
// and records it (`hudinfo etarec`); tests\unit\arrival_replay_test.cpp runs the same function on the recorded legs
// (tests\unit\fixtures\eta\*.tsv). The row format: Row / ParseRow below. Pure (no game): compiled into the unit tests.
#pragma once
#include "common.h"
#include "game/flight.h"

#include <string>
#include <vector>

namespace arrival
{
// The game's dock state (ai::DockPathRead's fields: ai.h)
struct Dock
{
    int state = 0;
    u32 flags = 0;
    bool lane = false, bay = false, points = false, spline = false;
    float dest[3] = {}, facing[3] = {}, intercept[3] = {}, saved[3] = {};
    float radius = 0, cap = 0;
    float sp[4][3] = {};
};
// A dock bay of the target (space::DockBay)
struct Bay
{
    int index = -1, type = -1;
    float mount[3] = {}, p1[3] = {}, p2[3] = {};
    float radius = 0; // the bay's docking sphere (get_dock_hardpoints; 0 unknown: a row recorded before it)
};
// Everything one refresh reads. The `...Ok` flags are the reads' own answers (false: that read failed).
struct In
{
    double now = 0;     // seconds (perf::Now)
    u32 target = 0;     // the object counted to
    bool dock = false;  // a dock (else a goto)
    bool meOk = false;  // space::ObjectPos(the player ship)
    float me[3] = {};
    bool modelOk = false; // flight::ReadModel and fl::PlayerKinematics
    flight::Model m;
    float vel[3] = {}, back[3] = {}; // the ship's way (m/s) and back axis (rot's column 2)
    bool read = false;                // the player's dock state read (dock, the target targeted, ai::DockPath)
    Dock dp;
    bool poseOk = false; // space::ObjectPose(target)
    float c[3] = {}, rot[9] = {};
    bool posOk = false; // space::ObjectPos(target)
    float pos[3] = {};
    float targetRadius = 0, shipRadius = 0; // physical radii (0 unknown)
    bool extOk = false;                     // the target's box (get_surface_extents), in its own axes
    float mn[3] = {}, mx[3] = {};
    bool typeOk = false; // the target's CSimple type (the goto's range)
    u32 type = 0;
    bool portOk = false; // ai::DockPort: the port held and the bay index it left
    u32 port = 0;
    int portIndex = -1;
    std::vector<Bay> bays; // space::TargetDockBays (a berth only)
};
// What the countdown carries between refreshes (the statics of hudinfo::ArrivalEta)
struct Memo
{
    u32 firstOf = 0;
    double firstAt = 0, lastAt = 0;
    int stateWas = -1;
    double stateAt = 0, gotoEndAt = 0;
    // the dock's last state really read (not guessed): its target (0 none in this dock), when, what (not in the `M` row:
    // a recording starts before its dock)
    u32 readOf = 0;
    double readAt = 0;
    Dock readDp;
};
// The parts of an answer (the `hudinfo` verb's `arrival` line)
struct Parts
{
    char kind = '-'; // b base, p planet ring, g gate, r lane ring, h hole, o goto, d dock not read
    float turn = 0, run = 0, seq = 0, rest = 0, shortBy = 0, cruiseOff = 0, closing = 0, d = 0, total = -1;
    int assigned = 0, index = -1, cruise = 0;
};

// Seconds until the goto / dock arrives (-1 unknown); updates `memo`, fills `parts` when it answers.
float Eta(const In& in, Memo& memo, Parts& parts);
// While the dock waits in the game's queue (the server's reply 3; hudinfo::QueueWait, once per queued refresh after Eta,
// `now` that refresh's In::now): the time after the goto's end is held at the queue's latest refresh, so a jump hole's
// start (kHoleJumpStart after the grant) counts from the grant, not from the goto's end (it decayed to its 0.05 s floor
// while held, the countdown after the grant up to 0.6 s short). Only a hole reads it (Eta: gotoEndAt). The replay
// (tests\unit\arrival_replay_test.cpp) does the same at each `Q` row. Not seen in game (no hole queue recorded).
void HoldQueued(Memo& memo, double now);
// A berth's last states (6 / 7 / 9) fly at this speed cap (EnterState 6 / 7 / 9: cap 18 = .data 0x063EBDB8), m/s
constexpr float kBerthCap = 18;

// A jump's time left (hudinfo::Jumping; measured 17 Nov 2026, docs\FREELANCER_RE.md "Docking and jumps"): `total` the
// gate's jump_effect times (space::JumpSeconds), `since` seconds from the docking sequence's start, `arrivedAgo` seconds
// since the system changed (< 0: not yet), both on the game clock (hudinfo::Jumping, gameclock.h). Never below kJumpHold (0:01) while the jump runs. `holeFlight` (a jump hole's,
// HoleFlight at the sequence's start; < 0 a gate): the flight into the hole before its tunnel.
float JumpLeft(float total, float since, float arrivedAgo, float holeFlight = -1);
// A jump hole's flight from the ship into the hole, seconds, from the dock's last read before its jump sequence started
// (`last`: Eta's In, the dock read as a hole, 0x800); -1 when `last` is not a hole's or lacks the ship, the hole or the
// engine.
float HoleFlight(const In& last);

// A recorded leg as text (hudinfo.cpp writes it): a header line `# arrival/1 <name>`, the memo (`M`), then per
// refresh an `F` row (the columns of In; a cell left empty = the row before's), the shown value after it (`S raw shown cine`),
// the first jump read (`J now`) and the real end (`E now`). Row writes `in` against `prev` (null: every cell).
std::string Row(const In& in, const In* prev, float raw);
std::string MemoLine(const Memo& m);
// Reads an `F` row's cells onto `in` (which holds the row before's); false when the line is not one. `raw`: the answer
// recorded with it.
bool ParseRow(const std::string& line, In& in, float& raw);
bool ParseMemo(const std::string& line, Memo& m);
} // namespace arrival
