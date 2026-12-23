// FLvibed - which handler each pad press reached (bench v2 unit B9, rule T8 of audit 321_ section 4; 343_; TEST ONLY): the pad's frame
// (controller.cpp PadRest) names the one owner its dispatch gave the frame to, and the game's window manager's state beside it. Armed only
// by the debug verb `inputtrace` (the test switch's channel): unarmed, Frame returns at its first test and nothing is kept. The bench's
// judge (tools\bench\engine\b9_judge.py) finds a press that reached an owner other than the one the screen settled on while the game had
// already announced the change (audit 313_: the D-pad's right dropped a mine under an INVENTORY on its way).
#pragma once
#include "common.h"

#include <istream>
#include <string>

namespace inputtrace
{
// The owners of a pad frame (PadRest's branches), in the record by name.
enum Owner
{
    kNone,       // no branch ran (no pad frame)
    kFluf,       // a FLUF window drives the pad
    kMenus,      // padmenus (main menu, pause, load, save, death, confirm)
    kScreens,    // padbases and the generic focus (docked, a window over flight, the menu screens)
    kFlight,     // the flight dispatch (UpdateSpace)
    kFlightHeld, // flight with the dispatch held (a NeuroNet window between tabs or on its way): no ship control
    kView,       // flight, View closing a NeuroNet window the mode has not read yet
    kCutscene,
};

bool Armed();
// Once a pad frame, after its dispatch: the owner, the buttons pressed this frame (edges), the window manager's open command
// (core\game\nnwin.h OpenCommand) and its slide, the frame's mode name.
void Record(int owner, u32 pressed, int nnOpen, bool nnBusy, const char* mode);
// `inputtrace on | stop <file in EXE\> | state`
std::string Command(std::istream& in);
} // namespace inputtrace
