// The dealers' two pages - the commodity market, the equipment dealer -: what they show read again when it changed, what a press asks
// for, the cart's one checkout (core\game\screens\fit_direct.h) and the ship shown in the room (h2_dockcam.h), fed every frame
// (h2_dockstate.h; what a press does: h2_dockhand.h; what is drawn: h2_dockfill.h).
#include "h2_dockstate.h"

#include "h2/h2_frame.h" // Hash
#include "nnstrip.h"
#include "ui/hud_rows.h"
#include "game/screens/fit_direct.h"
#include "h2_reads.h" // HudSec
#include "hud2.h"

namespace h2dock
{
namespace
{
constexpr u32 kReadMs = 100;    // how often what the facts stand on is looked at
constexpr u32 kAnswerMs = dealers::kAnswerMs; // the longest the checkout waits for the server's answer before the next may go
fitplan::Plan g_whole; // what the checkout out now comes to
} // namespace

// ---- the facts, when they changed
Stamp StampNow()
{
    Stamp s;
    s.base = dealers::Base(), s.ship = dealers::ShipArch(), s.cash = dealers::Cash(), s.level = dealers::Level(), s.filter = g.hand.filter, s.standing = dealers::Standing();
    h2::Hash h;
    for (const dealers::Desc& d : dealers::Held())
        h.I(d.id).I(d.arch).I(d.count).I(d.mounted ? 1 : 0).F(d.health);
    s.held = h.h;
    return s;
}
bool Same(const Basket& a, const Basket& b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Pick& x, const Pick& y) { return x.id == y.id && x.count == y.count && x.placed == y.placed && x.hp == y.hp; });
}
namespace
{
// the cart in the checkout's own terms
std::vector<fitplan::Ask> Asks(const std::vector<CartAsk>& cart)
{
    std::vector<fitplan::Ask> asks;
    for (const CartAsk& a : cart)
        asks.push_back({a.what == kAskBuy ? fitplan::Do::kBuy : a.what == kAskSell ? fitplan::Do::kSell : fitplan::Do::kPut, a.thing, a.count, a.hp});
    return asks;
}
// why the checkout refused the cart, in the page's words (a level's or a standing's refusal in the game's)
std::wstring NoWords(const fitplan::Plan& p, const std::vector<fitplan::Ask>& asks)
{
    const Words& w = PageWords();
    const u32 arch = p.ask >= 0 && asks[static_cast<size_t>(p.ask)].what == fitplan::Do::kBuy ? dealers::C().good2arch(asks[static_cast<size_t>(p.ask)].thing) : 0;
    switch (p.no)
    {
    case fitplan::kNoMoney:
        return w[kWNoCredits];
    case fitplan::kNoRoom:
        return w[kWNoRoom];
    case fitplan::kRefused:
        return WhyNot(arch ? static_cast<int>(p.need) : 0, arch ? 0 : static_cast<int>(p.need), arch);
    case fitplan::kNotReady:
        return w[kWNoCheckout];
    case fitplan::kTwice:
        return w[kWTwice];
    case fitplan::kTooMany:
        return w[kWTooMany];
    case fitplan::kNoSuchPlace:
        return w[kWNoHardpoint];
    case fitplan::kWrongType:
        return w[kWDoesNotFit];
    case fitplan::kPlaceAsked:
        return w[kWNoPlace];
    default:
        return w[kWGone]; // (kGone)
    }
}
// ... and as the cart's verdict (h2_dockplace.h Judged)
Refusal NoOf(const fitplan::Plan& p, const std::vector<CartAsk>& cart, const std::vector<fitplan::Ask>& asks)
{
    Refusal r;
    r.on = p.no != fitplan::kGo;
    if (!r.on)
        return r;
    r.pick = p.ask >= 0 && p.ask < static_cast<int>(cart.size()) ? cart[static_cast<size_t>(p.ask)].pick : -1;
    r.fit = p.no == fitplan::kNoMoney ? kNeedsMoney : p.no == fitplan::kNoRoom ? kNoHoldRoom : kCheckout;
    r.need = p.need, r.words = NoWords(p, asks);
    if (p.no == fitplan::kNoRoom && p.item)
        r.about = KeyOf(kYours, std::to_string(p.item));
    return r;
}
} // namespace
void HandToFacts()
{
    Facts& f = g.facts;
    const Hand& h = g.hand;
    f.side = h.side, f.row = h.row[h.side], f.rest = h.row[1 - h.side], f.scroll[0] = h.scroll[0], f.scroll[1] = h.scroll[1];
    // what the checkout of this cart would leave (Facts::charged): only when the basket's own rule says it fits; weighed again when
    // the basket moved or the facts were read again (the read's stamp moved: the credits, the hold, what is held; the checkout reads
    // the game's lists, stock too: not each frame). Kept in the page's state: a page opened or closed starts with none
    const bool again = !Same(f.basket, h.basket) || g.chargedRead != g.reads;
    f.basket = h.basket, f.pop = h.pop, f.popScroll = h.popScroll, f.choose = h.place, f.whole = h.whole, f.prices = h.prices, f.priceTop = h.priceTop;
    if (!again)
        return;
    g.chargedRead = g.reads, f.charged = -1, f.cartNo = {};
    if (!f.basket.empty())
        if (const Plan b = Weigh(f.items, f.ship, f.basket); b.fits)
            if (const std::vector<CartAsk> cart = CartAsks(f.items, f.basket, b); !cart.empty())
            {
                const std::vector<fitplan::Ask> asks = Asks(cart);
                const fitplan::Plan p = fitdirect::Weigh(asks, g.page == kMarket);
                if (!p.no)
                    f.charged = p.credits;
                else
                    f.cartNo = NoOf(p, cart, asks), Log("hud2 dock: the checkout would refuse this cart (no %d, its ask %d, need %lld): its verdict", static_cast<int>(p.no), p.ask, p.need);
            }
}
// your side as the cart leaves it, the hand back on its thing (a row may have moved, or be gone)
void Rows()
{
    const std::vector<Good>& l = g.facts.goods[g.hand.side];
    const std::string was = g.hand.row[g.hand.side] < static_cast<int>(l.size()) ? l[static_cast<size_t>(g.hand.row[g.hand.side])].id : "";
    HandToFacts(), CartRows(g.facts);
    Settle(g.hand, g.facts, was);
    HandToFacts();
}
namespace
{
// what is held now that was not when the page opened: NEW (the confirm's purchases)
void Fresh()
{
    g.facts.fresh.clear();
    for (const dealers::Desc& d : dealers::Held())
        if (std::find(g.before.begin(), g.before.end(), d.id) == g.before.end())
            g.facts.fresh.push_back(std::to_string(d.id));
}
} // namespace
void Say()
{
    if (!g.said.empty())
        g.facts.card.said = {g.said, h2::kToneBad};
}
// the lists and the row in hand's card again (`was`: the thing in hand)
void ReadAll()
{
    const std::vector<Good>& l = g.facts.goods[g.hand.side];
    const std::string was = g.facts.side == g.hand.side && g.facts.row < static_cast<int>(l.size()) ? l[static_cast<size_t>(g.facts.row)].id : "";
    const std::wstring name = g.facts.card.name.s;
    g.reads = g.reads + 1 ? g.reads + 1 : 1; // (a new read: the checkout's sum weighed again on it, once)
    ReadLists(g.facts, g.page, g.hand.filter);
    ReadBasket(g.facts, g.page);
    Fresh();
    HandToFacts(), CartRows(g.facts);
    Settle(g.hand, g.facts, was);
    HandToFacts();
    ReadCard(g.facts);
    BasketCard(g.facts);
    if (g.drawn && g.facts.card.name.s != name) // (another thing in hand: its card a part a frame)
        g.parts = 1;
    Say();
}
// what they stand on looked at; true: they were read again. Every frame while the checkout waits for its answers (WholeStep
// asks fit_direct.h Settled), else every kReadMs
bool Refresh(u32 now)
{
    if (!g.whole && g.readAt && now - g.readAt < kReadMs && g.stamp.filter == g.hand.filter)
        return false;
    const bool first = !g.readAt;
    g.readAt = now | 1;
    const Stamp s = StampNow();
    const bool other = first || !(s == g.stamp);
    const bool rooms = ReadRooms(g.facts), names = g.page == kEquipment && ReadNames(g.facts);
    if (other)
        g.stamp = s, ReadAll();
    else if (names)
        BasketCard(g.facts), Say();
    return other || rooms || names;
}

