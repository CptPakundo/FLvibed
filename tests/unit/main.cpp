// The test runner (tests\unit\test.h). Usage: fltest.exe [<install dir>] [-v]
//   <install dir>  the Freelancer HD Edition folder (DATA\MISSIONS inside) for the data tests; else FLVIBED_INSTALL, else
//                  the repository's Install\Freelancer HD Edition (from build\test\); absent -> those tests are skipped
//   -v             verbose: the core's Log() lines and the data tests' details
//   -snaps <dir>   also check every recorded situation snapshot (*.snap) in <dir> (its in-game hash = the host-free one)
//   -jobs <n>      the tests in up to n child processes at once, one test each (default 4, FLTEST_JOBS; 1 = one process; RunJobs below)
//   -only <name>   only the test of that name (what -jobs runs in each child; also by hand)
#include "test.h"

#include "game/fontsource.h" // (g_hudFontSource: the run never fetches)
#include "log.h"
#include "str.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>

TestState g_test;

void Test_flhash();
void Test_ini();
void Test_utf();
void Test_textfit();
void Test_hudbench();
void Test_hudbench_replay();
void Test_bench_rich();
void Test_bench_install();
void Test_bench_hud2_passes(); // the recorded kit passes and the bench's draw of them (hud2 bench passes, audit 326_ "HUD 2 MENUS")
void Test_type_scheme(); // the type roles: RasterizeFont's italic, RasterizeFaces, the kit's type scheme off / refused (plan U4)
void Test_flmm_state();
void Test_bench_runtime();
void Test_bench_centre();
void Test_bench_drawcost();
void Test_bench_decided(); // the decisions table's account (tools\bench\decided_map.h; core_map.tsv: the meter patterns and faction looks)
void Test_bench_texfmt();
void Test_bench_safefmt();
void Test_bench_engmath();
void Test_bench_wireafter();
void Test_bench_drawstate();
void Test_bench_ranges();
void Test_bench_sequence();
void Test_bench_press();
void Test_engine_hold();
void Test_watch_agree();
void Test_watch_blink();
void Test_hud2_core();
void Test_hud2_measure();
void Test_hud2_state();
void Test_page_models();
void Test_page_scene();
void Test_roletext();
void Test_skin_rules();
void Test_nnpage();
void Test_equip_rules();
void Test_marquee();
void Test_glyphset();
void Test_fontsource();
int FontProbe(const std::string& install, bool all); // (fontsource_test.cpp: the -fontprobe command)
void Test_promptlabel();
void Test_promptshow();
void Test_hudwake();
void Test_handheld();
void Test_hud2_roots();
void Test_caught_fill();
void Test_hudoff();
void Test_hud2_bars();
void Test_hud2_target();
void Test_namecut();
void Test_hud2_cue();
void Test_winfit();
void Test_uiscale();
void Test_interfacefit();
void Test_viewfit();
void Test_fov();
void Test_chase();
void Test_difficulty();
void Test_nntabs();
void Test_navmap_layout();
void Test_padmap_zones();
void Test_spawnsim();
void Test_influence();
void Test_navview();
void Test_navmap_labels();
void Test_movie_words();
void Test_movie_clock();
void Test_subtitle_sweep();
void Test_iserver();
void Test_promptlane();
void Test_pageinput();
void Test_action_runner();
void Test_final_rules();
void Test_fit_plan();
void Test_jettison_rules();
void Test_levelgate();
void Test_mount_rules();
void Test_page();
void Test_pagelist();
void Test_pagerun();
void Test_pagekit();
void Test_bindtable();
void Test_bindings(); // the player's pad layouts: the slot files, the rules, the capture (core\ui\bindings.h, bindcapture.h)
void Test_binds_screen(); // their screen: its rows and words, every press on it (modules\hud\src\pages\menus\binds_model.h, binds_hand.h)
void Test_costline();
void Test_prof();
void Test_startline();
void Test_framerate();
void Test_steer_rate();
// the page families' tests (audit 70b F1b): each family adds its declarations under its own line
// ---- pages: dealers
void Test_pagewalk();
// ---- pages: neuronet
// ---- pages: menus
void Test_pause_rules();
void Test_saves_rules();
void Test_front_rules();
void Test_mpsession_rules();
void Test_mpchat_rules();
void Test_prefs_rules();
void Test_modwindows();
void Test_text_rules();
// ---- pages: map
// ---- pages: mp
// ---- pages: flight
void Test_input_rules();
void Test_modeflow();
void Test_hud_door_rules();
void Test_chat_hold();
void Test_typeblock();
void Test_padboxes();
void Test_inventory_mount();
void Test_modes();
void Test_modes_regress();
void Test_mix_cues();
void Test_avoid();
void Test_route();
void Test_flight();
void Test_countdown();
void Test_rangerate();
void Test_surfacerange(); // the game's target label rule: surface range, closing, 3 s trend (core\game\surfacerange.h)
void Test_arrival_replay();
void Test_dockpath();
void Test_decision_synthetic();
void Test_decision_baseline();
void Test_decision_forget_game();
void Test_fluf_hooks();
void Test_fluf_probe();
void Test_press_gate();
void Test_panelpad();
void Test_question_rules();
void Test_entry_row();
void Test_focus_gate();
void Test_import_slot();
void Test_device_rules();
void Test_arrow_rules();
void Test_offer_rules();
void Test_maneuver_watch();
void Test_target_cycle();
void Test_room_ring();
void Test_room_rules();
void Test_itemcard_rules();
void Test_hook_call();
void Test_dealer_rules();
void Test_mend_rule();
void Test_pad_slots();
void Test_pad_backend();
void Test_rawmouse();
void Test_render_state();
void Test_render_blocks(); // HUD 2's new renderer on the game's device and its action boundary (core\game\render_blocks.cpp, h2_blocks.h, h2\h2_input.h; plan_050 unit 5)
void Test_render_blocks_prefix(); // a plain layer laid out again: its leading blocks stand, the rest is written
void Test_fontcache();     // a face's raster built once and kept, in memory and on disk (core\game\fontcache.cpp; plan_050 row P)
void Test_letters();       // the letters a face lacks: which face draws them, asked by use, kept (core\game\letters.h; h2_paint.h RunOf)
void Test_zonemix();
void Test_sdl_testpad();
void Test_orig_image();
void Test_winmode();
void Test_promptfit();
void Test_settings();
void Test_settings_reset();
void Test_iniwrite();
void Test_hud_style();
void Test_mprules_tag();
void Test_tractorfail();
void Test_presets();
void Test_options_rules();
void Test_str();
void Test_universe();
void Test_linebreak();
void Test_stack_fit();
void Test_radio_rules();
void Test_chat_size();
void Test_crashlog();
void Test_uibtn_rules();
void Test_hudplaces();
void Test_name_lines();
void Test_memstat();
void Test_choices_table();
void Test_choices_view();
void Test_rollkeys();
void Test_wgroups();
void Test_stallwatch();
void Test_mission_live();
void Test_dockqueue();
void Test_mission_live_goals();
void Test_mission_lock_trap();
void Test_gameclock();
void Test_attitude();
void Test_clock();
void Test_clock_virtual();
void Test_clock_equal();
void Test_clock_equal_sec();
void Test_loader();
void Test_log_channel();
void Test_envblock();
void Test_render_copy();
void Test_fuzz_readers();
void Test_modules_rules();
void Test_world_confine();
void Test_world_diff();
void Test_settings_bus();
void Test_ordnance();
void Test_haptics();
void Test_haptics_engine();
void Test_wave_synth();
void Test_jobs();
void Test_objective_kinds();
void Test_situation_io();
void Test_situation();
void Test_situation_rules();
void Test_goalqueue();
void Test_situation_exec();
void Test_look();
void Test_city_hold();
void Test_dock_skip();
void Test_focus();
void Test_gunshare();
void Test_lane_end();
void Test_strafe();
void Test_invincible_floor();
void Test_hud2_lint();
void Test_hud2_sweep();
void Test_navmap_sweep();
void Test_navmap_sweep_notrun();
void Test_pages_sweep();
void Test_hud2_sim();
void Test_bench_situation();
void Test_bench_reach(); // the made set's reach over its 114 cases, the Slow prompts' twin pinned (tools\bench\madeset.h)
void Test_keycap_name();
void Test_holo_kit();
void Test_holo_fx(); // the arch's drawing rules as numbers (holo_fx.h)
void Test_h2_gamefill(); // HUD 2's new model from the game side's facts (modules\hud\src\h2_gamefill.h; plan_050 unit 6)
void Test_h2_model();   // HUD 2's own model and its text (modules\hud\src\h2\h2_model.h, h2_text.h; HUD2CORE B1)
void Test_h2_paint();   // HUD 2's new painter (modules\hud\src\h2\h2_paint.*; HUD2CORE B2)
void Test_h2_items();   // HUD 2's items' own pictures: their reader and their tiles (core\game\itemicon.*, h2\h2_itemlook.*)
void Test_h2_icons();   // the game's button pictures by the game's rule: montage tile, else model (modules\hud\src\h2_picread.h GameIcon, core\game\buttonmontage.h)
void Test_h2_ships();   // live ships in the HUD: the look's file, the kept pictures, the passes, the wire (modules\hud\src\h2\h2_shipcell.*, h2_shipwire.*)
void Test_h2_dockhand(); // what a press does on HUD 2's docked pages (modules\hud\src\h2_dockhand.h)
void Test_h2_docklayout(); // the LOG page as it is laid out: its form, its panes, its places (modules\hud\src\h2\h2_window.h, the sizing rule)
void Test_h2_dockplace(); // where a thing goes on the ship, chosen at the dealer (modules\hud\src\h2_dockplace.h)
void Test_h2_menus(); // the game's column menus as the window kit's description (modules\hud\src\h2_menufill.h)
void Test_h2_dockbasket(); // the dealers' basket: whether it fits, its calls in order (modules\hud\src\h2_dockbasket.h)
void Test_h2_frame();   // HUD 2's new renderer, its elements and kinds (modules\hud\src\h2\h2_frame.*; HUD2CORE B3)
void Test_h2_chat();    // the side chat as a scrolling chat, a line gone with its scene (modules\hud\src\h2\h2_chat.h, core\ui\talk.h)
void Test_h2_comm();    // HUD 2's comm panel's talking head as a kind (modules\hud\src\h2\h2_comm.*)
void Test_h2_house();   // HUD 2's houses and situations (modules\hud\src\h2\h2_house.*; plan_050 unit 3)
void Test_h2_standin(); // HUD 2's data-unknown stand-in and its life (modules\hud\src\h2\h2_standin.*)
void Test_h2_buttons(); // HUD 2's key chips in their buttons' own shapes (modules\hud\src\h2\h2_buttons.h, Painter::Face)
void Test_h2_shiphouse(); // the flown ship's house: the table, a mod's rows, the setting (modules\hud\src\h2\h2_shiphouse.h)
void Test_h2_situation(); // the frame's situation from the facts: calm, danger, combat and their holds (modules\hud\src\h2\h2_situation.h)
void Test_h2_hudlook(); // the whole-HUD look: situation colours, the panels' flash, the fade, the cruise colour, the disruption's cycle (modules\hud\src\h2\h2_hudlook.*)
void Test_h2_listbar(); // a list's position bar and a setting's bar under the mouse, from end to end (modules\hud\src\h2\h2_window.h)
void Test_h2_lookfile(); // a draft's lines over a look file: in place, joined, a new look; its own line named when refused (modules\hud\src\h2\h2_lookfile.h)
void Test_h2_damage(); // a damaged part's health meter: its numbers as built and as read, refused past their ends, the percent's words refused (modules\hud\src\h2\h2_damage.*)
void Test_h2_arch(); // the rim's events, the glitching, the patterns' motion (modules\hud\src\h2\h2_archrim.h, h2_life.h, h2_pattern.h)
void Test_h2_sense(); //the sensor-range cue's rule and B's list row (modules\hud\src\h2\h2_sense.h; lane sensecue, TEST ONLY)
void Test_contextact(); // what the pad's A does, and so what the prompt, the legend and the badge name (core\game\contextact.h)
void Test_navway(); // the navigation line far off: its points, its thinning's work and what it keeps (core\game\navway.*, h2\h2_thin.h)
void Test_h2_weapons(); // the weapons box with a name longer than it (modules\hud\src\h2\h2_panels_weapons.cpp)
void Test_navhang(); // the navigation line's beginning, flown by the game's own camera (core\game\navway.h Hang)
void Test_talk_over(); // a line that goes over from the subtitles to HUD 2's panel: out first, then in (core\ui\talk.h GoesOver, PostOver)
void Test_h2_load(); // a game loaded from space into space is another flight: the crosshair's rows, the alerts' edges (h2\h2_middle.cpp, hud2_frame.cpp StepStart)
void Test_h2_travel(); // the held target's block over its bracket: its place, the crosshair over it, its talking mark (modules\hud\src\h2\h2_travel.*)
void Test_h2_foot(); // the contact list's foot and its waking in calm (modules\hud\src\h2\h2_allies.h, h2_wake.h)
void Test_h2_typefaces(); // the shipped house typefaces: the scheme and the files' list read whole, every file there (modules\hud\src\h2\h2_typefaces.h)
void Test_hud2_kit_fonts(); // the kit's font sets: four sizes a frame, each built once (hud2_kit.cpp kFontSets, px4lean)
void Test_alefx();
void Test_reticle_look();
void Test_h2_pattern(); // the meters' patterns from the ship's equipment (modules\hud\src\h2\h2_pattern.h; reticle_look_test.cpp)
void Test_hitlook(); // the hit looks built off the game's thread (audit 303_)
void Test_shipshape(); // the threat sphere's ship outline (audit 284_ S4)
void Test_dockcam(); // the dealer's hardpoint camera (core\game\dockcam.h)
void Test_reticle_view();
void Test_reticle_reuse();
void Test_arch_dress(); // the arch's dress (arch_dress.h): the strict reader, no dress = today's list, its rows drawn
void Test_motif_trace(); // a texture's pattern as shapes (motif_trace.h): lines, shapes, the named fallbacks; traced motifs drawn
void Test_h2_sphere(); // the threat sphere in the flight HUD: every threat's mark in its place, its cues, a missile's size (modules\hud\src\h2\h2_sphere.*)
void Test_h2_modelpics(); // a threat's own model as pictures: its views, the face drawn, the store (modules\hud\src\h2\h2_modelpics.*)
void Test_reticle_facts();
void Test_threat_facts(); // the threat sphere's facts (audit 284_ S3)
void Test_round_tables(); // the rounds' shield damage tables, built at launch (audit 299_)
void Test_workerguard();  // a background worker's build under a fault guard (audit 318_)
void Test_hud2_preset();
void Test_hud2_layout();
void Test_hud2_focus();
void Test_spawn_charge();
void Test_ash_ride();
void Test_hud2_notice();
void Test_hud2_banner();
void Test_infobody();
void Test_modelslot(); // the model slot (audit 70b F7)
void Test_npcicons();  // the NPC icons: ship silhouettes, rank words (GitHub 84 + 85)
void Test_missionbox_rules(); // the mission message box's A / B answers (phase 2 NeuroNet U2a)
void Test_tutorial(); // what the tutorial boxes say, by the shipped table
void Test_mapcells_keep(); // the map's influence cells kept per system (GitHub 95)
void Test_palette();       // HUD 2's palette under simulated colour-vision deficiencies, text contrast on the plate
void Test_livesplit_rules();  // the speedrun split detector's rules (modules\speedrun\src\split_rules.h)
void Test_livesplit_replay(); // the 14 legs' logs replayed through them (private fixtures)
void Test_hud2_keep_ring(); // the recorder's kept seconds (hud2_record.h KeepRing)

