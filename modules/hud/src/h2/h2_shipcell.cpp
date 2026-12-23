// Live ships in the HUD: their look's file, the cells and their passes (h2_shipcell.h).
#include "h2_shipcell.h"

#include "h2_lookfile.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace h2
{
namespace
{
namespace lf = lookfile;
constexpr float kGone = 0.5f;     // a cell nobody asks for this long (s) gives its place back
constexpr float kAgain = 1;       // one that could not be made is tried again after so long (s)
constexpr float kOther = 0.06f;   // made anew at another size when it is this share larger or smaller than it was made
constexpr float kStill = 0.35f;   // a turn that moves no point of the picture by more (px) looks the same
constexpr int kGutter = 2;        // texels between two on the surface, so none is read into another
constexpr float kSpread = 1.6f;   // a blur's copies lie within this many times its reach

// ---- the file
// a cell of rrggbb, or the word side
bool ReadRgb(const std::string& c, uint32_t& to, std::string& why)
{
    if (c == "side")
        return to = kSideRgb, true;
    char* end = nullptr;
    const unsigned long v = strtoul(c.c_str(), &end, 16);
    if (c.size() != 6 || *end || c.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        return why = "a colour is rrggbb or side, not " + c, false;
    return to = static_cast<uint32_t>(v), true;
}
constexpr float kMostLight = 2, kMostReach = 60;
constexpr lf::Field<ShipLook> kSets[] = {
    lf::Number<&ShipLook::fine>("fine", "", 1, 4),
    lf::Number<&ShipLook::fineMost>("fine_most", "px", 64, 2048),
    lf::Number<&ShipLook::calm>("calm", "a s", 0.5f, 60),
    lf::Number<&ShipLook::coarse>("coarse", "", 1, 1000),
    lf::Number<&ShipLook::least>("least", "px", 0, 20),
    lf::Number<&ShipLook::ambient>("ambient", "", 0, 1),
    lf::Number<&ShipLook::beatHz>("beat_hz", "a s", 0, lf::kBeatHz),
    lf::Number<&ShipLook::beatLow>("beat_low", "", 0, 1),
    lf::Number<&ShipLook::wire, &WireStyle::nearer>("nearer", "radii", 0, 0.5f),
    lf::Number<&ShipLook::wire, &WireStyle::thin, &ThinRule::flat>("thin_flat", "px", 0, lf::kSize),
    lf::Number<&ShipLook::wire, &WireStyle::thin, &ThinRule::slope>("thin_slope", "px a deg", 0, 10),
    lf::Number<&ShipLook::wire, &WireStyle::thin, &ThinRule::least>("thin_least", "px", 0, lf::kSize),
    lf::Number<&ShipLook::wire, &WireStyle::thin, &ThinRule::fade>("thin_fade", "px", 0, lf::kSize),
    lf::Number<&ShipLook::wire, &WireStyle::thin, &ThinRule::loose>("thin_loose", "deg", 0, 180),
    lf::Number<&ShipLook::wire, &WireStyle::thin, &ThinRule::dense>("thin_dense", "sides", 0.5f, 1000),
    lf::Number<&ShipLook::wire, &WireStyle::thin, &ThinRule::dimmest>("thin_dimmest", "", 0, 1),
};
bool ReadSet(ShipLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }

const char* const kUseWords[] = {"card", "mark", "own"};
static_assert(sizeof kUseWords / sizeof *kUseWords == kCellUses, "a word a use");
constexpr lf::Rule kRate = [] {
    lf::Rule r;
    r.name = "a second", r.lo = 0, r.hi = 240;
    return r;
}();
bool ReadRate(ShipLook& k, const lf::Cells& c, std::string& why)
{
    int use = 0;
    const lf::Words uses(kUseWords);
    if (!uses.Of(c[2], use))
        return why = "which picture: " + uses.All(), false;
    return lf::ReadNumber(kRate, c[3], k.perSecond[use], why);
}

const char* const kFrameWords[] = {"eye", "ship"};
constexpr lf::Field<CellLamp> kLampFields[] = {
    lf::Word<&CellLamp::frame>("frame", lf::Words(kFrameWords)),
    lf::Number<&CellLamp::to, &V3::x>("x", "", -1, 1),
    lf::Number<&CellLamp::to, &V3::y>("y", "", -1, 1),
    lf::Number<&CellLamp::to, &V3::z>("z", "", -1, 1),
    lf::Number<&CellLamp::light>("light", "", 0, 1),
};
bool ReadLamp(ShipLook& k, const lf::Cells& c, std::string& why)
{
    CellLamp l;
    const int at = atoi(c[2].c_str());
    if (at < 1 || at > kMostLamps || c[2].size() != 1)
        return why = "a lamp is 1 to " + std::to_string(kMostLamps), false;
    if (!lf::Place(kLampFields, l, c, 3, why) || !ReadRgb(c[8], l.rgb, why))
        return false;
    if (!(l.to.x * l.to.x + l.to.y * l.to.y + l.to.z * l.to.z > 0))
        return why = "a lamp stands somewhere: x y z are all 0", false;
    if (k.lamps.size() < static_cast<size_t>(at))
        k.lamps.resize(static_cast<size_t>(at), CellLamp{{0, 0, 1}, kLampEye, 0, 0});
    return k.lamps[static_cast<size_t>(at - 1)] = l, true;
}

const char* const kKindWords[] = {"outline", "inner", "gun", "mount", "hurt"};
static_assert(sizeof kKindWords / sizeof *kKindWords == kLineKinds, "a word a kind");
constexpr lf::Field<LineStyle> kLineFields[] = {
    lf::Number<&LineStyle::white>("white", "", 0, 1),
    lf::Number<&LineStyle::thin>("thin", "px", 0.25f, 8),
    lf::Number<&LineStyle::wide>("wide", "px", 0.25f, 8),
    lf::Number<&LineStyle::light>("light", "", 0, 1),
    lf::Number<&LineStyle::dim>("dim", "", 0, 1),
    lf::Number<&LineStyle::far1>("far", "", 0, 1),
    lf::Number<&LineStyle::flat>("flat", "", 0, 1),
    lf::Number<&LineStyle::need>("need", "", 0, 4),
};
bool ReadKind(ShipLook& k, const lf::Cells& c, std::string& why)
{
    int kind = 0;
    const lf::Words kinds(kKindWords);
    if (!kinds.Of(c[2], kind))
        return why = "which lines: " + kinds.All(), false;
    LineStyle l;
    if (!lf::Place(kLineFields, l, c, 4, why) || !ReadRgb(c[3], l.rgb, why))
        return false;
    return k.wire.kind[kind] = l, true;
}
bool ReadHurt(ShipLook& k, const lf::Cells& c, std::string& why)
{
    lf::Rule share;
    share.name = "wash", share.lo = 0, share.hi = 1;
    for (int i = 0; i < 2; ++i)
        if (!ReadRgb(c[static_cast<size_t>(2 + 2 * i)], k.wire.hurt[i], why) || !lf::ReadNumber(share, c[static_cast<size_t>(3 + 2 * i)], k.wash[i], why))
            return false;
    return true;
}

const char* const kWhatWords[] = {"paint", "body", "wire", "lines"};
const char* const kHowWords[] = {"over", "add"};
const char* const kInsideWords[] = {"all", "on"};
const char* const kWhenWords[] = {"always", "new", "hit", "chosen", "launch"};
const char* const kShapeWords[] = {"blur", "ring", "soft"};
constexpr lf::Field<CellPass> kPassWords[] = {
    lf::Word<&CellPass::what>("what", lf::Words(kWhatWords)),
    lf::Word<&CellPass::how>("how", lf::Words(kHowWords)),
    lf::Word<&CellPass::inside>("inside", lf::Words(kInsideWords)),
    lf::Word<&CellPass::when>("when", lf::Words(kWhenWords)),
};
constexpr lf::Field<CellPass> kPassNumbers[] = {
    lf::Number<&CellPass::light>("light", "", 0, kMostLight),
    lf::Number<&CellPass::px>("px", "px", 0, kMostReach),
    lf::Number<&CellPass::share>("share", "of its size", 0, 0.5f),
    lf::Number<&CellPass::taps>("copies", "", 1, kMostTaps),
};
bool ReadPass(ShipLook& k, const lf::Cells& c, std::string& why)
{
    CellPass p;
    p.name = c[2];
    const lf::Words shapes(kShapeWords);
    if (!lf::Place(kPassWords, p, c, 3, why) || !ReadRgb(c[7], p.rgb, why) || !lf::Place(kPassNumbers, p, c, 8, why))
        return false;
    if (!shapes.Of(c[12], p.shape))
        return why = "its copies lie as a " + shapes.All(), false;
    const auto at = std::find_if(k.passes.begin(), k.passes.end(), [&](const CellPass& q) { return q.name == p.name; });
    if (at != k.passes.end())
        return *at = p, true; // (one of the look it is a copy of, made another)
    if (k.passes.size() >= static_cast<size_t>(kMostPasses))
        return why = "at most " + std::to_string(kMostPasses) + " passes", false;
    return k.passes.push_back(p), true;
}
constexpr lf::Row<ShipLook> kLookRows[] = {
    {"set", "set <key> <field> <value>", 4, 4, 3, ReadSet},
    {"rate", "rate <key> card|mark|own <a second>", 4, 4, 3, ReadRate},
    {"lamp", "lamp <key> <1..3> eye|ship <x> <y> <z> <light> <colour>", 9, 9, 3, ReadLamp},
    {"line", "line <key> <kind> <colour> <white> <thin> <wide> <light> <dim> <far> <flat> <need>", 12, 12, 3, ReadKind},
    {"hurt", "hurt <key> <colour> <wash> <colour> <wash>", 6, 6, 2, ReadHurt},
    {"pass", "pass <key> <name> <what> <how> <inside> <when> <colour> <light> <px> <share> <copies> blur|ring|soft", 13, 13, 3, ReadPass},
};

bool Alike(const std::vector<TargetPart>& a, const std::vector<TargetPart>& b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](const TargetPart& x, const TargetPart& y) { return x.name.v == y.name.v && ToneOf(x.health, kWireWhole) == ToneOf(y.health, kWireWhole); });
}
bool Beats(const ShipAsk& a)
{
    return std::any_of(a.parts.begin(), a.parts.end(), [](const TargetPart& p) { return ToneOf(p.health, kWireWhole).beats; }) ||
           std::any_of(a.mounts.begin(), a.mounts.end(), [](const TargetMount& m) { return ToneOf(m).beats; });
}
// the picture would come out as it is
bool LooksSame(const ShipAsk& a, const ShipAsk& b)
{
    if (a.rgb != b.rgb || a.came != b.came || a.hit != b.hit || a.launch != b.launch || a.chosen != b.chosen || a.drawn != b.drawn || a.fx != b.fx || a.glow != b.glow ||
        std::fabs(a.eye - b.eye) > 0.01f * a.eye || std::fabs(a.tall - b.tall) > 0.01f ||
        std::fabs(a.half - b.half) > 0.005f * a.half || Beats(a) || !Alike(a.parts, b.parts) || !WireFits(a.mounts, b.mounts) ||
        !std::equal(a.mounts.begin(), a.mounts.end(), b.mounts.begin(), [](const TargetMount& x, const TargetMount& y) { return ToneOf(x) == ToneOf(y); }))
        return false;
    float most = 0, lamps = 0;
    for (int i = 0; i < 9; ++i)
        most = std::max(most, std::fabs(a.turn[i] - b.turn[i])), lamps = std::max(lamps, std::fabs(a.lamp[i] - b.lamp[i]));
    return most * static_cast<float>(a.px) / 2 < kStill && lamps < 0.02f;
}
float When(const CellPass& p, const ShipAsk& a)
{
    const float v = p.when == kPassNew ? a.came : p.when == kPassHit ? a.hit : p.when == kPassLaunch ? a.launch : p.when == kPassChosen && !a.chosen ? 0.0f : 1.0f;
    return v < 0 ? 0 : v > 1 ? 1 : v == v ? v : 0;
}
// its light now: a glow's times the player's share of it (a moment's - new, hit - tells something: as it is)
float LightOf(const CellPass& p, const ShipAsk& a)
{
    const bool glow = p.how == kPassAdd && p.shape == kPassSoft && (p.when == kPassAlways || p.when == kPassChosen);
    return p.light * When(p, a) * (glow ? std::max(0.0f, a.glow) : 1.0f);
}
float Reach(const CellPass& p, int px, float scale) { return p.px * scale + p.share * static_cast<float>(px); }
} // namespace

