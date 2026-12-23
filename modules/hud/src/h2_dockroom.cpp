// h2_dockroom.h: the engine's walk, each call guarded.
#include "h2_dockroom.h"

#include "common.h"
#include "game/flhash.h"
#include "game/ini.h"
#include "game/shipshape.h"
#include "game/utf.h"
#include "hook.h"
#include "str.h"

#include <algorithm>
#include <cstring>
#include <set>

namespace h2dockroom
{
namespace
{
// Engine's slots (Freelancer-Decomp engine\engbase.h; the numbers the mod's own calls stand on: docs\game\bases.md)
constexpr int kRelease = 15, kNameOf = 16, kArchetypeOf = 25, kPlaceOf = 40, kNextRoot = 52;
constexpr int kMostThings = 4096;
struct Name
{
    const char* text;
    unsigned long crc;
};
bool NextRaw(void* engine, int& inst)
{
    __try
    {
        inst = VCall<int>(engine, kNextRoot, inst);
        return inst != -1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool ReadRaw(void* engine, int inst, char (&name)[160], Thing& t)
{
    __try
    {
        const float* m = VCall<const float*>(engine, kPlaceOf, inst);
        void* a = VCall<void*>(engine, kArchetypeOf, inst);
        if (!m || !a || a == reinterpret_cast<void*>(-1))
            return false;
        Name n = {};
        VCall<void*>(engine, kNameOf, &n, a);
        strncpy_s(name, n.text ? n.text : "", _TRUNCATE);
        VCall<unsigned long>(engine, kRelease, a);
        memcpy(t.at.r, m, 36), memcpy(t.at.p, m + 9, 12);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
} // namespace

void Things(void* engine, std::vector<Thing>& out)
{
    out.clear();
    int inst = -1;
    for (int i = 0; i < kMostThings && NextRaw(engine, inst); ++i)
    {
        Thing t;
        char name[160] = {};
        t.instance = inst;
        if (ReadRaw(engine, inst, name, t))
            t.name = name, out.push_back(std::move(t));
    }
}

namespace
{
using str::Lower;
using Bytes = std::vector<uint8_t>;
std::vector<ini::Section> Ini(const reticlelook::Files& files, const std::string& path)
{
    Bytes b;
    return files.Read(path, b) ? ini::Parse(std::vector<char>(b.begin(), b.end())) : std::vector<ini::Section>();
}
bool Ends(const std::string& s, const std::string& with) { return s.size() >= with.size() && s.compare(s.size() - with.size(), with.size(), with) == 0; }

// The room's scripts: every value of its file's [Room_Info] that names one
std::vector<std::string> Scripts(const reticlelook::Files& files, const std::vector<ini::Section>& exe, unsigned base, const std::string& room, std::string& why)
{
    std::vector<std::string> out;
    std::string baseFile;
    for (const ini::Section& d : exe)
        if (d.type == "data")
            for (const std::string& u : d.All("universe"))
                for (const ini::Section& s : Ini(files, "DATA\\" + u))
                    if (const std::string *nick = s.Get("nickname"), *file = s.Get("file"); s.type == "base" && nick && file && flhash::CreateId(*nick) == base)
                        baseFile = "DATA\\" + *file;
    if (baseFile.empty())
        return why = "the base is in no universe file", out;
    const std::string key = Lower(room);
    for (const ini::Section& s : Ini(files, baseFile))
    {
        const std::string *nick = s.Get("nickname"), *file = s.Get("file");
        if (s.type != "room" || !nick || !file || (Lower(*nick) != key && !Ends(Lower(*nick), "_" + key)))
            continue;
        for (const ini::Section& r : Ini(files, "DATA\\" + *file))
            for (size_t i = 0; r.type == "room_info" && i < r.kv.size(); ++i)
                for (const std::string& v : ini::Fields(r.kv[i].second))
                    if (Ends(Lower(v), ".thn"))
                        out.push_back("DATA\\" + v);
    }
    if (out.empty())
        why = "the room names no script";
    return out;
}
// the words of a script (compiled or text: its strings stand in it as they are)
void Words(const Bytes& b, std::set<std::string>& out)
{
    std::string w;
    for (size_t i = 0; i <= b.size(); ++i)
    {
        const char c = i < b.size() ? static_cast<char>(b[i]) : '\0';
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')
            w += c;
        else if (!w.empty())
            out.insert(Lower(w)), w.clear();
    }
}
// the see-through meshes' triangles made into nothing: their three corners one
void Solid(std::vector<utf::Leaf>& leaves)
{
    std::set<uint32_t> clear;
    for (const utf::Leaf& l : leaves)
    {
        const std::string p = Lower(l.path);
        if (p.rfind("\\material library\\", 0) != 0 || !Ends(p, "\\type"))
            continue;
        const std::string type(reinterpret_cast<const char*>(l.data.data()), strnlen(reinterpret_cast<const char*>(l.data.data()), l.data.size()));
        if (type.find("Ot") != std::string::npos)
            clear.insert(shipshape::ModelCrc(l.path.substr(18, l.path.size() - 18 - 5)));
    }
    for (utf::Leaf& l : leaves)
    {
        shipshape::Library lib;
        if (clear.empty() || !Ends(Lower(l.path), "\\vmeshdata") || !lib.Open(l.data))
            continue;
        size_t at = 0;
        shipshape::Library::Mesh m;
        for (size_t i = 0; lib.MeshAt(i, m); at += m.indices, ++i)
            for (size_t k = 0; clear.count(m.material) && k + 2 < m.indices; k += 3)
                if (uint16_t t[3]; lib.Triangle(at + k, t))
                    t[1] = t[2] = t[0], memcpy(l.data.data() + lib.indexAt + 2 * (at + k), t, 6);
    }
}
std::string RootName(const std::vector<utf::Leaf>& leaves)
{
    for (const utf::Leaf& l : leaves)
        if (Lower(l.path) == "\\cmpnd\\root\\file name")
            return Lower(std::string(reinterpret_cast<const char*>(l.data.data()), strnlen(reinterpret_cast<const char*>(l.data.data()), l.data.size())));
    return std::string();
}
} // namespace

void Job(const reticlelook::Files& files, Read& r)
{
    const std::vector<ini::Section> exe = Ini(files, "EXE\\freelancer.ini");
    std::set<std::string> words;
    for (const std::string& s : Scripts(files, exe, r.base, r.room, r.why))
        if (Bytes b; files.Read(s, b))
            Words(b, words);
    std::set<std::string> models;
    for (const ini::Section& d : exe)
        if (d.type == "data")
            for (const std::string& p : d.All("petaldb"))
                for (const ini::Section& s : Ini(files, "DATA\\" + p))
                    for (const std::string& v : s.All("room"))
                        if (const std::vector<std::string> f = ini::Fields(v); f.size() >= 2 && words.count(Lower(f[0])))
                            models.insert("DATA\\" + f[1]);
    if (models.empty() && r.why.empty())
        r.why = "the room's scripts name no model of a room";
    std::string tried;
    for (const std::string& path : models)
    {
        Bytes b;
        if (!files.Read(path, b))
            continue;
        std::vector<utf::Leaf> leaves = utf::LeavesOf(b);
        for (utf::Leaf& l : leaves) // (the tree's root has a name of its own, a stroke: one is enough)
            l.path.erase(0, std::min(l.path.find_first_not_of('\\'), l.path.size())), l.path.insert(0, 1, '\\');
        const std::string root = RootName(leaves);
        tried += " " + root;
        for (const Thing& t : r.things)
        {
            if (root.empty() || Lower(t.name) != root)
                continue;
            Solid(leaves);
            const shipshape::Model m = shipshape::ReadModel(leaves, shipshape::Lines::None);
            const auto put = [&](uint32_t i) {
                const float *v = m.points[i].v, *q = t.at.r;
                return dockcam::V3{q[0] * v[0] + q[1] * v[1] + q[2] * v[2] + t.at.p[0], q[3] * v[0] + q[4] * v[1] + q[5] * v[2] + t.at.p[1], q[6] * v[0] + q[7] * v[1] + q[8] * v[2] + t.at.p[2]};
            };
            for (size_t i = 0; m.ok() && i + 2 < m.tris.size(); i += 3)
                r.walls.Add(put(m.tris[i]), put(m.tris[i + 1]), put(m.tris[i + 2]));
            r.file = path;
            break;
        }
    }
    r.walls.Build(r.mid, 95); // (farther than any camera of a room stands from its ship)
    if (!r.walls.ok() && r.why.empty())
        r.why = "the engine holds none of the room's models:" + (tried.empty() ? " not read" : tried);
}
} // namespace h2dockroom