static bool DirExists(const std::string& p)
{
    const DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::string ExeDir()
{
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string p = path;
    const size_t slash = p.find_last_of('\\');
    return slash == std::string::npos ? std::string() : p.substr(0, slash + 1);
}

// (by wide names: a folder a test names in letters no code page holds was never removed, and a later run with the same process number inherited it)
static void RemoveTree(const std::wstring& dir)
{
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &d);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            const std::wstring n = d.cFileName;
            if (n == L"." || n == L"..")
                continue;
            if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                RemoveTree(dir + L"\\" + n);
            else
                DeleteFileW((dir + L"\\" + n).c_str());
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
}
static void RemoveTree(const std::string& dir) { RemoveTree(str::Widen(dir)); }

bool NeedInstall(const char* what)
{
    if (!g_test.install.empty())
        return true;
    ++g_test.skipped;
    printf("  skipped: %s needs the test install\n", what);
    return false;
}

bool NeedPrivateFixture(const std::string& path, const char* what)
{
    if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES)
        return true;
    ++g_test.skipped;
    printf("  skipped: %s needs %s (not in the published set)\n", what, path.c_str());
    return false;
}

bool Need32Bit(const char* what, const char* why)
{
#ifdef _WIN64
    ++g_test.skipped;
    printf("  skipped: %s is 32-bit only (%s)\n", what, why);
    return false;
#else
    (void)what, (void)why;
    return true;
#endif
}

