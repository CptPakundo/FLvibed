// The GROUP page described from the facts (h2_dockfill.h), in the Neural Net window's place, on a server: the player's group over what
// waits for his answer, the card of the one in hand, everyone else there in a table that sorts as the CHAT window's. What may be done with the
// one in hand stands on his card and in the prompts (MpPage::acts). What CHAT shares with it: PlayersTable, MpActs.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_info.h"

namespace h2dock
{
inline constexpr InfoListSpec kGroupSpecs[] = {{"members", kWYourGroup, kWNoGroup, {{kWPlayer, 29}, {kWRank, 4}, {kWSystem, 14}}},
                                               {"requests", kWRequests, kWNoRequests, {}},
                                               {"players", kWPlayers, kWNoPlayers, {{kWPlayer, 29}, {kWGroup, 4}, {kWRank, 4}, {kWSystem, 14}}}};
// (which column the players stand by, and which way: its head's mark)
inline void PlayersTable(const Facts& f, h2::WinList& l)
{
    if (f.mp.by >= 0 && f.mp.by < static_cast<int>(l.cols.size()))
        l.cols[static_cast<size_t>(f.mp.by)].sort = f.mp.up ? 1 : -1;
}
// the card's large word and the prompts, from what the row in hand offers
inline void MpVerb(const Facts& f, h2::WinCard& card)
{
    for (const MpAct& k : f.mp.acts)
        if (k.verb)
            card.verb = {(*f.words)[k.word], h2::kToneFocus}, card.verbKey = f.keys[k.in];
}
inline void MpLane(const Facts& f, int walks, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    if (f.row >= 0)
        lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInDown], false});
    if (walks > 1)
        lane.acts.push_back({"side", w[kWSwitchList], f.keys[kInTheirs], false});
    for (const MpAct& k : f.mp.acts)
        lane.acts.push_back({k.id, w[k.word], f.keys[k.in], false});
    lane.acts.push_back({"sort", w[kWSort], f.keys[kInMore], false, true});
    ScrollAct(f, lane);
    WindowAct(f, lane);
    lane.acts.push_back({"close", w[kWClose], f.keys[kInClose], false});
    out.push_back(lane);
}
inline void DescribeGroup(const Facts& f, std::vector<h2::Window>& out)
{
    h2::Window page;
    page.id = "group", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    const int walks = ListsInto(f, kGroupSpecs, page);
    PlayersTable(f, page.lists[kGroupPlayers]);
    page.cards = {f.info.card}, page.cards[0].first = f.textFirst;
    MpVerb(f, page.cards[0]);
    PanesOf(f, kGroup, page);
    ListsPanes(f.info, page);
    out.push_back(page);
    NNPlace(f, out, TitleOf(*f.words, kGroup, f.room));
    MpLane(f, walks, out);
}
} // namespace h2dock
