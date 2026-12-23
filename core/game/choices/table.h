// FLvibed - HD Edition's installer choices as data: what a choice is, which of its values stands in an install, and what has to be
// handed out (view.h) for another one. The rows: rows.h. Nothing here knows a choice by name: a new choice is a row.
//
// The installer does three things: it renames a file beside the one in use (`x_new.ale` -> `x.ale`, the old one `x_vanilla.ale`), it
// replaces text in a settings file, and it writes bytes. Every alternative stays on disk, so each part of a choice can be read (which
// value's side is there?) and answered otherwise without a file of the install changed:
//   swap    DIR\ # a.x, b.y  | suffix | ...    who opens a.x is given the file that holds the value now; a folder's name works too
//   take    EXE\x.conf       | - | EXE\y.conf  the same for a file that is renamed INTO its place whole ("-": the value does not use it)
//   load    d3d8.dll         | - | EXE\y.dll   the same for a library loaded by Windows ("-": Windows' own)
//   key     FILE # key       | value | ...     every line `key = value` that holds one of these; a `*` stands for what is kept
//   key!    FILE # key       | value | ...     one setting: whatever it holds is replaced
//   text    FILE             | line ^ line | ...  whole lines, one after the other; a `*` stands for what is kept
//   add     FILE # line      | - | line ^ line    lines that follow that line; `line ^ next`: only where `next` follows it (with `~`: put in,
//                                              never taken out, as the shipped file has the same lines elsewhere)
//   item    FILE # key       | - | member      a member of one of ReShade's lists, by its name
//   raw     FILE # hex       | hex | ...       bytes at that offset of a settings file that is no text; raw!: whatever it holds is replaced
//   plugin                   | - | x.dll       the active line of dacom.ini [Libraries]; "-": commented out
//   bytes   Place            | hex | ...       a place of the exe or of a library (rows.h kPlaces), set in memory; a choice's places
//                                              go in together or not at all, one marked `?` by itself
//   even    id # id          | yes | -          no part of the install's either: as the value is picked, the game's option of the first id
//                                              (hexadecimal) takes the second's value, once
//   need    FILE # key > DIR\ | any | -        no part of the install's choice: a value cannot do without the files that the key's lines (the
//                                              commented ones too) name in DIR; one of them is enough
// Before the target may stand `{choice=a,b}` (the part counts only with that value of an EARLIER choice) and `[choice,choice]` (one
// pattern for each pair of values, the first's value counting slowest). Kinds may end in `?` (a part the install may lack) or `~`
// (followed, never taken as evidence). A pattern `n/a` = this value is not offered here; `=` = the same as the first; `own X` = X tells an
// install that has this value, but where X does not stand nothing is handed out for it: FLvibed does the value itself (View::ours).
// Lines between a choice's values and its parts:
//   does    module deed                            the module of FLvibed's ([Modules]) that does its `own` values, off: they are not to be had;
//                                                  the deed is its name for it (View::ours)
//   was     FILE # section key | old=value, ...    a setting FLvibed had for this before: taken over once, unseen (`old=-`: what the install has)
//   without FILE, FILE | value                     an install with none of these files stands on this value until the player picks
// Pure; unit test: tests\unit\choices_table_test.cpp.
#pragma once
#include "game/choices/view.h"

#include <functional>

namespace choices
{
constexpr int kInstalled = -1; // a pick: as the installer left it
constexpr int kUnknown = -1;   // a state: none of the values, or more than one

enum class When : char { Now, Room, Start }; // at once; the next room or the next way into space; the next start of the game

struct Part
{
    enum Kind : char { Swap, Take, Load, Key, Text, Add, Item, Raw, Plugin, Bytes, Need, Even } kind = Swap;
    bool single = false, optional = false, follows = false;
    int onlyWith = -1; // the choice this part hangs on, and its values
    std::vector<int> onlyValues;
    std::vector<int> by; // the choices its patterns count through (one: its own)
    std::string target, key;
    std::vector<std::string> names; // Swap
    std::vector<std::string> patterns;
    std::vector<char> own; // by pattern
};
struct Value
{
    std::string id, name;
};
struct Choice
{
    std::string id, name, help, standard; // standard: HD Edition's own default
    std::string mod, modFile;             // whose setting it is, and the file that says this mod is installed
    When when = When::Start;
    bool trial = false; // a bad pick can keep the game from starting: a start that fails goes back to the last that worked
    bool asks = false;  // ... and only the player sees whether the picture is right: he is asked, and no answer goes back too
    bool undo = false;  // ... and going back is done in the running game: its display is set up again
    std::vector<Value> values;
    int head = -1;                    // Rows::heads: where it stands on the options page
    std::string does, deed;           // the module of the `own` values, and what it calls them
    std::string wasFile, wasSection, wasKey; // the setting it was before, and each old value's
    std::vector<std::pair<std::string, int>> wasValues;
    std::vector<std::string> without; // none of these files there: `elsewhere` stands without a pick
    int elsewhere = -1;
    std::vector<Part> parts;
    int ValueOf(const std::string& v) const
    {
        for (size_t i = 0; i < values.size(); ++i)
            if (values[i].id == v)
                return static_cast<int>(i);
        return -1;
    }
};

// ------------------------------------------------------------------ the rows' text
inline std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") + 1 - a);
}
inline std::vector<std::string> Split(const std::string& s, const char* by)
{
    std::vector<std::string> out;
    const size_t n = strlen(by);
    for (size_t at = 0;;)
    {
        const size_t end = s.find(by, at);
        out.push_back(Trim(s.substr(at, end == std::string::npos ? end : end - at)));
        if (end == std::string::npos)
            return out;
        at = end + n;
    }
}
inline int IndexOf(const std::vector<Choice>& all, const std::string& id)
{
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].id == id)
            return static_cast<int>(i);
    return -1;
}