std::string TempPath(const char* name, const char* sub)
{
    std::string dir = g_test.temp;
    if (sub && *sub)
    {
        dir += std::string("\\") + sub;
        CreateDirectoryA(dir.c_str(), nullptr);
    }
    return dir + "\\" + name;
}

bool WriteBytes(const std::string& path, const void* data, size_t size)
{
    std::ofstream out(path, std::ios::binary);
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    return out.good();
}

bool WriteTextFile(const std::string& path, const std::string& text)
{
    return WriteBytes(path, text.data(), text.size());
}

std::vector<std::string> ReadLines(const std::string& path)
{
    std::vector<std::string> out;
    std::ifstream in(path, std::ios::binary);
    std::string line;
    while (std::getline(in, line))
    {
        if (out.empty() && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0)
            line.erase(0, 3);
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
            line.pop_back();
        out.push_back(line);
    }
    return out;
}

struct Test
{
    const char* name;
    void (*fn)();
};

// ---------------------------------------------------------------- the parallel run (-jobs <n>)
// The tests one after another took 85-89 s (22 Nov 2026, audit 333_), while 31 of the machine's 32
// threads waited. -jobs <n>: the tests run in up to n child processes of this exe at once, one test each (-only <name>), the
// longest first by the last parallel run's times (fltest_times.tsv beside the exe; a test with no time yet goes first, the
// rest keep the table's order). Each child's stdout and stderr go to one file; the files are printed in the table's order, so
// the output reads as the serial run's. A child that ends without its counts line (a crash, a sanitizer stop) counts as a
// failure and its output is shown. Each test runs alone in a fresh process: a test that only passed after another one's
// leftovers fails here, which is the point.
static std::string QuoteArg(const std::string& a)
{
    std::string q = "\"";
    size_t bs = 0;
    for (char c : a)
    {
        if (c == '\\')
        {
            ++bs;
            continue;
        }
        q.append(c == '"' ? bs * 2 + 1 : bs, '\\');
        bs = 0;
        q += c;
    }
    q.append(bs * 2, '\\');
    return q + "\"";
}

