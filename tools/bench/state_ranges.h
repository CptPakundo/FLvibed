// FLvibed design bench - every field of HUD 2's state with its range (audit 321_ section 3 "Any state", unit B5): the
// leaves of the frame's input (`in.`, hud2::FrameIn), the pass's input (`draw.`, hud2::DrawIn) and the state it carries
// (`st.`, hud2::FrameState, the model `st.m.` among it), walked from the one field list each struct has
// (modules\hud\src\hud2_state_io.h Fields: the names the records, `--set` and the timelines use), matched against the ranges
// file (tools\bench\state_ranges.tsv) row by row.
//
// A row: `pattern <TAB> valid <TAB> play <TAB> unit <TAB> source`. The pattern is a leaf's path, `*` any run of characters,
// `#` an array's index; the first row that matches decides. `valid` is what the code takes without leaving its arrays or
// its tables (outside: the bench refuses the value, it fails closed); `play` what a game can reach (outside: drawn and
// marked "not reachable in play": valid for look and layout, never for logic; the design's "forced" tier, audit 326_).
// A range is `any`, `a..b`, a list `-1|0..1`, or for `play` also `derived` (carried state Step and the host rewrite from
// the inputs every frame: an edit holds for the frame drawn only) or `bench` (the record's own bookkeeping).
// The lint (`flbench fields --lint`, tests\unit\bench_ranges_test.cpp): every leaf matches a row, every row matches a leaf, every
// range reads. Pure: no game, no file reads, no globals.
#pragma once
#include "../../modules/hud/src/hud2_state_io.h"

