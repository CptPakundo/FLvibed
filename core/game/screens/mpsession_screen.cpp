// The multiplayer front end's server list and account screen: mpsession_screen.h. The fields (read 17 Nov 2026 in Freelancer.exe, audit
// 185_ U1; docs\game\multiplayer.md "The multiplayer front end"): the server list (vt 0x5E2BDC, its controls bound by 0x56DBF0 through the
// find-by-name vt[0x10] of its +0x7C) +0xB8 Connect, +0xBC MainMenu, +0xC0 SetFilter, +0xC4 ServerTable, +0xC8 ServerScroll, +0xCC
// ListServerStatus, +0xD0 ServerDetails, +0xD4 Refresh; +0x110 leaving (its handler 0x5714D0 sets it with the choice, turns +0x498 of
// the four buttons off and hides the rest). The account screen (vt 0x5E2EF4, bound by 0x5727F0) +0xE0 AccountID, +0xE4 SelectServer,
// +0xE8 Back, +0xEC Explain, +0xF0 AccountBoxShort; +0xC0 leaving (0x573010). The text buttons: +0x498 enabled, +0x4A4 id.
// The character select (vt 0x5E2934, constructor 0x567020, bound by 0x5674A0; read 17 Nov 2026, audit 185_ U2): +0x2B8 CharacterTable,
// +0x2BC CharacterScroll, +0x2C0 LoadCharacter, +0x2C4 NewCharacter, +0x2C8 DeleteCharacter, +0x2CC Back, +0x2D0 MainMenu, +0x2E4
// ServerDetails, +0x2E8 MOTD; +0x5F0 leaving, +0x5F4 the result (its handler 0x569670).
#include "mpsession_screen.h"

#include "flexe.h"
#include "game/room.h"
#include "hook.h"
#include "ui/winplates.h"

