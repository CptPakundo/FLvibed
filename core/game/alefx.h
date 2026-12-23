// The game's effect files (Alchemy .ale) read as numbers, and an effect at a state turned into a meter's colours and
// motion (GitHub 86: the reticle's meters in the flown ship's own engine, thruster and shield effects).
// An .ale file (UTF) holds a library of nodes (emitters and appearances, each a list of properties) and the effects that
// instance them, an emitter feeding an appearance. A property may be animated over a particle's life and keyed by the
// effect's state parameter ("sparam"), which the game sets: for an engine's trail 0 .. MAX_ENGINE_FX_THROTTLE (0.9) is
// the throttle, the rest up to 1 the cruise charge, 1 cruise (Freelancer.exe 0x528020; Freelancer-Decomp
// client_equip_fx.cpp:3135); a thruster's flame gets 1 while it burns (client_equip_fx.cpp:2384). The format:
// tools\research\aledump.js (checked against the game's files), Librelancer src\LibreLancer\Utf\Ale; the name hashes:
// docs\game "Alchemy (.ale) name hashes". Where the files come from (a ship's entries to its .ale):
// docs\game\combat.md "Hit effects".
// Pure: the two libraries' bytes and alchemy.dll's CRC table in, numbers out - no file, no game, no device, no clock (a
// time is handed in), so any DATA folder's files can be fed by whoever reads them (tests\unit\alefx_test.cpp).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace alefx
{
// ---------------------------------------------------------------- an animated property
struct Key
{
    float t = 0, v[3] = {};
};
struct Anim
{
    struct Item
    {
        float sparam = 0, def = 0;
        std::vector<Key> keys; // none: `def` throughout
        void At(float t, float out[3]) const
        {
            if (keys.empty())
            {
                out[0] = out[1] = out[2] = def;
                return;
            }
            size_t i = 0;
            while (i + 1 < keys.size() && keys[i + 1].t <= t)
                ++i;
            const Key& a = keys[i];
            if (t <= a.t || i + 1 >= keys.size())
            {
                memcpy(out, a.v, sizeof a.v);
                return;
            }
            const Key& b = keys[i + 1];
            const float u = b.t > a.t ? (t - a.t) / (b.t - a.t) : 1.0f;
            for (int c = 0; c < 3; ++c)
                out[c] = a.v[c] + (b.v[c] - a.v[c]) * u;
        }
    };
    std::vector<Item> items; // by rising sparam
    bool Has() const { return !items.empty(); }
    // Linear between the keys (the ends held), then linear between the two sets round `sparam`; of two sets at one sparam
    // the later one holds from there on (Librelancer AlchemyCurveAnimation.GetValue; the game's emitters switch off so).
    void At(float sparam, float t, float out[3]) const
    {
        out[0] = out[1] = out[2] = 0;
        if (items.empty())
            return;
        size_t i = 0;
        while (i + 1 < items.size() && items[i + 1].sparam <= sparam)
            ++i;
        items[i].At(t, out);
        if (i + 1 >= items.size() || sparam <= items[i].sparam || items[i + 1].sparam <= items[i].sparam)
            return;
        float b[3];
        items[i + 1].At(t, b);
        const float u = (sparam - items[i].sparam) / (items[i + 1].sparam - items[i].sparam);
        for (int c = 0; c < 3; ++c)
            out[c] += (b[c] - out[c]) * u;
    }
    float At1(float sparam, float t) const
    {
        float o[3];
        At(sparam, t, o);
        return o[0];
    }
};

// ---------------------------------------------------------------- the file
struct Node
{
    uint32_t nameCrc = 0;
    std::string type, name, tex;
    Anim color, alpha, size;    // an appearance's, over a particle's life (0..1)
    Anim freq, life, pressure;  // an emitter's, over the effect's time
    uint32_t blend[2] = {0, 0}; // D3DBLEND source, destination (5, 2 = light added to the picture)
    int initParticles = 0;      // an emitter's Emitter_InitialParticles (the particles it starts with)
    float nodeLife = 0;         // the node's own Node_LifeSpan, seconds (0: none given)
};
struct Effect
{
    std::string name;
    uint32_t crc = 0;
    struct Inst
    {
        uint32_t flags = 0, name = 0;
        int parent = 0, id = 0;
    };
    std::vector<Inst> inst;
    std::vector<std::pair<int, int>> pairs; // an emitter's instance id, the appearance's it feeds
};
struct Ale
{
    std::vector<Node> nodes;
    std::vector<Effect> effects;
};

// The game's name hash over alchemy.dll's own CRC table (256 entries; docs\game "Alchemy (.ale) name hashes").
inline uint32_t Crc(const uint32_t* table, const char* s)
{
    uint32_t c = 0xFFFFFFFFu;
    for (; *s; ++s)
        c = table[(c ^ static_cast<uint8_t>(*s)) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

struct Reader
{
    const uint8_t* p = nullptr;
    size_t n = 0, at = 0;
    bool bad = false;
    template <class T> T Get()
    {
        T v{};
        if (bad || at + sizeof(T) > n)
            return bad = true, v;
        memcpy(&v, p + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    std::string Str() // (the count includes the NUL; the bytes are padded to an even count)
    {
        const uint16_t len = Get<uint16_t>();
        if (bad || at + len > n)
            return bad = true, std::string();
        std::string s(reinterpret_cast<const char*>(p + at), len);
        at += len + (len & 1);
        if (at > n)
            at = n;
        const size_t z = s.find('\0');
        return z == std::string::npos ? s : s.substr(0, z);
    }
};
inline void ReadKeyed(Reader& r, int values, Anim* out) // types 0x200 (one value a key), 0x201 (a colour a key)
{
    r.Get<uint8_t>();
    const int n = r.Get<uint8_t>();
    for (int i = 0; i < n && !r.bad; ++i)
    {
        Anim::Item it;
        it.sparam = r.Get<float>();
        r.Get<uint8_t>();
        const int m = r.Get<uint8_t>();
        for (int j = 0; j < m && !r.bad; ++j)
        {
            Key k;
            k.t = r.Get<float>();
            for (int c = 0; c < values; ++c)
                k.v[c] = r.Get<float>();
            if (values == 1)
                k.v[1] = k.v[2] = k.v[0];
            it.keys.push_back(k);
        }
        if (out)
            out->items.push_back(it);
    }
}
inline void ReadCurves(Reader& r, Anim* out) // type 0x202: a curve over time per sparam (the tangents are not used)
{
    r.Get<uint8_t>();
    const int n = r.Get<uint8_t>();
    for (int i = 0; i < n && !r.bad; ++i)
    {
        Anim::Item it;
        it.sparam = r.Get<float>(), it.def = r.Get<float>();
        r.Get<uint16_t>();
        const int m = r.Get<uint16_t>();
        for (int j = 0; j < m && !r.bad; ++j)
        {
            Key k;
            k.t = r.Get<float>(), k.v[0] = k.v[1] = k.v[2] = r.Get<float>();
            r.Get<float>(), r.Get<float>();
            it.keys.push_back(k);
        }
        if (out)
            out->items.push_back(it);
    }
}

// The file's two libraries (its AlchemyNodeLibrary and ALEffectLib leaves' data) read into `out`. False when either does
// not read to its end as the format says, or holds no effect: nothing of it is used then (fails closed).
inline bool Parse(const std::vector<uint8_t>& nodeLib, const std::vector<uint8_t>& fxLib, const uint32_t* table, Ale& out)
{
    out = Ale();
    const uint32_t idName = Crc(table, "Node_Name"), idColor = Crc(table, "BasicApp_Color"), idAlpha = Crc(table, "BasicApp_Alpha"),
                   idSize = Crc(table, "BasicApp_Size"), idTex = Crc(table, "BasicApp_TexName"), idBlend = Crc(table, "BasicApp_BlendInfo"),
                   idFreq = Crc(table, "Emitter_Frequency"), idLife = Crc(table, "Emitter_InitLifeSpan"),
                   idPressure = Crc(table, "Emitter_Pressure"), idInit = Crc(table, "Emitter_InitialParticles"),
                   idNodeLife = Crc(table, "Node_LifeSpan");
    Reader r;
    r.p = nodeLib.data(), r.n = nodeLib.size();
    r.Get<float>();
    const uint32_t count = r.Get<uint32_t>();
    if (r.bad || count > 4096)
        return false;
    for (uint32_t i = 0; i < count; ++i)
    {
        Node nd;
        nd.type = r.Str();
        for (;;)
        {
            const uint16_t tp = r.Get<uint16_t>();
            if (r.bad)
                return false;
            if (!tp)
                break;
            const uint32_t id = r.Get<uint32_t>();
            switch (tp & 0x7FFF)
            {
            case 0x001: break; // a flag: its value is the type's top bit
            case 0x002:
            {
                const int32_t v = r.Get<int32_t>();
                if (id == idInit)
                    nd.initParticles = v;
                break;
            }
            case 0x003:
            {
                const float v = r.Get<float>();
                if (id == idNodeLife)
                    nd.nodeLife = v;
                break;
            }
            case 0x103:
            {
                const std::string s = r.Str();
                if (id == idName)
                    nd.name = s;
                else if (id == idTex)
                    nd.tex = s;
                break;
            }
            case 0x104:
            {
                const uint32_t a = r.Get<uint32_t>(), b = r.Get<uint32_t>();
                if (id == idBlend)
                    nd.blend[0] = a, nd.blend[1] = b;
                break;
            }
            case 0x105: // a transform: nine curves when it has any
                if (r.Get<uint32_t>() >> 24)
                    for (int k = 0; k < 9; ++k)
                        ReadCurves(r, nullptr);
                break;
            case 0x200: ReadKeyed(r, 1, id == idAlpha ? &nd.alpha : id == idSize ? &nd.size : nullptr); break;
            case 0x201: ReadKeyed(r, 3, id == idColor ? &nd.color : nullptr); break;
            case 0x202: ReadCurves(r, id == idFreq ? &nd.freq : id == idLife ? &nd.life : id == idPressure ? &nd.pressure : nullptr); break;
            default: return false; // a type this reader does not know: the rest cannot be placed
            }
            if (r.bad)
                return false;
        }
        nd.nameCrc = Crc(table, nd.name.c_str());
        out.nodes.push_back(nd);
    }
    Reader e;
    e.p = fxLib.data(), e.n = fxLib.size();
    const float ver = e.Get<float>();
    const uint32_t ecount = e.Get<uint32_t>();
    if (e.bad || ecount > 1024)
        return false;
    for (uint32_t i = 0; i < ecount; ++i)
    {
        Effect fx;
        fx.name = e.Str();
        if (ver > 1.05f)
            for (int k = 0; k < 4; ++k)
                e.Get<float>();
        const uint32_t ni = e.Get<uint32_t>();
        if (e.bad || ni > 4096)
            return false;
        for (uint32_t k = 0; k < ni; ++k)
        {
            Effect::Inst in;
            in.flags = e.Get<uint32_t>(), in.name = e.Get<uint32_t>(), in.parent = e.Get<int32_t>(), in.id = e.Get<int32_t>();
            fx.inst.push_back(in);
        }
        const uint32_t np = e.Get<uint32_t>();
        if (e.bad || np > 4096)
            return false;
        for (uint32_t k = 0; k < np; ++k)
        {
            const int a = e.Get<int32_t>(), b = e.Get<int32_t>();
            fx.pairs.push_back({a, b});
        }
        if (e.bad)
            return false;
        fx.crc = Crc(table, fx.name.c_str());
        out.effects.push_back(fx);
    }
    return !out.effects.empty();
}

// ---------------------------------------------------------------- colour
inline float Lin(float c) { return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); }
// Relative luminance (WCAG 2.1's definition, sRGB).
inline float Luma(const float c[3]) { return 0.2126f * Lin(c[0]) + 0.7152f * Lin(c[1]) + 0.0722f * Lin(c[2]); }
inline void Lab(const float c[3], float lab[3])
{
    const float r = Lin(c[0]), g = Lin(c[1]), b = Lin(c[2]);
    float x = (0.4124f * r + 0.3576f * g + 0.1805f * b) / 0.95047f, y = 0.2126f * r + 0.7152f * g + 0.0722f * b,
          z = (0.0193f * r + 0.1192f * g + 0.9505f * b) / 1.08883f;
    auto f = [](float t) { return t > 0.008856f ? cbrtf(t) : 7.787f * t + 16.0f / 116.0f; };
    x = f(x), y = f(y), z = f(z);
    lab[0] = 116 * y - 16, lab[1] = 500 * (x - y), lab[2] = 200 * (y - z);
}
// The CIE76 colour difference (2.3 is a just noticeable one).
inline float DeltaE(const float a[3], const float b[3])
{
    float p[3], q[3];
    Lab(a, p), Lab(b, q);
    return sqrtf((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]));
}
inline void Unpack(uint32_t rgb, float c[3])
{
    c[0] = ((rgb >> 16) & 0xFF) / 255.0f, c[1] = ((rgb >> 8) & 0xFF) / 255.0f, c[2] = (rgb & 0xFF) / 255.0f;
}
inline uint32_t Pack(const float c[3])
{
    uint32_t o = 0;
    for (int i = 0; i < 3; ++i)
    {
        const float v = c[i] < 0 ? 0 : c[i] > 1 ? 1 : c[i];
        o = (o << 8) | static_cast<uint32_t>(v * 255 + 0.5f);
    }
    return o;
}

// The readability rules a meter's colour may be held to, whatever the effect's own colour is:
//  - bright: its strongest channel at full (the effect's particles are light added over each other, so its hue counts,
//    not its darkness), and a relative luminance of at least minLuma: 4.5 to 1 against a dark glass
//    ((0.19 + 0.05) / (0.003 + 0.05); WCAG 2.1 SC 1.4.11 asks 3 to 1 of a graphic against what lies beside it);
//  - told from the shield's and the hull's colours beside it: a CIE76 difference of at least minDelta from both (45: the
//    hull's red and the cruise wait's amber stand 58 apart, HUD 2's cyan and the shield's blue 50).
// A colour that fails is taken toward white in steps of 5 % until it holds (its hue stays, paler). Both limits at 0: only
// the strongest channel is brought to full, so a meter shows its effect's own colours (a dark hue then needs more light
// instead, holo::BandIn::bodyGain).
struct Rules
{
    uint32_t shield = 0x4E84FF, hull = 0xD63E3E;
    float minLuma = 0.19f, minDelta = 45.0f;
};
inline uint32_t Readable(const float in[3], const Rules& k, float* lifted = nullptr)
{
    float c[3] = {in[0] < 0 ? 0 : in[0], in[1] < 0 ? 0 : in[1], in[2] < 0 ? 0 : in[2]};
    const float m = c[0] > c[1] ? (c[0] > c[2] ? c[0] : c[2]) : (c[1] > c[2] ? c[1] : c[2]);
    if (m < 0.02f)
        c[0] = c[1] = c[2] = 1; // (no light at all: white)
    else
        for (float& v : c)
            v /= m;
    float sh[3], hu[3], o[3] = {c[0], c[1], c[2]}, t = 0;
    Unpack(k.shield, sh), Unpack(k.hull, hu);
    while (t < 1 && (Luma(o) < k.minLuma || DeltaE(o, sh) < k.minDelta || DeltaE(o, hu) < k.minDelta))
    {
        t += 0.05f;
        for (int i = 0; i < 3; ++i)
            o[i] = c[i] + (1 - c[i]) * t;
    }
    if (lifted)
        *lifted = t;
    return Pack(o);
}

// A rate as a whole number or a simple fraction (OW 556): the nearest of 0.5, 1, 1.5, 2, 3, 4 .. a second; no limit but what a screen
// shows as a beat (15: two pictures lit, two not at 60 a second).
inline float SimpleHz(float hz)
{
    const float near_ = hz < 2 ? roundf(hz * 2) / 2 : roundf(hz);
    return near_ < 0.5f ? 0.5f : near_ > 15 ? 15.0f : near_;
}

// ---------------------------------------------------------------- an effect as a meter
constexpr int kRamp = 5;
struct MeterFx
{
    bool ok = false;
    uint32_t ramp[kRamp] = {}; // the lit part's colours: its head (the effect's brightest fifth of light) .. its base (the darkest)
    uint32_t raw[kRamp] = {};  // the effect's own colours there, before the readability rules
    float lifted = 0;          // the most any of them was taken toward white (0 none)
    int lit = 0;               // emitter and appearance pairs alight at this state
    bool beam = false;         // one of them is a beam (FLBeamAppearance): a continuous streak
    // the stream's emitter (the lit one with the most particles alive x speed): particles a second, their lifespan, how
    // many are alive at once (rate x lifespan), their speed (negative: drawn in toward the nozzle)
    float rate = 0, lifeS = 0, alive = 0, pressure = 0;
    std::string stream; // its node's name
    std::string top;    // the lit appearance that gives the most light at this state: the meter's pattern
    // the meter's motion from those numbers
    bool flowIn = false;     // the energy runs to the meter's middle (the particles are drawn in): pressure < 0
    float flowSpeed = 0;     // meter lengths a second
    float flowEvery = 0.5f, flowLen = 0.16f;
    float flicker = 0;       // the light's unsteadiness, 0..1 of itself
    float flickerHz = 0;
};

// The effect at state `sparam` as a meter; `ok` false when nothing of it gives light there.
//  - A pair is lit when its emitter's rate is above nothing and its appearance adds light (destination blend ONE).
//  - Colours: all the light the lit pairs give (particles alive x a particle's alpha x size squared, over its life, each
//    part with its colour there), ordered from the brightest colour to the darkest - a flame's core to its fringe - and
//    cut into five equal shares, each share's mean colour: the meter shows the effect's colours in the proportion it
//    gives light in them. (Mixing every pair's colours by the particle's age turns a trail running blue to yellow and a
//    flame running yellow to blue white; the fastest stream's colours alone miss the glow the game shows round sparks.)
//  - The stream is the lit pair with the most particles alive x speed (of equals, the one giving the most light): the
//    meter's motion comes from it.
//  - Motion: the stream's direction is its pressure's sign; its speed 0.25 + 0.006 x |pressure| meter lengths a second
//    within 0.3 .. 1.6 (this file's scale: 10 m/s gathering sparks read slow, a 200 m/s cruise flame fast); the packets'
//    spacing and the light's unsteadiness are 1 / sqrt(particles alive) - the relative fluctuation of a count of
//    independent events - the spacing within 0.16 .. 0.5 of the meter, the unsteadiness at most 0.25; the rates (packets
//    passing a point, the unsteadiness's changes: 1 / lifespan, a particle's turnover) taken to SimpleHz.
inline MeterFx Derive(const Ale& ale, const Effect& fx, float sparam, const Rules& rules)
{
    MeterFx o;
    auto node = [&](int id) -> const Node* {
        for (const Effect::Inst& in : fx.inst)
            if (in.id == id)
                for (const Node& n : ale.nodes)
                    if (n.nameCrc == in.name)
                        return &n;
        return nullptr;
    };
    constexpr int kSteps = 16;
    struct Light
    {
        float c[3], light, luma;
    };
    std::vector<Light> lights;
    float bestStream = -1, bestLight = -1, total = 0, topLight = 0;
    for (const auto& pr : fx.pairs)
    {
        const Node* em = node(pr.first);
        const Node* ap = node(pr.second);
        if (!em || !ap || !em->freq.Has() || !ap->color.Has())
            continue;
        const float rate = em->freq.At1(sparam, 1e9f), life = em->life.Has() ? em->life.At1(sparam, 1e9f) : 0;
        if (!(rate > 0.01f) || !(life > 0.001f) || ap->blend[1] != 2)
            continue;
        const float alive = rate * life, pressure = em->pressure.Has() ? em->pressure.At1(sparam, 1e9f) : 0;
        // the light its particles give over their life, in sixteen parts: particles alive x alpha x size squared, each
        // part with its colour
        float w = 0;
        for (int i = 0; i < kSteps; ++i)
        {
            const float t = (i + 0.5f) / kSteps, a = ap->alpha.Has() ? ap->alpha.At1(sparam, t) : 1.0f, s = ap->size.Has() ? ap->size.At1(sparam, t) : 1.0f;
            Light l;
            l.light = alive * (a > 0 ? a : 0) * s * s / kSteps;
            if (!(l.light > 0))
                continue;
            ap->color.At(sparam, t, l.c);
            l.luma = Luma(l.c);
            lights.push_back(l);
            w += l.light;
        }
        if (!(w > 0))
            continue;
        ++o.lit;
        total += w;
        if (w > topLight)
            topLight = w, o.top = ap->name;
        o.beam |= ap->type == "FLBeamAppearance";
        const float stream = alive * fabsf(pressure);
        if (stream > bestStream || (stream == bestStream && w > bestLight))
        {
            bestStream = stream, bestLight = w;
            o.rate = rate, o.lifeS = life, o.alive = alive, o.pressure = pressure, o.stream = em->name;
        }
    }
    if (!(total > 0))
        return o;
    // brightest first, then cut into five equal shares of the light
    std::stable_sort(lights.begin(), lights.end(), [](const Light& a, const Light& b) { return a.luma > b.luma; });
    float sum[kRamp][3] = {}, got[kRamp] = {}, inShare = 0;
    const float share = total / kRamp;
    int at = 0;
    for (const Light& l : lights)
        for (float left = l.light; left > 0;)
        {
            const float room = share - inShare, take = at == kRamp - 1 || left <= room ? left : room;
            for (int j = 0; j < 3; ++j)
                sum[at][j] += take * l.c[j];
            got[at] += take, inShare += take, left -= take;
            if (take == room && at < kRamp - 1)
                ++at, inShare = 0;
        }
    for (int i = 0; i < kRamp; ++i)
    {
        float c[3], lift = 0;
        const int from = got[i] > share * 1e-4f || i == 0 ? i : i - 1; // (a share emptied by rounding takes its neighbour's)
        for (int j = 0; j < 3; ++j)
            c[j] = got[from] > 0 ? sum[from][j] / got[from] : 1.0f;
        if (from != i)
            for (int j = 0; j < 3; ++j)
                sum[i][j] = sum[from][j], got[i] = got[from];
        o.raw[i] = Pack(c);
        o.ramp[i] = Readable(c, rules, &lift);
        o.lifted = lift > o.lifted ? lift : o.lifted;
    }
    auto clamp = [](float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; };
    const float noise = o.alive > 0 ? 1 / sqrtf(o.alive) : 0;
    o.flowIn = o.pressure < 0;
    o.flowSpeed = fabsf(o.pressure) < 0.5f ? 0.0f : clamp(0.25f + 0.006f * fabsf(o.pressure), 0.3f, 1.6f);
    o.flowEvery = clamp(noise, 0.16f, 0.5f);
    // (the packets pass a point flowSpeed / flowEvery times a second - a cruise flame's 1.45 / 0.22 is 6.6: the
    // spacing is set so that rate is a simple one, SimpleHz; the speed is kept)
    if (o.flowSpeed > 0)
        o.flowEvery = o.flowSpeed / SimpleHz(o.flowSpeed / o.flowEvery);
    o.flowLen = 0.45f * o.flowEvery;
    o.flicker = clamp(noise, 0.0f, 0.25f);
    o.flickerHz = o.lifeS > 0 ? SimpleHz(1 / o.lifeS) : 0;
    o.ok = true;
    return o;
}

// The unsteady light at `time`: smooth noise between -1 and 1, a new value `hz` times a second.
inline float Flicker(double time, float hz, int seed)
{
    if (!(hz > 0))
        return 0;
    const double x = time * hz;
    const double f = floor(x);
    auto h = [seed](double i) {
        uint32_t v = static_cast<uint32_t>(static_cast<long long>(i)) * 0x9E3779B1u ^ static_cast<uint32_t>(seed) * 0x85EBCA77u;
        v ^= v >> 15, v *= 0x2C1B3C6Du, v ^= v >> 12, v *= 0x297A2D39u, v ^= v >> 15;
        return static_cast<float>(v & 0xFFFF) / 32767.5f - 1.0f;
    };
    const float u = static_cast<float>(x - f), s = u * u * (3 - 2 * u);
    return h(f) + (h(f + 1) - h(f)) * s;
}
} // namespace alefx
