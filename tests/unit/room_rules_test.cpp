// A dealer's click while the room changes (core\game\room_rules.h; the fork's CB-160 and CB-161).
#include "game/room_rules.h"

#include "test.h"

void Test_room_rules()
{
    using namespace room;
    const Change still;
    for (int role = 0; role < 8; ++role)
        CHECK(!DropsClick(still, role));
    CHECK(!Fades(still) && !ForgetsClick(still));

    Change out, in, camera, scene;
    out.fadingOut = in.fadingIn = scene.cursorOff = true;
    camera.cameraMoves = camera.cursorOff = true; // (the game takes the cursor off for its moves)
    for (const Change& c : {out, in, scene})
    {
        CHECK(DropsClick(c, kTrader) && DropsClick(c, kShipDealer) && DropsClick(c, kEquipmentDealer));
        CHECK(!DropsClick(c, 0) && !DropsClick(c, 1)); // a bar's guest is the game's own matter
    }
    // a camera move keeps the click, but not for another room
    CHECK(!DropsClick(camera, kTrader) && ForgetsClick(camera) && !Fades(camera));
    CHECK(Fades(out) && Fades(in));
    CHECK(!Fades(scene)); // his own script may end with the cursor still off: he opens
}
