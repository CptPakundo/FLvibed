// `flbench classic hud2 ...`: HUD 2 through the classic drawer (hud2_native.h; audit 326_ unit C6, results 341_).
//   flbench classic hud2 --install <game folder> --records <folder | record> [--cap <capture size folder> [--frame n]]
//       [--size WxH] [--clear RRGGBB] [--out <bmp>] [--chain <folder holding the install's d3d8.dll> | system]
//   With --cap (a capture of tools\bench\classic\hud2_ref.ps1: the game's frame over a flat backdrop with every draw call
//   from the UI pass's entry to the cursor pass's end): the record of that frame is found among --records by its layers'
//   fingerprints (each layer's vertex count and FNV-1a 64 the record carries are the bytes the game's kit handed to
//   DrawPrimitiveUP), replayed by the bench (replay.h: Step and Draw from the record, no game), its passes made drawer commands
//   (Hud2Commands) and checked against the game's calls at level 2 (vertices bit for bit, the texture's bytes, every state the
//   kit sets and the inherited ones that decide its pixels), then drawn in the game's order with the capture's other calls
//   replayed around them: <out> (default <cap>\hud2_native_<n>.bmp), <out>.elements.txt (`element hud2 draws ...`: the
//   pixel check's region, classic_compare.py) and <out>.report.txt.
//   Without --cap: each record (the first, or --frame n of the folder's) drawn natively at its size or --size (the bench's
//   variant replay: the first frame after a resize) over the flat backdrop (--clear, default 000000); no game picture to hold
//   it against.
// The device: --chain as the classic verbs (drawer8.cpp: the install's own d3d8 chain, its wrapper's rewrites its own); without
// it the drawer's Direct3D 9 device with the wrapper as a table (drawer.cpp, C1's path).
//   --scenes <folder> --cap ...: a page view's scenes (`page scene`) instead of records; --passes <folder> --cap ...: the draw
//   kit's recorded passes (`hud2 bench passes`, flpass/0: the skin over the menus and windows, any pass) - each drawn layer
//   found among the frame's draws by its bytes and drawn by the bench with its own atlas (held to the game's fingerprint), every
//   kit-format draw of the frame in one pass or the frame is not judged (audit 326_ "HUD 2 MENUS").
// Exit: 0 drawn (with --cap: every HUD 2 draw EQUAL at level 2), 1 an argument or file error, 2 the install refused, 4 a level-2
// difference (with --passes also an atlas the bench cannot make as the game's), 5 a replay or the device failed, 6 no record of
// the capture's frame (cannot judge).
#include "hud2_native.h"

#include "../kitlist.h"
#include "../plugins/hud2_pages.h"
#include "game/glyphset.h"
#include "../replay.h"
#include "capture.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>

namespace classic
{
namespace
{
constexpr u32 kKitFvf = 0x004 | 0x040 | 0x100; // XYZRHW | DIFFUSE | TEX1 (hud2_kit_backend.h Vertex)
const char* const kLayerNames[hud2kit::LCount] = {"shapes", "iconBig", "iconSmall", "textSmall", "textBig", "caption"};

// The states hud2_kit_d3d8.cpp Submit sets before its layers (Direct3D 8 numbering), in its order. ADAPTIVETESS_Y (181) 0,
// which Submit sets only where the device reads 'SSAA', is added by Hud2Commands where the wrapper supersamples.
const std::pair<int, u32> kSubmitRs[] = {{7, 0},  {14, 0},  {8, 3},  {15, 0},  {27, 1},  {19, 5},  {20, 6}, {171, 1},
                                         {22, 1}, {28, 0},  {29, 0}, {52, 0},  {137, 0}, {152, 0}};
const std::pair<int, u32> kSubmitTss0[] = {{2, 2}, {3, 0}, {4, 4}, {5, 2}, {6, 0}, {11, 0}, {24, 0}, {13, 3}, {14, 3}, {16, 2}, {17, 2}, {18, 0}};
// The states Submit does not set that still decide its pixels (pre-transformed vertices, no depth, no alpha test, stage 0
// modulate, stage 1 off): what the game's device holds when the kit draws. Measured at every HUD 2 draw of the reference
// captures (341_: flight and docked, three sizes); each equals Direct3D 8's default. The level-2 check holds every captured draw
// against this table, so a game that leaves another value fails it by name. Not in it: MAXANISOTROPY (tss 21), the graphics
// wrapper's (dxwrapper replaces it); CLIPPING (rs 136), which the game leaves on or off by what it drew last (off after the UI's
// models, on after a 3D view: 341_) and which moves no pixel of triangles inside the viewport (the pixel check holds it).
const std::pair<int, u32> kInheritedRs[] = {{9, 2} /* SHADEMODE gouraud */, {26, 0} /* DITHERENABLE */, {128, 0} /* WRAP0 */,
                                            {161, 1} /* MULTISAMPLEANTIALIAS */, {162, 0xFFFFFFFFu} /* MULTISAMPLEMASK */};
const std::pair<int, u32> kInheritedTss0[] = {{19, 0} /* MIPMAPLODBIAS */, {20, 0} /* MAXMIPLEVEL */, {25, 1} /* ADDRESSW wrap */,
                                              {26, 1} /* COLORARG0 current */, {27, 1} /* ALPHAARG0 */, {28, 1} /* RESULTARG current */};

// The bench kit's textures as drawer textures (one per kit texture, kept for the program's life: the drawers cache uploads by
// pointer within one picture)
std::shared_ptr<const Texture> DrawerTexture(const kitlist::Texture& k)
{
    static std::map<const kitlist::Texture*, std::shared_ptr<const Texture>> made;
    auto it = made.find(&k);
    if (it != made.end())
        return it->second;
    auto t = std::make_shared<Texture>();
    t->w = static_cast<u32>(k.w), t->h = static_cast<u32>(k.h), t->format = 21; // A8R8G8B8, one level: render.cpp CreateTexture
    t->id = k.set;
    t->levels.emplace_back(reinterpret_cast<const u8*>(k.argb.data()), reinterpret_cast<const u8*>(k.argb.data() + k.argb.size()));
    made[&k] = t;
    return t;
}

const kitlist::Texture* KitTexture(const fldl::Texture* desc)
{
    if (!desc)
        return nullptr;
    for (const auto& t : kitlist::Textures())
        if (t->set == desc->set && t->w == desc->w && t->h == desc->h)
            return t.get();
    return nullptr;
}

std::string Hex64(unsigned long long v)
{
    char b[24];
    sprintf_s(b, "%016llx", v);
    return b;
}

bool ReadAll(const std::string& path, std::string& out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return true;
}

// The records of a folder (*.flstate.json, by name) or the one file
std::vector<std::string> RecordsOf(const std::string& path)
{
    std::vector<std::string> out;
    const DWORD a = GetFileAttributesA(path.c_str());
    if (a == INVALID_FILE_ATTRIBUTES)
        return out;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY))
        return {path};
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((path + "\\*.flstate.json").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return out;
    do
        out.push_back(path + "\\" + fd.cFileName);
    while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& x, const std::string& y) {
        // pad_combat_1280x800_f10 after _f9: by the frame number when the stems match
        const size_t fx = x.rfind("_f"), fy = y.rfind("_f");
        if (fx != std::string::npos && fy != std::string::npos && x.compare(0, fx, y, 0, fy) == 0)
            return atoi(x.c_str() + fx + 2) < atoi(y.c_str() + fy + 2);
        return x < y;
    });
    return out;
}

