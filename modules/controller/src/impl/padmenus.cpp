// The game's menu screens on the pad - see padmenus.h. Screen facts (verified in game 25 Oct 2026, instance 6, HDE
// 0.7.1; docs\game\menus.md "Main menu, load screens, pause menu"): the main menu's five unnamed front buttons (ids
// 0x10 New Game ...); the front-end load screen `LoadCharacter` / `DeleteCharacter` / `MainMenu` with the list
// `CharSelDesc` and its bar `CharScroll`; the in-game NN_LoadSave with `LoadSave_LoadGame` or `LoadSave_SaveGame`,
// `LoadSave_Delete`, `LoadSave_MainMenu`, `LoadSave_ResumeGame`, `LoadSave_Close`, an unnamed game list (vt VtGameList)
// and `LoadSave_Scroll`; the save screen's description edit `LoadSave_Edit2` (vt 0x5E5BD4: entries of 12 bytes at
// +0x4C8 / +0x4CC, the caret +0x49C, the maximum length +0x510 (30 here), its key handler at +0x498 = the key focus; text
// arrives through the game's WM_CHAR path: fl::SendChar); the pause menu's boxes by their action code (1 Resume); the
// death dialog's `LoadAutosaveButton`; the chat's `CTID` (the edit itself, the mode stays `space`).
#include "padmenus.h"

#include "dimouse.h"
#include "game/events.h"
#include "game/fl.h"
#include "device.h"
#include "host.h"
#include "log.h"
#include "newgame.h"
#include "osk.h"
#include "padbases.h" // NoteFrame / Overlay: the game's arrow on the menu screens
#include "promptbar.h"
#include "ui/typeblock.h"
#include "ui/ui.h"
#include "ui/uikit.h"
#include "ui/uiopt.h"
#include "ui/views.h"
#include "ui/winplates.h"
#include "str.h"
#include "game/menu.h"
#include "game/screens/dialog_screen.h"
#include "game/screens/front_screen.h"
#include "game/screens/mpsession_screen.h"
#include "game/screens/pause_screen.h"
#include "game/screens/prefs_screen.h"
#include "game/screens/question_rules.h"
#include "game/screens/saves_screen.h"
#include "game/screens/screen_rules.h"
#include "game/session.h"
#include "game/room.h"
#include "game/screens/missionbox_screen.h"

#include <cmath>
#include <sstream>

namespace newgame
{
bool MainMenuVisible();
u32 MainMenuButton(u32 id);
bool SelectedSave(std::string& file);
} // namespace newgame