inline bool ParsePart(const std::vector<Choice>& all, int own, std::string kind, std::string rest, Part& p)
{
    static const char* const kKinds[] = {"swap", "take", "load", "key", "text", "add", "item", "raw", "plugin", "bytes", "need", "even"};
    while (!kind.empty() && strchr("?!~", kind.back()))
    {
        (kind.back() == '?' ? p.optional : kind.back() == '!' ? p.single : p.follows) = true;
        kind.pop_back();
    }
    int k = -1;
    for (int i = 0; i < static_cast<int>(std::size(kKinds)); ++i)
        if (kind == kKinds[i])
            k = i;
    if (k < 0)
        return false;
    p.kind = static_cast<Part::Kind>(k);
    p.by = {own};
    while (!rest.empty() && (rest[0] == '{' || rest[0] == '['))
    {
        const size_t end = rest.find(rest[0] == '{' ? '}' : ']');
        if (end == std::string::npos)
            return false;
        const std::string in = rest.substr(1, end - 1);
        if (rest[0] == '{')
        {
            const size_t eq = in.find('=');
            p.onlyWith = eq == std::string::npos ? -1 : IndexOf(all, Trim(in.substr(0, eq)));
            if (p.onlyWith < 0 || p.onlyWith >= own)
                return false;
            for (const std::string& v : Split(in.substr(eq + 1), ","))
            {
                p.onlyValues.push_back(all[p.onlyWith].ValueOf(v));
                if (p.onlyValues.back() < 0)
                    return false;
            }
        }
        else
        {
            p.by.clear();
            for (const std::string& c : Split(in, ","))
            {
                p.by.push_back(IndexOf(all, c));
                if (p.by.back() < 0)
                    return false;
            }
            if (std::find(p.by.begin(), p.by.end(), own) == p.by.end())
                return false;
        }
        rest = Trim(rest.substr(end + 1));
    }
    p.patterns = Split(rest, "|");
    const std::vector<std::string> target = Split(p.patterns[0], "#");
    p.patterns.erase(p.patterns.begin());
    p.target = target[0];
    p.key = target.size() > 1 ? target[1] : "";
    if (p.kind == Part::Swap)
        p.names = Split(p.key, ",");
    for (std::string& s : p.patterns)
        if (s == "=")
            s = p.patterns[0];
    for (std::string& s : p.patterns)
    {
        p.own.push_back(s.rfind("own ", 0) == 0);
        s = p.own.back() ? Trim(s.substr(4)) : s;
    }
    size_t want = 1;
    for (const int c : p.by)
        want *= all[c].values.size();
    const bool keyed = p.kind == Part::Swap || p.kind == Part::Key || p.kind == Part::Add || p.kind == Part::Item || p.kind == Part::Raw || p.kind == Part::Need || p.kind == Part::Even;
    return p.patterns.size() == want && p.target.empty() == (p.kind == Part::Plugin) && p.key.empty() != keyed;
}

// A head of the options page, in the order the rows name them first.
struct Head
{
    std::string page, name;
};

// The rows read; `bad` (if any) is given the first line that is none. A part stands under its choice, after its values.
inline std::vector<Choice> ParseRows(const std::string& text, std::string* bad = nullptr, std::vector<Head>* heads = nullptr)
{
    std::vector<Choice> all;
    std::vector<Head> pages;
    int head = -1; // whose the choices after it are
    std::vector<std::string> mod; // whose the choices after it are
    for (const std::string& line : Split(text, "\n"))
    {
        if (line.empty() || line[0] == '/')
            continue;
        const size_t sp = std::min(line.find(' '), line.size());
        const std::string word = line.substr(0, sp), rest = Trim(line.substr(sp));
        bool ok = false;
        if (word == "mod")
        {
            mod = Split(rest, "|"), ok = mod.size() == 2; // name | file
        }
        else if (word == "page")
        {
            const std::vector<std::string> c = Split(rest, "|"); // page | head
            for (head = 0; head < static_cast<int>(pages.size()) && c.size() == 2 && (pages[head].page != c[0] || pages[head].name != c[1]);)
                ++head;
            if ((ok = c.size() == 2) && head == static_cast<int>(pages.size()))
                pages.push_back({c[0], c[1]});
        }
        else if (word == "choice")
        {
            const std::vector<std::string> c = Split(rest, "|"); // id | name | when [trial [asks [undo]]] | standard | help
            if (c.size() == 5 && IndexOf(all, c[0]) < 0)
            {
                Choice ch;
                ch.id = c[0], ch.name = c[1], ch.standard = c[3], ch.help = c[4];
                if (mod.size() == 2)
                    ch.mod = mod[0], ch.modFile = mod[1];
                ch.when = c[2].rfind("now", 0) == 0 ? When::Now : c[2].rfind("room", 0) == 0 ? When::Room : When::Start;
                ch.trial = c[2].find("trial") != std::string::npos, ch.asks = c[2].find("asks") != std::string::npos, ch.undo = c[2].find("undo") != std::string::npos;
                ch.head = head;
                all.push_back(ch);
                ok = true;
            }
        }
        else if (word == "value" && !all.empty() && all.back().parts.empty())
        {
            const std::vector<std::string> c = Split(rest, "|");
            if (c.size() == 2)
                all.back().values.push_back({c[0], c[1]}), ok = true;
        }
        else if (word == "does" && !all.empty() && all.back().parts.empty())
        {
            const size_t at = rest.find(' ');
            all.back().does = rest.substr(0, at), all.back().deed = at == std::string::npos ? "" : Trim(rest.substr(at)), ok = !all.back().deed.empty();
        }
        else if (word == "was" && !all.empty() && all.back().parts.empty())
        {
            Choice& ch = all.back();
            const std::vector<std::string> c = Split(rest, "|"), at = Split(c[0], "#"), key = Split(at.back(), " ");
            if ((ok = c.size() == 2 && at.size() == 2 && key.size() == 2))
                ch.wasFile = at[0], ch.wasSection = key[0], ch.wasKey = key[1];
            for (const std::string& v : ok ? Split(c[1], ",") : std::vector<std::string>())
            {
                const size_t eq = std::min(v.find('='), v.size());
                const std::string to = v.substr(std::min(eq + 1, v.size()));
                ch.wasValues.push_back({v.substr(0, eq), to == "-" ? kInstalled : ch.ValueOf(to)});
                ok = ok && (to == "-" || ch.wasValues.back().second >= 0);
            }
        }
        else if (word == "without" && !all.empty() && all.back().parts.empty())
        {
            const std::vector<std::string> c = Split(rest, "|");
            if (c.size() == 2)
                all.back().without = Split(c[0], ","), all.back().elsewhere = all.back().ValueOf(c[1]), ok = all.back().elsewhere >= 0;
        }
        else if (!all.empty())
        {
            Part p;
            ok = ParsePart(all, static_cast<int>(all.size()) - 1, word, rest, p);
            if (ok)
                all.back().parts.push_back(p);
        }
        if (!ok && bad && bad->empty())
            *bad = line;
    }
    if (heads)
        *heads = pages;
    return all;
}

