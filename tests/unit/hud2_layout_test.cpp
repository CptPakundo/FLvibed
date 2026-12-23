// HUD 2's layout core (modules\hud\src\hud2_layout.h, UI_HUD2_PRESETS.md 6 step 5; UI_HUD2.md 3.4): Standard's
// rectangles equal today's HUD (the ComputeLayout of 2b6062ac, frozen below as Ref - with the maintainer's deliberate moves:
// A5's 0.15 ship panel, decision 3's narrow loadout and its stacked cross and decision 4's context lanes, hud2_presets.md 2.1;
// the lanes above the panels instead of the centred fallback line and the lower centre's top Out::clearY0, hud2_flight.md 1.5 -
// the lanes' own geometry tested in tests\unit\promptfit_test.cpp) at 3840x2160, 1920x1080, 4:3, 5:4,
// 16:10 and 21:9, pad and keyboard-and-mouse, large scales, a typing player, an alert under the dialogue panel and the
// context line stepping aside (within 1 px, and bit for bit: the core keeps today's float expressions); the numbers it
// takes from the spec's data are today's (the card's 0.215, the loadout's 0.15, the context line's 0.915, the ring's
// 0.10, the margins, the aspect factors); Standard's plates stay out of its zones (the lint's own zone rule,
// hud2_lint.h ZonesOf / InZone); the letterbox suppresses what it did before; a preset rule with budget suppression drops
// the next element of its order while the plates are over the cap, and Standard's rules (none) never do.
#include "../../modules/hud/src/hud2_layout.h"
#include "../../modules/hud/src/hud2_lint.h"
#include "../../modules/hud/src/hud2_notice.h"

#include "test.h"

