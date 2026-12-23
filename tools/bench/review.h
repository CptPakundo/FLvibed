// FLvibed design bench - Review (audit 344_ 2.4, unit 6 of the HUD Bench window): every run of checks, by an agent from the
// command line or by the maintainer in the window, listed with no hand step. A run is either a watcher's or the silent engine's run
// (found where it wrote its trace, watch_view.h) or one small result file in research\experience\bench\results\ (any run writes
// one: `flbench sweep`, `flbench looks`, an agent's own script; the format below). Its findings are folded into things to look
// at (tools\bench\folds.tsv); a thing is decided when it is accepted as known with a reason (tools\bench\known.tsv, the
// baseline of findings), a changed look when it is kept or put back. A run waits for you while it is the newest of its kind
// and a thing of it is undecided. serve.cpp answers /api/review, /api/reviewrun and /api/accept with these; `flbench review
// --json` prints the same list.
//
// A result file (<name>.result.tsv, tab-separated, one fact a line; unknown lines are skipped):
//   what     <the run in plain words>          kind   <sweep | looks | any word>      run  <the run's own name>
//   time     <seconds since 1970>              much   <how much it checked, in words> result <the result in words>
//   ok       1 | 0
//   finding  <rule> <control path> <where (a moment, a transition)> <frames>
//   look     <recorded state rel> <pixels that differ>           (a kept look that draws differently now: flbench looks)
#pragma once
#include <string>
#include <vector>

namespace benchreview
{
struct Result
{
    std::string what, kind, run, much, result;
    long long time = 0;
    bool ok = true;
    struct Finding
    {
        std::string rule, path, where;
        int frames = 1;
    };
    std::vector<Finding> findings;
    struct Look
    {
        std::string rec;
        long long pixels = 0;
    };
    std::vector<Look> looks;
};
// research\experience\bench\results\ (made when missing)
std::string ResultsDir(const std::string& root);
// write one run's result file <kind>_<yyyymmdd_hhmmss>.result.tsv; the file's name (its id) back
bool WriteResult(const std::string& root, const Result& r, std::string& name, std::string& err);
// the list: {"ok", "waiting": n, "runs": [...]} newest first
std::string ListJson(const std::string& root);
// one run's things to look at (id: a watcher's run folder, or a result file's name)
std::string RunJson(const std::string& root, const std::string& id, std::string& err);
// accept a thing (a fold) as known with a reason, or undo it (known.tsv)
std::string Accept(const std::string& root, const std::string& fold, const std::string& reason, bool undo, std::string& err);
// a changed look decided: "kept" or "put back" (written beside the run's result file: <name>.decided.tsv)
std::string DecideLook(const std::string& root, const std::string& id, const std::string& rec, const std::string& how, std::string& err);
} // namespace benchreview
