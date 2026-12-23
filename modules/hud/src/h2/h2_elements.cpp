// HUD 2's elements (h2_elements.h): what each one IS, in code (kElements), and where it stands, read from the layout file
// (modules\hud\data\looks\layout.tsv: ReadLook below, WP2 step 4, 12 Dec 2026). The places were kRows' columns until then
// (PX4's: px4_panels.cpp Build; the D-pad sub-panel's the decided one, above and to the right of the weapons box: weap.dpad,
// OW 1148, 1239); the file holds them now, with each one's why.
#include "h2_elements.h"
#include "h2_buttons.h" // (GlyphWord's names: buttons::kGlyphWords)
#include "h2_light.h"   // (kLightArc)
#include "h2_lookfile.h"
#include "h2_paint.h" // (PanelSide)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>

namespace h2
{
namespace
{
// id, kind, scenes, z, focus, order, reads, the reference box (fullW x fullH, u; 0: not a panel), panel, second place, ahead,
// described, steady. Every element hides unknowns (OW 4 Dec 18:41 "Hide unknowns", 20:55 "Hide the panel too": the arch as
// the rest). A panel's reference box: the box before the spacing (440 x 150, 330 x 232, 400 x 88), what the bench's report
// counts the panels' share of a screen from (rule.text20); no size comes from it (the text table's: h2_elements.h SizesFor)
// (every element keeps kExtentGap between its light's extent and the others', the arch's glass and rim light too:
// h2_elements.h kExtentGap, h2_frame.cpp Extent)
// (a fixture, one that keeps Normal's size, one never hidden: h2_elements.h ElementDef::fixture, sized, always)
constexpr ElementDef Fixture(ElementDef e) { return e.fixture = true, e; }
constexpr ElementDef Always(ElementDef e) { return e.always = true, e; }
constexpr ElementDef Sized(ElementDef e) { return e.sized = true, e; }
constexpr ElementDef OverDrawers(ElementDef e) { return e.overDrawers = true, e; }
constexpr ElementDef DrawerDown(ElementDef e) { return e.drawerDown = true, e; }
constexpr ElementDef Ahead(ElementDef e) { return e.ahead = true, e; } // (a mark that draws a panel of its own: every other mark keeps clear of it)
constexpr ElementDef Capped(ElementDef e, float cap) { return e.cap = cap, e; }
constexpr ElementDef Evened(ElementDef e, float even) { return e.even = even, e; } // (ElementDef::even)
// THE BOTTOM CORNERS' CAP (base px), the list's and the weapons box's alike: the room beside the arch at 5:4, the narrowest
// screen - a box's foot corner off the arch's circle by kFootClearH at 1350 x 1080 and 1280 x 1024: 270.8 on either side at all
// three HUD sizes, measured on the bench's report. A look whose arch is drawn wider leaves less: h2_panels_kit.h BesideArch
constexpr float kCornerCap = 270;
constexpr ElementDef kElements[] = {
    // the navigation line (plan_050 unit 9, h2_travel.h): drawn under every panel, the arch and the marks (approved 03:40 9
    // Dec: a path in the world, drawn under the HUD; only a body in front of it hides it) - shown only with a travel look
    // handed in (FrameIn::travel). The marks' z band (it meets no panel's outline: it is not placed round them)
    Sized({"navline", kElNavLine, kInFlight, kZMarks, 0, 0, "travel."}),
    Fixture(Sized({"arch", kElArch, kInFlight, 0, 0, 0, "own.,given."})),
    Fixture({"card", kElCard, kInFlight, 0, 0, 0, "target.,weapons.reach", 440, 150}),
    // (its filter tabs under the header where the mouse picks the filter: `filter`, h2_panels_list.cpp ListTabs. A
    // living cue's bare row is not among what it reads: it vouches for itself alone, h2_panels_list.cpp MeasureList)
    Capped(Fixture({"list", kElList, kInFlight, 0, 1, 1, "contacts[].,allies[].,awake.,target.id,hostiles,filter,input.targets.", 330, 232}), kCornerCap),
    // (the pad's letter block while the player types: another module's window, its outline placed as any other's; shown only
    // by a look and a block on)
    {"letters", kElEdges, kInFlight, 0, 0, 0, "edges.typing."},
    // (the weapons box: a row for each weapon and launcher, always (the maintainer, 17 Dec 19:43: "One row per gun"), growing up
    // from its corner)
    Capped(Fixture({"weapons", kElWeapons, kInFlight, 0, 0, 0, "weapons.,input.fire.,input.launch.,input.torpedo.,input.slots[]", 400, 88}), kCornerCap),
    // the D-pad sub-panel (weap.dpad, OW 1148, 1239): its width the keyboard row's (the cross measures its own: about 190 x 100
    // u with the install's pictures), its row form (a binding not read) in the same place; a ship with no weapons (the box not
    // shown): in the box's own place (h2_frame.cpp Place). Its row form, the keyboard's too: two lines of two, its width
    // trimmed to its cells'
    Fixture({"pad", kElPad, kInFlight, 0, 0, 0, "supplies.,input.slots[],input.dpad[]", 190, 100}),
    // ---- the top left and the edges (plan_050 unit 10, h2_edges.h; one kind, kElEdges): shown only with a look handed in
    // (FrameIn::edges: the game's shipped file, h2_game.cpp Looks; the bench's --edges), so without one no frame changes. Not
    // panels of the text lift's share (no fullW / fullH: the text lift unchanged). Their give-way is the fold ladder
    // (contenders.md 1.7 [P]): the answer's box without its words; the Neural Net panel, a fixture, has none
    Fixture({"nn", kElEdges, kInFlight, 0, 0, 0, "edges.nn.", 0, 0, nullptr, {}, false, false, true}),
    // (the maneuver row for the player at the mouse, where the game's own bar stands; its room the free span the panels beside
    // it leave now, held under the pointer: h2_edges.cpp MeasureEdges)
    {"maneuvers", kElEdges, kInFlight, 0, 0, 0, "edges.maneuvers[]."},
    // (the target picker over the contact list: plan_050 unit 11, h2_lb.h; OW 1287 card 7: the LB layer over the list, "This")
    {"picker", kElPicker, kInFlight, 0, 0, 0, "pad.picker."},
    // (the side chat, the maintainer, 19 Dec, OW 2271: "we can have the chat start right under the Neural Net panel, and it can then
    // grow downwards ... I guess the chat's oldest lines make way ... we MUST have at least several chat lines always visible":
    // its rows those its room holds, the look's chat_least at least - h2_edges.cpp MeasureEdges; shown only by a look's
    // chat_lines and lines handed in: core\ui\talk.h)
    Always({"chat", kElEdges, kInFlight, 0, 0, 0, "edges.chat[]."}),
    // (the typing box, sidechat.md section 5, at the chat's foot; what he types never goes: the chat leaves it its room)
    Always({"typing", kElEdges, kInFlight, 0, 0, 0, "edges.typing.", 0, 0, nullptr, {}, false, false, true}),
    // (the line spoken to the player with its head, top centre - the head immediately left of the words, OW 1283, 1284; its
    // width its words' and the top edge's free span at most (sidechat.md 4.1, 6 [P]: its own narrow forms by that room,
    // h2_edges_talk.cpp); shown only with a spoken line handed in)
    // (on a docked or a Neural Net page too, the same drawer: of the page's own panel in the middle of the top edge, else of that edge:
    // h2_kinds.h TopPanels)
    DrawerDown(OverDrawers({"spoken", kElEdges, kInFlight | kInDocked, 0, 0, 0, "edges.spoken[].", 0, 0, nullptr, {}, false, false, true})),
    // (a new objective's bare line in the same place while no line is spoken; it goes to the Neural Net panel's row: its parent)
    {"objective", kElEdges, kInFlight | kInDocked, 0, 0, 0, "fin.objective,fin.objective_age"},
    // (the head of who speaks alone - the subtitles off, or a voice with no words: comm.place, OW 1277 "P1 top centre"; its
    // side the look's, h2_comm.h)
    OverDrawers(Sized({"comm", kElEdges, kInFlight, 0, 0, 0, "comm."})),
    // the new warnings' answer's box on the D-pad cluster that answers them, growing up (h2_gauge.h: it opens on a state, the
    // game's card or none). No room over the cluster for all its rows: left of it. Never hidden (ElementDef::always)
    Always({"warnings", kElEdges, kInFlight, 0, 0, 0, "edges.warnings[].,edges.gauge[].,edges.mods[].", 0, 0, nullptr, {Home::LeftOf, "pad", 18}}),
    {"ownship", kElEdges, kInFlight, 0, 0, 0, "edges.ship."},
    // (its plates' faint outlines, h2_edges.cpp BodyNotice: lit as evenly as before they wore the light map)
    Evened({"notice", kElEdges, kInFlight, 0, 0, 0, "edges.notice.,edges.notes[]."}, 0.7f),
    // (the prompts: left of the weapons box, their feet on one line; no room there between it and the arch: in its own column,
    // on the warnings' answer (its second place, on that box at the layout's keep: layout.tsv `set keep`), else the item
    // counts; their rows as the room allows, at most 3 by the look)
    {"prompts", kElEdges, kInFlight, 0, 0, 0, "edges.prompts[].", 0, 0, "weapons", {Home::Parent, "warnings"}},
    // (the movement lane's prompts, the mirror: right of the target list, their feet on one line, risen off the arch only as
    // it needs - the same slide as the prompts'; OW 2215 "Split by kind". No second place)
    {"moves", kElEdges, kInFlight, 0, 0, 0, "edges.prompts[].", 0, 0, "list"},
    {"tooltip", kElEdges, kInFlight, kZMarks, 0, 0, "edges.tip."},
    // the threat sphere (h2_sphere.h): shown while something threatens the player - with its look handed in (FrameIn::sphere).
    // The whole screen its box, the marks' z band; after the panels (the arch's outline: its globe stands on the crown,
    // ElementOut::others), before the middle (the cursor draws over it)
    Sized({"sphere", kElSphere, kInFlight, kZMarks, 0, 0, "threats.,edges.gauge[].,situation.hits,situation.tail,situation.tail_id"}),
    // the middle of the screen (plan_050 unit 8, h2_middle.h): the aim cursor, the crosshair block under it, the lead marks -
    // shown only with a look handed in (FrameIn::middle). The marks' own z band (kZMarks: it meets no panel's outline and not
    // the clear centre - these ARE the centre's elements), placed ahead of the other screen elements (their marks keep clear
    // of its block); not a panel
    Sized({"middle", kElMiddle, kInFlight, kZMarks, 0, 0, "aim.,weapons.,own.power", 0, 0, nullptr, {}, true}),
    // target and travel (plan_050 unit 9, h2_travel.h): the target's stack (name, range, bracket, bars), the edge arrow, the
    // waypoint / loot / player arrows - shown only with a look handed in (FrameIn::travel). The marks' z band, after the
    // panels and the arch (its edge arrow keeps off their outlines: ElementOut::others) and after the middle (the middle's
    // block a keep-out for its marks: ElementOut::marks); not a panel. Its line: navline
    Sized({"travel", kElTravel, kInFlight, kZMarks, 0, 0, "aim.,target.,travel."}),
    // the pad's LB layer (plan_050 unit 11, h2_lb.h): shown only with a look handed in (FrameIn::lb: the game's shipped file);
    // none is a panel of the text lift's share. ENEMIES NEARBY + the targeting press: "Keep, top right" (OW 1232 23b), the
    // card's place (it stands only without a target)
    {"nearest", kElNearest, kInFlight, 0, 0, 0, "hostiles,target.id,input.device,pad.nearest."},
    // the autopilot goal panel, top centre (OW 1289 "We can try top center..."): its place the top centre's ladder
    // (contenders.md 1.8), found from the outlines before it - so the whole screen its box, the marks' band
    Ahead({"goals", kElGoals, kInFlight, kZMarks, 0, 0, "pad.goals."}),
    // the LB modifier's chords at their elements (OW 1288-1289): the whole screen, the marks' band, after every panel whose
    // outline it needs (ElementOut::others); the target card's: in the card's own drawer (h2_panels_card.cpp, h2_lb.h LbCardDrawer)
    Ahead({"lbhints", kElLbHints, kInFlight, kZMarks, 0, 0, "pad."}),
    // the "entered sensor range" cue's bracket at the object (h2_sense.h, decided 9 Dec: with the list's bare row): shown only
    // with a look handed in (FrameIn::sense: the game's; the bench none) and a cue; the whole screen, the marks' band, last
    // (every outline a keep-out for its edge chevron), after travel (one pointer an object: its chevron yields to travel's arrow)
    {"sense", kElSense, kInFlight, kZMarks, 0, 0, "sense.,travel.colours", 0, 0, nullptr, {}, false, false, false, "travel"},
    // the docked pages, the menus and the pop-ups (plan_050 unit 13, h2_window.h): row k draws Model::windows[k] in the place
    // its description gives (the whole screen its box here: no panel of the HUD gives way to it), nothing when there is none
    // or no windows look is handed in (FrameIn::windows); the band over the HUD's. Their places and their sizes are their
    // descriptions' and their words' (h2_window.h WinPane): no line of the layout file
    // (under the bars too, every one: a question asked there is answered there, h2_ask.h; over a flight a menu has its name, prompts and question, the bindings screen four)
    {"window0", kElWindow, kWindows, 1, 0, 0, "", 0, 0, nullptr, {}, false, true, true},
    {"window1", kElWindow, kWindows, 1, 0, 0, "", 0, 0, nullptr, {}, false, true, true},
    {"window2", kElWindow, kWindows, 1, 0, 0, "", 0, 0, nullptr, {}, false, true, true},
    {"window3", kElWindow, kWindows, 1, 0, 0, "", 0, 0, nullptr, {}, false, true, true},
    {"window4", kElWindow, kWindows, 1, 0, 0, "", 0, 0, nullptr, {}, false, true, true},
    {"window5", kElWindow, kWindows, 1, 0, 0, "", 0, 0, nullptr, {}, false, true, true}, // (the map's page: two panels, what is selected, and a question over them)
    {"window6", kElWindow, kWindows, 1, 0, 0, "", 0, 0, nullptr, {}, false, true, true},
    // the subtitles (the maintainer, 12 Dec: 17:15 "Subtitles are a thing of their own", 18:06 "Yes, build it", 19:00 "With the
    // new HUD"; h2_subs.h): where the Subtitles module placed them - described, as the windows: their place is the module's
    // (the model's), no line of the layout file; the whole screen their box, nothing gives way to them nor they to anything - in
    // every scene they show in: flight (under the letterbox too: Row::bars), docked, a cutscene's frame of no scene and the menus (the
    // sample of a page that sets them); the band over the pages'
    {"subs", kElSubs, kInFlight | kInDocked | kInNone | kInMenu, 2, 0, 0, "subs.", 0, 0, nullptr, {}, false, true, true},
    // the LB modifier's autopilot chip (OW 1289 "We can try top center..."), the one panel of its element so that it comes down
    // from the screen's top edge and goes back up as a drawer (OW 2577; h2_lb.cpp PaintTop): the whole screen, the marks' band
    Ahead({"lbtop", kElLbTop, kInFlight, kZMarks, 0, 0, "pad."}),
    // (A NEW ELEMENT GOES HERE, LAST: its place in this table is its sheet of the light map, Row::sheet, and by that how its
    // light moves - one put in between would change every later element's picture)
};
static_assert(std::size(kElements) <= kLightArc, "an element's sheet of the light map is its place in kElements: h2_light.h kLightArc");
} // namespace

const FadeRow* FadeOf(const char* id)
{
    // (what says something new - a warning's answer, a notice - is never asleep, nor what the player holds a button for, the card's
    // drawer: it comes when what stood in its place has left it. The list: what calm hides of it is the calm
    // layer's alone, the whole list (h2_sense.h CalmHides, one path); its one other calm form, the sensor cue's bare row
    // (ElementOut::bare, OWNER_WORDS:1609 "a bracket and a bare list row"), says something new: never asleep, it fades as the rest)
    static constexpr FadeRow k[] = {{"arch", kWakeArch},      {"card", kWakeTarget}, {"nearest", kWakeTarget}, {"list", 0}, {"weapons", kWakeArms},
                                    {"pad", kWakeArms},       {"nn", kWakeNav},      {"ownship", kWakeArch},   {"warnings", 0},       {"notice", 0},
                                    {"prompts", 0, true, kHandIn, kHandOut}, {"moves", 0, true, kHandIn, kHandOut}, // (they change places with what LB shows)
                                    {"sphere", 0}, // (the threats' globe: in and out of the list's panel as the scope's room is there, OW 2530)
                                    // (the docked pages, the menus and the pop-ups, the picker, the maneuver row and the typing box with its
                                    // letters snapped in and out until 21 Dec 2026: OW 2530 "Whenever a panel extends or detracts, I want
                                    // that transition to be animated rather than be instant". Never asleep: each is asked for)
                                    {"window0", 0},           {"window1", 0},        {"window2", 0},           {"window3", 0},        {"window4", 0},
                                    {"window5", 0},           {"window6", 0},        {"picker", 0, false, kHandIn, kHandOut}, {"maneuvers", 0}, {"typing", 0, false, kHandIn, kHandOut},
                                    {"letters", 0},
                                    {"spoken", 0, false, kDrawerIn, kDrawerOut}, // (who speaks: back up under the edge it came out of while it fades, Framed::fromFoot)
                                    {"lbtop", 0, false, kHandIn, kHandOut}, // (the autopilot's chip: back up over the screen's top edge while it fades, Framed::fromTop)
                                    {"lbhints", 0, false, kHandIn, kHandOut}, {"goals", 0, false, kHandIn, kHandOut}, {"tooltip", 0, false, kHandIn, kHandOut},
                                    {"comm", 0, false, kDrawerIn, kDrawerOut}}; // (in one frame until 23 Dec 2026)
    for (const FadeRow& r : k)
        if (id && !strcmp(id, r.id))
            return &r;
    return nullptr;
}

namespace
{
// THE TEXT TABLE AT THE BASE, every scene's (h2_elements.h FlightTextAt; the one base, 1920x1080): the body's em (px) of each
// contender, the words' floor, the unit of what keeps its size and the leasts' px - the former 16:9 row (1280x720) x 1.5, the
// only one the one base read (the per-shape rows and their interpolation went with it, 18 Dec 2026). S0 is the one expected
// to break (drawn to show it). ONE FACTOR A SIZE (the maintainer, 18 Dec 06:15, OW 2114-2117: "No outliers, no edge cases,
// no special treatment. Small is small, Normal is Normal, Large is Large"; hudspace\sizes\study.md R1): Large's body is table
// B's 27 (its former 31.5 / 30 x 27 / 32), so its unit is 27 / 24 and everything hung on the unit grows as its text does
constexpr float kSmallEmB[4] = {13.5f, 15, 18, 19.5f}; // S0..S3 (not `small`: a Windows header's macro)
constexpr float kNormalEmB[2] = {21, 24}, kLargeEmB[2] = {27, 25}; // a, b
constexpr float kFloorB[4] = {12, 13.5f, 15, 18}; // the picked Small's em at 800 x 600 (8, 9, 10, 12) on the base
constexpr float kKeptUB = 1.323f, kLeastKB = 1.5f; // today's Normal unit (0.882 at 720); px a least stands for
constexpr int kSmallDefault = 2, kOtherDefault = 0; // S2, Normal a, Large a (until the maintainer picks)
const char* const kSmallNames[] = {"S0", "S1", "S2", "S3"};
const char* const kNormalNames[] = {"Na", "Nb"};
const char* const kLargeNames[] = {"La", "Lb"};
} // namespace

FlightText FlightTextAt(float, float H, int hudSize, int pick)
{
    // (the one base: the table's 1920x1080 values, then x s, h2_onebase.h; the screen's width changes nothing but the anchors')
    const float s = OneBaseOf(H).s;
    FlightText f;
    const int sm = hudSize == 0 && pick >= 1 && pick <= 4 ? pick - 1 : kSmallDefault; // (the Small in force: the floor's)
    const int o = hudSize != 0 && pick >= 1 && pick <= 2 ? pick - 1 : kOtherDefault;
    const float em = hudSize == 0 ? kSmallEmB[sm] : hudSize == 2 ? kLargeEmB[o] : kNormalEmB[o];
    f.floorPx = kFloorB[sm];
    f.em = std::max(f.floorPx, roundf(em));
    f.keptU = kKeptUB, f.leastK = kLeastKB;
    f.name = hudSize == 0 ? kSmallNames[sm] : hudSize == 2 ? kLargeNames[o] : kNormalNames[o];
    f.em *= s, f.floorPx *= s, f.keptU *= s, f.leastK *= s, f.s = s;
    return f;
}

Gaps GapsAt(float u, float leastK, float s)
{
    // (the base's: its unit, its leasts' px, whole pixels there; then x s)
    s = s > 0 ? s : 1;
    const OneBase o{s};
    const float uB = o.Of(u), C = kCapOfU * uB, kB = o.Of(leastK), k = kB > 1 ? kB : 1;
    const auto at = [&](float frac, float least) { return s * roundf(std::max(frac * C, least * k)); };
    Gaps g;
    g.inset = at(0.40f, 3), g.row = at(0.40f, 3), g.iconWord = at(0.30f, 3), g.wordNumber = at(0.60f, 4), g.column = at(0.75f, 5);
    g.group = at(0.60f, 4), g.caption = at(0.20f, 2), g.between = at(0.40f, 4), g.C = C * s, g.meter = at(0.10f, 1);
    // (the inset: past the second line's inner edge, then a dark pixel at least)
    g.inset = std::max(g.inset, s * ceilf((kSecondLineU + 0.85f) * uB + std::max(0.08f * C, k)));
    return g;
}

float KeptU(float W, float H, uint32_t, float) { return FlightTextAt(W, H, 1, 0).keptU; }

void SizesFor(float W, float H, float, uint32_t, SizeChoice out[kSizeSteps], int pick, int pickStep)
{
    for (int i = 0; i < kSizeSteps; ++i)
    {
        const FlightText f = FlightTextAt(W, H, i, i == pickStep ? pick : 0);
        SizeChoice& c = out[i];
        c = SizeChoice();
        c.u = f.em / 24, c.textPx = f.floorPx, c.why = f.name;
    }
    for (int i = 0; i < kSizeSteps; ++i)
        if (i != 1 && out[i].u == out[1].u)
            out[i].same = 1;
}

float LiftU(float W, float H, float floor, int hudSize, uint32_t scene, float& normal, int pick)
{
    SizeChoice c[kSizeSteps];
    const int step = hudSize >= 0 && hudSize < kSizeSteps ? hudSize : 1;
    SizesFor(W, H, floor, scene, c, pick, step);
    normal = c[1].u;
    return c[step].u;
}

float LiftU(float W, float H, float floor, int hudSize, uint32_t scene, int pick)
{
    float normal = 0;
    return LiftU(W, H, floor, hudSize, scene, normal, pick);
}

float EdgeGapPx(const Layout& l, float H) { return l.edgeShare * H; }

bool EdgeGap(const Layout& l, Home home, float H, float& gap)
{
    if (home != Home::TopLeft && home != Home::TopRight && home != Home::BottomLeft && home != Home::BottomRight)
        return false;
    gap = EdgeGapPx(l, H);
    return true;
}

PanelSide PanelSideAt(float x0, float x1, float W, float gap)
{
    const float at = gap + 1; // (a pixel's leeway: a window's box stands on whole pixels)
    const bool left = x0 <= at, right = W - x1 <= at;
    return left == right ? kSideGeneric : left ? kSideLeft : kSideRight;
}

const ElementDef* Elements(int& n)
{
    n = static_cast<int>(std::size(kElements));
    return kElements;
}

const ElementDef* ElementById(const char* id)
{
    for (const ElementDef& e : kElements)
        if (id && !strcmp(e.id, id))
            return &e;
    return nullptr;
}

// ---- the layout file (h2_elements.h Layout; its format h2_lookfile.h)
namespace
{
namespace lf = lookfile;
// an element's lines as read, before the whole is checked (Resolve)
struct Place
{
    int home = -1; // Home; -1: no home line
    std::string parent;
    float x = 0, y = 0, w = 0, cap = 0;
    bool hasX = false, hasY = false, hasCap = false; // (a margin its home does not read is refused: Resolve; no cap: the code's)
    int rows[4] = {};                // its rows, then each give-way step's (0: none)
    bool stay = false, leaves = false;
};
struct LayoutLook
{
    std::string key, note;
    std::vector<std::string> order;
    std::map<std::string, Place> els; // by the element's id
    float keep = -1;                  // the room between an element and the one it stands on (px at 1080); -1: no set line
    float edgeGap = -1;               // the corners' one room from the screen's edges (px at 1080); -1: no set line
};
// the homes' words, in Home's order
const char* const kHomeWords[] = {"top_left", "top_right", "bottom_left", "bottom_right", "bottom_centre", "on", "top_centre", "screen", "left_of", "given", "under", "right_of"};
static_assert(std::size(kHomeWords) == static_cast<size_t>(Home::RightOf) + 1, "a word for every Home, in its order");
// the fields' rules: a margin in the mock-up's px at 1080 (x H / 1080; a negative x at the top centre: its right edge that far
// left of the middle), a width in u, rows of words
const lf::Rule kHomeRule{"home", "", 0, 0, false, false, lf::Words(kHomeWords)};
constexpr lf::Rule kXRule{"x", "px", -lf::kWide, lf::kWide};
constexpr lf::Rule kYRule{"y", "px", -lf::kWide, lf::kWide};
constexpr lf::Rule kWRule{"w", "u", 0, lf::kWide};
constexpr lf::Rule kCapRule{"cap", "px", 0, lf::kWide};
constexpr lf::Rule kRowsRule{"rows", "", 1, lf::kRows};
constexpr lf::Rule kStayRule{"stay"}, kLeavesRule{"leaves"};
const char* const kFieldNames = "home | x | y | w | cap | rows | stay | leaves";
bool Parented(int home) { return ReadsOf(static_cast<Home>(home)).parent == 2; }
std::string ElementNames()
{
    std::string s;
    for (const ElementDef& e : kElements)
        if (!e.described)
            s += (s.empty() ? "" : " | ") + std::string(e.id);
    return s;
}
// el <key> <element> <field> <value> [<value> ...]
bool ReadEl(LayoutLook& k, const lf::Cells& c, std::string& why)
{
    const std::string &id = c[2], &f = c[3];
    const ElementDef* e = ElementById(id.c_str());
    if (!e)
        return why = "no element " + id + " (" + ElementNames() + ")", false;
    if (e->described)
        return why = id + " stands where its description puts it (h2_window.h): no place of the layout's", false;
    Place& p = k.els[id];
    const size_t n = c.size() - 4; // (its values)
    const auto one = [&] { return n == 1 || (why = f + ": one value", false); };
    if (f == "home")
    {
        int h = -1;
        if (!lf::ReadWhole(kHomeRule, c[4], h, why))
            return false;
        const HomeReads r = ReadsOf(static_cast<Home>(h));
        const bool needs = r.parent == 2, may = r.parent > 0;
        if (n > 2 || (n == 2 && !may) || (n == 1 && needs))
            return why = "home " + c[4] + (needs ? ": the element it stands on or beside after it" : may ? ": at most one element after it" : ": nothing after it"), false;
        p.home = h, p.parent = n == 2 ? c[5] : std::string();
        return true;
    }
    if (f == "x")
        return one() && lf::ReadNumber(kXRule, c[4], p.x, why) && (p.hasX = true);
    if (f == "y")
        return one() && lf::ReadNumber(kYRule, c[4], p.y, why) && (p.hasY = true);
    if (f == "w")
        return one() && lf::ReadNumber(kWRule, c[4], p.w, why);
    if (f == "cap")
        return one() && lf::ReadNumber(kCapRule, c[4], p.cap, why) && (p.hasCap = true);
    if (f == "stay")
        return one() && lf::ReadFlag(kStayRule, c[4], p.stay, why);
    if (f == "leaves")
        return one() && lf::ReadFlag(kLeavesRule, c[4], p.leaves, why);
    if (f == "rows") // (its rows, then a count for each give-way step, none more than the one before)
    {
        int r[4] = {};
        for (size_t i = 0; i < n; ++i)
            if (!lf::ReadWhole(kRowsRule, c[4 + i], r[i], why))
                return false;
            else if (i && r[i] > r[i - 1])
                return why = "rows: a step of " + c[4 + i] + " after " + c[3 + i] + " (a step never shows more)", false;
        std::copy(std::begin(r), std::end(r), p.rows);
        return true;
    }
    return why = "no field " + f + " (" + kFieldNames + ")", false;
}
// order <key> <element> <element> ...: every element of the layout, in the order of placing
bool ReadOrder(LayoutLook& k, const lf::Cells& c, std::string& why)
{
    std::vector<std::string> o;
    for (size_t i = 2; i < c.size(); ++i)
    {
        const ElementDef* e = ElementById(c[i].c_str());
        if (!e || e->described)
            return why = (e ? c[i] + " stands where its description puts it: not in the order" : "no element " + c[i] + " (" + ElementNames() + ")"), false;
        if (std::find(o.begin(), o.end(), c[i]) != o.end())
            return why = c[i] + " twice", false;
        o.push_back(c[i]);
    }
    k.order = std::move(o);
    return true;
}
// set <key> keep <px>, set <key> edge_gap <px>: the look's own numbers
constexpr lf::Field<LayoutLook> kLayoutSets[] = {lf::Number<&LayoutLook::keep>("keep", "px", 0, lf::kSize),
                                                 lf::Number<&LayoutLook::edgeGap>("edge_gap", "px", 0, lf::kSize)};
bool ReadSet(LayoutLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kLayoutSets, k, c, 2, why); }
constexpr lf::Row<LayoutLook> kLayoutRows[] = {{"order", "order key element element ...", 3, 3 + std::size(kElements), 2, ReadOrder},
                                               {"el", "el key element field value [value ...]", 5, 8, 4, ReadEl},
                                               {"set", "set key name value", 4, 4, 3, ReadSet}};
// the line of look `key` a check after the reading speaks of: its `row` (the element's, its field's), else the look's own
std::string LineOf(const std::string& text, Drafts drafts, const std::string& key, const char* row, const std::string& id = "", const char* field = nullptr)
{
    std::vector<lf::Line> lines = lf::Lines(text);
    std::string name, w;
    if (!lf::Over(lines, kLayoutRows, drafts, name, w))
        return "the file";
    const lf::Line* look = nullptr;
    for (const lf::Line& l : lines)
    {
        if (l.c.size() < 2 || l.c[1] != key)
            continue;
        if (l.c[0] == "look")
            look = &l;
        else if (l.c[0] == row && (id.empty() || (l.c.size() > 2 && l.c[2] == id)) && (!field || (l.c.size() > 3 && l.c[3] == field)))
            return lf::Where(l);
    }
    return look ? lf::Where(*look) : "look " + key;
}
// the look read whole into rows: every element placed once, each parent known and placed before it
bool Resolve(const LayoutLook& k, const std::string& text, Drafts drafts, Layout& out, std::string& why)
{
    const auto no = [&](const std::string& said, const char* row, const std::string& id = "", const char* field = nullptr) {
        return why = LineOf(text, drafts, k.key, row, id, field) + ": " + said, false;
    };
    if (k.order.empty())
        return no("look " + k.key + " has no order line (order key element element ...)", "order");
    for (const auto& el : k.els)
        if (std::find(k.order.begin(), k.order.end(), el.first) == k.order.end())
            return no(el.first + " is placed but not in the order", "el", el.first);
    for (const ElementDef& e : kElements)
        if (!e.described && std::find(k.order.begin(), k.order.end(), e.id) == k.order.end())
            return no("the order leaves out " + std::string(e.id), "order");
    if (k.keep < 0)
        return no("look " + k.key + " has no keep (set key keep <px>: the room between an element and the one it stands on)", "set");
    if (k.edgeGap < 0)
        return no("look " + k.key + " has no edge_gap (set key edge_gap <px>: the corners' one room from the screen's edges)", "set");
    Layout l;
    l.key = k.key, l.note = k.note;
    Hash h;
    h.S(std::wstring(k.key.begin(), k.key.end())).F(k.keep).F(k.edgeGap);
    const auto at = [&](const std::string& id) { return static_cast<size_t>(std::find(k.order.begin(), k.order.end(), id) - k.order.begin()); };
    for (size_t i = 0; i < k.order.size(); ++i)
    {
        const std::string& id = k.order[i];
        const ElementDef& e = *ElementById(id.c_str());
        const auto it = k.els.find(id);
        if (it == k.els.end() || it->second.home < 0)
            return no(id + " has no home (el key " + id + " home <" + lf::Words(kHomeWords).All() + ">)", "el", id);
        const Place& p = it->second;
        const Home home = static_cast<Home>(p.home);
        // (the margins a home reads, ReadsOf; a corner's room is the edges' one gap, h2_elements.h EdgeGap)
        const HomeReads reads = ReadsOf(home);
        if (p.hasX && !reads.x)
            return no(id + ": x, and its home " + kHomeWords[p.home] + " reads none", "el", id, "x");
        if (p.hasY && !reads.y)
            return no(id + ": y, and its home " + kHomeWords[p.home] + " reads none", "el", id, "y");
        // (a parent - this one's, and the code's second place's - is an element placed before it, itself not beside a third:
        // Frame::Place finds its place there; the panel whose help it is, and the top centre's parent, one of the layout's)
        const auto stands = [&](bool parented, const std::string& parent, Home as) {
            if (parent.empty())
                return true;
            if (std::find(k.order.begin(), k.order.end(), parent) == k.order.end())
                return no(id + ": " + parent + " is no element of the order", "el", id, "home");
            const auto o = k.els.find(parent);
            const Home ph = o != k.els.end() && o->second.home >= 0 ? static_cast<Home>(o->second.home) : Home::Screen; // (no home: refused below)
            if (const char* refused = ParentRefused(i, at(parent), ph, as); parented && refused)
                return no(id + " stands on " + parent + ", which " + refused, "el", id, "home");
            return true;
        };
        if (!stands(Parented(p.home), p.parent, home) || !stands(Parented(static_cast<int>(e.second.home)), e.second.parent ? e.second.parent : "", e.second.home) ||
            !stands(false, e.panel ? e.panel : "", home))
            return false;
        Row r{e};
        r.sheet = static_cast<int>(&e - kElements);
        r.home = home, r.parent = p.parent.empty() ? nullptr : ElementById(p.parent.c_str())->id; // (the code's own id: it outlives any file)
        // (on an element with no y of its own, and at the code's second place on one: the look's keep between the two)
        r.mx = p.x, r.my = home == Home::Parent && !p.hasY ? k.keep : p.y, r.w = p.w, r.cap = p.hasCap ? p.cap : e.cap, r.maxRows = p.rows[0];
        if (r.second.parent && r.second.home == Home::Parent)
            r.second.my = k.keep;
        for (int s = 0; s < 3; ++s)
            r.steps[s] = p.rows[s + 1];
        r.stay = p.stay, r.leaves = p.leaves;
        h.S(std::wstring(id.begin(), id.end())).I(p.home).S(std::wstring(p.parent.begin(), p.parent.end())).F(r.mx).F(r.my).F(r.w).F(r.cap).I(r.maxRows);
        h.I(r.steps[0]).I(r.steps[1]).I(r.steps[2]).I(r.stay ? 1 : 0).I(r.leaves ? 1 : 0);
        l.rows.push_back(r);
    }
    for (size_t i = 0; i < l.rows.size(); ++i) // (one that yields to another's pointer is placed after it: ElementDef::after)
        if (const char* after = l.rows[i].after)
            if (const size_t j = at(after); j >= l.rows.size() || !PlacedBefore(l.rows[j], static_cast<int>(j), l.rows[i], static_cast<int>(i)))
                return no(std::string(l.rows[i].id) + " must be placed after " + after + ", whose pointer it yields to", "order");
    for (const ElementDef& e : kElements) // (the docked windows: their descriptions' places, after the layout's)
        if (e.described)
            l.rows.push_back(Row{e}), l.rows.back().sheet = static_cast<int>(&e - kElements);
    l.stamp = h.h, l.keep = k.keep, l.edgeGap = k.edgeGap, l.edgeShare = k.edgeGap / 1080.0f;
    out = std::move(l);
    return true;
}
} // namespace

