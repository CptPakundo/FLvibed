// FLvibed design bench (build.cmd bench -> build\bench\flbench.exe): HUD 2's draw kit run with no game and no device,
// its passes written as display lists for the replayer (tools\bench\web, FORMAT.md). The design:
// docs\design\bench.md. Three commands: `card`, the kit's test card (B2); `replay`, frames
// the game recorded run again through HUD 2's Step and Draw and compared with the game's lists, or drawn with settings,
// preset numbers or the size changed (B5a: replay.h, ReplayMain and VariantMain below; README.md); `layout-names`, the
// preset numbers a layout file can change; `diff`, two lists compared as sets of vertices (replay.h DiffLists); `serve`,
// the bench's window's server (serve.cpp; the maintainer starts it with the shortcut `HUD 2 Bench`, tools\bench\app);
// `texts`, the install's longest texts per kind in the kit's font (texts.cpp, the layout sweep's longest cases).
//
//   flbench card (--install <game folder> | --synthetic) [--size WxH]... [--out <folder>] [--px <n>]
//                [--family xbox|playstation|nintendo|steam] [--look 0|1|2] [--prints <a game's hud2 fontdump file>]
//
// --install: the fonts from the install's DATA (the game's own resolution, gamefont::LoadFrom) and its flat icons; the
//   output is private (the marker) and goes by default to build\bench\cache\card. --synthetic: block glyphs and disc
//   icons, no game file read, public output in build\bench\synthetic\card. Default sizes 1280x800 and 3840x2160; --px
//   the kit's text size (default HUD 2's 0.026 H).
// Writes per size card@<W>x<H>.fldl.json and card@<W>x<H>.probes.json (pixels the replay must show), and once card_atlas.png /
// .json and card_fontprint.txt (every font set's fingerprint in the game's fontdump format). --prints compares those
// fingerprints with a game's `hud2 fontdump` of the same faces and sizes.
// Exit: 0 written; 1 an error (bad arguments, a list that cannot be named, a file not written); 2 the install refused (no
// game font: the bench never draws with a fallback face); 3 a fingerprint differs from the game's, or none could be
// compared.
// The classic HUD's native drawer (audit 326_ unit C1): its sources in this translation unit, first (Direct3D 9's COM headers
// need the full windows.h before anything includes the lean one; classic\classic_all.cpp says why it is not its own file)
#include "classic/classic_all.cpp"

#include "centre.h"
#include "core/hot.h"
#include "drawcost.h"

#include <map>
#include "contrast.h"
#include "fldl_write.h"
#include "game/screens/reticle_rules.h"
#include "kitlist.h"
#include "live.h"
#include "plugins/hud2_pages.h"
#include "replay.h"
#include "rules.h"
#include "timeline.h"
// The sequences (timeline.cpp) compile inside this file, not as a source of their own in build.cmd's bench list: a change
// to build.cmd reaches every test net (tools\test\nets_reach.psd1), a bench-only file only the bench's. serve.cpp uses them
// through timeline.h.
#include "timeline.cpp"
// What the bench's parts share round the HUD's drawing (words' measures, the install's icons, a canvas, ffmpeg), `flbench
// motifs`, and `flbench sheet`: bench-only, compiled here as timeline.cpp is
#include "situation.cpp"
#include "sheet.cpp"
#include "core/core_api.h" // (flbench core --tune: the library's live constants)
// The type roles (`flbench type`, plan U4): a faction's five voices drawn through HUD 2's kit; bench-only, compiled here too
#include "typeroles.cpp"
// The made set (`flbench made`, with the game's recorder modules\hud\src\hud2_record.cpp in it) and its agreement with the
// game's records (`flbench agree`): bench-only, compiled here too
#include "madeset.cpp"
#include "agree.cpp"

#include "log.h"

#include <algorithm>
#include <ctime>
#include <set>
#include <tuple>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

static FILE* g_log = nullptr;
static void LogSink(const char* line)
{
    if (g_log)
        fprintf(g_log, "%s\n", line);
}

static std::string ExeDir()
{
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/") + 1);
}

static std::string FirstLine(const std::string& path)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f)
        return "unknown";
    char b[256] = {};
    const bool got = fgets(b, sizeof b, f) != nullptr;
    fclose(f);
    std::string s = got ? b : "unknown";
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
        s.pop_back();
    return s;
}

static bool ReadText(const std::string& path, std::string& out)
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

// ---------------------------------------------------------------- the test card
// Every kind of primitive the kit has, in FLvibed's own words (no game text): shapes, a gradient, lines and arcs, the
// two text fonts, a fitted and a clipped text, the game caption's font, big and small icons, a pad glyph, a keycap; an
// under pass with colour writes only; two cut marks. Each probe is a pixel whose colour follows from the kit's blend
// rule over the replay's black, at the centre of a recorded primitive (the kit's own record of where it drew).
struct Card
{
    std::vector<kitlist::Pass> passes;
    std::vector<hud2kit::Drawn> items;
    std::vector<fldl::Probe> probes;
};

static constexpr u32 kRed = 0xFFE02020, kUnder = 0xFF2040A0, kText = 0xFFF0F0F0, kBig = 0xFF40E080, kIcon = 0xFF30C0F0;

static bool DrawCard(int W, int H, int px, Card& card, std::string& error)
{
    const float u = H / 100.0f;
    void* dev = kitlist::Device();
    // the under pass: a view backing, colour writes only (as HUD 2's under pass, hud2.cpp)
    if (!hud2kit::Begin(dev, W, H, px))
        return error = "the kit's Begin failed (no font)", false;
    hud2kit::SetKeepDestAlpha();
    hud2kit::Rect(2 * u, 80 * u, 12 * u, 12 * u, kUnder);
    hud2kit::End();
    // the over pass
    if (!hud2kit::Begin(dev, W, H, px))
        return error = "the kit's Begin failed (no font)", false;
    std::vector<hud2kit::Drawn>& rec = card.items;
    hud2kit::Record(&rec);
    hud2kit::RecordTag("card.rect");
    hud2kit::Rect(2 * u, 2 * u, 10 * u, 10 * u, kRed);
    hud2kit::RecordTag("card.shapes");
    hud2kit::Grad(14 * u, 2 * u, 10 * u, 10 * u, 0xFFFF0000, 0xFF00FF00, 0xFF0000FF, 0xFFFFFFFF);
    hud2kit::Line(26 * u, 2 * u, 36 * u, 12 * u, 0.6f * u, 0xFFFFC040);
    hud2kit::Arc(44 * u, 7 * u, 4 * u, 0, 270, 0.8f * u, 0xFF80C0FF);
    hud2kit::Ring(56 * u, 7 * u, 4 * u, 0.5f * u, 0xFFFF80C0);
    hud2kit::Disc(68 * u, 7 * u, 4 * u, 0xFFC0FF80);
    hud2kit::SegBar(76 * u, 3 * u, 20 * u, 3 * u, 0.6f, 0x82C9F3, 8);
    hud2kit::Mark("card.shapes");
    hud2kit::RecordTag("card.text.small");
    // (an odd count of characters: the run's centre lies inside its middle glyph, not on the seam between two)
    hud2kit::Text(2 * u, 20 * u, L"BENCH CARD 01", static_cast<float>(px), kText);
    hud2kit::RecordTag("card.text.big");
    hud2kit::Text(2 * u, 28 * u, L"MMM", px * 1.6f, kBig);
    hud2kit::RecordTag("card.text.fit");
    hud2kit::TextFit(2 * u, 36 * u, L"A LINE TOO LONG FOR ITS BOX, CUT", static_cast<float>(px), 14 * u, kText);
    hud2kit::RecordTag("card.text.clipped");
    hud2kit::TextClipped(2 * u, 42 * u, L"CLIPPED TICKER TEXT", static_cast<float>(px), 4 * u, 12 * u, kText);
    hud2kit::RecordTag("card.caption");
    hud2kit::GameCaption(2 * u, 48 * u, L"TEST CARD CAPTION", 0xFFE0E0E0);
    hud2kit::RecordTag("card.icon.big");
    hud2kit::Icon(flicons::Cruise, 60 * u, 30 * u, 0.12f * H, kIcon);
    hud2kit::RecordTag("card.icon.small");
    hud2kit::Icon(flicons::Dock, 80 * u, 30 * u, 0.03f * H, kIcon);
    hud2kit::RecordTag("card.glyph");
    hud2kit::Glyph(glyphs::A, 60 * u, 50 * u, 4 * u, 0xFF82C9F3);
    hud2kit::RecordTag("card.keycap");
    hud2kit::Keycap(L"F1", 70 * u, 50 * u, 4 * u, 0xFF82C9F3);
    hud2kit::Mark("card.end");
    hud2kit::Record(nullptr);
    hud2kit::End();
    card.passes = kitlist::Take();
    if (card.passes.size() != 2)
        return error = "the card made " + std::to_string(card.passes.size()) + " passes, not 2", false;

    // probes: an opaque primitive's centre shows its colour; text and icons only on the synthetic source (block glyphs,
    // disc icons: solid at their centre); the under pass writes no alpha, the over pass does
    auto probe = [&](const char* name, float x, float y, u32 argb, int a)
    { card.probes.push_back({name, static_cast<int>(floorf(x)), static_cast<int>(floorf(y)), argb & 0xFFFFFF, 3, a}); };
    probe("under: the backing, no alpha written", 8 * u, 86 * u, kUnder, 0);
    const bool synth = kitlist::Current() == kitlist::Source::Synthetic;
    for (const hud2kit::Drawn& d : rec)
    {
        const float cx = (d.x0 + d.x1) * 0.5f, cy = (d.y0 + d.y1) * 0.5f;
        const std::string tag = d.tag ? d.tag : "";
        if (tag == "card.rect" && d.kind == 'S')
            probe("over: the opaque rectangle", cx, cy, kRed, 255);
        else if (synth && tag == "card.text.small" && d.kind == 'T')
            probe("small text: a block glyph", cx, cy, kText, 255);
        else if (synth && tag == "card.text.big" && d.kind == 'T')
            probe("big text: a block glyph", cx, cy, kBig, 255);
        else if (synth && tag == "card.icon.big" && d.kind == 'I')
            probe("big icon: the disc's centre", cx, cy, kIcon, 255);
        else if (synth && tag == "card.icon.small" && d.kind == 'I')
            probe("small icon: the disc's centre", cx, cy, kIcon, 255);
    }
    const size_t want = synth ? 6 : 2;
    if (card.probes.size() != want)
        return error = "the card recorded " + std::to_string(card.probes.size()) + " probe places, not " + std::to_string(want), false;
    return true;
}

static int Usage()
{
    fprintf(stderr, "usage: flbench card (--install <game folder> | --synthetic) [--size WxH]... [--out <folder>] [--px <n>]\n"
                    "                    [--family xbox|playstation|nintendo|steam] [--look 0|1|2] [--prints <fontdump file>]\n"
                    "       flbench replay --install <game folder> [--out <folder> [--lists all|differing]] [--brief] [--looks]\n"
                    "                      [--set <setting>=<value>]... [--layout <file.layout.json>] [--size WxH] [--name <variant>]\n"
                    "                      <record.flstate.json | folder>...\n"
                    "       flbench pages --install <game folder> [--out <folder>] [--brief] <scene.flpage.json | folder>...\n"
                    "       flbench centre|contrast|ink --install <game folder> [--out <file>] <record.flstate.json | folder>...\n"
                    "       flbench cost --install <game folder> [--budgets <tsv> [--retake --who <name> --why <reason> [--only <state>,.. [--raise <part>,.. [--lower <part>,..]]]]]\n"
                    "                    [--out <file>] [<record | folder>...]   (no record: the budget file's own \"# records:\")\n"
                    "       flbench seq [--install <game folder>] [--rules T1,T3,T4,T5] [--json] [--frames] [--out <file>]\n"
                    "                   [--look A..E [--arch-pictures on|off]] <timeline.json | clip folder | records...>\n"
                    "       flbench sheet [--install <game folder>] --out <folder> [--looks A,B,..] [--states calm,underfire,..]\n"
                    "                     [--sizes WxH,..] [--clips underfire,battery,break,sweep | none] [--clip-size WxH]\n"
                    "       flbench made --install <game folder> [--set <name>] [--sizes WxH,..] [--cases <case>,..] [--variants all|none|a,b]\n"
                    "                    [--save <file>|none] [--seconds <s>] [--period <s>] [--dt <s>] [--live <s>] [--gap <s>]\n"
                    "                    [--tick system|virtual]\n"
                    "       flbench agree [--records <run folder>] [--made <made set folder>] [--out <file>]\n"
                    "       flbench layout-names\n"
                    "       flbench texts --install <game folder> [--out <file>] [--top <n>]\n"
                    "       flbench serve [--root <FLvibed folder>] [--install <game folder>] [--parent <pid>] [--portfile <file>] [--port <n>]\n"
                    "       flbench diff <before.fldl.json> <after.fldl.json>\n"
                    "       flbench installs [--add <game folder>] [--root <FLvibed folder>] [--packages <folder>]   (the games found, each identified,\n"
                    "                        with its mods, what runs with it and its proof)\n"
                    "       flbench install <game folder> [--packages <folder>] | flbench prove <game folder>   (one game described | its proof)\n");
    return 1;
}

