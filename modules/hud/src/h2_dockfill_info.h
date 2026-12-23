// The INFO page described from the facts (h2_dockfill.h), in the Neural Net window's place: its lists side by side, all in sight at once.
// In space who flies in this system, the places found and the ships near; docked who keeps an office here, the ships, the goods and the
// equipment the base sells. Beside them the game's own words: docked the base's card, in space the zone's or the target's. Nothing on it
// acts on the game: it reads.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_nn.h"
#include "game/screens/nnhelp_rules.h" // (a game text's paragraphs)

namespace h2dock
{
// THE GAME'S WORDS AS A CARD'S: a line without the blanks round it
inline std::wstring Bare(const std::wstring& s)
{
    const size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
    return a == std::wstring::npos ? std::wstring() : s.substr(a, b - a + 1);
}
static_assert(h2::kStyleBold == inforules::kBold && h2::kStyleItalic == inforules::kItalic && h2::kStyleUnder == inforules::kUnderline, "a piece's style is the game's text's");
// a run's look as the game's text has it: its style, and its own colour where it sets one (a warning's red), as light as a name on the glass
// (h2_model.h NameFloor: in its own hue)
inline h2::WinPiece LookOf(const inforules::Run& r)
{
    const u32 c = inforules::CardColour(r.attrs);
    return {0, c ? static_cast<int>(h2::NameFloor(c)) : 0, static_cast<int>(r.attrs & (inforules::kBold | inforules::kItalic | inforules::kUnderline))};
}
// the look of a line's runs put into the paragraph it stands in: the line's first letter is the paragraph's letter `at` (under `from`, the first
// that stands, for blanks taken off), it ends before `end`; what comes after it is plain again
inline void LooksInto(h2::WinPara& to, const inforules::Para& p, int at, int from, int end)
{
    const auto put = [&](int where, h2::WinPiece q) {
        if (!q.Like(to.pieces.empty() ? h2::WinPiece() : to.pieces.back()))
            q.at = where, to.pieces.push_back(q);
    };
    for (const inforules::Run& r : p.runs)
    {
        const int next = at + static_cast<int>(r.text.size());
        if (next > from && at < end && !r.text.empty())
            put(std::max(from, at), LookOf(r));
        at = next;
    }
    put(end, {});
}
// a card's plain words (its own line breaks and blank lines) in the looks the game's text gives them, `rich`: where the two do not say the same,
// letter for letter up to what was cut off the words' start, they stay plain
inline std::vector<h2::WinPara> Whole(const std::wstring& s, const std::vector<inforules::Para>& rich)
{
    std::vector<h2::WinPara> out = h2::PlainParas(s);
    std::wstring all = inforules::PlainText(rich);
    all.resize(all.find_last_not_of(L" \n") + 1);
    if (out.empty() || all.size() < s.size() || all.compare(all.size() - s.size(), s.size(), s) != 0)
        return out;
    const int end = static_cast<int>(s.size());
    int at = end - static_cast<int>(all.size());
    for (const inforules::Para& p : rich)
    {
        const int size = static_cast<int>(p.Text().size());
        if (at < end && at + size > 0)
            LooksInto(out[0], p, at, std::max(0, at), std::min(end, at + size));
        at += size + 1;
    }
    return out;
}
// `p` added to the words: its lines go on under one another, a blank one starts a paragraph
inline void Add(std::vector<h2::WinPara>& out, const inforules::Para& p, bool& gap)
{
    const std::wstring all = p.Text(), s = Bare(all);
    if (s.empty())
        return void(gap = true);
    if (out.empty() || gap)
        out.push_back(h2::WinPara{h2::WinText{s, h2::kToneWord}});
    else
        out.back().text.s += L"\n" + s;
    // (its runs' looks - a ship's name slanted, a warning red and bold -, counted in the paragraph they stand in)
    h2::WinPara& to = out.back();
    const int from = static_cast<int>(to.text.s.size() - s.size()), end = static_cast<int>(to.text.s.size());
    LooksInto(to, p, from - static_cast<int>(all.find_first_not_of(L" \t\r\n")), from, end);
    gap = false;
}
// A list of the page: its head, what it says with no row, its table's heads, each as wide as its longest word (none: two-line rows)
struct InfoListSpec
{
    const char* id;
    Word title, empty;
    struct
    {
        Word word;
        float chars;
    } cols[4];
};
// The lists of a page of several (Facts::info) that stand, as `specs` names them, and the table's order where one has one; the others
// stay empty. How many have something to walk
template <size_t N> int ListsInto(const Facts& f, const InfoListSpec (&specs)[N], h2::Window& page)
{
    const Words& w = *f.words;
    const InfoPage& info = f.info;
    int walks = 0;
    for (int i = 0; i < kInfoLists; ++i)
    {
        const InfoList& from = info.lists[i];
        h2::WinList l;
        if (from.stands && i < static_cast<int>(N))
        {
            const InfoListSpec& spec = specs[i];
            l.id = spec.id, l.title.s = w[spec.title], l.note = {std::to_wstring(from.rows.size()), h2::kToneQuiet}, l.empty = w[spec.empty];
            for (const auto& c : spec.cols)
                if (c.chars > 0)
                    l.cols.push_back({std::to_string(l.cols.size()), w[c.word], c.chars});
            l.rows = from.rows, l.valuesUp = l.cols.empty(); // (a place's distance beside its name: what it is and all its services stand whole under it)
            const bool hand = i == info.hand && !from.rows.empty();
            l.focus = hand ? f.row : -1, l.scroll = hand ? -1.0f : static_cast<float>(from.top);
            walks += from.rows.empty() ? 0 : 1;
        }
        page.lists.push_back(l);
    }
    return walks;
}
// (its panes: those of the lists that stand, each as high as the most rows it was counted to have)
inline void ListsPanes(const InfoPage& info, h2::Window& page)
{
    std::vector<h2::WinPane> stand;
    for (h2::WinPane q : page.panes)
        if (q.kind != kPaneList)
            stand.push_back(q);
        else if (info.lists[q.at].stands)
            q.lines = std::max(1, info.lists[q.at].most), stand.push_back(q);
    page.panes = stand;
}
// (by InfoAt: in space, docked)
inline constexpr InfoListSpec kInfoSpecs[2][kInfoLists] = {
    {{"factions", kWFactions, kWNobody, {{kWFaction, 30}, {kWStanding, 11}, {kWShare, 5}}},
     {"places", kWLocations, kWNoLocations, {}},
     {"near", kWShipsNear, kWNoShips, {{kWShip, 32}, {kWFaction, 14}, {kWDistance, 8}}},
     {}},
    {{"factions", kWFactions, kWNobody, {{kWFaction, 30}, {kWStanding, 11}, {kWShare, 5}}},
     {"ships", kWShips, kWNoSale, {{kWShip, 28}}},
     {"market", kWMarket, kWNoSale, {{kWCommodity, 24}, {kWSells, 8}, {kWBuys, 8}}},
     {"equipment", kWEquipment, kWNoSale, {{kWItem, 28}}}}};
inline void DescribeInfo(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    const InfoPage& info = f.info;
    h2::Window page;
    page.id = "info", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    const int walks = ListsInto(f, kInfoSpecs[info.docked], page);
    if (info.words)
        page.cards = {info.card}, page.cards[0].first = f.textFirst;
    if (info.docked)
        PanesFrom(kInfoDockPanes, sizeof kInfoDockPanes / sizeof kInfoDockPanes[0], page);
    else
        PanesOf(f, kInfo, page);
    ListsPanes(info, page);
    out.push_back(page);
    NNPlace(f, out, TitleOf(w, kInfo, f.room));
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    if (f.row >= 0)
        lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInDown], false});
    if (walks > 1)
        lane.acts.push_back({"side", w[kWSwitchList], f.keys[kInTheirs], false});
    if (f.goalMap)
        lane.acts.push_back({"map", w[kWShowOnMap], f.keys[kInGo], false});
    ScrollAct(f, lane);
    WindowAct(f, lane);
    lane.acts.push_back({"close", w[kWClose], f.keys[kInClose], false});
    out.push_back(lane);
}
} // namespace h2dock
