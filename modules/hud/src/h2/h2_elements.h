// HUD 2's elements (HUD2CORE; design.md section 2): one row each, scene-general - the flight HUD's arch and panels today,
// the docked pages, windows and menus of units 13-16 as more rows of the same kind. What an element IS is code (ElementDef:
// its kind, scenes, z band, pad focus, the facts it reads; h2_elements.cpp kElements); WHERE it stands is data, the layout
// file modules\hud\data\looks\layout.tsv (Layout: its home, parent, margins, width, rows and give-way steps, and the order
// of placing - an earlier element wins; a later one gives way through its steps, then hides). A new kind of drawing needs
// code; its place never does (WP2 step 4, 12 Dec 2026). Nothing here is flight-only: the arch is one kind like the others.
// One rule for unknowns (the maintainer, 4 Dec 18:41 "Hide unknowns", 20:55 "Hide the panel too"): a fact the game has not
// given draws nothing, no "--", no hollow dashed cells; the frame's report still names it.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_lookfile.h" // (Drafts: the layout file's reader)
#include "h2_model.h"
#include "h2_paint.h" // (PanelSide)

#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
enum ElementKind : int
{
    kElArch = 0,
    kElCard,
    kElList,
    kElWeapons,
    kElPad,
    kElMiddle, // the middle of the screen: the aim cursor with fire-now, the crosshair block, the lead marks (h2_middle.h)
    kElTravel, // target and travel: the target's stack, the edge arrow, the small arrows, the hit flash (h2_travel.h)
    kElNavLine, // the navigation line, under the HUD (h2_travel.h; its own element so the panels draw over it)
    kElNearest,  // ENEMIES NEARBY + the targeting press, top right without a target (h2_lb.h)
    kElPicker,   // the target picker on the contact list (h2_lb.h)
    kElGoals,    // the autopilot goal panel, top centre (h2_lb.h)
    kElLbHints,  // the LB modifier's chords at their elements (h2_lb.h)
    kElLbTop,    // ... the autopilot chip, top centre, from the screen's top edge (h2_lb.h)
    kElSense,    // the "entered sensor range" cue's bracket at the object (h2_sense.h)
    kElSphere,   // the threat sphere (h2_sphere.h)
    kElEdges,    // the top left and the edges (plan_050 unit 10, h2_edges.h): one kind, its rows told apart by their ids
    kElWindow,   // a docked page, a menu or a pop-up from its description (h2_window.h): its row's number which of Model::windows
    kElSubs,     // the subtitles the Subtitles module laid out, in HUD 2's look (h2_subs.h)
    kElKinds
};
enum SceneMask : uint32_t
{
    kInNone = 1u << kSceneNone, // (a frame of no scene of the HUD's: a cutscene's, where only the subtitles stand)
    kInFlight = 1u << kSceneFlight,
    kInDocked = 1u << kSceneDocked,
    kInMenu = 1u << kSceneMenu,
    kWindows = kInFlight | kInDocked | kInMenu, // (a window stands wherever one is described)
};
enum class Home : uint8_t
{
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
    BottomCentre,
    Parent, // over its parent element, its outer edge on the parent's (the right edge in the screen's right half, the left
            // edge in its left: the picker over the list); the parent not shown: in the parent's own place
            // (its home and margins; h2_frame.cpp Place)
    TopCentre, // from the middle of the top edge: mx from the middle (negative: its right edge that far left of it; 0: centred on
               // it, moved aside into the top edge's free span between the outlines placed before it, that span its width at
               // most: h2_frame.cpp Place). Its parent: the element its marks go to when they leave (ElementOut::goesTo)
    Screen,    // the whole screen (marks at screen points: the middle's cursor and lead marks, h2_middle.h); its own z band, so it
               // neither meets the panels' outlines nor the clear centre (h2_frame.cpp Place)
    LeftOf,    // beside its parent on the left: its right edge mx left of the parent's left edge, its foot my over the
               // parent's foot; the parent not shown: in the parent's own place, as Parent (the context prompts left of the
               // D-pad sub-panel, unit 4 card 2 map A, OW 1284). Beside a bottom corner's panel with a cap (Row::cap): off the
               // widest that one takes, shown or not, so nothing it does moves this one sideways (h2_frame.cpp Place)
    Given,    // where its measure says (Size::x, y): another module's window on the screen, its outline kept clear of as any
               // other's; it never moves (the pad's letter block, core\ui\typeblock.h)
    Under,     // under its parent, its drawer: its outer edge on the parent's, the room between its look's (Size::gap), no wider
               // than the parent (ElementOut::roomW); the parent not shown: nor is it (the pad's chords under the target card)
    RightOf,   // LeftOf's mirror: its left edge mx right of the parent's right edge, its foot my over the parent's foot (the
               // movement prompts right of the target list, OW 2215)
};
// the z band of the marks at screen points (Home::Screen): apart from the panels' band 0 and the windows above it
constexpr int kZMarks = -1;
// a place: its home, the parent it stands on or beside, its margins
struct HomeAt
{
    Home home = Home::Screen;
    const char* parent = nullptr;
    float mx = 0, my = 0;
};
// What an element IS (code: h2_elements.cpp kElements)
struct ElementDef
{
    const char* id;
    ElementKind kind;
    uint32_t scenes;          // SceneMask
    int z;                    // its band (0 the HUD; windows and menus above)
    int focus, order;         // the pad's focus group and its place in it (0: not focusable)
    // the facts it reads: path prefixes, comma separated ("target.", "contacts[]."); an unknown one is not drawn (listed
    // in the report), an element whose every fact is unknown not at all (OW 4 Dec 18:41 "Hide unknowns", 20:55 "Hide the
    // panel too")
    const char* reads;
    float fullW = 0, fullH = 0; // a panel's box before the spacing (u): the bench's report counts its share of the screen; 0: not a panel
    const char* panel = nullptr; // the bottom panel whose help it is: never both inward of it and above its top (the maintainer, 9
                              // Dec: beside the weapons panel "to its left or above it, so they won't intrude diagonally on the
                              // center of the screen"); it gives way by its sizes first, then goes
    // its second place (no parent: none), taken whole when its own has no room for all it shows (the maintainer, 10 Dec: "Left
    // of the weapons if there's room between the weapons panel and the arch, above it if there isn't"). Its sizes give way
    // there only, its words cut to `panel`'s width. THE HOLD: it stays there, and at either place as high as it slid, while
    // anything it showed there still stands (ElementOut::shows) and `panel` is as tall: nothing on the screen moves back. All
    // of it new, or the panel taller or lower (other room), its own place is tried first again
    HomeAt second = {};
    bool ahead = false; // a screen element whose marks every other one keeps clear of, drawn before it or after: placed first of them
    bool described = false;   // its place is its description's (h2_window.h): it gives way to nothing and nothing to it; no
                              // line of the layout file (the docked windows' rows, after the file's order)
    bool bars = false;        // it stands under the game's letterbox too (Given::bars: only the subtitles, hud2_presets.md 1.4) and
                              // with the HUD hidden: what its facts fill then (h2_reads.cpp CoreFrame) - the Neural Net panel
                              // while its line is said, under the bars too; the spoken line and the typing box, hidden; a
                              // question's box (h2_ask.h)
    const char* after = nullptr; // a screen element it yields to (ElementOut::pointed), placed before it: the layout's reader holds it
    // A FIXTURE (the maintainer, 17 Dec 16:43: "The panels themselves must NEVER move or give way to something else. They are
    // fixtures, at most they're allowed to dynamically expand and retract"): it stands at its home on every screen, in every
    // state, never slid and never hidden for want of room; what meets it gives way. Its width and its rows follow its own
    // content, the text's size and the screen, never who else stands (h2_frame.cpp Place)
    bool fixture = false;
    // it keeps Normal's size at every HUD size, which is the size of the text (the maintainer, 17 Dec 19:43 and 20:21: the
    // arch, the sphere, the crosshair and the marks in the world keep theirs; the speaker's head too)
    bool sized = false;
    // it gives way but never goes (a warning: the maintainer, 17 Dec; what the player types): with no room at its home nor its second place it stands
    // at its home, its fewest rows, over what is there
    bool always = false;
    // who speaks (the maintainer, 21 Dec 2026, OW 2578: "it draws _after_ other HUD panels, so it'd simply overlap"): it takes its
    // room as if every drawer beside it were shut (Size::drawer) and, where it then lies on another panel, is drawn after
    // them, on the scene alone (h2_frame.h kPassAtop)
    bool overDrawers = false;
    // a home centred on the top edge that is A DRAWER (the maintainer, 21 Dec 2026 16:43: "a drawer for an existing panel at the
    // top center if one exists, or a drawer from the top center screen edge if no panel is there"): its top edge on the foot of the
    // lowest panel centred there before it, no room between, and as wide as that one (h2_frame.cpp Place); none there: on the
    // screen's own edge. It comes out from under that edge and goes back (Framed::fromFoot)
    bool drawerDown = false;
    // its box's widest, in base px (h2_onebase.h: times s on every screen), the same at every HUD size; 0: none. THE CAP, one
    // rule for any panel whose content grows (the list's names, OW 2128-2130 "Grow with names, to that cap"; OW 2139 "the most
    // generalization"): words that ask more go on under themselves inside it (h2_panels_kit.h RowMost, h2_kinds.h WordLines). The code's own, measured (kElements:
    // Capped); a layout's `cap` line stands in its place - a layout without one keeps the code's (fails closed: never uncapped)
    float cap = 0;
    // how far its lines' light in the light map is evened toward full, 0..1, each colour kept (LifeBox::even): for lines drawn
    // fainter than a panel's, which a calm moment would put out and a hit's flash make the brightest thing there; 0: the panels' own
    float even = 0;
};
// An element as placed: what it is, and its place from the layout file (Layout; a described one: Screen, nothing more)
struct Row : ElementDef
{
    int sheet = -1; // its sheet of the light map: its place in kElements, so no look's order and no new element moves another's
    Home home = Home::Screen;
    const char* parent = nullptr; // Home::Parent, LeftOf, Under, TopCentre: the element it stands on, beside or under (the code's own id)
    float mx = 0, my = 0;         // its margins from its home (the mock-up's px at 1080: x H / 1080); a corner's: EdgeGap
    float w = 0;                  // its width (u); its height is its content's
    int maxRows = 0;            // its rows at most (a list's, the card's; the pad's row form: its cells a line; 0: none)
    int steps[3] = {};            // its rows when it must give way, step by step (0 ends: then hidden)
    bool stay = false;            // gives way by its sizes first; slides off its home only where none of them has room there
    bool leaves = false;          // still in the clear centre at its last step it goes, rather than stand there (the maintainer, 9
                                  // Dec 11:29: "Help, then notes, then rows" - the help and the notes go, rows and warnings stay)
};
// THE ORDER OF PLACING (Frame::Place's two passes): the panels, then the screen elements; of each, those `ahead`, then the
// layout's order. Is row `a` (the layout's `at`-th) placed before row `b`?
constexpr bool PlacedBefore(const Row& a, int at, const Row& b, int bt)
{
    const bool as = a.home == Home::Screen, bs = b.home == Home::Screen;
    return as != bs ? bs : a.ahead != b.ahead ? a.ahead : at < bt;
}
// WHICH OUTLINES PLACE KEEPS APART: does `later` give way to `earlier`, placed before it? In one band, never the marks' (the middle, the
// travel marks, the navigation line: each the whole screen, drawn over or under one another, keeping off each other by their own
// rules), no described one, and not another module's window, which stands where it stands (Home::Given; the later ones keep off it)
constexpr bool GivesWayTo(const Row& later, const Row& earlier)
{
    return later.z == earlier.z && later.z != kZMarks && !later.described && later.home != Home::Given;
}
// The panels' spacing (the maintainer, 4 Dec 23:15: "every panel's overall content had equal spacing to the edges (so it
// would feel centered ...)"; 22:05: no text over the outline): one rule for every panel drawn in the house's outline (the
// card, the list, the weapons box: h2_panels_kit.h). Its content is a block centred in the outline: `inset` u of clear room
// between the outline and the nearest ink on every side (a cut corner or a side's point by its true distance,
// Painter::KeepIn), `gap` u between one row's ink and the next one's. A panel's height is its rows' ink, the gaps between
// them and the two insets; its width the row's (Row::w: its content's room and the two insets, layout.tsv), its
// content spread across it. A row's ink: its words' flat capital
// (H: cap top to baseline, as the status tablet measures it; a descender hangs into the gap), its status lines, chips, marks
// and meters at their own heights. One step for every size: the measures are in u (a word on the text floor keeps its
// own height between them); a size step that needs its own values is a row of its own here.
struct Spacing
{
    float inset, gap;
};
// (12 / 6: "a bit more room for their content to breathe inside", OW 5 Dec 06:20; the text unchanged, each panel grown by
// what the room needs - its width by the two insets over its content's room, its height by the insets and gaps; 10 / 5
// before it kept every panel within its height before the rule, PANELPAD 5 Dec)
constexpr Spacing kSpacing{12, 6};
// The anti-overlap rule (the maintainer, 5 Dec 18:41: a general measure "regardless of resolution or aspect ratio"; 22:5x:
// "Glows, blooms and other VFX that stretch beyond the panel itself are no reason to move panels. Only panels themselves must
// steer clear of each other. That includes the arch."): an element's extent is its outline alone (its box, or the arch's
// drawn rim: h2_frame.cpp Extent), never its light; every two outlines keep kExtentGap (u) apart - the panels' own row gap,
// the same room between two outlines as between two rows' ink. One parameter for every element, never one per element.
constexpr float kExtentGap = kSpacing.gap;
// The bottom corners' panels, which never slide, beside the arch's rim: their drawn outline (the cut corner, not the box) this far off it
// at least (of H: 4 px at 800 x 600, the two lines' halves and a dark pixel or two between), at every HUD size and screen down
// to 5:4: the check the frame test makes. No text steps down to meet it (OW 2114-2117): their boxes' cap keeps it (Row::cap)
constexpr float kFootClearH = 0.006f;
// THE CLEAR CENTRE (the maintainer, 6 Dec 01:09, of 800 x 600: "comically oversized and completely encroaches on the center
// of the screen"): the middle of every screen - the ellipse through its quarter lines, kCentreClear of each half-axis
// (W / 4 .. 3 W / 4 across, H / 4 .. 3 H / 4 down) - holds no element's outline, kExtentGap from it as from any outline. It
// places as an outline placed before every row (h2_frame.cpp Place): an element that meets it gives way by its own steps (a
// list's fewer rows, the card's rows, the pad's lines); at its last step it stands there, the least it shows, never hidden
// for the centre (the report says "in the clear centre"); a slide never takes one into it. The text never goes under the
// floor for it. The r10 mock-up's panels at the mock-up's own size (H / 1080) keep 0.65
// (800 x 600) to 0.75 (1920 x 1080) of the half-axes clear: this asks less of the lifted panels.
constexpr float kCentreClear = 0.5f;
// the box round that ellipse on a W x H screen, grown by `gap` (px): the one place its size is worked out
struct CentreBox
{
    float x0, y0, x1, y1;
};
constexpr CentreBox CentreClear(float W, float H, float gap)
{
    const float a = kCentreClear * W / 2 + gap, b = kCentreClear * H / 2 + gap;
    return {W / 2 - a, H / 2 - b, W / 2 + a, H / 2 + b};
}
// THE EDGES' GAP (the maintainer, 9 Dec: "panels have a bit too much vertical space from the screen's edges ... panels
// should have proportional spacing from the screen's edges"): a corner home's room from the screen's side and from its top
// or bottom (Home TopLeft / TopRight / BottomLeft / BottomRight, and a Parent row standing in such a parent's place): one
// share of the height all round, ONE distance for all four corners (his pick A, 9 Dec; the lead's reading of it, the bench plan
// section 9 item 1: one corner moved nearer or further moves all four). Its value is the layout's (layout.tsv `set <key>
// edge_gap <px>`, PX4's side margin 18 px at 1080; Layout::edgeShare): no second copy in code. The docked windows' edge room
// is the same gap (h2_winkit.h WinSizes::edge): no layout, no frame at all (Frame::Build)
struct Layout;
// the edges' gap (px) on a screen H high: the layout's share of the height times H
float EdgeGapPx(const Layout& l, float H);
// a corner home's room (px) from its edges on a screen H high; false: not a corner home (its row's own margins stand)
bool EdgeGap(const Layout& l, Home home, float H, float& gap);
// THE ONE RULE OF A PANEL'S OUTLINE (the maintainer, 10 Dec 2026 05:53: "a version meant for the left edge of the screen", one
// "for the right edge" and a "generic" one "that can be put anywhere that isn't the edge"): which of them a panel from x0 to x1
// (px) wears on a screen W wide whose edges' gap is `gap` px (EdgeGapPx). An edge is met at the edges' gap from it; both met
// (a panel across the screen), or neither: the generic one. Every panel, in flight or docked, asks this with its own box; no
// row, page or kind says it
PanelSide PanelSideAt(float x0, float x1, float W, float gap);

