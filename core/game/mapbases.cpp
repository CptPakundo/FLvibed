// The bases the player knows and another system opened on the map: mapbases.h. The walk is BuildBaseList's (0x4A2370): the universe's systems by
// Common.dll's GetFirstSystem / GetNextSystem, each one's objects by its interface (ISystem vt+0x3C the count, vt+0x40 the object by index).
#include "mapbases.h"

#include "flexe.h"
#include "game/flhash.h"
#include "game/navview.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"

#include <algorithm>

namespace mapbases
{
namespace
{
// Universe::FSystemObject, one [Object] of a system's file (0x118 bytes; Common.dll's slot 16 fills it)
struct Object
{
    u32 nickLen;
    char nick[64];
    float pos[3];
    u32 arch;
    int name, info;
    u32 repLen;
    char rep[32];
    u32 dockWith, goesTo, base;
    u8 rings[0x114 - 0x8C];
    u8 visit, pad[3];
};
static_assert(sizeof(Object) == 0x118 && offsetof(Object, pos) == 0x44 && offsetof(Object, name) == 0x54 && offsetof(Object, rep) == 0x60 && offsetof(Object, base) == 0x88 &&
                  offsetof(Object, visit) == 0x114,
              "mapbases::Object: FSystemObject's fields");
struct Raw
{
    u32 id, object, system, nameIds, systemIds;
    float pos[3];
    char faction[33];
};
constexpr int kSystemsMost = 4096, kObjectsMost = 65536; // (a walk that does not end is bad memory)
constexpr u8 kVisited = 1;                               // (the list asks this bit: visited)
// the map's window: the system it shows, its view (0 the universe), the one it is to show, every zone shown or the found ones, the point
// last clicked in the map's own scale (0x493924 divides by it)
constexpr u32 kShownSystem = 0x7E0, kPendingSystem = 0x878, kShowAll = 0x87E, kPicked = 0x90C, kMapScale = 0xF48;

struct Fns
{
    void*(__cdecl* first)() = nullptr;
    void*(__cdecl* next)() = nullptr;
    const void*(__cdecl* get)(u32) = nullptr;
};
const Fns& F()
{
    static Fns f;
    if (!f.first)
        if (const HMODULE c = GetModuleHandleA("common.dll"))
        {
            f.first = reinterpret_cast<void*(__cdecl*)()>(GetProcAddress(c, "?GetFirstSystem@Universe@@YAPAUISystem@1@XZ"));
            f.next = reinterpret_cast<void*(__cdecl*)()>(GetProcAddress(c, "?GetNextSystem@Universe@@YAPAUISystem@1@XZ"));
            f.get = reinterpret_cast<const void*(__cdecl*)(u32)>(GetProcAddress(c, "?get_system@Universe@@YAPBUISystem@1@I@Z"));
        }
    return f;
}
bool Visited(u32 id, u8 own)
{
    u8 visit = 0; // (not written where the player has none)
    hk::Call<bool(__cdecl*)(u32, u8*, int, int)>(exe::VisitLookup, id, &visit, 0, 0);
    return ((visit | own) & kVisited) != 0;
}
int Walk(Raw* out, int room) // how many there are, the first `room` of them in `out`; -1: not read
{
    const Fns& f = F();
    if (!f.first || !f.next || !exe::VisitLookup.ok() || !exe::BaseListed.ok())
        return -1;
    __try
    {
        int n = 0, systems = 0;
        for (void* s = f.first(); s && systems < kSystemsMost; s = f.next(), ++systems)
        {
            void** const vt = *reinterpret_cast<void***>(s);
            const auto four = [&](int slot) { return reinterpret_cast<u32(__thiscall*)(void*)>(vt[slot / 4])(s); };
            const u32 id = four(0), name = four(0x0C);
            if (!Visited(id, static_cast<u8>(four(0x48))))
                continue;
            const u32 count = four(0x3C);
            for (u32 i = 0; i < count && i < kObjectsMost; ++i)
            {
                Object o;
                memset(&o, 0, sizeof(o));
                if (!reinterpret_cast<bool(__thiscall*)(void*, u32, Object*)>(vt[0x40 / 4])(s, i, &o) || !o.base)
                    continue;
                o.nick[sizeof(o.nick) - 1] = 0, o.rep[sizeof(o.rep) - 1] = 0;
                const u32 object = flhash::CreateId(o.nick);
                if (!o.name || !Visited(object, o.visit) || !hk::Call<u8(__cdecl*)(u32)>(exe::BaseListed, static_cast<u32>(o.name)))
                    continue;
                if (n++ >= room)
                    continue;
                Raw& r = out[n - 1];
                r.id = o.base, r.object = object, r.system = id, r.nameIds = static_cast<u32>(o.name), r.systemIds = name;
                memcpy(r.pos, o.pos, sizeof(r.pos)), memcpy(r.faction, o.rep, sizeof(o.rep)), r.faction[32] = 0;
            }
        }
        return n;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        static bool said = false;
        if (!said)
            said = true, Log("mapbases: the walk over the known bases met a bad read: the map's list of them says it could not read them (said once)");
        return -1;
    }
}
} // namespace

bool Read(std::vector<Base>& out)
{
    static std::vector<Raw> raw(256); // (as many as the game holds: a second walk where there are more)
    out.clear();
    int n = Walk(raw.data(), static_cast<int>(raw.size()));
    if (n > static_cast<int>(raw.size()))
        raw.resize(static_cast<size_t>(n)), n = std::min(n, Walk(raw.data(), n));
    for (int i = 0; i < n; ++i)
    {
        const Raw& r = raw[static_cast<size_t>(i)];
        Base b;
        b.id = r.id, b.object = r.object, b.system = r.system, b.nameIds = r.nameIds, b.systemIds = r.systemIds, b.faction = r.faction;
        memcpy(b.pos, r.pos, sizeof(b.pos));
        out.push_back(b);
    }
    return n >= 0;
}

u32 BaseBehind(u32 system, u32 object)
{
    const Fns& f = F();
    if (!f.get || !system || !object)
        return 0;
    __try
    {
        void* const s = const_cast<void*>(f.get(system));
        if (!s)
            return 0;
        void** const vt = *reinterpret_cast<void***>(s);
        const u32 count = reinterpret_cast<u32(__thiscall*)(void*)>(vt[0x3C / 4])(s);
        for (u32 i = 0; i < count && i < kObjectsMost; ++i)
        {
            Object o;
            memset(&o, 0, sizeof(o));
            if (!reinterpret_cast<bool(__thiscall*)(void*, u32, Object*)>(vt[0x40 / 4])(s, i, &o))
                continue;
            o.nick[sizeof(o.nick) - 1] = 0;
            if (flhash::CreateId(o.nick) == object)
                return o.base;
        }
        return 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

bool ZoneAt(u32 root, Zone& out)
{
    if (!root || !exe::ZoneAtPoint.ok() || !exe::VisitLookup.ok())
        return false;
    __try
    {
        if (!exe::VtNavMap.is(*reinterpret_cast<const u32*>(root)))
            return false;
        const void* const system = *reinterpret_cast<const void* const*>(root + kShownSystem);
        const float* const picked = reinterpret_cast<const float*>(root + kPicked);
        const float scale = *reinterpret_cast<const float*>(root + kMapScale);
        if (!system || !navview::ShowsSystem(root) || !(scale > 0))
            return false;
        const float at[3] = {picked[0] / scale, picked[1] / scale, picked[2] / scale};
        // (needName 0, needInfo 1, ignoreVisit the map's "show all": the nav map's own call, 0x497F34, which wants a card to show; the INFO page
        // in space wants a name to write and passes 1, 0, 0)
        const u32 zone = hk::Call<u32(__cdecl*)(const void*, const float*, int, int, int)>(exe::ZoneAtPoint, system, at, 0, 1, *reinterpret_cast<const u8*>(root + kShowAll));
        if (!zone)
            return false;
        void** const vt = *reinterpret_cast<void***>(zone);
        const auto four = [&](int slot) { return reinterpret_cast<u32(__thiscall*)(u32)>(vt[slot / 4])(zone); };
        out.id = four(0x04), out.visit = static_cast<u8>(four(0x80)), out.nameIds = four(0x84), out.infoIds = four(0x88);
        return out.infoIds != 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

std::vector<Member> Members()
{
    static_assert(sizeof(Member) == 0x18);
    constexpr u32 kGroupMost = 64; // (a group holds eight; more is bad memory)
    std::vector<Member> out;
    u32 span[2] = {};
    if (!exe::MapGroupPlaces.ok() || !safemem::Read(static_cast<u32>(exe::MapGroupPlaces.get()), span, sizeof(span)) || !span[0] || span[1] <= span[0] ||
        (span[1] - span[0]) / sizeof(Member) > kGroupMost)
        return out;
    for (u32 at = span[0]; at + sizeof(Member) <= span[1]; at += sizeof(Member))
    {
        Member m;
        // (the game can hold one member twice: its pointer goes back to the first record when the list grows, 0x48DAE8)
        if (!safemem::Read(at, &m, sizeof(m)) || !m.rep || std::any_of(out.begin(), out.end(), [&](const Member& q) { return q.rep == m.rep; }))
            continue;
        out.push_back(m);
    }
    return out;
}

bool OpenSystem(u32 root, u32 system)
{
    const Fns& f = F();
    if (!f.get || !root || !system)
        return false;
    __try
    {
        const void* const s = exe::VtNavMap.is(*reinterpret_cast<const u32*>(root)) ? f.get(system) : nullptr;
        if (s)
            *reinterpret_cast<const void**>(root + kPendingSystem) = s;
        return s != nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
} // namespace mapbases