bool ReadLook(const std::string& text, const std::string& key, Layout& out, std::string& why, Drafts drafts)
{
    LayoutLook k;
    return lf::Read(text, key, kLayoutRows, k, why, drafts) && Resolve(k, text, drafts, out, why);
}

const char* HomeWord(int home) { return home >= 0 && home < static_cast<int>(std::size(kHomeWords)) ? kHomeWords[home] : ""; }

HomeReads ReadsOf(Home home)
{
    HomeReads r;
    const bool beside = home == Home::LeftOf || home == Home::RightOf;
    r.x = home == Home::TopCentre || beside;
    r.y = r.x || home == Home::Parent;
    r.parent = home == Home::Parent || beside || home == Home::Under ? 2 : home == Home::TopCentre ? 1 : 0;
    r.across = home == Home::TopLeft || home == Home::BottomLeft ? -1 : home == Home::TopRight || home == Home::BottomRight ? 1 : 0;
    r.down = home == Home::TopLeft || home == Home::TopRight || home == Home::TopCentre ? -1
             : home == Home::BottomLeft || home == Home::BottomRight || home == Home::BottomCentre ? 1
                                                                                                  : 0;
    r.by = home == Home::Parent ? 1 : home == Home::LeftOf ? 2 : home == Home::Under ? 3 : home == Home::RightOf ? 4 : 0;
    return r;
}

