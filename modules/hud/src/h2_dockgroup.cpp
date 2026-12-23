// The GROUP page: the player's group, what waits for his answer, everyone on the server, and what may be asked of them; and what the CHAT page
// shares with it (h2_dockstate.h; what is drawn: h2_dockfill_group.h; the game's stores and calls: core\game\mpgroup.h).
#include "h2_dockstate.h"

#include "h2/h2_kinds.h" // Dist
#include "h2_pics.h"
#include "h2_playerink.h"
#include "h2_reads.h" // (the game's colours)
#include "game/nntabs.h"
#include "game/screens/mpchat_screen.h"

namespace h2dock
{
namespace
{
constexpr u32 kAgainMs = 500;      // the sensors (and the stores, changed or not) are read again so often
constexpr u32 kAnswerMs = 8000;    // the game's line for a press is waited for so long
constexpr u32 kHearMs = 200;       // ... the chat looked at so often meanwhile
constexpr int kGroupMost = 7, kRequestRows = 3, kPlayerRows = 14; // (the server's most beside oneself; what waits goes on by a scroll, the players too)

std::string RequestId(const mpgroup::Request& r) { return std::to_string(r.from) + (r.Trade() ? " trade " + std::to_string(r.ship) : " invitation"); }
const mpgroup::Request* RequestOf(const std::string& row)
{
    for (const mpgroup::Request& r : g.mp.requests)
        if (RequestId(r) == row)
            return &r;
    return nullptr;
}
h2::WinCell Cell(const std::wstring& s, int tone = h2::kToneWord) { return h2::WinCell{h2::kCellWord, {s, tone}}; }
std::wstring GroupWord(const mpgroup::Player& p) { return p.group ? std::to_wstring(p.group) : (*g.facts.words)[kWNone]; }
// The chat's last line that says what came of a group order or a trade request: one in the style of the game's own notices (0x463630 and
// 0x4E2CC0 write them, 0x3EA8), but none that says who came, went or changed sides
std::wstring LastSaid()
{
    constexpr u32 kNotice = 0x3EA8;
    static mpchat::LogModel log; // (large: its lines)
    if (!mpchat::ReadLog(log) || !log.read)
        return L"";
    static const std::wstring others[] = {text::Ids(0x60052), text::Ids(0x60053), text::Ids(0x6004F), text::Ids(0x60050)};
    for (int i = log.count - 1; i >= 0; --i)
    {
        const std::wstring& s = log.lines[i].text;
        bool is = log.lines[i].style == kNotice;
        for (const std::wstring& o : others)
            is = is && (o.empty() || s.compare(0, o.size(), o) != 0);
        if (is)
            return std::to_wstring(log.count) + L" " + std::to_wstring(log.lines[i].stamp) + L" " + s;
    }
    return L"";
}
void Tell(const std::wstring& s, const std::string& row) { g.mpSaid = s, g.mpSaidOf = row; }
void AskLeave()
{
    const Words& w = *g.facts.words;
    h2ask::Own q;
    q.id = kLeaveAsk, q.title = w[kWLeaveAsk], q.risk = false;
    q.answers = {{w[kWLeaveGroup], [] { g.mpLeave = true; }}, {w[kWCancel], {}}};
    q.first = q.esc = 1;
    Log("hud2 dock: LEAVE GROUP: %s", h2ask::Ask(std::move(q)) ? "asked" : "no question box can stand now, nothing sent");
}
void GroupCard(Facts& f)
{
    const Words& w = *f.words;
    h2::WinCard& k = f.info.card;
    const std::string& row = g.mpRow[f.info.hand];
    k = h2::WinCard(), f.mp.acts.clear();
    const mpgroup::Request* const r = f.info.hand == kGroupRequests ? RequestOf(row) : nullptr;
    const mpgroup::Player* const p = r ? PlayerOf(std::to_string(r->from)) : PlayerOf(row);
    if (r)
    {
        if (p)
            PlayerCard(*p, k);
        k.name = {r->name, h2::kToneWord, p ? RgbOf(*p) : 0}, k.kind = {w[r->Trade() ? kWTradeRequest : kWGroupInvite], h2::kToneWord, r->Trade() ? 0 : GroupInk()};
        f.mp.acts = {{"decline", kInTake, kMpDecline, kWDecline}};
        if (mpgroup::AcceptBar(*r) == mpgroup::kBarNone)
            f.mp.acts.insert(f.mp.acts.begin(), {"accept", kInTrade, kMpAccept, kWAcceptIt, true});
    }
    else if (p)
        PlayerCard(*p, k), PlayerActs(*p, kInTrade, kInTake, true);
    if (g.mp.members)
        f.mp.acts.push_back({"leave", kInGo, kMpLeave, kWLeaveGroup});
    if (const std::wstring s = MpAnswer(); !s.empty() && g.mpSaidOf == row)
        k.said = {s, h2::kToneFair};
}
void Rows(InfoPage& p)
{
    InfoList &mates = p.lists[kGroupMembers], &waits = p.lists[kGroupRequests];
    mates.rows.clear(), waits.rows.clear();
    for (const mpgroup::Player& q : g.mp.players)
        if (q.mate)
        {
            h2::WinRow r;
            r.id = std::to_string(q.id), r.name = {q.name, h2::kToneWord, RgbOf(q)}, r.cells = {Cell(std::to_wstring(q.rank)), Cell(q.system)};
            mates.rows.push_back(r);
        }
    for (const mpgroup::Request& q : g.mp.requests)
    {
        h2::WinRow r;
        const int bar = mpgroup::AcceptBar(q); // (why ACCEPT is not offered)
        const mpgroup::Player* const who = PlayerOf(std::to_string(q.from));
        r.id = RequestId(q), r.pic = h2pics::File(h2::RequestPicture(q.Trade())), r.name = {q.name,h2::kToneWord, who ? RgbOf(*who) : 0};
        r.sub = {(*g.facts.words)[q.Trade() ? kWTradeRequest : kWGroupInvite], h2::kToneWord, q.Trade() ? 0 : GroupInk()};
        if (bar)
            r.sub.s += L" \u00B7 " + (*g.facts.words)[bar == mpgroup::kBarSpace ? kWOpenSpace : kWOutOfRange];
        waits.rows.push_back(r);
    }
    PlayersInto(p.lists[kGroupPlayers], false);
}
// what was in hand stays in hand wherever it stands now; a list that has none left hands on to the first that has
void Keep(InfoPage& p, const int* order, int n)
{
    for (int i = 0; i < kInfoLists; ++i)
        for (size_t r = 0; r < p.lists[i].rows.size(); ++r)
            if (p.lists[i].rows[r].id == g.mpRow[i])
                (i == g.info.list ? g.info.m.row : g.info.row[i]) = static_cast<int>(r);
    for (int i = 0; i < n && p.lists[g.info.list].rows.empty(); ++i)
        if (!p.lists[order[i]].rows.empty())
            g.info.row[g.info.list] = g.info.m.row, g.info.list = order[i], g.info.m.row = g.info.row[order[i]];
}
} // namespace

// ---- what CHAT shares
int RgbOf(const mpgroup::Player& p) { return h2::PlayerRgb(hud2::g_coreModel.travel.colours, p); }
int GroupInk() { return h2::GroupRgb(hud2::g_coreModel.travel.colours); }
const mpgroup::Player* PlayerOf(const std::string& row)
{
    for (const mpgroup::Player& p : g.mp.players)
        if (std::to_string(p.id) == row)
            return &p;
    return nullptr;
}
void OpenPlayers(int hand)
{
    g.info = InfoHand(), g.info.list = hand, g.info.m.was = ~0u; // (a key held as the page opens presses nothing until it is let go)
    mpgroup::ForgetTrade();
    g.mpDue = 0, g.mpLeave = false, g.mpAskedAt = 0, g.mpSaid.clear(), g.mpSaidOf.clear();
    for (std::string& s : g.mpRow)
        s.clear();
}
// (asked before the rows are read again - the step may just have moved the hand - and after)
void MpRows(const InfoPage& p)
{
    for (int i = 0; i < kInfoLists; ++i)
        if (const int r = i == g.info.list ? g.info.m.row : g.info.row[i]; r >= 0 && r < static_cast<int>(p.lists[i].rows.size()))
            g.mpRow[i] = p.lists[i].rows[static_cast<size_t>(r)].id;
}
bool PlayersRead(u32 now)
{
    const u32 generation = mpgroup::Generation();
    const bool due = !g.mpDue || static_cast<int>(now - g.mpDue) >= 0, sort = g.mpSort.by != g.mpSorted.by || g.mpSort.up[g.mpSort.by] != g.mpSorted.up[g.mpSort.by];
    g.facts.mp.by = g.mpSort.by, g.facts.mp.up = g.mpSort.up[g.mpSort.by];
    if (!due && !sort && generation == g.mpGeneration)
        return false;
    g.mpDue = (now + kAgainMs) | 1, g.mpGeneration = generation, g.mpSorted = g.mpSort;
    mpgroup::Model m;
    if (mpgroup::Read(m)) // (one that did not read whole: what was read last stays, read again at once)
        g.mp = std::move(m);
    else
        Log("hud2 dock: the players: %s", m.why), g.mpDue = now | 1;
    mpgroup::Order(g.mp.players, g.mpSort.by, g.mpSort.up[g.mpSort.by]);
    mpgroup::ReadShips(g.mp);
    return true;
}
void PlayersInto(InfoList& l, bool all)
{
    const Words& w = *g.facts.words;
    l.rows.clear();
    for (const mpgroup::Player& q : g.mp.players)
    {
        if (!all && (q.own || q.mate))
            continue;
        h2::WinRow r;
        r.id = std::to_string(q.id), r.name = {q.name, h2::kToneWord, RgbOf(q)};
        r.cells = {Cell(GroupWord(q), q.group ? h2::kToneWord : h2::kToneQuiet), Cell(std::to_wstring(q.rank)), Cell(q.system)};
        if (q.mate || (q.own && g.mp.members))
            r.cells[0].text.rgb = GroupInk();
        if (q.own) // (in his name's cell: a table's row has no line under it)
            r.name.s += L" \u00B7 " + w[kWYou];
        l.rows.push_back(r);
    }
}
void PlayerCard(const mpgroup::Player& p, h2::WinCard& k)
{
    const Words& w = *g.facts.words;
    const int group = p.mate || (p.own && g.mp.members) ? GroupInk() : 0;
    k.name = {p.name, h2::kToneWord, RgbOf(p)}, k.kind = {w[p.own ? kWYou : p.mate ? kWYourGroup : kWPlayer], h2::kToneQuiet, p.mate ? group : 0};
    k.stats = {{w[kWRank], {std::to_wstring(p.rank), h2::kToneWord}}, {w[kWGroup], {GroupWord(p), h2::kToneWord, group}}, {w[kWSystem], {p.system, h2::kToneWord}}};
    if (p.ship) // (in sensor range: out of it nothing says how he is or whose, and nothing is said)
    {
        if (!p.faction.empty())
            k.stats.push_back({w[kWFaction], {p.faction, h2::kToneWord, h2::StandRgb(hud2::g_coreModel.travel.colours, p.attitudeAsked, p.attitude)}});
        if (p.hull >= 0)
            k.stats.push_back({w[kWHull], HealthText(p.hull)});
        k.stats.push_back({w[kWDistance], {h2::Dist(p.distance), h2::kToneWord}});
    }
}
void PlayerActs(const mpgroup::Player& p, Input invite, Input trade, bool verb)
{
    if (!p.own && !p.mate)
        g.facts.mp.acts.push_back({"invite", invite, kMpInvite, kWInvite, verb});
    if (!p.own && p.ship && !mpgroup::TradeWaits())
        g.facts.mp.acts.push_back({"trade", trade, kMpTrade, kWAskTrade});
}
void MpPress(int what, const std::string& row)
{
    if (what == kMpLeave)
        return AskLeave();
    const mpgroup::Player* const p = PlayerOf(row);
    const mpgroup::Request* const r = RequestOf(row);
    g.mpLast = LastSaid();
    if (g.paused) // (a press goes out on a frame the world may take it)
        hostcalls::WorldCommand();
    const char* const no = what == kMpInvite ? mpgroup::Invite(p ? p->id : 0)
                           : what == kMpTrade ? mpgroup::AskTrade(p ? p->id : 0, p ? p->ship : 0)
                           : !r ? "the request is gone"
                           : what == kMpAccept ? mpgroup::Accept(*r)
                                               : mpgroup::Decline(*r);
    if (no)
        Log("hud2 dock: the press %d on [%s] not done: %s", what, row.c_str(), no);
    Tell(L"", row), g.mpAskedAt = no ? 0 : flclock::WallMs() | 1, g.mpHeardAt = flclock::WallMs(), g.mpDue = 0;
}
std::wstring MpAnswer()
{
    const u32 now = flclock::WallMs();
    if (g.mpAskedAt && static_cast<int>(now - g.mpHeardAt) >= 0)
    {
        g.mpHeardAt = (now + kHearMs) | 1;
        if (const std::wstring s = LastSaid(); s != g.mpLast && !s.empty())
        {
            const size_t at = s.find(L' ', s.find(L' ') + 1); // (its count and its stamp)
            g.mpSaid = s.substr(at + 1), g.mpAskedAt = 0;
            while (!g.mpSaid.empty() && (g.mpSaid.back() == L'\n' || g.mpSaid.back() == L' '))
                g.mpSaid.pop_back();
        }
        else if (now - g.mpAskedAt > kAnswerMs)
            g.mpAskedAt = 0;
    }
    return g.mpSaid;
}

// ---- GROUP
const char* GroupMissing() { return mpgroup::Missing(); }
void OpenGroup()
{
    OpenPlayers(kGroupRequests);
    Untried(g.mpUntried, "the GROUP and CHAT pages (their presses go out by the game's own calls)", "OW 2030");
    Log("hud2 dock: the GROUP page is open");
}
MendAsk GroupStepOf(const Ins& in, float dt)
{
    g.info.m.text = TextKept(g.info.m.text);
    return MpStep(g.info, g.mpSort, g.facts, g.windows, in, dt, "group", kGroupPlayers);
}
bool GroupRead(const MendAsk& a)
{
    Facts& f = g.facts;
    InfoPage& p = f.info;
    ReadPlace(f, kGroup);
    f.server = true;
    MpRows(p);
    const std::string pressed = g.mpRow[g.info.list];
    if (a.mp == kMpAccept)
        if (const mpgroup::Request* const r = RequestOf(pressed); r && r->Trade() && mpgroup::AcceptBar(*r) == mpgroup::kBarNone) // (the trade's own window comes: the game's closes its own here too)
            return MpPress(a.mp, pressed), Close("a trade request accepted: the trade comes"), false;
    if (a.mp)
        MpPress(a.mp, pressed);
    if (g.mpLeave)
        g.mpLeave = false, g.mpDue = 0, mpgroup::Leave();
    mpgroup::Frame(true);
    const bool first = !p.lists[kGroupPlayers].stands;
    if (PlayersRead(flclock::WallMs()) || first)
    {
        Rows(p);
        static constexpr int kTo[] = {kGroupRequests, kGroupMembers, kGroupPlayers};
        Keep(p, kTo, 3);
    }
    if (first)
        for (const auto& q : {std::pair<int, int>{kGroupMembers, kGroupMost}, {kGroupRequests, kRequestRows}, {kGroupPlayers, kPlayerRows}})
            p.lists[q.first].stands = true, p.lists[q.first].most = q.second;
    ListsRead();
    MpRows(p);
    GroupCard(f);
    return true;
}
void GroupSaid(std::string& s)
{
    InfoSaid(s);
    s += " acts=";
    for (const MpAct& k : g.facts.mp.acts)
        s += std::string(k.id) + ",";
    s += " sort=" + std::to_string(g.mpSort.by) + (g.mpSort.up[g.mpSort.by] ? "up" : "down") + " answer=[" + text::Utf8(g.mpSaid) + "] " + mpgroup::Status();
}
} // namespace h2dock
