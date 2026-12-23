// HUD 2's meter patterns handed in (the patterns plan's slice 1, plan_050 unit 3 "data in"): per meter of the
// flown ship - the shield and hull bands, the engine's throttle / cruise meter, the thruster's afterburner - the look its
// own equipment's effect gives, taken from a resolved reticlelook::Look (core\game\screens\reticle_look.h: the game's files,
// any install's, read the game's way): the picture with its trace, the band's tone and capacity, the engine's and the
// thruster's colour ramp and motion at each state the resolver reads; or, for a meter that has none, why (the first link
// of its chain that was missing, or the host's reason no Look came) and what draws instead (reticle_look.h kPlain*).
// The game's host fills it from the looks worker (archlook.h; h2_game.cpp), the bench
// from kitlist (`flbench core`, tools\bench\flight\draw.cpp); both ask with PatternKey, so their prints agree.
// Drawn (FrameIn::patterns; null: none): the arch's shield and hull bands (slice 2) and the throttle meter
// (slice 3: its face by the engine's state, EngineFaceOf; its ramp along each cell, his card of 5 Dec 17:25 "B: along each
// cell"). Not here: which house the ship wears (Q1, answered: h2_shiphouse.h), the other ships' bars (h2_barlook.h). The throttle's own state is not read at
// its value (the plan's sparam mapping is inferred: the flame is read at full throttle, the resolver's states as read).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_model.h"
#include "../arch_dress.h"
#include "game/screens/reticle_look.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
enum PatternMeter : int
{
    kPatShield = 0, // the arch's shield band: the mounted generator's shield_hit_effects
    kPatHull,       // the hull band: the ship's surface_hit_effects
    kPatEngine,     // the throttle meter in the cruise: the engine's trail_effect_player, else its flame_effect (states: the
                    // cruise charge, cruise; reticle_look.h Meter)
    kPatThruster,   // the afterburner: the thruster's particles (state: burning)
    kPatFlame,      // the throttle meter at any throttle: the engine's flame_effect (state: full throttle)
    kPatMeters
};
inline constexpr const char* kPatternMeterNames[kPatMeters] = {"shield", "hull", "engine", "thruster", "flame"};

// An engine's or a thruster's effect at one state the game draws it at (alefx::MeterFx, read at the game's sparam).
struct PatternState
{
    bool lit = false; // the effect gives light at this state
    float sparam = 0;
    uint32_t ramp[alefx::kRamp] = {}; // the lit part's colours, its head .. its base (0xRRGGBB, the readability rules applied)
    bool flowIn = false;              // the energy runs to the meter's middle
    float flowSpeed = 0, flowEvery = 0, flowLen = 0; // meter lengths a second; a pulse every s; its length
    float flicker = 0, flickerHz = 0;                // the light's unsteadiness (0..1 of itself), its rate
};

// One meter's pattern. `ok`: the chain resolved to a picture; else the meter draws plain (`fallback`) and `why` says why.
struct PatternIn
{
    bool ok = false;
    std::string item;     // the generator's, the ship's, the engine's or the thruster's nickname ("" none mounted)
    std::string effect;   // the effect the look is read from
    std::string source;   // the item's key it was named by (the engine's: trail_effect_player or flame_effect; "" a band's)
    reticlelook::Tile tile; // the picture and its trace, a copy (w 0: none) - so the patterns outlive the host's Look
    reticlelook::Tile tileB; // the second state's own picture when another appearance tops there (the cruise fire; w 0: none)
    uint32_t tone = 0;    // a band's tone (Band::tone, 0xRRGGBB); 0 for an engine or a thruster (their ramps)
    float capacity = 0;   // a band's hit points at full (a hit's share of it)
    int states = 0;       // the engine 2 (charge, cruise), the thruster 1 (burning), a band 0
    PatternState state[2];
    std::string why;      // "" when ok; else "<the missing link>: <its name>" (reticlelook::WhyName) or the host's reason
    const char* fallback = nullptr; // what draws instead (reticle_look.h kPlainShield / kPlainHull / kPlainMeter)
};

// A weapon's shot as the energy meter shows it (OW 565 "launch flash in the launcher's colour; laser colours"): its archetype
// (Gun::key, Launcher::key), its colour from its own effects (reticle_look.h Gun / Launcher tone: the bolt's, the flash's or the
// impact's), what it draws (energy a second while it fires; 0 a launcher)
struct ShotLook
{
    uint32_t key = 0, rgb = 0; // (rgb 0: none resolved - the meter's own POWER colour)
    float draw = 0;
    bool launcher = false;
    // a gun's shot's picture (reticle_look.h Gun::tile: its bolt's, flash's or impact's) as the energy bar's cells wear it (OW 1697:
    // "The patterns inside meter cells are contextual, and come from the relevant equipment's own VFX assets"; h2_barlook.h
    // ShotPattern); null: none read (a launcher, a gun whose chain broke: `why`)
    std::shared_ptr<const PatternIn> look;
    std::string why;
};
struct Patterns
{
    PatternIn meter[kPatMeters];
    std::vector<ShotLook> shots; // every weapon asked (PatternKey's weapons), in the ship's order
    std::string print; // the Look's print (reticlelook::Print: its text and pictures); "" when no Look was handed
    const ShotLook* Shot(uint32_t key) const
    {
        for (const ShotLook& s : shots)
            if (key && s.key == key)
                return &s;
        return nullptr;
    }
};

// The resolver's key from the model's own facts (the ship and its mounted shield, engine, thruster: nickname hashes; an
// unknown or none fact is 0, nothing of that kind), and the mounted weapons' (Gun::key, Launcher::key, those read: the
// energy meter's pulses and launch flashes, h2_middle.cpp)
inline reticlelook::Key PatternKey(const Own& o, const Weapons* w = nullptr)
{
    reticlelook::Key k;
    k.ship = o.shipKey.Has() ? o.shipKey.v : 0, k.shield = o.shieldKey.Has() ? o.shieldKey.v : 0;
    k.engine = o.engineKey.Has() ? o.engineKey.v : 0, k.thruster = o.thrusterKey.Has() ? o.thrusterKey.v : 0;
    if (w)
    {
        for (const Gun& g : w->guns)
            if (g.key.Has() && g.key.v)
                k.weapons.push_back(g.key.v);
        for (const Launcher& l : w->launchers)
            if (l.key.Has() && l.key.v)
                k.weapons.push_back(l.key.v);
    }
    return k;
}
inline bool PatternKeyEmpty(const reticlelook::Key& k) { return !k.ship && !k.shield && !k.engine && !k.thruster; }

