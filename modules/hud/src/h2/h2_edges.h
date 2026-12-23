// HUD 2's top left and edges (plan_050 unit 10; lane_scratch\unit10\contenders.md): the Neural Net panel with its key chip
// and news dot, a new warning's answer's box on the D-pad cluster (the warnings themselves at each gauge: h2_gauge.h), the
// flight notice with the short notices, the context prompts (the pad prompt bar folded in) in their buttons' real shapes, the
// own ship's tag, the tooltip and who is talking - one element kind, `edges`
// (kElEdges, h2_edges.cpp), its rows told apart by id (h2_elements.cpp: nn, warnings, ownship, notice, prompts, tooltip,
// chat, spoken), whose LOOK is data: one EdgesLook handed in by the host (FrameIn::edges: the
// game's shipped file modules\hud\data\looks\edges.tsv, h2_game.cpp Looks; the bench's `flbench core
// --edges <tsv>`); none handed in, none of them is shown and no frame changes.
//
// What is code (his decided words): where each lives (the rows' homes, h2_elements.cpp), what each says by context (the
// Neural Net panel's lines as today's nav block, OW 1232 18b; a warning carries its answer, 19a, the button really bound,
// OW 1282; the notice its payouts and loot, 20a, the short notices with it, 19c; a prompt is its button in the real
// button's shape, 22a, centred in its row, OW 1435), the HoloHUD kit they are drawn with (h2_paint.h: the house's panel,
// the tablet's lines, the arch's cells for a bar, the install's pictures adapted by Painter::Pic, OW 1273). What is data
// (the look's file, read here, fails closed with the line): each element's form (a panel, a thin plate, bare words),
// its sizes and widths, whether it is shown at all (the own ship's tag "IF I chose to keep it", OW 1232 21b), each
// alert's words, colour, picture and consumable, the warnings' call seconds and beat, the prompts' centring.
//
// The ALARM colour (contenders.md: r10's damage red, README_r10.md section 3) is the family token `alarm`: drawn as the
// frame family of a copy of the look whose frame colours are ALARM's (Painter::With with that look), so no family is added
// to the painter's table (a builder's choice, said at the merge).
// Lengths in u (the panels' unit, h2_elements.h LiftU); words take the kit's own size floor.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_comm.h"
#include "h2_elements.h"
#include "h2_lookfile.h"
#include "h2_paint.h"

#include <string>
#include <vector>

