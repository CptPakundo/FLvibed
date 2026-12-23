// The flight HUD over time (overtime.h).
#include "overtime.h"

#include "../../../core/clock.h"

#include "../../../modules/hud/src/h2/h2_rules.h"
#include "../sequence.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

namespace flight
{
namespace
{
constexpr double kSettled = 1;        // a run's first second is its panels coming: no frame of it is the dearest
// a rise counts from this share of the way between the place's darkest and its brightest, and that way must be so long (its light a
// mean over its px, 0 .. 1) and such a share of its brightest: a place that only shimmers has no rise
constexpr double kCueSwing = 0.4, kCueLeast = 0.01, kCueShare = 0.15;
// a shown element's light is whole at this share of what it may have, and it has this long to get there (its coming takes
// h2_elements.h kFadeIn; one waits for an outline to leave its place first: h2_frame.cpp Fade)
constexpr float kWholeLight = 0.98f;
constexpr double kDimMost = 1;

struct Dim // one element's time under its whole light
{
    double since = -1, longest = 0, at = 0;
    float light = 1;
};
// asleep: in calm flight what nothing wakes, and the prompts at rest (Frame::Fade's own question)
bool Asleep(const char* id, const h2::Model& m)
{
    const h2::FadeRow* f = h2::FadeOf(id);
    return f && ((f->wakes && !(m.given.wake & f->wakes) && h2::SitPeace(m.given.situation)) || (f->prompts && m.edges.promptsRest.Has() && m.edges.promptsRest.v));
}
void DimsOf(const h2::Frame& fr, const h2::Model& m, double t, std::map<std::string, Dim>& dims)
{
    for (const h2::ElementOut& e : fr.els)
    {
        if (!e.row)
            continue;
        Dim& d = dims[e.row->id];
        if (!e.shown || !e.ok || e.light >= kWholeLight * e.share || Asleep(e.row->id, m))
            d.since = -1;
        else if (d.since < 0)
            d.since = t;
        else if (t - d.since > d.longest)
            d.longest = t - d.since, d.at = d.since, d.light = e.light;
    }
}

std::string Fixed(double v, int places)
{
    char b[32];
    snprintf(b, sizeof b, "%.*f", places, v);
    return b;
}
// what stands in the frame: each element, and each of its press boxes
void ItemsOf(const h2::Frame& fr, std::vector<benchseq::Item>& items)
{
    for (const h2::ElementOut& e : fr.els)
    {
        if (!e.row || !e.shown || !e.ok)
            continue;
        benchseq::Item it;
        it.kind = 'P', it.tag = e.row->id, it.x0 = e.x0, it.y0 = e.y0, it.x1 = e.x1, it.y1 = e.y1, it.alpha = 1;
        items.push_back(it);
        for (const h2::HitBox& h : e.hits)
        {
            it.kind = 'S', it.tag = std::string(e.row->id) + "." + h2::ActionName(h.kind) + " " + std::to_string(h.subject);
            it.x0 = h.x0, it.y0 = h.y0, it.x1 = h.x1, it.y1 = h.y1;
            items.push_back(it);
        }
    }
}
// the cue's light in this frame, 0 .. 1: the mean over its place (an element not drawn: none). `alone`: the frame's elements
// already painted for another cue
double LightAt(const h2::Frame& fr, const Cue& cue, int W, int H, const Pictures* pictures, std::map<size_t, Image>& alone)
{
    size_t i = 0;
    while (i < fr.els.size() && !(fr.els[i].row && cue.element == fr.els[i].row->id))
        ++i;
    if (i == fr.els.size() || !fr.els[i].Drawn())
        return 0;
    const h2::ElementOut& e = fr.els[i];
    if (!alone.count(i))
        alone[i] = Alone(fr, static_cast<int>(i), W, H, pictures);
    const std::vector<float>& px = alone[i].px;
    const float w = e.x1 - e.x0, h = e.y1 - e.y0;
    const int x0 = std::max(0, static_cast<int>(e.x0 + cue.box[0] * w)), y0 = std::max(0, static_cast<int>(e.y0 + cue.box[1] * h));
    const int x1 = std::min(W, static_cast<int>(ceilf(e.x0 + cue.box[2] * w))), y1 = std::min(H, static_cast<int>(ceilf(e.y0 + cue.box[3] * h)));
    double sum = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
        {
            const float* p = &px[(static_cast<size_t>(y) * W + x) * 3];
            sum += cue.red ? std::max(0.0f, p[0] - std::max(p[1], p[2])) : std::max(p[0], std::max(p[1], p[2]));
        }
    return x1 > x0 && y1 > y0 ? sum / (static_cast<double>(x1 - x0) * (y1 - y0)) : 0.0;
}
// each cue against its light: what it lacks into `problems`, what it did into `told`
void JudgeCue(const Cue& cue, const std::vector<double>& t, const std::vector<double>& light, Played& out)
{
    const double most = light.empty() ? 0.0 : *std::max_element(light.begin(), light.end());
    const double least = light.empty() ? 0.0 : *std::min_element(light.begin(), light.end());
    std::vector<double> at;
    if (most - least >= std::max(kCueLeast, kCueShare * most))
        for (const benchseq::Swing& s : benchseq::Swings(light, (most - least) * kCueSwing))
            if (s.dir > 0)
                at.push_back(t[static_cast<size_t>(s.frame)]);
    const benchseq::Told fast = benchseq::MostInASecond(cue.name, at);
    const std::string seen = cue.name + " lit up " + std::to_string(at.size()) + " times at " + Fixed(cue.from, 2) + ".." + Fixed(cue.to, 2) + " s (light " +
                             Fixed(least, 4) + ".." + Fixed(most, 4) + "), at most " + std::to_string(fast.most) + " in one second (told, no limit)";
    out.told += "  cue " + seen + "\n";
    if (static_cast<int>(at.size()) < cue.least)
        out.problems += "cue_missing: " + seen + ", at least " + std::to_string(cue.least) + " asked; ";
}
} // namespace

bool ReadCue(const std::string& text, Cue& cue, std::string& why)
{
    char name[64] = {}, element[32] = {}, way[8] = {};
    int used = 0;
    cue = Cue();
    if (sscanf_s(text.c_str(), "%63s %31s %f,%f,%f,%f %7s %lf-%lf %d%n", name, static_cast<unsigned>(sizeof name), element, static_cast<unsigned>(sizeof element),
                 &cue.box[0], &cue.box[1], &cue.box[2], &cue.box[3], way, static_cast<unsigned>(sizeof way), &cue.from, &cue.to, &cue.least, &used) != 10 ||
        used != static_cast<int>(text.size()) || !(cue.box[2] > cue.box[0]) || !(cue.box[3] > cue.box[1]) || !(cue.to > cue.from) || cue.least < 1 ||
        (std::string(way) != "red" && std::string(way) != "light"))
        return why = "the cue \"" + text + "\": <name> <element> x0,y0,x1,y1 red|light <from>-<to> <times, 1 at the least>", false;
    cue.name = name, cue.element = element, cue.red = std::string(way) == "red";
    return true;
}

int Play(const Scene& s, const Host& host, const benchtimeline::Timeline& line, int W, int H, const std::vector<Cue>& cues, Played& out, std::string& why, const char* dim)
{
    const bool held = line.keys.empty();
    const bool said = s.situationSaid || std::any_of(line.keys.begin(), line.keys.end(), [](const benchtimeline::Key& k) { return k.path == "given.situation"; });
    h2::Model base = s.model;
    base.given.W = W, base.given.H = H;
    h2::Frame fr;
    h2::ModelPics models; // (as a clip's: clips.cpp TimelineClip)
    h2::FrameIn in = host.in;
    in.models = in.sphere ? &models : nullptr;
    h2::RulesCarry rules;
    std::vector<benchseq::Frame> frames;
    std::vector<std::vector<double>> light(cues.size()), at(cues.size());
    const int n = static_cast<int>(lroundf(line.secs * line.fps));
    h2::Model m;
    std::string no;
    size_t draws = 0, kept = 0;
    std::string dear;
    std::map<std::string, Dim> dims;
    double was = -1, quickest = 1e9;
    for (int f = 0; f <= n; ++f)
    {
        const double t = f / static_cast<double>(line.fps);
        if (held && f) // (its facts stand; what the rules made of them is made again from the text's each frame, as below)
            m.given.t = base.given.t + t;
        else if (!benchtimeline::At(s.text, line, t, base, m, no))
            return why = "frame " + std::to_string(f) + ": the model refused: " + no, 2;
        h2::Model now = m;
        h2::RulesFill(now, rules, h2::SaidOf(now, said));
        const long long c0 = flclock::CostTicks();
        if (!host.Build(fr, now, in, no))
            return why = "frame " + std::to_string(f) + " refused: " + no, 5;
        quickest = std::min(quickest, flclock::CostUs(c0, flclock::CostTicks()) / 1000);
        for (int k = in.models ? BakeModels(models) : 0; k > 0; --k)
            if (!host.Build(fr, now, in, no))
                return why = "frame " + std::to_string(f) + " with a threat's model refused: " + no, 5;
        for (h2::ElementOut& e : fr.els)
            if (dim && e.row && !strcmp(e.row->id, dim))
                e.light *= 0.05f;
        DimsOf(fr, now, t, dims);
        benchseq::Frame one;
        one.t = t;
        ItemsOf(fr, one.items);
        for (const benchtimeline::Key& k : line.keys) // (a fact that moves by itself is an event where it starts and where it stops)
            for (const double e : {k.t, k.ramp ? k.t + k.over : k.t})
                if (e > was + 1e-9 && e <= t + 1e-9 && (one.events.empty() || one.events.back() != k.path))
                    one.events.push_back(k.path);
        was = t;
        frames.push_back(std::move(one));
        std::map<size_t, Image> alone;
        for (size_t c = 0; c < cues.size(); ++c)
            if (t >= cues[c].from - 1e-9 && t <= cues[c].to + 1e-9)
                at[c].push_back(t), light[c].push_back(LightAt(fr, cues[c], W, H, in.pictures, alone));
        if (t >= kSettled && fr.cost.sent > out.sent)
            out.sent = fr.cost.sent, dear = " at " + Fixed(t, 2) + " s (" + fr.Made() + ")";
        draws = std::max(draws, fr.cost.draws), kept = std::max(kept, fr.cost.kept);
    }
    out.frames += frames.size();
    benchseq::Link(frames);
    std::vector<benchseq::Finding> found;
    std::vector<benchseq::Told> fast;
    benchseq::Rules asked;
    asked.settleSpread = 0.5;
    asked.tiedTags.clear(); // (nothing here is tied to the world: ItemsOf)
    benchseq::Check(frames, H, asked, {}, found, fast);
    for (const benchseq::Finding& one : found)
        out.problems += "over_time " + one.rule + ": " + one.what + "; ";
    for (const auto& [id, d] : dims)
        if (d.longest > kDimMost)
            out.problems += "stuck_dim: " + id + " shown at " + Fixed(d.light, 2) + " of its light for " + Fixed(d.longest, 2) + " s from " + Fixed(d.at, 2) + " s; ";
    if (!fast.empty())
        out.told += "  " + benchseq::Words(fast) + "\n";
    for (size_t c = 0; c < cues.size(); ++c)
        JudgeCue(cues[c], at[c], light[c], out);
    if (quickest > kBuildMostMs)
        out.problems += "build_time: the quickest frame took " + Fixed(quickest, 1) + " ms to build, at most " + Fixed(kBuildMostMs, 0) + "; ";
    // (a hint, never a failure: his expectations come before the cost, OW 10 Dec 04:24)
    out.cost = "sent at most " + std::to_string(out.sent) + dear + ", draws " + std::to_string(draws) + ", kept " + std::to_string(kept) + ", the quickest frame built in " + Fixed(quickest, 2) + " ms";
    return 0;
}

std::string DimSelfTest(const Scene& s, const Host& host, int W, int H)
{
    benchtimeline::Timeline still;
    still.secs = 2, still.fps = kHeldFps;
    for (const char* dim : {static_cast<const char*>(nullptr), "arch"})
    {
        Played p;
        std::string why;
        if (Play(s, host, still, W, H, {}, p, why, dim))
            return "stuck_dim's self-test: " + why;
        if ((p.problems.find("stuck_dim: arch") != std::string::npos) != (dim != nullptr))
            return std::string("stuck_dim's self-test: the arch ") + (dim ? "held at a twentieth of its light passed" : "as it is failed: " + p.problems);
        if (dim)
            printf("stuck_dim's self-test, the arch held dim: FAILED as it must: %s\n", p.problems.c_str());
    }
    return "";
}
} // namespace flight
