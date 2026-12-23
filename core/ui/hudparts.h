// THE PARTS OF THE FLIGHT HUD the player can turn off, and the four that can close to their title bar (OW 2065 "Retract to title",
// "Switch any element"). One table: the setting `hud_parts` (its text: the parts that are not ON, "nn:title,chat"), the options page's
// list and HUD 2's frame all read it. A part that is off or closed keeps its place, and nothing moves there (OW 1984-1986, 2000).
// An allow-list: a word the table does not know changes nothing, a part not named is on. Pure: no game, no state.
// THE ONE SWITCH (OW 2427): this list alone turns a part on and off. A setting about the same part says only what it shows, how or when
// (BUTTON HINTS: WHEN USEFUL / ALWAYS; SHIELD AND HULL NUMBERS: WHEN LOW / ALWAYS), never OFF (the old OFFs' files: reset by 0.5.0,
// core\settings_reset.h).
// Not here, and so never off: what answers a press (the target picker, the typing box, the tooltip, the controller's LB layer, the
// autopilot's goals), the warnings' own box (the gauges', other mods') and the subtitles, which are no part of the HUD.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>

namespace hudparts
{
struct Part
{
    const char* key;         // its word in the setting
    const wchar_t* name;     // in the options
    const wchar_t* help;
    const char* elements[2]; // HUD 2's (h2\h2_elements.cpp kElements)
    bool closes = false;     // it has a title bar to close to
    bool classic = false;    // it acts with the game's own HUD too
    // A SECOND FORM in the same row (OW 2427: no second switch; the maintainer, OW 2518: "the player can choose if they want the
    // threat sphere around their own ship, or as an extension above their bottom left targets panel"; OW 2536: the scope above
    // the targets is the default): its word in the setting ("orb:ship") and the two forms' words in the options, the default's
    // first, in ENABLED's place; null: one form
    const char* second = nullptr;
    const wchar_t* forms[2] = {};
    // a row of its own on the options page, over the closed list and not in it: the maintainer looked for this one and found none
    // (21 Dec 2026: "it doesn't have a setting in the options menu"). The same bit of the same setting: one switch still
    bool alone = false;
};
inline constexpr Part kParts[] = {
    {"nn", L"NEURAL NET", L"The objective, your place and the Neural Net's windows.", {"nn"}, true},
    {"card", L"TARGET", L"The selected ship or object.", {"card"}, true},
    {"list", L"TARGET LIST", L"The ships and objects near you.", {"list"}, true},
    {"guns", L"WEAPONS", L"Your guns and launchers with their ammunition.", {"weapons"}, true},
    {"arch", L"SHIP STATUS", L"Shield, hull and speed around your ship.", {"arch"}},
    {"pad", L"SUPPLIES", L"Nanobots, shield batteries, countermeasures and mines.", {"pad"}},
    {"man", L"MANEUVERS", L"Free flight, Goto, Dock and Formation at the top.", {"maneuvers"}},
    {"chat", L"CHAT", L"The chat and comm lines at the side.", {"chat"}},
    {"comm", L"COMM", L"Who speaks to you and what they say, at the top.", {"spoken", "comm"}},
    {"goal", L"NEW OBJECTIVE", L"A new objective's words at the top.", {"objective"}},
    {"aim", L"CROSSHAIR", L"The crosshair and the lead marks of your guns.", {"middle"}},
    {"marks", L"TARGET MARKS", L"The brackets, names and arrows of ships and objects.", {"travel"}},
    {"nav", L"NAVIGATION LINE", L"The line in space to your waypoint or objective. Without it an arrow points there.", {"navline"}, false, false, nullptr, {}, true},
    {"orb", L"THREAT SPHERE", L"Where you are fired at from, and missiles.", {"sphere"}, false, false, "ship", {L"ABOVE TARGETS", L"AROUND SHIP"}},
    {"near", L"ENEMIES NEARBY", L"How many hostile ships are near while you have no target.", {"nearest"}},
    {"scan", L"SENSOR CONTACTS", L"A mark on ships that enter your sensor range.", {"sense"}},
    {"ship", L"YOUR SHIP", L"Your ship's name in calm flight.", {"ownship"}},
    {"note", L"CREDITS AND LOOT", L"Short notices of credits, cargo and loot.", {"notice"}},
    // (new ones last: a part's place is its bit in Mask, which the bench's records hold)
    // NO ELEMENT OF THEIR OWN: core's frame gives these parts' settings on as off (coreframe.cpp, the pad's PadOptions)
    {"nums", L"SHIELD AND HULL NUMBERS", L"Your shield and hull as numbers.", {}},
    {"alerts", L"ALERTS", L"Short warnings such as a full cargo hold, with the button that helps.", {}},
    // (every key in flight that only tells which button does what: the flight's two lanes and, on a controller, the classic HUD's world
    // prompts, legend and badges and the flight modals' row - so on both HUDs. Docked and in windows, the map and menus the row stays
    // the player's prompt_bar: "Docked pages aren't the same as ship flight", OW 2458-2462. A key inside a panel is that panel's)
    {"keys", L"BUTTON HINTS", L"Which button does what in flight.", {"prompts", "moves"}, false, true},
};
inline constexpr int kCount = static_cast<int>(sizeof(kParts) / sizeof(kParts[0]));
static_assert(kCount <= 32, "a part is a bit of Mask's");

struct Mask
{
    uint32_t off = 0, closed = 0;
    uint32_t second = 0; // on, in its second form (Part::second)
};
constexpr bool Same(const char* a, const char* b)
{
    while (*a && *a == *b)
        ++a, ++b;
    return *a == *b;
}
// the part an element belongs to; -1: none, so it is always on
constexpr int PartOf(const char* element)
{
    for (int i = 0; i < kCount; ++i)
        for (const char* e : kParts[i].elements)
            if (e && Same(e, element))
                return i;
    return -1;
}
constexpr bool Has(uint32_t mask, const char* element)
{
    const int i = PartOf(element);
    return i >= 0 && (mask >> i & 1);
}
// a part by its word in the setting: its bit (0: no such part); it is off
constexpr uint32_t Bit(const char* key)
{
    for (int i = 0; i < kCount; ++i)
        if (Same(kParts[i].key, key))
            return 1u << i;
    return 0;
}
constexpr bool Off(const Mask& m, const char* key) { return m.off & Bit(key); }
// the setting's text read
inline Mask Read(const char* s)
{
    Mask m;
    while (s && *s)
    {
        const size_t n = strcspn(s, ", "), word = (std::min)(n, strcspn(s, ":")); // (the brackets: a test includes windows.h first, whose min is a macro)
        const bool title = word < n;
        for (int i = 0; i < kCount; ++i)
            if (strlen(kParts[i].key) == word && !strncmp(kParts[i].key, s, word))
            {
                if (!title)
                    m.off |= 1u << i, m.closed &= ~(1u << i), m.second &= ~(1u << i);
                else if (kParts[i].closes && n == word + 6 && !strncmp(s + word, ":title", 6))
                    m.closed |= 1u << i, m.off &= ~(1u << i);
                else if (kParts[i].second && n == word + 1 + strlen(kParts[i].second) && !strncmp(s + word + 1, kParts[i].second, n - word - 1))
                    m.second |= 1u << i, m.off &= ~(1u << i);
            }
        s += n;
        s += strspn(s, ", ");
    }
    return m;
}
// ... and written
inline std::string Write(const Mask& m)
{
    std::string s;
    for (int i = 0; i < kCount; ++i)
        if ((m.off | m.closed) >> i & 1)
            s += std::string(s.empty() ? "" : ",") + kParts[i].key + (m.off >> i & 1 ? "" : ":title");
        else if ((m.second >> i & 1) && kParts[i].second)
            s += std::string(s.empty() ? "" : ",") + kParts[i].key + ":" + kParts[i].second;
    return s;
}
// ... with the words of the text that this build does not know kept after it, as they were: a part of a newer build, read back by it
// (a rewrite of the setting must not drop them)
inline std::string WriteKeeping(const Mask& m, const char* was)
{
    std::string s = Write(m);
    while (was && *was)
    {
        const size_t n = strcspn(was, ", ");
        const std::string word(was, n);
        if (Write(Read(word.c_str())).empty())
            s += std::string(s.empty() ? "" : ",") + word;
        was += n;
        was += strspn(was, ", ");
    }
    return s;
}
} // namespace hudparts