// THE SIZES: one table for every scene, the flight's (FlightTextAt below; the maintainer, 18 Dec 17:59, OW 2172, of the docked
// pages and the menus: "Same table as flight, and then we need to make sure docked pages and menus don't stay oversized or
// undersized because of it - their size serves the content"; OW 2117: "Small is small, Normal is Normal, Large is Large"). A
// scene has no floor, no start and no ceiling of its own; a page takes its size from its words (h2_window.h WinPane), never the
// words from the page.
// kTextFloorPx: the em vanilla 1.1 draws its own smallest HUD text in at 800 x 600 (docs\game\hud.md "The flight HUD's text
// sizes"), the floor of a word off the table (h2_paint.h SceneType); kSmallest: the smallest step (u)
constexpr float kTextFloorPx = 14.0f, kSmallest = 17.0f;
// the smallest label at a unit (px, the base's em), that floor held
constexpr float SmallestPx(float u) { return kSmallest * u > kTextFloorPx ? kSmallest * u : kTextFloorPx; }
// a size step (given.hudSize: 0 small, 1 normal, 2 large) on one screen: its unit, its words' floor (px), the step it is the same
// as there (-1: none) and the table's contender drawn
struct SizeChoice
{
    float u = 0, textPx = 0;
    int same = -1;
    const char* why = "";
};
constexpr int kSizeSteps = 3;
// each step on a screen W x H (the given's floor and the scene: the callers' still, read by none: no scene has sizes of its own)
void SizesFor(float W, float H, float floor, uint32_t scene, SizeChoice out[kSizeSteps], int pick = 0, int pickStep = -1);
// the panels' unit for a screen W x H (the HUD size 0..2, another value Normal's): SizesFor's
float LiftU(float W, float H, float floor, int hudSize, uint32_t scene, int pick = 0);
// ... and `normal`, Normal's
float LiftU(float W, float H, float floor, int hudSize, uint32_t scene, float& normal, int pick = 0);
// the unit of what keeps its size (ElementDef::sized: the arch, the sphere, the middle, the comm's picture) on a screen W x H:
// today's Normal as a share of the height (FlightTextAt)
float KeptU(float W, float H, uint32_t scene, float floor = 0);

