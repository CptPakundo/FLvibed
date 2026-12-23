// roomship.h: the reads, each guarded.
#include "roomship.h"

#include "dockcam.h"
#include "flexe.h"
#include "game/room_change.h"

#include <cmath>
#include <cstring>

namespace roomship
{
namespace
{
constexpr u32 kShipRoom = 0x08, kShipPlace = 0x34, kShipTurn = 0x40, kShipInstance = 0x70, kShipSummary = 0x74, kShipCount = 0x78, kShipOn = 0x7C;
constexpr u32 kRoomCamera = 0x500, kRoomMoving = room::kCameraMoves;
constexpr u32 kCamNear = 0x1C, kCamFar = 0x20, kCamTanX = 0x24, kCamTanY = 0x28, kCamTurn = 0x5C, kCamPlace = 0x80;
constexpr u32 kSumCount = 0x04, kSumNames = 0x08;
constexpr u32 kMostHardpoints = 512;

// three rows of unit length, square to each other, right-handed
bool Turns(const float* m)
{
    for (int i = 0; i < 3; ++i)
        for (int j = i; j < 3; ++j)
        {
            const float d = m[i * 3] * m[j * 3] + m[i * 3 + 1] * m[j * 3 + 1] + m[i * 3 + 2] * m[j * 3 + 2];
            if (!(std::fabs(d - (i == j ? 1.0f : 0.0f)) < 0.01f))
                return false;
        }
    return m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]) > 0;
}
bool Stands(const float* p) { return std::fabs(p[0]) < 1e5f && std::fabs(p[1]) < 1e5f && std::fabs(p[2]) < 1e5f; } // (not a number: false)

