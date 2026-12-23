// HUD 2's target and travel marks (plan_050 unit 9; lane_scratch\unit9\contenders.md): one element kind, `travel`
// (kElTravel, h2_travel.cpp), whose LOOK is data: one TravelLook handed in by the host (FrameIn::travel: the game's shipped
// file, h2_game.cpp Looks; the bench's `flbench core --travel <tsv>`); none handed in, nothing is
// drawn and no frame changes.
// What it draws (the decided rules, his words; OW = docs\OWNER_WORDS.md):
// - THE TARGET'S STACK at the target on the screen (Aim tx / ty / tr), one block ABOVE its bracket (the maintainer, 21 Dec 2026,
//   OW 2634: "Each target has its hull and shield bars appear ABOVE it, with its name at the very top. Distance to target can
//   appear to the right of the name"): the name with the range at its right, the shield's bar, the hull's, then the bracket.
//   PlaceStack (h2_stack.h) puts it clear of the panels. THE CROSSHAIR NEVER MOVES IT AND NEVER HIDES IT ("They need to be strongly
//   visible, never disappear when my crosshair overlaps"; OW 908 "Keep both name and bars fixed"): where the weapon rows under
//   the cursor lie on it, it is drawn over them on a dark ground (h2_frame.h kPassAtop). The bars are the arch's cells (Painter
//   CellBed / Cell, the arch's and unit 8's energy bar's drawing) in SHIELD and HULL, straight (OW 1227 3b): an unknown one not
//   drawn, a target with no shield its hull alone. While it speaks on the comm (Target::speaks): the marks' two arcs, at the
//   bracket's right, at its edge arrow's words off the screen (OW 2646).
// - THE EDGE ARROW for a target off the screen (Aim ta): on the screen edge with the name and range, never on a panel's
//   outline (OW 1228 4a "Keep, clear of panels"), placed by the approved v9 rule (h2_edge.h; OW 1326-1336), its keep-outs
//   the outlines of the elements shown (ElementOut::others: the panels' boxes and the arch's disc).
// - THE WAYPOINT: the navigation line runs to it, the default (OW 1228 4b), an element of its own (h2_navline.h). Its
//   diamond on the screen; its arrowhead and words on the screen's edge when it lies off the screen only while no line is
//   drawn (its fallback). Every colour the game's own (Travel colours: attitude and waypoint; approved 03:40 9 Dec).
// - LOOT and OTHER PLAYERS' arrows (OW 1228 4c "HUD 2 arrows"), off the screen; and the game's own others: the HOSTILE ships
//   near the player (one arrow for those in one direction, with their number), and what the MISSION watches.
// - A MARK ON EVERY OBJECT IN VIEW (Travel::spots): h2_marks.h.
// - ONE POINTER AN OBJECT: a waypoint, loot or player that is the target has no small arrow while the edge arrow is placed
//   (h2_model.h IsTarget; 12 Dec 23:10). On the screen its distance is written once, by the bracket; under its diamond only
//   when the bracket's words found no room (OW 1944 "Once, above").
// The small arrows ride ONE rail of their own footprint (h2_edge.h BuildEdgeRail: the same free region, so they keep off
// every outline too), each where the rail meets its bearing's line from the middle.
// LENGTHS IN u, the panels' unit (the bracket and the edge arrow were written in it, px4_panels.cpp:913, 1017), so the set
// follows the HUD size's steps; floors in px. Words take the kit's own size and floor.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_edge.h"
#include "h2_elements.h"
#include "h2_lookfile.h"
#include "h2_navline.h"
#include "h2_stack.h"

#include <string>
#include <vector>

