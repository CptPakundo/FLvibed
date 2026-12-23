// The shared prompt bar - see promptbar.h. Drawn in the overlay pass only (no per-frame hook needed): Set marks the
// frame's prompts fresh, Draw consumes the mark; a frame without a Set draws nothing. The contextual rule keeps a set of
// the screens seen this session (3 s on the first appearance) and shows for as long as the owner reports a pending
// decision; ALWAYS shows whenever prompts are set; OFF never. Pad only (device::Pad). Layout in fractions of H.
//
// Placement (docs\design\hud2_skin.md 5 "The prompt lane", both ui_style values - only the look differs): one row,
// right-aligned at the 0.05 W margin in the band 0.910-0.950 H, kept clear in 2D of everything else on the screen
// (uiskin's geometry pass: the windows' plates / rects, the room bar, the tabs; uistrip's drawings; padbases' QUANTITY
// line; the OSK; HUD 2's panels under a menu in flight). Where the row collides: the pills stack bottom-up in the free
// column right of the window (bottom at 0.950 H, 0.008 H apart) when that column is as wide as the widest pill, dropping
// by the bar's order when it runs out of height (the confirm and BACK always stay). Last resort, logged once per
// screen: docked, the top-right lane under the NeuroNet box in as many right-aligned rows as it holds (expected: the
// dealers at 4:3); elsewhere the nearest legal band (under the lowest obstacle while that ends by 0.950 H, else the first
// free band above the lane) - never below the 0.95 H safe margin. The chat's Console field and the subtitles' docked block
// (bus v3) are keep-outs like the rest. On a docked non-modal screen the lane in use is published on the HUD bus (v2) for
// the subtitles, whether the pills show or have faded, and (v3) the open windows' floor per slice of the width.
// A HUD 2 page (the dealers, the ship dealer, repair, jobs, news, LOG, INVENTORY, STATUS, INFO) has a rule of its own, the
// maintainer's of 12 Nov 2026 (promptfit::PageRule): every prompt it sets, the free width first, then a second row clear of its
// content, a prompt giving way only last - the D-pad's hints first, never B. Every other screen shows its first five, as
// before.
#include "promptbar.h"

#include "game/hudsize.h"
#include "device.h"
#include "ui/flufaware.h"
#include "host.h"
#include "ui/hud2_kit.h"
#include "ui/flightmodal.h" // flightmodal::kBarPriority: the flight modals' rows
#include "ui/hudplaces.h" // the game's own flight HUD: who stands where
#include "ui/hud_rows.h"  // hudrows::Parts: the HUD parts list (BUTTON HINTS)
#include "hud_bus.h"
#include "log.h"
#include "osk.h"
#include "padbases.h"
#include "safemem.h"
#include "text.h"
#include "ui/winplates.h"
#include "ui/uikit.h"
#include "ui/uiopt.h"
#include "ui/ui.h"
#include "game/baseinfo.h"
#include "game/promptfit.h"
#include "game/render.h"
#include "game/room.h" // uiclick::FindVisible (the chat field)
#include "game/deckmode.h"
#include "ui/typeblock.h"
#include "game/uidraw.h"

#include <set>
#include <sstream>
#include <vector>

namespace promptbar
{
constexpr int kMax = promptfit::kLaneMax;
constexpr float kContextualSec = 4.0f; // a room's prompts stay this long after the last pad input, a new room or new words (hud_prompts' four seconds)
static Prompt g_items[kMax];
static std::wstring g_labels[kMax]; // the labels' own storage (an owner may pass temporaries)
static int g_count = 0;
static std::string g_screen;
static bool g_pending = false;
static bool g_ambient = false; // the maintainer's screen is no window (SetAmbient): the contextual timer applies
static bool g_fresh = false;
static int g_priority = 0; // of the frame's prompts (a lower Set after a higher one is ignored until Draw)
static std::set<std::string> g_seen;
static ULONGLONG g_activeAt = 0; // CONTEXTUAL in a room: the last new room or change of words (the pad's own inputs: device::LastPadTick)
static std::string g_timedScreen;
static std::wstring g_timedWords;
static bool g_visible = false;
static int g_drawn = 0;
static int g_rows = 0, g_dropped = 0; // rows drawn, pills dropped (this frame)
static bool g_pageNow = false;        // this frame's prompts are a HUD 2 page's: all of them, by promptfit's PageRule
static float g_plates[kMax][4] = {};  // each pill drawn this pass, its word above it included (pixels x0 y0 x1 y1): Plates
static int g_nPlates = 0;

// The lane's placement this frame (the pure geometry: core\game\promptfit.h, host-free tests tests\unit\promptfit_test.cpp).
using Mode = promptfit::LaneMode;
using Placed = promptfit::LanePlaced;
static const char* ModeName(Mode m) { return promptfit::LaneModeName(m); }
static Placed g_last;
static std::set<std::string> g_fallbackLogged; // (screen + mode + size: one log line per screen)
static u32 g_lanePublished = 0;
struct KeepRect
{
    float x0, y0, x1, y1;
};
static std::vector<KeepRect> g_extra; // this frame's keep-outs besides uiskin's (pixels)

static void Apply(const char* screen, const Prompt* items, int count, bool pending, int priority, bool ambient)
{
    if (g_fresh && priority < g_priority)
        return;
    g_priority = priority;
    g_count = count < 0 ? 0 : (count > kMax ? kMax : count);
    for (int i = 0; i < g_count; ++i)
    {
        g_items[i] = items[i];
        g_labels[i] = items[i].label ? items[i].label : L"";
        g_items[i].label = g_labels[i].c_str();
    }
    g_screen = screen ? screen : "";
    g_pending = pending;
    g_ambient = ambient;
    g_fresh = true;
}

void Set(const char* screen, const Prompt* items, int count, bool pending, int priority) { Apply(screen, items, count, pending, priority, false); }
void SetAmbient(const char* screen, const Prompt* items, int count, bool pending) { Apply(screen, items, count, pending, 0, true); }

// BUTTON HINTS off in the HUD parts list takes the flight's own bars: the flight modals' (the target picker, the wheel, the weapon groups, the
// autopilot's goals: flightmodal::PromptBar, the only callers of flightmodal::kBarPriority). Every other screen's - rooms, windows, the map,
// menus, the keyboard, new game, mod windows - stays under prompt_bar alone ("Docked pages aren't the same as ship flight": OW 2458-2462).
static bool Wanted(int priority)
{
    return g_count > 0 && device::Pad() && uiopt::Get().promptBar != 2 &&
           !(priority == flightmodal::kBarPriority && hudparts::Off(hudrows::Parts(), "keys"));
}
bool LaneWanted() { return g_fresh && Wanted(g_priority); }


// The chat's input field (CTID, the Console line) while the OSK types into it (FIX2: the pills sat ~40 px over its lower
// right at 4K): the field's rect, for the row to keep clear of it. False when no chat prompts or no projectable field.
static bool ChatField(float& x0, float& y0, float& x1, float& y1)
{
    if (g_screen != "chat")
        return false;
    const uintptr_t c = uiclick::FindVisible("CTID");
    ui::Item r;
    if (!c || !ui::ControlRect(c, r) || r.hw <= 0 || r.hh <= 0)
        return false;
    // (the chat edit's projected point is its TOP-LEFT corner, not its centre: measured 25 Oct 2026 at 4K, instance 3 -
    // ui::ControlRect "centre" 1276, 1822 half 644, 91 while the drawn field spans 1277..2563 x 1820..2003)
    x0 = r.x, y0 = r.y, x1 = r.x + 2 * r.hw, y1 = r.y + 2 * r.hh;
    return true;
}
// A row of the classic look: a glyph's height and a line of its label
static float RowH(float H, const render::Font& label) { return std::max(hudsize::SignH(H) * 1.25f, label.lineHeight * 1.2f); }
// The top edge of the game's own flight panels at the screen's foot, which the prompts stand on; 0: none stand (HUD 2, a base, a menu over all)
static float g_foot = 0;
static float Foot(float W, float H) { return winplates::ModalShown() ? 0 : hudplaces::FootNow(W, H); }

float Top(float H, const render::Font& label)
{
    const float foot = Foot(static_cast<float>(fl::ScreenWidth()), H);
    return foot > 0 ? foot - H * 0.010f - RowH(H, label) : H * deckmode::LaneTopH();
}

void Update(float) {}

bool Visible() { return g_visible; }

// (a pill as drawn: what draws before the bar in the next pass keeps out of it)
static void NotePlate(float x0, float y0, float x1, float y1)
{
    if (g_nPlates < kMax)
        g_plates[g_nPlates][0] = x0, g_plates[g_nPlates][1] = y0, g_plates[g_nPlates][2] = x1, g_plates[g_nPlates][3] = y1, ++g_nPlates;
}

int Plates(float* xyxy, int max)
{
    const int n = std::min(g_nPlates, max);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < 4; ++j)
            xyxy[i * 4 + j] = g_plates[i][j];
    return n;
}

