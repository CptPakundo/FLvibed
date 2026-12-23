// The native builder of the classic HUD's art (model.h). File layouts: docs\game\menus.md "Icon meshes" and tools\build\mk3db.py
// (UTF, VMeshRef, VMeshData), Librelancer's readers (research\repos\Librelancer\src\LibreLancer\Utf: VMeshData.cs, the Cmpnd
// Fix joint), the decomp's Shading (MaterialAnimation.cpp FillUvMatrix, Material.cpp bind tables).
#include "model.h"
#include "runtime.h" // (FLPatch's rows of the exe: ReadRuntime, ApplyExeRows)
#include "engmath.h"
#include "texfmt.h"
#include "../safefmt.h"

#include "game/ini.h" // text and binary (BINI) ini files
#include "game/utf.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

namespace classic
{
namespace
{
std::string Lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
    return s;
}
std::wstring Wide(const std::string& s)
{
    std::wstring w(s.size() + 1, L'\0');
    w.resize(static_cast<size_t>(MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, w.data(), static_cast<int>(w.size()))) - 1);
    return w;
}
u32 U32(const std::vector<u8>& b, size_t o) { u32 v = 0; if (o + 4 <= b.size()) memcpy(&v, b.data() + o, 4); return v; }
u16 U16(const std::vector<u8>& b, size_t o) { u16 v = 0; if (o + 2 <= b.size()) memcpy(&v, b.data() + o, 2); return v; }
float F32(const std::vector<u8>& b, size_t o) { float v = 0; if (o + 4 <= b.size()) memcpy(&v, b.data() + o, 4); return v; }
std::string Str(const std::vector<u8>& b)
{
    std::string s(b.begin(), b.end());
    return s.substr(0, s.find('\0'));
}
// the path's components ("\a\b\c" -> a, b, c)
std::vector<std::string> Parts(const std::string& p)
{
    std::vector<std::string> out;
    std::stringstream ss(p);
    std::string x;
    while (std::getline(ss, x, '\\'))
        if (!x.empty())
            out.push_back(x);
    return out;
}

// The TGA kinds utf::DecodeTga leaves (it reads type 2): colour-mapped (1) and run-length coded (9, 10), 8-bit indices into a
// 24 / 32-bit map, or 24 / 32-bit pixels; as A8R8G8B8 rows top-down. The commodity and equipment icons use them (E1, audit
// 332_). How the game uploads these (its format) is not read: a draw with one is native, not proven. And 16-bit pixels run-length
// coded (type 10) with no alpha bit (the descriptor's low nibble 0: X1R5G5B5), each 5-bit channel widened to 8 bits rounded as
// utf::DecodeTga's plain ones are (UIScroll's slider shapes, UITextures.txm; c * 255 / 31 + 0.5: To565 then gives back red and
// blue and the green D3DX's own rounding c * 63 / 31 + 0.5 would, for every c); one with an alpha bit is not read.
bool DecodeTgaMore(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb)
{
    if (d.size() < 18)
        return false;
    const int idLen = d[0], mapType = d[1], type = d[2], mapFirst = d[3] | (d[4] << 8), mapLen = d[5] | (d[6] << 8), mapBits = d[7];
    const int bpp = d[16];
    w = d[12] | (d[13] << 8), h = d[14] | (d[15] << 8);
    const bool mapped = type == 1 || type == 9, rle = type == 9 || type == 10;
    const bool x555 = !mapped && bpp == 16 && (d[17] & 0x0F) == 0;
    if (!(type == 1 || type == 9 || type == 10) || w <= 0 || h <= 0 ||
        (mapped && (mapType != 1 || bpp != 8 || (mapBits != 24 && mapBits != 32))) || (!mapped && bpp != 24 && bpp != 32 && !x555))
        return false;
    size_t at = 18 + static_cast<size_t>(idLen);
    std::vector<u32> map;
    if (mapType == 1)
    {
        const int mb = mapBits / 8;
        if (at + static_cast<size_t>(mapLen) * mb > d.size())
            return false;
        for (int i = 0; i < mapLen; ++i, at += mb)
            map.push_back((mb == 4 ? static_cast<u32>(d[at + 3]) << 24 : 0xFF000000u) | (static_cast<u32>(d[at + 2]) << 16) | (static_cast<u32>(d[at + 1]) << 8) | d[at]);
    }
    const int bytes = mapped ? 1 : bpp / 8;
    auto pixel = [&](size_t o, u32& out)
    {
        if (o + bytes > d.size())
            return false;
        if (mapped)
        {
            const int i = d[o] - mapFirst;
            if (i < 0 || i >= static_cast<int>(map.size()))
                return false;
            out = map[static_cast<size_t>(i)];
        }
        else if (bytes == 2)
        {
            const u32 v = d[o] | (static_cast<u32>(d[o + 1]) << 8);
            out = 0xFF000000u | utf::Widen5(v >> 10) << 16 | utf::Widen5(v >> 5) << 8 | utf::Widen5(v);
        }
        else
            out = (bytes == 4 ? static_cast<u32>(d[o + 3]) << 24 : 0xFF000000u) | (static_cast<u32>(d[o + 2]) << 16) | (static_cast<u32>(d[o + 1]) << 8) | d[o];
        return true;
    };
    std::vector<u32> px(static_cast<size_t>(w) * h);
    for (size_t n = 0; n < px.size();)
    {
        if (!rle)
        {
            if (!pixel(at, px[n++]))
                return false;
            at += bytes;
            continue;
        }
        if (at >= d.size())
            return false;
        const u8 head = d[at++];
        const size_t count = (head & 0x7F) + 1u;
        if (head & 0x80) // a run: one pixel, repeated
        {
            u32 v = 0;
            if (!pixel(at, v))
                return false;
            at += bytes;
            for (size_t k = 0; k < count && n < px.size(); ++k)
                px[n++] = v;
        }
        else
            for (size_t k = 0; k < count && n < px.size(); ++k, at += bytes)
                if (!pixel(at, px[n++]))
                    return false;
    }
    const bool topDown = (d[17] & 0x20) != 0;
    argb.resize(px.size());
    for (int y = 0; y < h; ++y)
        memcpy(&argb[static_cast<size_t>(topDown ? y : h - 1 - y) * w], &px[static_cast<size_t>(y) * w], static_cast<size_t>(w) * 4);
    return true;
}

