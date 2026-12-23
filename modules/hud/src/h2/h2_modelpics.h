// The threats' own models as pictures (h2_modelcell.h: one cell; here: a model's cells from all round, who keeps them, how one is drawn).
//   ModelBake      on a worker: a model seen from 92 sides at the size it is drawn, one picture of them all, made in steps of a view
//                  each, so that a host shares it out over short jobs. A model the same left and right (its own pictures say so:
//                  three of its sides against their mirrors) is made from 54 and mirrored.
//   ModelPics      the host's one store (FrameIn::models): an element asks for an archetype at a size, the host's worker bakes it, and
//                  until it is there (or where none comes) the element draws a stand-in. The pictures stand in a texture of THEIR OWN
//                  (ModelSheet; the layer kLModel is drawn from it), never in the atlas: it exists from the first ask on, is the
//                  models' alone and has kKept fixed places, each high enough for any model at its mark's very size. A place is
//                  written again only for an archetype not among the last kKept.
//   FaceOf         each frame: the view nearest to how the threat lies and the turn that lays it so: no point of the model is read.
// An archetype is asked for at ONE size (its mark's at rest): another size is another picture, and another write.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_frame.h"
#include "h2_modelcell.h"

#include <memory>
#include <string>
#include <vector>

namespace h2
{
struct ModelAsk
{
    uint32_t arch = 0;
    bool ship = true; // else a solar
    int px = 0;       // its longest side on the screen
    bool operator==(const ModelAsk& o) const { return arch == o.arch && ship == o.ship && px == o.px; }
};
constexpr int kModelViews = 92, kModelStored = 54; // (every view; those from the right side and the middle plane)
// one of the stored views: the model's axes as it shows them (x right, y down, one long), how far its nose points at the eye (1 straight
// at it, -1 away), its engines (ModelPic::lights); its cell, as large as the model is from there: where in the picture
struct ModelView
{
    P right, up, ahead;
    float toward = 0;
    int light0 = 0, lights = 0;
    int x = 0, y = 0, w = 0, h = 0;
};
struct ModelPic
{
    ModelAsk ask;
    int rows = 0; // its place's height when it was baked (0: never begun)
    int px = 0;   // the size it was baked at: under ask.px only where its place has no room (PaintModel stretches it)
    int w = 0, h = 0;
    bool mirrored = false; // the same left and right: kModelStored cells, else kModelViews (the left side's after them)
    std::vector<uint16_t> texels; // w x h: alpha << 8 | light
    std::vector<ModelView> views; // one a cell
    std::vector<CellLight> lights;
    std::string why; // it has no picture: the missing link
    float ms = 0, job = 0; // the baking's time, the file's reading in it, and its longest job's (the host's clock)
    bool ok() const { return !texels.empty(); }
    size_t Bytes() const { return texels.size() * sizeof(uint16_t) + views.size() * sizeof(ModelView) + lights.size() * sizeof(CellLight); }
};
// One model's picture in the making. `rows`: the height of its place (ModelPics::Rows). A model that did not read, has no triangle or
// is too much work to draw (kCellMost): pic.why
class ModelBake
{
  public:
    ModelBake(std::shared_ptr<const shipshape::Model> m, const ModelAsk& ask, int rows);
    ModelBake(const ModelBake&) = delete;
    ModelBake& operator=(const ModelBake&) = delete;
    // one more step - a side and its mirror compared, a view measured, all of them placed, or one drawn; none costs more than kCellMost
    // allows a cell (two at the comparing). False: nothing left, `pic` as it is
    bool Step();
    ModelPic pic;

