// FLvibed design bench - HUD 2's page views from recorded scenes: hud2_pages.h.
#include "hud2_pages.h"

#include "../kitlist.h"
#include "../replay.h"
#include "../../../modules/hud/src/pages/page_scene.h"
#include "../../../modules/hud/src/skinkit.h"
#include "game/textfit.h"

#include <cmath>
#include <cstdio>
#include <map>

// the views (each declared in its page's header; declared here so the bench needs nothing of the runtime)
#define FLV_VIEW(ns) namespace ns { void View(const page::ViewIn&, const void*, page::PageState&, page::ViewOut&); }
FLV_VIEW(infopage) FLV_VIEW(mlogpage) FLV_VIEW(deathpage) FLV_VIEW(statuspage) FLV_VIEW(inventorypage) FLV_VIEW(pricespage)
FLV_VIEW(repairpage) FLV_VIEW(shiptradepage) FLV_VIEW(marketpage) FLV_VIEW(boardpage)
#undef FLV_VIEW

namespace benchpages
{
namespace
{
using ViewFn = void (*)(const page::ViewIn&, const void*, page::PageState&, page::ViewOut&);
// The view a page's id draws with (its PageDesc's: pages\<family>\<name>_page.cpp)
ViewFn ViewOf(const std::string& page)
{
    static const std::map<std::string, ViewFn> kViews = {
        {"jobs", boardpage::View},  {"news", boardpage::View},         {"info", infopage::View},     {"log", mlogpage::View},
        {"death", deathpage::View}, {"inventory", inventorypage::View}, {"market", marketpage::View}, {"prices", pricespage::View},
        {"repair", repairpage::View}, {"shiptrade", shiptradepage::View}, {"status", statuspage::View},
        {navscene::kSceneId, navscene::RecordView}, {nnstrip::kSceneId, nnstrip::StripView}}; // (no pages: navmap_record.h, nnstrip_view.h)
    const auto it = kViews.find(page);
    return it == kViews.end() ? nullptr : it->second;
}

// The clock's tape (the marquees' answers in the game's order; the kit takes a plain function)
const std::vector<double>* g_tape = nullptr;
size_t g_at = 0;
bool g_short = false;
double Tape()
{
    if (!g_tape || g_at >= g_tape->size())
        return g_short = true, g_tape && !g_tape->empty() ? g_tape->back() : 0.0;
    return (*g_tape)[g_at++];
}

std::string F(double v)
{
    char b[32];
    snprintf(b, sizeof b, "%.3f", v);
    return b;
}
void Line(Verdict& out, int& kindCount, const std::string& s)
{
    ++out.differences;
    if (++kindCount <= 6)
        out.lines.push_back(s);
}

const char* const kLayer[hud2kit::LCount] = {"shapes", "iconBig", "iconSmall", "textSmall", "textBig", "caption"};

void CompareLists(const benchreplay::ListRead& g, const benchreplay::ListRead& b, Verdict& out)
{
    bool exact = true;
    for (int li = 0; li < hud2kit::LCount; ++li)
    {
        const benchreplay::ListLayer& a = g.over.layers[li];
        const benchreplay::ListLayer& c = b.over.layers[li];
        int count = 0;
        if (a.x.size() != c.x.size())
        {
            Line(out, count, std::string(kLayer[li]) + ": " + std::to_string(a.x.size()) + " vertices in the game's list, " + std::to_string(c.x.size()) + " in the bench's");
            exact = false;
            continue;
        }
        for (size_t i = 0; i < a.x.size(); ++i)
        {
            const float dx = std::fabs(a.x[i] - c.x[i]), dy = std::fabs(a.y[i] - c.y[i]);
            out.maxMove = std::max(out.maxMove, std::max(dx, dy));
            exact = exact && a.x[i] == c.x[i] && a.y[i] == c.y[i] && a.u[i] == c.u[i] && a.v[i] == c.v[i];
            if (dx > 0.01f || dy > 0.01f || a.color[i] != c.color[i] || a.tex[i] != c.tex[i] || std::fabs(a.u[i] - c.u[i]) > 1e-4f ||
                std::fabs(a.v[i] - c.v[i]) > 1e-4f)
                Line(out, count, std::string(kLayer[li]) + " vertex " + std::to_string(i) + ": game " + F(a.x[i]) + "," + F(a.y[i]) + " " + a.tex[i] +
                                     " colour " + std::to_string(a.color[i]) + ", bench " + F(c.x[i]) + "," + F(c.y[i]) + " " + c.tex[i] +
                                     " colour " + std::to_string(c.color[i]));
        }
    }
    out.exact = exact;
}

// Items by content; a designed unit's id by its order of first appearance (the game's recorder may count from the shell's).
void CompareItems(const std::vector<pagescene::Item>& g, const std::vector<pagescene::Item>& b, Verdict& out)
{
    int count = 0;
    if (g.size() != b.size())
        Line(out, count, "items: " + std::to_string(g.size()) + " in the game's record, " + std::to_string(b.size()) + " in the bench's");
    std::map<int, int> ug, ub;
    auto unitOf = [](std::map<int, int>& m, int u) { return u == 0 ? 0 : m.emplace(u, static_cast<int>(m.size()) + 1).first->second; };
    for (size_t i = 0; i < std::min(g.size(), b.size()); ++i)
    {
        const pagescene::Item& x = g[i];
        const pagescene::Item& y = b[i];
        const bool same = x.kind == y.kind && std::fabs(x.x0 - y.x0) <= 0.01f && std::fabs(x.y0 - y.y0) <= 0.01f && std::fabs(x.x1 - y.x1) <= 0.01f &&
                          std::fabs(x.y1 - y.y1) <= 0.01f && std::fabs(x.size - y.size) <= 0.01f && std::fabs(x.alpha - y.alpha) <= 1e-4f &&
                          x.text == y.text && x.cut == y.cut && x.tag == y.tag && x.allow == y.allow && x.allowOwner == y.allowOwner &&
                          unitOf(ug, x.unit) == unitOf(ub, y.unit);
        if (!same)
            Line(out, count, "item " + std::to_string(i) + " (" + std::string(1, static_cast<char>(x.kind)) + " " + x.tag + "): game " + F(x.x0) + "," + F(x.y0) + "-" +
                                 F(x.x1) + "," + F(x.y1) + " cut " + std::to_string(x.cut) + ", bench " + F(y.x0) + "," + F(y.y0) + "-" + F(y.x1) + "," + F(y.y1) +
                                 " cut " + std::to_string(y.cut));
    }
}

void CompareOut(const pagescene::Out& g, const page::ViewOut& b, Verdict& out)
{
    int count = 0;
    if (std::fabs(g.used - b.used) > 0.01f)
        Line(out, count, "used: game " + F(g.used) + ", bench " + F(b.used));
    if (static_cast<int>(g.hits.size()) != std::min(b.nHits, page::ViewOut::kHits))
        Line(out, count, "hit boxes: " + std::to_string(g.hits.size()) + " in the game's, " + std::to_string(b.nHits) + " in the bench's");
    for (size_t i = 0; i < g.hits.size() && static_cast<int>(i) < b.nHits; ++i)
    {
        const page::Hit& x = g.hits[i];
        const page::Hit& y = b.hits[i];
        if (std::fabs(x.x0 - y.x0) > 0.01f || std::fabs(x.y0 - y.y0) > 0.01f || std::fabs(x.x1 - y.x1) > 0.01f || std::fabs(x.y1 - y.y1) > 0.01f ||
            x.action != y.action || x.arg != y.arg)
            Line(out, count, "hit " + std::to_string(i) + ": game action " + std::to_string(x.action) + " at " + F(x.x0) + "," + F(x.y0) + ", bench action " +
                                 std::to_string(y.action) + " at " + F(y.x0) + "," + F(y.y0));
    }
}

// The view drawn as the scene's pass had it; its slice compared with the game's.
template <class M>
void Draw(const pagescene::Scene<M>& s, ViewFn view, const std::string& gameListText, Verdict& out, std::string* benchListOut,
          Slice* sliceOut)
{
    const pagescene::Kit& k = s.kit;
    benchreplay::Unbind();
    textfit::g_floorH = k.floorH;
    kitlist::In().family = static_cast<glyphs::Family>(k.family);
    kitlist::In().glyphLook = k.glyphLook;
    kitlist::In().icons = k.icons;
    void* dev = kitlist::Device();
    kitlist::Take();
    // the kit as the game's pass found it: every character its atlases had gained, so the next Begin builds them in its order
    if (!hud2kit::Begin(dev, k.sw, k.sh, k.textPx))
        return out.lines.push_back("FAILED: the kit's Begin failed (no font)"), void();
    if (!k.extra.empty())
        hud2kit::Text(0, 0, k.extra, static_cast<float>(k.textPx), 0xFFFFFFFF);
    hud2kit::End();
    kitlist::Take();
    if (!hud2kit::Begin(dev, k.sw, k.sh, k.textPx))
        return out.lines.push_back("FAILED: the kit's Begin failed for the pass"), void();
    int count = 0;
    if (hud2kit::TextPx() != k.textPx)
        Line(out, count, "the kit draws at " + std::to_string(hud2kit::TextPx()) + " px, the game at " + std::to_string(k.textPx));
    hud2kit::SetAlpha(k.alpha);
    hud2kit::SetOffset(k.ox, k.oy);
    skinkit::SetScreen(s.in.W, k.skinH);
    // the marquees' table as the game's held it, its `seen` counted from this pass (the kit's reset rule reads the distance)
    hud2kit::Marquees table;
    const u32 now = hud2kit::StateNow().passes;
    for (const hud2state::MarqueeEntry& e : k.marquees)
    {
        hud2kit::MarqueeClock c = e.clock;
        if (c.seen)
            c.seen = c.seen + (now - k.passes);
        table.clocks[e.key] = c;
    }
    hud2kit::SetMarquees(&table);
    g_tape = &k.clock, g_at = 0, g_short = false;
    hud2kit::SetClock(Tape);
    std::vector<hud2kit::Drawn> rec;
    hud2kit::Record(&rec);
    hud2kit::RecordTag(k.tag.c_str());
    auto model = std::make_unique<M>(s.model);
    page::PageState st = s.state;
    if (st.wrapW >= 0)
    {
        st.wrapW = -1; // (INFO's layout of its text is a static of its view, info_view.cpp s_lines: laid out again, same width)
        out.notes.push_back("INFO's text laid out again (its view's layout cache, info_view.cpp s_lines)");
    }
    page::ViewIn in = s.in;
    in.share.drawn = nullptr;
    page::ViewOut vo;
    view(in, model.get(), st, vo);
    hud2kit::RecordTag(nullptr);
    hud2kit::Record(nullptr);
    fldl::Pass pass;
    std::vector<std::unique_ptr<fldl::Texture>> textures;
    std::string err;
    const bool copied = fldl::CopyOpenPass(pass, textures, err);
    hud2kit::End();
    kitlist::Take();
    hud2kit::SetClock(nullptr);
    benchreplay::Unbind();
    g_tape = nullptr;
    if (!copied)
        return out.lines.push_back("FAILED: the bench's pass not copied: " + err), void();
    pass.marks.clear();
    if (g_short || g_at != k.clock.size())
        Line(out, count, "the clock's tape: the game's view asked " + std::to_string(k.clock.size()) + " times, the bench's " +
                             (g_short ? "more" : std::to_string(g_at)));
    fldl::Meta meta;
    meta.state = s.head.page, meta.buildGame = s.head.build, meta.priv = true, meta.record = s.head.list;
    std::string benchList;
    if (!fldl::ListJson(meta, nullptr, pass, {}, benchList, err))
        return out.lines.push_back("FAILED: the bench's list: " + err), void();
    benchreplay::ListRead g, b;
    if (!benchreplay::ReadList(gameListText, g, err))
        return out.lines.push_back("FAILED: the game's list does not read: " + err), void();
    if (!benchreplay::ReadList(benchList, b, err))
        return out.lines.push_back("FAILED: the bench's list does not read: " + err), void();
    out.ok = true;
    CompareLists(g, b, out);
    std::vector<pagescene::Item> items;
    for (const hud2kit::Drawn& d : rec)
    {
        pagescene::Item it;
        it.kind = d.kind, it.x0 = d.x0, it.y0 = d.y0, it.x1 = d.x1, it.y1 = d.y1, it.size = d.size, it.alpha = d.alpha, it.text = d.text;
        it.cut = d.cut, it.tag = d.tag ? d.tag : "", it.unit = d.unit, it.allow = d.allow, it.allowOwner = d.allowOwner ? d.allowOwner : "";
        items.push_back(std::move(it));
    }
    CompareItems(s.items, items, out);
    CompareOut(s.out, vo, out);
    for (const pagescene::Hole& h : s.holes)
        out.holes.push_back(h.kind + " " + F(h.x0) + "," + F(h.y0) + "-" + F(h.x1) + "," + F(h.y1));
    if (benchListOut)
        *benchListOut = std::move(benchList);
    if (sliceOut) // (the textures move with their pointees: the pass's pointers stay good)
        sliceOut->pass = pass, sliceOut->textures = std::move(textures);
}

const hud2state::Json* Member(const hud2state::Json& o, const char* name)
{
    if (o.kind != hud2state::Json::Object)
        return nullptr;
    for (const auto& m : o.members)
        if (m.first == name)
            return &m.second;
    return nullptr;
}

// Every scene in a folder and the folders under it (a library: <target>\<walk>\<size>\, audit 306_)
void Scan(const std::string& folder, std::vector<std::string>& scenes)
{
    WIN32_FIND_DATAA fd;
    const HANDLE h = FindFirstFileA((folder + "\\*").c_str(), &fd);
    for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileA(h, &fd))
    {
        const std::string name = fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (name != "." && name != "..")
                Scan(folder + "\\" + name, scenes);
        }
        else if (name.size() > 12 && name.compare(name.size() - 12, 12, ".flpage.json") == 0)
            scenes.push_back(folder + "\\" + name);
    }
    if (h != INVALID_HANDLE_VALUE)
        FindClose(h);
}
bool ReadText(const std::string& path, std::string& out)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f)
        return false;
    out.clear();
    char buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        out.append(buf, n);
    fclose(f);
    return true;
}
} // namespace

