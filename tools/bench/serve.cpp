// FLvibed design bench - `flbench serve`: the bench as a program that stays running and answers its window (the maintainer's
// requirement of 13 Nov 2026: started with a double-click, closed with the window, no script, no prompt). A small HTTP
// server bound to 127.0.0.1 only, on a port the system picks, single-threaded: it serves the bench's page
// (tools\bench\web\bench.html and the replayer's scripts) and answers its requests in memory with the same replay as
// `flbench replay` (replay.h): the recorded states it finds, the settings a record carries, the layout numbers, a draw
// (the unchanged frame and the changed one, what changed and what cannot be true), and the saved variants. The launcher
// (tools\bench\app\bench_app.ps1) starts it and ends it when the window closes; the server also ends by itself,
// whichever comes first, when the launcher is gone (--parent), the window's process is gone (<portfile>.window), the
// page said goodbye (/api/bye) or stopped saying it is there (no /api/ping for 15 s): closing does not depend on a
// browser's process name.
//
//   flbench serve [--root <FLvibed folder>] [--install <game folder>] [--parent <pid>] [--portfile <file>] [--port <n>]
//
// Nothing leaves the machine: the socket listens on 127.0.0.1, the page's own policy allows only its own address; and no other
// page of the browser can make it write or start anything (Serve).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include "backdrop_gate.h"
#include "classic/hud2_native.h"
#include "core/core_api.h"
#include "core/hot.h"
#include "core_run.h"
#include "edit.h"
#include "fldl_write.h"
#include "kitlist.h"
#include "live.h"
#include "placeset.h"
#include "looklive.h"
#include "plugins/hud2_pages.h"
#include "plugins/hud2_press.h"
#include "classic/capture.h"
#include "classic/install.h"
#include "replay.h"
#include "review.h"
#include "rules.h"
#include "situation.h"
#include "state_ranges.h"
#include "stategen.h"
#include "timeline.h"
#include "watch_view.h"

#include "log.h"

#include <fcntl.h>
#include <io.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

// bench.cpp's: a variant list's hotspots, holes and relayout
bool AddHolesAndHot(std::string& list, const benchreplay::Run& run, const benchreplay::VariantOut& vo);
// texts.cpp: the install's longest texts per kind (made once at the start when build\bench\texts.tsv is missing)
int TextsMain(int argc, char** argv, const std::string& exeDir, const std::string& marker);

namespace
{
std::string g_root, g_web, g_tmp, g_benchBuild;
bool g_serving = false; // the window's server (`flbench serve`), not one request of `flbench do`
// --root's folder as the server keeps it: '\' between folders (the watcher's and the bench's paths are in that one form) and
// one at its end
std::string RootArg(std::string r)
{
    std::replace(r.begin(), r.end(), '/', '\\');
    return r.empty() || r.back() != '\\' ? r + "\\" : r;
}
std::string g_install; // the kit's install (Setup)
// The last /api/draw's runs (its function's own statics): /api/native draws their passes natively (audit 341_)
const benchreplay::Run* g_lastBefore = nullptr;
const benchreplay::Run* g_lastAfter = nullptr;
int g_atlasGen = 0;
std::string g_atlasText;

bool ReadFile(const std::string& path, std::string& out)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f)
        return false;
    char b[65536];
    size_t n;
    out.clear();
    while ((n = fread(b, 1, sizeof b, f)) > 0)
        out.append(b, n);
    fclose(f);
    return true;
}

std::string Json(const std::string& s)
{
    std::string o = "\"";
    for (unsigned char c : s)
    {
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
        else if (c == '\n')
            o += "\\n";
        else if (c < 0x20)
        {
            char b[8];
            snprintf(b, sizeof b, "\\u%04x", c);
            o += b;
        }
        else
            o += static_cast<char>(c);
    }
    return o + "\"";
}
std::string JsonList(const std::vector<std::string>& v)
{
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i)
        o += (i ? ", " : "") + Json(v[i]);
    return o + "]";
}

std::string UrlDecode(const std::string& s)
{
    std::string o;
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] == '%' && i + 2 < s.size())
            o += static_cast<char>(strtol(s.substr(i + 1, 2).c_str(), nullptr, 16)), i += 2;
        else
            o += s[i] == '+' ? ' ' : s[i];
    return o;
}
std::string Query(const std::string& q, const std::string& key)
{
    size_t at = 0;
    while (at < q.size())
    {
        size_t amp = q.find('&', at);
        if (amp == std::string::npos)
            amp = q.size();
        const std::string kv = q.substr(at, amp - at);
        const size_t eq = kv.find('=');
        if (kv.substr(0, eq) == key)
            return eq == std::string::npos ? "" : UrlDecode(kv.substr(eq + 1));
        at = amp + 1;
    }
    return "";
}

long long MTime(const WIN32_FIND_DATAA& fd)
{
    ULARGE_INTEGER u;
    u.LowPart = fd.ftLastWriteTime.dwLowDateTime, u.HighPart = fd.ftLastWriteTime.dwHighDateTime;
    return static_cast<long long>(u.QuadPart / 10000000ULL) - 11644473600LL; // (seconds since 1970)
}