// A texture library entry's levels: MIP0..MIPn (TGA, in the game's device format: texfmt.h TgaDeviceFormat / To565;
// utf::DecodeTga, else DecodeTgaMore) or MIPS (a DDS file: DXT1..5 with its stored mips)
bool DecodeTexture(const std::map<std::string, std::vector<u8>>& leaves, const std::string& name, Texture& t, std::string& err)
{
    t.id = name;
    auto mips = leaves.find("mips");
    if (mips != leaves.end())
    {
        const auto& d = mips->second;
        if (d.size() < 128 || memcmp(d.data(), "DDS ", 4) != 0)
            return err = name + ": MIPS is not a DDS file", false;
        t.h = U32(d, 12), t.w = U32(d, 16);
        const u32 count = (std::max)(1u, U32(d, 28)), fourcc = U32(d, 84);
        if (fourcc < 0x31545844u || fourcc > 0x35545844u)
            return err = name + ": DDS format not DXT1-5 (not read yet)", false;
        t.format = fourcc;
        size_t at = 128;
        for (u32 l = 0; l < count; ++l)
        {
            const u32 lw = (std::max)(1u, t.w >> l), lh = (std::max)(1u, t.h >> l);
            const size_t n = static_cast<size_t>((lw + 3) / 4) * ((lh + 3) / 4) * (fourcc == 0x31545844u ? 8 : 16);
            if (at + n > d.size())
                break;
            t.levels.emplace_back(d.begin() + at, d.begin() + at + n);
            at += n;
        }
        return !t.levels.empty() || (err = name + ": DDS holds no level", false);
    }
    for (int l = 0;; ++l)
    {
        auto it = leaves.find("mip" + std::to_string(l));
        if (it == leaves.end())
            break;
        int w = 0, h = 0;
        std::vector<u32> argb;
        const bool plain = utf::DecodeTga(it->second, w, h, argb);
        if (!plain && !DecodeTgaMore(it->second, w, h, argb))
            return err = name + ": MIP" + std::to_string(l) + " is a TGA kind not read (types 1, 2, 9, 10 at 8 / 24 / 32 bits are)", false;
        if (l == 0)
        {
            t.w = static_cast<u32>(w), t.h = static_cast<u32>(h);
            t.format = texfmt::TgaDeviceFormat(it->second.data()); // (a level decoded above holds the 18-byte header)
        }
        // rows in the file's order: utf::DecodeTga turned a bottom-up file top-down, the game uploads the rows as stored
        const bool bottomUp = (it->second[17] & 0x20) == 0;
        const size_t px = t.format == texfmt::kR5G6B5 ? 2 : 4;
        std::vector<u8> bytes(argb.size() * px);
        for (int y = 0; y < h; ++y)
        {
            const u32* row = argb.data() + static_cast<size_t>(bottomUp ? h - 1 - y : y) * w;
            u8* out = bytes.data() + static_cast<size_t>(y) * w * px;
            if (px == 4)
                memcpy(out, row, static_cast<size_t>(w) * 4);
            else
                for (int x = 0; x < w; ++x)
                {
                    const u16 v = texfmt::To565(row[x]);
                    out[x * 2] = static_cast<u8>(v), out[x * 2 + 1] = static_cast<u8>(v >> 8);
                }
        }
        t.levels.push_back(std::move(bytes));
    }
    return !t.levels.empty() || (err = name + ": no MIP0 / MIPS", false);
}
// One VMeshData (a .vms library's entry, or a model's own VMeshLibrary: the commodity and equipment icons carry theirs, E1)
// indexed by the model CRC of its name; a vertex format not read here is left out (the draw that needs it names it)
void AddVMeshData(Install& out, const std::string& name, const std::vector<u8>& b)
{
    shipshape::Library l;
    VMesh v;
    v.fvf = l.Open(b) ? l.fvf : 0, v.stride = static_cast<u32>(shipshape::FvfStride(l.fvf)); // (the device reads by the format)
    const size_t vb = static_cast<size_t>(l.vertices) * v.stride;
    if (!v.stride || !l.d || l.vertexAt + vb > b.size())
        return;
    shipshape::Library::Mesh m;
    for (u32 i = 0, running = 0; l.MeshAt(i, m); running += m.indices, ++i)
        v.meshes.push_back({m.material, m.start, m.end, m.indices, running});
    v.idx.resize(l.indices);
    memcpy(v.idx.data(), b.data() + l.indexAt, v.idx.size() * 2);
    v.verts.assign(b.begin() + l.vertexAt, b.begin() + l.vertexAt + vb);
    out.vmeshes[shipshape::ModelCrc(Lower(name))] = std::move(v);
}
} // namespace

bool OpenInstall(const std::string& root, Install& out)
{
    out = Install{};
    out.root = root;
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path data = fs::path(Wide(root)) / L"DATA" / L"INTERFACE";
    if (!fs::is_directory(data, ec))
        return out.error = root + ": no DATA\\INTERFACE (not a Freelancer install)", false;
    // every VMeshLibrary entry of the .vms files under DATA\INTERFACE, by the model CRC of its name
    for (auto it = fs::recursive_directory_iterator(data, ec); it != fs::recursive_directory_iterator(); it.increment(ec))
    {
        if (ec)
            break;
        if (!it->is_regular_file() || Lower(it->path().extension().string()) != ".vms")
            continue;
        for (const utf::Leaf& l : utf::Leaves(it->path().wstring()))
        {
            const auto p = Parts(l.path);
            if (p.size() != 3 || Lower(p[0]) != "vmeshlibrary" || Lower(p[2]) != "vmeshdata")
                continue;
            AddVMeshData(out, p[1], l.data);
        }
    }
    if (out.vmeshes.empty())
        return out.error = root + ": no mesh library under DATA\\INTERFACE", false;
    return true;
}

