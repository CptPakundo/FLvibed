// The design bench's state source (tools\bench\situation.h through madeset.h): HUD 2's input made from nothing for each made
// case - the game's own `hud2 sim` fill (modules\hud\src\hud2_simfill.h) with the frame's inputs of a flight - holds what
// each state says, and writes and reads back as a record does (hud2_state_io.h).
#include "test.h"
#include "../../modules/hud/src/hud2_state_io.h"
#include "../../tools/bench/madeset.h"
#include "../../tools/bench/replay.h"
#include "../../tools/bench/situation.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>

// The made set (tools\bench\madeset.h, `flbench made`): bench_record.ps1's 114 case names, each parsed into its form, debug
// state and variant; the settings its game ran with; the keyboard's keys from a keymap's text (kbm_keys.h, the live
// keymap's twin); the fill's hooks in both forms (the form read from the model, as the game's MakePrompt reads it).
void Test_bench_situation()
{
    using namespace madeset;
    const std::vector<std::string> cases = Cases();
    CHECK(cases.size() == 114); // (2 forms x (25 states + 25 arch + 2 scale80 + 2 scale130 + 3 groups2))
    std::set<std::string> seen;
    for (const std::string& n : cases)
    {
        Case c;
        CHECK(ParseCase(n, c) && c.name == n);
        CHECK(seen.insert(n).second);
    }
    CHECK(cases.front() == "pad_combat" && seen.count("kbm_groups_groups2") && seen.count("pad_disrupt_arch") && seen.count("kbm_cruise_scale130"));
    Case c;
    for (const char* bad : {"", "pad", "pad_", "joy_combat", "pad_nope", "pad_travel_scale80", "pad_combat_arch_x", "kbm_ap_scale80"})
        CHECK(!ParseCase(bad, c));
    CHECK(ParseCase("kbm_combat_scale80", c) && c.kbm && c.sim == "combat" && c.variant == "scale80");
    // the settings: the form's input_mode, the variant's own, hud_size Automatic as a desktop resolves it (exactly 1280x800: Large)
    auto has = [](const std::vector<std::pair<std::string, std::string>>& s, const char* k, const char* v) {
        return std::any_of(s.begin(), s.end(), [&](const auto& e) { return e.first == k && e.second == v; });
    };
    auto s = Settings(c, 1280, 800);
    CHECK(has(s, "input_mode", "2") && has(s, "hud_scale", "80") && has(s, "hud_size", "large") && has(s, "glyph_style", "1"));
    CHECK(has(Settings(c, 3840, 2160), "hud_size", "normal") && !has(s, "hud_style", "1"));
    CHECK(ParseCase("pad_ap_groups2", c) && has(Settings(c, 1280, 800), "weapon_groups", "2") && has(Settings(c, 1280, 800), "input_mode", "1"));
    hud2::PartsIn parts = benchsit::DefaultParts(800);
    std::vector<std::string> lines;
    std::string why;
    CHECK(benchreplay::ApplySet(Settings(c, 1280, 800), 800.0f, parts, lines, why) && parts.size.deck && parts.opt.weaponGroups == 2);

    // the install's keymap: per [KeyCmd] its first key, named by the game's one ladder (keycap_name.h KeyName); [KeyMap]'s lists are no keys
    const std::string keymap = "[keymap=1.1]\n[KeyCmd]\nnickname = USER_MANEUVER_BRAKE_REVERSE\nstate = keydown\nkey = \"X\"\nkey = \"Z\"\n"
                               "[KeyCmd]\nnickname = USER_NAV_MAP\nkey = 117\n[KeyCmd]\nnickname = USER_CRUISE\nkey = \"W\", SHIFT\n"
                               "[KeyCmd]\nnickname = USER_CONTACT_LIST\nstate = keydown\n[KeyCmd]\nnickname = USER_FIRE_WEAPONS\nkey = -2\n"
                               "[KeyCmd]\nnickname = USER_AUTO_TURRET\nkey = 9, control\n; a comment\n[KeyMap]\nkey = USER_NAV_MAP\n"
                               "[KeyCmd]\nnickname = USER_LAUNCH_COUNTERMEASURES\nkey = \"C\"\n[KeyCmd]\nnickname = USER_LAUNCH_TORPEDOS\nkey = 49\n";
    kbmkeys::Keys keys;
    CHECK(kbmkeys::Parse(keymap, keys) && keys.commands == 8);
    CHECK(keys.of["USER_MANEUVER_BRAKE_REVERSE"] == L"X" && keys.of["USER_NAV_MAP"] == L"F6" && keys.of["USER_CRUISE"] == L"SHIFT+W");
    CHECK(keys.of["USER_FIRE_WEAPONS"] == L"RMB" && keys.of["USER_AUTO_TURRET"] == L"CTRL+TAB" && !keys.of.count("USER_CONTACT_LIST"));
    CHECK(!keys.of.count("USER_NAV_MAP ") && keys.of.size() == 7);
    CHECK(!kbmkeys::Parse("[KeyMap]\nkey = USER_NAV_MAP\n", keys));
    // the player's own file over it (HD Edition's SAVE\UserKeyMap.ini): a command it lists takes its key, or none
    CHECK(kbmkeys::Parse(keymap, keys, "[KeyMap=1.1]\n[KeyCmd]\nnickname = USER_MANEUVER_BRAKE_REVERSE\nkey = 82,CONTROL\n\n[KeyCmd]\nnickname = USER_NAV_MAP\n"));
    CHECK(keys.overridden == 2 && keys.of["USER_MANEUVER_BRAKE_REVERSE"] == L"CTRL+R" && !keys.of.count("USER_NAV_MAP") && keys.of["USER_CRUISE"] == L"SHIFT+W");
    CHECK(kbmkeys::Parse(keymap, keys) && keys.overridden == 0);
    hud2::Prompt p;
    CHECK(kbmkeys::KeyPrompt(p, presets::Action::Autopilot, keys) && p.key == L"K");
    CHECK(kbmkeys::KeyPrompt(p, presets::Action::GoalPanel, keys) && p.key == L"SHIFT+K");
    CHECK(kbmkeys::KeyPrompt(p, presets::Action::Hub, keys) && p.key == L"F6");
    CHECK(!kbmkeys::KeyPrompt(p, presets::Action::TargetPicker, keys) && p.key.empty()); // (bound to no key: no prompt)
    CHECK(!kbmkeys::KeyPrompt(p, presets::Action::Context, keys, true)); // (USER_MANEUVER_DOCK: not in this keymap)

    // the recorder's clock (madeset.h, made by data): 5 ms frames, f0 1.74 s into a case, a case every 2 s, the live ship
    // 0.262 s before the first and 0.047 s more between the forms; the milliseconds in the system tick's 1/64 s steps (15 or
    // 16 ms): a frame 1.74 s past a step reads the tick of the frame before (the eases stand, as in 125 of ud_run1's 228 f0)
    CHECK(kRecordedDt == 0.005 && kRecordedAgeS == 1.74 && kRecordedPeriodS == 2.0 && kRecordedLiveS == 0.262 && kRecordedGapS == 0.047);
    CHECK(TickMsOf(0) == 0 && TickMsOf(0.005) == 0 && TickMsOf(0.015625) == 15 && TickMsOf(0.03125) == 31 && TickMsOf(1.0) == 1000);
    CHECK(TickMsOf(kRecordedAgeS) == TickMsOf(kRecordedAgeS - kRecordedDt) && TickMsOf(kRecordedAgeS) == 1734);
    {
        int steps = 0, odd = 0;
        for (int k = 1; k <= 200; ++k) // (one second of the recorder's frames: 64 steps, each 15 or 16 ms)
            if (const unsigned long long d = TickMsOf(k * kRecordedDt) - TickMsOf((k - 1) * kRecordedDt))
                ++steps, odd += d != 15 && d != 16;
        CHECK(steps == 64 && odd == 0);
    }

    // the fill with the made set's hooks: the keyboard's combat names its keys, the pad's its buttons
    auto in = std::make_unique<hud2::FrameIn>();
    auto draw = std::make_unique<hud2::DrawIn>();
    auto st = std::make_unique<hud2::FrameState>();
    auto fill = [&](const char* name) {
        Case k;
        CHECK(ParseCase(name, k));
        hud2::PartsIn pp = benchsit::DefaultParts(800);
        CHECK(benchreplay::ApplySet(Settings(k, 1280, 800), 800.0f, pp, lines, why));
        *st = hud2::FrameState();
        MakeInputs(k, 1280, 800, pp, *in, *draw);
        st->sim = k.sim;
        st->m.kbm = !in->ctx.pad; // (StepStart's, hud2_frame.cpp)
        FillFrame(k, keys, 3, 181, 1280, 800, *in, *st);
    };
    fill("kbm_combat");
    const hud2::Model& m = st->m;
    CHECK(!in->ctx.pad && in->want && in->ctx.apKnown && in->targetId == 0 && m.target);
    CHECK(m.nCtx == 2 && m.ctx[0].label == L"REVERSE" && m.ctx[0].key == L"X" && m.ctx[1].key == L"CTRL+TAB");
    CHECK(m.nAlertPrompts == 1 && m.alertPrompts[0].key.empty()); // (BATTERY: USER_REPAIR_SHIELD has no key in this keymap)
    fill("pad_combat");
    CHECK(in->ctx.pad && m.nCtx == 2 && m.ctx[0].key.empty() && m.ctx[0].btn != glyphs::COUNT && m.nAlertPrompts == 1);
    // alertlist: the fill sets the model's keyboard form, so its prompts are the keyboard's even on the pad's frame
    fill("pad_alertlist");
    CHECK(in->ctx.pad && m.kbm && m.alertPrompts[0].key == L"C" && m.nAlertPrompts == 1);
    // the torpedo row: the key in its text on the keyboard, HOLD in it where the pad's button is a hold
    fill("kbm_torpedo");
    const wchar_t dot = static_cast<wchar_t>(0x00B7);
    CHECK(m.torpedo == std::wstring(L"1  ") + dot + L"  TORPEDO MK I" && m.torpedoBtn.key.empty());
    // the tractor's prompts (TractorCtx's twin): the targeted loot named on A, TRACTOR ALL 3 on X
    fill("pad_loot");
    CHECK(m.nCtx == 2 && m.ctx[0].label == std::wstring(L"TRACTOR SCRAP METAL ") + dot + L" 180 m" && m.ctx[1].label == L"TRACTOR ALL 3");
    fill("pad_comm");
    CHECK(st->sim == "comm");
    // what the other states say: the shield down, the ring's low states, the cruise charging, the calm cruise
    fill("pad_shielddown");
    CHECK(!m.shieldUp && std::fabs(m.shield - 0.08f) < 1e-6f && !in->combat);
    fill("pad_critical");
    CHECK(std::fabs(m.hull - 0.18f) < 1e-6f && std::fabs(m.shield - 0.10f) < 1e-6f);
    fill("pad_cruise");
    CHECK(m.state == hud2::State::CruiseCharge && m.cruise == 1 && m.manName == L"CRUISE CHARGING" && m.nCtx == 2 && m.ctx[0].label == L"CANCEL CRUISE");
    fill("pad_offscreen");
    CHECK(m.cruise == 2 && m.speed == 300.0f && m.state == hud2::State::Calm && !in->combat && !m.fight);
    // combat in full, and as a record's state: written and read back, it writes the same text
    fill("pad_combat");
    CHECK(m.state == hud2::State::Combat && m.target && m.tBars && m.locked && m.tName == L"Dustin Leinenbach");
    CHECK(m.nThreats == 2 && m.nEscorts == 3 && std::fabs(m.shield - 0.22f) < 1e-6f && m.alert == L"SHIELD FAILING");
    {
        auto doc = std::make_unique<hud2state::StateDoc>();
        doc->state = "made:combat";
        doc->in = *in, doc->draw = *draw, doc->st = *st;
        doc->update.phase = hud2::Phase::Live;
        const std::string text = hud2state::Write(*doc);
        auto back = std::make_unique<hud2state::StateDoc>();
        std::string err;
        CHECK(hud2state::Read(text, *back, &err) && err.empty());
        CHECK(hud2state::Write(*back) == text);
        CHECK(back->st.sim == "combat" && back->st.m.tName == L"Dustin Leinenbach");
    }
}
