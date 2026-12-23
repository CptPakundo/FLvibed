// The pad-path walk (audit 164_ bundle 3 idea 1; the offline inventory's gap 8): a docked page's own pad (page.h PageInput: its
// Prompts and Pad), driven game-free over model fixtures (no rows, one, 200, a locked one). From the fixture's entry state every
// pad input is pressed, and from each state it reaches, again (breadth first, every state once). In every state:
//  - B is never taken by the page: the shell's B closes the window from any state (padbases.cpp UpdatePage: the close button
//    unless the page took B), so B always leaves and no state is one where every input does nothing;
//  - each prompt shown names an input that acts there (one of its two glyphs; a hold prompt the hold);
//  - each input that acts is shown by a prompt, or does what a shown one does (the stick beside the D-pad);
//  - the focus is a real row (the page's own rule);
// and over the walk each action the fixture allows is reached. "Acts": the state changed, an action went to the runner, or the
// game's view was turned or zoomed. Actions the screen code runs outside the page's Pad (the shell's close, the window's own
// buttons) are not seen here: B's rule stands for the close.
// The page files are compiled into this file with their game calls stubbed (the window's answers as the fixture says); the
// walk is generic: a new page adds an adapter (its key, its focus rule, the game's answer to its actions) and its fixtures.
// Findings that are a player-visible change wait for a design decision (class B): they are listed in kKnown, which may only
// shrink (a listed finding no longer found fails too, so the list is kept true).
#define NOMINMAX // (the page files use std::min / std::max, as the module's pre.h has it)
#include "test.h"

#include <windows.h>
#include <Xinput.h>

#pragma warning(push)
#pragma warning(disable : 4459) // (views.h's parameters named as its own namespace's `device`: not this file's)
#include "../../modules/hud/src/pages/dealers/market_page.cpp"
#include "../../modules/hud/src/pages/dealers/prices_page.cpp"
#include "../../modules/hud/src/pages/dealers/shiptrade_page.cpp"
#pragma warning(pop)

#include <algorithm>
#include <cstring>
#include <deque>
#include <functional>
#include <set>
#include <string>
#include <vector>

// ---------------------------------------------------------------- the game, as the fixtures answer it
namespace
{
struct ActCall
{
    int action, arg;
};
std::vector<ActCall> g_acts;   // this input's actions sent to the runner
int g_effects = 0;             // this input's turns / zooms of the game's view
void* g_model = nullptr;       // the model under the walk (the runner's answer writes the game's choice into it)
bool (*g_answer)(void* model, int action, int arg) = nullptr;
float g_raw[6] = {};           // the sticks and triggers this frame (lx ly rx ry lt rt)
bool g_buyStands = true;       // the game's BUY button stands (the ship dealer)
struct DealerWindow            // the dealer's window as the market fixtures have it (its buttons, its slider)
{
    bool slider = false, buyFinal = false, routes = false, back = false;
} g_dealer;
} // namespace

namespace marketscreen
{
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return true; }
void ReadFrame(Model&) {}
void Filtered(Model&) {}
// (market_screen.cpp: the focus is the game's selected row and the trade's button stands: the fixture's canTrade on a row)
bool CanTrade(const Model& m) { return m.canTrade && m.Focus() && m.Focus()->row >= 0; }
bool Slider() { return g_dealer.slider; }
bool CanBuyFinal() { return g_dealer.buyFinal; }
bool RoutesStand() { return g_dealer.routes; }
bool BackStands() { return g_dealer.back; }
bool CanTag(const Model& m) { return m.canTag && m.Focus() && m.Focus()->mounted; }
bool Tagged(const Model& m) { return m.Focus() && m.tagged == m.Focus()->arch; }
int NowFilter(const Model& m) { return m.filterNow; }
int Qty() { return 1; }
int QtyMost() { return 1; }
const hk::Sym* const kWindowClass = nullptr;
const hk::Sym* const kPartnerClass = nullptr;
const screens::ActionDesc kActions[] = {{kActSelect, "select"}, {kActTrade, "trade"}, {kActMax, "max"}, {kActMount, "mount"},
                                        {kActUnmount, "unmount"}, {kActTag, "tag"}, {kActFilter, "filter"}, {kActRoutes, "routes"},
                                        {kActFinalBuy, "final_buy"}, {kActFinalBack, "final_back"}, {kActClose, "close"}};
