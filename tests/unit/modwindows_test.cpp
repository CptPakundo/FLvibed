// Which top-level controls are the game's by name (core\game\screens\modwindows.h GameHas, pure): a string of the executable's, whole, or
// one it puts a number into; a piece of a longer one is not it.
#include "test.h"

#include "../../core/game/screens/modwindows.h"

void Test_modwindows()
{
    const char data[] = "\0NN_ArrivalText\0PauseButtonBox%d\0xHUD_Core\0HUD_CoreArt\0Row12\0";
    const auto has = [&](const char* name) { return modwindows::GameHas(data, sizeof(data), name); };
    CHECK(has("NN_ArrivalText") && has("PauseButtonBox4") && has("Row12"));
    CHECK(!has("HUD_Core") && !has("ArrivalText") && !has("PauseButtonBox") && !has("Row1") && !has("Row123") && !has("") && !has("MyWindow"));
    CHECK(!modwindows::GameHas(data, 10, "NN_ArrivalText")); // (the data ends inside it)
    // an alert's name as the words HUD 2 shows
    CHECK(modwindows::Words("HUD_JammerAlert") == "Jammer Alert" && modwindows::Words("low_oxygen") == "low oxygen" && modwindows::Words("EMPAlert2") == "EMPAlert2");
    CHECK(modwindows::Words("NN_") == "" && modwindows::Words("Tail2Alert") == "Tail2 Alert");
}
