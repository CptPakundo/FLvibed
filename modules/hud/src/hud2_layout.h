// HUD 2's layout core (modules\hud\docs\UI_HUD2_PRESETS.md 6 step 5; modules\hud\docs\UI_HUD2.md 3.4): ONE function that computes a frame's
// element rectangles - the nav, the target card and its threat list, the ship panel, the loadout, the ring, the context
// line, the alert, the HUD bus's free areas - from the drawn preset's data (core\ui_meta.h uimeta::hud2p, generated from
// docs\data\UI_SPEC.json "hud2_presets": margins, the ring radius, the elements' numbers per context, the boxed budgets) for
// the frame's context (calm / combat / letterbox), device (pad / keyboard and mouse) and screen (W, H, the scale k that
// carries the aspect factor), plus which elements the preset's rules suppress. Pure: no game call, no globals, no system
// headers (core\pre.h / common.h), so tests\unit\hud2_layout_test.cpp runs the same code as the game. The impure half (the
// text measures for the context line and the alert, the subtitles' dialogue rectangle from the HUD bus) is hud2.cpp
// ComputeLayout, which feeds Frame and copies Out into hud2::Layout for the parts.
//
// Built layouts (hud2_preset.h kBuilt): Standard and Focus (hud2_presets.md 2.2, UI_HUD2_PRESETS.md 6 step 8's first preset after Standard; 31 Oct
// 2026); Speedrun and Guided draw as Standard until their steps (with the maintainer's frames between each). Standard is
// today's HUD 2 to the bit: where the spec's number for an element is the one today's HUD draws, it comes from the data;
// where today's literal differs from the spec (the spec's Standard is the REFINED design, hud2_presets.md 2.1 "Today's HUD 2,
// refined": compact calm forms, 0.36-wide corners), it stays an explicit override below (namespace std_ov), each naming
// its gap, until step 8 re-baselines Standard with the maintainer's frames. Focus's corners are FocusCorners (its numbers
// from the data, the literals the spec leaves open in namespace focus_ns, each a decision for the maintainer: hud2_presets.md 2.2);
// its reveal (what it holds back in calm, the wakes, the peek, the fight form's ease and linger) is Reveal below.
// Not here yet: combat-on-damage, the 21:9 frame (hud_frame), chatFree.y1 per preset, the target's on / off-screen state
// (step 6: Focus draws its card's off-screen form, Rules::cardOffForm).
#pragma once
#include "common.h"
#include "game/promptfit.h"
#include "ui/ease.h"
#include "ui/tune.h"
#include "ui_meta.h"

namespace hud2layout
{
namespace hp = uimeta::hud2p;

// ---- the elements
enum Elem : int
{
    Nav,
    Card,
    List, // the threat list under the card (the pad's in combat; the keyboard form's contact list)
    Ship,
    Loadout,
    Ring,
    Context,
    Alert,
    kElemCount
};
inline const char* ElemName(int e)
{
    static const char* const kNames[kElemCount] = {"nav", "card", "list", "ship", "loadout", "ring", "context", "alert"};
    return e >= 0 && e < kElemCount ? kNames[e] : "?";
}
constexpr u32 Bit(int e) { return 1u << e; }

struct Rect
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float Area() const { return x1 > x0 && y1 > y0 ? (x1 - x0) * (y1 - y0) : 0.0f; }
};

// ---- a preset's layout rules (beside its data): what it suppresses
struct Rules
{
    u32 letterboxKeep;   // the elements that stay while the game's letterbox is up (the rest are suppressed)
    bool budgetSuppress; // drop elements in `drop` order while the boxed area is over the preset's cap
    int drop[kElemCount];
    int dropCount;
    // (the defaults below are Standard's: today's layout)
    int corners = 0;          // the corners' geometry: 0 Standard's (std_ov), 1 Focus's (FocusCorners)
    bool listInCard = false;  // the pad's threat rows inside the card's plate (no plate of their own)
    u32 unplated = 0;         // elements drawn as free text: not in the boxed area
    bool cardOffForm = false; // the card draws its off-screen form (name + distance) while the on / off-screen state is
                              // unknown (step 6); the budget's case follows the form drawn (CapOf: off screen = peak)
    bool capPills = false;    // the context line keeps at most the preset's pills_max for the context
};
// hud_preset 1 = Focus (tools\research\ui_meta.py HUD2_PRESET_IDS order; hud2_preset.h Focus)
constexpr int kFocusIndex = 1;
static_assert(hp::kPresetCount == 4 && hp::kPresets[kFocusIndex].index == kFocusIndex, "uimeta::hud2p::kPresets order");
// Standard: the letterbox collapses HUD 2 to the nav's chip and the alert (the ring went too on the maintainer's word, 6 Nov 2026: it stayed alone in a jump; UI_SPEC.json Standard "letterbox":
// "the jump countdown chip stays"; hud2.cpp Update's rule since the round 3 critique: the side panels straddled the
// bars). No budget suppression: today's HUD is over the boxed budget in nearly every context (measured 31 Oct 2026:
// 15-19 % against 10 % calm / 17 % combat - the lint's WARN); the spec's compact calm forms bring Standard under it, and
// they are step 8's (with the maintainer's frames), so dropping a part now would move Standard.
// Focus: the same letterbox collapse ("Letterbox: the chip, arcs only below nominal" - the arcs' rule is
// Reveal's); its corners; the pad's 2 threat rows inside the card ("card + 2 threat rows"); the bottom-left as free text
// ("escorts as free text", the hold strip: no plate); the card's off-screen form until step 6 (its name and distance
// would be lost off screen otherwise); <= 1 pill calm / 2 combat. No budget rule: its plates fit its caps by construction
// (tests\unit\hud2_layout_test.cpp checks the display matrix); a wake or a peek is transient like the alert and is not dropped.
// The presets not built draw as Standard (hud2preset::Drawn): RulesOf answers Standard's for them.
inline const Rules& RulesOf(int drawn)
{
    static constexpr Rules kStandard = {Bit(Nav) | Bit(Alert), false, {}, 0, 0, false, 0, false, true};
    static constexpr Rules kFocus = {Bit(Nav) | Bit(Alert), false, {}, 0, 1, true, Bit(Ship), true, true};
    return drawn == kFocusIndex ? kFocus : kStandard;
}
// The elements the context suppresses (the letterbox today). hud2.cpp Update takes the fades' targets from it, the
// layout reports it.
inline u32 ContextSuppressed(const Rules& r, bool letterbox)
{
    return letterbox ? ((Bit(kElemCount) - 1) & ~r.letterboxKeep) : 0u;
}

// ---- the input
// The impure measures (hud2_parts.cpp, made with this frame's k: Scale below): the context line's prompts and the alert.
struct Measures
{
    bool ctxMeasured = false; // false = the player types: the line measures 0 and steps aside (ContextWidths false)
    int nCtx = 0;             // the model's context prompts (0..3 are placed)
    float base[3] = {}, glyph[3] = {}, label[3] = {}; // each prompt's width without a HOLD word, its glyph's, its label's
    float labelMin[3] = {}; // the narrowest the label reads whole in: two lines at the floor (promptfit LabelMinWidth;
                            // 0 = not measured: two floor-sized ems, the old marquee's squeeze)
    bool hold[3] = {};
    int side[3] = {}; // each prompt's lane: 0 the left (beside the ship panel), 1 the right (beside the loadout): hud2.cpp
                      // CtxSide (the maintainer's decision 4)
    float slotKeyW = 0; // the keyboard form: the widest of the 4 consumables' keycaps (tight) at the drawn preset's size
                        // (0 = not measured: 0.03 H x k) - the stacked cross's width (decision 3)
    promptfit::HoldDims dims;
    float ctxGap = 0;  // ContextGap (the space between prompts)
    float ctxWord = 0; // ContextWordSize (the HOLD word's text size)
    float alertW = 0;  // the alert card's width (DrawAlert measure), 0 = no alert text
    int alertSide = 0; // beside the ring: -1 the left (shield) arc, +1 the right (hull) arc, 0 top-centre (GitHub issue 21)
    float heldW[2] = {}; // the cards a newer alert pushed down (0 = none), the newer first: width, side as above
    int heldSide[2] = {};
    // the panels sized to their content (0.2.1 round 3, the maintainer: "they only need to be as big as the content they
    // display"; hud2_flight.md 2): Standard's card (with the list under it), ship panel and loadout base panel widths
    // (pixels) as hud2.cpp eased them from the measures (hud2_parts.cpp *ContentWidth, its minimum and hysteresis);
    // the spec's widths (std_ov kCardW / kShipW / kLoadW(Kbm)) are their maxima. 0 = unmeasured: the maxima.
    float cardW = 0, shipW = 0, loadW = 0;
    float cardH = 0;      // the target card's height for its rows (pixels, eased; hud2_parts.cpp CardContentHeight), 0 = unmeasured: the spec's
    float cardFloorH = 0; // the card's least height, live only: under k 1 the pad's rows stand at the text floor (the hull's row ran past the plate at 1280x800, p2t)
    // their HEIGHTS too (0.2.1 round 6, the maintainer: one gun row and no launcher left a big empty area): the ship panel and
    // the loadout base panel (pixels, eased the same way; hud2_parts.cpp *ContentHeight), anchored to the bottom margin;
    // std_ov::kShipH / the preset's loadout h their maxima, kShipMinH / kLoadMinH their floors. 0 = unmeasured.
    float shipH = 0, loadH = 0;
    float noticeW = 0, noticeH = 0; // the flight notice's card (pixels; hud2_parts.cpp DrawNotice measures), 0 = none shows
    // ... its lines wrapped to the widths kNoticeWrapH (a long name, its "(dot) FULL": issue 87), tried in turn where the
    // wider forms find no place; 0 = not measured (the one-line card is no wider than that)
    float noticeWrapW[3] = {}, noticeWrapH[3] = {};
};
// The subtitles' dialogue panel as the HUD bus last published it (fractions of the screen; hud2.cpp reads the bus).
struct Dialogue
{
    bool fresh = false; // a fresh, non-empty record (the subtitles' frame changed within the last 2 publishes)
    bool comm = false;  // the comm surface shows (a fresh panel in the upper 30 %, or `hud2 sim <name>+comm`)
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0; // the comm feed's cards as drawn in HUD 2's chat band (fresh; cx1 <= cx0: none)
};
struct Frame
{
    float W = 0, H = 0;
    int hudScale = 100, textSize = 100; // hud_scale, text_size (promptfit::Hud2ScaleOn)
    // hud_size as it resolved (core\game\hudsize.h Apply; the frame's copies): Large's margins, the scale's base, the text floor
    bool deck = false;
    float baseK = 1.0f, floorH = 0.024f;
    bool kbm = false;                   // the keyboard-and-mouse form
    bool combat = false;               // the fight forms' context (the budget's case)
    bool letterbox = false;             // the game's cinematic bars are up
    bool target = false;                // a target card shows
    bool targetOff = false;             // the target is off screen (no on / off-screen state yet: always false today)
    bool list = false;                  // the threat / contact list shows (hud2.cpp ListShown)
    int listRows = 2;                   // its rows (the pad: 2; the keyboard form: the threats it holds)
    bool listMore = false;              // the contact list has more rows than it shows (its "n-m OF total" line)
    bool alert = false;                 // the alert card shows (for the budget)
    float navRight = 0;                 // the nav's drawn right edge last frame (0 = none yet)
    // the nav's drawn bottom last frame, eased (0 = none yet): Focus's nav grows with its chip lines; Standard's box is as
    // tall as it up to its old height (0.2.1 round 4)
    float navBottom = 0;
    // a box over the flight that the player answers (the cargo demand's plate: modules\hud\src\h2_ask.h Plate;
    // pixels, x1 <= x0 none): a reserved area while it stands
    Rect box;
    // (Focus; Standard reads none of these)
    float form = -1;     // the card's fight form 0..1 as Reveal eased it (-1 = the context's: combat 1, else 0)
    u32 held = 0;        // the elements the reveal holds back this frame (not in the boxed area)
    // (every preset) the elements still drawn this frame, their fades not ended: one held back or suppressed keeps its area
    // (not quiet) until it has faded out - the notice stood over a ship panel still fading (0.4.6). 0 = none known: what
    // is held back or suppressed is quiet at once
    u32 drawn = 0;
    // the context prompts can be seen (their fade above Draw's threshold, fading in counts): false = faded out
    // (hud_prompts ON CHANGE after its 4 s): their areas are quiet, so they hold no room against the flight notice
    bool ctxSeen = true;
    Measures m;
    Dialogue dlg;
};

// ---- the reserved areas (GitHub issues 77 and 78): what stands on the flight HUD this frame, one rectangle per area, from
// the solved layout as it is placed (ComputeWith). Every placer that keeps something off HUD 2's parts asks this one list:
// the context lanes (FitLanes), the alert cards beside the ring and their dialogue fallback, the targeting display's name
// block and the other ships' marks (hud2_target.cpp); the lint fails a part drawn over another part's area (hud2_lint.h
// part.over). Before it each placer copied the boxes it knew of by hand, and the lanes above the panels missed the
// consumables' cross (issue 78).
enum Area : int
{
    ANav,
    ACard,     // the target card's plate (a target shows)
    AList,     // the threat / contact list under the card (it shows)
    AShip,     // the ship panel
    ALoadout,  // the loadout's base panel (the weapons)
    ACons,     // the consumables' cross stacked on it
    ACtx0,     // each context prompt's plate (its wrapped label and a HOLD word over it included)
    ACtx1,
    ACtx2,
    AAlert,    // the alert card
    AHeld0,    // the cards a newer alert pushed down
    AHeld1,
    ADialogue, // the subtitles' dialogue panel (not HUD 2's: its keep-off)
    AChat,     // the subtitles' comm feed in HUD 2's chat band, its cards as drawn (not HUD 2's: it keeps its place, the
               // prompt lanes and the notice keep off it; the alert cards do not - the feed narrows for them, one owner)
    ABox,      // a box over the flight that the player answers (the cargo demand: Frame::box), drawn over the HUD with
               // its answers on it: everything that can move keeps off it; the centre stack stands under it
    ANotice,   // the flight notice (PlaceNotice: placed last, so it keeps off everything above and nothing moves for it)
    kAreaCount
};
// The HUD part that draws an area (the lint's component names: hud2_lint.h PartOf); "" = none of HUD 2's (the subtitles'
// panel: a prompt on it is the lint's prompt.subtitles); "chat" = the subtitles' comm feed, which no HUD 2 part may cover;
// "dialog" = a box over the flight (hud2_lint.h part.over: the centre stack under it apart).
inline const char* AreaPart(int a)
{
    static const char* const kParts[kAreaCount] = {"nav",     "card",    "card",  "ship",  "loadout", "loadout", "context",
                                                   "context", "context", "alert", "alert", "alert",   "",        "chat",
                                                   "dialog",  "notice"};
    return a >= 0 && a < kAreaCount ? kParts[a] : "";
}
inline const char* AreaName(int a)
{
    static const char* const kNames[kAreaCount] = {"nav",  "card",  "list",  "ship",  "loadout", "cons",      "ctx0",
                                                   "ctx1", "ctx2",  "alert", "held0", "held1",   "subtitles", "chat",
                                                   "box",  "notice"};
    return a >= 0 && a < kAreaCount ? kNames[a] : "?";
}
constexpr u32 kAreasAll = (1u << kAreaCount) - 1;
constexpr u32 kAreasContext = (1u << ACtx0) | (1u << ACtx1) | (1u << ACtx2);
constexpr u32 kAreasAlerts = (1u << AAlert) | (1u << AHeld0) | (1u << AHeld1);
constexpr u32 kAreasBottom = (1u << AShip) | (1u << ALoadout) | (1u << ACons); // the panels the context lanes hug
constexpr u32 kAreasSubtitles = (1u << ADialogue) | (1u << AChat); // the subtitles'
constexpr u32 kAreasCloseRows = kAreasSubtitles | (1u << ABox); // not HUD 2's, they keep their place: a lane row they meet closes
struct Reserved
{
    Rect at[kAreaCount]; // x1 <= x0: not placed this frame
    u32 quiet = 0;       // placed but not drawn: held back (Focus's reveal, Standard's calm ship panel) or suppressed
                         // (the letterbox). The placers keep off them as before; the lint skips them
    bool Placed(int a) const { return at[a].x1 > at[a].x0; }
    // The first placed area of `mask` that `q` meets with `clear` between them, -1 none.
    int Meets(const Rect& q, u32 mask, float clear = 0) const
    {
        for (int a = 0; a < kAreaCount; ++a)
            if ((mask & (1u << a)) && Placed(a) && q.x0 - clear < at[a].x1 && q.x1 + clear > at[a].x0 &&
                q.y0 - clear < at[a].y1 && q.y1 + clear > at[a].y0)
                return a;
        return -1;
    }
    bool Free(const Rect& q, u32 mask, float clear = 0) const { return Meets(q, mask, clear) < 0; }
};

