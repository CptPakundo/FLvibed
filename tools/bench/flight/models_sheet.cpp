// `flbench models`: an install's models drawn small over a frame of the game, as the threat sphere's marks, to judge whether a mark
// of 18 to 46 px shows which way its model points. Through the HUD's own store (modules\hud\src\h2\h2_modelpics.h): asked for, baked,
// put into its sheet, the nearest of its views laid by its turn.
//   flbench models --install <game folder> --reference <png> --patch x,y,w,h --out <png>
//                  [--ship <nickname>]... [--solar <nickname>]... [--sizes 18,24,32] [--lines baked,direct,louder,quieter,standin]
//                  [--height <screen's, 1080>] [--enlarge x,y,w,h,times,<png>]...
//   flbench models --install <game folder> --every [--sizes 45] [--height 1080]
// A row a model, in it a line a size and kind, eight views across in pairs to tell apart, then two that lie between the store's views.
// The lines: baked - as the HUD draws it; direct - the model itself at that very attitude (what the snap to a view costs); louder,
// quieter - the size reached by stretching the picture of the mark at rest (x 1.25, x 0.75); standin - with no picture. The ground is
// the patch of the frame named, repeated and mirrored, its pixels as they are. Beside the picture <png>.txt: what was read, the baking's
// time, the room, the vertices a mark and its time. --enlarge: a part of it, each pixel times x times. --every: every ship and solar of
// the install baked at each size, no picture: the times, the models not the same left and right, those with none.
// Exit 0 drawn, 1 arguments, 2 the install or a model refused.
#include "../../../core/clock.h"
#include "../../../core/game/flhash.h"
#include "../../../modules/hud/src/h2/h2_house.h"
#include "../../../modules/hud/src/h2/h2_modelpics.h"
#include "../../../modules/hud/src/h2_picread.h"
#include "../fldl_write.h"
#include "../kitlist.h"
#include "host.h"
#include "program.h"
#include "studies.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>