// ------------------------------------------------------------------ an install
struct Place
{
    std::string module, sig; // its file in EXE\, the bytes round it ("??" = any)
    int off = 0;
};
struct Install
{
    std::function<bool(const std::string&)> exists;             // a file or a folder under the game folder
    std::function<bool(const std::string&, std::string&)> read; // a file, whole
    std::function<bool(const std::string&, Place&)> place;      // rows.h kPlaces, flexe.h, by name
    std::function<bool(const std::string&, std::string&)> kept; // may be empty: the derived copy another program wrote in since
    std::function<bool(const std::string&)> module;             // may be empty (yes): a module of FLvibed's is on
};

// The one offset in `bytes` at which the signature's place stands; false: nowhere, or more than once.
inline bool Offset(const std::string& bytes, const Place& p, u32& at)
{
    std::vector<int> sig;
    for (const std::string& s : Split(p.sig, " "))
        sig.push_back(s == "??" ? -1 : HexBytes(s).empty() ? -2 : HexBytes(s)[0]);
    size_t anchor = 0; // the first byte that is known
    while (anchor < sig.size() && sig[anchor] < 0)
        ++anchor;
    if (anchor == sig.size() || std::find(sig.begin(), sig.end(), -2) != sig.end() || bytes.size() < sig.size())
        return false;
    const char* const all = bytes.data();
    int found = 0;
    for (const char* q = all + anchor; (q = static_cast<const char*>(memchr(q, sig[anchor], all + bytes.size() - q))) != nullptr; ++q)
    {
        const size_t from = static_cast<size_t>(q - all) - anchor;
        if (from + sig.size() > bytes.size())
            break;
        size_t i = anchor;
        while (i < sig.size() && (sig[i] < 0 || sig[i] == static_cast<u8>(all[from + i])))
            ++i;
        if (i == sig.size() && ++found == 1)
            at = static_cast<u32>(from + p.off);
    }
    return found == 1;
}

// ------------------------------------------------------------------ text
// A line as the game reads it: without the note behind it, its blanks one each.
inline std::string Plain(const std::string& line)
{
    std::string out;
    bool blank = false;
    for (size_t i = 0; i < line.size(); ++i)
    {
        const char c = line[i];
        if (c == ';' && blank && !out.empty())
            break;
        if (c == ' ' || c == '\t' || c == '\r')
            blank = true;
        else
        {
            if (blank && !out.empty())
                out += ' ';
            out += c, blank = false;
        }
    }
    return out;
}
// What `*` stands for in `pattern`, in order; false: `s` is no such text.
inline bool Match(const std::string& pattern, const std::string& s, std::vector<std::string>& stars)
{
    stars.clear();
    size_t at = 0, p = 0;
    for (;;)
    {
        const size_t star = pattern.find('*', p);
        const std::string piece = pattern.substr(p, star == std::string::npos ? star : star - p);
        if (star == std::string::npos) // (the last piece ends the text)
        {
            if (p == 0)
                return s == pattern;
            if (s.size() < at + piece.size() || s.compare(s.size() - piece.size(), piece.size(), piece) != 0)
                return false;
            stars.push_back(s.substr(at, s.size() - piece.size() - at));
            return true;
        }
        const size_t found = p == 0 ? (s.compare(0, piece.size(), piece) == 0 ? 0 : std::string::npos) : s.find(piece, at);
        if (found == std::string::npos)
            return false;
        if (p)
            stars.push_back(s.substr(at, found - at));
        at = found + piece.size(), p = star + 1;
    }
}
inline std::string Fill(const std::string& pattern, const std::vector<std::string>& stars)
{
    std::string out;
    size_t n = 0;
    for (const char c : pattern)
        out += c != '*' ? std::string(1, c) : n < stars.size() ? stars[n++] : "";
    return out;
}