void Replay(const std::string& sceneText, const std::string& gameListText, Verdict& out, std::string* benchList, Slice* slice)
{
    const benchreplay::GamePrecision fpu; // (the game's x87 precision while the view runs: replay.h)
    out = Verdict();
    hud2state::Json root;
    hud2state::JsonParser p{sceneText};
    const hud2state::Json* head = p.Value(root) ? Member(root, "head") : nullptr;
    const hud2state::Json* page = head ? Member(*head, "page") : nullptr;
    const hud2state::Json* mode = head ? Member(*head, "mode") : nullptr;
    if (!page || page->kind != hud2state::Json::String)
        return out.lines.push_back("FAILED: not a page scene (no head.page)"), void();
    out.page = page->text + (mode && mode->text != "0" ? "_m" + mode->text : "");
    const ViewFn view = ViewOf(page->text);
    const bool known = view && pagescene::WithModel(page->text, [&](auto* tag) {
        using M = std::remove_pointer_t<decltype(tag)>;
        auto s = std::make_unique<pagescene::Scene<M>>();
        std::string err;
        std::vector<std::string> missing;
        if (!hud2state::ReadAs(sceneText, *s, &err, nullptr, &missing))
            return out.lines.push_back("FAILED: the scene does not read: " + err), void();
        // the head's origin (bench U4) is not drawn from: a scene recorded before it was named is judged as before, and said so
        std::vector<std::string> drawn, origin;
        for (const std::string& m : missing)
            (m.rfind("head.", 0) == 0 ? origin : drawn).push_back(m);
        out.partial = !drawn.empty();
        if (out.partial)
            out.notes.push_back(benchreplay::PartialNote(drawn));
        if (!origin.empty())
            out.notes.push_back("its origin not named (recorded before audit 306_), " + benchreplay::PartialNote(origin));
        // a scene of another field list than this bench's is OLD: never judged (267_ 3.2)
        const std::string ms = pagescene::ModelSchema<M>(), ss = pagescene::SceneSchema<M>();
        if (!s->head.modelSchema.empty() && s->head.modelSchema != ms)
            out.old = true, out.lines.push_back("OLD: the model's schema " + s->head.modelSchema + ", this bench's " + ms);
        if (!s->head.sceneSchema.empty() && s->head.sceneSchema != ss)
            out.old = true, out.lines.push_back("OLD: the scene's schema " + s->head.sceneSchema + ", this bench's " + ss);
        if (out.old)
            return;
        Draw(*s, view, gameListText, out, benchList, slice);
    });
    if (!known)
        out.lines.push_back("FAILED: no view on the bench for page " + page->text);
}

