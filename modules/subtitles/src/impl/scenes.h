// Which of the game's scene scripts a spoken line belongs to, and whether the player skipped that script: a scene the player skips
// takes what is being said with it (the maintainer, 21 Dec 2026: "making it disappear immediately once the cutscene is skipped").
// A script that ends by itself takes nothing: its line keeps its reading time, its voice cut short or not. A conversation is a row of
// scripts, a line each: a line still being read when the player skips the one after it goes too.
// The game's facts (Freelancer.exe, read in the disassembly, 21 Dec 2026; the same bytes in vanilla 1.1 and HD Edition but for which
// sequences the key may skip): its manager (exe::ThornScripts) keeps a list of sequences; a sequence plays its scripts one after the
// other, one at a time. Escape marks every sequence that may be skipped (exe::SceneKey 0x456840: +0x2E), and the sequence's next step
// (0x456150) tears its script down, whose first act is to stop the script's sounds (0x44ED00), and goes through those after it
// - each started and torn down at once - to the first that asks the player something; the manager's step (0x456650) frees a sequence
// played to its end in that same step. So what was skipped is known for sure only when the key's own call returns (Skipped below):
// by the next frame a skipped sequence and one that ended look the same.
#pragma once
#include "common.h"

namespace scenes
{
enum State : int
{
    kPlays = 0,
    kOver,    // it is not played any more
    kSkipped, // ... and the player skipped it
};
// the script of the scene that plays now and that Escape may skip (the newest, were there more); 0: none, or not readable
u32 Now();
// what became of a script Now() gave
State Of(u32 script);
// the key's own call has just marked what it skips: until Settled, a script that is over counts as skipped with it
void Skipped();
// each frame, after the lines were asked: the skip has been carried out (no marked sequence plays any more)
void Settled();
// does a line of a scene in this state go at once?
inline bool EndsLine(State s) { return s == kSkipped; }
// faults swallowed reading the game's list (the first is in the log)
int Faults();
} // namespace scenes
