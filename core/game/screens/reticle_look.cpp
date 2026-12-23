// The holographic reticle's looks resolved from an install's DATA, read through the caller's Files: reticle_look.h.
// The chains are the game's own (docs\game\combat.md "Hit effects"); the effect files are read by core\game\alefx.h,
// the ini files by core\game\ini.h (text or BINI), the UTF containers by core\game\utf.h - all from bytes.
#include "reticle_look.h"

#include "game/flhash.h"
#include "game/ini.h"
#include "game/utf.h"
#include "str.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace reticlelook
{
using str::Lower;

const char* WhyName(Why w)
{
    switch (w)
    {
    case Why::None: return "resolved";
    case Why::NoData: return "no data";
    case Why::NoItem: return "none mounted";
    case Why::NotInData: return "not in the data";
    case Why::NoEffectNamed: return "names no effect";
    case Why::NoEffectEntry: return "no [Effect]";
    case Why::NoVisEffect: return "no [VisEffect]";
    case Why::NoAleFile: return "no .ale file";
    case Why::AleUnreadable: return ".ale unreadable";
    case Why::NoCrcTable: return "no alchemy.dll name table";
    case Why::NoEffectInAle: return "no matching effect in the .ale";
    case Why::NothingAlight: return "nothing alight at that state";
    case Why::NoTexture: return "no texture named";
    case Why::TextureUnreadable: return "texture unreadable";
    case Why::NoStages: return "no damage stages";
    }
    return "?";
}

// ---------------------------------------------------------------- bytes
static bool ReadIni(const Files& f, const std::string& path, std::vector<ini::Section>& out)
{
    std::vector<uint8_t> b;
    if (!f.Read(path, b))
        return false;
    out = ini::Parse(std::vector<char>(b.begin(), b.end()));
    return true;
}

static uint32_t Le32(const std::vector<uint8_t>& b, size_t at)
{
    uint32_t v = 0;
    if (at < b.size() && b.size() - at >= 4)
        memcpy(&v, &b[at], 4);
    return v;
}

long FindCrcTable(const std::vector<uint8_t>& dll, uint32_t out[256])
{
    for (size_t o = 0; o + 1024 <= dll.size(); o += 4)
    {
        if (Le32(dll, o) != 0 || Le32(dll, o + 4) == 0 || Le32(dll, o + 512) != 0xEDB88320u)
            continue;
        uint32_t t[256];
        memcpy(t, &dll[o], sizeof t);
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
            memcpy(out, t, sizeof t);
            return static_cast<long>(o);
        }
    }
    return -1;
}

// A relative virtual address of the image to its offset in the file, through the section table; -1 outside every section.
static long RvaToFile(const std::vector<uint8_t>& b, uint32_t peAt, uint32_t rva)
{
    const unsigned sections = Le32(b, peAt + 4) >> 16 & 0xFFFF, optSize = Le32(b, peAt + 20) & 0xFFFF;
    const size_t table = static_cast<size_t>(peAt) + 24 + optSize;
    for (unsigned i = 0; i < sections && i < 96; ++i)
    {
        const size_t s = table + i * 40;
        const uint32_t vsize = Le32(b, s + 8), va = Le32(b, s + 12), rawSize = Le32(b, s + 16), raw = Le32(b, s + 20);
        const uint32_t span = std::max(vsize, rawSize);
        if (rva >= va && rva - va < span && rva - va < rawSize)
            return static_cast<long>(raw + (rva - va));
    }
    return -1;
}