// ---- what a press asked for
namespace
{
// THE checkout: the whole cart, every call in this frame, or none (core\game\screens\fit_direct.h; at the trader its goods), with
// the places the player chose and, for a gun with none, the one the game's window would take (h2_dockplace.h CartAsks); its
// answers come over the next frames (WholeStep). Refused: the cart stays as it is, the reason on the card
void Whole(int, u32 now)
{
    const std::vector<CartAsk> cart = CartAsks(g.facts.items, g.hand.basket, Weigh(g.facts.items, g.facts.ship, g.hand.basket));
    if (cart.empty()) // (a gun with no hardpoint free for it: nothing of the cart goes)
    {
        g.said = PageWords()[kWStopped];
        return Log("hud2 dock: the checkout of a cart of %u pick(s) was refused before it was asked: a thing in it has no place", static_cast<unsigned>(g.hand.basket.size()));
    }
    const std::vector<fitplan::Ask> asks = Asks(cart);
    g_whole = fitdirect::Checkout(asks, g.page == kMarket);
    if (g_whole.no == fitplan::kGo)
        return g.whole = true, g.wholeAt = now, g.said.clear(), void();
    g.said = NoWords(g_whole, asks);
    Log("hud2 dock: the checkout of %u thing(s) was refused, nothing sent (no %d, its ask %d, need %lld)", static_cast<unsigned>(asks.size()), static_cast<int>(g_whole.no), g_whole.ask,
        g_whole.need);
}
// A press whose call met the game's own bad memory is refused, said once, and the page stands with its fault line until its CLOSE (Faulted).
// (dealers.cpp reads what a purchase's good and money and a sale need before the first call that gives or takes: a fault before
// it has moved nothing. Later reads stand behind those calls: a launcher's free rounds, the weapon groups, a mount's steps;
// a fault there leaves what was sent, the good paid for and the free rounds or the group missing)
bool Safe(void (*press)(int, u32), int count, u32 now)
{
    __try
    {
        if (g.testFault == kTestFaultPress) // (TEST ONLY `hud2 core dock fault press`: the game's bad memory, as a real one)
            g.testFault = 0, RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
        return press(count, now), true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}
bool Pressed(void (*press)(int, u32), const char* what, u32 now)
{
    if (Safe(press, 1, now))
        return true;
    Log("FATAL: hud2 dock: a bad read as %s was pressed; the page stands with its fault line", what);
    return Faulted(kWFaultPress), false;
}
} // namespace
// true: the page is still open
bool Do(const Asked& a, u32 now)
{
    if (a.ask == kAskClose)
        return uisound::Play(uisound::kSwish), Close("its CLOSE"), false; // (as every page's: h2_dock.cpp PageFrame)
    if (a.ask == kAskRoom)
    {
        // (the tab pressed is the page's: its row may leave the room's actions out (PageSpec::roomActs), so the word is found by its
        // label, word and group (a Neural Net tab has no label), never by the index into the game's whole strip)
        std::vector<nnstrip::Word> words;
        nnstrip::Words(words);
        if (a.index < 0 || a.index >= static_cast<int>(g.facts.rooms.size()))
            return true;
        const h2::WinTab& tab = g.facts.rooms[static_cast<size_t>(a.index)];
        const auto w = std::find_if(words.begin(), words.end(), [&](const nnstrip::Word& x) { return x.label == tab.id && x.word == tab.word && x.group == tab.group; });
        if (w == words.end() || w->here)
            return true;
        // (another room asked from a page standing over a dealer's kept basket: the dealer's page comes back with its leave question,
        // asked once (h2_dockhand.h Leave), its LEAVE going to the same room; nothing is dropped unasked)
        if (!Holds(g.page) && w->group == 0 && Holds(g.keptPage) && KeptHere() && !g.hand.basket.empty())
        {
            const int back = g.keptPage;
            Log("hud2 dock: another room asked over a kept basket: the %s page asks first", back == kMarket ? "trader's" : "equipment dealer's");
            Close("back to the kept basket's page");
            Open(back, true);
            g.facts.page = back;
            ReadRooms(g.facts);
            Asked out;
            out.ask = kAskRoom, out.index = -1;
            for (size_t i = 0; i < g.facts.rooms.size(); ++i)
                if (g.facts.rooms[i].id == w->label && g.facts.rooms[i].word == w->word && g.facts.rooms[i].group == w->group)
                    out.index = static_cast<int>(i);
            if (out.index < 0)
                out.ask = kAskNone, out.index = 0;
            Leave(g.hand, out);
            return true;
        }
        // (a room or one of its actions: what stood here is left, the page under a Neural Net one too. A window of the Neural Net's own: its
        // door closes or keeps the page, Take)
        if (w->tab < 0)
            Close(w->group == 0 ? "another room" : "one of the room's actions"), ForgetKept();
        nnstrip::PressWord(*w);
        return g.page != kNoPage;
    }
    if (a.ask == kAskConfirm) // (every check before the first call: a basket that does not fit is never begun; fit_direct checks again)
    {
        if (g.hand.basket.empty() || !Weigh(g.facts.items, g.facts.ship, g.hand.basket).fits)
            return g.said = PageWords()[kWStopped], true;
        g.then = Asked(), g.then.ask = a.then, g.then.index = a.index;
        return Pressed(Whole, "CHECKOUT", now);
    }
    return true;
}
// The checkout answered: what it came to stands in the player's list (fit_direct.h Settled): the cart is empty, the hand on the
// first new thing, and the leave it was asked on. No such answer within kAnswerMs: it may have gone; the cart is
// emptied (never sent twice), said so. True: the page is still open
bool WholeStep(u32 now)
{
    if (!g.whole)
        return true;
    const Answer answer = CheckoutAnswer(fitdirect::Settled(g_whole), now, g.wholeAt, kAnswerMs, g.hand.basket);
    if (answer == Answer::kWaits)
        return true;
    const bool settled = answer == Answer::kDone;
    g.whole = false, g.readAt = 0;
    const Asked then = g.then;
    g.then = Asked();
    if (!settled)
        g.said = PageWords()[kWMayHaveGone];
    Log("hud2 dock: the checkout %s", settled ? "is done" : "was sent but did not come to what it should: the cart is emptied, the hold and the credits are read again");
    if (settled && !g.facts.fresh.empty())
        for (size_t i = 0; i < g.facts.goods[kYours].size(); ++i)
            if (g.facts.goods[kYours][i].id == g.facts.fresh.front())
            {
                Go(g.hand, kYours, static_cast<int>(i));
                break;
            }
    return !settled || then.ask == kAskNone || Do(then, now);
}

// ---- the ship in the room
// The dealers' camera told what is in hand, every frame the page stands with something that has a place on the ship (h2_dockcam.h
// Feed; a frame without it brings the camera home). The window: what the folded card leaves free as last drawn; the card opened
// whole draws none, and the camera keeps the one it had (on this screen size), but not the player's hand: the right stick scrolls
// that card's text (h2_dockhand.h Whole), so it turns nothing then and no right press begins a turn (Ask::hand). What is being placed
// breathes with its row (h2_window.h PlacingBreath, the model's clock and the motion setting as HUD 2 has them), never under the
// considered item's resting 60 %
void FeedCamera()
{
    Shown3d s;
    if (!HandOnShip(hud2::HudSec(), hudrows::g.skinMotion == 0, s))
        return;
    const int w = fl::ScreenWidth(), h = fl::ScreenHeight();
    if (w != g.viewW || h != g.viewH)
        g.view = {}, g.viewW = w, g.viewH = h;
    const dockcam::Window drawn = {s.x0, s.y0, s.x1, s.y1};
    if (drawn.ok())
        g.view = drawn;
    if (!g.view.ok())
        return;
    h2dockcam::Ask a;
    a.hardpoint = s.hardpoint, a.item = s.item, a.window = g.view, a.notches = s.notches, a.hand = !g.hand.whole;
    a.paint = s.placing ? 0.6f + 0.4f * s.breath : -1.0f;
    h2dockcam::Feed(a);
}

bool HandOnShip(double t, bool moves, Shown3d& out)
{
    const Facts& f = g.facts;
    const Good* const hand = g.stands && f.page == kEquipment ? dockdetail::InHand(f) : nullptr;
    out = {};
    if (!hand)
        return false;
    const std::string key = dockdetail::KeyOfRow(f.side, *hand);
    const Item* const it = dockdetail::ItemOf(f, key);
    if (!dockdetail::OnShip(f))
        return false;
    if (h2game::Box b; h2game::WindowBox(h2::kPartView, 0, -1, b))
        out.x0 = b.x0, out.y0 = b.y0, out.x1 = b.x1, out.y1 = b.y1;
    out.notches = g.notches;
    out.hardpoint = hand->hp;
    if (f.choose.on)
    {
        out.placing = true, out.breath = h2::PlacingBreath(t, moves);
        out.hardpoint = f.choose.at >= 0 && f.choose.at < static_cast<int>(f.spots.size()) ? f.spots[static_cast<size_t>(f.choose.at)].hp : std::string();
    }
    else if (it && out.hardpoint.empty() && hand->pick < 0 && !hand->down) // (where a press would put it unasked)
    {
        const std::vector<Spot> spots = SpotsFor(f.items, f.ship, f.basket, key, -1);
        for (const Spot& s : spots)
            if (s.suggested && s.fit == kFits)
                out.hardpoint = s.hp;
    }
    out.hardpoint = equiprules::Lower(out.hardpoint);
    if (it && !out.hardpoint.empty() && !(it->side == kYours && mountrules::NameCompare(it->hp, out.hardpoint) == 0))
    {
        const u32 id = static_cast<u32>(strtoul(key.c_str() + 1, nullptr, 10));
        out.item = it->side == kTheirs ? dealers::C().good2arch(id) : 0;
        if (it->side == kYours)
            for (const dealers::Desc& d : dealers::Held())
                out.item = d.id == id ? d.arch : out.item;
    }
    return true;
}
} // namespace h2dock
