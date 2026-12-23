// Who speaks, as rows: a name is never cut and never stands in the picture beside it (display.cpp). Pure: tests\unit\name_lines_test.cpp.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace namelines
{
// The rows of a "name \x00B7 faction" speaker: one where it stands whole (and `apart` does not ask for the two parts on rows of their own), else the
// name, then the faction; a part too long for one row goes on at its words. `fits(row)`: the row stands whole in its room, at the smallest size the
// fit rule lets it have. A single word wider than the room stays one row.
template <class Fits>
std::vector<std::wstring> Rows(const std::wstring& speaker, bool apart, Fits fits)
{
    const size_t dot = speaker.find(L" \x00B7 ");
    if (dot == std::wstring::npos ? fits(speaker) : !apart && fits(speaker))
        return {speaker};
    std::vector<std::wstring> parts{speaker.substr(0, dot)}, out;
    if (dot != std::wstring::npos)
        parts.push_back(speaker.substr(dot + 3));
    for (const std::wstring& part : parts)
    {
        std::wstring row;
        for (size_t at = 0; at < part.size();)
        {
            const size_t end = std::min(part.find(L' ', at), part.size());
            const std::wstring word = part.substr(at, end - at), next = row.empty() ? word : row + L" " + word;
            if (!row.empty() && !fits(next))
                out.push_back(row), row = word;
            else
                row = next;
            at = end + 1;
        }
        if (!row.empty())
            out.push_back(row);
    }
    return out;
}

// The top panel with its tab (space_narrow 5), widths: the body as wide as its rows ask (`rows`, sides counted) and never narrower than what the tab
// holds (`names`: the names, the picture beside them, sides); a body hardly wider than the tab (no room for the step's chamfers) is one
// rectangle with it where that fits the tab's room, else it makes room for the step (no wider than its most: then the tab is narrower).
struct Widths
{
    float body = 0, tab = 0;
};
inline Widths Panel(float rows, float names, float tabRoom, float most, float chamfer)
{
    Widths w;
    w.tab = std::min(names, tabRoom);
    w.body = std::max(rows, std::min(w.tab, most));
    if (const float step = 2 * chamfer + 1; w.body < w.tab + step)
    {
        if (w.body <= tabRoom)
            w.tab = w.body;
        else
            w.body = std::max(w.body, std::min(w.tab + step, most)), w.tab = std::min(w.tab, w.body - step);
    }
    return w;
}
} // namespace namelines