// ---------------------------------------------------------------- replay: recorded frames run again, level 1
// Every record named (a folder: every *.flstate.json in it and its subfolders) is replayed (replay.h) and compared with
// the game's list beside it. --out: the bench's lists (<record>.bench.fldl.json), one atlas of every texture the run made
// (replay_atlas.png / .json: the replayer page draws the lists with it) and the report level1.txt. --lists differing: only
// the lists of the records not equal to the game's bit for bit (and the atlas only when one is kept): a list equal bit for
// bit is the game's list beside the record, drawn again (bench_level1's runs: 186 MB of such lists a run, read by nothing).
// Exit: 0 every list equal (holes named); 1 an error (arguments, a file not read or not written); 2 the install refused;
// 3 a font set's fingerprint differs from the game's; 4 a list, a hotspot or Step's state differs; 5 a replay failed (a
// tape that ran out or was left over, a record that drew nothing, a pass not opened).
//
// A variant (--set, --layout, --size: replay.h ReplayVariant): per record the unchanged frame at the size drawn (at the
// recorded size the exact replay, still judged by level 1 against the game's list) and the changed one, both written
// (<record>.unchanged@<W>x<H>.fldl.json, <record>.<variant>@<W>x<H>.fldl.json) with one atlas for both, and what changed between
// them (DiffLists), what cannot be true of the picture and its holes named in the report variant.txt. Exit: 0 drawn (the
// unchanged frame equal to the game's where it is the recorded size); 1, 2 as above; 4 the unchanged frame differs from
// the game's; 5 a replay failed or an override cannot apply.
static void Records(const std::string& path, std::vector<std::string>& out)
{
    const DWORD a = GetFileAttributesA(path.c_str());
    if (a == INVALID_FILE_ATTRIBUTES)
        return;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY))
    {
        out.push_back(path);
        return;
    }
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((path + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::string> dirs;
    do
    {
        const std::string n = fd.cFileName;
        if (n == "." || n == "..")
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            dirs.push_back(path + "\\" + n);
        else if (n.size() > 13 && n.compare(n.size() - 13, 13, ".flstate.json") == 0)
            out.push_back(path + "\\" + n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (const std::string& d : dirs)
        Records(d, out);
}

// The list's hotspots and holes, which the kit's writer leaves empty (core\ui\hud2_kit_fldl.cpp), and its `relayout`, for
// a variant's list (FORMAT.md): the page shows the 3D views' places hatched and the hotspots on request.
bool AddHolesAndHot(std::string& list, const benchreplay::Run& run, const benchreplay::VariantOut& vo) // (serve.cpp's too)
{
    auto num = [](float f)
    {
        char b[32];
        snprintf(b, sizeof b, "%.2f", f);
        return std::string(b);
    };
    std::string hot, holes;
    for (const auto& h : run.hot)
        hot += std::string(hot.empty() ? "" : ", ") + "{\"name\": \"slot " + std::to_string(h.slot) + "\", \"rect\": [" + num(h.x0) +
               ", " + num(h.y0) + ", " + num(h.x1 - h.x0) + ", " + num(h.y1 - h.y0) + "]}";
    for (int i = 0; i < 2; ++i)
    {
        const hud2::ViewRect& v = vo.views.view[i];
        if (v.hw > 0 && v.hh > 0)
            holes += std::string(holes.empty() ? "" : ", ") + "{\"kind\": \"" + (i ? "view.target" : "view.ship") + "\", \"rect\": [" +
                     num(v.cx - v.hw) + ", " + num(v.cy - v.hh) + ", " + num(2 * v.hw) + ", " + num(2 * v.hh) + "], \"shown\": " +
                     (v.show ? "true" : "false") + "}";
    }
    const std::string tail = "\"hot\": [], \"holes\": []}\n", rel = "\"relayout\": false";
    const size_t at = list.rfind(tail), r = list.find(rel);
    if (at == std::string::npos || at + tail.size() != list.size() || r == std::string::npos)
        return false; // (the writer's form changed: fail rather than write a list half patched)
    list.replace(at, tail.size(), "\"hot\": [" + hot + "], \"holes\": [" + holes + "]}\n");
    if (vo.relayout)
        list.replace(r, rel.size(), "\"relayout\": true");
    return true;
}

// The variant run (--set, --layout, --size): see above ReplayMain.
static int VariantMain(const std::vector<std::string>& records, const benchreplay::Overrides& ov, const std::string& name,
                       const std::string& out, bool brief, const std::string& benchBuild)
{
    auto doc = std::make_unique<hud2state::StateDoc>();
    auto before = std::make_unique<benchreplay::Run>(), after = std::make_unique<benchreplay::Run>();
    int failed = 0, drawn = 0, differing = 0;
    std::string report;
    auto line = [&](const std::string& s)
    {
        report += s + "\n";
        if (!brief || s.rfind("  ", 0) != 0)
            printf("%s\n", s.c_str());
    };
    // one run's list (a variant's with its hotspots, holes and relayout)
    std::string file;
    auto listOf = [&](const benchreplay::Run& run, const benchreplay::VariantOut* vo, const std::string& variant, std::string& list,
                      std::string& err)
    {
        fldl::Meta meta;
        meta.state = doc->state, meta.variant = variant, meta.buildGame = doc->build, meta.buildBench = benchBuild, meta.priv = true;
        meta.record = file, meta.inputs = doc->list.inputs;
        if (!fldl::ListJson(meta, run.underDrawn ? &run.under : nullptr, run.over, {}, list, err))
            return false;
        if (vo && !AddHolesAndHot(list, run, *vo))
            return err = "the list writer's form is not the one the bench patches (hot, holes, relayout)", false;
        return true;
    };
    for (const std::string& path : records)
    {
        const std::string dir = path.substr(0, path.find_last_of("\\/") + 1);
        file = path.substr(dir.size());
        const std::string base = file.substr(0, file.size() - 13);
        std::string text, err, gameList;
        std::vector<hud2state::RetiredMember> retired;
        std::vector<std::string> missing;
        if (!ReadText(path, text) || !hud2state::Read(text, *doc, &err, &retired, &missing))
        {
            ++failed;
            line("FAILED " + file + ": the record does not read: " + (err.empty() ? "cannot open" : err));
            continue;
        }
        const int W = ov.w > 0 ? ov.w : doc->render.sw, H = ov.h > 0 ? ov.h : doc->render.sh;
        const std::string at = "@" + std::to_string(W) + "x" + std::to_string(H);
        const bool recordedSize = W == doc->render.sw && H == doc->render.sh;
        // before: the frame unchanged at this size (the recorded size: the exact replay, judged against the game's list)
        benchreplay::VariantOut voBefore;
        std::string listBefore, listAfter, verdict;
        if (recordedSize)
        {
            benchreplay::Replay(*doc, *before);
            if (before->ok && listOf(*before, nullptr, "", listBefore, err))
            {
                benchreplay::Verdict v;
                if (!ReadText(dir + doc->list.file, gameList))
                    ++v.differences, v.lines.push_back("the game's list " + doc->list.file + " is not beside the record");
                else
                    benchreplay::Compare(*doc, gameList, *before, listBefore, v, &retired, &missing);
                verdict = v.partial ? "PARTIAL, " + benchreplay::PartialNote(missing) + ": not judged against the game's; record again"
                          : v.differences     ? "DIFFERS from the game's (level 1)"
                          : v.fontDifferences ? "FONT differs from the game's"
                                              : "EQUAL to the game's";
                differing += v.partial || v.differences > 0 || v.fontDifferences > 0;
                for (size_t i = 0; i < v.lines.size() && i < 6; ++i)
                    verdict += "\n    " + v.lines[i];
            }
            else if (before->ok)
                before->ok = false, before->error = "the bench's list: " + err;
            benchreplay::Unbind();
            if (!before->ok)
            {
                // the record no longer replays exactly with this code (it asks the host otherwise): drawn leniently, said
                verdict = "NOT EQUAL: the record does not replay exactly with this code (" + before->error +
                          "): drawn leniently; record again (tests\\game\\bench_record.ps1) before trusting the picture";
                ++differing;
                benchreplay::ReplayVariant(*doc, benchreplay::Overrides(), *before, voBefore);
                if (before->ok && !listOf(*before, &voBefore, "unchanged", listBefore, err))
                    before->ok = false, before->error = "the bench's list: " + err;
            }
        }
        else
        {
            benchreplay::Overrides sizeOnly;
            sizeOnly.w = W, sizeOnly.h = H;
            benchreplay::ReplayVariant(*doc, sizeOnly, *before, voBefore);
            if (before->ok && !listOf(*before, &voBefore, "unchanged", listBefore, err))
                before->ok = false, before->error = "the bench's list: " + err;
            verdict = "not judged (another size: no game list to compare)";
        }
        if (!before->ok)
        {
            ++failed;
            line("FAILED " + file + " (unchanged" + at + "): " + before->error);
            continue;
        }
        // after: the variant (a size alone: the unchanged frame is the variant)
        const bool changes = !ov.set.empty() || !ov.layout.empty();
        benchreplay::VariantOut vo;
        if (changes)
        {
            benchreplay::ReplayVariant(*doc, ov, *after, vo);
            if (after->ok && !listOf(*after, &vo, name, listAfter, err))
                after->ok = false, after->error = "the bench's list: " + err;
            if (!after->ok)
            {
                ++failed;
                line("FAILED " + file + " (" + name + at + "): " + after->error);
                continue;
            }
        }
        else
            vo = voBefore;
        if (!out.empty())
        {
            const std::string fb = out + "\\" + base + ".unchanged" + at + ".fldl.json", fa = out + "\\" + base + "." + name + at + ".fldl.json";
            if (!fldl::WriteFile(fb, listBefore) || (changes && !fldl::WriteFile(fa, listAfter)))
            {
                fprintf(stderr, "flbench: cannot write the lists into %s\n", out.c_str());
                return 1;
            }
        }
        ++drawn;
        line("DRAWN " + file + " as " + (changes ? name : std::string("unchanged")) + " at " + std::to_string(W) + "x" + std::to_string(H));
        line("  the unchanged frame: " + verdict);
        for (const std::string& s : vo.lines)
            line("  " + s);
        if (changes)
        {
            benchreplay::ListRead a, b;
            std::vector<std::string> diff;
            size_t changed = 0;
            if (!benchreplay::ReadList(listBefore, a, err) || !benchreplay::ReadList(listAfter, b, err))
                diff.push_back("not compared: " + err), changed = 1;
            else
                benchreplay::DiffLists(a, b, diff, changed);
            line(changed ? "  changed from the unchanged frame:" : "  changed from the unchanged frame: NOTHING (the override is not read in this state, or it equals the spec)");
            for (const std::string& s : diff)
                line("    " + s);
        }
        for (const std::string& s : vo.notes)
            line("  " + s);
    }
    char sum[256];
    snprintf(sum, sizeof sum, "flbench replay (variant %s): %zu records: %d drawn, %d failed%s", name.c_str(), records.size(), drawn,
             failed, differing ? ", the unchanged frame differs from the game's in some" : "");
    report += std::string(sum) + "\n";
    printf("%s\n", sum);
    if (!out.empty())
    {
        std::string error;
        if (!fldl::WriteFile(out + "\\variant.txt", "# " + fldl::Marker() + "\n" + report) || !fldl::WriteAtlas(out + "\\replay_atlas", true, error))
        {
            fprintf(stderr, "flbench: %s\n", error.empty() ? "cannot write the report" : error.c_str());
            return 1;
        }
        printf("flbench: the lists, replay_atlas.png / .json and variant.txt in %s\n", out.c_str());
    }
    return failed ? 5 : differing ? 4 : 0;
}

static int ReplayMain(int argc, char** argv)
{
    std::wstring install;
    std::string out, variant;
    bool brief = false, looks = false, listsDiffering = false;
    std::vector<std::string> records;
    benchreplay::Overrides ov;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        std::string why;
        if (a == "--install" && i + 1 < argc)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end());
        }
        else if (a == "--out" && i + 1 < argc)
            out = argv[++i];
        else if (a == "--brief")
            brief = true;
        else if (a == "--looks")
            looks = true;
        else if (a == "--lists" && i + 1 < argc)
        {
            const std::string m = argv[++i];
            if (m != "all" && m != "differing")
                return fprintf(stderr, "flbench: --lists all|differing\n"), 1;
            listsDiffering = m == "differing";
        }
        else if (a == "--set" && i + 1 < argc)
        {
            if (!benchreplay::ParseSet(argv[++i], ov, why))
                return fprintf(stderr, "flbench: %s\n", why.c_str()), 1;
        }
        else if (a == "--layout" && i + 1 < argc)
        {
            if (!ov.layout.empty())
                return fprintf(stderr, "flbench: one --layout file a run\n"), 1;
            std::string text;
            const std::string file = argv[++i];
            if (!ReadText(file, text))
                return fprintf(stderr, "flbench: cannot read %s\n", file.c_str()), 1;
            if (!benchreplay::ReadLayout(text, ov.layout, why))
                return fprintf(stderr, "flbench: %s: %s\n", file.c_str(), why.c_str()), 1;
        }
        else if (a == "--size" && i + 1 < argc)
        {
            if (sscanf_s(argv[++i], "%dx%d", &ov.w, &ov.h) != 2 || ov.w < 100 || ov.h < 100 || ov.w > 16384 || ov.h > 16384)
                return fprintf(stderr, "flbench: --size WxH, 100..16384 a side\n"), 1;
        }
        else if (a == "--name" && i + 1 < argc)
        {
            variant = argv[++i];
            for (char c : variant)
                if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_' && c != '.')
                    return fprintf(stderr, "flbench: --name: letters, digits, - _ . only\n"), 1;
            if (variant == "unchanged" || variant == "bench")
                return fprintf(stderr, "flbench: --name %s is the bench's own word for the unchanged frame\n", variant.c_str()), 1;
        }
        else if (a.rfind("--", 0) == 0)
            return Usage();
        else
        {
            const size_t before = records.size();
            Records(a, records);
            if (records.size() == before)
            {
                fprintf(stderr, "flbench: no record at %s\n", a.c_str());
                return 1;
            }
        }
    }
    if (install.empty() || records.empty())
        return Usage();
    if (!out.empty())
    {
        CreateDirectoryA(out.c_str(), nullptr);
        if (fopen_s(&g_log, (out + "\\bench.log").c_str(), "wb") != 0)
            g_log = nullptr;
    }
    LogSetSink(LogSink, ExeDir().c_str());
    std::string why;
    if (const int opened = kitlist::Open(kitlist::Source::Install, install, why))
    {
        fprintf(stderr, "flbench: refused: %s\n", why.c_str());
        return opened;
    }
    const std::string benchBuild = FirstLine(ExeDir() + "build_info.txt");
    if (ov.Any())
        return VariantMain(records, ov, variant.empty() ? "variant" : variant, out, brief, benchBuild);
    auto doc = std::make_unique<hud2state::StateDoc>();
    auto run = std::make_unique<benchreplay::Run>();
    int failed = 0, differing = 0, fonts = 0, equal = 0, exact = 0, partial = 0, listsKept = 0;
    std::string report;
    std::vector<std::string> holesMet, lookPrints;
    // the measures per replayed frame (replay.h Run: allocations in Step and Draw, glyph lookups and map finds in Draw): sums
    // and maxima over the records that replayed
    unsigned long long mSum[4] = {}, mMax[4] = {};
    int measured = 0;
    for (const std::string& path : records)
    {
        const std::string dir = path.substr(0, path.find_last_of("\\/") + 1), file = path.substr(dir.size());
        std::string text, err, gameList;
        auto line = [&](const std::string& s)
        {
            report += s + "\n";
            if (!brief || s.rfind("  ", 0) != 0)
                printf("%s\n", s.c_str());
        };
        std::vector<hud2state::RetiredMember> retired;
        std::vector<std::string> missing; // (a record older than a member added since: partial, never judged equal)
        if (!ReadText(path, text) || !hud2state::Read(text, *doc, &err, &retired, &missing))
        {
            ++failed;
            line("FAILED " + file + ": the record does not read: " + (err.empty() ? "cannot open" : err));
            continue;
        }
        benchreplay::Replay(*doc, *run);
        std::string list;
        fldl::Meta meta;
        meta.state = doc->state, meta.buildGame = doc->build, meta.buildBench = benchBuild, meta.priv = true;
        meta.record = file, meta.inputs = doc->list.inputs;
        if (run->ok && !fldl::ListJson(meta, run->underDrawn ? &run->under : nullptr, run->over, {}, list, err))
            run->ok = false, run->error = "the bench's list: " + err;
        if (!run->ok)
        {
            ++failed;
            line("FAILED " + file + ": " + run->error + (missing.empty() ? "" : " (partial, " + benchreplay::PartialNote(missing) + ")"));
            benchreplay::Unbind();
            continue;
        }
        {
            const unsigned long long m[4] = {run->allocStep, run->allocDraw, run->glyphsDraw, run->mapFindsDraw};
            for (int i = 0; i < 4; ++i)
                mSum[i] += m[i], mMax[i] = (std::max)(mMax[i], m[i]);
            ++measured;
        }
        benchreplay::Verdict v;
        if (!ReadText(dir + doc->list.file, gameList))
            ++v.differences, v.lines.push_back("the game's list " + doc->list.file + " is not beside the record");
        else
            benchreplay::Compare(*doc, gameList, *run, list, v, &retired, &missing);
        benchreplay::Unbind();
        // (--lists differing: a list equal to the game's bit for bit is not written; anything else - differing, a font,
        // partial, equal within the tolerances - is)
        const bool bitForBit = !v.partial && !v.differences && !v.fontDifferences && v.exactOver && v.exactUnder;
        if (!out.empty() && (!listsDiffering || !bitForBit))
        {
            const std::string name = file.substr(0, file.size() - 13) + ".bench.fldl.json";
            if (!fldl::WriteFile(out + "\\" + name, list))
            {
                fprintf(stderr, "flbench: cannot write %s\\%s\n", out.c_str(), name.c_str());
                return 1;
            }
            ++listsKept;
        }
        if (v.partial)
        {
            // cannot judge: drawn and compared, the differences listed, never counted as equal or as a fault of the code
            ++partial;
            line("PARTIAL " + file + ": " + benchreplay::PartialNote(missing) + "; " +
                 (v.differences ? std::to_string(v.differences) + " differences from the game's" : std::string("no difference found")) +
                 ", not judged");
        }
        else
        {
            const char* verdict = v.differences ? "DIFFERS" : v.fontDifferences ? "FONT" : "EQUAL";
            differing += v.differences > 0, fonts += !v.differences && v.fontDifferences > 0, equal += !v.differences && !v.fontDifferences;
            exact += !v.differences && !v.fontDifferences && v.exactOver && v.exactUnder;
            line(std::string(verdict) + " " + file + (v.exactOver && v.exactUnder ? " (bit for bit)" : ""));
        }
        for (const std::string& s : v.lines)
            line("  " + s);
        for (const std::string& s : v.holes)
        {
            line("  hole " + s);
            if (std::find(holesMet.begin(), holesMet.end(), s.substr(0, s.find(':'))) == holesMet.end())
                holesMet.push_back(s.substr(0, s.find(':')));
        }
        for (const std::string& s : v.notes)
            line("  " + s);
        if (looks) // (the arch's looks for the frame's look key, resolved from the install: shown, not judged)
        {
            std::string lwhy;
            if (const reticlelook::Look* look = kitlist::LookFor(reticlerules::KeyOf(doc->in.reticle), lwhy))
            {
                int pics = 0;
                for (int t = 0; t < static_cast<int>(look->tiles.size()); ++t)
                    pics += kitlist::PictureOf(*look, t) != nullptr;
                char k[64];
                snprintf(k, sizeof k, "ship %08X shield %08X", look->key.ship, look->key.shield);
                line("  looks (shown, not judged): " + std::string(k) + ", print " + reticlelook::Print(*look) + ", " +
                     std::to_string(look->tiles.size()) + " pictures, " + std::to_string(pics) + " as textures; shield " +
                     (look->shield.ok ? "resolved" : reticlelook::WhyName(look->shield.why)) + ", hull " +
                     (look->hull.ok ? "resolved" : reticlelook::WhyName(look->hull.why)));
                if (std::find(lookPrints.begin(), lookPrints.end(), reticlelook::Print(*look)) == lookPrints.end())
                    lookPrints.push_back(reticlelook::Print(*look));
            }
            else
                line("  looks (shown, not judged): none (" + lwhy + ")");
        }
    }
    if (looks)
    {
        report += "looks: " + std::to_string(lookPrints.size()) + " distinct prints\n";
        printf("looks: %zu distinct prints\n", lookPrints.size());
    }
    char sum[256];
    snprintf(sum, sizeof sum, "flbench replay: %zu records: %d equal (%d bit for bit), %d differ, %d font, %d failed%s", records.size(),
             equal, exact, differing, fonts, failed,
             partial ? (", " + std::to_string(partial) + " partial (not judged)").c_str() : "");
    std::string holes;
    for (const std::string& h : holesMet)
        holes += " " + h;
    report += std::string(sum) + "\nholes met:" + (holes.empty() ? " none" : holes) + "\n";
    printf("%s\nholes met:%s\n", sum, holes.empty() ? " none" : holes.c_str());
    if (measured) // (shown, never judged: a cost measure, the records in this order - the kit's caches carry from one to the next)
    {
        const double n = static_cast<double>(measured);
        char ms[320];
        snprintf(ms, sizeof ms,
                 "measures per replayed frame (mean / max over %d): allocations Step %.1f / %llu, Draw %.1f / %llu; glyph lookups in Draw %.1f / "
                 "%llu, of them map finds %.1f / %llu",
                 measured, mSum[0] / n, mMax[0], mSum[1] / n, mMax[1], mSum[2] / n, mMax[2], mSum[3] / n, mMax[3]);
        report += std::string(ms) + "\n";
        printf("%s\n", ms);
    }
    if (!out.empty())
    {
        std::string error;
        if (listsDiffering)
        {
            const std::string kept = "lists kept: " + std::to_string(listsKept) + " of " + std::to_string(records.size()) +
                                     " (--lists differing: the records not equal bit for bit; --lists all writes every one)";
            report += kept + "\n";
            printf("%s\n", kept.c_str());
        }
        const bool atlas = !listsDiffering || listsKept > 0;
        if (!fldl::WriteFile(out + "\\level1.txt", "# " + fldl::Marker() + "\n" + report) ||
            (atlas && !fldl::WriteAtlas(out + "\\replay_atlas", true, error)))
        {
            fprintf(stderr, "flbench: %s\n", error.empty() ? "cannot write the report" : error.c_str());
            return 1;
        }
        printf("flbench: %slevel1.txt in %s\n", atlas ? "the bench's lists, replay_atlas.png / .json and " : "", out.c_str());
    }
    return failed ? 5 : differing ? 4 : fonts ? 3 : partial ? 6 : 0;
}

