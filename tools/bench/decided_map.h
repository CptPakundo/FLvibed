// The decisions table's account (OW 1251: "it's not productive to just forget design decisions"): where each row of
// tools\bench\decided\decided.tsv (made by build_decided.py from rows.txt) stands in one frame the bench draws. ONE mechanism
// for every frame that carries the table; a map file says which rows it covers and where each stands. `flbench core` (HUD 2's
// new renderer, the HoloHUD: the one drawing of the flight HUD) reads two: elements_map.tsv (every decided and gone row) and
// core_map.tsv (the meter patterns and the faction looks). The other way round, Elements (below): each element the frame drew
// with the decisions that approved it.
// A map's `@scope` line (cells key=value): states=<a,b> the table states it covers, prefixes=<p,q> the ids it covers (either
// or both; none: every row), named=<disposition,...> the dispositions that need a note naming why (pending: what builds it).
// A map line: id <TAB> disposition [<TAB> when=<condition>[,<condition>]] [<TAB> note]. Dispositions: drawn:<part>[+<part>...]
// (the frame must hold each part - an element, or a part of the look the caller names - in the holo form; drawn when it shows
// one of them), off (gone: never drawn), pending (decided, its HoloHUD form not built), rule (a working rule, no part).
// `@element <id> <TAB> <note>`: an element drawn on no decision yet, why (Elements). A drawn line's `when=` conditions:
// the part exists only in a frame that meets every one (CoreFrame: house, house:<id>, target, patterns, arch12, comm:<kind>, letters:<window>); an
// unmet one is `not-in-scene (needs ...)`, never a failure, and so is a part the frame holds but does not show, with its
// reason (an element hidden by its model: no target, every fact unknown). A part the frame should hold and does not is
// ABSENT. A part (or a condition: patterns, arch12, comm:<kind>) whose look the caller did not hand in is NOT HANDED IN, or
// `left out` when the caller says it leaves that look out. Fails closed: a row in scope with no line, a line with no row in
// scope, an unknown disposition or condition, a named disposition with no note, a part ABSENT or NOT HANDED IN or a table that
// cannot be read are each a problem (the frame then FAILS).
// Pure (files read by the caller's path; nothing global); bench-only, and tests\unit\bench_decided_test.cpp's. CoreFrame
// (below): what a HoloHUD frame holds.
#pragma once
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace decidedmap
{
using Rows = std::vector<std::vector<std::string>>;

// a TAB file's rows ('#' a comment, an empty line skipped, a CR dropped); ok: the file opened
inline Rows ReadTsv(const std::string& file, bool& ok)
{
    Rows out;
    std::ifstream in(file);
    ok = in.good();
    for (std::string l; std::getline(in, l);)
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty() || l[0] == '#')
            continue;
        std::vector<std::string> c;
        size_t at = 0;
        for (size_t t; (t = l.find('\t', at)) != std::string::npos; at = t + 1)
            c.push_back(l.substr(at, t - at));
        c.push_back(l.substr(at));
        out.push_back(c);
    }
    return out;
}

// what one frame holds
struct Frame
{
    std::vector<std::pair<std::string, std::string>> parts; // (part, form): each part drawn, in its form ("holo")
    std::map<std::string, std::string> quiet;               // part -> why the frame holds it but does not show it
    std::set<std::string> asked;                            // the conditions this frame meets
    std::set<std::string> known;                            // every condition the caller can meet
    std::map<std::string, std::string> need;                // part or condition -> the look it draws with, not handed in
    std::set<std::string> leftOut;                          // the looks the caller says it leaves out
};

// the account: one `decided:` line per row in scope, the problems ("" none), the rows in scope and the count per state
struct Account
{
    std::string lines;
    std::string problems;
    int rows = 0;
    std::map<std::string, int> counts;
    bool read = false; // the files read (JudgeFiles; Judge sets it)
    std::map<std::string, std::vector<std::string>> approved; // part -> the decided rows it carries in this frame ("id (OW n)")
    std::map<std::string, int> other;                         // part -> its rows here in another state (reference, proposal, open)
    std::map<std::string, std::string> noted;                 // @element: element -> why it is drawn on no decision
    std::vector<std::string> notHere;                         // the rows a frame draws, but this one does not (not in this scene)
};