// ---- the output (pixels of the back buffer)
struct Out
{
    Reserved res; // the reserved areas (above): every placer reads them
    float W = 0, H = 0, k = 1, aspect = 1;
    float mx = 0, my = 0, cx = 0, cy = 0, R = 0;
    Rect nav;
    float navMaxX = 0; // the nav's texts are cut to end here
    Rect card;         // the target card (its plate: x0..x1, y0..y1)
    float thrY0 = 0, thrY1 = 0; // the threat list's top and bottom (x = the card's)
    Rect ship, loadout;
    Rect cons; // the consumables' cross stacked on the loadout's right end (the maintainer's decision 3): the
               // loadout's base panel holds the weapons only; part of the Loadout element (its fades, its budget)
    float consCells = 0; // what the cross covers when it stands as small dark cells with no plate (pixels squared; 0: `cons` whole)
    int nCtx = 0; // the context prompts that stay (the last give way first)
    float ctxY = 0, ctxX0 = 0, ctxX1 = 0, ctxTop = 0; // the baseline; the prompts' extent (both lanes); the top
    promptfit::HoldPlan ctxPlan;
    float ctxW[3] = {};
    float ctxX[3] = {}, ctxPY[3] = {}; // each prompt's left edge and centre line (the lanes, decision 4)
    int ctxSide[3] = {};               // ... its lane (0 left, 1 right)
    bool ctxWrap[3] = {};              // ... squeezed: its label may wrap onto two lines, its plate ctxTall taller (0.2.1)
    float ctxTall = 0;                 // what a wrapped prompt's plate grows upward (pixels)
    bool ctxFallback = false;          // no lane beside the panels had room (4:3 / 5:4 at large scales): the lanes above
                                       // them (promptfit.h LanesAbove, hud2_flight.md 6.2)
    float alertY = 0, alertX0 = 0, alertX1 = 0, alertY1 = 0;
    float heldX[2] = {}, heldY[2] = {}; // the held cards' places; heldShow false: no card, or its place is taken
    bool heldShow[2] = {};
    Rect ringBus, topFree, chatFree; // the HUD bus's rectangles (hud2.cpp Publish)
    u32 suppressed = 0;              // every element the preset suppresses this frame (context + budget)
    u32 budgetOff = 0;               // ... of them by the budget
    float boxed = 0, budget = 0;     // the plates' area / the screen's, and the preset's cap for the frame's case
    // (Focus: Standard leaves these at their defaults)
    u32 held = 0;            // the elements the reveal holds back (Frame::held)
    u32 unplated = 0;        // the elements drawn as free text (Rules::unplated)
    bool listInCard = false; // the threat rows thrY0..thrY1 lie inside the card's plate
    float form = 0;          // the card's fight form drawn (0 calm .. 1 the combat form; its rows fade in from 0.8)
    float bandY = 0;         // the band's centre line (0 = none): inside the arcs' circle since 31 Oct 2026
    float holdY = 0;         // the hold strip's centre line (0 = none)
    float shipTop = 0;       // the escort rows' drawn top (0 = none): the bottom-left block's reserved area reaches it
    // the lower centre's clear zone (hud2_flight.md 1.5): its top = the ring's lowest drawn edge
    // (RingBottom) + the centre stack's 0.01 H; x kBottomBandX0W .. X1W, down to the screen's bottom
    float clearY0 = 0;
    Rect notice;              // the flight notice's card (PlaceNotice)
    bool noticeShow = false;  // ... it has a place this frame (false: none free, or no notice)
    float noticeWrapAt = 0;   // ... in a wrapped form: the width its lines wrap to (pixels; 0 = one line each)
};

// ---- Standard's overrides: today's literals the spec cannot express without moving Standard (the maintainer's rule:
// Standard must not move; its frames are re-baselined once, hud_preset 0 pinned). Each names its gap against
// UI_SPEC.json "hud2_presets" Standard; step 8 retires them into the spec's compact / fight forms (hud2_presets.md 2.1).
namespace std_ov
{
// (FLV_TUNE_F, core\ui\tune.h: constexpr here; a live value on the design bench, which Keep writes back into the line)
FLV_TUNE_F(kCardW, 0.36f);     // the card to its spec (the HUD 2 size audit 3.2, private)
constexpr float kCardH = 0.17f, kCardHKbm = 0.21f; // its height, the keyboard form's with its click row
constexpr float kCardColView = 0.13f, kCardColIcon = 0.085f; // its left column: a wireframe view's, or the flat icon's
FLV_TUNE_F(kNavMinW, 0.25f);   // nav width rule: the spec's w_max 0.38 (calm); today's nav takes 0.25..0.62 H x k
FLV_TUNE_F(kNavMaxW, 0.62f);   //   and keeps 0.42 H free for the dialogue panel before the card (SUBS, 25 Oct
FLV_TUNE_F(kNavDialogue, 0.42f); //   2026: at 4:3 a nav to 0.515 W left the panel 0.105 W)
FLV_TUNE_F(kNavPadX, 0.02f);   // the nav's box: from the margin - 0.02 H, - 0.01 H (the spec: x 0.089, y 0.05 bare)
FLV_TUNE_F(kNavPadY, 0.01f);
FLV_TUNE_F(kNavH, 0.29f);      // nav height: the spec's h_max 0.30 / K&M 0.32; today 0.29 / 0.338 (the K&M
FLV_TUNE_F(kNavHKbm, 0.338f);  //   maneuver row)
FLV_TUNE_F(kNavEdge, 0.01f);   // the nav's right edge: its drawn text + 0.01 H (not in the spec)
FLV_TUNE_F(kListLift, 0.02f);  // the threat list with no target: 0.02 H x k above the card's top (the keyboard
                                    // form's header where the card would be; the spec: "under the card" only)
FLV_TUNE_F(kListHead, 0.034f); // the threat list: header 0.034 + 0.022 + 0.022 + rows 0.042 (+ 0.03 "+n");
FLV_TUNE_F(kListGap1, 0.022f); //   the spec's block is a 0.044 header and 0.032 rows (0.11 tall); the K&M
FLV_TUNE_F(kListGap2, 0.022f); //   header alone 0.06
FLV_TUNE_F(kListRow, 0.042f);
FLV_TUNE_F(kListMore, 0.03f);
FLV_TUNE_F(kListHeadOnly, 0.06f);
FLV_TUNE_F(kShipGrowW, 0.36f); // the ship panel's most for long content (long credit counts clipped at kShipW)
FLV_TUNE_F(kShipW, 0.31f);     // the ship panel: the spec's compact 0.30 x 0.12 (calm), fight 0.36 x 0.15; today
FLV_TUNE_F(kShipH, 0.15f);     //   0.31 x 0.15 in every context (0.17 until the maintainer's A5: "keep these
                                    //   panels at identical height" - the loadout's 0.15; its rows: hud2_parts.cpp DrawShip).
                                    //   0.40 wide until the maintainer's "wasted space" (hud2_presets.md 2.1): the icon
                                    //   column 0.12 -> kShipViewW, its gaps 0.035 / 0.041 -> 0.005 / 0.015, the right pad
                                    //   0.018 -> 0.014, the text column 0.232 -> 0.189 - the left context lane gains 0.09 H:
                                    //   K&M "[SHIFT+W] CANCEL CRUISE" (0.254 H with the tight keycap) fits unsqueezed at
                                    //   16:9 (lane 0.276) and 16:10 (0.249 vs 0.241)
FLV_TUNE_F(kShipViewW, 0.085f); // the ship panel's icon column (and the game's wireframe window, hud2.cpp): the icon
                                     //   at half the panel's height (0.075, the maintainer's glyph rule) + 0.005 each side
FLV_TUNE_F(kLoadW, 0.40f);     // the loadout's base panel: the weapons only since the maintainer's decision 3 (31 Oct
FLV_TUNE_F(kLoadWKbm, 0.44f);  //   2026: "LOADOUT too wide because of the consumables") - was 0.62 / K&M 0.66 with the
                                    //   cross inside (the spec's fight 0.48, compact 0.36); the names keep ~0.23 H (was
                                    //   0.25), the K&M form its group keycaps' column; its height 0.15 IS the spec's fight
                                    //   form's, the ship panel's (A5)
FLV_TUNE_F(kConsW, 0.20f);     // the consumables' cross stacked on the base panel's right end (decision 3): the pad's
                                    //   D-pad cross as it was (slots 0.046 at 1.15 x / 0.88 x 0.050), 0.0195 margins
FLV_TUNE_F(kConsWKbm, 0.16f);  //   the keyboard form's 2 x 2 grid: 0.16 H x k + its two key columns (Measures::slotKeyW;
FLV_TUNE_F(kConsKeyW, 0.03f);  //   0.03 H x k while unmeasured) - 0.018 margins, cells key + 0.008 + 0.046, 0.016 apart
FLV_TUNE_F(kConsH, 0.136f);    //   0.136 tall (its cells' extent; the maintainer, 6 Nov 2026: less air between close elements), was 0.15: the cross's own height in the old plate (its geometry unchanged); the
FLV_TUNE_F(kConsHKbm, 0.104f); //   keyboard form's grid (2 x 0.046 + 0.012) 0.104
FLV_TUNE_F(kConsGap, 0.008f);  //   0.008 H x k above the base panel
FLV_TUNE_F(kRingBus, 1.6f);    // the ring's bus rectangle: R x 1.6 (the arcs' numbers and chevrons; not in the spec)
FLV_TUNE_F(kTopFreeH, 0.30f);  // the bus's topFree: the strip between the nav and the card, 0.30 H tall
FLV_TUNE_F(kChatW, 0.30f);     // the bus's chatFree: 0.30 W from the margin, the nav + 0.02 H to the ship - 0.02 H
FLV_TUNE_F(kChatGap, 0.02f);   //   (the spec's comm feed: x <= 0.469 H, bottom 0.76 - equal only at 16:9, k 1)
} // namespace std_ov
constexpr float kConsCell = 0.046f, kConsCrossCell = 0.036f; // the consumables' cells, H x k
// How many overrides Standard carries (for `hud2 state`'s core line and the docs' list: hud2_presets.md 2.1).
constexpr int kStandardOverrides = 12; // card w, card h K&M, nav width, nav box, nav h, nav edge, list geometry, ship,
                                       // loadout w, the stacked cross (decision 3), ring bus, the bus's free areas

// ---- the threat / contact list's rows by its free room (unit S5, 3 Dec 2026; the maintainer, 2 Dec 2026: "The HUD must
// also be considerate of its other elements at all times"): the rows that fit between the list's header (its top) and what
// stands under the card's column - the loadout's base panel, the consumables' cross where it reaches under the column -
// with kListAir of air and room for the "n-m OF total" line where it shows, never fewer than kListRowsMin (a screen too
// short for them keeps them: the crossing the screen-space check lists) nor more than kListRowsMax. ONE rule, read in
// three places from the same named room: hud2_data.cpp's listMax (the rows FillList fills, from the last frame's layout:
// asked for kListRowsMax with the line, the expression it had, so play's count is unchanged), ComputeWith's cap on the
// rows laid out (PlaceListRows) and DrawList's on the rows drawn (hud2_click_draw.cpp RowsShown), this frame's places: a
// model holding more rows than the room (a debug fill, a frame whose scale or loadout changed since the last 10 Hz fill)
// drew its last rows under the loadout's cross and ship line, text on text (the bench's kbm_combat_scale130+full, 1280x800).
constexpr int kListRowsMin = 3, kListRowsMax = 10;
constexpr float kListAir = 0.02f; // x H: the air between the list's last line and the loadout or its cross
struct ListRoom                   // what the rule reads, by name (ListRoomOf: from a layout; hud2_impl.h: from a Layout)
{
    float top = 0;              // the list's top (Out::thrY0): its header starts here
    float colX0 = 0, colX1 = 0; // the card's column, the list's width
    Rect loadout;               // the loadout's base panel
    Rect cross;                 // the consumables' cross stacked on its right end (decision 3; none: empty)
    float H = 0, k = 0;         // the screen's height and the scale (0: no layout yet)
};
// The rows of `rows` shown: all of them where they fit, with the "n-m OF total" line's room only when `more` (the list
// holds rows past them); else as many as fit with that line, which a cut list shows. (S5 r3, 5 Dec 2026: the line's room
// counted though no line shows cut the alertlist scene's 7 of 7 rows to 6 at 1280x800 - its 7th row cleared the cross by
// 44 px, the air 16.)
inline int ListRowsFit(const ListRoom& r, int rows, bool more)
{
    rows = std::clamp(rows, 0, kListRowsMax);
    if (!(r.H > 0 && r.k > 0)) // (no layout yet: nothing to fit against)
        return rows;
    const bool crossUnder = r.cross.y1 > r.cross.y0 && r.cross.x0 < r.colX1 && r.cross.x1 > r.colX0;
    const float floorY = crossUnder ? std::min(r.loadout.y0, r.cross.y0) : r.loadout.y0;
    const float room =
        floorY - kListAir * r.H - (r.top + (std_ov::kListHead + std_ov::kListGap1 + std_ov::kListGap2) * r.H * r.k);
    auto fit = [&](bool line)
    {
        const float rowsRoom = room - (line ? std_ov::kListMore * r.H * r.k : 0.0f);
        return std::clamp(static_cast<int>(rowsRoom / (std_ov::kListRow * r.H * r.k)), kListRowsMin, kListRowsMax);
    };
    return rows <= fit(more) ? rows : fit(true);
}
inline ListRoom ListRoomOf(const Out& L)
{
    ListRoom r;
    r.top = L.thrY0, r.colX0 = L.card.x0, r.colX1 = L.card.x1, r.loadout = L.loadout, r.cross = L.cons, r.H = L.H, r.k = L.k;
    return r;
}
// The list's bottom (thrY1) for `rows` rows (the pad's and the keyboard's list block; the header alone for the keyboard's
// empty list) and its "n-m OF total" line, placed after the panels: the rows capped at ListRowsFit (a capped list shows
// its line and keeps its room). An empty contact list's NONE line is not in this area: counting it (S5 w1, 3 Dec 2026) moved the
// list's bottom on every frame with the contact mode on and no rows - the keyboard's header-only list, the pad's
// threat rows with the mode left on, shown or faded - 372 of ud_run1's states, its pixels unchanged (S5 w3).
inline void PlaceListRows(const Frame& f, Out& L)
{
    const float H = L.H, k = L.k;
    const int rows = ListRowsFit(ListRoomOf(L), f.listRows, f.listMore);
    const bool more = f.listMore || rows < f.listRows;
    L.thrY1 = L.thrY0 + std_ov::kListHead * H * k + std_ov::kListGap1 * H * k +
              (std_ov::kListGap2 + std_ov::kListRow * rows) * H * k + (more ? std_ov::kListMore * H * k : 0.0f);
    if (f.kbm && rows == 0)
        L.thrY1 = L.thrY0 + std_ov::kListHeadOnly * H * k; // the header alone
}

