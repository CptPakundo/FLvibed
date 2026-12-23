// HUD 2's NPC icons (npcicons.h): the ship table, the outline worker, the atlas and the kit's source, the rank words.
#include "npcicons.h"

#include "installfiles.h"
#include "npcicons_rules.h"

#include "game/flhash.h"
#include "game/ini.h"
#include "game/render.h"
#include "game/shipshape.h"
#include "log.h"
#include "str.h"
#include "text.h"
#include "ui/hud2_kit.h"
#include "workerguard.h"

#include <deque>
#include <map>
#include <memory>
#include <sstream>

namespace npcicons
{
namespace
{
constexpr int kMaskPx = 256;            // the outline's mask (146_ traced at 512; 256 holds a 128 px cell at 2x)
constexpr int kAtlas = 1024, kCell = 128; // the atlas: 8 x 8 cells, each baked at the size it is drawn (up to 128 px)
constexpr int kCells = (kAtlas / kCell) * (kAtlas / kCell);
constexpr int kBakesPerFrame = 2; // new cells a frame may bake (the rest wait a frame: a few tenths of a millisecond each)

// ---- the worker: outlines built off the game's thread (file reads and a raster: no game call)
struct Done
{
    std::unique_ptr<Mask> mask; // null: failed (`said`: no row, no file, no mesh)
    std::string said;
    double ms = 0;
};
SRWLOCK g_lock = SRWLOCK_INIT;
std::deque<u32> g_jobs;            // under g_lock: archetypes
std::map<u32, Done> g_done;        // under g_lock: written by the worker, read by the game's thread
size_t g_ships = 0;                // under g_lock: the table's rows and its read's time
double g_shipsMs = 0;
std::map<u32, bool> g_asked;       // game thread: archetypes queued once
HANDLE g_thread = nullptr, g_wake = nullptr;
HANDLE g_built = nullptr;          // set by the worker after each result (the sync fixture's: made by `npcicons sync on` only)
volatile LONG g_stop = 0;
// A fault in a job (the model file's reader, the raster) ends the worker: the class icons stay for the session, said once
// by the game's thread (Want); no job is queued from then on.
workerguard::Fault g_fault; // (written before g_faulted)
volatile LONG g_faulted = 0;

// What the worker keeps: the install's files, its ships' table (core\game\shipshape.h, read at its first job)
struct Work
{
    InstallFiles files;
    shipshape::Tables tables;
};

// One outline: the ship's model read and rastered, the result handed over under g_lock.
void BuildOutline(Work& w, u32 arch)
{
    if (!w.tables.read[static_cast<int>(shipshape::Kind::Ship)]) // (its first job: the table's read timed apart, for the verb)
    {
        const double t0 = perf::Now();
        const size_t ships = shipshape::TableOf(w.tables, w.files, shipshape::Kind::Ship).rows.size();
        AcquireSRWLockExclusive(&g_lock);
        g_ships = ships, g_shipsMs = (perf::Now() - t0) * 1000;
        ReleaseSRWLockExclusive(&g_lock);
    }
    const double t0 = perf::Now();
    Done d;
    const shipshape::Model model = shipshape::ModelOf(w.tables, w.files, shipshape::Kind::Ship, arch, shipshape::Lines::None);
    auto m = std::make_unique<Mask>();
    if (Silhouette(TopDown(model), kMaskPx, WidthFloor(model.type), *m))
        d.mask = std::move(m);
    else
        d.said = std::string(shipshape::WhyName(model.why)) + " " + model.detail;
    d.ms = (perf::Now() - t0) * 1000;
    AcquireSRWLockExclusive(&g_lock);
    g_done[arch] = std::move(d);
    ReleaseSRWLockExclusive(&g_lock);
    if (g_built)
        SetEvent(g_built);
}

DWORD WINAPI Worker(void*)
{
    auto work = std::make_unique<Work>();
    while (!g_stop)
    {
        u32 job = 0;
        bool have = false;
        AcquireSRWLockExclusive(&g_lock);
        if (!g_jobs.empty())
            job = g_jobs.front(), g_jobs.pop_front(), have = true;
        ReleaseSRWLockExclusive(&g_lock);
        if (!have)
        {
            WaitForSingleObject(g_wake, 500);
            continue;
        }
        workerguard::Fault fault;
        if (!workerguard::Call("npcicons", [w = work.get(), job] { BuildOutline(*w, job); }, fault))
        {
            (void)work.release(); // (left as the fault left it)
            g_fault = fault;
            InterlockedExchange(&g_faulted, 1);
            return 0;
        }
    }
    return 0;
}

// ---- the atlas
render::Image g_atlas;
u32 g_atlasGen = 0;        // render::DeviceResets() when the atlas was built: a cached cell is dropped after a loss / Reset
std::map<u32, int> g_cell; // (arch << 8 | px) -> cell
int g_used = 0;
double g_window = 0;
u32 g_frameBakes = 0;
struct Stats
{
    unsigned bakes = 0, atlasResets = 0;
    double bakeMsLast = 0, bakeMsMax = 0, bakeMsSum = 0;
} g_st;

// ---- the test verb's fixtures (game thread; empty unless a test sets them)
std::map<u32, std::wstring> g_nameFix; // archetype -> the name its NPC ships are shown under
std::map<u32, bool> g_failFix;         // archetypes drawn as if their model gave no outline
// The sync fixture (`npcicons sync on`, the silent engine's walks, audit 338_ part 2): an outline is answered in the frame that
// first asks for it, the worker's result waited for (up to kSyncWaitMs) and every asked cell baked at once. Off (a player's
// game), it comes when the worker and the bake limit give it: a frame or more later, as many as the real time allows, so two
// runs of the same frames drew a new ship's outline from different frames (the target's at frame 20 in one, later in the other).
bool g_sync = false;
constexpr DWORD kSyncWaitMs = 5000;

// (sync only) the worker's result for arch, waited for while its job is queued or running
void WaitBuilt(u32 arch)
{
    const double until = perf::Now() + kSyncWaitMs / 1000.0; // (the cost clock: a bound on a wait, real by design)
    while (!g_faulted && g_built)
    {
        AcquireSRWLockShared(&g_lock);
        const bool done = g_done.count(arch) != 0;
        ReleaseSRWLockShared(&g_lock);
        const double left = until - perf::Now();
        if (done || left <= 0)
            return;
        WaitForSingleObject(g_built, static_cast<DWORD>(left * 1000) + 1);
    }
}

// The kit's source: the cell of (arch, px), baked now when its outline is ready.
bool Uv(u32 arch, int px, void** texture, float uv[4])
{
    perf::Scope ps("hud.npcicons");
    if (!g_failFix.empty() && g_failFix.count(arch))
        return false; // (the forced fallback: as a model with no outline)
    if (px > kCell)
        px = kCell;
    const u32 key = (arch << 8) ^ static_cast<u32>(px);
    if (g_atlas.texture && (!render::ImageOnDevice(g_atlas) || g_atlasGen != render::DeviceResets()))
    {
        render::FreeImage(g_atlas); // (another device, or a loss / Reset since the build: every cell baked again)
        g_cell.clear(), g_used = 0;
    }
    auto it = g_cell.find(key);
    if (it == g_cell.end())
    {
        Want(arch);
        if (g_sync)
            WaitBuilt(arch);
        const Mask* mask = nullptr;
        AcquireSRWLockShared(&g_lock);
        const auto d = g_done.find(arch);
        if (d != g_done.end())
            mask = d->second.mask.get(); // (written once by the worker, never changed after)
        ReleaseSRWLockShared(&g_lock);
        if (!mask)
            return false;
        const double now = perf::Now(); // (a window of 5 ms stands for the frame: the kit keeps no frame number for a source)
        if (now - g_window > 0.005)
            g_window = now, g_frameBakes = 0;
        if (g_frameBakes >= kBakesPerFrame && !g_sync)
            return false;
        perf::Scope pb("hud.npcicons.bake");
        const double t0 = perf::Now();
        if (!g_atlas.texture || g_used >= kCells)
        {
            if (!g_atlas.texture)
            {
                std::vector<u32> clear(size_t(kAtlas) * kAtlas, 0x00FFFFFFu);
                if (!render::BuildImage(g_atlas, clear, kAtlas, kAtlas))
                    return false;
                g_atlasGen = render::DeviceResets();
            }
            else
                ++g_st.atlasResets; // full: every cell baked again as it is asked (rare: 64 cells)
            g_cell.clear(), g_used = 0;
        }
        const std::vector<byte> a = Bake(*mask, px);
        std::vector<u32> argb(size_t(px) * px);
        for (size_t i = 0; i < argb.size(); ++i)
            argb[i] = (static_cast<u32>(a[i]) << 24) | 0x00FFFFFFu;
        const int cell = g_used, cx = (cell % (kAtlas / kCell)) * kCell, cy = (cell / (kAtlas / kCell)) * kCell;
        if (!render::UpdateImage(g_atlas, cx, cy, px, px, argb.data()))
        {
            render::FreeImage(g_atlas); // (another device: built again at the next ask)
            g_cell.clear(), g_used = 0;
            return false;
        }
        ++g_used, ++g_frameBakes, ++g_st.bakes;
        it = g_cell.emplace(key, cell).first;
        g_st.bakeMsLast = (perf::Now() - t0) * 1000;
        g_st.bakeMsMax = std::max(g_st.bakeMsMax, g_st.bakeMsLast), g_st.bakeMsSum += g_st.bakeMsLast;
    }
    const int cell = it->second, cx = (cell % (kAtlas / kCell)) * kCell, cy = (cell / (kAtlas / kCell)) * kCell;
    *texture = g_atlas.texture;
    uv[0] = static_cast<float>(cx) / kAtlas, uv[1] = static_cast<float>(cy) / kAtlas;
    uv[2] = static_cast<float>(cx + px) / kAtlas, uv[3] = static_cast<float>(cy + px) / kAtlas;
    return true;
}

// ---- the rank words (faction_prop.ini rank_desig: low, mid, high ids, then the two level thresholds), once
RankWords g_ranks;
bool g_ranksRead = false;
void ReadRanks()
{
    if (g_ranksRead)
        return;
    g_ranksRead = true;
    for (const ini::Section& s : ini::Read(ini::DataPath("MISSIONS\\faction_prop.ini")))
    {
        if (s.type != "factionprops")
            continue;
        const std::string* rd = s.Get("rank_desig");
        if (!rd)
            continue;
        const std::vector<std::string> f = ini::Fields(*rd);
        if (f.size() < 3)
            continue;
        std::wstring w[3];
        for (int i = 0; i < 3; ++i)
            w[i] = text::Ids(static_cast<u32>(strtoul(f[i].c_str(), nullptr, 10)));
        g_ranks.AddFaction(w);
    }
    Log("npcicons: %zu rank words, %zu at different tiers in two factions (no mark)", g_ranks.Size(), g_ranks.Ambiguous());
}
} // namespace

flicons::Icon ClassIcon(const std::wstring& cls)
{
    return (cls.find(L"FREIGHT") != std::wstring::npos || cls.find(L"TRANSPORT") != std::wstring::npos) ? flicons::Transport
                                                                                                         : flicons::Fighter;
}

int Rank(const std::wstring& name, int* wordLen)
{
    ReadRanks();
    size_t len = 0;
    int tier = g_ranks.TierOf(name, &len);
    if (!tier && name.compare(0, 7, L"Escort ") == 0) // the escort list's cached prefix "Escort 1 " (core\game\namecut.h): the rank after it
    {
        size_t at = 7;
        while (at < name.size() && iswdigit(name[at]))
            ++at;
        if (at > 7 && at < name.size() && name[at] == L' ')
            tier = g_ranks.TierOf(name.substr(at + 1), &len), len = 0; // (the word stays: the prefix stands before it)
    }
    if (wordLen)
        *wordLen = static_cast<int>(len);
    return tier;
}

void Want(u32 arch)
{
    if (!arch)
        return;
    if (g_faulted) // (asked every frame by a cell not baked: said at the first frame after the fault)
    {
        static bool said = false;
        if (!said)
            said = true, Log("npcicons: the worker faulted (%s): the class icons stay this session", workerguard::Text(g_fault).c_str());
        return;
    }
    if (g_asked.count(arch))
        return;
    hud2kit::SetShipSource(&Uv);
    g_asked[arch] = true;
    if (!g_thread)
    {
        flhash::CreateId(""); // (its table is built on the first call: here, on the game's thread, before the worker hashes)
        g_stop = 0;
        g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        g_thread = g_wake ? CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr) : nullptr;
        if (!g_thread)
            return; // (no worker: the class icons stay)
    }
    AcquireSRWLockExclusive(&g_lock);
    g_jobs.push_back(arch);
    ReleaseSRWLockExclusive(&g_lock);
    SetEvent(g_wake);
}

