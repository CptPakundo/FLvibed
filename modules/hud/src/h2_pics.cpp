// HUD 2's pictures in the game (h2_pics.h).
#include "h2_pics.h"

#include "archlook.h"
#include "h2/h2_shipcard.h"
#include "h2_picread.h"

#include "game/baseinfo.h"
#include "game/ini.h"
#include "clock.h"
#include "log.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>

namespace h2pics
{
// What the worker made of one read, handed over under g_lock (no picture: `said` why).
struct Made
{
    int id = 0;
    std::string of; // what it was read from (a place that shows one thing at a time: an answer to an earlier ask is dropped)
    h2::Picture pic;
    std::string said;
};
static SRWLOCK g_lock = SRWLOCK_INIT;
static std::vector<Made> g_made; // under g_lock
static std::atomic<unsigned> g_answered{0}; // the reads done, each after its last hand-over
// ---- the game's thread
static unsigned g_asked = 0, g_taken = 0; // the reads asked; those done when the list was last taken in (Frame)
static h2::PictureList g_list;
static bool g_fixedAsked = false;
static bool g_refused = false; // the worker takes no reads: none is asked again
static bool g_full = false;    // every item id given (said once)
constexpr int kNowLast = h2::kPicSaved.last;
static std::string g_now[kNowLast + 1]; // by id: what the supplies' places, the ship's and the save's show now ("" nothing asked)
static std::vector<u32> g_noShip; // the archetypes that gave no picture of a save's ship
static std::vector<std::pair<std::string, h2::Picture>> g_ships; // the last saved ships' pictures by name (SavedShip), the newest last: one come back to is there at once
constexpr size_t kShipsKept = 4;                 // (995 px wide at 3840x2160: 4 MB each)
static std::string g_none;                       // what gave no picture, and why

// ---- the worker's side (archlook::Read)
static h2picread::ModelStore g_store; // the worker's alone: the install's models, read as they are asked for
static void Hand(Made&& m)
{
    AcquireSRWLockExclusive(&g_lock);
    g_made.push_back(std::move(m));
    ReleaseSRWLockExclusive(&g_lock);
}
static h2picread::IconSheets g_sheets; // the worker's alone: the montage and its sheets, read at the first button's picture
// a button's picture by the game's rule, under its id; `of`: its path, where the id is given by it (Icons)
static void ReadButton(const reticlelook::Files& files, int id, const std::string& path, const std::string& of)
{
    Made m;
    m.id = id, m.of = of;
    std::string from;
    if (h2picread::GameIcon(files, g_sheets, path, m.pic, m.said, from)) // (whether it keeps its colours: h2\h2_gauge.h AlertPicture's rule)
        Log("hud2 pictures: %d %s (%s): %s", id, path.c_str(), from.c_str(), m.pic.hued ? "colours of its own" : "one colour");
    Hand(std::move(m));
}
static void ReadShip(const reticlelook::Files& files, uint32_t arch, const std::string& name)
{
    Made m;
    m.id = h2::PicId(h2::kPicShip), m.of = name;
    (void)h2picread::Ship(files, g_store, arch, m.pic, m.said);
    Hand(std::move(m));
}
static void ReadSaved(const reticlelook::Files& files, uint32_t arch, const std::string& name) // (name: "<archetype>@<side>")
{
    Made m;
    m.id = h2::PicId(h2::kPicSaved), m.of = name;
    const std::shared_ptr<const shipshape::Model> model = g_store.Of(files, shipshape::Kind::Ship, arch);
    if (!model->ok())
        m.said = std::string("its model: ") + shipshape::WhyName(model->why) + " " + model->detail;
    else if (!h2::ShipCard(*model, atoi(name.c_str() + name.find('@') + 1), m.pic))
        m.said = model->nick + ": nothing to draw";
    Hand(std::move(m));
}
static void ReadItem(const reticlelook::Files& files, uint32_t id, const std::string& file)
{
    Made m;
    m.id = static_cast<int>(id), m.of = file;
    (void)h2picread::Item(files, file, m.pic, m.said);
    Hand(std::move(m));
}

// a job handed to the worker, once; refused (it faulted, or did not start: archlook.h), said, and none asked again
static bool Job(const char* what, archlook::Job job)
{
    if (g_refused)
        return false;
    if (archlook::Read(what, std::move(job)))
        return true;
    g_refused = true;
    Log("hud2 pictures: the looks worker takes no reads: what has no picture yet draws without one");
    return false;
}
// ... a picture's read: one the HUD's first frame waits for (Waiting)
using ReadFn = void (*)(const reticlelook::Files& files, uint32_t arg, const std::string& name);
static void Ask(ReadFn fn, uint32_t arg, const std::string& name)
{
    if (Job(fn == &ReadShip ? "the ship's outline" : "an item's picture", [fn, arg, name](const reticlelook::Files& files) { fn(files, arg, name), ++g_answered; }))
        ++g_asked;
}
// a place that shows one thing at a time (g_now): another thing asked for, the last one's picture gone at once
static void Now(int id, const std::string& name, ReadFn fn, uint32_t arg)
{
    if (g_now[id] == name)
        return;
    g_now[id] = name, g_list.Drop(id);
    Ask(fn, arg, name);
}

const std::vector<std::pair<int, h2::Picture>>* Frame(uint32_t ship)
{
    if (ship)
        Now(h2::PicId(h2::kPicShip), std::to_string(ship), &ReadShip, ship);
    g_taken = g_answered;
    std::vector<Made> made;
    AcquireSRWLockExclusive(&g_lock);
    made.swap(g_made);
    ReleaseSRWLockExclusive(&g_lock);
    for (Made& a : made)
    {
        if (a.id == h2::PicId(h2::kPicSaved)) // (kept, or known to have none, also where another save is in hand by now)
        {
            if (!h2::PictureList::Sound(a.pic))
                g_noShip.push_back(strtoul(a.of.c_str(), nullptr, 10));
            else if (std::none_of(g_ships.begin(), g_ships.end(), [&](const auto& s) { return s.first == a.of; })) // (asked twice, walking away and back)
            {
                if (g_ships.size() >= kShipsKept)
                    g_ships.erase(g_ships.begin());
                g_ships.emplace_back(a.of, a.pic);
            }
        }
        if (!(a.id <= kNowLast && a.of != g_now[a.id]) && !g_list.Put(a.id, std::move(a.pic)))
        {
            g_none += (g_none.empty() ? "" : "; ") + std::to_string(a.id) + ": " + a.said;
            Log("hud2 pictures: none for %d: %s", a.id, a.said.c_str());
        }
    }
    return &g_list.All();
}

bool Waiting() { return !g_refused && archlook::Works() && g_taken != g_asked; }

// THE MODELS DRAWN SMALL: the threats' (h2\h2_modelpics.h), the held target's wire view (h2\h2_wire.h), the outlines in the target
// list (h2\h2_pictures.h kPicShape) and the lines over a live ship (h2\h2_shipwire.h). One job for all in the worker's line at a time
// (h2_picread.h: a short one; what else is asked there goes between), in turn while more than one waits, so neither a fight's new
// threats nor a target that turns holds up the others; never waited for, and asked only once the HUD has a frame (h2_game.cpp Draw).
// All of it goes by Turn, the game's thread
enum WorkOf : int
{
    kWorkModel = 0,
    kWorkWire,
    kWorkShape,
    kWorkLines,
    kWorks
};
struct ModelWork
{
    int of = kWorkModel;
    h2picread::ModelRead model;
    h2picread::WireRead target;
    h2picread::ShapeRead shape;
    h2picread::LinesRead lines;
    bool made = false;
    std::atomic<bool> back{true}; // set last: until then only the worker touches the rest
};
static std::shared_ptr<ModelWork> g_begun[kWorks], g_out; // (begun, not done; the one the worker has, which keeps its own)
static std::shared_ptr<ModelWork>&g_model = g_begun[kWorkModel], &g_target = g_begun[kWorkWire], &g_shape = g_begun[kWorkShape],
                                 &g_lines = g_begun[kWorkLines];
static int g_lastWork = kWorkModel;
static struct ShapesHeld
{
    std::deque<h2picread::ShapeRead> asked; // not begun
    unsigned marks = 0;                     // the kinds whose mark was asked for, a bit each
    int made = 0;
    double longest = 0; // the longest job
} g_shapes;
static h2picread::WireTarget g_whole; // the worker's alone: the target made whole last
static h2::ModelPics g_models;
static bool g_modelsSaid = false;
static struct WireHeld
{
    h2::WireShot shot;     // the last made
    h2::WireAsk of, want;  // what it was made for; the newest asked
    bool any = false, wants = false;
    uint64_t made = 0;
    std::string said; // the model's line
    double ms = 0, job = 0, longest = 0; // the last one's; the longest job of all
} g_wire;

static void ModelBack(ModelWork& w) // one job of a threat's model is done
{
    const h2picread::ModelRead& r = w.model;
    if (w.made)
    {
        h2::ModelPic& p = r.bake->pic;
        if (p.ok())
            Log("hud2 pictures: a model of %s %08X in %.0f ms, its longest job %.0f ms", p.ask.ship ? "ship" : "solar", p.ask.arch, p.ms, p.job);
        else
            Log("hud2 pictures: no model of %s %08X: %s", p.ask.ship ? "ship" : "solar", p.ask.arch, p.why.c_str());
        g_models.Put(std::move(p));
    }
    if (w.made || !g_models.Waits(r.ask, r.rows))
        g_model.reset();
}
static void WireBack(ModelWork& w) // ... of the target's view
{
    h2picread::WireRead& r = w.target;
    g_wire.longest = std::max(g_wire.longest, r.time.most);
    if (!w.made)
        return;
    g_wire.shot = std::move(r.shot), g_wire.shot.serial = ++g_wire.made;
    g_wire.of = std::move(r.ask), g_wire.any = true, g_wire.said = std::move(r.said), g_wire.ms = r.time.ms, g_wire.job = r.time.most;
    g_target.reset();
}
// the mark of a kind of contact, asked once
static void Mark(int thing)
{
    if (thing < 0 || thing >= h2::kThingKinds || (g_shapes.marks & (1u << thing)))
        return;
    g_shapes.marks |= 1u << thing;
    h2picread::ShapeRead r;
    r.id = h2::PicId(h2::kPicShape, thing), r.thing = thing;
    g_shapes.asked.push_back(std::move(r));
}
static void ShapeBack(ModelWork& w) // ... of an outline
{
    h2picread::ShapeRead& r = w.shape;
    g_shapes.longest = std::max(g_shapes.longest, r.time.most);
    if (!w.made)
        return;
    if (r.said.empty() && !g_list.Put(r.id, std::move(r.pic)))
        r.said = "its picture is refused";
    if (r.said.empty())
        ++g_shapes.made;
    else
        Log("hud2 pictures: the list draws the mark of its kind: %s", r.said.c_str());
    g_shape.reset();
}
// the lines by archetype: all that were asked for, while they are under kLinesKept bytes (then read again as they are asked)
struct LinesKept
{
    shipshape::Kind kind;
    u32 arch;
    std::shared_ptr<const h2::ShipLines> lines; // none: with the worker, or waiting for it
};
static std::vector<LinesKept> g_linesKept;
static size_t g_linesBytes = 0;
constexpr size_t kLinesKept = 16u << 20; // (a fighter's are some 50 KB, the largest battleship's 2 MB)
static void LinesHere(shipshape::Kind kind, u32 arch, h2::ShipLines&& l)
{
    for (LinesKept& k : g_linesKept)
        if (k.kind == kind && k.arch == arch && !k.lines)
            g_linesBytes += l.Bytes(), k.lines = std::make_shared<const h2::ShipLines>(std::move(l));
}
static void LinesBack(ModelWork& w) // ... of an archetype's lines
{
    h2picread::LinesRead& r = w.lines;
    if (!w.made)
        return;
    const h2::ShipLines& l = r.make->out;
    Log("hud2 pictures: the lines of %08X: %zu%s in %.0f ms, the longest job %.0f ms%s%s", r.arch, l.lines.size(), l.ownLines ? "" : " (its hard edges)", r.time.ms, r.time.most,
        l.ok() ? "" : ": ", l.why.c_str());
    LinesHere(r.kind, r.arch, std::move(r.make->out)), g_lines.reset();
}
std::shared_ptr<const h2::ShipLines> Lines(shipshape::Kind kind, u32 arch)
{
    for (const LinesKept& k : g_linesKept)
        if (k.kind == kind && k.arch == arch)
            return k.lines;
    if (g_linesBytes > kLinesKept)
    {
        g_linesKept.erase(std::remove_if(g_linesKept.begin(), g_linesKept.end(), [](const LinesKept& k) { return k.lines != nullptr; }), g_linesKept.end());
        g_linesBytes = 0;
    }
    g_linesKept.push_back({kind, arch, nullptr});
    return nullptr;
}

// what came back taken in, the next job handed over
static void Turn()
{
    if (g_out)
    {
        if (!g_out->back)
            return;
        const std::shared_ptr<ModelWork> w = std::move(g_out);
        w->of == kWorkWire ? WireBack(*w) : w->of == kWorkShape ? ShapeBack(*w) : w->of == kWorkLines ? LinesBack(*w) : ModelBack(*w);
    }
    if (g_wire.wants) // (the view begun goes on as the newest ask has it, unless that is of another target)
    {
        if (!g_target || !(g_target->target.ask.id == g_wire.want.id && g_target->target.ask.arch == g_wire.want.arch &&
                           h2::WireFits(g_target->target.ask.mounts, g_wire.want.mounts)))
            g_target = std::make_shared<ModelWork>(), g_target->of = kWorkWire;
        g_target->target.ask = g_wire.want, g_wire.wants = false;
    }
    if (h2::ModelAsk ask; !g_model && g_models.Next(ask))
        g_model = std::make_shared<ModelWork>(), g_model->model.ask = ask, g_model->model.rows = g_models.Rows();
    if (!g_shape && !g_shapes.asked.empty())
    {
        g_shape = std::make_shared<ModelWork>(), g_shape->of = kWorkShape;
        g_shape->shape = std::move(g_shapes.asked.front()), g_shapes.asked.pop_front();
    }
    for (const LinesKept& k : g_linesKept)
        if (!g_lines && !k.lines)
            g_lines = std::make_shared<ModelWork>(), g_lines->of = kWorkLines, g_lines->lines.kind = k.kind, g_lines->lines.arch = k.arch;
    std::shared_ptr<ModelWork> next;
    for (int k = 1; k <= kWorks && !next; ++k) // (whose turn it is: the one after the last, while it has something)
        next = g_begun[(g_lastWork + k) % kWorks];
    if (!next)
        return;
    next->back = false, g_lastWork = next->of;
    static const char* const kNames[kWorks] = {"a threat's model", "the target's wire view", "an outline in the target list", "a live ship's lines"};
    if (Job(kNames[next->of], [w = next](const reticlelook::Files& files) {
            w->made = w->of == kWorkWire    ? h2picread::WireJob(files, g_store, g_whole, w->target)
                      : w->of == kWorkShape ? h2picread::ShapeJob(files, g_store, w->shape)
                      : w->of == kWorkLines ? h2picread::LinesJob(files, g_store, w->lines)
                                            : h2picread::ModelJob(files, g_store, w->model);
            w->back = true;
        }))
        return void(g_out = next);
    g_shape.reset(), g_shapes.asked.clear();
    g_target.reset(); // (WireNow says none)
    if (g_lines)
    {
        h2::ShipLines none;
        none.why = "the worker takes no reads";
        LinesHere(g_lines->lines.kind, g_lines->lines.arch, std::move(none)), g_lines.reset();
    }
    if (g_model)
    {
        h2::ModelPic none;
        none.ask = g_model->model.ask, none.why = "the worker takes no reads";
        g_models.Put(std::move(none)), g_model.reset();
    }
}
h2::ModelPics* Models(int most, const char* refused)
{
    g_models.Device(most, refused);
    if (*refused && !g_modelsSaid)
        g_modelsSaid = true, Log("hud2 pictures: no models of the threats: %s (logged once)", refused);
    Turn();
    return &g_models;
}
const h2::WireShot* WireNow(uint32_t target)
{
    Turn();
    if (g_refused && target && !(g_wire.shot.none && g_wire.shot.id == target))
        g_wire.shot = h2::WireShot(), g_wire.shot.id = target, g_wire.shot.none = true, g_wire.shot.serial = ++g_wire.made;
    return &g_wire.shot;
}
void WireFor(const h2::WireAsk& ask)
{
    if (g_wire.wants = !g_refused && !(g_wire.any && h2::WireSame(ask, g_wire.of)); g_wire.wants)
        g_wire.want = ask, Turn();
}

void Shapes(const h2::Model& m)
{
    if (g_refused)
        return;
    h2::EachRow(m, [](const h2::Contact& c) {
        if (!c.kind.Has() || (c.solar.Has() && c.solar.v)) // (no row: h2_model.h Listed)
            return;
        Mark(c.kind.v); // (first: the row draws it while its own outline is made, or where none comes of it)
        bool fresh = false;
        const int id = c.arch.Has() ? g_list.ShapeId(c.arch.v, &fresh) : 0;
        if (!fresh)
            return;
        h2picread::ShapeRead r;
        r.id = id, r.thing = c.kind.v, r.arch = c.arch.v;
        g_shapes.asked.push_back(std::move(r));
    });
    Turn();
}

void Icons(const h2::Model& m)
{
    if (g_refused)
        return;
    struct One
    {
        int id;
        std::string path, of; // (ReadButton's)
    };
    std::vector<One> fresh;
    if (!g_fixedAsked)
        g_fixedAsked = true, h2picread::EachFixedPicture([&](const h2picread::FixedPicture& w) { fresh.push_back({w.id, w.Path(), ""}); });
    h2::EachIconPath(m, [&](const std::string& path) {
        bool isNew = false;
        if (const int id = g_list.IconId(path, &isNew); isNew)
            fresh.push_back({id, path, path});
    });
    if (fresh.empty())
        return;
    (void)Job("the buttons' pictures", [fresh](const reticlelook::Files& files) {
        for (const One& f : fresh)
            ReadButton(files, f.id, f.path, f.of);
    });
}

int Item(u32 arch)
{
    const char* file = baseinfo::IconFile(arch);
    bool fresh = false;
    const int id = file ? g_list.ItemId(file, &fresh) : 0;
    if (fresh)
        Ask(&ReadItem, static_cast<uint32_t>(id), file);
    if (file && !id && !g_full)
        g_full = true, Log("hud2 pictures: all %d item ids given: %s and later ones draw without a picture", h2::kPicItem.last - h2::kPicItem.first + 1, file);
    return id;
}
int File(const char* file)
{
    bool fresh = false;
    const int id = file && *file ? g_list.ItemId(file, &fresh) : 0;
    if (fresh)
        Ask(&ReadItem, static_cast<uint32_t>(id), file);
    return id;
}
// an animated entry's frames, as the read found them (key "<lib>|<name>"; the job's thread writes, the game's reads)
static std::mutex g_animMu;
static std::map<std::string, std::pair<int, float>> g_anims;
static void ReadTexture(const reticlelook::Files& files, uint32_t id, const std::string& key)
{
    Made m;
    m.id = static_cast<int>(id), m.of = key;
    h2picread::Anim a;
    h2picread::Texture(files, key, m.pic, m.said, &a);
    if (!m.said.empty())
        Log("hud2 pictures: %s", m.said.c_str());
    if (a.count > 1 && key.find('#') == std::string::npos)
    {
        std::lock_guard<std::mutex> lock(g_animMu);
        g_anims[key] = {a.count, a.fps};
        Log("hud2 pictures: %s is animated: %d frames at %.3g a second", key.c_str(), a.count, static_cast<double>(a.fps));
    }
    Hand(std::move(m));
}
static int TextureKeyed(const std::string& key)
{
    bool fresh = false;
    const int id = g_list.ItemId(key, &fresh);
    if (fresh)
        Ask(&ReadTexture, static_cast<uint32_t>(id), key);
    return id;
}
int Texture(const char* lib, const char* name)
{
    if (!lib || !*lib || !name)
        return 0;
    return TextureKeyed(h2picread::TextureKey(lib, name));
}
int Cursor(const char* name)
{
    static std::map<std::string, std::string> keys; // (a cursor's name: its picture's key; mouse.ini read once, on the game's thread)
    static bool read = false;
    const auto low = [](std::string s) {
        for (char& c : s)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        return s;
    };
    if (!read)
    {
        read = true;
        const std::vector<ini::Section> all = ini::Read(ini::DataPath("mouse.ini"));
        std::map<std::string, std::string> shapes;
        std::string lib, texture;
        for (const ini::Section& s : all)
        {
            const std::string *file = s.Get("file"), *named = s.Get("name"), *x = s.Get("x"), *y = s.Get("y"), *w = s.Get("w"), *h = s.Get("h");
            if (s.type == "texture" && file && named)
                lib = *file, texture = *named;
            else if (s.type == "shape" && !texture.empty() && named && x && y && w && h)
                shapes[low(*named)] = h2picread::TextureKey(lib, texture) + "@" + std::to_string(atoi(x->c_str())) + "," + std::to_string(atoi(y->c_str())) + "," +
                                      std::to_string(atoi(w->c_str())) + "," + std::to_string(atoi(h->c_str()));
        }
        for (const ini::Section& s : all)
        {
            const std::string *nick = s.Get("nickname"), *anim = s.Get("anim");
            if (s.type != "cursor" || !nick || !anim)
                continue;
            std::string shape = low(anim->substr(0, anim->find(',')));
            while (!shape.empty() && shape.back() == ' ')
                shape.pop_back();
            if (const auto it = shapes.find(shape); it != shapes.end())
                keys[low(*nick)] = it->second;
        }
        if (keys.empty())
            Log("hud2 pictures: DATA\\mouse.ini names no cursor with a shape: what a person offers is said in words alone");
    }
    const auto it = name ? keys.find(low(name)) : keys.end();
    return it == keys.end() ? 0 : TextureKeyed(it->second);
}
bool TextureFrames(const char* lib, const char* name, int& count, float& fps)
{
    count = 0;
    if (!lib || !*lib || !name)
        return false;
    std::lock_guard<std::mutex> lock(g_animMu);
    const auto it = g_anims.find(h2picread::TextureKey(lib, name));
    if (it == g_anims.end())
        return false;
    count = it->second.first, fps = it->second.second;
    return true;
}
int TextureFrame(const char* lib, const char* name, int frame)
{
    if (!lib || !*lib || !name)
        return 0;
    return frame <= 0 ? Texture(lib, name) : TextureKeyed(h2picread::TextureKey(lib, std::string(name) + "#" + std::to_string(frame)));
}

void Supply(int i, u32 arch)
{
    const int id = h2::PicId(h2::kPicSupply, i);
    if (!id)
        return;
    if (const char* file = baseinfo::IconFile(arch))
        Now(id, file, &ReadItem, static_cast<uint32_t>(id));
    else if (!g_now[id].empty())
        g_now[id].clear(), g_list.Drop(id);
}

int SavedShip(u32 arch, int side, bool ask)
{
    const int id = h2::PicId(h2::kPicSaved);
    const bool none = !arch || g_refused || std::find(g_noShip.begin(), g_noShip.end(), arch) != g_noShip.end();
    const std::string name = std::to_string(arch) + "@" + std::to_string(side);
    if (!none && g_now[id] == name)
        return id;
    if (!g_now[id].empty())
        g_now[id].clear(), g_list.Drop(id);
    if (none)
        return 0;
    for (const auto& [of, pic] : g_ships)
        if (of == name)
            return g_now[id] = name, g_list.Put(id, h2::Picture(pic)), id;
    if (ask && side > 0)
    {
        Now(id, name, &ReadSaved, arch);
        Log("hud2 pictures: the saved ship %s asked", name.c_str());
    }
    return id;
}

void Note(h2::Model& m)
{
    for (int id = h2::kPicSupply.first; id <= h2::kPicSupply.last; ++id)
        if (!g_now[id].empty())
            m.art.push_back({id, g_now[id]});
    auto item = [&m](int id) {
        if (id && std::none_of(m.art.begin(), m.art.end(), [&](const h2::ArtFile& a) { return a.id == id; }))
            m.art.push_back({id, g_list.FileOf(id)});
    };
    for (const h2::Window& w : m.windows) // (a docked page's rows and cards)
    {
        for (const h2::WinList& l : w.lists)
            for (const h2::WinRow& r : l.rows)
                item(r.pic);
        for (const h2::WinCard& c : w.cards)
            item(c.pic);
    }
}

// (the worker's own, g_store and g_whole, are not touched: one left in a job that hangs may still be in them (archlook.h), and what they
// hold is the install's files, as true for a HUD begun again; they go with the code)
void Shutdown()
{
    AcquireSRWLockExclusive(&g_lock); // (... or still hand one over)
    g_made.clear();
    ReleaseSRWLockExclusive(&g_lock);
    g_list.Clear(), g_models.Clear(), g_out.reset(), g_wire = WireHeld(), g_shapes = {};
    for (std::shared_ptr<ModelWork>& w : g_begun)
        w.reset();
    g_linesKept.clear(), g_linesBytes = 0;
    g_fixedAsked = g_refused = g_full = g_modelsSaid = false, g_asked = g_taken = 0, g_answered = 0;
    for (std::string& s : g_now)
        s.clear();
    g_none.clear(), g_noShip.clear(), g_ships.clear();
}

std::string Status()
{
    std::string s = "pictures:";
    for (const auto& a : g_list.All())
        s += " " + std::to_string(a.first) + "=" + std::to_string(a.second.n) + "px";
    s += (g_list.All().empty() ? " none yet" : "") + std::string(g_refused ? "; the worker takes no reads" : "") + (g_none.empty() ? "" : "; none for " + g_none);
    char b[200];
    snprintf(b, sizeof b, "\nthe target list's icons: %d made, %zu waiting, the longest job %.1f ms (the worker's)", g_shapes.made,
             g_shapes.asked.size() + (g_shape ? 1 : 0), g_shapes.longest);
    s += b;
    snprintf(b, sizeof b, "\ntarget's wire view: %llu made, %d px, the last %.2f ms, its longest job %.2f, the longest of all %.1f ms (the worker's); ",
             static_cast<unsigned long long>(g_wire.made), g_wire.shot.n, g_wire.ms, g_wire.job, g_wire.longest);
    return s + b + (g_wire.said.empty() ? "nothing asked yet" : g_wire.said) + "\n" + g_models.Text();
}
} // namespace h2pics
