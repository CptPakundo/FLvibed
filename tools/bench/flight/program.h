// What the flight HUD's drawing on the bench (tools\bench\flight\, `flbench core` in tools\bench\h2core.cpp) takes from the
// program, flbench.exe: this code is in HUD 2's reloadable library (build\bench\flbench_hud2.dll, tools\bench\core\), so these
// are the program's own functions, imported (core\exports.ps1 finds them); and where the program stands on the disk.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace archdress
{
struct Dress;
}
namespace benchsit
{
bool DressReadFor(const std::string& file, archdress::Dress& d, std::string& why); // situation.cpp DressRead
} // namespace benchsit
namespace classic
{
bool ReadFrame(const std::string& path, std::vector<uint32_t>& px, int& w, int& h); // classic\framestore.cpp
}

namespace flight
{
std::string ExeDir(); // the program's folder, build\bench\ (its last sign a \)
std::string Root();   // the FLvibed folder (its last sign a \)
bool ReadText(const std::string& path, std::string& text); // a file's bytes added to `text`; false: it does not open, or not read to its end
} // namespace flight
