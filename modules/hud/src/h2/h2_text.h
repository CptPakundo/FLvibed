// HUD 2's model as text (HUD2CORE; design.md section 1): the bench's adapter reads a model from a file, a tool writes one.
// One field list serves both directions and the walk over every fact (h2_model.h Fields), so they cannot drift apart.
// The format: UTF-8, one fact a line, `path = value`; `#` starts a comment line; blank lines are skipped.
//   own.hull = 0.9                 a number (decimal; floats "%.9g" when written, bit for bit back)
//   own.shield = none              read: there is none
//   target.name = "Rogue Ace"      a quoted string (\" \\ \n \t \uXXXX escapes)
//   contacts[2].firing = true      a list's element by its index (the list is as long as its highest index + 1)
//   given.w = 1920                 the given (not facts): a missing one keeps its default
// A fact the file does not name is UNKNOWN (the renderer draws its element's unknown form; MissingFacts lists them). The
// reader fails closed: a line that does not parse, a path no field has, a path named twice, a value of the wrong kind or out
// of range, a list with a hole -> false, the line and the reason; a partial model is never taken for a whole one.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_model.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <istream>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

namespace h2text
{
// ---- UTF-16 <-> UTF-8
inline std::string Utf8(const std::wstring& w)
{
    std::string o;
    for (size_t i = 0; i < w.size(); ++i)
    {
        unsigned c = static_cast<unsigned>(w[i]) & 0xFFFFu;
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < w.size() && (static_cast<unsigned>(w[i + 1]) & 0xFC00u) == 0xDC00)
            c = 0x10000 + ((c - 0xD800) << 10) + ((static_cast<unsigned>(w[++i]) & 0xFFFFu) - 0xDC00);
        else if (c >= 0xD800 && c < 0xE000)
            c = 0xFFFD;
        if (c < 0x80)
            o += static_cast<char>(c);
        else if (c < 0x800)
            o += static_cast<char>(0xC0 | (c >> 6)), o += static_cast<char>(0x80 | (c & 0x3F));
        else if (c < 0x10000)
            o += static_cast<char>(0xE0 | (c >> 12)), o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)), o += static_cast<char>(0x80 | (c & 0x3F));
        else
            o += static_cast<char>(0xF0 | (c >> 18)), o += static_cast<char>(0x80 | ((c >> 12) & 0x3F)), o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)),
                o += static_cast<char>(0x80 | (c & 0x3F));
    }
    return o;
}
inline bool Wide(const std::string& s, std::wstring& out)
{
    out.clear();
    for (size_t i = 0; i < s.size();)
    {
        const unsigned char b = static_cast<unsigned char>(s[i]);
        const int n = b < 0x80 ? 0 : (b & 0xE0) == 0xC0 ? 1 : (b & 0xF0) == 0xE0 ? 2 : (b & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0 || i + n >= s.size() + (n ? 0 : 1))
            return false;
        unsigned c = n == 0 ? b : n == 1 ? b & 0x1Fu : n == 2 ? b & 0x0Fu : b & 0x07u;
        for (int j = 1; j <= n; ++j)
        {
            const unsigned char t = static_cast<unsigned char>(s[i + j]);
            if ((t & 0xC0) != 0x80)
                return false;
            c = (c << 6) | (t & 0x3Fu);
        }
        if ((n == 1 && c < 0x80) || (n == 2 && c < 0x800) || (n == 3 && c < 0x10000) || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000))
            return false;
        if (c >= 0x10000)
            out += static_cast<wchar_t>(0xD800 + ((c - 0x10000) >> 10)), out += static_cast<wchar_t>(0xDC00 + ((c - 0x10000) & 0x3FF));
        else
            out += static_cast<wchar_t>(c);
        i += n + 1;
    }
    return true;
}
inline std::string Quote(const std::string& s)
{
    std::string o = "\"";
    for (unsigned char c : s)
    {
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
        else if (c == '\n')
            o += "\\n";
        else if (c == '\t')
            o += "\\t";
        else if (c < 0x20)
        {
            char b[8];
            snprintf(b, sizeof b, "\\u%04x", c);
            o += b;
        }
        else
            o += static_cast<char>(c);
    }
    return o + "\"";
}
inline bool Unquote(const std::string& s, std::string& out)
{
    out.clear();
    if (s.size() < 2 || s.front() != '"' || s.back() != '"')
        return false;
    const size_t last = s.size() - 1; // (the closing quote)
    for (size_t i = 1; i < last; ++i)
    {
        char c = s[i];
        if (c == '"')
            return false;
        if (c != '\\')
        {
            out += c;
            continue;
        }
        if (++i >= last)
            return false;
        c = s[i];
        if (c == '"' || c == '\\')
            out += c;
        else if (c == 'n')
            out += '\n';
        else if (c == 't')
            out += '\t';
        else if (c == 'u' && i + 4 < last)
        {
            unsigned v = 0;
            for (int k = 1; k <= 4; ++k)
            {
                const char h = s[i + k];
                v = v * 16 + (h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 99);
                if (v > 0xFFFF)
                    return false;
            }
            if (v >= 0x80) // (the writer escapes only control characters; others come as UTF-8)
                return false;
            out += static_cast<char>(v), i += 4;
        }
        else
            return false;
    }
    return true;
}
inline std::string Join(const std::string& up, const char* k) { return up.empty() ? std::string(k) : up + "." + k; }
inline std::string Index(const std::string& up, size_t i) { return up + "[" + std::to_string(i) + "]"; }

