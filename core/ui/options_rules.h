// FLvibed - the options page's rules, pure: no game call, so tests\unit\options_rules_test.cpp runs the code the page runs (docs\UI_OPTIONS.md 6).
// What a head row reads from its keys, what acting on it writes, what lists under YOU CHANGED, which preset word a bundle's rows make, how the rows' words
// name a button. core\ui\options_page.cpp holds the drawing and the reads; every decision about those stays here.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace optrules
{
// Held direction: the first repeat, then eight a second.
constexpr float kRepeatFirst = 0.4f, kRepeatNext = 0.125f;

// Two registry values the same? Numbers compare as numbers ("1" == "1.0", "0.35" == "0.350000").
inline bool SameValue(const std::string& a, const std::string& b)
{
    if (a == b)
        return true;
    char* ea = nullptr;
    char* eb = nullptr;
    const double da = strtod(a.c_str(), &ea), db = strtod(b.c_str(), &eb);
    if (ea == a.c_str() || eb == b.c_str() || *ea || *eb)
        return false; // not both numbers
    return std::fabs(da - db) < 1e-6 * std::max(1.0, std::fabs(da));
}

// ------------------------------------------------------------------ the head row
enum class Head : int
{
    Enabled,
    Disabled,
    DisabledAtNextStart, // off, the feature runs until the next start
    EnabledAtNextStart,  // on, the feature was off at this start
    Stopped              // a fault stopped it: nothing to set until the game restarts
};

struct HeadKeys
{
    bool twoKeys = false; // a live switch beside the module row: Subtitles, HUD 2
    bool live = false;    // that switch is on
    bool want = false;    // the [Modules] row: what the next start runs
    bool running = false; // what this start runs (hostcalls ModuleOn)
    bool fault = false;   // its slot stopped after a fault
};

// A two-key head reads ENABLED only with both keys on, and its off acts at once: it never waits for a start going off, and a saved mix reads DISABLED.
inline Head HeadState(const HeadKeys& k)
{
    if (k.running && k.fault)
        return Head::Stopped;
    const bool on = k.want && (!k.twoKeys || k.live);
    if (k.twoKeys)
        return !on ? Head::Disabled : k.running ? Head::Enabled : Head::EnabledAtNextStart;
    if (k.running)
        return on ? Head::Enabled : Head::DisabledAtNextStart;
    return on ? Head::EnabledAtNextStart : Head::Disabled;
}

// The tab's amber mark: the row differs from what is running, so a restart is what the player waits for.
inline bool Waits(Head h) { return h == Head::DisabledAtNextStart || h == Head::EnabledAtNextStart; }
// The rows under a head are live only with it ENABLED; every other state dims them.
inline bool RowsLive(Head h) { return h == Head::Enabled; }
// Whether a row does something on the HUD that is on now (ui_meta.h Row::acts): one that does not is grey and says why. `cues`: the cues run on the
// game's own HUD too (classic_cues; hudrows::CuesOn, what the cues themselves ask).
inline bool Acts(const char* acts, bool hud2, bool cues)
{
    return !acts || hud2 || (cues && std::string_view(acts) == "cues");
}
// A stopped head has no box and takes no input.
inline bool Takes(Head h) { return h != Head::Stopped; }

// What acting on a head writes.
struct HeadPlan
{
    bool ask = false;             // the Controller going off asks first: nothing else is set
    bool setLive = false, live = false;
    bool setModule = false, module = false;
    bool subtitlesStayLoaded = false; // the other side of the rule below: the Subtitles row on, `enabled` off
    bool moduleStays = false;         // HUD 2 going off: its live key alone, the module row is not written
};

enum class Feature : int
{
    Subtitles,
    Controller,
    Hud2, // the HUD module's head, HUD 2 (hud_style beside [Modules] hud)
    Other
};

// FLvibed starts only with the Subtitles or the Controller module on. A player who disables both keeps the Subtitles module loaded with `enabled` 0: nothing shows, every
// gate in the subtitles' display reads `enabled`, and the head reads DISABLED. `otherWant`: the other of the two rows. `confirmed`: the Controller's dialog was answered.
inline HeadPlan PlanHead(Feature feature, bool twoKeys, bool turnOn, bool otherWant, bool confirmed)
{
    HeadPlan p;
    if (feature == Feature::Controller && !turnOn && !confirmed)
    {
        p.ask = true;
        return p;
    }
    p.setLive = twoKeys;
    p.live = turnOn;
    p.setModule = true;
    p.module = turnOn;
    // HUD 2's head switches HUD 2 only (the maintainer's answer of 13 Nov 2026, card N11): its off writes hud_style 0 and leaves the HUD module running,
    // so the classic HUD's extras it keeps stay live; its on also turns the module on, which HUD 2 needs. The module itself has its own row.
    if (feature == Feature::Hud2 && !turnOn)
        p.setModule = false, p.moduleStays = true;
    if (!turnOn && !otherWant)
    {
        if (feature == Feature::Subtitles)
            p.setModule = false;
        else if (feature == Feature::Controller)
            p.subtitlesStayLoaded = true;
    }
    return p;
}

// ------------------------------------------------------------------ YOU CHANGED
// A hidden row away from its default comes back on its tab. A member of a preset or bundle that reads a named word stays out: the player chose the word, and its row says so.
inline bool ListChanged(bool hidden, bool differs, bool namedByPreset) { return hidden && differs && !namedByPreset; }

// A picker with fewer than two words offers no choice: the row stays off the page and out of YOU CHANGED, Show all settings
// or not, and its setting keeps its value (the file and `set` still reach it). It returns by itself once the spec gives it a
// second word. (No row of the spec's is one now.)
inline bool OffersChoice(bool picker, int optionCount) { return !picker || optionCount >= 2; }

// A row under a parent (the spec's `parent`) is greyed while the parent is off: with `parentOn` (a registry value) while
// the parent holds any other value, else while the parent is zero.
inline bool ParentOff(const std::string& parentValue, const char* parentOn)
{
    const double v = atof(parentValue.c_str());
    return parentOn ? v != atof(parentOn) : v == 0;
}

// A head is away from its default when its [Modules] row is, or the live switch beside it (`twoKeys`: `live`, else read as nothing).
inline bool HeadChanged(const std::string& wanted, const std::string& wantedUsual, bool twoKeys, const std::string& live, const std::string& liveUsual)
{
    return !SameValue(wanted, wantedUsual) || (twoKeys && !SameValue(live, liveUsual));
}

// ------------------------------------------------------------------ presets and bundles
// The option a preset row reads: the first preset whose every member holds its value, else `custom`. `chosen` >= 0: a real row names its preset, only that one can match.
// A member no module owns right now cannot be set, so it does not decide. A preset with no member owned at all (its modules off) reads the file's values, as
// every row of a module that is off does: CUSTOM there named no choice the player made (audit 109_ 2b). get(member) -> the value, has(member) -> owned.
template <class Preset, class Get, class Has>
int PresetWord(const Preset* presets, int count, int custom, int chosen, Get get, Has has)
{
    for (int i = 0; i < count && i < custom; ++i)
    {
        if (chosen >= 0 && chosen != i)
            continue;
        bool any = false, all = true;
        for (int m = 0; m < presets[i].count && all; ++m)
        {
            if (!has(presets[i].values[m]))
                continue;
            any = true;
            all = SameValue(get(presets[i].values[m]), presets[i].values[m].value);
        }
        for (int m = 0; !any && m < presets[i].count && all; ++m)
            all = SameValue(get(presets[i].values[m]), presets[i].values[m].value);
        if (all && presets[i].count > 0)
            return i;
    }
    return custom;
}

// ------------------------------------------------------------------ button names in words
enum Family : int // glyphs::Family's order
{
    Xbox,
    PlayStation,
    Nintendo,
    Steam
};

// A face button in the family's words, positional as glyphs::Id (A south, B east, X west, Y north).
inline const char* FaceName(char button, int family)
{
    static const char* const kPlayStation[] = {"Cross", "Circle", "Square", "Triangle"};
    static const char* const kNintendo[] = {"B", "A", "Y", "X"};
    static const char* const kPlain[] = {"A", "B", "X", "Y"};
    const int i = button == 'A' ? 0 : button == 'B' ? 1 : button == 'X' ? 2 : 3;
    return family == PlayStation ? kPlayStation[i] : family == Nintendo ? kNintendo[i] : kPlain[i];
}

// The spec's "{A}" "{B}" "{X}" "{Y}" in the family's words; `pad` false: {A} is the Enter key, what opens a row on the keyboard. `upper`: the words of a value.
inline std::string ExpandButtons(const std::string& text, int family, bool pad, bool upper)
{
    std::string out;
    for (size_t i = 0; i < text.size(); ++i)
    {
        const char b = i + 2 < text.size() && text[i] == '{' && text[i + 2] == '}' ? text[i + 1] : 0;
        if (b != 'A' && b != 'B' && b != 'X' && b != 'Y')
        {
            out += text[i];
            continue;
        }
        std::string word = b == 'A' && !pad ? "Enter" : FaceName(b, family);
        if (upper)
            for (char& c : word)
                c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
        out += word;
        i += 2;
    }
    return out;
}

// ------------------------------------------------------------------ leaving a tab (docs\design\settings.md 6.6, as the game's own pages)
// Leaving a tab with changes, for another tab, the page's end or a page of the game, asks first. The first card never asks: its one way out keeps.
inline bool AsksOnLeave(bool changed, bool card) { return changed && !card; }

// A value that reads `now`, looked at after a write of the page's own (`ownWrite`) or after another hand's: `back` is where CANCEL and REVERT
// take it, `players` whether the player's change stands in it. Another hand's change moves `back` along, unless the player's stands.
inline void LookAt(const std::string& now, bool ownWrite, std::string& back, bool& players)
{
    if (ownWrite || players)
        players = !SameValue(now, back);
    else
        back = now;
}

// What the question is told this frame. KEEP stands left (answer 0) and has the focus; B and Esc are REVERT and go on, as the game's own Esc on its question does.
enum class LeaveAnswer
{
    None,
    Keep,
    Revert
};
inline LeaveAnswer AnswerOf(bool back, bool accept, int focus)
{
    return back ? LeaveAnswer::Revert : !accept ? LeaveAnswer::None : focus == 0 ? LeaveAnswer::Keep : LeaveAnswer::Revert;
}

// What the page says while files do not take what the player kept (core\settings_owed.h); "" for none.
inline std::string OwedWords(const std::vector<std::string>& files)
{
    std::string s;
    for (size_t i = 0; i < files.size(); ++i)
        s += (i == 0 ? "" : i + 1 == files.size() ? " and " : ", ") + files[i];
    return s.empty() ? s : s + " cannot be written. Your changes hold until the game closes.";
}

// The open page rebuilds its entries (options_page.cpp Update; 9c15e876): the settings bus's generation moved (a change from
// elsewhere), or Show all settings differs from the value the page was built with (the debug channel's `set` and `config
// reload` write the registry without the bus). `showAdvanced` is asked only when the generation stayed.
template <class ShowAdvanced>
bool Rebuild(unsigned gen, unsigned builtGen, ShowAdvanced showAdvanced, bool builtAdvanced)
{
    return gen != builtGen || showAdvanced() != builtAdvanced;
}

// Where the row in hand stands after its list was built anew (`count` rows, `is`(i): row i is it): rows that came or went above it move it, and
// the next press is for it all the same. Gone: the place it had. (`was` is asked first: nothing moved, as nearly always)
template <class Is>
int PlaceOf(int count, int was, Is is)
{
    if (was >= 0 && was < count && is(was))
        return was;
    for (int i = 0; i < count; ++i)
        if (is(i))
            return i;
    return was;
}
// ... and the row at the list's top that leaves the one in hand where it stood on the screen, `down` under the top, `high`(i) row i's height in the
// same measure: exact where its rows are of one height, else as near as whole rows come. (The list clamps it to the room it has.)
template <class High>
int TopFor(int hand, float down, High high)
{
    int top = hand;
    for (float h = 0; top > 0 && h + high(top - 1) / 2 <= down; --top)
        h += high(top - 1);
    return top;
}
// A list whose rows came or went under a pointer that stands still: another row may lie under it than the one that is lit. A press there takes that
// row in hand and changes nothing; the next one is for it.
struct BuiltAnew
{
    bool on = false; // (the pointer's own move, the wheel's, a key's or the pad's to another row: off, the player has looked)
    bool OnlyTakes(int hit, int hand)
    {
        const bool was = on;
        return on = false, was && hit != hand;
    }
};
} // namespace optrules
