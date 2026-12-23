// HUD 2's arch: its looks resolved off the game's thread (archlook.h). One worker; one job at a time (the newest key
// asked), one result kept; between them the other reads asked (Read). The install's tables (reticlelook::ReadData) are read once, at the worker's first job; the
// parsed effects and texture libraries (reticlelook::Cache) stay with the worker for the session.
#include "archlook.h"
#include "h2/h2_shiphouse_table.h"
#include "installfiles.h"

#include "clock.h"
#include "game/flhash.h"
#include "game/ini.h"
#include "log.h"
#include "str.h"
#include "workerguard.h"

#include <algorithm>
#include <deque>
#include <map>
#include <memory>
#include <sstream>

namespace archlook
{
// A resolved key: its looks (null: the install's tables did not read) and their print, or why there are none.
struct Result
{
    reticlelook::Key key;
    std::unique_ptr<reticlelook::Look> look;
    std::string print, why;
    double ms = 0; // the worker's time for it (the tables' read included at the first)
    h2::ShipHousePick house; // the ship's automatic house (ShipHouse)
    std::string houses;      // the ship -> house table as read: its rows and the mods' file's state
};

// What the worker keeps (made at its start, freed at Shutdown; left as it is after a fault: never freed or read again).
struct Work
{
    InstallFiles files;
    bool read = false, ok = false;
    reticlelook::Data data;
    reticlelook::Cache cache;
    bool housesRead = false;
    h2::ShipHouses houses;
    std::string housesSaid;
};

// The ship -> house table: the built-in rows, then the mods' file's (a missing file is no rows; one over 1 MB is not read)
static void ReadHouses(Work& w)
{
    w.housesRead = true;
    h2::ShipHousesRead(h2::kShipHousesBuiltIn, "built-in", w.houses);
    const int builtIn = w.houses.rows;
    std::vector<uint8_t> b;
    std::string file;
    if (!w.files.Read(kShipHousesFile, b))
        file = "none";
    else if (b.size() > (1u << 20))
        file = std::to_string(b.size()) + " bytes, over 1 MB: not read";
    else
    {
        const int left = w.houses.left;
        const int n = h2::ShipHousesRead(std::string(b.begin(), b.end()), kShipHousesFile, w.houses);
        file = std::to_string(n) + " rows, " + std::to_string(w.houses.left - left) + " lines left out";
    }
    w.housesSaid = "ship houses: " + std::to_string(builtIn) + " built-in rows; " + kShipHousesFile + ": " + file;
    if (!w.houses.said.empty())
        w.housesSaid += "\n" + w.houses.said;
}

// Each faction's house (FactionHouse): written by the worker once, before g_factionsReady; only read after it
static std::map<std::string, h2::ShipHousePick> g_factions; // by reputation group, lower case
static volatile LONG g_factionsReady = 0;

// The ships each faction flies, from the game's own files (MISSIONS\faction_prop.ini npc_ship -> npcships.ini ship_archetype,
// where the game has them fixed), each faction's house picked from them. A file missing: no ship of any is known, the rows stand
static void ReadFactions(const InstallFiles& files, const h2::ShipHouses& table)
{
    auto read = [&](const char* file) {
        std::vector<uint8_t> b;
        return files.Read(std::string("DATA\\MISSIONS\\") + file, b) ? ini::Parse(std::vector<char>(b.begin(), b.end())) : std::vector<ini::Section>();
    };
    std::map<std::string, std::string> ships;
    for (const ini::Section& s : read("npcships.ini"))
        if (const std::string *n = s.Get("nickname"), *a = s.Get("ship_archetype"); n && a)
            ships[str::Lower(*n)] = *a;
    std::map<std::string, std::vector<std::string>> flies;
    for (const ini::Section& s : read("faction_prop.ini"))
        if (const std::string* group = s.Get("affiliation"))
            for (const std::string& n : s.All("npc_ship"))
                if (const auto at = ships.find(str::Lower(n)); at != ships.end())
                    flies[str::Lower(*group)].push_back(at->second);
    for (const auto& r : table.factions)
        flies[r.first];
    for (const auto& f : flies)
        g_factions[f.first] = h2::PickFactionHouse(table, f.first, f.second);
    InterlockedExchange(&g_factionsReady, 1);
}

// ---- shared (g_lock)
static SRWLOCK g_lock = SRWLOCK_INIT;
static bool g_hasJob = false;
static reticlelook::Key g_job;
static unsigned g_jobGen = 0;
static std::unique_ptr<Result> g_done;
static unsigned g_doneGen = 0;
struct Seen // a job of the worker's, or a moment of the game's thread (began 0) (Jobs)
{
    const char* what = "";
    long long asked = 0, began = 0, ended = 0;
    double cpu = 0; // us
};
struct Queued
{
    Seen seen;
    Job job;
};
static std::deque<Queued> g_reads; // (archlook::Read)
// ... and those nothing waits for (Read's `last`). A fight keeps up to five of a standing frame's parts here, 250-400 ms of work each at
// 3840x2160: in one line with the rest they held the death's log for over 4 s on a busy PC, so it stood with its fault line instead
// (the first flight, 21 Dec 2026)
static std::deque<Queued> g_parts;
static std::deque<Seen> g_seen;    // the last kSeen
constexpr size_t kSeen = 400;
static long long g_jobAsked = 0; // the key's
static void See(const Seen& s) // (under g_lock)
{
    g_seen.push_back(s);
    if (g_seen.size() > kSeen)
        g_seen.pop_front();
}
// THE DEADLINE: since when the work asked has not moved (flclock::CostTicks; 0: nothing to do) - set at an ask with nothing
// to do, and at each job the worker takes. Over kStuckS the worker counts as one that does not work, as a faulted one does
// (Works), until it moves again: a job that hangs (a file on a dead drive, a loop) never leaves the player waiting for it
static std::atomic<long long> g_since{0};
static bool Stuck()
{
    const long long since = g_since;
    return since && flclock::CostUs(since, flclock::CostTicks()) > kStuckS * 1e6;
}
static void Asked() // (under g_lock)
{
    if (!g_since)
        g_since = flclock::CostTicks();
}
// ---- the thread
static HANDLE g_thread = nullptr, g_wake = nullptr;
static volatile LONG g_stop = 0, g_faulted = 0;
static workerguard::Fault g_fault; // (written before g_faulted)
static Work* g_work = nullptr;
// ---- the game's thread
static unsigned g_gen = 0;              // the job asked last
static bool g_pending = false;          // ... and not answered yet
static std::unique_ptr<Result> g_have;  // the answer in use
static bool g_saidFault = false, g_saidStart = false, g_saidHouses = false;
static unsigned g_resolved = 0;         // answers taken over this session
static bool g_left = false;             // Shutdown left the thread in a job that hangs: no worker after it

// The install's tables, read once; false with `why`
static bool Tables(Work& w, std::string& why)
{
    if (!w.read)
        w.read = true, w.ok = reticlelook::ReadData(w.files, reticlelook::Inputs(), w.data);
    if (!w.ok)
        why = std::string("the install's tables do not read (") + reticlelook::WhyName(w.data.why) +
              (w.data.detail.empty() ? std::string() : ": " + w.data.detail) + ")";
    return w.ok;
}

static void Resolve(Work& w, const reticlelook::Key& key, Result& r)
{
    const flclock::CostTimer cost;
    if (Tables(w, r.why))
    {
        // (the bench's resolve, tools\bench\kitlist.cpp LookFor: the same inputs, so its print equals this one)
        r.look = std::make_unique<reticlelook::Look>(reticlelook::Resolve(w.data, w.files, key, alefx::Rules(), w.cache));
        r.print = reticlelook::Print(*r.look);
    }
    // the ship's house by its nickname (the [Ship] the archetype id names: reticle_look.cpp ReadData's ships)
    if (!w.housesRead)
        ReadHouses(w), ReadFactions(w.files, w.houses);
    const auto ship = w.ok ? w.data.ships.find(key.ship) : w.data.ships.end();
    if (ship != w.data.ships.end())
        r.house = h2::PickShipHouse(w.houses, ship->second.nick);
    else
    {
        char b[160];
        snprintf(b, sizeof b, "ship %08X: %s: the base", key.ship,
                 !w.ok ? "the install's tables do not read" : "no [Ship] of that id in the install's files");
        r.house.how = b;
    }
    r.houses = w.housesSaid;
    r.ms = cost.Ms();
}

static DWORD WINAPI Worker(void*)
{
    const flclock::CycleRate rate;
    while (!g_stop)
    {
        WaitForSingleObject(g_wake, INFINITE);
        while (!g_stop)
        {
            reticlelook::Key key;
            unsigned gen = 0;
            AcquireSRWLockExclusive(&g_lock);
            const bool has = g_hasJob;
            std::unique_ptr<Queued> read;
            Seen seen;
            if (has)
                key = g_job, gen = g_jobGen, g_hasJob = false, seen.what = "the ship's looks", seen.asked = g_jobAsked;
            else if (std::deque<Queued>& line = g_reads.empty() ? g_parts : g_reads; !line.empty())
                read = std::make_unique<Queued>(std::move(line.front())), line.pop_front(), seen = read->seen;
            seen.began = flclock::CostTicks();
            g_since = has || read ? seen.began : 0;
            ReleaseSRWLockExclusive(&g_lock);
            const unsigned long long cycles = flclock::ThreadCycles();
            auto ended = [&] { // (under g_lock)
                seen.ended = flclock::CostTicks(), seen.cpu = rate.Us(flclock::ThreadCycles() - cycles);
                See(seen);
            };
            if (read)
            {
                const Job* job = &read->job;
                if (workerguard::Call("archlook read", [job] { (*job)(g_work->files); }, g_fault))
                {
                    AcquireSRWLockExclusive(&g_lock);
                    ended();
                    ReleaseSRWLockExclusive(&g_lock);
                    continue;
                }
                (void)read.release(); // (left as the fault left it, as below)
                InterlockedExchange(&g_faulted, 1);
                return 0;
            }
            if (!has)
                break;
            auto r = std::make_unique<Result>();
            r->key = key;
            Result* rp = r.get();
            // a fault in the readers (the inis, the .ale files, the texture libraries) ends the worker: no looks this session
            if (!workerguard::Call("archlook", [rp, key] { Resolve(*g_work, key, *rp); }, g_fault))
            {
                (void)r.release(); // (left as the fault left it: never freed or read)
                InterlockedExchange(&g_faulted, 1);
                return 0;
            }
            AcquireSRWLockExclusive(&g_lock);
            g_done = std::move(r), g_doneGen = gen, ended();
            ReleaseSRWLockExclusive(&g_lock);
        }
    }
    return 0;
}

static bool g_hurry = false; // (Hurry; the game's thread alone sets the worker's priority)
static void Pace() { SetThreadPriority(g_thread, g_hurry ? THREAD_PRIORITY_NORMAL : THREAD_PRIORITY_BELOW_NORMAL); }
void Hurry(bool on)
{
    if (std::exchange(g_hurry, on) != on && g_thread)
        Pace();
}

static bool Start()
{
    if (g_thread)
        return true;
    if (g_faulted || g_left)
        return false;
    flhash::CreateId(""); // (its table is built on the first call: here, on the game's thread, before the worker hashes)
    g_work = new Work;
    g_stop = 0;
    g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    g_thread = g_wake ? CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr) : nullptr;
    if (!g_thread)
    {
        if (g_wake)
            CloseHandle(g_wake), g_wake = nullptr;
        delete g_work, g_work = nullptr;
        if (!g_saidStart)
            g_saidStart = true, Log("hud2 arch: no looks worker (error %lu): the arch draws in HUD 2's own colours", GetLastError());
        return false;
    }
    Pace();
    return true;
}

