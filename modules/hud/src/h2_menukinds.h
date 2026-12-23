// The menus h2_menus.cpp drives, one Kind each: which of the game's windows it is, what it says now (h2_menufill.h Menu) and how the game is
// told. Every choice is a press of the window's own controls (core\game\screens\), so its handler does what it always did.
#pragma once
#include "common.h"
#include "game/events.h"
#include "h2_game.h"
#include "h2_menufill.h"
#include "hook.h"
#include "log.h"

#include <functional>
#include <string>

namespace h2menus
{
enum class Got
{
    No,      // it cannot be read: the menu stays the game's until it closes
    Nothing, // nothing to show this frame (its screen slides in or away)
    Yes
};
// A key that writes something: in a field it is the field's
inline bool Types(int vk) { return MapVirtualKeyA(static_cast<UINT>(vk), MAPVK_VK_TO_CHAR) != 0; }
struct Hand // what is in hand as it is read
{
    std::string id; // the row's
    bool pad = false;
    int head = -1; // a table's head in place of the row
};
// A menu of a shape of its own (the options: tabs and settings), in place of the driver's column and list: its windows, what of them stands
// on the screen, its input. Which window stands, what covers it, when it is given back and when a press counts stay the driver's
struct Page
{
    // its windows into `out`; `own`: how many stand before them
    Got (*Frame)(u32 root, const h2menufill::Marks& marks, int own, std::vector<h2::Window>& out);
    bool (*Drew)();
    void (*Step)(u32 root, float dt, bool pad, bool settled, int wheel); // each frame nothing stands over it; `wheel`: rows, down the list over 0
    bool (*Key)(int vk, bool down);
    std::string (*Status)();
    bool (*Act)(int i, const std::string& act); // (the test surface's)
    // A LIVE one: the flight goes on under it and draws on (hud2.cpp CorePass), only its panels take the mouse, only the pad buttons it uses are
    // its own (controller_flight.cpp ReadPadFrame), and a key it does not use stays the ship's. This says where its panels stood on the screen as drawn last, px.
    // Docked it is a pop-up over the room's page, which hears nothing meanwhile (HoldsRoom). Null: the menu has the whole screen and every press
    void (*Panels)(std::vector<h2game::Box>& out) = nullptr;
    // What it says into the frame besides its windows (a sample of a subtitle), nothing standing over it; null none
    void (*Says)(h2::Model& m) = nullptr;
};
struct Kind
{
    const char* name;
    hk::Sym* vt; // null: a caught window's (core\ui\winplates.h kFamCaught)
    Got (*Read)(u32 root, const Hand& hand, h2menufill::Menu& m);
    // the act `act` of Menu::acts on the row in hand (null: the menu has none; a table's head in hand: a row with that column as its code), or
    // kActSort; false: not done, said in the log
    bool (*Do)(u32 root, const char* act, const h2menufill::Row* row);
    void (*Step)(u32 root, float dt); // each frame it stands, before its presses; null none
    void (*Gone)();                   // it closed; null none
    const Page* page = nullptr;
    // What it asks or says by itself (h2_ask.h Own), each frame no page and nothing else stands over it but such a box, which this may put
    // another in the place of; null none
    void (*Says)() = nullptr;
};
extern const Kind kPause, kSaves, kFrontLoad, kMainMenu, kOptions, kServers;
extern const Kind kAccount, kCharacters, kCreate; // (multiplayer's other pages: h2_menus_account.cpp, h2_menus_characters.cpp, h2_menus_create.cpp)
extern const Kind kTrade; // (the trade between two players in space: h2_menus_trade.cpp)
extern const Kind kCaught; // (any window with no family of its own, from its own controls: h2_menus_caught.cpp)
extern bool g_blindTest;   // TEST ONLY `uiskin menus blind|draw`: nothing of a caught window can be read
void OpenNewGame(); // NEW GAME's small page over the main menu (h2_menus_newgame.cpp, h2_menus_small.h)
bool OpenFirstCard(); // the first start's (h2_menus_firstcard.cpp), if it is due; false: it is not, or cannot stand
// The sample subtitle of a page that sets them (core\ui\options_kit.h Sample; h2_menus_options.cpp), in the free pane kept for it
// (pages\menus\options_fill.h kSampleAt): the pane's share of the screen's height, for the line as set now or at the largest
// size (0: the subtitles are off, no pane); and the line itself, in the middle of the pane of `window` as drawn last
float SampleRoom(bool largest = false);
void SampleSays(int window, h2::Model& m);

// ---- the driver's, for a kind (h2_menus.cpp)
std::wstring Upper(std::wstring s);
// Where a control of the game's stands, px; false: no place to draw it at
bool PlaceOf(u32 ctl, h2::WinPoint& at);
// The hand goes to this row as soon as the menu has it
void HandTo(const std::string& row);
// The pause menu comes back by a page's BACK: the hand on the row the page was opened from
void HandBack();
// BACK from a page the pause menu opened (load, save, options): the one way, for every page. The game keeps no
// stack of windows - its pause menu goes as a page opens - so the page closes its own way (`closed`: it did) and the pause menu opens by its
// own opener in the same held moment; the pause is not held over, the opener refuses while it is. False: refused, the game goes on
bool BackToPause(bool closed);
// OPTIONS, HUD 2's or the game's own window (h2_menus_columns.cpp): each frame, its close led back to the pause menu that opened it
void OptionsFrame();
// The window that stands goes back to the game until it closes
void GiveBack(const char* why);
// The paragraphs of a text control of the game's, its headings as heads; `air`: a line clear over each head but the first
std::vector<h2::WinPara> ParasOf(u32 ctl, bool air = true);
// A press of a window's own control, told again each frame until the window takes it (it slides in for a second or two), or given up
struct Later
{
    int action = 0;
    std::string on; // the row it was pressed on, where it is a row's: the hand may be on another one by the time the window takes it
    unsigned long long since = 0;
    bool Tell(int a, const std::string& row = "") { return action = a, on = row, since = flclock::WallMs64(), true; }
    // Not to be told any more
    void Drop(const char* said, const char* (*name)(int), const char* why)
    {
        Log("hud2 menus: %s: %s on %s dropped: %s", said, name(action), on.c_str(), why);
        events::Push("menus %s %s dropped", said, name(action));
        action = 0;
    }
    // `press(why)`: the press itself; `said`: what the log calls the page. Its action on the frame it was taken, else 0
    template <class F> int Step(const char* said, const char* (*name)(int), F press)
    {
        constexpr unsigned long long kWaitsMs = 4000;
        if (!action)
            return 0;
        const char* why = "";
        const bool ok = press(&why);
        if (!ok && flclock::WallMs64() - since < kWaitsMs)
            return 0;
        Log("hud2 menus: %s: %s %s%s", said, name(action), ok ? "told to the game" : "not taken: ", ok ? "" : why);
        events::Push("menus %s %s %s", said, name(action), ok ? "ok" : "failed");
        const int was = action;
        action = 0;
        return ok ? was : 0;
    }
};
// Asked first (h2_ask.h Own), over the menu that stands: `yes` runs on the answer `word`, the other one is CANCEL. False: it could not be asked
bool AskFirst(const std::wstring& title, const std::wstring& line, const std::wstring& word, std::function<void()> yes);
} // namespace h2menus