// One record read and replayed at its size (or another: the variant replay); the caller keeps both alive while the passes are used
struct Replayed
{
    std::unique_ptr<hud2state::StateDoc> doc = std::make_unique<hud2state::StateDoc>();
    std::unique_ptr<benchreplay::Run> run = std::make_unique<benchreplay::Run>();
    std::vector<std::string> missing;
    std::string error, note;
};
bool ReplayRecord(const std::string& path, int w, int h, Replayed& r)
{
    std::string text, err;
    std::vector<hud2state::RetiredMember> retired;
    if (!ReadAll(path, text) || !hud2state::Read(text, *r.doc, &err, &retired, &r.missing))
        return r.error = "the record does not read: " + (err.empty() ? "cannot open " + path : err), false;
    if ((w <= 0 && h <= 0) || (w == r.doc->render.sw && h == r.doc->render.sh))
    {
        benchreplay::Replay(*r.doc, *r.run);
        if (!r.run->ok)
            return r.error = "the record does not replay exactly with this code: " + r.run->error, false;
        if (!r.missing.empty())
            r.note = "PARTIAL record: " + benchreplay::PartialNote(r.missing);
        return true;
    }
    benchreplay::Overrides o;
    o.w = w, o.h = h;
    benchreplay::VariantOut vo;
    benchreplay::ReplayVariant(*r.doc, o, *r.run, vo);
    if (!r.run->ok)
        return r.error = "the variant replay failed: " + r.run->error, false;
    r.note = "drawn at another size than recorded: the first frame after a resize (tools\\bench\\README.md \"Another screen size\")";
    return true;
}

} // namespace