namespace padmenus
{
enum class Screen
{
    None,
    MainMenu,
    LoadFront,
    LoadGame,
    Save,
    Pause,
    Death,
    Chat,
    Question, // a box of the game's that asks or says something, in its own look: NN_Confirm, NN_Exit, NN_Error, NN_Prompt (dialogscreen::Standing)
    Options, // the game's Options screen (in game and front end; FLvibed's own page is options_page's)
    Popup,   // the story / tutorial popup (NeuroNetMissionMessage: pub::Player::PopUpDialog's box, in space and docked)
    MpTable   // the multiplayer server list (ServerTable) or character list (CharacterTable): table controls
};
static bool HudMenu() { return views::HudMenuHeld(); } // a menu HUD 2 draws itself stands: the one place this layer asks
static const char* kScreenName[] = {"none", "mainmenu", "load", "load", "save", "pause", "death", "chat", "question", "options", "popup", "mptable"};
static_assert(sizeof(kScreenName) / sizeof(kScreenName[0]) == static_cast<int>(Screen::MpTable) + 1, "a name per Screen");
// The question that stands (Screen::Question): its window, which it is, its answers, and which of them the focus starts on and B gives
static dialogscreen::Box g_box;
static u32 g_boxRoot = 0;
static questionrules::Hands g_hands;
static const char* ScreenName(Screen s) // (a question by its kind)
{
    if (s != Screen::Question || g_box.fam < 0)
        return kScreenName[static_cast<int>(s)];
    return g_box.fam == winplates::kFamPrompt ? "mpprompt" : winplates::kFamilies[g_box.fam].label;
}

// The multiplayer lists: the table, the screen's action (CONNECT on the server list, LOAD on the character list), its
// back button. Rows from 1 (row 0 is never selectable: docs\game\multiplayer.md "Multiplayer").
struct MpTable
{
    u32 table = 0;
    const char* action = nullptr;
    const char* back = nullptr;
    bool characters = false;
};
static MpTable FindMpTable()
{
    MpTable t;
    if ((t.table = uiclick::FindVisible("CharacterTable")) != 0)
        t.action = "LoadCharacter", t.back = "Back", t.characters = true;
    else if ((t.table = uiclick::FindVisible("ServerTable")) != 0)
        t.action = "Connect", t.back = "MainMenu";
    return t;
}

// The next selectable row from the selection in direction dir (+1 down, -1 up); the first one when nothing is selected.
static bool StepMpRow(u32 table, int dir)
{
    const int rows = uiclick::TableRows(table), sel = uiclick::TableSelected(table);
    for (int r = sel < 1 ? 1 : sel + dir; r >= 1 && r < rows; r += dir)
        if (uiclick::SelectTableRow(table, r, false))
            return true;
    return false;
}

// The popup's buttons (Freelancer.exe's names; PopUpDialog's `buttons` bits 0x1 YES, 0x2 NO, 0x4 LATER, 0x8 OK - the
// story's tutorial boxes are 0x8, OK alone), and the same box's drop-cargo form (a pirate's demand, a scan's: DropCargoButton / DCCancelButton,
// docs\game\ui.md "The cargo demand"). It stands over the flight: a pad button an answer, by the one rule of every such box (question_rules.h)
struct PopupAsk
{
    std::vector<int> answers; // missionbox::Button
    questionrules::PadHands hands;
};
static PopupAsk Popup()
{
    PopupAsk p;
    const unsigned shown = missionboxscreen::Shown();
    std::vector<const char*> names;
    for (int i = 0; i < missionbox::kButtons; ++i)
        if (shown & missionbox::Bit(static_cast<missionbox::Button>(i)))
            p.answers.push_back(i), names.push_back(missionbox::kButtonName[i]);
    p.hands = questionrules::PadHandsOf(shown & missionbox::Bit(missionbox::DropCargo) ? questionrules::kDemand : questionrules::kMission, names);
    return p;
}
static uikit::Input g_input;
static bool g_owns = false;
static bool g_latch = false; // a consumed press holds the frames until every button is up (no leak into the dispatch)
static Screen g_screen = Screen::None;
static ULONGLONG g_since = 0;
static bool g_focused = false;
// a native click sequence on the focused list row: the virtual mouse button down, up, then the action
static std::string g_lastAction;

static bool Rd(u32 addr, void* out, size_t n)
{
    __try
    {
        memcpy(out, reinterpret_cast<const void*>(addr), n);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
template <typename T> static T RdOr(u32 addr, T def)
{
    T v;
    return Rd(addr, &v, sizeof(T)) ? v : def;
}

static const std::vector<ui::Item>& Items()
{
    // CollectAll: the front-end lists are found by the hit-test probe only (uiitems alike); the shared cache (the probe
    // again when the tree changed, else every 2 s; was: a fresh probe every 100 ms, ~7 ms each at 4K)
    return ui::CollectAllCached();
}
static const ui::Item* ItemOf(u32 ctl)
{
    for (const ui::Item& it : Items())
        if (it.ctl == ctl)
            return &it;
    return nullptr;
}
static unsigned g_snaps = 0; // FocusSnaps
static void SnapTo(u32 ctl)
{
    const ui::Item* it = ItemOf(ctl);
    if (!it)
        return;
    float x = it->x, y = it->y, rowH, firstRow;
    if (ui::ListRows(it->ctl, rowH, firstRow))
        y = firstRow;
    dimouse::MoveTo(x, y);
    ++g_snaps;
    Log("menus: focus %s (%.0f,%.0f)", it->name[0] ? it->name : "(unnamed)", x, y);
}
// the list control under the cursor (0 none)
static u32 ListUnderCursor()
{
    const std::vector<ui::Item>& items = Items();
    const int i = ui::FindAt(items, static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY()));
    return i >= 0 && ui::IsList(items[i].ctl) ? static_cast<u32>(items[i].ctl) : 0;
}
// The item under the game's cursor (0 none): the front buttons never report as hovered, so by rectangle.
static u32 CtlUnderCursor()
{
    const std::vector<ui::Item>& items = Items();
    const int i = ui::FindAt(items, static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY()));
    return i >= 0 ? static_cast<u32>(items[i].ctl) : 0;
}
// The data row of a load / save list under the cursor: the list's own hovered row (+0x7C, what its click handler
// selects; verified 25 Oct 2026 on the front list: 16 with the cursor on row 16, 13 three rows up - the row pitch
// ui::ListRows assumes for the front list (0.0318 H) is 0.029 H in HDE 0.7.1 at 4K, so geometry drifts a row after a
// dozen steps). Falls back to the geometry (0.029 H rows from the list's top, plus the scroll bar's first row) when the
// field is out of range. -1 none.
static int RowUnderCursor(u32 list, bool front)
{
    if (!list)
        return -1;
    const int rows = static_cast<int>(RdOr<u32>(list + 0x8A4, 0u));
    const int hovered = static_cast<int>(RdOr<u32>(list + 0x7C, 0xFFFFFFFFu));
    if (hovered >= 0 && (rows <= 0 || hovered < rows))
        return hovered;
    const ui::Item* it = ItemOf(list);
    if (!it)
        return -1;
    const float H = static_cast<float>(fl::ScreenHeight()), pitch = H * 0.029f;
    const u32 bar = uiclick::FindVisible(front ? "CharScroll" : "LoadSave_Scroll");
    const int first = bar ? static_cast<int>(RdOr<float>(bar + 0x3C8, 0.0f) + 0.5f) : 0;
    const int r = static_cast<int>((static_cast<float>(fl::MouseY()) - (it->y - it->hh)) / pitch);
    return r < 0 ? -1 : first + r;
}
// The front end's load screen (character select): one of its page's actions (core\game\screens\front_screen.h: a row's select is
// its list's own click, delete and back its own buttons), the outcome said as ClickNamed says a click's.
static bool FrontPress(int action, int arg, const char* what)
{
    const char* why = "";
    const bool ok = frontscreen::PressLoad(action, arg, &why);
    g_lastAction = std::string(what) + (ok ? " ok" : " failed");
    events::Push("menus %s %s", what, ok ? "ok" : "failed");
    Log("menus: %s -> front %s (%s)", what, frontrules::ActionName(action), ok ? "pressed" : why);
    return ok;
}
// The multiplayer server list: one of its page's actions (core\game\screens\mpsession_screen.h: CONNECT and MAIN MENU its own buttons'
// clicks), the outcome said as ClickNamed says a click's.
static bool ServerPress(int action, const char* what)
{
    const char* why = "";
    const bool ok = mpsession::PressServer(action, 0, &why);
    g_lastAction = std::string(what) + (ok ? " ok" : " failed");
    events::Push("menus %s %s", what, ok ? "ok" : "failed");
    Log("menus: %s -> servers %s (%s)", what, mpsessionrules::ActionName(action), ok ? "pressed" : why);
    return ok;
}
// The multiplayer character select: one of its page's actions (LOAD, NEW CHARACTER, BACK its own buttons' clicks; audit 185_ U2), said
// the same way.
static bool CharPress(int action, const char* what)
{
    const char* why = "";
    const bool ok = mpsession::PressChar(action, 0, &why);
    g_lastAction = std::string(what) + (ok ? " ok" : " failed");
    events::Push("menus %s %s", what, ok ? "ok" : "failed");
    Log("menus: %s -> characters %s (%s)", what, mpsessionrules::ActionName(action), ok ? "pressed" : why);
    return ok;
}
// The in-game window (NN_LoadSave): one of its page's actions (core\game\screens\saves_screen.h: a row's select is its list's
// own message vt[0x5C](0xF001, 0, row), the rest its own buttons), the outcome said as ClickNamed says a click's.
static bool SavesPress(int action, int arg, const char* what)
{
    const char* why = "";
    const bool ok = savesscreen::Press(action, arg, &why);
    g_lastAction = std::string(what) + (ok ? " ok" : " failed");
    events::Push("menus %s %s", what, ok ? "ok" : "failed");
    Log("menus: %s -> saves %s (%s)", what, savesrules::ActionName(action), ok ? "pressed" : why);
    return ok;
}
// Selects a row the way the list's own click does, through the window's page: the front list's (front_screen: the selected index
// +0x8AC and the screen's 0xF001 notification with the row object's item id), the in-game window's in load or save mode (the same
// notification with the row; the game's handler 0x486CA0 writes the selection +0xE88 / +0x1744 and the buttons' enabled bytes
// through 0x487CB0: a write of +0xE88 alone left DELETE grey, audit 139_ A). False when the row is out of range.
static bool SelectRow(bool front, int index)
{
    const char* why = "";
    return front ? frontscreen::PressLoad(frontrules::kSelect, index, &why) : savesscreen::Press(savesrules::kSelect, index, &why);
}

// The list's selection goes with the pad's focus, as on HUD 2's pages: one row lit, and the window's panel and buttons are of that row; not while
// saving (saves_rules.h FocusSelects). True: DELETE would act on the focused row now
static bool FollowRow(bool front, int row, bool saving)
{
    if (!savesrules::FocusSelects(saving ? savesrules::kSaveMode : savesrules::kLoadMode))
        return row >= 0; // (X selects it first)
    int selected = -1;
    bool deletes = false;
    const auto read = [&] {
        if (front)
        {
            frontscreen::LoadModel m;
            if (!frontscreen::ReadLoad(m, frontscreen::OpenLoad()))
                return false;
            selected = m.state.selected, deletes = m.state.shown[frontrules::kDeleteCharacter] && m.state.enabled[frontrules::kDeleteCharacter];
        }
        else
        {
            savesscreen::Model m;
            if (!savesscreen::Read(m, savesscreen::Open()))
                return false;
            selected = m.state.selected, deletes = m.state.shown[savesrules::kDeleteButton] && m.state.enabled[savesrules::kDeleteButton];
        }
        return true;
    };
    if (row < 0 || !read())
        return false;
    if (row != selected && SelectRow(front, row))
        (void)read();
    return row == selected && deletes;
}

static bool ClickNamed(const char* name, const char* what)
{
    const u32 ctl = uiclick::FindVisible(name);
    const bool ok = ctl && uiclick::Click(ctl);
    g_lastAction = std::string(what) + (ok ? " ok" : " failed");
    events::Push("menus %s %s", what, ok ? "ok" : "failed");
    Log("menus: %s -> %s (%s)", what, name, ok ? "clicked" : "not clickable");
    return ok;
}
static u32 CtlUnderCursor();
// A = the game's own click on the dialog button under the focus, natively (the free cursor's click needs the game's
// hover, which a game out of focus never recomputes - the harness gap); false when the focus is on none
static bool ClickFocused(std::initializer_list<const char*> names, const char* what)
{
    const u32 under = CtlUnderCursor();
    for (const char* n : names)
        if (under && uiclick::FindVisible(n) == under)
            return ClickNamed(n, what);
    return false;
}
// The pause menu's box with the given action code (1 Resume, 2 Save, 3 Load, 4 Options, 5 Quit), 0 none.
static Screen Detect()
{
    if (uiclick::FindVisible("CTID"))
        return Screen::Chat;
    // a question lies over the menu, the pause menu (its parent) or the load screen that asked it: before them
    int row = 0;
    if ((g_boxRoot = dialogscreen::Standing(g_box, row)) != 0)
    {
        std::vector<const char*> buttons;
        for (const dialogscreen::Answer& a : g_box.answers)
            buttons.push_back(a.button);
        g_hands = questionrules::HandsOf(row, buttons);
        return Screen::Question;
    }
    if (uiclick::FindVisible("LoadSave_SaveGame"))
        return Screen::Save;
    if (uiclick::FindVisible("LoadSave_LoadGame"))
        return Screen::LoadGame;
    // (before LoadFront: the multiplayer character list has a LoadCharacter button too)
    if (FindMpTable().table)
        return Screen::MpTable;
    if (uiclick::FindVisible("LoadCharacter"))
        return Screen::LoadFront;
    // (the multiplayer death dialog: RESPAWN / NEW CHARACTER / NEW SERVER / MAIN MENU, no autosave)
    if (uiclick::FindVisible("LoadAutosaveButton") || uiclick::FindVisible("RespawnButtonButton"))
        return Screen::Death;
    // the story / tutorial popup (the maintainer's attended run 26 Oct 2026: "Basics of Combat" in M01 had no pad prompt and
    // no pad bind - with the pad in flight the cursor is the crosshair, so the mode stays `space` and the menu pad code
    // never saw the box)
    if (missionboxscreen::Shown())
        return Screen::Popup;
    // the Options screen (FIX2: it was no screen here - no prompts, no focus, the arrow drawn, in game and in the front
    // end since D-MENUS; the in-game one hides the pause menu behind it): its page buttons by name, as padbases' modal
    // check (VideoButton / keymapButton) - before the pause menu
    if (uiclick::FindVisible("VideoButton") || uiclick::FindVisible("keymapButton"))
        return Screen::Options;
    if (menu::PauseMenu())
        return Screen::Pause;
    if (session::MainMenuVisible())
        return Screen::MainMenu;
    return Screen::None;
}

// ------------------------------------------------------------------ load / delete by the row under the cursor
static void LoadRow(bool front, u32 list)
{
    const int idx = RowUnderCursor(list, front);
    const std::vector<menu::SaveEntry> saves = menu::Saves();
    if (idx < 0 || idx >= static_cast<int>(saves.size()))
    {
        g_lastAction = "load: no row under the cursor";
        Log("menus: A on the list: row %d of %u", idx, static_cast<unsigned>(saves.size()));
        return;
    }
    std::string what;
    const std::string& file = saves[idx].id;
    session::NoteLoading(file);
    // the game's own select + load (CharSelectLoad / LoadSaveIndex); in game the load-by-index stays a direct call (silent, no panel
    // fill), as before the page: the window's LOAD button (savesscreen kLoad) waits on the maintainer's word (audit 176_ U2)
    const bool ok = menu::Load(file, &what);
    g_lastAction = "load " + file + (ok ? " ok" : " failed");
    events::Push("menus load row=%d %s %s", idx, file.c_str(), ok ? "ok" : "failed");
    Log("menus: %s", what.c_str());
}
static void DeleteRow(bool front, u32 list)
{
    const int idx = RowUnderCursor(list, front);
    if (!SelectRow(front, idx))
    {
        g_lastAction = "delete: no row";
        Log("menus: delete: row %d not selectable", idx);
        return;
    }
    events::Push("menus delete row=%d", idx);
    if (front) // the screen's own DELETE (its first press asks)
        FrontPress(frontrules::kDelete, 0, "delete");
    else // the window's own DELETE (refused on the game's own saves, the autosave and the restart: their DELETE is off)
        SavesPress(savesrules::kDelete, 0, "delete");
}

void Init() { g_input.Init(); }
void Shutdown() {}

static bool AnyButtonDown(const uikit::Input::PadExtra& x)
{
    return x.aDown || x.bDown || x.xDown || x.yDown || x.menuDown || x.viewDown || x.lbDown || x.rbDown;
}

void Update(float dt, const char* modeName)
{
    const bool owned = g_owns;
    g_owns = false;
    const uikit::UiInput in = g_input.Poll(dt, false);
    const uikit::Input::PadExtra x = g_input.Extra();
    if (owned && AnyButtonDown(x))
        g_latch = true; // the press that was consumed is still down
    if (g_latch)
    {
        if (!AnyButtonDown(x))
            g_latch = false;
        else
            g_owns = true;
    }
    const ULONGLONG now = flclock::WallMs64();
    // (this runs only while the pad is the device: a screen first seen after a pause - the box came up under the
    // keyboard and mouse, the pad's first press switched the device - has been up for a while: settled at once. The
    // 26 Oct 2026 test: B on a tutorial popup that came up under the mouse was held as the device switch's first press)
    static ULONGLONG lastRun = 0;
    const bool resumed = now - lastRun > 200;
    lastRun = now;
    if (HudMenu()) // (HUD 2's own menu reads the pad: no focus, no prompts and no press of ours, and none for what runs after us)
    {
        if (g_screen != Screen::None)
            Log("menus: screen %s -> HUD 2's menu", ScreenName(g_screen));
        g_screen = Screen::None, g_focused = false, g_owns = true;
        padbases::NoteFrame(true), padbases::NoteHideArrow();
        if (osk::IsOpen()) // (the save page's name: it has the presses until it closes)
            osk::Input(in, x);
        else if (newgame::PromptOpen()) // (... and the choice of a new game)
            session::MainMenuVisible() ? newgame::PromptInput(in, x) : newgame::ClosePrompt();
        return;
    }
    static std::string said = kScreenName[0]; // (its name as it came: a question's box is gone when it goes)
    static u32 shownBox = 0;
    const Screen s = Detect();
    if (s != g_screen || (s == Screen::Question && g_boxRoot != shownBox))
    {
        Log("menus: screen %s -> %s (%s)", said.c_str(), ScreenName(s), modeName ? modeName : "");
        const Screen was = g_screen;
        g_screen = s, said = ScreenName(s), shownBox = g_boxRoot;
        g_since = resumed && s == Screen::Popup ? now - 1000 : now;
        g_focused = false;
        // a question answered leaves the focus where it was asked: the screen under it is the same, its row or button in hand
        static struct
        {
            Screen screen;
            float x, y;
        } under = {Screen::None, 0, 0};
        if (s == Screen::Question && was != Screen::Question)
            under = {was, static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY())};
        else if (was == Screen::Question && s == under.screen)
        {
            dimouse::MoveTo(under.x, under.y);
            ++g_snaps, g_focused = true;
            Log("menus: focus back (%.0f,%.0f)", under.x, under.y);
        }
        if (osk::IsOpen() && !(s == Screen::Save && osk::Current() == osk::Purpose::Save))
            osk::Close();
        if (s == Screen::Chat)
            osk::Open(osk::Purpose::Chat);
    }
    // the game's arrow on the menu screens (padbases owns the decision; the chat in flight keeps the flight cursor)
    padbases::NoteFrame(s != Screen::None && s != Screen::Chat && s != Screen::Popup); // (the popup: natively, no arrow)
    // ... but the cargo demand's box switches the game's cursor to the arrow wherever the pad's aim stands (it sat on the
    // box's title): the pad answers it by A / B and its stick flies, so the arrow hides while the pad is the device (a real
    // mouse's move hands the device back and the arrow returns: padbases::Overlay)
    if (s == Screen::Popup && uiclick::FindVisible("DropCargoButton"))
        padbases::NoteHideArrow();
    if (osk::IsOpen())
    {
        osk::Input(in, x);
        g_owns = true;
        return;
    }
    if (newgame::PromptOpen())
    {
        if (s != Screen::MainMenu)
            newgame::ClosePrompt();
        else
        {
            newgame::PromptInput(in, x);
            g_owns = true;
            return;
        }
    }
    // a question HUD 2 stands for: its box answers, drawn and settled (h2_ask.h Pad), no button of the game's is pressed from here; the cases
    // below are the game's own boxes
    if (const int q = views::HudQuestion(in.accept, in.back, x.x); q != views::kQuestionNone)
    {
        if (q == views::kQuestionAll)
            padbases::NoteHideArrow(); // (its focus is on its answers)
        // (over a flight that runs on, the other buttons stay the ship's; X is the box's where it has a third answer)
        g_owns = q == views::kQuestionAll || in.accept || in.back || (x.x && Popup().hands.x >= 0);
        g_since = now, g_focused = false;                          // (left to the game after all: the player sees it only from then)
        return;
    }
    const bool settled = now - g_since > screens::kDeafMs; // after UpdateUiNav's own auto-focus of the new window
    switch (s)
    {
    case Screen::MainMenu:
    {
        const u32 newGame = session::MainMenuButton(menu::kNewGame);
        const ui::Item* ng = newGame ? ItemOf(newGame) : nullptr;
        if (!g_focused && settled && ng && ng->x > ng->hw) // once the game's menu animation has slid it on screen
            SnapTo(newGame), g_focused = true;
        static const promptbar::Prompt p[] = {{glyphs::A, L"SELECT"}};
        promptbar::Set("mainmenu", p, 1, false, 10);
        const u32 under = in.accept ? CtlUnderCursor() : 0;
        if (in.accept && newGame && under == newGame)
        {
            newgame::OpenPrompt();
            g_owns = true;
        }
        else if (under)
        {
            // the other front buttons by the menu's own click through its page (core\game\screens\front_screen.h: menu::ClickMainButton,
            // the parent's 0x3004 with the button's id), not the cursor's - out of focus the game's hover never moves onto them
            const u32 id = RdOr<u32>(under + 0xEC, 0u);
            const char* why = "";
            if ((id == menu::kLoadGame || id == menu::kMultiplayer || id == menu::kOptions || id == menu::kExit) &&
                session::MainMenuButton(id) == under && frontscreen::PressMain(frontrules::MainActionOf(id), &why))
            {
                events::Push("menus main-menu button 0x%X", id);
                g_owns = true;
            }
        }
        if (in.back)
            g_owns = true; // B does nothing here (no Escape)
        break;
    }
    case Screen::MpTable:
    {
        const MpTable t = FindMpTable();
        // the first row selected as the screen settles (a server found by the LAN search, the account's first character)
        if (!g_focused && settled && uiclick::TableSelected(t.table) < 1)
            g_focused = StepMpRow(t.table, +1);
        const bool canAct = t.action && uiclick::FindVisible(t.action);
        // A: the action once the game enables it (a row selected); Y: a new character (the character list only); B: back
        promptbar::Prompt p[3];
        int n = 0;
        if (canAct)
            p[n++] = {glyphs::A, t.characters ? L"LOAD" : L"CONNECT"};
        if (t.characters)
            p[n++] = {glyphs::Y, L"NEW CHARACTER"};
        p[n++] = {glyphs::B, L"BACK"};
        promptbar::Set("mptable", p, n, false, 10);
        if (in.up || in.down)
        {
            StepMpRow(t.table, in.down ? +1 : -1);
            g_owns = true;
        }
        else if (in.accept && canAct)
        {
            if (t.characters)
                CharPress(mpsessionrules::kLoad, "load character"); // the character select's own LOAD, through its page
            else
                ServerPress(mpsessionrules::kConnect, "connect"); // the server list's own CONNECT, through its page
            g_owns = true;
        }
        else if (x.y && t.characters)
        {
            CharPress(mpsessionrules::kNewCharacter, "new character"); // its own NEW CHARACTER, through its page
            g_owns = true;
        }
        else if (in.back)
        {
            if (t.characters)
                CharPress(mpsessionrules::kCharBack, "back"); // its own BACK (to the server list), through its page
            else
                ServerPress(mpsessionrules::kBack, "back"); // the server list's own MAIN MENU, through its page
            g_owns = true;
        }
        break;
    }
    case Screen::LoadFront:
    case Screen::LoadGame:
    {
        const bool front = s == Screen::LoadFront;
        const u32 list = ListUnderCursor();
        const bool deletes = FollowRow(front, RowUnderCursor(list, front), false);
        promptbar::Prompt p[] = {{glyphs::A, L"LOAD"}, {glyphs::X, L"DELETE"}, {glyphs::RS, L"SCROLL"}, {glyphs::B, L"BACK"}};
        p[1].enabled = deletes;
        promptbar::Set("load", p, 4, false, 10);
        if (in.accept && list)
        {
            LoadRow(front, list);
            g_owns = true;
        }
        else if (x.x && list && deletes)
        {
            DeleteRow(front, list); // a press into the game's own confirm: the dialog is the friction, no hold on a destructive action
            g_owns = true;
        }
        else if (x.xDown)
            g_owns = true; // (no right click while X is held here)
        else if (in.back)
        {
            if (front)
                FrontPress(frontrules::kBack, 0, "back"); // the screen's own MainMenu button
            else
                SavesPress(savesrules::kClose, 0, "back"); // the window's own X
            g_owns = true;
        }
        break;
    }
    case Screen::Save:
    {
        const u32 list = ListUnderCursor();
        const bool deletes = FollowRow(false, RowUnderCursor(list, false), true);
        promptbar::Prompt p[] = {{glyphs::A, list ? L"SELECT" : L"SAVE"}, {glyphs::Y, L"KEYBOARD"}, {glyphs::X, L"DELETE"}, {glyphs::RS, L"SCROLL"}, {glyphs::B, L"CLOSE"}};
        p[2].enabled = deletes;
        promptbar::Set("save", p, 5, false, 10);
        if (in.accept && !list)
        {
            SavesPress(savesrules::kSave, 0, "save"); // the window's own SAVE (its overwrite confirm, IDS 1798, is the game's)
            g_owns = true;
        }
        else if (x.y)
        {
            osk::Open(osk::Purpose::Save);
            g_owns = true;
        }
        else if (x.x && list && deletes)
        {
            DeleteRow(false, list);
            g_owns = true;
        }
        else if (x.xDown)
            g_owns = true;
        else if (in.back)
        {
            SavesPress(savesrules::kClose, 0, "close"); // the window's own X
            g_owns = true;
        }
        break;
    }
    case Screen::Pause:
    {
        // (the page's actions: core\game\screens\pause_screen.h; B = the game's own Escape path, code 1 = Resume, by its button)
        const u32 resume = pausescreen::BoxOf(pausescreen::Open(), pauserules::kCancelCode);
        if (!g_focused && settled && resume)
            SnapTo(resume), g_focused = true;
        static const promptbar::Prompt p[] = {{glyphs::A, L"SELECT"}, {glyphs::B, L"RESUME"}};
        promptbar::Set("pause", p, 2, false, 10);
        if (in.back)
        {
            const char* why = "";
            const bool ok = resume && pausescreen::Press(pauserules::kCancelCode, &why);
            g_lastAction = ok ? "resume ok" : "resume failed";
            events::Push("menus resume %s", ok ? "ok" : "failed");
            if (!ok)
                fl::TapKey(VK_ESCAPE); // the game's own close of the menu
            g_owns = true;
        }
        break;
    }
    case Screen::Question:
    {
        // a box of the game's that asks: the focus on the answer its row names, A the focused one, B the one that changes nothing
        // (question_rules.h, HUD 2's rule too), each by the game's own button (the free cursor's click needs the game's hover, which a game out
        // of focus never recomputes)
        const int n = static_cast<int>(g_box.answers.size());
        const auto ctl = [](int i) { return i >= 0 ? dialogscreen::AnswerCtl(g_boxRoot, g_box.answers[static_cast<size_t>(i)].button) : 0; };
        const auto word = [](int i) { const std::wstring& w = g_box.answers[static_cast<size_t>(i)].word; return w.empty() ? std::wstring(L"BACK") : str::Upper(w); };
        if (const u32 first = ctl(g_hands.first); !g_focused && settled && first && ItemOf(first))
            SnapTo(first), g_focused = true;
        // (by the answers' own places: what lies under the cursor may be a list of the window the question stands over)
        int at = n == 1 ? 0 : -1;
        for (int i = 0; i < n; ++i)
            if (const ui::Item* it = ItemOf(ctl(i)); it && std::fabs(static_cast<float>(fl::MouseX()) - it->x) <= it->hw && std::fabs(static_cast<float>(fl::MouseY()) - it->y) <= it->hh)
                at = i;
        const std::wstring a = at >= 0 ? word(at) : L"SELECT", b = word(g_hands.esc);
        promptbar::Prompt p[3];
        int k = 0;
        p[k++] = {glyphs::A, a.c_str()};
        if (n > 1)
        {
            const ui::Item *i0 = ItemOf(ctl(0)), *i1 = ItemOf(ctl(1));
            const bool rows = i0 && i1 && std::fabs(i0->y - i1->y) > std::fabs(i0->x - i1->x); // (one under the other)
            p[k++] = {rows ? glyphs::DU : glyphs::DL, L"NAVIGATE", false, rows ? glyphs::DD : glyphs::DR};
            p[k++] = {glyphs::B, b.c_str()};
        }
        promptbar::Set(ScreenName(s), p, k, true, 10);
        if (!in.accept && !in.back)
            break;
        g_owns = true; // (inside the box's first moment: held)
        const int give = in.accept ? at : g_hands.esc;
        if (settled && give >= 0)
        {
            const char* const button = g_box.answers[static_cast<size_t>(give)].button;
            const bool ok = dialogscreen::Press(g_boxRoot, button);
            g_lastAction = std::string(ScreenName(s)) + (ok ? " answered" : " failed");
            events::Push("menus %s %s %s", ScreenName(s), button, ok ? "ok" : "failed");
            Log("menus: %s -> %s (%s)", ScreenName(s), button, ok ? "clicked" : "not clickable");
            if (!ok && in.back)
                fl::TapKey(VK_ESCAPE); // the game's own cancel of the question
        }
        break;
    }
    case Screen::Death:
    {
        // single player: a button each, every choice in the lane (issue 50: the screen a HUD 2 page; the maintainer's rule, every button but shoulders, Menu, View)
        // - A LOAD AUTOSAVE, X LOAD GAME, Y MAIN MENU, the game's own buttons clicked natively; B does nothing on purpose
        if (uiclick::FindVisible("LoadAutosaveButton"))
        {
            static promptbar::Prompt p[3];
            int n = 0;
            if (uiclick::FindVisible("LoadAutosaveButton"))
                p[n++] = {glyphs::A, L"LOAD AUTOSAVE"};
            if (uiclick::FindVisible("LoadSavegameButton"))
                p[n++] = {glyphs::X, L"LOAD GAME"};
            if (uiclick::FindVisible("MainMenuButton"))
                p[n++] = {glyphs::Y, L"MAIN MENU"};
            promptbar::Set("death", p, n, true, 10);
            if (settled && in.accept && ClickNamed("LoadAutosaveButton", "death autosave"))
                g_owns = true;
            else if (settled && x.x && ClickNamed("LoadSavegameButton", "death load game"))
                g_owns = true;
            else if (settled && x.y && ClickNamed("MainMenuButton", "death main menu"))
                g_owns = true;
            if (in.back || in.accept || x.x || x.y)
                g_owns = true;
            break;
        }
        // (FIX2: the focus on LOAD AUTOSAVE once the dialog is up, so A SELECT has a mark - the game's own rollover)
        // (multiplayer: the focus on RESPAWN)
        const u32 first = uiclick::FindVisible("RespawnButtonButton");
        if (!g_focused && settled && first && ItemOf(first))
            SnapTo(first), g_focused = true;
        static const promptbar::Prompt p[] = {{glyphs::A, L"SELECT"}};
        promptbar::Set("death", p, 1, true, 10);
        // A: the focused button natively (single player's and multiplayer's dialogs; the D-pad focus moves between them)
        if (in.accept && settled &&
            ClickFocused({"LoadAutosaveButton", "LoadSavegameButton", "MainMenuButton", "RespawnButtonButton",
                          "NewPlayerButtonButton", "NewServerButtonButton"},
                         "death select"))
            g_owns = true;
        if (in.back)
            g_owns = true; // B does nothing here on purpose
        break;
    }
    case Screen::Options:
    {
        // the focus on entry: the first page button the player can click (the current page's button is disabled: not
        // clickable, so not among the items) - the pad then walks the page with the generic D-pad focus; A = the
        // game's click under the focus (the generic dispatch); B = the screen's own way back: the close X in game,
        // MAIN MENU in the front end (the game's buttons, natively)
        // (once the screen's slide has stopped: the button's rect the same as the frame before - the front end slides it in)
        // (not the current page's: in game it stays clickable, its caption in the game's selected yellow - text +0x348,
        // bytes R G B A, red well above blue; the normal caption is light blue 87 C3 E0)
        static float lastX = -1, lastY = -1;
        static const char* const tabs[][2] = {{"interfaceButton", "InterfaceText"}, {"keymapButton", "keymapText"},
                                              {"VideoButton", "VideoText"},         {"AudioButton", "AudioText"},
                                              {"CreditsButton", "CreditsText"}};
        // (the game lights the current page's caption ~1.5 s after the front end's screen opens: until one is lit - at
        // most 3 s - the current page is not known and no snap is made)
        bool anyLit = false;
        for (const auto& tb : tabs)
            if (const u32 cap = uiclick::FindVisible(tb[1]))
            {
                const u32 c = RdOr<u32>(cap + 0x348, 0u);
                anyLit |= (c & 0xFF) > ((c >> 16) & 0xFF) + 0x40;
            }
        if (!g_focused && settled && (anyLit || now - g_since > 3000))
            for (const auto& tb : tabs)
                if (const u32 b = uiclick::FindVisible(tb[0]))
                    if (const ui::Item* it = ItemOf(b))
                    {
                        const u32 cap = uiclick::FindVisible(tb[1]);
                        const u32 c = cap ? RdOr<u32>(cap + 0x348, 0u) : 0;
                        // (and no disabled button: state +0x6C bit 8 clear - not clickable)
                        if ((c & 0xFF) > ((c >> 16) & 0xFF) + 0x40 || !(RdOr<u8>(b + 0x6C, 0) & 8))
                            continue; // the current page, or not clickable

                        // (still for 200 ms and wholly on the screen: the probe's cache refreshes every 50 ms at
                        // most, so two frames alike say nothing - the front end's first snap landed at x 1, mid-slide)
                        static ULONGLONG stillSince = 0;
                        if (it->x != lastX || it->y != lastY)
                            stillSince = now;
                        else if (now - stillSince >= 200 && it->x - it->hw >= 0)
                            SnapTo(b), g_focused = true;
                        lastX = it->x, lastY = it->y;
                        break;
                    }
        static const promptbar::Prompt p[] = {{glyphs::A, L"SELECT"}, {glyphs::B, L"BACK"}};
        promptbar::Set("options", p, 2, false, 10);
        // (B: the page's close, core\game\screens\prefs_screen.h: the window's close X when it shows, else its MainMenuButton -
        // the same buttons by the window's own fields; pressed whatever the window then does with it, as the click was before)
        if (in.back)
        {
            const char* why = "";
            const bool ok = prefsscreen::Press(prefsrules::kClose, 0, &why);
            g_lastAction = ok ? "options back ok" : "options back failed";
            events::Push("menus options back %s", ok ? "ok" : "failed");
            Log("menus: options back -> options close (%s)", ok ? "pressed" : why);
            if (!ok)
                fl::TapKey(VK_ESCAPE);
            g_owns = true;
        }
        break;
    }
    case Screen::Popup:
    {
        // the game's own buttons, natively (uiclick: no cursor - the box sits over the flight view where the pad's cursor is the crosshair)
        const PopupAsk box = Popup();
        const questionrules::PadHands& h = box.hands;
        const auto word = [&](int i) { return missionbox::kButtonWord[box.answers[static_cast<size_t>(i)]]; };
        promptbar::Prompt p[3];
        int n = 0;
        if (h.a >= 0)
            p[n++] = {glyphs::A, word(h.a)};
        if (h.x >= 0)
            p[n++] = {glyphs::X, word(h.x)};
        if (h.b >= 0)
            p[n++] = {glyphs::B, h.b == h.a ? L"CLOSE" : word(h.b)};
        promptbar::Set("popup", p, n, true, 10);
        const int give = in.accept ? h.a : in.back ? h.b : x.x ? h.x : -1;
        if (give < 0)
            break;
        g_owns = true; // (inside the box's first moment: held, not a flight action)
        if (settled)
            ClickNamed(missionbox::kButtonName[box.answers[static_cast<size_t>(give)]], "popup answer");
        break;
    }
    case Screen::Chat: // the OSK handles it (opened at the screen change; closed when CTID goes)
    case Screen::None: break;
    }
}

