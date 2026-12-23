// FLvibed design bench - the program's side of the reloadable core (core_api.h): hud2::StepStart ... DrawUnder as calls
// through the loaded library's table, the loader and the check that refuses a library built on other structs.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "core_api.h"
#include "hot.h"

#include <cstdio>
#include <cstdlib>

namespace benchcore
{
namespace
{
const Api* g_api = nullptr;
std::string g_path;
int g_gen = 0;

std::string ProgramDir()
{
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/"));
}

const Api* Open(const std::string& dll, std::string& why)
{
    HMODULE m = LoadLibraryExA(dll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m)
        return why = dll + ": does not load (error " + std::to_string(GetLastError()) + ")", nullptr;
    using Entry = const Api* (*)();
    const auto entry = reinterpret_cast<Entry>(reinterpret_cast<void*>(GetProcAddress(m, "flbench_core")));
    const Api* api = entry ? entry() : nullptr;
    // (never FreeLibrary: the kit may hold the library's clock function and strings; a refused one is left loaded too)
    if (!api)
        return why = dll + ": no flbench_core entry", nullptr;
    if (api->version != kApiVersion || api->size != static_cast<int>(sizeof(Api)))
        return why = dll + ": its table is version " + std::to_string(api->version) + " (" + std::to_string(api->size) + " bytes), the program's " +
                     std::to_string(kApiVersion) + " (" + std::to_string(sizeof(Api)) + "): build the bench again",
               nullptr;
    static const std::string mine = LayoutText();
    const std::string theirs = api->layout ? api->layout : "";
    if (mine != theirs)
    {
        if (const char* dump = getenv("FLBENCH_CORE_DUMP")) // (a folder: both texts, to compare them whole)
        {
            for (int i = 0; i < 2; ++i)
                if (FILE* f = fopen((std::string(dump) + (i ? "\\library_layout.txt" : "\\program_layout.txt")).c_str(), "wb"))
                    fwrite(i ? theirs.data() : mine.data(), 1, i ? theirs.size() : mine.size(), f), fclose(f);
        }
        // the first place they part: the struct's line and the member list up to there
        size_t at = 0;
        while (at < mine.size() && at < theirs.size() && mine[at] == theirs[at])
            ++at;
        const size_t line = mine.rfind('\n', at == 0 ? 0 : at - 1);
        const size_t from = line == std::string::npos ? 0 : line + 1;
        const std::string name = mine.substr(from, mine.find('=', from) - from);
        const size_t semi = mine.rfind(';', at == 0 ? 0 : at - 1);
        const std::string member = mine.substr(semi == std::string::npos || semi < from ? from : semi + 1, 60);
        return why = dll + ": the frame's structs differ from the program's (first in " + name + " at \"" + member +
                     "...\"): build the bench again",
               nullptr;
    }
    if (!api->stepStart || !api->step || !api->relayout || !api->kitTextPx || !api->draw || !api->drawUnder || !api->tuneCount || !api->tuneAt ||
        !api->tuneSet || !api->tuneReset || !api->archSettle || !api->archBuild ||
        !api->archWanted || !api->archFrame ||!api->h2Main || !api->h2Held || !api->liveJson || !api->liveText)
        return why = dll + ": its table has an empty entry", nullptr;
    return api;
}
} // namespace

bool Use(const std::string& dll, std::string& why)
{
    const Api* api = Open(dll, why);
    if (!api)
        return false;
    g_api = api, g_path = dll, ++g_gen;
    return true;
}

const Api& Current()
{
    if (!g_api)
    {
        std::string why;
        const char* env = getenv("FLBENCH_CORE"); // (a test names another library)
        // The bench's own library brought up to what was saved first (hot.h Refresh: a source saved since the library was
        // built is compiled again and linked in seconds, never drawn stale; FLBENCH_HOT=0 draws with it as it is). Fails
        // closed: one that does not build, or a saved file the program is built from too (the whole bench), ends here.
        const char* hot = getenv("FLBENCH_HOT");
        std::string dir = ProgramDir(), ldir = dir;
        for (char& c : ldir)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (!(env && *env) && !(hot && std::string(hot) == "0") && ldir.size() > 12 && ldir.substr(ldir.size() - 12) == "\\build\\bench")
        {
            std::string said;
            const int code = benchhot::Refresh(dir.substr(0, dir.size() - 12) + "\\", said);
            if (code == 1)
                fprintf(stderr, "flbench: HUD 2's library built again from what was saved: %s\n", said.c_str());
            else if (code >= 3)
            {
                fprintf(stderr, "flbench: HUD 2's library: %s\n(FLBENCH_HOT=0 draws with the library as it is)\n", said.c_str());
                fflush(stderr);
                ExitProcess(5);
            }
        }
        const std::string dll = env && *env ? std::string(env) : ProgramDir() + "\\flbench_hud2.dll";
        if (!g_api && !Use(dll, why))
        {
            fprintf(stderr, "flbench: HUD 2's core library: %s\n", why.c_str());
            fflush(stderr);
            ExitProcess(5);
        }
    }
    return *g_api;
}

std::string CurrentPath() { return g_api ? g_path : ""; }
int Generation() { return g_gen; }

std::vector<Tune> Tunes(const std::string& root)
{
    const Api& api = Current();
    std::string lroot = root;
    for (char& c : lroot)
        c = c == '\\' ? '/' : static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (!lroot.empty() && lroot.back() != '/')
        lroot += '/';
    std::vector<Tune> out;
    for (int i = 0, n = api.tuneCount(); i < n; ++i)
    {
        const char *name = nullptr, *file = nullptr;
        Tune t;
        if (!api.tuneAt(i, &name, &file, &t.line, &t.written, &t.value))
            continue;
        t.name = name, t.file = file, t.index = i;
        for (char& c : t.file)
            c = c == '\\' ? '/' : c;
        std::string lf = t.file;
        for (char& c : lf)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (lf.rfind(lroot, 0) == 0) // (a header the compiler named by its full path)
            t.file = t.file.substr(lroot.size());
        t.id = "tune." + t.name + "@" + t.file + ":" + std::to_string(t.line);
        out.push_back(t);
    }
    return out;
}

bool SetTune(const std::string& root, const std::string& id, float value, std::string& why)
{
    for (const Tune& t : Tunes(root))
        if (t.id == id)
            return Current().tuneSet(t.index, value);
    return why = id + ": no such constant in the HUD code (flbench tune-names lists them)", false;
}

void ResetTunes() { Current().tuneReset(); }
} // namespace benchcore