bool ReadLook(const std::string& text, const std::string& key, ShipLook& out, std::string& why, Drafts drafts)
{
    ShipLook k;
    if (!lf::Read(text, key, kLookRows, k, why, drafts))
        return false;
    if (k.passes.empty())
        return why = "the look " + k.key + " lays no pass: nothing would show", false;
    out = k;
    return true;
}

int CellMargin(const ShipLook& look, int px, float scale)
{
    float most = 1;
    for (const CellPass& p : look.passes)
        most = std::max(most, Reach(p, px, scale) * (p.shape == kPassRing || p.taps < 2 ? 1 : kSpread) + (p.shape == kPassSoft ? 2 : 0));
    for (const LineStyle& l : look.wire.kind)
        if (l.light > 0)
            most = std::max(most, std::max(l.thin, l.wide) * scale);
    return static_cast<int>(std::ceil(most)) + 1;
}
float Fine(const ShipLook& look, int side) { return std::max(1.0f, std::min(look.fine, look.fineMost / static_cast<float>(std::max(1, side)))); }

// ---- the cells
void ShipCells::Screen(float H)
{
    constexpr float kRoom = 850; // px at 1080 lines: a card of 400 and some forty marks of 90 with their margins
    scale_ = H / 1080, side_ = 256;
    while (static_cast<float>(side_) < kRoom * scale_ && side_ < 4096)
        side_ *= 2; // (a texture's side is a power of two: the old cards')
}
void ShipCells::Mark(const ShipCell& c, bool on)
{
    for (int y = c.y / kBlock; y < (c.y + c.room) / kBlock; ++y)
        for (int x = c.x / kBlock; x < (c.x + c.room) / kBlock; ++x)
            taken_[static_cast<size_t>(y) * static_cast<size_t>(blocks_) + static_cast<size_t>(x)] = on;
}
void ShipCells::Free(const ShipCell& c)
{
    if (c.room)
        Mark(c, false);
}
bool ShipCells::Place(ShipCell& c, int side)
{
    Free(c), c.room = 0, c.fresh = c.anew = true;
    const int n = (side + kBlock - 1) / kBlock;
    for (int y = 0; y + n <= blocks_; ++y)
        for (int x = 0; x + n <= blocks_; ++x)
        {
            int past = -1; // (the farthest block taken in the way)
            for (int j = 0; j < n && past < 0; ++j)
                for (int i = n - 1; i >= 0; --i)
                    if (taken_[static_cast<size_t>(y + j) * static_cast<size_t>(blocks_) + static_cast<size_t>(x + i)])
                    {
                        past = x + i;
                        break;
                    }
            if (past >= 0)
            {
                x = past;
                continue;
            }
            return c.x = x * kBlock, c.y = y * kBlock, c.room = n * kBlock, Mark(c, true), true;
        }
    return false;
}

