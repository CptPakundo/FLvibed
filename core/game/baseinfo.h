// FLvibed - what Extended HUD 2's docked overlay (modules\hud\src\uistrip.*, docs\design\hud2_skin.md 4) reads from
// the game: the base, room, system, credits, cargo and ship for the context strip; a pending dealer purchase; the price
// marks' verdicts; the equipment compare; the ship dealer's selection and refusal; a room character's name card; the
// job board's type word. Every value is the game's own (its UI objects' fields pinned by signed code sites in
// core\flexe.h "Extended HUD 2 readers", server.dll / Common.dll exports, the game's data) and fails closed: unknown =
// -1 / "" / false, never guessed. Cheap: names cached by id; the callers refresh at most 10 Hz. Facts:
// docs\game\windows.md "Extended HUD 2 readers". Compiled into each module part that uses it (core\game).
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace baseinfo
{
// ---- the context strip
// Docked on a base (Freelancer.exe's player base id is set).
bool Docked();
// The base's display name ("Planet Manhattan"), "" unknown.
std::wstring BaseName();
std::wstring BaseNameOf(u32 base); // ... of any base by its id; "" for 0 or unknown
// The room as a word from its nickname ("Li01_01_ShipDealer" -> "SHIP DEALER"), "" unknown.
std::wstring RoomName();
std::string RoomKey(); // the room's nickname less the base's (Bar, Trader, ShipDealer): what a room button's hotspot label says
// The player's system ("New York"), "" unknown.
std::wstring SystemName();
// The player ship's archetype name ("Starflier"), "" unknown.
std::wstring ShipName();
// The player ship's archetype id (the client's copy), 0 unknown.
u32 ShipArch();
// The player's standing with a reputation group by nickname, false unknown.
bool Standing(const char* group, float& out);
// Credits, -1 unknown.
long long Credits();
// The player's level (pub::Player::GetRank), -1 unknown (multiplayer).
int PlayerLevel();
// The hold: used and capacity (volume units), false unknown.
bool Cargo(int& used, int& capacity);
// Debug `docked`: each reader's client-side source against the in-process server's (base name, ship, hold, prices of the
// held goods) - the client copies are read first in both modes (multiplayer has only them).
std::string CompareSources();

// ---- the visible controls (one walk of the game's control list; the caller refreshes it at most 10 Hz)
struct Ctl
{
    u32 ctl = 0, vt = 0;
    char name[33] = {};
};
void Refresh();
const std::vector<Ctl>& Visible();
// The n-th (1-based) visible control of that name in the list's order, 0 none.
u32 Find(const char* name, int nth = 1);

// ---- dealers (commodity / equipment: NN_Dealer + NN_Inventory)
// A purchase the game would make now: a dealer row selected and the transfer panel's buy button shown (the game shows it
// only when the good can be bought: it fits, it is affordable, it is stocked). qty = the slider's position (1 without one).
struct Transfer
{
    u32 good = 0;
    int qty = 0;
    float unitPrice = -1; // the base's price (pub::Market::GetPrice), -1 unknown
    float volume = -1;    // per unit (Archetype::Equipment volume), -1 unknown
    int side = 0;         // the dealer's kind: 1 commodity trader, 3 equipment dealer
};
bool PendingPurchase(Transfer& out);
// The game's verdict on a price mark control (ItemGoodDeal0N): its hint IDS as the dealer set it.
enum Deal
{
    DealUnknown = 0,
    DealGood,  // buying: the dealer's low price (green square); selling: a high offer (green circle)
    DealFair,  // yellow
    DealHigh,  // buying: a high price (red square)
    DealLow,   // selling: a low offer (red circle)
};
Deal DealOf(u32 markCtl);
// A good's price at this base (pub::Market::GetPrice), -1 unknown; the verdict the game's marks would give, on the dealer's list or the player's
// (0x47CEFF), and what it is measured against: the good's own low price (that or less) and high price (that or more), goods.ini's
// *_buy_price (the dealer's list) / *_sell_price (the player's) x its price, as GoodInfo +0x5C..+0x68 holds them.
struct DealBounds
{
    float low = -1, high = -1;
};
bool DealBoundsOf(u32 arch, bool playerSide, DealBounds& out); // false: no such good
float PriceHere(u32 good);
Deal DealFor(u32 arch, bool playerSide);
// A good's volume per unit, -1 unknown; its base price (GoodInfo), -1 unknown.
float VolumeOf(u32 arch);
float BasePrice(u32 arch);
// Where a good is bought and sold, at every base the player knows: the rows of the game's trade route window (NN_CommodityByBase's
// BuildCommodityByBaseRows 0x46F6D0, docs\game\bases.md) by the same rule, with no window open: every base of the universe the window lists
// (exe::BaseListed) and the player's visits know (bit 4 of its space object's, or its own), the price there (the base's market's, else the
// good's own) and whether the base sells it. KnowsMarkets: the rule can be asked here (its exports and symbols were found).
struct KnownMarket
{
    u32 base = 0;
    std::wstring name, system;
    long long price = 0;
    bool sells = false;
};
bool KnowsMarkets();
bool KnownMarkets(u32 arch, u32 good, std::vector<KnownMarket>& out); // false: the bases were not read (never the same as none known)
void TestKnownFault();                                                // TEST ONLY `hud2 core dock fault prices`: the next walk meets a bad read, as a real one
// The file of a good's picture, a one-texture model under DATA\ (goods.ini item_icon: GoodInfo +0x78; the game's own string), null none.
const char* IconFile(u32 arch);
// A gun's numbers from its archetype: damage per shot (hull, munition + explosion), shots per second, range (m).
struct Gun
{
    u32 arch = 0;
    std::wstring name;
    float damage = -1, rate = -1, range = -1;
    // per second, as the compare line shows them (critique 3, 6: per shot misled - DAMAGE +500 % for a slower gun with
    // +43 % hull DPS): hull damage x rate; shield damage x rate = (hull x HULL_DAMAGE_FACTOR + energy_damage) x rate
    // (docs\game "Shield damage per hit"; weapon_equip.ini / constants.ini); energy = power_usage x rate;
    // speed = muzzle velocity (m/s). -1 unknown.
    float hullDps = -1, shieldDps = -1, energyPs = -1, speed = -1;
    std::vector<u32> hpTypes; // the hardpoint types it mounts on (hp_gun_type)
    bool homing = false;      // a missile launcher (its munition seeks)
};
bool GunOf(u32 arch, Gun& out);
// The material files a ship's or a thing's model is drawn with (its ini's material_library lines, as written there). Its model file
// names materials these files hold: where the game has none of its kind in sight they are not loaded, and the model draws nothing
std::vector<std::string> MaterialFiles(u32 arch, bool ship);
float HullToShield(); // what a shield takes of a hit's hull damage (constants.ini [ShieldEquipConsts] HULL_DAMAGE_FACTOR)
// The equipment dealer's selected gun and the mounted gun it would compete with (a mounted gun sharing a hardpoint
// type, else the first of the same kind). False when either is unknown / not a gun.
bool CompareSelected(Gun& selected, Gun& mounted);
// The player's equipment list as the server keeps it (mounted and cargo), readable docked.
struct Item
{
    u32 arch = 0;
    int count = 0;
    bool mounted = false;
    float health = -1; // 0 .. 1, -1 unknown (the client's list has it, the server's reader not)
    std::string hardpoint;
};
std::vector<Item> Equipment();

// ---- the ship dealer (NN_ShipTrader)
struct ShipOffer
{
    int selected = -1;     // 0.. the offered ship selected, -1 none
    int refusal = 0;       // the game's: 0 none, 1 level, 2 other (IDS 0x7001E), 3 credits
    int level = -1;        // the level it needs (refusal 1)
    long long price = -1;  // the offered ship's price
    long long budget = -1; // the credits, the current ship's hull and its equipment, as the game compares them
    long long credits = -1;
};
// What the base gives for the player's ship's hull, as the final stage takes it off the price (exe::ShipTradeIn, its damage counted);
// under 0: not read
long long HullTradeIn();
bool SelectedShip(ShipOffer& out);

// ---- room characters (the host's live list: room::SetCharacterSource's objects)
// The name card the game shows on hover: lines faction, [role,] name. (Where: the game's `ToolTip` control, whose
// position is the card's top-left corner - the caller reads it.)
struct Card
{
    std::wstring faction, role, name;
    int attitude = -2; // the player's standing with the faction: -1 hostile, 0 neutral, 1 friendly, -2 unknown
    std::string group; // that faction's nickname, lower case (initialworld.ini's first group of that name), "" unknown
};
bool CharacterCard(void* obj, Card& out);
bool CharacterHovered(void* obj);
// The player's own character: its record's kind (+0x154 the server's record, +0x1C in it) is 1, which the server gives his alone and the game's own
// loader tests (0x444290: 1 = the shared player body). Never told by a card with no faction: a story person's has none either (Jun'ko Zane in
// Manhattan's bar, 21 Dec 2026: named YOU, no TALK).
bool CharacterIsPlayer(void* obj);
// The player's conversation partner (+0x36C).
bool CharacterTalking(void* obj);
// The character's box on screen as the game keeps it for picking and its name card (pixels, top-left origin; +0x2F4 ->
// +0x10 int x, y, w, h): the pad walks the characters in screen order by it. False when unknown.
bool CharacterScreenRect(void* obj, float& x, float& y, float& w, float& h);

// ---- the job board / text helpers
// A control's hint text (its +0xCC IDS: the job board's type icon "Assassinate"), "" none.
std::wstring HintText(u32 ctl);
// An icon button's or a static image's picture: the model it wears now (its +0xD0), as a path under the install's folder ("DATA\..."), "" none or not read.
std::string ButtonPicture(u32 ctl);
// Whether the game turns this button about its upright axis under the pointer: its own flag (+0x332, set by property 0x36 = 1:
// docs\game\hud.md "The icon button"; NavBar::AddButton 0x43F8E0 sets it for a hotspot that leads to no room). False: no icon button, or not read.
bool ButtonTurns(u32 ctl);

// Debug: one line per reader (`uistrip data`), research dumps (`uistrip research <what>`).
std::string Status();
std::string Research(const std::string& what);
} // namespace baseinfo
