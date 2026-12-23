// The layout card tells the truth (audit 164_ bundle 3 idea 2, step 1): the options page's layout card and the docs read the
// bind tables (core\ui_meta.h, from docs\data\UI_SPEC.json); the pad in flight runs presets::Effective of the same tables through
// presets::Dispatcher, and controller_flight.cpp acts on the events (Apply), on held-kind actions (Dispatcher::Held) and on
// the axes (AxisOf). This test holds the two together, the maintainer's pad rule: an input must never fire an unexpected action.
//  1. Every row of every flight table (each preset, under the autopilot, weapon_groups 0 / 1 / 2, Y swapped or not, holds as
//     toggles or not), pressed as its slot says (a tap, a hold past kHoldSec, a double tap), fires that action and no other.
//  2. Every action a flight table names is one the flight code acts on (its name in controller_flight.cpp / controller.cpp):
//     a row the card shows with nothing behind it fails.
//  3. The rows that are no plain press (ReadPadFrame: the sticks are axes; ACE's triggers the throttle lever, their binds run at
//     full pull: presets_test.cpp) are listed by kAxisRows; a change there fails until the list says what the card's row does.
// The shared situations' tables (common.dealers / menus / rooms / map / text) are docs only today: no code reads them (the
// pages' own pad: tests\unit\pagewalk_test.cpp).
#include "test.h"
#include "ui/presets.h"
#include "ui_meta.h"

#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
using presets::Action;

// The events of one press pattern on `btn`: `downs` presses of `len` frames, `gap` frames apart, then 0.6 s of nothing.
std::vector<presets::Event> Run(const presets::Table& t, glyphs::Id btn, int downs, int len, int gap, bool toggles)
{
    presets::Dispatcher d;
    const presets::Feel feel = presets::FeelOf(toggles);
    std::vector<presets::Event> all;
    const int frames = downs * (len + gap) + 36;
    for (int f = 0; f < frames; ++f)
    {
        bool down[glyphs::kAllCount] = {};
        const int in = f % (len + gap);
        down[btn] = f < downs * (len + gap) && in < len;
        std::vector<presets::Event> ev;
        d.Update(1.0f / 60, t, down, ev, feel);
        all.insert(all.end(), ev.begin(), ev.end());
    }
    return all;
}

// The enum's name of an action from the spec's ("target_smart" -> "TargetSmart", "fire_group1" -> "FireGroup1").
std::string EnumName(const char* spec)
{
    std::string s;
    bool up = true;
    for (const char* c = spec; *c; ++c)
    {
        if (*c == '_')
        {
            up = true;
            continue;
        }
        s += up && *c >= 'a' && *c <= 'z' ? static_cast<char>(*c - 'a' + 'A') : *c;
        up = false;
    }
    return s;
}

// The rows that are no plain press, and what the pad does there (controller_flight.cpp ReadPadFrame). The card
// shows the table's words for them.
struct AxisRow
{
    const char* table;
    glyphs::Id btn;
    const char* does;
};
const AxisRow kAxisRows[] = {
    {"*", glyphs::LS, "a stick: its row's axis action (steer / throttle / strafe / aim) by AxisOf, or nothing"},
    {"*", glyphs::RS, "a stick: as LS"},
    // ACE's triggers are the throttle lever: RT up and afterburner at full pull (> 0.95), LT down and reverse at full pull.
    // The card's rows say RT "throttle" / hold "afterburner" and LT "reverse": the hold is a full pull, and LT's throttle-down
    // is not on the card (a wording for the card waits on a design decision: class B, audit 167_).
    {"ACE", glyphs::RT, "throttle up; afterburner at full pull (the card: hold)"},
    {"ACE", glyphs::LT, "throttle down; reverse at full pull (the card: reverse)"},
};

bool AxisRowOf(const char* table, glyphs::Id btn)
{
    for (const AxisRow& r : kAxisRows)
        if (r.btn == btn && (r.table[0] == '*' || !strcmp(r.table, table)))
            return true;
    return false;
}

std::string ReadFile(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}
} // namespace

