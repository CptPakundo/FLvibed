// HUD 2's middle of the screen as a kind (h2_middle.h): the look's file reader, measure (the states, the block's
// place and size, carried across frames on the given's clock), keys, paint.
// Kept block: the cursor's and the lead marks' forms as templates at the origin (h2_kinds.h PartTemplate), one for each
// part, state (rest / fire-now), still or spinning, and colour (the cursor: ICE / over a hostile; a lead mark: hostile /
// another / under the cursor at fire-now). Its key: the look and the scales. Live: each form copied moved (and turned) into
// a slot of its own; the block's parts (the group row, the energy bar and its lit cells, each launcher) each into theirs.
#include "h2_middle.h"

#include "h2_kinds.h"
#include "h2_pattern.h"
#include "h2_barlook.h"
#include "h2_text.h"
#include "h2_lookfile.h"

#include "../reticle_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace h2
{
namespace
{
constexpr float kPi = 3.14159265f;
constexpr int kVariants = 3;
// a template's id: its part, its state (0 rest, 1 fire-now), still or spinning, its colour variant
constexpr int TemplateId(int part, int st, int spin, int variant) { return ((part * 2 + st) * 2 + spin) * kVariants + variant; }
constexpr int kTemplates = TemplateId(kMidParts - 1, 1, 1, kVariants - 1) + 1;
// the cursor's colour variants; a lead mark's
enum : int
{
    kVarIce = 0,
    kVarHostile = 1,
    kVarFriendly = 2, // (over a friendly ship: the game's own friendly colour, h2_model.h StandingRgb, in kFamOwn1 of the templates' look)
    kLeadHostile = 0,
    kLeadPlain = 1,
    kLeadUnder = 2,
};

float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
float Len(const MidLen& l, float k) { return std::max(l.floor, l.v * k); }

// ---- a mark's lines at the origin (px), turned by its angle
struct Stroke
{
    std::vector<P> pts;
    bool closed = false; // a convex ring
    bool dot = false;    // a filled convex shape (a dot)
};
P Polar(float r, float deg) { return {r * cosf(deg * kPi / 180), r * sinf(deg * kPi / 180)}; }
std::vector<P> Circle(P c, float r, int n)
{
    std::vector<P> o;
    for (int i = 0; i < n; ++i)
        o.push_back({c.x + r * cosf(2 * kPi * i / n), c.y + r * sinf(2 * kPi * i / n)});
    return o;
}
void Strokes(const MidMark& m, float k, std::vector<Stroke>& out)
{
    const int n = std::max(1, m.n);
    const float a = m.a * k, b = m.b * k, c = m.c * k;
    for (int i = 0; i < n; ++i)
    {
        const float at = m.ang + 360.0f * i / n;
        switch (m.shape)
        {
        case kShapeTicks:
            out.push_back({{Polar(a, at), Polar(b, at)}});
            break;
        case kShapeTees:
        {
            const P e = Polar(b, at), t = Polar(c / 2, at + 90);
            out.push_back({{Polar(a, at), e}});
            out.push_back({{{e.x - t.x, e.y - t.y}, {e.x + t.x, e.y + t.y}}});
            break;
        }
        case kShapeArrows: // (the point at radius a toward the centre, its arms back out at +-45 degrees)
        {
            const P tip = Polar(a, at), back = Polar(a + c * 0.5f, at), side = Polar(c * 0.5f, at + 90);
            out.push_back({{{back.x + side.x, back.y + side.y}, tip, {back.x - side.x, back.y - side.y}}});
            break;
        }
        case kShapeDots:
            out.push_back({Circle(a > 0 ? Polar(a, at) : P{0, 0}, std::max(0.5f, c / 2), 8), true, true});
            if (a <= 0)
                i = n; // (one dot at the centre)
            break;
        default:
            break;
        }
    }
}
// how far a mark's ink reaches from the centre (px)
float Reach(const MidMark& m, float k)
{
    switch (m.shape)
    {
    case kShapeTicks:
    case kShapeTees:
        return std::max(m.a, m.b) * k + (m.shape == kShapeTees ? m.c * k / 2 : 0);
    case kShapeArrows:
        return (m.a + m.c * 0.75f) * k;
    case kShapeDots:
        return (m.a + m.c / 2) * k;
    default:
        return 0;
    }
}

int FamOf(int token, int variant, bool lead)
{
    switch (token)
    {
    case kMidFamIce: return kFamIce;
    case kMidFamGroup: return kFamGroup;
    case kMidFamHostile: return kFamHostile;
    case kMidFamFrame: return kFamFrame;
    case kMidFamRed: return kFamRed;
    case kMidFamShip: return variant == kVarHostile ? kFamHostile : variant == kVarFriendly && !lead ? kFamOwn1 : kFamIce;
    case kMidFamLead: return lead && variant == kLeadUnder ? kFamGroup : lead && variant == kLeadHostile ? kFamHostile : kFamIce;
    default: return kFamIce;
    }
}

// ---- a launcher's symbol, one a kind (OW 10 Dec 03:10: "Back to simple symbols", the cruise disruptor "its own drawn
// symbol"), in its box's fractions (0..1, y down): open lines (a closed one repeats its first point)
void IconLines(int kind, std::vector<std::vector<P>>& out)
{
    out.clear();
    switch (kind)
    {
    case kLaunchMissile:
        out.push_back({{0.5f, 0.02f}, {0.64f, 0.2f}, {0.64f, 0.68f}, {0.86f, 0.96f}, {0.14f, 0.96f}, {0.36f, 0.68f}, {0.36f, 0.2f}, {0.5f, 0.02f}});
        break;
    case kLaunchTorpedo:
        out.push_back({{0.5f, 0.02f}, {0.78f, 0.22f}, {0.78f, 0.74f}, {0.94f, 0.98f}, {0.06f, 0.98f}, {0.22f, 0.74f}, {0.22f, 0.22f}, {0.5f, 0.02f}});
        out.push_back({{0.22f, 0.5f}, {0.78f, 0.5f}});
        break;
    case kLaunchMine:
    {
        std::vector<P> c;
        for (int i = 0; i <= 8; ++i)
            c.push_back({0.5f + 0.27f * cosf(2 * kPi * i / 8), 0.55f + 0.23f * sinf(2 * kPi * i / 8)});
        out.push_back(c);
        for (int i = 0; i < 4; ++i)
        {
            const float t = kPi / 4 + kPi / 2 * i;
            out.push_back({{0.5f + 0.27f * cosf(t), 0.55f + 0.23f * sinf(t)}, {0.5f + 0.46f * cosf(t), 0.55f + 0.4f * sinf(t)}});
        }
        break;
    }
    case kLaunchCm:
    {
        std::vector<P> c;
        for (int i = 0; i <= 6; ++i)
            c.push_back({0.5f + 0.16f * cosf(2 * kPi * i / 6), 0.78f + 0.14f * sinf(2 * kPi * i / 6)});
        out.push_back(c);
        out.push_back({{0.5f, 0.6f}, {0.5f, 0.04f}});
        out.push_back({{0.4f, 0.62f}, {0.12f, 0.12f}});
        out.push_back({{0.6f, 0.62f}, {0.88f, 0.12f}});
        break;
    }
    default: // the cruise disruptor: a ring and a bolt through it
    {
        std::vector<P> c;
        for (int i = 0; i <= 8; ++i)
            c.push_back({0.5f + 0.36f * cosf(2 * kPi * i / 8), 0.5f + 0.3f * sinf(2 * kPi * i / 8)});
        out.push_back(c);
        out.push_back({{0.62f, 0.04f}, {0.4f, 0.5f}, {0.6f, 0.5f}, {0.38f, 0.96f}});
        break;
    }
    }
}

struct LauncherCarry
{
    int kind = -1;
    float reload = -1; // (-1: not read)
    int rounds = -1;
    bool lock = false, reaches = true; // (reaches: h2_model.h LauncherReaches)
    double flashAt = -1e9;
};
// one launcher of the row as drawn this frame
struct Icon
{
    int kind = 0;
    float x = 0, y = 0;  // its box's top-left (px)
    bool out = false;    // no rounds
    bool reloading = false;
    float reload = 1;
    int pips = 0;
    bool lock = false;
    float flash = 0;     // 0..1
    bool far = false;    // the target beyond its reach (OW 1231 "Yes, icon says it"): its lines broken, dim
    float burst = -1;    // shot off the ship: 0..1 of its blowing up, 1 gone (its place stays empty); < 0 aboard
    uint64_t key = 0;    // all of it: its slot's
};
constexpr float kBurstS = 0.7f; // (a launcher blowing up)
// one gun of the active group as drawn (unit 8 contenders.md 1.4, "Gun marks tell their state by SHAPE"; the order when states
// meet: shot off, no energy, cannot point, firing, ready)
struct GunMark
{
    float x = 0;
    bool firing = false, hollow = false;
    bool half = false;   // it cannot point toward the target (Gun::bears false): the bar at half height, 60 % (contenders.md)
    bool turret = false; // a turret (GunTurret: it can shoot abeam or aft): its bar's top a point, the nose of the box's chevron
    float burst = -1;    // shot off the ship: 0..1 of its blowing up, 1 gone (its place stays empty, as a launcher's); < 0 aboard
};
struct MidCarry
{
    uint64_t lookKey = 0;
    float k = 1, kc = 1, kl = 1; // the screen's scale; the cursor's; the lead marks'
    float reach = 0;             // the cursor's ink radius (px)
    bool primed = false;
    double lastT = 0;
    // fire-now's form and its turn
    bool fireForm = false;
    double fireLast = -1e9;
    // the fight (OW 1246: in together, out together)
    double fightLast = -1e9, fightStart = -1e9;
    float blockA = 0;
    // the launchers' carries (by their place in the list), the lock's edge
    std::vector<LauncherCarry> lc;
    // the launchers shot off, each by its place on the ship, and when that was seen; the guns' the same
    std::vector<std::pair<int, double>> off, gunOff;
    // this frame
    bool cursor = false;
    float cx = 0, cy = 0;
    int variant = kVarIce;
    bool block = false;
    float bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
    // the block's contents (px, relative to bx0 / by0)
    int active = -1;
    bool reaches = true; // its guns reach the target, or none is said (h2_model.h GroupReaches)
    std::vector<int> groups;
    std::vector<GunMark> guns;
    float chipPx = 0, chipW = 0, chipH = 0, rowH = 0, gunW = 0, gunH = 0, groupW = 0;
    float barY = 0, barW = 0, barH = 0, power = -1;
    bool powerKnown = false;
    // the bar's cells (the arch's bands' rhythm, laid straight): a side, a cell's length and the cut between two (px)
    int barCells = 0;
    float barCell = 0, barCut = 0, barSlant = 0;
    // the arch's rhythm for this screen (ArchRhythm: a cell's length over its band's width, the cut over a cell), its key
    float rhythmW = -1, rhythmH = -1, cellPx = 0, cutPx = 0;
    float iconW = 0, iconH = 0, pipS = 0, pipGap = 0, lockW = 0, rowsY = 0;
    std::vector<Icon> icons;
    uint64_t gunsKey = 0, barKey = 0, powerKey = 0, blockKey = 0; // (the group row's, the bar's and its lit cells' slots; the whole block's)
    // THE ENERGY BAR'S SHOTS (OW 563-565: every weapon "accounted for independently"; "colored and sized pulses that prioritize the
    // latest weapon fired and/or the more energy demanding weapon fired"; "launchers only flash the outline of the energy meter,
    // not its content"; "launch flash in the launcher's colour; laser colours"): each gun firing a train of pulses running from
    // the middle out over the energy left, in its shot's colour (h2_pattern.h ShotLook), as long as its share of what the guns
    // firing draw; the newest and the hungriest drawn last, over the others. A launch: the bar's outline in its launcher's colour
    struct Pulse
    {
        uint32_t rgb = 0; // 0: POWER's own
        float share = 1;
        double since = 0;
        int gun = -1; // (its place in the guns' list)
    };
    // the energy bar's cells' pattern (OW 1697: "contextual, and come from the relevant equipment's own VFX assets"): the shot's
    // picture of the gun that matters now - the one on top of the shots (the hungriest, then the newest) while any fires, else
    // of the group row's guns the one that draws the most (the one the next shot will take most from); -1 none
    int patGun = -1;
    uint64_t patKey = 0; // (its picture's: a gun of another picture lays the cells again)
    std::vector<double> gunSince; // each gun's (by its place in the list) fire start; < -1e8 not firing
    std::vector<Pulse> pulses;    // this frame's, in drawing order
    double launchAt = -1e9;
    uint32_t launchRgb = 0;
    float launchA = 0;
    uint64_t shotsKey = 0;
    std::string said;
};
// The arch's bands' rhythm at this screen, from the host's solve of the arch itself (FrameIn::archSolve: the shield band, the
// one the energy band's cells follow - the E2 cell band, decided.tsv arch.energy.band.form): the E2 band's own width (three
// quarters of the shield band's, reticleview::Band::width) and the cut between two cells, in pixels at this screen (the cut
// from the shield's step: holo::EdgeBand::gap is its share of a step). False: no solver or no solve (the bar is not drawn)
bool ArchRhythm(const FrameIn& in, float W, float H, float& cellPx, float& cutPx)
{
    // (E2, the energy band's decided form - decided.tsv arch.energy.band.form, OW 1234 - is "a third band of cells in the
    // shield's rhythm, three quarters as high as the shield's cells")
    constexpr float kE2High = 0.75f;
    if (!in.archSolve)
        return false;
    reticleview::Geometry g;
    if (!in.archSolve(W, H, g) || !g.ok)
        return false;
    const reticleview::Band& b = g.shield;
    const holo::EdgeBand& e = b.edge;
    if (!b.Solved() || !(b.cellPx > 1) || !(e.gap >= 0 && e.gap < 1))
        return false;
    cellPx = kE2High * b.width, cutPx = b.cellPx * e.gap / (1 - e.gap);
    return std::isfinite(cutPx);
}

MidCarry& State(ElementOut& e)
{
    if (!e.kindState)
        e.kindState = std::make_shared<MidCarry>();
    return *static_cast<MidCarry*>(e.kindState.get());
}

// the own ship's box in px (third person: Aim::sx0 ..); false: none given
bool ShipBox(const Aim& a, float W, float H, float out[4])
{
    if (!a.sx0.Has() || !a.sy0.Has() || !a.sx1.Has() || !a.sy1.Has() || !(a.sx1.v > a.sx0.v) || !(a.sy1.v > a.sy0.v))
        return false;
    out[0] = a.sx0.v * W, out[1] = a.sy0.v * H, out[2] = a.sx1.v * W, out[3] = a.sy1.v * H;
    return true;
}


// a template copied moved by (dx, dy), turned `deg` about its origin and its light x `alpha`, into a slot of its own
void PartXf(Ctx& c, int id, float dx, float dy, float deg, float alpha)
{
    const float rx = roundf(dx), ry = roundf(dy), rd = roundf(deg * 4) / 4, ra = roundf(alpha * 64) / 64;
    Hash h;
    h.I(2000 + id).F(rx).F(ry).F(rd).F(ra).I(c.e.partsMade); // (the template's making, as h2_panels.cpp PartAt's)
    Lists* out = c.Own(h.h);
    if (!out || c.e.parts.size() <= static_cast<size_t>(id))
        return;
    const Lists& t = c.e.parts[static_cast<size_t>(id)];
    const float r = rd * kPi / 180, cs = cosf(r), sn = sinf(r);
    for (int L = 0; L < kLayers; ++L)
        for (V x : t.v[L])
        {
            const float px = x.x, py = x.y;
            x.x = px * cs - py * sn + rx, x.y = px * sn + py * cs + ry;
            x.col = ScaleAlpha(x.col, ra);
            out->v[L].push_back(x);
        }
}

// A line (or a ring: closed on its first point) `w` u wide: the band alone, its edges soft (Painter::SoftLine, added, a
// little toward white), and `glow` of a line's glow (Painter::LineGlow, its near one alone; 0: none). Not the kit's neon (Line):
// its dark under-strip and its 30 u glow, on marks a few pixels long, stood round them as boxes ending square (the
// bench, 6 Dec 2026: the launcher icon's wedge, the gun marks' dark columns, a dark box round the block on a nebula)
void Stroke1(Painter& q, std::vector<P> pts, bool closed, float w, int fam, float v, float glow, Lists& into)
{
    if (closed && pts.size() > 2)
        pts.push_back(pts[0]);
    const float px = std::max(1.0f, w * q.U());
    if (glow > 0)
        q.LineGlow(pts, false, -px / 2, px / 2, fam, v, into.v[kLLight], glow, false);
    q.SoftLine(pts, 0, px, fam, 0.35f, v, into.v[kLLight]);
}

void Mark(Lists& l, size_t at[kLayers])
{
    for (int L = 0; L < kLayers; ++L)
        at[L] = l.v[L].size();
}

// ---- the file's rows (h2_lookfile.h)
namespace lf = lookfile;
constexpr const char* kShapeNames[kShapes] = {"ticks", "tees", "arrows", "dots"};
constexpr const char* kMarkFams[] = {"ice","group", "hostile", "frame", "red", "ship", "lead"};
constexpr const char* kPartNames[kMidParts] = {"cursor", "lead_target", "lead_other"};
constexpr const char* kStateNames[] = {"rest", "fire", "any"};
constexpr float kMarkPx = 540; // a mark's radius, reach or size, px at 1080: from the middle to the screen's top
constexpr float kSpin = 3600;  // deg/s: ten turns a second
// a mark's cells, in their order
constexpr lf::Field<MidMark> kMarkCells[] = {
    lf::Word<&MidMark::part>("part", kPartNames),
    lf::Word<&MidMark::state>("state", kStateNames),
    lf::Word<&MidMark::shape>("shape", kShapeNames),
    lf::Word<&MidMark::fam>("fam", kMarkFams),
    lf::Above<&MidMark::w>("w", "px", 0, lf::kSize), // (a short thick tick: a bar or a block)
    lf::Number<&MidMark::a>("a", "px", 0, kMarkPx),
    lf::Number<&MidMark::b>("b", "px", 0, kMarkPx),
    lf::Number<&MidMark::c>("c", "px", 0, kMarkPx),
    lf::Number<&MidMark::n>("n", "", 1, 60), // (a clock face's ticks)
    lf::Number<&MidMark::ang>("ang", "deg", -lf::kTurn, lf::kTurn),
    lf::Number<&MidMark::spin>("spin", "deg/s", -kSpin, kSpin),
    lf::Number<&MidMark::alpha>("alpha", "", 0, 1),
};
// a length of the block and its floor
template <auto M> constexpr lf::Field<MiddleLook> Length(const char* name)
{
    return lf::Number<M, &MidLen::v>(name, "px", 0, lf::kWide).template Floor<M, &MidLen::floor>();
}
constexpr lf::Field<MiddleLook> kSets[] = {
    Length<&MiddleLook::gap>("gap"),
    Length<&MiddleLook::rowGap>("row_gap"),
    Length<&MiddleLook::chipW>("chip_w"),
    Length<&MiddleLook::chipH>("chip_h"),
    Length<&MiddleLook::gunW>("gun_w"),
    Length<&MiddleLook::gunH>("gun_h"),
    Length<&MiddleLook::gunGap>("gun_gap"),
    Length<&MiddleLook::iconW>("icon_w"),
    Length<&MiddleLook::iconH>("icon_h"),
    Length<&MiddleLook::iconGap>("icon_gap"),
    Length<&MiddleLook::pip>("pip"),
    Length<&MiddleLook::pipGap>("pip_gap"),
    Length<&MiddleLook::lockW>("lock_w"),
    Length<&MiddleLook::barW>("bar_w"),
    Length<&MiddleLook::barH>("bar_h"),
    lf::Number<&MiddleLook::cursorPx>("cursor_px", "px", 4, 2 * kMarkPx), // (across; 4: the marks' scale divides by it)
    lf::Number<&MiddleLook::cursorSize>("cursor_size", "px", 4, 2 * kMarkPx),
    lf::Number<&MiddleLook::cursorFloor>("cursor_floor", "px", 0, 2 * kMarkPx),
    lf::Number<&MiddleLook::leadFloorK>("lead_floor_k", "", 0, 4), // (x its size at 1080: 4K's own scale is 2)
    lf::Number<&MiddleLook::lineFloor>("line_floor", "px", 0, lf::kFloorPx),
    lf::Number<&MiddleLook::lineGlow>("line_glow", "", 0, 1),
    lf::Number<&MiddleLook::blockGlow>("block_glow", "", 0, 1),
    lf::Number<&MiddleLook::fireHold>("fire_hold", "s", 0, lf::kEaseS),
    lf::Number<&MiddleLook::digitPx>("digit_px", "px", 4, lf::kSize),
    lf::Number<&MiddleLook::otherAlpha>("other_alpha", "", 0, 1),
    lf::Number<&MiddleLook::reloadAlpha>("reload_alpha", "", 0, 1),
    lf::Number<&MiddleLook::flashS>("flash_s", "s", 0, lf::kEaseS),
    lf::Number<&MiddleLook::lingerS>("linger_s", "s", 0, lf::kHoldS),
    lf::Number<&MiddleLook::inS>("in_s", "s", 0, lf::kEaseS),
    lf::Number<&MiddleLook::outS>("out_s", "s", 0, lf::kEaseS),
    lf::Number<&MiddleLook::maxWidth>("max_width", "", 0.05f, 1),  // (a share of the screen's width)
    lf::Number<&MiddleLook::lastRounds>("last_rounds", "", 0, 99), // (a pip a round)
    lf::Even<&MiddleLook::barCells>("bar_cells", "", 2, lf::kCells), // (the bar's two halves)
};
bool ReadMark(MiddleLook& k, const lf::Cells& c, std::string& why)
{
    MidMark m;
    if (!lf::Place(kMarkCells, m, c, 2, why))
        return false;
    k.marks.push_back(m);
    return true;
}
bool ReadSet(MiddleLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
// (a mark has no name of its own: only a line equal in every cell is the same one)
constexpr lf::Row<MiddleLook> kLookRows[] = {{"mark", "mark key part state shape fam w a b c n ang spin alpha", 14, 14, 0, ReadMark},
                                             {"set", "set key name value [floor]", 4, 5, 3, ReadSet}};
} // namespace

uint64_t MiddleLookKey(const MiddleLook& k)
{
    Hash h;
    for (const MidMark& m : k.marks)
        h.I(m.part).I(m.state).I(m.shape).I(m.fam).F(m.w).F(m.a).F(m.b).F(m.c).I(m.n).F(m.ang).F(m.spin).F(m.alpha);
    h.F(k.cursorPx).F(k.cursorSize).F(k.cursorFloor).F(k.leadFloorK).F(k.lineFloor).F(k.lineGlow).F(k.blockGlow);
    return h.h;
}

bool ReadLook(const std::string& text, const std::string& key, MiddleLook& out, std::string& why, Drafts drafts)
{
    return lf::Read(text, key, kLookRows, out, why, drafts);
}

// ---- measure: the states, the block's place and size
Size MeasureMiddle(const Model& m, const Row&, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float W, float H, int)
{
    Size s;
    e.marks.clear();
    if (!in.middle)
    {
        s.none = "no middle look handed in (the shipped looks\\middle.tsv; bench --middle)", s.need = "middle";
        return s;
    }
    const MiddleLook& k = *in.middle;
    MidCarry& st = State(e);
    const double t = m.given.t;
    if (st.primed && t < st.lastT) // (the clock went back: a new scene, a replay - start over)
        st = MidCarry();
    const bool motion = e.life->moves; // (the light's moment, h2_life.h)
    // the scales: the screen's (the limiting side) times the HUD size's step over Normal's unit
    const float uN = KeptU(W, H, 1u << m.given.scene, m.given.floor); // (its own unit: it keeps its size, ElementDef::sized)
    st.k = std::min(W, H * 16 / 9) / 1920 * (uN > 0 ? u / uN : 1);
    st.kc = std::max(st.k * k.cursorSize / k.cursorPx, k.cursorFloor / k.cursorPx);
    st.kl = std::max(st.k, k.leadFloorK);
    st.reach = 0;
    for (const MidMark& mk : k.marks)
        if (mk.part == kMidCursor)
            st.reach = std::max(st.reach, Reach(mk, st.kc));
    st.lookKey = MiddleLookKey(k);
    st.said.clear();
    // ---- the cursor (shares of the screen)
    const Aim& a = m.aim;
    st.cursor = a.x.Has() && a.y.Has() && std::isfinite(a.x.v) && std::isfinite(a.y.v);
    st.cx = st.cursor ? a.x.v * W : W / 2, st.cy = st.cursor ? a.y.v * H : H / 2;
    const bool snap = a.fireNow.Has() && a.fireNow.v;
    if (snap)
        st.fireLast = t;
    st.fireForm = snap || (st.primed && t - st.fireLast < k.fireHold);
    // over a ship: the nearest lead of a ship (or the target's mark) within the cursor's reach; its attitude by the contacts
    st.variant = kVarIce;
    const float rr = std::max(st.reach, 6.0f);
    int under = -1;
    float best = rr * rr;
    for (size_t i = 0; i < a.leads.size(); ++i)
    {
        const Lead& l = a.leads[i];
        if (!l.x.Has() || !l.y.Has() || (l.cls.Has() && l.cls.v == kLeadAsteroid))
            continue;
        const float dx = l.x.v * W - st.cx, dy = l.y.v * H - st.cy, d = dx * dx + dy * dy;
        if (d < best)
            best = d, under = static_cast<int>(i);
    }
    // (the ship's colour: the game's hostile colour a hostile (the hostile family, h2_sight.h Suit; OW 2503, 2520), the game's friendly colour a friendly one (OW 1228 "contextual and dynamic with its
    // color choice"; contenders.md "Over a ship: the ship's colour"), ICE a neutral or one not known)
    auto varOf = [](const Fact<int>& att) -> int { return !att.Has() ? kVarIce : att.v == kHostile ? kVarHostile : att.v == kFriendly ? kVarFriendly : kVarIce; };
    auto shipVar = [&](uint32_t id, bool target) -> int {
        if (target && m.target.attitude.Has())
            return varOf(m.target.attitude);
        for (const Contact& c : m.contacts)
            if (c.id.Has() && c.id.v == id && c.attitude.Has())
                return varOf(c.attitude);
        return static_cast<int>(kVarIce);
    };
    if (under >= 0)
    {
        const Lead& l = a.leads[static_cast<size_t>(under)];
        st.variant = shipVar(l.id.Has() ? l.id.v : 0, l.target.Has() && l.target.v);
    }
    else if (a.tx.Has() && a.ty.Has() && a.tr.Has() && m.target.attitude.Has() && varOf(m.target.attitude) != kVarIce)
    {
        const float dx = a.tx.v * W - st.cx, dy = a.ty.v * H - st.cy, r = a.tr.v * H;
        if (dx * dx + dy * dy < r * r)
            st.variant = varOf(m.target.attitude);
    }
    // ---- the fight (OW 1246 "In combat, together"): a hostile targeted, you fire, or you are hit; out after the linger
    bool firing = false;
    for (const Gun& g : m.weapons.guns)
        firing = firing || (g.firing.Has() && g.firing.v);
    bool hit = false;
    for (const Hit& h : m.situation.hits)
        hit = hit || (h.band.Has() && h.share.Has() && h.share.v > 0);
    const bool hostileTarget = m.target.id.Has() && m.target.attitude.Has() && m.target.attitude.v == kHostile;
    // (the launchers' flashes and fired edges: by their place in the list; a list of another make starts their carries over)
    const std::vector<Launcher>& ls = m.weapons.launchers;
    if (st.lc.size() != ls.size())
        st.lc.assign(ls.size(), LauncherCarry());
    // (told only from the frame right before, however long that took: one made aside stands up to half a second after it saw its first facts, h2_making.h; and only
    // from what was read then: a new flight's launchers count up from nothing, which is no shot)
    const bool follows = st.primed && e.life->before == st.lastT;
    bool launched = false;
    for (size_t i = 0; i < ls.size(); ++i)
    {
        LauncherCarry& lc = st.lc[i];
        const int kind = ls[i].kind.Has() ? ls[i].kind.v : -1;
        const float rl = ls[i].reload.Has() ? ls[i].reload.v : -1;
        const int rd = ls[i].rounds.Has() ? ls[i].rounds.v : -1;
        if (lc.kind == kind && follows)
        {
            const bool fired = (rl >= 0 && rl < 1 && lc.reload >= 1) || (rd >= 0 && lc.rounds > rd);
            const bool refilled = rl >= 1 && lc.reload >= 0 && lc.reload < 1;
            if (fired || refilled)
                lc.flashAt = t;
            launched = launched || fired;
            if (fired) // (the energy bar's outline in its colour: ShotLook's, else POWER's)
            {
                const ShotLook* sl = in.patterns && ls[i].key.Has() ? in.patterns->Shot(ls[i].key.v) : nullptr;
                st.launchAt = t, st.launchRgb = sl ? sl->rgb : 0;
            }
        }
        const bool lock = ls[i].lock.Has() && ls[i].lock.v; // (its own seeker's; a launcher with none never shows it)
        if (lock && !lc.lock && lc.kind == kind && st.primed) // (a list of another make: no edge)
            lc.flashAt = t; // (the whole icon white once as the lock comes)
        lc.reaches = LauncherReaches(m, ls[i], st.primed && lc.kind == kind && lc.reaches);
        lc.kind = kind, lc.reload = rl, lc.rounds = rd, lc.lock = lock;
    }
    const bool cruise = m.own.engine.Has() && (m.own.engine.v == kEngCruise || m.own.engine.v == kEngCruiseCharge);
    if ((hostileTarget || firing || hit || launched) && !cruise)
    {
        if (t - st.fightLast > k.lingerS + k.outS) // (a new fight: its fade in; the first frame of all stands at once)
            st.fightStart = st.primed ? t : t - k.inS;
        st.fightLast = t;
    }
    float blockA = 0;
    if (!cruise && t - st.fightLast <= k.lingerS + k.outS)
    {
        const float fadeIn = k.inS > 0 && motion ? Clamp01(static_cast<float>((t - st.fightStart) / k.inS)) : 1;
        const float outT = static_cast<float>(t - st.fightLast - k.lingerS);
        const float fadeOut = outT <= 0 ? 1 : k.outS > 0 ? 1 - Clamp01(outT / k.outS) : 0;
        blockA = std::min(fadeIn, fadeOut);
    }
    st.blockA = blockA;
    // ---- the block's contents and size (px)
    st.block = st.cursor && blockA > 0.004f;
    st.groups.clear(), st.guns.clear(), st.icons.clear();
    const float kk = st.k;
    st.active = m.weapons.active.Has() ? m.weapons.active.v : -1, st.reaches = GroupReaches(m, st.primed && st.reaches);
    for (const Gun& g : m.weapons.guns)
        if (g.group.Has() && std::find(st.groups.begin(), st.groups.end(), g.group.v) == st.groups.end())
            st.groups.push_back(g.group.v);
    std::sort(st.groups.begin(), st.groups.end());
    st.powerKnown = m.own.power.Has();
    st.power = st.powerKnown ? Clamp01(m.own.power.v) : -1;
    const bool noEnergy = st.powerKnown && st.power <= 0.01f;
    st.gunW = Len(k.gunW, kk), st.gunH = Len(k.gunH, kk);
    const float gunGap = Len(k.gunGap, kk);
    // the chip: the kit's own digit (its floor binds: the chip grows with it, contenders.md 1.4)
    st.chipPx = Len(k.chipH, kk) / Painter::kChipOverLetters;
    st.chipH = std::max(Len(k.chipH, kk), p.OwnChipH(st.chipPx));
    float x = 0;
    if (st.active >= 0)
    {
        st.chipW = std::max(Len(k.chipW, kk), p.Width(std::to_wstring(st.active), st.chipPx) + 12 * u);
        x += st.chipW + gunGap;
    }
    else
        st.chipW = 0;
    for (int g : st.groups)
        if (g != st.active)
            x += p.Width(std::to_wstring(g), k.digitPx * kk) + gunGap;
    {
        // (a gun shot off keeps its place among them and blows up there, so no other mark moves - the launchers' rule, OW 1231
        // "blows up and disappears", OW 1986: nothing gives way; the game takes it off the ship: Weapons::gone)
        std::vector<const LostWeapon*> gone;
        for (const LostWeapon& g : m.weapons.gone)
            if (!(g.launcher.Has() && g.launcher.v))
                gone.push_back(&g);
        if (gone.empty() && std::none_of(m.weapons.guns.begin(), m.weapons.guns.end(), [](const Gun& g) { return g.health.Has() && g.health.v <= 0; }))
            st.gunOff.clear(); // (another ship, or mended)
        auto burstOf = [&](int place) {
            auto o = std::find_if(st.gunOff.begin(), st.gunOff.end(), [&](const std::pair<int, double>& p) { return p.first == place; });
            if (o == st.gunOff.end())
                o = st.gunOff.insert(st.gunOff.end(), {place, st.primed ? t : t - kBurstS});
            return motion && t >= o->second ? Clamp01(static_cast<float>(t - o->second) / kBurstS) : 1.0f;
        };
        auto add = [&](const Fact<int>& group, GunMark gm) {
            if (!(st.active < 0 || !group.Has() || group.v == st.active))
                return;
            gm.x = x;
            st.guns.push_back(gm);
            x += st.gunW + gunGap;
        };
        size_t next = 0, lost = 0, at = 0;
        const std::vector<Gun>& gs = m.weapons.guns;
        while (next < gs.size() || lost < gone.size())
        {
            GunMark gm;
            if (lost < gone.size() && (next >= gs.size() || (gone[lost]->at.Has() && gone[lost]->at.v <= static_cast<int>(at))))
            {
                const LostWeapon& g = *gone[lost++];
                gm.burst = burstOf(g.sub.Has() ? g.sub.v : -1 - static_cast<int>(at));
                add(g.group, gm), ++at;
                continue;
            }
            const Gun& g = gs[next++];
            if (g.health.Has() && g.health.v <= 0)
                gm.burst = burstOf(g.sub.Has() ? g.sub.v : -1 - static_cast<int>(at));
            gm.firing = g.firing.Has() && g.firing.v, gm.hollow = noEnergy;
            gm.half = g.bears.Has() && !g.bears.v, gm.turret = GunTurret(g);
            add(g.group, gm), ++at;
        }
    }
    st.groupW = x > 0 ? x - gunGap : 0;
    // the energy bar's shots: every gun that fires, whatever its group (the energy is one for all)
    {
        const std::vector<Gun>& gs = m.weapons.guns;
        if (st.gunSince.size() != gs.size())
            st.gunSince.assign(gs.size(), -1e9);
        st.pulses.clear();
        float all = 0;
        bool drawKnown = true;
        for (size_t i = 0; i < gs.size(); ++i)
        {
            const bool on = gs[i].firing.Has() && gs[i].firing.v && !(gs[i].health.Has() && gs[i].health.v <= 0);
            st.gunSince[i] = !on ? -1e9 : st.gunSince[i] > -1e8 ? st.gunSince[i] : t;
            if (on)
                drawKnown = drawKnown && gs[i].draw.Has() && gs[i].draw.v > 0, all += gs[i].draw.Has() ? std::max(0.0f, gs[i].draw.v) : 0.0f;
        }
        for (size_t i = 0; i < gs.size(); ++i)
            if (st.gunSince[i] > -1e8)
            {
                const ShotLook* sl = in.patterns && gs[i].key.Has() ? in.patterns->Shot(gs[i].key.v) : nullptr;
                MidCarry::Pulse p;
                p.rgb = sl ? sl->rgb : 0, p.since = st.gunSince[i];
                p.share = drawKnown && all > 0 ? gs[i].draw.v / all : 0.5f; // (what it draws unknown: one size for all)
                p.gun = static_cast<int>(i);
                st.pulses.push_back(p);
            }
        // (the drawing order: the hungriest, then the newest, last - over the others)
        std::stable_sort(st.pulses.begin(), st.pulses.end(), [](const MidCarry::Pulse& a, const MidCarry::Pulse& b) {
            return a.share != b.share ? a.share < b.share : a.since < b.since;
        });
        // (the cells' pattern: the top shot's gun, else the group's hungriest gun with a picture, else its first)
        auto pictured = [&](int i) {
            const ShotLook* sl = in.patterns && gs[static_cast<size_t>(i)].key.Has() ? in.patterns->Shot(gs[static_cast<size_t>(i)].key.v) : nullptr;
            return sl && sl->look && sl->look->ok ? sl : nullptr;
        };
        st.patGun = -1;
        for (size_t j = st.pulses.size(); j-- > 0 && st.patGun < 0;)
            if (pictured(st.pulses[j].gun))
                st.patGun = st.pulses[j].gun;
        float most = -1;
        for (size_t i = 0; i < gs.size() && st.patGun < 0 && st.pulses.empty(); ++i)
        {
            const Gun& g = gs[i];
            if ((g.health.Has() && g.health.v <= 0) || !(st.active < 0 || !g.group.Has() || g.group.v == st.active))
                continue;
            const float d = (pictured(static_cast<int>(i)) ? 1e6f : 0.0f) + (g.draw.Has() ? std::max(0.0f, g.draw.v) : 0.0f);
            if (d > most)
                most = d, st.patGun = static_cast<int>(i);
        }
        if (st.patGun < 0 && !st.pulses.empty())
            st.patGun = st.pulses.back().gun;
        const ShotLook* pl = st.patGun >= 0 ? pictured(st.patGun) : nullptr;
        st.patKey = pl ? Hash().Bytes(pl->look->tile.key.data(), pl->look->tile.key.size()).I(pl->look->tile.w).I(pl->look->tile.h).h : 0;
        const float age = static_cast<float>(t - st.launchAt);
        st.launchA = k.flashS > 0 && age >= 0 && age < 3 * k.flashS ? (1 - age / (3 * k.flashS)) * e.life->fx : 0.0f;
    }
    st.rowH = std::max(st.chipH, st.gunH);
    const float rowGap = Len(k.rowGap, kk);
    st.barW = Len(k.barW, kk), st.barH = Len(k.barH, kk);
    st.barY = st.rowH + rowGap;
    // the energy bar: the arch's energy band laid straight (the maintainer, 6 Dec: "It should look like the optional energy
    // bar that would be at the top of the arch, except straight"): the arch's cells with the arch's cut between two, an
    // even count (10, the maintainer's) lit from the middle out as the arch's two
    // halves (h2_panels.cpp Meter, mirror); the house's slant as the panels' bars (Look::cellSlant)
    if (st.rhythmW != W || st.rhythmH != H)
    {
        st.rhythmW = W, st.rhythmH = H;
        if (!ArchRhythm(in, W, H, st.cellPx, st.cutPx))
            st.cellPx = st.cutPx = 0;
    }
    st.barCells = 0;
    if (st.cellPx > 0)
    {
        // (the maintainer, 6 Dec: "make the energy meter have a total of 10 cells" - MiddleLook::barCells, both halves - the
        // bar's width shared among them with the arch's own cut between two; a cut narrowed to keep a cell 2 px at least)
        const int n = std::max(2, k.barCells / 2 * 2), half = n / 2;
        st.barCells = half;
        st.barCut = std::max(1.0f, roundf(st.cutPx));
        while (st.barCut > 1 && (st.barW - (n - 1) * st.barCut) / n < 2)
            st.barCut -= 1;
        st.barCell = (st.barW - (n - 1) * st.barCut) / n;
        st.barSlant = p.LookOf().cellSlant * u;
    }
    // the launcher row: every launcher (OW 1231), a single mine or countermeasure dropper left out
    // (the 6 Dec rule for the panel, OW 1438-1440; decided for the middle too, 6 Dec: no card)
    st.iconW = Len(k.iconW, kk), st.iconH = Len(k.iconH, kk), st.pipS = Len(k.pip, kk), st.pipGap = Len(k.pipGap, kk), st.lockW = Len(k.lockW, kk);
    float iconGap = Len(k.iconGap, kk);
    // (one shot off keeps its place among them, empty once it has blown up, so no other icon moves: Weapons::gone, as the box's row)
    struct Shown
    {
        int at = -1, kind = -1; // (at < 0: off the ship)
        float burst = -1;
    };
    std::vector<Shown> shown;
    {
        int nMine = 0, nCm = 0;
        auto add = [&](int at, const Fact<int>& kind, const Fact<int>& sub, bool gone) {
            Shown s;
            s.at = gone ? -1 : at, s.kind = kind.Has() ? kind.v : -1;
            if (gone)
            {
                const int place = sub.Has() ? sub.v : -1 - at;
                auto o = std::find_if(st.off.begin(), st.off.end(), [&](const std::pair<int, double>& p) { return p.first == place; });
                if (o == st.off.end())
                    o = st.off.insert(st.off.end(), {place, st.primed ? t : t - kBurstS});
                s.burst = motion && t >= o->second ? Clamp01(static_cast<float>(t - o->second) / kBurstS) : 1.0f;
            }
            nMine += s.kind == kLaunchMine, nCm += s.kind == kLaunchCm;
            shown.push_back(s);
        };
        size_t next = 0, lost = 0;
        std::vector<const LostWeapon*> gone;
        for (const LostWeapon& g : m.weapons.gone)
            if (g.launcher.Has() && g.launcher.v)
                gone.push_back(&g);
        if (gone.empty() && std::none_of(ls.begin(), ls.end(), [](const Launcher& l) { return l.health.Has() && l.health.v <= 0; }))
            st.off.clear(); // (another ship, or mended)
        while (next < ls.size() || lost < gone.size())
            if (lost < gone.size() && (next >= ls.size() || (gone[lost]->at.Has() && gone[lost]->at.v <= static_cast<int>(shown.size()))))
                add(static_cast<int>(shown.size()), gone[lost]->kind, gone[lost]->sub, true), ++lost;
            else
                add(static_cast<int>(next), ls[next].kind, ls[next].sub, ls[next].health.Has() && ls[next].health.v <= 0), ++next;
        shown.erase(std::remove_if(shown.begin(), shown.end(), [&](const Shown& s) {
            return s.kind < 0 || (s.kind == kLaunchMine && nMine == 1) || (s.kind == kLaunchCm && nCm == 1);
        }), shown.end());
    }
    const float maxW = k.maxWidth * W;
    const size_t n = shown.size();
    auto rowW = [&](size_t c, float g) { return c ? c * st.iconW + (c - 1) * g : 0.0f; };
    if (rowW(n, iconGap) > maxW) // (the gaps shrink to their floor, then the row wraps)
        iconGap = k.iconGap.floor;
    size_t perLine = n;
    while (perLine > 1 && rowW(perLine, iconGap) > maxW)
        --perLine;
    const float under1 = st.pipS + st.pipGap + st.lockW + st.pipGap; // (the pips' line and the lock line under each icon)
    st.rowsY = st.barY + st.barH + 2 + rowGap;
    const float lineH = st.iconH + st.pipGap + under1;
    const float wBlock = std::max(std::max(st.groupW, st.barW + 4), rowW(std::min(n, perLine), iconGap));
    for (size_t j = 0; j < n; ++j)
    {
        static const Launcher kNone;
        static const LauncherCarry kNoCarry;
        const bool aboard = shown[j].at >= 0;
        const Launcher& l = aboard ? ls[static_cast<size_t>(shown[j].at)] : kNone;
        const LauncherCarry& lc = aboard ? st.lc[static_cast<size_t>(shown[j].at)] : kNoCarry;
        Icon ic;
        ic.kind = shown[j].kind, ic.burst = shown[j].burst, ic.far = !lc.reaches;
        const size_t line = perLine ? j / perLine : 0, col = perLine ? j % perLine : j;
        const size_t inLine = std::min(perLine, n - line * perLine);
        ic.x = (wBlock - rowW(inLine, iconGap)) / 2 + col * (st.iconW + iconGap);
        ic.y = st.rowsY + line * lineH;
        const int rounds = l.rounds.Has() ? l.rounds.v : -1;
        ic.out = rounds == 0;
        ic.reload = l.reload.Has() ? l.reload.v : 1;
        ic.reloading = !ic.out && ic.reload < 1;
        ic.pips = rounds > 0 && rounds <= k.lastRounds ? rounds : 0;
        ic.lock = lc.lock;
        ic.flash = k.flashS > 0 && t - lc.flashAt < k.flashS ? 1 - static_cast<float>((t - lc.flashAt) / k.flashS) : 0;
        ic.flash *= e.life->fx; // (the lock's white at the flashes' share, LifeNow::fx: none with them off)
        st.icons.push_back(ic);
    }
    const size_t lines = perLine ? (n + perLine - 1) / perLine : 0;
    const float hBlock = n ? st.rowsY + lines * lineH : st.barY + st.barH + 2;
    // ---- its place: always directly under the cursor's ink (the maintainer, 6 Dec: "I recall asking for the
    // weapon/energy/launcher rows below the cursor"): it never moves to another side; short of room (the screen's edge) it is
    // only clamped onto the screen, and it may stand over the arch or the own ship
    const float gapPx = Len(k.gap, kk), reach = st.reach + gapPx;
    const float bx = std::max(0.0f, std::min(st.cx - wBlock / 2, W - wBlock));
    const float by = std::max(0.0f, std::min(st.cy + reach, H - hBlock));
    st.bx0 = roundf(bx), st.by0 = roundf(by), st.bx1 = st.bx0 + wBlock, st.by1 = st.by0 + hBlock;
    float ship[4] = {}; // (the own ship in third person: the report says when the block stands over it)
    const bool hasShip = ShipBox(a, W, H, ship);
    // ---- its parts' keys, a slot each (a gun that fires, the power or one launcher re-sends itself alone): everything a part
    // shows but the fade (blockA: the slots' light, PaintMiddle)
    {
        Hash at;
        at.F(st.bx0).F(st.by0).F(wBlock);
        Hash h = at;
        h.I(st.active).I(st.reaches).F(st.chipW).F(st.chipH);
        for (int g : st.groups)
            h.I(g);
        for (const GunMark& g : st.guns)
            h.F(g.x).I(g.firing).I(g.hollow).I(g.half).I(g.turret).F(roundf(g.burst * 24));
        st.gunsKey = h.h;
        h = at;
        h.I(st.barCells).F(st.barCell).F(st.barCut).F(st.barSlant);
        st.barKey = h.h;
        st.powerKey = h.F(st.powerKnown ? floorf(st.power * st.barCells * 64) : -1).I(static_cast<int64_t>(st.patKey)).h; // (a 64th of a cell: EnergyBar's share; its pattern)
        h = at; // (the shots: the clock while a pulse runs, the launch flash's light)
        h.I(0x5407).I(st.barCells).F(st.barCell).F(st.barCut).F(st.barSlant).F(st.powerKnown ? floorf(st.power * 256) : -1).I(static_cast<int64_t>(st.pulses.size()));
        for (const MidCarry::Pulse& pu : st.pulses)
            h.I(pu.rgb).F(roundf(pu.share * 64)).F(static_cast<float>(motion ? t - pu.since : 0.0));
        h.F(roundf(st.launchA * 32)).I(st.launchRgb);
        st.shotsKey = st.pulses.empty() && st.launchA <= 0 ? 0 : h.h;
        Hash all;
        all.I(static_cast<int64_t>(st.gunsKey)).I(static_cast<int64_t>(st.powerKey)).I(static_cast<int64_t>(st.shotsKey));
        for (Icon& ic : st.icons)
        {
            h = at;
            h.I(ic.kind).F(ic.x).F(ic.y).I(ic.out).I(ic.reloading).F(ic.reloading ? roundf(ic.reload * st.iconH) : 0).I(ic.pips).I(ic.lock).F(roundf(ic.flash * 8)).I(ic.far).F(roundf(ic.burst * 24));
            ic.key = h.h;
            all.I(static_cast<int64_t>(ic.key));
        }
        st.blockKey = st.block ? all.h : 0;
    }
    char buf[256];
    snprintf(buf, sizeof buf, "middle: cursor %s at %.0f,%.0f, %s%s, ink %.0f px across; block %s", st.cursor ? "shown" : "NOT shown (aim.x / aim.y unknown)", st.cx, st.cy,
             st.fireForm ? "FIRE-NOW" : "rest", st.variant == kVarHostile ? " over a hostile" : st.variant == kVarFriendly ? " over a friendly ship" : "", 2 * st.reach,
             st.block ? "" : cruise ? "hidden (cruise)" : "hidden (no fight)");
    st.said = buf;
    if (st.block)
    {
        snprintf(buf, sizeof buf, "under the cursor%s, %.0f x %.0f px, light %.2f; group row %.0f px (chip %.0f x %.0f%s), bar %.0f x %.0f, %zu launcher icons %.0f x %.0f",
                 st.by0 < roundf(st.cy + reach) ? " (clamped onto the screen)" : "", wBlock, hBlock, st.blockA, st.groupW, st.chipW, st.chipH, st.reaches ? "" : " hollow: out of reach", st.barW, st.barH, st.icons.size(), st.iconW, st.iconH);
        st.said += buf;
        if (st.barCells > 0)
            snprintf(buf, sizeof buf, "; the bar the arch's cells: %d a side, %.1f px long, cut %.0f px (the arch's cut %.1f px; its E2 band %.1f px wide)",
                     st.barCells, st.barCell, st.barCut, st.cutPx, st.cellPx);
        else
            snprintf(buf, sizeof buf, "; NO BAR (%s)", st.powerKnown ? "the arch's rhythm not solved: no FrameIn::archSolve or no solve" : "own.power not given");
        st.said += buf;
        if (hasShip)
        {
            snprintf(buf, sizeof buf, "; the own ship's box %.0f,%.0f-%.0f,%.0f px%s", ship[0], ship[1], ship[2], ship[3],
                     st.bx0 < ship[2] && ship[0] < st.bx1 && st.by0 < ship[3] && ship[1] < st.by1 ? ": the block stands over it" : ": the block clear of it");
            st.said += buf;
        }
    }
    st.primed = true, st.lastT = t;
    // its block's outline while it stands: a keep-out for the screen elements measured after it (ElementOut::marks: the
    // travel marks, unit 9)
    e.marks.clear();
    if (st.block)
    {
        ElementOut::Other o;
        o.x0 = st.bx0, o.y0 = st.by0, o.x1 = st.bx1, o.y1 = st.by1, o.mark = true;
        e.marks.push_back(o);
    }
    // the whole screen (Home::Screen): the marks stand wherever their points are
    s.w = W, s.h = H, s.rows = 0;
    return s;
}

void KeysMiddle(const Model& m, const ElementOut& e, Hash& kept, Hash&, Hash& live)
{
    const MidCarry* st = static_cast<const MidCarry*>(e.kindState.get());
    if (!st)
        return;
    kept.I(static_cast<int64_t>(st->lookKey)).F(st->kc).F(st->kl).F(st->k).I(StandingRgb(m.travel.colours, kFriendly)); // (the friendly cursor's colour)
    // (live: what moves - the cursor, the clock while something turns, the leads, the block's key and its fade)
    live.F(roundf(st->cx)).F(roundf(st->cy)).I(st->fireForm).I(st->variant).I(static_cast<int64_t>(st->blockKey)).F(st->blockA);
    if (e.life->moves)
        live.F(static_cast<float>(m.given.t));
    for (const Lead& l : m.aim.leads)
        live.Fact(l.x).Fact(l.y).Fact(l.target).Fact(l.cls).Fact(l.id);
    live.Fact(m.aim.tx).Fact(m.aim.ty).Fact(m.aim.fireNow);
}

// ---- the block's parts, each into its own slot (px from the block's corner, MidCarry)
namespace
{
// a weapon shot off the ship (OW 1231 "blows up and disappears"): its lines (px) fly apart from `mid` in red, white at first,
// and it is gone (`burst` 0..1 of it; 1 nothing). One form for a launcher's icon and a gun's mark
void BlowApart(Painter& q, Lists& l, const MiddleLook& k, const std::vector<std::vector<P>>& lines, P mid, float burst, float wide)
{
    if (burst < 0 || burst >= 1)
        return;
    const float way = 1 - (1 - burst) * (1 - burst), left = 1 - burst * burst;
    int n = 0;
    for (const std::vector<P>& ln : lines)
        for (size_t i = 0; i + 1 < ln.size(); ++i, ++n)
        {
            const P a = ln[i], b = ln[i + 1];
            const P c{(a.x + b.x) / 2, (a.y + b.y) / 2};
            const float far = way * (0.7f + 0.25f * (n % 3)), turn = way * (n % 2 ? 2.4f : -1.9f), cs = cosf(turn), sn = sinf(turn);
            const P to{c.x + (c.x - mid.x) * far * 1.6f, c.y + (c.y - mid.y) * far * 1.6f};
            auto at = [&](P p) { return P{to.x + (p.x - c.x) * cs - (p.y - c.y) * sn, to.y + (p.x - c.x) * sn + (p.y - c.y) * cs}; };
            Stroke1(q, {at(a), at(b)}, false, wide, burst < 0.15f ? kColWhite : kFamRed, left, k.lineGlow, l);
        }
}
// the group row: the active group's number in the filled chip, the others' numbers, a mark a gun of the active group
void GunRow(Painter& q, Lists& l, const MiddleLook& k, const MidCarry& st)
{
    const float gx = st.bx0 + (st.bx1 - st.bx0 - st.groupW) / 2, gyMid = st.by0 + st.rowH / 2;
    float x = gx;
    if (st.active >= 0)
    {
        // (the HoloHUD's lit cell - the raster rows and the lit top edge of the arch's and the panels' bars, a short halo:
        // Painter::SmallCell - in the group's YELLOW, PX4's cut box, the dark digit: r10's group chip, PX4_rest_1920.png)
        // Its guns do not reach the target: the same box hollow, as a gun's empty cell below, its digit light (OW 2325)
        const float cy0 = gyMid - st.chipH / 2;
        const std::vector<P> chip = q.CutBox(x, cy0, x + st.chipW, cy0 + st.chipH, 4);
        q.CellBed(chip);
        if (st.reaches)
        {
            q.SmallCell(chip, kFamGroup, l.v[kLCells]);
        }
        else
        {
            const float w = std::max(k.lineFloor, 1.5f * st.k), in = w / 2; // (its outline whole: an empty cell's own is too faint to tell at a glance)
            q.Cell(chip, kFamGroup, false, l.v[kLLight]);
            Stroke1(q, q.CutBox(x + in, cy0 + in, x + st.chipW - in, cy0 + st.chipH - in, 4), true, w / q.U(), kFamGroup, 1.0f, 0, l);
        }
        q.Word(x + st.chipW / 2, gyMid, std::to_wstring(st.active), st.chipPx, "mm", 1, st.reaches ? 1 : 10 + kFamGroup, nullptr, false);
        x += st.chipW + Len(k.gunGap, st.k);
    }
    for (int g : st.groups)
        if (g != st.active)
        {
            size_t at[kLayers];
            Mark(l, at);
            const float px = k.digitPx * st.k;
            x += q.Word(x, gyMid, std::to_wstring(g), px, "lm") + Len(k.gunGap, st.k);
            ScaleAlpha(l, k.otherAlpha, at);
        }
    for (const GunMark& g : st.guns)
    {
        const float mx0 = gx + g.x, my0 = gyMid - st.gunH / 2, mx1 = mx0 + st.gunW, my1 = my0 + st.gunH;
        // (a turret: its bar with shoulders - its top part a narrow cap, a turret's barrel over its base, so it reads by its
        // silhouette at true size: two quads, cells as any. A point on a 9 px bar, the first try, did not read at true size: the
        // maintainer, OW 2491-2495, "The image is entirely unclear")
        const float capW = g.turret ? std::max(3.0f, roundf(0.45f * st.gunW)) : 0.0f;
        auto parts = [&](float top) {
            std::vector<std::vector<P>> o;
            if (capW > 0)
            {
                const float cap = std::max(2.0f, roundf(0.4f * (my1 - top))), cx0 = (mx0 + mx1 - capW) / 2, cx1 = cx0 + capW;
                o.push_back({{cx0, top}, {cx1, top}, {cx1, top + cap}, {cx0, top + cap}});
                o.push_back({{mx0, top + cap}, {mx1, top + cap}, {mx1, my1}, {mx0, my1}});
            }
            else
                o.push_back({{mx0, top}, {mx1, top}, {mx1, my1}, {mx0, my1}});
            return o;
        };
        auto outline = [&](float top) { // (the parts' one outline, closed)
            const std::vector<std::vector<P>> o = parts(top);
            if (o.size() == 1)
                return std::vector<P>{o[0][0], o[0][1], o[0][2], o[0][3], o[0][0]};
            return std::vector<P>{o[0][0], o[0][1], o[0][2], o[1][1], o[1][2], o[1][3], o[1][0], o[0][3], o[0][0]};
        };
        if (g.burst >= 0) // (shot off: its outline flies apart, then its place stays empty)
        {
            BlowApart(q, l, k, {outline(my0)}, {(mx0 + mx1) / 2, (my0 + my1) / 2}, g.burst, std::max(k.lineFloor, 1.5f * st.k) / q.U());
            continue;
        }
        // (a gun that cannot point toward the target: the bar at half height from its foot, at 60 %)
        const std::vector<std::vector<P>> box = parts(g.half && !g.hollow ? my1 - st.gunH / 2 : my0);
        // (a gun a cell: lit ICE ready, lit YELLOW firing, the hollow cell with no energy - the arch's and the bars' cells)
        for (const std::vector<P>& b : parts(my0))
            q.CellBed(b);
        for (const std::vector<P>& b : box)
            if (g.hollow)
                q.Cell(b, kFamIce, false, l.v[kLLight]);
            else if (g.half)
                q.SmallCell(b, kFamIce, l.v[kLCells], 0.6f);
            else
                q.SmallCell(b, g.firing ? kFamGroup : kFamIce, l.v[kLCells]);
    }
}
// the energy bar: the arch's energy band laid straight (MeasureMiddle: its cells, the arch's rhythm). The arch's meter's
// drawing, cell by cell (h2_panels.cpp Meter): every cell's bed and hollow form, or `lit` the lit cells over them, the next
// cell lit at its share in 64ths; lit from the middle out, as the arch's two halves from the crown
void EnergyBar(Painter& q, Lists& l, const MidCarry& st, bool lit)
{
    const float bx = st.bx0 + (st.bx1 - st.bx0 - st.barW) / 2 - st.barSlant / 2, by = st.by0 + st.barY + 1;
    const int half = st.barCells, n = 2 * half;
    // (the cells left to right; the i-th from the middle out of a half: half - 1 - i on the left, half + i on the right)
    const std::vector<std::vector<P>> cells = BarCells(bx - st.barCut / 2, by, bx + st.barW + st.barCut / 2, st.barH, n, st.barCut, st.barSlant);
    const float on = st.power * half;
    const int whole = std::min(half, static_cast<int>(floorf(on)));
    const float share = floorf((on - whole) * 64) / 64;
    for (int i = 0; i < n && i < static_cast<int>(cells.size()); ++i)
    {
        const std::vector<P>& cell = cells[static_cast<size_t>(i)];
        if (!lit)
        {
            q.CellBed(cell);
            q.Cell(cell, kFamPower, false, l.v[kLLight]);
            continue;
        }
        const int out = i < half ? half - 1 - i : i - half; // (its place from the middle)
        // (the lit cells, then the gun's shot's picture laid over them in its own colour: CellPattern::over, as the list's bars)
        const float a = out < whole ? 1.0f : out == whole ? share : 0.0f;
        if (a <= 0)
            continue;
        q.Cell(cell, kFamPower, true, l.v[kLCells], a);
        if (q.PatternIsOver())
            q.PatternOver({cell}, cell, l.v[kLInk], a);
    }
}
// the energy bar's shots (MidCarry::Pulse): each firing gun's train of pulses, kPulseEvery apart, each running from the middle out
// to the energy's end over kPulseRun and fading as it goes, as long as its share of the guns' draw makes it (kPulseLeast of a half
// at the least, kPulseMost at the most), in its shot's colour over the lit cells only; no motion: one standing at the half way.
// A launch: the bar's outline in the launcher's colour (no energy taken: OW 564)
constexpr float kPulseEvery = 0.30f, kPulseRun = 0.45f, kPulseLeast = 0.12f, kPulseMost = 0.42f;
void EnergyShots(Painter& q, Lists& l, const MiddleLook& k, const MidCarry& st, double t, bool motion)
{
    const float bx = st.bx0 + (st.bx1 - st.bx0 - st.barW) / 2 - st.barSlant / 2, by = st.by0 + st.barY + 1;
    const float mid = bx + st.barSlant / 2 + st.barW / 2, halfW = st.barW / 2, lit = std::max(0.0f, st.power) * halfW;
    Look lk = q.LookOf();
    for (const MidCarry::Pulse& p : st.pulses)
    {
        if (!(lit > 1))
            break;
        int fam = kFamPower;
        if (p.rgb)
            lk.fam[kFamOwn3][0] = lk.fam[kFamOwn3][1] = p.rgb, fam = kFamOwn3;
        Painter pq = q.With(l, lk);
        const float len = (kPulseLeast + (kPulseMost - kPulseLeast) * Clamp01(p.share)) * halfW;
        const double age = std::max(0.0, t - p.since);
        for (int n = 0; n < 2; ++n)
        {
            const float s = motion ? static_cast<float>(fmod(age, static_cast<double>(kPulseEvery)) + n * kPulseEvery) / kPulseRun : (n ? 2.0f : 0.5f);
            if (s >= 1)
                continue;
            const float d = s * lit, a = 0.9f * sqrtf(1 - s);
            for (const float side : {-1.0f, 1.0f})
            {
                const float x0 = mid + side * std::max(0.0f, d - len / 2), x1 = mid + side * std::min(lit, d + len / 2);
                const float lo = std::min(x0, x1), hi = std::max(x0, x1);
                if (hi - lo < 0.5f)
                    continue;
                pq.Fill({{lo, by}, {hi, by}, {hi, by + st.barH}, {lo, by + st.barH}}, fam, 0.25f, a, l.v[kLInk]);
            }
        }
    }
    if (st.launchA > 0)
    {
        int fam = kFamPower;
        if (st.launchRgb)
            lk.fam[kFamOwn4][0] = lk.fam[kFamOwn4][1] = st.launchRgb, fam = kFamOwn4;
        Painter pq = q.With(l, lk);
        const float w = std::max(k.lineFloor, 1.5f * st.k), o = w;
        Stroke1(pq, {{bx - o, by - o}, {bx + st.barW + st.barSlant + o, by - o}, {bx + st.barW + st.barSlant + o, by + st.barH + o}, {bx - o, by + st.barH + o}}, true,
                w / q.U(), fam, st.launchA, k.lineGlow, l);
    }
}
// one launcher of the row: its kind's symbol; dim and refilling bottom to top while reloading; RED when out; red pips on
// the last rounds; the lock line under a seeker; a flash (fired, refilled, locked)
void LauncherIcon(Painter& q, Lists& l, const MiddleLook& k, const MidCarry& st, const Icon& ic)
{
    const float ix = st.bx0 + ic.x, iy = st.by0 + ic.y, u = q.U();
    const float wide = std::max(k.lineFloor, 1.5f * st.k) / u;
    if (ic.burst >= 0) // (shot off: its lines fly apart in red, white at first, and it is gone)
    {
        std::vector<std::vector<P>> lines;
        IconLines(ic.kind, lines);
        for (std::vector<P>& ln : lines)
            for (P& p : ln)
                p = {ix + p.x * st.iconW, iy + p.y * st.iconH};
        BlowApart(q, l, k, lines, {ix + st.iconW / 2, iy + st.iconH / 2}, ic.burst, wide);
        return;
    }
    const int fam = ic.flash > 0 ? kColWhite : ic.out ? kFamRed : kFamIce;
    const float alpha = (ic.reloading && !(ic.flash > 0) ? k.reloadAlpha : 1.0f) * (ic.far ? 0.7f : 1.0f);
    if (ic.reloading) // (the refill: a soft fill rising from the foot)
    {
        const float top = iy + st.iconH * (1 - Clamp01(ic.reload));
        q.Fill({{ix, top}, {ix + st.iconW, top}, {ix + st.iconW, iy + st.iconH}, {ix, iy + st.iconH}}, kFamIce, 0.2f, 0.28f, l.v[kLInk]);
    }
    std::vector<std::vector<P>> lines;
    IconLines(ic.kind, lines);
    for (std::vector<P>& ln : lines)
    {
        for (P& p : ln)
            p = {ix + p.x * st.iconW, iy + p.y * st.iconH};
        if (!ic.far)
        {
            Stroke1(q, ln, false, wide, fam, alpha, k.lineGlow, l);
            continue;
        }
        // (out of reach: the same lines broken in short dashes)
        const float dash = std::max(2.0f, 0.15f * st.iconH), gap = std::max(2.0f, 0.13f * st.iconH);
        float left = dash;
        bool on = true;
        for (size_t i = 0; i + 1 < ln.size(); ++i)
        {
            const float len = hypotf(ln[i + 1].x - ln[i].x, ln[i + 1].y - ln[i].y);
            for (float at = 0; len - at > 0.01f;)
            {
                const float to = std::min(len, at + left);
                auto pt = [&](float s) { return P{ln[i].x + (ln[i + 1].x - ln[i].x) * s / len, ln[i].y + (ln[i + 1].y - ln[i].y) * s / len}; };
                if (on)
                    Stroke1(q, {pt(at), pt(to)}, false, wide, fam, alpha, 0, l);
                left -= to - at, at = to;
                if (left <= 0.01f)
                    on = !on, left = on ? dash : gap;
            }
        }
    }
    if (ic.flash > 0)
        q.Fill({{ix, iy}, {ix + st.iconW, iy}, {ix + st.iconW, iy + st.iconH}, {ix, iy + st.iconH}}, kColWhite, 0, 0.35f * ic.flash, l.v[kLInk]);
    const float py = iy + st.iconH + st.pipGap;
    for (int i = 0; i < ic.pips; ++i)
    {
        const float pw = ic.pips * st.pipS + (ic.pips - 1) * st.pipGap, px0 = ix + (st.iconW - pw) / 2 + i * (st.pipS + st.pipGap);
        q.Fill({{px0, py}, {px0 + st.pipS, py}, {px0 + st.pipS, py + st.pipS}, {px0, py + st.pipS}}, kFamRed, 0, 1, l.v[kLInk]);
    }
    if (ic.lock)
    {
        const float ly = py + st.pipS + st.pipGap + st.lockW / 2;
        Stroke1(q, {{ix, ly}, {ix + st.iconW, ly}}, false, st.lockW / u, kFamIce, 1.0f, 0, l); // (ice white: design section 8 (b))
    }
}
} // namespace

void PaintMiddle(Ctx& c)
{
    if (!c.in.middle || !c.e.kindState)
        return;
    const MiddleLook& k = *c.in.middle;
    MidCarry& st = *static_cast<MidCarry*>(c.e.kindState.get());
    const Model& m = c.m;
    const float u = c.u, W = c.W, H = c.H;
    const double t = m.given.t;
    const bool motion = c.e.life->moves;
    // ---- the kept block: every form a template at the origin
    if (c.chrome)
    {
        c.e.pending.clear();
        c.e.pending.push_back("each gun's own reach (only the group's: the chip hollow, GroupReaches)");
        // (the friendly cursor's colour: the game's own, the install's and the colour-blind preset's - in the templates' own slot)
        Look friendLook = c.p.LookOf();
        friendLook.fam[kFamOwn1][0] = friendLook.fam[kFamOwn1][1] = StandingRgb(m.travel.colours, kFriendly);
        for (int part = 0; part < kMidParts; ++part)
            for (int stt = 0; stt < 2; ++stt)
                for (int spin = 0; spin < 2; ++spin)
                    for (int var = 0; var < kVariants; ++var)
                    {
                        Lists* tp = PartTemplate(c, TemplateId(part, stt, spin, var));
                        if (!tp)
                            continue;
                        Painter q = c.p.With(*tp, friendLook);
                        const float sc = part == kMidCursor ? st.kc : st.kl;
                        q.Into({-64 * sc, -64 * sc, 64 * sc, 64 * sc});
                        for (const MidMark& mk : k.marks)
                        {
                            if (mk.part != part || (mk.state != kMidAny && mk.state != stt) || ((mk.spin != 0) != (spin != 0)))
                                continue;
                            const int fam = FamOf(mk.fam, var, part != kMidCursor);
                            const float wpx = std::max(k.lineFloor, mk.w * sc);
                            std::vector<Stroke> ss;
                            Strokes(mk, sc, ss);
                            for (const Stroke& s : ss)
                            {
                                if (s.dot)
                                    q.Fill(s.pts, fam, 0.25f, mk.alpha, tp->v[kLInk]);
                                else
                                    Stroke1(q, s.pts, s.closed, wpx / u, fam, mk.alpha, k.lineGlow, *tp);
                            }
                        }
                        if (!q.ok)
                            c.p.ok = false, c.p.why = q.why;
                    }
    }
    c.e.drew.erase(std::remove_if(c.e.drew.begin(), c.e.drew.end(), [](const std::string& s) { return s.rfind("middle:", 0) == 0; }), c.e.drew.end());
    c.e.drew.push_back(st.said);
    // ---- live: the lead marks (under the cursor), the cursor, the block
    const Aim& a = m.aim;
    const bool snap = a.fireNow.Has() && a.fireNow.v;
    for (const Lead& l : a.leads) // (over the own ship too, as the game's own crosses)
    {
        if (!l.x.Has() || !l.y.Has())
            continue;
        const bool target = l.target.Has() && l.target.v;
        const int cls = l.cls.Has() ? l.cls.v : kLeadOther;
        if (!target && cls != kLeadShip) // (the game's rule: a cross on the target and on the ships of its mask, none else)
            continue;
        const int part = target ? kMidLeadTarget : kMidLeadOther;
        const float lx = l.x.v * W, ly = l.y.v * H;
        const float dx = lx - st.cx, dy = ly - st.cy;
        const bool under = snap && dx * dx + dy * dy < std::max(st.reach, 6.0f) * std::max(st.reach, 6.0f);
        bool hostile = false;
        if (target && m.target.attitude.Has())
            hostile = m.target.attitude.v == kHostile;
        else
            for (const Contact& ct : m.contacts)
                if (ct.id.Has() && l.id.Has() && ct.id.v == l.id.v && ct.attitude.Has())
                    hostile = ct.attitude.v == kHostile;
        const int var = under ? kLeadUnder : hostile ? kLeadHostile : kLeadPlain;
        PartXf(c, TemplateId(part, 0, 0, var), lx, ly, 0, 1);
        float spinAng = 0; // (one spin a part: its first spinning mark's)
        for (const MidMark& mk : k.marks)
            if (mk.part == part && mk.spin != 0)
            {
                spinAng = motion ? static_cast<float>(fmod(mk.spin * t, 360.0)) : 0;
                break;
            }
        PartXf(c, TemplateId(part, 0, 1, var), lx, ly, spinAng, 1);
    }
    if (st.cursor)
    {
        const int stt = st.fireForm ? 1 : 0;
        PartXf(c, TemplateId(kMidCursor, stt, 0, st.variant), st.cx, st.cy, 0, 1);
        float spinAng = 0;
        for (const MidMark& mk : k.marks)
            if (mk.part == kMidCursor && mk.spin != 0 && (mk.state == kMidAny || mk.state == stt))
            {
                spinAng = motion ? static_cast<float>(fmod(mk.spin * t, 360.0)) : 0;
                break;
            }
        PartXf(c, TemplateId(kMidCursor, stt, 1, st.variant), st.cx, st.cy, spinAng, 1);
    }
    if (!st.block)
        return;
    // (a part of the block into its own slot when its key changed; the fight's fade in and out is the slots' light, nothing
    // painted or sent again)
    auto part = [&](uint64_t key, auto&& draw) {
        Hash h;
        h.I(0xB10C).I(static_cast<int64_t>(key)).I(static_cast<int64_t>(c.lookKey));
        Lists* l = c.Own(h.h, st.blockA);
        if (!l)
            return;
        Look own = c.p.LookOf();
        own.glowK *= k.blockGlow;
        Painter q = c.p.With(*l, own);
        q.Into({st.bx0, st.by0, st.bx1, st.by1});
        draw(q, *l);
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    };
    part(st.gunsKey, [&](Painter& q, Lists& l) { GunRow(q, l, k, st); });
    if (st.powerKnown && st.barCells > 0) // (power unknown or no arch solve: no bar)
    {
        part(st.barKey, [&](Painter& q, Lists& l) { EnergyBar(q, l, st, false); });
        part(st.powerKey, [&](Painter& q, Lists& l) {
            // (its cells' pattern: the shot's picture of the gun that matters now, h2_barlook.h ShotPattern; said when plain)
            const float bx = st.bx0 + (st.bx1 - st.bx0 - st.barW) / 2 - st.barSlant / 2, by = st.by0 + st.barY + 1;
            const std::vector<std::vector<P>> cells = BarCells(bx - st.barCut / 2, by, bx + st.barW + st.barCut / 2, st.barH, 2 * st.barCells, st.barCut, st.barSlant);
            const Gun* g = st.patGun >= 0 && st.patGun < static_cast<int>(m.weapons.guns.size()) ? &m.weapons.guns[static_cast<size_t>(st.patGun)] : nullptr;
            const ShotLook* sl = g && c.in.patterns && g->key.Has() ? c.in.patterns->Shot(g->key.v) : nullptr;
            const std::string gun = !g ? std::string() : g->name.Has() && !g->name.v.empty() ? h2text::Utf8(g->name.v) : "gun " + std::to_string(st.patGun + 1);
            CellPattern pat;
            const bool worn = !cells.empty() && ShotPattern(c, sl, gun, cells[0], pat);
            PatternAs as(q, worn ? &pat : nullptr);
            EnergyBar(q, l, st, true);
        });
        if (st.shotsKey) // (the shots over the lit cells, and a launch's outline)
            part(st.shotsKey, [&](Painter& q, Lists& l) { EnergyShots(q, l, k, st, t, motion); });
    }
    for (const Icon& ic : st.icons)
        part(ic.key, [&](Painter& q, Lists& l) {
            const Look still = q.CalmGlow(); // (lines a pixel or two wide: more light round them fills the symbol)
            Painter calm = q.With(still);
            LauncherIcon(calm, l, k, st, ic);
        });
}
} // namespace h2
