// The arch's dress read from its JSON text (arch_dress.h; the host's: the builder reads no file). Strict: a member it
// does not know, a wrong kind, a number out of its range or an outline of fewer than three points refuses the whole
// dress with the reason (the caller then draws no dress: today's arch). Members starting with '_' are notes.
// The file's form (every member optional but `rows`):
// { "name": "..", "glassRim": [r, g, b], "field": [r, g, b], "fieldAlpha", "breath": [amp, seconds],
//   "hold": { "gate": "tone" | "fire", "bandPx", "alpha", "rgb": [r, g, b], "edgeWhite", "lumMin", "holdS", "fadeS",
//             "body": [r, g, b], "bodyShare" },
//   "rows": [ { "meter": "shield" | "hull", "extra": bool, "from": n, "shapes": [[a, v, a, v, ...], ...], "mirror": [0|1, ..],
//               "lean", "pivotPx", "pivotV", "leanAbs", "vScale0", "vScaleStep", "vMin", "vMax", "growPx", "growFromDeg",
//               "growDeg", "gapPx", "hub", "align",
//               "body": [r, g, b], "bodyAlpha", "shadeIn", "shadeOut", "bodyLight", "unlit": [r, g, b], "unlitAlpha",
//               "outline": [r, g, b], "outlineAlpha", "rimPx", "rimWhite", "rimAlpha", "glowPx", "glowAlpha",
//               "motifs": [ { "tex", "count", "size", "a", "v", "spread", "pitchPx", "alpha", "white", "gain", "floor", "clear", "unlit",
//                             "trace": true|false, "copies", "copySize", "copyV", "stretch", "lean", "nest", "nestStep", "taper",
//                             "warp": true|false, "holoClear", "holoStrokePx", "holoShapeLight",
//                             "raster": "none" | "cols" | "rows" | "grid" | "dots", "rasterPx", "rasterOffPx", "rasterDark",
//                             "rasterLift",
//                             "minStrokePx", "contrastMin", "drawTex", "drawLib" } ],
//               "marks": [ { "outline": [a, v, ...] (convex), "rgb": [r, g, b], "alpha", "unlit" } ] } ] }
#pragma once
#include "arch_dress.h"
#include "hud2_state_io.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace archdress
{
namespace readimpl
{
using hud2state::Json;
inline bool Num(const Json& j, const std::string& k, float lo, float hi, float& out, std::string& why)
{
    if (j.kind != Json::Number)
        return why = "\"" + k + "\": not a number", false;
    char* end = nullptr;
    const double v = strtod(j.text.c_str(), &end);
    if (!end || *end || !std::isfinite(v) || v < lo || v > hi)
        return why = "\"" + k + "\": " + j.text + " not in " + std::to_string(lo) + " .. " + std::to_string(hi), false;
    out = static_cast<float>(v);
    return true;
}
inline bool Int(const Json& j, const std::string& k, int lo, int hi, int& out, std::string& why)
{
    float f = 0;
    if (!Num(j, k, static_cast<float>(lo), static_cast<float>(hi), f, why))
        return false;
    if (f != floorf(f))
        return why = "\"" + k + "\": not a whole number", false;
    out = static_cast<int>(f);
    return true;
}
inline bool Bool(const Json& j, const std::string& k, bool& out, std::string& why)
{
    if (j.kind != Json::Bool)
        return why = "\"" + k + "\": not true / false", false;
    out = j.text == "true";
    return true;
}
inline bool Rgb(const Json& j, const std::string& k, uint32_t& out, std::string& why)
{
    if (j.kind != Json::Array || j.items.size() != 3)
        return why = "\"" + k + "\": not [r, g, b]", false;
    uint32_t c = 0;
    for (const Json& i : j.items)
    {
        int v = 0;
        if (!Int(i, k, 0, 255, v, why))
            return false;
        c = c << 8 | static_cast<uint32_t>(v);
    }
    out = c ? c : 0x000001; // (0 is "the meter's own": a true black stays black)
    return true;
}
inline bool Floats(const Json& j, const std::string& k, float lo, float hi, std::vector<float>& out, std::string& why)
{
    if (j.kind != Json::Array)
        return why = "\"" + k + "\": not a list of numbers", false;
    out.clear();
    for (const Json& i : j.items)
    {
        float f = 0;
        if (!Num(i, k, lo, hi, f, why))
            return false;
        out.push_back(f);
    }
    return true;
}
inline bool Outline(const Json& j, const std::string& k, std::vector<float>& out, std::string& why)
{
    if (!Floats(j, k, -4, 4, out, why))
        return false;
    if (out.size() % 2 || out.size() < 6 || out.size() > 256)
        return why = "\"" + k + "\": an outline is 3 to 128 points a, v", false;
    return true;
}
// a mark: its outline convex (both arches fill it as a fan from its first point), "outline", "rgb", "alpha", "unlit"
inline bool ReadMark(const Json& j, Mark& m, std::string& why)
{
    if (j.kind != Json::Object)
        return why = "\"marks\": an entry is not an object", false;
    for (const auto& e : j.members)
    {
        const std::string& k = e.first;
        const Json& v = e.second;
        if (!k.empty() && k[0] == '_')
            continue;
        bool ok = true;
        if (k == "outline")
            ok = Outline(v, k, m.outline, why);
        else if (k == "rgb")
            ok = Rgb(v, k, m.rgb, why);
        else if (k == "alpha")
            ok = Num(v, k, 0, 1, m.alpha, why);
        else if (k == "unlit")
            ok = Num(v, k, 0, 1, m.unlit, why);
        else
            return why = "\"marks\": an unknown member \"" + k + "\"", false;
        if (!ok)
            return false;
    }
    const size_t n = m.outline.size() / 2;
    if (n < 3)
        return why = "\"marks\": an entry without \"outline\"", false;
    int turn = 0; // (every corner turning the same way: convex)
    for (size_t i = 0; i < n; ++i)
    {
        const float* a = &m.outline[2 * i];
        const float* b = &m.outline[2 * ((i + 1) % n)];
        const float* c = &m.outline[2 * ((i + 2) % n)];
        const float x = (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]);
        const int s = x > 1e-7f ? 1 : x < -1e-7f ? -1 : 0;
        if (s && turn && s != turn)
            return why = "\"marks\": an outline not convex (lay a concave mark as several)", false;
        turn = s ? s : turn;
    }
    return true;
}
inline bool ReadMotif(const Json& j, Motif& m, std::string& why)
{
    if (j.kind != Json::Object)
        return why = "\"motifs\": an entry is not an object", false;
    for (const auto& e : j.members)
    {
        const std::string& k = e.first;
        const Json& v = e.second;
        bool ok = true;
        if (!k.empty() && k[0] == '_')
            continue;
        if (k == "tex")
            ok = v.kind == Json::String ? (m.tex = v.text, true) : (why = "\"tex\": not a string", false);
        else if (k == "count")
            ok = Int(v, k, 0, 8, m.count, why);
        else if (k == "size")
            ok = Num(v, k, 0.05f, 8, m.size, why);
        else if (k == "a")
            ok = Num(v, k, -1, 1, m.a, why);
        else if (k == "v")
            ok = Num(v, k, -3, 3, m.v, why);
        else if (k == "spread")
            ok = Num(v, k, 0, 0.5f, m.spread, why);
        else if (k == "pitchPx")
            ok = Num(v, k, 2, 400, m.pitchPx, why);
        else if (k == "alpha")
            ok = Num(v, k, 0, 1, m.alpha, why);
        else if (k == "white")
            ok = Num(v, k, 0, 1, m.white, why);
        else if (k == "gain")
            ok = Num(v, k, 0.1f, 16, m.gain, why);
        else if (k == "clear")
            ok = Num(v, k, 0, 1, m.clear, why);
        else if (k == "floor")
            ok = Num(v, k, 0, 0.95f, m.floor, why);
        else if (k == "unlit")
            ok = Num(v, k, 0, 1, m.unlit, why);
        else if (k == "trace")
            ok = Bool(v, k, m.trace, why);
        else if (k == "copies")
            ok = Int(v, k, 0, 8, m.copies, why);
        else if (k == "copySize")
            ok = Num(v, k, 0.05f, 8, m.copySize, why);
        else if (k == "copyV")
            ok = Num(v, k, -3, 3, m.copyV, why);
        else if (k == "stretch")
            ok = Num(v, k, 0.25f, 4, m.stretch, why);
        else if (k == "lean")
            ok = Num(v, k, -3, 3, m.lean, why);
        else if (k == "nest")
            ok = Int(v, k, 1, 4, m.nest, why);
        else if (k == "nestStep")
            ok = Num(v, k, 0.05f, 0.9f, m.nestStep, why);
        else if (k == "taper")
            ok = Num(v, k, -0.9f, 0.9f, m.taper, why);
        else if (k == "holoClear")
            ok = Num(v, k, 0, 1, m.holoClear, why);
        else if (k == "holoStrokePx")
            ok = Num(v, k, 0.5f, 8, m.holoStrokePx, why);
        else if (k == "holoShapeLight")
            ok = Num(v, k, 0, 1, m.holoShapeLight, why);
        else if (k == "raster")
        {
            static const char* const kinds[] = {"none", "cols", "rows", "grid", "dots"};
            int found = -1;
            for (int i = 0; i < 5 && v.kind == Json::String; ++i)
                found = v.text == kinds[i] ? i : found;
            ok = found >= 0 ? (m.raster = found, true) : (why = "\"raster\": \"none\", \"cols\", \"rows\", \"grid\" or \"dots\"", false);
        }
        else if (k == "rasterLift")
            ok = Num(v, k, 0, 1, m.rasterLift, why);
        else if (k == "warp")
            ok = Bool(v, k, m.warp, why);
        else if (k == "rasterPx")
            ok = Num(v, k, 1.5f, 64, m.rasterPx, why);
        else if (k == "rasterOffPx")
            ok = Num(v, k, 0.25f, 32, m.rasterOffPx, why);
        else if (k == "rasterDark")
            ok = Num(v, k, 0, 1, m.rasterDark, why);
        else if (k == "minStrokePx")
            ok = Num(v, k, 0.5f, 8, m.minStrokePx, why);
        else if (k == "contrastMin")
            ok = Num(v, k, 1, 21, m.contrastMin, why);
        else if (k == "drawTex")
            ok = v.kind == Json::String && !v.text.empty() ? (m.drawTex = v.text, true) : (why = "\"drawTex\": not a name", false);
        else if (k == "drawLib")
            ok = v.kind == Json::String && !v.text.empty() ? (m.drawLib = v.text, true) : (why = "\"drawLib\": not a library path", false);
        else
            return why = "\"motifs\": an unknown member \"" + k + "\"", false;
        if (!ok)
            return false;
    }
    return true;
}
inline bool ReadRow(const Json& j, Row& r, std::string& why)
{
    if (j.kind != Json::Object)
        return why = "\"rows\": an entry is not an object", false;
    bool meterSet = false;
    for (const auto& e : j.members)
    {
        const std::string& k = e.first;
        const Json& v = e.second;
        bool ok = true;
        if (!k.empty() && k[0] == '_')
            continue;
        if (k == "meter")
        {
            if (v.kind != Json::String || (v.text != "shield" && v.text != "hull"))
                return why = "\"meter\": \"shield\" or \"hull\"", false;
            r.meter = v.text == "hull" ? 1 : 0, meterSet = true;
        }
        else if (k == "extra")
            ok = Bool(v, k, r.extra, why);
        else if (k == "from")
            ok = Int(v, k, 0, 16, r.from, why);
        else if (k == "shapes")
        {
            if (v.kind != Json::Array || v.items.empty() || v.items.size() > 8)
                return why = "\"shapes\": 1 to 8 outlines", false;
            r.shapes.clear();
            for (const Json& s : v.items)
            {
                r.shapes.emplace_back();
                if (!Outline(s, k, r.shapes.back(), why))
                    return false;
            }
        }
        else if (k == "mirror")
        {
            std::vector<float> f;
            if (!Floats(v, k, 0, 1, f, why))
                return false;
            r.mirror.clear();
            for (float x : f)
                r.mirror.push_back(x > 0.5f ? 1 : 0);
        }
        else if (k == "lean")
            ok = Num(v, k, -3, 3, r.lean, why);
        else if (k == "pivotPx")
            ok = Num(v, k, -100, 100, r.pivotPx, why);
        else if (k == "leanAbs")
            ok = Bool(v, k, r.leanAbs, why);
        else if (k == "pivotV")
            ok = Num(v, k, -4, 4, r.pivotV, why), r.pivotBand = true;
        else if (k == "vScale0")
            ok = Num(v, k, 0.05f, 4, r.vScale0, why);
        else if (k == "vScaleStep")
            ok = Num(v, k, -0.5f, 0.5f, r.vScaleStep, why);
        else if (k == "vMin")
            ok = Num(v, k, -4, 4, r.vMin, why);
        else if (k == "vMax")
            ok = Num(v, k, -4, 4, r.vMax, why);
        else if (k == "growPx")
            ok = Num(v, k, 0, 40, r.growPx, why);
        else if (k == "growDeg")
            ok = Num(v, k, 0.1f, 30, r.growDeg, why);
        else if (k == "growFromDeg")
            ok = Num(v, k, 0, 60, r.growFromDeg, why);
        else if (k == "gapPx")
            ok = Num(v, k, -1, 30, r.gapPx, why);
        else if (k == "hub")
            ok = Bool(v, k, r.hub, why);
        else if (k == "align")
            ok = Bool(v, k, r.align, why);
        else if (k == "body")
            ok = Rgb(v, k, r.bodyRgb, why);
        else if (k == "bodyAlpha")
            ok = Num(v, k, 0, 1, r.bodyAlpha, why);
        else if (k == "shadeIn")
            ok = Num(v, k, 0, 2, r.shadeIn, why);
        else if (k == "shadeOut")
            ok = Num(v, k, 0, 2, r.shadeOut, why);
        else if (k == "bodyLight")
            ok = Num(v, k, 0, 1, r.bodyLight, why);
        else if (k == "unlit")
            ok = Rgb(v, k, r.unlitRgb, why);
        else if (k == "unlitAlpha")
            ok = Num(v, k, 0, 1, r.unlitAlpha, why);
        else if (k == "outline")
            ok = Rgb(v, k, r.outlineRgb, why);
        else if (k == "outlineAlpha")
            ok = Num(v, k, 0, 1, r.outlineAlpha, why);
        else if (k == "rimPx")
            ok = Num(v, k, 0, 12, r.rimPx, why);
        else if (k == "rimWhite")
            ok = Num(v, k, 0, 1, r.rimWhite, why);
        else if (k == "rimAlpha")
            ok = Num(v, k, 0, 1, r.rimAlpha, why);
        else if (k == "glowPx")
            ok = Num(v, k, 0, 30, r.glowPx, why);
        else if (k == "glowAlpha")
            ok = Num(v, k, 0, 1, r.glowAlpha, why);
        else if (k == "motifs")
        {
            if (v.kind != Json::Array || v.items.size() > 16)
                return why = "\"motifs\": a list of at most 16", false;
            r.motifs.clear();
            for (const Json& m : v.items)
            {
                r.motifs.emplace_back();
                if (!ReadMotif(m, r.motifs.back(), why))
                    return false;
            }
        }
        else if (k == "marks")
        {
            if (v.kind != Json::Array || v.items.size() > 16)
                return why = "\"marks\": a list of at most 16", false;
            r.marks.clear();
            for (const Json& m : v.items)
            {
                r.marks.emplace_back();
                if (!ReadMark(m, r.marks.back(), why))
                    return false;
            }
        }
        else
            return why = "\"rows\": an unknown member \"" + k + "\"", false;
        if (!ok)
            return false;
    }
    if (!meterSet)
        return why = "\"rows\": an entry without \"meter\"", false;
    if (r.shapes.empty())
        return why = "\"rows\": an entry without \"shapes\"", false;
    return true;
}
} // namespace readimpl

