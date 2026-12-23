// Where HUD 2's parts stand, for who tells the player (h2_where.h).
#include "h2_where.h"

#include "game/fl.h"
#include "h2_dockfill_shared.h" // (kTabsAx .. kLaneAy: a page's fixed places)
#include "h2_game.h"

namespace h2where
{
bool PartAt(const char* part, hudspot::Spot& out)
{
    using hudspot::OnBase;
    out = {};
    const hudspot::Part* const p = hudspot::PartOf(part);
    if (!p)
        return false;
    const OnBase base = fl::PlayerBase() ? p->base : OnBase::Element;
    if (base == OnBase::Tabs || base == OnBase::Prompts) // (every docked page has them there: the rooms and the Neural Net's windows in one row, the prompts)
        return out = {hudspot::Seen::Shown, true, base == OnBase::Tabs ? h2dock::kTabsAx : h2dock::kLaneAx, base == OnBase::Tabs ? h2dock::kTabsAy : h2dock::kLaneAy}, true;
    return base == OnBase::Element && p->element && h2game::SpotOf(p->element, out);
}
} // namespace h2where
