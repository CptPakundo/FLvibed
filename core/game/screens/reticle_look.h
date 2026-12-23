// The holographic reticle's looks (GitHub 86), resolved from the game's DATA: per band (the shield, the hull) its hit
// effects tier by tier, their colours, curves and pattern pictures; the damage stages' fires; the engine's and the
// thruster's effects as meters; per gun its colour and streak picture; per launcher its colour; and for every item that
// falls back, which link of its chain was missing. Every chain starts at the flown ship's archetype and its mounted
// equipment and follows the game's own keys through freelancer.ini's [Data] files (docs\game\combat.md "Hit effects"),
// so a mod's files are read the same way; no nickname or file name of any install is written here.
// Pure: no game, no device, no clock, no global state, and no file opened - the caller hands the files in through `Files`
// (one install, or a mod's folder over the base game's), so the bench, the unit tests and the offline run
// (tools\research\reticle_looks.cpp) resolve from any DATA folder. Meant for a worker thread: everything it reads or keeps is in
// the caller's `Data`, `Cache` and the returned `Look` (one thread at a time per Cache).
#pragma once
#include "../alefx.h"
#include "motif_trace.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reticlelook
{
// The files of an install, by their path under its folder ("EXE\\freelancer.ini", "DATA\\FX\\effects.ini"). False when
// there is no such file (or it cannot be read). The resolver asks for nothing else and opens nothing itself.
struct Files
{
    virtual ~Files() = default;
    virtual bool Read(const std::string& installPath, std::vector<uint8_t>& out) const = 0;
    // A part: `n` bytes at `at` into `out` (fewer at the file's end), and its size into `size` when asked (utf::Source: one
    // texture of an 82 MB library). This form reads the whole file each time; the game's (installfiles.h) seeks
    virtual bool ReadPart(const std::string& installPath, uint64_t at, size_t n, std::vector<uint8_t>& out, uint64_t* size) const
    {
        std::vector<uint8_t> all;
        if (!Read(installPath, all))
            return false;
        if (size)
            *size = all.size();
        const size_t from = static_cast<size_t>(std::min<uint64_t>(at, all.size()));
        out.assign(all.begin() + static_cast<std::ptrdiff_t>(from), all.begin() + static_cast<std::ptrdiff_t>(from + std::min(n, all.size() - from)));
        return true;
    }
};

// Why an item has no look of its own. Every value names the first link of the chain that was missing.
enum class Why : uint8_t
{
    None = 0,          // resolved
    NoData,            // the install's EXE\freelancer.ini is missing or names no [Data] files
    NoItem,            // nothing of this kind is mounted (the key names none)
    NotInData,         // the archetype is in none of the [Data] files of its kind
    NoEffectNamed,     // the item names no effect (e.g. an [Engine] with neither flame_effect nor trail_effect_player)
    NoEffectEntry,     // the named effect is no [Effect] of the [Data] effects files
    NoVisEffect,       // the [Effect]'s vis_effect is no [VisEffect] (or names no alchemy file)
    NoAleFile,         // the [VisEffect]'s .ale file is missing or holds no effect libraries
    AleUnreadable,     // the .ale's libraries do not read as the format says (alefx::Parse)
    NoCrcTable,        // EXE\alchemy.dll is missing or holds no name-hash table (FindCrcTable)
    NoEffectInAle,     // no effect of the .ale matches the [VisEffect]'s effect_crc or its name
    NothingAlight,     // the effect gives no light at the state the meter shows (alefx::Derive)
    NoTexture,         // none of the effect's appearances names a texture
    TextureUnreadable, // the texture is in none of the [VisEffect]'s libraries, or is not an uncompressed TGA (MIP0) or a DDS (MIPS)
    NoStages,          // the ship has no damage fuse whose effects read
};
const char* WhyName(Why w);

// A picture (an effect's texture, its first frame or the frame `at` through its flipbook) as top-down 0xAARRGGBB pixels.
struct Tile
{
    std::string key; // "<texture>|<library>[@at]": the same picture is kept once per Look
    std::string tex, lib;
    float at = 0;
    int w = 0, h = 0;
    std::vector<uint32_t> argb;
    float light = 0; // how much of its square it lights: the mean of (brightest channel x alpha), 0..1
    uint32_t rgb = 0xFFFFFF; // its own colour: its texels' mean, each weighed by its light squared (the bright parts are what is seen)
    motiftrace::Trace trace; // its pattern as shapes (motif_trace.h: the arch's dressed motifs draw these, crisp at any size)
};

// One appearance of an effect: what the game draws for its particles (alefx::Node) and how many live at once.
struct Layer
{
    std::string name, tex;          // Node_Name, BasicApp_TexName
    bool additive = true;           // destination blend ONE: its light is added (else alpha blended)
    alefx::Anim color, alpha, size; // over a particle's life 0..1 (size in metres)
    float life = 0;                 // a particle's lifespan, s (its emitters' Emitter_InitLifeSpan; else Node_LifeSpan, at most 3)
    int count = 1;                  // particles at the start (its emitters' Emitter_InitialParticles, at least 1)
    float rate = 0;                 // particles a second (its emitters' Emitter_Frequency)
};

// An [Effect] read down to its appearances.
struct Effect
{
    std::string nick, vis, file; // the [Effect], its [VisEffect], its .ale (DATA-relative)
    std::vector<std::string> libs;
    std::vector<Layer> layers;
    Why why = Why::None;
    std::string detail; // the missing link's own name
    bool ok() const { return why == Why::None && !layers.empty(); }
};

// The fallbacks the builder draws instead, named here so every item's report says what stands in its place.
inline constexpr const char* kPlainShield = "plain band in HUD 2's shield colour";
inline constexpr const char* kPlainHull = "plain band in HUD 2's hull colour";
inline constexpr const char* kPlainMeter = "HUD 2's own meter colour and motion";
inline constexpr const char* kPlainGun = "HUD 2's power colour, no streaks";            // the weapon energy's place
inline constexpr const char* kPlainLauncher = "the launch flash in HUD 2's power colour";
inline constexpr const char* kNoFire = "no fire on the hull band";                      // no damage stage

// A band of the arch: the shield (the mounted generator's shield_hit_effects) or the hull (the ship's surface_hit_effects).
struct Band
{
    bool ok = false;
    Why why = Why::NoItem;
    std::string detail;
    const char* fallback = nullptr; // what stands in when !ok
    std::string item;               // the generator's / the ship's nickname
    float capacity = 0;             // max_capacity / hit_pts: a hit's share of the band
    struct Tier
    {
        float damage = 0; // the hit's damage from which the game picks this tier
        Effect fx;
    };
    std::vector<Tier> tiers; // ascending damage, every tier the data names (those that do not read carry their why)
    int look = -1;           // the tier whose effect gives the band's look: the lowest that reads
    int pattern = -1;        // that effect's layer with the largest particles: the pattern
    float sizeMax = 1;       // that layer's largest size, metres
    uint32_t tone = 0;       // the effect's light 0.6 through a particle's life, its brightest channel at full
    int tile = -1;           // the pattern's picture (Look::tiles)
};

// A damage stage: a non-death fuse of the ship that the game lights when the hull falls below its hit points.
struct Stage
{
    std::string fuse;
    float hitPts = 0, share = 0;     // lit below hitPts, share = hitPts / the ship's hit_pts
    std::vector<std::string> effects; // its [start_effect] effects
    bool ok = false;
    Why why = Why::None;
    std::string detail;
    std::string layer, tex;      // the layer of its effects that gives the most light half through its life
    uint32_t tone = 0;           // that light's colour
    int tileFirst = -1, tileAt = -1; // its picture's first frame, and the frame kFireAt through it
    float lightFirst = -1, lightAt = -1;
};
constexpr float kFireAt = 0.4f; // a damage fire's picture: the frame this far through its flipbook

// A meter in its effect's colours and motion: the engine's cruise (a = the cruise charge, b = cruise), its flame (a = full
// throttle) or the thruster's particles (a = burning). The player's engine shows two effects (the retail exe, FUN_00528980
// from FCliEngineEquipFx's constructor, decompiled 5 Dec 2026, not seen in game): its flame_effect always, and in the cruise
// slot its trail_effect_player only - never trail_effect, the other ships' trail (Librelancer's fallback to it, Engine.cs
// 296-299, is not the exe's). So the cruise reads trail_effect_player, else (none named) the flame the player then sees
// alone; the flame reads flame_effect. `source`: the item's key the effect came from.
struct Meter
{
    bool ok = false;
    Why why = Why::NoItem;
    std::string detail;
    const char* fallback = nullptr;
    std::string item, effect, file, source;
    float sparamA = 0, sparamB = 0; // the states the effect is read at (the game's sparam)
    alefx::MeterFx a, b;
    std::string layer; // the pattern: the appearance that gives the most light at state a, else the largest
    int tile = -1;
    // the appearance that gives the most light at state b when it is another one (the engine's cruise fire: a stock trail's
    // top at the charge is its charge glow, in cruise its cruise fire), its picture; "" and -1: the same as state a's
    std::string layerB;
    int tileB = -1;
};

// A gun on the weapon energy's band: what it draws and how its shots look.
struct Gun
{
    uint32_t arch = 0;
    std::string item;
    float draw = 0; // energy a second while it fires (power_usage / refire_delay)
    bool ok = false;
    Why why = Why::NotInData;
    std::string detail;
    const char* fallback = nullptr;
    std::string from, effect; // which of its effects gave the look ("bolt", "flash", "impact"; "+beam": the colour)
    uint32_t tone = 0;
    int tile = -1;
};

// A launcher that takes no weapon energy (a missile launcher, a mine or countermeasure dropper): its launch flash's colour.
struct Launcher
{
    uint32_t arch = 0;
    std::string item, kind;
    bool ok = false;
    Why why = Why::NotInData;
    std::string detail;
    const char* fallback = nullptr;
    std::string from, effect;
    uint32_t tone = 0;
};

// What the looks are resolved for: the flown ship and its mounted equipment (archetype ids, flhash::CreateId of the
// nicknames). A changed key is a new resolve; the same key gives the same Look.
struct Key
{
    uint32_t ship = 0, shield = 0, engine = 0, thruster = 0;
    std::vector<uint32_t> weapons; // the guns and launchers, in the ship's order
    bool operator==(const Key& o) const
    {
        return ship == o.ship && shield == o.shield && engine == o.engine && thruster == o.thruster && weapons == o.weapons;
    }
    bool operator!=(const Key& o) const { return !(*this == o); }
};

struct Look
{
    Key key;
    Band shield, hull;
    std::vector<Stage> stages; // from the first to light (highest hit points)
    Why stagesWhy = Why::NoItem;
    Meter engine, thruster;
    Meter flame; // the engine's flame_effect at full throttle (sparam MAX_ENGINE_FX_THROTTLE)
    std::vector<Gun> guns;
    std::vector<Launcher> launchers;
    std::vector<Tile> tiles;
    float maxFxThrottle = 0;
    std::string maxFxFrom;
};

// ---------------------------------------------------------------- the install's tables
// The [Data] files' entries every chain needs, read once per install (the whole table read).
struct Data
{
    Why why = Why::NoData;
    std::string detail;
    struct Tier
    {
        float damage;
        std::string effect;
    };
    struct Item
    {
        std::string nick, kind; // kind: the section's type ("engine", "thruster", "shieldgenerator", "gun", "minedropper", ...)
        std::string effect;     // trail_effect_player / particles / projectile_archetype
        std::string flame;      // an engine's flame_effect
        std::string flash;      // a gun's flash_particle_name
        float power = 0, refire = 0, capacity = 0;
        int idsName = 0;
        std::vector<Tier> tiers; // a shield's shield_hit_effects
    };
    struct Ammo
    {
        std::string bolt, impact; // const_effect, munition_hit_effect
    };
    struct Ship
    {
        std::string nick;
        float hitPts = 0;
        int idsName = 0;
        std::vector<Tier> tiers; // surface_hit_effects (the first effect of each tier)
        struct Fuse
        {
            std::string name;
            float hitPts;
        };
        std::vector<Fuse> fuses;
    };
    struct Vis
    {
        std::string file;
        uint32_t crc = 0;
        std::vector<std::string> libs;
    };
    std::map<uint32_t, Item> items;                       // equipment by archetype id
    std::map<std::string, Ammo> ammo;                      // munitions, mines, countermeasures by nickname (lower case)
    std::map<uint32_t, Ship> ships;                        // by archetype id
    std::map<uint32_t, Ship> solars;                       // ... and the stations', [Solar]: their hit effects alone (no fuses)
    std::map<std::string, std::vector<std::string>> fuses; // non-death fuse -> its start effects
    std::map<std::string, std::string> effects, beams;     // [Effect] -> vis_effect / vis_beam
    std::map<std::string, uint32_t> beamTone;              // [BeamSpear] / [BeamBolt] -> its most coloured colour
    std::map<std::string, Vis> vis;                        // [VisEffect]
    uint32_t crc[256] = {};
    bool haveCrc = false;
    std::string crcFrom;
    float maxFxThrottle = 0.9f;
    std::string maxFxFrom;
    int files = 0, filesMissing = 0;
};

// What the caller knows better than the files: the game's own MAX_ENGINE_FX_THROTTLE as the running Common.dll holds it
// (> 0 and < 1; else the install's Common.dll file is read, else the default with its provenance).
struct Inputs
{
    float maxFxThrottle = -1;
    std::string maxFxFrom;
};

// Reads the install's tables. False (Data::why NoData) when EXE\freelancer.ini is missing or lists no [Data] file.
bool ReadData(const Files& files, const Inputs& in, Data& out);

// The parsed .ale files and texture libraries a resolve reads, kept between resolves of one install (owned by one thread).
struct Cache
{
    struct AleFile
    {
        bool read = false, ok = false;
        Why why = Why::None;
        alefx::Ale ale;
    };
    std::map<std::string, AleFile> ales;
    struct Lib
    {
        bool ok = false;
        std::vector<std::pair<std::string, std::vector<uint8_t>>> leaves; // lower-case path, data
    };
    std::map<std::string, Lib> libs;
};

// The looks for `key`. `rules`: the identity colours and readability limits the meters' colours are held to (alefx::Rules;
// limits 0: the effects' own colours). Never fails: an item that does not resolve carries its why and its fallback.
Look Resolve(const Data& data, const Files& files, const Key& key, const alefx::Rules& rules, Cache& cache);
// Its two bands alone, by the same chains: the shield of the generator `key.shield`, the hull of the ship (or the station) `key.ship`
// - what a bar of another ship wears (modules\hud\src\h2\h2_barlook.h); no damage stages, no engine
Look ResolveBands(const Data& data, const Files& files, const Key& key, Cache& cache);
// The hit effects an archetype's band is resolved from, as one text (two with the same text have the same look: a picture is read and
// traced once for all of them), and its nickname in `item`; "": the data names no such archetype, or no effect of it
std::string BandEffects(const Data& data, bool hull, uint32_t arch, std::string& item);
// One more picture for `look`: texture `tex` of the library `lib` (DATA-relative, "fx\missleeffect.txm"), its first frame,
// appended to look.tiles (traced as every tile is); its index, or -1 with `why` (not in that library, or unreadable). For
// a dress naming another of the install's pictures for a motif (modules\hud\src\arch_dress.h Motif::drawTex).
int TileFrom(const Files& files, const std::string& lib, const std::string& tex, Cache& cache, Look& look, std::string& why);

// Every field of a Look as text, one item a line (the offline run's report, the test verb's, and a written-down form).
std::string Text(const Look& look);
// A picture's fingerprint: the project's FNV-1a 64 (render::Fnv's basis) of its width and height (two 32-bit integers)
// then its pixels as they are in memory, 16 hex digits - a display list's `pictures` print (hud2_kit_fldl.h PictureTexture).
std::string TilePrint(const Tile& tile);
// A Look's fingerprint (a record's render.look_print, hud2_state_io.h): the same FNV-1a 64 of Text without the engine fx
// throttle's provenance (the running game's value or the install's file: what was read, never where from), then each
// picture's key and TilePrint a line; 16 hex digits. So the bench's resolve from an install equals the game's, pixels too.
std::string Print(const Look& look);

// ---------------------------------------------------------------- pure helpers (bytes in)
// alchemy.dll's name-hash table in the file's bytes: 256 words with t[0] = 0, t[128] = 0xEDB88320 and t[i ^ j] =
// t[i] ^ t[j] (a CRC table; tools\research\aledump.js finds it the same way). Its offset, or -1.
long FindCrcTable(const std::vector<uint8_t>& dll, uint32_t out[256]);
// A 32-bit DLL's exported variable `name` read as a float from the file's bytes (its export table, its section's raw data).
bool ReadExportFloat(const std::vector<uint8_t>& dll, const char* name, float& out);
// The decorated name of EngineEquipConsts::MAX_ENGINE_FX_THROTTLE in Common.dll.
inline constexpr const char* kMaxFxExport = "?MAX_ENGINE_FX_THROTTLE@EngineEquipConsts@@3MA";
} // namespace reticlelook