// THE TEXT TABLE (HUDSPACE, the maintainer 17 Dec 2026, OW 2034-2051: "cut back and HARD"; "Floor = baseline =
// maintain ratios in bigger resolutions"; design hudspace\design\report.md section 4). Per HUD size the body's em (the list
// row's, 24 u) at the base, a whole pixel; one factor a size (OW 2114-2117: Large's body 27, its unit 27 / 24). The pixel
// floor of every word is the picked Small's em at 800 x 600 on the base. Contenders (Given::textPick, the bench's alone)
// until the maintainer picks; the default S2 / Normal a / Large a.
// THE ONE BASE (18 Dec 2026, OW 2074-2080: "ONE base design at 1920x1080 for every shape"): every screen takes the table's
// 1920x1080 values times s = H / 1080 - its unit, floor, kept unit and leasts - so each flight box is its 1080 box times s
// (flbench core --box-gate). The whole pixels are the base's (the em, the gaps), the screen's are those times s: the shared
// one base, h2_onebase.h (kOneBaseW x kOneBaseH)
struct FlightText
{
    float em = 0;      // the body's em (px: the base's whole em x s)
    float floorPx = 0; // the words' floor (px; Painter::FloorPx, TypeEm after the house's share)
    float keptU = 0;   // the unit of what keeps its size (KeptU)
    float leastK = 1;  // px a least (Gaps) stands for on this screen: the base's (its height over its shape's floor height) x s
    float s = 1;       // this screen's height over the base's
    const char* name = ""; // the contender drawn ("S2", "Na", ...)
};
FlightText FlightTextAt(float W, float H, int hudSize, int pick);
// THE GAP SYSTEM of the flight panels (design section 1): every gap a fraction of the body's capital C (0.74 of the body em,
// 24 u: 17.76 u), whole pixels, with a least in px that holds at the floor screens (times FlightText::leastK above them).
// The docked windows keep kSpacing (h2_winkit.h; "Finish the dealer first", OW 1980)
struct Gaps
{
    float inset;      // outline to the nearest ink, all four sides: 0.40 C, 3 px
    float row;        // one row's ink to the next one's: 0.40 C, 3 px
    float iconWord;   // a chip, icon or mark to its word: 0.30 C, 2 px
    float wordNumber; // a name to its figure, a label to its value: 0.60 C, 4 px
    float column;     // one self-standing cell to the next: 0.75 C, 5 px
    float group;      // two groups inside one outline: 0.60 C, 4 px
    float caption;    // an icon to the name under it: 0.15 C, 1 px
    float between;    // two outlines (kExtentGap's flight value): 0.40 C of the frame's body, 4 px
    float C;          // the body capital (px)
    float meter = 1;  // a row's shield meter to its hull meter: 0.10 C, 1 px
};
constexpr float kCapOfU = 0.74f * 24; // the body's capital in u
// The add-back of space, Fix 2 (designer opinion.md section 8; the flight HUD's own since 18 Dec, OW 2071): the inset past
// the frame's second line (5 u, 0.85 u wide: SecondLineU) by a dark max(0.08 C, 1 px), rounded up; caption 0.20 C / 2 px,
// also a mark to its word; icon-word's least 3 px; the meters' gap 0.10 C / 1 px. On the one base: `u` and `leastK` this
// screen's (the base's x s), each gap the base's whole pixels x s
Gaps GapsAt(float u, float leastK, float s);
// a flight panel's gaps at its text's unit `u` on the screen of the painter's scene (h2_paint.h SceneType: the leasts' px,
// the one base). Outside flight the old spacing in the same fields (kSpacing 12 / 6 u; never reached by the flight panels'
// callers)
inline Gaps PanelGaps(const SceneType& st, float u)
{
    if (st.flight)
        return GapsAt(u, st.leastK, st.base.s);
    Gaps g{};
    g.inset = kSpacing.inset * u, g.row = g.group = g.between = kSpacing.gap * u, g.iconWord = g.caption = 4 * u, g.wordNumber = g.column = 14 * u;
    g.C = kCapOfU * u;
    return g;
}
inline Gaps PanelGaps(const Painter& p, float u) { return PanelGaps(p.Scene(), u); }
// the elements (code), the docked windows' last
const ElementDef* Elements(int& n);
const ElementDef* ElementById(const char* id);

