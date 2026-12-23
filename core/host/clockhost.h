// FLvibed - the bench's virtual clock in the host (bench v2 unit B2 step 2, audit 321_ section 2.3, 326_ section 4.3; TEST ONLY):
// core\host\clockhost.cpp. The one state of core\clock_virtual.h for the whole process. Started by the bench (the silent engine,
// core\host\engine.h on its lane, or the debug verb `wallclock`), every wall reading of FLvibed (core\clock.h flclock::Wall*, the
// host's and the logic's) answers from it, and with `gameImports` the game's modules' imported clock calls on the game's thread
// too; it moves one fixed step per frame the game runs (the frame timer's hook and the modal frames call Frame). A player's
// game never starts it: Start refuses without the test switch, and stopped, every reading is the real call's.
#pragma once

namespace clockhost
{
// From now on the wall readings answer from the virtual clock, one `stepSec` per Frame (refused, false: no test switch, a step
// outside 1 ms .. 1 s). gameImports: also the game modules' GetTickCount, GetTickCount64, QueryPerformanceCounter and
// timeGetTime imports (each module of the game's folder but FLvibed's own, patched once and for good; off, they answer the real
// call). `why` names the caller in the log.
bool Start(double stepSec, bool gameImports, const char* why);
void Stop();      // the real clocks again (stamps taken in virtual time are then from another clock: a test's end)
bool On();
void Frame();     // one game frame begins: + one step (nothing while stopped). The game's thread only.
// The state for a verb's reply: on, step, steps, virtual ms, the patched imports, the spin guard.
void Describe(char* out, size_t len);
// The `wallclock` verb: virtual [fps] [imports] | off | state.
void Command(const char* args, char* reply, size_t len);
} // namespace clockhost
