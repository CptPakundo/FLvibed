// HUD 2's houses and situations as data (plan_050 unit 3; the patterns plan slice 5, "houses as data"): the look a frame
// is drawn in - the base look (PX4, h2_paint.h Look) dressed by a house's row (its calm, trim, panel outline and
// ornaments, frame weights, card bars, type; its "chip" outline is the tooltip's plate, never a key chip: that is the controller's button in
// every house, h2_paint.cpp Chip) and the situation's frame colours (holo_panel.cpp kStates; a house may
// hold its own ends for a situation). A house is a FILE (HouseRead: one JSON object a house, every value in it citing its
// source; the bench's in tools\bench\houses\), read by the host and handed in as a HouseSet (FrameIn::houses): one
// mechanism, a set of parameters, no house in code. The base row alone is compiled (the base look, unchanged). A house's
// typeface is named by its key in the type scheme (tools\bench\type_scheme.tsv): the host maps a voice to a face
// (FontSource::voice). Its arch dress (the arch's cells, arch_dress.h) is named by file: the host reads it (FrameIn::dress).
// The host hands the situation in (Given::situation; the game's from the facts: h2_situation.h). Both hosts read the
// files (HouseAdd): the bench tools\bench\houses\, the game the shipped copies in EXE\FLvibed\houses\ (h2_game.cpp Houses,
// the given's house picked by HouseFill: hud_house over the flown ship's, h2_shiphouse.h); a house with no row draws the base.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_paint.h"

#include <string>
#include <utility>
#include <vector>

