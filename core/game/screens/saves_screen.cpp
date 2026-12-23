// The in-game save / load window's reads and actions: saves_screen.h. The fields (NN_LoadSave; read 17 Nov 2026 in 0x486CA0,
// 0x487CB0, 0x487550, HDE 0.7.1): +0x334 the mode, +0x338 the confirm state, +0x344 / +0x348 the rows (0x24-byte entries: +0 the
// record, its CHARACTER_ID first and its flags at +0x200 / +0x201; +0x18 the description), +0x5AC + 4i the five buttons, +0x5D4 + i
// their enabled bytes, +0xE80 the rows held, +0xE88 the selection, +0x1764 the description edit (save mode: its 12-byte entries at
// +0x4C8 / +0x4CC, the character first; 0x57C2C0 copies at most 30), +0x1788 the X.
#include "saves_screen.h"

#include "game/menu.h"
#include "game/room.h"
#include "game/space.h"
#include "flexe.h"
#include "hook.h"
#include "ui/winplates.h"

namespace savesscreen
{
using namespace winplates;

constexpr u32 kMode = 0x334, kConfirm = 0x338, kRowsBegin = 0x344, kRowsEnd = 0x348, kButtonsAt = 0x5AC, kEnabledAt = 0x5D4,
              kRowsHeld = 0xE80, kSelected = 0xE88, kEdit = 0x1764, kCloseAt = 0x1788, kEntry = 0x24;
constexpr int kDescriptionMax = 30; // 0x487550 reads the edit with 0x57C2C0(buffer, 0x1F): 30 characters and the end
const hk::Sym* const kClass = &exe::VtGameLoadScreen;

static bool IsLoadSave(u32 root)
{
    u32 vt = 0;
    return root && R32(root, vt) && exe::VtGameLoadScreen.is(vt);
}

// A wide string of at most `max` characters at `at` (0: empty); false on a read that faults.
static bool WideAt(u32 at, int max, std::wstring& out)
{
    out.clear();
    if (!at)
        return true;
    for (int i = 0; i < max; ++i)
    {
        wchar_t c = 0;
        if (!RBytes(at + 2 * i, &c, sizeof(c)))
            return false;
        if (!c)
            break;
        out.push_back(c);
    }
    return true;
}

bool Read(Model& m, u32 root)
{
    m = Model();
    if (!IsLoadSave(root))
        return false;
    m.root = root;
    savesrules::State& s = m.state;
    u32 mode = 0, confirm = 0, held = 0, sel = 0, begin = 0, end = 0;
    if (!R32(root + kMode, mode) || !R32(root + kConfirm, confirm) || !R32(root + kRowsHeld, held) || !R32(root + kSelected, sel) ||
        !R32(root + kRowsBegin, begin) || !R32(root + kRowsEnd, end) || !R32(root + kCloseAt, m.close))
        return false;
    s.mode = static_cast<int>(mode), s.confirm = static_cast<int>(confirm), s.rows = static_cast<int>(held);
    s.selected = static_cast<int>(sel);
    for (int i = 0; i < savesrules::kButtons; ++i)
    {
        u8 on = 0;
        if (!R32(root + kButtonsAt + 4 * i, m.button[i]) || !R8(root + kEnabledAt + i, on))
            return false;
        s.enabled[i] = on != 0;
        s.shown[i] = m.button[i] && Shown(m.button[i]);
    }
    s.closeShown = m.close && Shown(m.close);
    s.singlePlayer = !space::Multiplayer();
    // the selected row (the game's own range: a selection inside the entries)
    const int entries = begin && end > begin ? static_cast<int>((end - begin) / kEntry) : 0;
    if (s.selected >= 0 && s.selected < entries)
    {
        const u32 entry = begin + kEntry * static_cast<u32>(s.selected);
        u32 record = 0, desc = 0;
        u8 f0 = 0, f1 = 0;
        if (!R32(entry, record) || !R32(entry + 0x18, desc) || !WideAt(desc, 64, m.selectedDescription))
            return false;
        char id[64] = {};
        if (record && RBytes(record, id, sizeof(id) - 1))
            m.selectedFile = id;
        m.selectedProtected = record && R8(record + 0x200, f0) && R8(record + 0x201, f1) && (f0 || f1);
    }
    // save mode: the description as typed (0x487550 compares it with the selected row's before the empty text takes its template)
    u32 edit = 0;
    if (R32(root + kEdit, edit) && edit)
    {
        u32 b = 0, e = 0;
        m.hasEdit = R32(edit + 0x4C8, b) && R32(edit + 0x4CC, e);
        for (u32 p = b; m.hasEdit && b && p + 12 <= e && static_cast<int>(m.editText.size()) < kDescriptionMax; p += 12)
        {
            wchar_t c = 0;
            if (!RBytes(p, &c, sizeof(c)))
                break;
            m.editText.push_back(c);
        }
    }
    m.saveConfirm = savesrules::SaveConfirm(s.selected != -1, m.selectedDescription == m.editText);
    return true;
}

u32 Open() { return menu::LoadSaveScreen(); }

// ---- the actions: the window's own controls
static int AccessViolation(unsigned long code)
{
    return code == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

// A row's select, exactly as the window's list sends it (the list's click: vt[0x5C](0xF001, 0, row)); 0x486CA0 range-checks the
// row, writes +0xE88 / +0x1744 and calls 0x487CB0 (the info panel, the buttons' enabled bytes and, in save mode, the edit's text).
static bool SelectRow(u32 root, int row)
{
    typedef u32(__thiscall * ScreenMsgFn)(u32, u32, u32, u32);
    __try
    {
        reinterpret_cast<ScreenMsgFn>((*reinterpret_cast<void***>(root))[0x5C / 4])(root, 0xF001, 0, static_cast<u32>(row));
        return true;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}

// The window's control for an action (0 none): a button by its slot, or the X.
static u32 ControlOf(u32 root, int action)
{
    u32 ctl = 0;
    const int b = savesrules::ButtonOf(action);
    if (b >= 0)
        R32(root + kButtonsAt + 4 * b, ctl);
    else if (action == savesrules::kClose)
        R32(root + kCloseAt, ctl);
    return ctl;
}

static int May(const void* model, int action, int arg)
{
    return savesrules::ActionMay(static_cast<const Model*>(model)->state, action, arg);
}
template <int kAction>
static int MayAction(const void* model, int arg)
{
    return May(model, kAction, arg);
}
template <int kAction>
static bool Control(u32 root, int arg)
{
    if (!IsLoadSave(root))
        return false;
    if constexpr (kAction == savesrules::kSelect)
        return SelectRow(root, arg);
    else
    {
        const u32 c = ControlOf(root, kAction);
        return c && uiclick::Click(c);
    }
}

#define SAVES_ACTION(id, name)                                                                                                       \
    {id, name, nullptr, nullptr, MayAction<id>, nullptr, Control<id>, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, \
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kActions[] = {
    SAVES_ACTION(savesrules::kSelect, "select"), SAVES_ACTION(savesrules::kLoad, "load"),         SAVES_ACTION(savesrules::kSave, "save"),
    SAVES_ACTION(savesrules::kDelete, "delete"), SAVES_ACTION(savesrules::kMainMenu, "mainmenu"), SAVES_ACTION(savesrules::kResume, "resume"),
    SAVES_ACTION(savesrules::kClose, "close"),
};
#undef SAVES_ACTION
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

bool Press(int action, int arg, const char** why)
{
    *why = "save / load window not open";
    const u32 root = Open();
    Model m;
    if (!root || !Read(m, root))
        return false;
    const screens::ActionDesc* a = nullptr;
    for (const screens::ActionDesc& d : kActions)
        if (d.id == action)
            a = &d;
    *why = "no such action";
    if (!a)
        return false;
    screens::Runner runner;
    screens::RunEnv env;
    env.multiplayer = !m.state.singlePlayer, env.root = root;
    const screens::Outcome o = runner.Run(*a, &m, arg, env);
    if (o.result == screens::Result::Done)
    {
        *why = "";
        return true;
    }
    *why = o.result == screens::Result::Refused ? savesrules::RefusalName(o.reason) : "control not clickable";
    return false;
}
} // namespace savesscreen
