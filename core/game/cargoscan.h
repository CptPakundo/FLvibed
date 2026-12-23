// FLvibed - what the player's last cargo scan found (HUD 2's card, h2_model.h Target::scanned / cargo). The game keeps no
// result of a scan for the HUD: HUD_Target::OpenScanner (Freelancer.exe 0x4E54C0, USER_SCAN_CARGO) asks the player's ship
// for it when the player scans - IObjInspectImpl::scan_cargo (Common.dll; the player's inspect table +0x120), which runs
// CEScanner::ScanCargo (range, interference, the scanner's power) and copies the target's equipment into the caller's
// EquipDescVector - and hands the list to the NN_Scanner window (0x4B6B60). A pass-through on that one slot keeps the list
// the game made, for the player's own ship only: nothing here scans, nothing is asked every frame. Installed by its reader
// (HUD 2's target facts, h2_reads.cpp); retired before this logic's code goes (hud2_entry.cpp Shutdown).
#pragma once
#include "common.h"

#include <vector>

namespace cargoscan
{
struct Good
{
    u32 arch = 0;  // its archetype's id (EquipDesc +4)
    int count = 1; // how many (EquipDesc +0x14; 1 with none: docs\game\bases.md, the sale's slider)
};
// The pass-through in place: its reader asks every frame (put in once the player's ship is in space; false: not yet, or
// refused - the slot not found, or holding something of unknown origin - said once in the log)
bool Install();
bool Installed();
void Stop();
// What the game's last scan of `target` for the player found, in the game's order: its hold AND its mounted equipment, as the
// game's scan window lists them (NN_Scanner, an NN_Inventory: SetProperty 0x4B7050 message 0x49 keeps the whole list, Update
// 0x4B6E30 fills a row for each item of the tab's dealer class - FillItemRow 0x47C740 is never told the mounted flag - five rows
// a page with a scroll bar); false: no scan of that target since the pass-through stood (the last scan was of another one). A scan
// stands until the next one, or until the player's ship leaves space (docked, destroyed, a load) or is another object
// (Install, every frame): object ids name one object only while it lives
bool Of(u32 target, std::vector<Good>& out);
// ... of the last one, whomever it was of: what the scan window that stands lists
const std::vector<Good>& Last();
} // namespace cargoscan
