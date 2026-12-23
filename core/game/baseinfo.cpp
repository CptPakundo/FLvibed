// FLvibed - Extended HUD 2's docked readers (baseinfo.h). Sources: Freelancer.exe's UI objects (fields pinned by the
// signed code sites of core\flexe.h "Extended HUD 2 readers": a site that does not match turns its reader off), server.dll
// pub:: exports (base, location, ship, hold, market price, reputation), Common.dll (archetypes), the game's string
// resources and initialworld.ini (faction names). Every object read is guarded (__try in POD-only helpers). Facts:
// docs\game\windows.md "Extended HUD 2 readers".
#include "game/baseinfo.h"

#include "flexe.h"
#include "game/attitude.h"
#include "game/dealers.h"
#include "game/hudinfo.h"
#include "game/ini.h"
#include "game/room.h"
#include "game/shipname.h"
#include "game/space.h"
#include "log.h"
#include "str.h"
#include "text.h"

#include <sstream>
#include <unordered_map>

namespace baseinfo
{
namespace
{
constexpr u32 kClient = 1; // single player: the one client

struct Fns
{
    bool tried = false;
    // server.dll
    int(__cdecl* getBaseStrid)(u32&, const u32&) = nullptr;                // pub::GetBaseStridName
    u32(__cdecl* baseNick)(char*, u32, const u32&) = nullptr;               // pub::GetBaseNickname
    u32(__cdecl* locNick)(char*, u32, const u32&) = nullptr;                // pub::GetLocationNickname
    int(__cdecl* location)(const u32&, u32&) = nullptr;                     // pub::Player::GetLocation
    int(__cdecl* shipId)(const u32&, u32&) = nullptr;                       // pub::Player::GetShipID
    int(__cdecl* holdLeft)(const u32&, float&) = nullptr;                   // pub::Player::GetRemainingHoldSize
    int(__cdecl* price)(u32, u32, float&) = nullptr;                        // pub::Market::GetPrice
    int(__cdecl* playerRep)(const u32&, int&) = nullptr;                    // pub::Player::GetRep
    int(__cdecl* repGroup)(u32&, const char*) = nullptr;                    // pub::Reputation::GetReputationGroup
    int(__cdecl* feeling)(const int&, const u32&, float&) = nullptr;        // pub::Reputation::GetReputation(rep, group)
    const u8* enumCargo = nullptr;                                          // pub::Player::EnumerateCargo (its code)
    // Common.dll
    const u8*(__cdecl* getSystem)(u32) = nullptr;     // Universe::get_system
    const void*(__cdecl* getShip)(u32) = nullptr;     // Archetype::GetShip
    const void*(__cdecl* getEquip)(u32) = nullptr;    // Archetype::GetEquipment
    u32(__thiscall* rootId)(const void*) = nullptr;   // Archetype::Root::get_id
    // Common.dll: the client's own data (multiplayer: server.dll holds no world - docs\MULTIPLAYER.md)
    const u8*(__cdecl* getBase)(u32) = nullptr;                    // Universe::get_base
    float(__thiscall* listOccupied)(const void*) = nullptr;        // EquipDescList::get_cargo_space_occupied
    void*(__cdecl* baseDataList)() = nullptr;                      // BaseDataList_get
    const u8*(__thiscall* baseData)(const void*, u32) = nullptr;   // BaseDataList::get_base_data
    void*(__cdecl* firstBase)() = nullptr;                         // Universe::GetFirstBase (its walk is the library's one: never two at once)
    void*(__cdecl* nextBase)() = nullptr;                          // Universe::GetNextBase
};

template <class T> void Get(T& p, HMODULE m, const char* name) { p = reinterpret_cast<T>(GetProcAddress(m, name)); }

const Fns& F()
{
    static Fns f;
    if (f.tried)
        return f;
    HMODULE c = GetModuleHandleA("common.dll"), s = GetModuleHandleA("server.dll");
    if (!c || !s)
        return f;
    f.tried = true;
    Get(f.getBaseStrid, s, "?GetBaseStridName@pub@@YAHAAIABI@Z");
    Get(f.baseNick, s, "?GetBaseNickname@pub@@YAIPADIABI@Z");
    Get(f.locNick, s, "?GetLocationNickname@pub@@YAIPADIABI@Z");
    Get(f.location, s, "?GetLocation@Player@pub@@YAHABIAAI@Z");
    Get(f.shipId, s, "?GetShipID@Player@pub@@YAHABIAAI@Z");
    Get(f.holdLeft, s, "?GetRemainingHoldSize@Player@pub@@YAHABIAAM@Z");
    Get(f.price, s, "?GetPrice@Market@pub@@YAHIIAAM@Z");
    Get(f.playerRep, s, "?GetRep@Player@pub@@YAHABIAAH@Z");
    Get(f.repGroup, s, "?GetReputationGroup@Reputation@pub@@YAHAAIPBD@Z");
    Get(f.feeling, s, "?GetReputation@Reputation@pub@@YAHABHABIAAM@Z");
    f.enumCargo = reinterpret_cast<const u8*>(GetProcAddress(s, "?EnumerateCargo@Player@pub@@YAHABIAAUCargoEnumerator@2@@Z"));
    Get(f.getSystem, c, "?get_system@Universe@@YAPBUISystem@1@I@Z");
    Get(f.getShip, c, "?GetShip@Archetype@@YAPAUShip@1@I@Z");
    Get(f.getEquip, c, "?GetEquipment@Archetype@@YAPAUEquipment@1@I@Z");
    Get(f.rootId, c, "?get_id@Root@Archetype@@QBEIXZ");
    Get(f.getBase, c, "?get_base@Universe@@YAPAUIBase@1@I@Z");
    Get(f.listOccupied, c, "?get_cargo_space_occupied@EquipDescList@@QBEMXZ");
    Get(f.baseDataList, c, "?BaseDataList_get@@YAPAVBaseDataList@@XZ");
    Get(f.baseData, c, "?get_base_data@BaseDataList@@QBEPAVBaseData@@I@Z");
    Get(f.firstBase, c, "?GetFirstBase@Universe@@YAPAUIBase@1@XZ");
    Get(f.nextBase, c, "?GetNextBase@Universe@@YAPAUIBase@1@XZ");
    Log("baseinfo: strid=%p loc=%p ship=%p hold=%p price=%p rep=%p cargo=%p sites deal=%d/%d hint=%d ship=%d/%d/%d char=%d",
        f.getBaseStrid, f.location, f.shipId, f.holdLeft, f.price, f.feeling, f.enumCargo, exe::DealMarkBuy.ok(),
        exe::DealMarkSell.ok(), exe::ControlHintSet.ok(), exe::ShipTraderStatus.ok(), exe::ShipTraderLevel.ok(),
        exe::ShipTraderAfford.ok(), exe::CharTooltipText.ok());
    return f;
}

// ---- guarded reads (POD only)
bool Read(uintptr_t a, void* out, size_t n)
{
    __try
    {
        memcpy(out, reinterpret_cast<const void*>(a), n);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
u32 U32(uintptr_t a, u32 fail = 0)
{
    u32 v = fail;
    return Read(a, &v, 4) ? v : fail;
}
float F32(uintptr_t a, float fail = -1)
{
    float v = fail;
    return Read(a, &v, 4) ? v : fail;
}
// An archetype by id with its id checked (Root::get_id), 0 when unknown.
uintptr_t Arch(const void*(__cdecl* get)(u32), u32 id)
{
    const Fns& f = F();
    if (!get || !f.rootId || !id)
        return 0;
    __try
    {
        const void* a = get(id);
        return a && f.rootId(a) == id ? reinterpret_cast<uintptr_t>(a) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}
int CallU(int(__cdecl* fn)(const u32&, u32&), u32& out)
{
    if (!fn)
        return -1;
    __try
    {
        const u32 c = kClient;
        return fn(c, out);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}
bool Nick(u32(__cdecl* fn)(char*, u32, const u32&), u32 id, char* out, u32 n)
{
    out[0] = 0;
    if (!fn || !id)
        return false;
    __try
    {
        fn(out, n, id);
        out[n - 1] = 0;
        return out[0] != 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        out[0] = 0;
        return false;
    }
}

std::wstring TrimW(std::wstring t)
{
    while (!t.empty() && iswspace(t.back()))
        t.pop_back();
    while (!t.empty() && iswspace(t.front()))
        t.erase(t.begin());
    return t;
}

// ---- the control snapshot
std::vector<Ctl> g_visible;

// ---- factions (initialworld.ini: display name -> reputation group), loaded once
std::unordered_map<std::wstring, std::vector<std::string>> g_factions; // display name -> its groups
bool g_factionsLoaded = false;
void LoadFactions()
{
    if (g_factionsLoaded)
        return;
    g_factionsLoaded = true;
    for (const ini::Section& s : ini::Read(ini::DataPath("initialworld.ini")))
    {
        if (s.type != "group")
            continue;
        const std::string* nick = s.Get("nickname");
        const std::string* ids = s.Get("ids_name");
        if (!nick || !ids)
            continue;
        const std::wstring name = TrimW(text::Ids(static_cast<u32>(strtoul(ids->c_str(), nullptr, 10))));
        if (!name.empty())
            g_factions[name].push_back(*nick); // several groups may share a name (li_n_grp / fc_ln_grp: Liberty Navy)
    }
    Log("baseinfo: %u factions from initialworld.ini", static_cast<unsigned>(g_factions.size()));
}

int FeelingFor(const char* nick)
{
    const Fns& f = F();
    if (!f.repGroup || !f.feeling || !f.playerRep)
        return -2;
    __try
    {
        u32 group = 0;
        int rep = 0;
        const u32 c = kClient;
        if (f.playerRep(c, rep) != 0 || !rep || f.repGroup(group, nick) != 0 || !group)
            return -2;
        float feel = 0;
        if (f.feeling(rep, group, feel) != 0)
            return -2;
        return static_cast<int>(attitude::Of(feel)); // (docs\game\windows.md "Extended HUD 2 readers")
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -2;
    }
}

static bool StandingOf(const char* nick, float& out)
{
    const Fns& f = F();
    if (!f.repGroup || !f.feeling || !f.playerRep)
        return false;
    __try
    {
        u32 group = 0;
        int rep = 0;
        const u32 c = kClient;
        return f.playerRep(c, rep) == 0 && rep && f.repGroup(group, nick) == 0 && group && f.feeling(rep, group, out) == 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

int Attitude(const std::wstring& faction)
{
    LoadFactions();
    const auto it = g_factions.find(faction);
    if (it == g_factions.end())
        return -2;
    // a name several groups share counts only when they all agree (else unknown: fails closed)
    int a = FeelingFor(it->second.front().c_str());
    for (const std::string& n : it->second)
        if (FeelingFor(n.c_str()) != a)
            return -2;
    return a;
}

u32 ServerBaseStrid(u32 base)
{
    const Fns& f = F();
    if (!f.getBaseStrid)
        return 0;
    __try
    {
        u32 strid = 0;
        return f.getBaseStrid(strid, base) == 0 ? strid : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

u32 SystemStrid(u32 sys)
{
    const Fns& f = F();
    if (!f.getSystem)
        return 0;
    __try
    {
        const u8* s = f.getSystem(sys);
        // ISystem: id +0x4C, strid_name +0x68 (docs\game\hud.md "HUD 2 readers")
        return s && *reinterpret_cast<const u32*>(s + 0x4C) == sys ? *reinterpret_cast<const u32*>(s + 0x68) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

float ServerHoldLeft()
{
    const Fns& f = F();
    if (!f.holdLeft)
        return -1;
    __try
    {
        float left = -1;
        const u32 c = kClient;
        return f.holdLeft(c, left) == 0 ? left : -1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}

float ServerPrice(u32 base, u32 good)
{
    const Fns& f = F();
    if (!f.price || !base || !good)
        return -1;
    __try
    {
        float p = -1;
        return f.price(base, good, p) == 0 && p >= 0 ? p : -1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}

// ---- the client's own copies (both modes; multiplayer has nothing else: server.dll holds no world)
// A base's name: Common.dll's universe data (IBase +4 the id, +0xC strid_name; FLHookSDK Universe::IBase).
u32 ClientBaseStrid(u32 base)
{
    const Fns& f = F();
    if (!f.getBase || !base)
        return 0;
    __try
    {
        const u8* b = f.getBase(base);
        return b && *reinterpret_cast<const u32*>(b + 4) == base ? *reinterpret_cast<const u32*>(b + 0xC) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}
// The player's ship archetype: Freelancer.exe's client copy (exe::PlayerShipArch, the server's SETSHIPARCH), 0 unknown.
u32 ClientShipArch() { return exe::PlayerShipArch.ok() ? Mem<u32>(exe::PlayerShipArch) : 0; }
// The hold used: the client's equipment list (exe::PlayerEquipList - 4 is its EquipDescList) through the game's own
// EquipDescList::get_cargo_space_occupied; -1 unknown.
float ClientHoldUsed()
{
    const Fns& f = F();
    if (!f.listOccupied || !exe::PlayerEquipList.ok())
        return -1;
    __try
    {
        const void* list = reinterpret_cast<const void*>(exe::PlayerEquipList.get() - 4);
        const float v = Mem<u32>(exe::PlayerEquipList) ? f.listOccupied(list) : -1.0f;
        return v >= 0 && v < 1e6f ? v : -1.0f;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}
float ClientHoldLeft()
{
    const uintptr_t ship = Arch(F().getShip, ClientShipArch());
    const float cap = ship ? F32(ship + 0x100) : -1.0f, used = ClientHoldUsed();
    return cap > 0 && used >= 0 && used <= cap + 0.5f ? cap - used : -1.0f;
}
// A good's price at a base: Common.dll's market data (BaseDataList_get -> get_base_data: BaseData +0x10 the market map,
// its head at +0x14 - MSVCP60 _Tree as exe::PlayerList; node +0xC the good id, +0x10 MarketGoodInfo {+0 good, +4
// price, +0xC stock}; FLHookSDK BaseData / MarketGoodInfo): 1 the base's entry for it (`stock` as it is: 0 not sold there), 0 the base
// has none, -1 no market data of the base, or it does not read.
int ClientEntry(u32 base, u32 good, float& price, int& stock)
{
    const Fns& f = F();
    if (!f.baseDataList || !f.baseData || !base || !good)
        return -1;
    __try
    {
        const void* list = f.baseDataList();
        const u8* bd = list ? f.baseData(list, base) : nullptr;
        if (!bd)
            return -1;
        const uintptr_t head = *reinterpret_cast<const uintptr_t*>(bd + 0x14);
        uintptr_t node = head ? *reinterpret_cast<const uintptr_t*>(head + 4) : 0;
        for (int depth = 0; node && depth < 64 && *reinterpret_cast<const uintptr_t*>(node) != 0; ++depth)
        {
            const u32 key = *reinterpret_cast<const u32*>(node + 0xC);
            if (key == good)
            {
                price = *reinterpret_cast<const float*>(node + 0x14), stock = *reinterpret_cast<const int*>(node + 0x1C);
                return *reinterpret_cast<const u32*>(node + 0x10) == good && price >= 0 && price < 1e9f ? 1 : -1;
            }
            node = *reinterpret_cast<const uintptr_t*>(node + (good < key ? 0 : 8));
        }
        return 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return -1;
}
float ClientPrice(u32 base, u32 good)
{
    float p = 0;
    int stock = 0;
    return ClientEntry(base, good, p, stock) == 1 ? p : -1.0f;
}
// The universe's bases the player knows and the trade route window lists, in the game's own order: its id, its name's and its system's
// (Universe::IBase's calls: +0 the id, +8 its name ids, +0x10 its system, +0x5C its space object, +0x60 what that shows unvisited).
struct KnownBase
{
    u32 base, name, system;
};
constexpr u8 kVisitKnown = 4;        // (the window asks this bit: a base on the player's map)
constexpr int kUniverseMost = 65536; // (a walk that does not end is bad memory)
bool g_testKnownFault = false;       // TestKnownFault
int KnownBases(KnownBase* out, int most) // -1: not read (a symbol missing, or bad memory: logged once)
{
    const Fns& f = F();
    if (!f.firstBase || !f.nextBase || !exe::VisitLookup.ok() || !exe::BaseListed.ok())
        return -1;
    __try
    {
        if (g_testKnownFault)
            g_testKnownFault = false, RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
        int n = 0, seen = 0;
        for (void* b = f.firstBase(); b && n < most && seen < kUniverseMost; b = f.nextBase(), ++seen)
        {
            using Get4 = u32(__thiscall*)(void*);
            Get4* const vt = *reinterpret_cast<Get4**>(b);
            const u32 object = vt[0x5C / 4](b), system = vt[0x10 / 4](b), name = vt[8 / 4](b);
            if (!object || !f.getSystem(system) || !hk::Call<u8(__cdecl*)(u32)>(exe::BaseListed, name))
                continue;
            u8 visit = 0; // (not written where the player has none)
            hk::Call<bool(__cdecl*)(u32, u8*, int, int)>(exe::VisitLookup, object, &visit, 0, 0);
            if (!((visit | static_cast<u8>(vt[0x60 / 4](b))) & kVisitKnown))
                continue;
            out[n++] = {vt[0](b), name, system};
        }
        return n;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        static bool said = false;
        if (!said)
            said = true, Log("baseinfo: the walk over the known bases met a bad read: BEST PRICES says it could not read them (said once)");
        return -1;
    }
}

// The readers: the client's copy first (one path for both modes), the in-process server's answer where it has none.
u32 BaseStrid(u32 base)
{
    const u32 c = ClientBaseStrid(base);
    return c ? c : ServerBaseStrid(base);
}
float HoldLeft()
{
    const float c = ClientHoldLeft();
    return c >= 0 ? c : ServerHoldLeft();
}
float MarketPrice(u32 base, u32 good)
{
    const float c = ClientPrice(base, good);
    return c >= 0 ? c : ServerPrice(base, good);
}

std::string CompareSourcesImpl()
{
    std::ostringstream o;
    const u32 base = Docked() ? Mem<u32>(exe::PlayerBase) : 0;
    u32 sArch = 0;
    CallU(F().shipId, sArch);
    o << "base " << base << " strid client " << ClientBaseStrid(base) << " server " << ServerBaseStrid(base) << "\n";
    o << "ship arch client " << ClientShipArch() << " server " << sArch << "\n";
    o << "hold left client " << ClientHoldLeft() << " (used " << ClientHoldUsed() << ") server " << ServerHoldLeft()
      << "\n";
    int same = 0, differ = 0, clientOnly = 0, serverOnly = 0;
    for (const Item& it : Equipment())
    {
        const float c = ClientPrice(base, it.arch), s = ServerPrice(base, it.arch);
        if (c >= 0 && s >= 0 && fabsf(c - s) < 0.5f)
            ++same;
        else if (c >= 0 && s >= 0)
        {
            ++differ;
            o << "  price " << it.arch << " client " << c << " server " << s << "\n";
        }
        else if (c >= 0)
            ++clientOnly;
        else if (s >= 0)
            ++serverOnly;
    }
    o << "prices of the held goods at this base: same " << same << " differ " << differ << " client-only " << clientOnly
      << " server-only " << serverOnly;
    return o.str();
}
} // namespace

std::string CompareSources() { return CompareSourcesImpl(); }

// ================= the context strip
bool Docked() { return exe::PlayerBase.ok() && Mem<u32>(exe::PlayerBase) != 0; }
u32 ShipArch() { return ClientShipArch(); }
float PriceHere(u32 good) { return Docked() ? MarketPrice(Mem<u32>(exe::PlayerBase), good) : -1; }
static const u8* GoodOf(u32 arch)
{
    static auto find = [] { HMODULE c = GetModuleHandleA("common.dll"); return c ? reinterpret_cast<const void*(__cdecl*)(u32)>(GetProcAddress(c, "?find_by_archetype@GoodList@@YAPBUGoodInfo@@I@Z")) : nullptr; }();
    return find ? static_cast<const u8*>(find(arch)) : nullptr;
}
bool DealBoundsOf(u32 arch, bool playerSide, DealBounds& out)
{
    const uintptr_t a = reinterpret_cast<uintptr_t>(GoodOf(arch));
    if (a)
        out.low = F32(a + (playerSide ? 0x68 : 0x5C)), out.high = F32(a + (playerSide ? 0x64 : 0x60));
    return a != 0;
}
// The game's verdict (FillItemRow 0x47C740) weighs MarketGoodPrice 0x438060 (the market's price x its factor, clamped: what the
// row's price is) against the good's bounds, on both lists; not the market's stored price (PriceHere)
Deal DealFor(u32 arch, bool playerSide)
{
    const float price = Docked() && dealers::Ready() ? dealers::Price(dealers::Market(), dealers::C().arch2good(arch)) : 0.0f;
    if (price <= 0) // (0: not traded here; a traded good's is 1 or more)
        return DealUnknown;
    DealBounds b;
    if (price < 0 || !DealBoundsOf(arch, playerSide, b))
        return DealUnknown;
    // (the game asks its own good side first: a good whose two bounds meet is good there, not bad)
    if (playerSide)
        return price >= b.high ? DealGood : price <= b.low ? DealLow : DealFair;
    return price <= b.low ? DealGood : price < b.high ? DealFair : DealHigh;
}
float VolumeOf(u32 arch)
{
    const uintptr_t e = Arch(F().getEquip, arch);
    return e ? F32(e + 0x5C) : -1;
}
float BasePrice(u32 arch)
{
    const u8* g = GoodOf(arch);
    return g ? F32(reinterpret_cast<uintptr_t>(g) + 0x58) : -1;
}
bool KnowsMarkets()
{
    const Fns& f = F();
    return f.firstBase && f.nextBase && f.getSystem && f.baseDataList && f.baseData && exe::VisitLookup.ok() && exe::BaseListed.ok();
}
void TestKnownFault() { g_testKnownFault = true; }
bool KnownMarkets(u32 arch, u32 good, std::vector<KnownMarket>& out)
{
    out.clear();
    std::vector<KnownBase> known(4096);
    const int n = arch && good ? KnownBases(known.data(), static_cast<int>(known.size())) : -1;
    static bool said = false;
    if (n == static_cast<int>(known.size()) && !said)
        said = true, Log("baseinfo: %d known bases and perhaps more: BEST PRICES lists the first %d (said once)", n, n);
    const float own = BasePrice(arch); // (a base with no entry for it pays the good's own price and sells none)
    for (int i = 0; i < n; ++i)
    {
        float price = 0;
        int stock = 0;
        const int entry = ClientEntry(known[i].base, good, price, stock);
        if (entry < 0 || (!entry && own < 0))
            continue;
        KnownMarket m;
        m.base = known[i].base, m.name = TrimW(text::Ids(known[i].name)), m.system = TrimW(text::Ids(SystemStrid(known[i].system)));
        m.price = static_cast<long long>(entry ? price : own), m.sells = entry && stock != 0;
        out.push_back(std::move(m));
    }
    return n >= 0;
}
const char* IconFile(u32 arch)
{
    const u8* g = arch ? GoodOf(arch) : nullptr;
    const char* f = g ? reinterpret_cast<const char*>(static_cast<uintptr_t>(U32(reinterpret_cast<uintptr_t>(g) + 0x78))) : nullptr;
    return f && *f ? f : nullptr;
}
bool Standing(const char* group, float& out) { return StandingOf(group, out); }

std::wstring BaseName() { return BaseNameOf(Docked() ? Mem<u32>(exe::PlayerBase) : 0); }
std::wstring BaseNameOf(u32 base)
{
    static std::unordered_map<u32, std::wstring> cache;
    if (!base)
        return L"";
    if (auto it = cache.find(base); it != cache.end())
        return it->second;
    const u32 strid = BaseStrid(base);
    const std::wstring name = strid ? TrimW(text::Ids(strid)) : L"";
    if (!name.empty()) // (none yet: asked again - a saved game's base can be asked for before the game has loaded its bases)
        cache[base] = name;
    return name;
}

// The room the player is in, a location id: the client's own location controller first (exe::RoomInfoOwner +0x38, its base +0x34; the room UI's own
// key, docs\game\bases.md "The current room"), one path for both modes; the in-process server's pub::Player::GetLocation where it has none (multiplayer's
// server.dll holds no world: it fails there, and no room word was underlined nor the card's room line shown, audit 262_). 0 unknown.
static u32 LocationNow()
{
    if (exe::RoomInfoOwner.ok())
    {
        const uintptr_t owner = exe::RoomInfoOwner.get();
        const u32 base = U32(owner + 0x34), loc = U32(owner + 0x38);
        if (loc && base && base == Mem<u32>(exe::PlayerBase))
            return loc;
    }
    u32 loc = 0;
    return CallU(F().location, loc) == 0 ? loc : 0;
}

std::string RoomKey()
{
    static std::unordered_map<u32, std::string> cache;
    if (!Docked())
        return "";
    const Fns& f = F();
    const u32 loc = LocationNow();
    if (!loc)
        return "";
    if (auto it = cache.find(loc); it != cache.end())
        return it->second;
    char room[128], base[128];
    if (!Nick(f.locNick, loc, room, sizeof(room)) || !Nick(f.baseNick, Mem<u32>(exe::PlayerBase), base, sizeof(base)))
        return "";
    std::string r = room;
    const size_t bl = strlen(base);
    if (r.size() > bl + 1 && _strnicmp(r.c_str(), base, bl) == 0 && r[bl] == '_')
        r = r.substr(bl + 1);
    else if (const size_t us = r.rfind('_'); us != std::string::npos)
        r = r.substr(us + 1);
    return cache[loc] = r;
}

std::wstring RoomName()
{
    static std::unordered_map<u32, std::wstring> cache;
    if (!Docked())
        return L"";
    const Fns& f = F();
    const u32 loc = LocationNow();
    if (!loc)
        return L"";
    if (auto it = cache.find(loc); it != cache.end())
        return it->second;
    char room[128], base[128];
    if (!Nick(f.locNick, loc, room, sizeof(room)) || !Nick(f.baseNick, Mem<u32>(exe::PlayerBase), base, sizeof(base)))
        return L"";
    // the room's nickname is the base's plus "_<Room>" (Li01_01_ShipDealer)
    std::string r = room;
    const size_t bl = strlen(base);
    if (r.size() > bl + 1 && _strnicmp(r.c_str(), base, bl) == 0 && r[bl] == '_')
        r = r.substr(bl + 1);
    else if (const size_t us = r.rfind('_'); us != std::string::npos)
        r = r.substr(us + 1);
    // the game's own name for it: the room bar button whose hotspot switches to this room (its record's label is the
    // room's name, "ShipDealer") carries it as its hint ("Ship Dealer", "Commodity Trader", "Launch Pad")
    for (const room::Hotspot& h : room::Hotspots())
        if (h.behaviour == 1 && _stricmp(h.label.c_str(), r.c_str()) == 0)
        {
            const std::wstring t = HintText(h.ctl);
            if (!t.empty())
            {
                return cache[loc] = str::Upper(t);
            }
        }
    // the NavBar not built yet (a room's entry): the nickname's word, CamelCase split - not cached
    std::wstring w;
    for (size_t i = 0; i < r.size(); ++i)
    {
        const char ch = r[i];
        if (i > 0 && isupper(static_cast<u8>(ch)) && islower(static_cast<u8>(r[i - 1])))
            w += L' ';
        w += static_cast<wchar_t>(toupper(static_cast<u8>(ch)));
    }
    return w;
}

std::wstring SystemName()
{
    static std::unordered_map<u32, std::wstring> cache;
    const u32 sys = exe::PlayerSystem.ok() ? Mem<u32>(exe::PlayerSystem) : 0;
    if (!sys)
        return L"";
    if (auto it = cache.find(sys); it != cache.end())
        return it->second;
    const u32 strid = SystemStrid(sys);
    return cache[sys] = strid ? TrimW(text::Ids(strid)) : L"";
}

std::wstring ShipName()
{
    u32 arch = ClientShipArch(); // (the client's copy first: multiplayer too)
    if (!arch && CallU(F().shipId, arch) != 0)
        arch = 0;
    return arch ? shipname::Name(arch) : L"";
}

long long Credits() { return hudinfo::Credits(); }

// pub::Player::GetRank (Server.dll), single player's client 1, as space::ReadArea reads it; -1 unknown (multiplayer: the client's server is not here)
static int RankOf(int(__cdecl* getRank)(const u32&, int&))
{
    const u32 client = 1;
    int rank = -1;
    __try
    {
        if (getRank(client, rank) != 0)
            rank = -1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        rank = -1;
    }
    return rank;
}
int PlayerLevel()
{
    static auto getRank = reinterpret_cast<int(__cdecl*)(const u32&, int&)>(GetProcAddress(GetModuleHandleA("server.dll"), "?GetRank@Player@pub@@YAHABIAAH@Z"));
    return getRank && !space::Multiplayer() ? RankOf(getRank) : -1;
}

bool Cargo(int& used, int& capacity)
{
    used = capacity = -1;
    const Fns& f = F();
    u32 arch = ClientShipArch(); // (the client's copy first: multiplayer too)
    if (!arch)
    {
        // no ship by the client's copy: the server's answer says whether there is none (a new character before its first ship,
        // M01's Manhattan): then the game's own figures are 0 / 0, as the dealer window's hold (exe::WindowHold 0x4C63E0 skips a ship
        // archetype of 0). Unknown (no server here: multiplayer) stays unknown
        u32 server = 0;
        if (CallU(f.shipId, server) != 0)
            return false;
        if (!server)
            return used = capacity = 0, true;
        arch = server;
    }
    const uintptr_t ship = Arch(f.getShip, arch);
    if (!ship)
        return false;
    const float cap = F32(ship + 0x100); // Archetype::Ship hold_size (core\game\ai.cpp kArchHold)
    const float left = HoldLeft();
    if (!(cap > 0) || left < 0 || left > cap + 0.5f)
        return false;
    capacity = static_cast<int>(cap + 0.5f);
    used = static_cast<int>(cap - left + 0.5f);
    return true;
}

// ================= controls
void Refresh()
{
    g_visible.clear();
    if (!exe::UiControls.ok())
        return;
    __try
    {
        const u32 head = Mem<u32>(exe::UiControls);
        u32 node = head ? Mem<u32>(head + 4) : 0;
        for (int guard = 0; node && node != head && guard < 6000; ++guard, node = Mem<u32>(node + 4))
        {
            const u32 ctl = Mem<u32>(node + 8);
            if (!ctl || !(Mem<u8>(ctl + 0x6C) & 1))
                continue;
            Ctl c;
            c.ctl = ctl;
            c.vt = Mem<u32>(ctl);
            memcpy(c.name, reinterpret_cast<const void*>(ctl + 0x18), 32);
            c.name[32] = 0;
            g_visible.push_back(c);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        g_visible.clear();
    }
}

const std::vector<Ctl>& Visible() { return g_visible; }

u32 Find(const char* name, int nth)
{
    for (const Ctl& c : g_visible)
        if (strcmp(c.name, name) == 0 && --nth <= 0)
            return c.ctl;
    return 0;
}

std::wstring HintText(u32 ctl)
{
    if (!ctl || !exe::ControlHintSet.ok())
        return L"";
    const u32 ids = U32(ctl + 0xCC);
    return ids ? TrimW(text::Ids(ids)) : L"";
}

std::string ButtonPicture(u32 ctl)
{
    char path[0x100];
    if (!ctl || !exe::ControlMeshGet.ok() || !(exe::VtIconButton.is(U32(ctl)) || exe::VtImage.is(U32(ctl))) || !Read(ctl + 0xD0, path, sizeof path))
        return "";
    const size_t n = strnlen(path, sizeof path);
    if (n == sizeof path || n < 4 || _stricmp(path + n - 4, ".3db"))
        return "";
    return "DATA\\" + std::string(path, n);
}
bool ButtonTurns(u32 ctl)
{
    u8 turns = 0;
    return ctl && exe::VtIconButton.is(U32(ctl)) && Read(ctl + 0x332, &turns, 1) && turns != 0;
}

// ================= dealers
namespace
{
// The dealer window (NN_Dealer, vt checked) among the visible controls, 0 none.
u32 DealerWindow()
{
    const u32 d = Find("NN_Dealer");
    return d && exe::VtDealer.ok() && exe::VtDealer.is(U32(d)) ? d : 0;
}
} // namespace

bool PendingPurchase(Transfer& out)
{
    out = Transfer();
    const u32 dealer = DealerWindow();
    if (!dealer || !exe::DealerSelectedGood.ok())
        return false;
    // the dealer's own list: +0x360 = 0 (the player's list points at the dealer there), +0x3A4 the selected row,
    // +0x978 its kind (docs\game\windows.md "Equipment dealer")
    if (U32(dealer + 0x360) != 0 || static_cast<int>(U32(dealer + 0x3A4, 0xFFFFFFFF)) < 0)
        return false;
    if (!Find("BuySellTradeButton"))
        return false; // the game offers no purchase (nothing fits / affordable)
    // a row of the player's list selected = a sale, not a purchase (NN_Inventory's own +0x3A4)
    if (const u32 inv = Find("NN_Inventory"); inv && static_cast<int>(U32(inv + 0x3A4, 0)) >= 0)
        return false;
    // the quantity: the slider's position (range 1 .. n + 1); a single item (equipment) has no slider: 1
    if (const u32 slider = Find("QuantitySlider"))
    {
        float range[2] = {}, pos = -1;
        if (!Read(slider + 0x3C0, range, 8) || !Read(slider + 0x3C8, &pos, 4) || pos < 1 || pos > range[1])
            return false;
        out.qty = static_cast<int>(pos + 0.5f);
    }
    else
        out.qty = 1;
    out.side = static_cast<int>(U32(dealer + 0x978));
    out.good = hk::Call<u32(__thiscall*)(u32)>(exe::DealerSelectedGood, dealer);
    if (!out.good)
        return false;
    const Fns& f = F();
    out.unitPrice = MarketPrice(Mem<u32>(exe::PlayerBase), out.good);
    // the good's equipment archetype (same nickname, so the same id): its volume (Archetype::Equipment +0x5C)
    if (const uintptr_t e = Arch(f.getEquip, out.good))
        out.volume = F32(e + 0x5C);
    return true;
}

Deal DealOf(u32 mark)
{
    if (!mark || !exe::ControlHintSet.ok() || !exe::DealMarkBuy.ok() || !exe::DealMarkSell.ok())
        return DealUnknown;
    switch (U32(mark + 0xCC))
    {
    case 1047: return DealGood; // green square
    case 1049: return DealFair; // yellow square
    case 1048: return DealHigh; // red square
    case 1050: return DealGood; // green circle (selling)
    case 1052: return DealFair; // yellow circle
    case 1051: return DealLow;  // red circle
    default: return DealUnknown;
    }
}

// A munition's own energy_damage, without its explosion's (space::MunitionOf's has both), and constants.ini
// [ShieldEquipConsts] HULL_DAMAGE_FACTOR, from the files, read once (as core\game\round_tables.cpp reads them).
static bool EnergyDamage(u32 munition, float& energy, float& factor)
{
    static bool loaded = false;
    static std::unordered_map<u32, float> energyOf;
    static float hullFactor = 0.5f;
    if (!loaded)
    {
        loaded = true;
        HMODULE common = GetModuleHandleA("common.dll");
        auto createId = common ? reinterpret_cast<u32(__cdecl*)(const char*)>(GetProcAddress(common, "?CreateID@@YAIPBD@Z"))
                               : nullptr;
        if (createId)
        {
            for (const auto& s : ini::Read(ini::DataPath("EQUIPMENT\\weapon_equip.ini")))
                if (s.type == "munition")
                    if (const auto* n = s.Get("nickname"))
                        if (const auto* e = s.Get("energy_damage"))
                            energyOf[createId(n->c_str())] = static_cast<float>(atof(e->c_str()));
            for (const auto& s : ini::Read(ini::DataPath("constants.ini")))
                if (s.type == "shieldequipconsts")
                    if (const auto* f = s.Get("hull_damage_factor"))
                        hullFactor = static_cast<float>(atof(f->c_str()));
        }
    }
    factor = hullFactor;
    const auto it = energyOf.find(munition);
    energy = it != energyOf.end() ? it->second : 0.0f; // (no energy_damage line = none)
    return !energyOf.empty();
}
float HullToShield()
{
    float energy = 0, factor = 0;
    EnergyDamage(0, energy, factor);
    return factor;
}

// The client's part of an archetype (Root +4; it names its archetype at +0x14) holds the list: first +0x24, end +0x28, {file, level} each
// (its reader 0x406DC0, its loader 0x407100)
std::vector<std::string> MaterialFiles(u32 arch, bool ship)
{
    std::vector<std::string> out;
    const uintptr_t root = Arch(ship ? F().getShip : F().getEquip, arch), part = root ? U32(root + 4) : 0;
    if (!part || U32(part + 0x14) != root)
        return out;
    const uintptr_t first = U32(part + 0x24), end = U32(part + 0x28);
    constexpr uintptr_t kPair = 8, kMost = 16;
    if (!first || end < first || (end - first) % kPair || end - first > kMost * kPair)
        return out;
    for (uintptr_t at = first; at < end; at += kPair)
    {
        char file[MAX_PATH] = {};
        const uintptr_t name = U32(at);
        for (size_t i = 0; name && i + 1 < sizeof file && Read(name + i, &file[i], 1) && file[i]; ++i)
            ;
        file[sizeof file - 1] = 0;
        if (file[0])
            out.push_back(file);
    }
    return out;
}

bool GunOf(u32 arch, Gun& out)
{
    out = Gun();
    const Fns& f = F();
    const uintptr_t g = Arch(f.getEquip, arch);
    if (!g || !hk::IsExportedClass(reinterpret_cast<const void*>(g), "common.dll", "??_7Gun@Archetype@@6B@"))
        return false;
    out.arch = arch;
    out.name = hudinfo::EquipName(arch);
    // Archetype::Launcher: refire_delay +0x90, muzzle_velocity +0x94 (Common.dll's ini reader 0x62F6150..), projectile id
    // +0x98 (CELauncher's ctor 0x62992B0 looks it up); Gun: hp_gun_type vector begin +0xC0 / end +0xC4 of u32 (read in game 25 Oct 2026: Justice Mk I = {15})
    const float refire = F32(g + 0x90), muzzle = F32(g + 0x94), power = F32(g + 0x8C); // power_usage +0x8C (world_objects.h)
    const u32 proj = U32(g + 0x98);
    out.rate = refire > 0.001f ? 1.0f / refire : -1;
    out.speed = muzzle > 0 ? muzzle : -1;
    if (out.rate > 0 && power >= 0 && power < 1e6f)
        out.energyPs = power * out.rate;
    if (const space::MunitionRead m = space::MunitionOf(reinterpret_cast<const void*>(Arch(f.getEquip, proj))); m.arch && !m.mine)
    {
        out.damage = m.hull, out.homing = m.Homes();
        out.range = muzzle > 0 && m.life > 0 ? muzzle * m.life : -1;
        if (out.rate > 0 && out.damage >= 0)
        {
            out.hullDps = out.damage * out.rate;
            float energy = 0, factor = 0.5f;
            if (EnergyDamage(proj, energy, factor))
                out.shieldDps = (out.damage * factor + energy) * out.rate;
        }
    }
    const u32 b = U32(g + 0xC0), e = U32(g + 0xC4);
    if (b && e >= b && (e - b) % 4 == 0 && (e - b) / 4 <= 32)
        for (u32 p = b; p < e; p += 4)
            out.hpTypes.push_back(U32(p));
    return true;
}

// An equipment list's items (MSVCP60 list of EquipDesc: node +8 the desc - +0xC archetype, +0x10 hardpoint, +0x14 mounted,
// +0x1C count from the node), bounded
static void WalkEquipment(u32 head, std::vector<Item>& out)
{
    int n = 0;
    for (u32 node = U32(head); node && node != head && n < 256; node = U32(node), ++n)
    {
        Item it;
        it.arch = U32(node + 0x0C);
        it.count = static_cast<int>(U32(node + 0x1C));
        u8 m = 0;
        Read(node + 0x14, &m, 1);
        it.mounted = m != 0;
        Read(node + 0x18, &it.health, 4);
        char hp[33] = {};
        if (const u32 p = U32(node + 0x10))
            if (Read(p, hp, 32))
                hp[32] = 0, it.hardpoint = hp;
        out.push_back(it);
    }
}

std::vector<Item> ServerEquipment();
// The client's copy first (exe::PlayerEquipList: both modes), the in-process server's list where it has none
std::vector<Item> Equipment()
{
    std::vector<Item> out;
    if (exe::PlayerEquipList.ok())
        if (const u32 head = Mem<u32>(exe::PlayerEquipList))
            WalkEquipment(head, out);
    return out.empty() ? ServerEquipment() : out;
}

std::vector<Item> ServerEquipment()
{
    std::vector<Item> out;
    const Fns& f = F();
    const u8* fn = f.enumCargo;
    // pub::Player::EnumerateCargo's own code says where the list is (core\game\space_debug.cpp EquipmentList, verified
    // 20 Oct 2026): the instructions it relies on are checked first
    static const struct
    {
        int at;
        const char* bytes;
        int n;
    } sig[] = {{0x11, "\x8B\x35", 2},
               {0x1E, "\x8B\x35", 2},
               {0x24, "\x69\xD2\x18\x04\x00\x00", 6},
               {0x2A, "\x8B\xBC\x32\x48\x03\x00\x00", 7},
               {0x3B, "\x8D\x8C\x31\x60\xFE\xFF\xFF", 7},
               {0x43, "\x8B\x59\x04", 3},
               {0x57, "\x8A\x46\x14", 3},
               {0x5E, "\x8B\x46\x0C", 3},
               {0x64, "\x8B\x4E\x1C", 3},
               {0x6F, "\x66\x8B\x46\x0A", 4}};
    if (!fn)
        return out;
    u8 code[0x80];
    if (!Read(reinterpret_cast<uintptr_t>(fn), code, sizeof(code)))
        return out;
    for (const auto& s : sig)
        if (memcmp(code + s.at, s.bytes, s.n) != 0)
            return out;
    const u32 count = U32(U32(reinterpret_cast<uintptr_t>(fn) + 0x13));
    const u32 arr = U32(U32(reinterpret_cast<uintptr_t>(fn) + 0x20));
    if (!arr || kClient - 1 >= count || !U32(arr + (kClient - 1) * 0x418 + 0x348))
        return out;
    WalkEquipment(U32(arr + kClient * 0x418 - 0x1A0 + 4), out);
    return out;
}

bool CompareSelected(Gun& selected, Gun& mounted)
{
    selected = Gun(), mounted = Gun();
    const u32 dealer = DealerWindow();
    if (!dealer || !exe::DealerSelectedGood.ok() || U32(dealer + 0x360) != 0 ||
        static_cast<int>(U32(dealer + 0x3A4, 0xFFFFFFFF)) < 0)
        return false;
    const u32 good = hk::Call<u32(__thiscall*)(u32)>(exe::DealerSelectedGood, dealer);
    if (!GunOf(good, selected))
        return false;
    // the mounted gun it competes with: one sharing a hardpoint type, else the first of the same kind (gun or missile
    // launcher: the munition's seeker) - a class 2 gun goes on a class 2 hardpoint that holds a class 1 gun now
    bool kindMatch = false;
    for (const Item& it : Equipment())
    {
        Gun g;
        if (!it.mounted || !GunOf(it.arch, g))
            continue;
        for (u32 t : g.hpTypes)
            if (std::find(selected.hpTypes.begin(), selected.hpTypes.end(), t) != selected.hpTypes.end())
            {
                mounted = g;
                return true;
            }
        if (!kindMatch && g.homing == selected.homing)
            mounted = g, kindMatch = true;
    }
    return kindMatch;
}

// ================= the ship dealer
long long HullTradeIn()
{
    const u32 ship = ClientShipArch();
    return ship && exe::ShipTradeIn.ok() ? hk::Call<int(__cdecl*)(u32, bool)>(exe::ShipTradeIn, ship, true) : -1;
}
bool SelectedShip(ShipOffer& out)
{
    out = ShipOffer();
    const u32 st = Find("NN_ShipTrader");
    if (!st || !exe::VtShipTrader.ok() || !exe::VtShipTrader.is(U32(st)) || !exe::ShipTraderStatus.ok() ||
        !exe::ShipTraderLevel.ok() || !exe::ShipTraderAfford.ok())
        return false;
    const int sel = static_cast<int>(U32(st + 0x3D0, 0xFFFFFFFF));
    const int n = static_cast<int>(U32(st + 0x3CC)); // the offered ships (3 at Manhattan)
    if (sel < 0 || sel >= 3 || sel >= n)
        return false;
    out.selected = sel;
    out.price = static_cast<int>(U32(st + 0x3A8 + 4 * sel));
    out.budget = static_cast<int>(U32(st + 0x3A4));
    out.credits = Credits();
    const u32 status = U32(st + 0x3FC + 4 * sel);
    if (status == 1)
        out.refusal = 1, out.level = static_cast<int>(U32(st + 0x408 + 4 * sel));
    else if (status == 2)
        out.refusal = 2;
    else if (out.price > out.budget)
        out.refusal = 3;
    return true;
}

// ================= room characters
namespace
{
bool IsCharacter(void* obj) { return obj && exe::VtCharacter.ok() && exe::VtCharacter.is(U32(reinterpret_cast<uintptr_t>(obj))); }
} // namespace

bool CharacterHovered(void* obj)
{
    u8 v = 0;
    return IsCharacter(obj) && Read(reinterpret_cast<uintptr_t>(obj) + 0x2F8, &v, 1) && v;
}

bool CharacterIsPlayer(void* obj)
{
    i32 kind = 0;
    return IsCharacter(obj) && Read(reinterpret_cast<uintptr_t>(obj) + 0x170, &kind, 4) && kind == 1;
}

bool CharacterTalking(void* obj)
{
    u8 v = 0;
    return IsCharacter(obj) && Read(reinterpret_cast<uintptr_t>(obj) + 0x36C, &v, 1) && v;
}

bool CharacterScreenRect(void* obj, float& x, float& y, float& w, float& h)
{
    if (!IsCharacter(obj))
        return false;
    // +0x2F4 -> the character's pick box: +4 back to the character, +0x10 int x, y, w, h in screen pixels (top-left
    // origin), kept by the game's per-frame update; the native card's box starts at its x (0x444C09..)
    const uintptr_t o = reinterpret_cast<uintptr_t>(obj);
    const u32 box = U32(o + 0x2F4);
    i32 r[4] = {};
    if (!box || U32(box + 4) != static_cast<u32>(o) || !Read(box + 0x10, r, sizeof(r)) || r[2] <= 0 || r[3] <= 0 ||
        r[2] > 20000 || r[3] > 20000)
        return false;
    x = static_cast<float>(r[0]), y = static_cast<float>(r[1]), w = static_cast<float>(r[2]), h = static_cast<float>(r[3]);
    return true;
}

bool CharacterCard(void* obj, Card& out)
{
    out = Card();
    if (!IsCharacter(obj) || !exe::CharTooltipText.ok())
        return false;
    const uintptr_t o = reinterpret_cast<uintptr_t>(obj);
    const u32 p = U32(o + 0x2FC);
    wchar_t buf[256] = {};
    if (!p || !Read(p, buf, sizeof(buf) - 2))
        return false;
    buf[255] = 0;
    std::vector<std::wstring> lines;
    std::wstring cur;
    for (const wchar_t* c = buf; *c; ++c)
        if (*c == L'\n')
            lines.push_back(TrimW(cur)), cur.clear();
        else
            cur += *c;
    lines.push_back(TrimW(cur));
    lines.erase(std::remove(lines.begin(), lines.end(), std::wstring()), lines.end());
    if (lines.empty())
        return false;
    out.name = lines.back();
    if (lines.size() >= 2)
    {
        out.faction = lines.front();
        for (size_t i = 1; i + 1 < lines.size(); ++i)
            out.role += (out.role.empty() ? L"" : L" ") + lines[i];
        out.attitude = Attitude(out.faction); // (reads the factions)
        if (const auto it = g_factions.find(out.faction); it != g_factions.end())
            for (const char c : it->second.front())
                out.group += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }
    return true;
}

// ================= debug
std::string Status()
{
    std::ostringstream o;
    o << "docked " << Docked() << " base \"" << text::Utf8(BaseName()) << "\" room \"" << text::Utf8(RoomName())
      << "\" system \"" << text::Utf8(SystemName()) << "\" ship \"" << text::Utf8(ShipName()) << "\" credits "
      << Credits();
    int used = -1, cap = -1;
    Cargo(used, cap);
    o << " cargo " << used << "/" << cap << "\n";
    Transfer t;
    if (PendingPurchase(t))
        o << "purchase good=" << t.good << " qty=" << t.qty << " price=" << t.unitPrice << " volume=" << t.volume
          << " side=" << t.side << "\n";
    else
        o << "purchase -\n";
    Gun s, m;
    if (CompareSelected(s, m))
        o << "compare " << text::Utf8(s.name) << " dmg=" << s.damage << " rate=" << s.rate << " range=" << s.range
          << " vs " << text::Utf8(m.name) << " dmg=" << m.damage << " rate=" << m.rate << " range=" << m.range << "\n";
    ShipOffer so;
    if (SelectedShip(so))
        o << "ship sel=" << so.selected << " refusal=" << so.refusal << " level=" << so.level << " price=" << so.price
          << " budget=" << so.budget << " credits=" << so.credits << "\n";
    return o.str();
}

std::string Research(const std::string& what)
{
    std::istringstream in(what);
    std::string op;
    in >> op;
    std::ostringstream o;
    if (op == "ids") // ids <n>: a string id's text
    {
        u32 id = 0;
        in >> id;
        o << id << " \"" << text::IdsUtf8(id) << "\"";
    }
    else if (op == "equip") // the player's equipment list (server side)
    {
        for (const Item& it : Equipment())
        {
            Gun g;
            const bool gun = GunOf(it.arch, g);
            o << "arch=" << it.arch << " count=" << it.count << " mounted=" << it.mounted << " hp=" << it.hardpoint;
            if (gun)
            {
                o << " gun \"" << text::Utf8(g.name) << "\" dmg=" << g.damage << " rate=" << g.rate << " range=" << g.range
                  << " hptypes=";
                for (u32 t : g.hpTypes)
                    o << t << ",";
            }
            o << "\n";
        }
    }
    else if (op == "gun") // gun <arch>
    {
        u32 a = 0;
        in >> a;
        Gun g;
        if (GunOf(a, g))
        {
            o << "\"" << text::Utf8(g.name) << "\" dmg=" << g.damage << " rate=" << g.rate << " range=" << g.range << " hptypes=";
            for (u32 t : g.hpTypes)
                o << t << ",";
        }
        else
            o << "not a gun";
    }
    else if (op == "feel") // feel <group nickname>: the player's standing with it (raw)
    {
        std::string nick;
        in >> nick;
        const Fns& f = F();
        int rep = 0;
        u32 group = 0;
        float feel = -9;
        const u32 c = kClient;
        const int r1 = f.playerRep ? f.playerRep(c, rep) : -1;
        const int r2 = f.repGroup ? f.repGroup(group, nick.c_str()) : -1;
        const int r3 = f.feeling && rep && group ? f.feeling(rep, group, feel) : -1;
        o << "rep=" << rep << " (" << r1 << ") group=" << group << " (" << r2 << ") feel=" << feel << " (" << r3
          << ") attitude=" << FeelingFor(nick.c_str());
    }
    else if (op == "arch") // arch <id>: the equipment archetype's address (for peek)
    {
        u32 a = 0;
        in >> a;
        char b[32];
        sprintf_s(b, "0x%08X", static_cast<unsigned>(Arch(F().getEquip, a)));
        o << b;
    }
    else if (op == "hints") // every visible control with a hint IDS
    {
        Refresh();
        for (const Ctl& c : g_visible)
            if (const u32 ids = U32(c.ctl + 0xCC); ids && ids < 0x200000)
                o << c.name << " " << ids << " \"" << text::IdsUtf8(ids) << "\"\n";
    }
    else
        o << "baseinfo research: ids <n> | equip | gun <arch> | hints";
    return o.str();
}
} // namespace baseinfo
