// The words of the game's boxes as paragraphs (dialog_screen.h, tutorial_model.h). Pure.
#pragma once
#include "str.h" // (Upper: the one rule of capitals)

#include <algorithm>
#include <cwchar>
#include <string>
#include <vector>

namespace screens
{
// A text's own lines
inline std::vector<std::wstring> LinesOf(const std::wstring& s)
{
    std::vector<std::wstring> out(1);
    for (const wchar_t c : s)
        if (c == L'\n')
            out.emplace_back();
        else if (c != L'\r')
            out.back() += c;
    return out;
}
// The sentences the game's own strings broke by hand for the width of its box, whole again for a box of any width ("... move your mouse in
// the" / "  direction you want to turn.", the text 21940; four such breaks in all of the game's text, 21930, 21940 twice, 21945: each after 73
// letters or more, the line after it set in by a figure space and a hair space, and on in small letters). A line set in after a short one, after
// the end of a sentence or with a capital or a mark at its head is a line of its own, as in a list: its break stays
inline std::vector<std::wstring> Unbroken(const std::vector<std::wstring>& lines)
{
    constexpr size_t kFull = 60; // (a line broken for its box's width is nearly as long as that box is wide)
    std::vector<std::wstring> out;
    size_t before = 0; // the length of the line before, as the game has it
    const auto blank = [](wchar_t c) { return c == L' ' || c == L'\t' || c == 0xA0 || (c >= 0x2000 && c <= 0x200B) || c == 0x3000; };
    for (const std::wstring& s : lines)
    {
        size_t at = 0, end = s.size();
        while (at < s.size() && blank(s[at]))
            ++at;
        while (end > at && blank(s[end - 1]))
            --end;
        const std::wstring words = s.substr(at, end - at); // (none: an empty line)
        const bool goesOn = at && !words.empty() && before >= kFull && !wcschr(L".!?:;", out.back().back()) && str::Upper(words.substr(0, 1)) != words.substr(0, 1);
        if (goesOn)
            out.back() += L" " + words;
        else
            out.push_back(words);
        before = words.size();
    }
    while (!out.empty() && out.back().empty())
        out.pop_back();
    return out;
}
} // namespace screens
