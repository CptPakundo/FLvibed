// Log channels (a file of the host's or a sink of the logic's), the plain Log(), and the perf:: CPU time tables.
#include "log.h"
#include "log_scrub.h"

#include <cstdarg>

// A channel is a file of the host's (LogOpen) or a sink of the logic's (LogAttach).
struct LogChannel
{
    void (*sink)(const char* line);
    FILE* file;
};
static LogChannel g_channels[4] = {};
static int g_channelCount = 0;
static int g_plain = -1; // the plain Log()'s file: the one opened last
static CRITICAL_SECTION g_logLock;
static bool g_lockReady = false;
static std::string g_dllDir;
static std::string g_gameDir, g_profileDir; // what a file channel's lines name by "<game>" / "%USERPROFILE%" (log_scrub.h)
static std::string g_profileShort, g_userName; // the profile's 8.3 form; the user name as a folder elsewhere ("%USERNAME%")
static void (*g_sink)(const char* line) = nullptr;

int LogOpen(HMODULE self, const char* fileName)
{
    if (!g_lockReady)
    {
        InitializeCriticalSection(&g_logLock);
        g_lockReady = true;
    }
    char path[MAX_PATH] = {};
    GetModuleFileNameA(self, path, MAX_PATH);
    char* slash = strrchr(path, '\\');
    if (slash)
        slash[1] = 0;
    g_dllDir = path;
    // the game folder: the DLL's folder's parent when that is EXE (the install's layout), else the DLL's folder
    g_gameDir = logscrub::Trimmed(g_dllDir);
    const size_t cut = g_gameDir.find_last_of('\\');
    if (cut != std::string::npos && _stricmp(g_gameDir.c_str() + cut + 1, "EXE") == 0)
        g_gameDir.resize(cut);
    char profile[MAX_PATH] = {};
    const DWORD pn = GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH);
    g_profileDir = pn && pn < MAX_PATH ? profile : "";
    char shortProfile[MAX_PATH] = {};
    const DWORD sn = g_profileDir.empty() ? 0 : GetShortPathNameA(profile, shortProfile, MAX_PATH);
    g_profileShort = sn && sn < MAX_PATH && _stricmp(shortProfile, profile) != 0 ? shortProfile : "";
    char user[256] = {};
    const DWORD un = GetEnvironmentVariableA("USERNAME", user, sizeof(user));
    g_userName = un && un < sizeof(user) ? user : "";

    if (g_channelCount >= 4)
        return -1;
    const std::string logPath = g_dllDir + fileName;
    g_channels[g_channelCount] = {nullptr, _fsopen(logPath.c_str(), "w", _SH_DENYWR)};
    g_plain = g_channelCount;
    return g_channelCount++;
}

void LogSetSink(void (*sink)(const char* line), const char* dllDir)
{
    g_sink = sink;
    g_dllDir = dllDir ? dllDir : "";
}

static void (*g_claimed)(const char* line) = nullptr; // LogClaimPlain's sink

void LogClaimPlain(void (*sink)(const char* line))
{
    g_claimed = sink;
    g_sink = sink;
}

int LogAttach(void (*sink)(const char* line), const char* dllDir)
{
    if (!g_claimed || g_claimed == sink)
        LogSetSink(sink, dllDir);
    for (int i = 0; i < g_channelCount; ++i)
        if (g_channels[i].sink == sink)
            return i;
    if (g_channelCount >= 4)
        return -1;
    g_channels[g_channelCount] = {sink, nullptr};
    return g_channelCount++;
}

int LogChannelOf(void (*sink)(const char* line))
{
    for (int i = 0; i < g_channelCount; ++i)
        if (g_channels[i].sink == sink)
            return i;
    return -1;
}

