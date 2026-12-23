// The game's running scene scripts: scenes.h.
#include "scenes.h"

#include "flexe.h"
#include "hook.h"

namespace scenes
{
// a sequence (the game's FGfScriptSequence): its bytes and its entries, 0x40 each, the entry's script first
constexpr u32 kMaySkip = 0x06, kPlaying = 0x2D, kSkip = 0x2E, kEntries = 0xB4, kCount = 0xBC, kCurrent = 0xC0, kActive = 0xC4, kEntry = 0x40;
constexpr int kMost = 256; // (sequences, or entries of one: a list that runs longer is not one)

static bool g_skipping = false; // (between the key's call and the frame its skip is carried out)
static int g_faults = 0;

static int Fault(const char* where, u32 code)
{
    if (!g_faults++)
        Log("scenes: %s faulted (%08X): the game's scene list could not be read (counted from here on, not logged)", where, code);
    return EXCEPTION_EXECUTE_HANDLER;
}
int Faults() { return g_faults; }

static u32 EntryScript(u32 seq, int i) { return Mem<u32>(Mem<u32>(seq + kEntries) + static_cast<u32>(i) * kEntry); }
// the script a sequence plays now (0: none)
static u32 Playing(u32 seq)
{
    const int at = Mem<int>(seq + kCurrent), n = Mem<int>(seq + kCount);
    return Mem<u8>(seq + kPlaying) && Mem<u8>(seq + kActive) && at >= 0 && at < n && n <= kMost ? EntryScript(seq, at) : 0;
}
// each sequence of the game's list to `each`, until it says false
template <class Each> static void Sequences(Each&& each)
{
    const u32 head = Mem<u32>(static_cast<u32>(exe::ThornScripts.get()) + 8);
    int n = 0;
    for (u32 node = head ? Mem<u32>(head) : 0; node && node != head && n < kMost; node = Mem<u32>(node), ++n)
        if (const u32 seq = Mem<u32>(node + 8); seq && !each(seq))
            return;
}

u32 Now()
{
    if (!exe::ThornScripts.ok())
        return 0;
    u32 found = 0;
    __try
    {
        Sequences([&](u32 seq) {
            if (Mem<u8>(seq + kMaySkip))
                if (const u32 s = Playing(seq))
                    found = s;
            return true;
        });
    }
    __except (Fault("the scene that plays", GetExceptionCode()))
    {
        return 0;
    }
    return found;
}

State Of(u32 script)
{
    if (!script || !exe::ThornScripts.ok())
        return kPlays; // (cannot tell: nothing ends)
    State s = g_skipping ? kSkipped : kOver;
    __try
    {
        Sequences([&](u32 seq) {
            if (Playing(seq) != script)
                return true;
            s = Mem<u8>(seq + kSkip) ? kSkipped : kPlays;
            return false;
        });
    }
    __except (Fault("a line's scene", GetExceptionCode()))
    {
        return kPlays;
    }
    return s;
}

void Skipped() { g_skipping = true; }

void Settled()
{
    if (!g_skipping || !exe::ThornScripts.ok())
        return;
    bool left = false; // (a marked sequence not stepped yet)
    __try
    {
        Sequences([&](u32 seq) { return !(left = Mem<u8>(seq + kSkip) && Playing(seq)); });
    }
    __except (Fault("a skip", GetExceptionCode()))
    {
        left = false;
    }
    g_skipping = left;
}
} // namespace scenes
