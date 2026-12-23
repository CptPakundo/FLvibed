// FLvibed - HUD 2's readers (hudinfo.h), each from the game's own state: Freelancer.exe's weapon-group manager (signed in
// core\flexe.h "HUD 2 readers"), Common.dll's exported accessors (CShip, CEEngine, CETractor, CEGun, Universe,
// Archetype, Reputation::Vibe), server.dll's pub:: functions, the system files for the zone and lane names. Cheap: names
// cached by id, lists refreshed at most 10 Hz, every object read guarded (__try, in small POD-only helpers) and
// class-checked against Common.dll's exported vtables; anything unknown reads as unknown. Facts: docs\game\README.md
// "HUD 2 readers".
#include "hudinfo.h"

#include "fldll.h"
#include "clock.h"
#include "flexe.h"
#include "game/ai.h"
#include "game/arrival.h"
#include "game/dockqueue.h"
#include "game/fl.h"
#include "game/flhash.h"
#include "game/geom.h"
#include "game/hostcalls.h"
#include "game/ini.h"
#include "game/navview_rules.h"
#include "game/flight.h"
#include "game/gameclock.h"
#include "game/route.h"
#include "game/space.h"
#include "game/surfacerange.h"
#include "log.h"
#include "safemem.h"
#include "str.h"
#include "text.h"
#include "ui/winplates.h"

