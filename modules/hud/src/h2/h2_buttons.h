// HUD 2's key chips in the shape of the real button (the maintainer, OW 5 Dec 18:49: "Button shapes are entirely unrelated -
// keep them faithful at up to 1:1 overlap with how they're actually shaped in real life. I need to approve each button";
// 19:57: "Each layout must be faithful to its namesake"). One table: per family (the pad in use: Xbox Wireless Controller,
// DualSense, Switch Pro Controller, Steam Deck; keyboard keycaps) and per button, the outline in its own box (x right, y down,
// the player's view: a trigger's finger face seen from the screen side), the box's w / h, the family's own word or mark, and
// the measurement it comes from (a line of the research, `.flvibed\lane_scratch\buttons\research.md`, 5 Dec 2026, and its
// source id there). Left and right rows are both written out (never through the HUD's mirror code). The bumpers in plan
// view (looking down on the shoulder, the face toward the bottom: the makers' design patents, research.md section 10); the
// triggers' finger faces. A row with form kFormNone (none today; the mouse buttons have no row at all) draws today's chip
// (a box with two cut corners) with the family's word: the slot for a button whose outline is not measured.
// A pad button always in its shape (ChipFace, PadFace: OW 2573, the family unread the Xbox pad's); a key in its keycap with
// FrameIn::buttons (the game's and flbench core's always) and the pad family known (Input::family), else today's chip
// (Painter::Chip, the key's word).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_model.h"
#include "h2_paint.h"
#include "ui/glyphs.h" // (the makers' colours, by the pad's family and button: FaceRgb's table, no host read)

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace h2
{
// the outline's kind
enum ButtonForm : int
{
    kFormNone = 0, // no measured outline: today's chip (its word the family's)
    kFormCircle,   // the box's inscribed circle (w / h 1)
    kFormStadium,  // round ends on the box's shorter side
    kFormPoly,     // the row's points
    kFormCross,    // a one-piece D-pad: arms `arm` of the span wide, outer corners rounded `round` of the span, on a dish `dish`
    kFormKeycap,   // a keycap: a rounded rectangle, corners `round` of its height
    kFormKeys,     // the DualSense's D-pad: its four keys laid out in the box (buttons::PsKeyBoxes), the outline their hull
};
// what is drawn inside besides (or instead of) a word
enum ButtonMark : int
{
    kMarkWord = 0, // the row's word
    kMarkNone,     // nothing: the shape alone names it (the DualSense touch pad)
    kMarkPsCross,  // the DualSense's face marks (glyphs.cpp PaintHud2's: s 0.21 of the button, 0.07 stroke)
    kMarkPsCircle,
    kMarkPsSquare,
    kMarkPsTriangle,
    kMarkMenu,     // three lines (Xbox Menu, DualSense Options, Deck Menu: glyphs.cpp's)
    kMarkView,     // two overlapping windows (Xbox View, Deck View: glyphs.cpp's)
    kMarkPlus,     // Nintendo + and - (glyphs.cpp's)
    kMarkMinus,
    kMarkArmLit,   // a D-pad direction: its arm lit (`lit`: 0 up, 1 down, 2 left, 3 right)
    kMarkKeyLit,   // a DualSense D-pad direction (kFormKeys): its key (`lit`: 0 up, 1 down, 2 left, 3 right) lit whole, the
                   // other three dim with their arrows
};
// the families a row belongs to: the pads as Input::family numbers them, then the keyboard's keycaps
enum ButtonSet : int
{
    kSetKeys = kPadFamilies,
};
struct ButtonRow
{
    int set;           // PadFamily, or kSetKeys
    int id;            // the glyph id (glyphs::Id order, GlyphWord's), -1 a keycap
    const wchar_t* word; // the family's own word (glyphs.cpp's names); a mark's row: none
    int form;
    float wh;          // the box's width / height (the measured button's)
    const P* pts;      // kFormPoly: its points in its box (0..1 each way), round the outline
    int n;
    float arm, round, dish; // kFormCross (and a poly D-pad's arm for the lit arm); kFormKeycap's corner
    int mark, lit;
};

namespace buttons
{
// ---- the measured outlines (research.md sections 4 and 10; each array's numbers as written on its line there)
// Xbox RT's finger face, the player's view (research.md:273, DP1 the maker's design patent FIG. 3 rear, flipped; it agrees with
// line 85's X4 render, w/h 1.32 against 1.27, and draws the side X4 hid); LT its x -> 1 - x (research.md:274), written out
constexpr P kXbRT[] = {{0.00f, 0.37f}, {0.20f, 0.21f}, {0.39f, 0.11f}, {0.33f, 0.00f}, {0.61f, 0.04f}, {0.72f, 0.13f}, {0.86f, 0.38f},
                       {0.97f, 0.67f}, {1.00f, 0.86f}, {0.92f, 1.00f}, {0.61f, 0.84f}, {0.33f, 0.65f}, {0.14f, 0.48f}};
constexpr P kXbLT[] = {{1.00f, 0.37f}, {0.80f, 0.21f}, {0.61f, 0.11f}, {0.67f, 0.00f}, {0.39f, 0.04f}, {0.28f, 0.13f}, {0.14f, 0.38f},
                       {0.03f, 0.67f}, {0.00f, 0.86f}, {0.08f, 1.00f}, {0.39f, 0.84f}, {0.67f, 0.65f}, {0.86f, 0.48f}};
// Xbox LB / RB in plan view (research.md:269-270, DP1 FIG. 4 with FIG. 6 and FIG. 2; the row as corrected on review,
// research.md:335): a tapering crescent, the inner end straight, narrowing to a rounded outer tip
constexpr P kXbLB[] = {{1.00f, 0.03f}, {0.57f, 0.00f}, {0.30f, 0.05f}, {0.15f, 0.13f}, {0.00f, 0.22f},
                       {0.05f, 0.46f}, {0.18f, 0.72f}, {0.42f, 0.89f}, {0.77f, 0.99f}, {1.00f, 1.00f}};
constexpr P kXbRB[] = {{0.00f, 0.03f}, {0.43f, 0.00f}, {0.70f, 0.05f}, {0.85f, 0.13f}, {1.00f, 0.22f},
                       {0.95f, 0.46f}, {0.82f, 0.72f}, {0.58f, 0.89f}, {0.23f, 0.99f}, {0.00f, 1.00f}};
// DualSense R2's finger face, the player's view (research.md:279, DP2 FIG. 4 rear, flipped: a rounded rectangle; it replaces
// line 96's P3 outline, whose top was the measuring box's cut); L2 its x -> 1 - x (research.md:280)
constexpr P kPsR2[] = {{0.00f, 0.05f}, {0.22f, 0.00f}, {0.52f, 0.00f}, {0.82f, 0.11f}, {0.96f, 0.27f}, {1.00f, 0.49f},
                       {0.96f, 0.76f}, {0.82f, 0.92f}, {0.52f, 1.00f}, {0.22f, 0.95f}, {0.04f, 0.78f}, {0.00f, 0.49f}};
constexpr P kPsL2[] = {{1.00f, 0.05f}, {0.78f, 0.00f}, {0.48f, 0.00f}, {0.18f, 0.11f}, {0.04f, 0.27f}, {0.00f, 0.49f},
                       {0.04f, 0.76f}, {0.18f, 0.92f}, {0.48f, 1.00f}, {0.78f, 0.95f}, {0.96f, 0.78f}, {1.00f, 0.49f}};
// DualSense L1 / R1 in plan view (research.md:275-276, DP2 FIG. 7): the rear edge straight (against L2), the face side round
constexpr P kPsL1[] = {{0.00f, 0.00f}, {1.00f, 0.00f}, {1.00f, 0.67f}, {0.93f, 0.86f}, {0.81f, 0.95f}, {0.51f, 1.00f}, {0.20f, 0.95f}, {0.07f, 0.81f}, {0.00f, 0.58f}};
constexpr P kPsR1[] = {{1.00f, 0.00f}, {0.00f, 0.00f}, {0.00f, 0.67f}, {0.07f, 0.86f}, {0.19f, 0.95f}, {0.49f, 1.00f}, {0.80f, 0.95f}, {0.93f, 0.81f}, {1.00f, 0.58f}};
// Switch Pro L / R in plan view (research.md:281-282, DP3 FIG. 5): a thin strip; low confidence: the top view shows a strip
// and a wedge toward the face, and which is L (or both) is open
constexpr P kNinL[] = {{0.04f, 0.29f}, {0.97f, 0.00f}, {1.00f, 0.71f}, {0.01f, 1.00f}, {0.00f, 0.64f}};
constexpr P kNinR[] = {{0.96f, 0.29f}, {0.03f, 0.00f}, {0.00f, 0.71f}, {0.99f, 1.00f}, {1.00f, 0.64f}};
// DualSense D-pad keys: the up key (research.md:92, P2 frame 1001); down its y -> 1 - y, left (x, y) -> (y, x), right
// (x, y) -> (1 - y, x) (the four keys one shape turned: research.md:92's long : short 1.2 both ways)
constexpr P kPsUp[] = {{0.05f, 0.00f}, {0.95f, 0.00f}, {1.00f, 0.10f}, {1.00f, 0.55f}, {0.56f, 0.98f}, {0.44f, 0.98f}, {0.00f, 0.55f}, {0.00f, 0.10f}};
constexpr P kPsDown[] = {{0.05f, 1.00f}, {0.95f, 1.00f}, {1.00f, 0.90f}, {1.00f, 0.45f}, {0.56f, 0.02f}, {0.44f, 0.02f}, {0.00f, 0.45f}, {0.00f, 0.90f}};
constexpr P kPsLeft[] = {{0.00f, 0.05f}, {0.00f, 0.95f}, {0.10f, 1.00f}, {0.55f, 1.00f}, {0.98f, 0.56f}, {0.98f, 0.44f}, {0.55f, 0.00f}, {0.10f, 0.00f}};
constexpr P kPsRight[] = {{1.00f, 0.05f}, {1.00f, 0.95f}, {0.90f, 1.00f}, {0.45f, 1.00f}, {0.02f, 0.56f}, {0.02f, 0.44f}, {0.45f, 0.00f}, {0.90f, 0.00f}};
// DualSense touch pad (VIEW's button on a DualSense, glyphs.cpp 519): straight top, its bottom 0.78 of the top's width
// (research.md:94, P2); the bottom edge's curve is not measured: drawn straight
constexpr P kPsPad[] = {{0.00f, 0.00f}, {1.00f, 0.00f}, {0.89f, 1.00f}, {0.11f, 1.00f}};
// Switch Pro ZR / ZL: a trapezoid, top the whole width, bottom 0.5 of it, the outer side running in (research.md:106, N1,
// low confidence); the outer side's curve and the corners' rounding are not measured: drawn straight
constexpr P kNinZR[] = {{0.00f, 0.00f}, {1.00f, 0.00f}, {0.50f, 1.00f}, {0.00f, 1.00f}};
constexpr P kNinZL[] = {{0.00f, 0.00f}, {1.00f, 0.00f}, {1.00f, 1.00f}, {0.50f, 1.00f}};
// Steam Deck D-pad, one piece, arm ends bowed (research.md:113, S1)
constexpr P kDeckPad[] = {{0.34f, 0.03f}, {0.31f, 0.33f}, {0.02f, 0.35f}, {0.04f, 0.65f}, {0.33f, 0.69f}, {0.35f, 0.98f}, {0.65f, 0.97f},
                          {0.65f, 0.69f}, {0.97f, 0.65f}, {0.99f, 0.43f}, {0.97f, 0.35f}, {0.65f, 0.30f}, {0.64f, 0.02f}};
// Steam Deck L1 / L2 in plan view (research.md:116-117, S2; which region is which: inferred, research.md:119); R1 / R2
// their x -> 1 - x
constexpr P kDeckL1[] = {{1.00f, 0.60f}, {0.79f, 0.48f}, {0.60f, 0.00f}, {0.01f, 0.39f}, {0.00f, 0.68f}, {0.09f, 0.99f}, {0.93f, 0.99f}};
constexpr P kDeckR1[] = {{0.00f, 0.60f}, {0.21f, 0.48f}, {0.40f, 0.00f}, {0.99f, 0.39f}, {1.00f, 0.68f}, {0.91f, 0.99f}, {0.07f, 0.99f}};
constexpr P kDeckL2[] = {{0.99f, 0.64f}, {0.74f, 0.07f}, {0.38f, 0.04f}, {0.09f, 0.33f}, {0.00f, 0.99f}, {0.97f, 0.72f}};
constexpr P kDeckR2[] = {{0.01f, 0.64f}, {0.26f, 0.07f}, {0.62f, 0.04f}, {0.91f, 0.33f}, {1.00f, 0.99f}, {0.03f, 0.72f}};
// every pad's trigger in side profile (the maintainer, 6 Dec: "the triggers should probably be re-drawn in the side-profile
// angle, which would be quite legible and possibly allow writing the name of the button inside the outline, as preferred"):
// drawn, not measured; compact (6 Dec, again: "make them somewhat more compact while keeping their unique shapes legible"):
// near a keycap's size - the back and the foot straight, the shoulder rounded, the finger face's hollow on the front, the tip
// curling forward at its foot; its name inside (Painter::Face widens it only as its name needs). The right trigger faces
// right; the left its x -> 1 - x
constexpr P kSideRT[] = {{0.00f, 0.00f}, {0.58f, 0.00f}, {0.78f, 0.05f}, {0.91f, 0.17f}, {0.95f, 0.32f}, {0.86f, 0.46f},
                         {0.80f, 0.60f}, {0.82f, 0.74f}, {0.91f, 0.87f}, {1.00f, 0.97f}, {0.93f, 1.00f}, {0.00f, 1.00f}};
constexpr P kSideLT[] = {{1.00f, 0.00f}, {0.42f, 0.00f}, {0.22f, 0.05f}, {0.09f, 0.17f}, {0.05f, 0.32f}, {0.14f, 0.46f},
                         {0.20f, 0.60f}, {0.18f, 0.74f}, {0.09f, 0.87f}, {0.00f, 0.97f}, {0.07f, 1.00f}, {1.00f, 1.00f}};
constexpr float kSideWh = 1.15f; // (its box's width / height before its name widens it)
// every pad's bumper in plan view, compact (the same words; its name inside; drawn, not measured): a flat bar, its inner end
// square, its outer end tapering to a rounded tip at the top - the bumper's crescent cut short; the right bumper's tip on
// the right, the left's x -> 1 - x
constexpr P kBarRB[] = {{0.00f, 0.00f}, {0.72f, 0.00f}, {0.88f, 0.04f}, {0.97f, 0.14f}, {1.00f, 0.30f},
                        {0.95f, 0.50f}, {0.84f, 0.72f}, {0.68f, 0.90f}, {0.50f, 1.00f}, {0.00f, 1.00f}};
constexpr P kBarLB[] = {{1.00f, 0.00f}, {0.28f, 0.00f}, {0.12f, 0.04f}, {0.03f, 0.14f}, {0.00f, 0.30f},
                        {0.05f, 0.50f}, {0.16f, 0.72f}, {0.32f, 0.90f}, {0.50f, 1.00f}, {1.00f, 1.00f}};
constexpr float kBarWh = 1.5f;
// the mouse's buttons (6 Dec: "give LMB, RMB and even MMB uniquely recognizable shapes that fit they position on the
// mouse"): the left button the shell's left half - its top-left rounded, its inner edge (the right) straight; the right
// button its mirror; the middle one the wheel's slot between them (a stadium, Painter::Face). Drawn, not measured
constexpr P kMouseL[] = {{1.00f, 0.00f}, {1.00f, 1.00f}, {0.06f, 1.00f}, {0.00f, 0.92f}, {0.00f, 0.50f},
                         {0.04f, 0.28f}, {0.14f, 0.12f}, {0.30f, 0.03f}, {0.50f, 0.00f}};
constexpr P kMouseR[] = {{0.00f, 0.00f}, {0.00f, 1.00f}, {0.94f, 1.00f}, {1.00f, 0.92f}, {1.00f, 0.50f},
                         {0.96f, 0.28f}, {0.86f, 0.12f}, {0.70f, 0.03f}, {0.50f, 0.00f}};

#define H2B_PTS(a) a, static_cast<int>(sizeof(a) / sizeof(a[0]))

// glyph ids (glyphs::Id order: A B X Y LB RB LT RT LS RS L3 R3 DU DD DL DR VIEW MENU)
enum : int { kA = 0, kB, kX, kY, kLB, kRB, kLT, kRT, kLS, kRS, kL3, kR3, kDU, kDD, kDL, kDR, kVIEW, kMENU,
             kRP1 = glyphs::RP1, kLP1, kRP2, kLP2, kM1, kM2, kM3, kM4, kM5, kM6 };
// one family's ten extra-button rows, in glyphs::Id's order
#define H2B_EXTRA(fam, rp1, lp1, rp2, lp2, m1, m2, m3, m4, m5, m6)                                                                   \
    {fam, kRP1, rp1, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0}, {fam, kLP1, lp1, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0}, \
    {fam, kRP2, rp2, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0}, {fam, kLP2, lp2, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0}, \
    {fam, kM1, m1, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0},   {fam, kM2, m2, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0},   \
    {fam, kM3, m3, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0},   {fam, kM4, m4, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0},   \
    {fam, kM5, m5, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0},   {fam, kM6, m6, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkWord, 0},

// the DualSense's four D-pad keys, each its own outline (research.md:92, P2 frame 1001; w/h calibrated): the pieces of its
// D-pad (kFormKeys) and of the pad mark (Painter::PadMark), laid out by PsKeyBoxes
constexpr ButtonRow kPsKeys[4] = {
    {kPadPlayStation, kDU, nullptr, kFormPoly, 0.83f, H2B_PTS(kPsUp), 0, 0, 0, kMarkKeyLit, 0},
    {kPadPlayStation, kDD, nullptr, kFormPoly, 0.83f, H2B_PTS(kPsDown), 0, 0, 0, kMarkKeyLit, 1},
    {kPadPlayStation, kDL, nullptr, kFormPoly, 1.23f, H2B_PTS(kPsLeft), 0, 0, 0, kMarkKeyLit, 2},
    {kPadPlayStation, kDR, nullptr, kFormPoly, 1.23f, H2B_PTS(kPsRight), 0, 0, 0, kMarkKeyLit, 3},
};
// the whole D-pad's box, width / height: the keys' layout below, (2 x (kPsSideTip + kPsSideW)) / (2 x (kPsKeyTip + kPsKeyH))
constexpr float kPsPadWh = 1.000f / 0.976f;

// the rows, each with the line its numbers come from; seen from the front, but the bumpers (plan view) and the triggers (side
// profile), drawn at the maintainer's word of 6 Dec in place of the measured outline the row names
// clang-format off
constexpr ButtonRow kRows[] = {
    // ---- Xbox Wireless Controller (Series X|S): research.md:78-86
    {kPadXbox, kA, L"A", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:81 (X2 front.jpg: A 91 px)
    {kPadXbox, kB, L"B", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:81 (X2)
    {kPadXbox, kX, L"X", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:81 (X2)
    {kPadXbox, kY, L"Y", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:81 (X2)
    {kPadXbox, kLB, L"LB", kFormPoly, kBarWh, H2B_PTS(kBarLB), 0, 0, 0, kMarkWord, 0}, // (was kXbLB, research.md:269)
    {kPadXbox, kRB, L"RB", kFormPoly, kBarWh, H2B_PTS(kBarRB), 0, 0, 0, kMarkWord, 0}, // (was kXbRB, research.md:270)
    {kPadXbox, kLT, L"LT", kFormPoly, kSideWh, H2B_PTS(kSideLT), 0, 0, 0, kMarkWord, 0}, // (was kXbLT, research.md:274)
    {kPadXbox, kRT, L"RT", kFormPoly, kSideWh, H2B_PTS(kSideRT), 0, 0, 0, kMarkWord, 0}, // (was kXbRT, research.md:273)
    {kPadXbox, kLS, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:83 (X2); the cap's letter glyphs.cpp:466
    {kPadXbox, kRS, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:83 (X2)
    {kPadXbox, kL3, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:83 (X2: a press is the same outline)
    {kPadXbox, kR3, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:83 (X2)
    {kPadXbox, kDU, nullptr, kFormCross, 1, nullptr, 0, 0.375f, 0.05f, 1.09f, kMarkArmLit, 0}, // research.md:84 (X6 face-on: cross 585 x 590 px, arms 220, dish 640)
    {kPadXbox, kDD, nullptr, kFormCross, 1, nullptr, 0, 0.375f, 0.05f, 1.09f, kMarkArmLit, 1}, // research.md:84 (X6)
    {kPadXbox, kDL, nullptr, kFormCross, 1, nullptr, 0, 0.375f, 0.05f, 1.09f, kMarkArmLit, 2}, // research.md:84 (X6)
    {kPadXbox, kDR, nullptr, kFormCross, 1, nullptr, 0, 0.375f, 0.05f, 1.09f, kMarkArmLit, 3}, // research.md:84 (X6)
    {kPadXbox, kVIEW, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkView, 0}, // research.md:82 (X2: 58 px, 0.64 of a face button); mark glyphs.cpp:521-526
    {kPadXbox, kMENU, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkMenu, 0}, // research.md:82 (X2); mark glyphs.cpp:510-513
    // ---- DualSense (PS5): research.md:88-97
    {kPadPlayStation, kA, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkPsCross, 0}, // research.md:91 (P2 frame 1001); mark glyphs.cpp:271-273
    {kPadPlayStation, kB, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkPsCircle, 0}, // research.md:91 (P2); mark glyphs.cpp:274-275
    {kPadPlayStation, kX, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkPsSquare, 0}, // research.md:91 (P2); mark glyphs.cpp:276-280
    {kPadPlayStation, kY, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkPsTriangle, 0}, // research.md:91 (P2 triangle 502 x 471 px); mark glyphs.cpp:281-285
    {kPadPlayStation, kLB, L"L1", kFormPoly, kBarWh, H2B_PTS(kBarLB), 0, 0, 0, kMarkWord, 0}, // (was kPsL1, research.md:275)
    {kPadPlayStation, kRB, L"R1", kFormPoly, kBarWh, H2B_PTS(kBarRB), 0, 0, 0, kMarkWord, 0}, // (was kPsR1, research.md:276)
    {kPadPlayStation, kLT, L"L2", kFormPoly, kSideWh, H2B_PTS(kSideLT), 0, 0, 0, kMarkWord, 0}, // (was kPsL2, research.md:280)
    {kPadPlayStation, kRT, L"R2", kFormPoly, kSideWh, H2B_PTS(kSideRT), 0, 0, 0, kMarkWord, 0}, // (was kPsR2, research.md:279)
    {kPadPlayStation, kLS, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:95 (P2)
    {kPadPlayStation, kRS, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:95 (P2)
    {kPadPlayStation, kL3, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:95 (P2)
    {kPadPlayStation, kR3, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:95 (P2)
    // (the D-pad whole, its four keys, the direction's lit: the maintainer, OW 2580 "each vendor's controller gets its real dpad
    // look" - research.md:92 the keys, section 11 their layout; was the lone key)
    {kPadPlayStation, kDU, nullptr, kFormKeys, kPsPadWh, nullptr, 0, 0, 0, 0, kMarkKeyLit, 0},
    {kPadPlayStation, kDD, nullptr, kFormKeys, kPsPadWh, nullptr, 0, 0, 0, 0, kMarkKeyLit, 1},
    {kPadPlayStation, kDL, nullptr, kFormKeys, kPsPadWh, nullptr, 0, 0, 0, 0, kMarkKeyLit, 2},
    {kPadPlayStation, kDR, nullptr, kFormKeys, kPsPadWh, nullptr, 0, 0, 0, 0, kMarkKeyLit, 3},
    {kPadPlayStation, kVIEW, nullptr, kFormPoly, 2.07f, H2B_PTS(kPsPad), 0, 0, 0, kMarkNone, 0}, // research.md:94 (P2 touch pad 1000 x 451 px, w/h 2.07 calibrated; bottom curve not measured)
    {kPadPlayStation, kMENU, nullptr, kFormStadium, 0.65f, nullptr, 0, 0, 0, 0, kMarkMenu, 0}, // research.md:93 (P2: Options, w/h 0.65 calibrated; its ~10 deg tilt not drawn); mark glyphs.cpp:510
    // ---- Switch Pro Controller: research.md:99-107 (the face letters positional: south B, glyphs.cpp:289)
    {kPadNintendo, kA, L"B", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:102 (N2 proCon01.jpg); letters glyphs.cpp:289
    {kPadNintendo, kB, L"A", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:102 (N2)
    {kPadNintendo, kX, L"Y", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:102 (N2)
    {kPadNintendo, kY, L"X", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:102 (N2)
    {kPadNintendo, kLB, L"L", kFormPoly, kBarWh, H2B_PTS(kBarLB), 0, 0, 0, kMarkWord, 0}, // (was kNinL, research.md:281)
    {kPadNintendo, kRB, L"R", kFormPoly, kBarWh, H2B_PTS(kBarRB), 0, 0, 0, kMarkWord, 0}, // (was kNinR, research.md:282)
    {kPadNintendo, kLT, L"ZL", kFormPoly, kSideWh, H2B_PTS(kSideLT), 0, 0, 0, kMarkWord, 0}, // (was kNinZL, research.md:106)
    {kPadNintendo, kRT, L"ZR", kFormPoly, kSideWh, H2B_PTS(kSideRT), 0, 0, 0, kMarkWord, 0}, // (was kNinZR, research.md:106)
    {kPadNintendo, kLS, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:105 (N2)
    {kPadNintendo, kRS, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:105 (N2)
    {kPadNintendo, kL3, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:105 (N2)
    {kPadNintendo, kR3, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:105 (N2)
    {kPadNintendo, kDU, nullptr, kFormCross, 1, nullptr, 0, 0.33f, 0.08f, 0, kMarkArmLit, 0}, // research.md:103 (N2: arm ~0.33 of the span, ends ~0.08)
    {kPadNintendo, kDD, nullptr, kFormCross, 1, nullptr, 0, 0.33f, 0.08f, 0, kMarkArmLit, 1}, // research.md:103 (N2)
    {kPadNintendo, kDL, nullptr, kFormCross, 1, nullptr, 0, 0.33f, 0.08f, 0, kMarkArmLit, 2}, // research.md:103 (N2)
    {kPadNintendo, kDR, nullptr, kFormCross, 1, nullptr, 0, 0.33f, 0.08f, 0, kMarkArmLit, 3}, // research.md:103 (N2)
    {kPadNintendo, kVIEW, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkMinus, 0}, // research.md:104 (N2: the - button); mark glyphs.cpp:507
    {kPadNintendo, kMENU, nullptr, kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkPlus, 0}, // research.md:104 (N2: the + button); mark glyphs.cpp:507
    // ---- Steam Deck: research.md:109-121 (S1 / S2 Valve's tech-spec drawings, 5.63 px/mm)
    {kPadSteam, kA, L"A", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:112 (S1: 8.9 mm)
    {kPadSteam, kB, L"B", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:112 (S1)
    {kPadSteam, kX, L"X", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:112 (S1)
    {kPadSteam, kY, L"Y", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:112 (S1)
    {kPadSteam, kLB, L"L1", kFormPoly, kBarWh, H2B_PTS(kBarLB), 0, 0, 0, kMarkWord, 0}, // (was kDeckL1, research.md:116)
    {kPadSteam, kRB, L"R1", kFormPoly, kBarWh, H2B_PTS(kBarRB), 0, 0, 0, kMarkWord, 0}, // (was kDeckR1, research.md:116)
    {kPadSteam, kLT, L"L2", kFormPoly, kSideWh, H2B_PTS(kSideLT), 0, 0, 0, kMarkWord, 0}, // (was kDeckL2, research.md:117)
    {kPadSteam, kRT, L"R2", kFormPoly, kSideWh, H2B_PTS(kSideRT), 0, 0, 0, kMarkWord, 0}, // (was kDeckR2, research.md:117)
    {kPadSteam, kLS, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:115 (S1: cap 14.0 mm)
    {kPadSteam, kRS, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:115 (S1)
    {kPadSteam, kL3, L"L", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:115 (S1)
    {kPadSteam, kR3, L"R", kFormCircle, 1, nullptr, 0, 0, 0, 0, kMarkWord, 0}, // research.md:115 (S1)
    {kPadSteam, kDU, nullptr, kFormPoly, 1, H2B_PTS(kDeckPad), 0.31f, 0, 0, kMarkArmLit, 0}, // research.md:113 (S1: 22.6 mm, arm 7.0 mm)
    {kPadSteam, kDD, nullptr, kFormPoly, 1, H2B_PTS(kDeckPad), 0.31f, 0, 0, kMarkArmLit, 1}, // research.md:113 (S1)
    {kPadSteam, kDL, nullptr, kFormPoly, 1, H2B_PTS(kDeckPad), 0.31f, 0, 0, kMarkArmLit, 2}, // research.md:113 (S1)
    {kPadSteam, kDR, nullptr, kFormPoly, 1, H2B_PTS(kDeckPad), 0.31f, 0, 0, kMarkArmLit, 3}, // research.md:113 (S1)
    // (View / Menu at the chip's height, a stadium 1.6 wide: the maintainer, OW 2563 "Let's go back to their original size,
    // but narrower" - the 2.40 of the Deck's own stadium (research.md:114) read 2.4 face buttons wide, a player's words passed on
    // in OW 2548 "much wider in your UI than actual hardware"; at the Deck's true size, as wide as A and under half its height
    // (S1 measured anew, .flvibed\lane_scratch\glyphs\steam_controller.md section 1), their marks blurred at 1280 x 800)
    {kPadSteam, kVIEW, nullptr, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkView, 0}, // OW 2563; mark glyphs.cpp:521-526
    {kPadSteam, kMENU, nullptr, kFormStadium, 1.6f, nullptr, 0, 0, 0, 0, kMarkMenu, 0}, // OW 2563; mark glyphs.cpp:510-513
    // ---- the extra buttons (glyphs.h RP1 .. M6: SDL's paddles and misc buttons, any pad that has them; OW 2568): a stadium
    // with a word, its shape not measured (no maker's drawing read yet). Words: the examples SDL_gamepad.h:171-175 gives (Elite
    // P1-P4, Steam R4 L4 R5 L5, MISC1 Share / mic / capture / QAM), the Triton's misc3-6 by SDL_gamepad.c:1259 (stick touch,
    // grips); the PlayStation paddles borrow the Elite's P numbers (the Edge's own: LB / RB back buttons, Fn - PROPOSAL).
    // Every one at the stadium's fixed width (FixedWidth); the short words PROPOSAL (21 Dec; four letters at most: SHARE at
    // half size still overran the stadium at 1280 x 800): SHR the Xbox Share, CAP the Switch's capture, LS.T / RS.T a stick's
    // touch (LS / RS: the sticks' own names; never LT / RT, the triggers'), L.GR / R.GR a grip
    H2B_EXTRA(kPadXbox, L"P1", L"P3", L"P2", L"P4", L"SHR", L"M2", L"M3", L"M4", L"M5", L"M6")
    H2B_EXTRA(kPadPlayStation, L"P1", L"P3", L"P2", L"P4", L"MIC", L"M2", L"M3", L"M4", L"M5", L"M6")
    H2B_EXTRA(kPadNintendo, L"P1", L"P3", L"P2", L"P4", L"CAP", L"M2", L"M3", L"M4", L"M5", L"M6")
    H2B_EXTRA(kPadSteam, L"R4", L"L4", L"R5", L"L5", L"QAM", L"M2", L"LS.T", L"RS.T", L"L.GR", L"R.GR")
};
// clang-format on
#undef H2B_PTS
#undef H2B_EXTRA
// The DualSense's four D-pad keys laid out (research.md:339-345, section 11, P2 frame 1001 read on a grid, 5 Dec 2026 step 2): in
// units of the pad's span across (430 px), the up / down key 0.354 wide and 0.426 tall with its tip 0.062 from the middle,
// the left / right key 0.426 wide and 0.347 tall with its tip 0.074 from the middle (heights calibrated by 1.066); each key's
// arrow (its embossed mark) a triangle in its box, the up key's (0.40, 0.27) (0.60, 0.27) (0.50, 0.19)
constexpr float kPsKeyW = 0.354f, kPsKeyH = 0.426f, kPsKeyTip = 0.062f, kPsSideW = 0.426f, kPsSideH = 0.347f, kPsSideTip = 0.074f;
constexpr P kPsArrow[4][3] = {{{0.40f, 0.27f}, {0.60f, 0.27f}, {0.50f, 0.19f}},
                              {{0.40f, 0.73f}, {0.60f, 0.73f}, {0.50f, 0.81f}},
                              {{0.27f, 0.40f}, {0.27f, 0.60f}, {0.19f, 0.50f}},
                              {{0.73f, 0.40f}, {0.73f, 0.60f}, {0.81f, 0.50f}}};
static_assert(kPsPadWh > 0.99f * (kPsSideTip + kPsSideW) / (kPsKeyTip + kPsKeyH) && kPsPadWh < 1.01f * (kPsSideTip + kPsSideW) / (kPsKeyTip + kPsKeyH),
              "the D-pad's box is its keys' layout");
// the four keys' boxes (up, down, left, right: kPsKeys' order) of a D-pad of span S (the pad's span across) centred at cx, cy
inline void PsKeyBoxes(float cx, float cy, float S, float bx[4], float by[4], float bw[4], float bh[4])
{
    const float x[4] = {cx - kPsKeyW * S / 2, cx - kPsKeyW * S / 2, cx - (kPsSideTip + kPsSideW) * S, cx + kPsSideTip * S};
    const float y[4] = {cy - (kPsKeyTip + kPsKeyH) * S, cy + kPsKeyTip * S, cy - kPsSideH * S / 2, cy - kPsSideH * S / 2};
    const float w[4] = {kPsKeyW * S, kPsKeyW * S, kPsSideW * S, kPsSideW * S}, h[4] = {kPsKeyH * S, kPsKeyH * S, kPsSideH * S, kPsSideH * S};
    for (int d = 0; d < 4; ++d)
        bx[d] = x[d], by[d] = y[d], bw[d] = w[d], bh[d] = h[d];
}
// ... the keys in a box x0, y0, w, h (kFormKeys): the largest span that fits, centred
inline void PsKeyBoxesIn(float x0, float y0, float w, float h, float bx[4], float by[4], float bw[4], float bh[4])
{
    const float S = std::min(w / (2 * (kPsSideTip + kPsSideW)), h / (2 * (kPsKeyTip + kPsKeyH)));
    PsKeyBoxes(x0 + w / 2, y0 + h / 2, S, bx, by, bw, bh);
}
constexpr int kRowCount =static_cast<int>(sizeof(kRows) / sizeof(kRows[0]));
static_assert(kRowCount == 4 * (glyphs::kAllCount - 1), "a row for every pad family's every button (the 18, then the extra ten)");

// the keycap: 1 u is one key pitch (research.md:124, K1); the cap's corner 0.1 of its height (research.md:128, from memory:
// not read on a page); the widths ANSI's (research.md:126, K3: Esc 1, Tab 1.5, left Shift 2.25, Ctrl / Alt 1.25, Enter 2.25,
// Backspace 2, Space 6.25 (K1 agrees); letters, digits, F-keys and arrows 1 u (research.md:128, from memory)
constexpr float kKeycapRound = 0.1f;
inline float KeycapUnits(const std::wstring& k)
{
    struct W
    {
        const wchar_t* name;
        float u;
    };
    static constexpr W kW[] = {{L"SPACE", 6.25f}, {L"TAB", 1.5f}, {L"ENTER", 2.25f}, {L"BKSP", 2.0f}, {L"ESC", 1.0f},
                               {L"SHIFT", 2.25f}, {L"CTRL", 1.25f}, {L"ALT", 1.25f}};
    for (const W& w : kW)
        if (k == w.name)
            return w.u;
    return 1.0f;
}
} // namespace buttons

// The one rule of a chip whose width never follows its word (Painter::Face): an extra button's (glyphs::RP1 .. M6). It keeps
// its row's width (hh x wh, the 1.6 stadium), its word set smaller to fit, so a long name never widens a slot (OW 1984-1986).
inline bool FixedWidth(const ButtonRow& r) { return r.set != kSetKeys && r.id >= glyphs::COUNT; }
// the row of a pad family's button; null: no such family or id
inline const ButtonRow* PadButton(int family, int id)
{
    for (const ButtonRow& r : buttons::kRows)
        if (r.set == family && r.id == id)
            return &r;
    return nullptr;
}

// ---- A PAD BUTTON IS ALWAYS ITS ICON (the maintainer, OW 2573-2574: "dpad left and dpad right MUST always appear as their
// appropriate icon", never "DL" / "DR" in a keyboard key's shape): a binding with a glyph takes its family's row whatever
// FrameIn::buttons says and whether or not the family was read; the family unread (or not one of the four), the glyphs' own
// first one, the Xbox pad (core\ui\glyphs.cpp g_current's start; h2_keylist.cpp's). The game reads the family every frame
// (h2_reads.cpp glyphs::Current), so the default stands only in a model that holds none (a bench scene). Never a word: the
// guard is Painter::padWords (a keycap whose word is a pad button's name, counted), judged on every bench decision scene of a
// pad (tools\bench\flight\draw.cpp Judged)
namespace buttons
{
// the pad buttons' names in glyphs::Id order (core\ui\glyphs.cpp's kNames): only what Painter::padWords knows them by
constexpr const wchar_t* kGlyphWords[] = {L"A",  L"B",  L"X",  L"Y",  L"LB", L"RB", L"LT", L"RT",   L"LS",
                                          L"RS", L"L3", L"R3", L"DU", L"DD", L"DL", L"DR", L"VIEW", L"MENU"};
static_assert(sizeof(kGlyphWords) / sizeof(kGlyphWords[0]) == 18, "a name for every glyph id");
} // namespace buttons
inline int PadFamilyOr(const Fact<int>& family) { return family.Has() && family.v >= 0 && family.v < kPadFamilies ? family.v : kPadXbox; }
// a word that names pad buttons ("LB", "DL", "LB+DL": every part, split at '+', one of kGlyphWords): what a keycap must never say
// on a pad (Painter::padWords)
inline bool PadWord(const std::wstring& s)
{
    if (s.empty())
        return false;
    for (size_t at = 0; at <= s.size();)
    {
        const size_t plus = s.find(L'+', at), len = (plus == std::wstring::npos ? s.size() : plus) - at;
        bool named = false;
        for (const wchar_t* w : buttons::kGlyphWords) // (in place: no copy, a chip's every draw asks)
            named = named || s.compare(at, len, w) == 0;
        if (!named)
            return false;
        if (plus == std::wstring::npos)
            break;
        at = plus + 1;
    }
    return true;
}
// its maker's colour (0xRRGGBB; 0: none - a key, a shoulder, a stick, the D-pad, a family whose maker draws its buttons
// plain): core\ui\glyphs.h's one table, which the older HUD and the menus read too (its shades' sources:
// docs\design\controller.md)
static_assert(kPadXbox == static_cast<int>(glyphs::Family::Xbox) && kPadPlayStation == static_cast<int>(glyphs::Family::PlayStation) &&
                  kPadNintendo == static_cast<int>(glyphs::Family::Nintendo) && kPadSteam == static_cast<int>(glyphs::Family::Steam),
              "the rows' families are the glyphs' (h2_model.h PadFamily)");
static_assert(static_cast<int>(buttons::kA) == glyphs::A && static_cast<int>(buttons::kB) == glyphs::B && static_cast<int>(buttons::kX) == glyphs::X &&
                  static_cast<int>(buttons::kY) == glyphs::Y,
              "the rows' face buttons are the glyphs'");
inline uint32_t ButtonRgb(const ButtonRow& r)
{
    return r.set == kSetKeys || r.id < 0 ? 0 : glyphs::OutlineRgb(static_cast<glyphs::Family>(r.set), static_cast<glyphs::Id>(r.id));
}

// A chip's face: one cap, or a chord's caps side by side ("SHIFT+K": two keycaps), each with its word
struct ButtonFace
{
    static constexpr int kMax = 3;
    ButtonRow cap[kMax] = {};
    std::wstring word[kMax];
    int n = 0;
};
// a pad button's face (glyph id `id`, glyphs::Id order) in the family PadFamilyOr says; false: no such id
inline bool PadFace(int id, const Fact<int>& family, ButtonFace& out)
{
    out = ButtonFace();
    const ButtonRow* r = PadButton(PadFamilyOr(family), id);
    if (!r)
        return false;
    out.cap[0] = *r, out.word[0] = r->word ? r->word : L"", out.n = 1;
    return true;
}
// The face a binding's chip takes (false: today's chip). A pad button always by its family's row (PadFace: the family
// unread, the Xbox pad's - never a keycap's word, OW 2573); a key only with the family known (Input::family: a model without
// it is today's), by its keycaps (a chord split at '+'); the mouse buttons by their place on the mouse (LMB RMB MMB: no
// maker's shape, research.md:131 - drawn, kMouseL / kMouseR / a stadium; the maintainer, 6 Dec); anything else: false.
inline bool FaceOf(const Binding& b, const Fact<int>& family, ButtonFace& out)
{
    out = ButtonFace();
    if (b.glyph.Has())
        return PadFace(b.glyph.v, family, out);
    if (!family.Has() || family.v < 0 || family.v >= kPadFamilies)
        return false;
    if (!b.key.Has() || b.key.v.empty())
        return false;
    std::wstring k;
    for (wchar_t c : b.key.v)
        k += (c >= L'a' && c <= L'z') ? static_cast<wchar_t>(c - 32) : c;
    size_t at = 0;
    while (at <= k.size())
    {
        size_t plus = k.find(L'+', at);
        if (plus == at && at + 1 == k.size()) // (the '+' key itself: "SHIFT++")
            plus = std::wstring::npos;
        const std::wstring part = k.substr(at, plus == std::wstring::npos ? std::wstring::npos : plus - at);
        if (part.empty() || out.n == ButtonFace::kMax)
            return out = ButtonFace(), false;
        ButtonRow& r = out.cap[out.n];
        if (part == L"LMB" || part == L"RMB") // (the mouse shell's half: kMouseL / kMouseR)
            r = ButtonRow{kSetKeys, -1, nullptr, kFormPoly, 1.25f, part == L"LMB" ? buttons::kMouseL : buttons::kMouseR,
                          static_cast<int>(sizeof(buttons::kMouseL) / sizeof(buttons::kMouseL[0])), 0, 0, 0, kMarkWord, 0};
        else if (part == L"MMB") // (the wheel's slot: a stadium)
            r = ButtonRow{kSetKeys, -1, nullptr, kFormStadium, 1.0f, nullptr, 0, 0, 0, 0, kMarkWord, 0};
        else
            r = ButtonRow{kSetKeys, -1, nullptr, kFormKeycap, buttons::KeycapUnits(part), nullptr, 0, 0, buttons::kKeycapRound, 0, kMarkWord, 0};
        out.word[out.n++] = part;
        if (plus == std::wstring::npos)
            break;
        at = plus + 1;
    }
    return out.n > 0;
}
// THE ONE DECISION every key chip of HUD 2 takes (h2_edges.cpp Chip, h2_lb.cpp Chip1 / BindChip, h2_panels.cpp ButtonChip):
// a pad button its face always; a key or a mouse button its own shape only with `shapes` (FrameIn::buttons: the game's and
// flbench core's always) - false: today's chip, the key's word
inline bool ChipFace(bool shapes, const Binding& b, const Fact<int>& family, ButtonFace& out)
{
    if (b.glyph.Has())
        return PadFace(b.glyph.v, family, out);
    return shapes ? FaceOf(b, family, out) : (out = ButtonFace(), false);
}
// two pad buttons pressed together (LB + RB: h2_lb.cpp LbShoulderChip), side by side; false: an id with no row
inline bool PadPairFace(int a, int b, const Fact<int>& family, ButtonFace& out)
{
    ButtonFace one, two;
    if (!PadFace(a, family, one) || !PadFace(b, family, two))
        return out = ButtonFace(), false;
    out = one;
    out.cap[1] = two.cap[0], out.word[1] = two.word[0], out.n = 2;
    return true;
}

// How many pieces a round part of radius `r` px over `sweep` radians is drawn in: pieces of about `seg` px, but no more than
// keep every chord within kArcStray px of the true arc - a piece's length alone made a chip's circle 48 pieces at 3840 x 2160
// where 24 stray under a quarter pixel, and every piece is a quad in each of a chip's six strips (12 Dec 2026: a docked page's
// seven chips, 10,338 vertices at 4K)
constexpr float kArcStray = 0.25f;
inline int ArcPieces(float r, float sweep, float seg)
{
    const float bySeg = std::ceil(sweep * r / std::max(1.0f, seg));
    const float c = 1 - kArcStray / std::max(r, kArcStray);
    const float byStray = c > 0 ? std::ceil(sweep / (2 * std::acos(c))) : 1.0f;
    return static_cast<int>(std::min(bySeg, byStray));
}
inline void ButtonArc(std::vector<P>& o, float cx, float cy, float r, float a0, float a1, float seg)
{
    const int n = std::max(3, std::min(16, ArcPieces(r, std::fabs(a1 - a0), seg)));
    for (int i = 0; i <= n; ++i)
    {
        const float a = a0 + (a1 - a0) * i / n;
        o.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
    }
}
// a cross (one-piece D-pad) of span s centred at cx, cy: arms `arm` x s wide, outer corners rounded `rnd` x s (clockwise
// from the up arm's top-left)
inline std::vector<P> ButtonCross(float cx, float cy, float s, float arm, float rnd, float seg)
{
    const float h = s / 2, t = arm * s / 2, r = std::min(rnd * s, t * 0.95f);
    const float pi = 3.14159265f;
    std::vector<P> o;
    // up arm's end
    ButtonArc(o, cx - t + r, cy - h + r, r, pi, 1.5f * pi, seg);
    ButtonArc(o, cx + t - r, cy - h + r, r, 1.5f * pi, 2 * pi, seg);
    o.push_back({cx + t, cy - t});
    ButtonArc(o, cx + h - r, cy - t + r, r, 1.5f * pi, 2 * pi, seg);
    ButtonArc(o, cx + h - r, cy + t - r, r, 0, 0.5f * pi, seg);
    o.push_back({cx + t, cy + t});
    ButtonArc(o, cx + t - r, cy + h - r, r, 0, 0.5f * pi, seg);
    ButtonArc(o, cx - t + r, cy + h - r, r, 0.5f * pi, pi, seg);
    o.push_back({cx - t, cy + t});
    ButtonArc(o, cx - h + r, cy + t - r, r, 0.5f * pi, pi, seg);
    ButtonArc(o, cx - h + r, cy - t + r, r, pi, 1.5f * pi, seg);
    o.push_back({cx - t, cy - t});
    return o;
}
inline std::vector<P> ButtonHull(std::vector<P> o); // (below)
// ---- the outline in a box (x0, y0, w, h px): round parts in pieces of about `seg` px (at least 3 a quarter)
inline std::vector<P> ButtonOutline(const ButtonRow& r, float x0, float y0, float w, float h, float seg)
{
    if (r.form == kFormKeys) // (the four keys' hull: the glow's and the measures' outline; Painter::FaceCap draws each key)
    {
        float bx[4], by[4], bw[4], bh[4];
        buttons::PsKeyBoxesIn(x0, y0, w, h, bx, by, bw, bh);
        std::vector<P> all;
        for (int d = 0; d < 4; ++d)
            for (int i = 0; i < buttons::kPsKeys[d].n; ++i)
                all.push_back({bx[d] + buttons::kPsKeys[d].pts[i].x * bw[d], by[d] + buttons::kPsKeys[d].pts[i].y * bh[d]});
        return ButtonHull(all);
    }
    const float pi = 3.14159265f;
    std::vector<P> o;
    switch (r.form)
    {
    case kFormCircle:
    {
        const float rr = std::min(w, h) / 2;
        const int n = std::max(12, std::min(48, ArcPieces(rr, 2 * pi, seg)));
        for (int i = 0; i < n; ++i)
            o.push_back({x0 + w / 2 + rr * std::cos(-pi / 2 + 2 * pi * i / n), y0 + h / 2 + rr * std::sin(-pi / 2 + 2 * pi * i / n)});
        break;
    }
    case kFormStadium:
        if (w >= h)
        {
            const float rr = h / 2;
            ButtonArc(o, x0 + w - rr, y0 + rr, rr, -pi / 2, pi / 2, seg);
            ButtonArc(o, x0 + rr, y0 + rr, rr, pi / 2, 1.5f * pi, seg);
        }
        else
        {
            const float rr = w / 2;
            ButtonArc(o, x0 + rr, y0 + rr, rr, pi, 2 * pi, seg);
            ButtonArc(o, x0 + rr, y0 + h - rr, rr, 0, pi, seg);
        }
        break;
    case kFormKeycap:
    {
        const float rr = r.round * h;
        ButtonArc(o, x0 + rr, y0 + rr, rr, pi, 1.5f * pi, seg);
        ButtonArc(o, x0 + w - rr, y0 + rr, rr, 1.5f * pi, 2 * pi, seg);
        ButtonArc(o, x0 + w - rr, y0 + h - rr, rr, 0, 0.5f * pi, seg);
        ButtonArc(o, x0 + rr, y0 + h - rr, rr, 0.5f * pi, pi, seg);
        break;
    }
    case kFormCross:
    {
        const float span = std::min(w, h) / (r.dish > 1 ? r.dish : 1);
        o = ButtonCross(x0 + w / 2, y0 + h / 2, span, r.arm, r.round, seg);
        break;
    }
    case kFormPoly:
        for (int i = 0; i < r.n; ++i)
            o.push_back({x0 + r.pts[i].x * w, y0 + r.pts[i].y * h});
        break;
    default:
        break;
    }
    return o;
}
inline bool ButtonConvex(const std::vector<P>& o); // (below)
// a D-pad direction's lit arm (convex) for kMarkArmLit, in the same box: the arm from its end to the middle square
inline std::vector<P> ButtonArm(const ButtonRow& r, float x0, float y0, float w, float h)
{
    const float span = std::min(w, h) / (r.form == kFormCross && r.dish > 1 ? r.dish : 1);
    const float cx = x0 + w / 2, cy = y0 + h / 2, s = span / 2, t = r.arm * span / 2;
    std::vector<P> square;
    switch (r.lit)
    {
    case 0: square = {{cx - t, cy - s}, {cx + t, cy - s}, {cx + t, cy - t}, {cx - t, cy - t}}; break;
    case 1: square = {{cx - t, cy + t}, {cx + t, cy + t}, {cx + t, cy + s}, {cx - t, cy + s}}; break;
    case 2: square = {{cx - s, cy - t}, {cx - t, cy - t}, {cx - t, cy + t}, {cx - s, cy + t}}; break;
    default: square = {{cx + t, cy - t}, {cx + s, cy - t}, {cx + s, cy + t}, {cx + t, cy + t}}; break;
    }
    // the arm's own end (its rounded corners, the Deck's bow): the outline's run beyond the middle square, closed across
    // the square's edge; the square itself if that is not one convex piece
    const std::vector<P> o = ButtonOutline(r, x0, y0, w, h, 3);
    const size_t n = o.size();
    auto depth = [&](const P& p) { return r.lit == 0 ? cy - p.y : r.lit == 1 ? p.y - cy : r.lit == 2 ? cx - p.x : p.x - cx; };
    auto across = [&](const P& p) { return r.lit < 2 ? p.x - cx : p.y - cy; };
    auto keep = [&](size_t i) { return depth(o[i % n]) >= t - 0.05f * span && std::fabs(across(o[i % n])) <= t + 0.05f * span; };
    size_t first = n;
    for (size_t i = 0; i < n && first == n; ++i)
        if (keep(i) && !keep(i + n - 1))
            first = i;
    if (n < 3 || first == n)
        return square;
    std::vector<P> arm;
    for (size_t i = first; keep(i) && arm.size() < n; ++i)
        arm.push_back(o[i % n]);
    if (arm.size() < 2)
        return square;
    auto at = [&](float a, float d) { return r.lit == 0 ? P{cx + a, cy - d} : r.lit == 1 ? P{cx + a, cy + d} : r.lit == 2 ? P{cx - d, cy + a} : P{cx + d, cy + a}; };
    const float side = across(arm.back()) > 0 ? 1.0f : -1.0f;
    auto add = [&](const P& q) { // (a cross's own inner corner is already in the run)
        if (std::fabs(q.x - arm.back().x) + std::fabs(q.y - arm.back().y) > 1e-3f && std::fabs(q.x - arm.front().x) + std::fabs(q.y - arm.front().y) > 1e-3f)
            arm.push_back(q);
    };
    add(at(side * t, t));
    add(at(-side * t, t));
    return arm.size() >= 3 && ButtonConvex(arm) ? arm : square;
}
// the outline cut into convex parts for filling: itself when convex, else triangles (ear clipping)
inline bool ButtonConvex(const std::vector<P>& o)
{
    const size_t n = o.size();
    int sign = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const P a = o[i], b = o[(i + 1) % n], c = o[(i + 2) % n];
        const float z = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
        if (std::fabs(z) < 1e-6f)
            continue;
        const int s = z > 0 ? 1 : -1;
        if (sign && s != sign)
            return false;
        sign = s;
    }
    return true;
}
inline std::vector<std::vector<P>> ButtonParts(const std::vector<P>& o)
{
    std::vector<std::vector<P>> parts;
    if (o.size() < 3)
        return parts;
    if (ButtonConvex(o))
        return parts.push_back(o), parts;
    std::vector<P> v = o;
    float area = 0;
    for (size_t i = 0; i < v.size(); ++i)
        area += v[i].x * v[(i + 1) % v.size()].y - v[(i + 1) % v.size()].x * v[i].y;
    const float dir = area > 0 ? 1.0f : -1.0f;
    auto cross = [](P a, P b, P c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    int guard = 0;
    while (v.size() > 3 && guard++ < 4096)
    {
        bool cut = false;
        for (size_t i = 0; i < v.size() && !cut; ++i)
        {
            const size_t ip = (i + v.size() - 1) % v.size(), in = (i + 1) % v.size();
            const P a = v[ip], b = v[i], c = v[in];
            if (cross(a, b, c) * dir <= 0)
                continue;
            bool inside = false;
            for (size_t j = 0; j < v.size() && !inside; ++j)
            {
                if (j == ip || j == i || j == in)
                    continue;
                const P q = v[j];
                inside = cross(a, b, q) * dir >= 0 && cross(b, c, q) * dir >= 0 && cross(c, a, q) * dir >= 0;
            }
            if (inside)
                continue;
            parts.push_back({a, b, c});
            v.erase(v.begin() + static_cast<std::ptrdiff_t>(i));
            cut = true;
        }
        if (!cut)
            break;
    }
    if (v.size() == 3)
        parts.push_back(v);
    return parts;
}
// the outline's convex hull (monotone chain), for its glow: Painter::Strip's closed rings must be convex
inline std::vector<P> ButtonHull(std::vector<P> o)
{
    if (o.size() < 3)
        return o;
    std::sort(o.begin(), o.end(), [](const P& a, const P& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    auto cross = [](P a, P b, P c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    std::vector<P> h(2 * o.size());
    size_t k = 0;
    for (size_t i = 0; i < o.size(); ++i)
    {
        while (k >= 2 && cross(h[k - 2], h[k - 1], o[i]) <= 0)
            --k;
        h[k++] = o[i];
    }
    for (size_t i = o.size() - 1, t = k + 1; i > 0; --i)
    {
        while (k >= t && cross(h[k - 2], h[k - 1], o[i - 1]) <= 0)
            --k;
        h[k++] = o[i - 1];
    }
    h.resize(k > 1 ? k - 1 : k);
    return h;
}
// the glow's ring: the convex hull grown `rho` px, its corners cut round (no turn over 0.8 rad: Strip's mitre at a sharp
// corner runs the glow out along it as a ray, a trigger's tip or a bumper's end); its strip's offsets are then less by `rho`
// (`turn`: a piece's at most, less for a light soft over many px, whose corners would show as facets: Painter::RowLight)
inline std::vector<P> ButtonGlowRing(const std::vector<P>& o, float rho, float turn = 0.8f)
{
    const std::vector<P> h = ButtonHull(o);
    const size_t n = h.size();
    if (n < 3)
        return h;
    float area = 0;
    for (size_t i = 0; i < n; ++i)
        area += h[i].x * h[(i + 1) % n].y - h[(i + 1) % n].x * h[i].y;
    const float s = area > 0 ? 1.0f : -1.0f; // (y down, a positive area: the outward normal of a -> b is (dy, -dx))
    auto normal = [&](const P& a, const P& b) {
        const float dx = b.x - a.x, dy = b.y - a.y, l = std::sqrt(dx * dx + dy * dy);
        return l > 0 ? P{s * dy / l, -s * dx / l} : P{0, 0};
    };
    std::vector<P> ring;
    for (size_t i = 0; i < n; ++i)
    {
        const P na = normal(h[(i + n - 1) % n], h[i]), nb = normal(h[i], h[(i + 1) % n]);
        float a0 = std::atan2(na.y, na.x), a1 = std::atan2(nb.y, nb.x);
        float d = a1 - a0; // (the turn, -pi..pi: the hull turns one way only)
        while (d > 3.14159265f)
            d -= 6.2831853f;
        while (d < -3.14159265f)
            d += 6.2831853f;
        // the corner cut into turns of at most 0.8 rad (a mitre at most 1 / cos 0.4 = 1.09 long): a slight turn one point
        // on its middle normal; a sharp one a few, one per piece's middle (a fan of many thin pieces shows its seams)
        const int k = std::max(1, static_cast<int>(std::ceil(std::fabs(d) / turn)));
        for (int j = 0; j < k; ++j)
        {
            const float a = a0 + d * (j + 0.5f) / k;
            ring.push_back({h[i].x + rho * std::cos(a) / std::cos(0.5f * d / k), h[i].y + rho * std::sin(a) / std::cos(0.5f * d / k)});
        }
    }
    return ring;
}
// the glow's inside (Painter::ButtonGlow): a strip reaching in from a convex outline deeper than a corner's radius folds
// over itself and draws twice (a rounded keycap's 2 px corner under an ~11 px reach: a star of light at every corner). The
// convex hull `h` moved in `s` px, its edges that fold before `depth` px cut away first (each in turn, the soonest: the
// corner then where its neighbours' lines meet - a convex polygon's inward offset, its straight skeleton), none that folds
// later than `most` px (a few px: the round ring the outside's glow takes stays near the hull). `safe`: the depth from the
// hull where the result's own next edge folds (a strip on it reaching no deeper never folds)
inline std::vector<P> ButtonCore(const std::vector<P>& h, float depth, float most, float& s, float& safe)
{
    s = 0, safe = 0;
    const size_t n = h.size();
    if (n < 3)
        return h;
    float area = 0;
    for (size_t i = 0; i < n; ++i)
        area += h[i].x * h[(i + 1) % n].y - h[(i + 1) % n].x * h[i].y;
    const float sg = area > 0 ? 1.0f : -1.0f; // (ButtonGlowRing's: the outward normal of a -> b is sg x (dy, -dx))
    struct Edge
    {
        float nx, ny, c, tx, ty; // (inside: nx x + ny y >= c; its way a -> b)
    };
    std::vector<Edge> ed;
    for (size_t i = 0; i < n; ++i)
    {
        const P a = h[i], b = h[(i + 1) % n];
        const float dx = b.x - a.x, dy = b.y - a.y, l = std::sqrt(dx * dx + dy * dy);
        if (l < 1e-5f)
            continue;
        const float nx = -sg * dy / l, ny = sg * dx / l;
        // (an edge on its neighbour's line, to rounding - the hull keeps a point a float's width out of line - is that
        // line: two lines that near parallel meet anywhere)
        if (!ed.empty() && std::fabs(ed.back().tx * dy / l - ed.back().ty * dx / l) < 1e-3f && ed.back().tx * dx + ed.back().ty * dy > 0)
            continue;
        ed.push_back({nx, ny, nx * a.x + ny * a.y, dx / l, dy / l});
    }
    while (ed.size() > 3 && std::fabs(ed.back().tx * ed.front().ty - ed.back().ty * ed.front().tx) < 1e-3f &&
           ed.back().tx * ed.front().tx + ed.back().ty * ed.front().ty > 0)
        ed.pop_back();
    if (ed.size() < 3)
        return h;
    // where two edges' lines meet, each moved in t
    auto meet = [](const Edge& a, const Edge& b, float t) {
        const float det = a.nx * b.ny - a.ny * b.nx;
        if (std::fabs(det) < 1e-9f)
            return P{NAN, NAN};
        return P{((a.c + t) * b.ny - a.ny * (b.c + t)) / det, (a.nx * (b.c + t) - (a.c + t) * b.nx) / det};
    };
    std::vector<size_t> e(ed.size());
    for (size_t i = 0; i < e.size(); ++i)
        e[i] = i;
    // when edge k folds: its length along its way shrinks linearly as the lines move in (none: infinity)
    auto folds = [&](size_t k) {
        const size_t m = e.size();
        const Edge &a = ed[e[(k + m - 1) % m]], &b = ed[e[k]], &c = ed[e[(k + 1) % m]];
        auto len = [&](float t) {
            const P p = meet(a, b, t), q = meet(b, c, t);
            return (q.x - p.x) * b.tx + (q.y - p.y) * b.ty;
        };
        const float l0 = len(0), shrink = l0 - len(1);
        return std::isfinite(l0) && std::isfinite(shrink) && shrink > 1e-6f ? std::max(0.0f, l0 / shrink) : INFINITY;
    };
    const float turn = ed[0].tx * ed[1].ty - ed[0].ty * ed[1].tx > 0 ? 1.0f : -1.0f; // (the hull's way round)
    while (e.size() > 3)
    {
        size_t best = 0;
        float tb = INFINITY;
        for (size_t k = 0; k < e.size(); ++k)
            if (const float t = folds(k); t < tb)
                tb = t, best = k;
        if (!(tb < depth) || (tb > most && tb > s + 1e-3f)) // (one folding with the last cut, to rounding: cut too)
            break;
        // (its neighbours must still meet in a corner that turns the hull's way)
        const size_t m = e.size();
        const Edge &a = ed[e[(best + m - 1) % m]], &c = ed[e[(best + 1) % m]];
        if ((a.tx * c.ty - a.ty * c.tx) * turn < 1e-4f)
            break;
        s = std::max(s, tb);
        e.erase(e.begin() + static_cast<std::ptrdiff_t>(best));
    }
    safe = INFINITY;
    for (size_t k = 0; k < e.size(); ++k)
        safe = std::min(safe, folds(k));
    std::vector<P> core;
    for (size_t k = 0; k < e.size(); ++k)
    {
        const P q = meet(ed[e[(k + e.size() - 1) % e.size()]], ed[e[k]], s);
        if (core.empty() || std::fabs(q.x - core.back().x) + std::fabs(q.y - core.back().y) > 1e-3f) // (an edge of no length: one corner)
            core.push_back(q);
    }
    if (core.size() > 1 && std::fabs(core.front().x - core.back().x) + std::fabs(core.front().y - core.back().y) <= 1e-3f)
        core.pop_back();
    return core;
}
// the outline as one open path for a glow-less stroke (Strip takes a polyline's normals from its way, so a concave outline
// keeps every edge's side): it runs with the outside on its left (Painter's offsets outward positive, as a ring's), from
// the middle of its longest edge round to that middle again (the two ends meet flush on one straight edge)
inline std::vector<P> ButtonPath(const std::vector<P>& o)
{
    const size_t n = o.size();
    std::vector<P> path;
    if (n < 3)
        return path;
    float area = 0;
    for (size_t i = 0; i < n; ++i)
        area += o[i].x * o[(i + 1) % n].y - o[(i + 1) % n].x * o[i].y;
    // (y down: a positive area has the inside on the left of the way, so it runs backwards)
    auto at = [&](size_t i) { return area > 0 ? o[(n - i % n) % n] : o[i % n]; };
    size_t e = 0;
    float best = -1;
    for (size_t i = 0; i < n; ++i)
    {
        const P a = at(i), b = at(i + 1);
        const float l = (b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y);
        if (l > best)
            best = l, e = i;
    }
    const P a = at(e), b = at(e + 1), mid{(a.x + b.x) / 2, (a.y + b.y) / 2};
    path.push_back(mid);
    for (size_t i = 1; i <= n; ++i)
        path.push_back(at(e + i));
    path.push_back(mid);
    return path;
}
// the share of the box's width a word may take inside the shape (else it stands beside it)
inline float ButtonRoom(const ButtonRow& r, float w, float h)
{
    switch (r.form)
    {
    case kFormCircle: return 0.74f * std::min(w, h);
    case kFormStadium: return w >= h ? w - 0.3f * h : 0.74f * w;
    case kFormKeycap: return w - 0.3f * h;
    case kFormPoly: return 0.66f * w;
    default: return 0;
    }
}
// a point inside an outline (crossings)
inline bool ButtonInside(const std::vector<P>& o, float x, float y)
{
    bool in = false;
    for (size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
        if ((o[i].y > y) != (o[j].y > y) && x < o[j].x + (o[i].x - o[j].x) * (y - o[j].y) / (o[i].y - o[j].y))
            in = !in;
    return in;
}
// ... asked many times on one row: where the outline crosses it, in order; a point on it is inside between a crossing and
// the next (that one out), as ButtonInside says
inline std::vector<float> ButtonCrossings(const std::vector<P>& o, float y)
{
    std::vector<float> xs;
    for (size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
        if ((o[i].y > y) != (o[j].y > y))
            xs.push_back(o[j].x + (o[i].x - o[j].x) * (y - o[j].y) / (o[i].y - o[j].y));
    std::sort(xs.begin(), xs.end());
    return xs;
}
inline bool ButtonInside(const std::vector<float>& row, float x)
{
    return (row.end() - std::upper_bound(row.begin(), row.end(), x)) & 1;
}
// where a word (its advance `ww` px; its letters' ink `ix0`..`ix1` px from its middle, `iy0`..`iy1` px from the cap's top,
// as Painter::Word sets it at the cap's half height) stands in a cap w x h px: its middle `cx` px from the cap's left;
// false: it does not fit inside (it stands beside). A measured outline (kFormPoly: a trigger's notch, a bumper's tapering
// end, a trapezoid's slant) takes the word where its ink, `margin` px larger all round, lies wholly inside the outline -
// the cap's middle if it fits there, else the nearest place along the cap; the round forms keep ButtonRoom's share.
// `prefer` (>= 0): the middle it is placed nearest to instead of the cap's (its ink centred on the outline's inside:
// ButtonInsideMid - the maintainer, 6 Dec: "text inside buttons is spaced equally from edges as much as possible")
inline bool ButtonWordPlace(const ButtonRow& r, float w, float h, float ww, float ix0, float ix1, float iy0, float iy1, float margin, float& cx,
                            float prefer = -1)
{
    cx = prefer >= 0 ? prefer : w / 2;
    if (r.form != kFormPoly)
        return ww <= ButtonRoom(r, w, h);
    const std::vector<P> o = ButtonOutline(r, 0, 0, w, h, 3);
    if (o.size() < 3 || !(ix1 > ix0) || !(iy1 > iy0))
        return false;
    const float y0 = iy0 - margin, y1 = iy1 + margin, lo = margin - ix0, hi = w - margin - ix1; // (the middle's room)
    if (y0 < 0 || y1 > h || lo > hi)
        return false;
    std::vector<float> rows[9]; // (its crossings on the box's rows, an eighth of its height each: the first its top, the last its foot)
    for (int k = 0; k <= 8; ++k)
        rows[k] = ButtonCrossings(o, y0 + (y1 - y0) * (k / 8.0f));
    auto fits = [&](float c) {
        const float x0 = c + ix0 - margin, x1 = c + ix1 + margin;
        for (int k = 0; k <= 8; ++k) // (the box's edges, 8 pieces each, inside)
        {
            const float x = x0 + (x1 - x0) * (k / 8.0f);
            if (!ButtonInside(rows[0], x) || !ButtonInside(rows[8], x) || !ButtonInside(rows[k], x0) || !ButtonInside(rows[k], x1))
                return false;
        }
        for (const P& q : o) // (no corner of the outline reaching into it)
            if (q.x > x0 && q.x < x1 && q.y > y0 && q.y < y1)
                return false;
        return true;
    };
    const float mid = std::min(hi, std::max(lo, prefer >= 0 ? prefer : w / 2)), span = std::max(hi - mid, mid - lo); // (from the middle out)
    for (int k = 0; k <= 40; ++k)
        for (int side : {1, -1})
        {
            const float c = mid + side * span * k / 40;
            if (c >= lo && c <= hi && fits(c))
                return cx = c, true;
            if (k == 0)
                break;
        }
    return false;
}
// the middle of an outline's inside for a word on the rows iy0..iy1 (px from the cap's top) in a cap w x h px: the inside
// of its middle row, from its left edge to its right, halfway (the word's gaps to the edges equal there - a trigger's
// hollow, a bumper's taper move it); the round forms and the keycap are symmetric: w / 2
inline float ButtonInsideMid(const ButtonRow& r, float w, float h, float iy0, float iy1, float inset = 0)
{
    if (r.form != kFormPoly || !(w > 0))
        return w / 2;
    const std::vector<P> o = ButtonOutline(r, 0, 0, w, h, 3);
    if (o.size() < 3)
        return w / 2;
    // (the ink's middle row: where the eye weighs the gaps - a corner's rounding above it not; each edge's line drawn
    // `inset` px inside the outline, which on a slanted edge lies further in across the row: 1 / cos of its slant)
    // (the first and the last eighth of a pixel inside on the row, from the row's crossings - not every eighth tried against
    // every edge: that was a third of a ms a button, ten times that for a word that does not fit)
    auto edges = [&](float y, float& a, float& b) {
        a = -1, b = -1;
        const std::vector<float> xs = ButtonCrossings(o, y);
        for (size_t i = 0; i + 1 < xs.size(); i += 2)
        {
            const float lo = std::max(0.125f, std::ceil(xs[i] * 8) / 8), hi = (std::ceil(std::min(xs[i + 1], w) * 8) - 1) / 8;
            if (lo <= hi)
                a = a < 0 ? lo : a, b = hi;
        }
        return a >= 0;
    };
    const float y = std::max(1.5f, std::min(h - 1.5f, (iy0 + iy1) / 2));
    float a = 0, b = 0, a0 = 0, b0 = 0, a1 = 0, b1 = 0;
    if (!edges(y, a, b))
        return w / 2;
    if (inset > 0 && edges(y - 1, a0, b0) && edges(y + 1, a1, b1))
    {
        const float sa = (a1 - a0) / 2, sb = (b1 - b0) / 2; // (each edge's run across a row's rise)
        a += inset * std::sqrt(1 + sa * sa), b -= inset * std::sqrt(1 + sb * sb);
    }
    return (a + b) / 2;
}
} // namespace h2