// THE LAYOUT: where every element stands, as data (WP2 step 4, 12 Dec 2026: kRows' places moved out of the code), the file
// modules\hud\data\looks\layout.tsv in the look files' format (h2_lookfile.h; its rows and fields: h2_elements.cpp kLayoutRows,
// kElFields). Its first look is the one worn: the places of hud2_presets.md section 3.2's PX4 panels (the D-pad sub-panel on
// the weapons box, OW 1148), Corners' and Standard's alike; a later layout (Shoulders, Quiet) is one more look, no code.
// Fails closed with the line: an unknown element or field, an element the order leaves out or names twice, one with no home,
// a number out of its range or a margin its home does not read, a parent that is no element, stands later in the order or
// beside a third, an element placed before the one it yields to (ElementDef::after). The game reads it at start (h2_game.cpp
// Looks): missing or refused, the new HUD stays off and the game's own HUD stays (`hud2 core status` says the line). There
// is no second copy of the places in code to fall back on.
struct Layout
{
    std::string key, note; // the look worn
    std::vector<Row> rows; // every element as placed, in the order of placing: the file's order, then the described ones
    uint64_t stamp = 0;    // the places' values: another stamp places every element afresh (Frame::Build)
    float keep = 0;        // the room between an element and the one it stands on (px at 1080; `set key keep`)
    float edgeGap = 0;     // the corners' one room from the screen's edges (px at 1080; `set key edge_gap`), as written
    float edgeShare = 0;   // the same as a share of the height (edgeGap / 1080, worked out once at reading: EdgeGapPx)
};
bool ReadLook(const std::string& text, const std::string& key, Layout& out, std::string& why, Drafts drafts = Drafts::Refused);
// the layout file's words and ranges, for an editor of it (the bench's places, WP2 step 5): a home's word ("" past the last);
// a field's rule (x, y, w, rows, keep, edge_gap; null: no such field)
const char* HomeWord(int home);
const lookfile::Rule* LayoutRule(const std::string& field);
// what a home reads of an element's place, the reader's one rule (ReadLook refuses the rest): its x (the top centre, beside a
// parent), its y (there and on one), the element after the home's word (none; one it may name - the top centre's, where its
// marks go; one it must - on, beside)
struct HomeReads
{
    bool x = false, y = false;
    int parent = 0; // 0 none, 1 may, 2 must
    // where Frame::Place stands it (its switch; told here for an editor of the file, the bench's places): the screen's edge
    // it stands at across (-1 the left, 0 the middle, 1 the right) and down (-1 the top, 1 the foot), at the edges' gap
    // when both (a corner: EdgeGap), 0 0 none; `by` its parent: 1 over it (its foot its y over the parent's top, its outer
    // edge on the parent's), 2 beside it on the left (its right edge its x left of the parent's left edge, its foot its y up
    // from the parent's foot), 3 under it (the room between its look's: no margin of the file's), 4 beside it on the right
    // (2's mirror: its left edge its x right of the parent's right edge), 0 no parent's place
    int across = 0, down = 0, by = 0;
};
HomeReads ReadsOf(Home home);
// THE PARENT RULE (the reader's, Resolve): an element at `at` in the order of placing stands on or beside the one at
// `parentAt` (whose home is `parentHome`) only when that one is placed before it and is itself neither beside nor under a third
// (Frame::Place finds its place there) - but under what hangs under another one may hang (`home`: the typing box under the side
// chat under the Neural Net panel); null: it may, else why not
const char* ParentRefused(size_t at, size_t parentAt, Home parentHome, Home home = Home::Parent);
// the layout file's rows (order, el, set) and how many first cells make a line the same line as another (h2_lookfile.h
// Row::id): the i-th row's name and its `id`; null past the last
const char* LayoutRowName(int i, size_t& id);
// HOW A PANEL COMES AND GOES (OW 1232 "Fades in calm"; the arch, the panels): its light rises over kFadeIn s when it shows or
// wakes, falls over kFadeOut s when it goes or falls asleep (h2_frame.cpp Fade). `wakes`: the parts it belongs to (WakeBit):
// asleep when none of them is awake and nothing threatens; 0: never asleep. `prompts`: the context prompts', out while they
// rest (Edges::promptsRest), in a fight too. Null: an element whose parts come and go each by itself (the marks on the screen,
// the side chat)
constexpr float kFadeIn = 0.3f, kFadeOut = 0.4f; // (the crosshair block's own: h2_middle.h inS, outS)
// THE DRAWERS' COURSE (h2_grow.cpp Frame::Slides), every one of them (OW 2611, "our one behavior"; the maintainer, 23 Dec 2026: "all transitions
// and fades smoothened out, LB stuff included"): what LB opens and what the player types into is there at once to be used, so its course is
// shorter; one thing in the place of another (what an open drawer holds, a target's card and marks, a short page of words after another): kCross. A new
// character in the comm panel comes once the last one is gone (the maintainer, 23 Dec 2026: "a fade out and then fade in"), by that panel's times
constexpr float kHandIn = 0.14f, kHandOut = 0.2f, kCross = 0.15f;
// ... and who speaks (the maintainer, 23 Dec 2026 04:57: "we lost the smooth fade/transition when a comm panel opens or closes, it'd be
// nice to have it back"): its light and how far it is out are one course, its words read as early as they were
constexpr float kDrawerIn = 0.2f, kDrawerOut = 0.25f;
struct FadeRow
{
    const char* id;
    int wakes;
    bool prompts = false;
    float in = kFadeIn, out = kFadeOut;
};
const FadeRow* FadeOf(const char* id);
inline float FadeLight(float fade) { return fade * fade * (3 - 2 * fade); } // (the light at a share of that time: slow at both ends)
constexpr float kTurnOut = 0.15f;                // ... and a page's as another comes, or none (h2_frame.cpp Turn; the map with its page: skin_rules.h MapCome)

