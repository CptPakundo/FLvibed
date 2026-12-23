// core\game\screens\levelgate.h (pure): does the game's dealer test the player's level, from the jump before the test (audit 199_).
// The forms are the ones read in the running game (scratch measurements of lane levelreq, 17 Nov 2026, peek at 0x480499 / 0x482E95 / 0x4B948D).
#include "test.h"

#include "game/screens/levelgate.h"

void Test_levelgate()
{
    using levelgate::Tests;
    // vanilla HD Edition without MPRep: JZ past the test when not single player
    CHECK(Tests(true, 0x74, 0x28) && Tests(true, 0x74, 0x0A) && Tests(true, 0x74, 0x1B));
    // HD Edition's MPRep.dll at load: the displacement 0, the jump lands on the test (the option's EB too, with MPRep.dll left on)
    CHECK(Tests(true, 0x74, 0x00) && Tests(true, 0xEB, 0x00));
    // "Remove level requirements" (with its MPRep_no_level_reqs.dll): JMP past the test
    CHECK(!Tests(true, 0xEB, 0x28) && !Tests(true, 0xEB, 0x0A) && !Tests(true, 0xEB, 0x1B));
    // a NOP'd jump: the test always runs
    CHECK(Tests(true, 0x90, 0x90));
    // unknown forms (another mod's hook) and an unreadable site: no level claimed
    CHECK(!Tests(true, 0xE9, 0x00) && !Tests(true, 0x90, 0x00) && !Tests(true, 0xCC, 0xCC));
    CHECK(!Tests(false, 0x74, 0x28));
}