void LogTo(int channel, const char* line)
{
    if (channel < 0 || channel >= g_channelCount)
        return;
    const LogChannel& c = g_channels[channel];
    if (c.sink)
    {
        c.sink(line);
        return;
    }
    if (!c.file || !g_lockReady)
        return;
    // no user name in a file a player may post (core\log_scrub.h): the game folder and the profile folder by name only
    std::string text(line);
    logscrub::Scrub(text, g_gameDir, g_profileDir, g_profileShort, g_userName);
    EnterCriticalSection(&g_logLock);
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(c.file, "[%02d:%02d:%02d.%03d] %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, text.c_str());
    fflush(c.file);
    LeaveCriticalSection(&g_logLock);
}

void LogWriteLine(const char* line) { LogTo(g_plain, line); }

void LogV(int channel, const char* fmt, va_list args)
{
    char buf[2048];
    vsnprintf(buf, sizeof(buf), fmt, args);
    buf[sizeof(buf) - 1] = 0;

    if (channel >= 0 && channel < g_channelCount)
        LogTo(channel, buf);
    else if (g_sink)
        g_sink(buf);
    else
        LogWriteLine(buf);
}

void Log(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    LogV(-1, fmt, args);
    va_end(args);
}

const std::string& DllDir() { return g_dllDir; }

// ---------------------------------------------------------------- perf (log.h)
namespace perf
{
namespace
{
struct Entry
{
    const char* name = nullptr;
    double total = 0, worst = 0; // seconds since the last report; the longest single call
    long calls = 0;
};
// the table's names (log.h); a name past it is counted in `dropped`, never timed. 128 since px4scope: the source holds 66 distinct
// literal names (53 on main before it; 64 was too few if a fight runs them all); 128 leaves room to double, for 2 KB more State
constexpr int kNames = 128;
constexpr int kOrder = 512;  // the scopes opened in one frame that `order:` keeps (a frame of the overlay's kit passes opens many; a fight's PX4 build ~160 since px4scope); past it a frame's later scopes are left out of `order:`, never written
constexpr int kDropNames = 8; // the first distinct names past the table, kept for the report
struct State
{
    Entry entries[kNames];
    int used = 0;
    long dropped = 0;                      // scope runs whose name found no place in the table
    const char* dropNames[kDropNames] = {}; // ... their first distinct names
    int dropNamesUsed = 0;
    int depth = 0;       // open scopes
    double frameAcc = 0; // this frame's outermost scopes so far
    double worstFrame = 0;
    long frames = 0;
    double since = 0;
    // The order the scopes opened in, for the fullest frame since the last report (`order:` in the report): the
    // refactor's check that the modules' entry points keep their sequence (tools\build\fingerprint.ps1).
    const char* order[kOrder] = {};
    int orderCount = 0;
    const char* fullest[kOrder] = {};
    int fullestCount = 0;
    // The slow-frame watch: NewFrame's one compare is against `watch`, the lower of the worst frame and kSlowFrameSec.
    double watch = 0;
};
State g_perf;
const char* g_tag = nullptr;  // the mode the slow-frame line names (kept over Report's reset)
int g_slowLines = 0;          // lines written this session (kept over Report's reset)
// A slow frame is held kSlowFrameSettle frames before its line is written, and dropped when the mode changes meanwhile; the
// frames after a mode change are not watched (audit 192_: the launch's mode changes spent all three lines in 17 s)
double g_held = 0;            // the held slow frame's length, s (0: none)
const char* g_heldTag = nullptr;
int g_heldLeft = 0;           // frames until it is written
int g_settleLeft = 0;         // frames since a mode change still not watched
double g_lastCostLine = -1;   // when CostLineDue last said yes (-1: never asked)
double (*g_clock)() = nullptr; // a test's clock (SetClock)
} // namespace

void SetClock(double (*clock)()) { g_clock = clock; }

double Now()
{
    if (g_clock)
        return g_clock();
    static LARGE_INTEGER freq = {};
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) / static_cast<double>(freq.QuadPart);
}

static int Slot(const char* name)
{
    // the name's own pointer first (a scope's literal: the usual case, no string compare over the table), then by its text
    // (the same name from another literal or module)
    for (int i = 0; i < g_perf.used; ++i)
        if (g_perf.entries[i].name == name)
            return i;
    for (int i = 0; i < g_perf.used; ++i)
        if (strcmp(g_perf.entries[i].name, name) == 0)
            return i;
    if (g_perf.used >= kNames)
    {
        // (the table is full: the run is counted, its name kept among the first few, so a report says what it did not time)
        ++g_perf.dropped;
        bool known = false;
        for (int i = 0; i < g_perf.dropNamesUsed && !known; ++i)
            known = g_perf.dropNames[i] == name || strcmp(g_perf.dropNames[i], name) == 0;
        if (!known && g_perf.dropNamesUsed < kDropNames)
            g_perf.dropNames[g_perf.dropNamesUsed++] = name;
        return -1;
    }
    g_perf.entries[g_perf.used].name = name;
    return g_perf.used++;
}

static int (*g_hookEnter)(const char*) = nullptr; // SetScopeHook's listener (TEST ONLY; null: one test a scope)
static void (*g_hookLeave)(int) = nullptr;
void SetScopeHook(int (*enter)(const char* name), void (*leave)(int token))
{
    g_hookEnter = enter && leave ? enter : nullptr;
    g_hookLeave = enter && leave ? leave : nullptr;
}

Scope::Scope(const char* name) : slot_(Slot(name)), t0_(Now()), hook_(g_hookEnter ? g_hookEnter(name) : -1)
{
    ++g_perf.depth;
    if (g_perf.orderCount < kOrder)
        g_perf.order[g_perf.orderCount++] = name;
}

Scope::~Scope()
{
    if (hook_ >= 0 && g_hookLeave)
        g_hookLeave(hook_);
    const double d = Now() - t0_;
    if (g_perf.depth > 0)
        --g_perf.depth;
    if (g_perf.depth == 0)
        g_perf.frameAcc += d;
    if (slot_ < 0 || slot_ >= g_perf.used) // a Report() while this scope was open reset the table
        return;
    Entry& e = g_perf.entries[slot_];
    e.total += d;
    e.worst = d > e.worst ? d : e.worst;
    ++e.calls;
}

void NewFrame()
{
    if (g_perf.since == 0)
        g_perf.since = Now();
    // (one compare a frame, as before the slow-frame watch: `watch` is the worst frame until that passes kSlowFrameSec, then
    // kSlowFrameSec, so the branch runs on a new worst frame or a slow one only)
    if (g_perf.frameAcc > g_perf.watch)
    {
        const double f = g_perf.frameAcc;
        if (f > g_perf.worstFrame)
            g_perf.worstFrame = f;
        if (f > kSlowFrameSec && g_perf.frames >= kSlowFrameAfter && g_settleLeft == 0 && g_slowLines < kSlowFrameLines && f > g_held)
        {
            if (g_held == 0)
                g_heldLeft = kSlowFrameSettle;
            g_held = f; // (a slower one while held takes its place)
            g_heldTag = g_tag;
        }
        g_perf.watch = g_perf.worstFrame < kSlowFrameSec ? g_perf.worstFrame : kSlowFrameSec;
    }
    if (g_settleLeft > 0)
        --g_settleLeft;
    if (g_held > 0 && --g_heldLeft <= 0)
    {
        ++g_slowLines;
        Log("[COST] slow frame: the mod's own work took %.1f ms (mode %s; %d of at most %d lines)", g_held * 1e3,
            g_heldTag ? g_heldTag : "?", g_slowLines, kSlowFrameLines);
        g_held = 0;
    }
    g_perf.frameAcc = 0;
    g_perf.depth = 0; // called outside every scope: a scope a fault skipped (SEH, no unwinding) is not open any more
    ++g_perf.frames;
    if (g_perf.orderCount > g_perf.fullestCount)
    {
        g_perf.fullestCount = g_perf.orderCount;
        memcpy(g_perf.fullest, g_perf.order, sizeof(g_perf.order));
    }
    g_perf.orderCount = 0;
}

std::string Report()
{
    const double now = Now();
    const double span = g_perf.since > 0 ? now - g_perf.since : 0;
    const double f = static_cast<double>(g_perf.frames > 0 ? g_perf.frames : 1);
    char line[200];
    sprintf_s(line, "frames %ld over %.1f s (%.0f fps); worst frame (outermost scopes) %.1f us\n", g_perf.frames, span,
              span > 0.001 ? g_perf.frames / span : 0.0, g_perf.worstFrame * 1e6);
    std::string s = line;
    for (int i = 0; i < g_perf.used; ++i)
    {
        const Entry& e = g_perf.entries[i];
        sprintf_s(line, "  %-18s %8.1f us/frame  %6ld calls  worst call %8.1f us\n", e.name, e.total / f * 1e6, e.calls,
                  e.worst * 1e6);
        s += line;
    }
    if (!g_perf.used)
        s += "  (no scope ran)\n";
    if (g_perf.dropped)
    {
        sprintf_s(line, "  (table full at %d names: %ld runs not timed, of", kNames, g_perf.dropped);
        s += line;
        for (int i = 0; i < g_perf.dropNamesUsed; ++i)
            s += std::string(i ? ", " : " ") + g_perf.dropNames[i];
        s += g_perf.dropNamesUsed == kDropNames ? ", ...)\n" : ")\n";
    }
    s += "order:";
    for (int i = 0; i < g_perf.fullestCount; ++i)
        s += std::string(i ? " > " : " ") + g_perf.fullest[i];
    s += "\n";
    const int depth = g_perf.depth; // a report from inside a scope keeps the open count
    g_perf = State();
    g_perf.depth = depth;
    g_perf.since = now;
    return s;
}

int CostLine(char* out, size_t size, int top)
{
    if (!out || !size)
        return 0;
    const double span = g_perf.since > 0 ? Now() - g_perf.since : 0;
    const double f = static_cast<double>(g_perf.frames > 0 ? g_perf.frames : 1);
    int n = snprintf(out, size, "[COST] %ld frames over %.0f s; worst frame %.0f us; per frame:", g_perf.frames, span, g_perf.worstFrame * 1e6);
    // the costliest `top` scopes, by their total (a selection over at most kNames entries, no allocation)
    bool used[kNames] = {};
    for (int k = 0; k < top && n >= 0 && static_cast<size_t>(n) < size; ++k)
    {
        int best = -1;
        for (int i = 0; i < g_perf.used; ++i)
            if (!used[i] && (best < 0 || g_perf.entries[i].total > g_perf.entries[best].total))
                best = i;
        if (best < 0)
            break;
        used[best] = true;
        const Entry& e = g_perf.entries[best];
        n += snprintf(out + n, size - n, "%s %s %.1f us (worst %.0f)", k ? "," : "", e.name, e.total / f * 1e6, e.worst * 1e6);
    }
    if (g_perf.dropped && n >= 0 && static_cast<size_t>(n) < size) // (names the table had no place for: their time is in no row)
        n += snprintf(out + n, size - n, "; %ld scope runs untimed (table full, first %s)", g_perf.dropped, g_perf.dropNames[0]);
    if (n < 0)
        n = 0, out[0] = 0;
    return static_cast<int>(static_cast<size_t>(n) < size ? n : size - 1);
}

void SetTag(const char* tag)
{
    if (tag != g_tag && (!tag || !g_tag || strcmp(tag, g_tag) != 0))
    {
        g_held = 0; // (it came just before the change: the change's own work)
        g_settleLeft = kSlowFrameSettle;
    }
    g_tag = tag;
}

bool CostLineDue(double everySec)
{
    const double now = Now();
    if (g_lastCostLine < 0) // the first ask starts the clock (a line at the first mode change would hold the loads alone)
        g_lastCostLine = now;
    if (now - g_lastCostLine < everySec)
        return false;
    g_lastCostLine = now;
    return true;
}
} // namespace perf

