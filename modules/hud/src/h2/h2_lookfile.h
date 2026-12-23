// HUD 2's look files (modules\hud\data\looks\<part>.tsv; the game: EXE\FLvibed\looks\): the one reader of their format. A part
// gives its rows (Row) and its fields (Field: name, unit, range, words); the lines, the looks, the ranges and every refusal
// are here, so each part's file is read, refused and said the same way.
//
// The format: UTF-8 (a mark at its start dropped), CR LF or LF, cells by TAB, '#' a comment. A row is
//   look  key  [from]  [note]    a new look: a copy of `from`, a look above it, or (-, or none) the part's built defaults
//   <row> key  ...               one of the part's rows, for the look `key` above it
//   draft name                   the lines below it are a draft's over the file's (the bench's drafts, tools\bench\drafts\
//                                <name>\<part>.tsv, laid under the approved file's text: WP2 step 3): each stands in the place of
//                                the file's line that is the same line (Row::id; a `look` row: its key), one that is none of them
//                                comes after the last line of its look (a new look: at the end); then the whole is read as one.
//                                A draft's `gone <row> <the cells that name a line>` (gone el standard comm x) takes the
//                                file's same line out (none such, a line of the draft itself, or that line given too: refused)
//                                Read only where the reader is asked to (Drafts::Read: the bench's look path with a draft
//                                named, tools\bench\flight\scene.cpp LookRead); each part's ReadLook refuses the row by
//                                default, so the game, which never asks, applies no draft (the lead's ruling A, 12 Dec)
// Fails closed, the line named (a draft's: "draft <name> line <n>", its own line): an unknown row, field or word, a cell missing
// or too many, a number out of its range, and the same line twice (Row::id says what makes two lines the same; a draft's line
// over the file's is not twice, twice in the draft is), a second `draft` row. The look taken when none is named is the file's first.
//
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace h2
{
// whether a look file's `draft` row is read (the format above): every part's ReadLook refuses one unless asked
enum class Drafts
{
    Refused,
    Read
};
} // namespace h2

