// Creates the per-instance shared-memory block FLControllerShm the test tools use for a virtual pad and debug commands.
#include "../shm.h"

#include "log.h"

namespace shm
{
static HANDLE g_mapping = nullptr;
static ShmBlock* g_block = nullptr;

bool Init()
{
    if (!TestSwitch()) // a player's game: no channel (the harness reads this line to fail at once, tools\test\fldata.ps1)
    {
        Log("debug channel: closed (FLVIBED_TEST is not 1)");
        return false;
    }
    // per game instance (parallel test games): FLVIBED_INSTANCE=<n> in the game's environment appends
    // "_<n>"; unset = the one classic name the harness opens by default
    std::string name = "Local\\FLControllerShm";
    const std::string inst = InstanceName();
    if (!inst.empty())
        name += "_" + inst;
    g_mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(ShmBlock), name.c_str());
    if (!g_mapping)
    {
        Log("shm: CreateFileMapping failed (%lu)", GetLastError());
        return false;
    }
    g_block = static_cast<ShmBlock*>(MapViewOfFile(g_mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(ShmBlock)));
    if (!g_block)
    {
        Log("shm: MapViewOfFile failed (%lu)", GetLastError());
        return false;
    }
    memset(g_block, 0, sizeof(ShmBlock));
    g_block->magic = kShmMagic;
    g_block->version = kShmVersion;
    return true;
}

ShmBlock* Get() { return g_block; }
} // namespace shm
