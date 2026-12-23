// LIVE SHIPS IN THE HUD: wherever it shows a ship, the ship itself - the real model with its textures, guns and damage, drawn again
// from an eye of ours - under its wire (the maintainer, 10 Dec 2026 20:39). Here what no host does differently:
//   ShipAsk     who (the space object), how large, seen how, whose side, what happens to it: all an element says
//   ShipCells   the pictures kept, a CELL a ship in one texture: who has a place, which are made again in this frame (a few a frame,
//               by time, so a fight of twenty ships costs what its rate says and no frame more than another)
//   ShipLook    how it looks, all of it data (modules\hud\data\looks\ships.tsv): the lamps, the wire's lines by kind, and the PASSES
//               that lay the paint, the wire and their light over one another
// The host (the game: h2_livecells.h; a bench may fill the same cells by its own drawing) makes of a cell that is due a paint picture
// and a wire picture, side by side with the others due, and lays them into its place by the passes. An element then draws one quad.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_lookfile.h"
#include "h2_shipwire.h"
#include "h2_sphere.h"

#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
// ---- THE LOOK
enum CellUse : int // where a picture stands: the target's card, a mark on the threat sphere, or the own ship in a page's pane
{
    kCellCard = 0,
    kCellMark,
    kCellOwn,
    kCellUses
};
// the own ship's ShipSeat::id: the player's ship wherever it is, in space or in a base's room (the host finds it: it has an object in space only)
constexpr uint32_t kOwnShip = 1;
// what a lamp's direction is told in: the picture's own axes (right, up, toward the eye), or the own ship's (right, up, back), so the
// light stays where it is as the ships turn
enum LampFrame : int
{
    kLampEye = 0,
    kLampShip
};
struct CellLamp
{
    V3 to;               // from the body to the lamp
    int frame = kLampEye;
    uint32_t rgb = 0xFFFFFF; // kSideRgb: the ship's side
    float light = 1;
};
// A pass lays a shape over what the cell holds: `what` in `colour`, spread by `soft` or taken round the edge, cut by `inside`, its
// strength times what happens to the ship (`when`)
enum PassWhat : int
{
    kPassPaint = 0, // the ship as the game draws it
    kPassBody,      // its shape, one colour
    kPassWire,      // its lines in their own colours
    kPassLines,     // ... their shape, one colour
};
enum PassHow : int
{
    kPassOver = 0, // laid over
    kPassAdd       // its light added; nothing behind the picture is covered by it
};
enum PassInside : int
{
    kPassAll = 0,
    kPassOn // on the body alone (beside it alone: laid before the paint, which covers it. The older dgVoodoo does not turn an alpha round)
};
enum PassWhen : int
{
    kPassAlways = 0,
    kPassNew,    // ShipAsk::came
    kPassHit,    // ShipAsk::hit
    kPassChosen, // ShipAsk::chosen
    kPassLaunch, // ShipAsk::launch
};
enum PassShape : int // how a pass's copies lie
{
    kPassBlur = 0,
    kPassRing, // all of them at its distance: the shape's edge, not its blur
    kPassSoft  // a blur of what is drawn softer first (a quarter of its size): for a light wider than a line
};
struct CellPass
{
    std::string name;
    int what = kPassPaint, how = kPassOver, inside = kPassAll, when = kPassAlways;
    uint32_t rgb = 0xFFFFFF;  // (the paint and the wire: times their own) ; kSideRgb: the ship's side
    float light = 1;          // 0 .. 2
    float px = 0, share = 0;  // how far it is spread: px at 1080 lines, and a share of the picture's size; 0: not at all
    int taps = 1;             // ... by so many copies
    int shape = kPassBlur;
};
struct ShipLook
{
    std::string key, note;
    float fine = 2;        // the pictures are drawn so many times larger than shown, at most
    float fineMost = 900;  // ... up to this side (px), so a 4K card is not drawn at 1200
    float perSecond[kCellUses] = {0, 30, 30}; // each made again so many times a second; 0: every frame
    float calm = 5;        // ... one that looks as it did
    float coarse = 30;     // a mark's model is the one the game draws of a ship so many times farther off; 1: the finest (as the card's)
    float least = 2;       // a thing mounted on it that is less than so many px (at 1080 lines) from its middle to its end is left out
    float ambient = 0.28f;
    std::vector<CellLamp> lamps; // three at most (the game's renderer sets as many)
    WireStyle wire;
    float beatHz = 2, beatLow = 0.55f; // a part nearly lost: its lines' and its wash's beat
    float wash[2] = {0.3f, 0.45f};     // a hurt part's faces in its colour, by how much it lost
    std::vector<CellPass> passes;
};
bool ReadLook(const std::string& text, const std::string& key, ShipLook& out, std::string& why, Drafts drafts = Drafts::Refused);
// kMostPasses: a look's lines, the size of the passes' array (h2_livecells.cpp LayAll). It bounds no cost: a pass no cell turns on
// (PassOn: its moment not now) sends nothing (render_picture.cpp Lay). How it grows: not by a larger number; the moments' passes
// (new, hit, launch) become one set lit in the moment's colour, as the baked mark's three tints are one rule (h2_threatmark.cpp
// DrawThreatMark), and the bound moves to what one picture turns on at once
constexpr int kMostLamps = 3, kMostPasses = 16, kMostTaps = 24;

