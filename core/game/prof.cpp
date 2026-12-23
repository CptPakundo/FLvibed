// The per-surface CPU profile of HUD 2 (prof.h: what it records and how; TEST ONLY, off by default).
#include "prof.h"

#include "clock.h"
#include "log.h"

#include <istream>
#include <sstream>

namespace prof
{
bool g_on = false;

namespace
{
constexpr int kNames = 160; // scope names (a name past it is counted in `dropped`, never timed)
constexpr int kRing = 4096; // the frames the medians and p90s read (the newest; the sums run over the whole window)
constexpr int kDepth = 64;  // open scopes

struct Name
{
    const char* name = nullptr;
    Kind kind = kRoot;
    int parent = -1; // the scope it first opened inside (-1: none)
    bool px4 = false; // PX4's (hud2.px4.*): build against submit is also told without them
    // this frame
    long long incl = 0, self = 0, sub = 0;
    unsigned long long cyc = 0;
    u32 calls = 0, verts = 0, passes = 0, draws = 0;
    bool touched = false;
    // the window
    long long sIncl = 0, sSelf = 0, sSub = 0;
    unsigned long long sCyc = 0, sCalls = 0, sVerts = 0, sPasses = 0, sDraws = 0;
    long framesRan = 0;
};
struct Open
{
    int slot;
    long long t0;
    unsigned long long c0;
    long long child, sub; // the children's time; the submits' time inside it
    bool px4, outerPx4;
};
struct Frame // a frame's totals (the ring) and their sums (the window)
{
    long long wall = 0, hud = 0, rootWall = 0, submit = 0, px4 = 0, px4Sub = 0;
    unsigned long long hudCyc = 0, verts = 0, passes = 0, draws = 0, scopes[kKinds] = {};
    bool disturbed = false; // the thread lost the core inside the roots (Disturbed)
};
// A frame whose outermost roots took longer on the wall clock than on the thread's cycles by more than 25 us + 5 %: the
// thread was off the core inside HUD 2 (another program's load), and the lost time sits in whichever scope was open - not
// that scope's cost. The rows read the undisturbed frames (when there are enough of them).
bool Disturbed(double rootWallUs, double rootThreadUs) { return rootWallUs - rootThreadUs > 25.0 + 0.05 * rootWallUs; }

Name g_names[kNames];
int g_used = 0;
long g_dropped = 0, g_tooDeep = 0, g_leftOpen = 0;
Open g_stack[kDepth];
int g_depth = 0;
std::vector<float> g_ringSelf, g_ringIncl, g_ringCpu; // [slot * kRing + frame], us; -1: did not run that frame
std::vector<float> g_ringSub;                         // its submits' time that frame, us
std::vector<Frame> g_ringFrame;
int g_ringPos = 0, g_ringCount = 0;
Frame g_frame, g_sum;
long g_frames = 0;
long long g_lastFrame = 0, g_since = 0;
bool g_armed = false, g_resetWanted = false;
DWORD g_thread = 0;
double g_cycPerUs = 0;
double g_costNs[2] = {}; // the profile's own cost per scope: a root (with its cycle reads), any other

long long (*g_ticksFn)() = nullptr;
unsigned long long (*g_cyclesFn)() = nullptr;
long long g_tps = 0;
double g_testCycPerUs = 0;

// (core\clock.h's cost clock: real time on the real thread, never the bench's virtual one)
long long Ticks() { return g_ticksFn ? g_ticksFn() : flclock::CostTicks(); }
unsigned long long Cycles() { return g_cyclesFn ? g_cyclesFn() : flclock::ThreadCycles(); }
long long Tps()
{
    if (!g_tps)
        g_tps = flclock::CostTicksPerSec();
    return g_tps;
}
double Us(long long ticks) { return static_cast<double>(ticks) * 1e6 / static_cast<double>(Tps()); }
double CycUs(unsigned long long c) { return g_cycPerUs > 0 ? static_cast<double>(c) / g_cycPerUs : 0; }

// A name's row: by its text and kind; a submit and a lap also by the scope they are in (each surface's own submit row, each
// surface's own "list" tag)
int Slot(const char* name, Kind kind)
{
    const int parent = g_depth > 0 ? g_stack[g_depth - 1].slot : -1;
    const bool byParent = kind == kSubmit || kind == kLap;
    for (int i = 0; i < g_used; ++i)
        if (g_names[i].name == name && g_names[i].kind == kind && (!byParent || g_names[i].parent == parent))
            return i;
    for (int i = 0; i < g_used; ++i)
        if (g_names[i].kind == kind && (!byParent || g_names[i].parent == parent) && strcmp(g_names[i].name, name) == 0)
            return i;
    if (g_used >= kNames)
    {
        ++g_dropped;
        return -1;
    }
    Name& n = g_names[g_used];
    n = Name();
    n.name = name, n.kind = kind;
    n.px4 = kind == kBridge && strncmp(name, "hud2.px4.", 9) == 0;
    n.parent = g_depth > 0 ? g_stack[g_depth - 1].slot : -1;
    return g_used++;
}

void PopOne(long long now)
{
    const Open& o = g_stack[--g_depth];
    long long d = now - o.t0;
    if (d < 0)
        d = 0;
    Name& n = g_names[o.slot];
    n.incl += d, n.self += d - o.child, ++n.calls, n.touched = true;
    unsigned long long c = 0;
    if (n.kind == kRoot)
        c = Cycles() - o.c0, n.cyc += c;
    const long long sub = n.kind == kSubmit ? d : o.sub;
    n.sub += sub;
    if (g_depth > 0)
    {
        Open& p = g_stack[g_depth - 1];
        p.child += d, p.sub += sub;
    }
    else
    {
        g_frame.hud += d, g_frame.hudCyc += c;
        if (n.kind == kRoot)
            g_frame.rootWall += d;
    }
    if (n.kind == kSubmit)
        g_frame.submit += d;
    if (o.outerPx4)
        g_frame.px4 += d, g_frame.px4Sub += sub;
}

void ClearNames()
{
    g_used = 0;
    g_dropped = g_tooDeep = g_leftOpen = 0;
}

void ResetWindow()
{
    for (int i = 0; i < g_used; ++i)
    {
        Name& n = g_names[i];
        n.sIncl = n.sSelf = n.sSub = 0;
        n.sCyc = n.sCalls = n.sVerts = n.sPasses = n.sDraws = 0;
        n.framesRan = 0;
    }
    g_sum = Frame();
    g_frames = 0;
    g_ringPos = g_ringCount = 0;
    g_dropped = g_tooDeep = g_leftOpen = 0;
    g_since = g_lastFrame = Ticks();
    g_resetWanted = false;
}

// The frame closes: its totals into the ring and the window, each name's too
void CloseFrame(long long now)
{
    if (g_depth > 0) // scopes a fault skipped (no unwinding): dropped, counted
        g_leftOpen += g_depth, g_depth = 0;
    g_frame.wall = now - g_lastFrame;
    g_lastFrame = now;
    if (g_ringSelf.empty())
    {
        g_ringSelf.assign(static_cast<size_t>(kNames) * kRing, -1.0f);
        g_ringIncl.assign(static_cast<size_t>(kNames) * kRing, -1.0f);
        g_ringCpu.assign(static_cast<size_t>(kNames) * kRing, -1.0f);
        g_ringSub.assign(static_cast<size_t>(kNames) * kRing, 0.0f);
        g_ringFrame.assign(kRing, Frame());
    }
    for (int i = 0; i < g_used; ++i)
    {
        Name& n = g_names[i];
        const size_t at = static_cast<size_t>(i) * kRing + g_ringPos;
        if (!n.touched)
        {
            g_ringSelf[at] = g_ringIncl[at] = g_ringCpu[at] = -1.0f;
            g_ringSub[at] = 0.0f;
            continue;
        }
        g_ringSelf[at] = static_cast<float>(Us(n.self));
        g_ringIncl[at] = static_cast<float>(Us(n.incl));
        g_ringSub[at] = static_cast<float>(Us(n.sub));
        g_ringCpu[at] = n.kind == kRoot ? static_cast<float>(CycUs(n.cyc)) : -1.0f;
        n.sIncl += n.incl, n.sSelf += n.self, n.sSub += n.sub, n.sCyc += n.cyc;
        n.sCalls += n.calls, n.sVerts += n.verts, n.sPasses += n.passes, n.sDraws += n.draws;
        ++n.framesRan;
        n.incl = n.self = n.sub = 0, n.cyc = 0, n.calls = n.verts = n.passes = n.draws = 0, n.touched = false;
    }
    g_frame.disturbed = g_cycPerUs > 0 && Disturbed(Us(g_frame.rootWall), CycUs(g_frame.hudCyc));
    g_ringFrame[g_ringPos] = g_frame;
    g_sum.wall += g_frame.wall, g_sum.hud += g_frame.hud, g_sum.submit += g_frame.submit;
    g_sum.px4 += g_frame.px4, g_sum.px4Sub += g_frame.px4Sub, g_sum.hudCyc += g_frame.hudCyc;
    g_sum.verts += g_frame.verts, g_sum.passes += g_frame.passes, g_sum.draws += g_frame.draws;
    for (int k = 0; k < kKinds; ++k)
        g_sum.scopes[k] += g_frame.scopes[k];
    g_frame = Frame();
    g_ringPos = (g_ringPos + 1) % kRing;
    if (g_ringCount < kRing)
        ++g_ringCount;
    ++g_frames;
}

// perf::Scope inside a root (log.h SetScopeHook); the two submit sites' own perf scopes are the Submit scopes' places
int BridgeEnter(const char* name)
{
    if (g_depth == 0 || strcmp(name, "render.End") == 0 || strcmp(name, "kit.Submit") == 0)
        return -1;
    return Enter(name, kBridge);
}

// The profile's own cost (empty scopes, timed in bulk) and the thread's cycles per microsecond (the fastest of three 1 ms
// spins: a spin the thread lost the core in reads fewer cycles, never more)
void Measure()
{
    if (g_ticksFn || g_cyclesFn)
    {
        g_cycPerUs = g_testCycPerUs;
        g_costNs[0] = g_costNs[1] = 0;
        return;
    }
    double best = 0;
    for (int k = 0; k < 3; ++k)
    {
        const long long t0 = Ticks();
        const unsigned long long c0 = Cycles();
        long long t = t0;
        while (Us(t - t0) < 1000)
            t = Ticks();
        const double r = static_cast<double>(Cycles() - c0) / Us(t - t0);
        best = r > best ? r : best;
    }
    g_cycPerUs = best;
    constexpr int kN = 2000;
    for (int k = 0; k < 2; ++k)
    {
        const int outer = Enter("prof.measure", kRoot);
        const long long t0 = Ticks();
        for (int i = 0; i < kN; ++i)
            Leave(Enter("prof.measure.scope", k == 0 ? kRoot : kPart));
        g_costNs[k] = Us(Ticks() - t0) * 1000.0 / kN;
        Leave(outer);
    }
    for (int i = 0; i < g_used; ++i)
        g_names[i] = Name();
    ClearNames();
    g_frame = Frame();
}

void Start()
{
    g_thread = GetCurrentThreadId();
    g_on = true;
    g_depth = 0;
    ClearNames();
    g_frame = Frame();
    Measure();
    perf::SetScopeHook(BridgeEnter, Leave);
    ResetWindow();
}

void Stop()
{
    perf::SetScopeHook(nullptr, nullptr);
    g_on = false;
    g_depth = 0;
}

void Quantiles(std::vector<float>& v, double& med, double& p90)
{
    med = p90 = 0;
    if (v.empty())
        return;
    std::sort(v.begin(), v.end());
    med = v[(v.size() - 1) / 2];
    size_t i = static_cast<size_t>(std::ceil(0.9 * static_cast<double>(v.size())));
    p90 = v[i > 0 ? i - 1 : 0];
}

// The frames the rows read: the undisturbed ones when at least a tenth of the ring (and 10) are, else all (said in the dump)
bool g_keepClean = false;
int CleanFrames()
{
    int n = 0;
    const int first = (g_ringPos - g_ringCount + kRing) % kRing;
    for (int k = 0; k < g_ringCount; ++k)
        n += g_ringFrame[(first + k) % kRing].disturbed ? 0 : 1;
    return n;
}
void ChooseFrames()
{
    const int clean = g_ringCount > 0 ? CleanFrames() : 0;
    g_keepClean = clean >= 10 && clean * 10 >= g_ringCount;
}
bool Kept(int f) { return !(g_keepClean && g_ringFrame[f].disturbed); }

// The ring's values of one name (or of the frames), oldest to newest: the kept frames it ran in
template <typename F> void FromRing(std::vector<float>& out, F value)
{
    out.clear();
    const int first = (g_ringPos - g_ringCount + kRing) % kRing;
    for (int k = 0; k < g_ringCount; ++k)
    {
        const int f = (first + k) % kRing;
        if (!Kept(f))
            continue;
        const float v = value(f);
        if (v >= 0)
            out.push_back(v);
    }
}

Row RowAt(int i)
{
    const Name& n = g_names[i];
    Row r;
    std::vector<float> v;
    const double ran = static_cast<double>(n.framesRan > 0 ? n.framesRan : 1);
    const size_t base = static_cast<size_t>(i) * kRing;
    FromRing(v, [base](int f) { return g_ringSelf[base + f]; });
    Quantiles(v, r.selfMed, r.selfP90);
    double self = 0, hud = 0, sub = 0;
    long kept = 0, ranKept = 0;
    const int first = (g_ringPos - g_ringCount + kRing) % kRing;
    for (int k = 0; k < g_ringCount; ++k)
    {
        const int f = (first + k) % kRing;
        if (!Kept(f))
            continue;
        ++kept, hud += Us(g_ringFrame[f].hud);
        if (g_ringSelf[base + f] >= 0)
            ++ranKept, self += g_ringSelf[base + f], sub += g_ringSub[base + f];
    }
    FromRing(v, [base](int f) { return g_ringIncl[base + f]; });
    Quantiles(v, r.inclMed, r.inclP90);
    if (n.kind == kRoot)
    {
        FromRing(v, [base](int f) { return g_ringCpu[base + f]; });
        Quantiles(v, r.threadMed, r.threadP90);
        // wait: the root's wall minus its thread time, over EVERY frame it ran in (the disturbed ones too: they are where it shows)
        const bool keep = g_keepClean;
        g_keepClean = false;
        FromRing(v, [base](int f) { return g_ringIncl[base + f] >= 0 && g_ringCpu[base + f] >= 0 ? std::max(0.0f, g_ringIncl[base + f] - g_ringCpu[base + f]) : -1.0f; });
        g_keepClean = keep;
        double sw = 0;
        for (const float w : v)
            sw += w;
        r.waitMean = v.empty() ? 0.0 : sw / static_cast<double>(v.size());
        Quantiles(v, sw, r.waitP90);
    }
    r.share = hud > 0 ? 100.0 * self / hud : 0.0;
    r.mean = kept > 0 ? self / kept : 0.0;
    r.submit = ranKept > 0 ? sub / ranKept : 0.0;
    r.calls = n.sCalls / ran, r.verts = n.sVerts / ran, r.passes = n.sPasses / ran, r.draws = n.sDraws / ran;
    r.framesRan = n.framesRan;
    r.parent = n.parent >= 0 ? g_names[n.parent].name : nullptr;
    return r;
}

const char kKindLetter[kKinds + 1] = "RPSBL";
} // namespace

int Enter(const char* name, Kind kind)
{
    if (!g_on || GetCurrentThreadId() != g_thread)
        return -1;
    if ((kind == kBridge || kind == kLap) && g_depth == 0)
        return -1;
    if (kind == kSubmit && g_depth > 0 && g_names[g_stack[g_depth - 1].slot].kind == kLap)
        PopOne(Ticks()); // (a submit draws the whole pass: the part its last tag began ends here, the submit is the surface's)
    if (g_depth >= kDepth)
    {
        ++g_tooDeep;
        return -1;
    }
    const int slot = Slot(name, kind);
    if (slot < 0)
        return -1;
    Open& o = g_stack[g_depth];
    const bool parentPx4 = g_depth > 0 && g_stack[g_depth - 1].px4;
    o.slot = slot, o.child = 0, o.sub = 0;
    o.px4 = parentPx4 || g_names[slot].px4;
    o.outerPx4 = g_names[slot].px4 && !parentPx4;
    ++g_frame.scopes[kind];
    o.c0 = kind == kRoot ? Cycles() : 0;
    o.t0 = Ticks(); // last: the set-up above is not the scope's
    return g_depth++;
}

void Leave(int token)
{
    if (token < 0 || token >= g_depth)
        return;
    const long long now = Ticks();
    while (g_depth > token)
        PopOne(now);
}

void Counts(u32 vertices, u32 draws)
{
    for (int i = 0; i < g_depth; ++i)
    {
        Name& n = g_names[g_stack[i].slot];
        n.verts += vertices, ++n.passes, n.draws += draws;
    }
    g_frame.verts += vertices, ++g_frame.passes, g_frame.draws += draws;
}

void Tag(const char* tag)
{
    if (!g_on || g_depth == 0 || GetCurrentThreadId() != g_thread)
        return;
    if (g_names[g_stack[g_depth - 1].slot].kind == kLap) // the lap before it ends here
        PopOne(Ticks());
    if (tag && *tag && g_depth > 0)
        Enter(tag, kLap);
}

bool Armed() { return g_armed; }

void NewFrame()
{
    if (!g_on && !g_armed) // (off: this test is all it costs)
        return;
    if (g_on)
        CloseFrame(Ticks());
    if (g_armed && !g_on)
        Start();
    else if (!g_armed && g_on)
        Stop();
    if (g_on && g_resetWanted)
        ResetWindow();
}

void SetClocks(long long (*ticks)(), unsigned long long (*cycles)(), long long ticksPerSec, double cyclesPerUs)
{
    g_ticksFn = ticks, g_cyclesFn = cycles;
    g_tps = ticks ? ticksPerSec : 0;
    g_testCycPerUs = cyclesPerUs;
}

std::string Dump()
{
    std::ostringstream o;
    char line[512];
    const double frames = static_cast<double>(g_frames > 0 ? g_frames : 1);
    std::vector<float> v;
    double med = 0, p90 = 0;
    sprintf_s(line, "prof %s: %ld frames over %.2f s (%.0f fps); medians / p90 over the last %d frames\n", g_on ? "on" : "off", g_frames,
              Us(g_sum.wall) / 1e6, g_sum.wall > 0 ? g_frames / (Us(g_sum.wall) / 1e6) : 0.0, g_ringCount);
    o << line;
    g_keepClean = false; // (the whole frame and the total first over every frame)
    FromRing(v, [](int f) { return static_cast<float>(Us(g_ringFrame[f].wall)); });
    Quantiles(v, med, p90);
    sprintf_s(line, "frame: median %.0f us, p90 %.0f us (wall, frame start to frame start)\n", med, p90);
    o << line;
    FromRing(v, [](int f) { return static_cast<float>(Us(g_ringFrame[f].hud)); });
    Quantiles(v, med, p90);
    double cmed = 0, cp90 = 0;
    FromRing(v, [](int f) { return static_cast<float>(CycUs(g_ringFrame[f].hudCyc)); });
    Quantiles(v, cmed, cp90);
    sprintf_s(line, "HUD 2 total, every frame: median %.1f us, p90 %.1f us (wall); roots' thread time median %.1f us, p90 %.1f us; %.1f %% of the frame\n", med,
              p90, cmed, cp90, g_sum.wall > 0 ? 100.0 * g_sum.hud / g_sum.wall : 0.0);
    o << line;
    {
        // the tail, every frame (the quiet-window timings, tools\test\quietprof.ps1, read it: without it a run is void): mean,
        // median, p90, p99 and the worst frame of the HUD 2 total and of the frame
        auto tail = [&](auto value, double* out) // out: mean, p50, p90, p99, max
        {
            std::vector<float> t;
            FromRing(t, value);
            for (int k = 0; k < 5; ++k)
                out[k] = 0;
            if (t.empty())
                return;
            double sum = 0;
            for (const float x : t)
                sum += x;
            std::sort(t.begin(), t.end());
            const auto at = [&t](double q)
            {
                const size_t i = static_cast<size_t>(std::ceil(q * static_cast<double>(t.size())));
                return static_cast<double>(t[i > 0 ? i - 1 : 0]);
            };
            out[0] = sum / static_cast<double>(t.size()), out[1] = at(0.5), out[2] = at(0.9), out[3] = at(0.99), out[4] = t.back();
        };
        double h[5], w[5];
        tail([](int f) { return static_cast<float>(Us(g_ringFrame[f].hud)); }, h);
        tail([](int f) { return static_cast<float>(Us(g_ringFrame[f].wall)); }, w);
        sprintf_s(line, "tail, every frame (%d frames): HUD 2 total us mean %.1f p50 %.1f p90 %.1f p99 %.1f max %.1f; frame us mean %.0f p50 %.0f p90 %.0f p99 %.0f max %.0f\n",
                  g_ringCount, h[0], h[1], h[2], h[3], h[4], w[0], w[1], w[2], w[3], w[4]);
        o << line;
    }
    {
        double wmean = 0, wmed = 0, wp90 = 0;
        FromRing(v, [](int f) { return static_cast<float>(std::max(0.0, Us(g_ringFrame[f].rootWall) - CycUs(g_ringFrame[f].hudCyc))); });
        for (const float w : v)
            wmean += w;
        wmean = v.empty() ? 0.0 : wmean / static_cast<double>(v.size());
        Quantiles(v, wmed, wp90);
        sprintf_s(line, "roots' wait, every frame (wall minus thread time; cause not determined): mean %.1f us, median %.1f us, p90 %.1f us\n", wmean, wmed, wp90);
        o << line;
    }
    const int clean = g_ringCount > 0 ? CleanFrames() : 0;
    ChooseFrames();
    if (g_keepClean)
    {
        FromRing(v, [](int f) { return static_cast<float>(Us(g_ringFrame[f].hud)); });
        Quantiles(v, med, p90);
        sprintf_s(line, "HUD 2 total, undisturbed frames (%d of %d; the rest lost the core inside HUD 2: roots' wall - thread > 25 us + 5 %%): median %.1f us, p90 %.1f us;"
                        " the lines and rows below read these\n", clean, g_ringCount, med, p90);
    }
    else
        sprintf_s(line, "undisturbed frames %d of %d: too few, the lines and rows below read every frame (lost-core time sits in whatever scope was open)\n", clean,
                  g_ringCount);
    o << line;
    sprintf_s(line, "per frame: vertices %.0f, passes %.1f, draw calls %.1f (means)\n", g_sum.verts / frames, g_sum.passes / frames, g_sum.draws / frames);
    o << line;
    double hud = 0, sub = 0, px4 = 0, px4Sub = 0;
    long kept = 0;
    {
        const int first = (g_ringPos - g_ringCount + kRing) % kRing;
        for (int k = 0; k < g_ringCount; ++k)
        {
            const int f = (first + k) % kRing;
            if (!Kept(f))
                continue;
            const Frame& fr = g_ringFrame[f];
            ++kept, hud += Us(fr.hud), sub += Us(fr.submit), px4 += Us(fr.px4), px4Sub += Us(fr.px4Sub);
        }
        const double n = kept > 0 ? static_cast<double>(kept) : 1.0;
        hud /= n, sub /= n, px4 /= n, px4Sub /= n;
    }
    const double outHud = hud - px4, outSub = sub - px4Sub;
    sprintf_s(line, "build / submit (means per frame): all %.1f / %.1f us (submit %.0f %%); PX4 (hud2.px4.*) %.1f / %.1f us; without PX4 %.1f / %.1f us (submit %.0f %%)\n",
              hud - sub, sub, hud > 0 ? 100 * sub / hud : 0.0, px4 - px4Sub, px4Sub, outHud - outSub, outSub, outHud > 0 ? 100 * outSub / outHud : 0.0);
    o << line;
    double sc[kKinds];
    for (int k = 0; k < kKinds; ++k)
        sc[k] = g_sum.scopes[k] / frames;
    const double ownUs = (sc[kRoot] * g_costNs[0] + (sc[kPart] + sc[kSubmit] + sc[kBridge] + sc[kLap]) * g_costNs[1]) / 1000.0;
    sprintf_s(line, "own cost: %.0f ns a root scope, %.0f ns any other; scopes per frame R %.1f P %.1f S %.1f B %.1f L %.1f: about %.1f us a frame (%.1f %% of the HUD 2 total, most of it inside it); cycles %.1f per us\n",
              g_costNs[0], g_costNs[1], sc[kRoot], sc[kPart], sc[kSubmit], sc[kBridge], sc[kLap], ownUs, hud > 0 ? 100 * ownUs / hud : 0.0, g_cycPerUs);
    o << line;
    if (g_dropped || g_tooDeep || g_leftOpen)
    {
        sprintf_s(line, "NOT TIMED: %ld scope runs past the name table (%d names), %ld past depth %d, %ld left open by a fault\n", g_dropped, kNames, g_tooDeep,
                  kDepth, g_leftOpen);
        o << line;
    }
    o << "rank share% mean/fr | self med p90 | incl med p90 | thread med p90 | wait mean p90 (every frame) | submit/fr | calls/fr verts/fr passes/fr draws/fr | ran% | kind name < parent\n";
    std::vector<std::pair<int, Row>> rows;
    for (int i = 0; i < g_used; ++i)
        if (g_names[i].framesRan > 0)
            rows.emplace_back(i, RowAt(i));
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second.share > b.second.share; });
    int rank = 0;
    for (const auto& [i, r] : rows)
    {
        const Name& n = g_names[i];
        const char* lap = n.kind == kLap ? "#" : "";
        const char* plap = n.parent >= 0 && g_names[n.parent].kind == kLap ? "#" : "";
        sprintf_s(line, "%3d %5.1f %7.1f | %8.1f %8.1f | %8.1f %8.1f | %7.1f %7.1f | %7.1f %7.1f | %7.1f | %6.1f %7.0f %5.1f %5.1f | %5.1f | %c %s%s < %s%s\n", ++rank,
                  r.share, r.mean, r.selfMed, r.selfP90, r.inclMed, r.inclP90, r.threadMed, r.threadP90, r.waitMean, r.waitP90, r.submit, r.calls, r.verts, r.passes, r.draws,
                  100.0 * r.framesRan / frames, kKindLetter[n.kind], lap, n.name, plap, r.parent ? r.parent : "-");
        o << line;
    }
    return o.str();
}

