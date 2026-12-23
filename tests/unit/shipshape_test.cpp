// core\game\shipshape.* (pure: an install's files in through Files, a ship's outline out): a synthetic install built here
// in memory (no game file in the repository) - freelancer.ini's [Data] ships list, a shiparch, models as UTF containers
// (a .cmp of three parts joined by a Fix and a Rev joint, a .3db) - and every missing link named; the box and the support
// points against the vertices; the same text on another thread; every truncation of a model read without a fault. With
// the test install: the threat sphere prototype's logged boxes (FLController.log of its rounds, audit 284_ S4).
#include "test.h"

#include "game/flhash.h"
#include "game/shipshape.h"
#include "game/utf.h"
#include "str.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <map>
#include <thread>

namespace
{
using namespace shipshape;

struct MemFiles : Files
{
    std::map<std::string, std::vector<uint8_t>> f;
    bool Read(const std::string& p, std::vector<uint8_t>& out) const override
    {
        const auto it = f.find(str::Lower(p));
        if (it == f.end())
            return false;
        out = it->second;
        return true;
    }
    void Text(const std::string& p, const std::string& t) { f[str::Lower(p)] = std::vector<uint8_t>(t.begin(), t.end()); }
};

struct DiskFiles : Files
{
    std::string root;
    bool Read(const std::string& p, std::vector<uint8_t>& out) const override
    {
        std::ifstream in(root + "\\" + p, std::ios::binary);
        if (!in)
            return false;
        out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return true;
    }
};

template <class T> void Put(std::vector<uint8_t>& d, size_t o, T v)
{
    if (d.size() < o + sizeof v)
        d.resize(o + sizeof v);
    memcpy(d.data() + o, &v, sizeof v);
}

// A UTF container: directories and leaves by path, laid out as core\game\utf.cpp reads it (tests\unit\reticle_look_test.cpp's).
struct Utf
{
    struct N
    {
        std::string name;
        bool dir = true;
        std::vector<uint8_t> data;
        std::vector<N> kids;
    };
    N root;
    void Add(const std::string& path, const std::vector<uint8_t>& data)
    {
        N* at = &root;
        size_t s = 0;
        for (;;)
        {
            const size_t e = path.find('\\', s);
            const std::string part = path.substr(s, e == std::string::npos ? std::string::npos : e - s);
            N* next = nullptr;
            for (N& k : at->kids)
                if (k.name == part)
                    next = &k;
            if (!next)
            {
                at->kids.push_back(N());
                next = &at->kids.back();
                next->name = part;
            }
            at = next;
            if (e == std::string::npos)
                break;
            s = e + 1;
        }
        at->dir = false, at->data = data;
    }
    std::vector<uint8_t> Build() const
    {
        struct Rec
        {
            uint32_t next = 0, name = 0, flags = 0, child = 0, size = 0;
        };
        std::vector<Rec> recs;
        std::string strings(1, '\0');
        std::vector<uint8_t> data;
        struct Walk
        {
            static size_t Go(const N& n, std::vector<Rec>& recs, std::string& strings, std::vector<uint8_t>& data)
            {
                const size_t me = recs.size();
                recs.push_back(Rec());
                recs[me].name = n.name.empty() ? 0 : static_cast<uint32_t>(strings.size());
                if (!n.name.empty())
                    strings += n.name + '\0';
                if (!n.dir)
                {
                    recs[me].flags = 0x80, recs[me].child = static_cast<uint32_t>(data.size()), recs[me].size = static_cast<uint32_t>(n.data.size());
                    data.insert(data.end(), n.data.begin(), n.data.end());
                    return me;
                }
                recs[me].flags = 0x10;
                size_t prev = SIZE_MAX;
                for (const N& k : n.kids)
                {
                    const size_t ki = Go(k, recs, strings, data);
                    if (prev == SIZE_MAX)
                        recs[me].child = static_cast<uint32_t>(ki * 44);
                    else
                        recs[prev].next = static_cast<uint32_t>(ki * 44);
                    prev = ki;
                }
                return me;
            }
        };
        Walk::Go(root, recs, strings, data);
        const uint32_t nodeOff = 56, strOff = nodeOff + static_cast<uint32_t>(recs.size()) * 44, dataOff = strOff + static_cast<uint32_t>(strings.size());
        std::vector<uint8_t> b(dataOff + data.size(), 0);
        memcpy(&b[0], "UTF ", 4);
        auto put = [&](size_t at, uint32_t v) { memcpy(&b[at], &v, 4); };
        put(8, nodeOff), put(24, strOff), put(36, dataOff);
        for (size_t i = 0; i < recs.size(); ++i)
        {
            const size_t n = nodeOff + i * 44;
            put(n, recs[i].next), put(n + 4, recs[i].name), put(n + 8, recs[i].flags), put(n + 16, recs[i].child), put(n + 24, recs[i].size);
        }
        memcpy(&b[strOff], strings.data(), strings.size());
        if (!data.empty())
            memcpy(&b[dataOff], data.data(), data.size());
        return b;
    }
};

struct V
{
    float x, y, z;
};
// One VMeshData of the given vertices (one mesh record, three indices), each `stride` bytes (position first), format `fvf`.
std::vector<uint8_t> MeshData(const std::vector<V>& vs, uint16_t fvf = 0x012, size_t stride = 24)
{
    std::vector<uint8_t> d;
    Put<uint32_t>(d, 0, 0x1), Put<uint32_t>(d, 4, 0x4);
    Put<uint16_t>(d, 8, 1), Put<uint16_t>(d, 10, 3), Put<uint16_t>(d, 12, fvf), Put<uint16_t>(d, 14, static_cast<uint16_t>(vs.size()));
    Put<uint32_t>(d, 16, 0), Put<uint16_t>(d, 20, 0), Put<uint16_t>(d, 22, 2), Put<uint16_t>(d, 24, 3), Put<uint16_t>(d, 26, 0);
    for (int i = 0; i < 3; ++i)
        Put<uint16_t>(d, 28 + 2 * i, static_cast<uint16_t>(i));
    for (size_t v = 0; v < vs.size(); ++v)
    {
        Put<float>(d, 34 + stride * v, vs[v].x), Put<float>(d, 38 + stride * v, vs[v].y), Put<float>(d, 42 + stride * v, vs[v].z);
        d.resize(34 + stride * (v + 1));
    }
    return d;
}
std::vector<uint8_t> RefBytes(uint32_t lib, uint16_t start, uint16_t count)
{
    std::vector<uint8_t> d;
    Put<uint32_t>(d, 0, 60), Put<uint32_t>(d, 4, lib), Put<uint16_t>(d, 8, start), Put<uint16_t>(d, 10, count);
    d.resize(60);
    return d;
}
std::vector<uint8_t> Str(const char* s) { return std::vector<uint8_t>(s, s + strlen(s) + 1); }
void Leaf(Utf& u, const std::string& path, const std::vector<uint8_t>& d) { u.Add(path, d); }

// A box of 8 corners about (cx, cy, cz), half extents (hx, hy, hz).
std::vector<V> Box(float cx, float cy, float cz, float hx, float hy, float hz)
{
    std::vector<V> v;
    for (int i = 0; i < 8; ++i)
        v.push_back({cx + (i & 1 ? hx : -hx), cy + (i & 2 ? hy : -hy), cz + (i & 4 ? hz : -hz)});
    return v;
}
std::vector<V> Cat(std::vector<V> a, const std::vector<V>& b) { return a.insert(a.end(), b.begin(), b.end()), a; }

// A joint record: Fix (176 bytes) or Rev (208: an offset before the rotation), parent and child names, origin, rotation.
std::vector<uint8_t> JointBytes(bool rev, const char* parent, const char* child, V org, const float rot[9])
{
    std::vector<uint8_t> j(rev ? 208 : 176, 0);
    memcpy(j.data(), parent, strlen(parent)), memcpy(j.data() + 64, child, strlen(child));
    Put<float>(j, 128, org.x), Put<float>(j, 132, org.y), Put<float>(j, 136, org.z);
    if (rev)
        for (int i = 0; i < 3; ++i)
            Put<float>(j, 140 + 4 * i, 7.0f); // the offset: never read as the rotation
    for (int i = 0; i < 9; ++i)
        Put<float>(j, (rev ? 152 : 140) + 4 * i, rot[i]);
    return j;
}

// The three-part .cmp: a hull 10 x 4 x 20 at the root; a wing 2 x 1 x 2 on a Fix joint 20 m ahead (-z), read from vertex 2
// of a shared library; a fin (a stick 4 m along x and 1 m up) on a Rev joint 3 m above the wing, turned 90 degrees about y
// (x -> -z), its library's format declaring another stride. A Level1 mesh far away is not read.
Utf ThreeParts()
{
    const float ident[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, turn[9] = {0, 0, 1, 0, 1, 0, -1, 0, 0};
    Utf u;
    Leaf(u, "VMeshLibrary\\hull.vms\\VMeshData", MeshData(Box(0, 0, 0, 5, 2, 10)));
    Leaf(u, "VMeshLibrary\\far.vms\\VMeshData", MeshData(Box(1000, 0, 0, 1, 1, 1)));
    Leaf(u, "VMeshLibrary\\parts.vms\\VMeshData", MeshData(Cat({{500, 500, 500}, {-500, 0, 0}}, Box(0, 0, 0, 1, 0.5f, 1))));
    Leaf(u, "VMeshLibrary\\fin.vms\\VMeshData", MeshData({{0, 0, 0}, {4, 0, 0}, {0, 1, 0}, {4, 1, 0}}, 0x112, 24));
    Leaf(u, "Cmpnd\\Root\\File name", Str("hull.3db")), Leaf(u, "Cmpnd\\Root\\Object name", Str("Root"));
    Leaf(u, "Cmpnd\\Part_wing\\File name", Str("wing.3db")), Leaf(u, "Cmpnd\\Part_wing\\Object name", Str("Wing"));
    Leaf(u, "Cmpnd\\Part_fin\\File name", Str("fin.3db")), Leaf(u, "Cmpnd\\Part_fin\\Object name", Str("Fin"));
    Leaf(u, "Cmpnd\\Cons\\Fix", JointBytes(false, "Root", "Wing", {0, 0, -20}, ident));
    Leaf(u, "Cmpnd\\Cons\\Rev", JointBytes(true, "Wing", "Fin", {0, 3, 0}, turn));
    Leaf(u, "hull.3db\\MultiLevel\\Level0\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("hull.vms"), 0, 8));
    Leaf(u, "hull.3db\\MultiLevel\\Level1\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("far.vms"), 0, 8));
    Leaf(u, "wing.3db\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("PARTS.VMS"), 2, 8));
    Leaf(u, "fin.3db\\MultiLevel\\Level0\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("fin.vms"), 0, 4));
    return u;
}
// Its vertices in the ship's frame, placed by hand.
std::vector<V> ThreePartsPlaced()
{
    std::vector<V> v = Box(0, 0, 0, 5, 2, 10);
    for (const V& w : Box(0, 0, 0, 1, 0.5f, 1))
        v.push_back({w.x, w.y, w.z - 20});
    for (const V& f : std::vector<V>{{0, 0, 0}, {4, 0, 0}, {0, 1, 0}, {4, 1, 0}})
        v.push_back({f.z, f.y + 3, -f.x - 20});
    return v;
}
} // namespace

void Test_shipshape()
{
    // ---- the model CRC (tools\build\mk3db.py fl_crc's values, as tests\unit\npcicons_test.cpp checks them)
    CHECK(ModelCrc("li_elite_lod1.vms") == 0x0FE69642u);
    CHECK(ModelCrc("LI_ELITE_LOD1.VMS") == 0x0FE69642u);
    CHECK(ModelCrc("a") == 0xFCB7BE43u);

    // ---- the directions: unit, from the top to the bottom
    for (int k = 0; k < kDirs; ++k)
    {
        float d[3];
        Dir(k, d);
        CHECK_NEAR(d[0] * d[0] + d[1] * d[1] + d[2] * d[2], 1.0, 1e-5);
    }
    {
        float d0[3], dl[3];
        Dir(0, d0), Dir(kDirs - 1, dl);
        CHECK(d0[1] > 0.98f && dl[1] < -0.98f);
    }

    // ---- a .cmp: three parts, two joints, a shared library, a lower level not read
    const std::vector<uint8_t> cmp = ThreeParts().Build();
    const Shape s = FromLeaves(utf::LeavesOf(cmp));
    CHECK(s.ok());
    CHECK(s.verts == 20);
    CHECK(s.parts == 3 && s.partsRead == 3);
    CHECK(s.strideOther == 1); // the fin's library: FVF 0x112 says 32 bytes, its size says 24 (the size is read)
    CHECK_NEAR(s.lo[0], -5, 1e-5);
    CHECK_NEAR(s.hi[0], 5, 1e-5);
    CHECK_NEAR(s.lo[1], -2, 1e-5);
    CHECK_NEAR(s.hi[1], 4, 1e-5);   // the fin's top, 3 m over the wing
    CHECK_NEAR(s.lo[2], -24, 1e-5);
    CHECK_NEAR(s.hi[2], 10, 1e-5); // the fin, turned forward off the wing
    {
        float c[3];
        s.Middle(c);
        CHECK_NEAR(c[0], 0, 1e-5);
    CHECK_NEAR(c[1], 1, 1e-5);
    CHECK_NEAR(c[2], -7, 1e-5);
    }
    // every support point is a placed vertex and no vertex reaches further along its direction
    const std::vector<V> placed = ThreePartsPlaced();
    int notVertex = 0, beaten = 0;
    for (int k = 0; k < kDirs; ++k)
    {
        float d[3];
        Dir(k, d);
        const float mine = s.pts[k][0] * d[0] + s.pts[k][1] * d[1] + s.pts[k][2] * d[2];
        bool found = false;
        for (const V& v : placed)
        {
            found |= std::fabs(v.x - s.pts[k][0]) < 1e-4f && std::fabs(v.y - s.pts[k][1]) < 1e-4f && std::fabs(v.z - s.pts[k][2]) < 1e-4f;
            beaten += v.x * d[0] + v.y * d[1] + v.z * d[2] > mine + 1e-4f;
        }
        notVertex += !found;
    }
    CHECK(notVertex == 0);
    CHECK(beaten == 0);

    // ---- a .3db (no Cmpnd): its MultiLevel Level0 mesh
    Utf solo;
    Leaf(solo, "VMeshLibrary\\solo.vms\\VMeshData", MeshData(Box(1, 2, 3, 1, 1, 1)));
    Leaf(solo, "MultiLevel\\Level0\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("solo.vms"), 0, 8));
    const std::vector<uint8_t> db = solo.Build();
    {
        const Shape o = FromLeaves(utf::LeavesOf(db));
        CHECK(o.ok() && o.verts == 8 && o.parts == 1 && o.strideOther == 0);
        CHECK_NEAR(o.hi[0] - o.lo[0], 2, 1e-5);
    CHECK_NEAR(o.lo[2], 2, 1e-5);
    }

    // ---- the install: the chain from the archetype, and every missing link named
    MemFiles f;
    f.Text("EXE\\freelancer.ini", "[Data]\nships = SHIPS\\shiparch.ini\nships = SHIPS\\more.ini\n[Data]\nships = SHIPS\\gone.ini\n");
    f.Text("DATA\\SHIPS\\shiparch.ini", "[Ship]\nnickname = ok_cmp\nDA_archetype = ships\\a\\a.cmp\n"
                                        "[Ship]\nnickname = ok_3db\nDA_archetype = ships\\b.3db\n"
                                        "[Ship]\nnickname = no_line\nhit_pts = 10\n"
                                        "[Ship]\nnickname = no_file\nDA_archetype = ships\\none.cmp\n"
                                        "[Ship]\nnickname = not_utf\nDA_archetype = ships\\junk.cmp\n"
                                        "[Ship]\nnickname = no_mesh\nDA_archetype = ships\\empty.cmp\n"
                                        "[Ship]\nnickname = few\nDA_archetype = ships\\few.3db\n"
                                        "[Simple]\nnickname = not_a_ship\nDA_archetype = solar\\x.cmp\n");
    f.Text("DATA\\SHIPS\\more.ini", "[Ship]\nnickname = OK_CMP\nDA_archetype = ships\\b.3db\n"); // met again: the first kept
    f.f["data\\ships\\a\\a.cmp"] = cmp;
    f.f["data\\ships\\b.3db"] = db;
    f.Text("DATA\\ships\\junk.cmp", "hello, not a UTF file");
    {
        Utf e;
        Leaf(e, "VMeshLibrary\\other.vms\\VMeshData", MeshData(Box(0, 0, 0, 1, 1, 1)));
        Leaf(e, "MultiLevel\\Level0\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("missing.vms"), 0, 8));
        f.f["data\\ships\\empty.cmp"] = e.Build();
        Utf w;
        Leaf(w, "VMeshLibrary\\w.vms\\VMeshData", MeshData({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}));
        Leaf(w, "MultiLevel\\Level0\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("w.vms"), 0, 3));
        f.f["data\\ships\\few.3db"] = w.Build();
    }
    Table t;
    CHECK(ReadTable(f, t, Kind::Ship));
    CHECK(t.why == Why::None);
    CHECK(t.files == 3 && t.filesMissing == 1 && t.duplicates == 1);
    CHECK(t.rows.size() == 7);
    auto at = [&](const char* nick) { return Resolve(t, f, flhash::CreateId(nick)); };
    {
        const Shape a = at("ok_cmp");
        CHECK(a.ok() && a.verts == 20 && a.nick == "ok_cmp" && a.model == "DATA\\ships\\a\\a.cmp");
        CHECK(Text(a) == "ok_cmp DATA\\ships\\a\\a.cmp: 20 vertices, 3 of 3 parts, box 10.0 x 6.0 x 34.0 m about 0.0, 1.0, -7.0");
        CHECK(at("ok_3db").ok());
    }
    CHECK(at("no_line").why == Why::NoModelLine && at("no_line").detail == "no_line");
    CHECK(at("no_file").why == Why::NoFile && at("no_file").detail == "DATA\\ships\\none.cmp");
    CHECK(at("not_utf").why == Why::NotUtf && at("not_utf").detail == "DATA\\ships\\junk.cmp");
    CHECK(at("no_mesh").why == Why::NoMesh);
    CHECK(at("few").why == Why::NoVertices && at("few").verts == 3);
    CHECK(at("not_a_ship").why == Why::NotInData);
    CHECK(at("nobody").why == Why::NotInData && at("nobody").detail.size() == 8);
    CHECK(Text(at("no_file")) == "no_file DATA\\ships\\none.cmp: NO OUTLINE: no model file (DATA\\ships\\none.cmp)");
    for (Why w : {Why::None, Why::NoData, Why::NotInData, Why::NoModelLine, Why::NoFile, Why::NotUtf, Why::NoMesh, Why::NoVertices, Why::TooLarge})
        CHECK(strcmp(WhyName(w), "?") != 0);

    // no data: no freelancer.ini; a [Data] without ships; every ships file missing; and a resolve through such a table
    {
        MemFiles none;
        Table n;
        CHECK(!ReadTable(none, n, Kind::Ship) && n.why == Why::NoData && n.detail == "EXE\\freelancer.ini");
        CHECK(Resolve(n, none, flhash::CreateId("ok_cmp")).why == Why::NoData);
        none.Text("EXE\\freelancer.ini", "[Data]\nequipment = EQUIPMENT\\x.ini\n");
        CHECK(!ReadTable(none, n, Kind::Ship) && n.why == Why::NoData && n.detail == "EXE\\freelancer.ini [Data] ships");
        none.Text("EXE\\freelancer.ini", "[Data]\nships = SHIPS\\gone.ini\n");
        CHECK(!ReadTable(none, n, Kind::Ship) && n.why == Why::NoData && n.detail == "DATA\\SHIPS\\gone.ini");
    }

    // ---- a small file that names one large mesh over and over: refused whole, not its first points kept
    {
        Utf many;
        Leaf(many, "VMeshLibrary\\l.vms\\VMeshData", MeshData(std::vector<V>(65535, V{1, 2, 3}), 0x002, 12));
        for (size_t i = 0; i <= kMostPoints / 65535; ++i)
        {
            const std::string n = "p" + std::to_string(i);
            Leaf(many, "Cmpnd\\" + n + "\\File name", Str((n + ".3db").c_str())), Leaf(many, "Cmpnd\\" + n + "\\Object name", Str(n.c_str()));
            Leaf(many, n + ".3db\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("l.vms"), 0, 65535));
        }
        const Model m = ReadModel(utf::LeavesOf(many.Build()), Lines::None);
        CHECK(m.why == Why::TooLarge && m.points.empty() && m.tris.empty() && m.parts.empty());
    }

    // ---- one nickname, a ship and a solar (HD Edition's `depot`): the kind asked for picks the model; and a part's wire lines,
    // a line naming a vertex past the library's left out, the others kept
    {
        Utf w;
        Leaf(w, "VMeshLibrary\\d.vms\\VMeshData", MeshData(Box(1, 2, 3, 1, 1, 1)));
        Leaf(w, "MultiLevel\\Level0\\VMeshPart\\VMeshRef", RefBytes(ModelCrc("d.vms"), 0, 8));
        std::vector<uint8_t> lines;
        Put<uint32_t>(lines, 0, 16), Put<uint32_t>(lines, 4, ModelCrc("d.vms")), Put<uint16_t>(lines, 8, 1), Put<uint16_t>(lines, 10, 3);
        Put<uint16_t>(lines, 12, 6), Put<uint16_t>(lines, 14, 7);
        const uint16_t ends[] = {2, 0, 0, 7, 0, 1}; // (from vertex 1: the second line's end is vertex 8 of 8)
        for (int i = 0; i < 6; ++i)
            Put<uint16_t>(lines, 16 + 2 * i, ends[i]);
        Leaf(w, "VMeshWire\\VWireData", lines);
        MemFiles two;
        two.Text("EXE\\freelancer.ini", "[Data]\nships = s.ini\nsolar = o.ini\n");
        two.Text("DATA\\s.ini", "[Ship]\nnickname = depot\nDA_archetype = ship.cmp\n");
        two.Text("DATA\\o.ini", "[Solar]\nnickname = depot\nDA_archetype = solar.3db\n");
        two.f["data\\ship.cmp"] = cmp;
        two.f["data\\solar.3db"] = w.Build();
        Tables both;
        const uint32_t id = flhash::CreateId("depot");
        const Model ship = ModelOf(both, two, Kind::Ship, id, Lines::None), solar = ModelOf(both, two, Kind::Solar, id, Lines::Too);
        CHECK(ship.ok() && ship.file == "DATA\\ship.cmp" && ship.points.size() == 20);
        CHECK(solar.ok() && solar.file == "DATA\\solar.3db" && solar.points.size() == 8);
        CHECK(ModelOf(both, two, Kind::Mine, id, Lines::None).why == Why::NoData);
        CHECK((solar.wire == std::vector<uint32_t>{0, 1, 1, 2}) && solar.wirePoints.size() == 3);
    }

    // ---- the same text on another thread (the look worker) and again on this one
    {
        std::string there;
        std::thread th([&] { there = Text(at("ok_cmp")); });
        th.join();
        CHECK(there == Text(at("ok_cmp")));
    }

    // ---- broken files: every truncation of the whole file, and of every leaf, reads without a fault
    {
        size_t okCount = 0;
        for (size_t n = 0; n <= cmp.size(); ++n)
            okCount += FromLeaves(utf::LeavesOf(std::vector<uint8_t>(cmp.begin(), cmp.begin() + static_cast<std::ptrdiff_t>(n)))).ok();
        CHECK(okCount >= 1); // the whole file at least
        const std::vector<utf::Leaf> leaves = utf::LeavesOf(cmp);
        int faults = 0;
        for (size_t i = 0; i < leaves.size(); ++i)
            for (size_t n = 0; n < leaves[i].data.size(); ++n)
            {
                std::vector<utf::Leaf> cut = leaves;
                cut[i].data.resize(n);
                const Shape c = FromLeaves(cut);
                faults += c.ok() && c.verts > 20;
            }
        CHECK(faults == 0);
    }

    // ---- the test install: the boxes the threat sphere prototype logged in its rounds (instances 4, 11, 12 FLController.log)
    if (!NeedInstall("the prototype's logged ship boxes"))
        return;
    DiskFiles disk;
    disk.root = g_test.install;
    Table live;
    CHECK(ReadTable(disk, live, Kind::Ship));
    struct Ref
    {
        const char* nick;
        size_t verts;
        float box[3], mid[3];
    };
    const Ref refs[] = {
        {"ge_fighter", 2130, {10.6f, 7.4f, 13.3f}, {-0.0f, -0.2f, 2.4f}},  // the Starflier
        {"li_elite", 2574, {13.9f, 6.0f, 15.0f}, {0.0f, -0.5f, 1.0f}},     // the Defender
        {"rh_freighter", 4944, {9.5f, 11.5f, 23.7f}, {0.0f, 1.6f, 0.3f}},  // the Humpback
        {"bh_elite", 3027, {10.5f, 15.1f, 18.1f}, {9e9f, 9e9f, 9e9f}},      // (no middle logged)
        {"co_elite2", 1944, {19.4f, 13.2f, 8.9f}, {9e9f, 9e9f, 9e9f}},      // pi_vheavy_fighter.cmp
    };
    for (const Ref& r : refs)
    {
        const Shape h = Resolve(live, disk, flhash::CreateId(r.nick));
        CHECK(h.ok());
        CHECK(h.verts == r.verts);
        float c[3];
        h.Middle(c);
        for (int i = 0; i < 3; ++i)
        {
            CHECK_NEAR(h.hi[i] - h.lo[i], r.box[i], 0.051);
            if (r.mid[i] < 1e9f)
                CHECK_NEAR(c[i], r.mid[i], 0.051);
        }
    }
}
