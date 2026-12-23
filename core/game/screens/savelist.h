// FLvibed - the game's saves as its own windows list them, with none of those windows open: the client's store (exe::SaveList), read as the
// game's load / save window reads it (docs\game\menus.md "The save list needs no window": 235 rows equal line by line, 12 Nov 2026).
// The one reader of it: the load and save pages, CONTINUE, the verb `menuprobe`. Reads only; nothing here calls the game.
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace savelist
{
struct Row
{
    uintptr_t at = 0;                      // the game's record
    std::string file;                      // its CHARACTER_ID, "SaveC701.fl"
    bool hidden = false, autosave = false; // Restart.fl, never listed; AutoSave.fl: no save over it, no delete
    std::wstring desc, time;               // as the window's two columns say them
    unsigned long long stamp = 0;          // the time itself (a FILETIME, local): which is the newer
    u32 system = 0, rank = 0, credits = 0, ship = 0, descIds = 0;
    std::wstring name; // the pilot's own (a multiplayer server's characters are told apart by it: mpchars_screen.h)
    u32 base = 0; // the base it was saved on, 0 in space (seen 20 Dec 2026: the autosave's is the id of the base it was docked at)
};
// Every record, the hidden one too, in the store's order (the newest first)
std::vector<Row> Records();
// The rows the window shows: no hidden one, at most kRowsMost
constexpr size_t kRowsMost = 0x100;
std::vector<Row> Rows();
// A number that changes when the list does (a save made, deleted or written over): what asks for Rows again. It reads no text
unsigned long long Stamp();
const Row* Find(const std::vector<Row>& rows, const std::string& file); // (its case and its ".fl" do not matter)
bool SameFile(const std::string& a, const std::string& b);
std::wstring SystemName(u32 system);
} // namespace savelist
