// The menus that are a column of choices (h2_menukinds.h): the pause menu, the main menu.
#include "dimouse.h"
#include "flexe.h"
#include "game/choices/choices.h"
#include "game/events.h"
#include "game/fl.h"
#include "game/room.h" // (uiclick)
#include "game/screens/front_screen.h"
#include "game/screens/pause_screen.h"
#include "game/screens/savelist.h"
#include "game/session.h"
#include "h2_ask.h"
#include "h2_menukinds.h"
#include "h2_savetext.h"
#include "log.h"
#include "pages/sight.h"
#include "skin_rules.h"
#include "skinmenu.h"
#include "str.h"
#include "ui/options_kit.h"
#include "ui/views.h"
#include "ui/winplates.h"
#include "version.h"

#include <windows.h>

#include <algorithm>
#include <vector>

namespace h2menus
{
using namespace winplates;
using h2menufill::Menu;
using h2menufill::Row;

// ---- OPTIONS, drawn by HUD 2 (h2_menus_options.cpp) or the game's own window where HUD 2 cannot: its close leads back to the pause menu it came from
namespace
{
constexpr ULONGLONG kOpensMs = 4000; // the window stands so soon after the pause menu's OPTIONS, or it is another one
struct Options
{
    u32 root = 0;
    bool back = false;   // the pause menu opened it
    bool toGame = false; // the press that counts last went to RETURN TO GAME: it does what it says
    ULONGLONG askedAt = 0;
} g_options;
bool OptionsUp(u32 root)
{
    u32 vt = 0;
    return root && R32(root, vt) && exe::VtPrefs.is(vt) && Shown(root);
}
bool Under(const h2::WinPoint& at) // the cursor is on it
{
    const float x = static_cast<float>(fl::MouseX()), y = static_cast<float>(fl::MouseY());
    return x >= at.x0 && x < at.x1 && y >= at.y0 && y < at.y1;
}
} // namespace

void OptionsFrame()
{
    if (OptionsUp(g_options.root))
    {
        h2::WinPoint at;
        if (!sight::Out(g_options.root) && (fl::MouseButtons() & 1u || dimouse::ButtonDown(0))) // (the pad's A is this button too)
            g_options.toGame = PlaceOf(Child(g_options.root, "MainMenuButton"), at) && Under(at);
        return;
    }
    const bool back = g_options.root && g_options.back && !g_options.toGame;
    g_options.root = 0;
    if (back && !pausescreen::Open())
        BackToPause(true);
    for (const Win& w : g_wins)
        if (Valid(w.root, w.vt) && OptionsUp(w.root))
            g_options.root = w.root, g_options.back = flclock::WallMs64() - g_options.askedAt < kOpensMs, g_options.toGame = false;
    g_options.askedAt = g_options.root ? 0 : g_options.askedAt;
}

// ---- the pause menu (NN_Pause): its slots' buttons, and any other of the same name a mod added to it
namespace
{
Got PauseRead(u32 root, const Hand&, Menu& m)
{
    pausescreen::Model p;
    if (!pausescreen::Read(p, root))
        return Got::No;
    for (int i = 0; i < p.n; ++i)
    {
        Row r;
        r.id = "code" + std::to_string(p.code[i]), r.code = p.code[i], r.control = p.box[i], r.word = Upper(p.word[i]);
        if (!Shown(p.box[i]))
            continue;
        if (r.word.empty() || !PlaceOf(p.box[i], r.place)) // (a choice that cannot be shown: the whole menu stays the game's)
            return Got::No;
        if (p.code[i] == pauserules::kCancelCode)
            m.back = static_cast<int>(m.rows.size());
        m.rows.push_back(r);
    }
    for (const int i : NumbersOf(root, "PauseButtonBox"))
    {
        if (i < pauserules::kSlots)
            continue;
        const std::string n = std::to_string(i);
        const u32 box = Child(root, ("PauseButtonBox" + n).c_str());
        if (!box || !Shown(box))
            continue;
        Row r;
        std::wstring word;
        r.id = "added" + n, r.control = box;
        if (!TextOf(Child(root, ("PauseButtonText" + n).c_str()), word) || !PlaceOf(box, r.place))
            return Got::No;
        r.word = Upper(word), m.rows.push_back(r);
    }
    std::wstring title;
    if (const u32 t = Child(root, "PauseTitle"); t && TextOf(t, title))
        m.title = Upper(title);
    m.backWord = L"RESUME";
    return m.rows.empty() ? Got::No : Got::Yes;
}
bool PauseDo(u32, const char*, const Row* r)
{
    if (!r)
        return false;
    const char* why = "";
    const bool ok = r->code ? pausescreen::Press(r->code, &why) : uiclick::Click(r->control);
    const char* name = "added";
    for (int i = 0; i < pausescreen::kActionCount; ++i)
        if (r->code && pausescreen::kActions[i].id == r->code)
            name = pausescreen::kActions[i].name;
    if (ok && r->code == pauserules::kOptions)
        g_options.askedAt = flclock::WallMs64();
    events::Push("menus %s %s", name, ok ? "ok" : "failed");
    Log("hud2 menus: pause %s %s%s%s", r->id.c_str(), ok ? "taken" : "not taken", *why ? ": " : "", why);
    return ok;
}

// ---- the main menu: CONTINUE, the latest save's, over the game's five. The game's buttons stay where they are; their plates close up so
// that six stand from the first one's place to the last one's
constexpr u32 kButtonText = 0x7C; // the button's wchar_t* (seen 20 Dec 2026: "NEW GAME"; the decompiled source's TextWin::Text)
bool WordOf(u32 button, std::wstring& out)
{
    u32 text = 0;
    if (!R32(button + kButtonText, text) || !text)
        return false;
    for (int i = 0; i < 64; ++i)
    {
        wchar_t c = 0;
        if (!RBytes(text + static_cast<u32>(i) * 2, &c, 2))
            return false;
        if (!c)
            break;
        out.push_back(c);
    }
    return !out.empty();
}
std::string g_latest; // CONTINUE's save
Got MainRead(u32 root, const Hand&, Menu& m)
{
    frontscreen::MainModel f;
    if (!frontscreen::ReadMain(f, root))
        return Got::No;
    m.panel = false;
    for (int i = 0; i < frontrules::kMainButtons; ++i)
    {
        Row r;
        r.id = frontrules::ActionName(frontrules::kNewGame + i), r.code = frontrules::kNewGame + i, r.off = !f.state.enabled[i];
        if (!f.state.shown[i])
            return Got::Nothing; // (its transition)
        if (!WordOf(f.button[i], r.word))
            return Got::No;
        if (!PlaceOf(f.button[i], r.place))
            return Got::Nothing;
        r.word = Upper(r.word);
        m.rows.push_back(r);
    }
    if (OpenFirstCard()) // (the menu stands: the card over it from the next frame on)
        return Got::Nothing;
    const std::vector<savelist::Row>& saves = savetext::Rows();
    if (const savelist::Row* const s = savetext::Latest(saves))
    {
        g_latest = s->file;
        h2menufill::Order(m);
        const h2::WinPoint first = m.rows.front().place, last = m.rows.back().place;
        Row r;
        r.id = "continue", r.word = L"CONTINUE", r.place = first;
        r.sub = savetext::Join(savetext::Join(s->desc, savetext::ModeOf(s->file)), s->time); // (never into another mode unsaid)
        m.rows.insert(m.rows.begin(), r);
        for (size_t i = 0; i < m.rows.size(); ++i)
        {
            h2::WinPoint& at = m.rows[i].place;
            const float high = first.y1 - first.y0;
            at.y0 = skinrules::MenuSlotY(first.y0, last.y0, static_cast<int>(i)), at.y1 = at.y0 + high;
        }
    }
    std::wstring version;
    if (const u32 v = Child(root, "Version"))
        (void)TextOf(v, version);
    m.foot = savetext::Join(L"FLVIBED " FLV_VERSION, version);
    return Got::Yes;
}
bool MainDo(u32, const char*, const Row* r)
{
    if (!r)
        return false;
    const char* why = "";
    bool ok = false;
    if (!r->code)
        ok = skinmenu::Go(g_latest);
    else if (r->code == frontrules::kNewGame)
        OpenNewGame(), ok = true;
    else
        ok = frontscreen::PressMain(r->code, &why);
    events::Push("menus main-menu %s %s", r->id.c_str(), ok ? "ok" : "failed");
    Log("hud2 menus: main menu %s %s%s%s", r->id.c_str(), ok ? "taken" : "not taken", *why ? ": " : "", why);
    return ok;
}
constexpr const char *kPictureBox = "picture", *kNoticeBox = "changedback", *kStartBox = "start"; // what the main menu asks or says by itself
// What a start with another picture has to ask or say: whether it is right - no answer goes back, for a player who sees nothing; the time runs
// in the host, whatever this box does -, or that it went back. False: nothing
bool PictureSays()
{
    const choices::Live* const c = choices::Instance();
    if (!c)
        return false;
    const std::wstring name = str::Widen(c->NewPicture());
    const bool told = h2ask::OwnStands(kNoticeBox);
    h2ask::Own q;
    switch (choices::NextWord(name.empty() ? "" : "?", c->Notice(), told, (h2ask::OwnStands() && !told) || options_page::kit::CardDue())) // (the first start's card comes first, the menu still on its way in too)
    {
    case choices::Word::None: return false;
    case choices::Word::Picture:
        h2ask::Withdraw(kNoticeBox);
        q.id = kPictureBox, q.title = L"IS THE PICTURE RIGHT?", q.line = name + L". With no answer the last one comes back.";
        q.answers = {{L"KEEP", [c] { c->KeepPicture(); }}, {L"REVERT", [c] { c->Revert(); }}}, q.seconds = c->PictureLeft();
        if (!h2ask::Ask(std::move(q)))
            return false;
        c->PictureAsked();
        return true;
    case choices::Word::Notice:
        q.id = kNoticeBox, q.title = L"CHANGED BACK", q.line = str::Widen(c->Notice()), q.answers = {{L"OK", [c] { c->NoticeSeen(); }}};
        return h2ask::Ask(std::move(q));
    }
    return false;
}
void MainSays()
{
    const char* const words = PictureSays() || h2ask::OwnStands() ? nullptr : options_page::kit::StartSays();
    if (!words)
        return;
    h2ask::Own q;
    q.id = kStartBox, q.title = L"FLVIBED", q.line = str::Widen(words), q.answers = {{L"OK", options_page::kit::StartSaid}};
    (void)h2ask::Ask(std::move(q));
}
void MainGone() // (a save loaded past the box, by no press of it: nothing of it stands over the game)
{
    for (const char* const id : {kPictureBox, kNoticeBox, kStartBox})
        h2ask::Withdraw(id);
}
} // namespace

const Kind kPause = {"pause", &exe::VtPauseMenu, PauseRead, PauseDo, nullptr, nullptr};
const Kind kMainMenu = {"main", &exe::VtMainMenu, MainRead, MainDo, nullptr, MainGone, nullptr, MainSays};
} // namespace h2menus