// Whether `want` stands in `text` from line `at` on; `kept`: what its `*`s stand for, a list for each line.
inline bool LinesMatch(const std::vector<std::string>& text, size_t at, const std::vector<std::string>& want, std::vector<std::vector<std::string>>* kept = nullptr)
{
    std::vector<std::string> stars;
    for (size_t k = 0; k < want.size(); ++k)
    {
        if (at + k >= text.size() || !Match(Plain(want[k]), Plain(text[at + k]), stars))
            return false;
        if (kept)
            kept->push_back(stars);
    }
    return true;
}

// A text file by its lines, each with its own ending.
struct Lines
{
    std::vector<std::string> text, end;
    explicit Lines(const std::string& all)
    {
        for (size_t at = 0; at < all.size();)
        {
            const size_t nl = all.find('\n', at), stop = nl == std::string::npos ? all.size() : nl;
            const size_t last = stop > at && all[stop - 1] == '\r' ? stop - 1 : stop;
            text.push_back(all.substr(at, last - at));
            end.push_back(all.substr(last, (nl == std::string::npos ? stop : stop + 1) - last));
            at = nl == std::string::npos ? all.size() : nl + 1;
        }
    }
    std::string All() const
    {
        std::string out;
        for (size_t i = 0; i < text.size(); ++i)
            out += text[i] + end[i];
        return out;
    }
    void Insert(size_t at, const std::string& line)
    {
        const std::string nl = at && !end[at - 1].empty() ? end[at - 1] : "\r\n";
        if (at && end[at - 1].empty())
            end[at - 1] = nl;
        text.insert(text.begin() + static_cast<ptrdiff_t>(at), line);
        end.insert(end.begin() + static_cast<ptrdiff_t>(at), nl);
    }
    void Erase(size_t at)
    {
        text.erase(text.begin() + static_cast<ptrdiff_t>(at));
        end.erase(end.begin() + static_cast<ptrdiff_t>(at));
    }
};

// Where a line's value stands: `key = value ; note`; false: no such key on it.
inline bool ValueAt(const std::string& line, const std::string& key, size_t& from, size_t& to)
{
    const size_t a = line.find_first_not_of(" \t"), eq = line.find('=');
    if (a == std::string::npos || eq == std::string::npos || Lower(Trim(line.substr(a, eq - a))) != Lower(key))
        return false;
    from = std::min(line.find_first_not_of(" \t", eq + 1), line.size());
    to = line.size();
    for (size_t i = from; i < line.size(); ++i)
        if (line[i] == ';' && (i == from || line[i - 1] == ' ' || line[i - 1] == '\t'))
        {
            to = i;
            break;
        }
    while (to > from && (line[to - 1] == ' ' || line[to - 1] == '\t' || line[to - 1] == '\r'))
        --to;
    return true;
}

// A member of one of ReShade's lists: the effect's name, '@' and the file it is in. A row names the effect; its whole spelling stands in
// the file itself (its other list has them all), "" = nowhere.
inline bool IsMember(const std::string& member, const std::string& name) { return member.substr(0, member.find('@')) == name; }
inline std::string Spelled(const std::string& bytes, const std::string& name)
{
    for (const std::string& line : Lines(bytes).text)
        for (const std::string& m : Split(line.substr(line.find('=') + 1), ","))
            if (m.size() > name.size() && m[name.size()] == '@' && IsMember(m, name))
                return m;
    return "";
}

// The lines of dacom.ini [Libraries]: the active one of a library, or the commented one.
struct Library
{
    std::string name, line; // lower case; as it would be read
    bool active = false;
};
inline std::vector<Library> Libraries(const std::string& dacom)
{
    std::vector<Library> out;
    bool in = false;
    for (const std::string& l : Lines(dacom).text)
    {
        const std::string t = Trim(l);
        if (!t.empty() && t[0] == '[')
            in = Lower(t).rfind("[libraries]", 0) == 0;
        else if (in && !t.empty())
        {
            const bool off = t[0] == ';';
            const std::string line = off ? Trim(t.substr(std::min(t.find_first_not_of(';'), t.size()))) : t, name = LibraryOf(line);
            // (a comment that is no library: "EMAURER now include any ...")
            if (name.size() > 4 && name.compare(name.size() - 4, 4, ".dll") == 0)
                out.push_back({name, Trim(line.substr(0, line.find(';'))), !off});
        }
    }
    return out;
}

// ------------------------------------------------------------------ one part: which values it fits, and the change to another
// What a value's side is made of now, as each kind needs it. `view`: what the choices before this one hand out.
struct Deriving
{
    const Install& in;
    View view;
    std::map<std::string, std::string> texts;  // under the root, lower case -> the bytes to hand out
    std::map<std::string, std::string> names;  // the same, as written
    std::set<std::string> changed;             // of these: a pick asks for it (a kept copy alone is no reason)
    std::vector<std::pair<int, LineRule>> lines; // by the place in the list
    std::string group; // the choice being derived

    explicit Deriving(const Install& i) : in(i) {}

    // Another program's own changes since stand in the copy: the copy is built on, every value set in it again.
    bool Keeps(const std::string& path) const
    {
        std::string copy;
        return in.kept && in.kept(path, copy);
    }

    // The file that stands for `path` now (a take of an earlier choice).
    std::string Stands(const std::string& path) const
    {
        const auto it = view.files.find(Lower(path));
        return it == view.files.end() ? path : it->second;
    }
    bool Read(const std::string& path, std::string& out) const { return in.read(Stands(path), out); } // as installed
    bool Made(const std::string& path, std::string& out) const                                      // what is being handed out
    {
        const auto it = texts.find(Lower(path));
        if (it != texts.end())
            return out = it->second, true;
        return (in.kept && in.kept(path, out)) || Read(path, out);
    }
    void Put(const std::string& path, const std::string& bytes)
    {
        texts[Lower(path)] = bytes;
        names[Lower(path)] = path;
    }
};

