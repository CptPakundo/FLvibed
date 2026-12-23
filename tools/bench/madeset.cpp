// FLvibed design bench - the made set (madeset.h): `flbench made`. Each size is one session on one frame state, as the
// recorder's game ran it (madeset.h, the recorder's session): the live ship, then every case in turn, each frame run as the
// game's frame runs it (modules\hud\src\hud2.cpp Update, RenderUnderHud, ArchPass and Render, in that order) in frames --dt
// long; a case runs --period from its `hud2 sim` and its frames at --seconds less a frame and --seconds (by default the
// recorder's, madeset.h kRecordedDt / kRecordedAgeS / kRecordedPeriodS: f0 at the game's age) are written by the game's own
// recorder (hud2_record.cpp, linked unchanged:
// Command arms it, Host wraps the bench's clock as it wraps the game's, BeforeStep ... FrameDone where hud2.cpp calls
// them), as <case>_<W>x<H>_f0 / _f1 .flstate.json and .fldl.json in <root>build\bench\made\<set>\<WxH>\, with made.txt.
// The fonts and icons are the install's (kitlist Source::Install); the keyboard's keys its keymap (kbm_keys.h).
// Exit: 0 every case written; 1 bad arguments or a folder not made; 2 the install refused or no keymap; 5 a case's frame
// failed or the recorder did not write its two frames (named in made.txt and on stderr).
// Compiled inside bench.cpp (as situation.cpp is: a bench-only file, so build.cmd's list is not touched), with the game's
// recorder in it.
#include "madeset.h"

#include "../../modules/hud/src/hud2_record.cpp" // (the game's own, unchanged)
#include "fldl_write.h"
#include "game/flhash.h"
#include "game/ini.h"
#include "game/render.h"
#include "kitlist.h"
#include "replay.h"
#include "resdlls.h"
#include "ui/uiopt.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>

// ---------------------------------------------------------------- the game's recorder's other half, absent here
// hud2_record.cpp (linked whole, unchanged) also holds `hud2 bench passes`, the pass recorder, which reads core's immediate
// drawer (render.cpp: the game's device) and the options; the made set never arms it. Its four calls answered as a game
// with no device would: no listener kept, no screen, no font of a texture; the options their defaults.
namespace render
{
void SetPassListener(PassEndFn) {}
bool ScreenSize(int& w, int& h) { return w = h = 0, false; }
const Font* FontOfTexture(const void*) { return nullptr; }
std::string FontPrintOf(const Font&) { return std::string(); }
} // namespace render
namespace uiopt
{
UiOptions& Get()
{
    static UiOptions o;
    return o;
}
} // namespace uiopt

