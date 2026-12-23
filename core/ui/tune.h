// FLV_TUNE_F(name, value): a float constant of the interface's code that the design bench can change live (audit 321_
// section 6, unit B6: "constants in code become editable").
//
// In the game, the unit tests and every build but one it is exactly `constexpr float name = value;`: nothing is added
// to the DLL. In the bench's HUD 2 core library (build.cmd bench compiles tools\bench\core\'s sources with
// FLV_BENCH_TUNE) it is a reference to a slot the library keeps, registered under its name, file and line with the
// value written here: the bench's window lists it beside the layout numbers, a draw may change it (`layout
// tune.<name>@<file>:<line>=<value>`), and Keep writes a value back into this line's literal (tools\bench\keep.py),
// as a hand edit would.
//
// Use it for a constant the code reads at run time only (not in another constant expression, an array bound or a
// template argument: those fail to compile in the bench's build, which says so), one per line.
#pragma once

#ifdef FLV_BENCH_TUNE
namespace flvtune
{
// The slot of the constant at (file, line): made with `value` at its first call, the same one after (every translation
// unit that includes a header holding the constant gets the one slot). Defined in tools\bench\core\tune.cpp.
const float& Slot(const char* name, float value, const char* file, int line);
} // namespace flvtune
#define FLV_TUNE_F(name, value) static const float& name = ::flvtune::Slot(#name, value, __FILE__, __LINE__)
#else
#define FLV_TUNE_F(name, value) constexpr float name = value
#endif