// ---------------------------------------------------------------- centre: two numbers per layout (centre.h)
// Every record named is drawn as Standard and as Focus (a variant: --set hud_preset), its over pass's centre cover and the
// recorder's eye travel measured (centre.h), one row per record and preset, then a summary per preset and context (calm /
// fight: the record's FrameIn::combat): the mean ("steady") and the largest ("peak"). Report only: exit 0 every record drawn,
// 1 an error, 2 the install refused, 5 a record that did not draw.
//
// contrast (contrast.h): the same draws; per text item the recorder drew (kind 'T', alpha read), its fill colour and
// whether it has the kit's navy outline, read from the text layers' vertices in its box, and its worst contrast over every
// grey backdrop. One line per distinct text (tag, words, size, colour) under its need (4.5:1, 3:1 large) as WARN, then
// the counts. Report only: the exits as centre's.
static void ContrastOf(const std::string& file, int preset, const std::vector<hud2kit::Drawn>& rec, const benchreplay::Run& run,
                       std::vector<std::string>& warns, int& texts, int& below, int& fading,
                       std::vector<std::string>* belowTags = nullptr) // (the sweep's: each text under its need, by its tag)
{
    for (const hud2kit::Drawn& d : rec)
    {
        if (d.kind != 'T' || d.alpha < benchcentre::kVisibleAlpha || d.text.empty())
            continue;
        const float pad = std::max(1.0f, d.size * 0.06f) + 1;
        std::vector<std::pair<unsigned, int>> fills;
        bool outlined = false;
        for (int l = hud2kit::LTextSmall; l <= hud2kit::LTextCaption; ++l)
            for (const hud2kit::Vertex& v : run.over.v[l])
            {
                const float x = v.x + 0.5f, y = v.y + 0.5f;
                if (x < d.x0 - pad || x > d.x1 + pad || y < d.y0 - pad || y > d.y1 + pad || !(v.color >> 24))
                    continue;
                if ((v.color & 0xFFFFFF) == benchcontrast::kNavy)
                {
                    outlined = true;
                    continue;
                }
                auto it = std::find_if(fills.begin(), fills.end(), [&](const std::pair<unsigned, int>& f) { return f.first == v.color; });
                if (it == fills.end())
                    fills.push_back({v.color, 1});
                else
                    ++it->second;
            }
        if (fills.empty())
            continue; // (a text the layers do not hold here: drawn in another pass)
        const unsigned fill = std::max_element(fills.begin(), fills.end(), [](auto& a, auto& b) { return a.second < b.second; })->first;
        if ((fill >> 24) < 0x80)
        {
            ++fading; // (a text fading in or out: the settled look is judged, in another frame)
            continue;
        }
        // the plates under it: every shape triangle holding the text's centre, in drawing order (a quad's two triangles meet
        // on a diagonal: a centre on it would count the quad twice, so one triangle per quad, by the vertex count's sixes)
        std::vector<unsigned> plates;
        const float px = (d.x0 + d.x1) * 0.5f, py = (d.y0 + d.y1) * 0.5f;
        const std::vector<hud2kit::Vertex>& sv = run.over.v[hud2kit::LShape];
        for (size_t t = 0; t + 2 < sv.size(); t += 3)
        {
            const hud2kit::Vertex &A = sv[t], &B = sv[t + 1], &C = sv[t + 2];
            const float e0 = (B.x - A.x) * (py - 0.5f - A.y) - (B.y - A.y) * (px - 0.5f - A.x),
                        e1 = (C.x - B.x) * (py - 0.5f - B.y) - (C.y - B.y) * (px - 0.5f - B.x),
                        e2 = (A.x - C.x) * (py - 0.5f - C.y) - (A.y - C.y) * (px - 0.5f - C.x);
            if (((e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0)) && (A.color >> 24))
            {
                plates.push_back(A.color);
                if (t + 5 < sv.size() && sv[t + 3].color == A.color) // the same quad's second triangle: two corners shared
                {
                    int shared = 0;
                    for (size_t i = t; i < t + 3; ++i)
                        for (size_t j = t + 3; j < t + 6; ++j)
                            shared += sv[i].x == sv[j].x && sv[i].y == sv[j].y;
                    t += shared >= 2 ? 3 : 0;
                }
            }
        }
        const benchcontrast::Worst w = benchcontrast::WorstContrast(fill, outlined, plates);
        ++texts;
        if (w.ratio >= benchcontrast::Need(d.size))
            continue;
        ++below;
        if (belowTags)
            belowTags->push_back(d.tag);
        std::string words;
        for (wchar_t c : d.text)
            words += c < 128 ? (char)c : '?';
        char b[512];
        char on[48] = "no plate";
        if (!plates.empty())
            snprintf(on, sizeof on, "%zu plate(s), top %08X", plates.size(), plates.back());
        snprintf(b, sizeof b, "WARN %-12s %4.1fpx %08X %s, %s %5.2f:1 (needs %.1f; worst on grey %d) \"%s\"", d.tag, d.size, fill,
                 outlined ? "outlined" : "NO OUTLINE", on, w.ratio, benchcontrast::Need(d.size), w.grey, words.substr(0, 40).c_str());
        bool seen = false; // (one line per distinct text: the first record that drew it named)
        for (const std::string& s : warns)
            seen = seen || s.rfind(b, 0) == 0;
        if (!seen)
            warns.push_back(std::string(b) + "  [" + file + (preset ? " Focus" : " Standard") + "]");
    }
}

