// The device states one 2D pass of FLvibed's sets, kept before the pass and put back after it, without a state block: each
// state read with its Get, set back with its Set. Only these: the render states the passes from the card's own buffers set
// (render_blocks.cpp, render_picture.cpp), texture stage 0's thirteen and stage 1's two, the textures of
// stages 0 and 1, the vertex and pixel shaders, the viewport and stream 0 (a vertex buffer pass binds its own). Never a
// texture matrix (docs\game\rendering.md). THE ONE OWNER of that in FLvibed: every pass that draws in the game's frame keeps its states here,
// and a state it moves past these it reads and puts back itself. No state block is ever made for a pass: dgVoodoo 2.54 (HD
// Edition's for AMD and other cards) never gives one back, about 85 KB each, and one or two a frame filled the process within
// minutes of menus (docs\game\rendering.md "State blocks"; tools\test\module_lint.py finds any other maker).
// A device that refuses a Get (a pure one, D3DCREATE_PUREDEVICE: core\host\router.cpp makes none): Save keeps nothing and says so, and
// the pass draws nothing. Never a state block instead: one kept from frame to frame is freed under us by HD Edition's dxwrapper
// (docs\game\hud.md "dxwrapper"), one made a pass is dgVoodoo's leak above. Host-free: every call through the device's vtable slot
// (d3d8.h order), shared by the game and the bench (flbench classic).
#pragma once
#include <cstdint>

namespace renderstate
{
enum : uint32_t
{
    kStream0 = 1, // stream 0's buffer and stride
};
// the render states kept (Direct3D 8 numbers): ZENABLE, ZWRITEENABLE, FILLMODE, ALPHATESTENABLE, ALPHABLENDENABLE,
// SRCBLEND, DESTBLEND, BLENDOP, CULLMODE, FOGENABLE, SPECULARENABLE, STENCILENABLE, LIGHTING, CLIPPLANEENABLE,
// COLORWRITEENABLE, and MULTISAMPLEANTIALIAS: HD Edition's dxwrapper turns it off at any MIN / MAG POINT and on at any
// other filter (docs\game\rendering.md "Filters"), so the stage states' Sets move it - it is put back after them (a
// leak check on the renderer chains, 3 Dec 2026: 1 -> 0 otherwise). ADAPTIVETESS_Y (181) is each pass's own: read alone,
// put back alone.
constexpr uint32_t kRs[] = {7, 14, 8, 15, 27, 19, 20, 171, 22, 28, 29, 52, 137, 152, 168, 161};
// stage 0: COLOROP, COLORARG1, COLORARG2, ALPHAOP, ALPHAARG1, ALPHAARG2, TEXCOORDINDEX, TEXTURETRANSFORMFLAGS, ADDRESSU,
// ADDRESSV, MAGFILTER, MINFILTER, MIPFILTER; stage 1: COLOROP, ALPHAOP
constexpr uint32_t kTss0[] = {1, 2, 3, 4, 5, 6, 11, 24, 13, 14, 16, 17, 18};
constexpr uint32_t kTss1[] = {1, 4};
constexpr int kRsN = sizeof kRs / sizeof kRs[0], kTss0N = sizeof kTss0 / sizeof kTss0[0], kTss1N = sizeof kTss1 / sizeof kTss1[0];

struct Viewport
{
    uint32_t x, y, w, h;
    float minZ, maxZ;
};
struct Saved
{
    void* dev = nullptr;
    bool kept = false; // every state read: Restore sets each back
    uint32_t what = 0; // kStream0 or 0
    uint32_t rs[kRsN] = {}, tss0[kTss0N] = {}, tss1[kTss1N] = {};
    void* tex[2] = {};
    uint32_t vs = 0, ps = 0;
    Viewport vp = {};
    void* vb = nullptr;
    uint32_t stride = 0;
};
struct Stats
{
    uint32_t saves = 0;      // passes kept
    uint32_t refused = 0;    // passes refused (nothing drawn)
    uint32_t refusedGet = 0; // the first refused Get's place (1-based: 1..kRsN a render state, then kTss0, kTss1, the two
                             // textures, VS, PS, viewport, stream 0; 0 none yet)
};
extern Stats g_stats;

// The states kept for one pass; `what` adds stream 0. False: one would not read, nothing is kept and the pass must not draw (the game draws
// on after it: a state that cannot be put back is never moved).
bool Save(Saved& s, void* dev, uint32_t what);
// Put back what Save kept (every reference Save took given back); s is empty after. Nothing kept: nothing done.
void Restore(Saved& s);
} // namespace renderstate
