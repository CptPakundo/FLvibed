// The LOG and death pages' reads and actions: mlog_screen.h. nnpage.cpp's LOG reads (its objective in Update, the places, what
// DrawLog and DrawDeath read as they drew) and its LogTab, moved unchanged (audit 70b F4a).
#include "mlog_screen.h"

#include "clock.h"

#include "places_screen.h"
#include "game/baseinfo.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/nntabs.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"
#include "str.h"
#include "text.h"
#include "ui/ui.h"
#include "ui/winplates.h"

#include <cwchar>

namespace mlogscreen
{
// The window's own fields (docs\research\neuronet-windows-facts.md)
constexpr u32 kLogTab = 0x37C; // 0 the LOG tab, 1 MISSION
// A rich text's scroll bar (only while it overflows) and a scroll bar's position (padbases.cpp StickBar, room.cpp Scroll)
constexpr u32 kRichBar = 0x3F0, kBarPos = 0x3C8;

static u32 R32(u32 a)
{
    u32 v = 0;
    safemem::Read(a, &v, 4);
    return v;
}

uint64_t Stamp()
{
    static uint64_t frames = 0;
    return ++frames;
}

bool Read(Model& m, u32)
{
    // the current step's text as the game formats it ("" with no formatter: hudhost.h HostObjectiveText)
    wchar_t obj[256] = {};
    m.objective = hostcalls::g.ObjectiveText && hostcalls::g.ObjectiveText(obj, 256) && obj[0] ? obj : L"";
    const u32 now = flclock::WallMs();
    if (m.placesDue != 0 && static_cast<int>(now - m.placesDue) < 0)
        return false;
    m.placesDue = (now + 2000) | 1;
    std::vector<screens::Place> ships; // (INFO's: LOG lists none)
    screens::ReadPlaces(m.places, ships);
    return true;
}

void Prepare(Model& m, u32 root)
{
    u8 tab = 0;
    safemem::Read(root + kLogTab, &tab, 1);
    m.mission = tab != 0;
    m.timer = hudinfo::MissionTimer();
    m.here = screens::ReadHere();
    m.ship = baseinfo::ShipName();
    // the journal's bar, for the test verb (the pad's stick and D-pad move it: padbases.cpp); a bar is a bar by its class
    m.journal = 0;
    const u32 text = uiclick::FindVisible(kTextName), bar = text ? R32(text + kRichBar) : 0;
    float pos = 0;
    if (bar && exe::ScrollBarClick.is(R32(R32(bar) + 0x4C)) && safemem::Read(bar + kBarPos, &pos, 4) && pos > 0 && pos < 1e6f)
        m.journal = static_cast<int>(pos + 0.5f);
}

static const char* const kDeathButton[3][2] = {{"LoadAutosaveButton", "LoadAutosaveText"}, {"MainMenuButton", "MainMenuText"}, {"LoadSavegameButton", "LoadSavegameText"}};
void PrepareDeath(DeathModel& m, u32)
{
    m.mouseX = static_cast<float>(fl::MouseX()), m.mouseY = static_cast<float>(fl::MouseY());
    for (int i = 0; i < 3; ++i)
    {
        const char* const* b = kDeathButton[i];
        DeathButton& d = m.buttons[i];
        d = DeathButton();
        ui::Item it;
        const u32 ctl = uiclick::FindVisible(b[0]);
        if (!ctl || !ui::ControlRect(ctl, it) || it.hw <= 1)
            continue;
        winplates::TextOf(uiclick::Find(b[1]), d.word);
        if (d.word.empty())
            d.word = b[0][0] == 'M' ? L"MAIN MENU" : b[0][4] == 'A' ? L"LOAD AUTOSAVE" : L"LOAD GAME";
        d.word = str::Upper(d.word);
        d.ok = true, d.x0 = it.x - it.hw, d.y0 = it.y - it.hh, d.x1 = it.x + it.hw, d.y1 = it.y + it.hh;
    }
}

bool DeathShown() { return !nnwin::Multiplayer() && uiclick::FindVisible("LoadAutosaveButton") && uiclick::FindVisible(kTextName); }

const hk::Sym* const kWindowClass = &exe::VtStoryStar;

// ---- LOG's actions
// A tab: the window's own button (borrowed).
static bool Tab(u32, int mission)
{
    if (const u32 c = uiclick::FindVisible(mission ? "MissionButton" : "LogButton"))
        uiclick::Click(c);
    return true;
}
// SHOW ON MAP: the NeuroNet's own map tab, the command the game's tab button sends (as INFO's: nnhelp_screen.cpp).
static bool ShowOnMap(u32, int) { return nnwin::Go(nntabs::kCmdMap); }

const screens::ActionDesc kActions[] = {
    {kActTab, "tab", L"MISSION / JOURNAL", nullptr, nullptr, nullptr, Tab, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, nullptr,
     false, screens::Answer::Now, 0, nullptr, nullptr},
    {kActShowOnMap, "map", L"SHOW ON MAP", nullptr, nullptr, nullptr, ShowOnMap, nullptr, screens::Route::Borrowed, screens::Route::Borrowed,
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr},
};
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

// ---- the journal with no window (mlog_screen.h JournalNow)
namespace
{
struct FmtFns
{
    void(__thiscall* copy)(void*, const void*) = nullptr; // FmtStr::FmtStr(const FmtStr&)
    void(__thiscall* free)(void*) = nullptr;              // FmtStr::~FmtStr
    bool ok = false;
};
const FmtFns& FF()
{
    static FmtFns f = []
    {
        FmtFns r;
        if (HMODULE c = GetModuleHandleA("common.dll"))
        {
            r.copy = reinterpret_cast<void(__thiscall*)(void*, const void*)>(GetProcAddress(c, "??0FmtStr@@QAE@ABU0@@Z"));
            r.free = reinterpret_cast<void(__thiscall*)(void*)>(GetProcAddress(c, "??1FmtStr@@QAE@XZ"));
        }
        r.ok = r.copy && r.free;
        return r;
    }();
    return f;
}
constexpr int kText = 0x1000; // (the window's scratch: G_NnTextScratchCapacity's wchar_ts)
wchar_t g_a[kText], g_b[kText];
// LogFormat into `out` (the window's call: cdecl(FmtStr*, out, max, allowM)); false a fault
bool LogFmt(const void* fs, wchar_t* out, bool allowM)
{
    out[0] = 0;
    __try
    {
        hk::Call<int(__cdecl*)(const void*, wchar_t*, int, bool)>(exe::LogFormat, fs, out, kText, allowM);
        out[kText - 1] = 0;
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        out[0] = 0;
        return false;
    }
}
// The highlight test for one entry (0x4BC3ED..0x4BC488): its text without %M (already in g_b) against each objective's, copied and
// resolved as the window does. 1 equal, 0 none, -1 a fault
int IsCurrent()
{
    __try
    {
        const int n = hk::Call<int(__cdecl*)()>(exe::RouteObjectiveCount);
        for (int i = 0; i < n && i < 64; ++i)
        {
            const void* o = hk::Call<const void*(__cdecl*)(int)>(exe::ClientObjective, i);
            if (!o)
                continue;
            alignas(8) u8 copy[64] = {}; // (a FmtStr: 0x18 bytes on the window's stack)
            FF().copy(copy, o);
            hk::Call<void(__cdecl*)(void*)>(exe::LogResolveIds, copy);
            hk::Call<int(__cdecl*)(const void*, wchar_t*, int, bool)>(exe::LogFormat, copy, g_a, kText, false);
            g_a[kText - 1] = 0;
            FF().free(copy);
            if (wcscmp(g_a, g_b) == 0)
                return 1;
        }
        return 0;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return -1;
    }
}
}

bool JournalReady()
{
    return FF().ok && exe::MissionLog.ok() && exe::LogFormat.ok() && exe::ClientObjective.ok() && exe::RouteObjectiveCount.ok() &&
           exe::LogResolveIds.ok() && exe::NNManager.ok() && exe::RouteList.ok();
}

// One stop of the route into g_a (its values as the log writes them): its kind (FmtStr +0x18's low four bits), -1 none there, -2 a fault
static int StopText(int i)
{
    g_a[0] = 0;
    __try
    {
        const u8* const o = static_cast<const u8*>(hk::Call<const void*(__cdecl*)(int)>(exe::ClientObjective, i));
        if (!o)
            return -1;
        alignas(8) u8 copy[64] = {};
        FF().copy(copy, o);
        hk::Call<void(__cdecl*)(void*)>(exe::LogResolveIds, copy);
        hk::Call<int(__cdecl*)(const void*, wchar_t*, int, bool)>(exe::LogFormat, copy, g_a, kText, false);
        g_a[kText - 1] = 0;
        FF().free(copy);
        return *reinterpret_cast<const u32*>(o + 0x18) & 0xF;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return -2;
    }
}
static int StopCount()
{
    __try
    {
        return hk::Call<int(__cdecl*)()>(exe::RouteObjectiveCount);
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return 0;
    }
}
std::vector<Stop> MissionStops()
{
    std::vector<Stop> out;
    constexpr int kNotListed = 9, kNumbered = 0xA;
    int next = 1;
    if (!JournalReady())
        return out;
    for (int i = 0, n = StopCount(); i < n && i < 64; ++i)
    {
        const int kind = StopText(i);
        if (kind == -2)
            return {};
        const int number = kind == kNumbered ? next++ : 0;
        if (kind != -1 && kind != kNotListed && g_a[0])
            out.push_back({i, g_a, number});
    }
    return out;
}

bool DeathReady()
{
    return exe::NNPanelClose.ok() && exe::NavBarCloseService.ok() && exe::DeathLoadAutosave.ok() && exe::OpenNnLoadSave.ok() && exe::QuitRequested.ok() &&
           exe::RespawnKeepPending.ok() && exe::IntroModeRequest.ok() && exe::ServerShutdown.ok() && exe::RunCommand.ok();
}

// (the window's own order, SetProperty 0x4BC110: each button closes the panel and the nav bar's service first)
static bool DeathCalls(DeathKey b)
{
    __try
    {
        hk::Call<void(__cdecl*)()>(exe::NNPanelClose);
        hk::Call<void(__cdecl*)(int)>(exe::NavBarCloseService, 1);
        switch (b)
        {
        case kDeathAutosave:
        {
            alignas(16) static u8 any[0x400] = {}; // (ECX: the window; the function sets it to the login manager before any use, 0x4BC830)
            hk::Call<void(__thiscall*)(void*)>(exe::DeathLoadAutosave, any);
            break;
        }
        case kDeathLoadGame: hk::Call<void(__cdecl*)(int)>(exe::OpenNnLoadSave, 3); break;
        case kDeathMainMenu: Mem<u8>(exe::QuitRequested) = 1; break;
        case kDeathRespawn:
            Mem<u8>(exe::RespawnKeepPending) = 1;
            hk::Call<void(__cdecl*)(int)>(exe::IntroModeRequest, 4);
            hk::Call<void(__cdecl*)(int, int)>(exe::RunCommand, 0xC5, 0);
            break;
        case kDeathNewPlayer:
            hk::Call<void(__cdecl*)(int)>(exe::IntroModeRequest, 2);
            hk::Call<void(__cdecl*)(int, int)>(exe::RunCommand, 0xC5, 0);
            break;
        case kDeathNewServer:
            hk::Call<void(__cdecl*)()>(exe::ServerShutdown);
            hk::Call<void(__cdecl*)(int)>(exe::IntroModeRequest, 3);
            hk::Call<void(__cdecl*)(int, int)>(exe::RunCommand, 0xC5, 0);
            break;
        }
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}

bool DeathPress(DeathKey b)
{
    if (!DeathReady())
        return Log("mlog: a death button's symbol is missing: nothing pressed"), false;
    const bool ok = DeathCalls(b);
    Log("mlog: the death button %d pressed, the window's own calls %s", static_cast<int>(b), ok ? "made" : "FAULTED");
    return ok;
}

bool ForcedLog()
{
    const u32 mgr = exe::NNManager.ok() ? R32(static_cast<u32>(exe::NNManager.get())) : 0;
    u8 b = 0;
    return mgr && safemem::Read(mgr + 0x52F, &b, 1) && b != 0;
}

// (the mark goes back however the press ends: a fault in it must not leave the game's other windows free to open over a death)
static void PressUnbusy()
{
    u8& busy = Mem<u8>(exe::UiBusy);
    const u8 was = busy;
    __try
    {
        busy = 0;
        nnwin::Press(nntabs::kCmdLog);
    }
    __finally
    {
        busy = was;
    }
}

bool OpenForced()
{
    if (!ForcedLog() || !exe::UiBusy.ok())
        return false;
    PressUnbusy();
    return nnwin::OpenCommand() == nntabs::kCmdLog;
}

int OpeningTab()
{
    const u32 head = exe::RouteList.ok() ? R32(static_cast<u32>(exe::RouteList.get())) : 0;
    const bool routeEmpty = !head || R32(head) == head;
    return routeEmpty && !ForcedLog() && !nnwin::Multiplayer() ? kTabLog : kTabMission;
}

uint64_t JournalStamp()
{
    if (!exe::MissionLog.ok())
        return 0;
    const u32 log = static_cast<u32>(exe::MissionLog.get());
    return static_cast<uint64_t>(R32(log + 4)) << 32 ^ R32(R32(log)) ^ (ForcedLog() ? 1ull << 63 : 0);
}

bool JournalNow(int tab, Journal& out)
{
    out = Journal();
    out.tab = tab;
    if (!JournalReady())
        return false;
    const u32 sentinel = R32(static_cast<u32>(exe::MissionLog.get()));
    if (!sentinel)
        return false;
    if (!R32(static_cast<u32>(exe::MissionLog.get()) + 4))
    {
        out.empty = text::Ids(0x40F); // (RdlAppendCard(0x40F): the window's word for no entry)
        return true;
    }
    const bool forced = ForcedLog();
    bool found = false, shown = false;
    int n = 0;
    for (u32 node = R32(sentinel); node && node != sentinel && n < 512; node = R32(node), ++n)
    {
        const void* fs = reinterpret_cast<const void*>(static_cast<uintptr_t>(node) + 8);
        if (!LogFmt(fs, g_b, true))
        {
            static bool said = false;
            if (!said)
                said = true, Log("FATAL: mlog: a log entry's LogFormat faulted: the journal is not shown");
            return false;
        }
        const bool star = g_b[0] == L'*';
        if ((tab == kTabLog) != star)
            continue;
        Entry e;
        e.text = star ? g_b + 1 : g_b, e.fs = reinterpret_cast<uintptr_t>(fs);
        const bool colon = wcschr(g_b, L':') != nullptr;
        if (tab == kTabMission && !found)
        {
            if (!LogFmt(fs, g_b, false))
                return false;
            const int is = IsCurrent();
            if (is < 0)
            {
                static bool said = false;
                if (!said)
                    said = true, Log("FATAL: mlog: the current objective's test faulted: the journal is not shown");
                return false;
            }
            e.current = e.objective = found = is == 1;
        }
        u32 ids = 0;
        safemem::Read(node + 0xC, &ids, 4);
        if (ids == 0x723) // (a death's entry: its own style, no head)
            e.death = e.current = true;
        else if (!colon)
            e.head = text::Ids(tab == kTabLog ? 0x63C : forced && !shown ? 0x3DB : 0x626);
        out.entries.push_back(std::move(e));
        shown = true;
    }
    return true;
}
} // namespace mlogscreen