#include <cmath>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace hudinfo
{
namespace
{
// ---- the game's functions, resolved once per process (null = that reader fails closed)
struct Fns
{
    bool tried = false;
    // Common.dll
    void*(__cdecl* getEquipment)(u32) = nullptr;               // Archetype::GetEquipment
    const u8*(__cdecl* getSystem)(u32) = nullptr;              // Universe::get_system
    void*(__cdecl* findObj)(const u32&, u32) = nullptr;        // CObject::Find (adds a reference)
    u32(__thiscall* releaseObj)(void*) = nullptr;              // CObject::Release
    u32(__thiscall* getType)(const void*) = nullptr;           // CSimple::get_type
    float(__thiscall* physRadius)(const void*, float*) = nullptr; // CSimple::get_physical_radius_r
    u32(__thiscall* rootId)(const void*) = nullptr;            // Archetype::Root::get_id
    bool(__thiscall* anyThrusters)(const void*) = nullptr;     // CShip::any_thrusters_on
    float(__thiscall* thrustRatio)(const void*) = nullptr;     // CShip::get_thrust_power_ratio
    bool(__thiscall* usingLane)(const void*) = nullptr;        // CShip::is_using_tradelane
    float(__thiscall* laneSpeed)(void*) = nullptr;             // CShip::get_tradelane_speed (a lane ride's speed)
    void*(__thiscall* equipFirst)(void*, u32) = nullptr;       // CEquipManager::FindFirst(EquipmentClass)
    void*(__thiscall* equipById)(void*, u16) = nullptr;        // CEquipManager::FindByID(sub-object id)
    bool(__thiscall* equipActive)(const void*) = nullptr;      // CEquip::IsActive
    bool(__thiscall* engineEnabled)(const void*) = nullptr;    // CEEngine::IsControllerEnabled
    bool(__thiscall* cruiseEngaged)(const void*) = nullptr;    // CEEngine::IsCruiseEngaged
    float(__thiscall* cruiseElapsed)(const void*) = nullptr;   // CEEngine::GetCruiseChargeTimeElapsed
    int(__thiscall* tractorArms)(const void*) = nullptr;       // CETractor::CountActiveArms
    float(__thiscall* secondsTillLock)(const void*) = nullptr; // CEGun::GetSecondsTillLock
    bool(__thiscall* gunGuided)(const void*) = nullptr;        // CEGun::is_guided
    int(__thiscall* followerCount)(void*) = nullptr;           // CShip::get_formation_follower_count
    int(__thiscall* followers)(void*, void**, u32) = nullptr;  // CShip::get_formation_followers
    int(__cdecl* vibeRank)(const int&, u32&) = nullptr;        // Reputation::Vibe::GetRank
    u32(__cdecl* createId)(const char*) = nullptr;             // CreateID
    const float* disruptTime = nullptr;                        // EngineEquipConsts::CRUISE_DISRUPT_TIME
    u32 lockTimeField = 0, lockClockField = 0;                 // GetSecondsTillLock's Munition / CEGun fields
    // server.dll
    int(__cdecl* getRep)(u32, int&) = nullptr;                                  // pub::SpaceObj::GetRep
    int(__cdecl* getAffiliation)(const int&, u32&) = nullptr;                   // pub::Reputation::GetAffiliation
    int(__cdecl* getShortName)(const u32&, u32&) = nullptr;                     // pub::Reputation::GetShortGroupName
    int(__cdecl* inspectCash)(const u32&, int&) = nullptr;                      // pub::Player::InspectCash
    int(__cdecl* inZones)(u32, const float*, float, u32*, u32, u32&) = nullptr; // pub::System::InZones
    int(__cdecl* jumpTarget)(const u32&, u32&, u32&) = nullptr;                 // pub::SpaceObj::GetJumpTarget
    int(__cdecl* repRank)(const int&, float&) = nullptr;                        // pub::Reputation::GetRank
    // the client's own answers (multiplayer: server.dll is loaded by RemoteClient.dll but holds no world - its pub::
    // calls return codes != 0): Common.dll
    int(__thiscall* getVibe)(const void*) = nullptr;                     // CEqObj::get_vibe (the object's rep id)
    int(__cdecl* vibeAffiliation)(const int&, u32&, bool) = nullptr;     // Reputation::Vibe::GetAffiliation
    u32(__cdecl* groupShortName)(u32) = nullptr;                         // Reputation::get_short_name (ids)
    u32(__cdecl* groupName)(u32) = nullptr;                              // Reputation::get_name (ids)
    u32(__thiscall* destSystem)(const void*) = nullptr;                  // CSolar::get_dest_system (a gate's / hole's)
};

template <class T> void Get(T& p, HMODULE m, const char* name) { p = reinterpret_cast<T>(GetProcAddress(m, name)); }

const Fns& F()
{
    static Fns f;
    if (f.tried)
        return f;
    HMODULE c = GetModuleHandleA("common.dll"), s = GetModuleHandleA("server.dll");
    if (!c || !s)
        return f; // not loaded yet: try again later (server.dll: single player, and RemoteClient's import in multiplayer)
    f.tried = true;
    Get(f.getVibe, c, "?get_vibe@CEqObj@@QBEHXZ");
    Get(f.vibeAffiliation, c, "?GetAffiliation@Vibe@Reputation@@YAHABHAAI_N@Z");
    Get(f.groupShortName, c, "?get_short_name@Reputation@@YAII@Z");
    Get(f.groupName, c, "?get_name@Reputation@@YAII@Z");
    Get(f.destSystem, c, "?get_dest_system@CSolar@@QBEIXZ");
    Get(f.getEquipment, c, "?GetEquipment@Archetype@@YAPAUEquipment@1@I@Z");
    Get(f.getSystem, c, "?get_system@Universe@@YAPBUISystem@1@I@Z");
    Get(f.findObj, c, "?Find@CObject@@SAPAU1@ABIW4Class@1@@Z");
    Get(f.releaseObj, c, "?Release@CObject@@QAEIXZ");
    Get(f.getType, c, "?get_type@CSimple@@QBEIXZ");
    Get(f.physRadius, c, "?get_physical_radius_r@CSimple@@UBEMAAVVector@@@Z");
    Get(f.rootId, c, "?get_id@Root@Archetype@@QBEIXZ");
    Get(f.anyThrusters, c, "?any_thrusters_on@CShip@@QBE_NXZ");
    Get(f.thrustRatio, c, "?get_thrust_power_ratio@CShip@@QBEMXZ");
    Get(f.usingLane, c, "?is_using_tradelane@CShip@@QBE_NXZ");
    Get(f.laneSpeed, c, "?get_tradelane_speed@CShip@@QAEMXZ");
    Get(f.equipFirst, c, "?FindFirst@CEquipManager@@QAEPAVCEquip@@I@Z");
    Get(f.equipById, c, "?FindByID@CEquipManager@@QAEPAVCEquip@@G@Z");
    Get(f.equipActive, c, "?IsActive@CEquip@@UBE_NXZ");
    Get(f.engineEnabled, c, "?IsControllerEnabled@CEEngine@@UBE_NXZ");
    Get(f.cruiseEngaged, c, "?IsCruiseEngaged@CEEngine@@QBE_NXZ");
    Get(f.cruiseElapsed, c, "?GetCruiseChargeTimeElapsed@CEEngine@@QBEMXZ");
    Get(f.tractorArms, c, "?CountActiveArms@CETractor@@QBEHXZ");
    Get(f.secondsTillLock, c, "?GetSecondsTillLock@CEGun@@QBEMXZ");
    Get(f.gunGuided, c, "?is_guided@CEGun@@QBE_NXZ");
    Get(f.followerCount, c, "?get_formation_follower_count@CShip@@QAEHXZ");
    Get(f.followers, c, "?get_formation_followers@CShip@@QAEHQAPAUIObjRW@@I@Z");
    Get(f.vibeRank, c, "?GetRank@Vibe@Reputation@@YAHABHAAI@Z");
    Get(f.createId, c, "?CreateID@@YAIPBD@Z");
    Get(f.disruptTime, c, "?CRUISE_DISRUPT_TIME@EngineEquipConsts@@3MA");
    // CEGun::GetSecondsTillLock = max(0, the munition's time_to_lock - the gun's lock clock), both offsets from its own
    // code: mov eax,[ecx+4Ch]; fld [0.0]; cmp dword [eax+90h],2; jne; fstp st0; fld [eax+TTL]; fsub [ecx+CLOCK]
    const char* lockSig = "8B 41 4C D9 05 ?? ?? ?? ?? 83 B8 90 00 00 00 02 75 ?? DD D8 D9 80 ?? ?? ?? ?? D8 A1 ?? ?? ?? ??";
    f.lockTimeField = hk::ExportOperand("common.dll", "?GetSecondsTillLock@CEGun@@QBEMXZ", lockSig, 22);
    f.lockClockField = hk::ExportOperand("common.dll", "?GetSecondsTillLock@CEGun@@QBEMXZ", lockSig, 28);
    Get(f.getRep, s, "?GetRep@SpaceObj@pub@@YAHIAAH@Z");
    Get(f.getAffiliation, s, "?GetAffiliation@Reputation@pub@@YAHABHAAI@Z");
    Get(f.getShortName, s, "?GetShortGroupName@Reputation@pub@@YAHABIAAI@Z");
    Get(f.inspectCash, s, "?InspectCash@Player@pub@@YAHABIAAH@Z");
    Get(f.inZones, s, "?InZones@System@pub@@YAHIABVVector@@MQAIIAAI@Z");
    Get(f.jumpTarget, s, "?GetJumpTarget@SpaceObj@pub@@YAHABIAAI1@Z");
    Get(f.repRank, s, "?GetRank@Reputation@pub@@YAHABHAAM@Z");
    Log("hudinfo: equip=%p system=%p find=%p thrusters=%p engine=%p tractor=%p lock=%p (+0x%X / +0x%X) rank=%p cash=%p "
        "zones=%p jump=%p weapon groups=%s",
        f.getEquipment, f.getSystem, f.findObj, f.anyThrusters, f.engineEnabled, f.tractorArms, f.secondsTillLock,
        f.lockTimeField, f.lockClockField, f.vibeRank, f.inspectCash, f.inZones, f.jumpTarget,
        exe::WeaponGroups.ok() && exe::WeaponGroupCurrent.ok() ? "ok" : "UNRESOLVED");
    return f;
}

double Now() { return perf::Now(); }

// Class checks before any field is read or a class's own accessor is called on an object
bool IsShip(const void* o) { return hk::IsExportedClass(o, "common.dll", "??_7CShip@@6BCEqObj@@@"); }
bool IsEngine(const void* o)
{
    return hk::IsExportedClass(o, "common.dll", "??_7CEEngine@@6BCInternalEquip@@@") ||
           hk::IsExportedClass(o, "common.dll", "??_7CEEngine@@6BCPhysControllerEquip@@@");
}
bool IsTractor(const void* o) { return hk::IsExportedClass(o, "common.dll", "??_7CETractor@@6B@"); }
bool IsGun(const void* o) { return hk::IsExportedClass(o, "common.dll", "??_7CEGun@@6B@"); }

constexpr u32 kClassSolar = 0x303, kClassShip = 0x503, kClassLoot = 0x803;
constexpr u32 kEquipManager = 0xE4; // CEqObj +0xE4 (FLHookSDK CEqObj; core\game\world_objects.h, ai.cpp)
constexpr u32 kEquipEngine = 1u << 17, kEquipTractor = 1u << 20;

// ---- guarded reads (POD only: __try cannot sit in a function that unwinds objects)
void* CobjectOf(void* iobj)
{
    __try
    {
        const auto cobject = dll::ObjCobject.get<dll::ObjCobjectFn>(iobj);
        return cobject ? cobject(iobj) : nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}

// The player's CShip (GetPlayerIObj -> IObjInspect::cobject), null when not flying or not a CShip
void* PlayerShip()
{
    void* iobj = hk::Call<void*(__cdecl*)()>(exe::GetPlayerIObj);
    void* ship = iobj ? CobjectOf(iobj) : nullptr;
    return IsShip(ship) ? ship : nullptr;
}

void* FirstEquip(void* ship, u32 cls)
{
    const Fns& f = F();
    if (!ship || !f.equipFirst)
        return nullptr;
    __try
    {
        return f.equipFirst(static_cast<u8*>(ship) + kEquipManager, cls);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}

void* EquipById(void* ship, u16 sub)
{
    const Fns& f = F();
    if (!ship || !f.equipById)
        return nullptr;
    __try
    {
        return f.equipById(static_cast<u8*>(ship) + kEquipManager, sub);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}

// A mounted equipment's archetype id (CEquip::EquipArch, Archetype::Root::get_id), 0 unknown
u32 EquipArchId(void* eq)
{
    static const auto equipArch = reinterpret_cast<const void*(__thiscall*)(const void*)>(GetProcAddress(
        GetModuleHandleA("common.dll"), "?EquipArch@CEquip@@QBEPBUEquipment@Archetype@@XZ"));
    const Fns& f = F();
    if (!eq || !equipArch || !f.rootId)
        return 0;
    __try
    {
        const void* arch = equipArch(eq);
        return arch ? f.rootId(arch) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

void* PlayerEngine()
{
    void* e = FirstEquip(PlayerShip(), kEquipEngine);
    return IsEngine(e) ? e : nullptr;
}

// Calls a bool / int / float accessor on a checked object, `fail` on a fault
template <class R> R Guard(R(__thiscall* fn)(const void*), const void* obj, R fail)
{
    if (!fn || !obj)
        return fail;
    __try
    {
        return fn(obj);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return fail;
    }
}

u32 ReadU32(uintptr_t a, u32 fail = 0)
{
    __try
    {
        return *reinterpret_cast<const u32*>(a);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return fail;
    }
}

float ReadF32(uintptr_t a, float fail)
{
    __try
    {
        return *reinterpret_cast<const float*>(a);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return fail;
    }
}

// Archetype::Root: id +8 (its get_id), ids_name +0x14 (FLHookSDK Root; verified in game) - 0 unknown
u32 EquipIds(u32 arch)
{
    const Fns& f = F();
    if (!arch || !f.getEquipment || !f.rootId)
        return 0;
    __try
    {
        const u8* e = static_cast<const u8*>(f.getEquipment(arch));
        return e && f.rootId(e) == arch ? *reinterpret_cast<const u32*>(e + 0x14) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

// Universe::ISystem: id +0x4C, strid_name +0x68 (FLHookSDK ISystem; verified in game against universe.ini) - 0 unknown
u32 SystemIds(u32 system)
{
    const Fns& f = F();
    if (!system || !f.getSystem)
        return 0;
    __try
    {
        const u8* s = f.getSystem(system);
        return s && *reinterpret_cast<const u32*>(s + 0x4C) == system ? *reinterpret_cast<const u32*>(s + 0x68) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

// An object of the player's system by id (CObject::Find per class, the reference released at once): its CSimple type
// bits and the class it was found in. False when not found.
bool ObjectType(u32 id, u32& type, u32& cls)
{
    const Fns& f = F();
    if (!id || !f.findObj || !f.releaseObj || !f.getType)
        return false;
    static const u32 classes[] = {kClassShip, kClassSolar, kClassLoot};
    __try
    {
        for (u32 c : classes)
            if (void* o = f.findObj(id, c))
            {
                type = f.getType(o);
                f.releaseObj(o);
                cls = c;
                return true;
            }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return false;
}

float RadiusOf(u32 id)
{
    const Fns& f = F();
    if (!id || !f.findObj || !f.releaseObj || !f.physRadius)
        return 0;
    static const u32 classes[] = {kClassShip, kClassSolar, kClassLoot};
    __try
    {
        for (u32 c : classes)
            if (void* o = f.findObj(id, c))
            {
                float centre[3];
                const float r = f.physRadius(o, centre);
                f.releaseObj(o);
                return r > 0 ? r : 0.0f;
            }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return 0;
}

// A client object's u32 answer (CObject::Find in the ship / solar classes, the reference released after).
static u32 ClientObjU32(u32 id, u32(__thiscall* fn)(const void*), const u32* classes, int n)
{
    const Fns& f = F();
    if (!id || !fn || !f.findObj || !f.releaseObj)
        return 0;
    __try
    {
        for (int i = 0; i < n; ++i)
            if (void* o = f.findObj(id, classes[i]))
            {
                const u32 v = fn(o);
                f.releaseObj(o);
                return v;
            }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return 0;
}

int RepOf(u32 id)
{
    const Fns& f = F();
    int rep = 0;
    if (!id)
        return 0;
    __try
    {
        if (!f.getRep || f.getRep(id, rep) != 0)
            rep = 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        rep = 0;
    }
    if (!rep && f.getVibe) // multiplayer: the client's vibe of the object
    {
        static const u32 classes[] = {kClassShip, kClassSolar};
        rep = static_cast<int>(
            ClientObjU32(id, reinterpret_cast<u32(__thiscall*)(const void*)>(f.getVibe), classes, 2));
    }
    return rep;
}

// The reputation's group and that group's short name (ids); false when unknown. The server's answer, else the
// client's (Reputation::Vibe::GetAffiliation + Reputation::get_short_name: multiplayer).
bool AffiliationIds(int rep, u32& group, u32& ids, bool wantName)
{
    const Fns& f = F();
    group = ids = 0;
    if (!rep)
        return false;
    __try
    {
        if (f.getAffiliation && f.getShortName && f.getAffiliation(rep, group) == 0 && group)
        {
            if (wantName && f.getShortName(group, ids) != 0)
                ids = 0;
            return true;
        }
        group = 0;
        if (!f.vibeAffiliation || f.vibeAffiliation(rep, group, false) != 0 || !group)
            return false;
        if (wantName && f.groupShortName)
            ids = f.groupShortName(group);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

int VibeRank(int rep)
{
    const Fns& f = F();
    u32 rank = 0;
    if (!rep || !f.vibeRank)
        return -1;
    __try
    {
        return f.vibeRank(rep, rank) == 0 ? static_cast<int>(rank) : -1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}

int ZonesAt(u32 system, const float pos[3], u32* ids, u32 max)
{
    const Fns& f = F();
    u32 count = 0;
    if (!f.inZones)
        return -1;
    __try
    {
        f.inZones(system, pos, 0.0f, ids, max, count);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return static_cast<int>(count < max ? count : max);
}

u32 JumpTargetSystem(u32 gate)
{
    const Fns& f = F();
    u32 system = 0, object = 0;
    if (!gate)
        return 0;
    __try
    {
        if (f.jumpTarget && f.jumpTarget(gate, system, object) == 0 && system)
            return system;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    // multiplayer: the client's solar knows its destination (CSolar::get_dest_system)
    static const u32 classes[] = {kClassSolar};
    return ClientObjU32(gate, f.destSystem, classes, 1);
}

int FollowersOf(void* ship, u32* ids, int max)
{
    const Fns& f = F();
    if (!ship || !f.followers)
        return 0;
    void* list[16] = {};
    int out = 0;
    __try
    {
        const int n = f.followers(ship, list, 16);
        for (int i = 0; i < n && i < 16 && out < max; ++i)
            if (list[i])
                if (const auto getId = dll::ObjGetId.get<dll::ObjGetIdFn>(list[i]))
                    if (const u32 id = getId(list[i]))
                        ids[out++] = id;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return out;
}

// A ship by id with a reference (CObject::Find); Release() it after use. Null when not a CShip of the system.
void* FindShip(u32 id)
{
    const Fns& f = F();
    if (!id || !f.findObj)
        return nullptr;
    __try
    {
        return f.findObj(id, kClassShip);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}
void Release(void* o)
{
    const Fns& f = F();
    if (!o || !f.releaseObj)
        return;
    __try
    {
        f.releaseObj(o);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

// A guided launcher's lock: progress 0..1 (time_to_lock 0 = locked at once), -1 not a guided CEGun
float GunLock(void* eq, uintptr_t munition)
{
    const Fns& f = F();
    if (!IsGun(eq) || !munition || !f.gunGuided || !f.secondsTillLock || !f.lockTimeField)
        return -1;
    __try
    {
        if (!f.gunGuided(eq))
            return -1;
        const float ttl = *reinterpret_cast<const float*>(munition + f.lockTimeField);
        const float left = f.secondsTillLock(eq);
        return ttl <= 0 ? 1.0f : Clampf(1.0f - left / ttl, 0, 1);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}

// ---- the weapon groups (Freelancer.exe's manager exe::WeaponGroups, docs\game\hud.md "HUD 2 readers"): the
// current group (0-based) at +0x28 (its getter exe::WeaponGroupCurrent); the stored groups as a vector of pointers
// (begin +0xC, end +0x10); each group {vector<std::string> first +4 / last +8 / end +0xC; int index +0x10}; each
// entry a VC6 std::string of the hardpoint name, 0x10 bytes (+0 allocator, +4 char*, +8 length, +0xC capacity). The
// current group's stored copy is refreshed only when the player switches away (USER_WEAPON_GROUPn first saves the
// current selection, 0x4F5580, then loads the new one, 0x4F5920): its live membership is the weapons switched on now.
constexpr u32 kWgBegin = 0xC, kWgEnd = 0x10, kGroupFirst = 0x4, kGroupLast = 0x8, kGroupIndex = 0x10,
              kEntrySize = 0x10, kEntryPtr = 0x4, kEntryLen = 0x8;

int CurrentGroup0()
{
    const uintptr_t mgr = exe::WeaponGroups.get();
    if (!mgr || !exe::WeaponGroupCurrent.ok())
        return -1;
    int g = -1;
    __try
    {
        g = hk::Call<int(__thiscall*)(uintptr_t)>(exe::WeaponGroupCurrent, mgr);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return g >= 0 && g < 6 ? g : -1;
}

struct HpBits
{
    char hp[32];
    u32 bits;
};
// The stored groups as (hardpoint, group bits) rows; -1 when the structure is not as expected
int StoredGroups(HpBits* rows, int max)
{
    const uintptr_t mgr = exe::WeaponGroups.get();
    if (!mgr)
        return -1;
    int n = 0;
    __try
    {
        const uintptr_t* b = *reinterpret_cast<uintptr_t* const*>(mgr + kWgBegin);
        const uintptr_t* e = *reinterpret_cast<uintptr_t* const*>(mgr + kWgEnd);
        if (!b && !e)
            return 0;
        if (!b || e < b || e - b > 16)
            return -1;
        for (const uintptr_t* g = b; g < e; ++g)
        {
            const int index = *reinterpret_cast<const int*>(*g + kGroupIndex);
            const uintptr_t first = *reinterpret_cast<const uintptr_t*>(*g + kGroupFirst);
            const uintptr_t last = *reinterpret_cast<const uintptr_t*>(*g + kGroupLast);
            if (index < 0 || index >= 6 || last < first || (last - first) % kEntrySize ||
                (last - first) / kEntrySize > 64)
                return -1;
            for (uintptr_t en = first; en < last; en += kEntrySize)
            {
                const char* hp = *reinterpret_cast<const char* const*>(en + kEntryPtr);
                const u32 len = *reinterpret_cast<const u32*>(en + kEntryLen);
                if (!hp || len == 0 || len >= sizeof(rows[0].hp))
                    continue;
                int r = 0;
                while (r < n && !(_strnicmp(rows[r].hp, hp, len) == 0 && rows[r].hp[len] == 0))
                    ++r;
                if (r == n)
                {
                    if (n == max)
                        continue;
                    memcpy(rows[n].hp, hp, len);
                    rows[n].hp[len] = 0;
                    rows[n].bits = 0;
                    ++n;
                }
                rows[r].bits |= 1u << index;
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return n;
}

// A string id's text, cached (resources do not change while the game runs)
const std::wstring& IdsText(u32 ids)
{
    static std::unordered_map<u32, std::wstring> cache;
    const auto it = cache.find(ids);
    if (it != cache.end())
        return it->second;
    std::wstring t = ids ? text::Ids(ids) : std::wstring();
    while (!t.empty() && iswspace(t.back()))
        t.pop_back();
    return cache.emplace(ids, std::move(t)).first->second;
}

// ---- the system files: universe.ini (system nickname -> file) and each system's named zones and lane end names
std::string DataDir()
{
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH); // EXE\Freelancer.exe
    if (char* slash = strrchr(path, '\\'))
        *(slash + 1) = 0;
    return std::string(path) + "..\\DATA\\";
}

std::string IniLine(std::string s) { return str::Trim(str::StripComment(s)); }

struct NamedZone
{
    u32 ids = 0;
    float volume = 0; // shape volume without the constant (for "the smallest zone the ship is in")
};
struct SystemData
{
    bool loaded = false;
    std::unordered_map<u32, NamedZone> zones; // zone id (CreateID of its nickname) -> its name and size
    std::unordered_map<u32, u32> laneNames;   // lane ring id -> its tradelane_space_name (the lane's end rings)
};

const SystemData& SystemOf(u32 system)
{
    static std::unordered_map<u32, SystemData> systems;
    static std::unordered_map<u32, std::string> files; // system id -> file (relative to DATA\UNIVERSE)
    static bool universeRead = false;
    SystemData& sd = systems[system];
    const Fns& f = F();
    if (sd.loaded || !f.createId)
        return sd;
    sd.loaded = true;
    // ini::Read: HD Edition's text inis and vanilla 1.1's BINI alike (the text parser here saw nothing on
    // vanilla: SWEEP_2026-10-29 #5)
    if (!universeRead)
    {
        universeRead = true;
        for (const ini::Section& s : ini::Read(DataDir() + "UNIVERSE\\universe.ini"))
        {
            if (s.type != "system")
                continue;
            std::string nick, file;
            for (const auto& kv : s.kv)
                if (kv.first == "nickname")
                    nick = kv.second;
                else if (kv.first == "file")
                    file = kv.second;
            if (!nick.empty() && !file.empty())
                files[f.createId(nick.c_str())] = file;
        }
    }
    const auto it = files.find(system);
    if (it == files.end())
        return sd;
    std::string nick, shape;
    u32 ids = 0, laneName = 0;
    float size[3] = {0, 0, 0};
    int nsize = 0;
    enum
    {
        kOther,
        kZone,
        kObject
    } sec = kOther;
    auto flush = [&]()
    {
        if (!nick.empty())
        {
            const u32 id = f.createId(nick.c_str());
            if (sec == kZone && ids)
            {
                const std::string sh = str::Lower(shape);
                float v;
                if (sh == "sphere" || nsize < 2)
                    v = size[0] * size[0] * size[0];
                else if (sh == "cylinder" || sh == "ring")
                    v = size[0] * size[0] * size[1];
                else
                    v = size[0] * size[1] * (nsize >= 3 ? size[2] : size[1]);
                sd.zones[id] = NamedZone{ids, v};
            }
            else if (sec == kObject && laneName)
                sd.laneNames[id] = laneName;
        }
        nick.clear(), shape.clear(), ids = 0, laneName = 0, nsize = 0;
    };
    for (const ini::Section& s : ini::Read(DataDir() + "UNIVERSE\\" + it->second))
    {
        sec = s.type == "zone" ? kZone : s.type == "object" ? kObject : kOther;
        if (sec == kOther)
            continue;
        for (const auto& kv : s.kv)
        {
            const std::string& k = kv.first;
            const std::string& v = kv.second;
            if (k == "nickname")
                nick = v;
            else if (sec == kZone && k == "ids_name")
                ids = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
            else if (sec == kZone && k == "shape")
                shape = v;
            else if (sec == kZone && k == "size")
                nsize = sscanf_s(v.c_str(), "%f , %f , %f", &size[0], &size[1], &size[2]);
            else if (sec == kObject && k == "tradelane_space_name")
                laneName = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
        }
        flush();
    }
    Log("hudinfo: system %u (%s): %zu named zones, %zu lane names", system, it->second.c_str(), sd.zones.size(),
        sd.laneNames.size());
    return sd;
}

using geom::Dist;

struct P3
{
    float v[3];
};

// ---- the lane run: the chain from the exit ring to the lane's last ring, rebuilt when the rings change
struct LaneCache
{
    u32 entry = 0, exit = 0;
    std::vector<u32> rings; // the exit ring (the next one ahead) first .. the last ring
    std::vector<P3> pos;
    float tail = 0; // metres from the exit ring along the chain to the last ring
    float dir[3] = {0, 0, 0}; // the lane's unit direction at the exit ring
    u32 last = 0;
    bool ok = false;
};
LaneCache g_lane;

// ---- the ride as the lane law sees it (route::Lane): the entry ring to the lane's last ring in the ride's direction,
// for the time left (route::RideTimeLeft); rebuilt per ride
struct RideLane
{
    u32 entry = 0, last = 0;
    route::Lane lane;
    float fromS = 0; // where the ride started along it (the ramp's start)
    bool ok = false;
};
RideLane g_ride;

// ---- the moments the game state changed (sampled whenever a reader runs; HUD 2 reads them every frame)
struct Edges
{
    bool jumping = false; // a jump seen from its docking sequence on
    double jumpStart = 0; // the game clock (gameclock.h), as jumpArrived: the jump runs on game time
    u32 jumpGate = 0;
    float jumpTotal = 0;
    float jumpFlight = -1;   // a jump hole's flight into the hole at the start (arrival::HoleFlight; -1 a gate)
    u32 jumpFrom = 0;        // the system the jump started in
    double jumpArrived = 0;  // when the system changed (0: not yet)
    bool jumpInSeen = false; // CShip::is_jumping read since the system changed (the jump-in)
    std::wstring jumpToward;
    bool jumpTail = false; // the arrival's dock maneuver at the far gate (not a dock of the player's)
    bool lane = false;
    u32 laneLast = 0;
    float laneTotal = 0;  // metres from the entry ring to the last ring (this ride)
    int laneRings = 0;    // rings from the one after the entry to the last (this ride)
    float laneFrom[3] = {}; // the ship's server position at the ride's start (its first read)
    int laneWay = 0;        // the ride's direction from the entry ring: 1 next_ring, -1 prev_ring, 0 not known yet
    double laneEnded = -1; // a ride that ended short of its last ring
};
Edges g_edges;

// ---- docking: the server's answers, handed in by the HUD2 track (SetDockReply) from the controller host
struct DockReplies
{
    bool fed = false;
    u32 seq = 0;
    int response = -1; // the last kind-0 answer since the dock began (-1 none)
};
DockReplies g_dock;
} // namespace

// ================================================================================================ weapons
int ActiveWeaponGroup()
{
    const int g = CurrentGroup0();
    return g < 0 ? -1 : g + 1;
}

void* AcquireShip(u32 id) { return FindShip(id); }
void ReleaseShip(void* ship) { Release(ship); }

std::vector<WeaponInfo> Weapons()
{
    static std::vector<WeaponInfo> cache;
    static double at = -1;
    const double t = Now();
    if (at >= 0 && t - at < 0.1)
        return cache;
    at = t;
    cache.clear();
    if (!space::PlayerShipId())
        return cache;
    perf::Scope scope("hudinfo weapons");
    std::vector<space::Weapon> ws = space::PlayerWeapons();
    std::stable_sort(ws.begin(), ws.end(),
                     [](const space::Weapon& a, const space::Weapon& b)
                     { return (a.fireSlot > 0 ? a.fireSlot : 999) < (b.fireSlot > 0 ? b.fireSlot : 999); });
    HpBits rows[32];
    const int n = StoredGroups(rows, 32);
    const int cur = CurrentGroup0();
    void* ship = PlayerShip();
    for (const space::Weapon& w : ws)
    {
        WeaponInfo i;
        // the archetype id from the mounted equipment itself (CEquip::EquipArch -> Root::get_id; space::Weapon::archId
        // reads Root +4, which is not the nickname hash - docs\game\hud.md "HUD 2 readers")
        i.arch = EquipArchId(EquipById(ship, w.subObj));
        i.name = EquipName(i.arch);
        i.launcher = w.homing;
        i.ammo = w.ammo;
        i.on = w.active;
        i.slot = space::FireSlotsAreTheGames() ? w.fireSlot : 0;
        i.sub = w.subObj;
        if (n >= 0 && cur >= 0)
        {
            u32 bits = 0;
            for (int r = 0; r < n; ++r)
                if (_stricmp(rows[r].hp, w.hardpoint) == 0)
                    bits = rows[r].bits;
            bits &= ~(1u << cur); // the current group = what is switched on now (its stored copy is stale)
            if (w.active)
                bits |= 1u << cur;
            i.groups = bits;
        }
        cache.push_back(std::move(i));
    }
    return cache;
}

std::wstring EquipName(u32 arch)
{
    static std::unordered_map<u32, std::wstring> cache;
    if (!arch)
        return L"";
    const auto it = cache.find(arch);
    if (it != cache.end())
        return it->second;
    if (!F().getEquipment)
        return L"";
    const u32 ids = EquipIds(arch);
    return cache[arch] = ids ? IdsText(ids) : std::wstring(); // an unknown id stays unknown
}

// ================================================================================================ names
std::wstring SystemNameOf(u32 system)
{
    static std::unordered_map<u32, std::wstring> cache;
    if (!system)
        return L"";
    const auto it = cache.find(system);
    if (it != cache.end())
        return it->second;
    if (!F().getSystem)
        return L"";
    const u32 ids = SystemIds(system);
    return cache[system] = ids ? IdsText(ids) : std::wstring();
}

std::wstring SystemName() { return SystemNameOf(space::PlayerShipId() ? Mem<u32>(exe::PlayerSystem) : 0); }

std::wstring JumpToward(u32 objId) { return SystemNameOf(JumpTargetSystem(objId)); }

// A string id's template with its "%s" places filled in order (the game's arrival formats: "%s System, %s Space.")
static std::wstring FillS(std::wstring t, const std::wstring& a, const std::wstring* b)
{
    size_t p = t.find(L"%s");
    if (p == std::wstring::npos)
        return L"";
    t.replace(p, 2, a);
    if (b)
    {
        p = t.find(L"%s", p + a.size());
        if (p == std::wstring::npos)
            return L"";
        t.replace(p, 2, *b);
    }
    return t;
}

// HDE's Territory.dll (Jason Hood; it detours the arrival line's house code 0x45B020) words the line for the systems its
// DATA\UNIVERSE\Territory.ini lists: [Systems] "format = %s System, Border Worlds." then "systems = Bw01-10, St02c"
// (a nickname prefix with a numeric range keeping the first number's width, or one nickname), each format for the
// systems listed after it; [Houses] (commented out in HDE 0.7.1: "[;Houses]") house_id + systems with one format for
// all. Read once when the plugin is loaded; system id (CreateID of the nickname) -> (format, house ids or 0).
struct TerritoryLine
{
    std::wstring format;
    u32 houseIds = 0;
};
static const std::unordered_map<u32, TerritoryLine>& Territory()
{
    static std::unordered_map<u32, TerritoryLine> map;
    static bool read = false;
    if (read)
        return map;
    read = true;
    if (!GetModuleHandleA("Territory.dll"))
        return map;
    auto names = [](const std::string& list, std::vector<std::string>& out)
    {
        for (const std::string& f : ini::Fields(list))
        {
            const size_t dash = f.find('-');
            if (dash == std::string::npos)
            {
                out.push_back(f);
                continue;
            }
            size_t d = dash; // the digits before the dash: the range's first number
            while (d > 0 && isdigit(static_cast<unsigned char>(f[d - 1])))
                --d;
            const std::string prefix = f.substr(0, d), first = f.substr(d, dash - d);
            const int a = atoi(first.c_str()), b = atoi(f.c_str() + dash + 1);
            for (int i = a; i <= b && i - a < 100; ++i)
            {
                char n[16];
                sprintf_s(n, "%0*d", static_cast<int>(first.size()), i);
                out.push_back(prefix + n);
            }
        }
    };
    auto wide = [](const std::string& s)
    {
        std::wstring w(s.size() + 1, L'\0');
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], static_cast<int>(w.size()));
        w.resize(n > 0 ? static_cast<size_t>(n - 1) : 0);
        return w;
    };
    for (const ini::Section& s : ini::Read(ini::DataPath("UNIVERSE\\Territory.ini")))
    {
        const bool houses = s.type == "houses", systems = s.type == "systems";
        if (!houses && !systems)
            continue;
        std::wstring format = houses ? L"%s System, %s Space." : L"";
        if (houses)
            if (const std::string* f = s.Get("format"))
                format = wide(*f);
        u32 house = 0;
        for (const auto& kv : s.kv)
        {
            if (kv.first == "format" && systems)
                format = wide(kv.second);
            else if (kv.first == "house_id")
                house = static_cast<u32>(strtoul(kv.second.c_str(), nullptr, 10));
            else if (kv.first == "systems" && !format.empty())
            {
                std::vector<std::string> list;
                names(kv.second, list);
                for (const std::string& n : list)
                    map[flhash::CreateId(n)] = TerritoryLine{format, houses ? house : 0};
            }
        }
    }
    Log("hudinfo: Territory.dll loaded - %u systems worded by its Territory.ini", static_cast<u32>(map.size()));
    return map;
}

std::wstring ArrivalLine()
{
    static u32 at = 0;
    static std::wstring cache;
    const u32 system = space::PlayerShipId() ? Mem<u32>(exe::PlayerSystem) : 0;
    if (system == at)
        return cache;
    at = system;
    cache.clear();
    const std::wstring name = SystemNameOf(system);
    if (name.empty())
        return cache;
    const auto& territory = Territory();
    const auto t = territory.find(system);
    if (t != territory.end())
    {
        if (t->second.houseIds)
        {
            const std::wstring house = IdsText(t->second.houseIds);
            cache = FillS(t->second.format, name, &house);
        }
        else
            cache = FillS(t->second.format, name, nullptr);
        if (!cache.empty())
            return cache;
    }
    // the house as the game's arrival line finds it (0x45AFF0): its byte table by strid_name - 196609, 24 entries
    static const u32 kHouse[4] = {1249, 1250, 1252, 1251};
    const u32 strid = SystemIds(system);
    u32 houseIds = 0;
    if (exe::ArrivalHouse.ok() && strid >= 196609 && strid - 196609 < 24)
    {
        const u8 i = Mem<u8>(exe::ArrivalHouse, strid - 196609);
        houseIds = i < 4 ? kHouse[i] : 0;
    }
    const std::wstring house = houseIds ? IdsText(houseIds) : std::wstring();
    if (!house.empty())
        cache = FillS(IdsText(1374), name, &house);
    if (cache.empty())
        cache = FillS(IdsText(1373), name, nullptr);
    if (cache.empty())
        cache = name; // the formats unreadable: the name alone
    return cache;
}

std::wstring ZoneName()
{
    static std::wstring cache;
    static double at = -1;
    const double t = Now();
    if (at >= 0 && t - at < 0.1)
        return cache;
    at = t;
    cache.clear();
    const u32 ship = space::PlayerShipId();
    float pos[3];
    if (!ship || !space::ObjectPos(ship, pos))
        return cache;
    const u32 system = Mem<u32>(exe::PlayerSystem);
    const SystemData& sd = SystemOf(system);
    if (sd.zones.empty())
        return cache;
    u32 ids[64];
    const int count = ZonesAt(system, pos, ids, 64);
    const NamedZone* best = nullptr;
    for (int i = 0; i < count; ++i)
    {
        const auto it = sd.zones.find(ids[i]);
        if (it != sd.zones.end() && (!best || it->second.volume < best->volume))
            best = &it->second;
    }
    if (best)
        cache = IdsText(best->ids);
    return cache;
}

std::wstring FactionName(u32 objId)
{
    static std::unordered_map<u32, std::wstring> groups; // group id -> short name
    u32 group = 0, ids = 0;
    if (!AffiliationIds(RepOf(objId), group, ids, false))
        return L"";
    const auto it = groups.find(group);
    if (it != groups.end())
        return it->second;
    AffiliationIds(RepOf(objId), group, ids, true);
    return groups[group] = ids ? IdsText(ids) : std::wstring();
}

std::wstring RepName(u32 repId)
{
    const Fns& f = F();
    const u32 ids = f.groupName && repId ? f.groupName(repId) : 0;
    return ids ? IdsText(ids) : std::wstring();
}

float ObjectRadius(u32 id) { return RadiusOf(id); }

// ---- the surface range (surfacerange.h): the game's label's own reads, through the object's own vtable (as 0x4ED180 and
// 0x4EF030 call them; the slots from CObject's exported vtable, an override in CSimple / CShip kept)
static hk::Virtual g_objCom{"common.dll", "??_7CObject@@6B@", "?get_center_of_mass@CObject@@UBE?AVVector@@XZ"};
static hk::Virtual g_objRadius{"common.dll", "??_7CObject@@6B@", "?get_physical_radius_r@CObject@@UBEMAAVVector@@@Z"};
static hk::Virtual g_objVelocity{"common.dll", "??_7CObject@@6B@", "?get_velocity@CObject@@UBE?AVVector@@XZ"};

struct BodyRead
{
    float com[3], vel[3], sphere[3], radius;
    bool velOk;
    bool lane;        // a ship riding a trade lane (CShip::is_using_tradelane): `vel` is then the lane speed along its step + physVel
    float physVel[3]; // its physics velocity (get_velocity; on a lane a part of `vel`; the probe's closing_phys)
    bool physVelOk;
    float laneSpeed;  // CShip::get_tradelane_speed (m/s; -1 unread): a lane ride's speed
    float stepSpeed;  // its track's step / game time (TEST ONLY probe: equals |vel| under fixeddt; -1 none)
};
// A ship's lane state (CShip, by the class CObject::Find was asked for; SEH: POD only).
static void ReadLane(void* o, u32 cls, BodyRead& b)
{
    b.lane = false, b.laneSpeed = -1;
    const Fns& f = F();
    if (cls != kClassShip || !f.usingLane)
        return;
    __try
    {
        b.lane = f.usingLane(o);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        b.lane = false;
    }
    if (!b.lane || !f.laneSpeed)
        return;
    __try // apart: a lane whose speed does not read stays a lane (its velocity unread), never the physics' ~2 m/s
    {
        b.laneSpeed = f.laneSpeed(o);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        b.laneSpeed = -1;
    }
}
// The object's centre of mass, physical radius (and that sphere's centre) and velocity (SEH: POD only). False when the
// centre or the radius does not read.
static bool ReadBody(const void* o, BodyRead& b)
{
    typedef float*(__fastcall * VecFn)(const void*, void*, float*); // (a Vector by value: the hidden pointer)
    typedef float(__fastcall * RadiusFn)(const void*, void*, float*);
    const VecFn com = g_objCom.get<VecFn>(o), vel = g_objVelocity.get<VecFn>(o);
    const RadiusFn radius = g_objRadius.get<RadiusFn>(o);
    if (!com || !radius)
        return false;
    __try
    {
        com(o, nullptr, b.com);
        b.radius = radius(o, nullptr, b.sphere);
        b.velOk = vel && vel(o, nullptr, b.vel) && rangerate::Finite3(b.vel);
        return rangerate::Finite3(b.com) && std::isfinite(b.radius);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// ---- a lane ride's velocity: the game's lane update (Common.dll 0x062C19D0) moves the ship by position and leaves its physics
// velocity at ~2 m/s (docs\game\flight.md "Lane ride timing"), so the closing speed read -3..-27 m/s on a 2500 m/s ride (lane
// range1, 2 Dec 2026). Every ship the reader reads (the player's, a target's) leaves its position here once per frame on the game
// clock; while it rides a lane its velocity is the game's lane speed along that position's step plus its physics velocity
// (rangerate::LaneVelocity: the step gives the direction only, the game clock not being world time below 10 fps: w3; the
// physics velocity still moves it: w4), else the physics' own.
static std::unordered_map<u32, rangerate::PositionVelocity> g_tracks;

// The ship's position this frame into its track; on a lane `b.vel` = its lane speed along the track's step plus its physics
// velocity (`b.velOk` false until it has a step, or with the speed or the physics velocity unread).
static void LaneVelocity(u32 id, const float pos[3], BodyRead& b)
{
    memcpy(b.physVel, b.vel, sizeof b.physVel), b.physVelOk = b.velOk;
    b.stepSpeed = -1;
    if (!id)
    {
        if (b.lane)
            b.velOk = false;
        return;
    }
    const double now = gameclock::NowSec();
    if (g_tracks.size() > 64) // the ships not read for 2 s go
        for (auto it = g_tracks.begin(); it != g_tracks.end();)
            it = now - it->second.LastT() > 2.0 ? g_tracks.erase(it) : std::next(it);
    rangerate::PositionVelocity& track = g_tracks[id];
    track.Add(now, pos);
    float v[3], step[3];
    if (track.Velocity(v))
        b.stepSpeed = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (b.lane)
        b.velOk = b.physVelOk && track.Step(step) && rangerate::LaneVelocity(step, b.laneSpeed, b.physVel, b.vel);
}

// The object by id among the client's ships, solars and loot (CObject::Find; released by the caller), its class in `cls`.
static void* FindBody(u32 id, u32& cls)
{
    const Fns& f = F();
    if (!id || !f.findObj || !f.releaseObj)
        return nullptr;
    static const u32 classes[] = {kClassShip, kClassSolar, kClassLoot};
    __try
    {
        for (u32 c : classes)
            if (void* o = f.findObj(id, c))
            {
                cls = c;
                return o;
            }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return nullptr;
}

static bool BodyOf(u32 id, BodyRead& b, u32* clsOut = nullptr)
{
    u32 cls = 0;
    void* o = FindBody(id, cls);
    if (!o)
        return false;
    const bool ok = ReadBody(o, b);
    ReadLane(o, cls, b);
    F().releaseObj(o);
    if (clsOut)
        *clsOut = cls;
    if (ok && cls == kClassShip)
        LaneVelocity(id, b.com, b);
    else
        memcpy(b.physVel, b.vel, sizeof b.physVel), b.physVelOk = b.velOk;
    return ok;
}

bool ObjectBody(u32 id, float center[3], float& radius)
{
    u32 cls = 0;
    BodyRead b = {};
    void* o = FindBody(id, cls);
    const bool ok = o && ReadBody(o, b);
    if (o)
        F().releaseObj(o);
    if (ok)
        memcpy(center, b.com, sizeof b.com), radius = b.radius;
    return ok;
}

// The player's ship: its position and velocity as the IObj reads them (the range's own position), the velocity from its track
// on a lane (`me.velOk` false until the track has one). False when the player is not read.
struct MeRead
{
    fl::Kinematics k;
    BodyRead b; // vel / velOk / lane / physVel / laneSpeed: the player's
};
static bool ReadMe(MeRead& m)
{
    m.b = BodyRead();
    if (!fl::PlayerKinematics(m.k))
        return false;
    memcpy(m.b.vel, m.k.vel, sizeof m.b.vel);
    m.b.velOk = rangerate::Finite3(m.k.vel);
    m.b.laneSpeed = -1;
    const u32 meId = space::PlayerShipId();
    u32 cls = 0;
    if (void* o = meId ? FindBody(meId, cls) : nullptr)
    {
        ReadLane(o, cls, m.b);
        F().releaseObj(o);
    }
    LaneVelocity(meId, m.k.pos, m.b);
    memcpy(m.k.vel, m.b.vel, sizeof m.k.vel);
    return true;
}

bool SurfaceRange(u32 id, surfacerange::Range& out)
{
    out = surfacerange::Range();
    out.id = id;
    MeRead me;
    BodyRead b = {};
    if (!id || !ReadMe(me) || !BodyOf(id, b))
        return false;
    out = surfacerange::From(id, me.k.pos, b.com, b.radius, b.velOk && me.b.velOk, me.k.vel, b.vel);
    return out.ok;
}

std::string SurfaceProbe(u32 id)
{
    char s[1024];
    MeRead mr;
    BodyRead b = {};
    u32 cls = 0;
    const bool meOk = ReadMe(mr);
    const fl::Kinematics& me = mr.k;
    if (!id || !meOk || !BodyOf(id, b, &cls))
    {
        snprintf(s, sizeof s, "range probe id=%u: unread (player %d)", id, meOk ? 1 : 0);
        return s;
    }
    const surfacerange::Range r = surfacerange::From(id, me.pos, b.com, b.radius, b.velOk && mr.b.velOk, me.vel, b.vel);
    // the closing from the two physics velocities (what the reader showed before the lane's step: lane range1 w3)
    const surfacerange::Range phys =
        surfacerange::From(id, me.pos, b.com, b.radius, b.physVelOk && mr.b.physVelOk, mr.b.physVel, b.physVel);
    auto len = [](const float v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); };
    // the other radius sources: CSimple's export called directly (RadiusOf), the target's IObjInspect get_physical_radius
    float iobjR = -1;
    if (id == fl::TargetId() && !fl::TargetRadius(iobjR))
        iobjR = -1;
    // the object's origin, the client's (the target's IObj) and the server's (pub::SpaceObj::GetLocation)
    // (and the player's own two: the client's lags on a lane ride, docs\game\hud.md "Lane ride timing")
    float server[3] = {}, origin[3] = {}, meServer[3] = {};
    const bool serverOk = space::ObjectPos(id, server);
    const u32 meId = space::PlayerShipId();
    const bool meServerOk = meId && space::ObjectPos(meId, meServer);
    fl::Kinematics t = {};
    const bool originOk = id == fl::TargetId() && fl::TargetKinematics(t);
    if (originOk)
        memcpy(origin, t.pos, sizeof origin);
    auto dist = [](const float a[3], const float c[3]) {
        const float d[3] = {a[0] - c[0], a[1] - c[1], a[2] - c[2]};
        return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    };
    snprintf(s, sizeof s,
             "range probe id=%u cls=0x%X: surface=%.2f centre=%.2f radius=%.3f closing=%s%.2f trend=%.2f | radius csimple_export=%.3f "
             "iobj=%.3f | sphere_off_com=%.2f | com_off_origin=%s%.2f centre_by_origin=%.2f | centre_by_server=%s%.2f "
             "| servers_com_range=%s%.2f me_client_off_server=%s%.2f",
             id, cls, r.surface, r.centre, r.radius, r.closingOk ? "" : "unread:", r.closing, surfacerange::Trend(r), RadiusOf(id),
             iobjR, dist(b.sphere, b.com), originOk ? "" : "unread:", originOk ? dist(origin, b.com) : 0.0f,
             originOk ? dist(origin, me.pos) : 0.0f, serverOk ? "" : "unread:", serverOk ? dist(server, me.pos) : 0.0f,
             meServerOk ? "" : "unread:", meServerOk ? dist(b.com, meServer) : 0.0f, meServerOk ? "" : "unread:",
             meServerOk ? dist(me.pos, meServer) : 0.0f);
    // the game clock of this read and the velocities behind the closing: the player's and the object's lane state, the speed
    // used (the lane speed on a lane), the physics' own, the game's lane speed and the track's step rate (game clock); the
    // closing from the physics velocities
    const size_t used = strlen(s);
    snprintf(s + used, sizeof s - used,
             " | t=%.4f me_lane=%d me_speed=%s%.2f me_phys_speed=%.2f me_lane_speed=%.2f me_step_speed=%.2f obj_lane=%d "
             "obj_speed=%s%.2f obj_phys_speed=%.2f obj_lane_speed=%.2f obj_step_speed=%.2f closing_phys=%s%.2f",
             gameclock::NowSec(), mr.b.lane ? 1 : 0, mr.b.velOk ? "" : "unread:", len(me.vel), len(mr.b.physVel),
             mr.b.laneSpeed, mr.b.stepSpeed, b.lane ? 1 : 0, b.velOk ? "" : "unread:", len(b.vel), len(b.physVel), b.laneSpeed,
             b.stepSpeed, phys.closingOk ? "" : "unread:", phys.closing);
    return s;
}

std::wstring ClassName(u32 objId)
{
    u32 type = 0, cls = 0;
    if (!ObjectType(objId, type, cls))
        return L"";
    if (cls == kClassLoot)
        return L"LOOT";
    // CSimple::get_type bits (FLHookSDK ObjectType): ships 16..22, solars 0..15
    static const wchar_t* const ships[] = {L"FIGHTER",   L"FREIGHTER",  L"GUNBOAT",    L"CRUISER",
                                           L"TRANSPORT", L"BATTLESHIP", L"MINING SHIP"};
    static const wchar_t* const solars[] = {
        L"MOON",       L"PLANET",  L"SUN",       L"BLACK HOLE",       L"SATELLITE", L"DOCKING RING",
        L"JUMP GATE",  L"TRADE LANE", L"STATION", L"WAYPOINT",        L"AIRLOCK",   L"JUMP HOLE",
        L"WEAPONS PLATFORM", L"DEPOT", L"",       L"SATELLITE"};
    for (int i = 0; i < 7; ++i)
        if (type & (1u << (16 + i)))
            return ships[i];
    for (int i = 0; i < 16; ++i)
        if (type & (1u << i))
            return solars[i];
    return L"";
}

int Level(u32 objId)
{
    u32 type = 0, cls = 0;
    if (!ObjectType(objId, type, cls) || cls != kClassShip || objId == space::PlayerShipId())
        return -1;
    const int rank = VibeRank(RepOf(objId));
    return rank > 0 && rank < 100 ? rank : -1;
}

// The game's own "unknown" test and unknown name id on a solar (POD helper for __try); 0 = known / not checkable
static u32 UnknownIdsOf(u32 id)
{
    const Fns& f = F();
    if (!f.findObj || !f.releaseObj || !exe::ObjectUnknown.ok() || !exe::ObjectUnknownIds.ok())
        return 0;
    u32 ids = 0;
    __try
    {
        if (void* o = f.findObj(id, kClassSolar)) // only solars are ever unknown (the game's test checks the class too)
        {
            if (exe::ObjectUnknown.fn<bool(__cdecl*)(const void*)>()(o))
                ids = exe::ObjectUnknownIds.fn<u32(__cdecl*)(const void*)>()(o);
            f.releaseObj(o);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        ids = 0;
    }
    return ids;
}

bool Undiscovered(u32 objId) { return UnknownIdsOf(objId) != 0; }

bool IsLaneRing(u32 objId)
{
    u32 type = 0, cls = 0;
    return ObjectType(objId, type, cls) && (type & (1u << 7));
}

// A place of this system by a lane end's words, found: any solar the game does not call unknown (rings left out: they all pass). Re-read every 2 s: a visit changes it.
static bool PlaceFound(const std::wstring& end)
{
    struct Entry
    {
        bool found = false;
        double at = -1;
    };
    static std::unordered_map<std::wstring, Entry> cache;
    Entry& e = cache[end];
    const double t = Now();
    if (e.at >= 0 && t - e.at < 2.0)
        return e.found;
    e.at = t, e.found = false;
    for (const space::Contact& c : space::Contacts())
        if (!c.ship && c.nameIds && !(c.type & space::kTradelaneRing) && navview::EndNames(end, IdsText(c.nameIds)) && !Undiscovered(c.id))
        {
            e.found = true;
            break;
        }
    return e.found;
}

// A trade lane ring's name as the game's target panel shows it: "Planet Manhattan->Fort Bush" - the system file's
// tradelane_space_name of the lane's two end rings, joined by "->" (Freelancer.exe 0x4E8D30, called by the panel's name
// builder 0x4E884A for an object of type bit 7: it walks the ring's prev / next links (+0x1D8 / +0x1DC) to both ends,
// takes each end's name (CSolar::get_tradelane_space_name) and orders them by the side of the ring's plane the viewer is
// on: the end on the viewer's side first, the far end after the arrow - the way a ride from here goes). "" when the
// lane's ends carry no names (a mod's lane) or the links / positions cannot be read.
std::wstring RouteName(u32 objId)
{
    if (!IsLaneRing(objId))
        return DisplayName(objId);
    const std::wstring lane = LaneName(objId);
    std::wstring from, to;
    return navview::SplitLane(lane, from, to) && PlaceFound(from) && PlaceFound(to) ? lane : std::wstring(L"Trade Lane");
}

std::wstring LaneName(u32 ringId)
{
    u32 next = 0, prev = 0;
    if (!ringId || !space::LaneLinks(ringId, next, prev))
        return L"";
    auto end = [](u32 r, bool forward)
    {
        for (int guard = 0; guard < 64; ++guard)
        {
            u32 n = 0, p = 0;
            if (!space::LaneLinks(r, n, p))
                break;
            const u32 step = forward ? n : p;
            if (!step)
                break;
            r = step;
        }
        return r;
    };
    const u32 endPrev = end(ringId, false), endNext = end(ringId, true);
    const SystemData& sd = SystemOf(space::PlayerShipId() ? Mem<u32>(exe::PlayerSystem) : 0);
    const auto a = sd.laneNames.find(endPrev), b = sd.laneNames.find(endNext);
    if (a == sd.laneNames.end() || b == sd.laneNames.end())
        return L"";
    const std::wstring na = IdsText(a->second), nb = IdsText(b->second);
    if (na.empty() || nb.empty())
        return L"";
    // the viewer's side: along the lane at this ring (toward the next ring, else from the previous one)
    float rp[3], me[3], other[3];
    bool towardNext = true;
    if (space::ObjectPos(ringId, rp) && space::ObjectPos(space::PlayerShipId(), me))
    {
        float dir[3] = {0, 0, 0};
        if (next && space::ObjectPos(next, other))
            for (int k = 0; k < 3; ++k)
                dir[k] = other[k] - rp[k];
        else if (prev && space::ObjectPos(prev, other))
            for (int k = 0; k < 3; ++k)
                dir[k] = rp[k] - other[k];
        const float side = (me[0] - rp[0]) * dir[0] + (me[1] - rp[1]) * dir[1] + (me[2] - rp[2]) * dir[2];
        towardNext = side <= 0; // behind the ring (the previous rings' side): a ride goes toward the next end
    }
    return towardNext ? na + L"->" + nb : nb + L"->" + na;
}

std::wstring DisplayName(u32 objId)
{
    struct Entry
    {
        std::wstring name;
        double at = -1;
    };
    static std::unordered_map<u32, Entry> cache;
    if (!objId)
        return L"";
    Entry& e = cache[objId];
    const double t = Now();
    if (e.at >= 0 && t - e.at < 1.0)
        return e.name;
    e.at = t;
    // a waypoint (type bit 9): the game's own test answers "unknown" for it from here, but its HUD knows the object
    // (0x4D4C70's first branch: the targetable entry's flags) and the target panel shows "Waypoint" (
    // SaveC703, the harness's route waypoint read "Unknown Object")
    u32 type = 0, cls = 0;
    const bool waypoint = ObjectType(objId, type, cls) && (type & (1u << 9));
    const u32 ids = waypoint ? 0 : UnknownIdsOf(objId);
    std::wstring n = ids ? IdsText(ids) : std::wstring();
    if (n.empty() && (type & (1u << 7))) // a known trade lane ring: its lane, as the game's panel names it (LaneName)
        n = LaneName(objId);
    e.name = !n.empty() ? n : space::SpeakerName(objId);
    if (e.name.empty() && waypoint)
        e.name = L"Waypoint";
    if (cache.size() > 512) // a long session in busy systems: start over (names come back at once)
    {
        const std::wstring keep = e.name;
        cache.clear();
        cache[objId] = Entry{keep, t};
        return keep;
    }
    return e.name;
}

// ================================================================================================ the player's ship
bool AfterburnerOn() { return Guard(F().anyThrusters, PlayerShip(), false); }
bool AfterburnerKnown() { return F().anyThrusters != nullptr; }
float ThrustGauge() { return Guard(F().thrustRatio, PlayerShip(), -1.0f); }
u32 EngineArch() { return EquipArchId(PlayerEngine()); }

bool EngineKilled()
{
    void* e = PlayerEngine();
    return e && F().engineEnabled && !Guard(F().engineEnabled, e, true);
}

long long Credits()
{
    const Fns& f = F();
    const u32 client = 1; // single player
    int cash = 0;
    if (f.inspectCash && f.inspectCash(client, cash) == 0)
        return cash;
    // multiplayer (no server world here): the client's own copy, as the dealers read it
    return exe::PlayerCash.ok() ? Mem<int>(exe::PlayerCash) : -1;
}

bool TractorActive()
{
    void* t = FirstEquip(PlayerShip(), kEquipTractor);
    return IsTractor(t) && Guard(F().tractorArms, t, 0) > 0;
}

int LootInReach()
{
    static int cache = -1;
    static double at = -1;
    const double t = Now();
    if (at >= 0 && t - at < 0.1)
        return cache;
    at = t;
    cache = -1;
    if (!space::PlayerShipId())
        return cache;
    perf::Scope scope("hudinfo loot");
    ai::Self s;
    if (!ai::ReadSelf(s) || s.tractorRange <= 0)
        return cache;
    int n = 0;
    for (const space::Contact& c : space::Contacts())
        if ((c.type & space::kLoot) && c.distance <= s.tractorRange)
            ++n;
    return cache = n;
}

// ================================================================================================ travel
// The first leg's direction (the exit ring still reads the entry ring): the entry ring's neighbour the ship has moved
// toward since the ride started, by more than 30 m (the ramp covers it in ~0.45 s); 0 not yet.
static int FirstLegWay(u32 entry, const float from[3], const float me[3])
{
    u32 next = 0, prev = 0;
    float e[3];
    if (!space::LaneLinks(entry, next, prev) || !space::ObjectPos(entry, e))
        return 0;
    for (int way = 1; way >= -1; way -= 2)
    {
        float n[3];
        const u32 ring = way > 0 ? next : prev;
        if (!ring || !space::ObjectPos(ring, n))
            continue;
        const float len = Dist(e, n);
        const float moved = len > 1 ? ((n[0] - e[0]) * (me[0] - from[0]) + (n[1] - e[1]) * (me[1] - from[1]) +
                                       (n[2] - e[2]) * (me[2] - from[2])) / len
                                    : 0;
        if (moved > 30)
            return way;
    }
    return 0;
}

// The ride for the lane law: the entry ring to the last ring the ride's way (the game's ring links), the lane speed
// learned on an earlier ride if any (lane mods), where the ride started along it.
static void BuildRide(u32 entry, u32 last, int way, const float from[3])
{
    g_ride = RideLane();
    g_ride.entry = entry, g_ride.last = last;
    route::Lane& L = g_ride.lane;
    for (u32 cur = entry; cur && L.rings.size() < 64;)
    {
        float pos[3];
        u32 next = 0, prev = 0;
        if (!space::ObjectPos(cur, pos) || !space::LaneLinks(cur, next, prev))
            return;
        if (L.rings.empty())
            L.at.push_back(0);
        else
        {
            const float b[3] = {L.x.back(), L.y.back(), L.z.back()};
            L.at.push_back(L.at.back() + Dist(b, pos));
        }
        L.rings.push_back(cur);
        L.x.push_back(pos[0]), L.y.push_back(pos[1]), L.z.push_back(pos[2]);
        if (cur == last)
            break;
        cur = way > 0 ? next : prev;
    }
    if (L.rings.size() < 2 || L.rings.back() != last)
        return;
    L.speed = route::LearnedLaneSpeed(entry);
    g_ride.fromS = std::min(0.0f, L.Along(from)); // a start behind the entry ring's plane: the ramp from there
    g_ride.ok = true;
}

static void RecordRide(const float me[3], float eta); // the recorder's ride rows (below ArrivalRecord)
bool Lane(LaneRun& out)
{
    out = LaneRun();
    space::Pilot p;
    const bool flying = space::ReadPilot(p);
    const bool on = flying && p.lane && p.laneExit;
    // edge: a ride that ended away from its last ring, not by the player's free flight (op 19 at once: docs)
    if (g_edges.lane && !on && flying && g_edges.laneLast && p.op != ai::OpFreeFlight)
    {
        float last[3];
        if (space::ObjectPos(g_edges.laneLast, last) && Dist(p.pos, last) > 2000)
            g_edges.laneEnded = Now();
    }
    // the ship's server position: on a lane the client's copy (Pilot::pos) lags and jumps (the progress read 0.10 ->
    // 0.05 -> 0.20 -> 0.15 and the ETA half the ride's real length); the server moves it smoothly
    float me[3] = {};
    if (on && !space::ObjectPos(space::PlayerShipId(), me))
        memcpy(me, p.pos, sizeof(me));
    if (on && !g_edges.lane) // a new ride
    {
        g_edges.laneTotal = 0, g_edges.laneRings = 0, g_edges.laneWay = 0;
        memcpy(g_edges.laneFrom, me, sizeof(me));
        g_ride = RideLane();
    }
    g_edges.lane = on;
    if (!on)
    {
        g_edges.laneLast = 0;
        return false;
    }
    LaneCache& lc = g_lane;
    if (!lc.ok || lc.exit != p.laneExit || lc.entry != p.laneEntry)
    {
        perf::Scope scope("hudinfo lane");
        lc = LaneCache();
        lc.entry = p.laneEntry, lc.exit = p.laneExit;
        // the direction: from the entry ring toward the exit ring (the exit = the ring last passed; it reads the entry
        // ring itself for the whole first leg: then the way the ship has moved since the ride started, FirstLegWay;
        // until it has, HUD 2 counts by itself, hud2_data.cpp; docs\FREELANCER_RE.md "The trade lane run")
        u32 next = 0, prev = 0;
        int dir = 0; // 1 via next_ring, -1 via prev_ring
        // (the entry ring stays the ring entered while the exit advances: walk each way from it to the exit)
        for (int way = 1; p.laneEntry != p.laneExit && !dir && way >= -1; way -= 2)
            for (u32 cur = p.laneEntry, steps = 0; cur && steps < 64 && space::LaneLinks(cur, next, prev); ++steps)
            {
                cur = way > 0 ? next : prev;
                if (cur == p.laneExit)
                {
                    dir = way;
                    break;
                }
            }
        if (!dir && p.laneEntry == p.laneExit)
            dir = g_edges.laneWay ? g_edges.laneWay : FirstLegWay(p.laneEntry, g_edges.laneFrom, me);
        if (!dir)
            return false; // the first frames of a ride (or an unexpected chain): no run yet
        g_edges.laneWay = dir;
        for (u32 cur = p.laneExit; cur && lc.rings.size() < 64;)
        {
            float pos[3];
            if (!space::ObjectPos(cur, pos) || !space::LaneLinks(cur, next, prev))
                break;
            lc.rings.push_back(cur);
            lc.pos.push_back(P3{{pos[0], pos[1], pos[2]}});
            cur = dir > 0 ? next : prev;
        }
        for (size_t i = 1; i < lc.pos.size(); ++i)
            lc.tail += Dist(lc.pos[i - 1].v, lc.pos[i].v);
        lc.last = lc.rings.empty() ? 0 : lc.rings.back();
        lc.ok = !lc.rings.empty();
        // the lane's direction at the exit ring: toward the next ring, else from the ring before it (the last leg)
        float from[3];
        if (lc.pos.size() >= 2)
            for (int k = 0; k < 3; ++k)
                lc.dir[k] = lc.pos[1].v[k] - lc.pos[0].v[k];
        else if (lc.ok && space::LaneLinks(lc.rings[0], next, prev) && space::ObjectPos(dir > 0 ? prev : next, from))
            for (int k = 0; k < 3; ++k)
                lc.dir[k] = lc.pos[0].v[k] - from[k];
        const float n = std::sqrt(lc.dir[0] * lc.dir[0] + lc.dir[1] * lc.dir[1] + lc.dir[2] * lc.dir[2]);
        for (float& c : lc.dir)
            c = n > 1 ? c / n : 0; // unknown: along = 0, the tail alone
    }
    if (!lc.ok)
        return false;
    g_edges.laneLast = lc.last;
    out.ringsLeft = static_cast<int>(lc.rings.size());
    // the destination: the last ring's tradelane_space_name (the system file names the place at each end of a lane;
    // the rings between carry none)
    const SystemData& sd = SystemOf(p.system);
    const auto it = sd.laneNames.find(lc.last);
    if (it != sd.laneNames.end())
        out.toward = IdsText(it->second);
    // along the lane, not straight to the exit ring: the exit ring is the one the ship last passed (a straight distance
    // then grew: the progress stepped back 0.33 -> 0.25 at every ring); a ring behind the ship no longer counts
    const float* r0 = lc.pos[0].v;
    const float along = (r0[0] - me[0]) * lc.dir[0] + (r0[1] - me[1]) * lc.dir[1] + (r0[2] - me[2]) * lc.dir[2];
    const float left = std::max(0.0f, along + lc.tail);
    // (on the first leg the ring behind is the entry ring, whichever side of its plane the ride started on)
    if ((along < 0 || lc.exit == lc.entry) && out.ringsLeft > 1)
        --out.ringsLeft;
    // the ride's length and ring count, fixed at its first full read (the entry ring to the last)
    if (g_edges.laneRings <= 0)
    {
        float entry[3];
        g_edges.laneRings = out.ringsLeft;
        g_edges.laneTotal = space::ObjectPos(lc.entry, entry) ? Dist(entry, lc.pos[0].v) + lc.tail : left;
    }
    out.ringsTotal = std::max(g_edges.laneRings, out.ringsLeft);
    if (g_edges.laneTotal > 0)
        out.progress = std::clamp(1.0f - left / g_edges.laneTotal, 0.0f, 1.0f);
    // the time left by the game's lane law (route::Law: Common.dll's LaneAction constants - the ramp from the ride's
    // start, the lane speed, the last segment slowing to the exit speed, the end phase to free flight) at the ship's
    // place along the ride. GitHub 96: the ride's top position-delta speed read ~3,100 m/s against 2,500 and the ramp
    // and the slow last leg were left out (the ETA showed 60-70 % of the time left).
    if (!g_ride.ok || g_ride.entry != lc.entry || g_ride.last != lc.last)
        BuildRide(lc.entry, lc.last, g_edges.laneWay, g_edges.laneFrom);
    if (g_ride.ok)
        out.eta = route::RideTimeLeft(route::Law(), g_ride.lane, g_ride.fromS, g_ride.lane.Along(me));
    RecordRide(me, out.eta);
    return true;
}
const route::Lane* Ride() { return g_edges.lane && g_ride.ok ? &g_ride.lane : nullptr; }

// A jump gate's or hole's object (CSimple::get_type JumpGate 1 << 6, JumpHole 1 << 11)
static bool IsJumpObject(u32 id)
{
    u32 type = 0, cls = 0;
    return id && ObjectType(id, type, cls) && (type & ((1u << 6) | (1u << 11))) != 0;
}
// A solar's box in its own axes: CObject::get_surface_extents (IObjInspectImpl::get_archetype_extents reads it, Freelancer-
// Decomp common_iobjinspectimpl.cpp 206). The slot from CObject's exported vtable (CSolar's names no such method), called
// through the object's own vtable.
static hk::Virtual g_objExtents{"common.dll", "??_7CObject@@6B@", "?get_surface_extents@CObject@@UBE_NAAVVector@@0@Z"};
static bool SolarExtents(u32 id, float mn[3], float mx[3])
{
    typedef bool(__fastcall * Fn)(void*, void*, float*, float*);
    const Fns& f = F();
    if (!id || !f.findObj || !f.releaseObj)
        return false;
    bool ok = false;
    __try
    {
        if (void* o = f.findObj(id, kClassSolar))
        {
            if (const Fn fn = g_objExtents.get<Fn>(o))
                ok = fn(o, nullptr, mn, mx) && std::isfinite(mn[0]) && std::isfinite(mx[0]) && mx[0] > mn[0] &&
                     mx[1] > mn[1] && mx[2] > mn[2];
            f.releaseObj(o);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        ok = false;
    }
    return ok;
}

// Debug (GitHub 96, the dock ETA's measure): the parts of ArrivalEta's last answer, printed by the `hudinfo` verb as
// `arrival`. Read only by the debug reply; the answer does not depend on it.
static arrival::Parts g_arr;
static arrival::Memo g_arrMemo;
static arrival::In g_arrLast; // ArrivalEta's last reads (a jump hole's flight at its sequence's start: Jumping)

// The recorder (`hudinfo etarec <file>` / `hudinfo etarec end`; audit 157_ E, tests\unit\arrival_replay_test.cpp): every
// refresh's reads and answer as arrival::Row, HUD 2's shown value (ArrivalShown), the first jump read, the real end
// (the harness's `end`). Nothing of it runs while it is not armed.
static struct ArrivalRec
{
    FILE* f = nullptr;
    arrival::In prev;
    bool havePrev = false, jumpSeen = false;
    double t0 = 0; // the file's clock: seconds since arming (the rows' `now` and every time in it)
    double g0 = 0; // the game clock at arming (gameclock.h): `G` rows and the `S` / `E` rows' last cell, beside the wall time
    u32 rideEntry = 0, rideLast = 0; // the ride whose lane went out as `L` (0: none yet)
    float rideFrom = -1;
    std::string raw; // the last `R` row's cells (written when they change)
} g_rec;

// The ride's inputs (route::RideTimeLeft's): `L fromS speed n` + per ring `x y z at` once per ride, then per read
// `l now atS eta` (eta -1: not built)
static void RecordRide(const float me[3], float eta)
{
    if (!g_rec.f)
        return;
    const double now = Now();
    if (g_ride.ok && (g_ride.entry != g_rec.rideEntry || g_ride.last != g_rec.rideLast || g_ride.fromS != g_rec.rideFrom))
    {
        g_rec.rideEntry = g_ride.entry, g_rec.rideLast = g_ride.last, g_rec.rideFrom = g_ride.fromS;
        const route::Lane& l = g_ride.lane;
        fprintf(g_rec.f, "L\t%.6f\t%.9g\t%.9g\t%u", now - g_rec.t0, g_ride.fromS, l.speed, static_cast<unsigned>(l.at.size()));
        for (size_t i = 0; i < l.at.size() && i < l.x.size(); ++i)
            fprintf(g_rec.f, "\t%.9g\t%.9g\t%.9g\t%.9g", l.x[i], l.y[i], l.z[i], l.at[i]);
        fputc('\n', g_rec.f);
    }
    fprintf(g_rec.f, "l\t%.6f\t%.9g\t%.9g\n", now - g_rec.t0, g_ride.ok ? g_ride.lane.Along(me) : -1.0f, eta);
    fflush(g_rec.f);
}

// The dock behaviour as read, nothing judged (`R now ok state flags facing dest intercept saved`, when it changes): what
// ai::DockPath refused, for the replay to see (GitHub 96: a fresh lane dock's goto read nothing)
static void RecordRaw(double now)
{
    ai::DockPathRead r;
    const bool ok = ai::DockPathRaw(r);
    char b[400];
    sprintf_s(b, "%d\t%d\t0x%X\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g", ok ? 1 : 0, r.state,
              r.flags, r.facing[0], r.facing[1], r.facing[2], r.dest[0], r.dest[1], r.dest[2], r.intercept[0],
              r.intercept[1], r.intercept[2], r.saved[0], r.saved[1], r.saved[2]);
    if (g_rec.raw == b)
        return;
    g_rec.raw = b;
    fprintf(g_rec.f, "R\t%.6f\t%s\n", now - g_rec.t0, b), fflush(g_rec.f);
}
static void RecLine(const char* tag, double now)
{
    if (g_rec.f)
        fprintf(g_rec.f, "%s\t%.6f\t%.6f\n", tag, now - g_rec.t0, gameclock::NowSec() - g_rec.g0), fflush(g_rec.f);
}

// Fills arrival::In from the game (each read as ArrivalEta made it before its move to arrival.cpp; the berth's port and
// bays, the box and the type only where the function can use them)
static void ReadArrival(u32 target, bool dock, arrival::In& in)
{
    in.now = Now(), in.target = target, in.dock = dock;
    in.meOk = target && space::ObjectPos(space::PlayerShipId(), in.me);
    if (!in.meOk)
        return;
    fl::Kinematics k = {};
    in.modelOk = flight::ReadModel(in.m) && fl::PlayerKinematics(k);
    memcpy(in.vel, k.vel, sizeof(in.vel));
    in.back[0] = k.rot[2], in.back[1] = k.rot[5], in.back[2] = k.rot[8];
    ai::DockPathRead dp;
    in.read = dock && fl::TargetId() == target && ai::DockPath(dp);
    if (in.read)
    {
        arrival::Dock& d = in.dp;
        d.state = dp.state, d.flags = dp.flags, d.lane = dp.lane, d.bay = dp.bay, d.points = dp.points, d.spline = dp.spline;
        d.radius = dp.radius, d.cap = dp.cap;
        memcpy(d.dest, dp.dest, sizeof(d.dest)), memcpy(d.facing, dp.facing, sizeof(d.facing));
        memcpy(d.intercept, dp.intercept, sizeof(d.intercept)), memcpy(d.saved, dp.saved, sizeof(d.saved));
        memcpy(d.sp, dp.sp, sizeof(d.sp));
    }
    in.poseOk = space::ObjectPose(target, in.c, in.rot);
    in.posOk = space::ObjectPos(target, in.pos);
    in.targetRadius = RadiusOf(target), in.shipRadius = RadiusOf(space::PlayerShipId());
    const bool lane = in.read && (in.dp.lane || in.dp.bay);
    if (in.read && !lane)
        in.extOk = SolarExtents(target, in.mn, in.mx);
    if (!in.read)
    {
        u32 cls = 0;
        in.typeOk = ObjectType(target, in.type, cls);
    }
    if (in.read && !lane && !(in.dp.flags & 0x800))
    {
        in.portIndex = -1;
        in.portOk = ai::DockPort(in.port, in.portIndex);
        for (const space::DockBay& b : space::TargetDockBays())
        {
            arrival::Bay y;
            y.index = b.index, y.type = b.type, y.radius = b.radius;
            memcpy(y.mount, b.mount, sizeof(y.mount)), memcpy(y.p1, b.p1, sizeof(y.p1)), memcpy(y.p2, b.p2, sizeof(y.p2));
            in.bays.push_back(y);
        }
    }
}

// The countdown itself: arrival::Eta (core\game\arrival.cpp) on this refresh's reads
float ArrivalEta(u32 target, bool dock)
{
    arrival::In in;
    ReadArrival(target, dock, in);
    arrival::Parts parts;
    const float eta = arrival::Eta(in, g_arrMemo, parts);
    if (eta >= 0)
        g_arr = parts;
    g_arrLast = in;
    if (g_rec.f && target)
    {
        arrival::In rel = in; // the file's clock
        rel.now -= g_rec.t0;
        if (dock)
            RecordRaw(in.now);
        fputs(arrival::Row(rel, g_rec.havePrev ? &g_rec.prev : nullptr, eta).c_str(), g_rec.f);
        g_rec.prev = rel, g_rec.havePrev = true;
        // `G wall game dist`: this read's game clock beside its wall time, and the distance ship - target (-1: unread)
        const float dist = in.meOk && in.posOk ? geom::Dist(in.me, in.pos) : -1.0f;
        fprintf(g_rec.f, "G\t%.6f\t%.6f\t%.9g\n", rel.now, gameclock::NowSec() - g_rec.g0, dist), fflush(g_rec.f);
    }
    return eta;
}

void ArrivalShown(int kind, float raw, float shown, bool cine)
{
    if (g_rec.f)
        fprintf(g_rec.f, "S\t%.6f\t%d\t%.9g\t%.9g\t%d\t%.6f\n", Now() - g_rec.t0, kind, raw, shown, cine ? 1 : 0,
                gameclock::NowSec() - g_rec.g0),
            fflush(g_rec.f);
}

// The queue's wait (QueueWait): each holder's own calculator memo (by ship; dropped with its entry), its last recorded
// row (the `N` rows' cells left empty when unchanged), and the last answer for the debug verb
static struct QueueState
{
    std::unordered_map<u32, arrival::Memo> memo;
    std::unordered_map<u32, dockq::Track> track; // each holder's reads from the refresh before (dockq::Released)
    std::unordered_map<u32, arrival::In> recPrev;
    std::string why = "-";
    float seconds = -1, bound = -1; // the estimate (shown or not)
    bool shown = false;              // dockq::Wait::shown: the countdown counts it
    double at = 0;
    struct Seen
    {
        float pos[3] = {};
        double game = -1;
    };
    std::unordered_map<u32, Seen> probePrev; // the `P` rows' position step: each holder's last one
} g_queue;

// The recorder's `P` row per holder (dock_queue's probes, to explain a disturbance; nothing reads it back but the
// analysis): `P now game ship hull arch avoid contact near nearDist nearArch nearSpeed step dt name` - its hull (0..1,
// -1 unread), shiparch id, obstacle avoidance (dockq::ReadAvoidance: active 0 / 1, -1 unread; the contact's id), the
// nearest other ship of the system (id, m from the holder's centre, its shiparch id and speed; 0 -1 none), the speed
// its centre's step since its last `P` row gives on the game clock (`dt` s; -1 none: compare with its velocity), its
// pilot's name as the comm caption gives it.
static void RecordProbes(const std::vector<dockq::Holder>& hs, double t, double game)
{
    if (!g_rec.f || hs.empty())
        return;
    const std::vector<space::Contact> cs = space::Contacts();
    for (const dockq::Holder& h : hs)
    {
        const u32 ship = h.e.ship;
        float hull = -1, nearD = -1, nearV = -1;
        u32 arch = 0, nearId = 0, nearArch = 0; // (not `near`: a Windows macro)
        for (const space::Contact& c : cs)
        {
            if (!c.ship)
                continue;
            if (c.id == ship)
            {
                hull = c.health, arch = c.arch;
                continue;
            }
            if (!h.in.meOk)
                continue;
            const float d = geom::Dist(c.pos, h.in.me);
            if (nearD < 0 || d < nearD)
                nearD = d, nearId = c.id, nearArch = c.arch;
        }
        space::ShipMotion mo;
        if (nearId && space::ShipMotionOf(nearId, mo) && mo.ok)
            nearV = mo.speed;
        int avoid = -1;
        u32 contact = 0;
        dockq::ReadAvoidance(ship, avoid, contact);
        float step = -1, dt = -1;
        auto& prev = g_queue.probePrev[ship];
        if (h.in.meOk && prev.game >= 0 && game > prev.game)
            dt = static_cast<float>(game - prev.game), step = geom::Dist(h.in.me, prev.pos) / dt;
        if (h.in.meOk)
            memcpy(prev.pos, h.in.me, sizeof(prev.pos)), prev.game = game;
        std::string name;
        for (wchar_t w : space::SpeakerName(ship))
            name += w >= 32 && w < 127 ? static_cast<char>(w) : '_';
        fprintf(g_rec.f, "P\t%.6f\t%.6f\t%u\t%.4f\t%u\t%d\t%u\t%u\t%.9g\t%u\t%.9g\t%.9g\t%.9g\t%.60s\n", t, game, ship, hull,
                arch, avoid, contact, nearId, nearD, nearArch, nearV, step, dt, name.empty() ? "-" : name.c_str());
    }
}

float QueueWait(u32 target)
{
    const double now = Now();
    dockq::Observe(); // (the formation memory's look first: an entry new since the frame's look is read now)
    const dockq::Lists l = dockq::Read();
    dockq::Queue q;
    dockq::Wait w;
    std::vector<dockq::Holder> hs;
    std::vector<dockq::Release> rs;
    const char* why = l.ok ? dockq::Holders(l, space::PlayerShipId(), dockq::Terminals(target), dockq::kBerths, q)
                           : "the dock queues are unread";
    if (!why && q.mine.target != target)
        why = "queued at another target";
    if (!why)
    {
        std::unordered_map<u32, arrival::Memo> memo;
        std::unordered_map<u32, dockq::Track> track;
        const double game = gameclock::NowSec();
        for (const dockq::Entry& e : q.holders)
        {
            dockq::Holder h;
            dockq::ReadHolder(e, h);
            // (the game clock as the recorder writes it: the replay's Track sees the same steps)
            h.game = g_rec.f ? std::round((game - g_rec.g0) * 1e6) / 1e6 : game;
            // the target's own reads: our dock's of this refresh (ArrivalEta ran first: the same object)
            arrival::In& in = h.in;
            const arrival::In& us = g_arrLast;
            if (us.target == e.target && now - us.now < 0.5)
            {
                in.poseOk = us.poseOk, in.posOk = us.posOk, in.extOk = us.extOk, in.typeOk = us.typeOk, in.type = us.type;
                memcpy(in.c, us.c, sizeof(in.c)), memcpy(in.rot, us.rot, sizeof(in.rot)), memcpy(in.pos, us.pos, sizeof(in.pos));
                memcpy(in.mn, us.mn, sizeof(in.mn)), memcpy(in.mx, us.mx, sizeof(in.mx));
                in.targetRadius = us.targetRadius;
            }
            in.shipRadius = RadiusOf(e.ship);
            // the formation memory (dockq::FormationMemory): a wait only for an entry seen apart from any formation at
            // its first appearance - a follower whose leader has gone reads as no follower but still flies behind it
            // (dock_queue runs q2 / q6, 29 Nov 2026: such holders read 16-21 s off by the calculator, 8.95 s by the
            // line while turning onto it); the rest keep the words. Recorded so: the `H` row's follower cell.
            if (h.follower || h.followers > 0)
                dockq::RememberFormation(e);
            else if (const char* seen = dockq::FormationMemory::Why(dockq::Remembered(e)))
                h.follower = true, h.seen = seen;
            const auto it = g_queue.memo.find(e.ship);
            arrival::Memo& m = memo[e.ship] = it != g_queue.memo.end() ? it->second : arrival::Memo{};
            const auto tt = g_queue.track.find(e.ship);
            dockq::Track& tr = track[e.ship] = tt != g_queue.track.end() ? tt->second : dockq::Track{};
            rs.push_back(dockq::Released(h, l.clock, l.kick, m, &tr));
            hs.push_back(h);
        }
        g_queue.memo.swap(memo);
        g_queue.track.swap(track);
        w = dockq::WaitOf(q, rs);
        why = w.why;
    }
    else
        g_queue.memo.clear(), g_queue.track.clear();
    // our own leg: a hole's jump starts at the grant, not at the goto's end (arrival::HoldQueued; the replay holds it at
    // each `Q` row on that refresh's own row's clock)
    if (g_arrLast.target == target && g_arrMemo.firstOf == target && now - g_arrLast.now < 0.5)
        arrival::HoldQueued(g_arrMemo, g_arrLast.now);
    g_queue.why = why ? why : "-", g_queue.seconds = w.seconds, g_queue.bound = w.bound, g_queue.at = now;
    g_queue.shown = w.shown;
    if (g_rec.f) // the recorder: each holder's reads and release, then the wait
    {
        const double t = now - g_rec.t0, game = gameclock::NowSec() - g_rec.g0;
        for (size_t i = 0; i < hs.size(); ++i)
        {
            arrival::In rel = hs[i].in;
            rel.now -= g_rec.t0;
            const auto prev = g_queue.recPrev.find(hs[i].e.ship);
            std::string row = arrival::Row(rel, prev != g_queue.recPrev.end() ? &prev->second : nullptr, rs[i].est);
            row[0] = 'N';
            fputs(dockq::HolderRow(t, game, hs[i], rs[i]).c_str(), g_rec.f); // (its ship first: the `N` row's cells are
            fputs(row.c_str(), g_rec.f);                                     // that ship's row before)
            g_queue.recPrev[hs[i].e.ship] = rel;
        }
        RecordProbes(hs, t, game);
        dockq::Wait rw = w;
        rw.why = why;
        fputs(dockq::WaitRow(t, game, l, q, rw).c_str(), g_rec.f);
        fflush(g_rec.f);
    }
    return w.shown ? w.seconds : -1; // (an estimate of a kind not yet proven: recorded, the words shown)
}

bool QueuePredicted(u32 target)
{
    // our own dock's reads of this refresh (ArrivalEta ran first): a jump gate's dock (its goto flies to the dock point:
    // docs\game\combat.md "Every dock kind"), the request imminent. Not a lane ring: its state 2 on the far side is a
    // ~12 s move (combat.md "State 6 of a lane ring") while ring terminals free within seconds - no recorded leg yet
    const arrival::In& us = g_arrLast;
    const double now = Now();
    if (!target || us.target != target || now - us.now >= 0.5 || !us.read || !us.meOk || !us.dp.bay || us.dp.lane)
        return false;
    const float toDest = geom::Dist(us.me, us.dp.dest), speed = geom::Len(us.vel);
    const bool imminent = dockq::Imminent(us.dp.state, toDest, speed);
    // (the lists read on every refresh of the approach, imminent or not: our waiting entry, once in, is the game's own
    // answer before HUD 2 has it - dockq::Foretell)
    dockq::Queue q;
    bool ours = false;
    if (imminent)
        dockq::Observe(); // (the formation memory's look, as QueueWait's)
    const dockq::Lists l = dockq::Read();
    const char* why = dockq::Foretell(l, space::PlayerShipId(), target, dockq::Terminals(target), dockq::kBerths,
                                      imminent, q, ours);
    if (g_rec.f) // `p now game state toDest speed imminent fit holders predicted why` (the replay drives the words by it)
    {
        const double t = now - g_rec.t0, game = gameclock::NowSec() - g_rec.g0;
        if (!why)
        {
            std::vector<dockq::Holder> hs;
            for (const dockq::Entry& e : q.holders)
            {
                dockq::Holder h;
                dockq::ReadHolder(e, h);
                hs.push_back(h);
            }
            RecordProbes(hs, t, game);
        }
        fprintf(g_rec.f, "p\t%.6f\t%.6f\t%d\t%.9g\t%.9g\t%d\t%u\t%u\t%d\t%.120s\n", t, game, us.dp.state, toDest, speed,
                imminent ? 1 : 0, static_cast<u32>(q.fit.size()), static_cast<u32>(q.holders.size()), why ? 0 : 1,
                why ? why : ours ? dockq::kOursQueued : "-");
        fflush(g_rec.f);
    }
    return !why;
}

// `hudinfo etarec <file>`: arms the recorder (a new file; the memo as it stands), `hudinfo etarec end`: the real end, closed
static std::string ArrivalRecord(const std::string& rest)
{
    const double now = Now();
    if (rest == "end" || rest == "off")
    {
        if (!g_rec.f)
            return "etarec: not armed";
        if (rest == "end")
            RecLine("E", now);
        fclose(g_rec.f);
        g_rec.f = nullptr;
        return "etarec: closed";
    }
    if (g_rec.f)
        fclose(g_rec.f), g_rec.f = nullptr;
    if (fopen_s(&g_rec.f, rest.c_str(), "wb") != 0 || !g_rec.f)
        return "etarec: cannot write " + rest;
    g_rec.t0 = now, g_rec.g0 = gameclock::NowSec(), g_rec.havePrev = false, g_rec.jumpSeen = false;
    g_rec.rideEntry = g_rec.rideLast = 0, g_rec.rideFrom = -1, g_rec.raw.clear();
    g_queue.recPrev.clear(), g_queue.probePrev.clear(); // (each holder's first `N` row whole)
    arrival::Memo m = g_arrMemo; // on the file's clock
    m.firstAt -= now, m.lastAt -= now, m.stateAt -= now, m.gotoEndAt -= now;
    fprintf(g_rec.f, "# arrival/1\n");
    fputs(arrival::MemoLine(m).c_str(), g_rec.f);
    fprintf(g_rec.f, "D\t0\t0\t%u\t-\t%d\n", g_dock.seq, g_dock.response); // (the answers as they stand at arming)
    fflush(g_rec.f);
    return "etarec: recording";
}

// A jump (verified 25 Oct 2026, SaveC703, New York -> California): the player docks with the gate - the dock request,
// the queue, the grant and the approach are an ordinary dock (Docking() reports them) - then the docking sequence starts
// (the port held, control excluded: the jump_out effect), the ship enters the tunnel (the port still held), the system
// changes, and CShip::is_jumping reads true only for the jump-in at the far end. The jump runs from the sequence's start
// for the gate's jump_effect times (space::JumpSeconds), the destination fixed at its start (the gate is not in the new
// system).
// The jump's real end (GitHub 96, measured 17 Nov 2026, New York -> Colorado, two runs, docs\FREELANCER_RE.md "Docking and
// jumps"): the system changes 1.4-1.7 s before the effect times end and the jump-in (is_jumping, ~1 s) ends 3.8-3.9 s
// after the system change - 14.65-14.9 s from the sequence's start against 12.5 s of effect times. The countdown runs
// to the system change (expected kJumpChangeEarly before the effect times end), then re-anchors there: kJumpInAfterChange
// left (arrival::JumpLeft). Whatever a slower load adds, 0:00 never shows before the jump-in has really ended (0:01 held).
static constexpr float kJumpTimeout = 15.0f; // past every expected part: the jump is over whatever was not read
bool Jumping(Jump& out)
{
    out = Jump();
    space::Pilot p;
    if (!space::ReadPilot(p))
    {
        g_edges.jumping = false;
        return false;
    }
    u32 port = 0;
    int index = -1;
    const bool held = ai::DockPort(port, index) && port;
    const u32 dockTarget = held ? port : (p.op == ai::OpDock ? p.target : 0);
    // the player's own dock maneuver starts it (a load into space also reads a held port and is_jumping for ~10 s:
    // that is the jump-in alone)
    bool sequence = dockTarget && (p.op == ai::OpDock || g_edges.jumping) && IsJumpObject(dockTarget) &&
                    (held || space::PlayerControlExclusion() == 4);
    const double now = Now();
    // the jump's own times on the game clock (GitHub 96, 28 Nov 2026: J to the jump-in's end 14.63-14.78 s of game time
    // on 8 gate legs of runs n96b / n96c, 15.4-19.7 s of wall time where `fixeddt` drew under 60 fps; counted on the wall
    // the gate's countdown read up to 5 s short). It stands still through a pause, as the jump does.
    const double game = gameclock::NowSec();
    if (g_edges.jumping)
    {
        if (!g_edges.jumpArrived && Mem<u32>(exe::PlayerSystem) != g_edges.jumpFrom)
            g_edges.jumpArrived = game;
        if (g_edges.jumpArrived && p.jumping)
            g_edges.jumpInSeen = true;
        // the jump-in over (or long overdue): the jump has ended; the far gate's port still held is its tail, not a
        // sequence of its own
        if (g_edges.jumpArrived && ((g_edges.jumpInSeen && !p.jumping) || game - g_edges.jumpArrived >= kJumpTimeout))
            sequence = false;
    }
    else if (g_edges.jumpTail)
        sequence = false; // the far gate's tail after the jump: no new jump until the maneuver lets go
    if (sequence && !g_edges.jumping)
    {
        g_edges.jumpStart = game;
        g_edges.jumpGate = dockTarget;
        g_edges.jumpTotal = space::JumpSeconds(dockTarget);
        // a hole: its flight in from the dock's last read (the approach's, at most half a second old)
        g_edges.jumpFlight = g_arrLast.target == dockTarget && now - g_arrLast.now < 0.5 ? arrival::HoleFlight(g_arrLast) : -1;
        g_edges.jumpToward = SystemNameOf(JumpTargetSystem(dockTarget));
        g_edges.jumpFrom = Mem<u32>(exe::PlayerSystem);
        g_edges.jumpArrived = 0, g_edges.jumpInSeen = false;
    }
    const double since = game - g_edges.jumpStart;
    // the tunnel and the jump-in: until the system has changed and the jump-in read is_jumping and let go of it (the
    // effect times alone ran out ~1 s before the jump-in started: the chip blinked off)
    const bool running = g_edges.jumping && g_edges.jumpTotal > 0 &&
                         (g_edges.jumpArrived ? (!g_edges.jumpInSeen || p.jumping) && game - g_edges.jumpArrived < kJumpTimeout
                                              : since < g_edges.jumpTotal + kJumpTimeout);
    const bool on = sequence || p.jumping || running;
    const bool wasJumping = g_edges.jumping;
    g_edges.jumping = on && (sequence || g_edges.jumping); // an is_jumping alone (no sequence seen): jump-in only
    // after the jump-in the ship still holds the far gate's port in a dock maneuver for a few seconds (read as "dock
    // granted" at the arrival): that tail belongs to the jump, until the maneuver lets go
    if (wasJumping && !g_edges.jumping)
        g_edges.jumpTail = true;
    if (!held && p.op != ai::OpDock)
        g_edges.jumpTail = false;
    if (!on)
        return false;
    if (g_edges.jumping)
    {
        if (g_edges.jumpTotal > 0) // 0:00 only once the jump-in has ended (the tail below)
            out.secondsLeft = arrival::JumpLeft(g_edges.jumpTotal, static_cast<float>(since),
                                                g_edges.jumpArrived ? static_cast<float>(game - g_edges.jumpArrived) : -1.0f,
                                                g_edges.jumpFlight);
        out.toward = g_edges.jumpToward;
    }
    else if (g_edges.jumpTail)
        out.secondsLeft = 0, out.toward = g_edges.jumpToward; // the jump-in outlasting the effect times by a moment
    else
        out.toward = SystemName(); // the jump-in seen without its start (a load into it): where the ship arrives
    if (g_rec.f && !g_rec.jumpSeen) // the recorder: a gate's / hole's approach ends at the first jump read
        g_rec.jumpSeen = true, RecLine("J", now);
    if (g_rec.f) // the jump's reads (`j`: running, total, since the start, since the system change or -1, the jump-in
                 // read, is_jumping now, the answer, a hole's flight or -1, the game clock; since and the change on it)
                 // for the replay (arrival::JumpLeft)
        fprintf(g_rec.f, "j\t%.6f\t%d\t%.9g\t%.9g\t%.9g\t%d\t%d\t%.9g\t%.9g\t%.6f\n", now - g_rec.t0, g_edges.jumping ? 1 : 0,
                g_edges.jumpTotal, static_cast<float>(since),
                g_edges.jumpArrived ? static_cast<float>(game - g_edges.jumpArrived) : -1.0f, g_edges.jumpInSeen ? 1 : 0,
                p.jumping ? 1 : 0, out.secondsLeft, g_edges.jumpFlight, game - g_rec.g0),
            fflush(g_rec.f);
    return true;
}

void SetDockReply(u32 seq, u32 kind, u32 response)
{
    if (!g_dock.fed)
    {
        g_dock.fed = true, g_dock.seq = seq; // answers from before the first call are history
        return;
    }
    if (seq == g_dock.seq)
        return;
    g_dock.seq = seq;
    if (g_rec.f) // `D now game seq kind response`: each server dock answer as it comes (the request's own timing)
        fprintf(g_rec.f, "D\t%.6f\t%.6f\t%u\t%u\t%u\n", Now() - g_rec.t0, gameclock::NowSec() - g_rec.g0, seq, kind, response),
            fflush(g_rec.f);
    if (kind == 0)
    {
        if (g_dock.response == 3 && response == 4) // the recorder: the queue's real end (the grant, "now cleared")
            RecLine("W", Now());
        g_dock.response = static_cast<int>(response);
    }
}

bool Docking(Dock& out)
{
    out = Dock();
    space::Pilot p;
    if (!space::ReadPilot(p))
        return false;
    u32 port = 0;
    int index = -1;
    const bool held = ai::DockPort(port, index) && port;
    if (p.op != ai::OpDock && !held)
    {
        g_dock.response = -1; // the next dock starts without an answer
        return false;
    }
    if (p.lane || p.jumping)
        return false; // the dock maneuver's lane ride / jump: Lane() / Jumping()
    Jump j;
    if (Jumping(j) || g_edges.jumpTail)
        return false; // a gate's docking sequence, tunnel and arrival are the jump
    if (space::PlayerControlExclusion() == 4)
        out.state = 4;
    else if (held || g_dock.response == 4)
        out.state = 3;
    else if (g_dock.response == 3)
        out.state = 2;
    else
        out.state = 1;
    if (held && index >= 0)
        out.bay = index;
    return true;
}

bool CruiseDisrupted(float withinSeconds)
{
    const Fns& f = F();
    // the lane: a ride that ended short of its last ring (sampled by Lane())
    LaneRun run;
    Lane(run);
    if (g_edges.laneEnded >= 0 && Now() - g_edges.laneEnded <= withinSeconds)
        return true;
    // the cruise engine: EngageCruise(false, disrupted) sets the charge clock to -CRUISE_DISRUPT_TIME; it counts up to 0
    void* e = PlayerEngine();
    if (!e || !f.disruptTime)
        return false;
    const float elapsed = Guard(f.cruiseElapsed, e, 0.0f);
    const float t = ReadF32(reinterpret_cast<uintptr_t>(f.disruptTime), 0);
    return elapsed < 0 && t + elapsed <= withinSeconds;
}

float CruiseDisruptLeft()
{
    const Fns& f = F();
    void* e = PlayerEngine();
    if (!e || !f.disruptTime)
        return 0;
    const float elapsed = Guard(f.cruiseElapsed, e, 0.0f), t = ReadF32(reinterpret_cast<uintptr_t>(f.disruptTime), 0);
    return elapsed < 0 && t > 0 ? std::min(1.0f, -elapsed / t) : 0.0f;
}

float CruiseDisruptSeconds()
{
    const Fns& f = F();
    void* e = PlayerEngine();
    if (!e || !f.disruptTime)
        return 0;
    const float elapsed = Guard(f.cruiseElapsed, e, 0.0f), t = ReadF32(reinterpret_cast<uintptr_t>(f.disruptTime), 0);
    return elapsed < 0 && t > 0 ? std::min(t, -elapsed) : 0.0f;
}

// ================================================================================================ combat
float MissileLock(u32 onlySub)
{
    space::Pilot p;
    if (!space::ReadPilot(p) || !p.target)
        return -1;
    // a missile lock is on a ship only: the guns' lock clock runs on any target (a station read 1), the game's seekers
    // home on ships (Munition seeker = LOCK)
    u32 type = 0, cls = 0;
    if (!ObjectType(p.target, type, cls) || cls != kClassShip)
        return -1;
    void* ship = PlayerShip();
    if (!ship)
        return -1;
    // every missile's time_to_lock is 0 in the game's data, so the clock alone reads 1 on any ship, behind the player too: a lock also wants the target
    // inside the seeker's range and half-angle, off the ship's nose (the screen's axes: the back axis points at the viewer)
    float c[3] = {}, radius = 0, rot[9] = {}, d[3] = {};
    if (!space::TargetBody(c, radius) || !fl::FlightScreenAxes(rot))
        return -1;
    for (int i = 0; i < 3; ++i)
        d[i] = c[i] - p.pos[i];
    const float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const float ahead = dist > 1 ? -(d[0] * rot[2] + d[1] * rot[5] + d[2] * rot[8]) / dist : 1;
    float best = -1;
    for (const space::Weapon& w : space::PlayerWeapons())
        if (w.homing && w.ammo != 0 && (!onlySub || w.subObj == onlySub)) // (active or not: a launcher on its own key is in no active group, p2p: every one read active=0)
        {
            const float clock = GunLock(EquipById(ship, w.subObj), w.projArch);
            const bool seen = dist - radius <= w.seekerRange && ahead >= cosf(w.seekerFovDeg * 0.0174533f);
            best = std::max(best, seen ? clock : std::min(clock, 0.0f));
        }
    return best;
}

bool PlayerFormation(Formation& out)
{
    out = Formation();
    const Fns& f = F();
    space::Pilot p;
    if (!space::ReadPilot(p) || !f.followers || !f.followerCount)
        return false;
    u32 ids[16];
    int n = 0;
    if (p.leader)
    {
        void* leader = FindShip(p.leader);
        if (IsShip(leader))
            n = FollowersOf(leader, ids, 16);
        Release(leader);
        out.leader = p.leader;
    }
    else
    {
        n = FollowersOf(PlayerShip(), ids, 16); // the player leads a wing
        if (n <= 0)
            return false;
        out.leader = space::PlayerShipId();
    }
    out.members.assign(ids, ids + std::max(0, n));
    return true;
}

// ================================================================================================ missions
// Freelancer shows no mission countdown: the story's timers are Cnd_Timer conditions the player never sees
// (docs\game\hud.md "HUD 2 readers").
float MissionTimer() { return -1; }

// ================================================================================================ debug
std::string Status()
{
    char b[320];
    std::ostringstream o;
    auto u8s = [](const std::wstring& w) { return text::Utf8(w); };
    o << "group " << ActiveWeaponGroup() << "\n";
    for (const WeaponInfo& w : Weapons())
    {
        sprintf_s(b, "  weapon %u \"%s\" groups=0x%X launcher=%d ammo=%d\n", w.arch, u8s(w.name).c_str(), w.groups,
                  w.launcher ? 1 : 0, w.ammo);
        o << b;
    }
    o << "system \"" << u8s(SystemName()) << "\" zone \"" << u8s(ZoneName()) << "\"\n";
    space::Pilot p;
    const u32 target = space::ReadPilot(p) ? p.target : 0;
    sprintf_s(b, "target %u \"%s\" faction \"%s\" class \"%s\" level %d player %u\n", target,
              u8s(DisplayName(target)).c_str(), u8s(FactionName(target)).c_str(), u8s(ClassName(target)).c_str(),
              Level(target), target ? space::OwnerPlayer(target) : 0);
    o << b;
    sprintf_s(b, "afterburner %d engine_killed %d credits %lld tractor %d loot_in_reach %d\n", AfterburnerOn() ? 1 : 0,
              EngineKilled() ? 1 : 0, Credits(), TractorActive() ? 1 : 0, LootInReach());
    o << b;
    LaneRun l;
    if (Lane(l))
        sprintf_s(b, "lane rings_left %d/%d toward \"%s\" eta %.1f progress %.2f\n", l.ringsLeft, l.ringsTotal,
                  u8s(l.toward).c_str(), l.eta, l.progress);
    else
        sprintf_s(b, "lane -\n");
    o << b;
    Jump j;
    if (Jumping(j))
        sprintf_s(b, "jump seconds_left %.1f toward \"%s\"\n", j.secondsLeft, u8s(j.toward).c_str());
    else
        sprintf_s(b, "jump -\n");
    o << b;
    Dock d;
    if (Docking(d))
        sprintf_s(b, "dock state %d queue %d bay %d (replies %s)\n", d.state, d.queue, d.bay,
                  g_dock.fed ? "fed" : "not fed");
    else
        sprintf_s(b, "dock - (replies %s)\n", g_dock.fed ? "fed" : "not fed");
    o << b;
    sprintf_s(b, "arrival kind=%c total=%.2f turn=%.2f run=%.2f seq=%.2f rest=%.0f short=%.0f cruiseoff=%.0f closing=%.1f "
                 "d=%.0f assigned=%d bay=%d cruise=%d\n",
              g_arr.kind, g_arr.total, g_arr.turn, g_arr.run, g_arr.seq, g_arr.rest, g_arr.shortBy, g_arr.cruiseOff,
              g_arr.closing, g_arr.d, g_arr.assigned, g_arr.index, g_arr.cruise);
    o << b;
    // (b is 320 bytes: the reason cut there)
    sprintf_s(b, "queue wait=%.2f bound=%.2f age=%.1f shown=%d why=%.200s\n", g_queue.seconds, g_queue.bound,
              g_queue.at > 0 ? Now() - g_queue.at : -1.0, g_queue.shown ? 1 : 0, g_queue.why.c_str());
    o << b;
    sprintf_s(b, "cruise_disrupted %d missile_lock %.2f mission_timer %.1f\n", CruiseDisrupted(3.0f) ? 1 : 0,
              MissileLock(), MissionTimer());
    o << b;
    Formation fm;
    if (PlayerFormation(fm))
    {
        o << "formation leader " << fm.leader << " members";
        for (u32 m : fm.members)
            o << " " << m;
        o << "\n";
    }
    else
        o << "formation -\n";
    return o.str();
}

namespace
{
// research dumps (POD-only helpers for the guarded parts)
int DumpWords(uintptr_t a, int from, int to, char* buf, size_t cap)
{
    size_t k = 0;
    for (int i = from; i < to && k + 24 < cap; i += 4)
    {
        const u32 v = ReadU32(a + i, 0xDEADDEAD);
        k += sprintf_s(buf + k, cap - k, "+%02X %08X%s", i, v, ((i - from) % 32) == 28 ? "\n" : " ");
    }
    return static_cast<int>(k);
}
u32 SystemVt3(const u8* s)
{
    typedef u32(__thiscall * IdsFn)(const void*);
    __try
    {
        return (*reinterpret_cast<IdsFn* const*>(s))[3](s);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0xFFFFFFFF;
    }
}
} // namespace

Probe& DebugProbe()
{
    static Probe p;
    return p;
}

std::string Research(const std::string& what)
{
    std::ostringstream o;
    char b[1024];
    const Fns& f = F();
    std::istringstream in(what);
    std::string op;
    in >> op;
    if (op == "etarec") // etarec <file> | end | off: the countdown's recorder (ArrivalRecord)
    {
        std::string rest;
        std::getline(in >> std::ws, rest);
        return ArrivalRecord(rest);
    }
    if (op == "probe")
    {
        Probe& p = DebugProbe();
        std::string m;
        in >> m;
        p = Probe();
        if (m != "off")
            p.mode = atoi(m.c_str());
        sprintf_s(b, "probe mode %d", p.mode);
        return b;
    }
    u32 arg = 0;
    in >> arg;
    if (op == "wg")
    {
        const uintptr_t mgr = exe::WeaponGroups.get();
        sprintf_s(b, "mgr 0x%X current0 %d\n", static_cast<u32>(mgr), CurrentGroup0());
        o << b;
        if (!mgr)
            return o.str();
        DumpWords(mgr, 0, 0x30, b, sizeof(b));
        o << b << "\n";
        const uintptr_t bg = ReadU32(mgr + kWgBegin), eg = ReadU32(mgr + kWgEnd);
        for (uintptr_t g = bg; g && g < eg && g - bg < 64; g += 4)
        {
            const uintptr_t gp = ReadU32(g);
            sprintf_s(b, "group@%08X: ", static_cast<u32>(gp));
            o << b;
            DumpWords(gp, 0, 0x14, b, sizeof(b));
            o << b << "\n";
            const uintptr_t first = ReadU32(gp + kGroupFirst), last = ReadU32(gp + kGroupLast);
            for (uintptr_t en = first; en && en < last && en - first < 0x14 * 16; en += kEntrySize)
            {
                o << "   entry ";
                DumpWords(en, 0, 0x14, b, sizeof(b));
                o << b;
                char hp[40] = {};
                const uintptr_t ptr = ReadU32(en + kEntryPtr);
                for (int i = 0; ptr && i < 39; ++i)
                {
                    const u32 w = ReadU32(ptr + i);
                    hp[i] = static_cast<char>(w & 0xFF);
                    if (!hp[i])
                        break;
                }
                o << " \"" << hp << "\"\n";
            }
        }
        HpBits rows[32];
        const int n = StoredGroups(rows, 32);
        o << "stored rows " << n << ":";
        for (int i = 0; i < n; ++i)
            o << " " << rows[i].hp << "=0x" << std::hex << rows[i].bits << std::dec;
        o << "\n";
        return o.str();
    }
    if (op == "engine")
    {
        void* raw = FirstEquip(PlayerShip(), kEquipEngine);
        void* e = PlayerEngine();
        sprintf_s(b, "engine %p (raw %p vt %08X)\n", e, raw, raw ? ReadU32(reinterpret_cast<uintptr_t>(raw)) : 0);
        o << b;
        if (!e)
            return o.str();
        sprintf_s(b, "active %d controller %d cruise %d elapsed %.2f disruptT %.2f thrusters %d\n",
                  Guard(f.equipActive, e, false) ? 1 : 0, Guard(f.engineEnabled, e, false) ? 1 : 0,
                  Guard(f.cruiseEngaged, e, false) ? 1 : 0, Guard(f.cruiseElapsed, e, 0.0f),
                  ReadF32(reinterpret_cast<uintptr_t>(f.disruptTime), -1), AfterburnerOn() ? 1 : 0);
        o << b;
        DumpWords(reinterpret_cast<uintptr_t>(e), 0, 0x60, b, sizeof(b));
        o << b;
        return o.str();
    }
    if (op == "obj") // obj <id>: type, rep, ranks, affiliation
    {
        u32 type = 0, cls = 0;
        const bool ok = ObjectType(arg, type, cls);
        const int rep = RepOf(arg);
        u32 group = 0, ids = 0;
        AffiliationIds(rep, group, ids, true);
        float rr = -1;
        int rrc = -9;
        if (rep && f.repRank)
            rrc = f.repRank(rep, rr);
        sprintf_s(b, "obj %u found %d class 0x%X type 0x%X rep %d group %u ids %u vibeRank %d repRank %.2f (rc %d)\n",
                  arg, ok ? 1 : 0, cls, type, rep, group, ids, VibeRank(rep), rr, rrc);
        o << b;
        return o.str();
    }
    if (op == "sys") // sys [id]: ISystem fields + the virtual the game's string formatter calls (vt[3])
    {
        const u32 id = arg ? arg : Mem<u32>(exe::PlayerSystem);
        const u8* s = f.getSystem ? f.getSystem(id) : nullptr;
        sprintf_s(b, "system %u at %p\n", id, s);
        o << b;
        if (!s)
            return o.str();
        DumpWords(reinterpret_cast<uintptr_t>(s), 0x40, 0x80, b, sizeof(b));
        o << b;
        sprintf_s(b, "vt[3] -> %u\n", SystemVt3(s));
        o << b;
        return o.str();
    }
    if (op == "equip") // equip <arch>: Root fields
    {
        const void* e = f.getEquipment ? f.getEquipment(arg) : nullptr;
        sprintf_s(b, "equip %u at %p ids %u\n", arg, e, EquipIds(arg));
        o << b;
        if (e)
            DumpWords(reinterpret_cast<uintptr_t>(e), 0, 0x20, b, sizeof(b)), o << b;
        return o.str();
    }
    if (op == "lock")
    {
        sprintf_s(b, "lock fields ttl +0x%X clock +0x%X\n", f.lockTimeField, f.lockClockField);
        o << b;
        void* ship = PlayerShip();
        for (const space::Weapon& w : space::PlayerWeapons())
        {
            void* eq = EquipById(ship, w.subObj);
            const bool gun = IsGun(eq);
            sprintf_s(b, "  sub %u arch %u hp %s gun %d guided %d till %.2f lock %.2f clock %.2f homing %d active %d ammo %d slot %d\n",
                      w.subObj, w.archId, w.hardpoint, gun ? 1 : 0, gun ? (Guard(f.gunGuided, eq, false) ? 1 : 0) : -1,
                      gun ? Guard(f.secondsTillLock, eq, -1.0f) : -1.0f, GunLock(eq, w.projArch),
                      gun && f.lockClockField ? ReadF32(reinterpret_cast<uintptr_t>(eq) + f.lockClockField, -1) : -1.0f,
                      w.homing ? 1 : 0, w.active ? 1 : 0, w.ammo, w.fireSlot);
            o << b;
        }
        return o.str();
    }
    if (op == "tractor")
    {
        void* t = FirstEquip(PlayerShip(), kEquipTractor);
        sprintf_s(b, "tractor %p class %d arms %d\n", t, IsTractor(t) ? 1 : 0, Guard(F().tractorArms, t, -1));
        o << b;
        return o.str();
    }
    return "usage: hudinfo [wg|engine|lock|tractor|obj <id>|sys [id]|equip <arch>]";
}

// The objective line as the game shows it: the host's copy formatted by the game's own formatter (host v24: values in,
// codes without a handler dropped - vanilla 1.1 writes "Destroy the Hostile Ships%M", 21830); with an older host the
// raw string with every format code dropped the way the formatter drops an unfilled one ('%', a letter, its digits,
// an optional 'v' digit), never shown raw.
const BannerShown& Banner()
{
    // (its window, 0x4BD170: it fades in - this byte, set at its making alone -, holds and goes; one made at the address of the last is new by it)
    constexpr u32 kFadesIn = 0x331, kText = 0x33C, kSaved = 1890, kLevel = 979;
    static BannerShown shown;
    static u32 last = 0;
    static bool faded = false;
    u32 at = 0, text = 0;
    u8 fades = 0;
    if (!exe::ObjectiveBanner.ok() || !safemem::Read(exe::ObjectiveBanner.get(), &at, 4) || !at || !safemem::Read(at + kFadesIn, &fades, 1) || !safemem::Read(at + kText, &text, 4))
        return last = 0, shown;
    std::wstring words;
    if ((at != last || (fades && !faded)) && winplates::TextOf(text, words)) // (its words set in the call that makes it; none yet: the next frame)
    {
        const auto same = [&](std::wstring s, bool whole) { // (the banner's are in capitals, without line ends)
            s.erase(std::remove(s.begin(), s.end(), L'\n'), s.end());
            s = str::Upper(whole ? s : s.substr(0, s.find(L'%')));
            return !s.empty() && (whole ? words == s : words.compare(0, s.size(), s) == 0);
        };
        ObjectiveStep step = {};
        const std::wstring line = hostcalls::ObjectiveNow(&step) ? ObjectiveLine(step.textId) : std::wstring();
        shown.words = same(line, true) ? line : words, shown.objective = !same(IdsText(kSaved), true) && !same(IdsText(kLevel), false), shown.at = flclock::WallSec(), ++shown.seq;
        last = at;
    }
    faded = fades != 0;
    return shown;
}
std::wstring ObjectiveLine(u32 textId)
{
    if (!textId)
        return L"";
    wchar_t buf[512];
    buf[0] = 0;
    if (hostcalls::g.ObjectiveText && hostcalls::g.ObjectiveText(buf, 512) && buf[0])
        return buf;
    const std::wstring raw = text::Ids(textId);
    std::wstring s;
    for (size_t i = 0; i < raw.size(); ++i)
    {
        if (raw[i] != L'%' || i + 1 >= raw.size())
        {
            s += raw[i];
            continue;
        }
        ++i; // the code letter
        while (i + 1 < raw.size() && iswdigit(raw[i + 1]))
            ++i;
        if (i + 2 < raw.size() && raw[i + 1] == L'v' && iswdigit(raw[i + 2]))
            i += 2;
    }
    std::wstring out; // spaces a dropped code left doubled / trailing
    for (wchar_t c : s)
        if (c != L' ' || (!out.empty() && out.back() != L' '))
            out += c;
    while (!out.empty() && out.back() == L' ')
        out.pop_back();
    return out;
}
} // namespace hudinfo
