// core\game\alefx.h (pure): the effect files' reader and an effect as a meter. The readability rules; an effect at a
// state (which pairs are lit, the colours in the proportion of their light, the stream's motion, the rates taken to
// simple ones); the animated properties between states; the unsteady light; and the reader over two small libraries
// built here in the file format (no game file in the repository), every truncation and an unknown property type
// failing closed. The reader over the game's own files is checked by tools\research\aledump.js.
#include "../../core/game/alefx.h"

#include "test.h"

#include <algorithm>

namespace
{
// The library bytes in the .ale format: little-endian numbers, a string as its count (with the NUL) and its bytes
// padded to an even count.
struct Bytes
{
    std::vector<uint8_t> b;
    template <class T> void Put(T v)
    {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(&v);
        b.insert(b.end(), p, p + sizeof v);
    }
    void Str(const char* s)
    {
        const uint16_t n = static_cast<uint16_t>(strlen(s) + 1);
        Put(n);
        b.insert(b.end(), s, s + n);
        if (n & 1)
            b.push_back(0);
    }
};
} // namespace

void Test_alefx()
{
    using namespace alefx;
    // ---- the readability rules
    {
        Rules k;
        float sh[3], hu[3], c[3], lift = 0;
        Unpack(k.shield, sh), Unpack(k.hull, hu);
        const float yellow[3] = {0.875f, 0.839f, 0.125f}, blue[3] = {0.251f, 0.251f, 0.749f}, orange[3] = {0.875f, 0.502f, 0.125f},
                    dark[3] = {0, 0, 0};
        Unpack(Readable(yellow, k, &lift), c);
        CHECK(lift == 0 && c[0] == 1 && Luma(c) >= k.minLuma && DeltaE(c, sh) >= k.minDelta && DeltaE(c, hu) >= k.minDelta);
        Unpack(Readable(orange, k, &lift), c);
        CHECK(lift == 0 && DeltaE(c, hu) >= k.minDelta);
        // the engines' blue stands 24 from the shield's: it is taken toward white until it is told from it, its hue kept
        Unpack(Readable(blue, k, &lift), c);
        CHECK(lift > 0 && lift < 1 && c[2] > c[0] && Luma(c) >= k.minLuma && DeltaE(c, sh) >= k.minDelta);
        CHECK(Readable(dark, k) == 0xFFFFFF);
        CHECK(DeltaE(sh, sh) == 0 && fabsf(Luma(sh) - 0.253f) < 0.01f);
    }
    // ---- an effect at a state: a charge that is alight only between 0.91 and 1 of the state, drawn in
    {
        Ale ale;
        Node em, ap, smoke;
        em.name = "em", em.nameCrc = 1, em.type = "FxConeEmitter";
        auto item = [](float s, float v) {
            Anim::Item it;
            it.sparam = s, it.def = v;
            return it;
        };
        em.freq.items = {item(0, 0), item(0.9f, 0), item(0.91f, 80), item(0.986f, 80), item(1, 0)};
        em.life.items = {item(0, 0.3f)};
        em.pressure.items = {item(0, -10)};
        ap.name = "ap", ap.nameCrc = 2, ap.type = "FxBasicAppearance", ap.blend[0] = 5, ap.blend[1] = 2;
        Anim::Item col;
        Key k0, k1;
        k0.t = 0, k0.v[0] = 0.875f, k0.v[1] = 0.839f, k0.v[2] = 0.125f;
        k1.t = 1, k1.v[0] = 0.106f, k1.v[1] = 0.106f, k1.v[2] = 0.729f;
        col.keys = {k0, k1};
        ap.color.items = {col};
        smoke = ap, smoke.name = "smoke", smoke.nameCrc = 3, smoke.blend[1] = 6; // (not light: it gives no colour)
        ale.nodes = {em, ap, smoke};
        Effect fx;
        fx.inst = {{0, 1, 0, 10}, {0, 2, 0, 11}, {0, 3, 0, 12}};
        fx.pairs = {{10, 11}, {10, 12}};
        const MeterFx off = Derive(ale, fx, 0.5f, Rules()), on = Derive(ale, fx, 0.95f, Rules()), full = Derive(ale, fx, 1.0f, Rules());
        CHECK(!off.ok && !full.ok && on.ok && on.lit == 1 && !on.beam);
        // an even light over the life, its colour darkening: the five shares' means stand at 0.1, 0.3 .. 0.9 of it
        auto near3 = [&](uint32_t rgb, float t) {
            float c[3];
            Unpack(rgb, c);
            bool ok = true;
            for (int j = 0; j < 3; ++j)
                ok &= fabsf(c[j] - (k0.v[j] + (k1.v[j] - k0.v[j]) * t)) < 0.012f;
            return ok;
        };
        CHECK(near3(on.raw[0], 0.1f) && near3(on.raw[2], 0.5f) && near3(on.raw[4], 0.9f));
        float head[3];
        Unpack(on.ramp[0], head);
        CHECK(head[0] == 1 && head[1] > head[2] && on.lifted > 0);      // the head at full value; the blue end lifted
        // a light that fades evenly to nothing: the shares stand early (their ends at 1 - sqrt(1 - share)), the last one's
        // mean at 0.70 of the life, not 0.9
        Ale fade = ale;
        Anim::Item al;
        Key a0, a1;
        a0.t = 0, a0.v[0] = 1, a1.t = 1, a1.v[0] = 0;
        al.keys = {a0, a1};
        fade.nodes[1].alpha.items = {al};
        const MeterFx fd = Derive(fade, fx, 0.95f, Rules());
        CHECK(fd.ok && near3(fd.raw[0], 0.052f) && near3(fd.raw[2], 0.294f) && near3(fd.raw[4], 0.702f));
        // two lit pairs of equal light, the second a still, plain blue: the motion is the first's (particles alive x
        // speed), the colours both pairs' light from the brightest to the darkest - the first's on the first half
        Ale two = ale;
        Node em2 = em, ap2 = ap;
        em2.name = "em2", em2.nameCrc = 4, em2.pressure.items = {item(0, 0)};
        ap2.name = "ap2", ap2.nameCrc = 5, ap2.color.items[0].keys = {k1, k1};
        ap2.color.items[0].keys[0].t = 0, ap2.color.items[0].keys[1].t = 1;
        two.nodes.push_back(em2), two.nodes.push_back(ap2);
        Effect fx2 = fx;
        fx2.inst.push_back({0, 4, 0, 13}), fx2.inst.push_back({0, 5, 0, 14});
        fx2.pairs.push_back({13, 14});
        const MeterFx tw = Derive(two, fx2, 0.95f, Rules());
        CHECK(tw.ok && tw.lit == 2 && tw.stream == "em" && near3(tw.raw[0], 0.2f) && near3(tw.raw[1], 0.6f));
        CHECK(near3(tw.raw[3], 1.0f) && near3(tw.raw[4], 1.0f));
        CHECK(fabsf(on.alive - 24) < 0.01f && on.flowIn && fabsf(on.flowSpeed - 0.31f) < 0.001f);
        // (a rate is a whole number or a simple fraction: a life of 0.3 s, 3 a second)
        CHECK(fabsf(on.flicker - 1 / sqrtf(24.0f)) < 0.001f && on.flickerHz == 3.0f);
        CHECK(SimpleHz(1.3f) == 1.5f && SimpleHz(0.1f) == 0.5f && SimpleHz(6.6f) == 7.0f && SimpleHz(2.4f) == 2.0f && SimpleHz(40) == 15.0f);
        // between two states the values are mixed; of two sets at one state the later holds
        CHECK(fabsf(em.freq.At1(0.905f, 1e9f) - 40) < 0.5f && em.freq.At1(1.0f, 1e9f) == 0);
        // the light's unsteadiness stays within its bounds and moves
        float lo = 1, hi = -1;
        for (int i = 0; i < 400; ++i)
        {
            const float f = Flicker(i * 0.013, 3.0f, 7);
            lo = std::min(lo, f), hi = std::max(hi, f);
        }
        CHECK(lo >= -1.0001f && hi <= 1.0001f && hi - lo > 0.5f && Flicker(1.0, 0, 7) == 0);
    }
    // ---- the reader: two libraries written here in the file's format, read back, then cut short or changed
    {
        // any 256-entry table serves the format (the game's is alchemy.dll's own); the standard CRC-32 table here
        uint32_t table[256];
        for (uint32_t i = 0; i < 256; ++i)
        {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        CHECK(Crc(table, "123456789") == 0xCBF43926u); // (the standard check value of that table)
        Bytes nodes;
        nodes.Put(1.1f), nodes.Put(uint32_t(2));
        // an emitter: its name, a flag, an int, a float, a transform without curves, its frequency and lifespan as curves
        nodes.Str("FxConeEmitter");
        nodes.Put(uint16_t(0x103)), nodes.Put(Crc(table, "Node_Name")), nodes.Str("em");
        nodes.Put(uint16_t(0x8001)), nodes.Put(Crc(table, "SomeFlag"));
        nodes.Put(uint16_t(0x002)), nodes.Put(Crc(table, "SomeInt")), nodes.Put(int32_t(7));
        nodes.Put(uint16_t(0x003)), nodes.Put(Crc(table, "SomeFloat")), nodes.Put(0.5f);
        nodes.Put(uint16_t(0x002)), nodes.Put(Crc(table, "Emitter_InitialParticles")), nodes.Put(int32_t(3));
        nodes.Put(uint16_t(0x003)), nodes.Put(Crc(table, "Node_LifeSpan")), nodes.Put(2.5f);
        nodes.Put(uint16_t(0x105)), nodes.Put(Crc(table, "Node_Transform")), nodes.Put(uint32_t(0));
        auto curve = [&](const char* name, float sparam, float def, float t0, float v0, float t1, float v1) {
            nodes.Put(uint16_t(0x202)), nodes.Put(Crc(table, name));
            nodes.Put(uint8_t(0)), nodes.Put(uint8_t(1));          // one set
            nodes.Put(sparam), nodes.Put(def), nodes.Put(uint16_t(0)), nodes.Put(uint16_t(2));
            nodes.Put(t0), nodes.Put(v0), nodes.Put(0.0f), nodes.Put(0.0f); // (a key: time, value, two tangents)
            nodes.Put(t1), nodes.Put(v1), nodes.Put(0.0f), nodes.Put(0.0f);
        };
        curve("Emitter_Frequency", 0, 0, 0, 50, 1, 50);
        curve("Emitter_InitLifeSpan", 0, 0, 0, 0.5f, 1, 0.5f);
        curve("Emitter_Pressure", 0, 0, 0, 20, 1, 20);
        nodes.Put(uint16_t(0));
        // an appearance: name, texture, blend, alpha (one value a key), colour (three a key)
        nodes.Str("FxBasicAppearance");
        nodes.Put(uint16_t(0x103)), nodes.Put(Crc(table, "Node_Name")), nodes.Str("ap1");
        nodes.Put(uint16_t(0x103)), nodes.Put(Crc(table, "BasicApp_TexName")), nodes.Str("tex");
        nodes.Put(uint16_t(0x104)), nodes.Put(Crc(table, "BasicApp_BlendInfo")), nodes.Put(uint32_t(5)), nodes.Put(uint32_t(2));
        nodes.Put(uint16_t(0x200)), nodes.Put(Crc(table, "BasicApp_Alpha"));
        nodes.Put(uint8_t(0)), nodes.Put(uint8_t(1)), nodes.Put(0.0f), nodes.Put(uint8_t(0)), nodes.Put(uint8_t(2));
        nodes.Put(0.0f), nodes.Put(1.0f), nodes.Put(1.0f), nodes.Put(0.0f);
        nodes.Put(uint16_t(0x201)), nodes.Put(Crc(table, "BasicApp_Color"));
        nodes.Put(uint8_t(0)), nodes.Put(uint8_t(1)), nodes.Put(0.0f), nodes.Put(uint8_t(0)), nodes.Put(uint8_t(1));
        nodes.Put(0.0f), nodes.Put(1.0f), nodes.Put(0.5f), nodes.Put(0.0f);
        nodes.Put(uint16_t(0));
        Bytes fx;
        fx.Put(1.1f), fx.Put(uint32_t(1));
        fx.Str("gf_test_effect");
        for (int k = 0; k < 4; ++k)
            fx.Put(0.0f);
        fx.Put(uint32_t(2));
        fx.Put(uint32_t(0)), fx.Put(Crc(table, "em")), fx.Put(int32_t(0)), fx.Put(int32_t(1));
        fx.Put(uint32_t(0)), fx.Put(Crc(table, "ap1")), fx.Put(int32_t(0)), fx.Put(int32_t(2));
        fx.Put(uint32_t(1)), fx.Put(int32_t(1)), fx.Put(int32_t(2));
        Ale ale;
        CHECK(Parse(nodes.b, fx.b, table, ale));
        CHECK(ale.nodes.size() == 2 && ale.effects.size() == 1);
        if (ale.nodes.size() == 2 && ale.effects.size() == 1)
        {
            const Node& e = ale.nodes[0];
            const Node& a = ale.nodes[1];
            CHECK(e.type == "FxConeEmitter" && e.name == "em" && e.nameCrc == Crc(table, "em"));
            CHECK(e.initParticles == 3 && e.nodeLife == 2.5f && a.initParticles == 0 && a.nodeLife == 0); // (SomeInt / SomeFloat not taken)
            CHECK(e.freq.At1(0.5f, 0.3f) == 50 && e.life.At1(0.5f, 0.3f) == 0.5f && e.pressure.At1(0.5f, 0.3f) == 20);
            CHECK(a.name == "ap1" && a.tex == "tex" && a.blend[0] == 5 && a.blend[1] == 2);
            CHECK(fabsf(a.alpha.At1(0, 0.25f) - 0.75f) < 1e-6f);
            float c[3];
            a.color.At(0, 0.5f, c);
            CHECK(c[0] == 1 && c[1] == 0.5f && c[2] == 0);
            const Effect& f = ale.effects[0];
            CHECK(f.name == "gf_test_effect" && f.crc == Crc(table, "gf_test_effect") && f.inst.size() == 2 && f.pairs.size() == 1);
            // read back, the effect is a meter: one lit pair, its colour, drawn out at 20 m/s
            const MeterFx m = Derive(ale, f, 0.5f, Rules{0x4E84FF, 0xD63E3E, 0, 0});
            CHECK(m.ok && m.lit == 1 && m.stream == "em" && m.top == "ap1" && fabsf(m.alive - 25) < 1e-4f && !m.flowIn);
            CHECK(m.ramp[0] == 0xFF8000 && m.lifted == 0);
        }
        // fails closed: every cut-short library, an unknown property type, no effect at all
        int shortOk = 0;
        for (size_t n = 0; n < nodes.b.size(); ++n)
        {
            Ale cut;
            shortOk += Parse(std::vector<uint8_t>(nodes.b.begin(), nodes.b.begin() + n), fx.b, table, cut) ? 1 : 0;
        }
        for (size_t n = 0; n < fx.b.size(); ++n)
        {
            Ale cut;
            shortOk += Parse(nodes.b, std::vector<uint8_t>(fx.b.begin(), fx.b.begin() + n), table, cut) ? 1 : 0;
        }
        CHECK(shortOk == 0);
        Bytes odd;
        odd.Put(1.1f), odd.Put(uint32_t(1)), odd.Str("FxBasicAppearance");
        odd.Put(uint16_t(0x106)), odd.Put(uint32_t(1)), odd.Put(uint32_t(0)), odd.Put(uint16_t(0));
        Bytes none;
        none.Put(1.1f), none.Put(uint32_t(0));
        Ale bad;
        CHECK(!Parse(odd.b, fx.b, table, bad) && !Parse(nodes.b, none.b, table, bad) && bad.effects.empty());
    }
}