bool ShipCells::Want(const ShipAsk& ask, double t, const ShipLook& look, ShipPic& out)
{
    out = ShipPic();
    if (side_ <= 0 || !ask.id || ask.px < 4 || ask.use < 0 || ask.use >= kCellUses)
        return false;
    if (blocks_ != side_ / kBlock) // (another texture: every place anew)
        blocks_ = side_ / kBlock, taken_.assign(static_cast<size_t>(blocks_) * static_cast<size_t>(blocks_), 0), cells_.clear();
    auto at = std::find_if(cells_.begin(), cells_.end(), [&](const ShipCell& c) { return c.ask.id == ask.id && c.ask.use == ask.use; });
    if (at == cells_.end())
    {
        cells_.emplace_back(), at = cells_.end() - 1;
        at->serial = ++serial_;
    }
    ShipCell& c = *at;
    const int was = c.ask.px;
    c.ask = ask, c.wanted = t;
    if (c.room && std::fabs(static_cast<float>(ask.px - was)) <= kOther * static_cast<float>(was))
        c.ask.px = was; // (drawn at the size it has, stretched by a few parts of a hundred)
    else
        c.anew = true;
    c.margin = CellMargin(look, c.ask.px, scale_);
    const int side = c.Side();
    if (side > c.room || side + 2 * kBlock < c.room / 2) // (no room in its place, or far too much)
        if (!Place(c, side + (ask.use == kCellMark && side + kBlock / 2 < side_ ? kBlock / 2 : 0)) && !Place(c, side))
            return cells_.erase(at), false;
    Answer(c, ask.px, out);
    return true;
}
void ShipCells::Answer(const ShipCell& c, int px, ShipPic& out) const
{
    const int side = c.Side();
    const float k = static_cast<float>(px) / static_cast<float>(std::max(1, c.ask.px)), per = 1 / static_cast<float>(std::max(1, side_));
    out.u0 = static_cast<float>(c.x) * per, out.v0 = static_cast<float>(c.y) * per;
    out.u1 = static_cast<float>(c.x + side) * per, out.v1 = static_cast<float>(c.y + side) * per;
    out.margin = static_cast<float>(c.margin) * k, out.none = !c.why.empty(), out.there = c.why.empty() && c.made >= 0;
}
bool ShipCells::Seen(const ShipAsk& ask, ShipPic& out) const
{
    out = ShipPic();
    const auto at = std::find_if(cells_.begin(), cells_.end(), [&](const ShipCell& c) { return c.ask.id == ask.id && c.ask.use == ask.use; });
    if (side_ <= 0 || at == cells_.end() || !at->room)
        return false;
    Answer(*at, ask.px, out);
    return true;
}

