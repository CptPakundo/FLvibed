// The row a list opens on (core\game\screens\screen_rules.h EntryRow). 23 Dec 2026: with the pad on the classic HUD the news and the job board
// opened on the fourth row and the ships on the last, the one nearest the middle of the screen.
#include "game/screens/screen_rules.h"

#include "test.h"

void Test_entry_row()
{
    using screens::EntryRow;
    CHECK(EntryRow(-1, 5) == 0 && EntryRow(3, 5) == 3 && EntryRow(0, 1) == 0); // none chosen: the first; else the game's own choice
    CHECK(EntryRow(-1, 0) == -1 && EntryRow(2, 0) == -1);                      // an empty list
    CHECK(EntryRow(7, 5) == 0);                                                // a choice the list does not show
}