bool ReadExportFloat(const std::vector<uint8_t>& b, const char* name, float& out)
{
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z')
        return false;
    const uint32_t pe = Le32(b, 0x3C);
    if (pe > b.size() || Le32(b, pe) != 0x00004550u || (Le32(b, pe + 24) & 0xFFFF) != 0x10B) // "PE\0\0", a 32-bit image
        return false;
    const uint32_t expRva = Le32(b, pe + 24 + 96); // the optional header's first data directory: the exports
    const long ex = RvaToFile(b, pe, expRva);
    if (!expRva || ex < 0)
        return false;
    const uint32_t nNames = Le32(b, ex + 24), funcs = Le32(b, ex + 28), names = Le32(b, ex + 32), ords = Le32(b, ex + 36);
    const long fFuncs = RvaToFile(b, pe, funcs), fNames = RvaToFile(b, pe, names), fOrds = RvaToFile(b, pe, ords);
    if (fFuncs < 0 || fNames < 0 || fOrds < 0)
        return false;
    const size_t len = strlen(name);
    for (uint32_t i = 0; i < nNames && i < 65536; ++i)
    {
        const long fn = RvaToFile(b, pe, Le32(b, fNames + 4 * i));
        if (fn < 0 || static_cast<size_t>(fn) + len + 1 > b.size() || memcmp(&b[fn], name, len + 1) != 0)
            continue;
        const uint32_t ord = Le32(b, fOrds + 2 * i) & 0xFFFF;
        const long at = RvaToFile(b, pe, Le32(b, fFuncs + 4 * ord));
        if (at < 0 || static_cast<size_t>(at) + 4 > b.size())
            return false;
        memcpy(&out, &b[at], 4);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- the tables
static float Num(const std::string* v) { return v ? static_cast<float>(atof(v->c_str())) : 0.0f; }
static std::string Low(const std::string* v) { return v ? Lower(*v) : std::string(); }

static std::vector<Data::Tier> Tiers(const ini::Section& s, const char* key)
{
    std::vector<Data::Tier> out;
    for (const std::string& v : s.All(key))
    {
        const std::vector<std::string> f = ini::Fields(v);
        if (f.size() >= 2 && !f[1].empty())
            out.push_back({static_cast<float>(atof(f[0].c_str())), Lower(f[1])});
    }
    std::stable_sort(out.begin(), out.end(), [](const Data::Tier& a, const Data::Tier& b) { return a.damage < b.damage; });
    return out;
}

// The most coloured of a beam's colour lines, at full light (a beam's core is white).
static bool BeamTone(const ini::Section& s, uint32_t& tone)
{
    int best = -1;
    for (const char* key : {"outter_color", "sec_outter_color", "tail_color", "sec_core_color", "core_color", "tip_color"})
    {
        const std::string* v = s.Get(key);
        if (!v)
            continue;
        const std::vector<std::string> f = ini::Fields(*v);
        if (f.size() < 3)
            continue;
        const int c[3] = {atoi(f[0].c_str()), atoi(f[1].c_str()), atoi(f[2].c_str())};
        const int hi = std::max(c[0], std::max(c[1], c[2])), lo = std::min(c[0], std::min(c[1], c[2]));
        if (hi < 24 || hi - lo <= best)
            continue;
        best = hi - lo;
        tone = (static_cast<uint32_t>(std::min(255, c[0] * 255 / hi)) << 16) | (static_cast<uint32_t>(std::min(255, c[1] * 255 / hi)) << 8) |
               static_cast<uint32_t>(std::min(255, c[2] * 255 / hi));
    }
    return best >= 0;
}

bool ReadData(const Files& files, const Inputs& in, Data& d)
{
    d = Data();
    std::vector<ini::Section> fl;
    if (!ReadIni(files, "EXE\\freelancer.ini", fl))
        return d.detail = "EXE\\freelancer.ini", false;
    std::map<std::string, std::vector<std::string>> lists;
    for (const ini::Section& s : fl)
        if (s.type == "data")
            for (const auto& kv : s.kv)
                lists[kv.first].push_back("DATA\\" + kv.second);
    if (lists.empty())
        return d.detail = "EXE\\freelancer.ini [Data]", false;
    auto each = [&](const char* key, auto&& fn) {
        for (const std::string& path : lists[key])
        {
            std::vector<ini::Section> secs;
            ++d.files;
            if (!ReadIni(files, path, secs))
            {
                ++d.filesMissing;
                continue;
            }
            for (const ini::Section& s : secs)
                fn(s);
        }
    };
    each("equipment", [&](const ini::Section& s) {
        const std::string* nick = s.Get("nickname");
        if (!nick)
            return;
        const std::string& t = s.type;
        if (t == "munition" || t == "mine" || t == "countermeasure")
        {
            d.ammo[Lower(*nick)] = {Low(s.Get("const_effect")), Low(s.Get("munition_hit_effect"))};
            return;
        }
        Data::Item it;
        it.nick = *nick, it.kind = t, it.idsName = atoi(s.Get("ids_name") ? s.Get("ids_name")->c_str() : "0");
        if (t == "engine") // (never trail_effect: the other ships' trail, reticle_look.h Meter)
            it.effect = Low(s.Get("trail_effect_player")), it.flame = Low(s.Get("flame_effect"));
        else if (t == "thruster")
            it.effect = Low(s.Get("particles"));
        else if (t == "shieldgenerator")
            it.tiers = Tiers(s, "shield_hit_effects"), it.capacity = Num(s.Get("max_capacity"));
        else if (t == "gun")
            it.effect = Low(s.Get("projectile_archetype")), it.flash = Low(s.Get("flash_particle_name")), it.power = Num(s.Get("power_usage")),
            it.refire = Num(s.Get("refire_delay"));
        else if (t == "minedropper" || t == "countermeasuredropper")
            it.effect = Low(s.Get("projectile_archetype"));
        d.items[flhash::CreateId(*nick)] = std::move(it);
    });
    each("ships", [&](const ini::Section& s) {
        const std::string* nick = s.Get("nickname");
        if (s.type != "ship" || !nick)
            return;
        Data::Ship sh;
        sh.nick = *nick, sh.hitPts = Num(s.Get("hit_pts")), sh.idsName = atoi(s.Get("ids_name") ? s.Get("ids_name")->c_str() : "0");
        sh.tiers = Tiers(s, "surface_hit_effects");
        for (const std::string& v : s.All("fuse"))
        {
            const std::vector<std::string> f = ini::Fields(v);
            if (f.size() >= 3 && atof(f[2].c_str()) > 0)
                sh.fuses.push_back({Lower(f[0]), static_cast<float>(atof(f[2].c_str()))});
        }
        d.ships[flhash::CreateId(*nick)] = std::move(sh);
    });
    each("solar", [&](const ini::Section& s) {
        const std::string* nick = s.Get("nickname");
        if (s.type != "solar" || !nick)
            return;
        Data::Ship sh;
        sh.nick = *nick, sh.hitPts = Num(s.Get("hit_pts")), sh.tiers = Tiers(s, "surface_hit_effects");
        d.solars[flhash::CreateId(*nick)] = std::move(sh);
    });
    for (const std::string& path : lists["fuses"])
    {
        std::vector<ini::Section> secs;
        ++d.files;
        if (!ReadIni(files, path, secs))
        {
            ++d.filesMissing;
            continue;
        }
        std::string cur;
        for (const ini::Section& s : secs)
            if (s.type == "fuse")
            {
                const std::string* n = s.Get("name");
                const std::string* death = s.Get("death_fuse");
                cur = n && !(death && Lower(*death) == "true") ? Lower(*n) : std::string();
                if (!cur.empty())
                    d.fuses[cur];
            }
            else if (s.type == "start_effect" && !cur.empty())
                if (const std::string* e = s.Get("effect"))
                    d.fuses[cur].push_back(Lower(*e));
    }
    each("effects", [&](const ini::Section& s) {
        const std::string* nick = s.Get("nickname");
        if (!nick)
            return;
        if (s.type == "effect")
        {
            if (const std::string* v = s.Get("vis_effect"))
                d.effects[Lower(*nick)] = Lower(*v);
            if (const std::string* v = s.Get("vis_beam"))
                d.beams[Lower(*nick)] = Lower(*v);
        }
        else if (s.type == "beamspear" || s.type == "beambolt")
        {
            uint32_t tone = 0;
            if (BeamTone(s, tone))
                d.beamTone[Lower(*nick)] = tone;
        }
        else if (s.type == "viseffect")
        {
            Data::Vis v;
            v.file = Low(s.Get("alchemy"));
            if (const std::string* c = s.Get("effect_crc"))
                v.crc = static_cast<uint32_t>(strtoll(c->c_str(), nullptr, 10));
            for (const std::string& t : s.All("textures"))
                v.libs.push_back(Lower(t));
            d.vis[Lower(*nick)] = std::move(v);
        }
    });
    std::vector<uint8_t> b;
    if (files.Read("EXE\\alchemy.dll", b))
    {
        const long at = FindCrcTable(b, d.crc);
        d.haveCrc = at >= 0;
        char t[64];
        snprintf(t, sizeof t, "EXE\\alchemy.dll at 0x%lX", at);
        d.crcFrom = d.haveCrc ? t : "EXE\\alchemy.dll holds no CRC table";
    }
    else
        d.crcFrom = "EXE\\alchemy.dll missing";
    float v = 0;
    if (in.maxFxThrottle > 0 && in.maxFxThrottle < 1)
        d.maxFxThrottle = in.maxFxThrottle, d.maxFxFrom = in.maxFxFrom.empty() ? "the caller's" : in.maxFxFrom;
    else if (files.Read("EXE\\common.dll", b) && ReadExportFloat(b, kMaxFxExport, v) && v > 0 && v < 1)
        d.maxFxThrottle = v, d.maxFxFrom = "EXE\\common.dll's export";
    else
        d.maxFxThrottle = 0.9f, d.maxFxFrom = "default: Freelancer-Decomp src\\Common\\common_constants.cpp:214 (Common.dll not read)";
    d.why = Why::None;
    return true;
}

// ---------------------------------------------------------------- effects
static float MaxOf(const alefx::Anim& a)
{
    float m = 0;
    bool any = false;
    if (!a.items.empty())
    {
        const alefx::Anim::Item& it = a.items[0];
        if (it.keys.empty())
            m = it.def, any = true;
        for (const alefx::Key& k : it.keys)
            m = any ? std::max(m, k.v[0]) : k.v[0], any = true;
    }
    return any ? m : 0;
}

// The .ale file, parsed once per Cache.
static const Cache::AleFile& AleOf(const Data& d, const Files& files, const std::string& file, Cache& cache)
{
    Cache::AleFile& a = cache.ales[file];
    if (a.read)
        return a;
    a.read = true;
    std::vector<uint8_t> b;
    if (!d.haveCrc)
        return a.why = Why::NoCrcTable, a;
    if (!files.Read("DATA\\" + file, b))
        return a.why = Why::NoAleFile, a;
    const std::vector<utf::Leaf> leaves = utf::LeavesOf(b);
    const utf::Leaf* nodeLib = nullptr;
    const utf::Leaf* fxLib = nullptr;
    for (const utf::Leaf& l : leaves)
    {
        const std::string p = Lower(l.path);
        auto ends = [&](const char* s) { const size_t k = strlen(s); return p.size() >= k && p.compare(p.size() - k, k, s) == 0; };
        if (ends("alchemynodelibrary"))
            nodeLib = &l;
        else if (ends("aleffectlib"))
            fxLib = &l;
    }
    if (!nodeLib || !fxLib)
        return a.why = Why::NoAleFile, a;
    if (!alefx::Parse(nodeLib->data, fxLib->data, d.crc, a.ale))
        return a.why = Why::AleUnreadable, a;
    a.ok = true;
    return a;
}

// The chain [Effect] -> [VisEffect] -> its .ale -> the effect in it. Null with `why` / `detail` set when a link is missing.
static const alefx::Effect* Chain(const Data& d, const Files& files, const std::string& effect, Cache& cache, Effect& out,
                                  const alefx::Ale** ale)
{
    out = Effect();
    out.nick = effect;
    auto fail = [&](Why w, const std::string& what) -> const alefx::Effect* { return out.why = w, out.detail = what, nullptr; };
    if (effect.empty())
        return fail(Why::NoEffectNamed, "");
    const auto fe = d.effects.find(effect);
    if (fe == d.effects.end())
        return fail(Why::NoEffectEntry, effect);
    out.vis = fe->second;
    const auto fv = d.vis.find(fe->second);
    if (fv == d.vis.end() || fv->second.file.empty())
        return fail(Why::NoVisEffect, fe->second);
    out.file = fv->second.file, out.libs = fv->second.libs;
    const Cache::AleFile& af = AleOf(d, files, fv->second.file, cache);
    if (!af.ok)
        return fail(af.why, af.why == Why::NoCrcTable ? d.crcFrom : fv->second.file);
    // by the [VisEffect]'s effect_crc, else by its name, else the file's only effect
    const alefx::Effect* fx = nullptr;
    for (const alefx::Effect& e : af.ale.effects)
        if (!fx && fv->second.crc && e.crc == fv->second.crc)
            fx = &e;
    for (const alefx::Effect& e : af.ale.effects)
        if (!fx && Lower(e.name) == fe->second)
            fx = &e;
    if (!fx && af.ale.effects.size() == 1)
        fx = &af.ale.effects[0];
    if (!fx)
        return fail(Why::NoEffectInAle, fv->second.file);
    *ale = &af.ale;
    return fx;
}

static const alefx::Node* NodeOf(const alefx::Ale& ale, uint32_t nameCrc)
{
    for (const alefx::Node& n : ale.nodes)
        if (n.nameCrc == nameCrc)
            return &n;
    return nullptr;
}

// The effect's appearances that name a texture (instances with flags 0, as core\game\hitlook.cpp Build), each with what
// its emitters feed it.
static Effect Read(const Data& d, const Files& files, const std::string& effect, Cache& cache)
{
    Effect out;
    const alefx::Ale* ale = nullptr;
    const alefx::Effect* fx = Chain(d, files, effect, cache, out, &ale);
    if (!fx)
        return out;
    for (const alefx::Effect::Inst& in : fx->inst)
    {
        const alefx::Node* n = in.flags ? nullptr : NodeOf(*ale, in.name);
        if (!n || n->tex.empty())
            continue;
        Layer l;
        l.name = n->name, l.tex = n->tex, l.additive = n->blend[1] == 2;
        l.color = n->color, l.alpha = n->alpha, l.size = n->size;
        int count = 0;
        for (const auto& pr : fx->pairs)
        {
            if (pr.second != in.id)
                continue;
            for (const alefx::Effect::Inst& src : fx->inst)
                if (src.id == pr.first)
                    if (const alefx::Node* em = NodeOf(*ale, src.name))
                    {
                        l.life = std::max(l.life, MaxOf(em->life));
                        l.rate = std::max(l.rate, MaxOf(em->freq));
                        count += em->initParticles;
                    }
        }
        if (l.life <= 0)
            l.life = std::min(n->nodeLife, 3.0f);
        l.count = std::max(1, count);
        out.layers.push_back(std::move(l));
    }
    if (out.layers.empty())
        out.why = Why::NoTexture, out.detail = effect;
    return out;
}

static void ColorAt(const Layer& l, float t, float c[3])
{
    if (l.color.Has())
        l.color.At(0, t, c);
    else
        c[0] = c[1] = c[2] = 1;
}
static float AlphaAt(const Layer& l, float t) { return l.alpha.Has() ? std::max(0.0f, l.alpha.At1(0, t)) : 1.0f; }
static float SizeAt(const Layer& l, float t) { return l.size.Has() ? l.size.At1(0, t) : 1.0f; }
static float SizeMax(const Layer& l)
{
    const float m = MaxOf(l.size);
    return m > 0 ? m : 1.0f;
}

// The colour a set of layers gives at `at` of a particle's life (particles x alpha x size squared, the light-adding layers
// first; none of those: all), its brightest channel at full, and the layer that gives the most. False: no light.
static bool MostLight(const std::vector<const Effect*>& fxs, float at, bool additiveFirst, const Layer** top, uint32_t* tone)
{
    for (int pass = additiveFirst ? 0 : 1; pass < 2; ++pass)
    {
        float sum[3] = {}, w = 0, best = 0;
        for (const Effect* e : fxs)
            for (const Layer& ly : e->layers)
            {
                if (pass == 0 && !ly.additive)
                    continue;
                float c[3];
                ColorAt(ly, at, c);
                const float sz = SizeAt(ly, at), light = static_cast<float>(std::max(1, ly.count)) * AlphaAt(ly, at) * sz * sz;
                for (int j = 0; j < 3; ++j)
                    sum[j] += light * c[j];
                w += light;
                if (light > best)
                    best = light, *top = &ly;
            }
        const float m = std::max(sum[0], std::max(sum[1], sum[2]));
        if (w > 0 && m > 0)
        {
            const float c[3] = {sum[0] / m, sum[1] / m, sum[2] / m};
            *tone = alefx::Pack(c);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- textures
static const Cache::Lib& LibOf(const Files& files, const std::string& lib, Cache& cache)
{
    const auto it = cache.libs.find(lib);
    if (it != cache.libs.end())
        return it->second;
    Cache::Lib& l = cache.libs[lib];
    std::vector<uint8_t> b;
    if (files.Read("DATA\\" + lib, b))
        for (utf::Leaf& lf : utf::LeavesOf(b))
            l.leaves.emplace_back(Lower(lf.path), std::move(lf.data));
    l.ok = !l.leaves.empty();
    return l;
}

// The texture `tex` from the libraries: "Texture library\<tex>\MIP0", or an animated one's "<tex>_0\MIP0" cut to a frame of
// its "<tex>\Frame rects" ({texture index, u0, v0, u1, v1}, V from the bottom; core\game\hitlook.cpp Texture). `at` > 0:
// the frame that far through the flipbook, or the nearest before it that lies in the decoded image (texture index 0);
// kFullestFrame: the one with the most light, the picture that stands for the whole (a bolt's first frame is a few sparks).
constexpr float kFullestFrame = -1.0f;
static int TileOf(const Files& files, const std::vector<std::string>& libs, const std::string& tex, float at, Cache& cache, Look& look,
                  Why& why, std::string& detail)
{
    const std::string low = Lower(tex);
    char atText[16] = "";
    if (at > 0)
        snprintf(atText, sizeof atText, "@%.2f", at);
    else if (at < 0)
        snprintf(atText, sizeof atText, "@fullest");
    // (a texture's pixels: an uncompressed TGA in MIP0, or a DDS in MIPS - a mod's DXT textures, HD Edition's own few)
    const std::string want = "\\texture library\\" + low + "\\mip0", frame0 = "\\texture library\\" + low + "_0\\mip0",
                      wantDds = "\\texture library\\" + low + "\\mips", frame0Dds = "\\texture library\\" + low + "_0\\mips",
                      rectsPath = "\\texture library\\" + low + "\\frame rects";
    auto ends = [](const std::string& p, const std::string& s) { return p.size() >= s.size() && p.compare(p.size() - s.size(), s.size(), s) == 0; };
    bool foundLeaf = false;
    for (const std::string& lib : libs)
    {
        const std::string key = low + "|" + lib + atText;
        for (size_t i = 0; i < look.tiles.size(); ++i)
            if (look.tiles[i].key == key)
                return static_cast<int>(i);
        const Cache::Lib& L = LibOf(files, lib, cache);
        const std::vector<uint8_t>* image = nullptr;
        const std::vector<uint8_t>* rects = nullptr;
        bool exact = false;
        for (const auto& lf : L.leaves)
            if (ends(lf.first, want) || ends(lf.first, wantDds))
                image = &lf.second, exact = true;
            else if (!exact && (ends(lf.first, frame0) || ends(lf.first, frame0Dds)))
                image = &lf.second;
            else if (ends(lf.first, rectsPath))
                rects = &lf.second;
        if (!image)
            continue;
        foundLeaf = true;
        Tile t;
        if (!utf::DecodeTga(*image, t.w, t.h, t.argb) && !utf::DecodeDds(*image, t.w, t.h, t.argb))
            continue;
        if (rects && rects->size() >= 20)
        {
            size_t pick = 0;
            const size_t n = rects->size() / 20;
            if (at > 0)
                for (size_t i = static_cast<size_t>(std::min(1.0f, at) * static_cast<float>(n - 1) + 0.5f); i > 0; --i)
                {
                    uint32_t index = 1;
                    memcpy(&index, rects->data() + i * 20, 4);
                    if (index == 0)
                    {
                        pick = i;
                        break;
                    }
                }
            int x0 = 0, y0 = 0, cw = 0, ch = 0;
            auto frame = [&](size_t i) { // (frame i's texels; false: no such rectangle)
                float r[4];
                memcpy(r, rects->data() + i * 20 + 4, 16);
                const float u0 = std::min(r[0], r[2]), u1 = std::max(r[0], r[2]), v0 = std::min(r[1], r[3]), v1 = std::max(r[1], r[3]);
                if (!(u0 >= 0 && v0 >= 0 && u1 <= 1.001f && v1 <= 1.001f && u1 > u0 && v1 > v0))
                    return false;
                x0 = static_cast<int>(u0 * t.w), y0 = static_cast<int>((1.0f - v1) * t.h);
                cw = std::max(1, static_cast<int>((u1 - u0) * t.w)), ch = std::max(1, static_cast<int>((v1 - v0) * t.h));
                return true;
            };
            double most = 0;
            for (size_t i = 0; i < n && at == kFullestFrame; ++i)
            {
                uint32_t index = 1;
                memcpy(&index, rects->data() + i * 20, 4);
                if (index || !frame(i))
                    continue;
                double lit = 0;
                for (int y = std::max(0, y0); y < std::min(t.h, y0 + ch); ++y)
                    for (int x = std::max(0, x0); x < std::min(t.w, x0 + cw); ++x)
                    {
                        const uint32_t p = t.argb[static_cast<size_t>(y) * t.w + x];
                        lit += static_cast<double>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF))) * static_cast<double>(p >> 24);
                    }
                if (lit > most)
                    most = lit, pick = i;
            }
            if (frame(pick))
            {
                std::vector<uint32_t> crop(static_cast<size_t>(cw) * ch);
                for (int y = 0; y < ch; ++y)
                    for (int x = 0; x < cw; ++x)
                        crop[static_cast<size_t>(y) * cw + x] =
                            t.argb[static_cast<size_t>(std::min(t.h - 1, std::max(0, y0 + y))) * t.w + std::min(t.w - 1, std::max(0, x0 + x))];
                t.argb = std::move(crop), t.w = cw, t.h = ch;
            }
        }
        double sum = 0, own[4] = {};
        for (const uint32_t p : t.argb)
        {
            const double l = static_cast<double>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF))) * static_cast<double>(p >> 24);
            sum += l, own[3] += l * l;
            for (int j = 0; j < 3; ++j)
                own[j] += l * l * static_cast<double>((p >> (8 * j)) & 0xFF);
        }
        if (own[3] > 0)
            t.rgb = static_cast<uint32_t>(own[2] / own[3] + 0.5) << 16 | static_cast<uint32_t>(own[1] / own[3] + 0.5) << 8 | static_cast<uint32_t>(own[0] / own[3] + 0.5);
        t.light = t.argb.empty() ? 0.0f : static_cast<float>(sum / (255.0 * 255.0 * static_cast<double>(t.argb.size())));
        t.key = key, t.tex = tex, t.lib = lib, t.at = at;
        t.trace = motiftrace::Make(t.argb.data(), t.w, t.h);
        look.tiles.push_back(std::move(t));
        return static_cast<int>(look.tiles.size() - 1);
    }
    why = Why::TextureUnreadable;
    detail = tex + (foundLeaf ? " (not an uncompressed TGA or a DDS)" : libs.empty() ? " (the [VisEffect] names no textures)" : " (in none of its libraries)");
    return -1;
}

