// core\game\screens\inventory_model.h Mountable (pure, mode tests U2 seam S5; issue 79): INVENTORY's mount toggles only docked,
// in the window's filters 0, 2 and 3, against inventory_screen.cpp's rule before the seam, written out here as Old.
#include "test.h"

#include "../../core/game/screens/inventory_model.h"

namespace
{
bool Old(unsigned playerBase, int filter) { return playerBase && (filter == 0 || filter == 2 || filter == 3); }
} // namespace

void Test_inventory_mount()
{
    const unsigned bases[] = {0u, 1u, 0x80000000u, 0xFFFFFFFFu};
    for (unsigned base : bases)
        for (int filter = -3; filter <= 8; ++filter)
            CHECK(inventoryscreen::Mountable(base != 0, filter) == Old(base, filter));
    // the named cases: in space nothing mounts (issue 79); docked, filters 0, 2, 3 mount, 1 and 4 do not
    CHECK(!inventoryscreen::Mountable(false, 0));
    CHECK(inventoryscreen::Mountable(true, 0) && inventoryscreen::Mountable(true, 2) && inventoryscreen::Mountable(true, 3));
    CHECK(!inventoryscreen::Mountable(true, 1) && !inventoryscreen::Mountable(true, 4));
}
