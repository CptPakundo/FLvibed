// What hud2.cpp (the game's side of HUD 2's frame) and hud2_command.cpp (its test verbs, `hud2 ...`) share: the state the verbs
// read and set, named here once. Internal: included by those two alone.
#pragma once
#include "hud2_frame.h"
#include "hud2_impl.h"
#include "game/screens/reticle_model.h"
#include "game/screens/reticle_rules.h"
#include "game/screens/threat_model.h"
#include "game/screens/threat_rules.h"

#include <fstream>
#include <string>
#include <vector>

namespace hud2
{
struct PerfStat
{
    float update = 0, render = 0; // ms, smoothed
    int drawn = 0;
};
struct ReticleStat
{
    double sum = 0, max = 0; // the facts' own cost (ms), over `frames` flying frames
    unsigned frames = 0;
    std::ofstream file; // `hud2 reticle trace`: one line a frame while armed
    int left = 0;
};
struct ThreatStat
{
    double sum = 0, max = 0; // the facts' own cost (ms), over `frames` flying frames
    unsigned frames = 0;
    // the thread's own cycles in the facts (QueryThreadCycleTime: only while this thread ran), once a test asked the verb:
    // a wall-clock maximum with few cycles was this thread waiting on the PC's other work, not the facts' own
    bool cycles = false;
    double cycSum = 0, cycMax = 0, cycWall = 0; // cycles summed, the most in one frame, the wall time (ms) of the frames summed
    std::ofstream file; // `hud2 threat trace`: one threatmodel::Frame a line (JSON) while armed
    int left = 0;
    bool loggedGuess = false, loggedClosing = false, loggedScanner = false; // (each fallback said once a session)
};

// hud2.cpp's state (each named where it stands)
extern FrameState g_fs;
extern int g_force;
extern float g_slow;
extern PerfStat g_perf;
extern bool g_cursorHiddenNote;
extern reticlerules::Carry g_reticleCarry;
extern ReticleStat g_reticleStat;
extern threatrules::Carry g_threatCarry;
extern ThreatStat g_threatStat;
extern reticlemodel::Model& g_reticle;
extern threatmodel::Model& g_threat;
extern std::vector<surfacerange::Range> g_ranges;
extern std::string g_coreWhy;
} // namespace hud2