static int CentreMain(int argc, char** argv)
{
    const bool contrast = std::string(argv[1]) == "contrast";
    std::vector<std::string> warns;
    int texts = 0, below = 0, fading = 0;
    std::wstring install;
    std::string out;
    std::vector<std::string> records;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--install" && i + 1 < argc)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end());
        }
        else if (a == "--out" && i + 1 < argc)
            out = argv[++i];
        else if (a.rfind("--", 0) == 0)
            return Usage();
        else
        {
            const size_t before = records.size();
            Records(a, records);
            if (records.size() == before)
                return fprintf(stderr, "flbench: no record at %s\n", a.c_str()), 1;
        }
    }
    if (install.empty() || records.empty())
        return Usage();
    LogSetSink(LogSink, ExeDir().c_str());
    std::string why;
    if (const int opened = kitlist::Open(kitlist::Source::Install, install, why))
        return fprintf(stderr, "flbench: refused: %s\n", why.c_str()), opened;
    std::sort(records.begin(), records.end());
    std::string report;
    auto line = [&](const std::string& s)
    {
        report += s + "\n";
        printf("%s\n", s.c_str());
    };
    char b[512];
    if (contrast)
        line("# contrast: each drawn text's worst ratio over every grey backdrop, its fill against its navy outline (contrast.h); "
             "WARN under 4.5:1 (3:1 at 18.66 px and up); report only");
    else
    {
    line("# centre cover: share of the disc r " + std::to_string(benchcentre::kCoverR).substr(0, 4) +
         " H round the crosshair (screen centre) that the over pass's triangles cover (glyph quads whole: an upper bound)");
    std::string weights = "# eye travel: weighted mean distance (x H) from the crosshair of the nearest drawn item per value; weights:";
    for (const benchcentre::Read& r : benchcentre::kReads)
    {
        snprintf(b, sizeof b, " %s %.1f (", r.name, r.weight);
        weights += b;
        for (int k = 0; k < 3 && r.tags[k]; ++k)
            weights += std::string(k ? " " : "") + r.tags[k];
        weights += ")";
    }
    line(weights + "; a judgement, never a gate");
    line("record\tpreset\tcontext\tcover\ttravel\tshield\thull\tspeed\ttarget\talert");
    }
    struct Acc
    {
        int n = 0, nt = 0;
        double cover = 0, coverMax = 0, travel = 0, travelMax = 0;
    } acc[2][2]; // [preset][fight]
    auto doc = std::make_unique<hud2state::StateDoc>();
    auto run = std::make_unique<benchreplay::Run>();
    int failed = 0;
    for (const std::string& path : records)
    {
        const std::string file = path.substr(path.find_last_of("\\/") + 1);
        std::string text, err;
        std::vector<std::string> missing; // (a partial record is measured from its members' defaults, and said)
        if (!ReadText(path, text) || !hud2state::Read(text, *doc, &err, nullptr, &missing))
        {
            ++failed, line("FAILED " + file + ": the record does not read: " + (err.empty() ? "cannot open" : err));
            continue;
        }
        if (!missing.empty())
            line("PARTIAL " + file + ": " + benchreplay::PartialNote(missing) + "; measured with their defaults");
        const bool fight = doc->in.combat;
        for (int preset = 0; preset < 2; ++preset)
        {
            benchreplay::Overrides ov;
            ov.set.push_back({"hud_preset", std::to_string(preset)});
            benchreplay::VariantOut vo;
            std::vector<hud2kit::Drawn> rec;
            hud2kit::Record(&rec);
            benchreplay::ReplayVariant(*doc, ov, *run, vo);
            hud2kit::Record(nullptr);
            if (!run->ok)
            {
                ++failed, line("FAILED " + file + " preset " + std::to_string(preset) + ": " + run->error);
                benchreplay::Unbind();
                continue;
            }
            if (contrast)
            {
                ContrastOf(file, preset, rec, *run, warns, texts, below, fading);
                benchreplay::Unbind();
                continue;
            }
            const float W = (float)run->over.sw, H = (float)run->over.sh, cx = W / 2, cy = H / 2;
            std::vector<float> xy;
            std::vector<unsigned char> alpha;
            for (int l = 0; l < hud2kit::LCount; ++l)
                for (const hud2kit::Vertex& v : run->over.v[l])
                    xy.push_back(v.x + 0.5f), xy.push_back(v.y + 0.5f), alpha.push_back((unsigned char)(v.color >> 24)); // (the kit's -0.5 texel shift undone)
            const float cover = benchcentre::Cover(xy, alpha, cx, cy, benchcentre::kCoverR * H);
            const benchcentre::Travel t = benchcentre::EyeTravel(rec, cx, cy, H);
            benchreplay::Unbind();
            snprintf(b, sizeof b, "%s\t%s\t%s\t%.3f\t%s", file.c_str(), preset ? "Focus" : "Standard", fight ? "fight" : "calm", cover,
                     t.mean < 0 ? "-" : std::to_string(t.mean).substr(0, 5).c_str());
            std::string row = b;
            for (int r = 0; r < benchcentre::kReadCount; ++r)
                row += "\t" + (t.dist[r] < 0 ? std::string("-") : std::to_string(t.dist[r]).substr(0, 5));
            line(row);
            Acc& a = acc[preset][fight];
            ++a.n, a.cover += cover, a.coverMax = std::max(a.coverMax, (double)cover);
            if (t.mean >= 0)
                ++a.nt, a.travel += t.mean, a.travelMax = std::max(a.travelMax, (double)t.mean);
        }
    }
    if (contrast)
    {
        for (const std::string& w : warns)
            line(w);
        line("# texts read: " + std::to_string(texts) + ", under their need: " + std::to_string(below) + " (" +
             std::to_string(warns.size()) + " distinct); fading (alpha under 0.5), not judged: " + std::to_string(fading));
    }
    else
        line("# summary: preset, context, frames, cover steady (mean) / peak (max), travel steady / peak");
    for (int p = 0; p < 2 && !contrast; ++p)
        for (int f = 0; f < 2; ++f)
        {
            const Acc& a = acc[p][f];
            snprintf(b, sizeof b, "%-8s %-5s %4d  cover %.3f / %.3f  travel %.3f / %.3f", p ? "Focus" : "Standard", f ? "fight" : "calm", a.n,
                     a.n ? a.cover / a.n : 0.0, a.coverMax, a.nt ? a.travel / a.nt : 0.0, a.travelMax);
            line(b);
        }
    if (failed)
        line("FAILED records: " + std::to_string(failed));
    if (!out.empty() && !fldl::WriteFile(out, "# " + fldl::Marker() + "\n" + report))
        return fprintf(stderr, "flbench: cannot write %s\n", out.c_str()), 1;
    return failed ? 5 : 0;
}

