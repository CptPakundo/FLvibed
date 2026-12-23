// The game's maneuver bar read and pressed: maneuverbar.h. The bar's own frame (0x4D88F0) stops while it is hidden, so its
// question is asked here: IBehaviorManager::external_player_evaluate(op), 2 = refused (a mission's lock, a maneuver switched
// off, the behaviour's own rule), as the bar greys a button and as a press is turned away (0x4D9470).
#include "game/maneuverbar.h"

#include "flexe.h"
#include "fldll.h"
#include "game/fl.h"
#include "game/world_objects.h"
#include "hook.h"
#include "log.h"

namespace maneuverbar
{
namespace
{
// HUD_Maneuvers: its records' vector (begin, end) and a record's fields (0x4D7B50 makes the buttons of them, 0x4D88F0 reads the op;
// the reader 0x4D76E5.. writes the lit and grey meshes' lengths at +0x24 / +0xA8 and their text after them, 0x80 at most: Ghidra 12 Dec 2026)
constexpr u32 kRecords = 0x380, kRecordsEnd = 0x384, kRecord = 0x148, kIds = 0x12C, kCmd = 0x134, kOp = 0x138, kMesh = 0x24, kGray = 0xA8, kPath = 0x80;
// a record's path (its length, then its text) into `out`; "" a length past the room
void Path(uintptr_t at, char (&out)[kPath])
{
    const u32 n = Mem<u32>(at);
    out[0] = 0;
    if (n >= kPath)
        return;
    for (u32 i = 0; i < n; ++i)
        out[i] = Mem<char>(at + 4 + i);
    out[n] = 0;
}
constexpr int kRefused = 2, kNoOp = -1, kNoManeuver = 0x12; // (the ops the bar never offers: 0x4D88F0)
typedef int(__thiscall* EvaluateFn)(void* manager, int op);
EvaluateFn Evaluate()
{
    static const EvaluateFn fn = reinterpret_cast<EvaluateFn>(
        GetProcAddress(GetModuleHandleA("common.dll"), "?external_player_evaluate@IBehaviorManager@@QAE?AW4EvaluateResult@@H@Z"));
    return fn;
}
int Records(Button out[kMost])
{
    const uintptr_t part = exe::PlayerManeuvers.ok() ? Mem<uintptr_t>(exe::PlayerManeuvers) : 0;
    if (!part)
        return 0;
    const uintptr_t a = Mem<uintptr_t>(part + kRecords), b = Mem<uintptr_t>(part + kRecordsEnd);
    if (!a || b < a || (b - a) % kRecord)
        return 0;
    int n = 0;
    for (uintptr_t r = a; r < b && n < kMost; r += kRecord)
    {
        Button k;
        k.op = Mem<int>(r + kOp), k.cmd = Mem<int>(r + kCmd), k.ids = Mem<u32>(r + kIds);
        Path(r + kMesh, k.mesh), Path(r + kGray, k.gray);
        if (k.op != kNoOp && k.op != kNoManeuver && k.cmd > 0)
            out[n++] = k;
    }
    return n;
}
// the game's answer for one maneuver: `running` is one the player flies already (inside a guard: it calls the game)
bool Possible(void* manager, EvaluateFn evaluate, int op, int running) { return op == running || evaluate(manager, op) != kRefused; }
} // namespace

int Read(Button out[kMost], const char*& why)
{
    why = nullptr;
    const space::Api& a = space::GetApi();
    void* ship = space::PlayerCShip();
    if (!ship)
        return 0;
    const dll::BehaviorFields& f = dll::Behavior();
    const EvaluateFn evaluate = Evaluate();
    if (!a.behavior || !f.ok() || !evaluate)
        return why = "Common.dll's behaviour calls do not resolve", 0;
    __try
    {
        void* manager = a.behavior(ship, nullptr);
        const int n = manager ? Records(out) : 0;
        if (!n)
            return why = "the bar's buttons do not read", 0;
        const int op = Mem<int>(reinterpret_cast<uintptr_t>(manager) + f.op);
        for (int i = 0; i < n; ++i)
            out[i].on = out[i].op == op, out[i].possible = Possible(manager, evaluate, out[i].op, op);
        return n;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return why = "reading the bar faulted", 0;
    }
}

bool Takes(int op)
{
    const space::Api& a = space::GetApi();
    void* ship = space::PlayerCShip();
    const dll::BehaviorFields& f = dll::Behavior();
    const EvaluateFn evaluate = Evaluate();
    if (!ship || !a.behavior || !f.ok() || !evaluate)
        return true;
    __try
    {
        void* manager = a.behavior(ship, nullptr);
        return !manager || Possible(manager, evaluate, op, Mem<int>(reinterpret_cast<uintptr_t>(manager) + f.op));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return true;
    }
}

int Made(Button out[kMost], const char*& why)
{
    why = nullptr;
    __try
    {
        return Records(out);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return why = "reading the bar's buttons faulted", 0;
    }
}

bool Press(int op)
{
    Button all[kMost];
    const char* why = nullptr;
    const int n = Made(all, why);
    if (why)
        return Log("maneuverbar: %s at a press of maneuver %d: not pressed", why, op), false; // (a press: once, never a frame's)
    for (int i = 0; i < n; ++i)
        if (all[i].op == op)
            return fl::TapCommand(all[i].cmd), true;
    return false;
}
} // namespace maneuverbar
