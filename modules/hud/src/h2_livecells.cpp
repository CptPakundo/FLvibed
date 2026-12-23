// The live ships' pictures (h2_livecells.h).
#include "h2_livecells.h"

#include "clock.h"
#include "common.h"
#include "flexe.h"
#include "game/fl.h"
#include "game/flhash.h"
#include "game/prof.h"
#include "game/render.h"
#include "game/render_picture.h"
#include "game/space.h"
#include "game/world_objects.h"
#include "h2/h2_life.h"
#include "h2_pics.h"
#include "h2_shipcopy.h"
#include "log.h"
#include "modelslot.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <sstream>
#include <vector>

namespace h2live
{
namespace
{
// Every guard here catches any fault, as the model slot's (modelslot.h, the one way to draw an engine model): a read that faults
// fails its cell (tried again after a second); a fault in the draw's set-up, its flush or the game's states put back stops the
// live ships until a reload (Broken), since what the engine was left with is not known.

// ---- the engine's objects (docs\game\bases.md "A live object's model drawn again")
// Engine (DALib::Engine, EngBase.dll IEngine): the calls by their slots, all stdcall with the interface first; an instance -1 is none
enum EngineSlot : int
{
    kInstanceName = 26,   // ({const char* text, u32 crc}* out, instance): a part's name in its model's file; none for a model's root
    kInstanceExtent = 34, // (instance, 0, float* radius, float centre[4])
    kInstancePlace = 40,  // (instance): its transform in the world now, 9 by rows and its place
    kRelated = 54,        // (parent, 1, the last one or -1): its next child
};
constexpr int kNone = -1;
constexpr int kMostInstances = 512; // of one object (a battleship with its turrets: under 200)
// the renderer's draw (Renderer vt[0x1C]): (camera, instance, factor on the distance its level is picked by, flags, 0, 0)
constexpr unsigned kDraw = 0x300, kByDistance = 0x008, kAsLastDrawn = 0x080, kNoChildren = 0x2000;
constexpr int kEquipInstance = 0x84 / 4; // CEquip's own call (thiscall): its engine instance, -1 none

struct Engine
{
    modelslot::Engine m;                                // the interfaces and the batcher (the one way to draw)
    int(__thiscall* instanceOf)(const void*) = nullptr; // EngineObject::get_index (Common.dll)
    bool Read()
    {
        static const auto of = [] {
            HMODULE h = GetModuleHandleA("common.dll");
            return h ? reinterpret_cast<decltype(instanceOf)>(GetProcAddress(h, "?get_index@EngineObject@@QBEJXZ")) : nullptr;
        }();
        if (!exe::DrawColorized.ok() || !of || !modelslot::EngineNow(m) || !m.batch)
            return false;
        instanceOf = of;
        return true;
    }
};

struct Pose // the world's: by rows, and the place
{
    float r[9], p[3];
};
// a small read each, guarded: false, the object is not what it was
bool RootOf(const Engine& e, const void* obj, int& inst)
{
    __try
    {
        inst = e.instanceOf(obj);
        return inst != kNone;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool ArchOf(const void* obj, u32& arch)
{
    __try
    {
        const space::Accessors& a = space::Acc();
        const void* root = a.getArchetype && a.rootId ? a.getArchetype(obj) : nullptr;
        arch = root ? a.rootId(root) : 0;
        return arch != 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool ExtentOf(const Engine& e, int inst, float& radius, float centre[3])
{
    __try
    {
        float c[4] = {};
        VCall<int>(e.m.engine,kInstanceExtent, inst, 0, &radius, c);
        memcpy(centre, c, 12);
        return radius > 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool NextChild(const Engine& e, int parent, int& child)
{
    __try
    {
        child = VCall<int>(e.m.engine,kRelated, parent, 1, child);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool NameOf(const Engine& e, int inst, char (&out)[64])
{
    __try
    {
        struct
        {
            const char* text;
            unsigned long crc;
        } n = {};
        VCall<void*>(e.m.engine,kInstanceName, static_cast<void*>(&n), inst);
        strncpy_s(out, n.text && *n.text ? n.text : "root", _TRUNCATE);
        for (char& c : out)
            c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool PosesOf(const Engine& e, const int* inst, size_t n, Pose* out)
{
    __try
    {
        for (size_t i = 0; i < n; ++i)
        {
            const float* m = VCall<const float*>(e.m.engine,kInstancePlace, inst[i]);
            if (!m)
                return false;
            memcpy(&out[i], m, sizeof(Pose));
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
struct Mounted
{
    int inst = kNone;
    u32 arch = 0, place = 0;
    bool gun = false;
};
int NextMounted(space::EquipWalk& w, Mounted& m) // 1 one, 0 the end, -1 a fault
{
    __try
    {
        void* e = w.Next();
        if (!e)
            return 0;
        const space::Accessors& a = space::Acc();
        const uintptr_t at = reinterpret_cast<uintptr_t>(e);
        const void* arch = a.equipArch(e);
        const char* place = Mem<const char*>(at + space::kExternalHardpoint);
        m.inst = reinterpret_cast<int(__thiscall*)(void*)>((*static_cast<void***>(e))[kEquipInstance])(e);
        m.arch = arch ? a.rootId(arch) : 0, m.place = place ? flhash::CreateId(place) : 0;
        m.gun = arch && (a.equipType(e) & space::kEquipClassGun) && !Mem<u8>(reinterpret_cast<uintptr_t>(arch) + space::kGunAutoTurret) && Mem<u8>(at + space::kEquipActive);
        return 1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}

// ---- A SHIP AS ITS CELL KEEPS IT: its instances and what each is. Read again when the instances are others, and once a second
constexpr double kReadAgain = 1;
struct Node
{
    int parent = -1;           // in the list
    int mount = h2::kLineOutline; // WirePiece::mount
    shipshape::Kind kind = shipshape::Kind::Ship;
    u32 arch = 0, place = 0;   // whose model it is a part of; (a thing mounted) where it hangs
    float size = 0;            // a thing mounted: its radius (m), its parts' too; 0 the hull's
    std::string name;          // the part's, in that model
    std::shared_ptr<const h2::ShipLines> lines;
    int part = -1;             // ... in them
};
struct Kept
{
    u32 id = 0, arch = 0;
    shipshape::Kind kind = shipshape::Kind::Ship;
    std::vector<int> inst;
    std::vector<Node> node;
    float radius = 0, centre[3] = {}, reach = 0; // the engine's bounds; the farthest end of a line from their middle
    double at = -1e9;
    bool whole = false; // every model's lines are here
    double waits = 0;   // ... since when they are not
    float most = 0;     // the farthest it has reached since it is kept, as the ship `mostOf`
    u32 mostOf = 0;
    std::unique_ptr<h2shipcopy::Copy> copy; // the own ship's while docked: there is no object of it in space
};
std::map<uint32_t, Kept> g_kept; // by ShipCell::serial

struct State
{
    h2::ShipCells cells;
    renderpicture::Picture pic;
    renderpicture::Sheet sheet;
    uint32_t sheetMade = 0;
    alignas(16) unsigned char camera[0x100]; // the engine's camera object (its ctor 0x40F150 writes 0xC4 bytes)
    modelslot::Lamps lamps;                  // and its lights: the engine's list holds them by address (Shutdown)
    bool camReady = false;
    const char* broken = nullptr; // what stopped them until a reload (Broken)
    double sheetFailed = -1e9, askedAt = -1e9; // when the sheet's make last failed; when a cell was last there
    size_t firstNow = 0;                       // ships' first pictures made in this frame (Status)
    std::vector<h2::ShipCells::Due> due;
    std::vector<h2::ShipCells::Box> clear;
    std::vector<h2::WireVtx> lines;
    std::vector<h2::WirePiece> pieces;
    std::vector<h2::PassVtx> quads;
    std::vector<Pose> poses;
    // what it cost, for Status
    struct Sum // since the module's start
    {
        double read = 0, ships = 0, lines = 0, lay = 0; // us
        size_t made = 0, lined = 0, some = 0;           // pictures, lines, frames that made any
        double worst = 0, of[4] = {};                   // its longest frame, and what of it each of the four took
        bool worstMade = false;                         // ... it made textures (the surfaces, the sheet, the soft ones; a give-back returns before the cost is taken)
        size_t worstFirst = 0;                          // ... and so many ships' first pictures (the engine may load their textures then)
        size_t making = 0;                              // frames that made any
    } sum;
    float frame[240] = {}; // each of the last frames', with none made too
    unsigned frames = 0;
    unsigned faults = 0;
    std::vector<const char*> said; // the reasons logged
    bool saidDevice = false, saidSymbols = false;
    std::string why;
} g;

void Lost() { renderpicture::Release(g.pic), renderpicture::Release(g.sheet); }
// what of its textures there are: another number when one was made (Status: a frame that made them)
uint32_t Textures() { return g.pic.made + g.sheet.made + (g.pic.soft[0] ? 1u << 20 : 0u) + (g.pic.soft[1] ? 1u << 21 : 0u); }

// No live ships again until a reload: the engine faulted where what it was left with is not known (the slots' g_broken)
const char* Broken(const char* why)
{
    if (!g.broken)
        g.broken = why, Log("hud2 ships: stopped until a reload: %s", why);
    return why;
}

float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// the instances of one object, its root first, each one's parent before it
bool Tree(const Engine& e, int root, std::vector<int>& inst, std::vector<int>& parent)
{
    inst.assign(1, root), parent.assign(1, -1);
    for (size_t i = 0; i < inst.size(); ++i)
        for (int child = kNone;;)
        {
            if (!NextChild(e, inst[i], child))
                return false;
            if (child == kNone || inst.size() >= kMostInstances)
                break;
            inst.push_back(child), parent.push_back(static_cast<int>(i));
        }
    return true;
}
// `obj`: the object in space; null: our own models of the docked ship (Kept::copy), each a tree of its own, hung on the first
const char* ReadShip(const Engine& e, void* obj, shipshape::Kind kind, double t, Kept& k)
{
    static std::vector<int> inst, parent;
    int root = kNone;
    if (obj && !RootOf(e, obj, root))
        return "it has no instance of the engine's";
    if (!obj)
        root = k.copy->Things()[0].inst;
    if (!Tree(e, root, inst, parent))
        return "its instances do not read";
    if (!obj)
        for (size_t i = 1; i < k.copy->Things().size(); ++i)
        {
            static std::vector<int> of, on;
            if (!Tree(e, k.copy->Things()[i].inst, of, on))
                return "its instances do not read";
            const int first = static_cast<int>(inst.size());
            for (size_t j = 0; j < of.size(); ++j)
                inst.push_back(of[j]), parent.push_back(on[j] < 0 ? 0 : first + on[j]);
        }
    if (inst == k.inst && std::fabs(t - k.at) < kReadAgain)
        return nullptr;
    const bool other = inst != k.inst;
    k.kind = kind, k.at = t;
    if (!obj)
        k.arch = k.copy->Things()[0].arch;
    if ((obj && !ArchOf(obj, k.arch)) || !ExtentOf(e, root, k.radius, k.centre))
        return "its archetype or its bounds do not read";
    std::map<int, Mounted> gear;
    if (!obj)
        for (size_t i = 1; i < k.copy->Things().size(); ++i)
        {
            const h2shipcopy::Thing& m = k.copy->Things()[i];
            gear[m.inst] = {m.inst, m.arch, m.place, m.gun};
        }
    else if (space::Acc().CanWalk() && space::Acc().equipArch && space::Acc().equipType && space::Acc().rootId)
    {
        space::EquipWalk w(obj, space::kExternalClasses);
        for (int i = 0; i < space::kMostWalked; ++i)
        {
            Mounted m;
            const int got = NextMounted(w, m);
            if (got < 0)
                return "what is mounted on it does not read";
            if (!got)
                break;
            if (m.inst != kNone)
                gear[m.inst] = m;
        }
    }
    float middle[3]; // (of a mounted thing's bounds: not asked for)
    std::vector<Node> node(inst.size());
    for (size_t i = 0; i < inst.size(); ++i)
    {
        Node& n = node[i];
        n.parent = parent[i];
        const auto m = gear.find(inst[i]);
        if (m != gear.end())
            n.kind = shipshape::Kind::Mounted, n.arch = m->second.arch, n.place = m->second.place, n.mount = m->second.gun ? h2::kLineGun : h2::kLineMount, n.name = "root", (void)ExtentOf(e, inst[i], n.size, middle);
        else
        {
            char name[64] = {};
            if (!NameOf(e, inst[i], name))
                return "a part's name does not read";
            n.name = name;
            if (i)
            {
                const Node& on = node[static_cast<size_t>(n.parent)];
                n.kind = on.kind, n.arch = on.arch, n.place = on.place, n.mount = on.mount, n.size = on.size;
            }
            else
                n.kind = kind, n.arch = k.arch;
        }
    }
    if (!other && std::equal(node.begin(), node.end(), k.node.begin(), k.node.end(), [](const Node& a, const Node& b) { return a.arch == b.arch && a.name == b.name && a.mount == b.mount; }))
        return nullptr; // (as it was: its lines stay found)
    k.inst = inst, k.node = std::move(node), k.whole = false, k.waits = t;
    return nullptr;
}
// the lines of its models, as they come from the worker; then how far they reach
void FindLines(Kept& k)
{
    if (k.whole)
        return;
    k.whole = true;
    for (Node& n : k.node)
    {
        if (!n.lines && n.arch)
            n.lines = h2pics::Lines(n.kind, n.arch), k.whole = k.whole && n.lines;
        if (!n.lines || n.part >= 0)
            continue;
        const auto at = std::find(n.lines->part.begin(), n.lines->part.end(), n.name);
        if (at != n.lines->part.end())
            n.part = static_cast<int>(at - n.lines->part.begin());
    }
    k.reach = 0;
    const Pose& root = g.poses[0];
    float mid[3]; // the bounds' middle in the world
    for (int i = 0; i < 3; ++i)
        mid[i] = Dot(root.r + i * 3, k.centre) + root.p[i];
    if (k.whole)
        for (size_t i = 0; i < k.node.size(); ++i)
            if (const Node& n = k.node[i]; n.lines && n.part >= 0 && static_cast<size_t>(n.part) + 1 < n.lines->from.size())
                for (uint32_t l = n.lines->from[static_cast<size_t>(n.part)]; l < n.lines->from[static_cast<size_t>(n.part) + 1]; ++l)
                    for (const shipshape::P3* p : {&n.lines->lines[l].a, &n.lines->lines[l].b})
                    {
                        float d[3];
                        for (int r = 0; r < 3; ++r)
                            d[r] = Dot(g.poses[i].r + r * 3, p->v) + g.poses[i].p[r] - mid[r];
                        k.reach = std::max(k.reach, Dot(d, d));
                    }
    constexpr float kPastBounds = 1.2f; // (a ship's engine bounds fall short of its wings' tips by up to 1.4: modelslot_rules.h Distance)
    k.reach = k.reach > 0 ? std::min(std::sqrt(k.reach), 3 * k.radius) : kPastBounds * k.radius;
    if (k.whole) // (a ship that lost a wing keeps its size in the picture)
        k.reach = k.most = std::max(k.reach, k.mostOf == k.arch ? k.most : 0), k.mostOf = k.arch;
}

// A ship that stands still, framed by its own outline (ShipAsk::tall): the eye moved across its view (`m`: its axes as columns, by rows) until
// the outline's middle is the picture's; the tangent of half the angle that then just holds it across and within the band. 0: its lines
// are not all here, as the ball of its reach then
float FrameStill(const Kept& k, float tall, float dist, const float (&m)[9], float (&eye)[3])
{
    if (!k.whole)
        return 0;
    float least[2], most[2];
    auto seen = [&] {
        bool any = false;
        for (size_t i = 0; i < k.node.size(); ++i)
            if (const Node& n = k.node[i]; n.lines && n.part >= 0 && static_cast<size_t>(n.part) + 1 < n.lines->from.size())
                for (uint32_t l = n.lines->from[static_cast<size_t>(n.part)]; l < n.lines->from[static_cast<size_t>(n.part) + 1]; ++l)
                    for (const shipshape::P3* p : {&n.lines->lines[l].a, &n.lines->lines[l].b})
                    {
                        float to[3], at[3];
                        for (int r = 0; r < 3; ++r)
                            to[r] = Dot(g.poses[i].r + r * 3, p->v) + g.poses[i].p[r] - eye[r];
                        for (int c = 0; c < 3; ++c)
                            at[c] = m[c] * to[0] + m[3 + c] * to[1] + m[6 + c] * to[2];
                        const float away = std::max(0.05f * dist, -at[2]);
                        for (int c = 0; c < 2; ++c)
                        {
                            const float v = at[c] / away;
                            least[c] = any ? std::min(least[c], v) : v, most[c] = any ? std::max(most[c], v) : v;
                        }
                        any = true;
                    }
        return any;
    };
    for (int turn = 0; turn < 2; ++turn) // (moved so far, its nearer and farther ends stand a little elsewhere: once more)
    {
        if (!seen())
            return 0;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 2; ++c)
                eye[r] += m[r * 3 + c] * (least[c] + most[c]) / 2 * dist;
    }
    return seen() ? std::max({std::fabs(least[0]), std::fabs(most[0]), std::fabs(least[1]) / tall, std::fabs(most[1]) / tall}) : 0;
}

// how each node is drawn: what it has lost
h2::PartTone ToneOf(const Kept& k, size_t i, const h2::ShipAsk& a, const std::vector<h2::PartTone>& before)
{
    const Node& n = k.node[i];
    if (n.mount != h2::kLineOutline)
    {
        if (n.parent >= 0 && k.node[static_cast<size_t>(n.parent)].mount != h2::kLineOutline && k.node[static_cast<size_t>(n.parent)].place == n.place)
            return before[static_cast<size_t>(n.parent)]; // (a gun's barrel as the gun)
        for (const h2::TargetMount& m : a.mounts)
            if (m.place.v == n.place && m.arch.v == n.arch)
                return h2::ToneOf(m);
        return h2::PartTone();
    }
    for (const h2::TargetPart& p : a.parts)
        if (p.name.Has() && std::equal(p.name.v.begin(), p.name.v.end(), n.name.begin(), n.name.end(),
                                       [](wchar_t x, char y) { return (x >= L'A' && x <= L'Z' ? x + 32 : x) == static_cast<wchar_t>(static_cast<unsigned char>(y)); }))
            return h2::ToneOf(p.health, h2::kWireWhole);
    return h2::PartTone();
}

// ---- the draw
struct Shot
{
    float m[9], eye[3]; // the camera in the world: its axes (right, up, back) as columns, by rows; where it stands
    float nearZ, farZ, half; // the planes (m); half its angle (degrees)
    int rect[4];        // on the surface: left, top, right, bottom, inclusive
    unsigned char ambient;
    int lamps;
    float lampDir[h2::kMostLamps][3];
    unsigned char lampRgb[h2::kMostLamps][4];
    float coarse;       // 1: as near as it is; more: the level of a ship so many times farther
};
struct Wash
{
    int inst;
    unsigned char rgba[4];
};
static_assert(h2::kMostLamps <= modelslot::kMostLamps, "the look's lamps fit the engine's");
// The hurt parts once more in their colour (the game's Colorize material). Its sixth argument is a SCALE of the model: 1.0 is
// no scale (else a scaled identity, flags | 0x30); its level factor is always 1, so a coarse picture's wash takes the level its
// paint was just drawn at (flag 0x80, the own ship's draw uses it: not seen in game for a wash, docs\STOPGAPS.md) instead of picking one by
// distance (docs\game\bases.md "A live object's model drawn again")
static bool WashAll(const Wash* wash, size_t n, unsigned flags)
{
    __try
    {
        for (size_t i = 0; i < n; ++i)
            reinterpret_cast<int(__cdecl*)(void*, int, int, const unsigned char*, int, float, int, unsigned)>(exe::DrawColorized.get())(g.camera, wash[i].inst, 1, wash[i].rgba, 1, 1.0f, 1, flags);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
// The whole of `inst`, or of it those in `alone` only, by the engine's draw shared with the model slot (modelslot.h); null, or
// why not. What the renderer hands the batcher waits there: it is flushed on EVERY path once the draw began, or the game's next
// draw would show it with our camera into its own target
const char* DrawShip(const Engine& e, int inst, const Shot& s, const int* alone, size_t nAlone, const Wash* wash, size_t nWash)
{
    if (!g.camReady && !(g.camReady = modelslot::CameraMake(g.camera)))
        return Broken("the camera was not made");
    if (g.lamps.made < modelslot::kMostLamps && !modelslot::LampsMake(g.lamps))
        return Broken("the lamps were not made");
    float* c = reinterpret_cast<float*>(g.camera + 4);
    memcpy(c, s.m, 36), memcpy(c + 9, s.eye, 12), g.camera[0x34] = 1; // (its matrices are to be made again)
    bool set = true;
    for (int i = 0; set && i < s.lamps; ++i)
        set = modelslot::LampSet(g.lamps, i, s.lampDir[i], s.lampRgb[i]);
    set = set && modelslot::LampsOn(g.lamps, s.lamps, g.camera, s.ambient) && modelslot::CameraClip(g.camera, s.nearZ, s.farZ) &&
          modelslot::CameraAim(e.m, g.camera, s.rect, s.half, "livecells", false);
    if (!set)
        return Broken("the camera or the lamps faulted"); // (nothing drawn yet: nothing waits)
    const unsigned flags = s.coarse > 1 ? kDraw | kByDistance : kDraw;
    bool drew = nAlone || modelslot::RenderOne(e.m, g.camera, inst, s.coarse, flags);
    for (size_t i = 0; drew && i < nAlone; ++i)
        drew = modelslot::RenderOne(e.m, g.camera, alone[i], s.coarse, flags | kNoChildren);
    if (!modelslot::Flush(e.m))
        return Broken("the batcher's flush faulted");
    if (!drew)
        return "the engine's draw of it faulted";
    if (!nWash)
        return nullptr;
    const bool washed = WashAll(wash, nWash, (s.coarse > 1 ? kDraw | kAsLastDrawn : kDraw) | kNoChildren);
    if (!modelslot::Flush(e.m))
        return Broken("the batcher's flush faulted");
    return washed ? nullptr : "the wash of its hurt parts faulted";
}

unsigned char Byte(float v) { return static_cast<unsigned char>(std::max(0.0f, std::min(1.0f, v)) * 255 + 0.5f); }

// A ship's first picture waits for its lines, read off the game's thread: how far it reaches is told by them, so it would change its
// size in the picture as they come. So long at most (s); then it stands by the engine's bounds
constexpr double kLinesWait = 3;
constexpr char kNotYet[] = "its lines are being read";

// one cell's ship onto the surface, its lines into the lists; null, or why not
const char* MakeOne(const Engine& e, const h2::ShipLook& look, const h2::ShipCells::Due& d, double t)
{
    const long long begun = flclock::CostTicks();
    const h2::ShipAsk& a = d.cell->ask;
    const space::Api& api = space::GetApi();
    shipshape::Kind kind = shipshape::Kind::Ship;
    const bool own = a.use == h2::kCellOwn, docked = own && !space::InSpace();
    const u32 id = !own ? a.id : docked ? 0 : Mem<u32>(exe::PlayerShipId); // (kOwnShip stands for the player's ship, wherever it is)
    void* obj = api.find && id ? api.find(id, space::kClassShip) : nullptr;
    if (!obj && api.find && !own)
        obj = api.find(id, space::kClassSolar), kind = shipshape::Kind::Solar;
    if (!obj && !docked)
        return "it is not there";
    const struct Held // (the object held while we draw it)
    {
        void* obj;
        ~Held()
        {
            if (obj && space::GetApi().release)
                space::GetApi().release(obj, nullptr);
        }
    } held{obj};
    Kept& k = g_kept[d.cell->serial];
    k.id = id;
    if (!docked)
        k.copy.reset();
    else
    {
        if (!k.copy)
            k.copy = std::make_unique<h2shipcopy::Copy>();
        bool waits = false;
        if (const char* no = k.copy->Step(e.m, waits))
            return waits ? kNotYet : no;
    }
    if (const char* no = ReadShip(e, obj, kind, t, k))
        return no;
    g.poses.resize(k.inst.size());
    if (!PosesOf(e, k.inst.data(), k.inst.size(), g.poses.data()))
        return "its parts' places do not read";
    FindLines(k);
    if (!k.whole && std::fabs(t - k.waits) < kLinesWait)
        return kNotYet;

    // the camera: the asked eye's axes in the world, its distance, its angle wide enough for the margin round the picture
    Shot s;
    const Pose& root = g.poses[0];
    const float dist = std::max(1.05f, a.eye) * k.reach;
    auto world = [&](const float own[3], int r) { return Dot(root.r + r * 3, own); };
    for (int r = 0; r < 3; ++r)
    {
        for (int c = 0; c < 3; ++c)
            s.m[r * 3 + c] = world(a.turn + c * 3, r);
        s.eye[r] = world(k.centre, r) + root.p[r] + s.m[r * 3 + 2] * dist;
    }
    // (a ball of the reach's size seen from so near: its outline is wider than its middle's section)
    float half = a.half / std::sqrt(std::max(0.1f, dist * dist / (k.reach * k.reach) - 1));
    if (const float own = a.tall > 0 ? FrameStill(k, a.tall, dist, s.m, s.eye) : 0; own > 0)
        half = own;
    const float slope = half * static_cast<float>(d.cell->Side()) / static_cast<float>(a.px);
    s.half = std::atan(slope) * 57.2957795f;
    s.nearZ = std::max(0.02f * dist, dist - 1.5f * k.reach), s.farZ = dist + 1.5f * k.reach;
    s.rect[0] = d.x, s.rect[1] = d.y, s.rect[2] = d.x + d.side - 1, s.rect[3] = d.y + d.side - 1;
    s.ambient = Byte(look.ambient), s.lamps = static_cast<int>(std::min(look.lamps.size(), static_cast<size_t>(h2::kMostLamps)));
    s.coarse = a.use == h2::kCellMark ? look.coarse : 1;
    for (int i = 0; i < s.lamps; ++i)
    {
        const h2::CellLamp& l = look.lamps[static_cast<size_t>(i)];
        const float to[3] = {l.to.x, l.to.y, l.to.z};
        float v[3]; // in the picture's axes
        for (int r = 0; r < 3; ++r)
            v[r] = l.frame == h2::kLampShip ? Dot(a.lamp + r * 3, to) : to[r];
        const float n = std::sqrt(std::max(1e-12f, Dot(v, v)));
        for (int r = 0; r < 3; ++r)
            s.lampDir[i][r] = -Dot(s.m + r * 3, v) / n;
        const uint32_t rgb = l.rgb == h2::kSideRgb ? a.rgb : l.rgb;
        for (int c = 0; c < 3; ++c)
            s.lampRgb[i][c] = Byte(static_cast<float>(rgb >> (16 - 8 * c) & 0xFF) / 255 * l.light);
        s.lampRgb[i][3] = 255;
    }

    // its parts, and those that are hurt washed in their colour
    static std::vector<h2::PartTone> tone;
    static std::vector<Wash> wash;
    static std::vector<int> alone; // those large enough to be seen
    const float leastSize = look.least / (static_cast<float>(a.px) / g.cells.Scale() / 2) * k.reach;
    tone.clear(), wash.clear(), alone.clear(), g.pieces.clear();
    const float beat = h2::FlashShare(1, look.beatLow + (1 - look.beatLow) * (0.5f + 0.5f * std::sin(6.2831853f * static_cast<float>(std::fmod(t * look.beatHz, 1.0)))),
                                      a.fx); // (its dip at the flashes' share: steady with them off)
    for (size_t i = 0; i < k.node.size(); ++i)
    {
        const Node& n = k.node[i];
        tone.push_back(a.parts.empty() && a.mounts.empty() ? h2::PartTone() : ToneOf(k, i, a, tone));
        if (n.size > 0 && n.size < leastSize)
            continue;
        alone.push_back(k.inst[i]);
        const int lost = tone[i].tone == h2::kWireQuarter ? 0 : tone[i].tone == h2::kWireHalf ? 1 : -1;
        if (lost >= 0 && look.wash[lost] > 0)
        {
            const uint32_t rgb = look.wire.hurt[lost];
            wash.push_back({k.inst[i], {static_cast<unsigned char>(rgb >> 16), static_cast<unsigned char>(rgb >> 8), static_cast<unsigned char>(rgb),
                                        Byte(look.wash[lost] * (tone[i].beats ? beat : 1))}});
        }
        if (!n.lines || n.part < 0)
            continue;
        h2::WirePiece p;
        p.of = n.lines.get(), p.part = n.part, p.mount = n.mount, p.tone = tone[i];
        const Pose& w = g.poses[i];
        float off[3];
        for (int r = 0; r < 3; ++r)
            off[r] = w.p[r] - s.eye[r];
        for (int r = 0; r < 3; ++r)
        {
            for (int c = 0; c < 3; ++c)
                p.turn[r * 3 + c] = s.m[r] * w.r[c] + s.m[3 + r] * w.r[3 + c] + s.m[6 + r] * w.r[6 + c];
            p.at[r] = s.m[r] * off[0] + s.m[3 + r] * off[1] + s.m[6 + r] * off[2];
        }
        g.pieces.push_back(p);
    }
    const long long t0 = flclock::CostTicks();
    const char* drew = DrawShip(e, k.inst[0], s, alone.data(), docked || alone.size() < k.inst.size() ? alone.size() : 0, // (the docked ship's models are no children of its own)
 wash.data(), wash.size());
    const long long t1 = flclock::CostTicks();
    g.sum.read += flclock::CostUs(begun, t0), g.sum.ships += flclock::CostUs(t0, t1);
    if (drew)
        return drew;
    h2::WireView v;
    const float side = static_cast<float>(d.side);
    v.x0 = static_cast<float>(d.x), v.y0 = static_cast<float>(d.y), v.x1 = v.x0 + side, v.y1 = v.y0 + side;
    v.cx = v.x0 + side / 2, v.cy = v.y0 + side / 2, v.focal = side / 2 / slope;
    v.nearZ = s.nearZ, v.farZ = s.farZ, v.middle = dist, v.radius = k.reach;
    v.px = static_cast<float>(a.px) / g.cells.Scale(), v.scale = g.cells.Scale() * d.fine;
    v.side = a.rgb, v.beat = beat, v.drawn = a.drawn;
    h2::DrawWire(g.pieces, v, look.wire, g.lines);
    g.sum.lines += flclock::CostUs(t1, flclock::CostTicks());
    return nullptr;
}

// the pictures laid into the texture by the look's passes
bool LayAll(const h2::ShipLook& look)
{
    static_assert(sizeof(h2::PassVtx) == sizeof(renderpicture::LayVtx) && sizeof(h2::WireVtx) == sizeof(renderpicture::LineVtx), "one vertex each");
    static_assert(sizeof(h2::ShipCells::Box) == 4 * sizeof(long), "a clear's box");
    renderpicture::Pass pass[h2::kMostPasses];
    size_t from[h2::kMostPasses + 1] = {};
    const int n = static_cast<int>(std::min(look.passes.size(), static_cast<size_t>(h2::kMostPasses)));
    g.quads.clear();
    for (int i = 0; i < n; ++i)
    {
        const h2::CellPass& p = look.passes[static_cast<size_t>(i)];
        for (const h2::ShipCells::Due& d : g.due)
            if (h2::PassOn(p, d.cell->ask))
                h2::PassQuads(p, d, g.cells.Scale(), static_cast<float>(g.pic.w), static_cast<float>(g.pic.h), g.quads);
        from[i + 1] = g.quads.size();
        renderpicture::Pass& q = pass[i];
        q.what = p.what == h2::kPassPaint || p.what == h2::kPassWire ? renderpicture::Pass::AsIs : renderpicture::Pass::Shape;
        q.from = p.what == h2::kPassWire || p.what == h2::kPassLines, q.soft = p.shape == h2::kPassSoft;
        q.inside = p.inside == h2::kPassOn;
    }
    for (int i = 0; i < n; ++i)
        pass[i].v = reinterpret_cast<const renderpicture::LayVtx*>(g.quads.data() + from[i]), pass[i].n = static_cast<uint32_t>(from[i + 1] - from[i]);
    g.cells.ToClear(g.clear);
    for (const h2::ShipCells::Due& d : g.due)
        g.clear.push_back({d.cell->x, d.cell->y, d.cell->x + d.cell->room, d.cell->y + d.cell->room});
    return renderpicture::Lay(g.pic, g.sheet, reinterpret_cast<const long*>(g.clear.data()), static_cast<uint32_t>(g.clear.size()), pass, n);
}
} // namespace

h2::ShipCells& Cells(float H) { return g.cells.Screen(H), g.cells; }

void* Draw(void* device, const h2::ShipLook& look, double t)
{
    // what nobody asked for so long gives its textures back (the sheet, up to 4096 x 4096 at 4K, and the surfaces): made again when asked
    constexpr double kUnaskedGiveBack = 5;
    if (!device || g.cells.All().empty())
    {
        if (!device && !g.cells.All().empty())
            g.why = "no device";
        if (t - g.askedAt > kUnaskedGiveBack && (g.sheet.tex || g.pic.colour))
            Lost();
        return g_kept.clear(), nullptr;
    }
    g.askedAt = t;
    if (g.broken) // (until a reload: Broken)
        return g.why = g.broken, g.cells.None(), nullptr;
    perf::Scope ps("hud2.core.ships");
    g.firstNow = 0;
    const long long t0 = flclock::CostTicks();
    const struct Cost
    {
        long long from;
        State::Sum was;
        uint32_t textures; // (made before it: a frame that makes them pays for it)
        ~Cost()
        {
            const double us = flclock::CostUs(from, flclock::CostTicks());
            g.frame[g.frames++ % std::size(g.frame)] = static_cast<float>(us);
            State::Sum& s = g.sum;
            const bool made = Textures() != textures;
            s.making += made;
            if (us > s.worst)
                s.worst = us, s.of[0] = s.read - was.read, s.of[1] = s.ships - was.ships, s.of[2] = s.lines - was.lines, s.of[3] = s.lay - was.lay, s.worstMade = made,
                s.worstFirst = g.firstNow;
        }
    } cost{t0, g.sum, Textures()};
    render::AtDeviceLost(Lost);
    Engine e;
    if (!e.Read())
    {
        if (!g.saidSymbols)
            g.saidSymbols = true, Log("hud2 ships: no live ships: a symbol or an interface of the engine's is not there (logged once)");
        g.why = "no engine";
        return g.cells.None(), nullptr;
    }
    constexpr double kSheetRetry = 1; // (after a failed make: not a CreateTexture every frame)
    const bool waits = t - g.sheetFailed < kSheetRetry && !g.sheet.tex;
    const bool have = !waits && renderpicture::HaveSheet(g.sheet, device, g.cells.Side());
    if (!have && !waits)
        g.sheetFailed = t;
    if (g.sheet.made != g.sheetMade)
        g.sheetMade = g.sheet.made, g.cells.Lost();
    if (!have)
        return g.why = "no texture for them", g.cells.None(), nullptr;
    // the surface the pictures of one frame are drawn on: a card at its finest (ShipLook::fineMost) and a row of marks; the rest of them in
    // the next frame's. (What is larger costs the graphics card's memory: its depth and colour are of the back buffer's own multisampling)
    constexpr int kMostSurface = 1536;
    const int wide = std::min(g.cells.Side(), kMostSurface);
    g.cells.Pick(t, look, wide, wide, g.due);
    for (auto it = g_kept.begin(); it != g_kept.end();) // (what a cell that went kept)
        it = std::any_of(g.cells.All().begin(), g.cells.All().end(), [&](const h2::ShipCell& c) { return c.serial == it->first; }) ? std::next(it) : g_kept.erase(it);
    for (auto& [serial, k] : g_kept)
        if (k.copy)
            k.copy->Frame();
    if (g.due.empty())
        return g.sheet.tex;
    g.lines.clear();
    modelslot::View view;
    const bool seen = modelslot::ViewNow(view);
    bool ok = seen && renderpicture::Begin(g.pic, device, wide, wide, 0);
    const char* step = !seen ? "the game's viewport does not read" : g.pic.why;
    if (ok)
    {
        for (size_t i = 0; i < g.due.size() && !g.broken;)
        {
            h2::ShipCell& c = *g.due[i].cell;
            if (const char* why = MakeOne(e, look, g.due[i], t))
            {
                if (why != kNotYet) // (else its turn comes again in the next frame, and what stands in its place stays)
                {
                    if (std::find(g.said.begin(), g.said.end(), why) == g.said.end())
                        g.said.push_back(why), Log("hud2 ships: no live picture of %08X: %s (each reason logged once)", c.ask.id, why);
                    ++g.faults, g.why = why, g.cells.Failed(c, t, why);
                }
                else
                    c.waits = why; // (said when the card shows its stand-in: h2::ShipsNotShown)
                g.due.erase(g.due.begin() + static_cast<ptrdiff_t>(i));
            }
            else
                ++i;
        }
        const long long t1 = flclock::CostTicks();
        ok = !g.broken && renderpicture::Paint(g.pic) &&
             renderpicture::Lines(g.pic, reinterpret_cast<const renderpicture::LineVtx*>(g.lines.data()), static_cast<uint32_t>(g.lines.size())) && LayAll(look);
        step = g.broken ? g.broken : g.pic.why;
        renderpicture::Back(g.pic);
        g.sum.lay += flclock::CostUs(t1, flclock::CostTicks());
    }
    if (seen && !modelslot::ViewBack(view)) // (as the slots: what the game draws next would run in states not its own)
        step = Broken("the game's states were not put back after them"), ok = false;
    for (const h2::ShipCells::Due& d : g.due)
    {
        g.firstNow += ok && d.cell->made < -1e8;
        ok ? g.cells.Made(*d.cell, t) : g.cells.Failed(*d.cell, t, step);
    }
    if (!ok && !g.saidDevice)
        g.saidDevice = true, Log("hud2 ships: no live ships in a frame: %s (logged once)", step);
    if (!ok)
        g.why = step;
    g.sum.made += ok ? g.due.size() : 0, g.sum.lined += g.lines.size() / 6, ++g.sum.some;
    return g.sheet.tex;
}

void GiveBack() { Lost(), g.cells.Clear(), g_kept.clear(), g.said.clear(), g.saidDevice = g.saidSymbols = false, g.why.clear(); }
std::string Why() { return g.why; }

void Shutdown()
{
    GiveBack();
    if (!modelslot::LampsDrop(g.lamps)) // (each lamp the engine knows, however far their making went; the latch stays: a reload clears it)
        Log("hud2 ships: the lamps did not leave the engine's list");
    g.camReady = false;
}

std::string Status()
{
    char b[900];
    std::vector<float> f(g.frame, g.frame + std::min(static_cast<size_t>(g.frames), std::size(g.frame)));
    std::sort(f.begin(), f.end());
    float all = 0;
    for (const float v : f)
        all += v;
    const double each = std::max(1.0, static_cast<double>(g.sum.made));
    auto at = [&](size_t share) { return f.empty() ? 0.0 : static_cast<double>(f[(f.size() - 1) * share / 100]); };
    snprintf(b, sizeof b,
             "ships: %zu in %d px; %zu frames: mean %.0f us, half under %.0f, nine of ten %.0f, the longest %.0f (read %.0f, drawn %.0f, lines %.0f, laid %.0f; textures %s, first pictures %zu; %zu frames made textures); %zu made in %zu, each read %.0f, drawn %.0f, %.0f lines %.0f, a frame laid %.0f; faults %u%s%s%s",
             g.cells.All().size(), g.cells.Side(), f.size(), f.empty() ? 0.0 : static_cast<double>(all) / static_cast<double>(f.size()), at(50), at(90), g.sum.worst, g.sum.of[0], g.sum.of[1],
             g.sum.of[2], g.sum.of[3], g.sum.worstMade ? "made" : "none made", g.sum.worstFirst, g.sum.making, g.sum.made, g.sum.some, g.sum.read / each, g.sum.ships / each, static_cast<double>(g.sum.lined) / each, g.sum.lines / each,
             g.sum.lay / std::max(1.0, static_cast<double>(g.sum.some)), g.faults, g.broken ? "; stopped until a reload" : "",
             g.why.empty() ? "" : "; the last: ", g.why.c_str());
    return b;
}
} // namespace h2live