const reticlelook::Look* For(const reticlelook::Key& key, std::string* print)
{
    if (g_faulted)
    {
        if (!g_saidFault)
            g_saidFault = true, g_pending = false,
            Log("hud2 arch: the looks worker faulted (%s): the arch draws in HUD 2's own colours this session",
                workerguard::Text(g_fault).c_str());
        return nullptr;
    }
    if (g_pending)
    {
        std::unique_ptr<Result> done;
        AcquireSRWLockExclusive(&g_lock);
        if (g_done && g_doneGen == g_gen)
            done = std::move(g_done);
        else if (g_done)
            g_done.reset(); // (an older key's: dropped)
        ReleaseSRWLockExclusive(&g_lock);
        if (done)
        {
            g_have = std::move(done), g_pending = false, ++g_resolved;
            if (g_resolved == 1 || !g_have->look)
                Log("hud2 arch: looks for ship %08X %s in %.1f ms", g_have->key.ship,
                    g_have->look ? ("resolved, print " + g_have->print).c_str() : g_have->why.c_str(), g_have->ms);
        }
    }
    if (g_have && g_have->key == key)
    {
        if (print && g_have->look)
            *print = g_have->print;
        return g_have->look.get();
    }
    if (!g_pending || g_job != key)
    {
        if (!Start())
            return nullptr;
        ++g_gen;
        AcquireSRWLockExclusive(&g_lock);
        g_job = key, g_jobGen = g_gen, g_hasJob = true, g_jobAsked = flclock::CostTicks(), Asked();
        ReleaseSRWLockExclusive(&g_lock);
        SetEvent(g_wake);
        g_pending = true;
    }
    return nullptr;
}

