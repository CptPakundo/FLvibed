// `flbench core`'s pictures held in this program's process: the one path every picture of the flight HUD takes (the Design
// place's server, serve.cpp; `flbench sheet`, sheet.cpp). The library in use runs the command's own code (core_api.h h2Held,
// h2core.cpp Held): the same options, files, exit codes and bytes as the command a person types, with no process started a
// picture - the install's type, houses and models stay read between pictures, a saved source is the library the server
// reloaded (hot.cpp). Its words come back as text, the reason last as the command prints it.
// Also the Design place's and the sheet's arch states: which fixture model stands behind and which timeline runs.
// (bench-only)
#pragma once
#include "core/core_api.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace benchh2
{
int Held(const std::vector<std::string>& args, std::string& said); // (core\core_proxy.cpp: the library's h2Held)
}

namespace benchcorerun
{
// A state of the arch: the model under it (tests\unit\fixtures\hud2core\<model>.txt), its timeline (tools\bench\timelines\
// <timeline>.tsv, h2timeline.h; null: the model as it is), when the event comes and when the sheet's still is taken.
struct ArchState
{
    const char* name;
    const char* model;
    const char* timeline;
    double event, at;
    const char* label;
    const char* what;
};
constexpr ArchState kArchStates[] = {
    {"calm", "calm", nullptr, 0, 0, "calm", "calm flight, nothing happening"},
    {"underfire", "fight", "core_arch_underfire", 2.0, 2.9, "under fire", "a burst of ten hits on the shield, 0.06 s after the seventh"},
    {"battery", "fight", "core_arch_battery", 1.0, 1.3, "battery", "a shield battery's supercharge 0.3 s after its use"},
    {"break", "fight", "core_arch_break", 2.0, 2.3, "break", "the shield's break 0.3 s after it"},
    {"sweep", "calm", "core_arch_sweep", 0.3, 1.1, "sweep", "the shield draining from 100 % to 16 %, near half way"}};
inline const ArchState* ArchStateOf(const std::string& n)
{
    for (const ArchState& s : kArchStates)
        if (n == s.name)
            return &s;
    return nullptr;
}
inline std::string ArchStateNames()
{
    std::string o;
    for (const ArchState& s : kArchStates)
        o += (o.empty() ? "" : ",") + std::string(s.name);
    return o;
}
inline std::string ModelFile(const std::string& root, const std::string& name) { return root + "tests\\unit\\fixtures\\hud2core\\" + name + ".txt"; }
inline std::string TimelineFile(const std::string& root, const ArchState& s) { return root + "tools\\bench\\timelines\\" + s.timeline + ".tsv"; }

// `flbench core <args>` run to its end in this process; its exit code, what the command would print in `said`. `--tune
// <id>=<value>` (the arch's live constants, as the command's own --tune) holds for this run only: every constant back to its
// written value after it, however the run ends (all of them, not only this run's: outside a request every constant stands
// at its written value - serve.cpp's knobs and edit.cpp's Keep reset all the same way - so all is that rule, and a constant
// another path left set is put right too). The constants are the process's, so one run at a time: its callers draw from
// one thread (serve.cpp's request loop, ServeMain; sheet.cpp's cells in turn), and a second run entered while one is going
// is refused (exit 1), not drawn - or, `waitMs` above 0, waits for the one going on the run's own lock (DrawLock) that long
// at most, then is refused all the same (placeset.cpp's reads of the layout beside a picture). `root`: the FLvibed folder
// (the constants' names).
inline std::timed_mutex& DrawLock() // (the one lock of the held runs: held for a run's whole length)
{
    static std::timed_mutex lock;
    return lock;
}
inline int Run(const std::string& root, const std::vector<std::string>& args, std::string& said, int waitMs = 0)
{
    said.clear();
    std::unique_lock<std::timed_mutex> held(DrawLock(), std::defer_lock);
    if (waitMs > 0 ? !held.try_lock_for(std::chrono::milliseconds(waitMs)) : !held.try_lock())
        return said = waitMs > 0 ? "flbench core: a held picture still being drawn after " + std::to_string(waitMs) + " ms (one at a time: core_run.h Run)\n"
                                 : "flbench core: a held picture is being drawn already (one at a time: core_run.h Run)\n",
               1;
    struct Done // (on every way out, an exception's too; before the lock is let go)
    {
        bool tuned = false;
        ~Done()
        {
            if (tuned)
                benchcore::ResetTunes();
        }
    } done;
    std::vector<std::string> rest;
    int code = 0;
    for (size_t i = 0; i < args.size() && code == 0; ++i)
    {
        if (args[i] != "--tune")
        {
            rest.push_back(args[i]);
            continue;
        }
        const std::string kv = i + 1 < args.size() ? args[++i] : "";
        const size_t eq = kv.find('=');
        char* end = nullptr;
        const double v = eq == std::string::npos ? 0 : strtod(kv.c_str() + eq + 1, &end);
        std::string why;
        if (eq == std::string::npos || !end || *end || end == kv.c_str() + eq + 1)
            said = "flbench core: --tune <id>=<number> (flbench tune-names lists the ids), not '" + kv + "'\n", code = 1;
        else if (!benchcore::SetTune(root, kv.substr(0, eq), static_cast<float>(v), why))
            said = "flbench core: --tune " + why + "\n", code = 1;
        done.tuned = true;
    }
    if (code == 0)
        code = benchh2::Held(rest, said);
    return code;
}

// The lines of core's output that say why it ended (its own `flbench...` lines; the last one first when there are several)
inline std::string Why(const std::string& said)
{
    std::string last;
    std::istringstream in(said);
    for (std::string l; std::getline(in, l);)
    {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' '))
            l.pop_back();
        if (l.compare(0, 7, "flbench") == 0 && l.compare(0, 20, "flbench core: model ") != 0)
            last = l;
    }
    return last.empty() ? "no reason given" : last;
}
} // namespace benchcorerun
