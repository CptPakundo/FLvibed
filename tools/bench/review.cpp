// FLvibed design bench - Review: the runs, their things to look at, the decisions (review.h; audit 344_ 2.4, unit 6).
#include "review.h"
#include "watch_view.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace benchreview
{
namespace
{
bool ReadAll(const std::string& path, std::string& out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return true;
}
std::string J(const std::string& s)
{
    std::string o = "\"";
    for (unsigned char c : s)
    {
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
        else if (c == '\n')
            o += "\\n";
        else if (c == '\r')
            o += "\\r";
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
std::vector<std::string> Lines(const std::string& text)
{
    std::vector<std::string> v;
    std::istringstream in(text);
    std::string l;
    while (std::getline(in, l))
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        v.push_back(l);
    }
    return v;
}
std::vector<std::string> Cells(const std::string& line)
{
    std::vector<std::string> c;
    size_t at = 0;
    for (;;)
    {
        const size_t t = line.find('\t', at);
        c.push_back(line.substr(at, t == std::string::npos ? std::string::npos : t - at));
        if (t == std::string::npos)
            return c;
        at = t + 1;
    }
}
std::string Today()
{
    const time_t now = time(nullptr);
    tm t{};
    localtime_s(&t, &now);
    char b[16];
    strftime(b, sizeof b, "%Y-%m-%d", &t);
    return b;
}

// ---------------------------------------------------------------- folding findings into things to look at (folds.tsv)
struct Fold
{
    std::string rule, prefix, id, says;
};
std::vector<Fold> Folds(const std::string& root)
{
    std::vector<Fold> v;
    std::string text;
    if (!ReadAll(root + "tools\\bench\\folds.tsv", text))
        return v;
    for (const std::string& l : Lines(text))
    {
        if (l.empty() || l[0] == '#')
            continue;
        const auto c = Cells(l);
        if (c.size() >= 4 && c[0] != "rule")
            v.push_back({c[0], c[1], c[2], c[3]});
    }
    return v;
}
// the rule a finding's lane is drawn under (bench.js laneOf): T1 when it is one of its rules, else its first
std::string Lane(const std::string& rule)
{
    std::string r = "+" + rule + "+";
    if (r.find("+T1+") != std::string::npos)
        return "T1";
    return rule.substr(0, rule.find('+'));
}
// the thing a finding belongs to: the first folds.tsv row of its rule whose control starts the path (* any), else the rule and
// the path's first part (the window says it from names.json's checks and controls)
void FoldOf(const std::vector<Fold>& folds, const std::string& rule, const std::string& path, std::string& id, std::string& says)
{
    const std::string lane = Lane(rule);
    for (const Fold& f : folds)
        if (f.rule == lane && (f.prefix == "*" || path.rfind(f.prefix, 0) == 0))
        {
            id = f.id, says = f.says;
            return;
        }
    id = lane + ":" + path.substr(0, path.find('/')), says.clear();
}

// ---------------------------------------------------------------- known things (known.tsv: fold, reason, day)
struct Known
{
    std::string reason, day;
};
std::string KnownPath(const std::string& root) { return root + "tools\\bench\\known.tsv"; }
std::map<std::string, Known> KnownAll(const std::string& root)
{
    std::map<std::string, Known> m;
    std::string text;
    if (!ReadAll(KnownPath(root), text))
        return m;
    for (const std::string& l : Lines(text))
    {
        if (l.empty() || l[0] == '#')
            continue;
        const auto c = Cells(l);
        if (c.size() >= 3 && c[0] != "fold")
            m[c[0]] = {c[1], c[2]};
    }
    return m;
}

// ---------------------------------------------------------------- the runs
struct Run
{
    std::string id, kind, what, name, much, result;
    long long time = 0;
    bool ok = true, engine = false;
    size_t frames = 0, transitions = 0;
    std::vector<Result::Finding> findings;
    std::vector<Result::Look> looks;
    std::map<std::string, std::string> decided; // a look's rec -> kept / put back
};
bool ReadResult(const std::string& file, Result& r)
{
    std::string text;
    if (!ReadAll(file, text))
        return false;
    for (const std::string& l : Lines(text))
    {
        const auto c = Cells(l);
        if (c.size() < 2)
            continue;
        const std::string& k = c[0];
        if (k == "what")
            r.what = c[1];
        else if (k == "kind")
            r.kind = c[1];
        else if (k == "run")
            r.run = c[1];
        else if (k == "much")
            r.much = c[1];
        else if (k == "result")
            r.result = c[1];
        else if (k == "time")
            r.time = atoll(c[1].c_str());
        else if (k == "ok")
            r.ok = c[1] == "1";
        else if (k == "finding" && c.size() >= 5)
            r.findings.push_back({c[1], c[2], c[3], atoi(c[4].c_str())});
        else if (k == "look" && c.size() >= 3)
            r.looks.push_back({c[1], atoll(c[2].c_str())});
    }
    return !r.kind.empty();
}
std::vector<Run> AllRuns(const std::string& root)
{
    std::vector<Run> runs;
    for (const benchwatch::RunKeys& k : benchwatch::RunKeysList(root))
    {
        Run r;
        r.id = k.rel, r.engine = k.engine, r.kind = k.engine ? "engine" : "watch", r.time = k.time, r.frames = k.frames, r.transitions = k.transitions;
        r.what = k.engine ? "Base screens, played by the game's engine" : "Base screens, opening and closing";
        r.name = k.rel.substr(k.rel.find_last_of('\\') + 1);
        for (const auto& x : k.keys)
            r.findings.push_back({x.rule, x.path, x.tag, x.frames});
        r.ok = r.findings.empty();
        runs.push_back(std::move(r));
    }
    const std::string dir = ResultsDir(root);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*.result.tsv").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            Result x;
            if (!ReadResult(dir + "\\" + fd.cFileName, x))
                continue;
            Run r;
            r.id = fd.cFileName, r.kind = x.kind, r.what = x.what, r.name = x.run, r.much = x.much, r.result = x.result, r.time = x.time, r.ok = x.ok;
            r.findings = x.findings, r.looks = x.looks;
            std::string dec;
            if (ReadAll(dir + "\\" + r.id.substr(0, r.id.size() - 11) + ".decided.tsv", dec))
                for (const std::string& l : Lines(dec))
                {
                    const auto c = Cells(l);
                    if (c.size() >= 2)
                        r.decided[c[0]] = c[1];
                }
            runs.push_back(std::move(r));
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(runs.begin(), runs.end(), [](const Run& a, const Run& b) { return a.time != b.time ? a.time > b.time : a.id < b.id; });
    return runs;
}
struct Thing
{
    std::string id, rule, says;
    std::vector<std::string> paths, wheres;
    std::vector<int> frames;
    const Known* known = nullptr;
};
std::vector<Thing> ThingsOf(const Run& r, const std::vector<Fold>& folds, const std::map<std::string, Known>& known)
{
    std::vector<Thing> v;
    for (const Result::Finding& f : r.findings)
    {
        std::string id, says;
        FoldOf(folds, f.rule, f.path, id, says);
        auto it = std::find_if(v.begin(), v.end(), [&](const Thing& t) { return t.id == id; });
        if (it == v.end())
        {
            Thing t;
            t.id = id, t.rule = Lane(f.rule), t.says = says;
            auto k = known.find(id);
            t.known = k == known.end() ? nullptr : &k->second;
            v.push_back(t);
            it = v.end() - 1;
        }
        if (std::find(it->paths.begin(), it->paths.end(), f.path) == it->paths.end())
            it->paths.push_back(f.path);
        if (std::find(it->wheres.begin(), it->wheres.end(), f.where) == it->wheres.end())
            it->wheres.push_back(f.where);
        it->frames.push_back(f.frames);
    }
    return v;
}
std::string List(const std::vector<std::string>& v)
{
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i)
        o += std::string(i ? ", " : "") + J(v[i]);
    return o + "]";
}
} // namespace

std::string ResultsDir(const std::string& root)
{
    const std::string d = root + "research\\experience\\bench\\results";
    CreateDirectoryA((root + "research\\experience\\bench").c_str(), nullptr);
    CreateDirectoryA(d.c_str(), nullptr);
    return d;
}

bool WriteResult(const std::string& root, const Result& r, std::string& name, std::string& err)
{
    const time_t now = r.time ? static_cast<time_t>(r.time) : time(nullptr);
    tm t{};
    localtime_s(&t, &now);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &t);
    std::string kind = r.kind;
    for (char& c : kind)
        if (!isalnum(static_cast<unsigned char>(c)))
            c = '_';
    name = kind + "_" + stamp + ".result.tsv";
    auto clean = [](std::string s)
    {
        for (char& c : s)
            if (c == '\t' || c == '\n' || c == '\r')
                c = ' ';
        return s;
    };
    std::string o = "what\t" + clean(r.what) + "\nkind\t" + clean(r.kind) + "\nrun\t" + clean(r.run) + "\ntime\t" + std::to_string(static_cast<long long>(now)) +
                     "\nmuch\t" + clean(r.much) + "\nresult\t" + clean(r.result) + "\nok\t" + (r.ok ? "1" : "0") + "\n";
    for (const auto& f : r.findings)
        o += "finding\t" + clean(f.rule) + "\t" + clean(f.path) + "\t" + clean(f.where) + "\t" + std::to_string(f.frames) + "\n";
    for (const auto& l : r.looks)
        o += "look\t" + clean(l.rec) + "\t" + std::to_string(l.pixels) + "\n";
    const std::string path = ResultsDir(root) + "\\" + name;
    std::ofstream f(path, std::ios::binary);
    if (!(f << o))
        return err = "cannot write " + path, false;
    return true;
}

