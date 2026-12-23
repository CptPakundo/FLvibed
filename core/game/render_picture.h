// A picture the game draws this frame into a texture of ours (HUD 2's talking head: modules\hud\src\h2_head.cpp): Begin puts a
// colour and a depth surface of our own in the back buffer's place, as large as the picture is drawn and of the back
// buffer's own formats and multisampling (so its edges are the game's), cleared to black; the caller has the game draw;
// End copies the colour on the card into a texture (a multisampled surface's resolve) and puts the game's target back. No
// read-back. The texture is PREMULTIPLIED (its colour already times its coverage: drawn ONE / INVSRCALPHA), in one form:
//   Whole      everything drawn, its alpha 1
//   Hologram   what wrote depth alone, as light: with a the coverage and L = max(r, g, b) x gain clamped at 1 - its colour
//              a x L (the drawer's vertices give the hue), its alpha a x (core + (1 - core) x L), so over a bright scene the
//              shape stands dimmed under its own light (h2_comm.h "head light"). Two draws of ours and no pixel shader:
//              one quad at the far plane clears what no depth covers; three quads in one draw take the larger channel (BLENDOP MAX)
// Every object is in the DEFAULT pool: Release before every device Reset. A refusal at any step: the game's target back, no
// picture, `why` says which (fails closed). Host-free: every call through the device's vtable slot (d3d8.h order).
#pragma once
#include <cstdint>

namespace renderpicture
{
struct Form
{
    bool hologram = false;
    float gain = 1; // 0..4
    float core = 0; // 0..1
};
struct Picture
{
    void* dev = nullptr;
    int w = 0, h = 0;
    void* colour = nullptr; // the surfaces the game draws on
    void* depth = nullptr;
    void* tex[2] = {};      // IDirect3DTexture8: as drawn, and its hologram form
    void* soft[2] = {};     // tex[..] at a quarter of its size (Pass::soft), once one asked for it
    void* shown = nullptr;  // the one End made (null: no picture)
    const char* why = "";
    uint32_t made = 0, drawn = 0, draws = 0; // counts: surfaces made, pictures drawn, our own draws in the last one
    // between Begin and End
    void* backColour = nullptr;
    void* backDepth = nullptr;
    uint32_t viewport[6] = {};
    unsigned long writeMask = 0xF;
};
// False: nothing changed on the device. True: our surfaces bound and cleared to `clear` (0xAARRGGBB), only colour written (the alpha
// stays as cleared), inside the caller's scene: End, or Back, must follow.
bool Begin(Picture& p, void* dev, int w, int h, uint32_t clear = 0xFF000000);
// The picture made from what was drawn (`drew` false: none) and the game's target, depth and viewport back.
bool End(Picture& p, const Form& f, bool drew);
void Release(Picture& p);

// ---- SEVERAL PICTURES OF ONE DRAWING, LAID OVER ONE ANOTHER into a texture kept from frame to frame (HUD 2's live ships:
// modules\hud\src\h2_livecells.cpp): between Begin (cleared to 0) and Back,
//   the game draws, then Paint: what it drew, its alpha 1 where it wrote depth, into tex[0];
//   Lines: triangles of the caller's over the depth that stands, alone, into tex[1];
//   Lay: both laid into the sheet by passes, each ONE / INVSRCALPHA.
// Each False: `why`; the caller goes on to Back.
bool Paint(Picture& p);
struct LineVtx // XYZRHW | DIFFUSE, premultiplied
{
    float x, y, z, rhw;
    uint32_t col;
};
bool Lines(Picture& p, const LineVtx* v, uint32_t n); // (drawn where nothing nearer stands)
// The same lines into the target of now - the game's own, over a world just drawn - where nothing nearer stands; the depth only
// tested, every state put back. False: `why`, nothing changed
bool LinesOver(void* dev, const LineVtx* v, uint32_t n, const char*& why);
// The depth of now cleared and these triangles' put there instead, no colour written: what LinesOver and the engine's next draw are
// then hidden by (by HUD 2's pass the world's own is gone)
bool DepthOver(void* dev, const LineVtx* v, uint32_t n, const char*& why);
struct Sheet // a texture drawn into and then drawn from (DEFAULT pool as the picture's; square)
{
    void* dev = nullptr;
    void* tex = nullptr;
    int side = 0;
    uint32_t made = 0; // another number: another texture, and nothing in it
};
bool HaveSheet(Sheet& s, void* dev, int side); // made anew when it is not there at that size
void Release(Sheet& s);
struct LayVtx // XYZRHW | DIFFUSE | TEX2
{
    float x, y, z, rhw;
    uint32_t col;
    float u0, v0, u1, v1;
};
struct Pass
{
    enum What : uint8_t
    {
        AsIs,  // tex[from] times the vertices' colour
        Shape, // the vertices' colour in tex[from]'s alpha
    } what = AsIs;
    uint8_t from = 0;
    bool soft = false; // ... at a quarter of its size, so a spread of few copies is one light, not so many edges or lines
    bool inside = false; // ... times tex[0]'s alpha at (u1, v1)
    const LayVtx* v = nullptr;
    uint32_t n = 0; // whole triangles
};
// `clear`: boxes of the sheet cleared first (x0 y0 x1 y1 each)
bool Lay(Picture& p, Sheet& s, const long* clear, uint32_t nClear, const Pass* passes, int n);
void Back(Picture& p); // the game's target, depth, viewport and colour writes
} // namespace renderpicture
