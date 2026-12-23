// FLvibed design bench - any state (audit 321_ section 3, unit B5): `flbench fields`, every field of HUD 2's state with its
// range and the lint (state_ranges.h, state_ranges.tsv); `flbench sweep`, the layout sweep over shapes x forms x longest
// texts and the edge cases' generators (stategen.h) with the existing rules and a baseline that may only shrink. Compiled
// inside bench.cpp (as timeline.cpp: a bench-only file reaches only the bench's nets), after its helpers (ReadText,
// Records, ContrastOf, LogSink, ExeDir).
#include "review.h"
#include "state_ranges.h"
#include "stategen.h"
#include "../../modules/hud/src/hud2_sweep.h"
// The holographic reticle's arch (GitHub 86), the pure builder the DLL will draw with: the sweep's `arch` subject (the
// "no shield mounted" case of audit 275_ #5). Its source is compiled by situation.cpp, earlier in bench.cpp.

#include <chrono>

int TextsMain(int argc, char** argv, const std::string& exeDir, const std::string& marker); // texts.cpp (the sweep's texts.tsv when none)

namespace benchsweep
{
std::string RangesPath(const std::string& root) { return root + "tools\\bench\\state_ranges.tsv"; }
// The FLvibed folder: the exe's build\bench\ two up.
std::string Root()
{
    std::string d = ExeDir(); // ...\build\bench\ .
    for (int i = 0; i < 2 && d.size() > 1; ++i)
        d = d.substr(0, d.find_last_of("\\/", d.size() - 2) + 1);
    return d;
}

// ---------------------------------------------------------------- fields: every leaf and its range; the lint
//   flbench fields [--ranges <tsv>] [--lint] [--json] [<record.flstate.json>...]
// No record: the structs' defaults (every leaf the field lists have). Each leaf: its path, kind, value, its row's valid and
// play ranges, unit, source and the value's verdict. --lint: exit 4 when a leaf has no row, a row decides no leaf (over the
// defaults and every record named), a row does not read, or a record's value is outside its valid range; values outside
// play are listed (a record from a game never holds one: if it does, the play range is wrong). Exit 0 / 4; 1 an error.
int FieldsMain(int argc, char** argv)
{
    std::string ranges = RangesPath(Root());
    bool lint = false, json = false;
    std::vector<std::string> records;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--ranges" && i + 1 < argc)
            ranges = argv[++i];
        else if (a == "--lint")
            lint = true;
        else if (a == "--json")
            json = true;
        else if (a.rfind("--", 0) == 0)
            return fprintf(stderr, "usage: flbench fields [--ranges <tsv>] [--lint] [--json] [<record>...]\n"), 1;
        else
        {
            const size_t before = records.size();
            Records(a, records);
            if (records.size() == before)
                return fprintf(stderr, "flbench: no record at %s\n", a.c_str()), 1;
        }
    }
    std::string text;
    if (!ReadText(ranges, text))
        return fprintf(stderr, "flbench: cannot read %s\n", ranges.c_str()), 1;
    benchranges::Table t = benchranges::ParseTable(text);
    benchgen::UseOptions(t);
    std::vector<int> hits(t.rows.size(), 0);
    int bad = static_cast<int>(t.errors.size());
    for (const std::string& e : t.errors)
        printf("RANGES %s\n", e.c_str());
    auto doc = std::make_unique<hud2state::StateDoc>();
    std::vector<std::string> sources = records;
    sources.insert(sources.begin(), ""); // (the defaults first)
    size_t leaves = 0, notInPlay = 0;
    for (const std::string& path : sources)
    {
        if (!path.empty())
        {
            std::string rt, err;
            std::vector<std::string> missing;
            if (!ReadText(path, rt) || !hud2state::Read(rt, *doc, &err, nullptr, &missing))
                return fprintf(stderr, "flbench: %s does not read: %s\n", path.c_str(), err.c_str()), 1;
        }
        else
            *doc = hud2state::StateDoc();
        const std::vector<benchranges::Leaf> lv = benchranges::LeavesOf(doc->in, doc->draw, doc->st);
        benchranges::Lint l = benchranges::LintLeaves(t, lv, false);
        for (size_t i = 0; i < t.rows.size(); ++i)
            hits[i] += t.rows[i].hits;
        leaves = lv.size();
        const std::string from = path.empty() ? "defaults" : path.substr(path.find_last_of("\\/") + 1);
        for (const std::string& s : l.noRow)
            ++bad, printf("NO RANGE %s\n", s.c_str());
        for (const std::string& s : l.invalid)
            if (!path.empty()) // (the structs' defaults are no frame: they show the fields, their values are not judged)
                ++bad, printf("INVALID %s [%s]\n", s.c_str(), from.c_str());
        if (path.empty())
            l.notInPlay.clear();
        if (path.empty())
            for (const std::string& s : l.kind)
                ++bad, printf("KIND %s\n", s.c_str());
        notInPlay += l.notInPlay.size();
        for (const std::string& s : l.notInPlay)
            printf("NOT IN PLAY %s [%s]\n", s.c_str(), from.c_str());
        if (!lint && path == sources.back())
        {
            if (json)
                printf("[\n");
            for (size_t i = 0; i < lv.size(); ++i)
            {
                const benchranges::Leaf& f = lv[i];
                const benchranges::Row* r = benchranges::Find(t, f.path);
                const std::string value = f.kind == 's' || f.kind == 'w' ? f.text : benchranges::Num(f.num);
                const std::string valid = benchranges::RangeText(t, r, f.path, false), play = benchranges::RangeText(t, r, f.path, true);
                if (json)
                    printf("%s[\"%s\", \"%c\", %s, \"%s\", \"%s\", \"%s\"]\n", i ? "," : "", f.path.c_str(), f.kind,
                           fldl::Quote(value).c_str(), valid.c_str(), play.c_str(), benchranges::VerdictName(benchranges::Judge(t, r, f)));
                else
                    printf("%s\t%c\t%s\t%s\t%s\t%s\n", f.path.c_str(), f.kind, value.substr(0, 60).c_str(), valid.c_str(), play.c_str(),
                           r ? r->unit.c_str() : "NO RANGE");
            }
            if (json)
                printf("]\n");
        }
    }
    for (size_t i = 0; i < t.rows.size(); ++i)
        if (!hits[i])
            ++bad, printf("STALE line %d %s: decides no field\n", t.rows[i].line, t.rows[i].pattern.c_str());
    fprintf(json ? stderr : stdout, "fields: %zu leaves, %zu rows, %zu record(s); %d problem(s), %zu value(s) not reachable in play\n", leaves,
            t.rows.size(), records.size(), bad, notInPlay);
    return lint && bad ? 4 : 0;
}