namespace detail
{
inline std::vector<std::string> Split(const std::string& s, char by)
{
    std::vector<std::string> out;
    size_t at = 0;
    for (size_t t; (t = s.find(by, at)) != std::string::npos; at = t + 1)
        out.push_back(s.substr(at, t - at));
    out.push_back(s.substr(at));
    return out;
}
inline void Add(std::string& list, const std::string& item) { list += (list.empty() ? "" : ", ") + item; }
} // namespace detail

// `mapName` names the map in the problems; the table's row 0 is its header
inline Account Judge(const Rows& table, const Rows& map, const Frame& f, const std::string& mapName)
{
    using detail::Add;
    using detail::Split;
    Account a;
    a.read = true;
    std::set<std::string> states, prefixes, named;
    bool scoped = false;
    std::string bad, missing, stale, absent, unnamed;
    std::map<std::string, std::string> lacking; // look -> the rows it draws
    std::map<std::string, std::vector<std::string>> byId;
    for (const auto& r : map)
    {
        if (r.empty())
            continue;
        if (r[0] == "@scope")
        {
            scoped = true;
            for (size_t k = 1; k < r.size(); ++k)
            {
                const size_t eq = r[k].find('=');
                const std::string key = r[k].substr(0, eq), val = eq == std::string::npos ? "" : r[k].substr(eq + 1);
                std::set<std::string>* to = key == "states" ? &states : key == "prefixes" ? &prefixes : key == "named" ? &named : nullptr;
                if (!to || val.empty())
                {
                    Add(bad, "@scope " + r[k] + " (states=, prefixes= or named= with a value)");
                    continue;
                }
                for (const std::string& v : Split(val, ','))
                    to->insert(v);
            }
        }
        else if (r[0] == "@element")
        {
            if (r.size() < 3 || r[1].empty() || r[2].empty())
                Add(bad, "@element (an id and why it is drawn on no decision)");
            else
                a.noted[r[1]] = r[2];
        }
        else if (r.size() >= 2 && byId.count(r[0]))
            Add(bad, r[0] + " (two lines)");
        else if (r.size() >= 2)
            byId[r[0]] = r;
        else
            Add(bad, r[0] + " (no disposition)");
    }
    if (!scoped)
        Add(bad, "no @scope line");
    auto inScope = [&](const std::vector<std::string>& r) {
        if (!states.empty() && !states.count(r[2]))
            return false;
        if (prefixes.empty())
            return true;
        for (const std::string& p : prefixes)
            if (r[0].compare(0, p.size(), p) == 0)
                return true;
        return false;
    };
    std::set<std::string> seen;
    for (size_t k = 1; k < table.size(); ++k) // (row 0: the header)
    {
        const auto& r = table[k];
        if (r.size() < 5 || !inScope(r))
            continue;
        ++a.rows;
        std::string cite = r[3];
        const size_t colon = cite.rfind(':'), slash = cite.rfind('\\');
        cite = cite.find("OWNER_WORDS.md") != std::string::npos ? "OW " + cite.substr(colon + 1)
                                                                  : cite.substr(slash == std::string::npos ? 0 : slash + 1);
        auto m = byId.find(r[0]);
        if (m == byId.end())
        {
            Add(missing, r[0]);
            continue;
        }
        seen.insert(r[0]);
        const std::string& d = m->second[1];
        std::vector<std::string> when;
        std::string note;
        for (size_t c = 2; c < m->second.size(); ++c)
            if (m->second[c].compare(0, 5, "when=") == 0)
                for (const std::string& w : Split(m->second[c].substr(5), ','))
                    when.push_back(w);
            else if (!m->second[c].empty())
                note += (note.empty() ? "" : " ") + m->second[c];
        std::string state = d, family = d;
        if (d.compare(0, 6, "drawn:") == 0)
        {
            const std::vector<std::string> wanted = Split(d.substr(6), '+');
            std::string needs, gone, quiet, look; // (look: the one not handed in that the row waits for)
            bool waits = false;                   // (a condition waits for it: no part draws the row without it)
            for (const std::string& w : when)
                if (!f.known.count(w))
                    Add(stale, r[0] + " (unknown when=" + w + ")");
                else if (const auto l = f.need.find(w); l != f.need.end())
                    look = l->second, waits = true;
                else if (!f.asked.count(w))
                    needs += (needs.empty() ? "" : ", ") + w;
            std::string in;
            for (const std::string& part : wanted)
            {
                bool held = false;
                for (const auto& e : f.parts)
                    held |= e.first == part && e.second == "holo";
                const auto q = f.quiet.find(part);
                if (held)
                    in += (in.empty() ? "" : "+") + part;
                else if (const auto l = f.need.find(part); l != f.need.end())
                    look = l->second;
                else if (q != f.quiet.end())
                    quiet += (quiet.empty() ? "" : "; ") + part + ": " + q->second;
                else
                    Add(gone, part);
                if (held && needs.empty() && !waits)
                    if (r[2] == "decided")
                        a.approved[part].push_back(r[0] + " (" + cite + ")");
                    else
                        ++a.other[part];
            }
            const bool lacks = waits || (in.empty() && !look.empty()), said = f.leftOut.count(look) != 0;
            family = !needs.empty() ? "not-in-scene" : lacks ? (said ? "left out" : "NOT HANDED IN") : !gone.empty() ? "ABSENT" : !in.empty() ? "drawn" : "not-in-scene";
            state = !needs.empty() ? family + " (needs " + needs + ")" : lacks ? family + " (" + look + ")" : family == "not-in-scene" ? family + " (" + quiet + ")" : family;
            if (family == "ABSENT")
                Add(absent, r[0] + " (" + gone + ")");
            if (family == "NOT HANDED IN")
                Add(lacking[look], r[0]);
            if (family == "not-in-scene")
                a.notHere.push_back(r[0]);
        }
        else if (d != "off" && d != "pending" && d != "rule")
            Add(stale, r[0] + " (disposition " + d + ")");
        if (named.count(d) && note.empty())
            Add(unnamed, r[0] + " (" + d + ")");
        ++a.counts[family];
        a.lines += "decided: " + r[0] + " | " + state + (r[2] == "decided" || r[2] == "gone" ? "" : " (" + r[2] + ")") + " | " + cite + " | " + r[1] +
                   (note.empty() ? "" : " | " + note) + "\n";
    }
    for (const auto& kv : byId)
        if (!seen.count(kv.first))
            Add(stale, kv.first + " (not a row of the table in its scope)");
    if (!bad.empty())
        a.problems += mapName + " cannot be read: " + bad + "; ";
    if (!missing.empty())
        a.problems += "decided rows the frame does not account for (no line in " + mapName + "): " + missing + "; ";
    if (!absent.empty())
        a.problems += "decided elements the frame does not draw: " + absent + "; ";
    for (const auto& [look, rows] : lacking)
        a.problems += "`" + look + "` was not handed in, nor said to be left out; the rows it draws: " + rows + "; ";
    if (!stale.empty())
        a.problems += mapName + " lines that match no decided row: " + stale + "; ";
    if (!unnamed.empty())
        a.problems += mapName + " lines with no note naming why: " + unnamed + "; ";
    return a;
}

