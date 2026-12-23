// The game's two key roll halves (USER_Z_ROTATE's float, 0 or +1, and USER_Z_UNROTATE's, 0 or -1; flexe KeyRollPos / KeyRollNeg) and the gyro's part in them
// (core\host\input.cpp RollKeys; the rule: pure, unit test tests\unit\rollkeys_test.cpp). The game WRITES a half on a key's press and on its release (the HUD camera's
// OnEvent, docs\game\ai.md "Roll / levelling": not polled, not each frame), so a half that stands is the player's part plus ours only until the game writes it again.
// Each half remembers what we last wrote, the player's part then and ours: a half that still holds exactly what we wrote has the remembered player's part (ours is in
// it); any other value was written by the game since, and IS the player's part. We write player + ours (a half never leaves 0 .. +-1) and remember both; when ours
// ends, the player's part alone is written back - a held key keeps its value, a key tapped while the gyro rolled still gives its roll, and the gyro does not stop
// because a key was pressed and let go (review of 21 Dec 2026). The game's own value of a key is the whole 1, so ours alone stops just short of it: a key pressed
// while the gyro rolls at its full writes another value than ours, and is seen.
#pragma once

namespace rollhalves
{
struct Half
{
    float wrote = 0;  // what we last wrote into the half
    float player = 0; // the player's part in it then
    float ours = 0;   // our part in it then

    // The player's part in `stands`, the half as it is now (a NaN the game left is no part)
    float Player(float stands) const { return stands != stands ? 0.0f : stands == wrote ? player : stands; }

    // The value to write for our part `add` (same sign as the half: + for the first, - for the other); remembered as written. `positive`: the half's sign.
    float Put(float stands, float add, bool positive)
    {
        player = Player(stands);
        ours = add;
        const float most = player >= 1.0f || player <= -1.0f ? 1.0f : 0.99999994f; // (the next float under 1)
        float v = player + add;
        v = positive ? (v < 0.0f ? 0.0f : v > most ? most : v) : (v > 0.0f ? 0.0f : v < -most ? -most : v);
        wrote = v;
        return v;
    }
};
} // namespace rollhalves
