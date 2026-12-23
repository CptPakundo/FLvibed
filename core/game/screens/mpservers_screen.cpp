// The multiplayer server list's servers: mpservers_screen.h. The page's fields (vt 0x5E2BDC, RebuildTable 0x56FDF0, its handler 0x5714D0) and the
// records' (FillRow 0x570040, the filter's dialog 0x5637B0) were read in Ghidra on 20 Dec 2026: docs\game\multiplayer.md "The server list's records".
#include "mpservers_screen.h"

#include "clock.h"
#include "flexe.h"
#include "game/room.h"
#include "hook.h"
#include "safemem.h"
#include "ui/winplates.h"

#include <algorithm>
#include <cstdlib>

namespace mpservers
{
using namespace winplates;

namespace
{
// the page's
constexpr u32 kTable = 0xC4, kScroll = 0xC8, kStatus = 0xCC, kTop = 0x118, kColumnAt = 0x298, kUp = 0x29C, kFilterAt = 0x2A4, kPickAt = 0x2C8;
constexpr u32 kTableRows = 0x4C4, kRowSize = 12, kRowHas = 8, kHasRecord = 8; // (a row's payload holds a copy of its record)
// the filter's
constexpr u32 kByPing = 4, kByVisited = 5, kByVersion = 6, kByLocked = 8, kByLan = 9, kMostPing = 0x10, kFilterSize = 0x24;
// a record's
constexpr u32 kSize = 0x9C, kPingAt = 0x2C, kLanAt = 0x3E, kNameAt = 0x44, kAboutAt = 0x54, kPlayersAt = 0x84, kMostAt = 0x88, kVersionAt = 0x8C, kIdAt = 0x90,
              kLockedAt = 0x94, kOpenAt = 0x95, kPvpAt = 0x96;
constexpr u32 kFirst = 0x144, kLast = 0x148, kChanged = 0x238; // the session's records
constexpr u32 kNone = 0xFFFFFFFF;
constexpr int kMostServers = 4096;
constexpr u32 kSortMsg = 0xF001, kAnewMsg = 0xF005;
constexpr ULONGLONG kReadMs = 250; // (the page itself fills its table once a second at most)

struct OldVector // the old runtime's
{
    u32 alloc, first, last, end;
};
bool Page(u32 root)
{
    u32 vt = 0;
    return root && R32(root, vt) && exe::VtServerList.is(vt);
}
// The game's own call, its list kept from one to the next (it grows it)
bool Get(OldVector& v, u32 less, u32 filter)
{
    __try
    {
        hk::Call<void(__thiscall*)(uintptr_t, OldVector*, u32, u32)>(exe::ServerListGet, exe::CharSession.get(), &v, less, filter);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool Known(u32 record)
{
    __try
    {
        return hk::Call<bool(__thiscall*)(uintptr_t, u32)>(exe::ServerKnown, exe::CharSession.get(), record);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
std::wstring Words(u32 at, u32 most) // an old runtime's wide string
{
    u32 text = 0, n = 0;
    if (!R32(at + 4, text) || !R32(at + 8, n) || !text || !n)
        return L"";
    std::wstring s(std::min(n, most), L'\0');
    return RBytes(text, &s[0], s.size() * 2) ? s : L"";
}
bool Record(u32 at, u32 ours, Server& s)
{
    u8 r[kSize];
    if (!RBytes(at, r, sizeof(r)))
        return false;
    const auto word = [&](u32 off) {
        u32 v;
        memcpy(&v, r + off, 4);
        return v;
    };
    s.id = word(kIdAt), s.ping = static_cast<int>(word(kPingAt)), s.players = static_cast<int>(word(kPlayersAt)), s.most = static_cast<int>(word(kMostAt));
    s.version = word(kVersionAt), s.ours = s.version == ours, s.lan = r[kLanAt] != 0, s.locked = r[kLockedAt] != 0, s.closed = !r[kOpenAt], s.pvp = r[kPvpAt] != 0;
    s.name = Words(at + kNameAt, 128), s.address = Words(at, 64), s.about = Words(at + kAboutAt, 4096), s.visited = Known(at);
    return true;
}
struct Kept
{
    u32 root = 0;
    ULONGLONG at = 0;
    u32 column = 0, first = 0, last = 0;
    u8 up = 0, filter[kFilterSize] = {};
    List list;
} g;
} // namespace

bool Read(List& l, u32 root)
{
    static OldVector v = {};
    u32 column = 0, pick = 0, first = 0, last = 0, ours = 0;
    u8 up = 0, filter[kFilterSize] = {};
    if (!Page(root) || !exe::ServerListGet.ok() || !exe::CharSession.ok() || !exe::ServerOrderUp.ok() || !exe::ServerOrderDown.ok() || !exe::ServerKnown.ok() ||
        !exe::GameVersion.ok())
        return false;
    const u32 session = static_cast<u32>(exe::CharSession.get());
    if (!R32(root + kColumnAt, column) || column >= kColumns || !R8(root + kUp + column, up) || !R32(root + kPickAt, pick) || !RBytes(root + kFilterAt, filter, sizeof(filter)) ||
        !R32(session + kFirst, first) || !R32(session + kLast, last) || !R32(static_cast<u32>(exe::GameVersion.get()), ours) || last < first)
        return false;
    const ULONGLONG now = flclock::WallMs64();
    if (g.root != root || now - g.at >= kReadMs || g.column != column || g.up != up || g.first != first || g.last != last || memcmp(g.filter, filter, sizeof(filter)))
    {
        List n;
        n.held = first ? static_cast<int>((last - first) / kSize) : 0;
        u32 less = 0;
        if (!R32(static_cast<u32>((up ? exe::ServerOrderUp : exe::ServerOrderDown).get()) + 4 * column, less) || !Get(v, less, root + kFilterAt))
            return false;
        const u32 count = v.first && v.last >= v.first ? (v.last - v.first) / 4 : 0;
        if (count > kMostServers)
            return false;
        for (u32 i = 0; i < count; ++i)
        {
            u32 at = 0;
            Server s;
            if (!R32(v.first + 4 * i, at) || !Record(at, ours, s))
                return false;
            n.servers.push_back(std::move(s));
        }
        g.root = root, g.at = now, g.column = column, g.up = up, g.first = first, g.last = last, g.list = std::move(n);
        memcpy(g.filter, filter, sizeof(filter));
    }
    l = g.list, l.column = static_cast<int>(column), l.up = up != 0, l.picked = pick != kNone, l.pick = pick;
    return true;
}

u32 StatusControl(u32 root)
{
    u32 c = 0;
    return Page(root) && R32(root + kStatus, c) ? c : 0;
}

bool Sort(u32 root, int column)
{
    u32 table = 0;
    if (!Page(root) || column < 0 || column >= kColumns || !R32(root + kTable, table) || !table)
        return false;
    uiclick::PostScreenMsg(root, kSortMsg, table, static_cast<u32>(column));
    return true;
}

bool ReadFilter(Filter& f, u32 root)
{
    u8 b[kFilterSize];
    if (!Page(root) || !RBytes(root + kFilterAt, b, sizeof(b)))
        return false;
    f.ping = b[kByPing] != 0, f.unvisited = b[kByVisited] != 0, f.version = b[kByVersion] != 0, f.locked = b[kByLocked] != 0, f.internet = b[kByLan] != 0;
    memcpy(&f.most, b + kMostPing, 4);
    return true;
}
bool SetFilter(const Filter& f, u32 root)
{
    u32 scroll = 0;
    if (!Page(root) || !R32(root + kScroll, scroll))
        return false;
    const u32 at = root + kFilterAt, most = static_cast<u32>(std::max(0, f.most));
    bool ok = safemem::Write(at + kByPing, f.ping) && safemem::Write(at + kByVisited, f.unvisited) && safemem::Write(at + kByVersion, f.version) &&
              safemem::Write(at + kByLocked, f.locked) && safemem::Write(at + kByLan, f.internet);
    for (u32 i = 0; i < 4; ++i)
        ok = ok && safemem::Write(at + kMostPing + i, static_cast<u8>(most >> 8 * i));
    uiclick::PostScreenMsg(root, kAnewMsg, scroll, 0);
    return ok;
}

bool Pick(u32 root, u32 id)
{
    List l;
    u32 table = 0, scroll = 0;
    if (!Read(l, root) || !R32(root + kTable, table) || !R32(root + kScroll, scroll))
        return false;
    const int rows = uiclick::TableRows(table);
    u32 flags = 0;
    if (rows < 2 || !R32(table + kTableRows, flags) || !flags)
        return false;
    const int picked = uiclick::TableSelected(table);
    for (int r = 1; r < rows; ++r) // (row 0: the heads)
    {
        u32 has = 0, its = 0;
        if (!R32(flags + kRowSize * static_cast<u32>(r) + kRowHas, has) || !has || !R32(has + kHasRecord + kIdAt, its) || its != id)
            continue;
        if (l.picked && l.pick == id && picked == r)
            return true;
        return (void)uiclick::SelectTableRow(table, r, false), false; // (the page hears of it at the frame's end)
    }
    const auto at = std::find_if(l.servers.begin(), l.servers.end(), [&](const Server& s) { return s.id == id; });
    u32 top = 0;
    if (at != l.servers.end() && R32(root + kTop, top))
        (void)uiclick::Scroll(scroll, static_cast<float>(static_cast<int>(at - l.servers.begin()) - static_cast<int>(top)), false, nullptr, nullptr); // (its table filled anew at once)
    return false;
}

// ---- the test surface's records
std::string Plant(int n)
{
    if (!TestSwitch())
        return "the test switch is off";
    const HMODULE crt = GetModuleHandleA("msvcrt.dll");
    void*(__cdecl* const take)(size_t) = crt ? reinterpret_cast<void*(__cdecl*)(size_t)>(GetProcAddress(crt, "malloc")) : nullptr; // (the game frees them)
    u32 first = 0, last = 0, ours = 0;
    const u32 session = static_cast<u32>(exe::CharSession.get());
    if (!take || !session || !R32(session + kFirst, first) || !R32(session + kLast, last) || !R32(static_cast<u32>(exe::GameVersion.get()), ours))
        return "not here";
    if (first != last)
        return "the game's list holds " + std::to_string((last - first) / kSize) + " already";
    n = std::clamp(n, 1, 200);
    u8* const all = static_cast<u8*>(take(static_cast<size_t>(n) * kSize));
    if (!all)
        return "no memory";
    memset(all, 0, static_cast<size_t>(n) * kSize);
    const auto words = [&](u8* at, const std::wstring& s) { // {allocator, text, length, room}, how many share it before the text: none
        wchar_t* const b = static_cast<wchar_t*>(take((s.size() + 2) * 2));
        if (!b)
            return;
        b[0] = 0, memcpy(b + 1, s.c_str(), (s.size() + 1) * 2);
        const u32 v[4] = {0, static_cast<u32>(reinterpret_cast<uintptr_t>(b + 1)), static_cast<u32>(s.size()), static_cast<u32>(s.size())};
        memcpy(at, v, 16);
    };
    for (int i = 0; i < n; ++i)
    {
        u8* const r = all + static_cast<size_t>(i) * kSize;
        const auto put = [&](u32 off, u32 v) { memcpy(r + off, &v, 4); };
        const std::wstring k = std::to_wstring(i + 1);
        words(r + kNameAt, i == 4 ? L"Planted server five, with a name longer than the column that holds it" : L"Planted server " + k);
        words(r + kAboutAt, i % 4 == 3 ? L"" : i % 5 == 1 ? L"Roleplay, all houses.\nRules: no attacks at docking rings, no cheats, English in the open channel. The server starts anew every day at 06:00, "
                                                            L"the ships and the money stay. Ask in the channel for a trade route; new pilots get an escort."
                                                          : L"Description of planted server " + k);
        put(kPingAt, i % 7 == 6 ? static_cast<u32>(-2) : i % 7 == 5 ? static_cast<u32>(-1) : 8 + static_cast<u32>(i * 37) % 300);
        put(kPlayersAt, static_cast<u32>(i * 5) % 64), put(kMostAt, 64), put(kIdAt, 1000 + static_cast<u32>(i));
        put(kVersionAt, i % 6 == 2 ? ours + 0x00010000 : ours);
        r[kLockedAt] = i % 3 == 0, r[kOpenAt] = i % 5 != 0, r[kPvpAt] = i % 2 == 0;
        // (+0x28 and +0x98 stay 0: the game's own CONNECT, 0x5A9C30, turns such a record down before it opens anything. A locked one is taken, as
        // its password is asked after that: it names this PC itself, at a port nothing listens on)
        if (r[kLockedAt])
            words(r, L"127.0.0.1:1"), put(0x10, 0x7F000001), put(0x14, 1), put(0x28, 1), put(0x98, 2);
        else
            words(r, L"192.0.2." + k + (i % 2 ? L":2302" : L"")), put(0x14, 2302);
    }
    const u32 at = static_cast<u32>(reinterpret_cast<uintptr_t>(all)), v[3] = {at, at + static_cast<u32>(n) * kSize, at + static_cast<u32>(n) * kSize};
    memcpy(&Mem<u8>(exe::CharSession, kFirst), v, sizeof(v));
    Mem<u8>(exe::CharSession, kChanged) = 1;
    return "planted " + std::to_string(n);
}
} // namespace mpservers
