// What the space_*.cpp files share (split from space.cpp on 24 Oct 2026): the struct offsets only they read, the guarded object reads, the
// per-frame memo, and the helpers one of the files defines for another. Private to core\game\space*.cpp: no other file includes it. What a reader
// of an object itself needs (the Common.dll loader, the classes, the object and equipment walks) is world_objects.h, what a module needs space.h.
#pragma once
#include "fldll.h"
#include "game/space.h"
#include "game/waypoint_entry.h"
#include "game/world_objects.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace space
{
// An object's reputation id: server.dll pub::SpaceObj::GetRep where the server holds the world, else the client's
// CEqObj::get_vibe (multiplayer: the pilot's name record the server sent - the HUD's names come from it). `obj` = the
// client object when the caller has it (else found by id). 0 unknown.
int RepOf(const Api& a, u32 id, const void* obj = nullptr);

// The client object with this id (ship, solar, loot, asteroid ... whichever class has it) with a reference held:
// ClientRelease after use. Null when none.
void* ClientFind(const Api& a, u32 id, bool eqObj = false); // eqObj: ships and solars only (CEqObj methods)
void ClientRelease(const Api& a, void* obj);
u32 ObjectArch(const void* obj); // a found ship's or solar's archetype id, 0 unread
std::string GroupsText(u32 id);  // (debug `partshot`) its collision groups: sub-object id, part, health

// FLSDK Archetype::Projectile lifeTime +0x70; Munition motorId +0x8C, seekerRange +0x98, seekerFovDeg +0x9C,
// maxAngularVelocity +0xA0; MotorData (Common.dll ?GetMotor@Archetype@@YAPBUMotorData@1@I@Z) delay +8, accel +0xC,
// lifetime +0x10.
constexpr u32 kProjLifetime = 0x70, kMunitionMotor = 0x8C, kMunitionSeekerRange = 0x98, kMunitionSeekerFov = 0x9C,
              kMunitionMaxTurn = 0xA0, kMotorDelay = 0x8, kMotorAccel = 0xC, kMotorLifetime = 0x10;
// Munition detonationDist +0xA4 (FLHookSDK Munition.hpp field 41), stored SQUARED by Archetype::Munition::read (Common.dll
// 0x062f7090, decompiled 30 Oct 2026; docs\game\combat.md "Proximity fuse"; not verified in game: the launch-site log prints it)
constexpr u32 kMunitionDetonationSq = 0xA4;

// The zones of the player's system along a straight segment, from the game's own zone geometry
// (server.dll pub::System::InZones at points every `step` metres). Each entry: zone id (CreateID of the zone's
// nickname) and the sample index ranges it covers.
struct ZoneSpan
{
    u32 zone = 0;
    std::vector<std::pair<int, int>> ranges;
};

struct LootProps
{
    float chance = 0; // fraction
    int minWorth = 0, worthMult = 0, min = 0, max1 = 0, max2 = 0;
};

// ---- the per-frame memo (space.h BeginFrame): a memo's stamp is valid while it equals FrameStamp(); 0 = the memo is
// off (no frame begun, or after EndFrame) - never valid. InvalidateFrame() moves the stamp on.
u32 FrameStamp();
template <class T> struct FrameMemo
{
    u32 stamp = 0;
    T value{};
    bool Valid() const { return stamp != 0 && stamp == FrameStamp(); }
    // Keeps a fresh scan (stamped with this frame; with the memo off the stamp is 0: held, never reused).
    const T& Fill(T&& v)
    {
        value = std::move(v);
        stamp = FrameStamp();
        return value;
    }
    void Drop() { stamp = 0; }
};

// ---- defined in space.cpp
extern int g_lastLocation; // pub::SpaceObj::GetLocation's last result code (diagnostics)
bool Location(const Api& a, u32 id, float pos[3]);
// The two ways of space.h ObjectPose: the server's answer, the client's own object (`rot` null: the position alone)
bool ServerPose(const Api& a, u32 id, float pos[3], float rot[9]);
bool ClientPose(const Api& a, u32 id, float pos[3], float* rot);
u32 ObjId(void* iobj);
std::string DataPath(const char* rel);

// ---- space_ship.cpp
float GamePrice(const Api& a, u32 archetype);
const std::unordered_map<u32, LootProps>& LootTable();
u32 PlayerShipArch();

// ---- space_munitions.cpp
float LifeLeft(const void* projectile); // -1 unread. The caller has checked its class: a CBeam, a CGuided or a CMine
// The munitions MunitionOf could not read since launch: no archetype or one of another class, and faults (`shots`, `munitions` say it)
struct MunitionFailures
{
    unsigned unknown = 0, faults = 0;
};
MunitionFailures MunitionsUnread();

// ---- space_rounds.cpp
bool ShipExtents(void* ship, float mn[3], float mx[3]);
// TEST ONLY debug `rounds hits on|off|dump`: hits per shooter with their munition's damage, beside the measured loss (space_rounds.cpp)
std::string RoundHits(const std::string& what);

// ---- space_weapons.cpp
int ReadWeapons(void* ship, Weapon* out, int max, int equipClass = kEquipClassGun);
extern bool g_fireSlotsHud; // the last numbering came from the HUD list (debug `weapons`)

// ---- space_nav.cpp
WaypointEntry* WaypointAt(int i);

// ---- space_universe.cpp
std::string SystemFile(u32 system);
// (Obstacles() passes the default rules)
void AppendLethalZones(u32 system, const float center[3], float range, std::vector<Obstacle>& out,
                       const ZoneRules& rules = {});
bool ZonesAlong(const float a[3], const float b[3], float step, int& samples, std::vector<ZoneSpan>& out);

// ---- space_dock.cpp
void* TargetIObj();
int CallDockPoints(dll::ObjDockPointsFn dock, void* target, int index, int* type, float (*t)[32], float* radius);
int CallHardpoint(dll::ObjHardpointFn fn, void* obj, const char* name, float* pos, float* rot);
int CallLaneStart(dll::ObjLaneStartFn fn, void* self, void* other, const void** next, float* start, float* dir);
} // namespace space