// ---- what a frame is handed
const ShipPic* ShipPics::Of(uint32_t id, int use, int px) const
{
    for (const One& o : all)
        if (o.id == id && o.use == use && std::fabs(static_cast<float>(px - o.px)) <= kOther * static_cast<float>(o.px))
            return &o.pic;
    return nullptr;
}
uint64_t ShipPics::Key(uint32_t id, int use) const
{
    for (const One& o : all)
        if (o.id == id && o.use == use)
        {
            Hash h;
            h.I(o.px).I(o.pic.there ? 1 : 0).I(o.pic.none ? 1 : 0).F(o.pic.u0).F(o.pic.v0).F(o.pic.u1).F(o.pic.v1).F(o.pic.margin);
            return h.h ? h.h : 1;
        }
    return 0;
}

namespace
{
// ship axes (right, up, back: the nose -z) as an eye of the sphere's kind sees them (h2_sphere.h Eye: x right, y down, z toward the
// eye, of the frame x right, y up, z ahead), as ShipAsk::turn's rows (the picture's right, up, toward the eye)
void TurnOf(const Eye& e, float (&turn)[9])
{
    const V3 axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, -1}};
    for (int c = 0; c < 3; ++c)
    {
        const V3 s = SeenBy(e, axes[c]);
        turn[c] = s.x, turn[3 + c] = -s.y, turn[6 + c] = s.z;
    }
}
} // namespace