// ---- values to and from text
inline std::string Num(float f)
{
    char b[32];
    snprintf(b, sizeof b, "%.9g", static_cast<double>(f));
    return b;
}
inline std::string Num(double d)
{
    char b[40];
    snprintf(b, sizeof b, "%.17g", d);
    return b;
}
inline std::string ValueText(const float& x) { return Num(x); }
inline std::string ValueText(const double& x) { return Num(x); }
inline std::string ValueText(const int& x) { return std::to_string(x); }
inline std::string ValueText(const uint32_t& x) { return std::to_string(x); }
inline std::string ValueText(const bool& x) { return x ? "true" : "false"; }
inline std::string ValueText(const std::string& x) { return Quote(x); }
inline std::string ValueText(const std::wstring& x) { return Quote(Utf8(x)); }

inline bool ParseValue(const std::string& s, float& x)
{
    if (s.empty())
        return false;
    char* e = nullptr;
    errno = 0;
    const double d = strtod(s.c_str(), &e);
    if (*e || errno || !std::isfinite(d) || std::fabs(d) > 3.0e38)
        return false;
    return x = static_cast<float>(d), true;
}
inline bool ParseValue(const std::string& s, double& x)
{
    if (s.empty())
        return false;
    char* e = nullptr;
    errno = 0;
    const double d = strtod(s.c_str(), &e);
    if (*e || errno || !std::isfinite(d))
        return false;
    return x = d, true;
}
inline bool ParseValue(const std::string& s, int& x)
{
    if (s.empty())
        return false;
    char* e = nullptr;
    errno = 0;
    const long long v = strtoll(s.c_str(), &e, 10);
    if (*e || errno || v < INT_MIN || v > INT_MAX)
        return false;
    return x = static_cast<int>(v), true;
}
inline bool ParseValue(const std::string& s, uint32_t& x)
{
    if (s.empty() || s[0] == '-')
        return false;
    char* e = nullptr;
    errno = 0;
    const unsigned long long v = strtoull(s.c_str(), &e, 10);
    if (*e || errno || v > 0xFFFFFFFFull)
        return false;
    return x = static_cast<uint32_t>(v), true;
}
inline bool ParseValue(const std::string& s, bool& x)
{
    if (s == "true")
        return x = true, true;
    if (s == "false")
        return x = false, true;
    return false;
}
inline bool ParseValue(const std::string& s, std::string& x) { return Unquote(s, x); }
inline bool ParseValue(const std::string& s, std::wstring& x)
{
    std::string u;
    return Unquote(s, u) && Wide(u, x);
}

