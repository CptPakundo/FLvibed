// The trade between two players in space, over the flight that goes on: a live page of h2_menus.cpp's driver (h2_menukinds.h Page::Panels). The
// game's window stands out of sight and keeps the trade - every check, every word to the server is its own controls' (core\game\screens\
// trade_screen.h) -; how it looks: pages\menus\trade_fill.h.
// A click puts a thing in hand, the second one or the verb's plate moves it, as on the docked pages; more than one asks how many in the question
// box. The pad has A, B, X, Y and the D-pad here, the ship every other button.
// Against being cheated: what the other one offers is remembered as the player accepts. Any change of it takes the acceptance back (the game's
// own rule, 0x4C3910); the page says so and marks each row that is not what he accepted, gone ones too, until he moves or accepts again. And
// ACCEPT takes no press in the first second after a change. The memory is the window's (tradescreen::Visit): a read that fails or a page that
// covers it loses none of it, another window or a closed one starts anew.
#include "clock.h"
#include "dimouse.h"
#include "flexe.h"
#include "game/gamekeys.h"
#include "game/baseinfo.h"
#include "game/dealers.h"
#include "game/events.h"
#include "game/fl.h"
#include "game/hudinfo.h"
#include "game/screens/trade_screen.h"
#include "h2_dockhand.h"
#include "h2_dockread.h"
#include "h2_game.h"
#include "h2_menukinds.h"
#include "h2_menus.h"
#include "h2_pics.h"
#include "h2_playerink.h"
#include "h2_reads.h" // (the game's colours)
#include "hud2.h"
#include "log.h"
#include "pages/menus/trade_fill.h"
#include "pages/page.h"
#include "pages/page_view.h"
#include "pages/pagelist.h"
#include "ui/glyphs.h"
#include "ui/uikit.h"
#include "ui/views.h"

#include <windows.h>

#include <algorithm>
#include <map>
#include <sstream>
#include <utility>
#include <vector>

