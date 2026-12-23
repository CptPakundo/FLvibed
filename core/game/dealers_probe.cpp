// FLvibed - the dealers' proving experiment (audit 70b work order W4): the debug
// verb `dealprobe`, test tooling only, reached through the debug channel (which exists only with the test switch,
// core\common.h TestSwitch) and refusing anyway without it.
//
// It answers, for the commodity trader and the equipment dealer, from the client's own data and with NO dealer window,
// what the game's dealer window would list, charge, credit and refuse, and it buys and sells by the same calls, in the
// same order and with the same arguments as the window's handlers (NN_Dealer 0x4822A0 -> buy 0x47EAB0 / sell 0x47EEA0,
// read in Ghidra: audit 78a, the checks 78b). With a dealer window open it reads the window's own answers beside them,
// so the two can be compared line by line. It is the harness the dealers page family is checked with.
//
//   dealprobe state [good]                   cash, level, frame, the client's equipment list (and a good's stock)
//   dealprobe snap                           the visit's snapshot: the item ids held now (the window's +0x3A8)
//   dealprobe list trader|equip [filter]     the rows from data: good, name, stock, price, level / standing asked,
//                                            the "may I" (reason, IDS, quantity); then the player's items and credits
//   dealprobe window                         the open dealer window's own rows, prices and selected row's refusal
//   dealprobe compare                        list vs window for the open window's mode and filter: EQUAL or the lines
//   dealprobe select <good> | selectheld <id> | selectfinal <id>  the open window's own row selection (InvSelectRow), as a row
//                                            click (selectfinal: the final stage's dealer side, by item id);
//                                            the window can put its selection back on row 0 by itself in its first
//                                            seconds (seen up to ~60 frames after a select): check `window` just
//                                            before a click (audit 78_)
//   dealprobe may trader|equip <good>      own refusal for buying `good` (the window's, for its selected row: `window`)
//   dealprobe maysell trader|equip <id>      own refusal for selling item `id`
//   dealprobe buy trader|equip <good> [n]    the direct purchase (refused before any send when the window would refuse)
//   dealprobe sell trader|equip <id> [n]     the direct sale
//   (the second part, audit 178_ U0: mount, jettison, the final stage)
//   dealprobe hp <id>                        the hardpoint a mount takes: the game's rule on the data (HardpointFor) and the open
//                                            dealer window's own answer (0x585F20)
//   dealprobe mount <id> | unmount <id>      the direct route, no window (dealers::Mount): what `winmount` is held against
//   dealprobe qty <n>                        the open window's amount, as its slider sets it: a held world has no drag of a slider,
//                                            so the window's purchase of many has nothing else to ask for them
//   dealprobe winmount <id>                  the window's own toggle: InvMount on the open dealer's player list, or (no dealer
//                                            open) on the docked INVENTORY window; `hp` reads that window's pick the same way
//   dealprobe final                          the final stage's fields, its "may" by the window's own sum, ContinueButton shown or not
//   dealprobe items | jettison <id> <n> | invselect <id> | invcount   in space: the list; the direct jettison (slot 14,
//                                            verified); the open INVENTORY window's own filter and row selection; its count
//   dealprobe fit [dry] <ask> ...            one checkout with named hardpoints (core\game\screens\fit_direct.h), an ask a word:
//                                            buy:<good>[*n][@<hardpoint>]   put:<id>[@<hardpoint>]   sell:<id>[*n]   (no @: the hold);
//                                            dry: what it would do, nothing sent
//   dealprobe settled                        the last checkout's list and credits: EQUAL once the server has answered, else DIFFER and
//                                            both; then the hardpoints with a model on the ship the room shows, and whose model
//   dealprobe repair                         the repair copy's rows (dealers::Mends) beside the open repair window's
//                                            own list: EQUAL or DIFFER, both listed (kind, id, name ids, cost, health %)
//   dealprobe volume <arch> <v>              a fixture: the archetype's volume in this game's memory (a gun the hold has no room for)
// Single player only: a test verb, its fixtures and the server's lists are the in-process server's (dealers.h itself is not).
#include "common.h"
#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"
#include "game/baseinfo.h"
#include "game/coreframe.h"
#include "game/dealers.h"
#include "game/gamedata.h"
#include "game/hudinfo.h"
#include "game/room.h"
#include "game/screens/fit_direct.h"
#include "game/space.h"
#include "text.h"

#include <algorithm>
#include <sstream>
#include <type_traits>
#include <vector>