// The keep-outs this frame besides uiskin's geometry (pixels): uistrip's drawings, the QUANTITY line, the OSK, and HUD
// 2's panels while a menu screen's prompts show in flight (not the flight modals: HUD 2 fades its loadout under them).
static void CollectExtra(float W, float H, int priority)
{
    g_extra.clear();
    g_foot = Foot(W, H);
    if (g_foot > 0)
        for (const hudplaces::Box& b : hudplaces::Ask(hudplaces::Who::Prompts, W, H))
            g_extra.push_back({b.x0, b.y0, b.x1, b.y1});
    for (const views::HudRect& r : views::HudStripDrawn())
        g_extra.push_back({r.x0, r.y0, r.x1, r.y1});
    float x0, y0, x1, y1;
    if (padbases::QuantityRect(x0, y0, x1, y1))
        g_extra.push_back({x0, y0, x1, y1});
    if (osk::ChatBlock())
    {
        const typeblock::Block blk = typeblock::Pad(W, H, uiopt::Get().textSize / 100.0f, deckmode::SideW(), deckmode::LaneBottomH());
        g_extra.push_back({blk.line.x0, blk.line.y0, blk.keys.x1, blk.keys.y1}); // (the line and the keyboard: the block above its pills)
    }
    else if (osk::IsOpen())
    {
        // its panel as osk.cpp Draw lays it out: centred, from 0.50 H, cell 0.042 H x text_size, 12.12 cells wide and 7.64
        // tall (+ a cell's margin for its frame) - its own width, so the chat's pills can stack beside it
        const float cell = H * 0.042f * uiopt::Get().textSize / 100.0f, pw = cell * 12.12f + cell, ph = cell * 7.64f + cell;
        g_extra.push_back({(W - pw) * 0.5f, H * 0.50f - cell * 0.5f, (W + pw) * 0.5f, H * 0.50f + ph});
    }
    // the chat's Console field (it sits in the band at the screen's foot): a keep-out like any other, so the chat's pills
    // follow the lane's rules (critique 4: FIX2's row under the field sat at ~0.98 H, below the safe margin)
    if (ChatField(x0, y0, x1, y1))
        g_extra.push_back({x0, y0, x1, y1});
    // FLUF's windows (flufaware.h, fluf_windows): keep-outs like any window (FLUF draws over the pills and takes the mouse)
    flufaware::KeepOuts(W, H, [](float a, float b, float c, float d, void* v)
                        { static_cast<std::vector<KeepRect>*>(v)->push_back({a, b, c, d}); }, &g_extra);
    // the subtitles' block on a docked screen (bus v3): where they cannot sit between a window and the lane, the lane
    // yields to them (the pills never under the subtitles; modules\subtitles\src\impl\display.cpp Place)
    if (baseinfo::Docked() && g_host && g_host->GetHudBus)
        if (const HudBus* bus = g_host->GetHudBus(); bus && bus->DockedSubsFrame && bus->ReadDockedSubs)
        {
            static u32 seen = 0;
            static ULONGLONG movedAt = 0;
            const u32 f = bus->DockedSubsFrame();
            const ULONGLONG now = flclock::WallMs64();
            if (f != seen)
                seen = f, movedAt = now;
            HudDockedSubs s{};
            // The block's place follows the lane and the lane this keep-out: the two must not chase each other (GitHub
            // issue 10: pills flickering with a Neural Net line up, not reproduced). While a block shows the keep-out
            // only grows, and it lets go 0.5 s after the last block, so the lane moves at most once each way.
            static KeepRect held{};
            static ULONGLONG heldAt = 0;
            if (now - movedAt < 100 && bus->ReadDockedSubs(&s) && s.rect.x1 > s.rect.x0 && s.rect.y1 > s.rect.y0)
            {
                const KeepRect r{s.rect.x0 * W, s.rect.y0 * H, s.rect.x1 * W, s.rect.y1 * H};
                if (heldAt && now - heldAt < 500)
                    held = {std::min(held.x0, r.x0), std::min(held.y0, r.y0), std::max(held.x1, r.x1), std::max(held.y1, r.y1)};
                else
                    held = r;
                heldAt = now;
            }
            if (heldAt && now - heldAt < 500)
                g_extra.push_back(held);
        }
    if (priority >= 10 && g_screen != "chat" && g_host && g_host->GetHudBus)
        if (const HudBus* bus = g_host->GetHudBus())
        {
            static u32 seen = 0;
            static ULONGLONG movedAt = 0;
            const u32 f = bus->Frame ? bus->Frame() : 0;
            const ULONGLONG now = flclock::WallMs64();
            if (f != seen)
                seen = f, movedAt = now;
            HudLayout l{};
            if (now - movedAt < 100 && bus->ReadLayout && bus->ReadLayout(&l) && l.active && l.alpha > 0.05f)
                for (const HudRect& r : {l.ship, l.loadout, l.context})
                    if (r.x1 > r.x0 && r.y1 > r.y0)
                        g_extra.push_back({r.x0 * W, r.y0 * H, r.x1 * W, r.y1 * H});
        }
}