void MarkTurn(const Eye& eye, const V3& nose, const V3& up, float (&turn)[9], float (&lamp)[9])
{
    // (its right in the own ship's frame, x right, y up, z ahead: up x nose, as the own ship's (1, 0, 0) is (0, 1, 0) x (0, 0, 1))
    const V3 right{up.y * nose.z - up.z * nose.y, up.z * nose.x - up.x * nose.z, up.x * nose.y - up.y * nose.x};
    const V3 axes[3] = {right, up, {-nose.x, -nose.y, -nose.z}};
    for (int c = 0; c < 3; ++c)
    {
        const V3 s = SeenBy(eye, axes[c]);
        turn[c] = s.x, turn[3 + c] = -s.y, turn[6 + c] = s.z;
    }
    TurnOf(eye, lamp);
}

bool SeatAsk(const ShipSeat& s, const Model& m, ShipAsk& a, const char*& why)
{
    a = ShipAsk();
    a.id = s.id, a.use = s.use, a.px = s.px;
    if (s.use == kCellMark)
    {
        // a threat on the sphere: as the sphere's eye sees it, and its moments, as the mark says them (h2_threatmark.cpp Seat); its
        // side's colour, as the card's (OW:1789): the contact list's attitude for it, else the threats' own word
        const auto b = std::find_if(m.threats.bodies.begin(), m.threats.bodies.end(), [&](const ThreatBody& x) { return x.id.Has() && x.id.v == s.id; });
        if (b == m.threats.bodies.end() || b->gone.Has())
            return why = "the model's threats hold it no more", false;
        int attitude = b->hostile.Has() && b->hostile.v ? kHostile : kNeutral;
        for (const Contact& c : m.contacts)
            if (c.id.Has() && c.id.v == s.id && c.attitude.Has())
                attitude = c.attitude.v;
        std::copy_n(s.turn, 9, a.turn), std::copy_n(s.lamp, 9, a.lamp);
        a.rgb = OwnFloor(StandingRgb(m.travel.colours, attitude));
        a.came = s.came, a.hit = s.hit, a.launch = s.launch;
        return why = nullptr, true;
    }
    if (s.use == kCellOwn)
    {
        // the own ship in a page's pane: from before it, at its right side and a little over it, standing still; in a friend's colour (OW 1726:
        // the wire's colour says whose side a ship is on). What it lost shows on the model itself, which the engine draws as it is
        TurnOf(Eye{40, 22, 0}, a.turn);
        a.eye = WireEyeAt(), a.tall = s.tall, a.rgb = OwnFloor(StandingRgb(m.travel.colours, kFriendly));
        return why = nullptr, true;
    }
    if (s.use != kCellCard)
        return why = "asked where no element shows ships", false;
    // the target, seen from the own ship with the own ship's up at the top, as the game's target view
    const Target& t = m.target;
    if (!t.id.Has() || t.id.v != s.id)
        return why = "the model's target is another now", false;
    if (!t.eyeYaw.Has() || !t.eyePitch.Has() || !t.eyeRoll.Has() || !std::isfinite(t.eyeYaw.v + t.eyePitch.v + t.eyeRoll.v))
        return why = "how the target is turned to the eye does not read (Target::eye*)", false;
    TurnOf(Eye{t.eyeYaw.v, t.eyePitch.v, t.eyeRoll.v}, a.turn);
    // (its light: the look's lamps in the own ship's axes, which on the card are the picture's own, as if the own ship faced it:
    // the light stands still on the card while the target turns under it)
    a.eye = WireEyeAt(), a.chosen = true;
    // the side's colour is the name's, the game's own for its standing (OwnFloor: as light as an outline needs, no paler), not the designer's three side colours the
    // approved stills wore: his pick, 12 Dec 2026 (docs\OWNER_WORDS.md:1789 "The name's colour")
    a.rgb = OwnFloor(StandingRgb(m.travel.colours, t.attitude.Has() ? t.attitude.v : kNeutral));
    a.parts = t.parts, a.mounts = t.mounts;
    return why = nullptr, true;
}

