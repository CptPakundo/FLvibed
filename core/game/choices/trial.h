// FLvibed - the picks that can keep the game from starting (table.h Choice `trial`), as the line of text a start leaves behind
// ("renderer=plain,filter=8"), and the two ways back from them: a start that failed takes every one of them back, the player's word on the
// picture (`asks`) only the ones it was about. Kept and run by core\host\chosen.cpp. Pure; unit test: tests\unit\choices_table_test.cpp.
#pragma once
#include "game/choices/table.h"

namespace choices
{
constexpr const char* kAsSetUp = "-"; // none of them

// "id=value" in such a text, "" none: as installed.
inline std::string PartOf(const std::string& text, const std::string& id)
{
    for (const std::string& p : Split(text, ","))
        if (p.compare(0, id.size() + 1, id + "=") == 0)
            return p;
    return "";
}
// The value it stands on, kInstalled where the text has none.
inline int TrialValue(const Choice& c, const std::string& text)
{
    const std::string p = PartOf(text, c.id);
    return p.empty() ? kInstalled : c.ValueOf(p.substr(c.id.size() + 1));
}

// `inForce`: this start runs the choice's pick. One that waits says nothing of this start: it stands as the last good one had it.
typedef std::function<bool(size_t)> InForce;
inline std::string TrialText(const std::vector<Choice>& all, const std::vector<int>& picks, const std::string& good, const InForce& inForce)
{
    std::string out;
    for (size_t c = 0; c < all.size(); ++c)
        if (all[c].trial)
            if (const std::string p = !inForce(c) ? PartOf(good, all[c].id) : picks[c] >= 0 ? all[c].id + "=" + all[c].values[picks[c]].id : ""; !p.empty())
                out += (out.empty() ? "" : ",") + p;
    return out.empty() ? kAsSetUp : out;
}

// Every trial pick as `text` has it: the start itself failed.
inline void TakeTrial(const std::vector<Choice>& all, const std::string& text, const InForce& inForce, std::vector<int>& picks)
{
    for (size_t c = 0; c < all.size(); ++c)
        if (all[c].trial && inForce(c))
            picks[c] = TrialValue(all[c], text);
}

// The choices the player is asked about: those whose picture he alone can judge and that are not as they were.
inline std::vector<size_t> AskedOf(const std::vector<Choice>& all, const std::string& before, const std::string& now, const InForce& inForce)
{
    std::vector<size_t> out;
    for (size_t c = 0; c < all.size(); ++c)
        if (all[c].asks && inForce(c) && PartOf(before, all[c].id) != PartOf(now, all[c].id))
            out.push_back(c);
    return out;
}
// ... and those alone as `text` has them: his word was about no other.
inline void TakeBack(const std::vector<Choice>& all, const std::vector<size_t>& asked, const std::string& text, std::vector<int>& picks)
{
    for (const size_t c : asked)
        picks[c] = TrialValue(all[c], text);
}

// In words, for the log, the question and the notice: "Display mode: Windowed; Refresh rate: as installed".
inline std::string InWords(const std::vector<Choice>& all, const std::vector<size_t>& which, const std::string& text)
{
    std::string out;
    for (const size_t c : which)
    {
        const int v = TrialValue(all[c], text);
        out += (out.empty() ? "" : "; ") + all[c].name + ": " + (v < 0 ? "as installed" : all[c].values[static_cast<size_t>(v)].name);
    }
    return out;
}
// ... all that such a text names.
inline std::string InWords(const std::vector<Choice>& all, const std::string& text)
{
    std::vector<size_t> which;
    for (size_t c = 0; c < all.size(); ++c)
        if (TrialValue(all[c], text) >= 0)
            which.push_back(c);
    return which.empty() ? "the installed settings" : InWords(all, which, text);
}
} // namespace choices