// ---------------------------------------------------------------- ink: the sightline and the lower centre (centre.h ink)
// Every record named, drawn as Standard and as Focus: the over pass's ink map (centre.h InkMap: each layer's texture alpha
// from the bench's own atlases, kitlist::Textures, matched by set name and size), then per record and preset the disc's
// cover / ink / fixed / tied, the lower-centre band's cover / ink / scene ink, and the lowest reading ratio of a text other
// than the ring's against the ring numerals' own; then per preset and context the steady (mean) and peak (max) of each,
// and per text group (the tag's first word) its reading ratios against the ring numerals'. Report only: the exits as centre's.
static int InkMain(int argc, char** argv)
{
    std::wstring install;
    std::string out;
    std::vector<std::string> records;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--install" && i + 1 < argc)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end());
        }
        else if (a == "--out" && i + 1 < argc)
            out = argv[++i];
        else if (a.rfind("--", 0) == 0)
            return Usage();
        else
        {
            const size_t before = records.size();
            Records(a, records);
            if (records.size() == before)
                return fprintf(stderr, "flbench: no record at %s\n", a.c_str()), 1;
        }
    }
    if (install.empty() || records.empty())
        return Usage();
    LogSetSink(LogSink, ExeDir().c_str());
    std::string why;
    if (const int opened = kitlist::Open(kitlist::Source::Install, install, why))
        return fprintf(stderr, "flbench: refused: %s\n", why.c_str()), opened;
    std::sort(records.begin(), records.end());
    std::string report;
    auto line = [&](const std::string& s)
    {
        report += s + "\n";
        printf("%s\n", s.c_str());
    };
    char b[640];
    snprintf(b, sizeof b,
             "# ink (centre.h): disc r %.2f H round the crosshair - cover (any triangle), ink (area x opacity, glyphs by their texels), "
             "tied (in a box of %s / %s), fixed (the rest); band x %.2f-%.2f W, y %.2f-%.2f H - cover, ink, scene (ink outside the ship "
             "ESTIMATE: ellipse at 0.5 W, %.2f H, half-axes %.2f x %.2f H); reading ratio = text em / distance from the crosshair "
             "(ring = the ring's numerals, other = the lowest of the rest); report only",
             benchcentre::kCoverR, benchcentre::kTiedTags[0], benchcentre::kTiedTags[1], benchcentre::kBandX0, benchcentre::kBandX1,
             benchcentre::kBandY0, benchcentre::kBandY1, benchcentre::kShipCy, benchcentre::kShipRx, benchcentre::kShipRy);
    line(b);
    line("record\tsize\tpreset\tcontext\tdisc_cover\tdisc_ink\tdisc_fixed\tdisc_tied\tband_cover\tband_ink\tband_scene\tratio_ring\tratio_other\tother_tag");
    struct Acc
    {
        int n = 0;
        double sum[7] = {}, max[7] = {};
    } acc[2][2];
    struct Low
    {
        float ratio;
        std::string what;
    };
    std::vector<Low> others; // every non-ring text's ratio, named
    struct Any
    {
        float ratio;
        bool ring;
        std::string tag;
    };
    std::vector<Any> allRatios;
    float ringLow = -1;
    int noPixels = 0, failed = 0;
    auto doc = std::make_unique<hud2state::StateDoc>();
    auto run = std::make_unique<benchreplay::Run>();
    for (const std::string& path : records)
    {
        const std::string file = path.substr(path.find_last_of("\\/") + 1);
        std::string text, err;
        std::vector<std::string> missing; // (a partial record is measured from its members' defaults, and said)
        if (!ReadText(path, text) || !hud2state::Read(text, *doc, &err, nullptr, &missing))
        {
            ++failed, line("FAILED " + file + ": the record does not read: " + (err.empty() ? "cannot open" : err));
            continue;
        }
        if (!missing.empty())
            line("PARTIAL " + file + ": " + benchreplay::PartialNote(missing) + "; measured with their defaults");
        const bool fight = doc->in.combat;
        for (int preset = 0; preset < 2; ++preset)
        {
            benchreplay::Overrides ov;
            ov.set.push_back({"hud_preset", std::to_string(preset)});
            benchreplay::VariantOut vo;
            std::vector<hud2kit::Drawn> rec;
            hud2kit::Record(&rec);
            benchreplay::ReplayVariant(*doc, ov, *run, vo);
            hud2kit::Record(nullptr);
            if (!run->ok)
            {
                ++failed, line("FAILED " + file + " preset " + std::to_string(preset) + ": " + run->error);
                benchreplay::Unbind();
                continue;
            }
            const int W = run->over.sw, H = run->over.sh;
            std::vector<benchcentre::InkTri> tris;
            for (int l = 0; l < hud2kit::LCount; ++l)
            {
                benchcentre::AlphaTex tex;
                if (const fldl::Texture* d = run->over.tex[l])
                    for (const auto& t : kitlist::Textures())
                        if (t->set == d->set && t->w == d->w && t->h == d->h && t->argb.size() == (size_t)t->w * t->h)
                        {
                            tex.w = t->w, tex.h = t->h, tex.argb = t->argb.data();
                            break;
                        }
                const std::vector<hud2kit::Vertex>& v = run->over.v[l];
                if (!tex.argb && !v.empty())
                    ++noPixels;
                for (size_t k = 0; k + 2 < v.size(); k += 3)
                {
                    benchcentre::InkTri t;
                    for (int c = 0; c < 3; ++c)
                        t.x[c] = v[k + c].x + 0.5f, t.y[c] = v[k + c].y + 0.5f, t.u[c] = v[k + c].u, t.v[c] = v[k + c].v,
                        t.a[c] = (float)(v[k + c].color >> 24) / 255.0f; // (the kit's -0.5 texel shift undone, as centre)
                    t.tex = tex;
                    tris.push_back(t);
                }
            }
            std::vector<float> ink;
            std::vector<unsigned char> any;
            benchcentre::InkMap(W, H, tris, ink, any);
            const benchcentre::InkOut o = benchcentre::InkMeasures(W, H, ink, any, rec);
            const std::vector<benchcentre::TextRatio> ratios = benchcentre::ReadingRatios(rec, W * 0.5f, H * 0.5f);
            benchreplay::Unbind();
            float ring = -1, other = -1;
            const char* otherTag = "-";
            for (const benchcentre::TextRatio& r : ratios)
                allRatios.push_back({r.ratio, r.ring, r.tag ? r.tag : ""});
            for (const benchcentre::TextRatio& r : ratios)
                if (r.ring)
                    ring = ring < 0 ? r.ratio : std::min(ring, r.ratio);
                else
                {
                    if (other < 0 || r.ratio < other)
                        other = r.ratio, otherTag = r.tag;
                    others.push_back({r.ratio, std::string(r.tag) + " [" + file + (preset ? " Focus" : " Standard") + "]"});
                }
            if (ring >= 0)
                ringLow = ringLow < 0 ? ring : std::min(ringLow, ring);
            auto num = [](float v) { return v < 0 ? std::string("-") : std::to_string(v).substr(0, 5); };
            snprintf(b, sizeof b, "%s\t%dx%d\t%s\t%s\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%s\t%s\t%s", file.c_str(), W, H,
                     preset ? "Focus" : "Standard", fight ? "fight" : "calm", o.discCover, o.discInk, o.discFixed, o.discTied, o.bandCover,
                     o.bandInk, o.bandScene, num(ring).c_str(), num(other).c_str(), otherTag);
            line(b);
            Acc& a = acc[preset][fight];
            const float vals[7] = {o.discCover, o.discInk, o.discFixed, o.discTied, o.bandCover, o.bandInk, o.bandScene};
            ++a.n;
            for (int k = 0; k < 7; ++k)
                a.sum[k] += vals[k], a.max[k] = std::max(a.max[k], (double)vals[k]);
        }
    }
    line("# summary: preset, context, frames; steady (mean) / peak (max) of disc cover, disc ink, disc fixed, disc tied, band cover, band ink, band scene");
    for (int p = 0; p < 2; ++p)
        for (int f = 0; f < 2; ++f)
        {
            const Acc& a = acc[p][f];
            std::string row;
            snprintf(b, sizeof b, "%-8s %-5s %4d ", p ? "Focus" : "Standard", f ? "fight" : "calm", a.n);
            row = b;
            for (int k = 0; k < 7; ++k)
            {
                snprintf(b, sizeof b, " %.3f/%.3f", a.n ? a.sum[k] / a.n : 0.0, a.max[k]);
                row += b;
            }
            line(row);
        }
    // per group (the tag's first word; the ring's numerals are "ring"): texts, lowest, median, and the median as a share of
    // the ring numerals' median (the baseline he reads today without moving his eye)
    std::vector<std::pair<std::string, std::vector<float>>> groups;
    for (const auto& [ratio, ring, tag] : allRatios)
    {
        const std::string g = ring ? std::string("ring") : tag.empty() ? std::string("(untagged)") : tag.substr(0, tag.find('.'));
        auto it = std::find_if(groups.begin(), groups.end(), [&](auto& x) { return x.first == g; });
        if (it == groups.end())
            groups.push_back({g, {}}), it = groups.end() - 1;
        it->second.push_back(ratio);
    }
    float ringMedian = -1;
    for (auto& [g, v] : groups)
    {
        std::sort(v.begin(), v.end());
        if (g == "ring")
            ringMedian = v[v.size() / 2];
    }
    std::sort(groups.begin(), groups.end(), [](auto& x, auto& y) { return x.second[x.second.size() / 2] > y.second[y.second.size() / 2]; });
    line("# reading ratio (text em / distance from the crosshair) per group: texts, lowest, median, median / the ring numerals' median");
    for (const auto& [g, v] : groups)
    {
        const float med = v[v.size() / 2];
        snprintf(b, sizeof b, "  %-12s %5zu  %.3f  %.3f  %s", g.c_str(), v.size(), v.front(), med,
                 ringMedian > 0 ? std::to_string(med / ringMedian).substr(0, 4).c_str() : "-");
        line(b);
    }
    std::sort(others.begin(), others.end(), [](const Low& x, const Low& y) { return x.ratio < y.ratio; });
    snprintf(b, sizeof b, "# the ring numerals' lowest ratio %s; the three lowest other texts:",
             ringLow < 0 ? "- (none drawn in these records)" : std::to_string(ringLow).substr(0, 5).c_str());
    line(b);
    for (size_t k = 0; k < others.size() && k < 3; ++k)
        line("  " + std::to_string(others[k].ratio).substr(0, 5) + "  " + others[k].what);
    if (noPixels)
        line("# layers whose texture pixels the bench lacked (counted at vertex alpha, an upper bound): " + std::to_string(noPixels));
    if (failed)
        line("FAILED records: " + std::to_string(failed));
    if (!out.empty() && !fldl::WriteFile(out, "# " + fldl::Marker() + "\n" + report))
        return fprintf(stderr, "flbench: cannot write %s\n", out.c_str()), 1;
    return failed ? 5 : 0;
}

