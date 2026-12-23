// An archetype's model read through the caller's Files, and its outline: shipshape.h. The file's layout (UTF leaves:
// Cmpnd\Cons joints, Level0 VMeshRef, VMeshData, VWireData): docs\game\input.md "NPC ship and rank icons", "A model's file".
#include "shipshape.h"

#include "flhash.h"
#include "ini.h"
#include "str.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace shipshape
{
using str::Lower;

const char* WhyName(Why w)
{
    switch (w)
    {
    case Why::None: return "resolved";
    case Why::NoData: return "no data";
    case Why::NotInData: return "not in the data";
    case Why::NoModelLine: return "no DA_archetype";
    case Why::NoFile: return "no model file";
    case Why::NotUtf: return "not a UTF file";
    case Why::NoMesh: return "no Level0 mesh";
    case Why::NoVertices: return "no vertices";
    case Why::TooLarge: return "too large a model";
    }
    return "?";
}

namespace
{
// "\a\b\c" -> {"a", "b", "c"}, lower case.
std::vector<std::string> PathParts(const std::string& path)
{
    std::vector<std::string> out;
    std::string cur;
    for (char ch : path)
        if (ch == '\\' || ch == '/')
        {
            if (!cur.empty())
                out.push_back(Lower(cur)), cur.clear();
        }
        else
            cur += ch;
    if (!cur.empty())
        out.push_back(Lower(cur));
    return out;
}
std::string CString(const Bytes& d, size_t o = 0, size_t max = 0x7FFFFFFF)
{
    std::string s;
    for (size_t i = o; i < d.size() && i - o < max && d[i]; ++i)
        s += static_cast<char>(d[i]);
    return Lower(s);
}

// A pose: rotation (row-major, applied as m * v) and translation.
struct Pose
{
    float r[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    float t[3] = {0, 0, 0};
};
void Apply(const float m[9], const float v[3], float out[3])
{
    for (int i = 0; i < 3; ++i)
        out[i] = m[i * 3] * v[0] + m[i * 3 + 1] * v[1] + m[i * 3 + 2] * v[2];
}
// a x b, both by rows
void Turned(const float a[9], const float b[9], float out[9])
{
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            out[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j];
}
// A part's point placed in the object's frame; false: no number (a broken joint)
bool Place(const Pose& w, const P3& p, P3& out)
{
    Apply(w.r, p.v, out.v);
    for (int k = 0; k < 3; ++k)
        out.v[k] += w.t[k];
    return std::isfinite(out.v[0]) && std::isfinite(out.v[1]) && std::isfinite(out.v[2]);
}

// the digit of a hardpoint HpEngine0<digit> (lower case); 0: another's name
int EngineNumber(const std::string& name)
{
    return name.size() == 10 && name.compare(0, 9, "hpengine0") == 0 && name[9] >= '1' && name[9] <= '9' ? name[9] - '0' : 0;
}
// How wide the hindmost tenth of a part is (m): the smaller side of its points' box from `from` on; 0: no points
float TailSize(const std::vector<P3>& points, size_t from)
{
    float z0 = 1e30f, z1 = -1e30f;
    for (size_t i = from; i < points.size(); ++i)
        z0 = std::min(z0, points[i].v[2]), z1 = std::max(z1, points[i].v[2]);
    float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
    for (size_t i = from; i < points.size(); ++i)
        if (points[i].v[2] >= z1 - 0.1f * (z1 - z0))
        {
            lo[0] = std::min(lo[0], points[i].v[0]), hi[0] = std::max(hi[0], points[i].v[0]);
            lo[1] = std::min(lo[1], points[i].v[1]), hi[1] = std::max(hi[1], points[i].v[1]);
        }
    return z1 >= z0 ? std::min(hi[0] - lo[0], hi[1] - lo[1]) : 0;
}

// One part's Level0 mesh into `m`. Its vertices: those the reference counts and those its triangles name (some mods' files count
// 0 and draw right: the game draws by the meshes).
bool AddMesh(const Library& l, const MeshRef& ref, const Pose& w, Model& m)
{
    std::vector<uint32_t> tris; // (from the reference's first vertex)
    uint32_t lo = ref.vertices ? 0 : 0xFFFFFFFFu, hi = ref.vertices;
    size_t at = ref.firstIndex;
    Library::Mesh mesh;
    for (size_t k = ref.firstMesh; k < size_t(ref.firstMesh) + ref.meshes && l.MeshAt(k, mesh); ++k)
    {
        uint16_t i[3];
        for (size_t t = 0; t + 2 < mesh.indices && l.Triangle(at + t, i); t += 3)
            for (uint16_t v : i)
                tris.push_back(uint32_t(mesh.start) + v), lo = std::min(lo, tris.back()), hi = std::max(hi, tris.back() + 1);
        at += mesh.indices;
        if (m.tris.size() + tris.size() > 3 * kMostTris)
            return m.why = Why::TooLarge, false;
    }
    const size_t before = m.points.size();
    std::vector<uint32_t> place(hi > lo ? hi - lo : 0, 0xFFFFFFFFu); // a vertex -> its point; none: past the end, or no number
    for (uint32_t v = lo; v < hi; ++v)
    {
        P3 own, p;
        if (l.Position(size_t(ref.firstVertex) + v, own) && Place(w, own, p))
            place[v - lo] = static_cast<uint32_t>(m.points.size()), m.points.push_back(p);
    }
    for (size_t t = 0; t < tris.size(); t += 3)
    {
        const uint32_t a = place[tris[t] - lo], b = place[tris[t + 1] - lo], c = place[tris[t + 2] - lo];
        if (a != 0xFFFFFFFFu && b != 0xFFFFFFFFu && c != 0xFFFFFFFFu)
            m.tris.insert(m.tris.end(), {a, b, c});
    }
    return m.points.size() > before;
}

// One part's own wire lines (meshdata.h) into `m`, placed. All or none of a part: a joint that is no number gives none
void AddWire(const std::map<uint32_t, const Bytes*>& libs, const Bytes& wire, const Pose& w, Model& m)
{
    uint32_t lib = 0;
    Library l;
    if (!WireLibrary(wire, lib))
        return;
    const auto li = libs.find(lib);
    if (li == libs.end() || !l.Open(*li->second))
        return;
    WireLines own;
    (void)ReadWire(l, wire, own); // (a file cut short still gives the lines it has)
    const size_t base = m.wirePoints.size();
    for (const P3& q : own.points)
    {
        P3 p;
        if (!Place(w, q, p))
            return m.wirePoints.resize(base);
        m.wirePoints.push_back(p);
    }
    for (uint32_t i : own.index)
        m.wire.push_back(static_cast<uint32_t>(base) + i);
}
} // namespace

Model ReadModel(const std::vector<utf::Leaf>& leaves, Lines lines)
{
    Model m;
    if (leaves.empty())
        return m.why = Why::NotUtf, m;
    std::map<uint32_t, const Bytes*> libs; // VMeshData by its library's CRC: the first of two of one name, as the game keeps
                                           // it (RendComp.dll 0x6C2DD20: a CRC already there is the one returned)
    std::map<std::string, const Bytes*> wires; // top node -> its VWireData
    std::map<std::string, Joint> cons;                    // child object (lower case) -> its joint
    std::map<std::string, std::string> objName, fileName; // Cmpnd\<part> -> object name, file name
    std::map<std::string, const Bytes*> refs;             // top node -> its Level0 VMeshRef
    struct Spot
    {
        bool ok = false;
        P3 at;
        float turn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    };
    std::map<std::pair<std::string, std::string>, Spot> spots; // (top node, hardpoint) -> its place on the part: the engines' (Lines::Too: every one)
    const Bytes* firstRef = nullptr;                      // the file's first (a file of one part)
    bool cmpnd = false;
    for (const utf::Leaf& l : leaves)
    {
        const std::vector<std::string> p = PathParts(l.path);
        if (p.empty())
            continue;
        const std::string& last = p.back();
        if (last == "vmeshdata" && p.size() >= 2)
            libs.emplace(ModelCrc(p[p.size() - 2]), &l.data);
        else if (p.size() == 3 && p[0] == "cmpnd" && p[1] == "cons")
        {
            for (Joint& j : ReadJoints(last, l.data))
                j.parent = Lower(j.parent), cons[Lower(j.child)] = j;
        }
        else if (p.size() == 3 && p[0] == "cmpnd" && (last == "object name" || last == "file name"))
        {
            cmpnd = true;
            (last == "object name" ? objName : fileName)[p[1]] = CString(l.data);
        }
        else if (last == "vmeshref")
        {
            bool multi = false, level0 = false;
            for (const std::string& part : p)
                multi |= part == "multilevel", level0 |= part == "level0";
            if (level0 || !multi)
                refs.emplace(p[0], &l.data), firstRef = firstRef ? firstRef : &l.data;
        }
        else if (last == "vwiredata" && lines == Lines::Too)
            wires.emplace(p[0], &l.data);
        else if (p.size() >= 4 && p[p.size() - 4] == "hardpoints" && (last == "position" || last == "orientation"))
        {
            // <part's node>\Hardpoints\Fixed | Revolute\<name>\Position: 3 floats, Orientation: 9, by rows (a file of one part: no node)
            const std::string& name = p[p.size() - 2];
            if (lines != Lines::Too && !EngineNumber(name))
                continue;
            Spot& s = spots[{p.size() > 4 ? p[0] : std::string(), name}];
            if (last == "position")
                s.ok = s.ok || ReadAt(l.data, 0, s.at); // (the game finds a name's first)
            else if (float turn[9]; ReadAt(l.data, 0, turn))
                memcpy(s.turn, turn, sizeof s.turn);
        }
    }
    std::vector<std::pair<std::string, std::string>> parts; // (object, its node)
    if (cmpnd)
    {
        for (const auto& [part, obj] : objName)
            if (const auto f = fileName.find(part); f != fileName.end())
                parts.push_back({obj, f->second});
    }
    else
        parts.push_back({"root", std::string()});
    auto world = [&](const std::string& obj) {
        Pose w;
        std::string cur = obj;
        for (int depth = 0; depth < 32; ++depth) // (a joint loop in a broken file ends here)
        {
            const auto it = cons.find(cur);
            if (it == cons.end())
                break;
            Pose n;
            Turned(it->second.turn, w.r, n.r);
            Apply(it->second.turn, w.t, n.t);
            for (int i = 0; i < 3; ++i)
                n.t[i] += it->second.origin[i];
            w = n;
            cur = it->second.parent;
        }
        return w;
    };
    bool meshes = false; // a part's mesh reference named a library of the file
    for (const auto& [obj, node] : parts)
    {
        const Pose w = world(obj);
        Part part;
        part.object = obj, part.tri0 = m.tris.size(), part.wire0 = m.wire.size();
        memcpy(part.at.v, w.t, sizeof w.t), memcpy(part.turn, w.r, sizeof w.r);
        const size_t point0 = m.points.size();
        const auto ri = refs.find(node);
        const Bytes* bytes = node.empty() ? firstRef : ri != refs.end() ? ri->second : nullptr;
        MeshRef ref;
        if (bytes && ReadRef(*bytes, ref))
            if (const auto li = libs.find(ref.library); li != libs.end())
            {
                meshes = true;
                Library l;
                if (l.Open(*li->second))
                    m.strideOther += l.strideOther, part.read = AddMesh(l, ref, w, m);
            }
        if (const auto wi = node.empty() ? wires.begin() : wires.find(node); wi != wires.end())
            AddWire(libs, *wi->second, w, m);
        Engine e;
        e.size = TailSize(m.points, point0);
        for (auto s = spots.lower_bound({node, std::string()}); s != spots.end() && s->first.first == node; s = spots.erase(s)) // (two parts of one file: its first)
        {
            Mount q;
            q.name = flhash::CreateId(s->first.second), q.part = static_cast<int>(m.parts.size());
            Turned(w.r, s->second.turn, q.turn);
            if (!s->second.ok || !Place(w, s->second.at, q.at))
                continue;
            if (e.n = EngineNumber(s->first.second); e.n)
                e.at = q.at, m.engines.push_back(e);
            if (lines == Lines::Too)
                m.mounts.push_back(q);
        }
        part.tri1 = m.tris.size(), part.wire1 = m.wire.size();
        m.parts.push_back(std::move(part));
        if (m.why == Why::TooLarge || m.points.size() > kMostPoints || m.wirePoints.size() > kMostPoints || m.wire.size() > 2 * kMostTris)
        {
            m = Model(); // (none of it: what is drawn for it is the stand-in)
            return m.why = Why::TooLarge, m;
        }
    }
    // (by their numbers, each once: the game finds a name's first)
    std::stable_sort(m.engines.begin(), m.engines.end(), [](const Engine& a, const Engine& b) { return a.n < b.n; });
    m.engines.erase(std::unique(m.engines.begin(), m.engines.end(), [](const Engine& a, const Engine& b) { return a.n == b.n; }), m.engines.end());
    for (Engine& e : m.engines)
        for (const Engine& o : m.engines)
            if (const float d = std::hypot(e.at.v[0] - o.at.v[0], e.at.v[1] - o.at.v[1]); &o != &e && d > 0)
                e.size = std::min(e.size, d);
    std::map<std::string, int> at; // object (lower case) -> its part
    for (size_t i = 0; i < m.parts.size(); ++i)
        at.emplace(Lower(m.parts[i].object), static_cast<int>(i));
    for (Part& part : m.parts)
        if (const auto j = cons.find(Lower(part.object)); j != cons.end())
            if (const auto on = at.find(j->second.parent); on != at.end())
                part.parent = on->second;
    m.why = !meshes ? Why::NoMesh : m.points.size() < 4 ? Why::NoVertices : Why::None;
    return m;
}

Shape OutlineOf(const Model& m)
{
    Shape s;
    s.why = m.why, s.detail = m.detail, s.nick = m.nick, s.model = m.file;
    s.parts = static_cast<int>(m.parts.size()), s.strideOther = m.strideOther;
    for (const Part& p : m.parts)
        s.partsRead += p.read;
    const std::vector<P3>& all = m.points;
    s.verts = all.size();
    if (!m.ok())
        return s;
    // (an axis at a time: with the three axes in the inner loop MSVC 14.44 /O2 gave a wrong box in x and y, seen over 115 ships)
    for (int i = 0; i < 3; ++i)
    {
        float lo = 1e30f, hi = -1e30f;
        for (const P3& p : all)
            lo = std::min(lo, p.v[i]), hi = std::max(hi, p.v[i]);
        s.lo[i] = lo, s.hi[i] = hi;
    }
    for (int k = 0; k < kDirs; ++k)
    {
        float d[3];
        Dir(k, d);
        size_t bi = 0;
        float bd = -1e30f;
        for (size_t i = 0; i < all.size(); ++i)
        {
            const float dot = all[i].v[0] * d[0] + all[i].v[1] * d[1] + all[i].v[2] * d[2];
            if (dot > bd)
                bd = dot, bi = i;
        }
        memcpy(s.pts[k], all[bi].v, sizeof s.pts[k]);
    }
    return s;
}

Shape FromLeaves(const std::vector<utf::Leaf>& leaves) { return OutlineOf(ReadModel(leaves, Lines::None)); }

// Where each kind's rows stand: the [Data] key that names its files, the section its rows are (none: every section's that
// names a model, so a motor of a gun's nickname hides no gun)
namespace
{
struct KindRow
{
    const char *key, *section;
};
constexpr KindRow kKindRows[] = {{"ships", "ship"}, {"solar", "solar"}, {"equipment", "mine"}, {"equipment", nullptr}};
static_assert(std::size(kKindRows) == kKinds && static_cast<int>(Kind::Mounted) + 1 == kKinds, "a row for each kind");
} // namespace

bool TableStep(Tables& tables, const Files& files, Kind kind)
{
    const size_t k = static_cast<size_t>(kind);
    if (tables.read[k])
        return true;
    const std::string key = kKindRows[k].key;
    auto each = [&](auto with) { // (every kind whose rows stand in these files)
        for (size_t i = 0; i < kKinds; ++i)
            if (key == kKindRows[i].key)
                with(tables.of[i], kKindRows[i].section, tables.read[i]);
    };
    auto whole = [&](const std::string lacks) { // (`lacks`: none of it read, the missing link; "": read)
        each([&](Table& t, const char*, bool& read) { t.why = lacks.empty() ? Why::None : Why::NoData, t.detail = lacks, read = true; });
        tables.now.erase(key);
        return true;
    };
    const auto [now, first] = tables.now.try_emplace(key);
    Tables::Reading& r = now->second;
    Bytes b;
    if (first)
    {
        if (!files.Read("EXE\\freelancer.ini", b))
            return whole("EXE\\freelancer.ini");
        for (const ini::Section& s : ini::Parse(std::vector<char>(b.begin(), b.end())))
            if (s.type == "data")
                for (const std::string& v : s.All(key.c_str()))
                    r.files.push_back("DATA\\" + v);
        return r.files.empty() && whole("EXE\\freelancer.ini [Data] " + key);
    }
    const bool there = files.Read(r.files[r.at], b);
    each([&](Table& t, const char*, bool&) { ++t.files, t.filesMissing += !there; });
    if (there)
        for (const ini::Section& s : ini::Parse(std::vector<char>(b.begin(), b.end())))
        {
            const std::string* nick = s.Get("nickname");
            const std::string* da = s.Get("da_archetype");
            if (!nick)
                continue;
            const bool model = da && !da->empty();
            Table::Row row;
            if (const std::string* child = s.Get("hp_child"))
                row.child = flhash::CreateId(*child);
            row.nick = *nick;
            if (model)
                row.model = "DATA\\" + *da;
            if (const std::string* type = s.Get("type"))
                row.type = *type;
            if (const std::string* n = s.Get("num_exhaust_nozzles"))
                row.nozzles = std::atoi(n->c_str());
            each([&](Table& t, const char* section, bool&) {
                if ((section ? s.type == section : model) && !t.rows.emplace(flhash::CreateId(*nick), row).second)
                    ++t.duplicates;
            });
        }
    if (++r.at < r.files.size())
        return false;
    const Table& t = tables.of[k];
    return whole(t.files == t.filesMissing ? r.files.front() : "");
}

const Table& TableOf(Tables& tables, const Files& files, Kind kind)
{
    while (!TableStep(tables, files, kind))
        ;
    return tables.of[static_cast<size_t>(kind)];
}

bool ReadTable(const Files& files, Table& out, Kind kind)
{
    Tables one;
    out = TableOf(one, files, kind);
    return out.why == Why::None;
}

Shape Resolve(const Table& table, const Files& files, uint32_t arch)
{
    return OutlineOf(ModelOf(table, files, arch, Lines::None));
}

Model ModelOf(Tables& tables, const Files& files, Kind kind, uint32_t arch, Lines lines)
{
    return ModelOf(TableOf(tables, files, kind), files, arch, lines);
}

Model ModelOf(const Table& table, const Files& files, uint32_t arch, Lines lines)
{
    Model m;
    if (table.why != Why::None)
        return m.why = table.why, m.detail = table.detail, m;
    const auto it = table.rows.find(arch);
    if (it == table.rows.end())
    {
        char id[16];
        snprintf(id, sizeof id, "%08X", arch);
        return m.why = Why::NotInData, m.detail = id, m;
    }
    const Table::Row& r = it->second;
    Bytes b;
    if (r.model.empty())
        m.why = Why::NoModelLine, m.detail = r.nick;
    else if (!files.Read(r.model, b))
        m.why = Why::NoFile, m.detail = r.model;
    else
    {
        m = ReadModel(utf::LeavesOf(b), lines), m.detail = m.ok() ? "" : r.model;
        while (!m.engines.empty() && m.engines.back().n > r.nozzles)
            m.engines.pop_back();
    }
    m.nick = r.nick, m.file = r.model, m.type = r.type, m.child = r.child;
    return m;
}

std::string Text(const Shape& s)
{
    char b[512];
    if (!s.ok())
        snprintf(b, sizeof b, "%s %s: NO OUTLINE: %s (%s)", s.nick.c_str(), s.model.c_str(), WhyName(s.why), s.detail.c_str());
    else
    {
        float c[3];
        s.Middle(c);
        snprintf(b, sizeof b, "%s %s: %zu vertices, %d of %d parts, box %.1f x %.1f x %.1f m about %.1f, %.1f, %.1f", s.nick.c_str(),
                 s.model.c_str(), s.verts, s.partsRead, s.parts, s.hi[0] - s.lo[0], s.hi[1] - s.lo[1], s.hi[2] - s.lo[2], c[0], c[1], c[2]);
    }
    return b;
}
} // namespace shipshape