// ---- the lower centre clear (decision 4: "the very centre bottom clear for aesthetic purposes";
// then, 31 Oct 2026: "The CRUISE ON text still hides the ship. We should really make sure the lower center of the
// screen is devoid of HUD elements (unless they're diegetic ...)"): nothing HUD 2 draws in x 0.40-0.60 W (the ship
// keep-out's columns, hud2_presets.md 1.2, ui_meta.h kKeepX0W / kKeepX1W) from the ring's lowest drawn edge + the
// centre stack's 0.01 H (Out::clearY0) to the screen's bottom - 0.85 H until 31 Oct 2026. The context lanes stop at its columns
// at every height (promptfit.h ContextLanes / LanesAbove); the lint's zone "bottom" FAILs anything drawn inside it
// (hud2_lint.h ZonesOf), the transient overlays (the hit flash, the missile chevrons) apart.
constexpr float kAlertClear = 0.01f; // an alert card from what it stands beside: the lint's gap, and room for its bloom
constexpr float kCardGrow = 0.08f; // what the card and its list may add to the spec's width: the filter words ran off the screen at 1280x800
constexpr float kLoadTopH = 0.8005f; // ... and never over S1's bottom edge, the lint's zone
constexpr float kLoadGrowH = 0.03f; // and to its height: three keyed rows at the text floor need it (hud2_parts.cpp DrawLoadout)
constexpr float kLoadGrow = 0.08f; // what a long loadout may add to the spec's width (ContentGrow); the bottom band stays clear
constexpr float kBottomBandX0W = hp::kKeepX0W, kBottomBandX1W = hp::kKeepX1W;
// The ring's geometry the zone's top follows (fractions of H x k; hud2_parts.cpp DrawRing / DrawSplitArcs draw with them):
constexpr float kRingArcW = 0.0065f;  // the arcs' width (the ring's; Focus's split arcs and bottom arc alike)
constexpr float kAlertStackH = 0.094f; // the two-line alert card beside the ring (GitHub issue 21)
constexpr float kAlertSideR = 0.205f;  // its inner edge from the ring's centre: outside the missile chevrons (they end at 0.20)
constexpr float kAlertStackGap = 0.008f; // between two stacked cards
constexpr float kAlertDlgGap = 0.012f;   // a side's top card under the subtitles' dialogue (fractions of H)
// The bottom of the reticle, form C (the HUD 2 inputs record 7b, private): the throttle inside the ring, centred, filling from the middle out; the meter on the ring; the speed
// under it. Fractions of H x k about the ring's radius.
constexpr float kThrottleDR = -0.020f; // the throttle arc's radius against the ring's
constexpr float kThrottleW = 0.75f;    //   and its width, of the arcs'
constexpr float kThrottleA0 = 78, kThrottleA1 = 102; // its span in degrees, 6 blocks
constexpr int kThrottleBlocks = 6;
constexpr float kSpeedDR = 0.0300f, kSpeedSize = 0.030f; // the speed: its centre beyond the ring, its size
constexpr float kCruiseDY = 0.0515f;    // the cruise readout's line, from the centre: 0.01 H clear of the throttle arc's inner edge
constexpr float kDriveDR = 0.022f;     // KILL, BOOST and REV keep the place they had beside the old arc: right of the speed
// The ring's lowest drawn edge below the centre (pixels): Standard's family the speed's lower edge; Focus's split arcs (corners 1) the arcs' circle - its
// bottom arc on it since 31 Oct 2026 (it sat 0.012 inside, over the band).
inline float RingBottom(bool splitArcs, float R, float H, float k)
{
    return splitArcs ? R + 0.5f * kRingArcW * H * k : R + (kSpeedDR + 0.5f * kSpeedSize) * H * k;
}

// ---- Focus's literals: what hud2_presets.md 2.2 / UI_SPEC.json "focus" leave open (its `open` list: "the card / hints / fire strip
// exact anchors", "the hold strip's width", "combat bottom-left escort block: height / row count", the chip geometry "as
// Standard"). Each is the least-change choice - Standard's rule where it has one - and a decision for the maintainer
// (hud2_presets.md 2.2). Every number the spec gives comes from the data (FocusCorners, Reveal).
namespace focus_ns
{
constexpr float kNavMinW = 0.25f;     // the nav's text floor and its 0.42 H kept for the dialogue panel: Standard's rule
constexpr float kNavDialogue = 0.42f; //   (SUBS); the width cap itself is the spec's w_max 0.48 / 4:3 0.36
constexpr float kNarrow = 1.5f;       // W / H under which the nav takes its "4:3" width (4:3, 5:4; 16:10 keeps 0.48)
constexpr float kNavPadX = 0.02f;     // the nav's box about its soft scrim (DrawNav's, unchanged): Standard's
constexpr float kNavPadY = 0.01f;
constexpr float kNavEdge = 0.01f;     // the nav's right / bottom edge: its drawn text + 0.01 H (Standard's right edge rule)
constexpr float kCardFooterKbm = 0.040f; // the K&M card's click row (CLEAR / NEXT ENEMY, DrawCardIcons compact) under its
                                         //   rows: 0.034 until the maintainer's B4-B7 - the faction line ran over
                                         //   its keycaps; 0.040 with tight keycaps keeps the lint's 0.01 H under the faction
constexpr float kCardLaneRow = 0.012f;   // the pad card's extra height (both forms): its row 3 with the target lane's glyph
                                         //   at 0.089 keeps 0.01 H under row 2's texts (B4-B7; hud2_parts.cpp
                                         //   DrawTargetCompact): calm 0.095 -> 0.107, the fight form 0.167 -> 0.179
constexpr float kRowSep = 0.008f;     // the threat rows' separator inside the card: the fight form's 0.072 H = 0.008 + 2 x
                                      //   0.032 rows (0.024 text + 0.008, hud2_presets.md 1.1 Text)
constexpr float kShipW = 0.32f;       // the bottom-left free text's width (the escort rows)
constexpr float kShipH = 0.12f;       //   and height: 3 escort rows at 0.042 (the spec's row_h), the last on the spec's
                                      //   hold line 0.93 (0.17 with the hold strip under them, gone with the maintainer's B9)
constexpr float kRingBus = 1.6f;      // the ring's bus rectangle R x 1.6 (Standard's; holds the band at +0.14 + 0.015)
constexpr float kTopFreeH = 0.30f;    // topFree's bottom = the clear field's top edge (2.2 Zones: "y from topFree"): 0.30 H
                                      //   as Standard's, so the subtitles' dialogue panel keeps its place
constexpr float kChatGap = 0.02f;     // chatFree between the nav and the bottom-left block (Standard's gaps); its right edge
                                      //   is the spec's 0.30 W
constexpr float kStripW = 0.22f;      // the fire strip's base: the weapons only since the maintainer's decision 3 -
                                      //   the spec's 0.36 / K&M 0.40 held the cross; the names keep their ~0.10 H
constexpr float kConsW = 0.16f;       // the cross stacked on its right end: 3 cells of 0.044 + 0.014 margins (as it was)
constexpr float kConsWKbm = 0.134f;   //   the keyboard form's grid: 0.134 H x k + its two key columns (Measures::slotKeyW)
constexpr float kConsGap = 0.012f;    //   0.012 H x k above the strip; its height the strip's (data: 0.14), the keyboard
constexpr float kConsHKbm = 0.11f;    //   form's grid (2 x 0.042 + 0.008) 0.11 - K&M combat stays under its 10 % cap
} // namespace focus_ns

// The scale k (hud_scale x text_size x the aspect factor, capped to what fits): promptfit::Hud2Scale, the formula the
// HUD has used (its aspect factor = the spec's 1.8: 16:9 and wider 1, 16:10 0.9, 4:3 / 5:4 0.8 - the
// test checks it against hp::kAspectK*). The impure half measures its texts with this k before calling Compute.
inline float Scale(const Frame& f) { return promptfit::Hud2ScaleOn(f.W, f.H, f.hudScale, f.textSize, f.kbm, f.baseK); }

// The boxed-budget cap for the frame's case (hud2_presets.md 2.1 Budgets: calm no target / target, combat steady = target on
// screen / peak = off screen + an alert): the exact cap, else the largest the preset names for the context on the device
// (the lint's LimitsOf rule), K&M falling back to the pad's, else the shared default (Standard's calm names none).
inline float CapOf(const hp::Preset& p, bool combat, bool kbm, bool target, bool peak)
{
    const char* ctx = combat ? "combat" : "calm";
    const char* when = combat ? (peak ? "peak" : "steady") : (target ? "target" : "no_target");
    for (int pass = kbm ? 0 : 1; pass < 2; ++pass)
    {
        const char* dev = pass == 0 ? "kbm" : "pad";
        float best = -1;
        for (int i = 0; i < p.budgetCount; ++i)
            if (strcmp(p.budgets[i].context, ctx) == 0 && strcmp(p.budgets[i].device, dev) == 0)
            {
                if (strcmp(p.budgets[i].when, when) == 0)
                    return p.budgets[i].cap;
                best = std::max(best, p.budgets[i].cap);
            }
        if (best > 0)
            return best;
    }
    return hp::kBudgetDefault;
}

// The plates' boxed area (fractions of the screen) of the elements not in `off`. The plates do not overlap by
// construction (the corners, the line under the ship, the alert placed clear of them), so the sum is the union.
inline float Boxed(const Frame& f, const Out& o, u32 off)
{
    if (o.W <= 0 || o.H <= 0)
        return 0;
    float a = 0;
    if (f.target && !(off & Bit(Card)))
        a += o.card.Area();
    if (f.list && !(off & Bit(List)) && !o.listInCard) // (rows inside the card's plate are its area already)
        a += Rect{o.card.x0, o.thrY0, o.card.x1, o.thrY1}.Area();
    if (!(off & Bit(Ship)) && !(o.unplated & Bit(Ship)))
        a += o.ship.Area();
    if (!(off & Bit(Loadout)) && !(o.unplated & Bit(Loadout)))
        a += o.loadout.Area() + (o.consCells > 0 ? o.consCells : o.cons.Area()); // (the base panel and the cross stacked on it)
    if (o.nCtx && !(off & Bit(Context))) // the pills' plates: their content + 0.012 H x k, +- 0.026 H x k about their
        for (int i = 0; i < o.nCtx && i < 3; ++i) // lines (hud2_parts.cpp DrawContext)
            a += Rect{o.ctxX[i] - 0.012f * o.H * o.k, o.ctxPY[i] - 0.026f * o.H * o.k,
                      o.ctxX[i] + o.ctxW[i] + 0.012f * o.H * o.k, o.ctxPY[i] + 0.026f * o.H * o.k}
                     .Area();
    if (f.alert && !(off & Bit(Alert)))
        a += Rect{o.alertX0, o.alertY, o.alertX1, o.alertY1}.Area();
    return a / (o.W * o.H);
}

// The preset's budget rule: while the boxed area is over the cap, the next present element in the rule's drop order is
// suppressed (never one the context already suppressed; nothing when the rule is off).
inline u32 BudgetSuppress(const Rules& r, const Frame& f, const Out& o, u32 already, float cap)
{
    u32 off = 0;
    if (!r.budgetSuppress || cap <= 0)
        return 0;
    for (int i = 0; i < r.dropCount && Boxed(f, o, already | off) > cap; ++i)
    {
        const int e = r.drop[i];
        if (e < 0 || e >= kElemCount || (already & Bit(e)))
            continue;
        off |= Bit(e);
    }
    return off;
}

// ---- Focus's corners (hud2_presets.md 2.2 "glass and edges"; UI_SPEC.json "focus"): every number the spec gives from the data,
// the rest focus_ns. Top-left the lean nav (headline + timer, the chip lines in a maneuver); top-right the compact card
// 0.34 wide - calm 0.095 (its off-screen form; the pad + 0.012 for its lane row) easing to the combat form 0.167 (+ 0.012)
// with the pad's 2 threat rows inside it (K&M: the card + its click row, the contact list block under it as
// Standard's); bottom-left free text (the escort rows, the last on 0.93); bottom-right the fire strip 0.36 x 0.14 (K&M
// 0.40); the band at the centre + 0.14.
inline void FocusCorners(const Frame& f, const hp::Preset& p, const Rules& rules, Out& L)
{
    const float W = f.W, H = f.H, k = L.k;
    const float myBottom = deckmode::FlightTopBottomOf(f.deck, hp::kMarginBottom) * H;
    const bool off = f.targetOff || rules.cardOffForm;
    // the card: the calm compact form .. the fight form, eased by the caller (Reveal: the form's ease and its 6 s linger)
    const float cw = hp::Num(p, "calm", "card", "w", 0.34f);
    // (the pad's forms carry the lane row's 0.012: focus_ns::kCardLaneRow; the keyboard form its click row instead)
    const float lane = f.kbm ? 0.0f : focus_ns::kCardLaneRow;
    const float hCalm = hp::Num(p, "calm", "card", off ? "h_off_screen" : "h_on_screen", off ? 0.095f : 0.065f) + lane;
    const float hFight = hp::Num(p, "combat", "card", off ? "h_off_screen" : "h_on_screen", off ? 0.167f : 0.127f) + lane;
    L.form = f.kbm ? 0.0f : (f.form >= 0 ? Clampf(f.form, 0.0f, 1.0f) : (f.combat ? 1.0f : 0.0f));
    const float cardH = f.kbm ? hCalm + focus_ns::kCardFooterKbm : hCalm + (hFight - hCalm) * L.form;
    L.card.x1 = W - L.mx, L.card.x0 = L.card.x1 - cw * H * k, L.card.y0 = L.my, L.card.y1 = L.my + cardH * H * k;
    // the threat rows: the pad's inside the card below its calm form; the keyboard form's contact list block under the
    // card as Standard's (its header is the click-pinned list's toggle, hud2_presets.md 1.7)
    if (!f.kbm && rules.listInCard)
    {
        L.listInCard = true;
        L.thrY0 = std::min(L.card.y1, L.my + hCalm * H * k), L.thrY1 = L.card.y1;
    }
    else
        L.thrY0 = f.target ? L.card.y1 : L.card.y0 - std_ov::kListLift * H * k; // (its rows: PlaceListRows, after the strip)
    // the nav: the spec's width cap (4:3 narrower), Standard's floor and dialogue room; as tall as its drawn lines
    const float wMax = W / H < focus_ns::kNarrow ? hp::Num(p, "calm", "nav", "w_max_4_3", 0.36f)
                                                 : hp::Num(p, "calm", "nav", "w_max", 0.48f);
    L.navMaxX = std::max(L.mx + focus_ns::kNavMinW * H * k,
                         std::min(L.mx + wMax * H * k, L.card.x0 - focus_ns::kNavDialogue * H));
    L.nav.x0 = L.mx - focus_ns::kNavPadX * H, L.nav.y0 = L.my - focus_ns::kNavPadY * H;
    L.nav.y1 = std::max(L.my + hp::Num(p, "calm", "nav", "h", 0.08f) * H * k,
                        f.navBottom > 0 ? f.navBottom + focus_ns::kNavEdge * H : 0.0f);
    L.nav.x1 = f.navRight > 0 ? std::min(f.navRight + focus_ns::kNavEdge * H, L.navMaxX) : L.navMaxX;
    // the bottom-left free text and its hold strip's line (the spec's y 0.93: 0.02 H above the bottom margin, scaled)
    L.ship.x0 = L.mx, L.ship.x1 = L.mx + focus_ns::kShipW * H * k, L.ship.y1 = H - myBottom,
    L.ship.y0 = L.ship.y1 - focus_ns::kShipH * H * k;
    L.holdY = L.ship.y1 - (1.0f - hp::kMarginBottom - hp::Num(p, "calm", "hold", "y", 0.93f)) * H * k;
    // the escort rows as drawn (hud2_parts.cpp DrawShipStrip: three at the spec's row_h up from the hold line, their text
    // 0.026 H x k): the first row's top stood 0.017 H above kShipH's block, and the flight notice placed above that block
    // touched it in a fight (0.4.6's final check, 1280x800)
    L.shipTop = L.holdY - 2 * hp::Num(p, "combat", "ship", "row_h", 0.042f) * H * k - 0.013f * H * k;
    // the fire strip: its base the weapons only, the cross stacked on its right end (
    // the spec's w / w_kbm 0.36 / 0.40 held the cross inside: focus_ns::kStripW), the cross as tall as the strip
    const float loH = hp::Num(p, "combat", "loadout", "h", 0.14f);
    L.loadout.x1 = W - L.mx, L.loadout.x0 = L.loadout.x1 - focus_ns::kStripW * H * k, L.loadout.y1 = H - myBottom,
    L.loadout.y0 = L.loadout.y1 - loH * H * k;
    const float consW = f.kbm ? focus_ns::kConsWKbm * H * k + 2 * (f.m.slotKeyW > 0 ? f.m.slotKeyW : std_ov::kConsKeyW * H * k)
                              : focus_ns::kConsW * H * k;
    L.cons.x1 = L.loadout.x1, L.cons.x0 = L.cons.x1 - consW, L.cons.y1 = L.loadout.y0 - focus_ns::kConsGap * H * k,
    L.cons.y0 = L.cons.y1 - (f.kbm ? focus_ns::kConsHKbm : loH) * H * k;
    if (!L.listInCard)
        PlaceListRows(f, L); // (the list block under the card: its rows by the room above the strip and its cross)
    // the under-arc band
    L.bandY = L.cy + hp::Num(p, "reticle", "reticle", "band_dy", 0.14f) * H * k;
    L.unplated = rules.unplated;
}