namespace debug
{
namespace
{
// ---- guarded reads
u32 R32(uintptr_t a)
{
    u32 v = 0;
    return a && safemem::Read(a, &v, 4) ? v : 0;
}
float RF(uintptr_t a)
{
    float v = 0;
    return a && safemem::Read(a, &v, 4) ? v : 0.0f;
}
u8 R8(uintptr_t a)
{
    u8 v = 0;
    return a && safemem::Read(a, &v, 1) ? v : 0;
}
u16 R16(uintptr_t a)
{
    u16 v = 0;
    return a && safemem::Read(a, &v, 2) ? v : 0;
}

// the reads, the rules and the purchase themselves: core\game\dealers.h, which this verb proves against the open window
using namespace dealers;

// ---- the open dealer window: the control named NN_Dealer and its NN_Inventory partner (+0x974)
struct Win
{
    u32 dealer = 0, inv = 0;
    int mode = 0; // +0x978: 1 commodity trader, 3 equipment dealer, 2 the ship dealer's final stage
};
Win OpenWindow()
{
    Win w;
    u32 d = uiclick::FindVisible("NN_Dealer");
    if (!d)
        d = uiclick::Find("NN_Dealer");
    if (d && exe::VtDealer.is(R32(d)) && exe::VtInventory.is(R32(R32(d + 0x974))))
        w.dealer = d;
    if (w.dealer)
        w.inv = R32(w.dealer + 0x974), w.mode = static_cast<int>(R32(w.dealer + 0x978));
    return w;
}

// ---- rows
// The window's rows: its own selection function for each row index, its own price function.
std::vector<Row> WindowRows(const Win& w)
{
    std::vector<Row> rows;
    if (!w.dealer || !exe::DealerSelectedGood.ok() || !exe::DealerPrice.ok())
        return rows;
    const u32 market = Market(), keep = R32(w.dealer + 0x3A4);
    for (u32 k = 0; k < 256; ++k)
    {
        Mem<u32>(w.dealer + 0x3A4) = k;
        const u32 good = hk::Call<u32(__thiscall*)(u32)>(exe::DealerSelectedGood, w.dealer);
        if (!good)
            break;
        Row r;
        const uintptr_t mgi = Mgi(market, good);
        r.good = good, r.name = hudinfo::EquipName(C().good2arch(good)), r.stock = Stock(mgi);
        r.price = hk::Call<int(__thiscall*)(u32, u32)>(exe::DealerPrice, w.dealer, good);
        r.level = RF(mgi + 0x14), r.rep = RF(mgi + 0x18), r.avail = R8(mgi + 0x24);
        rows.push_back(r);
    }
    Mem<u32>(w.dealer + 0x3A4) = keep;
    return rows;
}
// The window's verdict on its selected dealer row: 0x4837A0, then 0x47FEF0's tail on the window's own fields.
May WindowMay(const Win& w, u32* goodOut)
{
    May r;
    if (!w.dealer || !exe::DealerBuyMost.ok())
        return r;
    const u32 good = R32(w.dealer + 0x3A4) == 0xFFFFFFFF ? 0 : hk::Call<u32(__thiscall*)(u32)>(exe::DealerSelectedGood, w.dealer);
    if (goodOut)
        *goodOut = good;
    if (!good)
        return r;
    r.qty = hk::Call<int(__thiscall*)(u32, u32, int*)>(exe::DealerBuyMost, w.dealer, good, &r.reason);
    const uintptr_t mgi = Mgi(Market(), good);
    if ((r.reason == 0 || r.reason == 2) && mgi)
    {
        const int l = Mem<int>(exe::ClientRank);
        if (C().singlePlayer() && l >= 0 && l < 999 && static_cast<float>(l) < RF(mgi + 0x14) && LevelTested(exe::DealerLevelGateBuy))
            r.reason = 5, r.qty = 0;
        else if (RF(w.dealer + 0x990) < RF(mgi + 0x18))
            r.reason = 6, r.qty = 0;
        const int f = static_cast<int>(R32(w.inv + 0x32C));
        if ((f == 0 || f == 2) && exe::DealerHardpointFor.ok())
        {
            const u32 viewer = R32(w.inv + 0x330);
            if (!hk::Call<u32(__thiscall*)(u32, u32, bool)>(exe::DealerHardpointFor, viewer, good, true))
                r.reason = 7, r.qty = 0;
            else if (r.qty > 0 && !hk::Call<u32(__thiscall*)(u32, u32, bool)>(exe::DealerHardpointFor, viewer, good, false))
                r.reason = 8, r.qty = 0;
        }
    }
    return r;
}

std::string Narrow(const std::wstring& w) { return text::Utf8(w); }
void PutRow(std::ostringstream& o, int i, const Row& r)
{
    char b[256];
    sprintf_s(b, "  row %d good=0x%08X stock=%d price=%d level=%g rep=%g avail=%d \"", i, r.good, r.stock, r.price, r.level, r.rep, r.avail);
    o << b << Narrow(r.name) << "\"\n";
}
void PutState(std::ostringstream& o, u32 good)
{
    o << "frame=" << coreframe::g_frame << " cash=" << Cash() << " rank=" << Mem<int>(exe::ClientRank) << " level=" << Level()
      << " standing=" << Standing() << " hold=" << HoldUsed() << "/" << HoldCap();
    if (good)
    {
        const uintptr_t m = Mgi(Market(), good);
        char b[200];
        sprintf_s(b, " | MGI +0x04=%g +0x10=%d +0x14=%g +0x18=%g +0x20=%g +0x24=%u price(0x438060)=%d", RF(m + 4), static_cast<int>(R32(m + 0x10)),
                  RF(m + 0x14), RF(m + 0x18), RF(m + 0x20), R8(m + 0x24), UnitPrice(Market(), good));
        o << " stock(0x" << std::hex << good << std::dec << ")=" << Stock(m) << b;
    }
    o << "\n";
    for (const Desc& d : Held())
    {
        char b[200];
        sprintf_s(b, "  item id=%u arch=0x%08X count=%d health=%.4f mounted=%d mission=%d hp=%s\n", d.id, d.arch, d.count, d.health,
                  d.mounted ? 1 : 0, d.mission, d.hp.c_str());
        o << b;
    }
    // the stored weapon groups (docs\game\hud.md "HUD 2 readers": the manager's vector of groups, each {names, index}): what a mount,
    // a purchase on a hardpoint and a weapon's sale change beside the list
    const uintptr_t wg = exe::WeaponGroups.get();
    for (u32 g = R32(wg + 0xC), e = R32(wg + 0x10); wg && g && g < e && e - g <= 64; g += 4)
    {
        o << "  group " << R32(R32(g) + 0x10) << ":";
        for (u32 n = R32(R32(g) + 4), last = R32(R32(g) + 8); n && n < last && last - n <= 0x400; n += 0x10)
        {
            char hp[32] = {};
            safemem::Read(R32(n + 4), hp, sizeof(hp) - 1);
            o << " " << hp;
        }
        o << "\n";
    }
}
const Desc* FindHeld(const std::vector<Desc>& held, u16 id)
{
    for (const Desc& d : held)
        if (d.id == id)
            return &d;
    return nullptr;
}

// The direct purchase and sale (dealers::Buy / Sell), the player's state before and after
std::string NotSent(const char* verb, const Trade& t)
{
    std::string s = std::string("dealprobe ") + verb + ": ";
    if (!t.ids && !t.reason)
        return s + t.no;
    return s + "REFUSED before any send: " + (t.reason ? "reason " + std::to_string(t.reason) + " " : std::string()) + "IDS " + std::to_string(t.ids);
}
std::string BuySaid(bool trader, u32 good, int count)
{
    std::ostringstream before, o;
    PutState(before, good);
    const Trade t = Buy(trader, good, count);
    if (t.no)
        return NotSent("buy", t);
    o << "before " << before.str() << "sent GFGoodBuy(base 0x" << std::hex << t.base << ", good 0x" << good << std::dec << ", " << t.count << "), ReqAddItem(0x"
      << std::hex << t.arch << std::dec << ", " << (t.hp.empty() ? "cargo bay" : t.hp) << ", " << t.count << ", mounted " << t.mounted << "), ReqChangeCash(-"
      << t.credits << "), free rounds " << t.rounds << "\nafter ";
    PutState(o, good);
    return o.str();
}
std::string SellSaid(bool trader, u16 id, int count)
{
    std::ostringstream before, o;
    const std::vector<Desc> held = Held();
    const Desc* d = FindHeld(held, id);
    PutState(before, d ? C().arch2good(d->arch) : 0);
    const Trade t = Sell(trader, id, count);
    if (t.no)
        return NotSent("sell", t);
    o << "before " << before.str() << "sent ReqChangeCash(+" << t.credits << (t.used ? ", used: held at the visit's start" : ", full") << "), GFGoodSell(good 0x"
      << std::hex << t.good << std::dec << ", " << t.count << "), ReqRemoveItem(" << id << ", " << t.count << ") = " << t.removed << "\nafter ";
    PutState(o, t.good);
    return o.str();
}

// ---- the probe's second part (audit 178_ U0): mount / unmount, jettison, the final stage
void NN(const char* line) { hk::Call<void(__cdecl*)(u32, u32)>(exe::QueueNN, C().createId(line), 0u); }
// The window copy's node (P+0x34C) of an item, 0 none.
uintptr_t WindowDesc(u32 inv, u16 id)
{
    for (const Desc& d : ListItems(inv + 0x34C))
        if (d.id == id)
            return d.at;
    return 0;
}
// mount <id> / unmount <id>: the direct route, no window (dealers::Mount), the player's state before and after
std::string DirectMount(u16 id, bool mount)
{
    std::ostringstream o;
    o << "before ";
    PutState(o, 0);
    const Change c = Mount(id, mount);
    o << (c.refusal ? "refused: mount_rules.h Refusal " + std::to_string(c.refusal) : "sent") << " hp=" << c.hp << "\nafter ";
    PutState(o, 0);
    return o.str();
}
// winmount <id>: the window's own toggle (InvMount on the open dealer's player list, the item's node of its copy, its mounted flag).
std::string WindowMount(const Win& w, u16 id)
{
    if (!w.inv || !exe::InvMount.ok())
        return "dealprobe winmount: no dealer or INVENTORY window";
    const uintptr_t e = WindowDesc(w.inv, id);
    if (!e)
        return "dealprobe winmount: not in the window's copy";
    const bool was = R8(e + 0xC) != 0;
    std::ostringstream o;
    o << "before ";
    PutState(o, 0);
    hk::Call<void(__thiscall*)(u32, uintptr_t, int)>(exe::InvMount, w.inv, e, was ? 1 : 0);
    o << "called InvMount(P, node " << id << ", " << (was ? 1 : 0) << ")\nafter ";
    PutState(o, 0);
    return o.str();
}
// hp <id>: the hardpoint a mount would take: the data's and (a window open) the window's own 0x585F20(viewer, good, 0).
std::string HardpointOf(const Win& w, u16 id)
{
    const std::vector<Desc> held = Held();
    const Desc* d = FindHeld(held, id);
    if (!d)
        return "dealprobe hp: no such item";
    std::string win = "(no window)";
    if (w.inv && exe::DealerHardpointFor.ok())
    {
        const u32 s = hk::Call<u32(__thiscall*)(u32, u32, bool)>(exe::DealerHardpointFor, R32(w.inv + 0x330), C().arch2good(d->arch), false);
        char b[64] = {};
        if (s)
            safemem::Read(s, b, sizeof(b) - 1);
        win = s ? b : "";
    }
    const std::string data = HardpointFor(d->arch);
    // the game compares hardpoint names without case (stricmp at 0x586123 / 0x586297 / 0x586E2F); the spelling is shown as each gives it
    return "hp id=" + std::to_string(id) + " class=" + std::to_string(hk::Call<int(__cdecl*)(u32)>(exe::DealerClassOf, d->arch)) + " data=" + (data.empty() ? "-" : data) + " window=" + (win.empty() ? "-" : win) +
           (w.inv ? (_stricmp(data.c_str(), win.c_str()) == 0 ? " EQUAL" : " DIFFER") : "");
}
// jettison <id> <n>: the direct route in space: the INVENTORY's JettisonAcceptButton's checks and calls (0x47A9F2-0x47AA63) with no
// window: the item held and not mounted, the player's object, its vtable slot 14 verified as JettisonCargo, then the window's line.
std::string Jettison(u16 id, int count)
{
    const std::vector<Desc> held = Held();
    const Desc* d = FindHeld(held, id);
    if (!d)
        return "dealprobe jettison: no such item";
    if (d->mounted)
        return "dealprobe jettison: refused, mounted (the window's EquipDesc +0xC test)";
    if (!exe::GetPlayerIObj.ok() || !exe::JettisonCargo.ok() || !exe::OwnClientId.ok() || !exe::QueueNN.ok())
        return "dealprobe jettison: a symbol is unresolved";
    const u32 obj = hk::Call<u32(__cdecl*)()>(exe::GetPlayerIObj);
    if (!obj)
        return "dealprobe jettison: refused, no player object (docked?)";
    const u32 rw = obj + 4, slot = R32(R32(rw) + 0x38);
    if (!exe::JettisonCargo.is(slot))
        return "dealprobe jettison: slot 14 is not JettisonCargo";
    std::ostringstream o;
    o << "before ";
    PutState(o, 0);
    const int r = hk::Call<int(__thiscall*)(u32, u16, int, u32)>(exe::JettisonCargo, rw, id, count, Mem<u32>(exe::OwnClientId));
    NN("cargo_jettisoned");
    o << "sent JettisonCargo(" << id << ", " << count << ") = " << r << ", QueueNN(cargo_jettisoned)\nafter ";
    PutState(o, 0);
    Log("dealprobe jettison: item %u x%d", id, count);
    return o.str();
}
// invselect <id>: the open INVENTORY window's own filter and row selection for an item (InvSetFilter, InvSelectRow), as clicks would.
std::string InvSelect(u16 id)
{
    u32 win = uiclick::FindVisible("NN_Inventory");
    if (!win || !exe::VtInventory.is(R32(win)) || !exe::InvSetFilter.ok() || !exe::InvSelectRow.ok())
        return "dealprobe invselect: no inventory window";
    for (int f = 0; f < 5; ++f)
    {
        hk::Call<void(__thiscall*)(u32, int, int)>(exe::InvSetFilter, win, f, 1);
        const u32 keepRow = R32(win + 0x3A4), keepDesc = R32(win + 0x4F4);
        int found = -1;
        for (int k = 0; k < 256 && found < 0; ++k)
        {
            Mem<u32>(win + 0x3A4) = static_cast<u32>(k), Mem<u32>(win + 0x4F4) = 0;
            const u32 dd = hk::Call<u32(__fastcall*)(u32)>(exe::InvSelected, win);
            if (!dd)
                break;
            if (R16(dd + 2) == id)
                found = k;
        }
        Mem<u32>(win + 0x3A4) = keepRow, Mem<u32>(win + 0x4F4) = keepDesc;
        if (found >= 0)
        {
            // (the selection alone does not stand the JettisonButton up: the row's own click does, seen 17 Nov 2026; `view` names that row's
            // control for a click)
            const int visible = found - static_cast<int>(R32(win + 0x3C4));
            hk::Call<void(__thiscall*)(u32, int, int)>(exe::InvSelectRow, win, visible, 1);
            return "dealprobe invselect: filter " + std::to_string(f) + " row " + std::to_string(found) +
                   (visible >= 0 && visible < 5 ? " view=ItemView0" + std::to_string(visible + 1) : " view=-") + " -> selected row " +
                   std::to_string(static_cast<int>(R32(win + 0x3A4))) + " count(+0x93C)=" + std::to_string(R32(win + 0x93C)) +
                   " +0x4E3=" + std::to_string(R8(win + 0x4E3));
        }
    }
    return "dealprobe invselect: not in the window's rows";
}
// ---- a checkout with named hardpoints (fit, settled)
fitplan::Plan g_fit;
std::string RowsSaid(const std::vector<fitplan::Row>& rows)
{
    std::vector<std::string> l;
    for (const fitplan::Row& r : rows)
    {
        char b[160];
        sprintf_s(b, "0x%08X %s m%d x%d", r.arch, r.hp.empty() ? "-" : r.hp.c_str(), r.mounted ? 1 : 0, r.count);
        l.push_back(b);
    }
    std::sort(l.begin(), l.end());
    std::string s;
    for (const std::string& x : l)
        s += (s.empty() ? "" : "; ") + x;
    return s;
}
std::string FitSaid(std::istream& in)
{
    static const char* const kNo[] = {"go", "not ready", "gone", "asked twice", "refused by the game", "too many", "no such hardpoint", "wrong type", "place taken in the cart", "no money", "no room"};
    static const char* const kCall[] = {"sell", "off", "on", "buy-on", "buy-alone", "buy-hold"};
    std::vector<fitplan::Ask> asks;
    bool dry = false;
    for (std::string w; in >> w;)
    {
        if (w == "dry")
        {
            dry = true;
            continue;
        }
        fitplan::Ask a;
        if (const size_t at = w.find('@'); at != std::string::npos)
            a.hp = w.substr(at + 1), w.resize(at);
        if (const size_t x = w.find('*'); x != std::string::npos)
            a.count = atoi(w.c_str() + x + 1), w.resize(x);
        const size_t c = w.find(':');
        const std::string k = w.substr(0, c);
        if (c == std::string::npos || (k != "buy" && k != "put" && k != "sell"))
            return "dealprobe fit: not an ask: " + w;
        a.what = k == "buy" ? fitplan::Do::kBuy : k == "put" ? fitplan::Do::kPut : fitplan::Do::kSell;
        a.thing = static_cast<u32>(strtoul(w.c_str() + c + 1, nullptr, 0));
        asks.push_back(a);
    }
    const fitplan::Plan p = dry ? fitdirect::Weigh(asks) : fitdirect::Checkout(asks);
    std::ostringstream o;
    if (p.no)
    {
        o << "fit REFUSED before any call: " << kNo[p.no] << " (ask " << p.ask << ", need " << p.need << ", item " << p.item << ")";
        return o.str();
    }
    if (!dry)
        g_fit = p;
    o << (dry ? "fit would go" : "fit sent") << ": credits " << Cash() << " to " << p.credits << ", hold to " << p.used << "/" << HoldCap() << "\n";
    for (const fitplan::Step& s : p.steps)
    {
        o << "  step " << kCall[static_cast<int>(s.call)] << " ask=" << s.ask << " id=" << s.id << " arch=0x" << std::hex << s.arch << std::dec << " x" << s.count
          << " from=" << (s.from.empty() ? "-" : s.from) << " to=" << (s.hp.empty() ? "-" : s.hp) << " money=" << s.money << " rounds=" << s.roundsBought << "/"
          << s.roundsGiven << " groups=";
        for (const int g : s.groups)
            o << g << ",";
        o << (s.keepGroups ? "kept" : "") << "\n";
    }
    return o.str();
}
std::string SettledSaid()
{
    std::vector<fitplan::Row> now;
    for (const Desc& d : Held())
        fitplan::Count(now, d.arch, _stricmp(d.hp.c_str(), "BAY") ? d.hp : std::string(), d.mounted, d.count);
    const bool same = fitdirect::Settled(g_fit);
    std::ostringstream o;
    o << "settled " << (same ? "EQUAL" : "DIFFER") << " cash=" << Cash() << " planned=" << g_fit.credits << " hold=" << HoldUsed() << " planned=" << g_fit.used << "\n";
    if (!same)
        o << "  now:  " << RowsSaid(now) << "\n  plan: " << RowsSaid(g_fit.after) << "\n";
    // the room's ship: +0x74 its HardpointSummary (+8 the names), +0x78 how many, +0x7C the models (-1 none)
    o << "  models:";
    if (const u32 ship = exe::RoomShipAt.ok() ? Mem<u32>(exe::RoomShipAt) : 0)
        for (u32 i = 0, n = std::min<u32>(R32(ship + 0x78), 512), names = R32(R32(ship + 0x74) + 8); i < n; ++i)
            if (R32(R32(ship + 0x7C) + i * 4) != 0xFFFFFFFF)
            {
                char hp[64] = {};
                safemem::Read(R32(names + i * 4), hp, sizeof(hp) - 1);
                o << " " << hp << "=0x" << std::hex << R32(R32(ship + 0x80) + i * 4) << std::dec;
            }
    return o.str();
}
// volume <arch> <v>: the archetype's volume in this game's memory, one for the client and the server (a fixture: no gun a player's
// ship mounts takes room in HD Edition's data, so a gun the hold has no room for has to be made)
std::string VolumeSaid(std::istream& in)
{
    std::string a;
    float v = 0;
    in >> a >> v;
    const u8* eq = C().getEquip(static_cast<u32>(strtoul(a.c_str(), nullptr, 0)));
    const float was = eq ? RF(reinterpret_cast<uintptr_t>(eq) + 0x5C) : -1;
    if (was < 0)
        return "dealprobe volume: no such equipment";
    Mem<float>(reinterpret_cast<uintptr_t>(eq) + 0x5C) = v;
    return "dealprobe volume: " + a + " " + std::to_string(was) + " -> " + std::to_string(v);
}
bool Shown(u32 control) { return control && (R8(control + 0x6C) & 3) != 0; }
// final: the ship dealer's final stage (NN_Dealer mode 2): its fields, the "may" by the window's own sum (0x483AE0 / 0x47FEF0:
// net = +0x9F8 - +0x9FC - V(dealer side) + V(player side) <= credits) beside the data's parts, and the window's ContinueButton.
std::string Final(const Win& w)
{
    if (!w.dealer || w.mode != 2)
        return "dealprobe final: no final stage open";
    if (!exe::ListValue.ok() || !exe::ShipTradeIn.ok())
        return "dealprobe final: ListValue / ShipTradeIn unresolved";
    using ValueFn = int(__cdecl*)(uintptr_t, uintptr_t, uintptr_t);
    const u32 W = w.dealer, P = w.inv;
    const int price = static_cast<int>(R32(W + 0x9F8)), tradeIn = static_cast<int>(R32(W + 0x9FC));
    const int vW = hk::Call<ValueFn>(exe::ListValue, W + 0x34C, W + 0x330, P + 0x3A8);
    const int vP = hk::Call<ValueFn>(exe::ListValue, P + 0x34C, P + 0x330, P + 0x3A8);
    const int net = price - tradeIn - vW + vP, cash = static_cast<int>(Cash());
    const bool may = cash >= net && R8(W + 0x98C) == 0;
    const bool cont = Shown(R32(W + 0x9E0)), problem = Shown(R32(W + 0x9E8));
    // the data's parts, no window: the old ship's trade-in, the player's list valued with all of it held at the opening, the hull's price
    const int tradeData = hk::Call<int(__cdecl*)(u32, bool)>(exe::ShipTradeIn, ShipArch(), true);
    const uintptr_t cl = reinterpret_cast<uintptr_t>(ClientList());
    const int vPData = cl ? hk::Call<ValueFn>(exe::ListValue, cl, 0, cl) : -1;
    const u32 pkg = R32(W + 0x97C);
    const u8* gi = pkg ? C().findById(pkg) : nullptr;
    const u32 hull = gi ? R32(reinterpret_cast<uintptr_t>(gi) + 0x90) : 0;
    const int priceData = hull ? static_cast<int>(hk::Call<float(__thiscall*)(u32, u32)>(exe::MarketGoodPrice, Market(), hull)) : -1;
    char b[640];
    sprintf_s(b, "final package=0x%08X arch=0x%08X price(+0x9F8)=%d tradein(+0x9FC)=%d V(dealer)=%d V(player)=%d net=%d cash=%d +0x98C=%u "
                 "lists dealer=%zu player=%zu | may(window sum)=%d ContinueButton=%s ShipBuyProblem=%s -> %s | data: tradein=%d%s "
                 "V(player, all held)=%d%s hull=0x%08X price=%d%s",
              pkg, R32(W + 0x348), price, tradeIn, vW, vP, net, cash, R8(W + 0x98C), ListItems(W + 0x34C).size(), ListItems(P + 0x34C).size(),
              may ? 1 : 0, cont ? "shown" : "hidden", problem ? "shown" : "hidden", may == cont ? "EQUAL" : "DIFFER", tradeData,
              tradeData == tradeIn ? " (=)" : " (differs)", vPData, vPData == vP ? " (=)" : " (differs)", hull, priceData,
              priceData == price ? " (=)" : " (differs)");
    return b;
}
// The prices' calibration (lane dealerprice, 18 Dec 2026), against the game's own: `buyprice <good>` the dealer's price asked with
// the stand-in (BuyPrice) beside the open window's own DealerPrice; `value <id> [n]` a sale of n of a held item: the page's figure
// (Credit, the window's sale 0x47EEA0's rule) used and new, beside ListValue 0x4C6F70 (the ship dealer's value function) on a list
// of that one item, used (no snapshot) and new (an empty one); `health <id> <h> [count]` writes the client list's health (and count:
// a test world's damaged item or stack, client side only: the window copies it when it opens)
std::string PriceSaid(const std::string& what, std::istream& in, const Win& w)
{
    std::string a, b;
    in >> a >> b;
    const u32 arg = static_cast<u32>(strtoul(a.c_str(), nullptr, 0));
    char s[400];
    if (what == "buyprice" && a == "all") // every good of the base's market (the trader's and the equipment dealer's)
    {
        if (!w.dealer || !exe::DealerPrice.ok())
            return "dealprobe buyprice all: no dealer window";
        int same = 0, differ = 0, launchers = 0, factored = 0;
        std::ostringstream o;
        for (const auto& g : MarketGoods(Market()))
        {
            const int mine = BuyPrice(Market(), g.first), win = hk::Call<int(__thiscall*)(u32, u32)>(exe::DealerPrice, w.dealer, g.first);
            launchers += mine != UnitPrice(Market(), g.first);
            if (const float stored = baseinfo::PriceHere(g.first); stored >= 0 && stored != Price(Market(), g.first)) // (the verdict's old price)
                ++factored, o << "  FACTORED good=0x" << std::hex << g.first << std::dec << " stored=" << stored << " MarketGoodPrice=" << Price(Market(), g.first) << "\n";
            if (mine == win)
                ++same;
            else
                ++differ, o << "  DIFFER good=0x" << std::hex << g.first << std::dec << " standin=" << mine << " window=" << win << "\n";
        }
        o << "buyprice all: " << same << " EQUAL, " << differ << " DIFFER (" << launchers << " with free rounds priced), " << factored << " whose stored price differs from MarketGoodPrice; hold=" << HoldUsed() << "/" << HoldCap();
        return o.str();
    }
    if (what == "buyprice")
    {
        const int mine = BuyPrice(Market(), arg);
        const int win = w.dealer && exe::DealerPrice.ok() ? hk::Call<int(__thiscall*)(u32, u32)>(exe::DealerPrice, w.dealer, arg) : -1;
        sprintf_s(s, "buyprice good=0x%08X standin=%d window=%d unit=%d hold=%g/%g %s", arg, mine, win, UnitPrice(Market(), arg), HoldUsed(), HoldCap(),
                  win < 0 ? "(no window)" : mine == win ? "EQUAL" : "DIFFER");
        return s;
    }
    const std::vector<Desc> held = Held();
    const Desc* d = FindHeld(held, static_cast<u16>(arg));
    if (!d)
        return "dealprobe " + what + ": no such item";
    if (what == "health")
    {
        const float h = static_cast<float>(atof(b.c_str()));
        if (!(h > 0 && h <= 1))
            return "dealprobe health: 0 < h <= 1";
        Mem<float>(d->at + 0x10) = h;
        int n = 0; // (and a count: a used stack of a good that is not combinable, which the game's own purchases never make)
        if (in >> n && n > 0)
            Mem<int>(d->at + 0x14) = n;
        return "dealprobe health: item " + a + " health " + b + (n > 0 ? " count " + std::to_string(n) : std::string());
    }
    const int n = b.empty() ? d->count : atoi(b.c_str());
    if (!exe::ListValue.ok())
        return "dealprobe value: ListValue unresolved";
    // a std::list of one node (+0 next, +4 prev, +8 the EquipDesc) and an empty one; the list header {allocator, head, size}
    struct Node
    {
        uintptr_t next, prev;
        u8 desc[0x40];
    };
    Node one{}, head{}, none{};
    safemem::Read(d->at, one.desc, 0x24);
    memcpy(one.desc + 0x14, &n, 4);
    head.next = head.prev = reinterpret_cast<uintptr_t>(&one), one.next = one.prev = reinterpret_cast<uintptr_t>(&head);
    none.next = none.prev = reinterpret_cast<uintptr_t>(&none);
    const uintptr_t list[3] = {0, reinterpret_cast<uintptr_t>(&head), 1}, empty[3] = {0, reinterpret_cast<uintptr_t>(&none), 0};
    using ValueFn = int(__cdecl*)(uintptr_t, uintptr_t, uintptr_t);
    const int lvUsed = hk::Call<ValueFn>(exe::ListValue, reinterpret_cast<uintptr_t>(list), 0, 0);
    const int lvNew = hk::Call<ValueFn>(exe::ListValue, reinterpret_cast<uintptr_t>(list), 0, reinterpret_cast<uintptr_t>(empty));
    const int winOld = w.inv ? (C().findItem(reinterpret_cast<const void*>(w.inv + 0x3A8), d->id) != nullptr ? 1 : 0) : -1;
    sprintf_s(s, "value id=%u arch=0x%08X n=%d health=%.4f price=%g old(data)=%d old(window)=%d | ours used=%d new=%d | ListValue used=%d new=%d",
              d->id, d->arch, n, d->health, Price(Market(), C().arch2good(d->arch)), InSnap(d->id) ? 1 : 0, winOld, Credit(Market(), *d, n, true),
              Credit(Market(), *d, n, false), lvUsed, lvNew);
    return s;
}
} // namespace
} // namespace debug

