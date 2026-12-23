// core\game\screens\reticle_look.* (pure: an install's files in through Files, the reticle's looks out): a synthetic install
// built here in memory (no game file in the repository) - freelancer.ini's [Data] lists, equipment, ships, fuses, effects
// and visual effects as text, the .ale files and texture libraries as UTF containers, alchemy.dll as bytes holding a CRC
// table and Common.dll as a small 32-bit image exporting MAX_ENGINE_FX_THROTTLE. Every chain (shield, hull, damage stages,
// engine, thruster, guns, a beam's colour, missile / mine / countermeasure launchers) and every fallback reason; the same
// key gives the same look on another thread and with a kept cache; the byte readers survive every truncation. With the
// test install: every ship sold there resolves, and the engines' colours read in GitHub 86's round 5 come out the same.
#include "test.h"

#include "../../modules/hud/src/h2/h2_paint.h"
#include "../../modules/hud/src/h2/h2_pattern.h"
#include "game/flhash.h"
#include "game/ini.h"
#include "game/screens/reticle_look.h"
#include "str.h"

#include <cstring>
#include <fstream>
#include <thread>

namespace
{
using namespace reticlelook;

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

// The install's own files on the disk (the data test), first folder that holds a file wins.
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

struct Bytes
{
    std::vector<uint8_t> b;
    template <class T> Bytes& Put(T v)
    {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(&v);
        b.insert(b.end(), p, p + sizeof v);
        return *this;
    }
    Bytes& Str(const char* s)
    {
        const uint16_t n = static_cast<uint16_t>(strlen(s) + 1);
        Put(n);
        b.insert(b.end(), s, s + n);
        if (n & 1)
            b.push_back(0);
        return *this;
    }
};

// A UTF container: directories and leaves by path ("Texture library\\tex\\MIP0"), laid out as core\game\utf.cpp reads it.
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
        // depth first: a node's index, then its children's in a row (each one's next is its sibling's)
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

// An uncompressed 32-bit top-down TGA; `px(x, y)` gives 0xAARRGGBB. `type` 10: an RLE header the reader refuses.
template <class F> std::vector<uint8_t> Tga(int w, int h, F px, uint8_t type = 2)
{
    std::vector<uint8_t> t(18, 0);
    t[2] = type, t[12] = static_cast<uint8_t>(w), t[14] = static_cast<uint8_t>(h), t[16] = 32, t[17] = 0x20;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const uint32_t c = px(x, y);
            t.push_back(c & 0xFF), t.push_back((c >> 8) & 0xFF), t.push_back((c >> 16) & 0xFF), t.push_back(c >> 24);
        }
    return t;
}

uint32_t g_crc[256];
void StdTable()
{
    for (uint32_t i = 0; i < 256; ++i)
    {
        uint32_t x = i;
        for (int k = 0; k < 8; ++k)
            x = (x & 1) ? (x >> 1) ^ 0xEDB88320u : x >> 1;
        g_crc[i] = x;
    }
}
uint32_t Crc(const char* s) { return alefx::Crc(g_crc, s); }

// ---- the .ale libraries (alefx.h's format)
struct NodeLib
{
    Bytes b;
    int count = 0;
    void Begin(const char* type, const char* name)
    {
        ++count;
        b.Str(type);
        b.Put<uint16_t>(0x103).Put(Crc("Node_Name")).Str(name);
    }
    void Tex(const char* t) { b.Put<uint16_t>(0x103).Put(Crc("BasicApp_TexName")).Str(t); }
    void Blend(uint32_t s, uint32_t d) { b.Put<uint16_t>(0x104).Put(Crc("BasicApp_BlendInfo")).Put(s).Put(d); }
    void Colour(float r0, float g0, float b0, float r1, float g1, float b1)
    {
        b.Put<uint16_t>(0x201).Put(Crc("BasicApp_Color")).Put<uint8_t>(0).Put<uint8_t>(1);
        b.Put(0.0f).Put<uint8_t>(0).Put<uint8_t>(2).Put(0.0f).Put(r0).Put(g0).Put(b0).Put(1.0f).Put(r1).Put(g1).Put(b1);
    }
    void Keyed(const char* prop, float v0, float v1)
    {
        b.Put<uint16_t>(0x200).Put(Crc(prop)).Put<uint8_t>(0).Put<uint8_t>(1);
        b.Put(0.0f).Put<uint8_t>(0).Put<uint8_t>(2).Put(0.0f).Put(v0).Put(1.0f).Put(v1);
    }
    void Curve(const char* prop, float def)
    {
        b.Put<uint16_t>(0x202).Put(Crc(prop)).Put<uint8_t>(0).Put<uint8_t>(1);
        b.Put(0.0f).Put(def).Put<uint16_t>(0).Put<uint16_t>(0);
    }
    void Int(const char* prop, int32_t v) { b.Put<uint16_t>(0x002).Put(Crc(prop)).Put(v); }
    void End() { b.Put<uint16_t>(0); }
    std::vector<uint8_t> Bytes_() const
    {
        Bytes o;
        o.Put(1.1f).Put(static_cast<uint32_t>(count));
        o.b.insert(o.b.end(), b.b.begin(), b.b.end());
        return o.b;
    }
};
struct FxLib
{
    Bytes b;
    int count = 0;
    // an effect: its emitter feeds each of its appearances
    void Add(const char* name, const char* emitter, std::vector<const char*> apps)
    {
        ++count;
        b.Str(name).Put(0.0f).Put(0.0f).Put(0.0f).Put(0.0f);
        b.Put(static_cast<uint32_t>(1 + apps.size()));
        b.Put<uint32_t>(0).Put(Crc(emitter)).Put<int32_t>(0).Put<int32_t>(1);
        for (size_t i = 0; i < apps.size(); ++i)
            b.Put<uint32_t>(0).Put(Crc(apps[i])).Put<int32_t>(0).Put<int32_t>(static_cast<int32_t>(2 + i));
        b.Put(static_cast<uint32_t>(apps.size()));
        for (size_t i = 0; i < apps.size(); ++i)
            b.Put<int32_t>(1).Put<int32_t>(static_cast<int32_t>(2 + i));
    }
    std::vector<uint8_t> Bytes_() const
    {
        Bytes o;
        o.Put(1.1f).Put(static_cast<uint32_t>(count));
        o.b.insert(o.b.end(), b.b.begin(), b.b.end());
        return o.b;
    }
};
std::vector<uint8_t> Ale(const std::vector<uint8_t>& nodes, const std::vector<uint8_t>& fx)
{
    Utf u;
    u.Add("AlchemyNodeLibrary", nodes);
    u.Add("ALEffectLib", fx);
    return u.Build();
}

// A 32-bit DLL image exporting one float, the way ReadExportFloat walks it.
std::vector<uint8_t> Dll(const char* name, float value)
{
    std::vector<uint8_t> b(0x600, 0);
    auto p32 = [&](size_t at, uint32_t v) { memcpy(&b[at], &v, 4); };
    auto p16 = [&](size_t at, uint16_t v) { memcpy(&b[at], &v, 2); };
    b[0] = 'M', b[1] = 'Z';
    p32(0x3C, 0x40);
    p32(0x40, 0x00004550u);
    p16(0x40 + 4, 0x14C), p16(0x40 + 6, 1), p16(0x40 + 20, 224);
    p16(0x40 + 24, 0x10B);
    p32(0x40 + 24 + 96, 0x1000), p32(0x40 + 24 + 100, 0x100);
    const size_t sec = 0x40 + 24 + 224;
    memcpy(&b[sec], ".rdata\0\0", 8);
    p32(sec + 8, 0x200), p32(sec + 12, 0x1000), p32(sec + 16, 0x200), p32(sec + 20, 0x400);
    const size_t raw = 0x400; // RVA 0x1000
    p32(raw + 24, 1), p32(raw + 28, 0x1040), p32(raw + 32, 0x1050), p32(raw + 36, 0x1058);
    p32(raw + 0x40, 0x1100);
    p32(raw + 0x50, 0x1060);
    p16(raw + 0x58, 0);
    memcpy(&b[raw + 0x60], name, strlen(name) + 1);
    memcpy(&b[raw + 0x100], &value, 4);
    return b;
}

