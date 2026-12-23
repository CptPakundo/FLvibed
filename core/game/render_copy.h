// A region of the back buffer copied into a texture on the graphics card and never read back to the CPU (the subtitles'
// held comm portrait with portrait_gpu 1): IDirect3DDevice8::CopyRects from the back buffer into level 0 of a render-target
// texture of the back buffer's format in the DEFAULT pool (under d3d8to9 a StretchRect: the card's own copy, on a
// multisampled back buffer its resolve). Not GrabRegion's system-memory copy + LockRect (render.cpp): that one waits for
// the card each time and, on HD Edition's dxwrapper with ReShade and its forced anti-aliasing, leaves every later device
// Reset refused (gpuprobe finding 1, 3 Dec 2026). The texture is DEFAULT pool: its owner releases it before every device
// Reset (the lost device's OnDeviceLost), so a Reset ends what it held. Proven by `flbench classic grabgpu` on the six
// renderers (tools\bench\classic\grabgpu8.cpp: the Reset after it, the picture against the source). Host-free: every call
// through the device's vtable slot (d3d8.h order), shared by the game (core\game\render.cpp CopyRegion) and that bench verb.
// Fails closed: only on the device code it was proven on (the allow-list, Decide below); elsewhere CopyRegion copies nothing.
#pragma once
#include <cstddef>
#include <cstdint>

