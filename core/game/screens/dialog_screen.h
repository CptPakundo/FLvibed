// FLvibed - the game's boxes that ask or say something, read and answered: NN_Confirm, NN_Exit, NN_Error, NN_Prompt, the "please wait"
// box and the mission message box (a cargo demand's form has its own read: missionbox_screen.h ReadDrop). One table says what each
// class calls its words and its buttons; HUD 2's one question box draws what is read here (modules\hud\src\h2_ask.cpp). The game's
// window stands and does the work: every answer is a press of its own button, so every check the game makes still runs (the
// confirm's parent->vt[0x5C](0x3006, answer), the exit's 0x4A7690 + callback + DestroyWindow, the error's clear of [0x66DC04]).
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace dialogscreen
{
struct Answer
{
    const char* button = nullptr; // the window's own control
    std::wstring word;            // its words ("" a button with none: the prompt's X)
};
struct Box
{
    int fam = -1;                    // the window's family (core\ui\winplates.h kFam*)
    std::wstring title;              // "" where its class has none
    std::vector<std::wstring> paras; // its text, an empty paragraph a blank line
    std::vector<Answer> answers;     // the buttons shown, in the game's order (the action first)
    bool edit = false;               // it has a field to type in (a server's password): the game's, which has the keyboard
    int typed = 0;                   // ... how many letters stand in it: never which
};
// The window's family is one of these classes (docs\game\multiplayer.md "Dialogs").
bool IsDialog(int fam);
// The window's words and its shown buttons. False: not such a window, or a word of it cannot be read: it stays the game's, whole.
bool Read(Box& b, u32 root);
// The box with answers that stands in the game's own look (an error, a confirm, an exit, a prompt with no field to type in: that one's keyboard is
// the game's; the mission box and the bar's offer have their own readers), its window; 0 none. `row`: which it is (question_rules.h Box)
u32 Standing(Box& b, int& row);
// One of its answers' controls, 0 not shown
u32 AnswerCtl(u32 root, const char* button);
// Its button pressed (the game's own click). False: it is not shown.
bool Press(u32 root, const char* button);
} // namespace dialogscreen
