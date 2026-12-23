// Who made a control: maker.h. The factories CreateIconButton 0x5A0C90, CreateWireControl 0x5A0D00, CreateStaticControl 0x5A0DB0 and
// CreateTextControl 0x5A0E30 open alike (mov eax,[esp+4]; push esi; push 0; push ecx; push class; push eax; call CreateControl): seen
// from CreateControl, the factory's own caller stands 0x18 above the return address (docs\game\menus.md "The menus parked").
#include "maker.h"

#include "flexe.h"
#include "hook.h"
#include "safemem.h"
#include "text.h"

#include <intrin.h>
#include <map>
#include <vector>

#pragma comment(lib, "version.lib") // (a module's product name; nothing else of the logic's needs it)

namespace maker
{
typedef u32(__cdecl* CreateFn)(const char* name, const char* cls, u32 parent, u32 data);
static CreateFn g_orig = nullptr;
static bool g_on = false, g_refused = false;
static std::map<u32, HMODULE> g_made;          // a control made by another module -> that module
static std::map<HMODULE, std::wstring> g_names; // asked once each

static bool FromFactory(u32 ret)
{
    for (hk::Sym* s : {&exe::CreateIconButton, &exe::CreateWireControl, &exe::CreateStaticControl, &exe::CreateTextControl})
        if (s->ok() && ret > s->get() && ret < s->get() + 0x40)
            return true;
    return false;
}

static HMODULE ModuleAt(u32 code)
{
    HMODULE m = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(code)), &m))
        return nullptr;
    return m;
}

static u32 __cdecl CreateHook(const char* name, const char* cls, u32 parent, u32 data)
{
    const u32 ret = static_cast<u32>(reinterpret_cast<uintptr_t>(_ReturnAddress()));
    const u32 above = static_cast<u32>(reinterpret_cast<uintptr_t>(_AddressOfReturnAddress())) + 0x18;
    const u32 ctl = g_orig(name, cls, parent, data);
    if (!ctl || !g_on)
        return ctl;
    u32 caller = ret;
    if (FromFactory(ret) && !safemem::Read(above, &caller, 4))
        caller = 0;
    const HMODULE m = caller ? ModuleAt(caller) : nullptr;
    if (m && m != GetModuleHandleW(nullptr))
        g_made[ctl] = m;
    else
        g_made.erase(ctl); // (the address of a control that is gone, made anew by the game)
    return ctl;
}

void Watch(bool on)
{
    if (on == g_on && (on || !g_refused))
        return;
    g_on = on;
    if (!on)
    {
        if (g_orig)
            hk::PassThrough(reinterpret_cast<void*>(g_orig));
        g_orig = nullptr, g_refused = false;
        g_made.clear(), g_names.clear();
        return;
    }
    if (g_orig || g_refused)
        return;
    // push ebx; push ebp; mov ebp,[esp+10h] (6 bytes, no relative addressing)
    g_orig = reinterpret_cast<CreateFn>(hk::Detour(exe::CreateControl, reinterpret_cast<void*>(CreateHook), 6, "who made a control"));
    g_refused = !g_orig;
}
bool Watching() { return g_on && g_orig; }

static std::wstring NameOf(HMODULE m)
{
    wchar_t path[MAX_PATH] = {};
    if (!GetModuleFileNameW(m, path, MAX_PATH)) // (unloaded since)
        return L"";
    DWORD zero = 0;
    const DWORD n = GetFileVersionInfoSizeW(path, &zero);
    std::vector<char> data(n);
    WORD* lang = nullptr;
    wchar_t* product = nullptr;
    UINT len = 0;
    if (n && GetFileVersionInfoW(path, 0, n, data.data()) &&
        VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&lang), &len) && len >= 4)
    {
        wchar_t key[64];
        swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\ProductName", lang[0], lang[1]);
        if (VerQueryValueW(data.data(), key, reinterpret_cast<void**>(&product), &len) && product && len > 1 && product[0])
            return product;
    }
    const wchar_t* leaf = wcsrchr(path, L'\\');
    std::wstring file = leaf ? leaf + 1 : path;
    const size_t dot = file.rfind(L'.');
    return dot == std::wstring::npos ? file : file.substr(0, dot);
}

std::wstring Of(u32 ctl)
{
    const auto it = g_made.find(ctl);
    if (it == g_made.end())
        return L"";
    const auto known = g_names.find(it->second);
    if (known != g_names.end())
        return known->second;
    return g_names[it->second] = NameOf(it->second);
}

bool ByMod(u32 ctl)
{
    const auto it = g_made.find(ctl);
    if (it == g_made.end())
        return false;
    // (the host and the dev build's logic are two files: FLvibed.dll, FLvibedLogic.dll)
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(it->second, path, MAX_PATH);
    const wchar_t* leaf = wcsrchr(path, L'\\');
    return _wcsnicmp(leaf ? leaf + 1 : path, L"FLvibed", 7) != 0;
}
} // namespace maker