namespace flight
{
namespace
{
std::vector<std::string> Split(const std::string& s, char by)
{
    std::vector<std::string> r(1);
    for (char c : s)
        if (c == by)
            r.emplace_back();
        else
            r.back() += c;
    return r;
}
double MsSince(long long from) { return 1000.0 * (flclock::CostTicks() - from) / flclock::CostTicksPerSec(); }

// where the eye is, in the model's own frame: six pairs that must not be taken for each other, two attitudes between the store's views
struct ViewOf
{
    h2::Eye eye;
    const wchar_t* name;
};
constexpr ViewOf kViews[] = {{{0, 0, 0}, L"at you"},          {{180, 0, 0}, L"away"},          {{90, 0, 0}, L"right"},           {{270, 0, 0}, L"left"},
                             {{315, 22, 0}, L"left, at"},     {{225, 22, 0}, L"left, away"},   {{180, 90, 0}, L"from above"},    {{180, -90, 0}, L"from below"},
                             {{31, 12, 35}, L"turned, at"}, {{209, -33, -140}, L"turned, away"}};
constexpr int kCols = static_cast<int>(sizeof kViews / sizeof *kViews);
constexpr int LineH(int size) { return size + size / 2 + 8; } // (a line of marks, the trail of one above clear of the next)

enum LineKind { kBaked, kDirect, kLouder, kQuieter, kStandIn, kLineKinds };
constexpr const char* kLineNames[kLineKinds] = {"baked", "direct", "louder", "quieter", "standin"};

struct Loaded
{
    std::string nick;
    shipshape::Model m;
    h2::ModelAsk ask;
    double readMs = 0;
};

struct Spent
{
    double ms = 0;
    size_t verts = 0, marks = 0;
    std::string pics; // a line a picture
};

// the store at work for one ask, as the HUD's frames and its host do it; false: no picture
bool Serve(h2::ModelPics& store, const Loaded& lm, int px, float H, h2::ModelAt& out)
{
    h2::ModelAsk ask = lm.ask;
    ask.px = px;
    store.Step(H);
    (void)store.Want(ask, 0, out);
    (void)BakeModels(store);
    store.Step(H);
    return store.Want(ask, 0, out);
}

// the model baked at one very attitude: a picture of one view
void BakeDirect(const Loaded& lm, const h2::Eye& e, int px, h2::ModelPic& pic)
{
    h2::Cell c;
    const h2::CellModel cm = h2::CellModelOf(lm.m, lm.ask.ship);
    pic = h2::ModelPic();
    if (!h2::CellOf(cm, e, static_cast<float>(px), c))
        return;
    if (!h2::BakeCell(cm, e, c))
        return;
    pic.ask.px = pic.px = px, pic.w = c.w, pic.h = c.h, pic.mirrored = true, pic.views.resize(1);
    pic.views[0].w = c.w, pic.views[0].h = c.h;
    const h2::V3 a = h2::SeenBy(e, {0, 0, 1});
    pic.views[0].ahead = {a.x, a.y}, pic.views[0].toward = a.z;
    h2::LightsOf(cm, e, c, pic.lights);
    pic.views[0].lights = static_cast<int>(pic.lights.size());
    for (uint32_t t : c.argb)
        pic.texels.push_back(static_cast<uint16_t>(t >> 24 << 8 | (t & 0xFF)));
}

void Laid(const std::vector<h2::V>& from, const h2::Pose& pose, std::vector<h2::V>& to)
{
    for (h2::V v : from)
    {
        const h2::P p = pose.Of(v.x, v.y);
        v.x = p.x, v.y = p.y;
        to.push_back(v);
    }
}

// one line of marks, its middle at `y`; false: a mark with no picture
bool DrawLine(const Loaded& lm, int kind, int size, float H, float x0, float cell, float y, uint32_t rgb, Image& im, Spent& t)
{
    const float scale = kind == kLouder ? 1.25f : kind == kQuieter ? 0.75f : 1;
    const int px = static_cast<int>(size / scale + 0.5f);
    h2::Atlas at;
    h2::ModelPics store;
    h2::ModelAt m;
    h2::Lists ls;
    if (kind != kStandIn && !Serve(store, lm, px, H, m))
        return fprintf(stderr, "flbench models: %s\n", store.Text().c_str()), false;
    if (kind == kBaked)
        t.pics += "  " + lm.nick + " " + std::to_string(size) + " px: " + store.Text() + "\n";
    const h2::ModelSheet sheet = store.Sheet();
    const h2::V3 nose{0, 0, 1}, up{0, 1, 0};
    for (int v = 0; v < kCols; ++v)
    {
        const h2::Eye& e = kViews[v].eye;
        const h2::P p{x0 + (v + 0.5f) * cell, y};
        h2::Lists o;
        if (kind == kStandIn)
        {
            h2::Look look = h2::BaseLook();
            look.fam[h2::kFamFrame][0] = look.fam[h2::kFamFrame][1] = rgb; // (as the sphere paints its marks)
            const h2::FontSource fonts = Fonts();
            h2::Painter q(o, at, fonts, look, 1, 11, 1);
            const h2::ModelFace f = h2::StandInFace(e, nose, lm.ask.ship);
            h2::PaintStandIn(q, f, lm.ask.ship, static_cast<float>(size), o);
            for (int L = 0; L < h2::kLayers; ++L)
                Laid(o.v[L], f.At(p), ls.v[L]);
            continue;
        }
        if (kind == kDirect) // (a sheet of its own, that one picture in its first place)
        {
            h2::ModelPic d;
            BakeDirect(lm, e, size, d);
            if (!d.ok())
                return false;
            h2::ModelSheet one;
            one.h = h2::ModelSheet::kEngineRows + d.h;
            one.band[1] = {h2::ModelSheet::kEngineRows, d.h, d.texels.data(), d.w, d.h, 1};
            h2::ModelAt here;
            here.pic = &d, here.y = h2::ModelSheet::kEngineRows, here.sheetH = one.h;
            h2::PaintModel(here, h2::ModelFace(), rgb, 1, o);
            h2::Lists mark;
            Laid(o.v[h2::kLModel], h2::ModelFace().At(p, scale), mark.v[h2::kLModel]);
            ExecuteLists(mark, at, im, &one);
            continue;
        }
        const long long t0 = flclock::CostTicks();
        const h2::ModelFace f = h2::FaceOf(*m.pic, e, nose, up);
        h2::PaintModel(m, f, rgb, 1, o);
        if (kind == kBaked)
            t.ms += MsSince(t0), t.verts += o.Count(), ++t.marks;
        Laid(o.v[h2::kLModel], f.At(p, scale), ls.v[h2::kLModel]);
    }
    ExecuteLists(ls, at, im, &sheet);
    return true;
}

// every ship and solar of the install baked at `px`
std::string Every(const reticlelook::Files& files, int px, float H)
{
    h2picread::ModelStore& models = InstallModels();
    std::string s;
    char b[1024];
    for (const shipshape::Kind kind : {shipshape::Kind::Ship, shipshape::Kind::Solar})
    {
        const bool ship = kind == shipshape::Kind::Ship;
        double all = 0, worst = 0, uneven = 0;
        size_t made = 0, none = 0, both = 0, bytes = 0, most = 0;
        double work = 0; // (the most one view costs: h2_modelcell.h CellWork, held to kCellMost)
        std::string worstOf, workOf, oneSided, noneSaid;
        std::vector<int> rows;
        std::vector<double> stretch;
        int bin[6] = {};
        double read = 0, job = 0; // the longest of the jobs: the files' readings, the bakings'
        const long long tTable = flclock::CostTicks();
        const auto& table = shipshape::TableOf(models.tables, files, kind).rows; // (read by the first job that asks for one of its kind)
        const double tableMs = MsSince(tTable);
        for (const auto& [id, row] : table)
        {
            h2picread::ModelRead r;
            r.ask = {id, ship, px}, r.rows = h2::ModelSheet::kMost; // (whole: what it needs, not what it gets)
            const long long tRead = flclock::CostTicks();
            const std::shared_ptr<const shipshape::Model> model = models.Of(files, kind, id);
            read = std::max(read, MsSince(tRead));
            while (!h2picread::ModelJob(files, models, r))
                ;
            h2::ModelPic& pic = r.bake->pic;
            const double ms = pic.ms;
            job = std::max(job, static_cast<double>(pic.job));
            const shipshape::Model& m = *model;
            if (!pic.ok())
            {
                if (m.ok() && m.tris.size() >= 3) // (its file reads: what else stands in its way)
                    noneSaid += "  none of " + row.nick + ", " + pic.why + ", its longest job " + std::to_string(static_cast<int>(pic.job + 0.5f)) + " ms\n";
                ++none;
                continue;
            }
            const h2::CellModel cm = h2::CellModelOf(m, ship);
            for (const h2::Eye& e : {h2::Eye{0, 0, 0}, h2::Eye{60, 22, 0}, h2::Eye{90, 0, 0}, h2::Eye{130, -44, 0}, h2::Eye{0, 90, 0}})
                if (h2::Cell c; h2::CellOf(cm, e, static_cast<float>(px), c))
                    if (const double n = h2::CellWork(cm, e, c); n > work)
                        work = n, workOf = row.nick + ", " + std::to_string(m.tris.size() / 3) + " triangles";
            ++made, all += ms, bytes += pic.Bytes(), most = std::max(most, pic.Bytes()), rows.push_back(pic.h);
            if (pic.h > h2::ModelPics::RowsAt(H)) // (as the HUD bakes it)
            {
                h2::BakeModelPic(m, {id, ship, px}, h2::ModelPics::RowsAt(H), pic);
                stretch.push_back(pic.ok() ? static_cast<double>(px) / pic.px : 99);
            }
            if (ms > worst)
                worst = ms, worstOf = row.nick + ", " + std::to_string(m.tris.size() / 3) + " triangles";
            const double u = h2::ModelUneven(cm,static_cast<float>(std::min(px, 32)));
            uneven = std::max(uneven, u);
            ++bin[u < 0.005 ? 0 : u < 0.02 ? 1 : u < 0.05 ? 2 : u < 0.10 ? 3 : u < 0.20 ? 4 : 5];
            if (!pic.mirrored && ++both <= 12)
                snprintf(b, sizeof b, " %s %.2f", row.nick.c_str(), u), oneSided += b;
        }
        std::sort(rows.begin(), rows.end()), std::sort(stretch.begin(), stretch.end());
        const size_t over = static_cast<size_t>(std::count_if(stretch.begin(), stretch.end(), [](double v) { return v > 1.25; }));
        auto at = [&](double share) { return rows.empty() ? 0 : rows[static_cast<size_t>(share * (rows.size() - 1))]; };
        snprintf(b, sizeof b,
                 "%s at %d px: %zu baked, %zu with no model; %.0f ms each, worst %.0f ms (%s); %zu KB each, most %zu KB; rows needed: half %d, nine tenths %d, most %d; %zu "
                 "need more than a place's %d at %.0f lines: drawn at most %.2f as large as baked, %zu over 1.25\n  %zu not the same left and right (%s ...)\n  unlike its mirror: under .005 %d, .02 %d, .05 %d, .10 %d, .20 %d, more %d\n",
                 ship ? "ships" : "solars", px, made, none, made ? all / made : 0, worst, worstOf.c_str(), made ? bytes / made / 1024 : 0, most / 1024, at(0.5), at(0.9), at(1), stretch.size(),
                 h2::ModelPics::RowsAt(H), H, stretch.empty() ? 1.0 : stretch.back(), over, both, oneSided.c_str(), bin[0], bin[1], bin[2], bin[3], bin[4], bin[5]);
        s += b;
        snprintf(b, sizeof b, "  the longest job: %.0f ms reading a file (and %.0f ms the first time, the table), %.0f ms baking\n", read, tableMs, job);
        s += b;
        snprintf(b, sizeof b, "  the most work a view: %.2f of the %.0f million samples allowed (%s)\n", work / 1e6, h2::kCellMost / 1e6, workOf.c_str());
        s += b + noneSaid;
    }
    return s;
}
} // namespace

int ModelsMain(int argc, char** argv)
{
    std::string install, reference, out, why;
    std::vector<std::pair<std::string, bool>> want;
    std::vector<int> sizes = {18, 24, 32}, lines = {kBaked};
    std::vector<std::string> enlarge;
    int patch[4] = {0, 0, 0, 0}, height = 1080;
    bool every = false;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--every")
        {
            every = true;
            continue;
        }
        const std::string v = i + 1 < argc ? argv[++i] : "";
        if (a == "--install")
            install = v;
        else if (a == "--reference")
            reference = v;
        else if (a == "--out")
            out = v;
        else if (a == "--ship" || a == "--solar")
            want.push_back({v, a == "--ship"});
        else if (a == "--sizes")
        {
            sizes.clear();
            for (const std::string& s : Split(v, ','))
                if (const int n = std::atoi(s.c_str()); n >= 8 && n <= 200)
                    sizes.push_back(n);
        }
        else if (a == "--lines")
        {
            lines.clear();
            for (const std::string& s : Split(v, ','))
            {
                const auto k = std::find_if(std::begin(kLineNames), std::end(kLineNames), [&](const char* n) { return s == n; });
                if (k == std::end(kLineNames))
                    return fprintf(stderr, "flbench models: no line kind %s\n", s.c_str()), 1;
                lines.push_back(static_cast<int>(k - kLineNames));
            }
        }
        else if (a == "--height" && std::atoi(v.c_str()) >= 480)
            height = std::atoi(v.c_str());
        else if (a == "--patch" && sscanf_s(v.c_str(), "%d,%d,%d,%d", &patch[0], &patch[1], &patch[2], &patch[3]) == 4)
            continue;
        else if (a == "--enlarge")
            enlarge.push_back(v);
        else
            return fprintf(stderr, "flbench models: %s %s not known (tools\\bench\\flight\\models_sheet.cpp)\n", a.c_str(), v.c_str()), 1;
    }
    if (install.empty() || sizes.empty() || (!every && (reference.empty() || out.empty() || want.empty() || lines.empty())))
        return fprintf(stderr, "usage: flbench models --install <game folder> --reference <png> --patch x,y,w,h --out <png> --ship <nickname>.. --solar <nickname>.. "
                               "[--sizes ..] [--lines ..] [--height ..] [--enlarge x,y,w,h,times,<png>].. | --install <game folder> --every [--sizes ..]\n"), 1;
    if (kitlist::Open(kitlist::Source::Install, std::wstring(install.begin(), install.end()), why))
        return fprintf(stderr, "flbench models: the install refused: %s\n", why.c_str()), 2;
    const reticlelook::Files* files = kitlist::Files();
    if (!files)
        return fprintf(stderr, "flbench models: the install's files do not open\n"), 2;
    if (every)
    {
        for (const int s : sizes)
            printf("%s", Every(*files, s, static_cast<float>(height)).c_str());
        return 0;
    }
    std::string report = "flbench models: install " + install + "\nground: REFERENCE " + reference + " (a patch repeated, not a HUD frame)\n";
    char buf[512];
    // ---- the models
    std::vector<Loaded> models(want.size());
    for (size_t i = 0; i < want.size(); ++i)
    {
        Loaded& l = models[i];
        l.nick = want[i].first, l.ask.ship = want[i].second, l.ask.arch = flhash::CreateId(l.nick);
        const long long t0 = flclock::CostTicks();
        l.m = *InstallModels().Of(*files, l.ask.ship ? shipshape::Kind::Ship : shipshape::Kind::Solar, l.ask.arch);
        l.readMs = MsSince(t0);
        if (!l.m.ok())
            return fprintf(stderr, "flbench models: %s: %s %s\n", l.nick.c_str(), shipshape::WhyName(l.m.why), l.m.detail.c_str()), 2;
        snprintf(buf, sizeof buf, "model %s (%s, %s): %zu triangles, %zu engines, read in %.2f ms\n", l.nick.c_str(), l.m.type.c_str(), l.m.file.c_str(),
                 l.m.tris.size() / 3, l.m.engines.size(), l.readMs);
        report += buf;
    }
    // ---- the ground
    std::vector<uint32_t> ref;
    int rw = 0, rh = 0;
    if (!classic::ReadFrame(reference, ref, rw, rh) || patch[2] < 8 || patch[3] < 8 || patch[0] < 0 || patch[1] < 0 || patch[0] + patch[2] > rw || patch[1] + patch[3] > rh)
        return fprintf(stderr, "flbench models: --reference does not read, or --patch is not inside it\n"), 1;
    const int cell = *std::max_element(sizes.begin(), sizes.end()) + 30, headH = 24, left = 52;
    int rowH = 18;
    for (int s : sizes)
        rowH += LineH(s) * static_cast<int>(lines.size());
    const int W = left + kCols * cell + 8, H = headH + static_cast<int>(models.size()) * rowH + 8;
    Image im;
    im.W = W, im.H = H, im.px.resize(static_cast<size_t>(W) * H * 3);
    auto fold = [](int v, int n) { const int m = v % (2 * n); return m < n ? m : 2 * n - 1 - m; };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const uint32_t c = ref[static_cast<size_t>(patch[1] + fold(y, patch[3])) * rw + patch[0] + fold(x, patch[2])];
            float* d = &im.px[(static_cast<size_t>(y) * W + x) * 3];
            d[0] = ((c >> 16) & 0xFF) / 255.0f, d[1] = ((c >> 8) & 0xFF) / 255.0f, d[2] = (c & 0xFF) / 255.0f;
        }
    // ---- the marks, then the words over them
    OpenTypes();
    const uint32_t rgb = h2::SitEnds(h2::kSitDanger)[0];
    Spent spent;
    struct Word
    {
        float x, y, px;
        std::string text;
    };
    std::vector<Word> said;
    float y = static_cast<float>(headH);
    for (const Loaded& lm : models)
    {
        said.push_back({4, y - 2, 12, lm.nick});
        float yy = y + 14;
        for (const int s : sizes)
            for (const int k : lines)
            {
                if (!DrawLine(lm, k, s, static_cast<float>(height), static_cast<float>(left), static_cast<float>(cell), yy + s / 2.0f + 2, rgb, im, spent))
                    return 2;
                said.push_back({4, yy + s / 2.0f - 5, 11, std::to_string(s) + (k == kBaked ? "" : std::string(" ") + kLineNames[k])});
                yy += LineH(s);
            }
        y += static_cast<float>(rowH);
    }
    h2::Atlas at;
    h2::Lists words;
    const h2::FontSource fonts = Fonts();
    h2::Painter p(words, at, fonts, h2::BaseLook(), 1, 11, 1);
    for (int pass = 0, was = -1; pass < 8 && was != at.Height(); ++pass) // (again when the atlas grew: every v moved)
    {
        was = at.Height(), words.Clear();
        for (int v = 0; v < kCols; ++v)
            p.Word(left + (v + 0.5f) * cell, 6, kViews[v].name, 11, "ma");
        for (const Word& w : said)
            p.Word(w.x, w.y, std::wstring(w.text.begin(), w.text.end()), w.px, "la", 0.86f);
    }
    ExecuteLists(words, at, im);
    report += spent.pics;
    if (spent.marks)
    {
        snprintf(buf, sizeof buf, "%zu marks, %.0f vertices a mark, %.4f ms a mark on the CPU when its view is another\n", spent.marks,
                 static_cast<double>(spent.verts) / spent.marks, spent.ms / spent.marks);
        report += buf;
    }
    snprintf(buf, sizeof buf, "sheet %d x %d\n", W, H);
    report += buf;
    std::vector<uint32_t> px(static_cast<size_t>(W) * H);
    for (size_t i = 0; i < px.size(); ++i)
    {
        auto q = [&](int k) { return static_cast<uint32_t>(im.px[i * 3 + k] * 255.0f + 0.5f); };
        px[i] = 0xFF000000u | q(0) << 16 | q(1) << 8 | q(2);
    }
    bool ok = fldl::WriteFile(out, fldl::PngBytes(W, H, px, "flbench models")) && fldl::WriteFile(out + ".txt", report);
    for (const std::string& e : enlarge)
    {
        const std::vector<std::string> w = Split(e, ',');
        int n[5] = {};
        for (size_t i = 0; i < 5 && i < w.size(); ++i)
            n[i] = std::atoi(w[i].c_str());
        if (w.size() != 6 || n[0] < 0 || n[1] < 0 || n[2] < 1 || n[3] < 1 || n[4] < 1 || n[4] > 16)
            return fprintf(stderr, "flbench models: --enlarge x,y,w,h,times,<png>: %s\n", e.c_str()), 1;
        n[2] = std::min(n[2], W - n[0]), n[3] = std::min(n[3], H - n[1]);
        if (n[2] < 1 || n[3] < 1)
            return fprintf(stderr, "flbench models: --enlarge outside the sheet (%d x %d): %s\n", W, H, e.c_str()), 1;
        std::vector<uint32_t> big(static_cast<size_t>(n[2]) * n[4] * n[3] * n[4]);
        for (int j = 0; j < n[3] * n[4]; ++j)
            for (int i = 0; i < n[2] * n[4]; ++i)
                big[static_cast<size_t>(j) * n[2] * n[4] + i] = px[static_cast<size_t>(n[1] + j / n[4]) * W + n[0] + i / n[4]];
        ok = fldl::WriteFile(w[5], fldl::PngBytes(n[2] * n[4], n[3] * n[4], big, "flbench models, enlarged")) && ok;
    }
    printf("%s", report.c_str());
    return ok ? 0 : (fprintf(stderr, "flbench models: a file was not written\n"), 1);
}
} // namespace flight