bool RowOf(const char* name, Kind kind, Row& out, const char* parent)
{
    for (int i = 0; i < g_used; ++i)
    {
        const Name& n = g_names[i];
        if (n.kind != kind || strcmp(n.name, name) != 0 || n.framesRan <= 0)
            continue;
        if (parent && (n.parent < 0 || strcmp(g_names[n.parent].name, parent) != 0))
            continue;
        return ChooseFrames(), out = RowAt(i), true;
    }
    return false;
}

Totals TotalsNow()
{
    Totals t;
    std::vector<float> v;
    double unused = 0;
    t.frames = g_frames;
    t.clean = g_ringCount > 0 ? CleanFrames() : 0;
    ChooseFrames();
    t.cleanRead = g_keepClean;
    FromRing(v, [](int f) { return static_cast<float>(Us(g_ringFrame[f].hud)); });
    Quantiles(v, t.hudMed, t.hudP90);
    FromRing(v, [](int f) { return static_cast<float>(CycUs(g_ringFrame[f].hudCyc)); });
    Quantiles(v, t.threadMed, t.threadP90);
    FromRing(v, [](int f) { return static_cast<float>(Us(g_ringFrame[f].wall)); });
    Quantiles(v, t.frameMed, unused);
    const double frames = static_cast<double>(g_frames > 0 ? g_frames : 1);
    t.hud = Us(g_sum.hud) / frames, t.submit = Us(g_sum.submit) / frames, t.px4 = Us(g_sum.px4) / frames, t.px4Submit = Us(g_sum.px4Sub) / frames;
    t.verts = g_sum.verts / frames, t.passes = g_sum.passes / frames;
    t.notTimed = g_dropped + g_tooDeep + g_leftOpen;
    return t;
}

