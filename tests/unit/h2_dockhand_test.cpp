// What a press does on the docked pages (modules\hud\src\h2_dockhand.h): A puts one of the dealer's in the basket, X sells your own or
// takes a thing out of the basket, and neither spends (the pop-up confirms, his words of 11 Dec 2026); RT / LT change its count; Y
// opens the pop-up, deaf a moment, which confirms or cancels; leaving with picks asks once; the mouse says the same things.
// Where a thing that goes on a hardpoint goes: h2_dockplace_test.cpp.
#include "../../modules/hud/src/h2_ask.h" // Under
#include "../../modules/hud/src/h2_dockhand.h"

#include "test.h"

#include <algorithm>
#include <memory>

namespace
{
using namespace h2dock;
constexpr float kFrame = 1 / 60.0f;

Facts Shop(int theirs, int yours, int most)
{
    Facts f;
    f.page = kEquipment, f.most = most;
    f.ship.credits = 100000, f.ship.cap = 100;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < (side == kTheirs ? theirs : yours); ++i)
        {
            Good g;
            g.id = (side == kTheirs ? "t" : "y") + std::to_string(i), g.name = L"A THING";
            f.goods[side].push_back(g);
            Item it;
            it.id = KeyOf(side, g.id), it.side = side, it.price = 10, it.volume = 1, it.most = side == kTheirs ? 50 : 3;
            f.items.push_back(it), f.named.push_back(g);
        }
    return f;
}
std::vector<h2::Window> Windows()
{
    h2::Window page, lane, pop;
    page.id = "page", lane.id = "prompts", pop.id = "pop";
    for (const char* id : {"pick", "go", "take", "close"})
        lane.acts.push_back({id, L"", {}, false});
    for (const char* id : {"confirm", "leave", "cancel"})
        pop.acts.push_back({id, L"", {}, false});
    return {page, lane, pop};
}
Ins Held(Input i)
{
    Ins in;
    in.held = Bit(i);
    return in;
}
Asked Frames(Hand& h, const Facts& f, const Ins& in, int frames, bool busy = false)
{
    Asked last;
    for (int i = 0; i < frames; ++i)
        if (const Asked a = Step(h, f, Windows(), in, kFrame, busy); a.ask != kAskNone)
            last = a;
    return last;
}

