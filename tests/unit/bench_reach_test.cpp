// The made set's reach (U12c): every case of the bench's made set (tools\bench\madeset.h Cases, bench_record.ps1's 114)
// filled as `flbench made` fills it (madeset::FillFrame, with the case's settings and form), and each named gate of HUD 2's
// draw - a condition on the filled model or the frame's inputs that the draw opens on, cited file:line - must open in some
// case; each labelled KNOWN GAP (a gate the game's recordings open, research\experience\bench\record\ud_run1, that the made
// set cannot make yet) must open in none. Both ways fail: a reached gate lost, or a known gap now reached (then move its label:
// tools\build\coverage.ps1's and this list). The fill only, not the draw (coverage.ps1 measures the draw's regions).
// And Slow's prompts as the made set writes them (hud2_simfill.h SlowPrompts, the game's own list) pinned to the game's outputs: the pad's
// buttons as ud_run1 recorded them (1280x800 f1), and on the keyboard which command's key each prompt takes (a keymap with a
// key of its own per command: the real keys against the game are `flbench agree`'s), in Slow's order (before the fill).
// And what the recorder's session carries from case to case on its one frame state (madeset.h, U12d-3): Slow's filter word
// and the list mode over the recorder's order, the keyboard's keys from the game's start, the wake's signatures through the
// game's own Step.
#include "test.h"
#include "../../modules/hud/src/hud2_frame.h"
#include "../../tools/bench/kitlist.h"
#include "../../tools/bench/madeset.h"
#include "../../tools/bench/replay.h"

#include <memory>
#include <string>
#include <vector>

namespace
{
bool Has(const hud2::Prompt& p) { return !p.key.empty() || p.btn != glyphs::COUNT; } // (hud2_parts.cpp DrawPrompt: 0 wide when neither)
bool Btn(const hud2::Prompt& p, glyphs::Id b, bool hold = false) { return p.key.empty() && p.btn == b && p.hold == hold; }

struct Gate
{
    const char* name;
    const char* where;
    bool knownGap; // true: the recordings open it, the made set cannot: it must stay closed in every case
    bool (*open)(const hud2::FrameIn& in, const hud2::FrameState& st);
};
// clang-format off
const Gate kGates[] = {
    {"keyboard slot keys", "hud2_parts.cpp:1092", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return s.m.kbm && !s.m.slotBtn[0].key.empty(); }},
    {"pad clear-target on the card", "hud2_parts.cpp:775, 1323, 1364", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return !s.m.kbm && s.m.clearBtn.btn != glyphs::COUNT && !s.m.tBars; }},
    {"the list's TARGETS prompt", "hud2_click_draw.cpp:114-118", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return (s.m.nThreats > 0 || !s.m.kbm) && Has(s.m.threatsBtn); }},
    {"maneuver keys", "hud2_click_draw.cpp:36-41", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return s.m.kbm && Has(s.m.manBtn[0]); }},
    {"the card's CLEAR key", "hud2_click_draw.cpp:63-76", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return s.m.kbm && s.m.target && Has(s.m.clearBtn); }},
    {"weapon group keys", "hud2_parts.cpp:1115, 1183-1185", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return s.m.kbm && s.m.nGroups > 0 && Has(s.m.groupBtn[0]); }},
    {"fire prompt beside the groups", "hud2_parts.cpp:1134-1138", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return s.m.nGroups > 0 && Has(s.m.fireBtn); }},
    {"group 2's fire button (weapon_groups 2)", "hud2_simfill.h SlowPrompts", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return s.m.fireBtn2.btn != glyphs::COUNT; }},
    {"launch prompt", "hud2_parts.cpp:1209, 1248", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return Has(s.m.launchBtn) && (s.m.ammo >= 0 || !s.m.launcher.empty()); }},
    {"NeuroNet chip prompt", "hud2_parts.cpp:444-448", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return Has(s.m.neuro); }},
    {"calm hints (pad, no target)", "hud2_parts.cpp:857-879", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return !s.m.kbm && !s.m.target && Has(s.m.pickerBtn) && Has(s.m.wheelBtn); }},
    {"enemy cue", "hud2_frame.cpp:27-31 EnemyCue, hud2_parts.cpp:886-898", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return hud2::EnemyCue(s); }},
    {"ship name and class", "hud2_parts.cpp:936-942, 1342-1345", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return !s.m.shipName.empty() && !s.m.shipClass.empty(); }},
    {"the nav's standing line", "hud2_parts.cpp:540-543", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return !s.m.where.empty() && !s.m.fight; }},
    {"the subtitles' record read", "hud2_frame.cpp:204-205, 213", false,
     [](const hud2::FrameIn& in, const hud2::FrameState& s) { return in.subs.read && in.subs.rec.frame != s.subsWas; }},
    // (reached since U12d-prep: the list mode the game's session carries, madeset.h; the still sky's IMPORTANT list is empty)
    {"an empty contact list (NONE)", "hud2_click_draw.cpp:225-226", false,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return s.m.list && s.m.listTotal == 0; }},
    // KNOWN GAPS: Slow's live reads the debug states' fill does not write (the game's model carries them)
    {"the maneuver's run (Slow's live maneuver, man_run)", "hud2_click_draw.cpp:23", true,
     [](const hud2::FrameIn&, const hud2::FrameState& s) { return !s.m.ap && s.m.manRun >= 0 && s.m.manRun < 4; }},
};
// clang-format on

