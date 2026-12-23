// The STATUS page's reads: status_screen.h. nnpage.cpp's ReadStatus, ShowReps and ShowCard, moved unchanged (audit 70b F4b);
// its two clocks (the read's, the card's) are moments of GetTickCount now, where they were sums of the frames' dt.
#include "status_screen.h"

#include <utility>

#include "clock.h"

#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/iserver.h"
#include "text.h"
#include "game/room.h"
#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"
#include "ui/ui.h"
#include "ui/winplates.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <type_traits>

namespace statusscreen
{
// The window's own fields (docs\research\neuronet-windows-facts.md)
constexpr u32 kRepBegin = 0x410, kRepEnd = 0x414; // {reputation id, float} pairs

static Focus g_kept; // (the page's statics before: never reset)

static u32 R32(u32 a)
{
    u32 v = 0;
    safemem::Read(a, &v, 4);
    return v;
}
static float RF(u32 a)
{
    float v = 0;
    safemem::Read(a, &v, 4);
    return v;
}

void Open(Model&) { g_kept.list.count = 0; }
const Focus& Kept() { return g_kept; }
Focus& Edit() { return g_kept; }
void Prepare(Model& m) { m.focus = g_kept; }
void Drawn(const Model& m) { g_kept.list = m.focus.list; }

uint64_t Stamp()
{
    static uint64_t frames = 0;
    return ++frames;
}

void ShowReps(Model& m) { ShowRepsOf(m, g_kept); } // (status_model.h: pure, the bench's press runs the same)

static void ReadStatus(Model& m, u32 root)
{
    perf::Scope ps("nn.ReadStatus");
    const u32 begin = R32(root + kRepBegin), end = R32(root + kRepEnd);
    if (begin && end > begin && (end - begin) / 8 < 512)
    {
        std::vector<Rep> reps;
        for (u32 p = begin, i = 0; p < end; p += 8, ++i)
        {
            Rep r;
            r.id = R32(p), r.index = static_cast<int>(i), r.v = RF(p + 4);
            r.name = hudinfo::RepName(r.id);
            if (!r.name.empty())
                reps.push_back(r);
        }
        m.reps.swap(reps);
        ShowReps(m);
    }
    // (the first read of an open window may come before the server's answer.) The game hides its stats under the faction card, which stands as long as the page,
    // and goes on writing them there (Total Time counts on: issue 73): read hidden then
    const bool card = m.card;
    const auto find = [card](const char* n) { return card ? uiclick::Find(n) : uiclick::FindVisible(n); };
    std::wstring* head = g_kept.head;
    for (int i = 0; i < kStats; ++i)
    {
        char name[32];
        sprintf_s(name, "PlayerInfoHeading%d", i);
        std::wstring h, s;
        if (winplates::TextOf(find(name), h))
            head[i] = statusrules::Heading(h);
        else if (!card)
            head[i].clear();
        sprintf_s(name, "PlayerInfoStat%d", i);
        if (winplates::TextOf(find(name), s))
            m.stat[i] = s;
        else if (!card)
            m.stat[i].clear(); // (under the card a row the game does not answer keeps what was read)
    }
}

bool Read(Model& m, u32 root)
{
    m.root = root;
    const u32 now = flclock::WallMs();
    if (m.readDue != 0 && static_cast<int>(now - m.readDue) < 0)
        return false;
    m.readDue = (now + 500) | 1;
    ReadStatus(m, root);
    return true;
}

void Stepped(Model& m) { m.stepAt = flclock::WallMs() | 1; }

// The game's own refresh of a step - STATUS's faction card, INVENTORY's selection (the card it shows) - is not per step: each new card is laid out and
// measured again (windowtext: up to 6.4 ms a step on this PC, issue 68 - a Deck several times that), which a held or tapped walk paid at 20 steps a second.
// The page's own focus moves at once; the game follows a lone tap at once too, a walk when it rests (0.1 s) or every 0.25 s (nnpage.cpp SyncDue: INVENTORY's).
static bool CardDue(const Model& m, u32 now) { return !m.stepAt || now - m.stepAt >= 100 || !m.cardAt || now - m.cardAt >= 250; }

// The focused faction's card stands beside the list, the game's own: no press to read it, where the game's window took one to open it and one to close it.
void Follow(Model& m)
{
    const screens::List& l = g_kept.list;
    if (l.count <= 0 || !exe::StatusFactionCard.ok() || !m.root || room::NNWindowBusy() || m.stat[0].empty())
        return;
    const Rep& r = m.shown[l.sel];
    const u32 now = flclock::WallMs();
    if (r.index == m.cardShown || !CardDue(m, now))
        return;
    m.cardAt = now | 1;
    {
        perf::Scope ps("nn.StatusCard");
        hk::Call<void(__thiscall*)(u32, int)>(exe::StatusFactionCard, m.root, r.index);
    }
    m.cardShown = r.index, m.card = true, m.cardName = r.name;
    // (the card stands as long as the page: its close button has nothing to close, and it stood over the text)
    for (const char* n : {"NavMapCloseInfocardButton", "NavMapCloseInfocardText"})
        if (const u32 c = uiclick::Find(n))
        {
            u8 flags = 0;
            if (safemem::Read(c + 0x6C, &flags, 1))
                safemem::Write(c + 0x6C, static_cast<u8>(flags & 0xFC));
        }
}

// ---- window-free (status_screen.h): the server's answer by the window's own words, its OnPlayerStats run on a stand-in
namespace
{
struct GroupName // (Common's TString<16>: the length, then the letters; the factory's own stack copy, 0x4A9187..0x4A91B9)
{
    int length = 0;
    char s[16] = {};
};
struct PilotFns
{
    u32(__cdecl* infoCard)(u32) = nullptr;          // Reputation::get_info_card
    u32(__cdecl* getId)(const GroupName&) = nullptr; // Reputation::get_id
    bool ok = false;
};
const PilotFns& PF()
{
    static PilotFns f;
    static bool tried = false;
    if (!tried)
    {
        tried = true;
        if (HMODULE c = GetModuleHandleA("common.dll"))
        {
            auto get = [c](auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(c, name)); };
            get(f.infoCard, "?get_info_card@Reputation@@YAII@Z");
            get(f.getId, "?get_id@Reputation@@YAIABU?$TString@$0BA@@@@Z");
        }
        f.ok = f.infoCard && f.getId;
        if (!f.ok)
            Log("status: a Common.dll export of the STATUS window's is missing: HUD 2's STATUS page gives way to the game's window");
    }
    return f;
}
u32 g_askAt = 0;
bool g_fault = false; // a fault in the request or in the run of the window's function: PilotFault, the page's end

// THE STAND-IN: the STATUS window's own OnPlayerStats (exe::PlayerInfoOnStats) runs on it, so the page says what the window would,
// a plugin's patch of that function included (ranks.dll's level words, docs\data\PLUGIN_SCREENS.tsv). The function touches only its
// 13 number controls (+0x398..+0x3C8), its scroll (+0x394), each by vt+0xA8 (prop, value, 0), and its faction vector +0x410..+0x41C
// (flexe.h PlayerInfoOnStats): here each control is a word catcher, and the vector the game's own allocations (kept with the stand-in:
// the next run frees them, as the window would)
struct Catcher
{
    void* const* vt;
    int slot;
};
std::wstring g_caught[kStats];
void __fastcall Catch(Catcher* self, void*, int prop, uintptr_t value, int)
{
    if (self && self->slot >= 0 && self->slot < kStats && prop == 0x1D)
        g_caught[self->slot] = value ? reinterpret_cast<const wchar_t*>(value) : L"";
}
void* g_catcherVt[64];
Catcher g_catchers[kStats + 1];
alignas(16) u8 g_standIn[0x440] = {};
constexpr u32 kStatControls = 0x398, kScrollControl = 0x394, kFactions = 0x410, kFactionsEnd = 0x414;
void StandInReady()
{
    static bool made = false;
    if (made)
        return;
    made = true;
    for (void*& v : g_catcherVt)
        v = reinterpret_cast<void*>(&Catch);
    for (int i = 0; i <= kStats; ++i)
    {
        g_catchers[i] = {g_catcherVt, i < kStats ? i : -1};
        const u32 at = i < kStats ? kStatControls + 4u * static_cast<u32>(i) : kScrollControl;
        *reinterpret_cast<Catcher**>(g_standIn + at) = &g_catchers[i];
    }
}
// (true: the window's function ran; false: it faulted, said once)
bool RunOnStats(const u8* block, const u8* kills, const u8* reps)
{
    __try
    {
        hk::Call<void(__thiscall*)(void*, const u8*, const u8*, const u8*)>(exe::PlayerInfoOnStats, g_standIn, block, kills, reps);
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        static bool said = false;
        if (!said)
            said = true, Log("FATAL: status: the STATUS window's OnPlayerStats faulted on HUD 2's stand-in (a plugin's patch reads more of the window?): nothing shown from it");
        return false;
    }
}
}

