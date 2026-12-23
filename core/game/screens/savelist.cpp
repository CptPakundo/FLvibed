// The game's save list without its window: savelist.h. CharSession +0x1B8 (exe::SaveList) is the first node of a list, its nodes {next, prev, record},
// the last one's next 0: the first is a record like the others (seen 20 Dec 2026: Restart.fl in single player, where it is hidden anyway);
// a record (0x2DC bytes) is filled by the list's callback 0x5AA9C0 from the server's answer (audit 82a, checked in game 12 Nov 2026).
#include "savelist.h"

#include "flexe.h"
#include "hook.h"
#include "safemem.h"
#include "text.h"

#include <windows.h>

#include <cstdlib>

namespace savelist
{
namespace
{
constexpr u32 kHidden = 0x200;  // Restart.fl: never listed
constexpr u32 kAuto = 0x201;    // AutoSave.fl: listed as "AUTO SAVE", no save over it, no delete
constexpr u32 kName = 0x208;    // wchar_t* the pilot's name (Freelancer-Decomp page_character_select.cpp FillRow, column 0)
constexpr u32 kDesc = 0x218;   // wchar_t* description (typed)
constexpr u32 kDescIds = 0x224; // the description's IDS (the autosave 1628, a mission's Act_Save), 0 = typed
constexpr u32 kTime = 0x228;    // FILETIME, already local time (the server writes GetLocalTime)
constexpr u32 kShip = 0x230;    // ship archetype
constexpr u32 kCredits = 0x234; // seen in game 12 Nov 2026: SaveC701's money (500000) here, the rank at +0x270
constexpr u32 kSystem = 0x260;
constexpr u32 kBase = 0x264; // 0xA7303E0D in the autosave made at Planet Manhattan (that base's id), 0 in two saves made in space
constexpr u32 kRank = 0x270;
constexpr int kNodesMost = 4096;

u32 R32(uintptr_t a)
{
    u32 v = 0;
    return a && safemem::Read(a, &v, 4) ? v : 0;
}
bool Flag(uintptr_t a)
{
    u8 v = 0;
    return safemem::Read(a, &v, 1) && v != 0;
}
template <class C> std::basic_string<C> Text(uintptr_t a, size_t most)
{
    std::basic_string<C> s;
    for (size_t i = 0; a && i < most; ++i)
    {
        C c = 0;
        if (!safemem::Read(a + sizeof(C) * i, &c, sizeof(C)) || !c)
            break;
        s += c;
    }
    return s;
}
// The description as the window shows it (0x488B70): the IDS's text when +0x224 is set, else the typed text
std::wstring DescOf(uintptr_t r)
{
    const u32 ids = R32(r + kDescIds);
    return ids ? text::Ids(ids) : Text<wchar_t>(R32(r + kDesc), 64);
}
// The time as the window shows it: Common.dll filetime_to_wstring (0x6303360): "" for 0, else the user's short date, a space and the
// 24-hour time without seconds, no UTC conversion (audit 82a section 1)
std::wstring TimeOf(const FILETIME& ft)
{
    SYSTEMTIME st{};
    if ((!ft.dwLowDateTime && !ft.dwHighDateTime) || !FileTimeToSystemTime(&ft, &st))
        return L"";
    char d[64] = {}, t[64] = {};
    GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, nullptr, d, sizeof d);
    GetTimeFormatA(LOCALE_USER_DEFAULT, TIME_NOSECONDS | TIME_NOTIMEMARKER | TIME_FORCE24HOURFORMAT, &st, nullptr, t, sizeof t);
    const std::string s = std::string(d) + " " + t;
    wchar_t w[160] = {};
    mbstowcs(w, s.c_str(), 159);
    return w;
}
// `f(record)` for each record of the store
template <class F> void Each(F f)
{
    const uintptr_t first = exe::SaveList.ok() ? R32(exe::SaveList.get()) : 0;
    int n = 0;
    for (uintptr_t at = first; at && (at != first || !n) && n < kNodesMost; at = R32(at), ++n)
        if (const uintptr_t r = R32(at + 8))
            f(r);
}
// The system's record (Universe::get_system: ISystem +0x4C id, +0x68 strid_name, as core\game\baseinfo.cpp reads it)
uintptr_t SystemOf(u32 system)
{
    static const auto get = reinterpret_cast<const u8*(__cdecl*)(u32)>(GetProcAddress(GetModuleHandleA("common.dll"), "?get_system@Universe@@YAPBUISystem@1@I@Z"));
    if (!get || !system)
        return 0;
    __try
    {
        return reinterpret_cast<uintptr_t>(get(system));
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return 0;
    }
}
std::string Plain(std::string s) // lower case, its name alone, with its ".fl"
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (const size_t slash = s.find_last_of("\\/"); slash != std::string::npos)
        s = s.substr(slash + 1);
    return s.size() < 3 || s.compare(s.size() - 3, 3, ".fl") != 0 ? s + ".fl" : s;
}
} // namespace

std::vector<Row> Records()
{
    std::vector<Row> out;
    Each([&](uintptr_t r) {
        Row x;
        FILETIME ft{};
        (void)safemem::Read(r + kTime, &ft, sizeof ft);
        x.at = r, x.file = Text<char>(r, 0x200), x.hidden = Flag(r + kHidden), x.autosave = Flag(r + kAuto);
        x.name = Text<wchar_t>(R32(r + kName), 64), x.desc = DescOf(r), x.descIds = R32(r + kDescIds), x.time = TimeOf(ft), x.stamp = static_cast<unsigned long long>(ft.dwHighDateTime) << 32 | ft.dwLowDateTime;
        x.system = R32(r + kSystem), x.rank = R32(r + kRank), x.credits = R32(r + kCredits), x.ship = R32(r + kShip), x.base = R32(r + kBase);
        out.push_back(x);
    });
    return out;
}
std::vector<Row> Rows()
{
    std::vector<Row> rows;
    for (Row& r : Records())
        if (!r.hidden && rows.size() < kRowsMost)
            rows.push_back(std::move(r));
    return rows;
}
unsigned long long Stamp()
{
    unsigned long long h = 14695981039346656037ull;
    auto add = [&](u32 v) { h = (h ^ v) * 1099511628211ull; };
    Each([&](uintptr_t r) { add(static_cast<u32>(r)), add(R32(r + kTime)), add(R32(r + kTime + 4)), add(R32(r + kDesc));
        for (const u32 at : {kRank, kCredits, kShip, kSystem, kBase}) // (written over under the same time and name: its facts may differ)
            add(R32(r + at));
    });
    return h;
}
bool SameFile(const std::string& a, const std::string& b) { return Plain(a) == Plain(b); }
const Row* Find(const std::vector<Row>& rows, const std::string& file)
{
    for (const Row& r : rows)
        if (SameFile(r.file, file))
            return &r;
    return nullptr;
}
std::wstring SystemName(u32 system)
{
    const uintptr_t a = SystemOf(system);
    return a && R32(a + 0x4C) == system ? text::Ids(R32(a + 0x68)) : L"";
}
} // namespace savelist
