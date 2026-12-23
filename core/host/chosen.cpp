// FLvibed - the choices' one instance (chosen.h). Files of FLvibed's own, nothing of the install's is written:
//   EXE\FLvibed\choices.ini   the picks ([Choices]), the start being tried ([Start]), the derived copies ([Copies]), an older release's
//                             settings taken over ([Moved]), the player's own value of an option that follows another's now ([Kept])
//   EXE\FLvibed\view\...      a settings file of the install's with the picks' values in it
//   EXE\FLvibed\renderer\...  a library of the install's under the name Windows asks for (early.cpp Loads)
// One file of the save folder is made anew at START, by the game's own writer, a player's own kept first: Restart.fl (MakeStart).
#include "all.h"

#include "chosen.h"
#include "clock.h"
#include "early.h"
#include "game/choices/choices.h"
#include "game/choices/rollkeys.h"
#include "game/choices/rows.h"
#include "game/choices/table.h"
#include "game/choices/trial.h"
#include "iniwrite.h"
#include "modules_rules.h"
#include "router.h"
#include "settings_bus.h"
#include "settings_reset.h"
#include "wholefile.h"

extern "C" const SettingsBus* flv_settings_bus();

namespace chosen
{
using namespace choices;

// ------------------------------------------------------------------ the install
static const std::string& Root()
{
    static const std::string root = [] {
        char exe[MAX_PATH] = {};
        const DWORD n = GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::string dir(exe, n < MAX_PATH ? n : 0);
        dir.resize(dir.find_last_of('\\') == std::string::npos ? 0 : dir.find_last_of('\\')); // <game>\EXE
        const size_t up = dir.find_last_of('\\');
        return up == std::string::npos || _stricmp(dir.c_str() + up + 1, "EXE") != 0 ? std::string() : dir.substr(0, up + 1);
    }();
    return root;
}

using early::ReadWhole;
static bool There(const std::string& path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

static bool FindPlace(const std::string& name, Place& out)
{
    for (const NamedPlace& p : kPlaces)
        if (name == p.name)
            return out = {p.module, p.sig, p.off}, true;
    for (const hk::Sym* s : exe::kAll)
        if (name == s->name && s->kind == hk::Code)
            return out = {"Freelancer.exe", s->sig, s->off}, true;
    return false;
}

static uint64_t Hash(const std::string& bytes) // (FNV-1a)
{
    uint64_t h =14695981039346656037ull;
    for (const char c : bytes)
        h = (h ^ static_cast<u8>(c)) * 1099511628211ull;
    return h;
}

static std::string IniPath() { return Root() + "EXE\\FLvibed\\choices.ini"; }

// Files ReShade and dgVoodoo write themselves (their own menus): what the player changed there stands in the derived copy and is
// carried into the next one, as long as the install's file is the one that copy was made from.
static bool Kept(const std::string& path, std::string& bytes)
{
    const std::string low = Lower(path);
    if (low != "exe\\reshadepreset.ini" && low != "exe\\dgvoodoo.conf")
        return false;
    std::string from, was;
    const iniwrite::Edit ini(IniPath());
    size_t bar = 0;
    if (!ini.Get("Copies", path, was) || (bar = was.find('|')) == std::string::npos || !ReadWhole(Root() + was.substr(bar + 1), from))
        return false;
    return was.substr(0, bar) == std::to_string(Hash(from)) && ReadWhole(Root() + DerivedPath(path), bytes);
}

// The install as the table asks it, each file read once for one derivation.
static Install Reader()
{
    const auto files = std::make_shared<std::map<std::string, std::pair<bool, std::string>>>();
    Install in;
    in.exists = [](const std::string& p) { return There(Root() + p); };
    in.read = [files](const std::string& p, std::string& out) {
        const auto [it, fresh] = files->try_emplace(Lower(p));
        if (fresh)
            it->second.first = ReadWhole(Root() + p, it->second.second);
        if (it->second.first)
            out = it->second.second;
        return it->second.first;
    };
    in.place = FindPlace;
    in.kept = Kept;
    in.module = [](const std::string& name) {
        for (int m = 0; m < modules::kRows; ++m)
            if (name == modules::kRowNames[m])
                return router::ModuleOn(m);
        return false;
    };
    return in;
}

// ------------------------------------------------------------------ the picks
static std::vector<Head>* g_heads = nullptr;
static const std::vector<Choice>& Table()
{
    static const std::vector<Choice>* const table = [] {
        std::string bad;
        g_heads = new std::vector<Head>();
        auto* t = new std::vector<Choice>(ParseRows(RowsText(), &bad, g_heads));
        if (!bad.empty())
            early::Say("choices: a row of the table is wrong: " + bad);
        return t;
    }();
    return *table;
}

static std::vector<int> g_picks; // as the player set them (the settings bus holds these too)
static std::vector<int> g_live;  // what this start runs with: g_picks, a row of the next start's as it stood at the start
static std::atomic<const choices::View*> g_view{nullptr};
static bool g_early = false;
static Result g_now;       // the derivation in force (rows: what runs)
static bool g_known = false;
static std::string g_notice, g_tried, g_good;
static int g_tries = 0;
static bool g_unsure = false; // a new picture stands, and the player has not said that it is right
static double g_askedAt = 0;  // ... asked since (perf::Now; 0 not yet)
static std::string g_before;  // ... what ran before it
constexpr float kAnswerS = 15; // so long it waits for his word, then the last one comes back
static std::string g_size, g_sizeBack; // the player's resolution ("w,h") while a new display mode has not his word; to be given back at this start
static bool g_setUp = false;  // the display is to be set up again: after this frame
static void (*g_again)() = nullptr;

const choices::View& View()
{
    static const choices::View* const none = new choices::View();
    const choices::View* const v = g_view.load();
    return v ? *v : *none;
}

std::string FileFor(const char* name)
{
    const choices::View& v = View();
    if (v.files.empty() || !name || !*name)
        return "";
    char full[MAX_PATH] = {};
    const DWORD n = GetFullPathNameA(name, MAX_PATH, full, nullptr);
    if (!n || n >= MAX_PATH)
        return "";
    const std::string other = Other(v, full);
    const DWORD a = other.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesA(other.c_str());
    return a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY) ? "" : other;
}

// The libraries' lines and names are read once, in the early stage, and so are the renderer's own settings files, where it has any, and
// the file flplusplus.dll reads as it loads (one of the libraries before FLvibed.dll's last line).
static bool NeedsEarly(const Choice& c)
{
    return std::any_of(c.parts.begin(), c.parts.end(), [](const Part& p) {
        return p.kind == Part::Load || p.kind == Part::Take || (p.kind == Part::Plugin && !p.optional) || Lower(p.target) == "exe\\flplusplus.ini" ||
               (early::RendererFile(p.target.c_str()) && There(Root() + p.target));
    });
}

// A start that came too late for a choice runs it as installed: its pick waits, and says nothing of this start.
static bool InForce(size_t c) { return g_early || !NeedsEarly(Table()[c]); }

// (trial.h over this start's table)
static std::string TrialText(const std::vector<int>& picks) { return choices::TrialText(Table(), picks, g_good, InForce); }
static void TakeTrial(const std::string& text, std::vector<int>& picks) { choices::TakeTrial(Table(), text, InForce, picks); }
static std::vector<size_t> AskedOf(const std::string& before, const std::string& now) { return choices::AskedOf(Table(), before, now, InForce); }
static std::string InWords(const std::string& text) { return choices::InWords(Table(), text); }

// The picture that is not right goes back, and what the player was asked about alone; `was`, `back`: from and to what, in words. What ran
// whole before it stays the last good start, so the rest of the picks is tried anew.
static std::vector<size_t> TakeAnswer(std::string& was, std::string& back)
{
    const std::vector<size_t> asked = AskedOf(g_before, g_good);
    was = choices::InWords(Table(), asked, g_good), back = choices::InWords(Table(), asked, g_before);
    choices::TakeBack(Table(), asked, g_before, g_picks);
    g_unsure = false, g_askedAt = 0, g_good = g_before;
    return asked;
}

static void SavePicks(iniwrite::Edit& ini)
{
    for (size_t c = 0; c < Table().size(); ++c)
        if (g_picks[c] < 0)
            ini.Remove("Choices", Table()[c].id);
        else
            ini.Set("Choices", Table()[c].id, Table()[c].values[g_picks[c]].id);
    ini.Set("Start", "tried", g_tried);
    ini.Set("Start", "tries", std::to_string(g_tries));
    ini.Set("Start", "good", g_good);
    ini.Set("Start", "notice", g_notice);
    ini.Set("Start", "unsure", !g_unsure ? "0" : g_askedAt > 0 ? "2" : "1");
    ini.Set("Start", "before", g_unsure ? g_before : "");
    ini.Set("Start", "size", g_size);
}
static bool Save()
{
    iniwrite::Edit ini(IniPath());
    SavePicks(ini);
    std::string why;
    const bool ok = ini.Write(wholefile::kForDisk, why);
    if (!ok)
        early::Say("choices: NOT saved: " + why);
    return ok;
}

// ------------------------------------------------------------------ the view made, and its files
static bool Any(const std::vector<int>& picks)
{
    return std::any_of(picks.begin(), picks.end(), [](int p) { return p >= 0; });
}

// A choice of an install that lacks its `without` files: it may stand on a value of FLvibed's own with nothing picked.
static bool Elsewhere()
{
    return std::any_of(Table().begin(), Table().end(), [](const Choice& c) {
        return c.elsewhere >= 0 && std::none_of(c.without.begin(), c.without.end(), [](const std::string& f) { return There(Root() + f); });
    });
}

// Keyboard roll where the install has none (rollkeys.h): its two key files handed out with the two commands. No pick, no key set.
static void AddRoll(Result& r)
{
    const std::string list = rollkeys::kList, map = rollkeys::kMap;
    std::string l, m;
    if (Root().empty() || r.view.files.count(Lower(list)) || r.view.files.count(Lower(map)) || !ReadWhole(Root() + list, l) || !ReadWhole(Root() + map, m) ||
        !rollkeys::Add(l, m))
        return;
    r.texts[list] = l, r.texts[map] = m;
    for (const std::string& f : {list, map})
        r.sources[f] = f, r.view.files[Lower(f)] = DerivedPath(f);
}

static int g_makeMs = 0; // (for the log)
static void Make()
{
    const long long began = flclock::CostTicks();
    Result r;
    if (!Root().empty() && (Any(g_live) || Elsewhere()))
    {
        std::vector<int> picks = g_live;
        for (size_t c = 0; c < picks.size() && !g_early; ++c)
            if (NeedsEarly(Table()[c]))
                picks[c] = kInstalled;
        r = Derive(Table(), picks, Reader());
        g_known = true;
    }
    else
        g_known = false;
    AddRoll(r);
    iniwrite::Edit ini(IniPath());
    std::string why, have;
    for (const auto& [path, bytes] : r.texts)
    {
        const std::string full = Root() + DerivedPath(path), from = r.sources[path];
        if ((!ReadWhole(full, have) || have != bytes) && !wholefile::Write(wholefile::Wide(full), bytes, why, wholefile::kForDisk))
        {
            early::Say("choices: " + path + " as installed: its copy was not written: " + why);
            r.view.files.erase(Lower(path));
            continue;
        }
        std::string installed;
        Reader().read(from, installed);
        ini.Set("Copies", path, std::to_string(Hash(installed)) + "|" + from);
    }
    if (r.texts.count(rollkeys::kList) && r.view.files.count(Lower(rollkeys::kList)) + r.view.files.count(Lower(rollkeys::kMap)) == 1) // (both or none)
        r.view.files.erase(Lower(rollkeys::kList)), r.view.files.erase(Lower(rollkeys::kMap));
    if (!ini.Write(wholefile::kForDisk, why))
        early::Say("choices: which files the copies were made from: NOT saved: " + why);
    auto* v = new choices::View(std::move(r.view));
    v->root = Root();
    // (the bench's raw table, over it)
    std::string raw;
    if (!Root().empty() && ReadWhole(Root() + "EXE\\FLvibed\\view.tsv", raw))
        v->Add(Parse(raw, Root()));
    g_now = std::move(r);
    g_view = v; // (the one before is kept: a reader may stand in it)
    g_makeMs = static_cast<int>(flclock::CostUs(began, flclock::CostTicks()) / 1000);
}

// What an earlier pick left in EXE\FLvibed and none asks for now: by the names the table can give, nothing else is touched.
static void Sweep()
{
    const auto drop = [](const std::string& path) {
        if (!There(Root() + path) || !DeleteFileA((Root() + path).c_str()))
            return;
        for (std::string dir = path; (dir.resize(dir.find_last_of('\\')), dir.size() > strlen("EXE\\FLvibed"));)
            if (!RemoveDirectoryA((Root() + dir).c_str())) // (something stands in it)
                return;
    };
    const std::vector<LoadRule>& loads = View().loads; // (Make gave the view away: g_now.view is empty)
    for (const Choice& c : Table())
        for (const Part& p : c.parts)
        {
            if (p.kind == Part::Load)
            {
                std::vector<std::string> sources = p.patterns;
                for (const Part& o : c.parts)
                    sources.push_back(BaseOf(o)); // (lent from where the installer put it)
                for (const std::string& s : sources)
                    if (s.size() > 4 && std::none_of(loads.begin(), loads.end(), [&](const LoadRule& l) { return l.source == s && l.name == Lower(p.target); }))
                        drop(LentPath(s, Lower(p.target)));
            }
            else if (p.kind == Part::Key || p.kind == Part::Text || p.kind == Part::Add || p.kind == Part::Item || p.kind == Part::Raw)
                if (!g_now.texts.count(p.target))
                    drop(DerivedPath(p.target));
        }
    for (const char* const f : {rollkeys::kList, rollkeys::kMap}) // (a mod put roll into the install since)
        if (!g_now.texts.count(f))
            drop(DerivedPath(f));
}

// What an older release kept as a setting of its own (table.h `was`), taken over once and unseen (OW 1310). The files of a release that is
// reset at this start (settings_reset.h) are left alone. True: something was.
static const std::vector<Row>& Rows();
static bool TakeOver()
{
    if (!settings_reset::Current((Root() + "EXE\\").c_str()))
        return false;
    iniwrite::Edit ini(IniPath());
    bool any = false;
    std::string v;
    for (size_t c = 0; c < Table().size(); ++c)
    {
        const Choice& ch = Table()[c];
        char old[32] = {};
        if (ch.wasKey.empty() || g_picks[c] >= 0 || ini.Get("Moved", ch.id, v))
            continue;
        GetPrivateProfileStringA(ch.wasSection.c_str(), ch.wasKey.c_str(), "", old, sizeof(old), (Root() + ch.wasFile).c_str());
        for (const auto& [was, to] : ch.wasValues)
            if (was == old)
            {
                const int now = to >= 0 ? to : Rows()[c].installed; // ("-": what the install has, where FLvibed's own default is another)
                g_picks[c] = now == Rows()[c].usual ? kInstalled : now;
                ini.Set("Moved", ch.id, old);
                early::Say("choices: " + ch.id + (g_picks[c] < 0 ? " as installed" : " " + ch.values[g_picks[c]].id) + ", from the setting " + ch.wasKey + " = " + old);
                any = true;
                break;
            }
    }
    std::string why;
    if (any && !ini.Write(wholefile::kForDisk, why))
        early::Say("choices: an older release's settings taken over, NOT noted: " + why);
    return any;
}

void Begin(bool early)
{
    static bool done = false;
    if (done)
        return;
    done = true;
    g_early = early;
    g_picks.assign(Table().size(), kInstalled), g_live = g_picks;
    if (Root().empty())
        return;
    int unsure = 0;
    if (There(IniPath()))
    {
        const iniwrite::Edit ini(IniPath());
        std::string v;
        for (size_t c = 0; c < Table().size(); ++c)
            if (ini.Get("Choices", Table()[c].id, v))
                g_picks[c] = Table()[c].ValueOf(v);
        ini.Get("Start", "tried", g_tried);
        ini.Get("Start", "good", g_good);
        ini.Get("Start", "notice", g_notice);
        ini.Get("Start", "before", g_before);
        ini.Get("Start", "size", g_size);
        unsure = ini.Get("Start", "unsure", v) ? atoi(v.c_str()) : 0;
        g_tries = ini.Get("Start", "tries", v) ? atoi(v.c_str()) : 0;
    }
    for (std::string* const t : {&g_good, &g_before})
        if (t->empty())
            *t = kAsSetUp;
    if (TakeOver() && g_tried.empty()) // (it ran so before: nothing new to try or to ask about)
        g_good = TrialText(g_picks), Save();
    if (There(IniPath()))
    {
        std::string now = TrialText(g_picks);
        g_unsure = unsure > 0 && AskedOf(g_good, now).empty();
        if (g_unsure && unsure == 2) // (asked, and the game ended with no answer: a player who saw nothing)
        {
            std::string was, back;
            (void)TakeAnswer(was, back);
            g_notice = "The new picture was not kept (" + was + "). Back to " + back + ".";
            early::Say("choices: " + g_notice);
            now = TrialText(g_picks), g_tried.clear(), g_tries = 0, g_sizeBack.swap(g_size);
            Save();
        }
        // The way back. A start that was not seen to work leaves its mark; one that worked before is given a second try (the player
        // may have ended the game in its first seconds).
        const bool wentBack = !g_tried.empty() && g_tried == now && (now != g_good || g_tries >= 2);
        if (wentBack)
        {
            const std::string back = now == g_good ? kAsSetUp : g_good;
            g_notice = "The game did not start with " + InWords(now) + ". Back to " + InWords(back) + ".";
            early::Say("choices: " + g_notice);
            TakeTrial(back, g_picks);
            now = TrialText(g_picks);
            g_good = now;
            g_tries = 0, g_tried.clear(), g_sizeBack.swap(g_size);
        }
        if (now != kAsSetUp || now != g_good)
        {
            g_tries = g_tried == now ? g_tries + 1 : 1;
            g_tried = now;
            if (!Save()) // (no mark, no way back: not tried)
            {
                g_notice = InWords(now) + ": not used, because FLvibed cannot write its file in the game's EXE folder.";
                early::Say("choices: " + g_notice);
                TakeTrial(kAsSetUp, g_picks);
                g_tries = 0, g_tried.clear();
            }
        }
        else if (wentBack || !g_tried.empty())
            g_tried.clear(), g_tries = 0, Save();
    }
    g_live = g_picks;
    Make();
    if (There(Root() + "EXE\\FLvibed\\view") || There(Root() + "EXE\\FLvibed\\renderer"))
        Sweep();
}

static void Revert();
void OnSetUp(void (*again)()) { g_again = again; }
bool NewDisplay()
{
    const std::vector<size_t> asked = g_tried.empty() ? std::vector<size_t>() : AskedOf(g_good, g_tried);
    return std::any_of(asked.begin(), asked.end(), [](size_t c) { return Table()[c].undo; });
}
void KeepSize(int w, int h)
{
    if (g_size.empty() && w > 0 && h > 0)
        g_size = std::to_string(w) + "," + std::to_string(h), Save();
}
bool SizeBack(int& w, int& h) { return sscanf_s(g_sizeBack.c_str(), "%d,%d", &w, &h) == 2 && w > 0 && h > 0; }
void Frame()
{
    static int frames = 0;
    static double first = 0;
    if (g_setUp && g_again) // (after the game's own frame: nothing is being drawn)
        g_setUp = false, g_again();
    if (g_unsure && g_askedAt > 0 && perf::Now() - g_askedAt > kAnswerS) // (whoever asked may stand on a screen that shows nothing)
        Revert();
    if (frames < 0)
        return;
    if (!frames++)
        first = perf::Now();
    if (frames < 100 || perf::Now() - first < 5)
        return;
    frames = -1;
    if (g_tried.empty())
        return;
    early::Say("choices: the game runs with " + InWords(g_tried) + ": kept");
    if (!AskedOf(g_good, g_tried).empty()) // (it runs; whether its picture is right only the player sees)
        g_before = g_unsure ? g_before : g_good, g_unsure = true;
    g_good = g_tried, g_tried.clear(), g_tries = 0;
    Save();
}

void Ended()
{
    if (g_tried.empty() || g_tried != g_good)
        return;
    g_tried.clear(), g_tries = 0;
    Save();
}

std::string Line()
{
    std::string out;
    for (size_t c = 0; c < Table().size() && g_known; ++c)
        if (g_live[c] >= 0)
        {
            const Row& r = g_now.rows[c];
            out += (out.empty() ? "" : ", ") + Table()[c].id + " " + (r.running < 0 ? "?" : Table()[c].values[r.running].id) +
                   (r.refused ? " (the pick is not possible here)" : r.running == r.installed ? " (as installed)" : "");
        }
    return out.empty() ? out : out + " (read and made in " + std::to_string(g_makeMs) + " ms)";
}

// ------------------------------------------------------------------ what a page asks
// What stands in the install, whatever is picked: read when a page first asks.
static const std::vector<Row>& Rows()
{
    static Result page;
    static std::vector<int> made;
    if (made != g_picks || page.rows.empty())
    {
        page = Derive(Table(), g_picks, Reader()); // (with the picks: what the post effects offer hangs on the renderer picked)
        made = g_picks;
    }
    return page.rows;
}
static bool Valid(int c) { return c >= 0 && c < static_cast<int>(Table().size()) && g_picks.size() == Table().size(); } // (Begin ran)

static bool LiveFile(const char* name, char* out, int size)
{
    const std::string other = FileFor(name);
    return !other.empty() && out && strcpy_s(out, static_cast<size_t>(size), other.c_str()) == 0;
}
static int Count() { return static_cast<int>(Table().size()); }
static const char* Id(int c) { return Valid(c) ? Table()[c].id.c_str() : ""; }
static const char* Name(int c) { return Valid(c) ? Table()[c].name.c_str() : ""; }
static const char* Help(int c) { return Valid(c) ? Table()[c].help.c_str() : ""; }
static char WhenOf(int c) { return !Valid(c) || Table()[c].when == When::Start ? 's' : Table()[c].when == When::Now ? 'n' : 'r'; }
static int Values(int c) { return Valid(c) ? static_cast<int>(Table()[c].values.size()) : 0; }
static const char* ValueName(int c, int v) { return v >= 0 && v < Values(c) ? Table()[c].values[v].name.c_str() : ""; }
static bool Offered(int c, int v)
{
    return Valid(c) && (g_early || !NeedsEarly(Table()[c])) && (v < 0 ? Rows()[c].Offered() : v < Values(c) && Rows()[c].offered[v]);
}
static int Installed(int c) { return Valid(c) ? Rows()[c].usual : -1; }
static int Standard(int c) { return Valid(c) ? Table()[c].ValueOf(Table()[c].standard) : -1; }
static int Picked(int c) { return Valid(c) ? g_picks[c] : -1; }
static int Running(int c)
{
    if (!Valid(c))
        return -1;
    return g_known ? g_now.rows[c].running : Rows()[c].usual;
}
static bool Waiting(int c) { return Valid(c) && g_picks[c] != g_live[c] && !(g_picks[c] < 0 && g_live[c] == Installed(c)); }

// A new game starts from Restart.fl in the save folder. The main menu's login writes it anew from newplayer.fl at every start of the game
// (Server.dll create_restart_file 0x6D536D0; seen in worlds on 1.1 and HD Edition 0.8, 20 Dec 2026): a campaign picked after that needs it
// made once more, by the same writer. So what a player or a mod edits in it (docs\compatibility\flmm.md) is gone with the next start; a
// read-only one stays, and the game's own NEW GAME then does nothing (seen on 0.8): not touched here either. One that this run did not
// write all the same is kept beside it first (OW 2342) and given back with the install's campaign.
// The server loads the folder's "*.fl" (0x6D48E80): the kept name is no save to it, nor to a launcher that deletes those.
constexpr const char* kKept = ".before-flvibed";
static const std::string& RestartFile() // (the save folder stays for the whole start)
{
    static std::string file;
    const HMODULE common = file.empty() ? GetModuleHandleA("common.dll") : nullptr;
    const auto user = common ? reinterpret_cast<bool(__cdecl*)(char*)>(GetProcAddress(common, "?GetUserDataPath@@YA_NQAD@Z")) : nullptr;
    char at[MAX_PATH * 2] = {};
    if (user && user(at) && at[0])
        file = std::string(at) + "\\Accts\\SinglePlayer\\Restart.fl";
    return file;
}
static bool MakeRestart()
{
    typedef bool(__thiscall * Make)(void* players, const char* folder);
    const HMODULE server = GetModuleHandleA("server.dll");
    const auto make = server ? reinterpret_cast<Make>(GetProcAddress(server, "?create_restart_file@PlayerDB@@QAE_NPBD@Z")) : nullptr;
    void* const players = server ? reinterpret_cast<void*>(GetProcAddress(server, "?Players@@3VPlayerDB@@A")) : nullptr;
    const std::string& file = RestartFile();
    return make && players && make(players, file.substr(0, file.find_last_of('\\')).c_str());
}
static bool Holds(const std::string& path) // (there, and not empty)
{
    WIN32_FILE_ATTRIBUTE_DATA d{};
    return GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d) && (d.nFileSizeLow || d.nFileSizeHigh);
}
static bool ThisRun(const std::string& path) // (written since the game started)
{
    WIN32_FILE_ATTRIBUTE_DATA d{};
    FILETIME began{}, none{};
    return GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d) && GetProcessTimes(GetCurrentProcess(), &began, &none, &none, &none) &&
           CompareFileTime(&d.ftLastWriteTime, &began) > 0;
}
// A copy with its own time, whole or not at all; one kept before is never written over.
static bool KeepRestart()
{
    const std::string &file = RestartFile(), kept = file + kKept, draft = kept + ".tmp";
    const bool ok = CopyFileA(file.c_str(), draft.c_str(), FALSE) && MoveFileExA(draft.c_str(), kept.c_str(), MOVEFILE_WRITE_THROUGH);
    early::Say(ok ? "choices: the player's Restart.fl kept as Restart.fl" + std::string(kKept) : "choices: Restart.fl not kept (error " + std::to_string(GetLastError()) + ")");
    return ok;
}
static bool GiveRestartBack()
{
    const bool ok = MoveFileExA((RestartFile() + kKept).c_str(), RestartFile().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    early::Say(ok ? "choices: the player's Restart.fl is back" : "choices: the player's Restart.fl NOT given back (error " + std::to_string(GetLastError()) + ")");
    return ok;
}

// The choice that says what a new game starts from; -1 none.
static int CampaignRow()
{
    for (int c = 0; c < Count() && Valid(c); ++c)
        if (std::any_of(Table()[c].parts.begin(), Table()[c].parts.end(), [](const Part& p) { return Lower(p.target) == "exe\\newplayer.fl"; }))
            return c;
    return -1;
}
static bool g_moved = false; // another campaign was picked since Restart.fl was written, so it may be that one's

// An option of the game's follows another's value (`on`), as the game's own slider gives it (NN_Preferences::SetSliderOption 0x4B1450): the
// player's own is kept in choices.ini and given back when it follows no more.
static void Even(int id, int from, bool on)
{
    struct Option
    {
        void** vtable; // [0] the slider moved, [1] a new value stands; both thiscall(float)
        int unknown4, id;
        int unknownC;
        float shown, stands;
    };
    typedef Option*(__cdecl * FindFn)(int id);
    const auto find = exe::FindPerfOption.ok() ? reinterpret_cast<FindFn>(exe::FindPerfOption.get()) : nullptr;
    Option *const o = find ? find(id) : nullptr, *const f = find ? find(from) : nullptr;
    if (!o || !f)
        return;
    iniwrite::Edit ini(IniPath());
    const std::string key = std::to_string(id);
    std::string own, why;
    const bool kept = ini.Get("Kept", key, own);
    if (on ? o->stands == f->stands : !kept)
        return;
    if (on && !kept)
        ini.Set("Kept", key, own = std::to_string(o->stands));
    else if (!on)
        ini.Remove("Kept", key);
    const float to = on ? f->stands : std::clamp(static_cast<float>(atof(own.c_str())), 0.0f, 1.0f);
    if (!ini.Write(wholefile::kForDisk, why))
        return early::Say("choices: the option " + key + " left as it is, its own value could not be kept: " + why);
    typedef void(__thiscall * Moved)(Option*, float);
    o->shown = to;
    reinterpret_cast<Moved>(o->vtable[0])(o, to);
    o->stands = to;
    reinterpret_cast<Moved>(o->vtable[1])(o, to);
    early::Say("choices: the option " + key + (on ? " takes the value of " + std::to_string(from) + ", its own is kept: " : " has its own value again: ") + own);
}

// A pick taken: written by the caller; in force now where the game still reads it.
static int Take(int c)
{
    if (Table()[c].when == When::Start)
        return 2;
    if (g_live[c] == g_picks[c])
        return 1;
    g_live[c] = g_picks[c];
    g_moved |= c == CampaignRow();
    Make();
    early::Opens(true); // (the hooks stand only with rows)
    early::Bytes();
    for (const Part& p : Table()[c].parts)
        if (const int now = Running(c); p.kind == Part::Even && now >= 0)
            Even(static_cast<int>(strtol(p.target.c_str(), nullptr, 16)), static_cast<int>(strtol(p.key.c_str(), nullptr, 16)), p.patterns[static_cast<size_t>(now)] != "-");
    return 1;
}
static int Set(int c, int v)
{
    if (!Valid(c) || (v >= 0 && !Offered(c, v)))
        return 0;
    const int was = g_picks[c];
    g_picks[c] = v < 0 ? kInstalled : v;
    if (!Save()) // (first its line, then what hangs on it)
        return g_picks[c] = was, 0;
    if (const SettingsBus* bus = flv_settings_bus())
        bus->Set("Choices", Id(c), std::to_string(g_picks[c]).c_str()); // (the page's counter; it takes the pick too: Register)
    return Take(c);
}

// ------------------------------------------------------------------ START: the campaign picked
// Restart.fl as the campaign picked has it; false: it could not be made, and the player's own stands.
static bool MakeStart(bool own) // (own: the campaign the install came with)
{
    const std::string &file = RestartFile(), kept = file + kKept;
    if (file.empty())
        return own;
    if (There(kept) && (own || !Holds(file)) && !GiveRestartBack()) // (cut short, or gone: theirs first)
        return false;
    if (own && (!g_moved || !ThisRun(file))) // (as the login wrote it, or theirs)
        return true;
    if (There(file) && (_access(file.c_str(), 2) != 0 || (!ThisRun(file) && !There(kept) && !KeepRestart())))
        return false;
    if (MakeRestart() && Holds(file))
        return g_moved = false, true;
    if (There(kept))
        (void)GiveRestartBack();
    return false;
}
// START, whichever page it stands on (core\game\session.cpp Begin). False: the pick goes back to the install's campaign.
static bool NewGame()
{
    const int c = CampaignRow();
    if (c < 0 || !Offered(c, -1)) // (an install with one campaign)
        return true;
    const bool own = g_picks[c] < 0 || g_picks[c] == Installed(c), ok = MakeStart(own);
    early::Say("choices: a new game starts with " + std::string(ValueName(c, own ? Installed(c) : g_picks[c])) + (ok ? "" : ": NOT possible, it starts as before"));
    if (!ok && !own)
        (void)Set(c, kInstalled);
    return ok;
}
static const char* Notice() { return g_notice.c_str(); }
static void NoticeSeen()
{
    if (!g_notice.empty())
        g_notice.clear(), Save();
}
// Back to the last picture that was right: at once where the running game can (table.h `undo`), else from the next start. With no answer in
// time the player hears of it.
static void Revert()
{
    const bool unanswered = g_unsure && g_askedAt > 0 && perf::Now() - g_askedAt > kAnswerS - 0.5;
    std::string was, to;
    std::vector<size_t> rows;
    g_size.clear(); // (the running game sets the display up at it again)
    if (g_unsure)
        rows = TakeAnswer(was, to);
    else
    {
        TakeTrial(g_good == TrialText(g_picks) ? kAsSetUp : g_good, g_picks), to = InWords(TrialText(g_picks));
        for (size_t c = 0; c < Table().size(); ++c)
            if (Table()[c].trial && InForce(c))
                rows.push_back(c);
    }
    bool now = false, later = false;
    for (const size_t c : rows)
        if (g_live[c] != g_picks[c])
            Table()[c].undo ? (g_live[c] = g_picks[c], now = true) : later = true;
    const std::string back = "Back to " + to + (later ? " from the next start." : ".");
    early::Say("choices: " + std::string(unanswered ? "no answer. " : "") + back);
    if (unanswered)
        g_notice = "The new picture was not kept (" + was + "). " + back;
    Save();
    if (!now)
        return;
    Make();
    early::Opens(true);
    early::Bytes();
    g_setUp = true;
}
static void Unwanted() // (the page's answer: one given after the time ran out changes nothing more)
{
    if (g_unsure)
        Revert();
}
static const char* NewPicture()
{
    static std::string words;
    words = !g_unsure || g_askedAt > 0 ? "" : choices::InWords(Table(), AskedOf(g_before, g_good), g_good);
    return words.c_str();
}
static float PictureLeft() { return !g_unsure ? 0 : g_askedAt > 0 ? std::max(0.0f, kAnswerS - static_cast<float>(perf::Now() - g_askedAt)) : kAnswerS; }
static void PictureAsked() { g_askedAt = perf::Now(), g_notice.clear(), Save(); } // (what was still to be said of an earlier picture is past)
static void KeepPicture() { g_unsure = false, g_askedAt = 0, g_size.clear(), Save(); }

static const char* Mod(int c)
{
    static std::map<std::string, bool> there; // (an install does not change under a running game)
    if (!Valid(c) || Table()[c].mod.empty())
        return "FLvibed";
    const auto [it, fresh] = there.try_emplace(Table()[c].modFile);
    if (fresh)
        it->second = There(Root() + it->first);
    return it->second ? Table()[c].mod.c_str() : "FLvibed";
}

static const char* State(int c)
{
    const Row::Lacks lacks = Valid(c) ? Rows()[c].lacks : Row::Lacks::Nothing;
    return lacks == Row::Lacks::All ? "FILES MISSING" : lacks == Row::Lacks::Some ? "SOME FILES MISSING" : "";
}

static const char* Late(int c)
{
    if (!Valid(c) || g_early || !NeedsEarly(Table()[c]) || !Rows()[c].Offered())
        return "";
    return early::Refused() ? "Another mod reads the game's library list, or its DACOM.dll is not the one FLvibed knows. So these keep what HD Edition's setup chose."
                            : "FLvibed.dll is not the first library in EXE\\dacom.ini. So these keep what HD Edition's setup chose. FLvibed's setup puts it right.";
}

static int Heads() { return Count() ? static_cast<int>(g_heads->size()) : 0; }
static const char* HeadPage(int h) { return h >= 0 && h < Heads() ? (*g_heads)[static_cast<size_t>(h)].page.c_str() : ""; }
static const char* HeadName(int h) { return h >= 0 && h < Heads() ? (*g_heads)[static_cast<size_t>(h)].name.c_str() : ""; }
static int HeadOf(int c) { return Valid(c) ? Table()[c].head : -1; }

static const Live kLive = {6,      LiveFile, Count,    Id,     Name,    Help, WhenOf,  Values, ValueName,  Offered,
                           Installed, Standard, Picked, Running, Set,  Waiting, Notice, NoticeSeen, Unwanted, Mod, NewPicture, PictureLeft, PictureAsked, KeepPicture, NewGame, Late, State, Heads, HeadPage, HeadName, HeadOf};

// The picks as rows of the settings bus too: an options page changes them as it changes every other setting.
void Register()
{
    const SettingsBus* bus = flv_settings_bus();
    static std::vector<settings::Def> defs;
    if (!bus || g_picks.empty() || !defs.empty())
        return;
    for (size_t c = 0; c < Table().size(); ++c)
        defs.push_back({Table()[c].id.c_str(), settings::Int, &g_picks[c], -1.0f, static_cast<float>(Table()[c].values.size() - 1), Table()[c].help.c_str()});
    static std::vector<const char*> standard(defs.size(), "-1");
    static SettingsBusSection section = {"core", "Choices", defs.data(), defs.size(), nullptr,
                                         [](void*, const settings::Def* d) {
                                             const int c = static_cast<int>(d - defs.data());
                                             if (g_picks[c] >= 0 && !Offered(c, g_picks[c]))
                                                 g_picks[c] = kInstalled;
                                             if (Table()[c].when != When::Start && g_live[c] != g_picks[c])
                                                 Take(c);
                                         },
                                         [](void*) { return Save(); }, standard.data()};
    if (!bus->Register(&section))
        Log("choices: the settings bus did not take the section");
}

// `choices`: every row the install has, its installed, running and picked value. `choices <id> <value or ->`: a pick.
void Verb(int, const char* line, char* reply, size_t len)
{
    const std::string rest = Trim(std::string(line).substr(std::min<size_t>(strlen(line), 7)));
    std::string out;
    const auto name = [](int c, int v) { return v < 0 ? std::string("?") : Table()[c].values[v].id; };
    if (rest.empty() || rest == "all")
        for (int c = 0; c < Count(); ++c)
        {
            if (!Offered(c, -1) && rest.empty())
                continue;
            out += std::string(Id(c)) + ": installed " + name(c, Rows()[c].installed) + ", runs " + name(c, Running(c)) +
                   (View().ours.count(Table()[c].deed) ? " (FLvibed's own)" : "") + (Picked(c) < 0 ? "" : ", picked " + name(c, Picked(c))) + (Waiting(c) ? " (next start)" : "") + (Offered(c, -1) ? "" : ", NOT OFFERED") + " [";
            for (int v = 0; v < Values(c); ++v)
                out += (v ? " " : "") + (Offered(c, v) ? Table()[c].values[v].id : "-");
            out += "]\n";
        }
    else if (rest == "notice")
        out = g_notice + "\n";
    else if (rest == "revert")
        Revert(), out = "back to: " + InWords(TrialText(g_picks)) + "\n";
    else
    {
        const size_t sp = rest.find(' ');
        const int c = IndexOf(Table(), rest.substr(0, sp));
        const std::string v = sp == std::string::npos ? "" : Trim(rest.substr(sp));
        const int to = c < 0 ? -1 : Table()[c].ValueOf(v);
        static const char* const kSaid[] = {"not possible here", "in force", "from the next start"};
        out = c < 0 ? "no such choice\n" : to < 0 && v != "-" ? "no such value\n" : rest + ": " + kSaid[Set(c, to)] + "\n";
    }
    strncpy_s(reply, len, out.c_str(), _TRUNCATE);
}
const Live* Api() { return &kLive; }
} // namespace chosen

extern "C" __declspec(dllexport) const choices::Live* __cdecl flv_choices() { return chosen::Api(); }