// The row's left limit for a band y0..y1 ending at `right`: uiskin's (its geometry and the strip) and the extras.
static float Left(float W, float H, float y0, float y1, float right)
{
    float left = winplates::LaneLeft(W, H, y0, y1, right);
    const float gap = H * 0.012f;
    for (const auto& k : g_extra)
        if (!(k.y0 >= y1 || k.y1 <= y0 || k.x0 >= right))
            left = std::max(left, k.x1 >= right ? right : k.x1 + gap);
    return std::min(left, right);
}

// The pills' places (core\game\promptfit.h LaneLayout, the order of docs\design\hud2_skin.md 5 rule 4): wN = each pill's width
// with its label at the nominal size, wF with the label at the fit rule's floor, ph the pill's height, pitch the gap
// between pills in a row (pixels). The confirm = the A pill wherever the owner listed it (the dealers put their bumpers
// first: BUY stays), else the first; BACK = the last.
static const float* g_stackW = nullptr; // HUD 2's pills can stack (promptfit LaneLayout's wS); the classic look's cannot
// A HUD 2 page's rule this frame (promptfit::PageRule; null on every other screen): its content's floor and the prompts' order
// of giving way - the maintainer's last resort, `67_` rule 2 (12 Nov 2026): the D-pad's hints first (the list's highlight and the
// two panels already show what they walk), then the page's own actions, never B (it closes or goes back) nor the confirm.
static const promptfit::PageRule* g_pageRule = nullptr;
static int Confirm()
{
    for (int i = 0; i < g_count; ++i)
        if (g_items[i].btn == glyphs::A)
            return i;
    return 0;
}
static void PageRuleFor(promptfit::PageRule& rule, int* giveWay)
{
    const int confirm = Confirm();
    for (int i = 0; i < g_count; ++i)
    {
        const glyphs::Id b = g_items[i].btn;
        giveWay[i] = b == glyphs::B || i == confirm ? promptfit::kNeverGivesWay
                     : b == glyphs::DU || b == glyphs::DD || b == glyphs::DL || b == glyphs::DR ? 0
                                                                                                  : 1;
    }
    rule.floor = winplates::g_pageFloor, rule.giveWay = giveWay;
}

static void Layout(float W, float H, const float* wN, const float* wF, float ph, float pitch, Placed& out)
{
    promptfit::LaneLayout(
        W, H, g_count, Confirm(), wN, wF, ph, pitch, winplates::NeuroNetBottom(),
        [&](float y0, float y1, float right) { return Left(W, H, y0, y1, right); },
        [](float x0, float x1, float below) { return winplates::LowestKeepOut(x0, x1, below); }, out, g_dropped, g_stackW, g_stackW ? W - H * 0.012f : 0.0f,
        g_pageRule, g_foot);
}

// Symmetry (the maintainer, 6 Nov 2026): a row of pills stands centred on the screen where its band leaves the room, else where the lane put it; a column stands centred between
// the panel beside it and the screen's edge, its height centred on that panel.
static void CentreLane(float W, float H, Placed& p)
{
    if (p.mode == Mode::Column)
    {
        float right = 0, top = 0, bottom = 0, widest = 0;
        if (!winplates::PanelBeside(p.ry0, p.ry1, right, top, bottom))
            return;
        for (int i = 0; i < g_count; ++i)
            if (p.use[i])
                widest = std::max(widest, p.w[i]);
        const float cx = (right + W) / 2;
        if (widest <= 0 || cx - widest / 2 < right)
            return;
        float dy = (top + bottom) / 2 - (p.ry0 + p.ry1) / 2, x0 = 1e9f, x1 = -1e9f;
        if (p.ry1 - p.ry0 > bottom - top)
            dy = 0;
        // (where the column goes may stand beside a wider panel than where it was: it touched the transfer window's, the maintainer, 6 Nov 2026)
        float r2 = 0, t2 = 0, b2 = 0;
        if (winplates::PanelBeside(p.ry0 + dy, p.ry1 + dy, r2, t2, b2) && r2 > right)
        {
            right = r2;
            if (cx - widest / 2 < right || (right + W) / 2 - widest / 2 < right)
                return;
        }
        const float cxNow = (right + W) / 2;
        for (int i = 0; i < g_count; ++i)
            if (p.use[i])
            {
                p.x0[i] = cxNow - p.w[i] / 2, p.cy[i] += dy;
                x0 = std::min(x0, p.x0[i]), x1 = std::max(x1, p.x0[i] + p.w[i]);
            }
        p.rx0 = x0, p.rx1 = x1, p.ry0 += dy, p.ry1 += dy;
        return;
    }
    if (p.mode != Mode::Row)
        return;
    float x0 = 1e9f, x1 = -1e9f;
    for (int i = 0; i < g_count; ++i)
        if (p.use[i])
            x0 = std::min(x0, p.x0[i]), x1 = std::max(x1, p.x0[i] + p.w[i]);
    if (x1 < x0)
        return;
    // (something stands at the left of the band, the NeuroNet's strip: the row stays at the right edge, its mirror. Centred, the two read lopsided, the maintainer, 6 Nov 2026)
    if (Left(W, H, p.ry0, p.ry1, x1) > W * deckmode::SideW() + 1)
        return;
    const float dx = W / 2 - (x0 + x1) / 2;
    if (Left(W, H, p.ry0, p.ry1, x1 + dx) > x0 + dx)
        return;
    for (int i = 0; i < g_count; ++i)
        p.x0[i] += dx;
    p.rx0 += dx, p.rx1 += dx;
}