// the files at <root>tools\bench\decided\ (decided.tsv and the map), judged; an unreadable one: the problem alone
inline Account JudgeFiles(const std::string& root, const std::string& mapName, const Frame& f)
{
    const std::string dir = root + "tools\\bench\\decided\\";
    bool okT = false, okM = false;
    const Rows table = ReadTsv(dir + "decided.tsv", okT), map = ReadTsv(dir + mapName, okM);
    if (!okT || !okM || table.size() < 2)
    {
        Account a;
        a.problems = "the decisions table cannot be read (" + dir + "decided.tsv, " + mapName + ")";
        return a;
    }
    return Judge(table, map, f, mapName);
}

// the report's tail: the lines, the rows and the count per state ("decided_rows: N", "decided_count: drawn n, ...")
inline std::string Lines(const Account& a)
{
    std::string s = a.lines + "decided_rows: " + std::to_string(a.rows) + "\n";
    if (a.counts.empty())
        return s;
    s += "decided_count:";
    bool first = true;
    for (const auto& kv : a.counts)
        s += std::string(first ? " " : ", ") + kv.first + " " + std::to_string(kv.second), first = false;
    return s + "\n";
}

// `drawn` here: the element (h2::ElementOut) covers some of the screen, as the frame measured it (FrameIn::area, which the
// caller asks for: Elements says it when it did not). A whole-screen element (the middle, the travel marks) is shown with its
// box and covers nothing while its facts are unknown
template <class El>
bool Covers(const El& e)
{
    return e.shown && e.ok && e.area > 0;
}

