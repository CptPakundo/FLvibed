// A system's name as a short line says it: the game's own place lines and offers name it "New York System". Pure: no game header.
// (An install whose words for it end otherwise, another language's or a mod's: its name whole)
#pragma once
#include <string>

namespace systemname
{
inline std::wstring Short(std::wstring name)
{
    const std::wstring word = L" System";
    if (name.size() > word.size() && name.compare(name.size() - word.size(), word.size(), word) == 0)
        name.resize(name.size() - word.size());
    return name;
}
} // namespace systemname