bool PilotReady()
{
    return PF().ok && hostcalls::g.PlayerStats && hostcalls::g.PlayerStats(nullptr, 0, nullptr) != 0xFFFFFFFFu && exe::ServerIface.ok() && exe::OwnClientId.ok() &&
           exe::PlayerInfoOnStats.ok() && exe::PlayerInfoVisitGroup.ok() && exe::PlayerInfoVisitPush.ok() && exe::VisitStore.ok();
}

void MakeKnown()
{
    if (!PilotReady())
        return;
    // the factory's own step (0x4A9169..0x4A91D2): the group named by its literal made known, with its flags, told to the server
    const u32 name = static_cast<u32>(exe::PlayerInfoVisitGroup.get()); // (the literal's own address, read at the factory's MOV)
    GroupName g;
    for (u32 i = 0; i < 15 && name; ++i)
    {
        u8 c = 0;
        if (!safemem::Read(name + i, &c, 1) || !c)
            break;
        g.s[i] = static_cast<char>(c), g.length = static_cast<int>(i) + 1;
    }
    u8 push[4] = {};
    if (!g.length || !safemem::Read(static_cast<u32>(exe::PlayerInfoVisitPush.get()), push, 4) || push[0] != 0x6A || push[2] != 0x6A)
        return;
    const u32 id = PF().getId(g);
    if (id)
        hk::Call<void(__cdecl*)(u32, u8, bool)>(exe::VisitStore, id, push[3], push[1] != 0);
}