// ---------------------------------------------------------------- the recorded states it finds
struct Rec
{
    std::string rel, run, size, state;
    int frame = 0;
    long long runTime = 0, crowd = 0;
};
void FindRecords(const std::string& base, const std::string& relBase, const std::string& run, long long runTime, std::vector<Rec>& out,
                 int depth)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((g_root + base + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::pair<std::string, long long>> dirs;
    std::map<std::string, long long> sizes;
    std::vector<std::string> recs;
    do
    {
        const std::string n = fd.cFileName;
        if (n == "." || n == "..")
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            dirs.push_back({n, MTime(fd)});
        else
        {
            sizes[n] = static_cast<long long>(fd.nFileSizeLow) + (static_cast<long long>(fd.nFileSizeHigh) << 32);
            if (n.size() > 13 && n.compare(n.size() - 13, 13, ".flstate.json") == 0)
                recs.push_back(n);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (const std::string& n : recs)
    {
        // <state>_<W>x<H>_f<N>.flstate.json
        Rec r;
        r.rel = relBase + "\\" + n, r.run = run, r.runTime = runTime;
        std::string stem = n.substr(0, n.size() - 13);
        const size_t f = stem.rfind("_f");
        if (f != std::string::npos)
            r.frame = atoi(stem.c_str() + f + 2), stem = stem.substr(0, f);
        const size_t u = stem.rfind('_');
        if (u != std::string::npos && stem.find('x', u) != std::string::npos)
            r.size = stem.substr(u + 1), stem = stem.substr(0, u);
        r.state = stem;
        // how crowded: the game's list of the frame (its size in bytes), else the record's
        const std::string game = n.substr(0, n.size() - 13) + ".fldl.json";
        r.crowd = sizes.count(game) ? sizes[game] : sizes[n];
        out.push_back(r);
    }
    if (depth < 3)
        for (const auto& d : dirs)
            FindRecords(base + "\\" + d.first, relBase + "\\" + d.first, run.empty() ? d.first : run, run.empty() ? d.second : runTime, out,
                        depth + 1);
}
std::string RecordsJson()
{
    std::vector<Rec> recs;
    FindRecords("research\\experience\\bench\\record", "research\\experience\\bench\\record", "", 0, recs, 0);
    std::vector<Rec> tests;
    FindRecords("tests\\unit\\bench", "tests\\unit\\bench", "", 0, tests, 0);
    for (Rec& r : tests)
        if (r.run.empty())
            r.run = "tests\\unit\\bench", r.runTime = 0;
    recs.insert(recs.end(), tests.begin(), tests.end());
    std::string o = "[";
    for (size_t i = 0; i < recs.size(); ++i)
    {
        const Rec& r = recs[i];
        o += std::string(i ? ",\n" : "") + "{\"rel\": " + Json(r.rel) + ", \"run\": " + Json(r.run) + ", \"runTime\": " + std::to_string(r.runTime) +
             ", \"size\": " + Json(r.size) + ", \"state\": " + Json(r.state) + ", \"frame\": " + std::to_string(r.frame) +
             ", \"crowd\": " + std::to_string(r.crowd) + "}";
    }
    return o + "]";
}

// ---------------------------------------------------------------- a record (read once, kept)
std::map<std::string, std::unique_ptr<hud2state::StateDoc>> g_docs;
// what the reader met in each: the members a partial record lacks (hud2state::Read's `missing`: never judged equal)
std::map<std::string, std::vector<std::string>> g_missing;
bool SafeRel(const std::string& rel)
{
    return !rel.empty() && rel.find("..") == std::string::npos && rel.find(':') == std::string::npos && rel[0] != '\\' && rel[0] != '/' &&
           rel.size() > 13 && rel.compare(rel.size() - 13, 13, ".flstate.json") == 0;
}
const hud2state::StateDoc* Doc(const std::string& rel, std::string& why)
{
    if (!SafeRel(rel))
        return why = "not a recorded state: " + rel, nullptr;
    auto it = g_docs.find(rel);
    if (it != g_docs.end())
        return it->second.get();
    std::string text;
    auto doc = std::make_unique<hud2state::StateDoc>();
    if (!ReadFile(g_root + rel, text))
        return why = "cannot read " + rel, nullptr;
    std::vector<std::string> missing;
    if (!hud2state::Read(text, *doc, &why, nullptr, &missing))
        return why = rel + " does not read: " + why, nullptr;
    g_missing[rel] = std::move(missing);
    return (g_docs[rel] = std::move(doc)).get();
}

std::string SettingsJson(const hud2state::StateDoc& doc)
{
    std::vector<benchreplay::SettingInfo> list;
    benchreplay::SettingList(doc.in.parts, list);
    std::string o = "[";
    for (size_t i = 0; i < list.size(); ++i)
    {
        const auto& s = list[i];
        o += std::string(i ? ",\n" : "") + "{\"name\": " + Json(s.name) + ", \"value\": " + Json(s.value) + ", \"kind\": " + Json(s.kind) +
             ", \"label\": " + Json(s.label) + ", \"copies\": " + std::to_string(s.copies);
        if (s.range)
        {
            char b[128];
            snprintf(b, sizeof b, ", \"min\": %g, \"max\": %g, \"step\": %g", s.min, s.max, s.step);
            o += b;
        }
        if (!s.options.empty())
        {
            o += ", \"options\": [";
            for (size_t k = 0; k < s.options.size(); ++k)
                o += std::string(k ? ", " : "") + "[" + Json(s.options[k].first) + ", " + Json(s.options[k].second) + "]";
            o += "]";
        }
        o += "}";
    }
    return o + "]";
}

std::string LayoutJson()
{
    // `flbench layout-names`' lines: "<name> = <value>"
    const std::string text = benchreplay::LayoutNames();
    std::string o = "[";
    size_t at = 0;
    bool first = true;
    while (at < text.size())
    {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        const std::string line = text.substr(at, nl - at);
        at = nl + 1;
        const size_t eq = line.find(" = ");
        if (eq == std::string::npos)
            continue;
        o += std::string(first ? "" : ",\n") + "[" + Json(line.substr(0, eq)) + ", " + Json(line.substr(eq + 3)) + "]";
        first = false;
    }
    // then the live constants of the HUD code (core\ui\tune.h), by the names a layout line and Keep take
    for (const benchcore::Tune& t : benchcore::Tunes(g_root))
    {
        char b[32];
        snprintf(b, sizeof b, "%.6g", t.written);
        o += std::string(first ? "" : ",\n") + "[" + Json(t.id) + ", " + Json(b) + "]";
        first = false;
    }
    return o + "]";
}

// ---------------------------------------------------------------- any state (audit 321_ B5): the fields and their ranges
benchranges::Table g_ranges;
std::string g_rangesError; // the ranges file did not read: every member set is refused (fails closed)
benchgen::Texts g_texts;
void LoadRanges()
{
    std::string text;
    if (!ReadFile(g_root + "tools\\bench\\state_ranges.tsv", text))
        return void(g_rangesError = "tools\\bench\\state_ranges.tsv does not read");
    g_ranges = benchranges::ParseTable(text);
    benchgen::UseOptions(g_ranges);
    if (!g_ranges.errors.empty())
        g_rangesError = "state_ranges.tsv: " + g_ranges.errors[0];
}
// Every field of a record (state_ranges.h LeavesOf): [path, kind, value, valid, play, unit, source, verdict]
std::string FieldsJson(const hud2state::StateDoc& doc)
{
    const std::vector<benchranges::Leaf> leaves = benchranges::LeavesOf(doc.in, doc.draw, doc.st);
    std::string o = "[";
    for (size_t i = 0; i < leaves.size(); ++i)
    {
        const benchranges::Leaf& f = leaves[i];
        const benchranges::Row* r = benchranges::Find(g_ranges, f.path);
        char num[32];
        snprintf(num, sizeof num, "%.9g", f.num);
        const std::string value = f.kind == 's' || f.kind == 'w' ? f.text : num;
        o += std::string(i ? ",\n" : "") + "[" + Json(f.path) + ", \"" + f.kind + "\", " + Json(value) + ", " +
             Json(benchranges::RangeText(g_ranges, r, f.path, false)) + ", " + Json(benchranges::RangeText(g_ranges, r, f.path, true)) + ", " +
             Json(r ? r->unit : "") + ", " + Json(r ? r->source : "") + ", " + Json(benchranges::VerdictName(benchranges::Judge(g_ranges, r, f))) + "]";
    }
    return o + "]";
}
std::string GensJson()
{
    std::string o = "{\"texts\": " + std::string(g_texts.empty() ? "false" : "true") + ", \"gens\": [";
    const std::vector<benchgen::Gen> list = benchgen::List();
    for (size_t i = 0; i < list.size(); ++i)
        o += std::string(i ? ", " : "") + "[" + Json(list[i].name) + ", " + Json(list[i].about) + "]";
    o += "], \"shapes\": [";
    for (size_t i = 0; i < 8; ++i)
        o += std::string(i ? ", " : "") + "[" + Json(std::to_string(benchgen::kShapes[i].w) + "x" + std::to_string(benchgen::kShapes[i].h)) + ", " +
             Json(benchgen::kShapes[i].name) + "]";
    return o + "]}";
}

// ---------------------------------------------------------------- a draw
// The request's lines: "rec <path>", "size WxH", "gen <generator>", "set <name>=<value>", "layout <name>=<value>" (the same
// lines a saved variant holds). A generator's member sets come before the lines' own (stategen.h), so an edit wins.
struct Ask
{
    std::string rec;
    benchreplay::Overrides ov;
    std::vector<std::pair<std::string, std::string>> layoutKv;
    std::vector<std::string> gens;
    benchedit::Tunes tunes; // `layout tune.<name>@<file>:<line>=<value>`: a live constant (core\ui\tune.h)
};
bool ParseAsk(const std::string& body, Ask& a, std::string& why)
{
    size_t at = 0;
    while (at < body.size())
    {
        size_t nl = body.find('\n', at);
        if (nl == std::string::npos)
            nl = body.size();
        std::string line = body.substr(at, nl - at);
        at = nl + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        const size_t sp = line.find(' ');
        const std::string k = line.substr(0, sp), v = sp == std::string::npos ? "" : line.substr(sp + 1);
        if (k == "rec")
            a.rec = v;
        else if (k == "size")
        {
            if (sscanf_s(v.c_str(), "%dx%d", &a.ov.w, &a.ov.h) != 2 || a.ov.w < 100 || a.ov.h < 100 || a.ov.w > 16384 || a.ov.h > 16384)
                return why = "size " + v + ": WxH, 100..16384 a side", false;
        }
        else if (k == "set")
        {
            if (!benchreplay::ParseSet(v, a.ov, why))
                return false;
        }
        else if (k == "gen")
            a.gens.push_back(v);
        else if (k == "layout")
        {
            const size_t eq = v.find('=');
            char* end = nullptr;
            const std::string num = eq == std::string::npos ? "" : v.substr(eq + 1);
            strtod(num.c_str(), &end);
            if (num.empty() || !end || *end)
                return why = "layout " + v + ": <name>=<number>", false;
            if (v.rfind("tune.", 0) == 0)
                a.tunes.push_back({v.substr(0, eq), static_cast<float>(atof(num.c_str()))});
            else
                a.layoutKv.push_back({v.substr(0, eq), num});
        }
        else
            return why = "unknown line: " + line, false;
    }
    if (!a.layoutKv.empty())
    {
        std::string text = "{";
        for (size_t i = 0; i < a.layoutKv.size(); ++i)
            text += (i ? ", " : "") + Json(a.layoutKv[i].first) + ": " + a.layoutKv[i].second;
        text += "}";
        if (!benchreplay::ReadLayout(text, a.ov.layout, why))
            return false;
    }
    return true;
}

std::string ListOf(const hud2state::StateDoc& doc, const std::string& rel, const benchreplay::Run& run, const benchreplay::VariantOut& vo,
                   const std::string& variant, bool patch, std::string& err)
{
    fldl::Meta meta;
    meta.state = doc.state, meta.variant = variant, meta.buildGame = doc.build, meta.buildBench = g_benchBuild, meta.priv = true;
    meta.record = rel.substr(rel.find_last_of('\\') + 1), meta.inputs = doc.list.inputs;
    std::string list;
    if (!fldl::ListJson(meta, run.underDrawn ? &run.under : nullptr, run.over, {}, list, err))
        return "";
    if (patch && !AddHolesAndHot(list, run, vo))
        return err = "the list writer's form is not the one the bench patches", "";
    return list;
}

std::string Draw(const std::string& body)
{
    const auto t0 = std::chrono::steady_clock::now();
    Ask a;
    std::string why;
    if (!ParseAsk(body, a, why))
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    const hud2state::StateDoc* doc = Doc(a.rec, why);
    if (!doc)
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    // the generators' sets first, then the lines' own; every member set judged by its field's range (state_ranges.tsv):
    // refused outside what the code takes, marked outside what play reaches
    std::vector<std::string> reach;
    {
        benchgen::Sets all;
        for (const std::string& g : a.gens)
        {
            benchgen::Sets sets;
            if (!benchgen::Make(g, doc->st.m, g_texts, sets, why))
                return "{\"ok\": false, \"error\": " + Json(why) + "}";
            all.insert(all.end(), sets.begin(), sets.end());
        }
        all.insert(all.end(), a.ov.set.begin(), a.ov.set.end());
        a.ov.set = all;
        std::vector<benchranges::Leaf> leaves;
        for (const auto& kv : a.ov.set)
        {
            if (!benchreplay::IsMember(kv.first))
                continue;
            if (!g_rangesError.empty())
                return "{\"ok\": false, \"error\": " + Json(g_rangesError + ": no field can be set") + "}";
            if (leaves.empty())
                leaves = benchranges::LeavesOf(doc->in, doc->draw, doc->st);
            std::string refuse;
            const std::string mark = benchranges::JudgeSet(g_ranges, leaves, kv.first, kv.second, refuse);
            if (!refuse.empty())
                return "{\"ok\": false, \"error\": " + Json("refused: " + refuse) + "}";
            if (mark.find("not reachable in play") != std::string::npos)
                reach.push_back(kv.first + "=" + kv.second + mark);
        }
    }
    static auto before = std::make_unique<benchreplay::Run>(), after = std::make_unique<benchreplay::Run>();
    const int W = a.ov.w > 0 ? a.ov.w : doc->render.sw, H = a.ov.h > 0 ? a.ov.h : doc->render.sh;
    const bool recordedSize = W == doc->render.sw && H == doc->render.sh;
    const bool changes = !a.ov.set.empty() || !a.ov.layout.empty() || !a.tunes.empty();
    g_lastBefore = before.get(), g_lastAfter = changes ? after.get() : nullptr; // (/api/native draws them through the classic drawer)
    std::vector<std::string> lines, notes, diff;
    std::string verdict, listBefore, listAfter, err;
    benchreplay::VariantOut voBefore, vo;
    // before: the frame unchanged (at the recorded size the exact replay, judged against the game's list)
    if (recordedSize)
    {
        benchreplay::Replay(*doc, *before);
        if (before->ok)
        {
            std::string plain = ListOf(*doc, a.rec, *before, voBefore, "", false, err), gameList;
            benchreplay::Verdict v;
            const std::string dir = a.rec.substr(0, a.rec.find_last_of('\\') + 1);
            if (plain.empty())
                ++v.differences, v.lines.push_back("the bench's list: " + err);
            else if (!ReadFile(g_root + dir + doc->list.file, gameList))
                v.notes.push_back("no game list beside the record: not compared");
            else
                benchreplay::Compare(*doc, gameList, *before, plain, v, nullptr, &g_missing[a.rec]);
            verdict = v.partial ? "PARTIAL: an older recording (" + benchreplay::PartialNote(g_missing[a.rec]) +
                                      "), drawn with their defaults and not judged; record again"
                      : v.differences     ? "DIFFERS from what the game drew"
                      : v.fontDifferences ? "its font differs from the game's"
                      : gameList.empty()  ? "not compared (no game list)"
                                          : "EQUAL to what the game drew";
            for (size_t i = 0; i < v.lines.size() && i < 6; ++i)
                lines.push_back(v.lines[i]);
            voBefore.views = before->stepOut;
            listBefore = ListOf(*doc, a.rec, *before, voBefore, "", true, err);
            if (listBefore.empty())
                listBefore = plain;
        }
        benchreplay::Unbind();
        if (!before->ok)
        {
            verdict = "NOT EQUAL: this record does not replay exactly with today's code (" + before->error + "); drawn leniently, record again";
            benchreplay::ReplayVariant(*doc, benchreplay::Overrides(), *before, voBefore);
            if (before->ok)
                listBefore = ListOf(*doc, a.rec, *before, voBefore, "unchanged", true, err);
        }
    }
    else
    {
        benchreplay::Overrides sizeOnly;
        sizeOnly.w = W, sizeOnly.h = H;
        benchreplay::ReplayVariant(*doc, sizeOnly, *before, voBefore);
        if (before->ok)
            listBefore = ListOf(*doc, a.rec, *before, voBefore, "unchanged", true, err);
        verdict = "not compared (drawn at another size than recorded)";
        for (const std::string& s : voBefore.notes)
            notes.push_back(s);
    }
    if (!before->ok || listBefore.empty())
        return "{\"ok\": false, \"error\": " + Json("the unchanged frame: " + (before->ok ? err : before->error)) + "}";
    if (changes)
    {
        // the live constants asked for hold for this replay only
        std::vector<std::string> tuneLines;
        for (const auto& t : a.tunes)
        {
            float written = 0;
            for (const benchcore::Tune& x : benchcore::Tunes(g_root))
                if (x.id == t.first)
                    written = x.written;
            if (!benchcore::SetTune(g_root, t.first, t.second, why))
                return benchcore::ResetTunes(), "{\"ok\": false, \"error\": " + Json(why) + "}";
            char b[64];
            snprintf(b, sizeof b, " %.6g -> %.6g", written, t.second);
            tuneLines.push_back("constant " + t.first + b);
        }
        benchreplay::ReplayVariant(*doc, a.ov, *after, vo);
        benchcore::ResetTunes();
        vo.lines.insert(vo.lines.end(), tuneLines.begin(), tuneLines.end());
        if (!after->ok)
            return "{\"ok\": false, \"error\": " + Json(after->error) + "}";
        listAfter = ListOf(*doc, a.rec, *after, vo, "variant", true, err);
        if (listAfter.empty())
            return "{\"ok\": false, \"error\": " + Json("the changed frame: " + err) + "}";
        for (const std::string& s : vo.lines)
            lines.push_back(s);
        notes = vo.notes;
        benchreplay::ListRead ra, rb;
        size_t changed = 0;
        if (benchreplay::ReadList(listBefore, ra, err) && benchreplay::ReadList(listAfter, rb, err))
            benchreplay::DiffLists(ra, rb, diff, changed);
        else
            diff.push_back("not compared: " + err);
        if (!changed && diff.empty())
            diff.push_back("NOTHING changed: the change is not read in this state, or it equals the recorded value");
    }
    // the atlas: written when the kit made new pictures (a new text size, new glyphs), so the page reloads it only then
    if (!fldl::WriteAtlas(g_tmp + "\\replay_atlas", true, err))
        return "{\"ok\": false, \"error\": " + Json("the atlas: " + err) + "}";
    std::string atlasText;
    ReadFile(g_tmp + "\\replay_atlas.json", atlasText);
    if (atlasText != g_atlasText)
        g_atlasText = atlasText, ++g_atlasGen;
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    return "{\"ok\": true, \"w\": " + std::to_string(W) + ", \"h\": " + std::to_string(H) + ", \"recorded\": " +
           Json(std::to_string(doc->render.sw) + "x" + std::to_string(doc->render.sh)) + ", \"relayout\": " + (recordedSize ? "false" : "true") +
           ", \"verdict\": " + Json(verdict) + ", \"lines\": " + JsonList(lines) + ", \"reach\": " + JsonList(reach) + ", \"diff\": " + JsonList(diff) + ", \"notes\": " +
           JsonList(notes) + ", \"atlas\": " + std::to_string(g_atlasGen) + ", \"ms\": " + std::to_string(ms) + ",\n\"before\": " + listBefore +
           ",\n\"after\": " + (changes ? listAfter : std::string("null")) + "}";
}

// ---------------------------------------------------------------- the docked and NeuroNet pages (audit 296_ U3, 306_ U4; B5)
// The scene library (research\experience\bench\scenes\<target>\<walk>\<size>\*.flpage.json, tests\game\base_pages.ps1 and
// tests\game\nn_pages.ps1 take them) listed, and one scene drawn by its page's real view (plugins\hud2_pages.h, `flbench pages`'
// replay) and compared with the game's slice of the pass beside it: the window shows the bench's drawing and the verdict.
void FindScenes(const std::string& rel, int depth, std::vector<std::pair<std::string, long long>>& out)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((g_root + rel + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::string> dirs;
    do
    {
        const std::string n = fd.cFileName;
        if (n == "." || n == "..")
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            dirs.push_back(n);
        else if (n.size() > 12 && n.compare(n.size() - 12, 12, ".flpage.json") == 0)
            out.push_back({rel + "\\" + n, MTime(fd)});
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (depth < 4)
        for (const std::string& d : dirs)
            FindScenes(rel + "\\" + d, depth + 1, out);
}
std::string ScenesJson()
{
    std::vector<std::pair<std::string, long long>> scenes;
    FindScenes("research\\experience\\bench\\scenes", 0, scenes);
    std::sort(scenes.begin(), scenes.end());
    std::string o = "[";
    for (size_t i = 0; i < scenes.size(); ++i)
        o += std::string(i ? ",\n" : "") + "[" + Json(scenes[i].first) + ", " + std::to_string(scenes[i].second) + "]";
    return o + "]";
}
bool SafeScene(const std::string& rel)
{
    return rel.rfind("research\\experience\\bench\\scenes\\", 0) == 0 && rel.find("..") == std::string::npos && rel.find(':') == std::string::npos &&
           rel.size() > 12 && rel.compare(rel.size() - 12, 12, ".flpage.json") == 0;
}
// the atlas written when the kit made new pictures, so the page reloads it only then
bool Atlas(std::string& err)
{
    if (!fldl::WriteAtlas(g_tmp + "\\replay_atlas", true, err))
        return false;
    std::string atlasText;
    ReadFile(g_tmp + "\\replay_atlas.json", atlasText);
    if (atlasText != g_atlasText)
        g_atlasText = atlasText, ++g_atlasGen;
    return true;
}
std::string PageJson(const std::string& rel)
{
    const auto t0 = std::chrono::steady_clock::now();
    if (!SafeScene(rel))
        return "{\"ok\": false, \"error\": " + Json("not a scene of the library: " + rel) + "}";
    std::string scene, game, list, err;
    if (!ReadFile(g_root + rel, scene))
        return "{\"ok\": false, \"error\": " + Json("cannot read " + rel) + "}";
    ReadFile(g_root + rel.substr(0, rel.size() - 12) + ".fldl.json", game); // (none: drawn, not compared)
    benchpages::Verdict v;
    benchpages::Replay(scene, game, v, &list);
    benchreplay::ListRead lr;
    if (!v.ok || list.empty())
        return "{\"ok\": false, \"error\": " + Json(v.old ? "OLD: the scene was written on another field list than this bench's; record the walk again"
                                                         : "not drawn: " + (v.lines.empty() ? std::string("no reason given") : v.lines[0])) + "}";
    if (!benchreplay::ReadList(list, lr, err))
        return "{\"ok\": false, \"error\": " + Json("the bench's list: " + err) + "}";
    if (!Atlas(err))
        return "{\"ok\": false, \"error\": " + Json("the atlas: " + err) + "}";
    const std::string verdict = v.partial ? "PARTIAL: an older scene, drawn with its new members' defaults; not judged"
                                : game.empty() ? "not compared (no game list beside the scene)"
                                : v.differences ? "DIFFERS from what the game drew (" + std::to_string(v.differences) + " differences)"
                                : v.exact       ? "EQUAL to what the game drew (bit for bit)"
                                                : "EQUAL to what the game drew";
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    return "{\"ok\": true, \"page\": " + Json(v.page) + ", \"w\": " + std::to_string(lr.w) + ", \"h\": " + std::to_string(lr.h) +
           ", \"verdict\": " + Json(verdict) + ", \"lines\": " + JsonList(v.lines) + ", \"holes\": " + JsonList(v.holes) + ", \"notes\": " +
           JsonList(v.notes) + ", \"atlas\": " + std::to_string(g_atlasGen) + ", \"ms\": " + std::to_string(ms) + ",\n\"list\": " + list + "}";
}
// A press into a scene (plugins\hud2_press.h, bench logic unit 1): the page's own input run on the scene's model, its view drawn
// again from the new model and compared with the scene's own list (what the presses changed), or with `expect`'s, another
// scene of the walk (its page's model fields too: "same" or each that differs). Pressed, never proven: the game's answers to
// what the page sent are not in it (need_game).
std::string PressJson(const std::string& rel, const std::string& keys, const std::string& expect)
{
    const auto t0 = std::chrono::steady_clock::now();
    auto fail = [](const std::string& why) { return "{\"ok\": false, \"error\": " + Json(why) + "}"; };
    if (!SafeScene(rel))
        return fail("not a scene of the library: " + rel);
    if (!expect.empty() && !SafeScene(expect))
        return fail("expect: not a scene of the library: " + expect);
    std::string scene, game, list, err, expectScene;
    if (!ReadFile(g_root + rel, scene))
        return fail("cannot read " + rel);
    if (!expect.empty() && !ReadFile(g_root + expect, expectScene))
        return fail("cannot read " + expect);
    benchpress::Result pr, pe;
    if (!benchpress::Press(scene, keys, pr, expect.empty() ? nullptr : &expectScene))
        return fail("not pressed: " + pr.error);
    std::string fields = "null";
    if (!expect.empty())
    {
        if (!benchpress::Press(expectScene, "", pe))
            return fail("expect: " + pe.error);
        if (pe.page != pr.page)
            return fail("expect: a scene of page " + pe.page + ", the pressed one is " + pr.page);
        const auto& now = pr.steps.empty() ? pr.before : pr.steps.back().model;
        std::vector<std::string> differ;
        for (const auto& f : now)
            for (const auto& e : pe.before)
                if (e.first == f.first && e.second != f.second)
                    differ.push_back(f.first + ": pressed " + f.second + ", expected " + e.second);
        fields = JsonList(differ);
    }
    const std::string against = expect.empty() ? rel : expect;
    ReadFile(g_root + against.substr(0, against.size() - 12) + ".fldl.json", game);
    benchpages::Verdict v;
    benchpages::Replay(pr.scene, game, v, &list);
    benchreplay::ListRead lr;
    if (!v.ok || list.empty())
        return fail("pressed, not drawn: " + (v.lines.empty() ? std::string("no reason given") : v.lines[0]));
    if (!benchreplay::ReadList(list, lr, err))
        return fail("the bench's list: " + err);
    if (!Atlas(err))
        return fail("the atlas: " + err);
    const std::string what = expect.empty() ? "the scene before the presses" : "the expected scene";
    const std::string verdict = game.empty() ? "pressed; not compared (no game list beside " + what + ")"
                                : v.differences ? "pressed; the drawing DIFFERS from the game's drawing of " + what + " (" + std::to_string(v.differences) + " differences)"
                                                : "pressed; the drawing EQUALS the game's drawing of " + what;
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    return "{\"ok\": true, " + benchpress::JsonMembers(pr) + ",\n\"fields_differ\": " + fields + ", \"w\": " + std::to_string(lr.w) + ", \"h\": " +
           std::to_string(lr.h) + ", \"verdict\": " + Json(verdict) + ", \"lines\": " + JsonList(v.lines) + ", \"holes\": " + JsonList(v.holes) +
           ", \"draw_notes\": " + JsonList(v.notes) + ", \"atlas\": " + std::to_string(g_atlasGen) + ", \"ms\": " + std::to_string(ms) + ",\n\"list\": " + list + "}";
}

// ---------------------------------------------------------------- edit on the picture (audit 321_ unit B6; edit.h)
// The measured reads of the state drawn (which numbers move which panel), kept for the drags that follow: measured again
// when the record, the size or a setting changes (a layout number or a constant changed by a drag keeps them: the rates
// are the state's).
std::string AskKey(const std::string& body)
{
    std::string k;
    size_t at = 0;
    while (at < body.size())
    {
        size_t nl = body.find('\n', at);
        if (nl == std::string::npos)
            nl = body.size();
        const std::string line = body.substr(at, nl - at);
        at = nl + 1;
        if (line.rfind("layout ", 0) != 0)
            k += line + "\n";
    }
    return k;
}
std::string g_readsKey;
int g_readsGen = -1;
benchedit::ReadsOut g_reads;
const benchedit::ReadsOut* ReadsFor(const std::string& body, const Ask& a, const hud2state::StateDoc& doc, bool fresh)
{
    const std::string key = AskKey(body);
    if (fresh || key != g_readsKey || g_readsGen != benchcore::Generation() || !g_reads.ok)
    {
        g_reads = benchedit::Measure(doc, a.ov, a.tunes, g_root);
        g_readsKey = key, g_readsGen = benchcore::Generation();
    }
    return &g_reads;
}
std::string ReadsReply(const std::string& body, bool fresh)
{
    Ask a;
    std::string why;
    if (!ParseAsk(body, a, why))
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    const hud2state::StateDoc* doc = Doc(a.rec, why);
    if (!doc)
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    return benchedit::ReadsJson(*ReadsFor(body, a, *doc, fresh));
}
// a drag: the numbers it changes, at the values the window then draws with
struct NowCtx
{
    const Ask* a;
};
float NowOf(const std::string& name, float fallback, void* ctx)
{
    const Ask& a = *static_cast<NowCtx*>(ctx)->a;
    for (const auto& kv : a.layoutKv)
        if (kv.first == name)
            return static_cast<float>(atof(kv.second.c_str()));
    for (const auto& t : a.tunes)
        if (t.first == name)
            return t.second;
    return fallback;
}
std::string DragReply(const std::string& body, const std::string& query)
{
    Ask a;
    std::string why;
    if (!ParseAsk(body, a, why))
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    const hud2state::StateDoc* doc = Doc(a.rec, why);
    if (!doc)
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    const benchedit::ReadsOut* r = ReadsFor(body, a, *doc, false);
    if (!r->ok)
        return benchedit::ReadsJson(*r);
    // the rates were measured at the values the record's own numbers hold; a drag from a changed value starts from it
    NowCtx ctx{&a};
    std::vector<benchedit::Change> ch;
    const std::string edge = Query(query, "edge").empty() ? "move" : Query(query, "edge");
    if (!benchedit::DragMeasured(*doc, a.ov, a.tunes, g_root, *r, Query(query, "panel"), edge, static_cast<float>(atof(Query(query, "dx").c_str())),
                                 static_cast<float>(atof(Query(query, "dy").c_str())), &NowOf, &ctx, ch, why))
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    std::string o = "{\"ok\": true, \"changes\": [";
    for (size_t i = 0; i < ch.size(); ++i)
    {
        float step = 0;
        for (const benchedit::PanelReads& p : r->panels)
            for (const benchedit::Rate& rt : p.numbers)
                if (rt.name == ch[i].name)
                    step = rt.step;
        o += std::string(i ? ", " : "") + "{\"name\": " + Json(ch[i].name) + ", \"was\": " + Json(benchedit::Typed(ch[i].was, step < 1 ? 0.001f : 1)) +
             ", \"now\": " + Json(benchedit::Typed(ch[i].now, step < 1 ? 0.001f : 1)) + "}";
    }
    return o + "]}";
}

// Keep: the ask's layout numbers and constants written into the sources (keep.py; `write=1`), or only the diff
bool RunCapture(const std::string& cmd, std::string& out, DWORD& code)
{
    const std::string file = g_tmp + "\\keep_out.txt";
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE h = CreateFileA(file.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    STARTUPINFOA si = {};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = h;
    PROCESS_INFORMATION pi = {};
    std::string line = cmd;
    const BOOL ok = CreateProcessA(nullptr, &line[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, g_root.c_str(), &si, &pi);
    CloseHandle(h);
    if (!ok)
        return false;
    WaitForSingleObject(pi.hProcess, 120000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return ReadFile(file, out);
}
std::string KeepReply(const std::string& body, bool write)
{
    Ask a;
    std::string why;
    if (!ParseAsk(body, a, why))
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    std::string args;
    for (const auto& kv : a.layoutKv)
        args += " \"" + kv.first + "=" + kv.second + "\"";
    for (const auto& t : a.tunes)
    {
        char b[32];
        snprintf(b, sizeof b, "%.6g", t.second);
        args += " \"" + t.first + "=" + b + "\"";
    }
    if (args.empty())
        return "{\"ok\": false, \"error\": \"nothing to keep: no layout number or constant is changed\"}";
    const std::string py = g_root + "research\\tools\\ocr\\.venv\\Scripts\\python.exe";
    const std::string cmd = "\"" + py + "\" -I \"" + g_root + "tools\\bench\\keep.py\" --json" + (write ? " --record \"" + g_root + "research\\experience\\bench\\keep\"" : std::string(" --dry")) + args;
    std::string out;
    DWORD code = 1;
    if (!RunCapture(cmd, out, code))
        return "{\"ok\": false, \"error\": " + Json("Keep did not run (" + py + ")") + "}";
    const size_t brace = out.find('{');
    return brace == std::string::npos ? "{\"ok\": false, \"error\": " + Json("Keep said: " + out) + "}" : out.substr(brace);
}

// ---------------------------------------------------------------- sequences (audit 321_ unit B4; timeline.h): the time strip
// The timelines (tools\bench\timelines\, research\experience\bench\timelines\) and the clips (every state with two
// frames or more in a folder under research\experience\bench\record, the kept seconds' `kept` folders too) the window
// lists; one run kept (the last asked): its report as `flbench seq --json --frames` gives it, and any frame drawn again.
void FindTimelines(const std::string& rel, std::vector<std::pair<std::string, long long>>& out)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((g_root + rel + "\\*.timeline.json").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
        out.push_back({rel + "\\" + fd.cFileName, MTime(fd)});
    while (FindNextFileA(h, &fd));
    FindClose(h);
}
void FindClipDirs(const std::string& rel, int depth, std::vector<std::pair<std::string, long long>>& out)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((g_root + rel + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    bool records = false;
    std::vector<std::pair<std::string, long long>> dirs;
    do
    {
        const std::string n = fd.cFileName;
        if (n == "." || n == "..")
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            dirs.push_back({n, MTime(fd)});
        else if (n.size() > 13 && n.compare(n.size() - 13, 13, ".flstate.json") == 0 && n.find("_f2.") != std::string::npos)
            records = true; // (a third frame: a clip)
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (records)
        out.push_back({rel, 0});
    if (depth < 3)
        for (const auto& d : dirs)
            FindClipDirs(rel + "\\" + d.first, depth + 1, out);
}
bool SafeSeq(const std::string& rel)
{
    return !rel.empty() && rel.find("..") == std::string::npos && rel.find(':') == std::string::npos && rel[0] != '\\' && rel[0] != '/';
}
std::string SeqsJson()
{
    std::vector<std::pair<std::string, long long>> tls, dirs;
    FindTimelines("tools\\bench\\timelines", tls);
    FindTimelines("research\\experience\\bench\\timelines", tls);
    FindClipDirs("research\\experience\\bench\\record", 0, dirs);
    std::string o = "[";
    bool first = true;
    for (const auto& t : tls)
    {
        std::string text, why, about;
        benchtime::Timeline tl;
        if (ReadFile(g_root + t.first, text) && benchtime::ReadTimeline(text, g_root + t.first, tl, why))
            about = tl.about;
        else
            about = "does not read: " + why;
        o += std::string(first ? "" : ",\n") + "{\"kind\": \"timeline\", \"rel\": " + Json(t.first) + ", \"name\": " +
             Json(t.first.substr(t.first.find_last_of('\\') + 1)) + ", \"about\": " + Json(about) + ", \"subject\": " + Json(tl.subject) + "}";
        first = false;
    }
    for (const auto& d : dirs)
        for (const auto& c : benchtime::ClipsIn(g_root + d.first, 3))
        {
            o += std::string(first ? "" : ",\n") + "{\"kind\": \"clip\", \"rel\": " + Json(d.first + "|" + c.first) + ", \"name\": " +
                 Json(c.first) + ", \"run\": " + Json(d.first.substr(strlen("research\\experience\\bench\\record\\"))) +
                 ", \"frames\": " + std::to_string(c.second.size()) + "}";
            first = false;
        }
    // the transition watcher's and the silent engine's runs (watch_view.h): each transition, and each run's whole walk
    const std::string watched = benchwatch::ViewList(g_root);
    if (!watched.empty())
        o += std::string(first ? "" : ",\n") + watched;
    return o + "]";
}
// a watcher's sequence: "watch|<run folder>|<transition or *>"
bool WatchRel(const std::string& rel, std::string& run, std::string& tag)
{
    if (rel.rfind("watch|", 0) != 0)
        return false;
    const size_t bar = rel.find('|', 6);
    if (bar == std::string::npos)
        return false;
    run = rel.substr(6, bar - 6), tag = rel.substr(bar + 1);
    return true;
}
struct SeqRun
{
    std::string rel;
    std::unique_ptr<benchtime::Result> res;
    std::vector<std::string> records; // a clip's (relative to the root)
};
SeqRun g_seq;

std::string SeqRunJson(const std::string& rel)
{
    if (!SafeSeq(rel))
        return "{\"ok\": false, \"error\": " + Json("not a sequence: " + rel) + "}";
    std::string run, tag;
    if (WatchRel(rel, run, tag)) // (a watcher's run: judged again with nothing written; its pictures by /api/seqimg)
    {
        g_seq = SeqRun();
        g_seq.rel = rel;
        std::string why;
        const std::string rep = benchwatch::ViewJson(g_root, run, tag, why);
        return rep.empty() ? "{\"ok\": false, \"error\": " + Json(why) + "}" : "{\"ok\": true, \"report\": " + rep + "}";
    }
    g_seq = SeqRun();
    g_seq.rel = rel;
    g_seq.res = std::make_unique<benchtime::Result>();
    const size_t bar = rel.find('|');
    if (bar != std::string::npos) // a clip: <folder>|<state>
    {
        const std::string dir = rel.substr(0, bar), state = rel.substr(bar + 1);
        for (const auto& c : benchtime::ClipsIn(g_root + dir))
            if (c.first == state)
                for (const std::string& p : c.second)
                    g_seq.records.push_back(p.substr(g_root.size()));
        if (g_seq.records.empty())
            return "{\"ok\": false, \"error\": " + Json("no clip " + state + " in " + dir) + "}";
        std::vector<std::string> abs;
        for (const std::string& r : g_seq.records)
            abs.push_back(g_root + r);
        benchtime::RunClip(abs, benchseq::Rules(), {}, *g_seq.res);
    }
    else
    {
        if (rel.size() < 15 || rel.compare(rel.size() - 14, 14, ".timeline.json") != 0)
            return "{\"ok\": false, \"error\": " + Json("not a timeline: " + rel) + "}";
        std::string text, why;
        benchtime::Timeline tl;
        if (!ReadFile(g_root + rel, text))
            return "{\"ok\": false, \"error\": " + Json("cannot read " + rel) + "}";
        if (!benchtime::ReadTimeline(text, g_root + rel, tl, why))
            return "{\"ok\": false, \"error\": " + Json(rel + ": " + why) + "}";
        benchtime::RunTimeline(tl, g_root, true, *g_seq.res);
    }
    return "{\"ok\": true, \"report\": " + benchtime::ReportJson(*g_seq.res, rel.substr(rel.find_last_of("\\|") + 1), true) + "}";
}

std::string SeqFrameJson(int k)
{
    if (!g_seq.res)
        return "{\"ok\": false, \"error\": \"no sequence run yet\"}";
    const benchtime::Result& r = *g_seq.res;
    if (k < 0 || k >= static_cast<int>(r.frames.size()))
        return "{\"ok\": false, \"error\": \"no such frame\"}";
    static auto run = std::make_unique<benchreplay::Run>();
    std::string why, list, err, panel;
    fldl::Meta meta;
    meta.priv = true, meta.buildBench = g_benchBuild, meta.variant = "frame" + std::to_string(k);
    if (!g_seq.records.empty())
    {
        const std::string& rel = g_seq.records[static_cast<size_t>(k)];
        const hud2state::StateDoc* doc = Doc(rel, why);
        if (!doc)
            return "{\"ok\": false, \"error\": " + Json(why) + "}";
        benchreplay::Replay(*doc, *run);
        benchreplay::VariantOut vo;
        if (!run->ok)
            benchreplay::Unbind(), benchreplay::ReplayVariant(*doc, benchreplay::Overrides(), *run, vo);
        else
            vo.views = run->stepOut;
        benchreplay::Unbind();
        if (!run->ok)
            return "{\"ok\": false, \"error\": " + Json(run->error) + "}";
        list = ListOf(*doc, rel, *run, vo, meta.variant, true, err);
    }
    else
    {
        if (static_cast<size_t>(k) >= r.snaps.size())
            return "{\"ok\": false, \"error\": \"this timeline draws no picture (its subject is not the flight HUD)\"}";
        const benchtime::Snap& s = *r.snaps[static_cast<size_t>(k)];
        if (!benchtime::DrawSnap(s, *run, why))
            return "{\"ok\": false, \"error\": " + Json(why) + "}";
        if (s.panel)
        {
            char b[160];
            snprintf(b, sizeof b, ", \"panel\": [%.1f, %.1f, %.1f, %.1f]", s.dialogue.x0 * r.w, s.dialogue.y0 * r.h, s.dialogue.x1 * r.w,
                     s.dialogue.y1 * r.h);
            panel = b;
        }
        meta.state = "timeline";
        if (!fldl::ListJson(meta, nullptr, run->over, {}, list, err))
            list.clear();
    }
    if (list.empty())
        return "{\"ok\": false, \"error\": " + Json("the list: " + err) + "}";
    if (!fldl::WriteAtlas(g_tmp + "\\replay_atlas", true, err))
        return "{\"ok\": false, \"error\": " + Json("the atlas: " + err) + "}";
    std::string atlasText;
    ReadFile(g_tmp + "\\replay_atlas.json", atlasText);
    if (atlasText != g_atlasText)
        g_atlasText = atlasText, ++g_atlasGen;
    return "{\"ok\": true, \"w\": " + std::to_string(r.w) + ", \"h\": " + std::to_string(r.h) + ", \"k\": " + std::to_string(k) +
           ", \"atlas\": " + std::to_string(g_atlasGen) + panel + ",\n\"list\": " + list + "}";
}

// ---------------------------------------------------------------- saved variants: research\experience\bench\variants\<name>.variant.txt
std::string VariantDir() { return g_root + "research\\experience\\bench\\variants"; }
bool SafeName(const std::string& n)
{
    if (n.empty() || n.size() > 80)
        return false;
    for (char c : n)
        if (!isalnum(static_cast<unsigned char>(c)) && c != ' ' && c != '-' && c != '_')
            return false;
    return n[0] != ' ';
}
std::string VariantsJson()
{
    std::vector<std::pair<long long, std::string>> v;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((VariantDir() + "\\*.variant.txt").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
            v.push_back({MTime(fd), std::string(fd.cFileName).substr(0, strlen(fd.cFileName) - 12)});
        while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i)
        o += std::string(i ? ", " : "") + "{\"name\": " + Json(v[i].second) + ", \"time\": " + std::to_string(v[i].first) + "}";
    return o + "]";
}

// ---------------------------------------------------------------- kept looks (audit 344_ 2.4, picture 7b; review.h)
// A kept look: one recorded moment's draw list as it was last kept (research\experience\bench\looks\<rec>.fldl.json) and the
// layout numbers and constants it was drawn with then (<rec>.layout.txt). `flbench looks` (POST /api/looks) draws each moment of the
// set again now and writes one result file naming every look that draws differently (a first run keeps them all). The set: the
// moments the sweep's committed baseline is taken over (sweep_baseline.tsv "# records:"), so a newer recording never moves it.
std::string LooksDir() { return g_root + "research\\experience\\bench\\looks"; }
std::string LookFile(const std::string& rec)
{
    std::string n = rec;
    for (char& c : n)
        if (c == '\\' || c == '/' || c == ':')
            c = '~';
    return LooksDir() + "\\" + n;
}
std::string LayoutSnapshot()
{
    std::string o = benchreplay::LayoutNames();
    for (const benchcore::Tune& t : benchcore::Tunes(g_root))
    {
        char b[32];
        snprintf(b, sizeof b, "%.6g", t.written);
        o += t.id + " = " + b + "\n";
    }
    return o;
}
std::map<std::string, std::string> LayoutMap(const std::string& text)
{
    std::map<std::string, std::string> m;
    size_t at = 0;
    while (at < text.size())
    {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        std::string line = text.substr(at, nl - at);
        at = nl + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t eq = line.find(" = ");
        if (eq != std::string::npos)
            m[line.substr(0, eq)] = line.substr(eq + 3);
    }
    return m;
}
// the moment drawn now, unchanged: its list (empty and why when it does not draw)
std::string ListNow(const std::string& rec, std::string& why)
{
    const std::string d = Draw("rec " + rec + "\n");
    const size_t a = d.find("\"before\": "), b = d.find(",\n\"after\": ");
    if (d.rfind("{\"ok\": true", 0) != 0 || a == std::string::npos || b == std::string::npos || b < a)
        return why = d, "";
    return d.substr(a + 10, b - a - 10);
}
// a glyph's texture is named by its font set, and a set by the order the program met it ("AgencyFB-22-700", then "...700.3" once
// another size drew the same face again: the same glyphs, fldl_write's "print"); a look is held against its kept one with that
// order taken out, so a draw at another size before never reads as a changed look
void SetOrderOut(benchreplay::ListRead& l)
{
    for (benchreplay::ListPass* p : {&l.under, &l.over})
        for (benchreplay::ListLayer& layer : p->layers)
            for (std::string& t : layer.tex)
            {
                const size_t colon = t.find(':');
                size_t dot = colon == std::string::npos ? std::string::npos : t.rfind('.', colon);
                if (dot == std::string::npos || dot + 1 >= colon)
                    continue;
                bool digits = true;
                for (size_t i = dot + 1; i < colon; ++i)
                    digits &= isdigit(static_cast<unsigned char>(t[i])) != 0;
                if (digits)
                    t.erase(dot, colon - dot);
            }
}
std::string LooksFolder()
{
    std::string text;
    ReadFile(g_root + "tools\\bench\\sweep_baseline.tsv", text);
    const size_t at = text.find("# records: ");
    if (at == std::string::npos)
        return "";
    std::string f = text.substr(at + 11, text.find('\n', at) - at - 11);
    while (!f.empty() && (f.back() == '\r' || f.back() == ' '))
        f.pop_back();
    return f;
}
std::string LooksRun(const std::string& who)
{
    const std::string folder = LooksFolder();
    if (folder.empty())
        return "{\"ok\": false, \"error\": \"tools\\\\bench\\\\sweep_baseline.tsv names no records\"}";
    std::vector<Rec> recs;
    FindRecords(folder, folder, "", 0, recs, 1);
    if (recs.empty())
        return "{\"ok\": false, \"error\": " + Json("no recorded moments in " + folder) + "}";
    CreateDirectoryA((g_root + "research\\experience\\bench").c_str(), nullptr);
    CreateDirectoryA(LooksDir().c_str(), nullptr);
    const std::string layout = LayoutSnapshot();
    benchreview::Result res;
    res.kind = "looks", res.what = "Kept looks, after a code change", res.run = who.empty() ? "flbench looks" : who;
    size_t first = 0, same = 0, failed = 0;
    for (const Rec& r : recs)
    {
        std::string why, kept;
        const std::string now = ListNow(r.rel, why);
        if (now.empty())
        {
            ++failed;
            continue;
        }
        if (!ReadFile(LookFile(r.rel) + ".fldl.json", kept))
        {
            fldl::WriteFile(LookFile(r.rel) + ".fldl.json", now);
            fldl::WriteFile(LookFile(r.rel) + ".layout.txt", layout);
            ++first;
            continue;
        }
        benchreplay::ListRead ka, kb;
        std::vector<std::string> lines;
        size_t changed = 0;
        if (!benchreplay::ReadList(kept, ka, why) || !benchreplay::ReadList(now, kb, why))
        {
            ++failed;
            continue;
        }
        SetOrderOut(ka), SetOrderOut(kb);
        benchreplay::DiffLists(ka, kb, lines, changed);
        if (changed)
            res.looks.push_back({r.rel, static_cast<long long>(changed)});
        else
            ++same;
    }
    res.much = std::to_string(recs.size()) + " moments";
    res.ok = res.looks.empty() && !failed;
    res.result = !res.looks.empty() ? std::to_string(res.looks.size()) + (res.looks.size() == 1 ? " look" : " looks") + " changed, not asked for"
                 : first ? std::to_string(first) + " looks kept for the first time"
                         : "all " + std::to_string(same) + " as kept";
    if (failed)
        res.result += "; " + std::to_string(failed) + " did not draw";
    std::string name, err;
    if (!benchreview::WriteResult(g_root, res, name, err))
        return "{\"ok\": false, \"error\": " + Json(err) + "}";
    return "{\"ok\": true, \"id\": " + Json(name) + ", \"moments\": " + std::to_string(recs.size()) + ", \"changed\": " + std::to_string(res.looks.size()) +
           ", \"first\": " + std::to_string(first) + ", \"same\": " + std::to_string(same) + ", \"failed\": " + std::to_string(failed) + ", \"result\": " +
           Json(res.result) + "}";
}
// one look: the kept list and the list now, and what the bench can name as its cause (the layout numbers and constants that
// differ from the ones it was kept with)
std::string LookJson(const std::string& rec)
{
    if (!SafeRel(rec))
        return "{\"ok\": false, \"error\": " + Json("not a recorded state: " + rec) + "}";
    std::string kept, keptLayout, why;
    if (!ReadFile(LookFile(rec) + ".fldl.json", kept))
        return "{\"ok\": false, \"error\": " + Json("no kept look of " + rec + " (flbench looks keeps them)") + "}";
    ReadFile(LookFile(rec) + ".layout.txt", keptLayout);
    const std::string now = ListNow(rec, why);
    if (now.empty())
        return "{\"ok\": false, \"error\": " + Json("the moment does not draw now: " + why) + "}";
    const auto a = LayoutMap(keptLayout), b = LayoutMap(LayoutSnapshot());
    std::string cause;
    for (const auto& kv : b)
    {
        auto k = a.find(kv.first);
        if (k != a.end() && k->second != kv.second)
            cause += std::string(cause.empty() ? "" : ", ") + "{\"name\": " + Json(kv.first) + ", \"kept\": " + Json(k->second) + ", \"now\": " + Json(kv.second) + "}";
    }
    return "{\"ok\": true, \"rec\": " + Json(rec) + ", \"atlas\": " + std::to_string(g_atlasGen) + ", \"cause\": [" + cause + "],\n\"kept\": " + kept +
           ",\n\"now\": " + now + "}";
}
std::string LookDecide(const std::string& id, const std::string& rec, const std::string& how)
{
    std::string err, why;
    if (!SafeRel(rec))
        return "{\"ok\": false, \"error\": " + Json("not a recorded state: " + rec) + "}";
    if (how == "kept") // (the look drawn now becomes the kept one, with the numbers it is drawn with)
    {
        const std::string now = ListNow(rec, why);
        if (now.empty())
            return "{\"ok\": false, \"error\": " + Json("the moment does not draw now: " + why) + "}";
        if (!fldl::WriteFile(LookFile(rec) + ".fldl.json", now) || !fldl::WriteFile(LookFile(rec) + ".layout.txt", LayoutSnapshot()))
            return "{\"ok\": false, \"error\": \"cannot write the kept look\"}";
    }
    const std::string o = benchreview::DecideLook(g_root, id, rec, how, err);
    return o.empty() ? "{\"ok\": false, \"error\": " + Json(err) + "}" : o;
}

// ---------------------------------------------------------------- the games (audit 344_ 2.1 picture 5, unit 5; E4's classic\install.h)
// The game folders the picker lists: the bench's own install, the places tools\bench\game_places.tsv names (each a folder
// that is a game, or holds games one level down), and the folders the maintainer added (research\experience\bench\games.tsv). Each
// read by E4's ReadInstall from its own files; the proof's state from the proof store (ProofStatus).
std::string g_switchTo; // a game chosen in the window: the server ends with the restart code and the launcher starts it on it
std::chrono::steady_clock::time_point g_switchAt;
std::string GamesFile() { return g_root + "research\\experience\\bench\\games.tsv"; }
std::string ExpandPlace(const std::string& p)
{
    char b[MAX_PATH * 2];
    const DWORD n = ExpandEnvironmentStringsA(p.c_str(), b, sizeof b);
    std::string e = n && n < sizeof b ? std::string(b) : p;
    return e.size() > 1 && e[1] == ':' ? e : g_root + e;
}
bool IsGame(const std::string& f) { return GetFileAttributesA((f + "\\EXE\\Freelancer.exe").c_str()) != INVALID_FILE_ATTRIBUTES; }
bool FileIs(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
std::vector<std::string> GameFolders()
{
    std::vector<std::string> out;
    auto add = [&](std::string f)
    {
        while (!f.empty() && (f.back() == '\\' || f.back() == '/'))
            f.pop_back();
        std::string low = f;
        for (char& c : low)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        for (const std::string& o : out)
        {
            std::string l2 = o;
            for (char& c : l2)
                c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            if (l2 == low)
                return;
        }
        out.push_back(f);
    };
    add(g_install);
    std::string text;
    ReadFile(g_root + "tools\\bench\\game_places.tsv", text);
    std::string added;
    ReadFile(GamesFile(), added);
    for (const std::string* t : {&text, &added})
    {
        size_t at = 0;
        while (at < t->size())
        {
            size_t nl = t->find('\n', at);
            if (nl == std::string::npos)
                nl = t->size();
            std::string line = t->substr(at, nl - at);
            at = nl + 1;
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.empty() || line[0] == '#')
                continue;
            const size_t tab = line.find('\t');
            const std::string place = ExpandPlace(line.substr(0, tab));
            const int depth = tab == std::string::npos ? 0 : atoi(line.c_str() + tab + 1);
            if (IsGame(place))
                add(place);
            else if (depth > 0)
            {
                WIN32_FIND_DATAA fd;
                HANDLE h = FindFirstFileA((place + "\\*").c_str(), &fd);
                if (h == INVALID_HANDLE_VALUE)
                    continue;
                do
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.' && IsGame(place + "\\" + fd.cFileName))
                        add(place + "\\" + fd.cFileName);
                while (FindNextFileA(h, &fd));
                FindClose(h);
            }
        }
    }
    return out;
}
// one game: what it is (E4's ReadInstall, its proof read once there) and how it is identified (`flbench installs`): the exe's
// SHA-1 and FileVersion, the build tools\bench\installs.tsv names for it, the install key and what it was made of
std::string GameJson(const classic::InstallReport& r)
{
    const std::string& f = r.root;
    std::string plugins;
    for (const std::string& p : r.plugins)
        plugins += std::string(plugins.empty() ? "" : ", ") + Json(p);
    std::string caps;
    for (const auto& c : r.caps)
        caps += std::string(caps.empty() ? "" : ", ") + "{\"what\": " + Json(c.what) + ", \"level\": " + std::to_string(c.level) + "}";
    std::vector<std::string> made;
    for (size_t at = 0; at < r.keyMade.size();)
    {
        size_t nl = r.keyMade.find('\n', at);
        if (nl == std::string::npos)
            nl = r.keyMade.size();
        std::string l = r.keyMade.substr(at, nl - at);
        at = nl + 1;
        while (!l.empty() && l[0] == ' ')
            l.erase(0, 1);
        if (!l.empty())
            made.push_back(l);
    }
    // the proof: a set (verdict.txt PROVEN), only its plan written (`flbench prove`), or nothing in the store
    const std::string dir = r.key.empty() ? "" : classic::ProofDir(r.key);
    const char* proofState = r.proven ? "proven" : !dir.empty() && FileIs(dir + "\\plan.txt") ? "planned" : "none";
    std::string rel = f.rfind(g_root, 0) == 0 ? f.substr(g_root.size()) : f;
    return "{\"folder\": " + Json(f) + ", \"rel\": " + Json(rel) + ", \"current\": " + (f == g_install ? "true" : "false") + ", \"product\": " +
           Json(r.product) + ", \"version\": " + Json(r.version) + ", \"worst\": " + std::to_string(r.worst) + ", \"refused\": " +
           Json(r.worst >= 3 && !r.lines.empty() ? r.lines[0] : "") + ", \"plugins\": [" + plugins + "], \"caps\": [" + caps + "], \"proven\": " +
           (r.proven ? "true" : "false") + ", \"proof\": " + Json(r.proofLine) + ", \"key\": " + Json(r.key) + ", \"exeSha1\": " + Json(r.exeSha1) +
           ", \"exeVersion\": " + Json(r.exeVersion) + ", \"build\": " + Json(r.known) + ", \"buildSeen\": " + Json(r.knownSeen) + ", \"proofState\": \"" +
           proofState + "\", \"keyMade\": " + JsonList(made) +
           // what runs with it (classic\runtime.h, tools\setup\flmm_state.h): the mods in order, how they were found, each in
           // plain words, what does not add up about them, the DLLs listed that do not load with the reason, what is in operation
           ", \"modsLine\": " + Json(r.modsLine) + ", \"modsHow\": " + Json(r.modsHow) + ", \"mods\": " + JsonList(r.mods) +
           ", \"modProblems\": " + JsonList(r.modProblems) + ", \"notLoaded\": " + JsonList(r.notLoaded) + ", \"running\": " + JsonList(r.running) + "}";
}
std::string GamesList(std::vector<classic::InstallReport>* reports = nullptr)
{
    std::string o;
    for (const std::string& f : GameFolders())
    {
        const classic::InstallReport r = classic::ReadInstall(f);
        o += std::string(o.empty() ? "" : ",\n") + GameJson(r);
        if (reports)
            reports->push_back(r);
    }
    return o;
}
std::string GamesJson()
{
    const std::string o = GamesList();
    std::string flag;
    const bool off = classic::NoGamesFlag(flag);
    return "{\"ok\": true, \"gamesOff\": " + std::string(off ? "true" : "false") + ", \"games\": [\n" + o + "]}";
}
// `flbench installs` (audit 344_ unit 5; 346_ "FINISH 2"): the games found, identified, with their proof (GameJson); the builds the
// bench knows (tools\bench\installs.tsv: an exe's SHA-1, its name, where it was seen), each with the folders here that hold
// it; and the proof store's sets (research\experience\bench\proof\<key>: proven, only planned), each with the game here it is of
std::string InstallsJson()
{
    std::vector<classic::InstallReport> reports;
    const std::string games = GamesList(&reports);
    auto lines = [](const std::string& text) {
        std::vector<std::string> out;
        for (size_t at = 0; at < text.size();)
        {
            size_t nl = text.find('\n', at);
            if (nl == std::string::npos)
                nl = text.size();
            std::string l = text.substr(at, nl - at);
            at = nl + 1;
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (!l.empty() && l[0] != '#')
                out.push_back(l);
        }
        return out;
    };
    std::string known, table;
    ReadFile(g_root + "tools\\bench\\installs.tsv", table);
    for (const std::string& l : lines(table))
    {
        const size_t a = l.find('\t'), b = a == std::string::npos ? a : l.find('\t', a + 1);
        if (a == std::string::npos)
            continue;
        const std::string sha = l.substr(0, a), name = l.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1),
                          seen = b == std::string::npos ? "" : l.substr(b + 1);
        std::vector<std::string> here;
        for (const auto& r : reports)
            if (r.exeSha1 == sha)
                here.push_back(r.root);
        known += std::string(known.empty() ? "" : ",\n") + "{\"exeSha1\": " + Json(sha) + ", \"name\": " + Json(name) + ", \"seen\": " + Json(seen) +
                 ", \"here\": " + JsonList(here) + "}";
    }
    std::string proofs;
    WIN32_FIND_DATAA fd;
    const std::string store = g_root + "research\\experience\\bench\\proof";
    HANDLE h = FindFirstFileA((store + "\\*").c_str(), &fd);
    std::vector<std::string> keys;
    if (h != INVALID_HANDLE_VALUE)
    {
        do
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.')
                keys.push_back(fd.cFileName);
        while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(keys.begin(), keys.end());
    for (const std::string& k : keys)
    {
        std::string verdict, of;
        ReadFile(store + "\\" + k + "\\verdict.txt", verdict);
        // (as ProofStatus reads it: the first line, trimmed, is PROVEN)
        std::string first = verdict.substr(0, verdict.find('\n'));
        while (!first.empty() && isspace(static_cast<unsigned char>(first.back())))
            first.pop_back();
        while (!first.empty() && isspace(static_cast<unsigned char>(first[0])))
            first.erase(0, 1);
        const bool proven = first == "PROVEN";
        for (const auto& r : reports)
            if (r.key == k)
                of = r.root;
        proofs += std::string(proofs.empty() ? "" : ",\n") + "{\"key\": " + Json(k) + ", \"state\": \"" +
                  (proven ? "proven" : FileIs(store + "\\" + k + "\\plan.txt") ? "planned" : "none") + "\", \"game\": " + Json(of) + "}";
    }
    std::string flag;
    const bool off = classic::NoGamesFlag(flag);
    return "{\"ok\": true, \"gamesOff\": " + std::string(off ? "true" : "false") + ", \"games\": [\n" + games + "],\n\"known\": [\n" + known +
           "],\n\"proofs\": [\n" + proofs + "]}";
}
std::string GameAdd(const std::string& folder)
{
    if (folder.empty() || folder.find_first_of("\t\r\n") != std::string::npos)
        return "{\"ok\": false, \"error\": \"no folder\"}";
    const classic::InstallReport r = classic::ReadInstall(folder);
    if (r.worst >= 3)
        return "{\"ok\": false, \"error\": " + Json(r.lines.empty() ? "not a Freelancer folder" : r.lines[0]) + "}";
    std::string text;
    ReadFile(GamesFile(), text);
    if (text.empty())
        text = "# Game folders added in the HUD Bench's picker (audit 344_ 2.1): a folder, then 0 (it is the game)\n";
    text += folder + "\t0\n";
    CreateDirectoryA((g_root + "research\\experience\\bench").c_str(), nullptr);
    if (!fldl::WriteFile(GamesFile(), text))
        return "{\"ok\": false, \"error\": \"cannot write research\\\\experience\\\\bench\\\\games.tsv\"}";
    return InstallsJson(); // (the picker's list again: /api/installs, whose `games` is /api/games's)
}
// a game chosen: first `flbench do about --install <folder>` must start on it (the same Setup the server runs), then it is
// written for the launcher (research\experience\bench\game.txt) and this server ends for the launcher to start it on that game
std::string UseGame(const std::string& folder)
{
    if (folder.empty() || !IsGame(folder))
        return "{\"ok\": false, \"error\": " + Json("not a game folder: " + folder) + "}";
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string out;
    DWORD code = 1;
    if (!RunCapture("\"" + std::string(exe) + "\" do about --install \"" + folder + "\"", out, code) || code != 0)
        return "{\"ok\": false, \"error\": " + Json("the bench does not start on " + folder + ": " + out.substr(0, 400)) + "}";
    if (!fldl::WriteFile(g_root + "research\\experience\\bench\\game.txt", folder + "\n"))
        return "{\"ok\": false, \"error\": \"cannot write research\\\\experience\\\\bench\\\\game.txt\"}";
    // (the game open now: remembered for the next start, nothing restarts; the first start's picker, 346_ "FINISH")
    if (folder == g_install)
        return "{\"ok\": true, \"folder\": " + Json(folder) + ", \"restart\": false}";
    g_switchTo = folder, g_switchAt = std::chrono::steady_clock::now();
    return "{\"ok\": true, \"folder\": " + Json(folder) + ", \"restart\": true}";
}
// a game chosen in the picker before (research\experience\bench\game.txt, which the launcher starts the bench on): none is the
// first start, when the window opens the picker
bool GameChosen() { return GetFileAttributesA((g_root + "research\\experience\\bench\\game.txt").c_str()) != INVALID_FILE_ATTRIBUTES; }

// ---------------------------------------------------------------- the game's own HUD (audit 346_ "FINISH"; 326_ E2 / E4)
// The interface the game draws by itself, drawn in the window by the classic drawer from a frame's records: every capture
// folder on disk that holds them (frame_<n>.ui.txt beside its .draws.txt: the recorded moments of the classic captures and the
// engine's recorded walks, research\experience\bench\engine\<run>\<walk>\capture with its captures.tsv). A picture is
// `flbench classic frame --records-only` run as its own process, so it goes through the focus-safe launcher (nofocus.h: the
// drawer relaunched through WMI, its window never activatable, its thread's activations refused), into the chosen game: the
// capture's records moved to it (--from the game the capture was recorded in, when its folder names one and it is another) and
// to the size asked (--size). Its trust stamp is the chosen game's proof (ProofStatus: Proven only where a proof set exists).
// Each picture is kept in build\bench\classic_pictures\<key> (the key: the drawer's build, the game, the capture, the frame,
// the size), so a picture asked again is given at once.
const char* const kClassicPlaces[] = {"research\\experience\\runs\\classic_ref", "research\\experience\\runs\\hud2_ref",
                                      "research\\experience\\bench\\engine"};
struct ClassicCap
{
    std::string rel, group, from; // group: "moment" (a capture's frames) or "walk" (an engine walk's); from: its game, "" not named
    std::string fromGone;         // the instance its records name when that folder is gone ("" none named, or found)
    int w = 0, h = 0, frames = 0;
    std::vector<std::string> tags; // a walk's frame n: "<transition>+<frame after its begin>" (captures.tsv)
    bool underHud2 = false;        // recorded with HUD 2 on (its game pass shows the interface under HUD 2)
};
// the game a capture was recorded in: the instance its steps.txt (classic_ref / hud2_ref) or its walk's run.log names
// (`gone`: the first instance named whose folder is not a game any more, a lane's instance removed: the capture is then drawn as
// if recorded in the chosen game, and the window says so)
std::string CaptureGame(const std::string& dir, std::string* gone = nullptr)
{
    for (std::string d = dir; d.size() > g_root.size();)
    {
        std::string text;
        if (ReadFile(d + "\\steps.txt", text) || ReadFile(d + "\\run.log", text))
            // ("instance 14: borderless", "instance 14 size 1280x800": the first "instance <n>" whose folder is a game)
            for (size_t at = text.find("instance "); at != std::string::npos; at = text.find("instance ", at + 1))
            {
                size_t a = at + 9, b = a;
                while (b < text.size() && (isalnum(static_cast<unsigned char>(text[b])) || text[b] == '_'))
                    ++b;
                if (b == a || (b < text.size() && text[b] != ':' && text[b] != ' '))
                    continue;
                const std::string game = g_root + "Install\\instances\\" + text.substr(a, b - a) + "\\Freelancer HD Edition";
                if (IsGame(game))
                    return game;
                if (gone && gone->empty())
                    *gone = "instance " + text.substr(a, b - a);
            }
        const size_t cut = d.find_last_of('\\');
        if (cut == std::string::npos)
            break;
        d = d.substr(0, cut);
    }
    return "";
}
void FindClassicCaps(const std::string& dir, int depth, std::vector<ClassicCap>& out)
{
    if (FileIs(dir + "\\frame_0.ui.txt") && FileIs(dir + "\\frame_0.draws.txt"))
    {
        ClassicCap c;
        c.rel = dir.substr(g_root.size());
        std::string head;
        ReadFile(dir + "\\frame_0.draws.txt", head);
        if (sscanf_s(head.c_str(), "backbuffer %dx%d", &c.w, &c.h) != 2)
            return; // (no back buffer line: not a capture this drawer reads)
        while (FileIs(dir + "\\frame_" + std::to_string(c.frames) + ".ui.txt"))
            ++c.frames;
        const std::string parent = dir.substr(0, dir.find_last_of('\\'));
        std::string tsv;
        if (dir.size() > 8 && dir.compare(dir.size() - 8, 8, "\\capture") == 0 && ReadFile(parent + "\\captures.tsv", tsv))
        {
            c.group = "walk";
            std::vector<std::string> tags(static_cast<size_t>(c.frames));
            size_t at = 0;
            while (at < tsv.size())
            {
                size_t nl = tsv.find('\n', at);
                if (nl == std::string::npos)
                    nl = tsv.size();
                std::string line = tsv.substr(at, nl - at);
                at = nl + 1;
                char tag[200] = {};
                int n = -1, off = 0;
                if (sscanf_s(line.c_str(), "%d\t%199[^\t]\t%d", &n, tag, static_cast<unsigned>(sizeof tag), &off) == 3 && n >= 0 && n < c.frames)
                    tags[static_cast<size_t>(n)] = std::string(tag) + "+" + std::to_string(off);
            }
            c.tags = tags;
        }
        else
            c.group = "moment";
        c.from = CaptureGame(dir, &c.fromGone);
        if (!c.from.empty())
            c.fromGone.clear();
        c.underHud2 = c.rel.find("\\hud2_ref\\") != std::string::npos || c.group == "walk"; // (E2's walks ran under HUD 2: 326_ E4)
        out.push_back(c);
        return;
    }
    if (depth <= 0)
        return;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::string> subs;
    do
    {
        std::string n = fd.cFileName, low = n;
        for (char& ch : low)
            ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
        // (not the checks' own folders, a lane's scratch copies or a run's saved instance files)
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n[0] != '.' && n[0] != '_' && low.find("scratch") == std::string::npos &&
            low.rfind("check", 0) != 0 && low != "snap" && low != "rec")
            subs.push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(subs.begin(), subs.end());
    for (const std::string& s : subs)
        FindClassicCaps(dir + "\\" + s, depth - 1, out);
}
std::vector<ClassicCap> ClassicCaps()
{
    std::vector<ClassicCap> out;
    for (const char* p : kClassicPlaces)
        FindClassicCaps(g_root + p, 4, out);
    return out;
}
std::string ClassicsJson()
{
    std::string o;
    for (const ClassicCap& c : ClassicCaps())
        o += std::string(o.empty() ? "" : ",\n") + "{\"rel\": " + Json(c.rel) + ", \"group\": " + Json(c.group) + ", \"size\": \"" +
             std::to_string(c.w) + "x" + std::to_string(c.h) + "\", \"frames\": " + std::to_string(c.frames) + ", \"tags\": " + JsonList(c.tags) +
             ", \"from\": " + Json(c.from.rfind(g_root, 0) == 0 ? c.from.substr(g_root.size()) : c.from) + ", \"underHud2\": " +
             (c.underHud2 ? "true" : "false") + ", \"fromGone\": " + Json(c.fromGone) + ", \"game\": " +
             Json(c.group == "moment" && !classic::FrameFound(g_root + c.rel + "\\frame_0.bmp").empty() ? "kept" : "") + "}";
    std::string key, proof;
    const bool proven = classic::ProofStatus(g_install, key, proof);
    return "{\"ok\": true, \"proven\": " + std::string(proven ? "true" : "false") + ", \"proof\": " + Json(proof) + ", \"captures\": [\n" + o + "]}";
}
// one picture of the game's own HUD: drawn (or taken from build\bench\classic_pictures) and described; `id` the picture's key
std::string ClassicDir() { return g_root + "build\\bench\\classic_pictures"; }
std::string Fnv(const std::string& s)
{
    unsigned long long h = 1469598103934665603ull;
    for (unsigned char c : s)
        h = (h ^ c) * 1099511628211ull;
    char b[20];
    snprintf(b, sizeof b, "%016llx", h);
    return b;
}
bool ClassicFind(const std::string& rel, ClassicCap& out)
{
    if (rel.empty() || rel.find("..") != std::string::npos || rel.find(':') != std::string::npos)
        return false;
    for (const ClassicCap& c : ClassicCaps())
        if (c.rel == rel)
            return out = c, true;
    return false;
}
// (the key also holds the chosen game's install key, so a change to its files - a mod's ini, a plugin - draws anew: 344_ 2.9
// "Read the game folder again"; and the State tab's edits, one per line as frame_verb.cpp FrameEdits reads them)
std::string ClassicKey(const ClassicCap& c, int frame, int w, int h, const std::string& installKey, const std::string& edit)
{
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    WIN32_FILE_ATTRIBUTE_DATA a = {};
    GetFileAttributesExA(exe, GetFileExInfoStandard, &a);
    return Fnv(g_benchBuild + "|" + std::to_string(a.ftLastWriteTime.dwHighDateTime) + "." + std::to_string(a.ftLastWriteTime.dwLowDateTime) + "|" +
               g_install + "|" + installKey + "|" + c.rel + "|" + std::to_string(frame) + "|" + std::to_string(w) + "x" + std::to_string(h) +
               (edit.empty() ? "" : "|" + edit));
}
// a report line as valid UTF-8 (a capture's loads.txt can hold a garbled model name the drawer then quotes: each byte that is
// not part of a well-formed sequence becomes '?', so the answer stays JSON a window parses)
std::string Utf8Only(const std::string& s)
{
    std::string o;
    for (size_t i = 0; i < s.size();)
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const size_t n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 && c >= 0xC2 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 && c <= 0xF4 ? 4 : 0;
        bool ok = n > 0 && i + n <= s.size();
        for (size_t k = 1; ok && k < n; ++k)
            ok = (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80;
        if (ok)
            o.append(s, i, n), i += n;
        else
            o += '?', ++i;
    }
    return o;
}
// the State tab's edits as the drawer reads them: one per line, no empty line, no carriage return; false: not edits at all
bool ClassicEdit(const std::string& in, std::string& out)
{
    out.clear();
    if (in.size() > 64 * 1024 || in.find('\0') != std::string::npos)
        return false;
    for (size_t at = 0; at < in.size();)
    {
        size_t nl = in.find('\n', at);
        if (nl == std::string::npos)
            nl = in.size();
        std::string l = in.substr(at, nl - at);
        at = nl + 1;
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty())
            continue;
        if (l.rfind("hide ", 0) != 0 && l.rfind("text ", 0) != 0)
            return false;
        out += l + "\n";
    }
    return true;
}
std::string ClassicJson(const std::string& rel, const std::string& frameArg, const std::string& sizeArg, const std::string& editArg)
{
    ClassicCap c;
    if (!ClassicFind(rel, c))
        return "{\"ok\": false, \"error\": " + Json("no capture of the game's own HUD named " + rel + " (/api/classics lists them)") + "}";
    const int frame = frameArg.empty() ? 0 : atoi(frameArg.c_str());
    if (frame < 0 || frame >= c.frames)
        return "{\"ok\": false, \"error\": " + Json("no frame " + frameArg + " in " + rel + " (it has " + std::to_string(c.frames) + ")") + "}";
    int w = c.w, h = c.h;
    if (!sizeArg.empty() && (sscanf_s(sizeArg.c_str(), "%dx%d", &w, &h) != 2 || w < 320 || h < 240 || w > 7680 || h > 4320))
        return "{\"ok\": false, \"error\": " + Json("not a screen size: " + sizeArg) + "}";
    std::string edit;
    if (!ClassicEdit(editArg, edit))
        return "{\"ok\": false, \"error\": " + Json("not edits of the game's own HUD (one per line: hide <part> | text <box> <string>)") + "}";
    std::string pkey, proof;
    const bool proven = classic::ProofStatus(g_install, pkey, proof);
    const std::string key = ClassicKey(c, frame, w, h, pkey, edit), dir = ClassicDir(), out = dir + "\\" + key + ".bmp";
    std::string said;
    if (!ReadFile(out + ".said.json", said) || classic::FrameFound(out + ".native.bmp").empty())
    {
        CreateDirectoryA((g_root + "build\\bench").c_str(), nullptr);
        CreateDirectoryA(dir.c_str(), nullptr);
        if (!edit.empty() && !fldl::WriteFile(out + ".edits.txt", edit))
            return "{\"ok\": false, \"error\": \"cannot write the edits for the classic drawer\"}";
        // the chosen game's graphics chain, copied once (the bench never writes into a game folder), else the system's
        const std::string chain = dir + "\\chain_" + Fnv(g_install);
        if (!FileIs(chain + "\\d3d8.dll") && FileIs(g_install + "\\EXE\\d3d8.dll"))
        {
            CreateDirectoryA(chain.c_str(), nullptr);
            for (const char* f : {"d3d8.dll", "d3d9.dll", "dxwrapper.dll", "dxwrapper.ini", "dacom.ini"})
                CopyFileA((g_install + "\\EXE\\" + f).c_str(), (chain + "\\" + f).c_str(), FALSE);
        }
        const bool own = FileIs(chain + "\\d3d8.dll");
        const bool moved = !c.from.empty() && _stricmp(c.from.c_str(), g_install.c_str()) != 0;
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::string cmd = "\"" + std::string(exe) + "\" classic frame --install \"" + g_install + "\" --cap \"" + g_root + c.rel + "\" --frame " +
                          std::to_string(frame) + " --records-only --chain \"" + (own ? chain : std::string("system")) + "\" --out \"" + out + "\"";
        if (moved)
            cmd += " --from \"" + c.from + "\"";
        if (w != c.w || h != c.h)
            cmd += " --size " + std::to_string(w) + "x" + std::to_string(h);
        if (!edit.empty())
            cmd += " --edits \"" + out + ".edits.txt\"";
        std::string text;
        DWORD code = 1;
        if (!RunCapture(cmd, text, code))
            return "{\"ok\": false, \"error\": \"the classic drawer could not be started\"}";
        // its report: the proof line first, the controls it could not build (each "<name>: <why>"), what it left out
        std::vector<std::string> lines, notBuilt;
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
            lines.push_back(Utf8Only(l));
        }
        if ((code != 0 && code != 4) || classic::FrameFound(out + ".native.bmp").empty())
            return "{\"ok\": false, \"error\": " + Json("the classic drawer refused (exit " + std::to_string(code) + "): " + (lines.empty() ? std::string("no report") : lines.back())) +
                   "}"; // (fails closed: no picture, nothing kept)
        std::string drawn, controls;
        for (const std::string& l : lines)
            if (l.rfind("records alone: ", 0) == 0)
                drawn = l.substr(0, l.find(" ->"));
            else if (l.rfind("controls drawn with a model: ", 0) == 0)
                controls = l;
        said = "\"code\": " + std::to_string(code) + ", \"moved\": " + (moved ? "true" : "false") + ", \"drawn\": " + Json(drawn) + ", \"controls\": " + Json(controls) +
               ", \"report\": " + JsonList(lines);
        fldl::WriteFile(out + ".said.json", said);
    }
    const std::string tag = c.tags.empty() ? "" : c.tags[static_cast<size_t>(frame)];
    return "{\"ok\": true, \"id\": " + Json(key) + ", \"rel\": " + Json(rel) + ", \"frame\": " + std::to_string(frame) + ", \"tag\": " + Json(tag) +
           ", \"w\": " + std::to_string(w) + ", \"h\": " + std::to_string(h) + ", \"recorded\": \"" + std::to_string(c.w) + "x" + std::to_string(c.h) +
           "\", \"from\": " + Json(c.from.rfind(g_root, 0) == 0 ? c.from.substr(g_root.size()) : c.from) + ", \"fromGone\": " + Json(c.fromGone) +
           ", \"edited\": " + (edit.empty() ? "false" : "true") + ", \"underHud2\": " + (c.underHud2 ? "true" : "false") +
           ", \"gameFrame\": " + (!classic::FrameFound(g_root + rel + "\\frame_" + std::to_string(frame) + ".bmp").empty() ? "true" : "false") + ", \"proven\": " + (proven ? "true" : "false") +
           ", \"proof\": " + Json(proof) + ", " + said + "}";
}
// the State tab for the game's own HUD (audit 344_ 6 "State tab by part", 346_ "FINISH 2"): what the classic model takes from one
// frame of a capture, by part (classic::FrameStateJson: the frame's own values, each drawn part, each text box), and the HUD it
// is: the chosen game's own, with the plug-ins its dacom.ini loads and the parts the bench draws only in part or not at all
std::string ClassicStateJson(const std::string& rel, const std::string& frameArg)
{
    ClassicCap c;
    if (!ClassicFind(rel, c))
        return "{\"ok\": false, \"error\": " + Json("no capture of the game's own HUD named " + rel + " (/api/classics lists them)") + "}";
    const int frame = frameArg.empty() ? 0 : atoi(frameArg.c_str());
    if (frame < 0 || frame >= c.frames)
        return "{\"ok\": false, \"error\": " + Json("no frame " + frameArg + " in " + rel + " (it has " + std::to_string(c.frames) + ")") + "}";
    std::string body, why;
    if (!classic::FrameStateJson(g_root + rel, frame, body, why))
        return "{\"ok\": false, \"error\": " + Json(why) + "}";
    const classic::InstallReport r = classic::ReadInstall(g_install);
    std::string caps;
    for (const auto& k : r.caps)
        if (k.level > 0)
            caps += std::string(caps.empty() ? "" : ", ") + "{\"what\": " + Json(k.what) + ", \"level\": " + std::to_string(k.level) + ", \"how\": " + Json(k.how) + "}";
    return "{\"ok\": true, \"rel\": " + Json(rel) + ", \"frame\": " + std::to_string(frame) + ", \"from\": " +
           Json(c.from.rfind(g_root, 0) == 0 ? c.from.substr(g_root.size()) : c.from) + ", \"fromGone\": " + Json(c.fromGone) + ", \"underHud2\": " +
           (c.underHud2 ? "true" : "false") + ", \"game\": {\"product\": " + Json(r.product) + ", \"version\": " + Json(r.version) + ", \"build\": " + Json(r.known) +
           ", \"plugins\": " + JsonList(r.plugins) + ", \"partly\": [" + caps + "]}, " + Utf8Only(body) + "}";
}
// the picture as PNG: which=native the drawer's (drawn first by /api/classic), which=game the game's own frame the capture kept
bool ClassicPng(const std::string& rel, const std::string& frameArg, const std::string& sizeArg, const std::string& which, const std::string& editArg,
                std::string& png, std::string& why)
{
    ClassicCap c;
    if (!ClassicFind(rel, c))
        return why = "no capture " + rel, false;
    const int frame = frameArg.empty() ? 0 : atoi(frameArg.c_str());
    int w = c.w, h = c.h;
    if (!sizeArg.empty() && sscanf_s(sizeArg.c_str(), "%dx%d", &w, &h) != 2)
        return why = "not a size: " + sizeArg, false;
    std::string edit, file;
    if (which == "game")
        file = g_root + rel + "\\frame_" + std::to_string(frame) + ".bmp";
    else
    {
        if (!ClassicEdit(editArg, edit))
            return why = "not edits of the game's own HUD", false;
        std::string pkey, proof;
        classic::ProofStatus(g_install, pkey, proof);
        file = ClassicDir() + "\\" + ClassicKey(c, frame, w, h, pkey, edit) + ".bmp.native.bmp";
    }
    std::vector<uint32_t> px;
    int bw = 0, bh = 0;
    if (!classic::ReadFrame(file, px, bw, bh)) // (PNG, or the BMP an older tool or the game's capture wrote)
        return why = which == "game" ? "the capture kept no picture of frame " + frameArg : "not drawn yet: /api/classic draws it first", false;
    for (uint32_t& p : px)
        p |= 0xFF000000u; // (the back buffer's X8: opaque)
    png = fldl::PngBytes(bw, bh, px, fldl::Marker());
    return true;
}

// ---------------------------------------------------------------- HTTP
struct Reply
{
    int code = 200;
    std::string type = "application/json; charset=utf-8", body;
    // a picture's report beside its bytes (/api/arch): the X-Bench-Report header, percent-encoded; `flbench do --out <f>`
    // writes it to <f>.report.txt, else to the error output (the answer's bytes stay the body alone)
    std::string report;
};
std::chrono::steady_clock::time_point g_lastPing, g_byeAt;
bool g_pinged = false, g_bye = false;

Reply Handle(const std::string& method, const std::string& target, const std::string& body)
{
    Reply r;
    const size_t q = target.find('?');
    const std::string path = target.substr(0, q), query = q == std::string::npos ? "" : target.substr(q + 1);
    auto fail = [&](int code, const std::string& why)
    {
        r.code = code, r.body = "{\"ok\": false, \"error\": " + Json(why) + "}";
        return r;
    };
    if (path == "/api/ping")
    {
        g_pinged = true, g_lastPing = std::chrono::steady_clock::now(), g_bye = false;
        r.body = "{\"ok\": true}";
        return r;
    }
    if (path == "/api/bye" && method == "POST") // (the page is closing: the end in 3 s unless a ping says it was a reload)
    {
        g_bye = true, g_byeAt = std::chrono::steady_clock::now();
        r.body = "{\"ok\": true}";
        return r;
    }
    // what the window's sentence names (audit 344_ 2.2): the game (the install's folder), the HUD drawn, and the window's
    // words (tools\bench\names.json: the three trust stamps, the checks' plain names), the one file the command line's
    // help reads too (show.ps1)
    if (path == "/api/about")
    {
        std::string names;
        if (!ReadFile(g_root + "tools\\bench\\names.json", names))
            return fail(500, "no tools\\bench\\names.json");
        while (!names.empty() && (names.back() == '\n' || names.back() == '\r' || names.back() == ' '))
            names.pop_back();
        const size_t cut = g_install.find_last_of("\\/");
        const std::string game = cut == std::string::npos ? g_install : g_install.substr(cut + 1);
        // (and how far the bench's pictures are proven for this game: E4's proof store; the window's first-time state)
        std::string key, proof;
        const bool proven = classic::ProofStatus(g_install, key, proof);
        r.body = "{\"ok\": true, \"game\": " + Json(game) + ", \"folder\": " + Json(g_install) + ", \"proven\": " + (proven ? "true" : "false") +
                 ", \"proof\": " + Json(proof) + ", \"chosen\": " + (GameChosen() ? "true" : "false") + ", \"hud\": \"HUD 2\", \"names\": " + names + "}";
        return r;
    }
    // the Live place (live.h, plan_050 unit 6): HUD 2's model from a save of a test copy, held hidden and stepped, or a made-up case
    if (path.rfind("/api/live", 0) == 0)
    {
        std::string why, json, text;
        if (path == "/api/livesaves")
            return benchlive::Saves(g_root, Query(query, "instance"), json, why) ? (r.body = "{\"ok\": true, \"saves\": " + json + "}", r) : fail(400, why);
        if (path == "/api/livecases")
        {
            std::vector<std::string> names;
            for (const auto& c : benchlive::Cases(g_root))
                names.push_back(c.first);
            return r.body = "{\"ok\": true, \"cases\": " + JsonList(names) + "}", r;
        }
        if (path == "/api/livecase")
        {
            for (const auto& c : benchlive::Cases(g_root))
                if (c.first == Query(query, "name"))
                {
                    if (!benchlive::ReadAll(c.second, text) || !benchlive::ModelJson(text, false, g_install, std::string(), json, why))
                        return fail(422, c.first + " refused: " + why);
                    benchhot::PictureDone(); // (the case's picture: the save-to-picture time after a reload)
                    return r.body = json, r;
                }
            return fail(404, "no case " + Query(query, "name"));
        }
        if (path == "/api/livestate")
            return r.body = benchlive::StateJson(g_install, Query(query, "have"), Query(query, "pic")), r;
        if (path == "/api/livestart" && method == "POST")
            return benchlive::Start(g_root, Query(query, "instance"), Query(query, "save"), Query(query, "frames").empty() ? 180 : atoi(Query(query, "frames").c_str()), 600, why)
                       ? (r.body = "{\"ok\": true, \"out\": " + Json(benchlive::Current().out) + "}", r)
                       : fail(400, why);
        if (path == "/api/livestep" && method == "POST")
        {
            const int n = atoi(Query(query, "n").c_str());
            if (n < 1 || n > 36000)
                return fail(400, "n: 1..36000 frames");
            return benchlive::Command("step " + std::to_string(n), why) ? (r.body = "{\"ok\": true}", r) : fail(409, why);
        }
        if (path == "/api/livestop" && method == "POST")
            return benchlive::Command("stop", why) ? (r.body = "{\"ok\": true}", r) : fail(409, why);
        return fail(404, "no such live request: " + path);
    }
    // the Rules place (rules.h, plan_050 unit 17): the game-rule rows on a held hidden copy, the table and a run's results
    if (path == "/api/rules")
        return r.body = benchrules::Json(g_root), r;
    if (path == "/api/rulesrun" && method == "POST")
    {
        std::string why, out;
        DWORD code = 0;
        return benchrules::Run(g_root, Query(query, "instance"), Query(query, "rows"), false, out, code, why)
                   ? (r.body = "{\"ok\": true, \"out\": " + Json(out) + "}", r)
                   : fail(400, why);
    }
    if (path == "/api/records")
        return r.body = RecordsJson(), r;
    if (path == "/api/layout")
        return r.body = LayoutJson(), r;
    if (path == "/api/settings")
    {
        std::string why;
        const hud2state::StateDoc* doc = Doc(Query(query, "rec"), why);
        if (!doc)
            return fail(404, why);
        return r.body = SettingsJson(*doc), r;
    }
    if (path == "/api/draw" && method == "POST")
    {
        r.body = Draw(body);
        benchhot::PictureDone(); // (the first draw after a reload: the save-to-picture time)
        return r;
    }
    // the last draw's picture natively (audit 341_, unit C6): HUD 2's passes through the classic drawer and the install's own
    // Direct3D 8 chain - the bench's truth for HUD 2 (proven against the game's frames: tools\bench\classic\hud2_check.ps1);
    // the page's WebGL picture is the fast preview. which=before|after (after: the changed frame, when the draw had changes),
    // bg=RRGGBB the flat backdrop. The game's interface and 3D views are not in it (no capture at this size): the header says so.
    if (path == "/api/native")
    {
        const benchreplay::Run* run = Query(query, "which") == "before" || !g_lastAfter ? g_lastBefore : g_lastAfter;
        if (!run || !run->ok)
            return fail(404, "no drawn frame yet: draw one first");
        const std::string chain = g_tmp + "\\chain";
        if (GetFileAttributesA((chain + "\\d3d8.dll").c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            // a copy of the install's graphics chain (the bench never writes into the install), made once
            CreateDirectoryA(chain.c_str(), nullptr);
            for (const char* f : {"d3d8.dll", "d3d9.dll", "dxwrapper.dll", "dxwrapper.ini", "dacom.ini"})
                CopyFileA((g_install + "\\EXE\\" + f).c_str(), (chain + "\\" + f).c_str(), FALSE);
        }
        const bool own = GetFileAttributesA((chain + "\\d3d8.dll").c_str()) != INVALID_FILE_ATTRIBUTES;
        std::vector<uint32_t> px;
        int w = 0, h = 0;
        std::string info;
        const uint32_t bg = static_cast<uint32_t>(strtoul((Query(query, "bg").empty() ? std::string("000000") : Query(query, "bg")).c_str(), nullptr, 16));
        if (!classic::Hud2Picture(run->underDrawn ? &run->under : nullptr, run->over, bg & 0xFFFFFF, own ? chain : "", g_install, px, w, h, info))
            return fail(500, "the native drawer: " + info);
        for (uint32_t& p : px)
            p |= 0xFF000000u; // (the back buffer's X8: opaque)
        r.body = fldl::PngBytes(w, h, px, fldl::Marker());
        r.type = "image/png";
        return r;
    }
    // the flight HUD for the Design place: `flbench core` run on the server's install (core_run.h: the one drawing path, held in
    // this process by the library in use - a save rebuilt and reloaded it; the save-to-picture time counts to this picture). The body's
    // lines: situation <name> (a whole made-up model: /api/archopts lists them; fight), size WxH (1280x800), underfire / break /
    // battery <s since it> (core_run.h's arch states), look <A..E> / shield <nick> / ship <nick> (the equipment's patterns),
    // house <id>, tune <id>=<value> (the arch's geometry), backdrop <picture>, draft <name> (tools\bench\drafts\<name>\'s lines over
    // the shipped looks: the live editor, WP2 step 3), noarch (the HUD without its arch). The answer: the
    // PNG, its report in the X-Bench-Report header
    if (path == "/api/arch" && method == "POST")
    {
        std::vector<std::string> args;
        std::string situation = "fight", size = "1280x800", equip;
        size_t at = 0;
        while (at < body.size())
        {
            size_t nl = body.find('\n', at);
            if (nl == std::string::npos)
                nl = body.size();
            std::string line = body.substr(at, nl - at);
            at = nl + 1;
            while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                line.pop_back();
            if (line.empty() || line[0] == '#')
                continue;
            const size_t sp = line.find(' ');
            const std::string k = line.substr(0, sp), v = sp == std::string::npos ? "" : line.substr(sp + 1);
            if (k == "situation")
                situation = v;
            else if (k == "size")
                size = v;
            else if (k == "noarch")
                args.push_back("--fail"), args.push_back("arch");
            else if (k == "underfire" || k == "battery" || k == "break") // (a state of core_run.h's table, <s> after its event)
            {
                char* end = nullptr;
                const double age = strtod(v.c_str(), &end);
                if (v.empty() || *end || !(age >= 0) || age > 4)
                    return fail(400, "\"" + k + "\" needs the seconds since it, 0 to 4");
                const benchcorerun::ArchState& st = *benchcorerun::ArchStateOf(k);
                char b[24];
                snprintf(b, sizeof b, "%.3f", st.event + age);
                args.insert(args.end(), {"--timeline", benchcorerun::TimelineFile(g_root, st), "--at", b});
            }
            else if (k == "tune" || k == "look" || k == "ship" || k == "shield" || k == "house" || k == "draft")
            {
                if (v.empty())
                    return fail(400, "\"" + k + "\" needs a value");
                if (k == "tune" || k == "house" || k == "draft")
                    args.push_back("--" + k), args.push_back(v);
                else
                    equip += (equip.empty() ? "" : ",") + (k == "look" ? v : k + "=" + v);
            }
            else if (k == "backdrop") // (a picture, PNG or BMP: a path from the repository's root unless whole; picked by hand, so a
            {                         // reference on demand, never a base: backdrop_gate.h)
                if (v.empty())
                    return fail(400, "\"backdrop\" needs a picture");
                args.push_back("--reference"), args.push_back(v.size() > 1 && (v[1] == ':' || v[0] == '\\') ? v : g_root + v);
            }
            else
                return fail(400, "\"" + k + "\": the lines are situation, size, tune, underfire, break, battery, look, ship, shield, house, backdrop, draft, noarch");
        }
        std::string model;
        for (const auto& c : benchlive::Cases(g_root))
            if (c.first == situation)
                model = c.second;
        if (model.empty())
            return fail(400, "situation " + situation + ": no such case (/api/archopts lists them)");
        const std::string dir = g_tmp + "\\arch";
        CreateDirectoryA(dir.c_str(), nullptr);
        const std::string file = dir + "\\core_" + size + ".png";
        DeleteFileA(file.c_str());
        args.insert(args.begin(), {"--model", model, "--install", g_install, "--size", size, "--out", dir});
        if (!equip.empty())
            args.push_back("--equip"), args.push_back(equip);
        std::string said, png;
        const int code = benchcorerun::Run(g_root, args, said);
        if (code != 0 || !ReadFile(file, png))
            return fail(code == 1 ? 400 : 500, "flbench core (exit " + std::to_string(code) + "): " + benchcorerun::Why(said));
        benchhot::PictureDone(); // (the first picture after a reload: the save-to-picture time)
        // (its report without the rows of decisions: the elements, what each drew and the decisions that approved it)
        std::istringstream lines(said);
        for (std::string l; std::getline(lines, l);)
        {
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (l.compare(0, 9, "decided: ") == 0)
                continue;
            r.report += (l.compare(0, 3, "== ") == 0 ? "== " + size : l) + "\n";
        }
        return r.body = png, r.type = "image/png", r;
    }
    // THE LIVE HUD EDITOR'S DRAFTS (bench_places.js, bench_looks.js): the layout's places, or every number of a look file, as read
    // with a draft over it, and the one writer of a draft's look files (placeset.h)
    if ((path == "/api/places" && method == "GET") || (path == "/api/placeset" && method == "POST"))
    {
        const benchplaces::Answer a = benchplaces::Places(g_root, g_install, path == "/api/placeset", Query(query, "draft"), Query(query, "part"), body);
        r.code = a.code, r.body = a.body;
        return r;
    }
    // a draft tried in a held game world, its frame (looklive.h); the command waits for it, the window asks again until it is done
    if ((path == "/api/looktry" && method == "POST") || path == "/api/looktried")
    {
        const benchplaces::Answer a = path == "/api/looktried" ? looklive::Tried(g_root) : g_serving ? looklive::TryBeside(g_root, g_install, body) : looklive::Try(g_root, body);
        r.code = a.code, r.body = a.body;
        return r;
    }
    // a draft made the approved look: the window's button, or a command that names the maintainer's word for it
    if (path == "/api/looksave" && method == "POST")
    {
        const benchplaces::Answer a = looklive::Save(g_root, g_serving, body);
        r.code = a.code, r.body = a.body;
        return r;
    }
    if (path == "/api/looktryimg")
        return ReadFile(looklive::TryFile(g_root, "try.png"), r.body) ? (r.type = "image/png", r) : fail(404, "no try's picture");
    // what the arch's picture takes (the window's Design place builds its pickers from it): the situations, the screen
    // shapes, the arch's knobs (the live constants of reticle_geometry.h, their written values) and the body's lines
    if (path == "/api/archopts")
    {
        std::string o = "{\"ok\": true, \"lines\": \"situation, size, tune, underfire, break, battery, look, ship, shield, house, backdrop, draft, noarch\", \"drafts\": [";
        { // (the live editor's drafts: tools\bench\drafts\<name>\, each a folder of look files' changed lines; by name)
            std::vector<std::string> names;
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((g_root + "tools\\bench\\drafts\\*").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE)
            {
                do
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.')
                        names.push_back(fd.cFileName);
                while (FindNextFileA(h, &fd));
                FindClose(h);
            }
            std::sort(names.begin(), names.end());
            for (size_t i = 0; i < names.size(); ++i)
                o += std::string(i ? ", " : "") + Json(names[i]);
        }
        o += "], \"parts\": [";
        { // (the look files the live editor lists the numbers of, /api/places' part; by name, as the folder gives them)
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((g_root + "modules\\hud\\data\\looks\\*.tsv").c_str(), &fd);
            for (bool more = h != INVALID_HANDLE_VALUE, first = true; more; more = FindNextFileA(h, &fd) != 0, first = false)
                o += std::string(first ? "" : ", ") + Json(std::string(fd.cFileName, strlen(fd.cFileName) - 4));
            if (h != INVALID_HANDLE_VALUE)
                FindClose(h);
        }
        o += "], \"backdrops\": [";
        { // (the captures to draw over: research\experience\bench\backdrops\, private, PNG or BMP; by name)
            std::vector<std::string> names;
            WIN32_FIND_DATAA fd;
            const std::string rel = "research\\experience\\bench\\backdrops\\";
            HANDLE h = FindFirstFileA((g_root + rel + "*").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE)
            {
                do
                {
                    const std::string n = fd.cFileName;
                    std::string low = n;
                    for (char& c : low)
                        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
                    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && low.size() > 4 &&
                        (low.compare(low.size() - 4, 4, ".png") == 0 || low.compare(low.size() - 4, 4, ".bmp") == 0))
                        names.push_back(rel + n);
                } while (FindNextFileA(h, &fd));
                FindClose(h);
            }
            std::sort(names.begin(), names.end());
            for (size_t i = 0; i < names.size(); ++i)
                o += std::string(i ? ", " : "") + Json(names[i]);
        }
        o += "], \"looks\": [";
        for (size_t i = 0; i < kitlist::LookNames().size(); ++i)
        {
            const kitlist::LookName& n = kitlist::LookNames()[i];
            o += std::string(i ? ", " : "") + "[" + Json(n.letter) + ", " + Json(n.effect) + ", " + Json(n.about) + "]";
        }
        o += "], \"situations\": [";
        size_t cases = 0;
        for (const auto& c : benchlive::Cases(g_root)) // (the whole models: one that only adds facts to another has no scene of its own)
        {
            std::string text;
            if (!benchlive::ReadAll(c.second, text) || text.find("\ngiven.scene = ") == std::string::npos)
                continue;
            const std::string first = text.substr(0, text.find('\n'));
            o += std::string(cases++ ? ", " : "") + "[" + Json(c.first) + ", " + Json(first.size() > 2 && first[0] == '#' ? first.substr(2) : first) + "]";
        }
        o += "], \"sizes\": [";
        for (size_t i = 0; i < 8; ++i)
            o += std::string(i ? ", " : "") + "[" + Json(std::to_string(benchgen::kShapes[i].w) + "x" + std::to_string(benchgen::kShapes[i].h)) + ", " +
                 Json(benchgen::kShapes[i].name) + "]";
        o += "], \"knobs\": [";
        bool first = true;
        for (const benchcore::Tune& t : benchcore::Tunes(g_root))
            if (t.file.find("reticle_geometry.h") != std::string::npos)
            {
                char b[32];
                snprintf(b, sizeof b, "%.6g", t.written);
                o += std::string(first ? "" : ", ") + "[" + Json(t.id) + ", " + Json(t.name) + ", " + Json(b) + "]";
                first = false;
            }
        return r.body = o + "]}", r;
    }
    if (path == "/api/fields")
    {
        std::string why;
        const hud2state::StateDoc* doc = Doc(Query(query, "rec"), why);
        if (!doc)
            return fail(404, why);
        return r.body = FieldsJson(*doc), r;
    }
    if (path == "/api/gens")
        return r.body = GensJson(), r;
    if (path == "/api/scenes")
        return r.body = ScenesJson(), r;
    if (path == "/api/page")
        return r.body = PageJson(Query(query, "scene")), r;
    if (path == "/api/press")
        return r.body = PressJson(Query(query, "scene"), Query(query, "keys"), Query(query, "expect")), r;
    // a saved source redrawn (core\hot.h): the watcher's state; a rebuild asked for (full=1: the whole bench)
    if (path == "/api/hot")
        return r.body = benchhot::StatusJson(), r;
    if (path == "/api/rebuild" && method == "POST")
    {
        benchhot::Request(Query(query, "full") == "1");
        return r.body = benchhot::StatusJson(), r;
    }
    // edit on the picture (edit.h): which numbers move which panel; a drag's numbers; Keep (write=1) or its diff
    if (path == "/api/reads" && method == "POST")
        return r.body = ReadsReply(body, Query(query, "fresh") == "1"), r;
    if (path == "/api/drag" && method == "POST")
        return r.body = DragReply(body, query), r;
    if (path == "/api/keep" && method == "POST")
        return r.body = KeepReply(body, Query(query, "write") == "1"), r;
    if (path == "/api/variants")
        return r.body = VariantsJson(), r;
    if (path == "/api/seqs")
        return r.body = SeqsJson(), r;
    if (path == "/api/seq" && method == "POST")
    {
        std::string rel = body;
        while (!rel.empty() && (rel.back() == '\n' || rel.back() == '\r' || rel.back() == ' '))
            rel.pop_back();
        return r.body = SeqRunJson(rel), r;
    }
    if (path == "/api/seqframe")
        return r.body = SeqFrameJson(atoi(Query(query, "k").c_str())), r;
    // a watcher's sequence's frame k: the run's own picture (a grabbed frame, or the sheet holding it: the report's "crop")
    if (path == "/api/seqimg")
    {
        std::string run, tag, why;
        if (!WatchRel(Query(query, "seq"), run, tag))
            return fail(400, "not a watcher's sequence: " + Query(query, "seq"));
        if (!benchwatch::ViewPicture(g_root, run, tag, atoi(Query(query, "k").c_str()), r.body, why))
            return fail(404, why);
        r.type = "image/png";
        return r;
    }
    if (path == "/api/variant")
    {
        const std::string name = Query(query, "name");
        std::string text;
        if (!SafeName(name) || !ReadFile(VariantDir() + "\\" + name + ".variant.txt", text))
            return fail(404, "no saved variant " + name);
        r.type = "text/plain; charset=utf-8", r.body = text;
        return r;
    }
    // Review (audit 344_ 2.4, review.h): the runs, one run's things to look at, a thing accepted as known (body: the reason) or
    // undone, the kept looks checked again, one look, a look kept or put back
    if (path == "/api/review")
        return r.body = benchreview::ListJson(g_root), r;
    if (path == "/api/reviewrun")
    {
        std::string why;
        r.body = benchreview::RunJson(g_root, Query(query, "id"), why);
        return r.body.empty() ? fail(404, why) : r;
    }
    if (path == "/api/accept" && method == "POST")
    {
        std::string why;
        r.body = benchreview::Accept(g_root, Query(query, "fold"), body, Query(query, "undo") == "1", why);
        return r.body.empty() ? fail(400, why) : r;
    }
    // the game picker (audit 344_ 2.1, unit 5): the games found, one added, one chosen (the server then starts again on it)
    if (path == "/api/games")
        return r.body = GamesJson(), r;
    if (path == "/api/installs") // (`flbench installs`: the games identified, the builds known, the proof store's sets)
        return r.body = InstallsJson(), r;
    if (path == "/api/gameadd" && method == "POST")
        return r.body = GameAdd(Query(query, "folder")), r;
    if (path == "/api/usegame" && method == "POST")
        return r.body = UseGame(Query(query, "folder")), r;
    // the game's own HUD (346_ "FINISH"): the captures that hold its records, one frame's picture by the classic drawer through
    // the focus-safe launcher (drawn once, then kept), and the picture's PNG (which=native) or the game's own frame (which=game)
    if (path == "/api/classics")
        return r.body = ClassicsJson(), r;
    if (path == "/api/classic")
        return r.body = ClassicJson(Query(query, "cap"), Query(query, "frame"), Query(query, "size"), Query(query, "edit")), r;
    if (path == "/api/classicstate")
        return r.body = ClassicStateJson(Query(query, "cap"), Query(query, "frame")), r;
    if (path == "/api/classicimg")
    {
        std::string why;
        if (!ClassicPng(Query(query, "cap"), Query(query, "frame"), Query(query, "size"), Query(query, "which"), Query(query, "edit"), r.body, why))
            return fail(404, why);
        r.type = "image/png";
        return r;
    }
    if (path == "/api/looks" && method == "POST")
        return r.body = LooksRun(Query(query, "who")), r;
    if (path == "/api/look")
        return r.body = LookJson(Query(query, "rec")), r;
    if (path == "/api/lookdecide" && method == "POST")
        return r.body = LookDecide(Query(query, "id"), Query(query, "rec"), Query(query, "how")), r;
    if (path == "/api/save" && method == "POST")
    {
        const std::string name = Query(query, "name");
        if (!SafeName(name))
            return fail(400, "a name of letters, digits, spaces, - and _ (up to 80)");
        Ask a;
        std::string why;
        if (!ParseAsk(body, a, why) || !SafeRel(a.rec))
            return fail(400, why.empty() ? "no recorded state" : why);
        CreateDirectoryA((g_root + "research\\experience\\bench").c_str(), nullptr);
        CreateDirectoryA(VariantDir().c_str(), nullptr);
        if (!fldl::WriteFile(VariantDir() + "\\" + name + ".variant.txt",
                             "# a design bench variant (flbench serve): the recorded state, the screen size, the settings and the layout numbers changed\n" + body))
            return fail(500, "cannot write the variant");
        r.body = "{\"ok\": true}";
        return r;
    }
    if (path == "/replay_atlas.json" || path == "/replay_atlas.png")
    {
        if (!ReadFile(g_tmp + "\\" + path.substr(1), r.body))
            return fail(404, "no atlas yet");
        r.type = path.back() == 'g' ? "image/png" : "application/json";
        return r;
    }
    // the page's own files (tools\bench\web): a plain name, no folder
    std::string file = path == "/" ? "bench.html" : path.substr(1);
    for (char c : file)
        if (!(isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '-'))
            return fail(404, "not found");
    const size_t dot = file.rfind('.');
    const std::string ext = dot == std::string::npos ? "" : file.substr(dot);
    if (ext == ".html")
        r.type = "text/html; charset=utf-8";
    else if (ext == ".js")
        r.type = "text/javascript; charset=utf-8";
    else if (ext == ".css")
        r.type = "text/css; charset=utf-8";
    else
        return fail(404, "not found");
    if (file.find("..") != std::string::npos || !ReadFile(g_web + file, r.body))
        return fail(404, "not found");
    return r;
}

struct Client
{
    SOCKET s = INVALID_SOCKET;
    std::string in;
};
// WHO MAY WRITE. Any page a browser has open can send a request to this port, so every one that writes or starts something is a
// POST, and a POST is taken from this server's own page alone: its Host and Origin name this server, and it carries the key made
// at this start, which only that page holds (its `bench-key` meta, filled here). `flbench do` runs its request in its own process
struct Request
{
    std::string method, target, body, host, origin, key;
};
std::string g_key, g_hosts[2]; // ("127.0.0.1:<port>", "localhost:<port>")
bool OurHost(const Request& q) { return q.host == g_hosts[0] || q.host == g_hosts[1]; }
Reply Serve(const Request& q)
{
    if (q.method == "POST" && !(OurHost(q) && q.origin == "http://" + q.host && !g_key.empty() && q.key == g_key))
    {
        Reply r;
        r.code = 403, r.body = "{\"ok\": false, \"error\": \"refused: a request that writes or starts something is taken from the bench's own window only\"}";
        return r;
    }
    Reply r = Handle(q.method, q.target, q.body);
    const std::string path = q.target.substr(0, q.target.find('?')), blank = "name=\"bench-key\" content=\"\"";
    if ((path == "/" || path == "/bench.html") && OurHost(q)) // (by another name - one that was pointed at this machine - the page has no key)
        if (const size_t at = r.body.find(blank); at != std::string::npos)
            r.body.insert(at + blank.size() - 1, g_key);
    return r;
}
// a whole request in `in` (false: not yet); a header named twice is both, by a comma, as HTTP has it
bool Complete(const std::string& in, Request& q)
{
    const size_t end = in.find("\r\n\r\n");
    if (end == std::string::npos)
        return false;
    const std::string head = in.substr(0, end);
    size_t len = 0;
    for (size_t at = head.find("\r\n"); at != std::string::npos; at = head.find("\r\n", at + 2))
    {
        std::string line = head.substr(at + 2, head.find("\r\n", at + 2) - at - 2);
        for (size_t i = 0; i < line.size() && line[i] != ':'; ++i)
            line[i] = static_cast<char>(tolower(static_cast<unsigned char>(line[i])));
        if (line.rfind("content-length:", 0) == 0)
            len = static_cast<size_t>(strtoul(line.c_str() + 15, nullptr, 10));
        const std::pair<const char*, std::string*> kept[] = {{"host:", &q.host}, {"origin:", &q.origin}, {"x-bench-key:", &q.key}};
        for (const auto& k : kept)
            if (line.rfind(k.first, 0) == 0)
            {
                const size_t v = std::min(line.find_first_not_of(" \t", strlen(k.first)), line.size());
                *k.second += (k.second->empty() ? "" : ",") + line.substr(v, line.find_last_not_of(" \t") + 1 - v);
            }
    }
    if (in.size() < end + 4 + len)
        return false;
    const size_t sp1 = head.find(' '), sp2 = head.find(' ', sp1 + 1);
    q.method = head.substr(0, sp1), q.target = head.substr(sp1 + 1, sp2 - sp1 - 1), q.body = in.substr(end + 4, len);
    return true;
}
void Send(SOCKET s, const Reply& r)
{
    const char* text = r.code == 200 ? "OK" : r.code == 400 ? "Bad Request" : r.code == 404 ? "Not Found" : "Error";
    std::string head = "HTTP/1.1 " + std::to_string(r.code) + " " + text + "\r\nContent-Type: " + r.type + "\r\nContent-Length: " +
                       std::to_string(r.body.size()) + "\r\nCache-Control: no-store\r\nConnection: close\r\n";
    if (!r.report.empty())
    {
        static const char* hex = "0123456789ABCDEF";
        std::string e;
        for (const unsigned char c : r.report)
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '.' || c == ',' || c == '-' || c == '_')
                e += static_cast<char>(c);
            else
                e += '%', e += hex[c >> 4], e += hex[c & 15];
        head += "X-Bench-Report: " + e + "\r\n";
    }
    head += "\r\n";
    const std::string all = head + r.body;
    u_long blocking = 0;
    ioctlsocket(s, FIONBIO, &blocking);
    size_t sent = 0;
    while (sent < all.size())
    {
        const int n = send(s, all.data() + sent, static_cast<int>(std::min<size_t>(all.size() - sent, 1 << 20)), 0);
        if (n <= 0)
            break;
        sent += static_cast<size_t>(n);
    }
    shutdown(s, SD_SEND);
}

// the folders from the program's own place (build\bench\flbench.exe: the FLvibed folder two up), its build
void Paths()
{
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    s = s.substr(0, s.find_last_of("\\/")); // build\bench
    g_root = s.substr(0, s.find_last_of("\\/"));
    g_root = g_root.substr(0, g_root.find_last_of("\\/") + 1); // the FLvibed folder
    g_tmp = s + "\\serve_" + std::to_string(GetCurrentProcessId());
    std::string b;
    if (ReadFile(s + "\\build_info.txt", b))
        g_benchBuild = b.substr(0, b.find_first_of("\r\n"));
}
// the page's folder, the run's own folder, the kit's install (non-zero: the kit's refusal, its exit code), then any
// state's ranges and longest texts (B5): the server and `flbench do` start alike, from the same install. answerOut: the
// output carries only the answer (`flbench do`), so the texts' own line goes to the error output
int Setup(std::string install, std::string& why, bool answerOut)
{
    if (install.empty())
        install = g_root + "Install\\Freelancer HD Edition";
    g_web = g_root + "tools\\bench\\web\\";
    CreateDirectoryA(g_tmp.c_str(), nullptr);
    LogSetSink([](const char*) {}, (g_tmp + "\\").c_str()); // (the kit's log lines are not the window's business)
    const std::wstring winstall(install.begin(), install.end());
    if (const int opened = kitlist::Open(kitlist::Source::Install, winstall, why))
        return opened;
    g_install = install;
    // any state (B5): the ranges, and the longest texts (made once from the install when the bench has none: a few seconds)
    LoadRanges();
    const std::string benchDir = g_root + "build\\bench\\";
    std::string tsv;
    if (!ReadFile(benchDir + "texts.tsv", tsv) || !benchgen::EveryKind(benchgen::ReadTexts(tsv))) // (none, or an older bench's)
    {
        std::string a0 = "flbench", a1 = "texts", a2 = "--install", a3 = install;
        char* targv[] = {a0.data(), a1.data(), a2.data(), a3.data()};
        fflush(stdout);
        const int saved = answerOut ? _dup(_fileno(stdout)) : -1;
        if (saved >= 0)
            _dup2(_fileno(stderr), _fileno(stdout));
        TextsMain(4, targv, benchDir, fldl::Marker());
        fflush(stdout);
        if (saved >= 0)
            _dup2(saved, _fileno(stdout)), _close(saved);
        ReadFile(benchDir + "texts.tsv", tsv);
    }
    g_texts = benchgen::ReadTexts(tsv);
    return 0;
}
void Cleanup()
{
    DeleteFileA((g_tmp + "\\replay_atlas.png").c_str());
    DeleteFileA((g_tmp + "\\replay_atlas.json").c_str());
    DeleteFileA((g_tmp + "\\keep_out.txt").c_str());
    RemoveDirectoryA(g_tmp.c_str());
}

// ---------------------------------------------------------------- the command line's twin of every window action (B6)
// tools\bench\actions.tsv describes every action of the window once: its name, the request it makes (method, path,
// the query's keys, what its body is), what the window does with it, and the command that does the same here: `flbench
// do <action> [key=value ...] [--body <file> | --body-text <text>]` makes that request into this same Handle in this
// process and prints its answer as the window receives it. tests\game\bench_parity.ps1 runs both and compares them.
struct Action
{
    std::string name, method, path, query, body, window, about;
};
bool Actions(std::vector<Action>& out, std::string& why)
{
    std::string text;
    if (!ReadFile(g_root + "tools\\bench\\actions.tsv", text))
        return why = "no tools\\bench\\actions.tsv", false;
    size_t at = 0;
    while (at < text.size())
    {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        std::string line = text.substr(at, nl - at);
        at = nl + 1;
        while (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f;
        for (size_t s = 0;;)
        {
            const size_t tab = line.find('\t', s);
            f.push_back(line.substr(s, tab == std::string::npos ? std::string::npos : tab - s));
            if (tab == std::string::npos)
                break;
            s = tab + 1;
        }
        if (f.size() < 7)
            return why = "actions.tsv: a row of fewer than 7 columns: " + line, false;
        if (f[0] == "action")
            continue; // (the header)
        out.push_back({f[0], f[1], f[2], f[3], f[4], f[5], f[6]});
    }
    return true;
}
std::string UrlEncode(const std::string& s)
{
    std::string o;
    for (unsigned char c : s)
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            o += static_cast<char>(c);
        else
        {
            char b[4];
            snprintf(b, sizeof b, "%%%02X", c);
            o += b;
        }
    return o;
}
} // namespace

// flbench do: see Actions above. Exit 0 answered (200 and not "ok": false), 5 answered with a refusal or an error,
// 1 a bad command (an unknown action, a key the action does not take, a window-only action, a body not readable).
int ServeDoMain(int argc, char** argv)
{
    Paths();
    std::string install, name, body, why, outFile;
    std::vector<std::pair<std::string, std::string>> kv;
    bool haveBody = false, list = false;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc)
            g_root = RootArg(argv[++i]);
        else if (a == "--install" && i + 1 < argc)
            install = argv[++i];
        else if (a == "--body" && i + 1 < argc)
        {
            if (!ReadFile(argv[++i], body))
                return fprintf(stderr, "flbench do: cannot read %s\n", argv[i]), 1;
            haveBody = true;
        }
        else if (a == "--body-text" && i + 1 < argc)
            body = argv[++i], haveBody = true;
        else if (a == "--out" && i + 1 < argc)
            outFile = argv[++i];
        else if (a == "--list")
            list = true;
        else if (name.empty() && a.find('=') == std::string::npos)
            name = a;
        else if (a.find('=') != std::string::npos)
            kv.push_back({a.substr(0, a.find('=')), a.substr(a.find('=') + 1)});
        else
            return fprintf(stderr, "usage: flbench do <action> [key=value ...] [--body <file> | --body-text <text>] [--root <dir>] [--install <dir>] | --list\n"), 1;
    }
    std::vector<Action> acts;
    if (!Actions(acts, why))
        return fprintf(stderr, "flbench do: %s\n", why.c_str()), 1;
    if (list)
    {
        for (const Action& x : acts)
            printf("%s\t%s %s\t%s\n", x.name.c_str(), x.method.c_str(), x.path.c_str(), x.about.c_str());
        return 0;
    }
    const Action* act = nullptr;
    for (const Action& x : acts)
        if (x.name == name)
            act = &x;
    if (!act)
        return fprintf(stderr, "flbench do: no action %s (flbench do --list)\n", name.c_str()), 1;
    if (act->path.rfind("/api/", 0) != 0)
        return fprintf(stderr, "flbench do: %s is the window's own (%s); its command: %s\n", act->name.c_str(), act->window.c_str(), act->path.c_str()), 1;
    std::string target = act->path;
    for (size_t i = 0; i < kv.size(); ++i)
    {
        const std::string keys = "," + act->query + ",";
        if (keys.find("," + kv[i].first + ",") == std::string::npos)
            return fprintf(stderr, "flbench do: %s takes no %s (its keys: %s)\n", act->name.c_str(), kv[i].first.c_str(), act->query.c_str()), 1;
        target += (i ? "&" : "?") + kv[i].first + "=" + UrlEncode(kv[i].second);
    }
    if (act->body != "-" && !haveBody)
        return fprintf(stderr, "flbench do: %s needs its body (%s): --body <file> or --body-text <text>\n", act->name.c_str(), act->body.c_str()), 1;
    if (const int refused = Setup(install, why, true))
        return fprintf(stderr, "flbench do: refused: %s\n", why.c_str()), refused;
    if (std::string said; act->name == "hot")
        benchhot::Refresh(g_root, said); // (before Arm, as the server does: the library's own first look would take the watch down again)
    benchhot::Arm(g_root, why); // (its state answers /api/hot as the server's would; nothing is watched here)
    const Reply r = Handle(act->method, target, body);
    // the answer's bytes as the window receives them: into --out, or to the output unchanged (no line ends added)
    if (!outFile.empty())
    {
        if (!fldl::WriteFile(outFile, r.body))
            return fprintf(stderr, "flbench do: cannot write %s\n", outFile.c_str()), 1;
        if (!r.report.empty())
            fldl::WriteFile(outFile + ".report.txt", r.report);
    }
    else if (!r.report.empty())
        fputs(r.report.c_str(), stderr);
    else
    {
        _setmode(_fileno(stdout), _O_BINARY);
        fwrite(r.body.data(), 1, r.body.size(), stdout);
    }
    Cleanup();
    const bool refused = r.code != 200 || r.body.find("\"ok\": false") != std::string::npos;
    return refused ? 5 : 0;
}

// flbench tune-names: every live constant of the HUD code (core\ui\tune.h), "<tune id> = <value written in the source>"
int TuneNamesMain()
{
    Paths();
    for (const benchcore::Tune& t : benchcore::Tunes(g_root))
        printf("%s = %.6g\n", t.id.c_str(), t.written);
    return 0;
}

int ServeMain(int argc, char** argv)
{
    std::string install, portfile;
    int port = 0;
    DWORD parent = 0;
    Paths();
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc)
            g_root = RootArg(argv[++i]);
        else if (a == "--install" && i + 1 < argc)
            install = argv[++i];
        else if (a == "--parent" && i + 1 < argc)
            parent = static_cast<DWORD>(strtoul(argv[++i], nullptr, 10));
        else if (a == "--portfile" && i + 1 < argc)
            portfile = argv[++i];
        else if (a == "--port" && i + 1 < argc)
            port = atoi(argv[++i]);
        else
            return fprintf(stderr, "usage: flbench serve [--root <FLvibed folder>] [--install <game folder>] [--parent <pid>] [--portfile <file>] [--port <n>]\n"), 1;
    }
    std::string why;
    if (const int opened = Setup(install, why, false))
        return fprintf(stderr, "flbench serve: refused: %s\n", why.c_str()), opened;
    g_serving = true;
    HANDLE parentHandle = parent ? OpenProcess(SYNCHRONIZE, FALSE, parent) : nullptr, windowHandle = nullptr;
    // a saved source redrawn: the watcher (core\hot.h); a bench built before it has no recipe and reloads nothing (said).
    // First the library brought up to what was saved while no server watched (Refresh; one that does not build: the window
    // says so through the watcher, which builds it again at its first step)
    {
        std::string said;
        if (benchhot::Refresh(g_root, said) != 0 && !said.empty())
            printf("flbench serve: HUD 2's library: %s\n", said.c_str());
    }
    if (!benchhot::Arm(g_root, why))
        printf("flbench serve: no reloads: %s\n", why.c_str());

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return fprintf(stderr, "flbench serve: no sockets\n"), 1;
    SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (port && ls != INVALID_SOCKET) // (a restart takes its predecessor's port, whose closed connections may still wait)
    {
        const BOOL on = TRUE;
        setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof on);
    }
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr); // (this machine only)
    if (ls == INVALID_SOCKET || bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || listen(ls, 16) != 0)
        return fprintf(stderr, "flbench serve: cannot listen on 127.0.0.1:%d\n", port), 1;
    int alen = sizeof addr;
    getsockname(ls, reinterpret_cast<sockaddr*>(&addr), &alen);
    port = ntohs(addr.sin_port);
    g_hosts[0] = "127.0.0.1:" + std::to_string(port), g_hosts[1] = "localhost:" + std::to_string(port);
    {
        std::random_device rd; // (the system's own generator)
        char b[12];
        for (int i = 0; i < 4; ++i)
            snprintf(b, sizeof b, "%08x", rd()), g_key += b;
    }
    printf("flbench serve: http://127.0.0.1:%d/ (root %s)\n", port, g_root.c_str());
    fflush(stdout);
    if (!portfile.empty() && !fldl::WriteFile(portfile, std::to_string(port) + "\n"))
        return fprintf(stderr, "flbench serve: cannot write %s\n", portfile.c_str()), 1;

    const auto start = std::chrono::steady_clock::now();
    std::vector<Client> clients;
    bool restart = false;
    for (;;)
    {
        benchhot::Poll();
        // (a game chosen: half a second for its answer to reach the window first)
        if (benchhot::WantsRestart() || (!g_switchTo.empty() && std::chrono::steady_clock::now() - g_switchAt > std::chrono::milliseconds(500)))
        {
            restart = true; // (the whole bench was built again: the launcher starts the new program on this port)
            break;
        }
        // ends, whichever comes first: the launcher gone; the window's process gone (its pid in <portfile>.window, written by
        // the launcher once it started the window); the page said goodbye 3 s ago with no ping since (not a reload); the
        // page silent for 15 s (it pings every 3 s; never seen within three minutes of the start)
        if (parentHandle && WaitForSingleObject(parentHandle, 0) == WAIT_OBJECT_0)
            break;
        if (!windowHandle && !portfile.empty())
        {
            std::string w;
            if (ReadFile(portfile + ".window", w) && atoi(w.c_str()) > 0)
                windowHandle = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(atoi(w.c_str())));
        }
        if (windowHandle && WaitForSingleObject(windowHandle, 0) == WAIT_OBJECT_0)
            break;
        const auto now = std::chrono::steady_clock::now();
        if (g_bye && now - g_byeAt > std::chrono::seconds(3))
            break;
        if (g_pinged ? now - g_lastPing > std::chrono::seconds(15) : now - start > std::chrono::seconds(180))
            break;
        fd_set rd; // (filled by hand: core\common.h undefines `far`, which the FD_ macros' FAR needs)
        rd.fd_count = 0;
        rd.fd_array[rd.fd_count++] = ls;
        for (const Client& c : clients)
            rd.fd_array[rd.fd_count++] = c.s;
        timeval tv = {0, benchhot::Armed() ? 100000 : 1000000}; // (the watcher looks at its notifications 10 times a second)
        if (select(0, &rd, nullptr, nullptr, &tv) <= 0)
            continue;
        auto isSet = [&](SOCKET s) { return std::find(rd.fd_array, rd.fd_array + rd.fd_count, s) != rd.fd_array + rd.fd_count; };
        if (isSet(ls) && clients.size() < 60)
        {
            SOCKET s = accept(ls, nullptr, nullptr);
            if (s != INVALID_SOCKET)
            {
                u_long nb = 1;
                ioctlsocket(s, FIONBIO, &nb);
                clients.push_back({s, {}});
            }
        }
        for (size_t i = 0; i < clients.size();)
        {
            Client& c = clients[i];
            bool done = false;
            if (isSet(c.s))
            {
                char b[65536];
                const int n = recv(c.s, b, sizeof b, 0);
                if (n <= 0 || c.in.size() > (64u << 20))
                    done = true;
                else
                {
                    c.in.append(b, static_cast<size_t>(n));
                    Request q;
                    if (Complete(c.in, q))
                    {
                        Send(c.s, Serve(q));
                        // (a request answered is the page still there: its pings waited in line behind a long one - a
                        // sheet, the looks checked again - and are not silence)
                        if (g_pinged)
                            g_lastPing = std::max(g_lastPing, std::chrono::steady_clock::now());
                        done = true;
                    }
                }
            }
            if (done)
            {
                closesocket(c.s);
                clients.erase(clients.begin() + static_cast<long>(i));
            }
            else
                ++i;
        }
    }
    for (Client& c : clients)
        closesocket(c.s);
    closesocket(ls);
    WSACleanup();
    Cleanup(); // (the run's atlas folder goes with it)
    if (!portfile.empty() && !restart)
        DeleteFileA(portfile.c_str());
    printf(restart ? "flbench serve: ended for the new build (exit %d)\n" : "flbench serve: ended\n", benchhot::RestartCode());
    return restart ? benchhot::RestartCode() : 0;
}
