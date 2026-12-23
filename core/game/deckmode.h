// FLvibed - the Large size's margins and text: a handheld held in the hands crops nothing, so the safe margins that televisions
// need go, and the text is larger. docs\design\hud2_flight.md 5.4; who turns it on: `hud_size`, core\game\hudsize.h.
// Pure: g_on is set once a frame by hudsize::Apply and read by the layouts, so the tests set it too.
#pragma once

namespace deckmode
{
inline bool g_on = false;

// text_size at Large, the maintainer's pick from the frames at 100 / 120 / 135. A size the player chose stays theirs.
constexpr int kTextSize = 120, kTextSizeDefault = 100;
inline int TextSize(bool deck, int chosen) { return deck && chosen == kTextSizeDefault ? kTextSize : chosen; }

// The edge gutter left at Large: no safe area, only enough that a plate's rim does not touch the bezel (fractions of W / H).
constexpr float kGutterW = 0.0125f, kGutterH = 0.015f;

// The flight HUD's margins: the spec's value, or the gutter. The ...Of forms take Large as a caller hands it in (HUD 2's
// frame: its copy of g_on).
inline float FlightSideOf(bool deck, float spec) { return deck ? kGutterW : spec; }
inline float FlightTopBottomOf(bool deck, float spec) { return deck ? kGutterH : spec; }
inline float FlightSide(float spec) { return FlightSideOf(g_on, spec); }
inline float FlightTopBottom(float spec) { return FlightTopBottomOf(g_on, spec); }

// The docked screens' safe area (the prompt lane, the strip, the character card): 0.05 W / 0.05 H, or the gutter.
inline float SideW() { return g_on ? kGutterW : 0.05f; }
inline float EdgeH() { return g_on ? kGutterH : 0.05f; }
// The prompt lane's band: its bottom at the safe edge, 0.04 H tall.
inline float LaneBottomH() { return 1.0f - EdgeH(); }
inline float LaneTopH() { return LaneBottomH() - 0.04f; }
} // namespace deckmode