// A house goes by the ship alone, so any answer of the ship's does, and none is asked beside one of it that runs: the flight's
// patterns ask the same ship with its weapons, and two keys in turn at the one job threw each other's answer away at every frame
// shorter than a resolve - no frame of the HUD ever came (SaveC706, the first flight, 21 Dec 2026)
void ForShip(const reticlelook::Key& key)
{
    if (g_pending && g_job.ship == key.ship)
        (void)For(reticlelook::Key(g_job)); // (takes the answer in)
    else if (!g_have || g_have->key.ship != key.ship)
        (void)For(key);
}

bool ShipHouse(const reticlelook::Key& key, h2::ShipHousePick& out)
{
    ForShip(key);
    if (!g_have || g_have->key.ship != key.ship)
        return false;
    out = g_have->house;
    if (!g_saidHouses) // (the table's state, once a session: the mods' file read or not, the lines left out)
        g_saidHouses = true, Log("hud2 house: %s", g_have->houses.c_str());
    return true;
}

bool FactionHouse(const reticlelook::Key& key, const std::string& group, h2::ShipHousePick& out)
{
    ForShip(key);
    if (!g_factionsReady)
        return false;
    const auto at = g_factions.find(group);
    out = at != g_factions.end() ? at->second : h2::ShipHousePick{"", "\"" + group + "\": no faction the files or the table name: the base"};
    return true;
}

