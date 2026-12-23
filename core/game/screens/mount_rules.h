// FLvibed - MOUNT / UNMOUNT at a dealer and in the docked INVENTORY: the game's own rules, pure (audit 178_ U1). Read [dis] in
// InvMount 0x47F720 (the windows' toggle) and DealerHardpointFor 0x585F20 / 0x586B70 with its table 0x615240, run in game in
// audit 178_ U0 (docs\game\bases.md "Mount, jettison, the final stage"):
//   an item of dealer class 0 (weapons) or 2 (external equipment) is a hardpoint item; any other class takes the "holder"
//   branch (one of each equipment type mounted: the other one comes off: kHolder, done by core\game\dealers.cpp Mount);
//   mounting takes a FREE hardpoint only: a gun (gun, turret, torpedo types) the first free one in the ship viewer's list
//   (HpListRank, then the name without case), anything else the first free one in the ship's hp_type order; none: the
//   Neural Net says no_place_to_mount and nothing changes;
//   unmounting checks the hold: ftol(max(count, 1) x volume) against ftol(hold - occupied), unsigned, equal passes; else
//   insufficient_cargo_space and nothing changes;
//   mounting is a dock's (the window hides its toggles in space: inventory_model.h Mountable).
// No game include: tests\unit\mount_rules_test.cpp holds them.
#pragma once
#include "game/equip_rules.h"

