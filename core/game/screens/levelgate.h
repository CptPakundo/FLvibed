// FLvibed - does the game's dealer test the player's level now? (pure; audit 199_)
// The dealer's purchase check 0x47FEF0 and its row availability 0x482E00 each reach their level test through one 2-byte jump
// after SinglePlayer() (flexe.h DealerLevelGateBuy / DealerLevelGateShow). What sits there differs by install, and is read
// from the running game, never assumed:
//   74 xx  vanilla JZ: the test runs in single player (FLvibed's level words already ask single player: PlayerLevel)
//   EB xx  HD Edition's installer option "Remove level requirements": the jump always skips the test
//   EB 00 / 74 00  HD Edition's MPRep.dll rewrites the displacement to 0 at load: the jump lands on the test, which always runs
//   90 90  a NOP'd jump: the test always runs
// Anything else (another mod's hook, an unreadable byte): unknown, read as "no test", so FLvibed never claims a level need the
// game may not have; the game's own refusal line still speaks for itself.
#pragma once
#include <cstdint>

namespace levelgate
{
// op, disp: the jump's two bytes as the running game holds them; read = false when they could not be read
inline bool Tests(bool read, uint8_t op, uint8_t disp)
{
    if (!read)
        return false;
    if (disp == 0 && (op == 0x74 || op == 0xEB)) // lands on the next instruction: the test
        return true;
    if (op == 0x74) // conditional on SinglePlayer(): tested in single player
        return true;
    if (op == 0x90 && disp == 0x90)
        return true;
    return false; // EB xx (the option) or unknown
}
} // namespace levelgate
