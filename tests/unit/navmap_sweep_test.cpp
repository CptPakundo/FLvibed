// The layout sweep of the full-screen nav map (offline unit A U3b; the audit's 157A plan): modules\hud\src\navmap_scene.h laid out
// with no game over 15 screen sizes x HUD Small / Normal / Large x pad / mouse x the LAYERS card open or closed x the influence legend
// x PAUSED x the system or Sirius view x three selection kinds (none, an object with its faction line, a name alone), the words the
// longest the test install has (build\bench\texts.tsv, `flbench texts --install`; none = NOT RUN), the game's fonts (the test install;
// none = NOT RUN). Each scene's drawn items go through hud2_sweep.h; every finding's key (rule, owners, size, preset, form) must be in
// tests\unit\layout_sweep_baseline.txt and every baseline line must still be found: the baseline holds today's known findings and only
// shrinks (FLVIBED_SWEEP_WRITE=1 rewrites it: a reviewer reads its diff).
#include "../../core/game/deckmode.h"
#include "../../core/game/hudsize.h"
#include "../../modules/hud/src/hud2_frame.h"
#include "../../modules/hud/src/hud2_sweep.h"
#include "../../modules/hud/src/chiplook.h"
#include "../../modules/hud/src/navmap_scene.h"
#include "../../modules/hud/src/pages/mp/chatline_page.h"
#include "../../core/game/screens/mpchat_model.h"
#include "../../tools/bench/kitlist.h"

#include "test.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace
{
std::wstring Widen(const std::string& s)
{
    std::wstring w;
    for (size_t i = 0; i < s.size();)
    {
        unsigned c = static_cast<unsigned char>(s[i]);
        const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        c &= n == 1 ? 0x7F : n == 2 ? 0x1F : n == 3 ? 0x0F : 0x07;
        for (int k = 1; k < n && i + k < s.size(); ++k)
            c = (c << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        w += static_cast<wchar_t>(c);
        i += n;
    }
    return w;
}
// The longest text of each kind (rank 1) in texts.tsv (kind, rank, width_em, ids, text); empty when the file is missing.
std::map<std::string, std::wstring> Longest(const std::string& path)
{
    std::map<std::string, std::wstring> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream s(line);
        std::string kind, rank, em, ids, text;
        std::getline(s, kind, '\t'), std::getline(s, rank, '\t'), std::getline(s, em, '\t'), std::getline(s, ids, '\t'), std::getline(s, text);
        if (rank == "1")
            out[kind] = Widen(text);
    }
    return out;
}

// Whether the sweep may run: it needs the longest-text fixtures, or the explicit built-in opt-in (FLVIBED_SWEEP_BUILTIN=1, for a
// host-free build with no install bench). Missing both is NOT RUN, which counts as a failure (fail closed); `hint` says how to fix it.
bool SweepFixturesOk(bool haveTexts, bool builtin, std::string& hint)
{
    if (haveTexts || builtin)
        return true;
    hint = "no build\\bench\\texts.tsv: run `flbench texts --install <test install>` (or FLVIBED_SWEEP_BUILTIN=1 for the built-in words)";
    return false;
}

struct Size
{
    int w, h;
};
const Size kSizes[15] = {{800, 600},   {1024, 768},  {1280, 720},  {1280, 800},  {1280, 1024}, {1366, 768},  {1600, 900},  {1920, 1080},
                         {1920, 1200}, {2048, 1536}, {2560, 1080}, {2560, 1440}, {3440, 1440}, {3840, 1600}, {3840, 2160}};
const char* PresetName(int p) { return p == hudsize::Small ? "S" : p == hudsize::Large ? "L" : "N"; }

// The map's chip table (navskin.cpp kDefs, its ids) as the game shows it in a system with every layer offered.
const wchar_t* const kLayerWords[11] = {L"PHYSICAL", L"POLITICAL", L"PATROLS", L"MINING", L"BASES", L"LEGEND", L"MISSION", L"LABELS", L"ALL", L"FRIENDLY", L"HOSTILE"};
const wchar_t* const kSelectWords[4] = {L"SET WAYPOINT", L"BEST PATH", L"ZOOM IN", L"ZOOM OUT"};
constexpr int kOpenLayers = 24; // navskin.cpp kOpenLayers (kDefCount + 1)

struct Flags
{
    bool pad, layers, legend, paused, sirius;
    int sel; // 0 none, 1 an object with its faction line, 2 a name alone
};
} // namespace