int TileFrom(const Files& files, const std::string& lib, const std::string& tex, Cache& cache, Look& look, std::string& why)
{
    Why w = Why::None;
    std::string detail;
    const int t = TileOf(files, {lib}, tex, 0, cache, look, w, detail);
    if (t < 0)
        why = detail;
    return t;
}

// ---------------------------------------------------------------- the parts
static void ResolveBand(const Data& d, const Files& files, const std::vector<Data::Tier>& tiers, float at, bool additiveFirst, Cache& cache,
                        Look& look, Band& b)
{
    if (tiers.empty())
    {
        b.why = Why::NoEffectNamed;
        return;
    }
    for (const Data::Tier& t : tiers)
    {
        Band::Tier bt;
        bt.damage = t.damage, bt.fx = Read(d, files, t.effect, cache);
        b.tiers.push_back(std::move(bt));
    }
    for (size_t i = 0; i < b.tiers.size() && b.look < 0; ++i)
        if (b.tiers[i].fx.ok())
            b.look = static_cast<int>(i);
    if (b.look < 0)
    {
        b.why = b.tiers[0].fx.why, b.detail = b.tiers[0].fx.detail;
        return;
    }
    const Effect& fx = b.tiers[b.look].fx;
    float big = 0;
    for (size_t i = 0; i < fx.layers.size(); ++i)
        if (const float sm = SizeMax(fx.layers[i]); sm > big)
            big = sm, b.pattern = static_cast<int>(i);
    b.sizeMax = big > 0 ? big : 1.0f;
    const Layer* top = nullptr;
    if (!MostLight({&fx}, at, additiveFirst, &top, &b.tone))
    {
        b.why = Why::NothingAlight, b.detail = fx.nick;
        return;
    }
    Why tw = Why::None;
    std::string td;
    b.tile = TileOf(files, fx.libs, fx.layers[b.pattern].tex, kFullestFrame, cache, look, tw, td);
    if (b.tile < 0)
    {
        b.why = tw, b.detail = td;
        return;
    }
    b.ok = true, b.why = Why::None;
}

