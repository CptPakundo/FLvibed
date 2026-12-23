// FLvibed design bench - edit by hand on the picture (edit.h).
#include "edit.h"

#include "core/core_api.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>

namespace benchedit
{
namespace
{
std::string J(const std::string& s)
{
    std::string o = "\"";
    for (unsigned char c : s)
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
        else if (c >= 0x20)
            o += static_cast<char>(c);
    return o + "\"";
}
std::string F(double v)
{
    char b[32];
    snprintf(b, sizeof b, "%.6g", v);
    return b;
}
// one draw of the state with its items recorded; false and the reason when it did not draw
bool DrawItems(const hud2state::StateDoc& doc, const benchreplay::Overrides& ov, const Tunes& tunes, const std::string& root,
               std::vector<hud2kit::Drawn>& items, std::string& why)
{
    benchcore::ResetTunes();
    for (const auto& t : tunes)
        if (!benchcore::SetTune(root, t.first, t.second, why))
            return false;
    auto run = std::make_unique<benchreplay::Run>();
    benchreplay::VariantOut vo;
    items.clear();
    run->items = &items;
    benchreplay::ReplayVariant(doc, ov, *run, vo);
    benchreplay::Unbind();
    benchcore::ResetTunes();
    if (!run->ok)
        return why = run->error, false;
    return true;
}
// a step a number is tried at: a whole count by 1, a fraction of the screen by a tenth of itself (at least 0.005)
float StepOf(float v)
{
    if (std::fabs(v) >= 1 && std::fabs(v - std::round(v)) < 1e-6f)
        return 1;
    return std::max(0.005f, std::fabs(v) * 0.1f);
}
} // namespace

std::vector<Panel> PanelsOf(const std::vector<hud2kit::Drawn>& items)
{
    std::map<std::string, Panel> m;
    std::vector<std::string> order;
    for (const hud2kit::Drawn& d : items)
    {
        if (d.alpha < 0.01f)
            continue;
        std::string tag = d.tag ? d.tag : "";
        tag = tag.substr(0, tag.find('.'));
        if (tag.empty())
            tag = "untagged";
        auto it = m.find(tag);
        if (it == m.end())
        {
            Panel p;
            p.name = tag, p.x0 = d.x0, p.y0 = d.y0, p.x1 = d.x1, p.y1 = d.y1;
            it = m.emplace(tag, p).first;
            order.push_back(tag);
        }
        Panel& p = it->second;
        p.x0 = std::min(p.x0, d.x0), p.y0 = std::min(p.y0, d.y0), p.x1 = std::max(p.x1, d.x1), p.y1 = std::max(p.y1, d.y1);
        ++p.items;
    }
    std::vector<Panel> out;
    for (const std::string& n : order)
        out.push_back(m[n]);
    return out;
}

ReadsOut Measure(const hud2state::StateDoc& doc, const benchreplay::Overrides& ov, const Tunes& tunes, const std::string& root)
{
    const auto t0 = std::chrono::steady_clock::now();
    ReadsOut r;
    std::string why;
    std::vector<hud2kit::Drawn> items;
    if (!DrawItems(doc, ov, tunes, root, items, why))
        return r.error = "the state did not draw: " + why, r;
    const std::vector<Panel> base = PanelsOf(items);
    // the preset in force: the draw's hud_preset, else the record's (Speedrun and Guided draw as Standard)
    int preset = static_cast<int>(doc.in.parts.opt.hudPreset);
    for (const auto& s : ov.set)
        if (s.first == "hud_preset")
            preset = atoi(s.second.c_str());
    namespace hp = uimeta::hud2p;
    const int laid = preset == 1 ? 1 : 0;
    const std::string pid = hp::kPresets[laid].id;
    // the candidates: the preset's numbers (at the draw's value when it changes one) and the live constants
    struct Cand
    {
        std::string name;
        float value = 0;
        bool tune = false;
    };
    std::vector<Cand> cands;
    const std::string names = benchreplay::LayoutNames();
    for (size_t at = 0; at < names.size();)
    {
        size_t nl = names.find('\n', at);
        if (nl == std::string::npos)
            nl = names.size();
        const std::string line = names.substr(at, nl - at);
        at = nl + 1;
        const size_t eq = line.find(" = ");
        if (eq == std::string::npos || line.rfind(pid + ".", 0) != 0)
            continue;
        Cand c;
        c.name = line.substr(0, eq), c.value = static_cast<float>(atof(line.c_str() + eq + 3));
        for (const benchreplay::LayoutNum& n : ov.layout)
            if (n.name == c.name)
                c.value = n.value;
        cands.push_back(c);
    }
    for (const benchcore::Tune& t : benchcore::Tunes(root))
    {
        Cand c;
        c.name = t.id, c.value = t.written, c.tune = true;
        for (const auto& x : tunes)
            if (x.first == t.id)
                c.value = x.second;
        cands.push_back(c);
    }
    // each tried a step away
    std::map<std::string, std::vector<Rate>> hits;
    int tried = 0, failed = 0;
    for (const Cand& c : cands)
    {
        const float step = StepOf(c.value);
        std::map<std::string, Rate> rates; // per panel, both sides
        // each side a step away, and three steps when one moved nothing (a number past a clamp: the loadout's height in
        // pad_combat moves the panel from 0.12, not at 0.135)
        for (int trial = 0; trial < 4; ++trial)
        {
            const int side = trial & 1;
            const float scale = trial < 2 ? 1.0f : 3.0f;
            if (trial >= 2)
            {
                bool movedThisSide = false;
                for (const auto& pr : rates)
                    for (int k = 0; k < 4; ++k)
                        movedThisSide = movedThisSide || (side ? pr.second.dm : pr.second.d)[k] != 0;
                if (movedThisSide)
                    continue;
            }
            const float v = side ? c.value - step * scale : c.value + step * scale;
            benchreplay::Overrides o = ov;
            Tunes tt = tunes;
            if (c.tune)
            {
                bool found = false;
                for (auto& x : tt)
                    if (x.first == c.name)
                        x.second = v, found = true;
                if (!found)
                    tt.push_back({c.name, v});
            }
            else
            {
                std::vector<benchreplay::LayoutNum> one;
                if (!benchreplay::ReadLayout("{" + J(c.name) + ": " + F(v) + "}", one, why) || one.empty())
                    continue;
                bool found = false;
                for (benchreplay::LayoutNum& n : o.layout)
                    if (n.name == c.name)
                        n = one[0], found = true;
                if (!found)
                    o.layout.push_back(one[0]);
            }
            ++tried;
            if (!DrawItems(doc, o, tt, root, items, why))
            {
                ++failed;
                continue;
            }
            const float per = (side ? -step : step) * scale;
            for (const Panel& m : PanelsOf(items))
                for (const Panel& b : base)
                    if (m.name == b.name)
                    {
                        const float d[4] = {(m.x0 - b.x0) / per, (m.y0 - b.y0) / per, (m.x1 - b.x1) / per, (m.y1 - b.y1) / per};
                        if (std::fabs(d[0] * step) <= 0.05f && std::fabs(d[1] * step) <= 0.05f && std::fabs(d[2] * step) <= 0.05f && std::fabs(d[3] * step) <= 0.05f)
                            continue;
                        Rate& rt = rates[b.name];
                        rt.name = c.name, rt.value = c.value, rt.step = step;
                        for (int k = 0; k < 4; ++k)
                            (side ? rt.dm : rt.d)[k] = d[k];
                    }
        }
        for (const auto& pr : rates)
            hits[pr.first].push_back(pr.second);
    }
    r.ok = true, r.preset = pid, r.tried = tried, r.failed = failed;
    r.ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    r.w = ov.w > 0 ? ov.w : doc.render.sw, r.h = ov.h > 0 ? ov.h : doc.render.sh;
    for (const Panel& p : base)
        r.panels.push_back({p, hits[p.name]});
    return r;
}

std::string ReadsJson(const ReadsOut& r)
{
    if (!r.ok)
        return "{\"ok\": false, \"error\": " + J(r.error) + "}";
    std::string o = "{\"ok\": true, \"w\": " + std::to_string(r.w) + ", \"h\": " + std::to_string(r.h) + ", \"preset\": " + J(r.preset) +
                    ", \"tried\": " + std::to_string(r.tried) + ", \"failed\": " + std::to_string(r.failed) + ", \"ms\": " + std::to_string(r.ms) + ", \"panels\": [";
    for (size_t i = 0; i < r.panels.size(); ++i)
    {
        const Panel& p = r.panels[i].box;
        o += std::string(i ? ",\n" : "\n") + "{\"panel\": " + J(p.name) + ", \"box\": [" + F(p.x0) + ", " + F(p.y0) + ", " + F(p.x1) + ", " + F(p.y1) +
             "], \"items\": " + std::to_string(p.items) + ", \"numbers\": [";
        const auto& hs = r.panels[i].numbers;
        for (size_t k = 0; k < hs.size(); ++k)
            o += std::string(k ? ", " : "") + "{\"name\": " + J(hs[k].name) + ", \"value\": " + F(hs[k].value) + ", \"step\": " + F(hs[k].step) + ", \"d\": [" +
                 F(hs[k].d[0]) + ", " + F(hs[k].d[1]) + ", " + F(hs[k].d[2]) + ", " + F(hs[k].d[3]) + "], \"dm\": [" + F(hs[k].dm[0]) + ", " +
                 F(hs[k].dm[1]) + ", " + F(hs[k].dm[2]) + ", " + F(hs[k].dm[3]) + "]}";
        o += "]}";
    }
    return o + "],\n\"notes\": [\"measured by trial: each number and constant drawn once a step away, the panels' boxes compared (a number clamped in this state moves nothing and is not listed)\"]}";
}

std::string Typed(float v, float step)
{
    if (step >= 1)
        return std::to_string(static_cast<long long>(std::llround(v)));
    char b[32];
    snprintf(b, sizeof b, "%.3f", std::round(v * 1000.0) / 1000.0);
    std::string s = b; // (no trailing zeros: 0.120 -> 0.12, 1.000 -> 1)
    while (s.find('.') != std::string::npos && (s.back() == '0' || s.back() == '.'))
    {
        const bool dot = s.back() == '.';
        s.pop_back();
        if (dot)
            break;
    }
    return s == "-0" ? "0" : s;
}

bool Drag(const ReadsOut& r, const std::string& panel, const std::string& edge, float dx, float dy,
          float (*now)(const std::string& name, float fallback, void* ctx), void* ctx, std::vector<Change>& out, std::string& why)
{
    out.clear();
    const PanelReads* p = nullptr;
    for (const PanelReads& x : r.panels)
        if (x.box.name == panel)
            p = &x;
    if (!p)
        return why = "no panel " + panel + " drawn in this state", false;
    float e[4] = {0, 0, 0, 0}; // the edges' wanted moves (x0, y0, x1, y1)
    if (edge == "move")
        e[0] = e[2] = dx, e[1] = e[3] = dy;
    else if (edge == "left")
        e[0] = dx;
    else if (edge == "right")
        e[2] = dx;
    else if (edge == "top")
        e[1] = dy;
    else if (edge == "bottom")
        e[3] = dy;
    else
        return why = "edge " + edge + ": move, left, top, right or bottom", false;
    auto norm = [](const float* v) { return v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]; };
    const float want = norm(e);
    if (want < 0.25f)
        return true; // (under half a pixel: nothing to change)
    float left[4] = {e[0], e[1], e[2], e[3]};
    for (int pass = 0; pass < 2; ++pass)
    {
        // the number whose rates leave the least of what is left undone
        const Rate* best = nullptr;
        float bestRest = norm(left), bestDelta = 0;
        const float* bestD = nullptr;
        for (const Rate& rt : p->numbers)
        {
            bool used = false;
            for (const Change& c : out)
                used = used || c.name == rt.name;
            if (used)
                continue;
            // raising by the rates measured raising it, lowering by those measured lowering it
            for (int side = 0; side < 2; ++side)
            {
                const float* d = side ? rt.dm : rt.d;
                const float dd = norm(d);
                if (dd < 1e-6f)
                    continue;
                const float delta = (d[0] * left[0] + d[1] * left[1] + d[2] * left[2] + d[3] * left[3]) / dd;
                if ((side == 0 && delta <= 0) || (side == 1 && delta >= 0))
                    continue;
                float rest[4];
                for (int k = 0; k < 4; ++k)
                    rest[k] = left[k] - delta * d[k];
                if (norm(rest) < bestRest - 1e-4f)
                    best = &rt, bestD = d, bestRest = norm(rest), bestDelta = delta;
            }
        }
        if (!best || (pass == 1 && bestRest > norm(left) * 0.5f))
            break;
        const float was = now(best->name, best->value, ctx);
        Change c;
        c.name = best->name, c.was = was, c.now = static_cast<float>(atof(Typed(was + bestDelta, best->step).c_str()));
        out.push_back(c);
        for (int k = 0; k < 4; ++k)
            left[k] -= bestDelta * bestD[k];
        if (norm(left) <= want * 0.25f)
            break;
    }
    if (out.empty())
        return why = "no number moves the " + panel + (edge == "move" ? std::string(" that way") : "'s " + edge + " edge") + " in this state", false;
    return true;
}

