// What every docked page's description shares (h2_dockfill.h): sums as words, the place card and the rooms' tabs, a pop-up's end, a
// standing's word and meter, the SCROLL and SWITCH WINDOW prompts. From the facts alone (h2_dockfacts.h).
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfacts.h"
#include "hud2_notice.h" // (Money: "$50,000")
#include "str.h"
#include "ui/hud2_kit.h" // (the HUD's hostile, neutral, friendly: a standing's meter)

#include <algorithm>
#include <cmath>

namespace h2dock
{
// where every page has them on the screen (h2::Window ax, ay), told to the player by h2_where.cpp too: the rooms with the Neural Net's windows, the prompts
constexpr float kTabsAx = 1, kTabsAy = 0, kLaneAx = 1, kLaneAy = 1;
namespace dockdetail
{
using h2::WinText;
inline WinText Cash(long long v) { return v == kPriceUnknown ? WinText{L"?", h2::kToneQuiet} : v < 0 ? WinText{} : WinText{hud2notice::Money(v), h2::kToneMoney}; }
inline WinText Pending(long long v) { return v ? WinText{(v > 0 ? L"+" : L"") + hud2notice::Money(v), h2::kToneMoney} : WinText{}; }
// the widest a press changes the credits by, whichever row is in hand: the dearest good's, its figures as wide as any
inline std::wstring WidestPending(const Facts& f)
{
    std::wstring most;
    for (int side = 0; side < 2; ++side)
        for (const Good& g : f.goods[side])
            if (const std::wstring s = g.price > 0 ? Pending(side == kYours ? g.price : -g.price).s : std::wstring(); s.size() > most.size())
                most = s;
    if (const std::wstring s = Pending(f.plan.net).s; s.size() > most.size()) // (the basket's sum)
        most = s;
    for (wchar_t& c : most)
        c = c >= L'0' && c <= L'9' ? L'0' : c == L'-' ? L'+' : c; // (the wider sign: the panel stands still from side to side)
    return most;
}
inline std::wstring N(int n) { return n < 0 ? L"?" : std::to_wstring(n); }
// the hold's room the cart takes, or gives back: the place card's "+2", the pop-up's, the trader's ROOM LEFT
inline int CartRoom(const Facts& f, const Plan& p) { return f.used >= 0 ? static_cast<int>(std::lround(p.used - f.ship.used)) : 0; }
// what is left of the hold with the cart in it, of how much; "" not read. (Weighed here: the card is read before the cart's own plan is made)
inline std::wstring RoomLeft(const Facts& f)
{
    if (f.used < 0 || f.cap < 0 || !f.words)
        return {};
    return std::to_wstring(std::max(0, f.cap - f.used - CartRoom(f, Weigh(f.items, f.ship, f.basket)))) + L" " + (*f.words)[kWOf] + L" " + std::to_wstring(f.cap);
}
inline std::wstring Room(const Facts& f) { return N(f.used) + L" / " + N(f.cap); }
constexpr wchar_t kDot[] = {L' ', static_cast<wchar_t>(0xB7), L' ', 0}; // " . " with the middle dot (U+00B7)
inline WinText Signed(long long v) { return v ? WinText{(v > 0 ? L"+" : L"") + hud2notice::Money(v), v > 0 ? h2::kToneGood : h2::kToneMoney} : WinText{}; }
// every page's ask-once pop-up (OW 2146) ends alike: what the player has after - the credits, beside them the change and the
// credits before - and its verbs: CONFIRM (A), LEAVE WITHOUT (X, leaving with picks), CANCEL (B)
inline void PopCredits(h2::Window& p, const Facts& f, long long after, long long net)
{
    const Words& w = *f.words;
    p.facts.push_back({w[kWYouHaveAfter], {}, {}, L""});
    p.facts.push_back({w[kWCredits], {hud2notice::Money(after), h2::kToneWord}, Signed(net), L"", L"", f.ship.credits < 0 ? L"" : hud2notice::Money(f.ship.credits)});
}
inline void PopVerbs(h2::Window& p, const Facts& f, bool leave)
{
    const Words& w = *f.words;
    p.acts.push_back({"confirm", w[kWConfirm], f.keys[kInTrade], false});
    if (leave)
        p.acts.push_back({"leave", w[kWLeaveWithout], f.keys[kInTake], false});
    p.acts.push_back({"cancel", w[kWCancel], f.keys[kInClose], false});
}
} // namespace dockdetail

// The page's windows: the page, the place card, the tabs, the prompts
// every docked page's fixed panels (the kit's page host, G): the place card (the base, the room; the credits and the hold, each with what
// the page's cart does to them) at the top left, the base's rooms and the Neural Net's windows at the top right
inline void PlaceAndTabs(const Facts& f, std::vector<h2::Window>& out)
{
    using namespace dockdetail;
    const Words& w = *f.words;
    h2::Window place;
    place.id = "place", place.ax = place.ay = 0;
    place.title.s = f.place.empty() ? L"?" : f.place, place.note = {f.room, h2::kToneQuiet};
    place.facts.push_back({w[kWCredits],
                           {f.ship.credits < 0 ? L"?" : hud2notice::Money(f.ship.credits), h2::kToneWord},
                           Pending(f.pending), WidestPending(f)});
    const int room = CartRoom(f, f.plan); // (the basket's, beside its credits')
    place.facts.push_back({w[kWCargo], {Room(f), h2::kToneWord}, room ? WinText{(room > 0 ? L"+" : L"") + std::to_wstring(room), h2::kToneMoney} : WinText{},
                           L"+" + std::wstring(std::to_wstring(std::max(0, f.cap)).size(), L'0')});
    out.push_back(place);

    if (!f.rooms.empty())
    {
        h2::Window tabs;
        tabs.id = "tabs", tabs.ax = kTabsAx, tabs.ay = kTabsAy, tabs.tabs = f.rooms;
        // LB and RB round the group of the strip the shoulders step (StepGroup: a Neural Net window the windows, a room's own page the rooms),
        // as the old strip had them (the maintainer, OW 2456: "prompts for LB/RB being bookends for their respective tab panels"); a submenu
        // steps none of it (its own tabs have them: the boards', a dealer's classes)
        if (const int group = StepGroup(f.page); group >= 0)
            tabs.prev = f.keys[kInFilterBack], tabs.next = f.keys[kInFilter], tabs.keysGroup = group;
        out.push_back(tabs);
    }
}
inline std::wstring StandingWord(const Words& w, int attitude)
{
    return attitude == 1 ? w[kWFriendly] : attitude == 0 ? w[kWNeutral] : attitude == -1 ? w[kWHostile] : std::wstring();
}
// A standing's meter (the one rule wherever a reputation's meter stands, the maintainer, 18 Dec 2026: "on a spectrum between red,
// white and green"): its colour from the standing's own value, `share` 0 the most hostile, 0.5 neutral, 1 the most friendly, mixed
// evenly from the HUD's own hostile through its neutral to its friendly (ui\hud2_kit.h, the words' InkOf too). Its word stands beside
// it: never the colour alone
inline int StandingMeterRgb(float share)
{
    const float s = std::min(1.0f, std::max(0.0f, share));
    const uint32_t a = s < 0.5f ? hud2kit::kHostile : hud2kit::kNeutral, b = s < 0.5f ? hud2kit::kNeutral : hud2kit::kFriend;
    const float t = s < 0.5f ? s * 2 : s * 2 - 1;
    int rgb = 0;
    for (int sh = 0; sh <= 16; sh += 8)
        rgb |= static_cast<int>(lroundf(static_cast<float>(a >> sh & 0xFF) * (1 - t) + static_cast<float>(b >> sh & 0xFF) * t)) << sh;
    return rgb;
}
// How sound a thing is, wherever a row says it (the repair page's, the equipment dealer's): its number, never 100 while it is damaged, and a
// bar; red under 35 percent as the game's page had it, the number beside it - never the colour alone
constexpr float kHealthLow = 0.35f;
inline std::wstring HealthWord(float health)
{
    const long n = std::lround(std::min(1.0f, std::max(0.0f, health)) * 100.0f);
    return std::to_wstring(health < 1 ? std::min(n, 99L) : n) + L"%";
}
inline h2::WinText HealthText(float health) { return {HealthWord(health), health < kHealthLow ? h2::kToneBad : h2::kToneWord}; }
inline h2::WinCell HealthCell(float health)
{
    h2::WinCell c;
    c.kind = h2::kCellMeter, c.text = HealthText(health), c.share = std::min(1.0f, std::max(0.0f, health));
    c.rgb = static_cast<int>(health < kHealthLow ? hud2kit::kHostile : hud2kit::kAmber);
    return c;
}
// A standing's colour as a word, the one table of every docked page: friendly green, neutral white, hostile red as its meter's; `mild`:
// UNFRIENDLY, on the hostile side but not attacking, amber
inline int StandingTone(int attitude, bool mild = false)
{
    return attitude == 1 ? h2::kToneGood : attitude == -1 ? (mild ? h2::kToneFair : h2::kToneBad) : attitude == 0 ? h2::kToneWord : h2::kToneQuiet;
}
// Whether a pad is in hand: its B stands on a button (h2_dockinput.cpp ReadKeys gives every input its glyph then, none with keys and mouse)
inline bool PadInHand(const Facts& f) { return f.keys[kInClose].glyph.Has(); }
// the pad's button for `in` where a pad is in hand, else the word `key` (a mouse's: no key of the page's); a pad whose button for it is
// unread: neither, never the mouse's sign on a pad (SignedActs then leaves the prompt out)
inline h2::Binding PadOr(const Facts& f, Input in, const std::wstring& key)
{
    h2::Binding b = f.keys[in];
    if (!b.glyph.Has())
        b.glyph.SetNone(), PadInHand(f) ? b.key.SetNone() : b.key.Set(key);
    return b;
}
// With a pad in hand a prompt with no sign says nothing a pad can press: left out of the prompt line, on every page
inline void SignedActs(const Facts& f, std::vector<h2::Window>& out)
{
    if (!PadInHand(f))
        return;
    for (h2::Window& q : out)
        if (q.id == "prompts")
            q.acts.erase(std::remove_if(q.acts.begin(), q.acts.end(), [](const h2::WinAct& k) { return !k.key.glyph.Has() && !k.key.key.Has(); }), q.acts.end());
}
// A card's words that run past it: SCROLL in the page's prompts (the maintainer, 18 Dec 2026: "A scroll bar for K&M, and the ability
// to use the right stick"), the one rule of every page's card (h2_dockhand.h TextStep scrolls them): the right stick on a pad; on
// keyboard and mouse the wheel (the bar and Page Up / Down too). Before CLOSE, as the pad prompts over the game's windows give it
// (`more`: a list beside the card that only the stick and the wheel walk runs past its place: the trader's BEST PRICES)
inline void ScrollAct(const Facts& f, h2::Window& lane, bool more = false)
{
    if ((!f.textMore && !more) || !f.words)
        return;
    lane.acts.push_back({"scroll", (*f.words)[kWScroll], PadOr(f, kInTextDown, (*f.words)[kWWheel]), false});
}
// The ship in view beside the equipment dealer's lists turns by the right stick or the right mouse button held (h2_dockcam.h Update): said
// while it does, and given up first where the prompts have no room (WinAct::spare)
inline void TurnAct(const Facts& f, h2::Window& lane)
{
    lane.acts.push_back({"turn", (*f.words)[kWRotate], PadOr(f, kInTextDown, (*f.words)[kWRightMouse]), false, true});
}
// The shoulders' prompt, ONE for every page where LB and RB step a row one way and the other (the rooms, the windows, a dealer's classes,
// the boards' two): both signs before the word, LB then RB, as the strip's bookends stand (the maintainer, OW 2456: "prompts for LB/RB
// being bookends"; 21 Dec 2026 the bar said RB CHANGE ROOM alone). Its click is RB's (the id's own step); LB unread: RB alone
inline h2::WinAct ShouldersAct(const Facts& f, const char* id, const std::wstring& word)
{
    h2::WinAct a{id, word, f.keys[kInFilter], false};
    if (const h2::Binding& back = f.keys[kInFilterBack]; back.glyph.Has() || back.key.Has())
        a.also = a.key, a.key = back;
    return a;
}
// The shoulders' prompt on a page that is a Neural Net window (StepsWindows): the windows
inline void WindowAct(const Facts& f, h2::Window& lane)
{
    if (f.words && StepsWindows(f.page))
        lane.acts.push_back(ShouldersAct(f, "window", (*f.words)[kWNextWindow]));
}
// View's prompt on a room's page (the bar, a dealer, repair, the boards, the ship dealer): it opens the map, the Neural Net's first window
// (padbases.cpp DockedView; the maintainer, OW 2456: "prompts for buttons like view when they open the neural net in docked screens").
// On a Neural Net window View closes it, as B does: B's CLOSE says it. The pad only (viewKey: none with keys and mouse)
inline void ViewAct(const Facts& f, h2::Window& lane)
{
    if (f.words && f.viewKey.glyph.Has() && !StepsWindows(f.page) && f.page != kMap)
        lane.acts.push_back({"view", (*f.words)[kWTitleMap], f.viewKey, false});
}
inline std::wstring FirstLine(const std::wstring& s)
{
    std::wstring o;
    for (const wchar_t c : s)
        if (c == L'\n' || c == L'\r')
        {
            if (!o.empty())
                break;
        }
        else
            o.push_back(c);
    return o;
}
} // namespace h2dock