static void ResolveMeter(const Data& d, const Files& files, const std::string& effect, const float* sp, int n, const alefx::Rules& rules,
                         Cache& cache, Look& look, Meter& m)
{
    m.effect = effect;
    m.sparamA = sp[0], m.sparamB = n > 1 ? sp[1] : 0;
    Effect e;
    const alefx::Ale* ale = nullptr;
    const alefx::Effect* fx = Chain(d, files, effect, cache, e, &ale);
    m.file = e.file;
    if (!fx)
    {
        m.why = e.why, m.detail = e.detail;
        return;
    }
    m.a = alefx::Derive(*ale, *fx, sp[0], rules);
    if (n > 1)
        m.b = alefx::Derive(*ale, *fx, sp[1], rules);
    if (!m.a.ok && !(n > 1 && m.b.ok))
    {
        m.why = Why::NothingAlight, m.detail = fx->name;
        return;
    }
    // the pattern: the appearance that gives the most light at the first state, else the one with the largest particles
    const Effect layers = Read(d, files, effect, cache);
    if (!layers.ok())
    {
        m.why = layers.why, m.detail = layers.detail;
        return;
    }
    int li = -1;
    const std::string& want = m.a.ok ? m.a.top : m.b.top;
    for (size_t i = 0; i < layers.layers.size(); ++i)
        if (Lower(layers.layers[i].name) == Lower(want))
            li = static_cast<int>(i);
    float big = 0;
    for (size_t i = 0; li < 0 && i < layers.layers.size(); ++i)
        if (const float sm = SizeMax(layers.layers[i]); sm > big)
            big = sm, li = static_cast<int>(i);
    if (li < 0)
        li = 0;
    m.layer = layers.layers[li].name;
    Why tw = Why::None;
    std::string td;
    m.tile = TileOf(files, layers.libs, layers.layers[li].tex, 0, cache, look, tw, td);
    if (m.tile < 0)
    {
        m.why = tw, m.detail = td;
        return;
    }
    m.ok = true, m.why = Why::None;
    // the second state's own top appearance, when another one (its picture; none read: the first's stands)
    if (n > 1 && m.a.ok && m.b.ok && Lower(m.b.top) != Lower(m.a.top))
        for (const Layer& l : layers.layers)
            if (Lower(l.name) == Lower(m.b.top))
            {
                Why bw = Why::None;
                std::string bd;
                if (const int t = TileOf(files, layers.libs, l.tex, 0, cache, look, bw, bd); t >= 0)
                    m.layerB = l.name, m.tileB = t;
                break;
            }
}