// ---- the eight entries the program calls, through the library in use
namespace hud2
{
Phase StepStart(const FrameHost& host, const FrameIn& in, FrameState& st, StartOut& out) { return benchcore::Current().stepStart(host, in, st, out); }
void Step(const FrameHost& host, const FrameIn& in, FrameState& st, StepOut& out) { benchcore::Current().step(host, in, st, out); }
void Relayout(const FrameHost& host, const PartsIn& parts, const SubsIn& subs, float W, float H, bool combat, FrameState& st)
{
    benchcore::Current().relayout(host, parts, subs, W, H, combat, st);
}
int KitTextPx(float H, float k) { return benchcore::Current().kitTextPx(H, k); }
void Draw(const FrameHost& host, const DrawIn& in, FrameState& st) { benchcore::Current().draw(host, in, st); }
void DrawUnder(const FrameState& st, const bool back[2]) { benchcore::Current().drawUnder(st, back); }
bool ArchWanted(const reticlemodel::Model& m, const DrawIn& in, FrameState& st, int sw, int sh, double now, reticleview::Out& out)
{
    return benchcore::Current().archWanted(m, in, st, sw, sh, now, out);
}
void ArchBuild(const reticlemodel::Model& m, const reticlelook::Look* look, const DrawIn& in, FrameState& st, int sw, int sh, double now,
               reticleview::Out& out)
{
    benchcore::Current().archFrame(m, look, in, st, sw, sh, now, out);
}
} // namespace hud2
// ---- the arch's two (reticle_view.h), through the library in use
namespace reticleview
{
void Settle(State& st, const reticlemodel::Model& m, const Settings& set, const Clock& clock) { benchcore::Current().archSettle(st, m, set, clock); }
void Build(const reticlemodel::Model& m, const reticlelook::Look* look, const Size& size, const Settings& set, const Clock& clock, float fade,
           State& st, Out& out)
{
    benchcore::Current().archBuild(m, look, size, set, clock, fade, st, out);
}
} // namespace reticleview
// ---- HUD 2's new renderer's bench side (h2_lib.cpp), through the library in use: `flbench core` and the Live place's model
namespace benchh2
{
int Main(int argc, char** argv) { return benchcore::Current().h2Main(argc, argv); }
int Held(const std::vector<std::string>& args, std::string& said) { return benchcore::Current().h2Held(args, said); }
} // namespace benchh2
namespace benchlive
{
bool ModelJson(const std::string& text, bool game, const std::string& install, const std::string& havePic, std::string& json, std::string& why)
{
    return benchcore::Current().liveJson(text, game, install, havePic, json, why);
}
bool ModelText(const std::string& text, bool game, std::string& out, std::string& why) { return benchcore::Current().liveText(text, game, out, why); }
} // namespace benchlive