// Where each hold pill's word goes this frame (promptfit.h ChooseHold; WordAt::None for every pill without a hold).
static promptfit::HoldPlan g_plan;
// The cascade's choice, kept while its inputs stay the same (computed once per layout change): the screen
// size, the pills' widths and holds, and what the lane without any word looks like (its mode, pills and area) plus the
// free room in the band above the lane (the "above" step's place). The two layouts per frame (without the word, with the
// cached plan) are what a frame costs; the cascade's steps run only when that changes.
struct HoldCache
{
    bool ok = false;
    float W = 0, H = 0, bN[kMax] = {}, bF[kMax] = {}, rx0 = 0, ry0 = 0, aboveLeft = 0, floor = 0;
    bool hold[kMax] = {}, use[kMax] = {}, page = false;
    int n = 0;
    Mode mode = Mode::None;
    promptfit::HoldPlan plan;
    bool Same(const HoldCache& o) const
    {
        if (!ok || !o.ok || W != o.W || H != o.H || n != o.n || mode != o.mode || rx0 != o.rx0 || ry0 != o.ry0 ||
            aboveLeft != o.aboveLeft || page != o.page || floor != o.floor)
            return false;
        for (int i = 0; i < n; ++i)
            if (bN[i] != o.bN[i] || bF[i] != o.bF[i] || hold[i] != o.hold[i] || use[i] != o.use[i])
                return false;
        return true;
    }
};
static HoldCache g_holdCache;
static int g_holdRuns = 0; // cascade runs this session (status: it must stay flat on a steady screen)

// The lane with the hold words: the pills' widths without a word (bN / bF), their glyph slots and holds; writes g_last,
// g_plan and the widths in use (wN / wF).
static void LayoutHold(float W, float H, const float* bN, const float* bF, const float* gls, const float* lbl,
                       const bool* hold, const promptfit::HoldDims& d, float ph, float pitch, float wordH, float* wN,
                       float* wF)
{
    bool any = false;
    for (int i = 0; i < g_count; ++i)
        any |= hold[i];
    if (!any)
    {
        g_plan = promptfit::HoldPlan();
        Layout(W, H, bN, bF, ph, pitch, g_last); // (no hold: exactly the lane as before)
        for (int i = 0; i < g_count; ++i)
            wN[i] = bN[i], wF[i] = bF[i];
        return;
    }
    const int confirm = Confirm();
    promptfit::g_rowsFirst = views::HudNNStrip();
    auto left = [&](float y0, float y1, float right) { return Left(W, H, y0, y1, right); };
    auto lowest = [](float x0, float x1, float below) { return winplates::LowestKeepOut(x0, x1, below); };
    // the key: the lane without any word
    HoldCache key;
    {
        Placed none;
        int dr = 0;
        promptfit::LaneLayout(W, H, g_count, confirm, bN, bF, ph, pitch, winplates::NeuroNetBottom(), left, lowest, none, dr, nullptr, 0,
                              g_pageRule);
        key.ok = true, key.W = W, key.H = H, key.n = g_count, key.mode = none.mode, key.rx0 = none.rx0, key.ry0 = none.ry0;
        key.page = g_pageRule != nullptr, key.floor = g_pageRule ? g_pageRule->floor : 0.0f;
        const float by0 = H * deckmode::LaneTopH();
        key.aboveLeft = left(by0 - wordH - H * 0.002f, by0, W * (1.0f - deckmode::SideW()));
        for (int i = 0; i < g_count; ++i)
            key.bN[i] = bN[i], key.bF[i] = bF[i], key.hold[i] = hold[i], key.use[i] = none.use[i];
    }
    if (key.Same(g_holdCache))
    {
        g_plan = g_holdCache.plan;
        for (int i = 0; i < g_count; ++i)
        {
            const float e = promptfit::HoldExtra(g_plan.at[i], gls[i], lbl[i], d);
            wN[i] = bN[i] + e, wF[i] = bF[i] + e;
        }
        Layout(W, H, wN, wF, ph, pitch, g_last);
        return;
    }
    ++g_holdRuns;
    g_plan = promptfit::LaneHold(W, H, g_count, confirm, bN, bF, gls, lbl, hold, d, ph, pitch, wordH, winplates::NeuroNetBottom(),
                                 left, lowest, g_last, g_dropped, wN, wF, g_pageRule);
    key.plan = g_plan;
    g_holdCache = key;
}

// The lane on the HUD bus (v2) for the subtitles: a docked non-modal screen with the pills at the bottom.
static void PublishLane(const Placed* p, float W, float H)
{
    if (!g_host || !g_host->GetHudBus)
        return;
    const HudBus* bus = g_host->GetHudBus();
    if (!bus || !bus->PublishLane)
        return;
    HudLane l{};
    l.frame = ++g_lanePublished;
    if (p && (p->mode == Mode::Row || p->mode == Mode::Rows || p->mode == Mode::Column) && baseinfo::Docked() &&
        !winplates::ModalShown())
    {
        l.inUse = 1;
        l.column = p->mode == Mode::Column ? 1 : 0;
        l.rect = {p->rx0 / W, p->ry0 / H, p->rx1 / W, p->ry1 / H};
    }
    bus->PublishLane(&l);
}

// The open windows' floor on the HUD bus (v3) for the subtitles: per slice of the screen's width the lowest bottom edge of
// uiskin's keep-outs this frame (pixels -> fractions); `have` false = nothing known (count 0).
static void PublishFloor(bool have, float W, float H)
{
    if (!g_host || !g_host->GetHudBus)
        return;
    const HudBus* bus = g_host->GetHudBus();
    if (!bus || !bus->PublishFloor)
        return;
    static u32 frame = 0;
    HudFloor f{};
    f.frame = ++frame;
    if (have && W > 0 && H > 0 && baseinfo::Docked())
    {
        f.count = kHudFloorSlices;
        for (int i = 0; i < kHudFloorSlices; ++i)
            f.bottom[i] = winplates::LowestKeepOut(W * i / kHudFloorSlices, W * (i + 1) / kHudFloorSlices, 0) / H;
    }
    bus->PublishFloor(&f);
}

static void Fallback(const Placed& p, int sw, int sh)
{
    if (p.mode != Mode::Top && p.mode != Mode::Below)
        return;
    const std::string key = g_screen + "/" + ModeName(p.mode) + "/" + std::to_string(sw) + "x" + std::to_string(sh);
    if (g_fallbackLogged.insert(key).second)
        Log("promptbar: %s - no bottom row or column fits at %dx%d: %s lane (last resort)", g_screen.c_str(), sw, sh,
            p.mode == Mode::Top ? "the top" : "the below-obstacle");
}

