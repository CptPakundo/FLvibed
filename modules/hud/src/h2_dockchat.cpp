// The CHAT page: the log, the line typed in, the channels and the players, one of them chosen for the line (h2_dockstate.h; what is
// drawn: h2_dockfill_chat.h; the log, the line and its recipient: core\game\screens\mpchat_screen.h; the players: h2_dockgroup.cpp). The line
// stays the game's: its keys, its length, its sending; the page shows it and opens it.
#include "h2_dockstate.h"

#include "hud2.h"

#include "game/gamekeys.h"
#include "game/fl.h"
#include "game/screens/mpchat_screen.h"
#include "game/screens/text_screen.h"

namespace h2dock
{
namespace
{
constexpr u32 kLogMs = 250;       // the log is looked at so often
constexpr int kPlayerRows = 16;   // the table's rows, however many there are: they come and go, the panel stands
constexpr int kAtEnd = 1 << 20;   // the log's line at its top: as far down as it goes (TextKept says how far that was)

std::wstring Bare(const std::wstring& s)
{
    const size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
    return a == std::wstring::npos ? std::wstring() : s.substr(a, b - a + 1);
}
// a line's pieces, each in the colour it was sent in; a sender's name that is a player's here in his own (RgbOf; white where nothing is known of him)
std::vector<h2::WinPiece> PiecesOf(const mpchat::LogLine& l, const std::vector<std::wstring>& names)
{
    std::vector<h2::WinPiece> o;
    const int name = static_cast<int>(mpchatrules::NameLength(l.text, names.data(), static_cast<int>(names.size())));
    for (size_t i = 0; name && i < names.size(); ++i)
        if (names[i].size() == static_cast<size_t>(name) && l.text.compare(0, names[i].size(), names[i]) == 0)
            if (const int rgb = RgbOf(g.mp.players[i]); o.empty())
                o.push_back({0, rgb ? rgb : 0xFFFFFF});
    const size_t own = o.size();
    for (const mpchat::LogLine::Piece& c : l.pieces)
    {
        const h2::WinPiece q{std::max(static_cast<int>(c.at), name), c.coloured ? static_cast<int>(c.rgb) : 0};
        if (o.size() > own && o.back().at == q.at)
            o.back() = q;
        else
            o.push_back(q);
    }
    return o;
}
// ... of `n` letters of it from `at` on, counted from there
std::vector<h2::WinPiece> PiecesIn(const std::vector<h2::WinPiece>& all, int at, int n)
{
    std::vector<h2::WinPiece> o;
    for (const h2::WinPiece& q : all)
        if (q.at <= at)
            o.assign(1, {0, q.rgb});
        else if (q.at < at + n)
            o.push_back({q.at - at, q.rgb});
    return o;
}
// the log as the card's words: a paragraph a line
void LogInto(h2::WinCard& k)
{
    static mpchat::LogModel log; // (large: its lines)
    const Words& w = *g.facts.words;
    if (!mpchat::ReadLog(log) || !log.read) // (a store that moved under the read: the lines read last stand)
        return;
    uint64_t stamp = static_cast<uint64_t>(log.count) + 1;
    std::vector<std::wstring> names;
    for (const mpgroup::Player& p : g.mp.players) // (a player come near, or into the group: his lines again)
        names.push_back(p.name), stamp = (stamp ^ std::hash<std::wstring>()(p.name) ^ static_cast<uint64_t>(RgbOf(p))) * 1099511628211ull;
    for (int i = 0; i < log.count; ++i)
        stamp = (stamp ^ std::hash<std::wstring>()(log.lines[i].text) ^ log.lines[i].stamp) * 1099511628211ull;
    if (stamp == g.chatStamp)
        return;
    g.chatStamp = stamp;
    k = h2::WinCard(), k.name = {w[kWMessages], h2::kToneWord};
    for (int i = 0; i < log.count; ++i)
    {
        const mpchat::LogLine& l = log.lines[i];
        const std::vector<h2::WinPiece> pieces = PiecesOf(l, names);
        for (size_t at = 0, end = 0; at < l.text.size(); at = end + 1) // (a radio line's speaker, then his words: a paragraph each)
        {
            end = std::min(l.text.find(L'\n', at), l.text.size());
            h2::WinPara p;
            p.text.s = Bare(l.text.substr(at, end - at));
            if (p.text.s.empty())
                continue;
            p.pieces = PiecesIn(pieces, static_cast<int>(l.text.find(p.text.s, at)), static_cast<int>(p.text.s.size()));
            k.paras.push_back(p);
        }
    }
    if (k.paras.empty())
        k.paras = {h2::WinPara{h2::WinText{w[kWNoMessages], h2::kToneQuiet}}};
}
// whom a line goes to, by colour: a channel's, a player's; 0 white
int RgbTo(u32 id)
{
    const mpgroup::Player* const p = mpchatrules::IsPlayer(id) ? PlayerOf(std::to_string(id)) : nullptr;
    return p ? RgbOf(*p) : id == mpchatrules::kGroup ? GroupInk() : id == mpchatrules::kSystem ? static_cast<int>(mpchat::SystemRgb()) : 0;
}
void Rows(InfoList& l)
{
    PlayersInto(l, true);
    g.facts.mp.players = static_cast<int>(l.rows.size());
    std::vector<h2::WinRow> channels;
    for (const u32 id : {mpchatrules::kSystem, mpchatrules::kGroup})
        if (id != mpchatrules::kGroup || g.mp.members) // (the group's only with one, as the game's window)
        {
            h2::WinRow r;
            r.id = std::to_string(id), r.name = {mpchat::NameOf(id), h2::kToneWord, RgbTo(id)}, r.cells.resize(3);
            channels.push_back(r);
        }
    l.rows.insert(l.rows.begin(), channels.begin(), channels.end());
}
int RowOf(const InfoList& l, const std::string& id)
{
    for (size_t i = 0; i < l.rows.size(); ++i)
        if (l.rows[i].id == id)
            return static_cast<int>(i);
    return -1;
}
// WHOM THE LINE GOES TO is the game's own recipient, and only an act of the player's changes it: the line opened on a row, a click on a row, Tab
// in the line. The hand that walks the list writes nothing, so a page looked through and left has changed nothing. While the line is shut it
// says TO the row in hand: the one an opening sends it to (not the player himself: the game's window takes no such row)
u32 InHand()
{
    const u32 id = static_cast<u32>(strtoul(g.mpRow[kChatPlayers].c_str(), nullptr, 10));
    return id != g.mp.own ? id : 0;
}
// the row in hand chosen; false: the game did not take it
bool Choose()
{
    const u32 id = InHand();
    if (!id || id == mpchat::Recipient())
        return true;
    const bool ok = mpchat::SetRecipient(id);
    Log("hud2 dock: CHAT: the line's recipient is %u%s", id, ok ? "" : ": NOT set");
    if (ok)
        g.chatTo = id;
    return ok;
}
// (the game's recipient moved - Tab, a channel gone -: the hand follows it)
void Recipient(InfoPage& p, u32 to, bool rows)
{
    const InfoList& l = p.lists[kChatPlayers];
    const int n = static_cast<int>(l.rows.size()), at = RowOf(l, std::to_string(to)), hand = RowOf(l, g.mpRow[kChatPlayers]);
    if (to != g.chatTo || rows)
    {
        const int row = to != g.chatTo && at >= 0 ? at : hand >= 0 ? hand : at >= 0 ? at : 0;
        g.chatTo = to, g.info.m.row = RowIn(row, n);
    }
    if (n)
        g.mpRow[kChatPlayers] = l.rows[static_cast<size_t>(g.info.m.row = RowIn(g.info.m.row, n))].id;
}
void LineInto(Facts& f, InfoList& l, const mpchat::LineModel& m, bool typing)
{
    const Words& w = *f.words;
    f.mp.typing = typing;
    f.mp.board = f.mp.typing && views::device.OskOpen && views::device.OskOpen();
    f.mp.toKey.glyph.SetNone(), f.mp.toKey.key.Set(gamekeys::Word(-1, VK_TAB));
    h2::WinRow r;
    h2::WinCell c;
    const u32 to = !typing && InHand() ? InHand() : g.chatTo;
    r.id = "line", r.name.s = w[kWTo], r.sub = {str::Upper(mpchat::NameOf(to)), h2::kToneWord, RgbTo(to)};
    c.kind = h2::kCellField, c.text.s = f.mp.typing ? m.text : std::wstring(), c.caret = f.mp.typing ? m.caret : -1, c.most = f.mp.typing ? static_cast<float>(m.maxChars) : 0;
    r.cells = {c}, l.rows = {r};
}
} // namespace

void OpenChat()
{
    OpenPlayers(kChatPlayers);
    g.info.m.text = kAtEnd, g.chatStamp = 0, g.chatDue = 0, g.chatTo = 0;
    Untried(g.mpUntried, "the GROUP and CHAT pages (their presses go out by the game's own calls)", "OW 2030");
    Log("hud2 dock: the CHAT page is open");
}
MendAsk ChatStepOf(const Ins& in, float dt)
{
    g.info.m.text = TextKept(g.info.m.text);
    const MendAsk a = ChatStep(g.info, g.mpSort, g.facts, g.windows, in, dt);
    if (h2game::Box b; !h2game::WindowBox(h2::kPartTrack, 0, g.info.m.text + 1, b)) // (its last line stands: it goes on with the ones to come)
        g.info.m.text = kAtEnd;
    return a;
}
bool ChatRead(const MendAsk& a)
{
    Facts& f = g.facts;
    InfoPage& p = f.info;
    const u32 now = flclock::WallMs();
    ReadPlace(f, kChat);
    f.server = true;
    MpRows(p);
    const char* why = "";
    if (a.mp == kMpSend && !textscreen::Press(textrules::kEnter, 0, &why))
        Log("hud2 dock: CHAT: the line was not sent (%s)", why);
    if (a.mp == kMpNext)
        mpchat::CycleRecipient(mpchatrules::kNextRecipient, &why);
    else if (a.mp == kMpPick)
        Choose();
    else if (a.mp == kMpType) // (never open to another than the one it names)
        Log("hud2 dock: CHAT: the line %s", Choose() && mpchat::OpenLine() ? "opened" : "did not open");
    else if (a.mp == kMpDrop)
        fl::TapKey(VK_ESCAPE); // (the game's own way out of it: its line has the keys)
    else if (a.mp && a.mp != kMpSend)
        MpPress(a.mp, g.mpRow[kChatPlayers]);
    mpgroup::Frame(false);
    const bool first = !p.lists[kChatPlayers].stands, rows = PlayersRead(now) || first;
    if (rows)
        Rows(p.lists[kChatPlayers]);
    mpchat::LineModel line;
    const bool typing = mpchat::ReadLine(line) && line.state.shown;
    if (typing && !f.mp.typing && !first) // (opened by the game's own key: to the one it named, too)
        Choose();
    Recipient(p, mpchat::Recipient(), rows);
    LineInto(f, p.lists[kChatLine], line, typing);
    if (first || static_cast<int>(now - g.chatDue) >= 0)
        g.chatDue = now + kLogMs, LogInto(p.card);
    if (first)
        p.lists[kChatPlayers].stands = p.lists[kChatLine].stands = true, p.lists[kChatPlayers].most = kPlayerRows;
    ListsRead();
    p.order = {kChatPlayers};
    f.mp.acts.clear();
    if (!f.mp.typing)
    {
        f.mp.acts.push_back({"type", kInTrade, kMpType, kWTypeLine});
        if (const mpgroup::Player* const q = PlayerOf(g.mpRow[kChatPlayers]))
            PlayerActs(*q, kInGo, kInTake, false); // (Y invites, A types here; X asks to trade, as in GROUP: OW 2439)
    }
    return true;
}
void ChatSaid(std::string& s)
{
    GroupSaid(s);
    s += " to=" + std::to_string(mpchat::Recipient()) + " inHand=" + std::to_string(InHand()) + " typing=" + std::to_string(g.facts.mp.typing ? 1 : 0) + " first=" + std::to_string(g.facts.textFirst);
}
bool Types() { return g.page == kChat && g.stands && g.drawn; }
} // namespace h2dock
