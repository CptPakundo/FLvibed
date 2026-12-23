// Mode detection (gamemode.h).
#include "gamemode.h"

#include "clock.h"

#include "fl.h"
#include "modeflow.h"
#include "room.h"
#include "safemem.h"
#include "ui/winplates.h"

namespace gamemode
{
const char* Name(Mode m)
{
    switch (m)
    {
    case Mode::Menu: return "menu";
    case Mode::Docked: return "docked";
    case Mode::Space: return "space";
    case Mode::SpaceUi: return "space-ui";
    case Mode::Cutscene: return "cutscene";
    }
    return "?";
}

bool SpaceWindowOpen()
{
    static ULONGLONG at = 0;
    static bool open = false;
    const ULONGLONG now = flclock::WallMs64();
    if (now - at >= 100)
    {
        at = now;
        open = false;
        for (const char* n : {"NeuroNetNavMap", "NN_Inventory", "NeuroNetStoryStar", "NN_PlayerInfo", "NN_Help"})
            if (uiclick::FindVisible(n))
            {
                open = true;
                break;
            }
    }
    // (any other window of the game's that HUD 2 does not draw - the cargo scan, INVENTORY's BEST PRICES, which hides NN_Inventory: without it the mode read
    // flight under the paused world and every button but View was dead there. Asked each time: held presses are let go when the mode leaves the flight)
    return open || winplates::CaughtLeft();
}

// The game's facts for modeflow::DetectFrom, each read only when it asks.
namespace
{
struct GameFacts
{
    bool (*flightViewOnly)();
    bool (*spaceWindowOpen)();
    bool Docked() const { return fl::PlayerBase() != 0; }
    bool InFlight() const { return fl::PlayerIObj() != nullptr; }
    bool CutsceneCamera() const
    {
        const u32 cam = fl::CurrentCamera();
        return exe::CamCutscene.is(cam) || exe::CamDocking.is(cam);
    }
    // Freelancer switches to the arrow cursor while a NeuroNet window takes the mouse - and also while the cursor rests on the HUD, or
    // while a box over the flight stands (the cargo demand), which are still flight.
    bool ArrowCursor() const { return _stricmp(fl::CursorName(), "arrow") == 0; }
    bool FlightViewOnly() const { return flightViewOnly && flightViewOnly(); }
    bool WindowOpen() const { return spaceWindowOpen && spaceWindowOpen(); }
};
} // namespace

Mode Detect(bool (*flightViewOnly)(), bool (*spaceWindowOpen)())
{
    return modeflow::DetectFrom(GameFacts{flightViewOnly, spaceWindowOpen});
}
} // namespace gamemode