namespace
{
using hud2layout::Frame;
using hud2layout::Out;
namespace hp = uimeta::hud2p;

// Today's ComputeLayout (hud2.cpp at 2b6062ac), the rectangle maths verbatim over the core's inputs: the reference
// Standard must keep.
struct RefOut
{
    float k, mx, my, cx, cy, R;
    float tgtX0, tgtY0, tgtX1, tgtY1, navMaxX, navX0, navY0, navX1, navY1, thrY0, thrY1;
    float shipX0, shipY0, shipX1, shipY1, loX0, loY0, loX1, loY1;
    float consX0, consY0, consX1, consY1;
    int nCtx;
    float ctxY, ctxX0, ctxX1, ctxTop, ctxW[3], ctxX[3], ctxPY[3];
    bool fallback;
    promptfit::HoldPlan ctxPlan;
    float alertY, alertX0, alertX1, alertY1;
};
RefOut Ref(const Frame& f)
{
    RefOut L = {};
    const float W = f.W, H = f.H;
    L.k = promptfit::Hud2Scale(W, H, f.hudScale, f.textSize, f.kbm);
    const float k = L.k;
    // the margins: the spec's (0.05 until 0.2.0; top = bottom)
    L.mx = hp::kMarginSideW * W, L.my = hp::kMarginTop * H, L.cx = W / 2, L.cy = H / 2, L.R = 0.10f * H * k;
    L.tgtX1 = W - L.mx, L.tgtX0 = L.tgtX1 - 0.36f * H * k, L.tgtY0 = L.my, L.tgtY1 = L.my + (f.kbm ? 0.21f : 0.17f) * H * k;
    L.navMaxX = std::max(L.mx + 0.25f * H * k, std::min(L.mx + 0.62f * H * k, L.tgtX0 - 0.42f * H));
    L.navX0 = L.mx - 0.02f * H, L.navY0 = L.my - 0.01f * H, L.navY1 = L.my + (f.kbm ? 0.338f : 0.29f) * H * k;
    L.navX1 = f.navRight > 0 ? std::min(f.navRight + 0.01f * H, L.navMaxX) : L.navMaxX;
    L.thrY0 = f.target ? L.tgtY1 : L.tgtY0 - 0.02f * H * k; // (its bottom after the loadout: the rows by their room, below)
    // (the ship panel 0.15 tall, was 0.17: the maintainer's A5, 31 Oct 2026 - "keep these panels at identical height", the
    // loadout's 0.15; the one deliberate change to today's Standard here, hud2_presets.md 2.1)
    // (0.31 wide, was 0.40: the maintainer's "wasted space", 31 Oct 2026 - the icon column sized to its content, hud2_presets.md 2.1)
    L.shipX0 = L.mx, L.shipX1 = L.mx + 0.31f * H * k, L.shipY1 = H - L.my, L.shipY0 = L.shipY1 - 0.15f * H * k;
    // (the loadout's base panel 0.40 / K&M 0.44 with the consumables' cross stacked on its right end, 0.20 x 0.15 / K&M
    // 0.16 + 2 keys x 0.13, 0.012 above it: the maintainer's decision 3, 31 Oct 2026 - was 0.62 / 0.66 with the cross inside)
    const float loH = 0.15f;
    L.loX1 = W - L.mx, L.loX0 = L.loX1 - (f.kbm ? 0.44f : 0.40f) * H * k, L.loY1 = H - L.my, L.loY0 = L.loY1 - loH * H * k;
    {
        const float consW = f.kbm ? 0.16f * H * k + 2 * (f.m.slotKeyW > 0 ? f.m.slotKeyW : 0.03f * H * k) : 0.20f * H * k;
        L.consX1 = L.loX1, L.consX0 = L.consX1 - consW, L.consY1 = L.loY0 - 0.008f * H * k,
        L.consY0 = L.consY1 - (f.kbm ? 0.104f : 0.136f) * H * k;
    }
    // the list's rows: no more than fit above the loadout's cross with 0.02 H of air and the "+n" line's room (3..10: the
    // rule hud2_data.cpp gave the contact list's 10 Hz fill; unit S5, 3 Dec 2026, made it the layout's for every model -
    // 10 rows ran under the cross at k 1.3), the list's bottom from them
    {
        const float room = std::min(L.loY0, L.consY0) - 0.02f * H - (L.thrY0 + (0.034f + 0.022f + 0.022f + 0.03f) * H * k);
        const int rows = std::min(f.listRows, std::clamp(static_cast<int>(room / (0.042f * H * k)), 3, 10));
        const bool more = f.listMore || rows < f.listRows;
        L.thrY1 = L.thrY0 + 0.034f * H * k + 0.022f * H * k + (0.022f + 0.042f * rows) * H * k + (more ? 0.03f * H * k : 0.0f);
        if (f.kbm && rows == 0) // (the header alone: an empty contact list's NONE line not counted, S5 w3)
            L.thrY1 = L.thrY0 + 0.06f * H * k;
    }
    // the context prompts in two lanes beside the bottom panels, never in the bottom-centre band 0.40-0.60 W (the maintainer's
    // decision 4, 31 Oct 2026; was one line centred between the panels): promptfit.h's lanes and their hold cascade
    // (their own tests: tests\unit\promptfit_test.cpp), squeezed to two floor ems of label; both lanes closed = the same two
    // lanes above the panels (hud2_flight.md 1.5: the centred line there crossed the lower centre), else no prompt
    {
        const int n = std::min(f.m.nCtx, f.combat ? 2 : 3); // (the preset's pill caps)
        L.nCtx = 0, L.ctxY = 0.915f * H, L.fallback = false, L.ctxX0 = L.ctxX1 = 0;
        const promptfit::LaneGeom g = promptfit::ContextLanes(W, H, k, L.shipX1, L.loX0, 0.915f, 0.40f, 0.60f);
        float minW[3];
        for (int i = 0; i < 3; ++i)
            minW[i] = f.m.base[i] - f.m.label[i] + std::min(f.m.label[i], 2.0f * std::max(0.024f * H, 14.0f));
        promptfit::LanesPlaced c;
        float w[3] = {};
        auto place = [&](const promptfit::LaneGeom& lanes)
        {
            L.ctxPlan = promptfit::HoldPlan();
            if (f.m.ctxMeasured)
            {
                const promptfit::LanesHold h = promptfit::PlaceLanesHold(f.m.base, minW, f.m.glyph, f.m.label, f.m.hold,
                                                                         f.m.side, n, f.m.dims, f.m.ctxGap, lanes, H, k,
                                                                         f.m.ctxWord);
                c = h.c, L.ctxPlan = h.plan;
                for (int i = 0; i < 3; ++i)
                    w[i] = h.w[i];
            }
            else
                c = promptfit::PlaceLanes(nullptr, nullptr, f.m.side, n, f.m.ctxGap, lanes, H, k);
        };
        place(g);
        if (c.none)
        {
            L.fallback = true;
            const float top = std::min(L.shipY0, L.loY0);
            promptfit::LaneGeom up = promptfit::LanesAbove(W, H, k, L.mx, top, 0.40f, 0.60f);
            CHECK_NEAR(up.y0, top - 0.04f * H * k, 0.01);  // (the old centred line's baseline)
            CHECK(up.lx1 <= 0.40f * W && up.rx0 >= 0.60f * W); // never in the lower centre's columns
            // (GitHub issue 78: the right lane ends left of the consumables' cross its rows meet, by the lanes' clearance)
            for (int row = 0; row < 2; ++row)
            {
                const float y = up.y0 - row * up.pitch, half = 0.026f * H * k + 0.006f * H;
                if (L.consY0 < y + half && L.consY1 > y - half && L.consX0 < up.rx1 && L.consX1 > up.rx0)
                    up.rx1 = std::min(up.rx1, L.consX0 - (0.012f * H * k + 0.012f * H * k));
            }
            L.ctxY = up.y0;
            place(up);
        }
        // (the maintainer's prompt rule, decision 55: the prompts without a place beside the panels take the lanes above them,
        // above what stands, before one gives way)
        if (!c.none && !L.fallback && c.n < n && f.m.ctxMeasured)
        {
            const int at = c.n;
            const float half = 0.026f * H * k;
            float top = L.ctxY - half;
            for (int i = 0; i < at; ++i)
                top = std::min(top, promptfit::Raised(L.ctxPlan.at[i]) ? c.y[i] - half - (c.wrap[i] ? g.tall : 0.0f) - 0.001f * H - f.m.ctxWord
                                                                      : c.y[i] - half - (c.wrap[i] ? g.tall : 0.0f));
            promptfit::LaneGeom up = promptfit::LanesAbove(W, H, k, L.mx, std::min(L.shipY0, L.loY0), 0.40f, 0.60f);
            up.y0 = std::min(up.y0, top - 0.008f * H * k - half);
            for (int row = 0; row < 2; ++row)
            {
                const float y = up.y0 - row * up.pitch, hh = 0.026f * H * k + 0.006f * H;
                if (L.consY0 < y + hh && L.consY1 > y - hh && L.consX0 < up.rx1 && L.consX1 > up.rx0)
                    up.rx1 = std::min(up.rx1, L.consX0 - (0.012f * H * k + 0.012f * H * k));
            }
            float mw[3] = {};
            for (int i = 0; i < 3; ++i)
                mw[i] = minW[i];
            const promptfit::LanesHold h = promptfit::PlaceLanesHold(f.m.base + at, mw + at, f.m.glyph + at, f.m.label + at, f.m.hold + at,
                                                                     f.m.side + at, n - at, f.m.dims, f.m.ctxGap, up, H, k, f.m.ctxWord);
            for (int j = 0; j < h.c.n && at + j < 3; ++j)
                c.x[at + j] = h.c.x[j], c.y[at + j] = h.c.y[j], c.wrap[at + j] = h.c.wrap[j], w[at + j] = h.w[j], L.ctxPlan.at[at + j] = h.plan.at[j];
            if (h.c.n > 0)
                c.x0 = std::min(c.x0, h.c.x0), c.x1 = std::max(c.x1, h.c.x1), c.n = std::min(at + h.c.n, 3);
        }
        if (!c.none)
        {
            L.nCtx = c.n, L.ctxX0 = c.x0, L.ctxX1 = c.x1;
            for (int i = 0; i < c.n; ++i)
                L.ctxX[i] = c.x[i], L.ctxPY[i] = c.y[i], L.ctxW[i] = w[i];
        }
        else
            L.ctxPlan = promptfit::HoldPlan();
        L.ctxTop = L.ctxY - 0.03f * H;
        for (int i = 0; i < L.nCtx && i < 3; ++i) // (0.2.1: a squeezed prompt's label wraps, its plate rises by tall)
        {
            const float tall = c.wrap[i] ? g.tall : 0.0f;
            L.ctxTop = std::min(L.ctxTop, promptfit::Raised(L.ctxPlan.at[i])
                                              ? L.ctxPY[i] - 0.026f * H * k - tall - 0.001f * H - f.m.ctxWord
                                              : L.ctxPY[i] - 0.03f * H - tall);
        }
    }
    L.alertY = L.my;
    if (f.dlg.comm)
        L.alertY = std::max(L.alertY, f.dlg.y1 * H + 0.012f * H);
    const float aw = f.m.alertW;
    L.alertX0 = L.cx - aw / 2, L.alertX1 = L.cx + aw / 2;
    if (aw > 0 && (L.alertX1 > L.tgtX0 - 0.01f * H || L.alertX0 < L.navX1))
        L.alertY = std::max(L.alertY, (f.list ? L.thrY1 : L.tgtY1) + 0.012f * H);
    const float ringY0 = L.cy - L.R - 0.03f * H * k, ringY1 = L.cy + L.R + 0.04f * H * k;
    if (aw > 0 && L.alertY < ringY1 && L.alertY + 0.05f * H * k > ringY0 && L.alertX0 < L.cx + L.R && L.alertX1 > L.cx - L.R)
        L.alertY = ringY1 + 0.006f * H;
    if (aw > 0 && f.dlg.fresh && f.dlg.x1 > f.dlg.x0)
    {
        const float ah = 0.05f * H * k, gap = 0.012f * H;
        const float dx0 = f.dlg.x0 * W, dy0 = f.dlg.y0 * H, dx1 = f.dlg.x1 * W, dy1 = f.dlg.y1 * H;
        auto meets = [&](float x0, float y0, float x1, float y1, float y) {
            return x1 > x0 && L.alertX0 < x1 && L.alertX1 > x0 && y < y1 && y + ah > y0;
        };
        const bool list = f.list;
        auto clear = [&](float y) {
            return y >= L.my * 0.5f && y + ah <= std::min(L.shipY0, L.loY0) - 0.006f * H && !meets(dx0, dy0, dx1, dy1, y) &&
                   !meets(L.cx - L.R, ringY0, L.cx + L.R, ringY1, y) && !meets(L.navX0, L.navY0, L.navX1, L.navY1, y) &&
                   !meets(L.consX0, L.consY0, L.consX1, L.consY1, y) &&
                   !((f.target || list) && meets(L.tgtX0, f.target ? L.tgtY0 : L.thrY0, L.tgtX1, list ? L.thrY1 : L.tgtY1, y));
        };
        if (meets(dx0, dy0, dx1, dy1, L.alertY))
            for (float y : {dy1 + gap, dy0 - gap - ah, ringY1 + 0.006f * H})
                if (clear(y))
                {
                    L.alertY = y;
                    break;
                }
    }
    L.alertY1 = L.alertY + 0.05f * H * k;
    // (the prompts step aside while the alert meets one of them: decision 4 - the centred line moved down before)
    if (aw > 0 && L.nCtx)
    {
        const float ch = 0.026f * H * k, pad = 0.012f * H * k;
        bool meet = false;
        for (int i = 0; i < L.nCtx && i < 3; ++i)
        {
            const float top = promptfit::Raised(L.ctxPlan.at[i]) ? L.ctxPY[i] - ch - 0.001f * H - f.m.ctxWord : L.ctxPY[i] - ch;
            meet |= L.ctxX[i] - pad < L.alertX1 && L.ctxX[i] + L.ctxW[i] + pad > L.alertX0 && L.ctxPY[i] + ch > L.alertY &&
                    top < L.alertY1;
        }
        if (meet)
            L.nCtx = 0;
    }
    return L;
}

int g_exact = 0, g_compared = 0; // bit-identical values among the compared ones (expected: all)
int g_wordsGiven = 0;            // frames whose prompts gave a HOLD word its room (audit 263_ STATE 2; Compare)
void Same(float a, float b)
{
    CHECK_NEAR(a, b, 1.0f); // the task's 1 px
    ++g_compared;
    g_exact += a == b;
}
void Compare(const Frame& f)
{
    const Out o = hud2layout::Compute(f, hp::kPresets[0]);
    const RefOut r = Ref(f);
    Same(o.k, r.k), Same(o.mx, r.mx), Same(o.my, r.my), Same(o.cx, r.cx), Same(o.cy, r.cy), Same(o.R, r.R);
    Same(o.card.x0, r.tgtX0), Same(o.card.y0, r.tgtY0), Same(o.card.x1, r.tgtX1), Same(o.card.y1, r.tgtY1);
    Same(o.navMaxX, r.navMaxX), Same(o.nav.x0, r.navX0), Same(o.nav.y0, r.navY0), Same(o.nav.x1, r.navX1),
        Same(o.nav.y1, r.navY1);
    Same(o.thrY0, r.thrY0), Same(o.thrY1, r.thrY1);
    Same(o.ship.x0, r.shipX0), Same(o.ship.y0, r.shipY0), Same(o.ship.x1, r.shipX1), Same(o.ship.y1, r.shipY1);
    Same(o.loadout.x0, r.loX0), Same(o.loadout.y0, r.loY0), Same(o.loadout.x1, r.loX1), Same(o.loadout.y1, r.loY1);
    Same(o.cons.x0, r.consX0), Same(o.cons.y0, r.consY0), Same(o.cons.x1, r.consX1), Same(o.cons.y1, r.consY1);
    CHECK(o.nCtx == r.nCtx);
    // (the maintainer's deliberate move of audit 263_ STATE 2: where a prompt stacked over a hold prompt cost its HOLD word, the
    // stacked one gives way - PlaceContextLanesBest; there the same prompts, fewer words lost, the rest as today)
    int oLost = 0, rLost = 0;
    for (int i = 0; i < 3; ++i)
        oLost += i < o.nCtx && f.m.hold[i] && o.ctxPlan.at[i] == promptfit::WordAt::None,
        rLost += i < r.nCtx && f.m.hold[i] && r.ctxPlan.at[i] == promptfit::WordAt::None;
    if (oLost < rLost)
        ++g_wordsGiven;
    else
    {
        CHECK(o.ctxFallback == r.fallback);
        Same(o.ctxY, r.ctxY), Same(o.ctxX0, r.ctxX0), Same(o.ctxX1, r.ctxX1), Same(o.ctxTop, r.ctxTop);
        for (int i = 0; i < 3; ++i)
        {
            if (i < r.nCtx)
                Same(o.ctxW[i], r.ctxW[i]), Same(o.ctxX[i], r.ctxX[i]), Same(o.ctxPY[i], r.ctxPY[i]);
            CHECK(o.ctxPlan.at[i] == r.ctxPlan.at[i]);
        }
        CHECK(o.ctxPlan.step == r.ctxPlan.step);
    }
    // no pill's plate in the lower centre's columns at any height (hud2_flight.md 6.2: the lanes beside or above the panels)
    for (int i = 0; i < o.nCtx && i < 3; ++i)
        CHECK(o.ctxX[i] + o.ctxW[i] + 0.012f * f.H * o.k <= 0.40f * f.W + 0.5f ||
              o.ctxX[i] - 0.012f * f.H * o.k >= 0.60f * f.W - 0.5f);
    Same(o.alertY, r.alertY), Same(o.alertX0, r.alertX0), Same(o.alertX1, r.alertX1), Same(o.alertY1, r.alertY1);
    // the bus's rectangles (hud2.cpp Publish before the core)
    Same(o.ringBus.x0, r.cx - r.R * 1.6f), Same(o.ringBus.y1, r.cy + r.R * 1.6f);
    Same(o.topFree.x0, r.navX1), Same(o.topFree.x1, r.tgtX0), Same(o.topFree.y1, 0.30f * f.H);
    Same(o.chatFree.x0, r.mx), Same(o.chatFree.y0, r.navY1 + 0.02f * f.H), Same(o.chatFree.x1, r.mx + 0.30f * f.W),
        Same(o.chatFree.y1, r.shipY0 - 0.02f * f.H);
}

// A context line of n prompts, each `w` H wide (glyph 0.036 H x k, the rest the label), the first `holds` holds.
void Prompts(Frame& f, int n, float w, int holds)
{
    const float k = hud2layout::Scale(f), H = f.H;
    f.m.ctxMeasured = true, f.m.nCtx = n;
    for (int i = 0; i < 3; ++i)
    {
        f.m.glyph[i] = 0.036f * H * k, f.m.label[i] = w * H * k - 0.036f * H * k * 1.3f;
        f.m.base[i] = promptfit::ContextPromptWidth(f.m.glyph[i], 0.036f * H * k, f.m.label[i]);
        f.m.hold[i] = i < holds;
        f.m.side[i] = i % 2; // (left, right, left: both lanes - hud2.cpp CtxSide gives the real ones)
    }
    f.m.dims.word = 0.05f * H * k, f.m.dims.gapBefore = promptfit::GapBefore(0.036f * H * k),
    f.m.dims.ringChord = promptfit::RingChord(0.036f * H * k);
    f.m.ctxGap = 0.03f * H * k, f.m.ctxWord = std::max(0.024f * H * k, std::max(0.024f * H, 14.0f));
}

Frame Base(float W, float H, bool kbm)
{
    Frame f;
    f.W = W, f.H = H, f.kbm = kbm;
    f.target = true;
    f.listRows = kbm ? 4 : 2;
    return f;
}
} // namespace

