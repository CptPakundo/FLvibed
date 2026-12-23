// The native bench's drawer interface (audit 326_ section 4.2, unit C1; 328_): a list of fixed-function Direct3D draw commands,
// whatever made it, drawn off screen through Direct3D 9 on this machine's card. The source of the commands is kept apart on
// purpose (326_ final, the driver's note of 22 Nov 2026): today two sources feed it - the native builder (classic\model.*: the
// install's interface models, materials and textures placed by a control-record dump) and the replay of a reference capture
// (classic\capture.*: the game's own calls as tools\test\mptest\flmptest_classicref.h logged them); later the engine's report.
// A command holds everything the device holds for one draw, in Direct3D 8 numbering (the game's calls are Direct3D 8; the
// drawer maps the few states whose numbers or meaning moved in Direct3D 9, and applies the graphics wrapper's rewrites from a
// table, Wrapper below). Pure data: no device, no game.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace classic
{
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;

// A texture as the device holds it: its Direct3D format (D3DFORMAT numbers, DXT as FourCC) and every stored level, rows packed
// (DXT: block rows). `id` names it in reports (the capture's content hash, or the file's texture name).
struct Texture
{
    u32 w = 0, h = 0, format = 0;
    std::vector<std::vector<u8>> levels;
    std::string id;
};

// A texture's content as one key (size, format, every level): the drawers upload one device texture per content, as the game's
// texture library holds one per texture (the first load of a name stays), so a native draw and a replayed draw of the same
// texture share it. Two device textures of the same content are not shaded alike: the card's first use of a texture is its own
// history (341_; 326_ "PROOFS 2": the 1024x768 ManeuverTab's tray, its own upload, 2 px +3 at its edge in every bench draw)
inline std::string TextureContentKey(const Texture& t)
{
    unsigned long long h = 1469598103934665603ull;
    auto mix = [&h](const void* p, size_t n) {
        for (size_t i = 0; i < n; ++i)
            h = (h ^ static_cast<const u8*>(p)[i]) * 1099511628211ull;
    };
    mix(&t.w, 4), mix(&t.h, 4), mix(&t.format, 4);
    for (const auto& l : t.levels)
    {
        const unsigned long long n = l.size();
        mix(&n, 8), mix(l.data(), l.size());
    }
    return std::to_string(h);
}

struct Stage
{
    std::map<int, u32> tss; // D3DTSS_* (Direct3D 8 numbering: 13..21 are the sampler states there)
    std::shared_ptr<const Texture> tex;
    std::array<float, 16> tt{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; // D3DTS_TEXTURE<n>
    // whether the draw sets D3DTS_TEXTURE<n>: a capture's draw holds the device's matrix (set, as held); a native draw only where
    // its material sets one (the animated UV transform). Otherwise the device keeps the matrix before it, as the game's does: the
    // card shades a draw differently by a stale matrix even with TEXTURETRANSFORMFLAGS off (326_ "PROOFS 2": the 0.7.1
    // StatusBackground's 1 px seam, +3 at x 998 at 1280x800, gone with the game's stale stage 0 and 1 matrices)
    bool ttSet = true;
};

struct DrawCmd
{
    int prim = 4; // D3DPRIMITIVETYPE
    u32 fvf = 0, stride = 0;
    std::vector<u8> verts;   // the vertices the draw reads, from the first one it uses
    std::vector<u16> idx;    // indices into verts (empty: not indexed)
    u32 prims = 0;
    std::map<int, u32> rs;   // D3DRS_* (Direct3D 8 numbering)
    Stage st[4];
    int stages = 1;          // stages with a colour op set (the rest disabled)
    std::array<float, 16> world{}, view{}, proj{};
    u32 vp[4] = {0, 0, 0, 0};
    float vpz[2] = {0, 1};
    std::array<float, 17> mat{}; // D3DMATERIAL8: diffuse, ambient, specular, emissive (RGBA each), power
    std::vector<std::array<float, 26>> lights; // D3DLIGHT8 as floats (type first, as an integer bit pattern)
    std::string tag;         // who made it (a control and part, or the capture's draw number)
};

// What stands between the game's state calls and the card (326_ 4.2 and 327_ M1): the wrapper's rewrites. Each rule names its
// source; a rule off is the call as made.
struct Wrapper
{
    std::string name = "none";
    bool filterToAniso = false;   // MIN / MAG filters LINEAR -> ANISOTROPIC (dxwrapper AnisotropicFiltering)
    bool magToAniso = false;      // with filterToAniso: MAG too (dxwrapper 1.3.7700.25, HD Edition 0.7.1); 1.9.8700.25
                                  // (upstream HD Edition) turns MIN only: its captures read MAG LINEAR (326_ "PROOFS 3")
    u32 maxAniso = 0;             // with filterToAniso: the device's MAXANISOTROPY (0 = the card's most)
    bool mipToLinear = false;     // MIP filter POINT -> LINEAR
    bool msaa = false;            // the back buffer multisampled (dxwrapper AntiAliasing)
    int msaaType = 0, msaaQuality = -1; // 0 / -1: the card's highest
    bool msaaOffOnPointSampler = false; // multisampling off for a draw whose stage 0 is POINT-filtered
    bool transparencySupersampling = false; // with msaa: the card's transparency supersampling on, where it answers for 'SSAA'
                                            // (dxwrapper 1.3.7700.25 AntiAliasing: VA 0x1000C690 asks, 0x1001AEB5 sets it
                                            // at each BeginScene: 341_ C6c)
};

struct Target
{
    int w = 0, h = 0;
    u32 clear = 0; // 0x00RRGGBB: the flat backdrop
    bool softwareVertexProcessing = false;
    unsigned long behaviour = 0; // the Direct3D 9 path's CreateDevice flags (0: MIXED | FPU_PRESERVE); a probe (--d3d9flags)
    bool backBuffer = false;     // the Direct3D 9 path draws into its device's back buffer; a probe (--d3d9-backbuffer)
    // the texture matrices of stages 0 and 1 the game's device held when its pass began (EntryTransforms: from the capture), set
    // before the first draw; unknown: the device's identity stands
    bool entryTtKnown[2] = {false, false};
    std::array<float, 16> entryTt[2]{};
};

// The capture's stage-s texture matrix at the pass's start: the matrix its draws hold up to the first that sets one (TEXTURE-
// TRANSFORMFLAGS on); false when the first draw sets its own (the entry is then not seen)
template <typename Draws> bool EntryTransform(const Draws& draws, int s, std::array<float, 16>& tt)
{
    if (draws.empty())
        return false;
    auto f = draws[0].st[s].tss.find(24);
    if (f != draws[0].st[s].tss.end() && f->second)
        return false;
    tt = draws[0].st[s].tt;
    return true;
}

struct Result
{
    std::vector<u32> bgra; // w x h, top-down, 0xAARRGGBB as the device stores X8R8G8B8
    int w = 0, h = 0;
    std::string device;    // the card, the multisample used, the vertex processing
    int drawn = 0, failed = 0;
    std::string error;
};

// Draws the commands in order into a fresh off-screen target of the target's size. False with Result::error when Direct3D 9
// is missing or refuses the size.
bool Render(const Target& target, const std::vector<DrawCmd>& cmds, const Wrapper& wrapper, Result& out);

// The install's own Direct3D 8 chain (drawer8.cpp; audit 328_ C1b): the folder whose d3d8.dll draws ("" = the system's), and
// the device as rp8.dll makes it from the install's dacom.ini [RenderPipeline] (ChainOf in classic.cpp)
struct Chain
{
    std::string dir;
    unsigned long behaviour = 0x40; // D3DCREATE_*: HARDWARE_VERTEXPROCESSING unless the ini says SOFTWARE / MIXED (+ FPU_PRESERVE ...)
    unsigned long depthFormat = 0;  // 0: D24X8, then D24S8, then D16 (the first the card takes)
    std::string how;                // where each value came from
};

// Draws the commands through that chain's Direct3D 8 into the back buffer of a device the size of the target; the wrapper's
// rewrites are the chain's own (no Wrapper table). False with Result::error when the chain has no Direct3D 8 or refuses.
bool RenderChain(const Target& target, const std::vector<DrawCmd>& cmds, const Chain& chain, Result& out);
// The default adapter's HAL caps and identity as that chain's Direct3D 8 answers them (what rp8.dll asks: its abilities 6 / 7
// are the caps' MaxTextureWidth / Height). False with `why` when the chain has no Direct3D 8 or refuses.
bool ChainCaps(const Chain& chain, u32& maxW, u32& maxH, u32& vendor, u32& device, std::string& why);

// Frames on disk (framestore.cpp): written as lossless PNG only (a name ending .bmp is written as .png; `written` gets the
// name used); read as PNG or as the 32-bit BMP older tools and the game's capture wrote, the asked name's .png / .bmp twin
// taken when the asked one is missing (so a script naming frame_3.bmp finds frame_3.png and the other way round).
bool WriteFrame(const std::string& path, const u32* px, int w, int h, std::string* written = nullptr);
bool ReadFrame(const std::string& path, std::vector<u32>& px, int& w, int& h);
std::string FrameName(const std::string& path);  // the name WriteFrame writes `path` under
std::string FrameFound(const std::string& path); // the file ReadFrame would read ("" when neither twin exists)
// research\experience\bench beside this flbench.exe; its upkeep (at most once in ten minutes unless forced): a crash's stale
// .part frames removed, earlier proof runs' frames (once the run was not written for an hour) and expired proof frames
// removed, the size cap (level 1 runs' records before any picture; never the newest proof nor a folder written in the last
// hour), BMPs packed (10 min after a folder's last write); `flbench store ...`. frame_check -Ref2 on a run whose frames went fails closed
std::string StoreRoot();
int StoreUpkeep(bool force, bool quiet);
int StoreMain(int argc, char** argv);
} // namespace classic