// ---- the reserved areas filled as the layout is placed (Reserved, above). The corners and the subtitles' panel first,
// as the placers read them before: the card while a target shows, the list while it shows, the panels always (a held or
// suppressed one is marked quiet at the end: ReserveQuiet).
inline void ReserveCorners(const Frame& f, Out& L)
{
    Reserved& r = L.res;
    r = Reserved();
    r.at[ANav] = L.nav;
    if (f.target)
        r.at[ACard] = L.card;
    if (f.list)
        r.at[AList] = {L.card.x0, L.thrY0, L.card.x1, L.thrY1};
    r.at[AShip] = L.ship, r.at[ALoadout] = L.loadout, r.at[ACons] = L.cons;
    if (L.shipTop > 0) // (Focus: the area holds the escort rows whole)
        r.at[AShip].y0 = std::min(r.at[AShip].y0, L.shipTop);
    if (f.dlg.fresh && f.dlg.x1 > f.dlg.x0)
        r.at[ADialogue] = {f.dlg.x0 * f.W, f.dlg.y0 * f.H, f.dlg.x1 * f.W, f.dlg.y1 * f.H};
    if (f.dlg.cx1 > f.dlg.cx0 && f.dlg.cy1 > f.dlg.cy0)
        r.at[AChat] = {f.dlg.cx0 * f.W, f.dlg.cy0 * f.H, f.dlg.cx1 * f.W, f.dlg.cy1 * f.H};
    if (f.box.x1 > f.box.x0 && f.box.y1 > f.box.y0)
        r.at[ABox] = f.box;
}
// The context prompts' plates (DrawContext: the content +- 0.012 H x k, +- 0.026 H x k about the line; a wrapped label's
// plate ctxTall taller; a HOLD word over it rises above) and the alert cards, once both are placed.
inline void ReservePromptsAndAlerts(const Frame& f, float ctxWord, Out& L)
{
    Reserved& r = L.res;
    const float H = L.H, k = L.k, pad = 0.012f * H * k, half = 0.026f * H * k;
    for (int i = 0; i < 3; ++i)
    {
        r.at[ACtx0 + i] = Rect();
        if (i >= L.nCtx)
            continue;
        const float tall = L.ctxWrap[i] ? L.ctxTall : 0.0f;
        const float top = promptfit::Raised(L.ctxPlan.at[i]) ? L.ctxPY[i] - half - tall - 0.001f * H - ctxWord
                                                              : L.ctxPY[i] - half - tall;
        r.at[ACtx0 + i] = {L.ctxX[i] - pad, top, L.ctxX[i] + L.ctxW[i] + pad, L.ctxPY[i] + half};
    }
    r.at[AAlert] = f.alert && L.alertX1 > L.alertX0 ? Rect{L.alertX0, L.alertY, L.alertX1, L.alertY1} : Rect();
    for (int i = 0; i < 2; ++i)
        r.at[AHeld0 + i] = f.m.heldW[i] > 0 && L.heldShow[i]
                               ? Rect{L.heldX[i], L.heldY[i], L.heldX[i] + f.m.heldW[i], L.heldY[i] + kAlertStackH * H * k}
                               : Rect();
}
// The areas of the parts that do not draw this frame (`off`: the elements held back or suppressed): quiet.
inline void ReserveQuiet(u32 off, Out& L)
{
    u32 q = 0;
    const struct
    {
        int elem;
        u32 areas;
    } kMap[] = {{Nav, 1u << ANav},         {Card, 1u << ACard},     {List, 1u << AList},
                {Ship, 1u << AShip},       {Loadout, (1u << ALoadout) | (1u << ACons)},
                {Context, kAreasContext},  {Alert, kAreasAlerts}};
    for (const auto& e : kMap)
        if (off & Bit(e.elem))
            q |= e.areas;
    L.res.quiet = q;
}

// The context lanes against what stands (issue 78): a bottom panel that a lane's rows meet moves the lane's anchored end
// past it with the lanes' clearance (they hug the panels: ContextLanes' 0.012 gap + 0.012 pad) - the lanes above the
// panels (LanesAbove) ran from the screen's margin across the consumables' cross; the subtitles' panel, their comm
// feed's cards or a box over the flight (kAreasCloseRows: they keep their place) over a row close that row and the rows
// above it in its lane, whose prompts take the other lane (the rule
// the left lane's upper row had: TURRET touched the panel at 1280x800; the feed's card covered TRACTOR ALL at 1280x800,
// 0.4.6). Beside the panels (ContextLanes) no panel meets a lane, so only the subtitles' rule acts there, as before.
// `platePad`: what keeps its place is met with the plates' reach too, the 0.012 H x k pad past the lane's content range
// and a wrapped label's rise (ReservePromptsAndAlerts) - PlaceContextLanes' second try where a plate placed without them
// met what keeps its place (audit 263_: the comm feed's card ending in that pad stood under the left lane's upper prompt's
// plate, 1920x1200, k 1.17).
// `reach`: the subtitles' panel is met from the row's published top down (DialogueReach: Out::ctxTop's 0.03 H, or the
// plate's top where it stands higher), not from the air above it - PlaceContextLanesFit's try where it keeps the prompts
// and their words and no plate meets what keeps its place. At the bottom (space_position 0) the panel stands on the
// published top, its rectangle (the blocks and their 0.01 H pad: subtitles display.cpp Hud2Publish) 0.002 H above it,
// inside the air whenever k > 1. Met from the air, the row it stood on closed, its prompt left, the top rose, the panel
// followed, the row opened and the prompt came back: 8-10 px hops about once a second in a fight at 1920x1200 and
// 1600x1200, pad (audit 263_ VERIFY). It only ever leaves a row open that the air closed.
inline float DialogueReach(float H, float k) { return std::max(0.03f * H, 0.026f * H * k); }
inline void FitLanes(promptfit::LaneGeom& g, const Reserved& res, float H, float k, bool platePad = false,
                     bool reach = false)
{
    const float half = 0.026f * H * k + 0.006f * H; // a row's plate and its air
    const float pad = platePad ? 0.012f * H * k : 0.0f;
    const float rise = platePad ? g.tall : 0.0f; // (a wrapped label's plate rises by it, and the row above it with it)
    const float clear = 0.012f * H * k + 0.012f * H * k;
    const float dHalf = reach ? std::min(half, DialogueReach(H, k)) : half; // (the subtitles' panel's)
    for (int row = 0; row < g.rows; ++row)
    {
        const float y = g.y0 - row * g.pitch, y0 = y - half - rise * static_cast<float>(row + 1), y1 = y + half;
        const float dy0 = y - dHalf - rise * static_cast<float>(row + 1);
        for (int a = 0; a < kAreaCount; ++a)
        {
            if (!res.Placed(a) || !((kAreasBottom | kAreasCloseRows) & (1u << a)))
                continue;
            const Rect& p = res.at[a];
            if (p.y0 >= y1 || p.y1 <= (a == ADialogue ? dy0 : y0))
                continue;
            const bool keeps = (kAreasCloseRows & (1u << a)) != 0;
            const float m = keeps ? pad : 0.0f; // (a panel moves the lane's end by `clear`, which holds the pad already)
            const bool left = p.x0 < g.lx1 + m && p.x1 > g.lx0 - m, right = p.x0 < g.rx1 + m && p.x1 > g.rx0 - m;
            if (keeps)
            {
                if (left)
                    g.leftRows = std::min(g.leftRows, row);
                if (right)
                    g.rightRows = std::min(g.rightRows, row);
            }
            else
            {
                if (left)
                    g.lx0 = std::max(g.lx0, p.x1 + clear);
                if (right)
                    g.rx1 = std::min(g.rx1, p.x0 - clear);
            }
        }
    }
}
// The lanes above the panels lifted over the subtitles' panel where it stands across their baseline row (as FitLanes meets
// it), so that FitLanes leaves that row open; false: it does not stand there. For a prompt that found no place (audit
// 263_): at 4:3 / 5:4 the right lane beside the panels is narrower than DOCK, and the subtitles' panel (space_position 0)
// stands just above the prompts that show (subtitles display.cpp: its bottom at HUD 2's context top), over the upper rows
// beside the panels and over the lanes above them: DOCK, coming after the panel, had no row for as long as it stood. Lifted
// over it, the context's top rises and the panel moves above it. Only that panel: the comm feed's cards and a box keep
// their place for the prompts, and nothing climbs above the feed (the notice's rule, the maintainer 13 Nov 2026).
inline bool LiftLanes(promptfit::LaneGeom& g, const Reserved& res, float H, float k, bool reach = false)
{
    const float half = 0.026f * H * k + 0.006f * H; // (FitLanes': a row's plate and its air)
    if (!res.Placed(ADialogue))
        return false;
    const Rect& p = res.at[ADialogue];
    if (p.y0 >= g.y0 + half || p.y1 <= g.y0 - (reach ? std::min(half, DialogueReach(H, k)) : half) ||
        !((p.x0 < g.lx1 && p.x1 > g.lx0) || (p.x0 < g.rx1 && p.x1 > g.rx0)))
        return false;
    g.y0 = p.y0 - half - 0.5f; // (half a pixel of air: FitLanes' test is the same sum)
    return true;
}

