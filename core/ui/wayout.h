// FLvibed - which button of a window leads out of it, by its control's name: the game names it so (Inventory_Close, NewsCloseButton,
// OfferDialogClose2Button, RepairCancelButton), and a mod that builds on its windows after it. Pure: tests\unit\caught_fill_test.cpp.
#pragma once
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

namespace wayout
{
// A control's name in its words: "BtnCCClose" -> Btn, CC, Close; "OfferDialogClose2Button" -> Offer, Dialog, Close, 2, Button
inline std::vector<std::string> Words(const char* name)
{
    std::vector<std::string> out;
    const auto is = [](int (*f)(int), char c) { return f(static_cast<unsigned char>(c)) != 0; };
    for (const char* p = name; *p; ++p)
    {
        if (!is(isalnum, *p))
            continue;
        const char was = p == name ? '\0' : p[-1];
        const bool starts = !is(isalnum, was) || is(isdigit, was) != is(isdigit, *p) || (is(isupper, *p) && (is(islower, was) || is(islower, p[1])));
        if (starts || out.empty())
            out.emplace_back();
        out.back() += static_cast<char>(tolower(static_cast<unsigned char>(*p)));
    }
    return out;
}
// 2 it closes, 1 it cancels, 0 neither. The name's last word says what the button does, what only says that it is one apart: CancelOrder orders,
// NavMapCloseInfocardButton closes something else
inline int Rank(const char* name)
{
    std::vector<std::string> w = Words(name);
    const auto plain = [](const std::string& s) { return s == "button" || s == "btn" || s == "box" || s == "x" || isdigit(static_cast<unsigned char>(s[0])); };
    while (!w.empty() && plain(w.back()))
        w.pop_back();
    return w.empty() ? 0 : w.back() == "close" ? 2 : w.back() == "cancel" ? 1 : 0;
}
} // namespace wayout
