// The MAP's page (h2_dockstate.h; what is drawn: h2_dockfill_map.h; its hand: h2_dockhand.h MapStep). It stands WITH the game's nav map, which
// navnew grows over the screen: the game draws the map, keeps its selection and does what a press asks by its own buttons (navskin.h), and the
// page says the rest - the places near, the known bases (core\game\mapbases.h), the route, the layers, what is selected.
#include "h2_dockstate.h"

#include "h2/h2_kinds.h" // Dist
#include "h2_ask.h"
#include "hudhost.h"
#include "navnew.h"
#include "navskin.h"
#include "skinchip.h"
#include "game/gamedata.h"
#include "game/hudinfo.h"
#include "game/mapbases.h"
#include "game/navdests.h"
#include "game/navview.h"
#include "game/nnwin.h"
#include "game/screens/mlog_screen.h"
#include "str.h"
#include "ui/ui.h"
#include "ui/views.h"

#include <cmath>

namespace h2dock
{
namespace
{
constexpr u32 kAgainMs = 2000;                     // how far things are, and the route, are read again so often
constexpr float kFlyHold = 0.35f, kFlyMost = 9.0f; // seconds: the universe's view stands so long on the way to another system; the way given up
// what the page has read of the game, by the open
std::vector<navdests::Dest> g_places;
std::vector<mapbases::Base> g_bases;
std::vector<h2::WinRow> g_baseRows; // (in the order asked for; a row's id its place in g_bases)
std::vector<space::Waypoint> g_route;
std::vector<float> g_routeFar; // metres from the stop before it, under 0 not known
// ... before it, the mission's stops, and where each is
constexpr int kStepsMost = 64;
std::vector<mlogscreen::Stop> g_stops;
ObjectiveStep g_steps[kStepsMost];
int g_stepCount = 0;
const ObjectiveStep* StepOf(size_t row)
{
    const int i = row < g_stops.size() ? g_stops[row].index : -1;
    return i >= 0 && i < g_stepCount && g_steps[i].hasNav ? &g_steps[i] : nullptr;
}
int g_baseSort = -1;
bool g_basesAsked = false;
u32 g_due = 0;
bool g_wasPicked = false;
float g_pickX = 0, g_pickY = 0;
bool g_untried = false;
// what the selection's card was composed for, once: its infocard, its object (whose base is always the same one) and what the player knows of it
struct CardOf
{
    u32 info = 0, id = 0;
    int visit = 0;
    bool operator==(const CardOf& o) const { return info == o.info && id == o.id && visit == o.visit; }
} g_cardOf;
bool g_aborting = false; // (the game's abort question stands and ours was asked for it)
// the way to a base of another system: out to the universe, a moment there, into the system, its middle on the base
struct Fly
{
    enum At
    {
        None,
        Out,
        Hold,
        In
    } at = None;
    u32 system = 0;
    float x = 0, z = 0, left = 0, hold = 0;
} g_fly;

navskin::Button ButtonOf(int id)
{
    navskin::Button all[32];
    const int n = navskin::Buttons(all, 32);
    return id >= 0 && id < n ? all[id] : navskin::Button();
}
// the map where it can be moved: the legend, the info card and the game's own base list (left on by another sitting) have no map under them
void MapLayer()
{
    if (const int layer = navskin::LayerNow(); layer == 4 || layer == 6 || layer == 7)
        navskin::ChipPress(navskin::kPhysicalButton);
}
void Centre(float x, float z)
{
    navview::CentreOn(x, z);
    views::mapSpot = {true, x, z};
}
void FlyTo(u32 system, float x, float z)
{
    const u32 root = MapWindow();
    MapLayer();
    g_fly = Fly(), views::mapSpot.on = false;
    if (navview::ShowsSystem(root) && navview::ShownSystemId(root) == system)
        return Centre(x, z);
    g_fly.system = system, g_fly.x = x, g_fly.z = z, g_fly.left = kFlyMost, g_fly.at = Fly::Out;
    if (navview::ShowsSystem(root))
        navskin::ChipPress(navskin::kUniverseButton);
}
void FlyStep(float dt)
{
    const u32 root = MapWindow();
    if (g_fly.at == Fly::None)
        return;
    g_fly.left -= dt;
    if (g_fly.left <= 0)
        return Log("hud2 dock: the map's way to system %08X given up at step %d", g_fly.system, static_cast<int>(g_fly.at)), void(g_fly = Fly());
    if (navview::Moving(root))
        return;
    if (g_fly.at == Fly::Out && navview::ShowsSirius(root))
        g_fly.at = Fly::Hold, g_fly.hold = kFlyHold;
    else if (g_fly.at == Fly::Hold && (g_fly.hold -= dt) <= 0)
    {
        if (!mapbases::OpenSystem(root, g_fly.system))
            return Log("hud2 dock: the map opens no system %08X", g_fly.system), void(g_fly = Fly());
        g_fly.at = Fly::In;
    }
    else if (g_fly.at == Fly::In && navview::ShowsSystem(root) && navview::ShownSystemId(root) == g_fly.system && navview::Movable())
        Centre(g_fly.x, g_fly.z), g_fly = Fly();
}

std::wstring Standing(const std::string& faction, int& tone)
{
    float v = 0;
    if (faction.empty() || !gamedata::Standing(faction, v))
        return tone = h2::kToneQuiet, std::wstring();
    const statusrules::Band b = statusrules::BandOf(v);
    return tone = ToneOfBand(b), statusrules::BandWord(b);
}
// the known bases as rows, each coloured by its faction's standing, its word beside it; sorted as the hand has it
void BaseRows(int sort)
{
    if (!g_basesAsked)
    {
        const double t = perf::Now();
        g.facts.map.read = mapbases::Read(g_bases), g_basesAsked = true, g_baseSort = -1;
        Log("hud2 dock: the map's known bases: %d, %s, %.1f ms", static_cast<int>(g_bases.size()), g.facts.map.read ? "read" : "NOT READ", (perf::Now() - t) * 1000);
    }
    if (sort == g_baseSort)
        return;
    g_baseSort = sort, g_baseRows.clear();
    for (size_t i = 0; i < g_bases.size(); ++i)
    {
        const mapbases::Base& b = g_bases[i];
        h2::WinRow r;
        int tone = h2::kToneQuiet;
        const std::wstring word = Standing(b.faction, tone), faction = text::Ids(gamedata::FactionShortIds(b.faction));
        r.id = std::to_string(i), r.name = {text::Ids(b.nameIds), tone};
        r.cells = {h2::WinCell{h2::kCellWord, {faction, h2::kToneWord}}, h2::WinCell{h2::kCellWord, {word, tone}}, h2::WinCell{h2::kCellWord, {text::Ids(b.systemIds), h2::kToneWord}}};
        g_baseRows.push_back(r);
    }
    const int cell = sort == kMapByFaction ? 0 : sort == kMapBySystem ? 2 : -1;
    std::stable_sort(g_baseRows.begin(), g_baseRows.end(), [cell](const h2::WinRow& a, const h2::WinRow& b) {
        const int c = cell < 0 ? 0 : _wcsicmp(a.cells[static_cast<size_t>(cell)].text.s.c_str(), b.cells[static_cast<size_t>(cell)].text.s.c_str());
        return c ? c < 0 : _wcsicmp(a.name.s.c_str(), b.name.s.c_str()) < 0;
    });
}
void ReadPlaces()
{
    const u32 now = flclock::WallMs();
    if (g_due && static_cast<int>(now - g_due) < 0 && space::Waypoints().size() == g_route.size()) // (a waypoint set or gone shows at once, whoever did it)
        return;
    g_due = (now + kAgainMs) | 1;
    // (read nearest first, again: the hand, and a click waiting for its second, stay on their place, not on its line)
    int& row = g.map.tab == kMapPlaces ? g.map.m.row : g.map.row[kMapPlaces];
    int* const hold[] = {&row, g.map.clicks.list == kMapPlaces ? &g.map.clicks.row : nullptr};
    u32 on[2] = {};
    for (int i = 0; i < 2; ++i)
        on[i] = hold[i] && *hold[i] >= 0 && *hold[i] < static_cast<int>(g_places.size()) ? g_places[static_cast<size_t>(*hold[i])].id : 0;
    navdests::Read(g_places);
    for (int i = 0; i < 2; ++i)
        if (on[i])
        {
            const auto q = std::find_if(g_places.begin(), g_places.end(), [&](const navdests::Dest& d) { return d.id == on[i]; });
            *hold[i] = q != g_places.end() ? static_cast<int>(q - g_places.begin()) : i ? -1 : *hold[i];
        }
    // (the mission's stops, then the player's own waypoints: one never hides the other, both have their marks on the map)
    g_route = space::Waypoints(), g_routeFar.clear(), g_stops = mlogscreen::MissionStops();
    if (!g_stops.empty())
        g_stepCount = hostcalls::g.ObjectiveSteps ? std::min(kStepsMost, hostcalls::g.ObjectiveSteps(g_steps, kStepsMost)) : 0;
    space::Pilot me;
    const bool have = space::ReadPilot(me);
    float from[3] = {me.pos[0], me.pos[1], me.pos[2]};
    u32 system = me.system;
    for (const space::Waypoint& q : g_route)
    {
        const float x = q.pos[0] - from[0], y = q.pos[1] - from[1], z = q.pos[2] - from[2];
        g_routeFar.push_back(have && q.system == system ? std::sqrt(x * x + y * y + z * z) : -1.0f);
        memcpy(from, q.pos, sizeof(from)), system = q.system;
    }
}
// What a waypoint of the player's is called, in the list and in its popup alike: its object as the map on show names it (docked too, where no object of
// space is there to ask), else as the game names it from here - its own word for one not found yet -, else plainly a waypoint
std::wstring MarkName(const space::Waypoint& q)
{
    if (const u32 ids = q.object && !hudinfo::IsLaneRing(q.object) ? navview::NameOf(MapWindow(), q.object) : 0)
        return text::Ids(ids);
    const std::wstring name = q.object ? hudinfo::RouteName(q.object) : std::wstring();
    return name.empty() ? (*g.facts.words)[kWWaypoint] : name;
}
void RowsOf(MapPage& p)
{
    if (p.tab == kMapBases)
        return BaseRows(p.sort), void(p.rows = g_baseRows);
    p.rows.clear();
    if (p.tab == kMapPlaces)
        for (const navdests::Dest& d : g_places)
        {
            h2::WinRow r;
            r.id = std::to_string(d.id), r.name.s = d.name, r.sub = {d.kind, h2::kToneQuiet}, r.cells = h2::WordCells({h2::Dist(d.dist), h2::kToneWord});
            p.rows.push_back(r);
        }
    else
    {
        space::Pilot me;
        const bool have = space::ReadPilot(me);
        for (size_t i = 0; i < g_stops.size(); ++i)
        {
            h2::WinRow r;
            r.id = std::to_string(i), r.name.s = (g_stops[i].number ? std::to_wstring(g_stops[i].number) + L"  " : L"") + g_stops[i].text; // (the number on its mark on the map)
            const ObjectiveStep* const q = StepOf(i);
            if (q)
                r.sub = {hudinfo::SystemNameOf(q->navSystem), h2::kToneQuiet};
            if (q && have && q->navSystem == me.system)
                r.cells = h2::WordCells({h2::Dist(std::hypot(q->nav[0] - me.pos[0], q->nav[1] - me.pos[1], q->nav[2] - me.pos[2])), h2::kToneWord});
            p.rows.push_back(r);
        }
        for (size_t i = 0; i < g_route.size(); ++i)
        {
            const space::Waypoint& q = g_route[i];
            h2::WinRow r;
            r.id = "w" + std::to_string(i), r.name.s = std::to_wstring(i + 1) + L"  " + MarkName(q);
            r.sub = {hudinfo::SystemNameOf(q.system), h2::kToneQuiet};
            if (g_routeFar[i] >= 0)
                r.cells = h2::WordCells({h2::Dist(g_routeFar[i]), h2::kToneWord});
            p.rows.push_back(r);
        }
    }
}
// The player's waypoint a row of the route's tab is, -1: a stop of the mission's, or no row
int RouteAt(int row)
{
    const int i = row - static_cast<int>(g_stops.size());
    return i >= 0 && i < static_cast<int>(g_route.size()) ? i : -1;
}
// What a row of the left list is a waypoint of: its place, and the waypoint that stands there already (its place in the player's list, -1 none).
// False: nothing the player may set or take away (a stop of the mission's)
struct MarkOf
{
    const float* pos = nullptr;
    u32 object = 0, system = 0;
    int stands = -1;
};
bool Markable(int tab, int row, MarkOf& m)
{
    if (tab == kMapRoute)
        return (m.stands = RouteAt(row)) >= 0;
    if (tab == kMapPlaces && row >= 0 && row < static_cast<int>(g_places.size()))
    {
        const navdests::Dest& d = g_places[static_cast<size_t>(row)];
        m.pos = d.pos, m.object = d.id, m.system = d.system;
    }
    else if (tab == kMapBases && row >= 0 && row < static_cast<int>(g_baseRows.size()))
    {
        const mapbases::Base& b = g_bases[static_cast<size_t>(atoi(g_baseRows[static_cast<size_t>(row)].id.c_str()))];
        m.pos = b.pos, m.object = b.object, m.system = b.system;
    }
    for (size_t i = 0; m.pos && i < g_route.size(); ++i)
        if (m.object && g_route[i].object == m.object)
            m.stands = static_cast<int>(i);
    return m.pos != nullptr;
}
// Whether what a row of the left list is has a place the map can show
bool HasPlace(int tab, int row)
{
    return row >= 0 && (tab != kMapRoute || RouteAt(row) >= 0 || StepOf(static_cast<size_t>(row)));
}
// the layers: the game's buttons by what they do; one the view cannot use now is not there (the maintainer, 21 Dec 2026: "it doesn't show me buttons I
// shouldn't be able to press"), and its panel stands by all of them, so nothing beside it moves
void Layers(MapPage& p, const Words& w)
{
    navskin::Button all[32];
    const int n = navskin::Buttons(all, 32);
    p.layers.clear(), p.mission.clear(), p.onward.clear(), p.acts.clear();
    auto head = [&](Word word) {
        h2::WinRow r;
        r.head = true, r.name.s = w[word], p.layers.push_back(r), ++p.layersMost;
    };
    p.layersMost = 0;
    auto row = [&](const navskin::Button& b) {
        h2::WinRow r;
        const bool legend = b.id == navskin::kLegendButton, on = legend ? p.legend : b.current;
        ++p.layersMost;
        if (!b.enabled && !legend && !(on && b.group != navskin::GFilter)) // (the one in force stands, its tick says so; a filter only while the game has it: 0x4A0220)
            return;
        r.id = std::to_string(b.id), r.name.s = b.word;
        h2::WinCell c;
        c.kind = h2::kCellSet, c.caret = on ? h2::kSetOn : h2::kSetOff;
        r.cells = {c}, p.layers.push_back(r);
    };
    for (int group = 0; group < 3; ++group)
    {
        head(group == 0 ? kWMapView : group == 1 ? kWLayers : kWMapShips);
        for (int i = 0; i < n; ++i)
            if ((group == 0 && (all[i].group == navskin::GView || i == navskin::kLabelsButton)) || (group == 1 && all[i].group == navskin::GLayer && i != navskin::kBaseListButton) ||
                (group == 2 && all[i].group == navskin::GFilter && i != navskin::kLabelsButton))
                row(all[i]);
        if (p.layers.back().head) // (a head with nothing under it)
            p.layers.pop_back();
    }
    h2::Binding none;
    none.glyph.SetNone(), none.key.SetNone();
    for (int i = 0; i < n; ++i)
        if (all[i].shown && all[i].enabled && all[i].group == navskin::GMission)
        {
            p.mission.push_back({"native:" + std::to_string(i), all[i].word, none});
            if (i == navskin::kContinueButton)
                p.onward = p.mission.back().id;
        }
        // (in a system the wheel and the triggers zoom: the game's two steps are the universe's alone, OPEN SYSTEM; the waypoints' are the page's own: Picked)
        else if (all[i].shown && all[i].enabled && all[i].group == navskin::GSelect && (p.universe || (i != 6 && i != 7)) && i != navskin::kSetWaypointButton &&
                 i != navskin::kBestPathButton && i != navskin::kClearWaypointButton && i != navskin::kClearAllButton)
            p.acts.push_back({"native:" + std::to_string(i), all[i].word, none});
}
// what is selected on the map, as a waypoint: where, on which object, in which system; the player's waypoint that stands there, -1 none
struct MarkPicked
{
    float world[3] = {};
    u32 object = 0, system = 0;
    int stands = -1;
} g_mark;
void Picked(MapPage& p, const Words& w)
{
    float x = 0, y = 0;
    p.picked = ButtonOf(6).shown || ButtonOf(7).shown; // (the popup stands, by the zoom button every popup shows: navskin.cpp DrawCanvas)
    if (p.picked && !g_wasPicked)
        g_pickX = static_cast<float>(fl::MouseX()), g_pickY = static_cast<float>(fl::MouseY());
    g_wasPicked = p.picked;
    if (!p.picked)
        return;
    navnew::Selected s = navnew::SelectedNow();
    mapbases::Zone zone; // (no object there: the zone the point lies in, as the game's own INFO)
    if (!s.object && !p.universe && mapbases::ZoneAt(MapWindow(), zone))
        s.nameIds = zone.nameIds, s.infoIds = zone.infoIds, s.id = zone.id, s.visit = zone.visit;
    if (!navnew::SelectedAt(x, y))
        x = g_pickX, y = g_pickY;
    const float r = 0.014f * static_cast<float>(fl::ScreenHeight());
    p.at = {x - r, y - r, x + r, y + r};
    p.name = s.nameIds ? text::Ids(s.nameIds) : w[kWPoint], p.line = {};
    const std::wstring what = p.name; // (its card's, where a waypoint names the popup)
    if (s.object && !p.universe) // (a system of Sirius is no object with a faction and a distance)
    {
        bool card = false, read = false, has = false;
        u32 edge = 0;
        std::wstring name;
        float att = 0;
        navnew::ReadRight(card, read, edge, name, has, p.line.s);
        p.line.tone = s.id && space::AttitudeToPlayer(s.id, att) ? ToneOfBand(statusrules::BandOf(att)) : static_cast<int>(h2::kToneQuiet);
    }
    h2::Binding none;
    none.glyph.SetNone(), none.key.SetNone();
    const bool tells = s.infoIds && !(s.object && s.id && hudinfo::Undiscovered(s.id));
    // A waypoint and a route, only while the game would offer them (space.h MaySetWaypoint; the maintainer, 21 Dec 2026: "I rather you change the NavMap so
    // that it doesn't show me buttons I shouldn't be able to press"). A route asked for in a room goes by the game's own button, from the place the ship leaves
    g_mark = MarkPicked();
    if (!p.universe && s.placed)
    {
        memcpy(g_mark.world, s.world, sizeof(g_mark.world)), g_mark.object = s.object ? s.id : 0, g_mark.system = navview::ShownSystemId(MapWindow());
        // (where the click was, while the map stands as it stood then: the selection goes to the nearest thing with a name, a ring beside the waypoint)
        const float reach = navnew::kWaypointReach * static_cast<float>(fl::ScreenHeight());
        g_mark.stands = std::hypot(g_pickX - x, g_pickY - y) < 3 * reach ? navview::WaypointAt(MapWindow(), g_pickX, g_pickY, reach) : -1;
        if (g_mark.stands < 0)
            g_mark.stands = navview::WaypointAt(MapWindow(), x, y, reach);
        const bool stands = g_mark.stands >= 0 && g_mark.stands < static_cast<int>(g_route.size()), may = space::MaySetWaypoint();
        if (const int word = MarkWord(stands, may, space::MayRemoveWaypoint(g_mark.stands)))
            p.acts.push_back({stands ? "wpremove" : "wpset", w[static_cast<Word>(word)], none});
        if (!stands && may && (!p.docked || ButtonOf(navskin::kBestPathButton).shown))
            p.acts.push_back({"wproute", w[kWSetRoute], none});
        if (stands) // (by the list's own name for it, so the two never say two things)
            p.name = MarkName(g_route[static_cast<size_t>(g_mark.stands)]);
        if (stands && !s.object && s.nameIds) // (... where it is)
            p.line = {what, h2::kToneQuiet};
    }
    if (const navskin::Button all = ButtonOf(navskin::kClearAllButton); !p.universe && all.shown && all.enabled)
        p.acts.push_back({"native:" + std::to_string(all.id), all.word, none});
    if (tells)
        p.acts.push_back({"info", w[kWTitleInfo], none});
    if (p.info = g.map.info = g.map.info && tells; p.info)
    {
        p.card = h2::WinCard(), p.card.name = {what, h2::kToneWord}, p.card.kind = p.line;
        static std::vector<h2::WinPara> words;
        const int seen = s.id ? infobody::VisitByte(s.id) : 0;
        if (const CardOf now = {s.infoIds, s.id, s.visit | (seen > 0 ? seen : 0)}; !(now == g_cardOf))
            g_cardOf = now, words = CardWords(infobody::MapCard(s.id, s.infoIds, s.object ? mapbases::BaseBehind(navview::ShownSystemId(MapWindow()), s.id) : 0, s.visit));
        p.card.paras = words.empty() ? CardText(s.infoIds) : words;
    }
}
// ABORT MISSION asks in the words' place of the game's own map, by two buttons of its own there (0x49F2E0: string 1243 alone, 1673 on a
// server, where the group is left too): the one question box asks instead, and its answer presses that button. No box can stand: NO
constexpr char kAbortAsk[] = "abort";
void Abort(const Words& w)
{
    const u32 yes = uiclick::FindVisible("NavMapAbortYesButton");
    if (!yes)
        return h2ask::OwnStands(kAbortAsk) ? h2ask::Withdraw(kAbortAsk) : void(g_aborting = false);
    if (g_aborting)
        return;
    auto answer = [](const char* button) {
        const u32 c = uiclick::FindVisible(button);
        const bool pressed = c && uiclick::Click(c);
        Log("hud2 dock: the map's %s: %s", button, pressed ? "pressed" : "NOT pressed");
        g_aborting = pressed; // (the game's question still stands: ours is asked again)
    };
    h2ask::Own q;
    const std::wstring word = ButtonOf(navskin::kAbortButton).word;
    q.id = kAbortAsk, q.title = word + L"?", q.line = text::Ids(space::Multiplayer() ? 1673 : 1243), q.risk = true;
    q.answers = {{word, [answer] { answer("NavMapAbortYesButton"); }}, {w[kWCancel], [answer] { answer("NavMapAbortNoButton"); }}};
    q.first = q.esc = 1;
    g_aborting = h2ask::Ask(std::move(q));
    if (!g_aborting)
        answer("NavMapAbortNoButton");
}
// The legend by the foot of the layers' panel, as it was last drawn: the tallest box at the screen's right
void Legend(MapPage& p)
{
    p.rules = navskin::LayerNow() == 1 && !p.universe, LegendLayer(g.map, p.rules), p.legend = LegendStands(g.map), p.legendAt = {};
    if (!p.legend)
        return;
    float at[24][4], tall = 0;
    for (int i = 0, n = MapPanels(at, 24); i < n; ++i)
        if (at[i][0] > 0.6f * static_cast<float>(fl::ScreenWidth()) && at[i][3] - at[i][1] > tall)
            tall = at[i][3] - at[i][1], p.legendAt = {at[i][0], at[i][1], at[i][2], at[i][3]};
    p.legend = tall > 0;
}
bool CardOver(float x, float y)
{
    float at[24][4];
    for (int i = 0, n = MapPanels(at, 24); i < n; ++i)
        if (x >= at[i][0] && x < at[i][2] && y >= at[i][1] && y < at[i][3])
            return true;
    return false;
}
} // namespace

u32 MapWindow() { return navskin::Window(); }
bool OverMap() { return g.page == kMap && g.stands; }
bool OnMapCard(float x, float y) { return OverMap() && (h2ask::Asks() || CardOver(x, y)); } // (a question over the map has every click)
int MapNotches()
{
    const int n = g.mapWheel;
    return g.mapWheel = 0, n;
}
int MapPanels(float (*out)[4], int max)
{
    static h2game::Box b[32];
    const int n = std::min(max, h2game::WindowPanels(b, 32));
    for (int i = 0; i < n; ++i)
        out[i][0] = b[i].x0, out[i][1] = b[i].y0, out[i][2] = b[i].x1, out[i][3] = b[i].y1;
    return n;
}

void OpenMap()
{
    const int sort = g.map.sort; // (the order stays the player's from one opening to the next)
    g.map = MapHand(), g.map.sort = sort, g.map.m.was = ~0u;
    g_places.clear(), g_due = 0, ReadPlaces();
    wchar_t step[256] = {};
    g.map.tab = MapOpensOn(fl::PlayerBase() != 0, uiclick::FindVisible("NavMapContinueButton") != 0, !g_stops.empty() || !g_route.empty() || HostObjectiveText(step, 256));
    g_due = 0, g_basesAsked = false, g_baseSort = -1, g_wasPicked = false, g_fly = Fly(), g.mapWheel = 0, g_cardOf = CardOf(), views::mapSpot.on = false;
    Untried(g_untried, "the MAP page");
    Log("hud2 dock: the MAP page is open over the game's map");
}
MendAsk MapStepOf(const Ins& in, float dt)
{
    g.map.text = TextKept(g.map.text);
    if (in.wheel && !CardOver(g.ptrX, g.ptrY))
        g.mapWheel -= in.wheel;
    if (CardOver(g.ptrX, g.ptrY)) // (what lies under a panel says no name: the pointer is on the panel)
        ui::HideHoverHelp(3);
    MendAsk a = MapStep(g.map, g.facts, g.windows, in, dt);
    if (in.click && !in.at.part && !CardOver(g.ptrX, g.ptrY))
    {
        g.map.side = kMapCanvas, g.map.info = false, g_pickX = g.ptrX, g_pickY = g.ptrY;
        // (in Sirius the game opens no popup beside the systems and leaves the last one standing: 0x49ED39)
        if (g.facts.map.universe && !navview::ClickHits(MapWindow(), g.ptrX, g.ptrY))
            navview::HidePopup(MapWindow());
    }
    // (a double click on a thing opened the game's own card of it, which nothing draws and the map is dead under: the page's INFO in its place,
    // of the point clicked: the click's own place, the hand may have left it since)
    static int click[2] = {-1, -1};
    if (in.click)
        click[0] = static_cast<int>(g.ptrX), click[1] = static_cast<int>(g.ptrY);
    if (navskin::CloseCard())
    {
        const int hand[2] = {fl::MouseX(), fl::MouseY()};
        const bool moved = click[0] >= 0 && exe::MouseX.ok() && exe::MouseY.ok();
        if (moved)
            Mem<int>(exe::MouseX) = click[0], Mem<int>(exe::MouseY) = click[1];
        if (uiclick::MapClick(MapWindow()))
            g.map.info = true, g.map.text = 0;
        if (moved)
            Mem<int>(exe::MouseX) = hand[0], Mem<int>(exe::MouseY) = hand[1], click[0] = -1;
    }
    if (a.close && !PictureFirst(nntabs::kCmdMap)) // (its last picture first; then the same command, which closes it: Update)
        nnwin::Close();
    a.close = false;
    FlyStep(dt);
    const u32 root = MapWindow();
    const MapPage& p = g.facts.map;
    const int at = a.go >= 0 ? a.go : a.look;
    if (at >= 0 && p.tab == kMapPlaces && at < static_cast<int>(g_places.size()))
    {
        const navdests::Dest& d = g_places[static_cast<size_t>(at)];
        FlyTo(d.system, d.pos[0], d.pos[2]);
        if (a.go >= 0 && p.go == kWSetRoute)
            navview::PlotRoute(d.pos, d.id, d.system), g_due = 0;
    }
    else if (const ObjectiveStep* q = at >= 0 && p.tab == kMapRoute ? StepOf(static_cast<size_t>(at)) : nullptr)
    {
        if (a.go >= 0 || navview::ShownSystemId(root) == q->navSystem)
            FlyTo(q->navSystem, q->nav[0], q->nav[2]);
    }
    else if (at >= 0 && p.tab == kMapRoute && RouteAt(at) >= 0)
    {
        const space::Waypoint& q = g_route[static_cast<size_t>(RouteAt(at))];
        if (a.go >= 0 || navview::ShownSystemId(root) == q.system)
            FlyTo(q.system, q.pos[0], q.pos[2]);
    }
    else if (a.go >= 0 && p.tab == kMapBases && a.go < static_cast<int>(g_baseRows.size()))
    {
        const mapbases::Base& b = g_bases[static_cast<size_t>(atoi(g_baseRows[static_cast<size_t>(a.go)].id.c_str()))];
        FlyTo(b.system, b.pos[0], b.pos[2]);
    }
    if (a.layer >= 0 && a.layer < static_cast<int>(p.layers.size()) && !p.layers[static_cast<size_t>(a.layer)].head)
    {
        if (const int id = atoi(p.layers[static_cast<size_t>(a.layer)].id.c_str()); id == navskin::kLegendButton)
            LegendPress(g.map), MapLayer(); // (the page's own: the game's takes the map away for it)
        else
            navskin::ChipPress(id);
    }
    if (MarkOf m; a.mark >= 0 && Markable(p.tab, a.mark, m))
        (void)(m.stands >= 0 ? navview::RemoveWaypoint(m.stands) : navview::SetWaypoint(m.pos, m.object, m.system)), g_due = 0;
    if (a.act == "wpset")
        navview::SetWaypoint(g_mark.world, g_mark.object, g_mark.system), g_due = 0;
    else if (a.act == "wpremove")
        navview::RemoveWaypoint(g_mark.stands), g_due = 0;
    else if (a.act == "wproute" && p.docked)
        navskin::ChipPress(navskin::kBestPathButton), g_due = 0;
    else if (a.act == "wproute")
        navview::PlotRoute(g_mark.world, g_mark.object, g_mark.system), g_due = 0;
    else if (a.act == "info")
        g.map.info = true, g.map.text = 0;
    else if (a.act.rfind("native:", 0) == 0)
        navskin::ChipPress(atoi(a.act.c_str() + 7)), g_due = 0;
    return a;
}
bool MapRead(const MendAsk&)
{
    Facts& f = g.facts;
    MapPage& p = f.map;
    p.docked = fl::PlayerBase() != 0, f.server = space::Multiplayer(), p.universe = navview::ShowsSirius(MapWindow());
    ReadPlace(f, kMap);
    const Words& w = *f.words;
    ReadPlaces();
    p.stands[kMapPlaces] = !p.docked, p.stands[kMapBases] = p.stands[kMapRoute] = true;
    p.side = g.map.side, p.sort = g.map.sort, p.tab = g.map.tab, p.top = g.map.top, p.layer = g.map.layer, p.info = g.map.info;
    RowsOf(p);
    if (!p.most[p.tab])
        p.most[p.tab] = std::max(kListFewest, static_cast<int>(p.rows.size()));
    f.row = p.rows.empty() ? -1 : RowIn(g.map.m.row, static_cast<int>(p.rows.size())), f.textFirst = g.map.text;
    const bool may = space::MaySetWaypoint();
    p.go = MapGoWord(p.tab, HasPlace(p.tab, f.row), may);
    MarkOf mark;
    p.mark = !Markable(p.tab, f.row, mark) ? 0 : MarkWord(mark.stands >= 0, may, space::MayRemoveWaypoint(mark.stands));
    p.right = p.universe ? 0 : may ? kWSetWaypoint : g_route.empty() ? 0 : kWRemoveWaypoint;
    wchar_t step[256] = {};
    p.objective = !p.docked && HostObjectiveText(step, 256) ? std::wstring(step) : std::wstring();
    p.system = navskin::SystemShown(), p.title = navskin::BriefingTitle();
    Legend(p), Layers(p, w), Picked(p, w), Abort(w); // (the legend first: its box says whether it stands)
    p.refused = uiclick::FindVisible("NavMapNoBestPathText") ? text::Ids(1395) : std::wstring(); // (the game says it so for 8 s: 0x496296)
    p.briefing = !g_stops.empty() || !p.objective.empty();
    p.pad.clear();
    for (const views::MapAct& q : views::mapActs)
    {
        h2::WinAct a;
        a.id = "pad", a.word = q.word, a.key.glyph.Set(q.glyph), a.key.key.SetNone(), a.hold = q.hold, a.spare = q.spare;
        p.pad.push_back(a);
    }
    return true;
}
void MapSaid(std::string& s)
{
    const MapPage& p = g.facts.map;
    char at[300];
    sprintf_s(at, " tab=%d side=%d row=%d rows=%d sort=%d top=%.0f layer=%d view=%d game=%d fly=%d picked=%d at=%.0f,%.0f info=%d", p.tab, p.side, g.facts.row, static_cast<int>(p.rows.size()), p.sort, p.top, p.layer,
              navview::ViewOf(MapWindow()), navskin::LayerNow(), static_cast<int>(g_fly.at), p.picked, p.at.x0, p.at.y0, p.info);
    s += TitleSaid(kMap) + at + " system=[" + text::Utf8(navskin::SystemShown()) + "] objective=[" + text::Utf8(p.objective) + "] name=[" + text::Utf8(p.name) + "|" + text::Utf8(p.line.s) + "]";
    for (size_t i = 0; i < p.rows.size() && i < 6; ++i)
    {
        s += " [" + text::Utf8(p.rows[i].name.s);
        for (const h2::WinCell& c : p.rows[i].cells)
            s += "|" + text::Utf8(c.text.s);
        s += "]";
    }
    s += " layers=";
    for (const h2::WinRow& r : p.layers)
        s += "[" + text::Utf8(r.name.s) + (r.head ? ":" : r.marks ? " off" : !r.cells.empty() && r.cells[0].caret == h2::kSetOn ? " ON" : "") + "]";
    s += " acts=";
    for (const h2::Window& w : g.windows)
        for (const auto& a : w.acts)
            s += "[" + text::Utf8(a.word) + "]";
}
// The map under the panels is the game's: its clicks, its drag, its names under the pointer; only a panel keeps a click from it
void MapHot(int, int)
{
    float at[24][4];
    for (int i = 0, n = MapPanels(at, 24); i < n; ++i)
        skinchip::Hot({at[i][0], at[i][1], at[i][2], at[i][3]}, Nothing, 0);
}
// A press that closes the map is the game's or the controller's, and the window goes in it. It waits for the map's last picture, then goes on as the
// map's command, which closes it: Update. A briefing's stay the game's whole, a question over the map has them first. False: it goes on as it is
bool MapPictured() { return g.page == kMap && g.stands && !g.facts.fault && g.facts.map.title.empty() && !h2ask::Asks() && PictureFirst(nntabs::kCmdMap); }
// The pad on this page: on the map itself the controller's own (padmap.cpp: the cursor, the zoom, the waypoints), the page takes only what goes
// into a panel (and A where the cursor stands on one: its click); with the hand in a panel its walk, A, X, Y and B, and the stick pushed goes back
// onto the map
unsigned MapPad(unsigned pressed, unsigned held)
{
    constexpr unsigned kSides = XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT, kWalk = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN;
    if ((held & views::kPagePadStick) && !g.map.info)
        g.map.side = kMapCanvas;
    const bool canvas = g.map.side == kMapCanvas;
    // (X kept: no waypoint under a panel; Y sorts the bases' list and is taken only there: elsewhere in space it stays the route's, padmap.cpp)
    const unsigned sorts = g.map.tab == kMapBases && g.map.side == kMapList ? XINPUT_GAMEPAD_Y : 0u;
    const unsigned kHand = kSides | kWalk | XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X | sorts;
    const unsigned take = g.map.info ? kHand | views::kPagePadRsUp | views::kPagePadRsDown : canvas ? kSides | kWalk : kHand;
    h2game::g_padCursor = (held & views::kPagePadCursor) && canvas && !g.map.info;
    g.padPressed |= pressed & take, g.padHeld = held & take;
    // (B on the map, and View wherever the hand is, close it: held for its last picture as its keys are, Key)
    const unsigned closes = pressed & ~take & static_cast<unsigned>(XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_BACK);
    return take | (closes && MapPictured() ? closes : 0u) | views::kPagePadCursor | (h2game::g_padCursor && CardOver(static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY())) ? views::kPagePadPanel : 0u);
}
} // namespace h2dock