// ---- the context prompts (decision 4): "tight to the bottom-left and
// bottom-right, the very centre bottom clear for aesthetic purposes" - two lanes beside the bottom panels
// (promptfit.h ContextLanes), never in the bottom-centre band (kBottomBandX0W .. X1W): a prompt's lane is the caller's
// (Measures::side - hud2.cpp CtxSide: the corners' jobs), its row the first it fits in (the baseline, then above it), a
// prompt too wide for an empty row squeezed to it (its label scrolls: TextMarquee) down to its glyph + two floor-sized
// ems of label, a lane without room hands its prompts to the other; the HOLD words by the cascade (PlaceLanesHold). Where
// no lane has room even for the first prompt (4:3 / 5:4 with hud_scale x text_size over ~1.08: the bottom panels reach
// the band) the same two lanes above the panels (promptfit.h LanesAbove, hud2_flight.md 6.2 - the old centred line there crossed the
// lower centre; across S1's bottom edge, as it did).
// n = the prompts to place (after a preset's pill cap); how: CtxTry.
struct CtxTry
{
    bool platePad = false; // FitLanes' plates' pad (PlaceContextLanesFit)
    bool lowRows = false;  // only the lanes' baseline rows beside the panels and in the corner (PlaceContextLanesBest)
    bool lift = true;      // the rows above the panels may lift over the subtitles' panel (LiftLanes); false with the
                           // others false: main's placement before audit 263_, the alert's last resort in ComputeWith
    bool reach = false;    // the subtitles' panel met from the rows' published top (FitLanes; PlaceContextLanesFit)
};
inline void PlaceContextLanesIn(const Frame& f, int n, float lineY, Out& L, const CtxTry& how)
{
    const bool platePad = how.platePad, lowRows = how.lowRows, lift = how.lift, reach = how.reach;
    const float W = L.W, H = L.H, k = L.k;
    L.nCtx = 0, L.ctxY = lineY * H, L.ctxPlan = promptfit::HoldPlan(), L.ctxFallback = false, L.ctxX0 = L.ctxX1 = 0;
    for (int i = 0; i < 3; ++i)
        L.ctxW[i] = L.ctxX[i] = L.ctxPY[i] = 0, L.ctxSide[i] = 0, L.ctxWrap[i] = false;
    promptfit::LaneGeom g =
        promptfit::ContextLanes(W, H, k, L.ship.x1, L.loadout.x0, lineY, kBottomBandX0W, kBottomBandX1W);
    FitLanes(g, L.res, H, k, platePad, reach); // (the subtitles' panel over a row: its prompts take the other lane)
    if (lowRows)
        g.leftRows = std::min(g.leftRows, 1), g.rightRows = std::min(g.rightRows, 1);
    L.ctxTall = g.tall;
    const float floorPx = textfit::MinSizeAt(H, f.floorH); // (the labels' floor)
    // the narrowest a prompt is squeezed to: its label whole on two lines at the floor (0.2.1, the maintainer: prompts never
    // marquee - promptfit FitLabel); unmeasured, the old two floor-sized ems
    float minW[3] = {};
    for (int i = 0; i < 3; ++i)
        minW[i] = f.m.base[i] - f.m.label[i] +
                  std::min(f.m.label[i], f.m.labelMin[i] > 0 ? f.m.labelMin[i] : 2.0f * floorPx);
    promptfit::LanesPlaced c;
    promptfit::HoldPlan plan;
    float w[3] = {};
    // what keeps its place over the lanes (the subtitles' panel, their comm feed, a box): a raised HOLD word keeps off it too
    float keep[4 * kAreaCount];
    int nKeep = 0;
    for (int a = 0; a < kAreaCount; ++a)
        if (L.res.Placed(a) && (kAreasCloseRows & (1u << a)))
        {
            const Rect& r = L.res.at[a];
            keep[4 * nKeep] = r.x0, keep[4 * nKeep + 1] = r.y0, keep[4 * nKeep + 2] = r.x1, keep[4 * nKeep + 3] = r.y1, ++nKeep;
        }
    auto place = [&](const promptfit::LaneGeom& lanes)
    {
        plan = promptfit::HoldPlan();
        if (f.m.ctxMeasured)
        {
            const promptfit::LanesHold h = promptfit::PlaceLanesHold(f.m.base, minW, f.m.glyph, f.m.label, f.m.hold,
                                                                     f.m.side, n, f.m.dims, f.m.ctxGap, lanes, H, k,
                                                                     f.m.ctxWord, keep, nKeep);
            c = h.c, plan = h.plan;
            for (int i = 0; i < 3; ++i)
                w[i] = h.w[i];
        }
        else // typing: the line measures 0 (DrawContext draws nothing; nothing moves)
            c = promptfit::PlaceLanes(nullptr, nullptr, f.m.side, n, f.m.ctxGap, lanes, H, k);
    };
    // whether every plate of a placement's prompts from `from` (a wrapped label and a raised word with it) stays clear of
    // the areas placed in `mask` and on the screen
    auto platesClear = [&](const promptfit::LanesPlaced& cc, const float* cw, const promptfit::HoldPlan& cp, int from, u32 mask)
    {
        const float pad = 0.012f * H * k, half = 0.026f * H * k;
        for (int i = from; i < cc.n && i < 3; ++i)
        {
            const float tall = cc.wrap[i] ? g.tall : 0.0f;
            const float top = promptfit::Raised(cp.at[i]) ? cc.y[i] - half - tall - 0.001f * H - f.m.ctxWord
                                                          : cc.y[i] - half - tall;
            if (top < 0 || !L.res.Free({cc.x[i] - pad, top, cc.x[i] + cw[i] + pad, cc.y[i] + half}, mask))
                return false;
        }
        return true;
    };
    place(g);
    // The room below the comm feed (decision 75, 13 Nov 2026, the maintainer on the frames of the rows above the panels: "I see
    // some empty room below the side chat, why not make use of that?"): the prompts that found no place beside the panels
    // first take the bottom-left corner where the ship panel stands, while that panel does not show (Standard's calm
    // ship panel held back, Focus's escort rows held: Frame::held, and no longer fading: Frame::drawn) - the left lane's
    // rows carried to the side margin, ending f.m.ctxGap left of the left lane's start (as two prompts in a row), fitted
    // as the lanes are (the comm feed's cards, the subtitles' panel, a box close the rows they meet: FitLanes); a plate
    // that still meets anything that stands (a wrapped label or a raised word reaching up) ends the corner's prompts there.
    // The panel waking (a fight, a formation) closes the corner at once: its prompt moves to the next place. Before the
    // rows above the panels, both the fallback's (no prompt fitted beside the panels) and the prompt rule's (below).
    // Reading order (the maintainer, 13 Nov 2026, the lower band's sheet Q3 "swap them"): the corner is left of the left lane,
    // so when a prompt takes it the FIRST prompt takes it and the rest stand in the lanes beside the panels - left to right
    // = first to second. Only where that order keeps fewer prompts (the first too wide for the corner) does the corner
    // take the first prompt that found no place beside the panels, as before.
    if (c.n < n && f.m.ctxMeasured && (f.held & Bit(Ship)) && !(f.drawn & Bit(Ship)))
    {
        const float pad = 0.012f * H * k, half = 0.026f * H * k;
        Reserved open = L.res; // what stands, the held ship panel's area aside
        open.at[AShip] = Rect();
        promptfit::LaneGeom room = g; // the baseline, the pitch, a wrapped plate's growth: the lanes'
        room.lx0 = L.mx + pad, room.lx1 = g.lx0 - f.m.ctxGap;
        room.rx0 = room.rx1 = 0, room.rightRows = 0, room.leftRows = room.rows;
        FitLanes(room, open, H, k, platePad, reach);
        if (lowRows)
            room.leftRows = std::min(room.leftRows, 1);
        // `at` = the first prompt the corner tries (0: the corner takes only the first; the rest then try the lanes beside
        // the panels, still empty, before anything stacks over it); cc / cw / cp: the placement it adds to
        auto corner = [&](int at, promptfit::LanesPlaced& cc, float* cw, promptfit::HoldPlan& cp)
        {
            const promptfit::LanesHold h =
                promptfit::PlaceLanesHold(f.m.base + at, minW + at, f.m.glyph + at, f.m.label + at, f.m.hold + at,
                                          f.m.side + at, at == 0 ? 1 : n - at, f.m.dims, f.m.ctxGap, room, H, k, f.m.ctxWord);
            int kept = 0;
            for (int j = 0; j < h.c.n && at + j < 3; ++j, ++kept)
            {
                const float tall = h.c.wrap[j] ? room.tall : 0.0f;
                const float top = promptfit::Raised(h.plan.at[j]) ? h.c.y[j] - half - tall - 0.001f * H - f.m.ctxWord
                                                                   : h.c.y[j] - half - tall;
                if (!open.Free({h.c.x[j] - pad, top, h.c.x[j] + h.w[j] + pad, h.c.y[j] + half}, kAreasAll))
                    break;
                const int i = at + j;
                cc.x[i] = h.c.x[j], cc.y[i] = h.c.y[j], cc.w[i] = h.c.w[j], cc.asked[i] = h.c.asked[j], cc.side[i] = h.c.side[j];
                cc.row[i] = h.c.row[j], cc.moved[i] = h.c.moved[j], cc.wrap[i] = h.c.wrap[j], cw[i] = h.w[j], cp.at[i] = h.plan.at[j];
                const float x0 = h.c.x[j] - 0.015f * H * k, x1 = h.c.x[j] + h.c.w[j] + 0.015f * H * k; // (the line's margin)
                cc.x0 = i ? std::min(cc.x0, x0) : x0, cc.x1 = i ? std::max(cc.x1, x1) : x1;
            }
            cc.n = std::min(at + kept, 3);
            cc.none = cc.n == 0;
            if (at == 0 && kept > 0 && cc.n < n)
            {
                const int from = cc.n;
                const promptfit::LanesHold b =
                    promptfit::PlaceLanesHold(f.m.base + from, minW + from, f.m.glyph + from, f.m.label + from, f.m.hold + from,
                                              f.m.side + from, n - from, f.m.dims, f.m.ctxGap, g, H, k, f.m.ctxWord, keep, nKeep);
                for (int j = 0; j < b.c.n && from + j < 3; ++j)
                {
                    const int i = from + j;
                    cc.x[i] = b.c.x[j], cc.y[i] = b.c.y[j], cc.w[i] = b.c.w[j], cc.asked[i] = b.c.asked[j], cc.side[i] = b.c.side[j];
                    cc.row[i] = b.c.row[j], cc.moved[i] = b.c.moved[j], cc.wrap[i] = b.c.wrap[j], cw[i] = b.w[j], cp.at[i] = b.plan.at[j];
                }
                if (b.c.n > 0)
                    cc.x0 = std::min(cc.x0, b.c.x0), cc.x1 = std::max(cc.x1, b.c.x1), cc.n = std::min(from + b.c.n, 3);
            }
        };
        const int at = c.n; // the first prompt without a place beside the panels
        if (at == 0)
            corner(0, c, w, plan);
        else
        {
            // the first prompt in the corner, the rest beside the panels (Q3), against the old order: the first that keeps more
            promptfit::LanesPlaced first;
            promptfit::HoldPlan firstPlan = plan;
            float firstW[3] = {};
            corner(0, first, firstW, firstPlan);
            corner(at, c, w, plan);
            // (only when a prompt past those beside the panels found its place: else the first keeps its lane, as before)
            if (first.n > at && first.n >= c.n)
            {
                c = first, plan = firstPlan;
                for (int i = 0; i < 3; ++i)
                    w[i] = firstW[i];
            }
        }
    }
    // no prompt has a place beside the panels nor in the corner: the lanes above the panels (promptfit.h LanesAbove) -
    // the old centred line above the panels crossed the lower centre (hud2_flight.md 1.5) - fitted to what stands there (the
    // consumables' cross over the right lane's end, the subtitles' panel: FitLanes, issue 78); where even they have no
    // room, no prompt (never one in the lower centre). Where the subtitles' panel over them leaves a prompt no place
    // there, the same lanes lifted over it (LiftLanes) - taken only where they keep more prompts and each of their plates
    // stands clear of every area placed; else the placement stays as it was. (The same for the prompt rule's, below.)
    if (c.none)
    {
        L.ctxFallback = true;
        promptfit::LaneGeom up = promptfit::LanesAbove(W, H, k, L.mx, std::min(L.ship.y0, L.loadout.y0),
                                                       kBottomBandX0W, kBottomBandX1W);
        promptfit::LaneGeom lifted = up; // (before FitLanes closes its rows)
        FitLanes(up, L.res, H, k, platePad, reach);
        L.ctxY = up.y0;
        place(up);
        if (lift && c.n < n && f.m.ctxMeasured && LiftLanes(lifted, L.res, H, k, reach))
        {
            const promptfit::LanesPlaced was = c;
            const promptfit::HoldPlan wasPlan = plan;
            float wasW[3] = {w[0], w[1], w[2]};
            FitLanes(lifted, L.res, H, k, platePad, reach);
            place(lifted);
            if (c.n > was.n && platesClear(c, w, plan, 0, kAreasAll))
                L.ctxY = lifted.y0;
            else
            {
                c = was, plan = wasPlan;
                for (int i = 0; i < 3; ++i)
                    w[i] = wasW[i];
            }
        }
    }
    // The maintainer's prompt rule (decision 55, 13 Nov 2026: "Use free width, then try for a second row if that's possible,
    // rule 2 is an absolute last resort"; rule 2 = a prompt gives way; the pages' form of it: pages\promptlane.h): the
    // prompts that found no place beside the panels (both rows of both lanes) nor in the corner above take the lanes
    // above the panels - the fallback's rows, fitted the same way - above everything placed, in order; only one that
    // finds no place there either gives way. (Since F4 at 1280x800, keyboard and mouse, hud_scale 100: the loot state's
    // TRACTOR ALL had a 96 px lane beside the loadout and the left lane's upper row under the comm feed, and was dropped.)
    if (!c.none && !L.ctxFallback && c.n < n && f.m.ctxMeasured)
    {
        const int at = c.n; // the first prompt without a place
        const float half = 0.026f * H * k;
        float top = L.ctxY - half; // the top of what stands beside the panels (a wrapped plate and a raised word rise)
        for (int i = 0; i < at; ++i)
        {
            const float tall = c.wrap[i] ? g.tall : 0.0f;
            top = std::min(top, promptfit::Raised(plan.at[i]) ? c.y[i] - half - tall - 0.001f * H - f.m.ctxWord
                                                               : c.y[i] - half - tall);
        }
        promptfit::LaneGeom up = promptfit::LanesAbove(W, H, k, L.mx, std::min(L.ship.y0, L.loadout.y0),
                                                       kBottomBandX0W, kBottomBandX1W);
        up.y0 = std::min(up.y0, top - 0.008f * H * k - half); // (the rows' air: the lanes' pitch 0.06 less the plate's 0.052)
        promptfit::LaneGeom lifted = up; // (before FitLanes closes its rows)
        FitLanes(up, L.res, H, k, platePad, reach);
        auto placeUp = [&](const promptfit::LaneGeom& lanes)
        {
            return promptfit::PlaceLanesHold(f.m.base + at, minW + at, f.m.glyph + at, f.m.label + at, f.m.hold + at,
                                             f.m.side + at, n - at, f.m.dims, f.m.ctxGap, lanes, H, k, f.m.ctxWord, keep, nKeep);
        };
        promptfit::LanesHold h = placeUp(up);
        if (lift && h.c.n < n - at && LiftLanes(lifted, L.res, H, k, reach)) // (the lift: above the fallback's)
        {
            FitLanes(lifted, L.res, H, k, platePad, reach);
            const promptfit::LanesHold hl = placeUp(lifted);
            if (hl.c.n > h.c.n && platesClear(hl.c, hl.w, hl.plan, 0, kAreasAll))
                h = hl;
        }
        for (int j = 0; j < h.c.n && at + j < 3; ++j)
        {
            const int i = at + j;
            c.x[i] = h.c.x[j], c.y[i] = h.c.y[j], c.w[i] = h.c.w[j], c.asked[i] = h.c.asked[j], c.side[i] = h.c.side[j];
            c.row[i] = h.c.row[j], c.moved[i] = h.c.moved[j], c.wrap[i] = h.c.wrap[j], w[i] = h.w[j], plan.at[i] = h.plan.at[j];
        }
        if (h.c.n > 0)
            c.x0 = std::min(c.x0, h.c.x0), c.x1 = std::max(c.x1, h.c.x1), c.n = std::min(at + h.c.n, 3);
    }
    if (!c.none)
    {
        L.nCtx = c.n, L.ctxX0 = c.x0, L.ctxX1 = c.x1, L.ctxPlan = plan;
        for (int i = 0; i < c.n; ++i)
            L.ctxX[i] = c.x[i], L.ctxPY[i] = c.y[i], L.ctxW[i] = w[i], L.ctxSide[i] = c.side[i], L.ctxWrap[i] = c.wrap[i];
    }
    L.ctxTop = L.ctxY - 0.03f * H;
    for (int i = 0; i < L.nCtx && i < 3; ++i) // the highest row; a word above its glyph rises over its plate
    {
        const float tall = L.ctxWrap[i] ? L.ctxTall : 0.0f; // (a wrapped prompt's plate rises by it)
        L.ctxTop = std::min(L.ctxTop, promptfit::Raised(L.ctxPlan.at[i])
                                          ? L.ctxPY[i] - 0.026f * H * k - tall - 0.001f * H - f.m.ctxWord
                                          : L.ctxPY[i] - 0.03f * H - tall);
    }
}
// Whether a placed prompt's plate (ReservePromptsAndAlerts' rectangle) meets an area in `mask`.
inline bool CtxPlatesMeet(const Out& L, float ctxWord, u32 mask)
{
    const float H = L.H, k = L.k, pad = 0.012f * H * k, half = 0.026f * H * k;
    for (int i = 0; i < L.nCtx && i < 3; ++i)
    {
        const float tall = L.ctxWrap[i] ? L.ctxTall : 0.0f;
        const float top = promptfit::Raised(L.ctxPlan.at[i]) ? L.ctxPY[i] - half - tall - 0.001f * H - ctxWord
                                                              : L.ctxPY[i] - half - tall;
        if (L.res.Meets({L.ctxX[i] - pad, top, L.ctxX[i] + L.ctxW[i] + pad, L.ctxPY[i] + half}, mask) >= 0)
            return true;
    }
    return false;
}
// The placed hold prompts that show no HOLD word.
inline int CtxWordsDropped(const Frame& f, const Out& L)
{
    int dropped = 0;
    for (int i = 0; i < L.nCtx && i < 3; ++i)
        dropped += f.m.hold[i] && L.ctxPlan.at[i] == promptfit::WordAt::None;
    return dropped;
}
// The context prompts (PlaceContextLanesIn). Where a plate meets what keeps its place over the lanes (the lanes fitted to
// their content range, the plates reach 0.012 H x k past it: the comm feed's card under the left lane's upper prompt's
// plate, 1920x1200 at k 1.17 - audit 263_), the prompts are placed again with the lanes fitted to the plates (FitLanes
// platePad), taken where no plate meets it any more, no prompt is lost and none loses its HOLD word; else as they were.
// Where no plate meets it, the first placement stands untouched.
// Then, while the subtitles' panel is placed, once more with that panel met from the rows' published top (FitLanes
// `reach`), taken where it keeps as many prompts, loses no more HOLD words and no plate meets what keeps its place: the row the panel
// stands on stays the prompts' (audit 263_ VERIFY, the fight's hops); else the placement above stands.
inline void PlaceContextLanesFit(const Frame& f, int n, float lineY, Out& L, bool lowRows = false)
{
    CtxTry how;
    how.lowRows = lowRows;
    PlaceContextLanesIn(f, n, lineY, L, how);
    if (f.m.ctxMeasured && CtxPlatesMeet(L, f.m.ctxWord, kAreasCloseRows))
    {
        Out padded = L;
        CtxTry pad = how;
        pad.platePad = true;
        PlaceContextLanesIn(f, n, lineY, padded, pad);
        bool better = padded.nCtx >= L.nCtx && !CtxPlatesMeet(padded, f.m.ctxWord, kAreasCloseRows);
        for (int i = 0; i < L.nCtx && better; ++i)
            better = L.ctxPlan.at[i] == promptfit::WordAt::None || padded.ctxPlan.at[i] != promptfit::WordAt::None;
        if (better)
            L = padded;
    }
    if (!f.m.ctxMeasured || !L.res.Placed(ADialogue))
        return;
    Out reached = L;
    CtxTry reach = how;
    reach.reach = true;
    PlaceContextLanesIn(f, n, lineY, reached, reach);
    if (reached.nCtx >= L.nCtx && CtxWordsDropped(f, reached) <= CtxWordsDropped(f, L) &&
        !CtxPlatesMeet(reached, f.m.ctxWord, kAreasCloseRows))
        L = reached;
}
// The context prompts (PlaceContextLanesFit), and where a prompt stacked over another beside the panels costs a HOLD word
// (the raised word meets the stacked plate, the lane is too short for the word before its glyph, the other lane too short
// for the stacked prompt: 1920x1200 with hud_scale 130 / text_size 150, 4:3 and 5:4 with 100 / 130, audit 263_ STATE 2),
// the prompts placed again on the baseline rows only: the stacked one takes the next place (the corner, the other lane,
// the rows above the panels - the maintainer's prompt rule). Taken where every prompt keeps a place, fewer words go and no
// plate meets what keeps its place; else as they were. `plain` (when given) gets the placement before, where it changed.
inline void PlaceContextLanesBest(const Frame& f, int n, float lineY, Out& L, Out* plain = nullptr, bool* changed = nullptr)
{
    PlaceContextLanesFit(f, n, lineY, L);
    const int dropped = f.m.ctxMeasured ? CtxWordsDropped(f, L) : 0;
    bool stacked = false;
    for (int i = 0; i < L.nCtx && i < 3 && !L.ctxFallback; ++i)
        stacked |= L.ctxPY[i] < L.ctxY - 0.5f;
    if (dropped == 0 || !stacked)
        return;
    Out low = L;
    PlaceContextLanesFit(f, n, lineY, low, true);
    if (low.nCtx >= L.nCtx && CtxWordsDropped(f, low) < dropped && !CtxPlatesMeet(low, f.m.ctxWord, kAreasCloseRows))
    {
        if (plain && changed)
            *plain = L, *changed = true;
        L = low;
    }
}
// The context prompts' fields of `from` into `to` (ComputeWith: the placement before PlaceContextLanesBest's, back).
inline void CopyCtx(Out& to, const Out& from)
{
    to.nCtx = from.nCtx, to.ctxY = from.ctxY, to.ctxX0 = from.ctxX0, to.ctxX1 = from.ctxX1, to.ctxTop = from.ctxTop;
    to.ctxPlan = from.ctxPlan, to.ctxTall = from.ctxTall, to.ctxFallback = from.ctxFallback;
    for (int i = 0; i < 3; ++i)
        to.ctxW[i] = from.ctxW[i], to.ctxX[i] = from.ctxX[i], to.ctxPY[i] = from.ctxPY[i], to.ctxSide[i] = from.ctxSide[i],
        to.ctxWrap[i] = from.ctxWrap[i];
}
// The context prompts (PlaceContextLanesBest), and the room the subtitles give them (audit 263_ STATE 2, the maintainer 19 Nov
// 2026: "Find room for both"). Two of their surfaces stand on what HUD 2 publishes, and the prompts keep off both:
// - Their panel at the bottom (space_position 0) on the published context: its bottom at the context's top less a gap
//   (subtitles display.cpp PlaceHud2). So whichever came first kept its place: the prompts first, the panel stood above
//   their HOLD words; the panel first, it stood just above the prompts and a raised word (or a prompt) had no room under
//   it (1920x1080 and 4K, pad, 130 / 150: CANCEL CRUISE lost HOLD while DOCK showed). Where the panel leaves a prompt or
//   a HOLD word no place that the prompts have without it, the context's top is published as theirs without it; the
//   panel moves above it and the next frame's prompts have it - the state the prompts-first order reaches.
// - Their comm feed in HUD 2's chat band (chatFree, its bottom the band's: display.cpp DrawHud2Feed). Its card stood up
//   to 3 px in a raised HOLD word's place (1280x800, 1280x1024, 1600x1200, pad, 100 / 100). While a card shows, the band's
//   bottom ends at the top of the raised HOLD words the prompts have without it, where they stand the same with it under
//   the card's columns on the baseline row (ComputeWith: chatFree); the feed stands that much higher. Only the words: the feed keeps its place for the prompts themselves (the maintainer, 13 Nov 2026).
// Only what is published changes here (the prompts drawn this frame are the placement above); a panel or a feed that does
// not stand there stays where it is. Returns the chat band's new bottom, 0: as it is. plain / changed: Best's.
inline float PlaceContextLanes(const Frame& f, int n, float lineY, Out& L, Out* plain = nullptr, bool* changed = nullptr)
{
    PlaceContextLanesBest(f, n, lineY, L, plain, changed);
    if (!f.m.ctxMeasured)
        return 0;
    // (the feed: decided on the prompts without the card, so that it holds once the card has moved - decided on the
    // prompts with it, the band went back down as soon as the word stood, and the word and the card took turns)
    float feedBottom = 0;
    bool holds = false;
    for (int i = 0; i < L.nCtx && i < 3; ++i)
        holds |= f.m.hold[i];
    if (L.res.Placed(AChat) && holds)
    {
        Out open = L; // without the feed's card
        open.res.at[AChat] = Rect();
        PlaceContextLanesBest(f, n, lineY, open);
        const Rect& card = L.res.at[AChat];
        const float pad = 0.012f * L.H * L.k;
        // a raised word of a prompt on the baseline row, where it stands with the card (never a row above it: the feed
        // never makes way for a row of prompts)
        for (int i = 0; i < L.nCtx && i < open.nCtx && i < 3 && !L.ctxFallback; ++i)
            if (f.m.hold[i] && promptfit::Raised(open.ctxPlan.at[i]) && L.ctxPY[i] >= L.ctxY - 0.5f && open.ctxX[i] == L.ctxX[i] &&
                open.ctxPY[i] == L.ctxPY[i] && open.ctxSide[i] == L.ctxSide[i] && open.ctxWrap[i] == L.ctxWrap[i] &&
                open.ctxX[i] - pad < card.x1 && open.ctxX[i] + open.ctxW[i] + pad > card.x0)
            {
                const float top = open.ctxPY[i] - 0.026f * L.H * L.k - (open.ctxWrap[i] ? open.ctxTall : 0.0f) -
                                  0.001f * L.H - f.m.ctxWord; // (CtxPlatesMeet's rectangle)
                feedBottom = feedBottom > 0 ? std::min(feedBottom, top) : top;
            }
    }
    if (!L.res.Placed(ADialogue))
        return feedBottom;
    const int dropped = CtxWordsDropped(f, L);
    if (L.nCtx >= n && dropped == 0)
        return feedBottom;
    Out open = L; // without the panel
    open.res.at[ADialogue] = Rect();
    PlaceContextLanesBest(f, n, lineY, open);
    if (open.nCtx > L.nCtx || (open.nCtx == L.nCtx && CtxWordsDropped(f, open) < dropped))
        L.ctxTop = std::min(L.ctxTop, open.ctxTop);
    return feedBottom;
}

