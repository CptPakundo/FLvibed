// FLvibed's own lines in the game's chat log (modules\subtitles\src\impl\chat.cpp Print), told apart from what players and the server write:
// mpchat_screen.h News leaves them out. Apart from that header so a writer needs nothing of the screens. Bodies: mpchat_screen.cpp.
#pragma once
#include "mpchat_rules.h"

namespace mpchat
{
// The log's last entry; and, after a line FLvibed wrote into the log itself, that line as its own: the entry that is the last now and was
// not `before` (none: the game did not take the line).
mpchatrules::EntryKey LastLine();
void MarkOwn(const mpchatrules::EntryKey& before);
// Another game begins (a load): what the game's chat window still shows of the one before goes. Its lines are made older than the window shows
// any; the log keeps them. Single player: a server's log is the session's.
void ForgetShown();
} // namespace mpchat
