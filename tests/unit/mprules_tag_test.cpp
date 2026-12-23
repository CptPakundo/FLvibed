// The multiplayer permission tag (core\mprules_tag.h): only the whole line counts - a player's chat relayed by FLHook as a
// server line ("Name: [flvibed autopilot=off]", 28 Oct 2026) must never grant or take permission.
#include "mprules_tag.h"

#include "test.h"

void Test_mprules_tag()
{
    int v = -1;
    CHECK(ParseMpTag(L"[flvibed autopilot=on]", v) && v == 2);
    CHECK(ParseMpTag(L"  [FLvibed Autopilot=TRAVEL] ", v) && v == 1);
    CHECK(ParseMpTag(L"[flvibed autopilot=off]", v) && v == 0);
    CHECK(ParseMpTag(L"[flvibed autopilot=full]", v) && v == 2);
    CHECK(ParseMpTag(L"[flvibed autopilot=all]", v) && v == 2);
    // FLHook's relay of a player's line (the real one, 28 Oct 2026) and other prefixed forms
    CHECK(!ParseMpTag(L"FLvTest22: [flvibed autopilot=off]", v));
    CHECK(!ParseMpTag(L"[flvibed autopilot=on]: hello", v)); // a player NAMED like the tag
    CHECK(!ParseMpTag(L"Test server rules: [flvibed autopilot=on]", v));
    CHECK(!ParseMpTag(L"[flvibed autopilot=on] [flvibed autopilot=off]", v));
    CHECK(!ParseMpTag(L"[flvibed autopilot=maybe]", v));
    CHECK(!ParseMpTag(L"[flvibed autopilot=]", v));
    CHECK(!ParseMpTag(L"[flvibed autopilot=on", v));
    CHECK(!ParseMpTag(L"", v));
    // the chat log's tag-only line (kept out of the log): the shape, from a server only
    CHECK(IsMpTagLine(0x10000, L"[flvibed autopilot=on]"));
    CHECK(IsMpTagLine(0, L"[FLvibed Autopilot=bogus]")); // (any value: the shape alone)
    CHECK(!IsMpTagLine(1, L"[flvibed autopilot=on]"));    // a player's
    CHECK(!IsMpTagLine(0x10000, L"FLvTest22: [flvibed autopilot=off]"));
    CHECK(!IsMpTagLine(0x10000, L"[flvibed autopilot=on] [x]"));
    CHECK(!IsMpTagLine(0x10000, L"[flvibed autopilot=]")); // 20 characters
    CHECK(!IsMpTagLine(0x10000, L"[flvibed autopilot=on"));
    CHECK(!IsMpTagLine(0x10000, nullptr));
}
