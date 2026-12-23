// FLvibed's native buttons (core\host\uibtn.*): their ids and what HUD 2 asks of its hotspots. Created by the host through the
// game's own icon-button factory (0x5A0C90), so the game's hit test, hover, click sound and click-vs-fire arbitration apply
// (docs\design\autopilot.md "The autopilot button on the maneuver bar", settings.md 3.1): the host creates, places and shows them, routes their clicks to the logic and lets the logic set their state.
#pragma once

enum UiButton : int
{
    kUiBtnBar = 1,         // the fifth maneuver-bar button (the Advanced Autopilot), parented to HUD_Maneuvers
    kUiBtnOptionsPage = 2, // the FLVIBED page button in the game's Options screen (NN_Preferences' free slot)
    // HUD 2's hotspots, kUiBtnHud2 + slot (slot 0 .. kUiBtnHud2Count - 1, the logic's numbering: SetHudHotspots)
    kUiBtnHud2 = 100,
    kUiBtnHud2Count = 64
};

// Whether a maneuver's button on the bar is lit: it runs, and FLvibed's autopilot does not fly by it (the autopilot's own button is the one lit then).
// The game's own bar (core\host\uibtn.cpp), the pad's badges on it and HUD 2's row (modules\hud\src\h2_manfill.cpp) ask it.
constexpr bool ManeuverLit(bool runs, bool autopilotFlies) { return runs && !autopilotFlies; }

// What stands over the maneuver bar, or in its place, this frame (core's frame tells: coreframe.cpp BarSays)
struct BarOver
{
    bool flight = false;  // free flight, by the frame's mode and by what is seen now
    bool paused = false;  // the game is paused
    bool window = false;  // a window of the game's is open or on its way, or it cannot be told
    bool options = false; // FLvibed's options page
    bool hidden = false;  // the whole HUD is hidden (hudhold.h)
    bool hud2 = false;    // HUD 2 stands: the game's bar does not
    bool scene = false;   // a scene runs
};
// Whether the logic draws the autopilot's button in its state's colour (barbutton.cpp), its own mesh put away meanwhile (uibtn.cpp, by SetUiButton's
// `drawn`). It draws over the whole game, so only where nothing stands over the bar; else the mesh stands, in its rest colour.
constexpr bool BarPictureDrawn(bool lit, bool enabled, const BarOver& o)
{
    return (lit || !enabled) && o.flight && !o.paused && !o.window && !o.options && !o.hidden && !o.hud2 && !o.scene;
}
// The bar was laid out in the frame `laid`: its buttons stand in that one and the next (the layout runs in the game's update, the draw after it).
// Later their controls keep their last state, which says nothing.
constexpr bool BarLaidOut(unsigned laid, unsigned now) { return laid != 0 && now - laid <= 1; }

// One HUD 2 hotspot as the logic wants it this frame: a rectangle in back-buffer pixels (x0 < x1, y0 < y1) and whether it is shown
// (an unshown one is hidden and not hit-testable).
struct HudHotspot
{
    float x0, y0, x1, y1;
    int shown;
};
