// HUD 2's new renderer drawn with the game's IDirect3DDevice8 fixed function (HUD2CORE, plan_050 unit 5; design
// lane_scratch\hud2core\design.md section 2 "Kit seam ... blocks"): a frame's layers given as BLOCKS (one element's kept
// list in a layer, with its id and a stamp that changes whenever its vertices do) and RUNS (the renderer's plan: ranges of
// the layer's kept buffer - its blocks in order - or of its live list). Each layer's blocks live in one MANAGED vertex buffer
// of the layer's own, written only where a block's stamp changed (the same blocks in the same order with the same counts:
// only those blocks' ranges locked; else the layer laid out again); an unchanged frame writes no byte. Each layer's live list
// (the changed words, small) is sent by one DrawPrimitiveUP. The renderer's one texture (its atlas, top-down 0xAARRGGBB) is
// a MANAGED A8R8G8B8 texture, made again when its size changes and written when its version does: only the box of texels
// changed since the version it holds (LockRect of that rectangle), else the whole (made anew, or the box unknown). Drawn as the kit draws
// (hud2_kit_d3d8.cpp Submit): no depth, no fog, no light; SRCALPHA / INVSRCALPHA, or SRCALPHA / ONE where the layer adds;
// stage 0 texture x diffuse, clamped, LINEAR (never POINT on any stage: dxwrapper drops multisampling at a POINT filter,
// lane px4aa); the -0.5 pixel-centre shift applied at each copy; 'SSAA' (render state 181, HD Edition's dxwrapper) off for
// the pass and put back. The device's states kept by render_state.h (a read refused: nothing drawn).
// Before the layers, the wash-out pass (Wash below; HUD 2's h2_wash.h): its list in a buffer of its own as a layer's, drawn
// once over a copy of the scene (Over), taken on the card just before it; refused or not asked: once per pass of its
// fallback, where the device's caps (GetDeviceCaps, once per device) can blend it - else the frame drawn without it; ALPHAREF, ALPHAFUNC
// and TEXTUREFACTOR, which render_state.h does not keep, read and put back here (one refused: no pass).
// Nothing here guesses what is static over frames: the renderer's keys say it.
// The light map (Frame::light; HUD 2's h2_light.h, the one mechanism for light that moves): a LIT layer's vertices carry a
// second pair of coordinates (stride 36: asked of the caller for a block only when the block is written), and stage 1
// multiplies in the map's texel: the colour by its colour, the alpha by twice its alpha (MODULATE, MODULATE2X) - so a light
// moves by a few kilobytes of texels, no vertex and no draw more; a run's `coat` names the map's texture (light past one
// coat: the same run drawn again, the layer adds). A run's alpha then moves to stage 2. The map's textures MANAGED, each
// written where its texels changed. A device without the caps (two textures, two
// coordinate sets, MODULATE2X) or whose stage states would not read: the map's light baked into the vertices' colours here,
// the lit layers written again whenever the map changed (one coat, its alpha held at 1): the right colours, at a cost.
// Host-free (every call through the vtable slot, d3d8.h order): the game's host (modules\hud\src\h2_game.cpp) and the unit
// test (tests\unit\render_blocks_test.cpp, a fake device). Every resource MANAGED: a Reset keeps them; another device:
// Forget (never Release on a device that is gone).
#pragma once
#include <cstdint>
#include <vector>

