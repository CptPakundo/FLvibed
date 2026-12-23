// `flbench texts --install <game folder> [--out <file>] [--top <n>]`: the longest real texts of the install per kind, by
// their width in the draw kit's own font (the install's, gamefont::LoadFrom through kitlist), for the layout sweep
// (modules\hud\src\hud2_sweep.h) to lay its longest cases out with. The kinds and where the game keeps each name:
//   system, base       DATA\UNIVERSE\universe.ini [system] / [base] strid_name
//   ship               EXE\freelancer.ini [Data] ships files, [ship] ids_name
//   good               [Data] goods files' [good] equipment = <nickname> -> that equipment's ids_name ([Data] equipment files)
//   faction, faction_short  [Data] groups (InitialWorld.ini) [group] ids_name / ids_short_name
//   resources          every string of EXE\resources.dll, line by line (the UI's own words; lines of 8 words or more
//                      as resources_prose)
// A name's ids is read as the game reads it: resource DLL index ids >> 16 (0 resources.dll, then freelancer.ini
// [Resources] DLL = in order), string ids & 0xFFFF (core\text.cpp Dlls). The width is in ems of the kit's small font
// (TextWidth / em), so it holds at every size the font scales to. The output is game text: it carries the private marker
// on its first line and goes to build\bench\texts.tsv (git-ignored, never committed).
// Exit: 0 written; 1 an error (arguments, a file not read or not written, no name of a kind found); 2 the install refused.
#include "kitlist.h"
#include "resdlls.h"

#include "game/ini.h"
#include "str.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{

struct Text
{
    std::string kind;
    u32 ids = 0;
    std::wstring text;
    float em = 0; // its width in ems
};

// resources.dll's lines of fewer words are labels (the kind "resources"), the rest prose ("resources_prose": a box that
// wraps); this bench's choice, not a game rule.
constexpr long kLabelWords = 8;

u32 IdsOf(const ini::Section& s, const char* key)
{
    const std::string* v = s.Get(key);
    return v ? static_cast<u32>(strtoul(v->c_str(), nullptr, 10)) : 0;
}

std::string Field(const std::wstring& w) // a TSV field: tabs and line ends as spaces
{
    std::string s = str::Narrow(w);
    for (char& c : s)
        if (c == '\t' || c == '\r' || c == '\n')
            c = ' ';
    return s;
}
} // namespace