std::shared_ptr<Model> LoadModel(Install& in, const std::string& rel, std::string& error)
{
    const std::string key = Lower(rel);
    auto found = in.models.find(key);
    if (found != in.models.end())
        return found->second;
    const std::string file = in.root + "\\DATA\\" + rel;
    const auto leaves = utf::Leaves(Wide(file));
    if (leaves.empty())
        return error = "cannot read " + file, nullptr;
    auto m = std::make_shared<Model>();
    m->file = rel;
    // group the leaves: per node folder its leaf values
    std::map<std::string, std::map<std::string, std::vector<u8>>> texLeaves; // texture name -> MIPn / MIPS
    std::map<std::string, MatDef> mats;                                       // material name -> def
    std::map<std::string, std::map<std::string, std::vector<u8>>> animLeaves; // anim name -> MACount / MAFlags / MADeltas
    std::map<std::string, std::map<std::string, std::vector<u8>>> cmpnd;      // Cmpnd\<part> -> Object name / File name / Index
    std::map<std::string, std::vector<u8>> refs;                              // <file node> -> VMeshRef
    std::vector<shipshape::Joint> joints;                                     // Cons\Fix, in the file's order
    for (const utf::Leaf& l : leaves)
    {
        const auto p = Parts(l.path);
        if (p.size() == 3 && Lower(p[0]) == "texture library")
            texLeaves[Lower(p[1])][Lower(p[2])] = l.data;
        else if (p.size() == 3 && Lower(p[0]) == "material library")
        {
            MatDef& d = mats[p[1]];
            d.name = p[1];
            const std::string k = Lower(p[2]);
            if (k == "type")
                d.type = Str(l.data);
            else if (k == "dt_name")
                d.dt = Str(l.data);
            else if (k == "dt_flags")
                d.dtFlags = U32(l.data, 0);
            else if (k == "dc" && l.data.size() >= 12)
                d.hasDc = true, d.dc[0] = F32(l.data, 0), d.dc[1] = F32(l.data, 4), d.dc[2] = F32(l.data, 8);
            else if (k == "oc" && l.data.size() >= 4)
                d.hasOc = true, d.oc = F32(l.data, 0);
        }
        else if (p.size() == 3 && Lower(p[0]) == "materialanim")
            animLeaves[Lower(p[1])][Lower(p[2])] = l.data;
        else if (p.size() == 3 && Lower(p[0]) == "cmpnd" && Lower(p[1]) != "cons")
            cmpnd[p[1]][Lower(p[2])] = l.data;
        else if (p.size() == 3 && Lower(p[0]) == "cmpnd" && Lower(p[1]) == "cons")
        {
            if (Lower(p[2]) == "fix")
                joints = shipshape::ReadJoints("fix", l.data);
            else // its libraries still count for the session; drawing it is refused
                m->problem = rel + ": joint kind Cons\\" + p[2] + " not read yet";
        }
        else if (p.size() == 3 && Lower(p[1]) == "vmeshpart" && Lower(p[2]) == "vmeshref")
            refs[Lower(p[0])] = l.data;
        // a part's mesh one level down, <file>\MultiLevel\Level0\VMeshPart\VMeshRef (HD Edition's view frames: hud_shipinfo.cmp and
        // hud_target.cmp's *_lod1 parts, Switch2 0, 1e7 - one level, always drawn; their worlds and order measured against the
        // game's draws, lane classicholes6 scratch\handoff_unit18f.md). A model with a level past Level0 is refused by name: which
        // level the engine draws (its Switch2 distances against the camera) is not read
        else if (p.size() >= 3 && Lower(p[1]) == "multilevel" && Lower(p[2]).rfind("level", 0) == 0 && Lower(p[2]) != "level0")
            m->problem = rel + ": " + p[0] + "\\MultiLevel\\" + p[2] + " (only Level0 is read: the engine's choice of level not read)";
        else if (p.size() == 5 && Lower(p[1]) == "multilevel" && Lower(p[3]) == "vmeshpart" && Lower(p[4]) == "vmeshref")
            refs[Lower(p[0])] = l.data;
        else if (!p.empty() && Lower(p[0]) == "multilevel") // (a .3db's levels at its root: none drawn in a walk, not read)
            m->problem = rel + ": MultiLevel at its root (a .3db's levels) not read";
        else if (p.size() == 2 && Lower(p[0]) == "vmeshpart" && Lower(p[1]) == "vmeshref")
            refs[""] = l.data;
        else if (p.size() == 3 && Lower(p[0]) == "vmeshlibrary" && Lower(p[2]) == "vmeshdata") // (the model's own mesh library)
            AddVMeshData(in, p[1], l.data);
    }
    for (auto& a : animLeaves)
    {
        MatAnim ma;
        ma.flags = U32(a.second["maflags"], 0);
        const auto& d = a.second["madeltas"];
        for (size_t o = 0; o + 20 <= d.size(); o += 20)
            ma.deltas.push_back({F32(d, o), F32(d, o + 4), F32(d, o + 8), F32(d, o + 12), F32(d, o + 16)});
        ma.keys = !a.second["makeys"].empty(); // (not read yet: a draw with it is refused)
        m->anims[a.first] = ma;
    }
    for (auto& t : texLeaves)
    {
        // a texture not decoded stays as a name with no level (its id says why): it still holds its name in the session
        auto tex = std::make_shared<Texture>();
        std::string err;
        if (!DecodeTexture(t.second, t.first, *tex, err))
            tex->levels.clear(), tex->id = rel + ": " + err;
        m->textures[t.first] = tex;
    }
    for (auto& d : mats)
    {
        auto an = m->anims.find(Lower(d.first));
        d.second.anim = an != m->anims.end() ? &an->second : nullptr;
        m->materials[shipshape::ModelCrc(Lower(d.first))] = d.second;
    }
    // the parts: a .3db is one part (Root); a .cmp lists them in Cmpnd with an Index and a joint each
    if (cmpnd.empty())
    {
        PartDef root;
        root.name = "Root";
        if (refs.count(""))
            root.hasRef = shipshape::ReadRef(refs[""], root.ref);
        m->parts.push_back(root);
    }
    else
    {
        std::map<std::string, PartDef> byName;
        for (auto& c : cmpnd)
        {
            PartDef part;
            part.name = Str(c.second["object name"]);
            part.index = static_cast<int>(U32(c.second["index"], 0));
            const std::string fileNode = Lower(Str(c.second["file name"]));
            if (refs.count(fileNode))
                part.hasRef = shipshape::ReadRef(refs[fileNode], part.ref);
            byName[Lower(part.name)] = part;
        }
        // each part's joints from the root down, as the engine holds them (FTransform: the file's 3 x 3, then the origin)
        std::map<std::string, std::pair<std::string, std::array<float, 12>>> joint; // child -> its parent, its place on it
        for (const shipshape::Joint& f : joints)
        {
            auto& j = joint[Lower(f.child)];
            j.first = Lower(f.parent);
            memcpy(j.second.data(), f.turn, sizeof f.turn), memcpy(j.second.data() + 9, f.origin, sizeof f.origin);
        }
        for (auto& b : byName)
        {
            auto at = joint.find(b.first);
            for (int guard = 0; guard < 32 && at != joint.end(); ++guard, at = joint.find(at->second.first))
                b.second.chain.insert(b.second.chain.begin(), at->second.second);
        }
        // the draw order: the root part (no joint), then its joints' children depth first, each node's children in Cons\Fix's order.
        // Measured, not read from the engine: in every .cmp of HDE's, UP's and VAN's DATA\INTERFACE this order, Fix's own and
        // Index's agree but in hud_shipinfo.cmp / hud_target.cmp (and their _adv_wide_hud_darkhud twins), whose *_lod1 parts under
        // root_second carry Index 6..9 while the game draws them last (lane classicholes6 scratch\handoff_unit18f.md; the walk's
        // frame_2.draws.txt draws 160-163, 175-178). A part no joint reaches follows in Index order
        std::vector<PartDef> rest;
        for (auto& b : byName)
            rest.push_back(b.second);
        std::sort(rest.begin(), rest.end(), [](const PartDef& a, const PartDef& b) { return a.index < b.index; });
        std::set<std::string> placed;
        std::function<void(const std::string&)> visit = [&](const std::string& node) {
            if (!byName.count(node) || !placed.insert(node).second)
                return;
            m->parts.push_back(byName[node]);
            for (const shipshape::Joint& f : joints)
                if (const std::string c = Lower(f.child); joint[c].first == node)
                    visit(c);
        };
        for (const PartDef& p : rest) // (the roots: parts no joint names as a child, in Index order)
            if (!joint.count(Lower(p.name)))
                visit(Lower(p.name));
        for (const PartDef& p : rest)
            if (!placed.count(Lower(p.name)))
                placed.insert(Lower(p.name)), m->parts.push_back(p);
    }
    in.models[key] = m;
    return m;
}

namespace
{
// The session's material animation library (Shading's MatAnimLibrary, one per game, keyed by the name's CRC - GetCRC32
// lowercases: by the lower-case name here) and how a material takes one, read in the material loader 0x41AA50 (MaterialLib::
// Load: after the file's materials it calls MatAnimLibrary vt+0xC LoadAnimationGroup, then, for a group, MaterialLibrary
// vt+0x2C ApplyVerifyGroup and vt+0x30 ResolveTextures) and the decomp (research\repos\Freelancer-Decomp src\Shading
// MaterialAnimation.cpp, Material.cpp, MaterialLibrary.cpp; src\flmaterials\MaterialImpl.cpp):
//   - a load stores each MaterialAnim of the file by name, a later file's replacing the one held (LoadAnimationGroup ->
//     StoreData); the deletion of the file's group erases each name the file brought, whoever's data it holds by then
//     (UnloadAnimationGroup), and a material bound to it keeps its instance
//   - the group's every member, a name the library already held included (load_library 0x6ECC890 adds it to the new group),
//     is verified again: Shading's DcDt family (IsSinglePassPropertySchemaFamily) releases its animation and takes the
//     library's of its own name, a miss leaving none (ApplyVerifyMatAnim 0x6EBD810); flmaterials' HUDAnimMaterial takes the
//     library's only while it holds none (ResolveTextures' tail, FUN_066FFF80; its HUDAnimConfig option on, as the captures
//     show it); another class takes none. A material made by a load with no group (r=-1) is never verified: none.
// So HD Edition's view frames animate: hud_shipinfo.cmp's *_lod1 materials (Material #1075020901172730,
// HUD_edgepulse020901172730) have no MaterialAnim of their names in their own file; hud_target.cmp, loaded after it, holds
// both names and both animations, and its group's verify binds them for both panels (docs\game\rendering.md).
struct AnimBinder
{
    std::vector<texfmt::MapRule> map; // the install's [MaterialMap]: the class each name was made as
    std::map<std::string, const MatAnim*> lib;
    std::map<long, std::vector<std::string>> groups; // a group -> the animation names its file brought
    int stored = 0;
    explicit AnimBinder(const std::string& root)
    {
        InstallStates st;
        ReadInstallStates(root, st); // (no dacom.ini: no rule, every class its type)
        map = st.materialMap;
    }
    void Store(const Model& m, long group)
    {
        for (const auto& a : m.anims)
        {
            lib[a.first] = &a.second, ++stored;
            if (group >= 0)
                groups[group].push_back(a.first);
        }
    }
    void Erase(long group)
    {
        auto g = groups.find(group);
        if (g == groups.end())
            return;
        for (const std::string& n : g->second)
            lib.erase(n);
        groups.erase(g);
    }
    void Verify(MatDef& d) const
    {
        static const char* const kShading[] = {"dcdt", "dcdtec", "dcdtocot", "dcdtecocot", "dcdttwo", "dcdtectwo", "dcdtocottwo", "dcdtecocottwo"};
        const std::string cls = Lower(texfmt::RemapType(map, Lower(d.name), d.type));
        auto it = lib.find(Lower(d.name));
        const MatAnim* found = it != lib.end() ? it->second : nullptr;
        if (cls == "hudanimmaterial")
        {
            if (!d.anim)
                d.anim = found;
            return;
        }
        for (const char* s : kShading)
            if (cls == s)
                return void(d.anim = found);
        d.anim = nullptr;
    }
};
// The names whose session animation is not their own file's (another file's, or none where the file has one): the report's
// line, so a binding the session made is seen
std::string AnimReport(const Install& in, const AnimBinder& b)
{
    int bound = 0;
    std::string other;
    for (const auto& s : in.sessionMats)
    {
        const MatDef& d = s.second.first;
        bound += d.anim ? 1 : 0;
        auto own = s.second.second->anims.find(Lower(d.name));
        const MatAnim* mine = own != s.second.second->anims.end() ? &own->second : nullptr;
        if (d.anim != mine)
            other += (other.empty() ? "" : ", ") + d.name + (d.anim ? " (another file's)" : " (none)");
    }
    return "session: animations " + std::to_string(b.lib.size()) + " held (" + std::to_string(b.stored) + " stored), " +
           std::to_string(bound) + " materials animated; not their own file's: " + (other.empty() ? "none" : other) + "\n";
}
} // namespace

