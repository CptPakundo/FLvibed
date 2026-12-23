// FLvibed - text entry's page description (audit 176_ U7): Hosted, no window parked (Park::None: the edit is a control, found by
// the keyboard focus, not a window class, so the claim names no class), its actions what a keyboard sends to the focused edit
// (core\game\screens\text_screen.cpp, the game's key path in single player and multiplayer). The runtime stands only Page-kind
// pages (pagerun.cpp Desc), so listing this one changes nothing on the screen.
#include "text_page.h"

#include "../pagelist.h"
#include "game/screens/text_screen.h"

#include <new>

namespace textpage
{
using textscreen::Model;

static void Init(void* m) { new (m) Model(); }
static void Done(void* m) { static_cast<Model*>(m)->~Model(); }
static bool Read(void* model, u32) { return textscreen::Read(*static_cast<Model*>(model)); }

// Every field Visit names is read from the game's focus and edit: the model holds nothing of its own.
constexpr uint32_t kGameFields = 10;

static void Visit(const void* m, page::FieldVisitor& v)
{
    const Model& o = *static_cast<const Model*>(m);
    const textrules::State& s = o.state;
    v.Field("focus", s.focus);
    v.Field("textEdit", s.textEdit);
    v.Field("shown", s.shown);
    v.Field("chars", s.chars);
    v.Field("caret", s.caret);
    v.Field("maxChars", s.maxChars);
    v.Field("caseMode", s.caseMode);
    v.Field("selection", s.selection);
    v.Field("nextChar", static_cast<int>(textrules::CharEffectOf(s, false)));
    v.Text("text", o.text.c_str());
}

void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }

const page::HostedDesc kText = {
    {kId, "menus", page::Kind::Hosted, {nullptr, "UITextEdit (the keyboard focus)", nullptr, nullptr}, page::Park::None, page::Pause::None,
     nullptr, 0, nullptr, 0, textscreen::kActions, textscreen::kActionCount, nullptr, nullptr, 0, nullptr},
    {sizeof(Model), Init, Read, nullptr, Visit, nullptr, kGameFields, Done},
    View,
    {0, 0, 1, 1},
};
PAGE_REGISTER(kText);
} // namespace textpage