const int kActionCount = 11;
} // namespace marketscreen
// (the views are the real ones: the unit build links every page's view for the layout sweep, tests\unit\pages_sweep_test.cpp)

namespace pagerun
{
bool Act(int action, int arg, bool)
{
    // (the question an action asks first is the runtime's: here it is always confirmed; the runner asks the action's May and the window's refusal first: an action the game refuses changes nothing, it is no act)
    if (g_answer && g_model && !g_answer(g_model, action, arg))
        return false;
    g_acts.push_back({action, arg});
    return true;
}
} // namespace pagerun

namespace shiptradescreen
{
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return true; }
void ReadFrame(Model&, u32) {}
// (shiptrade_screen.cpp: a ship chosen, the game's BUY button visible, nothing refuses that ship)
bool CanBuy(const Model& m) { return m.sel >= 0 && m.sel < static_cast<int>(m.offers.size()) && g_buyStands && m.offers[m.sel].refusal == 0; }
bool Zoomable() { return true; }
void Turn(float rx, float ry, float) { g_effects += rx != 0 || ry != 0; }
void Zoom(float lt, float rt, float) { g_effects += lt != 0 || rt != 0; }
bool OverShip() { return false; }
void HoldWheel(bool) {}
const hk::Sym* const kWindowClass = nullptr;
const screens::ActionDesc kActions[] = {{kActPick, "pick"}, {kActBuy, "buy"}, {kActClose, "close"}};
const int kActionCount = 3;
} // namespace shiptradescreen

namespace pricesscreen
{
uint64_t Stamp() { return 0; }
bool Read(Model&, u32) { return true; }
const screens::ActionDesc kActions[] = {{1, "close"}};
const int kActionCount = 1;
} // namespace pricesscreen

