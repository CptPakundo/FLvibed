// HUD 2's element kinds (HUD2CORE): what h2_frame.cpp calls per kind - its size, the keys of its blocks, its painting -
// and the parts the kinds share (a meter of cells lit as a range, a moving part made once and moved by a copy).
// h2_panels_card.cpp, _list, _weapons and _pad hold the panels' kinds, h2_panels.cpp what they share, h2_arch.cpp the arch's.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_frame.h"

namespace h2
{
struct Size
{
    float w = 0, h = 0; // 0 high: nothing to show (why in `none`)
    int rows = 0;
    const char* none = nullptr;
    const char* need = nullptr; // nothing to show for a look the host did not hand in: its name in FrameIn ("edges")
    bool circle = false; // its outline a circle (cx, cy, r) under the bottom row, not its box
    float cx = 0, cy = 0, r = 0;
    float over = 0, overW = 0; // ... the room a panel of its own takes over the circle's crown, shown or not (px; the arch: its plate): how high, how far to each side
    float gap = 0; // the room it keeps from what it slides under or over when giving way (px; 0: flush); Home::Under: and from its parent
    // the room under it what stands in its column leaves free (px): the least of what hangs from it (the side chat's chat_least
    // lines and the typing box under the Neural Net panel: h2_edges.cpp ChatKeeps). What hangs there itself reads none of it
    float keeps = 0;
    float drawer = 0; // how much of `w` is its open drawer's, on its side toward the screen's middle (px): who speaks overlaps it (ElementDef::overDrawers)
    float reach[4] = {}; // how much of the box its house's ornaments take outside its outline (px; left, top, right, foot): a drawer hangs from the outline (ElementDef::drawerDown)
    float x = 0, y = 0; // Home::Given: where it stands (px)
    // the width its row's w gave it (px, row.w x u: its full width, the most a trimmed one takes; its reach not counted); 0: its
    // measure reads no w (it measures its own). An editor's side drag moves w by what it moves this (the bench's places)
    float wFrom = 0;
};
struct KindFns
{
    // its size with `rows` rows at most (a list's give-way); `e` its element (a kind may keep what it solved there).
    // A panel's is asked any number of times a frame and answers the same each time: nothing in it moves on with the asking;
    // a mark's (Home::Screen) is asked once, when the panels stand (h2_frame.h Frame::Pass), so it may step its state. A
    // panel whose rows do not depend on its content (card, list, weapons; the pad's measures read its entries, so they still
    // ask theirs when first shown) lays out its rows (asks its type) before it says it has nothing to show: the type of an
    // element not shown yet is
    // made in the frame its layout is first measured, never in the frame it first shows (the card's first target: 1.6 ms of
    // rasters at 3840 x 2160, flbench core --time's target); the type is never placed in the atlas until drawn
    Size (*measure)(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float b, float W, float H, int rows);
    // what its kept block, its words block and its live slots are made from (`words`: what `words` below paints reads; a
    // kind without it leaves it as given)
    void (*keys)(const Model& m, const ElementOut& e, Hash& kept, Hash& words, Hash& live);
    // its kept block (with `c.chrome`), its words block (with `c.w`) and its live slots, each frame one of them changes
    void (*paint)(Ctx& c);
    // it has a words block: what it says that changes when its chrome does not (a target switch: the card's name, class and
    // faction rows, the list's header and rows), so the chrome is not made again with it. Its paint draws it with the
    // painter Ctx::w (given whenever its words key changed) where it always drew it, after calling Ctx::Words there in
    // every frame (its place in the layers' order, its unknowns' context): the same order of draws in every layer and of
    // the atlas's use (the same texels in the same places), so the same picture
    bool words;
    // it draws the ship's own looks: the meters' patterns (FrameIn::patterns, patternMotif) and the cruise colour
    // (Look::cruise, cruiseAlarm). Only such a kind's keys hold them (Frame::Build), so a new shield makes no panel again
    bool ship = false;
    // the slot of the pictures it shows (h2_pictures.h; null: none), so a picture that comes late makes no other block again
    const PicSlot* pics = nullptr;
    // (a second: the edges' buttons, kPicIcon. Its cost: a frame a button's picture comes in - or its atlas item is made: the
    // key holds ItemsMade - makes every shown row of the kind again, as a late warning picture (kPicWarning) does: on the
    // bench's fight + mode bar scene at 1920 x 1080 nn 4,332, maneuvers 3,054, notice 1,218, prompts 690 kept vertices: 9,294
    // sent in that frame, by their counts summed (a hover, measured, remakes the mode bar alone: 3,296-3,350 sent; 13 Dec). A load's burst: that per frame its
    // pictures land in (the worker hands them as read, h2_pics.cpp Icons), then none. Not measured in the game)
    const PicSlot* pics2 = nullptr;    // its size with `rows` rows at most, full, whatever it holds now, in its full form `form` (0 and up; none of that number: 0
    // high): the place kept for it in calm holds them all (h2_sense.h, ITS PLACE IS KEPT; null: a kind calm never hides whole)
    Size (*most)(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, int form, int rows) = nullptr;
    const PicSlot* pics3 = nullptr; // (a third slot, as `pics`: the windows' ship of a save)
    // how high it can ever stand (px, its reaches in it), whatever it shows now: what a panel in the same corner's column leaves it, so that panel's
    // layout is no matter of the fight (ElementOut::high; null: no other asks)
    float (*tall)(const Model& m, const FrameIn& in, Painter& p, float u) = nullptr;
    // how wide it may stand with what the player has, shown or not (px, its reaches in it; 0: nothing of its own to say): what stands beside a corner's
    // panel keeps clear of that where it is more than its cap, so it stays where it is as the panel comes and goes (null: its cap alone)
    float (*wide)(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u) = nullptr;
};
const KindFns& KindOf(ElementKind k);
// words measured once and kept (a trim, a panel's size by its words): the key they are kept for - the scale, the look's type
// and voices and the outline's version, what a word's room is measured in, over the words' own hash
inline uint64_t TrimKey(Hash h, const Painter& p, float u, const FrameIn& in)
{
    const Look& k = p.LookOf();
    return h.F(u).I(p.Side()).Bytes(k.type, sizeof k.type).Bytes(k.role.data(), sizeof k.role).I(in.buttons ? 1 : 0).h;
}

// the kinds (h2_panels_*.cpp, h2_arch.cpp)
float TallCard(const Model&, const FrameIn&, Painter&, float u); // (KindFns::tall)
float WideWeapons(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u); // (KindFns::wide)
float WidePad(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u);
float TallPad(const Model&, const FrameIn&, Painter&, float u);
Size MeasureCard(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysCard(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintCard(Ctx&);
Size MeasureList(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
Size MostList(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, int form, int rows);
void KeysList(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintList(Ctx&);
Size MeasureWeapons(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysWeapons(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintWeapons(Ctx&);
Size MeasurePad(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysPad(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintPad(Ctx&);
Size MeasureArch(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysArch(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintArch(Ctx&);
bool ArchDrewDown(const ElementOut&); // (its SHIELDS DOWN as drawn now: h2_game.cpp ShieldsDownDrew)
Size MeasureMiddle(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows); // (h2_middle.cpp)
void KeysMiddle(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintMiddle(Ctx&);
Size MeasureTravel(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows); // (h2_travel.cpp)
void KeysTravel(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintTravel(Ctx&);
Size MeasureNavLine(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows); // (h2_navline.cpp)
void KeysNavLine(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintNavLine(Ctx&);
// the pad's LB layer (h2_lb.cpp): one measure, keys and paint for its four kinds (nearest, picker, goals, lbhints)
Size MeasureLb(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysLb(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintLb(Ctx&);
// the "entered sensor range" cue's bracket at the object, or its chevron at the edge (h2_sense.cpp)
Size MeasureSense(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysSense(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintSense(Ctx&);
// the threat sphere (h2_sphere.cpp)
Size MeasureSphere(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysSphere(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintSphere(Ctx&);
Size MeasureEdges(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows); // (h2_edges.cpp)
void KeysEdges(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintEdges(Ctx&);

// the docked pages, menus and pop-ups (h2_window.cpp)
Size MeasureWindow(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysWindow(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintWindow(Ctx&);
// the subtitles (h2_subs.cpp)
Size MeasureSubs(const Model&, const Row&, ElementOut&, const FrameIn&, Painter&, float u, float b, float W, float H, int rows);
void KeysSubs(const Model&, const ElementOut&, Hash&, Hash&, Hash&);
void PaintSubs(Ctx&);

// ---- shared parts
// A house's arch dress as a key (0: none): the dress is the host's, read once - its name, file and outlines stand for its
// contents. The look's key holds it (Frame::Build), and the arch's kept cells are made for it (h2_arch.cpp Dress).
uint64_t DressKey(const archdress::Dress* d);
// A kept sub-block (h2_frame.h Sub): the one of `key` (what it says, how wide, its sizes; the look and the atlas are added
// here), painted by `paint` at (0, 0) only when no sub-block holds that key, copied to (dx, dy) - whole pixels - and cut at
// `cut` (x0 y0 x1 y1) in the vertices. Cutting in the vertices costs no device state and no draw; Direct3D 8 has no
// scissor rectangle (it came with 9). How many an element keeps out of sight: kSubsKept
constexpr size_t kSubsKept = 64;
struct Box4
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
// `kept` as the page's panels along the top edge stand now, laid out again only when something of them changed (h2_window.cpp)
const std::vector<TopPanel>& TopPanelsOf(const Model& m, const FrameIn& in, Painter& p, float u, float W, float H, TopPanels& kept);
// the sub-block of this key, marked used; `again`: it must be painted (into its form, emptied)
Sub& SubFor(Ctx& c, uint64_t key, bool& again);
void SubPlace(Sub& s, float dx, float dy, const Box4& cut);
// the triangles of `from` moved by (dx, dy) and cut at a box, appended to `to`: the colour and texture run on across a cut
void CutInto(const std::vector<V>& from, float dx, float dy, const Box4& cut, std::vector<V>& to);
void CutTriangle(const V (&t)[3], const Box4& cut, std::vector<V>& to); // ... one of them, where it stands
// what `ls` holds from `from[layer]` on (and its outlines from `frames` on) cut at the line y: only what stands under it is left, its
// runs of the light map with it (a drawer's panel, open to the edge it hangs from: its top line and corners, painted over that edge)
void CutOver(Lists& ls, const size_t (&from)[kLayers], size_t frames, float y);
void CutShape(const V* t, int corners, const Box4& cut, std::vector<V>& to);  // ... three or four corners in their order, outward everywhere
// the triangles of each layer of `o` from `from[layer]` on that lie wholly inside `box` taken away (Ctx::hidden: what covers
// an element's own block), the light's runs (Lists::lit) told
void CutAway(Lists& o, const size_t* from, const Box4& box);
template <class F> void Kept(Ctx& c, uint64_t key, float w, float h, float dx, float dy, const Box4& cut, F&& paint)
{
    // what covers the element (Ctx::hidden): a block wholly under it is not drawn, its sub-block left unused this frame; one it
    // takes from a side, the block's whole height or width, is cut there (a letter's soft edge counted: 4 u round the block)
    Box4 at = cut;
    if (const float* o = c.hidden; o[2] > o[0])
    {
        const float m = 4 * c.u, x0 = std::max(dx - m, cut.x0), y0 = std::max(dy - m, cut.y0), x1 = std::min(dx + w + m, cut.x1), y1 = std::min(dy + h + m, cut.y1);
        const bool across = o[1] <= y0 && o[3] >= y1, down = o[0] <= x0 && o[2] >= x1;
        if (across && down)
            return;
        if (across && o[2] >= x1 && o[0] > x0 && o[0] < x1)
            at.x1 = o[0];
        else if (across && o[0] <= x0 && o[2] > x0 && o[2] < x1)
            at.x0 = o[2];
        else if (down && o[3] >= y1 && o[1] > y0 && o[1] < y1)
            at.y1 = o[1];
        else if (down && o[1] <= y0 && o[3] > y0 && o[3] < y1)
            at.y0 = o[3];
    }
    bool again = false;
    Sub& s = SubFor(c, key, again);
    if (again)
    {
        Painter q = c.p.With(s.form);
        q.Into({0, 0, w, h});
        paint(q);
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    SubPlace(s, dx, dy, at);
}
// Another ship's bar, low (25 % and under, while anything is left): its lit cells beat red by the rule of every low bar (hud2_bars.h
// LowBar), the own ship's row on the arch as strongly. Its own slot, painted once as long as `key` stands, its beat the slot's light.
// LowSlot: the list to paint it into, null: nothing to paint (always asked, so the slots after it keep their places); `bar`: whose bar
// it is (h2_life.h LowKey; 0: nobody's, never low)
Lists* LowSlot(Ctx& c, uint64_t key, uint64_t bar);
void LowPaint(Ctx& c, Lists& out, const std::vector<std::vector<P>>& cells, float lit, int fam);
// A meter: its cells in the order they light (`mirror`: two halves, each from the middle out, lit together: kept as the
// first half reversed then the second, so the lit cells are one run). In the chrome: every cell's bed and hollow form
// (or the row's unknown form) and every cell's lit overlay into the kept cells list; each frame: the lit run (a span) and
// the partial cell (a slot, its alpha scaled). `id` tells a kind's meters apart; `bar`: LowSlot's (0: a meter with no low beat of its own, as the arch's rows)
void Meter(Ctx& c, int id, const std::vector<std::vector<P>>& cells, bool mirror, int fam, const Fact<float>& value, const char* fact, uint64_t bar = 0);
// a cell of convex parts (a house's chevron: two) round one outline (Painter::CellOf)
struct CellShape
{
    std::vector<std::vector<P>> parts;
    std::vector<P> outline;
    // a lit outline cell's rim along each edge of `outline` (outline[i] -> outline[i + 1]): 1 drawn, 0 its neighbour's (two
    // cells locked together share one hairline, drawn by the one on the crown's side: h2_arch.cpp DressCells); empty: all
    std::vector<float> rimK;
    // (a house's cell, h2_arch.cpp DressCells; 0 otherwise) its slot's middle angle from the crown's line (radians, its
    // side's way positive: the unsheared middle, a = 0, at the lean's pivot), the row's pitch along its middle (px) and the
    // lean's pivot radius (px) - the house's motif copies lie in the cell's own frame (h2_arch.cpp CopiesPattern)
    float slot = 0, pitch = 0, pivotR = 0;
    // (a house's cell) its band's middle radius and half height (px): the plain cell a warped motif is laid in
    // (archdress::Motif::warp)
    float bandR = 0, bandHalf = 0;
    // (a house's cell) its material marks laid in the cell as its outline is (archdress::Row::marks: Blood Dragons' gold
    // lace knot), each convex, in its colour, strength and unlit light (Meter lays them); empty: none
    struct Mark
    {
        std::vector<P> pts;
        uint32_t rgb = 0;
        float alpha = 0, unlit = 1;
    };
    std::vector<Mark> marks;
};
// `overAt`: places for its pattern (MeterOverSlots), kept before what is painted over the lit cells in slots of its own (the arch's
// effects), so the pattern stays under them; -1: a straight bar's, laid where the meter stands. In the kept ink the pattern of a row
// not full cuts that layer's run: a draw more a band (h2_frame.cpp Plan). A caller that kept them hands them to one Meter each paint
constexpr int kOverSlots = 7;
int MeterOverSlots(Ctx& c);
void Meter(Ctx& c, int id, const std::vector<CellShape>& cells, bool mirror, int fam, const Fact<float>& value, const char* fact, uint64_t bar = 0, int overAt = -1);
// The cells of a straight bar from (x0, y0) to (x1, y1) high `h` (n cells, a gap of `gap` between, slanted `slant`).
std::vector<std::vector<P>> BarCells(float x0, float y, float x1, float h, int n, float gap, float slant);
// A moving part (made once into the element's template slot `id` at the origin, then copied moved by dx, dy into a slot)
Lists* PartTemplate(Ctx& c, int id);
void PartAt(Ctx& c, int id, float dx, float dy);
// the words a value shows
std::wstring Dist(float metres);
// the widest word Dist gives to 999km at `px` in the painter's voice (each figure the font's widest): the one room every panel
// keeps for a range, so its column stands still as the range changes; `role` >= 0: in that role's voice (RoleAs)
std::wstring DistWidest(Painter& p, float px, int role = -1);
std::wstring Upper(const std::wstring& s);
// A PANEL CLOSED TO ITS TITLE BAR (ElementOut::closed; core\ui\hudparts.h): one bar for the Neural Net, the target card, the target list and
// the weapons box, in the panel's own frame and as wide. A mark that points where the panel opens, its title, and the one thing that changes:
// the news dot, the target's standing, how many are hostile, the weapon group in use. Its height (px, the frame's reach in it), and its kind
float ClosedHeight(Painter& p, float u);
const struct KindFns& ClosedKind();
// WORDS PAST THEIR ROOM, the flight HUD's one rule: they go on under their first line, whole, and their panel grows by those
// lines. `s` in the lines it asks at `px`, the first `first` px wide, the others `room`: broken at the last space that fits, a
// word wider than a line between its letters (core\ui\linebreak.h Rows), measured in the widest of `roles`' voices and in the one
// base's px, so a text breaks alike on every screen. `most`: the lines its panel's own limit leaves it (0: as many as it asks);
// only there are words cut, the last line ending in "..." `end` px before its room's (a caller whose last words are a number keeps
// them in a line of their own)
std::vector<std::wstring> WordLines(Painter& p, std::initializer_list<int> roles, const std::wstring& s, float px, float first, float room, int most = 0, float end = 0);
// from a line to the next one of the same words: the capital and the descenders over it, whole base px up
float LineStep(Painter& p, int role, float px);
// a ship's or speaker's name as Word sets it (tone 0) in the one name colour rule (h2_model.h NameRgb: its standing's
// colour, a character's own colour kept; white when unknown); its width. `name` the whole name (`s` may be
// it cut to fit). Its key: the attitude, the name and NameKeys.
inline float NameWord(Painter& p, const Model& m, const Fact<int>& attitude, const Fact<std::wstring>& name, float x, float y,
                      const std::wstring& s, float px, const char* anchor, float tier = 1)
{
    uint32_t rgb = 0;
    bool own = false;
    return NameRgb(m, attitude, name, rgb, own) ? p.WordIn(rgb, false, x, y, s, px, anchor, tier)
                                                 : p.Word(x, y, s, px, anchor, tier);
}
// what a name's colour reads besides its attitude and name (a block drawing names keys these)
inline void NameKeys(const Model& m, Hash& k)
{
    k.Fact(m.travel.colours.hostile).Fact(m.travel.colours.friendly).Fact(m.travel.colours.neutral).I(m.travel.colours.set);
    k.I(static_cast<int>(m.characters.size()));
    for (const Character& c : m.characters)
        k.Fact(c.name).Fact(c.rgb);
}
} // namespace h2