namespace mpsession
{
using namespace winplates;

constexpr u32 kServerButtonAt[mpsessionrules::kServerButtons] = {0xB8, 0xBC, 0xC0, 0xD4};
constexpr u32 kAccountButtonAt[mpsessionrules::kAccountButtons] = {0xE4, 0xE8};
constexpr u32 kTableAt = 0xC4, kServerLeaving = 0x110, kAccountEdit = 0xE0, kAccountLeaving = 0xC0, kButtonEnabled = 0x498, kButtonId = 0x4A4,
              kTableFlags = 0x4C4;
const hk::Sym* const kServerClass = &exe::VtServerList;
const hk::Sym* const kAccountClass = &exe::VtAccountScreen;
const hk::Sym* const kCharClass = &exe::VtMpCharSelect;
constexpr u32 kCharButtonAt[mpsessionrules::kCharButtons] = {0x2C0, 0x2C4, 0x2C8, 0x2CC, 0x2D0};
constexpr u32 kCharTableAt = 0x2B8, kCharDetails = 0x2E4, kCharMotd = 0x2E8, kCharLeaving = 0x5F0, kCharResult = 0x5F4;

static bool IsClass(u32 obj, hk::Sym& vt)
{
    u32 v = 0;
    return obj && R32(obj, v) && vt.is(v);
}

// A button's shown / enabled / id; false when a field cannot be read.
static bool ReadButton(u32 b, bool& shown, bool& enabled, u32& id)
{
    u8 on = 0;
    if (!R8(b + kButtonEnabled, on) || !R32(b + kButtonId, id))
        return false;
    shown = Shown(b), enabled = on != 0;
    return true;
}

// A front-end table's rows, selection and selectable rows (bit r: row r's flags +0x4C4 + 12 r, bytes 0 and 1 set); false when unread.
static bool ReadTable(u32 table, int& rows, int& selected, unsigned long long& selectable)
{
    rows = uiclick::TableRows(table);
    if (rows < 0)
        return false;
    selected = uiclick::TableSelected(table), selectable = 0;
    u32 flags = 0;
    if (rows > 0 && !R32(table + kTableFlags, flags))
        return false;
    for (int r = 0; r < rows && r < mpsessionrules::kMaxRows; ++r)
    {
        u8 f[2] = {};
        if (flags && RBytes(flags + 12 * static_cast<u32>(r), f, 2) && f[0] && f[1])
            selectable |= 1ull << r;
    }
    return true;
}

bool ReadServer(ServerModel& m, u32 root)
{
    m = ServerModel();
    if (!IsClass(root, exe::VtServerList))
        return false;
    m.root = root;
    mpsessionrules::ServerState& s = m.state;
    u8 leaving = 0;
    if (!R32(root + kTableAt, m.table) || !m.table || !R8(root + kServerLeaving, leaving))
        return false;
    s.leaving = leaving != 0;
    if (!ReadTable(m.table, s.rows, s.selected, s.selectable))
        return false;
    for (int i = 0; i < mpsessionrules::kServerButtons; ++i)
        if (!R32(root + kServerButtonAt[i], m.button[i]) || (m.button[i] && !ReadButton(m.button[i], s.shown[i], s.enabled[i], m.id[i])))
            return false;
    return true;
}

bool ReadAccount(AccountModel& m, u32 root)
{
    m = AccountModel();
    if (!IsClass(root, exe::VtAccountScreen))
        return false;
    m.root = root;
    u8 leaving = 0;
    if (!R32(root + kAccountEdit, m.edit) || !R8(root + kAccountLeaving, leaving))
        return false;
    m.state.leaving = leaving != 0;
    for (int i = 0; i < mpsessionrules::kAccountButtons; ++i)
        if (!R32(root + kAccountButtonAt[i], m.button[i]) ||
            (m.button[i] && !ReadButton(m.button[i], m.state.shown[i], m.state.enabled[i], m.id[i])))
            return false;
    return true;
}

// DELETE's question over the character select: an NN_Confirm (exe::VtConfirm) whose parent +4 is the screen (0x488A80 makes it with the
// screen as parent, one at a time by its name; its answers go to that parent's 0x3006). Walked as the game's find-by-name 0x59D9C0 walks
// the control list (from its head, +4 next, the control at +8). False when the list or a node cannot be read.
static bool QuestionOver(u32 screen, bool& asking)
{
    asking = false;
    u32 node = 0;
    if (!exe::UiControls.ok() || !exe::VtConfirm.ok() || !R32(static_cast<u32>(exe::UiControls.get()), node))
        return false;
    for (int guard = 0; node && guard < 5000; ++guard)
    {
        u32 ctl = 0, parent = 0;
        if (!R32(node + 8, ctl))
            return false;
        if (ctl && IsClass(ctl, exe::VtConfirm) && R32(ctl + 4, parent) && parent == screen)
        {
            asking = true;
            return true;
        }
        if (!R32(node + 4, node))
            return false;
    }
    return node == 0;
}

bool ReadChar(CharModel& m, u32 root)
{
    m = CharModel();
    if (!IsClass(root, exe::VtMpCharSelect))
        return false;
    m.root = root;
    mpsessionrules::CharState& s = m.state;
    u8 leaving = 0;
    u32 result = 0;
    if (!R32(root + kCharTableAt, m.table) || !m.table || !R8(root + kCharLeaving, leaving) || !R32(root + kCharResult, result) ||
        !R32(root + kCharMotd, m.motd) || !R32(root + kCharDetails, m.details))
        return false;
    s.leaving = leaving != 0, m.result = static_cast<int>(result);
    if (!QuestionOver(root, s.asking))
        return false;
    m.motdShown = m.motd && Shown(m.motd), m.detailsShown = m.details && Shown(m.details);
    if (!ReadTable(m.table, s.rows, s.selected, s.selectable))
        return false;
    for (int i = 0; i < mpsessionrules::kCharButtons; ++i)
        if (!R32(root + kCharButtonAt[i], m.button[i]) || (m.button[i] && !ReadButton(m.button[i], s.shown[i], s.enabled[i], m.id[i])))
            return false;
    return true;
}

// The character create (vt 0x5E1A4C, constructor 0x5600C0, bound by 0x560310, handler 0x561630; read 18 Nov 2026, audit 185_ U3):
// +0x100 DataFrame, +0x104 BaseCostume, +0x108 Back, +0x10C SelectShip (CREATE), +0x110 CharacterName (the edit), +0x114 StartingDesc,
// +0x118 Title, +0x11C NameLabel; +0xB8 the create info (its name first, 24 UTF-16 units), +0xE0 leaving, +0xE4 the result. The edit's
// text: entries of 12 bytes +0x4C8 .. +0x4CC, its maximum +0x510 (as text_screen.cpp reads a focused edit).
constexpr u32 kCreateButtonAt[mpsessionrules::kCreateButtons] = {0x10C, 0x108};
constexpr u32 kCreateFigure = 0x104, kCreateDesc = 0x114, kCreateEdit = 0x110,kCreateLeaving = 0xE0, kCreateResult = 0xE4, kEditFirst = 0x4C8, kEditEnd = 0x4CC, kEditMax = 0x510;
const hk::Sym* const kCreateClass = &exe::VtMpCharCreate;

bool AccountLetters(u32 root, std::wstring& out)
{
    AccountModel m;
    u32 first = 0, end = 0;
    constexpr u32 kMost = 0x28 * 12; // (the field's own most letters)
    out.clear();
    if (!ReadAccount(m, root) || !m.edit || !R32(m.edit + kEditFirst, first) || !R32(m.edit + kEditEnd, end) || end < first || end - first > kMost)
        return false;
    for (u32 p = first; p + 12 <= end; p += 12)
    {
        wchar_t c = 0;
        if (!RBytes(p, &c, sizeof(c)))
            return out.clear(), false;
        out.push_back(c);
    }
    return true;
}

bool ReadCreate(CreateModel& m, u32 root)
{
    m = CreateModel();
    if (!IsClass(root, exe::VtMpCharCreate) || !exe::UiModal.ok())
        return false;
    m.root = root;
    mpsessionrules::CreateState& s = m.state;
    u8 leaving = 0;
    u32 result = 0, first = 0, end = 0, max = 0, modal = 0;
    if (!R8(root + kCreateLeaving, leaving) || !R32(root + kCreateResult, result) || !R32(root + kCreateEdit, m.edit) || !m.edit ||
        !R32(root + kCreateFigure, m.figure) || !R32(root + kCreateDesc, m.desc) ||
        !R32(m.edit + kEditFirst, first) || !R32(m.edit + kEditEnd, end) || !R32(m.edit + kEditMax, max) || end < first ||
        !R32(static_cast<u32>(exe::UiModal.get()), modal))
        return false;
    s.leaving = leaving != 0, m.result = static_cast<int>(result), s.modal = modal != 0;
    s.chars = first ? static_cast<int>((end - first) / 12) : 0, s.maxChars = static_cast<int>(max);
    for (int i = 0; i < mpsessionrules::kCreateButtons; ++i)
        if (!R32(root + kCreateButtonAt[i], m.button[i]) || (m.button[i] && !ReadButton(m.button[i], s.shown[i], s.enabled[i], m.id[i])))
            return false;
    return true;
}

// The screen of the given class above a control (its parent chain, a few levels: the controls hang under the screen or a box of it).
static u32 ScreenAbove(u32 ctl, hk::Sym& vt)
{
    for (int n = 0; ctl && n < 6; ++n)
    {
        if (IsClass(ctl, vt))
            return ctl;
        if (!R32(ctl + 4, ctl))
            return 0;
    }
    return 0;
}
u32 OpenServer() { return ScreenAbove(uiclick::FindVisible("ServerTable"), exe::VtServerList); }
u32 OpenAccount() { return ScreenAbove(uiclick::FindVisible("SelectServer"), exe::VtAccountScreen); }
u32 OpenChar() { return ScreenAbove(uiclick::FindVisible("CharacterTable"), exe::VtMpCharSelect); }
u32 OpenCreate() { return ScreenAbove(uiclick::FindVisible("CharacterName"), exe::VtMpCharCreate); }

// ---- the actions: the windows' own controls
// A text button's click as the game's release sends it (uiclick::Click: its enabled byte checked, the screen's 0x3004 with its id
// deferred to the frame's end).
static bool ClickButton(u32 b) { return b && uiclick::Click(b); }

template <int kAction>
static int ServerMayAction(const void* model, int arg)
{
    return mpsessionrules::ServerMay(static_cast<const ServerModel*>(model)->state, kAction, arg);
}
template <int kAction>
static bool ServerControl(u32 root, int arg)
{
    ServerModel m;
    if (!ReadServer(m, root))
        return false;
    if constexpr (kAction == mpsessionrules::kSelect)
        return uiclick::SelectTableRow(m.table, arg, false); // the table's own press (no activate: CONNECT stays the player's)
    else
        return ClickButton(m.button[mpsessionrules::ServerButtonOf(kAction)]);
}
template <int kAction>
static int AccountMayAction(const void* model, int)
{
    return mpsessionrules::AccountMay(static_cast<const AccountModel*>(model)->state, kAction);
}
template <int kAction>
static bool AccountControl(u32 root, int)
{
    AccountModel m;
    if (!ReadAccount(m, root))
        return false;
    return ClickButton(m.button[mpsessionrules::AccountButtonOf(kAction)]);
}

template <int kAction>
static int CharMayAction(const void* model, int arg)
{
    return mpsessionrules::CharMay(static_cast<const CharModel*>(model)->state, kAction, arg);
}
template <int kAction>
static bool CharControl(u32 root, int arg)
{
    CharModel m;
    if (!ReadChar(m, root))
        return false;
    if constexpr (kAction == mpsessionrules::kCharSelect)
        return uiclick::SelectTableRow(m.table, arg, false); // the table's own press (no activate: LOAD stays the player's)
    else
        return ClickButton(m.button[mpsessionrules::CharButtonOf(kAction)]);
}

template <int kAction>
static int CreateMayAction(const void* model, int)
{
    return mpsessionrules::CreateMay(static_cast<const CreateModel*>(model)->state, kAction);
}
template <int kAction>
static bool CreateControl(u32 root, int)
{
    CreateModel m;
    if (!ReadCreate(m, root))
        return false;
    return ClickButton(m.button[mpsessionrules::CreateButtonOf(kAction)]);
}

#define MP_ACTION(id, name, may, control)                                                                                     \
    {id, name, nullptr, nullptr, may<id>, nullptr, control<id>, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, \
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kServerActions[] = {
    MP_ACTION(mpsessionrules::kSelect, "select", ServerMayAction, ServerControl),
    MP_ACTION(mpsessionrules::kConnect, "connect", ServerMayAction, ServerControl),
    MP_ACTION(mpsessionrules::kRefresh, "refresh", ServerMayAction, ServerControl),
    MP_ACTION(mpsessionrules::kFilter, "filter", ServerMayAction, ServerControl),
    MP_ACTION(mpsessionrules::kBack, "back", ServerMayAction, ServerControl),
};
const int kServerActionCount = sizeof(kServerActions) / sizeof(kServerActions[0]);
const screens::ActionDesc kAccountActions[] = {
    MP_ACTION(mpsessionrules::kAccept, "accept", AccountMayAction, AccountControl),
    MP_ACTION(mpsessionrules::kAccountBack, "accountback", AccountMayAction, AccountControl),
};
const int kAccountActionCount = sizeof(kAccountActions) / sizeof(kAccountActions[0]);
const screens::ActionDesc kCharActions[] = {
    MP_ACTION(mpsessionrules::kCharSelect, "charselect", CharMayAction, CharControl),
    MP_ACTION(mpsessionrules::kLoad, "load", CharMayAction, CharControl),
    MP_ACTION(mpsessionrules::kNewCharacter, "new", CharMayAction, CharControl),
    MP_ACTION(mpsessionrules::kDelete, "delete", CharMayAction, CharControl),
    MP_ACTION(mpsessionrules::kCharBack, "charback", CharMayAction, CharControl),
    MP_ACTION(mpsessionrules::kCharMenu, "charmenu", CharMayAction, CharControl),
};
const int kCharActionCount = sizeof(kCharActions) / sizeof(kCharActions[0]);
const screens::ActionDesc kCreateActions[] = {
    MP_ACTION(mpsessionrules::kCreate, "create", CreateMayAction, CreateControl),
    MP_ACTION(mpsessionrules::kCreateBack, "createback", CreateMayAction, CreateControl),
};
const int kCreateActionCount = sizeof(kCreateActions) / sizeof(kCreateActions[0]);
#undef MP_ACTION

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
    env.multiplayer = false, env.root = root; // (the front end runs outside a game: the runner's multiplayer gate is for in-game windows)
    const screens::Outcome o = runner.Run(*a, model, arg, env);
    if (o.result == screens::Result::Done)
    {
        *why = "";
        return true;
    }
    *why = o.result == screens::Result::Refused ? mpsessionrules::RefusalName(o.reason) : "control not clickable";
    return false;
}

bool PressServer(int action, int arg, const char** why)
{
    *why = "server list not open";
    const u32 root = OpenServer();
    ServerModel m;
    if (!root || !ReadServer(m, root))
        return false;
    return Run(kServerActions, kServerActionCount, action, arg, &m, root, why);
}

bool PressAccount(int action, const char** why)
{
    *why = "account screen not open";
    const u32 root = OpenAccount();
    AccountModel m;
    if (!root || !ReadAccount(m, root))
        return false;
    return Run(kAccountActions, kAccountActionCount, action, 0, &m, root, why);
}

bool PressChar(int action, int arg, const char** why)
{
    *why = "character select not open";
    const u32 root = OpenChar();
    CharModel m;
    if (!root || !ReadChar(m, root))
        return false;
    return Run(kCharActions, kCharActionCount, action, arg, &m, root, why);
}

bool PressCreate(int action, const char** why)
{
    *why = "character create not open";
    const u32 root = OpenCreate();
    CreateModel m;
    if (!root || !ReadCreate(m, root))
        return false;
    return Run(kCreateActions, kCreateActionCount, action, 0, &m, root, why);
}
} // namespace mpsession