namespace h2
{
// the elements of the kind (their rows' ids: kEdgeIds)
enum EdgeEl : int
{
    kEdgeNN = 0,
    kEdgeWarnings,
    kEdgeShip,
    kEdgeNotice,
    kEdgePrompts,
    kEdgeTip,
    kEdgeChat,   // the side chat (lane_scratch\hudlang\sidechat.md: S1 / S2 / S3 by the look; edges.chat[])
    kEdgeSpoken, // the line spoken to the player at the top centre with the comm head (D1 / D2; edges.spoken[])
    kEdgeTyping,  // the box the player types into, at the side chat's foot (edges.typing)
    kEdgeLetters, // the pad's letter block (core\ui\typeblock.h): the room it stands on, for the others to keep clear of
    kEdgeGoal,    // a new objective's bare line at the top centre (fin.objective, h2_edges_goal.cpp)
    kEdgeHead,    // the head of who speaks alone, where none of their line is drawn (h2_comm.h)
    kEdgeMan,     // the maneuver row for the player at the mouse (edges.maneuvers[], h2_edges_man.cpp)
    kEdgeMoves,   // the movement lane's prompts right of the target list (edges.prompts[] of lane 0; OW 2215 "Split by kind"):
                  // kEdgePrompts holds the use lane's left of the weapons
    kEdgeEls
};
constexpr const char* kEdgeIds[kEdgeEls] = {"nn",   "warnings", "ownship", "notice",    "prompts", "tooltip", "chat",
                                            "spoken", "typing", "letters", "objective", "comm",    "maneuvers", "moves"};
// a prompt's element: the movement lane's (lane 0) right of the target list, the use lane's (and one whose lane is not known:
// the one slot there was) left of the weapons
inline bool PromptIn(int el, const Fact<int>& lane) { return (el == kEdgeMoves) == (lane.Has() && lane.v == 0); }
// a form
enum EdgeForm : int
{
    kEdgePanel = 0, // the house's panel (Painter::HousePanel): body, raster, frame, emitter
    kEdgeThin,      // the same panel, one row high
    kEdgeBare,      // the words and marks alone (the Neural Net panel frameless: an emitter bar over its header; a notice:
                    // a base line under the block with an emitter bar at its end)
    kEdgeForms
};
// the ALARM token (a family value in the file: `alarm`; h2_paint.h kAlarmRed); the used-up AMBER (the warnings at each gauge, h2_gauge.h: a
// supply out; not a file value)
constexpr int kFamAlarm = 100, kFamAmber = 101;
// the old HUD 2's amber of a used-up supply (holo_fx.h kAmber19g; hud2_data.cpp lit the arm amber when used up or not
// fitted, docs\design\hud2_flight.md:101)
constexpr uint32_t kAmberRgb = 0xFFC478;
struct EdgeElLook
{
    bool show = true;   // drawn at all (a look may leave one out)
    int form = kEdgePanel;
    float text = 18;    // its words (u)
    float title = 22;   // its headline words (u)
    float pad = 10;     // its content from its outline (u)
    float pitch = 28;   // a row's height (u)
    float minW = 0; // its width by its words from this (u) to its row's width (layout.tsv)
};
// an alert's look (EdgeAlert's order, h2_edges_model.h)
struct AlertLook
{
    int fam = kFamAlarm;    // its subject's family (h2_paint.h Fam, or kFamAlarm): the picture by subject, the short notice's tablet
    std::wstring word;      // what it says ("MISSILE INCOMING")
    std::wstring out;       // its answer used up or not fitted ("NO COUNTERMEASURES - EVADE")
    std::wstring answer;    // its answer's action, beside the button ("FLARE")
    int art = 0;            // the install's picture of it (FrameIn::pictures' id; 0 none: the base look's triangle)
    int supply = -1;        // the consumable its answer uses (0 nanobots, 1 batteries, 2 countermeasures, 3 mines; -1 none):
                            // its count beside the chip
};
struct EdgesLook
{
    std::string key, note;
    EdgeElLook el[kEdgeEls];
    AlertLook alert[kAlerts];
    // ---- the Neural Net panel
    std::wstring nnTitle = L"NEURAL NET", lagWord = L"LAG";
    bool newsDot = true;
    float dot = 7;           // the news dot (u across)
    float diamond = 12;      // the objective's diamond (u; 0 none)
    int diamondFam = kFamIce;
    int protectCells = 6;    // the protected ship's bar (cells 10 u wide, 0 none)
    float protectH = 8;      // its cells' height (u)
    float emitter = 3;       // frameless: the emitter bar over the header (u high; 0 none)
    float sign = 22;         // the radiation sign (u)
    // ---- the warnings at each gauge (his cards of 9 Dec 11:29 and 21:09, lane_scratch\gaugewarn\design.md; h2_gauge.h): the
    // call seconds a new one beats and its answer's box on the D-pad cluster stays open (the alert card's own 3 s,
    // hud2_data.cpp Alert); the box's rows: their picture, their height at least (u)
    float callS = 3;
    float thinPic = 24, thinH = 36;
    // one beat for every part, on the clock (beatHz a second, 0: still; down to beatLow): the alarm red beating brighter and
    // thicker ("Alarm red, beats brighter", OW 9 Dec 11:14, the colour review's card 1), beatW its extra width at the beat's
    // peak (px at 1080; 0: brightness only)
    float beatHz = 0, beatLow = 0.75f, beatW = 1;
    std::wstring moreWord = L"+%d MORE"; // the state rows past the Neural Net panel's room, counted
    // ---- the side chat: its rows at most (0: none drawn, the room left empty); its rail: the
    // gap from it to the words (u), its width, a message's tick on it (u); a heard line's light, and its name's, and a name's dark outline over the words' (a standing's colour is darker than their white:
    // at their light and outline it read under 3 : 1); the quiet time after which the heard lines go (s); the name's size (u;
    // the words: the element's text)
    int chatLines = 0;
    int chatLeast = 3; // ... and at least, its room kept whatever else stands in its column (the maintainer, 19 Dec, OW 2271: "we MUST have at least several chat lines always visible")
    float railGap = 10, railW = 1.5f, railTick = 8;
    float heardA = 0.6f, heardNameA = 0.92f, nameEdge = 2, quietS = 6, nameText = 18;
    int fightHeard = 0;      // 1: a heard line stays (dimmed) in a fight too; 0: in a fight only the lines spoken now (sidechat.md 3.4)
    // ---- the spoken line at the top: the head of who speaks (h2_comm.h: its form, its size) and its words' column at most
    // (u); the words stand in pages of two rows (core\ui\linebreak.h)
    HeadLook head;
    float spokenW = 560;
    // ---- the typing box: what its two keys do
    std::wstring sendWord = L"SEND", closeWord = L"CLOSE";
    // ---- a new objective's arrival: the seconds its line stands (0: none announced), its width at most (u), its headline,
    // and the panel's row while the panel announces it (x its size)
    float objHold = 0, objW = 560, objBig = 1.5f;
    std::wstring objWord = L"NEW OBJECTIVE", objAgain = L"OBJECTIVE"; // (the second: the one that stands, shown again)
    float clockText = 24; // the speedrun clock's time (u)
    // ---- the notice
    int lootMax = 4;
    std::wstring creditsWord = L"CREDITS", fullWord = L"FULL";
    float baseLine = 1.5f;   // bare: the base line under the block (u) and the emitter bar at its end (u high, u long)
    float barH = 3, barW = 24;
    // ---- the prompts: (a) 0 every chip flush left, all on the row's middle line; (b) 1 also every chip centred on one axis
    int centre = 1;
    int promptMax = 3;
    // (a held button's mark is not a look's: the one hold mark HUD-wide, "HOLD [RB]", h2_lb.h LbHoldMark, 9 Dec 05:33)
    // ---- the own ship's tag: one row "NAME - CLASS" (else the name over the class)
    bool shipOneRow = false;
    // a state's form in the Neural Net panel (the maneuver, RADIATION): 1 each a tablet, its word between two lit lines, no
    // outline ("Word between lit lines", OW 9 Dec 11:23, the colour review's card 2); 0 as unit 10 drew it (the maneuver in
    // an outlined chip, the radiation bare)
    int stateForm = 1;
    // ---- the tooltip: its offset from the point it names (u), its width at most (u; longer words on more lines), how dark its plate is
    float tipDx = 16, tipDy = 16, tipMaxW = 240, tipFill = 0.94f;
};
// the look `key` (empty: the first, the one worn) of its file's text (modules\hud\data\looks\edges.tsv; h2_lookfile.h); false
// (and why, with the line) on anything it does not read
bool ReadLook(const std::string& text, const std::string& key, EdgesLook& out, std::string& why, Drafts drafts = Drafts::Refused);
// what a look draws, as a key (in each element's kept block's key)
uint64_t EdgesLookKey(const EdgesLook& k);
struct FrameIn;
struct Ctx;
// THE CONTACT LIST'S HARD CAP (the maintainer, 19 Dec, OW 2271: "the target list (which must have a hard cap)", several chat lines
// "always visible, no matter the size of the HUD preset"): the height left to it (px) under what its column keeps over it - the
// Neural Net panel with its layout row's rows, the side chat's chat_least lines, the typing box with both its rows, the layout's
// keep between. Of the size alone, never of what stands there now, so the list's cap never moves; the same in base px on every
// screen. A very large number: no look, or no chat under that panel in the layout
float ListRoom(const FrameIn& in, Painter& p, float u, float H);
// the contact list at its hard cap, its frame in it (px): its one-line rows (CapRows), the filter tabs over them where the mouse
// picks the filter, and what its two rows that always stand ask over that cap with the longest names listed (whole: OW 2226); 0: no
// list in the layout (h2_panels_list.cpp). What is left over it is the Neural Net panel's, so that panel, the chat's least lines,
// the typing box and the list never meet, whatever each shows
float ListTallest(const Model& m, const FrameIn& in, Painter& p, float u);
// the names of the contacts and the allies listed, for the key of what ListTallest was found for
uint64_t ListNamesKey(const Model& m);
struct ElementOut;
// a new objective's arrival is on and its bare line (the element `line`) does not stand: the Neural Net panel announces it
// (h2_frame.cpp Announce: the frame placed again with ElementOut::announce)
bool EdgesAnnounce(const Model& m, const FrameIn& in, const LifeNow& life, const ElementOut& line);
// HOW FAR WHO SPEAKS CAN REACH from the screen's middle, to either side, out of its top edge (px; no look: 0): the words alone at their widest,
// whoever speaks and whether anyone does - so what is laid out beside it stays as it is while a line
// comes and goes
float SpokenReach(const FrameIn& in, float u);
// element `n` is the head alone, and one of those placed before it is the spoken line, laid with the speaker's head in it (BodySpoken's own answer, its
// room asked): the head does not stand alone then. No room for the head in the line: it stands alone
bool HeadInLine(const ElementOut* els, int n);
// the Neural Net panel `e` at its last draw: its RADIATION row drawn, TRACTOR ACTIVE drawn whole in its info row, the rows of mods' alerts
void NnDrew(const ElementOut& e, bool& radiation, bool& tractor, int& mods);
// what the Neural Net's title line says at its right end: the situation (h2_house.h SitWord), else that another player asks for something
// (it stands whatever parts of the HUD are off); null: nothing
const wchar_t* TitleWord(const Model& m);
// the ship the mission has the player protect stands under the goal, its name and its hull (the maintainer, 21 Dec 2026: "an
// unexplained, non-contextual and non-dynamic shield(?) meter"): while that hull is hurt, or something threatens (h2_house.h SitPeace
// not); whole in calm flight it says nothing, and without its name it is not shown
bool ProtectShown(const Model& m);
} // namespace h2