void Install(MemFiles& m, bool withCrc = true)
{
    m.Text("EXE\\freelancer.ini", "[Resources]\nDLL = x.dll\n[Data]\nequipment = equipment\\eq.ini\nships = ships\\ships.ini\nsolar = solar\\solar.ini\n"
                                  "effects = fx\\effects.ini\neffects = fx\\vis.ini\nfuses = fx\\fuse.ini\n");
    m.Text("DATA\\equipment\\eq.ini",
           "[ShieldGenerator]\nnickname = sh_ok\nmax_capacity = 500\nshield_hit_effects = 300, e_notex\nshield_hit_effects = 0, e_main\n"
           "[ShieldGenerator]\nnickname = sh_notex\nshield_hit_effects = 0, e_notex\n"
           "[ShieldGenerator]\nnickname = sh_rle\nshield_hit_effects = 0, e_rle\n"
           "[ShieldGenerator]\nnickname = sh_nolib\nshield_hit_effects = 0, e_nolib\n"
           "[ShieldGenerator]\nnickname = sh_none\n"
           "[Engine]\nnickname = eng_ok\ntrail_effect_player = e_main\n"
           "[Engine]\nnickname = eng_none\n"
           "[Engine]\nnickname = eng_noentry\ntrail_effect_player = e_missing\n"
           "[Engine]\nnickname = eng_novis\ntrail_effect_player = e_novis\n"
           "[Engine]\nnickname = eng_noale\ntrail_effect_player = e_noale\n"
           "[Engine]\nnickname = eng_badale\ntrail_effect_player = e_badale\n"
           "[Engine]\nnickname = eng_nolibs\ntrail_effect_player = e_nolibs\n"
           "[Engine]\nnickname = eng_inale\ntrail_effect_player = e_two\n"
           "[Engine]\nnickname = eng_dark\ntrail_effect_player = e_dark\n"
           // (the player's engine, the exe's FUN_00528980: flame_effect always, the cruise slot trail_effect_player only - an
           // engine naming only the other ships' trail_effect has none; eng_flame its flame alone, eng_both a dark flame)
           "[Engine]\nnickname = eng_flame\nflame_effect = e_main\ntrail_effect = e_dark\n"
           "[Engine]\nnickname = eng_npc\ntrail_effect = e_main\n"
           "[Engine]\nnickname = eng_both\nflame_effect = e_dark\ntrail_effect = e_dark\ntrail_effect_player = e_main\n"
           "[Thruster]\nnickname = thr_ok\nparticles = e_main\n"
           "[Gun]\nnickname = gun_ok\npower_usage = 10\nrefire_delay = 0.5\nprojectile_archetype = ammo_ok\nflash_particle_name = e_main\n"
           "[Gun]\nnickname = gun_beam\npower_usage = 5\nrefire_delay = 0.25\nprojectile_archetype = ammo_beam\n"
           "[Gun]\nnickname = gun_bare\npower_usage = 1\nrefire_delay = 1\n"
           "[Gun]\nnickname = missile\npower_usage = 0\nrefire_delay = 1\nprojectile_archetype = ammo_ok\n"
           "[MineDropper]\nnickname = md\nprojectile_archetype = mine1\n"
           "[CounterMeasureDropper]\nnickname = cm\nprojectile_archetype = cm1\n"
           "[Munition]\nnickname = ammo_ok\nconst_effect = e_main\nmunition_hit_effect = e_main\n"
           "[Munition]\nnickname = ammo_beam\nconst_effect = e_beam\nmunition_hit_effect = e_main\n"
           "[Mine]\nnickname = mine1\nconst_effect = e_main\n"
           "[CounterMeasure]\nnickname = cm1\nconst_effect = e_missing\n");
    m.Text("DATA\\ships\\ships.ini",
           "[Ship]\nnickname = ship_ok\nhit_pts = 1000\nsurface_hit_effects = 150, e_main\nsurface_hit_effects = 0, e_main, e_other\n"
           "fuse = fz_fire, 0, 400\nfuse = fz_sparks, 0, 700\nfuse = fz_death, 0, 100\nfuse = fz_unknown, 0, 50\n"
           "[Ship]\nnickname = ship_nofuse\nhit_pts = 100\nsurface_hit_effects = 0, e_main\n"
           "[Ship]\nnickname = ship_badfuse\nhit_pts = 100\nsurface_hit_effects = 0, e_main\nfuse = fz_bad, 0, 50\n"
           "[Ship]\nnickname = ship_noeff\nhit_pts = 100\n");
    m.Text("DATA\\solar\\solar.ini", "[Solar]\nnickname = st_ok\nhit_pts = 9000\nsurface_hit_effects = 0, e_fire\n"
                                     "[Solar]\nnickname = st_none\nhit_pts = 10\n");
    m.Text("DATA\\fx\\fuse.ini", "[fuse]\nname = fz_fire\ndeath_fuse = false\n[start_effect]\neffect = e_fire\n"
                                "[fuse]\nname = fz_sparks\n[start_effect]\neffect = e_main\n"
                                "[fuse]\nname = fz_death\ndeath_fuse = true\n[start_effect]\neffect = e_main\n"
                                "[fuse]\nname = fz_bad\n[start_effect]\neffect = e_missing\n");
    m.Text("DATA\\fx\\effects.ini",
           "[Effect]\nnickname = e_main\nvis_effect = v_main\n[Effect]\nnickname = e_notex\nvis_effect = v_notex\n"
           "[Effect]\nnickname = e_rle\nvis_effect = v_rle\n[Effect]\nnickname = e_nolib\nvis_effect = v_nolib\n"
           "[Effect]\nnickname = e_novis\nvis_effect = v_missing\n[Effect]\nnickname = e_noale\nvis_effect = v_noale\n"
           "[Effect]\nnickname = e_badale\nvis_effect = v_bad\n[Effect]\nnickname = e_nolibs\nvis_effect = v_nolibs\n"
           "[Effect]\nnickname = e_two\nvis_effect = v_two\n"
           "[Effect]\nnickname = e_dark\nvis_effect = v_dark\n[Effect]\nnickname = e_fire\nvis_effect = v_fire\n"
           "[Effect]\nnickname = e_beam\nvis_beam = beam1\n"
           "[BeamBolt]\nnickname = beam1\ncore_color = 255, 255, 255\noutter_color = 40, 200, 80\n");
    char vis[2048];
    snprintf(vis, sizeof vis,
             "[VisEffect]\nnickname = v_main\nalchemy = fx\\a.ale\neffect_crc = %u\ntextures = fx\\t.txm\n"
             "[VisEffect]\nnickname = v_notex\nalchemy = fx\\a.ale\neffect_crc = %u\ntextures = fx\\t.txm\n"
             "[VisEffect]\nnickname = v_rle\nalchemy = fx\\a.ale\neffect_crc = %u\ntextures = fx\\t.txm\n"
             "[VisEffect]\nnickname = v_nolib\nalchemy = fx\\a.ale\neffect_crc = %u\ntextures = fx\\none.txm\n"
             "[VisEffect]\nnickname = v_noale\nalchemy = fx\\missing.ale\n"
             "[VisEffect]\nnickname = v_bad\nalchemy = fx\\bad.ale\n"
             "[VisEffect]\nnickname = v_nolibs\nalchemy = fx\\nolibs.ale\n"
             "[VisEffect]\nnickname = v_two\nalchemy = fx\\two.ale\neffect_crc = 12345\n"
             "[VisEffect]\nnickname = v_dark\nalchemy = fx\\a.ale\neffect_crc = %u\ntextures = fx\\t.txm\n"
             "[VisEffect]\nnickname = v_fire\nalchemy = fx\\a.ale\neffect_crc = %u\ntextures = fx\\t.txm\n",
             Crc("fx_main"), Crc("fx_notex"), Crc("fx_rle"), Crc("fx_main"), Crc("fx_dark"), Crc("fx_fire"));
    m.Text("DATA\\fx\\vis.ini", vis);

    NodeLib n;
    n.Begin("FxConeEmitter", "em1");
    n.Curve("Emitter_Frequency", 50), n.Curve("Emitter_InitLifeSpan", 0.5f), n.Curve("Emitter_Pressure", 20), n.Int("Emitter_InitialParticles", 3);
    n.End();
    n.Begin("FxConeEmitter", "em_dark");
    n.Curve("Emitter_Frequency", 0), n.Curve("Emitter_InitLifeSpan", 0.5f);
    n.End();
    n.Begin("FxBasicAppearance", "ap1");
    n.Tex("tex_a"), n.Blend(5, 2), n.Colour(1, 0.5f, 0, 1, 0.5f, 0), n.Keyed("BasicApp_Size", 2, 4);
    n.End();
    n.Begin("FxBasicAppearance", "ap2");
    n.Tex("tex_b"), n.Blend(5, 2), n.Colour(0, 0, 1, 0, 0, 1);
    n.End();
    n.Begin("FxBasicAppearance", "ap_notex");
    n.Blend(5, 2), n.Colour(1, 1, 1, 1, 1, 1);
    n.End();
    n.Begin("FxBasicAppearance", "ap_rle");
    n.Tex("tex_rle"), n.Blend(5, 2), n.Colour(1, 1, 1, 1, 1, 1);
    n.End();
    n.Begin("FxBasicAppearance", "ap_fire");
    n.Tex("fire"), n.Blend(5, 2), n.Colour(1, 0.7f, 0.4f, 1, 0.7f, 0.4f);
    n.End();
    FxLib fx;
    fx.Add("fx_main", "em1", {"ap1", "ap2"});
    fx.Add("fx_notex", "em1", {"ap_notex"});
    fx.Add("fx_rle", "em1", {"ap_rle"});
    fx.Add("fx_dark", "em_dark", {"ap1"});
    fx.Add("fx_fire", "em1", {"ap_fire"});
    m.f["data\\fx\\a.ale"] = Ale(n.Bytes_(), fx.Bytes_());
    FxLib two;
    two.Add("x", "em1", {"ap1"});
    two.Add("y", "em1", {"ap1"});
    m.f["data\\fx\\two.ale"] = Ale(n.Bytes_(), two.Bytes_());
    std::vector<uint8_t> broken = n.Bytes_();
    broken.resize(broken.size() / 2);
    m.f["data\\fx\\bad.ale"] = Ale(broken, fx.Bytes_());
    Utf other;
    other.Add("Something\\else", {1, 2, 3});
    m.f["data\\fx\\nolibs.ale"] = other.Build();

    Utf t;
    t.Add("Texture library\\tex_a\\MIP0", Tga(4, 4, [](int, int) { return 0xFFFFFFFFu; }));
    t.Add("Texture library\\tex_b\\MIP0", Tga(2, 2, [](int x, int) { return x ? 0xFF0000FFu : 0x00000000u; }));
    t.Add("Texture library\\tex_rle\\MIP0", Tga(2, 2, [](int, int) { return 0xFFFFFFFFu; }, 10));
    // a flipbook of four 2x2 frames side by side; its first frame empty, the others lit
    t.Add("Texture library\\fire_0\\MIP0", Tga(8, 2, [](int x, int) { return x < 2 ? 0x00000000u : 0xFFFFB060u; }));
    Bytes rects;
    for (int i = 0; i < 4; ++i)
        rects.Put<uint32_t>(0).Put(i / 4.0f).Put(0.0f).Put((i + 1) / 4.0f).Put(1.0f);
    t.Add("Texture library\\fire\\Frame rects", rects.b);
    m.f["data\\fx\\t.txm"] = t.Build();

    if (withCrc)
    {
        std::vector<uint8_t> dll(200, 0x5A);
        const uint8_t* p = reinterpret_cast<const uint8_t*>(g_crc);
        dll.insert(dll.end(), p, p + 1024);
        dll.insert(dll.end(), 100, 0x11);
        m.f["exe\\alchemy.dll"] = dll;
    }
    m.f["exe\\common.dll"] = Dll(kMaxFxExport, 0.85f);
}