namespace startclock
{
namespace
{
struct Part
{
    const char* name;
    double sec;
    bool within;
};
Part g_parts[16];
int g_count = 0;
double g_begin = 0;
bool g_closed = false;

void Put(const char* part, double sec, bool within)
{
    if (g_closed || !part)
        return;
    for (int i = 0; i < g_count; ++i)
        if (g_parts[i].within == within && strcmp(g_parts[i].name, part) == 0)
        {
            g_parts[i].sec += sec;
            return;
        }
    if (g_count == 16) // full: the last slot becomes "other"
    {
        g_parts[15].name = "other";
        g_parts[15].sec += sec;
        return;
    }
    g_parts[g_count++] = {part, sec, within};
}
} // namespace

void Begin()
{
    if (g_begin == 0)
        g_begin = perf::Now();
}
void Add(const char* part, double sec) { Put(part, sec, false); }
void AddWithin(const char* part, double sec) { Put(part, sec, true); }

int Line(char* out, size_t size, double now)
{
    if (!out || !size)
        return 0;
    g_closed = true;
    double total = 0;
    for (int i = 0; i < g_count; ++i)
        total += g_parts[i].within ? 0 : g_parts[i].sec;
    int n = snprintf(out, size, "FLvibed start: %.1f ms of its own on the game's thread before its first frame (", total * 1e3);
    bool any = false;
    for (int pass = 0; pass < 2; ++pass)
    {
        bool first = true;
        for (int i = 0; i < g_count && n >= 0 && static_cast<size_t>(n) < size; ++i)
        {
            if (g_parts[i].within != (pass == 1))
                continue;
            n += snprintf(out + n, size - n, "%s%s %.1f", first ? (pass && any ? "; of which " : "") : ", ", g_parts[i].name,
                          g_parts[i].sec * 1e3);
            first = false;
            any = true;
        }
    }
    if (n >= 0 && static_cast<size_t>(n) < size)
        n += g_begin > 0 ? snprintf(out + n, size - n, "%s); the first frame %.1f s after its load", any ? "" : "nothing timed", now - g_begin)
                         : snprintf(out + n, size - n, "%s)", any ? "" : "nothing timed");
    if (n < 0)
        n = 0, out[0] = 0;
    return static_cast<int>(static_cast<size_t>(n) < size ? n : size - 1);
}

void Reset()
{
    g_count = 0;
    g_begin = 0;
    g_closed = false;
}
} // namespace startclock