namespace h2menus
{
namespace
{
using tradescreen::Item;
using tradescreen::Model;
using tradescreen::Picked;

constexpr tradescreen::Side kGame[tradefill::kSides] = {tradescreen::kCargo, tradescreen::kMine, tradescreen::kTheirs}; // (the page's order, left to right)
constexpr ULONGLONG kLookMs = 1000; // after a change of the other one's offer ACCEPT waits so long: a press already on its way is none of it
constexpr ULONGLONG kBlindMs = 500; // a window that cannot be read stays as read last so long, and takes no press; then it is the game's
constexpr float kSaidS = 4;         // a refusal's line
constexpr float kCardS = 0.5f;      // the card in hand read again
constexpr int kLines = 4;           // the card's words, a press of Y
uikit::Input g_input;               // (the pad and the pointer; its reader is made once and kept)
bool g_inputMade = false;

constexpr ULONGLONG kKnownMs = 500;
enum class Box
{
    None,
    Many,   // how many of the one in hand
    Nothing, // he gives something for nothing
    End      // he ends a trade with something offered, by either side
};
struct KeyDown
{
    int vk;
    bool again; // the key's own repeat
};
struct State
{
    u32 root = 0;
    unsigned visit = 0;   // (tradescreen::Visit)
    Model m;              // as read last
    ULONGLONG readAt = 0; // ... and when
    mpgroup::Player known; // the other one, as far as his ship says, and when that was asked
    ULONGLONG knownAt = 0;
    std::vector<Item> shown[tradefill::kSides]; // as the rows stand (theirs: the gone ones after them)
    std::vector<tradefill::Row> rows[tradefill::kSides];
    int focus[tradefill::kSides] = {0, 0, 0}, side = tradefill::kCargo, lit = -1;
    float scroll[tradefill::kSides] = {-1, -1, -1};
    h2dock::Clicks clicks;
    float clock = 0;
    // the card in hand
    h2::WinCard card;
    Item of;
    float cardAge = 0;
    int first = 0;
    std::wstring said;
    float saidFor = 0;
    Box box = Box::None;
    // how many
    int many = 0, most = 0, step = 1;
    bool typing = false;
    bool money = false;
    // what he accepted
    std::vector<Item> seen;
    bool accepted = false, held = false, changed = false; // as the window said last; `seen` is what he accepted; it is not that any more
    ULONGLONG theirsAt = 0;                               // when their offer changed last
    bool touched = false;                                 // ... the player's own press took the acceptance back
    bool settled = false, pad = false, walks = false;     // (walks: the keys have the focus, until the mouse moves)
    std::vector<KeyDown> keys;
    std::vector<int> down;
    h2::WinHit hover;
    bool hovers = false, pressing = false, button = true; // (button: held as the page came, so no press of it)
    float mx = -1, my = -1;
    bool dir[4] = {};
    pageinput::RepeatState walk[2];
    int page = -1, boxAt = -1; // which of the windows drawn
    int wheel = 0;             // TEST ONLY
} s;

std::wstring NameOf(u32 arch)
{
    static std::map<u32, std::wstring> names;
    auto it = names.find(arch);
    if (it == names.end())
        it = names.emplace(arch, arch ? hudinfo::EquipName(arch) : L"CREDITS").first;
    return it->second;
}
void Say(const wchar_t* line) { s.said = line, s.saidFor = kSaidS; }
tradefill::Row RowOf(const Item& e)
{
    tradefill::Row r;
    r.id = std::to_string(e.arch) + ":" + std::to_string(e.id), r.name = NameOf(e.arch), r.money = !e.arch;
    r.sub = e.arch ? h2dock::ThingKind(e.arch) : L"", r.pic = e.arch ? h2pics::Item(e.arch) : 0, r.count = e.count, r.health = e.health;
    return r;
}
const Item* Find(const std::vector<Item>& in, const Item& e)
{
    const auto it = std::find_if(in.begin(), in.end(), [&](const Item& o) { return o.Same(e); });
    return it == in.end() ? nullptr : &*it;
}
const Item* InHand()
{
    const int i = s.focus[s.side];
    return i >= 0 && i < static_cast<int>(s.shown[s.side].size()) ? &s.shown[s.side][static_cast<size_t>(i)] : nullptr;
}
void Rows()
{
    for (int side = 0; side < tradefill::kSides; ++side)
    {
        const std::vector<Item>& now = s.m.items[kGame[side]];
        const int at = s.focus[side];
        const bool held = at >= 0 && at < static_cast<int>(s.shown[side].size());
        const Item had = held ? s.shown[side][static_cast<size_t>(at)] : Item();
        s.shown[side] = now, s.rows[side].clear();
        for (const Item& e : now)
        {
            tradefill::Row r = RowOf(e);
            if (side == tradefill::kTheirs && s.changed)
                if (const Item* const was = Find(s.seen, e); !was)
                    r.change = tradefill::kNew;
                else if (!(*was == e))
                    r.change = tradefill::kOther, r.was = was->count;
            s.rows[side].push_back(r);
        }
        if (side == tradefill::kTheirs && s.changed)
            for (const Item& e : s.seen)
                if (!Find(now, e))
                {
                    tradefill::Row r = RowOf(e);
                    r.change = tradefill::kGone, r.was = e.count;
                    s.rows[side].push_back(r), s.shown[side].push_back(e);
                }
        // what he has to see first stands first, however long the offer: what changed, then the credits, as his own list begins
        const int n = static_cast<int>(s.shown[side].size());
        std::vector<int> order;
        for (int i = 0; i < n; ++i)
            order.push_back(i);
        const auto rank = [&](int i) { return s.rows[side][static_cast<size_t>(i)].change != tradefill::kSame ? 0 : s.rows[side][static_cast<size_t>(i)].money ? 1 : 2; };
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return rank(a) < rank(b); });
        std::vector<Item> things;
        std::vector<tradefill::Row> rows;
        for (const int i : order)
            things.push_back(s.shown[side][static_cast<size_t>(i)]), rows.push_back(s.rows[side][static_cast<size_t>(i)]);
        s.shown[side].swap(things), s.rows[side].swap(rows);
        // (the hand stays on the thing it was on; that one gone, it takes the one in its place)
        s.focus[side] = n ? std::clamp(at, 0, n - 1) : -1;
        for (int i = 0; i < n; ++i)
            if (held && s.shown[side][static_cast<size_t>(i)].Same(had))
                s.focus[side] = i;
    }
}
// The window's word now; a read that fails leaves the last one
bool Fresh(u32 root)
{
    Model now;
    if (!tradescreen::Read(now) || now.root != root)
        return false;
    s.m = std::move(now), s.readAt = flclock::WallMs64();
    return true;
}
// The window as it is now; what became of the player's acceptance since the last look that saw it
bool Look(u32 root)
{
    const std::vector<Item> theirs = s.m.items[tradescreen::kTheirs];
    const bool first = !s.m.root;
    if (!Fresh(root))
        return false;
    if (first)
        s.accepted = s.m.accepted, s.held = s.m.accepted, s.seen = s.m.items[tradescreen::kTheirs];
    else if (!(theirs == s.m.items[tradescreen::kTheirs]))
        s.theirsAt = flclock::WallMs64();
    if (s.accepted && !s.m.accepted && s.held && !s.touched)
    {
        s.changed = true, s.scroll[tradefill::kTheirs] = 0;
        Log("hud2 menus: the trade: their offer changed after the player's acceptance: it is taken back, the rows marked");
    }
    if (s.m.accepted && !s.accepted)
        s.held = true, s.changed = false, s.seen = s.m.items[tradescreen::kTheirs];
    if (s.accepted != s.m.accepted)
        s.touched = false;
    s.accepted = s.m.accepted;
    Rows();
    return true;
}
// The player did something himself: what he accepted is no more his last word
void Touched() { s.touched = s.accepted, s.held = s.changed = false; }

