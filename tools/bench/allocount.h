// The design bench's allocation count (flbench only, never the game): flbench.exe's operator new (replay.cpp) and
// flbench_hud2.dll's (core\core_dll.cpp) each count here, the library through the program's export - both are /MT, each
// with its own operator new. `flbench replay` reads it around Step and Draw: the heap allocations a replayed frame makes.
#pragma once

namespace benchalloc
{
void Count();              // one allocation (the program's and the library's operator new)
unsigned long long News(); // allocations since the start
} // namespace benchalloc
