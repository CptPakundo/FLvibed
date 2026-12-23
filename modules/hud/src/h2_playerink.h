// WHO IS WHO BY COLOUR, one rule for every place that names another player (CHAT, GROUP, the trade window, a request in flight): in the order the
// game marks a player's ship in (Freelancer.exe 0x45A4E0: his group, then his standing), the player himself before it as its CHAT window has him
// (grey, 0xBB80). What is not known has no colour: never a guess. docs\game\multiplayer.md "Players and the group".
#pragma once
#include "h2/h2_model.h"

#include "game/attitude.h"
#include "game/mpgroup.h"

namespace h2
{
constexpr int kOwnPlayerRgb = 0xB6B6B6; // the player's own row in the game's CHAT window (its style 0xBB80)
inline uint32_t g_testGroupRgb = 0;     // TEST ONLY (`hud2 core dock groupink`): the group's colour for a picture, 0 the rule's
// THE GROUP'S COLOUR: h2_model.h GroupRgbOf (the one place it is said; the flight HUD's arrows read it too), the test's over it
inline int GroupRgb(const GameColours& c) { return static_cast<int>(g_testGroupRgb ? g_testGroupRgb : GroupRgbOf(c)); }
// a standing's, 0 none: not asked, or neutral, which is white
inline int StandRgb(const GameColours& c, bool asked, float attitude)
{
    return !asked ? 0 : attitude::Hostile(attitude) ? static_cast<int>(StandingRgb(c, kHostile)) : attitude::Friendly(attitude) ? static_cast<int>(StandingRgb(c, kFriendly)) : 0;
}
// what is asked for, as the game's GROUP button shows it while it waits (0x45DA50): two ships and arrows, three ships; the file under DATA
inline const char* RequestPicture(bool trade) { return trade ? "INTERFACE\\NeuroNet\\icons\\NN_traderequest.3db" : "INTERFACE\\NeuroNet\\icons\\NN_grouprequest.3db"; }
inline int PlayerRgb(const GameColours& c, const mpgroup::Player& p) { return p.own ? kOwnPlayerRgb : p.mate ? GroupRgb(c) : StandRgb(c, p.attitudeAsked, p.attitude); }
} // namespace h2