inline std::string Sibling(const std::string& name, const std::string& suffix)
{
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name + suffix : name.substr(0, dot) + suffix + name.substr(dot);
}

struct Sides
{
    bool there = false;    // the install has this part
    std::vector<char> fit; // by pattern: what stands is this one's
    std::vector<char> can; // by pattern: it can be handed out
    int named = 0, missing = 0; // Need: its files, and those that are not there
};

// No line of another value's stands beside this one's (a list with some lines of each).
inline bool Alone(const Part& p, const Sides& s, size_t at)
{
    for (size_t i = 0; i < p.patterns.size(); ++i)
        if ((p.kind == Part::Key || p.kind == Part::Text) && s.fit[i] && p.patterns[i] != p.patterns[at])
            return false;
    return true;
}

inline std::string BaseOf(const Part& p) { return p.kind == Part::Load ? "EXE\\" + p.target : p.target; }

// `own`: the choice's parts (a library renamed into a place can be lent from the place another part of it names).
inline Sides Look(const Part& p, const std::vector<Part>& own, const Deriving& d)
{
    const size_t n = p.patterns.size();
    Sides s;
    s.fit.assign(n, 0), s.can.assign(n, 0);
    const auto na = [&](size_t i) { return p.patterns[i] == "n/a"; };
    std::string bytes;
    std::vector<std::string> stars;
    switch (p.kind)
    {
    case Part::Swap:
    {
        s.there = true;
        s.fit.assign(n, 1), s.can.assign(n, 1);
        for (const std::string& name : p.names)
        {
            const auto at = [&](const std::string& suffix) { return p.target + Sibling(name, suffix); };
            const bool base = d.in.exists(at("")), moved = d.in.exists(at("_vanilla"));
            std::vector<std::string> gone;
            bool any = moved;
            for (const std::string& q : p.patterns)
                if (!q.empty() && q != "-" && q != "n/a")
                {
                    const bool here = d.in.exists(at(q));
                    any = any || here;
                    if (!here && std::find(gone.begin(), gone.end(), q) == gone.end())
                        gone.push_back(q);
                }
            s.there = s.there && (base || any);
            for (size_t i = 0; i < n; ++i)
            {
                const std::string& q = p.patterns[i];
                const bool fits = na(i)        ? false
                                  : q == "-"   ? moved && !base
                                  : q.empty()  ? base && !moved && gone.empty()
                                               : base && moved && gone.size() == 1 && gone[0] == q;
                s.fit[i] = s.fit[i] && fits;
                s.can[i] = s.can[i] && (fits || (base && q != "-" && !na(i) && (q.empty() ? moved : std::find(gone.begin(), gone.end(), q) == gone.end())));
            }
        }
        break;
    }
    case Part::Take:
    case Part::Load:
    {
        s.there = true;
        std::vector<std::string> gone;
        int sources = 0;
        for (const std::string& q : p.patterns)
            if (q != "-" && q != "n/a")
            {
                ++sources;
                if (!d.in.exists(q) && std::find(gone.begin(), gone.end(), q) == gone.end())
                    gone.push_back(q);
            }
        bool placed = false; // renamed into a place of this choice's
        for (const Part& o : own)
            placed = placed || (o.kind == p.kind && d.in.exists(BaseOf(o)));
        for (size_t i = 0; i < n; ++i)
        {
            const std::string& q = p.patterns[i];
            const bool free = q == "-" && p.kind == Part::Take; // (a value that does not use the file says nothing about it)
            s.fit[i] = !na(i) && (free || (q == "-" ? !placed : placed && gone.size() == 1 && gone[0] == q));
            s.can[i] = !na(i) && (s.fit[i] || q == "-" || d.in.exists(q) || (placed && gone.size() == 1 && gone[0] == q));
        }
        break;
    }
    case Part::Key:
    {
        if (!d.Read(p.target, bytes))
            break;
        const Lines l(bytes);
        size_t from = 0, to = 0;
        for (const std::string& line : l.text)
            if (ValueAt(line, p.key, from, to))
            {
                s.there = true;
                for (size_t i = 0; i < n; ++i)
                    s.fit[i] = s.fit[i] || (!na(i) && Match(Plain(p.patterns[i]), Plain(line.substr(from, to - from)), stars));
            }
        const bool known = std::find(s.fit.begin(), s.fit.end(), 1) != s.fit.end();
        for (size_t i = 0; i < n; ++i)
            s.can[i] = !na(i) && s.there && (known || p.single);
        break;
    }
    case Part::Text:
    {
        if (!d.Read(p.target, bytes))
            break;
        s.there = true;
        const Lines l(bytes);
        for (size_t i = 0; i < n; ++i)
        {
            const std::vector<std::string> want = Split(p.patterns[i], "^");
            for (size_t at = 0; at < l.text.size() && !s.fit[i] && !na(i); ++at)
                s.fit[i] = LinesMatch(l.text, at, want);
        }
        const bool known = std::find(s.fit.begin(), s.fit.end(), 1) != s.fit.end();
        for (size_t i = 0; i < n; ++i)
            s.can[i] = !na(i) && known;
        break;
    }
    case Part::Add:
    {
        if (!d.Read(p.target, bytes))
            break;
        const Lines l(bytes);
        const auto holds = [&](const std::string& want) {
            return std::find_if(l.text.begin(), l.text.end(), [&](const std::string& t) { return Plain(t) == Plain(want); }) != l.text.end();
        };
        const bool hangs = p.key.find('^') != std::string::npos; // (on the line after it, in what the parts before this one made: the shipped lines say nothing of it)
        s.there = hangs || holds(p.key);
        for (size_t i = 0; i < n; ++i)
        {
            bool all = true, none = true;
            for (const std::string& q : p.patterns)
                if (q != "-")
                    for (const std::string& line : Split(q, "^"))
                        (holds(line) ? none : all) = false;
            s.fit[i] = hangs ? p.patterns[i] == "-" : p.patterns[i] == "-" ? none : all;
            s.can[i] = s.there;
        }
        break;
    }
    case Part::Item:
    {
        if (!d.Read(p.target, bytes))
            break;
        size_t from = 0, to = 0;
        for (const std::string& line : Lines(bytes).text)
            if (!s.there && ValueAt(line, p.key, from, to))
            {
                s.there = true;
                const std::vector<std::string> list = Split(line.substr(from, to - from), ",");
                const auto holds = [&](const std::string& q) { return std::any_of(list.begin(), list.end(), [&](const std::string& m) { return IsMember(m, q); }); };
                for (size_t i = 0; i < n; ++i)
                {
                    s.fit[i] = p.patterns[i] == "-" ? std::none_of(p.patterns.begin(), p.patterns.end(), holds) : holds(p.patterns[i]);
                    s.can[i] = p.patterns[i] == "-" || !Spelled(bytes, p.patterns[i]).empty();
                }
            }
        break;
    }
    case Part::Raw:
    case Part::Bytes:
    {
        std::string file = p.target;
        u32 at = 0;
        bool ok = true;
        if (p.kind == Part::Raw)
            at = static_cast<u32>(strtoul(p.key.c_str(), nullptr, 16));
        else
        {
            Place place;
            ok = d.in.place(p.target, place);
            file = "EXE\\" + place.module;
            ok = ok && d.in.read(file, bytes) && Offset(bytes, place, at);
        }
        if (!ok || (p.kind == Part::Raw && !d.Read(file, bytes)))
            break;
        bool known = false;
        for (size_t i = 0; i < n; ++i)
        {
            const std::vector<u8> want = HexBytes(p.patterns[i]);
            s.fit[i] = !want.empty() && at + want.size() <= bytes.size() && memcmp(bytes.data() + at, want.data(), want.size()) == 0;
            known = known || s.fit[i];
        }
        s.there = true;
        for (size_t i = 0; i < n; ++i)
            s.can[i] = (known || (p.kind == Part::Raw && p.single)) && !na(i);
        break;
    }
    case Part::Even:
        s.there = true, s.fit.assign(n, 1), s.can.assign(n, 1);
        break;
    case Part::Need:
    {
        const std::vector<std::string> key = Split(p.key, ">");
        if (key.size() != 2 || !d.Read(p.target, bytes))
            break;
        size_t from = 0, to = 0;
        for (const std::string& line : Lines(bytes).text)
            if (const std::string bare = line.substr(std::min(line.find_first_not_of("; \t"), line.size())); ValueAt(bare, key[0], from, to))
                ++s.named, s.missing += d.in.exists(key[1] + bare.substr(from, to - from)) ? 0 : 1;
        s.there = true, s.fit.assign(n, 1);
        for (size_t i = 0; i < n; ++i)
            s.can[i] = p.patterns[i] == "-" || s.missing < s.named;
        break;
    }
    case Part::Plugin:
    {
        if (!d.in.read("EXE\\dacom.ini", bytes))
            break;
        std::string active;
        for (const Library& l : Libraries(bytes))
            for (const std::string& q : p.patterns)
                if (q != "-" && Lower(q) == l.name)
                {
                    s.there = true;
                    if (l.active)
                        active = l.name;
                }
        for (size_t i = 0; i < n; ++i)
        {
            s.fit[i] = p.patterns[i] == "-" ? active.empty() : active == Lower(p.patterns[i]);
            s.can[i] = s.there && (p.patterns[i] == "-" || d.in.exists("EXE\\" + p.patterns[i]));
        }
        break;
    }
    }
    if (!s.there)
        s.fit.assign(n, 0), s.can.assign(n, 0);
    return s;
}

