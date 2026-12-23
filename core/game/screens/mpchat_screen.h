// FLvibed - the multiplayer chat log and the NeuroNet's CHAT / GROUP tabs: reads and actions (audit 185_ U4). The log is the game's own
// store [0x66DA60] (exe::ChatLog), read as it stands: every line its CHAT history shows, in its order, whoever wrote it (the game clears
// it when a session begins and ends); the game's chat window MsgWin and its look stay as they are. A tab's press is the box's own command through the window manager (core\game\nnwin.*: its gates, its
// toggle, its switch, held through a slide), Borrowed on the box's button; nothing reaches the server. The strip's CHAT and GROUP words
// (modules\hud\src\nnstrip.cpp) and the verbs (core\game\menu.cpp `mpchatmodel`, `mpchatpress`) use them. The rules: mpchat_rules.h.
#pragma once
#include "action.h"
#include "mpchat_model.h"

namespace mpchat
{
// The game's chat log into the model. False outside multiplayer; true otherwise, with m.read false and m.why when the store cannot be
// read whole (unresolved, absent, counts out of range, a list that moved under the walk): never a partial log taken for the whole.
bool ReadLog(LogModel& m);
// THE LOG'S NEW LINES since the last call that read, oldest first, whoever wrote them and in single player too (its console's answers), but
// FLvibed's own (mpchat_own.h). One reader: HUD 2's side chat (modules\hud\src\h2_chatfeed.h). The first call gives every line that stands.
// False: nothing new, or not read whole (asked again at the next call). A call with nothing new costs a few reads. `emptied`: the game
// emptied the log since that call, a server joined or left; what `out` holds came after it.
bool News(std::vector<LogLine>& out, bool& emptied);
// The channel table's name of a channel or a player, "" not there.
std::wstring NameOf(u32 id);
// The system channel's colour as the chat's registered style has it (0xD801, its row and its lines), 0xRRGGBB; 0 not read.
u32 SystemRgb();
// TEST ONLY: the log read alone too (a made scene in a held world, core\game\mpgroup.h TestScene).
extern bool testAlone;
// The tabs' state into the model (always true: an unresolved manager reads as no window, no box).
bool ReadTabs(TabsModel& m);

// The tabs' actions (mpchatrules::TabAction; arg mpchatrules::TabFrom), each the box's command (borrowed).
extern const screens::ActionDesc kTabActions[];
extern const int kTabActionCount;
// One tab press through the runner's rules (its May, then the box's command). `why`: the refusal or failure, "" when it ran.
bool PressTab(int action, int from, const char** why);

// ---- the chat line and the CHAT window (audit 185_ U5). The line is the game's CTID: its text, caret and keys stay the game's (Enter
// sends through its own handler 0x45F700, Escape closes); FLvibed only reads it and steps its recipient by the game's own Up / Down
// functions. The window is ChatControl: a row's select is its list's own press, so the game's handler sets the recipient.
// The chat line, 0 before its first open (0x46A3C0 makes CTID once, places it then, and only hides it on a close: +0x6C bit 1).
u32 Line();
// The line into the model (state.shown: open now): false when there is none or it does not read as the game's text edit.
bool ReadLine(LineModel& m);
// Tab / Shift+Tab (mpchatrules::kNextRecipient / kPrevRecipient) through the runner: refused outside multiplayer, with no line or
// table; never leaves the recipient on the console.
bool CycleRecipient(int action, const char** why);
// The recipient as it stands: the open line's, else the remembered one the next line opens with.
u32 Recipient();
// The recipient set as the CHAT window's row select does (0x467FFF): remembered, and on the line where there is one. False: not done.
bool SetRecipient(u32 id);
// The line opened with the remembered recipient, as the game's Enter opens it (0x46A110). False: not done.
bool OpenLine();
extern const screens::ActionDesc kLineActions[];
extern const int kLineActionCount;
// The CHAT window `root` into the model (its rows, the recipient, the log with the senders' names split): false when it is not one.
// The model's focus (list) and log scroll are kept across reads.
bool ReadWindow(WindowModel& m, u32 root);
bool IsClass(u32 root); // the CHAT window's class (exe::VtChatWindow)
extern const hk::Sym* const kWindowClass;
constexpr const char* kWindowName = "ChatControl";
// A row's select (mpchatrules::kSelectRecipient) through the runner: the game's list's own press of the row.
bool SelectRecipient(const WindowModel& m, int row, const char** why);
extern const screens::ActionDesc kWindowActions[];
extern const int kWindowActionCount;
} // namespace mpchat
