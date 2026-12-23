// FLvibed design bench - `flbench agree` (agree.h): the made set held against the game's records, state by state.
// Exit: 0 every state agrees but for the volatile members and the known gaps, every picture the same; 4 a state differs
// beyond them (or a picture does); 1 bad arguments, a file not read or not written; 2 cannot judge (no records, no made
// set, or a case on one side only).
#include "agree.h"
#include "replay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <set>

namespace benchagree
{
namespace
{
void Walk(const hud2state::Json& j, const std::string& path, std::map<std::string, std::string>& out)
{
    using J = hud2state::Json;
    switch (j.kind)
    {
    case J::Object:
        if (j.members.empty())
            out[path] = "{}";
        for (const auto& m : j.members)
            Walk(m.second, path.empty() ? m.first : path + "." + m.first, out);
        break;
    case J::Array:
        if (j.items.empty())
            out[path] = "[]";
        for (size_t i = 0; i < j.items.size(); ++i)
            Walk(j.items[i], path + "[" + std::to_string(i) + "]", out);
        break;
    case J::String: out[path] = "\"" + j.text + "\""; break;
    case J::Null: out[path] = "null"; break;
    default: out[path] = j.text; break;
    }
}
std::vector<std::string> Parts(const std::string& path)
{
    std::vector<std::string> c;
    std::string cur;
    bool inIndex = false;
    for (char ch : path)
    {
        if (ch == '[')
            inIndex = true;
        else if (ch == ']')
            inIndex = false;
        else if (inIndex)
            continue;
        else if (ch == '.')
            c.push_back(cur), cur.clear();
        else
            cur += ch;
    }
    c.push_back(cur);
    return c;
}
bool Under(const std::string& path, const std::string& top)
{
    return path.compare(0, top.size(), top) == 0 && (path.size() == top.size() || path[top.size()] == '.' || path[top.size()] == '[');
}
bool ReadFile(const std::string& path, std::string& out)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[65536];
    out.clear();
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        out.append(buf, n);
    fclose(f);
    return true;
}
// every *.flstate.json under `folder`, as paths relative to it
void Records(const std::string& folder, const std::string& rel, std::vector<std::string>& out)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((folder + (rel.empty() ? "" : "\\" + rel) + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::string> dirs;
    do
    {
        const std::string n = fd.cFileName, r = rel.empty() ? n : rel + "\\" + n;
        if (n == "." || n == "..")
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            dirs.push_back(r);
        else if (n.size() > 13 && n.compare(n.size() - 13, 13, ".flstate.json") == 0)
            out.push_back(r);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (const std::string& d : dirs)
        Records(folder, d, out);
}
std::string Arg(int argc, char** argv, const char* name, const std::string& def = "")
{
    for (int i = 2; i + 1 < argc; ++i)
        if (!strcmp(argv[i], name))
            return argv[i + 1];
    return def;
}
std::string Short(const std::string& v) { return v.size() > 60 ? v.substr(0, 57) + "..." : v; }
// "<WxH>\<case>_<WxH>_f<k>.flstate.json" -> the state "<case> <WxH>" (its frames together) and its case's form
std::string StateOf(const std::string& rel, bool& kbm)
{
    std::string n = rel.substr(rel.find_last_of('\\') + 1);
    n = n.substr(0, n.size() - 13);
    const size_t f = n.rfind("_f");
    const std::string noFrame = f == std::string::npos ? n : n.substr(0, f);
    const size_t s = noFrame.rfind('_');
    kbm = noFrame.rfind("kbm_", 0) == 0;
    return s == std::string::npos ? noFrame : noFrame.substr(0, s) + " " + noFrame.substr(s + 1);
}
} // namespace

bool Flatten(const std::string& json, std::map<std::string, std::string>& out, std::string& error)
{
    out.clear();
    hud2state::Json root;
    hud2state::JsonParser p{json};
    if (!p.Value(root) || root.kind != hud2state::Json::Object)
        return error = "not a JSON object: " + p.err, false;
    Walk(root, "", out);
    return true;
}

std::string InputOf(const std::string& path)
{
    const std::vector<std::string> c = Parts(path);
    size_t n = 3, at = 0;
    if (c.size() > 1 && c[0] == "render" && c[1] == "st")
        ++n, ++at; // (the state Draw took: as frame_state, one deeper)
    if (c.size() > at + 1 && (c[at + 1] == "parts" || (c[at + 1] == "subs" && c.size() > at + 2 && c[at + 2] == "rec")))
        ++n; // (the settings: frame_in.parts.opt.hud_scale; the subtitles' record: its counter apart from its panels)
    std::string o;
    for (size_t i = 0; i < c.size() && i < n; ++i)
        o += (i ? "." : "") + c[i];
    return o;
}

bool Volatile(const std::string& input)
{
    return input == "build" || input == "frame" || input == "frame_in.dt" || Under(input, "update.tape") || Under(input, "render.tape") ||
           input == "frame_in.subs.frame" || input == "frame_in.subs.rec.frame"; // (the bus's and the subtitles' frame counters)
}

std::string KindOf(const std::string& path)
{
    if (Volatile(InputOf(path)))
        return "volatile";
    if (Under(path, "frame_in") || Under(path, "draw_in") || Under(path, "frame_state.m") || path == "frame_state.sim" ||
        path == "frame_state.sim_comm" || path == "update.phase")
        return "input";
    if (Under(path, "under") && !Under(path, "under.view_back"))
        return "input";
    for (const char* r : {"render.drawn", "render.sw", "render.sh", "render.ask_px", "render.draw_px", "render.icons_ready",
                          "render.kit_extra", "render.look_print"})
        if (path == r)
            return "input";
    return "carried";
}

std::string GapOf(const std::string& path, bool kbm)
{
    if (Under(path, "update.tape") || Under(path, "render.tape") || path == "frame_in.dt")
        return "tape";
    if (Under(path, "frame_in.reticle") || Under(path, "frame_in.threat") || path == "render.look_print")
        return "ship";
    const std::vector<std::string> c = Parts(path);
    if (kbm && !c.empty() && c.back() == "key")
        return "keys";
    // the run's history: what the frames before left (the made session runs the recorder's order on one state at its
    // period, madeset.h; the game's frames, periods and live ship's panels its own): the wake and its fades (the lingers'
    // timing edges: ud_run1 kbm_travel at 1280x800, the second records at 3840x2160), the breaths' quiet and phase and the beat
    // the alert cards and the effects glow on (hud2_parts.cpp: the worst breath's, else beat_own's; they run on through
    // every case of the game's run), the shield blink's last start, the prompts' hold, the alert's side and eased place, the
    // eased panels (a form's first case: the live ship's, held by the hysteresis), the target form's place
    std::string s = path;
    if (Under(s, "render.st"))
        s = "frame_state" + s.substr(9);
    for (const char* h : {"frame_state.wake", "frame_state.wake_shown", "frame_state.prompt_show", "frame_state.nav_ease",
                          "frame_state.panel_ease", "frame_state.m.alert_side", "frame_state.m.alert_y_now", "frame_state.f.ring",
                          "frame_state.f.ship", "frame_state.f.loadout", "frame_state.f.nav", "frame_state.f.context",
                          "frame_state.f.wake_hints", "frame_state.parts.form_id", "frame_state.parts.form_side",
                          "frame_state.parts.beat", "frame_state.m.fx", "frame_state.parts.bl_shield.since"})
        if (Under(s, h))
            return "history";
    if (Under(s, "frame_state.parts") && c.size() > 2 && (c[c.size() - 2].rfind("br_", 0) == 0 || c[c.size() - 2] == "beat_own"))
        return "history";
    // the case's age at its record: the game recorded each case about 1.74 s into it (bench_record.ps1 SettleSec 1.5 and its
    // round trips), a made case at that age (madeset.h kRecordedAgeS) but within a frame or two of the game's own, which
    // varied by case (1.64-1.93 s): what runs on the case's own clock - the shield-down blink and the shield word's phase,
    // the target form's ages
    for (const char* h : {"frame_state.parts.down_phase", "frame_state.parts.word_phase"})
        if (s == h || Under(s, h))
            return "age";
    if (Under(s, "frame_state.parts.form") && !c.empty() && c.back().size() > 4 && c.back().compare(c.back().size() - 4, 4, "_age") == 0)
        return "age";
    if (s == "frame_state.parts.form.age")
        return "age";
    if (Under(s, "frame_state.parts.form"))
        return "history";
    return "";
}

const char* const kMadeByData[] = {"frame_state.m.ship_name", "frame_state.m.ship_class", "frame_state.m.where",
                                   "frame_state.m.torpedo_btn"};

bool Alike(const std::string& a, const std::string& b)
{
    if (a == b)
        return true;
    char *ea = nullptr, *eb = nullptr;
    const double x = strtod(a.c_str(), &ea), y = strtod(b.c_str(), &eb);
    if (a.empty() || b.empty() || !ea || *ea || !eb || *eb)
        return false;
    return std::fabs(x - y) <= 1e-4 * (std::max)({1.0, std::fabs(x), std::fabs(y)});
}

bool Compare(const std::string& madeText, const std::string& recordedText, StateAgree& out, std::string& error)
{
    out = StateAgree();
    auto made = std::make_unique<hud2state::StateDoc>(), rec = std::make_unique<hud2state::StateDoc>();
    std::vector<hud2state::RetiredMember> retired;
    std::string err;
    if (!hud2state::Read(madeText, *made, &err))
        return error = "the made record does not read: " + err, false;
    if (!hud2state::Read(recordedText, *rec, &err, &retired, &out.notRecorded))
        return error = "the game's record does not read: " + err, false;
    std::map<std::string, std::string> a, b;
    if (!Flatten(hud2state::Write(*made), a, err) || !Flatten(hud2state::Write(*rec), b, err))
        return error = "a record written again does not read: " + err, false;
    auto skipped = [&](const std::string& path) {
        // identity and the outputs (the list: compared as a picture), and what the game's record does not hold
        if (path == "schema" || path == "privacy" || path == "state" || Under(path, "list"))
            return true;
        for (const std::string& m : out.notRecorded)
            if (Under(path, m))
                return true;
        return false;
    };
    // an array's item behind its count on both sides (the model's `n_<name>` beside `<name>`: ctx / n_ctx, threats /
    // n_threats): an earlier state's, compared and listed apart (`behind`), counted per input
    auto behind = [&](const std::string& path) {
        const size_t open = path.find('[');
        if (open == std::string::npos)
            return false;
        const size_t dot = path.rfind('.', open), from = dot == std::string::npos ? 0 : dot + 1;
        const std::string count = path.substr(0, from) + "n_" + path.substr(from, open - from);
        const auto ca = a.find(count), cb = b.find(count);
        const long index = atol(path.c_str() + open + 1);
        if (ca == a.end() || cb == b.end() || index < atol(ca->second.c_str()) || index < atol(cb->second.c_str()))
            return false;
        ++out.behindCount, ++out.behindBy[InputOf(path)];
        return true;
    };
    for (const auto& e : a)
    {
        if (skipped(e.first))
            continue;
        const bool bh = behind(e.first);
        std::vector<Diff>& to = bh ? out.behind : out.diffs;
        const auto it = b.find(e.first);
        // (a member on one side only: an optional one the writer leaves out at its default, or an array of another length)
        if (it == b.end())
        {
            if (!bh)
                out.onlyMade.push_back(e.first);
            to.push_back({e.first, e.second, "(default)"});
        }
        else if (!Alike(e.second, it->second))
            to.push_back({e.first, e.second, it->second});
    }
    for (const auto& e : b)
        if (!a.count(e.first) && !skipped(e.first)) // (a member on both sides was looked at above)
            (behind(e.first) ? out.behind : out.diffs).push_back({e.first, "(default)", e.second});
    return true;
}

int Main(int argc, char** argv, const std::string& root)
{
    std::string base = Arg(argc, argv, "--root", root);
    if (!base.empty() && base.back() != '\\' && base.back() != '/')
        base += "\\";
    const std::string records = Arg(argc, argv, "--records", base + "research\\experience\\bench\\record\\ud_run2_arch");
    const std::string made = Arg(argc, argv, "--made", base + "build\\bench\\made\\hud2");
    const std::string outFile = Arg(argc, argv, "--out", made + "\\agree.txt");
    for (int i = 2; i < argc; i += 2)
        if (strcmp(argv[i], "--records") && strcmp(argv[i], "--made") && strcmp(argv[i], "--out") && strcmp(argv[i], "--root"))
            return fprintf(stderr, "usage: flbench agree [--records <run folder>] [--made <made set folder>] [--out <file>] [--root <FLvibed folder>]\n"), 1;
    std::vector<std::string> recs, mades;
    Records(records, "", recs);
    Records(made, "", mades);
    if (recs.empty() || mades.empty())
        return fprintf(stderr, "flbench agree: CANNOT JUDGE: %s\n",
                       recs.empty() ? ("no records in " + records).c_str() : ("no made set in " + made + " (flbench made first)").c_str()),
               2;
    std::sort(recs.begin(), recs.end());
    const std::set<std::string> madeSet(mades.begin(), mades.end()), recSet(recs.begin(), recs.end());

    struct Input
    {
        std::set<std::string> states, gaps; // (gaps: each member's known gap, "" none)
        std::string example, kind;
    };
    std::map<std::string, Input> inputs;
    // the items behind their counts, per input: apart from `inputs` (one name holds items within its count and behind it)
    struct Behind
    {
        std::set<std::string> held, states, gaps; // (held: the states with items behind; states: those with one differing)
        long long items = 0, differ = 0;
        std::string example, kind;
    };
    std::map<std::string, Behind> behinds;
    // per state: an input differs beyond the known gaps / an input differs at all (not volatile) / any member / its picture /
    // an item behind a count differs
    std::map<std::string, bool> stateBeyond, stateInput, stateAny, statePicture, stateBehind;
    std::set<std::string> notRecordedAll;
    std::vector<std::string> unpaired, failed;
    long long behind = 0, behindDiffer = 0;
    std::string lines;
    for (const std::string& rel : recs)
    {
        bool kbm = false;
        const std::string state = StateOf(rel, kbm);
        stateBeyond[state], stateInput[state], stateAny[state], statePicture[state], stateBehind[state];
        if (!madeSet.count(rel))
        {
            unpaired.push_back("not made: " + rel);
            stateBeyond[state] = true;
            continue;
        }
        std::string mt, rt, why;
        StateAgree sa;
        if (!ReadFile(made + "\\" + rel, mt) || !ReadFile(records + "\\" + rel, rt) || !Compare(mt, rt, sa, why))
        {
            failed.push_back(rel + ": " + (why.empty() ? "not read" : why));
            stateBeyond[state] = true;
            continue;
        }
        notRecordedAll.insert(sa.notRecorded.begin(), sa.notRecorded.end());
        behind += sa.behindCount, behindDiffer += static_cast<long long>(sa.behind.size());
        for (const auto& e : sa.behindBy)
        {
            Behind& x = behinds[e.first];
            x.held.insert(state), x.items += e.second;
        }
        for (const Diff& d : sa.behind)
        {
            Behind& x = behinds[InputOf(d.path)];
            x.kind = KindOf(d.path), x.gaps.insert(GapOf(d.path, kbm)), x.states.insert(state), ++x.differ;
            if (x.example.empty())
                x.example = state + ": " + d.path + " made " + Short(d.made) + ", game " + Short(d.recorded);
        }
        std::map<std::string, bool> here; // the inputs differing in this record: one of their members under no known gap
        int carried = 0;
        for (const Diff& d : sa.diffs)
        {
            const std::string in = InputOf(d.path), gap = GapOf(d.path, kbm), kind = KindOf(d.path);
            Input& x = inputs[in];
            x.kind = kind;
            x.gaps.insert(gap);
            if (x.example.empty())
                x.example = state + ": " + d.path + " made " + Short(d.made) + ", game " + Short(d.recorded);
            x.states.insert(state);
            if (kind == "input")
                here[in] = here[in] || gap.empty();
            else
                carried += kind == "carried";
        }
        int beyond = 0;
        for (const auto& h : here)
            beyond += h.second;
        const int nInputs = static_cast<int>(here.size());
        // the picture: the two lists as sets of vertices
        std::string ml, rl, pic;
        const std::string list = rel.substr(0, rel.size() - 13) + ".fldl.json";
        benchreplay::ListRead lm, lr;
        size_t changed = 0;
        std::vector<std::string> dl;
        if (!ReadFile(made + "\\" + list, ml) || !ReadFile(records + "\\" + list, rl) || !benchreplay::ReadList(ml, lm, why) || !benchreplay::ReadList(rl, lr, why))
            pic = "picture NOT COMPARED (" + (why.empty() ? list + " not read" : why) + ")", changed = 1;
        else
        {
            benchreplay::DiffLists(lr, lm, dl, changed);
            pic = changed ? "picture differs (" + std::to_string(changed) + " vertices)" : "picture the same";
        }
        stateAny[state] = stateAny[state] || !sa.diffs.empty() || !sa.behind.empty();
        stateInput[state] = stateInput[state] || nInputs > 0;
        stateBeyond[state] = stateBeyond[state] || beyond > 0;
        statePicture[state] = statePicture[state] || changed > 0;
        stateBehind[state] = stateBehind[state] || !sa.behind.empty();
        lines += "  " + rel + ": " + std::to_string(nInputs) + " inputs differ (" + std::to_string(beyond) + " not a known gap), " +
                 std::to_string(carried) + " carried members, " + std::to_string(sa.behind.size()) + " of " +
                 std::to_string(sa.behindCount) + " items behind their counts differ; " + pic + "\n";
    }
    for (const std::string& rel : mades)
        if (!recSet.count(rel))
            unpaired.push_back("not recorded: " + rel);

    auto count = [](const std::map<std::string, bool>& m) {
        size_t n = 0;
        for (const auto& e : m)
            n += !e.second;
        return n;
    };
    const size_t states = stateAny.size();
    std::string o = "flbench agree: made " + made + " against the game's " + records + "\n";
    o += "states (a case at a size, its frames together): " + std::to_string(states) + "\n";
    o += "  equal in every member compared: " + std::to_string(count(stateAny)) + "\n";
    o += "  equal in their inputs: " + std::to_string(count(stateInput)) + "\n";
    o += "  equal in their inputs but for the known gaps (keys, ship, tape, history, age): " + std::to_string(count(stateBeyond)) + "\n";
    o += "  the same picture: " + std::to_string(count(statePicture)) + "\n";
    o += "  equal in the array items behind their counts: " + std::to_string(count(stateBehind)) + "\n";
    std::vector<std::pair<std::string, const Input*>> sorted;
    for (const auto& e : inputs)
        sorted.push_back({e.first, &e.second});
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto& x, const auto& y) { return x.second->states.size() > y.second->states.size(); });
    o += "volatile (the run's own: identity, its clock's answers):\n";
    for (const auto& e : sorted)
        if (e.second->kind == "volatile")
            o += "  " + e.first + ": " + std::to_string(e.second->states.size()) + " states\n";
    size_t nIn = 0, beyondInputs = 0, nCarried = 0;
    o += "the INPUTS the bench does not make as the game made them (states differing; the known gap; the first example):\n";
    for (const auto& e : sorted)
        if (e.second->kind == "input")
        {
            const std::set<std::string>& gs = e.second->gaps;
            const bool none = gs.count(""), one = gs.size() == 1;
            const std::string g = one && none ? "NOT A KNOWN GAP" : one ? "known gap: " + *gs.begin() : "partly a known gap";
            ++nIn, beyondInputs += none;
            o += "  " + e.first + ": " + std::to_string(e.second->states.size()) + " states; " + g + "; " + e.second->example + "\n";
        }
    o += "  (" + std::to_string(nIn) + " inputs, " + std::to_string(beyondInputs) + " not (wholly) a known gap)\n";
    // what the bench writes as a fixed fact of the recordings' save (madeset.h kRecordedShip), not as the code would make it:
    // an agreement there proves no code (a label: they are compared and counted above as any input)
    o += "MADE BY DATA (a fixed fact of the recordings' save, madeset.h kRecordedShip; not the code's making):\n";
    for (const char* d : kMadeByData)
    {
        const auto it = inputs.find(d);
        const size_t n = it == inputs.end() ? 0 : it->second.states.size();
        o += "  " + std::string(d) + ": equal in " + std::to_string(states - n) + " of " + std::to_string(states) + " states\n";
    }
    o += "carried (follows from the inputs, the run's length and the code's build; states differing; the known gap; the first example):\n";
    for (const auto& e : sorted)
        if (e.second->kind == "carried")
        {
            const std::set<std::string>& gs = e.second->gaps;
            const std::string g = gs.size() == 1 && !gs.count("") ? "known gap: " + *gs.begin() + "; " : gs.size() > 1 ? "partly a known gap; " : "";
            ++nCarried, o += "  " + e.first + ": " + std::to_string(e.second->states.size()) + " states; " + g + e.second->example + "\n";
        }
    o += "  (" + std::to_string(nCarried) + " carried members' groups)\n";
    // the items past `n_<name>` on both sides: the readers read up to the count (e.g. hud2_frame.cpp's ctx, hud2_cue.cpp's
    // cue, hud2_click_draw.cpp's threats), so an earlier state's items are left there; compared all the same, never dropped
    std::vector<std::pair<std::string, const Behind*>> bs;
    for (const auto& e : behinds)
        bs.push_back({e.first, &e.second});
    std::stable_sort(bs.begin(), bs.end(), [](const auto& x, const auto& y) { return x.second->states.size() > y.second->states.size(); });
    o += "BEHIND THEIR COUNTS (array items past n_<name> on both sides, an earlier state's; per input: states differing of "
         "the states holding such items, items differing of the items; the kind; the known gap; the first example):\n";
    for (const auto& e : bs)
    {
        const Behind& x = *e.second;
        std::string g = "-";
        if (x.differ)
        {
            const bool none = x.gaps.count(""), one = x.gaps.size() == 1;
            g = one && none ? "NOT A KNOWN GAP" : one ? "known gap: " + *x.gaps.begin() : "partly a known gap";
        }
        o += "  " + e.first + ": " + std::to_string(x.states.size()) + " of " + std::to_string(x.held.size()) + " states; " +
             std::to_string(x.differ) + " of " + std::to_string(x.items) + " items; " + (x.kind.empty() ? KindOf(e.first) : x.kind) +
             "; " + g + (x.example.empty() ? "" : "; " + x.example) + "\n";
    }
    o += "  (" + std::to_string(bs.size()) + " inputs, " + std::to_string(behindDiffer) + " of " + std::to_string(behind) +
         " items differing, in " + std::to_string(states - count(stateBehind)) + " states)\n";
    if (!notRecordedAll.empty())
    {
        o += "not in the game's records (members written after they were made; not compared):";
        for (const std::string& m : notRecordedAll)
            o += " " + m;
        o += "\n";
    }
    for (const std::string& u : unpaired)
        o += "UNPAIRED " + u + "\n";
    for (const std::string& f : failed)
        o += "NOT READ " + f + "\n";
    const std::string all = o + "per record:\n" + lines;
    FILE* f = nullptr;
    if (fopen_s(&f, outFile.c_str(), "wb") || !f)
        return fprintf(stderr, "flbench agree: cannot write %s\n", outFile.c_str()), 1;
    fwrite(all.data(), 1, all.size(), f);
    fclose(f);
    printf("%s(per record: %s)\n", o.c_str(), outFile.c_str());
    if (!unpaired.empty() || !failed.empty())
        return 2;
    return count(stateBeyond) == states && count(statePicture) == states ? 0 : 4;
}
} // namespace benchagree