// ---------------------------------------------------------------- cost: what a pass asks of the graphics card (drawcost.h)
// Every record named, drawn as Standard and as Focus: the over pass's (and the under pass's, when drawn) draw calls,
// vertices and blended area in screens, Draw's glyph lookups and the heap allocations of Step and Draw (allocount.h); per
// part (the kit's tag cuts, drawcost.h Parts: a tag's first word) its vertices, area and glyph lookups; the under pass as
// the part `under`; where the arch was built (hud_arch 1 flying, as the game's ArchPass builds it) its three lists as `arch`
// and its texts' kit pass as `arch.texts`. Per state, preset and part the most
// of its records (every size and frame).
// --budgets <tsv> (the maintainer, 2 Dec 2026, docs\OWNER_WORDS.md: "Yes, budgets fail"): exit 4 when a state, preset or
// part asks more than its row or has no row; each finding names the state, the preset, the part and the measure. With no
// record named, the file's own "# records:" (folders under the FLvibed folder) are measured. A partial record (members at
// their defaults) under --budgets: exit 6 at best, never a pass. --retake --who <name> --why <reason>: the file written anew
// from what was measured with drawcost.h's headroom (a ratchet row - one noted "over: known" - with none), the
// header keeping every earlier retake's line and adding this one; --only <state>,..: only those states' rows anew. --raise
// <part>,.. (with --only): only those parts' rows are taken anew; every other part's row of those states stays its old row
// whole (the lead, 3 Dec 2026: only the named parts move; the maintainer raises a limit), --lower <part>,.. (with --raise)
// the parts whose rows take the lower of their old and new number per measure (never above the old: the ring's of the
// arch states, drawn by an arch-off stand-in in the old take), each one held at its old number named (HELD); a row nothing
// measured kept as it was (KEPT), and a part with no old row refuses (no raise from nothing). Exit 5 a record or replay
// failed, 2 the install refused, 1 an error.
namespace benchsweep
{
std::string Root(); // (sweep.cpp: the FLvibed folder)
}
static int CostMain(int argc, char** argv)
{
    std::wstring install;
    std::string out, budgetsPath, who, reason, only, raise, lower;
    bool retake = false;
    std::vector<std::string> records, recordArgs;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&](std::string& v) { return i + 1 < argc ? (v = argv[++i], true) : false; };
        if (a == "--install" && i + 1 < argc)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end());
        }
        else if (a == "--out" && next(out))
            ;
        else if ((a == "--budgets" || a == "--limits") && next(budgetsPath))
            ;
        else if (a == "--retake")
            retake = true;
        else if (a == "--who" && next(who))
            ;
        else if (a == "--why" && next(reason))
            ;
        else if (a == "--only" && next(only))
            ;
        else if (a == "--raise" && next(raise))
            ;
        else if (a == "--lower" && next(lower))
            ;
        else if (a.rfind("--", 0) == 0)
            return Usage();
        else
            recordArgs.push_back(a);
    }
    if (install.empty())
        return Usage();
    if (retake && (budgetsPath.empty() || who.empty() || reason.empty()))
        return fprintf(stderr, "flbench cost: --retake writes the budgets: --budgets <tsv>, --who <name> and --why <reason> (no silent raise)\n"), 1;
    for (const std::string* s : {&who, &reason, &only, &raise, &lower})
        if (s->find_first_of("\t\r\n") != std::string::npos)
            return fprintf(stderr, "flbench cost: --who / --why / --only / --raise / --lower on one line, no tab\n"), 1;
    if (!raise.empty() && (!retake || only.empty()))
        return fprintf(stderr, "flbench cost: --raise names the parts a --retake --only may raise\n"), 1;
    if (!lower.empty() && raise.empty())
        return fprintf(stderr, "flbench cost: --lower names the parts a --raise retake lowers (the others keep their old row)\n"), 1;
    std::vector<benchcost::Limit> limits;
    std::vector<std::string> head;
    if (!budgetsPath.empty())
    {
        std::string text, err;
        if (!ReadText(budgetsPath, text))
        {
            if (!retake)
                return fprintf(stderr, "flbench cost: cannot read %s\n", budgetsPath.c_str()), 1;
        }
        else if (!benchcost::ReadLimits(text, limits, &head, &err))
            return fprintf(stderr, "flbench cost: %s does not read: %s\n", budgetsPath.c_str(), err.c_str()), 1;
    }
    // the records: those named, else the budget file's own (as the sweep's baseline names its records)
    const std::string root = benchsweep::Root();
    std::vector<std::string> recordRel;
    if (recordArgs.empty())
    {
        recordRel = benchcost::RecordsOf(head);
        if (recordRel.empty())
            return fprintf(stderr, "flbench cost: no record named, and %s names none (\"# records: <folder>\")\n",
                           budgetsPath.empty() ? "no budget file" : budgetsPath.c_str()), 1;
        for (const std::string& r : recordRel)
            recordArgs.push_back(root + r);
    }
    else
        for (std::string a : recordArgs)
        {
            std::replace(a.begin(), a.end(), '/', '\\');
            recordRel.push_back(a.size() > root.size() && _strnicmp(a.c_str(), root.c_str(), root.size()) == 0 ? a.substr(root.size()) : a);
        }
    for (const std::string& a : recordArgs)
    {
        const size_t before = records.size();
        Records(a, records);
        if (records.size() == before)
            return fprintf(stderr, "flbench: no record at %s\n", a.c_str()), 1;
    }
    LogSetSink(LogSink, ExeDir().c_str());
    std::string why;
    if (const int opened = kitlist::Open(kitlist::Source::Install, install, why))
        return fprintf(stderr, "flbench: refused: %s\n", why.c_str()), opened;
    std::sort(records.begin(), records.end());
    std::string report;
    auto line = [&](const std::string& s)
    {
        report += s + "\n";
        printf("%s\n", s.c_str());
    };
    line("# cost: draw calls (one per non-empty layer), vertices, blended area in screens (every triangle's area over the screen's), "
         "the under and over passes summed; Draw's glyph lookups; Step's and Draw's heap allocations (drawcost.h, allocount.h)");
    line("record\tpreset\tdraws\tvertices\tarea\tglyphs\tallocs");
    using Key = std::tuple<std::string, int, std::string>; // state, preset, part ("*" the whole frame)
    std::map<Key, benchcost::Measure> most;
    auto fold = [&most](const Key& k, const benchcost::Measure& m) {
        auto it = most.find(k);
        if (it == most.end())
            most.emplace(k, m);
        else
            benchcost::Most(it->second, m);
    };
    auto passCost = [](const kitlist::Pass& p, benchcost::Cost& c) {
        std::vector<float> xy;
        for (int l = 0; l < hud2kit::LCount; ++l)
        {
            xy.clear();
            for (const hud2kit::Vertex& v : p.v[l])
                xy.push_back(v.x), xy.push_back(v.y);
            benchcost::AddLayer(c, xy.data(), p.v[l].size(), p.sw, p.sh);
        }
    };
    auto holoCost = [](const std::vector<const std::vector<holo::Vtx>*>& lists, int sw, int sh) {
        benchcost::Cost c;
        std::vector<float> xy;
        for (const std::vector<holo::Vtx>* v : lists)
        {
            xy.clear();
            for (const holo::Vtx& x : *v)
                xy.push_back(x.x), xy.push_back(x.y);
            benchcost::AddLayer(c, xy.data(), v->size(), sw, sh);
        }
        return c;
    };
    auto doc = std::make_unique<hud2state::StateDoc>();
    auto run = std::make_unique<benchreplay::Run>();
    auto archOut = std::make_unique<reticleview::Out>();
    std::vector<benchcost::Cut> cuts;
    run->cuts = &cuts, run->arch = archOut.get();
    int failed = 0, partial = 0, archFrames = 0, archSettled = 0;
    char b[512];
    for (const std::string& path : records)
    {
        const std::string file = path.substr(path.find_last_of("\\/") + 1);
        std::string text, err;
        std::vector<std::string> missing; // (a partial record is measured from its members' defaults, and said)
        if (!ReadText(path, text) || !hud2state::Read(text, *doc, &err, nullptr, &missing))
        {
            ++failed, line("FAILED " + file + ": the record does not read: " + (err.empty() ? "cannot open" : err));
            continue;
        }
        if (!missing.empty())
            ++partial, line("PARTIAL " + file + ": " + benchreplay::PartialNote(missing) + "; measured with their defaults");
        const std::string state = benchcost::StateOf(file);
        for (int preset = 0; preset < 2; ++preset)
        {
            benchreplay::Overrides ov;
            ov.set.push_back({"hud_preset", std::to_string(preset)});
            benchreplay::VariantOut vo;
            // (twice, the second measured: the glyph lookups and the allocations of a frame's first replay depend on what
            // the bench replayed before it - the kit's and the parts' caches warm up - so the record run alone and in the
            // whole set differed; the second replay of the same frame is the steady frame the game draws, and the same in any
            // order. The draws, vertices and area are the same in both)
            benchreplay::ReplayVariant(*doc, ov, *run, vo);
            if (run->ok)
                benchreplay::Unbind(), benchreplay::ReplayVariant(*doc, ov, *run, vo);
            if (!run->ok)
            {
                ++failed, line("FAILED " + file + " preset " + std::to_string(preset) + ": " + run->error);
                benchreplay::Unbind();
                continue;
            }
            benchreplay::Unbind();
            benchcost::Measure whole;
            passCost(run->over, whole.cost);
            if (run->underDrawn)
                passCost(run->under, whole.cost);
            whole.glyphs = static_cast<long long>(run->glyphsDraw);
            whole.allocs = static_cast<long long>(run->allocStep + run->allocDraw);
            // the over pass's parts: a layer the pass does not draw (no texture: End skips it, the copy holds none) counts nothing
            std::vector<std::vector<float>> xy(hud2kit::LCount);
            std::vector<const float*> xyp;
            for (int l = 0; l < hud2kit::LCount; ++l)
            {
                const std::vector<hud2kit::Vertex>& v = run->over.v[l];
                const bool undrawn = v.empty() && run->cutEnd.counts.size() > static_cast<size_t>(l) && run->cutEnd.counts[l] > 0;
                if (undrawn)
                    for (benchcost::Cut* c = cuts.data(); c != cuts.data() + cuts.size(); ++c)
                        c->counts[l] = 0;
                if (undrawn)
                    run->cutEnd.counts[l] = 0;
                for (const hud2kit::Vertex& x : v)
                    xy[l].push_back(x.x), xy[l].push_back(x.y);
                xyp.push_back(xy[l].data());
            }
            std::map<std::string, benchcost::Measure> parts;
            size_t overVerts = 0, partVerts = 0;
            for (int l = 0; l < hud2kit::LCount; ++l)
                overVerts += run->over.v[l].size();
            const bool cut = benchcost::Parts(cuts, run->cutEnd, xyp, run->over.sw, run->over.sh, parts);
            for (const auto& [name, m] : parts)
                partVerts += m.cost.vertices;
            if (!cut || partVerts != overVerts)
            {
                snprintf(b, sizeof b, "FAILED %s preset %d: the parts do not add up to the pass (%zu of %zu vertices%s)", file.c_str(), preset,
                         partVerts, overVerts, cut ? "" : "; a cut out of order");
                ++failed, line(b);
                continue;
            }
            if (run->underDrawn)
            {
                benchcost::Measure u;
                passCost(run->under, u.cost);
                parts["under"] = u;
            }
            if (run->archBuilt) // (the arch's lists as the game's ArchPass draws them: dark, light added, over)
            {
                benchcost::Measure a, t;
                a.cost = holoCost({&archOut->list.dark, &archOut->list.light, &archOut->list.over}, run->over.sw, run->over.sh);
                passCost(run->archTexts, t.cost);
                t.glyphs = static_cast<long long>(run->glyphsArch);
                parts["arch"] = a, parts["arch.texts"] = t;
                ++archFrames, archSettled += run->archSettled;
            }
            snprintf(b, sizeof b, "%s\t%s\t%d\t%zu\t%.3f\t%lld\t%lld", file.c_str(), preset ? "Focus" : "Standard", whole.cost.draws,
                     whole.cost.vertices, whole.cost.area, whole.glyphs, whole.allocs);
            line(b);
            fold({state, preset, "*"}, whole);
            for (const auto& [name, m] : parts)
                fold({state, preset, name}, m);
        }
    }
    if (archFrames)
        line("# the arch: built in " + std::to_string(archFrames) + " replayed frame(s), " + std::to_string(archSettled) +
             " of them settled from the frame's facts at a fixed clock (the record holds none built: made before the game drew the arch)");
    // the most per state, preset and part against the budgets
    line("# the most per state, preset and part (" + std::string(benchcost::kColumns).substr(0, std::string(benchcost::kColumns).rfind('\t')) + ")");
    int over = 0, unbudgeted = 0;
    std::vector<std::string> findings;
    auto presetName = [](int p) { return std::string(p == 0 ? "Standard" : p == 1 ? "Focus" : "(no preset)"); };
    std::set<size_t> used;
    for (const auto& [key, m] : most)
    {
        const auto& [state, preset, part] = key;
        benchcost::Limit shown = benchcost::Budget(state, preset, part, m, true, "");
        std::string verdict;
        if (!budgetsPath.empty())
        {
            const benchcost::Limit* hit = nullptr;
            for (size_t i = 0; i < limits.size(); ++i)
                if (benchcost::Matches(limits[i], state, preset, part))
                    hit = &limits[i], used.insert(i);
            const std::string who3 = state + " " + presetName(preset) + " part " + part;
            if (!hit)
                ++unbudgeted, verdict = "  NO BUDGET", findings.push_back("NO BUDGET " + who3 + ": no row in the budgets (a new state or part: a retake with its reason)");
            else
            {
                const std::string o = benchcost::Over(m, *hit);
                verdict = "  vs budget: " + benchcost::Diff(m, *hit);
                if (!o.empty())
                    ++over, verdict += "  OVER", findings.push_back("OVER " + who3 + ": " + o + (hit->note.empty() ? "" : " (" + hit->note + ")"));
            }
        }
        line(benchcost::Row(shown).substr(0, benchcost::Row(shown).rfind('\t')) + verdict);
    }
    for (size_t i = 0; i < limits.size() && !retake; ++i)
        if (!used.count(i)) // (a row no measured state asked for: shown; a retake drops it)
            line("STALE budget row " + limits[i].state + " " + std::to_string(limits[i].preset) + " " + limits[i].part + ": nothing measured asks for it");
    for (const std::string& f : findings)
        line(f);
    if (failed)
        line("FAILED records: " + std::to_string(failed));
    if (partial && !budgetsPath.empty())
        line("PARTIAL records: " + std::to_string(partial) + " (members at their defaults): the budgets cannot judge them (exit 6 at best)");
    // --retake: the rows written anew (a ratchet row with no headroom), the header keeping every earlier retake's line
    if (retake)
    {
        if (failed || partial)
            return fprintf(stderr, "flbench cost: no retake over %d failed and %d partial record(s)\n", failed, partial), 5;
        auto splitSet = [](const std::string& s) {
            std::set<std::string> out;
            for (size_t a = 0; a < s.size();)
            {
                size_t c = s.find(',', a);
                if (c == std::string::npos)
                    c = s.size();
                if (c > a)
                    out.insert(s.substr(a, c - a));
                a = c + 1;
            }
            return out;
        };
        const std::set<std::string> onlySet = splitSet(only), raiseSet = splitSet(raise), lowerSet = splitSet(lower);
        for (const std::string& p : lowerSet)
            if (raiseSet.count(p))
                return fprintf(stderr, "flbench cost: %s both raised and lowered\n", p.c_str()), 1;
        std::vector<benchcost::Limit> rows;
        std::set<const benchcost::Limit*> keptWhole; // (an old row kept whole goes in once, a preset -1 one for both presets)
        for (const benchcost::Limit& l : limits) // (--only: the other states' rows as they were)
            if (!onlySet.empty() && !onlySet.count(l.state))
                rows.push_back(l);
        for (const auto& [key, m] : most)
        {
            const auto& [state, preset, part] = key;
            if (!onlySet.empty() && !onlySet.count(state))
                continue;
            std::string note;
            const benchcost::Limit* old = nullptr;
            for (const benchcost::Limit& l : limits)
                if (benchcost::Matches(l, state, preset, part))
                    note = l.note, old = &l;
            benchcost::Limit row = benchcost::Budget(state, preset, part, m, note.rfind("over: known", 0) == 0, note);
            // (a HUD 2 part's draws are the layers it drew into: not its own calls, the pass's are the whole frame's row;
            // the under pass and the arch's are passes of their own and keep theirs)
            if (part != "*" && part != "under" && part.rfind("arch", 0) != 0)
                row.draws = -1;
            // --raise: a part it does not name never moves (its old row whole) and has no row from nothing; one --lower names
            // never rises (each measure the lower of old and new; one the old row does not budget, "-", stays so)
            if (!raiseSet.empty() && !raiseSet.count(part))
            {
                if (!old)
                    return fprintf(stderr, "flbench cost: %s %d %s has no earlier row and --raise does not name it (no raise from nothing)\n",
                                   state.c_str(), preset, part.c_str()), 1;
                if (!lowerSet.count(part))
                {
                    if (keptWhole.insert(old).second)
                        rows.push_back(*old);
                    continue;
                }
                std::string held;
                auto keep = [&held](auto& v, auto o, const char* what) {
                    if (o < 0 || v < 0 || o < v)
                    {
                        if (o >= 0 && v > o)
                            held += std::string(held.empty() ? "" : ", ") + what;
                        v = o;
                    }
                };
                const benchcost::Limit took = row;
                keep(row.draws, old->draws, "draws");
                keep(row.vertices, old->vertices, "vertices");
                keep(row.area, old->area, "area");
                keep(row.glyphs, old->glyphs, "glyphs");
                keep(row.allocs, old->allocs, "allocations");
                if (!held.empty())
                    line("HELD " + state + " " + std::to_string(preset) + " " + part + ": " + held + " at the old row (measured row " +
                         benchcost::Row(took).substr(0, benchcost::Row(took).rfind('\t')) + ")");
            }
            rows.push_back(row);
        }
        // --raise: a row of a retaken state for a part it does not name and nothing measured stays as it was (a part that
        // shows in one take and not the next, a wake's hints: dropped, its next showing would have no row)
        if (!raiseSet.empty())
            for (const benchcost::Limit& l : limits)
            {
                if (!onlySet.count(l.state) || raiseSet.count(l.part))
                    continue;
                bool measured = false;
                for (const auto& [key, m] : most)
                    measured = measured || benchcost::Matches(l, std::get<0>(key), std::get<1>(key), std::get<2>(key));
                if (!measured)
                {
                    rows.push_back(l);
                    line("KEPT " + l.state + " " + std::to_string(l.preset) + " " + l.part + ": nothing measured asks for it; the old row stays");
                }
            }
        std::sort(rows.begin(), rows.end(), [](const benchcost::Limit& a, const benchcost::Limit& c) {
            return std::tie(a.state, a.preset, a.part) < std::tie(c.state, c.preset, c.part);
        });
        std::string rel;
        for (const std::string& r : recordRel)
            rel += (rel.empty() ? "" : ", ") + r;
        const time_t now = time(nullptr);
        tm t = {};
        localtime_s(&t, &now);
        char date[32];
        strftime(date, sizeof date, "%Y-%m-%d %H:%M", &t);
        std::string file =
            "# HUD 2's drawing budgets per recorded state, preset (0 Standard, 1 Focus, -1 none) and part (* the whole frame): `flbench cost "
            "--budgets` FAILS a state over its row or without one (the maintainer, 2 Dec 2026, docs\\OWNER_WORDS.md: \"Yes, budgets fail\"; "
            "tools\\bench\\README.md). Written only by `flbench cost --retake --who --why`; a number - is not budgeted.\n"
            "# records: " + rel + "\n"
            "# headroom: vertices, blended area and glyph lookups +10 %, allocations +2, draws exact (the counts are exact: no PC load "
            "moves them); a ratchet row (its note \"over: known ...\") +0 (tools\\bench\\drawcost.h Budget)\n";
        for (const std::string& h : head)
            if (h.rfind("# retake ", 0) == 0)
                file += h + "\n";
        file += "# retake " + std::string(date) + " by " + who + " on " + FirstLine(ExeDir() + "build_info.txt") + ": " + reason +
                (onlySet.empty() ? "" : " (only " + only + ")") +
                (raiseSet.empty() ? "" : " (raised only " + raise + (lowerSet.empty() ? "" : "; lowered only " + lower) +
                                             "; every other part its old row)") + "\n";
        file += std::string(benchcost::kColumns) + "\n";
        for (const benchcost::Limit& l : rows)
            file += benchcost::Row(l) + "\n";
        if (!fldl::WriteFile(budgetsPath, file))
            return fprintf(stderr, "flbench: cannot write %s\n", budgetsPath.c_str()), 1;
        line("cost: the budgets written anew: " + budgetsPath + " (" + std::to_string(rows.size()) + " rows)");
    }
    else if (!budgetsPath.empty())
        line("cost: " + std::to_string(most.size()) + " state x preset x part measured; " + std::to_string(over) + " over their budget, " +
             std::to_string(unbudgeted) + " without one" + (over || unbudgeted ? ": FAIL (budgets fail: the maintainer, 2 Dec 2026)" : ""));
    if (!out.empty() && !fldl::WriteFile(out, "# " + fldl::Marker() + "\n" + report))
        return fprintf(stderr, "flbench: cannot write %s\n", out.c_str()), 1;
    if (failed)
        return 5;
    if (!retake && !budgetsPath.empty() && (over || unbudgeted))
        return 4;
    return partial && !budgetsPath.empty() ? 6 : 0;
}

