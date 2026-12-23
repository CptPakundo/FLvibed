// The base's own pages described from the facts (h2_dockfill.h): the bar's people, the repair page, the JOB BOARD and the NEWS.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_shared.h"
#include "game/systemname.h"

namespace h2dock
{
// (each card of a person in the look of his faction - the maintainer, 19 Dec 2026, OW 2269: "if each character's card was using that
// character's faction's design")
inline std::string HouseSaid(const std::string& house) { return house.empty() ? std::string(h2::kHouseBase) : house; }
// The bar: its people in a boxed list at the screen's left, the row in hand `f.row`; the name card over the one the
// game's own hover is on (its words the game's own card's: faction, role, name; the standing a word beside its tone), by its pick box
// (Window::by); the prompts. The room stays the game's, undimmed: the mouse hovers and talks there as ever
inline void DescribeBar(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    // (a room with no one to talk to - the cityscape, a launch pad: the player's own alone - shows no people's cards, nor a card over a head)
    const bool talk = std::any_of(f.people.begin(), f.people.end(), [](const Person& p) { return !p.player; });
    h2::Window people;
    // (small cards side by side along the foot, in the order the people stand across the room, the room undimmed over them; the room's
    // name is the place card's)
    people.id = "people", people.frame = h2::kFramePanes, people.ay = 1, people.under = "place";
    h2::WinList l;
    l.id = "people", l.empty = w[kWNoOne], l.focus = f.people.empty() ? -1 : f.row;
    for (const Person& p : f.people)
    {
        h2::WinRow r;
        r.id = p.id, r.name.s = p.name.empty() ? p.role : p.name, r.house = HouseSaid(p.house);
        if (p.player)
            r.sub = {w[kWYou], h2::kToneQuiet};
        else
        {
            r.sub = {p.faction + (p.role.empty() || p.name.empty() ? L"" : (p.faction.empty() ? L"" : std::wstring(dockdetail::kDot)) + p.role), h2::kToneQuiet};
            // (what a talk brings, in the game's word and by its own picture, on every person's card - the maintainer, 19 Dec 2026: "letting
            // the player know they have something to offer (even the type of the thing on offer)" - then how he stands; either may be empty)
            r.pic = p.icon;
            r.cells = {h2::WinCell{h2::kCellWord, {p.offer, h2::kToneWord}}, h2::WinCell{h2::kCellWord, {StandingWord(w, p.attitude), StandingTone(p.attitude)}}};
        }
        l.rows.push_back(r);
    }
    people.lists = {l};
    PanesOf(f, kBar, people);
    if (talk)
        out.push_back(people);
    PlaceAndTabs(f, out);
    if (f.act >= 0 && f.act < static_cast<int>(f.rooms.size()) && out.back().id == "tabs") // (the hand is up there: lit, and A's)
        out.back().tabs[static_cast<size_t>(f.act)].held = true;
    // (a small card over the head of the one highlighted - the row in hand, which the mouse's hover in the room moves too (h2_dockhand.h
    // BarFollow) - the maintainer, 18 Dec 2026: "whenever a person is highlighted ... they also get their own small card to hover on top
    // of their head": its name and standing in words; the rest is its row's. Placed from its pick box by the one rule of a window by a
    // point (h2_winplace.cpp ByPoint): over the head, else beside, on the screen and clear of every panel)
    if (talk && f.row >= 0 && f.row < static_cast<int>(f.people.size()))
        if (const Person& p = f.people[static_cast<size_t>(f.row)]; !p.box.Empty())
        {
            h2::Window card;
            card.id = "card", card.frame = h2::kFrameWindow, card.by = p.box, card.house = HouseSaid(p.house);
            card.title.s = p.name.empty() ? p.role : p.name;
            card.note = p.player ? h2::WinText{w[kWYou], h2::kToneQuiet} : h2::WinText{StandingWord(w, p.attitude), StandingTone(p.attitude)};
            if (!p.offer.empty()) // (what a talk brings: the game says it only by its cursor)
                card.facts.push_back({L"", {p.offer, h2::kToneWord}, {}});
            out.push_back(card);
        }
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    if (talk && f.people.size() > 1)
        lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInTheirs], false}); // (right: the cards stand side by side)
    const std::vector<int> more = RoomMore(f);
    if (f.act >= 0 && f.act < static_cast<int>(f.rooms.size()))
        lane.acts.push_back({"act", f.rooms[static_cast<size_t>(f.act)].word, f.keys[kInTrade], false});
    else if (talk && f.row >= 0 && f.row < static_cast<int>(f.people.size()) && !f.people[static_cast<size_t>(f.row)].player)
        lane.acts.push_back({"talk", w[kWTalk], f.keys[kInTrade], false});
    for (const RoomAct& act : RoomActs(f)) // (every action of the room, in the game's own word: h2_dockfacts.h)
        if (act.in != kInputs)
            lane.acts.push_back({f.rooms[static_cast<size_t>(act.tab)].id, f.rooms[static_cast<size_t>(act.tab)].word, f.keys[act.in], false});
    if (!more.empty() && f.act < 0 && f.keys[kInUp].glyph.Has()) // (the pad's: the mouse has their tabs)
        lane.acts.push_back({"more", w[kWRoomMore], f.keys[kInUp], false});
    lane.acts.push_back(ShouldersAct(f, "room", w[kWChangeRoom]));
    ViewAct(f, lane);
    out.push_back(lane);
}
// The repair page: the game's window's rows in a boxed list at the screen's left - each its name, how
// sound it is, its price, and in words whether it is ticked (no cue on colour alone) - the total and the credits after; REPAIR asks
// once (the dealers' pop-up: what is repaired, the credits before > after), as the checkout does (OW 2146)
inline void DescribeRepair(const Facts& f, std::vector<h2::Window>& out)
{
    using namespace dockdetail;
    const Words& w = *f.words;
    const long long total = MendTotal(f);
    h2::Window page;
    // (a pane of its own under the place card; its title the list's head, the total and REPAIR its cart line, the
    // credits after under it - the dealers' cart line, its REPAIR a button as their CHECKOUT)
    page.id = "repair", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place"; // (a card of words: the room dimmed as under every such page)
    const bool can = MayRepair(f);
    h2::WinList l;
    l.id = "mends", l.title.s = TitleOf(w, kRepair, f.room), l.note = {std::to_wstring(f.mends.size()), h2::kToneQuiet};
    l.empty = w[kWNothingToRepair], l.focus = f.mends.empty() ? -1 : f.row, l.pics = true;
    l.cart = {w[kWTotal] + L" " + hud2notice::Money(total), can ? h2::kToneWord : h2::kToneQuiet};
    l.cartAct = {"repair", w[kWRepair], f.keys[kInGo], false};
    // (the game's REPAIR does nothing short of the credits, and the page sends none while one waits for the server's answer (f.sending):
    // its word quiet then and no button, as an empty cart's CHECKOUT - h2_winparts.cpp CartButton -, and the foot says why)
    const bool short_ = total > 0 && total > f.ship.credits;
    l.foot = f.sending ? h2::WinText{w[kWWaiting], h2::kToneFair} : short_ ? h2::WinText{w[kWNoCredits], h2::kToneBad} : h2::WinText{w[kWCredits], h2::kToneQuiet};
    l.footNote = {f.ship.credits < 0 ? L"?" : hud2notice::Money(f.ship.credits - total), short_ ? h2::kToneBad : h2::kToneWord};
    for (const MendRow& m : f.mends)
    {
        h2::WinRow r;
        r.id = m.id, r.pic = m.pic, r.name.s = m.name;
        r.sub = {m.ticked ? w[kWRepair] : w[kWLeftAsIs], m.ticked ? h2::kToneWord : h2::kToneQuiet};
        r.cells = h2::WordCells(m.ticked ? Signed(-m.cost) : WinText{hud2notice::Money(m.cost), h2::kToneQuiet});
        r.cells.insert(r.cells.begin(), HealthCell(m.health));
        l.rows.push_back(r);
    }
    page.lists = {l}, page.cards = {f.card}, page.cards[0].first = std::max(0, f.textFirst);
    PanesOf(f, kRepair, page);
    out.push_back(page);
    PlaceAndTabs(f, out);
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    if (f.pop == kPopNone)
    {
        if (!f.mends.empty())
        {
            // (what the press does: the row in hand selected or not; all selected or not - the hand's own rule, h2_dockhand.h)
            const bool on = f.row >= 0 && f.row < static_cast<int>(f.mends.size()) && f.mends[static_cast<size_t>(f.row)].ticked;
            const bool every = std::all_of(f.mends.begin(), f.mends.end(), [](const MendRow& m) { return m.ticked; });
            if (f.mends.size() > 1)
                lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInDown], false});
            lane.acts.push_back({"tick", w[on ? kWDeselect : kWTick], f.keys[kInTrade], false});
            lane.acts.push_back({"all", w[every ? kWDeselectAll : kWAll], f.keys[kInTake], false});
        }
        if (can)
            lane.acts.push_back({"repair", w[kWRepair], f.keys[kInGo], false});
        ScrollAct(f, lane);
        ViewAct(f, lane);
        lane.acts.push_back({"close", w[kWClose], f.keys[kInClose], false});
    }
    out.push_back(lane);
    if (f.pop == kPopNone)
        return;
    h2::Window p;
    p.id = "pop", p.top = true, p.frame = h2::kFrameWindow, p.ax = p.ay = 0.5f;
    int ticked = 0;
    for (const MendRow& m : f.mends)
        ticked += m.ticked ? 1 : 0;
    p.title.s = w[kWRepair] + L" " + std::to_wstring(ticked) + L"?";
    h2::WinList what;
    what.id = "repaired", what.title.s = w[kWRepair], what.focus = -1, what.note = Signed(-total);
    for (const MendRow& m : f.mends)
        if (m.ticked)
        {
            h2::WinRow r;
            r.id = m.id, r.pic = m.pic, r.name.s = m.name, r.sub = {HealthWord(m.health), h2::kToneQuiet}, r.cells = h2::WordCells(Signed(-m.cost));
            what.rows.push_back(r);
        }
    p.panes.push_back({h2::kPaneList, 0}), p.lists.push_back(what);
    PopCredits(p, f, f.ship.credits - total, -total);
    PopVerbs(p, f, false);
    out.push_back(p);
}
// The JOB BOARD and the NEWS, one description for both: the rows in the window's order, each its icon (the
// game's by type / category), its title and, on the board, its destination and reward as the window words them; the row in
// hand's card beside them: its picture (the texture the window swaps onto its screen; a name the library lacks: the material's
// white area, as the game's), its title, its words whole (scrolled). The board's ACCEPT; its refusal said in the window's words
// (MISSION REJECTED and the server's reason), WAITING while the answer is awaited
// an offer's term that is its reward: the same figure as its row's ("2,050" of "$ 2,050"; a "2" is not)
inline bool IsReward(const Notice& n, const std::wstring& value)
{
    auto digits = [](const std::wstring& s) {
        std::wstring d;
        for (const wchar_t c : s)
            if (c >= L'0' && c <= L'9')
                d += c;
        return d;
    };
    const std::wstring d = digits(value);
    return !d.empty() && d == digits(n.reward);
}
inline void DescribeNotices(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    const bool jobs = f.page == kJobBoard;
    h2::Window page;
    page.id = "notices", page.shows = jobs ? "jobs" : "news", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    h2::WinList l;
    l.id = "rows", l.title.s = w[jobs ? kWOffer : kWStory], l.note = {std::to_wstring(f.notices.size()), h2::kToneQuiet};
    l.empty = f.noticeEmpty, l.focus = f.notices.empty() ? -1 : f.row, l.pics = true;
    if (f.filters.size() > 1) // (the two lie side by side, each with its count: their tabs are the list's head)
        l.title.s.clear(), l.note.s.clear(), l.tabs = f.filters, l.prev = f.keys[kInFilterBack], l.next = f.keys[kInFilter]; // (LB / RB switch them: NoticesHand's beside, OW 2456)
    for (const Notice& n : f.notices)
    {
        h2::WinRow r;
        r.id = n.id, r.pic = n.icon, r.name.s = FirstLine(n.title);
        if (jobs)
        {
            // (what is asked and how hard it is, in words, first; who asks and where under it, the card's head says who again. An offer
            // of a kind the game has no word for, or with no terms of its own, is named by who asks)
            std::wstring kind = str::Upper(n.word);
            for (const auto& [label, value] : n.terms)
                if (!IsReward(n, value))
                    kind += (kind.empty() ? L"" : dockdetail::kDot) + label + L" " + value;
            const std::wstring who = kind.empty() ? std::wstring() : r.name.s, where = systemname::Short(FirstLine(n.dest)); // (room for it beside most givers and the reward)
            if (!kind.empty())
                r.name.s = kind;
            r.sub = {who + (who.empty() || where.empty() ? L"" : dockdetail::kDot) + where, h2::kToneQuiet}, r.cells = h2::WordCells({n.reward, h2::kToneMoney});
        }
        l.rows.push_back(r);
    }
    h2::WinCard card;
    const bool taken = f.row >= 0 && f.row < static_cast<int>(f.notices.size());
    if (jobs && taken) // (ACCEPT is the card's button plate,
        // A its key; WAITING in its place while the answer is awaited; on a refusal's card too: the same offer may be asked again)
        card.verb = {w[f.sending ? kWSending : kWAccept], f.sending ? h2::kToneQuiet : h2::kToneWord}, card.verbKey = f.keys[kInTrade];
    if (f.refused) // (what became of it and why, over the offer it was asked of: its own words and terms stand under that, the same offer
                   // may be asked again. Its picture gives them its room)
        card.name = {w[f.notSent ? kWNotSent : kWRejected], h2::kToneBad}, card.paras = h2::PlainParas(f.refusal);
    if (taken)
    {
        const Notice& n = f.notices[static_cast<size_t>(f.row)];
        if (!f.refused)
            card.pic = n.pic, card.name = {FirstLine(n.title), h2::kToneWord};
        if (jobs)
            card.kind = {n.terms.empty() ? n.reward : std::wstring(), h2::kToneMoney};
        if (f.refused) // (a line's air between the answer and the offer)
            card.paras.push_back(h2::WinPara{h2::WinText{L"\n" + FirstLine(n.title), h2::kToneWord}, true});
        for (const h2::WinPara& q : h2::PlainParas(n.text))
            card.paras.push_back(q);
        // (what it is, fields of their own over its foot, its words all the description's - the maintainer, 18 Dec 2026: its type, the
        // icon's word, the window's tooltip on it (a page has no hover tip); an offer's terms as the game words them)
        if (!n.word.empty())
            card.fields.push_back({w[kWType], {n.word, h2::kToneWord}});
        for (const auto& [label, value] : n.terms) // (the reward as its row says it, its "$" and its tone)
            card.fields.push_back({label, IsReward(n, value) ? h2::WinText{n.reward, h2::kToneMoney} : h2::WinText{value, h2::kToneWord}});
        card.first = std::max(0, f.textFirst);
        if (!jobs) // (its picture as a strip, open while its words are scrolled above their top or by its own press)
        {
            card.picStrip = true, card.picOpen = f.textFirst < 0;
            if (!f.keys[kInWhole].glyph.Has()) // (keys and mouse: the key that shows it whole, on the strip itself; a pad's is in the prompts)
                card.picHint = {"image", w[card.picOpen ? kWCloseImage : kWViewImage], f.keys[kInWhole], false};
        }
    }
    if (!f.lacks.empty()) // (a missing part stands empty and is said, OW 2148: never the game's window for it)
        card.paras.push_back(h2::WinPara{h2::WinText{w[kWLacks] + L" " + f.lacks, h2::kToneBad}});
    if (!jobs && !f.ticker.empty()) // (the window's ticker: one line crawling round from tickerFirst, at the story's foot - OW 2165)
    {
        const size_t at = f.tickerFirst >= 0 ? static_cast<size_t>(f.tickerFirst) % f.ticker.size() : 0;
        card.purse.push_back({f.ticker.substr(at) + f.ticker.substr(0, at), {}, {}});
    }
    page.lists = {l}, page.cards = {card};
    PanesOf(f, f.page, page);
    out.push_back(page);
    PlaceAndTabs(f, out);
    for (h2::Window& q : out)
        if (q.id == "place")
            q.note = {TitleOf(w, f.page, f.room), h2::kToneWord};
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    if (f.notices.size() > 1)
        lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInDown], false});
    if (f.filters.size() > 1)
        lane.acts.push_back(ShouldersAct(f, "beside", w[jobs ? kWTitleNews : kWTitleJobs]));
    // (the story's picture whole, and the way back: on a pad the right stick, pressed - or pushed up past the words' first line. While it is
    // open the stick down shuts it, so the words' own prompt waits: never two meanings on one symbol)
    const bool padPic = !jobs && f.picOpens && f.keys[kInWhole].glyph.Has(), open = padPic && f.textFirst < 0;
    if (!open)
        ScrollAct(f, lane);
    if (padPic && !f.picPointed)
        lane.acts.push_back({"image", w[open ? kWCloseImage : kWViewImage], f.keys[kInWhole], false});
    ViewAct(f, lane);
    lane.acts.push_back({"close", w[kWClose], f.keys[kInClose], false});
    out.push_back(lane);
}
} // namespace h2dock
