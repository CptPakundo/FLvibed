// The wire over a LIVE ship (the maintainer, 10 Dec 2026 20:39: "the actual ship's model, textures and all, with its wireframe
// model overlayed on top of it"): a model's lines, each in its own part's frame, and how they are drawn over the ship the game
// draws itself (h2_livecells.h), seen by the same camera.
//   ShipLines   on a worker, once an archetype: the lines h2_wire.h reads (the file's own, else its hard edges), what each lies on:
//               the angle its edge is bent by, and the faces round it, which say when it is the body's outline
//   DrawWire    each time a ship's picture is made again: the parts where the game has them now (a wing shot off has none, a gun is
//               turned as it aims), the lines a look wants (LineStyle), as triangles with the depth the game's own camera gives
// THE THINNING (the designer's rule, one for every size and look): an outline line is drawn; an inner one when it is long enough on
// the screen for how sharp its edge is - its length, in px at 1080 lines, at least flat - slope x its angle (never under `least`),
// fading in over the next `fade` px. So a fighter on the card keeps nearly every line, and a battleship, or anything small, its
// outline and its hard edges. Much of a file's wire lies on no edge of its mesh (a mesh made again since): `loose` is its angle.
// Pure (BENCH_CORE): no game, no device, no clock.
#pragma once
#include "game/shipshape.h"
#include "h2_wire.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace h2
{
struct ShipLine
{
    shipshape::P3 a, b;  // its ends
    float face[2][3] = {}; // the two faces round it that are bent most, as unit normals
    float bend = -1;     // degrees between the faces that meet in it; 0 on a flat face; -1 on none
    uint16_t part = 0;
    uint8_t faces = 0;   // of `face`
    bool sure = false;   // these are all that meet in it (else a third does, or they are the nearest to a line on none)
};
struct ShipLines
{
    std::vector<ShipLine> lines; // in their parts' order
    std::vector<std::string> part; // the parts' names, lower case
    std::vector<uint32_t> from;  // a part's first line; one more at the end
    bool ownLines = false;       // the file's own; false: its hard edges
    std::string why;             // it has none: the missing link
    // ... and what a host loads and hangs the model itself by (h2_shipcopy.h): its file, its hardpoints, the one it hangs by on another
    std::string file;
    std::vector<shipshape::Mount> mounts;
    uint32_t child = 0;
    bool ok() const { return !lines.empty(); }
    size_t Bytes() const { return lines.size() * sizeof(ShipLine) + part.size() * 64 + mounts.size() * sizeof(shipshape::Mount); }
};
// One archetype's, made in short steps (a worker's jobs). `hull`: a ship's or a solar's own; else a thing mounted on one
class ShipLinesMake
{
  public:
    ShipLinesMake(std::shared_ptr<const shipshape::Model> m, bool hull);
    bool Step(); // false: done
    ShipLines out;

  private:
    struct Face
    {
        float a[3], u[3], v[3], n[3], mid[3], reach, area2;
    };
    void Faces(const shipshape::Part& p);
    void Look(const float a[3], const float b[3], ShipLine& l) const;
    std::shared_ptr<const shipshape::Model> model_;
    WireModel wire_;
    std::vector<Face> faces_; // the part's being done
    const bool hull_;
    bool begun_ = false;
    size_t line_ = 0;
    int part_ = -1;
    float size_ = 0;
};

// ---- how a look draws them
enum LineKind : int
{
    kLineOutline = 0, // the body ends there
    kLineInner,
    kLineGun,
    kLineMount, // another thing mounted on it
    kLineHurt,  // a part, gun or mount that lost a quarter of its health and more: orange, red (PartTone)
    kLineKinds
};
struct LineStyle
{
    uint32_t rgb = 0;          // 0xRRGGBB; kSideRgb: the ship's side
    float white = 0;           // ... its way from there to white
    float thin = 1, wide = 1;  // its width (px at 1080 lines) on a picture of WireStyle::kSmall px and less, of kBig px and more
    float light = 0, dim = 1;  // its light (0: none of them); that share of it on a picture of kSmall px and less
    float far1 = 1;            // the share of its light at the body's far end
    float flat = 1;            // ... and on a flat face (whole from 45 degrees on)
    float need = 0;            // the thinning's length x this; 0: always drawn
};
constexpr uint32_t kSideRgb = 0x1000000;
// The thinning: an inner line earns its place by its length on the screen (px at 1080 lines) for how sharp its edge is:
// `flat` px on a flat face, `slope` fewer a degree, `least` at least, coming in over `fade` px more; `loose`: what a line on no edge counts as.
// Kept inner lines of more than `dense` times the picture's side: all of them dimmed alike, to `dimmest` at most
struct ThinRule
{
    float flat = 40, slope = 0.55f, least = 7, fade = 6, loose = 25;
    float dense = 7, dimmest = 0.35f;
};
struct WireStyle
{
    static constexpr float kSmall = 70, kBig = 192; // px at 1080 lines: the sphere's marks; the target card's picture
    LineStyle kind[kLineKinds];
    uint32_t hurt[2] = {0xFF8040, 0xFF4040}; // a hurt part by how much it lost (PartTone's two)
    ThinRule thin;
    float nearer = 0.03f; // the lines' depth is taken this much (of the body's radius) nearer to the eye, so the faces they edge do not cover them
};

// A part of a live ship: which lines, and where the game has them now, in the camera's axes (right, up, toward the eye; the eye at
// 0, so what is seen has z below 0), metres
struct WirePiece
{
    const ShipLines* of = nullptr;
    int part = 0;
    int mount = kLineOutline; // kLineOutline: the hull's; else kLineGun, kLineMount
    PartTone tone;            // (gone: not drawn)
    float turn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, at[3] = {}; // by rows, for column vectors
};
struct WireView
{
    float cx = 0, cy = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0; // the picture's middle and its box on the surface, px
    float focal = 1;                 // px a unit of slope
    float nearZ = 1, farZ = 2;       // the camera's planes, m
    float middle = 0, radius = 1;    // the body's middle in front of the eye, its radius, m
    float px = 100;                  // the body's picture, px at 1080 lines; `scale`: the surface's px to one of those
    float scale = 1;
    uint32_t side = 0xFFFFFF;
    float beat = 1;                  // the light of what beats (a part nearly lost)
    float drawn = 2;                 // 0 .. 1: the lines come, from the far end to the near one; 2: all there
};
struct WireVtx // XYZRHW | DIFFUSE
{
    float x, y, z, rhw;
    uint32_t col; // premultiplied
};
// The lines as triangles, added to `out`: to be drawn where nothing of the body is nearer
void DrawWire(const std::vector<WirePiece>& pieces, const WireView& v, const WireStyle& s, std::vector<WireVtx>& out);
} // namespace h2