// ---- WHAT AN ELEMENT ASKS
struct ShipAsk
{
    uint32_t id = 0;      // the space object
    int use = kCellMark;  // (one ship may stand in both)
    int px = 0;           // its picture's side on the screen: the body fills it as `half` says
    // the eye: the ship's axes (right, up, back: its nose is -z) as the picture's (right, up, toward the eye), by rows, for column
    // vectors; how far the eye is from the ship's middle, over the way from there to its farthest point (near: large foreshortening;
    // 10: hardly any); the picture's half side over what holds the ship whole however it turns (1: just that)
    float turn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    float eye = 6, half = 1;
    // over 0: it stands still and is framed by itself, as large as a band across the picture's middle holds it, so high over the
    // picture's side (`half` asks nothing then)
    float tall = 0;
    float lamp[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // the own ship's axes as the picture's (kLampShip)
    uint32_t rgb = 0xFFFFFF; // its side's colour
    float came = 0, hit = 0; // 0 .. 1: new here, hit
    float launch = 0;        // 0 .. 1: it launched at us (a mark's: the baked mark's white, h2_threatmark.h)
    bool chosen = false;     // the target
    float drawn = 2;         // WireView::drawn
    float fx = 1;            // the flashes' share (its element's LifeNow::fx): a part nearly lost beats at it
    float glow = 1;          // the light round it and its lines (h2_paint.h Look::glowK): the passes that only add a soft one, always
    std::vector<TargetPart> parts;   // what is not whole (the model's: Target); empty: all whole
    std::vector<TargetMount> mounts;
};
// a picture's place: its box in the texture (shares of its side), a margin round the ship's `px` in it for the light round it
struct ShipPic
{
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    float margin = 0; // px
    bool there = false; // it holds the ship; else nothing yet: the next frame's does
    bool none = false;  // none can be made of it: the element draws its stand-in
};

// ---- WHAT A FRAME IS HANDED (FrameIn::ships): each picture the last frame asked for, where the host had it once it made what was due;
// a copy, so the frame reads it however it is built. An element shows the live ship when its picture is `there`, else what it drew without
struct ShipPics
{
    struct One
    {
        uint32_t id = 0;
        int use = 0, px = 0; // (as asked)
        ShipPic pic;
    };
    std::vector<One> all;
    std::string why; // none handed in at all, and why (the host drew no texture after the last frame); "" else
    // the picture of `id` in `use`, asked at about `px` (a cell keeps the size it was made at within a few parts of a hundred:
    // ShipCells::Want); null: none asked so
    const ShipPic* Of(uint32_t id, int use, int px) const;
    // what an element's kept block takes of it (its place, its side, whether it is there): another number whenever that changes; 0 none
    uint64_t Key(uint32_t id, int use) const;
};
// The asks of a built frame's shown elements (ElementOut::seats), each filled from the model: how the ship is turned to the eye, its
// side's colour, what it has lost. A seat whose object the model does not show there now is left out
void ShipsAsked(const Frame& f, const Model& m, std::vector<ShipAsk>& out);
// ... one seat's: false and why it is left out (ShipsAsked's one rule)
bool SeatAsk(const ShipSeat& s, const Model& m, ShipAsk& out, const char*& why);
// a threat lying so (its nose and top in the own ship's frame) as the sphere's eye sees it: ShipAsk::turn; and the own ship's axes
// as that eye sees them: ShipAsk::lamp (the light stands where it stands round the own ship, whatever the threat does)
void MarkTurn(const Eye& eye, const V3& nose, const V3& up, float (&turn)[9], float (&lamp)[9]);

// ---- THE CELLS (one thread's)
struct ShipCell
{
    ShipAsk ask;        // the newest
    int margin = 0;     // px round ask.px
    int x = 0, y = 0, room = 0; // its place in the texture
    double wanted = 0;  // when it was last asked for
    double made = -1e9; // ... and made
    bool anew = true;   // it is to be made in this frame: new, or at another size
    bool fresh = true;  // its place holds another's picture, or none: cleared if it is not made
    ShipAsk of;         // what it was made for
    std::string why;    // no picture can be made of it ("": one can, as far as is known)
    double tried = -1e9; // ... and when that was found
    const char* waits = nullptr; // not made in its turn and tried again in the next (the host's words: its lines being read); null: none said
    uint32_t serial = 0; // another for every cell begun: what a host keeps of it goes with it
    int Side() const { return ask.px + 2 * margin; }
};
class ShipCells
{
  public:
    static constexpr int kBlock = 32; // places are so many px (texels) a step
    // ---- an element's side. False: no room for it, or no host draws any
    bool Want(const ShipAsk& ask, double t, const ShipLook& look, ShipPic& out);
    // ... the picture of one asked, as it stands now (after the host made what was due); false: it has no cell
    bool Seen(const ShipAsk& ask, ShipPic& out) const;
    // ---- the host's side: a screen so high; the side of the texture it is to have (0: none can be had)
    void Screen(float H);
    void None() { side_ = 0; }
    int Side() const { return side_; }
    float Scale() const { return scale_; }
    // those to make again now: every one without a picture, then those whose time has come, the longest waiting first, as many as
    // fit side by side on a surface `w` x `h` texels, each `fine` times its size (Fine). `at`: where each goes on it
    struct Due
    {
        ShipCell* cell;
        int x, y, side; // on the surface
        float fine;
    };
    void Pick(double t, const ShipLook& look, int w, int h, std::vector<Due>& out);
    void Made(ShipCell& c, double t);
    void Failed(ShipCell& c, double t, const std::string& why);
    // the places that hold what is another's, x0 y0 x1 y1 each: to be cleared, by whoever calls, before anything is laid (said once)
    struct Box
    {
        long x0, y0, x1, y1;
    };
    void ToClear(std::vector<Box>& out);
    void Lost();  // the texture went with its device: every picture is gone, the places stay
    void Clear() { cells_.clear(), taken_.clear(), blocks_ = 0; } // (0: the next Want lays the places anew)
    const std::vector<ShipCell>& All() const { return cells_; }