static std::string ReadWhole(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

static const char kCountsTag[] = "#fltest-counts ";

static int RunJobs(const Test* tests, size_t count, int jobs, const std::string& passArgs)
{
    const std::string timesFile = ExeDir() + "fltest_times.tsv";
    char self[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::map<std::string, double> last;
    for (const std::string& line : ReadLines(timesFile))
    {
        const size_t tab = line.find('\t');
        if (tab != std::string::npos)
            last[line.substr(0, tab)] = atof(line.c_str() + tab + 1);
    }
    std::vector<size_t> order(count);
    for (size_t i = 0; i < count; ++i)
        order[i] = i;
    auto timeOf = [&](size_t i) { auto it = last.find(tests[i].name); return it == last.end() ? 1e9 : it->second; };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return timeOf(a) > timeOf(b); });

    struct Job
    {
        ULONGLONG started = 0;
        double seconds = 0;
        DWORD code = 0;
        bool ran = false;
        std::string out;
    };
    std::vector<Job> job(count);
    std::vector<HANDLE> running;
    std::vector<size_t> runningIx;
    const ULONGLONG t0 = GetTickCount64();
    size_t next = 0;
    while (next < count || !running.empty())
    {
        while (next < count && running.size() < static_cast<size_t>(jobs))
        {
            const size_t i = order[next++];
            Job& j = job[i];
            j.out = TempPath(("job_" + std::to_string(i) + ".out").c_str());
            SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE}; // (inherited by the child: only these two are open then)
            HANDLE f = CreateFileA(j.out.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            HANDLE nul = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
            STARTUPINFOA si = {};
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = nul, si.hStdOutput = f, si.hStdError = f;
            PROCESS_INFORMATION pi = {};
            std::string cmd = QuoteArg(self) + passArgs + " -only " + tests[i].name;
            std::vector<char> line(cmd.begin(), cmd.end());
            line.push_back('\0');
            const BOOL ok = f != INVALID_HANDLE_VALUE && CreateProcessA(self, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi);
            if (f != INVALID_HANDLE_VALUE)
                CloseHandle(f);
            if (nul != INVALID_HANDLE_VALUE)
                CloseHandle(nul);
            if (!ok)
            {
                j.code = GetLastError();
                continue; // (not ran: a failure below)
            }
            CloseHandle(pi.hThread);
            j.started = GetTickCount64(), j.ran = true;
            running.push_back(pi.hProcess);
            runningIx.push_back(i);
        }
        if (running.empty())
            continue;
        const DWORD w = WaitForMultipleObjects(static_cast<DWORD>(running.size()), running.data(), FALSE, INFINITE);
        if (w >= WAIT_OBJECT_0 + running.size())
        {
            printf("fltest -jobs: waiting for the children failed (%lu): stopping them\n", GetLastError());
            for (HANDLE h : running)
                TerminateProcess(h, 3), CloseHandle(h);
            return 1;
        }
        const size_t k = w - WAIT_OBJECT_0, i = runningIx[k];
        GetExitCodeProcess(running[k], &job[i].code);
        job[i].seconds = (GetTickCount64() - job[i].started) / 1000.0;
        CloseHandle(running[k]);
        running.erase(running.begin() + static_cast<std::ptrdiff_t>(k));
        runningIx.erase(runningIx.begin() + static_cast<std::ptrdiff_t>(k));
    }
    int checks = 0, failures = 0, skipped = 0;
    for (size_t i = 0; i < count; ++i)
    {
        const Job& j = job[i];
        if (!j.ran)
        {
            printf("%-20s %-8s could not start the child process (error %lu)\n", tests[i].name, "FAIL", j.code);
            ++failures;
            continue;
        }
        std::string text = ReadWhole(j.out);
        const size_t at = text.rfind(kCountsTag);
        int c = 0, f = 0, s = 0;
        const bool counted = at != std::string::npos && sscanf(text.c_str() + at + sizeof(kCountsTag) - 1, "%d %d %d", &c, &f, &s) == 3;
        if (counted)
        {
            const size_t end = text.find('\n', at);
            text.erase(at, end == std::string::npos ? std::string::npos : end - at + 1);
        }
        fputs(text.c_str(), stdout);
        if (!counted)
        {
            printf("%-20s %-8s the child ended with exit code 0x%08lX and no counts (a crash or a sanitizer stop: its output is above)\n",
                   tests[i].name, "FAIL", j.code);
            f = 1;
        }
        else if (j.code != 0 && f == 0)
        {
            printf("%-20s %-8s the child's exit code is 0x%08lX with no failed check\n", tests[i].name, "FAIL", j.code);
            f = 1;
        }
        checks += c, failures += f, skipped += s;
    }
    std::string times;
    size_t longest = 0;
    for (size_t i = 0; i < count; ++i)
        if (job[i].ran)
        {
            times += std::string(tests[i].name) + "\t" + std::to_string(job[i].seconds) + "\n";
            if (job[i].seconds > job[longest].seconds)
                longest = i;
        }
    WriteTextFile(timesFile, times);
    g_test.checks = checks, g_test.failures = failures, g_test.skipped = skipped;
    printf("(%d jobs: the run %.1f s; the longest test %s %.1f s)\n", jobs, (GetTickCount64() - t0) / 1000.0,
           count ? tests[longest].name : "-", count ? job[longest].seconds : 0.0);
    fflush(stdout);
    return failures ? 1 : 0;
}