u32 PilotSeq() { return hostcalls::g.PlayerStats ? hostcalls::g.PlayerStats(nullptr, 0, nullptr) : 0xFFFFFFFFu; }
bool PilotFault() { return std::exchange(g_fault, false); }

bool AskPilot(bool fresh)
{
    const u32 now = flclock::WallMs();
    if (!fresh && g_askAt && now - g_askAt < 1000)
        return true;
    if (!PilotReady())
        return false;
    const uintptr_t server = R32(exe::ServerIface.get());
    const u32 fn = server ? R32(R32(server) + iserver::kRequestPlayerStats) : 0;
    if (!fn)
        return false;
    g_askAt = now | 1;
    u32 request = 0; // (the window's: a zero dword, 4 bytes)
    __try
    {
        reinterpret_cast<void(__thiscall*)(uintptr_t, u32, u8*, int)>(fn)(server, R32(exe::OwnClientId.get()), reinterpret_cast<u8*>(&request), 4);
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        static bool said = false; // (once: the page asks each second; PilotFault ends the page's wait)
        if (!said)
            said = true, Log("status: the stats request faulted");
        g_fault = true;
        return false;
    }
    return true;
}

static bool Fill(Pilot& p, const std::vector<u8>& b)
{
    const auto i32 = [&b](size_t at) { int v = 0; memcpy(&v, b.data() + at, 4); return v; };
    const int kills = i32(0x20), reps = i32(0x30);
    if (b.size() != 0x34 + (static_cast<size_t>(kills) + static_cast<size_t>(reps)) * 8)
        return false;
    StandInReady();
    for (std::wstring& s : g_caught)
        s.clear();
    if (!RunOnStats(b.data(), b.data() + 0x34, b.data() + 0x34 + static_cast<size_t>(kills) * 8))
        return false;
    for (int i = 0; i < kStats; ++i)
        p.head[i] = statusrules::Heading(text::Ids(kPilotHeads[i])), p.stat[i] = g_caught[i];
    // the factions the window kept, in its order (its vector of {group, feeling})
    p.reps.clear();
    const u32 begin = *reinterpret_cast<const u32*>(g_standIn + kFactions), end = *reinterpret_cast<const u32*>(g_standIn + kFactionsEnd);
    for (u32 at = begin; begin && at < end && p.reps.size() < 512; at += 8)
    {
        Rep rep;
        rep.id = R32(at), rep.v = RF(at + 4), rep.index = static_cast<int>(p.reps.size());
        rep.name = hudinfo::RepName(rep.id);
        p.reps.push_back(rep);
    }
    (void)reps;
    return true;
}

