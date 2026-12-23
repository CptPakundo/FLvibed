// The mode model's random walks (mode tests U3, audit 157B; idea 3 of 164_ bundle 3): seeded xorshift walks over the events of
// tests\unit\modes\world.h through the chain of FLvibed's real pure rules (tests\unit\modes\chain.h), the invariants I1-I7 checked after
// every frame. A broken invariant is shrunk by delta debugging to a minimal named sequence and printed for replay in
// tests\unit\modes_regress_test.cpp. `fltest -modes <seed> <walks>` runs only this, with that seed and count.
// The default count is set so the ASan unit build spends well under 10 s here (kDefaultWalks, measured). Findings in today's code that are reported, not yet fixed, are listed in kKnown: printed, not failed.
#include "test.h"

#include <chrono>
#include <map>

#include "modes/chain.h"

namespace
{
constexpr unsigned kDefaultSeed = 157;
constexpr int kDefaultWalks = 10000; // (ASan build: 10 000 walks 2.0 s, 30 000 10.1 s, 17 Nov 2026; 157B asked < 10 s)
constexpr int kWalkLength = 150;

// Reported findings of today's code (163_ U3 STATE): shown with their minimal sequence, not counted as failures. A finding
// fixed later is removed here, and its sequence moves to modes_regress_test.cpp.
// None today (the bumper's late tab send, both I4 rows, was fixed in audit 182_: modes_regress_test.cpp "bumper pick outlives its window").
const char* const kKnown[] = {nullptr};
bool Known(const std::string& what)
{
    for (const char* k : kKnown)
        if (k && what == k)
            return true;
    return false;
}

struct Rng
{
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 0x9E3779B9u) {}
    uint32_t Next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    int Below(int n) { return static_cast<int>(Next() % static_cast<uint32_t>(n)); }
};

// How a walk starts: its tick (some near the tick counter's wrap) and HUD 2's transition.
struct Start
{
    uint64_t tick = 1000;
    int transitionMs = 200;
};

modes::Event RandomEvent(Rng& r)
{
    using modes::Ev;
    // a third of the steps are plain frames (the debounce, the fades and the settles need them); the rest uniform
    if (r.Below(3) == 0)
        return {Ev::Tick, 1 + r.Below(250)};
    if (r.Below(3) == 0)
        return {Ev::Tick, 16};
    const int e = 1 + r.Below(static_cast<int>(Ev::Count) - 1);
    return {static_cast<Ev>(e), r.Below(1 << 12)};
}

// Replays `seq` from `start`; the broken invariant ("" none) and the event it broke at.
std::string Replay(const Start& start, const std::vector<modes::Event>& seq, size_t* at = nullptr, std::string* full = nullptr)
{
    modes::World w;
    w.tick = start.tick;
    modes::Chain c;
    c.transitionMs = start.transitionMs;
    for (size_t i = 0; i < seq.size(); ++i)
    {
        modes::Run(w, c, seq[i]);
        if (!c.bad.empty())
        {
            if (at)
                *at = i;
            if (full)
                *full = c.bad;
            return c.badWhat;
        }
    }
    return "";
}

// Delta debugging (ddmin over the events): the shortest sequence found that still breaks the same invariant.
std::vector<modes::Event> Shrink(const Start& start, std::vector<modes::Event> seq, const std::string& what)
{
    size_t n = 2;
    while (seq.size() >= 2)
    {
        const size_t chunk = (seq.size() + n - 1) / n;
        bool cut = false;
        for (size_t i = 0; i < seq.size() && !cut; i += chunk)
        {
            std::vector<modes::Event> t(seq.begin(), seq.begin() + static_cast<std::ptrdiff_t>(i));
            t.insert(t.end(), seq.begin() + static_cast<std::ptrdiff_t>(i + chunk < seq.size() ? i + chunk : seq.size()), seq.end());
            if (Replay(start, t) == what)
                seq = t, n = n > 2 ? n - 1 : 2, cut = true;
        }
        if (!cut)
        {
            if (n >= seq.size())
                break;
            n = n * 2 < seq.size() ? n * 2 : seq.size();
        }
    }
    // then each event that only spends time becomes a plain frame of 16 ms where that keeps the break (shorter story, same length)
    for (modes::Event& v : seq)
        if (!(v.e == modes::Ev::Tick && v.a == 16))
        {
            const modes::Event was = v;
            v = modes::Event{modes::Ev::Tick, 16};
            if (Replay(start, seq) != what)
                v = was;
        }
    return seq;
}

struct Finding
{
    std::string full;
    std::vector<modes::Event> seq;
    Start start;
    int walk = 0;
};

void Walks(unsigned seed, int walks)
{
    const auto t0 = std::chrono::steady_clock::now();
    std::map<std::string, Finding> found; // by invariant: the shortest sequence of each
    long long frames = 0;
    for (int k = 0; k < walks; ++k)
    {
        Rng r(seed * 2654435761u + static_cast<uint32_t>(k) * 40503u + 1u);
        r.Next(), r.Next();
        Start start;
        start.tick = r.Below(4) == 0 ? 0xFFFFFFFFull - static_cast<uint64_t>(r.Below(60000)) : 1000 + static_cast<uint64_t>(r.Below(100000));
        start.transitionMs = r.Below(3) == 0 ? 0 : 200;
        std::vector<modes::Event> seq;
        for (int i = 0; i < kWalkLength; ++i)
            seq.push_back(RandomEvent(r));
        size_t at = 0;
        std::string full;
        const std::string what = Replay(start, seq, &at, &full);
        frames += static_cast<long long>(what.empty() ? seq.size() : at + 1);
        if (what.empty())
            continue;
        seq.resize(at + 1);
        const auto it = found.find(what);
        if (it != found.end() && it->second.seq.size() <= 10)
            continue; // (already short: the shrink costs more than a second example is worth)
        const std::vector<modes::Event> small = Shrink(start, seq, what);
        if (it == found.end() || small.size() < it->second.seq.size())
        {
            std::string f;
            Replay(start, small, nullptr, &f);
            found[what] = Finding{f, small, start, k};
        }
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    int fails = 0;
    for (const auto& kv : found)
    {
        const bool known = Known(kv.first);
        fprintf(known ? stdout : stderr, "modes: %s seed %u walk %d (start tick %llu, transition %d): %s\n  minimal (%u events): %s\n",
                known ? "KNOWN" : "FOUND", seed, kv.second.walk, static_cast<unsigned long long>(kv.second.start.tick),
                kv.second.start.transitionMs, kv.second.full.c_str(), static_cast<unsigned>(kv.second.seq.size()),
                modes::Describe(kv.second.seq).c_str());
        ++g_test.checks;
        if (!known)
            ++g_test.failures, ++fails;
    }
    g_test.checks += static_cast<int>(frames); // (each frame checks every invariant)
    printf("modes: seed %u, %d walks x %d events, %lld frames, %.0f ms, %d new finding(s), %u known\n", seed, walks, kWalkLength,
               frames, ms, fails, static_cast<unsigned>(found.size()) - static_cast<unsigned>(fails));
}
} // namespace

void Test_modes()
{
    const unsigned seed = g_test.modesWalks > 0 ? g_test.modesSeed : kDefaultSeed;
    const int walks = g_test.modesWalks > 0 ? g_test.modesWalks : kDefaultWalks;
    Walks(seed, walks);
}
