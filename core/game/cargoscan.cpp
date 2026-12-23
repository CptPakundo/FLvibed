// FLvibed - what the player's last cargo scan found (cargoscan.h): a pass-through on IObjInspectImpl::scan_cargo's slot.
#include "cargoscan.h"

#include "fldll.h"
#include "flexe.h"
#include "game/world_objects.h"
#include "log.h"

#include <windows.h>

namespace cargoscan
{
// int scan_cargo(IObjRW* target, EquipDescVector& out) const (thiscall; 0: scanned, the list in `out`). EquipDescVector: a
// std::vector<EquipDesc> after one word (scan_cargo's own copy reads its first at +4 and its end at +8), each EquipDesc 0x20
// bytes: +4 the archetype's id, +0xC mounted, +0x14 the count (docs\game\windows.md, the inventory's EquipDescList)
typedef int(__fastcall* ScanFn)(void* self, void* edx, void* target, void* list);
static ScanFn g_orig = nullptr;
static void** g_vt = nullptr;
static int g_slot = -1;
static bool g_refused = false;
static void* g_player = nullptr; // the player's inspect object, as its reader last found it (the game's thread)
static u32 g_target = 0;         // whose hold the last scan was of; 0 none
static std::vector<Good> g_goods;
constexpr size_t kMostGoods = 256; // (a hold's lines; a list longer than that is not read: a wrong layout fails closed)
constexpr u32 kDescSize = 0x20, kDescArch = 4, kDescCount = 0x14;

static bool Keep(void* target, void* list, u32& id, std::vector<Good>& out)
{
    __try
    {
        const auto getId = dll::ObjGetId.get<dll::ObjGetIdFn>(target);
        id = getId ? getId(target) : 0;
        const unsigned char* first = *reinterpret_cast<unsigned char* const*>(static_cast<unsigned char*>(list) + 4);
        const unsigned char* last = *reinterpret_cast<unsigned char* const*>(static_cast<unsigned char*>(list) + 8);
        if (!id || (first == nullptr) != (last == nullptr) || last < first || (last - first) % kDescSize ||
            static_cast<size_t>(last - first) / kDescSize > kMostGoods)
            return false;
        out.clear();
        for (const unsigned char* d = first; d < last; d += kDescSize) // (mounted or not: the scan window lists both, cargoscan.h)
        {
            Good g;
            g.arch = *reinterpret_cast<const u32*>(d + kDescArch);
            const int n = *reinterpret_cast<const int*>(d + kDescCount);
            g.count = n > 0 ? n : 1;
            if (g.arch)
                out.push_back(g);
        }
        return true;
    }
    __except (space::AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}

static int __fastcall ScanHook(void* self, void* edx, void* target, void* list)
{
    const int r = g_orig(self, edx, target, list);
    if (r == 0 && self && self == g_player && target && list) // (the player's own scan: an NPC's goes past untouched)
    {
        u32 id = 0;
        static std::vector<Good> got; // (the game's thread alone)
        if (Keep(target, list, id, got))
        {
            g_target = id, g_goods.swap(got);
            Log("cargoscan: the player scanned %u: %u goods in its hold", id, static_cast<unsigned>(g_goods.size()));
        }
        else if (static bool said = false; !said)
            said = true, Log("cargoscan: a scan's list was not read (its layout not the one known): no result kept (logged once)");
    }
    return r;
}

static bool Refuse(const char* why)
{
    g_refused = true;
    Log("cargoscan: the scan's pass-through not put in: %s - a scan's goods stay unknown", why);
    return false;
}

bool Install()
{
    void* const was = g_player;
    g_player = space::PlayerIObj();
    if (!g_player || (was && g_player != was)) // (out of space - docked, dead, a load - or another ship of the player's: an object id
        g_target = 0, g_goods.clear();         // names one object only while it lives, so no scan outlives the flight it was made in)
    if (g_refused)
        return false;
    if (!g_player)
        return g_orig != nullptr;
    void** vt = nullptr;
    __try
    {
        vt = *static_cast<void***>(g_player);
    }
    __except (space::AccessViolation(GetExceptionCode()))
    {
        return g_orig != nullptr;
    }
    if (g_orig && vt == g_vt)
        return true;
    if (g_orig) // (another table: never patched twice over)
        return Refuse("the player's ship's inspect table is another one than the one patched");
    const int slot = dll::ObjScanCargo.Slot();
    HMODULE common = GetModuleHandleA(dll::kCommon);
    void* fn = common ? reinterpret_cast<void*>(GetProcAddress(common, "?scan_cargo@IObjInspectImpl@@UBEHPAUIObjRW@@AAUEquipDescVector@@@Z")) : nullptr;
    if (slot < 0 || !fn)
        return Refuse("IObjInspectImpl::scan_cargo not found in Common.dll's exports");
    void* now = vt[slot];
    if (now == reinterpret_cast<void*>(&ScanHook))
        return true;
    // (the player's ship's table is the client's FClientEquippedObj's, Freelancer.exe: its override - Common.dll's scan, then the
    // server told - exe::ClientScanCargo; another object's: Common.dll's own)
    const bool client = exe::ClientScanCargo.ok() && now == reinterpret_cast<void*>(exe::ClientScanCargo.get());
    if (now != fn && !client && !hk::IsRestoreStyle(reinterpret_cast<uintptr_t>(now)))
    {
        HMODULE of = nullptr;
        char name[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(now), &of) && of)
            GetModuleFileNameA(of, name, MAX_PATH);
        Log("cargoscan: the player's inspect table %p, slot %d holds %p (%s), Common.dll's scan_cargo %p", static_cast<void*>(vt), slot, now,
            name, fn);
        return Refuse("the slot holds a function of unknown origin");
    }
    void* o = hk::PatchVtable(vt, slot, reinterpret_cast<void*>(&ScanHook));
    if (!o)
        return Refuse("the slot was not written");
    g_orig = reinterpret_cast<ScanFn>(o), g_vt = vt, g_slot = slot;
    Log("cargoscan: the player's scan_cargo slot %d passed through (%s): a scan's goods kept as the game makes them", slot,
        o == fn ? "Common.dll's own" : client ? "the client's override, exe::ClientScanCargo" : "chained over a restore-style hook");
    return true;
}

bool Installed() { return g_orig != nullptr; }

void Stop()
{
    g_refused = false, g_player = nullptr, g_target = 0, g_goods.clear();
    if (!g_orig)
        return;
    const bool ok = hk::UnpatchVtable(g_vt, g_slot, reinterpret_cast<void*>(&ScanHook), reinterpret_cast<void*>(g_orig));
    Log("cargoscan: the scan_cargo slot %s", ok ? "given back" : "NOT given back (another hook stands over ours: it still calls ours)");
    g_orig = nullptr, g_vt = nullptr, g_slot = -1;
}

bool Of(u32 target, std::vector<Good>& out)
{
    if (!target || target != g_target)
        return false;
    out = g_goods;
    return true;
}
const std::vector<Good>& Last() { return g_goods; }
} // namespace cargoscan