// A pad button's word (glyphs::Id order: core\ui\glyphs.h; the spec's names, glyphs::Name): for a report or a measure, never
// a key chip's word - a pad button's chip is its face (h2_buttons.h ChipFace, OW 2573)
const wchar_t* GlyphWord(int id);

// FNV-1a 64 over what a block was made from: equal keys, the block kept
struct Hash
{
    uint64_t h = 14695981039346656037ull;
    Hash& Bytes(const void* p, size_t n)
    {
        const unsigned char* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i)
            h = (h ^ b[i]) * 1099511628211ull;
        return *this;
    }
    Hash& I(int64_t v) { return Bytes(&v, sizeof v); }
    Hash& F(float v) { return Bytes(&v, sizeof v); }
    Hash& S(const std::wstring& s) { return I(static_cast<int64_t>(s.size())).Bytes(s.data(), s.size() * sizeof(wchar_t)); }
    template <class T> Hash& Fact(const h2::Fact<T>& f)
    {
        I(static_cast<int>(f.k));
        return f.Has() ? Val(f.v) : *this;
    }

  private:
    Hash& Val(float v) { return F(v); }
    Hash& Val(int v) { return I(v); }
    Hash& Val(uint32_t v) { return I(v); }
    Hash& Val(bool v) { return I(v ? 1 : 0); }
    Hash& Val(const std::wstring& v) { return S(v); }
};
} // namespace h2