#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace mountrules
{
// The game's HpAttachmentType of a hardpoint type name: Common.dll's name table ({name, value} pairs at RVA 0x18CA40 of HDE
// 0.7.1's Common.dll, read 17 Nov 2026); -1 a name it does not have.
inline int HpTypeValue(const std::string& type)
{
    static const struct
    {
        const char* name;
        int value;
    } kPlain[] = {{"hp_gun", 4}, {"hp_shield_generator", 5}, {"hp_fighter_shield_generator", 6}, {"hp_elite_shield_generator", 7},
                  {"hp_freighter_shield_generator", 8}, {"hp_thruster", 9}, {"hp_torpedo", 10}, {"hp_mine_dropper", 11},
                  {"hp_countermeasure_dropper", 12}, {"hp_turret", 13}, {"hp_cargo_pod", 14}, {"hp_torpedo_special_1", 36},
                  {"hp_torpedo_special_2", 35}};
    static const struct
    {
        const char* prefix;
        int base; // class N = base + N, N 1..10
    } kClassed[] = {{"hp_gun_special_", 14}, {"hp_turret_special_", 24}, {"hp_fighter_shield_special_", 36}, {"hp_elite_shield_special_", 46},
                    {"hp_freighter_shield_special_", 56}};
    for (const auto& k : kPlain)
        if (type == k.name)
            return k.value;
    for (const auto& k : kClassed)
    {
        const size_t n = strlen(k.prefix);
        if (type.compare(0, n, k.prefix) == 0 && type.size() > n)
        {
            const int c = atoi(type.c_str() + n);
            if (c >= 1 && c <= 10)
                return k.base + c;
        }
    }
    return -1;
}

// A hardpoint's place in the dealer window's hardpoint list (the ship viewer's +0x564, built by 0x586B70): the index in the
// table at 0x615240 (60 x {HpAttachmentType, IDS}) of the largest type value the hardpoint takes (0x586C46); 9999 none.
inline int HpListRank(const equiprules::Hp& h)
{
    static const int kOrder[60] = {15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 13, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 10, 36, 35, 11, 12, 37, 38, 39, 40,
                                   41, 42, 43, 44, 45, 46, 6,  47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 7,  57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 8,  9};
    int best = -1, at = 9999;
    for (int i = 0; i < 60; ++i)
        for (const std::string& t : h.types)
            if (HpTypeValue(t) == kOrder[i] && kOrder[i] > best)
                best = kOrder[i], at = i;
    return at;
}

// A gun for 0x585F20 (the Gun archetype's hp types: gun, turret and torpedo).
inline bool IsGunType(const std::string& type)
{
    const std::string t = equiprules::Lower(type);
    return t.rfind("hp_gun_special_", 0) == 0 || t.rfind("hp_turret_special_", 0) == 0 || t.rfind("hp_torpedo_special_", 0) == 0;
}

// The case-blind compare the game makes (DACOM stricmp), on ASCII names.
inline int NameCompare(const std::string& a, const std::string& b)
{
    const std::string x = equiprules::Lower(a), y = equiprules::Lower(b);
    return x < y ? -1 : (x > y ? 1 : 0);
}

// The hardpoint a mount takes (0x585F20 with any 0): `hps` the ship's hardpoints in its hp_type order, `used` the names of the
// mounted ones (any case). "" none.
inline std::string Pick(const std::string& itemType, const std::vector<equiprules::Hp>& hps, const std::vector<std::string>& used)
{
    if (itemType.empty())
        return "";
    const bool gun = IsGunType(itemType);
    std::string pick;
    int pickRank = 0;
    for (const equiprules::Hp& h : hps)
    {
        if (!equiprules::Accepts(h, itemType))
            continue;
        bool taken = false;
        for (const std::string& u : used)
            taken = taken || NameCompare(u, h.name) == 0;
        if (taken)
            continue;
        if (!gun)
            return h.name;
        const int r = HpListRank(h);
        if (pick.empty() || r < pickRank || (r == pickRank && NameCompare(h.name, pick) < 0))
            pick = h.name, pickRank = r;
    }
    return pick;
}

// The unmount's room check (0x47F8B3-0x47F8FA): the item's volume times its count (at least 1) against the hold left, each
// truncated to an int (ftol), compared unsigned; equal passes. A negative room is a huge unsigned one (the game's).
inline bool Room(int count, float volume, float hold, float occupied)
{
    const float need = static_cast<float>(count < 1 ? 1 : count) * volume;
    return static_cast<uint32_t>(static_cast<int32_t>(need)) <= static_cast<uint32_t>(static_cast<int32_t>(hold - occupied));
}

// How many units of `volume` the hold's `room` takes: the dealer window's own count, ftol(room / volume), truncated toward zero
// with nothing added (DealerBuyMost 0x4837A0, docs\game\bases.md "The refusals"; the free rounds' price 0x47F040 and delivery
// 0x47ED0A the same: bases.md "The price", "Buying"); reproduced to the unit by dealers.cpp MayBuy against the window on every
// row (research\experience\runs\dealers_probe\20261117_084121, all EQUAL). Under 0 where the room is (the caller clamps). A volume
// of 0 takes no room: INT_MAX, the caller's own limit stands (the game's: the stock). ONE count for the checkout (fit_plan.h),
// the page's basket (h2_dockbasket.h) and the dealers' reference route (dealers.cpp). Room() above is another check of the
// game's, the unmount's: the need and the room each truncated, not their quotient.
inline int Units(float room, float volume)
{
    if (!(volume > 0))
        return INT_MAX;
    const float n = room / volume;
    if (!(n == n)) // (a room not read: none)
        return 0;
    return n >= static_cast<float>(INT_MAX) ? INT_MAX : n <= static_cast<float>(INT_MIN) ? INT_MIN : static_cast<int>(n);
}
// The hold left, as the unmount's check counts it (Room above: ftol(hold - occupied), bases.md "Mount, jettison" :429): the page's
// ROOM n where a thing comes down (h2_dockfill.h). Under 0 a hold over its size (the caller clamps); a hold not read: 0.
inline int HoldLeft(float hold, float occupied)
{
    const float n = hold - occupied;
    return !(n == n) ? 0 : n >= static_cast<float>(INT_MAX) ? INT_MAX : n <= static_cast<float>(INT_MIN) ? INT_MIN : static_cast<int>(n);
}

// A hardpoint item (InvMount's branch: dealer class 0 or 2).
inline bool HardpointItem(int dealerClass) { return dealerClass == 0 || dealerClass == 2; }

// What a press reads, at its moment.
struct Ask
{
    bool read = false;     // an item and the reads resolved
    bool docked = false;
    bool mounted = false;  // the item's state now
    bool unmount = false;  // the press asks to unmount (the window's own argument: its row's state)
    int dealerClass = -1;  // DealerClassOf(arch)
    std::string pick;      // Pick() for a mount
    bool room = false;     // Room() for an unmount
};

// The answers (0 = may go and changes the ship). kNoPlace and kNoRoom are the game's own answers: it speaks its Neural Net
// line and changes nothing; the others it makes silently (the page's press does nothing).
enum Refusal
{
    kMay = 0,
    kNotRead = 1,  // no item, or a read did not resolve
    kNotDocked,    // in space (the window shows no toggle)
    kSameState,    // the press asks for the state the item already has (a stale row)
    kHolder,       // a class without hardpoints: the window's own toggle (holder branch)
    kNoPlace,      // no free hardpoint takes it: no_place_to_mount
    kNoRoom,       // the hold cannot take it back: insufficient_cargo_space
};

// The game's checks in the game's order.
inline int May(const Ask& a)
{
    if (!a.read)
        return kNotRead;
    if (!a.docked)
        return kNotDocked;
    if (a.mounted != a.unmount)
        return kSameState;
    if (!HardpointItem(a.dealerClass))
        return kHolder;
    if (!a.unmount && a.pick.empty())
        return kNoPlace;
    if (a.unmount && !a.room)
        return kNoRoom;
    return kMay;
}

// A refusal the runner may make: the game makes it silently. kNoPlace / kNoRoom go on to the route (the game's line is
// part of its answer); kHolder too (the window's own toggle decides).
inline bool Silent(int refusal) { return refusal == kNotRead || refusal == kNotDocked || refusal == kSameState; }

// A mount the page answers itself (kMay: it mounts on a.pick; kNoPlace: it speaks no_place_to_mount) only when the window's own
// pick at the press (0x585F20; "" none) is the rule's: the same hardpoint, or none on both. Any difference goes to the window's
// own toggle: an item or hardpoint type the data rules do not know (a mod's) reads as no place here where the game would mount
// (audit 178_ U1 VERIFY). An unmount has no pick.
inline bool WindowDecides(const Ask& a, int refusal, const std::string& windowPick)
{
    if (a.unmount || (refusal != kMay && refusal != kNoPlace))
        return false;
    return NameCompare(windowPick, a.pick) != 0;
}
} // namespace mountrules
