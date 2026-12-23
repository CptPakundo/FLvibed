// HUD 2's MARKS ON THE OBJECTS IN VIEW (Travel::spots): one small mark round every ship and all loot on the screen, and on what
// else the mission watches, in the place of the game's small boxes (0x4EBF70) and its players' names (0x4EE260). A part of the
// travel kind (h2_travel.cpp): a slot of its own there, its look's own numbers (TravelLook::mark), its colours, its strokes.
// WHAT STANDS IN A MARK, every one by shape as well as colour:
// - its standing: HOSTILE four filled wedges pointing at the ship (OW 2426: "a slightly more triangular look ... something that says
//   "enemy/target""; take A of three, OW 2445); NEUTRAL four square corners; FRIENDLY four arcs of one circle, one to a side, open at
//   the corners (the maintainer, 20 Dec: "all four sides rather than two, but also make them circular");
//   LOOT a small closed square (its arrow's own end mark);
// - the mouse on it: a closed frame round it, at full light; speaking on the comm: two arcs at its upper right corner; watched by
//   the mission: an arrowhead at each side, pointing at it; another player's: a bar at each side, and the name over it.
// The target has its bracket, the objective its diamond, a new arrival the sensor cue's bracket: none of them a mark too (OW 1944).
// It fades with the distance as the game's do. Part of HUD 2's game-free core: no game header, no mutable static.
#pragma once
#include "h2_travel.h"

#include <vector>

namespace h2
{
// the travel kind's own strokes and colours (h2_marks.cpp; its marks' and h2_travel.cpp's)
namespace travelkit
{
int ColourOf(int travelFam);                              // a look's colour token (TravelFam) as a family of the painter's
void Palette(Look& k, const GameColours& g);              // the game's own colours into the look's free slots
float Len(float v, float floorPx, float u);               // v in u, never under the floor (px)
void Stroke(Painter& q, std::vector<P> pts, bool closed, float wPx, int fam, float v, Lists& into); // a line with its glow
void SoundArcs(Painter& q, P at, float size, float bearing, float wPx, int fam, float v, Lists& into); // it speaks: two arcs at `at` toward `bearing` (degrees from up)
constexpr int kSlotDamage = kFamKeyGrey;                  // the alarm red's slot (ColourOf kTFamDamage)
constexpr int kSlotGroup = kFamPower; // the player's group's own colour (h2_model.h GroupRgbOf): a player's arrow (no travel look draws the power)
} // namespace travelkit

struct MarkDraw // one mark, px
{
    float x = 0, y = 0, r = 0; // its middle, its half width
    int form = 0;              // Attitude, or kMarkLoot
    int fam = 0;
    float light = 1;
    bool hot = false, speaks = false, watched = false, player = false;
    std::wstring name;
    // a hostile's while it fires on the player (FireMarks): whose it is, whether the fight says if it fires (`fires`: its wedges
    // are then drawn in the lit marks' own block, so a colour step remakes that block alone) and how far its colour has gone,
    // 0 .. 1 (0: its own colour, as ever)
    uint32_t id = 0;
    bool fires = false;
    float heat = 0;
};
constexpr int kMarkLoot = 100;
// what a mark of one who fires carries from frame to frame
struct MarkFire
{
    uint32_t id = 0;
    float heat = 0;
    int serial = -1; // its newest shot seen (ThreatShot::serial)
    bool live = false;
};
// A HOSTILE'S MARK WHILE IT FIRES ON THE PLAYER (MarkLook::fireFlash; OW 1072, 2523): each hostile mark's heat this frame, from
// the fight's own facts (Model::threats: the body of the mark's id, its `firing`, its shots in the air) - a fact not read, or no
// body of that id, leaves the mark as ever. Each new shot lights it (heat 1), falling to 0 in the look's seconds. `dt` seconds
// since the last frame (0: the first), `motion` false: nothing flashes, lit while it fires
void FireMarks(const Model& m, const MarkLook& a, std::vector<MarkFire>& carry, float dt, bool motion, std::vector<MarkDraw>& marks);
// ONE RULE FOR EVERY MARK OF A SHIP THAT FIRES ON THE PLAYER (the coordinator's call, 21 Dec, for the maintainer to see): the heat
// FireMarks keeps is each such ship's, whatever draws it - its mark in view, the held target's bracket and edge arrow, an arrow
// at the screen's edge. Its heat now (0: none); `fires`, if asked: whether the fight says if it fires
float HeatOf(const std::vector<MarkFire>& carry, uint32_t id, bool* fires = nullptr);
// the colour of a heat: the hostile colour `from`, the alarm red, the threats' orange, white
uint32_t HeatRgb(uint32_t from, float heat);

// the marks of this frame: what stands where (`sensed`: the sensor cue draws, its subject has no mark), and their key.
// Two blocks: all the marks but the wedges of those the fight says fire or not (`lit` false), and those wedges (`lit` true:
// their colours' steps are in that key alone)
std::vector<MarkDraw> MeasureMarks(const Model& m, const TravelLook& k, bool sensed, float W, float H, float u);
uint64_t MarksKey(const std::vector<MarkDraw>& marks, bool lit = false);
void PaintMarks(Painter& q, const TravelLook& k, const std::vector<MarkDraw>& marks, float u, Lists& l, bool lit = false);
} // namespace h2
