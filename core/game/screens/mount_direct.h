// FLvibed - MOUNT / UNMOUNT for the dealer page and INVENTORY (audit 178_ U1): the press read for the rules (mount_rules.h),
// the game's own toggle on the window (Borrowed) and the direct route (single player): the calls InvMount 0x47F720's hardpoint
// branch ends in, with ModifyItem 0x4C4540 for the window's ReqEquipment (equal in game: audit 178_ U0). The window's copy follows
// the client list by itself (0x47D2F0 rebuilds it when the list's count 0x673384 moves, which 0x4C43D0 does).
#pragma once
#include "mount_rules.h"
#include "common.h"

namespace mountdirect
{
// The press on item `desc` (a node of the window's copy, +0x34C) of the player's NN_Inventory `window`, read now.
mountrules::Ask Read(u32 window, u32 desc, bool unmount);
// The runner's May: a silent refusal of the game's (mount_rules.h Silent), else 0.
int May(u32 window, u32 desc, bool unmount);
// The window's own toggle (InvMount on its copy's node, the row's state as its argument).
bool Borrowed(u32 window, u32 desc, bool unmount);
// The direct route: the game's answer (its line, or the change) without the window's toggle; a class without hardpoints, a
// missing symbol or export, or a pick that is not the window's own leaves the press to the window's toggle.
bool Direct(u32 window, u32 desc, bool unmount);
} // namespace mountdirect