  private:
    void TooHeavy();
    void Places();
    void Draw(size_t view);
    const std::shared_ptr<const shipshape::Model> model_;
    const CellModel cm_;
    size_t step_ = 0;
    double unlike_ = 0, all_ = 0;
    std::vector<Cell> cells_; // the views' (CellOf's: no texel yet)
};
void BakeModelPic(const shipshape::Model& m, const ModelAsk& ask, int rows, ModelPic& out); // ... all its steps
// how unlike its left side a model's right side is (0 the same .. 1), over three pairs of views at `px`
float ModelUneven(const CellModel& cm, float px);

// How a model lies, as drawn: a view, mirrored or not, and the turn about the line of sight
struct ModelFace
{
    int view = 0;
    bool flip = false;
    float co = 1, si = 0;
    int Key() const { return view * 2 + (flip ? 1 : 0); }
    Pose At(P p, float scale = 1) const { return {co * scale, -si * scale, si * scale, co * scale, p.x, p.y}; }
};
// The face of a model whose nose and top point so (unit vectors in the frame the eye `e` is told in). `held`: its Key last frame (-1 none):
// kept until another view is kHoldDeg nearer, so a threat between two views does not flicker
ModelFace FaceOf(const ModelPic& pic, const Eye& e, const V3& nose, const V3& up, int held = -1);

// The pictures' texture: kW wide, the engines' light and trail in its first rows, then the places. What a back end brings up to date and
// binds for the layer kLModel (h2_blocks.h; the bench's: flight\raster.cpp)
struct ModelBand
{
    int y = 0, rows = 0;              // the rows it has
    const uint16_t* texels = nullptr; // w x h at its top left, alpha << 8 | light; the rest clear
    int w = 0, h = 0;
    uint32_t stamp = 0; // another for other texels; 0: none there
};
struct ModelSheet
{
    static constexpr int kW = 2048, kMost = 4096; // (texels; at most 16 MB of two bytes each)
    static constexpr int kPlaces = 6; // archetypes at once (OW 1655's sphere, critic.md section 6: five kinds in one fight thrash four)
    static constexpr int kEngineRows = 17; // (the engines' 16, a clear one)
    int h = 0; // 0: nothing asked yet, no texture
    ModelBand band[1 + kPlaces];
    ModelSheet(); // the engines' band alone
};
// A picture in it
struct ModelAt
{
    const ModelPic* pic = nullptr;
    int y = 0, sheetH = 0; // its place's first row; the sheet's height
    uint32_t stamp = 0;    // another for every picture put there: part of the key of whatever was painted with it
};
// The model round 0, 0, unturned (ModelFace::At lays it), at the size asked, in `rgb` with the light `a`: its engines' trails, itself, its
// engines' lights. Into the layer kLModel, no other
void PaintModel(const ModelAt& m, const ModelFace& f, uint32_t rgb, float a, Lists& o);
// What stands for a model with no picture (yet), `px` long, round 0, 0, in the look's frame colour: a hollow kite, its point along the
// ship's nose (StandInFace turns it), less and less of one as the nose turns to the eye or from it, where it points nowhere on the
// screen: then a square on its corner. A solar: a hollow hexagon. Painted again only when the face's Key is another
ModelFace StandInFace(const Eye& e, const V3& nose, bool ship);
void PaintStandIn(Painter& q, const ModelFace& f, bool ship, float px, Lists& o);

class ModelPics // (one thread's, the one that builds the frame it is handed to)
{
  public:
    static constexpr int kKept = ModelSheet::kPlaces;
    // ---- the element's side: the picture asked for; false: not there (yet), the stand-in is drawn. `t`: the frame's clock, s
    bool Want(const ModelAsk& ask, double t, ModelAt& out);
    // ---- the host's side: what its device allows, each frame before it is built - the highest texture of ModelSheet::kW (the bench's:
    // any) and why it has none ("": it has, as far as is known; else every ask is answered with a stand-in)
    void Device(int most, const char* refused);
    // an ask no worker has yet (each handed out once), and what came of it
    bool Next(ModelAsk& out);
    bool Waits(const ModelAsk& ask, int rows) const; // a picture that high is still of use (its place went to no other)
    void Put(ModelPic&& pic);
    int Rows() const { return rows_; } // of one place; 0: no frame yet (nothing is handed out before)
    static int RowsAt(float H, int most = ModelSheet::kMost); // ... on a screen that high
    ModelSheet Sheet() const; // the texture as it stands now (its texels: good until the next Put, Step or Clear)
    void Clear();
    std::string Text() const; // one line: what is kept, what is not there and why
    // ---- the frame's side (h2_frame.cpp Build, before it paints): on a screen that high; one new picture a frame is shown
    void Step(float H);

  private:
    struct Place
    {
        ModelAsk ask;
        bool used = false, handed = false;
        double last = -1e18; // when it was last wanted
        uint32_t stamp = 0;  // its picture's, 0: not shown yet
        ModelPic pic;
    };
    Place places_[kKept];
    std::vector<std::pair<ModelAsk, std::string>> none_; // no picture, and why (once each)
    int rows_ = 0, most_ = ModelSheet::kMost;
    uint32_t stamp_ = 0;
    unsigned writes_ = 0, crowded_ = 0; // pictures put in the sheet; asks with every place in use
    bool asked_ = false;
    std::string refused_;
};
} // namespace h2
