// A draft of the live HUD editor taken further than the bench's picture: tried in the game's own frame (/api/looktry), and saved
// into the approved look files (/api/looksave). Both lay its lines into the approved file the same way (Whole), so what was tried
// is, byte for byte, what is saved. The draft's writer: placeset.h.
#pragma once
#include "placeset.h"

#include <string>

namespace looklive
{
// /api/looktry: the draft's look files, whole, in a held game world of this checkout (`flbench world`, its host started when none
// answers), and that world's next frame. The body's lines: `draft <name>`; `save <name>` (SaveG004, a fight); `press USER_<key>`
// (a window opened there: USER_INVENTORY; docked, HUD 2 draws its windows alone); `size <W>x<H>` (1920x1080); `view cockpit | third` (as it stands); `world <k>` (0); `instance <n>` (Instance); `back` (the approved looks
// again, the draft taken out). The answer is kept too: scratch\looktry\try.json, its picture try.png
benchplaces::Answer Try(const std::string& root, const std::string& body);
// the same for the window, whose server answers one request at a time: `flbench do looktry` run beside it; Tried says it runs, or
// gives the last try's kept answer (/api/looktried)
benchplaces::Answer TryBeside(const std::string& root, const std::string& install, const std::string& body);
benchplaces::Answer Tried(const std::string& root);
std::string TryFile(const std::string& root, const char* name); // scratch\looktry\<name>: try.png, its picture
// /api/looksave: the draft's look files written into the approved ones (modules\hud\data\looks\), each changed line with what it
// was and is a dated row of tools\bench\decided\live_presses.tsv, the draft's files gone with it. The body's lines: `draft
// <name>`, `part <look file>` (none: every one the draft changes), `word OW:<line>` (the line of docs\OWNER_WORDS.md that asks
// for it: needed unless `press`, the window's own button), `older` (needed when an approved line was changed after the draft was
// written over it, placeset.h Change::older: without it those lines are named and nothing is saved). Nothing is committed
benchplaces::Answer Save(const std::string& root, bool press, const std::string& body);
} // namespace looklive
