// The split detector's real rules (modules\speedrun\src\split_rules.h) under test (audit 164_ bundle 11 idea 3).
// Test_livesplit_rules: the mode observations, the objective step's result fallback, LiveSplit's command choices (no data).
// Test_livesplit_replay: the newest full PASS log of each of the 14 legs (tests\unit\fixtures\splits_replay\<leg>.tsv, made by
// its make_fixtures.py from research\experience\legs\<run>\FLController.log; private, export-ignored: the published set
// skips) replayed frame by frame as livesplit.cpp's Update feeds the rules - the mode change, the mission's result, the
// checkpoint save, the objective step, then the kills - from a speedrun session placed at the leg's start (as the debug
// `livesplit cp <n>`). Asserted: the checkpoints come in story order, never twice, none outside their leg; and line for
// line today's behaviour (expected.tsv): which checkpoints are reached, how and when (beside the time tools\research\splits.py
// our_splits gives on the same log, the offline matcher the rules mirror), and the exact command list LiveSplit would
// get. Printed: how many of the 193 are reached, how many at the offline time, and the rows not reached. On 17 Nov 2026
// that was 179 of 193 (audit 193_: an objective replaced in the same frame stalled the detector at a land / success row);
// since audit 202_ (every step read, the skip rule kept to obj / kill rows) 193 of 193, all at the offline time.
// Replay limits: the logs carry each SetMissionObjectives call and each change the client copy's reread made (both move
// ObjectiveNow's sequence, and each is one ObjectiveSince step), not the frames the live poll sees, so the events of one
// millisecond are taken as one frame (its steps fed in order, as ObjectiveSince gives them); a marked solar's kill comes from its target-destroyed event (live: the mark gone
// from space::Contacts, polled every 0.5 s), counted at the first frame in space from then on.
#include "../../modules/speedrun/src/split_rules.h"

#include "test.h"

#include <cstdlib>
#include <set>

namespace
{
using namespace checkpoints;

struct Hit
{
    int index;
    std::string how;
    long long ms; // the frame's time, ms from the run's t0
};

struct ReplaySink
{
    std::vector<Hit> hits;
    std::vector<std::string> commands;
    long long ms = 0;
    static constexpr long long kBase = 10000000; // ticks are unsigned: the fixture's ms (from -t0) shifted
    void Split(int index, const char* how)
    {
        hits.push_back({index, how, ms});
        commands.push_back(splitrules::kSplitCommand);
    }
    unsigned long long Now() const { return static_cast<unsigned long long>(ms + kBase); }
};

struct Ev
{
    long long ms;
    std::string kind, a, b;
};

std::vector<std::string> Fields(const std::string& line, char sep)
{
    std::vector<std::string> out;
    size_t s = 0;
    for (;;)
    {
        const size_t e = line.find(sep, s);
        out.push_back(line.substr(s, e == std::string::npos ? std::string::npos : e - s));
        if (e == std::string::npos)
            return out;
        s = e + 1;
    }
}

int FirstRow(const std::string& leg)
{
    for (int i = 0; i < kCount; ++i)
        if (leg == kRows[i].leg)
            return i;
    return -1;
}

// One leg's replay: the hits and commands of a speedrun session placed at the leg's start.
void Replay(const std::vector<Ev>& ev, int first, ReplaySink& sink)
{
    splitrules::Detector d;
    d.cp = first - 1;
    std::string mode = "menu";
    unsigned long long lastClear = 0;
    std::set<std::string> killed;
    int pendingKills = 0;
    if (const char* c = splitrules::NewGameCommand(true))
        sink.commands.push_back(c);
    for (size_t i = 0; i < ev.size();)
    {
        // one frame: the events of one millisecond
        size_t j = i;
        while (j < ev.size() && ev[j].ms == ev[i].ms)
            ++j;
        sink.ms = ev[i].ms;
        std::string newMode = mode;
        int results = 0, saves = 0;
        char resultType = 0;
        u32 saveIds = 0;
        std::vector<u32> steps; // every objective step of the frame, in order (ObjectiveSince)
        for (size_t k = i; k < j; ++k)
        {
            const Ev& e = ev[k];
            if (e.kind == "mode")
                newMode = e.b;
            else if (e.kind == "result")
                ++results, resultType = e.a.empty() ? 0 : e.a[0];
            else if (e.kind == "save")
                ++saves, saveIds = static_cast<u32>(strtoul(e.a.c_str(), nullptr, 10));
            else if (e.kind == "obj" || e.kind == "reread")
                steps.push_back(static_cast<u32>(strtoul(e.a.c_str(), nullptr, 10)));
            else if (e.kind == "kill" && killed.insert(e.a).second)
                ++pendingKills;
        }
        // livesplit.cpp Update's order: the game-time command, then the detector (mode, result, save, objective, kills)
        if (const char* c = splitrules::GameTimeCommand(mode, newMode, true))
            sink.commands.push_back(c);
        if (newMode != mode)
        {
            Kind kinds[2];
            const int n = splitrules::ModeEvents(mode, newMode, kinds);
            for (int k = 0; k < n; ++k)
                splitrules::Event(d, kinds[k], 0,
                                  kinds[k] == Land ? "land" : kinds[k] == Launch ? "launch" : kinds[k] == Cutscene ? "cutscene" : "control",
                                  sink);
        }
        if (results && resultType == 'S')
            splitrules::Event(d, Success, 0, "success", sink);
        if (saves)
            splitrules::Event(d, Save, saveIds, "save", sink);
        if (!steps.empty())
            splitrules::Objectives(d, steps.data(), static_cast<int>(steps.size()), true, sink.Now(), lastClear, sink);
        if (newMode == "space" || newMode == "space-ui")
            for (; pendingKills > 0; --pendingKills)
                splitrules::Event(d, Kill, 0, "kill", sink);
        mode = newMode;
        i = j;
    }
}

const char* const kLegs[] = {"M01a", "M01b", "M02", "M03", "M04", "M05", "M06", "M07", "M08", "M09", "M10", "M11", "M12", "M13"};

// "starttimer unpausegametime split split ..." -> "starttimer unpausegametime split*2 ..." (runs folded)
std::string Fold(const std::vector<std::string>& cmds)
{
    std::string out;
    for (size_t i = 0; i < cmds.size();)
    {
        size_t j = i;
        while (j < cmds.size() && cmds[j] == cmds[i])
            ++j;
        out += (out.empty() ? "" : " ") + cmds[i] + (j - i > 1 ? "*" + std::to_string(j - i) : "");
        i = j;
    }
    return out;
}
} // namespace