// ---------------------------------------------------------------- seq: sequences (audit 321_ unit B4; timeline.h)
// A timeline file (*.timeline.json: a pure timeline stepped on the bench), a clip folder (every state in it with two
// frames or more: the records replayed in order, each judged by level 1 where its game list stands beside it) or the
// records of one clip, then the sequence's rules T1 / T3 / T4 / T5 (sequence.h) and the timeline's expectations.
//   flbench seq [--install <game folder>] [--rules T1,T3,T4,T5] [--json] [--frames] [--out <file>] [--look A..E [--arch-pictures on|off]]
//               <timeline.json | folder | records...>
// --look: an arch timeline's arch built with that equipment look (its pattern pictures unless off).
// --json: one JSON object per sequence (verdict, exit, findings, checks, notes; --frames adds per frame its time, items,
// events and level 1's word; --items <text> also each frame's drawn items whose key holds <text>); else the report's lines. --rules: only those (a clip; a timeline names its own). Exit: 0
// green; 1 an error (arguments, a timeline that does not read); 2 the install refused; 4 red (a rule found something, an
// expectation failed, a clip's frame differs from the game's); 5 a run failed; 6 nothing worse than cannot judge.
static int SeqMain(int argc, char** argv)
{
    std::wstring install;
    std::string out, itemsOf;
    bool json = false, perFrame = false, pictures = true;
    kitlist::LookAsk lookAsk;
    std::set<std::string> rules;
    std::vector<std::string> args;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--install" && i + 1 < argc)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end());
        }
        else if (a == "--out" && i + 1 < argc)
            out = argv[++i];
        else if (a == "--json")
            json = true;
        else if (a == "--frames")
            perFrame = true;
        else if (a == "--items" && i + 1 < argc)
            itemsOf = argv[++i], perFrame = json = true;
        else if (a == "--look" && i + 1 < argc) // (an arch timeline's equipment look, resolved from the install)
            lookAsk.look = argv[++i];
        else if (a == "--arch-pictures" && i + 1 < argc)
        {
            const std::string p = argv[++i];
            if (p != "on" && p != "off")
                return fprintf(stderr, "flbench seq: --arch-pictures on or off, not '%s'\n", p.c_str()), 1;
            pictures = p == "on";
        }
        else if (a == "--rules" && i + 1 < argc)
        {
            std::string s = argv[++i];
            for (size_t at = 0; at <= s.size();)
            {
                size_t c = s.find(',', at);
                if (c == std::string::npos)
                    c = s.size();
                const std::string r = s.substr(at, c - at);
                if (r != "T1" && r != "T3" && r != "T4" && r != "T5")
                    return fprintf(stderr, "flbench seq: --rules T1,T3,T4,T5 (B4's)\n"), 1;
                rules.insert(r);
                at = c + 1;
            }
        }
        else if (a.rfind("--", 0) == 0)
            return Usage();
        else
            args.push_back(a);
    }
    if (args.empty())
        return Usage();
    std::string root = ExeDir(); // build\bench\ -> the FLvibed folder
    root = root.substr(0, root.size() - 1);
    root = root.substr(0, root.find_last_of("\\/"));
    root = root.substr(0, root.find_last_of("\\/") + 1);
    LogSetSink(LogSink, ExeDir().c_str());
    bool opened = false;
    auto open = [&]() -> int {
        if (opened)
            return 0;
        if (install.empty())
            install = std::wstring(root.begin(), root.end()) + L"Install\\Freelancer HD Edition";
        std::string why;
        if (const int r = kitlist::Open(kitlist::Source::Install, install, why))
            return fprintf(stderr, "flbench seq: refused: %s\n", why.c_str()), r;
        opened = true;
        return 0;
    };
    // what to run: (name, a timeline's file or a clip's records)
    struct Job
    {
        std::string name, timeline;
        std::vector<std::string> records;
    };
    std::vector<Job> jobs;
    std::vector<std::string> loose;
    for (const std::string& a : args)
    {
        const DWORD attr = GetFileAttributesA(a.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
        {
            const auto clips = benchtime::ClipsIn(a);
            if (clips.empty())
                return fprintf(stderr, "flbench seq: no clip in %s (a state with two frames or more)\n", a.c_str()), 1;
            for (const auto& c : clips)
                jobs.push_back({c.first, "", c.second});
        }
        else if (a.size() > 14 && a.compare(a.size() - 14, 14, ".timeline.json") == 0)
            jobs.push_back({a.substr(a.find_last_of("\\/") + 1), a, {}});
        else if (a.size() > 13 && a.compare(a.size() - 13, 13, ".flstate.json") == 0)
            loose.push_back(a);
        else
            return fprintf(stderr, "flbench seq: %s is not a timeline, a clip folder or a record\n", a.c_str()), 1;
    }
    if (!loose.empty())
        jobs.push_back({"clip", "", loose});
    int worst = 0;
    std::string all;
    auto rank = [](int e) { return e == 5 ? 4 : e == 4 ? 3 : e == 6 ? 2 : 0; };
    for (const Job& j : jobs)
    {
        auto res = std::make_unique<benchtime::Result>();
        if (!j.timeline.empty())
        {
            std::string text, why;
            benchtime::Timeline tl;
            if (!ReadText(j.timeline, text))
                return fprintf(stderr, "flbench seq: cannot read %s\n", j.timeline.c_str()), 1;
            if (!benchtime::ReadTimeline(text, j.timeline, tl, why))
                return fprintf(stderr, "flbench seq: %s: %s\n", j.timeline.c_str(), why.c_str()), 1;
            if (!rules.empty())
                tl.rules = rules;
            if (tl.subject == "hud2")
                if (const int r = open())
                    return r;
            if (lookAsk.Any())
            {
                if (tl.subject != "arch")
                    return fprintf(stderr, "flbench seq: --look is an arch timeline's, not %s's (subject %s)\n", j.name.c_str(), tl.subject.c_str()), 1;
                if (const int r = open())
                    return r;
                std::string said;
                if (!(tl.look = kitlist::LookAsked(lookAsk, said, why)))
                    return fprintf(stderr, "flbench seq: the look asked does not resolve: %s\n", why.c_str()), 2;
                tl.lookName = lookAsk.look, tl.pictures = pictures;
            }
            benchtime::RunTimeline(tl, root, false, *res);
        }
        else
        {
            if (const int r = open())
                return r;
            benchseq::Rules r;
            benchtime::RunClip(j.records, r, rules, *res);
        }
        const std::string text = json ? benchtime::ReportJson(*res, j.name, perFrame, itemsOf) + "\n" : benchtime::Report(*res, j.name);
        printf("%s", text.c_str());
        all += text;
        const int e = benchtime::ExitOf(*res);
        if (rank(e) > rank(worst))
            worst = e;
    }
    if (!out.empty() && !fldl::WriteFile(out, all))
        return fprintf(stderr, "flbench seq: cannot write %s\n", out.c_str()), 1;
    return worst;
}

int ServeMain(int argc, char** argv); // serve.cpp: the bench's window's server
// any state (audit 321_ B5): `fields` and `sweep` (sweep.cpp, compiled here for the reason timeline.cpp is)
#include "sweep.cpp"
// Review's runs, things to look at and decisions (audit 344_ unit 6; review.h): compiled here for the same reason (serve.cpp calls it)
#include "review.cpp"
// HUD 2's flight HUD in one frame (`flbench core`, HUD2CORE), the bench's one drawing of it: a model from text, the game's own
// renderer (modules\hud\src\h2), its plan rasterised - in HUD 2's
// reloadable library since hotcore (9 Dec 2026: tools\bench\core\h2_lib.cpp compiles h2core.cpp), reached through its table
namespace benchh2
{
int Main(int argc, char** argv); // (core\core_proxy.cpp: the library's h2Main)
}
// Route 1's world (`flbench world`, plan 3 R1-2): the install's own game hidden, held and stepped by this program (after
// classic_all.cpp, whose FlvibedRoot it uses)
#include "world.cpp"
// the worlds held between calls, for agents and the command line (`flbench world --host | --call`, plan 3 R1-4)
#include "worldface.cpp"
int ServeDoMain(int argc, char** argv); // serve.cpp: `flbench do`, the command line's twin of every window action (B6)
int TuneNamesMain();                    // serve.cpp: `flbench tune-names`, the HUD code's live constants (B6)
namespace classic
{
int Main(int argc, char** argv); // classic\classic.cpp: the classic HUD's native drawer (audit 326_ C1)
}
// texts.cpp: the install's longest texts per kind in the kit's font (the layout sweep's longest cases)
int TextsMain(int argc, char** argv, const std::string& exeDir, const std::string& marker);
namespace benchwatch
{
int Main(int argc, char** argv); // watch.cpp: the transition watcher's judge (watch.ps1 drives the game)
}
namespace benchbinds
{
int Main(int argc, char** argv, const std::string& root); // binds.cpp: the pad's layouts held equal
}
namespace benchfiles
{
int Main(int argc, char** argv); // files.cpp: the player's files survive a failed or cut write
}

