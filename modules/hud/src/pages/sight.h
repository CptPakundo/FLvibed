// FLvibed - the game's windows out of sight (the ground under HUD 2's menus, pagerun.h Ground): one way for every window, with or
// without a control of it shown in our page ("hosted": a mod's options page, whose controls must take the player's real clicks).
// Two looks at the screen are told apart from everything else the game does with a window:
//  - the DRAW: a part loses its drawn bit (+0x6C bit 1) for the game's UI pass alone and has it back right after, so the game's own
//    rules see the window as it is (its Options window counts a changed toggle only while that bit is set: UpdateDirty 0x4B1F30);
//  - the PICK under the pointer (exe::HitTest, the pick inside a capture, FLvibed's focus walk ui::Collect): every control of the
//    window loses its "can be picked" bit (+0x6C bit 3) while it is out. The game sets it once, as a control is made, and reads it
//    in the pick alone; a press through the control's own click (uiclick::Click) needs neither bit.
// No control is moved but a hosted one, and only if asked: a window moved as it opens loses its layout (docs\game\menus.md).
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace sight
{
struct Window
{
    u32 root, vt;
};
// Before the game's UI pass, every frame: these windows out of sight, any other given back.
void Step(const std::vector<Window>& out);
// Right after the pass: the drawn bits back.
void Drawn();
// `ctl`, a control somewhere in a window that is out, stays drawn and takes the pointer (with all it holds); `at` (x, y in the
// game's units, null: where it stands) puts it there by its own setter. Given back with its window, or by `on` false.
bool Host(u32 ctl, bool on, const float* at = nullptr);
bool Out(u32 root);        // this window is out of sight now
std::string Report();      // a line per window and per hosted control (the verb `page claim`)
} // namespace sight
