// FLvibed - the multiplayer chat log's and the CHAT / GROUP tabs' models (audit 185_ U4): what core\game\screens\mpchat_screen.cpp reads
// from the game (the chat log's store [0x66DA60]: the lines the CHAT window's history shows; the window manager and the box). Rules:
// mpchat_rules.h.
#pragma once
#include "common.h"
#include "mpchat_rules.h"
#include "screen_rules.h"

#include <string>
#include <vector>

namespace mpchat
{
struct LogLine
{
    u32 stamp = 0;     // the entry's clock() stamp, rounded down to the second (ms)
    u32 style = 0;     // its first text style (STYLE record), 0 none
    u32 tra = 0;       // its first TRA record: attributes (0xBBGGRR00 colour, flag bits) and mask
    u32 traMask = 0;
    bool hasTra = false;
    bool whole = true; // written and parsed whole (false: cut at the buffer's end, or a record broken off)
    std::wstring text; // its text, a paragraph break as "\n"
    // Its pieces in the game's colours (audit 185_ U5): from `at` on, `rgb` (0xRRGGBB) when the game gives the piece a colour (a TRA
    // record that applies the colour, else its text style's), `coloured` false where it gives none.
    struct Piece
    {
        unsigned at = 0;
        u32 rgb = 0;
        bool coloured = false;
    };
    std::vector<Piece> pieces;
    unsigned nameLen = 0; // the sender's name at its start ("Name: text" with a known player's name: the page's name column), 0 whole
};

// The game's chat log as it stands: multiplayer only; every active entry of the store, oldest first, as the CHAT history shows them.
struct LogModel
{
    bool multiplayer = false;
    bool read = false;          // the store was found and walked whole (false: `why`)
    const char* why = "";
    u32 store = 0;              // the store's address
    u32 capacity = 0;           // active + pooled entries (HDE 0.7.1 127, vanilla 1.1 32)
    u32 generation = 0;         // the CHAT history snapshot's generation (+0x18)
    int count = 0;              // lines in `lines`, oldest first
    LogLine lines[mpchatrules::kMaxLines];
};

struct TabsModel
{
    mpchatrules::TabState state;
};

// The chat line (CTID) while it is open (audit 185_ U5): its text as the edit holds it and its recipient as its prefix shows it.
struct LineModel
{
    u32 line = 0;              // CTID, 0 when the line is not open
    mpchatrules::LineState state;
    std::wstring text;         // the edit's text (read, never written)
    int caret = 0, chars = 0, maxChars = 0;
    std::wstring word;         // the recipient as the game's prefix names it ("System", "Console", a player's name)
};

// One row of the CHAT window's two lists: a channel or a player, the line's recipient on its select.
struct ChatRow
{
    u32 id = 0;                // its CHAT_ID
    u32 list = 0;              // the game's list (BroadcastList or PrivateList) and its row there
    int gameRow = -1;
    bool selectable = false;   // the row's flags (the group channel's are off outside a group)
    bool channel = false;
    std::wstring name;         // the channel table's name of the id
};

constexpr int kHitRow = 100; // the CHAT page's click on a row (arg: the row): its select

// The CHAT window as the page shows it: the log (LogModel), the channels the line can send to (the window's selectable broadcast
// rows), the players (the private list), the current recipient.
struct WindowModel
{
    u32 root = 0;              // the ChatControl window
    bool read = false;         // the lists read (false: `why`)
    const char* why = "";
    u32 recipient = 0;         // CTID's +0x568 while the line is open, else the remembered [0x66D3FC]
    std::wstring recipientName;
    std::wstring system;       // the player's system (the system channel's reach: the log panel's tag)
    std::vector<ChatRow> rows; // the channels first (the broadcast list's order), then the players (the private list's)
    int players = 0;
    screens::List list;        // the page's focus over `rows` (the view sets its rows)
    LogModel log;
    int logFirst = 0;          // the first log line shown counted from the end (0: the newest at the foot)
    unsigned long long readDue = 0; // when the page reads again (GetTickCount64; 0 at once)
};
} // namespace mpchat