// The card's first use of a texture (measured, 341_): the same calls drawn on a fresh device differ from the game's frame in a
// few glyph columns (39 px over 2 at 1280x800, up to 17) and equal it (none over 2, at most 2) when drawn a second time, as the
// game's textures are drawn every frame. So a picture is drawn after a warm-up: its draws once, then the backdrop filled again
// by an opaque quad (no Clear: the drawers clear once), then the picture. `out` gets the warm-up's commands.
void WarmUp(const std::vector<DrawCmd>& draws, u32 clear, int w, int h, std::vector<DrawCmd>& out)
{
    out = draws;
    DrawCmd fill;
    fill.tag = "warm.fill", fill.prim = 4, fill.fvf = 0x004 | 0x040, fill.stride = 20, fill.prims = 2; // XYZRHW | DIFFUSE
    const float W = static_cast<float>(w), H = static_cast<float>(h);
    const float q[6][4] = {{-0.5f, -0.5f, 0, 1}, {W, -0.5f, 0, 1}, {-0.5f, H, 0, 1}, {W, -0.5f, 0, 1}, {W, H, 0, 1}, {-0.5f, H, 0, 1}};
    const u32 col = 0xFF000000u | clear;
    for (const auto& c : q)
    {
        fill.verts.insert(fill.verts.end(), reinterpret_cast<const u8*>(c), reinterpret_cast<const u8*>(c) + 16);
        fill.verts.insert(fill.verts.end(), reinterpret_cast<const u8*>(&col), reinterpret_cast<const u8*>(&col) + 4);
    }
    fill.rs = {{7, 0}, {14, 0}, {15, 0},{27, 0}, {22, 1}, {137, 0}, {168, 0xF}, {28, 0}, {52, 0}};
    fill.st[0].tss = {{1, 3}, {2, 2}, {3, 0}, {4, 3}, {5, 2}, {6, 0}}; // SELECTARG2: the vertex colour alone
    const std::array<float, 16> id{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    fill.world = fill.view = fill.proj = id;
    out.push_back(fill);
}

namespace
{

// The level-2 check of a native HUD 2 draw against the game's call: "" when equal
std::string Hud2Level2(const DrawCmd& n, const DrawCmd& g, const std::string& gameTex0, bool anisoWrapper, bool anisoMag, float& maxMove)
{
    std::ostringstream o;
    if (n.fvf != g.fvf || n.stride != g.stride || n.prim != g.prim || n.prims != g.prims || !g.idx.empty())
        o << " call (fvf " << std::hex << g.fvf << std::dec << ", " << g.prims << " primitives)";
    else if (n.verts != g.verts)
    {
        // vertices: where they differ, how far (place), and whether colour or texture coordinates differ
        const size_t count = (std::min)(n.verts.size(), g.verts.size()) / sizeof(hud2kit::Vertex);
        size_t moved = 0, recol = 0, reuv = 0;
        for (size_t i = 0; i < count; ++i)
        {
            hud2kit::Vertex a, b;
            memcpy(&a, &n.verts[i * sizeof a], sizeof a), memcpy(&b, &g.verts[i * sizeof b], sizeof b);
            const float d = (std::max)(std::fabs(a.x - b.x), std::fabs(a.y - b.y));
            if (d > 0 || a.z != b.z || a.rhw != b.rhw)
                ++moved, maxMove = (std::max)(maxMove, d);
            recol += a.color != b.color;
            reuv += a.u != b.u || a.v != b.v;
        }
        char b[200];
        sprintf_s(b, " vertices (%zu moved, at most %.6g px; %zu colours, %zu texture coordinates differ)", moved, maxMove, recol, reuv);
        o << b;
    }
    const std::string nh = n.st[0].tex ? TextureHash(*n.st[0].tex) : "0";
    const std::string gh = gameTex0.substr(0, gameTex0.find(':'));
    if (nh != gh)
        o << " texture " << nh << "/game " << gh;
    for (const auto& r : n.rs)
    {
        auto it = g.rs.find(r.first);
        if (it == g.rs.end() || it->second != r.second)
            o << " rs" << r.first << "=" << std::hex << r.second << "/game " << (it == g.rs.end() ? 0xDEADu : it->second) << std::dec;
    }
    for (const auto& t : n.st[0].tss)
    {
        u32 want = t.second;
        if (((anisoWrapper && t.first == 17) || (anisoMag && t.first == 16)) && want == 2)
            want = 3; // dxwrapper's AnisotropicFiltering: LINEAR read back as ANISOTROPIC (the capture reads after the wrapper)
        // dxwrapper 1.9 (MAG as asked) turns MIN POINT to ANISOTROPIC too: upstream HD Edition 1280x800, the Options button's
        // render.cpp batch (MIN POINT) read back 3 in all 10 frames; 1.3 (0.7.1) read the same draw back POINT (326_ "HUD 2 MENUS")
        if (anisoWrapper && !anisoMag && t.first == 17 && want == 1)
            want = 3;
        auto it = g.st[0].tss.find(t.first);
        if (it == g.st[0].tss.end() || it->second != want)
            o << " tss0." << t.first << "=" << want << "/game " << (it == g.st[0].tss.end() ? 0xDEADu : it->second);
    }
    // stage 1 off (Submit: COLOROP / ALPHAOP DISABLE, no texture); later stages are not logged after a disabled one
    auto s1 = g.st[1].tss.find(1);
    if (s1 == g.st[1].tss.end() || s1->second != 1 || g.st[1].tex)
        o << " stage 1 is not off";
    return o.str();
}
} // namespace

bool Hud2Commands(const fldl::Pass& pass, const std::string& tag, bool ssaaOff, std::vector<DrawCmd>& out, std::string& error)
{
    std::vector<DrawCmd> made;
    for (int li = 0; li < hud2kit::LCount; ++li)
    {
        const auto& v = pass.v[li];
        if (v.empty() || !pass.tex[li])
            continue; // (Submit draws neither an empty layer nor one without a texture)
        const kitlist::Texture* kt = KitTexture(pass.tex[li]);
        if (!kt)
            return error = tag + "." + kLayerNames[li] + ": the kit made no texture " + pass.tex[li]->set, false;
        DrawCmd d;
        d.tag = tag + "." + kLayerNames[li];
        d.prim = 4, d.fvf = kKitFvf, d.stride = sizeof(hud2kit::Vertex);
        d.prims = static_cast<u32>(v.size() / 3);
        d.verts.assign(reinterpret_cast<const u8*>(v.data()), reinterpret_cast<const u8*>(v.data() + v.size()));
        for (const auto& r : kInheritedRs)
            d.rs[r.first] = r.second;
        for (const auto& r : kSubmitRs)
            d.rs[r.first] = r.second;
        d.rs[168] = pass.keepDestAlpha ? 0x7 : 0xF; // COLORWRITEENABLE: the under pass keeps the back buffer's alpha
        if (ssaaOff)
            d.rs[181] = 0; // ADAPTIVETESS_Y: Submit turns the wrapper's 'SSAA' off for its layers (the capture logs it: kRs)
        for (const auto& t : kInheritedTss0)
            d.st[0].tss[t.first] = t.second;
        for (const auto& t : kSubmitTss0)
            d.st[0].tss[t.first] = t.second;
        d.st[0].tss[1] = hud2kit::IconLayer(li) ? 3u : 4u; // COLOROP: the icons' colour is the vertex's alone (SELECTARG2)
        d.st[0].tex = DrawerTexture(*kt);
        d.stages = 1; // stage 1 disabled, no texture (Submit)
        const std::array<float, 16> id{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        d.world = d.view = d.proj = id;
        d.vp[0] = 0, d.vp[1] = 0, d.vp[2] = static_cast<u32>(pass.sw), d.vp[3] = static_cast<u32>(pass.sh);
        made.push_back(std::move(d));
    }
    out.insert(out.end(), made.begin(), made.end());
    return true;
}

bool Hud2Picture(const fldl::Pass* under, const fldl::Pass& over, uint32_t clear, const std::string& chainDir, const std::string& install,
                 std::vector<uint32_t>& bgra, int& w, int& h, std::string& info)
{
    std::vector<DrawCmd> cmds;
    std::string err;
    // (supersampled only through the install's chain: the system's Direct3D 8 has no wrapper)
    const bool ssaaOff = !chainDir.empty() && WrapperOf(install, "").transparencySupersampling;
    if ((under && !Hud2Commands(*under, "hud2.under", ssaaOff, cmds, err)) || !Hud2Commands(over, "hud2.over", ssaaOff, cmds, err))
        return info = err, false;
    Target tg;
    tg.w = over.sw, tg.h = over.sh, tg.clear = clear;
    {
        std::vector<DrawCmd> warm;
        WarmUp(cmds, clear, tg.w, tg.h, warm);
        cmds.insert(cmds.begin(), warm.begin(), warm.end());
    }
    Result res;
    const Chain chain = ChainOf(chainDir.empty() ? "system" : chainDir, install);
    if (!RenderChain(tg, cmds, chain, res))
        return info = res.error, false;
    bgra = std::move(res.bgra), w = res.w, h = res.h;
    info = "native: HUD 2's " + std::to_string(res.drawn) + " draws through " + res.device +
           "; the game's interface is not in this picture (no capture at this size)";
    return res.failed == 0 || (info += ", " + std::to_string(res.failed) + " draws failed", false);
}

// ---------------------------------------------------------------- recorded kit passes (hud2_native.h)
const kitlist::Texture* PassTexture(const hud2state::PassTex& t, const std::wstring& extra, bool reuse, std::string& why)
{
    if (reuse)
        for (const auto& k : kitlist::Textures())
            if (k->font == t.font && k->w == t.w && k->h == t.h &&
                (t.font ? k->face == t.face && k->px == t.px && k->weight == t.weight && k->print == t.print : k->set == t.set))
                return k.get();
    if (!t.font)
        return why = "no icon atlas " + t.set + " " + std::to_string(t.w) + "x" + std::to_string(t.h) + " in the bench's kit", nullptr;
    if (!t.chars.empty())
    {
        // the characters the game built it from, in their order (the atlas's packing follows them): one build
        render::Font f;
        if (!hud2kit::backend::BuildFont(f, t.face.c_str(), t.px, t.weight, t.chars))
            return why = "the bench cannot build " + fldl::Utf8(t.face) + " " + std::to_string(t.px) + " px", nullptr;
        const kitlist::Texture* made = static_cast<const kitlist::Texture*>(f.texture);
        if (made && made->w == t.w && made->h == t.h && made->print == t.print)
            return made;
        return why = "the bench's raster of " + fldl::Utf8(t.face) + " " + std::to_string(t.px) + " px " + std::to_string(t.weight) +
                     " from the game's own characters is not the game's (its fingerprint block differs)",
               nullptr;
    }
    // (a record that names no characters) the kit's at the pass's end first, then fewer from the end: a character met in the
    // pass itself joins the atlas at the next Begin (core\ui\hud2_kit.cpp GlyphOf / Fonts), so the set drawn was built
    // without it. At most 16 builds.
    for (size_t n = extra.size(), tries = 0; tries < 16; --n, ++tries)
    {
        render::Font f;
        if (!hud2kit::backend::BuildFont(f, t.face.c_str(), t.px, t.weight, glyphset::Base() + extra.substr(0, n)))
            return why = "the bench cannot build " + fldl::Utf8(t.face) + " " + std::to_string(t.px) + " px", nullptr;
        const kitlist::Texture* made = static_cast<const kitlist::Texture*>(f.texture);
        if (made && made->w == t.w && made->h == t.h && made->print == t.print)
            return made;
        if (!n)
            break;
    }
    return why = "the bench's raster of " + fldl::Utf8(t.face) + " " + std::to_string(t.px) + " px " + std::to_string(t.weight) +
                 " is not the game's (its fingerprint block differs with every character set tried)",
           nullptr;
}

// core's immediate drawer's states (core\game\render.cpp End, in its order; Direct3D 8 numbering): what it sets for every batch,
// DESTBLEND and the filters per batch
const std::pair<int, u32> kRenderRs[] = {{7, 0},  {14, 0}, {8, 3},  {15, 0},  {27, 1},  {19, 5},  {171, 1}, {22, 1},
                                         {28, 0}, {29, 0}, {52, 0}, {137, 0}, {152, 0}, {168, 0xF}};
const std::pair<int, u32> kRenderTss0[] = {{1, 4}, {2, 2}, {3, 0}, {4, 4}, {5, 2}, {6, 0}, {11, 0}, {24, 0}, {13, 3}, {14, 3}, {18, 0}};

static bool RenderPassCommands(const hud2state::PassDoc& d, bool reuse, std::vector<DrawCmd>& out, std::vector<size_t>& layerOf,
                               std::string& why)
{
    std::vector<DrawCmd> made;
    std::vector<size_t> of;
    for (size_t i = 0; i < d.layers.size(); ++i)
    {
        const hud2state::PassLayer& l = d.layers[i];
        if (!l.tex.font)
            continue; // (an image: its pixels are its caller's, not rebuilt - its draw stays the game's call, named)
        std::vector<unsigned char> b;
        if (!hud2state::BytesOf(l.verts, b) || b.size() != l.count * sizeof(hud2kit::Vertex) || l.count % 3)
            return why = "batch " + std::to_string(l.layer) + ": its vertices do not read as " + std::to_string(l.count), false;
        const kitlist::Texture* t = PassTexture(l.tex, d.extra, reuse, why);
        if (!t)
            return false;
        DrawCmd c;
        c.tag = "render.pass" + std::to_string(d.pass) + ".batch" + std::to_string(l.layer);
        c.prim = 4, c.fvf = kKitFvf, c.stride = sizeof(hud2kit::Vertex), c.prims = l.count / 3;
        c.verts.assign(b.begin(), b.end());
        for (const auto& r : kInheritedRs)
            c.rs[r.first] = r.second;
        for (const auto& r : kRenderRs)
            c.rs[r.first] = r.second;
        c.rs[20] = l.additive ? 2u : 6u; // DESTBLEND one / invsrcalpha
        for (const auto& s : kInheritedTss0)
            c.st[0].tss[s.first] = s.second;
        for (const auto& s : kRenderTss0)
            c.st[0].tss[s.first] = s.second;
        c.st[0].tss[16] = c.st[0].tss[17] = l.linear ? 2u : 1u; // MAG / MIN linear or point
        c.st[0].tex = DrawerTexture(*t);
        c.stages = 1;
        const std::array<float, 16> id{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        c.world = c.view = c.proj = id;
        c.vp[0] = 0, c.vp[1] = 0, c.vp[2] = static_cast<u32>(d.sw), c.vp[3] = static_cast<u32>(d.sh);
        made.push_back(std::move(c)), of.push_back(i);
    }
    out.insert(out.end(), made.begin(), made.end());
    layerOf.insert(layerOf.end(), of.begin(), of.end());
    return true;
}

bool PassCommands(const hud2state::PassDoc& d, bool reuse, bool ssaaOff, std::vector<DrawCmd>& out, std::vector<size_t>& layerOf,
                  std::string& why)
{
    if (d.kind == "render")
        return RenderPassCommands(d, reuse, out, layerOf, why);
    if (d.kind != "kit")
        return why = "a pass of an unknown drawer '" + d.kind + "'", false;
    fldl::Pass p;
    p.sw = d.sw, p.sh = d.sh, p.keepDestAlpha = d.keepDestAlpha;
    std::vector<size_t> at(hud2kit::LCount, SIZE_MAX);
    for (size_t i = 0; i < d.layers.size(); ++i)
    {
        const hud2state::PassLayer& l = d.layers[i];
        if (l.layer < 0 || l.layer >= hud2kit::LCount)
            continue; // (the ship outlines: the game's bake, no bench texture - its draw stays the game's call)
        std::vector<unsigned char> b;
        if (!hud2state::BytesOf(l.verts, b) || b.size() != l.count * sizeof(hud2kit::Vertex) || at[l.layer] != SIZE_MAX)
            return why = "layer " + std::to_string(l.layer) + ": its vertices do not read as " + std::to_string(l.count), false;
        p.v[l.layer].resize(l.count);
        if (!b.empty())
            memcpy(p.v[l.layer].data(), b.data(), b.size());
        const kitlist::Texture* t = PassTexture(l.tex, d.extra, reuse, why);
        if (!t)
            return false;
        p.tex[l.layer] = t;
        at[l.layer] = i;
    }
    const size_t before = out.size();
    if (!Hud2Commands(p, "hud2.pass" + std::to_string(d.pass), ssaaOff, out, why))
        return false;
    for (int li = 0; li < hud2kit::LCount; ++li) // (Hud2Commands: one command per drawn layer, in the kit's order)
        if (!p.v[li].empty() && p.tex[li])
            layerOf.push_back(at[li]);
    return out.size() - before == layerOf.size() || (why = "the commands and the layers do not pair", false);
}

static bool KitFormat(const DrawCmd& g)
{
    return g.fvf == kKitFvf && g.stride == sizeof(hud2kit::Vertex) && g.prim == 4 && g.idx.empty() && !g.verts.empty();
}

void MatchPasses(const std::vector<hud2state::PassDoc>& docs, const std::vector<DrawCmd>& draws, std::vector<PassAt>& found,
                 std::vector<size_t>& uncovered)
{
    found.clear(), uncovered.clear();
    std::vector<bool> taken(draws.size(), false);
    std::vector<std::vector<std::vector<unsigned char>>> bytes(docs.size());
    for (size_t d = 0; d < docs.size(); ++d)
        for (const hud2state::PassLayer& l : docs[d].layers)
        {
            bytes[d].emplace_back();
            if (!hud2state::BytesOf(l.verts, bytes[d].back()))
                bytes[d].back().clear();
        }
    for (size_t d = 0; d < docs.size(); ++d)
        for (;;) // (again while the pass stands once more: a still pass is written once)
        {
            std::vector<PassAt> at;
            size_t from = 0;
            for (size_t li = 0; li < docs[d].layers.size(); ++li)
            {
                const std::vector<unsigned char>& b = bytes[d][li];
                size_t j = from;
                while (j < draws.size() && (taken[j] || !KitFormat(draws[j]) || b.empty() || draws[j].verts != b))
                    ++j;
                if (j == draws.size())
                {
                    at.clear();
                    break;
                }
                at.push_back({d, li, j});
                from = j + 1;
            }
            if (at.empty())
                break;
            for (const PassAt& a : at)
                taken[a.draw] = true, found.push_back(a);
        }
    for (size_t j = 0; j < draws.size(); ++j)
        if (!taken[j] && KitFormat(draws[j]))
            uncovered.push_back(j);
}

namespace
{
// A native command in the place of a captured draw's vertices [off, off + the command's): a whole layer (a flight record's pass:
// off 0, every vertex) or a page view's slice inside the shell's layer (the rest of that draw stays the game's call, replayed)
struct Swap
{
    size_t draw = 0, off = 0; // the capture's draw, the first byte of its vertices replaced
    DrawCmd cmd;
};

// A page's scenes (`page scene <n> <folder>`, modules\hud\src\pages\page_record.cpp): the scene whose view's slice stands in this
// frame (every non-empty layer of the bench's slice, bit for bit, inside one of the frame's kit draws), its swaps. 0, or the exit.
int SceneSwaps(const std::string& folder, const Capture& cap, bool ssaaOff, std::vector<Swap>& swaps, std::ostringstream& report)
{
    std::vector<std::string> files;
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((folder + "\\*.flpage.json").c_str(), &fd);
        for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileA(h, &fd))
            files.push_back(folder + "\\" + fd.cFileName);
        if (h != INVALID_HANDLE_VALUE)
            FindClose(h);
        std::sort(files.begin(), files.end());
    }
    if (files.empty())
        return report << "no scene (*.flpage.json) at " << folder << "\n", 1;
    int tried = 0, equal = 0;
    for (const std::string& f : files)
    {
        std::string text, list;
        if (!ReadAll(f, text) || !ReadAll(f.substr(0, f.size() - 12) + ".fldl.json", list))
            continue;
        benchpages::Verdict v;
        benchpages::Slice slice;
        benchpages::Replay(text, list, v, nullptr, &slice);
        ++tried;
        if (!v.ok || v.old)
            continue;
        equal += v.differences == 0 && v.exact;
        std::vector<DrawCmd> cmds;
        std::string err;
        if (!Hud2Commands(slice.pass, "hud2.page", ssaaOff, cmds, err))
        {
            report << f << ": " << err << "\n";
            continue;
        }
        std::vector<Swap> found;
        int uvOnly = 0; // layers found by place and colour alone: the texture coordinates differ (another atlas layout)
        for (DrawCmd& c : cmds)
        {
            // the slice's bytes inside a kit draw, at a vertex boundary; failing that, its places and colours (each vertex's
            // first 20 bytes: x, y, z, rhw, colour) with other texture coordinates: drawn with the bench's own atlas, said
            const size_t n = c.verts.size() / c.stride;
            const size_t before = found.size();
            for (int pass = 0; pass < 2 && found.size() == before; ++pass)
                for (size_t j = 0; j < cap.draws.size() && found.size() == before; ++j)
                {
                    const DrawCmd& g = cap.draws[j];
                    if (g.fvf != kKitFvf || g.stride != c.stride || g.verts.size() < c.verts.size())
                        continue;
                    const size_t gn = g.verts.size() / g.stride;
                    for (size_t v0 = 0; v0 + n <= gn && found.size() == before; v0 += 3)
                    {
                        bool same = true;
                        for (size_t k = 0; k < n && same; ++k)
                            same = !memcmp(&g.verts[(v0 + k) * g.stride], &c.verts[k * c.stride], pass ? 20 : c.stride);
                        if (same)
                            found.push_back({j, v0 * g.stride, c}), uvOnly += pass;
                    }
                }
        }
        if (uvOnly)
            report << "  " << uvOnly << " slice layers found by place and colour only: the game's atlas packs its glyphs elsewhere (the "
                   << "shell's characters too); drawn with the bench's own atlas\n";
        if (!cmds.empty() && found.size() == cmds.size())
        {
            report << "scene: " << f.substr(f.find_last_of("\\/") + 1) << " (" << v.page << "; level 1 against its own list: "
                   << (v.differences ? std::to_string(v.differences) + " differences" : v.exact ? "EQUAL bit for bit" : "EQUAL") << ")\n";
            for (const std::string& h : v.holes)
                report << "  hole (the game's, replayed): " << h << "\n";
            swaps = std::move(found);
            return 0;
        }
    }
    report << "NO SCENE of this frame among " << tried << " (" << equal << " equal to their own lists): no scene's slice lies inside the "
           << "frame's draws bit for bit: cannot judge\n";
    return 6;
}

// Recorded kit passes (`hud2 bench passes <n> <folder>`, modules\hud\src\hud2_record.cpp): the passes standing in this frame
// (MatchPasses), each drawn layer swapped for the bench's command. 0; 4 a texture the bench cannot make as the game's; 6 a
// kit-format draw no pass holds, or none at all (cannot judge). `ssaaOff`: the capture's wrapper supersamples (Hud2Commands).
int PassSwaps(const std::string& folder, const Capture& cap, bool ssaaOff, std::vector<Swap>& swaps, std::ostringstream& report)
{
    std::vector<std::string> files;
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((folder + "\\*.flpass.json").c_str(), &fd);
        for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileA(h, &fd))
            files.push_back(folder + "\\" + fd.cFileName);
        if (h != INVALID_HANDLE_VALUE)
            FindClose(h);
        std::sort(files.begin(), files.end());
    }
    std::vector<hud2state::PassDoc> docs;
    std::vector<std::string> names;
    for (const std::string& f : files)
    {
        std::string text, err;
        hud2state::PassDoc d;
        if (!ReadAll(f, text) || !hud2state::ReadAs(text, d, &err))
        {
            report << "  not read: " << f << " (" << err << ")\n";
            continue;
        }
        docs.push_back(std::move(d)), names.push_back(f.substr(f.find_last_of("\\/") + 1));
    }
    if (docs.empty())
        return report << "no pass (*.flpass.json) at " << folder << "\n", 6;
    std::vector<PassAt> found;
    std::vector<size_t> uncovered;
    MatchPasses(docs, cap.draws, found, uncovered);
    std::map<size_t, std::pair<std::vector<DrawCmd>, std::vector<size_t>>> made; // doc -> its commands, each command's layer
    std::map<size_t, std::vector<size_t>> drawsOf;                                // doc -> the capture's draws it stands at
    for (const PassAt& a : found)
    {
        if (!made.count(a.doc))
        {
            std::string why;
            auto& m = made[a.doc];
            if (!PassCommands(docs[a.doc], true, ssaaOff, m.first, m.second, why))
                return report << "DIFFERS: " << names[a.doc] << ": " << why << "\n", 4;
        }
        drawsOf[a.doc].push_back(a.draw);
        const auto& m = made[a.doc];
        const hud2state::PassLayer& l = docs[a.doc].layers[a.layer];
        size_t c = SIZE_MAX;
        for (size_t k = 0; k < m.second.size(); ++k)
            if (m.second[k] == a.layer)
                c = k;
        if (c == SIZE_MAX)
        {
            if (l.tex.set == "image")
                report << "  NOT JUDGED: an image batch of FLvibed's immediate drawer (" << l.count << " vertices) = game draw " << a.draw
                       << ": the game's own call replayed (the image's pixels are its caller's, not rebuilt by the bench)\n";
            else
                report << "  NOT JUDGED: ship outlines (" << l.count << " vertices) = game draw " << a.draw
                       << ": the game's own call replayed (their atlas is the game's bake of its models, npcicons)\n";
            continue;
        }
        DrawCmd cmd = m.first[c];
        if (docs[a.doc].kind == "render")
        {
            // the states render.cpp End does not set are the device's at its call: taken from the game's draw, named (the
            // kit's table, kInheritedRs, holds for the kit's passes; render.cpp's draw after other callers' work, and at the
            // Options screen's button the game's device holds MULTISAMPLEANTIALIAS 0: 326_ "HUD 2 MENUS")
            const DrawCmd& g = cap.draws[a.draw];
            std::string took;
            for (const auto& r : kInheritedRs)
            {
                auto it = g.rs.find(r.first);
                if (it != g.rs.end() && it->second != cmd.rs[r.first])
                    cmd.rs[r.first] = it->second, took += " rs" + std::to_string(r.first) + "=" + std::to_string(it->second);
            }
            for (const auto& t : kInheritedTss0)
            {
                auto it = g.st[0].tss.find(t.first);
                if (it != g.st[0].tss.end() && it->second != cmd.st[0].tss[t.first])
                    cmd.st[0].tss[t.first] = it->second, took += " tss0." + std::to_string(t.first) + "=" + std::to_string(it->second);
            }
            if (!took.empty())
                report << "  " << cmd.tag << ": the device's own states at the game's draw " << a.draw << " (render.cpp sets none of them):" << took << "\n";
        }
        swaps.push_back({a.draw, 0, std::move(cmd)});
    }
    for (const auto& e : drawsOf)
    {
        const hud2state::PassDoc& d = docs[e.first];
        report << "pass: " << names[e.first] << " (" << d.sw << "x" << d.sh << ", text " << d.textPx << " px, " << d.layers.size()
               << " layers) at game draws";
        for (size_t j : e.second)
            report << " " << j;
        report << "\n";
        std::vector<std::string> said;
        for (const hud2state::PassLayer& l : d.layers)
            if (l.tex.font && std::find(said.begin(), said.end(), l.tex.print) == said.end() && (said.push_back(l.tex.print), true))
                report << "  atlas " << fldl::Utf8(l.tex.face) << " " << l.tex.px << " px " << l.tex.weight << " (" << l.tex.w << "x" << l.tex.h
                       << "): the bench's raster EQUAL to the game's (its fingerprint block)\n";
    }
    if (!uncovered.empty())
    {
        report << "NOT COVERED: " << uncovered.size() << " of the frame's kit-format draws are in no recorded pass (draws";
        for (size_t j : uncovered)
            report << " " << j << " (" << cap.draws[j].verts.size() / sizeof(hud2kit::Vertex) << " vertices)";
        report << "): cannot judge the frame whole\n";
        return 6;
    }
    if (swaps.empty())
        return report << "NO PASS of this frame among " << docs.size() << " recorded passes: cannot judge\n", 6;
    return 0;
}

