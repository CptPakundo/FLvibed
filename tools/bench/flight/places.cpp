// The flight HUD's places as read (places.h): the live HUD editor's read-back.
#include "places.h"

#include "program.h"

#include <charconv>
#include <cstdio>
#include <cstring>
#include <string>

namespace flight
{
namespace
{
std::string Str(const std::string& s)
{
    std::string o = "\"";
    for (const unsigned char c : s)
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
        else if (c < 0x20)
        {
            char b[8];
            snprintf(b, sizeof b, "\\u%04x", c);
            o += b;
        }
        else
            o += static_cast<char>(c);
    return o + "\"";
}
// a number as the file would hold it: the shortest text that reads back the same float
std::string Num(float v)
{
    char b[32];
    const auto r = std::to_chars(b, b + sizeof b, v);
    return std::string(b, r.ptr);
}
const h2::Row* RowOf(const h2::Layout& l, const char* id)
{
    for (const h2::Row& r : l.rows)
        if (!strcmp(r.id, id))
            return &r;
    return nullptr;
}
std::string Place(const h2::Row& r)
{
    std::string o = "\"home\": " + Str(h2::HomeWord(static_cast<int>(r.home))) + ", \"parent\": " + Str(r.parent ? r.parent : "") +
                    ", \"x\": " + Num(r.mx) + ", \"y\": " + Num(r.my) + ", \"w\": " + Num(r.w) + ", \"rows\": [" + std::to_string(r.maxRows);
    for (const int s : r.steps)
        o += ", " + std::to_string(s);
    return o + "], \"stay\": " + (r.stay ? "true" : "false") + ", \"leaves\": " + (r.leaves ? "true" : "false");
}
std::string Order(const h2::Layout& l)
{
    std::string o;
    for (const h2::Row& r : l.rows)
        if (!r.described)
            o += (o.empty() ? "" : ", ") + Str(r.id);
    return "[" + o + "]";
}
} // namespace

bool PlacesJson(const Scene& s, std::string& json, std::string& why)
{
    // the approved look: the same file and key, no draft over it
    const std::string file = s.ask.layout.file.empty() ? Root() + "modules\\hud\\data\\looks\\layout.tsv" : s.ask.layout.file;
    std::string text, no;
    h2::Layout a;
    if (!ReadText(file, text))
        return why = file + ": cannot read it", false;
    if (!h2::ReadLook(text, s.layout.key, a, no))
        return why = file + " refused: " + no, false;
    const h2::Layout& l = s.layout;
    json = "{\"ok\": true, \"look\": " + Str(l.key) + ", \"note\": " + Str(l.note) + ", \"file\": " + Str(file) + ", \"keep\": " + Num(l.keep) +
           ", \"approvedKeep\": " + Num(a.keep) + ", \"homes\": [";
    for (int h = 0; *h2::HomeWord(h); ++h)
        json += std::string(h ? ", " : "") + Str(h2::HomeWord(h));
    // (what each home reads, and which first cells make a line the same line: the reader's own rules, h2_elements.h)
    json += "], \"reads\": {";
    for (int h = 0; *h2::HomeWord(h); ++h)
    {
        const h2::HomeReads r = h2::ReadsOf(static_cast<h2::Home>(h));
        json += std::string(h ? ", " : "") + Str(h2::HomeWord(h)) + ": {\"x\": " + (r.x ? "true" : "false") + ", \"y\": " + (r.y ? "true" : "false") +
                ", \"parent\": " + std::to_string(r.parent) + ", \"across\": " + std::to_string(r.across) + ", \"down\": " + std::to_string(r.down) +
                ", \"by\": " + std::to_string(r.by) + ", \"carries\": " + (h2::ParentRefused(1, 0, static_cast<h2::Home>(h)) ? "false" : "true") + "}";
    }
    // (the corners' one gap from the screen's edges, px at 1080: the layout's `set edge_gap`, the draft's and the approved -
    // the window's snap and its corner drag)
    json += "}, \"edgeGap\": " + Num(l.edgeGap) + ", \"approvedEdgeGap\": " + Num(a.edgeGap) + ", \"ids\": {";
    size_t id = 0;
    for (int i = 0; const char* row = h2::LayoutRowName(i, id); ++i)
        json += std::string(i ? ", " : "") + Str(row) + ": " + std::to_string(id);
    json += "}, \"fields\": {";
    bool first = true;
    for (const char* f : {"x", "y", "w", "rows", "keep", "edge_gap"})
        if (const auto* r = h2::LayoutRule(f))
            json += std::string(first ? "" : ", ") + Str(f) + ": {\"unit\": " + Str(r->unit) + ", \"lo\": " + Num(r->lo) + ", \"hi\": " + Num(r->hi) + "}", first = false;
    json += "}, \"order\": " + Order(l) + ", \"approvedOrder\": " + Order(a) + ", \"elements\": [";
    first = true;
    for (size_t i = 0; i < l.rows.size(); ++i)
    {
        const h2::Row& r = l.rows[i];
        if (r.described)
            continue;
        const h2::Row* was = RowOf(a, r.id);
        // (the elements it may stand on or beside where it stands in the order: the reader's own rule, h2_elements.h ParentRefused)
        // (and those that stand on or beside it, by their own home or the code's second place: in a home that carries none -
        // the places' reads, "carries" - the reader refuses them)
        std::string may, held;
        for (size_t j = 0; j < l.rows.size(); ++j)
        {
            const h2::Row& o = l.rows[j];
            if (j != i && !o.described && !h2::ParentRefused(i, j, o.home, r.home))
                may += (may.empty() ? "" : ", ") + Str(o.id);
            if (j != i && ((o.parent && !strcmp(o.parent, r.id) && h2::ReadsOf(o.home).parent == 2) ||
                           (o.second.parent && !strcmp(o.second.parent, r.id) && h2::ReadsOf(o.second.home).parent == 2)))
                held += (held.empty() ? "" : ", ") + Str(o.id);
        }
        json += std::string(first ? "" : ", ") + "{\"id\": " + Str(r.id) + ", " + Place(r) + ", \"may\": [" + may + "], \"held\": [" + held + "], \"a\": {" +
                    (was ? Place(*was) : "") + "}}",
            first = false;
    }
    json += "]}\n";
    return true;
}
} // namespace flight
