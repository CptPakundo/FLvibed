// FLvibed - the per-surface CPU profile of HUD 2 (TEST ONLY, hidden, default off; the debug verb `prof`, debugverbs.cpp).
// What every HUD 2 surface costs the game's thread per frame, so the GPU conversions after PX4 go in the order of their cost
// (the maintainer's "near-zero performance cost" target, 3 Dec 2026: all of HUD 2 at most ~0.5 ms per frame).
//
// Scopes, each a string literal (kept by pointer):
// - prof::Scope s("name", prof::kRoot): a surface at its call site in core's frame (coreframe.cpp, the HUD door, the subtitles):
//   QueryPerformanceCounter time and the thread's cycles (QueryThreadCycleTime: time the thread was not running is left
//   out). The outermost roots of a frame summed are its HUD 2 total.
// - kPart: a finer split inside a root (QueryPerformanceCounter only).
// - prof::Submit s("name", vertices, draws): one of the three submit sites (core\game\render.cpp End, core\ui\hud2_kit_d3d8.cpp
//   Submit, modules\hud\src\hud2.cpp ArchPass's kept lists "submit.kept"): its time, one pass, its vertices and draw calls
//   charged to every scope open around it (each scope's "submit" and counts are inclusive), so each surface splits into build
//   and submit. A submit (and a lap) has a row per scope it is in.
// - The logic's perf::Scope entries (core\log.h) inside a root, bridged while the profile runs (perf::SetScopeHook), and HUD 2's
//   kit tags (hud2kit::RecordTag, the design bench's part cuts; the profile's own sink, hud2kit::SetLapSink) as laps: a tag runs to the next tag, an
//   empty tag, a submit (it draws the whole pass: the surface's) or the end of the scope around it. Outside every root neither is recorded.
// Each scope's self time is its time less its children's; the shares rank self time against the HUD 2 total, so they sum to
// 100 % (a root's self row is its time not split further).
// Under another program's load the game's thread loses the core for milliseconds at a time, and that wall time lands in
// whichever scope is open. A frame whose roots' wall time exceeds their thread cycles by more than 25 us + 5 % is
// "disturbed"; the medians, shares and build / submit split read the undisturbed frames when at least a tenth of them (and
// 10) are, and the dump says which it read. TotalsNow's means (hud, submit, px4) are over every frame.
//
// Off (the default) every scope costs one test of a global; with it off nothing is recorded and nothing drawn changes.
// `prof on` arms it, the next frame start (NewFrame, outside every scope) starts it: it measures its own cost first (a few
// thousand empty scopes, about a millisecond) and the thread's cycles per microsecond (three 1 ms spins, the fastest kept).
// Game thread only (the thread of the frame it started on; other threads' scopes are not recorded).
#pragma once
#include "common.h"

#include <iosfwd>
#include <string>

namespace prof
{
extern bool g_on; // recording this frame (set only at NewFrame)

enum Kind : u8
{
    kRoot,   // a surface at core's call site: time + thread cycles; the outermost ones sum to the HUD 2 total
    kPart,   // a finer split inside a root
    kSubmit, // a submit site (Submit below)
    kBridge, // a perf::Scope inside a root (log.h)
    kLap,    // a kit tag inside a root
    kKinds
};

int Enter(const char* name, Kind kind); // the stack depth before it, the token Leave takes (-1: not recorded)
void Leave(int token);                  // closes every scope above `token` (a fault's skipped scopes too)
void Counts(u32 vertices, u32 draws);   // one pass of a submit: charged to every open scope

class Scope
{
  public:
    Scope(const char* name, Kind kind) : tok_(g_on ? Enter(name, kind) : -1) {}
    ~Scope()
    {
        if (tok_ >= 0)
            Leave(tok_);
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

  private:
    int tok_;
};

// One submit: its pass's vertices and draw calls (computed by the caller only while On()).
class Submit
{
  public:
    Submit(const char* name, u32 vertices, u32 draws) : tok_(g_on ? Enter(name, kSubmit) : -1)
    {
        if (tok_ >= 0)
            Counts(vertices, draws);
    }
    ~Submit()
    {
        if (tok_ >= 0)
            Leave(tok_);
    }
    Submit(const Submit&) = delete;
    Submit& operator=(const Submit&) = delete;

  private:
    int tok_;
};

inline bool On() { return g_on; }

// The frame's start (coreframe OnFrame, beside perf::NewFrame): closes the frame (its HUD 2 total, its length), applies on /
// off / reset.
void NewFrame();
// The kit's lap sink (hud2kit::SetLapSink takes it while the profile is armed: debugverbs.cpp).
void Tag(const char* tag);
bool Armed();

// The verb: prof [on | off | reset | dump [file] | status]. dump: per scope the median and p90 per frame (self, inclusive, a
// root's thread time), calls, vertices, passes, draws, its submit part and share; the HUD 2 total, the whole frame, build
// against submit (also without PX4's scopes, hud2.px4.*), and the profile's own cost. A file name is written next to the DLL
// unless it holds a path.
std::string Command(std::istream& in);

// Tests: the clocks the profile reads instead of QueryPerformanceCounter / QueryThreadCycleTime (null: the real ones), the
// first's ticks per second, and the cycles per microsecond to use instead of measuring them; no self-measurement with them set.
void SetClocks(long long (*ticks)(), unsigned long long (*cycles)(), long long ticksPerSec, double cyclesPerUs);
std::string Dump(); // dump's text
// One scope's row of the dump (false: the name never ran in the window); us per frame, over the frames it ran in.
struct Row
{
    double share = 0; // % of the HUD 2 total (self time; over the frames read: the undisturbed ones, Totals::cleanRead)
    double mean = 0;  // self time per frame read (0 in a frame it did not run)
    double selfMed = 0, selfP90 = 0, inclMed = 0, inclP90 = 0, threadMed = 0, threadP90 = 0;
    double waitMean = 0, waitP90 = 0; // roots only: wall minus thread time, over EVERY frame it ran in (the undisturbed filter does not apply); no cause is claimed
    double submit = 0, calls = 0, verts = 0, passes = 0, draws = 0; // means per frame it ran in
    long framesRan = 0;
    const char* parent = nullptr; // the scope it first opened in (null: none)
};
bool RowOf(const char* name, Kind kind, Row& out, const char* parent = nullptr); // (parent: the row inside that scope only)
// The window's totals: frames, the HUD 2 total's median and p90 (us), means per frame (us) of the total, its submits, PX4's
// scopes and their submits.
struct Totals
{
    long frames = 0;
    double hudMed = 0, hudP90 = 0, threadMed = 0, threadP90 = 0, frameMed = 0;
    double hud = 0, submit = 0, px4 = 0, px4Submit = 0, verts = 0, passes = 0;
    long notTimed = 0; // scope runs past the table or the depth, or left open
    int clean = 0;     // undisturbed frames in the ring (the roots' wall time within 25 us + 5 % of their thread time)
    bool cleanRead = false; // the medians and rows read only those (enough of them), else every frame
};
Totals TotalsNow();
} // namespace prof
