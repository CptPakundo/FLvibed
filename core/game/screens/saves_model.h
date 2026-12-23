// FLvibed - the in-game save / load window's model (NN_LoadSave as a page of the HUD 2 page framework, audit 176_ U2): what the
// window holds and what the game's rules say about it now, as a plain value. The game's window stays where it is and does the work:
// its look is the skin's plate over it (core\ui\winplates.cpp family "loadsave", modules\hud\src\uiskin.cpp; the rows that fit their
// panel: modules\hud\src\skinlists.cpp), its controls stay built and hit-testable, and every choice is its own control
// (core\game\screens\saves_screen.cpp), so the game's handler 0x486CA0 runs every check it makes. Filled by saves_screen.cpp;
// nothing here calls the game.
#pragma once
#include "common.h"
#include "saves_rules.h"

#include <string>

namespace savesscreen
{
struct Model
{
    u32 root = 0;
    savesrules::State state;           // mode, rows, selection, the buttons' enabled bytes and shown bits, the confirm, the mode
    u32 button[savesrules::kButtons] = {}; // the window's own controls (+0x5AC + 4i)
    u32 close = 0;                     // the X (+0x1788)
    // The selected row (state.selected >= 0): its file (the record's CHARACTER_ID), its description (the entry's +0x18, what the
    // list shows and the save compares), and the record's +0x200 / +0x201 (the game's own saves: SAVE and DELETE off)
    std::string selectedFile;
    std::wstring selectedDescription;
    bool selectedProtected = false;
    // Save mode: the description edit (+0x1764, LoadSave_Edit2) and its text as typed; the confirm a SAVE would ask now
    bool hasEdit = false;
    std::wstring editText;
    int saveConfirm = 0; // savesrules::SaveConfirm: kOverwriteConfirm (IDS 1798) or none
};
} // namespace savesscreen
