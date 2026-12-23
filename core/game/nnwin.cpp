// FLvibed - the NeuroNet's windows as tabs (nnwin.h). The manager's fields are docs\game\ui.md "The NeuroNet's window manager".
#include "game/nnwin.h"

#include "clock.h"
#include "flexe.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/nntabs.h"
#include "game/room.h"
#include "log.h"
#include "ui/winplates.h"

namespace nnwin
{
static_assert(nntabs::kCmdMap == fl::USER_NAV_MAP && nntabs::kCmdStatus == fl::USER_PLAYER_STATS && nntabs::kCmdInventory == fl::USER_INVENTORY &&
                  nntabs::kCmdLog == fl::USER_STORY_STAR && nntabs::kCmdChat == fl::USER_CHAT_WINDOW && nntabs::kCmdGroup == fl::USER_GROUP_WINDOW &&
                  nntabs::kCmdInfo == fl::USER_HELP,
              "the tabs' commands are the game's");

constexpr u32 kOpenWindow = 0x3A8, kOpenCommand = 0x3AC, kPendingWindow = 0x524, kPendingCommand = 0x528, kRoots = 0x3D4;
// The Roots' table is indexed as 0x45CAE0 does: map 0, inventory 1, log 2, status 3, help 4, chat 5, group 6.
constexpr int kChatRoot = 5;

static nntabs::Press g_press;
static bool g_slideWritten = false;
static float g_slideBefore = 0, g_slideMine = 0;

static bool Known() { return exe::NNManager.ok() && exe::NNOpenStore.ok() && exe::NNPendingStore.ok(); }

bool Ready() { return Known(); }

// The manager read: whether a window is open or on its way, and its command. False: not read (a symbol, no manager, a fault).
static bool ReadOpen(bool& window, int& cmd)
{
    if (!Known())
        return false;
    __try
    {
        const u32 mgr = Mem<u32>(exe::NNManager);
        if (!mgr)
            return false;
        const bool pending = Mem<u32>(mgr + kPendingWindow) != 0;
        window = pending || Mem<u32>(mgr + kOpenWindow) != 0;
        cmd = window ? static_cast<int>(Mem<u32>(mgr + (pending ? kPendingCommand : kOpenCommand))) : 0;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

u32 OpenSwitch()
{
    if (!Known())
        return 0;
    __try
    {
        const u32 mgr = Mem<u32>(exe::NNManager);
        const u32 c = mgr ? Mem<u32>(mgr + kOpenWindow) : 0;
        return c && Mem<u32>(c + 4) == mgr ? c : 0; // (a child of the box, the manager itself: docs\game\ui.md)
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

int OpenCommand()
{
    bool window = false;
    int cmd = 0;
    return ReadOpen(window, cmd) ? cmd : 0;
}

bool NoWindow()
{
    bool window = false;
    int cmd = 0;
    return ReadOpen(window, cmd) && !window;
}

bool ClosesFirst()
{
    if (!Known())
        return false;
    __try
    {
        const u32 mgr = Mem<u32>(exe::NNManager);
        return mgr && Mem<u32>(mgr + kOpenWindow) != 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool Switching()
{
    if (!Known())
        return false;
    __try
    {
        const u32 mgr = Mem<u32>(exe::NNManager);
        return mgr && Mem<u32>(mgr + kPendingWindow) != 0; // (0x45D5A0 opens the queued one, then clears it)
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool testServer = false;
bool Multiplayer()
{
    if (testServer)
        return true;
    if (!Known())
        return false;
    __try
    {
        const u32 mgr = Mem<u32>(exe::NNManager);
        return mgr && Mem<u32>(mgr + kRoots + 4 * kChatRoot) != 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

int OpenTab() { return nntabs::IndexOf(OpenCommand(), Multiplayer()); }

bool Go(int cmd)
{
    const int open = OpenCommand();
    if (!open)
        return false;
    fl::TapCommand(g_press.Go(cmd, open, room::NNWindowBusy()));
    return true;
}

void Press(int cmd)
{
    // (TEST ONLY: alone the game has no button to send CHAT's and GROUP's command by, so its opener is called as the button calls it, 0x45CCF0)
    if (testServer && nntabs::IndexOf(cmd, false) < 0 && exe::NNOpenPanel.ok())
        return hk::Call<void(__thiscall*)(u32, u32, int)>(exe::NNOpenPanel, Mem<u32>(exe::NNManager), BoxButton(cmd), cmd);
    fl::TapCommand(cmd);
}

bool Step(int dir)
{
    const int open = OpenCommand();
    if (!open)
        return false; // (as Go and Close: a pick belongs to a window)
    const bool mp = Multiplayer();
    const int at = nntabs::IndexOf(g_press.Target(open), mp);
    if (at < 0)
        return false;
    g_press.Pick(nntabs::kTabs[nntabs::Step(at, dir, nntabs::Count(mp))].cmd, open); // (sent by Frame once the steps stop)
    return true;
}

bool Close()
{
    const int open = OpenCommand();
    if (!open)
        return false;
    fl::TapCommand(g_press.Close(open, room::NNWindowBusy()));
    return true;
}

void Frame(float dt)
{
    const int open = OpenCommand();
    fl::TapCommand(g_press.Tick(dt, open || !pageWindow ? open : pageWindow(), room::NNWindowBusy(), Multiplayer()));
}

int Held() { return g_press.cmd; }

// As the game's own click on the button sends its command (docs\game\menus.md "FLvibed's native buttons"; NNMissionLogButtonRoot: 0x67, IDS 1057
// "Neural Net Log").
static u32 g_box[nntabs::kAllTabs] = {}, g_boxLooks = 0;

// the tab whose button of the box stands at this address now, -1 none
static int BoxTabAt(u32 c)
{
    using winplates::R32;
    u32 vt = 0, command = 0, ids = 0, parent = 0, pvt = 0;
    if (!c || !R32(c, vt) || !exe::VtIconButton.is(vt) || !R32(c + 0x34C, command) || !R32(c + 0xCC, ids) || !ids || !R32(c + 4, parent) || !parent ||
        !R32(parent, pvt) || !exe::VtNNMainButton.is(pvt))
        return -1;
    return nntabs::IndexOf(static_cast<int>(command), true);
}

static void LookForBox()
{
    using winplates::R32;
    ++g_boxLooks;
    for (u32& b : g_box)
        b = 0;
    u32 head = 0, node = 0;
    if (!R32(static_cast<u32>(exe::UiControls.get()), head) || !head || !R32(head + 4, node))
        return;
    for (int guard = 0; node && node != head && guard < 8000; ++guard)
    {
        u32 c = 0;
        if (const int i = R32(node + 8, c) ? BoxTabAt(c) : -1; i >= 0 && !g_box[i])
            g_box[i] = c;
        if (!R32(node + 4, node))
            break;
    }
}

// Looked for again when the game's control list changed (the host's own count, whatever of FLvibed is on; without it every 500 ms, as
// winplates' poll) or the one kept is no longer that button: a kept address outlives its control
u32 BoxButton(int cmd)
{
    static u32 gen = 0;
    static unsigned long long at = 0;
    const int tab = nntabs::IndexOf(cmd, true);
    if (tab < 0 || !exe::UiControls.ok() || !exe::VtIconButton.ok() || !exe::VtNNMainButton.ok())
        return 0;
    const u32 count = hostcalls::g.UiGeneration ? hostcalls::g.UiGeneration() : 0;
    const bool changed = count ? count != gen : flclock::WallMs64() - at >= 500;
    if (!g_boxLooks || changed || (g_box[tab] && BoxTabAt(g_box[tab]) != tab))
        gen = count, at = flclock::WallMs64(), LookForBox();
    if (testServer && !g_box[tab])
        return g_box[nntabs::IndexOf(nntabs::kCmdInfo, true)];
    return g_box[tab];
}

u32 BoxLooks() { return g_boxLooks; }

bool SetSlideSeconds(float seconds)
{
    if (!exe::NNSlideTime.ok())
        return false;
    const uintptr_t at = exe::NNSlideTime.get();
    float now = 0;
    __try
    {
        now = Mem<float>(exe::NNSlideTime);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    if (seconds <= 0)
    {
        if (g_slideWritten && now == g_slideMine)
            hk::Write(at, &g_slideBefore, sizeof(g_slideBefore));
        g_slideWritten = false;
        return true;
    }
    if (!g_slideWritten)
        g_slideBefore = now;
    else if (now != g_slideMine)
        return false; // (something else wrote it: theirs stands)
    if (!hk::Write(at, &seconds, sizeof(seconds)))
        return false;
    g_slideMine = seconds, g_slideWritten = true;
    Log("nnwin: each NeuroNet slide takes %.3f s (the game's: %.3f s)", seconds, g_slideBefore);
    return true;
}

float SlideSeconds()
{
    if (!exe::NNSlideTime.ok())
        return 0;
    __try
    {
        return Mem<float>(exe::NNSlideTime);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}
} // namespace nnwin