const MatDef* ResolveMaterial(const Install& in, const Model& model, u32 crc, const Model** owner)
{
    if (auto s = in.sessionMats.find(crc); s != in.sessionMats.end())
        return (owner ? *owner = s->second.second.get() : nullptr), &s->second.first;
    if (auto m = model.materials.find(crc); m != model.materials.end())
        return (owner ? *owner = &model : nullptr), &m->second;
    return nullptr;
}

std::vector<u32> MaterialsOf(const Install& in, const Model& model)
{
    std::vector<u32> out;
    for (const PartDef& part : model.parts)
    {
        auto lib = part.hasRef ? in.vmeshes.find(part.ref.library) : in.vmeshes.end();
        if (lib == in.vmeshes.end())
            continue;
        for (u32 mi = part.ref.firstMesh; mi < static_cast<u32>(part.ref.firstMesh) + part.ref.meshes && mi < lib->second.meshes.size(); ++mi)
            if (std::find(out.begin(), out.end(), lib->second.meshes[mi].material) == out.end())
                out.push_back(lib->second.meshes[mi].material);
    }
    return out;
}

void LoadSession(Install& in, const std::vector<std::string>& order, std::string& report)
{
    int ok = 0;
    AnimBinder anims(in.root);
    for (const std::string& file : order)
    {
        std::string err;
        auto m = LoadModel(in, file, err);
        if (!m)
        {
            report += "  session: " + err + " (skipped)\n";
            continue;
        }
        ++ok;
        for (const auto& mt : m->materials)
            if (in.sessionMats.emplace(mt.first, std::make_pair(mt.second, m)).second)
                in.sessionMats[mt.first].first.anim = nullptr; // (made: none until verified)
        for (const auto& t : m->textures)
            in.sessionTex.emplace(t.first, t.second);
        // the file's names are its group (held ones included): stored, then verified (AnimBinder)
        anims.Store(*m, -1);
        for (const auto& mt : m->materials)
            anims.Verify(in.sessionMats[mt.first].first);
    }
    report += "session: " + std::to_string(ok) + " of " + std::to_string(order.size()) + " loaded models, " +
              std::to_string(in.sessionMats.size()) + " materials, " + std::to_string(in.sessionTex.size()) + " textures\n";
    report += AnimReport(in, anims);
}

bool LoadSessionLog(Install& in, const std::string& logPath, int frame, std::string& report)
{
    std::ifstream f(logPath);
    if (!f)
        return false;
    struct Held
    {
        MatDef def;
        std::shared_ptr<Model> model;
        int count = 0;
    };
    std::map<u32, Held> lib;
    std::map<long, std::vector<u32>> groups;
    // the animation library beside it (AnimBinder). Not replayed: an `ask` with no load after it - the engine held the
    // archetype (MeshLoad 0x59EC80 returns at Engine vt+0x44, no material call) or 0x41AA50 found the file in its own cache
    // (that branch verifies the file's group again); the log does not tell the two apart
    AnimBinder anims(in.root);
    // The texture library beside it (audit 335_ "E2 part 5"): the game loads a model's textures as a group with its
    // materials and frees both together (decomp client_cliobj.cpp LoadMaterialTextures / DestroyMaterialEntryResources:
    // TextureLib LoadTextureGroup, then GarbageCollect before MaterialLib DeleteGroup). A name's first load stays while any
    // group holds it (TextureLibrary.cpp LoadTextureRecord: an existing CRC is reused; CreatePlaybackGroup adds a reference per
    // group; GarbageCollect releases the group's and destroys what nothing holds). So the same name from a later file (the
    // inventory's question.tga after the nav map's, both freed and loaded again) is the later file's bytes once the first
    // holder's group is gone.
    struct HeldTex
    {
        std::shared_ptr<Texture> tex;
        int count = 0;
    };
    std::map<std::string, HeldTex> texLib;
    std::map<long, std::vector<std::string>> texGroups;
    std::set<std::string> texSeen;
    int loads = 0, deletes = 0, unnamed = 0, unread = 0, swaps = 0;
    in.swaps.clear();
    std::string line;
    while (std::getline(f, line))
    {
        if (line == "frame " + std::to_string(frame))
            break;
        long group = -2;
        if (line.rfind("load ", 0) == 0)
        {
            const size_t g = line.find(" group="), fi = line.find(" file=");
            if (g == std::string::npos || fi == std::string::npos)
                continue;
            group = strtol(line.c_str() + g + 7, nullptr, 10);
            std::string file = line.substr(fi + 6);
            file = file.substr(0, file.find(" ["));
            ++loads;
            if (file == "?")
            {
                ++unnamed;
                continue;
            }
            std::string err;
            auto m = LoadModel(in, file, err);
            if (!m)
            {
                ++unread;
                report += "  session: " + err + " (its materials unknown)\n";
                continue;
            }
            for (const auto& mt : m->materials)
            {
                auto it = lib.find(mt.first);
                if (it == lib.end())
                {
                    it = lib.emplace(mt.first, Held{mt.second, m, 1}).first; // made: count 1 (Shading 0x6ECC42D..)
                    it->second.def.anim = nullptr;                          // (no animation until verified)
                }
                else if (group < 0)
                    continue; // held, no group: nothing changes
                if (group >= 0)
                    ++it->second.count, groups[group].push_back(mt.first);
            }
            // the file's animations stored, then its group verified (0x41AA50; group 0 verifies every name: 0x6ECCE90)
            anims.Store(*m, group);
            if (group > 0)
                for (u32 crc : groups[group])
                    if (auto it = lib.find(crc); it != lib.end())
                        anims.Verify(it->second.def);
            if (group == 0)
                for (auto& h : lib)
                    anims.Verify(h.second.def);
            if (group >= 0) // (an ungrouped load is a failed one in the walks: r=-1)
                for (const auto& t : m->textures)
                {
                    HeldTex& h = texLib[t.first];
                    if (!h.tex)
                        h.tex = t.second; // the first load of the name
                    ++h.count, texGroups[group].push_back(t.first), texSeen.insert(t.first);
                }
        }
        else if (line.rfind("delete ", 0) == 0)
        {
            const size_t g = line.find(" group=");
            if (g == std::string::npos)
                continue;
            group = strtol(line.c_str() + g + 7, nullptr, 10);
            ++deletes;
            anims.Erase(group); // (its file's UnloadAnimationGroup)
            if (auto tg = texGroups.find(group); tg != texGroups.end()) // the paired texture group's GarbageCollect
            {
                for (const std::string& name : tg->second)
                    if (auto it = texLib.find(name); it != texLib.end() && --it->second.count <= 0)
                        texLib.erase(it);
                texGroups.erase(tg);
            }
            if (group == 0) // every name held once or less goes (0x6ECCCF0's group-0 branch)
            {
                for (auto it = lib.begin(); it != lib.end();)
                    it = it->second.count < 2 ? lib.erase(it) : std::next(it);
                continue;
            }
            auto gi = groups.find(group);
            if (gi == groups.end())
                continue;
            for (u32 crc : gi->second)
            {
                auto it = lib.find(crc);
                if (it == lib.end())
                    continue;
                if (it->second.count > 1 && --it->second.count > 1)
                    continue;
                lib.erase(it);
            }
            groups.erase(gi);
        }
        else if (line.rfind("swap ", 0) == 0)
        {
            // swap <n> material=<name>|texture=<name>|file=<path>   (flmptest_classicref.h SwapHook)
            const size_t m = line.find(" material="), t = line.find("|texture="), fi = line.find("|file=");
            if (m == std::string::npos || t == std::string::npos || fi == std::string::npos || !(m < t && t < fi))
                continue;
            in.swaps[Lower(line.substr(m + 10, t - m - 10))] = {line.substr(t + 9, fi - t - 9), line.substr(fi + 6)};
            ++swaps;
        }
    }
    if (swaps)
        report += "session: " + std::to_string(swaps) + " material texture swap(s) (SwappedMaterial), " +
                  std::to_string(in.swaps.size()) + " material(s) swapped at this frame\n";
    if (!loads)
        return false;
    in.sessionMats.clear();
    for (const auto& h : lib)
        in.sessionMats.emplace(h.first, std::make_pair(h.second.def, h.second.model));
    // the textures the replay held at this frame replace loads.txt's first loads; a name the replay saw and freed is dropped
    // (the drawn model's own library then gives it); names only other loaders brought keep their first load
    int texHeld = 0;
    for (const std::string& name : texSeen)
        if (auto h = texLib.find(name); h != texLib.end())
            in.sessionTex[name] = h->second.tex, ++texHeld;
        else
            in.sessionTex.erase(name);
    report += "session: material library replayed from " + logPath + " up to frame " + std::to_string(frame) + ": " +
              std::to_string(loads) + " loads (" + std::to_string(unnamed) + " by other loaders than 0x59EC80: their names unknown, " +
              std::to_string(unread) + " unread), " + std::to_string(deletes) + " deletions; " + std::to_string(in.sessionMats.size()) +
              " names held; textures " + std::to_string(texHeld) + " held of " + std::to_string(texSeen.size()) + " named\n";
    report += AnimReport(in, anims);
    return true;
}

