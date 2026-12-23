// FLvibed - the bench's detectors of causes outside the picture (bench v2 unit B9, audit 321_ sections 4 and 9, 343_; TEST ONLY):
// core\host\faultwatch.cpp. A game started with FLVIBED_FAULTWATCH=1 beside FLVIBED_TEST=1 and FLVIBED_BACKGROUND=1 (the bench's
// runner, tools\bench\engine\b9_faults.ps1) records what no picture shows: frames over their budget and the game thread's stack
// while they last (T6), FLvibed's file reads and waits on the game's thread, every FLvibed thread held on request (a worker the game's
// thread waits for), and the cursor's target written by one owner and dropped by another before the game read it (T9). A player's
// game never has these variables: every function here does nothing then.
#pragma once

namespace faultwatch
{
bool On();          // this process records faults (read once)
void Start();       // from focus::Start (DllMain), after engine::Start: the import taps in FLvibed's own image, the watchdog
void FrameEnd();    // the game's frame timer is about to run: the frame that ran has ended (the game's thread)
void FrameBegin();  // the frame timer's hold is over (core\host\engine.h): a frame begins
void UiPass();      // the frame's interface pass ran (a load's frames have none: router.cpp "the load's frame")
void VerbBegin();   // a debug verb runs (core\host\commands.cpp): what it reads is the harness's, marked as such
void VerbEnd();
// The cursor's target (core\host\dimouse.cpp): kind 0 MoveTo, 1 ReleaseTarget, 2 MoveBy; `caller` its return address.
void FocusWrite(int kind, const void* caller, float x, float y);
void FocusRead();   // the game read the cursor while a target stood (the target applied)
void Command(const char* args, char* reply, size_t len); // the `faultwatch` verb
} // namespace faultwatch
