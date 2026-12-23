// The game's world objects (Common.dll: ships, solars, missiles, rocks and their mounted equipment) for the readers of core\game that go to an
// object itself: the loader of Common.dll's and Server.dll's calls, the class ids and field offsets, the object walk and the equipment walk. Every
// call through a pointer from here stands in the caller's own guarded read. What a module needs of the objects around the player is space.h; this
// header stays inside core\game. Defined in space.cpp.
#pragma once
#include "common.h"

#include <vector>

namespace space
{
inline int AccessViolation(unsigned long code) // (a guarded read's filter: only a state the call cannot read is caught, as pause_screen.cpp)
{
    return code == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

// CObject::Class values (FLSDK): the registry is searched per class.
constexpr u32 kClassSolar = 0x303;
constexpr u32 kClassShip = 0x503;
constexpr u32 kClassLoot = 0x803; // CLoot: a CSimple, not a CEqObj (no dock / targetable / CEqObj name)
constexpr u32 kClassAsteroid = 0x1003; // CAsteroid (FLSDK CObject::Class)
constexpr u32 kClassDynamicAsteroid = 0x4001; // debris: no id, no type bits
constexpr u32 kClassMine = 0x0F;
constexpr u32 kClassGuided = 0xA7; // CGuided (get_target exported by Common.dll)
constexpr u32 kClassBeam = 0x67;   // CBeam (gun rounds: space_rounds.cpp)
constexpr u32 kObjSystem = 0x50;  // CObject +0x50: the system id the object is in

struct Api
{
    void*(__cdecl* findFirst)(u32 cls) = nullptr;
    void*(__cdecl* findNext)() = nullptr;
    const u32*(__fastcall* getId)(void* self, void* edx) = nullptr;
    u32(__fastcall* getType)(void* self, void* edx) = nullptr;
    u32(__fastcall* getName)(void* self, void* edx) = nullptr;
    bool(__fastcall* isDock)(void* self, void* edx) = nullptr;
    bool(__fastcall* isTargetable)(void* self, void* edx) = nullptr;
    const u32*(__fastcall* dockTarget)(void* self, void* edx) = nullptr;
    int(__cdecl* getLocation)(u32 id, float* pos, float* rot) = nullptr; // pub::SpaceObj::GetLocation (server.dll)
    const u16* subobjNone = nullptr;
    bool ok = false;
    // CShip / CEqObj state for the autopilot readout (optional: missing ones read as 0)
    bool(__fastcall* usingLane)(void* self, void* edx) = nullptr;
    u32(__fastcall* laneEntry)(void* self, void* edx) = nullptr;
    u32(__fastcall* laneExit)(void* self, void* edx) = nullptr;
    bool(__fastcall* jumping)(void* self, void* edx) = nullptr;
    bool(__fastcall* cruise)(void* self, void* edx) = nullptr;
    void*(__fastcall* target)(void* self, void* edx) = nullptr;
    void*(__fastcall* behavior)(void* self, void* edx) = nullptr;
    // IBehaviorManager::get_docking_port(const IObjRW*& port, int& index): the dock port the ship's behaviour holds
    bool(__thiscall* dockingPort)(void* manager, const void** port, int* index) = nullptr;
    float(__fastcall* relHealth)(void* self, void* edx) = nullptr; // CSimple::get_relative_health (hull 0..1)
    // server.dll pub::SpaceObj::GetRep / pub::Reputation::GetAttitude (optional: attitude unknown without them)
    int(__cdecl* getRep)(u32 id, int& rep) = nullptr;
    int(__cdecl* getAttitude)(const int& from, const int& to, float& att) = nullptr;
    u32(__fastcall* lootName)(void* self, void* edx) = nullptr;                    // CLoot::get_name
    const void*(__fastcall* lootContents)(void* self, void* edx) = nullptr;        // CLoot::contents_arch
    u32(__fastcall* lootUnits)(void* self, void* edx) = nullptr;                   // CLoot::get_units
    u32(__fastcall* archId)(const void* arch, void* edx) = nullptr;                // Archetype::Root::get_id
    int(__fastcall* cargoFits)(void* ship, void* edx, const void* arch) = nullptr; // CShip::get_space_for_cargo_type
    float(__fastcall* maxHit)(void* self, void* edx) = nullptr;                    // CSimple::get_max_hit_pts
    u32(__fastcall* ownerPlayer)(void* self, void* edx) = nullptr; // CSimple::GetOwnerPlayer (+0xB4: client id, 0 NPC)
    u32(__cdecl* createId)(const char* nickname) = nullptr;                        // CreateID
    const void*(__cdecl* goodByArch)(u32 archetype) = nullptr; // GoodList::find_by_archetype (the loaded goods)
    // A ship's motion and agility (ShipMotionOf): PhySys::GetVelocity (Vector by value: hidden pointer first) and the
    // ship's archetype (CShip::shiparch)
    float*(__cdecl* velocity)(float* out, const void* cobject) = nullptr;
    const u8*(__fastcall* shipArch)(const void* ship, void* edx) = nullptr;
    // The client's own objects (multiplayer): server.dll's pub:: API answers only for the in-process
    // single-player server - in multiplayer its world is empty (GetLocation returned code != 0 with zeros: every
    // contact read 0 m). Common.dll's CObject registry is the client's world in both modes: CObject::Find (adds a
    // reference: Release after), EngineObject::get_position / get_orientation, CEqObj::attitude_towards (the
    // attitude the client was told), SinglePlayer().
    void*(__cdecl* find)(const u32& id, u32 cls) = nullptr;
    u32(__fastcall* release)(void* self, void* edx) = nullptr;
    const float*(__fastcall* enginePos)(const void* self, void* edx) = nullptr;
    const float*(__fastcall* engineRot)(const void* self, void* edx) = nullptr;
    float(__fastcall* attitudeTowards)(const void* self, void* edx, const void* other) = nullptr;
    bool(__cdecl* singlePlayer)() = nullptr;
    int(__fastcall* getVibe)(const void* self, void* edx) = nullptr; // CEqObj::get_vibe: the object's reputation id
};

// Objects, equipment and archetypes of Common.dll: fields through its exported accessors where it has them
// (CObject::get_archetype, CProjectile::get_owner, CEquip::GetID / EquipArch, CELauncher::ProjectileArch - each the
// one-instruction read of the field), else by offset only after a class check against the class's exported vtable
// (hk::IsExportedClass): another build or a mod's class fails closed. 18 Oct 2026 (was: offsets only).
struct Accessors
{
    void*(__thiscall* getArchetype)(const void* obj) = nullptr;      // ?get_archetype@CObject@@QBEPAURoot@Archetype@@XZ
    const u32*(__thiscall* projOwner)(const void* proj) = nullptr;   // ?get_owner@CProjectile@@QBEABIXZ
    u16(__thiscall* equipId)(const void* equip) = nullptr;           // ?GetID@CEquip@@QBEGXZ (sub-object id)
    const void*(__thiscall* equipArch)(const void* equip) = nullptr; // ?EquipArch@CEquip@@QBEPBUEquipment@Archetype@@XZ
    u32(__thiscall* equipType)(const void* equip) = nullptr;           // ?GetType@CEquip@@QBEIXZ (its EquipmentClass bit)
    float(__thiscall* equipHealth)(const void* equip) = nullptr;       // ?GetRelativeHealth@CEquip@@UBEMXZ (hit points over max, 0 destroyed)
    const void*(__thiscall* projArch)(const void* launcher) = nullptr; // ?ProjectileArch@CELauncher@@...
    u32(__thiscall* rootId)(const void* arch) = nullptr;               // ?get_id@Root@Archetype@@QBEIXZ
    float(__thiscall* gunRange)(const void* gun) = nullptr;            // ?GetMunitionRange@CEGun@@QBEMXZ (the loaded munition's reach, m)
    // ?CanPointAt@CEGun@@QBE_NABVVector@@M@Z: the point's direction from the turret origin against the gun's joint limits widened by the
    // tolerance (rad; a gun without joints: its axis +- it), 0x6298860
    bool(__thiscall* gunPoints)(const void* gun, const float* at, float tolerance) = nullptr;
    float*(__thiscall* gunOrigin)(const void* gun, float* out) = nullptr; // ?GetTurretOrigin@CEGun@@QBE?AVVector@@XZ (by hidden pointer)
    int(__thiscall* gunCanFire)(const void* gun, const float* at) = nullptr; // ?CanFire@CEGun@@MBE?AW4FireResult@@ABVVector@@@Z (kGunFires)
    const float* muzzleCone = nullptr; // ?MUZZLE_CONE_ANGLE@@3MA (constants.ini; degrees, HDE 40): CanFire takes a point this far off the barrel
    void*(__thiscall* walkBegin)(void* walk, int classes) = nullptr;   // ??0CEquipTraverser@@QAE@H@Z
    void*(__thiscall* walkNext)(void* manager, void* walk) = nullptr;  // ?Traverse@CEquipManager@@...
    bool CanWalk() const { return walkBegin && walkNext; }             // (EquipWalk)
};

// Archetype::Munition hull_damage +0x80, energy_damage +0x84, seeker +0x90, hp_type +0xA8 (the HpType number), cruise_disruptor
// +0xAC; Archetype::Mine seek_dist +0x88; CProjectile its seconds of life left +0xE8 (CProjectile::is_alive compares it with 0).
// FLSDK; behind the class checks (space_munitions.cpp; `munitions` checks them all). kHpTorpedo: what every loaded munition whose
// file says hp_type = hp_torpedo holds, and no other (`munitions`, 10 Dec 2026); the game's torpedo key takes the same hp_type 10
// (0x4DD4E0: docs\game\combat.md "The three launch commands")
constexpr u32 kMunitionHullDamage = 0x80, kMunitionEnergyDamage = 0x84, kMunitionSeeker = 0x90, kMunitionHpType = 0xA8,
              kMunitionCruiseDisruptor = 0xAC, kMineSeekDist = 0x88, kProjectileLeft = 0xE8;
constexpr u32 kHpTorpedo = 0xA;

// Equipment (FLSDK CEquip / CELauncher / Archetype::Launcher): CEqObj equipManager +0xE4 (the ship is checked to be a
// CShip); CEquip isActive +0x10, CELauncher refireDelayElapsed +0x50 (no accessor: behind the launcher class check);
// Launcher power_usage +0x8C, refire_delay +0x90, muzzle_velocity +0x94 (behind the launcher archetype check).
// Sub-object id, archetype and projectile archetype through the exported accessors; an archetype's id only through
// Archetype::Root::get_id (Api::archId: it reads +8, and Root +4 is another field).
constexpr u32 kEqObjEquipManager = 0xE4, kEquipActive = 0x10, kLauncherElapsed = 0x50, kArchPower = 0x8C,
              kArchRefire = 0x90, kArchMuzzle = 0x94, kExternalHardpoint = 0x20;
// Archetype::Gun's byte +0xBA, 1 for a gun its ship's own turret logic fires (docs\game\combat.md "Gun reach"); the caller has checked it is a gun
constexpr u32 kGunAutoTurret = 0xBA;
constexpr u32 kGunTargetPoint = 0x25C; // CEGun's own aim point from its turret origin, as SetTargetPoint stores it (0x6298470)
constexpr int kGunFires = 9; // CEGun::CanFire's yes (FLHookSDK FireResult)
// CEqObj's collision groups - a ship's wing, a station's arm, each with hit points of its own -: Common.dll CArchGroupManager at
// +0x144, where the game's own target view walks them (Freelancer.exe 0x4E6CFF)
constexpr u32 kEqObjGroups = 0x144;
constexpr int kEquipClassGun = 1 << 7;
// the EquipmentClass bits 5..12, mine dropper to the last with a mount (CExternalEquip and its kExternalHardpoint, FLSDK)
constexpr u32 kExternalClasses = 0x1FE0;

const Api& GetApi();
const Accessors& Acc();
void* PlayerIObj();
bool InSpace();
void* PlayerCShip();
void Collect(const Api& a, u32 cls, u32 system, std::vector<void*>& out); // the system's objects of one class
int CountClass(const Api& a, u32 cls);
bool IsClass(const void* o, const char* vt); // (by the class's exported vtable)
bool IsMunitionArch(const void* o);
bool IsRoundArch(const void* o); // what a launcher or a dropper throws: a munition, a mine, a countermeasure
bool IsLauncherArch(const void* o);
bool IsLauncherEquip(const void* o);
u32 ObjectId(const Api& a, void* o);

// The game's walks keep their place in a block of the caller's stack: CEquipTraverser 16 bytes (Common.dll 0x629B970 writes +0, +4, +8,
// Traverse 0x629B440 +0xC), CArchGrpTraverser 8 (0x6280EC0 writes the byte +0, Traverse 0x62A15A0 +4); the game's own callers
// hold no more of it (Freelancer.exe 0x4E6EC0, 0x4E6CB0: what is left of their frames past it). Ours have room for four times the larger
constexpr int kWalkRoom = 64;
// How many of either are walked: a list that never ends is another build's. The most on one object of the four installs: 22
// groups (freeport7), 62 things mounted (a base of Frontierspace); flshipshapes counts them
constexpr int kMostWalked = 1024;

// The equipment mounted on a ship or a solar (its class checked by the caller), of the classes in `classes` (EquipmentClass bits, -1 every one), one
// by one: the game's own walk. Inside a guarded read (no destructor, so it may stand in one); Acc().CanWalk() asked before.
struct EquipWalk
{
    alignas(8) unsigned char state[kWalkRoom] = {}; // CEquipTraverser
    void* manager;
    EquipWalk(void* obj, int classes) : manager(static_cast<unsigned char*>(obj) + kEqObjEquipManager) { Acc().walkBegin(state, classes); }
    void* Next() { return Acc().walkNext(manager, state); }
};
} // namespace space
