// Text entry's reads and actions: text_screen.h. The focus [0x67C3AC] (exe::KeyFocus) is the edit's key-handler object at
// +0x498; the edit's fields: state +0x6C, caret +0x49C, selection +0x4A0 / +0x4A4, text entries of 12 bytes (a wide character
// first) +0x4C8 .. +0x4CC, case mode +0x50C, maximum +0x510 (docs\game "Save screen, chat field, load lists on
// the pad"; text_rules.h).
#include "text_screen.h"

#include "game/fl.h"
#include "game/space.h"
#include "flexe.h"
#include "hook.h"
#include "ui/ui.h"
#include "ui/winplates.h"

namespace textscreen
{
using namespace winplates;

constexpr u32 kHandler = 0x498, kCaret = 0x49C, kSelA = 0x4A0, kSelB = 0x4A4, kTextBegin = 0x4C8, kTextEnd = 0x4CC,
              kCase = 0x50C, kMax = 0x510, kCharSlot = 0xC8;
constexpr int kTextMax = 512; // a read stops there (the game's edits hold 30 .. a chat line)

u32 Focused()
{
    u32 focus = 0;
    if (!exe::KeyFocus.ok() || !R32(static_cast<u32>(exe::KeyFocus.get()), focus) || focus < kHandler)
        return 0;
    return focus - kHandler;
}

bool Read(Model& m)
{
    const u32 edit = Focused();
    if (!edit)
    {
        m = Model();
        return false;
    }
    ReadEdit(edit, m);
    return true;
}

bool ReadEdit(u32 edit, Model& m)
{
    m = Model();
    m.state.focus = edit != 0;
    if (!edit)
        return false;
    u32 vt = 0, charFn = 0;
    // a text edit: its character handler slot is the game's text-edit handler (fails closed: unresolved symbol = not one)
    if (!R32(edit, vt) || !vt || !R32(vt + kCharSlot, charFn) || !exe::TextEditChar.ok() || !exe::TextEditChar.is(charFn))
        return false;
    u32 caret = 0, a = 0, b = 0, begin = 0, end = 0, mode = 0, max = 0;
    u8 st = 0;
    if (!R8(edit + kState, st) || !R32(edit + kCaret, caret) || !R32(edit + kSelA, a) || !R32(edit + kSelB, b) ||
        !R32(edit + kTextBegin, begin) || !R32(edit + kTextEnd, end) || !R32(edit + kCase, mode) || !R32(edit + kMax, max))
        return false; // (a field not readable: not taken for a text edit)
    m.edit = edit, m.vt = vt;
    const char* name = ui::ControlName(edit);
    m.name = name ? name : "";
    m.secret = textrules::Secret(name);
    for (u32 p = begin; !m.secret && begin && p + 12 <= end && static_cast<int>(m.text.size()) < kTextMax; p += 12)
    {
        wchar_t c = 0;
        if (!RBytes(p, &c, sizeof(c)))
            break;
        m.text.push_back(c);
    }
    textrules::State& s = m.state;
    s.textEdit = true;
    s.shown = (st & 1) != 0;
    s.chars = begin && end >= begin ? static_cast<int>((end - begin) / 12) : 0;
    s.caret = static_cast<int>(caret);
    s.maxChars = static_cast<int>(max);
    s.caseMode = static_cast<int>(mode);
    s.selection = a != b;
    return true;
}

// ---- the actions: what a keyboard sends, through the game's key handler (fl::SendChar / fl::TapKey = exe::WinKey)
static int May(const void* model, int action)
{
    return textrules::ActionMay(static_cast<const Model*>(model)->state, action);
}
template <int kAction>
static int MayAction(const void* model, int)
{
    return May(model, kAction);
}
static bool SendCharacter(u32, int ch) { return fl::SendChar(static_cast<wchar_t>(ch)); } // the handler took it
static bool SendBackspace(u32, int)
{
    fl::TapKey(VK_BACK);
    return true;
}
static bool SendEnter(u32, int)
{
    fl::TapKey(VK_RETURN);
    return true;
}

#define TEXT_ACTION(id, name, fn)                                                                                                      \
    {id, name, nullptr, nullptr, MayAction<id>, nullptr, fn, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, nullptr, false, \
     screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kActions[] = {
    TEXT_ACTION(textrules::kChar, "char", SendCharacter),
    TEXT_ACTION(textrules::kBackspace, "backspace", SendBackspace),
    TEXT_ACTION(textrules::kEnter, "enter", SendEnter),
};
#undef TEXT_ACTION
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

bool Press(int action, int arg, const char** why)
{
    Model m;
    Read(m);
    const screens::ActionDesc* a = nullptr;
    for (const screens::ActionDesc& d : kActions)
        if (d.id == action)
            a = &d;
    if (!a)
    {
        *why = textrules::RefusalName(textrules::kNoAction);
        return false;
    }
    screens::Runner runner;
    screens::RunEnv env;
    env.multiplayer = space::Multiplayer(), env.root = m.edit;
    const screens::Outcome o = runner.Run(*a, &m, arg, env);
    if (o.result == screens::Result::Done)
    {
        *why = "";
        return true;
    }
    *why = o.result == screens::Result::Refused ? textrules::RefusalName(o.reason)
           : o.result == screens::Result::Failed ? "the edit did not take it"
                                                 : "no route";
    return false;
}

int Type(const std::wstring& s)
{
    int n = 0;
    const char* why = "";
    for (wchar_t c : s)
        n += Press(textrules::kChar, static_cast<int>(c), &why) ? 1 : 0;
    return n;
}
} // namespace textscreen