namespace patterndetail
{
inline std::string WhyText(reticlelook::Why w, const std::string& detail)
{
    return std::string(reticlelook::WhyName(w)) + (detail.empty() ? "" : ": " + detail);
}
inline void Band(const reticlelook::Look& look, const reticlelook::Band& b, PatternIn& p)
{
    p.item = b.item, p.capacity = b.capacity, p.fallback = b.fallback;
    if (b.look >= 0 && b.look < static_cast<int>(b.tiers.size()))
        p.effect = b.tiers[static_cast<size_t>(b.look)].fx.nick;
    if (!b.ok || b.tile < 0 || b.tile >= static_cast<int>(look.tiles.size()))
    {
        p.why = b.ok ? std::string("the band names a picture the look does not hold") : WhyText(b.why, b.detail);
        return;
    }
    p.ok = true, p.tone = b.tone & 0xFFFFFFu, p.tile = look.tiles[static_cast<size_t>(b.tile)], p.fallback = nullptr;
}
inline void State(const alefx::MeterFx& fx, float sparam, PatternState& s)
{
    s.lit = fx.ok, s.sparam = sparam;
    for (int i = 0; i < alefx::kRamp; ++i)
        s.ramp[i] = fx.ramp[i] & 0xFFFFFFu;
    s.flowIn = fx.flowIn, s.flowSpeed = fx.flowSpeed, s.flowEvery = fx.flowEvery, s.flowLen = fx.flowLen;
    s.flicker = fx.flicker, s.flickerHz = fx.flickerHz;
}
inline void Meter(const reticlelook::Look& look, const reticlelook::Meter& m, int states, PatternIn& p)
{
    p.item = m.item, p.effect = m.effect, p.source = m.source, p.fallback = m.fallback;
    if (!m.ok || m.tile < 0 || m.tile >= static_cast<int>(look.tiles.size()))
    {
        p.why = m.ok ? std::string("the meter names a picture the look does not hold") : WhyText(m.why, m.detail);
        return;
    }
    p.ok = true, p.tile = look.tiles[static_cast<size_t>(m.tile)], p.fallback = nullptr, p.states = states;
    if (m.tileB >= 0 && m.tileB < static_cast<int>(look.tiles.size()))
        p.tileB = look.tiles[static_cast<size_t>(m.tileB)];
    State(m.a, m.sparamA, p.state[0]);
    if (states > 1)
        State(m.b, m.sparamB, p.state[1]);
}
} // namespace patterndetail

// The patterns of a resolved Look. `look` null: none came (`why`, the host's reason: off, resolving, the tables do not
// read, the worker faulted, no key) - every meter plain with that reason. Never fails; the same Look gives the same out.
// `print`: the Look's print when the host has it (archlook.h For: its worker made it); empty: made here, some ms (it reads
// every picture's texels)
inline void PatternsOf(const reticlelook::Look* look, const std::string& why, Patterns& out, const std::string& print = std::string())
{
    out = Patterns();
    static constexpr const char* kPlain[kPatMeters] = {reticlelook::kPlainShield, reticlelook::kPlainHull, reticlelook::kPlainMeter,
                                                        reticlelook::kPlainMeter, reticlelook::kPlainMeter};
    if (!look)
    {
        for (int i = 0; i < kPatMeters; ++i)
            out.meter[i].why = why.empty() ? std::string("no look handed") : why, out.meter[i].fallback = kPlain[i];
        return;
    }
    patterndetail::Band(*look, look->shield, out.meter[kPatShield]);
    patterndetail::Band(*look, look->hull, out.meter[kPatHull]);
    patterndetail::Meter(*look, look->engine, 2, out.meter[kPatEngine]);
    patterndetail::Meter(*look, look->thruster, 1, out.meter[kPatThruster]);
    patterndetail::Meter(*look, look->flame, 1, out.meter[kPatFlame]);
    for (int i = 0; i < kPatMeters; ++i)
        if (!out.meter[i].ok && !out.meter[i].fallback)
            out.meter[i].fallback = kPlain[i];
    for (const reticlelook::Gun& g : look->guns)
    {
        ShotLook s;
        s.key = g.arch, s.rgb = g.ok ? g.tone & 0xFFFFFFu : 0u, s.draw = g.draw;
        if (g.ok && g.tile >= 0 && g.tile < static_cast<int>(look->tiles.size()))
        {
            auto p = std::make_shared<PatternIn>();
            p->ok = true, p->item = g.item, p->effect = g.effect, p->source = g.from, p->tone = g.tone & 0xFFFFFFu;
            p->tile = look->tiles[static_cast<size_t>(g.tile)];
            s.look = std::move(p);
        }
        else
            s.why = g.ok ? std::string("its shot's effect has no picture") : patterndetail::WhyText(g.why, g.detail);
        out.shots.push_back(std::move(s));
    }
    for (const reticlelook::Launcher& l : look->launchers)
    {
        ShotLook s;
        s.key = l.arch, s.rgb = l.ok ? l.tone & 0xFFFFFFu : 0u, s.launcher = true;
        out.shots.push_back(std::move(s));
    }
    out.print = print.empty() ? reticlelook::Print(*look) : print;
}

// The patterns as text, a meter a line ("pattern <meter>: ..."): what it resolved to, or its fallback and why.
inline std::string PatternsText(const Patterns& p)
{
    std::string s;
    char b[96];
    for (int i = 0; i < kPatMeters; ++i)
    {
        const PatternIn& m = p.meter[i];
        s += std::string("pattern ") + kPatternMeterNames[i] + ": ";
        if (!m.ok)
        {
            s += std::string(m.item.empty() ? "" : m.item + ": ") + "FALLBACK " + (m.fallback ? m.fallback : "plain") + " (" + m.why + ")\n";
            continue;
        }
        s += m.item + " " + m.effect + (m.source.empty() ? "" : " (" + m.source + ")") + ", picture " + m.tile.tex + " " + std::to_string(m.tile.w) + "x" +
             std::to_string(m.tile.h) + " (" +
             (m.tile.trace.done ? (m.tile.trace.fallback.empty() ? m.tile.trace.kind : "trace " + m.tile.trace.fallback) : std::string("not traced")) + ")";
        if (m.tileB.w > 0)
            s += ", second state's picture " + m.tileB.tex;
        if (m.states == 0)
        {
            snprintf(b, sizeof b, ", tone #%06X, capacity %.0f", m.tone, m.capacity);
            s += b;
        }
        for (int k = 0; k < m.states; ++k)
        {
            const PatternState& st = m.state[k];
            snprintf(b, sizeof b, "; at %.3f", st.sparam);
            s += b;
            if (!st.lit)
            {
                s += " dark";
                continue;
            }
            for (int r = 0; r < alefx::kRamp; ++r)
                snprintf(b, sizeof b, " %06X", st.ramp[r]), s += b;
            snprintf(b, sizeof b, ", flow %s %.2f/s, flicker %.2f at %.1f Hz", st.flowIn ? "in" : "out", st.flowSpeed, st.flicker, st.flickerHz);
            s += b;
        }
        s += "\n";
    }
    return s + "patterns print " + (p.print.empty() ? std::string("none") : p.print) + "\n";
}