int main(int argc, char** argv)
{
    if (argc >= 2 && std::string(argv[1]) == "serve")
        return ServeMain(argc, argv);
    if (argc >= 2 && (std::string(argv[1]) == "models" || std::string(argv[1]) == "icons")) // (flight\models_sheet.cpp: an install's models drawn small; flight\icons_report.cpp: the game's button pictures; in the library too)
        return benchh2::Main(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "core") // (h2core.cpp: the flight HUD from a model in text, its one drawing path)
    {
        std::vector<char*> rest; // (--tune <id>=<value>: a live constant of the library, set here - core_api.h's table - for this run)
        for (int i = 0; i < argc; ++i)
        {
            if (strcmp(argv[i], "--tune") != 0)
            {
                rest.push_back(argv[i]);
                continue;
            }
            const std::string kv = i + 1 < argc ? argv[++i] : "";
            const size_t eq = kv.find('=');
            char* end = nullptr;
            const double v = eq == std::string::npos ? 0 : strtod(kv.c_str() + eq + 1, &end);
            if (eq == std::string::npos || !end || *end || end == kv.c_str() + eq + 1)
                return fprintf(stderr, "flbench core: --tune <id>=<number> (flbench tune-names lists the ids), not '%s'\n", kv.c_str()), 1;
            std::string root = ExeDir(), why; // build\bench\ -> the FLvibed folder
            root = root.substr(0, root.size() - 1);
            root = root.substr(0, root.find_last_of("\\/"));
            if (!benchcore::SetTune(root.substr(0, root.find_last_of("\\/") + 1), kv.substr(0, eq), static_cast<float>(v), why))
                return fprintf(stderr, "flbench core: --tune %s\n", why.c_str()), 1;
        }
        return benchh2::Main(static_cast<int>(rest.size()), rest.data());
    }
    if (argc >= 2 && std::string(argv[1]) == "motifs") // (situation.cpp: the arch's motif rules over an install's pictures)
        return benchsit::MotifsMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "sheet") // (sheet.cpp: looks x arch states x sizes, and the clips)
    {
        std::string root = ExeDir(); // build\bench\ -> the FLvibed folder
        root = root.substr(0, root.size() - 1);
        root = root.substr(0, root.find_last_of("\\/"));
        return benchsit::SheetMain(argc, argv, root.substr(0, root.find_last_of("\\/") + 1));
    }
    // the made set (madeset.cpp: the recordings' cases made by the bench, written by the game's recorder) and its agreement
    // with the game's records (agree.cpp: every input the bench does not make, named)
    if (argc >= 2 && (std::string(argv[1]) == "made" || std::string(argv[1]) == "agree"))
    {
        std::string root = ExeDir();
        root = root.substr(0, root.size() - 1);
        root = root.substr(0, root.find_last_of("\\/"));
        root = root.substr(0, root.find_last_of("\\/") + 1);
        return std::string(argv[1]) == "made" ? madeset::Main(argc, argv, root) : benchagree::Main(argc, argv, root);
    }
    if (argc >= 2 && (std::string(argv[1]) == "type" || std::string(argv[1]) == "binds")) // (typeroles.cpp: the type roles' GDI fit and sheet; binds.cpp)
    {
        std::string root = ExeDir();
        root = root.substr(0, root.size() - 1);
        root = root.substr(0, root.find_last_of("\\/"));
        root = root.substr(0, root.find_last_of("\\/") + 1);
        return std::string(argv[1]) == "type" ? benchtype::Main(argc, argv, root) : benchbinds::Main(argc, argv, root);
    }
    if (argc >= 2 && std::string(argv[1]) == "files")
        return benchfiles::Main(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "do")
        return ServeDoMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "live") // (live.h: HUD 2's model from a save of a held hidden copy, or a case, as text)
    {
        std::string root = ExeDir();
        root = root.substr(0, root.size() - 1);
        root = root.substr(0, root.find_last_of("\\/"));
        return benchlive::Main(argc, argv, root.substr(0, root.find_last_of("\\/") + 1));
    }
    if (argc >= 2 && std::string(argv[1]) == "rules") // (rules.h: the game-rule rows on a held hidden copy, the table and a run's results)
    {
        std::string root = ExeDir();
        root = root.substr(0, root.size() - 1);
        root = root.substr(0, root.find_last_of("\\/"));
        return benchrules::Main(argc, argv, root.substr(0, root.find_last_of("\\/") + 1));
    }
    // Review's list (audit 344_ 2.4: `flbench review --json`, the window's list for agents) and the kept looks checked again
    // (`flbench looks`): the same answers as the window's /api/review and /api/looks (`flbench do review`, `flbench do looks`)
    if (argc >= 2 && (std::string(argv[1]) == "review" || std::string(argv[1]) == "looks"))
    {
        std::vector<char*> a = {argv[0], const_cast<char*>("do"), argv[1]};
        for (int i = 2; i < argc; ++i)
            if (std::string(argv[i]) != "--json")
                a.push_back(argv[i]);
        return ServeDoMain(static_cast<int>(a.size()), a.data());
    }
    // a press into a recorded page scene (plugins\hud2_press.h): `flbench press <scene> <input>... [--expect <scene>] [--out <f>]`
    // is `flbench do press scene=<scene> keys=<inputs> [expect=<scene>]` (the window's Press bar asks the same: /api/press)
    if (argc >= 3 && std::string(argv[1]) == "press")
    {
        std::vector<std::string> own = {"do", "press", std::string("scene=") + argv[2]};
        std::string keys;
        for (int i = 3; i < argc; ++i)
        {
            const std::string x = argv[i];
            if (x == "--expect" && i + 1 < argc)
                own.push_back(std::string("expect=") + argv[++i]);
            else if (x.rfind("--", 0) == 0)
                own.push_back(x), i + 1 < argc ? own.push_back(argv[++i]) : void();
            else
                keys += (keys.empty() ? "" : " ") + x;
        }
        own.push_back("keys=" + keys);
        std::vector<char*> a = {argv[0]};
        for (std::string& s : own)
            a.push_back(&s[0]);
        return ServeDoMain(static_cast<int>(a.size()), a.data());
    }
    // the games this PC holds (audit 344_ unit 5, 346_ "FINISH 2"): each identified (product, version, the exe's SHA-1 and the
    // build tools\bench\installs.tsv names), what the bench draws of it and its proof; the builds the bench knows and the
    // proof store's sets. JSON, the same bytes as the window's picker asks (/api/installs: `flbench do installs`); --add <folder>
    // adds a game folder first (`flbench do gameadd`: refused unless it is a game)
    if (argc >= 2 && std::string(argv[1]) == "installs")
    {
        std::string add;
        std::vector<char*> a = {argv[0], const_cast<char*>("do"), const_cast<char*>("installs")};
        for (int i = 2; i < argc; ++i)
            if (std::string(argv[i]) == "--add" && i + 1 < argc)
                add = "folder=" + std::string(argv[++i]);
            else if (std::string(argv[i]) == "--root" && i + 1 < argc)
                a.push_back(argv[i]), a.push_back(argv[++i]);
            else if (std::string(argv[i]) == "--packages" && i + 1 < argc) // (mod packages besides mod_places.tsv's: FLMM's mods folder)
                classic::AddPackagePlace(argv[++i]);
            else if (std::string(argv[i]) != "--json")
                return fprintf(stderr, "usage: flbench installs [--add <game folder>] [--root <FLvibed folder>] [--packages <mod package or folder of them>] [--json]\n"), 1;
        if (!add.empty())
            a[2] = const_cast<char*>("gameadd"), a.push_back(&add[0]);
        return ServeDoMain(static_cast<int>(a.size()), a.data());
    }
    if (argc == 2 && std::string(argv[1]) == "tune-names")
        return TuneNamesMain();
    if (argc >= 2 && std::string(argv[1]) == "hot") // (core\hot.cpp: HUD 2's library built again from what was saved, in seconds)
        return benchhot::Main(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "texts")
        return TextsMain(argc, argv, ExeDir(), fldl::Marker());
    if (argc >= 2 && std::string(argv[1]) == "replay")
        return ReplayMain(argc, argv);
    // the verbs that write frames keep research\experience\bench under its cap first (classic\framestore.cpp; at most once
    // in ten minutes, one process at a time)
    if (argc >= 2 && std::string(argv[1]) == "store")
        return classic::StoreMain(argc, argv);
    if (argc >= 2 && (std::string(argv[1]) == "watch" || std::string(argv[1]) == "classic" || std::string(argv[1]) == "prove"))
        classic::StoreUpkeep(false, false);
    if (argc >= 2 && std::string(argv[1]) == "watch")
        return benchwatch::Main(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "classic")
        return classic::Main(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "install") // the install picker's back end (audit 326_ E4; classic\install.cpp)
        return classic::InstallMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "prove") // the proof's plan; its game half refuses while games are off
        return classic::ProveMain(argc, argv);
    if (argc >= 3 && std::string(argv[1]) == "world" && (std::string(argv[2]) == "--host" || std::string(argv[2]) == "--call"))
        return benchface::Main(argc, argv); // (worldface.cpp: the held worlds' host and its one-call client)
    if (argc >= 2 && std::string(argv[1]) == "world") // route 1's world (world.cpp; its start: tools\bench\engine\world.ps1)
        return benchworld::Main(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "scene") // the game's own frames at a save, HUD 2 of this checkout drawn in them by the game (world.cpp)
        return benchworld::SceneMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "seq")
        return SeqMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "pages")
        return benchpages::Main(argc, argv);
    if (argc >= 2 && (std::string(argv[1]) == "centre" || std::string(argv[1]) == "contrast"))
        return CentreMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "ink")
        return InkMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "cost")
        return CostMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "fields")
        return benchsweep::FieldsMain(argc, argv);
    if (argc >= 2 && std::string(argv[1]) == "sweep")
        return benchsweep::SweepMain(argc, argv);
    if (argc == 2 && std::string(argv[1]) == "layout-names")
        return printf("%s", benchreplay::LayoutNames().c_str()), 0;
    if (argc == 4 && std::string(argv[1]) == "diff")
    {
        // two lists of one size as sets of vertices: what is only in one of them, per pass and layer, and where
        std::string ta, tb, err;
        benchreplay::ListRead a, b;
        if (!ReadText(argv[2], ta) || !ReadText(argv[3], tb))
            return fprintf(stderr, "flbench: cannot read the lists\n"), 1;
        if (!benchreplay::ReadList(ta, a, err) || !benchreplay::ReadList(tb, b, err))
            return fprintf(stderr, "flbench: %s\n", err.c_str()), 1;
        std::vector<std::string> lines;
        size_t changed = 0;
        benchreplay::DiffLists(a, b, lines, changed);
        for (const std::string& s : lines)
            printf("%s\n", s.c_str());
        printf("flbench diff: %s\n", changed ? "the pictures differ" : "the same picture");
        return changed ? 4 : 0;
    }
    if (argc < 2 || std::string(argv[1]) != "card")
        return Usage();
    std::wstring install;
    bool synthetic = false;
    std::vector<std::pair<int, int>> sizes;
    std::string out, prints;
    int px = 0;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "--synthetic")
            synthetic = true;
        else if (a == "--install" && more)
        {
            const std::string s = argv[++i];
            install.assign(s.begin(), s.end()); // (an ASCII path; the harness's installs are)
        }
        else if (a == "--size" && more)
        {
            int w = 0, h = 0;
            if (sscanf_s(argv[++i], "%dx%d", &w, &h) != 2 || w < 64 || h < 64 || w > 16384 || h > 16384)
                return Usage();
            sizes.push_back({w, h});
        }
        else if (a == "--out" && more)
            out = argv[++i];
        else if (a == "--prints" && more)
            prints = argv[++i];
        else if (a == "--px" && more)
            px = atoi(argv[++i]);
        else if (a == "--look" && more)
            kitlist::In().glyphLook = atoi(argv[++i]);
        else if (a == "--family" && more)
        {
            const std::string f = argv[++i];
            kitlist::In().family = f == "playstation" ? glyphs::Family::PlayStation
                                   : f == "nintendo"  ? glyphs::Family::Nintendo
                                   : f == "steam"     ? glyphs::Family::Steam
                                                      : glyphs::Family::Xbox;
        }
        else
            return Usage();
    }
    if (synthetic == !install.empty())
        return Usage();
    if (sizes.empty())
        sizes = {{1280, 800}, {3840, 2160}};
    if (out.empty())
        out = ExeDir() + (synthetic ? "synthetic\\card" : "cache\\card");
    CreateDirectoryA(out.substr(0, out.find_last_of("\\/")).c_str(), nullptr);
    CreateDirectoryA(out.c_str(), nullptr);
    if (fopen_s(&g_log, (out + "\\bench.log").c_str(), "wb") != 0)
        g_log = nullptr;
    LogSetSink(LogSink, ExeDir().c_str());

    std::string why;
    const int opened = kitlist::Open(synthetic ? kitlist::Source::Synthetic : kitlist::Source::Install, install, why);
    if (opened)
    {
        fprintf(stderr, "flbench: refused: %s\n", why.c_str());
        return opened;
    }
    fldl::Meta meta;
    meta.state = "card";
    meta.buildGame = "none";
    meta.buildBench = FirstLine(ExeDir() + "build_info.txt");
    meta.priv = !synthetic;
    for (const auto& s : sizes)
    {
        Card card;
        std::string error, list;
        const int textPx = px > 0 ? px : static_cast<int>(0.026f * s.second + 0.5f);
        if (!DrawCard(s.first, s.second, textPx, card, error) ||
            !fldl::ListJson(meta, &card.passes[0], card.passes[1], card.items, list, error))
        {
            fprintf(stderr, "flbench: %dx%d: %s\n", s.first, s.second, error.c_str());
            return 1;
        }
        const std::string base = out + "\\card@" + std::to_string(s.first) + "x" + std::to_string(s.second);
        if (!fldl::WriteFile(base + ".fldl.json", list) || !fldl::WriteFile(base + ".probes.json", fldl::ProbesJson(card.probes)))
        {
            fprintf(stderr, "flbench: cannot write %s.*\n", base.c_str());
            return 1;
        }
        printf("flbench: %s.fldl.json (%zu probes)\n", base.c_str(), card.probes.size());
    }
    std::string error;
    // (the fingerprints are font-derived: an install's carry the private marker on a first line --prints ignores)
    const std::string printsText = (meta.priv ? "# " + fldl::Marker() + "\n" : std::string()) + fldl::Prints();
    if (!fldl::WriteAtlas(out + "\\card_atlas", meta.priv, error) || !fldl::WriteFile(out + "\\card_fontprint.txt", printsText))
    {
        fprintf(stderr, "flbench: %s\n", error.empty() ? "cannot write the fingerprints" : error.c_str());
        return 1;
    }
    printf("flbench: %s\\card_atlas.png / .json, card_fontprint.txt\n", out.c_str());
    if (!prints.empty())
    {
        std::string dump, diff, missing;
        int differing = 0;
        if (!ReadText(prints, dump))
        {
            fprintf(stderr, "flbench: cannot read %s\n", prints.c_str());
            return 1;
        }
        const int compared = fldl::ComparePrints(dump, diff, missing, differing);
        printf("flbench: fingerprints: %d set(s) compared with the game's, %d differ\n", compared, differing);
        if (!missing.empty())
            printf("  not in the game's dump (not compared):\n%s", missing.c_str());
        if (differing)
            printf("  first differences:\n%s", diff.c_str());
        if (differing || !compared)
            return 3;
    }
    return 0;
}
