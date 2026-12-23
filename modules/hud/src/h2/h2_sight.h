// WHAT THE PLAYER'S EYES ASK of HUD 2's look, laid over it AFTER the faction's row, so no faction brings it back: the Dark Mode
// (OW 2402 "AMOLED Black": the content itself is what deserves to be visible, outlines and frames "either non-existent or just barely
// visible, while maintaining its recognizeable shape") and the colour-blind presets (OW 2065). One function for the look (Suit: the
// flight frame's, every page's and every other house's on a page), one for the game's own standing colours (SightStanding), so both
// places colours come from take one table. Pure: no game, no state.
#pragma once
#include <cstdint>

namespace h2
{
struct Look;
enum SightSet : int
{
    kSightOwn = 0,    // the game's and the faction's colours
    kSightRedGreen,   // red and green look alike (protanopia, deuteranopia)
    kSightBlueYellow, // blue and yellow look alike (tritanopia)
    kSights,
};
enum DarkSet : int
{
    kDarkOff = 0,
    kDarkOn, // the setting's most (dark_mode; h2_gamefill.h holds it there: the DARKER of before reads as this)
};
// `dark` and `colours` into a look made by LookFor (h2_house.h); `hostile` (0: none given) the game's hostile standing colour as the
// player sees it (h2_model.h StandingRgb: the install's, the colour-blind preset's over it) fills the hostile family, so every
// part drawn in it - the crosshair over an enemy, the enemy marks - follows the game's colours (the maintainer, OW 2503: "Game's
// colours", as the friendly ones do)
void Suit(Look& k, int dark, int colours, uint32_t hostile = 0);
// A panel's ground where it is drawn apart, under a thing of the game's: Dark Mode's black, else `own`
uint32_t GroundRgb(int dark, uint32_t own);
// a standing's colour (h2_model.h Attitude) or the waypoint's: the preset's, else `own`, the install's
// (no Attitude's number: as 2, kFriendly's, every waypoint mark and the navigation line wore the allies' green: h2_model.h asserts it)
constexpr int kSightWaypoint = 3;
uint32_t SightStanding(int colours, int attitude, uint32_t own);
} // namespace h2