// ---------------------------------------------------------------- the walk
namespace
{
// The inputs the shell hands a page (padbases.cpp UpdatePage: the face buttons, the D-pad, the shoulders, the stick clicks,
// the right stick's up / down bits; the sticks and triggers raw through views::padflight), and A held 0.8 s.
enum In
{
    kA, kB, kX, kY, kDU, kDD, kDL, kDR, kLB, kRB, kL3, kR3, kRsUp, kRsDown, kRsSide, kLT, kRT, kAHold, kInCount
};
const char* const kInName[kInCount] = {"A", "B", "X", "Y", "DU", "DD", "DL", "DR", "LB", "RB", "L3", "R3", "RS up", "RS down", "RS side", "LT", "RT", "A hold"};
const unsigned kInBit[kInCount] = {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_DPAD_UP,
                                   XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT, XINPUT_GAMEPAD_LEFT_SHOULDER,
                                   XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB, views::kPagePadRsUp,
                                   views::kPagePadRsDown, 0, 0, 0, XINPUT_GAMEPAD_A};

void Raw(float out[6], u32* buttons)
{
    memcpy(out, g_raw, sizeof(g_raw));
    if (buttons)
        *buttons = 0;
}

// The inputs a prompt glyph names (a hold prompt on A: the hold).
std::vector<int> InputsOf(int glyph, bool hold)
{
    switch (glyph)
    {
    case glyphs::A: return {hold ? kAHold : kA};
    case glyphs::B: return {kB};
    case glyphs::X: return {kX};
    case glyphs::Y: return {kY};
    case glyphs::DU: return {kDU};
    case glyphs::DD: return {kDD};
    case glyphs::DL: return {kDL};
    case glyphs::DR: return {kDR};
    case glyphs::LB: return {kLB};
    case glyphs::RB: return {kRB};
    case glyphs::L3: return {kL3};
    case glyphs::R3: return {kR3};
    case glyphs::LS: return {kL3}; // (a page names the stick's click by the stick: market_page.cpp's MOUNT)
    case glyphs::RS: return {kRsUp, kRsDown, kRsSide, kR3};
    case glyphs::LT: return {kLT};
    case glyphs::RT: return {kRT};
    default: return {};
    }
}

template <class M>
struct Page
{
    const char* id;
    const page::PageInput* in;
    std::function<std::string(const M&)> key;      // the state's identity (what the walk tells apart)
    std::function<const char*(const M&)> bad;      // the focus is not a real row: why ("" / null fine)
    // The game's answer to an action: false, refused (the runner's May / the window's own refusal); true, taken, and what the
    // window then shows written into the model (its choice read back). Null: every action taken, nothing read back.
    bool (*answer)(void* model, int action, int arg);
    // The inputs the shell acts on for this page in this state (padbases.cpp UpdatePage: B on the window's close, always; the
    // triggers on a dealer's quantity slider), as a mask of 1 << In. Null: B alone.
    unsigned (*shell)(const M& m) = nullptr;
};

struct Step
{
    std::string after;   // the key after
    std::string acts;    // the actions sent, in order
    unsigned took = 0;   // the buttons the page took
    bool acted = false;
};

// One input from state `m` at 60 frames a second: a press is one frame down and one up; the right stick a push of 0.1 s (one
// step, short of a list's repeat: it then does what the D-pad's press does); the triggers half a second held (a zoom); A held
// 0.8 s (it must do what one press does).
template <class M>
Step Press(const Page<M>& p, M& m, int in)
{
    const float dt = 1.0f / 60;
    g_acts.clear(), g_effects = 0;
    g_model = &m, g_answer = p.answer;
    const std::string before = p.key(m);
    Step s;
    const int frames = in == kAHold ? 48 : (in == kRsUp || in == kRsDown || in == kRsSide) ? 6 : (in == kLT || in == kRT) ? 30 : 1;
    for (int f = 0; f < frames + 1; ++f)
    {
        const bool down = f < frames;
        memset(g_raw, 0, sizeof(g_raw));
        unsigned pressed = 0, held = 0;
        if (down)
        {
            held = kInBit[in];
            pressed = f == 0 ? held & 0xFFFF : 0;
            if (in == kRsUp)
                g_raw[3] = 1;
            if (in == kRsDown)
                g_raw[3] = -1;
            if (in == kRsSide)
                g_raw[2] = 1;
            if (in == kLT)
                g_raw[4] = 1;
            if (in == kRT)
                g_raw[5] = 1;
        }
        s.took |= p.in->Pad(&m, pressed, held, dt);
    }
    memset(g_raw, 0, sizeof(g_raw));
    g_model = nullptr;
    s.after = p.key(m);
    for (const ActCall& a : g_acts)
        s.acts += std::to_string(a.action) + ":" + std::to_string(a.arg) + " ";
    s.acted = s.after != before || !g_acts.empty() || g_effects > 0;
    return s;
}

// Walks page `p` from fixture `start`; returns its findings (one line each) and the actions it reached.
template <class M>
std::vector<std::string> Walk(const Page<M>& p, const char* fixture, const M& start, std::set<int>& reached, int& states)
{
    std::vector<std::string> found;
    std::set<std::string> seen, said;
    std::deque<M> todo{start};
    seen.insert(p.key(start));
    auto note = [&](const std::string& s) {
        if (said.insert(s).second)
            found.push_back(std::string(p.id) + "/" + fixture + ": " + s);
    };
    states = 0;
    // (two models reused by assignment: a 200-row model copied for every input of every state allocated ~1 GB in all, which
    // left the 32-bit AddressSanitizer build out of address space later in the run)
    M m, next;
    while (!todo.empty() && states < 5000)
    {
        m = std::move(todo.front());
        todo.pop_front();
        ++states;
        if (p.bad)
            if (const char* why = p.bad(m); why && *why)
                note(std::string("focus not a real row: ") + why);
        Step step[kInCount];
        for (int i = 0; i < kInCount; ++i)
        {
            next = m;
            step[i] = Press(p, next, i);
            for (const ActCall& a : g_acts)
                reached.insert(a.action);
            if (step[i].took & XINPUT_GAMEPAD_B)
                note("B taken by the page (the shell's close is lost)");
            if (seen.insert(step[i].after).second)
                todo.push_back(next);
        }
        const unsigned shell = (1u << kB) | (p.shell ? p.shell(m) : 0);
        for (int i = 0; i < kInCount; ++i)
            if (shell & (1u << i))
                step[i].acted = true, step[i].after = "shell";
        // the prompts against what acts
        views::PagePrompt pr[16];
        const int n = p.in->Prompts ? p.in->Prompts(&m, pr, 16) : 0;
        bool named[kInCount] = {};
        for (int k = 0; k < n; ++k)
        {
            bool any = false;
            for (const int g : {pr[k].id, pr[k].id2})
                for (const int i : InputsOf(g, pr[k].hold))
                    named[i] = true, any = any || step[i].acted;
            char w[64] = {};
            for (int c = 0; pr[k].word && pr[k].word[c] && c < 63; ++c)
                w[c] = static_cast<char>(pr[k].word[c]);
            if (!any && (pr[k].id >= 0 || pr[k].id2 >= 0) && !InputsOf(pr[k].id, pr[k].hold).empty())
                note(std::string("prompt ") + w + " shown where its input does nothing");
        }
        for (int i = 0; i < kInCount; ++i)
        {
            if (!step[i].acted || named[i] || (shell & (1u << i)))
                continue;
            bool same = false; // does what a shown input does
            for (int j = 0; j < kInCount && !same; ++j)
                same = named[j] && step[j].acted && step[j].after == step[i].after && step[j].acts == step[i].acts;
            if (!same)
                note(std::string(kInName[i]) + " acts with no prompt naming it");
        }
    }
    if (states >= 5000)
        note("more than 5000 states (the key keeps growing)");
    return found;
}

// ---------------------------------------------------------------- the pages' adapters and fixtures
using ShipModel = shiptradescreen::Model;
ShipModel Ships(int n, int sel, int refusal = 0, int cardLines = 0)
{
    ShipModel m;
    for (int i = 0; i < n; ++i)
    {
        shiptradescreen::Offer o;
        o.price = 1000 * (i + 1), o.refusal = i == 0 ? refusal : 0;
        m.offers.push_back(o);
    }
    m.sel = sel, m.cardLines = cardLines, m.cardRoom = 4;
    return m;
}
const Page<ShipModel> kShipPage = {
    "shiptrade", &shiptradepage::kInput,
    [](const ShipModel& m) { return std::to_string(m.sel) + "/" + std::to_string(m.focus) + "/" + std::to_string(m.cardFirst); },
    [](const ShipModel& m) -> const char* {
        if (m.sel < -1 || m.sel >= static_cast<int>(m.offers.size()))
            return "sel outside the ships";
        if (m.focus == 1 && m.sel < 0)
            return "the ship side with no ship";
        if (m.focus != 0 && m.focus != 1)
            return "no side";
        return "";
    },
    [](void* model, int action, int arg) {
        ShipModel& m = *static_cast<ShipModel*>(model);
        if (action == shiptradescreen::kActPick) // the window's choice, read back soon after (Stamp)
            m.sel = arg;
        return action != shiptradescreen::kActBuy || shiptradescreen::CanBuy(m);
    },
};

using PriceModel = pricesscreen::Model;
PriceModel Prices(int n)
{
    PriceModel m;
    m.quotes.resize(n);
    m.list.count = n, m.list.rows = 10;
    return m;
}
const Page<PriceModel> kPricesPage = {
    "prices", &pricespage::kInput,
    [](const PriceModel& m) { return std::to_string(m.list.sel) + "/" + std::to_string(m.list.first); },
    [](const PriceModel& m) -> const char* {
        if (m.list.count > 0 && (m.list.sel < 0 || m.list.sel >= m.list.count))
            return "sel outside the rows";
        if (m.list.count == 0 && m.list.sel != 0)
            return "a focus with no rows";
        return "";
    },
    nullptr,
};

using MarketModel = marketscreen::Model;
// A dealer's window: `theirs` rows on sale, `yours` in the hold (the first `mounted` of them mounted), the trade's button standing.
MarketModel Market(int mode, int theirs, int yours, bool canTrade, int mounted = 0)
{
    MarketModel m;
    m.mode = mode;
    for (int s = 0; s < 2; ++s)
    {
        const int n = s == marketscreen::kYours ? yours : theirs;
        for (int i = 0; i < n; ++i)
        {
            marketscreen::Row r;
            r.row = i, r.arch = 100 + i, r.desc = 200 + i;
            if (s == marketscreen::kYours && i < mounted)
                r.mounted = true;
            if (s == marketscreen::kYours && mode == marketscreen::kEquipment && i >= mounted)
                r.slot = L"GUN"; // (an item in the hold a free hardpoint takes: MOUNT)
            m.rows[s].push_back(r);
        }
        m.list[s].count = n, m.list[s].rows = 5;
    }
    m.side = marketscreen::kTheirs, m.canTrade = canTrade, m.canTag = mounted > 0;
    return m;
}
const Page<MarketModel> kMarketPage = {
    "market", &marketpage::kInput,
    [](const MarketModel& m) {
        std::string k = std::to_string(m.side) + "/" + std::to_string(m.buyStop) + "/" + std::to_string(m.filterNow) + "/" + std::to_string(m.tagged);
        for (int s = 0; s < 2; ++s)
            k += "/" + std::to_string(m.list[s].sel) + ":" + std::to_string(m.list[s].first);
        return k;
    },
    [](const MarketModel& m) -> const char* {
        for (int s = 0; s < 2; ++s)
            if (m.list[s].count > 0 && (m.list[s].sel < 0 || m.list[s].sel >= m.list[s].count))
                return "sel outside the rows";
        if (m.buyStop && !m.Final())
            return "BUY SHIP's stop outside the final stage";
        return "";
    },
    [](void* model, int action, int arg) {
        using namespace marketscreen;
        MarketModel& m = *static_cast<MarketModel*>(model);
        switch (action) // (each the window's own button: refused where it does not stand)
        {
        case kActTrade: return CanTrade(m);
        case kActMax: return CanTrade(m) && Slider();
        case kActRoutes: return RoutesStand();
        case kActFinalBuy: return CanBuyFinal();
        case kActFilter: m.filterNow = arg; return true;
        case kActTag: m.tagged = m.tagged == static_cast<u32>(arg) ? 0 : static_cast<u32>(arg); return true;
        default: return true;
        }
    },
    [](const MarketModel& m) -> unsigned {
        // padbases.cpp PageBinds: the triggers on the quantity slider in the commodity and equipment dealers
        return !m.Final() && marketscreen::Slider() ? (1u << kLT) | (1u << kRT) : 0u;
    },
};

// Findings waiting on a design decision (class B: what the player sees changes). May only shrink.
// The ship dealer's SHIP and the dealers' ITEM (D-pad up / down) stand with no row to step to (no rows, or one already in
// focus): BEST PRICES shows its BASE only past one row. The fix is a prompt change the player sees (17 Nov 2026, audit 167_).
const char* const kKnown[] = {
    "", // (none left: SHIP / ITEM show only with a row to step to, lane promptfix)
};
} // namespace

