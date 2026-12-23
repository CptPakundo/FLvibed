// HUD 2's LB modifier, target picker and autopilot panel (plan_050 unit 11; lane_scratch\unit11\contenders.md): the pad's
// facts (h2_model.h Pad: the modifier's offer, the picker's rows, the goal panel's rows, filled from core\ui\lbmod.h's views
// by modules\hud\src\h2_lbfill.h) drawn as five element kinds (h2_lb.cpp), each in its decided home, and the chords of the panels
// with LB prompts in those panels' own drawers (THE SHARED LB DRAWER below):
// - `lbhints` (kElLbHints): while LB is held past its delay, the chords no panel's drawer holds - ENGINE KILL, COCKPIT VIEW over
//   the arch - LB's button in its own shape and its word; a not-ready action greyed or left out by the look. The whole screen its
//   box, the marks' z band (h2_elements.h kZMarks).
// - `lbtop` (kElLbTop): the autopilot chip, the top centre's ladder (OW 1289 "We can try top center...").
// - `nearest` (kElNearest): ENEMIES NEARBY + what the targeting press does (pad.nearest_word), two bare lines top right where
//   the card stands without a target (OW 1232 23b "Keep, top right"), with the pad and hostiles near.
// - `picker` (kElPicker): the target picker (LB tap, "the targets/contacts list button as before", OW 1232 23a) on the
//   contact list (the LB layer over the list, OW 1287 card 7 "This").
// - `goals` (kElGoals): the autopilot goal panel, top centre (OW 1289 "We can try top center...").
// THE LOOK (the maintainer, 9 Dec 04:07: A, in place) is data: one LbLook handed in by the host (FrameIn::lb), read from
// modules\hud\data\looks\lb.tsv (the game: h2_game.cpp Looks; the bench: --lb); none handed in, none of the five is shown.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_elements.h"
#include "h2_frame.h"
#include "h2_lookfile.h"

#include <string>
#include <vector>