// (1 filled, 0 a block of another shape, -1 a fault in a game call: said once)
static int FillGuarded(Pilot& p, const std::vector<u8>& b)
{
    __try
    {
        return Fill(p, b) ? 1 : 0;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        static bool said = false;
        if (!said)
            said = true, Log("status: the stats answer's read faulted: nothing shown from it");
        g_fault = true;
        return -1;
    }
}

bool PilotNow(Pilot& out)
{
    if (!PilotReady())
        return false;
    int size = 0;
    const u32 seq = hostcalls::g.PlayerStats(nullptr, 0, &size);
    if (!seq || size < 0x34)
        return false;
    if (seq == out.seq)
        return true;
    std::vector<u8> b(static_cast<size_t>(size));
    int got = 0;
    const u32 seq2 = hostcalls::g.PlayerStats(b.data(), size, &got);
    if (got != size) // (a newer answer of another size came between: the next frame reads it)
        return out.seq != 0;
    Pilot p;
    const int filled = FillGuarded(p, b);
    if (filled < 0)
        return false;
    if (!filled)
        return out.seq != 0;
    p.seq = seq2;
    out = std::move(p);
    return true;
}

std::string WindowWords()
{
    const uintptr_t root = ui::FindControl(kWindowName);
    if (!root || !exe::VtPlayerInfo.ok() || R32(static_cast<u32>(root)) != exe::VtPlayerInfo.get())
        return "status window: not open";
    Model m;
    ReadStatus(m, static_cast<u32>(root));
    // the window's words, then (T1, one process, the same answer: both read the host's last) the page's reader's, the same shape
    // (the window's side its own heading controls' words, ReadStatus; the page's its heading ids': so the ids are checked too)
    const auto words = [](const std::wstring* head, const std::wstring* stat, const std::vector<Rep>& reps) {
        std::string s = "stats=";
        for (int i = 0; i < kStats; ++i)
            if (!stat[i].empty())
                s += "[" + text::Utf8(head[i]) + "=" + text::Utf8(stat[i]) + "]";
        s += " factions=" + std::to_string(reps.size());
        for (const Rep& r : reps)
            s += " [" + std::to_string(r.id) + " " + text::Utf8(r.name) + " " + std::to_string(lroundf(r.v * 1000.0f)) + "/1000]";
        return s;
    };
    const std::string window = words(g_kept.head, m.stat, m.reps);
    Pilot p;
    const bool read = PilotNow(p) && p.seq;
    const std::string page = read ? words(p.head, p.stat, p.reps) : std::string("none");
    // (an empty side never passes: no answer, no faction, or no number read)
    const bool full = read && !m.reps.empty() && !m.stat[0].empty();
    return std::string("status window: ") + (full && window == page ? "EQUAL" : "DIFFER") + " title=[" + text::Utf8(text::Ids(931)) + "] answer=" +
           std::to_string(p.seq) + "\n  window " + window + "\n  page   " + page;
}

u32 FactionCard(u32 group) { return PF().ok ? PF().infoCard(group) : 0; }

const hk::Sym* const kWindowClass = &exe::VtPlayerInfo;
} // namespace statusscreen
