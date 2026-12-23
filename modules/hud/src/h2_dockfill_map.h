// The MAP's page described from the facts (h2_dockfill.h): panels over the game's own map, which stands behind them undimmed. At the left edge
// the step of the mission and one list - the places near, every known base, the route -; at the right edge the map's layers; what is selected on
// the map on a small panel beside it.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_nn.h"

namespace h2dock
{
inline const char* const kMapTabIds[kMapTabs] = {"places", "bases", "route"};
inline Word MapTabWord(const MapPage& m, int tab) { return tab == kMapPlaces ? kWLocations : tab == kMapBases ? kWKnownBases : m.briefing ? kWObjectives : kWRoute; }
inline Word MapEmpty(const MapPage& m)
{
    return m.tab == kMapPlaces ? kWNoLocations : m.tab == kMapRoute ? kWNoRoute : m.read ? kWNoBases : kWBasesUnread;
}
// What a press does to the order of the known bases now: the next of the three
inline Word MapSortWord(int sort) { return sort == kMapByName ? kWSortByFaction : sort == kMapByFaction ? kWSortBySystem : kWSortByName; }
// A column of the known bases' table as wide as its longest word asks (the sizing rule's 3: a letter's room over the mean for one of wide
// letters), its head and arrow at least, `most` at most: cell `cell` of the rows, under 0 their names
inline float MapColChars(const std::vector<h2::WinRow>& rows, int cell, const std::wstring& head, float most)
{
    size_t n = 0;
    for (const h2::WinRow& r : rows)
        n = std::max(n, cell < 0 ? r.name.s.size() : cell < static_cast<int>(r.cells.size()) ? r.cells[static_cast<size_t>(cell)].text.s.size() : 0);
    return std::min(most, std::max(ceilf(1.15f * static_cast<float>(n)) + 1, static_cast<float>(head.size()) + 3));
}
inline void DescribeMap(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    const MapPage& m = f.map;
    const bool pad = f.keys[kInTrade].glyph.Has();
    auto none = [] {
        h2::Binding b;
        b.glyph.SetNone(), b.key.SetNone();
        return b;
    };
    h2::Window page;
    page.id = "map", page.frame = h2::kFramePanes, page.ax = 0, page.ay = 0, page.under = "place";
    h2::WinList l;
    l.id = kMapTabIds[m.tab], l.rows = m.rows, l.empty = w[MapEmpty(m)];
    for (int t = 0; t < kMapTabs; ++t)
        if (m.stands[t])
            l.tabs.push_back({std::to_string(t), w[MapTabWord(m, t)], t == m.tab});
    if (m.tab == kMapBases)
    {
        const int by[4] = {m.sort == kMapByName, m.sort == kMapByFaction, 0, m.sort == kMapBySystem};
        l.cols = {{"0", w[kWBase], MapColChars(m.rows, -1, w[kWBase], 30), by[0]}, {"1", w[kWFaction], MapColChars(m.rows, 0, w[kWFaction], 16), by[1]},
                  {"2", w[kWStanding], 10, by[2]}, {"3", w[kWSystem], MapColChars(m.rows, 2, w[kWSystem], 13), by[3]}};
    }
    else
        l.valuesUp = true;
    float chars = 3; // (between its columns; a list without: as wide as ever)
    for (const h2::WinCol& c : l.cols)
        chars += c.chars;
    l.focus = m.side == kMapList && !m.rows.empty() ? f.row : -1, l.scroll = m.side == kMapList && m.top < 0 ? -1.0f : std::max(0.0f, m.top);
    page.lists = {l};
    h2::WinCard step;
    if (!m.objective.empty())
        step.paras = {{{w[kWObjective], h2::kToneQuiet}, true}, {{m.objective, h2::kToneWord}, false}}, page.cards = {step};
    page.acts = m.mission;
    if (!pad || m.side == kMapCanvas) // (its CONTINUE is what the closing key does, and says so as the foot does; with the pad in a panel that key leaves the panel)
        for (h2::WinAct& a : page.acts)
            if (a.id == m.onward)
                a.key = f.keys[kInClose];
    PanesOf(f, kMap, page);
    for (h2::WinPane& q : page.panes)
    {
        q.chars = std::max(chars, kMapChars);
        if (q.kind == kPaneList)
            q.lines = std::max(1, m.most[m.tab]);
        else if (q.kind == kPaneCard) // (its words whole: the list gives way for them)
            q.lines = q.fewest = static_cast<float>(m.objective.size()) > kMapObjective ? 3 : 2;
    }
    out.push_back(page);

    h2::Window right;
    right.id = "layers", right.frame = h2::kFramePanes, right.ax = 1, right.ay = 0, right.under = "tabs";
    if (m.info) // (the words of what is selected, in the layers' place while they are read)
    {
        right.id = "info", right.cards = {m.card}, right.cards[0].first = f.textFirst;
        PanesFrom(kMapInfoPanes, sizeof kMapInfoPanes / sizeof kMapInfoPanes[0], right);
    }
    else
    {
        h2::WinList k;
        k.id = "layers", k.title.s = m.system.empty() ? w[kWTitleMap] : m.system,k.slim = true, k.rows = m.layers, k.focus = m.side == kMapLayers ? m.layer : -1;
        right.lists = {k};
        PanesFrom(kMapLayerPanes, sizeof kMapLayerPanes / sizeof kMapLayerPanes[0], right);
        for (h2::WinPane& q : right.panes)
            q.lines = std::max(m.layersMost, static_cast<int>(m.layers.size()));
    }
    out.push_back(right);
    NNPlace(f, out, m.title.empty() ? TitleOf(w, kMap, f.room) : m.title); // (a briefing: its own title, in the game's words)

    if (m.picked && !m.info)
    {
        h2::Window at;
        at.id = "picked", at.frame = h2::kFrameWindow, at.by = m.at, at.title = {m.name, h2::kToneWord}, at.note = m.refused.empty() ? m.line : h2::WinText{m.refused, h2::kToneBad}, at.acts = m.acts;
        for (h2::WinAct& a : at.acts) // (a click on them, each on a button's plate as no key is said: h2_window.h Plated; the pad's own presses stand in the prompts)
            a.key = none();
        out.push_back(at);
    }
    else if (!m.refused.empty() && !m.info)
    {
        h2::Window at;
        at.id = "refused", at.frame = h2::kFrameWindow, at.title = {m.refused, h2::kToneBad};
        out.push_back(at);
    }
    if (m.legend && !m.info) // (asked for, it stands: a selection's window keeps clear of it, h2_winplace.cpp ByPoint)
    {
        h2::Window at;
        at.id = "legend", at.frame = h2::kFrameWindow, at.by = m.legendAt, at.title.s = w[kWLegend];
        auto say = [&](Word word, int tone) { at.paras.push_back({{w[word], tone}, false}); };
        say(kWFriendlySpace, h2::kToneGood), say(kWNeutralSpace, h2::kToneWord), say(kWHostileSpace, h2::kToneBad);
        if (m.rules)
            say(kWSpaceColor, h2::kToneQuiet), say(kWSpaceSize, h2::kToneQuiet), say(kWSpaceMixed, h2::kToneQuiet);
        say(kWShipMark, h2::kToneQuiet), say(kWPointMark, h2::kToneQuiet);
        h2::WinPane text;
        text.kind = h2::kPaneText, at.panes = {text};
        out.push_back(at);
    }
    for (h2::Window& q : out)
        q.solid = q.frame == h2::kFrameWindow;

    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    auto act = [&](const char* id, Word word, const h2::Binding& key, bool spare = false) { lane.acts.push_back({id, w[word], key, false, spare}); };
    if (m.info)
    {
        ScrollAct(f, lane);
        act("close", kWClose, f.keys[kInClose]);
        return out.push_back(lane);
    }
    if (m.side != kMapCanvas)
    {
        act("walk", kWNavigate, f.keys[kInDown]);
        if (m.side == kMapList && m.go)
            act("go", static_cast<Word>(m.go), f.keys[kInTrade]);
        if (m.side == kMapList && m.mark)
            act("mark", static_cast<Word>(m.mark), f.keys[kInTake]);
        if (m.side == kMapLayers)
            act("tick", kWTick, f.keys[kInTrade]);
        if (m.side == kMapList && m.tab == kMapBases && m.rows.size() > 1)
            act("sort", MapSortWord(m.sort), f.keys[kInGo]);
        if (m.side == kMapList && l.tabs.size() > 1)
            act("tab", kWTab, f.keys[kInTheirs]);
        act("close", pad ? kWBack : kWClose, f.keys[kInClose]); // (B leaves the panel; Escape is the game's: it closes the map)
        return out.push_back(lane);
    }
    if (pad)
    {
        lane.acts.insert(lane.acts.end(), m.pad.begin(), m.pad.end());
        act("list", kWMapList, f.keys[kInYours]), act("layers", kWLayers, f.keys[kInTheirs]);
    }
    else
    {
        h2::Binding b = none();
        b.key.Set(w[kWLeftMouse]), act("cursor", kWTick, b);
        if (!m.universe && m.right) // (on a waypoint it takes that one away; the word stays, so no prompt beside it moves with the pointer)
            b.key.Set(w[kWRightMouse]), act("cursor", static_cast<Word>(m.right), b);
        if (!m.universe)
            b.key.Set(w[kWWheel]), act("cursor", kWZoom, b);
        act("list", kWMapList, f.keys[kInDown], true);
    }
    WindowAct(f, lane);
    act("close", kWClose, f.keys[kInClose]);
    for (const h2::WinAct& a : m.mission) // (a briefing's map: the key that closes it is its CONTINUE)
        if (a.id == m.onward)
            lane.acts.back().word = a.word;
    out.push_back(lane);
}
} // namespace h2dock
