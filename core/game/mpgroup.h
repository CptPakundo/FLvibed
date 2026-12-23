// FLvibed - the players of a server and the player's group, read from the game's own stores, and what may be done with them by the
// game's own calls. The stores: the chat's channel table (exe::ChatChannels: each player's name, and its group number, rank and system as
// the server sends them) and the hidden GROUP window (exe::GroupControl: the members, the requests that wait, oldest first). Both are
// built with the chat, so they stand alone too, empty. The facts: docs\game\multiplayer.md "Players and the group".
#pragma once
#include "common.h"

#include <algorithm>
#include <string>
#include <vector>

namespace mpgroup
{
struct Player
{
    u32 id = 0;           // the client id
    std::wstring name, system;
    u32 systemId = 0;
    int group = 0;        // the group's number, 0 none
    int rank = 0;
    bool own = false;     // the player himself
    bool mate = false;    // in his group (the GROUP window's own set)
    // his ship in sensor range, 0 none: nothing else says where he is or how sound his ship is
    u32 ship = 0;
    float hull = -1, distance = 0;
    float attitude = 0;         // ... to the player (space::Contact's), meant only with `attitudeAsked`
    bool attitudeAsked = false;
    std::wstring faction;       // ... his ship's, as the game names it, "" none
};
struct Request
{
    u32 from = 0;  // the client id, 0 not known
    u32 ship = 0;  // a trade request's ship, 0: a group invitation
    std::wstring name;
    float left = 0; // (Open) seconds
    bool Trade() const { return ship != 0; }
};
struct Model
{
    bool read = false;    // false: `why`
    const char* why = "";
    u32 own = 0;
    int members = 0;      // in the GROUP window's set
    std::vector<Player> players; // the player first, then his group, then the rest (Order)
    std::vector<Request> requests; // oldest first
};
enum Column : int
{
    kByName = 0,
    kByGroup, // (how the CHAT window starts, the highest number first)
    kByRank,
    kBySystem,
    kColumns
};
// The CHAT window's order (0x4669C0): the player himself first, then his group, then the rest, each of the two sorted alone
inline void Order(std::vector<Player>& l, int by, bool up)
{
    const auto part = [](const Player& p) { return p.own ? 0 : p.mate ? 1 : 2; };
    const auto cmp = [by](const Player& a, const Player& b) {
        return by == kByName ? _wcsicmp(a.name.c_str(), b.name.c_str()) : by == kBySystem ? _wcsicmp(a.system.c_str(), b.system.c_str()) : by == kByRank ? a.rank - b.rank : a.group - b.group;
    };
    std::sort(l.begin(), l.end(), [&](const Player& a, const Player& b) {
        if (part(a) != part(b))
            return part(a) < part(b);
        if (const int c = cmp(a, b))
            return up ? c < 0 : c > 0;
        const int n = _wcsicmp(a.name.c_str(), b.name.c_str()); // (alike in that: by name, so no row jumps between two reads)
        return n ? n < 0 : a.id < b.id;
    });
}

// The symbol without which there is nothing to read, null: none is missing
const char* Missing();
// The stores into the model (unordered); false: not read
bool Read(Model& m);
// What the stores stand at: another number, read them again (the members, the requests, every player's facts)
u32 Generation();
// A request waits: the game lights the GROUP button
bool Waiting();
// The requests that wait and have time left of the 20 s the game gives one (0x462AB0), the newest first, `most` of them
std::vector<Request> Open(size_t most);
// In sensor range: the ships of `m`'s players (Player::ship); false: none of them changed
bool ReadShips(Model& m);
// What is known of the player who flies `ship`, or, with no ship given, of player `id`, beside his name: his group and his standing where his ship is
// near, nothing else (a request's asker, the other side of a trade)
Player Known(u32 id, u32 ship);

// A server's session: CHAT and GROUP mean something (TEST ONLY: or a made scene stands)
bool Online();

// The presses; each answers null where it went out, else why not. ACCEPT, DECLINE and LEAVE are the GROUP window's own buttons,
// pressed on the hidden window itself, with the request in hand moved to the front of its list: they take the front one
const char* Invite(u32 player);
// What stands against accepting `r` now. A trade's ACCEPT (0x462C5E) makes the asker's ship the player's ship's target: with one of the two
// not there it takes the request off the list and sends nothing, with the player's no ship in space it writes into nothing
enum Bar : int
{
    kBarNone = 0,
    kBarSpace, // the player has no ship in space (docked)
    kBarRange  // the asker's is out of reach
};
int AcceptBar(const Request& r);
const char* Accept(const Request& r);
const char* Decline(const Request& r);
const char* Leave();
// The game's own command (0xCA) on the player's ship as the target, the next frames (Frame); where the command did not take, its own
// server call. Null: begun
const char* AskTrade(u32 player, u32 ship);
bool TradeWaits(); // one asked for is not answered yet: the game sends no second
void ForgetTrade(); // (a page with players opens or closes: a press it did not live to send goes nowhere)
// Once a frame while a page with requests stands: they do not run out (as under the game's own open window: 20 s else, 0x462AB0), and a
// trade asked for goes on
void Frame(bool hold);

// The ship flies in the player's group, by the game's own test (0x45A4E0: both ships' group number at +0x1B4, the same and not 0);
// its colour then is the game's 0x679B88. For the marks and arrows of the flight HUD
bool ShipInGroup(u32 ship);

// TEST ONLY (no server in a held world): `players` made ones in the game's own stores, by its own functions, some of them a group, a
// request of each kind, some lines in the log; 0: offline again. What it did
std::string TestScene(int players);
// TEST ONLY, in a made scene: what the server would say of groups, to the game's own reader of it (0x463630: 3 invitation sent, 5 joined, 7 left,
// 8 a member left, 9 to 0x14 the refusals)
std::string TestSay(u32 what, u32 player);
// TEST ONLY: a line as FLHook relays one, through the game's own receipt of a server's lines (exe::ChatFlush): "name: words" in white, words
// alone in its banner's green
std::string TestLine(const std::wstring& words);
std::string Status();
} // namespace mpgroup
