// The player's keys, from the game's live key map (gamekeys.h).
#include "gamekeys.h"

#include "fl.h"
#include "clock.h"
#include "flexe.h"
#include "game/hostcalls.h"
#include "settings_bus.h"
#include "ui/keycap_name.h"
#include "ui/views.h"

#include <windows.h>

#include <algorithm>
#include <map>

namespace gamekeys
{
static std::map<int, std::wstring> g_keys; // command -> its first key's name
static std::map<int, int> g_vks;           // ... and that key
static u32 g_at = 0;
static u32 g_changed = 0;
static int g_fireVk[32] = {}, g_fireVkN = 0; // the fire commands' keys (FirePressed)
struct RawKey
{
    int cmd, vk;
    u32 mods;
};
// The keymap's (command, first key) pairs (guarded: no C++ objects in this frame); returns the count.
static int ReadKeymap(RawKey* out, int max)
{
    int n = 0;
    __try
    {
        const u32 sentinel = Mem<u32>(exe::KeyCommands);
        u32 node = sentinel ? Mem<u32>(sentinel) : 0;
        for (int guard = 0; node && node != sentinel && guard < 1000 && n < max; ++guard, node = Mem<u32>(node))
        {
            const u32 entry = node + 8;
            const u32 begin = Mem<u32>(entry + 0x14), end = Mem<u32>(entry + 0x18);
            if (!begin || end <= begin || end - begin > 64 * 8)
                continue;
            out[n++] = {Mem<int>(entry), Mem<int>(begin), Mem<u32>(begin + 4)};
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return n;
}
void Fresh(unsigned ms)
{
    const u32 now = flclock::WallMs();
    if (now - g_at < ms && !g_keys.empty())
        return;
    g_at = now;
    std::map<int, std::wstring> was;
    was.swap(g_keys), g_vks.clear();
    if (!exe::KeyCommands.ok())
        return;
    static RawKey raw[512];
    const int n = ReadKeymap(raw, 512);
    g_fireVkN = 0;
    for (int i = 0; i < n; ++i)
    {
        if (g_keys.find(raw[i].cmd) == g_keys.end())
            g_keys[raw[i].cmd] = keycapname::KeyName(raw[i].vk, raw[i].mods), g_vks[raw[i].cmd] = raw[i].vk;
        const int c = raw[i].cmd;
        const bool fire = (c >= fl::USER_FIRE_WEAPON1 && c <= fl::USER_FIRE_WEAPON_GROUP6) || c == fl::USER_FIRE_FORWARD ||
                          c == fl::USER_LAUNCH_MISSILES || c == fl::USER_LAUNCH_MINES ||
                          c == fl::USER_LAUNCH_COUNTERMEASURES || c == fl::USER_LAUNCH_TORPEDOS ||
                          c == fl::USER_LAUNCH_CRUISE_DISRUPTORS || c == fl::USER_FIRE_WEAPONS;
        const int vk = raw[i].vk == -1 ? VK_LBUTTON : raw[i].vk == -2 ? VK_RBUTTON : raw[i].vk == -3 ? VK_MBUTTON : raw[i].vk;
        if (fire && vk > 0 && vk < 256 && g_fireVkN < 32)
            g_fireVk[g_fireVkN++] = vk;
    }
    if (was != g_keys)
        ++g_changed;
}
static void Refresh() { Fresh(5000); }
u32 Changed()
{
    Refresh();
    return g_changed;
}
bool FirePressed()
{
    static bool was[32] = {};
    Refresh();
    DWORD pid = 0;
    const HWND fg = GetForegroundWindow();
    if (fg)
        GetWindowThreadProcessId(fg, &pid);
    const bool front = pid == GetCurrentProcessId();
    bool pressed = false;
    for (int i = 0; i < 32; ++i)
    {
        const bool down = front && i < g_fireVkN && (GetAsyncKeyState(g_fireVk[i]) & 0x8000) != 0;
        pressed |= down && !was[i];
        was[i] = down;
    }
    return pressed;
}
std::wstring Of(int cmd)
{
    Refresh();
    const auto it = g_keys.find(cmd);
    return it == g_keys.end() ? L"" : it->second;
}
std::wstring Word(int cmd, int vk)
{
    const std::wstring bound = cmd >= 0 ? Of(cmd) : L"";
    return bound.empty() ? keycapname::KeyName(vk, 0) : bound;
}
std::wstring Autopilot()
{
    const SettingsBus* bus = hostcalls::g.GetSettingsBus ? hostcalls::g.GetSettingsBus() : nullptr;
    char v[32] = {};
    if (!bus || !bus->Get || !bus->Get("Controller", "autopilot_key", v, sizeof(v)) || !v[0])
        strcpy_s(v, *views::ApKeyName() ? views::ApKeyName() : "K"); // (the controller off: the row is in its file, read by the bar button)
    std::wstring s;
    for (const char* p = v; *p; ++p)
        s += static_cast<wchar_t>(toupper(static_cast<unsigned char>(*p)));
    return s;
}
int Vk(int cmd, int vk)
{
    Refresh();
    const auto it = cmd >= 0 ? g_vks.find(cmd) : g_vks.end();
    return it == g_vks.end() || it->second <= 0 ? vk : it->second;
}
bool Used(int vk)
{
    Refresh();
    return std::any_of(g_vks.begin(), g_vks.end(), [&](const auto& k) { return k.second == vk; });
}
} // namespace gamekeys