void ShipsAsked(const Frame& f, const Model& m, std::vector<ShipAsk>& out)
{
    out.clear();
    for (const ElementOut& e : f.els)
    {
        if (!e.shown || !e.ok)
            continue;
        for (const ShipSeat& s : e.seats)
        {
            ShipAsk a;
            const char* why = nullptr;
            if (SeatAsk(s, m, a, why))
            {
                a.fx = e.life ? e.life->fx : 1.0f; // (the life's, which read the setting: h2_life.h LifeNow::fx)
                a.glow = f.LookNow().glowK;
                out.push_back(std::move(a));
            }
        }
    }
}

bool ShipsNotShown(const Frame& f, const Model& m, const ShipPics& pics, const ShipCells& cells, ShipNotShown& out)
{
    out = ShipNotShown();
    for (const ElementOut& e : f.els)
    {
        if (!e.shown || !e.ok)
            continue;
        for (const ShipSeat& s : e.seats)
        {
            const ShipPic* p = pics.Of(s.id, s.use, s.px);
            if (p && p->there)
                continue;
            out.id = s.id, out.use = s.use;
            const auto c = std::find_if(cells.All().begin(), cells.All().end(), [&](const ShipCell& x) { return x.ask.id == s.id && x.ask.use == s.use; });
            const bool has = c != cells.All().end();
            ShipAsk a;
            const char* no = nullptr;
            if (!pics.why.empty())
                out.why = "the host drew no texture after the last frame: " + pics.why;
            else if (!SeatAsk(s, m, a, no))
                out.why = std::string("not asked: ") + no;
            else if (p && p->none)
                out.why = !has ? std::string("no place for it in the texture (ShipCells::Want)")
                               : "none can be made: " + (!c->why.empty() ? c->why : std::string("no reason kept"));
            else if (p) // (not made yet)
                out.why = has && c->waits ? std::string("not made yet: ") + c->waits : "not made yet: its turn has not come", out.waits = true;
            else if (!has)
                out.why = "new here: asked first in this frame", out.waits = true;
            else if (!c->room || cells.Side() <= 0)
                out.why = "no place for it in the texture";
            else // (it has a place: handed in at another size, made anew at this one)
                out.why = "asked at another size than the last frame's", out.waits = true;
            return true;
        }
    }
    return false;
}

