// The game's difficulty levels (core\game\difficulty.h): the Options slider's four stops and the scales behind them.
#include "game/difficulty.h"

#include "test.h"

void Test_difficulty()
{
    using namespace difficulty;
    CHECK(ScaleOf(GodMode) == 0.0f && ScaleOf(Easy) == 0.5f && ScaleOf(Average) == 1.0f && ScaleOf(Hard) == 1.5f);
    CHECK(ScaleOf(-1) == -1.0f && ScaleOf(kLevels) == -1.0f); // no level: Choose refuses it before it touches anything
    for (int l = 0; l < kLevels; ++l)
        CHECK(LevelOf(ScaleOf(l)) == l);
    CHECK(LevelOf(0.504f) == Easy); // (two decimals in the file)
    CHECK(LevelOf(0.75f) == -1 && LevelOf(2.0f) == -1 && LevelOf(-1.0f) == -1);
}