int TextsMain(int argc, char** argv, const std::string& exeDir, const std::string& marker)
{
    std::string install, out = exeDir + "texts.tsv";
    int top = 25;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--install" && i + 1 < argc)
            install = argv[++i];
        else if (a == "--out" && i + 1 < argc)
            out = argv[++i];
        else if (a == "--top" && i + 1 < argc)
            top = std::max(1, atoi(argv[++i]));
        else
            return fprintf(stderr, "usage: flbench texts --install <game folder> [--out <file>] [--top <n>]\n"), 1;
    }
    if (install.empty())
        return fprintf(stderr, "usage: flbench texts --install <game folder> [--out <file>] [--top <n>]\n"), 1;
    while (!install.empty() && (install.back() == '\\' || install.back() == '/'))
        install.pop_back();
    const std::string exe = install + "\\EXE\\", data = install + "\\DATA\\";

    // the resource DLLs in the game's order
    const std::vector<ini::Section> fl = ini::Read(exe + "freelancer.ini");
    benchres::Dlls dlls;
    std::vector<std::string> ships, goods, equipment, groups;
    for (const ini::Section& s : fl)
        if (s.type == "data")
        {
            for (const auto& kv : s.kv)
            {
                const std::string v = str::Trim(kv.second.substr(0, kv.second.find(';')));
                if (kv.first == "ships")
                    ships.push_back(v);
                else if (kv.first == "goods")
                    goods.push_back(v);
                else if (kv.first == "equipment")
                    equipment.push_back(v);
                else if (kv.first == "groups")
                    groups.push_back(v);
            }
        }
    if (!dlls.Open(exe, fl))
        return fprintf(stderr, "flbench texts: cannot open %sresources.dll\n", exe.c_str()), 1;

    std::vector<Text> texts;
    auto add = [&](const char* kind, u32 ids)
    {
        std::wstring w = dlls.Ids(ids);
        if (!w.empty())
            texts.push_back({kind, ids, std::move(w), 0});
    };
    for (const ini::Section& s : ini::Read(data + "UNIVERSE\\universe.ini"))
        if (s.type == "system" || s.type == "base")
            add(s.type == "system" ? "system" : "base", IdsOf(s, "strid_name"));
    for (const std::string& f : ships)
        for (const ini::Section& s : ini::Read(data + f))
            if (s.type == "ship")
                add("ship", IdsOf(s, "ids_name"));
    std::unordered_map<std::string, u32> equipName;
    for (const std::string& f : equipment)
        for (const ini::Section& s : ini::Read(data + f))
            if (const std::string* nick = s.Get("nickname"))
                if (const u32 ids = IdsOf(s, "ids_name"))
                    equipName[str::Lower(*nick)] = ids;
    for (const std::string& f : goods)
        for (const ini::Section& s : ini::Read(data + f))
            if (s.type == "good")
                if (const std::string* e = s.Get("equipment"))
                {
                    const auto it = equipName.find(str::Lower(str::Trim(*e)));
                    if (it != equipName.end())
                        add("good", it->second);
                }
    for (const std::string& f : groups)
        for (const ini::Section& s : ini::Read(data + f))
            if (s.type == "group")
                add("faction", IdsOf(s, "ids_name")), add("faction_short", IdsOf(s, "ids_short_name"));
    for (u32 id = 1; id < 0x10000; ++id) // resources.dll: index 0, line by line
    {
        const std::wstring w = dlls.Ids(id);
        size_t at = 0;
        while (at <= w.size() && !w.empty())
        {
            size_t end = w.find(L'\n', at);
            if (end == std::wstring::npos)
                end = w.size();
            std::wstring line = w.substr(at, end - at);
            while (!line.empty() && (line.back() == L'\r' || line.back() == L' '))
                line.pop_back();
            // a label or a button's word (up to kLabelWords words) apart from prose (a journal entry, a help page: wrapped)
            const bool label = std::count(line.begin(), line.end(), L' ') < kLabelWords;
            if (!line.empty())
                texts.push_back({label ? "resources" : "resources_prose", id, std::move(line), 0});
            at = end + 1;
        }
    }

    // the widths in the kit's font: measured twice, so the characters the first pass added to the atlas measure too
    std::string why;
    if (const int opened = kitlist::Open(kitlist::Source::Install, std::wstring(install.begin(), install.end()), why))
        return fprintf(stderr, "flbench texts: refused: %s\n", why.c_str()), opened;
    const int H = 2160, px = static_cast<int>(0.026f * H + 0.5f);
    for (int pass = 0; pass < 2; ++pass)
    {
        if (!hud2kit::Begin(kitlist::Device(), 3840, H, px))
            return fprintf(stderr, "flbench texts: the kit opened no pass\n"), 1;
        const float em = static_cast<float>(hud2kit::TextPx());
        for (Text& t : texts)
            t.em = hud2kit::TextWidth(t.text, em) / em;
        hud2kit::End();
        kitlist::Take();
    }

    // the longest per kind, each text once per kind
    std::map<std::string, std::vector<const Text*>> byKind;
    for (const Text& t : texts)
        byKind[t.kind].push_back(&t);
    for (const char* k : {"system", "base", "ship", "good", "faction", "faction_short", "resources"})
        if (byKind[k].empty())
            return fprintf(stderr, "flbench texts: no %s name found in %s\n", k, install.c_str()), 1;
    std::string o = "# " + marker + "\n# kind\trank\twidth_em\tids\ttext\n";
    for (auto& kv : byKind)
    {
        std::vector<const Text*>& v = kv.second;
        std::stable_sort(v.begin(), v.end(), [](const Text* a, const Text* b) { return a->em > b->em; });
        std::vector<std::wstring> seen;
        int rank = 0;
        for (const Text* t : v)
        {
            if (rank >= top)
                break;
            if (std::find(seen.begin(), seen.end(), t->text) != seen.end())
                continue;
            seen.push_back(t->text);
            char num[64];
            snprintf(num, sizeof num, "\t%d\t%.3f\t%u\t", ++rank, t->em, t->ids);
            o += kv.first + num + Field(t->text) + "\n";
        }
    }
    FILE* f = nullptr;
    if (fopen_s(&f, out.c_str(), "wb") != 0 || !f)
        return fprintf(stderr, "flbench texts: cannot write %s\n", out.c_str()), 1;
    const bool ok = fwrite(o.data(), 1, o.size(), f) == o.size();
    fclose(f);
    if (!ok)
        return fprintf(stderr, "flbench texts: cannot write %s\n", out.c_str()), 1;
    printf("flbench texts: %s (%zu texts read, %zu kinds, top %d each)\n", out.c_str(), texts.size(), byKind.size(), top);
    return 0;
}