namespace
{
std::map<std::string, std::string>& CodeExes() // lower-case install root -> the decrypted stand-in
{
    static std::map<std::string, std::string> m;
    return m;
}
std::vector<u8> FileBytes(const std::string& path)
{
    std::ifstream f(Wide(path), std::ios::binary);
    return f ? std::vector<u8>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()) : std::vector<u8>();
}
// The PE header's link timestamp and its sections (name, virtual address, virtual size), "" when not a PE file
std::string PeShape(const std::vector<u8>& b, bool& safeDisc)
{
    safeDisc = false;
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z')
        return "";
    const u32 pe = U32(b, 0x3C);
    if (pe + 0xF8 > b.size() || U32(b, pe) != 0x00004550)
        return "";
    const u16 sections = U16(b, pe + 6), optSize = U16(b, pe + 20);
    char t[80];
    sprintf_s(t, "link %08X", U32(b, pe + 8));
    std::string s = t;
    for (u16 i = 0; i < sections; ++i)
    {
        const size_t at = pe + 24 + optSize + static_cast<size_t>(i) * 40;
        if (at + 40 > b.size())
            return "";
        const std::string name(reinterpret_cast<const char*>(&b[at]), strnlen(reinterpret_cast<const char*>(&b[at]), 8));
        if (Lower(name).rfind("stxt", 0) == 0)
            safeDisc = true;
        sprintf_s(t, "; %08X+%X", U32(b, at + 12), U32(b, at + 8));
        s += t;
    }
    return s;
}
} // namespace

std::string ExeFile(const std::string& root)
{
    auto it = CodeExes().find(Lower(root));
    return it != CodeExes().end() ? it->second : root + "\\EXE\\Freelancer.exe";
}

bool ExeEncrypted(const std::string& exePath)
{
    bool sd = false;
    PeShape(FileBytes(exePath), sd);
    return sd;
}

bool SetCodeExe(const std::string& root, const std::string& exePath, std::string& why)
{
    bool sdOwn = false, sdStand = false;
    // compared: the first three sections' addresses and sizes (.text, .rdata, .data); not the names, which a decrypting tool
    // may change, nor the link stamp it may rewrite (the CD's 3E401B79, its decrypted copy's 00534D69), nor .rsrc and
    // SafeDisc's own sections after them
    auto core = [](const std::string& shape) {
        const size_t first = shape.find(';');
        size_t at = first;
        for (int n = 0; n < 3 && at != std::string::npos; ++n)
            at = shape.find(';', at + 1);
        return first == std::string::npos ? shape : shape.substr(first + 1, at == std::string::npos ? std::string::npos : at - first - 1);
    };
    const std::string own = PeShape(FileBytes(root + "\\EXE\\Freelancer.exe"), sdOwn), stand = PeShape(FileBytes(exePath), sdStand);
    if (own.empty() || stand.empty())
        return why = (own.empty() ? root + "\\EXE\\Freelancer.exe" : exePath) + ": not a PE file", false;
    if (sdStand)
        return why = exePath + ": encrypted itself (SafeDisc sections)", false;
    if (core(own) != core(stand))
        return why = "not the same build: " + core(own) + " / stand-in " + core(stand), false;
    CodeExes()[Lower(root)] = exePath;
    why = "the code read from " + exePath + " (the same build: " + core(own) + ")";
    return true;
}

bool ExeDword(const std::string& root, u32 va, u32& value)
{
    // (one read per install, exe and process) the exe as the running game holds it: its file, then FLPatch's Freelancer.exe rows
    // of EXE\patches.ini when the install loads FLPatch (runtime.cpp: written in its DllMain at DACOM's load, before the game
    // reads any value read here)
    static std::map<std::string, std::vector<u8>> files;
    const std::string path = ExeFile(root), key = Lower(root) + "|" + path;
    if (!files.count(key))
    {
        std::vector<u8> img = FileBytes(path);
        bool encrypted = false;
        if (!PeShape(img, encrypted).empty() && !encrypted && ReadRuntime(root).flpatch)
            ApplyExeRows(ReadRuntime(root).patches, img, nullptr);
        files[key] = std::move(img);
    }
    const std::vector<u8>& b = files[key];
    bool sd = false;
    if (PeShape(b, sd).empty() || sd)
        return false; // (SafeDisc: ciphertext on disk, never read as code or data)
    const u32 pe = U32(b, 0x3C);
    if (pe + 0xF8 > b.size() || U32(b, pe) != 0x00004550)
        return false;
    const u16 sections = U16(b, pe + 6), optSize = U16(b, pe + 20);
    const u32 imageBase = U32(b, pe + 24 + 28);
    for (u16 i = 0; i < sections; ++i)
    {
        const size_t s = pe + 24 + optSize + static_cast<size_t>(i) * 40;
        const u32 vsize = U32(b, s + 8), vaddr = U32(b, s + 12), rawSize = U32(b, s + 16), rawPtr = U32(b, s + 20);
        const u32 rva = va - imageBase;
        if (rva >= vaddr && rva + 4 <= vaddr + (std::max)(vsize, rawSize))
        {
            if (rva + 4 > vaddr + rawSize) // uninitialised data: zero in the file
                return value = 0, true;
            value = U32(b, rawPtr + (rva - vaddr));
            return true;
        }
    }
    return false;
}

