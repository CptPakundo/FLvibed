// What an object around the player is shaped like, and which of its parts are hurt (space.h ShapeOf): its class and archetype, the
// game's collision groups - a ship's wing, a station's arm, each with hit points of its own - and the equipment mounted outside.
#include "space_internal.h"

#include "flexe.h"
#include "flhash.h"
#include "log.h"

#include <algorithm>

namespace space
{
namespace
{
// A CEqObj's collision groups (world_objects.h kEqObjGroups), through the class's exported calls. A group's name is its part's in
// the model's file (the group's constructor, 0x62A0180, finds the part by it).
struct GroupCalls
{
    void*(__thiscall* begin)(void* walk) = nullptr;              // ??0CArchGrpTraverser@@QAE@XZ
    void*(__thiscall* next)(void* manager, void* walk) = nullptr; // ?Traverse@CArchGroupManager@@QAEPAVCArchGroup@@AAVCArchGrpTraverser@@@Z
    float(__thiscall* health)(const void* group) = nullptr;      // ?GetRelativeHealth@CArchGroup@@QBEMXZ
    bool(__thiscall* gone)(const void* group) = nullptr;         // ?IsDestroyed@CArchGroup@@QBE_NXZ
    const char* const*(__thiscall* name)(const void* group) = nullptr; // ?Name@CArchGroup@@QBEABUCacheString@@XZ
    u16(__thiscall* id)(const void* group) = nullptr;                  // ?GetID@CArchGroup@@QBEGXZ (debug alone: none needed)
    bool ok() const { return begin && next && health && gone && name; }
};
const GroupCalls& Calls()
{
    static GroupCalls c;
    static bool done = false;
    if (!done)
        if (HMODULE m = GetModuleHandleA("common.dll"))
        {
            done = true;
            auto get = [m](const char* n) { return reinterpret_cast<void*>(GetProcAddress(m, n)); };
            c.begin = reinterpret_cast<decltype(c.begin)>(get("??0CArchGrpTraverser@@QAE@XZ"));
            c.next = reinterpret_cast<decltype(c.next)>(get("?Traverse@CArchGroupManager@@QAEPAVCArchGroup@@AAVCArchGrpTraverser@@@Z"));
            c.health = reinterpret_cast<decltype(c.health)>(get("?GetRelativeHealth@CArchGroup@@QBEMXZ"));
            c.gone = reinterpret_cast<decltype(c.gone)>(get("?IsDestroyed@CArchGroup@@QBE_NXZ"));
            c.name = reinterpret_cast<decltype(c.name)>(get("?Name@CArchGroup@@QBEABUCacheString@@XZ"));
            c.id = reinterpret_cast<decltype(c.id)>(get("?GetID@CArchGroup@@QBEGXZ"));
        }
    return c;
}
// One step of a walk, read whole or not at all: each in a guard of its own, so the lists grow as long as the object's are
enum class Step
{
    Got,
    Passed, // (nothing of it wanted)
    End,
    Failed // the game's memory could not be read
};
Step NextGroup(const GroupCalls& c, void* groups, unsigned char* walk, bool all, HurtPart& p)
{
    __try
    {
        void* g = c.next(groups, walk);
        if (!g)
            return Step::End;
        const float h = c.gone(g) ? 0.0f : c.health(g);
        const char* const* name = c.name(g);
        if (!(h >= 0) || (!(h < 1) && !all) || !name || !*name)
            return Step::Passed;
        strncpy_s(p.name, *name, _TRUNCATE), p.health = h, p.id = c.id ? c.id(g) : 0;
        return Step::Got;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return Step::Failed;
    }
}
// `step` until the list ends; false: one failed (`out`: those before it)
template <class T, class F> bool Walk(std::vector<T>& out, F step)
{
    out.clear();
    for (int i = 0; i < kMostWalked; ++i)
    {
        T one;
        const Step s = step(one);
        if (s == Step::Got)
            out.push_back(one);
        else if (s != Step::Passed)
            return s == Step::End;
    }
    return false;
}
// the parts of `obj` that are not whole, or `all` of them
bool ReadHurt(void* obj, bool all, std::vector<HurtPart>& out)
{
    const GroupCalls& c = Calls();
    if (!c.ok())
        return out.clear(), true;
    alignas(8) unsigned char walk[kWalkRoom] = {}; // CArchGrpTraverser
    c.begin(walk);
    void* groups = static_cast<unsigned char*>(obj) + kEqObjGroups;
    return Walk(out, [&](HurtPart& p) { return NextGroup(c, groups, walk, all, p); });
}
Step NextMounted(const Accessors& acc, EquipWalk& walk, ObjectShape::Mounted& m)
{
    __try
    {
        void* e = walk.Next();
        if (!e)
            return Step::End;
        const uintptr_t at = reinterpret_cast<uintptr_t>(e);
        const char* place = Mem<const char*>(at + kExternalHardpoint);
        const void* arch = acc.equipArch(e);
        const float health = acc.equipHealth(e);
        if (!place || !arch || !(health > 0))
            return Step::Passed;
        m.arch = acc.rootId(arch), m.place = flhash::CreateId(place), m.health = health, m.id = acc.equipId ? acc.equipId(e) : 0;
        m.armed = (acc.equipType(e) & kEquipClassGun) && !Mem<u8>(reinterpret_cast<uintptr_t>(arch) + kGunAutoTurret) && Mem<u8>(at + kEquipActive);
        return Step::Got;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return Step::Failed;
    }
}
// what is mounted outside on `obj` (the classes the game's target view walks and their colours: Freelancer.exe 0x4E6EC0)
bool ReadMounted(void* obj, std::vector<ObjectShape::Mounted>& out)
{
    const Accessors& acc = Acc();
    if (!acc.CanWalk() || !acc.equipType || !acc.equipHealth || !acc.equipArch || !acc.rootId)
        return out.clear(), true;
    EquipWalk walk(obj, kExternalClasses);
    return Walk(out, [&](ObjectShape::Mounted& m) { return NextMounted(acc, walk, m); });
}
bool ReadType(const Api& a, void* obj, u32& type)
{
    __try
    {
        type = a.getType ? a.getType(obj, nullptr) : 0;
        return true;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}
void* FindAs(const Api& a, u32 id, u32 cls)
{
    __try
    {
        return a.find ? a.find(id, cls) : nullptr;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return nullptr;
    }
}
} // namespace

bool ShapeOf(u32 id, ObjectShape& out)
{
    const Api& a = GetApi();
    void* obj = nullptr;
    bool ship = false;
    if (a.ok && id && InSpace())
    {
        obj = FindAs(a, id, kClassShip), ship = obj != nullptr;
        if (!obj)
            obj = FindAs(a, id, kClassSolar);
    }
    if (!obj)
        return out = ObjectShape(), false;
    if (out.id != id)
        out = ObjectShape(), out.id = id;
    u32 type = 0;
    const bool typeRead = ReadType(a, obj, type);
    const u32 arch = ObjectArch(obj);
    static std::vector<HurtPart> hurt; // (their room kept; the game's thread alone)
    static std::vector<ObjectShape::Mounted> mounted;
    const bool hurtRead = ReadHurt(obj, false, hurt), mountedRead = ReadMounted(obj, mounted);
    ClientRelease(a, obj);
    const ObjectShape::Kind kind = ship ? ObjectShape::Ship : type & kCelestial ? ObjectShape::Ball : ObjectShape::Solar;
    const bool read = typeRead && hurtRead && mountedRead && (arch || kind == ObjectShape::Ball);
    if (read)
        out.kind = kind, out.arch = arch, out.hurt.swap(hurt), out.mounted.swap(mounted);
    else if (static bool said = false; !said)
        said = true, Log("the target's shape: not read whole for %u (its type %s, archetype %08X, its parts %s, what is mounted %s): %s (logged once)", id,
                         typeRead ? "read" : "not", arch, hurtRead ? "read" : "not", mountedRead ? "read" : "not",
                         out.kind ? "what was read before stands" : "none of it shown");
    return out.kind != ObjectShape::None; // (the last whole read of this object, while there is one)
}

namespace
{
constexpr u32 kSubtargetClasses = 0x1EE0;  // (RebuildSubTargets' CEquipTraverser 0x4E4EEB)
constexpr u32 kArchIdsName = 0x14;         // Archetype::Root ids_name (the game's own test 0x4E4F14; hudinfo.cpp)
// (vt+0x58, 0x4E4F0A: CExternalEquip::IsConnected, the part still attached - CAttachedEquip's own override asks its physics part
// too; not CEquip::IsFunctioning, CEquip's slot 3: Common.dll's tables 0x639C49C / 0x639C61C / 0x639BDCC, read 21 Dec 2026)
constexpr int kIsConnectedSlot = 22;
struct SubCalls
{
    u32(__thiscall* type)(const void* group) = nullptr; // ?GetCollisionGroupType@CArchGroup@@QBEIXZ
    bool slotKnown = false; // CExternalEquip's vtable slot 22 is its IsConnected (both exported): the slot the game calls is it
};
const SubCalls& Sub()
{
    static SubCalls c;
    static bool done = false;
    if (!done)
        if (HMODULE m = GetModuleHandleA("common.dll"))
        {
            done = true;
            c.type = reinterpret_cast<decltype(c.type)>(GetProcAddress(m, "?GetCollisionGroupType@CArchGroup@@QBEIXZ"));
            const void* const* vt = reinterpret_cast<const void* const*>(GetProcAddress(m, "??_7CExternalEquip@@6B@"));
            const void* fn = reinterpret_cast<const void*>(GetProcAddress(m, "?IsConnected@CExternalEquip@@UBE_NXZ"));
            c.slotKnown = vt && fn && vt[kIsConnectedSlot] == fn;
            if (!c.slotKnown)
                Log("the target's parts to step: CExternalEquip's slot %d is not its IsConnected in this common.dll (table %p, function %p): not read",
                    kIsConnectedSlot, static_cast<const void*>(vt), fn);
        }
    return c;
}
Step NextSubGroup(const GroupCalls& c, const SubCalls& s, void* groups, unsigned char* walk, SubPart& p)
{
    __try
    {
        void* g = c.next(groups, walk);
        if (!g)
            return Step::End;
        p.id = c.id(g), p.group = true, p.health = c.gone(g) ? 0.0f : c.health(g);
        p.ids = hk::Call<u32(__cdecl*)(u32)>(exe::HudCollisionGroupTypeIds, s.type(g));
        return Step::Got;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return Step::Failed;
    }
}
Step NextSubEquip(const Accessors& acc, EquipWalk& walk, SubPart& p)
{
    __try
    {
        void* e = walk.Next();
        if (!e)
            return Step::End;
        typedef bool(__thiscall * ConnectedFn)(const void*);
        const ConnectedFn connected = reinterpret_cast<ConnectedFn>(Mem<const void* const*>(reinterpret_cast<uintptr_t>(e))[kIsConnectedSlot]);
        const void* arch = acc.equipArch(e);
        if (!connected(e) || !arch || !Mem<u32>(reinterpret_cast<uintptr_t>(arch) + kArchIdsName))
            return Step::Passed;
        p.id = acc.equipId(e), p.group = false, p.arch = acc.rootId(arch), p.health = acc.equipHealth(e);
        return Step::Got;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return Step::Failed;
    }
}
} // namespace

bool SubtargetParts(u32 id, std::vector<SubPart>& out)
{
    out.clear();
    const Api& a = GetApi();
    const GroupCalls& c = Calls();
    const SubCalls& s = Sub();
    const Accessors& acc = Acc();
    if (!a.ok || !id || !InSpace() || !c.ok() || !c.id || !s.type || !s.slotKnown || !exe::HudCollisionGroupTypeIds.ok() || !acc.CanWalk() ||
        !acc.equipArch || !acc.equipId || !acc.rootId || !acc.equipHealth)
        return false;
    void* obj = FindAs(a, id, kClassShip);
    if (!obj)
        obj = FindAs(a, id, kClassSolar);
    if (!obj)
        return false;
    std::vector<SubPart> groups, equipment;
    alignas(8) unsigned char walk[kWalkRoom] = {}; // CArchGrpTraverser (its constructor: the byte 1, as the game's 0x4E4E2E)
    c.begin(walk);
    void* manager = static_cast<unsigned char*>(obj) + kEqObjGroups;
    bool read = Walk(groups, [&](SubPart& p) { return NextSubGroup(c, s, manager, walk, p); });
    if (read)
    {
        EquipWalk ew(obj, kSubtargetClasses);
        read = Walk(equipment, [&](SubPart& p) { return NextSubEquip(acc, ew, p); });
    }
    ClientRelease(a, obj);
    if (!read)
        return false;
    // (the panel's std::map by sub-object id: one entry an id, the equipment's put in after the groups')
    for (const std::vector<SubPart>* list : {&groups, &equipment})
        for (const SubPart& p : *list)
        {
            auto at = std::lower_bound(out.begin(), out.end(), p.id, [](const SubPart& q, u16 v) { return q.id < v; });
            if (at != out.end() && at->id == p.id)
                *at = p;
            else
                out.insert(at, p);
        }
    return true;
}

std::string GroupsText(u32 id)
{
    const Api& a = GetApi();
    void* obj = a.ok && id ? ClientFind(a, id, true) : nullptr;
    if (!obj)
        return "no such ship or solar";
    std::vector<HurtPart> parts;
    const bool read = ReadHurt(obj, true, parts);
    ClientRelease(a, obj);
    std::string s = "groups " + std::to_string(parts.size()) + (read ? "" : ", then a read failed");
    for (const HurtPart& p : parts)
        s += "\nid=" + std::to_string(p.id) + " part=" + p.name + " health=" + std::to_string(p.health);
    return s;
}
} // namespace space
