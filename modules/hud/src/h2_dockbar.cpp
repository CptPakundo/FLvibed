// The bar's page: the people the game's own hover picks from, what each has to offer, the talk (h2_dockstate.h; what is drawn:
// h2_dockfill_base.h DescribeBar).
#include "h2_dockstate.h"

#include "h2_pics.h"
#include "skinchip.h"
#include "game/room.h"
#include "ui/gamecard.h"

namespace h2dock
{
// ---- the bar: the one picker is the game's own hover, exe::HoveredHotspot; nothing of ours picks
// whether the room seats people the player may talk to - by the game's own rule, not the room's name (a mod's room too, OW 2139):
// a character whose cursor the game's hover-enter sets to a talk_ offer, a dealer's too (talk_*_dealer: the ship dealer's room
// seats only its dealer - every room with people, OW 2161 / 2165; the list's A on a dealer opens the dealer's page, as its click
// does), never the player's own (baseinfo::CharacterIsPlayer: he stands in every room). room::List hovers each one in and out (the game's vt[10] / vt[11]), so it is read
// again only when the room or its count of characters changes
bool PeopleHere()
{
    if (!baseinfo::Docked())
        return g.peopleRoom.clear(), g.people = false;
    const std::string here = baseinfo::RoomKey();
    const size_t n = gamecard::Characters().size();
    if (here == g.peopleRoom && n == g.peopleSeen)
        return g.people;
    g.peopleRoom = here, g.peopleSeen = n, g.people = false;
    for (const room::Character& c : room::List())
        if (!_strnicmp(c.offer.c_str(), "talk_", 5) && !baseinfo::CharacterIsPlayer(c.obj))
            g.people = true;
    return g.people;
}
namespace
{
// the person the game's one hover is on (the hovered hotspot's owner, +4), null none
const void* HoveredOwner()
{
    if (!exe::HoveredHotspot.ok())
        return nullptr;
    __try
    {
        const u32 hot = Mem<u32>(exe::HoveredHotspot);
        return hot ? reinterpret_cast<const void*>(static_cast<uintptr_t>(Mem<u32>(hot + 4))) : nullptr;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        static bool said = false; // (once: a modded exe's other layout is seen in the log; the page names no one, fails closed)
        if (!said)
            said = true, Log("hud2 dock: the bar: the game's hovered hotspot (0x679A08, +4) did not read: a fault; no one is named hovered");
        return nullptr;
    }
}
} // namespace
// the game's hover to the person whose pick box is `b`, as the mouse's move there would (exe::TrackHotspotMouseMove at its middle);
// `talk`: then the left button's press there (exe::TrackHotspotMouseButton 0x201: the talk goes to the hotspot hovered). False: no one hovered
// there (the hotspots' input lock; a hotspot the game has switched off, as the player's own always is) or not signed
bool HoverCall(int x, int y, bool talk)
{
    const int pt[2] = {x, y};
    __try
    {
        return talk ? hk::Call<bool(__cdecl*)(int, const int*)>(exe::TrackHotspotMouseButton, 0x201, pt) : hk::Call<bool(__cdecl*)(const int*)>(exe::TrackHotspotMouseMove, pt);
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        static bool said = false; // (once, as above: the call faulted, nothing is hovered by the page)
        if (!said)
            said = true, Log("hud2 dock: the bar: the game's hover tracker (%s) faulted; the page asks no hover", talk ? "TrackHotspotMouseButton" : "TrackHotspotMouseMove");
        return false;
    }
}
bool HoverAt(const h2::WinPoint& b, bool talk)
{
    if (!exe::TrackHotspotMouseMove.ok() || !exe::TrackHotspotMouseButton.ok() || b.Empty())
        return false;
    return HoverCall(lroundf((b.x0 + b.x1) / 2), lroundf((b.y0 + b.y1) / 2), talk);
}
namespace
{
// what a person's talk brings, by the cursor the game's hover-enter set for it: kept by the person. One that says there is nothing to
// offer (talk_blowoff, the game's empty bubble) keeps none
void KeepOffer(const std::string& id, const char* cursor)
{
    if (!cursor || _strnicmp(cursor, "talk_", 5))
        return;
    State::Offer o;
    o.person = id, o.word = OfferWord(cursor), o.icon = _stricmp(cursor, "talk_blowoff") ? h2pics::Cursor(cursor) : 0;
    const auto it = std::find_if(g.offers.begin(), g.offers.end(), [&](const State::Offer& q) { return q.person == id; });
    if (it == g.offers.end())
        g.offers.push_back(o);
    else
        *it = o;
}
// everyone's, as the page opens (a talk closes the page and it opens again after it: what it changed is read then). room::List hovers each
// one in and out; the one the game's own hover was on is hovered in again, so its cursor stands as it did
void ReadOffers()
{
    g.offers.clear();
    const void* const on = HoveredOwner();
    for (const room::Character& c : room::List())
    {
        char id[24];
        sprintf_s(id, "%p", c.obj);
        KeepOffer(id, c.offer.c_str());
        if (on && on == c.obj)
            room::Hover(c.obj);
    }
}
} // namespace
void OpenBar() // (no dealer: nothing of the dealers' visit is taken)
{
    g.bar = BarHand(), g.bar.was = ~0u, ReadOffers(); // (a shoulder still held from the room before steps no second room)
    Untried(g.barUntried, "the bar's page (it stands as in single player)");
    Log("hud2 dock: the bar's page is open");
}
// The bar's frame: the hand's walk or A asks the game's hover (and talk) at its person (g_barMoved); the people read every frame (the
// room's camera moves them); the hand follows the hover from anywhere, so the row in hand names whom the game's own click talks to
static bool g_barMoved = false;
MendAsk BarStepOf(const Ins& in, float dt)
{
    const BarAsk a = BarStep(g.bar, g.facts, g.windows, in, dt);
    g_barMoved = a.hover || a.talk;
    if (g_barMoved && g.bar.row >= 0 && g.bar.row < static_cast<int>(g.facts.people.size()))
    {
        const Person& p = g.facts.people[static_cast<size_t>(g.bar.row)];
        const bool hovered = HoverAt(p.box, false);
        if (!hovered && !p.player && !g.hoverFails++)
            Log("hud2 dock: the bar: the game's tracker hovered no one at %s (its input lock, or a fault); the list stands, the room's own mouse still hovers", text::Utf8(p.name).c_str());
        // (the game's click talks to whom its hover lands on at that point - another's pick box may lie over this one's middle: the
        // click is sent only when the hover is on the person in hand, else the row is only lit)
        char id[24];
        sprintf_s(id, "%p", HoveredOwner());
        const bool on = hovered && HoveredOwner() && p.id == id;
        if (a.talk && !p.player && on) // (the player's own: the game starts nothing, docs\game\bases.md)
            HoverAt(p.box, true), g.bar.talk = g.bar.clock, Log("hud2 dock: the bar: talk to %s (the game's own click there)", text::Utf8(p.name).c_str());
        else if (a.talk && !p.player)
            Log("hud2 dock: the bar: A on %s not sent: the game's hover at its pick box is on %s", text::Utf8(p.name).c_str(), HoveredOwner() ? id : "no one");
    }
    else if (in.click && !in.at.part && HoveredOwner()) // (the mouse on a person in the room: the game's own click)
        g.bar.talk = g.bar.clock;
    MendAsk m;
    m.room = a.room;
    return m;
}
bool TalkBegins() { return g.on && g.page == kBar && g.bar.Talks(); }
bool BarRead(const MendAsk&)
{
    if (g.bar.Talks())
        return true;
    ReadPeople(g.facts, HoveredOwner(), fl::ScreenWidth(), fl::ScreenHeight());
    const int n = static_cast<int>(g.facts.people.size());
    int hovered = -1;
    for (int i = 0; i < n; ++i)
        if (g.facts.people[static_cast<size_t>(i)].hovered)
            hovered = i;
    // (read again where the hover is: the cursor it set names the offer while it stands - a talk_ name; kept by the person, since another
    // may set the cursor while the hover stays; a mod's unknown name: no word, its own picture)
    if (hovered >= 0)
        KeepOffer(g.facts.people[static_cast<size_t>(hovered)].id, fl::CursorName());
    for (Person& p : g.facts.people)
        for (const State::Offer& o : g.offers)
            if (o.person == p.id && !p.player)
                p.offer = o.word, p.icon = o.icon;
    // (the row in hand: where it was walked, or where the mouse's hover went; A asks the game's hover there again before it talks)
    g.facts.row = BarFollow(g.bar, hovered, std::exchange(g_barMoved, false), n);
    const std::vector<int> more = RoomMore(g.facts);
    g.facts.act = g.bar.act >= 0 && g.bar.act < static_cast<int>(more.size()) ? more[static_cast<size_t>(g.bar.act)] : -1;
    return true;
}
void BarSaid(std::string& s)
{
    const void* const hot = HoveredOwner();
    char at[24];
    sprintf_s(at, "%p", hot);
    s += " people=" + std::to_string(g.facts.people.size()) + " barRow=" + std::to_string(g.bar.row) + " hovered=" + (hot ? std::string(at) : std::string("-"));
    for (const Person& p : g.facts.people)
        s += " [" + p.id + " " + text::Utf8(p.name) + (p.hovered ? " HOVERED" : "") + " offer=" + text::Utf8(p.offer) + ":" + std::to_string(p.icon) + " box " + std::to_string(lroundf(p.box.x0)) + "," + std::to_string(lroundf(p.box.y0)) + "," +
             std::to_string(lroundf(p.box.x1)) + "," + std::to_string(lroundf(p.box.y1)) + "]";
}
// (the bar: only its cards' and its tabs' boxes are the page's, the room round them the game's own mouse's: its hover, its talk)
void BarHot(int, int)
{
    h2game::Box b;
    for (int i = 0; i < static_cast<int>(g.facts.people.size()); ++i) // (a card moved out of sight has no box)
        if (h2game::WindowBox(h2::kPartRow, 0, i, b))
            skinchip::Hot({b.x0, b.y0, b.x1, b.y1}, Nothing, 0);
    for (int i = 0; i < 32 && h2game::WindowBox(h2::kPartTab, 0, i, b); ++i)
        skinchip::Hot({b.x0, b.y0, b.x1, b.y1}, Nothing, 0);
    for (int i = 0; i < 16 && h2game::WindowBox(h2::kPartAct, 0, i, b); ++i) // (its prompts: a click on one is the page's, not the room's)
        skinchip::Hot({b.x0, b.y0, b.x1, b.y1}, Nothing, 0);
}
} // namespace h2dock