// A gun's or a launcher's look: the first of its projectile in flight, its muzzle flash, its impact that reads with a
// picture that gives light; a projectile drawn as a beam alone gives its colour from the beam's lines.
template <class T>
static void ResolveShots(const Data& d, const Files& files, const Data::Item& it, Cache& cache, Look& look, T& g, int* tile)
{
    const auto am = d.ammo.find(it.effect);
    const std::string bolt = am != d.ammo.end() ? am->second.bolt : std::string(), impact = am != d.ammo.end() ? am->second.impact : std::string();
    const std::pair<const char*, std::string> tries[3] = {{"bolt", bolt}, {"flash", it.flash}, {"impact", impact}};
    Why first = Why::None;
    std::string firstDetail;
    for (const auto& tr : tries)
    {
        if (tr.second.empty())
            continue;
        const Effect fx = Read(d, files, tr.second, cache);
        if (!fx.ok())
        {
            if (first == Why::None)
                first = fx.why, firstDetail = std::string(tr.first) + " " + fx.detail;
            continue;
        }
        int best = -1, bestTile = -1;
        float big = 0;
        Why tw = Why::None;
        std::string td;
        for (size_t i = 0; i < fx.layers.size(); ++i)
        {
            const float sm = SizeMax(fx.layers[i]);
            if (sm <= big)
                continue;
            const int t = TileOf(files, fx.libs, fx.layers[i].tex, 0, cache, look, tw, td);
            if (t >= 0 && look.tiles[t].light > 0.004f)
                big = sm, best = static_cast<int>(i), bestTile = t;
        }
        if (best < 0)
        {
            if (first == Why::None)
                first = tw == Why::None ? Why::NoTexture : tw, firstDetail = std::string(tr.first) + " " + (td.empty() ? fx.nick : td);
            continue;
        }
        const Layer* top = nullptr;
        if (!MostLight({&fx}, 0.5f, true, &top, &g.tone))
            continue;
        g.from = tr.first, g.effect = tr.second, g.ok = true, g.why = Why::None;
        if (tile)
            *tile = bestTile;
        break;
    }
    if (!g.ok && bolt.empty() && it.flash.empty() && impact.empty())
        first = Why::NoEffectNamed, firstDetail = it.effect.empty() ? it.nick : it.effect;
    if (am != d.ammo.end() && g.from != "bolt")
        if (const auto beam = d.beams.find(bolt); beam != d.beams.end())
            if (const auto tone = d.beamTone.find(beam->second); tone != d.beamTone.end())
            {
                g.tone = tone->second, g.from = g.from.empty() ? "beam" : g.from + "+beam", g.ok = true, g.why = Why::None;
                if (g.effect.empty())
                    g.effect = beam->second;
            }
    if (!g.ok)
        g.why = first == Why::None ? Why::NoEffectNamed : first, g.detail = firstDetail;
}