namespace
{
// `ov` / `tunes` with one number (a layout name or a tune id) at `v`
bool With(const benchreplay::Overrides& ov, const Tunes& tunes, const std::string& name, float v, benchreplay::Overrides& o, Tunes& t, std::string& why)
{
    o = ov, t = tunes;
    if (name.rfind("tune.", 0) == 0)
    {
        for (auto& x : t)
            if (x.first == name)
                return x.second = v, true;
        t.push_back({name, v});
        return true;
    }
    std::vector<benchreplay::LayoutNum> one;
    if (!benchreplay::ReadLayout("{" + J(name) + ": " + F(v) + "}", one, why) || one.empty())
        return false;
    for (benchreplay::LayoutNum& n : o.layout)
        if (n.name == name)
            return n = one[0], true;
    o.layout.push_back(one[0]);
    return true;
}
bool BoxOf(const std::vector<hud2kit::Drawn>& items, const std::string& panel, float b[4])
{
    for (const Panel& p : PanelsOf(items))
        if (p.name == panel)
            return b[0] = p.x0, b[1] = p.y0, b[2] = p.x1, b[3] = p.y1, true;
    return false;
}
} // namespace

bool DragMeasured(const hud2state::StateDoc& doc, const benchreplay::Overrides& ov, const Tunes& tunes, const std::string& root,
                  const ReadsOut& r, const std::string& panel, const std::string& edge, float dx, float dy,
                  float (*now)(const std::string& name, float fallback, void* ctx), void* ctx, std::vector<Change>& out, std::string& why)
{
    if (!Drag(r, panel, edge, dx, dy, now, ctx, out, why))
        return false;
    if (out.size() != 1)
        return true; // (two numbers: their rates' answer; each is drawn as asked)
    float e[4] = {0, 0, 0, 0};
    if (edge == "move")
        e[0] = e[2] = dx, e[1] = e[3] = dy;
    else
        e[edge == "left" ? 0 : edge == "top" ? 1 : edge == "right" ? 2 : 3] = edge == "left" || edge == "right" ? dx : dy;
    const float ee = e[0] * e[0] + e[1] * e[1] + e[2] * e[2] + e[3] * e[3];
    std::vector<hud2kit::Drawn> items;
    float base[4], got[4];
    if (ee < 0.25f || !DrawItems(doc, ov, tunes, root, items, why) || !BoxOf(items, panel, base))
        return true;
    float step = 0.001f;
    for (const PanelReads& p : r.panels)
        for (const Rate& rt : p.numbers)
            if (rt.name == out[0].name && rt.step >= 1)
                step = 1;
    Change& c = out[0];
    for (int iter = 0; iter < 4; ++iter)
    {
        benchreplay::Overrides o;
        Tunes t;
        if (!With(ov, tunes, c.name, c.now, o, t, why) || !DrawItems(doc, o, t, root, items, why) || !BoxOf(items, panel, got))
            break;
        float a[4], miss = 0;
        for (int k = 0; k < 4; ++k)
            a[k] = got[k] - base[k], miss += (a[k] - e[k]) * (a[k] - e[k]);
        const float s = (a[0] * e[0] + a[1] * e[1] + a[2] * e[2] + a[3] * e[3]) / ee; // the share of the drag it made
        if (miss <= 0.25f || std::fabs(1 - s) < 0.03f || s < 0.05f)
            break;
        const float next = static_cast<float>(atof(Typed(c.was + (c.now - c.was) / s, step).c_str()));
        if (next == c.now)
            break;
        c.now = next;
    }
    return true;
}
} // namespace benchedit