// The keyboard's keymap for the pin: a key of its own per command Slow's prompts read (VK letters: the name is the letter)
const char kKeymap[] = "[KeyCmd]\nnickname = USER_MANEUVER_FREE_FLIGHT\nkey = \"A\"\n[KeyCmd]\nnickname = USER_MANEUVER_GOTO\nkey = \"B\"\n"
                       "[KeyCmd]\nnickname = USER_MANEUVER_DOCK\nkey = \"C\"\n[KeyCmd]\nnickname = USER_MANEUVER_FORMATION\nkey = \"D\"\n"
                       "[KeyCmd]\nnickname = USER_CLEAR_TARGET\nkey = \"E\"\n[KeyCmd]\nnickname = USER_NEXT_ENEMY\nkey = \"F\"\n"
                       "[KeyCmd]\nnickname = USER_WEAPON_GROUP1\nkey = \"G\"\n[KeyCmd]\nnickname = USER_WEAPON_GROUP2\nkey = \"H\"\n"
                       "[KeyCmd]\nnickname = USER_WEAPON_GROUP3\nkey = \"I\"\n[KeyCmd]\nnickname = USER_REPAIR_HEALTH\nkey = \"J\"\n"
                       "[KeyCmd]\nnickname = USER_REPAIR_SHIELD\nkey = \"L\"\n[KeyCmd]\nnickname = USER_LAUNCH_COUNTERMEASURES\nkey = \"M\"\n"
                       "[KeyCmd]\nnickname = USER_LAUNCH_MINES\nkey = \"N\"\n[KeyCmd]\nnickname = USER_FIRE_WEAPONS\nkey = \"O\"\n"
                       "[KeyCmd]\nnickname = USER_LAUNCH_MISSILES\nkey = \"P\"\n[KeyCmd]\nnickname = USER_NAV_MAP\nkey = \"Q\"\n"
                       "[KeyCmd]\nnickname = USER_COLLECT_LOOT\nkey = \"R\"\n[KeyCmd]\nnickname = USER_CLOSEST_ENEMY\nkey = \"S\"\n"
                       "[KeyCmd]\nnickname = USER_CONTACT_LIST\nkey = \"T\"\n[KeyCmd]\nnickname = USER_LAUNCH_TORPEDOS\nkey = \"U\"\n";
} // namespace

