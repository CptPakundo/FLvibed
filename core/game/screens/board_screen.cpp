// The job board's and the news's reads and actions: board_screen.h. The reads are what basepage.cpp's DrawBoard read as it drew
// and the first pick of its Update; the actions its BoardPick, BoardStep, BoardAccept, TextScroll and the close; all moved
// unchanged (audit 70b F3d / F3e).
#include "board_screen.h"

#include "parked.h"
#include "screen_rules.h"
#include "game/baseinfo.h"
#include "game/fl.h"
#include "game/gamedata.h"
#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/room.h"
#include "flexe.h"
#include "clock.h"
#include "game/dealers.h"
#include "game/iserver.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"
#include "str.h"
#include "text.h"
#include "ui/winplates.h"

#include <cmath>
#include <cstdio>
#include <cwctype>

namespace boardscreen
{
static float g_ticker = 0; // the ticker's offset, px (one across openings, as it was)

static u32 R32(u32 a)
{
    u32 v = 0;
    safemem::Read(a, &v, 4);
    return v;
}

static u32 Box(int mode, int i)
{
    char n[48];
    sprintf_s(n, mode == kJobs ? "MissionVendorSummaryBox%d" : "NewsHeadlineBox%d", i);
    return uiclick::FindVisible(n);
}
static bool RowSelected(u32 box) { return box && (R32(box + 0x35C) & 0x10) != 0; }
int Sel(int mode)
{
    for (int i = 0; i < kRows; ++i)
        if (RowSelected(Box(mode, i)))
            return i;
    return -1;
}
static int ShownRows(int mode)
{
    int n = 0;
    while (n < kRows && Box(mode, n))
        ++n;
    return n;
}
u32 EntryCtl(int mode)
{
    const int at = screens::EntryRow(Sel(mode), ShownRows(mode));
    return at < 0 ? 0 : Box(mode, at);
}
const char* TextName(int mode) { return mode == kJobs ? "MissionVendorMissionFullText" : "NewsStoryText"; }
u32 TextBar(int mode)
{
    const u32 t = uiclick::FindVisible(TextName(mode));
    return t ? R32(t + 0x3F0) : 0;
}
bool AcceptStands() { return uiclick::FindVisible("MissionVendorAcceptButton") != 0; }

// ---- the actions: the window's own controls
static bool PickIn(int mode, int i)
{
    const u32 c = Box(mode, i);
    if (c)
        uiclick::Click(c);
    return c != 0;
}
// D-pad up / down: the next row; the list's edge: the game's list moves under the same row (the job board's)
static bool StepIn(int mode, int by)
{
    const int sel = Sel(mode), next = sel + by;
    if (sel < 0) // (no selection, as after a refusal: either key starts at the first row)
        return PickIn(mode, 0);
    if (next >= 0 && Box(mode, next) && next < kRows)
        return PickIn(mode, next);
    if (mode == kJobs)
        if (const u32 bar = uiclick::FindVisible("MissionVendorSummaryScroll"))
        {
            uiclick::Scroll(bar, static_cast<float>(by), false, nullptr, nullptr);
            return PickIn(mode, sel);
        }
    return false;
}
static bool TextIn(int mode, int px)
{
    const u32 bar = TextBar(mode);
    if (bar)
        uiclick::Scroll(bar, ArgFloat(px), false, nullptr, nullptr);
    return bar != 0;
}
template <int Mode> static bool Pick(u32, int i) { return PickIn(Mode, i); }
template <int Mode> static bool Step(u32, int by) { return StepIn(Mode, by); }
template <int Mode> static bool Text(u32, int px) { return TextIn(Mode, px); }
static bool Accept(u32, int)
{
    const u32 c = uiclick::FindVisible("MissionVendorAcceptButton");
    if (!c || room::NNWindowBusy())
        return false;
    uiclick::Click(c);
    return true;
}
static bool CloseJobs(u32, int) { return screens::PressClose(kJobsClose); }
static bool CloseNews(u32, int) { return screens::PressClose(kNewsClose); }

#define BOARD_ACTION(id, name, word, fn)                                                                                                        \
    {id, name, word, nullptr, nullptr, nullptr, fn, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, nullptr, false, screens::Answer::Now, 0, \
     nullptr, nullptr}
const screens::ActionDesc kJobsActions[] = {
    BOARD_ACTION(kActPick, "pick", L"JOB", Pick<kJobs>),        BOARD_ACTION(kActStep, "step", L"NAVIGATE", Step<kJobs>),
    BOARD_ACTION(kActText, "text", L"SCROLL", Text<kJobs>),     BOARD_ACTION(kActAccept, "accept", L"ACCEPT", Accept),
    BOARD_ACTION(kActClose, "close", L"CLOSE", CloseJobs),
};
const int kJobsActionCount = sizeof(kJobsActions) / sizeof(kJobsActions[0]);
const screens::ActionDesc kNewsActions[] = {
    BOARD_ACTION(kActPick, "pick", L"STORY", Pick<kNews>),
    BOARD_ACTION(kActStep, "step", L"NAVIGATE", Step<kNews>),
    BOARD_ACTION(kActText, "text", L"SCROLL", Text<kNews>),
    BOARD_ACTION(kActClose, "close", L"CLOSE", CloseNews),
};
const int kNewsActionCount = sizeof(kNewsActions) / sizeof(kNewsActions[0]);
#undef BOARD_ACTION
const hk::Sym* const kJobsClass = &exe::VtMissionVendor;
const hk::Sym* const kNewsClass = &exe::VtNews;

// ---- the reads
uint64_t Stamp()
{
    static uint64_t frames = 0;
    return ++frames;
}

bool Read(Model& m, u32)
{
    // the first row, once per opening (out of the slide: the window's rows stand then)
    if (!room::NNWindowBusy() && !m.picked && Box(m.mode, 0))
    {
        m.picked = true;
        if (const int sel = Sel(m.mode), at = screens::EntryRow(sel, ShownRows(m.mode)); at != sel)
            PickIn(m.mode, at);
    }
    return false;
}

void Advance(float px) { g_ticker += px; }
// (the news only: ReadFrame copied the offset into its model, the view kept it within one width)
void Drawn(const Model& m)
{
    if (!m.Jobs())
        g_ticker = m.ticker;
}

void ReadFrame(Model& m)
{
    const bool jobs = m.Jobs();
    m.sel = Sel(m.mode);
    for (int i = 0; i < kRows; ++i)
        m.rows[i] = Row(), m.rows[i].box = Box(m.mode, i) != 0;
    m.jobTotal = m.jobFirst = m.jobRows = 0;
    m.reward.clear(), m.dest.clear(), m.title.clear(), m.rejected.clear(), m.headline.clear();
    if (jobs)
    {
        // each job's difficulty on its row, the number the game prints only in the chosen job's text ("Difficulty : n"; Shockwave, 7 Nov 2026: "without
        // needing to scroll"): the base's offers in the board's order from the host (core\host\events.cpp), lined up with the rows by their rewards. Rows
        // that do not line up show none: no number rather than another job's.
        u32 rewards[64];
        int diffs[64];
        const int n = hostcalls::OfferDifficulties(fl::PlayerBase(), rewards, diffs, 64);
        long long rowReward[kRows];
        int rows = 0;
        for (int i = 0; i < kRows; ++i)
        {
            char nm[48];
            sprintf_s(nm, "MissionVendorSummaryReward%d", i);
            std::wstring t;
            if (!m.rows[i].box || !winplates::TextOf(uiclick::FindVisible(nm), t))
                break;
            long long v = 0;
            for (const wchar_t ch : t)
                if (ch >= L'0' && ch <= L'9')
                    v = v * 10 + (ch - L'0');
            rowReward[rows++] = v;
        }
        for (int s = 0; rows > 0 && s + rows <= n; ++s)
        {
            bool match = true;
            for (int i = 0; i < rows && match; ++i)
                match = static_cast<long long>(rewards[s + i]) == rowReward[i];
            if (match)
            {
                for (int i = 0; i < rows; ++i)
                    m.rows[i].difficulty = diffs[s + i];
                m.jobTotal = n, m.jobFirst = s, m.jobRows = rows;
                break;
            }
        }
        for (int i = 0; i < kRows; ++i)
        {
            Row& r = m.rows[i];
            if (!r.box)
                continue;
            char n2[48];
            sprintf_s(n2, "MissionVendorIconFrame%d", i);
            r.type = screens::Upper(baseinfo::HintText(uiclick::FindVisible(n2)));
            sprintf_s(n2, "MissionVendorSummaryReward%d", i);
            winplates::TextOf(uiclick::FindVisible(n2), r.reward);
            sprintf_s(n2, "MissionVendorSummaryDest%d", i);
            winplates::TextOf(uiclick::FindVisible(n2), r.dest);
            sprintf_s(n2, "MissionVendorSummaryTitle%d", i);
            winplates::TextOf(uiclick::FindVisible(n2), r.title);
        }
        // the chosen one's head; a refused job: the game's own caption ("Mission Rejected") in its place, its control parked off the
        // screen with the others (basepage.cpp BoardPlace), so the page says it while the game shows it (audit 109_ 2d)
        winplates::TextOf(uiclick::FindVisible("MissionVendorMissionReward"), m.reward);
        winplates::TextOf(uiclick::FindVisible("MissionVendorMissionDest"), m.dest);
        winplates::TextOf(uiclick::FindVisible("MissionVendorMissionTitle"), m.title);
        if (m.reward.empty())
        {
            std::wstring rejected;
            if (winplates::TextOf(uiclick::FindVisible("MissionVendorMissionReject"), rejected))
                m.rejected = rejected;
        }
        m.accept = AcceptStands();
    }
    else
    {
        for (int i = 0; i < kRows; ++i)
            if (m.rows[i].box)
            {
                char n2[48];
                sprintf_s(n2, "NewsHeadlineHeadline%d", i);
                winplates::TextOf(uiclick::FindVisible(n2), m.rows[i].headline);
            }
        winplates::TextOf(uiclick::FindVisible("NewsStoryHeadline"), m.headline);
        // the market's ticker across the panel, the whole of what the base trades: the game's own control shows a slice of it
        static u32 tickBase = 0;
        static std::wstring tick;
        if (tickBase != fl::PlayerBase())
        {
            tickBase = fl::PlayerBase();
            tick.clear();
            for (const gamedata::Good& g : gamedata::Base(tickBase).goods)
                tick += screens::Upper(hudinfo::EquipName(g.arch)) + L" " + std::to_wstring(static_cast<int>(g.price + 0.5f)) + L"   ---   ";
        }
        if (tick.empty())
            winplates::TextOf(uiclick::FindVisible("NewsTicker"), tick), tickBase = 0;
        m.tickerText = tick;
        m.ticker = g_ticker;
        m.accept = false;
    }
    // its bar, the game's own state
    const u32 bar = TextBar(m.mode);
    m.bar = bar != 0, m.barPos = m.barLo = m.barHi = 0;
    if (bar)
        m.barPos = uiclick::Scroll(bar, 0, false, &m.barLo, &m.barHi);
    m.textSide = m.side == 1 && bar != 0;
}

// ==== THE STORE, window-free (board_screen.h; HUD 2's own pages: every function the window had, by the game's own call)
static u8 R8(uintptr_t a)
{
    u8 v = 0;
    return a && safemem::Read(a, &v, 1) ? v : 0;
}
static u32 Rd(uintptr_t a) { return a ? R32(static_cast<u32>(a)) : 0; }
uintptr_t Record()
{
    if (!exe::RoomInfoOwner.ok() || !exe::PlayerBase.ok())
        return 0;
    const u32 base = Rd(exe::RoomInfoOwner.get() + 0x34);
    if (!base || base != Mem<u32>(exe::PlayerBase))
        return 0;
    const uintptr_t head = Rd(exe::RoomInfoOwner.get() + 0x24);
    uintptr_t n = Rd(head + 4);
    for (int i = 0; n && n != head && i < 64; ++i)
    {
        const u32 key = Rd(n + 0xC);
        if (key == base)
            return Rd(Rd(n + 0x10) + 4);
        n = base < key ? Rd(n) : Rd(n + 8);
    }
    return 0;
}
static std::vector<uintptr_t> Mirror(uintptr_t list)
{
    std::vector<uintptr_t> out;
    for (uintptr_t n = list ? Rd(list + 4) : 0; n && out.size() < 256; n = Rd(n))
        out.push_back(Rd(n + 8));
    return out;
}
std::vector<uintptr_t> Offers() { return Mirror(Record()); }
bool OffersComplete() { return R8(Record() + 0x14) != 0; }
std::vector<uintptr_t> News()
{
    const uintptr_t rec = Record();
    const std::vector<uintptr_t> m = Mirror(rec ? rec + 0x18 : 0);
    std::vector<uintptr_t> out;
    std::vector<bool> taken(m.size());
    for (int pass = 0; pass < 4; ++pass)
        for (size_t i = 0; i < m.size(); ++i)
        {
            const uintptr_t p = m[i];
            const bool take = pass == 0 ? R8(p + 9) != 0 : pass == 1 ? Rd(p + 0xC) == 1 : pass == 2 ? R8(p + 8) != 0 : true;
            if (!taken[i] && take)
                taken[i] = true, out.push_back(p);
        }
    return out;
}
bool NewsComplete() { const uintptr_t rec = Record(); return rec && R8(rec + 0x2C) != 0; }

// (a fault in one of the game's calls below: said once each, the call's result not used)
static void SaidOnce(bool& said, const char* what)
{
    if (!said)
        said = true, Log("boardscreen: a fault in %s (said once): its result is not used", what);
}
static int FormatGuarded(const void* fs, wchar_t* out, int max)
{
    static bool said = false;
    __try
    {
        return hk::Call<int(__fastcall*)(const void*, void*, wchar_t*, int)>(exe::FmtStrFormat, fs, nullptr, out, max);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        out[0] = 0;
        SaidOnce(said, "FmtStr's formatting");
        return -1;
    }
}
bool Formatted(uintptr_t fs, std::wstring& out)
{
    static wchar_t buf[0x1000];
    buf[0] = 0;
    out.clear();
    if (!fs || !exe::FmtStrFormat.ok() || FormatGuarded(reinterpret_cast<const void*>(fs), buf, 0x1000) < 0)
        return false;
    buf[0xFFF] = 0;
    return out = buf, true;
}
std::wstring Format(uintptr_t fs)
{
    std::wstring s;
    Formatted(fs, s);
    return s;
}
std::wstring Reward(int reward)
{
    if (reward == 0)
        return text::Ids(1857);
    std::wstring t = text::Ids(1842), n = std::to_wstring(reward);
    for (int at = static_cast<int>(n.size()) - 3; at > 0; at -= 3) // (%d0: thousands commas, 0x4779A0)
        n.insert(static_cast<size_t>(at), L",");
    const size_t p = t.find(L"%d0");
    if (p != std::wstring::npos)
        t.replace(p, 3, n);
    return t;
}

// ---- the pictures' names, read from the exe (flexe.h JobIconPathStores / NewsIconPathStores / *TextureLibrary)
static bool InImage(uintptr_t p)
{
    static const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    static const uintptr_t end = [] {
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        return base + nt->OptionalHeader.SizeOfImage;
    }();
    return p > base && p < end;
}
static const char* ExeString(uintptr_t p) // a NUL-ended path of the exe's image (under 260 characters), else null
{
    if (!InImage(p))
        return nullptr;
    for (int i = 0; i < 260; ++i)
    {
        char c = 0;
        if (!safemem::Read(p + i, &c, 1))
            return nullptr;
        if (!c)
            return i ? reinterpret_cast<const char*>(p) : nullptr;
    }
    return nullptr;
}
// The seven stores (`C7 /0 [r] imm32`, then six of `8B r disp32` and `C7 /0 [r+4k] imm32`), each checked; a mismatch: none
static bool ReadStores(hk::Sym& at, const char* (&out)[kIconPaths])
{
    if (!at.ok())
        return false;
    uintptr_t p = at.get();
    u8 b[7] = {};
    for (int k = 0; k < kIconPaths; ++k)
    {
        if (k)
        {
            if (!safemem::Read(p, b, 2) || b[0] != 0x8B || (b[1] & 0xC0) != 0x80)
                return false;
            p += 6;
        }
        if (!safemem::Read(p, b, 7) || b[0] != 0xC7 || (b[1] & 0x38) != 0 || (b[1] & 0xC0) != (k ? 0x40 : 0x00) || (b[1] & 7) == 4 || (b[1] & 7) == 5 ||
            (k && b[2] != 4 * k))
            return false;
        u32 imm = 0;
        memcpy(&imm, b + (k ? 3 : 2), 4);
        if (!(out[k] = ExeString(imm)))
            return false;
        p += k ? 7 : 6;
    }
    return true;
}
const char* IconPath(int mode, u32 kind)
{
    struct Table
    {
        bool read = false, ok = false;
        const char* path[kIconPaths] = {};
    };
    static Table t[2];
    Table& m = t[mode == kJobs ? 0 : 1];
    if (!m.read)
    {
        m.read = true, m.ok = ReadStores(mode == kJobs ? exe::JobIconPathStores : exe::NewsIconPathStores, m.path);
        if (!m.ok)
            Log("boardscreen: the %s's row icon table does not read from the exe (its seven stores): its rows draw no icon", mode == kJobs ? "job board" : "news");
    }
    return m.ok ? m.path[kind < kIconPaths ? kind : 0] : nullptr; // (RefreshRows: a kind of 7 or more takes [0])
}
// Whether the game would open the board here: OnScaleFinished 0x440560 opens kinds 2 / 3 only when BoardOpensHere 0x438C00 is
// non-zero (the current location's room found). 1 yes, 0 no (the game opens nothing), -1 unread (the symbol, or a fault in it)
static int g_testOpensHere = -1;
void TestOpensHere(int v) { g_testOpensHere = v; }
static int OpensGuarded()
{
    __try
    {
        return hk::Call<int(__cdecl*)()>(exe::BoardOpensHere) != 0 ? 1 : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}
int OpensHere()
{
    if (g_testOpensHere >= 0) // (TEST ONLY `hud2 core dock opens 0|1|game`: the gate's answer written, the game's not asked)
        return g_testOpensHere;
    return exe::BoardOpensHere.ok() ? OpensGuarded() : -1;
}
// The row icon's word (its tooltip in the window): the job board's from its table JobIconIds, the news's from its Create's seven
// stores NewsIconIdStores (`C7 86 disp32 imm32`, disp 0x594 + 4k, each checked); 0: none (or the table does not read, said once)
u32 IconWord(int mode, u32 kind)
{
    struct Ids
    {
        bool read = false, ok = false;
        u32 id[kIconPaths] = {};
    };
    static Ids t[2];
    Ids& m = t[mode == kJobs ? 0 : 1];
    if (!m.read)
    {
        m.read = true;
        if (mode == kJobs)
            m.ok = exe::JobIconIds.ok() && safemem::Read(exe::JobIconIds.get(), m.id, sizeof m.id);
        else if (exe::NewsIconIdStores.ok())
        {
            m.ok = true;
            for (int k = 0; k < kIconPaths && m.ok; ++k)
            {
                u8 b[10] = {};
                u32 disp = 0;
                m.ok = safemem::Read(exe::NewsIconIdStores.get() + 10u * k, b, 10) && b[0] == 0xC7 && b[1] == 0x86;
                memcpy(&disp, b + 2, 4), memcpy(&m.id[k], b + 6, 4);
                m.ok = m.ok && disp == 0x594u + 4u * k;
            }
        }
        if (!m.ok)
            Log("boardscreen: the %s's row icon words do not read from the exe: its rows show no type word", mode == kJobs ? "job board" : "news");
    }
    if (!m.ok)
        return 0;
    if (kind < kIconPaths)
        return m.id[kind];
    return mode == kJobs ? 0u : 0x42Bu; // (RefreshRows: the job board's none, the news's 0x42B, an immediate at 0x4A5270)
}
const char* TextureLibrary(int mode)
{
    hk::Sym& s = mode == kJobs ? exe::JobTextureLibrary : exe::NewsTextureLibrary;
    return s.ok() ? ExeString(s.get()) : nullptr;
}
static const char* NameGuarded(void* fn, uintptr_t props)
{
    static bool said = false;
    __try
    {
        return reinterpret_cast<const char*(__thiscall*)(uintptr_t)>(fn)(props);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        SaidOnce(said, "the picture's name call (get_icon_texture / get_logo_texture)");
        return nullptr;
    }
}
static void* PictureCall(int mode)
{
    static void* const fn[2] = {
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("common.dll"), "?get_icon_texture@MissionVendorProperties@@QBEPBDXZ")),
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("common.dll"), "?get_logo_texture@NewsBroadcastProperties@@QBEPBDXZ"))};
    return fn[mode == kJobs ? 0 : 1];
}
bool PictureCallFound(int mode) { return PictureCall(mode) != nullptr; }
bool PictureName(int mode, uintptr_t props, std::string& name)
{
    void* f = PictureCall(mode);
    const char* n = f && props ? NameGuarded(f, props) : nullptr;
    name.clear();
    for (int i = 0; n && i < 128; ++i) // (copied at once through the guarded read: a texture's name is short)
    {
        char c = 0;
        if (!safemem::Read(reinterpret_cast<uintptr_t>(n) + i, &c, 1))
            return name.clear(), false;
        if (!c)
            return true;
        name += c;
    }
    return name.clear(), false;
}

