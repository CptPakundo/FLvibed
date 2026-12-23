// The one options screen (OW 2368): the game's own window's pages, another mod's, FLvibed's and the choices of the install, as tabs of one
// strip. The game's window stands out of sight and does its own work - its rows are its own controls clicked (core\game\screens\prefs_screen.cpp) -;
// FLvibed's rows and the choices are core\ui\options_kit.h's. How it looks: pages\menus\options_fill.h. A Kind of h2_menus.cpp's driver, with
// a shape and an input of its own (h2_menukinds.h Page).
// A change is tried at once and held at KEEP: leaving a tab with changes asks once, for the game's and ours alike, and the game's own question
// gets the same answer.
#include "binds_screen.h"
#include "clock.h"
#include "flexe.h"
#include "game/events.h"
#include "game/fl.h"
#include "game/uisound.h"
#include "game/screens/prefs_screen.h"
#include "h2_dockhand.h" // (a list under the wheel: WheelTop)
#include "h2_game.h"
#include "h2_listbar.h"
#include "h2_menukinds.h"
#include "h2_subsfill.h"
#include "ui/keycap_name.h"
#include "log.h"
#include "pages/menus/options_fill.h"
#include "str.h"
#include "ui/glyphs.h"
#include "ui/options_kit.h"
#include "ui/options_rules.h"
#include "ui/uikit.h"
#include "ui/views.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <vector>

