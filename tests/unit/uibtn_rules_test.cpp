// core\host\uibtn_rules.h (pure): a native button's remembered address is ours only while the control there hangs under the window it was
// made in and carries the name it was made with (audit 282_: a load in flight built a NeuroNet switch button at the freed bar button's address).
#include "test.h"

#include "../../core/host/uibtn_rules.h"
#include "../../core/ui_buttons.h"

void Test_uibtn_rules()
{
    // the autopilot's picture on the bar: only for a state the mesh cannot show, only where nothing stands over the bar or in its place
    {
        BarOver free;
        free.flight = true;
        CHECK(BarPictureDrawn(true, true, free) && BarPictureDrawn(false, false, free) && !BarPictureDrawn(false, true, free));
        CHECK(!BarPictureDrawn(true, true, BarOver{})); // a base, a menu, anything not told
        for (bool BarOver::*over : {&BarOver::paused, &BarOver::window, &BarOver::options, &BarOver::hidden, &BarOver::hud2, &BarOver::scene})
        {
            BarOver o = free;
            o.*over = true;
            CHECK(!BarPictureDrawn(true, true, o) && !BarPictureDrawn(false, false, o));
        }
        CHECK(BarLaidOut(7, 7) && BarLaidOut(7, 8) && !BarLaidOut(7, 9) && !BarLaidOut(0, 1) && !BarLaidOut(0, 0));
        CHECK(ManeuverLit(true, false) && !ManeuverLit(true, true) && !ManeuverLit(false, false));
    }
    using uibtnrules::StillOurs;
    const unsigned bar = 0x28A7D040, newBox = 0x2ABE2010;
    // the bar button where it was made
    CHECK(StillOurs(bar, "FLvibedAutopilotButton", bar, "FLvibedAutopilotButton"));
    // the case seen in game: the address now holds the new NeuroNet box's switch button (another name, another parent)
    CHECK(!StillOurs(newBox, "NNMissionLogButton", bar, "FLvibedAutopilotButton"));
    // another control under the same window at that address (a new HUD_Maneuvers built where the old one stood)
    CHECK(!StillOurs(bar, "ManeuverButton0", bar, "FLvibedAutopilotButton"));
    // our name under another window (a button of ours made again elsewhere is a new record, not this one)
    CHECK(!StillOurs(newBox, "FLvibedAutopilotButton", bar, "FLvibedAutopilotButton"));
    // names that share a prefix are not the same control
    CHECK(StillOurs(0x1000, "PauseButtonBox5", 0x1000, "PauseButtonBox5"));
    CHECK(!StillOurs(0x1000, "PauseButtonBox4", 0x1000, "PauseButtonBox5"));
    // unreadable or never made: not ours (fails closed)
    CHECK(!StillOurs(bar, nullptr, bar, "FLvibedAutopilotButton"));
    CHECK(!StillOurs(0, "FLvibedAutopilotButton", 0, "FLvibedAutopilotButton"));
    CHECK(!StillOurs(bar, "", bar, ""));
    CHECK(!StillOurs(bar, "FLvibedAutopilotButton", bar, nullptr));
    // FLvibed's options page never covers a question of the game's Options window
    using uibtnrules::MayCoverGamePage;
    CHECK(MayCoverGamePage(false, false, false));
    CHECK(!MayCoverGamePage(true, false, false));
    CHECK(!MayCoverGamePage(false, true, false));
    CHECK(!MayCoverGamePage(false, false, true));
    CHECK(!MayCoverGamePage(true, false, true)); // (the resolution's, asked by the same leave)
}