// The lane just laid out (g_last) against the one in use (`before`): promptfit::PillSteady decides, and a lane that has not
// stood long enough gives way to the one in use, its plan with it. The subtitles get what is drawn (PublishLane comes after).
static promptfit::PillSteady g_steady;
static void HoldLane(const Placed& before, const promptfit::HoldPlan& planBefore, float W, float H, const float* widths)
{
    // (the hold keeps pills from flickering, never over a panel: the infocard's plate opened under the bottom row, which stood on it for the wait, the maintainer, 6 Nov 2026)
    if (before.mode == Mode::None || winplates::Blocked(before.rx0, before.ry0, before.rx1, before.ry1))
        g_steady.NewLane();
    promptfit::LaneKey k;
    k.mode = g_last.mode, k.x0 = static_cast<int>(g_last.rx0), k.y0 = static_cast<int>(g_last.ry0);
    k.x1 = static_cast<int>(g_last.rx1), k.y1 = static_cast<int>(g_last.ry1);
    unsigned long long layout = 1469598103934665603ULL;
    auto mix = [&](int v) { layout = (layout ^ static_cast<unsigned>(v)) * 1099511628211ULL; };
    mix(static_cast<int>(W)), mix(static_cast<int>(H)), mix(g_count);
    for (int i = 0; i < g_count; ++i)
        mix(static_cast<int>(widths[i] * 4));
    if (!g_steady.Accept(k, layout, flclock::WallMs64()))
        g_last = before, g_plan = planBefore;
}

// Extended HUD 2's look (docs\design\hud2_skin.md 5; the mock tools\uimock\hud2x.py `pills`): one glass pill per prompt
// (glyph 0.032 H + the verb in Agency FB 0.026 H), 0.040 H tall. `page`: a HUD 2 page's prompts, every one of them, by its rule.
static void DrawHud2(void* device, int sw, int sh, bool visible, bool page)
{
    const float H = static_cast<float>(sh), W = static_cast<float>(sw);
    const uiopt::UiOptions& o = uiopt::Get();
    // (HUD 2's text size: hud2kit rebuilds its fonts when it changes)
    const float k = std::min(1.5f, std::max(0.8f, o.textSize / 100.0f));
    if (!hud2kit::Begin(device, sw, sh, std::max(8, static_cast<int>(0.026f * H * k + 0.5f))))
        return;
    hud2kit::SetAlpha(1), hud2kit::SetOffset(0, 0);
    const float size = H * 0.026f, g = hudsize::SignH(H), half = H * 0.020f, pitch = H * 0.010f, pad = H * 0.012f;
    const float floorSize = std::min(size, hud2kit::TextFloor()); // the fit rule's floor (0.024 H, >= 14 px)
    // a hold action writes the small dim word HOLD BEFORE its glyph, at the floor; where that
    // would cost a pill or change the lane, the cascade of promptfit.h (above the glyph, in the ring, one shared word,
    // the outline alone) - the widths include the word, so the lane's fallbacks act on the real pill
    promptfit::HoldDims d;
    d.word = hud2kit::TextWidth(L"HOLD", floorSize), d.gapBefore = promptfit::GapBefore(g), d.ringChord = promptfit::RingChord(g);
    float bN[kMax] = {}, bF[kMax] = {}, gls[kMax] = {}, lbl[kMax] = {}, wN[kMax] = {}, wF[kMax] = {}, bS[kMax] = {};
    bool hold[kMax] = {};
    for (int i = 0; i < g_count; ++i)
    {
        const Prompt& p = g_items[i];
        const float g2 = p.btn2 != glyphs::COUNT ? hud2kit::GlyphWidth(p.btn2, g) + H * 0.006f : 0;
        gls[i] = hud2kit::GlyphWidth(p.btn, g) + g2, hold[i] = p.hold;
        lbl[i] = hud2kit::TextWidth(p.label ? p.label : L"", floorSize);
        bN[i] = promptfit::PillWidth(H, gls[i], hud2kit::TextWidth(p.label ? p.label : L"", size));
        bF[i] = promptfit::PillWidth(H, gls[i], lbl[i]);
        bS[i] = p.hold ? 0 : H * 0.024f + std::max(gls[i], hud2kit::TextWidth(p.label ? p.label : L"", size));
    }
    if (g_screen == "chat" && osk::ChatBlock())
    {
        // the chat's keyboard under HUD 2: its pills under it in the typing block's room
        // (core\ui\typeblock.h), their labels at the fit rule's floor where two rows do not hold them at their size
        const typeblock::Block blk = typeblock::Pad(W, H, o.textSize / 100.0f, deckmode::SideW(), deckmode::LaneBottomH());
        Placed p;
        const float* widths = bN;
        if (typeblock::Pills(blk.pills, H, g_count, bN, pitch, p.x0, p.cy) > typeblock::kPillRows)
            widths = bF, p.atFloor = true, typeblock::Pills(blk.pills, H, g_count, bF, pitch, p.x0, p.cy);
        p.mode = Mode::Rows, p.rx0 = W, p.ry0 = H, p.rx1 = blk.pills.x1, p.ry1 = blk.pills.y1;
        for (int i = 0; i < g_count; ++i)
        {
            p.use[i] = true, p.w[i] = widths[i];
            p.rx0 = std::min(p.rx0, p.x0[i]), p.ry0 = std::min(p.ry0, p.cy[i] - half);
            wN[i] = bN[i], wF[i] = bF[i];
        }
        g_last = p, g_plan = promptfit::HoldPlan{};
    }
    else
    {
        g_stackW = bS;
        promptfit::PageRule rule; // (a HUD 2 page: its own order, promptfit PageRule)
        int giveWay[kMax] = {};
        if (page)
            PageRuleFor(rule, giveWay);
        g_pageRule = page ? &rule : nullptr;
        const Placed before = g_last;
        const promptfit::HoldPlan planBefore = g_plan;
        LayoutHold(W, H, bN, bF, gls, lbl, hold, d, 2 * half, pitch, floorSize, wN, wF);
        g_stackW = nullptr, g_pageRule = nullptr;
        CentreLane(W, H, g_last);
        HoldLane(before, planBefore, W, H, bN);
    }
    for (int i = 0; i < g_count; ++i) // (a word above its pill belongs to the lane's area: the subtitles keep clear of it)
        if (g_last.use[i] && promptfit::Raised(g_plan.at[i]))
            g_last.ry0 = std::min(g_last.ry0, g_last.cy[i] - half - H * 0.001f - floorSize);
    const float* w = g_last.w;
    const float labelSize = g_last.atFloor ? floorSize : size;
    PublishLane(&g_last, W, H);
    Fallback(g_last, sw, sh);
    if (!visible)
    {
        hud2kit::End();
        return;
    }
    float lastY = -1;
    for (int i = 0; i < g_count; ++i)
    {
        if (!g_last.use[i])
            continue;
        const Prompt& p = g_items[i];
        const float x0 = g_last.x0[i], y = g_last.cy[i], x1 = x0 + w[i];
        if (y != lastY)
            ++g_rows, lastY = y;
        if (g_last.stack[i]) // two slots tall: the glyphs over the whole word
        {
            const float tall = 2 * half + H * 0.004f, a = p.enabled ? 1.0f : 0.45f;
            hud2kit::Plate(x0, y - tall, x1, y + tall, H * 0.008f, hud2kit::kTL | hud2kit::kTR | hud2kit::kBR | hud2kit::kBL, 205 / 255.0f, hud2kit::kChrome, 80 / 255.0f);
            const float gw = hud2kit::GlyphWidth(p.btn, g), g2 = p.btn2 != glyphs::COUNT ? hud2kit::GlyphWidth(p.btn2, g) + H * 0.006f : 0;
            float cx = (x0 + x1) / 2 - (gw + g2) / 2;
            hud2kit::Glyph(p.btn, cx + gw / 2, y - tall / 2, g, hud2kit::Argb(hud2kit::kChrome, a), false);
            if (p.btn2 != glyphs::COUNT)
                hud2kit::Glyph(p.btn2, cx + gw + g2 - (g2 - H * 0.006f) / 2, y - tall / 2, g, hud2kit::Argb(hud2kit::kChrome, a), false);
            hud2kit::Text((x0 + x1) / 2, y + tall / 2, p.label ? p.label : L"", size, hud2kit::Argb(hud2kit::kInk, a), hud2kit::Center);
            NotePlate(x0, y - tall, x1, y + tall);
            ++g_drawn;
            continue;
        }
        hud2kit::Plate(x0, y - half, x1, y + half, H * 0.008f, hud2kit::kTL | hud2kit::kTR | hud2kit::kBR | hud2kit::kBL,
                       205 / 255.0f, hud2kit::kChrome, 80 / 255.0f);
        const float a = p.enabled ? 1.0f : 0.45f;
        const u32 wordArgb = hud2kit::Argb(hud2kit::kChrome, a * 0.85f); // the small dim word: chrome, not the label's ink
        const promptfit::WordAt at = g_plan.at[i];
        const float gw = hud2kit::GlyphWidth(p.btn, g);
        float cx = x0 + pad;
        if (at == promptfit::WordAt::Before)
            cx += hud2kit::Text(cx, y, L"HOLD", floorSize, wordArgb) + d.gapBefore;
        // (Above: the glyph slot widened by the word's excess, the word centred over it, just above the pill)
        const float extra = at == promptfit::WordAt::Above ? promptfit::HoldExtra(at, gls[i], lbl[i], d) : 0.0f;
        if (at == promptfit::WordAt::Above)
            hud2kit::Text(cx + (gls[i] + extra) / 2, y - half - H * 0.001f - floorSize / 2, L"HOLD", floorSize, wordArgb,
                          hud2kit::Center);
        else if (at == promptfit::WordAt::Ring) // (b): in the broken ring's top gap (only where it fits at the floor)
            hud2kit::Text(cx + gw / 2, y - g * 0.62f, L"HOLD", floorSize, wordArgb, hud2kit::Center);
        cx += extra / 2;
        hud2kit::Glyph(p.btn, cx + gw / 2, y, g, hud2kit::Argb(hud2kit::kChrome, a), p.hold);
        cx += gw;
        if (p.btn2 != glyphs::COUNT)
        {
            const float g2 = hud2kit::GlyphWidth(p.btn2, g) + H * 0.006f;
            hud2kit::Glyph(p.btn2, cx + H * 0.006f + (g2 - H * 0.006f) / 2, y, g, hud2kit::Argb(hud2kit::kChrome, a), p.hold);
            cx += g2;
        }
        cx += extra / 2;
        if (at == promptfit::WordAt::OverLabel) // (b2): over the label's start, just above the pill
            hud2kit::Text(cx + H * 0.010f, y - half - H * 0.001f - floorSize / 2, L"HOLD", floorSize, wordArgb);
        hud2kit::Text(cx + H * 0.010f, y, p.label ? p.label : L"", labelSize, hud2kit::Argb(hud2kit::kInk, a));
        if (p.progress > 0) // a hold's sweep along the pill's foot
            hud2kit::Rect(x0, y + half - H * 0.004f, w[i] * (p.progress > 1 ? 1 : p.progress), H * 0.004f,
                          hud2kit::Argb(hud2kit::kActive, 1));
        const float wordTop = at == promptfit::WordAt::Ring ? y - g * 0.62f - floorSize / 2 : promptfit::Raised(at) ? y - half - H * 0.001f - floorSize : y - half;
        NotePlate(x0, std::min(y - half, wordTop), x1, y + half);
        ++g_drawn;
    }
    hud2kit::End();
}