bool ReadInstallStates(const std::string& root, InstallStates& out)
{
    out = InstallStates{};
    std::ifstream dac(Wide(root + "\\EXE\\dacom.ini"));
    if (!dac)
        return out.how = root + "\\EXE\\dacom.ini missing", false;
    std::string line;
    bool inRp = false, inMap = false;
    const std::map<std::string, int> names = {{"alphatestenable", 15}, {"alphafunc", 25}, {"alpharef", 24}, {"zfunc", 23}};
    while (std::getline(dac, line))
    {
        const std::string l = Lower(line.substr(0, line.find(';')));
        if (l.find('[') != std::string::npos && l.find('=') == std::string::npos)
        {
            inRp = l.find("[renderpipeline]") != std::string::npos;
            inMap = l.find("[materialmap]") != std::string::npos;
            continue;
        }
        if (inMap)
        {
            // as written (a type pattern and a class keep their case); the bench draws a class it knows or refuses it
            texfmt::MapRule rule;
            if (texfmt::ParseMapLine(line, rule))
                out.materialMap.push_back(std::move(rule));
            continue;
        }
        const size_t eq = l.find('=');
        if (!inRp || eq == std::string::npos)
            continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        k.erase(k.find_last_not_of(" \t") + 1), k.erase(0, k.find_first_not_of(" \t"));
        v.erase(v.find_last_not_of(" \t\r") + 1), v.erase(0, v.find_first_not_of(" \t"));
        auto it = names.find(k);
        if (it != names.end())
            out.rs[it->second] = v == "true" ? 1u : v == "false" ? 0u : static_cast<u32>(strtoul(v.c_str(), nullptr, 0));
    }
    if (!ExeDword(root, 0x610860, out.stage0Mip))
        return out.how = root + "\\EXE\\Freelancer.exe: no data at 0x610860 (the stage-0 mip filter)", false;
    if (out.stage0Mip > 3)
        return out.how = "Freelancer.exe [0x610860] = " + std::to_string(out.stage0Mip) + ": not a mip filter (another exe?)", false;
    char b[200];
    sprintf_s(b, "dacom.ini [RenderPipeline]: %zu states, [MaterialMap] %zu rules; stage-0 mip filter %u (Freelancer.exe [0x610860])",
              out.rs.size(), out.materialMap.size(), out.stage0Mip);
    out.how = b;
    return true;
}

bool InterfaceProjection(const std::string& root, int w, int h, std::array<float, 16>& proj, std::string& how)
{
    // [WinCamera] fovx (the last one: text, or vanilla 1.1's binary BINI through core\game\ini.cpp)
    double fovx = 0;
    for (const ini::Section& s : ini::Read(root + "\\DATA\\cameras.ini"))
        if (s.type == "wincamera")
            for (const auto& kv : s.kv)
                if (kv.first == "fovx")
                    fovx = atof(kv.second.c_str());
    std::string line;
    if (fovx <= 0)
        return how = root + "\\DATA\\cameras.ini: no [WinCamera] fovx", false;
    // jflp.dll among dacom.ini's [Libraries]
    std::ifstream dac(Wide(root + "\\EXE\\dacom.ini"));
    bool inLib = false, jflp = false;
    while (std::getline(dac, line))
    {
        const std::string l = Lower(line.substr(0, line.find(';')));
        if (l.find('[') != std::string::npos)
            inLib = l.find("[libraries]") != std::string::npos;
        else if (inLib && l.find("jflp.dll") != std::string::npos)
            jflp = true;
    }
    // the camera's vertical half-angle: jflp.dll keeps the 4:3 one (the horizontal fitted to the screen), vanilla keeps the
    // horizontal fovx / 2 and the vertical follows the screen's ratio; both give the UI camera's +0x9C the game holds
    // (21.092247 at every size with jflp: the proof walks' camera lines)
    const float aspect = static_cast<float>(w) / static_cast<float>(h);
    const double PI = 3.14159265358979; // jflp.c's own
    const double half = static_cast<float>(fovx * 0.5) * PI / 180;
    const float vertical = static_cast<float>(atan(tan(half) / (jflp ? 4.0 / 3.0 : static_cast<double>(aspect))) * 180 / PI);
    PerspectiveOf(vertical, aspect, proj);
    char b[200];
    sprintf_s(b, "WinCamera fovx %.3f, vertical half-angle %.6f deg (%s), aspect %.6f", fovx, vertical, jflp ? "jflp.dll's fit" : "no fit: vanilla",
              aspect);
    how = b;
    return true;
}

void PerspectiveOf(float vertical, float aspect, std::array<float, 16>& proj, float zn, float zf)
{
    // rp8.dll's set_perspective (Pipeline vt+0x94, decomp src\RP8\RP8.cpp FDirectX8::SetPerspective), called by the exe's
    // 0x422820 with the camera's vertical half-angle (+0x9C), its ratio (+0xA0) and its clip planes (+0xA4, +0xA8: the UI
    // camera's 0.1, 1000, 0x59D5A0; a 3D view's camera 3, 250000): cot rounded to a float from double, [0] = cot / aspect in
    // double; the depth terms in floats, 1 / (far - near) first (measured: the game's [10] 1.0000999 and [14] -0.100009993 are
    // the float products; the decomp's doubles give 1.00010002 / -0.100010008; the views' 1.00001204 / -3.00003624 the same)
    const float cot = static_cast<float>(1.0 / tan(3.141592653589793 / 180.0 * static_cast<double>(vertical)));
    const float inv = 1.0f / (zf - zn);
    proj = {};
    proj[0] = static_cast<float>(static_cast<double>(cot) / static_cast<double>(aspect));
    proj[5] = cot;
    proj[10] = zf * inv;
    proj[11] = 1;
    proj[14] = -zf * zn * inv;
}

bool LoadWirePart(Install& in, const std::string& file, const std::vector<u8>& header, WirePoints& out, std::string& why)
{
    out = WirePoints{};
    if (header.size() != 16)
        return why = "the part's VWireData header not logged (16 bytes)", false;
    // DATA-relative: the text after the last "\data\" of an engine path, else the path as given
    std::string rel = file;
    std::replace(rel.begin(), rel.end(), '/', '\\');
    const std::string low = Lower(rel);
    if (low.rfind("data\\", 0) == 0)
        rel = rel.substr(5);
    else if (const size_t d = low.rfind("\\data\\"); d != std::string::npos)
        rel = rel.substr(d + 6);
    if (rel.empty())
        return why = "no model file named", false;
    Install::WireFile& wf = in.wireFiles[Lower(rel)];
    const std::string path = in.root + "\\DATA\\" + rel;
    if (!wf.read)
    {
        for (const utf::Leaf& l : utf::Leaves(Wide(path)))
        {
            const auto p = Parts(l.path);
            if (p.size() == 3 && Lower(p[0]) == "vmeshlibrary" && Lower(p[2]) == "vmeshdata")
                wf.vmesh.emplace(shipshape::ModelCrc(Lower(p[1])), l.data); // (the first of two of one name: shipshape.cpp ReadModel)
            else if (!p.empty() && Lower(p.back()) == "vwiredata")
                wf.wires.push_back({l.path, l.data});
        }
        wf.read = !wf.vmesh.empty() || !wf.wires.empty();
        if (!wf.read)
            return why = "cannot read " + path + " (or it holds no VWireData and no VMeshData)", false;
    }
    const std::vector<u8>* wire = nullptr;
    for (const auto& w : wf.wires)
        if (w.second.size() >= 16 && std::equal(header.begin(), header.end(), w.second.begin()))
        {
            if (wire && *wire != w.second)
                return why = rel + ": two different VWireData with the logged header (" + out.where + ", " + w.first + ")", false;
            if (!wire)
                wire = &w.second, out.where = rel + " " + w.first;
        }
    if (!wire)
        return why = rel + ": no VWireData with the logged header", false;
    u32 crc = 0;
    (void)shipshape::WireLibrary(*wire, crc); // (its 16 header bytes are there: found by them)
    const auto vm = wf.vmesh.find(crc);
    if (vm == wf.vmesh.end())
        return why = out.where + benchfmt::Fmt(": no VMeshData of CRC %08X in the file", crc), false;
    shipshape::Library lib;
    if (!lib.Open(vm->second) || lib.strideOther)
        return why = out.where + ": its VMeshData is cut short, or its size is not its vertex format's", false;
    if (!shipshape::ReadWire(lib, *wire, out.lines))
        return why = out.where + ": its lines are cut short, or name a vertex past its VMeshData's", false;
    return true;
}

