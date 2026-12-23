// How a hit looks, from the game's own data (the HUD shield cue shows the fitted shield's hit look,
// tinted by the incoming weapon's impact look). The same join as tools\research\hitfx.js (table: docs\data\hit_effects.md):
// st_equip.ini [ShieldGenerator] shield_hit_effects (by damage) / weapon_equip.ini [Munition] munition_hit_effect ->
// DATA\FX\effects.ini [Effect] vis_effect -> a [VisEffect] under DATA\FX (alchemy .ale + effect_crc + texture
// libraries) -> the effect's appearance nodes: texture, colour / alpha / size keys over the particle's life, the
// emitters' particle lifespan and count. Facts: docs\game\combat.md "Hit effects".
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace hitlook
{
struct Key
{
    float t, v;
};
struct ColorKey
{
    float t, r, g, b;
};

struct Layer
{
    std::string name;              // the appearance node's Node_Name ("gf_li_shield01.app")
    std::string tex;               // BasicApp_TexName ("kioncanring")
    std::vector<std::string> libs; // the [VisEffect]'s texture libraries, DATA-relative ("fx\\kioncannon.txm")
    bool additive = true;          // BasicApp_BlendInfo SRCALPHA/ONE (else SRCALPHA/INVSRCALPHA)
    std::vector<ColorKey> color;   // over the particle's life 0..1
    std::vector<Key> alpha, size;  // size in metres
    float life = 0;                // particle lifespan, s (the feeding emitters' Emitter_InitLifeSpan; 0 = node life)
    int count = 1;                 // particles at once (Emitter_InitialParticles, at least 1)
    float rate = 0;                // particles per second while the emitter runs (Emitter_Frequency)
};

struct Look
{
    std::string effect; // the [Effect] nickname
    std::string vis;    // its [VisEffect]
    std::vector<Layer> layers;
    bool ok() const { return !layers.empty(); }
};

// The tables, every look they name and those looks' textures are built once, off the game's thread (audit 303_: read on
// the game's thread at the first frame in space and the first hit, they cost a 50-66 ms and a 64-76 ms frame). Prepare(),
// on the game's thread each frame a user of the looks runs, starts the worker the first time (once alchemy.dll is
// loaded) and takes its result over when it is done: one atomic load a frame. Until then every query below answers
// "unknown" (nullptr, no damage stages, no texture), said once in the log; never a wait. Stop() ends the worker and frees
// everything (the logic's stop: core's frame). Game thread only. `dataDir`: the tests' DATA folder (null: the game's).
void Prepare(const char* dataDir = nullptr);
bool Ready();
void Stop();

// The fitted shield's hit look for a hit of `damage` shield points (the shield_hit_effects tier the game picks); nullptr
// when unknown (no such shield, no data, not ready).
const Look* Shield(u32 shieldArch, float damage);
// A munition's impact look (weapon_equip.ini [Munition] munition_hit_effect), by the munition archetype id.
const Look* Impact(u32 munitionArch);
// The ship's own hull hit look for a hit of `damage` hull points (shiparch.ini surface_hit_effects tiers: the stock
// ships all share gf_br_hull_impact01 - a white ring and flare - the tiers differ only in sound).
const Look* Hull(u32 shipArch, float damage);

// A damage stage of the ship: a non-death fuse (shiparch.ini fuse = name, t, hit points; DATA\FX\fuse*.ini) that the
// game lights when the hull drops below `hitPts` - its effects (small ships: sparks, then fire + smoke, then
// continuous damage). Ordered from the first to light (highest hitPts) to the last.
struct DamageStage
{
    float hitPts = 0;
    std::string fuse;
    std::vector<const Look*> looks;
};
const std::vector<DamageStage>& DamageStages(u32 shipArch);

// Key interpolation (linear; clamps outside the keys).
float Eval(const std::vector<Key>& k, float t, float def = 0);
void EvalColor(const std::vector<ColorKey>& k, float t, float& r, float& g, float& b);
// The layer's texture (first frame of an animated one) as top-down 0xAARRGGBB pixels; false if not found / decodable.
// Reads its libraries from the files at each call (the debug text's; the cue draws from Decoded).
bool Texture(const Layer& l, int& w, int& h, std::vector<u32>& argb);
// The same pixels as the worker decoded them for every layer of the looks above; null when not found / decodable, or
// not ready.
struct Pixels
{
    int w = 0, h = 0;
    std::vector<u32> argb;
};
const Pixels* Decoded(const Layer& l);
// The tests (tests\unit\hitlook_test.cpp): the tables of this DATA folder (trailing backslash) and alchemy name table, built
// here and now, and taken as the published ones: `prepared` as the worker builds them, else only the tables (every look
// then built at its first ask, every texture read at its first, as before audit 303_).
void UseForTest(const std::string& dataDir, const u32* crc, bool prepared);
// Field for field and bit for bit (both null: the same).
bool Same(const Look* a, const Look* b);
// The published looks and textures against the former way, here and now (debug `hitlook check`): the tables read again,
// each look built at its ask, up to `maxTextures` textures read from their files (in their key's order); "equal=1" when
// all agree and the worker built every look a table names.
std::string Check(size_t maxTextures);
// Debug text: the look of a shield / munition (debug `hitlook`).
std::string Describe(const Look* l);

// What the hit looks cost (debug `hitlook cost`, audit 303_): per piece the calls, the wall time and the calling thread's
// own cycles (QueryThreadCycleTime: only while that thread ran, so a loaded PC lengthens the wall time, not these), the
// total and the worst call. The one-time pieces are always counted, on the game's thread only (the worker's whole job
// is one line of its own); the shield cue's per-frame ones (kCueUpdate, kCueRender) only once a test asked (`hitlook
// cost` arms them).
enum CostPiece
{
    kLoad,      // the tables (Load: effects.ini, the FX files, st_equip, weapon_equip, ships, fuses)
    kBuild,     // a look built (its .ale parsed when not yet)
    kParseAle,  // an .ale file parsed (inside kBuild)
    kTexture,   // a layer's texture read from its libraries and decoded (Texture)
    kCueImage,  // the shield cue's image for a layer: Texture + the device texture (inside kCueRender)
    kCueUpdate, // the shield cue's frame (armed)
    kCueRender, // the shield cue's draw, under the HUD (armed)
    kCostPieces
};
class CostProbe // times its scope into a piece
{
  public:
    explicit CostProbe(CostPiece piece, bool always = true);
    ~CostProbe();
    CostProbe(const CostProbe&) = delete;
    CostProbe& operator=(const CostProbe&) = delete;

  private:
    int piece_;
    LARGE_INTEGER t0_;
    ULONG64 c0_;
};
bool CostArmed();
std::string CostText(bool reset); // one line a piece; arms the per-frame pieces
} // namespace hitlook