// ---- the flight notice (hud2_notice.h; GitHub issues 70 and 69: "the lower-left corner"): placed after everything else,
// so it keeps off every part that draws (the reserved areas but the quiet ones: a panel held back is not on the screen -
// should it wake, the next frame's place moves the notice), the subtitles' panel, the preset's clear fields
// (the lint's CentreToCard zones, S1) and the lower centre. The places it tries, the first free one wins: the bottom-left
// corner (where the ship panel stands when it shows); above that panel; beside it in the left prompt lane; then up the
// left column a step at a time to the nav - never above the comm feed's cards' top (the maintainer, 13 Nov 2026, the lower
// band's sheet Q1 "wait below the cards": it may not climb above the side chat). None free for the one-line card: the
// same places for its wrapped forms, widest first (its lines broken between words to kNoticeWrapH: a long name with its
// FULL, issue 87; the panels grow first, a second line before any shortening). None free for any: it waits unplaced and
// its time waits with it (NoticeWaits below; Q1 and card N12), so it shows when the corner or the place beside the ship
// panel frees. Registers its own area (ANotice).
constexpr float kNoticeGap = 0.012f; // from what it stands beside, H x k (the lanes' and the alert cards' clearance)
// The widths the notice's lines wrap to, widest first, x H (the screen's, not the HUD's scale: the room beside the panels
// does not grow with the text; the widest card 0.16 H tall with a place in Standard's frame of tests\unit\hud2_notice_test.cpp:
// 0.32 H at 1280x800, 0.40 H at 4K, the ship panel up or held back)
constexpr float kNoticeWrapH[3] = {0.40f, 0.31f, 0.25f};
inline void PlaceNotice(const Frame& f, const hp::Preset& p, Out& L)
{
    L.notice = Rect(), L.noticeShow = false, L.noticeWrapAt = 0;
    L.res.at[ANotice] = Rect();
    const float W = L.W, H = L.H, k = L.k;
    float w = f.m.noticeW, h = f.m.noticeH;
    if (w <= 0 || h <= 0 || f.letterbox)
        return;
    const float gap = kNoticeGap * H * k, bottom = H - deckmode::FlightTopBottomOf(f.deck, hp::kMarginBottom) * H;
    const u32 standing = kAreasAll & ~L.res.quiet & ~(1u << ANotice);
    // the comm feed's cards' top: no place above it (Q1); none show, no limit
    const float cardsTop = L.res.Placed(AChat) && ((standing >> AChat) & 1) ? L.res.at[AChat].y0 : -1.0f;
    // the keep-outs beside the reserved areas: the clear fields (as hud2_lint.h ZonesOf places them), the lower centre, the chat
    Rect keep[8];
    int nKeep = 0;
    const bool narrow = W / H < 16.0f / 9.0f - 0.01f;
    for (int i = 0; i < p.zoneCount && nKeep < 6; ++i)
        if (p.zones[i].anchor == hp::Anchor::CentreToCard)
        {
            const hp::Zone& d = p.zones[i];
            const float half = std::max(0.0f, std::min(d.halfMax * H, L.card.x0 - L.cx - (narrow ? d.cardGapNarrow : d.cardGap) * H));
            keep[nKeep++] = {L.cx - half, d.y0 * H, L.cx + half, d.y1 * H};
        }
    keep[nKeep++] = {kBottomBandX0W * W, L.clearY0, kBottomBandX1W * W, H};
    auto isFree = [&](const Rect& q) {
        if (q.x0 < L.mx * 0.5f || q.x1 > W - L.mx * 0.5f || q.y0 < L.my || q.y1 > bottom + 0.5f)
            return false;
        if (cardsTop >= 0 && q.y0 < cardsTop - 0.5f)
            return false;
        for (int i = 0; i < nKeep; ++i)
            if (keep[i].x1 > keep[i].x0 && q.x0 - gap < keep[i].x1 && q.x1 + gap > keep[i].x0 && q.y0 - gap < keep[i].y1 &&
                q.y1 + gap > keep[i].y0)
                return false;
        return L.res.Free(q, standing, gap);
    };
    const bool shipUp = L.res.Placed(AShip) && !((L.res.quiet >> AShip) & 1);
    const float shipY0 = L.res.Placed(AShip) ? L.res.at[AShip].y0 : L.ship.y0; // (its area's top: Focus's escort rows)
    for (int form = 0; form < 4 && !L.noticeShow; ++form)
    {
        if (form > 0) // a wrapped form, when it is narrower than the form before it
        {
            const float ww = f.m.noticeWrapW[form - 1], wh = f.m.noticeWrapH[form - 1];
            if (ww <= 0 || wh <= 0 || ww >= w - 0.5f)
                continue;
            w = ww, h = wh, L.noticeWrapAt = kNoticeWrapH[form - 1] * H;
        }
        Rect tries[3] = {{L.mx, bottom - h, L.mx + w, bottom},                                 // the corner
                         {L.mx, shipY0 - gap - h, L.mx + w, shipY0 - gap},                     // above the ship panel
                         {L.ship.x1 + 2 * gap, bottom - h, L.ship.x1 + 2 * gap + w, bottom}}; // beside it
        for (int i = 0; i < 3; ++i)
            if ((i == 0 || shipUp) && isFree(tries[i]))
            {
                L.notice = tries[i], L.noticeShow = true;
                break;
            }
        // up the left column, a step at a time, to the nav
        for (float y1 = tries[1].y1 - 0.02f * H; !L.noticeShow && y1 - h > L.nav.y1 + gap; y1 -= 0.02f * H)
        {
            const Rect q = {L.mx, y1 - h, L.mx + w, y1};
            if (isFree(q))
                L.notice = q, L.noticeShow = true;
        }
    }
    if (!L.noticeShow)
        L.noticeWrapAt = 0;
    if (L.noticeShow)
        L.res.at[ANotice] = L.notice;
}
// Whether the notice's time stands still this frame (hud2_notice.h Notice::Step `wait`): a card is up, the last layout
// ran (`laidOut`) and found it no place (`placed` false), and not because the letterbox was up (PlaceNotice places
// nothing there: its time runs as it always did). A card the last layout had not measured yet (its first frame) waits
// that one frame.
inline bool NoticeWaits(bool up, bool laidOut, bool placed, bool letterbox) { return up && laidOut && !placed && !letterbox; }

// ---- the panels sized to their content (0.2.1 round 3): the spec's width is the maximum, a measured (eased) content
// width below it wins; 0 = unmeasured (the maximum: the tests' and the old frames' geometry)
inline float ContentFit(float maxW, float measured) { return measured > 0 && measured < maxW ? measured : maxW; }
// A panel that may pass its spec width for content that needs it, by at most `grow`: panels grow first, abbreviation last
// (6 Nov 2026: the spec's width cut STARKILLER TORPEDO at 4K with room beside it). Unmeasured it stands at the spec's width.
inline float ContentGrow(float specW, float grow, float measured)
{
    return measured > specW ? (measured < specW + grow ? measured : specW + grow) : ContentFit(specW, measured);
}
// The content widths' floors (fractions of H x k: hud2.cpp eases toward max(content, floor)) and the hysteresis: a
// narrower content shrinks the panel only past kContentHyst (a growing one follows at once, eased fast)
constexpr float kCardAir = 0.014f; // the air over the card's first row and under its last
constexpr float kCardMinW = 0.30f, kShipMinW = 0.12f, kLoadMinW = 0.20f, kContentHyst = uiease::kContentHyst;
constexpr float kShipMinH = 0.09f, kLoadMinH = 0.05f; // the heights' floors (round 6): the ship icon 0.075 + its air;
                                                       //   a single gun row with its launcher's prompt room