std::string ListJson(const std::string& root)
{
    const std::vector<Run> runs = AllRuns(root);
    const std::vector<Fold> folds = Folds(root);
    const std::map<std::string, Known> known = KnownAll(root);
    std::set<std::string> seenKind;
    int waiting = 0;
    std::string o;
    for (const Run& r : runs)
    {
        const bool newest = seenKind.insert(r.kind).second; // (newest first: the first of its kind)
        const std::vector<Thing> things = ThingsOf(r, folds, known);
        size_t decided = 0, fresh = 0, looksDecided = 0;
        for (const Thing& t : things)
            if (t.known)
                ++decided;
            else
                fresh += t.frames.size();
        for (const auto& l : r.looks)
            looksDecided += r.decided.count(l.rec);
        const bool waits = newest && (decided < things.size() || looksDecided < r.looks.size());
        waiting += waits;
        o += std::string(o.empty() ? "" : ",\n") + "{\"id\": " + J(r.id) + ", \"kind\": " + J(r.kind) + ", \"what\": " + J(r.what) + ", \"run\": " + J(r.name) +
             ", \"time\": " + std::to_string(r.time) + ", \"much\": " + J(r.much) + ", \"result\": " + J(r.result) + ", \"ok\": " + (r.ok ? "true" : "false") +
             ", \"frames\": " + std::to_string(r.frames) + ", \"transitions\": " + std::to_string(r.transitions) + ", \"findings\": " +
             std::to_string(r.findings.size()) + ", \"new\": " + std::to_string(fresh) + ", \"things\": " + std::to_string(things.size()) +
             ", \"decided\": " + std::to_string(decided) + ", \"looks\": " + std::to_string(r.looks.size()) + ", \"looksDecided\": " +
             std::to_string(looksDecided) + ", \"newest\": " + (newest ? "true" : "false") + ", \"waiting\": " + (waits ? "true" : "false") + "}";
    }
    return "{\"ok\": true, \"waiting\": " + std::to_string(waiting) + ", \"runs\": [\n" + o + "]}";
}