void ShownName(u32 arch, std::wstring& name)
{
    if (g_nameFix.empty() || !arch)
        return;
    const auto it = g_nameFix.find(arch);
    if (it != g_nameFix.end())
        name = it->second;
}

void Shutdown()
{
    hud2kit::SetShipSource(nullptr);
    if (g_thread)
    {
        // Joined with no timeout: the worker holds g_lock only for a queue or result swap and never waits on the game's
        // thread (a file read and a raster, no game or D3D call), so it ends after its current job; a timeout would leave
        // it running in code a hot reload unloads.
        AcquireSRWLockExclusive(&g_lock);
        g_jobs.clear();
        ReleaseSRWLockExclusive(&g_lock);
        InterlockedExchange(&g_stop, 1);
        SetEvent(g_wake);
        WaitForSingleObject(g_thread, INFINITE);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (g_wake)
        CloseHandle(g_wake), g_wake = nullptr;
    if (g_built)
        CloseHandle(g_built), g_built = nullptr;
    render::FreeImage(g_atlas);
    g_cell.clear(), g_used = 0;
    AcquireSRWLockExclusive(&g_lock);
    g_jobs.clear(), g_done.clear();
    ReleaseSRWLockExclusive(&g_lock);
    g_asked.clear();
}

std::string Command(std::istream& in)
{
    std::string op;
    in >> op;
    if (op == "clear")
    {
        g_nameFix.clear(), g_failFix.clear(), g_sync = false;
        return "npcicons: fixtures cleared";
    }
    if (op == "sync")
    {
        std::string v;
        in >> v;
        if (v != "on" && v != "off")
            return "usage: npcicons sync on|off";
        g_sync = v == "on";
        if (g_sync && !g_built) // (made here, never in a player's game: the worker sets it after each result while it exists)
            g_built = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        return std::string("npcicons: sync ") + (g_sync ? "on (an outline in the frame that asks for it)" : "off");
    }
    if (op == "name" || op == "fail")
    {
        std::string nick;
        in >> nick;
        if (nick.empty())
            return "usage: npcicons name <ship nickname> <text...> | fail <ship nickname> | clear";
        const u32 arch = flhash::CreateId(nick);
        if (op == "fail")
        {
            g_failFix[arch] = true;
            return "npcicons: " + nick + " (" + std::to_string(arch) + ") draws its class icon";
        }
        std::string rest;
        std::getline(in, rest);
        const size_t b = rest.find_first_not_of(' ');
        rest = b == std::string::npos ? std::string() : rest.substr(b);
        if (rest.empty())
            g_nameFix.erase(arch);
        else
            g_nameFix[arch] = str::Widen(rest);
        return "npcicons: " + nick + " (" + std::to_string(arch) + ") shown as '" + rest + "'";
    }
    // fold the worker's results into the counters (game thread)
    unsigned built = 0, failed = 0;
    double sum = 0, mx = 0;
    std::ostringstream fails;
    AcquireSRWLockShared(&g_lock);
    for (const auto& [arch, d] : g_done)
    {
        (d.mask ? built : failed) += 1;
        sum += d.ms, mx = std::max(mx, d.ms);
        if (!d.mask)
            fails << " " << arch << " (" << d.said << ")";
    }
    const size_t queued = g_jobs.size(), ships = g_ships;
    const double shipsMs = g_shipsMs;
    ReleaseSRWLockShared(&g_lock);
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(2);
    o << "npcicons: ships=" << ships << " ships_ms=" << shipsMs <<" asked=" << g_asked.size()
      << " queued=" << queued << " outlines=" << built << " outline_failed=" << failed
      << " outline_ms_avg=" << (built + failed ? sum / (built + failed) : 0) << " outline_ms_max=" << mx
      << " bakes=" << g_st.bakes << " bake_ms_last=" << g_st.bakeMsLast << " bake_ms_max=" << g_st.bakeMsMax
      << " bake_ms_avg=" << (g_st.bakes ? g_st.bakeMsSum / g_st.bakes : 0) << " cells=" << g_used << "/" << kCells
      << " atlas_resets=" << g_st.atlasResets << " ranks=" << g_ranks.Size() << " ranks_ambiguous=" << g_ranks.Ambiguous()
      << " name_fixtures=" << g_nameFix.size() << " fail_fixtures=" << g_failFix.size() << " sync=" << (g_sync ? 1 : 0);
    if (failed)
        o << " failed_archs=" << fails.str();
    if (g_faulted)
        o << " worker_faulted=" << workerguard::Text(g_fault);
    return o.str();
}
} // namespace npcicons