// ---- the reveal (RevealText 0x459950), as the windows make it at their opening and each selection (ui.md "The reveal")
bool RevealSafe(uintptr_t fs, int depth, std::string* why)
{
    static auto getBase = reinterpret_cast<const void*(__cdecl*)(u32)>(GetProcAddress(GetModuleHandleA("common.dll"), "?get_base@Universe@@YAPAUIBase@1@I@Z"));
    static auto getSystem = reinterpret_cast<const void*(__cdecl*)(u32)>(GetProcAddress(GetModuleHandleA("common.dll"), "?get_system@Universe@@YAPBUISystem@1@I@Z"));
    auto no = [why](const std::string& w) { return why ? (*why = w, false) : false; };
    if (!getBase || !getSystem)
        return no("Common's get_base / get_system unresolved");
    if (!fs || depth > 8)
        return no("a null or too deep FmtStr");
    int guard = 0;
    for (uintptr_t n = Rd(fs); n && ++guard < 64; n = Rd(n))
    {
        u16 kind = 0;
        safemem::Read(n + 8, &kind, 2);
        const u32 v = Rd(n + 4);
        if (kind == L'B' && !getBase(v))
            return no("unknown base " + std::to_string(v));
        if (kind == L'S' && !getSystem(v))
            return no("unknown system " + std::to_string(v));
        if (kind == L'!' && !RevealSafe(v, depth + 1, why))
            return false;
    }
    return true;
}
uintptr_t OfferTerms(uintptr_t fs)
{
    int guard = 0;
    for (uintptr_t n = fs ? Rd(fs) : 0; n && ++guard < 64; n = Rd(n))
    {
        u16 kind = 0;
        safemem::Read(n + 8, &kind, 2);
        if (const uintptr_t piece = Rd(n + 4); kind == L'!' && piece && Rd(piece + 4) == kOfferTermsIds)
            return piece;
    }
    return 0;
}
static bool RevealGuarded(uintptr_t fs)
{
    static bool said = false;
    __try
    {
        hk::Call<void(__cdecl*)(const void*)>(exe::RevealText, reinterpret_cast<const void*>(fs));
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        SaidOnce(said, "RevealText (map knowledge of this text not given)");
        return false;
    }
}
int Reveal(int mode, uintptr_t props)
{
    if (!props || !exe::RevealText.ok() || !exe::KnowledgeMap.ok() || !Mem<u32>(exe::KnowledgeMap))
        return -1;
    int n = 0;
    const uintptr_t texts[3] = {props + (mode == kJobs ? 0x14u : 0x28u), props + (mode == kJobs ? 0x2Cu : 0x40u), mode == kJobs ? props + 0x44 : 0};
    for (const uintptr_t fs : texts) // (the window's order: destination, title, text / headline, body)
    {
        std::string why;
        if (!fs)
            continue;
        if (!RevealSafe(fs, 0, &why))
        {
            static bool said = false;
            if (!said)
                said = true, Log("boardscreen: a text not revealed (said once): %s - the game's RevealText would fault on it", why.c_str());
            continue;
        }
        if (!RevealGuarded(fs))
            return -1;
        ++n;
    }
    return n;
}

