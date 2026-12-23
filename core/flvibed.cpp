// FLvibed.dll - the one DLL Freelancer loads (EXE\dacom.ini [Libraries]). It holds the host (the event router and the hooks the
// modules share: core\host; each module's own hooks: its host part) and, in the release build, the logic too. Each module works
// alone or with the others:
//   EXE\FLvibed.ini   [Modules]  subtitles = 1   controller = 1   (0 = off; missing file or key = on)
// More rows and how they inherit: core\modules_rules.h. The core starts when a module is on; `safe = 1` or both switches at 0
// install nothing. The modules keep their own logs, settings and data files (FLSubtitles.log/.ini and EXE\FLSubtitles\,
// FLController.log/.ini) and debug channels.
// The module switches are also a section of the settings bus (core\settings_bus.cpp, "Modules", module "core"): the
// options page lists them with the other settings and writes them back here; they take effect at the next start.
#include "pre.h"

#include "modules_rules.h"
#include "settings_bus.h"
#include "settings_reset.h"

namespace flv_host
{
namespace router
{
void Start(HINSTANCE self, bool subtitles, bool controller, const char* rows, const bool* moduleRows);
void SetModuleRows(const bool* rows);
}
namespace early // core\host\early.h
{
bool AtListStart();
bool Begin(bool apply, void (*start)());
bool GiveUpThisLoad();
void Opens(bool apply);
void Strings();
void Movies();
void Bytes();
void Report();
}
namespace focus
{
void ThreadAttached();
}
// the host's copy of core\log.h's log and clocks (its core is wrapped in flv_host, build.cmd :wraphost)
void Log(const char* fmt, ...);
namespace perf
{
double Now();
}
namespace startclock
{
void Begin();
void Add(const char* part, double sec);
}
} // namespace flv_host
namespace flv_subtitles_host
{
void Start(HINSTANCE self);
}
namespace flv_controller_host
{
void Start(HINSTANCE self);
}
namespace flv_display_host
{
void Start();
void AddVerbs();
}
namespace flv_movies_host
{
void Start();
}
namespace flv_autopilot_host
{
void Start();
}

extern "C" const SettingsBus* flv_settings_bus();

static char g_iniPath[MAX_PATH];
static bool g_safe = false;       // `safe = 1`: nothing starts
static bool g_on[modules::kRows]; // every row, resolved: what runs
static bool g_want[modules::kRows]; // the page's rows: what the next start should run
static char g_rows[160];          // the rows as resolved, for the log
static std::string g_notWritten;  // what the load could not write (settings_reset.h), said once a log is open

static const settings::Def kModuleDefs[] = {
    {"subtitles", settings::Bool, &g_want[modules::kSubtitles], 0, 1,
     "Dialogue subtitles. FLvibed needs this module or the Controller module: with both off it does not start at all, this page included, so one of the two stays on. Takes effect after the game restarts."},
    {"controller", settings::Bool, &g_want[modules::kController], 0, 1,
     "The whole game on a controller: its prompts, screens and on-screen keyboard. Turning it off leaves the rows below as they are. FLvibed needs this module or the Subtitles module, so one of the two stays on. Takes effect after the game restarts."},
    {"hud", settings::Bool, &g_want[modules::kHud], 0, 1,
     "HUD 2, the Extended HUD 2 look and the shield and reticle cues, with keyboard and mouse or a controller. Off: the game's own HUD. It needs the Subtitles or the Controller module on. Takes effect after the game restarts."},
    {"autopilot", settings::Bool, &g_want[modules::kAutopilot], 0, 1,
     "The Advanced Autopilot, its goal panel and the maneuver bar's button, with keyboard and mouse or a controller. It needs the Subtitles or the Controller module on. Takes effect after the game restarts."},
    {"speedrun", settings::Bool, &g_want[modules::kSpeedrun], 0, 1,
     "Speedrun mode: NEW GAME offers it, then the timer, the splits and LiveSplit, with keyboard and mouse or a controller. It needs the Subtitles or the Controller module on. Takes effect after the game restarts."},
    {"display", settings::Bool, &g_want[modules::kDisplay], 0, 1,
     "Borderless windowed, the window's fit to its monitor, and running out of focus. It needs the Subtitles or the Controller module on. Takes effect after the game restarts."},
    {"npc", settings::Bool, &g_want[modules::kNpc], 0, 1,
     "The recorder of stalled ships, a log for bug reports. It changes nothing in the game. It needs the Subtitles or the Controller module on. Takes effect after the game restarts."},
    {"movies", settings::Bool, &g_want[modules::kMovies], 0, 1,
     "Movies fitted to the screen. It needs the Subtitles or the Controller module on. Takes effect after the game restarts."},
};
static_assert(sizeof(kModuleDefs) / sizeof(kModuleDefs[0]) == modules::kRows, "a row of every module");
static const char* const kModuleDefaults[] = {"1", "1", "1", "1", "1", "1", "1", "1"}; // on, whatever the ini says now

// A row as the settings read a value, so `hud = on` means on here too; a number with a note behind it stays that number.
static int IniRow(const char* key, int absent)
{
    char value[32] = {};
    if (!GetPrivateProfileStringA("Modules", key, "", value, sizeof(value), g_iniPath) || !value[0])
        return absent;
    double x = 0;
    return settings::Number(value, x) ? x != 0 : atoi(value) != 0;
}

static void ReadIni(int (&ini)[modules::kRows])
{
    for (int r = 0; r < modules::kRows; ++r)
        ini[r] = IniRow(modules::kRowNames[r], modules::kAbsent);
}