// The classic look (ui_style 0): glyph + label pairs on a soft dark gradient - the same places.
static void DrawClassic(int sw, int sh, bool visible)
{
    g_plan = promptfit::HoldPlan(); // (the classic look keeps its HOLD after the label: no cascade)
    const float H = static_cast<float>(sh), W = static_cast<float>(sw);
    const uiopt::UiOptions& o = uiopt::Get();
    const uikit::Fonts& f = uikit::FontsFor(sh, o.textSize);
    if (!f.ok)
        return;
    const float gh = hudsize::SignH(H), gap = gh * 0.3f, pitch = gh * 1.1f, rowH = RowH(H, f.label);
    // the fit rule's floor for the label font (0.024 H x text_size): a scale under 1 only where the label is above it
    const float floorPx = textfit::MinSize(H);
    const float scale = f.label.px > 0 ? std::min(1.0f, floorPx / static_cast<float>(f.label.px)) : 1.0f;
    float wN[kMax] = {}, wF[kMax] = {};
    for (int i = 0; i < g_count; ++i)
    {
        const Prompt& p = g_items[i];
        float x = glyphs::Width(p.btn, gh) + gap;
        if (p.btn2 != glyphs::COUNT)
            x += glyphs::Width(p.btn2, gh) + gap;
        if (p.hold)
            x += gap * 0.7f + static_cast<float>(render::TextWidth(f.body, L"HOLD"));
        const float lw = static_cast<float>(render::TextWidth(f.label, p.label));
        wN[i] = x + lw, wF[i] = x + lw * scale;
    }
    const Placed before = g_last;
    Layout(W, H, wN, wF, rowH, pitch, g_last);
    HoldLane(before, g_plan, W, H, wN);
    const float* w = g_last.w;
    const float labelScale = g_last.atFloor ? scale : 1.0f;
    PublishLane(&g_last, W, H);
    Fallback(g_last, sw, sh);
    if (visible && g_foot > 0)
        hudplaces::Say(hudplaces::Who::Prompts, {{g_last.rx0, g_last.ry0, g_last.rx1, g_last.ry1}}, flclock::WallMs64());
    if (!visible || !render::Begin(f.label))
        return;
    // the gradient behind each row's run of pills (one per distinct centre line)
    for (int i = 0; i < g_count; ++i)
    {
        if (!g_last.use[i])
            continue;
        bool first = true;
        for (int j = 0; j < i; ++j)
            first &= !(g_last.use[j] && g_last.cy[j] == g_last.cy[i]);
        if (!first)
            continue;
        float x0 = g_last.x0[i], x1 = g_last.x0[i] + w[i];
        for (int j = i + 1; j < g_count; ++j)
            if (g_last.use[j] && g_last.cy[j] == g_last.cy[i])
                x0 = std::min(x0, g_last.x0[j]), x1 = std::max(x1, g_last.x0[j] + w[j]);
        const float y0 = g_last.cy[i] - rowH * 0.5f - H * 0.004f;
        render::Gradient(x0 - H * 0.02f, y0, x1 - x0 + H * 0.04f, rowH + H * 0.008f, 0x00000000, 0x90000000, 0x90000000,
                         0x00000000);
        ++g_rows;
    }
    const u32 text = uidraw::kText, dim = 0xFFB9C7D2;
    for (int i = 0; i < g_count; ++i)
    {
        if (!g_last.use[i])
            continue;
        const Prompt& p = g_items[i];
        float x = g_last.x0[i];
        const float cy = g_last.cy[i], y = cy - gh * 0.5f;
        if (p.progress > 0) // a hold's sweep: a fill under the pair, growing with the hold
            render::Box(x - gap * 0.5f, y + gh + 2, (w[i] + gap) * (p.progress > 1 ? 1 : p.progress),
                        (H * 0.003f < 2 ? 2 : H * 0.003f), 0xFFE0B050);
        // every prompt here is menu grammar: an A / B pill shows the button that accepts / goes back (glyphs::Menu)
        glyphs::Draw(glyphs::Menu(p.btn), x + glyphs::Width(p.btn, gh) * 0.5f, cy, gh, p.enabled ? 0.95f : 0.45f);
        x += glyphs::Width(p.btn, gh) + gap;
        if (p.btn2 != glyphs::COUNT)
        {
            glyphs::Draw(glyphs::Menu(p.btn2), x + glyphs::Width(p.btn2, gh) * 0.5f, cy, gh, p.enabled ? 0.95f : 0.45f);
            x += glyphs::Width(p.btn2, gh) + gap;
        }
        if (labelScale < 0.995f)
            render::TextScaled(x, cy - f.label.lineHeight * labelScale * 0.5f, p.label, p.enabled ? text : uidraw::kDisabled,
                               labelScale);
        else
            render::Text(x, cy - f.label.lineHeight * 0.5f, p.label, p.enabled ? text : uidraw::kDisabled);
        x += static_cast<float>(render::TextWidth(f.label, p.label)) * labelScale;
        if (p.hold)
        {
            render::SetFont(f.body);
            render::Text(x + gap * 0.7f, cy - f.body.lineHeight * 0.5f, L"HOLD", dim);
            render::SetFont(f.label);
        }
        NotePlate(g_last.x0[i] - gap * 0.5f, cy - rowH * 0.5f - H * 0.004f, g_last.x0[i] + w[i] + gap * 0.5f, cy + rowH * 0.5f + H * 0.004f);
        ++g_drawn;
    }
    render::End(false);
}

