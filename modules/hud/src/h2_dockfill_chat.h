// The CHAT page described from the facts (h2_dockfill.h), in the Neural Net window's place, on a server: the log in the game's own colours over
// the line typed in, beside them the channels and the players in a table that sorts as the game's window's. The line says whom it goes
// to: shut, the row in hand. Its table, its prompts: GROUP's (h2_dockfill_group.h).
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_group.h"

namespace h2dock
{
inline constexpr InfoListSpec kChatSpecs[] = {{"players", kWPlayers, kWNoPlayers, {{kWPlayer, 29}, {kWGroup, 4}, {kWRank, 4}, {kWSystem, 14}}}, {"line", kWTypeLine, kWTypeLine, {}}};
inline void DescribeChat(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    h2::Window page;
    page.id = "chat", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    ListsInto(f, kChatSpecs, page);
    h2::WinList &players = page.lists[kChatPlayers], &line = page.lists[kChatLine];
    PlayersTable(f, players), players.note.s = std::to_wstring(f.mp.players);
    line.title.s.clear(), line.note.s.clear(); // (its row says it all)
    page.cards = {f.info.card}, page.cards[0].first = f.textFirst;
    PanesOf(f, kChat, page);
    ListsPanes(f.info, page);
    out.push_back(page);
    NNPlace(f, out, TitleOf(w, kChat, f.room));
    if (!f.mp.typing)
        return MpLane(f, 1, out);
    if (f.mp.board)
        return;
    h2::Window lane; // (the line has the keys: the game sends it, clears it, goes from one to the next)
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    lane.acts.push_back({"to", w[kWTo], f.mp.toKey, false});
    lane.acts.push_back({"send", w[kWSend], f.keys[kInTrade], false});
    lane.acts.push_back({"cancel", w[kWCancel], f.keys[kInClose], false});
    out.push_back(lane);
}
} // namespace h2dock
