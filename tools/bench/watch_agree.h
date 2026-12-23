// The watcher's two-run comparison (`flbench watch <run> --agree <other run>`, watch.cpp): pure, header only. Unit test
// tests\unit\engine_hold_test.cpp (watch_agree).
//
// Each run's findings.tsv as its own judge wrote it (a header line, then one finding a line: transition, rule, control, frames,
// picture); a finding's key is its first three columns. A key only one run has is a difference, unless both runs make that
// finding (rule and control) in different transitions: then it is "intermittent", named and not counted, because the game's own
// timer decides after which transition it lands (the hover help's rest timer puts its one ToolTip frame after one close or the
// next). Only a finding about a named control can be intermittent: a control written in parentheses is no control but a region
// of the transition's own page (T7's "(text boxes)": the open's page against its settled picture), so such a finding belongs to
// its transition and another transition's never stands in for it (E1's verifier, finding F2, audit 332_: three new T7s at the
// commodity, repair and final-stage opens could never count against B1's run).
#pragma once

#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace benchagree
{
inline std::set<std::string> Keys(const std::string& tsv)
{
    std::set<std::string> k;
    std::istringstream in(tsv);
    std::string l;
    std::getline(in, l); // (the header)
    while (std::getline(in, l))
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        size_t p = l.find('\t');
        p = p == std::string::npos ? p : l.find('\t', p + 1);
        p = p == std::string::npos ? p : l.find('\t', p + 1);
        if (!l.empty())
            k.insert(l.substr(0, p));
    }
    return k;
}

// a key's finding without its transition: "rule\tcontrol"
inline std::string What(const std::string& key) { return key.substr(key.find('\t') + 1); }
// the finding names a control (not a region in parentheses): only such a finding can be intermittent
inline bool NamesControl(const std::string& key)
{
    const std::string w = What(key);
    const size_t t = w.find('\t');
    return t != std::string::npos && t + 1 < w.size() && w[t + 1] != '(';
}

struct Result
{
    std::vector<std::string> onlyA, onlyB;      // differences: a key one run has and the other has not
    std::vector<std::string> interA, interB;    // intermittent: the same finding of a named control, in another transition
    size_t keysA = 0, keysB = 0;
    bool Agree() const { return onlyA.empty() && onlyB.empty(); }
};

inline Result Compare(const std::string& tsvA, const std::string& tsvB)
{
    Result r;
    const std::set<std::string> ka = Keys(tsvA), kb = Keys(tsvB);
    r.keysA = ka.size(), r.keysB = kb.size();
    std::set<std::string> wa, wb;
    for (const std::string& k : ka)
        wa.insert(What(k));
    for (const std::string& k : kb)
        wb.insert(What(k));
    for (const std::string& k : ka)
        if (!kb.count(k))
            (NamesControl(k) && wb.count(What(k)) ? r.interA : r.onlyA).push_back(k);
    for (const std::string& k : kb)
        if (!ka.count(k))
            (NamesControl(k) && wa.count(What(k)) ? r.interB : r.onlyB).push_back(k);
    return r;
}
} // namespace benchagree
