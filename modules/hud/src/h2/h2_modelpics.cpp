// The threats' models as pictures (h2_modelpics.h).
#include "h2_modelpics.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace h2
{
namespace
{
// ---- the views: rings round the model by the eye's pitch, the yaws even from straight ahead, so the nose, the tail, the top and the
// bottom are views themselves. The farthest direction stands 16 degrees from its view, the mean 8
struct Ring
{
    float pitch;
    int views; // (even, so the ring is the same left and right)
};
constexpr Ring kRings[] = {{0, 18}, {22, 16}, {-22, 16}, {44, 14}, {-44, 14}, {67, 6}, {-67, 6}, {90, 1}, {-90, 1}};
constexpr int Count(bool stored)
{
    int n = 0;
    for (const Ring& r : kRings)
        n += stored ? r.views / 2 + 1 : r.views;
    return n;
}
static_assert(Count(false) == kModelViews && Count(true) == kModelStored, "the rings give another number of views");
Eye Mirrored(Eye e) { return e.yaw = -e.yaw, e; }
// the stored views: yaws 0 .. 180 (the eye on the model's right, or in its middle plane)
struct Side
{
    Eye eye;
    V3 dir;              // where the eye is, in the model's frame
    bool middle = false; // in the middle plane: its own mirror
    int left = 0;        // its mirror's cell in a picture that is not mirrored
};
struct Sides
{
    Side at[kModelStored];
    Eye cell[kModelViews]; // where the eye is for a picture's cell: the stored views', then the left side's
    Sides()
    {
        int n = 0, left = kModelStored;
        for (const Ring& r : kRings)
            for (int k = 0; k <= r.views / 2; ++k)
            {
                Side& s = at[n++];
                s.eye.yaw = 360.0f * k / r.views, s.eye.pitch = r.pitch, s.eye.roll = 0;
                s.dir = ShipDir(s.eye.yaw, s.eye.pitch);
                s.middle = r.views == 1 || k == 0 || 2 * k == r.views;
                s.left = s.middle ? n - 1 : left++;
                cell[s.left] = Mirrored(s.eye), cell[n - 1] = s.eye;
            }
    }
};
const Sides& AllSides()
{
    static const Sides s;
    return s;
}

constexpr float kRestH = 0.042f; // a mark's size at rest, x H (S1's decision: design_r4)
constexpr float kUneven = 0.05f;  // a model this unlike its mirror is baked from both sides
constexpr int kPairs = 3, kPairPx = 32; // (the sides compared, and at most so large)
constexpr float kHoldDeg = 4, kDeg = 57.29578f;
constexpr int kLight = 16, kTrail[] = {24, 16}; // (the engines' textures: a light's side, a trail's length and width)
constexpr int kLightBox[4] = {0, 0, kLight, kLight}, kTrailBox[4] = {kLight + 1, 0, kLight + 1 + kTrail[0], kTrail[1]};
static_assert(kTrail[1] == kLight && kLight < ModelSheet::kEngineRows);

uint16_t Texel(uint32_t argb) { return static_cast<uint16_t>(argb >> 24 << 8 | (argb & 0xFF)); }
struct Engines // the sheet's first band
{
    int w = kTrailBox[2];
    std::vector<uint16_t> texels = std::vector<uint16_t>(static_cast<size_t>(w) * kLight, 0);
    Engines()
    {
        std::vector<uint32_t> light, trail;
        BakeLight(kLight, light), BakeTrail(kTrail[0], kTrail[1], trail);
        for (int y = 0; y < kLight; ++y)
        {
            for (int x = 0; x < kLight; ++x)
                texels[static_cast<size_t>(y) * w + x] = Texel(light[static_cast<size_t>(y) * kLight + x]);
            for (int x = 0; x < kTrail[0]; ++x)
                texels[static_cast<size_t>(y) * w + kTrailBox[0] + x] = Texel(trail[static_cast<size_t>(y) * kTrail[0] + x]);
        }
    }
};

// ---- the engines (the look: `flbench models`' sheet, 10 Dec 2026); px: the screen's
constexpr uint32_t kEngineRgb = 0xFFE9A8;
constexpr float kTrailLong = 0.55f;                    // a trail's length across the line of sight, of the mark's size
constexpr float kTrailLeast = 3, kTrailMost = 0.22f;   // its width, the engine's own: at least (px), at most (of the size)
constexpr float kTrailEdge = 1.5f, kTrailEdgeA = 1;    // the dark edge along it (px), its strength (a bright nebula behind it)
constexpr float kLightLeast = 5, kLightMost = 0.45f;   // a light's width seen from behind, kLightWide x the engine's: as above
constexpr float kLightWide = 2.2f;                     // (a soft light reads as half its width)

// the cell a face is drawn with: the left side's own where there is one, else the right side's mirrored (flip -1)
struct Shown
{
    int cell;
    float flip;
    Shown(const ModelPic& pic, const ModelFace& f) : cell(f.flip && !pic.mirrored ? AllSides().at[f.view].left : f.view), flip(f.flip && pic.mirrored ? -1.0f : 1.0f) {}
};

float Share(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
void Quad(std::vector<V>& to, int sheetH, const int box[4], P c, P ax, P ay, uint32_t argb, bool flip = false)
{
    float u0 = static_cast<float>(box[0]) / ModelSheet::kW, u1 = static_cast<float>(box[2]) / ModelSheet::kW;
    const float v0 = static_cast<float>(box[1]) / sheetH, v1 = static_cast<float>(box[3]) / sheetH;
    if (flip)
        std::swap(u0, u1);
    auto v = [&](float i, float j, float u, float w) { return V{c.x + ax.x * i + ay.x * j, c.y + ax.y * i + ay.y * j, 0, 1, argb, u, w}; };
    const V a = v(-1, -1, u0, v0), b = v(1, -1, u1, v0), d = v(1, 1, u1, v1), e = v(-1, 1, u0, v1);
    for (const V& x : {a, b, d, a, d, e})
        to.push_back(x);
}

// the views' places in the picture: shelves across the sheet, the highest cells first
void Pack(ModelPic& pic)
{
    std::vector<ModelView*> by;
    for (ModelView& v : pic.views)
        by.push_back(&v);
    std::stable_sort(by.begin(), by.end(), [](const ModelView* a, const ModelView* b) { return a->h > b->h; });
    int x = 0, y = 0, high = 0;
    pic.w = 0;
    for (ModelView* v : by)
    {
        if (x + v->w > ModelSheet::kW)
            x = 0, y += high, high = 0;
        v->x = x, v->y = y, x += v->w, high = std::max(high, v->h), pic.w = std::max(pic.w, x);
    }
    pic.h = y + high;
}

// one of the kPairs sides against its mirror: how much of what they show differs, and how much they show; false: too much work
bool Compare(const CellModel& cm, int pair, float px, double& unlike, double& all)
{
    constexpr Eye kSides[kPairs] = {{40, 0, 0}, {67.5f, 22, 0}, {129, -44, 0}};
    const Eye e = kSides[pair], back = Mirrored(e);
    Cell a, b;
    if (!CellOf(cm, e, px, a) || !CellOf(cm, back, px, b))
        return true;
    a.w = b.w = std::max(a.w, b.w), a.h = b.h = std::max(a.h, b.h); // (middle on middle)
    if (!BakeCell(cm, e, a) || !BakeCell(cm, back, b))
        return false;
    for (int y = 0; y < a.h; ++y)
        for (int x = 0; x < a.w; ++x)
        {
            const uint32_t p = a.argb[static_cast<size_t>(y) * a.w + x], q = b.argb[static_cast<size_t>(y) * a.w + a.w - 1 - x];
            const double pa = p >> 24, qa = q >> 24, pl = pa * (p & 0xFF) / 255, ql = qa * (q & 0xFF) / 255;
            unlike += std::abs(pa - qa) + std::abs(pl - ql), all += pa + qa + pl + ql;
        }
    return true;
}
constexpr int TopOf(int place, int rows) { return ModelSheet::kEngineRows + place * rows; } // (a place's first row in the sheet)
float Uneven(double unlike, double all) { return all > 0 ? static_cast<float>(unlike / all) : 0; }
} // namespace

float ModelUneven(const CellModel& cm, float px)
{
    double unlike = 0, all = 0;
    for (int i = 0; i < kPairs; ++i)
        (void)Compare(cm, i, px, unlike, all);
    return Uneven(unlike, all);
}

ModelBake::ModelBake(std::shared_ptr<const shipshape::Model> m, const ModelAsk& ask, int rows) : model_(std::move(m)), cm_(CellModelOf(*model_, ask.ship))
{
    pic.ask = ask, pic.rows = rows;
    if (!model_->ok())
        pic.why = std::string(shipshape::WhyName(model_->why)) + " " + model_->detail;
    else if (model_->tris.size() < 3 || ask.px < 1 || rows < 1)
        pic.why = model_->file + (model_->tris.size() < 3 ? ": no triangle" : ": no size asked");
}
bool ModelBake::Step()
{
    size_t at = step_;
    if (!pic.why.empty())
        return false;
    if (at < kPairs)
    {
        if (!Compare(cm_, static_cast<int>(at), static_cast<float>(std::min(pic.ask.px, kPairPx)), unlike_, all_))
            TooHeavy();
        else if (at + 1 == kPairs)
        {
            pic.mirrored = Uneven(unlike_, all_) < kUneven;
            pic.views.assign(static_cast<size_t>(pic.mirrored ? kModelStored : kModelViews), {}), cells_.resize(pic.views.size());
        }
    }
    else if (at -= kPairs; at < cells_.size())
    {
        if (!CellOf(cm_, AllSides().cell[at], static_cast<float>(pic.ask.px), cells_[at]))
            pic.why = model_->file + ": no size";
    }
    else if (at -= cells_.size(); !at)
        Places();
    else if (at <= cells_.size())
        Draw(at - 1);
    else
        return false;
    ++step_;
    return pic.why.empty();
}
void ModelBake::TooHeavy()
{
    char b[80];
    snprintf(b, sizeof b, ": too heavy to draw small (%zu triangles)", model_->tris.size() / 3);
    pic.why = model_->file + b, pic.texels.clear();
}
// every view's place, before any is drawn: at the size asked, or the largest its rows hold (PaintModel stretches it)
void ModelBake::Places()
{
    for (pic.px = pic.ask.px; pic.px >= 8; --pic.px)
    {
        const float k = static_cast<float>(pic.px) / pic.ask.px;
        for (size_t i = 0; i < cells_.size(); ++i)
            pic.views[i].w = CellSide(cells_[i].size.x * k), pic.views[i].h = CellSide(cells_[i].size.y * k);
        Pack(pic);
        if (pic.h <= pic.rows)
            return pic.texels.assign(static_cast<size_t>(pic.w) * pic.h, 0);
    }
    pic.why = model_->file + ": no room in its place";
}
void ModelBake::Draw(size_t view)
{
    ModelView& v = pic.views[view];
    const Eye& e = AllSides().cell[view];
    const V3 r = SeenBy(e, {1, 0, 0}), u = SeenBy(e, {0, 1, 0}), a = SeenBy(e, {0, 0, 1});
    v.right = {r.x, r.y}, v.up = {u.x, u.y}, v.ahead = {a.x, a.y}, v.toward = a.z;
    Cell& c = cells_[view];
    if (pic.px != pic.ask.px)
        (void)CellOf(cm_, e, static_cast<float>(pic.px), c); // (it has a size: it had one at the size asked)
    c.w = v.w, c.h = v.h;
    if (!BakeCell(cm_, e, c))
        return TooHeavy();
    for (int y = 0; y < v.h; ++y)
        for (int x = 0; x < v.w; ++x)
            pic.texels[static_cast<size_t>(v.y + y) * pic.w + v.x + x] = Texel(c.argb[static_cast<size_t>(y) * v.w + x]);
    std::vector<CellLight> lights;
    LightsOf(cm_, e, c, lights);
    v.light0 = static_cast<int>(pic.lights.size()), v.lights = static_cast<int>(lights.size());
    pic.lights.insert(pic.lights.end(), lights.begin(), lights.end());
    c.argb = {};
}
void BakeModelPic(const shipshape::Model& m, const ModelAsk& ask, int rows, ModelPic& out)
{
    ModelBake b(std::make_shared<const shipshape::Model>(m), ask, rows);
    while (b.Step())
        ;
    out = std::move(b.pic);
}

ModelFace FaceOf(const ModelPic& pic, const Eye& e, const V3& nose, const V3& up, int held)
{
    ModelFace f;
    if (!pic.ok())
        return f;
    const V3 right{up.y * nose.z - up.z * nose.y, up.z * nose.x - up.x * nose.z, up.x * nose.y - up.y * nose.x};
    const V3 r = SeenBy(e, right), u = SeenBy(e, up), a = SeenBy(e, nose); // (z: toward the eye, so the three z are the eye's way in its frame)
    const Sides& all = AllSides();
    auto near = [&](int view, bool flip) { const V3& d = all.at[view].dir; return (flip ? -d.x : d.x) * r.z + d.y * u.z + d.z * a.z; };
    const bool left = r.z < 0;
    float best = -2;
    for (int i = 0; i < kModelStored; ++i)
        if (const float c = near(i, left && !all.at[i].middle); c > best)
            best = c, f.view = i, f.flip = left && !all.at[i].middle;
    if (held >= 0 && held / 2 < kModelStored && !(held % 2 && all.at[held / 2].middle))
        if (const float c = near(held / 2, held % 2 != 0); std::acos(Share(c)) - std::acos(Share(best)) < kHoldDeg / kDeg)
            f.view = held / 2, f.flip = held % 2 != 0;
    // the turn that lays the view's axes nearest to the threat's own (a mirrored cell: the axes of the mirrored model)
    const Shown shown(pic, f);
    const ModelView& v = pic.views[static_cast<size_t>(shown.cell)];
    const float m = shown.flip;
    const P from[3] = {{v.right.x, v.right.y * m}, {v.up.x * m, v.up.y}, {v.ahead.x * m, v.ahead.y}}, to[3] = {{r.x, r.y}, {u.x, u.y}, {a.x, a.y}};
    float dot = 0, cross = 0;
    for (int i = 0; i < 3; ++i)
        dot += from[i].x * to[i].x + from[i].y * to[i].y, cross += from[i].x * to[i].y - from[i].y * to[i].x;
    if (const float l = std::hypot(dot, cross); l > 1e-6f)
        f.co = dot / l, f.si = cross / l;
    return f;
}

ModelSheet::ModelSheet()
{
    static const Engines e;
    band[0] = {0, kEngineRows, e.texels.data(), e.w, kLight, 1};
}

void PaintModel(const ModelAt& m, const ModelFace& f, uint32_t rgb, float a, Lists& o)
{
    std::vector<V>& into = o.v[kLModel];
    const ModelPic& pic = *m.pic;
    const Shown shown(pic, f);
    const ModelView& v = pic.views[static_cast<size_t>(shown.cell)];
    const float flip = shown.flip, px = static_cast<float>(pic.ask.px), k = px / pic.px;
    const P back{-v.ahead.x * flip, -v.ahead.y};
    const float across = std::hypot(back.x, back.y);
    // (a trail is gone before it would stand up behind a nose that faces the eye; a light is whole in the two views either side of
    // broadside, 10 degrees from it, and gone by the third, 50)
    const float trail = a * Share((0.90f - v.toward) / 0.15f), light = a * Share((0.64f - v.toward) / 0.45f);
    auto each = [&](auto draw) {
        for (int i = v.light0; i < v.light0 + v.lights; ++i)
        {
            const CellLight& l = pic.lights[static_cast<size_t>(i)];
            draw(P{l.at.x * flip * k, l.at.y * k}, std::max(kTrailLeast, std::min(kTrailMost * px, l.size * k)));
        }
    };
    if (trail > 0 && across > 0.02f)
        for (const bool edge : {true, false}) // (every edge under every trail)
            each([&](P at, float w) {
                const P d{back.x / across, back.y / across};
                const float half = kTrailLong * px * across / 2 + (edge ? kTrailEdge / 2 : 0), wide = (w / 2 + (edge ? kTrailEdge : 0)) / 0.78f; // (BakeTrail: half its light at 0.78 of its half height)
                Quad(into, m.sheetH, kTrailBox, {at.x + d.x * half, at.y + d.y * half}, {d.x * half, d.y * half}, {-d.y * wide, d.x * wide},
                     edge ? Argb(0, trail * kTrailEdgeA) : Argb(kEngineRgb, trail));
            });
    const int box[4] = {v.x, m.y + v.y, v.x + v.w, m.y + v.y + v.h};
    Quad(into, m.sheetH, box, {0, 0}, {v.w * k / 2, 0}, {0, v.h * k / 2}, Argb(rgb, a), flip < 0);
    if (light > 0)
        each([&](P at, float w) {
            const float behind = std::max(kLightLeast, std::min(kLightMost * px, kLightWide * w)), side = std::max(kLightLeast, 1.5f * w);
            const float r = (side + (behind - side) * Share(-v.toward)) / 2;
            Quad(into, m.sheetH, kLightBox, at, {r, 0}, {0, r}, Argb(kEngineRgb, light));
        });
}

constexpr int kKites = 4; // (a kite's shapes from the square to its longest)
ModelFace StandInFace(const Eye& e, const V3& nose, bool ship)
{
    ModelFace f;
    const V3 n = SeenBy(e, nose);
    const float across = std::hypot(n.x, n.y);
    if (f.view = ship ? static_cast<int>(Share(across) * kKites + 0.5f) : 0; f.view > 0)
        f.co = n.x / across, f.si = n.y / across;
    return f;
}
void PaintStandIn(Painter& q, const ModelFace& f, bool ship, float px, Lists& o)
{
    const float h = px / 2, t = static_cast<float>(f.view) / kKites, w = 0.62f * h, x = -0.35f * h * t, l = w + (h - w) * t;
    std::vector<P> pts;
    if (ship)
        pts = {{l, 0}, {x, w}, {-l, 0}, {x, -w}};
    else
        for (int i = 0; i < 6; ++i)
            pts.push_back({h * std::cos(i * 60 / kDeg), h * std::sin(i * 60 / kDeg)});
    pts.push_back(pts[0]), pts.push_back(pts[1]); // (closed, its first corner mitred)
    q.SoftLine(pts, 0, 4.5f, kColDark, 0, 0.75f, o.v[kLInk]);
    q.SoftLine(pts, 0, 1.5f, kFamFrame, 0, 1, o.v[kLInk]);
}

// ---- the store
bool ModelPics::Want(const ModelAsk& ask, double t, ModelAt& out)
{
    if (!refused_.empty() || std::any_of(none_.begin(), none_.end(), [&](const auto& n) { return n.first == ask; }))
        return false;
    Place* to = nullptr;
    for (Place& p : places_)
        if (p.used && p.ask == ask)
            to = &p;
    if (!to)
    {
        for (Place& p : places_) // (a free one, else the one longest not wanted)
            if (!to || (to->used && (!p.used || p.last < to->last)))
                to = &p;
        if (to->used && t - to->last < 1 && t >= to->last) // (all wanted now)
            return ++crowded_, false;
        *to = Place();
        to->used = asked_ = true, to->ask = ask;
    }
    to->last = t;
    if (!to->stamp)
        return false;
    out.pic = &to->pic, out.y = TopOf(static_cast<int>(to - places_), rows_), out.sheetH = TopOf(kKept, rows_), out.stamp = to->stamp;
    return true;
}
void ModelPics::Device(int most, const char* refused) { most_ = most, refused_ = refused; }
bool ModelPics::Next(ModelAsk& out)
{
    if (rows_ > 0 && refused_.empty())
        for (Place& p : places_)
            if (p.used && !p.handed)
                return p.handed = true, out = p.ask, true;
    return false;
}
bool ModelPics::Waits(const ModelAsk& ask, int rows) const
{
    return rows == rows_ && std::any_of(places_, places_ + kKept, [&](const Place& p) { return p.used && p.ask == ask; });
}
void ModelPics::Put(ModelPic&& pic)
{
    for (Place& p : places_)
        if (p.used && p.ask == pic.ask)
        {
            if (pic.rows && pic.rows != rows_) // (baked for another screen's places: baked again)
                p.handed = false;
            else if (pic.ok())
                p.pic = std::move(pic), p.stamp = 0, p.handed = true;
            else
                none_.push_back({pic.ask, pic.why}), p = Place();
            return;
        }
    // (its place went to another since: dropped; asked for again, it is baked again)
}
int ModelPics::RowsAt(float H, int most)
{
    // the rows any model needs at its mark's size at rest: both sides baked, its box filled from all round; under it only where the
    // device's highest texture or kMost holds no kKept of them (then what does not fit is baked smaller: ModelBake::Places)
    const int side = CellSide(std::ceil(kRestH * H)), across = std::max(1, ModelSheet::kW / side);
    return std::max(0, std::min((kModelViews + across - 1) / across * side, (std::min(most, ModelSheet::kMost) - ModelSheet::kEngineRows) / kKept));
}
void ModelPics::Step(float H)
{
    if (const int rows = RowsAt(H, most_); rows != rows_) // (another screen: every mark another size)
    {
        for (Place& p : places_)
            p = Place();
        none_.clear(), rows_ = rows;
    }
    for (Place& p : places_)
        if (p.pic.ok() && !p.stamp)
        {
            p.stamp = ++stamp_, ++writes_;
            break;
        }
}
ModelSheet ModelPics::Sheet() const
{
    ModelSheet s;
    if (!asked_ || !rows_ || !refused_.empty())
        return s;
    s.h = TopOf(kKept, rows_);
    for (int i = 0; i < kKept; ++i)
        s.band[1 + i] = {TopOf(i, rows_), rows_, places_[i].pic.texels.data(), places_[i].pic.w, places_[i].pic.h, places_[i].stamp};
    return s;
}
void ModelPics::Clear()
{
    const uint32_t stamp = stamp_; // (a stamp names one picture for good: a texture may outlive what it was written from)
    *this = ModelPics(), stamp_ = stamp;
}
std::string ModelPics::Text() const
{
    if (!refused_.empty())
        return "models: none drawn: " + refused_;
    char b[300];
    size_t bytes = 0;
    int there = 0;
    for (const Place& p : places_)
        bytes += p.pic.Bytes(), there += p.stamp != 0;
    const int h = Sheet().h;
    snprintf(b, sizeof b, "models: %d of %d places hold a picture, %d rows a place%s, a texture of %d x %d (%.1f MB), %zu KB kept, %u written, %u asks with every place in use",
             there, kKept, rows_, rows_ ? "" : " (no device asked yet, or its textures are too narrow)", h ? ModelSheet::kW : 0, h,
             ModelSheet::kW * 2.0 * h / (1 << 20), bytes / 1024, writes_, crowded_);
    std::string s = b;
    for (const Place& p : places_)
        if (p.used)
        {
            snprintf(b, sizeof b, "; %08X %s %d px %s", p.ask.arch, p.ask.ship ? "ship" : "solar", p.ask.px, p.pic.ok() ? "" : p.handed ? "baking" : "asked");
            s += b;
            if (p.pic.ok())
                snprintf(b, sizeof b, "%zu cells at %d px, %d rows, in %.0f ms, its longest job %.0f ms", p.pic.views.size(), p.pic.px, p.pic.h, p.pic.ms, p.pic.job), s += b;
        }
    for (const auto& n : none_)
        snprintf(b, sizeof b, "; none for %08X: ", n.first.arch), s += b + n.second;
    return s;
}
} // namespace h2
