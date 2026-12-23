// FLvibed - the differential world's rows (bench R2-1, route 2 beside route 1): `flworld run --script diff` prints what each
// verb left behind as rows "D\t<verb>\t<field>\t<value>", one world on the install's own DLLs (route 1, the truth) and one on a
// rebuild's (route 2); `flworld diff` compares the two, field by field. Pure and header only; unit test
// tests\unit\world_diff_test.cpp. A verb is "<family>:<detail>" (buy:0x96F89B89); the table is per family. A row route 1 has
// and route 2 lacks is a divergence ("(not reached)"), as is a row only route 2 has; never a failure of the runner.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace worlddiff
{
struct Row
{
    std::string verb, field, value;
};

// The "D\t" rows of a world's output, in order (other lines and a row with fewer than three tabs' worth of parts are not rows;
// a trailing '\r' is dropped). The value is everything after the third tab, tabs included.
inline std::vector<Row> Parse(const std::string& text)
{
    std::vector<Row> out;
    size_t i = 0;
    while (i < text.size())
    {
        size_t e = text.find('\n', i);
        if (e == std::string::npos)
            e = text.size();
        std::string l = text.substr(i, e - i);
        i = e + 1;
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.compare(0, 2, "D\t") != 0)
            continue;
        const size_t a = 2, b = l.find('\t', a);
        if (b == std::string::npos)
            continue;
        const size_t c = l.find('\t', b + 1);
        if (c == std::string::npos)
            continue;
        out.push_back({l.substr(a, b - a), l.substr(b + 1, c - b - 1), l.substr(c + 1)});
    }
    return out;
}

inline std::string Family(const std::string& verb)
{
    const size_t c = verb.find(':');
    return c == std::string::npos ? verb : verb.substr(0, c);
}

struct Tally
{
    std::string family;
    int fields = 0, equal = 0, unreached = 0; // unreached: route 1's rows route 2 has no row for
};
struct Divergence
{
    std::string verb, field, truth, other; // truth: route 1's value ("(not in route 1)" for a row only route 2 has)
};
struct Result
{
    std::vector<Tally> families; // in route 1's order of first appearance
    std::vector<Divergence> diverged;
    int fields = 0, equal = 0;
};

// Route 1's rows against route 2's. A (verb, field) repeated within one side compares its n-th copy with the other side's
// n-th copy. Route 2's extra rows count as fields of their family, never equal.
inline Result Compare(const std::vector<Row>& truth, const std::vector<Row>& other)
{
    Result r;
    std::map<std::pair<std::string, std::string>, std::vector<size_t>> index;
    for (size_t i = 0; i < other.size(); ++i)
        index[{other[i].verb, other[i].field}].push_back(i);
    std::map<std::pair<std::string, std::string>, size_t> seen;
    std::vector<bool> used(other.size(), false);
    std::map<std::string, size_t> fam;
    auto tally = [&](const std::string& verb) -> Tally& {
        const std::string f = Family(verb);
        auto it = fam.find(f);
        if (it == fam.end())
        {
            it = fam.emplace(f, r.families.size()).first;
            r.families.push_back(Tally{f});
        }
        return r.families[it->second];
    };
    for (const Row& t : truth)
    {
        Tally& tl = tally(t.verb);
        ++tl.fields, ++r.fields;
        const auto key = std::make_pair(t.verb, t.field);
        const size_t n = seen[key]++;
        const auto it = index.find(key);
        if (it == index.end() || n >= it->second.size())
        {
            ++tl.unreached;
            r.diverged.push_back({t.verb, t.field, t.value, "(not reached)"});
            continue;
        }
        const Row& o = other[it->second[n]];
        used[it->second[n]] = true;
        if (o.value == t.value)
            ++tl.equal, ++r.equal;
        else
            r.diverged.push_back({t.verb, t.field, t.value, o.value});
    }
    for (size_t i = 0; i < other.size(); ++i)
        if (!used[i])
        {
            Tally& tl = tally(other[i].verb);
            ++tl.fields, ++r.fields;
            r.diverged.push_back({other[i].verb, other[i].field, "(not in route 1)", other[i].value});
        }
    return r;
}

// The client calls of one verb, as one value: consecutive repeats folded ("SetCash*3 SetEquipment").
struct Trace
{
    std::string text, last;
    int run = 0;
    void Add(const char* name)
    {
        if (run && last == name)
        {
            ++run;
            return;
        }
        Flush();
        last = name, run = 1;
    }
    void Flush()
    {
        if (!run)
            return;
        if (!text.empty())
            text += ' ';
        text += last;
        if (run > 1)
            text += "*" + std::to_string(run);
        run = 0;
    }
    std::string Take()
    {
        Flush();
        std::string t = text.empty() ? std::string("(none)") : text;
        text.clear(), last.clear();
        return t;
    }
};
} // namespace worlddiff