uint32_t Id(const char* n) { return flhash::CreateId(n); }
bool Near(uint32_t rgb, float r, float g, float b, float eps = 0.01f)
{
    float c[3];
    alefx::Unpack(rgb, c);
    return fabsf(c[0] - r) < eps && fabsf(c[1] - g) < eps && fabsf(c[2] - b) < eps;
}
} // namespace

void Test_reticle_look()
{
    StdTable();
    MemFiles files;
    Install(files);
    Data data;
    CHECK(ReadData(files, Inputs(), data));
    CHECK(data.why == Why::None && data.haveCrc && data.files == 6 && data.filesMissing == 0); // (solar.ini the sixth: the stations' hit effects, dfc4ef673)
    CHECK(fabsf(data.maxFxThrottle - 0.85f) < 1e-6f && data.maxFxFrom.find("common.dll") != std::string::npos);
    CHECK(data.ships.size() == 4 && data.fuses.size() == 3 && data.fuses.count("fz_death") == 0);
    CHECK(data.beamTone.count("beam1") == 1 && data.beamTone.at("beam1") == 0x33FF66);
    // the caller's own MAX_ENGINE_FX_THROTTLE wins over the file's
    {
        Data d2;
        Inputs in;
        in.maxFxThrottle = 0.7f, in.maxFxFrom = "the running game";
        CHECK(ReadData(files, in, d2) && d2.maxFxThrottle == 0.7f && d2.maxFxFrom == "the running game");
    }
    alefx::Rules rules;
    rules.minLuma = 0, rules.minDelta = 0;

    // ---- every chain, resolved
    Key key;
    key.ship = Id("ship_ok"), key.shield = Id("sh_ok"), key.engine = Id("eng_ok"), key.thruster = Id("thr_ok");
    key.weapons = {Id("gun_ok"), Id("gun_beam"), Id("missile"), Id("md"), Id("cm"), Id("gun_bare"), Id("nothing"), Id("sh_ok")};
    Cache cache;
    const Look look = Resolve(data, files, key, rules, cache);
    {
        const Band& s = look.shield;
        CHECK(s.ok && s.why == Why::None && s.item == "sh_ok" && s.capacity == 500);
        CHECK(s.tiers.size() == 2 && s.tiers[0].damage == 0 && s.tiers[1].damage == 300); // ascending, whatever the file's order
        CHECK(s.tiers[0].fx.ok() && !s.tiers[1].fx.ok() && s.tiers[1].fx.why == Why::NoTexture && s.look == 0);
        CHECK(s.pattern == 0 && s.sizeMax == 4); // ap1, the largest particles
        // the tone over every layer 0.6 through the life: ap1 3 x 3.2^2 of (1, .5, 0) and ap2 3 x 1 of (0, 0, 1)
        CHECK(Near(s.tone, 1, 0.5f, 3.0f / 30.72f));
        const Layer& l = s.tiers[0].fx.layers[0];
        CHECK(l.name == "ap1" && l.tex == "tex_a" && l.additive && l.count == 3 && fabsf(l.life - 0.5f) < 1e-6f && l.rate == 50);
        CHECK(s.tile >= 0 && look.tiles[s.tile].w == 4 && look.tiles[s.tile].h == 4 && fabsf(look.tiles[s.tile].light - 1) < 1e-5f);
        CHECK(s.tiers[0].fx.file == "fx\\a.ale" && s.tiers[0].fx.vis == "v_main");
    }
    {
        const Band& h = look.hull;
        CHECK(h.ok && h.item == "ship_ok" && h.capacity == 1000 && h.tiers.size() == 2 && h.tiers[0].damage == 0);
        CHECK(h.tiers[0].fx.nick == "e_main"); // the tier's first effect
        CHECK(Near(h.tone, 1, 0.5f, 3.0f / 30.72f));
    }
    {
        // the damage stages: the non-death fuses a fuse file names, from the first to light; the fire's flipbook measured
        CHECK(look.stagesWhy == Why::None && look.stages.size() == 2);
        if (look.stages.size() == 2)
        {
            const Stage& a = look.stages[0];
            const Stage& b = look.stages[1];
            CHECK(a.fuse == "fz_sparks" && a.hitPts == 700 && fabsf(a.share - 0.7f) < 1e-6f && a.ok && a.tex == "tex_a");
            CHECK(b.fuse == "fz_fire" && fabsf(b.share - 0.4f) < 1e-6f && b.ok && b.layer == "ap_fire" && Near(b.tone, 1, 0.7f, 0.4f));
            CHECK(b.lightFirst == 0 && b.lightAt > 0.5f);
            CHECK(look.tiles[b.tileFirst].w == 2 && look.tiles[b.tileFirst].h == 2 && look.tiles[b.tileAt].w == 2);
        }
    }
    {
        const Meter& e = look.engine;
        CHECK(e.ok && e.item == "eng_ok" && e.effect == "e_main" && e.file == "fx\\a.ale");
        CHECK(fabsf(e.sparamA - 0.925f) < 1e-6f && e.sparamB == 1 && e.a.ok && e.b.ok && e.layer == "ap1" && e.tile >= 0);
        CHECK(!e.a.flowIn && e.a.flowSpeed > 0); // pressure 20: the stream runs outward
        CHECK(e.source == "trail_effect_player" && e.tileB < 0 && look.flame.why == Why::NoEffectNamed); // (one top: no second picture)
        const Meter& t = look.thruster;
        CHECK(t.ok && t.item == "thr_ok" && t.sparamA == 1 && t.a.ok);
    }
    {
        CHECK(look.guns.size() == 5 && look.launchers.size() == 3);
        if (look.guns.size() == 5)
        {
            const Gun& g = look.guns[0];
            CHECK(g.ok && g.item == "gun_ok" && g.draw == 20 && g.from == "bolt" && g.effect == "e_main" && g.tile >= 0);
            CHECK(Near(g.tone, 1, 0.5f, 3.0f / 27.0f));
            // a beam: its bolt reads no particles, the impact gives the picture and the beam its colour
            const Gun& b = look.guns[1];
            CHECK(b.ok && b.from == "impact+beam" && b.tone == 0x33FF66 && b.draw == 20);
            CHECK(!look.guns[2].ok && look.guns[2].why == Why::NoEffectNamed && look.guns[2].fallback == kPlainGun);
            CHECK(!look.guns[3].ok && look.guns[3].why == Why::NotInData && look.guns[3].item.empty());
            CHECK(!look.guns[4].ok && look.guns[4].why == Why::NotInData && look.guns[4].detail == "sh_ok is a [shieldgenerator]");
        }
        if (look.launchers.size() == 3)
        {
            CHECK(look.launchers[0].ok && look.launchers[0].item == "missile" && look.launchers[0].kind == "gun");
            CHECK(look.launchers[1].ok && look.launchers[1].kind == "minedropper" && look.launchers[1].from == "bolt");
            CHECK(!look.launchers[2].ok && look.launchers[2].why == Why::NoEffectEntry && look.launchers[2].fallback == kPlainLauncher);
        }
    }
    {
        // every picture once: tex_a, tex_a@0.40 (the stage's), the fire's two frames, tex_b is never a pattern
        int texA = 0;
        for (const Tile& t : look.tiles)
            texA += t.tex == "tex_a" && t.at == 0;
        CHECK(texA == 1);
    }

    // ---- every fallback reason
    auto one = [&](Key k) {
        Cache c;
        return Resolve(data, files, k, rules, c);
    };
    {
        const Look none = one(Key());
        CHECK(none.shield.why == Why::NoItem && none.hull.why == Why::NoItem && none.engine.why == Why::NoItem && none.thruster.why == Why::NoItem &&
              none.stagesWhy == Why::NoItem && none.guns.empty() && none.shield.fallback == kPlainShield && none.hull.fallback == kPlainHull &&
              none.engine.fallback == kPlainMeter);
    }
    auto engineWhy = [&](const char* nick) { Key k; k.engine = Id(nick); return one(k).engine.why; };
    auto shieldWhy = [&](const char* nick) { Key k; k.shield = Id(nick); return one(k).shield.why; };
    CHECK(engineWhy("eng_none") == Why::NoEffectNamed);
    CHECK(engineWhy("eng_noentry") == Why::NoEffectEntry);
    CHECK(engineWhy("eng_novis") == Why::NoVisEffect);
    CHECK(engineWhy("eng_noale") == Why::NoAleFile);
    CHECK(engineWhy("eng_nolibs") == Why::NoAleFile);
    CHECK(engineWhy("eng_badale") == Why::AleUnreadable);
    CHECK(engineWhy("eng_inale") == Why::NoEffectInAle);
    CHECK(engineWhy("eng_dark") == Why::NothingAlight);
    CHECK(engineWhy("thr_ok") == Why::NotInData); // a thruster is no engine
    CHECK(engineWhy("unknown") == Why::NotInData);
    {
        // the player's engine (reticle_look.h Meter, the exe's FUN_00528980): never the other ships' trail_effect; the cruise
        // from trail_effect_player, else the flame; the flame from flame_effect at full throttle (MAX_ENGINE_FX_THROTTLE)
        auto eng = [&](const char* nick) { Key k; k.engine = Id(nick); return one(k); };
        const Look npc = eng("eng_npc");
        CHECK(npc.engine.why == Why::NoEffectNamed && !npc.engine.ok && npc.engine.source.empty() && npc.flame.why == Why::NoEffectNamed &&
              npc.engine.item == "eng_npc" && npc.engine.fallback == kPlainMeter && npc.flame.fallback == kPlainMeter);
        const Look fl = eng("eng_flame");
        CHECK(fl.engine.ok && fl.engine.source == "flame_effect" && fl.engine.effect == "e_main" && fl.engine.a.ok && fl.engine.b.ok);
        CHECK(fl.flame.ok && fl.flame.source == "flame_effect" && fl.flame.effect == "e_main" && fabsf(fl.flame.sparamA - 0.85f) < 1e-6f &&
              fl.flame.a.ok && !fl.flame.b.ok && fl.flame.tile >= 0);
        const Look both = eng("eng_both");
        CHECK(both.engine.ok && both.engine.source == "trail_effect_player" && both.engine.effect == "e_main");
        CHECK(!both.flame.ok && both.flame.why == Why::NothingAlight && both.flame.effect == "e_dark");
        const Look ok = eng("eng_ok");
        CHECK(ok.engine.ok && ok.engine.source == "trail_effect_player" && ok.flame.why == Why::NoEffectNamed && ok.flame.item == "eng_ok");
        CHECK(eng("eng_none").flame.why == Why::NoEffectNamed && eng("unknown").flame.why == Why::NotInData);
        CHECK(Text(fl).find("flame\teng_flame\teffect e_main (flame_effect)") != std::string::npos &&
              Text(fl).find("engine\teng_flame\teffect e_main (flame_effect)") != std::string::npos);
        CHECK(Print(fl) != Print(ok));
    }
    CHECK(shieldWhy("sh_notex") == Why::NoTexture);
    CHECK(shieldWhy("sh_rle") == Why::TextureUnreadable);
    CHECK(shieldWhy("sh_nolib") == Why::TextureUnreadable);
    CHECK(shieldWhy("sh_none") == Why::NoEffectNamed);
    {
        Key k;
        k.shield = Id("sh_rle");
        CHECK(one(k).shield.detail.find("not an uncompressed TGA") != std::string::npos);
        k.shield = Id("sh_nolib");
        CHECK(one(k).shield.detail.find("in none of its libraries") != std::string::npos);
    }
    {
        Key k;
        k.ship = Id("ship_nofuse");
        const Look l = one(k);
        CHECK(l.hull.ok && l.stagesWhy == Why::NoStages && l.stages.empty());
        k.ship = Id("ship_badfuse");
        const Look b = one(k);
        CHECK(b.stagesWhy == Why::NoStages && b.stages.size() == 1 && !b.stages[0].ok && b.stages[0].why == Why::NoEffectEntry);
        k.ship = Id("ship_noeff");
        CHECK(one(k).hull.why == Why::NoEffectNamed);
        k.ship = Id("no_such_ship");
        const Look n = one(k);
        CHECK(n.hull.why == Why::NotInData && n.stagesWhy == Why::NotInData);
    }
    {
        // the bands alone (the other ships' bars): the ship's and the generator's as the whole look has them; a station's hull from
        // its own hit effects; the text two archetypes of one look share, "" where there is none to share
        Key k;
        k.ship = Id("ship_ok"), k.shield = Id("sh_ok");
        Cache c;
        const Look whole = one(k), bands = ResolveBands(data, files, k, c);
        for (const Band Look::*b : {&Look::shield, &Look::hull})
        {
            const Band &x = whole.*b, &y = bands.*b;
            CHECK(y.ok && x.item == y.item && x.tone == y.tone && x.look == y.look && x.pattern == y.pattern && y.tile >= 0);
            CHECK(y.tile >= 0 && whole.tiles[static_cast<size_t>(x.tile)].key == bands.tiles[static_cast<size_t>(y.tile)].key);
        }
        CHECK(bands.engine.item.empty() && bands.guns.empty());
        Key st;
        st.ship = Id("st_ok");
        const Look s = ResolveBands(data, files, st, c);
        CHECK(s.hull.ok && s.hull.item == "st_ok" && s.hull.capacity == 9000 && s.tiles[static_cast<size_t>(s.hull.tile)].tex == "fire");
        CHECK(s.shield.why == Why::NoItem);
        std::string item;
        CHECK(!BandEffects(data, true, Id("ship_nofuse"), item).empty() && item == "ship_nofuse");
        const std::string nofuse = BandEffects(data, true, Id("ship_nofuse"), item); // (each call on its own: a comparison's two sides run in any order)
        CHECK(BandEffects(data, true, Id("ship_badfuse"), item) == nofuse && item == "ship_badfuse");
        CHECK(BandEffects(data, true, Id("ship_ok"), item) != BandEffects(data, true, Id("ship_nofuse"), item));
        CHECK(BandEffects(data, true, Id("st_none"), item).empty() && item == "st_none");
        CHECK(BandEffects(data, true, Id("no_such_ship"), item).empty() && BandEffects(data, false, Id("thr_ok"), item).empty());
    }
    {
        // no alchemy.dll: every effect file's names unreadable, every look falls back and says so
        MemFiles noCrc;
        Install(noCrc, false);
        Data d;
        CHECK(ReadData(noCrc, Inputs(), d) && !d.haveCrc && d.crcFrom.find("missing") != std::string::npos);
        Cache c;
        const Look l = Resolve(d, noCrc, key, rules, c);
        CHECK(!l.shield.ok && l.shield.why == Why::NoCrcTable && l.engine.why == Why::NoCrcTable && l.hull.why == Why::NoCrcTable);
        CHECK(l.stagesWhy == Why::NoStages && !l.guns.empty() && l.guns[0].why == Why::NoCrcTable);
        // the beam's colour comes from the ini alone: it stands without the name table
        CHECK(l.guns.size() > 1 && l.guns[1].ok && l.guns[1].from == "beam");
    }
    {
        // no install: nothing reads, everything falls back, nothing throws
        MemFiles empty;
        Data d;
        CHECK(!ReadData(empty, Inputs(), d) && d.why == Why::NoData);
        Cache c;
        const Look l = Resolve(d, empty, key, rules, c);
        CHECK(l.shield.why == Why::NoData && l.hull.why == Why::NoData && l.engine.why == Why::NoData && l.stagesWhy == Why::NoData);
        CHECK(l.guns.size() == key.weapons.size() && l.guns[0].why == Why::NoData);
        MemFiles noData;
        noData.Text("EXE\\freelancer.ini", "[Startup]\nx = 1\n");
        CHECK(!ReadData(noData, Inputs(), d) && d.why == Why::NoData);
        // Common.dll missing: the default with its provenance
        MemFiles noCommon;
        Install(noCommon);
        noCommon.f.erase("exe\\common.dll");
        CHECK(ReadData(noCommon, Inputs(), d) && d.maxFxThrottle == 0.9f && d.maxFxFrom.find("Freelancer-Decomp") != std::string::npos);
    }
    // every reason has a name
    for (int w = 0; w <= static_cast<int>(Why::NoStages); ++w)
        CHECK(strcmp(WhyName(static_cast<Why>(w)), "?") != 0);

    // ---- the same key, the same look: again, with the cache kept, on another thread
    {
        const std::string want = Text(look);
        CHECK(want.find("shield\tsh_ok\teffect e_main colour") != std::string::npos);
        CHECK(want.find("stage\tfz_fire") != std::string::npos && want.find("launcher\tcm [countermeasuredropper]\tFALLBACK") != std::string::npos);
        CHECK(Text(Resolve(data, files, key, rules, cache)) == want);
        std::string other;
        std::thread t([&] {
            Cache c;
            other = Text(Resolve(data, files, key, rules, c));
        });
        t.join();
        CHECK(other == want);
        Key k2 = key;
        CHECK(k2 == key);
        k2.weapons.pop_back();
        CHECK(k2 != key);
    }

    // ---- the byte readers fail closed on every truncation
    {
        uint32_t t[256];
        CHECK(FindCrcTable(files.f["exe\\alchemy.dll"], t) == 200 && t[1] == g_crc[1]);
        std::vector<uint8_t> junk(4096, 0);
        CHECK(FindCrcTable(junk, t) == -1);
        const std::vector<uint8_t> dll = Dll(kMaxFxExport, 0.85f);
        float v = 0;
        CHECK(ReadExportFloat(dll, kMaxFxExport, v) && v == 0.85f);
        CHECK(!ReadExportFloat(dll, "?other@@3MA", v));
        // cut anywhere before the float's last byte (file offset 0x504): no value; from there on the value, whole
        int early = 0, late = 0;
        for (size_t n = 0; n <= dll.size(); n += 7)
        {
            const std::vector<uint8_t> cut(dll.begin(), dll.begin() + n);
            v = 0;
            const bool got = ReadExportFloat(cut, kMaxFxExport, v);
            if (n < 0x504)
                early += got ? 1 : 0;
            else
                late += got && v == 0.85f ? 0 : 1;
        }
        CHECK(early == 0 && late == 0);
    }

    // ---- the test install: every ship a dealer sells resolves; the engines' colours GitHub 86's round 5 read
    if (!NeedInstall("the reticle looks over the install's DATA"))
        return;
    DiskFiles disk;
    disk.root = g_test.install;
    Data hde;
    CHECK(ReadData(disk, Inputs(), hde) && hde.haveCrc);
    alefx::Rules shown; // the readability rules as round 5 drew them
    auto lookOf = [&](const char* ship, const char* shield, const char* engine) {
        Key k;
        k.ship = Id(ship), k.shield = Id(shield), k.engine = Id(engine);
        Cache c;
        return Resolve(hde, disk, k, shown, c);
    };
    struct Seen
    {
        const char* ship;
        const char* shield;
        const char* engine;
    };
    // (the stock loadouts: Starflier DATA\SHIPS\loadouts.ini msn_playerloadout, the others their dealer's package in goods.ini)
    const Seen seen[4] = {{"ge_fighter", "shield01_mark01_lf", "ge_gf1_engine_01"},
                          {"li_elite", "shield01_mark02_hf", "ge_le_engine_01"},
                          {"rh_elite", "shield01_mark06_hf", "ge_re_engine_01"},
                          {"ku_elite", "shield01_mark04_hf", "ge_ke_engine_01"}};
    Look l[4];
    for (int i = 0; i < 4; ++i)
    {
        l[i] = lookOf(seen[i].ship, seen[i].shield, seen[i].engine);
        CHECK(l[i].shield.ok && l[i].hull.ok && l[i].engine.ok && l[i].stagesWhy == Why::None);
    }
    float head[3], base[3];
    // Starflier: yellow to pale violet
    alefx::Unpack(l[0].engine.a.ramp[0], head), alefx::Unpack(l[0].engine.a.ramp[4], base);
    CHECK(head[0] > head[2] + 0.3f && head[1] > head[2] + 0.3f && base[2] > base[1] && base[0] > 0.6f);
    // Defender: white to pale blue
    alefx::Unpack(l[1].engine.a.raw[0], head), alefx::Unpack(l[1].engine.a.raw[4], base);
    CHECK(head[0] > 0.95f && head[1] > 0.95f && head[2] > 0.95f && base[2] > base[0] + 0.2f);
    // Valkyrie: yellow-green
    alefx::Unpack(l[2].engine.a.raw[0], head);
    CHECK(head[1] > head[2] + 0.5f && head[0] > head[2] + 0.5f);
    // Dragon: white to orange
    alefx::Unpack(l[3].engine.a.raw[0], head), alefx::Unpack(l[3].engine.a.raw[4], base);
    CHECK(head[0] > 0.95f && head[2] > 0.95f && base[0] > base[1] && base[1] > base[2]);
    // the damage fire's flipbook starts on an empty frame (the measure C0 left open): its first frame gives no light
    bool fire = false;
    for (const Stage& st : l[0].stages)
        if (st.ok && st.lightFirst < 0.001f && st.lightAt > 0.1f)
            fire = true;
    CHECK(fire);
}