// The frame-by-frame record of Draw's decision (Trace). Only a change is kept, so a steady screen costs one compare.
struct TraceRow
{
    u32 frame = 0;
    ULONGLONG at = 0;
    bool fresh = false, wanted = false, visible = false, pending = false;
    int mode = -1, count = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int help = 0; // the game's hover help on screen: 1 ToolTip, 2 Rollover
    u32 hovered = 0;
    bool Same(const TraceRow& o) const
    {
        return fresh == o.fresh && wanted == o.wanted && visible == o.visible && pending == o.pending && mode == o.mode &&
               count == o.count && x0 == o.x0 && y0 == o.y0 && x1 == o.x1 && y1 == o.y1 && help == o.help &&
               hovered == o.hovered;
    }
};
static constexpr int kTraceRows = 256;
static TraceRow g_trace[kTraceRows];
static u32 g_traceChanges = 0, g_traceFrames = 0;
static bool g_traceFresh = false;
static int g_tracePriority = 0; // the frame's priority as Draw found it (DrawFrame clears it)

// The hover help's two top-level controls on screen this frame (found again ten times a second; two byte reads a frame).
static int HoverHelpBits()
{
    static u32 tip = 0, roll = 0;
    static ULONGLONG foundAt = 0;
    const ULONGLONG now = flclock::WallMs64();
    if (now - foundAt > 100)
    {
        foundAt = now;
        tip = static_cast<u32>(ui::FindControl("ToolTip")), roll = static_cast<u32>(ui::FindControl("Rollover"));
    }
    u8 a = 0, b = 0;
    return (tip && safemem::Read(tip + 0x6C, &a, 1) && (a & 3) == 3 ? 1 : 0) |
           (roll && safemem::Read(roll + 0x6C, &b, 1) && (b & 3) == 3 ? 2 : 0);
}

static void TraceFrame()
{
    ++g_traceFrames;
    TraceRow r;
    r.help = HoverHelpBits(), r.hovered = static_cast<u32>(ui::Hovered());
    r.frame = g_traceFrames, r.at = flclock::WallMs64();
    r.fresh = g_traceFresh, r.wanted = g_traceFresh && Wanted(g_tracePriority);
    r.visible = g_visible, r.pending = g_pending, r.mode = static_cast<int>(g_last.mode), r.count = g_count;
    r.x0 = static_cast<int>(g_last.rx0), r.y0 = static_cast<int>(g_last.ry0);
    r.x1 = static_cast<int>(g_last.rx1), r.y1 = static_cast<int>(g_last.ry1);
    if (g_traceChanges && r.Same(g_trace[(g_traceChanges - 1) % kTraceRows]))
        return;
    g_trace[g_traceChanges++ % kTraceRows] = r;
}

static void DrawFrame();
void Draw()
{
    g_traceFresh = g_fresh, g_tracePriority = g_priority;
    DrawFrame();
    TraceFrame();
}

std::string Trace(bool reset)
{
    std::ostringstream o;
    const u32 kept = std::min<u32>(g_traceChanges, kTraceRows);
    o << "prompttrace frames=" << g_traceFrames << " changes=" << g_traceChanges << " kept=" << kept << "\n";
    for (u32 i = g_traceChanges - kept; i < g_traceChanges; ++i)
    {
        const TraceRow& r = g_trace[i % kTraceRows];
        o << "  f" << r.frame << " t" << r.at << " fresh=" << r.fresh << " wanted=" << r.wanted << " visible=" << r.visible
          << " pending=" << r.pending << " lane=" << ModeName(static_cast<Mode>(r.mode)) << " count=" << r.count << " area=" << r.x0
          << "," << r.y0 << ".." << r.x1 << "," << r.y1 << " help=" << r.help << " hov=" << std::hex << r.hovered << std::dec
          << "\n";
    }
    if (reset)
        g_traceChanges = 0, g_traceFrames = 0;
    return o.str();
}