// ---- the pattern drawn (the patterns plan's slice 2: the static pattern in the arch's shield and hull bands)
// How a band lays its picture: the house's archdress::Motif (its dress row's entry for the picture: MotifOf); a house with no
// dress row for the band, the base's (BaseMotif). The HoloHUD takes of it: trace (the picture's traced shapes laid by
// motiftrace::Lay, the 2 Dec rules) or the picture itself (count, size, a, v, spread, pitchPx, gain, floor; a material as
// the picture), alpha (its strength in a lit cell), white (the throttle's alone: the tone that far to white), unlit (its share in a
// hollow cell), clear (laid over: that much of the lit body's light taken away under it; 0: added light only) and
// minStrokePx. Not taken (the old builder's): contrastMin's keyline (the cells' pattern is light added in the cells' own
// list: no dark under it), material (the puffs), drawTex.
// The base's: tools\bench\dresses\base_traced.json's rows (the bench's no-house dress of the old builder, OW 1145, 1159-1161,
// 1168): the shield traced at 1.0, 0.45 to white, 0.12 unlit; a smoke card as its picture (count 0, a tile every 46 px, 0.85,
// 0.30, gain 1.6); the hull traced at 0.75, 0.30, 0.12. The HoloHUD lays them as the approved base draws them (r10
// PX4_rest_1920.png): light rings over the dark body, a compact one twice a shield cell, once a hull's.
inline archdress::Motif BaseMotif(int band, const std::string& tex)
{
    archdress::Motif m;
    m.trace = true, m.unlit = 0.12f;
    if (band == 2) // (the throttle meter, slice 3: the engine's colours, little white, added light - no house row has it)
        return m.alpha = 0.85f, m.white = 0.15f, m.clear = 0, m;
    m.holoClear = band ? 0.30f : 0.80f;
    std::string t = tex;
    for (char& c : t)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (!band && t.find("smokecard") != std::string::npos)
        return m.tex = "smokecard", m.count = 0, m.pitchPx = 46, m.alpha = 0.85f, m.white = 0.30f, m.gain = 1.6f, m.unlit = 0.10f, m;
    m.copies = band ? 1 : 2, m.copySize = band ? 1.5f : 1.3f, m.stretch = band ? 1.45f : 1.0f;
    m.alpha = band ? 0.75f : 1.0f, m.white = band ? 0.30f : 0.45f, m.minStrokePx = 1.5f, m.holoSoft = 0.9f;
    return m;
}
// the values of a Motif the HoloHUD takes, in a row (a block's key: the same values, the same pattern)
inline std::vector<float> PatternMotifKey(const archdress::Motif& m)
{
    std::vector<float> k = {m.trace ? 1.0f : 0.0f, static_cast<float>(m.count), m.size, m.a, m.v, m.spread, m.pitchPx, m.alpha, m.white, m.gain, m.floor,
                            m.clear, m.unlit, m.minStrokePx};
    if (m.holoSoft != archdress::Motif().holoSoft) // (the soft glow's own strength: as the copies)
        k.insert(k.end(), {-6.0f, m.holoSoft});
    if (m.copies > 0) // (a traced picture's own copies: keyed only when set, so every entry without them keeps its key)
        k.insert(k.end(), {static_cast<float>(m.copies), m.copySize, m.copyV, m.stretch, m.lean});
    if (m.copies > 0 && (m.nest > 1 || m.taper != 0)) // (the copies' nested ones and taper: as the copies)
        k.insert(k.end(), {-2.0f, static_cast<float>(m.nest), m.nestStep, m.taper});
    if (m.raster > 0 && m.rasterDark > 0) // (the house's raster: as the copies)
        k.insert(k.end(), {-1.0f, static_cast<float>(m.raster), m.rasterPx, m.rasterOffPx, m.rasterDark});
    if (m.raster == 4 && m.rasterLift > 0) // (the dots' light: as the copies)
        k.insert(k.end(), {-3.0f, m.rasterPx, m.rasterOffPx, m.rasterLift});
    if (m.copies > 0 && m.warp) // (the copies warped into the cell's silhouette: as the copies)
        k.insert(k.end(), {-4.0f});
    if (m.copies > 0 && (m.holoStrokePx > 0 || m.holoShapeLight >= 0)) // (the copies' stroke width and light: as the copies)
        k.insert(k.end(), {-5.0f, m.holoStrokePx, m.holoShapeLight});
    return k;
}
// whether a Motif's raster draws anything (its lines' dark, or the dots' light)
inline bool RasterOn(const archdress::Motif& m)
{
    return m.raster > 0 && (m.rasterDark > 0 || (m.raster == 4 && m.rasterLift > 0));
}
// The entry a dress row takes for a picture (by its texture's name, case blind, a part of it; else the row's default; a row
// with none: one picture a cell at half strength - the old builder's rule, reticle_view.cpp MotifFor)
inline archdress::Motif MotifOf(const archdress::Row& r, const std::string& tex)
{
    std::string t = tex;
    for (char& c : t)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    const archdress::Motif* def = nullptr;
    for (const archdress::Motif& m : r.motifs)
    {
        if (m.tex.empty())
        {
            def = def ? def : &m;
            continue;
        }
        std::string k = m.tex;
        for (char& c : k)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (t.find(k) != std::string::npos)
            return m;
    }
    if (def)
        return *def;
    archdress::Motif none;
    none.alpha = 0.5f;
    return none;
}
// The HoloHUD's shield and hull pattern: the form the house gives the picture (its dress row's entry, MotifOf; no row: the
// base's, BaseMotif), at one strength in every look (its own colour covers: half of a gold over a blue is grey), over as much
// of the lit body's light as the entry's holoClear takes away (the drawings': OW 6 Dec 01:01; unset: all of it). The dress
// rows' alpha / white / clear stay the old builder's (reticle_view.cpp reads the same files).
inline constexpr float kBandAlpha = 0.9f, kBandClear = 1.0f;
inline archdress::Motif BandMotif(int band, const archdress::Row* row, const std::string& tex)
{
    archdress::Motif m = row ? MotifOf(*row, tex) : BaseMotif(band, tex);
    m.alpha = kBandAlpha, m.clear = m.holoClear >= 0 ? m.holoClear : kBandClear;
    return m;
}

// A picture's own colour (reticlelook::Tile::rgb) as it reads on a lit cell (OW 10 Dec 17:11: "The patterns might be more visible if
// they retained more of their original color"): its hue as the game draws it, made brighter - then paler - only as far as kOwnLight
// asks, the relative luminance 3 : 1 over the bands' lit bodies (0.2 at most: 0x3F6EDC, 0x981C1C and the houses'). What is
// lighter already stays. DECIDED: every band's pattern is in it whole (OW 10 Dec 19:02 "100 %, soft").
inline constexpr float kOwnLight = 0.70f;
inline uint32_t OwnColour(uint32_t rgb)
{
    float c[3];
    alefx::Unpack(rgb, c);
    const float top = std::max(c[0], std::max(c[1], c[2]));
    if (top <= 0)
        return 0xFFFFFF;
    for (float k = 1; k < 1 / top && alefx::Luma(c) < kOwnLight;)
    {
        k = std::min(1 / top, k * 1.02f);
        alefx::Unpack(rgb, c), c[0] *= k, c[1] *= k, c[2] *= k;
    }
    for (int i = 0; i < 64 && alefx::Luma(c) < kOwnLight; ++i)
        for (float& x : c)
            x += (1 - x) / 32;
    return alefx::Pack(c);
}

