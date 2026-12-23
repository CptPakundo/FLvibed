// The bench's ONE reader of an install's strings by their id, as the game reads them (core\text.cpp Dlls): ids >> 16 the
// resource DLL (0 resources.dll, then EXE\freelancer.ini [Resources] DLL = in order), ids & 0xFFFF the string in it. Read by
// texts.cpp (the longest texts), madeset.cpp (the live ship's names) and flight\icons_report.cpp (the buttons' hint words).
#pragma once
#include "game/ini.h"
#include "str.h"

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace benchres
{
struct Dlls
{
    std::vector<HMODULE> mods;
    Dlls() = default;
    Dlls(const Dlls&) = delete;
    Dlls& operator=(const Dlls&) = delete;
    ~Dlls()
    {
        for (HMODULE m : mods)
            if (m)
                FreeLibrary(m);
    }
    // the install's DLLs, `exe` its EXE folder ("<install>\EXE\"), `fl` its freelancer.ini as read; false: no resources.dll
    bool Open(const std::string& exe, const std::vector<ini::Section>& fl)
    {
        std::vector<std::string> names = {"resources.dll"};
        for (const ini::Section& s : fl)
            if (s.type == "resources")
                for (const auto& kv : s.kv)
                    if (kv.first == "dll")
                        names.push_back(str::Trim(kv.second.substr(0, kv.second.find(';'))));
        for (const std::string& n : names)
            mods.push_back(LoadLibraryExA((exe + n).c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE));
        return mods[0] != nullptr;
    }
    std::wstring Ids(uint32_t ids) const
    {
        const uint32_t index = ids >> 16;
        if (!ids || index >= mods.size() || !mods[index])
            return L"";
        const wchar_t* p = nullptr; // (buffer size 0: a pointer to the resource itself, its whole length)
        const int n = LoadStringW(mods[index], ids & 0xFFFF, reinterpret_cast<wchar_t*>(&p), 0);
        return n > 0 && p ? std::wstring(p, n) : L"";
    }
};
} // namespace benchres