// The picture of a capture's frame with the swaps made, its level 2, the files the pixel check reads: <out> (the picture),
// <out>.elements.txt (`element hud2 draws ...`, numbered as <out>.draws.txt), <out>.draws.txt (the composed list in the capture's
// draw-line format: the game's lines kept, the split and native draws written anew), <out>.others.bmp (every other draw alone
// over FF00FF: the mask), <out>.report.txt
int Finish(int argc, char** argv, const Capture& cap, const std::string& capDir, std::vector<Swap>& swaps, const Wrapper& wr,
           bool useChain, const Chain& chain, int frame, std::string out, std::ostringstream& report)
{
    std::vector<std::string> lines; // the capture's own draw lines, by position
    {
        std::ifstream f(capDir + "\\frame_" + std::to_string(frame) + ".draws.txt");
        for (std::string l; std::getline(f, l);)
            if (l.rfind("draw ", 0) == 0)
                lines.push_back(l);
    }
    int l2bad = 0;
    float maxMove = 0;
    std::vector<DrawCmd> composed, others;
    std::vector<std::string> composedLines;
    std::vector<size_t> mine;
    auto line = [&](const DrawCmd& d) {
        std::ostringstream o;
        o << "draw " << composedLines.size() << " DPUP prim=" << d.prim << " a=" << d.prims << " b=" << d.stride << " c=0 d=0 fvf=0x"
          << std::hex << d.fvf << std::dec << " stride=" << d.stride << " verts=";
        static const char* hx = "0123456789abcdef";
        for (size_t i = 0; i < d.verts.size(); ++i)
        {
            if (i && i % d.stride == 0)
                o << ',';
            o << hx[d.verts[i] >> 4] << hx[d.verts[i] & 15];
        }
        return o.str();
    };
    std::vector<size_t> resolveAt; // positions in `composed` where the game resolved its back buffer (the capture's `resolve` lines)
    for (size_t i = 0; i < cap.draws.size(); ++i)
    {
        if (std::count(cap.resolveBefore.begin(), cap.resolveBefore.end(), i))
            resolveAt.push_back(composed.size());
        const Swap* s = nullptr;
        for (const Swap& w : swaps)
            if (w.draw == i)
                s = &w;
        if (!s)
        {
            std::string l = i < lines.size() ? lines[i] : "";
            const size_t sp = l.find(' ', 5);
            composedLines.push_back("draw " + std::to_string(composedLines.size()) + (sp == std::string::npos ? "" : l.substr(sp)));
            composed.push_back(cap.draws[i]), others.push_back(cap.draws[i]);
            continue;
        }
        const DrawCmd& g = cap.draws[i];
        DrawCmd gameSlice = g; // the game's call cut to the swapped range: what level 2 holds the native command against
        gameSlice.verts.assign(g.verts.begin() + static_cast<std::ptrdiff_t>(s->off),
                               g.verts.begin() + static_cast<std::ptrdiff_t>((std::min)(g.verts.size(), s->off + s->cmd.verts.size())));
        gameSlice.prims = static_cast<u32>(gameSlice.verts.size() / g.stride / 3);
        const std::string d = Hud2Level2(s->cmd, gameSlice, cap.drawTex0[i], wr.filterToAniso, wr.filterToAniso && wr.magToAniso, maxMove);
        const bool whole = s->off == 0 && s->cmd.verts.size() == g.verts.size();
        char where[96];
        sprintf_s(where, whole ? "game draw %zu" : "game draw %zu, vertices %zu..%zu", i, s->off / g.stride,
                  (s->off + s->cmd.verts.size()) / g.stride);
        report << "  L2 " << s->cmd.tag << " = " << where << (d.empty() ? ": EQUAL (vertices bit for bit)" : ": DIFFERS" + d) << "\n";
        l2bad += !d.empty();
        auto part = [&](size_t a, size_t b) { // the game's own call, its vertices [a, b): the shell's part of the layer
            DrawCmd p = g;
            p.verts.assign(g.verts.begin() + static_cast<std::ptrdiff_t>(a), g.verts.begin() + static_cast<std::ptrdiff_t>(b));
            p.prims = static_cast<u32>(p.verts.size() / g.stride / 3);
            composedLines.push_back(line(p));
            composed.push_back(p), others.push_back(p);
        };
        if (s->off > 0)
            part(0, s->off);
        mine.push_back(composedLines.size());
        composedLines.push_back(line(s->cmd));
        composed.push_back(s->cmd);
        if (s->off + s->cmd.verts.size() < g.verts.size())
            part(s->off + s->cmd.verts.size(), g.verts.size());
    }
    report << "level 2: " << (l2bad ? std::to_string(l2bad) + " HUD 2 draws differ" : "every HUD 2 draw EQUAL to the game's") << " ("
           << swaps.size() << " native, " << others.size() << " other draws: the capture's own calls replayed)\n";
    Target tg;
    tg.w = cap.w, tg.h = cap.h, tg.clear = cap.colour;
    const bool cold = Flag(argc, argv, "--cold");
    // the card's first use of a texture (341_): warmed as the game's are (the same draws drawn once, the backdrop filled again)
    // the game's resolves (resolveAt) sent at their places: a `resolve` command, the drawer's CopyRects of a multisampled back
    // buffer into a render target (drawer8.cpp), as FLvibed's render::ResolveBackBuffer before HUD 2's text layers
    auto render = [&](std::vector<DrawCmd> cmds, u32 clear, Result& res, const std::vector<size_t>& marks) {
        tg.clear = clear;
        std::vector<DrawCmd> warm;
        if (!cold)
            WarmUp(cmds, clear, cap.w, cap.h, warm);
        if (!marks.empty())
        {
            std::vector<DrawCmd> marked;
            DrawCmd mark;
            mark.tag = "resolve";
            for (size_t j = 0; j < cmds.size(); ++j)
            {
                if (std::count(marks.begin(), marks.end(), j))
                    marked.push_back(mark);
                marked.push_back(cmds[j]);
            }
            cmds.swap(marked);
        }
        cmds.insert(cmds.begin(), warm.begin(), warm.end());
        return useChain ? RenderChain(tg, cmds, chain, res) : Render(tg, cmds, wr, res);
    };
    report << (cold ? "cold: no warm-up (as `classic replay` draws)\n" : "warmed: the frame's draws drawn once first, the backdrop filled again over them\n");
    Result res, oth;
    report << "the game's resolves of its back buffer sent: " << resolveAt.size() << " (the capture's resolve lines)\n";
    if (!render(composed, cap.colour, res, resolveAt))
        return fprintf(stderr, "flbench classic hud2: %s\n", res.error.c_str()), 5;
    if (out.empty())
        out = capDir + "\\hud2_native_" + std::to_string(frame) + ".bmp";
    // (a picture or its mask not written ends the verb: 5, WriteFrame's line on stderr; never a good exit with no picture)
    if (!WriteFrame(out, res.bgra.data(), res.w, res.h))
        return 5;
    if (render(others, 0xFF00FF, oth, {}) && !WriteFrame(out + ".others.bmp", oth.bgra.data(), oth.w, oth.h))
        return 5;
    report << "device: " << res.device << (useChain ? "; the install's chain (" + chain.how + ")" : "; wrapper " + wr.name) << "; "
           << res.drawn << " drawn, " << res.failed << " failed -> " << out << "\n";
    {
        std::ofstream e(out + ".elements.txt");
        e << "element hud2 draws";
        for (size_t m : mine)
            e << " " << m;
        e << "\n";
        std::ofstream dl(out + ".draws.txt");
        for (const std::string& l : composedLines)
            dl << l << "\n";
    }
    std::ofstream(out + ".report.txt") << report.str();
    fputs(report.str().c_str(), stdout);
    return res.failed || oth.failed ? 5 : l2bad ? 4 : 0;
}
} // namespace

