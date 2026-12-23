// Every number of a look file as the reader lists it (looknumbers.h).
#include "looknumbers.h"

#include "../../../modules/hud/src/h2/h2_itemlook.h"
#include "../../../modules/hud/src/h2/h2_shipcell.h"
#include "../live.h"
#include "program.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace flight
{
namespace
{
namespace lf = h2::lookfile;
// a part's reader, by its file's name: the look's key and note, or the refusal
struct Reader
{
    const char* name;
    bool (*read)(const std::string& text, std::string& key, std::string& note, std::string& why);
};
template <class Look> bool As(const std::string& text, std::string& key, std::string& note, std::string& why)
{
    Look l;
    if (!h2::ReadLook(text, key, l, why, h2::Drafts::Read))
        return false;
    return key = l.key, note = l.note, true;
}
constexpr Reader kReaders[] = {{"arch", As<h2::ArchFinLook>}, {"damage", As<h2::DamageLook>}, {"edges", As<h2::EdgesLook>}, {"items", As<h2::ItemLook>},
                               {"layout", As<h2::Layout>}, {"lb", As<h2::LbLook>}, {"middle", As<h2::MiddleLook>}, {"ships", As<h2::ShipLook>},
                               {"sphere", As<h2::SphereLook>}, {"travel", As<h2::TravelLook>}, {"windows", As<h2::WinLook>}};

// the refusal of `ask` as the text's last line
std::string Refusal(const Reader& r, const std::string& text, const lf::Cells& ask)
{
    std::string t = text + "\n", key, note, why;
    for (size_t i = 0; i < ask.size(); ++i)
        t += (i ? "\t" : "") + ask[i];
    r.read(t + "\n", key, note, why);
    return why;
}
// its answers (h2_lookfile.h kAsk), a line each, the mark left out
std::vector<lf::Cells> Answers(const std::string& why)
{
    std::vector<lf::Cells> out;
    for (lf::Line& l : lf::Lines(why))
        if (l.c[0] == lf::kAsk && l.c.size() > 1)
            l.c.erase(l.c.begin()), out.push_back(l.c);
    return out;
}
// the words of a refusal that names what it takes, "... a | b | c" (h2_lookfile.h Words::All)
std::vector<std::string> Choices(const std::string& why)
{
    std::vector<std::string> out;
    constexpr const char* kBy = " | ";
    size_t at = why.find(kBy);
    if (at == std::string::npos)
        return out;
    const size_t from = why.find_last_of(" (", at - 1);
    for (at = from == std::string::npos ? 0 : from + 1;;)
    {
        const size_t next = why.find(kBy, at);
        if (next == std::string::npos)
            return out.push_back(why.substr(at, why.find_first_of(" )\n", at) - at)), out;
        out.push_back(why.substr(at, next - at)), at = next + 3;
    }
}

struct Field
{
    lf::Cells said; // Said's cells: name, kind, unit, lo, hi, above, even, words, value, floor
    std::string says;
    const std::string& At(size_t i) const { return said[i]; }
};
struct Group
{
    lf::Cells cells;
    bool whole = false, fixed = false;
    std::vector<Field> fields;
};
// a field's name asked: its answers carry values (a value's rule carries none)
bool Named(const std::vector<lf::Cells>& a) { return !a.empty() && a[0].size() == 10 && !a[0][8].empty(); }

struct PartRow
{
    std::string name, form;
    size_t least, id;
    bool list; // a row of any number of cells (the layout's order)
};
// the fields of every row whose lines are <row> [<of>] <name> <value>, with the values of `text`
void NamedGroups(const Reader& r, const PartRow& row, const std::string& key, const std::string& text, std::vector<Group>& out)
{
    const auto add = [&](const lf::Cells& head, const std::string& prefix) {
        lf::Cells ask = {row.name, key};
        ask.insert(ask.end(), head.begin(), head.end());
        ask.push_back(prefix + lf::kAsk);
        while (ask.size() < row.least)
            ask.push_back(lf::kAsk);
        const std::vector<lf::Cells> a = Answers(Refusal(r, text, ask));
        if (!Named(a))
            return false;
        Group g;
        g.cells = {row.name};
        g.cells.insert(g.cells.end(), head.begin(), head.end());
        for (lf::Cells c : a)
            c[0] = prefix + c[0], g.fields.push_back({c, ""});
        return out.push_back(std::move(g)), true;
    };
    const auto choices = [&](const std::string& cell) {
        lf::Cells ask = {row.name, key, cell};
        while (ask.size() < row.least)
            ask.push_back(lf::kAsk);
        return Choices(Refusal(r, "look\t" + key, ask));
    };
    if (row.id == 3 && add({}, "")) // (and the fields of its kinds, loot.size: h2_travel.cpp)
        for (const std::string& kind : choices(std::string(lf::kAsk) + "." + lf::kAsk))
            add({}, kind + ".");
    if (row.id == 4)
        for (const std::string& of : choices(lf::kAsk))
            if (!add({of}, ""))
                return;
}
// the lines whose cells are all values, each cell asked alone in a text of that line only
void WholeGroups(const Reader& r, const PartRow& row, const std::string& key, const std::vector<lf::Line>& lines, std::vector<Group>& out)
{
    lf::Cells words; // (its form's words: a name for a cell its part reads by hand)
    for (size_t at = 0; at < row.form.size();)
    {
        const size_t sp = std::min(row.form.find(' ', at), row.form.size());
        std::string w = row.form.substr(at, sp - at);
        w.erase(std::remove_if(w.begin(), w.end(), [](char c) { return c == '<' || c == '>' || c == '[' || c == ']'; }), w.end());
        words.push_back(w), at = sp + 1;
    }
    for (const lf::Line& l : lines)
    {
        if (l.c[0] != row.name || l.c.size() < 3 || l.c[1] != key)
            continue;
        Group g;
        g.whole = true, g.fixed = row.id == 0;
        const size_t from = row.id ? row.id : 2;
        g.cells = {row.name};
        g.cells.insert(g.cells.end(), l.c.begin() + 2, l.c.begin() + static_cast<std::ptrdiff_t>(std::min(from, l.c.size())));
        for (size_t i = from; i < l.c.size(); ++i)
        {
            lf::Cells ask = l.c;
            ask[i] = lf::kAsk;
            const std::string why = Refusal(r, "look\t" + key, ask);
            const std::vector<lf::Cells> a = Answers(why);
            Field f;
            if (!a.empty() && a[0].size() == 10)
                f.said = a[0];
            else
            {
                f.said = {i < words.size() ? words[i] : row.name, "text", "", "0", "0", "0", "0", "", "", ""};
                constexpr const char* kHere = "line 2: "; // (the asked line; a word of another line is none of this cell's)
                if (why.compare(0, strlen(kHere), kHere) == 0)
                    f.says = why.substr(strlen(kHere)), std::replace(f.says.begin(), f.says.end(), lf::kAsk[0], '?');
            }
            f.said[8] = l.c[i];
            g.fields.push_back(std::move(f));
        }
        out.push_back(std::move(g));
    }
}
std::string List(const lf::Cells& c)
{
    std::string o;
    for (const std::string& s : c)
        o += (o.empty() ? "" : ", ") + benchlive::Esc(s);
    return "[" + o + "]";
}
} // namespace

bool NumbersJson(const Ask& a, const std::string& part, std::string& json, std::string& why)
{
    const auto r = std::find_if(std::begin(kReaders), std::end(kReaders), [&](const Reader& k) { return part == k.name; });
    if (r == std::end(kReaders))
    {
        why = "no look file " + part + " (";
        for (const Reader& k : kReaders)
            why += std::string(&k == kReaders ? "" : " | ") + k.name;
        return why += ")", false;
    }
    const std::string file = LookFile(part);
    std::string shipped, text, draft, key, note;
    if (!ReadText(file, shipped))
        return why = file + ": cannot read it", false;
    if (!LookText(a, file, true, text, draft, why))
        return false;
    if (!r->read(shipped, key, note, why) || !r->read(text, key, note, why))
        return why = file + " refused: " + why, false;
    // the part's rows, then their groups: the drafted values beside the approved ones
    std::vector<PartRow> rows;
    for (const lf::Cells& c : Answers(Refusal(*r, "look\t" + key, {lf::kAsk})))
        if (c.size() == 5)
        {
            const size_t least = std::stoul(c[2]), most = std::stoul(c[3]);
            rows.push_back({c[0], c[1], least, std::stoul(c[4]), most > least + 4});
        }
    if (rows.empty())
        return why = file + ": its reader lists no row", false;
    lf::Row<int> ids[16] = {};
    if (rows.size() > std::size(ids))
        return why = file + ": more rows than this list holds", false;
    for (lf::Row<int>& k : ids)
        k.name = "";
    for (size_t i = 0; i < rows.size(); ++i)
        ids[i].name = rows[i].name.c_str(), ids[i].id = rows[i].id;
    const std::vector<lf::Line> was = lf::Lines(shipped);
    std::vector<lf::Line> lines = lf::Lines(text);
    std::string name;
    if (!lf::Over(lines, ids, h2::Drafts::Read, name, why))
        return false;
    std::vector<Group> now, before;
    for (const PartRow& row : rows)
    {
        if (row.list)
            continue;
        const size_t had = now.size();
        NamedGroups(*r, row, key, text, now), NamedGroups(*r, row, key, shipped, before);
        if (now.size() == had)
            WholeGroups(*r, row, key, lines, now), WholeGroups(*r, row, key, was, before);
    }
    json = "{\"ok\": true, \"part\": " + benchlive::Esc(part) + ", \"look\": " + benchlive::Esc(key) + ", \"note\": " + benchlive::Esc(note) + ", \"file\": " + benchlive::Esc(file) + ", \"ids\": {";
    for (const PartRow& row : rows)
        json += std::string(&row == &rows[0] ? "" : ", ") + benchlive::Esc(row.name) + ": " + std::to_string(row.id);
    json += "}, \"groups\": [";
    for (const Group& g : now)
    {
        const auto b = std::find_if(before.begin(), before.end(), [&](const Group& o) {
            return o.cells == g.cells && o.whole == g.whole && o.fields.size() == g.fields.size() && (g.whole || o.fields[0].At(0) == g.fields[0].At(0));
        });
        json += std::string(&g == &now[0] ? "" : ", ") + "{\"cells\": " + List(g.cells) + ", \"whole\": " + (g.whole ? "true" : "false") +
                ", \"fixed\": " + (g.fixed ? "true" : "false") + ", \"fields\": [";
        for (size_t i = 0; i < g.fields.size(); ++i)
        {
            const Field& f = g.fields[i];
            const Field* o = g.fixed ? &f : b == before.end() ? nullptr : &b->fields[i]; // (a fixed line: the file's own, no draft's)
            json += std::string(i ? ", " : "") + "{\"name\": " + benchlive::Esc(f.At(0)) + ", \"kind\": " + benchlive::Esc(f.At(1)) + ", \"unit\": " + benchlive::Esc(f.At(2)) +
                    ", \"lo\": " + f.At(3) + ", \"hi\": " + f.At(4) + ", \"above\": " + (f.At(5) == "1" ? "true" : "false") + ", \"even\": " + (f.At(6) == "1" ? "true" : "false") +
                    ", \"words\": " + List(Choices(f.At(7))) + ", \"value\": " + benchlive::Esc(f.At(8)) + ", \"approved\": " + (o ? benchlive::Esc(o->At(8)) : "null");
            if (!f.At(9).empty())
                json += ", \"floor\": " + benchlive::Esc(f.At(9)) + ", \"approvedFloor\": " + (o ? benchlive::Esc(o->At(9)) : "null");
            if (!f.says.empty())
                json += ", \"says\": " + benchlive::Esc(f.says);
            json += "}";
        }
        json += "]}";
    }
    json += "]}\n";
    return true;
}
} // namespace flight