bool OwnsInput() { return g_owns; }

void Idle(float dt)
{
    // the pad's edges stay current while another layer drives the pad (FLUF's windows): the press that closed FLUF's
    // window is not a new press here the next frame (one B closed the palette AND the tutorial popup)
    (void)g_input.Poll(dt, false);
    g_owns = false;
}

bool OnRawKey(int vk, bool down, bool)
{
    // a real key: the player went to the keyboard - FLvibed's prompt and keyboard step aside (never swallowed, except
    // Escape while the New Game prompt is up, which only closes the prompt)
    if (!down)
        return false;
    if (newgame::PromptOpen() && vk == VK_ESCAPE)
    {
        newgame::ClosePrompt();
        return true;
    }
    if (osk::IsOpen() && vk != VK_SHIFT && vk != VK_CONTROL && vk != VK_MENU)
        osk::Close();
    return false;
}

void Draw()
{
    padbases::Overlay(); // the pad screens' arrow decision, or their stand-down when no pad frame ran (every pass)
    if (HudMenu() || typeblock::OverPage()) // (over HUD 2's menu or its CHAT page, so after it: views.h DrawOver)
        return;
    newgame::Draw(); // the prompt and the load screens' tags
    osk::Draw();     // (the prompt bar is drawn by OnRenderOverlay itself, after every pad screen)
}

