// The players of a server and the player's group: mpgroup.h. Every offset is the game's own use of it (Freelancer-Decomp
// nn_group_control.cpp, chat_init.cpp, chat_control.cpp; docs\game\multiplayer.md "Players and the group").
#include "mpgroup.h"

#include "clock.h"
#include "flexe.h"
#include "log.h"
#include "safemem.h"
#include "text.h"
#include "game/baseinfo.h"
#include "game/coreframe.h"
#include "game/fl.h"
#include "game/flhash.h"
#include "game/hudinfo.h"
#include "game/iserver.h"
#include "game/nnwin.h"
#include "game/screens/mpchat_screen.h"
#include "game/space.h"
#include "game/space_internal.h"
#include "game/world_objects.h"

#include <sstream>
#include <utility>

namespace mpgroup
{
namespace
{
// a std::map / std::set of the game's compiler: +4 its head (head +4 the root), +8 the nil node, +0x10 its size; a node: +0 left, +8
// right, +0xC the key, +0x10 the value (as exe::VisitMap's)
constexpr u32 kMapHead = 0x04, kMapNil = 0x08, kMapSize = 0x10;
constexpr u32 kTableGeneration = 0x14, kTableInfo = 0x18; // the channel table's: every change counts; {group number, rank, system} by id
constexpr u32 kMembers = 0x340, kRequests = 0x358, kRequestCount = 0x35C; // the GROUP window's: the members' set, the requests' list (its sentinel)
constexpr u32 kNodeTime = 0x08, kNodeFrom = 0x0C, kNodeShip = 0x10;       // a request's node (+0 next, +4 before)
constexpr u32 kLeave = 0x490, kAccept = 0x494, kDecline = 0x498;          // ... its buttons
constexpr int kSetProperty = 0xA8 / 4;
constexpr u32 kPressed = 0x26;
constexpr u32 kShipGroup = 0x1B4; // a CShip's group number
constexpr size_t kMostNodes = 1024;
constexpr u32 kLifeMs = 20000;    // a request's (0x462B01)

bool g_scene = false;        // TEST ONLY: a made scene stands
u32 g_tradeShip = 0, g_tradeOf = 0, g_tradeAt = 0; // a trade asked for: the ship, its player, since when
bool g_tradeSaid = false;
u32 g_tradeFrame = 0; // ... the frame of the game's command for it

u32 R32(u32 a)
{
    u32 v = 0;
    return safemem::Read(a, &v, 4) ? v : 0;
}
u32 Table() { return exe::ChatChannels.ok() ? R32(static_cast<u32>(exe::ChatChannels.get())) : 0; }
u32 Control()
{
    const u32 c = exe::GroupControl.ok() && exe::VtGroupControl.ok() ? R32(static_cast<u32>(exe::GroupControl.get())) : 0;
    return c && exe::VtGroupControl.is(R32(c)) ? c : 0;
}
u32 Own() { return exe::OwnClientId.ok() ? R32(static_cast<u32>(exe::OwnClientId.get())) & 0xFFFF : 0; }

// the nodes of the map at `map`; false: it did not walk whole (its size is another, a node that does not read)
bool Walk(u32 map, std::vector<u32>& nodes)
{
    nodes.clear();
    const u32 head = R32(map + kMapHead), nil = R32(map + kMapNil), size = R32(map + kMapSize);
    if (!head || !nil || size > kMostNodes)
        return false;
    std::vector<u32> todo{R32(head + 4)};
    while (!todo.empty() && nodes.size() <= kMostNodes)
    {
        const u32 n = todo.back();
        todo.pop_back();
        if (!n || n == nil || n == head)
            continue;
        nodes.push_back(n);
        todo.push_back(R32(n)), todo.push_back(R32(n + 8));
    }
    return nodes.size() == size;
}
// TEST ONLY: alone the Neural Net's box has no GROUP button (NN_MainButton::Create), whose light the hidden window sets with every request: in a
// made scene it is told it stands while it is called, and between the calls that it has no players' table, so its own frame calls nothing
struct SceneCall
{
    static constexpr u32 kFlags = 0x6C, kTable = 0x32C;
    const u32 control;
    explicit SceneCall(u32 c) : control(g_scene ? c : 0) { Set(2, Table()); }
    ~SceneCall() { Set(0, 0); }
    void Set(u8 stands, u32 table)
    {
        if (control)
            safemem::Write(control + kFlags, static_cast<u8>((R32(control + kFlags) & 0xFD) | stands)), safemem::WriteAs<u32>(control + kTable, table);
    }
};
int Caught(const char* what, const EXCEPTION_POINTERS* p)
{
    const EXCEPTION_RECORD& r = *p->ExceptionRecord;
    if (r.ExceptionCode != EXCEPTION_ACCESS_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;
    Log("FATAL: group: a bad access in %s: at %p, of %p", what, r.ExceptionAddress, reinterpret_cast<void*>(r.NumberParameters > 1 ? r.ExceptionInformation[1] : 0));
    return EXCEPTION_EXECUTE_HANDLER;
}
// the hidden window's own button pressed, as its click sends it: its handler does the rest
bool Press(u32 control, u32 button)
{
    __try
    {
        reinterpret_cast<u32(__thiscall*)(u32, u32, u32, u32)>((*reinterpret_cast<void***>(control))[kSetProperty])(control, kPressed, button, 0);
        return true;
    }
    __except (Caught("a press of the GROUP window's", GetExceptionInformation()))
    {
        return false;
    }
}
bool Refresh(u32 control)
{
    __try
    {
        hk::Call<void(__thiscall*)(u32)>(exe::GroupRefresh, control);
        return true;
    }
    __except (Caught("the GROUP window's refresh", GetExceptionInformation()))
    {
        return false;
    }
}
bool Order(u32 order, u32 player)
{
    __try
    {
        hk::Call<void(__cdecl*)(u32, u32)>(exe::GroupOrder, order, player & 0xFFFF);
        return true;
    }
    __except (Caught("a group order", GetExceptionInformation()))
    {
        return false;
    }
}
Request RequestAt(u32 node)
{
    Request r;
    r.from = R32(node + kNodeFrom) & 0xFFFF, r.ship = R32(node + kNodeShip), r.name = r.from ? mpchat::NameOf(r.from) : std::wstring();
    return r;
}
// the node of `r` in the window's list, 0 gone
u32 NodeOf(u32 control, const Request& r)
{
    const u32 head = R32(control + kRequests);
    size_t i = 0;
    for (u32 n = head ? R32(head) : 0; n && n != head && i < kMostNodes; n = R32(n), ++i)
        if (R32(n + kNodeShip) == r.ship && (R32(n + kNodeFrom) & 0xFFFF) == r.from)
            return n;
    return 0;
}
// (the window's buttons act on its list's front: the request in hand goes there, the others in their order behind it)
bool ToFront(u32 control, u32 node)
{
    const u32 head = R32(control + kRequests), first = R32(head);
    if (first == node)
        return true;
    const u32 next = R32(node), before = R32(node + 4);
    return safemem::WriteAs<u32>(before, next) && safemem::WriteAs<u32>(next + 4, before) && safemem::WriteAs<u32>(node, first) && safemem::WriteAs<u32>(node + 4, head) &&
           safemem::WriteAs<u32>(first + 4, node) && safemem::WriteAs<u32>(head, node);
}
const char* Answer(const Request& r, u32 button, const char* what)
{
    const u32 control = Control();
    const u32 node = control ? NodeOf(control, r) : 0;
    if (!node)
        return "the request is gone";
    const SceneCall scene(control);
    if (!ToFront(control, node) || !Refresh(control))
        return "the request did not read";
    Log("group: %s on the %s of player %u", what, r.Trade() ? "trade request" : "invitation", r.from);
    return Press(control, R32(control + button)) ? nullptr : "the window's press faulted";
}
bool AskedNow() { return exe::TradeAskPending.ok() && (R32(static_cast<u32>(exe::TradeAskPending.get())) & 0xFF) != 0; }
void AskServer(u32 player)
{
    const u32 server = exe::ServerIface.ok() ? R32(static_cast<u32>(exe::ServerIface.get())) : 0, fn = server ? R32(R32(server) + iserver::kRequestTrade) : 0;
    __try
    {
        if (fn)
            reinterpret_cast<void(__thiscall*)(u32, u32, u32)>(fn)(server, R32(static_cast<u32>(exe::OwnClientId.get())), player), safemem::Write(exe::TradeAskPending.get(), u8{1});
    }
    __except (Caught("a trade request", GetExceptionInformation()))
    {
    }
}
} // namespace

const char* Missing()
{
    for (hk::Sym* s : {&exe::ChatChannels, &exe::GroupControl, &exe::VtGroupControl, &exe::GroupRefresh, &exe::GroupOrder, &exe::OwnClientId, &exe::ServerIface, &exe::TradeAskPending})
        if (!s->ok())
            return "a symbol of the players or the group is missing";
    return nullptr;
}
bool Online() { return space::Multiplayer() || g_scene; }

bool Read(Model& m)
{
    m = Model();
    const u32 table = Table(), control = Control();
    m.own = Own();
    std::vector<u32> names, infos, members;
    if (!table || !control)
        m.why = "the chat's table or the GROUP window is not built";
    else if (!Walk(table, names) || !Walk(table + kTableInfo, infos) || !Walk(control + kMembers, members))
        m.why = "the players did not read whole";
    if (*m.why)
        return false;
    std::vector<u32> mates;
    for (const u32 n : members)
        mates.push_back(R32(n + 0xC) & 0xFFFF);
    m.members = static_cast<int>(mates.size());
    for (const u32 n : names)
    {
        const u32 id = R32(n + 0xC);
        if (!mpchatrules::IsPlayer(id))
            continue;
        Player p;
        p.id = id, p.name = mpchat::NameOf(id), p.own = id == m.own, p.mate = !p.own && std::find(mates.begin(), mates.end(), id) != mates.end();
        for (const u32 i : infos)
            if (R32(i + 0xC) == id)
                p.group = static_cast<int>(R32(i + 0x10)), p.rank = static_cast<int>(R32(i + 0x14)), p.systemId = R32(i + 0x18), p.system = hudinfo::SystemNameOf(p.systemId);
        m.players.push_back(p);
    }
    const u32 head = R32(control + kRequests), count = R32(control + kRequestCount);
    for (u32 n = head ? R32(head) : 0; n && n != head && m.requests.size() < kMostNodes; n = R32(n))
        m.requests.push_back(RequestAt(n));
    m.read = m.requests.size() == count;
    m.why = m.read ? "" : "the requests did not read whole";
    return m.read;
}
u32 Generation()
{
    const u32 table = Table(), control = Control();
    u32 g = R32(table + kTableGeneration) * 31 + (control ? R32(control + kMembers + kMapSize) : 0), i = 0;
    const u32 head = control ? R32(control + kRequests) : 0;
    for (u32 n = head ? R32(head) : 0; n && n != head && i < 64; n = R32(n), ++i)
        g = g * 31 + R32(n + kNodeFrom) + R32(n + kNodeShip) * 7;
    return g * 31 + i;
}
bool Waiting()
{
    const u32 control = Online() ? Control() : 0;
    return control && R32(control + kRequestCount) != 0;
}
std::vector<Request> Open(size_t most)
{
    std::vector<Request> l;
    if (!Waiting())
        return l;
    const u32 head = R32(Control() + kRequests), now = flclock::CrtStampMs();
    size_t i = 0;
    for (u32 n = head ? R32(head + 4) : 0; n && n != head && l.size() < most && i < kMostNodes; n = R32(n + 4), ++i)
    {
        const u32 age = now ? now - R32(n + kNodeTime) : 0; // (no clock: the window's own list says when it goes)
        if (age >= kLifeMs)
            continue;
        l.push_back(RequestAt(n)), l.back().left = static_cast<float>(kLifeMs - age) / 1000;
    }
    return l;
}
bool ReadShips(Model& m)
{
    const std::vector<space::Contact> near = space::Contacts();
    bool other = false;
    for (Player& p : m.players)
    {
        const Player was = p;
        p.ship = 0, p.hull = -1, p.distance = 0, p.attitude = 0, p.attitudeAsked = false, p.faction.clear();
        for (const space::Contact& c : near)
            if (c.ship && c.player && (c.player & 0xFFFF) == p.id)
                p.ship = c.id, p.hull = c.health, p.distance = c.distance, p.attitude = c.attitude, p.attitudeAsked = c.attitudeAsked;
        if (p.ship)
            p.faction = hudinfo::FactionName(p.ship);
        other = other || p.ship != was.ship || p.hull != was.hull || p.distance != was.distance || p.attitude != was.attitude || p.attitudeAsked != was.attitudeAsked || p.faction != was.faction;
    }
    return other;
}
Player Known(u32 id, u32 ship)
{
    Player p;
    p.id = id, p.ship = ship;
    if (!ship && id)
        for (const space::Contact& c : space::Contacts())
            if (c.ship && c.player && (c.player & 0xFFFF) == id)
                p.ship = c.id;
    if (p.ship)
        p.mate = ShipInGroup(p.ship), p.attitudeAsked = space::AttitudeToPlayer(p.ship, p.attitude);
    return p;
}

const char* Invite(u32 player)
{
    if (!player || Missing())
        return "nobody to invite";
    Log("group: player %u invited", player);
    return Order(0, player) ? nullptr : "the order faulted";
}
int AcceptBar(const Request& r)
{
    if (!r.Trade())
        return kBarNone;
    const space::Api& a = space::GetApi();
    const auto there = [&](u32 id) {
        void* const o = id ? space::ClientFind(a, id, true) : nullptr;
        space::ClientRelease(a, o);
        return o != nullptr;
    };
    return baseinfo::Docked() || !there(space::PlayerShipId()) ? kBarSpace : !there(r.ship) ? kBarRange : kBarNone;
}
const char* Accept(const Request& r)
{
    const int bar = AcceptBar(r);
    return bar == kBarSpace ? "a trade needs open space" : bar == kBarRange ? "his ship is not in range" : Answer(r, kAccept, "ACCEPT");
}
const char* Decline(const Request& r) { return Answer(r, kDecline, "DECLINE"); }
const char* Leave()
{
    const u32 control = Control();
    if (!control || !R32(control + kMembers + kMapSize))
        return "no group to leave";
    Log("group: LEAVE");
    const SceneCall scene(control);
    return Press(control, R32(control + kLeave)) ? nullptr : "the window's press faulted";
}
bool TradeWaits() { return AskedNow() || g_tradeShip; }
const char* AskTrade(u32 player, u32 ship)
{
    if (!player || !ship || Missing())
        return "his ship is not in range";
    if (TradeWaits())
        return "a trade request waits for its answer";
    if (!space::SetTarget(ship))
        return "his ship cannot be the target";
    g_tradeShip = ship, g_tradeOf = player, g_tradeAt = flclock::WallMs() | 1, g_tradeSaid = false;
    return nullptr;
}
void ForgetTrade()
{
    if (g_tradeShip)
        Log(g_tradeSaid ? "group: a trade asked of player %u by the game's command, which did not say that it took; not asked again"
                        : "group: the trade asked of player %u was not sent, and is not any more", g_tradeOf), g_tradeShip = 0;
}
void Frame(bool hold)
{
    if (g_tradeShip)
    {
        const int ms = static_cast<int>(flclock::WallMs() - g_tradeAt);
        const bool onItsWay = g_tradeSaid && coreframe::g_frame - g_tradeFrame <= 3; // (the command, over a frame however long)
        if (AskedNow())
            Log("group: a trade asked of player %u by the game's command", g_tradeOf), g_tradeShip = 0;
        else if (!Online() || (ms > 2000 && !onItsWay)) // (a press that old is not sent, whatever is the target by now)
            ForgetTrade();
        else if (!g_tradeSaid && fl::TargetId() == g_tradeShip)
            fl::TapCommand(fl::USER_TRADE_REQUEST), g_tradeSaid = true, g_tradeFrame = coreframe::g_frame; // (the target panel asks, and says it in the chat)
        else if (ms > 500 && !onItsWay) // (one request goes out)
            Log("group: a trade asked of player %u by the server's call (the command did not take)", g_tradeOf), AskServer(g_tradeOf), g_tradeShip = 0;
    }
    const u32 control = hold ? Control() : 0, now = flclock::CrtStampMs(), head = control ? R32(control + kRequests) : 0;
    constexpr u32 kAge = kLifeMs - 1000; // (under what the hidden window drops one at: it goes on from there when the page is left)
    size_t i = 0;
    for (u32 n = head && now > kAge ? R32(head) : 0; n && n != head && i < kMostNodes; n = R32(n), ++i)
        if (now - R32(n + kNodeTime) > kAge)
            safemem::WriteAs<u32>(n + kNodeTime, (now - kAge) / 1000 * 1000 + 1000);
}

bool ShipInGroup(u32 ship)
{
    const space::Api& a = space::GetApi();
    const u32 own = space::PlayerShipId();
    if (!a.ok || !a.ownerPlayer || !ship || !own || ship == own)
        return false;
    const auto group = [&](u32 id) {
        void* const o = space::ClientFind(a, id);
        const u32 at = static_cast<u32>(reinterpret_cast<uintptr_t>(o));
        const u32 n = o ? R32(at + kShipGroup) : 0;
        space::ClientRelease(a, o);
        return n;
    };
    const u32 mine = group(own);
    return mine && space::OwnerPlayer(ship) && group(ship) == mine; // (a player flies it: a ship, the field is there)
}

// ---- TEST ONLY
namespace
{
bool SceneCalls(int players, u32 own)
{
    static const struct
    {
        const wchar_t* name;
        int rank;
        const char* system;
        int group; // 1 the player's, else another's number, 0 none
    } kMade[] = {{L"Juni_", 34, "Li01", 1},           {L"Sector7.Escort", 21, "Li02", 1},        {L"WWWWWWWWWWWWWWWWWWWWWWW", 38, "Iw06", 1}, {L"Quintaine", 12, "Br01", 4},
                 {L"=LSF=Walker", 30, "Li01", 4},     {L"ataru", 2, "Li01", 0},                  {L"Baroness_of_Cambridge", 27, "Br04", 0},   {L"[KNF]Shiro", 33, "Ku01", 6},
                 {L"Hakim", 8, "Li04", 0},            {L"von.Claussen", 25, "Rh01", 0},          {L"Orillion", 38, "Hi02", 6},               {L"tobias", 1, "Li01", 0},
                 {L"Ultra-Long-Pilot-Name12", 19, "Bw10", 0}, {L"Edison_Trent", 16, "Li03", 0}, {L"miner49", 6, "Rh05", 0},                 {L"Zephyr", 37, "Bw08", 0}};
    const u32 control = Control();
    u32 id = 200;
    __try
    {
        hk::Call<void(__cdecl*)(const wchar_t*, u32, bool)>(exe::ChatPlayerCame, L"Trent", own, false);
        hk::Call<void(__cdecl*)(u32, u32)>(exe::ChatPlayerGroup, own, 1u), hk::Call<void(__cdecl*)(u32, u32)>(exe::ChatPlayerRank, own, 14u);
        hk::Call<void(__cdecl*)(u32, u32)>(exe::ChatPlayerSystem, own, Mem<u32>(exe::PlayerSystem));
        for (int i = 0; i < players; ++i, ++id)
        {
            const auto& q = kMade[i % (sizeof kMade / sizeof kMade[0])];
            hk::Call<void(__cdecl*)(const wchar_t*, u32, bool)>(exe::ChatPlayerCame, q.name, id, i > 2 && i < 7);
            hk::Call<void(__cdecl*)(u32, u32)>(exe::ChatPlayerGroup, id, static_cast<u32>(q.group)), hk::Call<void(__cdecl*)(u32, u32)>(exe::ChatPlayerRank, id, static_cast<u32>(q.rank));
            hk::Call<void(__cdecl*)(u32, u32)>(exe::ChatPlayerSystem, id, flhash::CreateId(q.system));
            if (q.group == 1 || i == 3 || i == 5)
            {
                const u32 say[2] = {q.group == 1 ? 6u : 4u, id}; // (a new member; an invitation)
                hk::Call<void(__thiscall*)(u32, const u32*, u32)>(exe::GroupMessage, control, say, 8u);
            }
        }
        return true;
    }
    __except (Caught("the made scene", GetExceptionInformation()))
    {
        return false;
    }
}
bool FlushCall(u32 sender, const u8* rdl, u32 size)
{
    __try
    {
        hk::Call<void(__cdecl*)(u32, const void*, u32)>(exe::ChatFlush, sender, rdl, size);
        return true;
    }
    __except (Caught("a made line", GetExceptionInformation()))
    {
        return false;
    }
}
// a line's records as it comes over the wire: a TRA of the colour, then the words
struct MadeLine
{
    std::vector<u8> b;
    void Add(u32 type, const void* data, size_t n)
    {
        const u32 head[2] = {type, static_cast<u32>(n)};
        b.insert(b.end(), reinterpret_cast<const u8*>(head), reinterpret_cast<const u8*>(head) + 8), b.insert(b.end(), static_cast<const u8*>(data), static_cast<const u8*>(data) + n);
    }
    MadeLine& Piece(const std::wstring& s, u32 ink)
    {
        const u32 tra[2] = {ink, 0xFFFFFFFF};
        return Add(1, tra, 8), Add(2, s.c_str(), (s.size() + 1) * 2), *this;
    }
    bool Send(u32 sender) const { return FlushCall(sender, b.data(), static_cast<u32>(b.size())); }
};
constexpr u32 kWhite = 0xFFFFFF00;
// a line as a server sends one (FLServer's server_chat.cpp: the sender's name in white, then the words in the channel's colour as typed), once a run
void SceneLines(u32 own)
{
    static bool said = false;
    constexpr u32 kToAll = 0xE0C38700, kToGroup = 0xFD7EFF00, kToOne = 0x1DBF3B02; // (0xBBGGRRff: the last one italic)
    static const struct
    {
        u32 from; // 0 the player
        const wchar_t* words;
        u32 ink;
    } kSaid[] = {{206, L"Any news of the lane to New London?", kToAll}, {207, L"Stay out of Kusari, all of you.", kToAll},  {204, L"Fort Bush is quiet. Come in.", kToOne},
                 {200, L"Form up on me at the Jump Gate.", kToGroup},    {0, L"On my way.", kToGroup}};
    if (std::exchange(said, true) || !exe::ChatFlush.ok())
        return;
    for (const auto& q : kSaid)
    {
        const u32 id = q.from ? q.from : own;
        MadeLine().Piece(mpchat::NameOf(id) + L": ", kWhite).Piece(q.words, q.ink).Send(id);
    }
}
bool SayCall(u32 control, u32 what, u32 player)
{
    __try
    {
        const u32 say[2] = {what, player};
        hk::Call<void(__thiscall*)(u32, const u32*, u32)>(exe::GroupMessage, control, say, 8u);
        return true;
    }
    __except (Caught("a made message", GetExceptionInformation()))
    {
        return false;
    }
}
} // namespace
std::string TestSay(u32 what, u32 player)
{
    const u32 control = Control();
    if (!g_scene || !control || !exe::GroupMessage.ok())
        return "refused: no made scene stands";
    const SceneCall scene(control);
    return (SayCall(control, what, player) ? "said; " : "FAILED; ") + Status();
}
std::string TestLine(const std::wstring& words)
{
    constexpr u32 kServer = 0x10000, kGreen = 0x00FF0090; // (FLHook's sender and its banner's colour: docs\game\multiplayer.md)
    const size_t name = words.find(L": ");
    if (space::Multiplayer() || !exe::ChatFlush.ok())
        return "refused: on a server, or the chat's receipt is not resolved";
    return MadeLine().Piece(words, name == std::wstring::npos ? kGreen : kWhite).Send(kServer) ? "sent" : "FAILED";
}
std::string TestScene(int players)
{
    const u32 control = Control(), own = Own();
    for (hk::Sym* s : {&exe::ChatPlayerCame, &exe::ChatPlayerGroup, &exe::ChatPlayerRank, &exe::ChatPlayerSystem, &exe::GroupMessage})
        if (!s->ok())
            return "refused: a symbol of the scene is missing";
    if (space::Multiplayer() || !control)
        return "refused: on a server, or the GROUP window is not built";
    if (players <= 0)
        return g_scene = mpchat::testAlone = nnwin::testServer = false, "the scene is off (its players stay in the stores, the hidden window without its table: the world is for nothing else); " + Status();
    g_scene = mpchat::testAlone = nnwin::testServer = true;
    const SceneCall scene(control);
    const bool ok = SceneCalls(std::min(players, 16), own);
    if (ok && players > 7)
        SceneLines(own);
    // (two ships near by flown by two of them, the first in the player's group, the other the last invitation's, which is made a trade request; then
    // the next one hostile to the player and the next one friendly)
    constexpr u32 kOwner = 0xB4; // (CSimple's player, 0 none)
    const space::Api& a = space::GetApi();
    const auto give = [&](u32 id, u32 owner, u32 group) {
        void* const o = space::ClientFind(a, id);
        const u32 at = static_cast<u32>(reinterpret_cast<uintptr_t>(o));
        if (o && owner)
            safemem::WriteAs<u32>(at + kOwner, owner);
        if (o)
            safemem::WriteAs<u32>(at + kShipGroup, group);
        space::ClientRelease(a, o);
    };
    const u32 head = R32(control + kRequests), last = R32(head + 4);
    u32 ship = 1;
    int given = 0;
    bool foe = false, friendly = false;
    for (const space::Contact& c : space::Contacts())
        if (c.ship && !c.player && given < 2)
            give(c.id, given ? 205u : 200u, given ? 0u : 1u), ship = c.id, ++given;
        else if (c.ship && !c.player && c.attitudeAsked && c.attitude <= -0.6f && !foe)
            give(c.id, 207, 0), foe = true;
        else if (c.ship && !c.player && c.attitudeAsked && c.attitude >= 0.6f && !friendly)
            give(c.id, 204, 0), friendly = true;
    give(space::PlayerShipId(), 0, 1);
    if (ok && last != head && last != R32(head))
        safemem::WriteAs<u32>(last + kNodeShip, ship), Refresh(control);
    return (ok ? "made; " : "FAILED; ") + Status();
}
std::string Status()
{
    Model m;
    const bool read = Read(m);
    ReadShips(m);
    Order(m.players, kByGroup, false);
    std::ostringstream s;
    s << "group read=" << read << (read ? "" : " why=") << m.why << " own=" << m.own << " online=" << Online() << " members=" << m.members << " tradeWaits=" << TradeWaits() << " players=" << m.players.size();
    for (const Player& p : m.players)
        s << " [" << p.id << " " << text::Utf8(p.name) << " g" << p.group << " r" << p.rank << " " << text::Utf8(p.system) << (p.own ? " own" : p.mate ? " mate" : "") << (p.ship ? ShipInGroup(p.ship) ? " near, of the group" : " near" : "") << "]";
    s << " requests=" << m.requests.size();
    for (const Request& r : m.requests)
        s << " [" << r.from << " " << text::Utf8(r.name) << (r.Trade() ? " trade" : " invitation") << "]";
    return s.str();
}
} // namespace mpgroup
