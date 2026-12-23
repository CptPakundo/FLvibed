// HUD 2's frame recorder (hud2_record.h).
#include "hud2_record.h"

#include "game/fontraster.h"
#include "game/render.h"
#include "hud2_state_io.h"
#include "ui/glyphs.h"
#include "ui/hud2_kit.h"
#include "ui/hud2_kit_fldl.h"
#include "ui/uiopt.h"

#include <deque>
#include <istream>
#include <memory>

namespace hud2rec
{
bool g_on = false;

// the recording: what is left, where it goes, what came of it
static int g_left = 0, g_written = 0, g_skipped = 0, g_failed = 0;
// the last seconds kept (`hud2 bench record keep`): the span asked, the ring of records with each frame's time (ms, the game's answer the frame took)
static KeepRing<std::unique_ptr<hud2state::StateDoc>> g_keep; // (hud2_record.h KeepRing)
static void Arm() { g_on = g_left > 0 || g_keep.Span() > 0; }
static std::string g_folder, g_name, g_build, g_last, g_error;
// the frame being recorded: its record (Update's half done: g_pending), the two passes copied before their End
static std::unique_ptr<hud2state::StateDoc> g_doc;
static bool g_pending = false;
static fldl::Pass g_under, g_over;
static bool g_underCopied = false, g_overCopied = false;
static std::vector<std::unique_ptr<fldl::Texture>> g_textures;
static std::vector<hud2state::LayerPrint> g_underPrints, g_overPrints;
// the game's host the tape's wrappers answer from, and the half being taped
static hud2::FrameHost g_game;
static Half g_half = Half::None;

static std::string Hex(unsigned long long h)
{
    char b[24];
    snprintf(b, sizeof b, "%016llx", h);
    return b;
}

static void Drop()
{
    g_doc.reset();
    g_pending = g_underCopied = g_overCopied = false;
    g_textures.clear();
    g_underPrints.clear(), g_overPrints.clear();
    g_half = Half::None;
    hud2kit::SetShipListener(nullptr);
}

// The recording stopped (the kept seconds go on).
static void StopRecording(const char* why)
{
    if (!g_on && !g_pending)
        return;
    if (g_left > 0 && why)
        g_error = why;
    g_left = 0;
    Arm();
    Drop();
}
static void PassStop(const char* why); // (the kit's passes, below)
void Stop(const char* why)
{
    g_keep.Span(0);
    StopRecording(why);
    PassStop(why);
}

// ---------------------------------------------------------------- the tape
static hud2state::Tape* Taping()
{
    if (!g_doc)
        return nullptr;
    return g_half == Half::Step ? &g_doc->update.tape : g_half == Half::Draw ? &g_doc->render.tape : nullptr;
}
static u32 TickMs()
{
    const u32 v = g_game.tickMs ? g_game.tickMs() : 0;
    if (hud2state::Tape* t = Taping())
        t->tickMs.push_back(v);
    return v;
}
static unsigned long long TickMs64()
{
    const unsigned long long v = g_game.tickMs64 ? g_game.tickMs64() : 0;
    if (hud2state::Tape* t = Taping())
        t->tickMs64.push_back(v);
    return v;
}
static double Seconds()
{
    const double v = g_game.seconds ? g_game.seconds() : 0;
    if (hud2state::Tape* t = Taping())
        t->seconds.push_back(v);
    return v;
}
static bool Typing()
{
    const bool v = g_game.typing && g_game.typing();
    if (hud2state::Tape* t = Taping())
        t->typing.push_back(v ? 1 : 0);
    return v;
}
static int HotHovered()
{
    const int v = g_game.hotHovered ? g_game.hotHovered() : -1;
    if (hud2state::Tape* t = Taping())
        t->hovered.push_back(v);
    return v;
}
static void HotStart(bool on)
{
    if (g_game.hotStart)
        g_game.hotStart(on);
    if (g_doc && g_half == Half::Draw)
        g_doc->render.hotOn = on ? 1 : 0;
}
static void HotRectOf(int slot, float x0, float y0, float x1, float y1)
{
    if (g_game.hotRect)
        g_game.hotRect(slot, x0, y0, x1, y1);
    if (g_doc && g_half == Half::Draw)
        g_doc->render.hot.push_back({slot, x0, y0, x1, y1});
}

hud2::FrameHost Host(const hud2::FrameHost& game)
{
    g_game = game;
    hud2::FrameHost h;
    h.tickMs = TickMs, h.tickMs64 = TickMs64, h.seconds = Seconds, h.typing = Typing;
    h.hotStart = HotStart, h.hotRect = HotRectOf, h.hotHovered = HotHovered;
    return h;
}
// the kit's ship outlines asked while a half is taped (hud2_kit.h SetShipListener; hud2_state_io.h Tape::ships)
static void ShipAsked(bool answered)
{
    if (hud2state::Tape* t = Taping())
        t->ships.push_back(answered ? 1 : 0);
}
void Tape(Half half)
{
    g_half = g_doc ? half : Half::None;
    if (hud2state::Tape* t = Taping())
        if (t->ships.empty())
            t->ships.push_back(1); // (this half taped for them)
    hud2kit::SetShipListener(g_half != Half::None ? ShipAsked : nullptr);
}

// ---------------------------------------------------------------- the frame's halves
void BeforeStep(const hud2::FrameIn& in, const hud2::FrameState& st, hud2::Phase phase, const hud2::StartOut& start)
{
    if (g_pending)
        ++g_skipped; // (the last frame's Render never came: dropped)
    Drop();
    g_doc = std::make_unique<hud2state::StateDoc>();
    g_doc->priv = true, g_doc->build = g_build, g_doc->state = g_name, g_doc->frame = static_cast<unsigned>(g_written);
    g_doc->in = in, g_doc->st = st;
    g_doc->update.phase = phase, g_doc->update.start = start;
}

void AfterStep(const hud2::StepOut& out)
{
    if (!g_doc)
        return;
    g_doc->update.step = out;
    g_half = Half::None;
    g_pending = true;
}

// The kit's open pass copied (its textures described) with every layer's kitdump print.
static bool CopyPass(fldl::Pass& to, std::vector<hud2state::LayerPrint>& prints)
{
    std::string err;
    if (!fldl::CopyOpenPass(to, g_textures, err))
    {
        g_error = "pass not copied: " + err;
        return false;
    }
    const hud2kit::OpenPass p = hud2kit::PassNow();
    prints.clear();
    for (int li = 0; li < hud2kit::LCount; ++li)
        prints.push_back({static_cast<unsigned>(p.layers[li].v.size()), Hex(fldl::LayerHash(p.layers[li].v))});
    return true;
}

void Under(bool drawn, int sw, int sh, int px, const bool back[2], const hud2::FrameState& st)
{
    if (!g_pending || !g_doc)
        return;
    hud2state::UnderRec& u = g_doc->under;
    u.drawn = drawn, u.sw = sw, u.sh = sh, u.px = px;
    for (int i = 0; i < 2; ++i)
        u.back[i] = back[i], u.viewBack[i] = st.viewBack[i];
    if (g_left <= 0) // (kept, not recorded: no list is written, the pass is not copied)
        return;
    g_underCopied = drawn && CopyPass(g_under, g_underPrints);
    if (drawn && !g_underCopied)
        ++g_failed, Drop();
}

void BeforeDraw(const hud2::DrawIn& in, const hud2::FrameState& st, int sw, int sh, int askPx, int drawPx, bool iconsReady)
{
    if (!g_pending || !g_doc)
        return;
    g_doc->draw = in;
    hud2state::RenderRec& r = g_doc->render;
    r.drawn = true, r.sw = sw, r.sh = sh, r.askPx = askPx, r.drawPx = drawPx, r.iconsReady = iconsReady;
    r.kitExtra = hud2kit::AddedChars();
    r.st = st;
}

void LookPrint(const std::string& print)
{
    if (g_pending && g_doc)
        g_doc->render.lookPrint = print;
}

void BeforeEnd()
{
    g_half = Half::None;
    if (!g_pending || !g_doc || g_left <= 0)
        return;
    g_overCopied = CopyPass(g_over, g_overPrints);
    if (!g_overCopied)
        ++g_failed, Drop();
}

static bool WriteText(const std::string& path, const std::string& text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") != 0 || !f)
        return false;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && ok;
}

// The recorded frame's two files (its list first: a record names its list, and a record is never left without one).
static void WriteFrame()
{
    hud2state::StateDoc& d = *g_doc;
    char base[160];
    // (not FORMAT.md's <state>@<W>x<H>: a name@... reads as an e-mail address to the commit hook, and a fixture is committed)
    snprintf(base, sizeof base, "%s_%dx%d_f%u", g_name.c_str(), d.render.sw, d.render.sh, d.frame);
    const std::string recordFile = std::string(base) + ".flstate.json", listFile = std::string(base) + ".fldl.json";
    // the inputs' fingerprint: Render's input and record as the writer writes them, alone in one object
    hud2state::Writer w;
    w.Open(nullptr, '{');
    w("draw_in", d.draw), w("render", d.render);
    w.Close('}', true);
    d.list.inputs = Hex(render::Fnv(w.out.data(), w.out.size()));
    fldl::Meta meta;
    meta.state = g_name, meta.buildGame = d.build, meta.priv = true, meta.record = recordFile, meta.inputs = d.list.inputs;
    std::string list, err;
    if (!fldl::ListJson(meta, g_underCopied ? &g_under : nullptr, g_over, {}, list, err))
    {
        g_error = std::string(base) + ": the list: " + err;
        ++g_failed;
        return;
    }
    d.list.file = listFile, d.list.hash = Hex(render::Fnv(list.data(), list.size()));
    for (const fldl::Pass* p : {g_underCopied ? &g_under : nullptr, &g_over})
        for (int li = 0; p && li < hud2kit::LCount; ++li)
        {
            const fldl::Texture* t = p->tex[li];
            if (!t || !t->font)
                continue;
            bool seen = false;
            for (const hud2state::SetPrint& s : d.list.sets)
                seen = seen || s.name == t->set;
            if (!seen)
                d.list.sets.push_back({t->set, Hex(render::Fnv(t->print.data(), t->print.size()))});
        }
    d.list.under = g_underCopied ? g_underPrints : std::vector<hud2state::LayerPrint>();
    d.list.over = g_overPrints;
    const std::string record = hud2state::Write(d);
    if (!WriteText(g_folder + "\\" + listFile, list) || !WriteText(g_folder + "\\" + recordFile, record))
    {
        g_error = "cannot write " + g_folder + "\\" + std::string(base) + ".*";
        ++g_failed;
        g_left = 0; // (the recording stops; the kept seconds go on)
        return;
    }
    g_last = recordFile;
    ++g_written;
    if (--g_left <= 0)
        g_left = 0;
}

void FrameDone()
{
    if (!g_pending || !g_doc)
        return;
    if (g_left > 0 && g_overCopied)
        WriteFrame();
    if (g_keep.Span() > 0)
    {
        // the record joins the ring as it is (moved, not copied), with the frame's time: the game's own answer the frame's
        // Step took (its tape's first tickMs64; no clock is read here), else none (the ring places it by its dt)
        const hud2state::StateDoc& d = *g_doc;
        const bool clocked = !d.update.tape.tickMs64.empty();
        const unsigned long long at = clocked ? d.update.tape.tickMs64.front() : 0;
        const float dt = d.in.dt;
        g_keep.Add(clocked, at, dt, std::move(g_doc));
    }
    Drop();
    Arm();
}

// ---------------------------------------------------------------- the verb
std::string BuildId()
{
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring path = exe;
    path = path.substr(0, path.find_last_of(L"\\/") + 1) + L"FLvibed.build.txt";
    FILE* f = nullptr;
    std::string id;
    if (_wfopen_s(&f, path.c_str(), L"rb") == 0 && f)
    {
        char b[128] = {};
        if (fgets(b, sizeof b, f))
            for (const char* c = b; *c && *c != ' ' && *c != '\r' && *c != '\n'; ++c)
                id += *c;
        fclose(f);
    }
    return id.empty() ? "unknown" : id; // (deploy.ps1 writes FLvibed.build.txt beside the DLL)
}

// Makes the folder and each folder on its way; false when it is not a folder after.
static bool MakeFolder(const std::string& folder)
{
    for (size_t at = folder.find_first_of("\\/", 3);; at = folder.find_first_of("\\/", at + 1))
    {
        CreateDirectoryA(folder.substr(0, at).c_str(), nullptr);
        if (at == std::string::npos)
            break;
    }
    const DWORD attr = GetFileAttributesA(folder.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}
static std::string FolderArg(std::istream& in)
{
    std::string folder;
    in >> std::ws;
    if (in.peek() == '"')
        in.get(), std::getline(in, folder, '"');
    else
        in >> folder;
    return folder;
}

std::string Keep(std::istream& in, const std::string& defaultName)
{
    std::string n;
    in >> n;
    char b[200];
    if (n.empty())
    {
        snprintf(b, sizeof b, "bench keep seconds=%d frames=%zu span=%.2fs", g_keep.Span(), g_keep.Size(), g_keep.Seconds());
        return b;
    }
    if (n == "save")
    {
        const std::string folder = FolderArg(in);
        std::string name;
        in >> name;
        if (folder.empty())
            return "hud2 bench record keep save <folder> [<name>]";
        if (g_keep.Empty())
            return "bench keep: nothing kept (hud2 bench record keep <seconds> first)";
        if (!MakeFolder(folder))
            return "bench keep: cannot make " + folder;
        if (name.empty())
            name = defaultName + "_kept";
        const std::string build = BuildId();
        unsigned k = 0;
        for (auto& e : g_keep.Items())
        {
            hud2state::StateDoc& d = *e.second;
            d.state = name, d.frame = k, d.build = build;
            snprintf(b, sizeof b, "%s_%dx%d_f%u.flstate.json", name.c_str(), d.render.sw, d.render.sh, k);
            if (!WriteText(folder + "\\" + b, hud2state::Write(d)))
                return "bench keep: cannot write " + folder + "\\" + b + " (" + std::to_string(k) + " written)";
            ++k;
        }
        snprintf(b, sizeof b, "bench keep: saved %u frames (%.2f s) of ", k, g_keep.Seconds());
        return b + name + " -> " + folder + " (no lists: the bench draws them)";
    }
    const int seconds = atoi(n.c_str());
    if (seconds <= 0)
    {
        g_keep.Span(0);
        Arm();
        return "bench keep off";
    }
    if (seconds > 30)
        return "hud2 bench record keep <1..30> | save <folder> [<name>] | 0 | (bare: the state)";
    g_keep.Span(seconds);
    Arm();
    return "bench keep: the last " + std::to_string(seconds) + " s of live frames, in memory (hud2 bench record keep save <folder> writes them)";
}

std::string Command(std::istream& in, const std::string& defaultName)
{
    std::string n, folder, name;
    in >> n;
    if (n.empty())
    {
        char b[160];
        snprintf(b, sizeof b, "bench record left=%d written=%d skipped=%d failed=%d pending=%d last=", g_left, g_written,
                 g_skipped, g_failed, g_pending ? 1 : 0);
        return b + (g_last.empty() ? std::string("-") : g_last) + " error=" + (g_error.empty() ? std::string("-") : g_error);
    }
    if (n == "keep") // hud2 bench record keep ...: the last seconds (Keep)
        return Keep(in, defaultName);
    const int frames = atoi(n.c_str());
    if (frames <= 0)
    {
        StopRecording("stopped");
        return "bench record off";
    }
    folder = FolderArg(in);
    in >> name;
    if (frames > 3600 || folder.empty())
        return "hud2 bench record <1..3600> <folder> [<name>] | 0 | keep ... | (bare: the state)";
    if (!MakeFolder(folder))
        return "bench record: cannot make " + folder;
    StopRecording(nullptr);
    g_folder = folder, g_name = name.empty() ? defaultName : name, g_build = BuildId();
    g_written = g_skipped = g_failed = 0, g_last.clear(), g_error.clear();
    g_left = frames;
    Arm();
    return "bench record: the next " + std::to_string(frames) + " frames of " + g_name + " -> " + folder + " (build " + g_build + ")";
}

// ---------------------------------------------------------------- the kit's passes (`hud2 bench passes`)
static int g_pLeft = 0, g_pWritten = 0, g_pSame = 0, g_pFailed = 0;
static unsigned g_pFrame = 0, g_pInFrame = 0;
static bool g_pStarted = false; // the recording's first frame began (PassFrame)
static std::string g_pFolder, g_pName, g_pBuild, g_pLast, g_pError;
static std::vector<std::string> g_pSeen; // the drawn content of every pass written (its layers' hashes and textures)

bool PassesOn() { return g_pLeft > 0; }

static void PassStop(const char* why)
{
    if (g_pLeft > 0 && why)
        g_pError = why;
    g_pLeft = 0;
    hud2kit::SetPassListener(nullptr);
    render::SetPassListener(nullptr);
}

static void PassWrite(hud2state::PassDoc& d);

// The kit's listener: the pass End is about to draw, still open
static void PassEnded()
{
    if (g_pLeft <= 0)
        return;
    const unsigned at = g_pInFrame++;
    fldl::Pass p;
    std::vector<std::unique_ptr<fldl::Texture>> textures;
    std::string err;
    if (!fldl::CopyOpenPass(p, textures, err))
    {
        ++g_pFailed, g_pError = "pass not copied: " + err;
        return;
    }
    hud2state::PassDoc d;
    d.priv = true, d.build = g_pBuild, d.name = g_pName, d.kind = "kit", d.frame = g_pFrame, d.pass = at;
    d.sw = p.sw, d.sh = p.sh, d.textPx = hud2kit::TextPx(), d.keepDestAlpha = p.keepDestAlpha;
    d.family = static_cast<int>(glyphs::Current()), d.glyphLook = uiopt::Get().glyphLook;
    d.icons = hud2kit::StateNow().icons, d.extra = hud2kit::AddedChars();
    PassLayersOf(p, &hud2kit::PassNow().layers[hud2kit::LShip].v, d.layers);
    PassWrite(d);
}

// core's immediate drawer's listener (render::End: FLvibed's own drawing outside the kit - the options page's button on the
// game's Options screen, the prompts, the cues): its batches as layers, a font described as the kit's, an image by name
static void RenderEnded(const std::vector<render::OpenBatch>& batches)
{
    if (g_pLeft <= 0)
        return;
    hud2state::PassDoc d;
    d.priv = true, d.build = g_pBuild, d.name = g_pName, d.kind = "render", d.frame = g_pFrame, d.pass = g_pInFrame++;
    render::ScreenSize(d.sw, d.sh);
    for (size_t i = 0; i < batches.size(); ++i)
    {
        const render::OpenBatch& b = batches[i];
        hud2state::PassLayer l;
        l.layer = static_cast<int>(i), l.count = static_cast<unsigned>(b.count), l.additive = b.additive, l.linear = b.linear;
        const size_t bytes = b.count * sizeof(hud2kit::Vertex);
        l.hash = Hex(render::Fnv(b.verts, bytes));
        l.verts = hud2state::HexOf(b.verts, bytes);
        if (const render::Font* f = render::FontOfTexture(b.texture))
        {
            l.tex.set = fldl::SetName(f->face, f->px, f->weight), l.tex.font = true, l.tex.w = f->texW, l.tex.h = f->texH;
            l.tex.face = f->face, l.tex.px = f->px, l.tex.weight = f->weight, l.tex.print = render::FontPrintOf(*f), l.tex.chars = f->chars;
        }
        else
            l.tex.set = "image";
        d.layers.push_back(std::move(l));
    }
    PassWrite(d);
}

static void PassWrite(hud2state::PassDoc& d)
{
    // a pass already written in this recording (a still menu draws the same pass every frame): counted, not written again
    std::string content = d.kind + " " + std::to_string(d.sw) + "x" + std::to_string(d.sh) + (d.keepDestAlpha ? "k" : "");
    for (const hud2state::PassLayer& l : d.layers)
        content += " " + std::to_string(l.layer) + ":" + l.hash + ":" + l.tex.set + ":" + l.tex.print + (l.additive ? "a" : "") + (l.linear ? "l" : "");
    for (const std::string& s : g_pSeen)
        if (s == content)
            return void(++g_pSame);
    char base[200];
    snprintf(base, sizeof base, "%s_%dx%d_f%u_p%u%s.flpass.json", g_pName.c_str(), d.sw, d.sh, d.frame, d.pass, d.kind == "render" ? "_r" : "");
    if (!WriteText(g_pFolder + "\\" + base, hud2state::WriteAs(d)))
    {
        ++g_pFailed;
        return PassStop(("cannot write " + g_pFolder + "\\" + base).c_str());
    }
    g_pSeen.push_back(std::move(content));
    g_pLast = base;
    ++g_pWritten;
}

void PassFrame()
{
    if (g_pLeft <= 0)
        return;
    g_pInFrame = 0;
    if (!g_pStarted)
        g_pStarted = true; // (frame 0: the first frame after the verb)
    else if (++g_pFrame, --g_pLeft <= 0)
        PassStop(nullptr);
}

std::string Passes(std::istream& in, const std::string& defaultName)
{
    std::string n, name;
    in >> n;
    if (n.empty())
    {
        char b[200];
        snprintf(b, sizeof b, "bench passes left=%d written=%d same=%d failed=%d frame=%u last=", g_pLeft, g_pWritten, g_pSame,
                 g_pFailed, g_pFrame);
        return b + (g_pLast.empty() ? std::string("-") : g_pLast) + " error=" + (g_pError.empty() ? std::string("-") : g_pError);
    }
    const int frames = atoi(n.c_str());
    if (frames <= 0)
    {
        PassStop("stopped");
        return "bench passes off";
    }
    const std::string folder = FolderArg(in);
    in >> name;
    if (frames > 600 || folder.empty())
        return "hud2 bench passes <1..600> <folder> [<name>] | 0 | (bare: the state)";
    if (!MakeFolder(folder))
        return "bench passes: cannot make " + folder;
    PassStop(nullptr);
    g_pFolder = folder, g_pName = name.empty() ? defaultName : name, g_pBuild = BuildId();
    g_pWritten = g_pSame = g_pFailed = 0, g_pFrame = g_pInFrame = 0, g_pStarted = false, g_pLast.clear(), g_pError.clear();
    g_pSeen.clear();
    g_pLeft = frames;
    hud2kit::SetPassListener(PassEnded);
    render::SetPassListener(RenderEnded);
    return "bench passes: the kit's passes of the next " + std::to_string(frames) + " frames of " + g_pName + " -> " + folder +
           " (build " + g_pBuild + ")";
}
} // namespace hud2rec