// ---- the presses
void CloseBox() { s.box = Box::None, s.typing = false; }
bool Send(int many)
{
    // (out of the cargo the number that goes, out of the offer the one that stays)
    const bool ok = tradescreen::Amount(s.m.from == tradescreen::kCargo ? many : s.m.most - many);
    Log("hud2 menus: the trade: %s %s", s.m.from == tradescreen::kCargo ? "an offer" : "a taking back", ok ? "told to the game" : "not taken");
    if (ok)
        return Touched(), true;
    (void)tradescreen::AmountCancel();
    return Say(L"NOT DONE"), false;
}
void Ask()
{
    s.box = Box::Many, s.most = s.m.most, s.money = !s.m.of.arch, s.typing = false;
    s.many = s.money ? 0 : s.most; // (all of a thing; of the credits nothing until he says how many)
    for (s.step = 1; s.most / s.step > 100; s.step *= 10)
        ;
}
bool Move()
{
    const Item* const e = InHand();
    if (!e || s.side == tradefill::kTheirs || s.m.closing)
        return false;
    const Picked p = tradescreen::Pick(kGame[s.side], Item(*e));
    if (p != Picked::Asks)
        return Say(p == Picked::Full ? L"THEIR HOLD IS FULL" : L"NOT DONE"), false;
    if (!Fresh(s.root) || !s.m.asks)
        return false;
    if (s.m.most <= 1)
        return Send(1);
    Ask();
    return true;
}
void AcceptNow()
{
    const std::vector<Item> theirs = s.m.items[tradescreen::kTheirs];
    const bool ok = tradescreen::Accept();
    Log("hud2 menus: the trade: accepting %s", ok ? "told to the game" : "not taken");
    events::Push("menus trade accept %s", ok ? "ok" : "failed");
    if (!ok)
        return Say(L"NOT DONE");
    s.seen = theirs, s.held = true, s.changed = s.touched = false, s.said.clear();
}
bool Accept()
{
    const std::vector<Item>&mine = s.m.items[tradescreen::kMine], &theirs = s.m.items[tradescreen::kTheirs];
    if (s.m.accepted || s.m.closing || s.m.asks)
        return false;
    if (mine.empty() && theirs.empty())
        return Say(L"NOTHING OFFERED"), false;
    if (flclock::WallMs64() - s.theirsAt < kLookMs)
        return Say(L"THEIR OFFER CHANGED"), false;
    if (theirs.empty())
        return s.box = Box::Nothing, true;
    return AcceptNow(), true;
}
bool Close()
{
    if (s.m.closing)
        return false;
    const bool ok = tradescreen::Close();
    Log("hud2 menus: the trade: closing %s", ok ? "told to the game" : "not taken");
    events::Push("menus trade close %s", ok ? "ok" : "failed");
    return ok;
}
// Esc, B and END TRADE: over at once while nothing is offered, else he is asked (the maintainer, 20 Dec 2026, OW 2420: "Ask only with an offer")
bool End()
{
    if (s.m.closing || (s.m.items[tradescreen::kMine].empty() && s.m.items[tradescreen::kTheirs].empty()))
        return Close();
    return s.box = Box::End, true;
}
// The box answered: the first answer or the one that changes nothing
void Answer(bool yes)
{
    const Box was = s.box;
    const int many = s.many;
    CloseBox();
    if (was == Box::Many)
    {
        if (yes && many > 0)
            (void)Send(many);
        else
            (void)tradescreen::AmountCancel();
    }
    else if (was == Box::Nothing && yes)
        AcceptNow();
    else if (was == Box::End && yes)
        (void)Close();
}
void ReadOn(int lines, bool round);
void Press(int act)
{
    if (act == tradefill::kActRead)
        return ReadOn(kLines, true);
    act == tradefill::kActAccept ? (void)Accept() : (void)End();
}
void StepMany(int by)
{
    const long long to = static_cast<long long>(s.many) + static_cast<long long>(by) * s.step;
    s.many = static_cast<int>(std::clamp<long long>(to, 0, s.most)), s.typing = false;
}
void StepSize(int by)
{
    const int to = by > 0 ? s.step * 10 : s.step / 10;
    if (to >= 1 && to <= s.most)
        s.step = to;
}
void Digit(int d)
{
    const long long to = (s.typing ? static_cast<long long>(s.many) * 10 : 0) + d; // (the first one starts the number anew)
    s.many = static_cast<int>(std::min<long long>(to, s.most)), s.typing = true;
}

