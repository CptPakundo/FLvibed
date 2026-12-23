// FLvibed - the in-game save / load window's page description (audit 176_ U2): claimed by NN_LoadSave's class, out of sight while HUD 2 stands
// for it (pagerun.cpp Ground; h2_menus.cpp draws it and answers for it), its actions the window's own controls
// (core\game\screens\saves_screen.cpp, borrowed; the window exists in single player only). Claimed by nobody - HUD 2 cannot draw it - the
// window is seen again under the skin's plate and the pad has its own screens (padmenus.cpp LoadGame, Save).
#include "saves_page.h"

#include "../../h2_menus.h"
#include "../pagelist.h"
#include "game/screens/saves_screen.h"

#include <new>

namespace savespage
{
using savesscreen::Model;

static void Init(void* m) { new (m) Model(); }
static void Done(void* m) { static_cast<Model*>(m)->~Model(); }
static bool Read(void* model, u32 root) { return savesscreen::Read(*static_cast<Model*>(model), root); }

// Every field Visit names is read from the window itself (3 + 2 per button + 5): the model holds nothing of its own yet.
constexpr uint32_t kWindowFields = 3 + 2 * savesrules::kButtons + 5;

static void Visit(const void* m, page::FieldVisitor& v)
{
    const Model& o = *static_cast<const Model*>(m);
    v.Field("mode", o.state.mode);
    v.Field("rows", o.state.rows);
    v.Field("selected", o.state.selected);
    for (int i = 0; i < savesrules::kButtons; ++i)
    {
        char name[16];
        snprintf(name, sizeof(name), "enabled%d", i);
        v.Field(name, o.state.enabled[i]);
        snprintf(name, sizeof(name), "shown%d", i);
        v.Field(name, o.state.shown[i]);
    }
    v.Field("confirm", o.state.confirm);
    v.Field("protected", o.selectedProtected);
    v.Text("description", o.selectedDescription.c_str());
    v.Text("edit", o.editText.c_str());
    v.Field("saveConfirm", o.saveConfirm);
}

void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }

const page::DialogDesc kSaves = {
    {kId, "menus", page::Kind::Dialog, {savesscreen::kClass, "NN_LoadSave", h2menus::Takes, nullptr}, page::Park::Sight, page::Pause::None, nullptr, 0,
     nullptr, 0, savesscreen::kActions, savesscreen::kActionCount, nullptr, nullptr, 0, nullptr},
    {sizeof(Model), Init, Read, nullptr, Visit, nullptr, kWindowFields, Done},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kSaves);
} // namespace savespage
