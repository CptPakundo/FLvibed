// FLvibed - the pause menu's page description (audit 176_ U1): claimed by NN_Pause's class, out of sight while HUD 2 stands for it
// (pagerun.cpp Ground; h2_menus.cpp draws it and answers for it), its actions the window's own buttons
// (core\game\screens\pause_screen.cpp, borrowed in single player and multiplayer). Claimed by nobody - HUD 2 cannot draw it - the window is
// seen again under the skin's plate and the pad has its own screen (padmenus.cpp Pause), whose B is the Escape path's code 1.
#include "pause_page.h"

#include "../../h2_menus.h"
#include "../pagelist.h"
#include "game/screens/pause_screen.h"

#include <new>

namespace pausepage
{
using pausescreen::Model;

static void Init(void* m) { new (m) Model(); }
static void Done(void* m) { static_cast<Model*>(m)->~Model(); }
static bool Read(void* model, u32 root) { return pausescreen::Read(*static_cast<Model*>(model), root); }

static void Visit(const void* m, page::FieldVisitor& v)
{
    const Model& o = *static_cast<const Model*>(m);
    v.Field("slots", o.n);
    for (int i = 0; i < o.n; ++i)
    {
        char name[16];
        snprintf(name, sizeof(name), "code%d", i);
        v.Field(name, o.code[i]);
        snprintf(name, sizeof(name), "word%d", i);
        v.Text(name, o.word[i].c_str());
    }
    v.Field("singlePlayer", o.singlePlayer);
    v.Field("saveAllowed", o.saveAllowed);
    v.Field("asBuilt", o.asBuilt);
}

void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }

const page::DialogDesc kPause = {
    {kId, "menus", page::Kind::Dialog, {pausescreen::kClass, "NN_Pause", h2menus::Takes, nullptr}, page::Park::Sight, page::Pause::None, nullptr, 0,
     nullptr, 0, pausescreen::kActions, pausescreen::kActionCount, nullptr, nullptr, 0, nullptr},
    {sizeof(Model), Init, Read, nullptr, Visit, nullptr, pauserules::kSlots, Done},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kPause);
} // namespace pausepage