namespace patterndetail
{
inline float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
// (an edge's coverage at signed distance s inside it, px: whole a half pixel in, nothing 1.1 px out - the pixel's own
// width and the old builder's 0.6 px soft edge)
inline float Edge(float s) { return Clamp01((s + 1.1f) / 1.6f); }
inline float SegDist(float px, float py, float ax, float ay, float bx, float by, float& t)
{
    const float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    t = l2 > 1e-8f ? Clamp01(((px - ax) * dx + (py - ay) * dy) / l2) : 0.0f;
    return hypotf(px - ax - dx * t, py - ay - dy * t);
}
// even-odd inside and the distance to the outline (pts x y ...)
inline float Signed(const std::vector<float>& q, float px, float py)
{
    bool in = false;
    float d = 1e9f, t;
    const size_t n = q.size() / 2;
    for (size_t i = 0, j = n - 1; i < n; j = i++)
    {
        const float xi = q[2 * i], yi = q[2 * i + 1], xj = q[2 * j], yj = q[2 * j + 1];
        if ((yi > py) != (yj > py) && px < (xj - xi) * (py - yi) / (yj - yi) + xi)
            in = !in;
        d = std::min(d, SegDist(px, py, xi, yi, xj, yj, t));
    }
    return in ? d : -d;
}
// a picture's light at (u, v) in 0..1 (the brightest channel x its alpha, bilinear, clamped)
inline float LightAt(const reticlelook::Tile& t, float u, float v)
{
    const float x = Clamp01(u) * t.w - 0.5f, y = Clamp01(v) * t.h - 0.5f;
    const int x0 = static_cast<int>(floorf(x)), y0 = static_cast<int>(floorf(y));
    const float fx = x - x0, fy = y - y0;
    auto at = [&](int xx, int yy) {
        xx = std::min(std::max(xx, 0), t.w - 1), yy = std::min(std::max(yy, 0), t.h - 1);
        const uint32_t p = t.argb[static_cast<size_t>(yy) * t.w + xx];
        return static_cast<float>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF))) * static_cast<float>(p >> 24) / (255.0f * 255.0f);
    };
    return (at(x0, y0) * (1 - fx) + at(x0 + 1, y0) * fx) * (1 - fy) + (at(x0, y0 + 1) * (1 - fx) + at(x0 + 1, y0 + 1) * fx) * fy;
}
// A pattern in its own colour laid over a cell leaves the cell its own: it covers kMostCover of the cell's `area` (texels) at
// most. One that covers more first draws its soft skirts in (its coverage to a power, its middle as it was), then thins all over
inline constexpr float kMostCover = 0.35f;
inline void HoldCover(std::vector<float>& cov, float area)
{
    auto covers = [&](float p) {
        double sum = 0;
        for (const float c : cov)
            sum += c > 0 ? powf(c, p) : 0.0f;
        return static_cast<float>(sum) / std::max(1.0f, area);
    };
    if (covers(1) <= kMostCover)
        return;
    float lo = 1, hi = 4;
    if (covers(hi) < kMostCover)
        for (int i = 0; i < 10; ++i)
            (covers((lo + hi) / 2) > kMostCover ? lo : hi) = (lo + hi) / 2;
    const float k = std::min(1.0f, kMostCover / std::max(1e-3f, covers(hi)));
    for (float& c : cov)
        c = c > 0 ? k * powf(c, hi) : 0.0f;
}
// a picture itself in a cell's tile: its lit part as high as the cell's inside, its shape kept, in the cell's middle, over its
// ends where it is longer. A soft one (a glow) with its own fall of light, from its lightest texel whole to nothing: no step and
// no plateau of ours in it. One of thin lines (`lines`; its lit part a quarter as light as its lightest and more): a texel's
// light is the fourth-power mean of what it covers: a line a fraction of a texel wide keeps its light (a plain mean greys it
// out) and its place (the brightest alone doubles its width)
inline std::vector<float> OwnPicture(const reticlelook::Tile& t, int w, int h, float inset, bool lines)
{
    std::vector<float> cov(static_cast<size_t>(w) * h, 0.0f), light(static_cast<size_t>(std::max(0, t.w)) * std::max(0, t.h));
    if (light.empty() || t.argb.size() != light.size())
        return cov;
    float top = 0;
    for (size_t i = 0; i < light.size(); ++i)
    {
        const uint32_t p = t.argb[i];
        light[i] = static_cast<float>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF))) * static_cast<float>(p >> 24) / (255.0f * 255.0f);
        top = std::max(top, light[i]);
    }
    int bx0 = t.w, bx1 = -1, by0 = t.h, by1 = -1;
    for (int y = 0; y < t.h; ++y)
        for (int x = 0; x < t.w; ++x)
            if (light[static_cast<size_t>(y) * t.w + x] > top / (lines ? 4 : 16))
                bx0 = std::min(bx0, x), bx1 = std::max(bx1, x), by0 = std::min(by0, y), by1 = std::max(by1, y);
    if (bx1 < bx0)
        return cov;
    const float k = (by1 + 1 - by0) / std::max(1.0f, h - 2 * inset), cx = (bx0 + bx1 + 1) / 2.0f, cy = (by0 + by1 + 1) / 2.0f; // (texels a pixel)
    float best = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float X = cx + (x - w / 2.0f) * k, Y = cy + (y - h / 2.0f) * k;
            float sum = 0;
            int n = 0;
            for (int ty = static_cast<int>(floorf(Y)); ty < std::max(Y + k, floorf(Y) + 1); ++ty)
                for (int tx = static_cast<int>(floorf(X)); tx < std::max(X + k, floorf(X) + 1); ++tx, ++n)
                    if (tx >= 0 && ty >= 0 && tx < t.w && ty < t.h)
                        if (const float l = light[static_cast<size_t>(ty) * t.w + tx] / top; l > 0)
                            sum += lines ? l * l * l * l : l;
            float& c = cov[static_cast<size_t>(y) * w + x] = !n ? 0.0f : lines ? sqrtf(sqrtf(sum / n)) : sum / n;
            best = std::max(best, c);
        }
    for (float& c : cov) // (lines: whole from two thirds of the brightest knot's light, the lines between the knots carry the figure)
        c = best > 0 ? Clamp01((lines ? 1.5f : 1.0f) * c / best) : 0;
    return cov;
}
} // namespace patterndetail