bool Waiting(const reticlelook::Key& key) { return !g_faulted && g_pending && g_job == key; }
const char* DoesNotWork()
{
    return g_faulted ? "the looks worker faulted" : g_left ? "the looks worker was left in a job that did not end" : !g_thread ? "no looks worker"
           : Stuck() ? "the looks worker has not finished its job for over 2 s" : nullptr;
}
bool Works() { return !DoesNotWork(); }
bool Gone() { return g_faulted || g_left || !g_thread; }

bool Read(const char* what, Job job, bool last)
{
    if (g_faulted || !Start())
        return false;
    Seen seen;
    seen.what = what, seen.asked = flclock::CostTicks();
    AcquireSRWLockExclusive(&g_lock);
    (last ? g_parts : g_reads).push_back({seen, std::move(job)}), Asked();
    ReleaseSRWLockExclusive(&g_lock);
    SetEvent(g_wake);
    return true;
}

// ---- the other ships' bars (the game's thread; each answer filled by its job, then `done`)
struct WornAnswer
{
    std::atomic<bool> done{false};
    std::shared_ptr<const h2::PatternIn> look;
    std::string item;
};
static std::map<std::pair<int, uint32_t>, std::shared_ptr<WornAnswer>> g_worn;
static std::map<std::pair<int, std::string>, std::shared_ptr<const h2::PatternIn>> g_wornBy; // (the worker's: by the hit effects)
static std::shared_ptr<const h2::PatternIn> g_wornNone[2]; // (no worker: a band's picture that does not come)

bool Worn(h2::BarLooks::One& one)
{
    const int band = one.band ? 1 : 0;
    const uint32_t arch = one.arch;
    std::shared_ptr<WornAnswer>& at = g_worn[{band, arch}];
    if (!at)
    {
        auto a = std::make_shared<WornAnswer>();
        if (Read("a bar's picture", [a, band, arch](const reticlelook::Files&) {
                reticlelook::Key key;
                (band ? key.ship : key.shield) = arch;
                std::string why;
                if (Tables(*g_work, why))
                {
                    const std::string effects = reticlelook::BandEffects(g_work->data, band != 0, arch, a->item);
                    std::shared_ptr<const h2::PatternIn> own;
                    std::shared_ptr<const h2::PatternIn>& look = effects.empty() ? own : g_wornBy[{band, effects}];
                    if (!look)
                    {
                        const reticlelook::Look read = reticlelook::ResolveBands(g_work->data, g_work->files, key, g_work->cache);
                        look = h2::BarLookFrom(&read, band, why);
                    }
                    a->look = look;
                }
                else
                    a->look = h2::BarLookFrom(nullptr, band, why);
                a->done = true;
            }))
            at = std::move(a);
    }
    if (at && at->done)
        return one.look = at->look, one.item = at->item, true;
    if (at && !g_faulted)
        return false;
    if (!g_wornNone[band])
        g_wornNone[band] = h2::BarLookFrom(nullptr, band, DoesNotWork() ? DoesNotWork() : "the looks worker takes no job");
    return one.look = g_wornNone[band], true;
}

