// The threat sphere's own reads of the game (GitHub 86, audit 284_ 3.1), once a frame in flight: the camera and its kind,
// the objects round the player, the rounds flying at it, the missiles homing on it, every hit report with its source and
// the scanner's range. The player ship's pose and the target come from HUD 2's frame (it read them already); the rules
// make the model (threat_rules.h).
#pragma once
#include "threat_rules.h"

namespace threatscreen
{
// Fills `in` but its flying, clock, loads, pose and target (the caller's). `after`: the last report the rules took
// (Carry::reportSeq); `tick`: HUD 2's model read the contacts this frame (its scan is the frame's memo: the objects' list
// is read in full then, threat_rules.h ObjectList); `loads`: the game's loads; `untaken`: the attackers of the reports no
// fall has taken yet (Carry::untaken: read as objects that did something, so a solar's share of the next fall finds it).
// False, with nothing read, when not in space.
bool Read(threatrules::In& in, unsigned after, bool tick, unsigned loads, const std::vector<threatrules::Carry::Seen>& untaken);
// What the last Read saw of the game's reports and the camera, for the test verb.
struct Stat
{
    bool hostCall = false; // the host's report list answered
    unsigned camera = 0;   // the game's current-camera pointer
    unsigned cameraSet = 0; // the space state's camera set (exe::CameraSet), 0 unresolved
    bool scannerRead = false;
    unsigned scannerArch = 0; // the mounted scanner's archetype (ai::MountedArch, its data cross-check)
    bool fullRead = false;    // this frame read the objects' list in full
    unsigned frames = 0, fullReads = 0; // since launch: the frames read, those with a full read
};
const Stat& LastStat();
} // namespace threatscreen