namespace h2
{
// a colour token the look names (h2_paint.h Fam; travel, good and damage: r10's palette, README_r10.md:83-91)
enum TravelFam : int
{
    kTFamFrame = 0,
    kTFamIce,
    kTFamHostile,
    kTFamGroup,
    kTFamShield,
    kTFamHull,
    // the game's own colours (Travel::colours, the install's; approved 03:40 9 Dec), painted through the glyph families'
    // slots in this kind's copy of the look (h2_marks.cpp Palette)
    kTFamGameFriendly,
    kTFamGameHostile,
    kTFamGameNeutral,
    kTFamGameWaypoint,
    kTFamPower,
    kTFamCalm,
    kTFamWhite,
    kTFamTravel, // (40,214,255)-(36,150,255)
    kTFamGood,   // (70,255,120)-(176,255,84)
    kTFamDamage, // the alarm red (h2_paint.h kAlarmRed)
    kTFamPaint,
    kTFamCount
};
// a small arrow's mark at its inner end (or its whole form: the head)
enum WayEnd : int
{
    kEndNone = 0,
    kEndSquare,
    kEndRing,
    kEndDiamond,     // an open diamond
    kEndHead,        // a filled arrowhead (headLen x headWid) pointing out of the edge
    kEndHeadDiamond, // the head and an open diamond at its inner end (the mission's)
    kWayEnds
};
enum WayWords : int
{
    kWordsNone = 0,
    kWordsRange,
    kWordsName,
    kWordsNameRange,     // one row: NAME range
    kWordsNameOverRange, // two rows
    kWayWordsForms
};
// one kind's small arrow
struct WayArrowLook
{
    int n = 1;                     // chevrons (0: the end mark alone)
    float size = 12, sizeFloor = 12; // a chevron's half height (u; px)
    float line = 2.4f, lineFloor = 2; // (u; px)
    float step = 12;               // between two chevrons (u)
    int end = kEndNone;
    float endSize = 8, endFloor = 7; // (u; px)
    float headLen = 24, headWid = 18, headFloorL = 16, headFloorW = 12; // the arrowhead (u; px)
    int words = kWordsNone;
    float alpha = 1;
    int max = 4;                   // this kind's arrows at most, the nearest
};
// the marks on the objects in view (h2_marks.h; u, floors px): the builder's values, not approved
struct MarkLook
{
    float body = 0.55f;                        // a ship's half width: this share of its body's sphere on the screen (the ship seen
    float least = 12, pad = 3;                 // fills about that of it) + pad, at least `least`
    float lootMin = 6, lootMax = 14;           // loot's, held between these
    float arm = 0.55f, armMost = 18;           // a corner's arm, a share of the half width, at most this
    float line = 1.8f, lineFloor = 1.4f, light = 0.85f;
    float full = 625, gone = 3125, loot = 0.5f; // m: the game's own fade with the distance (0x4EC18F), loot at this share of it
    float kept = 0.6f;                         // ... but what speaks and what the mission watches at least this
    float sign = 8;                           // the signs at its sides: their size, and how far they stand off it
    // ---- A HOSTILE'S MARK WHILE IT FIRES ON THE PLAYER (OW 1072 "turning white-hot or flashing through a spectrum/gradient of
    // colors that makes sense?"; chosen 21 Dec, OW 2523: "Flash"). Its colour alone, never its shape (h2_marks.cpp FireMarks):
    // each of its shots lights its wedges white, and they fall back through the threats' orange and the alarm red to the game's
    // own hostile colour in this many seconds
    float fireFlash = 0.35f;
};
struct TravelLook
{
    std::string key, note;
    // ---- the target's stack: four L corners (px4_panels.cpp:1020), the bars over them, the words over the bars
    float bracketMin = 34, bracketPad = 3, bracketMax = 160; // the half size: the target's radius on the screen + pad, held (u)
    float arm = 0.55f;               // a corner's arm, a share of the half size
    float lineW = 2, lineA = 0.9f;   // (u)
    float namePx = 22, rangePx = 20, rangeTier = 0.86f; // (u; the name whole, as every name: the maintainer, OW 2226)
    float wordGap = 4;               // (u)
    // DEFAULTS = the approved look (fanout\approved_since_9dec.md, 03:09 9 Dec): two bar rows, the shield's over the hull's;
    // the edge arrow 24 u, the short name (the list's row name, its contact's), pointing at the bearing, sliding clear of
    // every outline. The rest: the builder's values, not approved
    // ("strongly visible", OW 2634: wider and higher than the 68 to 110 u by 6 u they had under the bracket)
    float barMinW = 96, barMaxW = 128; // the bars' width: the bracket's, held between these (u)
    float barH = 8, barHFloor = 7;   // a row's height (u; px)
    float barGap = 3, barGapFloor = 2; // between two rows (u; px)
    float barTop = 8;                // between the block and the bracket's corners (u)
    float barCell = 8.75f;           // a cell's length (u): the cells a row (a half in one row) its width over this; 0: barCells
    int barCells = 10;
    float barCut = 1.5f, barCutFloor = 1; // between two cells (u; px)
    float barPlain = 8;              // a row under this many px: plain cells (the lit top edge only, no stripes)
    // the target's colour by its attitude, the game's own (a target that is also a waypoint: the waypoint's, famWaypoint)
    int famHostile = kTFamGameHostile, famNeutral = kTFamGameNeutral, famFriendly = kTFamGameFriendly;
    // ---- the edge arrow (the chevrons in u: PX4's 30 / 15 / 3.2)
    int chevrons = 3;
    float chevSize = 24, chevStep = 12, chevW = 3, chevFade = 0.3f;
    float arrowPx = 22, arrowRangeTier = 1;
    // (the chevrons always point at the bearing itself: approved 03:09 9 Dec, "always points directly at the target"; on the
    // top edge the words go UNDER the chevrons)
    // the blocked bottom: a bearing that meets the bottom edge goes to the lowest free place on a SIDE edge (right for a
    // bearing right of straight down, left for left), the side held until the bearing is bottomHold degrees past straight down
    float bottomHold = 15;
    float flipFade = kCross;         // a jump (a new edge rule or side): faded in over this (s)
    EdgeArrowRule rule;
    NavLook nav;                     // the navigation line (h2_navline.h)
    float wayUnder = 20;             // a waypoint's diamond inside the target's bracket grown this (u): its words the range alone, under it
    // ---- the waypoint, loot and player marks: the game's colours (approved 03:40 9 Dec: no role or object readings). A
    // waypoint (the player's or the objective's) the game's waypoint colour; loot white (the game's own: HudTargetMarkerColor
    // 0x4EEEA0 gives loot 0xFFFFFFFF); a player its attitude's (the game's group colour, 0x679B88, is not read: no group facts)
    int famWaypoint = kTFamGameWaypoint;
    int famLoot = kTFamWhite;
    int famPlayerHostile = kTFamGameHostile, famPlayerFriendly = kTFamGameFriendly, famPlayerNeutral = kTFamGameNeutral;
    WayArrowLook way[kWayKinds];     // by WayKind
    MarkLook mark;                   // the marks on the objects in view
    float hostileFull = 1500, hostileGone = 2500; // m: a hostile's arrow fades between them, as the game's (0x4F0A9B)
    float wayPx = 20;                // their words (u), the name whole
    float wayMark = 16, wayMarkFloor = 12; // the waypoint's diamond on the screen (u; px): route open, mission filled
    float lootRange = 5000;          // m: loot farther not pointed at
    TravelLook();
};
// the look `key` (empty: the first, the one worn) of its file's text (modules\hud\data\looks\travel.tsv; h2_lookfile.h); false
// (and why, with the line) on anything it does not read. Its rows: `set key name value` (a kind's arrow: `set key loot.n 1`,
// kinds waypoint, objective, loot, player, hostile, mission)
bool ReadLook(const std::string& text, const std::string& key, TravelLook& out, std::string& why, Drafts drafts = Drafts::Refused);
uint64_t TravelLookKey(const TravelLook& k);
// a waypoint's colour as the look names it, 0xRRGGBB (the navigation line's: it runs to one)
uint32_t WaypointRgb(const TravelLook& k, const GameColours& g, const Look& look);
} // namespace h2
