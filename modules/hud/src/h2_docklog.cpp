// The LOG page: the journal's two tabs, the live objective's place, where the player is; a death's log with its buttons
// (h2_dockstate.h; what is drawn: h2_dockfill_nn.h DescribeLog; the window's own rules: core\game\screens\mlog_screen.h).
#include "h2_dockstate.h"

#include "h2/h2_kinds.h" // Dist
#include "hudhost.h"     // HostObjectiveText
#include "nnstrip.h"
#include "game/screens/mlog_screen.h"
#include "game/screens/places_screen.h"
#include "game/screens/tutorial_screen.h"
#include "ui/views.h"

namespace h2dock
{
const char* LogMissing() { return mlogscreen::JournalReady() ? nullptr : "a symbol of the journal's rule is missing"; } // (the death's buttons': Take)
void OpenLog() // (the journal by the window's rule, mlogscreen::JournalNow; its force mode after a death)
{
    g.logHand = LogHand();
    g.logHand.m.was = ~0u; // (a key held as the page opens - fire, at the death - presses nothing until it is let go and pressed again)
    g.logTab = mlogscreen::OpeningTab(), g.logStamp = 0, g.logReadTab = -1, g.whereDue = 0, g.logDeath = mlogscreen::ForcedLog();
    Untried(g.logUntried, "the LOG page (it reads the journal as the game's window does; no pause in flight there)");
    Log("hud2 dock: the LOG page is open (on %s%s)", g.logTab == mlogscreen::kTabLog ? "LOG" : "MISSION", g.logDeath ? ", a death's" : "");
}
// The death's log's button pressed (mlogscreen::DeathKey, -1 none): the window's own calls, in its order; the page goes as the window does.
// False: the page is closed. One that faulted leaves the log and its buttons standing, said in the log: another may be pressed
bool DeathStep(int button)
{
    if (button >= 0)
    {
        if (!mlogscreen::DeathPress(static_cast<mlogscreen::DeathKey>(button)))
            return Log("hud2 dock: a death's button faulted (in the log): the death's log stands with its buttons"), true;
        g.logDeath = false;
        return Close("a death's button pressed"), false;
    }
    if (g.logDeath && !mlogscreen::ForcedLog()) // (the game left its force mode - a load, a respawn by another way: the death's page goes with it)
        return g.logDeath = false, Close("the game's force mode of the log ended"), false;
    return true;
}
// The LOG page's frame: the journal read again when the log or the tab changed (the window's rebuild: mlogscreen::JournalStamp); SHOW ON MAP
// is the page's own MAP tab pressed
int MapTab()
{
    std::vector<nnstrip::Word> words;
    nnstrip::Words(words);
    for (const nnstrip::Word& w : words)
        for (size_t i = 0; w.tab >= 0 && w.tab < nntabs::kAllTabs && nntabs::kTabs[w.tab].cmd == nntabs::kCmdMap && i < g.facts.rooms.size(); ++i)
            if (g.facts.rooms[i].group == w.group && g.facts.rooms[i].word == w.word)
                return static_cast<int>(i);
    return -1;
}
MendAsk LogStepOf(const Ins& in, float dt)
{
    g.logHand.text = TextKept(g.logHand.text);
    MendAsk a = LogStep(g.logHand, g.logTab, g.facts, g.windows, in, dt);
    if (const int map = a.map ? MapTab() : -1; map >= 0)
        a.room.ask = kAskRoom, a.room.index = map, Log("hud2 dock: the LOG: SHOW ON MAP (%s)", text::Utf8(g.facts.goalPlace).c_str());
    return a;
}
namespace
{
// The live objective's place, as the game gives it (events.h ObjectiveStep): the object its step names, where that stands in this system; else
// its navmarker: what stands there, or its system. "" none of them: the objective has no place (OW 2249: only where the game has one)
std::wstring GoalPlace()
{
    ObjectiveStep step = {};
    if (!hostcalls::ObjectiveNow(&step))
        return L"";
    for (int i = 0; i < step.refCount && i < 4; ++i)
        if (const u32 id = space::ObjectiveObject(step.refs[i]))
            if (const std::wstring name = hudinfo::DisplayName(id); !name.empty())
                return name;
    if (!step.hasNav)
        return L"";
    if (step.navSystem == fl::PlayerSystem())
    {
        constexpr float kAtM = 2000; // (a navmarker stands by what it means, not on it)
        const space::Contact* at = nullptr;
        float least = kAtM * kAtM;
        const std::vector<space::Contact> all = space::Contacts();
        for (const space::Contact& c : all)
            if (!c.ship && c.dock && c.id)
            {
                const float x = c.pos[0] - step.nav[0], y = c.pos[1] - step.nav[1], z = c.pos[2] - step.nav[2];
                if (const float d = x * x + y * y + z * z; d < least)
                    least = d, at = &c;
            }
        if (at)
            if (const std::wstring name = hudinfo::DisplayName(at->id); !name.empty())
                return name;
    }
    return hudinfo::SystemNameOf(step.navSystem);
}
void ReadGoal(Facts& f)
{
    f.goalPlace.clear(), f.goalTime.clear(), f.goalMap = false;
    if (!GoalHere(f))
        return;
    f.goalPlace = GoalPlace();
    if (const float t = hudinfo::MissionTimer(); t >= 0) // (none is known to count in the game: docs\game\hud.md "HUD 2 readers")
    {
        const int s = static_cast<int>(t);
        wchar_t m[24];
        swprintf_s(m, L"%d:%02d", s / 60, s % 60);
        f.goalTime = m;
    }
    f.goalMap = !f.goalPlace.empty() && MapTab() >= 0;
}
// Where the player is, as the game's LOG page reads it (mlog_screen.cpp Read, Prepare): the live step's words, the base or the zone, the
// ship, the places near; again every two seconds, and at once when the journal changed
void ReadWhere(Facts& f, bool fresh)
{
    const u32 now = flclock::WallMs();
    if (!fresh && g.whereDue && static_cast<int>(now - g.whereDue) < 0)
        return;
    g.whereDue = (now + 2000) | 1;
    wchar_t step[256] = {};
    f.objective = HostObjectiveText(step, 256) ? step : text::Ids(0x40F); // (none: the journal's own word for it, mlog_screen.cpp JournalNow)
    for (wchar_t& c : f.objective) // (one run of words)
        c = c == L'\n' || c == L'\r' ? L' ' : c;
    const screens::Here here = screens::ReadHere();
    f.herePlace = here.place, f.hereSystem = here.system, f.hereDocked = here.docked, f.shipName = baseinfo::ShipName();
    std::vector<screens::Place> places;
    f.nearCount = screens::ReadNearest(places, kNearMost);
    f.nearby.clear();
    for (const screens::Place& p : places)
        f.nearby.push_back({p.name, p.what, h2::Dist(p.distance)});
    if (f.places < 0)
        f.places = static_cast<int>(places.size());
}
} // namespace
bool LogRead(const MendAsk& a)
{
    if (!DeathStep(a.death))
        return false;
    if (a.death >= 0) // (its button faulted: the page as it was)
        return true;
    Facts& f = g.facts;
    const bool pad = views::DevicePad();
    const uint64_t stamp = mlogscreen::JournalStamp() ^ (tutorialscreen::JournalStamp(pad) * 0x9E3779B97F4A7C15ull); // (an objective that names a key says it for this hand)
    if (!g.logDeath)
        ReadWhere(f, stamp != g.logStamp);
    if (!f.listed) // (the larger of its two tabs, once an open)
    {
        size_t most = 0;
        for (const int tab : {mlogscreen::kTabLog, mlogscreen::kTabMission})
            if (mlogscreen::Journal j; mlogscreen::JournalNow(tab, j))
                most = std::max(most, j.entries.size());
        Listed(f, most);
    }
    if (mlogscreen::Journal j; (stamp != g.logStamp || g.logTab != g.logReadTab) && !mlogscreen::JournalNow(g.logTab, j))
    {
        if (!ReadFaulted("the journal")) // (the last read stands meanwhile; read again the next frame)
            return false;
    }
    else if (stamp != g.logStamp || g.logTab != g.logReadTab)
    {
        g.logStamp = stamp, g.logReadTab = g.logTab;
        f.log.clear();
        for (const mlogscreen::Entry& e : j.entries)
        {
            f.log.push_back({e.head, e.text, e.current, e.death});
            TermsApart(e.fs, f.log.back().text, f.log.back().terms); // (an accepted job's entry is its offer's text, its terms its first lines)
            f.log.back().text = tutorialscreen::Journal(text::Prices(f.log.back().text), pad);
        }
        f.logEmpty = j.empty;
        if (j.entries.empty() && j.empty.empty()) // (a tab with none of its own: the window shows nothing there; the page says so)
            f.logEmpty = f.words ? (*f.words)[kWEmpty] : L"";
    }
    f.logTab = g.logTab, f.server = space::Multiplayer(), f.logDeath = g.logDeath;
    ReadPlace(f, kLog);
    const int n = static_cast<int>(f.log.size());
    g.logHand.m.row = n ? RowIn(g.logHand.m.row, n) : 0;
    f.row = n ? g.logHand.m.row : -1, f.textFirst = g.logHand.text;
    ReadGoal(f);
    return true;
}
void LogSaid(std::string& s)
{
    const Facts& f = g.facts;
    s += (f.server && f.words ? " title=[" + text::Utf8((*f.words)[kWTitleLogMp]) + "]" : TitleSaid(kLog)) + " tab=" + (f.logTab == 0 ? "LOG" : "MISSION") +
         " row=" + std::to_string(f.row) + " entries=" + std::to_string(f.log.size()) + " empty=[" + text::Utf8(f.logEmpty) + "]";
    int current = -1;
    for (size_t i = 0; i < f.log.size(); ++i)
        current = f.log[i].current && current < 0 ? static_cast<int>(i) : current;
    s += " current=" + std::to_string(current) + " death=" + std::to_string(f.logDeath ? 1 : 0) + " acts=";
    for (const h2::Window& w : g.windows)
        for (const auto& a : w.acts)
            s += w.id == "prompts" || w.id == "log" ? "[" + text::Utf8(a.word) + "]" : ""; // (the force mode's plates first)
    s += " goal=[" + text::Utf8(f.goalPlace) + "] map=" + std::to_string(f.goalMap ? 1 : 0);
    s += " where=[" + text::Utf8(f.herePlace) + "|" + text::Utf8(f.hereSystem) + "|" + text::Utf8(f.shipName) + "|" + text::Utf8(f.objective) + "] near=" + std::to_string(f.nearby.size()) +
         " sized=" + std::to_string(f.listed) + "," + std::to_string(f.places);
    for (size_t i = 0; i < f.log.size() && i < 6; ++i)
        s += " [" + text::Utf8(HeadWord(f.log[i].head)) + "|" + text::Utf8(FirstLine(f.log[i].text)).substr(0, 60) + (f.log[i].current ? "|CURRENT" : "") + "]";
}
bool LogKeeps() { return g.logDeath && mlogscreen::ForcedLog(); } // (as long as the game's force mode is on, not latched at the open)
} // namespace h2dock