void Test_bindtable()
{
    struct Named
    {
        const char* name;
        int preset; // -1: under the autopilot (EffectiveAp of FREELANCER's groups)
    };
    const Named tables[] = {{"FREELANCER", presets::FREELANCER}, {"ACE", presets::ACE},
                            {"AP/FREELANCER", -1 - presets::FREELANCER}, {"AP/ACE", -1 - presets::ACE}};
    std::set<int> named; // every action a flight table names
    int rows = 0, axisRows = 0;
    for (const Named& n : tables)
        for (int groups = 0; groups <= 2; ++groups)
            for (const bool swap : {false, true})
                for (const bool toggles : {false, true})
                {
                    const presets::Table t = n.preset >= 0 ? presets::Effective(n.preset, groups, swap) : presets::EffectiveAp(-1 - n.preset, groups);
                    for (int b = 0; b < glyphs::kAllCount; ++b)
                    {
                        const glyphs::Id btn = static_cast<glyphs::Id>(b);
                        const presets::Binding& bind = t.b[b];
                        const Action slot[3] = {bind.tap, bind.hold, bind.dbl};
                        for (const Action a : slot)
                            if (a != Action::None)
                                named.insert(static_cast<int>(a));
                        const bool aceTriggers = t.b[glyphs::RT].tap == Action::Throttle && (btn == glyphs::RT || btn == glyphs::LT);
                        if (btn == glyphs::LS || btn == glyphs::RS || aceTriggers)
                        {
                            // (rule 3: the list says what it does)
                            const bool any = bind.tap != Action::None || bind.hold != Action::None || bind.dbl != Action::None;
                            if (any && !AxisRowOf(n.preset >= 0 ? n.name : "AP", btn))
                            {
                                printf("  bindtable: %s %s: a row that is no plain press, not in kAxisRows\n", n.name, glyphs::Name(btn));
                                CHECK(!"an axis row with no word of what it does");
                            }
                            axisRows += any;
                            continue;
                        }
                        // rule 1: each slot fires its action and nothing else
                        struct Pattern
                        {
                            const char* name;
                            Action want;
                            int downs, len, gap;
                        } const pats[] = {{"tap", bind.tap, 1, 6, 6}, {"hold", bind.hold, 1, 48, 6}, {"dbl", bind.dbl, 2, 6, 6}};
                        for (const Pattern& p : pats)
                        {
                            if (p.want == Action::None)
                                continue;
                            ++rows;
                            const std::vector<presets::Event> ev = Run(t, btn, p.downs, p.len, p.gap, toggles);
                            bool fired = false, other = false;
                            for (const presets::Event& e : ev)
                            {
                                fired = fired || (e.action == p.want && e.phase != presets::Phase::HoldEnd);
                                other = other || e.action != p.want;
                            }
                            if (!fired || other)
                                printf("  bindtable: %s groups %d swap %d toggles %d: %s %s (%s) %s\n", n.name, groups, swap, toggles,
                                       glyphs::Name(btn), p.name, presets::ActionName(p.want), !fired ? "never fires" : "fires another action too");
                            CHECK(fired && !other); // (a layout row that does not do what the card says)
                        }
                    }
                }
    CHECK(rows > 300 && axisRows > 0);

    // rule 2: every action the tables name is one the flight code acts on
    const std::string root = g_test.fixtures + "\\..\\..\\..\\modules\\controller\\src\\impl\\";
    const std::string code = ReadFile(root + "controller_flight.cpp") + ReadFile(root + "controller.cpp");
    CHECK(code.size() > 10000); // (the sources are there: a test run from the repository's build folder)
    for (const int a : named)
    {
        const Action act = static_cast<Action>(a);
        const std::string e = "Action::" + EnumName(presets::ActionName(act));
        const bool consumed = code.find("case " + e + ":") != std::string::npos || code.find("Held(presets::" + e + ")") != std::string::npos ||
                              (presets::IsAxis(act) && code.find(e) != std::string::npos);
        if (!consumed)
            printf("  bindtable: %s is on the card, and the flight code never acts on it\n", presets::ActionName(act));
        CHECK(consumed); // (a bound action with nothing behind it)
    }
    // the maintainer's ACE answer (4 Dec 22:06, decided ctrl.ace.cruise): cruise on R3 tap (rear view stays R3 hold), the
    // D-pad's left the countermeasure again - no supply loses its D-pad arm in a shipped preset
    {
        const presets::Table ace = presets::Effective(presets::ACE, 0, false);
        CHECK(ace.b[glyphs::R3].tap == Action::Cruise && ace.b[glyphs::R3].hold == Action::Rear && ace.b[glyphs::DL].tap == Action::Cm);
        for (const int p : {presets::FREELANCER, presets::ACE})
        {
            const presets::Table t = presets::Effective(p, 0, false);
            for (const Action s : {Action::Nanobot, Action::Battery, Action::Cm, Action::Mine})
                CHECK(t.b[glyphs::DU].tap == s || t.b[glyphs::DD].tap == s || t.b[glyphs::DL].tap == s || t.b[glyphs::DR].tap == s);
        }
    }
}