// A row label's real free room (0.2.1 round 4, the maintainer: a label scrolls only past the room its row keeps): from its
// left edge to the row's right edge, less the row's items that actually show (a right-aligned value `valueW` + its
// gap, a tag column `tagW` + its gap only while `tag`). Pixels; never negative.
inline float RowRoom(float nameX, float rowRight, float valueW, float valueGap, bool tag, float tagW, float tagGap)
{
    const float r = rowRight - (tag ? tagW + tagGap : 0.0f) - (valueW > 0 ? valueW + valueGap : 0.0f) - nameX;
    return r > 0 ? r : 0.0f;
}
// A too-long label's second line (0.2.1 round 5, the maintainer: a panel's spare height is used before a label scrolls):
// where line two starts in `s` - the first line takes the most whole parts (split at `sep`, at least one) that fit
// `room1`; npos = one line (it fits `room1`, or has no `sep`: the caller marquees it). `width(text)` measures a text
// (pixels). Line two may still be too long for its room: then it scrolls (TextMarquee). Pure.
template <class WidthFn>
inline size_t TwoLineSplit(const std::wstring& s, float room1, const std::wstring& sep, WidthFn width)
{
    if (s.empty() || sep.empty() || width(s) <= room1)
        return std::wstring::npos;
    size_t cut = std::wstring::npos;
    for (size_t at = s.find(sep); at != std::wstring::npos; at = s.find(sep, at + sep.size()))
    {
        if (cut != std::wstring::npos && width(s.substr(0, at)) > room1)
            break;
        cut = at;
    }
    if (cut == std::wstring::npos)
        return std::wstring::npos;
    size_t next = cut + sep.size();
    while (next < s.size() && s[next] == L' ') // (a space separator's run: line two starts at its text)
        ++next;
    return next < s.size() ? next : std::wstring::npos;
}
// Standard's nav box's height floor (0.2.1 round 4: the NeuroNet chip + one line; fractions of H x k)
constexpr float kNavMinH = 0.10f;
// One panel's eased width (pixels) toward `target`: grows at 14 / s (never clipped for long), shrinks at 5 / s and only
// when the target is kContentHyst x H x k below - a value ticking a digit does not breathe the panel. cur 0 = snap.
using uiease::EaseContent;

// ---- what a frame's size and settings alone say, before anything is placed: the scale, the ring (the preset's reticle radius) and the
// margins (hp::kMarginSideW / kMarginTop: 3 % W at the sides, 0.03 H top and bottom); the host asks it with nothing laid out (hud2.cpp)
struct Basis
{
    float k = 0, R = 0, mx = 0, my = 0;
};
inline Basis BasisOf(const Frame& f, const hp::Preset& p)
{
    Basis b;
    b.k = Scale(f), b.R = p.reticleR * f.H * b.k;
    b.mx = deckmode::FlightSideOf(f.deck, hp::kMarginSideW) * f.W, b.my = deckmode::FlightTopBottomOf(f.deck, hp::kMarginTop) * f.H;
    return b;
}

// ---- the layout
// (the order of every float expression is today's hud2.cpp ComputeLayout's, so Standard's rectangles are bit-identical)
inline Out ComputeWith(const Frame& f, const hp::Preset& p, const Rules& rules)
{
    Out L;
    const float W = f.W, H = f.H;
    L.W = W, L.H = H;
    if (W <= 0 || H <= 0)
        return L;
    // the aspect factor (for `hud2 state`; Hud2Scale applies it): the usable width (0.9 W) against 16:9's (1.6 H)
    L.aspect = Clampf(0.9f * W / (1.6f * H), 0.8f, 1.0f);
    const Basis basis = BasisOf(f, p);
    const float k = L.k = basis.k;
    L.mx = basis.mx, L.my = basis.my, L.cx = W / 2, L.cy = H / 2, L.R = basis.R;
    L.clearY0 = L.cy + RingBottom(rules.corners == 1, L.R, H, k) + hp::kCentreGap * H; // (hud2_flight.md 1.5: Focus draws split arcs)
    const float myBottom = deckmode::FlightTopBottomOf(f.deck, hp::kMarginBottom) * H;
    if (rules.corners == 1)
        FocusCorners(f, p, rules, L);
    else
    {
    // the card: the top-right corner, its height the full form's off screen (today's card always carries the name and
    // the distance: the off-screen form, in every context), the K&M footer an override
    L.card.x1 = W - L.mx, L.card.x0 = L.card.x1 - ContentGrow(std_ov::kCardW * H * k, kCardGrow * H * k, f.m.cardW), L.card.y0 = L.my,
    L.card.y1 = L.my + (f.kbm ? std_ov::kCardHKbm : std_ov::kCardH) * H * k;
    L.card.y1 = f.m.cardH > 0 ? L.my + f.m.cardH : std::max(L.card.y1, L.my + f.m.cardFloorH); // (0 unmeasured)
    // the nav (top-left; override: its width rule and box)
    L.navMaxX = std::max(L.mx + std_ov::kNavMinW * H * k,
                         std::min(L.mx + std_ov::kNavMaxW * H * k, L.card.x0 - std_ov::kNavDialogue * H));
    L.nav.x0 = L.mx - std_ov::kNavPadX * H, L.nav.y0 = L.my - std_ov::kNavPadY * H,
    // its height sized to its content (0.2.1 round 4, hud2_flight.md 2): the drawn bottom (hud2.cpp eases it) + the edge,
    // floored at kNavMinH; today's 0.29 / 0.338 the maximum; 0 = unmeasured = the maximum (the pinned geometry)
    L.nav.y1 = L.my + ContentFit((f.kbm ? std_ov::kNavHKbm : std_ov::kNavH) * H * k,
                                 f.navBottom > 0 ? std::max(f.navBottom + std_ov::kNavEdge * H - L.my, kNavMinH * H * k)
                                                 : 0.0f);
    L.nav.x1 = f.navRight > 0 ? std::min(f.navRight + std_ov::kNavEdge * H, L.navMaxX) : L.navMaxX;
    // the threat list: under the card, or where the card would be when no target shows (the keyboard form's header); its
    // rows by the room above the loadout and its cross (PlaceListRows, below)
    L.thrY0 = f.target ? L.card.y1 : L.card.y0 - std_ov::kListLift * H * k;
    // the ship (bottom-left) and the loadout (bottom-right; its height the fight form's since 31 Oct 2026, its top at S1's bottom)
    L.ship.x0 = L.mx, L.ship.y1 = H - myBottom,
    L.ship.x1 = L.mx + (f.m.shipW > 0 ? std::min(f.m.shipW, std_ov::kShipGrowW * H * k) : std_ov::kShipW * H * k),
    L.ship.y0 = L.ship.y1 - ContentFit(std_ov::kShipH * H * k, f.m.shipH); // (round 6: heights to content too; A5's
                                                                           //  equal height dropped)
    const float loH = hp::Num(p, "combat", "loadout", "h", 0.15f);
    L.loadout.x1 = W - L.mx,
    L.loadout.x0 = L.loadout.x1 - ContentGrow((f.kbm ? std_ov::kLoadWKbm : std_ov::kLoadW) * H * k, kLoadGrow * H * k, f.m.loadW),
    L.loadout.y1 = H - myBottom, L.loadout.y0 = L.loadout.y1 - ContentGrow(loH * H * k, std::max(0.0f, std::min(kLoadGrowH * H, L.loadout.y1 - kLoadTopH * H - loH * H * k)), f.m.loadH);
    // the consumables' cross stacked on the base panel's right end, right-aligned (decision 3): its bottom 0.012 H x k
    // above the base's top (S1's bottom edge 0.80 H stays the base's top; the cross lies right of S1, in the right rail's
    // lower end - the lint's S2 ends at its top: hud2_lint.h ZonesOf)
    const float consW = f.kbm ? std_ov::kConsWKbm * H * k + 2 * (f.m.slotKeyW > 0 ? f.m.slotKeyW : std_ov::kConsKeyW * H * k)
                              : std_ov::kConsW * H * k;
    L.cons.x1 = L.loadout.x1, L.cons.x0 = L.cons.x1 - consW, L.cons.y1 = L.loadout.y0 - std_ov::kConsGap * H * k,
    L.cons.y0 = L.cons.y1 - (f.kbm ? std_ov::kConsHKbm : std_ov::kConsH) * H * k;
    // no plate: four small dark cells, and the pad's cross in one of its own (the HUD 2 size audit 3.3, private)
    {
        const float cell = kConsCell * H * k, cross = kConsCrossCell * H * k;
        L.consCells = 4 * cell * cell + (f.kbm ? 0.0f : cross * cross);
    }
    PlaceListRows(f, L);
    }
    ReserveCorners(f, L); // (what the placers below keep off)
    // the context prompts in two lanes hugging the bottom panels (PlaceContextLanes);
    // a preset with a pill cap (Focus: <= 1 calm, 2 combat) keeps its first ones
    const float lineY = hp::Num(p, "calm", "context", "y", 0.915f);
    float feedBottom = 0; // (the chat band's bottom where the comm feed's card takes a HOLD word's place: PlaceContextLanes)
    Out plain;            // (the prompts before a stacked one gave way for a HOLD word: PlaceContextLanesBest)
    bool changed = false;
    Out unlifted;         // (while an alert shows: what the prompts are placed on, for the alert's last resort below)
    int nPlaced = 0;
    {
        int n = std::min(f.m.nCtx, 3);
        if (rules.capPills)
            n = std::min(n, static_cast<int>(hp::Num(p, f.combat ? "combat" : "calm", "context", "pills_max", 3.0f)));
        if (f.alert)
            unlifted = L;
        nPlaced = n;
        feedBottom = PlaceContextLanes(f, n, lineY, L, &plain, &changed);
    }
    // the alert top-centre (its plate 0.05 H x k: UI_SPEC.json "hud2_presets" alerts), below the subtitles' dialogue panel when one shows there
    const float alertH = f.m.alertSide ? kAlertStackH : hp::kAlertPlateH;
    L.alertY = L.my;
    if (f.dlg.comm)
        L.alertY = std::max(L.alertY, f.dlg.y1 * H + 0.012f * H);
    const float aw = f.m.alertW;
    L.alertX0 = L.cx - aw / 2, L.alertX1 = L.cx + aw / 2;
    // a danger to the ship stands beside its meter, level with the reticle, so the eyes stay there (GitHub issue 21): the
    // two-line card, clear of the missile chevrons' band (they reach 0.20 H x k), if it meets nothing; else as any alert
    // One stack per side, as the subtitles' lines stack: the newest card level with the ring, an
    // older one pushed down a place, and up again when the one above it goes. The subtitles' dialogue pushes a side's whole
    // stack: its top card stands kAlertDlgGap under a dialogue that reaches the stack's extent, the others follow it.
    const float cardH = kAlertStackH * H * k, cardStep = cardH + kAlertStackGap * H * k, level = L.cy - cardH / 2;
    auto besideAt = [&](int side, float y0, float w, float& x) {
        const float off = kAlertSideR * H * k, y1 = y0 + cardH;
        const float x0 = side < 0 ? L.cx - off - w : L.cx + off, x1 = x0 + w;
        const float clear = kAlertClear * H * k; // (the plate's bloom stands off it too)
        x = x0;
        // (the corners and the subtitles' panel; the context prompts step aside for an alert: below; the comm feed narrows
        // for it - one owner, the subtitles' DrawHud2Feed)
        return x0 >= L.mx * 0.5f && x1 <= W - L.mx * 0.5f && y1 <= H - L.my &&
               L.res.Free({x0, y0, x1, y1}, kAreasAll & ~kAreasContext & ~kAreasAlerts & ~(1u << AChat), clear);
    };
    bool beside = false;
    for (int side : {-1, 1})
    {
        int n = aw > 0 && f.m.alertSide == side ? 1 : 0;
        float wide = n ? aw : 0;
        for (int i = 0; i < 2; ++i)
            if (f.m.heldW[i] > 0 && f.m.heldSide[i] == side)
                ++n, wide = std::max(wide, f.m.heldW[i]);
        float top = level;
        if (n && f.dlg.fresh)
        {
            const float sx0 = side < 0 ? L.cx - kAlertSideR * H * k - wide : L.cx + kAlertSideR * H * k, sx1 = sx0 + wide;
            const float dy0 = f.dlg.y0 * H, dy1 = f.dlg.y1 * H;
            if (f.dlg.x0 * W < sx1 && f.dlg.x1 * W > sx0 && dy0 < level + n * cardStep && dy1 > level)
                top = dy1 + kAlertDlgGap * H;
        }
        int at = 0; // the next free place of this side's stack
        if (aw > 0 && f.m.alertSide == side)
        {
            float x = 0;
            beside = besideAt(side, top, aw, x);
            // a long list reaches past the ring: under it, still beside the meter, before the card leaves its side (issue 35)
            const float under = L.thrY1 + kAlertStackGap * H * k;
            if (!beside && f.list && under > top && besideAt(side, under, aw, x))
                top = under, beside = true;
            if (beside)
                L.alertX0 = x, L.alertX1 = x + aw, L.alertY = top, at = 1;
        }
        for (int i = 0; i < 2; ++i)
            if (f.m.heldW[i] > 0 && f.m.heldSide[i] == side)
            {
                L.heldY[i] = top + at * cardStep;
                L.heldShow[i] = besideAt(side, L.heldY[i], f.m.heldW[i], L.heldX[i]);
                at += L.heldShow[i] ? 1 : 0;
            }
    }
    // a narrow screen (4:3): the card does not fit between the nav and the target card - it goes under the higher of them
    if (aw > 0 && !beside && (L.alertX1 > L.card.x0 - 0.01f * H || L.alertX0 < L.nav.x1))
        L.alertY = std::max(L.alertY, (f.list ? L.thrY1 : L.card.y1) + 0.012f * H);
    // ... and never over the reticle ring and its speed / cruise words: below the ring then
    const float ringY0 = L.cy - L.R - 0.03f * H * k, ringY1 = L.cy + L.R + 0.04f * H * k;
    if (aw > 0 && !beside && L.alertY < ringY1 && L.alertY + alertH * H * k > ringY0 && L.alertX0 < L.cx + L.R &&
        L.alertX1 > L.cx - L.R)
        L.alertY = ringY1 + 0.006f * H;
    // ... and clear of the subtitles' dialogue wherever it landed: the first clear place of here, below the dialogue,
    // above it, below the ring - clear = inside the margins and over none of HUD 2's parts
    if (aw > 0 && !beside && f.dlg.fresh && f.dlg.x1 > f.dlg.x0)
    {
        const float ah = alertH * H * k, gap = 0.012f * H;
        const float dx0 = f.dlg.x0 * W, dy0 = f.dlg.y0 * H, dx1 = f.dlg.x1 * W, dy1 = f.dlg.y1 * H;
        auto meets = [&](float x0, float y0, float x1, float y1, float y) {
            return x1 > x0 && L.alertX0 < x1 && L.alertX1 > x0 && y < y1 && y + ah > y0;
        };
        // (above the bottom panels; the ring with its words; the reserved areas but the prompts, which step aside)
        auto clear = [&](float y) {
            return y >= L.my * 0.5f && y + ah <= std::min(L.ship.y0, L.loadout.y0) - 0.006f * H &&
                   !meets(L.cx - L.R, ringY0, L.cx + L.R, ringY1, y) &&
                   L.res.Free({L.alertX0, y, L.alertX1, y + ah}, kAreasAll & ~kAreasContext & ~kAreasAlerts & ~(1u << AChat));
        };
        if (meets(dx0, dy0, dx1, dy1, L.alertY))
            for (float y : {dy1 + gap, dy0 - gap - ah, ringY1 + 0.006f * H})
                if (clear(y))
                {
                    L.alertY = y;
                    break;
                }
    }
    L.alertY1 = L.alertY + alertH * H * k;
    // the context prompts never under the alert: the lanes sit at the bottom corners, the alert top-centre or under the
    // ring, so they do not meet at any aspect; where they would (the fallback's line above the panels), the prompts step
    // aside while the (transient) alert shows - the centred line moved down under the alert before, the lanes have no
    // room below them. Where the prompts that gave a HOLD word its room (PlaceContextLanesBest: a stacked one moved above
    // the panels) meet it and the placement before did not, that one stands while the alert shows (audit 263_ STATE 2);
    // where that meets it too, the placement without the rows lifted over the subtitles' panel, the plates' pad and the
    // baseline-only rows (main's before audit 263_: the lifted rows met the alert and every prompt stepped aside, 72
    // layouts in the verifier's replay); only where that meets it as well, the prompts step aside.
    if (aw > 0 && L.nCtx)
    {
        const float ch = 0.026f * H * k, pad = 0.012f * H * k;
        auto meets = [&](const Out& Q)
        {
            bool meet = false;
            for (int i = 0; i < Q.nCtx && i < 3; ++i)
            {
                const float tall = Q.ctxWrap[i] ? Q.ctxTall : 0.0f;
                const float top = promptfit::Raised(Q.ctxPlan.at[i]) ? Q.ctxPY[i] - ch - tall - 0.001f * H - f.m.ctxWord
                                                                      : Q.ctxPY[i] - ch - tall;
                meet |= Q.ctxX[i] - pad < L.alertX1 && Q.ctxX[i] + Q.ctxW[i] + pad > L.alertX0 && Q.ctxPY[i] + ch > L.alertY &&
                        top < L.alertY1;
            }
            return meet;
        };
        if (meets(L))
        {
            if (changed)
                CopyCtx(L, plain);
            if ((!changed || meets(L)) && f.alert)
            {
                CtxTry plainTry;
                plainTry.lift = false;
                PlaceContextLanesIn(f, nPlaced, lineY, unlifted, plainTry);
                if (unlifted.nCtx > 0 && !meets(unlifted))
                    CopyCtx(L, unlifted), feedBottom = 0; // (the feed's room was the other placement's words)
            }
            if (meets(L))
                L.nCtx = 0;
        }
    }
    ReservePromptsAndAlerts(f, f.m.ctxWord, L);
    // the HUD bus's rectangles (overrides: the spec names the comm feed's 16:9 place only)
    if (rules.corners == 1) // Focus: the same rules, its own numbers (focus_ns; the comm feed's right edge 0.30 W)
    {
        L.ringBus = {L.cx - L.R * focus_ns::kRingBus, L.cy - L.R * focus_ns::kRingBus, L.cx + L.R * focus_ns::kRingBus,
                     L.cy + L.R * focus_ns::kRingBus};
        L.topFree = {L.nav.x1, 0, L.card.x0, focus_ns::kTopFreeH * H};
        L.chatFree = {L.mx, L.nav.y1 + focus_ns::kChatGap * H,
                      std::max(L.mx, hp::Num(p, "calm", "comm", "chat_free_x1_w", 0.30f) * W),
                      L.ship.y0 - focus_ns::kChatGap * H};
    }
    else
    {
        L.ringBus = {L.cx - L.R * std_ov::kRingBus, L.cy - L.R * std_ov::kRingBus, L.cx + L.R * std_ov::kRingBus,
                     L.cy + L.R * std_ov::kRingBus};
        L.topFree = {L.nav.x1, 0, L.card.x0, std_ov::kTopFreeH * H};
        L.chatFree = {L.mx, L.nav.y1 + std_ov::kChatGap * H, L.mx + std_ov::kChatW * W, L.ship.y0 - std_ov::kChatGap * H};
    }
    if (feedBottom > 0 && feedBottom < L.chatFree.y1)
        L.chatFree.y1 = feedBottom;
    // what the preset suppresses: the context's rule, then the budget's (whose case follows the card's form drawn)
    const u32 ctxOff = ContextSuppressed(rules, f.letterbox);
    L.budget = CapOf(p, f.combat, f.kbm, f.target, f.targetOff || f.alert || rules.cardOffForm);
    L.held = f.held;
    L.budgetOff = BudgetSuppress(rules, f, L, ctxOff | L.held, L.budget);
    L.suppressed = ctxOff | L.budgetOff;
    L.boxed = Boxed(f, L, L.suppressed | L.held);
    ReserveQuiet((L.suppressed | L.held) & ~f.drawn, L); // (a part still fading out keeps its area until it is gone)
    // prompts faded out (hud_prompts ON CHANGE after its 4 s) are quiet too: only a prompt the player can see holds room
    // against the notice (it takes the corner; the prompt back, the notice waits or moves on - the lead's rule of 13 Nov
    // 2026 on the maintainer's "the prompt keeps the corner"), and the lint and the notice's travel read them as not drawn
    if (!f.ctxSeen)
        L.res.quiet |= kAreasContext;
    PlaceNotice(f, p, L); // (last: it keeps off what stands, nothing moves for it)
    return L;
}
// The drawn preset's layout (its data and rules).
inline Out Compute(const Frame& f, const hp::Preset& p) { return ComputeWith(f, p, RulesOf(p.index)); }