// ---------------------------------------------------------------- sweep: shapes x forms x longest texts, and the generators
//   flbench sweep --install <game folder> [--records <folder>] [--texts <tsv>] [--baseline <tsv>] [--write-baseline <tsv>
//                 [--grow <reason>]] [--only <text>] [--limits <tsv>] [--json] [--out <file>] [--gens]
// The records: every first frame (`_f0`) of the newest full recording (50 states or more at 1280x800 under
// research\experience\bench\record), or --records'. Each record is one state in one form (pad_..., kbm_...). The cases:
//   matrix  every record x the 8 shapes (stategen.h kShapes) x {the recorded texts, `longest`}
//   gens    every record x every other generator (stategen.h List) at 1280 x 800
// Each case is drawn (replay.h ReplayVariant: the size, the generator's member sets) with the kit's recorder on, and judged:
//   hud2_sweep.h's rules over the drawn items (overlap, keepout, cut, offscreen, floor, untagged, badbox; titlesafe counted,
//   not kept), contrast (contrast.h: each text under its need, by tag), cost (shown only, not the sweep's finding - the
//   budgets fail in `flbench cost --budgets`: the cases above the budget row of the record's state, its Standard whole-frame
//   row in cost_limits.tsv, are counted), required (flight with the ring shown: the hull and the speed drawn; a target with bars and its card
//   shown: the card drawn), and the `arch` subject (the holographic reticle's arch, reticle_view.h, built from the case's
//   model: drawn, its speed with a speed known; a shield's fate - shield_break, shield_failed, shield_destroyed - drawn
//   that long after the change, stategen.h Gen::archAge, and the break's case with its break begun then).
// A finding's key: case, rule, owners (tags only: no game text, no place), so a baseline can be committed. --baseline:
// the run is RED when a key is new or more often than the baseline holds it; a baseline key the run no longer finds is
// named (the baseline may shrink: --write-baseline). --write-baseline refuses to add a key unless --grow says why (the
// reason goes into the file). Exit 0 green, 4 red, 5 a case did not draw, 1 an error, 2 the install refused.
struct Case
{
    std::string name;   // "pad_combat@1920x1080+longest"
    std::string record; // its file
    int w = 0, h = 0;
    std::string gen;    // "" the recorded texts
};
struct SweepFinding
{
    std::string key; // case \t rule \t owners
};
std::string StateName(const std::string& file)
{
    std::string s = file.substr(file.find_last_of("\\/") + 1);
    const size_t f = s.find("_f0.flstate.json");
    s = f == std::string::npos ? s : s.substr(0, f);
    const size_t u = s.rfind('_');
    return u != std::string::npos && s.find('x', u) != std::string::npos ? s.substr(0, u) : s;
}
// The newest full recording's first frames at 1280 x 800.
bool DefaultRecords(const std::string& root, std::vector<std::string>& out, std::string& from)
{
    const std::string base = root + "research\\experience\\bench\\record";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((base + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    std::vector<std::pair<long long, std::string>> runs;
    do
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.')
            runs.push_back({(static_cast<long long>(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime, fd.cFileName});
    while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(runs.rbegin(), runs.rend());
    for (const auto& r : runs)
    {
        std::vector<std::string> all, first;
        Records(base + "\\" + r.second + "\\1280x800", all);
        for (const std::string& p : all)
            if (p.size() > 16 && p.compare(p.size() - 16, 16, "_f0.flstate.json") == 0)
                first.push_back(p);
        if (first.size() >= 50)
        {
            std::sort(first.begin(), first.end());
            out = first, from = base + "\\" + r.second + "\\1280x800";
            return true;
        }
    }
    return false;
}
// The budgets' whole-frame rows (cost_limits.tsv, drawcost.h ReadLimits: part "*"), the reference the sweep shows its cost against
bool ReadWholeLimits(const std::string& text, std::vector<benchcost::Limit>& out)
{
    std::vector<benchcost::Limit> all;
    if (!benchcost::ReadLimits(text, all))
        return false;
    for (const benchcost::Limit& l : all)
        if (l.part == "*")
            out.push_back(l);
    return true;
}
// The arch's model from HUD 2's (the fields the two share: reticle_model.h, hud2_impl.h), as the host fills both from one read.
reticlemodel::Model ArchModel(const hud2::FrameIn& in, const hud2::FrameState& st) { return benchsit::ArchModel(in, st); }
std::string Owners(const std::vector<hud2sweep::Item>& items, const hud2sweep::Finding& f)
{
    std::string o = f.a >= 0 && f.a < (int)items.size() ? items[f.a].tag : "";
    if (f.b >= 0 && f.b < (int)items.size())
    {
        const std::string b = items[f.b].tag;
        o = o < b ? o + " x " + b : b + " x " + o;
    }
    return o.empty() ? "-" : o;
}

int SweepMain(int argc, char** argv)
{
    const auto t0 = std::chrono::steady_clock::now();
    const std::string root = Root();
    std::wstring install;
    std::string recordsDir, textsPath = root + "build\\bench\\texts.tsv", baseline, writeBaseline, grow, only, out;
    std::string limitsPath = root + "tools\\bench\\cost_limits.tsv";
    bool json = false;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&](std::string& v) { return i + 1 < argc ? (v = argv[++i], true) : false; };
        if (a == "--install" && i + 1 < argc)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end());
        }
        else if (a == "--gens")
        {
            for (const benchgen::Gen& g : benchgen::List())
                printf("%s\t%s\n", g.name.c_str(), g.about.c_str());
            return 0;
        }
        else if (a == "--json")
            json = true;
        else if (!((a == "--records" && next(recordsDir)) || (a == "--texts" && next(textsPath)) || (a == "--baseline" && next(baseline)) ||
                   (a == "--write-baseline" && next(writeBaseline)) || (a == "--grow" && next(grow)) || (a == "--only" && next(only)) ||
                   (a == "--limits" && next(limitsPath)) || (a == "--out" && next(out))))
            return fprintf(stderr, "usage: flbench sweep --install <game folder> [--records <folder>] [--texts <tsv>] [--baseline <tsv>]\n"
                                   "                     [--write-baseline <tsv> [--grow <reason>]] [--only <text>] [--limits <tsv>] [--json] [--out <file>]\n"
                                   "       flbench sweep --gens\n"),
                   1;
    }
    if (install.empty())
        return fprintf(stderr, "flbench sweep: --install <game folder>\n"), 1;
    // a baseline names the records it was taken over ("# records: <folder under the FLvibed folder>"): with no --records,
    // the run draws those, so a newer recording never moves a committed baseline
    std::string text;
    if (recordsDir.empty() && !baseline.empty() && ReadText(baseline, text))
    {
        const size_t at = text.find("# records: ");
        if (at != std::string::npos)
        {
            const size_t nl = text.find_first_of("\r\n", at);
            recordsDir = root + text.substr(at + 11, nl == std::string::npos ? std::string::npos : nl - at - 11);
        }
    }
    std::vector<std::string> records;
    std::string from = recordsDir;
    if (!recordsDir.empty())
    {
        std::vector<std::string> all;
        Records(recordsDir, all);
        for (const std::string& p : all)
            if (p.size() > 16 && p.compare(p.size() - 16, 16, "_f0.flstate.json") == 0)
                records.push_back(p);
        std::sort(records.begin(), records.end());
    }
    else if (!DefaultRecords(root, records, from))
        return fprintf(stderr, "flbench sweep: no full recording (50 first frames at 1280x800) under research\\experience\\bench\\record\n"), 1;
    if (records.empty())
        return fprintf(stderr, "flbench sweep: no first frames (_f0) under %s\n", recordsDir.c_str()), 1;
    benchgen::Texts texts;
    if (ReadText(textsPath, text))
        texts = benchgen::ReadTexts(text);
    // the bench's own file missing or an older bench's (not every kind the generators need): made from this install first,
    // as the server does at its start - a fresh lane needs no hand step; a file named by --texts is taken as it is
    if (textsPath == root + "build\\bench\\texts.tsv" && !benchgen::EveryKind(texts))
    {
        std::string a0 = "flbench", a1 = "texts", a2 = "--install", a3(install.begin(), install.end());
        char* targv[] = {a0.data(), a1.data(), a2.data(), a3.data()};
        const int made = TextsMain(4, targv, root + "build\\bench\\", fldl::Marker());
        texts.clear();
        if (made == 0 && ReadText(textsPath, text))
            texts = benchgen::ReadTexts(text);
        std::string missing;
        if (!benchgen::EveryKind(texts, &missing))
            return fprintf(stderr, "flbench sweep: %s could not be made from the install %s (flbench texts exit %d; no '%s' text): the longest cases "
                                   "cannot run\n", textsPath.c_str(), a3.c_str(), made, missing.c_str()),
                   made == 2 ? 2 : 1;
    }
    std::vector<benchcost::Limit> limits;
    if (ReadText(limitsPath, text) && !ReadWholeLimits(text, limits))
        return fprintf(stderr, "flbench sweep: %s does not read\n", limitsPath.c_str()), 1;
    std::map<std::string, int> base;
    std::vector<std::string> baseHead;
    if (!baseline.empty())
    {
        if (!ReadText(baseline, text))
            return fprintf(stderr, "flbench sweep: cannot read %s\n", baseline.c_str()), 1;
        size_t at = 0;
        while (at < text.size())
        {
            size_t nl = text.find('\n', at);
            if (nl == std::string::npos)
                nl = text.size();
            std::string l = text.substr(at, nl - at);
            at = nl + 1;
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (l.empty())
                continue;
            if (l[0] == '#')
            {
                baseHead.push_back(l);
                continue;
            }
            const size_t tab = l.rfind('\t');
            base[l.substr(0, tab)] += tab == std::string::npos ? 1 : atoi(l.c_str() + tab + 1);
        }
    }
    LogSetSink(LogSink, ExeDir().c_str());
    std::string why;
    if (const int opened = kitlist::Open(kitlist::Source::Install, install, why))
        return fprintf(stderr, "flbench: refused: %s\n", why.c_str()), opened;

    // the cases
    std::vector<Case> cases;
    for (const std::string& r : records)
    {
        const std::string s = StateName(r);
        for (const benchgen::Shape& sh : benchgen::kShapes)
            for (int lt = 0; lt < 2; ++lt)
                cases.push_back({s + "@" + std::to_string(sh.w) + "x" + std::to_string(sh.h) + (lt ? "+longest" : ""), r, sh.w, sh.h, lt ? "longest" : ""});
        for (const benchgen::Gen& g : benchgen::List())
            if (g.name != "longest")
                cases.push_back({s + "@1280x800+" + g.name, r, 1280, 800, g.name});
    }
    if (!only.empty())
        cases.erase(std::remove_if(cases.begin(), cases.end(), [&](const Case& c) { return c.name.find(only) == std::string::npos; }), cases.end());

    std::map<std::string, int> found;
    std::map<std::string, int> ruleCount;
    int failed = 0, titleSafe = 0, drawn = 0, costAbove = 0;
    benchcost::Cost costMost;
    std::vector<std::string> failLines;
    auto doc = std::make_unique<hud2state::StateDoc>();
    auto run = std::make_unique<benchreplay::Run>();
    std::string docPath;
    std::vector<hud2kit::Drawn> items;
    for (const Case& c : cases)
    {
        if (c.record != docPath)
        {
            std::vector<std::string> missing;
            if (!ReadText(c.record, text) || !hud2state::Read(text, *doc, &why, nullptr, &missing))
            {
                ++failed, failLines.push_back("FAILED " + c.name + ": the record does not read: " + why);
                docPath.clear();
                continue;
            }
            docPath = c.record;
        }
        benchreplay::Overrides ov;
        ov.w = c.w, ov.h = c.h;
        if (!c.gen.empty())
        {
            benchgen::Sets sets;
            if (!benchgen::Make(c.gen, doc->st.m, texts, sets, why))
            {
                ++failed, failLines.push_back("FAILED " + c.name + ": " + why);
                continue;
            }
            ov.set = sets;
        }
        benchreplay::VariantOut vo;
        run->items = &items;
        benchreplay::ReplayVariant(*doc, ov, *run, vo);
        run->items = nullptr;
        // the font atlases this case's rebuilds let go: their pixels freed (the sweep reads vertices only, writes no atlas;
        // kept, they grew ~1 MB a case and a 114-record sweep ended the 32-bit process: kitlist.h DropLetGoPixels)
        kitlist::DropLetGoPixels();
        if (!run->ok)
        {
            ++failed, failLines.push_back("FAILED " + c.name + ": " + run->error);
            benchreplay::Unbind();
            continue;
        }
        ++drawn;
        auto add = [&](const std::string& rule, const std::string& owners) {
            ++found[c.name + "\t" + rule + "\t" + owners];
            ++ruleCount[rule];
        };
        // the layout rules
        hud2sweep::Frame f;
        f.W = static_cast<float>(c.w), f.H = static_cast<float>(c.h), f.titleSafe = true;
        for (const hud2kit::Drawn& d : items)
            f.items.push_back(hud2sweep::FromDrawn(d));
        const hud2sweep::Result res = hud2sweep::Check(f);
        for (const hud2sweep::Finding& x : res.findings)
            if (x.warn)
                ++titleSafe;
            else
                add(hud2sweep::RuleName(x.rule), Owners(f.items, x));
        // contrast
        {
            std::vector<std::string> warns, tags;
            int nt = 0, below = 0, fading = 0;
            ContrastOf(c.name, 0, items, *run, warns, nt, below, fading, &tags);
            std::sort(tags.begin(), tags.end());
            tags.erase(std::unique(tags.begin(), tags.end()), tags.end());
            for (const std::string& t : tags)
                add("contrast", t.empty() ? "-" : t);
        }
        // cost (the record's state's Standard row; generated states are held to the same row)
        {
            benchcost::Cost cost;
            for (const kitlist::Pass* p : {&run->over, run->underDrawn ? &run->under : nullptr})
            {
                if (!p)
                    continue;
                std::vector<float> xy;
                for (int l = 0; l < hud2kit::LCount; ++l)
                {
                    xy.clear();
                    for (const hud2kit::Vertex& v : p->v[l])
                        xy.push_back(v.x), xy.push_back(v.y);
                    benchcost::AddLayer(cost, xy.data(), p->v[l].size(), p->sw, p->sh);
                }
            }
            const std::string state = StateName(c.record);
            const benchcost::Limit* hit = nullptr;
            for (const benchcost::Limit& l : limits)
                if ((l.state == state || l.state == "*") && (l.preset == 0 || l.preset < 0) && (!hit || hit->state == "*"))
                    hit = &l;
            // (shown, never a finding: no key, so no baseline row and no red)
            if (hit && !benchcost::Over(cost, *hit).empty())
                ++costAbove;
            costMost.draws = std::max(costMost.draws, cost.draws), costMost.vertices = std::max(costMost.vertices, cost.vertices),
            costMost.area = std::max(costMost.area, cost.area);
        }
        // required elements (321_ section 3): flight with the ring shown, a target with its card shown
        const hud2::FrameState& st = run->drawn;
        const bool flight = doc->in.ctx.space && !doc->in.letterbox && !st.m.cine && st.visible;
        auto shows = [&](const char* tag, bool owner) {
            for (const hud2kit::Drawn& d : items)
                if (d.alpha >= hud2sweep::kVisibleAlpha && (owner ? hud2sweep::OwnerOf(d.tag) == tag : strcmp(d.tag, tag) == 0))
                    return true;
            return false;
        };
        // The arch replaces the ring (docs\design\hud2_reticle.md row 109, MAINTAINER: "A: arch replaces it"): where the arch
        // was built for the frame Draw takes (hud_arch 1, st.arch flying with a geometry: the `arch` of hud2_frame.cpp:726,
        // the same test) DrawRing leaves the hull and the speed to it (hud2_parts.cpp DrawRing's `arch`: the arch carries
        // the shield, the hull, the meters and the speed), so they are required of the arch below (`arch (nothing drawn)`,
        // `arch.speed`), not of the ring. Only where that check runs (`archChecked`); a record whose arch is at rest (one
        // made before the game drew it: replay.cpp kBeforeArch) draws the whole ring and is held to it.
        const reticlemodel::Model am = ArchModel(doc->in, st);
        const bool archChecked = am.flying && am.hull >= 0;
        const bool archCarries = doc->draw.parts.opt.hudArch == 1 && st.arch.flying && st.arch.geoSet && (st.arch.geo.ok || reticleview::Owed(st.arch));
        if (flight && st.f.ring * st.f.ringOn >= 0.5f && !(archCarries && archChecked))
        {
            if (st.m.hull >= 0 && !shows("ring.hull", false))
                add("required", "ring.hull");
            if (!shows("ring.speed", false) && !shows("ring.band", false))
                add("required", "ring.speed");
        }
        if (flight && st.m.target && st.m.tBars && st.f.target >= 0.5f && !shows("card", true))
            add("required", "card");
        // the arch (reticle_view.h): drawn in flight with a ship read, its speed with a speed known
        {
            if (archChecked)
            {
                reticleview::State as;
                reticleview::Out ao;
                const reticleview::Settings set{doc->in.parts.opt.hudNumbers, false, doc->in.parts.rows.skinMotion};
                const reticleview::Size size{static_cast<float>(c.w), static_cast<float>(c.h), 1};
                // (a shield's fate, stategen.h Gen::archBefore: the arch settled on the shield before, then stepped at 60 Hz to
                // archAge s after the change; else settled on the state)
                static const std::vector<benchgen::Gen> gens = benchgen::List(); // (kept: `fate` points into it)
                const benchgen::Gen* fate = nullptr;
                for (const benchgen::Gen& g : gens)
                    if (g.name == c.gen && g.archBefore >= -1)
                        fate = &g;
                if (fate)
                {
                    reticlemodel::Model before = am;
                    before.shield = fate->archBefore, before.shieldUp = fate->archBeforeUp;
                    reticleview::Settle(as, before, set, {1});
                    reticleview::Build(before, nullptr, size, set, {1}, 1, as, ao);
                    const int steps = static_cast<int>(std::lround(fate->archAge * 60));
                    for (int k = 0; k <= steps; ++k)
                        reticleview::Build(am, nullptr, size, set, {1 + (k + 1) / 60.0}, 1, as, ao);
                }
                else
                {
                    reticleview::Settle(as, am, set, {1});
                    reticleview::Build(am, nullptr, size, set, {1}, 1, as, ao);
                }
                bool speed = false;
                for (const reticleview::Text& t : ao.list.texts)
                    speed |= strcmp(t.tag, "reticle.speed") == 0 && !t.s.empty();
                if (!ao.drawn || ao.list.light.empty())
                    add("required", "arch (nothing drawn)");
                else if (am.speed >= 0 && !speed)
                    add("required", "arch.speed");
                else if (fate && c.gen == "shield_break" && !(fabsf(ao.brkAge - fate->archAge) < 0.02f))
                    add("required", "arch.break"); // (the break began at the change: its age is the fate's)
            }
        }
        benchreplay::Unbind();
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    // against the baseline
    std::vector<std::string> fresh, gone;
    for (const auto& [k, n] : found)
    {
        const auto it = base.find(k);
        const int had = it == base.end() ? 0 : it->second;
        if (n > had)
            fresh.push_back(k + (had ? "  (" + std::to_string(n) + " where the baseline holds " + std::to_string(had) + ")" : ""));
    }
    for (const auto& [k, n] : base)
    {
        const auto it = found.find(k);
        // (a key of a case this run did not draw - --only, or a record not there - is not "gone")
        const std::string cn = k.substr(0, k.find('\t'));
        const bool ran = std::any_of(cases.begin(), cases.end(), [&](const Case& c) { return c.name == cn; });
        if (ran && (it == found.end() || it->second < n))
            gone.push_back(k);
    }
    const bool red = !baseline.empty() && !fresh.empty();
    std::string report;
    auto line = [&](const std::string& s) { report += s + "\n"; if (!json) printf("%s\n", s.c_str()); };
    line("# flbench sweep: " + std::to_string(cases.size()) + " cases (" + std::to_string(records.size()) + " records from " + from +
         "; 8 shapes x {recorded, longest} and " + std::to_string(benchgen::List().size() - 1) + " generators at 1280x800), " +
         std::to_string(drawn) + " drawn, " + std::to_string(failed) + " failed, " + std::to_string(static_cast<int>(secs)) + " s");
    line(std::string("# texts: ") + (texts.empty() ? "NONE (build\\bench\\texts.tsv missing: the longest cases fail; flbench texts writes it)" : textsPath));
    std::string rules = "# findings by rule:";
    for (const auto& [r, n] : ruleCount)
        rules += " " + r + " " + std::to_string(n);
    line(rules + "; titlesafe warnings (counted, not kept) " + std::to_string(titleSafe));
    {
        char cb[360];
        snprintf(cb, sizeof cb, "# cost (shown, not the sweep's finding: the budgets fail in flbench cost --budgets): %d case(s) above their state's budget row (cost_limits.tsv); the most in one case: draws %d, vertices %zu, blended area %.3f",
                 costAbove, costMost.draws, costMost.vertices, costMost.area);
        line(cb);
    }
    for (const std::string& s : failLines)
        line(s);
    if (!baseline.empty())
    {
        for (const std::string& s : fresh)
            line("NEW " + s);
        for (const std::string& s : gone)
            line("GONE " + s + "  (fixed or no longer met: the baseline may shrink, --write-baseline)");
        line(std::string(red ? "RED" : failed ? "FAILED" : "GREEN") + ": " + std::to_string(fresh.size()) + " new finding(s) against " + baseline +
             ", " + std::to_string(gone.size()) + " gone");
        // Review's result file (review.h): every judged sweep is one run in the window's Review, with no hand step
        benchreview::Result res;
        res.kind = "sweep", res.what = "Every moment at every screen size", res.run = "flbench sweep", res.ok = !red && !failed;
        res.much = std::to_string(cases.size()) + " cases";
        res.result = std::to_string(fresh.size()) + " new" + (failed ? ", " + std::to_string(failed) + " did not draw" : "");
        for (const std::string& s : fresh)
        {
            const std::string k = s.substr(0, s.find("  ("));
            const size_t t1 = k.find('\t'), t2 = k.find('\t', t1 + 1);
            if (t1 != std::string::npos && t2 != std::string::npos)
                res.findings.push_back({k.substr(t1 + 1, t2 - t1 - 1), k.substr(t2 + 1), k.substr(0, t1), 1});
        }
        std::string resName, resErr;
        if (!benchreview::WriteResult(root, res, resName, resErr))
            line("# Review: " + resErr);
    }
    else
        for (const auto& [k, n] : found)
            line(k + (n > 1 ? "\t" + std::to_string(n) : ""));
    if (!writeBaseline.empty())
    {
        std::map<std::string, int> old;
        std::vector<std::string> head;
        if (ReadText(writeBaseline, text))
        {
            size_t at = 0;
            while (at < text.size())
            {
                size_t nl = text.find('\n', at);
                if (nl == std::string::npos)
                    nl = text.size();
                std::string l = text.substr(at, nl - at);
                at = nl + 1;
                if (!l.empty() && l.back() == '\r')
                    l.pop_back();
                if (l.empty())
                    continue;
                if (l[0] == '#')
                    head.push_back(l);
                else
                {
                    const size_t tab = l.rfind('\t');
                    old[l.substr(0, tab)] += tab == std::string::npos ? 1 : atoi(l.c_str() + tab + 1);
                }
            }
        }
        int grows = 0;
        for (const auto& [k, n] : found)
            grows += n > (old.count(k) ? old[k] : 0);
        if (grows && !old.empty() && grow.empty())
            return fprintf(stderr, "flbench sweep: the baseline may only shrink: %d key(s) would be added; --grow \"<reason>\" to add them\n", grows), 4;
        std::string body;
        if (head.empty())
            head.push_back("# HUD 2's sweep baseline (flbench sweep, audit 321_ B5): case, rule, owners, count. Keys only: no game text. "
                           "It may only shrink; a key is added with --grow and its reason below.");
        const std::string rel = from.rfind(root, 0) == 0 ? from.substr(root.size()) : from;
        for (const std::string& h : head)
            if (h.rfind("# records: ", 0) != 0)
                body += h + "\n";
        body += "# records: " + rel + "\n";
        if (grows && !grow.empty())
            body += "# grown " + std::to_string(grows) + " key(s): " + grow + "\n";
        for (const auto& [k, n] : found)
            body += k + "\t" + std::to_string(n) + "\n";
        if (!fldl::WriteFile(writeBaseline, body))
            return fprintf(stderr, "flbench: cannot write %s\n", writeBaseline.c_str()), 1;
        line("baseline written: " + writeBaseline + " (" + std::to_string(found.size()) + " keys)");
    }
    if (json)
    {
        std::string o = "{\"verdict\": \"" + std::string(red ? "RED" : failed ? "FAILED" : "GREEN") + "\", \"cases\": " + std::to_string(cases.size()) +
                        ", \"drawn\": " + std::to_string(drawn) + ", \"failed\": " + std::to_string(failed) + ", \"seconds\": " +
                        std::to_string(secs) + ", \"new\": [";
        for (size_t i = 0; i < fresh.size(); ++i)
            o += (i ? ", " : "") + fldl::Quote(fresh[i]);
        o += "], \"gone\": [";
        for (size_t i = 0; i < gone.size(); ++i)
            o += (i ? ", " : "") + fldl::Quote(gone[i]);
        o += "], \"findings\": {";
        bool first = true;
        for (const auto& [k, n] : found)
            o += std::string(first ? "" : ", ") + fldl::Quote(k) + ": " + std::to_string(n), first = false;
        printf("%s}}\n", o.c_str());
    }
    if (!out.empty() && !fldl::WriteFile(out, report))
        return fprintf(stderr, "flbench: cannot write %s\n", out.c_str()), 1;
    return failed ? 5 : red ? 4 : 0;
}
} // namespace benchsweep