void Test_navmap_sweep()
{
    const std::string root = g_test.fixtures + "\\..\\..\\..";
    const std::map<std::string, std::wstring> texts = Longest(root + "\\build\\bench\\texts.tsv");
    const char* bi = getenv("FLVIBED_SWEEP_BUILTIN");
    const char* full = getenv("FLVIBED_SWEEP_FULL"); // the gate net: the built-in opt-in never applies, texts.tsv is required
    const bool builtin = bi && *bi == '1' && !(full && *full == '1');
    if (g_test.install.empty())
    {
        ++g_test.skipped; // (no install at all: the unit build's own convention, as NeedInstall)
        printf("  navmap sweep: NOT RUN (no test install)\n");
        return;
    }
    std::string hint;
    if (!SweepFixturesOk(!texts.empty(), builtin, hint))
    {
        ++g_test.failures; // NOT RUN is a failure: the gate must not read "ok" for a sweep that checked nothing
        fprintf(stderr, "%s(%d): NOT RUN: %s\n", __FILE__, __LINE__, hint.c_str());
        printf("  navmap sweep: NOT RUN (%s)\n", hint.c_str());
        return;
    }
    if (texts.empty())
        printf("  navmap sweep: BUILT-IN FIXTURES (FLVIBED_SWEEP_BUILTIN=1, not the longest texts: the baseline's stale check is off)\n");
    std::string why;
    if (kitlist::Open(kitlist::Source::Install, Widen(g_test.install), why) != 0)
    {
        printf("  navmap sweep: NOT RUN (the install's fonts: %s)\n", why.c_str());
        return;
    }
    auto text = [&](const char* kind, const wchar_t* fallback) { const auto it = texts.find(kind); return it != texts.end() ? it->second : std::wstring(fallback); };
    const std::wstring system = text("system", L"SYSTEM"), base = text("base", L"BASE"), faction = text("faction", L"FACTION"), prose = text("resources_prose", L"");
    const auto t0 = std::chrono::steady_clock::now();
    std::set<std::string> found;
    int scenes = 0, lineScenes = 0, lineFindings = 0;
    std::vector<hud2kit::Drawn> rec;
    mpchat::LineModel lineModel; // (the open line: a long recipient and the longest prose typed)
    lineModel.line = 1, lineModel.state.open = lineModel.state.shown = lineModel.state.multiplayer = lineModel.state.table = true;
    lineModel.word = base + L"12345", lineModel.text = prose + L" " + prose, lineModel.maxChars = lineModel.chars = 127;
    lineModel.caret = static_cast<int>(lineModel.text.size());
    for (const Size& z : kSizes)
        for (int preset : {int(hudsize::Small), int(hudsize::Normal), int(hudsize::Large)})
        {
            const float W = static_cast<float>(z.w), H = static_cast<float>(z.h);
            hudsize::Apply(preset, H, 100);
            const navlayout::MapOut lay = navlayout::Solve(W, H, deckmode::SideW());
            if (lay.panel < navlayout::kColumnMin)
                continue; // (the game draws no furniture then: navskin DrawOver)
            for (int bits = 0; bits < 32 * 3; ++bits)
            {
                const Flags fl = {(bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0, (bits & 16) != 0, bits / 32};
                navscene::SceneIn in;
                in.W = W, in.H = H, in.side = lay.side * W, in.panel = lay.panel * H, in.top = deckmode::EdgeH() * H;
                in.laneTopH = deckmode::LaneTopH(), in.laneBottomH = deckmode::LaneBottomH();
                in.size = navlayout::kWordH * H * hudsize::g_baseK * (deckmode::g_on ? 1.2f : 1.0f);
                in.pad = fl.pad, in.view = fl.sirius ? 0 : 1, in.zoomed = !fl.sirius, in.inSpace = true;
                in.focus = fl.pad && fl.layers ? 13 : -1, in.layersOpen = !fl.pad && fl.layers, in.openLayersId = kOpenLayers;
                in.system = system, in.titleLeft = deckmode::SideW() * W, in.titleY = 0.07f * H; // (nnpage_kit.h Bounds with no strip read)
                in.objective = prose;
                for (int i = 0; i < 8; ++i)
                    in.route.push_back({std::to_wstring(i + 1) + L"  " + base, L"1234.5 K"});
                in.mission = {{2, L"CONTINUE", true, false}, {3, L"ABORT MISSION", true, false}};
                in.card = fl.sel != 0, in.selRead = fl.sel != 0, in.selEdge = hud2kit::kChrome, in.selName = base;
                in.selHasId = fl.sel == 1, in.selLine = faction + L"  " + wchar_t(0x00B7) + L"  1234.5 K"; // (navnew ReadRight's separator)
                if (!fl.pad && fl.sel)
                    for (int i = 0; i < 4; ++i)
                        in.select.push_back({4 + i, kSelectWords[i], true, false});
                in.views[0] = {0, L"SYSTEM", fl.sirius, !fl.sirius}, in.views[1] = {1, L"SIRIUS", !fl.sirius, fl.sirius};
                for (int i = 0; i < 11; ++i)
                    in.layers.push_back({12 + i, kLayerWords[i], true, i == 1 || i == 8});
                in.mouseX = W * 0.5f, in.mouseY = H * 0.5f, in.dt = 0.05f;
                navscene::SceneState st;
                navscene::SceneOut out;
                // one frame as the pass draws it: the legend (with the last frame's keep-outs), the furniture, PAUSED
                bool lineToo = false;
                auto frame = [&](bool record)
                {
                    CHECK(hud2kit::Begin(kitlist::Device(), z.w, z.h, hud2::KitTextPx(H, hudsize::g_baseK)));
                    if (record)
                        rec.clear(), hud2kit::Record(&rec);
                    // the keyboard's chat line shares the lane with the mouse's line (navskin.cpp DrawFull: chatline.h Share, left of the
                    // strip's CLOSE, nnstrip.cpp CloseLeft)
                    in.share = lineToo && !fl.pad;
                    if (in.share)
                    {
                        in.shareRight = W * (1 - deckmode::SideW()) - hud2kit::TextWidth(L"CLOSE", navlayout::kWordH * H) - 2 * navlayout::kStripPad * H - 0.02f * H;
                        in.shareNeed = chatlinepage::Need(&lineModel, H, false, true), in.shareNeedMin = chatlinepage::Need(&lineModel, H, false, false);
                        in.shareNeedLeast = chatlinepage::Need(&lineModel, H, false, false, true);
                        in.shareLineTop = deckmode::LaneBottomH() * H - chatlinepage::kLaneRowH * H;
                    }
                    if (fl.legend)
                    {
                        navscene::LegendIn li;
                        li.column = navscene::LegendColumn(lay.right, H, in.card), li.edge = W * (1 - navlayout::kGutterW), li.H = H;
                        li.colour[0] = 0xFF00FF00u, li.colour[1] = 0xFFFFFFFFu, li.colour[2] = 0xFFFF0000u;
                        li.keep = out.keepOut.data(), li.nKeep = static_cast<int>(std::min<size_t>(out.keepOut.size(), 24));
                        const std::vector<navlayout::Rect> keep = out.keepOut; // (Furniture rewrites out)
                        li.keep = keep.data();
                        navscene::Legend(li);
                    }
                    navscene::Furniture(in, st, out);
                    if (fl.paused)
                    {
                        navscene::PausedIn p;
                        p.right = W - deckmode::SideW() * W, p.titleY = in.titleY, p.H = H, p.mapMouse = !fl.pad;
                        for (const navscene::PlacedChip& c : out.chips)
                            if (c.id == kOpenLayers && p.mapMouse)
                                p.chip = true, p.chipLeft = c.r.x0, p.gap = navlayout::kChipGap * H;
                        navscene::Paused(p);
                    }
                    if (lineToo) // (the chat line open over the map: in the lane as the shell places it, navskin.cpp DrawFull / chatline.cpp Draw)
                    {
                        // the keyboard's: beside the mouse's line where Furniture planned it (in.share*), left of the strip's CLOSE, drawn too
                        chatlinepage::Place p = chatlinepage::PlaceOf(W, H, fl.pad, true, deckmode::SideW(), deckmode::LaneBottomH());
                        bool words = true, least = false;
                        if (!fl.pad)
                        {
                            CHECK(out.lineSet);
                            if (out.lineStep == promptfit::kShareOverflow && ++lineFindings <= 20)
                                printf("  navmap sweep CHAT LINE @%dx%d %s mouse: the lane overflows\n", z.w, z.h, PresetName(preset));
                            p = chatlinepage::LaneSpan(out.lineX0, in.shareRight, H, deckmode::LaneBottomH()), words = out.lineWords, least = out.lineLeast;
                            hud2kit::RecordTag("strip.close");
                            skinchip::Chip({in.shareRight + 0.02f * H, deckmode::LaneTopH() * H, W * (1 - deckmode::SideW()), deckmode::LaneBottomH() * H}, L"CLOSE", navlayout::kWordH * H, skinchip::Look::Plain);
                        }
                        page::ViewIn li{W, H, p.x0, p.x1, p.y0, p.y1};
                        li.pad = fl.pad, li.laneTaken = true, li.share.words = words, li.share.least = least;
                        page::PageState ls;
                        page::ViewOut lo;
                        chatlinepage::View(li, &lineModel, ls, lo);
                    }
                    if (record)
                        hud2kit::Record(nullptr);
                    hud2kit::End();
                    kitlist::Take();
                };
                // the plates ease to what they hold: frames until they stand still
                for (int k = 0; k < 40; ++k)
                {
                    const navscene::SceneState was = st;
                    frame(false);
                    if (k > 0 && was.panelH[0] == st.panelH[0] && was.panelH[1] == st.panelH[1] && was.panelH[2] == st.panelH[2])
                        break;
                }
                frame(true);
                ++scenes;
                hud2sweep::Frame f;
                f.W = W, f.H = H;
                // FLVIBED_SWEEP_DUMP=<file>: every drawn item as a TSV row, as tests\unit\pages_sweep_test.cpp writes them (page "map")
                if (const char* dump = getenv("FLVIBED_SWEEP_DUMP"); dump && *dump)
                {
                    static std::ofstream d;
                    if (!d.is_open())
                        d.open(std::string(dump) + ".map", std::ios::binary);
                    char b[200];
                    for (const hud2kit::Drawn& x : rec)
                    {
                        snprintf(b, sizeof b, "map\t%d\t%d\t%s\t%s\t%s\t%.1f\t%.1f\t%.1f\t%.1f\t%.2f\t%d\n", z.w, z.h, PresetName(preset), fl.pad ? "pad" : "mouse",
                                 x.tag ? x.tag : "", x.x0, x.y0, x.x1, x.y1, x.alpha, bits);
                        d << b;
                    }
                }
                for (const hud2kit::Drawn& d : rec)
                    f.items.push_back(hud2sweep::FromDrawn(d));
                const hud2sweep::Result r = hud2sweep::Check(f);
                for (const hud2sweep::Finding& x : r.findings)
                {
                    char at[64];
                    snprintf(at, sizeof at, " @%dx%d %s %s", z.w, z.h, PresetName(preset), fl.pad ? "pad" : "mouse");
                    found.insert(std::string(x.warn ? "WARN " : "FAIL ") + hud2sweep::RuleName(x.rule) + " " + x.what + at);
                }
                // the chat line open over the map (audit 185_ U5 STATE 5): the foot's hints step aside (in.laneTaken), the line stands in
                // the lane; nothing of it may touch the map's furniture or leave the screen
                in.laneTaken = lineToo = true;
                frame(true);
                in.laneTaken = lineToo = false;
                hud2sweep::Frame lf;
                lf.W = W, lf.H = H;
                bool any = false;
                for (const hud2kit::Drawn& d : rec)
                    lf.items.push_back(hud2sweep::FromDrawn(d)), any |= hud2sweep::OwnerOf(d.tag ? d.tag : "") == "chatline";
                CHECK(any);
                ++lineScenes;
                // the line and the strip's CLOSE against everything; the foot's line (moved a row up where it had no room) against the
                // furniture only where the closed scene had no such finding
                auto ownerIn = [](const hud2sweep::Frame& fx, const hud2sweep::Finding& x, const char* o)
                { return (x.a >= 0 && hud2sweep::OwnerOf(fx.items[x.a].tag) == o) || (x.b >= 0 && hud2sweep::OwnerOf(fx.items[x.b].tag) == o); };
                if (!fl.pad) // (the mouse's hints all stay; the pad's close up, the on-screen keyboard having the pad)
                {
                    int nClosed = 0, nOpen = 0;
                    for (const hud2sweep::Item& it : f.items)
                        nClosed += hud2sweep::OwnerOf(it.tag) == "foot";
                    for (const hud2sweep::Item& it : lf.items)
                        nOpen += hud2sweep::OwnerOf(it.tag) == "foot";
                    if (nOpen != nClosed && ++lineFindings <= 20)
                        printf("  navmap sweep CHAT LINE @%dx%d %s mouse: the foot's hints %d open, %d closed\n", z.w, z.h, PresetName(preset), nOpen, nClosed);
                }
                int footClosed = 0, footOpen = 0;
                for (const hud2sweep::Finding& x : r.findings)
                    footClosed += ownerIn(f, x, "foot") && !x.warn;
                for (const hud2sweep::Finding& x : hud2sweep::Check(lf).findings)
                    if (ownerIn(lf, x, "chatline") || ownerIn(lf, x, "strip") || (ownerIn(lf, x, "foot") && !x.warn && ++footOpen > footClosed))
                        if (++lineFindings <= 20)
                            printf("  navmap sweep CHAT LINE @%dx%d %s %s: %s\n", z.w, z.h, PresetName(preset), fl.pad ? "pad" : "mouse", x.what.c_str());
            }
        }
    printf("  navmap sweep: the chat line in the lane over the map: %d scenes, %d findings\n", lineScenes, lineFindings);
    CHECK(lineScenes > 0);
    CHECK(lineFindings == 0);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const std::string path = root + "\\tests\\unit\\layout_sweep_baseline.txt";
    if (const char* w = getenv("FLVIBED_SWEEP_WRITE"); w && *w == '1')
    {
        std::vector<std::string> others; // (the pages' lines, tests\unit\pages_sweep_test.cpp, stay)
        {
            std::ifstream b(path);
            std::string line;
            while (std::getline(b, line))
                if (line.rfind("page ", 0) == 0)
                    others.push_back(line);
        }
        std::ofstream o(path, std::ios::binary);
        o << "# The layout sweep's known findings (tests\\unit\\navmap_sweep_test.cpp \"map\", tests\\unit\\pages_sweep_test.cpp \"page\"): each line a finding's\n"
             "# key. It only shrinks: a fix removes its lines; a new finding fails the unit build until fixed. Rewritten by FLVIBED_SWEEP_WRITE=1 (read the diff).\n";
        for (const std::string& k : found)
            o << "map " << k << "\n";
        for (const std::string& l : others)
            o << l << "\n";
    }
    std::set<std::string> known;
    {
        std::ifstream b(path);
        std::string line;
        while (std::getline(b, line))
            if (line.rfind("map ", 0) == 0)
                known.insert(line.substr(4));
    }
    int fresh = 0, stale = 0;
    for (const std::string& k : found)
        if (!known.count(k))
            ++fresh, printf("  navmap sweep NEW: %s\n", k.c_str());
    for (const std::string& k : known)
        if (!found.count(k) && !texts.empty()) // (the built-in words are shorter: their findings are a subset)
            ++stale, printf("  navmap sweep FIXED (remove from the baseline): %s\n", k.c_str());
    printf("  navmap sweep: %d scenes, %zu finding keys (%zu in the baseline), %d new, %d fixed, %.0f ms\n", scenes, found.size(), known.size(), fresh, stale, ms);
    CHECK(scenes > 0);
    CHECK(fresh == 0);
    CHECK(stale == 0);
}

// The NOT RUN path: no fixtures and no opt-in is refused with a hint naming `flbench texts --install`; either one lets it run.
void Test_navmap_sweep_notrun()
{
    std::string hint;
    CHECK(!SweepFixturesOk(false, false, hint));
    CHECK(hint.find("flbench texts --install") != std::string::npos);
    hint.clear();
    CHECK(SweepFixturesOk(true, false, hint) && hint.empty());
    CHECK(SweepFixturesOk(false, true, hint) && hint.empty());
}