template <class T> struct IsFact : std::false_type
{
};
template <class T> struct IsFact<h2::Fact<T>> : std::true_type
{
};
template <class T> constexpr bool kLeaf = std::is_arithmetic_v<T> || std::is_same_v<T, std::string> || std::is_same_v<T, std::wstring>;

// ---- the writer: every fact that is not unknown, every given
struct Writer
{
    std::string out;
    std::string at;
    template <class T> void operator()(const char* k, h2::Fact<T>& f)
    {
        if (f.k == h2::Known::Unknown)
            return;
        out += Join(at, k) + " = " + (f.k == h2::Known::None ? std::string("none") : ValueText(f.v)) + "\n";
    }
    template <class T> std::enable_if_t<kLeaf<T>> operator()(const char* k, T& x) { out += Join(at, k) + " = " + ValueText(x) + "\n"; }
    template <class T> std::enable_if_t<std::is_class_v<T> && !kLeaf<T> && !IsFact<T>::value> operator()(const char* k, T& x)
    {
        const std::string up = at;
        at = Join(up, k);
        Fields(*this, x);
        at = up;
    }
    template <class T, size_t N> void operator()(const char* k, T (&a)[N])
    {
        const std::string up = at, base = Join(up, k);
        for (size_t i = 0; i < N; ++i)
            Element(base, i, a[i]);
        at = up;
    }
    template <class T> void operator()(const char* k, std::vector<T>& a)
    {
        const std::string up = at, base = Join(up, k);
        for (size_t i = 0; i < a.size(); ++i)
            Element(base, i, a[i]);
        at = up;
    }
    template <class T> void Element(const std::string& base, size_t i, T& e)
    {
        at = Index(base, i);
        if constexpr (std::is_same_v<T, h2::WinCell>) // (the copy's: Write)
            if (e.secret)
                e.text.s.assign(e.text.s.size(), L'*');
        Fields(*this, e);
    }
};
inline std::string Write(const h2::Model& m)
{
    Writer w;
    h2::Model copy = m;
    Fields(w, copy);
    return w.out;
}
// A text longer than one answer of the test channel (4 KB; a docked page's model is 30 and more), asked in parts: nothing
// more on the line, `make`'s new text, kept; `from <line>`, the kept one from that line on
struct Parts
{
    std::string said;
    template <class F> std::string Answer(std::istream& in, F&& make)
    {
        std::string from;
        size_t line = 0, at = 0;
        if (!(in >> from))
            return said = make();
        if (from != "from" || !(in >> line))
            return "usage: [from <line>]";
        for (; line && at != std::string::npos; --line)
            at = said.find('\n', at), at += at != std::string::npos;
        return at < said.size() ? said.substr(at) : std::string("no such line");
    }
};