// ---- the focus
void GoTo(int side, int row)
{
    s.lit = -1, s.scroll[side] = -1;
    if (side != s.side || row != s.focus[side])
        s.first = 0;
    s.side = side, s.focus[side] = row;
}
// Up and down in a list, from the offer's end on to the plates under it and back; left and right from list to list
void Walk(int dx, int dy)
{
    if (dx)
    {
        if (s.lit >= 0 && s.lit + dx >= 0 && s.lit + dx < tradefill::kActs)
            return void(s.lit += dx);
        const int to = std::clamp(s.side + dx, 0, tradefill::kSides - 1);
        return GoTo(to,s.focus[to]);
    }
    const int n = static_cast<int>(s.shown[s.side].size()), now = s.focus[s.side];
    if (s.lit >= 0)
        return void(dy < 0 ? GoTo(s.side,now) : void());
    if (dy > 0 && s.side == tradefill::kMine && now >= n - 1)
        return void(s.lit = tradefill::kActAccept);
    if (n)
        GoTo(s.side,std::clamp(now + dy, 0, n - 1));
}
void Take() { s.lit >= 0 ? Press(s.lit) : (void)Move(); }
void ReadCard(float dt)
{
    const Item* const e = InHand();
    s.cardAge += dt;
    const bool same = e ? *e == s.of && !s.card.name.s.empty() : s.card.name.s.empty();
    if (same && s.cardAge < kCardS)
        return;
    if (!same)
        s.first = e && e->Same(s.of) ? s.first : 0;
    s.of = e ? *e : Item(), s.cardAge = 0;
    if (!e)
        s.card = {};
    else if (e->arch)
        s.card = h2dock::ThingCard(e->arch, NameOf(e->arch), e->health);
    else
    {
        s.card = {}, s.card.name.s = NameOf(0);
        s.card.stats.push_back({L"YOURS", {hud2notice::Money(baseinfo::Credits()), h2::kToneMoney}, {}});
    }
}
void ReadOn(int lines, bool round)
{
    h2game::Box b;
    if (!h2game::WindowBox(h2::kPartText, 0, -1, b, s.page))
        return;
    const int now = h2::WinHitOf(b.subject).index; // (as drawn: a turn past the end takes no turns back)
    s.first = std::max(0, now + lines);
    if (round && s.first > 0)
    {
        h2game::Box t;
        int last = -1;
        for (int i = 0; h2game::WindowBox(h2::kPartTrack, 0, i, t, s.page); ++i)
            last = i;
        if (last < 0 || now >= last)
            s.first = 0;
    }
}

