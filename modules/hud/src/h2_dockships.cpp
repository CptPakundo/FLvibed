// The ship dealer's page (h2_dockstate.h; what is drawn: h2_dockfill_ships.h; its hand: h2_dockhand.h ShipStep). Alone of the docked pages it
// stands WITH the game's window, not in its place: NN_ShipTrader stays open off the screen and does the work - its three ships, their
// refusals, its choice, its BUY, which opens the final stage, and the 3D ship, which is the game's own view and is brought into the page's
// free pane. The window's park and the reads are the older page framework's (basepage.cpp, pages\dealers\shiptrade_page.cpp, the rules:
// core\game\screens\shiptrade_screen.h), which also draws the page as before wherever this one does not stand (TakesShips).
#include "h2_dockstate.h"

#include "archlook.h"
#include "basepage.h"
#include "binds_screen.h"
#include "h2_ask.h"
#include "h2_menus.h"
#include "h2_dockcam_state.h" // (PlaceNow: where the engine has an instance)
#include "h2_pics.h"
#include "pages/dealers/shiptrade_page.h"
#include "pages/pagerun.h"
#include "skinchip.h"
#include "game/gamedata.h"
#include "game/screens/shiptrade_screen.h"
#include "game/shipshape.h"
#include "ui/hud_door.h"
#include "ui/views.h"

#include <atomic>
#include <cmath>
#include <map>
#include <memory>