namespace h2
{
// The look: sizes in u (the panels' unit, h2_elements.h LiftU), shares, switches
struct LbLook
{
    std::string key, note;
    // the layer
    bool hideNotReady = false; // a not-ready action left out (false: greyed, its word in the tint)
    float itemH = 34;      // a row of items' outline (u)
    float itemGap = 14;    // between two items
    float itemPad = 12;    // an outline's ends round its items
    float chipGap = 5;     // chip to word
    float apW = 250;       // the autopilot chip's outline (at least)
    float apTop = 14;      // the top centre's rung 1, under the screen's top edge
    float cantTier = 0.4f; // a chord that cannot apply, when not left out (`hide_not_ready` 0): its tier, the chip struck
    // ENEMIES NEARBY
    float nearestPx = 20;
    float enemyIn = 14;    // in from the card's corner
    float enemyLine = 26;  // its second line under the first
    // the picker
    float pickW = 310;     // its content's room (u), the list's
    int pickRows = 7;      // rows at most (picker.cpp kVisible)
    float pickPx = 20, pickHeadPx = 20, pickSmallPx = 17;
    // the goal panel
    float goalW = 420;
    int goalRows = 8;
    float goalPx = 20, goalSmallPx = 17;
    int goalRowsSmall = 5; // its rows on its last rung (over the list)
};
// the layer's faces inside the owners' own panels (h2_panels_weapons.cpp, h2_panels_list.cpp ask; nothing without a look and the layer shown):
// the weapons box's key column - the active group's first row (`groupRow`) shows NEXT GROUP's chord, the cruise
// disruptor's launcher row (`disruptorRow`) its chord when the map has one; the glyph (glyphs::Id), or -1
int LbWeaponsKey(const FrameIn& in, const Model& m, bool groupRow, bool disruptorRow);
// the list header's face: the filter chord's glyph and the words the header shows in TARGETS' place ("FILTER " + the
// kind, the kind alone where the header is narrow: the painter fits it); false: the header as ever
bool LbListHead(const FrameIn& in, const Model& m, int& glyph, std::wstring& word, std::wstring& shortWord);
// ENEMIES NEARBY stands this frame and says what the targeting press does: the edges' prompts leave that press to it
bool LbNearestPress(const FrameIn& in, const Model& m);
// his shoulders (9 Dec 04:21; core\ui\lbmod.h Offer::torpedoChord): the modifier on with LB + RB the torpedoes - with
// or without a look (the keys say the pad's true binds). The weapons box shows the torpedo row's key as the
// both-shoulders chip (LbShoulderChip: the two buttons' caps side by side, Pad::modifier and partner) when a cruise disruptor is mounted, and every key
// that is held, not tapped, with THE HOLD MARK, the one HUD-wide (the edges' prompts too): "HOLD [RB]", the word small
// BEFORE the chip (the maintainer, 9 Dec 04:47, 05:06). LbHoldMark draws it at the chip (x, y its top left, w h its size)
// in the `before` px left of it; what does not fit: a bar under the chip
bool LbShoulders(const Model& m);
float LbShoulderChip(Painter& p, const Model& m, float x, float y, bool draw);
bool LbHoldMark(Painter& p, float x, float y, float w, float h, float before); // (whether the word stands; false: the bar)
inline constexpr const char* kWordsApart = "the words of one list start at more than one line: "; // (likewise)
inline constexpr const char* kHoldLost = "a button to be held does not say HOLD: "; // (ElementOut::pending: `flbench core` fails a scene with it)
// the room the hold mark takes before its chip at its own size - the caller centres the word and the chip together where
// the key column already holds both
float LbHoldW(Painter& p);
float LbHoldLeast(Painter& p); // ... and at the smallest size it may stand at
// where a row has no room before its chip: the word at that size under it (x, y its top left, w h its size), on its middle; the height that takes
float LbHoldUnder(Painter& p);
void LbHoldBelow(Painter& p, float x, float y, float w, float h);
// the goal panel's pieces for the mouse (ActionKind::Goal's subject; on the keyboard only): core\ui\lbmod.h GoalBox says which
enum GoalPiece : uint32_t
{
    kGoalTab = 0, // .. 2
    kGoalClose = 3,
    kGoalUp,
    kGoalDown,
    kGoalRow, // .. by the row's number
};
// what those faces read, for the owners' kept keys (the layer shown, the offer, the filter's kind)
void LbFaceKey(const Model& m, Hash& k);
// THE SHARED LB DRAWER (the maintainer, 21 Dec 2026, OW 2550-2552: the prompts "pop up in the drawer ... extend similar drawers
// from other panels"; OW 2576 "Keep the drawer"; OW 2577: the tabs slide out as drawers). ONE DESCRIPTION for every panel with LB
// prompts (h2_lb.cpp kBands: the card, the Neural Net panel, the weapons box; the key column, the list header's filter and the
// arch's row stay where they are, OW 2598): while LB is held
// the panel opens a drawer on its side toward the screen's middle, at its own height and as wide as its prompts, the panel's own
// content standing where it is - its width glides there and back by the panels' one rule (h2_grow.h), nothing else moves. A
// pad button only ever as its pad icon (OW 2573): one that cannot be drawn is no item. The host's measure widens it by LbBandW
// (0: no drawer now - no look, LB not shown, nothing offered, no icon; `room`: what it has, BandRoom); its paint keeps its content out of the band and calls LbBand with the band's
// box inside its outline and the same `room`; its kept key reads LbBandKeys. The autopilot chip, with no panel to come out of, comes down from the
// screen's top edge (the element lbtop; Framed::fromTop)
// (`high`: how high what it holds is, px)
// how wide its list may be with its pictures (`list`) and how high it stands (`tall`; more lines than that holds: `high` of LbBandW says so): h2_lb.cpp LayLines (px)
struct BandRoom
{
    float list = 0, tall = 0;
};
float LbBandW(Painter& p, const FrameIn& in, const Model& m, const char* host, const BandRoom& room = BandRoom(), float* high = nullptr);
float LbCardTall(Painter& p); // how high the target card's list stands at the least with every action it can have (px)
// ... and the weapons box's, which stands beside the arch: its place at the box `b` (h2_drawer.h), the weapon groups' editor's while that is open
DrawerSeat WeaponsDrawer(Painter& p, const FrameIn& in, const Model& m, float u, const DrawerBox& b);
void LbBand(Ctx& c, const char* host, float x0, float y0, float x1, float y1, const BandRoom& room = BandRoom());
void LbBandKeys(const Model& m, Hash& k);
// the look `key` (empty: the first, the one worn) of its file's text (modules\hud\data\looks\lb.tsv; h2_lookfile.h); false
// (and why, with the line) on anything it does not read
bool ReadLook(const std::string& text, const std::string& key, LbLook& out, std::string& why, Drafts drafts = Drafts::Refused);
} // namespace h2
