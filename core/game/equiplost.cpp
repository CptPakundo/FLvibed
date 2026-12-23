// FLvibed - the player's equipment destroyed events (equiplost.h): a pass-through detour of exe::QueueNN.
#include "equiplost.h"

#include "flexe.h"
#include "log.h"

namespace equiplost
{
typedef void(__cdecl* QueueFn)(u32 line, u32 arg);
static QueueFn g_orig = nullptr;
constexpr unsigned kKeep = 64;
static int g_ring[kKeep] = {};
static unsigned g_count = 0; // (every event so far; the ring holds the last kKeep)

struct LineOf
{
    hk::Sym* sym;
    int kind;
};
static const LineOf kLines[] = {{&exe::GunLostLine, kGun},           {&exe::LauncherLostLine, kGun},       {&exe::TurretLostLine, kGun},
                                {&exe::ShieldLostLine, kShield},     {&exe::EngineLostLine, kEngine},      {&exe::ThrusterLostLine, kThruster},
                                {&exe::CmDropperLostLine, kCmDropper}, {&exe::MineDropperLostLine, kMineDropper}};

// (the two more: an unresolved one is never counted, the lost parts' are read all the same)
static hk::Sym* const kSaidLines[kSaids] = {&exe::CargoJettisonedLine, &exe::ObjectiveReachedLine};
static unsigned g_said[kSaids] = {};
unsigned SaidCount(Said line) { return line >= 0 && line < kSaids ? g_said[line] : 0; }

static void __cdecl QueueHook(u32 line, u32 arg)
{
    for (int i = 0; line != 0 && i < kSaids; ++i)
        if (kSaidLines[i]->ok() && Mem<u32>(*kSaidLines[i]) == line)
            ++g_said[i];
    if (line != 0)
        for (const LineOf& l : kLines)
            if (Mem<u32>(*l.sym) == line)
            {
                g_ring[g_count % kKeep] = l.kind, ++g_count;
                break;
            }
    g_orig(line, arg);
}

static bool g_refused = false; // (an install refused: not tried, nor said, again before a Stop)

static bool Refuse(const char* why)
{
    g_refused = true;
    Log("equiplost: not read: %s", why);
    return false;
}

bool Install()
{
    if (g_orig)
        return true;
    if (g_refused)
        return false;
    for (const LineOf& l : kLines)
        if (!l.sym->ok())
            return Refuse("a destroyed line's symbol is unresolved");
    if (!exe::QueueNN.ok())
        return Refuse("QueueNN unresolved");
    // MOV EAX,[ESP+8]; MOV ECX,[ESP+4] (8 bytes, no relative addressing)
    g_orig = reinterpret_cast<QueueFn>(hk::Detour(exe::QueueNN, reinterpret_cast<void*>(&QueueHook), 8, "parts destroyed (HUD 2's core)"));
    if (!g_orig)
        return Refuse("the detour was refused");
    Log("equiplost: the Neural Net queue detoured (a pass-through: the player's destroyed lines counted by kind)");
    return true;
}

bool Installed() { return g_orig != nullptr; }

void Stop()
{
    g_refused = false;
    if (!g_orig)
        return;
    const bool ok = hk::PassThrough(reinterpret_cast<void*>(g_orig));
    Log("equiplost: the Neural Net queue's detour %s", ok ? "retired (a pass-through to the game's code)" : "NOT found among this logic's hooks");
    g_orig = nullptr;
}

std::vector<int> Since(unsigned& seq, bool& first)
{
    std::vector<int> out;
    if (first)
        first = false, seq = g_count;
    for (unsigned i = g_count - seq > kKeep ? g_count - kKeep : seq; i < g_count; ++i)
        out.push_back(g_ring[i % kKeep]);
    seq = g_count;
    return out;
}
} // namespace equiplost
