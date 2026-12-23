// FLvibed - the game's subtarget keys under HUD 2 (subtarget.h): detours on HUD_Target's two steppers.
#include "subtarget.h"

#include "fldll.h"
#include "flexe.h"
#include "game/fl.h"
#include "game/flightio.h"
#include "game/space.h"
#include "log.h"

namespace subtarget
{
typedef void(__thiscall* StepFn)(void* panel);
static StepFn g_next = nullptr, g_prev = nullptr;
constexpr uintptr_t kWatched = 0x398; // HUD_Target's view: a BaseWatcher, its first field the Watchable (the object + 8; 0 or 8 none: 0x4E4BE4)
constexpr uintptr_t kWatchable = 8;   // (SetViewObject 0x4E62EA)
constexpr uintptr_t kParts = 0x560, kCursor = 0x574, kCount = 0x578; // its map of parts, its cursor and count in it (0x4E4BA8, 0x4E4BCA, 0x4E4BC4)
// OnEvent 0x4E2970's player test: the player's IObjRW +0x1C is 1 (0x4E2995), its CObject (+0x10, 0x4E29B0) a ship (class bits at +0x4C)
constexpr uintptr_t kIObjState = 0x1C, kIObjCObject = 0x10, kObjectClass = 0x4C;
constexpr u32 kClassShipBits = 0x503;
constexpr int kSaidSteps = 16; // (the steps said in the log, each kind: the first of a run)

// HUD 2 reads (its reader asks Install every frame it reads; this frame or the last two, by the logic's frame count - not the
// clock: a bench world steps fifteen frames in a 1x one): only then does anything of ours step; the classic HUD's keys are the
// game's alone (hud_style 0: nothing here steps)
static u32 g_askedFrame = 0;
static bool g_asked = false;
constexpr u32 kReadingFrames = 2;
static bool Hud2Reads() { return g_asked && flightio::Frame() - g_askedFrame <= kReadingFrames; }

// the player's part on his target (IObjInspect get_subtarget); false: not read, or none
static bool PartHeld(u16& sub)
{
    __try
    {
        void* me = fl::PlayerIObj();
        const auto get = me ? dll::ObjGetSubtarget.get<dll::ObjGetSubtargetFn>(me) : nullptr;
        return get && get(me, &sub) == 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// the game's own setter of what a watcher watches, the one the panel's SetViewObject calls (0x4E62F6): the object knows its watchers
typedef void(__thiscall* WatchFn)(void* watcher, const void* watchable);
static WatchFn Watch()
{
    static const HMODULE common = GetModuleHandleA("common.dll");
    static const WatchFn fn = common ? reinterpret_cast<WatchFn>(GetProcAddress(common, "?set_pointer@BaseWatcher@@IAEXPBUWatchable@@@Z")) : nullptr;
    return fn;
}

// The panel lent the view its update would have given it (SetViewObject: the client's object of the target `target`), `run` on it, and
// its own view back. False: a fault on the way
template <class F> static bool WithView(void* panel, u32 target, F run)
{
    const WatchFn watch = Watch();
    void* const view = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(panel) + kWatched);
    __try
    {
        void* const obj = target ? hk::Call<void*(__cdecl*)(u32, int)>(exe::FindObject, target, 0) : nullptr; // (none: the panel watches nothing, its code answers that)
        const void* const own = *static_cast<const void* const*>(view);
        const void* const lent = obj ? static_cast<const u8*>(obj) + kWatchable : nullptr;
        if (lent != own)
            watch(view, lent);
        __try
        {
            run();
        }
        __finally
        {
            if (lent != own)
                watch(view, own);
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// ANOTHER TARGET COMES INTO VIEW: what the panel does then for its steppers (Slot16 0x4E4690, 0x4E47D8: the new list's count stored, its
// place in the list kept; with no target neither), its own list builder run. The rest of Slot16 is the hidden panel's words and windows
static void* g_viewer = nullptr;
static u32 g_viewed = 0;
static void Viewed()
{
    void* const panel = Mem<void*>(exe::TargetPanel);
    const u32 target = panel ? fl::TargetId() : 0;
    if (panel == g_viewer && target == g_viewed)
        return;
    g_viewer = panel, g_viewed = target;
    if (target)
        WithView(panel, target, [panel] {
            const uintptr_t at = reinterpret_cast<uintptr_t>(panel);
            Mem<int>(at + kCount) = hk::Call<int(__thiscall*)(void*, void*)>(exe::RebuildSubTargets, panel, reinterpret_cast<void*>(at + kParts));
        });
}

// OnEvent's tests before its switch (0x4E2979..0x4E29C0), for a key the panel had no word of: the HUD takes keys now
// (HudIsMousePickBlocked: a page, a pause, docked...), the player flies a ship. False: what the game does then - nothing
static bool GameTakesKey()
{
    if (!exe::HudIsMousePickBlocked.ok() || !exe::GetPlayerIObj.ok())
        return false;
    __try
    {
        if (hk::Call<bool(__cdecl*)()>(exe::HudIsMousePickBlocked))
            return false;
        const uintptr_t me = reinterpret_cast<uintptr_t>(hk::Call<void*(__cdecl*)()>(exe::GetPlayerIObj));
        if (!me || Mem<int>(me + kIObjState) != 1)
            return false;
        const uintptr_t obj = Mem<uintptr_t>(me + kIObjCObject);
        return obj && (Mem<u32>(obj + kObjectClass) & kClassShipBits) == kClassShipBits;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// what the game's last step chose, and where that stands in the panel's own list (StoodAt)
static struct
{
    u32 target = 0;
    u16 sub = 0;
    int at = 0, count = 0;
} g_last;
// after a step, under either HUD (said, the first kSaidSteps of a run: so one can be held against the other)
static void Stepped(void* panel, int dir)
{
    static int said = 0;
    u16 sub = 0;
    g_last = {};
    if (!PartHeld(sub))
        return;
    __try
    {
        const uintptr_t at = reinterpret_cast<uintptr_t>(panel);
        g_last.at = Mem<int>(at + kCursor), g_last.count = Mem<int>(at + kCount), g_last.sub = sub, g_last.target = fl::TargetId();
        if (said < kSaidSteps)
            ++said, Log("subtarget: the game's own %s step%s on %u: its cursor %d of %d, the player's subtarget sub-object %u", dir < 0 ? "PREV" : "NEXT",
                        Hud2Reads() ? " under HUD 2" : "", g_last.target, g_last.at, g_last.count, static_cast<unsigned>(sub));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        g_last = {};
    }
}
bool StoodAt(u32 target, u16 sub, int& at, int& count)
{
    if (!target || g_last.target != target || g_last.sub != sub || g_last.at < 0 || g_last.at >= g_last.count)
        return false;
    return at = g_last.at, count = g_last.count, true;
}

// One owner of the keys at a time: while HUD 2 reads, OnKey has the game step every part key (it sees each one, after HandleKey) and the
// panel's own steppers do nothing - the panel may still have a word of a key, the game's HUD shown for a moment while HUD 2's
// first frame is made, and later than HandleKey: both stepped one key then (seen in a bench world, 21 Dec 2026); else the game's
// own code alone
static void Hook(StepFn orig, void* panel, int dir)
{
    if (Hud2Reads())
    {
        if (static bool said = false; !said)
            said = true, Log("subtarget: the target panel had a word of a part key while HUD 2 reads: left to OnKey");
        return;
    }
    orig(panel);
    Stepped(panel, dir);
}
static void __fastcall NextHook(void* panel, void*) { Hook(g_next, panel, 1); }
static void __fastcall PrevHook(void* panel, void*) { Hook(g_prev, panel, -1); }

void OnKey(int cmd, bool down)
{
    if (!down || (cmd != fl::USER_NEXT_SUBTARGET && cmd != fl::USER_PREV_SUBTARGET) || !Installed() || !Hud2Reads())
        return;
    // (behind OnEvent's own tests; whatever the panel watches: after a switch from the classic HUD the hidden panel keeps watching the
    // object it last showed - its update no longer runs)
    if (!GameTakesKey())
        return;
    void* const panel = Mem<void*>(exe::TargetPanel);
    const int dir = cmd == fl::USER_PREV_SUBTARGET ? -1 : 1;
    const StepFn step = dir < 0 ? g_prev : g_next;
    Viewed(); // (a target chosen in this very frame)
    if (panel && WithView(panel, fl::TargetId(), [=] { step(panel); })) // (the installed game's own step, whatever a mod made of it)
        Stepped(panel, dir);
    else if (static bool said = false; !said)
        said = true, Log("subtarget: a part key while HUD 2 reads: %s (logged once)", panel ? "the game's step failed" : "the game has no target panel");
}

bool Installed() { return g_next && g_prev; }

static bool g_refused = false;

bool Install()
{
    g_asked = true, g_askedFrame = flightio::Frame();
    if (Installed())
        return Viewed(), true;
    if (g_refused)
        return false;
    g_refused = true;
    if (!exe::SelectNextSubTarget.ok() || !exe::SelectPreviousSubTarget.ok() || !exe::TargetPanel.ok() || !exe::FindObject.ok() || !exe::RebuildSubTargets.ok() || !Watch())
        return Log("subtarget: the part keys stay the game's alone: a symbol is unresolved"), false;
    // SUB ESP,0x2C; PUSH EBX; PUSH ESI (5 bytes, no relative addressing: 0x4E4BA0 and 0x4E4CC0 alike)
    g_next = reinterpret_cast<StepFn>(hk::Detour(exe::SelectNextSubTarget, reinterpret_cast<void*>(&NextHook), 5, "the subtarget keys under HUD 2"));
    g_prev = reinterpret_cast<StepFn>(hk::Detour(exe::SelectPreviousSubTarget, reinterpret_cast<void*>(&PrevHook), 5, "the subtarget keys under HUD 2"));
    if (!g_next || !g_prev)
    {
        Log("subtarget: a stepper's detour was refused: the part keys stay the game's alone");
        Stop(), g_refused = true;
        return false;
    }
    g_refused = false;
    Log("subtarget: the target panel's part steppers detoured (the game's own code under either HUD)");
    return true;
}

void Stop()
{
    g_refused = false, g_asked = false, g_viewer = nullptr, g_viewed = 0, g_last = {};
    for (StepFn* f : {&g_next, &g_prev})
        if (*f)
        {
            if (!hk::PassThrough(reinterpret_cast<void*>(*f)))
                Log("subtarget: a stepper's detour NOT found among this logic's hooks");
            *f = nullptr;
        }
}
} // namespace subtarget