// ---- the reader
struct Reader
{
    struct Line
    {
        std::string value;
        int line = 0;
        bool used = false;
    };
    std::map<std::string, Line> lines;
    std::string at, err;
    std::vector<std::string> missing; // the facts the text does not name (unknown)
    bool Fail(const std::string& why) { return err.empty() ? (err = why, false) : false; }
    Line* Take(const std::string& path)
    {
        auto it = lines.find(path);
        if (it == lines.end())
            return nullptr;
        it->second.used = true;
        return &it->second;
    }
    template <class T> void operator()(const char* k, h2::Fact<T>& f)
    {
        const std::string path = Join(at, k);
        f.Clear();
        Line* l = Take(path);
        if (!l)
            return missing.push_back(path);
        if (l->value == "none")
            return f.SetNone();
        T v{};
        if (!ParseValue(l->value, v))
            return (void)Fail("line " + std::to_string(l->line) + ": " + path + ": not a value of its kind: " + l->value);
        f.Set(v);
    }
    template <class T> std::enable_if_t<kLeaf<T>> operator()(const char* k, T& x)
    {
        const std::string path = Join(at, k);
        Line* l = Take(path);
        if (l && !ParseValue(l->value, x))
            Fail("line " + std::to_string(l->line) + ": " + path + ": not a value of its kind: " + l->value);
    }
    template <class T> std::enable_if_t<std::is_class_v<T> && !kLeaf<T> && !IsFact<T>::value> operator()(const char* k, T& x)
    {
        const std::string up = at;
        at = Join(up, k);
        Fields(*this, x);
        at = up;
    }
    template <class T, size_t N> void operator()(const char* k, T (&a)[N])
    {
        const std::string up = at, base = Join(up, k);
        for (size_t i = 0; i < N; ++i)
            at = Index(base, i), Fields(*this, a[i]);
        at = up;
    }
    template <class T> void operator()(const char* k, std::vector<T>& a)
    {
        const std::string up = at, base = Join(up, k);
        // its length: the highest index any line names + 1 (each index below it must be named too: no hole)
        size_t n = 0;
        std::set<size_t> seen;
        const std::string head = base + "[";
        for (auto it = lines.lower_bound(head); it != lines.end() && it->first.compare(0, head.size(), head) == 0; ++it)
        {
            const size_t close = it->first.find(']', head.size());
            if (close == std::string::npos || close == head.size() || close - head.size() > 4)
                return (void)Fail("line " + std::to_string(it->second.line) + ": " + it->first + ": a bad index");
            size_t i = 0;
            for (size_t c = head.size(); c < close; ++c)
            {
                if (it->first[c] < '0' || it->first[c] > '9')
                    return (void)Fail("line " + std::to_string(it->second.line) + ": " + it->first + ": a bad index");
                i = i * 10 + static_cast<size_t>(it->first[c] - '0');
            }
            seen.insert(i), n = std::max(n, i + 1);
        }
        if (seen.size() != n)
            return (void)Fail(base + ": a list with a hole (every index below its last must be named)");
        a.assign(n, T());
        for (size_t i = 0; i < n; ++i)
            at = Index(base, i), Fields(*this, a[i]);
        at = up;
    }
};
// Each `path = value` line of `text`, in order: `f(path, value, line number)`, which may refuse it (false, `err` its reason);
// blank lines and comments skipped. False: `err` names the line and the reason
template <class F> bool EachLine(const std::string& text, std::string& err, F&& f)
{
    int number = 0;
    for (size_t pos = 0; pos < text.size();)
    {
        const size_t end = std::min(text.find('\n', pos), text.size());
        std::string line = text.substr(pos, end - pos);
        pos = end + 1, ++number;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t a = line.find_first_not_of(" \t");
        if (a == std::string::npos || line[a] == '#')
            continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            return err = "line " + std::to_string(number) + ": no '='", false;
        std::string key = line.substr(a, eq - a), value = line.substr(eq + 1);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t'))
            key.pop_back();
        const size_t vb = value.find_first_not_of(" \t"), ve = value.find_last_not_of(" \t");
        value = vb == std::string::npos ? std::string() : value.substr(vb, ve - vb + 1);
        if (key.empty())
            return err = "line " + std::to_string(number) + ": no name before '='", false;
        if (!f(key, value, number))
            return err = "line " + std::to_string(number) + ": " + key + " " + err, false;
    }
    return true;
}
// The model in `text` into `out` (a fresh model first). False: `err` names the line and the reason; `missing` (optional)
// the facts it does not name, unknown.
inline bool Read(const std::string& text, h2::Model& out, std::string& err, std::vector<std::string>* missing = nullptr)
{
    out = h2::Model();
    Reader r;
    if (!EachLine(text, err, [&](const std::string& key, const std::string& value, int number) {
            return r.lines.emplace(key, Reader::Line{value, number, false}).second || (err = "named twice", false);
        }))
        return false;
    Fields(r, out);
    if (!r.err.empty())
        return err = r.err, out = h2::Model(), false;
    for (const auto& kv : r.lines)
        if (!kv.second.used)
            return err = "line " + std::to_string(kv.second.line) + ": " + kv.first + ": no such field", out = h2::Model(), false;
    if (missing)
        *missing = r.missing;
    return true;
}