// A band's pattern in one cell, rasterised once (the atlas keeps it: Atlas::PatternPlace): w x h coverage 0..1, a texel a
// pixel at the cell's size, x along the cell (outward from the crown), row 0 the band's outer edge. TRACED (Motif::trace,
// a traced picture that is no material): motiftrace::Lay over the cell's inside (`inset` px in from each side; strokes at
// least minStrokePx x `scale`; compact shapes as the house's Motif::copies where it sets them, nested and tapered as its
// nest / taper say, their strokes holoStrokePx wide and their light holoShapeLight where it sets them), its layout drawn as the old
// builder drew it (reticle_view.cpp TracedMotif) - the soft glow
// an oval, its middle 0.45 whole, 0.95 strong; strokes their half widths with a soft edge; filled outlines; a glow's halo
// 0.27 strong from its core out; each shape over the ones before. Else THE PICTURE: its light (x gain, its floor off), in
// `count` squares of `size` half-widths at (a, v) (+- spread), or (count 0) a square every pitchPx x `scale` from the
// cell's start, the band's outer edge their top. `drawn` says which ("traced <layout> (<why>)", "picture", "nothing: ...").
// `cell` (the house's copies only): the cell's own frame in the tile - its pitch along (the copies' spread is of it), its
// middle row and half height (the copies' copySize and copyV are of it), and its lean (archdress::Row lean / leanAbs about the
// pivot's radius pivotR; row 0 lies at radius r0, a row a pixel inward) with its slot's middle `slot` radians outward of
// the tile's middle: a copy's point at radius r lies `slot` x r + lean x (r - pivotR) along (|r - pivotR| leanAbs), as
// the cell's own outline (personas_r4 lays its rings in the leaning cell's frame: Liberty's doubled chevrons, Kusari's
// lenses); none: the tile's (w, h / 2, h / 2), upright. For Motif::warp, `outline`: the cell's own silhouette in the tile's
// texels (x, y pairs, as the painter maps it), and the band's middle row `bandMid` and half height `bandHalf` (texels): the
// copies laid in the plain cell (len x the band) and each point warped into the silhouette (WarpInto).
struct CellAt
{
    float len = 0, mid = 0, half = 0;
    float slot = 0, r0 = 0, lean = 0, pivotR = 0;
    bool leanAbs = false;
    std::vector<float> outline;
    float bandMid = 0, bandHalf = 0;
};
namespace patterndetail
{
// A silhouette's span at row y: its leftmost and rightmost crossing (false: the row misses it)
inline bool SpanAt(const std::vector<float>& o, float y, float& xl, float& xr)
{
    const size_t n = o.size() / 2;
    xl = 1e9f, xr = -1e9f;
    for (size_t i = 0, j = n - 1; i < n; j = i++)
    {
        const float yi = o[2 * i + 1], yj = o[2 * j + 1];
        if ((yi <= y && y <= yj) || (yj <= y && y <= yi))
        {
            const float x = yj != yi ? o[2 * i] + (o[2 * j] - o[2 * i]) * (y - yi) / (yj - yi) : std::min(o[2 * i], o[2 * j]);
            const float x2 = yj != yi ? x : std::max(o[2 * i], o[2 * j]);
            xl = std::min(xl, x), xr = std::max(xr, x2);
        }
    }
    return xl <= xr;
}
} // namespace patterndetail
// The plain cell's point warped into the cell's silhouette (Motif::warp; personas_r4 arch2.py redraw, sx = u / w hw,
// sy = y / bh hh): `along` texels from the plain cell's middle (its half length `halfLen`), `in` texels inward of the
// band's middle -> the tile's (x, y): the band's outer half onto the silhouette's middle..top, its inner half onto its
// middle..foot (the band's middle kept), then along onto the silhouette's span at that row, middle onto middle.
inline void WarpInto(const CellAt& f, float halfLen, float along, float in, float& x, float& y)
{
    const std::vector<float>& o = f.outline;
    float top = 1e9f, foot = -1e9f;
    for (size_t j = 1; j < o.size(); j += 2)
        top = std::min(top, o[j]), foot = std::max(foot, o[j]);
    const float t = in / std::max(0.5f, f.bandHalf);
    y = f.bandMid + (t < 0 ? t * (f.bandMid - top) : t * (foot - f.bandMid));
    float xl, xr;
    const float yy = std::min(foot - 1e-3f, std::max(top + 1e-3f, y)); // (past the top or foot: the span there)
    if (!patterndetail::SpanAt(o, yy, xl, xr))
        xl = xr = 0;
    x = (xl + xr) / 2 + along / std::max(0.5f, halfLen) * (xr - xl) / 2;
}
// whether a cell's copies are warped into its silhouette; and one of the house's copies laid in its square of `copySize` half
// heights (the cell's, or warped the band's): "shapes" when the picture draws as copies there (the same legibility test, at
// that square), else another word (the whole tile's layout draws)
inline bool CopiesWarped(const archdress::Motif& m, const CellAt& f) { return m.warp && m.copies > 0 && f.outline.size() >= 6 && f.bandHalf > 0; }
inline motiftrace::Layout CopyLay(const motiftrace::Trace& tr, const archdress::Motif& m, const CellAt& f, float scale)
{
    const float side = std::max(3.0f, m.copySize * (CopiesWarped(m, f) ? f.bandHalf : f.half));
    return motiftrace::Lay(tr, side, side, 0, std::max(0.5f, m.minStrokePx) * std::max(1.0f, scale));
}
inline std::vector<float> PatternTile(const reticlelook::Tile& t, const archdress::Motif& m, int w, int h, float inset, float scale, std::string& drawn,
                                      const CellAt* cell = nullptr)
{
    using namespace patterndetail;
    std::vector<float> cov(static_cast<size_t>(std::max(0, w)) * std::max(0, h), 0.0f);
    if (w < 2 || h < 2)
        return drawn = "nothing: a cell under 2 px", cov;
    auto over = [&](std::vector<float>& into, const std::vector<float>& a) {
        for (size_t i = 0; i < into.size(); ++i)
            into[i] = 1 - (1 - into[i]) * (1 - Clamp01(a[i]));
    };
    const motiftrace::Trace& tr = t.trace;
    if (m.trace && tr.done && tr.kind != "material")
    {
        const float lc = w - 2 * inset, hc = h - 2 * inset, minW = std::max(0.5f, m.minStrokePx) * std::max(1.0f, scale);
        if (motiftrace::ShortLines(tr, std::min(lc, hc), minW)) // (a bolt and its branches: the picture itself, as large as the cell)
            return drawn = "its own picture (short lines)", OwnPicture(t, w, h, inset, true);
        motiftrace::Layout lay = motiftrace::Lay(tr, lc, hc, 0, minW);
        // the house's own copies of a compact picture (Motif::copies, CopyLay): each in its square, at a +- spread of the
        // pitch and copyV across, `stretch` long along
        std::vector<std::pair<float, float>> at; // (each copy's middle in the tile)
        std::vector<float> atK;                  // (and its size: 1, or a nested copy's share, Motif::nest)
        CellAt fr;
        fr.len = static_cast<float>(w), fr.mid = fr.half = h / 2.0f;
        if (cell)
            fr = *cell;
        // (warped: the copies laid in the plain cell - the band's middle and half height - then warped into the outline)
        const bool warp = cell && CopiesWarped(m, fr);
        const motiftrace::Layout copy = m.copies > 0 ? CopyLay(tr, m, fr, scale) : motiftrace::Layout();
        if (warp)
            fr.mid = fr.bandMid, fr.half = fr.bandHalf;
        auto lean = [&](float y) { // (a copy's point at row y: the cell's lean and its slot's place, along)
            const float r = fr.r0 - y, d = r - fr.pivotR;
            return (cell ? fr.slot * r + fr.lean * (fr.leanAbs ? fabsf(d) : d) : 0.0f) + m.lean * (fr.mid - y); // (+ its own, from the middle)
        };
        if (m.copies > 0)
        {
            const float side = std::max(3.0f, m.copySize * fr.half);
            if (copy.drawn == "shapes")
            {
                lay = copy;
                for (int c = 0; c < m.copies; ++c)
                    for (int j = 0; j < std::max(1, m.nest) && 1 - m.nestStep * static_cast<float>(j) > 0.05f; ++j) // (a copy's nested ones about its middle, each nestStep smaller)
                        at.push_back({w / 2.0f + (m.a + (m.copies > 1 ? m.spread * (2.0f * c / (m.copies - 1) - 1) : 0.0f)) * fr.len, fr.mid - m.copyV * fr.half}),
                            atK.push_back(1 - m.nestStep * static_cast<float>(j));
                for (motiftrace::Placed& el : lay.els)
                    for (size_t j = 0; j + 1 < el.pts.size(); j += 2) // (taper: narrower outward, wider inward, about its middle)
                        el.pts[j] *= m.taper != 0 ? m.stretch * std::max(0.05f, 1 + m.taper * el.pts[j + 1] / (side / 2)) : m.stretch;
                if (m.holoStrokePx > 0) // (the copies' strokes this wide, their width along them in proportion: Motif::holoStrokePx)
                {
                    const float sw = std::max(0.5f, m.holoStrokePx) * std::max(1.0f, scale);
                    for (motiftrace::Placed& el : lay.els)
                        if (const float was = el.width; !el.filled && !el.soft && was > 0)
                        {
                            for (float& hw : el.half)
                                hw *= sw / was;
                            el.width = sw;
                        }
                }
            }
        }
        drawn = "traced " + (lay.drawn.empty() ? std::string("nothing") : lay.drawn) + (at.empty() ? "" : " x" + std::to_string(at.size()) + " (the house's copies)") +
                (lay.why.empty() ? "" : " (" + lay.why + (lay.fail.empty() ? "" : ": " + lay.fail) + ")") + (warp && !at.empty() ? ", warped into the cell" : "");
        if (lay.drawn == "glow" && lay.why == "blob") // (a glow of the game's own: itself, soft as it is)
        {
            cov = OwnPicture(t, w, h, inset, false);
            for (float& k : cov)
                k *= m.holoSoft;
            return cov;
        }
        if (lay.drawn == "glow")
        {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float dx = (x + 0.5f - w / 2.0f) / std::max(0.5f, lc / 2), dy = (y + 0.5f - h / 2.0f) / std::max(0.5f, hc / 2), r = hypotf(dx, dy);
                    cov[static_cast<size_t>(y) * w + x] = m.holoSoft * (r <= 0.45f ? 1.0f : Clamp01((1 - r) / 0.55f));
                }
            return cov;
        }
        const bool along = lay.drawn == "along";
        std::vector<float> one(cov.size());
        const int copies = at.empty() ? lay.copies : static_cast<int>(at.size());
        for (int c = 0; c < copies; ++c)
        {
            const float xc = !at.empty() ? at[static_cast<size_t>(c)].first : along ? w / 2.0f : inset + lay.pitch * (c + 0.5f);
            const float yc = !at.empty() ? at[static_cast<size_t>(c)].second : h / 2.0f;
            const float sk = atK.empty() ? 1.0f : atK[static_cast<size_t>(c)]; // (a nested copy's size; its strokes as wide)
            for (const motiftrace::Placed& el : lay.els)
            {
                std::vector<float> q, wh; // (the points; warped: their half widths, the segments cut at 1.5 texels so they bend)
                if (warp && !at.empty())
                {
                    const size_t m0 = el.pts.size() / 2, segs = el.closed || el.filled ? m0 : m0 - 1;
                    const bool halves = el.half.size() == m0;
                    auto put = [&](float sx, float sy, float hw) {
                        float X, Y;
                        WarpInto(fr, fr.len / 2, sx - w / 2.0f, sy - fr.mid, X, Y);
                        q.push_back(X), q.push_back(Y), wh.push_back(hw);
                    };
                    for (size_t j = 0; j < m0; ++j)
                    {
                        const size_t j2 = (j + 1) % m0;
                        const float ax = xc + sk * el.pts[2 * j], ay = yc + sk * el.pts[2 * j + 1], ha = halves ? el.half[j] : 0.0f;
                        put(ax, ay, ha);
                        if (j >= segs)
                            continue;
                        const float bx = xc + sk * el.pts[2 * j2], by = yc + sk * el.pts[2 * j2 + 1], hb = halves ? el.half[j2] : 0.0f;
                        const int steps = std::min(64, static_cast<int>(ceilf(hypotf(bx - ax, by - ay) / 1.5f)));
                        for (int st = 1; st < steps; ++st)
                        {
                            const float u = static_cast<float>(st) / static_cast<float>(steps);
                            put(ax + (bx - ax) * u, ay + (by - ay) * u, ha + (hb - ha) * u);
                        }
                    }
                    if (!halves)
                        wh.clear();
                }
                else
                    for (size_t j = 0; j + 1 < el.pts.size(); j += 2)
                        q.push_back(xc + sk * el.pts[j] + (at.empty() ? 0.0f : lean(yc + sk * el.pts[j + 1]))), q.push_back(yc + sk * el.pts[j + 1]);
                const std::vector<float>& half = warp && !at.empty() ? wh : el.half;
                const size_t n = q.size() / 2;
                if (n < 2)
                    continue;
                std::fill(one.begin(), one.end(), 0.0f);
                float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f, reach = 1.5f;
                for (size_t j = 0; j < n; ++j)
                    bx0 = std::min(bx0, q[2 * j]), bx1 = std::max(bx1, q[2 * j]), by0 = std::min(by0, q[2 * j + 1]), by1 = std::max(by1, q[2 * j + 1]);
                for (float hw : half)
                    reach = std::max(reach, hw + 1.5f);
                const int x0 = std::max(0, static_cast<int>(floorf(bx0 - reach))), x1 = std::min(w - 1, static_cast<int>(ceilf(bx1 + reach)));
                const int y0 = std::max(0, static_cast<int>(floorf(by0 - reach))), y1 = std::min(h - 1, static_cast<int>(ceilf(by1 + reach)));
                // each segment touches only the pixels within its reach (a stroke's half width + 1.5 px, an outline's edge
                // 1.5 px: past it Edge is whole or nothing): a segment at a time over its own box, not every pixel over
                // every segment (a ring of a hundred points: 5 ms a tile the other way)
                auto segments = [&](float pad, auto&& at) {
                    const size_t segs = el.closed || el.filled ? n : n - 1;
                    for (size_t j = 0; j < segs; ++j)
                    {
                        const size_t j2 = (j + 1) % n;
                        const float r = pad + (half.size() == n ? std::max(half[j], half[j2]) : 0.0f);
                        const int sx0 = std::max(x0, static_cast<int>(floorf(std::min(q[2 * j], q[2 * j2]) - r)));
                        const int sx1 = std::min(x1, static_cast<int>(ceilf(std::max(q[2 * j], q[2 * j2]) + r)));
                        const int sy0 = std::max(y0, static_cast<int>(floorf(std::min(q[2 * j + 1], q[2 * j2 + 1]) - r)));
                        const int sy1 = std::min(y1, static_cast<int>(ceilf(std::max(q[2 * j + 1], q[2 * j2 + 1]) + r)));
                        for (int y = sy0; y <= sy1; ++y)
                            for (int x = sx0; x <= sx1; ++x)
                            {
                                float tt;
                                const float d = SegDist(x + 0.5f, y + 0.5f, q[2 * j], q[2 * j + 1], q[2 * j2], q[2 * j2 + 1], tt);
                                at(static_cast<size_t>(y) * w + x, j, j2, d, tt);
                            }
                    }
                };
                if (el.soft && n >= 3) // (a glow's halo: 0.27 to its core's edge, fading out to its outline; its whole inside)
                {
                    float mx = 0, my = 0;
                    for (size_t j = 0; j < n; ++j)
                        mx += q[2 * j] / n, my += q[2 * j + 1] / n;
                    for (int y = y0; y <= y1; ++y)
                        for (int x = x0; x <= x1; ++x)
                        {
                            const float px = x + 0.5f, py = y + 0.5f, s = Signed(q, px, py);
                            if (s < 0)
                                continue;
                            const float dm = hypotf(px - mx, py - my), dRim = dm + s; // (the way out through this point, roughly)
                            const float f = dRim > 1e-4f ? dm / dRim : 0.0f;
                            one[static_cast<size_t>(y) * w + x] = 0.27f * (f <= el.core ? 1.0f : Clamp01((1 - f) / std::max(0.05f, 1 - el.core)));
                        }
                }
                else if (el.filled && n >= 3) // (even-odd inside by the row's crossings; the distance only near the edge)
                {
                    std::vector<float> dist(cov.size(), 1e9f);
                    segments(1.5f, [&](size_t i, size_t, size_t, float d, float) { dist[i] = std::min(dist[i], d); });
                    for (int y = y0; y <= y1; ++y)
                    {
                        const float py = y + 0.5f;
                        std::vector<float> cross;
                        for (size_t i = 0, j = n - 1; i < n; j = i++)
                        {
                            const float xi = q[2 * i], yi = q[2 * i + 1], xj = q[2 * j], yj = q[2 * j + 1];
                            if ((yi > py) != (yj > py))
                                cross.push_back((xj - xi) * (py - yi) / (yj - yi) + xi);
                        }
                        for (int x = x0; x <= x1; ++x)
                        {
                            bool in = false;
                            for (float cx : cross)
                                in ^= x + 0.5f < cx;
                            const size_t i = static_cast<size_t>(y) * w + x;
                            one[i] = Edge(in ? dist[i] : -dist[i]);
                        }
                    }
                }
                else if (half.size() == n)
                    segments(1.5f, [&](size_t i, size_t j, size_t j2, float d, float tt) {
                        one[i] = std::max(one[i], Edge(half[j] + (half[j2] - half[j]) * tt - d));
                    });
                over(cov, one);
            }
        }
        if (!at.empty() && m.holoShapeLight >= 0) // (the copies' shapes at their share of the light: Motif::holoShapeLight)
            for (float& v : cov)
                v *= Clamp01(m.holoShapeLight);
        return cov;
    }
    if (t.w <= 0 || t.h <= 0 || t.argb.size() != static_cast<size_t>(t.w) * t.h)
        return drawn = "nothing: no picture", cov;
    drawn = std::string("picture") + (m.trace && tr.kind == "material" ? " (a material)" : "");
    const float gain = std::max(0.1f, m.gain), fl = std::min(0.95f, std::max(0.0f, m.floor)), hw = h / 2.0f;
    auto mask = [&](float u, float v) { return Clamp01((LightAt(t, u, v) - fl) / (1 - fl) * gain); };
    if (m.count > 0)
    {
        const float side = std::max(1.0f, m.size * hw);
        std::vector<float> one(cov.size());
        for (int c = 0; c < m.count; ++c)
        {
            const float ax = (m.a + (m.count > 1 ? m.spread * (2.0f * c / (m.count - 1) - 1) : 0.0f)) * w;
            const float x0 = w / 2.0f + ax - side / 2, y0 = hw - m.v * hw - side / 2;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float u = (x + 0.5f - x0) / side, v = (y + 0.5f - y0) / side;
                    one[static_cast<size_t>(y) * w + x] = u < 0 || u > 1 || v < 0 || v > 1 ? 0.0f : mask(u, v);
                }
            over(cov, one);
        }
        return cov;
    }
    const float side = std::max(2.0f, m.pitchPx * std::max(1.0f, scale));
    for (int y = 0; y < h && y < side; ++y)
        for (int x = 0; x < w; ++x)
            cov[static_cast<size_t>(y) * w + x] = mask(fmodf(x + 0.5f, side) / side, (y + 0.5f) / side);
    return cov;
}

