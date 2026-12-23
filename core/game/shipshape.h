// The one reader of a model file: an archetype (a ship, a solar - station, weapons platform ... -, a mine) -> its DA_archetype
// in the [Data] files of its kind -> the file's UTF leaves -> every part's Level0 mesh and the part's own wire lines, placed
// by the model's Cmpnd\Cons joints, in the object's frame, metres (ModelOf, ReadModel). What is drawn of a model is made from
// that: the NPC icons and the own ship's picture (modules\hud\src\npcicons_rules.h), the threat sphere's shell (Shape: the
// model's box and its extreme vertex along each of kDirs fixed directions, its convex outline, sampled). No nickname or file
// name of any install is written here: a mod's model is read the same way (docs\game\input.md "NPC ship and rank icons" and
// "A model's file" hold the file layout).
// Pure, bytes in: no game, no device, no clock, no global state, no file opened. The caller hands the install's files in
// through reticlelook::Files (core\game\screens\reticle_look.h), so the game's look worker, the bench, the unit tests
// (tests\unit\shipshape_test.cpp) and the offline run (tools\research\ship_shapes.cpp) read the same way. Meant for a worker thread:
// everything it keeps is in the caller's Tables and the returned Model. Fails closed: a Model that is not ok names the
// first missing link of its chain (Why) and that link's own name (detail).
#pragma once
#include "meshdata.h" // (the meshes' and the wire lines' bytes; P3)
#include "screens/reticle_look.h"
#include "utf.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace shipshape
{
using reticlelook::Files;

// The directions the outline is sampled along: kDirs evenly over the sphere (a Fibonacci sphere), in the ship's frame
// (x right, y up, z back: the nose is -z). The threat sphere's planes are these same directions, so the reach along
// plane k is the support point k's own (dot(pts[k] - middle, Dir(k)): no other vertex reaches further).
inline constexpr int kDirs = 96;
inline void Dir(int k, float d[3])
{
    const float y = 1 - 2 * (k + 0.5f) / kDirs, r = std::sqrt(std::fmax(0.0f, 1 - y * y)), ph = k * 2.39996323f;
    d[0] = r * std::cos(ph), d[1] = y, d[2] = r * std::sin(ph);
}

// Why an archetype has no model. Every value names the first link of the chain that was missing.
enum class Why : uint8_t
{
    None = 0,    // resolved
    NoData,      // the install's EXE\freelancer.ini is missing or names no [Data] files of the kind
    NotInData,   // the archetype is no row of them
    NoModelLine, // its row has no DA_archetype
    NoFile,      // the DA_archetype's file is missing (or cannot be read)
    NotUtf,      // the file holds no UTF leaves
    NoMesh,      // no Level0 VMeshRef of the model names a VMeshData library of the file (a planet's or a sun's: none)
    NoVertices,  // the meshes give fewer than 4 vertices
    TooLarge,    // more than kMostTris or kMostPoints: none of it is kept
};
const char* WhyName(Why w);

// A model file as it is drawn at rest, in the object's frame (x right, y up, z back: a ship's nose is -z), metres.
struct Part
{
    std::string object;             // the part's name in the file (Cmpnd "Object name"; "root" when the file is one part)
    size_t tri0 = 0, tri1 = 0;      // its run in Model::tris
    size_t wire0 = 0, wire1 = 0;    // and in Model::wire
    bool read = false;              // its Level0 mesh was read
    int parent = -1;                // the part it hangs on (its joint's), in Model::parts; -1: the root, or none in the file
    // its own frame in the object's, at rest (its points above are placed by it already)
    P3 at;
    float turn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // by rows, for column vectors
};
// A place on the model where something is mounted (the file's Hardpoints, fixed and moving, at rest): its frame in the object's
struct Mount
{
    uint32_t name = 0; // flhash::CreateId of its name (HpWeapon01)
    int part = 0;      // the part it stands on
    P3 at;
    float turn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // by rows, for column vectors
};
// A model over either is refused, its stand-in is drawn: a small file can name one mesh of 65,535 vertices over and over. The
// largest of the four installs read: 11,561 triangles (Frontierspace), 17,276 points (HD Edition too).
inline constexpr size_t kMostTris = 400000, kMostPoints = 400000;
// A ship's engine: where the game starts its flame (Freelancer.exe 0x447D70: the hardpoints HpEngine01 .. 0<n>, n the row's
// num_exhaust_nozzles; one the file lacks is passed over)
struct Engine
{
    int n = 0;      // its number
    P3 at;          // in the object's frame
    float size = 0; // how wide it is (m), DERIVED: the smaller side of its own part's hindmost tenth, at most the way to the next
                    // engine; 0: its part has no points
};
struct Model
{
    Why why = Why::NoData;
    std::string detail;             // the missing link's own name (the nickname, the file)
    std::string nick, file, type;   // its row's nickname, "DATA\<DA_archetype>", its `type` word (FIGHTER, STATION ...)
    std::vector<P3> points;         // the Level0 meshes' vertices
    std::vector<uint32_t> tris;     // three points a triangle
    std::vector<P3> wirePoints;     // the wire lines' vertices (asked for: Lines::Too)
    std::vector<uint32_t> wire;     // two a line; empty: the file has none
    std::vector<Mount> mounts;      // (asked for: Lines::Too)
    uint32_t child = 0;             // its row's HP_child: the Mount it hangs by on another (an equipment's), 0 none
    std::vector<Part> parts;
    std::vector<Engine> engines;    // ReadModel: every one the file has; ModelOf: those the row counts (a solar: none)
    int strideOther = 0;           // vertex libraries whose declared format (FVF) gives another stride than their size does
    bool ok() const { return why == Why::None; }
};

// The outline, in the ship's frame, metres.
struct Shape
{
    Why why = Why::NoData;
    std::string detail;            // as Model's
    std::string nick, model;       // the row's nickname, the model as "DATA\<DA_archetype>"
    float lo[3] = {}, hi[3] = {};  // the model's box
    float pts[kDirs][3] = {};      // the model's extreme vertex along Dir(k)
    size_t verts = 0;              // the vertices read
    int parts = 0, partsRead = 0;  // the model's parts, those whose Level0 mesh was read
    int strideOther = 0;           // as Model's
    bool ok() const { return why == Why::None; }
    void Middle(float c[3]) const
    {
        for (int i = 0; i < 3; ++i)
            c[i] = (lo[i] + hi[i]) / 2;
    }
};

// What an archetype's id is of. An id alone does not say (one nickname may stand in two kinds' files: `depot` is a ship and a
// solar of the game's own), so every read names the kind beside it: there is no default.
enum class Kind : uint8_t
{
    Ship,  // [Data] ships, [Ship]
    Solar, // [Data] solar, [Solar]: stations, weapons platforms, depots, gates, satellites ...
    Mine,  // [Data] equipment, [Mine]
    Mounted, // [Data] equipment, every section's rows that name a model: what hangs on a ship or a solar (guns, pods, whole annexes)
};
inline constexpr int kKinds = 4;
// The install's rows of one kind: archetype id (the nickname's CreateID) -> nickname and model, read once per install.
struct Table
{
    Why why = Why::NoData;
    std::string detail;
    struct Row
    {
        std::string nick, model; // model "" = the row names no DA_archetype
        std::string type;        // its `type` word as written (FIGHTER, FREIGHTER, STATION ...)
        int nozzles = 0;         // num_exhaust_nozzles: how many of its file's engines burn
        uint32_t child = 0;      // Model::child
    };
    std::map<uint32_t, Row> rows;
    int files = 0, filesMissing = 0, duplicates = 0; // the kind's [Data] files read, missing; nicknames met again (the first kept)
};

// The install's tables, each kind's read when it is first asked (the caller's to keep, on one thread); kinds of the same [Data]
// key (the mines, the mounted things) by one reading of its files
struct Tables
{
    Table of[kKinds];
    bool read[kKinds] = {}; // it is whole (not read at all: its why says so, and each model's)
    struct Reading
    {
        std::vector<std::string> files;
        size_t at = 0; // the next of them
    };
    std::map<std::string, Reading> now; // by [Data] key: begun, not whole (TableStep)
};
// One step of reading a kind's: freelancer.ini, or one of the files it names. True: the kind's table is whole
bool TableStep(Tables& tables, const Files& files, Kind kind);
const Table& TableOf(Tables& tables, const Files& files, Kind kind); // ... all its steps
// One kind's alone. False (Table::why NoData) when there is none to read.
bool ReadTable(const Files& files, Table& out, Kind kind);

// What is read beside the triangles: nothing, or the file's own wire lines and its mounts too
enum class Lines : uint8_t
{
    None,
    Too,
};
// The model of the ship, solar, mine or mounted equipment `arch`: THE call of whoever draws one.
Model ModelOf(Tables& tables, const Files& files, Kind kind, uint32_t arch, Lines lines);
// The chain from one kind's table on.
Model ModelOf(const Table& table, const Files& files, uint32_t arch, Lines lines);
// The model in a file's UTF leaves (a .cmp or a .3db): why NoMesh / NoVertices when they give none.
Model ReadModel(const std::vector<utf::Leaf>& leaves, Lines lines);

// The outline of a model; of archetype `arch`; of a model file's leaves.
Shape OutlineOf(const Model& m);
Shape Resolve(const Table& table, const Files& files, uint32_t arch);
Shape FromLeaves(const std::vector<utf::Leaf>& leaves);

// One line: the nickname, the model, the vertices, the box and its middle; or the missing link.
std::string Text(const Shape& s);
} // namespace shipshape