float AnimTimeOf(const MatAnim& a, const std::array<float, 16>& tt)
{
    if (a.deltas.empty())
        return -1;
    const auto& d = a.deltas[0];
    if (d[1] != 0)
        return tt[8] / d[1];
    if (d[2] != 0)
        return tt[9] / d[2];
    return -1;
}

// The material kinds' fixed-function states (Direct3D 8 numbering). Render states: Shading.dll's tables (decomp Material.cpp
// GBindTable_06ed1484 = {LIGHTING 1, SPECULARENABLE 0, ALPHABLENDENABLE 0} for DcDt; the OcOt kinds add ALPHABLENDENABLE 1,
// SRCBLEND 5 SRCALPHA, DESTBLEND 6 INVSRCALPHA - GBindTable_06ed26ac / 06ed1c54's first pairs); stage 0: COLOROP / ALPHAOP
// MODULATE of TEXTURE and DIFFUSE (GBindTable_06ed14a4), stage 1 disabled (06ed1514); addressing WRAP (the texture
// block's AddressU / V + 1, BindDetailTexture), texture coordinates 0.
namespace
{
const std::map<int, u32> kUiPass = {
    // the interface pass's context (measured: the reference capture's every model draw holds these; unit P0 traces them to
    // rp8.dll / UiRender 0x59E300): ZENABLE 0, FILLMODE SOLID, SHADEMODE GOURAUD, ZWRITEENABLE 1, ALPHATESTENABLE 1 (dacom.ini
    // [RenderPipeline]), LASTPIXEL 1, CULLMODE NONE, ZFUNC ALWAYS, ALPHAREF 0, ALPHAFUNC GREATER (dacom.ini), DITHERENABLE 0,
    // FOGENABLE 0, CLIPPING 1, AMBIENT white, COLORVERTEX 0, NORMALIZENORMALS 0, the material sources (COLOR1, COLOR2,
    // COLOR2, MATERIAL), MULTISAMPLEANTIALIAS 1, COLORWRITEENABLE all, BLENDOP ADD
    {7, 0},  {8, 3},   {9, 2},          {14, 1},  {15, 1},  {16, 1},  {22, 1},  {23, 8},  {24, 0},          {25, 5},
    {26, 0}, {28, 0},  {29, 0},         {34, 0},  {35, 0},  {47, 0},  {52, 0},  {60, 0},  {128, 0}, {136, 1},         {137, 1},
    {139, 0xFFFFFFFF}, {140, 0},        {141, 0}, {142, 0}, {143, 0}, {145, 1}, {146, 2}, {147, 2},         {148, 0},
    {151, 0}, {152, 0}, {161, 1},       {162, 0xFFFFFFFF}, {168, 0xF}, {171, 1}};
}
const std::map<int, u32>& UiPassStates()
{
    return kUiPass;
}