namespace renderblocks
{
constexpr uint32_t kStride = 28;                 // XYZRHW | DIFFUSE | TEX1
constexpr uint32_t kFvf = 0x004 | 0x040 | 0x100;
constexpr int kLayers = 9; // layers a frame at most
constexpr int kBands = 8;  // bands of a frame's sheet at most
struct Vtx
{
    float x, y, z, rhw;
    uint32_t col;
    float u, v;
};
static_assert(sizeof(Vtx) == kStride, "28 B");
constexpr uint32_t kLitStride = 36;                 // a lit layer's: XYZRHW | DIFFUSE | TEX2
constexpr uint32_t kLitFvf = 0x004 | 0x040 | 0x200;
constexpr int kCoats = 3; // the light map's textures
struct LitVtx
{
    Vtx v;
    float lu, lv;
};
static_assert(sizeof(LitVtx) == kLitStride, "36 B");
constexpr uint32_t kOverStride = 52;                // the pass over the copy's (Over): XYZRHW | DIFFUSE | TEX4
constexpr uint32_t kOverFvf = 0x004 | 0x040 | 0x400;
struct OverVtx
{
    Vtx v;
    float at[3][2]; // its place in the copy, and Over::side to the left and to the right of it
};
static_assert(sizeof(OverVtx) == kOverStride, "52 B");

struct Block
{
    uint32_t id = 0;    // the element it is (its place among the renderer's rows)
    uint32_t stamp = 0; // a new number whenever its vertices changed (never reused by the caller)
    const Vtx* v = nullptr;
    uint32_t n = 0; // vertices (whole triangles; the runs address the blocks laid end to end as given)
    // (a lit layer) what Light::uv is asked of: the caller's own lists, and the place of `v` in them
    const void* of = nullptr;
    uint32_t from = 0;
};
struct Run
{
    bool live = false;           // in the layer's live list (else its kept buffer: the blocks in order)
    uint32_t first = 0, count = 0; // vertices
    // its alpha scaled by this (255: as it is): HUD 2's data-unknown stand-in's light (h2_frame.h Draw::light) - stage 1
    // MODULATE(TFACTOR's alpha, the current alpha), the colour passed; the device without those caps, or a stage-1 state
    // or TEXTUREFACTOR that would not read: such a run is not drawn (fails closed), but one at just the frame's own alpha
    // (Frame::alpha) is drawn whole: the whole HUD never goes for want of a factor
    uint8_t alpha = 255;
    // a texture of the caller's own on this device in place of the frame's (null: the frame's), PREMULTIPLIED, as its
    // vertices' colours are: drawn ONE / INVSRCALPHA, its colour scaled by `alpha` too (HUD 2's talking head: modules\hud\src\h2_head.h)
    void* tex = nullptr;
    uint8_t coat = 0; // (a lit layer) the light map's texture it reads
    // its pass of the frame's (HUD 2's h2_frame.h DrawPass): drawn when every layer's runs of the passes before it are. In the
    // wash-out pass's list: 0 the pass itself; another, a part of it drawn again over the same copy before that pass's layers, so
    // its panels stand on the scene and not on what is drawn under them (Over alone: the fallback leaves it out)
    uint8_t pass = 0;
};
constexpr int kPasses = 4;
struct Layer
{
    const Block* blocks = nullptr;
    int nBlocks = 0;
    const Vtx* const* live = nullptr; // the live slots, sent as one list in this order
    const uint32_t* liveN = nullptr;
    int nLive = 0;
    const Run* runs = nullptr;
    int nRuns = 0;
    bool add = false; // SRCALPHA / ONE (else SRCALPHA / INVSRCALPHA)
    bool lit = false; // drawn through Frame::light
    const void* const* liveOf = nullptr; // (a lit layer) each live slot's Block::of (its vertices from 0)
    bool sheet = false; // drawn from Frame::sheet's texture in place of the frame's (never lit)
};
// The light map (the head's note): its textures, w x h top-down 0xAARRGGBB, their versions and what changed since one (as
// Frame::texChanged); `uv`: 2 coordinates a vertex for the n vertices of a block's lists from `from` on. No texels: the lit
// layers are drawn as they are; a further coat's alone: no texture of it, its runs not drawn
struct Light
{
    const uint32_t* texels[kCoats] = {};
    uint32_t version[kCoats] = {};
    int w = 0, h = 0;
    bool (*changed)(const void* ctx, int coat, uint32_t since, int box[4]) = nullptr;
    void (*uv)(const void* ctx, const void* of, int layer, uint32_t from, uint32_t n, float* out) = nullptr;
    const void* ctx = nullptr;
    bool On() const { return texels[0] && uv && w > 0 && h > 0; }
};
// A second texture for stage 0, beside the frame's own, of pictures that come and go (HUD 2's threats' models,
// h2\h2_modelpics.h): MANAGED A8L8, made when a frame first has one and written a band at a time, whole, when the band's stamp
// moved. A device that makes or locks none: its layers are not drawn and `Gpu::sheetWhy` says why, once and for that device;
// the frame stands.
struct Band
{
    int y = 0, rows = 0;              // the sheet's rows it has
    const uint16_t* texels = nullptr; // w x h at its top left, alpha << 8 | light; the rest of it clear
    int w = 0, h = 0;
    uint32_t stamp = 0; // another for other texels; 0: none there, nothing written
};
struct Sheet
{
    int w = 0, h = 0; // 0: none
    Band bands[kBands];
};
// The wash-out pass (HUD 2's h2_wash.h Wash): its own list (blocks, live slots and runs as a layer's, its own buffer), drawn
// before the layers: once, over a copy of the scene (Over below); else its fallback, min(the scene, `ceiling`) a channel, where the
// device can blend it (ONE / ONE, MIN), else not at all (the frame drawn without it). Either behind the alpha test: texture alpha x
// diffuse alpha >= ref.
// The pass as ONE draw over a copy of what the frame is drawn on (HUD 2's kWashNavy: h2_wash.h NavyK, its eight stages): taken
// before the fallback where the host gives the copy and the device has the stages (D3DTEXOPCAPS SELECTARG1, MODULATE, ADD, ADDSMOOTH,
// DOTPRODUCT3, MULTIPLYADD, LERP; D3DPMISCCAPS_TSSARGTEMP; 8 stages, 5 textures, 4 coordinate sets) and every state it moves reads;
// anything refused: the fallback (Gpu::copyWhy says it).
struct Over
{
    uint32_t factor = 0;  // the texture factor, 0xAARRGGBB; 0: not asked
    uint32_t weights = 0; // the list's vertices' RGB
    float side = 0;       // how far beside a pixel its two other places in the copy are, of the frame's height (whole pixels)
    // the back buffer's w x h copied into `tex` (made, kept or made again: a DEFAULT pool texture, the Gpu's: Lost); null, or
    // why not (core\game\render_copy.h CopyRegion, behind its allow-list: the host's, so this file knows no module)
    const char* (*copy)(void* dev, int w, int h, void*& tex) = nullptr;
};
struct Wash
{
    Layer list;        // (its `add` unused)
    uint32_t ref = 0;  // the alpha test's reference, 0..255
    bool fallback = false; // drawn without the copy ...
    uint32_t ceiling = 0;  // ... to this ceiling (0xRRGGBB)
    Over over;
};
// A box of the screen the frame leaves as it was (px, its ends exclusive): another program's window drawn before it. The frame is then drawn
// once per part of the screen round them, each by its viewport, so whatever lies half over a box ends at its edge.
struct Cut
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
std::vector<Cut> PartsOf(int W, int H, const std::vector<Cut>& cuts); // the screen without them, as boxes that do not meet: pure
struct Frame
{
    std::vector<Cut> cuts; // (none: one part, the whole screen)
    Layer layers[kLayers];
    int count = 0;
    uint8_t alpha = 255; // the frame's own alpha, in every run's already (Run::alpha)
    Wash wash;
    const uint32_t* texels = nullptr; // the texture, w x h top-down 0xAARRGGBB (null: none - the frame is refused)
    int texW = 0, texH = 0;
    uint32_t texVersion = 0;
    // the texels changed since a version the device holds: two boxes x0 y0 x1 y1 (ends exclusive; empty: none) with all of
    // them inside; null, or false: unknown - the whole texture is written
    bool (*texChanged)(const void* ctx, uint32_t since, int boxes[2][4]) = nullptr;
    const void* texCtx = nullptr;
    Sheet sheet;
    int W = 0, H = 0; // the viewport
    Light light;      // the lit layers' light map
};
struct Stats
{
    uint32_t frames = 0, draws = 0, vbDraws = 0, upDraws = 0;
    uint32_t layouts = 0, blockWrites = 0, texUploads = 0, fails = 0; // layers laid out again, blocks written alone
    uint64_t keptBytes = 0, liveVerts = 0;                            // bytes written to the buffers, vertices sent
    uint64_t texBytes = 0;                                            // texel bytes written to the texture (and to the sheet)
    uint32_t washDraws = 0;                                           // the wash-out pass's draws (in `draws`)
    bool washFallback = false;                                        // (last) the pass drawn by its fallback (neither: none asked, or washWhy)
    bool washCopy = false;                                            // (last) the pass drawn over the copy (Over)
    uint64_t laidVerts = 0;  // (last) the vertices the layers' buffers hold after the frame
    uint32_t coatDraws = 0;  // the light map's further coats' draws (in `draws`)
    uint64_t lightBytes = 0; // texel bytes written to the light map's textures (not in texBytes)
    int lightHow = 0;        // (last) the lit layers: 0 none, 1 by the map's textures, 2 baked into the vertices
};
struct Gpu
{
    void* dev = nullptr;
    void* tex = nullptr;
    int texW = 0, texH = 0;
    uint32_t texVersion = 0;
    bool texFilled = false;
    const void* texFrom = nullptr; // the texCtx it was written from (another: the whole written)
    void* sheet = nullptr;
    int sheetW = 0, sheetH = 0;
    uint32_t sheetHolds[kBands] = {}; // the bands' stamps as written
    const char* sheetWhy = "";        // "" or why this device has no sheet
    struct Held
    {
        uint32_t id, stamp, n, at;
    };
    enum class How : uint8_t
    {
        Plain, // Vtx
        Lit,   // LitVtx: the light map's coordinates
        Baked, // Vtx, the light map's light in its colour
        Over,  // OverVtx: the wash-out pass over the copy (Over): its weights the RGB
    };
    struct Map // (a light map's texture)
    {
        void* tex = nullptr;
        int w = 0, h = 0;
        uint32_t version = 0;
        bool filled = false;
        const void* from = nullptr;
    } light[kCoats];
    struct Buf
    {
        void* vb = nullptr;
        uint32_t cap = 0; // vertices
        bool valid = false; // its content is `held`
        How how = How::Plain;      // its vertices' form
        uint32_t lightVersion = 0; // (Baked) the map's version they were made from; (Over) the screen and the weights
        std::vector<Held> held;
        uint32_t n = 0; // vertices laid
    };
    Buf layer[kLayers + 1]; // the layers', then the wash-out pass's
    std::vector<uint8_t> scratch; // the live list shifted (kept for its capacity)
    std::vector<float> uv;        // (lit) a run of vertices' light coordinates
    Stats last, total;
    const char* why = ""; // the last refusal
    // the device's caps the wash-out pass needs (GetDeviceCaps, read once per device): ok false = refused, no pass
    struct Caps
    {
        bool read = false, ok = false;
        unsigned long misc = 0, srcBlend = 0, dstBlend = 0, alphaCmp = 0, texOps = 0, fvf = 0, stages = 0, textures = 0;
        unsigned long maxTexW = 0, maxTexH = 0;
    } caps;
    const char* washWhy = ""; // why the last frame drew no wash-out pass ("" drawn, or none asked)
    void* copy = nullptr;     // Over::copy's texture (DEFAULT pool: Lost gives it back before a Reset)
    const char* copyWhy = ""; // why the last frame's pass was not drawn over the copy ("" drawn so, or not asked)
};
// The frame: the texture and buffers brought up to date (nothing drawn when one is refused: false, `why`), then drawn
// (inside the caller's scene). A draw refused mid-way ends the pass there (false) and the buffers are written anew next time.
bool Draw(Gpu& g, void* dev, const Frame& f);
// A list in the world (HUD 2's in-world list, h2_game.cpp WorldPass): triangles of `n` vertices, their z the depth the world
// pass wrote for that place, drawn with the frame's texture as a layer that does not add, TESTED against the depth the device
// holds (ZENABLE, LESSEQUAL, no write) on the world pass's return, the world's viewport as it stands. Refused, nothing drawn
// (false, `why`): no frame drawn on this device yet, no depth surface on it, a viewport other than 0, 0, W x H over 0..1, a state that would not read
// or could not be kept (ZFUNC read alone and put back alone), a draw refused. Every state put back as Draw's are.
bool DrawWorld(Gpu& g, void* dev, const Vtx* v, uint32_t n, int W, int H, const char*& why);
// The device's projection as the last pass set it (row-major, P[10] / P[14] the depth's: DrawWorld's caller); false: unread
bool Projection(void* dev, float P[16]);
// The highest sheet of that width the device makes; 0: too narrow for it, or not known (no frame drawn on it yet, or no caps)
int SheetMost(Gpu& g, void* dev, int w);
// Draw once with nothing to see (a triangle of alpha 0 through each way a layer draws: the kept buffer and the live list,
// both blends, a run in a light), so a driver that sets a state up at its first draw does it here: while the game loads.
bool Warm(Gpu& g, void* dev, int W, int H);
// The resources given back (on the device they were made on, while it stands)
void Release(Gpu& g);
// The one resource a Reset does not keep (Over::copy's texture) given back: before every Reset (render.h AtDeviceLost)
void Lost(Gpu& g);
// The resources forgotten, never released (their device is gone or is not the one drawn on now); counts kept
void Forget(Gpu& g);
} // namespace renderblocks