static std::string Hex(uint32_t v)
{
    char b[16];
    snprintf(b, sizeof b, "%08X", v);
    return b;
}

// an archetype as the bands read it: a shield generator, or a ship's hull or a station's; null: none of the data's
static const Data::Item* GeneratorOf(const Data& d, uint32_t arch)
{
    const auto it = d.items.find(arch);
    return it != d.items.end() && it->second.kind == "shieldgenerator" ? &it->second : nullptr;
}
static const Data::Ship* HullOf(const Data& d, uint32_t arch)
{
    if (const auto it = d.ships.find(arch); it != d.ships.end())
        return &it->second;
    const auto it = d.solars.find(arch);
    return it != d.solars.end() ? &it->second : nullptr;
}

std::string BandEffects(const Data& d, bool hull, uint32_t arch, std::string& item)
{
    const Data::Item* s = hull ? nullptr : GeneratorOf(d, arch);
    const Data::Ship* h = hull ? HullOf(d, arch) : nullptr;
    if (!s && !h)
        return "";
    item = s ? s->nick : h->nick;
    std::string all;
    for (const Data::Tier& t : s ? s->tiers : h->tiers)
        all += std::to_string(t.damage) + " " + Lower(t.effect) + ";";
    return all;
}

Look ResolveBands(const Data& d, const Files& files, const Key& key, Cache& cache)
{
    Look look;
    look.key = key;
    look.shield.fallback = kPlainShield, look.hull.fallback = kPlainHull;
    if (d.why != Why::None)
        return look.shield.why = look.hull.why = Why::NoData, look;
    // (the tone over all layers 0.6 through a particle's life)
    if (const Data::Item* s = GeneratorOf(d, key.shield))
    {
        look.shield.item = s->nick, look.shield.capacity = s->capacity;
        ResolveBand(d, files, s->tiers, 0.6f, false, cache, look, look.shield);
    }
    else if (key.shield)
        look.shield.why = Why::NotInData, look.shield.detail = Hex(key.shield);
    if (const Data::Ship* h = HullOf(d, key.ship))
    {
        look.hull.item = h->nick, look.hull.capacity = h->hitPts;
        ResolveBand(d, files, h->tiers, 0.6f, true, cache, look, look.hull);
    }
    else if (key.ship)
        look.hull.why = Why::NotInData, look.hull.detail = Hex(key.ship);
    return look;
}