// Each element the frame drew with the decisions that approved it, one `element:` line each in the frame's order: the decided
// rows of every map handed in that its lines give it, how many rows in other states beside them; none decided: NOT APPROVED
// with its `@element` note or those other rows; none at all: UNACCOUNTED, a problem (into `problems`: the frame FAILS, so a new element
// cannot be drawn without its row). An element not drawn is not listed here (the report's own element lines say why).
// `approved`: those a decision approved, by id
template <class Fr>
std::string Elements(const Fr& fr, const std::vector<const Account*>& accounts, std::string& problems, std::vector<std::string>& approved)
{
    std::string s, none;
    int drawn = 0;
    approved.clear();
    for (const auto& e : fr.els)
    {
        if (!e.row || !Covers(e))
            continue;
        const std::string id = e.row->id;
        std::string by, note;
        int rows = 0, other = 0;
        for (const Account* a : accounts)
        {
            if (const auto it = a->approved.find(id); it != a->approved.end())
                for (const std::string& d : it->second)
                    detail::Add(by, d), ++rows;
            if (const auto it = a->other.find(id); it != a->other.end())
                other += it->second;
            if (const auto it = a->noted.find(id); it != a->noted.end())
                note = it->second;
        }
        ++drawn;
        if (rows)
            approved.push_back(id);
        const std::string beside = other ? std::to_string(other) + " row(s) not a decision of their own (reference, proposal, open)" : "";
        if (rows)
            s += "element: " + id + " | approved by " + std::to_string(rows) + ": " + by + (other ? " | beside them " + beside : "") + "\n";
        else if (!note.empty() || other)
            s += "element: " + id + " | NOT APPROVED | " + note + (note.empty() || !other ? "" : "; ") + beside + "\n";
        else
            s += "element: " + id + " | UNACCOUNTED\n", detail::Add(none, id);
    }
    if (fr.cost.kept && !(fr.cost.area > 0))
        problems += "what the elements cover was not measured (FrameIn::area off); ";
    if (!none.empty())
        problems += "elements drawn that no decision and no @element line names: " + none + "; ";
    return s + "elements_drawn: " + std::to_string(drawn) + ", approved " + std::to_string(approved.size()) + "\n";
}