int Main(int argc, char** argv)
{
    std::wstring install;
    std::string outDir;
    bool brief = false;
    std::vector<std::string> scenes;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--install" && i + 1 < argc)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end());
        }
        else if (a == "--out" && i + 1 < argc)
            outDir = argv[++i];
        else if (a == "--brief")
            brief = true;
        else if (a == "--schemas")
        {
            // this bench's schema ids per page (tools\bench\scene_check.py compares a library's heads with them)
            for (const char* page : {"jobs", "news", "info", "log", "death", "inventory", "market", "prices", "repair", "shiptrade", "status",
                                     navscene::kSceneId, nnstrip::kSceneId})
                pagescene::WithModel(page, [&](auto* tag) {
                    using M = std::remove_pointer_t<decltype(tag)>;
                    printf("schema %s %s %s\n", page, pagescene::ModelSchema<M>().c_str(), pagescene::SceneSchema<M>().c_str());
                });
            return 0;
        }
        else if (a.rfind("--", 0) == 0)
            return fprintf(stderr, "usage: flbench pages --install <game folder> [--out <folder>] [--brief] <scene.flpage.json | folder>... | --schemas\n"), 1;
        else if (a.size() > 12 && a.compare(a.size() - 12, 12, ".flpage.json") == 0)
            scenes.push_back(a);
        else
            Scan(a, scenes);
    }
    if (install.empty() || scenes.empty())
        return fprintf(stderr, "usage: flbench pages --install <game folder> [--out <folder>] [--brief] <scene.flpage.json | folder>... | --schemas\n"), 1;
    std::sort(scenes.begin(), scenes.end());
    std::string why;
    if (const int opened = kitlist::Open(kitlist::Source::Install, install, why))
        return fprintf(stderr, "flbench: refused: %s\n", why.c_str()), opened;
    int failed = 0, differing = 0, equal = 0, exact = 0, partial = 0, old = 0;
    std::map<std::string, int> perPage;
    std::map<std::string, std::string> holeKinds;
    std::string report;
    for (const std::string& path : scenes)
    {
        const std::string file = path.substr(path.find_last_of("\\/") + 1), dir = path.substr(0, path.size() - file.size());
        auto line = [&](const std::string& s)
        {
            report += s + "\n";
            if (!brief || s.rfind("  ", 0) != 0)
                printf("%s\n", s.c_str());
        };
        std::string scene, list;
        Verdict v;
        if (!ReadText(path, scene))
        {
            ++failed, line("FAILED " + file + ": cannot read it");
            continue;
        }
        const std::string listFile = file.substr(0, file.size() - 12) + ".fldl.json";
        if (!ReadText(dir + listFile, list))
        {
            ++failed, line("FAILED " + file + ": its list " + listFile + " is missing");
            continue;
        }
        Replay(scene, list, v, nullptr);
        if (v.old)
        {
            ++old, line("OLD " + file + ": " + v.lines[0]);
            continue;
        }
        if (!v.ok)
        {
            ++failed, line("FAILED " + file + ": " + (v.lines.empty() ? std::string("?") : v.lines[0]));
            continue;
        }
        const char* verdict = v.partial ? "PARTIAL" : v.differences ? "DIFFERS" : "EQUAL";
        v.partial ? ++partial : v.differences ? ++differing : (++equal, exact += v.exact ? 1 : 0);
        ++perPage[v.page];
        char b[96];
        snprintf(b, sizeof b, " (%d differences, largest move %.3f px%s)", v.differences, v.maxMove, v.exact ? ", bit for bit" : "");
        line(std::string(verdict) + " " + file + b);
        for (const std::string& s : v.lines)
            line("  " + s);
        for (const std::string& s : v.notes)
            line("  note: " + s);
        for (const std::string& h : v.holes)
            holeKinds.emplace(h.substr(0, h.find(' ')), v.page);
    }
    std::string pages;
    for (const auto& p : perPage)
        pages += (pages.empty() ? "" : ", ") + p.first + " " + std::to_string(p.second);
    std::string holes;
    for (const auto& h : holeKinds)
        holes += (holes.empty() ? "" : ", ") + h.first;
    char sum[256];
    snprintf(sum, sizeof sum, "flbench pages: %d scenes, %d equal (%d bit for bit), %d differ, %d partial, %d old, %d failed", static_cast<int>(scenes.size()),
             equal, exact, differing, partial, old, failed);
    report += std::string(sum) + "\npages: " + pages + "\nholes (drawn by the shell or the game, not judged): " + holes + "\n";
    printf("%s\npages: %s\nholes (drawn by the shell or the game, not judged): %s\n", sum, pages.c_str(), holes.c_str());
    if (!outDir.empty())
    {
        CreateDirectoryA(outDir.c_str(), nullptr);
        FILE* f = nullptr;
        if (fopen_s(&f, (outDir + "\\pages_report.txt").c_str(), "wb") == 0 && f)
            fwrite(report.data(), 1, report.size(), f), fclose(f);
    }
    return failed ? 5 : differing ? 4 : old ? 7 : partial ? 6 : 0;
}
} // namespace benchpages
