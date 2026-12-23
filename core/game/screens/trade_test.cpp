// TEST ONLY: the trade window in a world with one player (trade_screen.h Command, the debug verb `trade`). The window is opened and the other
// player's side played through the client's own entries, the ones a server calls (IClientImpl), with a ship of the world as the partner. What the
// window says to the server is written down instead of sent: a single player server has no second player to trade with and ends the trade at once.
#include "trade_screen.h"

#include "flexe.h"
#include "game/fl.h"
#include "game/iserver.h"
#include "game/space.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"
#include "ui/winplates.h"

#include <cstring>
#include <iterator>
#include <sstream>

namespace tradescreen
{
using namespace winplates;

namespace
{
// IClientImpl's slots, each stdcall: (client, ship, ...)
constexpr u32 kInitiate = 0x194, kTerminate = 0x198, kAccept = 0x19C, kMoney = 0x1A0, kAdd = 0x1A4, kDel = 0x1A8;

// ---- the server's table with the five calls of a trade written down
constexpr int kSlots = 98; // (RemoteServer.dll's, the longer one: iserver.h)
void* g_table[kSlots];
void** g_was = nullptr; // its own table while ours stands in it, else null
u32 g_at = 0;           // ... the server it was taken from
std::string g_said;

void Said(const std::string& what) { g_said += (g_said.empty() ? "" : ", ") + what; }
std::string ItemSaid(const char* what, u32 at)
{
    u16 id = 0;
    u32 arch = 0, count = 0;
    RBytes(at + 2, &id, 2), R32(at + 4, arch), R32(at + 0x14, count);
    std::ostringstream o;
    o << what << " id=" << id << " arch=" << arch << " count=" << static_cast<int>(count);
    return o.str();
}
void __fastcall SaidTerminate(void*, void*, u32, int reason) { Said("TerminateTrade " + std::to_string(reason)); }
void __fastcall SaidAccept(void*, void*, u32, u32 yes) { Said("AcceptTrade " + std::to_string(yes & 0xFF)); }
void __fastcall SaidMoney(void*, void*, u32, u32 money) { Said("SetTradeMoney " + std::to_string(money)); }
void __fastcall SaidAdd(void*, void*, u32, u32 item) { Said(ItemSaid("AddTradeEquip", item)); }
void __fastcall SaidDel(void*, void*, u32, u32 item) { Said(ItemSaid("DelTradeEquip", item)); }

u32 Server()
{
    u32 server = 0;
    return exe::ServerIface.ok() && R32(exe::ServerIface.get(), server) ? server : 0;
}
// Our table stands in the server that is there now. (Another object, the same address too, came with a table of its own)
bool IsDeaf()
{
    u32 vt = 0;
    const u32 server = Server();
    return g_was && server && server == g_at && R32(server, vt) && vt == reinterpret_cast<u32>(g_table);
}
bool Deaf(bool on)
{
    const u32 server = Server();
    if (!IsDeaf())
        g_was = nullptr, g_at = 0;
    if (!server || on == (g_was != nullptr))
        return server != 0;
    void**& vt = *reinterpret_cast<void***>(server);
    if (on)
    {
        g_at = server;
        memcpy(g_table, vt, sizeof g_table);
        g_table[iserver::kTerminateTrade / 4] = reinterpret_cast<void*>(SaidTerminate), g_table[iserver::kAcceptTrade / 4] = reinterpret_cast<void*>(SaidAccept);
        g_table[iserver::kSetTradeMoney / 4] = reinterpret_cast<void*>(SaidMoney), g_table[iserver::kAddTradeEquip / 4] = reinterpret_cast<void*>(SaidAdd);
        g_table[iserver::kDelTradeEquip / 4] = reinterpret_cast<void*>(SaidDel);
        g_was = vt, vt = g_table;
    }
    else
        vt = g_was, g_was = nullptr, g_at = 0;
    return true;
}

// ---- the client's own entries
bool Told(u32 slot, u32 ship, u32 arg, int args)
{
    const u32 fn = exe::VtClientImpl.ok() ? Mem<u32>(exe::VtClientImpl.get() + slot) : 0, client = exe::OwnClientId.ok() ? Mem<u32>(exe::OwnClientId.get()) : 0;
    if (!fn)
        return false;
    __try
    {
        if (args == 2)
            reinterpret_cast<void(__stdcall*)(u32, u32)>(fn)(client, ship);
        else
            reinterpret_cast<void(__stdcall*)(u32, u32, u32)>(fn)(client, ship, arg);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
struct Equip // EquipDesc (game\dealers.h Desc), with no hardpoint and not mounted
{
    u16 mark = 0, id = 0;
    u32 arch = 0, hardpoint = 0, mounted = 0;
    float health = 1;
    int count = 1;
    u32 mission = 0, rest[2] = {};
};

std::string Say()
{
    Model m;
    std::ostringstream o;
    if (!Read(m))
        return Open() ? "trade: open, not readable" : "trade: none open";
    static const char* const kNames[] = {"theirs", "mine", "cargo"};
    o << "trade: accepted=" << m.accepted << " they=" << m.theyAccepted << " closing=" << m.closing << " used=" << m.used << " their=" << m.theirUsed << "/" << m.theirHold
      << " names=" << !m.name.empty() << !m.partner.empty();
    if (m.asks)
        o << " ASKS " << kNames[m.from] << " id=" << m.of.id << " arch=" << m.of.arch << " " << m.least << ".." << m.most << " value=" << m.value;
    for (int s = 0; s < kSides; ++s)
    {
        o << "\n  " << kNames[s] << ":";
        for (const Item& e : m.items[s])
            o << " [" << e.id << " " << e.arch << " x" << e.count << " " << e.health << "]";
    }
    return o.str();
}
} // namespace

void TestStep()
{
    if (g_was && (!IsDeaf() || !space::PlayerShipId())) // (the world has ended, the player died or docked)
    {
        Deaf(false);
        Log("trade test: the server has its own table again");
    }
}

// trade [state] | open [<ship id>, else the target] | them add <arch> <count> [<id>] | them del <id> <count> | them money <n> | them accept [0] | done (the server's word that the
// trade is over) | pick <cargo|mine> <index> | amount <n> | cancel | accept | close | deaf [on|off] | blind <n> (the page's next n reads fail) | said
std::string Command(std::istream& in)
{
    if (!TestSwitch() || space::Multiplayer())
        return "trade: the test switch, in single player only";
    std::string what;
    in >> what;
    if (what == "blind")
    {
        int n = 0;
        return (in >> n, Blind(n)), "trade: blind for " + std::to_string(n);
    }
    struct Sees // (the verb's own reads are none of the failed ones)
    {
        int left = Blind(0);
        ~Sees() { Blind(left); }
    } sees;
    Model m;
    const bool open = Read(m);
    if (what == "open")
    {
        u32 ship = 0;
        if (!(in >> ship)) // (the player's target)
            ship = fl::TargetId();
        if (open || !ship || !exe::FindObject.ok() || !hk::Call<void*(__cdecl*)(u32, u32)>(exe::FindObject, ship, 1))
            return "trade: no such ship here, or one is open";
        Deaf(true);
        return Told(kInitiate, ship, 0, 2) ? Say() : "trade: the window could not be opened";
    }
    if (what == "deaf")
    {
        if (in >> what)
            Deaf(what == "on");
        return std::string("trade: deaf=") + (IsDeaf() ? "1" : "0") + (Server() ? "" : ", no server");
    }
    if (what == "said")
    {
        std::string s;
        std::swap(s, g_said);
        return "trade said: " + (s.empty() ? std::string("nothing") : s);
    }
    if (!open || what.empty() || what == "state")
        return Say();
    if (what == "done")
    {
        const bool ok = Told(kTerminate, 0, 0, 2);
        return Deaf(false), ok ? "trade: over" : "trade: not done";
    }
    bool did = false;
    if (what == "them")
    {
        std::string act;
        Equip e;
        u32 n = 0;
        in >> act;
        if (act == "add")
        {
            static u16 next = 40000;
            in >> e.arch >> e.count;
            if (!(in >> n))
                n = next++;
            e.id = static_cast<u16>(n);
            // (in the hold, by the game's own name for it: a thing that is not takes no room, EquipDesc::get_cargo_space_occupied)
            if (const HMODULE common = GetModuleHandleA("common.dll"))
                (void)R32(reinterpret_cast<u32>(GetProcAddress(common, "?CARGO_BAY_HP_NAME@EquipDesc@@2UCacheString@@B")), e.hardpoint);
            did = e.arch && e.count > 0 && Told(kAdd, m.ship, reinterpret_cast<u32>(&e), 3);
        }
        else if (act == "del")
        {
            in >> n >> e.count, e.id = static_cast<u16>(n);
            did = Told(kDel, m.ship, reinterpret_cast<u32>(&e), 3);
        }
        else if (act == "money")
            did = (in >> n) && Told(kMoney, m.ship, n, 3);
        else if (act == "accept")
            did = (in >> n, Told(kAccept, m.ship, in.fail() || n ? 1u : 0u, 3));
    }
    else if (what == "pick")
    {
        std::string side;
        size_t i = 0;
        in >> side >> i;
        const Side s = side == "mine" ? kMine : kCargo;
        const Picked p = i < m.items[s].size() ? Pick(s, m.items[s][i]) : Picked::No;
        return std::string("trade pick: ") + (p == Picked::Asks ? "asks" : p == Picked::Full ? "full" : "no") + "\n" + Say();
    }
    else if (what == "amount")
    {
        int n = 0;
        did = (in >> n) && Amount(n);
    }
    else if (what == "cancel")
        did = AmountCancel();
    else if (what == "accept")
        did = Accept();
    else if (what == "close")
        did = Close();
    return std::string("trade ") + what + ": " + (did ? "done" : "not done") + "\n" + Say();
}
} // namespace tradescreen