static bool ModulesSave(void*)
{
    if (!g_iniPath[0])
        return false;
    int ini[modules::kRows];
    ReadIni(ini);
    bool write[modules::kRows];
    modules::ToWrite(ini, g_want, write);
    iniwrite::Edit edit(g_iniPath);
    for (int r = 0; r < modules::kRows; ++r)
        if (write[r])
            settings::Put(edit, "Modules", kModuleDefs[r], settings::Value(kModuleDefs[r]));
    return settings::Commit(edit, flv_host::Log);
}

static void ModulesApplied(void*, const settings::Def* d)
{
    const int row = static_cast<int>(d - kModuleDefs);
    if (row < 0 || row >= modules::kRows || !g_want[row] || !g_iniPath[0])
        return;
    int ini[modules::kRows];
    ReadIni(ini);
    modules::Follow(ini, row, g_want);
}

static void ReadRows()
{
    int ini[modules::kRows];
    ReadIni(ini);
    modules::Resolve(ini, g_on);
    memcpy(g_want, g_on, sizeof(g_want));
    g_safe = IniRow("safe", 0) != 0;
    size_t used = 0;
    for (int r = 0; r < modules::kRows; ++r)
        used += sprintf_s(g_rows + used, sizeof(g_rows) - used, "%s%s %d", r ? ", " : "", modules::kRowNames[r], g_on[r]);
}

static void RegisterModules(HINSTANCE self)
{
    GetModuleFileNameA(self, g_iniPath, MAX_PATH);
    if (char* slash = strrchr(g_iniPath, '\\'))
    {
        // a release that changed the defaults resets an older release's settings first (settings_reset.h), before
        // the switches below or any module read them
        slash[1] = '\0';
        settings_reset::Run(g_iniPath, g_notWritten); // (the main menu says where the old files went: options_page.cpp, ToldWords)
        strcpy_s(slash + 1, MAX_PATH - (slash + 1 - g_iniPath), "FLvibed.ini");
    }
    ReadRows();
    static SettingsBusSection section = {"core", "Modules", kModuleDefs, sizeof(kModuleDefs) / sizeof(kModuleDefs[0]),
                                         nullptr, ModulesApplied, ModulesSave, kModuleDefaults};
    if (const SettingsBus* bus = flv_settings_bus())
        bus->Register(&section);
}

static HINSTANCE g_self = nullptr;
static bool g_started = false;

// The whole start, after the game's other plugins: in DllMain when FLvibed.dll stands at the end of dacom.ini [Libraries] (as every
// release before 0.5.0), or at the list's end when it stands first too (core\host\early.h); its threads first run when it is over either way.
static void Start()
{
    RegisterModules(g_self); // the switches as read now: the modules start from these
    if (g_safe || !(g_on[modules::kSubtitles] || g_on[modules::kController]))
        return;
    // each start timed for the start line (core\log.h startclock; written at the first frame by the router)
    flv_host::startclock::Begin();
    double t = flv_host::perf::Now();
    const auto part = [&t](const char* name) {
        const double now = flv_host::perf::Now();
        flv_host::startclock::Add(name, now - t);
        t = now;
    };
    flv_host::router::Start(g_self, g_on[modules::kSubtitles], g_on[modules::kController], g_rows, g_on);
    if (!g_notWritten.empty())
        flv_host::Log("settings: %s; the old file stands, tried again at the next start", g_notWritten.c_str());
    flv_host::early::Report();
    flv_host::early::Opens(true);
    flv_host::early::Strings();
    flv_host::early::Movies();
    flv_host::early::Bytes();
    part("host");
    if (g_on[modules::kSubtitles])
        flv_subtitles_host::Start(g_self), part("subtitles");
    if (g_on[modules::kDisplay])
        flv_display_host::Start(), part("display");
    if (g_on[modules::kController])
        flv_controller_host::Start(g_self), part("controller");
    if (g_on[modules::kDisplay])
        flv_display_host::AddVerbs(), part("display");
    if (g_on[modules::kMovies])
        flv_movies_host::Start(), part("movies");
    if (g_on[modules::kAutopilot])
        flv_autopilot_host::Start(), part("autopilot");
    g_started = true;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_self = instance;
        bool early = flv_host::early::AtListStart();
        if (early)
        {
            // first in the list: the choices' part now, the start at the list's end. A DACOM FLvibed does not know: this load is given up
            // with nothing hooked, and the line at the list's end loads the library again, as without this one.
            GetModuleFileNameA(instance, g_iniPath, MAX_PATH);
            if (char* slash = strrchr(g_iniPath, '\\'))
                strcpy_s(slash + 1, MAX_PATH - (slash + 1 - g_iniPath), "FLvibed.ini");
            ReadRows();
            flv_host::router::SetModuleRows(g_on);
            early = flv_host::early::Begin(!g_safe && (g_on[modules::kSubtitles] || g_on[modules::kController]), Start);
            if (!early && flv_host::early::GiveUpThisLoad())
                return FALSE;
        }
        // Thread notifications only for a background test start (deploy.ps1 -Background, FLVIBED_BACKGROUND=1): the host
        // guards every new thread's windows against taking the focus from its first instruction.
        char bg[8] = {};
        if (!(GetEnvironmentVariableA("FLVIBED_BACKGROUND", bg, sizeof(bg)) && bg[0] == '1'))
            DisableThreadLibraryCalls(instance);
        // Pinned for the life of the process: FLvibed leaves detours, vtable and import patches in the game's code, so the
        // DLL must never go before the game's last call into them (a player's report: a crash on exit
        // executing at an unmapped address = code of an unloaded DLL; the game's shutdown may free its plugins first).
        HMODULE pinned = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                           reinterpret_cast<LPCWSTR>(&DllMain), &pinned);
        if (!early)
            Start();
    }
    else if (reason == DLL_THREAD_ATTACH && g_started)
        flv_host::focus::ThreadAttached();
    return TRUE;
}