// THE LOOKS a host hands a frame (h2_frame.h FrameIn), by the names the elements (ElementOut::need) and CoreFrame's conditions
// wait for: the one list of them and of what may be missing. `lacks`: why the game itself hands it in no frame yet (its row in
// docs\STOPGAPS.md says who ends that); null: the game's frame has it, so a check of the game's HUD without it fails.
struct HandedLook
{
    const char* name;
    bool handed;
    const char* lacks;
};
template <class In>
std::vector<HandedLook> HandedLooks(const In& in)
{
    return {{"middle", in.middle != nullptr, nullptr},
            {"travel", in.travel != nullptr, nullptr},
            {"lb", in.lb != nullptr, nullptr},
            {"edges", in.edges != nullptr, nullptr},
            {"arch12", in.archFin != nullptr, nullptr},
            {"sphere", in.sphere != nullptr, nullptr},
            {"windows", in.windows != nullptr, nullptr},
            {"damage", in.damage != nullptr, nullptr},
            {"sense", in.sense != nullptr, nullptr},
            {"patterns", in.patterns != nullptr, nullptr}};
}
// those this host did not hand in: every one, or (`gameLacks`) only those the game's frame lacks too
template <class In>
std::set<std::string> NotHanded(const In& in, bool gameLacks)
{
    std::set<std::string> out;
    for (const HandedLook& k : HandedLooks(in))
        if (!k.handed && (k.lacks || !gameLacks))
            out.insert(k.name);
    return out;
}

