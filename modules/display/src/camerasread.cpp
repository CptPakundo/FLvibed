// The one detour of the game's cameras.ini read (camerasread.h).
#include "camerasread.h"

#include "flexe.h"
#include "hook.h"

namespace camerasread
{
namespace
{
typedef void(__fastcall* ReadFn)(void* set, void* edx);
ReadFn g_orig = nullptr;
bool g_tried = false;
void (*g_after[2])() = {};
int g_count = 0;

void __fastcall Hook(void* set, void* edx)
{
    g_orig(set, edx);
    for (int i = 0; i < g_count; ++i)
        g_after[i]();
}
} // namespace

bool Add(void (*after)())
{
    if (!g_tried && exe::CamerasRead.ok()) // push -1; mov eax, fs:[0]: 8 bytes
        g_orig = static_cast<ReadFn>(hk::Detour(exe::CamerasRead, reinterpret_cast<void*>(Hook), 8, "cameras.ini read"));
    g_tried = true;
    if (!g_orig || g_count >= static_cast<int>(sizeof(g_after) / sizeof(g_after[0])))
        return false;
    g_after[g_count++] = after;
    return true;
}
} // namespace camerasread
