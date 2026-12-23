// Logging API: one channel per module file or sink, the plain Log(), and perf:: CPU timing per entry point.
#pragma once
#include "common.h"

// Host: opens a module's log (fileName, e.g. "FLController.log") next to the DLL. Returns its channel; the plain Log() goes
// to the file opened last (the host's own lines: the controller's log, the subtitles' when the controller is off).
int LogOpen(HMODULE self, const char* fileName);
// Tests and tools: the plain Log() goes to `sink`, no file.
void LogSetSink(void (*sink)(const char* line), const char* dllDir);
// The logic's channels: one per module, so each module's lines stay in its own file (core\logic\module_log.h). Attaching
// makes `sink` the place of the plain Log() too, the lines of core\game itself: the channel attached last. Same sink, same
// channel (a reload attaches again). Returns the channel.
int LogAttach(void (*sink)(const char* line), const char* dllDir);
// `sink` keeps the plain Log() whatever attaches after it. The controller's does: a game with no startup movie starts both logics at the first frame, in either order,
// and core\game's lines then went to FLSubtitles.log, where the tools reading FLController.log saw neither faults nor sessions.
void LogClaimPlain(void (*sink)(const char* line));
int LogChannelOf(void (*sink)(const char* line)); // the channel of an attached sink, -1 without one
void LogTo(int channel, const char* line); // a finished line, into one channel
void LogV(int channel, const char* fmt, va_list args); // channel < 0: the plain Log()'s
void LogWriteLine(const char* line);
void Log(const char* fmt, ...);
// Directory containing FLvibed.dll (with trailing backslash): the game's EXE folder.
const std::string& DllDir();

// CPU time per entry point (debug `perf cpu` in the controller; the pattern of the subtitles' PerfScope, ported 24 Oct
// 2026 for "measure the bottleneck first"): perf::Scope s("name") adds the scope's QueryPerformanceCounter time to
// that name (a string literal: names are kept by pointer, at most 64; a scope whose name finds no place is counted and its name
// kept among the first eight, so Report and CostLine say what was not timed). NewFrame() once per frame counts the frames and
// closes the frame's sum of outermost scopes (nested scopes count for their own name only) for the worst frame.
// Report() prints the totals per frame since the last report and resets them. Game thread only; one table for the logic
// (only the controller reports it; the subtitles keep their own PerfScope).
namespace perf
{
double Now(); // seconds (QueryPerformanceCounter, or the clock SetClock gave)
// The clock Now() reads instead of QueryPerformanceCounter (null: the real one). For the unit tests only: a scope's length is then
// exact whatever the machine's load, and the reads can be counted.
void SetClock(double (*clock)());
class Scope
{
  public:
    explicit Scope(const char* name);
    ~Scope();
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

  private:
    int slot_;
    double t0_;
    int hook_; // the hook's token (-1: none)
};
// A listener of every scope (TEST ONLY: the HUD 2 profile, core\game\prof.h, while it runs): `enter` at a scope's start
// returns a token (-1: not wanted), `leave` takes it back at its end. Null (the default): one pointer test a scope.
void SetScopeHook(int (*enter)(const char* name), void (*leave)(int token));
void NewFrame(); // outside every scope (it also closes scopes a fault left open)
std::string Report();

// The player's log (audit 164_ bundle 3 idea 4): what the mod costs on the player's machine, from the counters above, which run
// in every build. Nothing new runs per frame: the slow-frame watch is NewFrame's own worst-frame compare against a threshold
// that is the lower of the worst frame and kSlowFrameSec. The lines name the scopes (code names) and the mode, never a path.
constexpr double kSlowFrameSec = 0.008; // half a 60 Hz frame of the mod's own work: a hitch on any machine (this PC's typical whole frame is well under 1 ms)
constexpr int kSlowFrameLines = 3;      // at most this many "[COST] slow frame" lines a session
constexpr long kSlowFrameAfter = 600;   // frames: the first ten seconds (the loads' one-time work) are not watched
// frames: a mode change's own work is not a hitch - the frames this long after a change (SetTag) are not watched, and a slow
// frame's line waits this long and is dropped when a change comes meanwhile, so the lines go to hitches in a steady mode
// (audit 192_: on the first launch all three went to the launch's mode changes within 17 s). Two counters a frame.
constexpr int kSlowFrameSettle = 120;
// "[COST] <frames> frames over <s> s; worst frame <us> us; per frame: <scope> <avg us> (worst <us>), ..." the costliest
// `top` scopes since the last Report(), without resetting anything; "; <n> scope runs untimed (table full, first <scope>)" after
// them when the table had no place for a name. Returns the length written.
int CostLine(char* out, size_t size, int top = 10);
// The mode the slow-frame line names (a string with static lifetime, set where the mode changes; null none).
void SetTag(const char* tag);
// Whether a cost line is due on a mode change (at most one per `everySec`): true once, then not for that long.
bool CostLineDue(double everySec = 600);
} // namespace perf

// FLvibed's own share of the game's start (audit 164_ bundle 9 idea 5): the named parts of its work on the game's thread
// before the game's first frame (the DLL's load: each module's start; each logic's init), summed per name, and one log
// line at the end of that frame. Host side; one table per DLL (the dev build's logic DLL keeps its own, never written).
namespace startclock
{
void Begin();                                 // the DLL's load: the clock the line's "after its load" counts from (first call only)
void Add(const char* part, double sec);       // a part (a string literal; at most 16 names, more fold into "other"); ignored once the line is out
void AddWithin(const char* part, double sec); // time inside a part (the symbol scans): named "of which", not summed again
// "FLvibed start: <ms> ms of its own on the game's thread before its first frame (<part> <ms>, ...; of which <part> <ms>);
// the first frame <s> s after its load". `now` from perf::Now(). Returns the length written. Closes the table.
int Line(char* out, size_t size, double now);
void Reset(); // (the tests)
} // namespace startclock