std::string Command(std::istream& in)
{
    std::string op;
    in >> op;
    if (op == "on")
    {
        g_armed = true;
        return g_on ? "prof on (already)" : "prof on (from the next frame)";
    }
    if (op == "off")
    {
        g_armed = false;
        return "prof off (from the next frame; dump still reads the window)";
    }
    if (op == "reset")
    {
        if (g_on)
            g_resetWanted = true;
        else
            ResetWindow();
        return "prof reset";
    }
    if (op == "dump")
    {
        std::string file;
        in >> file;
        std::string text = Dump();
        if (!file.empty())
        {
            const std::string path = file.find_first_of(":\\/") == std::string::npos ? DllDir() + file : file;
            FILE* f = nullptr;
            if (fopen_s(&f, path.c_str(), "wb") || !f)
                return "prof dump: cannot write " + path;
            fwrite(text.data(), 1, text.size(), f);
            fclose(f);
            text += "written to " + path + "\n";
        }
        if (text.size() > 50000)
            text = text.substr(0, 50000) + "\n(cut: dump <file> holds it all)\n";
        return text;
    }
    if (op.empty() || op == "status")
    {
        char line[200];
        sprintf_s(line, "prof %s%s; %ld frames in the window; %d names", g_on ? "on" : "off", g_armed != g_on ? (g_armed ? " (arming)" : " (stopping)") : "",
                  g_frames, g_used);
        return line;
    }
    return "usage: prof [on | off | reset | dump [file] | status]";
}
} // namespace prof
