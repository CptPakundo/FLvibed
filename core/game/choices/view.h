// FLvibed - the view: which file for this name, for every route that asks (the host's hooks over the game's file opens,
// core\host\early.cpp; FLvibed's own readers, choices.h). A choice of HD Edition's installer (table.h) is a file handed out under
// another file's name, a line of dacom.ini [Libraries] read as another, or bytes set in memory: nothing of the game's or of a mod's is
// written, and an empty view is the game as installed.
// The game and its plugins are given the other file to read only. ReShade's preset and dgVoodoo.conf are given to their libraries
// for writing too (a change made in their own windows lands in the other file, not in the mod's).
//
// The bench can lay rows of its own over the choices' view: EXE\FLvibed\view.tsv (columns split by tabs, '#' a comment; paths under
// the game folder; a folder's name stands for all that is in it):
//   file   <DATA\...\a.ini>   <DATA\...\b.ini>    who reads a.ini is given b.ini
//   off    <x.dll>                                that line of [Libraries] is left out
//   as     <x.dll>            <y.dll arguments>   that line is read as this one
//   after  <x.dll>            <y.dll arguments>   this line is read after that one
//   bytes  <x.dll>  <hex offset in its file>  <old hex>  <new hex>   in the loaded module, at the start's end (nothing is written
//                                                 to the file); a module that does not hold the old bytes there is left alone
//   load   <EXE\x.dll>        <d3d8.dll>          who needs a library of that name (RP8.dll its d3d8.dll, the renderer its d3d9.dll) is given
//                                                 x.dll: a copy under that name in EXE\FLvibed\renderer is loaded first; "-" = Windows' own
// Fails closed: a row that does not parse, leaves the game folder or names a file that is not there changes nothing (Refused).
// Pure; unit test: tests\unit\choices_view_test.cpp.
#pragma once
#include "common.h"

#include <set>

namespace choices
{
struct LineRule
{
    enum Kind : char { Off, As, After } kind;
    std::string library; // lower case, the file name alone
    std::string line;    // As, After
};
struct ByteRule
{
    std::string module; // lower case
    u32 at = 0;         // the offset in its file
    std::vector<u8> was, now; // as long as each other
    std::string group;        // the choice it belongs to ("" = the raw table's): a choice's bytes go in together or not at all
};
struct LoadRule
{
    std::string source; // under the root; "" = Windows' own
    std::string name;   // lower case, the file name alone
};
struct View
{
    std::vector<LoadRule> loads;
    std::string root;                         // the game folder, '\' at its end
    std::map<std::string, std::string> files; // under the root, lower case -> under the root, as written
    std::vector<LineRule> lines;
    std::vector<ByteRule> bytes;
    std::vector<std::string> refused; // the rows not taken, for the log
    std::set<std::string> ours;       // what FLvibed does itself for a choice's value here (table.h `own`), each by the name its doer knows (`does`)
    bool Any() const { return !files.empty() || !lines.empty() || !bytes.empty() || !loads.empty(); }
    void Add(const View& o) // where both name one thing, `o` has it (of the loads the first one counts, of the rest the last)
    {
        for (const auto& [name, other] : o.files)
            files[name] = other;
        loads.insert(loads.begin(), o.loads.begin(), o.loads.end());
        lines.insert(lines.end(), o.lines.begin(), o.lines.end());
        bytes.insert(bytes.end(), o.bytes.begin(), o.bytes.end());
        refused.insert(refused.end(), o.refused.begin(), o.refused.end());
    }
};

// "01 0A" or "010A"; empty for anything else.
inline std::vector<u8> HexBytes(const std::string& text)
{
    std::vector<u8> out;
    int high = -1;
    for (const char c : text)
    {
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0)
        {
            if (c != ' ' || high >= 0)
                return {};
        }
        else if (high < 0)
            high = v;
        else
            out.push_back(static_cast<u8>(high * 16 + v)), high = -1;
    }
    return high < 0 ? out : std::vector<u8>();
}

inline std::string Lower(std::string s)
{
    for (char& c : s)
        c = c == '/' ? '\\' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    return s;
}

// A path that stays under the game folder, in the one form the table is kept in; "" for any other.
inline std::string Inside(std::string p)
{
    for (char& c : p)
    {
        if (static_cast<unsigned char>(c) < 0x20 || strchr(":*?\"<>|", c))
            return "";
        if (c == '/')
            c = '\\';
    }
    if (p.empty() || p.front() == '\\' || p.back() == '\\')
        return "";
    for (size_t at = 0; at <= p.size();)
    {
        const size_t end = std::min(p.find('\\', at), p.size());
        const std::string part = p.substr(at, end - at);
        if (part.empty() || part.find_first_not_of(". ") == std::string::npos)
            return "";
        at = end + 1;
    }
    return p;
}

