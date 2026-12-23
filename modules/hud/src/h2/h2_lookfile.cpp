// HUD 2's look files (h2_lookfile.h): the lines, the cells by their rules, the same line twice.
#include "h2_lookfile.h"

#include "h2_text.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace h2::lookfile
{
namespace
{
std::string Short(float v)
{
    char b[32];
    snprintf(b, sizeof b, "%g", static_cast<double>(v));
    return b;
}
// "4 .. 400 u"
std::string Range(const Rule& r)
{
    return (r.above ? "above " : "") + Short(r.lo) + " .. " + Short(r.hi) + (*r.unit ? " " : "") + r.unit;
}
bool Refuse(const Rule& r, const std::string& cell, const std::string& takes, std::string& why)
{
    why = std::string(r.name) + " takes " + takes + " (not " + (cell.empty() ? std::string("an empty cell") : cell) + ")";
    return false;
}
bool InRange(const Rule& r, const std::string& cell, float& v)
{
    char* end = nullptr;
    v = strtof(cell.c_str(), &end);
    return !cell.empty() && end && !*end && std::isfinite(v) && (r.above ? v > r.lo : v >= r.lo) && v <= r.hi;
}
} // namespace

std::vector<Line> Lines(const std::string& text)
{
    std::vector<Line> out;
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    for (int no = 1; at < text.size(); ++no)
    {
        const size_t nl = text.find('\n', at);
        std::string l = text.substr(at, nl == std::string::npos ? nl : nl - at);
        at = nl == std::string::npos ? text.size() : nl + 1;
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty() || l[0] == '#')
            continue;
        Line row;
        row.no = no;
        for (size_t s = 0;;)
        {
            const size_t t = l.find('\t', s);
            row.c.push_back(l.substr(s, t == std::string::npos ? t : t - s));
            if (t == std::string::npos)
                break;
            s = t + 1;
        }
        out.push_back(std::move(row));
    }
    return out;
}

bool Words::Of(const std::string& cell, int& out) const
{
    for (int i = 0; i < n; ++i)
        if (cell == word[i])
            return out = i, true;
    if (extra && cell == extra)
        return out = extraValue, true;
    return false;
}
std::string Words::All() const
{
    std::string s;
    for (int i = 0; i < n; ++i)
        s += (i ? " | " : "") + std::string(word[i]);
    return extra ? s + " | " + extra : s;
}

std::string ValueSaid(float v)
{
    char b[32] = "";
    for (int digits = 6; digits <= 9; ++digits) // (nine always read back the same)
        if (snprintf(b, sizeof b, "%.*g", digits, static_cast<double>(v)); strtof(b, nullptr) == v)
            break;
    return b;
}
std::string ValueSaid(const Rule& r, int v)
{
    if (r.words.n && v >= 0 && v < r.words.n)
        return r.words.word[v];
    return r.words.extra && v == r.words.extraValue ? std::string(r.words.extra) : std::to_string(v);
}
std::string ValueSaid(const std::wstring& v) { return v.empty() ? std::string("-") : h2text::Utf8(v); }
bool NoQuestion(const std::string& text, std::string& why)
{
    const size_t at = text.find(kAsk);
    return at == std::string::npos || (why = "line " + std::to_string(1 + std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n')) +
                                             ": it holds the character 5, which is no text of a look file (the HUD editor's own mark)",
                                       false);
}
std::string Said(const Rule& r, const char* kind, const std::string& value, const std::string& floor)
{
    const std::string cells[] = {r.name, kind, r.unit, ValueSaid(r.lo), ValueSaid(r.hi), r.above ? "1" : "0", r.even ? "1" : "0", r.words.All(), value, floor};
    std::string s = std::string("\n") + kAsk;
    for (const std::string& c : cells)
        s += "\t" + c;
    return s;
}

bool ReadNumber(const Rule& r, const std::string& cell, float& to, std::string& why)
{
    if (cell == kAsk)
        return why = Said(r, "number"), false;
    float v = 0;
    if (!InRange(r, cell, v))
        return Refuse(r, cell, "a number, " + Range(r), why);
    to = v;
    return true;
}
bool ReadWhole(const Rule& r, const std::string& cell, int& to, std::string& why)
{
    if (cell == kAsk)
        return why = Said(r, r.words.n ? "word" : "whole"), false;
    if (r.words.n)
        return r.words.Of(cell, to) || Refuse(r, cell, r.words.All(), why);
    float v = 0;
    if (!InRange(r, cell, v) || v != floorf(v) || (r.even && static_cast<int>(v) % 2 != 0))
        return Refuse(r, cell, std::string(r.even ? "an even" : "a") + " whole number, " + Range(r), why);
    to = static_cast<int>(v);
    return true;
}
bool ReadFlag(const Rule& r, const std::string& cell, bool& to, std::string& why)
{
    if (cell == kAsk)
        return why = Said(r, "flag"), false;
    const bool on = cell == "1" || cell == "on";
    if (!on && cell != "0" && cell != "off")
        return Refuse(r, cell, "0 | 1 | off | on", why);
    to = on;
    return true;
}
bool ReadText(const Rule& r, const std::string& cell, std::wstring& to, std::string& why)
{
    if (cell == kAsk)
        return why = Said(r, "text"), false;
    std::wstring w;
    if (cell != "-" && !h2text::Wide(cell, w))
        return why = std::string(r.name) + ": its words are not UTF-8", false;
    to = w;
    return true;
}
bool ReadFloor(const Rule& r, const std::string& cell, float& to, std::string& why)
{
    const std::string name = std::string(r.name) + "'s floor";
    Rule f;
    f.name = name.c_str(), f.unit = "px", f.hi = r.hi;
    return ReadNumber(f, cell, to, why);
}

bool Seen::First(const Line& l, size_t id, std::string& why)
{
    const Cells key(l.c.begin(), id && id < l.c.size() ? l.c.begin() + static_cast<std::ptrdiff_t>(id) : l.c.end());
    const auto put = at_.emplace(key, l.no);
    if (!put.second)
        why = "the same line as line " + std::to_string(put.first->second) + " (one of them alone)";
    return put.second;
}

bool LookRow(const Cells& c, std::string& from, std::string& note, std::string& why)
{
    if (c.size() < 2 || c.size() > 4 || c[1].empty())
        return why = "the row is: look key [from | -] [note]", false;
    from = c.size() >= 3 && c[2] != "-" ? c[2] : std::string();
    note = c.size() == 4 ? c[3] : std::string();
    return true;
}
} // namespace h2::lookfile
