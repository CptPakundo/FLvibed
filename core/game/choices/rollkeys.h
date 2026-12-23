// FLvibed - keyboard roll on an install without it (OW 2584), the way HD Edition and the mods do it: the two commands listed in the
// Controls page (keylist.ini) and put into the flight group (keymap.ini, IDR_COCKPIT). The game has the commands, with their names and
// no key, only in a group it never turns on (IDR_CHASECAM). The two files are handed out as copies (chosen.cpp): the install's stay.
// Where either file has roll already, or lacks what this hangs on, nothing is done. Works on the bytes, binary (1.1) or text (mods):
// all but the lines put in is as it was. Pure; unit test: tests\unit\rollkeys_test.cpp.
#pragma once
#include "common.h"

#include <string>
#include <utility>
#include <vector>

namespace rollkeys
{
inline constexpr const char* const kCommands[] = {"USER_Z_ROTATE", "USER_Z_UNROTATE"};
inline constexpr const char* const kList = "DATA\\INTERFACE\\keylist.ini";
inline constexpr const char* const kMap = "DATA\\INTERFACE\\keymap.ini";

inline bool Same(const std::string& a, const char* b) { return _stricmp(a.c_str(), b) == 0; }

// One [section]: its entries (the first value of each, as text), and where its bytes stand.
struct Entry
{
    std::string key, value;
    size_t at = 0; // binary: its offset
};
struct Section
{
    std::string type;
    std::vector<Entry> entries;
    size_t at = 0, end = 0; // binary: its bytes; text: from its line to behind its last line that is not empty
    const Entry* Find(const char* key) const
    {
        for (const Entry& e : entries)
            if (Same(e.key, key))
                return &e;
        return nullptr;
    }
    bool Is(const char* type_, const char* key, const char* value) const
    {
        const Entry* const e = Same(type, type_) ? Find(key) : nullptr;
        return e && Same(e->value, value);
    }
};

inline bool Binary(const std::string& b) { return b.compare(0, 4, "BINI") == 0; }
inline u32 Num(const std::string& b, size_t at, int size)
{
    u32 v = 0;
    for (int i = 0; i < size; ++i)
        v |= static_cast<u32>(static_cast<u8>(b[at + i])) << (8 * i);
    return v;
}
inline std::string Bytes(u32 v, int size)
{
    std::string s;
    for (int i = 0; i < size; ++i)
        s += static_cast<char>((v >> (8 * i)) & 0xFF);
    return s;
}

// The file in sections; false: broken. (The binary form: core\game\ini.cpp ReadBini.)
inline bool ReadSections(const std::string& b, std::vector<Section>& out)
{
    out.clear();
    if (Binary(b))
    {
        const size_t table = b.size() < 12 ? 0 : Num(b, 8, 4);
        if (table < 12 || table >= b.size() || b.back() != 0)
            return false;
        bool ok = true;
        const auto text = [&](size_t off) {
            ok = ok && off < b.size() - table;
            return ok ? std::string(b.c_str() + table + off) : std::string();
        };
        for (size_t p = 12; p < table;)
        {
            if (p + 4 > table)
                return false;
            Section s;
            s.at = p, s.type = text(Num(b, p, 2));
            const u32 count = Num(b, p + 2, 2);
            p += 4;
            for (u32 i = 0; i < count; ++i)
            {
                if (p + 3 > table)
                    return false;
                const u32 values = Num(b, p + 2, 1);
                if (p + 3 + values * 5 > table)
                    return false;
                Entry e;
                e.at = p, e.key = text(Num(b, p, 2));
                if (values && b[p + 3] == 3)
                    e.value = text(Num(b, p + 4, 4));
                p += 3 + values * 5;
                s.entries.push_back(e);
            }
            s.end = p;
            out.push_back(s);
        }
        return ok;
    }
    const auto trim = [](const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") + 1 - a);
    };
    for (size_t p = 0; p < b.size();)
    {
        const size_t nl = b.find('\n', p), next = nl == std::string::npos ? b.size() : nl + 1;
        const std::string line = b.substr(p, next - p), said = trim(line.substr(0, line.find(';')));
        if (!said.empty() && said[0] == '[')
        {
            Section s;
            s.type = trim(said.substr(1, said.find(']') - 1)), s.at = p;
            out.push_back(s);
        }
        else if (const size_t eq = said.find('='); !out.empty() && eq != std::string::npos)
            out.back().entries.push_back({trim(said.substr(0, eq)), trim(said.substr(eq + 1)), p});
        if (!out.empty() && !said.empty())
            out.back().end = next;
        p = next;
    }
    return true;
}

// The offset of `s` in a binary file's string table; put behind it when it is not there.
inline u32 TextAt(std::string& b, const std::string& s)
{
    const size_t table = Num(b, 8, 4);
    for (size_t p = table; p < b.size(); p += strlen(b.c_str() + p) + 1)
        if (s == b.c_str() + p)
            return static_cast<u32>(p - table);
    b += s, b += '\0';
    return static_cast<u32>(b.size() - s.size() - 1 - table);
}
inline void Insert(std::string& b, size_t at, const std::string& what)
{
    if (Binary(b))
        b.replace(8, 4, Bytes(Num(b, 8, 4) + static_cast<u32>(what.size()), 4));
    else if (at && b[at - 1] != '\n') // (the file's last line has no end)
    {
        b.insert(at, "\r\n" + what);
        return;
    }
    b.insert(at, what);
}

// Both files with roll. False: neither is changed (it has roll, or it is not a file this knows).
inline bool Add(std::string& list, std::string& map)
{
    std::vector<Section> l, m;
    if (!ReadSections(list, l) || !ReadSections(map, m))
        return false;
    // the Controls page: behind HD Edition's neighbour, else at the end of the first group
    const Section* row = nullptr;
    int groups = 0;
    for (const Section& s : l)
    {
        for (const char* const c : kCommands)
            if (s.Is("key", "id", c))
                return false;
        groups += Same(s.type, "Group");
        if (groups == 1 && Same(s.type, "key") && s.Find("id") && !(row && row->Is("key", "id", "USER_REMAPPABLE_DOWN")))
            row = &s;
    }
    const Section* flight = nullptr;
    int commands = 0;
    for (const Section& s : m)
    {
        for (const char* const c : kCommands)
            commands += s.Is("KeyCmd", "nickname", c);
        if (s.Is("KeyMap", "nickname", "IDR_COCKPIT"))
        {
            if (flight)
                return false;
            flight = &s;
        }
    }
    if (!row || !flight || commands != 2 || !flight->Find("key") || flight->entries.size() > 0xFFF0)
        return false;
    for (const Entry& e : flight->entries)
        for (const char* const c : kCommands)
            if (Same(e.value, c))
                return false;

    std::string rows, keys;
    if (Binary(list))
        for (const char* const c : kCommands)
            rows += list.substr(row->at, 2) + Bytes(1, 2) + list.substr(row->Find("id")->at, 2) + Bytes(1, 1) + Bytes(3, 1) + Bytes(TextAt(list, c), 4);
    else
        for (const char* const c : kCommands)
            rows += std::string("\r\n[key]\r\nid = ") + c + "\r\n";
    Insert(list, row->end, rows);
    if (Binary(map))
    {
        for (const char* const c : kCommands)
            keys += map.substr(flight->Find("key")->at, 2) + Bytes(1, 1) + Bytes(3, 1) + Bytes(TextAt(map, c), 4);
        map.replace(flight->at + 2, 2, Bytes(static_cast<u32>(flight->entries.size()) + 2, 2));
    }
    else
        for (const char* const c : kCommands)
            keys += std::string("key = ") + c + "\r\n";
    Insert(map, flight->end, keys);
    return true;
}
} // namespace rollkeys