// The house's raster in a w x h tile (Motif::raster; personas_r4 fam.py ra_cols / ra_rows / ra_dots / ra_ribs, laid through
// the lit cells at `cellras`: fam.py:831): each texel's share of the lit body's light taken away (the knock-out's, no light
// added), lines every rasterPx x `screen` screen pixels rounded to whole pixels (screen: H / 1080), rasterOffPx x screen
// wide, their edges a pixel soft; `q` texels a screen pixel (a part drawn with fewer texels, h2_arch.cpp CopiesPattern). `angle`: the cell's
// middle from the crown's line (radians): the lines stand upright on the SCREEN (columns) or lie level on it (rows) as the
// drawings' raster does (a tile's x runs along the cell outward from the crown, its rows inward from the band's outer
// edge; upright and level are the same on either side of the crown); 0 the tile's own axes (the one tile every cell
// shares). Empty: no raster, or its period under 2 screen pixels (it would beat against the pixels: none drawn).
// `lift` (the dots only, Motif::raster 4): the dots' light instead - in each lattice cell, between the lines, rasterLift
// of the pattern's own light, laid into the copy's coverage (h2_arch.cpp). The dots' lines and dots have their edges soft
// over a 1080-line pixel scaled with the screen (H / 1080), so they keep the drawing's softness at every size; the other
// kinds' edges a screen pixel soft at every size.
inline std::vector<float> PatternRaster(const archdress::Motif& m, int w, int h, float screen, float q, float angle, bool lift = false)
{
    std::vector<float> dark;
    // (the period in whole screen pixels - a fraction beats against the pixels - and at least 3: a 2-pixel raster sampled
    // through the cell's turned tile beat into blotches at 1024 x 768, where the drawings' own 3 px raster "blurs away",
    // fam.py:1374)
    const float per = roundf(m.rasterPx * screen), off = std::min(m.rasterOffPx * screen, per);
    const float k = patterndetail::Clamp01(lift ? m.rasterLift : m.rasterDark);
    if (m.raster <= 0 || m.raster > 4 || (lift && m.raster != 4) || !(k > 0) || !(per >= 3.0f) || w < 1 || h < 1 || !(q > 0))
        return dark;
    dark.assign(static_cast<size_t>(w) * h, 0.0f);
    const float c = cosf(angle), s = sinf(angle), e = m.raster == 4 ? std::max(1.0f, screen) : 1.0f;
    auto line = [&](float t) { // (a line's cover at screen offset t: off wide about each multiple of per, its edge e pixels soft)
        const float d = fabsf(t - per * floorf(t / per + 0.5f));
        return patterndetail::Clamp01((off / 2 + e / 2 - d) / e);
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float a = (x + 0.5f - w / 2.0f) / q, r = (y + 0.5f) / q; // (screen pixels along and inward from the tile's middle top)
            const float sx = a * c - r * s, sy = a * s + r * c;           // (across and down the screen, mirrored to the crown's side)
            const float v = lift                ? (1 - line(sx)) * (1 - line(sy))
                            : m.raster == 1     ? line(sx)
                            : m.raster == 2     ? line(sy)
                                                : std::max(line(sx), line(sy));
            dark[static_cast<size_t>(y) * w + x] = k * v;
        }
    return dark;
}

