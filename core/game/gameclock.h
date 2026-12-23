// FLvibed - the game clock and the world clock (research\evidence\timing\probe_report.md section 4).
// Game time (NowSec) = the sum of the dt the game passes FrameUpdate: the decision timers read it, and it stands still
// while the game is paused. It is NOT the world's time below 10 fps: single player's physics steps the world by at most
// 0.0999 s a frame (Common.dll's step, docs\game\engine.md "Frame / game state"), so at 3 fps game time runs 3.3 times
// ahead of the ships. World time (WorldSec) = the sum of each frame's world step (min(dt, that clamp) in single player,
// dt in multiplayer, which sub-steps all of it): a rate from world positions (a closing speed, the player's velocity, a
// round's predicted hit time) divides by it. Both follow the TEST ONLY debug `fixeddt` (each frame 1/fps of game time,
// the game as fast as it draws). UI / HUD animation, profiling, frame pacing (fpscap) and the logs' time stamps stay on
// wall time. Header only; unit test tests\unit\gameclock_test.cpp.
//
// Who advances it: core's frame, once per frame unless the game is paused (core\game\coreframe.cpp; the game's own dt runs on through a pause). The state is a
// C++17 inline variable at global scope: core\game is one instance for the whole logic (tools\build\core_once.py proves it), so
// the subtitles' calls into core\game read the same clock. With neither the core frame's modules on it stands still. The host
// never includes it.
//
// Starts at one day, not 0: the callers' "0 = never" stamps (a static ULONGLONG at = 0) then read as long ago against
// every window they measure (the longest 30 min), as they did against GetTickCount64's uptime.
//
// A logic hot reload restarts the clock (dev: FLvibedLogic.dll is unloaded, every static and inline variable starts
// again) - together with every stamp taken from it, which live in the same DLL: the stamps are 0 (never) again and the
// clock is back at one day, so each timer starts fresh (a window in progress is forgotten, as before a reload: the
// logic's state was reset anyway). In the release build `reload` restarts the same linked-in logic without re-running
// static initialisers: the clock and its stamps both carry on. Either way the clock never runs backwards against a
// stamp taken from it. What must never be compared with it: the host's own stamps (CommHeardAt, PlayerHit's tick),
// which are wall time (GetTickCount64 / GetTickCount in the never-reloaded host).
#pragma once
#include "common.h"

namespace gameclock
{
constexpr double kStartSec = 86400.0; // one day (above)
inline double g_nowSec = kStartSec;
inline double g_worldSec = kStartSec;

// Once per game frame: the frame's game dt in seconds. 0 (paused), negative, NaN or absurd (> 1 h) adds nothing.
inline void Advance(double dtSeconds)
{
    if (dtSeconds > 0 && dtSeconds < 3600)
        g_nowSec += dtSeconds;
}
// The NeuroNet pause (core\host\input.cpp): the game's own pause stays off, so the game's dt and GamePaused (to every
// caller but the space update and FrameUpdate) run on, while the world stands still for kWorldPauseHoldMs of wall time
// after the HUD's last stamp (nnpage.cpp, each frame a window holds it). The HUD stamps here beside the host
// (NoteWorldPause), so the world clock knows the world stood still. A logic reload forgets the stamp: the world may
// count as running for up to kWorldPauseHoldMs.
constexpr u32 kWorldPauseHoldMs = 250;
inline u32 g_worldPauseAt = 0; // wall ms of the last stamp; 0 = never
inline bool g_worldHeldLast = false;
inline u32 g_worldFrames = 0;
inline void NoteWorldPause(u32 wallMs) { g_worldPauseAt = wallMs ? wallMs : 1; }
// Does the NeuroNet pause hold the world at wall time `wallMs` (the u32 difference: right across the wrap)?
inline bool WorldHeld(u32 wallMs) { return g_worldPauseAt && wallMs - g_worldPauseAt < kWorldPauseHoldMs; }
// Once per game frame beside Advance (the same dt, the same pause gate): the world's step, min(dt, stepMax). stepMax
// 0, negative or NaN = no clamp (multiplayer, or the game's clamp not read: logged by the caller). The same dt as
// Advance's adds nothing when it adds nothing there. `held` = the NeuroNet pause holds the world this frame (WorldHeld):
// no step, and none on the frame after it either (the space update may read the wall clock before or after our frame
// does, so the hold's last frame is not sure; it costs one frame after a pause, nothing in play).
inline void AdvanceWorld(double dtSeconds, double stepMax, bool held = false)
{
    const bool skip = held || g_worldHeldLast;
    g_worldHeldLast = held;
    if (skip || !(dtSeconds > 0 && dtSeconds < 3600))
        return;
    g_worldSec += stepMax > 0 && dtSeconds > stepMax ? stepMax : dtSeconds;
    ++g_worldFrames;
}
// The frames in which the world was stepped (AdvanceWorld added a step): what a wait for the game's answer counts (the
// autopilot's settle: a maneuver submitted under the pause's tail is not taken until the world runs).
inline u32 WorldFrames() { return g_worldFrames; }
// Game time in seconds (the decision timers' clock; the rate estimates still read it until they move to WorldSec).
inline double NowSec() { return g_nowSec; }
// World time in seconds: how far the world has been stepped (a rate from world positions divides by it).
inline double WorldSec() { return g_worldSec; }
// Game time in milliseconds, 64 bits: the stand-in for GetTickCount64 (ULONGLONG stamps and windows).
inline unsigned long long NowMs64() { return static_cast<unsigned long long>(g_nowSec * 1000.0); }
// Game time in milliseconds, 32 bits like GetTickCount: `NowMs() - stamp < window` stays right across the wrap
// (49.7 days of game time after the start).
inline u32 NowMs() { return static_cast<u32>(NowMs64()); }
// The clock of what is said (the subtitles, the comm's lines in the HUD): the wall's, still while the voices stand - under the
// game's own pause and the NeuroNet's -, so a line goes on with its voice from where both stopped. Told once per game frame
// (core\game\coreframe.cpp) whether they stand; `wall` = flclock::WallSec(), whose reader is flclock::SpeechSec().
inline double g_speechLag = 0;  // seconds it has stood in all
inline double g_speechAt = -1;  // its reading while it stands, under 0 it runs
inline double SpeechSec(double wall) { return g_speechAt >= 0 ? g_speechAt : wall - g_speechLag; }
inline void HoldSpeech(bool held, double wall)
{
    if (held && g_speechAt < 0)
        g_speechAt = wall - g_speechLag;
    else if (!held && g_speechAt >= 0)
        g_speechLag = wall - g_speechAt, g_speechAt = -1;
}
// Tests only: put both clocks at `sec`.
inline void Reset(double sec = kStartSec)
{
    g_speechLag = 0, g_speechAt = -1;
    g_nowSec = g_worldSec = sec;
    g_worldPauseAt = 0;
    g_worldHeldLast = false;
    g_worldFrames = 0;
}
} // namespace gameclock