// ---- the driver's (h2_menukinds.h Page)
bool Start(u32 root)
{
    State was = std::exchange(s, State());
    s.root = root, s.visit = tradescreen::Visit();
    if (was.visit == s.visit) // (the same window again)
    {
        s.m = std::move(was.m), s.readAt = was.readAt, s.seen = std::move(was.seen), s.theirsAt = was.theirsAt;
        s.accepted = was.accepted, s.held = was.held, s.changed = was.changed, s.touched = was.touched;
    }
    if (!g_inputMade && views::device.NewPad)
        g_input.Init(), g_input.SetRepeat(0.4f, 0.09f), g_inputMade = true;
    g_input.Reset();
    s.mx = static_cast<float>(fl::MouseX()), s.my = static_cast<float>(fl::MouseY());
    s.dir[0] = s.dir[1] = s.dir[2] = s.dir[3] = true; // (a direction held as it came is no press of it)
    return true;
}
h2askfill::Question QuestionNow()
{
    h2askfill::Question q;
    q.live = true, q.esc = 1, q.lit = 0;
    if (s.box == Box::Many)
    {
        const bool gives = s.m.from == tradescreen::kCargo;
        q.title = gives ? L"OFFER" : L"TAKE BACK", q.paras = {NameOf(s.m.of.arch)};
        q.answers = {{"yes", q.title}, {"stay", L"CANCEL"}};
        q.many = s.many, q.most = s.most, q.manyWord = s.money ? L"CREDITS" : L"QUANTITY", q.ofWord = L"OF";
    }
    else if (s.box == Box::End)
    {
        q.title = L"END TRADE?", q.paras = {L"Nothing is exchanged, for either of you."};
        q.answers = {{"yes", L"END TRADE"}, {"stay", L"CANCEL"}};
    }
    else
    {
        q.title = L"GIVE FOR NOTHING?", q.paras = {L"They offer nothing."}, q.risk = true;
        q.answers = {{"yes", L"GIVE"}, {"stay", L"CANCEL"}};
    }
    q.answers[0].pad = glyphs::Menu(glyphs::A), q.answers[1].pad = glyphs::Menu(glyphs::B);
    return q;
}
Got TradeFrame(u32 root, const h2menufill::Marks& marks, int own, std::vector<h2::Window>& out)
{
    if (s.root != root)
        (void)Start(root);
    if (!Look(root) && (!s.m.root || flclock::WallMs64() - s.readAt > kBlindMs))
        return s.root = 0, Got::No;
    tradefill::Page p;
    p.name = s.m.name, p.partner = s.m.partner, p.side = s.side, p.lit = s.lit;
    if (const ULONGLONG now = flclock::WallMs64(); !s.knownAt || now - s.knownAt > kKnownMs) // (who he is: his standing can change while they trade)
        s.known = mpgroup::Known(0, s.m.ship), s.knownAt = now;
    p.nameRgb = h2::kOwnPlayerRgb, p.partnerRgb = h2::PlayerRgb(hud2::g_coreModel.travel.colours, s.known);
    for (int i = 0; i < tradefill::kSides; ++i)
        p.rows[i] = s.rows[i], p.focus[i] = s.focus[i], p.scroll[i] = s.scroll[i];
    p.used = static_cast<int>(lroundf(s.m.used)), p.cap = static_cast<int>(lroundf(dealers::HoldCap()));
    p.theirUsed = static_cast<int>(lroundf(s.m.theirUsed)), p.theirCap = s.m.theirHold > 0 ? static_cast<int>(lroundf(s.m.theirHold)) : -1;
    p.accepted = s.m.accepted, p.theyAccepted = s.m.theyAccepted, p.changed = s.changed, p.closing = s.m.closing;
    p.card = s.card, p.first = s.first, p.said = s.said.empty() && s.changed ? L"THEIR OFFER CHANGED" : s.said;
    p.asks = s.box != Box::None, p.money = s.money, p.step = s.box == Box::Many && marks.pad ? s.step : 0;
    if (p.asks)
        p.question = QuestionNow();
    tradefill::Keys k;
    for (h2::Binding* b : {&k.move, &k.accept, &k.close, &k.read})
        b->glyph.SetNone(), b->key.SetNone();
    if (h2game::Box t; marks.pad && h2game::WindowBox(h2::kPartTrack, 0, 1, t, s.page)) // (the card's words run past it, as last drawn)
        k.read.glyph.Set(marks.glyph[h2menufill::kX]);
    if (marks.pad)
        k.move.glyph.Set(marks.glyph[h2menufill::kA]), k.accept.glyph.Set(marks.glyph[h2menufill::kY]), k.close.glyph.Set(marks.glyph[h2menufill::kB]);
    else
    {
        k.close.key.Set(marks.key[h2menufill::kB]);
        if (s.walks)
            (s.lit == tradefill::kActAccept ? k.accept : s.lit == tradefill::kActClose ? k.close : k.move).key.Set(marks.key[h2menufill::kA]);
    }
    h2askfill::Marks ask;
    ask.pad = marks.pad, ask.a = marks.glyph[h2menufill::kA], ask.b = marks.glyph[h2menufill::kB], ask.x = marks.glyph[h2menufill::kX];
    ask.enter = marks.key[h2menufill::kA], ask.esc = marks.key[h2menufill::kB];
    tradefill::Drawn d = tradefill::Describe(p, k, ask, own);
    s.page = own + d.page, s.boxAt = d.box < 0 ? -1 : own + d.box;
    const bool button = s.hover.part == h2::kPartVerb || s.hover.part == h2::kPartCart || s.hover.part == h2::kPartRow || s.hover.part == h2::kPartAct;
    if (!marks.pad && s.hovers && button) // (lit under the mouse, as on the docked pages: h2_dockhand.h LightPointed)
        for (size_t i = 0; i < d.windows.size(); ++i)
            if (const int at = own + static_cast<int>(i); at == s.hover.window && (s.boxAt < 0 || at == s.boxAt))
                d.windows[i].pointed = h2::WinSubject(s.hover), d.windows[i].pressing = s.pressing;
    out = std::move(d.windows);
    return Got::Yes;
}
bool TradeDrew()
{
    h2game::Box b;
    for (int i = 0; i < tradefill::kSides; ++i)
        if (!h2game::WindowBox(h2::kPartList, i, -1, b, s.page))
            return false;
    for (int i = 0; i < tradefill::kActs; ++i)
        if (!h2game::WindowBox(h2::kPartAct, 0, i, b, s.page))
            return false;
    return s.root && (s.boxAt < 0 || h2game::WindowBox(h2::kPartGround, 0, -1, b, s.boxAt));
}
void TradePanels(std::vector<h2game::Box>& out)
{
    h2game::Box b;
    const auto add = [&](int part, int at, int index, int window) {
        if (h2game::WindowBox(part, at, index, b, window) && b.x1 > b.x0 && b.y1 > b.y0)
            out.push_back(b);
    };
    for (int i = 0; i < tradefill::kSides; ++i)
        add(h2::kPartList, i, -1, s.page);
    add(h2::kPartCard, 0, -1, s.page);
    for (int i = 0; i < tradefill::kActs; ++i)
        add(h2::kPartAct, 0, i, s.page);
    if (s.boxAt >= 0)
        add(h2::kPartGround, 0, -1, s.boxAt);
}
void Mouse(const uikit::UiInput& u, bool settled, int wheel)
{
    const bool moved = u.pointer && (u.px != s.mx || u.py != s.my);
    s.mx = u.px, s.my = u.py;
    s.walks = s.walks && !moved && !u.click;
    s.hovers = u.pointer && h2game::WindowAt(u.px, u.py, s.hover) && (s.hover.window == s.page || s.hover.window == s.boxAt);
    s.pressing = s.hovers && u.held;
    if (!s.hovers)
        return;
    const h2::WinHit at = s.hover;
    if (s.box != Box::None)
    {
        if (s.box == Box::Many && wheel)
            StepMany(-wheel);
        if (at.window == s.boxAt && at.part == h2::kPartAct && u.click && settled)
            Answer(at.index == 0);
        return;
    }
    if (at.window != s.page)
        return;
    if (u.held && at.part == h2::kPartTrack)
        return void(s.first = std::max(0, at.index));
    if (wheel && (at.part == h2::kPartCard || at.part == h2::kPartText || at.part == h2::kPartTrack || at.part == h2::kPartPic))
        return ReadOn(wheel, false);
    const bool list = (at.part == h2::kPartList || at.part == h2::kPartRow || at.part == h2::kPartCart) && at.at >= 0 && at.at < tradefill::kSides;
    if (wheel && list)
    {
        h2game::Box b;
        if (h2game::WindowBox(h2::kPartList, at.at, -1, b, s.page))
            s.scroll[at.at] = h2dock::WheelTop(h2::WinHitOf(b.subject).index, wheel, static_cast<int>(s.shown[at.at].size()));
        return;
    }
    if (!u.click || !settled)
        return;
    if (at.part == h2::kPartAct)
        return Press(at.index);
    if (!list || at.part == h2::kPartList)
        return;
    if (at.part == h2::kPartCart)
    {
        if (s.side != at.at)
            GoTo(at.at,s.focus[at.at]);
        s.lit = -1;
        return void(Move());
    }
    if (at.index < 0 || at.index >= static_cast<int>(s.shown[at.at].size()))
        return;
    const float top = s.scroll[at.at];
    GoTo(at.at,at.index), s.scroll[at.at] = top; // (a list moved by the wheel stays where it is under the click)
    if (h2dock::SecondClick(s.clicks, at.at, at.index, s.clock))
        (void)Move();
}
void Keys(bool settled)
{
    std::vector<KeyDown> keys;
    keys.swap(s.keys);
    for (const KeyDown& k : keys)
    {
        const int vk = k.vk;
        const bool enter = vk == VK_RETURN || vk == gamekeys::Vk(fl::USER_ENTER, VK_RETURN), esc = vk == VK_ESCAPE || vk == gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE);
        if ((enter || esc) && (k.again || !settled))
            continue;
        if (s.box != Box::None)
        {
            const bool many = s.box == Box::Many;
            if (enter || esc)
                Answer(enter);
            else if (many && vk >= '0' && vk <= '9')
                Digit(vk - '0');
            else if (many && vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
                Digit(vk - VK_NUMPAD0);
            else if (many && vk == VK_BACK)
                s.many /= 10, s.typing = true;
            else if (many && (vk == VK_UP || vk == VK_ADD || vk == VK_OEM_PLUS))
                StepMany(1);
            else if (many && (vk == VK_DOWN || vk == VK_SUBTRACT || vk == VK_OEM_MINUS))
                StepMany(-1);
            else if (many && (vk == VK_HOME || vk == VK_END))
                s.many = vk == VK_END ? s.most : 0, s.typing = false;
            continue;
        }
        if (esc)
            (void)End();
        else if (enter)
            Take();
        else if (vk == VK_PRIOR || vk == VK_NEXT)
            ReadOn(vk == VK_NEXT ? kLines : -kLines, false);
        else
            s.walks = true, Walk(vk == VK_RIGHT ? 1 : vk == VK_LEFT ? -1 : 0, vk == VK_DOWN ? 1 : vk == VK_UP ? -1 : 0);
    }
}
void Pad(float dt, const uikit::UiInput& u, const uikit::Input::PadExtra& x, bool settled)
{
    // (the D-pad alone: the stick beside it flies)
    const bool dir[4] = {x.down[glyphs::DU], x.down[glyphs::DD], x.down[glyphs::DL], x.down[glyphs::DR]};
    const auto steps = [&](int a, int b, int way) { // (a press, and on while it is held)
        const int by = (dir[b] && !s.dir[b]) - (dir[a] && !s.dir[a]);
        return by + pageinput::Step(pageinput::kListRepeat, s.walk[way], dir[a] != dir[b], dt) * (dir[b] ? 1 : -1);
    };
    const int dy = steps(0, 1, 0), dx = steps(2, 3, 1);
    std::copy(dir, dir + 4, s.dir);
    if (s.box == Box::Many)
    {
        if (dy)
            StepMany(-dy);
        if (dx)
            StepSize(dx);
    }
    else if (s.box == Box::None)
    {
        if (dy)
            Walk(0, dy > 0 ? 1 : -1);
        if (dx)
            Walk(dx > 0 ? 1 : -1, 0);
        if (x.x) // (X reads the card on; Y is ACCEPT TRADE, the page's step as CHECKOUT is: the one standard, OW 2439)
            ReadOn(kLines, true);
    }
    if (!settled)
        return;
    if (s.box != Box::None)
    {
        if (u.accept || u.back)
            Answer(u.accept);
    }
    else if (u.accept)
        Take();
    else if (u.back)
        (void)End();
    else if (x.y)
        (void)Accept();
}
void TradeStep(u32 root, float dt, bool pad, bool settled, int wheel)
{
    if (s.root != root)
        return;
    s.clock += dt, s.pad = pad, s.settled = settled;
    if (s.saidFor > 0 && (s.saidFor -= dt) <= 0)
        s.said.clear();
    uikit::UiInput u = g_input.Poll(dt, false);
    u.held = u.held || dimouse::ButtonDown(0), u.click = u.held && !s.button, s.button = u.held; // (either way the game's button comes: h2_ask.cpp)
    const uikit::Input::PadExtra x = g_input.Extra();
    if (!Look(root)) // (gone this moment: the driver's next frame follows; or not to be read: no press on what may be old)
        return s.keys.clear();
    // the box goes with the window's own question: one it took back, one that stood as the page came; the most he may have now
    if (s.box == Box::Many && !s.m.asks)
        CloseBox();
    else if (s.box != Box::Many && s.m.asks)
        Ask();
    if (s.box == Box::Many && s.most != s.m.most)
        s.most = s.m.most, s.many = std::min(s.many, s.most);
    if ((s.box == Box::Nothing && !s.m.items[tradescreen::kTheirs].empty()) || (s.box == Box::End && s.m.closing))
        CloseBox();
    if (pad)
        s.hovers = false, Pad(dt, u, x, settled);
    else
        Mouse(u, settled, wheel + std::exchange(s.wheel, 0));
    Keys(settled);
    if (tradescreen::Open() == root)
        (void)Look(root);
    ReadCard(dt);
}
bool TradeKey(int vk, bool down)
{
    const auto held = std::find(s.down.begin(), s.down.end(), vk);
    const bool again = held != s.down.end();
    if (!down)
        return again && (s.down.erase(held), true);
    const bool enter = vk == VK_RETURN || vk == gamekeys::Vk(fl::USER_ENTER, VK_RETURN), esc = vk == VK_ESCAPE || vk == gamekeys::Vk(fl::USER_CANCEL, VK_ESCAPE);
    const bool arrow = vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN;
    bool ours = esc;
    if (s.box == Box::Many)
        ours = ours || enter || arrow || (vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) || vk == VK_BACK || vk == VK_ADD || vk == VK_SUBTRACT || vk == VK_OEM_PLUS ||
               vk == VK_OEM_MINUS || vk == VK_HOME || vk == VK_END;
    else if (s.box != Box::None)
        ours = ours || enter;
    else // (a key that flies the ship is the window's while the pointer is on it alone; Enter opens the chat but for a hand the arrows put somewhere)
    {
        const bool over = Over(s.mx, s.my);
        ours = ours || (arrow && (over || !gamekeys::Used(vk))) || (enter && s.walks) || ((vk == VK_PRIOR || vk == VK_NEXT) && over);
    }
    if (!ours)
        return false;
    if (!again)
        s.down.push_back(vk);
    s.keys.push_back({vk, again});
    return true;
}
// (no name of a player: this goes into logs)
std::string TradeStatus()
{
    std::ostringstream o;
    o << " side=" << s.side << " lit=" << s.lit << " box=" << static_cast<int>(s.box) << " many=" << s.many << " of " << s.most << " step=" << s.step << " accepted=" << s.m.accepted
      << " they=" << s.m.theyAccepted << " changed=" << s.changed << " held=" << s.held << " closing=" << s.m.closing << " walks=" << s.walks << " first=" << s.first << " said=[" << uikit::Narrow(s.said)
      << "] mouse=" << lroundf(s.mx) << "," << lroundf(s.my);
    if (s.hovers)
        o << " on window " << s.hover.window - s.page << " part " << s.hover.part << " " << s.hover.at << "." << s.hover.index;
    for (int side = 0; side < tradefill::kSides; ++side)
        for (size_t i = 0; i < s.rows[side].size(); ++i)
        {
            const tradefill::Row& r = s.rows[side][i];
            h2game::Box b = {};
            const bool seen = h2game::WindowBox(h2::kPartRow, side, static_cast<int>(i), b, s.page);
            o << "\n  " << side << "." << i << (static_cast<int>(i) == s.focus[side] ? side == s.side ? " *" : " -" : "  ") << "[" << r.id << " | " << uikit::Narrow(r.name) << " | " << uikit::Narrow(r.sub)
              << " | " << r.count << " | change " << r.change << " was " << r.was;
            if (seen)
                o << " | " << lroundf(b.x0) << " " << lroundf(b.y0) << " " << lroundf(b.x1) << " " << lroundf(b.y1);
            o << "]";
        }
    for (int i = 0; i < tradefill::kActs; ++i)
        if (h2game::Box b; h2game::WindowBox(h2::kPartAct, 0, i, b, s.page))
            o << "\n  act " << i << " " << lroundf(b.x0) << " " << lroundf(b.y0) << " " << lroundf(b.x1) << " " << lroundf(b.y1);
    if (h2game::Box b; s.boxAt >= 0 && h2game::WindowBox(h2::kPartGround, 0, -1, b, s.boxAt))
        o << "\n  box " << lroundf(b.x0) << " " << lroundf(b.y0) << " " << lroundf(b.x1) << " " << lroundf(b.y1);
    return o.str();
}
bool TradeAct(int i, const std::string& act)
{
    if (act == "accept")
        return Accept();
    if (act == "close")
        return End();
    if (act == "yes" || act == "no")
        return s.box != Box::None && (Answer(act == "yes"), true);
    if (act == "wheel") // (a world has no real wheel: turned where the pointer is, with the next frame)
        return s.wheel = i, s.hovers;
    if (act == "many")
        return s.box == Box::Many && (s.many = std::clamp(i, 0, s.most), true);
    const int side = act == "cargo" ? tradefill::kCargo : act == "mine" ? tradefill::kMine : act == "theirs" ? tradefill::kTheirs : -1;
    if (side < 0 || i < 0 || i >= static_cast<int>(s.shown[side].size()))
        return false;
    return GoTo(side, i), side == tradefill::kTheirs || Move();
}
void TradeGone() // (out of HUD 2's hands; the window itself may stand on)
{
    if (s.visit != tradescreen::Visit())
        s = State();
    s.root = 0;
}
Got TradeRead(u32, const Hand&, h2menufill::Menu&) { return Got::Yes; } // (its own Frame reads it)
bool TradeDo(u32, const char*, const h2menufill::Row*) { return false; }
constexpr Page kTradePage = {TradeFrame, TradeDrew, TradeStep, TradeKey, TradeStatus, TradeAct, TradePanels};

// ---- the claim: the game's window out of sight while HUD 2 stands for it (pagerun.h Ground)
void Init(void*) {}
bool ReadNothing(void*, u32) { return true; }
void Visit(const void*, page::FieldVisitor& v) { v.Field("stands", s.root != 0); }
void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut& out) { out.used = 0; }
const page::DialogDesc kTradeClaim = {
    {"trade", "menus", page::Kind::Dialog, {&exe::VtTrade, "NN_Trade", Takes, nullptr}, page::Park::Sight, page::Pause::None, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr, 0, nullptr},
    {sizeof(int), Init, ReadNothing, nullptr, Visit, nullptr, 0, nullptr},
    View,
    page::Opener::Callback,
    false,
};
PAGE_REGISTER(kTradeClaim);
} // namespace

const Kind kTrade = {"trade", &exe::VtTrade, TradeRead, TradeDo, nullptr, TradeGone, &kTradePage};
} // namespace h2menus
