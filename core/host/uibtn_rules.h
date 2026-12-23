// FLvibed's native buttons (uibtn.cpp): is the control at a remembered address still the one FLvibed made? Pure: tests\unit\uibtn_rules_test.cpp.
#pragma once
#include <cstring>

namespace uibtnrules
{
// A control lives in a window of the game's, and the game frees it with that window (a load in flight rebuilds the whole
// HUD). Its address alone does not say it is still ours: the game's next control of the same class can be built at the
// freed address, and is in the control list there. Read in game 21 Nov 2026 (audit 282_): after a load from the pause menu
// the new NeuroNet box's NNMissionLogButton stood at the old maneuver bar's FLvibedAutopilotButton's address, and the
// button's state, applied there, showed that switch button (the classic box's icon above HUD 2's target card). So the
// control must still hang under the window it was made in and still carry the name it was made with.
// `parentNow` / `nameNow` are read from the address now (nameNow null: unreadable); `parentMade` / `nameMade` were given at
// its creation.
inline bool StillOurs(unsigned parentNow, const char* nameNow, unsigned parentMade, const char* nameMade)
{
    return parentMade != 0 && nameMade && nameMade[0] && nameNow && parentNow == parentMade && strncmp(nameNow, nameMade, 32) == 0;
}

// FLvibed's page in place of the game's, asked for while a question of the Options window stands (leaving a changed page +0x84A, "press a
// key" +0x84C, the resolution's countdown +0x84D): no. The game's own page buttons take no click then (PrefsMessage 0x4AC0A0 answers only the
// question's two buttons); FLvibed's covered the question, whose answer and countdown went on unseen (seen in the bench, 19 Dec 2026).
inline bool MayCoverGamePage(bool leaveAsks, bool keyAsked, bool sizeAsks) { return !leaveAsks && !keyAsked && !sizeAsks; }
} // namespace uibtnrules