namespace rendercopy
{
// The device code's module, as CodeOf reads it: the one that holds more than half of the device's methods (of those that lie in a
// module); none does: not known, so nothing opens on a guess. Never one method's alone: others patch
// them in place (we do), and Windows the first under some compatibility modes (apphelp.dll, in the system folder; a mode the player
// sets or Windows lays itself: `flbench classic lumgpu` with __COMPAT_LAYER=16BITCOLOR), which read as a device of its own: the copy
// refused, and a wrapper's read-back taken for the system's. Its folder and its version resource (VS_FIXEDFILEINFO's file version, StringFileInfo's CompanyName /
// OriginalFilename / ProductName, ASCII: any other character '?'; the product version beside the file version: the two dgVoodoos HD
// Edition ships have the same file version, 4.8.2.134).
// dgVoodoo's texture filter, as its dgVoodoo.conf sets it ([DirectX] Filtering; ReadFilter). The file's own comment lists
// appdriven, pointsampled, bilinear, pointmip, linearmip, trilinear and an anisotropic level 1-16; HD Edition's installer
// writes 2, 4, 8 or 16 (installer source mod_options.iss:1353-1364; 16 by default).
// - AppDriven: appdriven (the game's own filters).
// - Forced: a forced filter the guard's picture was measured on, ONLY: the installer's 2, 4, 8, 16 and bilinear, trilinear,
//   pointsampled (ReadFilter's table, render_copy.cpp kFilterWords, says each one's measurement).
// - Unknown: every other value, documented or not (pointmip, linearmip, the levels 1, 3, 5-7, 9-15: not measured, said so),
//   no file, a file not read, a layout not the documented one: the gate's doubt.
enum class Filter : uint8_t
{
    Unknown,
    AppDriven,
    Forced,
};
struct Code
{
    bool known = false;     // the module found
    bool systemDir = false; // in the Windows system directory (System32 / SysWOW64)
    uint16_t ver[4] = {};   // the file version; all 0 = none
    uint16_t prod[4] = {};  // the product version; all 0 = none
    char name[64] = {};     // its file name (the log's; never the path)
    char company[64] = {};
    char original[64] = {};
    char product[64] = {};
    // dgVoodoo's code only (ProductName dgVoodoo): its filter, read once with the code (CodeOf) from every dgVoodoo.conf
    // beside the game's exe and beside dgVoodoo's own d3d8.dll (in HD Edition the one folder, EXE: mod_options.iss:762-768;
    // in `flbench classic lumgpu --chain` the chain's, flbench.exe's folder holding none). None found, or any one not read
    // or Unknown = Unknown; else one Forced = Forced; else AppDriven. One beside the exe alone (dgVoodoo's d3d8.dll
    // elsewhere, none beside it) decides alone. Which of the two files dgVoodoo itself reads, and whether it reads any other
    // (a per-user one), is NOT verified (its readme is on the web, EXE\dgVoodooReadme.url): HD Edition puts one file in the
    // one folder. No file at all: Unknown, so dgVoodoo 2.86.2 run on its built-in settings draws the guard's darker fallback
    // (those settings unmeasured; lane houses' first form of this gate opened it by its version alone; main never opened dgVoodoo)
    Filter filter = Filter::Unknown;
};
// The allow-list (`flbench classic grabgpu` on the six renderers, 3 Dec 2026: the Reset after the copy D3D_OK and its
// texels equal to the source): Microsoft's Direct3D 8 (CompanyName "Microsoft Corporation", OriginalFilename D3D8.dll) in
// the system directory (vanilla, Freelancer 1.1) or a game folder (legacy); HD Edition's DxWrapper (d3d8to9:
// OriginalFilename dxwrapper.dll) in the file versions measured alone (render_copy.cpp kDxWrapper): 1.3.7700.25, and HD Edition 0.8's
// 1.9.8700.25 (22 Dec 2026, its whole chain with ReShade and 8x antialiasing: grabgpu both probes 0 levels off, the Reset after six copies
// D3D_OK; lumgpu at 3840x2160 the guard within one level, its Reset D3D_OK; then in the game, over loads, 14 Resets and a minimised window). For Use::Exact everything else is Closed: dgVoodoo 2.86.2
// copies the region one pixel off, 2.54 samples every texture 1/64 of a pixel off (below); a module not known, without a version
// resource, or another wrapper's version is unproven.
// What the copy is for (the gate is a use's):
// - Exact: a picture shown as it is (the subtitles' portrait): the allow-list above.
// - Scene: HUD 2's wash-out guard, a copy of the scene read only as the background behind its panels. The rule: open where
//   `flbench classic lumgpu --probes navy,wash --judge background --size <a game's>` (lumgpu8.cpp Background) proved the
//   guard's own picture on that device code: the bench's arithmetic over a copy sampled at most one pixel off, and the Reset
//   after six copies D3D_OK. Exact's devices (0 off, within one level), and HD Edition's two dgVoodoos (ProductName dgVoodoo,
//   OriginalFilename D3D8.dll, file version 4.8.2.134, not the system folder; render_copy.cpp kDgVoodoo by product version):
//   - 2.86.2, 12 Dec 2026 at 512x512, 1920x1080 and 800x600: with its dgVoodoo.conf as shipped its copy is the scene one pixel
//     up and left, its last row and column the first, within one level (also with antialiasing 2x / 4x / 8x or resolution 2x
//     forced). A filter forced there (anisotropic 2, 4, 8, 16, bilinear, trilinear; HD Edition's installer writes anisotropic
//     16 by default): the copy half a pixel off, so stars behind the panels softer; with the glass's rule of 23 Dec 2026 within
//     3 levels of the arithmetic over a copy so sampled (800x600), open by the maintainer's word (docs\OWNER_WORDS.md:1780: "On, softer stars (Recommended)"). pointsampled
//     forced: as shipped. ReShade as its dxgi.dll the same, its Reset D3D_OK.
//   - 2.54 (AMD and other cards), 23 Dec 2026: its copy is in place, but it samples every texture about 1/64 of a pixel off, the
//     game's own too: within 6 levels of the arithmetic over a copy so sampled, on pixel-fine noise (800x600). At 3840x2160,
//     23 Dec 2026: at most 9 levels, 3 % of the pixels over 1, the Reset after six copies and to half the size and back D3D_OK (the probes navy; its wash
//     probe was not finished there). In the game at 1920x1080 (27 Resets) and at 2560x1440 the glass stood as on the others. The same with the installer's anisotropic 2, 4,
//     8, 16, its antialiasing 2x / 4x / 8x and with ReShade as its dxgi.dll; every Reset D3D_OK, to half the
//     size and back too.
//   Every other forced filter is not measured (pointmip, linearmip, levels 1, 3, 5-7, 9-15): Filter::Unknown, Closed, the log
//   says "not measured"; it opens once measured and added to ReadFilter's table. Any other version is Closed (each release
//   measured before it opens: no range is proven).
enum class Use : uint32_t
{
    Exact,
    Scene,
};
enum class Gate : uint32_t
{
    Closed,
    System,    // Microsoft's d3d8.dll in the system directory
    Microsoft, // Microsoft's d3d8.dll elsewhere (a game folder: legacy)
    DxWrapper, // dxwrapper.dll, a version proven (render_copy.cpp kDxWrapper)
    DgVoodoo,  // dgVoodoo 2.54 or 2.86.2: Use::Scene only, its filter AppDriven or a measured Forced one
};
Gate Decide(const Code& c, Use use = Use::Exact);
const char* GateName(Gate g);
// dgVoodoo.conf's bytes (its text format, 2.8x: "[Section]" lines, "Key = value" lines, ';' comments; or 2.54's 138 binary ones) to its [DirectX]
// section's Filtering, by one table (render_copy.cpp kFilterWords: each value the gate knows, with its measurement). Unknown on
// any doubt: a NUL byte in anything but that binary format (UTF-16), over 256 KB, no [DirectX], no Filtering in it, Filtering twice, an
// empty value, a documented value not measured ("Filtering <v> not measured") or one not documented ("Filtering <v> not
// known"). `said`: the value, or the doubt in words; ASCII, a long value cut to fit.
Filter ReadFilter(const void* bytes, size_t n, char (&said)[48]);
// A version resource's bytes (RT_VERSION: VS_VERSIONINFO) into c.ver / c.prod / c.company / c.original / c.product; false = not one (c's
// version fields then stay as they were). Reads only within the n bytes.
bool ReadVersion(const void* res, size_t n, Code& c);
// `dev`'s device code (read once per implementation: its vtable; no device: one not known); `what` (when given) its one-line
// description for the log: file name, company, original name, version, product and its version, folder (system / not), never the path; the step of
// the read that gave nothing, or how its methods are split where no module holds most; a module that patched methods of it;
// dgVoodoo's: what each dgVoodoo.conf read said of its filter, or that none was found, and which file decided. Its callers
// (render.cpp, h2_game.cpp CopyScene, the bench) call it where they draw with the device; its statics are unguarded, so one
// thread only. There, once per implementation, dgVoodoo's files are read (up to 256 KB each): a stall of one file read. Read once: a dgVoodoo.conf edited while the game
// runs is read again only when another device code appears (another d3d8.dll), in practice never in a session.
const Code& CodeOf(void* dev, const char** what = nullptr);
// its gate for `use`
Gate GateOf(void* dev, const char** what = nullptr, Use use = Use::Exact);

enum class Why : uint32_t
{
    Ok,           // the region is in the texture
    Closed,       // the device code is not open for the use (GateOf): nothing made, nothing copied
    NoDevice,     // no device, or an empty region
    Lost,         // TestCooperativeLevel not D3D_OK (a lost or resetting device: nothing made)
    NoBackBuffer, // GetBackBuffer / GetDesc refused
    Format,       // a back buffer neither X8R8G8B8 nor A8R8G8B8 (GrabRegion's two)
    Outside,      // the region leaves the back buffer
    Create,       // the render-target texture refused (or its surface)
    Copy,         // CopyRects refused
};
const char* WhyName(Why w);

// `tex` (null, or an IDirect3DTexture8 of `dev` this function made) kept when its level 0 is w x h in the back buffer's
// format, else released and made anew; then the region (x, y, w, h) copied into it. Ok: `tex` holds the region. Any other
// answer: nothing copied (`tex` may stay made, or be null). Inside the caller's scene or between two: the copy holds what was drawn
// before it and the later draws read it, either way (`flbench classic lumgpu` navy-inside and navy-between on the system's
// Direct3D 8 and on HD Edition's DxWrapper: every pixel within one level of what is computed, and a Reset after six copies inside the scene passes).
// HUD 2's guard copies inside the scene (render_blocks.cpp Draw; Use::Scene), the subtitles' portrait in Present (Use::Exact).
// Closed (GateOf for `use`) before any device call.
Why CopyRegion(void* dev, int x, int y, int w, int h, void*& tex, Use use = Use::Exact);
// TEST-ONLY (grabgpu8.cpp's probes of every renderer, the closed ones too): CopyRegion without the gate. Never the game's.
Why CopyRegionUngated(void* dev, int x, int y, int w, int h, void*& tex);
} // namespace rendercopy
