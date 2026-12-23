// FLvibed - the game's own contact list, read (contactlist.h).
#include "contactlist.h"

#include "flexe.h"
#include "game/hostcalls.h"
#include "log.h"
#include "safemem.h"
#include "ui/ui.h"

namespace contactlist
{
constexpr u32 kFilter = 0x400, kDirty = 0x404; // (its buttons set both: SetProperty 0x4CFEA3 ..)

// the list's window (its vt[0x34] is the list's draw), looked up once a UI generation: a window of the last one may be freed memory
// that still reads as one
static u32 Window()
{
    static u32 window = 0, gen = 0;
    const u32 now = hostcalls::g.UiGeneration ? hostcalls::g.UiGeneration() : 0;
    const auto is = [](u32 w) {
        u32 vt = 0, draw = 0;
        return w && exe::ContactListDraw.ok() && safemem::Read(w, &vt, 4) && safemem::Read(vt + 0x34, &draw, 4) && exe::ContactListDraw.is(draw);
    };
    if (!now || now != gen || !is(window)) // (no generation told: asked each time)
        window = static_cast<u32>(ui::FindControl("HUD_ContactList")), gen = now;
    return is(window) ? window : 0;
}

static u32 g_held = 0; // the window whose filter is ours for now ...
static int g_own = 0;  // ... and the one the player has in it

static float Every()
{
    if (exe::ContactListEvery.ok())
        return Mem<float>(exe::ContactListEvery);
    if (static bool said = false; !said)
        said = true, Log("contact list: how often this game sorts it was not found: every 1.5 s, as HD Edition (logged once)");
    return 1.5f;
}

void Step(int filter)
{
    static float due = 0;
    const u32 window = Window();
    if (!window || !exe::ContactListBuild.ok() || !exe::FrameDt.ok())
        return;
    __try
    {
        due -= static_cast<float>(Mem<double>(exe::FrameDt));
        u8& dirty = *reinterpret_cast<u8*>(window + kDirty);
        int& now = *reinterpret_cast<int*>(window + kFilter);
        if (g_held != window)
            g_held = window, g_own = now;
        if (now != filter)
            now = filter, dirty = 1;
        if (due > 0 && !dirty)
            return;
        due = Every();
        dirty = 0;
        hk::Call<void(__thiscall*)(uintptr_t)>(exe::ContactListBuild, window - 0x38);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

void Release()
{
    if (!g_held)
        return;
    const u32 window = Window();
    if (window && window == g_held)
        __try
        {
            *reinterpret_cast<int*>(window + kFilter) = g_own;
            *reinterpret_cast<u8*>(window + kDirty) = 1;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    g_held = 0;
}

void Rows(std::vector<u32>& ids)
{
    ids.clear();
    const u32 window = Window();
    if (!window)
        return;
    // (a std::list at window + 0x3DC, a row's object id at +0x10 of it: what ContactListKey 0x4D3E30 walks)
    constexpr int kMost = 1000;
    u32 head = 0, node = 0, id = 0;
    if (safemem::Read(window + 0x3DC, &head, 4) && head && safemem::Read(head, &node, 4))
        for (int i = 0; node && node != head && i < kMost && safemem::Read(node + 0x18, &id, 4); ++i)
        {
            ids.push_back(id);
            if (!safemem::Read(node, &node, 4))
                break;
        }
}
} // namespace contactlist