const char* ParentRefused(size_t at, size_t parentAt, Home parentHome, Home home)
{
    return parentAt >= at                                                          ? "the order places after it"
           : parentHome == Home::LeftOf || parentHome == Home::RightOf ? "stands beside a third"
           : parentHome == Home::Under && home != Home::Under                     ? "stands under a third"
                                                                                   : nullptr;
}

const char* LayoutRowName(int i, size_t& id)
{
    if (i < 0 || i >= static_cast<int>(std::size(kLayoutRows)))
        return nullptr;
    id = kLayoutRows[i].id;
    return kLayoutRows[i].name;
}

const lookfile::Rule* LayoutRule(const std::string& field)
{
    for (const lf::Rule* r : {&kXRule, &kYRule, &kWRule, &kRowsRule, static_cast<const lf::Rule*>(&kLayoutSets[0]), static_cast<const lf::Rule*>(&kLayoutSets[1])})
        if (field == r->name)
            return r;
    return nullptr;
}

const wchar_t* GlyphWord(int id)
{
    const auto& k = buttons::kGlyphWords; // (one table: h2_buttons.h, which Painter::padWords knows them by)
    return id >= 0 && id < static_cast<int>(sizeof k / sizeof k[0]) ? k[id] : L"?";
}
} // namespace h2