// ---- the reveal (hud2_presets.md 1.5 "Reveal, three ways back"; Focus 2.2): what a quiet preset
// holds back in calm and its three ways back - (1) the context's auto-reveal of the changed element only (it wakes for
// hud_wake_s, then fades with the panel ease), (2) the manual peek (everything held back, in place, for 3 s; a second
// peek inside the window pins it until the next), (3) the always-full off-ramp (hud_reveal 0). Beside them the fight's
// rules: opacity follows combat at once and lingers 2 s, the fight form lingers 6 s (hud2_presets.md 1.1 Motion), the form
// eases with the panels' tau (1.1 Motion); and the arcs' and the speed's visibility (2.2). Pure and stateful:
// hud2.cpp Update steps it once a frame with that frame's readings (a signature that changes = a change),
// tests\unit\hud2_layout_test.cpp with made-up ones. Only Focus's layout uses it today.
struct RevealRules
{
    int level = 1;               // hud_reveal: 0 always full, 1 context + peek, 2 peek only (nothing wakes by itself)
    bool autoPeek = true;        // hud_auto_peek: one peek at space entry, never in combat
    float wakeS = 4;             // hud_wake_s
    float peekS = 3;             // hud2_presets.md 1.5 2 "for 3 s"
    float fightLingerS = 2;      // hud_combat_linger_ms / 1000
    float formLingerS = 6;       // hud_form_linger_s
    float formTau = 0.25f;       // the panels' ease (hud2_presets.md 1.1 Motion: tau 0.25 s)
    // the calm arcs, each meter on its own (B1 / B10-B12: "like recent AAA games: in calm show the
    // hull meter only when hull is not full and the shield meter only when the shield is not full, at reduced opacity; a
    // full meter is hidden completely"): a meter below full at this level, a full one 0 - a hit no longer wakes both to
    // full; the fight's full arcs, a peek and hud_reveal 0 (the player asked for everything) unchanged
    float hullBelowFull = 0.4f;  // the hull arc while hull < 100 % (2.2: "stays at 40 %"; hull does not regenerate)
    float shieldRecharge = 0.4f; // the shield arc while the shield is below full (recharging; its level the hull's)
    float speedShowS = 3, speedChangeFrac = 0.2f, speedChangeHoldS = 0.5f; // 2.2 "Speed shows"
    float speedFloor = 10;       // m/s: the 20 % is of at least this (a ship at rest is not "changed" by drift: a decision)
};
// The preset's numbers: its bundle's (hud2_presets.md 5; ui_meta.h "bundle" rows) and its reticle's (2.2; "reticle" rows).
inline RevealRules RevealRulesOf(const hp::Preset& p)
{
    RevealRules r;
    r.level = static_cast<int>(hp::Num(p, "bundle", "new", "hud_reveal", 1.0f));
    r.autoPeek = hp::Num(p, "bundle", "new", "hud_auto_peek", 1.0f) != 0;
    r.wakeS = hp::Num(p, "bundle", "new", "hud_wake_s", 4.0f);
    r.fightLingerS = hp::Num(p, "bundle", "new", "hud_combat_linger_ms", 2000.0f) / 1000.0f;
    r.formLingerS = hp::Num(p, "bundle", "new", "hud_form_linger_s", 6.0f);
    r.hullBelowFull = hp::Num(p, "reticle", "reticle", "hull_alpha_below_full", 0.4f);
    r.shieldRecharge = r.hullBelowFull;
    r.speedShowS = hp::Num(p, "reticle", "reticle", "speed_shows_s", 3.0f);
    r.speedChangeFrac = hp::Num(p, "reticle", "reticle", "speed_change_frac", 0.2f);
    r.speedChangeHoldS = hp::Num(p, "reticle", "reticle", "speed_change_hold_s", 0.5f);
    return r;
}
struct RevealIn
{
    float dt = 0;
    bool combat = false;     // the fight rule (hud2.cpp g_combat: hostiles near or a hostile target)
    bool letterbox = false;  // the game's cinematic bars
    bool spaceEntry = false; // HUD 2 has just reached full alpha after entering space, no letterbox (the auto-peek)
    // the changes that wake an element (a signature: a new value = a change; the first step only primes them). No hold
    // strip since the maintainer's B9 (cargo / credits are not needed in flight); no arcs' wake on a hit since B1
    long long loadSig = 0;   // the consumables' and the launcher's counts, the active group -> the fire strip
    long long escortSig = 0; // the escorts' hulls -> their rows
    bool escorts = false;    // there are escort rows to show
    bool slotLit = false;    // an alert slot is lit -> the fire strip shows while it holds (an alert: also at level 2)
    float hull = -1, shield = -1; // 0..1, -1 unknown
    bool charging = false;   // a cruise charge -> the bottom arc (the charge) in calm
    // the speed (2.2 "Speed shows continuously during protect, formation, dock and goto, and while the throttle lever
    // rests between 1 and 99 %; otherwise on throttle-state changes or a > 20 % change held 0.5 s, then 3 s")
    float speed = 0;
    int throttleState = 0;   // 0 normal, 1 afterburner, 2 engine kill, 3 reverse, 4 cruise
    bool speedSteady = false;
};
struct RevealOut
{
    u32 held = 0;           // the elements held back this frame: Ship (the bottom-left text), Loadout (the fire strip)
    bool escorts = false;   // the escort rows show (the bottom-left block's only content)
    bool navFull = false;   // the nav's held-back lines show (the NeuroNet chip, the standing place, the info line, the
                            // keyboard form's maneuver row)
    float arcShield = 0, arcHull = 0, arcPower = 0; // the arcs' alpha targets 0..1
    bool speed = false;     // the band's speed (and the throttle tick)
    bool peek = false;      // a peek shows (or is pinned)
    bool fight = false;     // the fight's opacity rule (combat, lingering)
    float form = 0;         // the card's fight form 0..1 (eased, lingering)
};
struct Reveal
{
    float peekLeft = 0;
    bool pinned = false;
    float wake[2] = {}; // load, escort
    long long sig[2] = {};
    bool primed = false;
    float fightLeft = 0, formLeft = 0, form = 0;
    float speedLeft = 0, speedHeld = 0, speedRef = -1;
    int thrWas = 0;

    // A peek input (the View double-tap / MINIMIZE HUD are step 7's; debug `hud2 peek`): shows for peekS; a second one
    // inside the window pins it; one while pinned ends it.
    void Peek(const RevealRules& r)
    {
        if (pinned)
            pinned = false, peekLeft = 0;
        else if (peekLeft > 0)
            pinned = true;
        else if (r.level != 0)
            peekLeft = r.peekS;
    }
    RevealOut Step(const RevealRules& r, const RevealIn& in)
    {
        RevealOut o;
        const float dt = std::max(0.0f, in.dt);
        const bool wakes = r.level == 1 && primed; // (level 2: nothing wakes by itself; level 0: nothing is held)
        // the peek (the auto-peek at space entry: never in combat)
        peekLeft = std::max(0.0f, peekLeft - dt);
        if (in.spaceEntry && r.autoPeek && r.level != 0 && !in.combat && !pinned && peekLeft <= 0)
            peekLeft = r.peekS;
        o.peek = pinned || peekLeft > 0;
        // the fight: opacity at once, lingering; the form lingering longer, eased
        fightLeft = in.combat ? r.fightLingerS : std::max(0.0f, fightLeft - dt);
        formLeft = in.combat ? r.formLingerS : std::max(0.0f, formLeft - dt);
        o.fight = in.combat || fightLeft > 0;
        const float formTo = in.combat || formLeft > 0 ? 1.0f : 0.0f;
        form += (formTo - form) * (r.formTau > 0 ? std::min(1.0f, dt / r.formTau) : 1.0f);
        if (fabsf(form - formTo) < 0.004f)
            form = formTo;
        o.form = form;
        // the wakes: the changed element only
        const long long s[2] = {in.loadSig, in.escortSig};
        for (int i = 0; i < 2; ++i)
        {
            wake[i] = std::max(0.0f, wake[i] - dt);
            if (wakes && s[i] != sig[i])
                wake[i] = r.wakeS;
            sig[i] = s[i];
        }
        // the speed: a throttle-state change, or a change of more than the fraction held for its time, shows it for
        // speedShowS (the reference follows the speed while it shows)
        speedLeft = std::max(0.0f, speedLeft - dt);
        if (wakes && in.throttleState != thrWas)
            speedLeft = r.speedShowS;
        thrWas = in.throttleState;
        if (speedRef < 0 || in.speedSteady || speedLeft > 0)
            speedRef = in.speed, speedHeld = 0;
        else if (fabsf(in.speed - speedRef) > r.speedChangeFrac * std::max(speedRef, r.speedFloor))
        {
            speedHeld += dt;
            if (wakes && speedHeld >= r.speedChangeHoldS)
                speedLeft = r.speedShowS, speedRef = in.speed, speedHeld = 0;
        }
        else
            speedHeld = 0;
        primed = true;
        // what shows
        const bool all = r.level == 0 || o.peek;
        o.navFull = all;
        o.escorts = in.escorts && (all || o.fight || wake[1] > 0);
        const bool strip = all || o.fight || wake[0] > 0 || in.slotLit;
        o.held = (strip ? 0u : Bit(Loadout)) | (o.escorts ? 0u : Bit(Ship));
        const float hullLow = in.hull >= 0 && in.hull < 0.999f ? r.hullBelowFull : 0.0f;
        const float shieldLow = in.shield >= 0 && in.shield < 0.999f ? r.shieldRecharge : 0.0f;
        if (in.letterbox) // "arcs only below nominal"; the band and everything else wait for the bars to go
        {
            o.arcHull = hullLow, o.arcShield = shieldLow, o.arcPower = 0;
            o.speed = false;
        }
        else
        {
            // calm: each meter on its own - below full at its reduced level, full hidden (B1 / B10-B12, RevealRules)
            const bool arcs = all || o.fight;
            o.arcHull = arcs ? 1.0f : hullLow, o.arcShield = arcs ? 1.0f : shieldLow;
            o.arcPower = all || o.fight || in.charging ? 1.0f : 0.0f; // "steady through combat, in calm only during a
                                                                     // cruise charge"
            o.speed = all || in.speedSteady || speedLeft > 0;
        }
        return o;
    }
};
} // namespace hud2layout
