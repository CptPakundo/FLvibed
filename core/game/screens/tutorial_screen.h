// FLvibed - the story's tutorial boxes said for the player who reads them (tutorial_model.h; the words modules\hud\data\tutorial.tsv): the
// keys and buttons bound now, the device in use, where the parts of the HUD that stands are, asked again while the box stands. HUD 2's box
// asks Now each frame (modules\hud\src\h2_ask.cpp); in the game's own window Frame writes the same words, buttons by their names. Nothing is
// asked while no box stands.
#pragma once
#include "tutorial_model.h"
#include "common.h"
#include "ui/hudspot.h"

#include <string>
#include <vector>

namespace tutorialscreen
{
struct Said
{
    std::vector<tutorial::Line> lines; // now
    std::vector<tutorial::Line> other; // ... with the other device in hand: a box that has room for both keeps its size at a switch
    std::wstring own;                  // the game's own words: what the box is, whatever is said of it
    u32 seq = 0;                       // moves on with each change of `lines` or `other`
};
// What HUD 2 says of itself while it is the HUD that stands (it hands these over as it comes and takes them back as it goes: modules\hud\src\
// hud2_entry.cpp Enter, Withdraw; as lbmod::drawn). None: the game's own HUD stands, and its own window shows the box
struct Hud2
{
    bool (*partAt)(const char* part, hudspot::Spot& out) = nullptr; // where a part stands now, by its name in the tutorial's words; false: it has none there
    bool (*draws)() = nullptr;                                      // it draws the question that stands and answers it
};
inline Hud2 hud2 = {};
// What the mission box that stands says; null: its words cannot be read. The same until the next call
const Said* Now(bool pad);
// A journal's text with those of its lines the table knows said the same way, buttons by their names (the LOG page: h2_docklog.cpp), and what tells
// that it may say another now
std::wstring Journal(const std::wstring& text, bool pad);
u32 JournalStamp(bool pad);
// Once a frame (core\game\coreframe.cpp): the game's own window, where that shows the box, kept to the same words
void Frame(bool pad);
// TEST ONLY (`uiskin popup words [own|told]`): the box's fingerprint, whether the table has it, what it says on both devices and where the
// parts stand; own: the game's words stay as they are (a picture's OLD), told: said again
std::string Report(const std::string& how);
} // namespace tutorialscreen