void Test_hud2_layout()
{
    using namespace hud2layout;
    // ---- the spec's numbers the core takes are today's (UI_SPEC.json hud2_presets Standard; hud2_presets.md 1.1, 1.4, 1.7, 2.1)
    const hp::Preset& S = hp::kPresets[0];
    CHECK(hp::HasNum(S, "combat", "card", "h_off_screen") && hp::Num(S, "combat", "card", "h_off_screen", 0) == 0.215f);
    CHECK(hp::HasNum(S, "combat", "loadout", "h") && hp::Num(S, "combat", "loadout", "h", 0) == 0.15f);
    CHECK(hp::HasNum(S, "calm", "context", "y") && hp::Num(S, "calm", "context", "y", 0) == 0.915f);
    CHECK(!hp::HasNum(S, "calm", "nope", "x") && hp::Num(S, "calm", "nope", "x", 7.0f) == 7.0f); // fail closed
    CHECK(S.reticleR == 0.10f);
    CHECK(hp::kMarginSideW == 0.03f && hp::kMarginTop == 0.03f && hp::kMarginBottom == 0.03f); // 0.05 until 0.2.0
    CHECK(hp::kAlertPlateH == 0.05f);
    // ---- the alert stacks beside the ring (GitHub issue 21, the maintainer): the newest level, the older pushed down, up again
    // when the one above goes; each side its own; the dialogue pushes a side's whole stack by the known gap
    {
        Frame f = Base(3840, 2160, false);
        const float H = 2160, k = Scale(f), card = kAlertStackH * H * k, step = card + kAlertStackGap * H * k;
        f.m.alertW = 700, f.m.alertSide = 1;
        const Out one = Compute(f, S);
        const float level = one.cy - card / 2;
        CHECK_NEAR(one.alertY, level, 0.01);
        CHECK(one.alertX0 >= one.cx + kAlertSideR * H * k - 0.01 && !one.heldShow[0]);
        f.m.heldW[0] = 600, f.m.heldSide[0] = 1; // the older one, pushed down
        const Out two = Compute(f, S);
        CHECK(two.heldShow[0]);
        CHECK_NEAR(two.alertY, level, 0.01);
        CHECK_NEAR(two.heldY[0], level + step, 0.01);
        f.m.heldW[1] = 500, f.m.heldSide[1] = -1; // the other side's stack starts level too
        const Out sides = Compute(f, S);
        CHECK(sides.heldShow[1]);
        CHECK_NEAR(sides.heldY[1], level, 0.01);
        CHECK(sides.heldX[1] + 500 <= sides.cx - kAlertSideR * H * k + 0.01);
        Frame gone = f; // the higher card dropped: the lower one goes back up
        gone.m.alertW = 0, gone.m.alertSide = 0;
        const Out up = Compute(gone, S);
        CHECK(up.heldShow[0]);
        CHECK_NEAR(up.heldY[0], level, 0.01);
        Frame sub = f; // a dialogue over the left side only: that stack under it by the gap, the right one stays
        sub.dlg.fresh = true, sub.dlg.x0 = 0.05f, sub.dlg.x1 = 0.45f, sub.dlg.y0 = 0.42f, sub.dlg.y1 = 0.55f;
        sub.m.alertW = 700, sub.m.alertSide = -1, sub.m.heldW[1] = 0, sub.m.heldSide[0] = -1;
        const Out pushed = Compute(sub, S);
        CHECK_NEAR(pushed.alertY, 0.55f * H + kAlertDlgGap * H, 0.01);
        CHECK(pushed.heldShow[0]);
        CHECK_NEAR(pushed.heldY[0], pushed.alertY + step, 0.01); // (the whole stack follows)
        sub.m.alertSide = 1, sub.m.heldSide[0] = 1;
        CHECK_NEAR(Compute(sub, S).alertY, level, 0.01);
    }
    // Hud2Scale's aspect factor is the spec's (1.8: 16:10 k 0.9, 4:3 / 5:4 k 0.8; 16:9 and wider 1)
    CHECK_NEAR(promptfit::Hud2Scale(1920, 1200, 100, 100, false), hp::kAspectK16x10, 1e-5);
    CHECK_NEAR(promptfit::Hud2Scale(1600, 1200, 100, 100, false), hp::kAspectK4x3, 1e-5);
    CHECK_NEAR(promptfit::Hud2Scale(1280, 1024, 100, 100, false), hp::kAspectK4x3, 1e-5);
    CHECK_NEAR(promptfit::Hud2Scale(2560, 1080, 100, 100, false), 1.0, 1e-5);
    // ---- the anchors at 4K (pad, a target): the corners at the margins (3 % since 0.2.0), today's sizes
    {
        const Out o = Compute(Base(3840, 2160, false), S);
        const double MX = hp::kMarginSideW * 3840.0, MY = hp::kMarginTop * 2160.0, MB = hp::kMarginBottom * 2160.0;
        const double RX = 3840 - MX, BY = 2160 - MB; // the right edge, the bottom edge inside the margins
        CHECK_NEAR(o.k, 1.0, 1e-6);
        CHECK_NEAR(o.mx, MX, 0.01);
        CHECK_NEAR(o.my, MY, 0.01);
        CHECK_NEAR(o.R, 216, 0.01);
        CHECK_NEAR(o.card.x1, RX, 0.01);
        CHECK_NEAR(o.card.x0, RX - 0.36 * 2160, 0.01);
        CHECK_NEAR(o.card.y1, MY + 0.17 * 2160, 0.01);
        CHECK_NEAR(o.ship.x0, MX, 0.01);
        CHECK_NEAR(o.ship.x1, MX + 0.31 * 2160, 0.01); // 0.31 H (hud2_presets.md 2.1; was 1056, 0.40)
        CHECK_NEAR(o.ship.y1, BY, 0.01);
        CHECK_NEAR(o.ship.y0, BY - 0.15 * 2160, 0.01); // unmeasured: both at their 0.15 H maximum (A5's equal height
        CHECK_NEAR(o.ship.y0, o.loadout.y0, 0.01);     //   dropped in 0.2.1 round 6: each fits its own rows)
        {
            // the heights to content (0.2.1 round 6): measured below the maximum wins, anchored to the bottom margin;
            // the cross stacks on the loadout's new top; above the maximum the 0.15 H
            Frame fh = Base(3840, 2160, false);
            fh.m.loadH = 0.086f * 2160, fh.m.shipH = 0.107f * 2160;
            const Out h = Compute(fh, S);
            CHECK_NEAR(h.loadout.y1, BY, 0.01);
            CHECK_NEAR(h.loadout.y0, BY - 0.086 * 2160, 0.05);
            CHECK_NEAR(h.ship.y0, BY - 0.107 * 2160, 0.05);
            CHECK_NEAR(h.cons.y1, h.loadout.y0 - 0.008 * 2160, 0.05);
            fh.m.loadH = 0.2f * 2160;
            CHECK_NEAR(Compute(fh, S).loadout.y0, (std::max)(BY - 0.18 * 2160, 0.8005 * 2160), 0.01); // (the spec's 0.15 + kLoadGrowH, not over S1)
        }
        CHECK_NEAR(o.loadout.x0, RX - 0.40 * 2160, 0.01); // the base: the weapons (decision 3; was 2308.8, 0.62)
        CHECK_NEAR(o.loadout.y0, BY - 0.15 * 2160, 0.01); // 0.80 H: S1's bottom (hud2_presets.md 2.1)
        CHECK_NEAR(o.cons.x1, RX, 0.01);    // the cross stacked on its right end, right-aligned
        CHECK_NEAR(o.cons.x0, RX - 0.20 * 2160, 0.01);
        CHECK_NEAR(o.cons.y1, BY - (0.15 + 0.008) * 2160, 0.01);
        CHECK_NEAR(o.cons.y0, BY - (0.15 + 0.008 + 0.136) * 2160, 0.01);
        CHECK_NEAR(o.ctxY, 0.915 * 2160, 0.01);
        CHECK(o.suppressed == 0 && o.budgetOff == 0);
        // the lanes (decision 4): mirrored on the centre, clear of both panels by 0.024 H, to the band's 0.40 W - 0.012 H and from its 0.60 W + 0.012 H, rows 0.06 H apart
        const promptfit::LaneGeom g = promptfit::ContextLanes(3840, 2160, 1, o.ship.x1, o.loadout.x0);
        CHECK_NEAR(g.lx0 + g.rx1, 3840, 0.01);
        CHECK(g.lx0 >= o.ship.x1 + 0.024 * 2160 - 0.01);
        CHECK_NEAR(g.lx1, 0.40 * 3840 - 0.012 * 2160, 0.01);
        CHECK_NEAR(g.rx0, 0.60 * 3840 + 0.012 * 2160, 0.01);
        CHECK(g.rx1 <= o.loadout.x0 - 0.024 * 2160 + 0.01);
        CHECK_NEAR(g.pitch, 0.06 * 2160, 0.01);
        CHECK(hud2layout::kBottomBandX0W == 0.40f && hud2layout::kBottomBandX1W == 0.60f &&
              hud2lint::kBottomX0W == hud2layout::kBottomBandX0W && hud2lint::kBottomX1W == hud2layout::kBottomBandX1W);
        // the lower centre's top (form C, the HUD 2 inputs record 7b, private): the speed's lower edge (R + 0.0285 + 0.030 / 2) + 0.01 H - 0.6535 H at k 1, the reticle lane's
        // 0.692 (CRUISE ON) far inside; it scales with the ring (k), the gap does not
        CHECK_NEAR(o.clearY0, 1080 + (0.10 + 0.0450) * 2160 + 0.01 * 2160, 0.02);
        CHECK(o.clearY0 < 0.692f * 2160 - 0.012f * 2160);
        // the size audit: the card to its spec, the cross as cells, a fight's prompts capped at two; form C's stack in order, the cruise readout 0.01 H clear of
        // the throttle arc's inner edge
        CHECK_NEAR(hud2layout::std_ov::kCardW, 0.36, 1e-6);
        CHECK_NEAR(o.consCells, (4 * 0.046 * 0.046 + 0.036 * 0.036) * 2160 * 2160, 2);
        CHECK(o.consCells < o.cons.Area() * 0.5f);
        CHECK(hud2layout::kCruiseDY + 0.012f + 0.01f <= 0.10f + hud2layout::kThrottleDR - 0.5f * hud2layout::kThrottleW * hud2layout::kRingArcW + 1e-4f);
        CHECK(hud2layout::kSpeedDR - 0.5f * hud2layout::kSpeedSize >= 0.5f * hud2layout::kRingArcW + 0.01f - 1e-4f);
        {
            float lo = 0, hi = 0;
            promptfit::CentredLit(68, 112, 0.5f, lo, hi);
            CHECK_NEAR(lo, 79, 1e-4);
            CHECK_NEAR(hi, 101, 1e-4);
            promptfit::CentredLit(68, 112, 0, lo, hi);
            CHECK_NEAR(hi - lo, 0, 1e-4);
            promptfit::CentredLit(68, 112, 1.5f, lo, hi);
            CHECK_NEAR(lo, 68, 1e-4);
            CHECK_NEAR(hi, 112, 1e-4);
        }
        // the panels sized to their content (0.2.1 round 3, hud2_flight.md 2): a measured width below the spec's wins,
        // anchored to the corners; above it the spec's maximum; the lanes hug the narrower panels
        {
            Frame fit = Base(3840, 2160, false);
            fit.m.cardW = 0.32f * 2160, fit.m.shipW = 0.24f * 2160, fit.m.loadW = 0.90f * 2160; // (the loadout over its max)
            const Out c = Compute(fit, S);
            CHECK_NEAR(c.card.x1, o.card.x1, 0.01);
            CHECK_NEAR(c.card.x0, c.card.x1 - 0.32 * 2160, 0.01);
            CHECK_NEAR(c.ship.x0, MX, 0.01);
            CHECK_NEAR(c.ship.x1, MX + 0.24 * 2160, 0.01);
            CHECK_NEAR(c.loadout.x0, RX - 0.48 * 2160, 0.01); // (the spec's 0.40 + ContentGrow's 0.08: panels grow first)
            CHECK(c.nCtx == o.nCtx);
            Frame between = fit; // a long loadout between the two takes what it measures
            between.m.loadW = 0.45f * 2160;
            CHECK_NEAR(Compute(between, S).loadout.x0, RX - 0.45 * 2160, 0.01);
            // the easing: snaps from 0, grows fast, holds inside the hysteresis, shrinks past it
            CHECK(hud2layout::EaseContent(0, 500, 0.016f, 26) == 500);
            CHECK(hud2layout::EaseContent(500, 600, 1.0f, 26) == 600);
            CHECK(hud2layout::EaseContent(500, 490, 0.016f, 26) == 500);
            const float s = hud2layout::EaseContent(500, 400, 0.016f, 26);
            CHECK(s < 500 && s > 400);
            CHECK(hud2layout::EaseContent(500, 0, 0.016f, 26) == 500); // (nothing measured: keeps its width)
            // a row label's real room (0.2.1 round 4): the tag's column only while it shows, the value's when it has one
            CHECK_NEAR(hud2layout::RowRoom(100, 900, 60, 20, false, 150, 25), 900 - 80 - 100, 0.01);
            CHECK_NEAR(hud2layout::RowRoom(100, 900, 60, 20, true, 150, 25), 900 - 175 - 80 - 100, 0.01);
            CHECK_NEAR(hud2layout::RowRoom(100, 900, 0, 20, false, 150, 25), 800, 0.01);
            CHECK(hud2layout::RowRoom(100, 150, 60, 20, true, 150, 25) == 0);
            // the second line in a panel's spare height (round 5): 10 px a character
            {
                auto w10 = [](const std::wstring& t) { return 10.0f * static_cast<float>(t.size()); };
                const std::wstring npos = L"", sp = L" ";
                using hud2layout::TwoLineSplit;
                CHECK(TwoLineSplit(L"JAVELIN MISSILE", 150, sp, w10) == std::wstring::npos); // fits: one line
                CHECK(TwoLineSplit(L"JAVELIN MISSILE", 100, sp, w10) == 8);                  // "JAVELIN" / "MISSILE"
                CHECK(TwoLineSplit(L"A BB CCC DDDD", 80, sp, w10) == 9);                     // most parts that fit
                CHECK(TwoLineSplit(L"LONGWORDONLY", 50, sp, w10) == std::wstring::npos);     // no break: it scrolls
                CHECK(TwoLineSplit(L"VERYLONGFIRST X", 50, sp, w10) == 14);                  // at least one part
                CHECK(TwoLineSplit(L"A  .  B", 30, L"  .  ", w10) == 6);                     // the guns' separator
                CHECK(TwoLineSplit(L"", 10, sp, w10) == std::wstring::npos);
                CHECK(TwoLineSplit(L"AB ", 20, sp, w10) == std::wstring::npos); // (nothing after the break)
                (void)npos;
            }
            // the nav's height sized to its content (round 4): its drawn bottom + the edge, floored, capped at today's
            {
                Frame nv = Base(3840, 2160, false);
                nv.navBottom = static_cast<float>(MY + 0.12 * 2160);
                const Out cn = Compute(nv, S);
                CHECK_NEAR(cn.nav.y1, MY + 0.12 * 2160 + 0.01 * 2160, 0.5);
                nv.navBottom = static_cast<float>(MY + 0.01 * 2160); // (under the floor)
                CHECK_NEAR(Compute(nv, S).nav.y1, MY + 0.10 * 2160, 0.5);
                nv.navBottom = static_cast<float>(MY + 0.60 * 2160); // (over today's 0.29: the maximum)
                CHECK_NEAR(Compute(nv, S).nav.y1, o.nav.y1, 0.01);
            }
        }
        {
            Frame big = Base(3840, 2160, false);
            big.hudScale = 130;
            const Out b = Compute(big, S);
            CHECK_NEAR(b.clearY0, b.cy + hud2layout::RingBottom(false, b.R, 2160, b.k) + 0.01 * 2160, 0.01);
            CHECK(b.k > 1.0f && b.clearY0 > o.clearY0);
        }
        // a left and a right prompt: each hugs its panel, nothing in the band
        Frame p = Base(3840, 2160, false);
        Prompts(p, 2, 0.12f, 0);
        const Out q = Compute(p, S);
        CHECK(q.nCtx == 2 && !q.ctxFallback);
        CHECK_NEAR(q.ctxX[0], g.lx0, 0.01);                       // left: from the ship panel
        CHECK_NEAR(q.ctxX[1] + q.ctxW[1], g.rx1, 0.01);           // right: to the loadout
        CHECK(q.ctxSide[0] == 0 && q.ctxSide[1] == 1);
        CHECK_NEAR(q.ctxPY[0], 0.915 * 2160, 0.01);
        for (int i = 0; i < 2; ++i)
            CHECK(q.ctxX[i] + q.ctxW[i] + 0.012f * 2160 <= 0.40f * 3840 + 0.5f || q.ctxX[i] - 0.012f * 2160 >= 0.60f * 3840 - 0.5f);
        // the boxed area counts the pills' plates, not the band between them
        CHECK_NEAR(q.ctxX1 - q.ctxX0, (g.rx1 + 0.015 * 2160) - (g.lx0 - 0.015 * 2160), 0.05);
    }
    // ---- Standard = today, across the display matrix x device x scale x the frame's states
    const float screens[][2] = {{3840, 2160}, {1920, 1080}, {1280, 720}, {1600, 1200}, {1280, 1024}, {1920, 1200},
                                {2560, 1080}, {3840, 1600}, {5120, 1440}};
    const int scales[][2] = {{100, 100}, {130, 150}, {80, 80}, {100, 130}};
    int cases = 0;
    for (const auto& s : screens)
        for (int kbm = 0; kbm < 2; ++kbm)
            for (const auto& sc : scales)
                for (int state = 0; state < 8; ++state)
                {
                    Frame f = Base(s[0], s[1], kbm != 0);
                    f.hudScale = sc[0], f.textSize = sc[1];
                    const float H = f.H;
                    switch (state)
                    {
                    case 0: // calm, no target, nothing measured
                        f.target = false;
                        break;
                    case 1: // combat: the list, 3 prompts with a hold, the nav drawn short
                        f.combat = f.list = true, f.navRight = 0.4f * H;
                        Prompts(f, 3, 0.16f, 1);
                        break;
                    case 2: // the player types (the line measures 0)
                        f.m.nCtx = 2, f.m.ctxMeasured = false, f.m.ctxGap = 0.03f * H;
                        break;
                    case 3: // an alert over the context line's column (it steps down or aside)
                        f.combat = f.list = f.alert = true;
                        Prompts(f, 2, 0.20f, 2);
                        f.m.alertW = 0.70f * H;
                        break;
                    case 4: // an alert under a fresh dialogue panel at the top (comm)
                        f.alert = true, f.dlg.fresh = f.dlg.comm = true;
                        f.dlg.x0 = 0.30f, f.dlg.y0 = 0.04f, f.dlg.x1 = 0.70f, f.dlg.y1 = 0.18f;
                        f.m.alertW = 0.45f * H;
                        Prompts(f, 1, 0.12f, 0);
                        break;
                    case 5: // the dialogue panel low (not comm): the alert searches its first clear place
                        f.alert = true, f.dlg.fresh = true;
                        f.dlg.x0 = 0.25f, f.dlg.y0 = 0.02f, f.dlg.x1 = 0.75f, f.dlg.y1 = 0.10f;
                        f.m.alertW = 0.5f * H;
                        break;
                    case 6: // the K&M contact list with more rows / the pad list with no target
                        f.list = true, f.target = false, f.listMore = true, f.listRows = f.kbm ? 10 : 2;
                        break;
                    case 7: // the K&M header alone; a wide line that loses prompts
                        f.list = true, f.listRows = f.kbm ? 0 : 2;
                        Prompts(f, 3, 0.45f, 3);
                        break;
                    }
                    Compare(f);
                    ++cases;
                }
    CHECK(cases == 9 * 2 * 4 * 8);
    CHECK(g_compared > 0 && g_exact == g_compared); // bit for bit: the core keeps today's float expressions
    if (g_test.verbose)
        printf("hud2_layout: %d of %d frames give a HOLD word its room (audit 263_ STATE 2)\n", g_wordsGiven, cases);
    if (g_exact != g_compared)
        fprintf(stderr, "hud2_layout: %d of %d values differ from today's in the last bits\n", g_compared - g_exact,
                g_compared);
    // ---- the cruise prompts (audit 257_, its verification): CANCEL CRUISE (a hold) and DOCK, both the left lane's (hud2.cpp
    // CtxSide; 0.205 H and 0.100 H wide, the 4K frame's 442.4 and 216.5 px), across the display matrix, both forms, the
    // scales, hud_size Normal / Small / Large, Standard and Focus, the ship panel shown or held back, with nothing over the
    // lanes, the comm feed's card over the left lane's upper row (the prompt rule's 1280x800 card below) or the subtitles'
    // panel over both upper rows: both prompts kept, every plate (a raised HOLD word included) clear of every other area that
    // stands, of the other plate and of the bottom-centre band - wherever DOCK goes for CANCEL CRUISE's word.
    // The subtitles' panel as it stands in game at the bottom (space_position 0, audit 263_ STATE 2): on the published
    // context, its bottom at the context's top less 0.002 H (subtitles display.cpp PlaceHud2: kPanelGap 0.012 H under the
    // context's top; Hud2Publish: the blocks' extent and 0.01 H pad, the rectangle HUD 2 reserves; measured 0.002 H at
    // 1920x1080 in a fight, audit 263_ VERIFY - at 0.011 H, as until then, the panel never reached a row's air and the
    // fight's hops went unseen: 933 of these frames never settled), 0.13 H tall (two rows, 0.130 / 0.131 H at 1920x1080 / 4K),
    // centred, 0.24 W wide (the measured line) or as wide as the room between the bottom panels (a long line). It starts
    // where the game left it: on the prompts' baseline row without a word (the lock the game showed: the panel came first,
    // 1920x1080 and 4K, pad, 130 / 150), at the empty context's place (the bottom panels' bottom less 0.05 H) or on the
    // prompts as they stand without it (they came first). Each frame the panel moves to the context the layout publishes,
    // until neither moves: there both prompts and the HOLD word the frame has without the panel, every plate clear of the
    // panel. (Where they stand may depend on the start - DOCK over CANCEL CRUISE or in the right lane, both with the
    // word, as on main: counted, not checked.)
    {
        const hp::Preset* presets[2] = {&hp::kPresets[0], &hp::kPresets[1]};
        int frames = 0, right = 0, wordless = 0, knownOne = 0, knownMeets = 0;
        int stands = 0, standsWordless = 0, standsDropped = 0, standsMoving = 0, standsOrder = 0, fixedWordless = 0, lowWordless = 0;
        int feeds = 0, feedsMoving = 0, feedWordless = 0, openWordless = 0, cardWordless = 0;
        for (const auto& s : screens)
            for (int kbm = 0; kbm < 2; ++kbm)
                for (const auto& sc : scales)
                    for (int size = 0; size < 3; ++size)
                        for (const hp::Preset* p : presets)
                            for (int held = 0; held < 2; ++held)
                            {
                                Out open; // the frame without anything over the lanes (over 0)
                                Out standing[3];
                                for (int over = 0; over < 7; ++over)
                                    for (int start = 0; start < (over == 3 || over == 4 ? 3 : 1); ++start)
                                {
                                    Frame f = Base(s[0], s[1], kbm != 0);
                                    f.hudScale = sc[0], f.textSize = sc[1];
                                    f.deck = size == 2, f.baseK = size == 1 ? 0.875f : 1.0f, f.floorH = size == 1 ? 0.021f : 0.024f;
                                    f.held = held ? Bit(Ship) : 0u;
                                    const float W = f.W, H = f.H;
                                    Prompts(f, 2, 0.205f, 1);
                                    const float k = Scale(f);
                                    f.m.label[1] = 0.100f * H * k - 0.036f * H * k * 1.3f;
                                    f.m.base[1] = promptfit::ContextPromptWidth(f.m.glyph[1], 0.036f * H * k, f.m.label[1]);
                                    f.m.side[0] = f.m.side[1] = 0;
                                    if (over == 1)
                                        f.dlg.cx0 = 0.0125f, f.dlg.cy0 = 0.74f, f.dlg.cx1 = 0.2734f, f.dlg.cy1 = 0.849f;
                                    else if (over == 2)
                                        f.dlg.fresh = true, f.dlg.x0 = 0.20f, f.dlg.y0 = 0.80f, f.dlg.x1 = 0.80f, f.dlg.y1 = 0.87f;
                                    else if (over == 5) // (where it does not stand on the context: bottom_space 0.305, 1600x1200)
                                        f.dlg.fresh = true, f.dlg.x0 = 0.34f, f.dlg.y0 = 0.575f, f.dlg.x1 = 0.66f, f.dlg.y1 = 0.705f;
                                    Out o;
                                    if (over == 6)
                                    {
                                        // (the ship panel at its measured content in calm flight, 0.09 H x k: the band's
                                        // bottom where the game has it - 1280x800, 1280x1024, 1600x1200 at 100 / 100)
                                        f.m.shipH = 0.09f * H * k;
                                        const Out bare = Compute(f, *p);
                                        float bottom = bare.chatFree.y1;
                                        bool still = false;
                                        for (int step = 0; step < 12 && !still; ++step)
                                        {
                                            f.dlg.cx0 = 0.0125f, f.dlg.cx1 = 0.31f;
                                            f.dlg.cy1 = (bottom - 0.006f * H) / H, f.dlg.cy0 = f.dlg.cy1 - 0.11f;
                                            o = Compute(f, *p);
                                            still = std::fabs(o.chatFree.y1 - bottom) < 0.01f;
                                            bottom = o.chatFree.y1;
                                        }
                                        ++feeds;
                                        feedsMoving += !still;
                                        CHECK(still);
                                        const bool lost = bare.nCtx >= 1 && bare.ctxPlan.at[0] != promptfit::WordAt::None &&
                                                          o.nCtx >= 1 && o.ctxPlan.at[0] == promptfit::WordAt::None;
                                        feedWordless += lost;
                                        if (lost && g_test.verbose)
                                            printf("cruise %gx%g kbm %d scale %d/%d size %d preset %d held %d: the word lost to the comm "
                                                   "feed's card (fallback %d)\n", W, H, kbm, sc[0], sc[1], size, p->index, held,
                                                   o.ctxFallback);
                                    }
                                    else if (over != 3 && over != 4)
                                        o = Compute(f, *p);
                                    else
                                    {
                                        const float hw = over == 3 ? 0.12f * W
                                                                   : std::min(W / 2 - (open.ship.x1 + 0.012f * H),
                                                                              open.loadout.x0 - 0.012f * H - W / 2);
                                        float top = start == 0   ? open.ctxY - 0.03f * H
                                                    : start == 1 ? std::max(open.ship.y1, open.loadout.y1) - 0.05f * H
                                                                 : open.ctxTop;
                                        bool still = false;
                                        for (int step = 0; step < 12 && !still; ++step)
                                        {
                                            f.dlg.fresh = true, f.dlg.x0 = (W / 2 - hw) / W, f.dlg.x1 = (W / 2 + hw) / W;
                                            f.dlg.y1 = (top - 0.002f * H) / H, f.dlg.y0 = f.dlg.y1 - 0.13f;
                                            o = Compute(f, *p);
                                            still = std::fabs(o.ctxTop - top) < 0.01f;
                                            top = o.ctxTop;
                                        }
                                        ++stands;
                                        standsMoving += !still;
                                        CHECK(still);
                                        const bool lost = open.nCtx >= 1 && open.ctxPlan.at[0] != promptfit::WordAt::None &&
                                                          (o.nCtx < 1 || o.ctxPlan.at[0] == promptfit::WordAt::None);
                                        standsWordless += lost, standsDropped += o.nCtx < open.nCtx;
                                        CHECK(!lost && o.nCtx >= open.nCtx);
                                        if ((lost || o.nCtx < open.nCtx || !still) && g_test.verbose)
                                            printf("cruise %gx%g kbm %d scale %d/%d size %d preset %d held %d panel %s start %d: %d prompts "
                                                   "(%d without it), word %d (%d), moving %d, panel y %.0f-%.0f\n",
                                                   W, H, kbm, sc[0], sc[1], size, p->index, held, over == 3 ? "narrow" : "wide",
                                                   start, o.nCtx, open.nCtx, (int)o.ctxPlan.at[0],
                                                   (int)open.ctxPlan.at[0], !still, f.dlg.y0 * H, f.dlg.y1 * H);
                                        standing[start] = o;
                                        if (start == 2) // (the prompts first: the others end as they do)
                                            for (int j = 0; j < 2; ++j)
                                            {
                                                const Out& a = standing[j];
                                                bool same = a.nCtx == o.nCtx && a.ctxTop == o.ctxTop && a.ctxPlan.step == o.ctxPlan.step;
                                                for (int i = 0; same && i < o.nCtx && i < 3; ++i)
                                                    same = a.ctxX[i] == o.ctxX[i] && a.ctxPY[i] == o.ctxPY[i] && a.ctxW[i] == o.ctxW[i] &&
                                                           a.ctxPlan.at[i] == o.ctxPlan.at[i];
                                                standsOrder += !same;
                                            }
                                    }
                                    if (over == 0)
                                        open = o, openWordless += o.nCtx >= 1 && o.ctxPlan.at[0] == promptfit::WordAt::None;
                                    if (over == 1)
                                        cardWordless += open.nCtx >= 1 && open.ctxPlan.at[0] != promptfit::WordAt::None &&
                                                        o.nCtx >= 1 && o.ctxPlan.at[0] == promptfit::WordAt::None;
                                    if (over == 2 || over == 5)
                                    {
                                        const bool lost = open.nCtx >= 1 && open.ctxPlan.at[0] != promptfit::WordAt::None &&
                                                          o.nCtx >= 1 && o.ctxPlan.at[0] == promptfit::WordAt::None;
                                        (over == 2 ? fixedWordless : lowWordless) += lost;
                                        if (lost && g_test.verbose)
                                            printf("cruise %gx%g kbm %d scale %d/%d size %d preset %d held %d over %d: the word lost to the "
                                                   "fixed panel (%d prompts, fallback %d)\n", W, H, kbm, sc[0], sc[1], size, p->index,
                                                   held, over, o.nCtx, o.ctxFallback);
                                    }
                                    frames += over < 3;
                                    // (Focus's calm pill cap is 1 - UI_SPEC.json Focus calm context pills_max: DOCK never shows
                                    // there. At 4:3 / 5:4 the subtitles' panel over both upper rows left DOCK no place, 17 frames
                                    // until audit 263_: the rows above the panels now lift over it - LiftLanes)
                                    const int want = p->index == 1 ? 1 : 2;
                                    if (o.nCtx == want - 1 && over == 2 && f.W / f.H < 1.4f)
                                        ++knownOne;
                                    CHECK(o.nCtx == want);
                                    if (o.nCtx != want && g_test.verbose)
                                        printf("cruise %gx%g kbm %d scale %d/%d size %d preset %d held %d over %d: %d prompts, fallback %d, k %.3f\n",
                                               f.W, f.H, kbm, sc[0], sc[1], size, p->index, held, over, o.nCtx, o.ctxFallback, o.k);
                                    for (int i = 0; i < o.nCtx && i < 3; ++i)
                                    {
                                        const Rect& plate = o.res.at[ACtx0 + i];
                                        const int met = o.res.Meets(plate, kAreasAll & ~kAreasContext & ~o.res.quiet);
                                        // (at 1920x1200 from k 1.04 a left-lane plate met the comm feed's card, 12 frames until
                                        // audit 263_, 28 before 257_: the lanes fitted to the content range, the plate 0.012 H x k
                                        // past it - PlaceContextLanes' second placement with the plates' pad)
                                        if (met == AChat && o.ctxSide[i] == 0)
                                            ++knownMeets;
                                        CHECK(met < 0);
                                        CHECK(plate.x1 <= kBottomBandX0W * f.W + 0.5f || plate.x0 >= kBottomBandX1W * f.W - 0.5f);
                                        for (int j = 0; j < i; ++j)
                                        {
                                            const Rect& q = o.res.at[ACtx0 + j];
                                            CHECK(plate.x1 <= q.x0 || q.x1 <= plate.x0 || plate.y1 <= q.y0 || q.y1 <= plate.y0);
                                        }
                                        if (met >= 0 && g_test.verbose)
                                            printf("cruise %gx%g kbm %d scale %d/%d size %d preset %d held %d over %d: prompt %d meets area %d"
                                                   " (side %d, plate %.0f,%.0f-%.0f,%.0f, area %.0f,%.0f-%.0f,%.0f)\n",
                                                   f.W, f.H, kbm, sc[0], sc[1], size, p->index, held, over, i, met, o.ctxSide[i],
                                                   plate.x0, plate.y0, plate.x1, plate.y1, o.res.at[met].x0, o.res.at[met].y0,
                                                   o.res.at[met].x1, o.res.at[met].y1);
                                    }
                                    if (over < 3)
                                        right += o.nCtx == 2 && o.ctxSide[1] == 1,
                                        wordless += o.nCtx >= 1 && o.ctxPlan.at[0] == promptfit::WordAt::None;
                                }
                            }
        CHECK(frames == 9 * 2 * 4 * 3 * 2 * 2 * 3);
        CHECK(stands == 9 * 2 * 4 * 3 * 2 * 2 * 2 * 3);
        CHECK(knownOne == 0 && knownMeets == 0); // (17 and 12 before audit 263_; 17 and 28 before 257_)
        // (the panel standing on the context: before audit 263_ STATE 2 the panel that stood there first kept CANCEL CRUISE's
        // word out in 722 of these frames - PlaceContextLanes now publishes the prompts' top without the panel there)
        CHECK(standsWordless == 0 && standsDropped == 0 && standsMoving == 0);
        CHECK(lowWordless == 0); // (the panel in its place above the lanes where it does not stand on them)
        // (audit 263_ STATE 2b: with nothing over the lanes CANCEL CRUISE lost its word in 76 layouts - DOCK stacked over it,
        // the right lane too short: PlaceContextLanesBest; the comm feed's card at its band's bottom took it at 1280x800,
        // 1280x1024, 1600x1200 100/100 - the band's bottom now ends at the word's top. Known, a ratchet: 4 layouts at 4:3 /
        // 5:4 130/150 with the ship panel shown, where the prompts stand above the panels and the card closes that row)
        CHECK(openWordless == 0 && feeds == 9 * 2 * 4 * 3 * 2 * 2 && feedsMoving == 0 && feedWordless <= 4);
        if (g_test.verbose)
            printf("cruise prompts: %d frames, DOCK in the right lane in %d, CANCEL CRUISE without its word in %d; known: %d with "
                   "DOCK given way, %d plates on the comm card; the fixed panel over the upper rows takes the word in %d; the "
                   "panel standing on the context: %d frames, %d without the word, %d a prompt lost, %d still moving, %d placed "
                   "otherwise than with the prompts first; the fixed panel above the lanes (bottom_space 0.305) takes it in %d\n",
                   frames, right, wordless, knownOne, knownMeets, fixedWordless, stands, standsWordless, standsDropped,
                   standsMoving, standsOrder, lowWordless);
        if (g_test.verbose)
            printf("cruise prompts, HOLD lost: with nothing over the lanes %d; the comm card fixed over the upper row %d; the "
                   "comm feed at its band's bottom %d (%d frames, %d still moving)\n", openWordless, cardWordless, feedWordless,
                   feeds, feedsMoving);
    }
    // ---- zones respected: Standard's plates outside its zones (the lint's rule and zones), at default scale
    for (const auto& s : screens)
        for (int kbm = 0; kbm < 2; ++kbm)
        {
            Frame f = Base(s[0], s[1], kbm != 0);
            f.combat = f.list = true;
            Prompts(f, 2, 0.16f, 0);
            const Out o = Compute(f, S);
            // (the rail cut at the stacked cross's top - decision 3 - and the bottom-centre band - decision 4)
            const std::vector<hud2lint::Zone> zones =
                hud2lint::ZonesOf(S, f.W, f.H, o.card.x0, o.card.x1, f.kbm, o.cons.x0, o.cons.y0, o.clearY0);
            CHECK(zones.size() == 5 && zones.back().name == "bottom" && zones.back().texts);
            if (zones.size() < 5)
                continue;
            // the cross lies in the rail's lower end, the rail split there: left of it to 0.78 H, above it to its top
            CHECK(zones[1].name == "S2" && zones[2].name == "S2");
            CHECK_NEAR(zones[1].x0, o.cons.x0, 0.01);
            CHECK_NEAR(zones[1].y1, o.cons.y0, 0.01);
            CHECK_NEAR(zones[2].x1, o.cons.x0, 0.01);
            CHECK_NEAR(zones[2].y1, 0.78 * f.H, 0.01);
            // the list as DrawList draws it (hud2_click.cpp: the header 0.034 + 0.044 H x k, rows every 0.042, plates
            // +- 0.019): on the pad its 2nd row's plate ends at 0.404 H at 16:9 and wider - 0.004 H inside S2 (y0 0.40).
            // Today's HUD, kept (Standard must not move): the lint's live baseline ran on K&M, where the list is exempt
            // in S2, so `hud2 lint` on the pad will flag it. Checked here as a known, bounded intrusion.
            const float rowsBottom = o.thrY0 + (0.034f + 0.044f + 0.042f * (f.listRows - 1) + 0.019f) * f.H * o.k;
            if (!f.kbm)
            {
                const float s2y0 = zones[1].y0;
                CHECK(rowsBottom - s2y0 < 0.005f * f.H); // at most 0.004 H (the known intrusion), never more
            }
            struct P
            {
                const char* comp;
                Rect r;
            };
            std::vector<P> plates = {{"card", o.card},
                                     {f.kbm ? "list" : "list.known", {o.card.x0, o.thrY0, o.card.x1, f.kbm ? o.thrY1 : o.thrY0}},
                                     {"ship", o.ship},
                                     {"loadout", o.loadout},
                                     {"loadout", o.cons}};
            // each pill's plate (the lanes, decision 4): the zones S1 / S2 / core and the bottom-centre band
            CHECK(!o.ctxFallback); // (at default scale every screen of the matrix has its lanes)
            for (int i = 0; i < o.nCtx; ++i)
                plates.push_back({"context",
                                  {o.ctxX[i] - 0.012f * f.H * o.k, o.ctxPY[i] - 0.026f * f.H * o.k,
                                   o.ctxX[i] + o.ctxW[i] + 0.012f * f.H * o.k, o.ctxPY[i] + 0.026f * f.H * o.k}});
            for (const P& p : plates)
            {
                hud2lint::Item it;
                it.kind = hud2lint::Kind::Plate, it.comp = p.comp;
                it.x0 = p.r.x0, it.y0 = p.r.y0, it.x1 = p.r.x1, it.y1 = p.r.y1;
                for (const hud2lint::Zone& z : zones)
                {
                    const bool in = !hud2lint::Exempt(it.comp, z.exempt) && hud2lint::InZone(it, z);
                    if (in)
                        fprintf(stderr, "hud2_layout: %s in zone %s at %gx%g %s (%g,%g-%g,%g; line n=%d y=%.3f H)\n", p.comp,
                                z.name.c_str(), f.W, f.H, f.kbm ? "K&M" : "pad", p.r.x0, p.r.y0, p.r.x1, p.r.y1, o.nCtx,
                                o.ctxY / f.H);
                    CHECK(!in);
                }
            }
        }
    // ---- suppression: the letterbox (Standard: the nav's chip and the alert stay)
    {
        Frame f = Base(3840, 2160, false);
        f.letterbox = true;
        const Out o = Compute(f, S);
        CHECK(o.suppressed == (Bit(Card) | Bit(List) | Bit(Ring) | Bit(Ship) | Bit(Loadout) | Bit(Context)));
        CHECK(o.budgetOff == 0);
        CHECK(ContextSuppressed(RulesOf(0), false) == 0);
        CHECK(ContextSuppressed(RulesOf(3), true) == ContextSuppressed(RulesOf(0), true)); // unbuilt = Standard's
    }
    // ---- suppression: the budget (a preset rule that drops the ship panel, then the loadout, over its cap)
    {
        Frame f = Base(3840, 2160, false);
        f.combat = f.list = f.alert = true;
        Prompts(f, 2, 0.16f, 0);
        f.m.alertW = 0.5f * f.H;
        const float cap = CapOf(S, true, false, true, true);
        CHECK_NEAR(cap, 0.16, 1e-6);                                  // Standard combat pad peak (2.1 Budgets: <= 16)
        CHECK_NEAR(CapOf(S, true, true, true, true), 0.17, 1e-6);     // K&M peak (<= 17)
        CHECK_NEAR(CapOf(S, false, false, false, false), hp::kBudgetDefault, 1e-6); // calm names none: the default
        CHECK_NEAR(CapOf(hp::kPresets[1], false, false, true, false), 0.03, 1e-6); // Focus calm target (<= 3)
        CHECK_NEAR(CapOf(hp::kPresets[1], true, false, true, false), 0.07, 1e-6);  // Focus combat steady (<= 7)
        // Standard itself: under the cap since the size audit (the HUD 2 size audit 3, private), nothing dropped
        const Out std0 = Compute(f, S);
        CHECK(std0.boxed <= cap && std0.budgetOff == 0 && std0.suppressed == 0);
        // a rule that suppresses by the budget (ship, then the loadout, then the list), at a cap under what stands: the ship and the loadout go, in order,
        // and the list stays
        Rules r = {Bit(Nav) | Bit(Ring) | Bit(Alert), true, {Ship, Loadout, List}, 3};
        const float low = std0.boxed - (std0.ship.Area() + std0.loadout.Area()) / (f.W * f.H);
        CHECK(BudgetSuppress(r, f, std0, 0, low) == (Bit(Ship) | Bit(Loadout)));
        CHECK(BudgetSuppress(r, f, std0, 0, cap) == 0);
        const Out o = ComputeWith(f, S, r);
        // another preset's data and cap (Speedrun: its combat card 0.15 tall, loadout 0.17; combat pad peak 10 %): the
        // drops are a prefix of the order and end under the cap; a rule that names only the ship stays over it. (The
        // whole order since the lanes, decision 4: they keep both prompts - card 3.7 + list 4.0 + 2 pills 1.1 + alert 1.4
        // = 10.2 % after the ship and the loadout - where the centred line between the old 0.62 loadout and the ship kept
        // one, 9.6 %)
        const Out o1 = ComputeWith(f, hp::kPresets[2], r);
        CHECK((o1.budgetOff & Bit(Ship)) && o1.boxed <= o1.budget && o1.nCtx == 2);
        if (!((o1.budgetOff & Bit(Ship)) && o1.boxed <= o1.budget))
            fprintf(stderr, "hud2_layout: speedrun budgetOff=%u boxed=%.4f budget=%.4f nCtx=%d\n", o1.budgetOff, o1.boxed,
                    o1.budget, o1.nCtx);
        Rules shipOnly = {Bit(Nav) | Bit(Ring) | Bit(Alert), true, {Ship}, 1};
        const Out o3 = ComputeWith(f, hp::kPresets[2], shipOnly);
        CHECK(o3.budgetOff == Bit(Ship) && o3.boxed > o3.budget); // what the rule does not name is never dropped
        // under the cap: nothing (combat steady, no list / line / alert: card 5.3 + ship 3.4 + loadout 5.2 = 13.9 %
        // against the 16 % Standard names for its combat on the pad)
        Frame lean = f;
        lean.alert = false, lean.m.alertW = 0, lean.m.nCtx = 0, lean.list = false;
        const Out o2 = ComputeWith(lean, S, r);
        CHECK(o2.boxed <= o2.budget && o2.budgetOff == 0);
        // the rectangles do not move for a suppression (a part fades, the others keep their places)
        CHECK(o.loadout.x0 == std0.loadout.x0 && o.card.y1 == std0.card.y1 && o.ctxY == std0.ctxY);
        // a tighter cap drops more, in order; never what the context already suppressed
        Frame g = f;
        g.letterbox = true;
        const Out lb = ComputeWith(g, S, r);
        CHECK(lb.budgetOff == 0); // the letterbox already took ship / loadout / list: under the cap
        // under the cap: nothing (calm, no target: the ship and the loadout 8.6 % against the default 10 %)
        Frame calm = Base(3840, 2160, false);
        calm.target = false;
        const Out c0 = ComputeWith(calm, S, r);
        CHECK(c0.boxed < c0.budget && c0.budgetOff == 0);
        // a cap the first drop cannot meet: the order goes on (ship, then the loadout, then the list)
        Frame big = f;
        big.hudScale = 130, big.textSize = 150;
        const Out ob = ComputeWith(big, S, r);
        CHECK((ob.budgetOff & Bit(Ship)) != 0);
        CHECK(ob.boxed <= ob.budget || ob.budgetOff == (Bit(Ship) | Bit(Loadout) | Bit(List)));
    }
    // ---- the reserved areas (GitHub issues 77 / 78): the layout's own boxes, as each placer read them before (the card
    // while a target shows, the list while it shows, the panels always), the prompts' plates and the alert placed;
    // what does not draw is quiet
    {
        Frame f = Base(3840, 2160, false);
        f.combat = f.list = f.alert = true;
        Prompts(f, 2, 0.16f, 0);
        f.m.alertW = 0.5f * f.H;
        const Out o = Compute(f, S);
        const Reserved& r = o.res;
        CHECK(r.Placed(ANav) && r.Placed(ACard) && r.Placed(AList) && r.Placed(AShip) && r.Placed(ALoadout) && r.Placed(ACons));
        CHECK(r.at[ACons].x0 == o.cons.x0 && r.at[ACons].y1 == o.cons.y1 && r.at[ALoadout].x0 == o.loadout.x0);
        CHECK(r.at[AList].y0 == o.thrY0 && r.at[AList].y1 == o.thrY1 && r.at[ACard].y1 == o.card.y1);
        CHECK(o.nCtx == 2 && r.Placed(ACtx0) && r.Placed(ACtx1) && !r.Placed(ACtx2) && r.Placed(AAlert) && !r.Placed(ADialogue));
        CHECK(r.at[ACtx0].x0 == o.ctxX[0] - 0.012f * f.H * o.k && r.at[ACtx0].y1 == o.ctxPY[0] + 0.026f * f.H * o.k);
        CHECK(r.at[AAlert].x0 == o.alertX0 && r.at[AAlert].y1 == o.alertY1);
        CHECK(r.quiet == 0);
        CHECK(r.Meets(o.cons, kAreasAll) == ACons && r.Free({0, 0, 1, 1}, kAreasAll));
        CHECK(r.Meets({o.cons.x0 - 5, o.cons.y0, o.cons.x0 - 1, o.cons.y1}, kAreasAll) < 0);
        CHECK(r.Meets({o.cons.x0 - 5, o.cons.y0, o.cons.x0 - 1, o.cons.y1}, kAreasAll, 8) == ACons); // (with a clearance)
        Frame calm = Base(3840, 2160, false);
        calm.target = false;
        const Out c = Compute(calm, S);
        CHECK(!c.res.Placed(ACard) && !c.res.Placed(AList) && !c.res.Placed(AAlert));
        Frame lb = f;
        lb.letterbox = true;
        const u32 q = Compute(lb, S).res.quiet;
        CHECK((q & (1u << ALoadout)) && (q & (1u << ACons)) && (q & (1u << ACard)) && !(q & (1u << ANav)) && !(q & (1u << AAlert)));
        // the subtitles' panel over a lane's row closes it and the rows above (its prompts take the other lane)
        promptfit::LaneGeom g = promptfit::ContextLanes(3840, 2160, 1, o.ship.x1, o.loadout.x0);
        const promptfit::LaneGeom g0 = g;
        Reserved d;
        d.at[ADialogue] = {g.lx0, g.y0 - g.pitch - 10, g.lx1, g.y0 - g.pitch + 10};
        FitLanes(g, d, 2160, 1);
        CHECK(g.leftRows == 1 && g.rightRows == 2 && g.lx0 == g0.lx0 && g.rx1 == g0.rx1);
        d.at[ADialogue] = {g.rx0, g.y0 - 5, g.rx1, g.y0 + 5};
        FitLanes(g, d, 2160, 1);
        CHECK(g.rightRows == 0 && g.leftRows == 1);
        const float wide[2] = {300, 300};
        const int right[2] = {1, 1};
        const promptfit::LanesPlaced p = promptfit::PlaceLanes(wide, nullptr, right, 2, 30, g, 2160, 1);
        CHECK(p.n == 1 && p.side[0] == 0 && p.row[0] == 0); // (the right lane closed, the left one row)
        // beside the panels nothing else moves: the lanes as ContextLanes made them
        promptfit::LaneGeom same = g0;
        FitLanes(same, o.res, 2160, 1);
        CHECK(same.lx0 == g0.lx0 && same.rx1 == g0.rx1 && same.leftRows == 2 && same.rightRows == 2);
        // a box over the flight (the cargo demand, Frame::box) is a reserved area: a lane row it meets closes as the subtitles'
        // panel does, the alert beside the ring keeps off it, and so does the notice; the panels keep their places
        Reserved b;
        promptfit::LaneGeom gb = g0;
        b.at[ABox] = {g0.lx0, g0.y0 - 5, g0.lx1, g0.y0 + 5};
        FitLanes(gb, b, 2160, 1);
        CHECK(gb.leftRows == 0 && gb.rightRows == 2 && std::string(AreaPart(ABox)) == "dialog");
        Frame fb = f;
        fb.box = {0.30f * 3840, 0.40f * 2160, 0.70f * 3840, 0.70f * 2160}; // (the 1280x800 plate's place: 356,372-911,552)
        fb.m.alertSide = -1, fb.m.alertW = 0.3f * fb.H;
        fb.m.noticeW = 0.25f * fb.H, fb.m.noticeH = 0.08f * fb.H;
        const Out ob = Compute(fb, S);
        CHECK(ob.res.Placed(ABox) && ob.res.at[ABox].x0 == fb.box.x0);
        CHECK(ob.res.Free({ob.alertX0, ob.alertY, ob.alertX1, ob.alertY1}, 1u << ABox));
        CHECK(!ob.noticeShow || ob.res.Free(ob.notice, 1u << ABox));
        for (int i = 0; i < ob.nCtx; ++i)
            CHECK(ob.res.Free(ob.res.at[ACtx0 + i], 1u << ABox));
        CHECK(ob.ship.x0 == o.ship.x0 && ob.loadout.x0 == o.loadout.x0 && ob.cons.y0 == o.cons.y0);
        CHECK(!Compute(f, S).res.Placed(ABox));
    }
    // ---- GitHub issue 78: the lanes above the panels end left of the consumables' cross (1280x800 at 120 %, the report's
    // screen: a long first prompt on the right - TRACTOR COUNTERMEASURE DROPPER - leaves no lane beside the panels)
    for (int kbm = 0; kbm < 2; ++kbm)
    {
        Frame f = Base(1280, 800, kbm != 0);
        f.target = false, f.hudScale = 120;
        Prompts(f, 3, 0.45f, 0);
        const float k = Scale(f);
        for (int i = 0; i < 3; ++i)
            f.m.labelMin[i] = 0.25f * 800 * k, f.m.side[i] = i < 2 ? 1 : 0;
        const Out o = Compute(f, S);
        CHECK(o.ctxFallback && o.nCtx >= 2);
        for (int i = 0; i < o.nCtx; ++i)
        {
            const Rect& plate = o.res.at[ACtx0 + i];
            CHECK(o.res.Free(plate, kAreasBottom | kAreasAlerts | (1u << ANav) | (1u << ACard) | (1u << AList)));
            if (o.ctxSide[i] == 1) // (the plate 0.012 H x k clear of the cross: the lanes' gap to a panel)
                CHECK(plate.x1 <= o.cons.x0 - 0.012f * 800 * o.k + 0.5f);
        }
        if (!kbm) // (the pad's: the first keeps its lane, squeezed; the keyboard's wider grid leaves it too little, it takes the left)
            CHECK(o.ctxSide[0] == 1 && o.ctxWrap[0]);
        if (g_test.verbose)
            printf("issue 78 lanes %s: k %.2f nCtx %d first side %d x %.0f w %.0f cons.x0 %.0f\n", kbm ? "K&M" : "pad", o.k, o.nCtx,
                   o.ctxSide[0], o.ctxX[0], o.ctxW[0], o.cons.x0);
    }
    // ---- the maintainer's prompt rule (decision 55: "Use free width, then try for a second row if that's possible, rule 2 is an
    // absolute last resort"): a prompt with no place beside the panels takes the lanes above them before it gives way.
    // 1280x800, keyboard and mouse, 100 %: the loot state's two tractor prompts (both the right lane's: CtxSide), the comm
    // feed's card over the left lane's upper row, the right lane too narrow for a squeezed prompt (since F4 the second gave way)
    {
        Frame f = Base(1280, 800, true);
        f.target = false;
        Prompts(f, 2, 0.26f, 0);
        const float k = Scale(f);
        for (int i = 0; i < 2; ++i)
            f.m.labelMin[i] = 0.12f * 800 * k, f.m.side[i] = 1;
        f.m.shipW = 253, f.m.loadW = 369; // (the panels' content widths read in game: ship 16..269, loadout 895..1264)
        f.dlg.cx0 = 16 / 1280.0f, f.dlg.cy0 = 592 / 800.0f, f.dlg.cx1 = 350 / 1280.0f, f.dlg.cy1 = 679 / 800.0f;
        const Out o = Compute(f, S);
        // the case: beside the panels the left lane's upper row is closed and the right lane is narrower than a squeezed prompt
        promptfit::LaneGeom g = promptfit::ContextLanes(1280, 800, o.k, o.ship.x1, o.loadout.x0, 0.915f, kBottomBandX0W, kBottomBandX1W);
        FitLanes(g, o.res, 800, o.k);
        CHECK(g.leftRows == 1 && g.rx1 - g.rx0 < f.m.base[1] - f.m.label[1] + f.m.labelMin[1]);
        CHECK(o.nCtx == 2 && !o.ctxFallback);
        CHECK(o.ctxPY[0] == o.ctxY); // (the first keeps its row beside the panels)
        CHECK(o.ctxPY[1] < std::min(o.ship.y0, o.loadout.y0)); // (the second above them)
        for (int i = 0; i < o.nCtx; ++i)
        {
            const Rect& plate = o.res.at[ACtx0 + i];
            CHECK(o.res.Free(plate, kAreasBottom | (1u << AChat) | (1u << ANav) | (1u << ACard) | (1u << AList)));
            CHECK(plate.x1 <= kBottomBandX0W * 1280 + 0.5f || plate.x0 >= kBottomBandX1W * 1280 - 0.5f);
            for (int j = 0; j < i; ++j)
            {
                const Rect& q = o.res.at[ACtx0 + j];
                CHECK(plate.x1 <= q.x0 || q.x1 <= plate.x0 || plate.y1 <= q.y0 || q.y1 <= plate.y0);
            }
        }
        if (g_test.verbose)
            printf("prompt rule: nCtx %d [%d %.0f+%.0f y%.0f] [%d %.0f+%.0f y%.0f] lanes beside %.0f-%.0f | %.0f-%.0f\n", o.nCtx,
                   o.ctxSide[0], o.ctxX[0], o.ctxW[0], o.ctxPY[0], o.ctxSide[1], o.ctxX[1], o.ctxW[1], o.ctxPY[1], g.lx0, g.lx1,
                   g.rx0, g.rx1);
        // ---- the room below the comm feed (decision 75: "I see some empty room below the side chat, why not make use of
        // that?"): the same frame with the calm ship panel held back (Standard's: hud2.cpp ShipPanelWanted) - a prompt
        // takes the bottom-left corner under the comm feed's card, before the rows above the panels; reading order (the
        // lower band's sheet Q3 "swap them"): the FIRST prompt takes the corner, the second stands beside the panel, left
        // to right = first to second
        Frame calm = f;
        calm.held = Bit(Ship);
        const Out q = Compute(calm, S);
        CHECK(q.nCtx == 2 && !q.ctxFallback);
        CHECK(q.ctxPY[0] == q.ctxY && q.ctxPY[1] == q.ctxY); // (both on the baseline row)
        CHECK(q.ctxX[0] + q.ctxW[0] + calm.m.ctxGap <= q.ctxX[1] + 0.5f); // (the first left of the second, a row's gap between)
        const Rect& corner = q.res.at[ACtx0];
        CHECK(corner.x0 >= q.mx - 0.5f && corner.y1 <= q.ship.y1 + 0.5f && corner.y0 >= 679.0f); // (inside the corner, under the card)
        CHECK(q.res.Free(corner, (1u << AChat) | (1u << ALoadout) | (1u << ACons) | (1u << ACtx1)));
        // ---- the loot notice in the same frame (the sheet's Q1, Q2): the prompt keeps the corner (no prompt moves for the
        // notice); the notice never climbs above the comm feed's cards' top - no place there: it waits (noticeWait)
        {
            Frame n = calm;
            n.m.noticeW = 0.30f * 800, n.m.noticeH = 0.11f * 800;
            const Out qn = Compute(n, S);
            for (int i = 0; i < 2; ++i)
                CHECK(qn.ctxX[i] == q.ctxX[i] && qn.ctxPY[i] == q.ctxPY[i]);
            const float cardsTop = qn.res.at[AChat].y0;
            CHECK(qn.res.Placed(AChat));
            if (qn.noticeShow)
                CHECK(qn.notice.y0 >= cardsTop - 0.5f && qn.res.Free(qn.notice, kAreasAll & ~qn.res.quiet & ~(1u << ANotice)));
            // the cards' stack reaching up to the nav (three cards): every place above the corner is gone - it waits
            Frame tall = n;
            tall.dlg.cy0 = 0.30f;
            const Out qt = Compute(tall, S);
            CHECK(!qt.noticeShow && !qt.res.Placed(ANotice) && NoticeWaits(true, true, qt.noticeShow, false));
            // ... and today's climb without the cards (none show: no limit), a place found: no wait
            Frame bare = n;
            bare.dlg = hud2layout::Dialogue();
            const Out qf = Compute(bare, S);
            CHECK(qf.noticeShow && !NoticeWaits(true, true, qf.noticeShow, false));
            // ---- only a prompt the player can see holds room against the notice (the lead's rule on verifier finding 1):
            // (a) hud_prompts ON CHANGE, the corner prompt faded out, the comm card up: the notice takes the corner;
            // (b) the prompt back: it has the corner, the notice waits (or its next place, never above the cards) and
            // keeps its remaining time
            Frame faded = n;
            faded.m.noticeW = 0.25f * 800, faded.m.noticeH = 0.07f * 800; // (a card that fits under the comm card)
            faded.ctxSeen = false;
            const Out qa = Compute(faded, S);
            CHECK(qa.noticeShow && qa.notice.x0 == qa.mx && qa.notice.y1 >= qa.ship.y1 - 0.5f); // (the corner)
            CHECK(qa.ctxX[0] == q.ctxX[0] && qa.ctxPY[0] == q.ctxPY[0]); // (the faded prompt keeps its place)
            CHECK((qa.res.quiet & kAreasContext) == kAreasContext); // (quiet: the lint and the travel read them as not drawn)
            CHECK(qa.res.Free(qa.notice, kAreasAll & ~qa.res.quiet & ~(1u << ANotice)));
            Frame back = faded;
            back.ctxSeen = true;
            const Out qb = Compute(back, S);
            CHECK(qb.ctxX[0] == q.ctxX[0] && qb.ctxPY[0] == q.ctxPY[0]); // (the prompt has the corner)
            CHECK(!qb.noticeShow || (qb.res.Free(qb.notice, kAreasAll & ~qb.res.quiet & ~(1u << ANotice)) &&
                                     qb.notice.y0 >= qb.res.at[AChat].y0 - 0.5f));
            {
                hud2notice::Notice card;
                card.Add(7, L"SHIELD BATTERY", 7);
                card.Step(1.0f, 0, NoticeWaits(card.Up(), true, qa.noticeShow, false)); // shown 1 s
                for (int i = 0; i < 300; ++i)                                           // the prompt back 5 s
                    card.Step(1.0f / 60, 0, NoticeWaits(card.Up(), true, qb.noticeShow, false));
                CHECK(qb.noticeShow ? card.left < 0.01f : card.left == hud2notice::kHoldS - 1.0f);
                CHECK(!qb.noticeShow); // (in this frame: no other place below the card)
            }
            if (g_test.verbose)
                printf("lower band: prompts [%.0f+%.0f] [%.0f+%.0f]; notice %s at %.0f,%.0f (cards' top %.0f); 3 cards: %s\n",
                       qn.ctxX[0], qn.ctxW[0], qn.ctxX[1], qn.ctxW[1], qn.noticeShow ? "shown" : "waits", qn.notice.x0,
                       qn.notice.y0, cardsTop, qt.noticeShow ? "shown" : "waits");
        }
        // the panel showing again (a fight; still fading in counts): the corner closes, the rows above the panels as before
        Frame waking = calm;
        waking.drawn = Bit(Ship);
        const Out u = Compute(waking, S);
        CHECK(u.nCtx == 2 && u.ctxPY[1] < std::min(u.ship.y0, u.loadout.y0));
        // a box over the flight in the corner (one that keeps its place, as the comm feed's cards) closes the corner too
        Frame low = calm;
        low.box = {16, 700, 250, 790}; // (the corner only: the left lane beside the panels keeps its baseline row)
        const Out d = Compute(low, S);
        CHECK(d.nCtx == 2 && d.ctxPY[1] < std::min(d.ship.y0, d.loadout.y0));
        // a prompt too wide for either lane beside the panels, not squeezed (the K&M loot state at hud_scale 80 / 130 in
        // game): the corner before the fallback's rows above the panels
        Frame wide = calm;
        wide.m.nCtx = 1, wide.m.base[0] = 230, wide.m.labelMin[0] = wide.m.label[0] = 180;
        const Out e = Compute(wide, S);
        CHECK(e.nCtx == 1 && !e.ctxFallback && e.ctxPY[0] == e.ctxY && e.ctxX[0] < e.ship.x1);
        // ... and a second prompt that fits beside the panels then takes its row there (the first's no-fit ended that line)
        Frame two = wide;
        two.m.nCtx = 2, two.m.base[1] = 120, two.m.labelMin[1] = two.m.label[1] = 80;
        const Out e3 = Compute(two, S);
        CHECK(e3.nCtx == 2 && e3.ctxX[0] < e3.ship.x1 && e3.ctxX[1] > e3.ship.x1 && e3.ctxPY[1] == e3.ctxY);
        two.dlg = hud2layout::Dialogue(); // (no comm card: the corner's upper row is open, the lane beside the panels still first)
        const Out e4 = Compute(two, S);
        CHECK(e4.nCtx == 2 && e4.ctxX[0] < e4.ship.x1 && e4.ctxX[1] > e4.ship.x1 && e4.ctxPY[1] == e4.ctxY);
        wide.drawn = Bit(Ship);
        const Out e2 = Compute(wide, S);
        CHECK(e2.nCtx == 1 && e2.ctxFallback);
        if (g_test.verbose)
            printf("corner: nCtx %d [%d %.0f+%.0f y%.0f] [%d %.0f+%.0f y%.0f]; closed by a box: nCtx %d [%d %.0f+%.0f y%.0f]\n",
                   q.nCtx, q.ctxSide[0], q.ctxX[0], q.ctxW[0], q.ctxPY[0], q.ctxSide[1], q.ctxX[1], q.ctxW[1], q.ctxPY[1], d.nCtx,
                   d.ctxSide[1], d.ctxX[1], d.ctxW[1], d.ctxPY[1]);
    }
    // ---- the list's rows by their room (unit S5, 3 Dec 2026: the screen-space check's list x loadout, 10 contacts at
    // hud_scale 130 ran under the loadout's cross and ship line): Standard and Focus, both forms, the matrix's screens and
    // scales - the list's bottom (its "+n" line's room with it) at least 0.02 H above the loadout and its cross wherever the
    // floor of 3 rows fits; the rows a model holds that do not fit laid out as cut; a list that fits as it was
    {
        const float screens[][2] = {{1024, 768}, {1280, 800}, {1920, 1080}, {3840, 2160}, {1280, 1024}, {2560, 1080}};
        int capped = 0, checked = 0;
        for (const hp::Preset* P : {&S, &hp::kPresets[kFocusIndex]})
            for (const auto& s : screens)
                for (int kbm = 0; kbm < 2; ++kbm)
                    for (int scale : {80, 100, 130})
                    {
                        Frame f = Base(s[0], s[1], kbm != 0);
                        f.hudScale = scale, f.combat = f.list = true, f.listRows = 10, f.listMore = false;
                        const Out o = Compute(f, *P);
                        if (o.listInCard) // (Focus's pad: its rows inside the card)
                            continue;
                        const float H = f.H, k = o.k, row = 0.042f * H * k;
                        const float lo = std::min(o.loadout.y0, o.cons.y0) - 0.02f * H;
                        const float floor3 = o.thrY0 + (0.034f + 0.022f + 0.022f + 0.042f * 3 + 0.03f) * H * k;
                        ++checked;
                        if (floor3 <= lo)
                            CHECK(o.thrY1 <= lo + 0.01f);
                        Frame few = f;
                        few.listRows = 2;
                        const Out g = Compute(few, *P);
                        CHECK(g.thrY1 == g.thrY0 + 0.034f * H * k + 0.022f * H * k + (0.022f + 0.042f * 2) * H * k); // (fits: as it was)
                        capped += o.thrY1 < o.thrY0 + (0.034f + 0.022f + 0.022f + 0.042f * 10) * H * k - row / 2;
                        CHECK(ListRowsFit(ListRoomOf(o), kListRowsMax, true) >= kListRowsMin);
                    }
        CHECK(checked > 0 && capped > 0); // (k 1.3 at 1280x800 holds fewer than 10: the bench's state)
        CHECK(ListRowsFit(ListRoom{}, kListRowsMax, true) == kListRowsMax); // (no layout yet: no cap)
        CHECK(ListRowsFit(ListRoom{}, 7, false) == 7);
        // the "n-m OF total" line's room only where it shows (S5 r3, 5 Dec 2026): the game's alertlist scene at 1280x800,
        // hud_scale 100 (k 1.08; research\experience\bench\record\ud_run2_arch, its layout's fields) - 7 of 7 rows fit
        // without the line (the 7th row 44 px over the cross, the air 16); 7 of more, or 8, are cut to 6 and the line
        for (const float top : {209.216019f, 185.810318f}) // (the keyboard's list top; the pad scene's)
        {
            ListRoom r;
            r.top = top, r.colX0 = 886.549316f, r.colX1 = 1264, r.loadout = {885.7f, 651.920044f, 1264, 788};
            r.cross = {1079.67993f, top > 200 ? 555.152039f : 527.504028f, 1264, 645.008057f}, r.H = 800, r.k = 1.08f;
            CHECK(ListRowsFit(r, 7, false) == 7 && ListRowsFit(r, 7, true) == 6 && ListRowsFit(r, 8, false) == 6);
            CHECK(ListRowsFit(r, 3, false) == 3 && ListRowsFit(r, 0, false) == 0 && ListRowsFit(r, kListRowsMax, true) == 6);
        }
        if (g_test.verbose)
            printf("hud2_layout: list rows capped by their room in %d of %d frames\n", capped, checked);
    }
    // ---- fail closed: no screen
    {
        Frame f;
        const Out o = Compute(f, S);
        CHECK(o.W == 0 && o.card.Area() == 0 && o.suppressed == 0);
    }
}
