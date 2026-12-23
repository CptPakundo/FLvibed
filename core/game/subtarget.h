// FLvibed - the game's subtarget keys under HUD 2 (OW 2527: the game's functions keep working; 23 Dec 2026: as the installed game steps
// them, whatever a mod made of it): USER_NEXT_SUBTARGET and USER_PREV_SUBTARGET reach HUD_Target's OnEvent while the panel shows, whose
// steppers (exe::SelectNextSubTarget / SelectPreviousSubTarget) do nothing while its view watches no object - and under HUD 2 the panel
// is hidden (no key reaches it) and its update, the one that sets that object, never runs (docs\game\hud.md). So while HUD 2 reads
// (its reader asks Install every frame: this frame or the last two), OnKey, behind OnEvent's own tests, lends the panel the target to
// watch and calls the game's stepper: its list, its place, its action; and Install tells the panel of another target as its update would. One owner of the keys at a time: a key the panel itself has a
// word of then does nothing. Else (hud_style 0) the game alone. Installed by its reader (HUD 2's core drawn: h2_reads.cpp); retired at
// Shutdown.
#pragma once
#include "common.h"

namespace subtarget
{
// Puts both in on the first call (asked every frame); false: a symbol unresolved or a detour refused (said once)
bool Install();
bool Installed();
// Retires them before this logic's code goes (a reload); the next Install puts them in again
void Stop();
// Every key command after the game handled it (exe::HandleKey; coreframe::OnKeyCmd): the game steps a part key from here while
// HUD 2 reads and OnEvent's own tests pass
void OnKey(int cmd, bool down);
// Where the part `sub` of `target` the player's last step chose stands in the game's own list, and how many are in it: as the installed game
// counts them. False: no step chose it
bool StoodAt(u32 target, u16 sub, int& at, int& count);
} // namespace subtarget