// The verb (debugverbs.cpp's dispatch declares it at its call). Test tooling: refuses without the test switch and in
// multiplayer.
std::string DealProbe(std::istream& in)
{
    using namespace debug;
    if (!TestSwitch())
        return "dealprobe: test games only";
    if (space::Multiplayer())
        return "dealprobe: single player only";
    if (!Ready())
        return "dealprobe: a symbol or a Common.dll export is unresolved";
    std::string what, side;
    in >> what;
    if (what == "jettison" || what == "invselect" || what == "items" || what == "invcount") // in space (audit 178_ U0)
    {
        u32 id = 0;
        int n = 1;
        in >> id >> n;
        if (what == "items")
        {
            std::ostringstream s;
            PutState(s, 0);
            return s.str();
        }
        if (what == "invcount") // the open INVENTORY's jettison count (+0x93C), its +0x4E3 and selected row (+0x3A4)
        {
            const u32 win = uiclick::FindVisible("NN_Inventory");
            if (!win || !exe::VtInventory.is(R32(win)))
                return "dealprobe invcount: no inventory window";
            return "invcount count(+0x93C)=" + std::to_string(R32(win + 0x93C)) + " +0x4E3=" + std::to_string(R8(win + 0x4E3)) +
                   " row(+0x3A4)=" + std::to_string(static_cast<int>(R32(win + 0x3A4)));
        }
        if (baseinfo::Docked())
            return "dealprobe " + what + ": in space only";
        return what == "jettison" ? Jettison(static_cast<u16>(id), n) : InvSelect(static_cast<u16>(id));
    }
    if (!baseinfo::Docked())
        return "dealprobe: not docked";
    std::ostringstream o;
    const Win w = OpenWindow();
    if (what == "hp" || what == "mount" || what == "unmount" || what == "winmount") // docked (audit 178_ U0)
    {
        u32 id = 0;
        in >> id;
        if (what == "hp" || what == "winmount")
        {
            Win v = w; // no dealer open: the docked INVENTORY window (the same class: its EquipToggle is this InvMount, audit 178_ U1)
            if (!v.inv)
                if (const u32 inv = uiclick::FindVisible("NN_Inventory"); inv && exe::VtInventory.is(R32(inv)))
                    v.inv = inv;
            return what == "hp" ? HardpointOf(v, static_cast<u16>(id)) : WindowMount(v, static_cast<u16>(id));
        }
        if (w.dealer)
            return "dealprobe " + what + ": a dealer window is open: the direct route runs with none";
        return DirectMount(static_cast<u16>(id), what == "mount");
    }
    if (what == "hull") // hull <h>: the ship's hull set to share h (0 < h <= 1) by the game's own request (exe::SendHullStatus, IServer
                        // ReqHullStatus, core\flexe.h; the repair window's REPAIR sends it with 1.0): a damaged
                        // ship to repair
    {
        float h = 0;
        if (!(in >> h) || !(h > 0 && h <= 1))
            return "dealprobe hull: 0 < h <= 1";
        if (!exe::SendHullStatus.ok())
            return "dealprobe hull: SendHullStatus unresolved";
        hk::Call<void(__cdecl*)(float)>(exe::SendHullStatus, h);
        return "dealprobe hull: asked " + std::to_string(h);
    }
    if (what == "repair") // repair: the copy held to its original: the copy's rows (dealers::Mends, HUD 2's repair page) beside the open
                          // NN_Repair window's own list (+0x334 first, +0x338 end, 0x20 a row: kind, id, name ids, cost, health %;
                          // decomp nn_repair.h FRepairItem): EQUAL when every row's kind, id, ids, cost and health % agree in order
                          // (EMPTY when both lists are: no proof)
    {
        const std::vector<Mend> mine = Mends();
        auto row = [](int kind, int id, u32 ids, int cost, int pct) {
            return "[" + std::to_string(kind) + " " + std::to_string(id) + " " + std::to_string(ids) + " " + std::to_string(cost) + " " + std::to_string(pct) + "%]";
        };
        std::string a, b;
        for (const Mend& m : mine)
            a += row(m.kind, m.id, m.ids, m.cost, static_cast<int>(static_cast<double>(m.health) * 100.0));
        // (the rule's inputs, each row: kind health basis scale count cost - the unit check's fixture rows, mend_window.tsv)
        std::string ins;
        for (const Mend& m : mine)
        {
            char t[128];
            snprintf(t, sizeof t, " {%d %.9g %.9g %.9g %d %d}", m.kind, static_cast<double>(m.health), static_cast<double>(m.basis), static_cast<double>(m.scale), m.count, m.cost);
            ins += t;
        }
        Log("dealprobe repair: the rule's inputs:%s", ins.c_str());
        const u32 win = uiclick::FindVisible("NN_Repair");
        if (!win || !exe::VtRepair.is(R32(win)))
            return "dealprobe repair: copy " + std::to_string(mine.size()) + " " + a + " window: not open";
        const u32 first = R32(win + 0x334), end = R32(win + 0x338);
        int n = 0;
        for (u32 p = first; p && p < end && n < 64; p += 0x20, ++n)
            b += row(static_cast<int>(R32(p)), static_cast<int>(R32(p + 4) & 0xFFFF), R32(p + 8), static_cast<int>(R32(p + 0xC)), static_cast<int>(R32(p + 0x10)));
        // (an empty list never passes: a row needs damage to compare)
        return std::string("dealprobe repair: ") + (a == b ? (n ? "EQUAL" : "EMPTY") : "DIFFER") + " copy " + std::to_string(mine.size()) + " " + a + " window " +
               std::to_string(n) + " " + b;
    }
    if (what == "fit" || what == "settled")
        return what == "fit" ? FitSaid(in) : SettledSaid();
    if (what == "volume")
        return VolumeSaid(in);
    if (what == "qty") // the open window's own amount (its slider's value, +0x988: the count its button trades)
    {
        int n = 0;
        if (!(in >> n) || n < 1 || !w.dealer)
            return "dealprobe qty: no dealer window, or no amount";
        Mem<u32>(w.dealer + 0x988) = static_cast<u32>(n);
        return "dealprobe qty: " + std::to_string(n);
    }
    if (what == "final")
        return Final(w);
    if (what == "state")
    {
        std::string g;
        in >> g;
        PutState(o, static_cast<u32>(strtoul(g.c_str(), nullptr, 0)));
        o << "window " << (w.dealer ? (w.mode == 1 ? "trader" : w.mode == 3 ? "equip" : "other") : "none");
        return o.str();
    }
    if (what == "snap")
    {
        TakeSnap();
        return "dealprobe snap: " + std::to_string(SnapSize()) + " items held at base " + std::to_string(Base());
    }
    if (what == "health" || what == "value" || what == "buyprice")
        return PriceSaid(what, in, w);
    // (selectfinal <id>: the final stage's dealer side, whose rows are items as the player's are: audit 178_ U3's take-back move)
    if (what == "select" || what == "selectheld" || what == "selectfinal") // the window's own row selection (InvSelectRow), as a click on the row
    {
        std::string a;
        in >> a;
        const u32 want = static_cast<u32>(strtoul(a.c_str(), nullptr, 0));
        if (!w.dealer || !exe::InvSelectRow.ok())
            return "dealprobe select: no dealer window";
        if (what == "selectfinal" && w.mode != 2)
            return "dealprobe selectfinal: no final stage open";
        const bool mine = what != "select";
        const u32 win = what == "selectheld" ? w.inv : w.dealer, keepRow = R32(win + 0x3A4), keepDesc = R32(win + 0x4F4);
        int found = -1;
        for (int k = 0; k < 256 && found < 0; ++k)
        {
            Mem<u32>(win + 0x3A4) = static_cast<u32>(k);
            if (mine)
            {
                Mem<u32>(win + 0x4F4) = 0;
                const u32 dd = hk::Call<u32(__fastcall*)(u32)>(exe::InvSelected, win);
                if (dd && R16(dd + 2) == want)
                    found = k;
            }
            else
            {
                const u32 g = hk::Call<u32(__thiscall*)(u32)>(exe::DealerSelectedGood, win);
                if (!g)
                    break;
                if (g == want)
                    found = k;
            }
        }
        Mem<u32>(win + 0x3A4) = keepRow;
        Mem<u32>(win + 0x4F4) = keepDesc;
        if (found < 0)
            return "dealprobe select: not in the window's rows";
        hk::Call<void(__thiscall*)(u32, int, int)>(exe::InvSelectRow, win, found - static_cast<int>(R32(win + 0x3C4)), 1);
        if (!mine) // the rest of the dealer row click (0x482120, after its InvSelectRow): the quantity back to 1, the purchase's
        {          // hardpoint name (inventory +0x394) cleared and re-chosen for the new row (filters 0 / 2), the player's row
                   // deselected. Without it the name a weapon row left caps every later row at 1 (seen: ammo, nanobots).
            Mem<u32>(w.dealer + 0x988) = 1;
            C().cacheClear(reinterpret_cast<void*>(w.inv + 0x394));
            const u32 g = hk::Call<u32(__thiscall*)(u32)>(exe::DealerSelectedGood, w.dealer);
            const int f = static_cast<int>(R32(w.dealer + 0x32C));
            if (g && (f == 0 || f == 2) && exe::DealerHardpointFor.ok())
                if (const u32 hp = hk::Call<u32(__thiscall*)(u32, u32, bool)>(exe::DealerHardpointFor, R32(w.inv + 0x330), g, false))
                    Mem<u32>(w.inv + 0x394) = reinterpret_cast<u32>(C().stringAlloc(reinterpret_cast<const char*>(hp), false));
            Mem<u32>(w.inv + 0x3A4) = 0xFFFFFFFF;
            Mem<u32>(w.inv + 0x4F4) = 0;
        }
        return "dealprobe select: row " + std::to_string(found) + " -> selected row " + std::to_string(static_cast<int>(R32(win + 0x3A4)));
    }
    if (what == "window" || what == "compare")
    {
        if (!w.dealer || (w.mode != 1 && w.mode != 3))
            return "dealprobe " + what + ": no commodity trader or equipment dealer window open";
        const bool trader = w.mode == 1;
        const int filter = trader ? 4 : static_cast<int>(R32(w.dealer + 0x32C));
        const std::vector<Row> win = WindowRows(w);
        if (what == "window")
        {
            o << "window " << (trader ? "trader" : "equip") << " filter=" << filter << " standing(+0x990)=" << RF(w.dealer + 0x990)
              << " rank=" << Mem<int>(exe::ClientRank) << " rows=" << win.size() << "\n";
            for (size_t i = 0; i < win.size(); ++i)
                PutRow(o, static_cast<int>(i), win[i]);
            u32 g = 0;
            const May m = WindowMay(w, &g);
            o << "selected good=0x" << std::hex << g << std::dec << " window: reason=" << m.reason << " IDS " << IdsOf(m.reason) << " qty=" << m.qty
              << " button=" << (uiclick::FindVisible("BuySellTradeButton") ? 1 : 0) << " error=" << (uiclick::FindVisible("ErrorHelp") ? 1 : 0);
            if (g)
            {
                const May mine = MayBuy(Market(), g, filter, Standing(), Level());
                o << " | data: reason=" << mine.reason << " IDS " << IdsOf(mine.reason) << " qty=" << mine.qty
                  << ((mine.reason == 0) == (m.reason == 0) && mine.reason == m.reason && mine.qty == m.qty ? " EQUAL" : " DIFFER");
            }
            // the player's side: the window's rows (InvSelected per row) with its own snapshot test, beside the data's
            o << "\nplayer side (filter " << R32(w.inv + 0x32C) << "):\n";
            const u32 row = R32(w.inv + 0x3A4), desc = R32(w.inv + 0x4F4);
            int nothing = 0;
            for (int k = 0; k < 96 && nothing < 16; ++k)
            {
                Mem<u32>(w.inv + 0x3A4) = static_cast<u32>(k);
                Mem<u32>(w.inv + 0x4F4) = 0;
                const u32 dd = hk::Call<u32(__fastcall*)(u32)>(exe::InvSelected, w.inv);
                if (!dd)
                {
                    ++nothing;
                    continue;
                }
                nothing = 0;
                const Desc d = ReadDesc(dd);
                const bool winOld = C().findItem(reinterpret_cast<const void*>(w.inv + 0x3A8), d.id) != nullptr;
                const bool myOld = InSnap(d.id);
                char b[256];
                sprintf_s(b, "  row %d id=%u arch=0x%08X count=%d health=%.4f mounted=%d old(window)=%d old(data)=%d credit1(window rule)=%d credit1(data)=%d maysell(data)=%d \"",
                          k, d.id, d.arch, d.count, d.health, d.mounted ? 1 : 0, winOld ? 1 : 0, myOld ? 1 : 0, Credit(Market(), d, 1, winOld),
                          Credit(Market(), d, 1, myOld), MaySell(d, trader));
                o << b << Narrow(hudinfo::EquipName(d.arch)) << "\"\n";
            }
            Mem<u32>(w.inv + 0x3A4) = row;
            Mem<u32>(w.inv + 0x4F4) = desc;
            return o.str();
        }
        const float st = RF(w.dealer + 0x990);
        const std::vector<Row> mine = Rows(trader, filter, st, Level());
        int diff = 0;
        for (size_t i = 0; i < std::max(win.size(), mine.size()); ++i)
        {
            const Row* a = i < mine.size() ? &mine[i] : nullptr;
            const Row* b = i < win.size() ? &win[i] : nullptr;
            if (a && b && a->good == b->good && a->price == b->price && a->stock == b->stock && a->level == b->level && a->rep == b->rep &&
                (trader || a->avail == b->avail))
                continue;
            ++diff;
            o << "DIFF row " << i << "\n data  ";
            if (a)
                PutRow(o, static_cast<int>(i), *a);
            o << " window";
            if (b)
                PutRow(o, static_cast<int>(i), *b);
            o << "\n";
        }
        o << (diff ? "compare: DIFFER " : "compare: EQUAL ") << mine.size() << " data rows, " << win.size() << " window rows ("
          << (trader ? "trader" : "equip") << " filter " << filter << ", standing data " << Standing() << " window " << st << ")";
        return o.str();
    }
    in >> side;
    const bool trader = side == "trader";
    if (!trader && side != "equip")
        return "dealprobe: trader|equip expected";
    if (what == "list")
    {
        int filter = trader ? 4 : 0;
        in >> filter;
        const float st = Standing();
        const int lv = Level();
        const std::vector<Row> rows = Rows(trader, filter, st, lv);
        o << "data " << side << " filter=" << filter << " standing=" << st << " level=" << lv << " MAX_PLAYER_AMMO=" << *C().maxAmmo
          << " rows=" << rows.size() << "\n";
        for (size_t i = 0; i < rows.size(); ++i)
        {
            PutRow(o, static_cast<int>(i), rows[i]);
            const May m = MayBuy(Market(), rows[i].good, filter, st, lv);
            o << "    may: reason=" << m.reason << " IDS " << IdsOf(m.reason) << " qty=" << m.qty << "\n";
        }
        o << "held:\n";
        for (const Desc& d : Held())
        {
            const int cls = hk::Call<int(__cdecl*)(u32)>(exe::DealerClassOf, d.arch);
            if (trader ? cls != 4 : (cls == 4 || cls == 5))
                continue;
            char b[200];
            sprintf_s(b, "  id=%u arch=0x%08X class=%d count=%d health=%.4f old=%d credit1=%d maysell=%d \"", d.id, d.arch, cls, d.count, d.health,
                      InSnap(d.id) ? 1 : 0, Credit(Market(), d, 1, InSnap(d.id)), MaySell(d, trader));
            o << b << Narrow(hudinfo::EquipName(d.arch)) << "\"\n";
        }
        return o.str();
    }
    std::string a, n;
    in >> a >> n;
    const u32 arg = static_cast<u32>(strtoul(a.c_str(), nullptr, 0));
    const int count = n.empty() ? 1 : atoi(n.c_str());
    if (what == "may")
    {
        const u32 arch = C().good2arch(arg);
        const May m = MayBuy(Market(), arg, trader ? 4 : hk::Call<int(__cdecl*)(u32)>(exe::DealerClassOf, arch), Standing(), Level());
        o << "data: reason=" << m.reason << " IDS " << IdsOf(m.reason) << " qty=" << m.qty;
        return o.str();
    }
    if (what == "maysell")
    {
        const std::vector<Desc> held = Held();
        const Desc* d = FindHeld(held, static_cast<u16>(arg));
        return d ? "data: maysell IDS " + std::to_string(MaySell(*d, trader)) : "dealprobe maysell: no such item";
    }
    if (what == "buy" || what == "sell")
    {
        if (w.dealer)
            return "dealprobe " + what + ": a dealer window is open: the direct route runs with none";
        return what == "buy" ? BuySaid(trader, arg, count) : SellSaid(trader, static_cast<u16>(arg), count);
    }
    return "dealprobe: state | snap | list | window | compare | may | maysell | buy | sell | hp | mount | unmount | winmount | final | items | "
           "jettison | invselect | fit | settled | buyprice | value | health | hull";
}
