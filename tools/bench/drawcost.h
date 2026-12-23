// FLvibed design bench - what a HUD 2 pass asks of the graphics card (audit 164_ bundle 9 idea 2; offline unit F's cost
// limits), counted from the kit's display list with no game: draw calls, vertices and the blended area in screens (the
// sum of every triangle's area over the screen's: 1.0 = one full-screen blend; overlap counts each time, as the card
// fills it). HUD 2's kit draws one call per non-empty layer (core\ui\hud2_kit_backend.h: six layers, each one texture),
// so a texture switch is a draw here. Beside them the kit's glyph lookups and the heap allocations a replayed frame makes
// (allocount.h). Pure: tests\unit\bench_drawcost_test.cpp.
// The budgets (the maintainer, 2 Dec 2026, docs\OWNER_WORDS.md: "Yes, budgets fail" - per-part budgets on the bench, which no
// PC load moves, fail a change; in-game timings stay report-only): tools\bench\cost_limits.tsv holds one row per recorded
// state, preset and part; `flbench cost --budgets` fails a state over its row or without one, and only `flbench cost
// --retake --who <name> --why <reason>` writes the file (its header keeps every retake's who and why).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace benchcost
{
struct Cost
{
    int draws = 0;          // non-empty layers (one DrawPrimitiveUP each)
    size_t vertices = 0;    // triangle-list vertices
    double area = 0;        // blended area in screens
};

// The area of the triangles in `xy` (x, y per vertex, three per triangle) over the screen's, from vertex `first` for `count`.
inline double AreaOf(const float* xy, size_t first, size_t count, int sw, int sh)
{
    const double screen = static_cast<double>(sw) * sh;
    if (screen <= 0 || !xy)
        return 0;
    double a = 0;
    for (size_t i = first; i + 2 < first + count; i += 3)
    {
        const float* p = xy + 2 * i;
        a += std::fabs((p[2] - p[0]) * (p[5] - p[1]) - (p[4] - p[0]) * (p[3] - p[1])) * 0.5;
    }
    return a / screen;
}

// One layer's triangle list (x, y per vertex, three per triangle) into the cost; `sw` x `sh` the screen.
inline void AddLayer(Cost& c, const float* xy, size_t vertices, int sw, int sh)
{
    if (!vertices)
        return;
    ++c.draws;
    c.vertices += vertices;
    c.area += AreaOf(xy, 0, vertices, sw, sh);
}

inline Cost& operator+=(Cost& a, const Cost& b)
{
    a.draws += b.draws, a.vertices += b.vertices, a.area += b.area;
    return a;
}

// What one state, preset and part measured: the cost and, where measured, the glyph lookups and the allocations (-1 not
// measured for this part).
struct Measure
{
    Cost cost;
    long long glyphs = -1;
    long long allocs = -1;
};
// The most of two measures, number by number (a state's records at every size and frame: the budget holds for each).
inline void Most(Measure& m, const Measure& x)
{
    m.cost.draws = std::max(m.cost.draws, x.cost.draws), m.cost.vertices = std::max(m.cost.vertices, x.cost.vertices);
    m.cost.area = std::max(m.cost.area, x.cost.area);
    m.glyphs = std::max(m.glyphs, x.glyphs), m.allocs = std::max(m.allocs, x.allocs);
}

// A budget row: the most a state's part may ask. A number below 0 is not budgeted ("-" in the file).
struct Limit
{
    std::string state;      // the record's state name (pad_combat)
    int preset = -1;        // 0 Standard, 1 Focus; -1 the row holds for either
    std::string part = "*"; // "*" the whole frame (the kit's passes summed), else a part (PartOf) or the arch's lists
    int draws = -1;
    long long vertices = -1;
    double area = -1;
    long long glyphs = -1;
    long long allocs = -1;
    std::string note; // why a row stands as it does ("over: known, ..."), shown with a finding
};

// "" within the budget, else what is over it (one phrase per number: the measure, what it asked, its budget).
inline std::string Over(const Measure& m, const Limit& l)
{
    std::string why;
    char b[112];
    auto add = [&why, &b]() { why += (why.empty() ? "" : ", ") + std::string(b); };
    if (l.draws >= 0 && m.cost.draws > l.draws)
        snprintf(b, sizeof b, "draws %d > %d", m.cost.draws, l.draws), add();
    if (l.vertices >= 0 && static_cast<long long>(m.cost.vertices) > l.vertices)
        snprintf(b, sizeof b, "vertices %zu > %lld", m.cost.vertices, l.vertices), add();
    if (l.area >= 0 && m.cost.area > l.area + 1e-9)
        snprintf(b, sizeof b, "blended area %.3f > %.3f screens", m.cost.area, l.area), add();
    if (l.glyphs >= 0 && m.glyphs > l.glyphs)
        snprintf(b, sizeof b, "glyph lookups %lld > %lld", m.glyphs, l.glyphs), add();
    if (l.allocs >= 0 && m.allocs > l.allocs)
        snprintf(b, sizeof b, "allocations %lld > %lld", m.allocs, l.allocs), add();
    return why;
}
inline std::string Over(const Cost& c, const Limit& l)
{
    Measure m;
    m.cost = c;
    return Over(m, l);
}

// The difference to a budget row, for the report: "draws +0, vertices +12, area -0.003" (the budgeted numbers only).
inline std::string Diff(const Measure& m, const Limit& l)
{
    std::string s;
    char b[64];
    auto add = [&s, &b]() { s += (s.empty() ? "" : ", ") + std::string(b); };
    if (l.draws >= 0)
        snprintf(b, sizeof b, "draws %+d", m.cost.draws - l.draws), add();
    if (l.vertices >= 0)
        snprintf(b, sizeof b, "vertices %+lld", static_cast<long long>(m.cost.vertices) - l.vertices), add();
    if (l.area >= 0)
        snprintf(b, sizeof b, "area %+.3f", m.cost.area - l.area), add();
    if (l.glyphs >= 0 && m.glyphs >= 0)
        snprintf(b, sizeof b, "glyphs %+lld", m.glyphs - l.glyphs), add();
    if (l.allocs >= 0 && m.allocs >= 0)
        snprintf(b, sizeof b, "allocations %+lld", m.allocs - l.allocs), add();
    return s;
}

// ---------------------------------------------------------------- the parts of a pass (the kit's tag cuts)
// A cut: the tag RecordTag set (hud2_kit_backend.h SetTagSink), the pass's layer counts and the glyph lookups then.
struct Cut
{
    std::string tag;
    std::vector<size_t> counts;
    unsigned long long glyphs = 0;
};
// A tag's part: its first word ("ring.shield" -> "ring", "card.icons" -> "card"); "" (drawn before any tag) "(untagged)".
inline std::string PartOf(const std::string& tag)
{
    if (tag.empty())
        return "(untagged)";
    const size_t dot = tag.find('.');
    return dot == std::string::npos ? tag : tag.substr(0, dot);
}
// The parts of one pass: each cut's range runs to the next cut (the last to `end`, the pass's counts and glyph lookups when
// the drawing ended); `xy[l]` the layer's x, y per vertex. A part's draws are the layers it drew into (not additive across
// parts: the pass's draws are its non-empty layers). False when a cut's counts are not one per layer or run backwards.
inline bool Parts(const std::vector<Cut>& cuts, const Cut& end, const std::vector<const float*>& xy, int sw, int sh,
                  std::map<std::string, Measure>& out)
{
    const size_t layers = xy.size();
    if (end.counts.size() != layers)
        return false;
    for (size_t i = 0; i < cuts.size(); ++i)
    {
        const Cut& a = cuts[i];
        const Cut& b = i + 1 < cuts.size() ? cuts[i + 1] : end;
        if (a.counts.size() != layers || b.glyphs < a.glyphs)
            return false;
        Measure& m = out[PartOf(a.tag)];
        if (m.glyphs < 0)
            m.glyphs = 0;
        m.glyphs += static_cast<long long>(b.glyphs - a.glyphs);
        for (size_t l = 0; l < layers; ++l)
        {
            if (b.counts[l] < a.counts[l])
                return false;
            const size_t n = b.counts[l] - a.counts[l];
            if (!n)
                continue;
            m.cost.vertices += n;
            m.cost.area += AreaOf(xy[l], a.counts[l], n, sw, sh);
        }
    }
    // (the draws: the layers each part drew into, counted once per part)
    for (auto& [name, m] : out)
    {
        std::vector<bool> used(layers, false);
        for (size_t i = 0; i < cuts.size(); ++i)
        {
            if (PartOf(cuts[i].tag) != name)
                continue;
            const Cut& b = i + 1 < cuts.size() ? cuts[i + 1] : end;
            for (size_t l = 0; l < layers; ++l)
                used[l] = used[l] || b.counts[l] > cuts[i].counts[l];
        }
        m.cost.draws = 0;
        for (bool u : used)
            m.cost.draws += u;
    }
    return true;
}

// ---------------------------------------------------------------- the budget file (cost_limits.tsv)
inline constexpr const char* kColumns = "state\tpreset\tpart\tdraws\tvertices\tarea\tglyphs\tallocs\tnote";
// The headroom a retake adds over the measured most (the file's header says it): the counts are exact (no PC load moves
// them), so the headroom is no noise margin - it lets a small change (a longer word, a chip more) pass, while one that asks
// a tenth more of a state or part (a second outline pass, a new layer) is a decision, a retake with its reason.
inline constexpr double kHeadroom = 0.10;  // vertices, blended area, glyph lookups
inline constexpr long long kAllocSlack = 2; // allocations: +2 (about 12 a frame: a tenth would be one)
inline Limit Budget(const std::string& state, int preset, const std::string& part, const Measure& m, bool ratchet, const std::string& note)
{
    Limit l;
    l.state = state, l.preset = preset, l.part = part, l.note = note;
    const double k = ratchet ? 1.0 : 1.0 + kHeadroom;
    l.draws = m.cost.draws;
    l.vertices = static_cast<long long>(std::ceil(m.cost.vertices * k - 1e-9));
    l.area = std::max(0.0, std::ceil(m.cost.area * k * 1000 - 1e-6) / 1000);
    l.glyphs = m.glyphs < 0 ? -1 : static_cast<long long>(std::ceil(m.glyphs * k - 1e-9));
    l.allocs = m.allocs < 0 ? -1 : m.allocs + (ratchet ? 0 : kAllocSlack);
    return l;
}
inline bool Matches(const Limit& l, const std::string& state, int preset, const std::string& part)
{
    return l.state == state && (l.preset == preset || l.preset < 0) && l.part == part;
}
inline std::string Row(const Limit& l)
{
    auto n = [](long long v) { return v < 0 ? std::string("-") : std::to_string(v); };
    char a[32];
    if (l.area < 0)
        snprintf(a, sizeof a, "-");
    else
        snprintf(a, sizeof a, "%.3f", l.area);
    return l.state + "\t" + std::to_string(l.preset) + "\t" + l.part + "\t" + n(l.draws) + "\t" + n(l.vertices) + "\t" + a + "\t" +
           n(l.glyphs) + "\t" + n(l.allocs) + "\t" + l.note;
}
// The file's rows (`head` its "#" lines, in order). False with `error` on a row out of form (fail closed: a budget that does
// not read is no budget). A number "-" is not budgeted.
inline bool ReadLimits(const std::string& text, std::vector<Limit>& out, std::vector<std::string>* head = nullptr, std::string* error = nullptr)
{
    size_t at = 0;
    int line = 0;
    while (at < text.size())
    {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string row = text.substr(at, end - at);
        at = end + 1, ++line;
        if (!row.empty() && row.back() == '\r')
            row.pop_back();
        if (row.empty())
            continue;
        if (row[0] == '#')
        {
            if (head)
                head->push_back(row);
            continue;
        }
        if (row == kColumns)
            continue;
        std::vector<std::string> f;
        for (size_t s = 0;;)
        {
            const size_t t = row.find('\t', s);
            f.push_back(row.substr(s, t == std::string::npos ? std::string::npos : t - s));
            if (t == std::string::npos)
                break;
            s = t + 1;
        }
        auto fail = [&](const char* why) {
            if (error)
                *error = "line " + std::to_string(line) + ": " + why + ": " + row;
            return false;
        };
        if (f.size() < 8 || f.size() > 9)
            return fail("a row needs state, preset, part, draws, vertices, area, glyphs, allocs [, note]");
        Limit l;
        l.state = f[0], l.part = f[2], l.note = f.size() > 8 ? f[8] : "";
        auto num = [](const std::string& s, long long& v) {
            if (s == "-")
                return v = -1, true;
            char* e = nullptr;
            v = strtoll(s.c_str(), &e, 10);
            return !s.empty() && e && !*e && v >= 0;
        };
        long long preset = 0, draws = 0;
        char* e = nullptr;
        preset = strtoll(f[1].c_str(), &e, 10);
        if (f[1].empty() || !e || *e || preset < -1 || preset > 1)
            return fail("a preset 0, 1 or -1");
        l.preset = static_cast<int>(preset);
        if (!num(f[3], draws) || !num(f[4], l.vertices) || !num(f[6], l.glyphs) || !num(f[7], l.allocs))
            return fail("a count a whole number or -");
        l.draws = static_cast<int>(draws);
        if (f[5] == "-")
            l.area = -1;
        else
        {
            l.area = strtod(f[5].c_str(), &e);
            if (f[5].empty() || !e || *e || l.area < 0)
                return fail("an area a number or -");
        }
        if (l.state.empty() || l.part.empty())
            return fail("a state and a part");
        out.push_back(l);
    }
    return true;
}
// The records a budget file was taken over: its "# records: <folder>[, <folder>]" line (folders under the FLvibed folder),
// in order; empty when it names none.
inline std::vector<std::string> RecordsOf(const std::vector<std::string>& head)
{
    std::vector<std::string> out;
    for (const std::string& h : head)
    {
        if (h.rfind("# records: ", 0) != 0)
            continue;
        const std::string s = h.substr(11);
        for (size_t a = 0; a <= s.size();)
        {
            size_t c = s.find(',', a);
            if (c == std::string::npos)
                c = s.size();
            std::string one = s.substr(a, c - a);
            while (!one.empty() && one.front() == ' ')
                one.erase(0, 1);
            while (!one.empty() && one.back() == ' ')
                one.pop_back();
            if (!one.empty())
                out.push_back(one);
            a = c + 1;
        }
    }
    return out;
}

// The state name of a record file: "kbm_combat_1280x800_f1.flstate.json" -> "kbm_combat" (the size and frame dropped: a
// limit holds for the state at every recorded size and frame).
inline std::string StateOf(std::string file)
{
    const size_t dot = file.find('.');
    if (dot != std::string::npos)
        file.resize(dot);
    auto dropTail = [&file](bool size) {
        const size_t u = file.rfind('_');
        if (u == std::string::npos)
            return;
        const std::string t = file.substr(u + 1);
        const bool match = size ? (t.find('x') != std::string::npos && t.find_first_not_of("0123456789x") == std::string::npos)
                                : (t.size() > 1 && t[0] == 'f' && t.find_first_not_of("0123456789", 1) == std::string::npos);
        if (match)
            file.resize(u);
    };
    dropTail(false);
    dropTail(true);
    return file;
}
} // namespace benchcost
