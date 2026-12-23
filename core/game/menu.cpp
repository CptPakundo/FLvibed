// Drives the main menu, load screen and pause menu natively through the game's own button and load logic.
#include "game/menu.h"

#include "flexe.h"
#include "game/room.h"
#include "game/screens/front_screen.h"
#include "game/screens/mpchat_screen.h"
#include "game/screens/mpservers_screen.h"
#include "game/screens/mpsession_screen.h"
#include "game/screens/pause_screen.h"
#include "game/screens/prefs_screen.h"
#include "game/screens/saves_screen.h"
#include "game/screens/text_screen.h"
#include "str.h"
#include "ui/ui.h"
#include "ui/winplates.h"

#include <cctype>
#include <cmath>
#include <memory>
#include <sstream>

namespace menu
{
// Exact signatures (`ret N` of the targets, checked 18 Oct 2026): screen vt[0x5C] message (msg, id, param) ret 0Ch
// (main menu 0x566BD0, load screen 0x56C360); list row vt[0x10] item id, no args; vt[8] owner window, no args.
typedef u32(__thiscall* GetFn)(u32 self);
typedef u32(__thiscall* ScreenMsgFn)(u32 self, u32 msg, u32 id, u32 param);
typedef void(__thiscall* LoadIndexFn)(u32 self, int index);

// Every screen whose fields are read by offset is checked to be that class first (signed vtables, core\flexe.h):
// another build or a UI mod's screen fails closed instead of reading garbage.
static bool IsClass(u32 obj, hk::Sym& vt)
{
    __try
    {
        return obj && vt.is(Mem<u32>(obj));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

using str::Lower;

static bool CallMain(u32 ctl, u32 id)
{
    __try
    {
        const u32 parent = Mem<u32>(ctl + 4);
        if (!IsClass(parent, exe::VtMainMenu) || !Mem<u8>(ctl + 0xE6)) // +0xE6: enabled (the handler checks it too)
            return false;
        uiclick::SendScreenMsg(parent, id); // deferred to the frame's end (Multiplayer opens a modal loop)
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

static u32 FindMainButton(u32 id)
{
    __try
    {
        const u32 head = Mem<u32>(exe::UiControls);
        u32 node = head ? Mem<u32>(head + 4) : 0;
        for (int guard = 0; node && node != head && guard < 5000; ++guard, node = Mem<u32>(node + 4))
        {
            const u32 ctl = Mem<u32>(node + 8);
            if (ctl && (Mem<u8>(ctl + 0x6C) & 1) &&
                exe::MainMenuButtonClick.is((*reinterpret_cast<u32**>(ctl))[0x4C / 4]) && Mem<u32>(ctl + 0xEC) == id)
                return ctl;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return 0;
}

bool ClickMainButton(u32 id, std::string* what)
{
    const u32 ctl = FindMainButton(id);
    char buf[64];
    if (!ctl)
    {
        sprintf_s(buf, "no visible main menu button %X", id);
        *what = buf;
        return false;
    }
    const bool ok = CallMain(ctl, id);
    sprintf_s(buf, ok ? "clicked main menu button %X" : "main menu button %X disabled", id);
    *what = buf;
    return ok;
}

static u32 OwnerWindow(u32 ctl)
{
    __try
    {
        const u32 parent = Mem<u32>(ctl + 4);
        return parent ? reinterpret_cast<GetFn>((*reinterpret_cast<void***>(parent))[8 / 4])(parent) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

u32 LoadScreen()
{
    const u32 button = uiclick::FindVisible("LoadSave_LoadGame");
    const u32 screen = button ? OwnerWindow(button) : 0;
    return IsClass(screen, exe::VtGameLoadScreen) ? screen : 0;
}

u32 LoadSaveScreen()
{
    if (const u32 screen = LoadScreen())
        return screen;
    const u32 button = uiclick::FindVisible("LoadSave_SaveGame");
    const u32 screen = button ? OwnerWindow(button) : 0;
    return IsClass(screen, exe::VtGameLoadScreen) ? screen : 0;
}

template <typename T> static T RdOr(u32 addr, T def)
{
    __try
    {
        return addr ? Mem<T>(addr) : def;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return def;
    }
}

// A column's fields (ListBox, Freelancer-Decomp list_box.h, confirmed in game 15 Nov 2026): the box is projected as
// ListBox::Draw does (FUN_004176c0: height x the UI camera's y scale / |z| of its position +0x60, 1 when |z| < 0.001), the
// line height is the font's (+0x84, IFont vt[0x18]), the pitch the draw steps by and the hover divides by.
static bool ReadColumn(u32 list, hk::Sym& vt, SaveColumn& c)
{
    typedef int(__thiscall * LineFn)(u32);
    __try
    {
        if (!IsClass(list, vt))
            return false;
        c.list = list;
        c.count = Mem<int>(list + 0x8A4);
        c.rows = Mem<int>(list + 0x8A8);
        c.first = Mem<int>(list + 0x88C);
        c.height = Mem<float>(list + 0x89C);
        const float z = fabsf(Mem<float>(list + 0x68));
        const u32 font = Mem<u32>(list + 0x84);
        if (!font)
            return false;
        c.linePx = reinterpret_cast<LineFn>((*reinterpret_cast<void***>(font))[0x18 / 4])(font);
        float sx, y0, y1;
        const float d = z < 0.001f ? -1.0f : -z;
        if (!ui::Project(0, 0, d, sx, y0) || !ui::Project(0, c.height, d, sx, y1))
            return false;
        c.boxPx = fabsf(y1 - y0);
        return c.linePx > 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// The bar is the game's UIScroll (its input slot vt[0x4C] = exe::ScrollBarClick), else 0.
static u32 ScrollOf(u32 bar)
{
    __try
    {
        return bar && exe::ScrollBarClick.is(reinterpret_cast<u32>((*reinterpret_cast<void***>(bar))[0x4C / 4])) ? bar : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

// The bar's height in pixels: its size +0x338 (UIScroll, Freelancer-Decomp ui_scroll.h) at the depth of its rectangle.
static float ScrollPx(u32 bar)
{
    ui::Item it;
    const float h = RdOr<float>(bar + 0x338, 0.0f);
    float sx, y0, y1;
    if (!bar || !(h > 0) || !ui::ControlRect(bar, it) || !(it.depth > 0.001f) || !ui::Project(0, 0, -it.depth, sx, y0) ||
        !ui::Project(0, h, -it.depth, sx, y1))
        return 0;
    return fabsf(y1 - y0);
}

bool OpenSaveLists(SaveLists& out)
{
    out = SaveLists();
    // the front-end character select (one static page): CharScroll +0xD4, CharSelDesc +0xD8, CharSelTime +0xDC, 20 rows
    // (PageCharacterSelectSingle, its refill writes 0x14 to both lists)
    const u32 button = uiclick::FindVisible("LoadCharacter");
    const u32 front = button ? RdOr<u32>(button + 4, 0u) : 0;
    if (IsClass(front, exe::VtLoadScreen))
    {
        out.front = true;
        out.screen = front;
        out.gameRows = 20;
        out.scroll = ScrollOf(RdOr<u32>(front + 0xD4, 0u)); // (its +0x338 is not its drawn height: 6161 px read at 1280x800; the box is the room)
        return ReadColumn(RdOr<u32>(front + 0xD8, 0u), exe::VtFrontList, out.names) &&
               ReadColumn(RdOr<u32>(front + 0xDC, 0u), exe::VtFrontList, out.dates);
    }
    // NN_LoadSave: its two ListBoxes embedded at +0x5DC (names) and +0xE98 (dates), the rows +0x1754, LoadSave_Scroll +0x1758
    const u32 screen = LoadSaveScreen();
    if (!screen)
        return false;
    out.screen = screen;
    out.gameRows = static_cast<int>(RdOr<u32>(screen + 0x1754, 0u));
    out.scroll = ScrollOf(RdOr<u32>(screen + 0x1758, 0u));
    out.scrollPx = ScrollPx(out.scroll);
    return out.gameRows > 0 && ReadColumn(screen + 0x5DC, exe::VtGameList, out.names) &&
           ReadColumn(screen + 0xE98, exe::VtGameList, out.dates);
}

static bool ReadPendingId(char* id, size_t n)
{
    __try
    {
        memcpy(id, reinterpret_cast<const char*>(exe::PendingLoadId.get()), n);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

std::string PendingLoad()
{
    // CHARACTER_ID = a char buffer (FLSDK: char[64]); 0x5B0810 clears its first byte = none pending.
    char id[65] = {};
    if (!exe::PendingLoadId.ok() || !ReadPendingId(id, 64))
        return "";
    for (char c : id)
        if (c && !isprint(static_cast<u8>(c)))
            return ""; // not a file name: refuse to guess
    return id;
}

// The main menu's load screen (character select, vtable 0x5E2A84): the parent of its LoadCharacter button.
// Its save list is the list control at +0xD8: rows +0x8A4 count, +0x8AC selected, +0x8C row data (CHARACTER_ID),
// +0x48C row objects (vt[0x10] = item id), +0x8A2 enabled. The list's own click (mouse handler 0x5A2710) sets
// the selection and notifies the screen with vt[0x5C](0xF001, item id, row); LoadCharacter (id 0x3003) loads.
static u32 CharSelect()
{
    const u32 button = uiclick::FindVisible("LoadCharacter");
    __try
    {
        const u32 screen = button ? Mem<u32>(button + 4) : 0;
        return screen && exe::VtLoadScreen.is(Mem<u32>(screen)) ? screen : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

static int ReadCharSelect(u32 screen, char (*out)[260], int max)
{
    int n = 0;
    __try
    {
        const u32 list = Mem<u32>(screen + 0xD8);
        const int count = list && exe::VtFrontList.is(Mem<u32>(list)) ? static_cast<int>(Mem<u32>(list + 0x8A4)) : 0;
        for (int i = 0; i < count && i < 256 && n < max; ++i, ++n)
        {
            const char* id = Mem<const char*>(list + 0x8C + 4 * i);
            out[n][0] = 0;
            if (id)
                strncpy_s(out[n], 260, id, _TRUNCATE);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return n;
}

// Selects row `index` the way the list's click does, then clicks LoadCharacter (enabled by the selection).
static bool CharSelectLoad(u32 screen, int index)
{
    __try
    {
        const u32 list = Mem<u32>(screen + 0xD8);
        if (!IsClass(list, exe::VtFrontList) || index < 0 || index >= static_cast<int>(Mem<u32>(list + 0x8A4)))
            return false;
        const u32 row = Mem<u32>(list + 0x48C + 4 * index);
        if (!IsClass(row, exe::VtListRow) || !Mem<u8>(list + 0x8A2))
            return false;
        Mem<u32>(list + 0x8AC) = static_cast<u32>(index);
        const u32 item = reinterpret_cast<GetFn>((*reinterpret_cast<void***>(row))[0x10 / 4])(row);
        const auto notify = reinterpret_cast<ScreenMsgFn>((*reinterpret_cast<void***>(screen))[0x5C / 4]);
        notify(screen, 0xF001, item, static_cast<u32>(index));
        const u32 load = Mem<u32>(screen + 0xC8); // LoadCharacter
        if (!load || !Mem<u8>(load + 0x498))
            return false;
        notify(screen, 0x3004, Mem<u32>(load + 0x4A4), 0);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// NN_LoadSave +0x344 / +0x348: vector of 36-byte entries; entry +0 points at the save's CHARACTER_ID (its file
// name as a string; 0x5B2C70 copies it to 0x67EA78).
struct RawSave
{
    char id[260];
};

static int ReadSaves(u32 screen, RawSave* out, int max)
{
    int n = 0;
    __try
    {
        const u32 first = Mem<u32>(screen + 0x344), last = Mem<u32>(screen + 0x348);
        if (!first || last < first)
            return 0;
        const int count = static_cast<int>((last - first) / 36);
        for (int i = 0; i < count && n < max; ++i, ++n)
        {
            const char* id = Mem<const char*>(first + i * 36);
            out[n].id[0] = 0;
            if (id)
                strncpy_s(out[n].id, id, _TRUNCATE);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return n;
}

std::vector<SaveEntry> Saves()
{
    std::vector<SaveEntry> out;
    static RawSave raw[256];
    static char rows[256][260];
    if (const u32 cs = CharSelect())
    {
        const int n = ReadCharSelect(cs, rows, 256);
        for (int i = 0; i < n; ++i)
            out.push_back({i, rows[i]});
        return out;
    }
    const u32 screen = LoadScreen();
    const int n = screen ? ReadSaves(screen, raw, 256) : 0;
    for (int i = 0; i < n; ++i)
        out.push_back({i, raw[i].id});
    return out;
}

static bool CallLoadIndex(u32 screen, int index)
{
    __try
    {
        if (!exe::LoadSaveIndex.ok())
            return false;
        hk::Call<LoadIndexFn>(exe::LoadSaveIndex, screen, index);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool Load(const std::string& file, std::string* what)
{
    const u32 cs = CharSelect();
    const u32 screen = cs ? 0 : LoadScreen();
    if (!cs && !screen)
    {
        *what = "no load screen open (main menu: menu load; in game: the pause menu's Load)";
        return false;
    }
    std::string want = Lower(file);
    if (want.size() < 3 || want.compare(want.size() - 3, 3, ".fl") != 0)
        want += ".fl";
    for (const SaveEntry& e : Saves())
    {
        std::string id = Lower(e.id);
        const size_t slash = id.find_last_of("\\/");
        if (slash != std::string::npos)
            id = id.substr(slash + 1);
        if (id == want)
        {
            const bool ok = cs ? CharSelectLoad(cs, e.index) : CallLoadIndex(screen, e.index);
            *what = (ok ? "loading " : "load faulted: ") + e.id + " (row " + std::to_string(e.index) + ")";
            return ok;
        }
    }
    *what = "no save " + file + " in the load screen (saves are read at game start)";
    return false;
}

// NN_Pause: the owner of its PauseButtonBox0. Buttons at +0x338 + 4*i, their action codes at +0x360 + 4*i (5 slots,
// set per context when the menu is built, 0x4A6CA0..); action 0x4A7210 thiscall(code).
u32 PauseMenu()
{
    const u32 box = uiclick::FindVisible("PauseButtonBox0");
    const u32 menu = box ? OwnerWindow(box) : 0;
    return IsClass(menu, exe::VtPauseMenu) ? menu : 0;
}

// Test aid: destroys the player's ship through the game server's own API (pub::SpaceObj::Destroy, server.dll,
// DestroyType Fuse = explodes), so tests reach the death dialog without crashing into something. Player ship id at
// 0x673378 (0 when docked or in menus).
std::string DestroyObject(u32 id)
{
    HMODULE server = GetModuleHandleA("server.dll");
    auto destroy = server ? reinterpret_cast<int(__cdecl*)(u32, int)>(
                                GetProcAddress(server, "?Destroy@SpaceObj@pub@@YAHIW4DestroyType@@@Z"))
                          : nullptr;
    if (!destroy)
        return "server.dll pub::SpaceObj::Destroy not found";
    return "destroy " + std::to_string(id) + " -> " + std::to_string(destroy(id, 1));
}

static std::string SelfDestruct()
{
    const u32 ship = Mem<u32>(exe::PlayerShipId);
    return ship ? DestroyObject(ship) : "not in space";
}

bool Command(const std::string& cmd, const std::string& rest, std::string* reply)
{
    if (cmd == "selfdestruct") // test aid: the player's ship explodes (death dialog follows)
    {
        *reply = SelfDestruct();
        return true;
    }
    if (cmd == "pause") // open the pause menu as Escape does (0x4A75C0), its refusals read first (pausescreen::OpenRefused)
    {
        if (PauseMenu())
            *reply = "pause menu already open";
        else if (const pauserules::OpenRefusal r = pausescreen::OpenRefused(); r != pauserules::OpenRefusal::None)
            *reply = std::string("pause refused: ") + pauserules::OpenRefusalName(r);
        else
            *reply = pausescreen::OpenNow() ? "pause requested" : "pause faulted";
        return true;
    }
    if (cmd == "pauseload") // the open pause menu's Load (action code 3), by its own button (pausescreen::Press)
    {
        const u32 p = PauseMenu();
        *reply = "pause menu not open";
        if (p)
            for (int i = 0; i < 5; ++i)
                if (Mem<u32>(p + 0x360 + 4 * i) == pauserules::kLoad)
                {
                    const char* why = "";
                    *reply = pausescreen::Press(pauserules::kLoad, &why) ? "clicked Load (PauseButtonBox" + std::to_string(i) + ")"
                                                                         : std::string("pause Load button not clickable: ") + why;
                    break;
                }
        return true;
    }
    if (cmd == "pausepress") // pausepress <code>: one of the open pause menu's codes (1 resume .. 7) by its own button, its rules first
    {
        const int code = atoi(rest.c_str());
        const char* why = "";
        *reply = pausescreen::Press(code, &why) ? std::string("pressed ") + pauserules::CodeName(code) : std::string("pause press refused: ") + why;
        return true;
    }
    if (cmd == "pausemodel") // the open pause menu's model: its slots and the game's rules now
    {
        pausescreen::Model m;
        const u32 p = pausescreen::Open();
        if (!p || !pausescreen::Read(m, p))
        {
            *reply = "pause menu not open";
            return true;
        }
        std::ostringstream out;
        out << "sp=" << m.singlePlayer << " docked=" << m.docked << " scripts_idle=" << m.scriptsIdle << " save_allowed=" << m.saveAllowed
            << " as_built=" << m.asBuilt << " slots=" << m.n;
        for (int i = 0; i < m.n; ++i)
            out << " " << m.code[i] << ":" << pauserules::CodeName(m.code[i]) << ":"
                << (pauserules::CodeMay(m.code, m.n, m.code[i], m.singlePlayer, m.saveAllowed) == pauserules::kMay ? "may" : "refused");
        *reply = out.str();
        return true;
    }
    if (cmd == "savesmodel") // the open save / load window's model: its fields, the rules now, its controls by name
    {
        savesscreen::Model m;
        const u32 w = savesscreen::Open();
        if (!w || !savesscreen::Read(m, w))
        {
            *reply = "save / load window not open";
            return true;
        }
        static const char* const kNames[savesrules::kButtons] = {"LoadSave_SaveGame", "LoadSave_LoadGame", "LoadSave_Delete",
                                                                 "LoadSave_MainMenu", "LoadSave_ResumeGame"};
        const savesrules::State& s = m.state;
        std::ostringstream out;
        out << "mode=" << s.mode << " rows=" << s.rows << " selected=" << s.selected << " file=" << (m.selectedFile.empty() ? "-" : m.selectedFile)
            << " protected=" << m.selectedProtected << " confirm=" << s.confirm << " edit_chars=" << m.editText.size()
            << " save_confirm=" << m.saveConfirm << " sp=" << s.singlePlayer << "\n";
        for (int i = 0; i < savesrules::kButtons; ++i)
            out << kNames[i] << " named=" << winplates::NameIs(m.button[i], kNames[i]) << " shown=" << s.shown[i] << " enabled=" << s.enabled[i]
                << "\n";
        out << "LoadSave_Close named=" << winplates::NameIs(m.close, "LoadSave_Close") << " shown=" << s.closeShown << "\n";
        for (int a = savesrules::kSelect; a <= savesrules::kClose; ++a)
        {
            const int r = savesrules::ActionMay(s, a, a == savesrules::kSelect ? s.selected : 0);
            out << savesrules::ActionName(a) << ":" << (r == savesrules::kMay ? "may" : savesrules::RefusalName(r)) << (a < savesrules::kClose ? " " : "");
        }
        *reply = out.str();
        return true;
    }
    if (cmd == "savespress") // savespress <select|load|save|delete|mainmenu|resume|close> [row]: the window's own control, its rules first
    {
        std::istringstream in(rest);
        std::string name;
        int arg = 0;
        in >> name >> arg;
        int action = 0;
        for (int a = savesrules::kSelect; a <= savesrules::kClose; ++a)
            if (Lower(name) == savesrules::ActionName(a))
                action = a;
        const char* why = "unknown action (select|load|save|delete|mainmenu|resume|close)";
        *reply = action && savesscreen::Press(action, arg, &why) ? "pressed " + name : std::string("saves press refused: ") + why;
        return true;
    }
    if (cmd == "frontmodel") // the front end's open window (main menu or load screen): its model and the rules now
    {
        std::ostringstream out;
        frontscreen::MainModel mm;
        frontscreen::LoadModel lm;
        if (const u32 w = frontscreen::OpenLoad(); w && frontscreen::ReadLoad(lm, w))
        {
            static const char* const kNames[frontrules::kLoadButtons] = {"LoadCharacter", "DeleteCharacter", "MainMenu"};
            const frontrules::LoadState& s = lm.state;
            out << "load rows=" << s.rows << " selected=" << s.selected << " file=" << (lm.selectedFile.empty() ? "-" : lm.selectedFile)
                << " asking=" << s.asking << "\n";
            for (int i = 0; i < frontrules::kLoadButtons; ++i)
                out << kNames[i] << " named=" << winplates::NameIs(lm.button[i], kNames[i]) << " shown=" << s.shown[i] << " enabled=" << s.enabled[i]
                    << "\n";
            for (int a = frontrules::kSelect; a <= frontrules::kBack; ++a)
            {
                const int r = frontrules::LoadMay(s, a, a == frontrules::kSelect ? s.selected : 0);
                out << frontrules::ActionName(a) << ":" << (r == frontrules::kMay ? "may" : frontrules::RefusalName(r)) << (a < frontrules::kBack ? " " : "");
            }
        }
        else if (const u32 w2 = frontscreen::OpenMain(); w2 && frontscreen::ReadMain(mm, w2))
        {
            out << "main\n";
            for (int a = frontrules::kNewGame; a <= frontrules::kExit; ++a)
            {
                const int i = frontrules::MainSlotOf(a), r = frontrules::MainMay(mm.state, a);
                out << frontrules::ActionName(a) << " id=0x" << std::hex << frontrules::kMainIds[i] << std::dec << " shown=" << mm.state.shown[i]
                    << " enabled=" << mm.state.enabled[i] << " " << (r == frontrules::kMay ? "may" : frontrules::RefusalName(r)) << "\n";
            }
        }
        else
            out << "no front window open";
        *reply = out.str();
        return true;
    }
    if (cmd == "frontpress") // frontpress <newgame|loadgame|multiplayer|options|exit|select|load|delete|back> [row]: the window's own, its rules first
    {
        std::istringstream in(rest);
        std::string name;
        int arg = 0;
        in >> name >> arg;
        int action = 0;
        for (int a = frontrules::kNewGame; a <= frontrules::kBack; ++a)
            if (std::string(frontrules::ActionName(a)) != "?" && Lower(name) == frontrules::ActionName(a))
                action = a;
        const char* why = "unknown action (newgame|loadgame|multiplayer|options|exit|select|load|delete|back)";
        bool ok = false;
        if (action && action <= frontrules::kExit)
            ok = frontscreen::PressMain(action, &why);
        else if (action)
            ok = frontscreen::PressLoad(action, arg, &why);
        *reply = ok ? "pressed " + name : std::string("front press refused: ") + why;
        return true;
    }
    if (cmd == "mpservers") // mpservers plant <n>: records of our own in the server list's empty list (mpservers_screen.h Plant)
    {
        std::istringstream in(rest);
        std::string verb;
        int n = 0;
        in >> verb >> n;
        *reply = verb == "plant" ? mpservers::Plant(n) : "usage: mpservers plant <n>";
        return true;
    }
    if (cmd == "mpsessionmodel") // the multiplayer front end's open window (server list, account screen, character select or create): its model and the rules now
    {
        std::ostringstream out;
        mpsession::ServerModel sm;
        mpsession::AccountModel am;
        mpsession::CharModel cm;
        if (const u32 w = mpsession::OpenServer(); w && mpsession::ReadServer(sm, w))
        {
            static const char* const kNames[mpsessionrules::kServerButtons] = {"Connect", "MainMenu", "SetFilter", "Refresh"};
            const mpsessionrules::ServerState& s = sm.state;
            out << "servers rows=" << s.rows << " selected=" << s.selected << " selectable=0x" << std::hex << s.selectable << std::dec
                << " leaving=" << s.leaving << " table_named=" << winplates::NameIs(sm.table, "ServerTable") << "\n";
            for (int i = 0; i < mpsessionrules::kServerButtons; ++i)
                out << kNames[i] << " named=" << winplates::NameIs(sm.button[i], kNames[i]) << " id=0x" << std::hex << sm.id[i] << std::dec
                    << " shown=" << s.shown[i] << " enabled=" << s.enabled[i] << "\n";
            for (int a = mpsessionrules::kSelect; a <= mpsessionrules::kBack; ++a)
            {
                const int r = mpsessionrules::ServerMay(s, a, a == mpsessionrules::kSelect ? 1 : 0);
                out << mpsessionrules::ActionName(a) << (a == mpsessionrules::kSelect ? "(1)" : "") << ":"
                    << (r == mpsessionrules::kMay ? "may" : mpsessionrules::RefusalName(r)) << (a < mpsessionrules::kBack ? " " : "");
            }
        }
        else if (const u32 w2 = mpsession::OpenAccount(); w2 && mpsession::ReadAccount(am, w2))
        {
            static const char* const kNames[mpsessionrules::kAccountButtons] = {"SelectServer", "Back"};
            out << "account leaving=" << am.state.leaving << " edit_named=" << winplates::NameIs(am.edit, "AccountID") << "\n";
            for (int i = 0; i < mpsessionrules::kAccountButtons; ++i)
                out << kNames[i] << " named=" << winplates::NameIs(am.button[i], kNames[i]) << " id=0x" << std::hex << am.id[i] << std::dec
                    << " shown=" << am.state.shown[i] << " enabled=" << am.state.enabled[i] << "\n";
            for (int a = mpsessionrules::kAccept; a <= mpsessionrules::kAccountBack; ++a)
            {
                const int r = mpsessionrules::AccountMay(am.state, a);
                out << mpsessionrules::ActionName(a) << ":" << (r == mpsessionrules::kMay ? "may" : mpsessionrules::RefusalName(r))
                    << (a < mpsessionrules::kAccountBack ? " " : "");
            }
        }
        else if (const u32 w3 = mpsession::OpenChar(); w3 && mpsession::ReadChar(cm, w3))
        {
            static const char* const kNames[mpsessionrules::kCharButtons] = {"LoadCharacter", "NewCharacter", "DeleteCharacter", "Back",
                                                                               "MainMenu"};
            const mpsessionrules::CharState& s = cm.state;
            out << "characters rows=" << s.rows << " selected=" << s.selected << " selectable=0x" << std::hex << s.selectable << std::dec
                << " leaving=" << s.leaving << " asking=" << s.asking << " result=" << cm.result << " table_named=" << winplates::NameIs(cm.table, "CharacterTable")
                << " motd=" << cm.motdShown << " motd_named=" << winplates::NameIs(cm.motd, "MOTD") << " details=" << cm.detailsShown
                << " details_named=" << winplates::NameIs(cm.details, "ServerDetails") << "\n";
            for (int i = 0; i < mpsessionrules::kCharButtons; ++i)
                out << kNames[i] << " named=" << winplates::NameIs(cm.button[i], kNames[i]) << " id=0x" << std::hex << cm.id[i] << std::dec
                    << " shown=" << s.shown[i] << " enabled=" << s.enabled[i] << "\n";
            for (int a = mpsessionrules::kCharSelect; a <= mpsessionrules::kCharMenu; ++a)
            {
                const int r = mpsessionrules::CharMay(s, a, a == mpsessionrules::kCharSelect ? 1 : 0);
                out << mpsessionrules::ActionName(a) << (a == mpsessionrules::kCharSelect ? "(1)" : "") << ":"
                    << (r == mpsessionrules::kMay ? "may" : mpsessionrules::RefusalName(r)) << (a < mpsessionrules::kCharMenu ? " " : "");
            }
        }
        else if (mpsession::CreateModel km; mpsession::ReadCreate(km, mpsession::OpenCreate()))
        {
            static const char* const kNames[mpsessionrules::kCreateButtons] = {"SelectShip", "Back"};
            const mpsessionrules::CreateState& s = km.state;
            out << "create chars=" << s.chars << " max=" << s.maxChars << " leaving=" << s.leaving << " modal=" << s.modal
                << " result=" << km.result << " edit_named=" << winplates::NameIs(km.edit, "CharacterName") << "\n";
            for (int i = 0; i < mpsessionrules::kCreateButtons; ++i)
                out << kNames[i] << " named=" << winplates::NameIs(km.button[i], kNames[i]) << " id=0x" << std::hex << km.id[i] << std::dec
                    << " shown=" << s.shown[i] << " enabled=" << s.enabled[i] << "\n";
            for (int a = mpsessionrules::kCreate; a <= mpsessionrules::kCreateBack; ++a)
            {
                const int r = mpsessionrules::CreateMay(s, a);
                out << mpsessionrules::ActionName(a) << ":" << (r == mpsessionrules::kMay ? "may" : mpsessionrules::RefusalName(r))
                    << (a < mpsessionrules::kCreateBack ? " " : "");
            }
        }
        else
            out << "no multiplayer front window open";
        *reply = out.str();
        return true;
    }
    if (cmd == "mpsessionpress") // mpsessionpress <select|connect|refresh|filter|back|accept|accountback|charselect|load|new|delete|charback|charmenu|
                                 // create|createback> [row]: the window's own, its rules first
    {
        std::istringstream in(rest);
        std::string name;
        int arg = 0;
        in >> name >> arg;
        int action = 0;
        for (int a = mpsessionrules::kSelect; a <= mpsessionrules::kCreateBack; ++a)
            if (std::string(mpsessionrules::ActionName(a)) != "?" && Lower(name) == mpsessionrules::ActionName(a))
                action = a;
        const char* why = "unknown action (select|connect|refresh|filter|back|accept|accountback|charselect|load|new|delete|charback|charmenu|"
                          "create|createback)";
        bool ok = false;
        // SET FILTER is refused here: its click opens ServerFilterDialog in the game's own modal loop (0x5637B0, docs\game\README.md
        // "The server list's REFRESH gate, SET FILTER's dialog"), which nothing on this channel closes (audit 185_ U1 VERIFY); the
        // page's action stays for a player's own press.
        if (action == mpsessionrules::kFilter)
            why = "SET FILTER opens the game's filter dialog in its own modal loop, which this channel cannot close (not pressed)";
        else if (action && action <= mpsessionrules::kBack)
            ok = mpsession::PressServer(action, arg, &why);
        else if (action && action <= mpsessionrules::kAccountBack)
            ok = mpsession::PressAccount(action, &why);
        else if (action && action <= mpsessionrules::kCharMenu)
            ok = mpsession::PressChar(action, arg, &why);
        else if (action)
            ok = mpsession::PressCreate(action, &why);
        *reply = ok ? "pressed " + name : std::string("mpsession press refused: ") + why;
        return true;
    }
    if (cmd == "mpchatmodel") // the multiplayer chat log (the game's store: the CHAT history's lines) and the CHAT / GROUP tabs' state and rules
    {
        mpchat::TabsModel tm;
        mpchat::ReadTabs(tm);
        const mpchatrules::TabState& s = tm.state;
        std::ostringstream out;
        out << "mpchat tabs mp=" << s.multiplayer << " open=0x" << std::hex << s.open << " held=0x" << s.held << " chat=0x" << s.button[0]
            << " group=0x" << s.button[1] << std::dec;
        for (int a : {mpchatrules::kChatTab, mpchatrules::kGroupTab})
            out << " " << mpchatrules::ActionName(a) << "=" << (mpchatrules::TabMay(s, a) ? mpchatrules::RefusalName(mpchatrules::TabMay(s, a)) : "ok");
        const auto lmHeap = std::make_unique<mpchat::LogModel>(); // (on the heap: LogLine[kMaxLines] is too big for the stack)
        mpchat::LogModel& lm = *lmHeap;
        if (!mpchat::ReadLog(lm))
            out << "\nmpchat log: not multiplayer";
        else if (!lm.read)
            out << "\nmpchat log: unread (" << lm.why << ")";
        else
        {
            out << "\nmpchat log store=0x" << std::hex << lm.store << std::dec << " capacity=" << lm.capacity << " generation=" << lm.generation
                << " lines=" << lm.count;
            for (int i = 0; i < lm.count; ++i)
            {
                const mpchat::LogLine& l = lm.lines[i];
                std::wstring t = l.text;
                for (wchar_t& c : t)
                    if (c == L'\n')
                        c = L'|';
                out << "\nline " << (i + 1) << " t=" << l.stamp / 1000 << " style=0x" << std::hex << l.style;
                if (l.hasTra)
                    out << " tra=0x" << l.tra << "/0x" << l.traMask;
                out << std::dec << (l.whole ? "" : " cut") << " [" << str::Narrow(t) << "]";
            }
        }
        *reply = out.str();
        return true;
    }
    if (cmd == "mpchatpress") // mpchatpress <chat|group> [room]: a press on the tab, as the strip's word (room: as the room's word), its rules first
    {
        std::istringstream in(rest);
        std::string name, from;
        in >> name >> from;
        int action = 0;
        for (int a : {mpchatrules::kChatTab, mpchatrules::kGroupTab})
            if (Lower(name) == mpchatrules::ActionName(a))
                action = a;
        const char* why = "unknown action (chat|group)";
        const bool ok = action && mpchat::PressTab(action, from == "room" ? mpchatrules::kFromRoom : mpchatrules::kFromStrip, &why);
        *reply = ok ? "pressed " + name : std::string("mpchat press refused: ") + why;
        return true;
    }
    if (cmd == "mpchatline") // mpchatline [next|prev]: the open chat line (CTID) and its recipient; next / prev = Tab / Shift+Tab, its rules first
    {
        std::istringstream in(rest);
        std::string step;
        in >> step;
        std::ostringstream out;
        if (step == "next" || step == "prev")
        {
            const char* why = "";
            const bool ok = mpchat::CycleRecipient(step == "next" ? mpchatrules::kNextRecipient : mpchatrules::kPrevRecipient, &why);
            out << (ok ? "stepped " + step : std::string("mpchat line refused: ") + why) << "\n";
        }
        mpchat::LineModel m;
        if (!mpchat::ReadLine(m))
            out << "mpchat line: not open";
        else
            out << "mpchat line shown=" << m.state.shown << " active=" << m.state.active << " mp=" << m.state.multiplayer << " table=" << m.state.table
                << " target=0x" << std::hex << m.state.target << std::dec << " word=[" << str::Narrow(m.word) << "] chars=" << m.chars << "/"
                << m.maxChars << " caret=" << m.caret << " text=[" << str::Narrow(m.text) << "] cycle="
                << (mpchatrules::CycleMay(m.state) ? mpchatrules::RefusalName(mpchatrules::CycleMay(m.state)) : "ok");
        *reply = out.str();
        return true;
    }
    if (cmd == "mpchatwin") // mpchatwin [select <row>]: the open CHAT window as the page reads it (rows, recipient, the log's split names)
    {
        std::istringstream in(rest);
        std::string what;
        int row = -1;
        in >> what >> row;
        const u32 root = static_cast<u32>(uiclick::FindVisible(mpchat::kWindowName));
        const auto mHeap = std::make_unique<mpchat::WindowModel>(); // (on the heap: its LogModel is too big for the stack)
        mpchat::WindowModel& m = *mHeap;
        std::ostringstream out;
        if (!root || !mpchat::ReadWindow(m, root))
        {
            *reply = "mpchat window: not open";
            return true;
        }
        if (what == "select")
        {
            const char* why = "";
            out << (mpchat::SelectRecipient(m, row, &why) ? "selected row " + std::to_string(row) : std::string("mpchat select refused: ") + why) << "\n";
        }
        out << "mpchat window read=" << m.read << (m.read ? "" : std::string(" (") + m.why + ")") << " recipient=0x" << std::hex << m.recipient
            << std::dec << " [" << str::Narrow(m.recipientName) << "] system=[" << str::Narrow(m.system) << "] rows=" << m.rows.size()
            << " players=" << m.players << " log=" << m.log.count;
        for (size_t i = 0; i < m.rows.size(); ++i)
            out << "\nrow " << i << " id=0x" << std::hex << m.rows[i].id << std::dec << (m.rows[i].channel ? " channel" : " player")
                << (m.rows[i].selectable ? "" : " off") << " game=" << m.rows[i].gameRow << " [" << str::Narrow(m.rows[i].name) << "]";
        for (int i = 0; i < m.log.count; ++i)
        {
            const mpchat::LogLine& l = m.log.lines[i];
            out << "\nlog " << (i + 1) << " name=" << l.nameLen << " pieces=";
            for (const mpchat::LogLine::Piece& p : l.pieces)
                out << p.at << (p.coloured ? ":" : ":-") << std::hex << (p.coloured ? p.rgb : 0) << std::dec << " ";
            out << "[" << str::Narrow(l.text) << "]";
        }
        *reply = out.str();
        return true;
    }
    if (cmd == "prefsmodel") // the game's open Options screen's model (NN_Preferences): its page, question, buttons, the CONTROLS page's keys
    {
        prefsscreen::Model m;
        const u32 w = prefsscreen::Open();
        if (!w || !prefsscreen::Read(m, w))
        {
            *reply = "options screen not open";
            return true;
        }
        const prefsrules::State& s = m.state;
        std::ostringstream out;
        out << "page=" << prefsrules::PageName(s.page) << " target=" << prefsrules::PageName(s.target) << " in_game=" << s.inGame
            << " turning=" << s.turning << " question=" << prefsrules::QuestionName(s.question) << " title=" << str::Narrow(m.title)
            << " words=" << (m.question.empty() ? "-" : str::Narrow(m.question)) << " seconds_left=" << m.secondsLeft << "\n";
        out << "tabs=";
        for (int i = 0; i < prefsrules::kPages; ++i)
            out << s.tab[i];
        out << " close=" << s.close << " defaults=" << s.defaults << " cancel=" << s.cancel << " yes=" << s.yes << " no=" << s.no
            << " groups=" << s.subTab[0] << s.subTab[1] << s.subTab[2] << " keys_shown=";
        int keys = 0;
        for (bool k : s.rowKey)
            keys += k;
        out << keys << " keys_changed=" << m.keysChanged << " capture_command=" << m.captureCommand << " capture_secondary=" << m.captureSecondary
            << " conflict=" << m.conflict << "\n";
        for (int a = prefsrules::kFirstAction; a <= prefsrules::kLastAction; ++a)
        {
            const int r = prefsrules::ActionMay(s, a, 0);
            const int e = prefsrules::EffectOf(s, a); // (a page button's own: prefspress names it)
            out << prefsrules::ActionName(a) << ":" << (r == prefsrules::kMay ? "may" : prefsrules::RefusalName(r)) << "/"
                << prefsrules::EffectName(e) << (a < prefsrules::kLastAction ? " " : "");
        }
        *reply = out.str();
        return true;
    }
    if (cmd == "prefspress") // prefspress <tab|close|defaults|cancel|yes|no|group|key> [arg]: the window's own button, its rules first
    {
        std::istringstream in(rest);
        std::string name;
        int arg = 0;
        in >> name >> arg;
        int action = 0;
        for (int a = prefsrules::kFirstAction; a <= prefsrules::kLastAction; ++a)
            if (Lower(name) == prefsrules::ActionName(a))
                action = a;
        const char* why = "unknown action (tab|close|defaults|cancel|yes|no|group|key)";
        int effect = prefsrules::kActs;
        *reply = action && prefsscreen::Press(action, arg, &why, &effect)
                     ? "pressed " + name + " (" + prefsrules::EffectName(effect) + ")"
                     : std::string("prefs press refused: ") + why;
        return true;
    }
    if (cmd == "textmodel") // the focused text edit's model (text entry, audit 176_ U7): the focus, the edit's text, caret and limits
    {
        textscreen::Model m;
        if (!textscreen::Read(m))
        {
            *reply = "text: no control has the keyboard focus";
            return true;
        }
        const textrules::State& s = m.state;
        if (!s.textEdit)
        {
            *reply = "text: the focus is not a text edit";
            return true;
        }
        std::ostringstream out;
        out << "edit=" << (m.name.empty() ? "-" : m.name) << " vt=0x" << std::hex << m.vt << std::dec << " shown=" << s.shown
            << " chars=" << s.chars << " caret=" << s.caret << " max=" << s.maxChars << " case=" << s.caseMode << " selection=" << s.selection
            << " next_char=" << textrules::CharEffectName(textrules::CharEffectOf(s, false)) << " text=[" << str::Narrow(m.text) << "]";
        *reply = out.str();
        return true;
    }
    if (cmd == "textpress") // textpress <char <code>|type <text>|backspace|enter>: what a keyboard sends to the focused edit, its rules first
    {
        std::istringstream in(rest);
        std::string name;
        in >> name;
        name = Lower(name);
        const char* why = "unknown action (char|type|backspace|enter)";
        if (name == "type")
        {
            std::string text;
            std::getline(in, text);
            if (!text.empty() && text[0] == ' ')
                text.erase(0, 1);
            const int n = textscreen::Type(str::Widen(text));
            *reply = "typed " + std::to_string(n) + " of " + std::to_string(text.size());
            return true;
        }
        int arg = 0;
        const int action = name == "char" ? textrules::kChar : name == "backspace" ? textrules::kBackspace : name == "enter" ? textrules::kEnter : 0;
        if (action == textrules::kChar && (!(in >> arg) || arg <= 0))
        {
            *reply = "text press refused: char needs a character code";
            return true;
        }
        const bool ok = action && textscreen::Press(action, arg, &why);
        *reply = ok ? "pressed " + name : std::string("text press refused: ") + why;
        return true;
    }
    if (cmd == "pausecodes")
    {
        const u32 p = PauseMenu();
        if (!p)
        {
            *reply = "pause menu not open";
            return true;
        }
        std::ostringstream out;
        for (int i = 0; i < 5; ++i)
        {
            const u32 box = Mem<u32>(p + 0x338 + 4 * i);
            out << "PauseButtonBox" << i << " ctl " << std::hex << box << " code " << std::dec
                << Mem<u32>(p + 0x360 + 4 * i) << "\n";
        }
        *reply = out.str();
        return true;
    }
    if (cmd == "menu") // menu <new|load|multiplayer|options|exit>: main menu button, native
    {
        static const struct
        {
            const char* name;
            u32 id;
        } kButtons[] = {{"new", kNewGame},
                        {"load", kLoadGame},
                        {"multiplayer", kMultiplayer},
                        {"options", kOptions},
                        {"exit", kExit}};
        for (const auto& b : kButtons)
            if (Lower(rest) == b.name)
            {
                ClickMainButton(b.id, reply);
                return true;
            }
        *reply = "usage: menu new|load|multiplayer|options|exit";
        return true;
    }
    if (cmd == "pendingload") // the game's pending-load CHARACTER_ID (menu::PendingLoad)
    {
        const std::string id = PendingLoad();
        *reply = id.empty() ? (exe::PendingLoadId.ok() ? "pending load: none" : "pending load: symbol unresolved")
                            : "pending load: " + id;
        return true;
    }
    if (cmd == "saves") // the open load screen's save list
    {
        std::ostringstream out;
        const std::vector<SaveEntry> s = Saves();
        for (const SaveEntry& e : s)
            out << e.index << " " << e.id << "\n";
        out << "saves " << s.size()
            << (CharSelect()   ? " (main menu load screen)"
                : LoadScreen() ? " (in-game load screen)"
                               : " (no load screen open)");
        *reply = out.str();
        return true;
    }
    if (cmd == "loadsave") // loadsave <file>: load that save through the open load screen
    {
        Load(rest, reply);
        return true;
    }
    return false;
}
} // namespace menu