void Test_livesplit_rules()
{
    Kind k[2];
    // the mode kinds: a launch is launch + control; a landing; a space scene; the menu's own changes are nothing
    CHECK(splitrules::ModeEvents("docked", "space", k) == 2 && k[0] == Launch && k[1] == Control);
    CHECK(splitrules::ModeEvents("space", "docked", k) == 1 && k[0] == Land);
    CHECK(splitrules::ModeEvents("space", "cutscene", k) == 1 && k[0] == Cutscene);
    CHECK(splitrules::ModeEvents("cutscene", "space-ui", k) == 1 && k[0] == Control);
    CHECK(splitrules::ModeEvents("menu", "docked", k) == 0);
    CHECK(splitrules::ModeEvents("docked", "menu", k) == 0);
    CHECK(splitrules::ModeEvents("space", "space-ui", k) == 0);
    CHECK(splitrules::ModeEvents("space", "space", k) == 0);
    // the commands
    CHECK(std::string(splitrules::NewGameCommand(true)) == "starttimer" && !splitrules::NewGameCommand(false));
    CHECK(std::string(splitrules::GameTimeCommand("space", "menu", true)) == "pausegametime");
    CHECK(std::string(splitrules::GameTimeCommand("menu", "docked", true)) == "unpausegametime");
    CHECK(!splitrules::GameTimeCommand("menu", "docked", false) && !splitrules::GameTimeCommand("space", "docked", true));
    CHECK(std::string(splitrules::SessionEndCommand(true, true)) == "reset");
    CHECK(!splitrules::SessionEndCommand(true, false) && !splitrules::SessionEndCommand(false, true));

    // the older host's result: two clears in one poll, or 50 ms apart, are the mission's success; one clear is not
    {
        const int end = FirstRow("M01a") + 8; // M01a.end, a success row
        CHECK(end >= 0 && kRows[end].kind == Success);
        ReplaySink s;
        splitrules::Detector d;
        d.cp = end - 1;
        unsigned long long last = 0;
        s.ms = 1000;
        splitrules::Objective(d, 0, 1, false, s.Now(), last, s);
        CHECK(s.hits.empty() && last == s.Now());
        s.ms = 1200; // 200 ms later: a second single clear only re-arms
        splitrules::Objective(d, 0, 1, false, s.Now(), last, s);
        CHECK(s.hits.empty());
        s.ms = 1230;
        splitrules::Objective(d, 0, 1, false, s.Now(), last, s);
        CHECK(s.hits.size() == 1 && s.hits[0].index == end && last == 0);
        // with the host's result a clear decides nothing
        splitrules::Detector d2;
        d2.cp = end - 1;
        ReplaySink s2;
        splitrules::Objective(d2, 0, 2, true, s2.Now(), last, s2);
        CHECK(s2.hits.empty() && d2.cp == end - 1);
    }
    // every step of a frame is seen (audit 202_): M04.hunters' 22670 replaced by 21660 in one frame still splits
    {
        int h = -1;
        for (int i = FirstRow("M04"); i >= 0 && i < kCount && h < 0; ++i)
            if (std::string(kRows[i].cp) == "M04.hunters")
                h = i;
        CHECK(h > 0 && kRows[h].kind == Obj && kRows[h].value == 22670);
        ReplaySink s;
        splitrules::Detector d;
        d.cp = h - 1;
        unsigned long long last = 0;
        const u32 frame[2] = {22670, splitrules::kAwaitingObjective};
        splitrules::Objectives(d, frame, 2, true, s.Now(), last, s);
        CHECK(s.hits.size() == 1 && d.cp == h);
        // the older host's result: two clears in one frame
        const int end = FirstRow("M01a") + 8;
        splitrules::Detector e;
        e.cp = end - 1;
        ReplaySink t;
        t.ms = 5000;
        const u32 clears[2] = {0, 0};
        splitrules::Objectives(e, clears, 2, false, t.Now(), last, t);
        CHECK(t.hits.size() == 1 && t.hits[0].index == end);
    }
    // the skip rule on M01a's rows: wing (21830) missed, wingdown's 21840 shows -> wing skipped, wingdown
    {
        const int a = FirstRow("M01a");
        ReplaySink s;
        splitrules::Detector d;
        d.cp = a; // after M01a.control
        unsigned long long last = 0;
        s.ms = 100000;
        splitrules::Objective(d, 21840, 1, true, s.Now(), last, s);
        CHECK(s.hits.size() == 2 && s.hits[0].index == a + 1 && s.hits[0].how == "skipped" && s.hits[1].index == a + 2);
        s.ms = 110000;
        splitrules::Objective(d, 21845, 1, true, s.Now(), last, s); // brandt before lane1: lane1 skipped
        CHECK(s.hits.size() == 4 && s.hits[2].how == "skipped" && s.hits[3].index == a + 4);
        CHECK(d.cp == a + 4);
        splitrules::Detector e;
        e.cp = a + 2; // after wingdown: lane1 (21875) next, then brandt (21845)
        ReplaySink t;
        t.ms = 200000;
        splitrules::Objective(e, 21845, 1, true, t.Now(), last, t); // brandt first (not lane1): lane1 skipped
        CHECK(t.hits.size() == 2);
        splitrules::Detector f;
        f.cp = a + 3; // after lane1: brandt next, then ambush (21860)
        ReplaySink u;
        u.ms = 300000;
        splitrules::Objective(f, 21860, 1, true, u.Now(), last, u); // ambush's objective before brandt's
        CHECK(u.hits.size() == 2 && u.hits[0].how == "skipped"); // (within three rows: brandt skipped, ambush reached)
        splitrules::Detector g;
        g.cp = a; // after control: a lane2 objective (21855) is 7 rows on, past the three-row reach: nothing
        ReplaySink v;
        splitrules::Objective(g, 21855, 1, true, v.Now(), last, v);
        CHECK(v.hits.empty() && g.cp == a);
        // a control row is never skipped (audit 202_): wing's objective before the HUD returns waits for control, then
        // counts at control's time by LOOKBACK
        CHECK(kRows[a].kind == Control);
        splitrules::Detector h;
        h.cp = a - 1;
        ReplaySink w;
        w.ms = 400000;
        splitrules::Objective(h, 21830, 1, true, w.Now(), last, w);
        CHECK(w.hits.empty() && h.cp == a - 1);
        w.ms = 400500;
        splitrules::Event(h, Control, 0, "control", w);
        CHECK(w.hits.size() == 2 && w.hits[0].index == a && w.hits[0].how == "control" && w.hits[1].index == a + 1 &&
              w.hits[1].how == "lookback" && w.hits[1].ms == 400500);
    }
    // kills per leg: M12's kill:1..3 rows count kills since the leg's first row; a new leg starts them again
    {
        const int g1 = FirstRow("M12") + 2;
        CHECK(kRows[g1].kind == Kill && kRows[g1].value == 1);
        ReplaySink s;
        splitrules::Detector d;
        d.cp = g1 - 1;
        d.legKills = 0;
        splitrules::Event(d, Kill, 0, "kill", s);
        CHECK(s.hits.size() == 1 && s.hits[0].index == g1 && d.legKills == 1);
        splitrules::Event(d, Kill, 0, "kill", s);
        CHECK(s.hits.size() == 2 && s.hits[1].index == g1 + 1);
    }
}

