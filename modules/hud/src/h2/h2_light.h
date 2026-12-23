// HUD 2's LIGHT MAP: the one mechanism for light and colour that move on the new flight HUD (the maintainer's approved
// motion, OW 1674-1681). What glows is painted once, white, and its colour and light are a small SHEET of texels written from
// the clock: nothing is made or sent again for them but those texels, and no draw is added at rest. A light that moves is a
// sheet's function of (u, v), whatever its shape; a colour that moves is never anything else.
// Beside it stands ONE FACTOR for a whole part, of no colour and no shape: Draw::light (a stand-in's life, the warnings' beat)
// and Slot::light (a live word's). It dims what the map does not reach, the dark plates and the words of the layers that do
// not add, with the light beside them; a new light that moves wants a sheet, not a factor.
//
// TO USE IT
//   1. a sheet: LightMap::Open(id, cols, rows, kinds, place) each frame. `place` lays it on the screen: a box (a panel), or an
//      arc (u along it by the angle, v across it by the radius: the arch's rim), or along a way the part draws itself (u said
//      by each vertex: the navigation line). An element's own sheet is its place among the elements (Row::sheet); kLightArc + n
//      is free for parts of their own (kLightNav: the navigation line's).
//   2. its light: LightMap::Write(id, f, key), f(kind, u, v) -> Light (u, v: 0..1 over the place), `key` a hash of all that f
//      reads (h2_elements.h Hash): the key of its last writing, and f is not asked. A Light is colour x light per channel, 1
//      the full channel, and may pass 1 (up to kMost).
//   3. what wears it: painted in the adding layers the map lights (LightLayer) inside Painter::LitAs(sheet, kind), in the frame
//      family: those vertices are painted white and take the sheet's colour where they stand. A list written by hand:
//      Lists::Wear(layer, from, sheet, kind) after its vertices, painted white. Everything else in a list whose `sheet` is set
//      keeps its own colour and takes the kind `kLightOwn` (a plain light: the white cores and the cells swell with the rest).
// LIGHT OVER 1 is laid in further coats: the same vertices drawn again over themselves (the layers add), each coat at most 1
//   more, only in the layers and for the elements that wear a kind that hot this frame (Coats). Up to kOneCoat one coat carries it: there a part
//   already at full strength stays at full (as the approved clips clamp at white) and everything fainter is exact.
//   The further coats' textures are made, and sent, at the first light that needs them.
// AT REST: nothing is worked out and nothing sent. A frame that changes texels sends one box a coat, round them all (Bytes).
// REDUCED MOTION and the fades are the writer's (h2_life.h): a light of 0 is drawn nowhere.
// Glitching (a later unit) has its place in the writer: a sheet's rows or columns shifted by its f; the geometry never moves.
//
// The texel: the colour over its largest channel, the light (half of it) in the alpha; the device multiplies both in by one
// texture stage (core\game\render_blocks.h Light: colour MODULATE, alpha MODULATE2X), the bench's rasteriser the same.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace h2
{
struct Lists;
struct V;

struct Light
{
    float r = 0, g = 0, b = 0;
};
inline Light operator*(const Light& a, float k) { return {a.r * k, a.g * k, a.b * k}; }
inline Light operator+(const Light& a, const Light& b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
inline Light Blend(const Light& a, const Light& b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Light LightOfRgb(uint32_t rgb) { return {((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f}; }

// what a vertex takes from its sheet
enum LightKind : int
{
    kLightOwn = 0, // its own colour x this light (grey)
    kLightGlass,   // the panels' bodies: their scan rows
    kLightLine,    // the outlines, their glows, the emitter's light, every line in the frame's colour
    kLightKinds
};
constexpr uint32_t LightBit(int kind) { return 1u << kind; }
constexpr uint32_t kLightAll = (1u << kLightKinds) - 1;
constexpr int kLightArc = 100;    // the sheets past the elements': the arch's parts (its rim, its wheel)
constexpr int kLightNav = kLightArc + 2; // ... the navigation line's (h2_navline.cpp)
constexpr int kLightFringe = 200; // ... and each element's fringe, + the element's own (h2_life.h WriteFringe)
constexpr int kLightRows = 300;   // ... and the contact list's rows, + the row (h2_panels_list.cpp PaintList: a row's flash)

// Where a sheet lies on the screen (px)
struct LightPlace
{
    bool arc = false;
    bool along = false; // it lies along a way of its own (the navigation line): u is what each vertex says of itself (V::z), v 0
    float x0 = 0, y0 = 0, x1 = 1, y1 = 1;                         // a box: u across it, v down it
    float cx = 0, cy = 0, a0 = 0, a1 = 1, r0 = 0, r1 = 1;         // an arc round (cx, cy): u from the angle a0 to a1 (radians from
                                                                  // straight up, clockwise), v from the radius r0 to r1
    static LightPlace Box(float x0, float y0, float x1, float y1)
    {
        LightPlace p;
        p.x0 = x0, p.y0 = y0, p.x1 = x1, p.y1 = y1;
        return p;
    }
    static LightPlace Arc(float cx, float cy, float a0, float a1, float r0, float r1)
    {
        LightPlace p;
        p.arc = true, p.cx = cx, p.cy = cy, p.a0 = a0, p.a1 = a1, p.r0 = r0, p.r1 = r1;
        return p;
    }
    static LightPlace Along()
    {
        LightPlace p;
        p.along = true;
        return p;
    }
    void Of(const V& at, float& u, float& v) const;      // a vertex's place on it, 0..1 (held at its edges)
    void Of(float x, float y, float& u, float& v) const; // a screen point's (a box, an arc)
    void At(float u, float v, float& x, float& y) const; // and back
};

// a run of a layer's vertices wearing a sheet's kind (Lists::lit)
struct LitSpan
{
    int layer = 0;
    size_t first = 0, count = 0;
    int sheet = -1, kind = kLightOwn;
};

class LightMap
{
  public:
    static constexpr int kW = 512, kH = 256;    // the one texture, a coat
    static constexpr int kCoats = 3;
    static constexpr float kMost = kCoats;      // the most light (a channel)
    static constexpr float kOneCoat = 1.6f;     // up to here one coat; from here the second takes over, past 2 the third
    // the sheet `id`'s place this frame; its grid (cols x rows texels a kind, `kinds` LightBit's) is made at its first Open and
    // kept for good (its texels never move). False: no room, or another grid asked
    bool Open(int id, int cols, int rows, uint32_t kinds, const LightPlace& at);
    // its light: f(kind, u, v) for each texel of its kinds; the `key` of its last writing again: it stands (0: always written)
    template <class F> void Write(int id, F f, uint64_t key = 0)
    {
        Sheet* s = Find(id);
        if (!s)
            return;
        const int cols = s->cols, rows = s->rows;
        const uint32_t kinds = s->kinds;
        WriteRows(id, [&](int y, float* (&p)[kLightKinds][3]) {
            for (int k = 0; k < kLightKinds; ++k)
                for (int x = 0; x < cols && (kinds & LightBit(k)); ++x)
                {
                    const Light l = f(k, cols > 1 ? static_cast<float>(x) / (cols - 1) : 0.0f, rows > 1 ? static_cast<float>(y) / (rows - 1) : 0.0f);
                    p[k][0][x] = l.r, p[k][1][x] = l.g, p[k][2][x] = l.b;
                }
        }, key);
    }
    // the same a row at a time, for a light worked out four texels together (h2_life.cpp): g(row, p) fills p[kind][red, green,
    // blue][column] of every kind (a kind not the sheet's: written nowhere), each row long enough for the columns rounded up to 4
    template <class G> void WriteRows(int id, G g, uint64_t key = 0)
    {
        Sheet* s = Find(id);
        if (!s || (key && s->key == key))
            return;
        s->key = key;
        const size_t stride = static_cast<size_t>(s->cols + 3) & ~size_t{3}, plane = stride * s->rows;
        if (paint_.size() < plane * 3 * kLightKinds)
            paint_.resize(plane * 3 * kLightKinds);
        for (int y = 0; y < s->rows; ++y)
        {
            float* p[kLightKinds][3];
            for (int k = 0; k < kLightKinds; ++k)
                for (int c = 0; c < 3; ++c)
                    p[k][c] = paint_.data() + (static_cast<size_t>(k) * 3 + c) * plane + y * stride;
            g(y, p);
        }
        for (int k = 0; k < kLightKinds; ++k)
            if (s->kinds & LightBit(k))
                Put(*s, k, paint_.data() + static_cast<size_t>(k) * 3 * plane, stride);
    }
    // the coats a kind of its light needs now (1 .. kCoats; a sheet not open, or without it: 1)
    int Coats(int id, int kind) const;
    // where the vertices [from, from + n) of a list's layer read the map: 2 coordinates each (none worn: the constant 1)
    void Uv(const Lists& l, int layer, size_t from, size_t n, float* uv) const;
    // the texture a coat, 0xAARRGGBB, kW x kH (null: no light needed it yet); its version moves on, once a frame, when a texel
    // of it changed; what changed since one
    const uint32_t* Texels(int coat) const { return tex_[coat].empty() ? nullptr : tex_[coat].data(); }
    uint32_t Version(int coat) const { return version_[coat]; }
    bool ChangedSince(int coat, uint32_t since, int box[4]) const; // (x0 y0 x1 y1, ends exclusive; false: cannot say)
    size_t Bytes() const;                                          // texel bytes a holder of the last frame's map is sent
    int RowsUsed() const { return shelves_.empty() ? 0 : shelves_.back().y + shelves_.back().h; } // (of kH: its room)
    void Begin() { std::fill(open_, open_ + kCoats, false); }      // a frame's start (its texels read only once it is written)
    void Clear();                                                  // every sheet forgotten (another screen)

  private:
    struct Sheet
    {
        int id = 0, cols = 0, rows = 0, x = 0, y = 0;
        uint32_t kinds = 0;
        int row[kLightKinds] = {}; // each kind's first texel row under y (-1: none)
        LightPlace at;
        int coats[kLightKinds] = {};
        uint64_t key = 0; // what its light was last written from (Write)
    };
    Sheet* Find(int id);
    const Sheet* Find(int id) const { return const_cast<LightMap*>(this)->Find(id); }
    void Make(int coat);                        // a coat's texture, blank (the first: with the constant texels)
    void Changed(int coat, const int box[4]);   // texels of this frame's change: one version a frame
    void Put(Sheet& s, int kind, const float* rgb, size_t stride); // a kind's light (its red, green, blue planes) into the textures
    std::vector<Sheet> sheets_;
    std::vector<float> paint_;
    std::vector<uint32_t> tex_[kCoats];
    uint32_t version_[kCoats] = {};
    static constexpr uint32_t kChanges = 16;
    int changes_[kCoats][kChanges][4] = {}; // (a ring by version: the boxes of the last kChanges frames that changed a texel)
    bool open_[kCoats] = {};                // (this frame changed the coat: its version is this frame's)
    struct Shelf // a run of sheets side by side: its next free column, its first row, its height
    {
        int x, y, h;
    };
    std::vector<Shelf> shelves_; // (top to bottom; Open says which a new sheet goes on)
};
} // namespace h2
