// A checkout with named hardpoints: fit_direct.h. The calls are those of the window's own purchase (0x47EAB0: a hardpoint name
// set goes by SendAddOnHardpoint, none by SendAddCargo not mounted), its sale (0x47EEA0) and its mount (InvMount 0x47F720,
// ModifyItem for the window's ReqEquipment: dealers.cpp Mount); what differs is who names the hardpoint. The purchase's, the
// sale's and the free rounds' calls are dealers.cpp's own pieces (SendPurchase, SendSale, SendRounds), which Buy and Sell make too.
#include "fit_direct.h"

#include "game/dealers.h"
#include "game/fl.h"
#include "game/gamedata.h"
#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"

namespace fitdirect
{
using namespace fitplan;
namespace
{
u32 R32(uintptr_t a)
{
    u32 v = 0;
    return a && safemem::Read(a, &v, 4) ? v : 0;
}
// the hardpoints of each stored weapon group (docs\game\hud.md "Weapon groups": a vector of groups, each {names, index})
std::vector<std::pair<int, std::string>> Groups()
{
    std::vector<std::pair<int, std::string>> out;
    const uintptr_t wg = exe::WeaponGroups.get();
    for (u32 g = R32(wg + 0xC), e = R32(wg + 0x10); g && g < e && e - g <= 64; g += 4)
        for (u32 n = R32(R32(g) + 4), last = R32(R32(g) + 8); n && n < last && last - n <= 0x400; n += 0x10)
        {
            char hp[64] = {};
            safemem::Read(R32(n + 4), hp, sizeof(hp) - 1);
            out.emplace_back(static_cast<int>(R32(R32(g) + 0x10)), hp);
        }
    return out;
}
std::string TypeOf(u32 arch)
{
    const equiprules::Spec* s = gamedata::Equip(arch);
    return s ? s->type : std::string();
}
bool OnHardpoint(const std::string& hp) { return !hp.empty() && _stricmp(hp.c_str(), "BAY") != 0; }
// (the room's ship, RoomShipAt and RoomShipUnmount, takes a model off a hardpoint left: TakeOffModel. Without them a checkout that
// moves a gun would leave its old model standing, so the equipment dealer's refuses instead. The trader's goods need none of the
// hardpoints' calls nor the room's ship)
bool SymbolsOk(bool trader)
{
    hk::Sym* const need[] = {&exe::SendGoodBuy, &exe::SendGoodSell, &exe::SendAddCargo, &exe::SendRemoveItem, &exe::SendCashAdd, &exe::SendCashSub, &exe::PlayerEquipList};
    for (hk::Sym* s : need)
        if (!s->ok())
            return false;
    return dealers::Ready() && (trader || (dealers::HardReady() && exe::RoomShipAt.ok() && exe::RoomShipUnmount.ok()));
}
// a launcher's free rounds: GoodInfo +0xB8 their archetype, +0xBC how many
u32 RoundOf(u32 good) { return R32(reinterpret_cast<uintptr_t>(dealers::C().findById(good)) + 0xB8); }
Offer ReadOffer(u32 market, u32 good, bool trader)
{
    Offer o;
    o.good = good, o.arch = dealers::C().good2arch(good);
    const int cls = dealers::ClassOf(o.arch);
    const u8* gi = dealers::C().findById(good);
    if (!dealers::Mgi(market, good) || !gi || (trader ? cls != dealers::kCommodity : cls < dealers::kWeapons || cls > dealers::kInternal))
        return o.refused = -1, o;
    o.type = TypeOf(o.arch), o.hardpoint = cls == dealers::kWeapons || cls == dealers::kExternal;
    o.fires = dealers::JoinsGroups(o.arch), o.alone = dealers::GoesOnAlone(o.arch);
    o.kind = dealers::EquipType(dealers::C().getEquip(o.arch));
    o.price = dealers::UnitPrice(market, good), o.volume = dealers::Volume(o.arch);
    const dealers::Limit l = dealers::LimitOf(market, good, cls, dealers::Standing(), dealers::Level());
    o.most = l.most, o.refused = l.reason;
    const int free = static_cast<int>(R32(reinterpret_cast<uintptr_t>(gi) + 0xBC));
    if (const u32 am = RoundOf(good); am && free > 0)
    {
        const u32 ag = dealers::C().arch2good(am);
        o.rounds.arch = am, o.rounds.free = free, o.rounds.price = dealers::UnitPrice(market, ag);
        o.rounds.stock = dealers::Offer(market, ag), o.rounds.held = dealers::HeldCargo(am), o.rounds.most = *dealers::C().maxAmmo;
        o.rounds.volume = dealers::Volume(am);
    }
    return o;
}

// ---- the calls
const dealers::Desc* Find(const std::vector<dealers::Desc>& held, u16 id)
{
    for (const dealers::Desc& d : held)
        if (d.id == id)
            return &d;
    return nullptr;
}
void JoinFor(const Step& s)
{
    const dealers::Name n(s.hp); // (in the game's own spelling, as the list holds it)
    for (const int g : s.groups)
        dealers::JoinGroup(g, n.value);
    if (!s.keepGroups && s.groups.empty() && dealers::JoinsGroups(s.arch))
        dealers::JoinGroup(0, n.value);
}
void Sold(u32 base, const Step& s)
{
    // (false: the list it was read from is this frame's, so not reached; nothing would be paid for it and Settled says so)
    dealers::SendSale(base, s.id, dealers::C().arch2good(s.arch), s.count, static_cast<int>(s.money));
}
void Bought(u32 base, const Step& s)
{
    dealers::SendPurchase(base, s.good, s.arch, s.count, s.call == Call::kBuyOn ? s.hp : std::string(), s.call == Call::kBuyAlone);
    if (s.roundsBought > 0 || s.roundsGiven > 0)
        dealers::SendRounds(base, RoundOf(s.good), s.roundsBought, s.roundsGiven);
    hk::Call<void(__cdecl*)(int)>(exe::SendCashSub, static_cast<int>(-s.money));
    if (s.call == Call::kBuyOn)
        JoinFor(s);
}
} // namespace

bool Ready(bool trader) { return SymbolsOk(trader); }
Facts Read(const std::vector<Ask>& asks, bool trader)
{
    Facts f;
    const u32 market = SymbolsOk(trader) && dealers::ShipArch() ? dealers::Market() : 0;
    if (!market)
        return f;
    f.ok = true, f.credits = dealers::Cash(), f.used = dealers::HoldUsed(), f.cap = dealers::HoldCap();
    f.hps = gamedata::ShipHardpoints(dealers::ShipArch());
    const auto groups = Groups();
    for (const dealers::Desc& d : dealers::Held())
    {
        Held h;
        h.id = d.id, h.arch = d.arch, h.type = TypeOf(d.arch), h.mounted = d.mounted, h.count = d.count, h.volume = dealers::Volume(d.arch);
        h.hp = OnHardpoint(d.hp) ? d.hp : std::string();
        h.weapon = dealers::ClassOf(d.arch) == dealers::kWeapons, h.fires = dealers::JoinsGroups(d.arch);
        for (const auto& g : groups)
            if (!h.hp.empty() && Same(g.second, h.hp))
                h.groups.push_back(g.first);
        if (std::any_of(asks.begin(), asks.end(), [&d](const Ask& a) { return a.what == Do::kSell && a.thing == d.id; }))
        {
            const dealers::Rate r = dealers::RateOf(market, d, dealers::InSnap(d.id));
            h.unit = r.unit, h.health = r.health, h.used = r.used;
            h.keep = dealers::Mgi(market, dealers::C().arch2good(d.arch)) ? dealers::MaySell(d, trader) : -1;
        }
        f.held.push_back(h);
    }
    for (const Ask& a : asks)
        if (a.what == Do::kBuy && std::none_of(f.offers.begin(), f.offers.end(), [&a](const Offer& o) { return o.good == a.thing; }))
            f.offers.push_back(ReadOffer(market, a.thing, trader));
    // Each purchase's own price from the game's function (DealerPrice: dealers.cpp BuyPrice, what the page's row shows), which the
    // plan takes (fit_plan.h GameRounds). Where it cannot be asked, or is a sum the plan cannot follow (no whole count of rounds: a
    // price the game reckons by another rule), nothing goes
    for (Offer& o : f.offers)
    {
        if (o.refused < 0)
            continue;
        o.game = dealers::BuyPrice(market, o.good);
        if (!PricedAsGame(o, f.cap, f.used))
        {
            static int said = 0;
            if (said++ < 4)
                Log("[FIT] the cart cannot take the game's price of good 0x%08X (DealerPrice %lld, ours alone %lld): refused", o.good, o.game, OnePrice(o, f.cap, f.used));
            f.ok = false;
        }
        else if (o.game != OnePrice(o, f.cap, f.used))
        {
            static int told = 0;
            if (told++ < 4)
                Log("[FIT] good 0x%08X: the game prices it %lld, ours alone %lld: the game's rounds taken", o.good, o.game, OnePrice(o, f.cap, f.used));
        }
    }
    return f;
}
Plan Weigh(const std::vector<Ask>& asks, bool trader) { return Make(Read(asks, trader), asks); }

Plan Checkout(const std::vector<Ask>& asks, bool trader)
{
    const Plan p = Weigh(asks, trader);
    if (p.no)
    {
        Log("[FIT] a list of %zu refused: %d at %d, need %lld, item %u", asks.size(), static_cast<int>(p.no), p.ask, p.need, p.item);
        return p;
    }
    const u32 base = dealers::Base();
    const std::vector<dealers::Desc> held = dealers::Held(); // (by value: ModifyItem takes the list's nodes out and puts them back)
    u32 mounted = 0;
    bool loaded = false, off = false;
    for (const Step& s : p.steps)
    {
        const dealers::Desc* d = s.id ? Find(held, s.id) : nullptr;
        if (d && !s.from.empty()) // (it leaves a hardpoint)
        {
            dealers::TakeOffModel(s.arch, s.id, s.from);
            dealers::LeaveGroups(s.from.c_str());
        }
        switch (s.call)
        {
        case Call::kSell: Sold(base, s); break;
        case Call::kOff:
            if (d)
                dealers::Modify(*d, "BAY", false), off = true;
            break;
        case Call::kOn:
            if (d)
                dealers::Modify(*d, s.hp, true), JoinFor(s), mounted = s.arch;
            break;
        case Call::kBuyOn:
        case Call::kBuyAlone: Bought(base, s), mounted = s.arch; break;
        case Call::kBuyHold: Bought(base, s), loaded = true; break;
        }
    }
    // the game speaks a line for each of its one-thing purchases; a list says one (the trader's window none: dealers.cpp Buy)
    if (trader)
        ;
    else if (mounted)
        dealers::Line(Mem<u32>(exe::MountedLine)), hk::Call<void(__stdcall*)(u32)>(exe::MountSound, mounted);
    else if (loaded)
        dealers::Line(dealers::C().createId("loaded_into_cargo_hold"));
    else if (off)
        hk::Call<void(__cdecl*)(int)>(exe::PlayUiSound, 0x11);
    Log("[FIT] %zu asked, %zu calls, credits to %lld", asks.size(), p.steps.size(), p.credits);
    return p;
}
bool Settled(const Plan& p)
{
    if (p.no)
        return false;
    std::vector<Row> now;
    for (const dealers::Desc& d : dealers::Held())
        Count(now, d.arch, OnHardpoint(d.hp) ? d.hp : std::string(), d.mounted, d.count);
    return static_cast<long long>(dealers::Cash()) == p.credits && SameRows(now, p.after);
}
} // namespace fitdirect
