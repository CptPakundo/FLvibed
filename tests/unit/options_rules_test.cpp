// The options page's pure rules (core\ui\options_rules.h, docs\UI_OPTIONS.md 6) and the spec's tables they run on: the head's two-key state table, what acting on a head
// writes, the comparison with what is running, the changed-row rule, the bundles and CUSTOM, the first card's stamp, the button words, the layout card's lines.
#include "ui/options_rules.h"

#include "modules_rules.h"
#include "test.h"
#include "ui/presets.h"
#include "ui_meta.h"

#include <windows.h>

#include <map>

#include "settings_reset.h"

namespace
{
using optrules::Feature;
using optrules::Head;
using optrules::HeadKeys;
using optrules::HeadState;
using optrules::PlanHead;

HeadKeys One(bool want, bool running)
{
    HeadKeys k;
    k.want = want, k.running = running;
    return k;
}

HeadKeys Two(bool live, bool want, bool running)
{
    HeadKeys k;
    k.twoKeys = true, k.live = live, k.want = want, k.running = running;
    return k;
}

void HeadTable()
{
    // one key: the row against what is running
    CHECK(HeadState(One(true, true)) == Head::Enabled);
    CHECK(HeadState(One(false, true)) == Head::DisabledAtNextStart);
    CHECK(HeadState(One(true, false)) == Head::EnabledAtNextStart);
    CHECK(HeadState(One(false, false)) == Head::Disabled);
    // two keys: off acts at once, ENABLED needs both, a mix reads DISABLED, only coming back waits
    CHECK(HeadState(Two(true, true, true)) == Head::Enabled);
    CHECK(HeadState(Two(false, false, true)) == Head::Disabled);
    CHECK(HeadState(Two(false, true, true)) == Head::Disabled); // the Classic player of today, the module on
    CHECK(HeadState(Two(true, false, true)) == Head::Disabled);
    CHECK(HeadState(Two(true, true, false)) == Head::EnabledAtNextStart);
    CHECK(HeadState(Two(false, true, false)) == Head::Disabled); // the module kept loaded by the rule below, `enabled` 0
    CHECK(HeadState(Two(true, false, false)) == Head::Disabled);
    // a fault outranks everything while the module runs; an off module has nothing to stop
    HeadKeys k = One(true, true);
    k.fault = true;
    CHECK(HeadState(k) == Head::Stopped);
    k.want = false;
    CHECK(HeadState(k) == Head::Stopped);
    k = Two(true, true, true);
    k.fault = true;
    CHECK(HeadState(k) == Head::Stopped);
    k = One(true, false);
    k.fault = true;
    CHECK(HeadState(k) == Head::EnabledAtNextStart);
}

void RestartComparison()
{
    CHECK(optrules::Waits(Head::DisabledAtNextStart));
    CHECK(optrules::Waits(Head::EnabledAtNextStart));
    CHECK(!optrules::Waits(Head::Enabled));
    CHECK(!optrules::Waits(Head::Disabled));
    CHECK(!optrules::Waits(Head::Stopped));
    // going back cancels it: the row equals what runs, so nothing waits
    CHECK(!optrules::Waits(HeadState(One(true, true))));
    CHECK(!optrules::Waits(HeadState(One(false, false))));
    // a two-key head's off never waits: it acted at once
    CHECK(!optrules::Waits(HeadState(Two(false, false, true))));
    // only ENABLED leaves the rows live; a stopped head takes nothing
    CHECK(optrules::RowsLive(Head::Enabled));
    for (const Head h : {Head::Disabled, Head::DisabledAtNextStart, Head::EnabledAtNextStart, Head::Stopped})
        CHECK(!optrules::RowsLive(h));
    CHECK(!optrules::Takes(Head::Stopped));
    CHECK(optrules::Takes(Head::DisabledAtNextStart));
}

void HeadWrites()
{
    // a two-key head writes both, on and off
    auto p = PlanHead(Feature::Other, true, false, true, false);
    CHECK(p.setLive && !p.live && p.setModule && !p.module && !p.ask);
    p = PlanHead(Feature::Subtitles, true, true, true, false);
    CHECK(p.setLive && p.live && p.setModule && p.module);
    // a one-key head writes the module row alone
    p = PlanHead(Feature::Other, false, false, true, false);
    CHECK(!p.setLive && p.setModule && !p.module);
    // only the Controller going off asks; once answered it writes
    CHECK(PlanHead(Feature::Controller, false, false, true, false).ask);
    CHECK(!PlanHead(Feature::Controller, false, true, true, false).ask);
    CHECK(!PlanHead(Feature::Subtitles, true, false, true, false).ask);
    p = PlanHead(Feature::Controller, false, false, true, true);
    CHECK(!p.ask && p.setModule && !p.module && !p.subtitlesStayLoaded);
    // one of Subtitles and Controller stays: the Subtitles head goes off with the Controller off, so its module stays loaded, `enabled` 0
    p = PlanHead(Feature::Subtitles, true, false, false, false);
    CHECK(p.setLive && !p.live && !p.setModule);
    // the Controller goes off with the Subtitles off: the Subtitles row comes back on, `enabled` 0
    p = PlanHead(Feature::Controller, false, false, false, true);
    CHECK(p.setModule && !p.module && p.subtitlesStayLoaded);
    // what the next start then runs: never nothing, and the head still reads DISABLED
    CHECK(HeadState(Two(false, true, true)) == Head::Disabled);
    // HUD 2's head switches HUD 2 only (the maintainer's answer to card N11, 13 Nov 2026): off writes hud_style alone, the HUD module keeps running
    // (the classic extras live on); on writes both (HUD 2 needs the module)
    p = PlanHead(Feature::Hud2, true, false, true, false);
    CHECK(p.setLive && !p.live && !p.setModule && p.moduleStays && !p.ask);
    p = PlanHead(Feature::Hud2, true, true, true, false);
    CHECK(p.setLive && p.live && p.setModule && p.module && !p.moduleStays);
    // ... and then reads DISABLED with the module running (the rows under it grey), ENABLED AT NEXT START from a file whose module row is off
    CHECK(HeadState(Two(false, true, true)) == Head::Disabled);
    CHECK(HeadState(Two(true, true, false)) == Head::EnabledAtNextStart);
}

void ChangedRows()
{
    CHECK(optrules::ListChanged(true, true, false));
    CHECK(!optrules::ListChanged(false, true, false)); // on the page already
    CHECK(!optrules::ListChanged(true, false, false)); // back at its default it leaves
    CHECK(!optrules::ListChanged(true, true, true));   // a member of a preset that reads a word
    CHECK(optrules::SameValue("1", "1.0"));
    CHECK(optrules::SameValue("0.35", "0.350000"));
    CHECK(!optrules::SameValue("0.5", "1"));
    CHECK(!optrules::SameValue("K", "L"));
    // a picker with one word offers no choice and stays off the page; two words, or any other kind, show
    CHECK(!optrules::OffersChoice(true, 1) && !optrules::OffersChoice(true, 0));
    CHECK(optrules::OffersChoice(true, 2) && optrules::OffersChoice(false, 0) && optrules::OffersChoice(false, 1));
    // the spec's rows the rule keeps off the page: none, so no row is lost to it
    for (int t = 0; t < uimeta::kTabCount; ++t)
        for (int s = 0; s < uimeta::kTabs[t].count; ++s)
            for (int r = 0; r < uimeta::kTabs[t].sections[s].count; ++r)
            {
                const uimeta::Row& row = uimeta::kTabs[t].sections[s].rows[r];
                CHECK(optrules::OffersChoice(row.kind == uimeta::Picker, row.optionCount));
            }
}

const uimeta::PresetSet& Set(const char* key)
{
    const uimeta::PresetSet* s = uimeta::FindPresets(key);
    static const uimeta::PresetSet none = {"", nullptr, 0};
    CHECK(s != nullptr);
    return s ? *s : none;
}

using Values = std::map<std::string, std::string>;

int Word(const uimeta::PresetSet& s, const Values& v, int custom, int chosen = -1)
{
    const auto get = [&v](const uimeta::PresetValue& m) { const auto i = v.find(m.key); return i == v.end() ? std::string() : i->second; };
    const auto has = [&v](const uimeta::PresetValue& m) { return v.count(m.key) != 0; };
    return optrules::PresetWord(s.presets, s.count, custom, chosen, get, has);
}

Values Apply(const uimeta::Preset& p)
{
    Values v;
    for (int i = 0; i < p.count; ++i)
        v[p.values[i].key] = p.values[i].value;
    return v;
}

// a bundle's table against docs\UI_OPTIONS.md 6.2, through the spec's words and the rows' codings
void CheckMember(const uimeta::Preset& p, const char* key, const char* value)
{
    for (int i = 0; i < p.count; ++i)
        if (!strcmp(p.values[i].key, key))
        {
            CHECK(optrules::SameValue(p.values[i].value, value));
            return;
        }
    CHECK(!"the bundle has this member");
}

void Bundles()
{
    const uimeta::PresetSet& hints = Set("button_hints");
    const uimeta::PresetSet& hits = Set("hit_effects");
    CHECK(hints.count == 2 && hits.count == 3); // (no OFF: HUD PARTS turns the hints off, OW 2427)
    const char* const kKeys[] = {"prompt_bar", "hud_context", "hud_prompts"};
    const char* const kHints[2][3] = {{"0", "0", "1"}, {"1", "0", "0"}};
    for (int w = 0; w < 2; ++w)
        for (int k = 0; k < 3; ++k)
            CheckMember(hints.presets[w], kKeys[k], kHints[w][k]);
    const char* const kHitKeys[] = {"shield_cue", "shield_cue_intensity", "hull_cue"};
    const char* const kHits[3][3] = {{"1", "1.0", "1"}, {"1", "0.5", "1"}, {"0", "1.0", "0"}};
    for (int w = 0; w < 3; ++w)
        for (int k = 0; k < 3; ++k)
            CheckMember(hits.presets[w], kHitKeys[k], kHits[w][k]);
    // each word reads itself, a member that differs reads CUSTOM (the row's last word), and the word stays one step away
    for (int w = 0; w < 2; ++w)
    {
        Values v = Apply(hints.presets[w]);
        CHECK(Word(hints, v, 2) == w);
        v["hud_prompts"] = v["hud_prompts"] == "0" ? "1" : "0";
        CHECK(Word(hints, v, 2) == 2);
        CHECK(Word(hints, Apply(hints.presets[w]), 2) == w);
    }
    Values soft = Apply(hits.presets[1]);
    CHECK(Word(hits, soft, 3) == 1);
    soft["shield_cue_intensity"] = "0.7";
    CHECK(Word(hits, soft, 3) == 3);
    soft["shield_cue_intensity"] = "0.500000"; // the registry's way of writing it
    CHECK(Word(hits, soft, 3) == 1);
    // a member no module owns does not decide: with the Controller off the HUD's two rows still name the word
    Values half = {{"hud_context", "0"}, {"hud_prompts", "0"}};
    CHECK(Word(hints, half, 2) == 1);
    half["hud_context"] = "1"; // (a mix kept in the file)
    CHECK(Word(hints, half, 2) == 2);
    CHECK(Word(hints, {}, 2) == 2);
    // no member owned (the controller and the HUD module off): the file's values name the word, as on every row of a module that is off
    const auto fileWord = [](const uimeta::PresetSet& s, const Values& file)
    {
        const auto get = [&file](const uimeta::PresetValue& m) { const auto i = file.find(m.key); return i == file.end() ? std::string() : i->second; };
        return optrules::PresetWord(s.presets, s.count, 3, -1, get, [](const uimeta::PresetValue&) { return false; });
    };
    for (int w = 0; w < 3; ++w)
    {
        CHECK(w >= hints.count || fileWord(hints, Apply(hints.presets[w])) == w);
        CHECK(fileWord(hits, Apply(hits.presets[w])) == w);
    }
    Values offCustom = Apply(hits.presets[0]);
    offCustom["shield_cue_intensity"] = "0.7";
    CHECK(fileWord(hits, offCustom) == 3);
    // a real row names its preset, only that one can match
    const uimeta::PresetSet& pads = Set("pad_preset");
    CHECK(pads.count == 2 && uimeta::FindRow("pad_preset")->optionCount == 3); // FREELANCER, ACE; CUSTOM the last word
    CHECK(Word(pads, Apply(pads.presets[0]), 2, 1) == 1);          // FREELANCER's values on the row ACE: both hold, ACE reads
    CHECK(Word(pads, {{"holds_as_toggles", "1"}}, 2, 0) == 2);     // another value on the row FREELANCER: CUSTOM
    CHECK(Word(pads, Apply(pads.presets[0]), 2, 3) == 2);          // CUSTOM's stored number, 3

    // the spec's rows: each preset row's last word is CUSTOM, and the bundles' defaults are their first word
    for (const char* key : {"button_hints", "hit_effects", "preset", "pad_preset"})
    {
        const uimeta::Row* r = uimeta::FindRow(key);
        CHECK(r && r->preset && !strcmp(r->options[r->optionCount - 1], "CUSTOM"));
    }
    CHECK(uimeta::FindRow("button_hints")->regKey == nullptr);
    CHECK(uimeta::FindRow("hit_effects")->regKey == nullptr);
}

// a module's on / off row, and a feature's with a live switch beside it: away from its default when either is (the sign and RESET ROW go by it)
void HeadsChanged()
{
    using optrules::HeadChanged;
    CHECK(!HeadChanged("1", "1", false, "", "") && HeadChanged("0", "1", false, "", ""));
    CHECK(!HeadChanged("1", "1.0", false, "0", "1"));                                                     // (no switch beside it: not read)
    CHECK(!HeadChanged("1", "1", true, "2", "2") && HeadChanged("1", "1", true, "0", "2") && HeadChanged("0", "1", true, "2", "2"));
}

void SpecShape()
{
    // five tabs by owner, HUD first; every tab but MORE opens on its head; a head's row name is a [Modules] row
    const char* const kIds[] = {"hud", "controller", "subtitles", "autopilot", "more"};
    CHECK(uimeta::kTabCount == 5);
    for (int t = 0; t < uimeta::kTabCount && t < 5; ++t)
        CHECK(!strcmp(uimeta::kTabs[t].id, kIds[t]));
    int heads = 0, simple = 0;
    for (const uimeta::Tab& t : uimeta::kTabs)
        for (int s = 0; s < t.count; ++s)
        {
            const uimeta::Section& sec = t.sections[s];
            CHECK(!sec.head || uimeta::FindRow(sec.head) != nullptr);
            for (int r = 0; r < sec.count; ++r)
            {
                const uimeta::Row& row = sec.rows[r];
                simple += row.tier == uimeta::Simple;
                if (!row.head)
                    continue;
                ++heads;
                CHECK(row.offHelp && *row.offHelp);
                bool known = false;
                for (const char* name : modules::kRowNames)
                    known = known || !strcmp(name, row.head);
                CHECK(known);
            }
        }
    CHECK(heads == 8);    // a head per module
    // 42 settings (31 on 14 Nov 2026; then role 7056564c6, turret_helper 249144a5f, gunner_launches 41b8d8508, hud_hidden, fov a67c03e98, camera_motion and camera_fit 299c7363d,
    // hud_glow, hud_parts, dark_mode, color_blind, edit_bindings 1bfa34b99, hud_house; without movie_skip and run_in_background, now choices of the install), 2 + 6 heads, the page's rows, the changed count
    CHECK(simple == 52);
    // the faction look's row: the two words the looks of the install stand between (options_page.cpp LookEntry)
    const uimeta::Row* look = uimeta::FindRow("hud_house");
    CHECK(look && look->tier == uimeta::Simple && look->optionCount == 2 && !strcmp(look->values[0], "auto") && !strcmp(look->values[1], "base") && !strcmp(look->def, "auto"));
    // the haptics' rows: Full is the default; trigger_effects is Player tier, the page shows it by pad (docs\UI_OPTIONS.md 4), so the count above stands
    const uimeta::Row* triggers = uimeta::FindRow("trigger_effects");
    CHECK(triggers && triggers->tier == uimeta::Player && triggers->optionCount == 3 && !strcmp(triggers->def, "2") && !strcmp(triggers->values[2], "0"));
    const uimeta::Row* mode = uimeta::FindRow("haptics_mode");
    CHECK(mode && mode->tier == uimeta::Player && !strcmp(mode->def, "0"));
    // the rows that write through a word list keep their registry values
    const uimeta::Row* style = uimeta::FindRow("hud_style");
    CHECK(style && style->values && style->optionCount == 2 && !strcmp(style->values[0], "2") && !strcmp(style->values[1], "0") && !strcmp(style->def, "2"));
    const uimeta::Row* text = uimeta::FindRow("game_text_size");
    CHECK(text && text->optionCount == 4 && !strcmp(text->values[3], "150") && !strcmp(text->def, "0"));
    // the classic extras (audit 102_ Q4): the cues and the window text in a section with no head, so HUD 2 DISABLED leaves them live; the cues on the
    // classic HUD off by default
    const uimeta::Row* classicCues = uimeta::FindRow("classic_cues");
    CHECK(classicCues && classicCues->kind == uimeta::Toggle && !strcmp(classicCues->def, "0") && !strcmp(classicCues->regKey, "classic_cues"));
    const uimeta::Row* idle = uimeta::FindRow("idle_cursor"); // on by default: the hide as it was
    CHECK(idle && idle->kind == uimeta::Toggle && !strcmp(idle->def, "1") && !strcmp(idle->section, "Controller"));
    {
        int found = 0;
        for (int t = 0; t < uimeta::kTabCount; ++t)
            for (int s = 0; s < uimeta::kTabs[t].count; ++s)
                for (int r = 0; r < uimeta::kTabs[t].sections[s].count; ++r)
                {
                    const char* k = uimeta::kTabs[t].sections[s].rows[r].key;
                    if (!strcmp(k, "classic_cues") || !strcmp(k, "game_text_size") || !strcmp(k, "shield_cue") || !strcmp(k, "reticle_cue") ||
                        !strcmp(k, "hit_effects") || !strcmp(k, "idle_cursor") || !strcmp(k, "hud_hidden"))
                        found += uimeta::kTabs[t].sections[s].head == nullptr ? 1 : 100;
                }
        CHECK(found == 7); // (idle_cursor: the idle cursor's hide reachable on the classic HUD, 14 Nov 2026; hud_hidden too, 19 Dec)
    }
    const uimeta::Row* hidden = uimeta::FindRow("hud_hidden"); // off by default: the HUD shown (OW 501 "Keep as today for default")
    CHECK(hidden && hidden->kind == uimeta::Toggle && !strcmp(hidden->def, "0") && !strcmp(hidden->section, "Controller"));
    const uimeta::Row* zone = uimeta::FindRow("stick_deadzone");
    CHECK(zone && zone->scale == 100.0f && !strcmp(zone->def, "0.24"));
    CHECK(uimeta::kCardRowCount == 4);
    CHECK(uimeta::FindRegistryRow("Controller", "steer_expo")->kind == uimeta::Picker); // the number row steer_curve stands behind it
    // the six rows of audit C5 (Player tier, defaults as the registries'): the aim assists live in RETICLE aim only
    const uimeta::Row* assist = uimeta::FindRow("aim_assist");
    CHECK(assist && assist->tier == uimeta::Player && assist->scale == 100.0f && !strcmp(assist->def, "0.75"));
    CHECK(assist && assist->parentOn && !strcmp(assist->parent, "aim_mode") && !strcmp(assist->parentOn, "0")); // RETICLE = 0
    CHECK(optrules::ParentOff("1", assist ? assist->parentOn : "0"));  // GIMBAL: greyed
    CHECK(!optrules::ParentOff("0", assist ? assist->parentOn : "0")); // RETICLE: live
    const uimeta::Row* slow = uimeta::FindRow("aim_slowdown");
    CHECK(slow && !strcmp(slow->def, "0.35") && slow->parentOn && !strcmp(slow->parentOn, "0"));
    CHECK(optrules::ParentOff("0", nullptr) && !optrules::ParentOff("1", nullptr)); // a plain parent: off at zero
    const uimeta::Row* pattern = uimeta::FindRow("hull_cue_pattern");
    CHECK(pattern && !strcmp(pattern->parent, "hull_cue") && !pattern->parentOn && !strcmp(pattern->def, "2"));
    const uimeta::Row* group = uimeta::FindRow("group_cue");
    CHECK(group && group->kind == uimeta::Toggle && !strcmp(group->def, "1") && !group->parent);
    const uimeta::Row* mp = uimeta::FindRow("mp_autopilot");
    CHECK(mp && !strcmp(mp->section, "Autopilot") && !strcmp(mp->def, "2") && mp->optionCount == 3); // (everything: the maintainer, 12 Dec 2026)
    const uimeta::Row* loot = uimeta::FindRow("loot_min_value");
    CHECK(loot && !strcmp(loot->parent, "loot") && loot->optionCount == 6 && loot->values && !strcmp(loot->values[5], "10000") && !strcmp(loot->def, "0"));
}

void FirstCardStamp()
{
    const std::string dir = g_test.temp + "\\first_card\\";
    const std::string ini = dir + "FLvibed.ini";
    CreateDirectoryA(dir.c_str(), nullptr);
    DeleteFileA(ini.c_str()); // a clean folder whatever an earlier run left
    const auto shows = [&] { return settings_reset::CardShowsFor(settings_reset::CardStamp(dir.c_str())); };
    CHECK(shows()); // never shown: a fresh install, or an upgrade from before the card
    WritePrivateProfileStringA("FLvibed", "first_card", "1", ini.c_str());
    CHECK(shows()); // an older release's stamp, from before the flash warning: once more (OW 1088)
    std::string why;
    CHECK(settings_reset::StampCardSeen(dir.c_str(), why));
    CHECK(settings_reset::CardStamp(dir.c_str()) == 2 && !shows()); // then never
}

void ButtonWords()
{
    using optrules::ExpandButtons;
    CHECK(ExpandButtons("Cycle: {Y} steps", optrules::Xbox, true, false) == "Cycle: Y steps");
    CHECK(ExpandButtons("Cycle: {Y} steps", optrules::PlayStation, true, false) == "Cycle: Triangle steps");
    CHECK(ExpandButtons("CYCLE ON {Y}", optrules::PlayStation, true, true) == "CYCLE ON TRIANGLE");
    CHECK(ExpandButtons("CYCLE ON {Y}", optrules::Nintendo, true, true) == "CYCLE ON X");
    CHECK(ExpandButtons("Press {A} to see", optrules::Xbox, false, false) == "Press Enter to see");
    CHECK(ExpandButtons("Press {A} to see", optrules::Nintendo, true, false) == "Press B to see");
    CHECK(ExpandButtons("{version} {Z} {", optrules::Xbox, true, false) == "{version} {Z} {");
}

void LayoutCard()
{
    for (int i = 0; i < static_cast<int>(presets::Action::COUNT); ++i)
        if (static_cast<presets::Action>(i) != presets::Action::None)
            CHECK(*presets::ActionWord(static_cast<presets::Action>(i)) != 0);
    for (int preset : {presets::FREELANCER, presets::ACE})
    {
        const auto lines = presets::LayoutLines(presets::Effective(preset, 1));
        CHECK(lines.size() >= 8 && lines.size() <= 13); // one screen
    }
    const auto lines = presets::LayoutLines(presets::Effective(presets::FREELANCER, 1));
    bool rb = false, rs = false;
    for (const presets::LayoutLine& l : lines)
    {
        rb = rb || (l.btn == glyphs::RB && l.words == "Missile; hold: torpedo");
        rs = rs || (l.btn == glyphs::RS && l.words.find("Steer; click: ") == 0);
    }
    CHECK(rb && rs);
}

// Rebuild (mode tests U2 seam S7; 9c15e876) against options_page.cpp Update's test before the seam, with Show all settings'
// reads counted (it reads the registry: asked only when the generation stayed)
void RebuildRule()
{
    const unsigned gens[] = {0u, 1u, 7u, 0xFFFFFFFFu};
    for (unsigned gen : gens)
        for (unsigned built : gens)
            for (int b = 0; b < 4; ++b)
            {
                const bool adv = b & 1, builtAdv = b & 2;
                int oldAsked = 0, newAsked = 0;
                auto oldShow = [&] { ++oldAsked; return adv; };
                const bool old = gen != built || oldShow() != builtAdv;
                CHECK(optrules::Rebuild(gen, built, [&] { ++newAsked; return adv; }, builtAdv) == old);
                CHECK(newAsked == oldAsked);
            }
    // the named case: `set show_advanced 1` from the debug channel leaves the generation; the page rebuilds all the same
    CHECK(optrules::Rebuild(5u, 5u, [] { return true; }, false));
    CHECK(!optrules::Rebuild(5u, 5u, [] { return true; }, true));
    // the row in hand after the rebuild: SHOW ALL SETTINGS with MORE's rows as they stand without and with the rest (four above it came from
    // the speedrun's head alone), on and off again; a row that went leaves its place
    const std::vector<std::string> few = {"mod_movies", "mod_speedrun", "mod_npc", "", "fov", "show_advanced", "reset_all"};
    const std::vector<std::string> all = {"mod_movies", "mod_speedrun", "speedrun_timer", "livesplit", "mod_npc", "", "fov", "mouse_raw", "show_advanced", "reset_all"};
    const auto place = [](const std::vector<std::string>& rows, int was, const char* key) {
        return optrules::PlaceOf(static_cast<int>(rows.size()), was, [&](int i) { return rows[static_cast<size_t>(i)] == key; });
    };
    CHECK(place(all, 5, "show_advanced") == 8 && place(few, 8, "show_advanced") == 5);
    CHECK(place(few, 4, "fov") == 4 && place(few, 7, "mouse_raw") == 7 && place({}, 0, "fov") == 0);
    // ... and the list's top with it: rows of one height exactly, a section's lower word (0.6 of a row) to the nearest, never over the first row
    const auto one = [](int) { return 1.0f; };
    CHECK(optrules::TopFor(16, 6, one) == 10 && optrules::TopFor(5, 0, one) == 5 && optrules::TopFor(3, 6, one) == 0 && optrules::TopFor(0, 2, one) == 0);
    const auto two = [](int i) { return i == 12 || i == 14 ? 0.6f : 1.0f; };
    CHECK(optrules::TopFor(16, 6, two) == 9); // (rows 9 to 15: 6.2 high; from 10 on 5.2)
    // a press by a pointer that stood still through it: for the lit row it acts, on another it only takes it, and the next one acts
    optrules::BuiltAnew anew;
    CHECK(!anew.OnlyTakes(4, 3));
    anew.on = true;
    CHECK(!anew.OnlyTakes(8, 8));
    anew.on = true;
    CHECK(anew.OnlyTakes(9, 8) && !anew.OnlyTakes(9, 9) && !anew.OnlyTakes(4, 9));
}
// Leaving a changed tab: asked as the game asks on its own pages (world runs of 19 Dec 2026: its Esc takes the change back and goes on)
void LeaveRule()
{
    using optrules::AnswerOf;
    using optrules::LeaveAnswer;
    CHECK(optrules::AsksOnLeave(true, false));
    CHECK(!optrules::AsksOnLeave(false, false));
    CHECK(!optrules::AsksOnLeave(true, true)); // the first card keeps
    CHECK(optrules::OwedWords({}).empty());
    CHECK(optrules::OwedWords({"a.ini", "b.ini"}) == "a.ini and b.ini cannot be written. Your changes hold until the game closes.");
    CHECK(AnswerOf(false, false, 0) == LeaveAnswer::None);
    CHECK(AnswerOf(false, true, 0) == LeaveAnswer::Keep);
    CHECK(AnswerOf(false, true, 1) == LeaveAnswer::Revert);
    for (int focus = 0; focus < 2; ++focus)
        for (int accept = 0; accept < 2; ++accept)
            CHECK(AnswerOf(true, accept != 0, focus) == LeaveAnswer::Revert);
}

// Whose change it is: REVERT takes back the player's alone
void WhoseChange()
{
    std::string back = "1";
    bool players = false;
    optrules::LookAt("2", false, back, players); // another hand's: no change of the player's, and where the row goes back to
    CHECK(!players && back == "2");
    optrules::LookAt("3", true, back, players); // the page's own write
    CHECK(players && back == "2");
    optrules::LookAt("4", false, back, players); // another hand over the player's: the question stays, the way back too
    CHECK(players && back == "2");
    optrules::LookAt("2", true, back, players); // the player back where it was: nothing to ask about
    CHECK(!players && back == "2");
    optrules::LookAt("2.0", true, back, players); // (the same number written otherwise)
    CHECK(!players);
}
} // namespace

void Test_options_rules()
{
    HeadTable();
    RestartComparison();
    HeadWrites();
    ChangedRows();
    Bundles();
    HeadsChanged();
    SpecShape();
    FirstCardStamp();
    ButtonWords();
    LayoutCard();
    RebuildRule();
    LeaveRule();
    WhoseChange();
}
