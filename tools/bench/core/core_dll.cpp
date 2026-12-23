// FLvibed design bench - the entry of build\bench\flbench_hud2.dll (core_api.h): HUD 2's game-free core as the bench's
// reloadable library. Compiled with the five core sources (build.cmd bench; hot.cpp when one is saved) and linked against
// flbench.lib, the program's own exports (its draw kit and Log).
#include "core_api.h"
#include "../allocount.h"

#include <cstdlib>
#include <new>

// The library's operator new, counted in the program's tally (allocount.h); malloc as the CRT's own, delete unchanged.
void* operator new(size_t n)
{
    benchalloc::Count();
    if (void* p = malloc(n ? n : 1))
        return p;
    throw std::bad_alloc();
}

namespace flvtune // (tune.cpp)
{
int Count();
bool At(int i, const char** name, const char** file, int* line, float* written, float* value);
bool Set(int i, float v);
void Reset();
} // namespace flvtune
namespace benchh2 // (h2_lib.cpp: h2core.cpp)
{
int MainFlushed(int argc, char** argv);
int Held(const std::vector<std::string>& args, std::string& said);
}
namespace benchlive // (h2_lib.cpp)
{
bool ModelJson(const std::string& text, bool game, const std::string& install, const std::string& havePic, std::string& json, std::string& why);
bool ModelText(const std::string& text, bool game, std::string& out, std::string& why);
} // namespace benchlive

extern "C" __declspec(dllexport) const benchcore::Api* flbench_core()
{
    static const std::string layout = benchcore::LayoutText();
    static benchcore::Api api;
    api.version = benchcore::kApiVersion;
    api.size = static_cast<int>(sizeof(benchcore::Api));
    api.layout = layout.c_str();
    api.built = __DATE__ " " __TIME__;
    api.stepStart = &hud2::StepStart;
    api.step = &hud2::Step;
    api.relayout = &hud2::Relayout;
    api.kitTextPx = &hud2::KitTextPx;
    api.draw = &hud2::Draw;
    api.drawUnder = &hud2::DrawUnder;
    api.tuneCount = &flvtune::Count;
    api.tuneAt = &flvtune::At;
    api.tuneSet = &flvtune::Set;
    api.tuneReset = &flvtune::Reset;
    api.archSettle = &reticleview::Settle;
    api.archBuild = &reticleview::Build;
    api.archWanted = &hud2::ArchWanted;
    api.archFrame = &hud2::ArchBuild;
    api.h2Main = &benchh2::MainFlushed;
    api.h2Held = &benchh2::Held;
    api.liveJson = &benchlive::ModelJson;
    api.liveText = &benchlive::ModelText;
    return &api;
}
