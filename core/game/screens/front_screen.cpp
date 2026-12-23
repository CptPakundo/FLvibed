// The front end's main menu and load screen (character select): front_screen.h. The fields (docs\game\menus.md "Main menu, load
// screens, pause menu"; the load screen's handler 0x56C360 read 17 Nov 2026, audit 176_ U3): the main menu's buttons are unnamed
// front buttons whose mouse handler is 0x5664A0 (exe::MainMenuButtonClick), +0xEC the id, +0xE6 enabled, +0x6C bit 0 shown, +4 the
// menu; the load screen +0xC8 LoadCharacter, +0xCC DeleteCharacter (each +0x498 enabled, +0x4A4 the id), +0xD8 the names list (vt
// 0x5E5CB4: +0x8A4 rows, +0x8AC selected, +0x8C the rows' CHARACTER_IDs, +0x48C the row objects, vt[0x10] their item id), +0x318 the
// delete question standing (0x56C360's 0x3002 sets it and hides the list and the buttons).
#include "front_screen.h"

#include "flexe.h"
#include "game/menu.h"
#include "game/session.h"
#include "game/room.h"
#include "hook.h"
#include "ui/winplates.h"

namespace frontscreen
{
using namespace winplates;

constexpr u32 kMainEnabled = 0xE6, kLoadButtonAt = 0xC8, kDeleteButtonAt = 0xCC, kListAt = 0xD8, kAsking = 0x318,
              kButtonEnabled = 0x498, kButtonId = 0x4A4, kListRows = 0x8A4, kListSelected = 0x8AC, kListIds = 0x8C, kListRowObjects = 0x48C;
const hk::Sym* const kMainClass = &exe::VtMainMenu;
const hk::Sym* const kLoadClass = &exe::VtLoadScreen;

static bool IsClass(u32 obj, hk::Sym& vt)
{
    u32 v = 0;
    return obj && R32(obj, v) && vt.is(v);
}

bool ReadMain(MainModel& m, u32 root)
{
    m = MainModel();
    if (!IsClass(root, exe::VtMainMenu))
        return false;
    m.root = root;
    for (int i = 0; i < frontrules::kMainButtons; ++i)
    {
        const u32 b = session::MainMenuButton(frontrules::kMainIds[i]); // a shown button with the menu's mouse handler and this id
        u32 parent = 0;
        u8 on = 0;
        if (!b)
            continue;
        if (!R32(b + 4, parent) || !R8(b + kMainEnabled, on))
            return false;
        if (parent != root)
            continue;
        m.button[i] = b;
        m.state.shown[i] = true;
        m.state.enabled[i] = on != 0;
    }
    return true;
}

u32 OpenMain() { return session::MainMenuRoot(); }

bool ReadLoad(LoadModel& m, u32 root)
{
    m = LoadModel();
    if (!IsClass(root, exe::VtLoadScreen))
        return false;
    m.root = root;
    frontrules::LoadState& s = m.state;
    u32 rows = 0, sel = 0;
    u8 asking = 0;
    if (!R32(root + kListAt, m.list) || !IsClass(m.list, exe::VtFrontList) || !R32(m.list + kListRows, rows) || !R32(m.list + kListSelected, sel) ||
        !R8(root + kAsking, asking) || !R32(root + kLoadButtonAt, m.button[frontrules::kLoadCharacter]) ||
        !R32(root + kDeleteButtonAt, m.button[frontrules::kDeleteCharacter]))
        return false;
    s.rows = static_cast<int>(rows), s.selected = static_cast<int>(sel), s.asking = asking != 0;
    // MainMenu: by its name, a child of this screen (as the pad's back found it)
    const u32 back = uiclick::FindVisible("MainMenu");
    u32 parent = 0;
    if (back && R32(back + 4, parent) && parent == root)
        m.button[frontrules::kBackButton] = back;
    for (int i = 0; i < frontrules::kLoadButtons; ++i)
    {
        u8 on = 0;
        if (!m.button[i])
            continue;
        if (!R8(m.button[i] + kButtonEnabled, on))
            return false;
        s.shown[i] = Shown(m.button[i]);
        s.enabled[i] = on != 0;
    }
    if (s.selected >= 0 && s.selected < s.rows)
    {
        u32 id = 0;
        char file[64] = {};
        if (R32(m.list + kListIds + 4 * static_cast<u32>(s.selected), id) && id && RBytes(id, file, sizeof(file) - 1))
            m.selectedFile = file;
    }
    return true;
}

// While its delete question stands the screen hides its buttons (0x56C360's 0x3002), so session::CharSelect (a shown LoadCharacter) sees
// none: the screen then still counts as open, by LoadCharacter shown or not and the question's byte +0x318.
u32 OpenLoad()
{
    if (const u32 cs = session::CharSelect())
        return cs;
    const u32 button = uiclick::Find("LoadCharacter");
    u32 screen = 0;
    u8 asking = 0;
    return button && R32(button + 4, screen) && IsClass(screen, exe::VtLoadScreen) && R8(screen + kAsking, asking) && asking ? screen : 0;
}

// ---- the actions: the windows' own controls
static int AccessViolation(unsigned long code)
{
    return code == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

typedef u32(__thiscall* ScreenMsgFn)(u32, u32, u32, u32);
typedef u32(__thiscall* RowGetFn)(u32);

// A row's select, exactly as the list's click (0x5A2710) does it: the selection +0x8AC, then the screen's 0xF001 with the row's item
// id (0x56C360 range-checks the row and enables LoadCharacter / DeleteCharacter).
static bool SelectRow(u32 root, int row)
{
    u32 list = 0, rowObj = 0;
    if (!R32(root + kListAt, list) || !IsClass(list, exe::VtFrontList) || !R32(list + kListRowObjects + 4 * static_cast<u32>(row), rowObj) ||
        !IsClass(rowObj, exe::VtListRow))
        return false;
    __try
    {
        Mem<u32>(list + kListSelected) = static_cast<u32>(row);
        const u32 item = reinterpret_cast<RowGetFn>((*reinterpret_cast<void***>(rowObj))[0x10 / 4])(rowObj);
        reinterpret_cast<ScreenMsgFn>((*reinterpret_cast<void***>(root))[0x5C / 4])(root, 0xF001, item, static_cast<u32>(row));
        return true;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}

// The load: the message LoadCharacter's release sends (0x59A3D0: the parent's 0x3004 with the button's id +0x4A4), as menu::Load does.
static bool LoadMessage(u32 root)
{
    u32 load = 0, id = 0;
    if (!R32(root + kLoadButtonAt, load) || !load || !R32(load + kButtonId, id))
        return false;
    __try
    {
        reinterpret_cast<ScreenMsgFn>((*reinterpret_cast<void***>(root))[0x5C / 4])(root, 0x3004, id, 0);
        return true;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}

static bool ClickControl(u32 ctl) { return ctl && uiclick::Click(ctl); }

template <int kAction>
static int MainMayAction(const void* model, int)
{
    return frontrules::MainMay(static_cast<const MainModel*>(model)->state, kAction);
}
template <int kAction>
static bool MainControl(u32 root, int)
{
    std::string what;
    return IsClass(root, exe::VtMainMenu) && menu::ClickMainButton(frontrules::kMainIds[frontrules::MainSlotOf(kAction)], &what);
}
template <int kAction>
static int LoadMayAction(const void* model, int arg)
{
    return frontrules::LoadMay(static_cast<const LoadModel*>(model)->state, kAction, arg);
}
template <int kAction>
static bool LoadControl(u32 root, int arg)
{
    if (!IsClass(root, exe::VtLoadScreen))
        return false;
    if constexpr (kAction == frontrules::kSelect)
        return SelectRow(root, arg);
    else if constexpr (kAction == frontrules::kLoad)
        return LoadMessage(root);
    else
    {
        LoadModel m;
        return ReadLoad(m, root) && ClickControl(m.button[frontrules::LoadButtonOf(kAction)]);
    }
}

#define FRONT_ACTION(id, name, may, control)                                                                                     \
    {id, name, nullptr, nullptr, may<id>, nullptr, control<id>, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, \
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kMainActions[] = {
    FRONT_ACTION(frontrules::kNewGame, "newgame", MainMayAction, MainControl),
    FRONT_ACTION(frontrules::kLoadGame, "loadgame", MainMayAction, MainControl),
    FRONT_ACTION(frontrules::kMultiplayer, "multiplayer", MainMayAction, MainControl),
    FRONT_ACTION(frontrules::kOptions, "options", MainMayAction, MainControl),
    FRONT_ACTION(frontrules::kExit, "exit", MainMayAction, MainControl),
};
const int kMainActionCount = sizeof(kMainActions) / sizeof(kMainActions[0]);
const screens::ActionDesc kLoadActions[] = {
    FRONT_ACTION(frontrules::kSelect, "select", LoadMayAction, LoadControl),
    FRONT_ACTION(frontrules::kLoad, "load", LoadMayAction, LoadControl),
    FRONT_ACTION(frontrules::kDelete, "delete", LoadMayAction, LoadControl),
    FRONT_ACTION(frontrules::kBack, "back", LoadMayAction, LoadControl),
};
const int kLoadActionCount = sizeof(kLoadActions) / sizeof(kLoadActions[0]);
#undef FRONT_ACTION

static bool Run(const screens::ActionDesc* table, int count, int action, int arg, const void* model, u32 root, const char** why)
{
    const screens::ActionDesc* a = nullptr;
    for (int i = 0; i < count; ++i)
        if (table[i].id == action)
            a = &table[i];
    *why = "no such action";
    if (!a)
        return false;
    screens::Runner runner;
    screens::RunEnv env;
    env.multiplayer = false, env.root = root; // (the front end runs outside a game)
    const screens::Outcome o = runner.Run(*a, model, arg, env);
    if (o.result == screens::Result::Done)
    {
        *why = "";
        return true;
    }
    *why = o.result == screens::Result::Refused ? frontrules::RefusalName(o.reason) : "control not clickable";
    return false;
}

bool PressMain(int action, const char** why)
{
    *why = "main menu not open";
    const u32 root = OpenMain();
    MainModel m;
    if (!root || !ReadMain(m, root))
        return false;
    return Run(kMainActions, kMainActionCount, action, 0, &m, root, why);
}

bool PressLoad(int action, int arg, const char** why)
{
    *why = "load screen not open";
    const u32 root = OpenLoad();
    LoadModel m;
    if (!root || !ReadLoad(m, root))
        return false;
    return Run(kLoadActions, kLoadActionCount, action, arg, &m, root, why);
}
} // namespace frontscreen
