// FLvibed - the multiplayer chat log and the NeuroNet's CHAT / GROUP tabs (audit 185_ U4), pure. Every rule is the game's
// (docs\game\multiplayer.md "The chat log's store and its writers, the CHAT and GROUP tabs"). The log is the game's own store [0x66DA60]
// (ChatInit 0x4690C0 builds it, 0x4699D0): every line the CHAT window's history shows is one of its active entries, oldest first, whoever
// wrote it - a received line (ChatFlush 0x46A150), a player arriving or leaving (0x46AA10 / 0x46AEB0, the red "New player:" line), the
// player's own affiliation (0x46A4D0 / 0x46A770), a group event (0x463630), a trade request (0x4632F0, the HUD's 0x4E2D69); the history
// is the snapshot of exactly those entries (0x4686E0). So the model reads the store, never a copy of one writer's lines. CHAT and GROUP
// exist in multiplayer only (the box builds their buttons there: the manager's Roots +0x3D4 slots 5 and 6); a tab's press is the box's
// command (0x68 USER_CHAT_WINDOW, 0x69 USER_GROUP_WINDOW), which sends nothing to the server. No game include:
// core\game\screens\mpchat_screen.cpp reads the game's values into them; tests\unit\mpchat_rules_test.cpp holds them.
#pragma once
#include "../nntabs.h"

#include <string>
#include <vector>