namespace h2::lookfile
{
using Cells = std::vector<std::string>;
struct Line
{
    int no = 0; // from 1 (a draft's line: from 1 in the draft, the line after its `draft` row)
    Cells c;    // at least one cell
    const std::string* draft = nullptr; // a draft's line: the draft's name (its `draft` row's second cell); null: the file's own
};
// the text's rows: comments and empty lines left out
std::vector<Line> Lines(const std::string& text);

// the words a cell may hold: the value is the word's place in the list; `extra` one more word with a value of its own
struct Words
{
    const char* const* word = nullptr;
    int n = 0;
    const char* extra = nullptr;
    int extraValue = 0;
    constexpr Words() = default;
    template <size_t N>
    constexpr Words(const char* const (&list)[N], const char* extraWord = nullptr, int value = 0)
        : word(list), n(static_cast<int>(N)), extra(extraWord), extraValue(value)
    {
    }
    bool Of(const std::string& cell, int& out) const;
    std::string All() const; // "a | b | c"
};

// what a cell may hold, the type left out (a number always has both ends: the live editor's slider goes from one to the other)
struct Rule
{
    const char* name = "";
    const char* unit = ""; // "u", "px", "s", "deg" ...; "" none
    float lo = 0, hi = 0;
    bool above = false; // more than lo, never lo itself
    bool even = false; // a whole number: an even one only
    Words words;       // the cell is one of these
};
// THE EDITOR'S QUESTION (the bench's live HUD editor, tools\bench\flight\looknumbers.cpp: its list of every look file's numbers is
// made of the answers, never of a list of its own). A line whose first cell, whose field's name or whose value is this one cell,
// which no file's text holds, is refused as any wrong cell is; the refusal lists what could stand there, a line each, its cells
// by TAB, the first kAsk again:
//   in a row's place     row, its form, least, most, the cells that name a line (Row)
//   in a field's name's  each field of it (Listed): name, number | whole | word | flag | text, unit, lo, hi, above, even, its
//                        words by " | ", its value in the look as read so far, its floor (none: empty)
//   in a value's         that cell's rule, the same cells, no value
constexpr char kAsk[] = "\x05";
bool NoQuestion(const std::string& text, std::string& why); // a file's text as read from the disk: refused when it holds kAsk
std::string Said(const Rule& r, const char* kind, const std::string& value = {}, const std::string& floor = {});
std::string ValueSaid(float v);               // as the file would hold it: the shortest text that reads back the same
std::string ValueSaid(const Rule& r, int v);  // a whole number, or the rule's word for it
std::string ValueSaid(const std::wstring& v); // "-": no words

// one cell read by its rule; a refusal says the name and what it takes, `to` as it was
bool ReadNumber(const Rule& r, const std::string& cell, float& to, std::string& why);
bool ReadWhole(const Rule& r, const std::string& cell, int& to, std::string& why); // a whole number, or one of the rule's words
bool ReadFlag(const Rule& r, const std::string& cell, bool& to, std::string& why); // 0 | 1 | off | on
bool ReadText(const Rule& r, const std::string& cell, std::wstring& to, std::string& why); // "-": no words
bool ReadFloor(const Rule& r, const std::string& cell, float& to, std::string& why); // a length's least size, px: 0 to the length's own end

// ---- the numbers' ends, one a family for every part's fields: past what a look drawn right can want, near enough for a slider.
// "u" is a share of the screen (h2_elements.cpp LiftU, times the HUD size: 1920x1080 at Normal is about 1,450 x 816 u), "px"
// one at 1920x1080 Normal, times the screen's scale and the HUD size (the edge arrow's rule, h2_edge.h: the screen's scale
// alone) - so one end holds from 800x600 to 4K at every HUD size.
// Only a floor is a real pixel, for small screens. A number of another family has its end, and why, at its own row.
constexpr float kSize = 200;    // u, px: a word, key, picture, sign, row or the room round it - of 1080's height 18 % in px, 24 % in u
constexpr float kThick = 40;    // u: a line, bar or dot - the height of a row of words and over
constexpr float kWide = 4000;   // u, px: a width or a place - past the widest screen (32:9 at Small: about 2,900 u)
constexpr float kFloorPx = 200; // real px: a least size - a third of the smallest screen's height (600)
constexpr float kRows = 64;     // rows of words: more of them than a screen's height has u for (17 u the smallest word)
constexpr float kCells = 40;    // a bar's cells: at 2 u between two, the gaps alone are 80 u
constexpr float kTurn = 360;    // deg: a whole turn, every direction there is; no screen scales an angle
constexpr float kEaseS = 10;    // s: a fade, flash or ease
constexpr float kHoldS = 600;   // s: how long something stands - ten minutes
constexpr float kBeatHz = 30;   // beats a second: one picture lit, one not at 60 a second (no flash limit: OW 602, 2357)

// ---- a field: its rule and where it stands in T (one of the five set)
template <class> struct MemberOf;
template <class V, class T> struct MemberOf<V T::*>
{
    using Owner = T;
};
template <auto...> struct PathOf;
template <auto M, auto... Rest> struct PathOf<M, Rest...>
{
    using Owner = typename MemberOf<decltype(M)>::Owner;
};
template <auto... M> using OwnerOf = typename PathOf<M...>::Owner;
// T's member, or a member's member: &Look::rule, &Rule::inset
template <auto M, auto... Rest> auto& PartOf(OwnerOf<M>& o)
{
    if constexpr (sizeof...(Rest) == 0)
        return o.*M;
    else
        return PartOf<Rest...>(o.*M);
}
template <class T> struct Field : Rule
{
    float& (*number)(T&) = nullptr;
    int& (*whole)(T&) = nullptr;
    bool& (*flag)(T&) = nullptr;
    std::wstring& (*text)(T&) = nullptr;
    float& (*floor)(T&) = nullptr; // a number's floor: the cell after its value (left out: the floor it has)
    template <auto... M> constexpr Field Floor() const
    {
        Field f = *this;
        f.floor = PartOf<M...>;
        return f;
    }
};
// a number in lo .. hi (an int member: a whole one)
template <auto... M> constexpr auto Number(const char* name, const char* unit, float lo, float hi)
{
    using T = OwnerOf<M...>;
    using V = std::remove_reference_t<decltype(PartOf<M...>(std::declval<T&>()))>;
    Field<T> f;
    f.name = name, f.unit = unit, f.lo = lo, f.hi = hi;
    if constexpr (std::is_same_v<V, int>)
        f.whole = PartOf<M...>;
    else
        f.number = PartOf<M...>;
    return f;
}
template <auto... M> constexpr auto Above(const char* name, const char* unit, float lo, float hi)
{
    auto f = Number<M...>(name, unit, lo, hi);
    f.above = true;
    return f;
}
template <auto... M> constexpr auto Even(const char* name, const char* unit, float lo, float hi)
{
    auto f = Number<M...>(name, unit, lo, hi);
    f.even = true;
    return f;
}
template <auto... M> constexpr auto Word(const char* name, Words words)
{
    Field<OwnerOf<M...>> f;
    f.name = name, f.words = words, f.whole = PartOf<M...>;
    return f;
}
template <auto... M> constexpr auto Flag(const char* name)
{
    Field<OwnerOf<M...>> f;
    f.name = name, f.flag = PartOf<M...>;
    return f;
}
template <auto... M> constexpr auto Text(const char* name)
{
    Field<OwnerOf<M...>> f;
    f.name = name, f.text = PartOf<M...>;
    return f;
}

template <class T> bool Put(const Field<T>& f, T& to, const std::string& cell, std::string& why)
{
    return f.number ? ReadNumber(f, cell, f.number(to), why)
         : f.whole  ? ReadWhole(f, cell, f.whole(to), why)
         : f.flag   ? ReadFlag(f, cell, f.flag(to), why)
                    : ReadText(f, cell, f.text(to), why);
}
// every field with its rule and its value (kAsk: the editor's question)
template <class T, size_t N> std::string Listed(const Field<T> (&fields)[N], const T& of)
{
    T& o = const_cast<T&>(of); // (only read)
    std::string s;
    for (const Field<T>& f : fields)
        s += Said(f, f.number ? "number" : f.whole ? (f.words.n ? "word" : "whole") : f.flag ? "flag" : "text",
                  f.number  ? ValueSaid(f.number(o))
                  : f.whole ? ValueSaid(f, f.whole(o))
                  : f.flag  ? std::string(f.flag(o) ? "1" : "0")
                            : ValueSaid(f.text(o)),
                  f.floor ? ValueSaid(f.floor(o)) : std::string());
    return s;
}
// a field by its name: cell `at` the name, the next its value, one more its floor
template <class T, size_t N> bool Set(const Field<T> (&fields)[N], T& to, const Cells& c, size_t at, std::string& why)
{
    if (c[at] == kAsk)
        return why = Listed(fields, to), false;
    for (const Field<T>& f : fields)
        if (c[at] == f.name)
        {
            if (c.size() > at + 2 && !f.floor)
                return why = c[at] + ": one value, no floor", false;
            return Put(f, to, c[at + 1], why) && (c.size() <= at + 2 || ReadFloor(f, c[at + 2], f.floor(to), why));
        }
    // (a setting that is gone, in a file of an earlier version's: passed over - the glow's own levels, now h2_paint.h kGlow)
    for (const char* gone : {"cell_glow", "bar_glow", "reach"})
        if (c[at] == gone)
            return true;
    return why = "no setting " + c[at], false;
}
// every field in its order, a cell each from cell `at`
template <class T, size_t N> bool Place(const Field<T> (&fields)[N], T& to, const Cells& c, size_t at, std::string& why)
{
    for (size_t i = 0; i < N; ++i)
        if (!Put(fields[i], to, c[at + i], why))
            return false;
    return true;
}
// every field's value into a key (h2_paint.h Hash)
template <class H, class T, size_t N> void Stamp(H& h, const Field<T> (&fields)[N], const T& of)
{
    T& o = const_cast<T&>(of); // (only read)
    for (const Field<T>& f : fields)
    {
        f.number ? h.F(f.number(o)) : f.whole ? h.I(f.whole(o)) : f.flag ? h.I(f.flag(o) ? 1 : 0) : h.S(f.text(o));
        if (f.floor)
            h.F(f.floor(o));
    }
}

// ---- a part's rows
template <class Look> struct Row
{
    const char* name; // its first cell
    const char* form; // the whole row, said when its cells do not count
    size_t least, most; // its cells, the name and the look's key among them
    size_t id;        // two lines whose first `id` cells are equal are the same line (0: all their cells)
    bool (*read)(Look& k, const Cells& c, std::string& why);
};
// the lines seen in one text
class Seen
{
public:
    // false (and why) when the line stands above already
    bool First(const Line& l, size_t id, std::string& why);

private:
    std::map<Cells, int> at_;
};
// a `look` row's cells, all but what `from` names
bool LookRow(const Cells& c, std::string& from, std::string& note, std::string& why);

template <class Look> Look* Find(std::vector<Look>& looks, const std::string& key)
{
    for (Look& l : looks)
        if (l.key == key)
            return &l;
    return nullptr;
}
template <class Look, size_t N> bool ReadLine(const Line& l, const Row<Look> (&rows)[N], Seen& seen, std::vector<Look>& looks, std::string& why)
{
    if (l.c[0] == "look")
    {
        std::string from, note;
        if (!LookRow(l.c, from, note, why))
            return false;
        if (Find(looks, l.c[1]))
            return why = "look " + l.c[1] + " stands above already", false;
        Look k;
        if (!from.empty())
        {
            const Look* f = Find(looks, from);
            if (!f)
                return why = "look " + l.c[1] + ": no look " + from + " above it to copy", false;
            k = *f;
        }
        k.key = l.c[1], k.note = note;
        looks.push_back(k);
        return true;
    }
    std::string names = "look";
    if (l.c[0] == kAsk) // (the editor's question: the part's rows)
    {
        for (const Row<Look>& r : rows)
            why += std::string("\n") + kAsk + "\t" + r.name + "\t" + r.form + "\t" + std::to_string(r.least) + "\t" + std::to_string(r.most) + "\t" + std::to_string(r.id);
        return false;
    }
    for (const Row<Look>& r : rows)
    {
        if (l.c[0] != r.name)
        {
            names += std::string(" | ") + r.name;
            continue;
        }
        if (l.c.size() < r.least || l.c.size() > r.most)
            return why = std::string("the row is: ") + r.form, false;
        Look* k = Find(looks, l.c[1]);
        if (!k)
            return why = l.c[0] + ": no look " + l.c[1] + " above it", false;
        if (!seen.First(l, r.id, why))
            return false;
        if (!r.read(*k, l.c, why))
            return why = l.c[0] + ": " + why, false;
        return true;
    }
    return why = "a row is " + names + ", not " + l.c[0], false;
}
// the look `key` of the file's text (none named: its first); false (and why, with the line) when the text does not read whole
// or has no such look, `out` as it was
inline std::string Where(const Line& l) { return (l.draft ? "draft " + *l.draft + " line " : "line ") + std::to_string(l.no); }
// what makes two lines the same: the part's row's Row::id, a `look` row's key (0: all their cells)
template <class Look, size_t N> size_t IdOf(const Line& l, const Row<Look> (&rows)[N])
{
    for (const Row<Look>& r : rows)
        if (l.c[0] == r.name)
            return r.id;
    return l.c[0] == "look" ? 2 : 0;
}
// the lines under a `draft` row laid over the file's above it (the format above); `name` holds the draft's name for them; a
// reader not asked to take drafts (Drafts::Refused) refuses the row
template <class Look, size_t N> bool Over(std::vector<Line>& lines, const Row<Look> (&rows)[N], Drafts drafts, std::string& name, std::string& why)
{
    size_t d = 0;
    while (d < lines.size() && lines[d].c[0] != "draft")
        ++d;
    if (d == lines.size())
        return true;
    if (drafts != Drafts::Read)
        return why = Where(lines[d]) + ": a draft row, and this reader takes none (h2::Drafts: the bench's drafts alone)", false;
    if (lines[d].c.size() != 2 || lines[d].c[1].empty())
        return why = Where(lines[d]) + ": the row is: draft name", false;
    name = lines[d].c[1];
    std::vector<Line> file(lines.begin(), lines.begin() + static_cast<std::ptrdiff_t>(d));
    Seen seen;               // (the draft's own lines)
    std::vector<Cells> gone; // (the file's lines its `gone` rows took out)
    for (size_t i = d + 1; i < lines.size(); ++i)
    {
        Line l = lines[i];
        l.no -= lines[d].no, l.draft = &name;
        std::string w;
        if (l.c[0] == "draft")
            return why = Where(l) + ": a second draft row", false;
        const bool out = l.c[0] == "gone"; // (gone <row> <the cells that name its line>: the file's same line taken out)
        Line t = l;
        if (out)
            t.c.erase(t.c.begin());
        const size_t id = t.c.empty() || t.c[0] == "look" ? 0 : IdOf(t, rows);
        if (out && (!id || t.c.size() != id))
            return why = Where(l) + ": the row is: gone <row> <the cells that name a line of the file> (gone el key element field)", false;
        if (!seen.First(l, out ? 0 : id, w))
            return why = Where(l) + ": " + w, false;
        const auto same = [&](const Cells& f) {
            const size_t n = id ? id : std::max(f.size(), t.c.size());
            if (f[0] != t.c[0] || f.size() < n || t.c.size() < n)
                return false;
            for (size_t k = 0; k < n; ++k)
                if (f[k] != t.c[k])
                    return false;
            return true;
        };
        if (std::any_of(gone.begin(), gone.end(), same))
            return why = Where(l) + ": that line is gone above in this draft (one or the other)", false;
        auto at = std::find_if(file.begin(), file.end(), [&](const Line& f) { return same(f.c); });
        if (out)
        {
            if (at == file.end() || at->draft)
                return why = Where(l) + ": " + (at == file.end() ? "the file has no such line" : "a line of this draft above (one or the other)"), false;
            gone.push_back(t.c);
            file.erase(at);
            continue;
        }
        if (at != file.end())
        {
            *at = l;
            continue;
        }
        size_t after = file.size(); // (after its look's last line: a look's own row, or a row of it)
        for (size_t k = 0; k < file.size(); ++k)
            if (l.c.size() > 1 && file[k].c.size() > 1 && file[k].c[1] == l.c[1])
                after = k + 1;
        file.insert(file.begin() + static_cast<std::ptrdiff_t>(after), l);
    }
    lines = std::move(file);
    return true;
}
template <class Look, size_t N>
bool Read(const std::string& text, const std::string& key, const Row<Look> (&rows)[N], Look& out, std::string& why, Drafts drafts)
{
    std::vector<Look> looks;
    Seen seen;
    std::vector<Line> lines = Lines(text);
    std::string draft;
    if (!Over(lines, rows, drafts, draft, why))
        return false;
    for (const Line& l : lines)
        if (std::string w; !ReadLine(l, rows, seen, looks, w))
            return why = Where(l) + ": " + w, false;
    if (looks.empty())
        return why = "no look in the file", false;
    const Look* k = key.empty() ? &looks.front() : Find(looks, key);
    if (!k)
        return why = "no look " + key + " in the file", false;
    out = *k;
    return true;
}
} // namespace h2::lookfile
