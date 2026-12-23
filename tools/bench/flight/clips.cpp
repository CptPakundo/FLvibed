// `flbench core`'s runs of frames (clips.h).
#include "clips.h"

#include "program.h"

#include "../../../modules/hud/src/h2/h2_house.h"
#include "../../../modules/hud/src/h2/h2_text.h"
#include "../film.h"
#include "../fldl_write.h"
#include "../h2time.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace flight
{
namespace
{
std::string Tag(const Drawn& d) { return std::to_string(d.W) + "x" + std::to_string(d.H); }
// a run's file: one that is not written fails the run
bool Put(const std::string& file, const std::string& bytes, std::string& why)
{
    return fldl::WriteFile(file, bytes) || (why = "cannot write " + file, false);
}
// A clip being written (ClipTo): a frame neither the film nor the folder takes is built and never painted
struct ClipWriter
{
    const ClipTo& to;
    const Drawn& d;
    const char* text; // the PNGs' own
    benchfilm::Film film;
    bool Open(std::string& why)
    {
        if (!to.folder.empty())
            CreateDirectoryA(to.folder.c_str(), nullptr);
        return to.film.empty() || film.Open(to.film, 0, 0, why);
    }
    bool Takes(double t) const { return !to.folder.empty() || film.Due(t); }
    bool Frame(int k, double t, const std::vector<uint32_t>& px, int w, int h, std::string& why)
    {
        char name[64];
        snprintf(name, sizeof name, "\\clip_%s_%04d.png", Tag(d).c_str(), k);
        if (!to.folder.empty() && !Put(to.folder + name, fldl::PngBytes(w, h, px, text), why))
            return false;
        return !film.Due(t) || film.Add(t, px.data(), w, h, why);
    }
    bool Close(int frames, const std::string& tsv, const char* what, std::string& report, std::string& why)
    {
        const std::string told = to.folder.empty() ? to.film + ".tsv" : to.folder + "\\clip_" + Tag(d) + ".tsv";
        if (!Put(told, tsv, why) || (!to.film.empty() && !film.Close(why)))
            return false;
        report += std::string(what) + ": " + std::to_string(frames) + " frames" + (to.folder.empty() ? "" : " into " + to.folder + " (clip_" + Tag(d) + "_*.png)") +
                  (to.film.empty() ? "" : ", film " + film.Said()) + "; " + told + "\n";
        return true;
    }
};
} // namespace

// From a few frames before the faked edge (nothing standing: scene none) to the clip's end
int StandInClip(const Scene& s, const Host& host, const Drawn& d, const Behind& behind, const StandClip& c, std::string& report, std::string& why)
{
    ClipWriter out{c.out, d, "flbench core stand-in clip"};
    if (!out.Open(why))
        return 1;
    const double edgeT = s.model.given.t;
    h2::Frame fr;
    h2::Model m = d.model;
    std::string tsv = "frame\tt\tstanding\tdraws\tsent\tkept\n", no;
    const int pre = 3, n = static_cast<int>(lroundf(c.secs * c.fps));
    for (int k = -pre; k <= n; ++k)
    {
        const double t = k / static_cast<double>(c.fps);
        const bool hidden = k < 0 || (t >= c.hide0 && t < c.hide1);
        m.given.t = edgeT + t, m.given.scene = hidden ? h2::kSceneNone : d.model.given.scene;
        if (!fr.Build(m, host.in, no))
            return why = "a clip frame refused: " + no, 5;
        if (out.Takes(t) && !out.Frame(k + pre, t, Paint(host, fr, d.W, d.H, behind), d.W, d.H, why))
            return 5;
        char line[160];
        snprintf(line, sizeof line, "%d\t%.4f\t%d\t%zu\t%zu\t%zu\n", k + pre, t, hidden ? 0 : 1, fr.cost.draws, fr.cost.sent, fr.cost.kept);
        tsv += line;
    }
    return out.Close(n + pre + 1, tsv, "stand-in clip", report, why) ? 0 : 5;
}

// Frames at the timeline's rate, each frame's model the model's text with the timeline's facts in force at its moment (a later
// line of a path replaces it), its clock the model's + the moment (h2timeline.h): the carries run - the fire-now form's turn,
// the fight's fade, the flashes. The film or clip_<WxH>_<nnnn>.png, and a .tsv (each frame's draws, sent, kept; where the target's
// marks stand)
int TimelineClip(const Scene& s, const Host& host, const Drawn& d, const Behind& behind, const std::string& file, const ClipTo& to, std::string& report,
                 std::string& why)
{
    std::string text, no;
    if (!ReadText(file, text))
        return why = "--middle-clip " + file + " does not read", 1;
    benchtimeline::Timeline line;
    if (!benchtimeline::Read(text, line, no))
        return why = "--middle-clip " + no, 1;
    if (!(line.secs > 0))
        return why = "--middle-clip: no `clip <seconds> <fps>` line", 1;
    ClipWriter out{to, d, "flbench core middle clip"};
    if (!out.Open(why))
        return 1;
    h2::Frame fr;
    std::string tsv = "frame\tt\tdraws\tsent\tkept\tlookups\tframes wear\tpanel flash\thectic\tblocks made (K kept, W words, * words keyed on the colour)\tthe target's marks (h2_travel.cpp's words)\n";
    const int n = static_cast<int>(lroundf(line.secs * line.fps));
    const float b = d.H / 1080.0f;
    const bool situationSaid =
        s.situationSaid || std::any_of(line.keys.begin(), line.keys.end(), [](const benchtimeline::Key& k) { return k.path == "given.situation"; });
    h2::RulesCarry rules;
    h2::ModelPics models; // (the threats' own models, as a still's (draw.cpp Draw) and a replay's: baked as its frames ask)
    h2::FrameIn in = host.in;
    in.models = in.sphere ? &models : nullptr;
    for (int f = 0; f <= n; ++f)
    {
        const double t = f / static_cast<double>(line.fps);
        h2::Model m;
        if (!benchtimeline::At(s.text, line, t, d.model, m, no))
            return why = "--middle-clip frame " + std::to_string(f) + ": the model refused: " + no, 2;
        h2::RulesFill(m, rules, h2::SaidOf(m, situationSaid));
        if (!host.Build(fr, m, in, no))
            return why = "a clip frame refused: " + no, 5;
        for (int k = in.models ? BakeModels(models) : 0; k > 0; --k) // (the models it asked for first: a frame writes one)
            if (!host.Build(fr, m, in, no))
                return why = "a clip frame with a threat's model refused: " + no, 5;
        if (out.Takes(t))
        {
            std::vector<uint32_t> px = Paint(host, fr, d.W, d.H, behind);
            int w = d.W, h = d.H;
            if (line.cutOn)
            {
                const int x0 = std::max(0, static_cast<int>(line.cut[0] * b)), y0 = std::max(0, static_cast<int>(line.cut[1] * b));
                const int x1 = std::min(d.W, static_cast<int>(line.cut[2] * b)), y1 = std::min(d.H, static_cast<int>(line.cut[3] * b));
                if (x1 > x0 && y1 > y0)
                    px = CutOut(px, d.W, x0, y0, x1, y1), w = x1 - x0, h = y1 - y0;
            }
            if (!out.Frame(f, t, px, w, h, why))
                return 5;
        }
        const h2::HudNow& now = fr.HudNowOf(); // (the whole-HUD look's moment: the frames' situation and heats)
        char row[256];
        snprintf(row, sizeof row, "%d\t%.4f\t%zu\t%zu\t%zu\t%zu\t%s\t%.2f\t%.3f\t", f, t, fr.cost.draws, fr.cost.sent, fr.cost.kept, fr.cost.lookups,
                 h2::SitName(now.sit), now.panelHeat, fr.HecticOf().now); // (hectic: how hectic the flight is, h2_hectic.h, 0..1)
        tsv += row;
        for (const h2::ElementOut& e : fr.els) // (the blocks made this frame: kept K, words W; * its words keyed on the colour)
            if (e.shown && e.row && (e.fresh || e.freshWords))
                tsv += std::string(" ") + e.row->id + ":" + (e.fresh ? "K" : "") + (e.freshWords ? "W" : "") + (e.wordsSit ? "*" : "");
        tsv += "\t";
        if (const h2::ElementOut* e = fr.Find("travel"))
            for (const std::string& drew : e->drew)
                tsv += drew.rfind("travel:", 0) == 0 ? drew : "";
        tsv += "\n";
        if (f == n || f % static_cast<int>(std::max(1.0f, line.fps)) == 0)
            if (const h2::ElementOut* e = fr.Find("middle"))
                for (const std::string& drew : e->drew)
                    report += "  clip " + std::to_string(f) + ": " + drew + "\n";
    }
    return out.Close(n + 1, tsv, "middle clip", report, why) ? 0 : 5;
}

int ReadReplay(const std::string& file, std::vector<h2::Model>& frames, std::string& why)
{
    std::string seq, no;
    if (!ReadText(file, seq))
        return why = "--replay " + file + " does not read", 2;
    for (size_t at = seq.find("# frame "); at != std::string::npos;)
    {
        const size_t next = seq.find("# frame ", at + 1);
        h2::Model one;
        if (!h2text::Read(seq.substr(at, next == std::string::npos ? std::string::npos : next - at), one, no))
            return why = "--replay " + file + ": frame " + std::to_string(frames.size()) + " refused: " + no, 2;
        frames.push_back(one);
        at = next;
    }
    return frames.size() < 2 ? (why = "--replay " + file + ": fewer than 2 frames", 2) : 0;
}

int ReplayRefill(const std::vector<h2::Model>& frames, std::string& report, std::string& why)
{
    const h2::Model fresh;
    h2::RulesCarry carry;
    int ran = 0, differ = 0, named = 0;
    static_assert(h2::kGaugeKinds == 5, "the report's line names five gauges");
    int facts[2 + h2::kGaugeKinds] = {}; // frames each fact differs in: the situation, the good, each gauge
    std::string first;
    for (size_t k = 0; k < frames.size(); ++k)
    {
        const h2::Model& game = frames[k];
        h2::Model m = game;
        m.given.situation = fresh.given.situation, m.situation.good = fresh.situation.good; // (as the game's fill leaves them)
        for (int g = 0; g < h2::kGaugeKinds; ++g)
            m.edges.gauge[g].since = fresh.edges.gauge[g].since;
        h2::RulesFill(m, carry, h2::RulesSaid());
        ran += game.given.scene == h2::kSceneFlight && !game.given.bars;
        bool any = false;
        auto held = [&](bool same, int fact, const char* name, const std::string& ours, const std::string& theirs) {
            if (same)
                return;
            ++facts[fact], any = true;
            if (named++ < 10)
                first += "  frame " + std::to_string(k) + " " + name + ": bench " + ours + ", game " + theirs + "\n";
        };
        auto said = [](const h2::Fact<float>& f) { return f.Has() ? std::to_string(f.v) : f.IsNone() ? std::string("none") : std::string("unknown"); };
        held(m.given.situation == game.given.situation, 0, "given.situation", std::to_string(m.given.situation), std::to_string(game.given.situation));
        held(m.situation.good == game.situation.good, 1, "situation.good",
             m.situation.good.Has() ? std::to_string(m.situation.good.v) : m.situation.good.IsNone() ? "none" : "unknown",
             game.situation.good.Has() ? std::to_string(game.situation.good.v) : game.situation.good.IsNone() ? "none" : "unknown");
        for (int g = 0; g < h2::kGaugeKinds; ++g)
            held(m.edges.gauge[g].since == game.edges.gauge[g].since, 2 + g, ("edges.gauge[" + std::to_string(g) + "].since").c_str(),
                 said(m.edges.gauge[g].since), said(game.edges.gauge[g].since));
        differ += any;
    }
    char b[200];
    snprintf(b, sizeof b, "refill: %zu frames, %d of them a flight's (the rules ran), %d with a fact the bench fills otherwise than the game\n",
             frames.size(), ran, differ);
    report += b;
    snprintf(b, sizeof b, "  differing frames: given.situation %d, situation.good %d, edges.gauge[0..4].since %d %d %d %d %d\n", facts[0], facts[1],
             facts[2], facts[3], facts[4], facts[5], facts[6]);
    report += b + first;
    return differ ? (why = "FAILED, --replay-refill: " + std::to_string(differ) + " frame(s) filled otherwise than the game", 5) : 0;
}

// Each frame pictured over a fixed colour field (every pixel's colour its own: a blend's order shows), its 8-bit picture
// hashed - replay_pictures.tsv: frame, picture hash, sent, plan draws, kept, the blocks made, the draws of further coats of light,
// the elements drawn at a light of their own (+ coming, - going: each cuts its neighbours' runs); --replay-png's as replay_<k>.png. Runs
// over parts of a trace (--replay-frames) go side by side. A change that must keep the look keeps every hash. A frame asked for that
// the trace does not hold is refused: nothing would be pictured for it.
int ReplayPictures(const std::vector<h2::Model>& frames, const Host& host, const Replay& r, const std::string& out, std::string& why)
{
    const int last = static_cast<int>(frames.size()) - 1, to = r.to == INT_MAX ? last : r.to;
    const std::string holds = ": the trace holds frames 0-" + std::to_string(last);
    if (r.from > last || to > last)
        return why = "--replay-frames " + std::to_string(r.from) + "-" + std::to_string(to) + holds, 1;
    for (const int k : r.png)
        if (k < r.from || k > to)
            return why = "--replay-png " + std::to_string(k) + " is not a frame pictured (" + std::to_string(r.from) + "-" + std::to_string(to) + ")" + holds, 1;
    auto fr = std::make_unique<h2::Frame>();
    h2::ModelPics models;
    h2::FrameIn in = host.in;
    in.models = in.sphere ? &models : nullptr;
    Behind field;
    std::string tsv = "frame\tpicture\tsent\tdraws\tkept\tfresh\tcoats\tfading\n", no;
    unsigned long long lastDrawn = 0, lastPic = 0;
    size_t pictured = 0;
    for (size_t k = 0; k < frames.size(); ++k)
    {
        const h2::Model& m = frames[k];
        const int W = m.given.W, H = m.given.H, at = static_cast<int>(k);
        if (!fr->Build(m, in, no))
            return why = "--replay frame " + std::to_string(k) + " refused: " + no, 5;
        for (int n = in.models ? BakeModels(models) : 0; n > 0; --n) // (the threats' models it asked for first: a frame writes one)
            if (!fr->Build(m, in, no))
                return why = "--replay frame " + std::to_string(k) + " with a threat's model refused: " + no, 5;
        if (!r.over.empty())
        {
            if (at < r.from || at > r.to)
                continue;
            char name[16];
            snprintf(name, sizeof name, "\\f%04d.png", at);
            Behind scene;
            if (!classic::ReadFrame(r.over + name, scene.px, scene.W, scene.H) || scene.W != W || scene.H != H)
                return why = "--replay-over " + r.over + name + ": no picture of " + std::to_string(W) + "x" + std::to_string(H), 2;
            if (!fldl::WriteFile(out + name, fldl::PngBytes(W, H, Paint(host, *fr, W, H, scene), "flbench core: HUD 2 over a recorded frame")))
                return why = "cannot write " + out + name, 5;
            continue;
        }
        if (!r.black && (W != field.W || H != field.H)) // (the field: red across, green down, blue the diagonal, never 0 or 255)
        {
            field.W = W, field.H = H, field.px.assign(static_cast<size_t>(W) * H, 0);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    field.px[static_cast<size_t>(y) * W + x] = 0xFF000000u | static_cast<uint32_t>(16 + 223 * x / std::max(1, W - 1)) << 16 |
                                                               static_cast<uint32_t>(16 + 223 * y / std::max(1, H - 1)) << 8 |
                                                               static_cast<uint32_t>(16 + (x + y) % 224);
        }
        if (at < r.from || at > to || (r.named && std::find(r.png.begin(), r.png.end(), at) == r.png.end()))
            continue;
        // (pictured again only when what the painting takes changed: the atlas's texels and each draw's vertices
        // (benchtime::FrameHash), each draw's own terms, the wash's look and the size; else the last picture's hash)
        unsigned long long drawn = benchtime::FrameHash(*fr);
        for (const h2::Draw& d : fr->plan)
            benchtime::Fnv(drawn, &d, sizeof d);
        benchtime::Fnv(drawn, &fr->LookNow().wash, sizeof(h2::Wash)); // (no padding: h2_paint.h's assert)
        benchtime::Fnv(drawn, &W, sizeof W), benchtime::Fnv(drawn, &H, sizeof H);
        const bool png = std::find(r.png.begin(), r.png.end(), at) != r.png.end();
        std::vector<uint32_t> argb;
        if (png || drawn != lastDrawn || !pictured)
        {
            argb = Paint(host, *fr, W, H, field);
            lastPic = 14695981039346656037ull, lastDrawn = drawn, ++pictured;
            benchtime::Fnv(lastPic, argb.data(), argb.size() * 4);
        }
        std::string fresh, fading;
        for (const h2::ElementOut& x : fr->els)
        {
            if ((x.fresh || x.freshWords) && x.row)
                fresh += (fresh.empty() ? "" : ",") + std::string(x.row->id) + (x.fresh ? "" : ".words");
            if (x.Drawn() && x.light < 1 && x.row) // (drawn at a light of its own: its runs are cut from its neighbours', Frame::Plan)
                fading += (fading.empty() ? "" : ",") + std::string(x.row->id) + (x.leaving ? "-" : "+");
        }
        char line[1024];
        snprintf(line, sizeof line, "%zu\t%016llx\t%zu\t%zu\t%zu\t%s\t%zu\t%s\n", k, lastPic, fr->cost.sent, fr->cost.draws, fr->cost.kept, fresh.empty() ? "-" : fresh.c_str(),
                 fr->cost.coats, fading.empty() ? "-" : fading.c_str());
        tsv += line;
        if (png && !Put(out + "\\replay_" + std::to_string(k) + ".png", fldl::PngBytes(W, H, argb, "replay frame " + std::to_string(k)), why))
            return 5;
    }
    if (!Put(out + "\\replay_pictures.tsv", tsv, why))
        return 5;
    printf("flbench core: %d of %zu replay frames pictured, %zu rasterised (the rest draw what the frame before drew): %s\\replay_pictures.tsv\n", to - r.from + 1, frames.size(),
           pictured, out.c_str());
    return 0;
}
} // namespace flight
