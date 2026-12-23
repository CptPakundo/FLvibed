// The bytes of a model file (docs\game\input.md "A model's file"), read here and nowhere else: the hash a mesh names its library by,
// the library (VMeshData), a part's reference into it (VMeshRef), its wire lines (VWireData), the joints that place it (Cmpnd\Cons).
// Header-only: the model reader (shipshape.cpp) is in HUD 2's reloadable bench library, the classic drawer, which uploads the
// same bytes to the device (tools\bench\classic\model.cpp), in the bench's program.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace shipshape
{
using Bytes = std::vector<uint8_t>;
struct P3
{
    float v[3];
};
template <class T> bool ReadAt(const Bytes& d, size_t o, T& v)
{
    if (o > d.size() || d.size() - o < sizeof(T))
        return false;
    memcpy(&v, d.data() + o, sizeof(T));
    return true;
}

// The hash of a name inside a model file (the other one, of a nickname: flhash.h).
// Freelancer's model CRC: a VMeshRef's library id is this of the VMeshLibrary entry's lower-cased name (the table and
// the steps of tools\build\mk3db.py fl_crc).
inline constexpr uint32_t kModelCrc[256] = {
    0x00000000, 0x09073096, 0x120E612C, 0x1B0951BA, 0xFF6DC419, 0xF66AF48F, 0xED63A535, 0xE46495A3,
    0xFEDB8832, 0xF7DCB8A4, 0xECD5E91E, 0xE5D2D988, 0x01B64C2B, 0x08B17CBD, 0x13B82D07, 0x1ABF1D91,
    0xFDB71064, 0xF4B020F2, 0xEFB97148, 0xE6BE41DE, 0x02DAD47D, 0x0BDDE4EB, 0x10D4B551, 0x19D385C7,
    0x036C9856, 0x0A6BA8C0, 0x1162F97A, 0x1865C9EC, 0xFC015C4F, 0xF5066CD9, 0xEE0F3D63, 0xE7080DF5,
    0xFB6E20C8, 0xF269105E, 0xE96041E4, 0xE0677172, 0x0403E4D1, 0x0D04D447, 0x160D85FD, 0x1F0AB56B,
    0x05B5A8FA, 0x0CB2986C, 0x17BBC9D6, 0x1EBCF940, 0xFAD86CE3, 0xF3DF5C75, 0xE8D60DCF, 0xE1D13D59,
    0x06D930AC, 0x0FDE003A, 0x14D75180, 0x1DD06116, 0xF9B4F4B5, 0xF0B3C423, 0xEBBA9599, 0xE2BDA50F,
    0xF802B89E, 0xF1058808, 0xEA0CD9B2, 0xE30BE924, 0x076F7C87, 0x0E684C11, 0x15611DAB, 0x1C662D3D,
    0xF6DC4190, 0xFFDB7106, 0xE4D220BC, 0xEDD5102A, 0x09B18589, 0x00B6B51F, 0x1BBFE4A5, 0x12B8D433,
    0x0807C9A2, 0x0100F934, 0x1A09A88E, 0x130E9818, 0xF76A0DBB, 0xFE6D3D2D, 0xE5646C97, 0xEC635C01,
    0x0B6B51F4, 0x026C6162, 0x196530D8, 0x1062004E, 0xF40695ED, 0xFD01A57B, 0xE608F4C1, 0xEF0FC457,
    0xF5B0D9C6, 0xFCB7E950, 0xE7BEB8EA, 0xEEB9887C, 0x0ADD1DDF, 0x03DA2D49, 0x18D37CF3, 0x11D44C65,
    0x0DB26158, 0x04B551CE, 0x1FBC0074, 0x16BB30E2, 0xF2DFA541, 0xFBD895D7, 0xE0D1C46D, 0xE9D6F4FB,
    0xF369E96A, 0xFA6ED9FC, 0xE1678846, 0xE860B8D0, 0x0C042D73, 0x05031DE5, 0x1E0A4C5F, 0x170D7CC9,
    0xF005713C, 0xF90241AA, 0xE20B1010, 0xEB0C2086, 0x0F68B525, 0x066F85B3, 0x1D66D409, 0x1461E49F,
    0x0EDEF90E, 0x07D9C998, 0x1CD09822, 0x15D7A8B4, 0xF1B33D17, 0xF8B40D81, 0xE3BD5C3B, 0xEABA6CAD,
    0xEDB88320, 0xE4BFB3B6, 0xFFB6E20C, 0xF6B1D29A, 0x12D54739, 0x1BD277AF, 0x00DB2615, 0x09DC1683,
    0x13630B12, 0x1A643B84, 0x016D6A3E, 0x086A5AA8, 0xEC0ECF0B, 0xE509FF9D, 0xFE00AE27, 0xF7079EB1,
    0x100F9344, 0x1908A3D2, 0x0201F268, 0x0B06C2FE, 0xEF62575D, 0xE66567CB, 0xFD6C3671, 0xF46B06E7,
    0xEED41B76, 0xE7D32BE0, 0xFCDA7A5A, 0xF5DD4ACC, 0x11B9DF6F, 0x18BEEFF9, 0x03B7BE43, 0x0AB08ED5,
    0x16D6A3E8, 0x1FD1937E, 0x04D8C2C4, 0x0DDFF252, 0xE9BB67F1, 0xE0BC5767, 0xFBB506DD, 0xF2B2364B,
    0xE80D2BDA, 0xE10A1B4C, 0xFA034AF6, 0xF3047A60, 0x1760EFC3, 0x1E67DF55, 0x056E8EEF, 0x0C69BE79,
    0xEB61B38C, 0xE266831A, 0xF96FD2A0, 0xF068E236, 0x140C7795, 0x1D0B4703, 0x060216B9, 0x0F05262F,
    0x15BA3BBE, 0x1CBD0B28, 0x07B45A92, 0x0EB36A04, 0xEAD7FFA7, 0xE3D0CF31, 0xF8D99E8B, 0xF1DEAE1D,
    0x1B64C2B0, 0x1263F226, 0x096AA39C, 0x006D930A, 0xE40906A9, 0xED0E363F, 0xF6076785, 0xFF005713,
    0xE5BF4A82, 0xECB87A14, 0xF7B12BAE, 0xFEB61B38, 0x1AD28E9B, 0x13D5BE0D, 0x08DCEFB7, 0x01DBDF21,
    0xE6D3D2D4, 0xEFD4E242, 0xF4DDB3F8, 0xFDDA836E, 0x19BE16CD, 0x10B9265B, 0x0BB077E1, 0x02B74777,
    0x18085AE6, 0x110F6A70, 0x0A063BCA, 0x03010B5C, 0xE7659EFF, 0xEE62AE69, 0xF56BFFD3, 0xFC6CCF45,
    0xE00AE278, 0xE90DD2EE, 0xF2048354, 0xFB03B3C2, 0x1F672661, 0x166016F7, 0x0D69474D, 0x046E77DB,
    0x1ED16A4A, 0x17D65ADC, 0x0CDF0B66, 0x05D83BF0, 0xE1BCAE53, 0xE8BB9EC5, 0xF3B2CF7F, 0xFAB5FFE9,
    0x1DBDF21C, 0x14BAC28A, 0x0FB39330, 0x06B4A3A6, 0xE2D03605, 0xEBD70693, 0xF0DE5729, 0xF9D967BF,
    0xE3667A2E, 0xEA614AB8, 0xF1681B02, 0xF86F2B94, 0x1C0BBE37, 0x150C8EA1, 0x0E05DF1B, 0x0702EF8D,
};

inline uint32_t ModelCrc(const std::string& name)
{
    uint32_t c = 0xFFFFFFFFu;
    for (char ch : name)
    {
        const unsigned char b = static_cast<unsigned char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        c = (c >> 8) ^ kModelCrc[(c ^ b) & 0xFF];
    }
    return c ^ 0xFFFFFFFFu;
}

// The stride a VMeshData's flexible vertex format declares (D3DFVF: XYZ or XYZRHW, NORMAL, DIFFUSE, SPECULAR, TEXn of two floats
// each); 0 unknown.
inline size_t FvfStride(uint16_t fvf)
{
    const int position = fvf & 0x00E;
    if (position != 0x002 && position != 0x004)
        return 0;
    size_t s = position == 0x002 ? 12 : 16;
    if (fvf & 0x010)
        s += 12;
    if (fvf & 0x040)
        s += 4;
    if (fvf & 0x080)
        s += 4;
    return s + 8 * ((fvf >> 8) & 0xF);
}

// A VMeshData library: its header's counts, then 12 bytes a mesh, the indices (u16), the vertices (position first).
struct Library
{
    struct Mesh
    {
        uint32_t material;                // the CRC of its name
        uint16_t start, end, indices, pad; // its first and last vertex (from the reference's first); its indices count from `start`
    };
    const Bytes* d = nullptr;
    uint16_t meshes = 0, indices = 0, fvf = 0, vertices = 0;
    size_t indexAt = 0, vertexAt = 0;
    size_t stride = 0;        // a vertex's bytes, by the library's size
    bool strideOther = false; // its declared format gives another
    bool Open(const Bytes& b)
    {
        if (!ReadAt(b, 8, meshes) || !ReadAt(b, 10, indices) || !ReadAt(b, 12, fvf) || !ReadAt(b, 14, vertices) || !vertices)
            return false;
        indexAt = 16 + sizeof(Mesh) * size_t(meshes), vertexAt = indexAt + 2 * size_t(indices);
        if (vertexAt > b.size())
            return false;
        stride = (b.size() - vertexAt) / vertices;
        strideOther = FvfStride(fvf) != stride;
        d = &b;
        return stride >= 12;
    }
    bool MeshAt(size_t i, Mesh& out) const { return i < meshes && ReadAt(*d, 16 + sizeof(Mesh) * i, out); }
    // three indices from the i-th on
    bool Triangle(size_t i, uint16_t out[3]) const
    {
        if (i + 3 > indices)
            return false;
        memcpy(out, d->data() + indexAt + 2 * i, 6); // (inside: vertexAt is)
        return true;
    }
    // vertex i's position in its part's frame, its bits as the file has them; false: past the library's end, or no number
    bool Position(size_t i, P3& out) const
    {
        return i < vertices && ReadAt(*d, vertexAt + stride * i, out) && std::isfinite(out.v[0]) && std::isfinite(out.v[1]) && std::isfinite(out.v[2]);
    }
};
static_assert(sizeof(Library::Mesh) == 12, "a mesh as the file has it");

// A part's reference into a library (VMeshRef, 60 bytes: its size first, its box and ball last)
struct MeshRef
{
    uint32_t library;                                                              // the CRC of its name
    uint16_t firstVertex, vertices, firstIndex, indices, firstMesh, meshes; // of the library's
};
inline bool ReadRef(const Bytes& b, MeshRef& out) { return b.size() >= 60 && ReadAt(b, 4, out); }

// A part's place on another (Cmpnd\Cons\<kind>): Fix, 176 bytes; Rev and Pris 208, Sph 212, at rest.
struct Joint
{
    std::string parent, child; // the parts' object names, as the file writes them
    float origin[3], turn[9];  // the rotation by rows, for column vectors (R v + origin)
};
// `kind` in lower case; one not known: none
inline std::vector<Joint> ReadJoints(const std::string& kind, const Bytes& b)
{
    const bool fix = kind == "fix";
    const size_t size = fix ? 176 : kind == "rev" || kind == "pris" ? 208 : kind == "sph" ? 212 : 0;
    std::vector<Joint> out;
    for (size_t o = 0; size && o + size <= b.size(); o += size)
    {
        auto name = [&](size_t at) {
            const char* s = reinterpret_cast<const char*>(b.data() + at);
            return std::string(s, strnlen(s, 64));
        };
        Joint j;
        j.parent = name(o), j.child = name(o + 64);
        memcpy(j.origin, b.data() + o + 128, sizeof j.origin);
        memcpy(j.turn, b.data() + o + (fix ? 140 : 152), sizeof j.turn); // (a moving joint: its offset stands between)
        out.push_back(std::move(j));
    }
    return out;
}

// A part's own wire lines, the ones the game's target view draws, in the part's frame. VWireData: header size 16, library +4,
// first vertex +8, vertices +10, indices +12, highest index +14, then the indices (u16), two a line. Each vertex once, in the
// order the lines first name it, as the game copies them (ViewWirePart 0x405FB0).
struct WireLines
{
    std::vector<P3> points;
    std::vector<uint32_t> index; // two a line
};
inline bool WireLibrary(const Bytes& wire, uint32_t& crc) { return ReadAt(wire, 4, crc); } // the library it names
// False: the file is cut short or a line names a vertex the library lacks; the other lines are in `out` all the same
inline bool ReadWire(const Library& l, const Bytes& wire, WireLines& out)
{
    out = WireLines();
    uint16_t first = 0, n = 0;
    if (!ReadAt(wire, 8, first) || !ReadAt(wire, 12, n))
        return false;
    bool whole = n % 2 == 0;
    std::map<uint16_t, uint32_t> place;
    auto point = [&](uint16_t i, const P3& p) {
        const auto it = place.emplace(i, static_cast<uint32_t>(out.points.size()));
        if (it.second)
            out.points.push_back(p);
        out.index.push_back(it.first->second);
    };
    for (size_t k = 0; k + 1 < n; k += 2)
    {
        uint16_t e[2] = {};
        P3 a, b;
        if (!ReadAt(wire, 16 + 2 * k, e))
            return false;
        if (l.Position(size_t(first) + e[0], a) && l.Position(size_t(first) + e[1], b))
            point(e[0], a), point(e[1], b);
        else
            whole = false;
    }
    return whole;
}
} // namespace shipshape