void Test_pagewalk()
{
    views::padflight.Raw = Raw;
    std::vector<std::string> found;
    auto add = [&](const std::vector<std::string>& f) { found.insert(found.end(), f.begin(), f.end()); };
    int states = 0;

    // the ship dealer (GitHub issue 34: a ship could not be bought on the pad): no ships, one, 200 with a card to scroll, a
    // locked first ship, and BUY not standing (the game's own refusal)
    {
        std::set<int> r;
        add(Walk(kShipPage, "none", Ships(0, -1), r, states));
        CHECK(r.empty());
        r.clear();
        add(Walk(kShipPage, "one", Ships(1, -1), r, states));
        CHECK(r.count(shiptradescreen::kActPick) && r.count(shiptradescreen::kActBuy));
        r.clear();
        add(Walk(kShipPage, "200", Ships(200, 0, 0, 10), r, states));
        CHECK(r.count(shiptradescreen::kActPick) && r.count(shiptradescreen::kActBuy) && states >= 200);
        r.clear();
        add(Walk(kShipPage, "locked", Ships(1, 0, 1), r, states));
        CHECK(!r.count(shiptradescreen::kActBuy)); // the hold never buys a refused ship
        r.clear();
        g_buyStands = false;
        add(Walk(kShipPage, "nobuy", Ships(3, 0), r, states));
        g_buyStands = true;
        CHECK(!r.count(shiptradescreen::kActBuy) && r.count(shiptradescreen::kActPick));
    }
    // the dealers (GitHub issue 20: nothing could be sold on the pad; issue 17: the quantity): a commodity dealer with nothing,
    // with goods both ways, 200 on sale; an equipment dealer with mounted and loose items; a refused item; the ship dealer's
    // final stage with BUY SHIP and without
    {
        using namespace marketscreen;
        std::set<int> r;
        g_dealer = {false, false, false, false};
        add(Walk(kMarketPage, "empty", Market(kCommodity, 0, 0, false), r, states));
        CHECK(r.empty());
        g_dealer = {true, false, true, false};
        r.clear();
        add(Walk(kMarketPage, "goods", Market(kCommodity, 1, 1, true), r, states));
        CHECK(r.count(kActTrade) && r.count(kActSelect) && r.count(kActMax) && r.count(kActRoutes));
        r.clear();
        add(Walk(kMarketPage, "200", Market(kCommodity, 200, 3, true), r, states));
        CHECK(r.count(kActTrade) && states >= 200);
        r.clear();
        add(Walk(kMarketPage, "equipment", Market(kEquipment, 4, 4, true, 2), r, states));
        CHECK(r.count(kActTrade) && r.count(kActMount) && r.count(kActUnmount) == 0 && r.count(kActTag) && r.count(kActFilter));
        r.clear();
        g_dealer = {false, false, false, false};
        add(Walk(kMarketPage, "refused", Market(kEquipment, 1, 0, false), r, states));
        CHECK(!r.count(kActTrade));
        r.clear();
        g_dealer = {false, true, false, true};
        add(Walk(kMarketPage, "final", Market(kFinal, 2, 2, true), r, states));
        CHECK(r.count(kActFinalBuy) && r.count(kActTrade));
        r.clear();
        g_dealer = {false, false, false, true};
        add(Walk(kMarketPage, "final_refused", Market(kFinal, 2, 2, true), r, states));
        CHECK(!r.count(kActFinalBuy));
        g_dealer = {};
    }
    // BEST PRICES (GitHub issue 49: no way out with B): no rows, one, 200
    {
        std::set<int> r;
        add(Walk(kPricesPage, "none", Prices(0), r, states));
        add(Walk(kPricesPage, "one", Prices(1), r, states));
        add(Walk(kPricesPage, "200", Prices(200), r, states));
        CHECK(states >= 200); // (every row focused; its window's first row as the walk came to it)
        CHECK(r.empty()); // no action of its own: the shell's B closes it
    }

    std::set<std::string> known;
    for (const char* k : kKnown)
        if (*k)
            known.insert(k);
    for (const std::string& f : found)
        if (!known.count(f))
        {
            printf("  pagewalk: %s\n", f.c_str());
            CHECK(!"a new pad-path finding (fix it, or list it in kKnown when it waits on a design decision)");
        }
    for (const std::string& k : known)
        if (std::find(found.begin(), found.end(), k) == found.end())
        {
            printf("  pagewalk: no longer found: %s\n", k.c_str());
            CHECK(!"a known finding is gone: remove it from kKnown");
        }
}
