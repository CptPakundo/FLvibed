// FLvibed design bench - the live constants of HUD 2's core library (core\ui\tune.h FLV_TUNE_F): one slot per constant,
// made when the library loads (the constants' dynamic initialisation), listed and set through the library's table
// (core_api.h). Compiled into flbench_hud2.dll only, with FLV_BENCH_TUNE.
#include "ui/tune.h"

#include <cctype>
#include <deque>
#include <string>

namespace flvtune
{
struct Entry
{
    std::string name, file;
    int line = 0;
    float written = 0, value = 0;
};
std::deque<Entry>& Entries() // (a deque: a slot's address stays while more are added)
{
    static std::deque<Entry> e;
    return e;
}

// a file as the compiler spelled it, in one form: '/' between folders, no leading "./", lower case for the comparison
static std::string Plain(const char* file, bool lower)
{
    std::string s = file ? file : "";
    for (char& c : s)
        c = c == '\\' ? '/' : lower ? static_cast<char>(tolower(static_cast<unsigned char>(c))) : c;
    while (s.rfind("./", 0) == 0)
        s.erase(0, 2);
    return s;
}

const float& Slot(const char* name, float value, const char* file, int line)
{
    const std::string key = Plain(file, true);
    for (Entry& e : Entries())
        if (e.line == line && e.name == name && Plain(e.file.c_str(), true) == key)
            return e.value;
    Entries().push_back({name, Plain(file, false), line, value, value});
    return Entries().back().value;
}

int Count() { return static_cast<int>(Entries().size()); }
bool At(int i, const char** name, const char** file, int* line, float* written, float* value)
{
    if (i < 0 || i >= Count())
        return false;
    const Entry& e = Entries()[static_cast<size_t>(i)];
    *name = e.name.c_str(), *file = e.file.c_str(), *line = e.line, *written = e.written, *value = e.value;
    return true;
}
bool Set(int i, float v)
{
    if (i < 0 || i >= Count())
        return false;
    Entries()[static_cast<size_t>(i)].value = v;
    return true;
}
void Reset()
{
    for (Entry& e : Entries())
        e.value = e.written;
}
} // namespace flvtune