bool ReadRaw(Now& n)
{
    __try
    {
        if (!exe::RoomShipAt.ok() || !exe::RoomInfo.ok() || !exe::RoomInfoOwner.ok())
            return false;
        n.ship = Mem<u32>(exe::RoomShipAt);
        n.room = hk::Call<u32(__thiscall*)(u32)>(exe::RoomInfo, static_cast<u32>(exe::RoomInfoOwner.get()));
        if (!n.ship || !n.room || Mem<u32>(n.ship + kShipRoom) != n.room)
            return false;
        n.camera = Mem<u32>(n.room + kRoomCamera), n.summary = Mem<u32>(n.ship + kShipSummary);
        if (!n.camera || !n.summary)
            return false;
        n.moving = Mem<u8>(n.room + kRoomMoving) != 0;
        n.nearZ = Mem<float>(n.camera + kCamNear), n.farZ = Mem<float>(n.camera + kCamFar);
        n.tanX = Mem<float>(n.camera + kCamTanX), n.tanY = Mem<float>(n.camera + kCamTanY);
        memcpy(n.eye.r, reinterpret_cast<const void*>(n.camera + kCamTurn), 36), memcpy(n.eye.p, reinterpret_cast<const void*>(n.camera + kCamPlace), 12);
        memcpy(n.body.r, reinterpret_cast<const void*>(n.ship + kShipTurn), 36), memcpy(n.body.p, reinterpret_cast<const void*>(n.ship + kShipPlace), 12);
        n.instance = Mem<int>(n.ship + kShipInstance);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool ReadPoint(u32 summary, u32 on, u32 i, char (&name)[64], int& instance)
{
    __try
    {
        const char* s = Mem<const char*>(Mem<u32>(summary + kSumNames) + i * 4);
        strncpy_s(name, s ? s : "", _TRUNCATE);
        instance = on ? Mem<int>(on + i * 4) : -1;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool ReadCount(const Now& n, u32& count, u32& on)
{
    __try
    {
        if (!exe::RoomShipAt.ok() || Mem<u32>(exe::RoomShipAt) != n.ship || Mem<u32>(n.ship + kShipSummary) != n.summary)
            return false;
        count = Mem<u32>(n.summary + kSumCount), on = Mem<u32>(n.ship + kShipOn);
        return count && count <= kMostHardpoints && Mem<u32>(n.ship + kShipCount) == count;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool WriteRaw(u32 camera, const Pose& eye, float nearZ)
{
    __try
    {
        memcpy(reinterpret_cast<void*>(camera + kCamTurn), eye.r, 36), memcpy(reinterpret_cast<void*>(camera + kCamPlace), eye.p, 12);
        if (nearZ > 0 && nearZ < Mem<float>(camera + kCamFar))
            *reinterpret_cast<float*>(camera + kCamNear) = nearZ;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
} // namespace

bool Read(Now& out)
{
    out = Now();
    if (!ReadRaw(out))
        return false;
    return Turns(out.eye.r) && Stands(out.eye.p) && Turns(out.body.r) && Stands(out.body.p) && out.tanX > 0.01f && out.tanX < 20 && out.tanY > 0.01f &&
           out.tanY < 20 && out.nearZ > 0 && out.farZ > out.nearZ;
}
bool Hardpoints(const Now& n, std::vector<Hardpoint>& out)
{
    out.clear();
    u32 count = 0, on = 0;
    if (!n.ship || !ReadCount(n, count, on))
        return false;
    for (u32 i = 0; i < count; ++i)
    {
        Hardpoint h;
        char name[64] = {};
        if (!ReadPoint(n.summary, on, i, name, h.instance))
            return out.clear(), false;
        if (!name[0])
            h.instance = -1; // (kept: a hardpoint's place in the list is its number)
        h.name = name;
        out.push_back(std::move(h));
    }
    return true;
}
bool Write(const Now& n, const Pose& eye, bool during, float nearZ)
{
    Now now;
    if (!Turns(eye.r) || !Stands(eye.p) || !ReadRaw(now) || now.room != n.room || now.camera != n.camera || now.ship != n.ship || (now.moving && !during))
        return false;
    return WriteRaw(n.camera, eye, nearZ);
}
// ---- the game's move (room +0x1338 .. +0x13A0, read from RoomControlTrackCamera 0x44BA60 and its step 0x449990, 18 Dec 2026)
namespace
{
constexpr u32 kMoveLength = room::kMoveLength, kMoveElapsed = room::kMoveElapsed, kMoveTo = 0x1348, kMoveFrom = 0x1370; // each: quaternion (w x y z), place,
constexpr u32 kQuat = 0, kPlace = 0x10, kFov = 0x1C, kNear = 0x20, kFar = 0x24;                    // the view's angle, near, far
bool ReadMoveRaw(u32 room, float (&f)[22], u8& on)
{
    __try
    {
        on = Mem<u8>(room + kRoomMoving);
        f[0] = Mem<float>(room + kMoveLength), f[1] = Mem<float>(room + kMoveElapsed);
        memcpy(f + 2, reinterpret_cast<const void*>(room + kMoveTo), 40), memcpy(f + 12, reinterpret_cast<const void*>(room + kMoveFrom), 40);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool WriteMoveRaw(u32 room, const float (&from)[10], bool end, float nearZ = 0, const float* place = nullptr)
{
    __try
    {
        if (end && nearZ > 0 && nearZ < Mem<float>(room + kMoveTo + kFar))
            *reinterpret_cast<float*>(room + kMoveTo + kNear) = nearZ;
        if (end && place)
            memcpy(reinterpret_cast<void*>(room + kMoveTo + kPlace), place, 12);
        if (end)
            *reinterpret_cast<float*>(room + kMoveElapsed) = Mem<float>(room + kMoveLength);
        else
            memcpy(reinterpret_cast<void*>(room + kMoveFrom), from, 40), *reinterpret_cast<float*>(room + kMoveElapsed) = 0;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
void PoseOf(const float* q, Pose& p) // (w x y z) and a place
{
    dockcam::RowsOf({q[0], q[1], q[2], q[3]}, p.r), memcpy(p.p, q + 4, 12);
}
} // namespace

bool ReadMove(const Now& n, Move& out, bool* running)
{
    out = Move();
    float f[22];
    u8 on = 0;
    if (!n.room || !ReadMoveRaw(n.room, f, on) || (!on && !running))
        return false;
    if (running)
        *running = on != 0;
    out.length = f[0], out.elapsed = f[1];
    PoseOf(f + 2, out.to), out.toFov = f[9], out.toNear = f[10], out.toFar = f[11];
    PoseOf(f + 12, out.from), out.fromFov = f[19], out.fromNear = f[20], out.fromFar = f[21];
    for (const float v : f)
        if (!(std::fabs(v) < 1e6f))
            return false;
    return out.length > 0 && Turns(out.to.r) && Turns(out.from.r) && out.toNear > 0 && out.fromNear > 0;
}
bool SteerMove(const Now& n, const Pose& eye, float fov, float nearZ, float farZ, float dt)
{
    Move m;
    Now now;
    if (!Turns(eye.r) || !Stands(eye.p) || !ReadRaw(now) || now.room != n.room || now.camera != n.camera || !ReadMove(now, m) || !(nearZ > 0) || !(farZ > nearZ))
        return false;
    // the step's share of the way from the start to the goal: (1 - cos(pi t / length)) / 2 at t = dt (its clock set to 0 here)
    const float s = std::min(0.5f, (1 - std::cos(std::max(dt, 0.0f) / m.length * 3.14159265f)) / 2), k = 1 / (1 - s);
    const dockcam::Quat q = dockcam::QuatOf(eye.r);
    float from[10] = {q.w, q.x, q.y, q.z};
    for (int i = 0; i < 3; ++i)
        from[4 + i] = (eye.p[i] - m.to.p[i] * s) * k;
    from[7] = (fov - m.toFov * s) * k, from[8] = (nearZ - m.toNear * s) * k, from[9] = (farZ - m.toFar * s) * k;
    if (!(from[8] > 0) || !(from[9] > from[8]))
        from[8] = nearZ, from[9] = farZ;
    return WriteMoveRaw(n.room, from, false);
}
bool EndMove(const Now& n, float nearZ, const float* place)
{
    Now now;
    const float none[10] = {};
    return ReadRaw(now) && now.room == n.room && now.moving && WriteMoveRaw(n.room, none, true, nearZ, place);
}

bool WriteNear(const Now& n, float nearZ)
{
    Now now;
    if (!(nearZ > 0) || !ReadRaw(now) || now.room != n.room || now.camera != n.camera || !(nearZ < now.farZ))
        return false;
    __try
    {
        *reinterpret_cast<float*>(n.camera + kCamNear) = nearZ;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
} // namespace roomship
