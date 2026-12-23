// The dealers from the client's own data, with NO dealer window: what the commodity trader and the equipment dealer of the
// docked base list, charge, credit and refuse, and a purchase or a sale by the same calls, in the same order and with the
// same arguments as the window's handlers (NN_Dealer 0x4822A0 -> buy 0x47EAB0 / sell 0x47EEA0, read in Ghidra: audit 78a,
// the checks 78b). Proved against the open window line by line by the test verb `dealprobe` (dealers_probe.cpp), whose
// reads these were until plan_050 unit 13; HUD 2's docked pages (modules\hud\src\h2_dockfill.h) read them too.
// On a server too: every read is the client's own there, every call the window's own request. That is read from the code and has
// NOT been run against a server yet (docs\game\bases.md "On a server"). Every read is guarded and fails closed (0, an empty
// list, -1).
#pragma once
#include "common.h"
#include "hook.h"

#include <string>
#include <utility>
#include <vector>

namespace dealers
{
// The longest a trade or a checkout waits for the server's answer, in wall time: 1-2 frames in single player, on a server its
// round trip. After it the list and the credits are shown as they then read, and nothing is ever sent again by itself
constexpr u32 kAnswerMs = 5000;
// Common.dll: the functions the dealer window imports (by export name: the same functions)
struct Common
{
    const u8*(__cdecl* findById)(u32) = nullptr;            // GoodList::find_by_id: GoodInfo (+0x4C equipment flag, +0x50 arch, +0x78 its picture's file, +0xB8 / +0xBC free ammo)
    u32(__cdecl* good2arch)(u32) = nullptr;
    u32(__cdecl* arch2good)(u32) = nullptr;
    const u8*(__cdecl* getEquip)(u32) = nullptr;            // Archetype::GetEquipment (+0x5C volume; vt +0x10 its type)
    const u8*(__cdecl* getShip)(u32) = nullptr;             // Archetype::GetShip (+0x100 hold, +0x140 / +0x144 nanobot / battery limits)
    bool(__cdecl* combinable)(u32) = nullptr;               // arch_is_combinable
    const int* maxAmmo = nullptr;                           // MAX_PLAYER_AMMO
    const u8*(__thiscall* matchingCargo)(const void*, u32, int, float) = nullptr; // EquipDescList::find_matching_cargo
    const u8*(__thiscall* findItem)(const void*, u16) = nullptr;                  // EquipDescList::find_equipment_item (const)
    float(__thiscall* occupied)(const void*) = nullptr;                           // EquipDescList::get_cargo_space_occupied
    u32(__cdecl* createId)(const char*) = nullptr;
    bool(__cdecl* singlePlayer)() = nullptr;
    void(__thiscall* cacheClear)(void*) = nullptr;            // CacheString::clear
    char*(__cdecl* stringAlloc)(const char*, bool) = nullptr; // StringAlloc
    bool ok = false;
};
const Common& C();
// every symbol and export the reads below need is there; false: nothing here may be asked
bool Ready();

// the dealer's class an archetype stands under (the window's filter; the game's own numbers)
enum GoodClass : int
{
    kWeapons = 0,
    kAmmunition,
    kExternal,
    kInternal,
    kCommodity,
    kNoClass // none of them
};
int ClassOf(u32 arch); // GoodClass
// an equipment's type (its vtable +0x10: 0xC engine, 0x11 launcher, 0x1F munition, ...), -1 none; its volume a unit
int EquipType(const u8* eq);
float Volume(u32 arch);
// may be thrown out: no mission cargo, and an equipment that may be loot (the game's JETTISON button, 0x47DDE7-0x47DE63)
struct Desc;
bool MayThrow(const Desc& d);

// ---- the client's stores
struct Desc // an EquipDesc: one item of the player's, mounted or in the hold
{
    u16 id = 0;
    u32 arch = 0;
    std::string hp;
    bool mounted = false;
    float health = 0;
    int count = 0;
    u8 mission = 0;
    uintptr_t at = 0; // the EquipDesc
};
Desc ReadDesc(uintptr_t d);
std::vector<Desc> ListItems(uintptr_t list); // an MSVCP60 list of EquipDesc
const void* ClientList();
std::vector<Desc> Held();
int HeldCargo(u32 arch); // the first stack of that archetype that is not mission cargo
u32 Cash();
u32 ShipArch();
const u8* ShipData();
float HoldCap();
float HoldUsed();
u32 Base();

// ---- the market (the client's: MarketOf on the docked base; the dealers' window lowers and raises its stock itself, nothing here does)
u32 Market();
uintptr_t Mgi(u32 market, u32 good); // the good's MarketGoodInfo: +0x14 level, +0x18 standing, +0x1C stock; 0: not traded here
int Stock(uintptr_t mgi);
// THE prices, each the game's own function's answer, never our arithmetic (docs\game\bases.md "The price"):
// Price: MarketGoodPrice 0x438060 (the base's price as the game reckons it, its factor and clamps; 0 not traded here); UnitPrice
// its int as the dealer's window takes it (ftol); BuyPrice: DealerPrice 0x47F040, what the dealer charges for one, a launcher
// with its free ammunition. DealerPrice reads a window: it is handed a stand-in of the player's NN_Inventory with what it reads
// there (+0x35C 0: the player's own; +0x348 the ship; +0x34C the client's list, the window's copy of it), so it prices with no
// window open. kPriceUnknown where the game's function cannot be called (a symbol missing, no ship, not docked): the page shows
// "?" and the checkout refuses it, never a figure of ours (logged once)
constexpr int kPriceUnknown = -2;
float Price(u32 market, u32 good);
int UnitPrice(u32 market, u32 good);
int BuyPrice(u32 market, u32 good);
std::vector<std::pair<u32, uintptr_t>> MarketGoods(u32 market); // in its map order (ascending good id)

// ---- the "may I"
enum Refusal : int // the game's own numbers (IdsOf: the window's own line)
{
    kMayGo = 0,
    kNoRoom = 1,
    kNoCredits = 2,
    kNoShip = 3,
    kNoLevel = 5,
    kNoStanding = 6,
    kNoHardpoint = 7,     // no hardpoint takes it
    kNoFreeHardpoint = 8, // none of them free
    kNanobotsFull = 9,
    kBatteriesFull = 10,
    kAmmunitionFull = 11,
    kNoPrice = 12 // ours, not the game's: its price function could not be asked (BuyPrice kPriceUnknown); no text id
};
struct May
{
    int qty = 0;         // as many as may go
    int reason = kMayGo; // Refusal
};
int IdsOf(int reason);
bool LevelTested(hk::Sym& gate); // the running game tests the level at this check (levelgate.h)
// What the dealer asks that the player does not have, in a row's words ("NEEDS LEVEL 9"; "" nothing missing, or not known): the
// base's market line (gamedata::Need) against the player's level and standing with the base's owners; the level only while the
// running game tests it at `gate`. `yours`, when asked: the player's own value in the need's units ("YOU: REP 5%", issue 56).
std::wstring NeedWord(u32 arch, hk::Sym& gate, std::wstring* yours = nullptr);
inline std::wstring NeedLevel(int level) { return L"NEEDS LEVEL " + std::to_wstring(level); } // ... its words for a level, every dealer's
// the mounted guns' damage a second, together
struct Fire
{
    int guns = 0;
    float hull = 0, shield = 0, energy = 0;
};
Fire MountedFire();
int Level();
float Standing();
// `filter`: the dealer's class (GoodClass)
May MayBuy(u32 market, u32 good, int filter, float standing, int level);
// MayBuy's parts that hang on neither the money, the hold's room nor a free hardpoint (the basket weighs those over all its
// picks, sales first: modules\hud\src\h2_dockbasket.h), by the same code: how many the stock and the ship's own limits let go
// (nanobots', batteries' and ammunition's, less the held stack), and a refusal whatever the basket: kNoShip, kNoLevel,
// kNoStanding, kNoHardpoint (no hardpoint of the ship takes it); kMayGo none
struct Limit
{
    int most = 0;
    int reason = kMayGo;
};
Limit LimitOf(u32 market, u32 good, int filter, float standing, int level);
// a sale's credit in its parts, as Credit reckons it: int(unit x count), or used int(unit x (health x count)); unit 0: no price
struct Rate
{
    float unit = 0, health = 1;
    bool used = false;
};
Rate RateOf(u32 market, const Desc& d, bool used);
int MaySell(const Desc& d, bool trader); // 0 may, -1 not this dealer's, else the refusal's text id
// the visit's snapshot, as the window takes it when it opens: an item held then sells used
void TakeSnap();
size_t SnapSize();
bool InSnap(u16 id);
int Credit(u32 market, const Desc& d, int count, bool used);

// ---- the dealer's rows, in the window's order
struct Row
{
    u32 good = 0, arch = 0;
    int cls = kCommodity; // DealerClassOf: the filter it stands under
    std::wstring name;
    int stock = 0, price = 0, avail = 1;
    float level = 0, rep = 0;
};
std::vector<Row> Rows(bool trader, int filter, float standing, int level);

// ---- the purchase, the sale, the mount: refused before anything is sent where the window would refuse. The server answers a
// purchase one or two frames later (the client's list and cash do not move at the call)
struct Trade
{
    const char* no = nullptr; // why nothing was sent (null: sent)
    int reason = 0, ids = 0;  // the dealer's own refusal: May::reason, its text id
    u32 base = 0, good = 0, arch = 0;
    int count = 0, credits = 0; // what went, what it cost or brought
    bool used = false, removed = false;
    std::string hp;         // a purchase put on this hardpoint
    bool mounted = false;   // a purchase that went in mounted
    int rounds = 0;         // a launcher's free rounds delivered
};
// Buy and Sell (and the launcher's FreeRounds behind Buy) are the one-thing route as the game's own window takes it, kept as the
// reference the probe holds the checkout against (dealers_probe.cpp `dealprobe buy | sell`): no page calls them. The pages' purchases
// and sales go through the one checkout (core\game\screens\fit_direct.h), which sends with the same pieces (SendPurchase, SendSale,
// SendRounds). Its prices are the game's (UnitPrice, and fit_direct.cpp holds a launcher's against BuyPrice); its hold rules and
// what a cart's launchers leave each other (fit_plan.h Make) are a second copy of MayBuy's: docs\STOPGAPS.md
Trade Buy(bool trader, u32 good, int count);
Trade Sell(bool trader, u16 id, int count);
// a purchase of one goes on mounted, the one of its type (0x47EAB0: an internal item, not nanobots or batteries, none of its
// equipment type mounted); else it goes to the hold
bool GoesOnAlone(u32 arch);
// the hardpoint a purchase or a mount takes now (0x585F20's rule on the ship's data, mount_rules.h Pick); "" none free
std::string HardpointFor(u32 arch);
struct Change
{
    int refusal = 0; // mountrules::Refusal, 0 sent; kNoPlace and kNoRoom: the game's own line was spoken
    std::string hp;  // the hardpoint it went on
};
// as the equipment dealer's window does it: a hardpoint item on or off its hardpoint; of the classes without one, one of each
// type mounted: the others of that type come off first
Change Mount(u16 id, bool on);
// the ship standing in the room: the model of what leaves the hardpoint `hp` off it (the game's calls show a thing where it goes and leave
// its model where it was); no ship in the room: nothing
void TakeOffModel(u32 arch, u16 id, const std::string& hp);
// `count` of a thing in the hold out into space: the inventory's JETTISON as its panel sends it (0x47AA3D; jettison_rules.h), with no
// window. False: nothing was sent, `why` says the reason. The player's list changes by the server's answer, a frame of the world or more later
bool Jettison(u16 id, int count, std::string& why);
// Mount's and Buy's own pieces, for a checkout that names its hardpoints (core\game\screens\fit_direct.cpp, which checks first):
// nothing here asks whether it may
bool HardReady();  // every symbol they call is there
void Line(u32 id); // a Neural Net line
struct Name        // a CacheString: one pointer to a name the game's own table holds
{
    char* value;
    explicit Name(const std::string& s);
    ~Name();
    Name(const Name&) = delete;
    Name& operator=(const Name&) = delete;
};
bool JoinsGroups(u32 arch); // a gun (type 0x11) whose munition's +0x78 is 0 joins the weapon groups (InvMount and the buy, the same test)
void JoinGroup(int group, const char* hp); // (nothing where the group does not stand)
void LeaveGroups(const char* hp);          // every group
void Modify(const Desc& d, const std::string& hp, bool on); // ModifyItem: the server, then the client's list at once
void Move(u32 good, int n);                // the base has `n` more of a good this visit (Offer)
// The calls of one purchase, one sale and a launcher's free rounds, shared by Buy / Sell and the checkout (fit_direct.cpp), so
// neither restates the other; the money is each caller's own (Buy: DealerPrice x count; the checkout: its whole list's).
// A purchase: GFGoodBuy, then ReqAddItem onto `hp` (named), mounted in the bay (`alone`) or into the hold; the base's count
void SendPurchase(u32 base, u32 good, u32 arch, int count, const std::string& hp, bool alone);
// A sale: ReqRemoveItem (the client's list at once), GFGoodSell, ReqChangeCash(+credits); the base's count. False: the client's
// list had no such item any more, nothing else was sent
bool SendSale(u32 base, u16 id, u32 good, int count, int credits);
// A launcher's free rounds (0x47ED0A-0x47EE48): `bought` of them by GFGoodBuy (the base's count), `given` into the hold
void SendRounds(u32 base, u32 ammoArch, int bought, int given);
// What was bought and sold here this visit: the game's window writes it to the market's own count, which alone ends a counted
// stock, and lists a thing the base does not stock but was sold; counted here instead, for what reads the market through these
int Offer(u32 market, u32 good); // the market's stock, less what was bought here, with what was sold
void Visit();                    // once a frame while a page may stand: another base, none, or a save loaded ends the count

// Common.dll's own list<EquipDesc> / list<CollisionGroupDesc> copy and destruction (exports; the ship dealer's purchase copies the
// player's list by the game's import of the first, 0x483BAF -> [0x5C6190]; the repair window's DoRepair 0x4B40D0 both); resolved
// once, all or none. A list object of the game's STL is 16 bytes (allocator, head, size)
struct ListFns
{
    using Copy = void(__thiscall*)(void* self, const void* from);
    using Free = void(__thiscall*)(void* self);
    Copy equipCopy = nullptr, groupsCopy = nullptr;
    Free equipFree = nullptr, groupsFree = nullptr;
    bool ok = false;
};
const ListFns& Lists();

// The repair window's list and its REPAIR, with no window (HUD 2's repair page): a copy of NN_Repair::PopulateList 0x4B39B0's
// rule and DoRepair 0x4B40D0's sends, every call the game's own (docs\game\bases.md "Repair"). A row: the hull (kind 0), a
// collision group (1, its id), an item (2, its EquipDesc id); its name's text id, its health, its price
struct Mend
{
    int kind = 0;
    u16 id = 0;
    u32 ids = 0;
    float health = 1;
    int cost = 0;
    // the rule's inputs as read (core\game\mend_rule.h; the probe says them, the unit check's fixtures hold them): the hull's or the
    // group's hit points, or the item's price; the base's scale, or the item's share; the item's count
    float basis = 0, scale = 0;
    int count = 1;
};
bool MendReady(); // every symbol and export the two need
std::vector<Mend> Mends();
// DoRepair's sends for the ticked rows: nothing when their total is over the credits (the window's own test: its OK does nothing
// then); else ReqChangeCash(-total), ReqHullStatus(1) for the hull, the groups' and the items' lists each sent once with the
// ticked ones' health 1. The total sent, -1 nothing sent
int Repair(const std::vector<Mend>& ticked);
} // namespace dealers
