// FLvibed - the front end's pages' descriptions (audit 176_ U3): claimed by the main menu's and the load screen's classes, out of sight
// while HUD 2 stands for them (pagerun.cpp Ground; h2_menus.cpp draws them and answers for them), their actions the windows' own
// (core\game\screens\front_screen.cpp, borrowed; the front end runs outside a game). Claimed by nobody - HUD 2 cannot draw them - they are
// seen again under the skin's plates and the pad has its own screens (padmenus.cpp MainMenu, LoadFront).
#include "front_page.h"

#include "../../h2_menus.h"
#include "../pagelist.h"
#include "game/screens/front_screen.h"

#include <new>

namespace frontpage
{
using frontscreen::LoadModel;
using frontscreen::MainModel;

static void InitMain(void* m) { new (m) MainModel(); }
static void DoneMain(void* m) { static_cast<MainModel*>(m)->~MainModel(); }
static bool ReadMain(void* model, u32 root) { return frontscreen::ReadMain(*static_cast<MainModel*>(model), root); }
static void InitLoad(void* m) { new (m) LoadModel(); }
static void DoneLoad(void* m) { static_cast<LoadModel*>(m)->~LoadModel(); }
static bool ReadLoad(void* model, u32 root) { return frontscreen::ReadLoad(*static_cast<LoadModel*>(model), root); }

// Every field Visit names is read from the window itself: the models hold nothing of their own yet.
constexpr uint32_t kMainFields = 2 * frontrules::kMainButtons;
constexpr uint32_t kLoadFields = 3 + 2 * frontrules::kLoadButtons + 1;

static void VisitMain(const void* m, page::FieldVisitor& v)
{
    const MainModel& o = *static_cast<const MainModel*>(m);
    for (int i = 0; i < frontrules::kMainButtons; ++i)
    {
        char name[24];
        snprintf(name, sizeof(name), "shown_%s", frontrules::ActionName(frontrules::kNewGame + i));
        v.Field(name, o.state.shown[i]);
        snprintf(name, sizeof(name), "enabled_%s", frontrules::ActionName(frontrules::kNewGame + i));
        v.Field(name, o.state.enabled[i]);
    }
}

static void VisitLoad(const void* m, page::FieldVisitor& v)
{
    const LoadModel& o = *static_cast<const LoadModel*>(m);
    v.Field("rows", o.state.rows);
    v.Field("selected", o.state.selected);
    v.Field("asking", o.state.asking);
    for (int i = 0; i < frontrules::kLoadButtons; ++i)
    {
        char name[16];
        snprintf(name, sizeof(name), "shown%d", i);
        v.Field(name, o.state.shown[i]);
        snprintf(name, sizeof(name), "enabled%d", i);
        v.Field(name, o.state.enabled[i]);
    }
    const std::wstring file(o.selectedFile.begin(), o.selectedFile.end()); // (a CHARACTER_ID: a file name in ASCII)
    v.Text("file", file.c_str());
}

void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }

const page::DialogDesc kMainMenu = {
    {kMainId, "menus", page::Kind::Dialog, {frontscreen::kMainClass, "MainMenu", h2menus::Takes, nullptr}, page::Park::Sight, page::Pause::None,
     nullptr, 0, nullptr, 0, frontscreen::kMainActions, frontscreen::kMainActionCount, nullptr, nullptr, 0, nullptr},
    {sizeof(MainModel), InitMain, ReadMain, nullptr, VisitMain, nullptr, kMainFields, DoneMain},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kMainMenu);

const page::DialogDesc kFrontLoad = {
    {kLoadId, "menus", page::Kind::Dialog, {frontscreen::kLoadClass, "CharacterSelect", h2menus::Takes, nullptr}, page::Park::Sight,
     page::Pause::None, nullptr, 0, nullptr, 0, frontscreen::kLoadActions, frontscreen::kLoadActionCount, nullptr, nullptr, 0, nullptr},
    {sizeof(LoadModel), InitLoad, ReadLoad, nullptr, VisitLoad, nullptr, kLoadFields, DoneLoad},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kFrontLoad);
} // namespace frontpage
