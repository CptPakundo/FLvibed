// FLvibed - the one instance of HD Edition's choices (core\game\choices\table.h): the player's picks, the view made from them, and the
// way back when the game does not start with one. Who only asks: core\game\choices\choices.h.
#pragma once
#include "game/choices/view.h"

namespace chosen
{
// The view in force. Replaced whole by a change at run time; one handed out stays good.
const choices::View& View();
std::string FileFor(const char* name);

// The player's picks read and the view made from them: in the early stage (`early`), before RP8.dll's line; else with the whole
// start, when a library's line or name comes too late and those picks wait. Once a process.
void Begin(bool early);
// The whole start: the picks' section of the settings bus.
void Register();
// What a start's line of the log says of the choices.
std::string Line();
// The debug channels' `choices` (choices.cpp).
void Verb(int channel, const char* line, char* reply, size_t len);
// Each frame, after the game's own: a start with a new picture has run for a while and is known to work; the time its question waits; the
// display set up again once the last picture came back (`again`: the Display module's).
void Frame();
void OnSetUp(void (*again)());
// This start is the first with another display mode.
bool NewDisplay();
// The player's resolution as that start finds it: the game writes the size it is set up at into its options at once. It is held until he
// says that the picture is right, and SizeBack has it for the first display setup of a start that went back.
void KeepSize(int w, int h);
bool SizeBack(int& w, int& h);
// The game is ended by the player (its window closed, EXIT GAME): the start of a renderer that worked before did not fail, however
// early. A new one ended before it has run for a while still goes back: its picture may have been none.
void Ended();
} // namespace chosen
