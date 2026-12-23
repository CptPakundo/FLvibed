// Reads how hits look from the game's data: shield, impact and hull effects, damage stages, curves and textures.
#include "hitlook.h"

#include "flhash.h"
#include "ini.h"
#include "str.h"
#include "log.h"
#include "utf.h"
#include "workerguard.h"

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <deque>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_map>

namespace hitlook
{
using str::Lower;
static std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }

// (in-tree, bit-identical to Common.dll's export: core\game\flhash.h)
static u32 CreateId(const std::string& nickname) { return flhash::CreateId(nickname); }

// ---------------------------------------------------------------- FLCRC32 (Alchemy name hashes)
// CRC-32 (init / final xor 0xFFFFFFFF) over alchemy.dll's OWN table (t[1] = 0x09073096; docs\game\README.md
// "Hit effects"), found in the loaded module by the CRC-table property t[i^j] = t[i] ^ t[j] and t[128] = 0xEDB88320.
// Null when the module is not loaded or holds none. (Reads the module's image only: the worker calls it.)
static const u32* FindAlchemyTable()
{
    const u32* table = nullptr;
    const auto base = reinterpret_cast<const u8*>(GetModuleHandleA("alchemy.dll"));
    if (!base)
        return nullptr;
    __try
    {
        const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
        const u32 size = nt->OptionalHeader.SizeOfImage;
        for (u32 o = 0; o + 1024 <= size; o += 4)
        {
            const u32* t = reinterpret_cast<const u32*>(base + o);
            if (t[0] != 0 || t[128] != 0xEDB88320u || t[1] == 0)
                continue;
            bool ok = true;
            for (int a = 1; a < 16 && ok; ++a)
                for (int c = 1; c < 16; ++c)
                    if (t[a ^ c] != (t[a] ^ t[c]))
                    {
                        ok = false;
                        break;
                    }
            if (ok)
            {
                table = t;
                break;
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        table = nullptr;
    }
    return table;
}

static u32 FlCrc(const u32* t, const std::string& s)
{
    if (!t)
        return 0;
    u32 c = 0xFFFFFFFFu;
    for (unsigned char ch : s)
        c = t[(c ^ ch) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// ---------------------------------------------------------------- .ale (Alchemy) parsing
// Format: research\repos\KnowledgeBase\docs\file-structures\utf\ale.md; tools\research\aledump.js is the reference reader.
struct Reader
{
    const std::vector<u8>& b;
    size_t p = 0;
    bool bad = false;
    bool Need(size_t n)
    {
        if (p + n > b.size())
            bad = true;
        return !bad;
    }
    u8 U8() { return Need(1) ? b[p++] : 0; }
    u16 U16()
    {
        if (!Need(2))
            return 0;
        u16 v;
        memcpy(&v, &b[p], 2);
        p += 2;
        return v;
    }
    u32 U32()
    {
        if (!Need(4))
            return 0;
        u32 v;
        memcpy(&v, &b[p], 4);
        p += 4;
        return v;
    }
    float F32()
    {
        if (!Need(4))
            return 0;
        float v;
        memcpy(&v, &b[p], 4);
        p += 4;
        return v;
    }
    std::string Str() // count includes the NUL; padded to an even byte count
    {
        const u16 n = U16();
        if (!Need(n))
            return {};
        std::string s(reinterpret_cast<const char*>(&b[p]), n);
        p += n + (n & 1);
        s.erase(std::find(s.begin(), s.end(), '\0'), s.end());
        return s;
    }
};

struct Prop
{
    u16 base = 0;
    std::string str;
    float f = 0;
    int i = 0;
    u32 blend[2] = {};
    std::vector<Key> keys;       // animated float (first set) / curve (value keys, or the default as one key)
    std::vector<ColorKey> color; // animated colour (first set)
};
struct Node
{
    std::string type;
    std::unordered_map<u32, Prop> props; // by FLCRC32 of the property name
};

static void ReadAnim(Reader& r, Prop& p, bool color)
{
    r.U8();
    const u8 n = r.U8();
    for (u8 i = 0; i < n && !r.bad; ++i)
    {
        r.F32(); // the set's key (first set used)
        r.U8();
        const u8 m = r.U8();
        for (u8 j = 0; j < m && !r.bad; ++j)
        {
            const float t = r.F32();
            if (color)
            {
                const float cr = r.F32(), cg = r.F32(), cb = r.F32();
                if (i == 0)
                    p.color.push_back({t, cr, cg, cb});
            }
            else
            {
                const float v = r.F32();
                if (i == 0)
                    p.keys.push_back({t, v});
            }
        }
    }
}
static void ReadCurve(Reader& r, Prop* p)
{
    r.U8();
    const u8 n = r.U8();
    for (u8 i = 0; i < n && !r.bad; ++i)
    {
        r.F32();
        const float def = r.F32();
        r.U16();
        const u16 m = r.U16();
        for (u16 j = 0; j < m && !r.bad; ++j)
        {
            const float t = r.F32(), v = r.F32();
            r.F32(), r.F32();
            if (p && i == 0)
                p->keys.push_back({t, v});
        }
        if (p && i == 0 && m == 0)
            p->keys.push_back({0, def});
    }
}

struct Ale
{
    std::unordered_map<u32, Node> nodes; // by FLCRC32 of Node_Name
    struct Instance
    {
        u32 flags, name;
        int parent, id;
    };
    struct Effect
    {
        std::string name;
        std::vector<Instance> inst;
        std::vector<std::pair<int, int>> pairs;
    };
    std::vector<Effect> effects;
};

// ---------------------------------------------------------------- game data
struct VisEffect
{
    std::string alchemy;
    u32 crc = 0;
    std::vector<std::string> textures;
};
// The tables and looks (audit 303_): built by the worker (PrepareAll), then handed to the game's thread, which alone
// reads and extends it from then on (a look no table names, built by a debug verb; DamageStages' cache).
struct Data
{
    std::string dataDir;      // DATA\ with its trailing backslash (ini::DataPath(""))
    const u32* crc = nullptr; // alchemy.dll's name-hash table; null: no look can be built
    std::unordered_map<std::string, std::string> effectVis; // [Effect] nickname -> vis_effect (lower case)
    std::unordered_map<std::string, VisEffect> vis;         // [VisEffect] nickname -> ...
    struct Tier
    {
        float damage;
        std::string effect;
    };
    std::unordered_map<u32, std::vector<Tier>> shieldTiers; // shield arch -> tiers (ascending damage)
    std::unordered_map<u32, std::string> munitionHit;       // munition arch -> munition_hit_effect
    std::unordered_map<u32, std::vector<Tier>> hullTiers;   // ship arch -> surface_hit_effects tiers (ascending damage)
    struct Fuse
    {
        float hitPts;
        std::string name;
    };
    std::unordered_map<u32, std::vector<Fuse>> shipFuses; // ship arch -> its damage fuses (lit below hitPts)
    std::unordered_map<std::string, std::vector<std::string>> fuseEffects; // non-death fuse -> start_effect effects
    std::unordered_map<u32, std::vector<DamageStage>> stages;              // ship arch -> built damage stages (cache)
    std::unordered_map<std::string, Look> looks;                           // by effect nickname (lower case)
    std::unordered_map<std::string, Ale> ales;                             // by DATA-relative path (lower case)
    std::unordered_map<std::string, size_t> pixels;                        // the layers' textures, by TexKey: into images
    std::deque<Pixels> images; // each decoded image once (a texture several looks name with other library lists: the same pixels)
    std::vector<std::string> notes; // what the build had to say: the worker logs nothing, the game's thread writes them
    bool published = false;         // on the game's thread: notes are logged at once
    double workerMs = 0;            // the worker's time
    size_t libsRead = 0, pixelBytes = 0;
};

static void Note(Data& d, const char* fmt, ...)
{
    char line[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    if (d.published)
        Log("%s", line);
    else
        d.notes.push_back(line);
}

static bool ParseAle(Data& d, const std::string& file, Ale& out)
{
    const auto leaves = utf::Leaves(Wide(file));
    const std::vector<u8>* nl = nullptr;
    const std::vector<u8>* el = nullptr;
    for (const auto& l : leaves)
    {
        const std::string p = Lower(l.path);
        if (p.size() >= 18 && p.compare(p.size() - 18, 18, "alchemynodelibrary") == 0)
            nl = &l.data;
        else if (p.size() >= 11 && p.compare(p.size() - 11, 11, "aleffectlib") == 0)
            el = &l.data;
    }
    if (!nl || !el || !d.crc)
        return false;
    const u32* crc = d.crc;
    const u32 kNodeName = FlCrc(crc, "Node_Name");
    Reader r{*nl};
    r.F32();
    const u32 count = r.U32();
    for (u32 i = 0; i < count && !r.bad; ++i)
    {
        Node n;
        n.type = r.Str();
        for (;;)
        {
            const u16 tp = r.U16();
            if (tp == 0 || r.bad)
                break;
            const u32 id = r.U32();
            Prop p;
            p.base = tp & 0x7FFF;
            switch (p.base)
            {
            case 0x001: p.i = (tp & 0x8000) ? 1 : 0; break;
            case 0x002: p.i = static_cast<int>(r.U32()); break;
            case 0x003: p.f = r.F32(); break;
            case 0x103: p.str = r.Str(); break;
            case 0x104: p.blend[0] = r.U32(), p.blend[1] = r.U32(); break;
            case 0x105:
                if (r.U32() >> 24)
                    for (int k = 0; k < 9; ++k)
                        ReadCurve(r, nullptr);
                break;
            case 0x200: ReadAnim(r, p, false); break;
            case 0x201: ReadAnim(r, p, true); break;
            case 0x202: ReadCurve(r, &p); break;
            default: r.bad = true; break;
            }
            if (!r.bad)
                n.props[id] = std::move(p);
        }
        const auto it = n.props.find(kNodeName);
        if (it != n.props.end())
            out.nodes[FlCrc(crc, it->second.str)] = std::move(n);
    }
    if (r.bad)
        Note(d, "hitlook: %s: node library unreadable", file.c_str());
    Reader e{*el};
    const float ver = e.F32();
    const u32 ecount = e.U32();
    for (u32 i = 0; i < ecount && !e.bad; ++i)
    {
        Ale::Effect fx;
        fx.name = e.Str();
        if (ver > 1.05f)
            for (int k = 0; k < 4; ++k)
                e.F32();
        const u32 ni = e.U32();
        for (u32 k = 0; k < ni && !e.bad; ++k)
        {
            Ale::Instance in;
            in.flags = e.U32(), in.name = e.U32();
            in.parent = static_cast<int>(e.U32()), in.id = static_cast<int>(e.U32());
            fx.inst.push_back(in);
        }
        const u32 np = e.U32();
        for (u32 k = 0; k < np && !e.bad; ++k)
        {
            const int s = static_cast<int>(e.U32()), t = static_cast<int>(e.U32());
            fx.pairs.emplace_back(s, t);
        }
        out.effects.push_back(std::move(fx));
    }
    return !r.bad && !e.bad;
}

static void ListInis(const std::string& dir, std::vector<std::string>& out, int depth = 0)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        const std::string n = fd.cFileName;
        if (n == "." || n == "..")
            continue;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && depth < 4)
            ListInis(dir + "\\" + n, out, depth + 1);
        else if (n.size() > 4 && _stricmp(n.c_str() + n.size() - 4, ".ini") == 0)
            out.push_back(dir + "\\" + n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

// ini::DataFiles for this DATA folder: the files EXE\freelancer.ini [Data] names for `key`, full paths in its order.
static std::vector<std::string> DataFilesIn(const std::string& dataDir, const char* key)
{
    std::vector<std::string> out;
    for (const auto& s : ini::Read(dataDir + "..\\EXE\\freelancer.ini"))
        if (s.type == "data")
            for (const auto& v : s.All(key))
                out.push_back(dataDir + v);
    return out;
}

// The tables from the game's files (the former Load: the same reads, only the DATA folder handed in).
static void LoadInto(Data& g)
{
    CostProbe probe(kLoad);
    if (!g.crc)
        Note(g, "hitlook: alchemy.dll CRC table not found");
    for (const auto& s : ini::Read(g.dataDir + "FX\\effects.ini"))
        if (s.type == "effect")
            if (const auto* n = s.Get("nickname"))
                if (const auto* v = s.Get("vis_effect"))
                    g.effectVis[Lower(*n)] = Lower(*v);
    std::vector<std::string> files;
    ListInis(g.dataDir + "FX", files);
    for (const auto& f : files)
        for (const auto& s : ini::Read(f))
            if (s.type == "viseffect")
                if (const auto* n = s.Get("nickname"))
                {
                    VisEffect v;
                    if (const auto* a = s.Get("alchemy"))
                        v.alchemy = *a;
                    if (const auto* c = s.Get("effect_crc"))
                        v.crc = static_cast<u32>(strtoll(c->c_str(), nullptr, 10));
                    v.textures = s.All("textures");
                    g.vis[Lower(*n)] = std::move(v);
                }
    for (const auto& s : ini::Read(g.dataDir + "EQUIPMENT\\st_equip.ini"))
        if (s.type == "shieldgenerator")
            if (const auto* n = s.Get("nickname"))
            {
                std::vector<Data::Tier> tiers;
                for (const auto& v : s.All("shield_hit_effects"))
                {
                    const auto f = ini::Fields(v);
                    if (f.size() >= 2)
                        tiers.push_back({static_cast<float>(atof(f[0].c_str())), Lower(f[1])});
                }
                std::sort(tiers.begin(), tiers.end(),
                          [](const Data::Tier& a, const Data::Tier& b) { return a.damage < b.damage; });
                if (!tiers.empty())
                    g.shieldTiers[CreateId(*n)] = std::move(tiers);
            }
    for (const auto& s : ini::Read(g.dataDir + "EQUIPMENT\\weapon_equip.ini"))
        if (s.type == "munition")
            if (const auto* n = s.Get("nickname"))
                if (const auto* h = s.Get("munition_hit_effect"))
                    g.munitionHit[CreateId(*n)] = Lower(*h);
    // ships (freelancer.ini [Data] ships = ...): surface_hit_effects = <damage>, <effect>... (the game picks one of the
    // tier's effects; all tiers of the stock ships share one visual and differ only in sound) and fuse = <name>, <t>,
    // <hit points> (the fuse lights when the hull drops below the hit points)
    for (const auto& f : DataFilesIn(g.dataDir, "ships"))
        for (const auto& s : ini::Read(f))
            if (s.type == "ship")
                if (const auto* n = s.Get("nickname"))
                {
                    const u32 id = CreateId(*n);
                    std::vector<Data::Tier> tiers;
                    for (const auto& v : s.All("surface_hit_effects"))
                    {
                        const auto fl = ini::Fields(v);
                        if (fl.size() >= 2)
                            tiers.push_back({static_cast<float>(atof(fl[0].c_str())), Lower(fl[1])});
                    }
                    std::sort(tiers.begin(), tiers.end(),
                              [](const Data::Tier& a, const Data::Tier& b) { return a.damage < b.damage; });
                    if (!tiers.empty())
                        g.hullTiers[id] = std::move(tiers);
                    for (const auto& v : s.All("fuse"))
                    {
                        const auto fl = ini::Fields(v);
                        if (fl.size() >= 3 && atof(fl[2].c_str()) > 0)
                            g.shipFuses[id].push_back({static_cast<float>(atof(fl[2].c_str())), Lower(fl[0])});
                    }
                }
    // fuses (freelancer.ini [Data] fuses = ...): [fuse] name / death_fuse, then its [start_effect] effect = ... sections
    for (const auto& f : DataFilesIn(g.dataDir, "fuses"))
    {
        std::string cur;
        for (const auto& s : ini::Read(f))
        {
            if (s.type == "fuse")
            {
                const auto* n = s.Get("name");
                const auto* d = s.Get("death_fuse");
                cur = n && !(d && Lower(*d) == "true") ? Lower(*n) : std::string();
                if (!cur.empty())
                    g.fuseEffects[cur];
            }
            else if (s.type == "start_effect" && !cur.empty())
                if (const auto* e = s.Get("effect"))
                    g.fuseEffects[cur].push_back(Lower(*e));
        }
    }
    Note(g, "hitlook: %zu effects, %zu visual effects, %zu shields, %zu munitions with hit effects, %zu ships with hull "
        "hit "
        "effects, %zu with damage fuses, %zu non-death fuses",
        g.effectVis.size(), g.vis.size(), g.shieldTiers.size(), g.munitionHit.size(), g.hullTiers.size(),
        g.shipFuses.size(), g.fuseEffects.size());
}

static float FirstMax(const Prop* p)
{
    if (!p || p->keys.empty())
        return 0;
    float m = p->keys[0].v;
    for (const auto& k : p->keys)
        m = std::max(m, k.v);
    return m;
}

static const Look* Build(Data& g, const std::string& effect)
{
    if (effect.empty())
        return nullptr;
    if (const auto it = g.looks.find(effect); it != g.looks.end())
        return it->second.ok() ? &it->second : nullptr;
    CostProbe probe(kBuild);
    Look& look = g.looks[effect];
    look.effect = effect;
    const auto ev = g.effectVis.find(effect);
    if (ev == g.effectVis.end())
        return nullptr;
    look.vis = ev->second;
    const auto vi = g.vis.find(ev->second);
    if (vi == g.vis.end() || vi->second.alchemy.empty())
        return nullptr;
    const VisEffect& v = vi->second;
    const std::string key = Lower(v.alchemy);
    auto ai = g.ales.find(key);
    if (ai == g.ales.end())
    {
        ai = g.ales.emplace(key, Ale{}).first;
        CostProbe parse(kParseAle);
        if (!ParseAle(g, g.dataDir + v.alchemy, ai->second))
            Note(g, "hitlook: %s not readable", v.alchemy.c_str());
    }
    const Ale& ale = ai->second;
    const Ale::Effect* fx = nullptr;
    const u32* crc = g.crc;
    for (const auto& e : ale.effects)
        if (FlCrc(crc, e.name) == v.crc || _stricmp(e.name.c_str(), ev->second.c_str()) == 0)
        {
            fx = &e;
            break;
        }
    if (!fx)
        return nullptr;
    const u32 kTex = FlCrc(crc, "BasicApp_TexName"), kColor = FlCrc(crc, "BasicApp_Color"),
              kAlpha = FlCrc(crc, "BasicApp_Alpha"), kSize = FlCrc(crc, "BasicApp_Size"),
              kBlend = FlCrc(crc, "BasicApp_BlendInfo"), kName = FlCrc(crc, "Node_Name"),
              kLife = FlCrc(crc, "Emitter_InitLifeSpan"), kInit = FlCrc(crc, "Emitter_InitialParticles"),
              kFreq = FlCrc(crc, "Emitter_Frequency"), kNodeLife = FlCrc(crc, "Node_LifeSpan");
    auto prop = [](const Node& n, u32 id) -> const Prop*
    {
        const auto it = n.props.find(id);
        return it == n.props.end() ? nullptr : &it->second;
    };
    for (const auto& in : fx->inst)
    {
        const auto ni = ale.nodes.find(in.name);
        if (in.flags || ni == ale.nodes.end())
            continue;
        const Node& n = ni->second;
        const Prop* tex = prop(n, kTex);
        if (!tex || tex->str.empty())
            continue;
        Layer l;
        if (const Prop* p = prop(n, kName))
            l.name = p->str;
        l.tex = tex->str;
        l.libs = v.textures;
        if (const Prop* p = prop(n, kBlend))
            l.additive = p->blend[1] == 2; // dest ONE
        if (const Prop* p = prop(n, kColor))
            l.color = p->color;
        if (const Prop* p = prop(n, kAlpha))
            l.alpha = p->keys;
        if (const Prop* p = prop(n, kSize))
            l.size = p->keys;
        int count = 0;
        for (const auto& pr : fx->pairs)
        {
            if (pr.second != in.id)
                continue;
            for (const auto& src : fx->inst)
            {
                if (src.id != pr.first)
                    continue;
                const auto si = ale.nodes.find(src.name);
                if (si == ale.nodes.end())
                    continue;
                l.life = std::max(l.life, FirstMax(prop(si->second, kLife)));
                l.rate = std::max(l.rate, FirstMax(prop(si->second, kFreq)));
                if (const Prop* p = prop(si->second, kInit))
                    count += p->i;
            }
        }
        if (l.life <= 0)
            if (const Prop* p = prop(n, kNodeLife))
                l.life = std::min(p->f, 3.0f);
        l.count = std::max(1, count);
        look.layers.push_back(std::move(l));
    }
    return look.ok() ? &look : nullptr;
}

// ---------------------------------------------------------------- the worker's hand-over (Prepare, below)
enum : long
{
    kIdle,     // not started
    kBuilding, // the worker runs
    kBuilt,    // the worker is done: g_building is complete, the game's thread takes it over at its next Prepare
    kReady,    // taken over: g_data
    kNoWorker, // no thread could be made, or its build faulted: every query answers "unknown"
    kFaulted   // the worker's build faulted (g_fault): the game's thread says so at its next Prepare, then kNoWorker
};
static std::atomic<long> g_state{kIdle};
static Data* g_building = nullptr; // the worker's, until kBuilt (written before the release store of kBuilt)
static Data* g_data = nullptr;     // the game's thread's, from kReady
static bool g_saidNotReady = false;

// The tables and looks the queries read, or null (not ready: said once, the queries answer "unknown").
static Data* Published()
{
    if (!g_data && !g_saidNotReady)
        g_saidNotReady = true, Log("hitlook: not ready when asked (state %ld): no hit look until it is (the cue's unknown look)", g_state.load());
    return g_data;
}

const Look* Shield(u32 shieldArch, float damage)
{
    Data* d = Published();
    if (!d)
        return nullptr;
    Data& g = *d;
    const auto it = g.shieldTiers.find(shieldArch);
    if (it == g.shieldTiers.end())
        return nullptr;
    std::string effect = it->second.front().effect;
    for (const auto& t : it->second)
        if (damage >= t.damage)
            effect = t.effect;
    return Build(g, effect);
}

const Look* Impact(u32 munitionArch)
{
    Data* d = Published();
    if (!d)
        return nullptr;
    Data& g = *d;
    const auto it = g.munitionHit.find(munitionArch);
    return it == g.munitionHit.end() ? nullptr : Build(g, it->second);
}

const Look* Hull(u32 shipArch, float damage)
{
    Data* d = Published();
    if (!d)
        return nullptr;
    Data& g = *d;
    const auto it = g.hullTiers.find(shipArch);
    if (it == g.hullTiers.end())
        return nullptr;
    std::string effect = it->second.front().effect;
    for (const auto& t : it->second)
        if (damage >= t.damage)
            effect = t.effect;
    return Build(g, effect);
}

const std::vector<DamageStage>& DamageStages(u32 shipArch)
{
    static const std::vector<DamageStage> none; // (not ready: a ship with no damage stages)
    Data* d = Published();
    if (!d)
        return none;
    Data& g = *d;
    if (const auto it = g.stages.find(shipArch); it != g.stages.end())
        return it->second;
    std::vector<DamageStage>& out = g.stages[shipArch];
    const auto sf = g.shipFuses.find(shipArch);
    if (sf == g.shipFuses.end())
        return out;
    for (const auto& fuse : sf->second)
    {
        const auto fe = g.fuseEffects.find(fuse.name);
        if (fe == g.fuseEffects.end())
            continue; // a death fuse or unknown
        DamageStage st;
        st.hitPts = fuse.hitPts;
        st.fuse = fuse.name;
        for (const auto& e : fe->second)
            if (const Look* l = Build(g, e))
                if (std::find(st.looks.begin(), st.looks.end(), l) == st.looks.end())
                    st.looks.push_back(l);
        if (!st.looks.empty())
            out.push_back(std::move(st));
    }
    std::sort(out.begin(), out.end(), [](const DamageStage& a, const DamageStage& b) { return a.hitPts > b.hitPts; });
    return out;
}

float Eval(const std::vector<Key>& k, float t, float def)
{
    if (k.empty())
        return def;
    if (t <= k.front().t)
        return k.front().v;
    for (size_t i = 1; i < k.size(); ++i)
        if (t <= k[i].t)
        {
            const float span = k[i].t - k[i - 1].t;
            const float w = span > 1e-6f ? (t - k[i - 1].t) / span : 1.0f;
            return k[i - 1].v + (k[i].v - k[i - 1].v) * w;
        }
    return k.back().v;
}

void EvalColor(const std::vector<ColorKey>& k, float t, float& r, float& g2, float& b)
{
    r = g2 = b = 1;
    if (k.empty())
        return;
    const ColorKey* a = &k.front();
    const ColorKey* c = &k.front();
    for (size_t i = 0; i < k.size(); ++i)
    {
        c = &k[i];
        if (k[i].t >= t)
            break;
        a = &k[i];
    }
    const float span = c->t - a->t;
    const float w = span > 1e-6f ? std::clamp((t - a->t) / span, 0.0f, 1.0f) : 1.0f;
    r = a->r + (c->r - a->r) * w, g2 = a->g + (c->g - a->g) * w, b = a->b + (c->b - a->b) * w;
}

// A texture library's leaves by its DATA-relative name: read from the file at each ask (FileLeaves), or kept for the next
// ask of the same library (OneLibrary: the worker asks library by library).
struct LeafSource
{
    virtual const std::vector<utf::Leaf>& Of(const std::string& lib) = 0;
};
struct FileLeaves : LeafSource
{
    std::string dataDir;
    std::vector<utf::Leaf> leaves;
    explicit FileLeaves(const std::string& dir) : dataDir(dir) {}
    const std::vector<utf::Leaf>& Of(const std::string& lib) override
    {
        leaves = utf::Leaves(Wide(dataDir + lib));
        return leaves;
    }
};
struct OneLibrary : LeafSource
{
    std::string dataDir, lib;
    std::vector<utf::Leaf> leaves;
    size_t reads = 0;
    bool any = false;
    explicit OneLibrary(const std::string& dir) : dataDir(dir) {}
    const std::vector<utf::Leaf>& Of(const std::string& name) override
    {
        if (!any || name != lib)
            leaves = utf::Leaves(Wide(dataDir + name)), lib = name, any = true, ++reads;
        return leaves;
    }
};

// The former Texture, its libraries' leaves from `src`.
static bool TextureFrom(const Layer& l, LeafSource& src, int& w, int& h, std::vector<u32>& argb)
{
    // leaf paths start with the root's own "\" ("\\Texture library\<name>\MIP0"): match by suffix
    const std::string want = "\\texture library\\" + Lower(l.tex) + "\\mip0";
    const std::string rectsPath = "\\texture library\\" + Lower(l.tex) + "\\frame rects";
    const std::string frame0 = "\\texture library\\" + Lower(l.tex) + "_0\\mip0"; // animated: <name>_0 holds the frames
    auto ends = [](const std::string& p, const std::string& s)
    { return p.size() >= s.size() && p.compare(p.size() - s.size(), s.size(), s) == 0; };
    for (const auto& lib : l.libs)
    {
        const auto& leaves = src.Of(lib);
        const utf::Leaf* image = nullptr;
        const utf::Leaf* rects = nullptr;
        bool exact = false;
        for (const auto& lf : leaves)
        {
            const std::string p = Lower(lf.path);
            if (ends(p, want))
                image = &lf, exact = true;
            else if (!exact && ends(p, frame0))
                image = &lf;
            else if (ends(p, rectsPath))
                rects = &lf;
        }
        if (!image || !utf::DecodeTga(image->data, w, h, argb))
            continue;
        // animated: crop to the first frame rect {texture index, u0, v0, u1, v1}; V counts from the bottom (lightningaxm
        // frame 0 = v 1.0 -> 0.75: the top row of a 4 x 4 atlas, verified 19 Oct 2026)
        if (rects && rects->data.size() >= 20)
        {
            float r[4];
            memcpy(r, rects->data.data() + 4, 16);
            const float u0 = std::min(r[0], r[2]), u1 = std::max(r[0], r[2]);
            const float v0 = std::min(r[1], r[3]), v1 = std::max(r[1], r[3]);
            if (u0 >= 0 && v0 >= 0 && u1 <= 1.001f && v1 <= 1.001f && u1 > u0 && v1 > v0)
            {
                const int x0 = static_cast<int>(u0 * w), y0 = static_cast<int>((1.0f - v1) * h);
                const int cw = std::max(1, static_cast<int>((u1 - u0) * w)),
                          ch = std::max(1, static_cast<int>((v1 - v0) * h));
                std::vector<u32> crop(static_cast<size_t>(cw) * ch);
                for (int y = 0; y < ch; ++y)
                    for (int x = 0; x < cw; ++x)
                        crop[static_cast<size_t>(y) * cw + x] =
                            argb[static_cast<size_t>(std::min(h - 1, y0 + y)) * w + std::min(w - 1, x0 + x)];
                argb = std::move(crop);
                w = cw, h = ch;
            }
        }
        return true;
    }
    return false;
}

bool Texture(const Layer& l, int& w, int& h, std::vector<u32>& argb)
{
    CostProbe probe(kTexture);
    FileLeaves src(g_data ? g_data->dataDir : ini::DataPath(""));
    return TextureFrom(l, src, w, h, argb);
}

// A layer's texture's key: its name and libraries (two layers with both equal decode the same pixels).
static std::string TexKey(const Layer& l)
{
    std::string k = l.tex;
    for (const auto& lib : l.libs)
        k += '\n', k += lib;
    return k;
}

// Every look a query can name (the shields' tiers, the munitions' impacts, the ships' hull tiers, the non-death fuses'
// effects), built; then every layer's texture decoded, each (texture, libraries) once, in the order of its first
// library so that each library is read once (a layer its first library lacks reads its next one, and the first again
// after). `cancel`: Stop's ask to end early (the looks and textures done stay; the rest is missing: "unknown").
static void PrepareAll(Data& d, const std::atomic<bool>* cancel)
{
    LoadInto(d);
    auto stop = [cancel] { return cancel && cancel->load(std::memory_order_relaxed); };
    std::vector<const std::string*> effects;
    for (const auto& kv : d.shieldTiers)
        for (const auto& t : kv.second)
            effects.push_back(&t.effect);
    for (const auto& kv : d.munitionHit)
        effects.push_back(&kv.second);
    for (const auto& kv : d.hullTiers)
        for (const auto& t : kv.second)
            effects.push_back(&t.effect);
    for (const auto& kv : d.fuseEffects)
        for (const auto& e : kv.second)
            effects.push_back(&e);
    for (const std::string* e : effects)
    {
        if (stop())
            return;
        Build(d, *e);
    }
    std::vector<std::pair<std::string, const Layer*>> layers; // (its first library, the layer)
    std::set<std::string> seen;
    for (const auto& kv : d.looks)
        for (const auto& l : kv.second.layers)
            if (seen.insert(TexKey(l)).second)
                layers.emplace_back(l.libs.empty() ? std::string() : l.libs.front(), &l);
    std::sort(layers.begin(), layers.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    OneLibrary src(d.dataDir);
    std::unordered_map<std::string, std::vector<size_t>> byName; // texture name (lower case) -> its images so far
    for (const auto& item : layers)
    {
        if (stop())
            break;
        Pixels p;
        if (!TextureFrom(*item.second, src, p.w, p.h, p.argb))
            continue;
        // (HDE 0.7.1: 68 keys, smokecard's 1024 x 1024 among them under 11 library lists: kept once, not 11 times)
        std::vector<size_t>& same = byName[Lower(item.second->tex)];
        size_t at = d.images.size();
        for (size_t i : same)
            if (d.images[i].w == p.w && d.images[i].h == p.h && d.images[i].argb == p.argb)
                at = i;
        if (at == d.images.size())
        {
            d.pixelBytes += p.argb.size() * sizeof(u32);
            d.images.push_back(std::move(p));
            same.push_back(at);
        }
        d.pixels.emplace(TexKey(*item.second), at);
    }
    d.libsRead = src.reads;
}

// ---------------------------------------------------------------- the worker (audit 303_)
static std::atomic<bool> g_cancel{false};
static std::atomic<DWORD> g_workerId{0}; // (its cost probes count nothing: `hitlook cost` is the game's thread's)
static HANDLE g_thread = nullptr;
static ULONG64 g_workerOwn = 0; // the worker's own cycles (written before kBuilt)
static workerguard::Fault g_fault;  // what ended a faulted build (written before kFaulted)

static DWORD WINAPI Worker(LPVOID)
{
    g_workerId.store(GetCurrentThreadId());
    Data* d = g_building;
    LARGE_INTEGER t0, t1, f;
    ULONG64 c0 = 0, c1 = 0;
    QueryPerformanceCounter(&t0);
    QueryThreadCycleTime(GetCurrentThread(), &c0);
    d->crc = FindAlchemyTable();
    // a fault in the readers (.ale, .txm, the inis) ends this build only: no look this session (the cue's unknown look)
    if (!workerguard::Call("hitlook", [d] { PrepareAll(*d, &g_cancel); }, g_fault))
    {
        g_state.store(kFaulted, std::memory_order_release);
        return 0;
    }
    QueryThreadCycleTime(GetCurrentThread(), &c1);
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&f);
    d->workerMs = static_cast<double>(t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
    g_workerOwn = c1 - c0;
    g_state.store(kBuilt, std::memory_order_release);
    return 0;
}

static void Publish(Data* d)
{
    d->published = true;
    for (const auto& n : d->notes)
        Log("%s", n.c_str());
    d->notes.clear();
    size_t ok = 0;
    for (const auto& kv : d->looks)
        ok += kv.second.ok() ? 1 : 0;
    Log("hitlook: %zu looks (%zu with layers), %zu layer textures in %zu images (%.1f MB, %zu library reads), built on a worker in %.1f ms",
        d->looks.size(), ok, d->pixels.size(), d->images.size(), static_cast<double>(d->pixelBytes) / (1024.0 * 1024.0), d->libsRead,
        d->workerMs);
    g_data = d;
}

void Prepare(const char* dataDir)
{
    const long s = g_state.load(std::memory_order_acquire);
    if (s == kBuilt)
    {
        Publish(g_building);
        g_state.store(kReady);
        return;
    }
    if (s == kFaulted)
    {
        g_building = nullptr; // (left as the fault left it: never freed or read)
        g_state.store(kNoWorker);
        Log("hitlook: the worker's build faulted (%s): no hit look this session (the cue's unknown look)",
            workerguard::Text(g_fault).c_str());
        return;
    }
    // the game loads alchemy.dll at its start (dacom.ini [Libraries]): until then the worker could not hash a name
    if (s != kIdle || !GetModuleHandleA("alchemy.dll"))
        return;
    flhash::CreateId(""); // (its table is built on the first call: here, before the worker hashes)
    g_building = new Data;
    g_building->dataDir = dataDir ? dataDir : ini::DataPath("");
    g_cancel.store(false);
    g_state.store(kBuilding);
    g_thread = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
    if (!g_thread)
    {
        delete g_building;
        g_building = nullptr;
        g_state.store(kNoWorker);
        Log("hitlook: no worker thread (error %lu): no hit look this session (the cue's unknown look)", GetLastError());
    }
}

bool Ready() { return g_data != nullptr; }

void Stop()
{
    if (g_thread)
    {
        g_cancel.store(true); // (it ends at its next look or texture; the tables' read itself takes ~50-70 ms)
        WaitForSingleObject(g_thread, INFINITE);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (g_state.load() == kFaulted)
        g_building = nullptr; // (a fault not yet taken over: left as it is, as at Prepare)
    if (g_building != g_data)
        delete g_building;
    delete g_data;
    g_building = g_data = nullptr;
    g_state.store(kIdle);
    g_saidNotReady = false;
}

const Pixels* Decoded(const Layer& l)
{
    Data* d = Published();
    if (!d)
        return nullptr;
    const auto it = d->pixels.find(TexKey(l));
    return it == d->pixels.end() ? nullptr : &d->images[it->second];
}

void UseForTest(const std::string& dataDir, const u32* crc, bool prepared)
{
    Stop();
    Data* d = new Data;
    d->dataDir = dataDir;
    d->crc = crc;
    if (prepared)
        PrepareAll(*d, nullptr);
    else
        LoadInto(*d);
    Publish(d);
    g_state.store(kReady);
}

static bool SameBits(const void* a, const void* b, size_t n) { return n == 0 || memcmp(a, b, n) == 0; }
template <class T> static bool SameKeys(const std::vector<T>& a, const std::vector<T>& b)
{
    return a.size() == b.size() && SameBits(a.data(), b.data(), a.size() * sizeof(T));
}

bool Same(const Look* a, const Look* b)
{
    if (!a || !b)
        return a == b;
    if (a->effect != b->effect || a->vis != b->vis || a->layers.size() != b->layers.size())
        return false;
    for (size_t i = 0; i < a->layers.size(); ++i)
    {
        const Layer &x = a->layers[i], &y = b->layers[i];
        if (x.name != y.name || x.tex != y.tex || x.libs != y.libs || x.additive != y.additive || !SameKeys(x.color, y.color) ||
            !SameKeys(x.alpha, y.alpha) || !SameKeys(x.size, y.size) || !SameBits(&x.life, &y.life, sizeof x.life) || x.count != y.count ||
            !SameBits(&x.rate, &y.rate, sizeof x.rate))
            return false;
    }
    return true;
}

std::string Check(size_t maxTextures)
{
    Data* d = Published();
    if (!d)
        return "hitlook check: not ready (state " + std::to_string(g_state.load()) + ")";
    // the former way, here: the tables read again, each look built at its first ask, each texture read from its files
    Data fresh;
    fresh.dataDir = d->dataDir, fresh.crc = d->crc;
    LoadInto(fresh);
    size_t names = 0, missing = 0, looks = 0, differ = 0, textures = 0, texDiffer = 0;
    std::string firstDiff;
    auto name = [&](const std::string& e)
    {
        ++names;
        if (!d->looks.count(e))
            ++missing, firstDiff = firstDiff.empty() ? "not built by the worker: " + e : firstDiff;
    };
    for (const auto& kv : fresh.shieldTiers)
        for (const auto& t : kv.second)
            name(t.effect);
    for (const auto& kv : fresh.munitionHit)
        name(kv.second);
    for (const auto& kv : fresh.hullTiers)
        for (const auto& t : kv.second)
            name(t.effect);
    for (const auto& kv : fresh.fuseEffects)
        for (const auto& e : kv.second)
            name(e);
    std::vector<const Layer*> layers;
    std::set<std::string> seen;
    for (const auto& kv : d->looks)
    {
        ++looks;
        const Look* a = kv.second.ok() ? &kv.second : nullptr;
        if (!Same(a, Build(fresh, kv.first)))
            ++differ, firstDiff = firstDiff.empty() ? "look differs: " + kv.first : firstDiff;
        for (const auto& l : kv.second.layers)
            if (seen.insert(TexKey(l)).second)
                layers.push_back(&l);
    }
    std::sort(layers.begin(), layers.end(), [](const Layer* a, const Layer* b) { return TexKey(*a) < TexKey(*b); });
    FileLeaves src(fresh.dataDir);
    for (const Layer* l : layers)
    {
        if (textures >= maxTextures)
            break;
        ++textures;
        Pixels p;
        const bool ok = TextureFrom(*l, src, p.w, p.h, p.argb);
        const auto it = d->pixels.find(TexKey(*l));
        const Pixels* q = it == d->pixels.end() ? nullptr : &d->images[it->second];
        const bool same = ok ? q && q->w == p.w && q->h == p.h && q->argb == p.argb : !q;
        if (!same)
            ++texDiffer, firstDiff = firstDiff.empty() ? "texture differs: " + l->tex : firstDiff;
    }
    std::ostringstream o;
    o << "hitlook check equal=" << (missing + differ + texDiffer == 0 ? 1 : 0) << " names=" << names << " missing=" << missing
      << " looks=" << looks << " differ=" << differ << " textures=" << textures << "/" << layers.size() << " differ=" << texDiffer
      << " decoded=" << d->pixels.size() << " images=" << d->images.size() << " mb=" << static_cast<double>(d->pixelBytes) / (1024.0 * 1024.0) << " worker_ms=" << d->workerMs;
    if (!firstDiff.empty())
        o << " first: " << firstDiff;
    return o.str();
}

// ---------------------------------------------------------------- cost probes (`hitlook cost`)
static struct CostRow
{
    unsigned n = 0;
    double wall = 0, worstWall = 0; // ms
    ULONG64 own = 0, worstOwn = 0;  // the thread's own cycles
    double worstAt = 0;             // when the worst call ended, s on perf::Now()'s clock (QueryPerformanceCounter)
} g_cost[kCostPieces];
static const char* const kCostNames[kCostPieces] = {"load", "build", "parse_ale", "texture", "cue_image", "cue_update", "cue_render"};
static bool g_costArmed = false;
static LARGE_INTEGER g_costQpc0 = {};
static unsigned long long g_costTsc0 = 0; // with g_costQpc0: the cycles' rate (the thread cycle counter counts the TSC's ticks)

bool CostArmed() { return g_costArmed; }

CostProbe::CostProbe(CostPiece piece, bool always) : piece_(always || g_costArmed ? piece : -1), t0_{}, c0_(0)
{
    if (piece_ >= 0 && GetCurrentThreadId() == g_workerId.load(std::memory_order_relaxed))
        piece_ = -1; // (the worker's own time: its line in CostText)
    if (piece_ < 0)
        return;
    if (!g_costTsc0)
        QueryPerformanceCounter(&g_costQpc0), g_costTsc0 = __rdtsc();
    QueryThreadCycleTime(GetCurrentThread(), &c0_);
    QueryPerformanceCounter(&t0_);
}

CostProbe::~CostProbe()
{
    if (piece_ < 0)
        return;
    LARGE_INTEGER t1, f;
    ULONG64 c1 = 0;
    QueryPerformanceCounter(&t1);
    QueryThreadCycleTime(GetCurrentThread(), &c1);
    QueryPerformanceFrequency(&f);
    const double ms = static_cast<double>(t1.QuadPart - t0_.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
    const ULONG64 own = c1 >= c0_ ? c1 - c0_ : 0;
    CostRow& r = g_cost[piece_];
    ++r.n, r.wall += ms, r.own += own;
    if (ms > r.worstWall)
        r.worstWall = ms, r.worstOwn = own,
        r.worstAt = static_cast<double>(t1.QuadPart) / static_cast<double>(f.QuadPart);
}

std::string CostText(bool reset)
{
    g_costArmed = true;
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    const unsigned long long tsc = __rdtsc();
    const double sec = g_costTsc0 ? static_cast<double>(now.QuadPart - g_costQpc0.QuadPart) / static_cast<double>(f.QuadPart) : 0;
    // cycles per ms over the time since the first probe (seconds at least: a fair rate); 0 before
    const double perMs = sec > 0.5 ? static_cast<double>(tsc - g_costTsc0) / (sec * 1000.0) : 0;
    std::ostringstream o;
    o << "hitlook cost (ms wall / own; own = the thread's cycles at " << perMs / 1000.0 << " MHz)";
    char line[200];
    for (int i = 0; i < kCostPieces; ++i)
    {
        const CostRow& r = g_cost[i];
        const double own = perMs > 0 ? static_cast<double>(r.own) / perMs : 0, worstOwn = perMs > 0 ? static_cast<double>(r.worstOwn) / perMs : 0;
        sprintf_s(line, "\n%s n=%u total=%.3f/%.3f worst=%.3f/%.3f at=%.2f", kCostNames[i], r.n, r.wall, own, r.worstWall, worstOwn, r.worstAt);
        o << line;
    }
    if (g_data) // (published: the worker is done, its numbers written)
    {
        sprintf_s(line, "\nworker total=%.3f/%.3f looks=%zu textures=%zu images=%zu mb=%.1f library_reads=%zu", g_data->workerMs,
                  perMs > 0 ? static_cast<double>(g_workerOwn) / perMs : 0.0, g_data->looks.size(), g_data->pixels.size(), g_data->images.size(),
                  static_cast<double>(g_data->pixelBytes) / (1024.0 * 1024.0), g_data->libsRead);
        o << line;
    }
    else
        o << "\nworker state=" << g_state.load();
    if (reset)
        for (int i = kCueUpdate; i < kCostPieces; ++i)
            g_cost[i] = CostRow{};
    return o.str();
}

std::string Describe(const Look* l)
{
    if (!l)
        return "no look";
    std::ostringstream o;
    o << l->effect << " (vis " << l->vis << ")";
    for (const auto& y : l->layers)
    {
        float r0, g0, b0, r1, g1, b1;
        EvalColor(y.color, 0, r0, g0, b0);
        EvalColor(y.color, 1, r1, g1, b1);
        char c[96];
        sprintf_s(c, "rgb(%.2f,%.2f,%.2f)->(%.2f,%.2f,%.2f)", r0, g0, b0, r1, g1, b1);
        o << "\n  " << y.name << " tex=" << y.tex << (y.additive ? " additive " : " alpha ") << c << " size "
          << Eval(y.size, 0, 1) << "->" << Eval(y.size, 1, 1) << " life=" << y.life << "s x" << y.count;
        int w = 0, h = 0;
        std::vector<u32> px;
        o << (Texture(y, w, h, px) ? " texture " + std::to_string(w) + "x" + std::to_string(h)
                                   : std::string(" texture missing"));
    }
    return o.str();
}
} // namespace hitlook