bool BuildDraws(Install& in, const Model& model, const Placement& at, std::vector<DrawCmd>& out, std::string& error)
{
    // the control's transform: v_engine = m (rows) v + pos, then the pipeline's z flip (rp8 MulZFlip12: Direct3D's left hand),
    // composed per part below
    if (!model.problem.empty())
        return error = model.problem, false;
    for (const PartDef& part : model.parts)
    {
        if (!part.hasRef)
            continue;
        auto lib = in.vmeshes.find(part.ref.library);
        if (lib == in.vmeshes.end())
        {
            char b[64];
            sprintf_s(b, "%08X", part.ref.library);
            return error = model.file + " part " + part.name + ": mesh library " + b + " is in no .vms of DATA\\INTERFACE nor in the model", false;
        }
        const VMesh& vm = lib->second;
        // the part's world as EngBase composes a compound's child instances (FUN_0661F250: MulTransform(the parent's world,
        // the child's joint), from the root down; engmath.h), then rp8's form for Direct3D (row vectors, the z flip)
        engmath::Transform w{};
        memcpy(w.data(), at.m, sizeof at.m), memcpy(w.data() + 9, at.pos, sizeof at.pos);
        for (const auto& j : part.chain)
            w = engmath::MulTransform(w, j);
        std::array<float, 16> pw{};
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k)
                pw[i * 4 + k] = w[k * 3 + i] * (k == 2 ? -1.0f : 1.0f);
        pw[12] = w[9], pw[13] = w[10], pw[14] = -w[11], pw[15] = 1;
        for (u32 mi = part.ref.firstMesh; mi < static_cast<u32>(part.ref.firstMesh) + part.ref.meshes; ++mi)
        {
            if (mi >= vm.meshes.size())
                return error = model.file + " part " + part.name + ": mesh " + std::to_string(mi) + " beyond its library", false;
            const VMesh::Mesh& mesh = vm.meshes[mi];
            // the game's material library is one for the session, keyed by the name's CRC, its animation bound by name in the
            // session's animation library (ResolveMaterial; LoadSessionLog), else this model's own
            const Model* owner = &model;
            const MatDef* mdp = ResolveMaterial(in, model, mesh.material, &owner);
            if (!mdp)
            {
                char b[64];
                sprintf_s(b, "%08X", mesh.material);
                return error = model.file + " part " + part.name + ": material " + b + " in no loaded model's library", false;
            }
            const MatDef& md = *mdp;
            if (!at.states)
                return error = "no install states", false;
            // the class the game made the material as: the install's [MaterialMap] over its name and type (texfmt.h)
            const std::string cls = texfmt::RemapType(at.states->materialMap, Lower(md.name), md.type);
            const bool hudIcon = Lower(cls) == "hudiconmaterial";
            // flmaterials.dll's HUDAnimMaterial (`anim_hud*` in the installs' [MaterialMap]: the HUD's scanline panels; decomp
            // src\flmaterials\MaterialImpl.cpp BindHudAnim / RecomputeOpacityFlags): the material's own block (the factory's
            // white, Dc / Oc as loaded), stage 0 MODULATE texture by diffuse, stage 1 off, LIGHTING 1, SPECULAR 0, blending as
            // Shading decides it but no alpha test of its own (kHudIconRsOpaque / Blend: the pass's stands), and the
            // MaterialAnim UV transform (TEXTURETRANSFORMFLAGS 2): DcDtOcOt's draw. Drawn only while the player's
            // HUDAnimConfig detail option is on (perf_options.cpp: material library record 4); the captures show it on.
            const bool hudAnim = Lower(cls) == "hudanimmaterial";
            const bool ocot = cls == "DcDtOcOt" || cls == "DcDtOcOtTwo" || hudAnim;
            if (!hudIcon && !ocot && cls != "DcDt" && cls != "DcDtTwo")
                return error = model.file + ": material class " + cls + " (" + md.name + ", type " + md.type + ") not drawn natively yet", false;
            if (hudIcon && md.anim)
                return error = model.file + ": " + md.name + " is a HUDIconMaterial with an animation (its bind sets no texture transform: not read)", false;
            DrawCmd d;
            d.tag = at.tag + " " + part.name + " " + md.name;
            d.fvf = vm.fvf, d.stride = vm.stride, d.prim = 4;
            const u32 first = part.ref.firstVertex + mesh.startVertex, count = static_cast<u32>(mesh.endVertex - mesh.startVertex + 1);
            if ((static_cast<size_t>(first) + count) * vm.stride > vm.verts.size() || mesh.firstIndex + mesh.refIndices > vm.idx.size())
                return error = model.file + " part " + part.name + ": vertices or indices beyond the library", false;
            d.verts.assign(vm.verts.begin() + static_cast<size_t>(first) * vm.stride,
                           vm.verts.begin() + static_cast<size_t>(first + count) * vm.stride);
            // the stored indices count from the mesh's own first vertex (the game's index buffer adds the mesh's start: the
            // reference capture's second mesh of a part draws from minimum index = its StartVertex)
            for (u32 i = 0; i < mesh.refIndices; ++i)
                d.idx.push_back(vm.idx[mesh.firstIndex + i]);
            d.prims = mesh.refIndices / 3;
            d.rs = kUiPass;
            // the install's alpha test (rp8's [RenderPipeline] overrides; zfunc too, but ZENABLE is off in this pass and the
            // pass's last ZFUNC stands: the measured ALWAYS)
            for (const auto& r : at.states->rs)
                if (r.first != 23)
                    d.rs[r.first] = r.second;
            d.rs[137] = 1, d.rs[29] = 0; // (ALPHABLENDENABLE: below, once the texture is known)
            d.rs[19] = 5, d.rs[20] = 6; // (the context's SRCALPHA / INVSRCALPHA stand while blending is off)
            Stage& s0 = d.st[0];
            // Dt_flags (decomp Material.cpp LoadDeclaredSchema 1355-1367 and the schema 491-496): bits 4-7 the "wrap mode"
            // (the texture coordinate set + 4), bits 0-1 the U address, 2-3 the V address, each set as its value + 1
            // (BindDetailTexture: WRAP 1, MIRROR 2, CLAMP 3)
            const u32 wrap = (md.dtFlags >> 4) & 0xF;
            s0.tss = {{1, 4}, {2, 2}, {3, 0}, {4, 4}, {5, 2}, {6, 0}, {11, wrap >= 4 ? wrap - 4 : 0}, {13, (md.dtFlags & 3) + 1},
                      {14, ((md.dtFlags >> 2) & 3) + 1}, {24, 0},
                      // filters: no material sets them; rp8's default LINEAR stands for MIN / MAG and the exe's per-frame
                      // stage-0 MIPFILTER (docs\game\rendering.md); the wrapper's table rewrites them after
                      {16, 2}, {17, 2}, {18, at.states->stage0Mip}};
            // the texture name: the file's Dt_name, or the one the game's SwappedMaterial gave the material at run time (the
            // mission and news vendors' video screens: library.txt's `swap` lines, Install::swaps)
            std::string dt = md.dt;
            std::shared_ptr<Model> swapFile;
            if (auto sw = in.swaps.find(Lower(md.name)); sw != in.swaps.end())
            {
                dt = sw->second.first;
                std::string err;
                if (!(swapFile = LoadModel(in, sw->second.second, err)))
                    return error = md.name + ": its swapped texture's file: " + err, false;
            }
            if (!dt.empty())
            {
                // the texture library is the session's too (Shading's FindTextureByCrc on the name; the first load of a name
                // stays: TextureLibrary LoadTextureRecord), else the swap's file, else the defining model's, else this one's
                const std::string key = Lower(dt);
                std::shared_ptr<Texture> tex;
                if (auto t = in.sessionTex.find(key); t != in.sessionTex.end())
                    tex = t->second;
                else if (auto t1 = swapFile ? swapFile->textures.find(key) : owner->textures.end(); swapFile && t1 != swapFile->textures.end())
                    tex = t1->second;
                else if (auto t2 = owner->textures.find(key); t2 != owner->textures.end())
                    tex = t2->second;
                else if (auto t3 = model.textures.find(key); t3 != model.textures.end())
                    tex = t3->second;
                if (!tex)
                    return error = model.file + ": texture " + dt + " (" + md.name + ") in no loaded model's library", false;
                if (tex->levels.empty())
                    return error = "texture " + dt + ": " + tex->id, false;
                s0.tex = tex;
            }
            // blending and the alpha test from the opacity and the texture's format, as Shading decides them, or as the
            // HUDIconMaterial does with the holder's alpha (texfmt.h)
            bool alphaTest = false;
            if (hudIcon)
                d.rs[27] = texfmt::HudIconBlends(at.tint[4], md.hasOc ? md.oc : 1.0f, s0.tex ? s0.tex->format : 0u) ? 1 : 0;
            else
                d.rs[27] = texfmt::MaterialBlends(md.hasOc ? md.oc : 1.0f, s0.tex ? s0.tex->format : 0u, alphaTest) ? 1 : 0;
            if (alphaTest && !hudAnim) // (HUDAnimMaterial sets no alpha test: a one-bit alpha only stops its blending)
                d.rs[15] = 1, d.rs[24] = 0x80, d.rs[25] = 5;
            // the texture matrix: set only by an animated material's bind (below); every other material leaves the device's
            // matrix as the draw before left it, stage 1's too (the captures: a still material's draw holds the matrix of the
            // last animated one before it; stage 1's is never set in the UI pass) - cmd.h Stage::ttSet
            s0.ttSet = false;
            d.st[1].ttSet = false;
            if (md.anim)
            {
                s0.ttSet = true;
                // FillUvMatrix (decomp MaterialAnimation.cpp): one frame, keys 0; the transform as Direct3D takes it (transposed)
                if (md.anim->deltas.size() != 1 || md.anim->keys)
                    return error = model.file + ": " + md.name + " animates over " + std::to_string(md.anim->deltas.size()) + " frames (one read)", false;
                const auto& dl = md.anim->deltas[0];
                auto tt = at.animTime.find(Lower(md.name));
                const double t = tt != at.animTime.end() ? tt->second : 0.0;
                std::array<float, 16> o{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
                o[6] = static_cast<float>(static_cast<double>(dl[2]) * t);
                o[2] = static_cast<float>(static_cast<double>(dl[1]) * t);
                o[0] = static_cast<float>(static_cast<double>(dl[3]) * t + 1.0);
                o[5] = static_cast<float>(static_cast<double>(static_cast<float>(static_cast<double>(dl[4]) * t)) + 1.0);
                for (int i = 0; i < 4; ++i)
                    for (int j = 0; j < 4; ++j)
                        s0.tt[i * 4 + j] = o[j * 4 + i];
                s0.tss[24] = 2; // D3DTTFF_COUNT2
            }
            d.stages = 2;
            d.st[1].tss = {{1, 1}, {2, 2}, {3, 1}, {4, 1}, {5, 2}, {6, 1}};
            d.world = pw;
            d.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            d.proj = at.proj;
            d.vp[0] = 0, d.vp[1] = 0, d.vp[2] = static_cast<u32>(at.w), d.vp[3] = static_cast<u32>(at.h);
            if (at.vp[2] && at.vp[3]) // a control's own view (the image control's 3D view: audit 335_)
                memcpy(d.vp, at.vp, sizeof d.vp);
            // the material block: diffuse Dc (white); Shading's ambient is Dc too (setting Dc copies it there: decomp
            // Material.cpp SetParameter "Dc"), diffuse alpha Oc; no specular or emissive. A HUDIconMaterial takes its ambient
            // and diffuse alpha from the holder's floats instead (texfmt::HudIconBlends): the icon button's 0x559AA0 and the
            // image control's 0x588770 write their colour there before the draw (measured: Filter_Weapons ambient 1, 1, 0,
            // the job board's ui_ summary icons 0.529, 0.765, 0.878; ScaledBackground's INV_ / HUD_ materials their own)
            const float* dc = md.hasDc ? md.dc : nullptr;
            for (int i = 0; i < 3; ++i)
                d.mat[i] = dc ? dc[i] : 1.0f, d.mat[4 + i] = hudIcon ? at.tint[i] : (dc ? dc[i] : 1.0f);
            d.mat[3] = hudIcon ? at.tint[4] : (md.hasOc ? md.oc : 1.0f);
            d.mat[7] = hudIcon ? at.tint[3] : 1.0f;
            out.push_back(std::move(d));
        }
    }
    return true;
}
} // namespace classic