Look Resolve(const Data& d, const Files& files, const Key& key, const alefx::Rules& rules, Cache& cache)
{
    Look look = ResolveBands(d, files, key, cache);
    look.maxFxThrottle = d.maxFxThrottle, look.maxFxFrom = d.maxFxFrom;
    look.engine.fallback = look.thruster.fallback = look.flame.fallback = kPlainMeter;
    if (d.why != Why::None)
    {
        look.engine.why = look.thruster.why = look.flame.why = look.stagesWhy = Why::NoData;
        for (const uint32_t w : key.weapons)
        {
            Gun g;
            g.arch = w, g.why = Why::NoData, g.fallback = kPlainGun;
            look.guns.push_back(g);
        }
        return look;
    }
    auto item = [&](uint32_t arch, const char* kind) -> const Data::Item* {
        const auto it = d.items.find(arch);
        return it != d.items.end() && it->second.kind == kind ? &it->second : nullptr;
    };
    const auto hex = Hex;
    // the ship's damage stages
    if (key.ship)
    {
        const auto si = d.ships.find(key.ship);
        if (si == d.ships.end())
            look.stagesWhy = Why::NotInData;
        else
        {
            const Data::Ship& ship = si->second;
            for (const Data::Ship::Fuse& f : ship.fuses)
            {
                const auto fe = d.fuses.find(f.name);
                if (fe == d.fuses.end())
                    continue; // a death fuse, or one no fuse file names
                Stage st;
                st.fuse = f.name, st.hitPts = f.hitPts, st.share = ship.hitPts > 0 ? f.hitPts / ship.hitPts : 0, st.effects = fe->second;
                std::vector<Effect> fxs;
                for (const std::string& e : fe->second)
                    fxs.push_back(Read(d, files, e, cache));
                std::vector<const Effect*> okFx;
                for (const Effect& e : fxs)
                    if (e.ok())
                        okFx.push_back(&e);
                const Layer* top = nullptr;
                if (okFx.empty())
                    st.why = fxs.empty() ? Why::NoEffectNamed : fxs[0].why, st.detail = fxs.empty() ? f.name : fxs[0].detail;
                else if (!MostLight(okFx, 0.5f, true, &top, &st.tone))
                    st.why = Why::NothingAlight, st.detail = f.name;
                else
                {
                    st.layer = top->name, st.tex = top->tex;
                    const Effect* owner = okFx[0];
                    for (const Effect* e : okFx)
                        for (const Layer& l : e->layers)
                            if (&l == top)
                                owner = e;
                    Why tw = Why::None;
                    std::string td;
                    st.tileFirst = TileOf(files, owner->libs, top->tex, 0, cache, look, tw, td);
                    st.tileAt = st.tileFirst >= 0 ? TileOf(files, owner->libs, top->tex, kFireAt, cache, look, tw, td) : -1;
                    if (st.tileFirst < 0 || st.tileAt < 0)
                        st.why = tw, st.detail = td;
                    else
                    {
                        st.lightFirst = look.tiles[st.tileFirst].light, st.lightAt = look.tiles[st.tileAt].light;
                        st.ok = true;
                    }
                }
                look.stages.push_back(std::move(st));
            }
            std::stable_sort(look.stages.begin(), look.stages.end(), [](const Stage& a, const Stage& b) { return a.hitPts > b.hitPts; });
            bool any = false;
            for (const Stage& st : look.stages)
                any |= st.ok;
            look.stagesWhy = any ? Why::None : Why::NoStages;
        }
    }
    // the engine: its cruise effect at the charge (the middle of the state's share above MAX_ENGINE_FX_THROTTLE) and in cruise
    // - trail_effect_player, else the flame the player then sees alone (reticle_look.h Meter); its flame at full throttle
    // (sparam MAX_ENGINE_FX_THROTTLE: the engine's effects at throttle x that, the charge and cruise above it - Librelancer's
    // ShipPhysicsComponent.cs 258-288, a rebuild: not read in the exe)
    if (key.engine)
    {
        if (const Data::Item* e = item(key.engine, "engine"))
        {
            look.engine.item = look.flame.item = e->nick;
            const float sp[2] = {d.maxFxThrottle + (1 - d.maxFxThrottle) * 0.5f, 1.0f};
            const bool trail = !e->effect.empty();
            look.engine.source = trail ? "trail_effect_player" : e->flame.empty() ? "" : "flame_effect";
            if (trail || !e->flame.empty())
                ResolveMeter(d, files, trail ? e->effect : e->flame, sp, 2, rules, cache, look, look.engine);
            else
                look.engine.why = Why::NoEffectNamed;
            look.flame.source = "flame_effect";
            const float full[1] = {d.maxFxThrottle};
            if (!e->flame.empty())
                ResolveMeter(d, files, e->flame, full, 1, rules, cache, look, look.flame);
            else
                look.flame.why = Why::NoEffectNamed;
        }
        else
            look.engine.why = look.flame.why = Why::NotInData, look.engine.detail = look.flame.detail = hex(key.engine);
    }
    // the thruster: its flame while it burns (state 1)
    if (key.thruster)
    {
        if (const Data::Item* t = item(key.thruster, "thruster"))
        {
            look.thruster.item = t->nick;
            const float sp[1] = {1.0f};
            ResolveMeter(d, files, t->effect, sp, 1, rules, cache, look, look.thruster);
        }
        else
            look.thruster.why = Why::NotInData, look.thruster.detail = hex(key.thruster);
    }
    // the weapons: a gun that draws weapon energy goes on the band, every other launcher gives a launch flash
    for (const uint32_t w : key.weapons)
    {
        const auto it = d.items.find(w);
        const Data::Item* x = it != d.items.end() ? &it->second : nullptr;
        const bool launcher = x && (x->kind == "minedropper" || x->kind == "countermeasuredropper" ||
                                    (x->kind == "gun" && (x->refire > 0.001f ? x->power / x->refire : x->power) <= 0.0001f));
        if (x && launcher)
        {
            Launcher l;
            l.arch = w, l.item = x->nick, l.kind = x->kind, l.fallback = kPlainLauncher;
            ResolveShots(d, files, *x, cache, look, l, nullptr);
            look.launchers.push_back(std::move(l));
            continue;
        }
        Gun g;
        g.arch = w, g.fallback = kPlainGun;
        if (!x || x->kind != "gun")
        {
            g.why = Why::NotInData, g.detail = x ? x->nick + " is a [" + x->kind + "]" : hex(w);
            look.guns.push_back(std::move(g));
            continue;
        }
        g.item = x->nick, g.draw = x->refire > 0.001f ? x->power / x->refire : x->power;
        ResolveShots(d, files, *x, cache, look, g, &g.tile);
        look.guns.push_back(std::move(g));
    }
    return look;
}