// What stands is changed to pattern `to` in `d`; Look said it can.
inline void Change(const Part& p, const std::vector<Part>& own, const Sides& s, size_t to, Deriving& d)
{
    const std::string& q = p.patterns[to];
    std::string bytes;
    std::vector<std::string> stars;
    switch (p.kind)
    {
    case Part::Swap:
        for (const std::string& name : p.names)
        {
            const std::string base = p.target + Sibling(name, ""), other = p.target + Sibling(name, q.empty() ? "_vanilla" : q);
            if (d.in.exists(other))
                d.view.files[Lower(base)] = other;
        }
        return;
    case Part::Take:
        if (q != "-" && d.in.exists(q))
            d.view.files[Lower(p.target)] = q;
        return;
    case Part::Load:
    {
        std::string from = q == "-" || d.in.exists(q) ? q : "";
        for (const Part& o : own)
            if (from.empty() && o.kind == Part::Load && d.in.exists(BaseOf(o)))
                from = BaseOf(o);
        if (!from.empty())
            d.view.loads.push_back({from == "-" ? "" : from, Lower(p.target)});
        return;
    }
    case Part::Key:
    {
        d.Made(p.target, bytes);
        Lines l(bytes);
        size_t from = 0, end = 0;
        for (std::string& line : l.text)
            if (ValueAt(line, p.key, from, end))
            {
                std::string now;
                for (size_t i = 0; i < p.patterns.size() && now.empty(); ++i)
                    if (p.patterns[i] != "n/a" && Match(Plain(p.patterns[i]), Plain(line.substr(from, end - from)), stars))
                        now = Fill(q, stars);
                if (now.empty() && p.single)
                    now = q;
                if (!now.empty())
                    line = line.substr(0, from) + now + line.substr(end);
            }
        return d.Put(p.target, l.All());
    }
    case Part::Text:
    {
        d.Made(p.target, bytes);
        Lines l(bytes);
        const std::vector<std::string> put = Split(q, "^");
        for (size_t i = 0; i < p.patterns.size(); ++i)
        {
            const std::vector<std::string> want = Split(p.patterns[i], "^");
            for (size_t at = 0; s.fit[i] && i != to && want.size() == put.size() && at < l.text.size(); ++at)
                if (std::vector<std::vector<std::string>> kept; LinesMatch(l.text, at, want, &kept))
                    for (size_t j = 0; j < put.size(); ++j)
                        l.text[at + j] = Fill(put[j], kept[j]);
        }
        return d.Put(p.target, l.All());
    }
    case Part::Add:
    {
        d.Made(p.target, bytes);
        Lines l(bytes);
        const std::vector<std::string> after = Split(p.key, "^");
        for (const std::string& other : p.patterns)
            if (other != "-" && !p.follows)
                for (const std::string& line : Split(other, "^"))
                    for (size_t i = l.text.size(); i-- > 0;)
                        if (Plain(l.text[i]) == Plain(line))
                            l.Erase(i);
        if (q != "-")
            for (size_t i = l.text.size(); i-- > 0;)
                if (LinesMatch(l.text, i, after))
                {
                    size_t at = i + 1;
                    for (const std::string& line : Split(q, "^"))
                        l.Insert(at++, line);
                }
        return d.Put(p.target, l.All());
    }
    case Part::Item:
    {
        d.Made(p.target, bytes);
        Lines l(bytes);
        size_t from = 0, end = 0;
        for (std::string& line : l.text)
            if (ValueAt(line, p.key, from, end))
            {
                std::string list;
                const auto add = [&](const std::string& member) { list += (list.empty() ? "" : ",") + member; };
                for (const std::string& m : Split(line.substr(from, end - from), ","))
                    if (!m.empty() && std::none_of(p.patterns.begin(), p.patterns.end(), [&](const std::string& o) { return IsMember(m, o); }))
                        add(m);
                if (q != "-")
                    add(Spelled(bytes, q));
                line = line.substr(0, from) + list + line.substr(end);
                break;
            }
        return d.Put(p.target, l.All());
    }
    case Part::Raw:
    {
        d.Made(p.target, bytes);
        const std::vector<u8> put = HexBytes(q);
        const size_t at = strtoul(p.key.c_str(), nullptr, 16);
        if (at + put.size() <= bytes.size())
            memcpy(&bytes[at], put.data(), put.size());
        return d.Put(p.target, bytes);
    }
    case Part::Bytes:
    {
        Place place;
        u32 at = 0;
        for (size_t i = 0; i < p.patterns.size(); ++i)
            if (s.fit[i] && d.in.place(p.target, place) && d.in.read("EXE\\" + place.module, bytes) && Offset(bytes, place, at))
            {
                d.view.bytes.push_back({Lower(place.module), at, HexBytes(p.patterns[i]), HexBytes(q), p.optional ? d.group + " (" + p.target + ")" : d.group});
                return;
            }
        return;
    }
    case Part::Plugin:
    {
        d.in.read("EXE\\dacom.ini", bytes);
        const std::vector<Library> all = Libraries(bytes);
        std::string before; // the active line above
        for (size_t i = 0; i < all.size(); ++i)
        {
            const bool ours = std::any_of(p.patterns.begin(), p.patterns.end(), [&](const std::string& o) { return Lower(o) == all[i].name; });
            if (ours && all[i].active)
                d.lines.push_back({static_cast<int>(i), {q == "-" ? LineRule::Off : LineRule::As, all[i].name, q == "-" ? "" : q}});
            if (ours && all[i].active)
                return;
            if (all[i].active)
                before = all[i].name;
            else if (all[i].name == Lower(q) && !before.empty() && before != "flvibed.dll")
            {
                d.lines.push_back({static_cast<int>(i), {LineRule::After, before, all[i].line}});
                return;
            }
        }
        return;
    }
    case Part::Need:
    case Part::Even: return;
    }
}