static void DrawFrame()
{
    g_drawn = 0, g_rows = 0, g_dropped = 0, g_nPlates = 0;
    // the skin's overlay pieces first (the confirm's focus over its own dimming box): the one overlay call this
    // component and the skin share, so the controller's frame needs no extra call
    const bool own = views::SkinOn() && g_host && g_host->GetD3DDevice && views::HudDrawOver(g_host->GetD3DDevice());
    const bool wanted = LaneWanted();
    const int priority = g_priority;
    if (own) // (a Neural Net window on its way to HUD 2's page: the page brings its own prompts)
        g_fresh = false, g_priority = 0;
    if (!g_fresh)
    {
        g_visible = false;
        g_count = 0;
        g_last = Placed();
        PublishLane(nullptr, 1, 1); // (no lane: the subtitles' placement as before at once)
        PublishFloor(false, 1, 1);
        return;
    }
    g_fresh = false;
    g_priority = 0;
    // A HUD 2 page (its prompts at the base priority while a page stands: winplates::g_pageFloor) keeps every prompt it set;
    // every other screen its first five, as before (promptfit kScreenMax)
    const bool page = priority == 0 && winplates::g_pageFloor > 0;
    if (!page && g_count > promptfit::kScreenMax)
        g_count = promptfit::kScreenMax;
    g_pageNow = page;
    const uiopt::UiOptions& o = uiopt::Get();
    const ULONGLONG now = flclock::WallMs64();
    // CONTEXTUAL in a room: shown while the player moves and acts, gone a few seconds after the last of it (the maintainer, 7 Nov 2026, as the HUD's contextual
    // rule; before, a room showed them 3 s the first time it was seen, then never: "they disappear immediately"). A new room and new words count as an action
    std::wstring words;
    for (int i = 0; i < g_count; ++i)
        words += g_labels[i] + L"|";
    float raw[6] = {};
    u32 held = 0;
    if (views::padflight.Raw)
        views::padflight.Raw(raw, &held);
    // (a stick held still moves the cursor: movement. Past the deadzone already: a light push reads 0.08)
    const bool moving = fabsf(raw[0]) > 0.05f || fabsf(raw[1]) > 0.05f || fabsf(raw[2]) > 0.05f || fabsf(raw[3]) > 0.05f;
    // (the words that count are the room's own, SetAmbient's: a page standing over the room on its screen - the CHAT page, whose game
    // window kept the room's words - sets its own while it stands, shown anyway, and the room's words coming back after it are no new
    // words; a new screen, INVENTORY's, still is: audit 185_ U5 STATE 10)
    if (g_screen != g_timedScreen || (g_ambient && words != g_timedWords) || moving)
        g_activeAt = now;
    g_timedScreen = g_screen;
    if (g_ambient)
        g_timedWords = words;
    g_seen.insert(g_screen);
    const u32 padAt = device::LastPadTick(), kMs = static_cast<u32>(kContextualSec * 1000);
    const bool timer = now - g_activeAt < kMs || (padAt && flclock::WallMs() - padAt < kMs);
    const bool pendingHeld = g_steady.Shown(g_pending, now); // (a gap of a few frames, the buy button's on a buy, never shows)
    g_visible = wanted && (o.promptBar == 1 || !g_ambient || pendingHeld || timer);
    void* device = g_host && g_host->GetD3DDevice ? g_host->GetD3DDevice() : nullptr;
    int sw = 0, sh = 0;
    if (wanted && device)
    {
        render::SetDevice(device);
        glyphs::SetDevice(device);
    }
    if (!wanted || !device || !render::ScreenSize(sw, sh) || sh < 100)
    {
        g_visible = false;
        g_last = Placed();
        PublishLane(nullptr, 1, 1);
        PublishFloor(false, 1, 1);
        return;
    }
    // (the layout runs while the pills have faded too: the lane stays stable for the subtitles)
    PublishFloor(true, static_cast<float>(sw), static_cast<float>(sh));
    CollectExtra(static_cast<float>(sw), static_cast<float>(sh), priority);
    if (views::SkinOn()) // ui_style HUD 2: the glass pills
        DrawHud2(device, sw, sh, g_visible, page);
    else
    {
        g_count = std::min(g_count, promptfit::kScreenMax); // (the classic look: its five and its order, whatever stands)
        DrawClassic(sw, sh, g_visible);
    }
}

void Shutdown() {}

std::string Status()
{
    std::ostringstream o;
    o << "promptbar screen=" << (g_screen.empty() ? "-" : g_screen) << " count=" << g_count << " pending=" << g_pending
      << " visible=" << g_visible << " drawn=" << g_drawn << " rows=" << g_rows << " dropped=" << g_dropped
      << " lane=" << ModeName(g_last.mode) << " mode=" << uiopt::Get().promptBar << " seen=" << g_seen.size()
      << " widest=" << static_cast<int>(g_last.widest) << " column=" << static_cast<int>(g_last.column)
      << " area=" << static_cast<int>(g_last.rx0) << "," << static_cast<int>(g_last.ry0) << ".."
      << static_cast<int>(g_last.rx1) << "," << static_cast<int>(g_last.ry1);
    o << " atFloor=" << g_last.atFloor << " hold=" << promptfit::HoldStepName(g_plan.step) << " holdRuns=" << g_holdRuns
      << " page=" << g_pageNow;
    // the prompts themselves ("Y LAUNCH, LB+RB ROOM"): what the screen offers, for the tests
    o << " items='";
    for (int i = 0; i < g_count; ++i)
        o << (i ? ", " : "") << glyphs::Name(g_items[i].btn)
          << (glyphs::Menu(g_items[i].btn) != g_items[i].btn ? std::string("=") + glyphs::Name(glyphs::Menu(g_items[i].btn))
                                                               : std::string()) // drawn as (confirm_button 1)
          << (g_items[i].btn2 != glyphs::COUNT ? std::string("+") + glyphs::Name(g_items[i].btn2) : std::string()) << " "
          << text::Utf8(g_labels[i]);
    o << "'";
    if (g_last.mode == Mode::Row || g_last.mode == Mode::Rows || g_last.mode == Mode::Column || g_last.mode == Mode::Below)
    {
        char r[96];
        sprintf_s(r, " area=%.0f,%.0f-%.0f,%.0f", g_last.rx0, g_last.ry0, g_last.rx1, g_last.ry1);
        o << r;
    }
    return o.str();
}
} // namespace promptbar
