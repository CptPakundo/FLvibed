// FLvibed - the game's target indicators as data (docs\research\target-info-display.md 3.1, 3.3): the object behind `Targetable_Objects` and its per-contact records,
// read at the game's own rate. Record layout decoded from 0x4ED180 and 0x4EF030 (decompiled; probe T4 owes the agreement with a projection): a vector at +0x370,
// stride 0x34. Fails closed: a vtable or a bound that does not match reads as no records. Decode is pure for the tests.
#pragma once
#include "common.h"

#include <cmath>
#include <cstring>
#include <cwctype>
#include <string>

namespace indicators
{
constexpr u32 kOwner = 0x38;      // the object = the control - 0x38
constexpr u32 kRecBegin = 0x374, kRecEnd = 0x378, kStride = 0x34;
constexpr u32 kCorners = 0x7A0, kHats = 0x7B0, kDiamond = 0x7B4; // the art the draw tests before use
// the lead points (docs\game\hud.md "The lead points"): a list head, its nodes next, prev, the object's watcher (its IObjInspect + 8; 0 once it is
// gone), the point in the world and on the screen; whether the aim snaps to one
constexpr u32 kLeads = 0x914, kAimSnapped = 0x928;
constexpr u32 kLeadWatcher = 0x8, kLeadWorld = 0x10, kLeadScreen = 0x1C;
constexpr u32 kTextControl = 0x40C;
constexpr int kMaxRecords = 1024;

struct Mark
{
    u32 flags = 0;
    float x = 0, y = 0, z = 0; // on the screen, pixels and depth
    float world[3] = {};
    u32 id = 0;
    float s = 0;       // the bracket's size term
    float distance = 0;
    bool onScreen = false;
    bool hot = false;                         // the mouse is on it
    bool watched = false;                     // the mission watches it (the client object's +0xA8: the bracket's hat)
    bool player = false;                      // another player's ship (CShip +0x2BD)
    bool objective = false, waypoint = false; // it carries the objective's navmarker / the player's own waypoint
};

// One record's fields out of its 0x34 bytes.
inline Mark Decode(const u8* rec)
{
    Mark m;
    memcpy(&m.flags, rec, 4);
    memcpy(&m.x, rec + 4, 4), memcpy(&m.y, rec + 8, 4), memcpy(&m.z, rec + 0xC, 4);
    memcpy(m.world, rec + 0x10, 12);
    memcpy(&m.id, rec + 0x1C, 4);
    memcpy(&m.s, rec + 0x20, 4);
    memcpy(&m.distance, rec + 0x28, 4);
    m.onScreen = rec[0x2D] != 0;
    m.hot = rec[0x24] != 0, m.watched = rec[0x2C] != 0, m.player = rec[0x2E] != 0;
    m.objective = rec[0x30] != 0, m.waypoint = rec[0x31] != 0; // (written by 0x4ED180, read by the marks' draw 0x4EBF70)
    return m;
}

// How many records a vector's two ends hold: 0 for anything that is not a whole, sane count.
inline int Count(u32 begin, u32 end)
{
    if (!begin || end < begin || (end - begin) % kStride)
        return 0;
    const u32 n = (end - begin) / kStride;
    return n > static_cast<u32>(kMaxRecords) ? 0 : static_cast<int>(n);
}

// The two waypoint records beside the list (decompiled 0x4ED180, which rebuilds them each frame; not verified in game): the
// list's 0x34-byte shape (Decode), plus a byte +0x2F set when the record stands this frame. 0: the first entry of the
// player's waypoint list, when it is in the player's system (at its object's position when it has one); 1: the current
// objective's navmarker in the player's system. The draw 0x4EE260 hands each to 0x4EBDE0 on the screen (the diamond) or to
// 0x4F0620 off it (the waypoint arrow, art +0x7B8 / +0x7D4).
constexpr u32 kWaypointRec[2] = {0x380, 0x3B4};
constexpr u32 kWaypointShown = 0x2F;

// One waypoint record's bytes as a mark: only in flight (gamemode Space / SpaceUi) and when the record stands. Out of flight
// the bytes are no waypoint (the launch cutscene read record 1 standing at 0,0; 28 Nov 2026). Pure for the tests.
inline bool WaypointFrom(bool inFlight, const u8* rec, Mark& out)
{
    if (!inFlight || !rec || !rec[kWaypointShown])
        return false;
    out = Decode(rec);
    return true;
}

// THE PLACES THE PLAYER IS SENT TO (ReadWay): the player's own first waypoint, and the objective's. The game has a record for an
// objective with a navmarker or an object of its own (record 1), none for one that only NAMES an object the mission marks (M01a "Fly to
// the Transport USV Brandt": the text, and Act_MarkObj transport1): there the game shows the object's mark alone. So the line and
// the waypoint's mark had nowhere to go for most of the story's steps (the maintainer, 21 Dec 2026).
enum WayRec : int
{
    kWayOwn = 0, // (kWaypointRec's places)
    kWayGoal = 1,
};
// the objective's record on no object and at 0, 0, 0 is no place: M01a's "Dock with the Trade Lane" carries such an 'N' beside its
// ring (core\host\events.cpp NavSet), which the game falls back on while the ring does not resolve
inline bool Placed(const Mark& m) { return m.id || m.world[0] != 0 || m.world[1] != 0 || m.world[2] != 0; }
// the place the navigation line runs to: the one the player set, else the objective's; -1 none
constexpr int LineTo(bool own, bool goal) { return own ? kWayOwn : goal ? kWayGoal : -1; }
// does the objective's line say this name, as whole words, case aside ("Fly to the Transport USV Brandt": "USV Brandt")? A name
// of one or two letters says nothing
inline bool Says(const std::wstring& line, const std::wstring& name)
{
    constexpr size_t kLeast = 3;
    if (name.size() < kLeast || line.size() < name.size())
        return false;
    for (size_t at = 0; at + name.size() <= line.size(); ++at)
    {
        size_t n = 0;
        while (n < name.size() && towlower(line[at + n]) == towlower(name[n]))
            ++n;
        const size_t end = at + n;
        if (n == name.size() && !(at && iswalnum(line[at - 1])) && !(end < line.size() && iswalnum(line[end])))
            return true;
    }
    return false;
}

// A screen bearing in degrees, 0 = right, clockwise (hud2_impl.h Model tailAng's convention), of a world point seen by a
// camera: rot's columns its right / up / back axes, pos its place, sx / sy its pixels per unit of x / -z and y / -z (their
// signs give the screen's directions). In front or behind alike: the side the point lies on, so an off-screen mark's arrow
// points the way to turn. False when the point lies on the view axis (ahead or behind: no side) or a value is not finite.
inline bool Bearing(const float rot[9], const float pos[3], float sx, float sy, const float world[3], float& deg)
{
    const float d[3] = {world[0] - pos[0], world[1] - pos[1], world[2] - pos[2]};
    const float vx = rot[0] * d[0] + rot[3] * d[1] + rot[6] * d[2], vy = rot[1] * d[0] + rot[4] * d[1] + rot[7] * d[2];
    const float dx = sx * vx, dy = sy * vy; // (screen pixels: x right, y down)
    if (!std::isfinite(dx) || !std::isfinite(dy) || (dx == 0 && dy == 0))
        return false;
    deg = atan2f(dy, dx) * 57.29577951f;
    return true;
}

// A world point's place in a ship's own frame, degrees: the yaw clockwise from ahead, the pitch up; rot's columns the ship's
// right / up / back, pos its middle. False at the ship's middle or when a value is not finite (no side made up).
inline bool ShipBearing(const float rot[9], const float pos[3], const float world[3], float& yaw, float& pitch)
{
    const float d[3] = {world[0] - pos[0], world[1] - pos[1], world[2] - pos[2]};
    const float right = d[0] * rot[0] + d[1] * rot[3] + d[2] * rot[6], up = d[0] * rot[1] + d[1] * rot[4] + d[2] * rot[7];
    const float ahead = -(d[0] * rot[2] + d[1] * rot[5] + d[2] * rot[8]), n2 = right * right + up * up + ahead * ahead;
    if (!std::isfinite(n2) || n2 < 1e-6f)
        return false;
    yaw = atan2f(right, ahead) * 57.29577951f, pitch = atan2f(up, sqrtf(right * right + ahead * ahead)) * 57.29577951f;
    return true;
}

// The object, 0 when it is not there (cached by its vtable, looked up again after a rebuild).
uintptr_t Object();
// Up to `max` records of the frame the game last built; the count read. `whole`: every record the game holds is among them.
int Read(Mark* out, int max, bool* whole = nullptr);
// Waypoint record `which` (kWaypointRec) into `out`: false out of flight (gamemode::Detect not Space / SpaceUi: the menus, a
// base, a cutscene or docking camera), or when the object or the record does not read or it does not stand (WaypointFrom).
bool ReadWaypoint(int which, Mark& out);
// The place `which` (WayRec) the player is sent to: that record, and for the objective without one the object the mission marks that
// the objective's own line names (Says), no hostile one (a fight's targets are no way to fly): its id and place, the rest unread.
bool ReadWay(int which, Mark& out);
} // namespace indicators