// ------------------------------------------------------------------ the whole table over an install
struct Row
{
    int installed = kUnknown; // the value the installer left (through what the choices before it hand out); kUnknown: no one value
    int usual = kUnknown;     // what stands without a pick: that one, or the choice's `without` value
    int running = kUnknown;   // what is handed out now
    bool refused = false;     // a pick that cannot be handed out here: as installed
    std::vector<char> offered; // by value
    enum class Lacks : char { Nothing, Some, All } lacks = Lacks::Nothing; // of the files a value needs
    bool Offered() const { return std::count(offered.begin(), offered.end(), 1) > 1 || lacks == Lacks::All; } // (a value's files gone: the row stands and says so)
};
struct Result
{
    std::vector<Row> rows;
    View view;                                // root and loads, files, lines, bytes
    std::map<std::string, std::string> texts;   // the derived files: under the root -> its bytes
    std::map<std::string, std::string> sources; // and the install's file each was made from
};
// Where a derived copy lies, under the game folder.
inline std::string DerivedPath(const std::string& path) { return "EXE\\FLvibed\\view\\" + path; }

// `picks`: a value for each choice, or kInstalled.
inline Result Derive(const std::vector<Choice>& all, const std::vector<int>& picks, const Install& in)
{
    Result r;
    Deriving d(in);
    r.rows.resize(all.size());
    for (size_t c = 0; c < all.size(); ++c)
    {
        Row& row = r.rows[c];
        const size_t values = all[c].values.size();
        std::vector<Sides> sides;
        std::vector<const Part*> parts;
        bool lacks = false;
        for (const Part& p : all[c].parts)
        {
            if (p.onlyWith >= 0 && std::find(p.onlyValues.begin(), p.onlyValues.end(), r.rows[p.onlyWith].running) == p.onlyValues.end())
            {
                // (a library of the install's that the value chosen elsewhere does not go with)
                if (p.kind == Part::Load && r.rows[p.onlyWith].running >= 0 && in.exists(BaseOf(p)))
                    d.view.loads.push_back({"", Lower(p.target)});
                continue;
            }
            const Sides s = Look(p, all[c].parts, d);
            if (!s.there && (p.optional || p.follows))
                continue;
            lacks = lacks || !s.there;
            if (p.kind == Part::Need && s.missing)
                row.lacks = s.missing < s.named ? Row::Lacks::Some : Row::Lacks::All;
            sides.push_back(s), parts.push_back(&p);
        }
        // A part's pattern for value `v` of this choice, the other choices it counts through as given (`with` by choice).
        const auto index = [&](const Part& p, int v, const std::function<int(int)>& with) {
            int i = 0;
            for (const int b : p.by)
            {
                const int w = b == static_cast<int>(c) ? v : with(b);
                i = i < 0 || w < 0 ? -1 : i * static_cast<int>(all[b].values.size()) + w;
            }
            return i;
        };
        const auto installed = [&](int b) { return r.rows[b].installed; };
        const auto running = [&](int b) { return r.rows[b].running; };
        const bool does = all[c].does.empty() || !in.module || in.module(all[c].does);
        std::vector<char> fits(values, !parts.empty() && !lacks);
        row.offered.assign(values, !parts.empty() && !lacks);
        bool evidence = false;
        for (size_t k = 0; k < parts.size(); ++k)
        {
            for (size_t v = 0; v < values; ++v)
            {
                const int was = index(*parts[k], static_cast<int>(v), installed), now = index(*parts[k], static_cast<int>(v), running);
                if (!parts[k]->follows)
                    fits[v] = fits[v] && was >= 0 && sides[k].fit[was];
                if (parts[k]->optional && parts[k]->follows) // (keeps no value from being had)
                    continue;
                row.offered[v] = row.offered[v] && now >= 0 && sides[k].can[now] && (does || !parts[k]->own[now] || sides[k].fit[now]);
            }
            evidence = evidence || !parts[k]->follows;
        }
        if (evidence && std::count(fits.begin(), fits.end(), 1) == 1)
            row.installed = static_cast<int>(std::find(fits.begin(), fits.end(), 1) - fits.begin());
        row.usual = row.installed;
        if (all[c].elsewhere >= 0 && row.offered[all[c].elsewhere] && std::none_of(all[c].without.begin(), all[c].without.end(), in.exists))
            row.usual = all[c].elsewhere;
        const int pick = c < picks.size() ? picks[c] : kInstalled;
        row.refused = pick >= 0 && (pick >= static_cast<int>(values) || !row.offered[pick]);
        row.running = pick >= 0 && !row.refused ? pick : row.usual;
        if (row.running < 0)
            continue;
        d.group = all[c].id;
        const auto moved = [&](int b) { return b >= 0 && r.rows[b].running != r.rows[b].installed; };
        for (size_t k = 0; k < parts.size(); ++k)
        {
            const Part& p = *parts[k];
            const int to = index(p, row.running, running);
            if (p.kind == Part::Need && row.lacks == Row::Lacks::Some && p.patterns[to] == "-")
                row.lacks = Row::Lacks::Nothing; // (what runs does without them)
            // a library is in its place, or it is not, whatever the value's other evidence says
            const bool stands = to < 0 || (p.kind == Part::Load && p.patterns[to] != "-" ? sides[k].fit[to] && in.exists(BaseOf(p))
                                           : p.kind == Part::Load                        ? !in.exists(BaseOf(p))
                                                                                         : sides[k].fit[to] != 0 && Alone(p, sides[k], static_cast<size_t>(to)));
            if (to >= 0 && p.own[to])
            {
                if (!stands)
                    d.view.ours.insert(all[c].deed);
                continue;
            }
            // (no evidence, so what stands may be the player's own: only a change of what it follows asks for it)
            if (p.follows && !moved(p.onlyWith) && std::none_of(p.by.begin(), p.by.end(), moved))
                continue;
            const bool text = p.kind == Part::Key || p.kind == Part::Text || p.kind == Part::Add || p.kind == Part::Item || p.kind == Part::Raw;
            if (!stands && sides[k].can[to] && text)
                d.changed.insert(Lower(p.target));
            if ((!stands || (text && to >= 0 && d.Keeps(p.target))) && to >= 0 && sides[k].can[to])
                Change(p, all[c].parts, sides[k], static_cast<size_t>(to), d);
        }
    }
    std::stable_sort(d.lines.begin(), d.lines.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [at, line] : d.lines)
        d.view.lines.push_back(line);
    for (const auto& [path, bytes] : d.texts)
        if (d.changed.count(path))
        {
            r.texts[d.names[path]] = bytes;
            r.sources[d.names[path]] = d.Stands(d.names[path]);
            d.view.files[path] = DerivedPath(d.names[path]);
        }
    r.view = d.view;
    return r;
}
} // namespace choices