namespace mpchatrules
{
// ---- the chat log's store [0x66DA60] (0x44 bytes, 0x4699D0): two std::lists of entries - the active one (the lines, oldest first: an
// entry taken goes to its end) and the free pool (preloaded with the capacity: HDE 0.7.1 127 entries, vanilla 1.1 32) - and the two
// snapshots the windows draw (+0x18 the CHAT history's, every active entry; +0x28 the chat feed's, the recent ones).
constexpr unsigned kStoreActive = 0x04;     // the active list's sentinel node {+0 next, +4 prev, +8 the entry}
constexpr unsigned kStoreCount = 0x08;      // active entries
constexpr unsigned kStoreFreeCount = 0x14;  // pooled entries (0: the next line takes the oldest, 0x4683B0 / 0x46A300)
constexpr unsigned kStoreHistoryGen = 0x18; // the CHAT history snapshot's generation: every rebuild (0x4686E0) counts it up
constexpr unsigned kFeedShowsMs = 10000;   // the chat window shows a line this long by its stamp (0x4684E0; ChatInit's 0x4699D0(.., 10000))
constexpr unsigned kEntryStamp = 0x0C;      // an entry: its RenderDisplayList at +0, clock() rounded down to the second at +0xC
// The model's room: more than any store's capacity (the store's own counts are read; a store larger than this fails closed).
constexpr int kMaxLines = 256;
inline bool StoreSane(unsigned active, unsigned pooled)
{
    return active <= static_cast<unsigned>(kMaxLines) && pooled <= static_cast<unsigned>(kMaxLines) && active + pooled <= static_cast<unsigned>(kMaxLines);
}

// One entry as Common.dll's BinaryRDLWriter::write_buffer writes it (read 18 Nov 2026; an RDLRefNode - the "New player:" prefix, the
// history's rows - is written inline as the list it refers to): records {u32 type, u32 length, payload}: 1 TRA {u32 attributes
// (0xBBGGRR00 colour, bits 1 bold 2 italic 4 underline), u32 mask}, 2 TEXT (UTF-16 with its terminator), 4 JUSTIFY (9 bytes), 5 PARA,
// 6 STYLE (u16, a registered text style: 0x3EA8 the system lines' red).
// One TEXT record's piece of the line: where it starts in `text` and the attributes in force there (the last TRA and STYLE before it),
// so a view can draw each piece in the game's colour (audit 185_ U5).
struct Seg
{
    unsigned at = 0;      // its first character in LineParts::text
    unsigned tra = 0, traMask = 0;
    bool hasTra = false;
    unsigned style = 0;   // 0 none
};
struct LineParts
{
    std::wstring text;    // the TEXT records in order, a PARA as "\n"
    unsigned style = 0;   // the first STYLE record's id, 0 none
    unsigned tra = 0;     // the first TRA record's attributes and mask
    unsigned traMask = 0;
    bool hasTra = false;
    int records = 0;
    bool whole = false;   // every byte was a whole record
    std::vector<Seg> segs; // the TEXT records' pieces, in order
};
inline LineParts ParseLine(const unsigned char* buf, unsigned n)
{
    LineParts p;
    auto u32At = [buf](unsigned at) { return static_cast<unsigned>(buf[at]) | static_cast<unsigned>(buf[at + 1]) << 8 | static_cast<unsigned>(buf[at + 2]) << 16 | static_cast<unsigned>(buf[at + 3]) << 24; };
    Seg now; // the attributes in force
    unsigned at = 0;
    while (buf && at + 8 <= n)
    {
        const unsigned type = u32At(at), len = u32At(at + 4);
        if (len > n - at - 8)
            break;
        const unsigned body = at + 8;
        if (type == 1 && len >= 8)
        {
            now.tra = u32At(body), now.traMask = u32At(body + 4), now.hasTra = true;
            if (!p.hasTra)
                p.tra = now.tra, p.traMask = now.traMask, p.hasTra = true;
        }
        else if (type == 2)
        {
            now.at = static_cast<unsigned>(p.text.size());
            p.segs.push_back(now);
            for (unsigned i = 0; i + 1 < len; i += 2)
            {
                const wchar_t c = static_cast<wchar_t>(buf[body + i] | buf[body + i + 1] << 8);
                if (!c)
                    break;
                p.text += c;
            }
        }
        else if (type == 5)
            p.text += L'\n';
        else if (type == 6 && len >= 2)
        {
            now.style = static_cast<unsigned>(buf[body] | buf[body + 1] << 8);
            if (!p.style)
                p.style = now.style;
        }
        ++p.records;
        at = body + len;
    }
    p.whole = at == n;
    return p;
}

// ---- a line's colours (audit 185_ U5): a TRA record's attributes 0xBBGGRRff (flags in the low byte: the chat's styles of ChatRegister-
// TextStyles 0x468C20, e.g. 0x3EA8 = 0x1D1DBF01, the red of the system lines; FLHook's banner 0x00FF0090 green, a relayed line 0xFFFFFF00
// white, each with the mask 0xFFFFFFFF) and the mask of the attributes it applies (TRANode::Execute: the bits outside it stay as they
// were). Its colour, as 0xRRGGBB, when the mask applies every colour bit; false: the record leaves the colour as it was.
inline bool TraRgb(unsigned tra, unsigned mask, unsigned& rgb)
{
    if ((mask & 0xFFFFFF00u) != 0xFFFFFF00u)
        return false;
    rgb = ((tra >> 8) & 0xFFu) << 16 | ((tra >> 16) & 0xFFu) << 8 | ((tra >> 24) & 0xFFu);
    return true;
}

// A received line that starts with a known player's name and ": " (the server's own prefix: FLServer writes "<sender name>: " before
// the payload, Freelancer-Decomp server_chat.cpp step 4; FLHook's relay the same): that name's length, the longest that matches; 0 for
// every other line (a server's or system line, "New player:", a group event), which the page shows whole (the maintainer, 18 Nov 2026: "name
// column where possible").
inline unsigned NameLength(const std::wstring& text, const std::wstring* names, int n)
{
    unsigned best = 0;
    for (int i = 0; i < n; ++i)
    {
        const std::wstring& s = names[i];
        if (s.empty() || s.size() <= best || text.size() < s.size() + 2)
            continue;
        if (text.compare(0, s.size(), s) == 0 && text[s.size()] == L':' && text[s.size() + 1] == L' ')
            best = static_cast<unsigned>(s.size());
    }
    return best;
}

// A line of the log as who said it and what, on one row (modules\hud\src\h2_chatfeed.h, HUD 2's side chat): `name`, empty for a line of
// nobody's (a server's, "New player:", a group event), the words after it, and the words' colour, which is their channel's (the system
// channel's blue, the group's pink, a private line's green, the system lines' red). `known`: NameLength's answer; with 0 the sender is read
// from the line's own form: FLServer sends the name and ": " as a piece of its own colour before the words (a player gone since, too), while
// "New player: " stands in its line's one colour. `pieces`: {at, rgb, coloured}, in the line's order.
struct Said
{
    std::wstring name, words;
    unsigned rgb = 0;
    bool coloured = false;
};
constexpr unsigned kMostName = 32; // (letters; a longer piece is no name)
template <class Piece> Said SaidOf(const std::wstring& text, const std::vector<Piece>& pieces, unsigned known)
{
    auto inkAt = [&](size_t at) {
        const Piece* now = nullptr;
        for (const Piece& p : pieces)
            if (p.at <= at)
                now = &p;
        return now;
    };
    size_t name = known;
    if (!name)
        for (const Piece& p : pieces)
            if (const size_t to = p.at; to > 2 && to < text.size())
            {
                const Piece &a = pieces.front(), &b = *inkAt(to);
                if (to <= kMostName + 2 && text[to - 1] == L' ' && text[to - 2] == L':' && (a.coloured != b.coloured || a.rgb != b.rgb))
                    name = to - 2;
                break;
            }
    Said s;
    s.name = text.substr(0, name);
    size_t at = name ? name + 2 : 0;
    auto space = [](wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; };
    while (at < text.size() && space(text[at]))
        ++at;
    if (const Piece* p = inkAt(at))
        s.rgb = p->rgb, s.coloured = p->coloured;
    for (; at < text.size(); ++at)
        if (!space(text[at]))
            s.words += text[at];
        else if (!s.words.empty() && s.words.back() != L' ')
            s.words += L' ';
    while (!s.words.empty() && s.words.back() == L' ')
        s.words.pop_back();
    return s;
}

// WHAT IS NEW IN THE LOG. An entry by its address and stamp: a line taken goes to the active list's end, and an entry comes back only after
// every other of the store was taken (or a session's end put them all back), under a later stamp. Of the entries `now`, oldest first, the
// index of the first after `last`; 0 when `last` is not among them: the store was emptied since, so all of them are new (Emptied).
struct EntryKey
{
    unsigned entry = 0, stamp = 0;
    bool operator==(const EntryKey& o) const { return entry == o.entry && stamp == o.stamp; }
};
inline size_t FirstNew(const std::vector<EntryKey>& now, const EntryKey& last)
{
    for (size_t i = now.size(); last.entry && i-- > 0;)
        if (now[i] == last)
            return i + 1;
    return 0;
}
// ... and whether it was: the game empties it where a server is joined or left (0x46B170, 0x46B2B0), at nothing else while it runs
inline bool Emptied(const std::vector<EntryKey>& now, const EntryKey& last) { return last.entry && FirstNew(now, last) == 0; }
// The seconds an entry is old at the least: its stamp is its second's start (0x4683B0), so one just taken is 0 old. `nowMs`: the clock the
// game stamps with, now (core\clock.h CrtStampMs); 0, it is not there: 0
inline double AgoSec(unsigned nowMs, unsigned stamp) { return nowMs && nowMs - stamp > 999 ? (nowMs - stamp - 999) / 1000.0 : 0; }

// ---- the chat line (the game's CTID, ChatTextInputDisplay vt 0x5CFEC4; audit 185_ U5) and its recipient. A CHAT_ID: the low word a
// player's client id or a channel's number, byte 2 set for a channel (the static ids 0x45DE20..0x45DEB0).
constexpr unsigned kConsole = 0;        // {0, 0}: the console (single player's line; never a recipient FLvibed picks in multiplayer)
constexpr unsigned kSystem = 0x10001;   // [0x66DA40] the system channel
constexpr unsigned kGroup = 0x10003;    // [0x66DA38] the group channel
inline bool IsPlayer(unsigned id) { return id != kConsole && ((id >> 16) & 0xFFu) == 0; }
// CTID's fields
constexpr unsigned kLineState = 0x6C;   // bit 0 active (the key handler 0x45F700 acts only then), bit 1 drawn
constexpr unsigned kLinePrefix = 0x4DC; // the prefix list (0x45EAF0: style, " ", the name, "->"): what the line shows before the text
constexpr unsigned kLineTable = 0x530;  // the channel table (Create 0x45EEE0 copies [0x66DA7C] when it exists)
constexpr unsigned kLineTarget = 0x568; // the recipient

// The recipient's word as the line's prefix shows it: its name between the leading space and the arrow (" System->" -> "System"; the
// arrow's dash is the game's string table's, U+2013 on HDE 0.7.1 - seen in game 18 Nov 2026 -, so any dash before the '>').
inline bool IsDash(wchar_t c) { return c == L'-' || c == 0x2013 || c == 0x2014 || c == 0x2212; }
inline std::wstring WordOfPrefix(const std::wstring& prefix)
{
    size_t a = 0, b = prefix.size();
    while (a < b && (prefix[a] == L' ' || prefix[a] == L'\n'))
        ++a;
    if (b - a >= 2 && IsDash(prefix[b - 2]) && prefix[b - 1] == L'>')
        b -= 2;
    while (b > a && prefix[b - 1] == L' ')
        --b;
    return prefix.substr(a, b - a);
}

struct LineState
{
    bool open = false;        // CTID exists (0x46A3C0 makes it at the first open and only hides it on a close)
    bool shown = false;       // +0x6C bit 1
    bool active = false;      // +0x6C bit 0
    bool multiplayer = false;
    bool table = false;       // +0x530 set
    unsigned target = 0;      // +0x568
};
enum LineAction : int
{
    kNextRecipient = 51, // Tab: the game's Down 0x45E800 (+ 0x57D330)
    kPrevRecipient = 52, // Shift+Tab: the game's Up 0x45E940 (+ 0x57D330)
};
enum LineRefusal : int
{
    kNoLine = 10,      // the chat line is not open
    kLineInactive = 11, // open but not active (the game's key handler takes no key then)
    kLineSingle = 12,  // single player: the line is the console's, no recipient to change (the cycle would leave the console)
    kLineNoTable = 13, // no channel table (the game's cycle reads it unchecked)
};
inline int CycleMay(const LineState& s)
{
    if (!s.open || !s.shown)
        return kNoLine; // (made but closed: hidden, never stepped)
    if (!s.active)
        return kLineInactive;
    if (!s.multiplayer)
        return kLineSingle;
    if (!s.table)
        return kLineNoTable;
    return 0;
}
// After one step of the game's cycle: step again while it stands on the console (the table holds {0,0} last, so the game's walk can
// land there; the brief's rule and the unmodded client's practice: never the console in multiplayer). Two steps always leave it
// (0x45E800 from the console: past the table's end -> group -> system without a group; 0x45E940: the last player or system).
constexpr int kCycleSteps = 2;

// ---- the CHAT window (ChatControl, vt 0x5CFAC4): its two lists' rows, each with its payload's CHAT_ID (row record +0x4C4 + 12 row:
// bytes 0 / 1 selectable, +8 the RowData {vt, refs, +8 CHAT_ID}; 0x467FFF reads them so); a row's select (the list's 0x300D to the
// window) makes that row's id the line's recipient [0x66D3FC] and CTID's (0x45EAF0 + 0x57D330).
constexpr int kMaxRows = 64;
enum WindowAction : int
{
    kSelectRecipient = 61, // arg: the page's row: its game row's select (the list's own press)
};
enum WindowRefusal : int
{
    kNoWindow = 20, // the CHAT window does not stand
    kNoRow = 21,    // no such row
    kRowOff = 22,   // the game's row is not selectable (the group channel outside a group)
};

// ---- the tabs
enum TabAction : int
{
    kChatTab = 41,  // the CHAT window (0x68)
    kGroupTab = 42, // the GROUP window (0x69)
};
constexpr int kTabs = 2;
inline int TabIndex(int action) { return action == kChatTab ? 0 : action == kGroupTab ? 1 : -1; }
inline int TabCommand(int action) { return action == kChatTab ? nntabs::kCmdChat : action == kGroupTab ? nntabs::kCmdGroup : 0; }
// The action of a tab's command, 0 for a tab of its own (LOG, MAP, INVENTORY, STATUS, INFO: the box's command as before).
inline int ActionOfCommand(int cmd) { return cmd == nntabs::kCmdChat ? kChatTab : cmd == nntabs::kCmdGroup ? kGroupTab : 0; }

// The press's argument: from the strip (a window stands: its switch only, as the strip's word always was) or from the room's words (no
// window needed: the box's button's own command).
enum TabFrom : int
{
    kFromStrip = 0,
    kFromRoom = 1,
};

struct TabState
{
    bool multiplayer = false;      // the box has CHAT and GROUP (nnwin::Multiplayer)
    int open = 0;                  // the open window's command (or the one a switch goes to), 0 none
    int held = 0;                  // the press held through a slide, 0 none
    unsigned button[kTabs] = {};   // the box's button of each tab's command, 0 not found
};

enum Refusal : int
{
    kOk = 0,
    kNotMultiplayer = 1, // CHAT and GROUP exist in multiplayer only
    kNoButton = 2,       // the box has no button of that command (not built)
    kNoAction = 3,
};

inline int TabMay(const TabState& s, int action)
{
    const int i = TabIndex(action);
    if (i < 0)
        return kNoAction;
    if (!s.multiplayer)
        return kNotMultiplayer;
    if (!s.button[i])
        return kNoButton;
    return kOk;
}

inline const char* RefusalName(int r)
{
    switch (r)
    {
    case kNotMultiplayer:
        return "CHAT and GROUP exist in multiplayer only";
    case kNoButton:
        return "the NeuroNet box has no button of that window";
    case kNoAction:
        return "no such action";
    case kNoLine:
        return "the chat line is not open";
    case kLineInactive:
        return "the chat line is not active";
    case kLineSingle:
        return "single player: the line is the console's";
    case kLineNoTable:
        return "no channel table";
    case kNoWindow:
        return "the CHAT window does not stand";
    case kNoRow:
        return "no such row";
    case kRowOff:
        return "the game's row is not selectable";
    default:
        return "";
    }
}

inline const char* ActionName(int action) { return action == kChatTab ? "chat" : action == kGroupTab ? "group" : "?"; }
} // namespace mpchatrules
