// MOUNT / UNMOUNT's reads and routes: mount_direct.h. The direct route is InvMount 0x47F720's hardpoint branch ([dis] read
// 17 Nov 2026, audit 178_ U1), in its order: the window's +0x948 (the row it keeps selected), then for a mount the hardpoint
// (0x585EF0 -> 0x585F20; none: the line no_place_to_mount), the line `mounted`, the mount's sound (0x4C6860), a gun with a
// munition joining the weapon groups (0x4F6200); for an unmount the room check (0x4C63E0; short: insufficient_cargo_space),
// PlayUiSound(0x11), a weapon leaving the groups (0x4F6380); and the change itself by ModifyItem 0x4C4540 (ReqModifyItem + the
// client list), which audit 178_ U0 ran against the window's ReqEquipment of its copy: equal lists, client and server.
#include "mount_direct.h"

#include "game/baseinfo.h"
#include "game/fl.h"
#include "game/gamedata.h"
#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"

#include <windows.h>

namespace mountdirect
{
constexpr u32 kViewer = 0x330, kKeepRow = 0x948; // the window's ship viewer holder (+0x330: *it the viewer, +0x18 ship, +0x1C its copy) and the row it keeps
constexpr int kUnmountSound = 0x11;               // InvMount 0x47F919: PlayUiSound(0x11)

static u32 R32(u32 a)
{
    u32 v = 0;
    safemem::Read(a, &v, 4);
    return v;
}

// The item as the window's copy holds it (EquipDesc: +2 id, +4 arch, +8 hardpoint, +0xC mounted, +0x10 health, +0x14 count).
struct Item
{
    u16 id = 0;
    u32 arch = 0;
    std::string hardpoint;
    bool mounted = false;
    float health = 0;
    int count = 0;
};
static bool ItemOf(u32 desc, Item& it)
{
    if (!desc || !safemem::Read(desc + 2, &it.id, 2) || !safemem::Read(desc + 4, &it.arch, 4))
        return false;
    u8 m = 0;
    safemem::Read(desc + 0xC, &m, 1);
    it.mounted = m != 0;
    safemem::Read(desc + 0x10, &it.health, 4);
    safemem::Read(desc + 0x14, &it.count, 4);
    char hp[64] = {};
    if (const u32 s = R32(desc + 8))
        safemem::Read(s, hp, sizeof(hp) - 1);
    it.hardpoint = hp;
    return it.id != 0 && it.arch != 0;
}

// Common.dll's own functions the window imports (by export name: the same functions); resolved once, all or none.
struct CommonFns
{
    u32(__cdecl* arch2good)(u32) = nullptr;
    const u8*(__cdecl* getEquip)(u32) = nullptr;
    const u8*(__cdecl* equipByName)(const void* idString) = nullptr;
    bool(__thiscall* isEmpty)(const void* idString) = nullptr;
    char*(__cdecl* stringAlloc)(const char*, bool) = nullptr;
    void(__thiscall* cacheClear)(void*) = nullptr;
    bool ok = false;
};
static const CommonFns& C()
{
    static const CommonFns c = []
    {
        CommonFns r;
        if (const HMODULE m = GetModuleHandleA("common.dll"))
        {
            r.arch2good = reinterpret_cast<decltype(r.arch2good)>(GetProcAddress(m, "?Arch2Good@@YAII@Z"));
            r.getEquip = reinterpret_cast<decltype(r.getEquip)>(GetProcAddress(m, "?GetEquipment@Archetype@@YAPAUEquipment@1@I@Z"));
            r.equipByName = reinterpret_cast<decltype(r.equipByName)>(GetProcAddress(m, "?GetEquipmentByName@Archetype@@YAPAUEquipment@1@ABUID_String@@@Z"));
            r.isEmpty = reinterpret_cast<decltype(r.isEmpty)>(GetProcAddress(m, "?IsEmpty@ID_String@@QBE_NXZ"));
            r.stringAlloc = reinterpret_cast<decltype(r.stringAlloc)>(GetProcAddress(m, "?StringAlloc@@YAPADPBD_N@Z"));
            r.cacheClear = reinterpret_cast<decltype(r.cacheClear)>(GetProcAddress(m, "?clear@CacheString@@QAEXXZ"));
        }
        r.ok = r.arch2good && r.getEquip && r.equipByName && r.isEmpty && r.stringAlloc && r.cacheClear;
        return r;
    }();
    return c;
}
static bool SymbolsOk()
{
    hk::Sym* const need[] = {&exe::InvMount,       &exe::ModifyItem,   &exe::QueueNN,     &exe::DealerClassOf, &exe::DealerHardpointFor,
                             &exe::MountSound,     &exe::WeaponGroups, &exe::WeaponGroupAdd, &exe::WeaponGroupRemove, &exe::WindowHold,
                             &exe::PlayUiSound,    &exe::NoPlaceLine,  &exe::MountedLine, &exe::NoRoomLine};
    for (hk::Sym* s : need)
        if (!s->ok())
            return false;
    return C().ok;
}

// The hardpoint the window itself would take now (0x585EF0's call), "" none or no viewer.
static std::string WindowPick(u32 window, u32 arch)
{
    const u32 viewer = R32(window + kViewer);
    if (!viewer || !exe::DealerHardpointFor.ok() || !C().ok)
        return "";
    const u32 s = hk::Call<u32(__thiscall*)(u32, u32, bool)>(exe::DealerHardpointFor, viewer, C().arch2good(arch), false);
    char b[64] = {};
    if (s)
        safemem::Read(s, b, sizeof(b) - 1);
    return b;
}

mountrules::Ask Read(u32 window, u32 desc, bool unmount)
{
    mountrules::Ask a;
    Item it;
    a.unmount = unmount;
    if (!window || !ItemOf(desc, it) || !exe::DealerClassOf.ok())
        return a;
    a.read = true;
    a.docked = fl::PlayerBase() != 0;
    a.mounted = it.mounted;
    a.dealerClass = hk::Call<int(__cdecl*)(u32)>(exe::DealerClassOf, it.arch);
    if (!unmount)
    {
        const equiprules::Spec* s = gamedata::Equip(it.arch);
        std::vector<std::string> used;
        for (const baseinfo::Item& e : baseinfo::Equipment())
            if (e.mounted && !e.hardpoint.empty())
                used.push_back(e.hardpoint);
        a.pick = s ? mountrules::Pick(s->type, gamedata::ShipHardpoints(baseinfo::ShipArch()), used) : std::string();
    }
    else if (exe::WindowHold.ok())
    {
        float hold = 0, occupied = 0;
        hk::Call<void(__thiscall*)(u32, float*, float*)>(exe::WindowHold, window + kViewer, &hold, &occupied);
        const float volume = baseinfo::VolumeOf(it.arch); // (-1: no equipment; the window's 0)
        a.room = mountrules::Room(it.count, volume > 0 ? volume : 0.0f, hold, occupied);
    }
    return a;
}

int May(u32 window, u32 desc, bool unmount)
{
    const int r = mountrules::May(Read(window, desc, unmount));
    return mountrules::Silent(r) ? r : 0;
}

bool Borrowed(u32 window, u32 desc, bool unmount)
{
    if (!window || !desc || !exe::InvMount.ok())
        return false;
    hk::Call<void(__thiscall*)(u32, u32, int)>(exe::InvMount, window, desc, unmount ? 1 : 0);
    return true;
}

static void Line(hk::Sym& line) { hk::Call<void(__cdecl*)(u32, u32)>(exe::QueueNN, Mem<u32>(line), 0u); }
static void Modify(const Item& it, const char* hardpoint, bool mounted)
{
    void* cs = C().stringAlloc(hardpoint, false); // (a CacheString: one pointer to a StringAlloc'd name)
    hk::Call<void(__cdecl*)(u16, void* const*, int, float, bool)>(exe::ModifyItem, it.id, &cs, it.count, it.health, mounted);
    C().cacheClear(&cs);
}

bool Direct(u32 window, u32 desc, bool unmount)
{
    Item it;
    if (!window || !ItemOf(desc, it))
        return false;
    if (!SymbolsOk())
        return Borrowed(window, desc, unmount);
    const mountrules::Ask a = Read(window, desc, unmount);
    const int r = mountrules::May(a);
    if (mountrules::Silent(r))
        return false;
    if (r == mountrules::kHolder)
        return Borrowed(window, desc, unmount); // (one of each type: the window's own toggle)
    if (!unmount)
    {
        const std::string w = WindowPick(window, it.arch);
        if (mountrules::WindowDecides(a, r, w)) // the rule and the window disagree (a no place too): the window's own toggle decides
        {
            Log("[MOUNT] the rule's hardpoint '%s' is not the window's '%s' (item %u): the window's toggle", a.pick.c_str(), w.c_str(), it.id);
            return Borrowed(window, desc, unmount);
        }
    }
    safemem::Write(window + kKeepRow, static_cast<u8>(it.id & 0xFF));
    safemem::Write(window + kKeepRow + 1, static_cast<u8>(it.id >> 8));
    if (r == mountrules::kNoPlace)
    {
        Line(exe::NoPlaceLine);
        return true;
    }
    if (r == mountrules::kNoRoom)
    {
        Line(exe::NoRoomLine);
        return true;
    }
    if (!unmount)
    {
        Line(exe::MountedLine);
        hk::Call<void(__stdcall*)(u32)>(exe::MountSound, it.arch);
        if (const u8* e = C().getEquip(it.arch)) // a gun (type 0x11) whose munition's +0x78 is 0 joins the weapon groups
        {
            const u32 vt = R32(reinterpret_cast<u32>(e));
            const int type = vt ? reinterpret_cast<int(__thiscall*)(const u8*)>(R32(vt + 0x10))(e) : -1;
            if (type == 0x11 && !C().isEmpty(e + 0x98))
                if (const u8* ammo = C().equipByName(e + 0x98))
                    if (ammo[0x78] == 0)
                        hk::Call<void(__thiscall*)(u32, int, const char*)>(exe::WeaponGroupAdd, static_cast<u32>(exe::WeaponGroups.get()), 0, a.pick.c_str());
        }
        Modify(it, a.pick.c_str(), true);
    }
    else
    {
        hk::Call<void(__cdecl*)(int)>(exe::PlayUiSound, kUnmountSound);
        if (a.dealerClass == 0)
            hk::Call<void(__thiscall*)(u32, u32)>(exe::WeaponGroupRemove, static_cast<u32>(exe::WeaponGroups.get()), R32(desc + 8)); // (the copy's own name, as the game passes it)
        Modify(it, "BAY", false); // (make_internal's hardpoint: audit 178_ U0 ran this unmount, equal lists)
    }
    return true;
}
} // namespace mountdirect