void ATapPicks()
{
    const Facts f = Shop(3, 3, 5);
    Hand h;
    h.was = ~0u;
    Frames(h, f, Held(kInTrade), 60); // down from before the page opened: never
    CHECK(h.basket.empty());
    Frames(h, f, Ins(), 1);
    Frames(h, f, Held(kInTrade), 1); // a tap: picked at once, one
    CHECK(Picked(h.basket, "tt0") == 1);
    Frames(h, f, Held(kInTrade), 120); // held: still one press
    CHECK(Picked(h.basket, "tt0") == 1);
    Frames(h, f, Ins(), 1);
    Frames(h, f, Held(kInTrade), 1); // again: one more
    CHECK(Picked(h.basket, "tt0") == 2);
    Frames(h, f, Held(kInTake), 1); // X: out of it, all of them; on the dealer's row it sells nothing
    CHECK(h.basket.empty());
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInTake), 1);
    CHECK(h.basket.empty());
    Frames(h, f, Ins(), 1);
    Frames(h, f, Held(kInTrade), 1, true); // the last thing asked has no answer yet: nothing
    CHECK(h.basket.empty());
    Facts poor = f;
    poor.ship.credits = 5; // one does not fit: refused at the row, never picked
    Frames(h, poor, Ins(), 1);
    Frames(h, poor, Held(kInTrade), 1);
    CHECK(h.basket.empty());
}
void Amounts()
{
    const Facts f = Shop(3, 3, 5);
    Hand h;
    Frames(h, f, Held(kInMore), 1);
    CHECK(Picked(h.basket, "tt0") == 1); // RT on a row not picked: one
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInMore), 1);
    CHECK(Picked(h.basket, "tt0") == 2);
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInMore), 300);
    CHECK(Picked(h.basket, "tt0") == 5); // held: on to the most the rule lets go (f.most), and no further
    for (int i = 0; i < 5; ++i)
        Frames(h, f, Ins(), 1), Frames(h, f, Held(kInLess), 1);
    CHECK(h.basket.empty()); // 0: out of it
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInTrade), 1);
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInDown), 1); // another row: the pick stays, the hand moves
    CHECK(Picked(h.basket, "tt0") == 1 && h.row[kTheirs] == 1);
    Filter(h, 1); // another filter: the basket is the visit's
    CHECK(Picked(h.basket, "tt0") == 1);
}
// a pick opens like the game's window, the maintainer's word of 12 Dec 2026 04:10: a purchase (A) on one, a sale (X) on the whole
// stack held (Shop: three of each of yours); RT on a sale not picked is one more, an amount, not a pick
void PickOpens()
{
    const Facts f = Shop(3, 3, 5);
    Hand h;
    Frames(h, f, Held(kInTrade), 1);
    CHECK(Picked(h.basket, "tt0") == 1); // the dealer's: one
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInYours), 1), Frames(h, f, Ins(), 1);
    CHECK(h.side == kYours && h.row[kYours] == 0);
    Frames(h, f, Held(kInTrade), 1); // A on a thing of yours that goes on no hardpoint: nothing to move
    CHECK(Picked(h.basket, "yy0") == 0);
    Frames(h, f, Held(kInTake), 1);
    CHECK(Picked(h.basket, "yy0") == 3); // yours: the stack
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInDown), 1), Frames(h, f, Ins(), 1);
    Frames(h, f, Held(kInMore), 1);
    CHECK(Picked(h.basket, "yy1") == 1);
    CHECK(Picked(h.basket, "tt0") == 1 && Picked(h.basket, "yy0") == 3);
}
void TheOnePressAndThePopUp()
{
    const Facts f = Shop(3, 3, 5);
    Hand h;
    Frames(h, f, Held(kInGo), 1);
    CHECK(h.pop == kPopNone); // no basket: nothing to confirm
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInTrade), 1), Frames(h, f, Ins(), 1);
    Frames(h, f, Held(kInGo), 1);
    CHECK(h.pop == kPopAsk);
    CHECK(Frames(h, f, Held(kInTrade), 1).ask == kAskNone); // deaf a moment: a thumb already on A buys nothing
    CHECK(h.pop == kPopAsk);
    Frames(h, f, Ins(), 20);
    Asked a = Frames(h, f, Held(kInTrade), 1);
    CHECK(a.ask == kAskConfirm && a.then == kAskNone && h.pop == kPopNone);
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInGo), 1), Frames(h, f, Ins(), 20);
    Frames(h, f, Held(kInClose), 1); // CANCEL: the pop-up goes, the basket stays
    CHECK(h.pop == kPopNone && Picked(h.basket, "tt0") == 1);
    // leaving with picks asks once: CONFIRM then leave, LEAVE WITHOUT, or stay
    Frames(h, f, Ins(), 1);
    CHECK(Frames(h, f, Held(kInClose), 1).ask == kAskNone && h.pop == kPopLeave);
    Frames(h, f, Ins(), 20);
    a = Frames(h, f, Held(kInTrade), 1);
    CHECK(a.ask == kAskConfirm && a.then == kAskClose);
    Frames(h, f, Ins(), 1), Frames(h, f, Held(kInClose), 1), Frames(h, f, Ins(), 20);
    a = Frames(h, f, Held(kInTake), 1); // LEAVE WITHOUT
    CHECK(a.ask == kAskClose && h.basket.empty() && h.pop == kPopNone);
    Frames(h, f, Ins(), 1);
    CHECK(Frames(h, f, Held(kInClose), 1).ask == kAskClose); // no basket: out at once
}
void Mouse()
{
    const Facts f = Shop(3, 3, 5);
    Hand h;
    Ins in;
    in.at = {0, h2::kPartRow, 0, 2}, in.click = in.down = true; // a row of the player's: taken in hand, nothing else
    CHECK(Step(h, f, Windows(), in, kFrame, false).ask == kAskNone);
    CHECK(h.side == kYours && h.row[kYours] == 2 && h.basket.empty());
    Step(h, f, Windows(), Ins(), kFrame, false);
    Step(h, f, Windows(), in, kFrame, false); // a second click on it: sold (it goes on no hardpoint)
    CHECK(kSaleOpensOnStack && Picked(h.basket, "yy2") == 3); // (a sale opens on the whole stack: OW 1785-1786)
    Facts said = f;
    said.verb = kVerbRemove;
    in = {}, in.at = {0, h2::kPartVerb, 0, 0}, in.click = in.down = true; // the card's verb: REMOVE
    Step(h, said, Windows(), in, kFrame, false);
    CHECK(h.basket.empty());
    in = {}, in.at = {0, h2::kPartRow, 1, 1}, in.rightClick = true; // the other button: the row in hand, no more
    CHECK(Step(h, f, Windows(), in, kFrame, false).ask == kAskNone);
    CHECK(h.side == kTheirs && h.row[kTheirs] == 1 && h.basket.empty());
    in.at = {0, h2::kPartView, 0, 0}; // ... and over the ship it turns the view: the page does not close
    CHECK(Step(h, f, Windows(), in, kFrame, false).ask == kAskNone);
    in = {}, in.at = {1, h2::kPartAct, 0, 3}, in.click = true; // the prompt CLOSE
    CHECK(Step(h, f, Windows(), in, kFrame, false).ask == kAskClose);
}
void StaysOnItsThing()
{
    Facts f = Shop(2, 3, 1);
    Hand h;
    Go(h, kYours, 2);
    std::swap(f.goods[kYours][0], f.goods[kYours][2]); // mounted: it stands at its hardpoint now
    Settle(h, f, "y2");
    CHECK(h.row[kYours] == 0);
    f.goods[kYours].resize(1); // gone, with the rows under it
    h.row[kYours] = 2;
    Settle(h, f, "y7");
    CHECK(h.side == kYours);
    CHECK(h.row[kYours] == 0);
    f.goods[kYours].clear(); // nothing left on this side
    Settle(h, f, "y0");
    CHECK(h.side == kTheirs);
}
// what the card says over its action: the credits, and what the whole basket leaves with the row in hand in it
void ThePurse()
{
    Facts f = Shop(3, 2, 1);
    auto w = std::make_shared<Words>();
    w->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& s) { return s; });
    f.words = w, f.ship.credits = 100;
    auto credits = [&] { // (the place card's: the same purse)
        std::vector<h2::Window> out;
        Describe(f, out);
        return out.size() > 1 && !out[1].facts.empty() ? out[1].facts[0].value.s : std::wstring();
    };
    auto says = [&](const wchar_t* label, const wchar_t* value) {
        BasketCard(f);
        const std::vector<h2::WinStat>& p = f.card.purse;
        return p.size() == 2 && p[0].value.s == L"$100" && p[1].label == label && p[1].value.s == value;
    };
    f.side = kTheirs, f.row = 0;
    CHECK(says(L"AFTER", L"$90") && credits() == L"$100");
    f.basket = {{KeyOf(kTheirs, "t0"), 2}}; // (picked, two of it)
    CHECK(says(L"AFTER", L"$80"));
    f.row = 1; // another, with those two picked
    CHECK(says(L"AFTER CART", L"$70"));
    f.basket.clear(), f.side = kYours, f.row = 0; // (a sale opens on the whole stack, three)
    CHECK(says(L"AFTER", L"$130"));
    // one count, whichever line says it: the units in the cart, on the row's chip and at the foot (flight 7: "2 IN CART" over "1 IN CART")
    const auto cart = [&] { // (the foot's words up to their sum; the chip of the dealer's first row)
        std::vector<h2::Window> out;
        BasketCard(f), Describe(f, out);
        const h2::WinList &yours = out[0].lists[0], &theirs = out[0].lists[1];
        return std::pair{yours.cart.s.substr(0, yours.cart.s.find(dockdetail::kDot)), theirs.rows[0].count};
    };
    f.basket = {{KeyOf(kTheirs, "t0"), 2}};
    CHECK(cart() == std::pair(std::wstring(L"2 IN CART"), 2));
    f.basket.push_back({KeyOf(kTheirs, "t1"), 1});
    CHECK(cart().first == L"3 IN CART");
    // (and the hold's room the same: with the cart in it, as the place card's "+3" says)
    f.used = 0, f.cap = 100;
    CHECK(dockdetail::RoomLeft(f) == L"97 OF 100" && dockdetail::CartRoom(f, f.plan) == 3);
    f.used = f.cap = -1;
    CHECK(dockdetail::RoomLeft(f).empty());
    f.basket.clear();
    CHECK(cart().first == L"0 IN CART");
    f.items[0].price = 350, f.side = kTheirs;
    CHECK(says(L"SHORT BY", L"$250"));
    CHECK(f.card.purse[1].value.tone == h2::kToneBad);
    f.ship.credits = -1, BasketCard(f); // not read: nothing said, nothing left over
    CHECK(f.card.purse.empty() && credits() == L"?");
    CHECK(Weigh(f.items, f.ship, {}).net == 0);
}
void OnePressOneAnswer()
{
    const Facts f = Shop(3, 0, 1);
    Hand h;
    CHECK(Step(h, f, Windows(), Held(kInYours), kFrame, false).ask == kAskNone);
    CHECK(h.side == kTheirs); // the player has nothing: no side to go to
    Step(h, f, Windows(), Ins(), kFrame, false);
    CHECK(Step(h, f, Windows(), Held(kInClose), kFrame, true).ask == kAskNone); // busy
    CHECK(Step(h, f, Windows(), Held(kInClose), kFrame, false).ask == kAskNone); // still down: no new press
    Step(h, f, Windows(), Ins(), kFrame, false);
    CHECK(Step(h, f, Windows(), Held(kInClose), kFrame, false).ask == kAskClose);
}
// LB / RB: a Neural Net window (the docked log, STATUS) steps to the next window, the bar to the next room, a room's submenu (repair, the
// job board, the news) nothing - B closes it first; the log's own tabs stay on the D-pad's sides; the death's log steps nothing (the
// maintainer, 19 Dec 2026, OW 2251, 2255-2256)
void TheShoulders()
{
    const auto tab = [](const char* id, int group, bool on) {
        h2::WinTab t;
        t.id = id, t.group = group, t.on = on;
        return t;
    };
    Facts f;
    // 0-2 the rooms (the bar's lit), 3 an action, 4-8 LOG, MAP, INVENTORY, STATUS, INFO
    f.rooms = {tab("city", 0, false), tab("bar", 0, true), tab("trader", 0, false), tab("news", 2, false),
               tab("", 1, false),     tab("", 1, false),   tab("", 1, false),       tab("", 1, false),    tab("", 1, false)};
    const auto status = [&](Input i) {
        MendHand h;
        const MendAsk a = StatusStep(h, f, Windows(), Held(i), kFrame);
        return a.room.ask == kAskRoom ? a.room.index : -1;
    };
    int logTab = 1;
    const auto log = [&](Input i) {
        LogHand h;
        h.deathAge = 10;
        const MendAsk a = LogStep(h, logTab, f, Windows(), Held(i), kFrame);
        return a.room.ask == kAskRoom ? a.room.index : -1;
    };
    f.page = kStatus, f.rooms[7].on = true;
    CHECK(status(kInFilter) == 8 && status(kInFilterBack) == 6);
    f.rooms[7].on = false, f.page = kLog, f.rooms[4].on = true;
    CHECK(log(kInFilter) == 5 && log(kInFilterBack) == 8); // (round the end)
    CHECK(logTab == 1 && log(kInTheirs) == -1 && logTab == 0);
    f.logDeath = true;
    CHECK(log(kInFilter) == -1 && log(kInFilterBack) == -1);
    f.logDeath = false, f.rooms[4].on = false;
    for (const int page : {kRepair, kJobBoard, kNewsPage, kShips}) // (a room's submenu: neither the rooms nor the windows)
    {
        f.page = page;
        CHECK(BarStepTo(f, true, false) == -1 && BarStepTo(f, false, true) == -1);
    }
    f.page = kRepair;
    MendHand m;
    CHECK(MendStep(m, f, Windows(), Held(kInFilter), kFrame).room.ask == kAskNone);
    f.page = kBar; // (the room's own page: the rooms, never the windows)
    CHECK(BarStepTo(f, true, false) == 2 && BarStepTo(f, false, true) == 0);
    // in space there is no room: the windows all the same
    f.rooms.erase(f.rooms.begin(), f.rooms.begin() + 4), f.page = kStatus, f.rooms[3].on = true;
    CHECK(status(kInFilter) == 4 && status(kInFilterBack) == 2);
    // the prompt says which: SWITCH WINDOW, and its click is the press
    auto w = std::make_shared<Words>();
    w->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& s) { return s; });
    f.words = w;
    std::vector<h2::Window> out;
    Describe(f, out);
    int at = -1, act = -1;
    for (size_t i = 0; i < out.size(); ++i)
        for (size_t k = 0; out[i].id == "prompts" && k < out[i].acts.size(); ++k)
            if (out[i].acts[k].word == L"SWITCH WINDOW")
                at = static_cast<int>(i), act = static_cast<int>(k);
    CHECK(at >= 0);
    CHECK(!out[at].acts[act].also.glyph.Has() && !out[at].acts[act].also.key.Has()); // (LB unread: RB's sign alone)
    Ins in;
    in.click = true, in.at = {at, h2::kPartAct, 0, act};
    MendHand h;
    const MendAsk c = StatusStep(h, f, out, in, kFrame);
    CHECK(c.room.ask == kAskRoom && c.room.index == 4);
    // both shoulders read: both signs, LB then RB, before the one word (OW 2456 "bookends"; CONSIST item 2), on every page whose
    // shoulders step a row: the windows here, the rooms on a room's page
    f.keys[kInFilterBack].glyph.Set(4), f.keys[kInFilter].glyph.Set(5);
    for (const int page : {kStatus, kBar})
    {
        f.page = page;
        out.clear(), Describe(f, out);
        int pairs = 0;
        for (const h2::Window& win : out)
            for (const h2::WinAct& a : win.acts)
                if (win.id == "prompts" && (a.id == "window" || a.id == "room"))
                    pairs += a.key.glyph.Has() && a.key.glyph.v == 4 && a.also.glyph.Has() && a.also.glyph.v == 5;
        CHECK(pairs == 1);
    }
}
// A with the pad's cursor (OW 2268): the cursor's click while it is shown, the row in hand's press after the D-pad hid it; one press is
// one of them from down to up, whatever the cursor does meanwhile
void WhoseAIsIt()
{
    PadA a;
    CHECK(!CursorHasA(a, false, false));
    CHECK(!CursorHasA(a, true, false)); // down with no cursor: the row's
    CHECK(!CursorHasA(a, true, true));  // the stick moved under it: still the row's
    CHECK(CursorHasA(a, false, true));
    CHECK(CursorHasA(a, true, true));
    CHECK(CursorHasA(a, true, false)); // hidden under it: still the click
    CHECK(!CursorHasA(a, false, false));
}
std::shared_ptr<Words> English()
{
    auto w = std::make_shared<Words>();
    w->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& s) { return s; });
    return w;
}
const h2::Window* Lane(const std::vector<h2::Window>& out)
{
    for (const h2::Window& q : out)
        if (q.id == "prompts")
            return &q;
    return nullptr;
}
int ActOf(const h2::Window& q, const char* id)
{
    for (size_t i = 0; i < q.acts.size(); ++i)
        if (q.acts[i].id == id)
            return static_cast<int>(i);
    return -1;
}
// The prompts of a page the pad's cursor is to be had on: CURSOR, which gives way where there is no room; shown, A is SELECT and no other
// A is said; keys and mouse: neither
void TheCursorsPrompts()
{
    Facts f;
    f.words = English(), f.page = kNewsPage;
    for (Input i : {kInTrade, kInClose, kInDown, kInWhole, kInTextDown})
        f.keys[i].glyph.Set(static_cast<int>(i)), f.keys[i].key.SetNone();
    f.notices.resize(3);
    f.notices[0].title = L"A STORY", f.notices[0].text = L"Its words.";
    std::vector<h2::Window> out;
    const auto lane = [&] { return out.clear(), Describe(f, out), Lane(out); };
    f.cursor = kCursorNone;
    CHECK(lane() && ActOf(*lane(), "cursor") < 0);
    f.cursor = kCursorHidden;
    CHECK(ActOf(*lane(), "cursor") < 0);              // (its stick unread: a prompt with no sign is not said on a pad, h2_dockfill_shared.h SignedActs)
    f.cursorKey.glyph.Set(8), f.cursorKey.key.SetNone(); // (the left stick, as h2_dockinput.cpp ReadKeys sets it every frame)
    CHECK(ActOf(*lane(), "cursor") == 0 && lane()->acts[0].spare && ActOf(*lane(), "select") < 0);
    f.cursor = kCursorShown;
    CHECK(ActOf(*lane(), "cursor") == 0 && ActOf(*lane(), "select") < 0); // (it points at nothing a click does: no SELECT)
    f.clickDoes = true;
    CHECK(ActOf(*lane(), "cursor") == 0 && ActOf(*lane(), "select") > 0 && lane()->acts.back().id == "close");
    // the story's picture: VIEW IMAGE only with one that opens, CLOSE IMAGE while it is open; the stick's press says CLICK
    CHECK(ActOf(*lane(), "image") < 0);
    f.picOpens = true;
    CHECK(ActOf(*lane(), "image") > 0 && lane()->acts[static_cast<size_t>(ActOf(*lane(), "image"))].word == L"CLICK VIEW IMAGE");
    f.textFirst = -1;
    CHECK(lane()->acts[static_cast<size_t>(ActOf(*lane(), "image"))].word == L"CLICK CLOSE IMAGE");
    // keys and mouse: on the picture itself
    for (Input i : {kInTrade, kInClose, kInDown, kInWhole, kInTextDown})
        f.keys[i].glyph.SetNone(), f.keys[i].key.Set(L"I");
    f.cursor = kCursorNone, f.textFirst = 0;
    lane();
    const auto page = std::find_if(out.begin(), out.end(), [](const h2::Window& q) { return q.id == "notices"; });
    CHECK(page != out.end() && !page->cards.empty() && page->cards[0].picHint.word == L"VIEW IMAGE" && page->cards[0].picStrip && !page->cards[0].picOpen);
}
// The story's picture: its press opens and shuts it, its prompt's click the same; a story with none that opens: nothing; another row shuts it
void ThePictureWhole()
{
    Facts f;
    f.words = English(), f.page = kNewsPage, f.picOpens = true;
    for (Input i : {kInTrade, kInClose, kInDown, kInWhole, kInTextDown})
        f.keys[i].glyph.Set(static_cast<int>(i)), f.keys[i].key.SetNone();
    f.notices.resize(3);
    std::vector<h2::Window> out;
    Describe(f, out);
    LogHand h;
    h.m.was = 0;
    const auto tap = [&](Input i) { NoticeStep(h, f, out, Held(i), kFrame), NoticeStep(h, f, out, Ins(), kFrame); };
    tap(kInWhole);
    CHECK(h.text < 0);
    tap(kInWhole);
    CHECK(h.text == 0);
    Ins in;
    in.click = true;
    for (size_t i = 0; i < out.size(); ++i)
        if (out[i].id == "prompts")
            in.at = {static_cast<int>(i), h2::kPartAct, 0, ActOf(out[i], "image")};
    NoticeStep(h, f, out, in, kFrame);
    CHECK(h.text < 0);
    tap(kInDown); // (the next story: its own picture, shut)
    CHECK(h.text == 0 && h.m.row == 1);
    f.picOpens = false;
    tap(kInWhole);
    CHECK(h.text == 0);
}
// Under a question a page hears nothing, nor on the frame it is answered and the two after; a button held by then only once it was let go
void UnderAQuestion()
{
    h2ask::Under u;
    CHECK(u.Free(false, 1) && u.held == 0); // (no question: every press is the page's)
    CHECK(!u.Free(true, 1) && !u.Free(true, 3));
    for (int i = 0; i < h2ask::Under::kLate; ++i)
        CHECK(!u.Free(false, 2)); // (answered, the button still down)
    CHECK(u.Free(false, 2) && u.held == 2);
    CHECK(u.Free(false, 3) && u.held == 2); // (another one is the page's at once)
    CHECK(u.Free(false, 0) && u.held == 0 && u.Free(false, 2) && u.held == 0);
}
// ACCEPT is a press: it asks once, however long it is held; nothing while the last one is sent; refused, the next press asks again; a press
// that began before the page stood, one that also walks to another row, and the news's ask nothing
void TheAcceptPressed()
{
    Facts f;
    f.words = English(), f.page = kJobBoard, f.row = 0;
    f.notices.resize(2);
    f.notices[0].id = "a", f.notices[1].id = "b";
    std::vector<h2::Window> out;
    Describe(f, out);
    LogHand h;
    h.m.was = 0;
    const int whole = 60;
    const auto held = [&](int frames) {
        int asked = 0;
        for (int i = 0; i < frames; ++i)
            asked += NoticeStep(h, f, out, Held(kInTrade), kFrame).accept ? 1 : 0;
        return asked;
    };
    const auto let = [&] { NoticeStep(h, f, out, Ins(), kFrame); };
    CHECK(held(1) == 1 && held(whole) == 0);
    let();
    f.sending = true;
    CHECK(held(5) == 0);
    f.sending = false, f.refused = true; // (the answer, the button still down)
    CHECK(held(whole) == 0);
    let();
    CHECK(held(whole) == 1); // (the same row asked again)
    let();
    f.refused = false;
    Ins walk = Held(kInTrade); // (the press that also walks to the next row)
    walk.held |= Bit(kInDown);
    CHECK(!NoticeStep(h, f, out, walk, kFrame).accept && h.m.row == 1 && held(whole) == 0);
    let();
    h = LogHand(), h.m.was = ~0u; // (as the page opens: a button held down by then is none of its presses)
    CHECK(held(whole) == 0);
    f.page = kNewsPage;
    let();
    CHECK(held(whole) == 0);
}
// The refusal's card keeps ACCEPT - what may be pressed is drawn; while the answer is awaited it is not - and the offer's own title, words
// and terms under the reason
void TheRefusalsCard()
{
    Facts f;
    f.words = English(), f.page = kJobBoard, f.row = 0, f.refused = true, f.refusal = L"NO";
    f.notices.resize(1);
    f.notices[0].title = L"Liberty Navy", f.notices[0].text = L"Destroy the base.", f.notices[0].terms = {{L"DIFFICULTY", L"1"}}, f.notices[0].pic = 7;
    for (const bool sending : {false, true})
    {
        f.sending = sending;
        std::vector<h2::Window> out;
        Describe(f, out);
        const auto page = std::find_if(out.begin(), out.end(), [](const h2::Window& q) { return q.id == "notices"; });
        CHECK(page != out.end() && page->cards.size() == 1);
        if (page == out.end() || page->cards.empty())
            return;
        const h2::WinCard& k = page->cards[0];
        CHECK(!k.verb.s.empty() && (k.verb.tone == h2::kToneQuiet) == sending && k.name.tone == h2::kToneBad && !k.pic && k.fields.size() == 1 && k.paras.size() == 3);
        if (k.paras.size() == 3)
            CHECK(k.paras[0].text.s == L"NO" && k.paras[1].head && k.paras[1].text.s == L"\nLiberty Navy" && k.paras[2].text.s == L"Destroy the base.");
    }
}
// An offer's term that is its reward; a thing's health as a word and a bar
void TheSmallRules()
{
    Notice n;
    n.reward = L"$ 2,050";
    CHECK(IsReward(n, L"2,050") && IsReward(n, L"2 050") && !IsReward(n, L"2") && !IsReward(n, L"") && !IsReward(n, L"HARD"));
    n.reward.clear();
    CHECK(!IsReward(n, L"") && !IsReward(n, L"2"));
    // (the card says the reward as its row does, its "$" too)
    Facts f;
    f.words = English(), f.page = kJobBoard, f.row = 0;
    n.title = L"Liberty Navy", n.reward = L"$2,050", n.terms = {{L"DIFFICULTY", L"1"}, {L"REWARD", L"2,050"}};
    f.notices = {n};
    std::vector<h2::Window> out;
    Describe(f, out);
    CHECK(out[0].cards[0].fields.back().value.s == out[0].lists[0].rows[0].cells[0].text.s && out[0].cards[0].fields[0].value.s == L"1");
    CHECK(HealthWord(1) == L"100%" && HealthWord(0.9999f) == L"99%" && HealthWord(0.75f) == L"75%" && HealthWord(0) == L"0%" && HealthWord(-1) == L"0%" && HealthWord(3) == L"100%");
    CHECK(HealthCell(-1).share == 0 && HealthCell(3).share == 1 && HealthCell(0.5f).share == 0.5f);
    CHECK(HealthText(0.34f).tone == h2::kToneBad && HealthText(0.35f).tone == h2::kToneWord);
}
// BEST PRICES' foot: a full hold is as many as go in, not its room; none said where the volume says nothing. Not read is not "none known"
void ThePricesFoot()
{
    Facts f;
    f.words = English(), f.page = kMarket, f.priced = f.prices = true, f.cap = 45;
    f.quotes = {{120, false, L"", L"A", L""}, {29, true, L"", L"B", L""}};
    const auto foot = [&](float volume) { return f.quoteVolume = volume, dockdetail::PriceList(f).footNote.s; };
    const std::wstring each = hud2notice::Money(91), full = dockdetail::kDot + (*f.words)[kWFullHold] + L" ";
    CHECK(foot(1) == each + full + hud2notice::Money(91 * 45) && foot(2) == each + full + hud2notice::Money(91 * 22));
    CHECK(foot(0) == each && foot(-1) == each && foot(46) == each);
    f.quotes.clear();
    const std::wstring none = dockdetail::PriceList(f).empty;
    f.quotesRead = false;
    CHECK(!none.empty() && dockdetail::PriceList(f).empty != none);
}
int WindowOf(const std::vector<h2::Window>& out, const char* id)
{
    for (size_t i = 0; i < out.size(); ++i)
        if (out[i].id == id)
            return static_cast<int>(i);
    return -1;
}
std::wstring WordOf(const h2::Window& q, const char* id) { return ActOf(q, id) < 0 ? std::wstring() : q.acts[static_cast<size_t>(ActOf(q, id))].word; }
Ins ClickOn(const h2::WinHit& at)
{
    Ins in;
    in.click = true, in.at = at;
    return in;
}
// The STATUS page's list: X and a tab's click filter it, Y and its prompt's click order it, the D-pad's sides go on by the rows shown
void TheFactions()
{
    Facts f;
    f.words = English(), f.page = kStatus, f.answered = true, f.listRows = 4;
    f.filters = {{"0", L"ALL", true}, {"1", L"ENEMIES"}, {"2", L"INDIFFERENT"}, {"3", L"FRIENDS"}};
    for (int i = 0; i < 10; ++i)
        f.standings.push_back({std::to_string(i), L"A", 0, 0});
    f.pilot = {{L"LEVEL", {L"4"}}, {L"WORTH", {L"$5"}}};
    std::vector<h2::Window> out;
    Describe(f, out);
    CHECK(WordOf(*Lane(out), "filter") == L"SHOW ENEMIES" && WordOf(*Lane(out), "sort") == L"SORT BY NAME");
    const h2::Window& page = out[static_cast<size_t>(WindowOf(out, "status"))];
    CHECK(page.lists[0].tabs.size() == 4 && page.lists[0].title.s.empty() && page.lists[0].note.s == L"10  BY STANDING"); // (its tabs its head)
    CHECK(page.cards[1].name.s == L"4" && page.cards[1].kind.s == L"LEVEL" && page.cards[1].stats.size() == 1);
    MendHand h;
    FactionView v;
    const auto tap = [&](Input i) { FactionStep(h, v, f, out, Held(i), kFrame), FactionStep(h, v, f, out, Ins(), kFrame); };
    tap(kInTheirs);
    CHECK(h.row == 4);
    tap(kInTheirs), tap(kInTheirs);
    CHECK(h.row == 9);
    tap(kInYours);
    CHECK(h.row == 5);
    tap(kInGo);
    CHECK(v.byName && h.row == 5);
    tap(kInTake);
    CHECK(v.filter == 1 && h.row == 0);
    tap(kInTake), tap(kInTake), tap(kInTake);
    CHECK(v.filter == 0);
    FactionStep(h, v, f, out, ClickOn({WindowOf(out, "status"), h2::kPartFilter, 0, 3}), kFrame);
    CHECK(v.filter == 3);
    FactionStep(h, v, f, out, ClickOn({WindowOf(out, "prompts"), h2::kPartAct, 0, ActOf(*Lane(out), "sort")}), kFrame);
    CHECK(!v.byName);
    f.standings.clear(); // (a filter that passes no one says so)
    Describe(f, out);
    CHECK(out[static_cast<size_t>(WindowOf(out, "status"))].lists[0].empty == L"NO FACTIONS"); // (kWNobody: the pages' words short, OW 2358)
}
// The LOG's live objective: its place and SHOW ON MAP on its own entry's card alone, only with a place; LIVE and PAUSED are one place's word
void TheGoal()
{
    Facts f;
    f.words = English(), f.page = kLog, f.log = {{L"", L"Go there.", true, false}, {L"", L"Gone.", false, false}};
    f.goalPlace = L"Planet Manhattan", f.goalMap = true;
    std::vector<h2::Window> out;
    const auto card = [&] { return Describe(f, out), out[static_cast<size_t>(WindowOf(out, "log"))].cards[0]; };
    CHECK(card().verb.s == L"SHOW ON MAP" && card().fields.size() == 1 && card().fields[0].value.s == L"Planet Manhattan");
    int tab = 1;
    const auto map = [&](const Ins& in) {
        LogHand h;
        return LogStep(h, tab, f, out, in, kFrame).map;
    };
    CHECK(map(Held(kInGo)) && map(ClickOn({WindowOf(out, "log"), h2::kPartVerb, 0, 0})));
    f.goalMap = false; // (no place: no button, no press)
    CHECK(card().verb.s.empty() && !map(Held(kInGo)));
    f.goalMap = true, f.row = 1; // (another entry in hand)
    CHECK(card().verb.s.empty() && card().fields.empty() && !map(Held(kInGo)));
    f.row = 0, f.logDeath = true;
    CHECK(card().verb.s.empty() && !map(Held(kInGo)));
    f.logDeath = false, f.live = true;
    const auto says = [&] { return Describe(f, out), out[static_cast<size_t>(WindowOf(out, "place"))].facts.back().value.s; };
    CHECK(says() == L"LIVE");
    f.live = false, f.paused = true;
    CHECK(says() == L"PAUSED");
}
// The LOG's card of where the player is: what is known alone, the same on both tabs; its panels sized by what was counted at the open,
// not by the tab, the row or the places since; none in a death's log, whose buttons stand there
void WhereYouAre()
{
    Facts f;
    f.words = English(), f.page = kLog, f.log = {{L"", L"Go there.", true, false}};
    f.hereSystem = L"New York", f.listed = 30, f.places = 2;
    std::vector<h2::Window> out;
    const auto page = [&]() -> const h2::Window& { return Describe(f, out), out[static_cast<size_t>(WindowOf(out, "log"))]; };
    CHECK(page().lists[0].title.s.empty() && page().lists[0].tabs.size() == 2 && page().cards[0].name.s.empty()); // (the tab's word once: on the tab)
    CHECK(page().cards.size() == 2 && page().cards[1].name.s == L"New York" && page().cards[1].kind.s == L"SYSTEM" && page().cards[1].stats.empty());
    f.herePlace = L"Debris", f.shipName = L"Starflier", f.objective = L"Go there.", f.nearby = {{L"Fort Bush", L"STATION", L"2.0 km"}, {L"A", L"", L"3.0 km"}};
    const h2::WinCard c = page().cards[1];
    CHECK(c.name.s == L"Debris" && c.kind.s.find(L"ZONE") == 0 && c.stats.size() == 5 && c.stats[0].shownOf == L" OF 2" && c.stats[2].label == L"A" && c.stats[3].label == L"OBJECTIVE" && c.stats[3].apart && c.stats[4].label == L"SHIP" && c.stats[4].apart); // (the places, then the objective, then the ship: OW 2592; neither counted a place)
    const auto lines = [&] {
        std::vector<int> n;
        for (const h2::WinPane& q : page().panes)
            n.push_back(q.lines);
        return n;
    };
    const std::vector<int> was = lines();
    CHECK(was.size() == 3 && was[0] == 30 && was[2] >= 5);
    // (a place's kind apart from its name; how the page is laid out: h2_docklayout_test.cpp)
    CHECK(c.stats[1].label == L"Fort Bush" && c.stats[1].after.find(L"STATION") != std::wstring::npos && c.stats[2].after.empty());
    f.nearCount = 300; // (handed the nearest alone: the count says them all)
    CHECK(page().cards[1].stats[0].shownOf == L" OF 300" && lines() == was);
    f.log.clear(), f.logTab = 1, f.row = 0, f.nearby.clear();
    CHECK(lines() == was);
    f.logDeath = true;
    CHECK(page().cards.size() == 1 && page().panes.size() == 3 && page().panes[2].kind == h2::kPaneActs);
}
// A death's log that met a fault keeps its ways out, not in the first moment; it has no CLOSE
void TheDeathsFault()
{
    Facts f;
    f.words = English(), f.page = kLog, f.logDeath = true, f.fault = kWFaultRead;
    std::vector<h2::Window> out;
    Describe(f, out);
    const int at = WindowOf(out, "fault");
    CHECK(at >= 0 && out[static_cast<size_t>(at)].acts.size() == 3 && ActOf(out[static_cast<size_t>(at)], "close") < 0);
    LogHand h;
    CHECK(DeathPressed(h, f, out, Held(kInTake), Bit(kInTake), kFrame) == -1);
    h.deathAge = 10;
    CHECK(DeathPressed(h, f, out, Held(kInTake), Bit(kInTake), kFrame) == 1);
    CHECK(DeathPressed(h, f, out, ClickOn({at, h2::kPartAct, 0, 0}), 0, kFrame) == 0);
}
// Every action the game shows in a room is a tab the pad reaches, none told by its name or its place: the launch on Y and the repair on X in every
// room by what the game's button does, the others on what is left, then under the hand
void RoomsActions()
{
    Facts f;
    f.words = English(), f.page = kBar;
    for (int i = 0; i < kInputs; ++i)
        f.keys[i].glyph.Set(i);
    const auto tab = [&](const char* id, const wchar_t* word, int group, uint32_t does = 0) {
        h2::WinTab t;
        t.id = id, t.word = word, t.group = group, f.rooms.push_back(t), f.does.push_back(does);
    };
    // (a damaged ship on a modded base's pad: the repair stands before the launch, a mod's own before both)
    tab("Bar", L"BAR", 0), tab("A_MODS_OWN", L"HANGAR", 2), tab("R", L"REPAIR", 2, 12), tab("L", L"LAUNCH", 2, 4), tab("Log", L"LOG", 1), tab("THIRD", L"THIRD", 2, 2), tab("FOURTH", L"FOURTH", 2, 3);
    std::vector<RoomAct> acts = RoomActs(f);
    CHECK(acts.size() == 5 && acts[0].in == kInWhole && acts[1].tab == 2 && acts[1].in == kInTake && acts[2].tab == 3 && acts[2].in == kInGo && acts[3].in == kInputs && acts[4].in == kInputs);
    CHECK((RoomMore(f) == std::vector<int>{5, 6}));
    std::vector<h2::Window> out;
    DescribeBar(f, out);
    CHECK(ActOf(*Lane(out), "A_MODS_OWN") >= 0 && ActOf(*Lane(out), "L") >= 0 && ActOf(*Lane(out), "R") >= 0 && ActOf(*Lane(out), "THIRD") < 0 && ActOf(*Lane(out), "more") >= 0);
    BarHand h;
    const auto press = [&](Input i) {
        Ins in;
        in.pressed = Bit(i);
        return BarStep(h, f, out, in, 0.016f);
    };
    BarAsk a = press(kInTake);
    CHECK(a.room.ask == kAskRoom && a.room.index == 2);
    a = press(kInGo);
    CHECK(a.room.ask == kAskRoom && a.room.index == 3);
    // up to the two left, along them (which presses nothing), A gives the one in hand, down comes back
    CHECK(press(kInUp).room.ask == 0 && h.act == 0 && press(kInTheirs).room.ask == 0 && h.act == 1 && press(kInTheirs).room.ask == 0 && h.act == 1);
    f.act = RoomMore(f)[static_cast<size_t>(h.act)], out.clear(), DescribeBar(f, out);
    CHECK(ActOf(*Lane(out), "act") >= 0 && ActOf(*Lane(out), "more") < 0);
    a = press(kInTrade);
    CHECK(a.room.ask == kAskRoom && a.room.index == 6 && !a.talk);
    CHECK(press(kInDown).room.ask == 0 && h.act == -1);
    // the launch gone, nothing takes its button
    f.rooms.erase(f.rooms.begin() + 3), f.does.erase(f.does.begin() + 3), f.act = -1;
    acts = RoomActs(f);
    CHECK(std::none_of(acts.begin(), acts.end(), [](const RoomAct& o) { return o.in == kInGo; }) && press(kInGo).room.ask == 0);
}

