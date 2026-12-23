// The main menu's CONTINUE: skinmenu.h. Facts: docs\game\menus.md "Main menu, load screens, pause menu".
#include "skinmenu.h"

#include "game/menu.h"
#include "game/screens/front_screen.h"
#include "game/session.h"
#include "log.h"
#include "skin_rules.h"

#include <sstream>

namespace skinmenu
{
namespace
{
std::string g_file;
float g_wait = -1; // >= 0: a load under way
float g_retry = 0;
} // namespace

bool Go(const std::string& file)
{
    // LOAD GAME through the main menu's page (core\game\screens\front_screen.h: the menu's own click of the button), then the load
    // of the save once the load screen stands (Frame: menu::Load, the game's own select and load of its row)
    const char* why = "";
    if (g_wait >= 0 || file.empty() || !frontscreen::PressMain(frontrules::kLoadGame, &why))
        return false;
    g_file = file, g_wait = 0, g_retry = 0;
    return true;
}
bool Waiting() { return g_wait >= 0; }

void Frame(float dt)
{
    if (g_wait < 0)
        return;
    g_wait += dt, g_retry -= dt;
    if (g_wait > skinrules::kContinueTimeoutS)
    {
        Log("skin: CONTINUE gave up on %s: the load screen stays open", g_file.c_str());
        g_wait = -1;
        return;
    }
    if (g_retry > 0 || !session::CharSelect())
        return;
    g_retry = 0.25f;
    std::string what;
    if (menu::Load(g_file, &what))
    {
        session::NoteLoading(g_file);
        Log("skin: CONTINUE %s", what.c_str());
        g_wait = -1;
    }
}

void Drop()
{
    if (g_wait >= 0)
        Log("skin: CONTINUE of %s dropped: HUD 2 left before the game's load screen opened (the game's own screen stays)", g_file.c_str());
    g_wait = -1;
}

std::string Status()
{
    std::ostringstream o;
    o << "skinmenu wait=" << g_wait << " save=" << (g_file.empty() ? std::string("none") : g_file);
    return o.str();
}
} // namespace skinmenu