// ---- facts laid over a model (the game's TEST ONLY `hud2 core facts`): lines of the format, each in place of the model's
// own; a line `<list>[] =` drops the model's rows of that list first (the lines' own rows of it stay)
struct Overlay
{
    std::map<std::string, std::string> facts;
    std::vector<std::string> dropped; // the dropped lists, each as "<list>["
    bool Empty() const { return facts.empty() && dropped.empty(); }
    bool Names(const std::string& path) const { return facts.count(path) != 0; }
};
// `text` into `out`. False (`err` the reason, `out` as it was): no line in it, or its facts alone do not read as a model
inline bool ReadOverlay(const std::string& text, Overlay& out, std::string& err)
{
    Overlay o;
    std::string alone;
    if (!EachLine(text, err, [&](const std::string& key, const std::string& value, int) {
            if (key.size() > 2 && key.compare(key.size() - 2, 2, "[]") == 0)
                return value.empty() ? (o.dropped.push_back(key.substr(0, key.size() - 1)), true) : (err = "drops a list: no value", false);
            alone += key + " = " + value + "\n";
            return o.facts.emplace(key, value).second || (err = "named twice", false);
        }))
        return false;
    h2::Model probe;
    if (o.Empty())
        return err = "no fact in it", false;
    if (!Read(alone, probe, err))
        return false;
    return out = std::move(o), true;
}
// `o` over `m`. False (`err` the reason): the two together do not read as a model; `m` as it was
inline bool LayOver(const Overlay& o, h2::Model& m, std::string& err)
{
    std::string text;
    if (!EachLine(Write(m), err, [&](const std::string& key, const std::string& value, int) {
            const bool gone = o.Names(key) || std::any_of(o.dropped.begin(), o.dropped.end(), [&](const std::string& l) { return key.compare(0, l.size(), l) == 0; });
            if (!gone)
                text += key + " = " + value + "\n";
            return true;
        }))
        return false;
    for (const auto& f : o.facts)
        text += f.first + " = " + f.second + "\n";
    h2::Model over;
    if (!Read(text, over, err))
        return false;
    return m = std::move(over), true;
}

// ---- the walk over every fact (the unit test's robust check, the report's unknown list): `f(path, known)` per fact,
// in the lists' order, over the lists as long as they are now
template <class F> struct Walker
{
    F& f;
    std::string at;
    template <class T> void operator()(const char* k, h2::Fact<T>& x) { f(Join(at, k), x.k); }
    template <class T> std::enable_if_t<kLeaf<T>> operator()(const char*, T&) {}
    template <class T> std::enable_if_t<std::is_class_v<T> && !kLeaf<T> && !IsFact<T>::value> operator()(const char* k, T& x)
    {
        const std::string up = at;
        at = Join(up, k);
        Fields(*this, x);
        at = up;
    }
    template <class T, size_t N> void operator()(const char* k, T (&a)[N])
    {
        const std::string up = at, base = Join(up, k);
        for (size_t i = 0; i < N; ++i)
            at = Index(base, i), Fields(*this, a[i]);
        at = up;
    }
    template <class T> void operator()(const char* k, std::vector<T>& a)
    {
        const std::string up = at, base = Join(up, k);
        for (size_t i = 0; i < a.size(); ++i)
            at = Index(base, i), Fields(*this, a[i]);
        at = up;
    }
};
template <class F> void Walk(h2::Model& m, F f)
{
    Walker<F> w{f, std::string()};
    Fields(w, m);
}
} // namespace h2text