// modules\hud\src\h2\h2_pattern.h (the patterns plan's slice 1, "data in"): the model's keys in, the resolver's key out; a key
// in, the HoloHUD's meters' patterns out - each meter from its own chain (the picture, the band's tone and capacity, the
// engine's and thruster's states), or its fallback with the missing link named; the host's reasons when no Look came.
void Test_h2_pattern()
{
    StdTable();
    MemFiles files;
    Install(files);
    Data data;
    CHECK(ReadData(files, Inputs(), data));
    const alefx::Rules rules; // (the hosts' rules: archlook.cpp and kitlist.cpp resolve with alefx::Rules())
    auto lookFor = [&](const Key& k) {
        Cache c;
        return Resolve(data, files, k, rules, c);
    };
    auto patternsFor = [&](const Key& k) {
        const Look l = lookFor(k);
        h2::Patterns p;
        h2::PatternsOf(&l, "", p);
        return p;
    };
    auto startsWith = [](const std::string& s, const char* head) { return s.compare(0, strlen(head), head) == 0; };

    // ---- the model's own keys: the resolver's key (an unknown or none fact: 0, nothing of that kind; no weapons asked)
    h2::Own own;
    CHECK(h2::PatternKeyEmpty(h2::PatternKey(own)));
    own.shipKey.Set(Id("ship_ok")), own.shieldKey.Set(Id("sh_ok")), own.engineKey.Set(Id("eng_ok")), own.thrusterKey.Set(Id("thr_ok"));
    const Key key = h2::PatternKey(own);
    CHECK(key.ship == Id("ship_ok") && key.shield == Id("sh_ok") && key.engine == Id("eng_ok") && key.thruster == Id("thr_ok"));
    CHECK(key.weapons.empty() && !h2::PatternKeyEmpty(key));
    {
        h2::Own o2 = own;
        o2.thrusterKey.SetNone(), o2.shipKey = h2::Fact<uint32_t>();
        const Key k2 = h2::PatternKey(o2);
        CHECK(k2.thruster == 0 && k2.ship == 0 && k2.shield == Id("sh_ok"));
    }

    // ---- every meter resolved
    const Look look = lookFor(key);
    const h2::Patterns p = patternsFor(key);
    {
        const h2::PatternIn& s = p.meter[h2::kPatShield];
        CHECK(s.ok && s.why.empty() && !s.fallback && s.item == "sh_ok" && s.effect == "e_main" && s.capacity == 500 && s.states == 0);
        CHECK(s.tone == (look.shield.tone & 0xFFFFFFu) && s.tone != 0);
        CHECK(s.tile.tex == "tex_a" && s.tile.w == 4 && s.tile.h == 4 && s.tile.argb.size() == 16);
        CHECK(s.tile.key == look.tiles[static_cast<size_t>(look.shield.tile)].key && s.tile.trace.done == look.tiles[static_cast<size_t>(look.shield.tile)].trace.done);
        const h2::PatternIn& h = p.meter[h2::kPatHull];
        CHECK(h.ok && h.item == "ship_ok" && h.effect == "e_main" && h.capacity == 1000 && h.tile.w == 4 && h.states == 0);
        const h2::PatternIn& e = p.meter[h2::kPatEngine];
        CHECK(e.ok && e.item == "eng_ok" && e.effect == "e_main" && e.states == 2 && e.tone == 0 && e.tile.tex == "tex_a");
        CHECK(fabsf(e.state[0].sparam - look.engine.sparamA) < 1e-6f && e.state[1].sparam == 1 && e.state[0].lit && e.state[1].lit);
        bool ramp = true;
        for (int i = 0; i < alefx::kRamp; ++i)
            ramp = ramp && e.state[0].ramp[i] == (look.engine.a.ramp[i] & 0xFFFFFFu) && e.state[1].ramp[i] == (look.engine.b.ramp[i] & 0xFFFFFFu);
        CHECK(ramp && e.state[0].ramp[0] != 0);
        CHECK(!e.state[0].flowIn && e.state[0].flowSpeed == look.engine.a.flowSpeed && e.state[0].flicker == look.engine.a.flicker);
        const h2::PatternIn& t = p.meter[h2::kPatThruster];
        CHECK(t.ok && t.item == "thr_ok" && t.states == 1 && t.state[0].sparam == 1 && t.state[0].lit && !t.state[1].lit);
        CHECK(p.print == Print(look) && p.print.size() == 16);
        CHECK(patternsFor(key).print == p.print); // (the same key, the same patterns)
        const std::string text = h2::PatternsText(p);
        CHECK(text.find("pattern shield: sh_ok e_main, picture tex_a 4x4") != std::string::npos &&
              text.find("FALLBACK") == text.find("pattern flame: eng_ok: FALLBACK") + 23); // (eng_ok names no flame_effect: its one fallback)
        CHECK(text.find("pattern engine: eng_ok e_main (trail_effect_player)") != std::string::npos && text.find("patterns print " + p.print) != std::string::npos);
        CHECK(!p.meter[h2::kPatFlame].ok && startsWith(p.meter[h2::kPatFlame].why, WhyName(Why::NoEffectNamed)));
    }
    {
        // the throttle's faces (slice 3, h2_pattern.h EngineFaces): the flame at any throttle, the cruise effect at the charge
        // and in cruise, the thruster burning; a face with nothing its own draws the throttle's; the model's state picks one
        Key k;
        k.engine = Id("eng_flame");
        const h2::Patterns fp = patternsFor(k);
        const h2::PatternIn& f = fp.meter[h2::kPatFlame];
        CHECK(f.ok && f.states == 1 && f.source == "flame_effect" && f.state[0].lit && f.tile.tex == "tex_a");
        h2::EngineFaceIn faces[h2::kFaces];
        h2::EngineFaces(fp, faces);
        CHECK(faces[h2::kFaceThrottle].from == &fp.meter[h2::kPatFlame] && faces[h2::kFaceCharge].from == &fp.meter[h2::kPatEngine] &&
              faces[h2::kFaceCruise].st == &fp.meter[h2::kPatEngine].state[1] && faces[h2::kFaceBurn].from == &fp.meter[h2::kPatFlame]);
        k.thruster = Id("thr_ok");
        const h2::Patterns tp = patternsFor(k);
        h2::EngineFaces(tp, faces);
        CHECK(faces[h2::kFaceBurn].from == &tp.meter[h2::kPatThruster] && faces[h2::kFaceCruise].tile == &tp.meter[h2::kPatEngine].tile);
        k.engine = Id("eng_npc");
        const h2::Patterns np = patternsFor(k);
        h2::EngineFaces(np, faces);
        CHECK(!faces[h2::kFaceThrottle].from && !faces[h2::kFaceCharge].from && faces[h2::kFaceBurn].from == &np.meter[h2::kPatThruster]);
        h2::Own o;
        CHECK(h2::EngineFaceOf(o) == h2::kFaceThrottle);
        o.engine.Set(h2::kEngCruiseCharge);
        CHECK(h2::EngineFaceOf(o) == h2::kFaceCharge);
        o.engine.Set(h2::kEngCruise);
        CHECK(h2::EngineFaceOf(o) == h2::kFaceCruise);
        o.engine.Set(h2::kEngBurner);
        CHECK(h2::EngineFaceOf(o) == h2::kFaceBurn);
        o.engine.Set(h2::kEngDisrupted);
        CHECK(h2::EngineFaceOf(o) == h2::kFaceThrottle);
        const uint32_t r[alefx::kRamp] = {0xFF0000, 0x00FF00, 0x0000FF, 0x000000, 0xFFFFFF};
        CHECK(h2::RampAt(r, 0) == 0xFF0000 && h2::RampAt(r, 0.25f) == 0x00FF00 && h2::RampAt(r, 1) == 0xFFFFFF && h2::RampAt(r, -1) == 0xFF0000);
        CHECK(h2::RampAt(r, 0.125f) == 0x808000);
    }

    // ---- every fallback named: the first missing link (reticlelook::WhyName, its name after it) and what draws instead
    {
        const h2::Patterns none = patternsFor(Key());
        const char* plain[h2::kPatMeters] = {kPlainShield, kPlainHull, kPlainMeter, kPlainMeter, kPlainMeter};
        for (int i = 0; i < h2::kPatMeters; ++i)
            CHECK(!none.meter[i].ok && none.meter[i].why == WhyName(Why::NoItem) && none.meter[i].fallback == plain[i] && none.meter[i].tile.w == 0);
        CHECK(!none.print.empty()); // (a Look came: its print, even with nothing in it)
    }
    auto engineIs = [&](const char* nick, Why w) {
        Key k;
        k.engine = Id(nick);
        const h2::PatternIn e = patternsFor(k).meter[h2::kPatEngine];
        return !e.ok && startsWith(e.why, WhyName(w)) && e.fallback == kPlainMeter && e.states == 0 && e.item == (w == Why::NotInData ? "" : nick);
    };
    CHECK(engineIs("eng_none", Why::NoEffectNamed));
    CHECK(engineIs("eng_noentry", Why::NoEffectEntry));
    CHECK(engineIs("eng_novis", Why::NoVisEffect));
    CHECK(engineIs("eng_noale", Why::NoAleFile));
    CHECK(engineIs("eng_badale", Why::AleUnreadable));
    CHECK(engineIs("eng_inale", Why::NoEffectInAle));
    CHECK(engineIs("eng_dark", Why::NothingAlight));
    CHECK(engineIs("thr_ok", Why::NotInData));
    {
        Key k;
        k.engine = Id("eng_noentry");
        CHECK(patternsFor(k).meter[h2::kPatEngine].why.find("e_missing") != std::string::npos); // (the missing link's own name)
    }
    auto shieldIs = [&](const char* nick, Why w) {
        Key k;
        k.shield = Id(nick);
        const h2::PatternIn s = patternsFor(k).meter[h2::kPatShield];
        return !s.ok && startsWith(s.why, WhyName(w)) && s.fallback == kPlainShield && s.tone == 0;
    };
    CHECK(shieldIs("sh_notex", Why::NoTexture));
    CHECK(shieldIs("sh_rle", Why::TextureUnreadable));
    CHECK(shieldIs("sh_none", Why::NoEffectNamed));
    {
        Key k;
        k.ship = Id("ship_noeff");
        CHECK(startsWith(patternsFor(k).meter[h2::kPatHull].why, WhyName(Why::NoEffectNamed)) && patternsFor(k).meter[h2::kPatHull].fallback == kPlainHull);
        k.ship = Id("no_such_ship");
        CHECK(startsWith(patternsFor(k).meter[h2::kPatHull].why, WhyName(Why::NotInData)));
    }
    {
        // no alchemy.dll, no install: every meter falls back and says why
        MemFiles noCrc;
        Install(noCrc, false);
        Data d;
        CHECK(ReadData(noCrc, Inputs(), d));
        Cache c;
        const Look l = Resolve(d, noCrc, key, rules, c);
        h2::Patterns np;
        h2::PatternsOf(&l, "", np);
        for (int i = 0; i < h2::kPatMeters; ++i) // (eng_ok names no flame: that link missing first)
            CHECK(!np.meter[i].ok && startsWith(np.meter[i].why, WhyName(i == h2::kPatFlame ? Why::NoEffectNamed : Why::NoCrcTable)));
        MemFiles empty;
        Data d0;
        CHECK(!ReadData(empty, Inputs(), d0));
        Cache c0;
        const Look l0 = Resolve(d0, empty, key, rules, c0);
        h2::PatternsOf(&l0, "", np);
        for (int i = 0; i < h2::kPatMeters; ++i)
            CHECK(!np.meter[i].ok && startsWith(np.meter[i].why, WhyName(Why::NoData)));
    }
    {
        // the host's reasons (no Look came: off, resolving, the tables, the worker, no key): every meter plain, saying it
        h2::Patterns hp;
        h2::PatternsOf(nullptr, "looks: resolving", hp);
        const char* plain[h2::kPatMeters] = {kPlainShield, kPlainHull, kPlainMeter, kPlainMeter, kPlainMeter};
        for (int i = 0; i < h2::kPatMeters; ++i)
            CHECK(!hp.meter[i].ok && hp.meter[i].why == "looks: resolving" && hp.meter[i].fallback == plain[i]);
        CHECK(hp.print.empty() && h2::PatternsText(hp).find("FALLBACK " + std::string(kPlainShield) + " (looks: resolving)") != std::string::npos);
        h2::PatternsOf(nullptr, "", hp);
        CHECK(hp.meter[h2::kPatHull].why == "no look handed");
        // a resolved Look replaces whatever stood before (the out is made whole)
        h2::PatternsOf(&look, "", hp);
        CHECK(hp.meter[h2::kPatShield].ok && hp.print == p.print);
    }
    {
        // the pattern drawn (slice 2): the base's values (tools\bench\dresses\base_traced.json's rows), and a cell's tile -
        // a soft disc traced to a blob draws the soft glow (whole in the middle, nothing in the corners), the same disc as its
        // picture (untraced) its light; a picture with no pixels nothing, said
        const archdress::Motif s = h2::BaseMotif(0, "kioncanring"), sm = h2::BaseMotif(0, "fx\\smokecard"), hm = h2::BaseMotif(1, "kioncanring");
        CHECK(s.trace && s.alpha == 1.0f && s.white == 0.45f && s.unlit == 0.12f && s.count == 1);
        CHECK(sm.count == 0 && sm.pitchPx == 46 && sm.alpha == 0.85f && sm.white == 0.30f && sm.gain == 1.6f);
        CHECK(hm.trace && hm.alpha == 0.75f && hm.white == 0.30f && hm.unlit == 0.12f);
        Tile t;
        t.key = "disc|test", t.tex = "disc", t.w = t.h = 64;
        t.argb.resize(64 * 64);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
            {
                const float r = hypotf(x - 31.5f, y - 31.5f) / 24, l = r < 1 ? 1 - r * r : 0.0f;
                t.argb[static_cast<size_t>(y) * 64 + x] = 0xFF000000u | 0x010101u * static_cast<uint32_t>(l * 255);
            }
        t.trace = motiftrace::Make(t.argb.data(), 64, 64);
        std::string drawn;
        const int w = 40, h = 20;
        const std::vector<float> g = h2::PatternTile(t, s, w, h, 1, 1, drawn);
        printf("  pattern tile: %s (%s)\n", drawn.c_str(), motiftrace::Summary(t.trace).c_str());
        CHECK(g.size() == static_cast<size_t>(w * h));
        if (t.trace.form == "blob")
            CHECK(drawn.compare(0, 11, "traced glow") == 0 && g[static_cast<size_t>(h / 2) * w + w / 2] > 0.9f * s.holoSoft && g[0] == 0.0f); // (the glow's own strength, Motif::holoSoft)
        archdress::Motif pic = s;
        pic.trace = false, pic.count = 1, pic.size = 2, pic.gain = 1;
        const std::vector<float> q = h2::PatternTile(t, pic, w, h, 1, 1, drawn);
        CHECK(drawn == "picture" && q[static_cast<size_t>(h / 2) * w + w / 2] > 0.9f && q[0] == 0.0f);
        Tile none;
        h2::PatternTile(none, pic, w, h, 1, 1, drawn);
        CHECK(drawn == "nothing: no picture");
        // the house's copies (Motif::copies: personas_r4's two rings a shield cell): a ring traced as shapes drawn twice at
        // +- spread of the cell's length, each ring's middle and the gap between them empty; keyed only when set; the
        // copies' own lean moves the rows above the middle along
        {
            Tile ring;
            ring.key = "ring|test", ring.tex = "ring", ring.w = ring.h = 64;
            ring.argb.resize(64 * 64);
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 64; ++x)
                {
                    const float d = fabsf(hypotf(x - 31.5f, y - 31.5f) - 22), l = d < 3 ? 1 - d / 3 : 0.0f;
                    ring.argb[static_cast<size_t>(y) * 64 + x] = 0xFF000000u | 0x010101u * static_cast<uint32_t>(l * 255);
                }
            ring.trace = motiftrace::Make(ring.argb.data(), 64, 64);
            archdress::Motif two = s;
            two.copies = 2, two.spread = 0.25f, two.copySize = 1.6f;
            const int rw = 60, rh = 24;
            const std::vector<float> rt = h2::PatternTile(ring, two, rw, rh, 1, 1, drawn);
            printf("  copies tile: %s (%s)\n", drawn.c_str(), motiftrace::Summary(ring.trace).c_str());
            CHECK(drawn.find("x2 (the house's copies)") != std::string::npos);
            float inkL = 0, inkR = 0;
            for (int y = 0; y < rh; ++y)
                for (int x = 0; x < rw; ++x)
                    (x < rw / 2 ? inkL : inkR) = std::max(x < rw / 2 ? inkL : inkR, rt[static_cast<size_t>(y) * rw + x]);
            const auto at = [&](const std::vector<float>& v, int x, int y) { return v[static_cast<size_t>(y) * rw + x]; };
            CHECK(inkL > 0.5f && inkR > 0.5f && at(rt, 15, 12) < 0.3f && at(rt, 45, 12) < 0.3f && at(rt, 30, 12) < 0.3f);
            CHECK(h2::PatternMotifKey(sm).size() == 14 && h2::PatternMotifKey(two) != h2::PatternMotifKey(s));
            archdress::Motif leant = two;
            leant.lean = 1;
            const std::vector<float> lt = h2::PatternTile(ring, leant, rw, rh, 1, 1, drawn);
            float topR = 0, topL = 0; // (the top row's ink: leaning along, it moves outward - away from the crown, + x)
            for (int x = 0; x < rw; ++x)
                topR += at(lt, x, 2) * x, topL += at(rt, x, 2) * x;
            CHECK(h2::PatternMotifKey(leant) != h2::PatternMotifKey(two) && lt != rt && topR > topL);
            // nested copies (Motif::nest: a smaller ring about each copy's middle) and a taper (narrower outward, wider
            // inward): keyed, more ink near each middle, the upper half's ink nearer the middle along than the lower's
            archdress::Motif nested = two, tapered = two;
            nested.nest = 2, nested.nestStep = 0.5f, tapered.taper = 0.6f;
            const std::vector<float> nt = h2::PatternTile(ring, nested, rw, rh, 1, 1, drawn), tt = h2::PatternTile(ring, tapered, rw, rh, 1, 1, drawn);
            float nearR = 0, nearN = 0, upper = 0, upperW = 0, lower = 0, lowerW = 0;
            for (int y = 0; y < rh; ++y)
                for (int x = 0; x < rw / 2; ++x)
                {
                    const float dx = x + 0.5f - 15, dy = y + 0.5f - 12;
                    if (hypotf(dx, dy) < 4.5f)
                        nearR += at(rt, x, y), nearN += at(nt, x, y);
                    if (dy < -1)
                        upper += at(tt, x, y) * fabsf(dx), upperW += at(tt, x, y);
                    else if (dy > 1)
                        lower += at(tt, x, y) * fabsf(dx), lowerW += at(tt, x, y);
                }
            CHECK(h2::PatternMotifKey(nested) != h2::PatternMotifKey(two) && h2::PatternMotifKey(tapered) != h2::PatternMotifKey(two));
            CHECK(nearN > nearR + 1 && upperW > 0 && lowerW > 0 && upper / upperW < lower / lowerW);
            // warped copies (Motif::warp: personas_r4 arch2.py redraw): laid in the plain cell (len x the band), then into the
            // cell's own silhouette row by row - here a claw, its foot 50 texels wide, its top 4 wide at x 40..44, taller than
            // the band (rows 0..23 against the band's 6..18). Every texel of ink lies within the claw's span at its row (a
            // stroke's reach past it), the top rows' ink near the claw's narrow top, keyed only when set; a frame without a
            // silhouette draws as unwarped
            {
                h2::CellAt cf;
                cf.len = static_cast<float>(rw), cf.mid = cf.half = rh / 2.0f;
                cf.outline = {5, 24, 55, 24, 44, 0, 40, 0};
                cf.bandMid = 12, cf.bandHalf = 6;
                archdress::Motif warped = two;
                warped.warp = true;
                const std::vector<float> wt = h2::PatternTile(ring, warped, rw, rh, 1, 1, drawn, &cf);
                CHECK(drawn.find("warped into the cell") != std::string::npos && h2::PatternMotifKey(warped) != h2::PatternMotifKey(two));
                float outside = 0, inside = 0, topInk = 0, topX = 0;
                for (int y = 0; y < rh; ++y)
                {
                    float xl = 0, xr = 0;
                    CHECK(h2::patterndetail::SpanAt(cf.outline, y + 0.5f, xl, xr));
                    for (int x = 0; x < rw; ++x)
                    {
                        const float v = at(wt, x, y);
                        (x + 0.5f < xl - 2.5f || x + 0.5f > xr + 2.5f ? outside : inside) += v;
                        if (y < 6)
                            topInk += v, topX += v * (x + 0.5f);
                    }
                }
                CHECK(inside > 20 && outside < 0.5f && topInk > 0.5f && fabsf(topX / topInk - 42) < 6);
                float x0, y0, x1, y1; // (the plain cell's corners onto the claw's: its outer edge onto the top, its inner onto the foot)
                h2::WarpInto(cf, rw / 2.0f, rw / 2.0f, -6, x0, y0), h2::WarpInto(cf, rw / 2.0f, -rw / 2.0f, 6, x1, y1);
                CHECK(fabsf(y0) < 0.01f && fabsf(x0 - 44) < 0.05f && fabsf(y1 - 24) < 0.01f && fabsf(x1 - 5) < 0.05f);
                h2::CellAt plain = cf;
                plain.outline.clear();
                CHECK(h2::PatternTile(ring, warped, rw, rh, 1, 1, drawn, &plain) == h2::PatternTile(ring, two, rw, rh, 1, 1, drawn, &plain));
            }
        }
        // the HoloHUD's strength: one in every look, over as much of the body's light as the entry says; the house's raster
        // (Motif::raster): dark lines for the knock-out only, upright on the screen at the cell's angle, keyed only when set,
        // none under 2 screen pixels a period
        {
            archdress::Row row;
            archdress::Motif e = s;
            e.holoClear = 0.55f;
            row.motifs.push_back(e);
            const archdress::Motif hb = h2::BandMotif(0, &row, "kioncanring"), kb = h2::BandMotif(0, nullptr, "kioncanring");
            CHECK(hb.alpha == h2::kBandAlpha && hb.clear == 0.55f);
            CHECK(kb.alpha == h2::kBandAlpha && kb.clear == 0.80f); // (no row: the base's own, light rings on its body)
            row.motifs.back() = archdress::Motif();
            const archdress::Motif nb = h2::BandMotif(0, &row, "kioncanring"); // (an entry without the keys)
            CHECK(nb.alpha == h2::kBandAlpha && nb.clear == h2::kBandClear);
            archdress::Motif r = s;
            r.raster = 1, r.rasterPx = 3, r.rasterOffPx = 1, r.rasterDark = 0.2f;
            const int rw = 30, rh = 12;
            CHECK(h2::PatternRaster(s, rw, rh, 1, 1, 0).empty() && h2::PatternMotifKey(r) != h2::PatternMotifKey(s) && h2::PatternMotifKey(sm).size() == 14);
            const std::vector<float> c0 = h2::PatternRaster(r, rw, rh, 1, 1, 0), c30 = h2::PatternRaster(r, rw, rh, 1, 1, 0.5236f);
            CHECK(c0.size() == static_cast<size_t>(rw * rh) && c30.size() == c0.size());
            bool upright = true, leans = false;
            float most = 0;
            int darkCols = 0;
            for (int x = 0; x < rw; ++x)
            {
                for (int y = 1; y < rh; ++y)
                    upright = upright && c0[static_cast<size_t>(y) * rw + x] == c0[static_cast<size_t>(x)],
                    leans = leans || fabsf(c30[static_cast<size_t>(y) * rw + x] - c30[static_cast<size_t>(x)]) > 0.05f;
                most = std::max(most, c0[static_cast<size_t>(x)]);
                darkCols += c0[static_cast<size_t>(x)] > 0.05f;
            }
            CHECK(upright && leans && most > 0.09f && most <= 0.2f + 1e-6f && darkCols >= 10 && darkCols <= 20);
            // (whole screen pixels a period, at least 3: none at 768 lines (2 px), drawn at 1440 (4 px))
            CHECK(h2::PatternRaster(r, rw, rh, 768.0f / 1080, 1, 0).empty() && !h2::PatternRaster(r, rw, rh, 1440.0f / 1080, 1, 0).empty());
            // in the atlas: the knock-out keeps 1 - dark where nothing covers it; the coverage takes none of it
            h2::Atlas ra;
            std::vector<h2::Atlas::PatternFace> f(1);
            f[0].cov.assign(c0.size(), 0.0f), f[0].dark = c0;
            float ruv[4], rkn[4];
            CHECK(ra.PatternPlace(11, rw, rh, f, 0, 0.55f, rw, ruv, rkn));
            int xm = 0;
            for (int x = 0; x < rw; ++x)
                xm = c0[static_cast<size_t>(x)] > c0[static_cast<size_t>(xm)] ? x : xm;
            const std::vector<uint32_t>& tx = ra.Texels();
            auto texel = [&](const float b[4], int x, int y) {
                const float u = b[0] + (b[2] - b[0]) * x / (rw - 1), v = b[1] + (b[3] - b[1]) * y / (rh - 1);
                return tx[static_cast<size_t>(floorf(v * ra.Height())) * h2::Atlas::kW + static_cast<size_t>(floorf(u * h2::Atlas::kW))];
            };
            CHECK((texel(rkn, xm, rh / 2) >> 24) == static_cast<uint32_t>((1 - c0[static_cast<size_t>(xm)]) * 255.0f + 0.5f) && (texel(ruv, xm, rh / 2) >> 24) == 0);
            f[0].dark.resize(3);
            CHECK(!ra.PatternPlace(12, rw, rh, f, 0, 0.55f, rw, ruv, rkn)); // (its size not the coverage's: refused)
            // the DOTS (raster 4, the Order's: fam.py ra_dots): the grid's lines, at 1080 the grid's own; their light
            // (rasterLift) in each lattice cell between the lines, none on them; keyed only on the dots; above 1080 the
            // edges soft over the screen's scale (more texels between none and full than the grid's)
            archdress::Motif gr = s, dt = s;
            gr.raster = 3, dt.raster = 4, gr.rasterPx = dt.rasterPx = 3, gr.rasterOffPx = dt.rasterOffPx = 1, gr.rasterDark = dt.rasterDark = 0.2f;
            dt.rasterLift = 0.5f;
            CHECK(h2::PatternRaster(gr, rw, rh, 1, 1, 0.3f) == h2::PatternRaster(dt, rw, rh, 1, 1, 0.3f));
            CHECK(h2::PatternRaster(gr, rw, rh, 1, 1, 0, true).empty() && h2::PatternMotifKey(dt) != h2::PatternMotifKey(gr) && h2::RasterOn(dt));
            archdress::Motif grl = gr;
            grl.rasterLift = 0.5f;
            CHECK(h2::PatternMotifKey(grl) == h2::PatternMotifKey(gr)); // (a lift on another kind: ignored, its key kept)
            const std::vector<float> lf = h2::PatternRaster(dt, rw, rh, 1, 1, 0, true), dk = h2::PatternRaster(dt, rw, rh, 1, 1, 0);
            CHECK(lf.size() == dk.size() && lf.size() == static_cast<size_t>(rw * rh));
            float lmax = 0;
            bool apart = true;
            for (size_t i = 0; i < lf.size(); ++i)
                lmax = std::max(lmax, lf[i]), apart = apart && !(lf[i] > 0.3f && dk[i] > 0.05f);
            CHECK(lmax > 0.49f && lmax <= 0.5f + 1e-6f && apart);
            int softG = 0, softD = 0;
            const std::vector<float> g2 = h2::PatternRaster(gr, rw, rh, 2, 1, 0), d2 = h2::PatternRaster(dt, rw, rh, 2, 1, 0);
            for (size_t i = 0; i < g2.size() && g2.size() == d2.size(); ++i)
                softG += g2[i] > 0.02f && g2[i] < 0.18f, softD += d2[i] > 0.02f && d2[i] < 0.18f;
            CHECK(softD > softG);
        }
        // the atlas places a tile once, its knock-out beside it (1 - clear x coverage)
        h2::Atlas at;
        float uv[4], kn[4], uv2[4], kn2[4];
        CHECK(!at.PatternUv(7, uv, kn) && at.PatternPlace(7, w, h, q, 1, uv, kn) && at.PatternUv(7, uv2, kn2));
        CHECK(uv[0] == uv2[0] && kn[2] == kn2[2] && kn[0] > uv[2]);
        // its middle texel the tile's own, the knock-out 1 - it; the margin round it (half the tile) no pattern
        {
            const std::vector<uint32_t>& tx = at.Texels();
            auto texel = [&](float u, float v) {
                return tx[static_cast<size_t>(floorf(v * at.Height())) * h2::Atlas::kW + static_cast<size_t>(floorf(u * h2::Atlas::kW))];
            };
            const float um = (uv[0] + uv[2]) / 2, vm = (uv[1] + uv[3]) / 2, km = (kn[0] + kn[2]) / 2;
            const float du = (uv[2] - uv[0]) * h2::Atlas::kPatternMargin * 0.9f, dv = (uv[3] - uv[1]) * h2::Atlas::kPatternMargin * 0.9f;
            const uint32_t mid = texel(um, vm) >> 24, kmid = texel(km, vm) >> 24;
            CHECK(mid > 200 && kmid == 255 - mid);
            CHECK(texel(uv[0] - du, vm) >> 24 == 0 && texel(uv[2] + du, vm) >> 24 == 0 && texel(um, uv[1] - dv) >> 24 == 0 &&
                  texel(um, uv[3] + dv) >> 24 == 0 && texel(kn[0] - du, vm) >> 24 == 255 && texel(kn[2] + du, vm) >> 24 == 255);
        }
        const uint32_t v0 = at.Version();
        CHECK(at.PatternPlace(7, w, h, q, 1, uv, kn) && at.Version() == v0);
        // a tile with faces (slice 3: the throttle's): the shown face's colour in the box; another face shown writes the same
        // box (a new version), the same face nothing; a face's colours sized wrong, or a cell longer than the tile: refused
        {
            std::vector<h2::Atlas::PatternFace> fs(2);
            fs[0].cov = q, fs[0].rgb.assign(q.size(), 0xFF0000);
            fs[1].cov = q, fs[1].rgb.assign(q.size(), 0x0000FF);
            CHECK(at.PatternPlace(8, w, h, fs, 1, 0, w / 2, uv, kn));
            const std::vector<uint32_t>& tx = at.Texels();
            auto texel = [&](float u, float v) {
                return tx[static_cast<size_t>(floorf(v * at.Height())) * h2::Atlas::kW + static_cast<size_t>(floorf(u * h2::Atlas::kW))];
            };
            const float um = (uv[0] + uv[2]) / 2, vm = (uv[1] + uv[3]) / 2, km = (kn[0] + kn[2]) / 2;
            CHECK((texel(um, vm) & 0xFFFFFF) == 0x0000FF && texel(um, vm) >> 24 > 200 && texel(km, vm) == 0xFFFFFFFFu); // (clear 0)
            const uint32_t v1 = at.Version();
            CHECK(!at.PatternShow(8, 1) && at.Version() == v1 && at.PatternShow(8, 0) && at.Version() > v1);
            CHECK((texel(um, vm) & 0xFFFFFF) == 0xFF0000 && !at.PatternShow(8, 2) && !at.PatternShow(99, 0) && !at.PatternShow(7, 0));
            // (the margin a cell's: half a cell of nothing round the long tile)
            const float dm = (uv[2] - uv[0]) * h2::Atlas::kPatternMargin * 0.5f * 0.9f;
            CHECK(texel(uv[0] - dm, vm) >> 24 == 0 && texel(uv[2] + dm, vm) >> 24 == 0);
            fs[1].rgb.resize(3);
            CHECK(!at.PatternPlace(9, w, h, fs, 0, 0, w, uv, kn) && !at.PatternPlace(10, w, h, std::vector<h2::Atlas::PatternFace>(1, fs[0]), 0, 0, w + 1, uv, kn));
        }
    }
}