  private:
    void Answer(const ShipCell& c, int px, ShipPic& out) const;
    bool Place(ShipCell& c, int side);
    void Free(const ShipCell& c);
    void Mark(const ShipCell& c, bool on);
    std::vector<ShipCell> cells_;
    std::vector<uint8_t> taken_; // blocks of the texture
    int blocks_ = 0, side_ = 0;
    float scale_ = 1;
    double step_ = -1;   // the last Pick's time
    float owed_[kCellUses] = {}; // pictures a use may have made, carried over
    uint32_t serial_ = 0;
};
// the margin a look's light needs round a picture of `px`, px
int CellMargin(const ShipLook& look, int px, float scale);
// how much finer than shown a cell of that side is drawn
float Fine(const ShipLook& look, int side);

// WHY A SEAT SHOWS ITS STAND-IN (the card: its wire view) and not the live ship: the first seat of the built frame `f` whose picture was
// not `there` in what the frame was handed (`pics`), and why, from the cells as the host left them after the last frame (before this
// frame asks again). `waits`: it comes by itself (a seat new here, a picture not made yet); else not until what is said changes.
// False: every seat showed its ship. For `hud2 core status` and the log (h2_game.cpp)
struct ShipNotShown
{
    uint32_t id = 0;
    int use = 0;
    std::string why;
    bool waits = false;
};
bool ShipsNotShown(const Frame& f, const Model& m, const ShipPics& pics, const ShipCells& cells, ShipNotShown& out);

// ---- A PASS AS TRIANGLES: for the fixed-function card and for a bench's own loops alike. Texture 0 the pass's source at (u0, v0), texture 1
// the paint at (u1, v1) for `inside`
struct PassVtx // XYZRHW | DIFFUSE | TEX2
{
    float x, y, z, rhw;
    uint32_t col; // what the source is multiplied by
    float u0, v0, u1, v1;
};
// does the pass draw anything for this cell
bool PassOn(const CellPass& p, const ShipAsk& a);
// ... as triangles: from its place on the surface (`surfW` x `surfH`) to its place in the texture
void PassQuads(const CellPass& p, const ShipCells::Due& d, float scale, float surfW, float surfH, std::vector<PassVtx>& out);
} // namespace h2