namespace h2
{
// the situations (holo_panel.cpp kStates' order)
enum Sit : int
{
    kSitCalm = 0,
    kSitAutopilot, // (the wheel: the frame stays calm)
    kSitTravel,
    kSitScanned,
    kSitDanger,
    kSitCombat,
    kSitDamage,
    kSitGood,
    kSitNews,
    kSits
};
// no threat and no fight, whatever the frame wears (fast travel, a scan): what calm shows or hides holds in all of them
inline bool SitPeace(int s) { return s != kSitDanger && s != kSitCombat && s != kSitDamage; }
const char* SitName(int s);
// ... as the Neural Net's title line says it, so that no situation is told by the outlines' colour alone (OW 2065); null: none needed
// (calm; the good moment and the travel have a notice and the speed's word of their own)
inline const wchar_t* SitWord(int s)
{
    return s == kSitDanger ? L"DANGER" : s == kSitCombat ? L"COMBAT" : s == kSitDamage ? L"DAMAGE" : s == kSitScanned ? L"SCAN" : nullptr;
}
// a situation's two frame ends in the base look; danger's are the orange of every threat too (the threat sphere)
const uint32_t* SitEnds(int s);
// a situation's number by its name; -1 none
int SitByName(const std::string& name);

// A LOOK'S OWN CALM MOTION (the file's "life"; OW 1100, 1112: each look its own): what it makes of the common life
// (h2_life.cpp LifeLight, its one reader), and a light of its own. Calm's alone: the more hectic the flight, the less of it, and
// in a fight every look moves as one. Only light moves, never a panel; with the motion FADES or NONE none of it is.
// As it stands here: the base look's, the common life unchanged
struct LifeHabit
{
    float breath = 1, swell = 1, band = 1, glint = 1, slide = 1; // the common life's parts, times this
    // ITS LIGHT: a band crossing each element once in `every` s of the life's clock, its strength on the lines (`line`) and on the
    // bodies (`glass`), half as wide as `wide` (u). `way`: the direction it goes, degrees (0 right, 90 down, -90 up). `steps`: it goes
    // in so many steps (0: glides). `rest`: the share of its time when there is none. `apart`: how far each element's is from the next's
    // (0: all together)
    float line = 0, glass = 0, wide = 40, every = 6, way = 0, steps = 0, rest = 0, apart = 0.37f;
    float deep = 0, deepS = 6;   // the bodies' own breathing: how far, how long one takes (s)
    float blink = 0, blinkS = 6; // a loose contact: an element's light falls by this for a moment, about once in so many s
};

struct HouseRow
{
    std::string id;     // the type scheme's key ("" the base)
    std::string name;
    std::string gameName; // what the installed game calls it, over `name`: the id of a string of its own ("1249") or a faction's nickname ("fc_or_grp")
    std::string dress;  // its arch dress (tools\bench\dresses\<file>; "" none: HUD 2's own cells)
    std::string drawn;  // the decided ids it draws, and what it does not draw yet (the report's line)
    std::string file;   // the file it was read from ("" the compiled base)
    // its parts over the base look: numbers by Look's member (LookNums' index), families' ends, the type key
    std::vector<std::pair<int, float>> nums;
    std::vector<std::pair<int, std::pair<uint32_t, uint32_t>>> fams;
    std::vector<std::pair<int, uint32_t>> cols; // Look's plain colours: 0 white, 1 tint, 2 dark, 3 sep
    std::string type;
    uint32_t sit[kSits][2] = {}; // its own frame ends per situation (0: the base's; calm: its calm)
    bool formSet = false;
    HouseForm form; // its panels' and chips' outlines and its ornaments (formSet false: PX4's)
    LifeHabit life; // its own calm motion
};
// the houses a host read (HouseRead per file); the base is never in it
struct HouseSet
{
    std::vector<HouseRow> rows;
};
// Look's numbers a house file may set, by name (the file's "look" member)
struct LookNum
{
    const char* key;
    float Look::*m;
};
const LookNum* LookNums(int& n);
// the compiled base row
const HouseRow& BaseRow();
// the row of an id in `set` ("" the base); null: none (LookFor draws the base and says so)
const HouseRow* HouseById(const HouseSet* set, const std::string& id);
// the look for a house in a situation over `base`; `said` (may be null): why the base was drawn instead
Look LookFor(const Look& base, const HouseSet* set, const std::string& house, int situation, std::string* said);
// ... and its own calm motion (a house with no row: the base's)
const LifeHabit& HabitFor(const HouseSet* set, const std::string& house);
// A house's file (one JSON object; members starting with '_' are notes; strict: a member it does not know, a wrong kind
// or a number out of range refuses the whole file with the reason):
// { "id": "LI", "name": "..", "dress": "<file>", "drawn": "..", "type": "LI",
//   "look": { "<LookNums key>": n, ... }, "fams": { "trim" | "group" | ...: [[r, g, b], [r, g, b]] },
//   "colours": { "white" | "tint" | "dark" | "sep": [r, g, b] }, "life": { "<a member of LifeHabit>": n, ... },
//   "situations": { "<SitName>": [[r, g, b], [r, g, b]] }, "chip": <outline>,
//   "panel", "ornaments", "reach": the version for the screen's left edge (the right edge's: its reflection),
//   "generic": { "panel", "ornaments", "reach" }: the version for anywhere else (h2_elements.h PanelSideAt), the same on both
//   sides; left out only when the left one is so itself. Either way a file whose generic version is not is refused }
// "panel": <outline>; "reach": [left, top, right, bottom], how far its ornaments reach outside it;
// "ornaments": [ { "kind": "line" | "ring" | "fill" | "circle" | "disc" | "rail" | "lens", "fam": "<family>", "w", "v", "r",
//                    "pow", "seg", "minH", "minW", "both": bool (each copy reflected too), "sits": ["<SitName>", ..],
//                    "rep", "repEvery", "repSub", "repMin", "repPlus", "repFloor": bool, "spread": bool, "repDx", "repDy", "repDf", "repDfy", "repDv",
//                    "pts": [ { "x": [anchor, f, u, p], "y": [anchor, f, u, p], "curve": "top" | "bottom" }, .. ] } ]
// <outline>: { "corners": [<corner> x 4: top-left, top-right, bottom-right, bottom-left], "small": [<corner> x 4], "smallH",
//              "top": { "curve": "arch" | "rise" | "eaves" | "crown", "amp", "pow", "n" }, "bottom": { "curve": "belly", "amp", "pow", "n" },
//              "tab": [half share, rise (, its middle's share of the width: 0.5)], "side": [out, half], "roundN" }
// <corner>: "square" | ["cut", dx, dy] | ["round", r] | ["step", a] | ["spur", dx, dy, ox, oy]; an anchor 0 / 1 / 2: the
// box's left (top) / middle / right (bottom)
bool HouseRead(const std::string& text, HouseRow& out, std::string& why);
// One house file's text added to `set` (HouseRead, its row's `file` = `name`), as every host reads its folder (the bench's
// tools\bench\houses\, the game's EXE\FLvibed\houses\; the host lists and reads the files, in their names' order): false,
// `set` unchanged and `said` grown by a line, when the file does not read or a file of its id was added before (that house
// then draws the base, said by the frame)
bool HouseAdd(const std::string& name, const std::string& text, HouseSet& set, std::string& said);
} // namespace h2
