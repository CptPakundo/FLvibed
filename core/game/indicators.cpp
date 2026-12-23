// FLvibed - reads the game's target indicators: see indicators.h.
#include "game/indicators.h"

#include "clock.h"
#include "flexe.h"
#include "game/attitude.h"
#include "game/gamemode.h"
#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/space.h"
#include "safemem.h"
#include "ui/ui.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace indicators
{
uintptr_t Object()
{
    static uintptr_t cached = 0;
    u32 vt = 0;
    if (cached && safemem::Read(cached, &vt, 4) && exe::VtHudIndicators.is(vt))
        return cached;
    cached = 0;
    const uintptr_t control = ui::FindControl("Targetable_Objects");
    if (control > kOwner && safemem::Read(control - kOwner, &vt, 4) && exe::VtHudIndicators.is(vt))
        cached = control - kOwner;
    return cached;
}

int Read(Mark* out, int max, bool* whole)
{
    const uintptr_t o = Object();
    u32 begin = 0, end = 0;
    if (whole)
        *whole = false;
    if (!o || !out || max <= 0 || !safemem::Read(o + kRecBegin, &begin, 4) || !safemem::Read(o + kRecEnd, &end, 4))
        return 0;
    const int n = Count(begin, end);
    int got = 0;
    for (int i = 0; i < n && got < max; ++i)
    {
        u8 rec[kStride];
        if (!safemem::Read(begin + i * kStride, rec, kStride))
            break;
        out[got++] = Decode(rec);
    }
    if (whole) // (an empty list is one read whole; one over kMaxRecords or no sane one is not: Count)
        *whole = begin == end || (n > 0 && got == n);
    return got;
}

// flight as the mode detection has it (no window questions: they only split Space from SpaceUi, both flight)
static bool InFlight()
{
    const gamemode::Mode mode = gamemode::Detect(nullptr, nullptr);
    return mode == gamemode::Mode::Space || mode == gamemode::Mode::SpaceUi;
}

bool ReadWaypoint(int which, Mark& out)
{
    if (which < 0 || which > 1)
        return false;
    const bool inFlight = InFlight();
    const uintptr_t o = inFlight ? Object() : 0;
    u8 rec[kStride];
    return o && safemem::Read(o + kWaypointRec[which], rec, kStride) && WaypointFrom(inFlight, rec, out);
}

// The object the mission marks that the objective's line names (indicators.h ReadWay)
static bool NamedByGoal(Mark& out)
{
    ObjectiveStep step = {};
    u32 marks[32];
    const int n = hostcalls::ObjectiveNow(&step) && step.textId ? hostcalls::MissionMarks(marks, 32) : 0;
    if (n <= 0)
        return false;
    // (a name is asked of the game once a second for an object: the search walks every ship, and a mark stays after its object is
    // gone; no longer, for an id may be another's after a load or a jump)
    static std::wstring line;
    static std::vector<std::pair<u32, bool>> named;
    static double asked = 0;
    const double t = flclock::WallSec();
    if (const std::wstring now = hudinfo::ObjectiveLine(step.textId); now != line || t - asked >= 1 || t < asked)
        line = now, asked = t, named.clear();
    for (int i = 0; i < n; ++i) // (the newest mark first)
    {
        const u32 id = marks[i];
        auto known = std::find_if(named.begin(), named.end(), [id](const std::pair<u32, bool>& k) { return k.first == id; });
        if (known == named.end())
        {
            const std::wstring name = space::SpeakerName(id); // (none: gone, in another system, or not yet there)
            named.push_back({id, !name.empty() && Says(line, name)}), known = named.end() - 1;
        }
        float att = 0, pos[3] = {};
        if (!known->second || !space::AttitudeToPlayer(id, att) || attitude::Hostile(att) || !space::ObjectPos(id, pos))
            continue;
        out = Mark();
        out.id = id, memcpy(out.world, pos, sizeof out.world);
        return true;
    }
    return false;
}

bool ReadWay(int which, Mark& out)
{
    if (which != kWayGoal)
        return ReadWaypoint(which, out);
    Mark rec;
    if (ReadWaypoint(kWayGoal, rec) && Placed(rec))
        return out = rec, true;
    return InFlight() && NamedByGoal(out);
}
} // namespace indicators