namespace madeset
{
namespace
{
// the bench's clocks (situation.cpp SitHost's: a game some way into a session, plus the run's time); the milliseconds in
// the system tick's steps as the game's host reads them (madeset.h TickMsOf), the seconds fine-grained (WallSec)
// (--tick virtual: the game's virtual clock's, bench_record.ps1 -VirtualFps: the tick moves with every frame, whole ms)
double g_t = 0;
bool g_tickVirtual = false;
unsigned long long TickNow() { return g_tickVirtual ? static_cast<unsigned long long>(std::llround(g_t * 1000.0)) : TickMsOf(g_t); }
u32 MadeTickMs() { return 1000000u + static_cast<u32>(TickNow()); }
unsigned long long MadeTickMs64() { return 1000000ull + TickNow(); }
double MadeSeconds() { return 1000.0 + g_t; }
bool MadeTyping() { return false; }
int MadeHovered() { return -1; }
hud2::FrameHost MadeHost()
{
    hud2::FrameHost h;
    h.tickMs = MadeTickMs, h.tickMs64 = MadeTickMs64, h.seconds = MadeSeconds, h.typing = MadeTyping, h.hotHovered = MadeHovered;
    return h;
}

std::string Arg(int argc, char** argv, const char* name, const char* def = "")
{
    for (int i = 2; i + 1 < argc; ++i)
        if (!strcmp(argv[i], name))
            return argv[i + 1];
    return def;
}
std::vector<std::string> Split(const std::string& s)
{
    std::vector<std::string> out;
    std::stringstream ss(s);
    for (std::string t; std::getline(ss, t, ',');)
        if (!t.empty())
            out.push_back(t);
    return out;
}
bool ReadText(const std::string& path, std::string& out)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[8192];
    out.clear();
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        out.append(buf, n);
    fclose(f);
    return true;
}
bool WriteText(const std::string& path, const std::string& text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") || !f)
        return false;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && ok;
}
bool MakeDirs(const std::string& folder)
{
    for (size_t at = folder.find_first_of("\\/", 3);; at = folder.find_first_of("\\/", at + 1))
    {
        CreateDirectoryA(folder.substr(0, at).c_str(), nullptr);
        if (at == std::string::npos)
            break;
    }
    const DWORD a = GetFileAttributesA(folder.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
// the records and lists a made run left in `folder` (its own files only: *.flstate.json / *.fldl.json)
void ClearMade(const std::string& folder)
{
    for (const char* pat : {"\\*.flstate.json", "\\*.fldl.json"})
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((folder + pat).c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do
            DeleteFileA((folder + "\\" + fd.cFileName).c_str());
        while (FindNextFileA(h, &fd));
        FindClose(h);
    }
}
std::string ExeFolder()
{
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/") + 1);
}
// The recorder stamps each record with FLvibed.build.txt beside the program (hud2_record.cpp BuildId; deploy.ps1 copies a
// build's build_info.txt there for a game): the bench's own build_info.txt (buildlock.ps1's stamp) copied the same way, so
// a made record names the build that made it ("unknown" without one).
void StampBuild()
{
    const std::string dir = ExeFolder();
    std::string info, had;
    if (!ReadText(dir + "build_info.txt", info))
        return;
    if (!ReadText(dir + "FLvibed.build.txt", had) || had != info)
        WriteText(dir + "FLvibed.build.txt", info);
}
std::string Recorder(const std::string& cmd)
{
    std::istringstream in(cmd);
    return hud2rec::Command(in, "made");
}
int StatusOf(const std::string& s, const char* key)
{
    const size_t at = s.find(std::string(" ") + key + "=");
    return at == std::string::npos ? -1 : atoi(s.c_str() + at + strlen(key) + 2);
}

// The live ship's loadout (madeset.h LiveLoadout) of the save `save` in the install: its [Player] equip / cargo / wg lines,
// the install's equipment (EXE\freelancer.ini [Data] equipment = files under DATA, every section with a nickname by its
// hash, flhash.cpp), the names from the resource DLLs (ids >> 16: 0 resources.dll, then [Resources] DLL = in order; as
// resdlls.h). False with the reason: the save or the equipment unread, no ship in the save.
bool ReadLiveLoadout(const std::string& install, const std::string& save, LiveLoadout& out, std::string& why)
{
    std::string text;
    if (!ReadText(save, text))
        return why = "the save " + save + " not read", false;
    LiveSave s;
    bool player = false, ship = false;
    std::istringstream lines(text);
    for (std::string l; std::getline(lines, l);)
    {
        l = str::Trim(l.substr(0, l.find(';')));
        if (!l.empty() && l[0] == '[')
        {
            player = _stricmp(l.c_str(), "[Player]") == 0;
            continue;
        }
        const size_t eq = l.find('=');
        if (!player || eq == std::string::npos)
            continue;
        const std::string key = str::Lower(str::Trim(l.substr(0, eq)));
        const std::vector<std::string> f = ini::Fields(l.substr(eq + 1));
        if (key == "ship_archetype")
            ship = true;
        else if (key == "equip" && f.size() >= 2)
            s.equip.push_back({static_cast<u32>(strtoul(f[0].c_str(), nullptr, 10)), f[1]});
        else if (key == "cargo" && f.size() >= 2)
            s.cargo.push_back({static_cast<u32>(strtoul(f[0].c_str(), nullptr, 10)), atoi(f[1].c_str())});
        else if (key == "wg" && f.size() >= 2)
            s.wg.push_back({atoi(f[0].c_str()), f[1]});
    }
    if (!ship)
        return why = "no ship_archetype in the save's [Player] (" + save + ")", false;
    const std::string exe = install + "\\EXE\\", data = install + "\\DATA\\";
    const std::vector<ini::Section> fl = ini::Read(exe + "freelancer.ini");
    benchres::Dlls dlls;
    dlls.Open(exe, fl);
    std::vector<std::string> files;
    for (const ini::Section& sec : fl)
        for (const auto& kv : sec.kv)
            if (sec.type == "data" && kv.first == "equipment")
                files.push_back(data + str::Trim(kv.second));
    std::unordered_map<u32, LiveEquip> eq;
    for (const std::string& file : files)
        for (const ini::Section& sec : ini::Read(file))
        {
            const std::string* nick = sec.Get("nickname");
            if (!nick)
                continue;
            LiveEquip e;
            e.type = sec.type;
            auto yes = [&](const char* k) {
                const std::string* v = sec.Get(k);
                return v && _stricmp(v->c_str(), "true") == 0;
            };
            if (const std::string* v = sec.Get("ids_name"))
                e.ids = static_cast<u32>(strtoul(v->c_str(), nullptr, 10));
            if (const std::string* v = sec.Get("projectile_archetype"))
                e.proj = flhash::CreateId(*v);
            const std::string* seeker = sec.Get("seeker");
            e.lock = seeker && _stricmp(seeker->c_str(), "LOCK") == 0;
            e.needsAmmo = yes("requires_ammo"), e.disruptor = yes("cruise_disruptor");
            eq.emplace(flhash::CreateId(*nick), e);
        }
    if (eq.empty() || !dlls.mods[0])
        return why = "no equipment or no resources.dll read in " + install, false;
    auto nameOf = [&](u32 arch) {
        const auto it = eq.find(arch);
        return it == eq.end() ? std::wstring() : dlls.Ids(it->second.ids);
    };
    out = BuildLive(s, eq, nameOf, 1); // (the current group: the frame's weapon_group 1, madeset.h MakeInputs)
    return true;
}

// The session of one size (madeset.h, "The recorder's session"): one frame state through the live ship's frames and every
// case of `order` in turn, the frames numbered and timed on from the session's start.
struct Session
{
    int W = 0, H = 0;
    double dt = kRecordedDt;
    const kbmkeys::Keys* keys = nullptr;
    const LiveLoadout* live = nullptr; // the live ship's loadout (madeset.h; null: not made)
    std::unique_ptr<hud2::FrameState> st = std::make_unique<hud2::FrameState>(); // (the game's at the DLL's load)
    long long frame = 0; // the session's frames so far
    bool started = false;
};

// `frames` frames of case `c` (LiveCase: the live ship) on the session's state; with `folder`, frames `recordAt` and the
// next recorded into it by the game's recorder (`hud2 bench record 2 <folder> <case>`). False with the reason.
bool RunFrames(Session& s, const Case& c, int frames, int recordAt, const std::string& folder, std::string& why)
{
    const int W = s.W, H = s.H;
    const double dt = s.dt;
    hud2::FrameState* st = s.st.get();
    const benchreplay::GamePrecision fpu;
    benchreplay::Unbind();
    hud2::PartsIn parts = benchsit::DefaultParts(H);
    std::vector<std::string> setLines;
    if (!benchreplay::ApplySet(Settings(c, W, H), static_cast<float>(H), parts, setLines, why))
        return false;
    auto in = std::make_unique<hud2::FrameIn>();
    auto draw = std::make_unique<hud2::DrawIn>();
    MakeInputs(c, W, H, parts, *in, *draw);
    if (!s.started)
        SessionStart(*s.keys, *in, *st), s.started = true;
    const hud2::FrameHost base = MadeHost();
    void* dev = kitlist::Device();
    kitlist::Take();
    // a pass done at this size before the first Step (Step measures on the last pass's screen)
    benchreplay::KitInputs(in->parts, true);
    if (!hud2kit::Begin(dev, W, H, hud2::KitTextPx(static_cast<float>(H), 1.0f)))
        return benchreplay::Unbind(), why = "the kit's Begin failed (no font)", false;
    hud2kit::End();
    kitlist::Take();

    std::string err;
    bool armed = false;
    auto fail = [&](const std::string& w) {
        if (armed)
            Recorder("0");
        benchreplay::Unbind();
        kitlist::Take();
        why = w;
        return false;
    };
    for (int k = 0; k < frames; ++k, ++s.frame)
    {
        g_t = static_cast<double>(s.frame) * dt;
        in->dt = s.frame ? static_cast<float>(dt) : 0.0f;
        if (k == recordAt && !folder.empty())
        {
            const std::string said = Recorder("2 \"" + folder + "\" " + c.name);
            if (said.rfind("bench record: the next", 0) != 0)
                return fail("the recorder refused: " + said);
            armed = true;
        }
        // ---- Update (hud2.cpp Update: the host wrapped while recording, StepStart, the debug state's fill, Step)
        const hud2::FrameHost host = hud2rec::On() ? hud2rec::Host(base) : base;
        hud2::StartOut so;
        const hud2::Phase phase = hud2::StepStart(host, *in, *st, so);
        if (phase != hud2::Phase::Live)
            continue;
        // (StepStart ran in the core library, whose preset table is its own copy: the model's pointer into it is not one
        // the record's writer can name (preset_data -1, which no reader takes); derived again here as a variant's is)
        benchreplay::DerivePreset(*in, st->m);
        FillFrame(c, *s.keys, g_t, static_cast<u32>(s.frame) + 1, W, H, *in, *st, s.live);
        hud2::StepOut out;
        if (hud2rec::On())
        {
            hud2rec::BeforeStep(*in, *st, phase, so);
            hud2rec::Tape(hud2rec::Half::Step);
            hud2::Step(host, *in, *st, out);
            hud2rec::AfterStep(out);
        }
        else
            hud2::Step(host, *in, *st, out);
        // ---- RenderUnderHud: the views' backings where Step wants them (the 3D views themselves the game's)
        const bool back[2] = {st->viewBack[0].on, st->viewBack[1].on};
        if (back[0] || back[1])
        {
            if (!hud2kit::Begin(dev, W, H, hud2::KitTextPx(st->L.H, st->L.k)))
                return fail("the kit's Begin failed for the under pass");
            hud2::DrawUnder(*st, back);
            if (hud2rec::On())
                hud2rec::Under(true, W, H, hud2kit::TextPx(), back, *st);
            hud2kit::End();
            kitlist::Take();
        }
        else if (hud2rec::On())
            hud2rec::Under(false, 0, 0, 0, back, *st);
        // ---- Render: the relayout on a size change, the arch's own pass (ArchPass), then HUD 2's
        const hud2::FrameHost rhost = hud2rec::On() ? hud2rec::Host(base) : base;
        draw->combat = in->combat;
        if (static_cast<int>(st->L.W) != W || static_cast<int>(st->L.H) != H)
            hud2::Relayout(rhost, draw->parts, in->subs, static_cast<float>(W), static_cast<float>(H), draw->combat, *st);
        const int px = hud2::KitTextPx(st->L.H, st->L.k);
        {
            // (hud_arch 1: built at the bench's clock with no ship's looks - the plain bands; its texts in its own pass)
            auto archOut = std::make_unique<reticleview::Out>();
            const double now = draw->parts.opt.hudArch == 1 ? MadeSeconds() : -1;
            if (hud2::ArchWanted(in->reticle, *draw, *st, W, H, now, *archOut))
            {
                benchreplay::KitInputs(draw->parts, true);
                if (!hud2kit::Begin(dev, W, H, px))
                    return fail("the kit's Begin failed for the arch's pass");
                hud2kit::SetAlpha(1), hud2kit::SetOffset(0, 0);
                hud2::ArchBuild(in->reticle, nullptr, *draw, *st, W, H, now, *archOut);
                if (archOut->drawn)
                    for (const reticleview::Text& t : archOut->list.texts)
                        if (t.r > 0)
                            hud2kit::TextArc(t.x, t.y, t.r, t.angle, t.s, t.size, t.argb, t.align, t.track);
                        else
                            hud2kit::Text(t.x, t.y, t.s, t.size, t.argb, t.align, t.track);
                hud2kit::End();
                kitlist::Take();
            }
        }
        benchreplay::KitInputs(draw->parts, true);
        if (!hud2kit::Begin(dev, W, H, px))
            return fail("the kit's Begin failed at frame " + std::to_string(k));
        const bool rec = hud2rec::On();
        if (rec)
        {
            hud2rec::BeforeDraw(*draw, *st, W, H, px, hud2kit::TextPx(), true);
            hud2rec::LookPrint(""); // (no ship's looks: the arch drew plain)
            hud2rec::Tape(hud2rec::Half::Draw);
        }
        hud2::Draw(rhost, *draw, *st);
        if (rec)
            hud2rec::Tape(hud2rec::Half::None);
        hud2kit::Mark("comm.end"); // (the game's comm caption before it: the host's, a hole)
        if (rec)
            hud2rec::BeforeEnd();
        hud2kit::End();
        kitlist::Take();
        if (rec)
            hud2rec::FrameDone();
    }
    benchreplay::Unbind();
    if (!armed)
        return true;
    const std::string status = Recorder("");
    if (StatusOf(status, "written") != 2 || StatusOf(status, "failed") != 0 || StatusOf(status, "skipped") != 0 || StatusOf(status, "left") != 0)
    {
        Recorder("0");
        return why = "the recorder did not write the two frames: " + status, false;
    }
    return true;
}
} // namespace

int Main(int argc, char** argv, const std::string& root)
{
    const std::string install = Arg(argc, argv, "--install"), set = Arg(argc, argv, "--set", "hud2");
    const std::string rootArg = Arg(argc, argv, "--root"), sizesArg = Arg(argc, argv, "--sizes", "1280x800,3840x2160");
    const std::string casesArg = Arg(argc, argv, "--cases"), variantsArg = Arg(argc, argv, "--variants", "all");
    // (the recordings' save: the live ship's loadout, madeset.h LiveLoadout; by default the one bench_record.ps1 raises into the
    // still sky, the install's SAVE\Accts\SinglePlayer\SaveC706.fl - its pos line the only one raised, never read here -
    // so every made set takes the same ship; a save not read fails the run, --save none makes no loadout)
    std::string saveArg = Arg(argc, argv, "--save");
    if (saveArg.empty() && !install.empty())
        saveArg = install + "\\SAVE\\Accts\\SinglePlayer\\SaveC706.fl";
    else if (saveArg == "none")
        saveArg.clear();
    // (the session's frame, a case's age at its record and its period by default the recorder's, madeset.h kRecordedDt /
    // kRecordedAgeS / kRecordedPeriodS: f0 at the game's age, f1 a frame after it; --seconds the age of f1)
    const std::string dtArg = Arg(argc, argv, "--dt"), secondsArg = Arg(argc, argv, "--seconds"), periodArg = Arg(argc, argv, "--period");
    const double dt = dtArg.empty() ? kRecordedDt : atof(dtArg.c_str());
    const double seconds = secondsArg.empty() ? kRecordedAgeS + dt : atof(secondsArg.c_str());
    const double period = periodArg.empty() ? kRecordedPeriodS : atof(periodArg.c_str());
    // (the live ship before the first case and between the forms, by default the recorder's, madeset.h kRecordedLiveS /
    // kRecordedGapS; an agreement run's own from record_check.py clocks: the gap is where the panels' eases latch, U12e)
    const std::string liveArg = Arg(argc, argv, "--live"), gapArg = Arg(argc, argv, "--gap");
    const double liveS = liveArg.empty() ? kRecordedLiveS : atof(liveArg.c_str()), gapS = gapArg.empty() ? kRecordedGapS : atof(gapArg.c_str());
    // (the clock the host's tick reads: the system tick's 1/64 s steps, a player's game; or the virtual clock's, a recording made
    // with bench_record.ps1 -VirtualFps)
    const std::string tickArg = Arg(argc, argv, "--tick", "system");
    g_tickVirtual = tickArg == "virtual";
    std::string base = rootArg.empty() ? root : rootArg;
    if (!base.empty() && base.back() != '\\' && base.back() != '/')
        base += "\\";
    // the session's variants (bench_record.ps1 -Variants): all, none or a list
    std::vector<std::string> variants;
    bool variantsOk = true;
    if (variantsArg == "all")
        for (const Variant& v : kVariants)
            variants.push_back(v.name);
    else if (variantsArg != "none")
        for (const std::string& v : Split(variantsArg))
            variantsOk = variantsOk && VariantOf(v), variants.push_back(v);
    const int recordAt = static_cast<int>(std::lround(seconds / dt)) - 1, caseFrames = static_cast<int>(std::lround(period / dt));
    if (install.empty() || base.empty() || set.empty() || set.find_first_of("\\/:. ") != std::string::npos || !(seconds >= 0.1 && seconds <= 60) ||
        !(dt >= 0.001 && dt <= 0.1) || !(period <= 60) || recordAt < 0 || recordAt + 2 > caseFrames || !variantsOk ||
        !(liveS >= dt && liveS <= 60) || !(gapS >= dt && gapS <= 60) ||
        (tickArg != "system" && tickArg != "virtual"))
        return fprintf(stderr, "usage: flbench made --install <game folder> [--set <name>] [--sizes WxH,..] [--cases <case>,..] "
                               "[--variants all|none|arch,scale80,scale130,groups2] [--save <the recordings' save>|none] [--seconds 0.1..60] [--period <s, longer than "
                               "--seconds>] [--dt 0.001..0.1] [--live <s>] [--gap <s>] [--tick system|virtual] [--root <FLvibed folder>]\n"),
               1;
    const std::vector<std::string> order = Cases(&variants);
    std::vector<std::pair<int, int>> sizes;
    for (const std::string& s : Split(sizesArg))
    {
        int W = 0, H = 0;
        if (sscanf_s(s.c_str(), "%dx%d", &W, &H) != 2 || W < 100 || H < 100 || W > 16384 || H > 16384)
            return fprintf(stderr, "flbench made: --sizes WxH,.. (100..16384 a side), not '%s'\n", s.c_str()), 1;
        sizes.push_back({W, H});
    }
    std::vector<Case> cases;
    for (const std::string& n : casesArg.empty() ? order : Split(casesArg))
    {
        Case c;
        if (!ParseCase(n, c) || std::find(order.begin(), order.end(), n) == order.end())
            return fprintf(stderr, "flbench made: '%s' is not a case of the session (<pad|kbm>_<sim>[_<one of --variants>])\n", n.c_str()), 1;
        cases.push_back(c);
    }
    kbmkeys::Keys keys;
    std::string keymap, userKeys;
    const std::string keymapFile = install + "\\DATA\\INTERFACE\\keymap.ini", userFile = install + "\\SAVE\\UserKeyMap.ini";
    const bool user = ReadText(userFile, userKeys); // (HD Edition's: the player's own keys, in the install)
    if (!ReadText(keymapFile, keymap) || !kbmkeys::Parse(keymap, keys, userKeys))
        return fprintf(stderr, "flbench made: no keymap in the install (%s): the keyboard's keys are read from it\n", keymapFile.c_str()), 2;
    std::string why;
    const std::wstring wi(install.begin(), install.end());
    if (kitlist::Open(kitlist::Source::Install, wi, why))
        return fprintf(stderr, "flbench made: the install refused: %s\n", why.c_str()), 2;
    LiveLoadout live;
    if (!saveArg.empty() && !ReadLiveLoadout(install, saveArg, live, why))
        return fprintf(stderr, "flbench made: the live ship's loadout: %s (the recordings' save: --save <file>, or --save none)\n", why.c_str()), 2;
    StampBuild();
    const std::string build = hud2rec::BuildId();
    const std::string top = base + "build\\bench\\made\\" + set;
    std::string report = "flbench made: set " + set + ", build " + build + ", install " + install + "\n" +
                         "  keymap: " + keymapFile + " (" + std::to_string(keys.commands) + " commands), " +
                         (user ? userFile + " over it (" + std::to_string(keys.overridden) + " commands)" : "no " + userFile) + "; " +
                         std::to_string(keys.of.size()) + " with a key named; the autopilot key " +
                         std::string(keys.autopilot.begin(), keys.autopilot.end()) + "\n" +
                         "  each size one session on one frame state, as bench_record.ps1 runs it (madeset.h, the recorder's "
                         "session): the live ship " + std::to_string(std::lround(liveS * 1000)) + " ms, then " +
                         std::to_string(order.size()) + " cases (variants: " + variantsArg + ") each " +
                         std::to_string(caseFrames) + " frames of " + std::to_string(std::lround(dt * 1e4) / 10.0).substr(0, 4) +
                         " ms from its `hud2 sim`, recorded by the game's recorder (hud2_record.cpp) at its frames " +
                         std::to_string(recordAt) + " and " + std::to_string(recordAt + 1) + ", the live ship " +
                         std::to_string(std::lround(gapS * 1000)) + " ms between the forms" +
                         (dtArg.empty() && secondsArg.empty() && periodArg.empty() && liveArg.empty() && gapArg.empty()
                              ? " (made by data: the recorder's frame, age and period, madeset.h kRecordedDt / kRecordedAgeS / kRecordedPeriodS)"
                              : "") +
                         "\n  not made (flbench agree names them per state): a changed autopilot_key, the ship's reads "
                         "(no ship: no looks, archetypes or counts; the live ship's frames hold the model the case before left but "
                         "the loadout), the live model's reads beyond the debug state's fill, the clocks' answers (the bench's), the "
                         "game's 3D views\n" +
                         "  the live ship's loadout: " +
                         (live.ok ? "from " + saveArg + " and the install's equipment (madeset.h LiveLoadout: " + std::to_string(live.nGroups) +
                                        " group rows, " + (live.torpedo.empty() ? "no" : "a") + " torpedo row, " +
                                        (live.launcher.empty() ? "no" : "a") + " launcher row)"
                                  : std::string("NOT MADE (--save none)")) +
                         "\n";
    report += std::string("  the host's tick: ") +
              (g_tickVirtual ? "the virtual clock's, a whole ms each frame (--tick virtual: bench_record.ps1 -VirtualFps)\n"
                             : "the system tick's 1/64 s steps (madeset.h TickMsOf)\n");
    int failed = 0, written = 0;
    const int liveFrames = static_cast<int>(std::lround(liveS / dt)), gapFrames = static_cast<int>(std::lround(gapS / dt));
    for (const auto& wh : sizes)
    {
        const std::string folder = top + "\\" + std::to_string(wh.first) + "x" + std::to_string(wh.second);
        if (!MakeDirs(folder))
            return fprintf(stderr, "flbench made: cannot make %s\n", folder.c_str()), 1;
        if (casesArg.empty())
            ClearMade(folder); // (the whole set made again: no case of an older set left beside it)
        // the size's session: the live ship, then every case in the recorder's order (the forms' change: the live ship
        // between), on one frame state; those asked written
        Session s;
        s.W = wh.first, s.H = wh.second, s.dt = dt, s.keys = &keys, s.live = live.ok ? &live : nullptr;
        auto failedAt = [&](const std::string& name) {
            ++failed;
            report += "  FAILED " + name + " " + std::to_string(wh.first) + "x" + std::to_string(wh.second) + ": " + why + "\n";
            fprintf(stderr, "flbench made: %s %dx%d: %s\n", name.c_str(), wh.first, wh.second, why.c_str());
        };
        if (!RunFrames(s, LiveCase(true), liveFrames, -1, std::string(), why))
            failedAt("the live ship before the first case");
        bool kbmWas = false;
        for (const std::string& n : order)
        {
            Case c;
            ParseCase(n, c);
            if (c.kbm != kbmWas) // (`hud2 sim off`, the form changed, `hud2 on`)
            {
                SimSwitch(*s.st, ""), LiveModel(s.st->m);
                if (!RunFrames(s, LiveCase(c.kbm), gapFrames, -1, std::string(), why))
                    failedAt("the live ship between the forms");
                kbmWas = c.kbm;
            }
            SimSwitch(*s.st, c.sim), LiveModel(s.st->m);
            const bool asked = std::any_of(cases.begin(), cases.end(), [&](const Case& a) { return a.name == n; });
            if (!RunFrames(s, c, caseFrames, asked ? recordAt : -1, asked ? folder : std::string(), why))
            {
                failedAt(c.name);
                continue;
            }
            written += asked;
        }
    }
    report += "made: " + std::to_string(written) + " of " + std::to_string(cases.size() * sizes.size()) + " states (" +
              std::to_string(written * 2) + " records) in " + top + (failed ? ", " + std::to_string(failed) + " FAILED" : "") + "\n";
    if (!WriteText(top + "\\made.txt", report))
        return fprintf(stderr, "flbench made: cannot write %s\\made.txt\n", top.c_str()), 1;
    printf("%s", report.c_str());
    return failed ? 5 : 0;
}
} // namespace madeset
