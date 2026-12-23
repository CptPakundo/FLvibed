// The pause menu's reads and actions: pause_screen.h. The slots: NN_Pause boxes +0x338 + 4i, texts +0x34C + 4i, codes
// +0x360 + 4i (core\host\uibtn.cpp kPauseBoxes / kPauseTexts; audit 82c 2c); the context: DockedBaseId, ScriptsIdle on
// ThornScripts and Common.dll's SinglePlayer() (space::Multiplayer), the gates 0x4A6BA0 builds the codes by.
#include "pause_screen.h"

#include "game/menu.h"
#include "game/room.h"
#include "game/space.h"
#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "ui/winplates.h"

namespace pausescreen
{
using namespace winplates;

constexpr u32 kBoxes = 0x338, kTexts = 0x34C, kCodes = 0x360;
const hk::Sym* const kClass = &exe::VtPauseMenu;

static bool IsPause(u32 root)
{
    u32 vt = 0;
    return root && R32(root, vt) && exe::VtPauseMenu.is(vt);
}

// The guarded game calls below catch an access violation only (a state the call cannot read: the gate answers closed); any
// other exception goes on to the game's own handler (as core\host\events.cpp's scan).
static int AccessViolation(unsigned long code)
{
    return code == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

static bool ScriptsIdle()
{
    if (!exe::ScriptsIdle.ok() || !exe::ThornScripts.ok())
        return false;
    __try
    {
        return hk::Call<bool(__thiscall*)(uintptr_t)>(exe::ScriptsIdle, exe::ThornScripts.get());
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}

bool Read(Model& m, u32 root)
{
    m = Model();
    if (!IsPause(root) || !exe::DockedBaseId.ok())
        return false;
    m.root = root;
    for (int i = 0; i < pauserules::kSlots; ++i)
    {
        u32 box = 0, code = 0, text = 0;
        if (!R32(root + kBoxes + 4 * i, box) || !R32(root + kCodes + 4 * i, code) || !R32(root + kTexts + 4 * i, text))
            return false;
        if (!box)
            break; // the game builds the slots from the first: the rest are empty
        m.box[m.n] = box, m.code[m.n] = static_cast<int>(code);
        TextOf(text, m.word[m.n]); // (a word not read stays empty: the button is still the game's)
        ++m.n;
    }
    u32 base = 0;
    R32(exe::DockedBaseId.get(), base);
    m.singlePlayer = !space::Multiplayer(), m.docked = base != 0, m.scriptsIdle = ScriptsIdle();
    m.saveAllowed = pauserules::SaveAllowed(m.singlePlayer, m.docked, m.scriptsIdle);
    int want[pauserules::kSlots] = {};
    const int nw = pauserules::ContextCodes(m.singlePlayer, m.saveAllowed, want);
    m.asBuilt = nw == m.n;
    for (int i = 0; m.asBuilt && i < nw; ++i)
        m.asBuilt = want[i] == m.code[i];
    return m.n > 0;
}

u32 Open() { return menu::PauseMenu(); }

u32 BoxOf(u32 root, int code)
{
    if (!IsPause(root))
        return 0;
    for (int i = 0; i < pauserules::kSlots; ++i)
    {
        u32 box = 0, c = 0;
        if (!R32(root + kBoxes + 4 * i, box) || !box || !R32(root + kCodes + 4 * i, c))
            return 0;
        if (static_cast<int>(c) == code)
            return box;
    }
    return 0;
}

pauserules::OpenRefusal OpenRefused()
{
    pauserules::OpenGates g;
    u8 b = 0;
    u32 v = 0;
    if (!exe::UiBusy.ok() || !exe::PauseCount.ok() || !exe::WorldLoading.ok() || !exe::CursorShown.ok() || !exe::PlayerBase.ok() ||
        !exe::GetPlayerIObj.ok())
        return pauserules::OpenRefusal::UiBusy; // (fails closed: a gate not readable is a refusal)
    g.uiBusy = R8(exe::UiBusy.get(), b) && b;
    g.pauseCount = R32(exe::PauseCount.get(), v) ? static_cast<int>(v) : 1;
    g.worldLoading = R8(exe::WorldLoading.get(), b) && b;
    g.cursorShown = R8(exe::CursorShown.get(), b) && b;
    g.playerBase = R32(exe::PlayerBase.get(), v) ? v : 0;
    __try
    {
        g.playerObject = hk::Call<void*(__cdecl*)()>(exe::GetPlayerIObj) != nullptr;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        g.playerObject = false;
    }
    g.menuOpen = Open() != 0;
    return pauserules::OpenRefused(g);
}
bool OpenNow()
{
    if (!exe::OpenPauseMenu.ok() || OpenRefused() != pauserules::OpenRefusal::None)
        return false;
    __try
    {
        hk::Call<void(__cdecl*)()>(exe::OpenPauseMenu);
        return true;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        Log("pause menu: the game's opener failed (access violation): the menu may stand half made");
        return false;
    }
}

// ---- the actions: the window's own button for the code (the game's click, as a mouse release on it)
static int May(const void* model, int code)
{
    const Model& m = *static_cast<const Model*>(model);
    return pauserules::CodeMay(m.code, m.n, code, m.singlePlayer, m.saveAllowed);
}
template <int kCode>
static int MayCode(const void* model, int)
{
    return May(model, kCode);
}
template <int kCode>
static bool Button(u32 root, int)
{
    const u32 b = BoxOf(root, kCode);
    return b && uiclick::Click(b);
}

#define PAUSE_ACTION(code, name)                                                                                                   \
    {code, name, nullptr, nullptr, MayCode<code>, nullptr, Button<code>, nullptr, screens::Route::Borrowed, screens::Route::Borrowed, \
     nullptr, false, screens::Answer::Now, 0, nullptr, nullptr}
const screens::ActionDesc kActions[] = {
    PAUSE_ACTION(pauserules::kResume, "resume"),   PAUSE_ACTION(pauserules::kSave, "save"),   PAUSE_ACTION(pauserules::kLoad, "load"),
    PAUSE_ACTION(pauserules::kOptions, "options"), PAUSE_ACTION(pauserules::kQuit, "quit"),   PAUSE_ACTION(pauserules::kLeave, "leave"),
    PAUSE_ACTION(pauserules::kNewServer, "newserver"),
};
#undef PAUSE_ACTION
const int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

bool Press(int code, const char** why)
{
    static const char* const kRefusal[] = {"", "no button with that code", "save not offered now", "not in this mode"};
    *why = "pause menu not open";
    const u32 root = Open();
    Model m;
    if (!root || !Read(m, root))
        return false;
    const screens::ActionDesc* a = nullptr;
    for (const screens::ActionDesc& d : kActions)
        if (d.id == code)
            a = &d;
    *why = "no such code";
    if (!a)
        return false;
    screens::Runner runner;
    screens::RunEnv env;
    env.multiplayer = !m.singlePlayer, env.root = root;
    const screens::Outcome o = runner.Run(*a, &m, 0, env);
    if (o.result == screens::Result::Done)
    {
        *why = "";
        return true;
    }
    *why = o.result == screens::Result::Refused && o.reason > 0 && o.reason < 4 ? kRefusal[o.reason] : "button not clickable";
    return false;
}
} // namespace pausescreen