std::string RunJson(const std::string& root, const std::string& id, std::string& err)
{
    const std::vector<Run> runs = AllRuns(root);
    auto it = std::find_if(runs.begin(), runs.end(), [&](const Run& r) { return r.id == id; });
    if (it == runs.end())
        return err = "no run " + id, "";
    const Run& r = *it;
    const std::vector<Fold> folds = Folds(root);
    const std::map<std::string, Known> known = KnownAll(root);
    std::string o = "{\"ok\": true, \"id\": " + J(r.id) + ", \"kind\": " + J(r.kind) + ", \"what\": " + J(r.what) + ", \"run\": " + J(r.name) +
                    ", \"time\": " + std::to_string(r.time) + ", \"engine\": " + (r.engine ? "true" : "false") + ", \"findings\": " +
                    std::to_string(r.findings.size()) + ",\n\"things\": [";
    const std::vector<Thing> things = ThingsOf(r, folds, known);
    for (size_t i = 0; i < things.size(); ++i)
    {
        const Thing& t = things[i];
        std::string frames = "[";
        for (size_t k = 0; k < t.frames.size(); ++k)
            frames += std::string(k ? ", " : "") + std::to_string(t.frames[k]);
        o += std::string(i ? ",\n" : "\n") + "{\"fold\": " + J(t.id) + ", \"rule\": " + J(t.rule) + ", \"says\": " + J(t.says) + ", \"count\": " +
             std::to_string(t.frames.size()) + ", \"paths\": " + List(t.paths) + ", \"where\": " + List(t.wheres) + ", \"frames\": " + frames + "]" +
             ", \"known\": " + (t.known ? "{\"reason\": " + J(t.known->reason) + ", \"day\": " + J(t.known->day) + "}" : std::string("null")) + "}";
    }
    o += "],\n\"looks\": [";
    for (size_t i = 0; i < r.looks.size(); ++i)
    {
        auto d = r.decided.find(r.looks[i].rec);
        o += std::string(i ? ",\n" : "\n") + "{\"rec\": " + J(r.looks[i].rec) + ", \"pixels\": " + std::to_string(r.looks[i].pixels) +
             ", \"decided\": " + (d == r.decided.end() ? std::string("null") : J(d->second)) + "}";
    }
    return o + "]}";
}