// A REPAIR waiting for the server's answer: said, and no REPAIR to press
void TheRepairWaits()
{
    Facts f;
    f.words = English(), f.page = kRepair, f.ship.credits = 1000;
    f.mends = {{"hull", L"Hull", 0.5f, 100, true}};
    std::vector<h2::Window> out;
    MendHand h;
    Describe(f, out);
    CHECK(ActOf(*Lane(out), "repair") >= 0);
    f.sending = true;
    Describe(f, out);
    const h2::WinList& l = out[static_cast<size_t>(WindowOf(out, "repair"))].lists[0];
    CHECK(ActOf(*Lane(out), "repair") < 0 && l.cart.tone == h2::kToneQuiet && l.foot.s == L"WAITING FOR SERVER"); // (its word quiet: no button, h2_winparts.cpp CartButton)
    MendStep(h, f, out, Held(kInGo), kFrame);
    CHECK(h.pop == kPopNone);
    f.sending = false;
    MendStep(h, f, out, Ins(), kFrame), MendStep(h, f, out, Held(kInGo), kFrame);
    CHECK(h.pop == kPopAsk);
}
// The ship dealer's page: the choice is the game's own (the row in hand is the one its window has), BUY only where it would sell, what it comes
// to, and the keys on it
void TheShipDealer()
{
    Facts f;
    f.words = English(), f.page = kShips, f.ship.credits = 500000, f.row = 0;
    f.sale.read = true, f.sale.own = L"Starflier", f.sale.credits = 500000, f.sale.hull = 2000, f.sale.budget = 503000; // (and 1,000 of equipment: in the game's test, never in the cost)
    f.sale.offers = {{L"Patriot", L"Light Fighter", 7600, 0, L""}, {L"Rhino", L"Freighter", 9170, 0, L"NEEDS LEVEL 5"}};
    f.sale.may = true, f.sale.words = h2::PlainParas(L"A ship.");
    f.keys[kInTextDown].glyph.Set(1), f.keys[kInTheirs].glyph.Set(2);
    std::vector<h2::Window> out;
    Describe(f, out);
    const int at = WindowOf(out, "ships");
    CHECK(at >= 0 && out[static_cast<size_t>(at)].panes.size() == 5 && ActOf(*Lane(out), "buy") >= 0);
    const h2::WinCard& deal = out[static_cast<size_t>(at)].cards[1];
    CHECK(deal.stats.size() == kShipDealLines && deal.stats[0].value.s == L"$7,600" && deal.stats[1].value.s == L"-$2,000" && deal.stats[2].value.s == L"$5,600" && deal.stats[3].value.s == L"$494,400" && deal.stats[4].value.s == L"$1,000" && deal.verb.s == L"BUY");
    // (whose numbers it is against: in the heading, or under it where the name is too long for one)
    CHECK(out[static_cast<size_t>(at)].cards[2].name.s == L"VS. STARFLIER" && out[static_cast<size_t>(at)].cards[2].kind.s.empty());
    f.sale.own = L"A Mod's Very Long Ship Name";
    Describe(f, out);
    CHECK(out[static_cast<size_t>(at)].cards[2].name.s == L"COMPARE" && out[static_cast<size_t>(at)].cards[2].kind.s == f.sale.own);
    ShipHand h;
    CHECK(ShipStep(h, f, out, Held(kInTrade), kFrame).buy);
    CHECK(ShipStep(h, f, out, Ins(), kFrame).ship == -1 && ShipStep(h, f, out, Held(kInDown), kFrame).ship == 1);
    ShipStep(h, f, out, Ins(), kFrame);
    CHECK(ShipStep(h, f, out, Held(kInUp), kFrame).ship == -1); // (the first: no choice asked of the game again)
    CHECK(ShipStep(h, f, out, ClickOn({at, h2::kPartRow, 0, 1}), kFrame).ship == 1);
    // the right stick is the ship's; left and right scroll its words, from the top for another ship
    ShipStep(h, f, out, Ins(), kFrame);
    ShipStep(h, f, out, Held(kInTextDown), kFrame);
    CHECK(h.text == 0);
    ShipStep(h, f, out, Held(kInTheirs), kFrame);
    CHECK(h.text == kShipTextBy);
    f.row = 1, f.sale.may = false;
    Describe(f, out);
    CHECK(ActOf(*Lane(out), "buy") < 0 && out[static_cast<size_t>(at)].cards[1].verb.s.empty() && out[static_cast<size_t>(at)].cards[1].said.s == L"NEEDS LEVEL 5");
    CHECK(!ShipStep(h, f, out, Held(kInTrade), kFrame).buy && h.text == 0);
    CHECK(ShipStep(h, f, out, Held(kInClose), kFrame).close);
    // nothing chosen, nothing read: the page stands, says no empty list, asks nothing
    f.row = -1, f.sale.offers.clear(), f.sale.read = false;
    Describe(f, out);
    CHECK(out[static_cast<size_t>(at)].lists[0].empty.empty() && out[static_cast<size_t>(at)].cards[1].stats.size() == 1);
    CHECK(ShipStep(h, f, out, Held(kInDown), kFrame).ship == -1);
}
// What a click does something on (SELECT, the cursor's pull) and what the pointer marks: rows on every page, nothing for a hidden cursor
void ThePointer()
{
    Facts f;
    f.words = English(), f.page = kLog, f.log = {{L"", L"A", false, false}, {L"", L"B", false, false}};
    std::vector<h2::Window> out;
    Describe(f, out);
    const int log = WindowOf(out, "log");
    CHECK(!ClickDoes(f, out, {}) && !ClickDoes(f, out, {log, h2::kPartCard, 0, 0}));
    CHECK(!ClickDoes(f, out, {log, h2::kPartRow, 0, 0}) && ClickDoes(f, out, {log, h2::kPartRow, 0, 1}));      // (the row in hand already)
    CHECK(!ClickDoes(f, out, {log, h2::kPartFilter, 0, 0}) && ClickDoes(f, out, {log, h2::kPartFilter, 0, 1})); // (the tab that stands)
    const h2::WinHit row{log, h2::kPartRow, 0, 1};
    LightPointed(out, row, false, false);
    CHECK(out[static_cast<size_t>(log)].pointed == h2::WinSubject(row));
    LightPointed(out, row, false, true);
    CHECK(out[static_cast<size_t>(log)].pointed == 0);
}
// The map's: the hand is on the map, in its list or in its layers; a place walked to is shown, A is its press; a base is gone to at once by
// a click, a place by the second one; the wheel moves the list alone; B goes back to the map, the info card takes the whole hand
void TheMap()
{
    Facts f;
    f.words = English(), f.page = kMap;
    MapPage& p = f.map;
    p.stands[kMapPlaces] = p.stands[kMapBases] = p.stands[kMapRoute] = true, p.tab = kMapPlaces;
    for (int i = 0; i < 3; ++i)
        p.rows.emplace_back(), p.rows.back().id = std::to_string(i), p.rows.back().name.s = L"Fort Bush";
    p.layers.resize(4), p.layers[0].head = true, p.layers[0].name.s = L"LAYERS", p.layers[2].marks = h2::kMarkLocked;
    std::vector<h2::Window> out;
    Describe(f, out);
    const int list = WindowOf(out, "map"), layers = WindowOf(out, "layers");
    CHECK(list >= 0 && layers >= 0);
    MapHand h;
    h.tab = kMapPlaces;
    auto press = [&](Input i) {
        const MendAsk a = MapStep(h, f, out, Held(i), kFrame);
        MapStep(h, f, out, Ins(), kFrame);
        return a;
    };
    CHECK(press(kInYours).look == 0 && h.side == kMapList);
    CHECK(press(kInDown).look == 1 && press(kInTrade).go == 1);
    press(kInClose);
    CHECK(h.side == kMapCanvas);
    press(kInTheirs);
    CHECK(h.side == kMapLayers && h.layer == 1);
    press(kInDown);
    CHECK(h.layer == 3 && press(kInTrade).layer == 3); // (a layer with nothing in it is passed over)
    press(kInYours);
    CHECK(h.side == kMapCanvas);
    Ins in;
    in.click = true, in.at = {list, h2::kPartRow, 0, 2};
    MendAsk a = MapStep(h, f, out, in, kFrame);
    CHECK(a.look == 2 && a.go == -1);
    a = MapStep(h, f, out, in, kFrame);
    CHECK(a.go == 2);
    h.tab = p.tab = kMapBases;
    CHECK(MapStep(h, f, out, in, kFrame).go == 2);
    // (the legend: by its box, or brought by the political layer; there too a press closes it, and the next time the layer brings it again)
    MapHand m;
    CHECK(!LegendStands(m));
    LegendLayer(m, true);
    CHECK(LegendStands(m));
    LegendPress(m), LegendLayer(m, true);
    CHECK(!LegendStands(m));
    LegendPress(m);
    CHECK(LegendStands(m));
    LegendPress(m), LegendLayer(m, false);
    CHECK(!LegendStands(m));
    LegendLayer(m, true);
    CHECK(LegendStands(m));
    LegendLayer(m, false), LegendPress(m), LegendLayer(m, true), LegendLayer(m, false); // (asked for on another layer: it stays)
    CHECK(LegendStands(m));
    in.click = false, in.wheel = 1;
    MapStep(h, f, out, in, kFrame);
    CHECK(h.top == 2 && h.m.row == 2);
    h.side = kMapList;
    press(kInGo); // (Y sorts, OW 2439)
    CHECK(h.sort == kMapByFaction && h.m.row == 0 && h.top < 0);
    CHECK(press(kInTake).mark == -1); // (a row no waypoint can be set on: a stop of the mission's)
    p.mark = kWSetWaypoint;
    press(kInDown);
    CHECK(press(kInTake).mark == 1); // (X, R on the keys: a waypoint there, or the one there away)
    // what cannot be done is not said (21 Dec 2026: "it doesn't show me buttons I shouldn't be able to press"): the row's keys, the right button, the layers
    CHECK(MarkWord(false, true, false) == kWSetWaypoint && MarkWord(false, false, false) == 0 && MarkWord(true, false, true) == kWRemoveWaypoint && MarkWord(true, true, false) == 0);
    CHECK(MapGoWord(kMapPlaces, true, true) == kWSetRoute && MapGoWord(kMapPlaces, true, false) == kWShowOnMap && MapGoWord(kMapRoute, true, true) == kWShowOnMap && MapGoWord(kMapRoute, false, true) == 0);
    {
        Facts q = f;
        MapPage& mp = q.map;
        std::vector<h2::Window> say;
        auto says = [&](Word word) {
            say.clear(), Describe(q, say);
            for (const h2::Window& v : say)
                for (const h2::WinAct& x : v.acts)
                    if (x.word == (*q.words)[word])
                        return true;
            return false;
        };
        mp.side = kMapCanvas, mp.right = 0, mp.picked = false;
        CHECK(says(kWClose));
        mp.mission = {{"native:2", L"CONTINUE", h2::Binding()}, {"native:3", L"ABORT MISSION", h2::Binding()}}, mp.onward = "native:2"; // (a briefing's map: the key that closes it says so)
        CHECK(!says(kWClose) && std::any_of(say.back().acts.begin(), say.back().acts.end(), [](const h2::WinAct& x) { return x.id == "close" && x.word == L"CONTINUE"; }));
        // (... and so does the button itself, alone)
        CHECK(!says(kWClose) && say.front().acts.size() == 2);
        if (say.front().acts.size() == 2)
            CHECK(say.front().acts[0].key.key == q.keys[kInClose].key && say.front().acts[0].key.glyph == q.keys[kInClose].glyph && !say.front().acts[1].key.key.Has());
        mp.mission.clear(), mp.onward.clear();
        CHECK(!says(kWSetWaypoint) && says(kWZoom));
        mp.right = kWSetWaypoint;
        CHECK(says(kWSetWaypoint));
        mp.universe = true;
        CHECK(!says(kWSetWaypoint) && !says(kWZoom));
        mp.side = kMapList, mp.go = 0, mp.mark = 0;
        CHECK(!says(kWSetWaypoint) && !says(kWSetRoute) && !says(kWShowOnMap));
        mp.layersMost = 14; // (its panel stands by all of them, whatever stands)
        say.clear(), Describe(q, say);
        CHECK(say[static_cast<size_t>(WindowOf(say, "layers"))].panes[0].lines == 14);
    }
    // what it opens on (21 Dec 2026): the objectives in space and at a launch's briefing
    CHECK(MapOpensOn(false, false, true) == kMapRoute && MapOpensOn(true, true, true) == kMapRoute && MapOpensOn(true, true, false) == kMapRoute);
    CHECK(MapOpensOn(false, false, false) == kMapPlaces && MapOpensOn(true, false, true) == kMapBases);
    p.stands[kMapRoute] = false; // (a tab with nothing to list is passed over)
    press(kInTheirs);
    CHECK(h.tab == kMapPlaces);
    p.picked = h.info = true;
    press(kInDown);
    CHECK(h.info && h.tab == kMapPlaces);
    CHECK(!press(kInClose).close && !h.info);
}
} // namespace