// ---- the throttle meter's pattern (the patterns plan's slice 3): the engine's looks, one face at a time by its state
enum EngineFace : int
{
    kFaceThrottle = 0, // any throttle: the flame (kPatFlame)
    kFaceCharge,       // the cruise charging: the cruise effect at the charge (kPatEngine state 0)
    kFaceCruise,       // in cruise: the cruise effect in cruise (kPatEngine state 1)
    kFaceBurn,         // the afterburner: the thruster burning (kPatThruster)
    kFaces
};
inline constexpr const char* kEngineFaceNames[kFaces] = {"throttle", "charge", "cruise", "burn"};
// The face the model's engine state shows: the cruise charge, cruise, the afterburner; any other (normal, kill, reverse,
// disrupted - its own look is the plan's slice 7 - or not known) the throttle's.
inline int EngineFaceOf(const Own& o)
{
    if (!o.engine.Has())
        return kFaceThrottle;
    return o.engine.v == kEngCruiseCharge ? kFaceCharge : o.engine.v == kEngCruise ? kFaceCruise : o.engine.v == kEngBurner ? kFaceBurn : kFaceThrottle;
}
// What a face draws: the meter it comes from, its picture and its state (the ramp). The throttle's: the flame at full
// throttle; the charge and cruise: the engine's cruise effect at its states (trail_effect_player, else the flame:
// reticle_look.h Meter); the afterburner: the thruster burning when one is mounted. A face with nothing resolved draws the throttle's (a
// stock ship carries no thruster: the afterburner looks as the throttle); the throttle's with none: nothing (`from` null).
struct EngineFaceIn
{
    const PatternIn* from = nullptr;
    const reticlelook::Tile* tile = nullptr;
    const PatternState* st = nullptr;
};
inline void EngineFaces(const Patterns& p, EngineFaceIn out[kFaces])
{
    for (int i = 0; i < kFaces; ++i)
        out[i] = EngineFaceIn();
    auto take = [](const PatternIn& m, int s, const reticlelook::Tile& t, EngineFaceIn& f) {
        if (m.ok && s < m.states && m.state[s].lit && t.w > 0)
            f.from = &m, f.tile = &t, f.st = &m.state[s];
    };
    const PatternIn &fl = p.meter[kPatFlame], &en = p.meter[kPatEngine], &th = p.meter[kPatThruster];
    take(fl, 0, fl.tile, out[kFaceThrottle]);
    take(en, 0, en.tile, out[kFaceCharge]);
    take(en, 1, en.tile, out[kFaceCruise]);
    take(th, 0, th.tile, out[kFaceBurn]);
    for (int i = kFaceCharge; i < kFaces; ++i)
        if (!out[i].from)
            out[i] = out[kFaceThrottle];
}
// THE PATTERNS' MOTION, one record for the arch's three meters (0 the shield, 1 the hull, 2 the throttle; OW 562-564, 1993): at rest
// a slow flow inward, from outside in on both halves, for `rest` s after the meter last changed, then still; while a
// bar fills, faster ("Shield flows back in"); the engine's charge, cruise and burner at their own effect's speed and way.
// None but with the full motion. The texels alone move (Atlas::PatternSlide)
struct PatternFlowLook
{
    float rest = 4;                      // s: the flow's run after a change
    float slow = 0.16f, fill = 0.7f;     // cells a second: at rest, while the bar fills
    float least = 0.4f, most = 1.6f;     // ... the engine's own speed held between these (its file's, in meter lengths a second)
    float step = 1 / 30.0f;              // s: no smaller step is written
};
inline constexpr PatternFlowLook kPatternFlow;
struct PatternFlow
{
    double t = -1;
    float last[3] = {-1, -1, -1}, at[3] = {}; // each meter's value then; how far its pattern has moved (cells, 0..1: one cell is where it began)
    double changed[3] = {-1e9, -1e9, -1e9}, filled[3] = {-1e9, -1e9, -1e9};
    // `engine`: the face shown when it is the charge's, cruise's or the burner's (null: the throttle alone); `cells`: half the throttle's
    // `always`: it never rests (the setting pattern_flow, OW 550; nothing moves without `moves` all the same)
    void Step(const Own& o, const PatternState* engine, int cells, double now, bool moves, bool always = false)
    {
        const PatternFlowLook& k = kPatternFlow;
        const Fact<float>* v[3] = {&o.shield, &o.hull, &o.throttle};
        const bool fresh = t < 0 || now < t || now - t > 1;
        const float dt = fresh ? 0.0f : static_cast<float>(now - t);
        if (!fresh && dt < k.step * 0.98f)
            return;
        t = now;
        for (int i = 0; i < 3; ++i)
        {
            float x = v[i]->Has() && std::isfinite(v[i]->v) ? v[i]->v : -1;
            if (i == 0 && x >= 0 && ShieldDown(o))
                x = 0; // (rebuilt while it is down, its value climbing: no fill seen yet)
            if (x < 0 || fresh || last[i] < 0)
                changed[i] = filled[i] = fresh && x >= 0 ? now : -1e9;
            else if (fabsf(x - last[i]) > 1e-5f)
            {
                changed[i] = now;
                if (x > last[i] && i < 2)
                    filled[i] = now;
            }
            if (fresh)
                filled[i] = -1e9;
            last[i] = x;
            float go = k.slow;
            bool ends = !always && now - changed[i] > k.rest; // (on to where each figure stands whole in its cell, and still there)
            if (now - filled[i] < 0.3)
                go = k.fill, ends = false;
            if (i == 2 && engine && engine->lit)
                go = (engine->flowIn ? 1.0f : -1.0f) * std::min(k.most, std::max(k.least, fabsf(engine->flowSpeed) * cells)), ends = false;
            at[i] = !moves || (ends && (at[i] == 0 || at[i] + go * dt >= 1)) ? 0.0f : at[i] + go * dt;
            at[i] -= floorf(at[i]);
        }
    }
};
// A ramp's colour at s (0 its head .. 1 its base): between its five colours, linear (0xRRGGBB)
inline uint32_t RampAt(const uint32_t ramp[alefx::kRamp], float s)
{
    const float f = patterndetail::Clamp01(s) * (alefx::kRamp - 1);
    const int i = std::min(alefx::kRamp - 2, static_cast<int>(f));
    const float t = f - i;
    uint32_t o = 0;
    for (int ch = 0; ch < 3; ++ch) // (blue, green, red)
    {
        const int sh = 8 * ch;
        const float a = static_cast<float>((ramp[i] >> sh) & 0xFF), b = static_cast<float>((ramp[i + 1] >> sh) & 0xFF);
        o |= static_cast<uint32_t>(a + (b - a) * t + 0.5f) << sh;
    }
    return o;
}
} // namespace h2