// ---------------------------------------------------------------- text
static std::string Hex6(uint32_t v)
{
    char b[8];
    snprintf(b, sizeof b, "%06X", v & 0xFFFFFF);
    return b;
}
static std::string F(float v, const char* fmt = "%.3g")
{
    char b[32];
    snprintf(b, sizeof b, fmt, static_cast<double>(v));
    return b;
}
static std::string WhyText(Why w, const std::string& detail, const char* fallback)
{
    std::string s = WhyName(w);
    if (!detail.empty())
        s += " (" + detail + ")";
    if (fallback)
        s += " -> " + std::string(fallback);
    return s;
}
static std::string TileText(const Look& l, int i)
{
    if (i < 0 || i >= static_cast<int>(l.tiles.size()))
        return "-";
    const Tile& t = l.tiles[i];
    return t.tex + " " + std::to_string(t.w) + "x" + std::to_string(t.h) + " light " + F(t.light, "%.3f");
}
static std::string MeterFxText(const alefx::MeterFx& m)
{
    if (!m.ok)
        return "dark";
    std::string s = "ramp";
    for (int i = 0; i < alefx::kRamp; ++i)
        s += " " + Hex6(m.ramp[i]);
    s += " own";
    for (int i = 0; i < alefx::kRamp; ++i)
        s += " " + Hex6(m.raw[i]);
    s += " lifted " + F(m.lifted, "%.2f") + " lit " + std::to_string(m.lit) + (m.beam ? " beam" : "") + " stream '" + m.stream + "' rate " +
         F(m.rate) + " life " + F(m.lifeS) + " alive " + F(m.alive) + " pressure " + F(m.pressure) + " top '" + m.top + "' flow " +
         (m.flowIn ? "in " : "out ") + F(m.flowSpeed) + " every " + F(m.flowEvery) + " len " + F(m.flowLen) + " flicker " + F(m.flicker) +
         " at " + F(m.flickerHz) + " Hz";
    return s;
}
static std::string BandText(const char* name, const Look& l, const Band& b)
{
    std::string s = std::string(name) + "\t" + (b.item.empty() ? "-" : b.item) + "\t";
    if (!b.ok)
        s += "FALLBACK " + WhyText(b.why, b.detail, b.fallback);
    else
        s += "effect " + b.tiers[b.look].fx.nick + " colour " + Hex6(b.tone) + " pattern " + b.tiers[b.look].fx.layers[b.pattern].tex + " (" +
             F(b.sizeMax) + " m) tile " + TileText(l, b.tile);
    s += "\tcapacity " + F(b.capacity, "%.0f") + "\ttiers";
    for (const Band::Tier& t : b.tiers)
        s += " " + F(t.damage, "%.0f") + ":" + t.fx.nick + (t.fx.ok() ? "(" + std::to_string(t.fx.layers.size()) + " layers)" : "[" + WhyText(t.fx.why, t.fx.detail, nullptr) + "]");
    return s + "\n";
}
static std::string MeterText(const char* name, const char* a, const char* b2, const Look& l, const Meter& m)
{
    std::string s = std::string(name) + "\t" + (m.item.empty() ? "-" : m.item) + "\t";
    if (!m.ok)
        s += "FALLBACK " + WhyText(m.why, m.detail, m.fallback);
    else
        s += "effect " + m.effect + (m.source.empty() ? "" : " (" + m.source + ")") + " file " + m.file + " pattern " + m.layer + " tile " +
             TileText(l, m.tile) + (m.tileB >= 0 ? " " + std::string(b2 ? b2 : "b") + " pattern " + m.layerB + " tile " + TileText(l, m.tileB) : "");
    s += "\t" + std::string(a) + "@" + F(m.sparamA) + " " + MeterFxText(m.a);
    if (b2)
        s += "\t" + std::string(b2) + "@" + F(m.sparamB) + " " + MeterFxText(m.b);
    return s + "\n";
}

// (`from`: the provenance of the engine's fx throttle written too - the report's form; Print leaves it out)
static std::string TextOf(const Look& l, bool from)
{
    char k[200];
    snprintf(k, sizeof k, "key\tship %08X shield %08X engine %08X thruster %08X weapons %zu\n", l.key.ship, l.key.shield, l.key.engine,
             l.key.thruster, l.key.weapons.size());
    std::string s = k;
    s += "max_engine_fx_throttle\t" + F(l.maxFxThrottle) + (from ? "\t" + l.maxFxFrom : std::string()) + "\n";
    s += BandText("shield", l, l.shield);
    s += BandText("hull", l, l.hull);
    s += "stages\t" + std::string(WhyName(l.stagesWhy)) + (l.stagesWhy == Why::None ? "" : std::string(" -> ") + kNoFire) + "\n";
    for (const Stage& st : l.stages)
    {
        s += "stage\t" + st.fuse + "\tunder " + F(st.hitPts, "%.0f") + " hp (" + F(100 * st.share, "%.0f") + " %)\t";
        if (!st.ok)
            s += "FALLBACK " + WhyText(st.why, st.detail, kNoFire);
        else
            s += "layer " + st.layer + " colour " + Hex6(st.tone) + " first frame " + TileText(l, st.tileFirst) + "; at " + F(kFireAt) + " " +
                 TileText(l, st.tileAt);
        s += "\teffects";
        for (const std::string& e : st.effects)
            s += " " + e;
        s += "\n";
    }
    s += MeterText("engine", "charge", "cruise", l, l.engine);
    s += MeterText("flame", "full", nullptr, l, l.flame);
    s += MeterText("thruster", "burn", nullptr, l, l.thruster);
    for (const Gun& g : l.guns)
    {
        char a[16];
        snprintf(a, sizeof a, "%08X", g.arch);
        s += "gun\t" + (g.item.empty() ? std::string(a) : g.item) + "\tdraw " + F(g.draw) + "/s\t";
        s += g.ok ? "from " + g.from + " " + g.effect + " colour " + Hex6(g.tone) + " tile " + TileText(l, g.tile)
                  : "FALLBACK " + WhyText(g.why, g.detail, g.fallback);
        s += "\n";
    }
    for (const Launcher& x : l.launchers)
    {
        s += "launcher\t" + x.item + " [" + x.kind + "]\t";
        s += x.ok ? "from " + x.from + " " + x.effect + " colour " + Hex6(x.tone) : "FALLBACK " + WhyText(x.why, x.detail, x.fallback);
        s += "\n";
    }
    s += "tiles\t" + std::to_string(l.tiles.size());
    size_t px = 0;
    for (const Tile& t : l.tiles)
        px += t.argb.size();
    s += " (" + std::to_string(px) + " pixels)\n";
    return s;
}
std::string Text(const Look& l) { return TextOf(l, true); }

// The project's FNV-1a 64 (render::Fnv, core\game\fontraster.h: its basis one digit short of the standard one,
// tools\bench\FORMAT.md), here so the resolver links none of the drawing code.
static uint64_t Fnv(const void* p, size_t n, uint64_t h)
{
    const uint8_t* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; ++i)
        h = (h ^ b[i]) * 1099511628211ull;
    return h;
}
constexpr uint64_t kFnvBasis = 1469598103934665603ull;
static std::string Hex16(uint64_t h)
{
    char b[24];
    snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(h));
    return b;
}

std::string TilePrint(const Tile& t)
{
    const int32_t wh[2] = {t.w, t.h};
    uint64_t h = Fnv(wh, sizeof wh, kFnvBasis);
    return Hex16(Fnv(t.argb.data(), t.argb.size() * sizeof(uint32_t), h));
}

std::string Print(const Look& l)
{
    std::string s = TextOf(l, false);
    for (const Tile& t : l.tiles)
        s += "tile\t" + t.key + "\t" + TilePrint(t) + "\n";
    return Hex16(Fnv(s.data(), s.size(), kFnvBasis));
}
} // namespace reticlelook