namespace h2dock
{
namespace
{
// its window's page as the older framework last read it: the ships, the choice; null: not read yet
const shiptradescreen::Model* LastRead() { return static_cast<const shiptradescreen::Model*>(pagerun::Model(shiptradepage::kId)); }
shiptradescreen::Model g_read; // ... with what that page reads as it draws (ReadFrame), which here is read without its drawing

// the ships' shapes by their archetype, of their own files (shipshape.h), so any install's: read on the looks' worker, a file a job; one it
// could not read is kept as such, and the game frames that ship as it always did
struct ShapeJob
{
    u32 arch = 0;
    bool done = false;
    shipshape::Shape shape; // the worker's alone until `back`
    std::atomic<bool> back{false};
};
shipshape::Tables g_tables; // the worker's alone
std::shared_ptr<ShapeJob> g_job;
std::map<u32, shipshape::Shape> g_shapes;
const shipshape::Shape* ShapeOf(u32 arch)
{
    if (g_job && g_job->back)
    {
        if (g_job->done)
            g_shapes[g_job->arch] = g_job->shape;
        g_job.reset();
    }
    const auto it = g_shapes.find(arch);
    if (it != g_shapes.end() || g_job || !arch)
        return it != g_shapes.end() ? &it->second : nullptr;
    auto job = g_job = std::make_shared<ShapeJob>();
    job->arch = arch;
    const bool asked = archlook::Read("the ship dealer's ship", [job](const reticlelook::Files& files) {
        if (!g_tables.read[static_cast<size_t>(shipshape::Kind::Ship)])
            (void)shipshape::TableStep(g_tables, files, shipshape::Kind::Ship);
        else
            job->shape = shipshape::OutlineOf(shipshape::ModelOf(g_tables, files, shipshape::Kind::Ship, job->arch, shipshape::Lines::None)), job->done = true;
        job->back = true;
    });
    if (!asked) // (the worker takes no reads: no shape)
        g_shapes[arch] = shipshape::Shape(), g_job.reset();
    return nullptr;
}
// the chosen ship framed in its room by its own size; false: its shape is still being read, so it is not shown yet
bool Framed(u32 arch)
{
    const shipshape::Shape* const s = ShapeOf(arch);
    if (!s)
        return false;
    modelslot::Engine e;
    roomship::Pose at;
    const int ship = shiptradescreen::ViewShip();
    if (s->ok() && ship != -1 && modelslot::EngineNow(e) && h2dockcam::PlaceNow(e, ship, at))
        (void)shiptradescreen::FrameShip(arch * 31 + static_cast<u32>(ship), s->pts, shipshape::kDirs, at.r, at.p, g.ships.zoom);
    return true;
}
} // namespace

u32 ShipsWindow() { return basepage::ShipsRoot(); }
bool TakesShips()
{
    return ShipsWindow() && ShipsWindow() != g.shipsUndrawn && g.on && !g.testOff && huddoor::FlightHud() && CanDraw();
}

// (a page of the Neural Net's over the dealer's: the game's ship would be seen between its panels, so it stands off the screen meanwhile)
void ShipsAway()
{
    // (with no window yet too: the one that comes shows its ship in its first frame, before its page's)
    const float away[4] = {-3000, 0, -2000, 1000};
    shiptradescreen::SetHole(away);
}

void OpenShips()
{
    g.ships = ShipHand();
    g.ships.was = ~0u;
    g_read = shiptradescreen::Model();
    ShipsAway();
    Log("hud2 dock: the ship dealer's page is open over the game's window");
}
MendAsk ShipsStep(const Ins& in, float dt)
{
    g.ships.text = TextKept(g.ships.text);
    MendAsk a = ShipStep(g.ships, g.facts, g.windows, in, dt);
    if (h2ask::Asks() || h2binds::IsOpen() || h2menus::HoldsRoom()) // (a question or the bindings screen over the page has the pad)
        return a;
    // (the game's view turned as its own mouse drag turns it; its zoom is the page's own, from where the ship stands framed by its size: the
    // pad's triggers with all their travel, + and - on the keys, the wheel over the ship)
    float raw[6] = {};
    u32 buttons = 0;
    if (views::DevicePad() && views::padflight.Raw)
        views::padflight.Raw(raw, &buttons), a.zoom = 0;
    shiptradescreen::Turn(raw[2], raw[3], dt);
    constexpr float kZoomRate = 1.4f, kNotch = 0.14f; // (e-folds of the distance a second with the trigger down, and a notch)
    const auto pulled = [](float v) { return v > 0.1f ? v : 0.0f; };
    const float nearer = (pulled(raw[5]) - pulled(raw[4]) + a.zoom) * kZoomRate * dt + static_cast<float>(g.notches) * kNotch;
    g.ships.zoom = std::clamp(g.ships.zoom * expf(-nearer), kShipNearest, kShipFarthest);
    // (CLOSE is the game's window's: the page goes when that has gone, Update)
    if (a.close && !PictureFirst(kShipsClose))
        (void)CloseShips();
    a.close = false;
    return a;
}
// (the game gives this one window's close its click alone, on its own page too: sounded as every other page's)
bool CloseShips() { return pagerun::Act(shiptradescreen::kActClose, 0) && (uisound::Play(uisound::kSwish), true); }
bool ShipsRead(const MendAsk& a)
{
    const u32 root = ShipsWindow();
    if (!root)
        return Close("the game's ship dealer window went"), false;
    if (a.ship >= 0)
        pagerun::Act(shiptradescreen::kActPick, a.ship);
    if (a.buy)
        Log("hud2 dock: BUY SHIP: the press %s", pagerun::Act(shiptradescreen::kActBuy, 0) ? "taken (the game's final stage, or the question before it)" : "NOT taken (the game's button does not stand)");
    ReadPlace(g.facts, kShips);
    Listed(g.facts, static_cast<size_t>(kShipOffers));
    ShipSale& s = g.facts.sale;
    if (const shiptradescreen::Model* const m = LastRead())
    {
        g_read.offers = m->offers, g_read.sel = m->sel;
        shiptradescreen::ReadFrame(g_read, root);
        s.read = m->rowsDue != 0;
    }
    const Words& w = *g.facts.words;
    s.offers.clear();
    for (const shiptradescreen::Offer& o : g_read.offers)
    {
        ShipOffer q;
        q.name = o.name, q.kind = o.kind, q.price = o.price, q.pic = h2pics::File(gamedata::ShipPicture(gamedata::ShipNamed(o.name).arch).c_str());
        if (q.name.empty()) // (a mod's ship with no name: the game says its class alone, so that is what it is called)
            q.name = q.kind.empty() ? w[kWShip] : q.kind, q.kind.clear();
        q.no = o.refusal == 1 ? w[kWNeedsLevel] + L" " + std::to_wstring(o.level) : o.refusal == 2 ? w[kWRefused] : o.refusal == 3 ? w[kWNoCredits] : std::wstring();
        s.offers.push_back(q);
    }
    g.facts.row = g_read.sel >= 0 && g_read.sel < static_cast<int>(s.offers.size()) ? g_read.sel : -1;
    g.facts.textFirst = g.ships.text;
    s.own = g_read.own, s.credits = g_read.credits, s.budget = g_read.budget, s.hull = g_read.hull;
    s.may = g_read.canBuy, s.need = g_read.need, s.words = g.facts.row >= 0 ? CardText(gamedata::Ship(g_read.cardArch).infoIds[1]) : std::vector<h2::WinPara>();
    const u32 arch = g.facts.row >= 0 ? gamedata::ShipNamed(s.offers[static_cast<size_t>(g.facts.row)].name).arch : 0;
    const shipshape::Shape* const shape = ShapeOf(arch);
    s.zooms = !shape || shape->ok(); // (framed by its size: no other zoom is the page's)
    for (const ShipOffer& o : s.offers) // (the others' shapes ahead of the choice)
        (void)ShapeOf(gamedata::ShipNamed(o.name).arch);
    s.against.clear();
    for (int i = 0; i < g_read.nStats; ++i)
    {
        const shiptradescreen::Stat& q = g_read.stats[i];
        h2::WinStat t;
        t.label = q.label, t.value = {q.mine, h2::kToneWord};
        t.change = {q.diff, q.verdict == shiptradescreen::kBetter ? h2::kToneGood : q.verdict == shiptradescreen::kWorse ? h2::kToneBad : h2::kToneQuiet};
        t.widest = L"+0000";
        s.against.push_back(t);
    }
    // (the 3D ship into the free pane, where the last frame drew it)
    h2game::Box b;
    const bool drawn = g.drawn && h2game::WindowBox(h2::kPartView, 0, 1, b);
    const float at[4] = {b.x0, b.y0, b.x1, b.y1};
    shiptradescreen::SetHole(at);
    // (not the game's own small place before the pane stands, nor in a pane not come in yet: the ship stood there alone as the page opened)
    if (!drawn || h2game::WindowLight(h2::kPartView, 0, 1) < 0.5f || (arch && !Framed(arch)))
        ShipsAway();
    return true;
}
void ShipsSaid(std::string& s)
{
    h2game::Box b;
    const bool drawn = h2game::WindowBox(h2::kPartView, 0, 1, b);
    char at[300];
    sprintf_s(at, " ship=%d may=%d text=%d credits=%lld hull=%lld budget=%lld zooms=%d pane=%d,%d,%d,%d", g.facts.row, g.facts.sale.may, g.ships.text, g.facts.sale.credits, g.facts.sale.hull, g.facts.sale.budget, g.facts.sale.zooms,
              drawn ? static_cast<int>(b.x0) : 0, drawn ? static_cast<int>(b.y0) : 0, drawn ? static_cast<int>(b.x1) : 0, drawn ? static_cast<int>(b.y1) : 0);
    s += at + std::string(" ") + shiptradescreen::HoleSaid();
    for (const ShipOffer& o : g.facts.sale.offers)
        s += " [" + text::Utf8(o.name) + " " + std::to_string(o.price) + " pic=" + std::to_string(o.pic) + (o.no.empty() ? "" : " " + text::Utf8(o.no)) + "]";
    s += " acts=";
    for (const h2::Window& w : g.windows)
        for (const auto& a : w.acts)
            s += w.id == "prompts" ? "[" + text::Utf8(a.word) + "]" : "";
}
// The room gets no click while the page stands, but the free pane is the game's: its own drag turns the ship there
void ShipsHot(int sw, int sh)
{
    const float W = static_cast<float>(sw), H = static_cast<float>(sh);
    h2game::Box b;
    if (!h2game::WindowBox(h2::kPartView, 0, 1, b))
        return void(skinchip::Hot({0, 0, W, H}, Nothing, 0));
    skinchip::Hot({0, 0, W, b.y0}, Nothing, 0);
    skinchip::Hot({0, b.y1, W, H}, Nothing, 0);
    skinchip::Hot({0, b.y0, b.x0, b.y1}, Nothing, 0);
    skinchip::Hot({b.x1, b.y0, W, b.y1}, Nothing, 0);
}
} // namespace h2dock
