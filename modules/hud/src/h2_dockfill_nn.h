// The Neural Net's pages described from the facts (h2_dockfill.h): STATUS and LOG, a death's LOG with its buttons too.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_shared.h"

namespace h2dock
{
// A Neural Net window's page's place card: the place's (the base, or in flight the system), the window's title in the place's head
// (panes carry no words of their own), and in flight PAUSED while it stops the world, LIVE where the world runs on under it (never a
// hidden state; OW 2247)
inline void NNPlace(const Facts& f, std::vector<h2::Window>& out, const std::wstring& title)
{
    PlaceAndTabs(f, out);
    for (h2::Window& q : out)
        if (q.id == "place")
        {
            q.note = {title, h2::kToneWord};
            if (f.paused || f.live)
                q.facts.push_back({L"", {(*f.words)[f.paused ? kWPaused : kWLive], h2::kToneFocus}, {}});
        }
}
// The STATUS page, in the Neural Net window's place: its factions in the window's order, each its standing as a
// meter with its word (no cue on colour alone); the faction in hand's card (the game's infocard) beside them; the stats as the window
// words them (its headings, the server's numbers). Nothing on it acts on the game: it reads
inline std::wstring StandingWordOf(const Words& w, int attitude) { return attitude == 1 ? w[kWFriendly] : attitude == 0 ? w[kWNeutral] : attitude == -1 ? w[kWHostile] : std::wstring(); }
inline void DescribeStatus(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    h2::Window page;
    // (each pane its own panel, as the dealers'; panes carry no words of their own, so the window's title stands in the place's
    // head, where the room's name stands on the dealers' pages)
    page.id = "status", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    h2::WinList l;
    // (its filter its tabs, which are its head once they are known; its count and order the head's right word)
    l.id = "factions", l.title.s = w[kWReputation], l.note = {std::to_wstring(f.standings.size()) + (f.answered ? L"  " + w[f.byName ? kWByName : kWByStanding] : L""), h2::kToneQuiet};
    if (f.answered && !f.filters.empty())
        l.title.s.clear(), l.tabs = f.filters;
    l.empty = w[f.answered ? kWNobody : kWWaiting], l.focus = f.standings.empty() ? -1 : f.row;
    for (const Standing& s : f.standings)
    {
        h2::WinRow r;
        r.id = s.id, r.name.s = s.name;
        const int tone = StandingTone(s.attitude, s.mild);
        const float share = std::min(1.0f, std::max(0.0f, (s.feeling + 1) / 2)); // (the game's own value, -1 to 1)
        r.cells = {h2::WinCell{h2::kCellMeter, {s.word.empty() ? StandingWordOf(w, s.attitude) : s.word, tone}, share}};
        r.cells[0].rgb = StandingMeterRgb(share); // (its colour from the value, red through white to green; its word beside it)
        r.cells[0].band = f.band; // (ticks where the faction attacks, where it is neutral, where it is a friend, as the game's page had them)
        l.rows.push_back(r);
    }
    h2::WinCard stats;
    // (the level large at the head, its heading under it, the worth and the next level next: OW 2250; none read yet: the pane's own name)
    stats.name = {w[kWStats], h2::kToneWord};
    const size_t from = f.pilot.empty() || f.pilot[0].value.s.empty() ? 0 : 1;
    if (from)
        stats.name = f.pilot[0].value, stats.kind = {f.pilot[0].label, h2::kToneQuiet};
    for (size_t i = from; i < f.pilot.size(); ++i) // (the window's gap before a group: a line with no words)
    {
        if (i < f.pilotGap.size() && f.pilotGap[i])
            stats.stats.push_back({});
        stats.stats.push_back(f.pilot[i]);
    }
    page.lists = {l}, page.cards = {f.card, stats};
    PanesOf(f, kStatus, page);
    page.panes[2].lines = kStatLines - (f.server ? 1 : 0); // (a server has no next level's line)
    out.push_back(page);
    NNPlace(f, out, TitleOf(w, kStatus, f.room));
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    if (f.standings.size() > 1)
        lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInDown], false});
    if (f.answered && f.filters.size() > 1)
    {
        size_t on = 0;
        for (size_t i = 0; i < f.filters.size(); ++i)
            on = f.filters[i].on ? i : on;
        lane.acts.push_back({"filter", w[kWShow] + L" " + f.filters[(on + 1) % f.filters.size()].word, f.keys[kInTake], false});
    }
    if (f.standings.size() > 1)
        lane.acts.push_back({"sort", w[f.byName ? kWSortByStanding : kWSortByName], f.keys[kInGo], false});
    ScrollAct(f, lane);
    WindowAct(f, lane);
    lane.acts.push_back({"close", w[kWClose], f.keys[kInClose], false});
    out.push_back(lane);
}
// The LOG page, in the Neural Net window's place: its two tabs over its entries (the window's order, newest
// first), each a row (an objective on two lines where one does not hold it, OW 2226; a journal entry's first sentences whole on three, OW
// 2348; with them the game's head word, or CURRENT where the window highlights it: said, not by colour alone), and the entry in hand's words whole on the card beside them. The
// page's name stands in the place card's head, the tab's on the lit tab: the list has no title of its own and the card none but the entry's. Nothing on it acts on the game: it reads
inline std::wstring HeadWord(const std::wstring& head) // ("OBJECTIVE:\n" -> "OBJECTIVE")
{
    std::wstring o = head;
    while (!o.empty() && (o.back() == L'\n' || o.back() == L'\r' || o.back() == L' ' || o.back() == L':'))
        o.pop_back();
    return o;
}
// an entry's head word and its words: the game's own head, else the entry's first line where it ends in ':' (a LOG entry's
// "PERSONAL ENTRY:" is in its text), else none
inline std::pair<std::wstring, std::wstring> HeadAndBody(const LogLine& e)
{
    if (!e.head.empty())
        return {HeadWord(e.head), e.text};
    const size_t nl = e.text.find(L'\n');
    std::wstring first = nl == std::wstring::npos ? std::wstring() : e.text.substr(0, nl);
    while (!first.empty() && first.back() == L'\r')
        first.pop_back();
    if (!first.empty() && first.back() == L':')
        return {HeadWord(first), e.text.substr(nl + 1)};
    return {L"", e.text};
}
// the entry in hand is the live objective's (the one the game highlights), in no force mode: the objective's facts are its card's
inline bool GoalHere(const Facts& f)
{
    return !f.logDeath && f.row >= 0 && f.row < static_cast<int>(f.log.size()) && f.log[static_cast<size_t>(f.row)].current && !f.log[static_cast<size_t>(f.row)].death;
}
// The force mode's buttons, as the window's, plates of the page (it has no CLOSE)
inline void DeathActs(const Facts& f, h2::Window& page)
{
    for (const DeathAct& d : kDeathActs)
        if (d.server == f.server)
            page.acts.push_back({d.id, (*f.words)[d.word], f.keys[d.in], false});
}
// Where the player is (the maintainer, 19 Dec 2026, OW 2309: "Add back anything missing"; the game's page listed it beside its journal):
// one card of facts under the entry's, the same on both tabs. A fact not known draws no line
inline h2::WinCard WhereCard(const Facts& f)
{
    const Words& w = *f.words;
    h2::WinCard c;
    const std::wstring system = f.hereSystem.empty() ? std::wstring() : w[kWSystem] + L" " + str::Upper(f.hereSystem);
    c.name = {f.herePlace.empty() ? f.hereSystem : f.herePlace, h2::kToneWord};
    c.kind = {f.herePlace.empty() ? (system.empty() ? std::wstring() : w[kWSystem]) : w[f.hereDocked ? kWBase : kWZone] + (system.empty() ? L"" : dockdetail::kDot + system), h2::kToneQuiet};
    if (!f.nearby.empty())
        c.stats.push_back({w[kWNearYou], {}}), c.stats.back().shownOf = L" " + w[kWOf] + L" " + std::to_wstring(std::max(f.nearCount, static_cast<int>(f.nearby.size())));
    for (const NearPlace& q : f.nearby)
        c.stats.push_back({q.name, {q.range, h2::kToneWord}}), c.stats.back().after = q.what.empty() ? q.what : dockdetail::kDot + q.what;
    // (the places first, then the objective, then the ship: a low card cuts its lines from the end, and the objective stands in the
    // page's own list and in the flight HUD, so it gives way before a place near you does; OW 2592. Neither is one of the places)
    if (!f.objective.empty())
        c.stats.push_back({w[kWObjective], {f.objective, h2::kToneWord}}), c.stats.back().wrap = kObjectiveLines, c.stats.back().apart = true;
    if (!f.shipName.empty())
        c.stats.push_back({w[kWShip], {f.shipName, h2::kToneWord}}), c.stats.back().apart = true;
    return c;
}
// (of the install's 138 entries' first sentences 119 stand whole on two lines of the list's 44 letters, 134 on three)
constexpr int kJournalLines = 3;
inline void DescribeLog(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    h2::Window page;
    page.id = "log", page.shows = f.logTab == 1 ? "mission" : "log", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    h2::WinList l;
    l.id = "entries", l.note = {std::to_wstring(f.log.size()), h2::kToneQuiet};
    l.tabs = {{"mission", w[kWTabMission], f.logTab == 1}, {"log", w[kWTabLog], f.logTab == 0}};
    l.empty = f.logEmpty, l.focus = f.log.empty() ? -1 : f.row;
    l.nameLines = f.logTab == 0 ? kJournalLines : 0; // (the journal's are sentences; an objective's is a name)
    for (size_t i = 0; i < f.log.size(); ++i)
    {
        const LogLine& e = f.log[i];
        const auto hb = HeadAndBody(e);
        h2::WinRow r;
        r.id = std::to_string(i), r.name.s = FirstLine(hb.second);
        r.sub = e.current ? h2::WinText{w[kWCurrent], h2::kToneFocus} : h2::WinText{hb.first, h2::kToneQuiet};
        l.rows.push_back(r);
    }
    h2::WinCard card;
    if (!f.log.empty() && f.row >= 0 && f.row < static_cast<int>(f.log.size()))
    {
        const LogLine& e = f.log[static_cast<size_t>(f.row)];
        const auto hb = HeadAndBody(e);
        card.name = {hb.first, h2::kToneWord};
        if (e.current)
            card.kind = {w[kWCurrent], h2::kToneFocus};
        card.paras = {h2::WinPara{h2::WinText{hb.second, e.current ? h2::kToneFocus : h2::kToneWord}}};
        card.first = f.textFirst;
        for (const auto& [label, value] : e.terms) // (an accepted job's, as its offer's card had them)
            card.fields.push_back({label, {value, h2::kToneWord}});
        if (GoalHere(f)) // (the live objective's facts on its own entry's card, and the way to it: OW 2249)
        {
            if (!f.goalPlace.empty())
                card.fields.push_back({w[kWPlace], {f.goalPlace, h2::kToneWord}});
            if (!f.goalTime.empty())
                card.fields.push_back({w[kWTimeLeft], {f.goalTime, h2::kToneWord}});
            if (f.goalMap)
                card.verb = {w[kWShowOnMap], h2::kToneWord}, card.verbKey = f.keys[kInGo];
        }
    }
    page.lists = {l}, page.cards = {card};
    if (f.logDeath)
        DeathActs(f, page);
    else
        page.cards.push_back(WhereCard(f));
    PanesOf(f, kLog, page);
    for (h2::WinPane& q : page.panes)
        if (q.by == h2::kByFacts && f.places > 0)
            q.lines = std::max(kWhereFewest, 3 + f.places);
        else if (q.by == h2::kByFacts) // (docked: the objective and the ship, no places, and none of it goes)
            q.lines = 2, q.fewest = 0;
    out.push_back(page);
    NNPlace(f, out, f.server ? w[kWTitleLogMp] : TitleOf(w, kLog, f.room));
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    lane.acts.push_back({"tab", w[kWTab], f.keys[kInTheirs], false});
    if (f.log.size() > 1)
        lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInDown], false});
    ScrollAct(f, lane);
    if (!f.logDeath)
        WindowAct(f, lane), lane.acts.push_back({"close", w[kWClose], f.keys[kInClose], false});
    out.push_back(lane);
}
} // namespace h2dock
