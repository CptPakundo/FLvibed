// core\ui\hud2_roots.h (pure): every native flight root has its row, wanted things are kept, an alert goes only with a home, and a root with no
// row is left alone (the seam audit logs it, nothing hides it).
#include "test.h"

#include "../../modules/hud/src/archlook.h"
#include "../../core/ui/hud2_roots.h"

void Test_hud2_roots()
{
    using namespace hudroots;
    for (const char* wanted : {"Targetable_Objects", "HUD_Waypoint", "NN_GroupControl", "BriefingParentWindow", "MissionObjectiveWindow", "CommText"})
    {
        const Row* r = Find(wanted);
        CHECK(r && r->action == Keep);
    }
    for (const char* gone : {"HUD_Maneuvers", "HUD_Target", "HUD_ContactList", "HUD_Status", "HUD_Core", "HUD_CruiseProgress", "HUD_DamageIndicator", "MsgWin"})
    {
        const Row* r = Find(gone);
        CHECK(r && r->action == Hide);
    }
    const Row* nn = Find("NN_MainButton");
    CHECK(nn && nn->action == KeepNoArt);
    for (const char* alert : {"MissileAlert", "RadiationAlert", "TrailAlert", "LagAlert", "NN_ArrivalText"})
    {
        const Row* r = Find(alert);
        CHECK(r && r->action == Home && r->home[0]);
    }
    CHECK(Find("SomeModsWindow") == nullptr);
    CHECK(Find("NN_Scanner") == nullptr); // (a window, not the HUD: HUD 2 draws it from its own controls, h2_menus_caught.cpp)
    CHECK(Find(nullptr) == nullptr);
    CHECK(strcmp(ActionName(nullptr), "unknown") == 0);
    // no name twice
    for (const Row& a : kRows)
    {
        int n = 0;
        for (const Row& b : kRows)
            n += strcmp(a.name, b.name) == 0;
        CHECK(n == 1);
    }
    // CommKept (mode tests U2 seam S4): hudvis.cpp's rule before the seam was `!pagerun::Standing()`: the comm window kept
    // with no page, hidden under one (issue 89); its row stays Keep
    for (int page = 0; page < 2; ++page)
        CHECK(CommKept(page != 0) == !(page != 0));
    CHECK(Find("CommText") && Find("CommText")->action == Keep);
    // the NeuroNet box's children by name (audit 282_): every window's switch keeps the box, every icon and the background are art,
    // and neither name is the other (a cached switch's address holding the new box's NNNavmapButtonRoot is not a switch)
    for (const char* s : {"NNNavmapButton", "NNInventoryButton", "NNMissionLogButton", "NNPlayerInfoButton", "NNHelpButton"})
    {
        CHECK(NNSwitchName(s) && !NNArtName(s));
        char root[40];
        snprintf(root, sizeof(root), "%sRoot", s);
        CHECK(NNArtName(root) && !NNSwitchName(root));
    }
    CHECK(NNArtName("NNBackground") && !NNSwitchName("NNBackground"));
    for (const char* other : {"", "NN", "NeuroNetNavMap", "FLvibedAutopilotButton", "ManeuverButton0", "NNButton"})
        CHECK(!NNSwitchName(other) && !NNArtName(other));
    CHECK(!NNSwitchName(nullptr) && !NNArtName(nullptr));
    // a flight's first frames: closed before it, open from its first UI pass to HUD 2's first frame, and once a flight
    FlightGap g;
    CHECK(!g.Step(false, false, 5) && !g.Open(5) && !g.MarksOff(5));
    CHECK(g.Step(true, false, 10) && g.Open(10) && g.MarksOff(10) && g.Step(true, false, 10.04));
    g.Drew(false, false, false); // (its marks not drawn yet)
    g.Drew(true, true, false);   // (a scene's bars still going)
    g.Drew(true, true, true);
    CHECK(g.Open(10.04));
    g.Drew(false, false, true);
    CHECK(!g.Open(10.04)&& !g.Step(true, false, 10.05) && !g.MarksOff(10.05) && !g.Step(true, false, 60));
    // a scene in the flight: no gap (its lines are the scene's), but the game's marks off to its last frame, so the next flight's first, which draws
    // them with what stood the frame before, has none; then that flight's gap
    CHECK(!g.Step(false, true, 61) && g.MarksOff(61) && !g.Step(false, true, 200) && g.MarksOff(200));
    CHECK(g.Step(true, false, 262) && g.MarksOff(262));
    // HUD 2 never draws: the game's pieces are the game's again after kGapMost, and stay so in this flight
    CHECK(g.Step(true, false, 262 + kGapMost * 0.9) && !g.Step(true, false, 262 + kGapMost) && !g.MarksOff(262 + kGapMost) && !g.Step(true, false, 290));
    CHECK(!g.Step(false, false, 291) && !g.Open(291) && !g.MarksOff(291));
    // the HUD hidden by the player: HUD 2's first frame closes it too, with no marks (they never come), but not under a scene's bars
    CHECK(g.Step(true, false, 300));
    g.Drew(true, true, false);
    CHECK(g.Step(true, false, 300.05));
    g.Drew(true, false, false);
    CHECK(!g.Open(300.05) && !g.Step(true, false, 300.06) && !g.MarksOff(300.06));
    // the game's HUD comes back for a worker that is gone at once, for one that is slow (a busy PC; a job begun while the game loaded) only
    // when the flight itself has waited the whole deadline
    using archlook::WaitOver;
    CHECK(WaitOver(true, 0) && !WaitOver(false, 0) && !WaitOver(false, archlook::kStuckS) && WaitOver(false, archlook::kStuckS + 0.01));
}
