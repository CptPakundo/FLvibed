// core\game\screens\mount_rules.h (pure): MOUNT / UNMOUNT's checks and the hardpoint a mount takes (audit 178_ U1), on the
// three cases audit 178_ U0 ran in game (window = rule: HpWeapon01, HpWeapon05, HpWeapon02).
#include "test.h"

#include "game/screens/mount_rules.h"

using namespace mountrules;

namespace
{
equiprules::Hp H(const char* name, std::vector<std::string> types)
{
    equiprules::Hp h;
    h.name = name, h.types = std::move(types);
    return h;
}
std::vector<std::string> Gun(int top)
{
    std::vector<std::string> t;
    for (int c = 1; c <= top; ++c)
        t.push_back("hp_gun_special_" + std::to_string(c));
    return t;
}
Ask Ready(bool unmount)
{
    Ask a;
    a.read = a.docked = true;
    a.mounted = unmount, a.unmount = unmount;
    a.dealerClass = 0;
    a.pick = "hpweapon01", a.room = true;
    return a;
}
} // namespace

void Test_mount_rules()
{
    // how many units the hold takes: the window's ftol(room / volume), nothing added (bases.md "The refusals"): exactly full is
    // exactly the count, a sliver short is one fewer, a volume 0 takes no room, a negative room truncates toward 0
    CHECK(Units(10.0f, 2.0f) == 5 && Units(10.0f, 3.0f) == 3 && Units(2.0f, 1.0f) == 2 && Units(0.0f, 1.0f) == 0);
    CHECK(Units(9.999f, 2.0f) == 4 && Units(1.99999f, 1.0f) == 1);  // (the old page's +1e-4 said 5 and 2 here: the game says 4 and 1)
    CHECK(Units(5.0f, 0.0f) == INT_MAX && Units(5.0f, -1.0f) == INT_MAX);
    CHECK(Units(-0.5f, 1.0f) == 0 && Units(-3.0f, 2.0f) == -1);
    CHECK(Units(1e30f, 1e-30f) == INT_MAX);
    // (the unmount's own check stays another: need and room each truncated, so a 2.9 comes down into 2.5 of room (2 <= 2) where
    // the purchase's count of 2.9s in 2.5 is none)
    CHECK(Room(1, 2.9f, 2.5f, 0.0f) && Units(2.5f, 2.9f) == 0);
    // the hold left as the unmount counts it (the page's ROOM n): truncated, a hold over its size under 0
    CHECK(HoldLeft(20.0f, 18.00005f) == 1 && HoldLeft(20.0f, 20.0f) == 0 && HoldLeft(20.0f, 21.5f) == -1 && HoldLeft(20.0f, 0.0f) == 20);

    // the type values and the list rank (table 0x615240: gun 1..10 first, lowest class first)
    CHECK(HpTypeValue("hp_gun_special_1") == 15 && HpTypeValue("hp_gun_special_10") == 24);
    CHECK(HpTypeValue("hp_turret_special_3") == 27 && HpTypeValue("hp_torpedo_special_1") == 36 && HpTypeValue("hp_torpedo_special_2") == 35);
    CHECK(HpTypeValue("hp_thruster") == 9 && HpTypeValue("hp_nothing") == -1 && HpTypeValue("hp_gun_special_11") == -1);
    CHECK(HpListRank(H("a", Gun(2))) == 1 && HpListRank(H("a", Gun(3))) == 2 && HpListRank(H("a", {"hp_turret_special_1"})) == 11);
    CHECK(HpListRank(H("a", {"hp_thruster"})) == 59 && HpListRank(H("a", {"hp_cargo_pod"})) == 9999);
    CHECK(IsGunType("hp_gun_special_3") && IsGunType("HP_TURRET_SPECIAL_1") && IsGunType("hp_torpedo_special_2") && !IsGunType("hp_thruster"));

    // U0 case 1: ge_fighter (01 / 02 class 2, 03 class 3), 01 and 03 free: HpWeapon01 (data class-descending would say 03)
    const std::vector<equiprules::Hp> fighter = {H("hpweapon01", Gun(2)), H("hpweapon02", Gun(2)), H("hpweapon03", Gun(3))};
    CHECK(Pick("hp_gun_special_2", fighter, {"HpWeapon02"}) == "hpweapon01");
    // a class 3 gun fits only 03
    CHECK(Pick("hp_gun_special_3", fighter, {"hpweapon02"}) == "hpweapon03");
    CHECK(Pick("hp_gun_special_3", fighter, {"hpweapon03"}).empty());
    // U0 cases 2 and 3: bh_elite (01-04 class 6, 05 / 06 class 5): 01 + 05 free -> 05; 02 + 03 free -> 02
    std::vector<equiprules::Hp> elite;
    for (int i = 1; i <= 6; ++i)
        elite.push_back(H(("hpweapon0" + std::to_string(i)).c_str(), Gun(i <= 4 ? 6 : 5)));
    CHECK(Pick("hp_gun_special_5", elite, {"hpweapon02", "hpweapon03", "hpweapon04", "hpweapon06"}) == "hpweapon05");
    CHECK(Pick("hp_gun_special_5", elite, {"hpweapon01", "hpweapon04", "hpweapon05", "hpweapon06"}) == "hpweapon02");
    // ties by name, without case; the data order does not decide for a gun
    const std::vector<equiprules::Hp> tie = {H("HpWeapon02", Gun(1)), H("hpweapon01", Gun(1))};
    CHECK(Pick("hp_gun_special_1", tie, {}) == "hpweapon01");
    // not a gun: the first free one in the data's order
    const std::vector<equiprules::Hp> cms = {H("hpcm02", {"hp_countermeasure_dropper"}), H("hpcm01", {"hp_countermeasure_dropper"})};
    CHECK(Pick("hp_countermeasure_dropper", cms, {}) == "hpcm02");
    CHECK(Pick("hp_countermeasure_dropper", cms, {"HPCM02"}) == "hpcm01");
    CHECK(Pick("", cms, {}).empty() && Pick("hp_thruster", cms, {}).empty());

    // the room: ftol each side, unsigned, equal passes
    CHECK(Room(1, 1.0f, 10.0f, 9.0f));        // 1 <= 1
    CHECK(!Room(1, 1.0f, 10.0f, 9.5f));       // 1 > ftol(0.5) = 0
    CHECK(Room(0, 3.0f, 10.0f, 7.0f));        // the count at least 1
    CHECK(!Room(2, 3.0f, 10.0f, 5.0f));       // 6 > 5
    CHECK(Room(1, 2.9f, 10.0f, 8.0f));        // ftol(2.9) = 2 <= 2
    CHECK(Room(1, 50.0f, 10.0f, 12.0f));      // a negative room is a huge unsigned one (the game's)
    CHECK(Room(1, 0.0f, 0.0f, 0.0f));

    // the checks in the game's order
    CHECK(May(Ready(false)) == kMay && May(Ready(true)) == kMay);
    Ask a = Ready(false);
    a.read = false;
    CHECK(May(a) == kNotRead && Silent(kNotRead));
    a = Ready(false), a.docked = false;
    CHECK(May(a) == kNotDocked && Silent(kNotDocked));
    a = Ready(false), a.mounted = true;
    CHECK(May(a) == kSameState && Silent(kSameState));
    a = Ready(false), a.dealerClass = 3;
    CHECK(May(a) == kHolder && !Silent(kHolder));
    a = Ready(false), a.dealerClass = 2, a.pick.clear();
    CHECK(May(a) == kNoPlace && !Silent(kNoPlace));
    a = Ready(true), a.room = false;
    CHECK(May(a) == kNoRoom && !Silent(kNoRoom));
    a = Ready(true), a.pick.clear(); // an unmount needs no free hardpoint
    CHECK(May(a) == kMay);
    a = Ready(false), a.room = false; // a mount needs no room
    CHECK(May(a) == kMay);
    CHECK(HardpointItem(0) && HardpointItem(2) && !HardpointItem(1) && !HardpointItem(3) && !HardpointItem(4));

    // the window's own pick decides every mount the page would answer (audit 178_ U1 VERIFY): an item the data rules do not
    // know (a mod's hp type: no hardpoint lists it, or no Equip at all = empty type) reads as no place, but the game's
    // 0x585F20 finds a slot: the window's toggle, not the line
    a = Ready(false), a.pick = Pick("hp_mod_blaster", fighter, {});
    CHECK(a.pick.empty() && May(a) == kNoPlace);
    CHECK(WindowDecides(a, May(a), "HpWeapon01"));
    a = Ready(false), a.pick = Pick("", fighter, {});
    CHECK(May(a) == kNoPlace && WindowDecides(a, May(a), "hpweapon03"));
    // both none: the page speaks no_place_to_mount itself
    CHECK(!WindowDecides(a, May(a), ""));
    // a mount on the window's hardpoint (any case) is the page's; another hardpoint or none goes to the window
    a = Ready(false);
    CHECK(!WindowDecides(a, kMay, "HpWeapon01") && WindowDecides(a, kMay, "hpweapon03") && WindowDecides(a, kMay, ""));
    // an unmount and the holder branch never ask the window's pick
    CHECK(!WindowDecides(Ready(true), kMay, "hpweapon03"));
    a = Ready(false), a.dealerClass = 3;
    CHECK(!WindowDecides(a, May(a), "hpweapon03"));
}
