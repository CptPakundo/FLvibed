// The nav map's destinations: navdests.h.
#include "navdests.h"

#include "game/hudinfo.h"
#include "game/space.h"
#include "text.h"

#include <algorithm>

namespace navdests
{
// What the game still calls "Unknown ..." stays off the list: its name, and that it is there at all, is what finding it gives (Shockwave, 7 Nov 2026)
void Read(std::vector<Dest>& out)
{
    out.clear();
    space::Pilot p;
    if (!space::ReadPilot(p))
        return;
    for (const space::Contact& c : space::Contacts())
    {
        if (c.ship || c.id == 0)
            continue;
        const bool gate = (c.type & space::kJumpGate) != 0, hole = (c.type & space::kJumpHole) != 0, ring = (c.type & space::kTradelaneRing) != 0;
        if (ring || (!c.dock && !gate && !hole && !c.base) || hudinfo::Undiscovered(c.id))
            continue;
        Dest d;
        d.id = c.id, d.system = p.system, d.name = text::Ids(c.nameIds),d.dist = c.distance;
        if (d.name.empty())
            continue;
        d.kind = hole ? L"HOLE" : gate ? L"GATE" : (c.type & space::kPlanet) ? L"PLANET" : c.base ? L"BASE" : L"STATION";
        memcpy(d.pos, c.pos, sizeof(d.pos));
        out.push_back(d);
    }
    std::sort(out.begin(), out.end(), [](const Dest& a, const Dest& b) { return a.dist < b.dist; });
    if (out.size() > kMost)
        out.resize(kMost);
}
} // namespace navdests
