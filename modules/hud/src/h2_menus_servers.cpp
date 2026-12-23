// The multiplayer server list (h2_menukinds.h): the game's eight columns over all its servers (core\game\screens\mpservers_screen.h), under them the
// one in hand in its own words. A choice is the game's: its window is told to select that server, and CONNECT is pressed only once it says
// it has. Its filter: the small page (h2_menus_small.h), which writes what the game's own filter box writes.
#include "flexe.h"
#include "game/events.h"
#include "game/screens/mpservers_screen.h"
#include "game/screens/mpsession_screen.h"
#include "game/screens/nnhelp_screen.h"
#include "h2_menus_small.h"
#include "log.h"
#include "text.h"
#include "ui/winplates.h"

#include <windows.h>

#include <algorithm>

namespace h2menus
{
using h2menufill::Menu;
using h2menufill::Row;

namespace
{
constexpr u32 kHeads[mpservers::kColumns] = {1863, 1861, 1862, 1864, 1865, 1866, 1867, 1868}; // (the game's words for its columns)
constexpr u32 kYes = 1831, kNo = 1832, kNoAccounts = 1871, kPassword = 1872;
constexpr float kChars[mpservers::kColumns] = {44, 21, 0, 0, 8, 11, 0, 14}; // (0: its head's)
constexpr u32 kSubTitle = 0xDC;      // (the window's line under its title: LAN games only, or the internet's too)
constexpr ULONGLONG kWaitsMs = 4000; // a choice waits so long for the window to take it (it slides in about 2 s)
constexpr ULONGLONG kSaidMs = 500;
constexpr int kPings[] = {50, 100, 150, 200, 300, 500, 1000};

struct State
{
    u32 root = 0;
    int action = 0; // a press the window has not taken yet (mpsessionrules::ServerAction)
    u32 server = 0; // ... kConnect's
    ULONGLONG since = 0;
    u32 other = 0; // the one in hand, of another version: selected in the window, whose own CONNECT says whether it can be joined
                   // (the game takes no pick of one; HD Edition's flplusplus does, to read about it, and keeps CONNECT off)
    std::wstring foot;
    ULONGLONG footAt = 0;
} s;

std::wstring Word(u32 ids) { return text::Ids(ids); }
// A control's words on one line; `last`: its last paragraph alone
std::wstring Line(u32 ctl, bool last = false)
{
    std::vector<inforules::Para> paras;
    std::wstring out;
    if (ctl && infobody::ReadText(ctl, paras))
        for (const inforules::Para& p : paras)
            if (!p.Empty())
                out = last || out.empty() ? p.Text() : out + L" " + p.Text();
    return out;
}
std::wstring VersionWord(const mpservers::Server& v)
{
    return std::to_wstring(v.version >> 24) + L"." + std::to_wstring(v.version >> 16 & 0xFF) + (v.ours ? L"" : L" OTHER");
}
std::wstring PingWord(int ping) { return ping == -1 ? L"-" : ping < 0 ? L"????" : std::to_wstring(ping); }
u32 IdOf(const std::string& row) { return static_cast<u32>(strtoul(row.c_str(), nullptr, 10)); }

Row RowOf(const mpservers::Server& v)
{
    const int tone = v.ours ? h2::kToneWord : h2::kToneQuiet;
    const auto yes = [&](bool on) { return h2::WinText{Upper(Word(on ? kYes : kNo)), tone}; };
    Row r;
    r.id = std::to_string(v.id), r.word = v.name;
    r.cells = {{v.address, tone},
               yes(v.visited),
               {PingWord(v.ping), tone},
               {std::to_wstring(v.players) + L"/" + std::to_wstring(v.most), tone},
               {VersionWord(v), v.ours ? h2::kToneWord : h2::kToneBad},
               yes(v.lan),
               {std::wstring(v.locked ? L"LOCKED" : L"") + (v.locked && v.pvp ? L"  " : L"") + (v.pvp ? L"PVP" : L""), tone}};
    return r;
}
h2::WinCard CardOf(const mpservers::Server& v, bool joins)
{
    h2::WinCard c;
    c.name.s = v.name;
    c.paras = h2::PlainParas(v.about);
    const auto also = [&](const std::wstring& said, int tone) { c.paras.push_back({{said, tone}, false}); };
    if (!v.ours)
        also(joins ? L"Runs another version of the game." : L"Runs another version of the game: no way to join.", joins ? h2::kToneFair : h2::kToneBad);
    if (v.closed)
        also(Word(kNoAccounts), h2::kToneFair);
    if (v.locked)
        also(Word(kPassword), h2::kToneFair);
    return c;
}

Got Read(u32 root, const Hand& hand, Menu& m)
{
    mpsession::ServerModel w;
    mpservers::List l;
    if (!mpsession::ReadServer(w, root) || !mpservers::Read(l, root))
        return Got::No;
    if (w.state.leaving || s.action == mpsessionrules::kBack) // (out of sight at once)
        return Got::Nothing;
    if (const ULONGLONG now = flclock::WallMs64(); s.root != root || now - s.footAt >= kSaidMs)
    {
        u32 sub = 0;
        (void)winplates::R32(root + kSubTitle, sub);
        s.root = root, s.footAt = now;
        const std::wstring games = Line(sub, true), status = Line(mpservers::StatusControl(root));
        s.foot = games + (games.empty() || status.empty() ? L"" : L".  ") + status;
    }
    m.list = true, m.title = L"SELECT A SERVER", m.note = L"FREELANCER";
    const int n = static_cast<int>(l.servers.size());
    m.empty = l.held ? L"NO SERVER PASSES THE FILTER" : L"NO SERVERS FOUND";
    m.said = {s.foot, h2::kToneQuiet};
    m.saidNote = {std::to_wstring(n) + (n != l.held ? L" OF " + std::to_wstring(l.held) : L"") + (l.held == 1 ? L" SERVER" : L" SERVERS"), h2::kToneQuiet};
    for (int c = 0; c < mpservers::kColumns; ++c)
        m.cols.push_back({std::to_string(c), Upper(Word(kHeads[c])), kChars[c], c != l.column ? 0 : l.up ? 1 : -1});
    const std::string in = hand.id.empty() && l.picked ? std::to_string(l.pick) : hand.id;
    const mpservers::Server* at = n ? &l.servers.front() : nullptr;
    for (const mpservers::Server& v : l.servers)
    {
        m.rows.push_back(RowOf(v));
        if (m.rows.back().id == in)
            at = &v;
    }
    if (hand.id.empty() && at)
        HandTo(std::to_string(at->id));
    constexpr int kButton = mpsessionrules::kConnectButton;
    const bool joins = at && (at->ours || (l.picked && l.pick == at->id && w.state.shown[kButton] && w.state.enabled[kButton]));
    s.other = at && !at->ours ? at->id : 0;
    if (at)
        m.card = CardOf(*at, joins), m.carded = true;
    if (hand.head >= 0)
        m.acts.push_back({h2menufill::kActSort, L"SORT", h2menufill::kA});
    else if (joins)
        m.acts.push_back({"connect", L"CONNECT", h2menufill::kA});
    m.acts.push_back({"filter", L"FILTER", h2menufill::kX, 'F', L"F"}); // (X filters, Y the whole list's step: the one standard, OW 2439)
    m.acts.push_back({"refresh", L"REFRESH", h2menufill::kY, VK_F5, L"F5"});
    m.acts.push_back({"back", L"BACK", h2menufill::kB});
    return Got::Yes;
}

// ---- the filter
void FilterItems(std::vector<optfill::Item>& items, std::wstring& said)
{
    mpservers::Filter f;
    mpservers::List l;
    if (!mpservers::ReadFilter(f, s.root) || !mpservers::Read(l, s.root))
        return;
    optfill::Item i = Setting("ping", L"HIDE SLOWER THAN", f.ping ? std::to_wstring(f.most) + L" MS" : L"OFF", L"Servers with a longer ping stay off the list.");
    AlsoHas(i, L"OFF");
    for (const int p : kPings)
        AlsoHas(i, std::to_wstring(p));
    items.push_back(i);
    const auto hide = [&](const char* id, const wchar_t* name, bool on, const wchar_t* help) {
        items.push_back(Setting(id, name, on ? L"ENABLED" : L"DISABLED", help, on ? h2::kSetOn : h2::kSetOff)); // (a switch's words, O8)
    };
    hide("unvisited", L"HIDE NEVER VISITED", f.unvisited, L"Only servers you have played on stay on the list.");
    hide("version", L"HIDE OTHER VERSIONS", f.version, L"Only servers that run your version of the game stay on the list.");
    hide("locked", L"HIDE LOCKED", f.locked, L"Servers that ask for a password stay off the list.");
    hide("internet", L"HIDE INTERNET", f.internet, L"Only servers on your own network stay on the list.");
    said = std::to_wstring(l.servers.size()) + L" of " + std::to_wstring(l.held) + (l.held == 1 ? L" server" : L" servers") + L" on the list.";
}
void FilterChange(const std::string& id, int dir)
{
    mpservers::Filter f;
    if (!mpservers::ReadFilter(f, s.root))
        return;
    if (id == "ping")
    {
        constexpr int kCount = static_cast<int>(sizeof(kPings) / sizeof(kPings[0]));
        int at = 0; // (0: off; a number between two of them - the game's own box takes any - goes on from the lower one)
        for (int i = 0; f.ping && i < kCount; ++i)
            at = f.most >= kPings[i] ? i + 1 : at;
        at = (at + (dir < 0 ? -1 : 1) + kCount + 1) % (kCount + 1);
        f.ping = at > 0, f.most = at > 0 ? kPings[at - 1] : f.most;
    }
    bool* const on = id == "unvisited" ? &f.unvisited : id == "version" ? &f.version : id == "locked" ? &f.locked : id == "internet" ? &f.internet : nullptr;
    if (on)
        *on = !*on;
    (void)mpservers::SetFilter(f, s.root);
}

// Told to the window as it can take it (Step)
bool Tell(int action, u32 server = 0)
{
    s.action = action, s.server = server, s.since = flclock::WallMs64();
    return true;
}
bool Do(u32 root, const char* act, const Row* row)
{
    const std::string a = act;
    if (a == h2menufill::kActSort)
        return row && mpservers::Sort(root, row->code);
    if (a == "filter")
        return OpenSmall({L"FILTER", L"SELECT A SERVER", FilterItems, FilterChange, ""}), true;
    if (a == "connect")
        return row && Tell(mpsessionrules::kConnect, IdOf(row->id));
    return Tell(a == "back" ? mpsessionrules::kBack : mpsessionrules::kRefresh);
}
void Step(u32 root, float)
{
    if (!s.action)
        return s.other ? void(mpservers::Pick(root, s.other)) : void();
    const char* why = "that server is not selected";
    const bool ready = s.action != mpsessionrules::kConnect || mpservers::Pick(root, s.server);
    const bool ok = ready && mpsession::PressServer(s.action, 0, &why);
    if (!ok && flclock::WallMs64() - s.since < kWaitsMs)
        return;
    Log("hud2 menus: server list: %s %s%s", mpsessionrules::ActionName(s.action), ok ? "told to the game" : "not taken: ", ok ? "" : why);
    events::Push("menus servers %s %s", mpsessionrules::ActionName(s.action), ok ? "ok" : "failed");
    if (ok && s.action == mpsessionrules::kBack)
        HandBack();
    s.action = 0;
}
void Gone() { s = State(); }
} // namespace

const Kind kServers = {"servers", &exe::VtServerList, Read, Do, Step, Gone};
} // namespace h2menus