// The file a line of [Libraries] names, never its folder (a player's log shows it): its first word ("Zone.dll upper"), or what stands
// before a comment or '=' when a folder has blanks; "@include x.ini" for a list that goes on elsewhere; "" for a comment or a blank line.
inline std::string LibraryFile(const std::string& line)
{
    std::string text = line.substr(0, line.find(';')), head;
    const auto start = [&] {
        const size_t a = text.find_first_not_of(" \t\r\n\"");
        text.erase(0, a == std::string::npos ? text.size() : a);
        return text.substr(0, text.find_first_of(" \t\r\n\"="));
    };
    std::string word = start();
    if (Lower(word) == "@include")
        head = "@include ", text.erase(0, word.size()), word = start();
    if (word.size() < 4 || Lower(word.substr(word.size() - 4)) != ".dll")
        word = text.substr(0, text.find_first_of("\"="));
    word.erase(0, word.find_last_of("\\/:") + 1); // (none: npos + 1 = 0)
    word.erase(std::min(word.find_first_of(" \t\r\n"), word.size()));
    return word.empty() ? "" : head + word;
}
// The library a line loads, lower case.
inline std::string LibraryOf(const std::string& line)
{
    const std::string file = Lower(LibraryFile(line));
    return file.rfind('@', 0) == 0 ? "" : file;
}

// A line DACOM's loop takes as it stands (its buffer: 0x104 bytes; a comment would be skipped, a bracket is no library).
inline bool LineFits(const std::string& line)
{
    return !LibraryOf(line).empty() && line.size() < 0x100 && line.find_first_of("[]@") == std::string::npos;
}

inline View Parse(const std::string& text, const std::string& root)
{
    View v;
    v.root = root;
    for (size_t at = 0; at < text.size();)
    {
        const size_t nl = std::min(text.find('\n', at), text.size());
        std::string row = text.substr(at, nl - at);
        at = nl + 1;
        while (!row.empty() && (row.back() == '\r' || row.back() == ' ' || row.back() == '\t'))
            row.pop_back();
        if (row.empty() || row[0] == '#')
            continue;
        std::vector<std::string> c;
        for (size_t p = 0; p <= row.size();)
        {
            const size_t t = std::min(row.find('\t', p), row.size());
            c.push_back(row.substr(p, t - p));
            p = t + 1;
        }
        bool ok = false;
        if (c[0] == "file" && c.size() == 3)
        {
            const std::string name = Lower(Inside(c[1])), other = Inside(c[2]);
            if ((ok = !name.empty() && !other.empty() && !v.files.count(name)) == true)
                v.files[name] = other;
        }
        else if ((c[0] == "off" && c.size() == 2) || ((c[0] == "as" || c[0] == "after") && c.size() == 3 && LineFits(c[2])))
        {
            const std::string lib = LibraryOf(c[1]);
            // (FLvibed's own line is never a choice's: it would switch the choices themselves)
            if ((ok = !lib.empty() && lib != "flvibed.dll") == true)
                v.lines.push_back({c[0] == "off" ? LineRule::Off : c[0] == "as" ? LineRule::As : LineRule::After, lib, c.size() == 3 ? c[2] : ""});
        }
        else if (c[0] == "bytes" && c.size() == 5)
        {
            const std::vector<u8> offset = HexBytes(c[2].size() % 2 ? "0" + c[2] : c[2]);
            ByteRule r{LibraryOf(c[1]), 0, HexBytes(c[3]), HexBytes(c[4]), LibraryOf(c[1])};
            for (const u8 b : offset)
                r.at = r.at << 8 | b;
            if ((ok = !r.module.empty() && !offset.empty() && offset.size() <= 4 && !r.was.empty() && r.was.size() == r.now.size()) == true)
                v.bytes.push_back(r);
        }
        else if (c[0] == "load" && c.size() == 3)
        {
            const LoadRule r{c[1] == "-" ? "" : Inside(c[1]), LibraryOf(c[2])};
            bool twice = false;
            for (const LoadRule& l : v.loads)
                twice = twice || l.name == r.name;
            if ((ok = !twice && (c[1] == "-" || !r.source.empty()) && !r.name.empty() && Lower(c[2]) == r.name) == true)
                v.loads.push_back(r);
        }
        if (!ok)
            v.refused.push_back(row);
    }
    return v;
}

// The file handed out for `full` (a whole path), whole; "" = the file itself.
inline std::string Other(const View& v, const std::string& full)
{
    if (v.files.empty() || full.size() <= v.root.size() || _strnicmp(full.c_str(), v.root.c_str(), v.root.size()) != 0)
        return "";
    const std::string name = Lower(full.substr(v.root.size()));
    for (size_t end = name.size(); end != std::string::npos && end; end = name.rfind('\\', end - 1)) // (itself, then each folder it is in)
    {
        const auto it = v.files.find(name.substr(0, end));
        if (it != v.files.end())
            return v.root + it->second + full.substr(v.root.size() + end);
    }
    return "";
}

// Where the copy of a library lies that is loaded under another name, under the game folder.
inline std::string LentPath(const std::string& source, const std::string& name)
{
    const size_t slash = source.find_last_of('\\') + 1;
    return "EXE\\FLvibed\\renderer\\" + source.substr(slash, source.find_last_of('.') - slash) + "\\" + name;
}

// What the loop is answered for `line`; `after`: the lines to answer next.
inline std::string LineFor(const View& v, const std::string& line, std::vector<std::string>& after)
{
    std::string out = line;
    const std::string lib = LibraryOf(line);
    if (!lib.empty())
        for (const LineRule& r : v.lines)
            if (r.library == lib)
            {
                if (r.kind == LineRule::After)
                    after.push_back(r.line);
                else
                    out = r.kind == LineRule::Off ? ";" + lib : r.line;
            }
    return out;
}
} // namespace choices
