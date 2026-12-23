// FLvibed design bench - HUD 2's new renderer's bench side in the reloadable library (hotcore, 9 Dec 2026: "HUD 2 changes and
// additions to not require a rebuild of the bench itself"). `flbench core` (tools\bench\h2core.cpp: a model from text, the
// renderer; tools\bench\flight\: its host, its plan rasterised) and the Live place's model and picture (live_model.h) are compiled HERE, beside the renderer
// (modules\hud\src\h2\*.cpp, build.cmd BENCH_CORE), not into flbench.exe: so the program includes no header of the renderer and
// a save of any of them (a panel, the painter's h2_paint.h, a new element file) is a reload of the library, never a build of the
// whole bench. The program reaches this file through the library's table only (core_api.h h2Main, h2Held, liveJson, liveText;
// core_proxy.cpp), handing text in and taking text out: no struct of the renderer crosses.
// What the drawing takes from the program (its own functions, imported): tools\bench\flight\program.h.
#include "../flight/program.h"

#include "../../../core/clock.h"
#include "../../../core/ui/hud2_kit.h"
#include "../../../modules/hud/src/arch_dress.h"
#include "../fldl_write.h"
#include "../flight/studies.h"
#include "../kitlist.h"
#include "../live_model.h"

#include <cstdint>
#include <string>
#include <vector>

#include "../h2core.cpp"

// ---- the library's entries for them (core_dll.cpp puts them in the table)
namespace benchh2
{
// `flbench core` whole, and `flbench models` (tools\bench\flight\models_sheet.cpp). The library has its own C runtime and so its own stdout buffer (/MT): written out before the program
// goes on, so the report is whole and in order whatever the program prints after it.
int MainFlushed(int argc, char** argv)
{
    const std::string verb = argc >= 2 ? argv[1] : "";
    const int code = verb == "models" ? flight::ModelsMain(argc, argv) : verb == "icons" ? flight::IconsMain(argc, argv) : Main(argc, argv);
    fflush(stdout), fflush(stderr);
    return code;
}
} // namespace benchh2
namespace benchlive
{
bool ModelJson(const std::string& text, bool game, const std::string& install, const std::string& havePic, std::string& json, std::string& why)
{
    Model md;
    if (!Read(text, game, md, why))
        return false;
    json = AsJson(md, install, havePic);
    return true;
}
bool ModelText(const std::string& text, bool game, std::string& out, std::string& why)
{
    Model md;
    if (!Read(text, game, md, why))
        return false;
    out = AsText(md);
    return true;
}
} // namespace benchlive