bool OutsideModalBox(uintptr_t ctl)
{
    // NN_Confirm is a child of NN_Pause (docs\game\menus.md "The pause menu"), so its YES / NO share their top-level window with the pause menu's boxes and the
    // root filter keeps both: the D-pad's Up / Down walked from the question onto RESUME, SAVE ... behind it (item 4 of audit 133_, measured 14 Nov 2026)
    const u32 box = g_screen == Screen::Question ? g_boxRoot : 0;
    if (!box)
        return false;
    u32 c = static_cast<u32>(ctl);
    for (int i = 0; c && i < 8; ++i, c = RdOr<u32>(c + 4, 0u))
        if (c == box)
            return false;
    return true;
}

unsigned FocusSnaps() { return g_snaps; }

uintptr_t ModalRoot()
{
    u32 mark = 0; // a control every such window shows and lets be pressed
    switch (g_screen)
    {
    case Screen::Question: mark = dialogscreen::AnswerCtl(g_boxRoot, g_box.answers[0].button); break;
    case Screen::Save:
    case Screen::LoadGame: mark = uiclick::FindVisible("LoadSave_Close"); break;
    case Screen::Pause: mark = pausescreen::BoxOf(pausescreen::Open(), pauserules::kCancelCode); break;
    case Screen::Options: mark = uiclick::FindVisible("PreferencesCloseButton"); break;
    default: break;
    }
    const ui::Item* it = mark ? ItemOf(mark) : nullptr;
    return it ? it->root : 0;
}

std::string Status()
{
    std::ostringstream o;
    o << "menus screen=" << ScreenName(g_screen) << " owns=" << g_owns << " focused=" << g_focused
      << " device=" << (device::Pad() ? "pad" : "kbm")
      << " last=" << (g_lastAction.empty() ? "-" : g_lastAction) << "\n"
      << osk::Status() << "\n" << newgame::Status() << "\n" << promptbar::Status();
    return o.str();
}

std::string Command(std::istream& in)
{
    std::string sub;
    in >> sub;
    if (sub == "row") // menus row: the list under the cursor, its hovered-row field and the row this code would act on
    {
        const u32 list = ListUnderCursor();
        std::ostringstream o;
        o << "list=" << std::hex << list << std::dec << " hovered(+0x7C)=" << (list ? static_cast<int>(RdOr<u32>(list + 0x7C, 0xFFFFFFFFu)) : -1)
          << " rows(+0x8A4)=" << (list ? RdOr<u32>(list + 0x8A4, 0u) : 0) << " row=" << RowUnderCursor(list, uiclick::FindVisible("LoadCharacter") != 0)
          << " mouse=" << fl::MouseX() << "," << fl::MouseY();
        return o.str();
    }
    return Status();
}
} // namespace padmenus