// ---- ACCEPT: IServer MissionResponse(+8, +0xC, true, OwnClientId), the board's only request (ui.md "The ACCEPT button"); its
// answer comes later through the receive table's MissionAcceptRecv entry, chained here (the game's handler runs after, as before)
static Answer g_answer;
static bool g_waiting = false;
using RecvFn = void(__stdcall*)(u32, const void*, int);
static RecvFn g_origRecv = nullptr;
static uintptr_t g_recvSlot = 0;
static int Decode(const void* buf, int len, wchar_t* text)
{
    static HMODULE m = GetModuleHandleA("common.dll");
    static auto mbMake = reinterpret_cast<void(__thiscall*)(void*)>(GetProcAddress(m, "??0MarshalBuffer@@QAE@XZ"));
    static auto mbUse = reinterpret_cast<void(__thiscall*)(void*, const void*, int)>(GetProcAddress(m, "?use_read_buffer@MarshalBuffer@@QAEXPBEH@Z"));
    static auto mvaMake = reinterpret_cast<void(__thiscall*)(void*)>(GetProcAddress(m, "??0MissionVendorAcceptance@@QAE@XZ"));
    static auto mvaRead = reinterpret_cast<void(__thiscall*)(void*, void*)>(GetProcAddress(m, "?unmarshal@MissionVendorAcceptance@@QAEXPAVMarshalBuffer@@@Z"));
    static auto mvaFree = reinterpret_cast<void(__thiscall*)(void*)>(GetProcAddress(m, "??1MissionVendorAcceptance@@QAE@XZ"));
    if (!mbMake || !mbUse || !mvaMake || !mvaRead || !mvaFree)
        return -3;
    // (room over the types' sizes: MarshalBuffer 0x18, MissionVendorAcceptance 0x24 - the decomp's static_asserts,
    // include\common_net.h:227 and include\common_goods.h:575)
    alignas(8) unsigned char mb[0x40] = {}, mva[0x60] = {};
    __try
    {
        mbMake(mb), mbUse(mb, buf, len), mvaMake(mva), mvaRead(mva, mb);
        const int accepted = mva[8];
        FormatGuarded(mva + 0xC, text, 0x400);
        mvaFree(mva);
        return accepted;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -2;
    }
}
static AnswerFn g_listener = nullptr;
void Listen(AnswerFn fn) { g_listener = fn; }
static void __stdcall AcceptRecv(u32 a, const void* buf, int len)
{
    static wchar_t text[0x400];
    text[0] = 0;
    const int accepted = Decode(buf, len, text);
    text[0x3FF] = 0;
    // (the page's only while its ACCEPT waits: a late one - after the wait gave up - or another sender's is not shown as its answer)
    const bool page = g_waiting;
    if (page)
        g_answer.accepted = accepted, g_answer.text = text, ++g_answer.seq, g_waiting = false;
    Log("boardscreen: an acceptance answer: accepted %d%s", accepted, page ? "" : " (no ACCEPT of the page waits: not shown as its answer)");
    if (g_listener)
        g_listener(accepted, text);
    if (g_origRecv) // (never null while the entry holds ours: Stop keeps it when the entry could not be given back)
        g_origRecv(a, buf, len);
}
bool InstallRecv(std::string& why)
{
    if (g_recvSlot)
        return true;
    if (!exe::MissionAcceptRecv.ok())
        return why = "MissionAcceptRecv unresolved", false;
    const u32 fn = static_cast<u32>(exe::MissionAcceptRecv.get());
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    uintptr_t hit = 0;
    int hits = 0;
    for (int s = 0; s < nt->FileHeader.NumberOfSections; ++s)
        if (!(sec[s].Characteristics & IMAGE_SCN_MEM_EXECUTE))
            for (uintptr_t a = base + sec[s].VirtualAddress, end = a + sec[s].Misc.VirtualSize; a + 4 <= end; a += 4)
                if (Rd(a) == fn)
                    hit = a, ++hits;
    if (hits != 1)
    {
        Log("boardscreen: MissionAcceptRecv is in %d table entries, not one: the page's ACCEPT is not sent", hits);
        return why = "the answer's receive entry is not found once (" + std::to_string(hits) + ")", false;
    }
    g_origRecv = reinterpret_cast<RecvFn>(hk::PatchVtable(reinterpret_cast<void**>(hit), 0, reinterpret_cast<void*>(&AcceptRecv)));
    if (!g_origRecv)
        return why = "the answer's receive entry could not be written", false;
    g_recvSlot = hit;
    Log("boardscreen: the acceptance answer is read (receive table entry 0x%08X)", static_cast<u32>(hit));
    return true;
}
void Stop()
{
    if (!g_recvSlot)
        return;
    const bool ok = hk::UnpatchVtable(reinterpret_cast<void**>(g_recvSlot), 0, reinterpret_cast<void*>(&AcceptRecv), reinterpret_cast<void*>(g_origRecv));
    Log("boardscreen: the acceptance receive entry %s", ok ? "restored" : "NOT restored (the entry no longer holds ours)");
    g_recvSlot = 0, g_waiting = false, g_listener = nullptr;
    if (ok) // (not given back: whoever holds the entry may still call ours, which then needs the game's handler)
        g_origRecv = nullptr;
}
const Answer& LastAnswer() { return g_answer; }
// (an answer that never comes - a load, a lost packet - frees ACCEPT after kAnswerWaitMs, said once each time)
static unsigned long long g_sentAt = 0;
bool Waiting()
{
    if (g_waiting && flclock::GameMs64() - g_sentAt > kAnswerWaitMs) // (the game's clock: a bench world's stepped time too)
    {
        g_waiting = false;
        Log("boardscreen: no acceptance answer in %u ms: ACCEPT is free again", static_cast<unsigned>(kAnswerWaitMs));
    }
    return g_waiting;
}
// the request to the server, guarded as the board's other calls are: false, a fault in it
static bool SendAccept(u32 fn, uintptr_t server, u32 a, u32 b, u32 client)
{
    __try
    {
        reinterpret_cast<void(__thiscall*)(uintptr_t, u32, u32, bool, u32)>(fn)(server, a, b, true, client);
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}
int Accept(uintptr_t props, std::string& why)
{
    if (!props)
        return why = "no offer chosen (the window's ACCEPT needs a selection)", 1;
    if (Waiting())
        return why = "an acceptance sent and not answered", 2;
    if (!exe::ServerIface.ok() || !Mem<u32>(exe::ServerIface) || !exe::OwnClientId.ok())
        return why = "no server interface", 3;
    if (std::string w; !InstallRecv(w))
        return why = "the answer cannot be read: " + w, 4;
    const uintptr_t server = Mem<u32>(exe::ServerIface);
    const u32 fn = Rd(Rd(server) + iserver::kMissionResponse);
    if (!fn)
        return why = "no MissionResponse in the server's table", 5;
    g_waiting = true, g_sentAt = flclock::GameMs64();
    if (!SendAccept(fn, server, Rd(props + 8), Rd(props + 0xC), Mem<u32>(exe::OwnClientId)))
    {
        g_waiting = false;
        Log("boardscreen: the acceptance faulted in the server's call: ACCEPT is free again");
        return why = "a fault in the server's call", 6;
    }
    return why = "sent", 0;
}
// THE TICKER: a COPY of NN_News::BuildTicker 0x4A5890 (a member of the window, no window-free call; docs\STOPGAPS.md; held to it by `hud2 core dock window news`):
// rounds while the text is under 0x80 characters (and not empty): each story the window lists (its order) with byte +8 set, its
// headline +0x28 formatted and " --- "; then the market's commodities (ClientMarketCollectCategory 0x437F70 with 0: stock > 0,
// GoodInfo type 0, the map's order) whose MarketGoodInfo +0x10 is 0 or 2 and floor(MarketGoodPrice) > 0 with a name (GoodInfo
// +0x88): the name upper-cased, " ", the price, " --- ". A piece goes in only while the whole stays under 0x400.
std::wstring Ticker()
{
    static auto findById = reinterpret_cast<const u8*(__cdecl*)(u32)>(GetProcAddress(GetModuleHandleA("common.dll"), "?find_by_id@GoodList@@YAPBUGoodInfo@@I@Z"));
    std::wstring out;
    const std::vector<uintptr_t> news = News();
    const u32 market = dealers::Market();
    const std::vector<std::pair<u32, uintptr_t>> goods = market ? dealers::MarketGoods(market) : std::vector<std::pair<u32, uintptr_t>>();
    auto put = [&out](const std::wstring& piece) {
        if (out.size() + piece.size() < 0x400)
            out += piece;
    };
    do
    {
        const size_t before = out.size();
        for (const uintptr_t p : news)
            if (R8(p + 8))
                put(Format(p + kStoryHead).substr(0, 0xFF) + L" --- ");
        for (const auto& [good, mgi] : goods)
        {
            int stock = 0;
            u32 trans = 0;
            safemem::Read(mgi + 0x1C, &stock, 4), safemem::Read(mgi + 0x10, &trans, 4);
            const u8* gi = findById ? findById(good) : nullptr;
            if (stock <= 0 || !gi || Rd(reinterpret_cast<uintptr_t>(gi) + 0x4C) != 0 || (trans != 0 && trans != 2))
                continue;
            const int price = static_cast<int>(std::floor(dealers::Price(market, good)));
            const u32 ids = Rd(reinterpret_cast<uintptr_t>(gi) + 0x88);
            if (price <= 0 || !ids)
                continue;
            std::wstring name = text::Ids(ids).substr(0, 0xFF);
            name = str::Upper(name);
            put(name + L" " + std::to_wstring(price) + L" --- ");
        }
        if (out.size() == before) // (nothing more fits: the window's loop ends on its own count)
            break;
    } while (!out.empty() && out.size() < 0x80);
    return out;
}
std::string TickerCheck()
{
    const u32 w = uiclick::Find(kNewsName);
    if (!w || !exe::VtNews.is(Rd(w)))
        return "ticker check: no NN_News window open";
    std::wstring theirs;
    for (uintptr_t p = Rd(w + 0x344), i = 0; p && i < 0x400; ++i) // (BuildTicker's _wcsdup, stored at +0x344: 0x4A5BF1)
    {
        wchar_t c = 0;
        if (!safemem::Read(p + 2 * i, &c, 2) || !c)
            break;
        theirs += c;
    }
    const std::wstring ours = Ticker();
    return std::string("ticker check: ") + (ours == theirs ? "EQUAL" : "DIFFER") + " (" + std::to_string(ours.size()) + " / " + std::to_string(theirs.size()) +
           " characters)\n  window: " + text::Utf8(theirs) + "\n  page:   " + text::Utf8(ours);
}
static int g_testWhyEmpty = -1;
void TestEmpty(int why) { g_testWhyEmpty = why; }
bool TestEmptying() { return g_testWhyEmpty >= 0; }
u32 EmptyIds()
{
    if (!exe::PlayerShipArch.ok() || !Mem<u32>(exe::PlayerShipArch))
        return 0x3B0;
    const int why = g_testWhyEmpty >= 0 ? g_testWhyEmpty : exe::MissionWhyEmpty.ok() ? Mem<int>(exe::MissionWhyEmpty) : 0;
    switch (why) // (the board's Create 0x48B6E0, its jump table at 0x48B93C; another value: no words, the text control's id 0)
    {
    case 0:
    case 4: return 0x3D0;
    case 1: return 0x384;
    case 2: return 0x385;
    case 3: return 0x386;
    default: return 0;
    }
}
} // namespace boardscreen