// A HoloHUD frame's parts and conditions, as `flbench core` and its test read them (a template so that this file needs no h2
// header; Fr is h2::Frame). An element that covers some of the screen (Covers) is a part; one not shown, one with nothing to draw, or one
// failed on purpose (a row the caller named in `failed`: FrameIn::fail, --fail), is not in this scene with its reason; one
// that failed otherwise is neither (ABSENT where a decision asks it). `face`: text was set (a glyph looked up in the frame's
// atlas, in a frame that holds a vertex: an element hidden after it was measured set none) and no voice fell back to the base face (Atlas::Fallbacks); no text set: not in this scene; a fallback: ABSENT.
// `arch.dress` (`dressed`: a house's dress handed in) stands as the arch does. Conditions: house, house:<id> for each of
// `houses` (h2::Houses' ids), target, patterns; asked: the house the frame drew (its look's type key), `targeted` (a current
// target), `patterned` (the meters' patterns handed in), `arch12` (the engine's words: FrameIn::archFin handed in) and
// `commKind` (game or light: the form of the speaker's head that stands, h2_comm.h; empty: none). What a look not handed in
// draws waits for that look (Frame::need: the element's own word, ElementOut::need - the head's and comm:<kind> the `comm`
// element's; the conditions patterns, arch12); `leftOut`: the looks the caller says it leaves out, by those names (NotHanded).
template <class Fr>
Frame CoreFrame(const Fr& fr, const std::vector<std::string>& failed, bool dressed, const std::vector<std::string>& houses, bool targeted,
                bool patterned, bool arch12, const std::string& commKind, const std::set<std::string>& leftOut, bool bars = false)
{
    Frame f;
    f.leftOut = leftOut;
    if (!patterned)
        f.need["patterns"] = "patterns";
    if (!arch12)
        f.need["arch12"] = "arch12";
    for (const auto& e : fr.els)
    {
        if (!e.row)
            continue;
        const std::string id = e.row->id;
        bool onPurpose = false;
        for (const std::string& x : failed)
            onPurpose |= x == id;
        if (Covers(e))
            f.parts.push_back({id, "holo"});
        else if (e.shown && e.ok)
            f.quiet[id] = "nothing of it to draw in this frame";
        else if (!e.shown && e.need)
            f.need[id] = e.need;
        else if (!e.shown)
            f.quiet[id] = e.gave.empty() ? "not shown" : e.gave;
        else if (onPurpose)
            f.quiet[id] = e.why.empty() ? "failed on purpose" : e.why;
    }
    if (dressed)
    {
        bool arch = false;
        for (const auto& p : f.parts)
            arch |= p.first == "arch";
        const auto q = f.quiet.find("arch");
        if (arch)
            f.parts.push_back({"arch.dress", "holo"});
        else if (q != f.quiet.end())
            f.quiet["arch.dress"] = "the arch: " + q->second;
    }
    // the arch's meters' patterns (`patterned`: FrameIn::patterns handed): `arch.pattern.shield` / `.hull` / `.engine` (the
    // throttle's cells) a part when the arch
    // said it drew it (ElementOut::drew "<band> pattern ..."), not in this scene with its fallback when the arch said one
    // (pending "the <band>'s pattern: ..."), or with the arch's reason when the arch is not shown
    for (const auto& e : fr.els)
        if (e.row && std::string(e.row->id) == "arch" && patterned)
            for (const char* band : {"shield", "hull", "engine"}) // (engine: the throttle's cells, slice 3)
            {
                const std::string part = std::string("arch.pattern.") + band, drew = std::string(band) + " pattern ", fell = std::string("the ") + band + "'s pattern";
                bool drawn = false;
                for (const std::string& s : e.drew)
                    drawn |= s.compare(0, drew.size(), drew) == 0;
                const auto q = f.quiet.find("arch");
                if (drawn && e.shown && e.ok)
                    f.parts.push_back({part, "holo"});
                else if (q != f.quiet.end())
                    f.quiet[part] = "the arch: " + q->second;
                else
                    for (const std::string& s : e.pending)
                        if (s.compare(0, fell.size(), fell) == 0)
                            f.quiet[part] = s;
            }
    // `bar.pattern`: what the other ships' bars wear (h2_barlook.h BarPattern: "... bar's pattern ..." in what an element drew, a bar
    // left plain in its `pending`). Condition `bars` (`bars`: a picture of one was handed in): met where the card or the list
    // shows; met and neither drawn nor said: ABSENT - no bar goes plain quietly
    bool worn = false, shows = false;
    for (const auto& e : fr.els)
    {
        if (!e.row || !Covers(e))
            continue;
        shows |= std::string(e.row->id) == "card" || std::string(e.row->id) == "list";
        for (const std::string& s : e.drew)
            worn |= s.find(" bar's pattern ") != std::string::npos;
        for (const std::string& s : e.pending)
            if (s.find(" bar: FALLBACK ") != std::string::npos)
                f.quiet["bar.pattern"] = s;
    }
    if (worn)
        f.parts.push_back({"bar.pattern", "holo"}), f.quiet.erase("bar.pattern");
    if (bars && shows)
        f.asked.insert("bars");
    // `head`: the speaker's head, a part when any element shown carries it (its host list: the spoken line's box, or `comm`
    // alone), else with `comm`'s reason
    for (const auto& e : fr.els)
        if (e.row && Covers(e) && !e.host.empty())
        {
            f.parts.push_back({"head", "holo"});
            f.quiet.erase("head");
            break;
        }
        else if (e.row && std::string(e.row->id) == "comm" && e.need)
            f.need["head"] = f.need["comm:game"] = f.need["comm:light"] = e.need;
        else if (e.row && std::string(e.row->id) == "comm")
            f.quiet["head"] = e.gave.empty() ? "not drawn" : e.gave;
    if (fr.atlas.lookups == 0 || fr.cost.kept == 0)
        f.quiet["face"] = "no text set";
    else if (fr.atlas.Fallbacks().empty())
        f.parts.push_back({"face", "holo"});
    f.known = {"house", "target", "patterns", "bars", "arch12", "comm:game", "comm:light", "letters:window1"};
    // `letters:<window>`: that window painted the pad's keyboard (h2_winkeys.cpp says so in ElementOut::drew): which window it is goes by the
    // page under it, so a row of the keyboard's gives its approval to no other page's window
    for (const auto& e : fr.els)
        if (e.row && Covers(e))
            for (const std::string& s : e.drew)
                if (s.compare(0, 18, "the pad's keyboard") == 0)
                    f.asked.insert(std::string("letters:") + e.row->id);
    if (arch12)
        f.asked.insert("arch12");
    if (!commKind.empty())
        f.asked.insert("comm:" + commKind);
    for (const std::string& h : houses)
        f.known.insert("house:" + h);
    if (const char* worn = fr.LookNow().type; worn[0])
        f.asked.insert("house"), f.asked.insert(std::string("house:") + worn);
    if (targeted)
        f.asked.insert("target");
    if (patterned)
        f.asked.insert("patterns");
    return f;
}
} // namespace decidedmap