// the bar: a story person with no faction (Jun'ko Zane, the maintainer's test of 21 Dec 2026) is a person like the others: named by no YOU,
// hovered she has TALK, and Enter / A talks to her; the player's own has neither
static void ThePeople()
{
    auto w = std::make_shared<Words>();
    w->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& s) { return s; });
    Facts f;
    f.page = kBar, f.words = w;
    for (const wchar_t* name : {L"Jun'ko Zane", L"Trent"})
    {
        Person p;
        p.id = f.people.empty() ? "juni" : "trent", p.name = name, p.player = !f.people.empty();
        p.box = {100, 100, 200, 300};
        f.people.push_back(p);
    }
    auto talk = [&] {
        std::vector<h2::Window> out;
        Describe(f, out);
        for (const h2::Window& win : out)
            for (const h2::WinAct& a : win.acts)
                if (a.id == "talk")
                    return true;
        return false;
    };
    auto you = [&](size_t row) {
        std::vector<h2::Window> out;
        Describe(f, out);
        for (const h2::Window& win : out)
            if (win.id == "people" && row < win.lists[0].rows.size())
                return win.lists[0].rows[row].sub.s == (*w)[kWYou];
        return false;
    };
    CHECK(!you(0) && you(1));
    { // a talk begins: the cards stay for its half second, and no longer
        BarHand t;
        CHECK(!t.Talks());
        t.clock = 3, t.talk = 3;
        CHECK(t.Talks());
        t.clock = 3.4f;
        CHECK(t.Talks());
        t.clock = 3.6f;
        CHECK(!t.Talks() && !BarHand().Talks());
    }
    BarHand h;
    f.row = -1;
    CHECK(!talk()); // (no one hovered yet)
    f.row = BarFollow(h, 0, false, 2); // the mouse in the room hovers her
    CHECK(f.row == 0 && talk());
    const BarAsk a = BarStep(h, f, Windows(), Held(kInTrade), kFrame);
    CHECK(a.hover && a.talk && h.row == 0);
    f.row = 1;
    CHECK(!talk());
}
void Test_h2_dockhand()
{
    TheMap();
    ThePeople();
    WhoseAIsIt();
    TheCursorsPrompts();
    ThePictureWhole();
    UnderAQuestion();
    TheAcceptPressed();
    TheRefusalsCard();
    TheSmallRules();
    ThePricesFoot();
    TheFactions();
    TheGoal();
    WhereYouAre();
    TheDeathsFault();
    TheRepairWaits();
    RoomsActions();
    TheShipDealer();
    ThePointer();
    ATapPicks();
    Amounts();
    PickOpens();
    TheOnePressAndThePopUp();
    Mouse();
    StaysOnItsThing();
    ThePurse();
    OnePressOneAnswer();
    TheShoulders();
}