// Reads `text` into `d` (cleared first). False: `why` says what, and `d` is left empty (no rows: no dress).
inline bool Read(const std::string& text, Dress& d, std::string& why)
{
    using namespace readimpl;
    d = Dress();
    Json root;
    hud2state::JsonParser p{text};
    const bool read = p.Value(root);
    while (p.at < text.size() && strchr(" \t\r\n", text[p.at]))
        ++p.at;
    if (!read || root.kind != Json::Object || p.at != text.size())
        return why = "not one JSON object" + (p.err.empty() ? std::string() : ": " + p.err), false;
    bool ok = true;
    for (const auto& e : root.members)
    {
        const std::string& k = e.first;
        const Json& v = e.second;
        if (!k.empty() && k[0] == '_')
            continue;
        if (k == "name")
            ok = v.kind == Json::String ? (d.name = v.text, true) : (why = "\"name\": not a string", false);
        else if (k == "glassRim")
            ok = Rgb(v, k, d.glassRim, why);
        else if (k == "field")
            ok = Rgb(v, k, d.field, why);
        else if (k == "fieldAlpha")
            ok = Num(v, k, 0, 1, d.fieldAlpha, why);
        else if (k == "breath")
        {
            std::vector<float> f;
            ok = Floats(v, k, 0, 60, f, why) && (f.size() == 2 && f[0] <= 1 && f[1] >= 0.2f ? (d.breathAmp = f[0], d.breathS = f[1], true)
                                                                                           : (why = "\"breath\": [amp 0..1, seconds 0.2..60]", false));
        }
        else if (k == "hold")
        {
            if (v.kind != Json::Object)
                return d = Dress(), why = "\"hold\": not an object", false;
            d.holdSet = true;
            for (const auto& h : v.members)
            {
                const std::string& hk = h.first;
                const Json& hv = h.second;
                if (!hk.empty() && hk[0] == '_')
                    continue;
                if (hk == "gate")
                    ok = hv.kind == Json::String && (hv.text == "tone" || hv.text == "fire") ? (d.hold.gate = hv.text == "fire" ? 1 : 0, true)
                                                                                           : (why = "\"gate\": \"tone\" or \"fire\"", false);
                else if (hk == "bandPx")
                    ok = Num(hv, hk, 0, 20, d.hold.bandPx, why);
                else if (hk == "alpha")
                    ok = Num(hv, hk, 0, 1, d.hold.alpha, why);
                else if (hk == "rgb")
                    ok = Rgb(hv, hk, d.hold.rgb, why);
                else if (hk == "edgeWhite")
                    ok = Num(hv, hk, 0, 1, d.hold.edgeWhite, why);
                else if (hk == "lumMin")
                    ok = Num(hv, hk, 0, 1, d.hold.lumMin, why);
                else if (hk == "holdS")
                    ok = Num(hv, hk, 0, 10, d.hold.holdS, why);
                else if (hk == "fadeS")
                    ok = Num(hv, hk, 0.05f, 10, d.hold.fadeS, why);
                else if (hk == "body")
                    ok = Rgb(hv, hk, d.hold.body, why);
                else if (hk == "bodyShare")
                    ok = Num(hv, hk, 0, 1, d.hold.bodyShare, why);
                else
                    ok = (why = "\"hold\": an unknown member \"" + hk + "\"", false);
                if (!ok)
                    break;
            }
        }
        else if (k == "rows")
        {
            if (v.kind != Json::Array || v.items.empty() || v.items.size() > 8)
                return d = Dress(), why = "\"rows\": 1 to 8 rows", false;
            for (const Json& r : v.items)
            {
                d.rows.emplace_back();
                if (!(ok = ReadRow(r, d.rows.back(), why)))
                    break;
            }
        }
        else
            ok = (why = "an unknown member \"" + k + "\"", false);
        if (!ok)
            return d = Dress(), false;
    }
    if (d.rows.empty())
        return d = Dress(), why = "no \"rows\"", false;
    for (int m = 0; m < 2; ++m)
    {
        int n = 0;
        for (const Row& r : d.rows)
            n += r.meter == m && !r.extra;
        if (n > 1)
            return d = Dress(), why = "two rows draw the same meter's band (one may be \"extra\")", false;
    }
    uint64_t h = 1469598103934665603ull; // (FNV-1a of the text: Dress::textKey)
    for (const char ch : text)
        h = (h ^ static_cast<unsigned char>(ch)) * 1099511628211ull;
    d.textKey = h;
    return true;
}
} // namespace archdress
