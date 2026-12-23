// core\game\hitlook.h (audit 303_): the hit looks built off the game's thread are the ones the former lazy way built.
// Over the test install: the tables alone (every look built at its first ask, every texture read from its files at its
// first: the way before 303_) against the worker's build (every look a table names, every texture decoded once), for
// every shield x tier, munition, ship hull x tier and damage stage the tables name: the same looks field for field and
// bit for bit, the same pixels; Check's own comparison; "not ready" answers "unknown" (no look, no stage, no texture)
// and never waits; and the worker thread itself (alchemy.dll mapped from the install so its name table is found in the
// module as in the game) publishes the same data.
#include "test.h"

#include "game/flhash.h"
#include "game/hitlook.h"
#include "game/ini.h"
#include "game/screens/reticle_look.h"
#include "workerguard.h"

#include <chrono>
#include <cstring>
#include <fstream>
#include <set>

namespace
{
struct Copy // a query's answer, kept by value
{
    bool known = false;
    hitlook::Look look;
};
Copy Keep(const hitlook::Look* l)
{
    Copy c;
    if (l)
        c.known = true, c.look = *l;
    return c;
}
bool SameCopy(const Copy& a, const hitlook::Look* b) { return a.known ? hitlook::Same(&a.look, b) : b == nullptr; }

struct Keys
{
    std::vector<u32> shields, munitions, ships;
};
Keys ReadKeys(const std::string& data)
{
    Keys k;
    for (const auto& s : ini::Read(data + "EQUIPMENT\\st_equip.ini"))
        if (s.type == "shieldgenerator")
            if (const auto* n = s.Get("nickname"))
                k.shields.push_back(flhash::CreateId(*n));
    for (const auto& s : ini::Read(data + "EQUIPMENT\\weapon_equip.ini"))
        if (s.type == "munition")
            if (const auto* n = s.Get("nickname"))
                k.munitions.push_back(flhash::CreateId(*n));
    for (const auto& s : ini::Read(data + "..\\EXE\\freelancer.ini"))
        if (s.type == "data")
            for (const auto& f : s.All("ships"))
                for (const auto& sh : ini::Read(data + f))
                    if (sh.type == "ship")
                        if (const auto* n = sh.Get("nickname"))
                            k.ships.push_back(flhash::CreateId(*n));
    return k;
}

const float kDamages[] = {0.0f, 1.0f, 25.0f, 60.0f, 150.0f, 400.0f, 1e6f};

struct Answers
{
    std::vector<Copy> looks;                     // every query in a fixed order
    std::vector<std::vector<Copy>> stages;       // per ship: its stages' looks, in order
    std::vector<std::vector<float>> stageHitPts; // and their hit points
    std::vector<std::vector<std::string>> stageFuses;
};
Answers Ask(const Keys& k)
{
    Answers a;
    for (u32 s : k.shields)
        for (float d : kDamages)
            a.looks.push_back(Keep(hitlook::Shield(s, d)));
    for (u32 m : k.munitions)
        a.looks.push_back(Keep(hitlook::Impact(m)));
    for (u32 s : k.ships)
    {
        for (float d : kDamages)
            a.looks.push_back(Keep(hitlook::Hull(s, d)));
        std::vector<Copy> st;
        std::vector<float> hp;
        std::vector<std::string> fu;
        for (const auto& stage : hitlook::DamageStages(s))
        {
            hp.push_back(stage.hitPts), fu.push_back(stage.fuse);
            for (const auto* l : stage.looks)
                st.push_back(Keep(l));
            st.push_back(Copy{}); // (the stage's end)
        }
        a.stages.push_back(st), a.stageHitPts.push_back(hp), a.stageFuses.push_back(fu);
    }
    return a;
}

std::string TexKey(const hitlook::Layer& l)
{
    std::string k = l.tex;
    for (const auto& lib : l.libs)
        k += '\n', k += lib;
    return k;
}

double Ms(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
} // namespace

void Test_hitlook()
{
    // ---- not ready: every query "unknown", nothing waits (Prepare in a process without alchemy.dll starts nothing)
    hitlook::Stop();
    CHECK(!hitlook::Ready());
    CHECK(hitlook::Shield(1, 10) == nullptr);
    CHECK(hitlook::Impact(1) == nullptr);
    CHECK(hitlook::Hull(1, 10) == nullptr);
    CHECK(hitlook::DamageStages(1).empty());
    hitlook::Layer none;
    none.tex = "x";
    CHECK(hitlook::Decoded(none) == nullptr);
    if (!GetModuleHandleA("alchemy.dll"))
    {
        hitlook::Prepare();
        CHECK(!hitlook::Ready());
    }
    if (!NeedInstall("the hit looks over the test install's DATA"))
        return;
    const std::string data = g_test.install + "\\DATA\\";
    std::vector<uint8_t> dll;
    {
        std::ifstream f(g_test.install + "\\EXE\\alchemy.dll", std::ios::binary);
        dll.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    static uint32_t crc[256];
    CHECK(reticlelook::FindCrcTable(dll, crc) >= 0);
    const Keys k = ReadKeys(data);
    CHECK(k.shields.size() > 50 && k.munitions.size() > 200 && k.ships.size() > 30);

    // ---- the former way: the tables alone, each look at its first ask, each texture from its files
    auto t0 = std::chrono::steady_clock::now();
    hitlook::UseForTest(data, crc, false);
    const Answers lazy = Ask(k);
    // the textures of every layer the queries gave, the former way (each read from its libraries)
    std::vector<std::pair<std::string, hitlook::Pixels>> lazyTex;
    std::vector<hitlook::Layer> texLayers;
    {
        std::set<std::string> seen;
        auto add = [&](const Copy& c)
        {
            if (c.known)
                for (const auto& l : c.look.layers)
                    if (seen.insert(TexKey(l)).second)
                        texLayers.push_back(l);
        };
        for (const auto& c : lazy.looks)
            add(c);
        for (const auto& st : lazy.stages)
            for (const auto& c : st)
                add(c);
    }
    size_t known = 0;
    for (const auto& c : lazy.looks)
        known += c.known ? 1 : 0;
    CHECK(known > 300);
    CHECK(texLayers.size() > 20);
    const double lazyLooksMs = Ms(t0);
    t0 = std::chrono::steady_clock::now();
    for (const auto& l : texLayers)
    {
        hitlook::Pixels p;
        if (hitlook::Texture(l, p.w, p.h, p.argb))
            lazyTex.emplace_back(TexKey(l), std::move(p));
        else
            lazyTex.emplace_back(TexKey(l), hitlook::Pixels{-1, -1, {}});
    }
    const double lazyTexMs = Ms(t0);
    // ---- the worker's build (here, on this thread): the same answers, the same pixels
    t0 = std::chrono::steady_clock::now();
    hitlook::UseForTest(data, crc, true);
    const double preparedMs = Ms(t0);
    const Answers ready = Ask(k);
    CHECK(ready.looks.size() == lazy.looks.size());
    size_t lookDiff = 0;
    for (size_t i = 0; i < lazy.looks.size() && i < ready.looks.size(); ++i)
        if (!SameCopy(lazy.looks[i], ready.looks[i].known ? &ready.looks[i].look : nullptr))
            ++lookDiff;
    CHECK(lookDiff == 0);
    size_t stageDiff = 0;
    for (size_t s = 0; s < lazy.stages.size() && s < ready.stages.size(); ++s)
    {
        if (lazy.stages[s].size() != ready.stages[s].size() || lazy.stageHitPts[s] != ready.stageHitPts[s] || lazy.stageFuses[s] != ready.stageFuses[s])
        {
            ++stageDiff;
            continue;
        }
        for (size_t i = 0; i < lazy.stages[s].size(); ++i)
            if (!SameCopy(lazy.stages[s][i], ready.stages[s][i].known ? &ready.stages[s][i].look : nullptr))
                ++stageDiff;
    }
    CHECK(stageDiff == 0);
    size_t texDiff = 0, decoded = 0;
    for (size_t i = 0; i < texLayers.size(); ++i)
    {
        const hitlook::Pixels* p = hitlook::Decoded(texLayers[i]);
        const hitlook::Pixels& old = lazyTex[i].second;
        if (old.w < 0 ? p != nullptr : !(p && p->w == old.w && p->h == old.h && p->argb == old.argb))
            ++texDiff;
        decoded += p ? 1 : 0;
    }
    CHECK(texDiff == 0);
    CHECK(decoded > 20);
    // Check's own comparison (the debug verb's): every look a table names built, all equal, every texture equal
    const std::string check = hitlook::Check(100000);
    CHECK(check.find("equal=1") != std::string::npos);
    // the same pixels under several keys kept once (HDE 0.7.1: smokecard's 1024 x 1024 under 11 library lists)
    unsigned dec = 0, img = 0;
    if (const size_t at = check.find(" decoded="); at != std::string::npos)
        sscanf_s(check.c_str() + at, " decoded=%u images=%u", &dec, &img);
    CHECK(img > 0 && img < dec);
    if (g_test.verbose || check.find("equal=1") == std::string::npos)
        printf("  hitlook: %zu answers (%zu looks), %zu textures; lazy looks %.0f ms, lazy textures %.0f ms; prepared %.0f ms\n  %s\n",
               lazy.looks.size(), known, texLayers.size(), lazyLooksMs, lazyTexMs, preparedMs, check.c_str());

    // ---- the worker thread: alchemy.dll mapped (no DllMain, no imports), its name table found in the module as in the game
    hitlook::Stop();
    HMODULE alchemy = LoadLibraryExA((g_test.install + "\\EXE\\alchemy.dll").c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!alchemy || GetModuleHandleA("alchemy.dll") != alchemy)
        printf("  hitlook: alchemy.dll not mapped here (error %lu): the worker thread is not checked\n", GetLastError());
    else
    {
        // (the install's DATA: in the game ini::DataPath(""), beside Freelancer.exe)
        hitlook::Prepare(data.c_str());
        const auto start = std::chrono::steady_clock::now();
        while (!hitlook::Ready() && Ms(start) < 60000)
        {
            hitlook::Prepare(data.c_str());
            Sleep(1);
        }
        CHECK(hitlook::Ready());
        const Answers worker = Ask(k);
        size_t workerDiff = worker.looks.size() == lazy.looks.size() ? 0 : 1;
        for (size_t i = 0; i < lazy.looks.size() && i < worker.looks.size(); ++i)
            if (!SameCopy(lazy.looks[i], worker.looks[i].known ? &worker.looks[i].look : nullptr))
                ++workerDiff;
        CHECK(workerDiff == 0);
        const std::string wcheck = hitlook::Check(100000);
        CHECK(wcheck.find("equal=1") != std::string::npos);
        if (g_test.verbose)
            printf("  hitlook worker: %s\n", wcheck.c_str());
        // a stop while it runs: it ends at its next look or texture, nothing published
        hitlook::Stop();
        hitlook::Prepare(data.c_str());
        hitlook::Stop();
        CHECK(!hitlook::Ready());
        CHECK(hitlook::Shield(k.shields.front(), 10) == nullptr);
        // audit 318_: a fault in the worker's build (planted) ends that build, not the process: the take-over says so and
        // every query answers "unknown" for the session (state kNoWorker = 4), never a wait
        workerguard::g_plantForTest = "hitlook";
        hitlook::Prepare(data.c_str());
        const auto planted = std::chrono::steady_clock::now();
        while (hitlook::CostText(false).find("worker state=4") == std::string::npos && Ms(planted) < 10000)
        {
            hitlook::Prepare(data.c_str());
            Sleep(1);
        }
        workerguard::g_plantForTest = nullptr;
        CHECK(hitlook::CostText(false).find("worker state=4") != std::string::npos);
        hitlook::Prepare(data.c_str()); // (no new start after a fault)
        CHECK(!hitlook::Ready() && hitlook::Shield(k.shields.front(), 10) == nullptr && hitlook::DamageStages(k.ships.front()).empty());
        hitlook::Stop(); // (and a stop after it frees nothing of the faulted build)
        FreeLibrary(alchemy);
    }
    hitlook::Stop();
}
