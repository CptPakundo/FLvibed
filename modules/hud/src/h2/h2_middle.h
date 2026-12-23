// HUD 2's middle of the screen (plan_050 unit 8; lane_scratch\unit8\contenders.md): the aim cursor that says fire-now, the
// crosshair block at it (weapon-group row, the energy bar as the separator, the launcher row: OW 1235, 1238, 1246, 1247) and
// HUD 2's own lead marks (OW 1227 2c) - one element kind, `middle` (kElMiddle, h2_middle.cpp), whose LOOK is data: one
// MiddleLook handed in by the host (FrameIn::middle: the game's shipped file, h2_game.cpp Looks; the
// bench's `flbench core --middle <tsv>`); none handed in, nothing is drawn and no frame changes.
//
// What is data (modules\hud\data\looks\middle.tsv, read here: fails closed with the line): the cursor's and the lead marks'
// SHAPES - rows of primitives (ticks, tees, arrows, dots), each for a part (the cursor, the target's lead mark, another
// ship's), a state (rest, fire-now, or both), a colour token, a line width, its sizes in px at 1920 x 1080 and a spin (deg/s)
// - and the block's numbers (sizes with their floors, the fight's linger and fades). What is code: the
// decided rules (contenders.md section 1, his words): the three cursor states (rest, over a ship, fire-now), the block's
// order and its show rule ("In combat, together", OW 1246), every group number with the active one in the filled chip (OW
// 1247), one icon a launcher by its kind, the launcher states (OW 1231), red pips on the last rounds (OW 1247), the
// placement (under, over, right, left of the cursor: the first clear of the arch, the panels and the target's bracket).
//
// Lengths: px at 1920 x 1080 Normal, times the screen's scale s = min(W, H x 16 / 9) / 1920 and the HUD size's step (its
// unit over Normal's, h2_elements.h LiftU), never under their floors; words take the kit's own size and floor.
// Screen points come as shares (h2_model.h Aim). Drawing: the cursor's and the lead marks' forms are templates made once
// with the kept block (their look and the screen's scale their key) and copied moved - and turned, for a spinning part -
// into live slots each frame they move; the block is painted into one live slot at its place, made
// again only when its place, its state or a value it shows changes.
//
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_elements.h"
#include "h2_lookfile.h"

#include <string>
#include <vector>

namespace h2
{
enum MidPart : int
{
    kMidCursor = 0,
    kMidLeadTarget, // the player's target's lead mark
    kMidLeadOther,  // another ship's lead mark (an asteroid's: none, the game's own rule; docs\game\hud.md "The lead crosses")
    kMidParts
};
enum MidState : int
{
    kMidRest = 0, // rest and over a ship (the same shape; over a ship in its colour)
    kMidFire,     // fire-now: a lead in gun range under the cursor (the game's aim snap)
    kMidAny,      // both
};
enum MidShape : int
{
    kShapeTicks = 0, // n radial lines from a to b (px off the centre), the first at `ang`
    kShapeTees,      // ticks with a cap c long across each outer end
    kShapeArrows,    // n arrowheads, each c across, their points at radius a pointing at the centre
    kShapeDots,      // n dots c across at radius a (a 0: one dot at the centre)
    kShapes
};
// a colour token: a family, or one the state picks
enum MidFam : int
{
    kMidFamIce = 0,
    kMidFamGroup,   // YELLOW: the active group (and the cursor at fire-now)
    kMidFamHostile, // the hostile family: the game's hostile colour (h2_sight.h Suit; OW 2503)
    kMidFamFrame,   // the situation's frame colour
    kMidFamRed,     // RED: out, empty
    kMidFamShip,    // the cursor's: ICE, or the colour of the ship under it (the game's hostile or friendly colour)
    kMidFamLead,    // a lead mark's: the hostile colour on a hostile, ICE on another (contenders.md 4.2: ICE proposed), YELLOW under the cursor at fire-now
};
struct MidMark
{
    int part = kMidCursor, state = kMidAny, shape = kShapeTicks, fam = kMidFamIce;
    float w = 2;          // the line width (px at 1080; floor: MiddleLook::lineFloor)
    float a = 0, b = 0, c = 0;
    int n = 4;
    float ang = 0;        // degrees, clockwise from the right
    float spin = 0;       // deg/s on the clock (never restarts); 0 still
    float alpha = 1;
};
// a size and its floor (px at 1080 / px)
struct MidLen
{
    float v = 0, floor = 0;
};
struct MiddleLook
{
    std::string key, note;
    std::vector<MidMark> marks;
    float cursorPx = 44;     // the size the cursor's marks are written at (px across at 1080)
    float cursorSize = 44;   // the size drawn (contenders.md: 36 / 44 / 56 on the card)
    float cursorFloor = 24;  // px across, at least
    float leadFloorK = 0.6f; // a lead mark's scale at least (its 1080 size x this)
    float lineFloor = 1.5f;  // a line's width at least (px)
    // THE CROSSHAIR'S GLOW, "a little too strong on the crosshair and its accompanying HUD elements" (the maintainer, 21 Dec 2026, OW 2633):
    // what one aims through stays clear. `lineGlow`: the cursor's and lead marks', a share of a line's (h2_paint.h kGlow); `blockGlow`:
    // the rows' under it (their cells, words and icons), a share of what any other panel's have. Both x the player's glow
    float lineGlow = 0.35f, blockGlow = 0.4f;
    float fireHold = 0.17f;  // fire-now's form held this long after the snap lets go (s)
    // the block (contenders.md 1.4), always directly under the cursor (the maintainer, 6 Dec: the rows "below the cursor")
    MidLen gap{14, 8};       // the block from the cursor's ink
    MidLen rowGap{5, 3};
    MidLen chipW{22, 14}, chipH{20, 14};
    float digitPx = 13;      // the other groups' numbers (the kit's floor binds)
    float otherAlpha = 0.45f;
    MidLen gunW{9, 6}, gunH{16, 11}, gunGap{4, 3};
    MidLen iconW{18, 12}, iconH{21, 14}, iconGap{5, 3};
    MidLen pip{3, 2}, pipGap{2, 1};
    MidLen lockW{2, 2};
    // the energy bar (the maintainer, 6 Dec: the larger, 136 x 18; its look the arch's energy band laid straight: the arch's
    // cells in the POWER family, the arch's rhythm, lit from the middle out - h2_middle.cpp ArchRhythm)
    MidLen barW{136, 64}, barH{18, 9};
    int barCells = 10;       // the bar's cells, both halves (the maintainer, 6 Dec: "a total of 10 cells"), the arch's cut between
    int lastRounds = 3;      // red pips on this many rounds and fewer
    float reloadAlpha = 0.35f;
    float flashS = 0.12f;    // a launcher's flash (fired, locked, reloaded)
    float lingerS = 4, inS = 0.3f, outS = 0.4f; // the fight's linger and the fades (hudwake.h kLingerS, holo_kit.h inSec / outSec)
    float maxWidth = 0.2f;   // the block's width at most (of W): the gaps shrink, then the launcher row wraps
};
// the look `key` (empty: the first, the one worn) of its file's text (modules\hud\data\looks\middle.tsv; h2_lookfile.h); false
// (and why, with the line) on anything it does not read
bool ReadLook(const std::string& text, const std::string& key, MiddleLook& out, std::string& why, Drafts drafts = Drafts::Refused);
// what a look draws, as a key (the element's kept block)
uint64_t MiddleLookKey(const MiddleLook& k);
} // namespace h2