int Hud2Main(int argc, char** argv)
{
    const std::string install = Arg(argc, argv, "--install"), records = Arg(argc, argv, "--records"), capDir = Arg(argc, argv, "--cap");
    const int frame = atoi(Arg(argc, argv, "--frame", "0").c_str());
    const std::string scenes = Arg(argc, argv, "--scenes"), passes = Arg(argc, argv, "--passes");
    if (install.empty() || (records.empty() && scenes.empty() && passes.empty()) || ((!scenes.empty() || !passes.empty()) && capDir.empty()))
        return fprintf(stderr, "flbench classic hud2: --install <game folder> and --records <folder | record> [--cap ...], or --scenes "
                               "<folder> --cap ..., or --passes <folder> --cap ... needed\n"),
               1;
    std::string why;
    {
        std::wstring wi(install.begin(), install.end());
        if (kitlist::Open(kitlist::Source::Install, wi, why))
            return fprintf(stderr, "flbench classic hud2: the install refused: %s\n", why.c_str()), 2;
    }
    const std::vector<std::string> recs = records.empty() ? std::vector<std::string>() : RecordsOf(records);
    if (scenes.empty() && passes.empty() && recs.empty())
        return fprintf(stderr, "flbench classic hud2: no record (*.flstate.json) at %s\n", records.c_str()), 1;
    const bool useChain = !Arg(argc, argv, "--chain").empty();
    const Chain chain = useChain ? ChainOf(Arg(argc, argv, "--chain"), install) : Chain{};
    const Wrapper wr = WrapperOf(install, "");
    std::string out = Arg(argc, argv, "--out");
    std::ostringstream report;
    Result res;

    if (capDir.empty())
    {
        // ---- no capture: one record drawn natively at its size or another
        int W = 0, H = 0;
        const std::string size = Arg(argc, argv, "--size");
        if (!size.empty() && sscanf_s(size.c_str(), "%dx%d", &W, &H) != 2)
            return fprintf(stderr, "flbench classic hud2: --size WxH\n"), 1;
        const std::string path = recs[static_cast<size_t>(frame) < recs.size() ? frame : 0];
        Replayed r;
        if (!ReplayRecord(path, W, H, r))
            return fprintf(stderr, "flbench classic hud2: %s: %s\n", path.c_str(), r.error.c_str()), 5;
        std::vector<DrawCmd> cmds;
        std::string err;
        if ((r.run->underDrawn && !Hud2Commands(r.run->under, "hud2.under", wr.transparencySupersampling, cmds, err)) ||
            !Hud2Commands(r.run->over, "hud2.over", wr.transparencySupersampling, cmds, err))
            return benchreplay::Unbind(), fprintf(stderr, "flbench classic hud2: %s\n", err.c_str()), 5;
        Target tg;
        tg.w = r.run->over.sw, tg.h = r.run->over.sh;
        tg.clear = static_cast<u32>(strtoul(Arg(argc, argv, "--clear", "000000").c_str(), nullptr, 16));
        const size_t drawn = cmds.size();
        if (!Flag(argc, argv, "--cold"))
        {
            std::vector<DrawCmd> warm;
            WarmUp(cmds, tg.clear, tg.w, tg.h, warm);
            cmds.insert(cmds.begin(), warm.begin(), warm.end());
        }
        const bool ok = useChain ? RenderChain(tg, cmds, chain, res) : Render(tg, cmds, wr, res);
        benchreplay::Unbind();
        if (!ok)
            return fprintf(stderr, "flbench classic hud2: %s\n", res.error.c_str()), 5;
        if (out.empty())
            out = path.substr(0, path.size() - 13) + ".native.bmp";
        if (!WriteFrame(out, res.bgra.data(), res.w, res.h))
            return 5; // (WriteFrame named why on stderr)
        report << "classic hud2 " << res.w << "x" << res.h << ": " << path << (r.note.empty() ? "" : "\n" + r.note) << "\n"
               << drawn << " HUD 2 draws (under " << (r.run->underDrawn ? "drawn" : "none") << "), " << res.drawn << " drawn, "
               << res.failed << " failed; " << res.device << (useChain ? "; the install's chain (" + chain.how + ")" : "; wrapper " + wr.name)
               << "\nthe game's interface: not in this picture (no capture); not judged against a game picture\n-> " << out << "\n";
        std::ofstream(out + ".report.txt") << report.str();
        fputs(report.str().c_str(), stdout);
        return res.failed ? 5 : 0;
    }

    // ---- a capture's frame: its record found by the layers' fingerprints, drawn natively in the game's order, checked
    Capture cap;
    if (!ReadCapture(capDir, frame, cap))
        return fprintf(stderr, "flbench classic hud2: %s\n", cap.error.c_str()), 1;
    std::map<std::string, std::vector<size_t>> byHash; // the capture's kit-format draws by their vertices' FNV-1a 64
    for (size_t i = 0; i < cap.draws.size(); ++i)
    {
        const DrawCmd& g = cap.draws[i];
        if (g.fvf == kKitFvf && g.stride == sizeof(hud2kit::Vertex) && g.prim == 4 && g.idx.empty() && !g.verts.empty())
            byHash[Hex64(render::Fnv(g.verts.data(), g.verts.size()))].push_back(i);
    }
    report << "classic hud2 " << cap.w << "x" << cap.h << " frame " << frame << " (" << capDir << "): " << cap.draws.size() << " draws, "
           << byHash.size() << " distinct kit-format draws\n";
    std::vector<Swap> swaps;
    if (!scenes.empty())
    {
        // ---- a page's scene (docked): the view's slice of the shell's pass, found inside the frame's kit draws by its bytes
        const int code = SceneSwaps(scenes, cap, wr.transparencySupersampling, swaps, report);
        if (code)
            return fputs(report.str().c_str(), stdout), code;
        return Finish(argc, argv, cap, capDir, swaps, wr, useChain, chain, frame, out, report);
    }
    if (!passes.empty())
    {
        // ---- recorded kit passes (the skin over the menus and windows, any pass): each drawn layer found by its bytes
        const int code = PassSwaps(passes, cap, wr.transparencySupersampling, swaps, report);
        if (code)
            return fputs(report.str().c_str(), stdout), code;
        return Finish(argc, argv, cap, capDir, swaps, wr, useChain, chain, frame, out, report);
    }
    // the record: every non-empty layer of its passes is one of the capture's draws, the under pass's before the over pass's.
    // The flight capture starts inside the UI pass, after its entry's hooks (tools\test\mptest\flmptest_classicref.h UiMidHook,
    // 0x59E30A): HUD 2's under pass (the target view's backing, drawn at the entry: core\host\router.cpp UiRenderHook) is drawn
    // before it and cleared by its clear, so it is in neither the game's frame nor its draws. A record whose under pass has
    // none of its layers among the frame's draws is matched by its over pass alone, and the bench draws its over pass alone
    // (326_ "PROOFS 3"); an under pass found in part matches nothing (fails closed).
    std::string recPath;
    std::vector<std::pair<std::string, size_t>> layerAt; // "under.shapes" -> capture draw
    int matching = 0;
    bool underOut = false; // the matched record's under pass is not in the capture (drawn before its start)
    for (const std::string& p : recs)
    {
        std::string text, err;
        auto doc = std::make_unique<hud2state::StateDoc>();
        if (!ReadAll(p, text) || !hud2state::Read(text, *doc, &err, nullptr, nullptr))
            continue;
        std::vector<std::pair<std::string, size_t>> at;
        bool all = true;
        size_t last = 0;
        int n = 0;
        bool anyUnder = false, noUnder = true;
        for (const auto& l : doc->list.under)
            if (l.count)
            {
                anyUnder = true;
                if (byHash.count(l.hash))
                    noUnder = false;
            }
        const bool skipUnder = anyUnder && noUnder;
        for (int pass = skipUnder ? 1 : 0; pass < 2 && all; ++pass)
        {
            const auto& layers = pass ? doc->list.over : doc->list.under;
            for (size_t li = 0; li < layers.size() && all; ++li)
            {
                if (!layers[li].count)
                    continue;
                auto it = byHash.find(layers[li].hash);
                size_t j = SIZE_MAX;
                if (it != byHash.end())
                    for (size_t k : it->second)
                        if ((n == 0 || k > last) && cap.draws[k].verts.size() == layers[li].count * sizeof(hud2kit::Vertex))
                        {
                            j = k;
                            break;
                        }
                all = j != SIZE_MAX;
                if (all)
                    at.push_back({std::string(pass ? "over." : "under.") + kLayerNames[li < 6 ? li : 0], j}), last = j, ++n;
            }
        }
        if (all && n)
        {
            if (!matching)
                recPath = p, layerAt = at, underOut = skipUnder;
            ++matching;
        }
    }
    if (!matching)
    {
        report << "NO RECORD of this frame among " << recs.size() << " (no record whose every layer is one of the frame's draws): cannot judge\n";
        fputs(report.str().c_str(), stdout);
        return 6;
    }
    report << "record: " << recPath.substr(recPath.find_last_of("\\/") + 1) << " (" << matching << " of " << recs.size()
           << " records hold this frame's HUD 2 draws: the same pass)\n";
    Replayed r;
    if (!ReplayRecord(recPath, 0, 0, r))
    {
        report << "FAILED: " << r.error << "\n";
        fputs(report.str().c_str(), stdout);
        return 5;
    }
    if (!r.note.empty())
        report << r.note << "\n";
    if (underOut)
        report << "under pass: drawn before the capture's start and cleared by it (flmptest_classicref.h UiMidHook): not in the "
                  "game's frame, not drawn here; the over pass matched alone\n";
    std::vector<DrawCmd> native;
    std::string err;
    if ((r.run->underDrawn && !underOut && !Hud2Commands(r.run->under, "hud2.under", wr.transparencySupersampling, native, err)) ||
        !Hud2Commands(r.run->over, "hud2.over", wr.transparencySupersampling, native, err))
    {
        benchreplay::Unbind();
        report << "FAILED: " << err << "\n";
        fputs(report.str().c_str(), stdout);
        return 5;
    }
    if (native.size() != layerAt.size())
    {
        benchreplay::Unbind();
        report << "FAILED: the bench drew " << native.size() << " HUD 2 draws, the game's record " << layerAt.size() << "\n";
        fputs(report.str().c_str(), stdout);
        return 4;
    }
    for (size_t i = 0; i < native.size(); ++i)
        swaps.push_back({layerAt[i].second, 0, std::move(native[i])});
    benchreplay::Unbind();
    return Finish(argc, argv, cap, capDir, swaps, wr, useChain, chain, frame, out, report);
}
} // namespace classic