void Test_livesplit_replay()
{
    const std::string dir = g_test.fixtures + "\\splits_replay";
    if (!NeedPrivateFixture(dir + "\\expected.tsv", "the split detector's replay of the 14 legs' logs"))
        return;
    // expected.tsv (today's behaviour; its header names what differs from the offline matcher and why):
    // "<leg>\tsplit\t<cp>\t<how>\t<live s>\t<offline s>" per checkpoint reached, "<leg>\tcommands\t<folded list>".
    // FLVIBED_SPLITS_WRITE=<file>: the replay's own lines are written there (to review, then to replace expected.tsv).
    std::vector<std::string> want, got;
    for (const std::string& line : ReadLines(dir + "\\expected.tsv"))
        if (!line.empty() && line[0] != '#')
            want.push_back(line);
    std::vector<int> seen(kCount, 0);
    int total = 0, atOffline = 0;
    std::string missed;
    for (const char* leg : kLegs)
    {
        const std::string path = dir + "\\" + leg + ".tsv";
        std::vector<Ev> ev;
        std::vector<std::pair<std::string, double>> offline; // (cp, seconds from t0; < 0 none)
        for (const std::string& line : ReadLines(path))
        {
            if (line.rfind("# offline ", 0) == 0)
            {
                const std::vector<std::string> f = Fields(line, ' ');
                if (f.size() == 4)
                    offline.push_back({f[2], f[3] == "-" ? -1.0 : atof(f[3].c_str())});
                continue;
            }
            if (line.empty() || line[0] == '#')
                continue;
            const std::vector<std::string> f = Fields(line, '\t');
            if (f.size() >= 3)
                ev.push_back({atoll(f[0].c_str()), f[1], f[2], f.size() > 3 ? f[3] : ""});
        }
        CHECK(!ev.empty());
        const int first = FirstRow(leg);
        int last = first;
        while (last + 1 < kCount && std::string(kRows[last + 1].leg) == leg)
            ++last;
        ReplaySink sink;
        Replay(ev, first, sink);

        // the rules' invariants: in story order, never twice, none outside the leg
        CHECK(offline.size() == static_cast<size_t>(last - first + 1));
        int prev = first - 1;
        for (const Hit& h : sink.hits)
        {
            CHECK(h.index > prev && h.index >= first && h.index <= last);
            prev = h.index;
            if (h.index < 0 || h.index >= kCount)
                continue;
            ++seen[h.index];
            const int k = h.index - first;
            const double off = k >= 0 && k < static_cast<int>(offline.size()) ? offline[k].second : -1.0;
            if (k >= 0 && k < static_cast<int>(offline.size()))
                CHECK(offline[k].first == kRows[h.index].cp);
            atOffline += off >= 0 && std::fabs(h.ms / 1000.0 - off) <= 0.0015;
            char line[160];
            sprintf_s(line, "%s\tsplit\t%s\t%s\t%.3f\t%.3f", leg, kRows[h.index].cp, h.how.c_str(), h.ms / 1000.0, off);
            got.push_back(line);
        }
        got.push_back(std::string(leg) + "\tcommands\t" + Fold(sink.commands));
        total += static_cast<int>(sink.hits.size());
        for (int i = first; i <= last; ++i)
            if (!seen[i])
                missed += std::string(missed.empty() ? "" : " ") + kRows[i].cp;
    }
    // today's splits, how and when each came, and LiveSplit's commands: line for line
    bool same = want.size() == got.size();
    for (size_t i = 0; same && i < want.size(); ++i)
        same = want[i] == got[i];
    CHECK(same);
    for (size_t i = 0; !same && i < got.size(); ++i)
        if (i >= want.size() || want[i] != got[i])
        {
            fprintf(stderr, "livesplit_replay: line %u differs: got \"%s\", expected \"%s\"\n", static_cast<unsigned>(i + 1),
                    got[i].c_str(), i < want.size() ? want[i].c_str() : "(none)");
            break;
        }
    if (const char* w = getenv("FLVIBED_SPLITS_WRITE"); w && *w)
    {
        std::string text;
        for (const std::string& l : got)
            text += l + "\n";
        WriteTextFile(w, text);
    }
    bool once = true;
    for (int i = 0; i < kCount; ++i)
        once = once && seen[i] <= 1;
    CHECK(once);
    // (the count is today's: the rows the replay does not reach are named in expected.tsv's header and below)
    printf("  livesplit_replay: %d of %d checkpoints reached over the 14 legs, %d at the offline matcher's time; not reached: %s\n",
           total, static_cast<int>(kCount), atOffline, missed.empty() ? "none" : missed.c_str());
}