void Test_bench_reach()
{
    using namespace madeset;
    kbmkeys::Keys keys;
    CHECK(kbmkeys::Parse(kKeymap, keys) && keys.commands == 20);
    auto in = std::make_unique<hud2::FrameIn>();
    auto draw = std::make_unique<hud2::DrawIn>();
    auto st = std::make_unique<hud2::FrameState>();
    std::vector<std::string> lines;
    std::string why;
    // a case filled as RunFrames fills its frames (madeset.cpp): the settings, the inputs, the debug state, StepStart's form
    // and preset (hud2_frame.cpp StepStart: m.kbm = !pad), then the fill. `session`: on the state the cases before left, as
    // the recorder's session runs them (the first: SessionStart's); else a fresh state
    auto fill = [&](const std::string& name, bool session = false, bool first = false) {
        Case k;
        if (!ParseCase(name, k))
            return false;
        hud2::PartsIn pp = benchsit::DefaultParts(800);
        if (!benchreplay::ApplySet(Settings(k, 1280, 800), 800.0f, pp, lines, why))
            return false;
        if (!session || first)
            *st = hud2::FrameState();
        MakeInputs(k, 1280, 800, pp, *in, *draw);
        if (first)
            SessionStart(keys, *in, *st);
        SimSwitch(*st, k.sim), LiveModel(st->m);
        st->m.kbm = !in->ctx.pad;
        benchreplay::DerivePreset(*in, st->m);
        FillFrame(k, keys, 3, 181, 1280, 800, *in, *st); // (frame 181: the subtitles' counter, the run's own)
        return true;
    };

    // ---- the reach: each gate over every case
    const std::vector<std::string> cases = Cases();
    CHECK(cases.size() == 114);
    std::vector<int> opened(sizeof(kGates) / sizeof(kGates[0]), 0);
    for (size_t i = 0; i < cases.size(); ++i) // (the recorder's session: each case on what the one before left)
    {
        CHECK(fill(cases[i], true, i == 0));
        for (size_t g = 0; g < opened.size(); ++g)
            opened[g] += kGates[g].open(*in, *st);
    }
    for (size_t g = 0; g < opened.size(); ++g)
    {
        const bool ok = kGates[g].knownGap ? opened[g] == 0 : opened[g] > 0;
        CHECK(ok);
        if (!ok)
            fprintf(stderr, "bench_reach: %s (%s): %s in %d of %zu cases\n", kGates[g].name, kGates[g].where,
                    kGates[g].knownGap ? "a KNOWN GAP now reached - move its label" : "a gate the made set no longer reaches", opened[g],
                    cases.size());
    }

    // ---- Slow's prompts pinned: the pad's buttons as ud_run1 recorded them (frame_state.m, 1280x800 f1)
    const hud2::Model& m = st->m;
    using G = glyphs::Id;
    for (const char* name : {"pad_combat", "pad_ap_groups2", "pad_alertlist"})
    {
        CHECK(fill(name));
        const bool groups2 = std::string(name) == "pad_ap_groups2";
        CHECK(Btn(m.threatsBtn, G::LB) && Btn(m.nextBtn, G::R3) && Btn(m.nearestBtn, G::R3));
        CHECK(Btn(m.slotBtn[0], G::DU) && Btn(m.slotBtn[1], G::DD) && Btn(m.slotBtn[2], G::DL) && Btn(m.slotBtn[3], G::DR));
        CHECK(Btn(m.fireBtn, G::RT) && Btn(m.fireBtn2, groups2 ? G::LT : G::COUNT) && Btn(m.launchBtn, G::RB));
        CHECK(Btn(m.torpedoBtn, G::RB, true) && Btn(m.neuro, G::VIEW) && Btn(m.tractorBtn, G::X));
        CHECK(Btn(m.pickerBtn, G::LB) && Btn(m.wheelBtn, G::LB, true) && Btn(m.clearBtn, G::R3));
        // (the pad form leaves the keyboard's keys as they were: a fresh model's none)
        CHECK(m.manBtn[0].key.empty() && m.nextEnemyBtn.key.empty() && m.groupBtn[0].key.empty());
    }
    CHECK(m.kbm); // (alertlist's fill set the keyboard form after Slow made the pad's prompts)

    // ---- on the keyboard: which command's key each prompt takes (hud2_simfill.h KeyCmdOf and KeyboardKeys: the game's one list)
    for (const char* name : {"kbm_combat", "kbm_ap_groups2", "kbm_alertlistpad"})
    {
        CHECK(fill(name));
        auto key = [](const hud2::Prompt& p, const wchar_t* k) { return p.key == k && p.btn == glyphs::COUNT; };
        CHECK(key(m.threatsBtn, L"T") && key(m.nextBtn, L"F") && key(m.nearestBtn, L"F")); // (TargetSmart: USER_NEXT_ENEMY first)
        CHECK(key(m.manBtn[0], L"A") && key(m.manBtn[1], L"B") && key(m.manBtn[2], L"C") && key(m.manBtn[3], L"D") && key(m.manBtn[4], L"K"));
        CHECK(key(m.clearBtn, L"E") && key(m.nextEnemyBtn, L"F"));
        CHECK(key(m.groupBtn[0], L"G") && key(m.groupBtn[1], L"H") && key(m.groupBtn[2], L"I")); // (group numbers 1-3: a fresh model's)
        CHECK(key(m.slotBtn[0], L"J") && key(m.slotBtn[1], L"L") && key(m.slotBtn[2], L"M") && key(m.slotBtn[3], L"N"));
        CHECK(key(m.fireBtn, L"O") && !Has(m.fireBtn2) && key(m.launchBtn, L"P")); // (the keyboard has no per-group fallback)
        CHECK(!Has(m.torpedoBtn)); // (its key went into the row's text, which the fill cleared)
        CHECK(key(m.neuro, L"Q") && key(m.tractorBtn, L"R") && key(m.pickerBtn, L"T") && !Has(m.wheelBtn));
    }
    CHECK(!m.kbm); // (alertlistpad's fill set the pad form after Slow made the keyboard's prompts)
    // a missile key gone: the launch prompt falls back to the torpedo's (hud2_simfill.h SlowPrompts)
    kbmkeys::Keys noMissile = keys;
    noMissile.of.erase("USER_LAUNCH_MISSILES");
    {
        Case k;
        CHECK(fill("kbm_combat") && ParseCase("kbm_combat", k) && m.kbm);
        FillFrame(k, noMissile, 3, 181, 1280, 800, *in, *st);
        CHECK(m.launchBtn.key == L"U");
    }
    // the made-by-data facts (madeset.h kRecordedShip): as every ud_run1 record names them
    const wchar_t dot = static_cast<wchar_t>(0x00B7);
    CHECK(m.shipName == L"Barracuda" && m.shipClass == L"FIGHTER" && m.where == std::wstring(L"NEW YORK ") + dot + L" LIBERTY SPACE");

    // ---- what the recorder's session carries, pinned to ud_run1 (1280x800 f1, frame_state.m): over the recorder's order the
    // list mode and Slow's filter word (Hooks::SlowFilter: hud2_impl.h ListHeadWord, the game's one rule) - off and HOSTILES in the
    // 13 cases before pad_alertlist, on and IMPORTANT in the 101 from it - and the keyboard's keys the model held from the
    // game's start in every pad state (pad_combat: group_btn NUM 1..3; here the pin's keymap, G H I)
    {
        int hostiles = 0, important = 0, keyed = 0;
        for (size_t i = 0; i < cases.size(); ++i)
        {
            Case k;
            CHECK(ParseCase(cases[i], k) && fill(cases[i], true, i == 0));
            FillFrame(k, keys, 3, 182, 1280, 800, *in, *st); // (the next frame: Slow sees what the fill left - alertlist's list mode)
            hostiles += i < 13 && m.filter == L"HOSTILES" && !m.list;
            important += i >= 13 && m.filter == L"IMPORTANT" && m.list;
            keyed += !k.kbm && m.manBtn[0].key == L"A" && m.nextEnemyBtn.key == L"F" && m.groupBtn[0].key == L"G";
        }
        CHECK(cases[13] == "pad_alertlist" && hostiles == 13 && important == 101 && keyed == 57);
        fill("pad_cruise"); // (a fresh state: no list mode, the threat list's word, no keys)
        CHECK(!m.list && m.filter == L"HOSTILES" && m.groupBtn[0].key.empty());
        // the recorder's -Variants: none = the 50 states of rc049_run2's session, in its order
        const std::vector<std::string> none, all = {"arch", "scale80", "scale130", "groups2"};
        const std::vector<std::string> plain = Cases(&none);
        CHECK(plain.size() == 50 && plain[24] == "pad_disrupt" && plain[25] == "kbm_combat" && Cases(&all) == cases);
        hud2::FrameState sw;
        sw.m.place = L"X", sw.m.placeLeft = 5, sw.m.alertLeft = 3;
        SimSwitch(sw, "lane+comm"); // (hud2.cpp:1525-1528)
        CHECK(sw.sim == "lane" && sw.simComm && sw.m.place.empty() && sw.m.placeLeft == 0 && sw.m.alertLeft == 0);
        SimSwitch(sw, "");
        CHECK(sw.sim.empty() && !sw.simComm);
    }
    // ---- the wake through the game's own Step on the session's one state: a fresh state's zero signatures wake the loadout
    // on the first frame (hud2_frame.cpp StepShared: the loadout's counts changed: hudwake.h Fire); the next case on that state
    // with the same loadout does not, and the linger counts down through it (hudwake.h kLingerS)
    {
        CHECK(kitlist::Open(kitlist::Source::Synthetic, L"", why) == 0);
        const hud2::FrameHost host;
        auto run = [&](const std::string& name, bool fresh, int frames) {
            Case k;
            if (!ParseCase(name, k) || !fill(name, !fresh))
                return false;
            for (int f = 0; f < frames; ++f)
            {
                in->dt = 1.0f / 60;
                hud2::StartOut so;
                if (hud2::StepStart(host, *in, *st, so) != hud2::Phase::Live)
                    continue; // (as RunFrames)
                benchreplay::DerivePreset(*in, st->m);
                FillFrame(k, keys, f / 60.0, static_cast<u32>(f) + 1, 1280, 800, *in, *st);
                hud2::StepOut out;
                hud2::Step(host, *in, *st, out);
            }
            return true;
        };
        CHECK(run("pad_travel", true, 6));
        CHECK(st->wake.left[2] > hudwake::kLingerS - 0.1f); // (the loadout: hudwake.h bit 2, woken at the start)
        const float left = st->wake.left[2];
        CHECK(run("pad_cruise", false, 6)); // (the same loadout as travel's: no Fire)
        CHECK(st->wake.left[2] < left - 5.5f / 60 && st->wake.left[2] > left - 6.5f / 60); // (travel's linger, counted down)
    }
    // ---- the live ship's loadout (madeset.h BuildLive, hud2_data.cpp:1119-1247's twin) of a save like the recordings':
    // guns in group 1 and one in none, two missile launchers, a torpedo launcher, a mine and a countermeasure dropper, their
    // rounds and the kits in the cargo
    {
        std::unordered_map<u32, LiveEquip> eq;
        auto add = [&](u32 id, const char* type, u32 proj = 0, bool lock = false, bool ammo = false) {
            LiveEquip e;
            e.type = type, e.proj = proj, e.lock = lock, e.needsAmmo = ammo;
            eq[id] = e;
        };
        add(1, "gun", 101), add(2, "gun", 102), add(3, "gun", 103);       // guns (energy: no ammo)
        add(101, "munition"), add(102, "munition"), add(103, "munition");
        add(4, "gun", 104, true, true), add(5, "gun", 105, true, true);  // missile launchers
        add(104, "munition", 0, true, true), add(105, "munition", 0, true, true);
        add(6, "gun", 106, true, true), add(106, "munition", 0, true, true); // the torpedo launcher
        add(7, "minedropper", 107), add(107, "mine", 0, false, true);
        add(8, "countermeasuredropper", 108), add(108, "countermeasure", 0, false, true);
        add(9, "repairkit"), add(10, "shieldbattery");
        const std::unordered_map<u32, std::wstring> names = {{1, L"Ion"}, {2, L"Flare"}, {3, L"Spark"}, {104, L"Slingshot"}, {105, L"Catapult"}, {106, L"Starkiller"}};
        auto nameOf = [&](u32 a) {
            const auto it = names.find(a);
            return it == names.end() ? std::wstring() : it->second;
        };
        LiveSave s;
        s.equip = {{2, "HpWeapon04"}, {5, "HpWeapon06"}, {1, "HpWeapon01"}, {1, "HpWeapon02"}, {6, "HpTorpedo01"}, {4, "HpWeapon05"},
                   {7, "HpMine01"}, {8, "HpCM01"}, {3, "HpWeapon03"}};
        s.cargo = {{9, 15}, {10, 13}, {106, 20}, {104, 17}, {105, 22}, {107, 3}, {108, 35}};
        s.wg = {{0, "HpWeapon01"}, {0, "HpWeapon02"}, {0, "HpWeapon04"}};
        const LiveLoadout L = BuildLive(s, eq, nameOf, 1);
        const std::wstring dot = std::wstring(L"  ") + static_cast<wchar_t>(0x00B7) + L"  ", times(1, static_cast<wchar_t>(0x00D7));
        CHECK(L.ok && L.nano == 15 && L.batt == 13 && L.cm == 35 && L.mines == 3);
        CHECK(L.torpedo == L"STARKILLER" && L.torpedoAmmo == 20 && L.torpedoIsRound);
        CHECK(L.launcher == L"CATAPULT" && L.ammo == 39); // (the first missile launcher mounted names the row; every one's rounds)
        CHECK(L.realGroups && L.nGroups == 1 && L.groupNum[0] == 1 && L.activeGroup == 0);
        CHECK(L.groups[0] == L"Flare" + dot + L"Ion " + times + L"2"); // (mount order; identical guns once, counted)
        CHECK(L.ungrouped == L"Spark"); // (a gun in no group: the dimmed row, two rows free beside the torpedo's)
        s.wg.clear(); // no groups stored: one row of every gun
        const LiveLoadout N = BuildLive(s, eq, nameOf, 1);
        CHECK(!N.realGroups && N.nGroups == 1 && N.groups[0] == L"Flare" + dot + L"Ion " + times + L"2" + dot + L"Spark" && N.ungrouped.empty());
    }
}