namespace h2menus
{
namespace
{
namespace kit = options_page::kit;
using prefsrules::Question;
using prefsrules::RowKind;

constexpr float kTurnS = 0.25f;      // the game's page is asked for with the press; not taken, again so long after
constexpr float kTurnMostS = 2;      // ... and waited for so long at most before our page of it stands without its rows
constexpr float kAgainS = 0.25f;     // a held direction's next step comes sooner than this (uikit::Input's repeat)
constexpr int kShut = -1;            // (State::to) the screen closes
constexpr float kNotches = 20;       // a bar's whole way in so many presses
constexpr int kPageRows = 10;
constexpr int kOrder[] = {prefsrules::kGeneral, prefsrules::kControls, prefsrules::kPerformance, prefsrules::kAudio, prefsrules::kCredits};

struct Tab // a tab of the strip: a page of the game's, or FLvibed's tab `ours`
{
    int page = -1, ours = -1;
    std::wstring word;
    u32 ctl = 0;        // ... or the button another mod added to the window: its page is drawn by that mod, in the game's window
    std::wstring maker; // ... whose
};
struct From // what an item is: a row of the game's page, a command, a line of the kit's
{
    enum
    {
        Head,
        Game,
        Key,
        Kit,
        Mod // another mod's page, opened in the game's window
    } of = Head;
    int i = 0;
};
enum class Box
{
    None,
    Leave,      // the changes: KEEP, REVERT, or stay
    Resolution, // the game's, with its seconds
    Listen,     // the game waits for a key
    Taken,      // ... which is another command's
    ResetAll,
    Controller
};
struct State
{
    u32 root = 0;
    prefsscreen::Model m;
    std::vector<prefsscreen::Command> commands;
    std::vector<Tab> tabs;
    int tab = 0, focus = 0, cell = 0;
    float scroll = -1, still = 0, sinceMove = 1, turns = 0; // (turns: how long the game's page has been on its way)
    int asked = -1; // the game's page it was pressed for and has not come to yet, -1 none
    int read = 0; // the credits: the line at their top
    std::vector<optfill::Item> items;
    int itemsOf = -1; // the tab they were read for
    optrules::BuiltAnew anew;
    std::vector<From> from;
    Box box = Box::None;
    int lit = 0;
    std::vector<int> sent; // the keys handed to the game and still down
    bool pad = false;      // the controller is in use
    bool leaving = false, answered = false, keep = true, pressed = false;
    int to = 0;
    std::vector<std::string> acts;
    int strip = -1, page = -1, lane = -1, boxAt = -1; // which of the windows drawn are its own
    h2::Window last; // the page as it was last drawn whole (OptFrame: it stands while the game turns to the next)
    float mx = -1, my = -1;
    int drag = -1; // the setting's bar the mouse holds, while `held` stands
    h2::BarHold held;
    h2game::ListBar list; // the list's
} s;
uikit::Input g_input; // (its pad reader is made once and kept: binds_screen.cpp)
bool g_inputMade = false;

bool GamePage() { return s.tab < static_cast<int>(s.tabs.size()) && s.tabs[static_cast<size_t>(s.tab)].page >= 0; }
int PageNow() { return GamePage() ? s.tabs[static_cast<size_t>(s.tab)].page : -1; }
const Tab kNoTab;
const Tab& TabNow() { return s.tab >= 0 && s.tab < static_cast<int>(s.tabs.size()) ? s.tabs[static_cast<size_t>(s.tab)] : kNoTab; } // (another mod's can go)
constexpr int kNoRows = 2 * kit::kGamePages; // a page no row of FLvibed's stands on
int KitPage(int tab)
{
    const Tab& t = s.tabs[static_cast<size_t>(tab)];
    return t.ctl ? kNoRows : t.page >= 0 ? kit::kGamePages + t.page : t.ours;
}
bool GameStands() { return GamePage() && s.m.state.page == PageNow() && !s.m.state.turning; }
bool Drags() { return s.held.Now(coreframe::g_frame); }
// the page has what it shows: a page of the game's is without for a while as the front end turns to it, and as the screen goes
bool Whole() { return !GamePage() || !s.items.empty() || (GameStands() && PageNow() == prefsrules::kCredits); }

const std::wstring& TextOfIds(u32 ids)
{
    static std::map<u32, std::wstring> said;
    const auto at = said.find(ids);
    return at != said.end() ? at->second : said.emplace(ids, ids ? str::Widen(events::IdsText(ids)) : L"").first->second;
}

void Tabs()
{
    s.tabs.clear();
    for (const int p : kOrder)
        if (s.m.state.tab[p])
        {
            Tab t;
            t.page = p, t.word = Upper(s.m.tabWord[p]);
            s.tabs.push_back(t);
        }
    for (int i = 0; i < kit::Tabs(); ++i)
    {
        Tab t;
        t.ours = i, t.word = kit::Word(i);
        s.tabs.push_back(t);
    }
}
// The pages other mods added, behind ours: their buttons come and go with the window's slide, so they are looked for each frame
void Added()
{
    if (s.leaving || s.m.state.turning)
        return;
    const std::string on = s.tabs.empty() || !TabNow().ctl ? "" : str::Narrow(TabNow().word);
    s.tabs.erase(std::remove_if(s.tabs.begin(), s.tabs.end(), [](const Tab& t) { return t.ctl != 0; }), s.tabs.end());
    for (const prefsscreen::Added& a : s.m.added)
        if (a.name != L"FLvibedOptionsButton" && !(a.words.empty() && a.name.empty()))
        {
            Tab t;
            t.ctl = a.ctl, t.word = Upper(a.words.empty() ? a.name : a.words), t.maker = a.maker.empty() ? L"ADDED" : Upper(a.maker);
            s.tabs.push_back(t);
        }
    if (s.tab >= static_cast<int>(s.tabs.size()) || (on.empty() ? false : !TabNow().ctl))
        s.tab = 0, s.focus = 0, s.scroll = -1, kit::Enter(KitPage(0));
}

void Add(optfill::Item i, From f) { s.items.push_back(std::move(i)), s.from.push_back(f); }
void AddHead(const std::wstring& word, const std::wstring& mod = L"")
{
    optfill::Item h;
    h.head = true, h.name = word, h.mod = mod;
    Add(h, {});
}
float TopOf(const prefsscreen::Row& r) { return r.hi - 1; } // (a bar's range ends one past its last value: DIFFICULTY's four stops stand in 0 .. 4)
void GameRows()
{
    for (size_t i = 0; i < s.m.rows.size(); ++i)
    {
        const prefsscreen::Row& r = s.m.rows[i];
        if (r.kind == RowKind::Blank)
            continue;
        if (r.kind == RowKind::Head)
        {
            AddHead(Upper(r.caption));
            continue;
        }
        optfill::Item o;
        o.id = "game" + std::to_string(i), o.name = r.caption, o.value = Upper(r.value), o.off = r.greyed;
        o.form = r.kind == RowKind::Toggle ? (r.on ? h2::kSetOn : h2::kSetOff) : r.kind == RowKind::Slider ? h2::kSetMeter : r.kind == RowKind::Picker ? h2::kSetWords : r.kind == RowKind::Button ? h2::kSetGoes : h2::kSetStill;
        o.share = TopOf(r) > r.lo ? std::clamp((r.at - r.lo) / (TopOf(r) - r.lo), 0.0f, 1.0f) : 0;
        if (r.kind == RowKind::Slider && o.value.empty()) // (the game says no number beside its volumes)
            o.value = optfill::BarSays(r.at, r.lo, TopOf(r));
        o.sub = r.greyed && s.m.state.inGame ? L"MAIN MENU ONLY" : L"";
        o.help = TextOfIds(prefsscreen::HelpOf(s.root, s.m.state.page, static_cast<int>(i)));
        Add(o, {From::Game, static_cast<int>(i)});
    }
}
void KeyRows()
{
    (void)prefsscreen::Commands(s.root, s.commands);
    int group = -1;
    for (size_t i = 0; i < s.commands.size(); ++i)
    {
        const prefsscreen::Command& c = s.commands[i];
        if (c.group != group)
            group = c.group, AddHead(Upper(s.m.groupWord[group]));
        optfill::Item o;
        o.id = "key" + std::to_string(c.command), o.name = TextOfIds(c.name), o.help = TextOfIds(c.help), o.keys = true, o.off = !c.editable;
        for (int k = 0; k < c.keys; ++k)
            o.key[k] = keycapname::KeyName(c.vk[k], c.mods[k]);
        Add(o, {From::Key, static_cast<int>(i)});
    }
}
void KitRows()
{
    const std::vector<kit::Line>& lines = kit::Lines();
    for (size_t i = 0; i < lines.size(); ++i)
    {
        const kit::Line& l = lines[i];
        const std::wstring mod = GamePage() || l.mod != L"FLVIBED" ? l.mod : L""; // (FLvibed's own tabs say it over them)
        if (l.look == kit::Look::Head)
        {
            AddHead(l.name, mod);
            continue;
        }
        optfill::Item o;
        o.mod = mod;
        o.id = l.id, o.name = Upper(l.name), o.value = l.waits ? L"PRESS A KEY" : l.value, o.off = l.off, o.changed = l.changed, o.resets = kit::MayReset(static_cast<int>(i)), o.share = l.share, o.help = l.help;
        o.form = l.look == kit::Look::Toggle ? (l.on ? h2::kSetOn : h2::kSetOff) : l.look == kit::Look::Slider ? h2::kSetMeter : l.look == kit::Look::Value ? h2::kSetWords : l.look == kit::Look::Button ? h2::kSetGoes : h2::kSetStill;
        o.sub = !l.state.empty() ? l.state : l.restart ? L"*" : L"";
        for (const std::wstring& v : l.values)
            o.all += (o.all.empty() ? L"" : L" / ") + v;
        if (constexpr size_t kAllMost = 80; o.all.size() > kAllMost) // (no line has room for them)
            o.all = l.at < 0 ? std::to_wstring(l.values.size()) + L" CHOICES" : std::to_wstring(l.at + 1) + L" OF " + std::to_wstring(l.values.size());
        if (!l.usual.empty())
            o.help += (o.help.empty() ? L"Default: " : L" Default: ") + l.usual + L".";
        Add(o, {From::Kit, static_cast<int>(i)});
    }
}
void Items()
{
    if (GamePage() && s.m.state.question != Question::None && !s.m.readable && !s.items.empty())
        return; // (the game takes its page away while it asks: ours stands as it was, under the box)
    const std::vector<optfill::Item> was = std::move(s.items);
    const int stood = s.focus;
    const std::string at = stood >= 0 && stood < static_cast<int>(was.size()) ? was[static_cast<size_t>(stood)].id : std::string();
    s.items.clear(), s.from.clear();
    if (GameStands() && s.m.readable && PageNow() != prefsrules::kCredits)
        PageNow() == prefsrules::kControls ? KeyRows() : GameRows();
    if (const Tab& t = TabNow(); t.ctl)
    {
        optfill::Item o;
        o.id = "mod", o.name = t.word, o.value = L"OPEN", o.form = h2::kSetGoes, o.mod = t.maker, o.help = L"Opens this mod's page in Freelancer's own window.";
        Add(o, {From::Mod, 0});
    }
    else if (!GamePage() || !s.items.empty())
        KitRows();
    const int n = static_cast<int>(s.items.size());
    if (!at.empty())
        s.focus = optrules::PlaceOf(n, s.focus, [&](int i) { return s.items[static_cast<size_t>(i)].id == at; });
    if (!was.empty() && s.itemsOf == s.tab && !std::equal(was.begin(), was.end(), s.items.begin(), s.items.end(), [](const optfill::Item& a, const optfill::Item& b) { return a.id == b.id; }))
    {
        s.anew.on = true;
        // (scrolled by the wheel or the bar, the row in hand in sight: the list keeps it where it stands, h2_window.cpp WinState::Stood)
        if (h2game::Box b; s.scroll >= 0 && s.focus != stood && h2game::WindowBox(h2::kPartRow, 0, h2::SlimIndex(stood, -1), b, s.page))
            s.scroll = -2;
    }
    s.itemsOf = s.tab;
    s.focus = n ? std::clamp(s.focus, 0, n - 1) : 0;
    while (s.focus + 1 < n && s.items[static_cast<size_t>(s.focus)].head)
        ++s.focus;
    if (n && s.items[static_cast<size_t>(s.focus)].keys)
    {
        optfill::Item& i = s.items[static_cast<size_t>(s.focus)];
        const int keys = !i.key[0].empty() + !i.key[1].empty();
        s.cell = std::clamp(s.cell, 0, i.off ? 0 : std::min(1, keys)), i.cell = i.off ? -1 : s.cell;
    }
}
// The next row the hand can stand on
void Walk(int by, bool round)
{
    const int n = static_cast<int>(s.items.size());
    int at = s.focus;
    for (int left = std::abs(by), tries = 0; left > 0 && tries < 2 * n; ++tries)
    {
        const int next = at + (by < 0 ? -1 : 1);
        if (next < 0 || next >= n)
        {
            if (!round)
                break;
            at = next < 0 ? n : -1;
            continue;
        }
        at = next;
        left -= !s.items[static_cast<size_t>(at)].head;
    }
    if (at >= 0 && at < n && !s.items[static_cast<size_t>(at)].head)
        s.focus = at;
    s.scroll = -1, s.anew.on = false;
}

// ---- what a press does
void Open(Box b, int lit) { s.box = b, s.lit = lit; }
void Asked(kit::Asks a)
{
    if (a != kit::Asks::No)
        Open(a == kit::Asks::ResetAll ? Box::ResetAll : Box::Controller, 1);
    if (const int to = kit::Goes(); to != kit::kNone)
        for (size_t i = 0; i < s.from.size(); ++i)
            if (s.from[i].of == From::Kit && s.from[i].i == to)
                s.focus = static_cast<int>(i), s.scroll = -1;
}
bool Change(int at, int dir)
{
    if (at < 0 || at >= static_cast<int>(s.items.size()) || s.items[static_cast<size_t>(at)].off || s.items[static_cast<size_t>(at)].head)
        return false;
    const From f = s.from[static_cast<size_t>(at)];
    if (f.of == From::Kit)
        return Asked(kit::Act(f.i, dir)), true;
    if (f.of == From::Mod)
        return !dir && (GiveBack("another mod's page in it"), uiclick::Click(TabNow().ctl));
    if (f.of == From::Key)
    {
        if (dir)
            return s.cell = std::clamp(s.cell + dir, 0, 1), true;
        return prefsscreen::Bind(s.root, s.commands[static_cast<size_t>(f.i)], s.cell == 1);
    }
    if (f.of != From::Game)
        return false;
    const prefsscreen::Row& r = s.m.rows[static_cast<size_t>(f.i)];
    const float step = std::max(1.0f, roundf((TopOf(r) - r.lo) / kNotches));
    if (r.kind == RowKind::Slider)
        return dir && prefsscreen::Move(s.root, r, static_cast<float>(dir) * step);
    return prefsscreen::Move(s.root, r, dir < 0 ? -1.0f : 1.0f);
}
void SetShare(int at, float share)
{
    const From f = s.from[static_cast<size_t>(at)];
    if (f.of == From::Kit)
        return kit::SetShare(f.i, share);
    if (f.of != From::Game || s.m.rows[static_cast<size_t>(f.i)].kind != RowKind::Slider)
        return;
    const prefsscreen::Row& r = s.m.rows[static_cast<size_t>(f.i)];
    if (const float by = roundf(r.lo + share * (TopOf(r) - r.lo)) - r.at; fabsf(by) >= 1)
        (void)prefsscreen::Move(s.root, r, by);
}
bool PressGame(int action, int arg = 0)
{
    const char* why = "";
    const bool ok = prefsscreen::Press(action, arg, &why);
    if (!ok)
        Log("options: %d of %d not pressed: %s", action, arg, why);
    return ok;
}
bool Dirty() { return (s.m.keysChanged && s.m.state.page >= 0 && s.m.state.page < prefsrules::kCredits) || kit::Changed(); }

void GoTo(int to)
{
    if (s.leaving || (to != kShut && (to == s.tab || to < 0 || to >= static_cast<int>(s.tabs.size()))))
        return;
    s.leaving = true, s.answered = s.pressed = false, s.keep = true, s.to = to;
}
// On the way to another tab or out: the changes asked about first, then the game's page left by its own button, its question answered alike
void Leave()
{
    if (!s.leaving || s.box != Box::None)
        return;
    const prefsrules::State& g = s.m.state;
    if (!s.answered && Dirty())
        return Open(Box::Leave, 0);
    if (!s.answered)
        s.answered = true;
    if (g.question == Question::Leave)
        return void(PressGame(s.keep ? prefsrules::kYes : prefsrules::kNo));
    if (g.question != Question::None || g.turning)
        return;
    if (s.m.keysChanged && !s.pressed)
    {
        int page = s.to == kShut ? -1 : s.tabs[static_cast<size_t>(s.to)].page;
        for (const int p : kOrder) // (a tab of FLvibed's is no page of the game's: a neighbour of the one that is left)
            if (s.to != kShut && page < 0 && p != g.page && p != prefsrules::kCredits && g.tab[p])
                page = p;
        s.pressed = true;
        return void(s.to == kShut ? PressGame(prefsrules::kClose) : PressGame(prefsrules::kTab, page));
    }
    if (s.to == kShut)
    {
        if (!s.pressed)
            s.pressed = true, (void)PressGame(prefsrules::kClose);
        return;
    }
    // (the game sounds a page of its own as it turns to it, 0x4AEE30; one of FLvibed's, a mod's, or the page it stands on already: the same two here)
    // (not where changed keys made its page turn above: that one sounded; nor back to the page it is just leaving: it turns back with its own)
    if (const int page = s.tabs[static_cast<size_t>(s.to)].page; !s.pressed && (page < 0 || (page == g.page && s.asked < 0)))
        uisound::Play(uisound::kWindowOpen), uisound::Play(uisound::kMapExpand);
    s.leaving = false, s.tab = s.to, s.focus = s.cell = s.read = 0, s.scroll = -1, s.turns = 0;
    s.still = kTurnS; // (the game's page turns with the press, its sound too)
    kit::Enter(KitPage(s.tab));
}

// ---- the question over it
struct Choice
{
    const char* id;
    const wchar_t* word;
};
std::vector<Choice> Choices()
{
    switch (s.box)
    {
    case Box::Leave: return {{"keep", L"KEEP"}, {"revert", L"REVERT"}, {"stay", L"CANCEL"}};
    case Box::Resolution: return {{"keep", L"KEEP"}, {"revert", L"REVERT"}};
    case Box::Listen: return s.m.state.yes ? std::vector<Choice>{{"clear", L"CLEAR"}, {"stay", L"CANCEL"}} : std::vector<Choice>{{"stay", L"CANCEL"}};
    case Box::Taken: return {{"replace", L"REPLACE"}, {"stay", L"CANCEL"}};
    case Box::ResetAll: return {{"reset", L"RESET"}, {"stay", L"CANCEL"}};
    case Box::Controller: return {{"disable", L"DISABLE"}, {"stay", L"CANCEL"}};
    default: return {};
    }
}
h2askfill::Question QuestionNow()
{
    h2askfill::Question q;
    switch (s.box)
    {
    case Box::Leave: q.title = L"KEEP CHANGES?", q.paras = {L"REVERT undoes them all."}; break;
    case Box::Resolution: q.title = L"KEEP THIS RESOLUTION?", q.left = static_cast<float>(s.m.secondsLeft), q.whole = 10; break;
    case Box::Listen: q.title = L"PRESS A KEY", q.paras = {s.m.ask[1]}; break;
    case Box::Taken: q.title = L"KEY IN USE", q.paras = {s.m.ask[0]}; break;
    case Box::ResetAll: q.title = L"RESET ALL FLVIBED SETTINGS?", q.paras = {L"Hidden ones too."}; break;
    case Box::Controller: q.title = L"DISABLE CONTROLLER?", q.paras = {L"Keyboard and mouse only, from the next start."}; break;
    default: break;
    }
    for (const Choice& c : Choices())
    {
        h2askfill::Answer a;
        a.id = c.id, a.word = c.word;
        q.answers.push_back(a);
    }
    q.esc = static_cast<int>(q.answers.size()) - 1, q.lit = std::clamp(s.lit, 0, q.esc);
    if (s.box == Box::Listen && !s.pad) // (Enter is a key like any other here: no answer is Enter's)
        q.lit = -1;
    return q;
}
void Answer(int i)
{
    const std::vector<Choice> all = Choices();
    if (i < 0 || i >= static_cast<int>(all.size()))
        return;
    const std::string a = all[static_cast<size_t>(i)].id;
    const Box was = s.box;
    s.box = Box::None;
    Log("options: answered %s", a.c_str());
    switch (was)
    {
    case Box::Leave:
        if (a == "stay")
            return void(s.leaving = false);
        s.answered = true, s.keep = a == "keep";
        if (s.keep)
            return kit::Keep();
        // (by the game's CANCEL: its own question on the way out would try a picked resolution before it asks, 0x4B2540)
        if (GameStands() && s.m.keysChanged)
            (void)PressGame(prefsrules::kCancel);
        return kit::Revert();
    case Box::Resolution: return void(PressGame(a == "keep" ? prefsrules::kYes : prefsrules::kNo));
    case Box::Listen:
    case Box::Taken: return void(PressGame(a == "stay" ? prefsrules::kNo : prefsrules::kYes));
    case Box::ResetAll:
    case Box::Controller:
        if (a != "stay")
            kit::Yes(was == Box::ResetAll ? kit::Asks::ResetAll : kit::Asks::DisableController);
        return;
    default: return;
    }
}
// The game's own questions have their box as long as they stand
void Follow()
{
    const Question q = s.m.state.question;
    const Box is = q == Question::KeepResolution ? Box::Resolution : q == Question::KeyCapture ? (s.m.conflict ? Box::Taken : Box::Listen) : Box::None;
    const bool games = s.box == Box::Resolution || s.box == Box::Listen || s.box == Box::Taken;
    if (is != Box::None && s.box != is)
        Open(is, 9); // (the last answer, the one that changes nothing)
    else if (is == Box::None && games)
        s.box = Box::None;
}

// The line of the kit's in hand: the game's own rows tell no default, its page's DEFAULT alone sets them
int OwnRow() { return s.focus >= 0 && s.focus < static_cast<int>(s.from.size()) && s.from[static_cast<size_t>(s.focus)].of == From::Kit ? s.from[static_cast<size_t>(s.focus)].i : kit::kNone; }
bool Give(const std::string& act)
{
    if (act == "change")
        return Change(s.focus, 0);
    if (act == "next")
        return GoTo((s.tab + 1) % static_cast<int>(s.tabs.size())), true;
    if (act == "default")
    {
        kit::Defaults();
        return !GameStands() || PressGame(prefsrules::kDefaults);
    }
    if (act == "reset") // (the row in hand alone)
        return OwnRow() != kit::kNone && kit::ResetLine(OwnRow());
    if (act == "cancel")
    {
        kit::Revert();
        return !GameStands() || !s.m.keysChanged || PressGame(prefsrules::kCancel);
    }
    if (act == "back")
        return GoTo(kShut), true;
    return false;
}
std::vector<optfill::Act> Acts()
{
    std::vector<optfill::Act> out;
    const auto add = [&](const char* id, const wchar_t* word, int button, int glyph = -1, const wchar_t* key = L"") {
        optfill::Act a;
        a.id = id, a.word = word, a.button = button, a.glyph = glyph, a.key = key;
        out.push_back(a);
    };
    if (s.focus < static_cast<int>(s.items.size()) && !s.items.empty() && !s.items[static_cast<size_t>(s.focus)].off)
    {
        const optfill::Item& i = s.items[static_cast<size_t>(s.focus)];
        if (i.keys)
            add("change", L"BIND", h2menufill::kA);
        else if (i.form == h2::kSetGoes)
            add("change", L"SELECT", h2menufill::kA);
        else if (i.form == h2::kSetMeter)
            add("", L"CHANGE", h2menufill::kA, glyphs::DR, L"RIGHT");
        else if (i.form != h2::kSetStill || s.from[static_cast<size_t>(s.focus)].of == From::Kit)
            add("change", L"CHANGE", h2menufill::kA);
    }
    if (kit::MayReset(OwnRow()))
        add("reset", L"RESET ROW", h2menufill::kView, glyphs::VIEW, L"R");
    for (optfill::Act& a : out)
        a.ofRow = true; // (all until here; the page's own from here on)
    if (!s.items.empty() && !TabNow().ctl)
        add("default", L"DEFAULT", h2menufill::kX, glyphs::X, L"D");
    if (Dirty())
        add("cancel", L"CANCEL", h2menufill::kY, glyphs::Y, L"C");
    add("back", L"BACK", h2menufill::kB);
    return out;
}

// ---- the driver's (h2_menukinds.h Page)
bool Start(u32 root)
{
    s = State(), s.root = root;
    if (!prefsscreen::Read(s.m, root))
        return false;
    Tabs();
    if (s.tabs.empty() || !kit::Open(KitPage(s.tab)))
        return false;
    if (!g_inputMade && views::device.NewPad)
        g_input.Init(), g_input.SetRepeat(0.4f, 0.09f), g_input.SetPageKeys(true, true), g_inputMade = true;
    g_input.Reset();
    s.mx = static_cast<float>(fl::MouseX()), s.my = static_cast<float>(fl::MouseY());
    s.still = kTurnS;
    return true;
}
bool SetsSubtitles() { return !s.tabs.empty() && kit::SetsSubtitles(KitPage(s.tab)); }
void OptSays(h2::Model& m)
{
    if (SetsSubtitles() && s.box == Box::None)
        SampleSays(s.page, m);
}
Got OptFrame(u32 root, const h2menufill::Marks& marks, int own, std::vector<h2::Window>& out)
{
    if (s.root != root && !Start(root))
        return s.root = 0, Got::No;
    if (!prefsscreen::Read(s.m, root))
        return Got::No;
    if (s.m.state.page >= prefsrules::kLeaving && !s.m.state.turning)
        return Got::Nothing; // (it slides away)
    Follow();
    Added();
    Items();
    optfill::Screen d;
    d.title = L"OPTIONS";
    for (const Tab& t : s.tabs)
        d.tabs.push_back({t.word, t.ctl ? t.maker : t.page >= 0 ? L"FREELANCER" : L"FLVIBED", t.page >= 0 ? 0 : 2});
    d.note = d.tabs[static_cast<size_t>(s.tab)].over; // (whose settings these are, as over its tab)
    d.on = s.tab, d.items = s.items, d.focus = s.focus, d.scroll = s.scroll;
    if (PageNow() == prefsrules::kCredits)
    {
        for (const inforules::Para& p : s.m.credits)
            d.paras.push_back({{p.Text(), h2::kToneWord}, false});
        if (d.paras.empty())
            d.paras.push_back({{L" ", h2::kToneWord}, false});
        d.first = s.read;
    }
    if (SetsSubtitles())
        d.sample = SampleRoom();
    d.said = kit::Said();
    if (d.said.empty() && std::any_of(s.items.begin(), s.items.end(), [](const optfill::Item& i) { return i.sub == L"*"; }))
        d.said = L"* Needs a restart.";
    d.acts = Acts();
    s.acts.clear();
    for (const optfill::Act& a : d.acts)
        s.acts.push_back(a.id);
    d.asks = s.box != Box::None;
    if (d.asks)
        d.question = QuestionNow();
    h2askfill::Marks ask;
    ask.pad = marks.pad, ask.a = marks.glyph[h2menufill::kA], ask.b = marks.glyph[h2menufill::kB], ask.x = marks.glyph[h2menufill::kX];
    ask.enter = marks.key[h2menufill::kA], ask.esc = marks.key[h2menufill::kB];
    optfill::Drawn w = optfill::Describe(d, marks, ask, own);
    s.strip = own + w.strip, s.page = own + w.page, s.lane = own + w.lane, s.boxAt = w.box < 0 ? -1 : own + w.box;
    // (the front end takes about 0.75 s to turn its own page: the last one stands until the next can come whole, then goes for it as every page
    // does - gone with the press it left the screen empty for half a second. The strip says at once which was picked, and the last page takes no
    // press (Mouse: no rows are read). As the screen opens none stands before it: the strip alone, the page once it has its rows. Never past
    // kTurnMostS, then the page as it is)
    h2::Window& p = w.windows[static_cast<size_t>(w.page)];
    if (Whole())
        s.last = p;
    else if (s.turns < kTurnMostS && w.box < 0)
    {
        if (s.last.id.empty())
        {
            s.last.id = p.id, s.last.shows = p.shows + " on its way", s.last.dim = p.dim, s.last.frame = h2::kFrameNone;
            s.last.ax = p.ax, s.last.ay = p.ay, s.last.under = p.under;
        }
        p = s.last;
    }
    // (after that: the page kept for the turn has no lit row, no press lights it)
    if (Drags()) // (a held bar stays lit wherever the pointer went)
        p.pointed = h2::WinSubject({s.page, h2::kPartRow, 0, h2::SlimIndex(s.drag, 2)}), p.pressing = true;
    else if (!s.pad && !d.asks && Whole())
        s.list.Light(p, s.page, h2game::PointedNow(), false);
    out = std::move(w.windows);
    return Got::Yes;
}
bool OptDrew()
{
    h2game::Box b;
    return s.root && h2game::WindowBox(h2::kPartTab, 0, s.tab, b, s.strip) &&
           (s.items.empty() || h2game::WindowBox(h2::kPartList, 0, -1, b, s.page));
}
void Mouse(const uikit::UiInput& u, bool settled)
{
    const bool moved = u.pointer && (u.px != s.mx || u.py != s.my);
    s.mx = u.px, s.my = u.py;
    if (moved)
        s.anew.on = false;
    if (s.held.Step(coreframe::g_frame, u.held) && s.drag < static_cast<int>(s.items.size()))
    {
        h2game::Box b;
        if (moved && h2game::WindowBox(h2::kPartRow, 0, h2::SlimIndex(s.drag, 2), b, s.page) && b.x1 > b.x0)
            SetShare(s.drag, h2::SetShareAt(b.x0, b.x1, u.px));
        return;
    }
    if (s.list.Step(u.click && settled && s.box == Box::None, u.held, u.px, u.py, s.scroll))
        return;
    h2::WinHit at;
    if (!u.pointer || (!moved && !u.click) || !h2game::WindowAt(u.px, u.py, at))
        return;
    if (s.box != Box::None)
    {
        if (at.window != s.boxAt || at.part != h2::kPartAct)
            return;
        s.lit = at.index;
        if (u.click && settled)
            Answer(at.index);
        return;
    }
    if (at.window == s.strip && at.part == h2::kPartTab && u.click && settled)
        return GoTo(at.index);
    if (at.window == s.lane && at.part == h2::kPartAct && u.click && settled && at.index >= 0 && at.index < static_cast<int>(s.acts.size()))
        return void(Give(std::string(s.acts[static_cast<size_t>(at.index)])));
    if (at.window != s.page || at.part != h2::kPartRow)
        return;
    const h2::SlimHit hit = h2::SlimHitOf(at.index);
    if (hit.row < 0 || hit.row >= static_cast<int>(s.items.size()) || s.items[static_cast<size_t>(hit.row)].head)
        return;
    const bool takes = u.click && s.anew.OnlyTakes(hit.row, s.focus);
    s.focus = hit.row, s.scroll = -2;
    if (s.items[static_cast<size_t>(hit.row)].keys && hit.cell >= 0)
        s.cell = hit.cell;
    if (!u.click || !settled || takes)
        return;
    h2game::Box b;
    if (hit.cell == h2::kSlimReset)
        return void(Give("reset"));
    if (s.items[static_cast<size_t>(hit.row)].keys)
        return void(hit.cell >= 0 && Change(hit.row, 0));
    if (hit.cell == 2 && h2game::WindowBox(h2::kPartRow, 0, at.index, b, s.page) && b.x1 > b.x0)
        return s.drag = hit.row, s.held.on = true, SetShare(hit.row, h2::SetShareAt(b.x0, b.x1, u.px));
    (void)Change(hit.row, hit.cell == 0 ? -1 : hit.cell == 1 ? 1 : 0);
}
// The wheel (h2_window.h WheelIn): a list with more than it shows goes under it, its hand where it was
void Wheel(int notches)
{
    h2game::Box bar, b;
    const h2::WinHit at = h2game::PointedNow();
    const h2::SlimHit hit = h2::SlimHitOf(at.index);
    const bool onBar = !s.pad && at.window == s.page && at.part == h2::kPartRow && hit.cell == 2 && hit.row < static_cast<int>(s.items.size());
    switch (h2::WheelIn(h2game::WindowBox(h2::kPartTrack, h2::kBarList, -1, bar, s.page), onBar))
    {
    case h2::WheelDoes::Scroll:
        s.anew.on = false;
        if (h2game::WindowBox(h2::kPartList, 0, -1, b, s.page))
            s.scroll = std::min(static_cast<float>(h2::WinHitOf(bar.subject).index & ~h2::kBarHandle),
                                h2dock::WheelTop(h2::WinHitOf(b.subject).index, notches, static_cast<int>(s.items.size())));
        return;
    case h2::WheelDoes::Change: return void((s.focus = hit.row, Change(hit.row, notches < 0 ? 1 : -1))); // (up: more)
    case h2::WheelDoes::Walk: Walk(notches, false), s.read = std::max(0, s.read + notches);
    }
}
void OptStep(u32 root, float dt, bool pad, bool settled, int wheel)
{
    if (s.root != root)
        return;
    kit::Step(dt);
    s.still += dt, s.sinceMove += dt;
    s.turns = Whole() ? 0 : s.turns + dt;
    s.pad = pad;
    uikit::UiInput u = g_input.Poll(dt, kit::Listens());
    if (settled)
        uikit::Input::TakeTest(u);
    const uikit::Input::PadExtra x = g_input.Extra();
    if (kit::Listens())
    {
        if (u.capturedVk || u.back)
            kit::Heard(u.capturedVk);
        return;
    }
    if (!pad)
        Mouse(u, settled);
    if (s.box != Box::None)
    {
        const h2askfill::Question q = QuestionNow();
        const int n = static_cast<int>(q.answers.size());
        if (u.left || u.right || u.up || u.down)
            s.lit = h2askfill::StepFocus(q.lit, n, u.left ? h2askfill::Step::Left : u.right ? h2askfill::Step::Right : u.up ? h2askfill::Step::Up : h2askfill::Step::Down);
        else if (settled && (u.accept || u.back))
            Answer(u.back ? q.esc : q.lit);
        else if (settled && x.x)
            Answer(h2askfill::Third(q.answers.size(), q.esc)); // (-1: none)
    }
    else if (!s.leaving)
    {
        if (u.up || u.down)
        {
            if (PageNow() == prefsrules::kCredits)
                s.read = std::max(0, s.read + (u.down ? 1 : -1));
            else
                Walk(u.down ? 1 : -1, s.sinceMove > kAgainS);
            s.sinceMove = 0;
        }
        if (u.pageUp || u.pageDown)
            Walk(u.pageDown ? kPageRows : -kPageRows, false), s.read = std::max(0, s.read + (u.pageDown ? kPageRows : -kPageRows));
        if (wheel)
            Wheel(wheel);
        const int tab = static_cast<int>(u.tabNext) - static_cast<int>(u.tabPrev), n = static_cast<int>(s.tabs.size());
        if (tab && n)
            GoTo(((s.tab + tab) % n + n) % n);
        else if (settled && (u.left || u.right))
            (void)Change(s.focus, u.right ? 1 : -1);
        else if (settled && u.accept)
            (void)Give("change");
        else if (settled && (u.defaultKey || x.x))
            (void)Give("default");
        else if (settled && (u.resetKey || x.view))
            (void)Give("reset");
        else if (settled && (u.cancelKey || x.y) && Dirty())
            (void)Give("cancel");
        else if (settled && u.back)
            (void)Give("back");
    }
    if (!prefsscreen::Read(s.m, root)) // (what a press did to the window)
        return;
    prefsscreen::GiveSizeBack();
    if (s.m.state.page == s.asked || (GameStands() && s.still > 2 * kTurnS)) // (come to; or never taken)
        s.asked = -1;
    Leave();
    if (GamePage() && !s.leaving && s.still >= kTurnS && s.m.state.page != PageNow() && !s.m.state.turning && s.m.state.question == Question::None)
        s.still = 0, s.asked = PressGame(prefsrules::kTab, PageNow()) ? PageNow() : -1;
}
bool OptKey(int vk, bool down)
{
    // While the game listens every key is its, handed over here: left on its way, a key of FLvibed's own (the autopilot's K) would never get there.
    // Its release follows it, wherever our box stands by then
    const auto sent = std::find(s.sent.begin(), s.sent.end(), vk);
    if (down ? s.box == Box::Listen && vk != VK_ESCAPE : sent != s.sent.end())
    {
        if (!down)
            s.sent.erase(sent);
        else if (sent == s.sent.end())
            s.sent.push_back(vk);
        (void)fl::SendKey(vk, down);
        return true;
    }
    (void)g_input.PushKey(vk, down, kit::Listens());
    return true;
}
std::string OptStatus()
{
    std::ostringstream o;
    o << " tab=" << s.tab << " of " << s.tabs.size() << " [" << (s.tabs.empty() ? "" : str::Narrow(s.tabs[static_cast<size_t>(s.tab)].word)) << "] page=" << s.m.state.page << " turning=" << s.m.state.turning
      << " readable=" << s.m.readable << " focus=" << s.focus << " cell=" << s.cell << " box=" << static_cast<int>(s.box) << " lit=" << s.lit << " leaving=" << s.leaving << " dirty=" << Dirty() << " said=[" << str::Narrow(kit::Said()) << "]";
    for (size_t i = 0; i < s.items.size(); ++i)
    {
        const optfill::Item& r = s.items[i];
        h2game::Box b = {};
        const bool seen = h2game::WindowBox(h2::kPartRow, 0, static_cast<int>(i), b, s.page);
        o << "\n  " << i << (static_cast<int>(i) == s.focus ? " *" : "  ") << (r.head ? "== " : "") << "[" << r.id << " | " << str::Narrow(r.name) << " | " << str::Narrow(r.keys ? r.key[0] + L" , " + r.key[1] : r.value) << " | " << str::Narrow(r.sub)
          << (r.off ? " | off" : "") << (r.changed ? " | changed" : "");
        if (const From f = s.from[i]; f.of == From::Game && r.form == h2::kSetMeter)
            o << " | " << s.m.rows[static_cast<size_t>(f.i)].at << " of " << s.m.rows[static_cast<size_t>(f.i)].lo << ".." << s.m.rows[static_cast<size_t>(f.i)].hi;
        if (seen)
            o << " | " << lroundf(b.x0) << " " << lroundf(b.y0) << " " << lroundf(b.x1) << " " << lroundf(b.y1);
        o << "] " << str::Narrow(r.help);
    }
    return o.str();
}
bool OptAct(int i, const std::string& act)
{
    if (act == "tab")
        return GoTo(i), true;
    if (act == "answer")
        return Answer(i), true;
    if (act == "wheel") // (a world has no real wheel, and the harness's own, dimouse::Wheel, is the game's: RealWheel leaves it out)
        return Wheel(i), true;
    if (i < 0 || i >= static_cast<int>(s.items.size()))
        return false;
    s.focus = i, s.scroll = -1;
    return act.empty() || (act == "+" ? Change(i, 1) : act == "-" ? Change(i, -1) : Give(act));
}
void OptGone()
{
    kit::Close(true);
    prefsscreen::GiveSizeBack(); // (the window gone with the answer)
    s = State();
}
Got OptRead(u32, const Hand&, h2menufill::Menu&) { return Got::Yes; } // (its own Frame reads it)
bool OptDo(u32, const char*, const h2menufill::Row*) { return false; }
constexpr Page kOptionsPage = {OptFrame, OptDrew, OptStep, OptKey, OptStatus, OptAct, nullptr, OptSays};
} // namespace

static float SampleWide() { return 0.8f * static_cast<float>(fl::ScreenWidth()); } // (nothing stands beside it: as wide as a subtitle may be)
float SampleRoom(bool largest)
{
    constexpr float kAir = 0.012f; // (over and under it, of the screen's height)
    subsbox::Line l;
    bool box = false;
    const float H = static_cast<float>(fl::ScreenHeight());
    return H > 0 && kit::Sample({0, 0, SampleWide(), 0}, l, box, largest) ? (l.bottom - l.top) / H + 2 * kAir : 0;
}
void SampleSays(int window, h2::Model& m)
{
    subsbox::Line l;
    bool box = false;
    h2game::Box b;
    if (!h2game::WindowBox(h2::kPartView, optfill::kSampleAt, 0, b, window))
        return;
    const float x = (b.x0 + b.x1) / 2, wide = SampleWide();
    if (kit::Sample({x - wide / 2, b.y0, x + wide / 2, b.y1}, l, box))
        h2subsfill::Sample(l, box, m);
}

const Kind kOptions = {"options", &exe::VtPrefs, OptRead, OptDo, nullptr, OptGone, &kOptionsPage};
} // namespace h2menus
