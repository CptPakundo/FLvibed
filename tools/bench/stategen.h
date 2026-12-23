// FLvibed design bench - the edge cases' generators and the screen shapes (audit 321_ section 3 "Generators", unit B5):
// each generator turns a recorded state into another by member sets (`st.m.*`, replay.h ParseSet's member names), the same
// lines the window's editor and a saved variant hold, so a generated state is one more variant of a record, drawn by
// ReplayVariant and judged by the sweep's rules. A generator names what it sets; a value outside a field's play range is
// marked by the ranges (state_ranges.h JudgeSet), never hidden. The longest names come from `flbench texts`
// (build\bench\texts.tsv: the install's longest per kind in the kit's font; game text, private, never committed).
// Bench-side (core\ui_meta.h for the options rows; no game, no file read but the caller's texts).
#pragma once
#include "state_ranges.h"
#include "../../core/ui_meta.h"

#include <cwctype>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace benchgen
{
// ---------------------------------------------------------------- the options page's rows as ranges (state_ranges.h options)
inline bool OptionsRange(const std::string& leaf, benchranges::Range& valid, benchranges::Range& play)
{
    const uimeta::Row* row = uimeta::FindRow(leaf.c_str());
    if (!row)
        return false;
    valid = benchranges::Range(), valid.any = true; // (the settings' readers clamp what a file holds; the bench draws any value)
    play = benchranges::Range();
    if (row->kind == uimeta::Slider)
        play.spans.push_back({row->min / row->scale, row->max / row->scale});
    else if (row->kind == uimeta::Toggle)
        play.spans.push_back({0, 1});
    else if (row->kind == uimeta::Picker)
    {
        for (int i = 0; i < row->optionCount; ++i)
        {
            double v = i;
            if (row->values)
            {
                char* end = nullptr;
                v = strtod(row->values[i], &end);
                if (!end || *end)
                    continue; // (a word value: not a number this field holds)
            }
            play.spans.push_back({v, v});
        }
    }
    else
        return false;
    return !play.spans.empty();
}
inline void UseOptions(benchranges::Table& t) { t.options = OptionsRange; }

// ---------------------------------------------------------------- the screen shapes and the forms
struct Shape
{
    int w, h;
    const char* name;
};
// 4:3, 16:9 small, 16:10 (the handheld), 16:9, 21:9 (two), 4K, 32:9: the shapes the layout must hold (tests\unit\interfacefit_test.cpp's
// list with 4:3 for 1366x768's place)
constexpr Shape kShapes[8] = {{1024, 768, "4:3"},       {1280, 720, "16:9 small"}, {1280, 800, "16:10 handheld"}, {1920, 1080, "16:9"},
                              {2560, 1080, "21:9"},     {3440, 1440, "21:9 wide"}, {3840, 2160, "4K"},            {5120, 1440, "32:9"}};

// ---------------------------------------------------------------- the longest texts (texts.tsv: kind, rank, em, ids, text)
using Texts = std::map<std::string, std::string>; // kind -> its longest (rank 1), UTF-8
inline Texts ReadTexts(const std::string& tsv)
{
    Texts out;
    size_t at = 0;
    while (at < tsv.size())
    {
        size_t nl = tsv.find('\n', at);
        if (nl == std::string::npos)
            nl = tsv.size();
        std::string line = tsv.substr(at, nl - at);
        at = nl + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> c;
        size_t a = 0;
        for (int i = 0; i < 4; ++i)
        {
            const size_t tab = line.find('\t', a);
            if (tab == std::string::npos)
                break;
            c.push_back(line.substr(a, tab - a)), a = tab + 1;
        }
        if (c.size() == 4 && c[1] == "1")
            out[c[0]] = line.substr(a);
    }
    return out;
}
// The kinds the `longest` generator needs (Make below): a texts.tsv without one of them is made again from the install
// (serve.cpp Setup, sweep.cpp) - an older bench's file, or none in a fresh lane
inline bool EveryKind(const Texts& t, std::string* missing = nullptr)
{
    for (const char* k : {"base", "faction", "system", "good", "ship", "resources"})
        if (!t.count(k) || t.at(k).empty())
            return missing ? (*missing = k, false) : false;
    return true;
}
inline std::string Upper(const std::string& utf8)
{
    std::wstring w;
    if (!hud2state::Wide(utf8, w))
        return utf8;
    for (wchar_t& c : w)
        c = static_cast<wchar_t>(std::towupper(c));
    return hud2state::Utf8(w);
}

// ---------------------------------------------------------------- the generators
struct Gen
{
    std::string name, about;
    // the shield's fates on the holographic reticle's arch (U-G): a fate is a change, so the sweep's arch subject draws the
    // arch `archAge` s after its shield went from `archBefore` (shown up or failed: archBeforeUp) to the generated state;
    // archBefore under -1: none (the arch settled on the state, as for every other generator)
    float archBefore = -2;
    bool archBeforeUp = true;
    float archAge = 0;
};
inline std::vector<Gen> List()
{
    return {
        {"longest", "the longest real names per slot (flbench texts): target, faction, system, objective, contacts, loot, ship"},
        {"empty", "every list empty: no contacts, marks, escorts, prompts, groups, objective, nav lines, alert"},
        {"full", "every list full: 10 contacts, 4 marks, 3 escorts, 3 context prompts, 3 groups, 2 held alerts"},
        {"no_shield", "no shield mounted (the game's shield -1, its shield up: hud2_data.cpp 624, 1271; audit 275_ #5)"},
        {"shield_break", "the shield fails (0 %, down: shield_up 0) - the arch drawn 0.25 s into its break from 20 %", 0.20f, true, 0.25f},
        {"shield_failed", "the shield failed and rebuilding (8 %, down: hud2 sim shielddown's values) - the arch 4 s after its break "
                          "from 20 %, the beat over", 0.20f, true, 4.0f},
        {"shield_destroyed", "the shield generator destroyed (the game reads shield -1 from then on, as with none fitted: "
                             "docs\\game\\ships_equipment.md) - the arch 0.5 s after it from 40 % (the builder has no destroyed look: "
                             "drawn as no shield, reticle_view.h's named hole GONE)", 0.40f, true, 0.5f},
        {"no_target", "no target"},
        {"hull_1", "hull at 1 %, shield gone"},
        {"alert_shield", "the alert SHIELD FAILING, its answer used up"},
        {"alert_hull", "the alert HULL CRITICAL, its answer used up"},
        {"alert_missile", "the alert MISSILE INCOMING, no countermeasures"},
        {"alert_cruise", "the alert CRUISE DISRUPTED"},
        {"alert_radiation", "the alert RADIATION"},
        {"alert_cargo", "the alert CARGO HOLD FULL"},
        {"alert_tractor", "the alert TRACTOR FAILURE"},
        {"alert_locked", "the notice LOCKED BY THE MISSION"},
        {"alerts_stacked", "three alerts at once: the newest and two held"},
    };
}
using Sets = std::vector<std::pair<std::string, std::string>>;
// The member sets of generator `name` over a record whose model is `m` (its counts decide what a generator fills).
// False: no generator of that name, or one that needs texts.tsv and none was read (`why`).
inline bool Make(const std::string& name, const hud2::Model& m, const Texts& texts, Sets& out, std::string& why)
{
    out.clear();
    auto set = [&](const std::string& k, const std::string& v) { out.push_back({"st.m." + k, v}); };
    auto text = [&](const char* kind) -> std::string {
        auto it = texts.find(kind);
        return it == texts.end() ? std::string() : it->second;
    };
    const unsigned hostile = 0xEC4034, amber = 0xFFC478, chrome = 0x82C9F3, warn = 0xE8A33A; // core\ui\hud2_kit.h
    auto alert = [&](const char* title, unsigned col, int side, const char* none, int slots) {
        set("alert", title), set("alert_col", std::to_string(col)), set("alert_left", "3"), set("n_alert_prompts", "0");
        set("alert_none", none), set("alert_side", std::to_string(side)), set("alert_y_now", "-1"), set("alert_slots", std::to_string(slots));
    };
    if (name == "longest")
    {
        const std::string base = text("base"), faction = text("faction"), system = text("system"), good = text("good"),
                          ship = text("ship"), resources = text("resources");
        if (base.empty() || faction.empty() || system.empty() || good.empty() || ship.empty() || resources.empty())
            return why = "longest: build\\bench\\texts.tsv has not every kind (flbench texts --install <game folder> writes it)", false;
        // the standing line is "SYSTEM <middle dot> ZONE" (hud2_data.cpp 785-788): the longest system, the record's own zone after it
        const std::string where = hud2state::Utf8(m.where), dot = " \xC2\xB7 ";
        const size_t cut = where.find(dot);
        set("t_name", base), set("t_faction", faction), set("where", Upper(system) + (cut == std::string::npos ? "" : where.substr(cut)));
        set("objective", resources);
        set("man_dest", Upper(base)), set("ship_name", ship), set("loot_name", good), set("launcher", Upper(good));
        for (int i = 0; i < m.nThreats && i < 10; ++i)
            set("threats." + std::to_string(i) + ".name", Upper(base));
        for (int i = 0; i < m.nMarks && i < 4; ++i)
            set("marks." + std::to_string(i) + ".name", Upper(base));
        for (int i = 0; i < m.notice.nItems && i < 4; ++i)
            set("notice.items." + std::to_string(i) + ".name", good);
        return true;
    }
    if (name == "empty")
    {
        for (const char* k : {"n_threats", "n_marks", "n_escorts", "n_ctx", "n_cue", "n_groups", "n_alert_prompts", "list_total", "loot", "enemies"})
            set(k, "0");
        for (const char* k : {"objective", "info", "timer", "event", "place", "where", "eta", "alert", "alert_none", "ungrouped", "launcher", "torpedo"})
            set(k, "");
        set("notice.n_items", "0"), set("notice.alpha", "0"), set("held.0.n", "0"), set("held.0.text", ""), set("held.1.n", "0"), set("held.1.text", "");
        set("missiles", "0"), set("tail", "0"), set("man", "0"), set("ap", "0");
        return true;
    }
    if (name == "full")
    {
        for (int i = 0; i < 10; ++i)
        {
            const std::string p = "threats." + std::to_string(i) + ".";
            set(p + "name", i < m.nThreats ? hud2state::Utf8(m.threats[i].name) : "CONTACT " + std::to_string(i + 1));
            set(p + "dist", std::to_string(400 + 150 * i) + " m"), set(p + "col", std::to_string(hostile));
            set(p + "id", std::to_string(900001 + i)), set(p + "icon", "9");
        }
        set("n_threats", "10");
        for (int i = 0; i < 3; ++i)
        {
            const std::string p = "escorts." + std::to_string(i) + ".";
            if (i >= m.nEscorts)
                set(p + "name", "ESCORT " + std::to_string(i + 1)), set(p + "hull", "0.6");
        }
        set("n_escorts", "3");
        for (int i = m.nCtx; i < 3; ++i)
            set("ctx." + std::to_string(i) + ".label", "CONTEXT " + std::to_string(i + 1)), set("ctx." + std::to_string(i) + ".btn", "2"),
                set("ctx." + std::to_string(i) + ".side", std::to_string(i % 2));
        set("n_ctx", "3");
        for (int i = m.nGroups; i < 3; ++i)
            set("groups." + std::to_string(i), "GROUP " + std::to_string(i + 1)), set("group_num." + std::to_string(i), std::to_string(i + 1));
        set("n_groups", "3");
        for (int h = 0; h < 2; ++h)
        {
            const std::string p = "held." + std::to_string(h) + ".";
            set(p + "text", h ? "RADIATION" : "HULL CRITICAL"), set(p + "none", h ? "LEAVE THE ZONE" : "NO NANOBOTS \xC2\xB7 BREAK OFF");
            set(p + "col", std::to_string(h ? amber : hostile)), set(p + "n", "0"), set(p + "left", "2"), set(p + "side", "1"), set(p + "y_now", "-1");
        }
        if (m.alert.empty())
            alert("SHIELD FAILING", hostile, -1, "NO BATTERIES \xC2\xB7 BREAK OFF", 2);
        return true;
    }
    if (name == "no_shield" || name == "shield_destroyed")
        return set("shield", "-1"), set("shield_up", "1"), true;
    if (name == "shield_break")
        return set("shield", "0"), set("shield_up", "0"), true;
    if (name == "shield_failed")
        return set("shield", "0.08"), set("shield_up", "0"), true;
    if (name == "no_target")
        return set("target", "0"), set("target_id", "0"), set("t_bars", "0"), set("t_mark.on_screen", "0"), true;
    if (name == "hull_1")
        return set("hull", "0.01"), set("shield", "0"), true;
    if (name == "alert_shield")
        return alert("SHIELD FAILING", hostile, -1, "NO BATTERIES \xC2\xB7 BREAK OFF", 2), true;
    if (name == "alert_hull")
        return alert("HULL CRITICAL", hostile, 1, "NO NANOBOTS \xC2\xB7 BREAK OFF", 1), true;
    if (name == "alert_missile")
        return alert("MISSILE INCOMING", hostile, 1, "NO COUNTERMEASURES \xC2\xB7 EVADE", 4), set("missiles", "1"), true;
    if (name == "alert_cruise")
        return alert("CRUISE DISRUPTED", amber, 0, "", 0), true;
    if (name == "alert_radiation")
        return alert("RADIATION", amber, 1, "LEAVE THE ZONE", 0), set("radiation", "1"), true;
    if (name == "alert_cargo")
        return alert("CARGO HOLD FULL", chrome, 0, "NO ROOM FOR LOOT", 0), true;
    if (name == "alert_tractor")
        return alert("TRACTOR FAILURE", chrome, 0, "", 0), true; // (its reason: the game's own words, tractorfail::Shout; not read here)
    if (name == "alert_locked")
        return alert("LOCKED BY THE MISSION", warn, 0, "", 0), set("alert_left", "2.5"), true;
    if (name == "alerts_stacked")
    {
        alert("MISSILE INCOMING", hostile, 1, "NO COUNTERMEASURES \xC2\xB7 EVADE", 4);
        for (int h = 0; h < 2; ++h)
        {
            const std::string p = "held." + std::to_string(h) + ".";
            set(p + "text", h ? "SHIELD FAILING" : "HULL CRITICAL"), set(p + "none", h ? "NO BATTERIES \xC2\xB7 BREAK OFF" : "NO NANOBOTS \xC2\xB7 BREAK OFF");
            set(p + "col", std::to_string(hostile)), set(p + "n", "0"), set(p + "left", "2"), set(p + "side", h ? "-1" : "1"), set(p + "y_now", "-1");
        }
        return true;
    }
    return why = "no generator " + name + " (flbench sweep --gens lists them)", false;
}
} // namespace benchgen