int main(int argc, char** argv)
{
    // 4 processes by default (audit 333_); FLTEST_JOBS=<n> or -jobs <n> set it (1: one process, as before 22 Nov 2026). The
    // sanitizer builds keep one process unless asked: MSVC's AddressSanitizer (its memory) and the clang-cl UndefinedBehaviorSanitizer
    // trap build (build.cmd testubsan, the only clang build).
#if defined(__SANITIZE_ADDRESS__) || defined(__clang__)
    int jobs = 1;
#else
    int jobs = 4;
#endif
    if (const char* e = getenv("FLTEST_JOBS"); e && *e)
        jobs = atoi(e);
    std::string only, passArgs; // passArgs: this run's own arguments but -jobs / -only, for the children
    int fontProbe = 0;          // -fontprobe (1) / -fontprobe-all (2): run FontProbe instead of the tests
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if ((a == "-jobs" || a == "-only") && i + 1 < argc)
            ++i;
        else
            passArgs += " " + QuoteArg(a);
    }
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "-jobs" && i + 1 < argc)
            jobs = atoi(argv[++i]);
        else if (a == "-only" && i + 1 < argc)
            only = argv[++i];
        else if (a == "-v")
            g_test.verbose = true;
        else if (a == "-fontprobe" || a == "-fontprobe-all")
            fontProbe = a == "-fontprobe" ? 1 : 2;
        else if (a == "--baseline" && i + 1 < argc)
            g_test.baseline = argv[++i];
        else if (a == "-snaps" && i + 1 < argc)
            g_test.snaps = argv[++i];
        else if (a == "-modes" && i + 2 < argc)
        {
            g_test.modesSeed = static_cast<unsigned>(strtoul(argv[i + 1], nullptr, 10));
            g_test.modesWalks = atoi(argv[i + 2]);
            i += 2;
        }
        else if (!a.empty() && a[0] != '-')
            g_test.install = a;
    }
    if (jobs > MAXIMUM_WAIT_OBJECTS)
        jobs = MAXIMUM_WAIT_OBJECTS;
    const std::string exeDir = ExeDir();
    if (g_test.install.empty())
        if (const char* e = getenv("FLVIBED_INSTALL"); e && *e)
            g_test.install = e;
    if (g_test.install.empty())
        g_test.install = exeDir + "..\\..\\Install\\Freelancer HD Edition";
    while (!g_test.install.empty() && (g_test.install.back() == '\\' || g_test.install.back() == '/'))
        g_test.install.pop_back();
    if (fontProbe) // (a command, not a test: the font-sourcing service on this PC's real paths, tests\unit\fontsource_test.cpp)
    {
        char full[MAX_PATH] = {};
        const DWORD n = GetFullPathNameA(g_test.install.c_str(), MAX_PATH, full, nullptr);
        return FontProbe(n && n < MAX_PATH && DirExists(std::string(full) + "\\DATA\\FONTS") ? std::string(full) : std::string(), fontProbe == 2);
    }
    // The tests never fetch a font: hud_font_source's default (3, the whole order) would let a face this PC lacks start a download
    // (fontsource.cpp SourceFace); a test that wants a level sets it itself (fontsource_test.cpp)
    fontsrc::g_hudFontSource = 0;
    if (!DirExists(g_test.install + "\\DATA\\MISSIONS"))
    {
        if (only.empty()) // (a -jobs child: its parent said it once)
            printf("no test install at %s: the data tests are skipped\n", g_test.install.c_str());
        g_test.install.clear();
    }
    if (g_test.baseline.empty())
        g_test.baseline = exeDir + "..\\..\\tools\\test\\decision_baseline.txt";
    g_test.fixtures = exeDir + "..\\..\\tests\\unit\\fixtures";
    char tmp[MAX_PATH] = {};
    GetTempPathA(MAX_PATH, tmp);
    g_test.temp = std::string(tmp) + "fltest_" + std::to_string(GetCurrentProcessId());
    RemoveTree(g_test.temp); // a run killed or crashed leaves its folder behind (the removal below never ran); a later process with the same PID must not inherit it
    CreateDirectoryA(g_test.temp.c_str(), nullptr);
    if (g_test.verbose)
        LogSetSink([](const char* line) { fprintf(stderr, "  log: %s\n", line); }, "");

    const Test tests[] = {
        {"flhash", Test_flhash},
        {"ini", Test_ini},
        {"utf", Test_utf},
        {"textfit", Test_textfit},
        {"hudbench", Test_hudbench},
        {"hudbench_replay", Test_hudbench_replay},
        {"bench_rich", Test_bench_rich},
        {"bench_install", Test_bench_install},
        {"bench_hud2_passes", Test_bench_hud2_passes},
        {"type_scheme", Test_type_scheme},
        {"flmm_state", Test_flmm_state},
        {"bench_runtime", Test_bench_runtime},
        {"bench_centre", Test_bench_centre},
        {"bench_drawcost", Test_bench_drawcost},
        {"bench_decided", Test_bench_decided},
        {"bench_texfmt", Test_bench_texfmt},
        {"bench_safefmt", Test_bench_safefmt},
        {"bench_engmath", Test_bench_engmath},
        {"bench_wireafter", Test_bench_wireafter},
        {"bench_drawstate", Test_bench_drawstate},
        {"bench_ranges", Test_bench_ranges},
        {"bench_sequence", Test_bench_sequence},
        {"bench_press", Test_bench_press},
        {"engine_hold", Test_engine_hold},
        {"watch_agree", Test_watch_agree},
        {"watch_blink", Test_watch_blink},
        {"hud2_core", Test_hud2_core},
        {"hud2_measure", Test_hud2_measure},
        {"hud2_state", Test_hud2_state},
        {"page_models", Test_page_models},
        {"page_scene", Test_page_scene},
        {"roletext", Test_roletext},
        {"skin_rules", Test_skin_rules},
        {"nnpage", Test_nnpage},
        {"equip_rules", Test_equip_rules},
        {"marquee", Test_marquee},
        {"glyphset", Test_glyphset},
        {"fontsource", Test_fontsource},
        {"promptlabel", Test_promptlabel},
        {"promptshow", Test_promptshow},
        {"hudwake", Test_hudwake},
        {"handheld", Test_handheld},
        {"hud2_roots", Test_hud2_roots},
        {"caught_fill", Test_caught_fill},
        {"hudoff", Test_hudoff},
        {"hud2_bars", Test_hud2_bars},
        {"hud2_target", Test_hud2_target},
        {"namecut", Test_namecut},
        {"hud2_cue", Test_hud2_cue},
    {"winfit", Test_winfit},
        {"uiscale", Test_uiscale},
        {"interfacefit", Test_interfacefit},
        {"viewfit", Test_viewfit},
        {"fov", Test_fov},
        {"chase", Test_chase},
        {"difficulty", Test_difficulty},
        {"nntabs", Test_nntabs},
        {"navmap_layout", Test_navmap_layout},
        {"padmap_zones", Test_padmap_zones},
        {"spawnsim", Test_spawnsim},
        {"influence", Test_influence},
        {"navview", Test_navview},
        {"navmap_labels", Test_navmap_labels},
        {"movie_words", Test_movie_words},
        {"movie_clock", Test_movie_clock},
        {"subtitle_sweep", Test_subtitle_sweep},
        {"iserver", Test_iserver},
        {"promptlane", Test_promptlane},
        {"pageinput", Test_pageinput},
        {"action_runner", Test_action_runner},
        {"final_rules", Test_final_rules},
        {"fit_plan", Test_fit_plan},
        {"jettison_rules", Test_jettison_rules},
        {"levelgate", Test_levelgate},
        {"mount_rules", Test_mount_rules},
        {"page", Test_page},
        {"pagelist", Test_pagelist},
        {"pagerun", Test_pagerun},
        {"pagekit", Test_pagekit},
        {"bindtable", Test_bindtable},
        {"bindings", Test_bindings},
        {"binds_screen", Test_binds_screen},
        {"costline", Test_costline},
        {"prof", Test_prof},
        {"startline", Test_startline},
        {"framerate", Test_framerate},
        {"steer_rate", Test_steer_rate},
        // the page families' tests (audit 70b F1b): each family adds its rows under its own line
        // ---- pages: dealers
        {"pagewalk", Test_pagewalk},
        // ---- pages: neuronet
        // ---- pages: menus
        {"pause_rules", Test_pause_rules},
        {"saves_rules", Test_saves_rules},
        {"front_rules", Test_front_rules},
        {"mpsession_rules", Test_mpsession_rules},
        {"mpchat_rules", Test_mpchat_rules},
        {"prefs_rules", Test_prefs_rules},
        {"modwindows", Test_modwindows},
        {"text_rules", Test_text_rules},
        // ---- pages: map
        // ---- pages: mp
        // ---- pages: flight
    {"input_rules", Test_input_rules},
    {"modeflow", Test_modeflow},
    {"hud_door_rules", Test_hud_door_rules},
    {"chat_hold", Test_chat_hold},
    {"typeblock", Test_typeblock},
    {"padboxes", Test_padboxes},
    {"inventory_mount", Test_inventory_mount},
    {"modes", Test_modes},
    {"modes_regress", Test_modes_regress},
        {"mix_cues", Test_mix_cues},
        {"avoid", Test_avoid},
        {"route", Test_route},
        {"flight", Test_flight},
        {"countdown", Test_countdown},
        {"rangerate", Test_rangerate},
        {"surfacerange", Test_surfacerange},
        {"arrival_replay", Test_arrival_replay},
        {"dockpath", Test_dockpath},
        {"decision_synthetic", Test_decision_synthetic},
        {"decision_baseline", Test_decision_baseline},
        {"decision_forget_game", Test_decision_forget_game},
        {"fluf_hooks", Test_fluf_hooks},
        {"fluf_probe", Test_fluf_probe},
        {"press_gate", Test_press_gate},
        {"panelpad", Test_panelpad},
        {"question_rules", Test_question_rules},
        {"entry_row", Test_entry_row},
    {"focus_gate", Test_focus_gate},
    {"import_slot", Test_import_slot},
    {"device_rules", Test_device_rules},
    {"arrow_rules", Test_arrow_rules},
    {"offer_rules", Test_offer_rules},
    {"maneuver_watch", Test_maneuver_watch},
    {"target_cycle", Test_target_cycle},
    {"room_ring", Test_room_ring},
    {"room_rules", Test_room_rules},
    {"itemcard_rules", Test_itemcard_rules},
    {"hook_call", Test_hook_call},
    {"dealer_rules", Test_dealer_rules},
    {"mend_rule", Test_mend_rule},
    {"pad_slots", Test_pad_slots},
        {"pad_backend", Test_pad_backend},
        {"rawmouse", Test_rawmouse},
        {"render_state", Test_render_state},
        {"render_blocks", Test_render_blocks},
        {"render_blocks_prefix", Test_render_blocks_prefix},
        {"fontcache", Test_fontcache},
        {"letters", Test_letters},
        {"zonemix", Test_zonemix},
        {"sdl_testpad", Test_sdl_testpad},
        {"orig_image", Test_orig_image},
        {"winmode", Test_winmode},
        {"settings", Test_settings},
        {"settings_reset", Test_settings_reset},
        {"iniwrite", Test_iniwrite},
        {"hud_style", Test_hud_style},
        {"promptfit", Test_promptfit},
        {"mprules_tag", Test_mprules_tag},
        {"tractorfail", Test_tractorfail},
        {"presets", Test_presets},
        {"options_rules", Test_options_rules},
        {"str", Test_str},
        {"universe", Test_universe},
        {"linebreak", Test_linebreak},
        {"stack_fit", Test_stack_fit},
        {"radio_rules", Test_radio_rules},
        {"chat_size", Test_chat_size},
        {"crashlog", Test_crashlog},
        {"uibtn_rules", Test_uibtn_rules},
        {"hudplaces", Test_hudplaces},
        {"name_lines", Test_name_lines},
        {"memstat", Test_memstat},
        {"choices_table", Test_choices_table},
        {"choices_view", Test_choices_view},
        {"rollkeys", Test_rollkeys},
        {"wgroups", Test_wgroups},
        {"stallwatch", Test_stallwatch},
        {"mission_live", Test_mission_live},
        {"dockqueue", Test_dockqueue},
        {"mission_live_goals", Test_mission_live_goals},
        {"mission_lock_trap", Test_mission_lock_trap},
        {"gameclock", Test_gameclock},
        {"attitude", Test_attitude},
        {"clock", Test_clock},
        {"clock_virtual", Test_clock_virtual},
        {"clock_equal", Test_clock_equal},
        {"clock_equal_sec", Test_clock_equal_sec},
        {"loader", Test_loader},
        {"log_channel", Test_log_channel},
        {"envblock", Test_envblock},
        {"render_copy", Test_render_copy},
        {"fuzz_readers", Test_fuzz_readers},
        {"modules_rules", Test_modules_rules},
        {"world_confine", Test_world_confine},
        {"world_diff", Test_world_diff},
        {"settings_bus", Test_settings_bus},
        {"ordnance", Test_ordnance},
        {"haptics", Test_haptics},
        {"haptics_engine", Test_haptics_engine},
        {"wave_synth", Test_wave_synth},
        {"jobs", Test_jobs},
        {"objective_kinds", Test_objective_kinds},
        {"situation_io", Test_situation_io},
        {"situation", Test_situation},
        {"situation_rules", Test_situation_rules},
        {"goalqueue", Test_goalqueue},
        {"situation_exec", Test_situation_exec},
        {"look", Test_look},
        {"city_hold", Test_city_hold},
        {"dock_skip", Test_dock_skip},
        {"focus", Test_focus},
        {"gunshare", Test_gunshare},
        {"lane_end", Test_lane_end},
        {"strafe", Test_strafe},
        {"invincible_floor", Test_invincible_floor},
        {"hud2_lint", Test_hud2_lint},
        {"hud2_sweep", Test_hud2_sweep},
        {"navmap_sweep", Test_navmap_sweep},
        {"navmap_sweep_notrun", Test_navmap_sweep_notrun},
        {"pages_sweep", Test_pages_sweep},
        {"hud2_sim", Test_hud2_sim},
        {"bench_situation", Test_bench_situation},
        {"bench_reach", Test_bench_reach},
        {"keycap_name", Test_keycap_name},
        {"holo_kit", Test_holo_kit},
        {"holo_fx", Test_holo_fx},
        {"h2_gamefill", Test_h2_gamefill},
        {"h2_model", Test_h2_model},
        {"h2_paint", Test_h2_paint},
        {"h2_items", Test_h2_items},
        {"h2_icons", Test_h2_icons},
        {"h2_ships", Test_h2_ships},
        {"h2_dockhand", Test_h2_dockhand},
        {"h2_docklayout", Test_h2_docklayout},
        {"h2_dockplace", Test_h2_dockplace},
        {"h2_menus", Test_h2_menus},
        {"h2_dockbasket", Test_h2_dockbasket},
        {"h2_frame", Test_h2_frame},
        {"h2_chat", Test_h2_chat},
        {"h2_comm", Test_h2_comm},
        {"h2_house", Test_h2_house},
        {"h2_standin", Test_h2_standin},
        {"h2_buttons", Test_h2_buttons},
        {"h2_shiphouse", Test_h2_shiphouse},
        {"h2_situation", Test_h2_situation},
        {"h2_hudlook", Test_h2_hudlook},
        {"h2_listbar", Test_h2_listbar},
        {"h2_lookfile", Test_h2_lookfile},
        {"h2_damage", Test_h2_damage},
        {"h2_arch", Test_h2_arch},
        {"h2_sense", Test_h2_sense},
        {"contextact", Test_contextact},
        {"h2_weapons", Test_h2_weapons},
        {"navhang", Test_navhang},
        {"talk_over", Test_talk_over},
        {"h2_load", Test_h2_load},
        {"navway", Test_navway},
        {"h2_travel", Test_h2_travel},
        {"h2_foot", Test_h2_foot},
        {"h2_typefaces", Test_h2_typefaces},
        {"hud2_kit_fonts", Test_hud2_kit_fonts},
        {"alefx", Test_alefx},
        {"reticle_look", Test_reticle_look},
        {"h2_pattern", Test_h2_pattern},
        {"hitlook", Test_hitlook},
        {"shipshape", Test_shipshape},
        {"dockcam", Test_dockcam},
        {"reticle_view", Test_reticle_view},
        {"reticle_reuse", Test_reticle_reuse},
        {"arch_dress", Test_arch_dress},
        {"motif_trace", Test_motif_trace},
        {"h2_sphere", Test_h2_sphere},
        {"h2_modelpics", Test_h2_modelpics},
        {"reticle_facts", Test_reticle_facts},
        {"threat_facts", Test_threat_facts},
        {"round_tables", Test_round_tables},
        {"workerguard", Test_workerguard},
        {"hud2_preset", Test_hud2_preset},
        {"hud2_layout", Test_hud2_layout},
        {"hud2_focus", Test_hud2_focus},
        {"spawn_charge", Test_spawn_charge},
        {"ash_ride", Test_ash_ride},
        {"hud2_notice", Test_hud2_notice},
        {"hud2_banner", Test_hud2_banner},
        {"infobody", Test_infobody},
        {"modelslot", Test_modelslot},
        {"npcicons", Test_npcicons},
        {"missionbox_rules", Test_missionbox_rules},
        {"tutorial", Test_tutorial},
        {"mapcells_keep", Test_mapcells_keep},
        {"palette", Test_palette},
        {"livesplit_rules", Test_livesplit_rules},
        {"livesplit_replay", Test_livesplit_replay},
        {"hud2_keep_ring", Test_hud2_keep_ring},
    };
    if (g_test.modesWalks > 0) // -modes <seed> <walks>: the mode model's walks alone
    {
        Test_modes();
        RemoveTree(g_test.temp);
        printf("modes: %d checks, %d failures\n", g_test.checks, g_test.failures);
        return g_test.failures ? 1 : 0;
    }
    const size_t count = sizeof(tests) / sizeof(tests[0]);
    if (!only.empty()) // -only <name>: that test alone, then the counts line a -jobs parent reads
    {
        const Test* t = std::find_if(tests, tests + count, [&](const Test& x) { return only == x.name; });
        if (t == tests + count)
        {
            printf("fltest -only: there is no test named %s\n", only.c_str());
            RemoveTree(g_test.temp);
            return 2;
        }
        t->fn();
        printf("%-20s %-8s %d checks\n", t->name, g_test.failures ? "FAIL" : (g_test.skipped ? "skipped" : "ok"), g_test.checks);
        printf("%s%d %d %d\n", kCountsTag, g_test.checks, g_test.failures, g_test.skipped);
        fflush(stdout);
        RemoveTree(g_test.temp);
        return g_test.failures ? 1 : 0;
    }
    if (jobs > 1)
    {
        const int code = RunJobs(tests, count, jobs, passArgs);
        RemoveTree(g_test.temp);
        printf("%u tests, %d checks, %d failures, %d skipped\n", static_cast<unsigned>(count), g_test.checks, g_test.failures, g_test.skipped);
        return code;
    }
    for (const Test& t : tests)
    {
        const int c0 = g_test.checks, f0 = g_test.failures, s0 = g_test.skipped;
        t.fn();
        printf("%-20s %-8s %d checks\n", t.name,
               g_test.failures > f0 ? "FAIL" : (g_test.skipped > s0 ? "skipped" : "ok"), g_test.checks - c0);
        // each line out now: piped stdout is block-buffered and a sanitizer's fatal stop never flushes it, so the last line
        // shown was up to 4 KB stale and named the wrong test (audit 206_: an ASan stop "at mprules_tag" was a later test)
        fflush(stdout);
    }
    RemoveTree(g_test.temp);
    printf("%u tests, %d checks, %d failures, %d skipped\n", static_cast<unsigned>(sizeof(tests) / sizeof(tests[0])),
           g_test.checks, g_test.failures, g_test.skipped);
    return g_test.failures ? 1 : 0;
}