std::string Accept(const std::string& root, const std::string& fold, const std::string& reason, bool undo, std::string& err)
{
    if (fold.empty() || fold.find_first_of("\t\r\n") != std::string::npos)
        return err = "not a thing to look at: " + fold, "";
    std::string why = reason;
    while (!why.empty() && (why.back() == '\n' || why.back() == '\r' || why.back() == ' '))
        why.pop_back();
    for (char& c : why)
        if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
    if (!undo && why.empty())
        return err = "accepting as known needs a reason", "";
    std::string text;
    ReadAll(KnownPath(root), text);
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n"; // (the checkout's own line ends: an undo leaves the file as it was)
    std::string out;
    bool had = false;
    for (const std::string& l : Lines(text))
    {
        const auto c = Cells(l);
        if (!l.empty() && l[0] != '#' && c[0] == fold)
        {
            had = true;
            continue; // (replaced below, or undone)
        }
        out += l + eol;
    }
    if (out.empty())
        out = "# Findings accepted as known in the HUD Bench's Review (audit 344_ 2.4): a thing to look at (tools\\bench\\folds.tsv's fold, or" + eol +
              "# <rule>:<control>) with the maintainer's reason and the day. A known thing is no longer new in any run; Undo in Review takes it out." + eol +
              "fold\treason\tday" + eol;
    if (undo && !had)
        return err = fold + " is not accepted as known", "";
    if (!undo)
        out += fold + "\t" + why + "\t" + Today() + eol;
    std::ofstream f(KnownPath(root), std::ios::binary);
    if (!(f << out))
        return err = "cannot write tools\\bench\\known.tsv", "";
    return "{\"ok\": true, \"fold\": " + J(fold) + ", \"known\": " + (undo ? std::string("null") : "{\"reason\": " + J(why) + "}") + "}";
}

std::string DecideLook(const std::string& root, const std::string& id, const std::string& rec, const std::string& how, std::string& err)
{
    if (id.size() < 12 || id.compare(id.size() - 11, 11, ".result.tsv") != 0 || id.find_first_of("\\/:") != std::string::npos)
        return err = "not a result file: " + id, "";
    if (how != "kept" && how != "put back")
        return err = "a look is kept or put back, not " + how, "";
    const std::string path = ResultsDir(root) + "\\" + id.substr(0, id.size() - 11) + ".decided.tsv";
    std::ofstream f(path, std::ios::binary | std::ios::app);
    if (!(f << rec + "\t" + how + "\n"))
        return err = "cannot write " + path, "";
    return "{\"ok\": true, \"rec\": " + J(rec) + ", \"decided\": " + J(how) + "}";
}
} // namespace benchreview