void Note(const char* what)
{
    Seen s;
    s.what = what, s.asked = flclock::CostTicks();
    AcquireSRWLockExclusive(&g_lock);
    See(s);
    ReleaseSRWLockExclusive(&g_lock);
}
std::string Jobs(bool clear)
{
    AcquireSRWLockExclusive(&g_lock);
    std::vector<Seen> all(g_seen.begin(), g_seen.end());
    const size_t waiting = g_reads.size() + g_parts.size() + g_hasJob;
    if (clear)
        g_seen.clear();
    ReleaseSRWLockExclusive(&g_lock);
    auto at = [](const Seen& s) { return s.began ? s.began : s.asked; };
    std::stable_sort(all.begin(), all.end(), [&](const Seen& a, const Seen& b) { return at(a) < at(b); });
    std::string out = "the looks worker's jobs, ms from the first (" + std::to_string(waiting) + " waiting): begun, asked, ended, ms, CPU ms, what";
    for (const Seen& s : all)
    {
        auto ms = [&](long long t) { return (t - at(all.front())) * 1000.0 / static_cast<double>(flclock::CostTicksPerSec()); };
        char b[200];
        if (s.began)
            snprintf(b, sizeof b, "\n%9.1f %9.1f %9.1f %8.1f %8.1f  %s", ms(s.began), ms(s.asked), ms(s.ended), ms(s.ended) - ms(s.began), s.cpu / 1000, s.what);
        else
            snprintf(b, sizeof b, "\n%9.1f  ---- %s", ms(s.asked), s.what);
        out += b;
    }
    return out;
}

void Drop()
{
    ++g_gen; // (a job running now is answered for an older ask: dropped when it lands)
    AcquireSRWLockExclusive(&g_lock);
    g_hasJob = false, g_done.reset();
    ReleaseSRWLockExclusive(&g_lock);
    g_pending = false, g_have.reset();
    Hurry(false);
}

void Shutdown()
{
    if (g_left) // (stopped before, its worker left in its job: what that job uses stays)
        return;
    Drop();
    if (g_thread)
    {
        InterlockedExchange(&g_stop, 1);
        SetEvent(g_wake);
        SetThreadPriority(g_thread, THREAD_PRIORITY_NORMAL); // (its job in hand finishes at the caller's priority)
        const bool ended = WaitForSingleObject(g_thread, static_cast<DWORD>(kStuckS * 1000)) == WAIT_OBJECT_0;
        CloseHandle(g_thread);
        g_thread = nullptr;
        if (!ended) // (a job that hangs: left to itself, all it uses with it - this code too, kept loaded - and no worker after it)
        {
            HMODULE self = nullptr;
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCSTR>(&Worker), &self);
            g_left = true;
            return Log("hud2 arch: the looks worker did not end its job in %.0f s: left to itself", kStuckS);
        }
    }
    if (g_wake)
        CloseHandle(g_wake), g_wake = nullptr;
    if (!g_faulted)
        delete g_work;
    g_work = nullptr;
    g_reads.clear(), g_parts.clear(), g_seen.clear(), g_since = 0;
    g_factions.clear(), g_factionsReady = 0;
    g_worn.clear(), g_wornBy.clear(), g_wornNone[0].reset(), g_wornNone[1].reset();
    g_faulted = 0, g_saidFault = g_saidStart = g_saidHouses = false, g_resolved = 0;
}

std::string Status()
{
    std::ostringstream o;
    o << "looks: ";
    if (g_faulted)
        o << "the worker faulted (" << workerguard::Text(g_fault) << ")";
    else if (const char* no = DoesNotWork())
        o << no;
    else if (g_pending)
        o << "resolving";
    else if (!g_have)
        o << "none asked";
    else if (!g_have->look)
        o << "none (" << g_have->why << ")";
    else
        o << "ship " << std::hex << g_have->key.ship << std::dec << " print " << g_have->print << " shield "
          << (g_have->look->shield.ok ? "resolved" : reticlelook::WhyName(g_have->look->shield.why)) << " hull "
          << (g_have->look->hull.ok ? "resolved" : reticlelook::WhyName(g_have->look->hull.why)) << " in " << g_have->ms << " ms";
    if (g_have && !g_faulted)
        o << " | ship house: " << (g_have->house.house.empty() ? "base" : g_have->house.house) << " (" << g_have->house.how << "); "
          << g_have->houses.substr(0, g_have->houses.find('\n')); // (one line: the table's first; its left-out lines are in the log)
    return o.str();
}
} // namespace archlook