void ShipCells::Pick(double t, const ShipLook& look, int w, int h, std::vector<Due>& out)
{
    out.clear();
    for (size_t i = cells_.size(); i-- > 0;)
        if (std::fabs(t - cells_[i].wanted) > kGone)
            Free(cells_[i]), cells_.erase(cells_.begin() + static_cast<ptrdiff_t>(i));
    const float dt = step_ >= 0 && t >= step_ ? static_cast<float>(std::min(t - step_, 0.25)) : 0;
    step_ = t;
    struct One
    {
        ShipCell* c;
        double late;
    };
    std::vector<One> first, then[kCellUses];
    for (ShipCell& c : cells_)
    {
        if (c.wanted != t) // (not asked for in this frame: its picture may wait)
            continue;
        if (!c.why.empty() && std::fabs(t - c.tried) < kAgain)
            continue;
        if (c.anew || c.made > t)
        {
            first.push_back({&c, 0});
            continue;
        }
        const float per = look.perSecond[c.ask.use];
        if (LooksSame(c.ask, c.of))
        {
            if (t - c.made >= 1 / look.calm)
                then[c.ask.use].push_back({&c, t - c.made});
        }
        else
            then[c.ask.use].push_back({&c, (t - c.made) * (per > 0 ? per : 1e6) + 1e3}); // (one that moves before one that stands)
    }
    for (int u = 0; u < kCellUses; ++u)
    {
        std::vector<One>& v = then[u];
        std::stable_sort(v.begin(), v.end(), [](const One& a, const One& b) { return a.late > b.late; });
        if (look.perSecond[u] > 0)
        {
            owed_[u] = std::min(owed_[u] + static_cast<float>(v.size()) * look.perSecond[u] * dt, static_cast<float>(v.size()));
            const size_t n = static_cast<size_t>(owed_[u] + 0.001f);
            owed_[u] -= static_cast<float>(n), v.resize(std::min(n, v.size()));
        }
        first.insert(first.end(), v.begin(), v.end());
    }
    // each into the smallest room left that holds it, what is left of that room in two: beside it, and under both
    struct Room
    {
        int x, y, w, h;
    };
    std::vector<Room> rooms = {{0, 0, w, h}};
    for (const One& o : first)
    {
        const float fine = std::min(Fine(look, o.c->Side()), static_cast<float>(std::min(w, h)) / static_cast<float>(o.c->Side())); // (no larger than fits alone)
        const int side = static_cast<int>(std::lround(static_cast<float>(o.c->Side()) * fine));
        size_t in = rooms.size();
        for (size_t i = 0; i < rooms.size(); ++i)
            if (rooms[i].w >= side && rooms[i].h >= side && (in == rooms.size() || rooms[i].w * rooms[i].h < rooms[in].w * rooms[in].h))
                in = i;
        if (in == rooms.size()) // (none in this frame: the next one's, and its turn is not spent)
        {
            if (!o.c->anew && look.perSecond[o.c->ask.use] > 0)
                owed_[o.c->ask.use] += 1;
            continue;
        }
        const Room r = rooms[in];
        const int past = side + kGutter;
        rooms[in] = {r.x + past, r.y, r.w - past, side}, rooms.push_back({r.x, r.y + past, r.w, r.h - past});
        out.push_back({o.c, r.x, r.y, side, fine});
    }
}
void ShipCells::Made(ShipCell& c, double t) { c.fresh = c.anew = false, c.made = t, c.of = c.ask, c.why.clear(), c.waits = nullptr; }
void ShipCells::Failed(ShipCell& c, double t, const std::string& why)
{
    c.why = why.empty() ? "no reason given" : why, c.tried = t, c.made = -1e9, c.fresh = true, c.waits = nullptr;
}
void ShipCells::ToClear(std::vector<Box>& out)
{
    out.clear();
    for (ShipCell& c : cells_)
        if (c.fresh)
            c.fresh = false, out.push_back({c.x, c.y, c.x + c.room, c.y + c.room});
}
void ShipCells::Lost()
{
    for (ShipCell& c : cells_)
        c.fresh = c.anew = true, c.made = -1e9;
}

