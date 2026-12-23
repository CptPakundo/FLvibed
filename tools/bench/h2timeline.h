// `flbench core`'s timelines: facts of the model changing over time, for a clip (--middle-clip) and for a still at a moment
// (--timeline <file> --at <s>: what came before it has run, so a break or a battery stands as old as it is). Lines (TAB
// separated; # a comment):
//   clip <seconds> <fps>              the clip's length and rate (a still: the rate its frames before are built at, 60 without it)
//   crop x0,y0,x1,y1                  px at 1080: each frame of a clip cut
//   <t> <path> = <value>              the fact from <t> on, in the model's text form; a later line of a path replaces an earlier
//   <t> <path> = <a> -> <b> in <s>    from <a> to <b> in <s> seconds (numbers), then <b>
// The arch's states for the Design place and `flbench sheet`: timelines\core_*.tsv (arch_states.h).
// (bench-only, included by h2core.cpp)
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../modules/hud/src/h2/h2_text.h"

namespace benchtimeline
{
struct Key
{
    double t = 0;
    std::string path, value;
    bool ramp = false;
    double a = 0, b = 0, over = 0;
};
struct Timeline
{
    std::vector<Key> keys;
    float secs = 0, fps = 60, cut[4] = {0, 0, 0, 0};
    bool cutOn = false;
};

inline bool Read(const std::string& text, Timeline& tl, std::string& why)
{
    tl = Timeline();
    int ln = 0;
    for (size_t at = 0; at < text.size();)
    {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        std::string l = text.substr(at, nl - at);
        at = nl + 1, ++ln;
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty() || l[0] == '#')
            continue;
        const std::string where = "line " + std::to_string(ln) + ": ";
        const size_t tab = l.find('\t');
        const std::string c0 = l.substr(0, tab), rest = tab == std::string::npos ? std::string() : l.substr(tab + 1);
        if (c0 == "clip")
        {
            if (sscanf_s(rest.c_str(), "%f\t%f", &tl.secs, &tl.fps) != 2 || !(tl.secs > 0) || !(tl.fps > 0) || tl.secs * tl.fps > 2000)
                return why = where + "clip <seconds> <fps> (at most 2000 frames)", false;
        }
        else if (c0 == "crop")
        {
            float* c = tl.cut;
            if (sscanf_s(rest.c_str(), "%f,%f,%f,%f", &c[0], &c[1], &c[2], &c[3]) != 4 || !(c[2] > c[0]) || !(c[3] > c[1]))
                return why = where + "crop x0,y0,x1,y1 (px at 1080)", false;
            tl.cutOn = true;
        }
        else
        {
            char* end = nullptr;
            Key k;
            k.t = strtod(c0.c_str(), &end);
            const size_t eq = rest.find(" = ");
            if (c0.empty() || !end || *end || eq == std::string::npos || eq == 0)
                return why = where + "<t> TAB <path> = <value>", false;
            k.path = rest.substr(0, eq), k.value = rest.substr(eq + 3);
            if (k.value.empty() || k.value[0] != '"') // (a text keeps its arrows)
                if (k.value.find(" -> ") != std::string::npos)
                {
                    int used = 0;
                    if (sscanf_s(k.value.c_str(), "%lf -> %lf in %lf%n", &k.a, &k.b, &k.over, &used) != 3 || used != static_cast<int>(k.value.size()) ||
                        !(k.over > 0))
                        return why = where + "<t> TAB <path> = <a> -> <b> in <seconds>", false;
                    k.ramp = true;
                }
            tl.keys.push_back(k);
        }
    }
    return true;
}

// the facts in force at `t` (a later line of a path replaces an earlier one)
inline std::vector<const Key*> InForce(const Timeline& tl, double t)
{
    std::vector<const Key*> now;
    for (const Key& k : tl.keys)
        if (k.t <= t + 1e-9)
        {
            now.erase(std::remove_if(now.begin(), now.end(), [&](const Key* q) { return q->path == k.path; }), now.end());
            now.push_back(&k);
        }
    return now;
}

// the model at `t`: its text with the timeline's facts in force in their places, `base`'s screen, house and situation (unless
// the timeline sets the situation) and its clock moved on by `t`
inline bool At(const std::string& text, const Timeline& tl, double t, const h2::Model& base, h2::Model& m, std::string& why)
{
    const std::vector<const Key*> now = InForce(tl, t);
    std::string mt;
    for (size_t at = 0; at < text.size();)
    {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        const std::string l = text.substr(at, nl - at);
        at = nl + 1;
        const size_t eq = l.find(" = ");
        bool over = false;
        for (const Key* q : now)
            over = over || (eq != std::string::npos && l.compare(0, eq, q->path) == 0 && eq == q->path.size());
        if (!over)
            mt += l + "\n";
    }
    for (const Key* q : now)
    {
        std::string v = q->value;
        if (q->ramp)
        {
            char b[40];
            snprintf(b, sizeof b, "%.6g", q->a + (q->b - q->a) * std::min(1.0, std::max(0.0, (t - q->t) / q->over)));
            v = b;
        }
        mt += q->path + " = " + v + "\n";
    }
    m = h2::Model();
    if (!h2text::Read(mt, m, why))
        return false;
    m.given.W = base.given.W, m.given.H = base.given.H, m.given.t = base.given.t + t, m.given.house = base.given.house;
    if (std::none_of(now.begin(), now.end(), [](const Key* q) { return q->path == "given.situation"; }))
        m.given.situation = base.given.situation; // (a timeline may change the situation: the hudlook lane's clips)
    return true;
}
} // namespace benchtimeline
