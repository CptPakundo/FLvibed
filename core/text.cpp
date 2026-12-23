// Reads Freelancer's string resources by ids through the game's resource DLLs, as wide text or UTF-8.
#include "text.h"

#include "game/choices/choices.h"
#include "str.h"

#include <vector>

namespace text
{
static const std::vector<HMODULE>& Dlls()
{
    // Resource DLL index = ids >> 16: 0 = resources.dll, then freelancer.ini [Resources] order.
    static std::vector<HMODULE> dlls;
    static bool loaded = false;
    if (!loaded)
    {
        loaded = true;
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::string dir = exe;
        dir = dir.substr(0, dir.find_last_of("\\/") + 1);
        std::vector<std::string> files = {"resources.dll"};
        char ini[4096];
        const auto asChosen = [&dir](const std::string& name) { // the file the game itself is given for this name
            const std::string own = dir + name, other = choices::FileFor(own.c_str());
            return other.empty() ? own : other;
        };
        GetPrivateProfileSectionA("Resources", ini, sizeof(ini), asChosen("freelancer.ini").c_str());
        for (const char* p = ini; *p; p += strlen(p) + 1)
        {
            std::string kv = p;
            const size_t eq = kv.find('=');
            if (eq == std::string::npos || _stricmp(kv.substr(0, kv.find_first_of(" \t=")).c_str(), "DLL") != 0)
                continue;
            std::string v = kv.substr(eq + 1);
            v = v.substr(0, v.find(';'));
            v.erase(0, v.find_first_not_of(" \t"));
            v.erase(v.find_last_not_of(" \t") + 1);
            files.push_back(v);
        }
        for (const std::string& n : files)
            dlls.push_back(LoadLibraryExA(asChosen(n).c_str(),nullptr, LOAD_LIBRARY_AS_DATAFILE));
    }
    return dlls;
}

std::wstring Ids(u32 ids)
{
    const std::vector<HMODULE>& dlls = Dlls();
    const u32 index = ids >> 16;
    if (!ids || index >= dlls.size() || !dlls[index])
        return L"";
    wchar_t w[1024];
    const int n = LoadStringW(dlls[index], ids & 0xFFFF, w, 1024);
    return n > 0 ? std::wstring(w, n) : L"";
}

std::string Utf8(const std::wstring& w) { return str::Narrow(w); }

std::string IdsUtf8(u32 ids) { return Utf8(Ids(ids)); }

std::wstring InfoCard(u32 ids)
{
    const std::vector<HMODULE>& dlls = Dlls();
    const u32 index = ids >> 16;
    if (!ids || index >= dlls.size() || !dlls[index])
        return L"";
    HRSRC r = FindResourceW(dlls[index], MAKEINTRESOURCEW(ids & 0xFFFF), MAKEINTRESOURCEW(23));
    HGLOBAL g = r ? LoadResource(dlls[index], r) : nullptr;
    const wchar_t* p = g ? static_cast<const wchar_t*>(LockResource(g)) : nullptr;
    if (!p)
        return Ids(ids); // (some cards are plain strings)
    const size_t n = SizeofResource(dlls[index], r) / sizeof(wchar_t);
    std::wstring xml(p, n);
    if (!xml.empty() && xml[0] == 0xFEFF)
        xml.erase(0, 1);
    return InfoCardText(xml);
}
} // namespace text