// ---- a pass as triangles
bool PassOn(const CellPass& p, const ShipAsk& a) { return LightOf(p, a) > 0.002f; }
void PassQuads(const CellPass& p, const ShipCells::Due& d, float scale, float surfW, float surfH, std::vector<PassVtx>& out)
{
    const ShipAsk& a = d.cell->ask;
    const float light = LightOf(p, a), side = static_cast<float>(d.cell->Side()), reach = Reach(p, a.px, scale);
    const int n = reach > 0 ? std::max(1, p.taps) : 1;
    const bool ring = p.shape == kPassRing;
    const uint32_t rgb = p.rgb == kSideRgb ? a.rgb : p.rgb;
    float weight[kMostTaps], at[kMostTaps][2], all = 0;
    for (int i = 0; i < n; ++i)
    {
        // (a blur: evenly over a disc by the golden angle, each copy as heavy as a bell curve says; a ring: evenly round it)
        const float r = n == 1 ? 0 : ring ? 1 : kSpread * std::sqrt((static_cast<float>(i) + 0.5f) / static_cast<float>(n));
        const float turn = ring ? 6.2831853f * static_cast<float>(i) / static_cast<float>(n) : 2.3999632f * static_cast<float>(i);
        at[i][0] = std::cos(turn) * r * reach, at[i][1] = std::sin(turn) * r * reach;
        all += weight[i] = std::exp(-r * r / 2);
    }
    for (int i = 0; i < n; ++i)
    {
        // what its copies lay over one another comes to `light` where all of them are whole; a ring's each lies as the whole would
        const float share = ring ? 1 : weight[i] / all;
        float left = p.how == kPassOver ? (light >= 1 || ring ? light : 1 - std::pow(1 - light, share)) : light * share;
        if (p.how != kPassOver && ring)
            left *= 2 / static_cast<float>(n);
        const float ox = at[i][0], oy = at[i][1]; // (px of the picture as shown)
        const float x0 = std::max(0.0f, -ox), y0 = std::max(0.0f, -oy), x1 = std::min(side, side - ox), y1 = std::min(side, side - oy);
        if (x1 <= x0 || y1 <= y0)
            continue;
        bool cover = p.how != kPassAdd;
        for (; left > 0.002f; left -= 1, cover = false) // (more than the whole: the rest added)
        {
            const float k = std::min(1.0f, left);
            auto byte = [&](float v) { return static_cast<uint32_t>(std::max(0.0f, std::min(1.0f, v)) * 255 + 0.5f); };
            auto part = [&](int shift) { return static_cast<float>(rgb >> shift & 0xFF) / 255 * k; };
            const uint32_t col = (cover ? byte(k) : 0u) << 24 | byte(part(16)) << 16 | byte(part(8)) << 8 | byte(part(0));
            const float px = static_cast<float>(d.cell->x), py = static_cast<float>(d.cell->y), sx = static_cast<float>(d.x), sy = static_cast<float>(d.y);
            auto corner = [&](float x, float y) {
                const float f = static_cast<float>(d.side) / side;
                return PassVtx{px + x - 0.5f, py + y - 0.5f, 0, 1, col, (sx + (x + ox) * f) / surfW, (sy + (y + oy) * f) / surfH, (sx + x * f) / surfW, (sy + y * f) / surfH};
            };
            const PassVtx c[4] = {corner(x0, y0), corner(x1, y0), corner(x0, y1), corner(x1, y1)};
            for (const int q : {0, 1, 2, 2, 1, 3})
                out.push_back(c[q]);
        }
    }
}
} // namespace h2