#include <cmath>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace benchranges
{
// ---------------------------------------------------------------- the leaves
struct Leaf
{
    std::string path;  // "st.m.threats.3.name"
    char kind = 0;     // 'b' bool, 'i' integer, 'e' enum, 'f' float, 's' text, 'w' wide text, 'v' a list (vector)
    double num = 0;    // a number's value (bool 0 / 1)
    std::string text;  // a text's value (UTF-8); a list: its length
};
struct Leaves
{
    static constexpr bool kSets = false, kFills = false;
    std::string path;
    std::vector<Leaf> out;
    void Add(const char* k, char kind, double num, const std::string& text = "") { out.push_back({path + k, kind, num, text}); }
    void operator()(const char* k, bool& x) { Add(k, 'b', x ? 1 : 0); }
    template <class T> std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>> operator()(const char* k, T& x)
    {
        Add(k, 'i', static_cast<double>(x));
    }
    template <class T> std::enable_if_t<std::is_floating_point_v<T>> operator()(const char* k, T& x) { Add(k, 'f', static_cast<double>(x)); }
    template <class T> std::enable_if_t<std::is_enum_v<T>> operator()(const char* k, T& x) { Add(k, 'e', static_cast<double>(x)); }
    void operator()(const char* k, std::string& x) { Add(k, 's', 0, x); }
    void operator()(const char* k, std::wstring& x) { Add(k, 'w', 0, hud2state::Utf8(x)); }
    template <class T> std::enable_if_t<std::is_class_v<T> && !hud2state::kIsText<T>> operator()(const char* k, T& x)
    {
        const std::string was = path;
        path += std::string(k) + ".";
        using hud2state::Fields; // (and core's lists beside their structs: reticle_model.h, threat_model.h, by ADL)
        Fields(*this, x);
        path = was;
    }
    template <class T, size_t N> void operator()(const char* k, T (&a)[N])
    {
        for (size_t i = 0; i < N; ++i)
            (*this)((std::string(k) + "." + std::to_string(i)).c_str(), a[i]);
    }
    template <class T> void operator()(const char* k, std::vector<T>& x) { Add(k, 'v', static_cast<double>(x.size())); }
    template <class T, class Fn> void group(const char* k, T& x, Fn f)
    {
        const std::string was = path;
        path += std::string(k) + ".";
        f(*this, x);
        path = was;
    }
    template <class T> void note(T&) {}
    void fail(const char*, const char*) {}
};
// Every leaf of a frame's three structs, by the names `--set` takes ("in.", "draw.", "st." + the field list's path).
inline std::vector<Leaf> LeavesOf(const hud2::FrameIn& in, const hud2::DrawIn& draw, const hud2::FrameState& st)
{
    Leaves l;
    auto a = std::make_unique<hud2::FrameIn>(in);
    auto b = std::make_unique<hud2::DrawIn>(draw);
    auto c = std::make_unique<hud2::FrameState>(st);
    l.path = "in.", hud2state::Fields(l, *a);
    l.path = "draw.", hud2state::Fields(l, *b);
    l.path = "st.", hud2state::Fields(l, *c);
    return std::move(l.out);
}

// ---------------------------------------------------------------- the ranges
struct Span
{
    double lo = 0, hi = 0;
};
struct Range
{
    bool any = false, derived = false, bench = false;
    bool options = false; // the options page's row of the leaf's name (core\ui_meta.h): resolved by the table's `options`
    std::vector<Span> spans;
    bool Holds(double v) const
    {
        if (any || derived || bench)
            return std::isfinite(v) || any;
        for (const Span& s : spans)
            if (v >= s.lo - 1e-9 && v <= s.hi + 1e-9)
                return true;
        return false;
    }
    std::string Text() const;
};
inline std::string Num(double v)
{
    char b[32];
    snprintf(b, sizeof b, "%.9g", v);
    return b;
}
inline std::string Range::Text() const
{
    if (any)
        return "any";
    if (options)
        return "options";
    if (derived)
        return "derived";
    if (bench)
        return "bench";
    std::string o;
    for (size_t i = 0; i < spans.size(); ++i)
        o += (i ? "|" : "") + (spans[i].lo == spans[i].hi ? Num(spans[i].lo) : Num(spans[i].lo) + ".." + Num(spans[i].hi));
    return o;
}
// "any", "derived", "bench", "a..b", "-1|0..1" (numbers as strtod reads them, "inf" too). False: not of that form.
inline bool ParseRange(const std::string& s, Range& r, bool play)
{
    r = Range();
    if (s == "any")
        return r.any = true;
    if (s == "options")
        return r.options = true;
    if (play && s == "derived")
        return r.derived = true;
    if (play && s == "bench")
        return r.bench = true;
    size_t at = 0;
    while (at <= s.size())
    {
        size_t bar = s.find('|', at);
        if (bar == std::string::npos)
            bar = s.size();
        const std::string part = s.substr(at, bar - at);
        if (part.empty())
            return false;
        const size_t dd = part.find("..", 1);
        auto num = [](const std::string& t, double& v) {
            char* end = nullptr;
            v = strtod(t.c_str(), &end);
            return !t.empty() && end && !*end && !std::isnan(v);
        };
        Span sp;
        if (dd == std::string::npos ? !num(part, sp.lo) : !num(part.substr(0, dd), sp.lo) || !num(part.substr(dd + 2), sp.hi))
            return false;
        if (dd == std::string::npos)
            sp.hi = sp.lo;
        if (sp.hi < sp.lo)
            return false;
        r.spans.push_back(sp);
        at = bar + 1;
    }
    return !r.spans.empty();
}

struct Row
{
    std::string pattern;
    Range valid, play;
    std::string unit, source;
    int line = 0;
    int hits = 0; // leaves it decided (the lint: a row that decides none is stale)
};
struct Table
{
    std::vector<Row> rows;
    std::vector<std::string> errors; // rows that do not read (the lint fails on any)
    // An `options` range: the options page's row named as the leaf's last part (the caller's: core\ui_meta.h FindRow; the
    // player's choices are its play range, the code's own clamp its valid one). False: no row of that name (the lint fails).
    std::function<bool(const std::string& leaf, Range& valid, Range& play)> options;
};
inline Table ParseTable(const std::string& text)
{
    Table t;
    size_t at = 0;
    int n = 0;
    while (at < text.size())
    {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        std::string line = text.substr(at, nl - at);
        at = nl + 1, ++n;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> c;
        size_t a = 0;
        while (true)
        {
            const size_t tab = line.find('\t', a);
            c.push_back(line.substr(a, tab == std::string::npos ? std::string::npos : tab - a));
            if (tab == std::string::npos)
                break;
            a = tab + 1;
        }
        Row r;
        r.line = n;
        if (c.size() < 5 || c[0].empty() || c[4].empty())
        {
            t.errors.push_back("line " + std::to_string(n) + ": pattern, valid, play, unit, source (five columns, a source named)");
            continue;
        }
        r.pattern = c[0], r.unit = c[3], r.source = c[4];
        if (!ParseRange(c[1], r.valid, false))
            t.errors.push_back("line " + std::to_string(n) + " " + c[0] + ": valid \"" + c[1] + "\" does not read");
        else if (!ParseRange(c[2], r.play, true))
            t.errors.push_back("line " + std::to_string(n) + " " + c[0] + ": play \"" + c[2] + "\" does not read");
        else
            t.rows.push_back(r);
    }
    return t;
}
// `*` any run of characters, `#` one index (digits).
inline bool Match(const char* p, const char* s)
{
    for (;; ++p, ++s)
    {
        if (*p == '*')
        {
            for (const char* t = s;; ++t)
            {
                if (Match(p + 1, t))
                    return true;
                if (!*t)
                    return false;
            }
        }
        if (*p == '#')
        {
            if (*s < '0' || *s > '9')
                return false;
            while (s[1] >= '0' && s[1] <= '9')
                ++s;
            continue;
        }
        if (*p != *s)
            return false;
        if (!*p)
            return true;
    }
}
inline Row* Find(Table& t, const std::string& path)
{
    for (Row& r : t.rows)
        if (Match(r.pattern.c_str(), path.c_str()))
            return &r;
    return nullptr;
}

// What a value is to its row: within play, reachable only outside play (marked), or not valid (refused).
enum class Verdict
{
    Play,
    NotInPlay,
    Invalid,
    NoRow,
};
inline const char* VerdictName(Verdict v)
{
    return v == Verdict::Play ? "play" : v == Verdict::NotInPlay ? "not reachable in play" : v == Verdict::Invalid ? "INVALID" : "NO RANGE";
}
// A row's ranges for one leaf (an `options` row resolved by the leaf's last part). False: an `options` row with no options
// page row of that name.
inline bool Effective(const Table& t, const Row& r, const std::string& path, Range& valid, Range& play)
{
    valid = r.valid, play = r.play;
    if (!r.valid.options && !r.play.options)
        return true;
    Range v, p;
    if (!t.options || !t.options(path.substr(path.find_last_of('.') + 1), v, p))
        return false;
    if (r.valid.options)
        valid = v;
    if (r.play.options)
        play = p;
    return true;
}
inline Verdict Judge(const Table& t, const Row* r, const Leaf& l)
{
    if (!r)
        return Verdict::NoRow;
    Range valid, play;
    if (!Effective(t, *r, l.path, valid, play))
        return Verdict::NoRow;
    if (l.kind == 's' || l.kind == 'w' || l.kind == 'v')
        return Verdict::Play; // (a text's or a list's range is its source's: see the row; its length is not judged here)
    if (!valid.Holds(l.num))
        return Verdict::Invalid;
    return play.Holds(l.num) ? Verdict::Play : Verdict::NotInPlay;
}
inline std::string RangeText(const Table& t, const Row* r, const std::string& path, bool play)
{
    Range v, p;
    if (!r || !Effective(t, *r, path, v, p))
        return "-";
    return (play ? p : v).Text();
}

// The lint over one frame's leaves: every leaf has a row, every row decides a leaf, no value outside `valid`.
struct Lint
{
    std::vector<std::string> noRow, stale, invalid, notInPlay, kind;
    size_t leaves = 0;
    bool Pass() const { return noRow.empty() && stale.empty() && invalid.empty() && kind.empty(); }
};
// A row's unit names the kind it decides where it can: "bool" only bools, "text" only texts (so a catch-all such as
// `st.m.*  bool` cannot quietly take a new number or text: the lint names it, and it gets its own row).
inline bool KindFits(const Row& r, const Leaf& l)
{
    if (r.unit == "bool")
        return l.kind == 'b';
    if (r.unit == "text" || r.unit == "name")
        return l.kind == 's' || l.kind == 'w';
    return l.kind != 's' && l.kind != 'w' ? true : r.play.derived || r.play.bench || r.play.any;
}
inline Lint LintLeaves(Table& t, const std::vector<Leaf>& leaves, bool countStale = true)
{
    Lint o;
    o.leaves = leaves.size();
    for (Row& r : t.rows)
        r.hits = 0;
    for (const Leaf& l : leaves)
    {
        Row* r = Find(t, l.path);
        if (r)
            ++r->hits;
        if (r && !KindFits(*r, l))
            o.kind.push_back(l.path + " (a " + (l.kind == 'w' || l.kind == 's' ? "text" : "number") + ") decided by line " +
                             std::to_string(r->line) + " " + r->pattern + " (" + r->unit + ")");
        const Verdict v = Judge(t, r, l);
        if (v == Verdict::NoRow)
            o.noRow.push_back(l.path + (r ? " (an options row: the options page has no row of that name)" : ""));
        else if (v == Verdict::Invalid)
            o.invalid.push_back(l.path + " = " + Num(l.num) + " (valid " + RangeText(t, r, l.path, false) + ")");
        else if (v == Verdict::NotInPlay)
            o.notInPlay.push_back(l.path + " = " + Num(l.num) + " (play " + RangeText(t, r, l.path, true) + ")");
    }
    if (countStale)
        for (const Row& r : t.rows)
            if (!r.hits)
                o.stale.push_back("line " + std::to_string(r.line) + " " + r.pattern);
    return o;
}

// A member set (`in.` / `draw.` / `st.` + a leaf's full path) judged before it is applied: "" within play; else the mark
// (" (not reachable in play: play 0..1)"); `refuse` set when the value is not valid or the name has no leaf or no row.
inline std::string JudgeSet(Table& t, const std::vector<Leaf>& leaves, const std::string& name, const std::string& value,
                            std::string& refuse)
{
    refuse.clear();
    const Leaf* leaf = nullptr;
    for (const Leaf& l : leaves)
        if (l.path == name)
            leaf = &l;
    if (!leaf)
        return refuse = name + ": no field of that name (the full path: `flbench fields` lists them)", "";
    const Row* r = Find(t, name);
    if (!r)
        return refuse = name + ": no range in state_ranges.tsv (the lint fails on it)", "";
    if (leaf->kind == 's' || leaf->kind == 'w' || leaf->kind == 'v')
        return "";
    Leaf v = *leaf;
    char* end = nullptr;
    const std::string low = value == "true" || value == "on" ? "1" : value == "false" || value == "off" ? "0" : value;
    v.num = strtod(low.c_str(), &end);
    if (low.empty() || !end || *end)
        return refuse = name + "=" + value + ": not a number", "";
    const Verdict j = Judge(t, r, v);
    if (j == Verdict::NoRow)
        return refuse = name + ": its options row is not on the options page", "";
    if (j == Verdict::Invalid)
        return refuse = name + "=" + value + ": outside what the code takes (valid " + RangeText(t, r, name, false) + ", " + r->source + ")", "";
    if (j == Verdict::NotInPlay)
        return " (not reachable in play: play " + RangeText(t, r, name, true) + ")";
    if (r->play.derived)
        return " (derived: Step and the host rewrite it from the inputs; it holds for this frame only)";
    return "";
}
} // namespace benchranges
