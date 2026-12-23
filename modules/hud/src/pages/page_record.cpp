// The pages' scene recorder: page_record.h.
#include "page_record.h"

#include "page_scene.h"
#include "../hud2_record.h"
#include "../skinkit.h"
#include "game/fontraster.h"
#include "game/textfit.h"
#include "ui/glyphs.h"
#include "ui/uiopt.h"

#include <cstring>
#include <istream>
#include <map>
#include <memory>
#include <vector>

namespace pagerec
{
bool g_on = false;

static std::string g_folder, g_name, g_build, g_last, g_error;
static int g_left = 0;       // frames left (the counted form); -1 the auto form
static int g_written = 0, g_failed = 0, g_skipped = 0;
// The take form (bench U4, audit 306_): one scene of the standing page, under the walk's own name, its origin in the head.
static bool g_take = false;
static std::string g_stem, g_result = "-";
static pagescene::Head g_origin; // the walk's fields (walk, step, run, target, save, recorded) and the game's (build_src, exe);
                                 // the numbered and auto forms name no time (no walk gives one)

// The game's side of a scene's origin, read once: the build's source state (FLvibed.build.txt's second word, as deploy.ps1
// copies it beside the DLL), the exe's size and FNV-1a 64.
static void GameOrigin(pagescene::Head& h)
{
    static bool read = false;
    static std::string src, exeHash;
    static unsigned exeBytes = 0;
    if (!read)
    {
        read = true;
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        const std::wstring path = exe, dir = path.substr(0, path.find_last_of(L"\\/") + 1);
        FILE* f = nullptr;
        if (_wfopen_s(&f, (dir + L"FLvibed.build.txt").c_str(), L"rb") == 0 && f)
        {
            char b[160] = {};
            if (fgets(b, sizeof b, f))
            {
                const char* c = b;
                while (*c && *c != ' ')
                    ++c;
                while (*c == ' ')
                    ++c;
                for (; *c && *c != ' ' && *c != '\r' && *c != '\n'; ++c)
                    src += *c;
            }
            fclose(f);
        }
        if (_wfopen_s(&f, path.c_str(), L"rb") == 0 && f)
        {
            std::string bytes;
            std::vector<char> buf(65536); // (on the heap: the verb's stack stays small)
            for (size_t n; (n = fread(buf.data(), 1, buf.size(), f)) > 0;)
                bytes.append(buf.data(), n);
            fclose(f);
            exeBytes = static_cast<unsigned>(bytes.size());
            char x[24];
            snprintf(x, sizeof x, "%016llx", render::Fnv(bytes.data(), bytes.size()));
            exeHash = x;
        }
    }
    h.buildSrc = src.empty() ? "unknown" : src, h.exeBytes = exeBytes, h.exeHash = exeHash.empty() ? "unknown" : exeHash;
}
constexpr unsigned kAutoSettleMs = 500, kAutoEveryMs = 3000;
constexpr int kAutoEach = 3, kAutoMost = 400;
struct Seen
{
    ULONGLONG since = 0, last = 0; // when this page, mode, form and size first stood (this time), when its last scene was taken
    int taken = 0;
    bool standing = false;
};
static std::map<std::string, Seen> g_seen; // the auto form's, by the scene's key
static std::string g_standing;             // the key that stood last frame

// The holes a model names (what its view placed for the shell): INVENTORY's ship view, drawn by the shell after the UI pass.
static void ExtraHoles(const void*, std::vector<pagescene::Hole>&) {}
static void ExtraHoles(const inventoryscreen::Model* m, std::vector<pagescene::Hole>& h)
{
    const inventoryscreen::Shown& s = m->shown;
    if (s.shipView)
        h.push_back({"view.ship", s.shipRect[0] - s.shipRect[2], s.shipRect[1] - s.shipRect[3], s.shipRect[0] + s.shipRect[2], s.shipRect[1] + s.shipRect[3]});
}

// One frame's scene being taken: what the view was given (its model's type known here), and the capture around it.
struct Pending
{
    virtual ~Pending() = default;
    pagescene::Head head;
    pagescene::Kit kit;
    page::ViewIn in;
    page::PageState state;
    pagescene::Capture capture;
    // the scene's text with what the view gave back
    virtual std::string Text(const pagescene::Out& out, std::vector<pagescene::Item>&& items, std::vector<pagescene::Hole>&& holes) = 0;
    virtual void ModelHoles(std::vector<pagescene::Hole>&) const {}
    virtual void Recopy(const void* model) = 0;
};
template <class M> struct PendingOf : Pending
{
    M model;
    std::string Text(const pagescene::Out& out, std::vector<pagescene::Item>&& items, std::vector<pagescene::Hole>&& holes) override
    {
        auto s = std::make_unique<pagescene::Scene<M>>();
        s->head = head, s->kit = kit, s->in = in, s->state = state, s->model = model, s->out = out;
        s->items = std::move(items), s->holes = std::move(holes);
        return hud2state::WriteAs(*s);
    }
    void ModelHoles(std::vector<pagescene::Hole>& h) const override { ExtraHoles(&model, h); }
    void Recopy(const void* m) override { model = *static_cast<const M*>(m); }
};
static std::unique_ptr<Pending> g_pending;
static std::string g_takePage; // the surface the take named: another view in the same frame is not taken for it

// The surfaces outside pagerun's open page that drew lately (Stands): a dialog's view, the nav map's furniture, the strip. A
// surface stands while it drew in this frame or the last (the frames HUD 2's skin counted: Frame); a take right after a close
// names nothing.
struct Stood
{
    const char* id = nullptr; // (a WithModel id: a literal of its host)
    Rank rank = Rank::Named;
    unsigned at = 0;
};
static Stood g_stood[8];
static unsigned g_frame = 1;

static std::string Hex(unsigned long long h)
{
    char b[24];
    snprintf(b, sizeof b, "%016llx", h);
    return b;
}
static bool WriteText(const std::string& path, const std::string& text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") != 0 || !f)
        return false;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && ok;
}

static void Stop()
{
    g_on = false, g_left = 0, g_take = false;
    g_takePage.clear();
    g_pending.reset();
    g_seen.clear(), g_standing.clear();
}
// A scene not written: counted with its reason; a take ends with it (its answer: failed).
static void Failed(const std::string& why)
{
    g_error = why, ++g_failed;
    if (g_take)
        g_result = "failed", Stop();
}

// The auto form: whether this frame's page is due a scene (it stood 0.5 s; 3 s since its last; fewer than 3 taken).
static bool AutoDue(const std::string& key)
{
    const ULONGLONG now = flclock::WallMs64();
    Seen& s = g_seen[key];
    if (g_standing != key)
    {
        if (g_seen.count(g_standing))
            g_seen[g_standing].standing = false;
        g_standing = key;
    }
    if (!s.standing)
        s.standing = true, s.since = now;
    if (s.taken >= kAutoEach || g_written + g_failed >= kAutoMost || now - s.since < kAutoSettleMs)
        return false;
    return s.taken == 0 || now - s.last >= kAutoEveryMs;
}

void Before(const char* page, const page::ViewIn& in, const void* model, const page::PageState& state)
{
    g_pending.reset();
    if (!page || (g_take && g_takePage != page))
        return;
    std::unique_ptr<Pending> p;
    pagescene::WithModel(page, [&](auto* tag) {
        using M = std::remove_pointer_t<decltype(tag)>;
        auto q = std::make_unique<PendingOf<M>>();
        q->model = *static_cast<const M*>(model);
        q->head.mode = pagescene::ModeOf(&q->model);
        static const std::string modelSchema = pagescene::ModelSchema<M>(), sceneSchema = pagescene::SceneSchema<M>(); // (per model type, once)
        q->head.modelSchema = modelSchema, q->head.sceneSchema = sceneSchema;
        p = std::move(q);
    });
    if (!p)
        return; // (a page whose scene is not recorded: page_scene.h WithModel)
    char key[96], mode[16] = "";
    if (p->head.mode)
        snprintf(mode, sizeof mode, "_m%d", p->head.mode);
    snprintf(key, sizeof key, "%s%s_%dx%d_%s", page, mode, static_cast<int>(in.W), static_cast<int>(in.H), in.pad ? "pad" : "kbm");
    if (g_left < 0 && !AutoDue(key))
        return;
    if (in.share.on)
    {
        ++g_skipped; // (the keyboard's lane shared with the chat line: the view reads the recorder's list while it draws)
        if (g_take)
            g_result = "skipped", Stop(); // (the take's state stands so: one answer, no wait)
        return;
    }
    const pagescene::Head origin = p->head;
    p->head = g_origin, p->head.mode = origin.mode, p->head.modelSchema = origin.modelSchema, p->head.sceneSchema = origin.sceneSchema;
    p->head.priv = true, p->head.build = g_build, p->head.page = page, p->head.name = g_name, p->head.index = static_cast<unsigned>(g_written);
    p->head.list = (g_take ? g_stem : g_name + "_" + key + "_" + std::to_string(g_written)) + ".fldl.json";
    p->in = in, p->state = state;
    p->capture.Begin(p->kit, static_cast<int>(glyphs::Current()), uiopt::Get().glyphLook, textfit::g_floorH, skinkit::Px(1.0f));
    g_pending = std::move(p);
    if (g_left < 0)
    {
        Seen& s = g_seen[key];
        ++s.taken, s.last = flclock::WallMs64();
    }
}

void After(const page::ViewOut& out)
{
    if (!g_pending)
        return;
    std::unique_ptr<Pending> p = std::move(g_pending);
    fldl::Pass pass;
    std::vector<std::unique_ptr<fldl::Texture>> textures;
    std::vector<pagescene::Item> items;
    std::string err;
    const bool cut = p->capture.End(pass, textures, items, err);
    if (!cut)
    {
        Failed("the view's slice not copied: " + err);
        return;
    }
    pagescene::Out o;
    o.used = out.used;
    for (int i = 0; i < out.nHits && i < page::ViewOut::kHits; ++i)
        o.hits.push_back(out.hits[i]);
    // what the shell draws round the view, and what the game draws through it: named, not judged
    const float W = p->in.W, H = p->in.H;
    std::vector<pagescene::Hole> holes;
    holes.push_back({"shell.pass", 0, 0, W, H}); // (the rest of the pass: the strip, the frame, INFO's left column, the cards' plates)
    for (int i = 0; i < out.holes.n; ++i)        // (the game's 3D icons through the ground; the shell grounds them under the game's pass)
        holes.push_back({"game.mesh", out.holes.r[i][0], out.holes.r[i][1], out.holes.r[i][2], out.holes.r[i][3]});
    if (p->in.textOk) // (the game's own text through the page's hole)
        holes.push_back({"game.text", p->in.text[0], p->in.text[1], p->in.text[2], p->in.text[3]});
    for (int i = 0; i < out.nLists && i < page::ViewOut::kLists; ++i)
    {
        const page::GameList& gl = out.lists[i];
        const int rows = gl.list ? gl.list->rows : gl.fixed;
        holes.push_back({"game.list", gl.x0, gl.top, gl.x0 + gl.cell, gl.top + gl.pitch * static_cast<float>(rows)});
    }
    for (int i = 0; i < out.nIconSets && i < page::ViewOut::kIconSets; ++i)
        holes.push_back({std::string("game.icons ") + (out.iconSets[i].format ? out.iconSets[i].format : ""), 0, 0, 0, 0});
    p->ModelHoles(holes);
    // the list first: a scene names its list, and a scene is never left without one
    fldl::Meta meta;
    meta.state = p->head.page, meta.buildGame = p->head.build, meta.priv = true, meta.record = p->head.list.substr(0, p->head.list.size() - 10) + ".flpage.json";
    std::string list;
    if (!fldl::ListJson(meta, nullptr, pass, {}, list, err))
    {
        Failed(p->head.list + ": the list: " + err);
        return;
    }
    p->head.listHash = Hex(render::Fnv(list.data(), list.size()));
    const std::string scene = p->Text(o, std::move(items), std::move(holes));
    if (!WriteText(g_folder + "\\" + p->head.list, list) || !WriteText(g_folder + "\\" + meta.record, scene))
    {
        Failed("cannot write " + g_folder + "\\" + meta.record);
        Stop();
        return;
    }
    g_last = meta.record;
    ++g_written;
    if (g_take)
        g_result = "written";
    if (g_left > 0 && --g_left == 0)
        Stop();
}

void Stands(const char* id, Rank rank)
{
    if (!id)
        return;
    for (Stood& s : g_stood)
        if (!s.id || s.id == id || std::strcmp(s.id, id) == 0)
        {
            s.id = id, s.rank = rank, s.at = g_frame;
            return;
        }
}
void Frame() { ++g_frame; }
bool Wants(const char* id) { return g_on && g_take && id && g_takePage == id; }
void Amend(const void* model)
{
    if (g_pending && model)
        g_pending->Recopy(model);
}
// What a take names (page_record.h Command): `named` (page=) when it stands, else by rank; empty: none stands.
static std::string TakeTarget(const char* standing, const std::string& named)
{
    const Stood* modal = nullptr;
    const Stood* surface = nullptr;
    for (const Stood& s : g_stood)
    {
        if (!s.id || g_frame - s.at > 1)
            continue;
        if (!named.empty() && named == s.id)
            return named;
        if (s.rank == Rank::Modal && (!modal || s.at > modal->at))
            modal = &s;
        if (s.rank == Rank::Surface && (!surface || s.at > surface->at))
            surface = &s;
    }
    if (!named.empty())
        return standing && named == standing ? named : std::string();
    if (modal)
        return modal->id;
    if (standing)
        return standing;
    return surface ? surface->id : std::string();
}

// Makes each folder on the way; false: the folder does not stand after it.
static bool MakeFolder(const std::string& folder)
{
    for (size_t at = folder.find_first_of("\\/", 3);; at = folder.find_first_of("\\/", at + 1)) // (each folder on the way)
    {
        CreateDirectoryA(folder.substr(0, at).c_str(), nullptr);
        if (at == std::string::npos)
            break;
    }
    const DWORD attr = GetFileAttributesA(folder.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}
static std::string ReadFolder(std::istream& in)
{
    std::string folder;
    in >> std::ws;
    if (in.peek() == '"')
        in.get(), std::getline(in, folder, '"');
    else
        in >> folder;
    return folder;
}

std::string Command(std::istream& in, const char* standing)
{
    std::string a, folder, name;
    in >> a;
    if (a.empty())
    {
        char b[192];
        snprintf(b, sizeof b, "page scene on=%d auto=%d left=%d written=%d skipped=%d failed=%d take=%s last=", g_on ? 1 : 0, g_left < 0 ? 1 : 0,
                 g_left > 0 ? g_left : 0, g_written, g_skipped, g_failed, g_take ? "pending" : g_result.c_str());
        return b + (g_last.empty() ? std::string("-") : g_last) + " error=" + (g_error.empty() ? std::string("-") : g_error);
    }
    if (a == "off" || a == "0")
    {
        Stop();
        return "page scene off";
    }
    if (a == "take")
    {
        // `page scene take <folder> <stem> [walk=.. step=.. run=.. target=.. save=..]`: the standing page's next view, as
        // <folder>\<stem>.flpage.json + .fldl.json; the counters run on from the last arming (a walk's takes sum up)
        folder = ReadFolder(in);
        std::string stem;
        in >> stem;
        if (folder.empty() || stem.empty() || stem.find_first_of("\\/:*?\"<>|") != std::string::npos)
            return "page scene take <folder> <stem> [walk=<w> step=<s> run=<r> target=<t> save=<f> recorded=<UTC> page=<id>]";
        pagescene::Head o;
        std::string named; // page=<id>: the surface the walk names (the strip beside the page), else what stands (TakeTarget)
        for (std::string kv; in >> kv;)
        {
            const size_t eq = kv.find('=');
            const std::string k = kv.substr(0, eq), v = eq == std::string::npos ? std::string() : kv.substr(eq + 1);
            if (k == "page" && !v.empty())
            {
                named = v;
                continue;
            }
            // (recorded: the walk's own clock names the time, so the DLL reads no clock of its own for it - tools\test\clock_lint.py)
            std::string* to = k == "walk"       ? &o.walk
                              : k == "step"     ? &o.step
                              : k == "run"      ? &o.run
                              : k == "target"   ? &o.target
                              : k == "save"     ? &o.save
                              : k == "recorded" ? &o.recorded
                                                : nullptr;
            if (!to || v.empty())
                return "page scene take: unknown or empty " + kv + " (walk, step, run, target, save, recorded, page)";
            *to = v;
        }
        Stop();
        g_result = "none";
        const std::string page = TakeTarget(standing, named);
        if (page.empty() || !pagescene::WithModel(page, [](auto*) {}))
            return "page scene take: no view (" + (page.empty() ? (named.empty() ? std::string("no page") : named) : page) + ")"; // (a page with no recorded scene, or none)
        if (!MakeFolder(folder))
            return g_result = "failed", "page scene: cannot make " + folder;
        GameOrigin(o);
        g_origin = o, g_folder = folder, g_stem = stem, g_name = stem, g_build = hud2rec::BuildId();
        g_left = 1, g_take = true, g_on = true, g_takePage = page;
        return "page scene: take " + page + " -> " + folder + "\\" + stem + " (build " + g_build + ")";
    }
    const bool autoForm = a == "auto";
    const int frames = autoForm ? -1 : atoi(a.c_str());
    folder = ReadFolder(in);
    in >> name;
    if ((!autoForm && (frames < 1 || frames > 200)) || folder.empty())
        return "page scene <1..200> <folder> [<name>] | auto <folder> [<name>] | take <folder> <stem> [walk=.. step=..] | off | (bare: the state)";
    if (!MakeFolder(folder))
        return "page scene: cannot make " + folder;
    Stop();
    g_origin = pagescene::Head(), GameOrigin(g_origin);
    g_folder = folder, g_name = name.empty() ? "page" : name, g_build = hud2rec::BuildId();
    g_written = g_failed = g_skipped = 0, g_last.clear(), g_error.clear(), g_result = "-";
    g_left = frames, g_on = true;
    return "page scene: " + std::string(autoForm ? "auto" : std::to_string(frames) + " frames") + " -> " + folder + " (build " + g_build + ")";
}
} // namespace pagerec
