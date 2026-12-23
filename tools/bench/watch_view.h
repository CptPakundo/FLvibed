// FLvibed design bench - the window's view of the transition watcher's and the silent engine's runs (audit 344_ 2.3, unit 3 of the
// HUD Bench window): each run's transitions (and the whole walk) as sequences on the time strip. The run is judged again from its
// trace by the same judge as `flbench watch` (watch.cpp), with nothing written into it; where the judged findings and the run's own
// findings.tsv differ, the view says so. The pictures are the run's own: its grabbed frames, or, when they are deleted, the halves of
// the sheets its judge wrote (the flagged frame, the settled one). serve.cpp answers /api/seqs, /api/seq and /api/seqimg with these.
#pragma once
#include <string>
#include <vector>

namespace benchwatch
{
// one run's own findings as its judge wrote them (findings.tsv: transition, rule, control path), for Review (review.cpp): no trace
// read, so the list of every run stays fast
struct RunKeys
{
    std::string rel; // research\experience\bench\watch\... or ...\engine\...
    bool engine = false;
    long long time = 0;
    size_t frames = 0, transitions = 0;
    struct Key
    {
        std::string tag, rule, path;
        int frames = 0;
    };
    std::vector<Key> keys;
};
std::vector<RunKeys> RunKeysList(const std::string& root);
// the runs under research\experience\bench\watch and ...\engine: one JSON object a transition and one for the whole walk
// ("rel": "watch|<run>|<tag or *>"), comma-separated (no brackets: serve.cpp's list adds them)
std::string ViewList(const std::string& root);
// one transition (tag) or the whole walk ("*") of a run as the time strip's report: the findings with their frames and places, the
// rules judged, the notes, how the run was made and whether the runs beside it agree, and each frame's time, marks and picture
std::string ViewJson(const std::string& root, const std::string& runRel, const std::string& tag, std::string& err);
// frame k's picture of that sequence, as PNG bytes (a sheet's whole PNG: the report's "crop" says which part is the frame)
bool ViewPicture(const std::string& root, const std::string& runRel, const std::string& tag, int k, std::string& png, std::string& err);
} // namespace benchwatch
