// The dealers from the client's own data (dealers.h).
#include "dealers.h"
#include "mend_rule.h"

#include "flexe.h"
#include "log.h"
#include "safemem.h"
#include "game/baseinfo.h"
#include "game/gamedata.h"
#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/space.h"
#include "game/world_objects.h"
#include "game/screens/levelgate.h"
#include "game/screens/mount_rules.h"
#include "game/screens/screen_rules.h"

#include <algorithm>
#include <climits>
#include <type_traits>

namespace dealers
{
namespace
{
template <class T> T At(uintptr_t a) // the value at an address, 0 where it cannot be read
{
    T v{};
    return a && safemem::Read(a, &v, sizeof v) ? v : T{};
}
uintptr_t Ptr(const void* p) { return reinterpret_cast<uintptr_t>(p); }
struct Snap
{
    u32 base = 0;
    std::vector<u16> ids;
} g_snap;
struct Traded
{
    u32 base = 0, loads = 0;                // of which visit, in which game loaded
    std::vector<std::pair<u32, int>> goods; // good, how many the base has more (sold to it) or fewer (bought)
} g_traded;

// The window's mode-3 middle keys (0x483230): the equipment's type, then a flag (launchers with special ammo, some munitions).
int TypeKey(u32 arch) { return EquipType(C().getEquip(arch)); }
int FlagKey(u32 arch)
{
    const u8* eq = C().getEquip(arch);
    const uintptr_t e = Ptr(eq);
    const int t = EquipType(eq);
    if (t == 0x11)
    {
        if (At<u8>(e + space::kGunAutoTurret))
            return 1;
        const u32 ammoName = At<u32>(e + 0x98); // the launcher's projectile archetype id (ID_String)
        const u8* am = ammoName ? C().getEquip(ammoName) : nullptr;
        return am && EquipType(am) == 0x1F && At<u32>(Ptr(am) + 0x90) ? 1 : 0;
    }
    if (t == 0x1F)
    {
        const u32 k = At<u32>(e + 0xA8);
        return k == 10 || k == 0x23 ? 1 : 0;
    }
    return 0;
}
// The ammunition row's availability (0x482D80, run on the player's list for filter 1): an item held (mounted or not) that is a
// launcher, mine dropper or countermeasure dropper (type 0x11 / 0x12 / 0x13) whose projectile (+0x98) is this ammunition.
bool LauncherHeldFor(u32 ammoArch)
{
    for (const Desc& d : Held())
    {
        const u8* eq = C().getEquip(d.arch);
        const int t = EquipType(eq);
        if (t != 0x11 && t != 0x12 && t != 0x13)
            continue;
        const u32 ammoName = At<u32>(Ptr(eq) + 0x98);
        const u8* am = ammoName ? C().getEquip(ammoName) : nullptr;
        if (am && At<u32>(Ptr(am) + 8) == ammoArch)
            return true;
    }
    return false;
}
} // namespace

const Common& C()
{
    static Common c = []
    {
        Common r;
        HMODULE m = GetModuleHandleA("common.dll");
        if (!m)
            return r;
        auto get = [m](auto& p, const char* n) { p = reinterpret_cast<std::remove_reference_t<decltype(p)>>(GetProcAddress(m, n)); };
        get(r.findById, "?find_by_id@GoodList@@YAPBUGoodInfo@@I@Z");
        get(r.good2arch, "?Good2Arch@@YAII@Z");
        get(r.arch2good, "?Arch2Good@@YAII@Z");
        get(r.getEquip, "?GetEquipment@Archetype@@YAPAUEquipment@1@I@Z");
        get(r.getShip, "?GetShip@Archetype@@YAPAUShip@1@I@Z");
        get(r.combinable, "?arch_is_combinable@@YA_NI@Z");
        get(r.maxAmmo, "?MAX_PLAYER_AMMO@@3HA");
        get(r.matchingCargo, "?find_matching_cargo@EquipDescList@@QBEPBUEquipDesc@@IHM@Z");
        get(r.findItem, "?find_equipment_item@EquipDescList@@QBEPBUEquipDesc@@G@Z");
        get(r.occupied, "?get_cargo_space_occupied@EquipDescList@@QBEMXZ");
        get(r.createId, "?CreateID@@YAIPBD@Z");
        get(r.singlePlayer, "?SinglePlayer@@YA_NXZ");
        get(r.cacheClear, "?clear@CacheString@@QAEXXZ");
        get(r.stringAlloc, "?StringAlloc@@YAPADPBD_N@Z");
        r.ok = r.findById && r.good2arch && r.arch2good && r.getEquip && r.getShip && r.combinable && r.maxAmmo &&
               r.matchingCargo && r.findItem && r.occupied && r.createId && r.singlePlayer && r.cacheClear && r.stringAlloc;
        return r;
    }();
    return c;
}
bool Ready() { return C().ok && exe::MarketOf.ok() && exe::MarketGood.ok() && exe::MarketGoodPrice.ok() && exe::DealerClassOf.ok(); }
int ClassOf(u32 arch) { return exe::DealerClassOf.ok() ? hk::Call<int(__cdecl*)(u32)>(exe::DealerClassOf, arch) : kNoClass; }

int EquipType(const u8* eq)
{
    if (!eq)
        return -1;
    const u32 fn = At<u32>(At<u32>(Ptr(eq)) + 0x10);
    return fn ? reinterpret_cast<int(__thiscall*)(const void*)>(fn)(eq) : -1;
}
float Volume(u32 arch)
{
    const u8* eq = arch ? C().getEquip(arch) : nullptr;
    return eq ? At<float>(Ptr(eq) + 0x5C) : 0.0f;
}
bool MayThrow(const Desc& d)
{
    const u8* eq = d.arch ? C().getEquip(d.arch) : nullptr;
    return !d.mounted && !d.mission && eq && At<u8>(Ptr(eq) + 0x6C) != 0;
}

// ---- the client's stores
const void* ClientList() { return exe::PlayerEquipList.ok() ? reinterpret_cast<const void*>(exe::PlayerEquipList.get() - 4) : nullptr; }
Desc ReadDesc(uintptr_t d)
{
    Desc e;
    e.at = d;
    e.id = At<u16>(d + 2);
    e.arch = At<u32>(d + 4);
    if (const u32 s = At<u32>(d + 8))
    {
        char buf[64] = {};
        safemem::Read(s, buf, sizeof(buf) - 1);
        e.hp = buf;
    }
    e.mounted = At<u8>(d + 0xC) != 0;
    e.health = At<float>(d + 0x10);
    e.count = At<int>(d + 0x14);
    e.mission = At<u8>(d + 0x18);
    return e;
}
// [list + 4] its head node, node +0 next, +8 the EquipDesc
std::vector<Desc> ListItems(uintptr_t list)
{
    std::vector<Desc> out;
    const u32 head = At<u32>(list + 4);
    u32 n = At<u32>(head);
    for (int i = 0; head && n && n != head && i < 512; ++i, n = At<u32>(n))
        out.push_back(ReadDesc(n + 8));
    return out;
}
std::vector<Desc> Held() { return ClientList() ? ListItems(Ptr(ClientList())) : std::vector<Desc>(); }
int HeldCargo(u32 arch) // find_matching_cargo(arch, 0, 1.0)
{
    const u8* d = arch && ClientList() ? C().matchingCargo(ClientList(), arch, 0, 1.0f) : nullptr;
    return d ? At<int>(Ptr(d) + 0x14) : 0;
}
u32 Cash() { return Mem<u32>(exe::PlayerCash); }
u32 ShipArch() { return Mem<u32>(exe::PlayerShipArch); }
const u8* ShipData() { return ShipArch() ? C().getShip(ShipArch()) : nullptr; }
float HoldCap() // 0x4C4610
{
    const u8* s = ShipData();
    return s ? At<float>(Ptr(s) + 0x100) : 0.0f;
}
float HoldUsed() { return ClientList() ? C().occupied(ClientList()) : 0.0f; } // 0x4C4640
u32 Base() { return Mem<u32>(exe::PlayerBase); }

// ---- the market
u32 Market()
{
    const u32 base = Base();
    if (!base || !exe::MarketOf.ok() || !exe::RoomInfoOwner.ok())
        return 0;
    return hk::Call<u32(__thiscall*)(u32, u32)>(exe::MarketOf, static_cast<u32>(exe::RoomInfoOwner.get()), base);
}
uintptr_t Mgi(u32 market, u32 good) { return market && good ? hk::Call<u32(__thiscall*)(u32, u32)>(exe::MarketGood, market, good) : 0; }
int Stock(uintptr_t mgi) { return mgi ? At<int>(mgi + 0x1C) : 0; }
void Visit()
{
    const u32 loads = hostcalls::g.GameLoads ? hostcalls::g.GameLoads() : 0; // (a save loaded at the same base: its market is new)
    if (g_traded.base != Base() || g_traded.loads != loads)
        g_traded.base = Base(), g_traded.loads = loads, g_traded.goods.clear();
}
// The base has `n` more of a good (fewer: below 0). The window's own code writes this to the market's count beside its calls
// (+0x1C: 0x47EAB0 a purchase and its free rounds, 0x47EEA0 a sale); the calls themselves never do
void Move(u32 good, int n)
{
    Visit();
    for (auto& s : g_traded.goods)
        if (s.first == good)
            return void(s.second += n);
    g_traded.goods.emplace_back(good, n);
}
int Offer(u32 market, u32 good)
{
    const uintptr_t mgi = Mgi(market, good);
    if (!mgi)
        return 0;
    Visit();
    for (const auto& s : g_traded.goods)
        if (s.first == good)
            return std::max(0, Stock(mgi) + s.second);
    return Stock(mgi);
}
float Price(u32 market, u32 good) { return market && good ? hk::Call<float(__thiscall*)(u32, u32)>(exe::MarketGoodPrice, market, good) : 0.0f; }
int UnitPrice(u32 market, u32 good) { return static_cast<int>(Price(market, good)); } // ftol(0x438060), as the window takes it
// a DFS of the MSVCP60 tree (market +4 the head, head +4 the root; a node +0 left, +8 right, +0xC the key, +0x10 the
// MarketGoodInfo; the shared nil node's left is 0)
std::vector<std::pair<u32, uintptr_t>> MarketGoods(u32 market)
{
    std::vector<std::pair<u32, uintptr_t>> out;
    const u32 head = At<u32>(market + 4);
    std::vector<u32> stack;
    if (head && At<u32>(head + 4))
        stack.push_back(At<u32>(head + 4));
    while (!stack.empty() && out.size() < 4096)
    {
        const u32 n = stack.back();
        stack.pop_back();
        if (!n || n == head || At<u32>(n) == 0)
            continue;
        out.emplace_back(At<u32>(n + 0xC), n + 0x10);
        stack.push_back(At<u32>(n));
        stack.push_back(At<u32>(n + 8));
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return out;
}
// DealerPrice 0x47F040 asked with a stand-in of the player's window (dealers.h): of `this` it reads only the byte +0x35C (1: a
// dealer, then its +0x974), the ship model +0x330 (WindowHold 0x4C63E0: +0x348 the ship's archetype, +0x34C its list's occupied
// space) and the list +0x34C (find_matching_cargo: the ammunition held), read 18 Dec 2026 in its disassembly; the rest is zero. The
// list is the client's own header (allocator, head, size), so the game walks the client's nodes, reading only. Game thread only.
int BuyPrice(u32 market, u32 good)
{
    static bool said = false;
    const void* list = ClientList();
    // (no ship is no bar: the game's own window prices with none - its WindowHold 0x4C63E0 skips a ship archetype of 0 - so a new
    // character's first base, M01's Manhattan, shows the window's prices)
    if (!market || !good || !exe::DealerPrice.ok() || !list || !Base())
    {
        if (!said)
            said = true, Log("dealers: the dealer's price (DealerPrice 0x47F040) cannot be asked here (market %d, good %d, symbol %d, list %d, base %d): "
                             "shown as ?, not sold",
                             market ? 1 : 0, good ? 1 : 0, exe::DealerPrice.ok() ? 1 : 0, list ? 1 : 0, Base() ? 1 : 0);
        return kPriceUnknown;
    }
    alignas(16) static u8 standIn[0x1000];
    memset(standIn, 0, sizeof(standIn));
    const u32 ship = ShipArch();
    memcpy(standIn + 0x348, &ship, 4);
    memcpy(standIn + 0x34C, list, 12);
    return hk::Call<int(__thiscall*)(void*, u32)>(exe::DealerPrice, standIn, good); // (0: an entry of price 0, or no market)
}

// ---- the "may I" (0x4837A0 then 0x47FEF0's buy branch, from data)
int IdsOf(int reason)
{
    static const int kIds[12] = {0, 1150, 1151, 1152, 1168, 1563, 458782, 1591, 1599, 932, 933, 975};
    return reason > 0 && reason < 12 ? kIds[reason] : 0;
}
// Does the running game test the level at this check (the jump before it, levelgate.h; audit 199_)? Single player is asked by the
// callers; the jump's own reading covers HD Edition's "Remove level requirements" (skips it) and MPRep.dll (always runs it).
bool LevelTested(hk::Sym& gate)
{
    u8 b[2] = {0, 0};
    const bool read = gate.ok() && safemem::Read(gate.get(), b, 2); // (first: the bytes are passed by value)
    return levelgate::Tests(read, b[0], b[1]);
}
std::wstring NeedWord(u32 arch, hk::Sym& gate, std::wstring* yours)
{
    const gamedata::BaseFacts& b = gamedata::Base(Base());
    for (const gamedata::Need& n : b.needs)
        if (n.arch == arch)
        {
            const int level = baseinfo::PlayerLevel();
            if (n.level > 0 && level >= 0 && level < n.level && LevelTested(gate))
            {
                if (yours)
                    *yours = L"YOU: LEVEL " + std::to_wstring(level);
                return NeedLevel(n.level);
            }
            float standing = 0;
            if (n.rep > -1.0f && !b.owner.empty() && baseinfo::Standing(b.owner.c_str(), standing) && standing < n.rep)
            {
                if (yours)
                    *yours = L"YOU: REP " + screens::RepWord(standing);
                return L"NEEDS REP " + screens::RepWord(n.rep);
            }
            return L"";
        }
    return L"";
}
Fire MountedFire()
{
    Fire f;
    for (const baseinfo::Item& it : baseinfo::Equipment())
    {
        baseinfo::Gun g;
        if (it.mounted && baseinfo::GunOf(it.arch, g) && g.hullDps >= 0)
            ++f.guns, f.hull += g.hullDps, f.shield += std::max(0.0f, g.shieldDps), f.energy += std::max(0.0f, g.energyPs);
    }
    return f;
}
// The level with no window: the server's rank (pub::Player::GetRank, single player). Not the client's copy the window
// asks for (ClientRank): seen in game, a fresh start on a rank-2 save read 0 there until the first dealer window opened,
// which set it to 2. The client's copy only where the server's is unreadable.
int Level()
{
    const int s = baseinfo::PlayerLevel();
    return s >= 0 ? s : Mem<int>(exe::ClientRank);
}
float Standing() { return exe::BaseOwnerStanding.ok() ? hk::Call<float(__cdecl*)()>(exe::BaseOwnerStanding) : 1.0f; }
namespace
{
// how many more of `arch` the ship's own limits let it carry, less the held stack: nanobots and batteries (filter 3) at Ship
// +0x140 / +0x144 (a limit under 0: none), ammunition at MAX_PLAYER_AMMO; INT_MAX none. `limited`: a nanobot or a battery
int CarryRoom(u32 arch, int filter, bool& limited)
{
    const u32 nano = Mem<u32>(exe::NanobotArch), batt = Mem<u32>(exe::BatteryArch);
    limited = filter == kInternal && (arch == nano || arch == batt);
    if (limited && ShipData())
        if (const int lim = At<int>(Ptr(ShipData()) + (arch == nano ? 0x140 : 0x144)); lim >= 0)
            return lim - HeldCargo(arch);
    return filter == kAmmunition ? *C().maxAmmo - HeldCargo(arch) : INT_MAX;
}
// 0x47FEF0's level, then standing (the good's market entry +0x14 / +0x18): kNoLevel, kNoStanding or kMayGo
int Gate(uintptr_t mgi, float standing, int level)
{
    const float reqLevel = At<float>(mgi + 0x14), reqRep = At<float>(mgi + 0x18);
    if (C().singlePlayer() && level >= 0 && level < 999 && static_cast<float>(level) < reqLevel && LevelTested(exe::DealerLevelGateBuy))
        return kNoLevel;
    return standing < reqRep ? kNoStanding : kMayGo;
}
} // namespace
May MayBuy(u32 market, u32 good, int filter, float standing, int level)
{
    May r;
    if (!ShipArch())
        return r.reason = kNoShip, r;
    const uintptr_t mgi = Mgi(market, good);
    const int stock = Offer(market, good);
    if (!good || !mgi || stock < 1)
        return r;
    const int price = BuyPrice(market, good);
    if (price == kPriceUnknown)
        return r.reason = kNoPrice, r;
    const u32 q = price > 0 ? Cash() / static_cast<u32>(price) : 0;
    if (static_cast<int>(q) < 1)
        r.reason = kNoCredits, r.qty = 0;
    const u32 arch = C().good2arch(good);
    const gamedata::Versus fit = gamedata::Against(arch);
    if (r.reason == kMayGo)
    {
        if ((filter == kWeapons || filter == kExternal) && fit.freeHp)
            r.qty = std::min(static_cast<int>(q), std::min(stock, 1));
        else
        {
            const float vol = Volume(arch);
            const int room = vol != 0.0f ? mountrules::Units(HoldCap() - HoldUsed(), vol) : stock;
            int qty = std::max(0, std::min({room, static_cast<int>(q), stock}));
            bool limited = false;
            const int carry = CarryRoom(arch, filter, limited);
            if ((filter == kWeapons || filter == kExternal || filter == kInternal) && !limited && qty > 1)
                qty = 1;
            if (limited && ShipData())
            {
                qty = std::min(qty, carry);
                if (qty <= 0)
                    r.reason = arch == Mem<u32>(exe::NanobotArch) ? kNanobotsFull : kBatteriesFull, qty = 0;
            }
            if (filter == kAmmunition)
            {
                qty = std::min(qty, carry);
                if (qty < 1)
                    r.reason = kAmmunitionFull, qty = 0;
            }
            if (r.reason == kMayGo && room < 1)
                r.reason = kNoRoom, qty = 0;
            r.qty = r.reason ? 0 : qty;
        }
    }
    // 0x47FEF0: level, then standing, only after reasons 0 / 2; then the hardpoint for filters 0 / 2
    if (r.reason == kMayGo || r.reason == kNoCredits)
    {
        if (const int gate = Gate(mgi, standing, level))
            r.reason = gate, r.qty = 0;
        if (filter == kWeapons || filter == kExternal)
        {
            if (!fit.fits)
                r.reason = kNoHardpoint, r.qty = 0;
            else if (r.qty > 0 && !fit.freeHp)
                r.reason = kNoFreeHardpoint, r.qty = 0;
        }
    }
    return r;
}
Limit LimitOf(u32 market, u32 good, int filter, float standing, int level)
{
    Limit r;
    if (!ShipArch())
        return r.reason = kNoShip, r;
    const uintptr_t mgi = Mgi(market, good);
    const int stock = Offer(market, good);
    if (!good || !mgi || stock < 1)
        return r;
    const u32 arch = C().good2arch(good);
    bool limited = false;
    const int carry = CarryRoom(arch, filter, limited);
    r.most = (limited && ShipData()) || filter == kAmmunition ? std::max(0, std::min(stock, carry)) : stock;
    r.reason = Gate(mgi, standing, level);
    if ((filter == kWeapons || filter == kExternal) && !gamedata::Against(arch).fits)
        r.reason = kNoHardpoint; // (7 stands over 5 and 6, as in MayBuy)
    return r;
}
// The sale's refusal (0x47FEF0's sell branch): 1397 mission cargo, then 1324 an engine (the later write wins); 0 = may.
int MaySell(const Desc& d, bool trader)
{
    const int cls = ClassOf(d.arch);
    if (cls == kNoClass || (trader && cls != kCommodity) || d.count < 1)
        return -1; // not listed: nothing to sell
    int ids = 0;
    if (d.mission)
        ids = 1397;
    if (EquipType(C().getEquip(d.arch)) == 0xC)
        ids = 1324;
    return ids;
}

// ---- the visit's snapshot (the window takes the client list's copy when it opens: NN_Inventory +0x3A8)
void TakeSnap()
{
    g_snap.base = Base();
    g_snap.ids.clear();
    for (const Desc& d : Held())
        g_snap.ids.push_back(d.id);
}
size_t SnapSize() { return g_snap.ids.size(); }
bool InSnap(u16 id)
{
    if (g_snap.base != Base())
        TakeSnap();
    return std::find(g_snap.ids.begin(), g_snap.ids.end(), id) != g_snap.ids.end();
}
// The sale's credit (0x47EEA0): full for a commodity, a combinable good or an item not held when the visit's snapshot was
// taken; else (0.3 x price + 0.499999) x health x count, each step in float as the game's x87 code, truncated.
Rate RateOf(u32 market, const Desc& d, bool used)
{
    Rate r;
    const u32 good = C().arch2good(d.arch);
    const float p = Price(market, good);
    r.used = used && ClassOf(d.arch) != kCommodity && !C().combinable(d.arch);
    r.unit = r.used ? p * 0.3f + 0.499999f : p, r.health = r.used ? d.health : 1.0f;
    return r;
}
int Credit(u32 market, const Desc& d, int count, bool used)
{
    const Rate r = RateOf(market, d, used);
    return screens::SaleCredit(r.unit, r.health, r.used, count); // (the basket reckons by the same: h2_dockbasket.h Money)
}

// ---- the rows (0x437F70 + the window's class filter + its sort)
std::vector<Row> Rows(bool trader, int filter, float standing, int level)
{
    std::vector<Row> rows;
    const u32 market = Market();
    for (const auto& [good, mgi] : MarketGoods(market))
    {
        const u8* gi = C().findById(good);
        const int stock = Offer(market, good);
        if (stock <= 0 || !gi || At<u32>(Ptr(gi) + 0x4C) != (trader ? 0u : 1u))
            continue;
        Row r;
        r.good = good, r.arch = At<u32>(Ptr(gi) + 0x50);
        if (!trader && (r.cls = ClassOf(r.arch)) != filter)
            continue;
        r.name = hudinfo::EquipName(r.arch), r.stock = stock, r.price = BuyPrice(market, good);
        r.level = At<float>(mgi + 0x14), r.rep = At<float>(mgi + 0x18);
        if (!trader) // 0x482E00: not available when the standing or the level falls short, no hardpoint takes it, or (ammunition)
        {            // no held launcher fires it (0x482D80)
            const bool lvl = C().singlePlayer() && level >= 0 && level < 999 && static_cast<float>(level) < r.level && LevelTested(exe::DealerLevelGateShow);
            const bool hp = (filter == kWeapons || filter == kExternal) && !gamedata::Against(r.arch).fits;
            const bool noLauncher = filter == kAmmunition && !LauncherHeldFor(r.arch);
            r.avail = standing < r.rep || lvl || hp || noLauncher ? 0 : 1;
        }
        rows.push_back(std::move(r));
    }
    // bubble sorts with strict compares keep ties in map order: a stable sort on the same keys
    std::stable_sort(rows.begin(), rows.end(), [trader](const Row& a, const Row& b)
    {
        if (a.avail != b.avail)
            return a.avail > b.avail;
        if (trader)
            return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
        const int ta = TypeKey(a.arch), tb = TypeKey(b.arch);
        if (ta != tb)
            return ta < tb;
        const int fa = FlagKey(a.arch), fb = FlagKey(b.arch);
        if (fa != fb)
            return fa < fb;
        return a.price < b.price;
    });
    return rows;
}

// ---- what a hardpoint item's press needs beside the market
bool HardReady()
{
    hk::Sym* const need[] = {&exe::ModifyItem,     &exe::SendAddOnHardpoint, &exe::SendAddMounted, &exe::QueueNN,     &exe::MountSound, &exe::WeaponGroups,
                             &exe::WeaponGroupAdd, &exe::WeaponGroupRemove,  &exe::PlayUiSound,    &exe::NoPlaceLine, &exe::MountedLine, &exe::NoRoomLine};
    for (hk::Sym* s : need)
        if (!s->ok())
            return false;
    return true;
}
void Line(u32 id) { hk::Call<void(__cdecl*)(u32, u32)>(exe::QueueNN, id, 0u); }
Name::Name(const std::string& s) : value(C().stringAlloc(s.c_str(), false)) {}
Name::~Name() { C().cacheClear(&value); }
bool JoinsGroups(u32 arch)
{
    const u8* e = C().getEquip(arch);
    const u32 round = e && EquipType(e) == 0x11 ? At<u32>(Ptr(e) + 0x98) : 0;
    const u8* am = round ? C().getEquip(round) : nullptr;
    return am && At<u8>(Ptr(am) + 0x78) == 0;
}
void JoinGroup(int group, const char* hp) { hk::Call<void(__thiscall*)(u32, int, const char*)>(exe::WeaponGroupAdd, static_cast<u32>(exe::WeaponGroups.get()), group, hp); }
void LeaveGroups(const char* hp) { hk::Call<void(__thiscall*)(u32, const char*)>(exe::WeaponGroupRemove, static_cast<u32>(exe::WeaponGroups.get()), hp); }
void Modify(const Desc& d, const std::string& hp, bool on)
{
    const Name n(hp);
    hk::Call<void(__cdecl*)(u16, const Name*, int, float, bool)>(exe::ModifyItem, d.id, &n, d.count, d.health, on);
}
namespace
{
void JoinGroups(u32 arch, const char* hp)
{
    if (JoinsGroups(arch))
        JoinGroup(0, hp);
}
bool TypeMounted(u32 arch) // 0x47FB40: an item of the same equipment type is mounted
{
    const int type = EquipType(C().getEquip(arch));
    for (const Desc& d : Held())
        if (d.mounted && EquipType(C().getEquip(d.arch)) == type)
            return true;
    return false;
}
// a launcher's free rounds, after its purchase (0x47ED0A-0x47EE48): what the base has of them is bought, what the hold and the
// limit leave room for is delivered (the two counts may differ, and the price was the first: the game's own)
int FreeRounds(u32 market, u32 base, u32 arch, int n, float launcherRoom)
{
    int k = n;
    if (C().getEquip(arch))
        n = k = std::max(0, std::min(n, Offer(market, C().arch2good(arch))));
    else
        n = 0; // (no GFGoodBuy for it)
    if (const float vol = Volume(arch); vol != 0.0f)
        k = std::min(k, mountrules::Units(HoldCap() - HoldUsed() - launcherRoom, vol));
    k = std::min(k, *C().maxAmmo - HeldCargo(arch));
    SendRounds(base, arch, n, k);
    return std::max(0, k);
}
} // namespace
void SendPurchase(u32 base, u32 good, u32 arch, int count, const std::string& hp, bool alone)
{
    hk::Call<void(__stdcall*)(u32, u32, int)>(exe::SendGoodBuy, base, good, count); // GFGoodBuy
    if (!hp.empty())                                                              // ReqAddItem: onto its hardpoint,
    {
        const Name n(hp);
        hk::Call<void(__cdecl*)(u32, const Name*, float)>(exe::SendAddOnHardpoint, arch, &n, 1.0f);
    }
    else if (alone)
        hk::Call<void(__cdecl*)(u32, float)>(exe::SendAddMounted, arch, 1.0f);   //   mounted, the one of its type,
    else
        hk::Call<void(__cdecl*)(u32, int, float)>(exe::SendAddCargo, arch, count, 1.0f); // or into the hold
    Move(good, -count);
}
bool SendSale(u32 base, u16 id, u32 good, int count, int credits)
{
    if (!hk::Call<bool(__cdecl*)(u16, int)>(exe::SendRemoveItem, id, count)) // ReqRemoveItem (+ the client list)
        return false;
    hk::Call<void(__stdcall*)(u32, u32, int)>(exe::SendGoodSell, base, good, count); // GFGoodSell
    hk::Call<void(__cdecl*)(int)>(exe::SendCashAdd, credits);                      // ReqChangeCash(+credit)
    Move(good, count);
    return true;
}
void SendRounds(u32 base, u32 ammoArch, int bought, int given)
{
    if (bought > 0)
    {
        const u32 good = C().arch2good(ammoArch);
        hk::Call<void(__stdcall*)(u32, u32, int)>(exe::SendGoodBuy, base, good, bought), Move(good, -bought);
    }
    if (given > 0)
        hk::Call<void(__cdecl*)(u32, int, float)>(exe::SendAddCargo, ammoArch, given, 1.0f);
}
bool GoesOnAlone(u32 arch)
{
    const u32 nano = Mem<u32>(exe::NanobotArch), batt = Mem<u32>(exe::BatteryArch);
    return ClassOf(arch) == kInternal && arch != nano && arch != batt && !TypeMounted(arch);
}
std::string HardpointFor(u32 arch)
{
    const equiprules::Spec* s = gamedata::Equip(arch);
    std::vector<std::string> used;
    for (const Desc& d : Held())
        if (d.mounted && !d.hp.empty())
            used.push_back(d.hp);
    return s ? mountrules::Pick(s->type, gamedata::ShipHardpoints(ShipArch()), used) : std::string();
}

// ---- the purchase: 0x47EAB0's calls with no window, in its order
Trade Buy(bool trader, u32 good, int count)
{
    Trade t;
    t.good = good, t.base = Base();
    if (!Ready())
        return t.no = "a symbol is missing", t;
    const u32 market = Market();
    const u8* gi = good ? C().findById(good) : nullptr;
    if (!market || !gi)
        return t.no = "no market or no such good", t;
    t.arch = At<u32>(Ptr(gi) + 0x50);
    const int cls = ClassOf(t.arch);
    if (trader ? cls != kCommodity : cls < kWeapons || cls > kInternal)
        return t.no = "not sold at this dealer", t;
    if (!trader && !HardReady())
        return t.no = "a symbol is missing", t;
    const May may = MayBuy(market, good, trader ? kCommodity : cls, Standing(), Level());
    if (may.reason)
        return t.no = "refused", t.reason = may.reason, t.ids = IdsOf(may.reason), t;
    if (!trader && (cls == kWeapons || cls == kExternal))
        if (t.hp = HardpointFor(t.arch); t.hp.empty())
            return t.no = "refused", t.reason = kNoFreeHardpoint, t.ids = IdsOf(kNoFreeHardpoint), t;
    t.count = std::min({count, may.qty, t.hp.empty() ? may.qty : 1});
    if (t.count < 1)
        return t.no = "quantity 0", t;
    t.credits = BuyPrice(market, good) * t.count;
    const int rounds = At<int>(Ptr(gi) + 0xBC);
    const u32 ammo = At<u32>(Ptr(gi) + 0xB8);
    const float room = t.hp.empty() ? static_cast<float>(t.count) * Volume(t.arch) : 0.0f;
    const bool alone = t.hp.empty() && !trader && t.count == 1 && GoesOnAlone(t.arch);
    // Everything that reads is done: the good, the item and the money go one after the other with nothing between that could fail
    // and leave one without the others (the window says its line and joins the groups between the item and the money)
    SendPurchase(t.base, good, t.arch, t.count, t.hp, alone); // 1. GFGoodBuy, 2. ReqAddItem
    hk::Call<void(__cdecl*)(int)>(exe::SendCashSub, t.credits); // 3. ReqChangeCash(-price x count)
    t.mounted = alone || !t.hp.empty();
    if (!t.hp.empty())
    {
        const Name n(t.hp); // (in the game's own spelling, as the list holds it)
        JoinGroups(t.arch, n.value);
    }
    if (t.mounted)
        Line(Mem<u32>(exe::MountedLine));
    else if (!trader)
        Line(C().createId("loaded_into_cargo_hold"));
    if (!t.hp.empty())
        hk::Call<void(__stdcall*)(u32)>(exe::MountSound, t.arch);
    if (ammo && rounds > 0)                                                             // 4. its free rounds
        t.rounds = FreeRounds(market, t.base, ammo, rounds, room);
    Log("dealers: bought good 0x%08X x%d for %d%s%s, %d free rounds", good, t.count, t.credits, t.mounted ? " mounted " : "", t.hp.c_str(), t.rounds);
    return t;
}
// ---- the sale: 0x47EEA0's calls with no window; the item goes first (the window pays first and never asks whether it went)
Trade Sell(bool trader, u16 id, int count)
{
    Trade t;
    t.base = Base();
    if (!Ready())
        return t.no = "a symbol is missing", t;
    const u32 market = Market();
    const std::vector<Desc> held = Held();
    const auto d = std::find_if(held.begin(), held.end(), [id](const Desc& q) { return q.id == id; });
    if (!market || d == held.end())
        return t.no = "no market or no such item", t;
    t.arch = d->arch, t.good = C().arch2good(d->arch);
    const bool weapon = ClassOf(d->arch) == kWeapons;
    if (weapon && !HardReady())
        return t.no = "a symbol is missing", t;
    if (const int ids = MaySell(*d, trader))
        return t.no = "refused", t.ids = ids, t;
    t.used = InSnap(d->id);
    const uintptr_t mgi = Mgi(market, t.good);
    if (!mgi)
        return t.no = "the base does not trade it", t;
    t.count = std::min(count, d->count);
    if (t.count < 1)
        return t.no = "quantity 0", t;
    t.credits = Credit(market, *d, t.count, t.used);
    if (weapon) // 1. a weapon leaves the groups
        LeaveGroups(d->hp.c_str());
    t.removed = SendSale(t.base, id, t.good, t.count, t.credits); // 2. ReqRemoveItem, GFGoodSell, ReqChangeCash(+credit)
    if (!t.removed) // (the client's list had no such item any more: nothing is paid for it)
        return t.no = "the item was gone", t.count = t.credits = 0, t;
    Log("dealers: sold item %u x%d for %d", id, t.count, t.credits);
    return t;
}
void TakeOffModel(u32 arch, u16 id, const std::string& hp)
{
    const u32 ship = exe::RoomShipAt.ok() && exe::RoomShipUnmount.ok() ? Mem<u32>(exe::RoomShipAt) : 0;
    if (!ship || hp.empty())
        return;
    const Name n(hp);
    hk::Call<void(__thiscall*)(u32, int, u32, u32, const Name*, float)>(exe::RoomShipUnmount, ship, 0, arch, id, &n, 1.0f);
}
bool Jettison(u16 id, int count, std::string& why)
{
    constexpr u32 kSlot = 0x38; // the player object's IObjRW +4 vtable slot 14
    if (!exe::GetPlayerIObj.ok() || !exe::JettisonCargo.ok() || !exe::OwnClientId.ok() || !exe::QueueNN.ok() || !exe::CargoJettisonedLine.ok())
        return why = "a symbol of the game's jettison is missing", false;
    const std::vector<Desc> held = Held();
    const auto d = std::find_if(held.begin(), held.end(), [id](const Desc& q) { return q.id == id; });
    const u32 obj = hk::Call<u32(__cdecl*)()>(exe::GetPlayerIObj);
    if (d == held.end() || !MayThrow(*d) || Base() || !obj)
        return why = d == held.end() ? "the item is gone" : d->mounted ? "it is mounted" : d->mission ? "mission cargo" : !MayThrow(*d) ? "it cannot be loot" : "not in flight", false;
    if (count < 1 || count > d->count)
        return why = "not so many are held", false;
    if (!exe::JettisonCargo.is(At<u32>(At<u32>(obj + 4) + kSlot)))
        return why = "the player object's slot 14 is not the game's JettisonCargo", false;
    hk::Call<int(__thiscall*)(u32, u32, int, u32)>(exe::JettisonCargo, obj + 4, static_cast<u32>(id), count, Mem<u32>(exe::OwnClientId));
    Line(Mem<u32>(exe::CargoJettisonedLine));
    Log("dealers: jettison item %u x%d of %d: sent", id, count, d->count);
    return true;
}
// ---- on and off a hardpoint: InvMount 0x47F720's calls at the equipment dealer (kind 3) with no window, in its order
Change Mount(u16 id, bool on)
{
    Change r;
    mountrules::Ask a;
    const std::vector<Desc> held = Held();
    const auto d = std::find_if(held.begin(), held.end(), [id](const Desc& q) { return q.id == id; });
    if (Ready() && HardReady() && d != held.end())
    {
        a.read = true, a.docked = Base() != 0, a.mounted = d->mounted, a.unmount = !on, a.dealerClass = ClassOf(d->arch);
        if (on)
            a.pick = HardpointFor(d->arch);
        else
            a.room = mountrules::Room(d->count, Volume(d->arch), HoldCap(), HoldUsed());
    }
    r.refusal = mountrules::May(a);
    if (r.refusal == mountrules::kHolder) // (one of its type: the others off, then this one on; the place it has is kept)
    {
        const int type = EquipType(C().getEquip(d->arch));
        for (const Desc& o : held)
            if (on && o.id != id && EquipType(C().getEquip(o.arch)) == type)
                Modify(o, o.hp, false);
        Modify(*d, d->hp, on);
        r.refusal = mountrules::kMay, r.hp = d->hp;
    }
    else if (r.refusal == mountrules::kNoPlace)
        Line(Mem<u32>(exe::NoPlaceLine));
    else if (r.refusal == mountrules::kNoRoom)
        Line(Mem<u32>(exe::NoRoomLine));
    else if (r.refusal == mountrules::kMay && on)
    {
        Line(Mem<u32>(exe::MountedLine));
        hk::Call<void(__stdcall*)(u32)>(exe::MountSound, d->arch);
        const Name n(a.pick); // (in the game's own spelling, as the list holds it)
        JoinGroups(d->arch, n.value);
        Modify(*d, a.pick, true);
        r.hp = a.pick;
    }
    else if (r.refusal == mountrules::kMay)
    {
        hk::Call<void(__cdecl*)(int)>(exe::PlayUiSound, 0x11);
        if (a.dealerClass == kWeapons)
            LeaveGroups(d->hp.c_str());
        TakeOffModel(d->arch, id, d->hp);
        Modify(*d, "BAY", false);
    }
    Log("dealers: %s item %u: %s %s", on ? "mount" : "unmount", id, r.refusal ? ("refusal " + std::to_string(r.refusal)).c_str() : "sent", r.hp.c_str());
    return r;
}

const ListFns& Lists()
{
    static const ListFns l = []
    {
        ListFns f;
        if (const HMODULE c = GetModuleHandleA("common.dll"))
        {
            f.equipCopy = reinterpret_cast<ListFns::Copy>(GetProcAddress(c, "??0?$list@UEquipDesc@@V?$allocator@UEquipDesc@@@std@@@std@@QAE@ABV01@@Z"));
            f.groupsCopy = reinterpret_cast<ListFns::Copy>(
                GetProcAddress(c, "??0?$list@UCollisionGroupDesc@@V?$allocator@UCollisionGroupDesc@@@std@@@std@@QAE@ABV01@@Z"));
            f.equipFree = reinterpret_cast<ListFns::Free>(GetProcAddress(c, "??1?$list@UEquipDesc@@V?$allocator@UEquipDesc@@@std@@@std@@QAE@XZ"));
            f.groupsFree = reinterpret_cast<ListFns::Free>(
                GetProcAddress(c, "??1?$list@UCollisionGroupDesc@@V?$allocator@UCollisionGroupDesc@@@std@@@std@@QAE@XZ"));
        }
        f.ok = f.equipCopy && f.groupsCopy && f.equipFree && f.groupsFree;
        return f;
    }();
    return l;
}

// ---- the repair window's rule (NN_Repair::PopulateList 0x4B39B0, DoRepair 0x4B40D0)
namespace
{
using GroupById = const u8*(__thiscall*)(const void* ship, u16 id); // Archetype::EqObj::get_group_by_id (Common.dll)
using SetStatus = void(__thiscall*)(void* desc, float health);       // EquipDesc::set_status (Common.dll)
struct MendFns
{
    GroupById group = nullptr;
    SetStatus status = nullptr;
};
const MendFns& MF()
{
    static const MendFns m = []
    {
        MendFns f;
        if (const HMODULE c = GetModuleHandleA("common.dll"))
        {
            f.group = reinterpret_cast<GroupById>(GetProcAddress(c, "?get_group_by_id@EqObj@Archetype@@QBEPBUCollisionGroup@2@G@Z"));
            f.status = reinterpret_cast<SetStatus>(GetProcAddress(c, "?set_status@EquipDesc@@QAEXM@Z"));
        }
        return f;
    }();
    return m;
}
constexpr u32 kHullIds = 0x428;  // the hull's row name (PopulateList 0x4B3A6F, its pushed constant)
constexpr u32 kGroupIds = 0x429; // a group's with no ship read (0x4B3AC0 path), its price 1
// the docked base's data record (0x43B630 asked of RoomInfoOwner): +0xC the repair price scale; 0 where its own lookup fails (the
// game's own function reads address 0 then: said once, and the page lists nothing rather than a price of 0)
uintptr_t BaseRecordCall()
{
    __try
    {
        return hk::Call<uintptr_t(__fastcall*)(u32)>(exe::BaseData, static_cast<u32>(exe::RoomInfoOwner.get()));
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return 0;
    }
}
uintptr_t BaseRecord()
{
    static bool said = false;
    const uintptr_t r = BaseRecordCall();
    if (!r && !said)
        said = true, Log("dealers: the docked base's record (0x43B630) did not read for base %u: the repair page lists nothing", Base());
    return r;
}
} // namespace

bool MendReady()
{
    hk::Sym* const need[] = {&exe::PlayerHull,    &exe::BaseData,    &exe::GroupTypeIds,        &exe::EquipHpClass, &exe::RepairShare,  &exe::RoomInfoOwner,
                             &exe::ClientCollisionGroups, &exe::SendCashSub, &exe::SendHullStatus, &exe::SendCollisionGroups, &exe::SendEquipment, &exe::PlayerCash,
                             &exe::QueueNN,       &exe::RepairDoneLine};
    for (hk::Sym* s : need)
        if (!s->ok())
            return false;
    return Ready() && Lists().ok && MF().group && MF().status;
}

std::vector<Mend> Mends()
{
    std::vector<Mend> out;
    const uintptr_t rec = MendReady() && Base() ? BaseRecord() : 0;
    if (!rec)
        return out;
    const float scale = At<float>(rec + 0xC);
    const u8* const ship = ShipData();
    // the hull: ftol((1 - health) x hit_pts x scale), at least 1 while damaged
    const float h = Mem<float>(exe::PlayerHull);
    const float hullPts = ship ? At<float>(Ptr(ship) + 0x1C) : 0.0f;
    const int hull = mendrule::Hull(h, hullPts, scale);
    if (hull > 0)
        out.push_back({0, 0, kHullIds, h, hull, hullPts, scale, 1});
    // the collision groups (node +8 its id, +0xC its health): each damaged one, by its type's name, ftol((1 - health) x hit_pts x scale), at least 1
    const uintptr_t groups = hk::Call<uintptr_t(__cdecl*)()>(exe::ClientCollisionGroups);
    const u32 gHead = groups ? At<u32>(groups + 4) : 0;
    for (u32 n = At<u32>(gHead), k = 0; gHead && n && n != gHead && k < 512; n = At<u32>(n), ++k)
    {
        const float gh = At<float>(n + 0xC);
        if (gh == 1.0f)
            continue;
        Mend m{1, At<u16>(n + 8), kGroupIds, gh, 1};
        if (ship)
            if (const u8* g = MF().group(ship, m.id))
            {
                const int pts = At<int>(Ptr(g) + 0x10);
                m.ids = hk::Call<u32(__cdecl*)(int)>(exe::GroupTypeIds, At<int>(Ptr(g) + 0xC));
                m.cost = mendrule::Group(gh, pts, scale), m.basis = static_cast<float>(pts), m.scale = scale;
            }
        out.push_back(m);
    }
    // the items: not of hardpoint class 1, a known archetype with a name, damaged; ftol(ftol(ftol(price) x 0.3) x (1 - health) x count), at least 1
    const u32 market = Market();
    const float share = Mem<float>(exe::RepairShare);
    for (const Desc& d : Held())
    {
        void* a = nullptr;
        void* b = nullptr;
        if (hk::Call<int(__cdecl*)(u32, void**, void**)>(exe::EquipHpClass, d.arch, &a, &b) == 1)
            continue;
        const u8* const eq = C().getEquip(d.arch);
        const u32 ids = eq ? At<u32>(Ptr(eq) + 0x14) : 0;
        if (!ids || d.health == 1.0f)
            continue;
        const float price = Price(market, C().arch2good(d.arch));
        out.push_back({2, d.id, ids, d.health, mendrule::Item(price, share, d.health, static_cast<int>(d.count)), price, share, static_cast<int>(d.count)});
    }
    return out;
}

int Repair(const std::vector<Mend>& ticked)
{
    if (!MendReady() || ticked.empty())
        return -1;
    long long total = 0;
    for (const Mend& m : ticked)
        total += m.cost;
    if (total > static_cast<long long>(Cash()))
        return -1;
    const ListFns& lists = Lists();
    // (the cash goes last - DoRepair 0x4B40D0 sends it first: a fault in the copies or the sends below, caught by the page's guard
    // (h2_dockrepair.cpp RepairGuarded), so never charges for a repair not sent; the server's answers land in their own frames either way)
    alignas(8) u8 groups[16] = {}, equip[16] = {}; // (each a list object of the game's STL: allocator, head, size)
    lists.groupsCopy(groups, hk::Call<const void*(__cdecl*)()>(exe::ClientCollisionGroups));
    lists.equipCopy(equip, ClientList());
    bool anyGroup = false, anyItem = false;
    for (const Mend& m : ticked)
    {
        if (m.kind == 0)
            hk::Call<void(__cdecl*)(float)>(exe::SendHullStatus, 1.0f);
        const u32 head = At<u32>(Ptr(m.kind == 1 ? groups : equip) + 4);
        for (u32 n = At<u32>(head), k = 0; m.kind && head && n && n != head && k < 512; n = At<u32>(n), ++k)
            if (m.kind == 1 && At<u16>(n + 8) == m.id)
                *reinterpret_cast<float*>(static_cast<uintptr_t>(n + 0xC)) = 1.0f, anyGroup = true;
            else if (m.kind == 2 && At<u16>(n + 8 + 2) == m.id)
                MF().status(reinterpret_cast<void*>(static_cast<uintptr_t>(n + 8)), 1.0f), anyItem = true;
    }
    if (anyGroup)
        hk::Call<void(__cdecl*)(const void*)>(exe::SendCollisionGroups, groups);
    if (anyItem)
        hk::Call<void(__cdecl*)(const void*)>(exe::SendEquipment, equip);
    hk::Call<void(__cdecl*)(int)>(exe::SendCashSub, static_cast<int>(total));
    lists.groupsFree(groups);
    lists.equipFree(equip);
    Line(Mem<u32>(exe::RepairDoneLine)); // (the window's OK queues it after DoRepair: NN_Repair::SetProperty 0x4B3530)
    Log("dealers: repaired %zu row(s) for %lld", ticked.size(), total);
    return static_cast<int>(total);
}
} // namespace dealers
