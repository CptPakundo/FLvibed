// flbench world: route 1's world (plan 3 unit R1-2, variant A; the maintainer, 5 Dec 2026: "This is route 1: The bench makes full use
// of an existing game install."). The install's own Freelancer.exe with the checkout's release build, hidden, silent, held between
// frames and stepped by this program (core\host\engine.cpp, the silent engine), its render switchable off (no draws, clears,
// presents), its writes in its own folder. The ONE start path is tools\bench\engine\world.ps1, run by this program (the no-games check,
// purpose route1_world, admits it only so); every world is in this program's job and ends with it (the engine also ends itself when
// its FLVIBED_ENGINE_PARENT, this process, ends).
//
//   flbench world <script file | -> [--instance <n>]       runs the verbs, one a line ('#' a comment); prints each result
//
// Verbs (k: a world's number, its name w<instance>_<k>; "a-b" a range; "all" every started world):
//   make <N> [dev] [install=<n> first=<k>]  deploy the release build (dev: the dev build, its logic reloadable) to the instance
//                                (no start), make or refresh worlds k..k+N-1 (first= not given: 0..) from a prepared install: hde08
//                                (HD Edition 0.8, the default), hde_upstream, vanilla11, instance = the instance's own (world.ps1 -Install)
//   start <k|a-b> [render=0|1] [device=real] [sound=1] [size=<w>x<h>] [early=0] [testmod=1] [picks=<choice>:<value>,..|-]
//                                (testmod=1: the test DLL loaded too, a window as another mod makes one: tools\test\mptest\flmptest_window.h;
//                                `read <k> modwindows` says what FLvibed sees; early=0: FLvibed.dll last in the world's dacom.ini alone, not first too: core\host\early.h; picks:
//                                HD Edition's choices as a player picked them, core\game\choices\rows.h; not given: as the world has them)
//                                start them in parallel, wait for each main menu (render 0, the default: nothing drawn, on the
//                                null Direct3D 8 device, core\host\nulldev.cpp, unless device=real; the sound libraries not loaded
//                                unless sound=1; size: the world's display size, its SAVE\PerfOptions.ini written before the start)
//   park <k|a-b|all> <save>      load the save (unheld: the load screen has its own loop), the room ready, held; from the main
//                                menu, or parked again from in-game (the pool: no restart)
//   settle <k|all> [max frames]  step until quiet at rest (FLvibed's own workers done): before a rewind compare
//   cpuwatch <k> <frames>        a step with each thread's CPU looked at from outside (by start address)
//   hold <k> | run <k>           the engine's hold on / off
//   step <k|all> <n>             n frames on each (in parallel); per world the wall time and frames/s, all: the sum
//   read <k> <command...>        one debug command (FLvibed's controller channel); its reply
//   subs <k> <command...>        one debug command on the subtitles' channel (modules\subtitles\README.md "Debug commands": say, layout,
//                                pages, shown, set ...); its reply. A world has no sound, and a line starts only with its sound: `say <id>`
//                                shows a line as if it played (display::Show), `soundstart <id>` enters a Neural Net line where the game's
//                                Neural Net player does (its sound start: OnSoundStart; "dropped (<why>)" when it does not show it)
//   press <k> <button> [frames]  the virtual pad: held for frames (default 2), then 2 frames released (LT, RT, RsUp, RsDown too)
//   pad <k> <button>[+<button>...]|none [ls=<x>,<y>] [rs=<x>,<y>]   ... down and left down while the next verbs step, the sticks
//                                (-1..1) held with them: `press` lets go within itself, so no picture or clip could show a
//                                hold as it fills (HUD 2's purchases) or a ship flown through turns and shots
//   until <k> <max> <regex> <command...>   step 1 frame until the command's reply matches (fails past max frames)
//   render <k|all> on|off        the render switch
//   live <k> <save> [WxH]        the game at the save with HUD 2 drawn by the game (dev build, render on, real device, sized; HUD 2
//                                selected and its renderer on): the design pictures' world (the live frame, below)
//   hud <k|all> <command...>|list  a HUD 2 setting or test verb (e.g. hud2 core fail middle), kept and sent again after each reload
//   hot <k|all>                  the logic built from its changed sources (buildlock implquick) and reloaded in the world
//   frame <k> [cockpit|third] <out.png>   the next frame as the game drew it, the sources looked at first (a newer logic source: `hot`;
//                                a newer host source: refused); <out.png>.txt says what it shows
//   film <k> <out.mp4> [<W>x<H>] [every=<n> from=<i>]   a film of world k from its next step on (film.h: 60 a second of game time by
//                                `fixeddt`, piped into ffmpeg, no picture file; scaled to WxH when given): every verb that steps it here
//                                is in it (not a `drive` or `net`, a program of its own; not a load's frames: they are not steps). every:
//                                only the i-th (from 0) of each n steps: two views drawn in turn are two films of one flight, at once.
//                                Started render=1 device=real. `film <k> stop`: all its films finished, what was made told
//   clip <k> <frames> [cockpit|third] <out.mp4>   frames in a row in one film, checked as `frame`; a folder in its place: a PNG a frame
//   shot <k> <out.png>           the next frame drawn, its back buffer read back as PNG (engine shot; started render=1 device=real;
//                                after it the world's `engine size` is refused: a readback breaks later Resets on HDE's dxwrapper)
//   plate <k> on|off             the game's interface and FLvibed's draws left out (engine plate): a check of what the scene alone
//                                is (which draws are the interface's), never a design picture's base
//   clock <label>                wall time since the last clock (a measure's start: `clock -`)
//   pagecheck <k>                a docked page check from a parked world: the ship dealer opened from the room and its tree read
//   buy <k>                      the dealer's own refusal at net - 1 (classic window, hud_style 0) and the purchase at the net
//   drive <k> <rows> <out>       the press drive's rows (tools\bench\engine\press_drive.ps1 -World: the game nets' rows it carries,
//                                e.g. rs = state_fixes -Row rs; log,news,gap,final,jettison,icons = pad_moves), its run.log and
//                                rows.tsv in <out>; the world held again after; exit 1 or 6 (cannot judge) fail the verb
//   net <k> <net>[@<w>x<h>,...] <out>   a game net's OWN script on the world: the gate's command (tools\test\nets_reach.psd1 Nets,
//                                or WorldNets: a world's alone; {I} = the world), run by tools\test\harness\world_net.ps1 under the harness's world mode (tools\test\
//                                harness\flworld.ps1: the world's frames are the net's clock, its sizes set with the game's SetupScreen);
//                                @sizes: only those; #rows: only those (its -Row); its folder <out>\<net>_<world>; the net's cold starts (another module set,
//                                start values, a size at the main menu) are started here at its request (Restart)
//   nets <k>:<net>[+<net>...] ... <out>   each world's nets in turn, the worlds at once (the pool)
//   check <k>                    the world's writes (world.ps1 -Op check)
//   load                         the machine's load: other cores' busy share over 1 s, Freelancer.exe processes, memory
//   mem <k|all>                  the world's private memory and working set
//   stop <k|all>                 end the world; then every font file the world loaded is checked free (a HELD one fails)
// The rewind (TEST ONLY; core\host\rewind.cpp) is the engine's: `read <k> engine snap | restore | hash ref | hash cmp | rewind`.
//   e1 <render 0|1> <out folder> the E1 docked walk (e1_walk.ps1) on the instance through world.ps1
// Exit 0 every verb passed, 1 a verb failed (the rest still run unless it was a start), 7 the start refused (the no-games mode).
//
//   flbench scene --save <name> [--frames <n>] [--size WxH]... [--view cockpit|third|both] [--hud "<command>"]... [--clip <frames>]
//                 [--out <folder>] [--instance <n>]
// The game's own frames at a save with HUD 2 of THIS checkout drawn by the game in them (the maintainer, 9 Dec 2026: "always render out
// the HUD at its latest form"; of the plate with HUD 2 pasted over it: "This is still 'take old picture, edit it and paste new stuff
// on top' territory"): per size one dev world (`live`), the --hud settings, n frames stepped (120), per view the camera by the game's own
// command and the frame read (`frame`; --clip: that many in a row). Nothing is composited. Writes into --out (default
// <classic\install.h ScratchRoot>\scenes\<stamp>_<save>\): scene_<save>_<view>_<WxH>.png and its .txt, clip_*.mp4. Exit 0 every frame made, 1 one
// failed (the others still made), 7 refused (the no-games mode). A frame is read in Present before it is handed on: before ReShade.
// Places are saves only (SaveG004 a fight, SaveC702 free flight, SaveC701 docked).
#include "backdrop_gate.h"

#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <regex>
#include <thread>

// the two modules' channel blocks, each in a namespace of its own (both name their block ShmBlock): kControllerChan and
// kSubtitlesChan below are checked against them at compile time, so a block's layout cannot move without this program
#include "common.h"
namespace ctlshm
{
#include "../../modules/controller/src/shm.h"
}
namespace subshm
{
#include "../../modules/subtitles/src/shm.h"
}

namespace benchworld
{
static double Now()
{
    static LARGE_INTEGER f = {};
    if (!f.QuadPart)
        QueryPerformanceFrequency(&f);
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) / static_cast<double>(f.QuadPart);
}

// ---------------------------------------------------------------- one world's channel (engine_client.cs's twin; modules\controller\src\shm.h)
constexpr uint32_t kPadLt = 0x10000, kPadRt = 0x20000, kPadRsUp = 0x40000, kPadRsDown = 0x80000; // (Chan::Pad, over XInput's own bits)
// a module's debug channel as its block lays it out: the controller's (modules\controller\src\shm.h, the world's driver) or the
// subtitles' (modules\subtitles\src\shm.h ShmBlock: magic, version, heartbeat, cmdSeq, cmdAck, cmd[1024], reply[60 K]; `subs`)
struct ChanLayout
{
    const char* base;  // the mapping's name before "_<world>"
    uint32_t magic;    // its first word
    int seq, ack, cmd, reply;
};
constexpr ChanLayout kControllerChan{"FLControllerShm", 0x54434C46, 40, 44, 48, 1072};
constexpr ChanLayout kSubtitlesChan{"FLSubtitlesShm", 0x42534C46, 12, 16, 20, 1044};
template <class B> constexpr bool LaidOut(const ChanLayout& l, uint32_t magic)
{
    return l.magic == magic && l.seq == static_cast<int>(offsetof(B, cmdSeq)) && l.ack == static_cast<int>(offsetof(B, cmdAck)) &&
           l.cmd == static_cast<int>(offsetof(B, cmd)) && l.reply == static_cast<int>(offsetof(B, reply));
}
static_assert(LaidOut<ctlshm::ShmBlock>(kControllerChan, ctlshm::kShmMagic), "kControllerChan: modules\\controller\\src\\shm.h's block");
static_assert(LaidOut<subshm::ShmBlock>(kSubtitlesChan, subshm::kShmMagic), "kSubtitlesChan: modules\\subtitles\\src\\shm.h's block");
struct Chan
{
    ChanLayout lay = kControllerChan;
    HANDLE map = nullptr, mx = nullptr, wake = nullptr, idle = nullptr, proc = nullptr;
    volatile uint8_t* v = nullptr;
    DWORD pid = 0;
    unsigned stepped = 0, target = 0;
    int commands = 0;

    ~Chan() { Close(); }
    void Close()
    {
        if (v)
            UnmapViewOfFile(const_cast<uint8_t*>(v)), v = nullptr;
        for (HANDLE* h : {&map, &mx, &wake, &idle, &proc})
            if (*h)
                CloseHandle(*h), *h = nullptr;
    }
    bool Alive() const { return proc && WaitForSingleObject(proc, 0) == WAIT_TIMEOUT; }
    std::string Exit() const
    {
        DWORD c = 0;
        GetExitCodeProcess(proc, &c);
        char b[64];
        sprintf_s(b, "the world exited (code 0x%08lX)", c);
        return b;
    }
    // the channel, once the DLL made it ("" = open)
    std::string Open(const std::string& name, DWORD p, const ChanLayout& layout = kControllerChan)
    {
        Close();
        lay = layout;
        pid = p;
        proc = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, p);
        if (!proc)
            return "no such process";
        const std::string chan = std::string("Local\\") + lay.base + "_" + name;
        map = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, chan.c_str());
        if (!map)
            return "no channel yet";
        v = static_cast<volatile uint8_t*>(MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, 0));
        if (!v || *reinterpret_cast<volatile uint32_t*>(v) != lay.magic)
            return Close(), "the channel's magic is wrong";
        mx = CreateMutexA(nullptr, FALSE, (std::string("Local\\FLvibedCmd_") + lay.base + "_" + name).c_str());
        char b[64];
        sprintf_s(b, "Local\\FLvibedEngineWake_%lu", p);
        wake = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, b);
        sprintf_s(b, "Local\\FLvibedEngineIdle_%lu", p);
        idle = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, b);
        if (!mx || !wake || !idle)
            return Close(), "no engine events (not a silent engine?)";
        return "";
    }
    uint32_t U32(int o) const { return *reinterpret_cast<volatile uint32_t*>(v + o); }
    void Set32(int o, uint32_t x) { *reinterpret_cast<volatile uint32_t*>(v + o) = x; }
    // one command and its reply; throws on no answer in timeoutMs (never a silent wait)
    std::string Send(const std::string& cmd, int timeoutMs = 10000)
    {
        const double t0 = Now();
        const DWORD w = WaitForSingleObject(mx, timeoutMs + 1000);
        if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED)
            throw std::runtime_error("the channel's mutex not free for '" + cmd + "'");
        struct Rel
        {
            HANDLE m;
            ~Rel() { ReleaseMutex(m); }
        } rel{mx};
        const size_t n = std::min<size_t>(cmd.size(), 1022);
        for (size_t i = 0; i < n; ++i)
            v[lay.cmd + i] = static_cast<uint8_t>(cmd[i]);
        v[lay.cmd + n] = 0;
        const uint32_t seq = U32(lay.seq) + 1;
        MemoryBarrier();
        Set32(lay.seq, seq);
        SetEvent(wake);
        for (int spins = 0; U32(lay.ack) != seq; ++spins)
        {
            if ((Now() - t0) * 1000 > timeoutMs)
            {
                if (!Alive())
                    throw std::runtime_error(Exit());
                throw std::runtime_error("no answer to '" + cmd + "' in " + std::to_string(timeoutMs) + " ms");
            }
            // the held engine answers in microseconds (the bench's wake event): spin the first 20 ms (a Sleep(1) costs a timer
            // tick, ~15 ms: the first page check spent 8 s on it), then a look each millisecond
            if ((Now() - t0) < 0.020)
            {
                if (spins & 15)
                    YieldProcessor();
                else
                    SwitchToThread();
            }
            else
            {
                Sleep(1);
                if ((spins & 63) == 0)
                {
                    if (!Alive())
                        throw std::runtime_error(Exit());
                    SetEvent(wake);
                }
            }
        }
        MemoryBarrier();
        std::string r;
        for (int i = 0; i < 61440 && v[lay.reply + i]; ++i)
            r += static_cast<char>(v[lay.reply + i]);
        ++commands;
        return r;
    }
    static unsigned Field(const std::string& s, const char* key)
    {
        const std::string k = std::string(key) + "=";
        const size_t p = s.find(" " + k);
        if (p == std::string::npos)
            throw std::runtime_error(std::string("no ") + key + "= in '" + s + "'");
        return static_cast<unsigned>(strtoul(s.c_str() + p + 1 + k.size(), nullptr, 10));
    }
    // (the idle event, or the world's end, waited for up to 2 s between two `engine rest` looks: a step of many frames then gets no
    // command while it runs - each command is served inside a frame and allocates there, which a rewind's comparison would see)
    void WaitIdle(int ms)
    {
        HANDLE hs[2] = {idle, proc};
        WaitForMultipleObjects(proc ? 2 : 1, hs, FALSE, static_cast<DWORD>(ms));
    }
    void WaitRest(unsigned tgt, int timeoutMs, bool waitFirst)
    {
        const double t0 = Now();
        if (waitFirst)
            WaitIdle(std::min(timeoutMs, 2000));
        for (;;)
        {
            const std::string r = Send("engine rest", timeoutMs);
            if (r.rfind("rest ", 0) != 0)
                throw std::runtime_error("engine rest: " + r);
            stepped = Field(r, "stepped");
            if (Field(r, "held") == 1 && Field(r, "idle") == 1 && stepped >= tgt)
                return;
            if (!Alive())
                throw std::runtime_error(Exit());
            if ((Now() - t0) * 1000 > timeoutMs)
                throw std::runtime_error("the world did not come to rest in " + std::to_string(timeoutMs) + " ms (" + r + ")");
            WaitIdle(2000);
        }
    }
    void Hold(int timeoutMs = 60000)
    {
        const std::string r = Send("engine hold", timeoutMs);
        if (r.rfind("engine: held", 0) != 0)
            throw std::runtime_error("engine hold: " + r);
        WaitRest(0, timeoutMs, false);
    }
    std::function<void(int)> tape; // (a film of this world, `film`: every step goes through it, which steps by StepBare)
    void Step(int n, int timeoutMs = 600000)
    {
        if (tape)
            tape(n);
        else
            StepBare(n, timeoutMs);
    }
    void StepBare(int n, int timeoutMs = 600000)
    {
        ResetEvent(idle);
        const std::string r = Send("engine step " + std::to_string(n), timeoutMs);
        if (r.rfind("engine: ", 0) != 0)
            throw std::runtime_error("engine step: " + r);
        target = Field(r, "target");
        WaitRest(target, timeoutMs, true);
    }
    // (`mask`: XInput's buttons; over them kPadLt, kPadRt whole, the right stick whole up or down)
    void Pad(uint32_t mask)
    {
        Set32(16, mask & 0xFFFF);
        for (int o = 20; o <= 36; o += 4)
            Set32(o, 0);
        Set32(20, (mask & kPadLt ? 0xFFu : 0u) | (mask & kPadRt ? 0xFF00u : 0u));
        Set32(36, mask & kPadRsUp ? 32767u : mask & kPadRsDown ? static_cast<uint32_t>(-32767) : 0u);
        Set32(12, mask ? 1u : 0u);
    }
    // (beside Pad's buttons: both sticks, left x, y, right x, y, -1..1)
    void Sticks(const float (&v)[4])
    {
        bool any = false;
        for (int i = 0; i < 4; ++i)
            if (v[i] != 0)
                Set32(24 + 4 * i, static_cast<uint32_t>(static_cast<int>(32767 * std::max(-1.0f, std::min(1.0f, v[i]))))), any = true;
        if (any)
            Set32(12, 1);
    }
};

// a film of a world (`film`): its steps from the film's start counted, one in `every` of them (the `from`-th) its own, 60 a second kept
struct Reel
{
    benchfilm::Film film;
    int every = 1, from = 0;
    long long step = 0;
    double t = 0; // seconds of game time since its start
};
struct World
{
    int k = 0;
    std::string name;
    DWORD pid = 0;
    Chan c;
    Chan subs; // the subtitles' channel, opened by the first `subs` (again for another game process)
    bool held = false;
    double started = 0, menuS = 0, parkS = 0;
    int parks = 0;
    std::vector<std::string> hud; // `live` / `hud`: HUD 2's settings in this world, sent again after each reload (the logic starts afresh)
    long long logicSeen = 0;      // the newest source a `hot` answered for (a file the logic is not built from builds once, not per frame)
    std::string save;             // the save `live` parked
    std::string startArgs, size;  // its start's world.ps1 arguments (render, sound, device) and size: a net's restart starts it the same way
    std::vector<std::unique_ptr<Reel>> reels; // the films it is being taken in
};

static std::string g_instance = "37";
static std::map<int, std::unique_ptr<World>> g_worlds;
static HANDLE g_job = nullptr;
static std::wstring g_jobName;

static std::string Root() { return classic::FlvibedRoot(); }
// the worlds' folder (world.ps1 make: world_root.ps1), its last backslash with it
static std::string Worlds() { return classic::ScratchRoot() + "\\worlds\\"; }

// world.ps1 (or the drive, press_drive.ps1, or a net, world_net.ps1) run by this process, in the job (as `flbench prove` runs
// prove_game.ps1), its output captured; its exit code. Several at once (`start` of a range, `nets`): the pipe's inheritable write end
// exists only inside g_spawn, so no other child inherits it (a sibling holding it would keep this read open until it ended).
static std::mutex g_spawn;
// `idle` (when given): called every 20 ms while the script writes nothing (a net's restart requests: the `nets` verb).
static int RunScript(const std::string& args, std::string& out, const char* script = "world.ps1", const std::function<void()>& idle = nullptr)
{
    std::unique_lock<std::mutex> spawn(g_spawn);
    if (!g_job)
    {
        wchar_t jn[64];
        swprintf_s(jn, L"Local\\FLbenchWorldJob_%lu", GetCurrentProcessId());
        g_jobName = jn;
        g_job = CreateJobObjectW(nullptr, jn);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!g_job || !SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &li, sizeof li))
        {
            out = "no job to hold the worlds";
            return 1;
        }
    }
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0))
        return out = "no pipe", 1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr;
    si.hStdError = wr;
    // (a bare name: tools\bench\engine's; a path: from the checkout's root)
    const std::string line = "pwsh.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" + Root() +
                             (strchr(script, '\\') ? "\\" : "\\tools\\bench\\engine\\") + script + "\" " + args;
    std::wstring wl = benchlive::Wide(line);
    const std::wstring wdir = benchlive::Wide(Root());
    SetEnvironmentVariableW(L"FLBENCH_WORLD_JOB", g_jobName.c_str());
    PROCESS_INFORMATION pi = {};
    const DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED;
    BOOL made = CreateProcessW(nullptr, wl.data(), nullptr, nullptr, TRUE, flags | CREATE_BREAKAWAY_FROM_JOB, nullptr, wdir.c_str(), &si, &pi);
    if (!made && GetLastError() == ERROR_ACCESS_DENIED)
        made = CreateProcessW(nullptr, wl.data(), nullptr, nullptr, TRUE, flags, nullptr, wdir.c_str(), &si, &pi);
    CloseHandle(wr);
    if (!made)
    {
        CloseHandle(rd);
        return out = "pwsh.exe could not be started", 1;
    }
    if (!AssignProcessToJobObject(g_job, pi.hProcess))
    {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread), CloseHandle(pi.hProcess), CloseHandle(rd);
        return out = "the script could not join the job: nothing started", 1;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    spawn.unlock();
    char buf[4096];
    DWORD got = 0;
    if (!idle)
        while (ReadFile(rd, buf, sizeof buf, &got, nullptr) && got)
            out.append(buf, got);
    else
        for (DWORD avail = 0; PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr);) // (fails once every write end is closed)
        {
            if (!avail)
            {
                idle();
                Sleep(20);
                continue;
            }
            if (!ReadFile(rd, buf, avail < sizeof buf ? avail : sizeof buf, &got, nullptr) || !got)
                break;
            out.append(buf, got);
        }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}

static std::vector<int> Which(const std::string& s)
{
    std::vector<int> o;
    if (s == "all")
    {
        for (auto& w : g_worlds)
            o.push_back(w.first);
        return o;
    }
    const size_t dash = s.find('-');
    const int a = atoi(s.c_str()), b = dash == std::string::npos ? a : atoi(s.c_str() + dash + 1);
    for (int k = a; k <= b && k - a < 64; ++k)
        o.push_back(k);
    return o;
}
static World& Get(int k)
{
    auto it = g_worlds.find(k);
    if (it == g_worlds.end() || !it->second->pid)
        throw std::runtime_error("world " + std::to_string(k) + " is not started");
    return *it->second;
}
// run f for each world in parallel; the errors joined
template <class F> static std::string Each(const std::vector<int>& ks, F f)
{
    std::vector<std::string> err(ks.size());
    std::vector<std::thread> t;
    for (size_t i = 0; i < ks.size(); ++i)
        t.emplace_back([&, i] {
            try
            {
                f(ks[i]);
            }
            catch (const std::exception& e)
            {
                err[i] = "world " + std::to_string(ks[i]) + ": " + e.what();
            }
        });
    for (auto& x : t)
        x.join();
    std::string all;
    for (auto& e : err)
        if (!e.empty())
            all += (all.empty() ? "" : "; ") + e;
    return all;
}

static std::mutex g_print;
static void Say(const char* fmt, ...)
{
    va_list ap, again;
    va_start(ap, fmt);
    va_copy(again, ap);
    const int n = vsnprintf(nullptr, 0, fmt, again); // (whole, however long: a docked page's model is 40 KB)
    va_end(again);
    std::string b(static_cast<size_t>(std::max(n, 0)) + 1, '\0');
    vsnprintf(b.data(), b.size(), fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> l(g_print);
    fputs(b.c_str(), stdout);
    fputc('\n', stdout);
    fflush(stdout);
}

static bool Match(const std::string& s, const char* re) { return std::regex_search(s, std::regex(re)); }
static long long Num(const std::string& s, const char* key)
{
    std::smatch m;
    if (!std::regex_search(s, m, std::regex(std::string("\\b") + key + "=(-?\\d+)")))
        throw std::runtime_error(std::string("no ") + key + "= in '" + s.substr(0, 200) + "'");
    return atoll(m[1].str().c_str());
}

// steps 1 frame (or `batch`) until cond holds, at most max frames: the frames it took
// (unheld - the start, a load - the game runs on its own: a look every 20 ms, at most 180 s)
template <class C> static int StepUntil(World& w, int max, const char* what, C cond, int batch = 1)
{
    const double t0 = Now();
    for (int n = 0; n <= max; n += batch)
    {
        if (cond())
            return n;
        if (w.held)
            w.c.Step(batch);
        else if (Now() - t0 > 180)
            throw std::runtime_error(std::string(what) + " not reached in 180 s (unheld)");
        else
            Sleep(20);
    }
    throw std::runtime_error(std::string(what) + " not reached in " + std::to_string(max) + " frames");
}

// ---------------------------------------------------------------- the composite verbs
struct StartOpt
{
    int render = 0;
    bool nullDevice = true; // render 0: core\host\nulldev.cpp's device (no GPU work); device=real keeps the install's chain
    int sound = 0;          // 0: SoundStreamer / SoundManager not loaded (the world's dacom.ini)
    bool early = true;      // FLvibed.dll first in the world's dacom.ini too (core\host\early.h); early=0: last alone
    std::string picks;      // "renderer:plain,filter:8": HD Edition's choices picked before the start, "-" = none (world.ps1 -Picks)
    bool testMod = false;   // the test DLL as one more mod's plug-in (tools\test\mptest\flmptest_window.h: a mod's own window)
    std::string size;       // "WxH": the world's display size (its SAVE\PerfOptions.ini, written before the start); "" = the instance's
};
static void Start(int k, const StartOpt& opt)
{
    auto w = std::make_unique<World>();
    w->k = k;
    w->name = "w" + g_instance + "_" + std::to_string(k);
    std::string out;
    const double t0 = Now();
    w->startArgs = " -Render " + std::to_string(opt.render) + " -Sound " + std::to_string(opt.sound) + (opt.nullDevice ? " -NullDevice" : "") + (opt.early ? "" : " -Early 0") + (opt.testMod ? " -TestMod 1" : "");
    w->size = opt.size;
    const int code = RunScript("-Op start -World " + w->name + " -BenchPid " + std::to_string(GetCurrentProcessId()) + w->startArgs +
                                   (opt.size.empty() ? "" : " -Size " + opt.size) + (opt.picks.empty() ? "" : " -Picks \"" + opt.picks + "\""), // (a restart keeps the world's own)
                               out);
    std::smatch m;
    const bool havePid = std::regex_search(out, m, std::regex("world \\S+ pid (\\d+)"));
    // a start that fails after its game began ends that game (fails closed: no world left running that the pool does not hold; 9 Dec, a
    // failed `start 0` under load left w18_0's game running, and the next start refused "runs already")
    auto endIt = [&](const std::string& why) {
        if (havePid)
            if (HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, static_cast<DWORD>(atol(m[1].str().c_str()))))
            {
                TerminateProcess(h, 1);
                WaitForSingleObject(h, 10000);
                CloseHandle(h);
            }
        throw std::runtime_error(why + (havePid ? " (its game ended)" : ""));
    };
    if (code != 0 || !havePid)
        endIt((out.find("REFUSED (no-games mode)") != std::string::npos ? "REFUSED " : "") + std::string("start failed (exit ") + std::to_string(code) +
              "): " + out);
    w->pid = static_cast<DWORD>(atol(m[1].str().c_str()));
    w->started = t0;
    try
    {
    // the channel, then the main menu (the menu's Load answers)
    std::string why;
    while ((why = w->c.Open(w->name, w->pid)) != "")
    {
        if (!w->c.proc || WaitForSingleObject(w->c.proc, 0) != WAIT_TIMEOUT)
            throw std::runtime_error("the world ended at its start: " + why);
        if (Now() - t0 > 180)
            throw std::runtime_error("no channel in 180 s: " + why);
        Sleep(50);
    }
    for (;;)
    {
        // (120 s: a real device's start on a loaded machine kept the game's thread from the channel for 35 s, 9 Dec 2026)
        const std::string s = w->c.Send("state", 120000);
        if (Match(s, "mode=menu"))
            break;
        if (Now() - t0 > 300)
            throw std::runtime_error("no main menu in 300 s (" + s.substr(0, 120) + ")");
        Sleep(50);
    }
    }
    catch (const std::exception& e)
    {
        endIt(e.what());
    }
    w->menuS = Now() - t0;
    std::lock_guard<std::mutex> l(g_print);
    g_worlds[k] = std::move(w);
}

// A net's cold start of its world (tools\test\harness\flworld.ps1 Restart-FLWorld: another module set, -Set start values, a size at the
// main menu, a stop of its game, a save written after the start): the net ended the old game and asks, in the world's folder, restart.req
// (lines size=<w>x<h> / modules=<name = n|...> / set=<key=value,...>, each optional). This program starts it as `start` did (world.ps1 under
// flbench: the no-games exception route1_world, tools\test\nogames.ps1) with those over it, opens its channel and waits for the main menu;
// the new pid, unheld. Throws on a malformed request or a failed start (its game ended).
static DWORD Restart(World& w, const std::string& req)
{
    std::string size = w.size, mods, set;
    std::stringstream rs(req);
    for (std::string l; std::getline(rs, l);)
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty())
            continue;
        const size_t eq = l.find('=');
        const std::string key = l.substr(0, eq), val = eq == std::string::npos ? "" : l.substr(eq + 1);
        if (key == "size" && (val.empty() || std::regex_match(val, std::regex("\\d{3,4}x\\d{3,4}"))))
            size = val.empty() ? w.size : val;
        else if (key == "modules" && (val.empty() || std::regex_match(val, std::regex("[a-z]+ = \\d+(\\|[a-z]+ = \\d+)*"))))
            mods = val;
        else if (key == "set" && (val.empty() || std::regex_match(val, std::regex("\\w+=[^,=\"]+(,\\w+=[^,=\"]+)*"))))
            set = val;
        else
            throw std::runtime_error("restart.req: '" + l.substr(0, 80) + "' is not size= / modules= / set= with a valid value");
    }
    const double t0 = Now();
    std::string out;
    const int code = RunScript("-Op start -World " + w.name + " -BenchPid " + std::to_string(GetCurrentProcessId()) + w.startArgs +
                                   (size.empty() ? "" : " -Size " + size) + (mods.empty() ? "" : " -Modules \"" + mods + "\"") +
                                   (set.empty() ? "" : " -SetValues \"" + set + "\""),
                               out);
    std::smatch m;
    const bool havePid = std::regex_search(out, m, std::regex("world \\S+ pid (\\d+)"));
    const DWORD pid = havePid ? static_cast<DWORD>(atol(m[1].str().c_str())) : 0;
    auto endIt = [&](const std::string& why) {
        if (pid)
            if (HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid))
            {
                TerminateProcess(h, 1);
                WaitForSingleObject(h, 10000);
                CloseHandle(h);
            }
        throw std::runtime_error(why + (pid ? " (its game ended)" : ""));
    };
    if (code != 0 || !pid)
        endIt("the restart's start failed (exit " + std::to_string(code) + "): " + out);
    w.c.Close();
    w.pid = pid;
    w.held = false;
    try
    {
        std::string why;
        while ((why = w.c.Open(w.name, w.pid)) != "")
        {
            if (!w.c.proc || WaitForSingleObject(w.c.proc, 0) != WAIT_TIMEOUT)
                throw std::runtime_error("the world ended at its restart: " + why);
            if (Now() - t0 > 180)
                throw std::runtime_error("no channel in 180 s after the restart: " + why);
            Sleep(50);
        }
        for (;;)
        {
            const std::string s = w.c.Send("state", 120000);
            if (Match(s, "mode=menu"))
                break;
            if (Now() - t0 > 300)
                throw std::runtime_error("no main menu in 300 s after the restart (" + s.substr(0, 120) + ")");
            Sleep(50);
        }
    }
    catch (const std::exception& e)
    {
        endIt(e.what());
    }
    return pid;
}

// a docked room ready for input (e1_walk.ps1 RoomReady, stepped or not)
static void RoomReady(World& w)
{
    bool skipped = false;
    StepUntil(w, 1200, "the room ready", [&] {
        if (Match(w.c.Send("visible MMOkButton"), "^visible"))
        {
            w.c.Send("click MMOkButton");
            return false;
        }
        std::string h = w.c.Send("hotspots");
        const size_t nl = h.find_last_of('\n', h.size() > 1 ? h.size() - 2 : 0);
        const std::string last = nl == std::string::npos ? h : h.substr(nl + 1);
        if (Match(last, "hotspots [1-9]\\d* ready"))
            return true;
        if (Match(w.c.Send("visible OfferDialogAcceptButton"), "^visible"))
            return true;
        if (!skipped && Match(last, "busy: (navbar|no navbar|scene)"))
            w.c.Send("tap USER_CANCEL"), skipped = true;
        return false;
    }, 2);
}

static void Park(World& w, const std::string& save)
{
    const double t0 = Now();
    if (w.held)
        w.c.Send("engine run"), w.held = false;
    w.c.Send("fixeddt 60");
    std::string r;
    // the pool (R1-3 T0): a world already in a game (docked or in space) is parked again without a restart, through the game's own
    // pause menu and its LOAD GAME (tests\game\hud_modules.ps1's way: `pause`, `pausecodes`, `pauseload`)
    const bool inGame = !Match(w.c.Send("state"), "mode=menu");
    if (inGame && Match(w.c.Send("saves"), "no load screen open"))
    {
        StepUntil(w, 100000, "the pause menu", [&] { return Match(w.c.Send("pause"), "open|requested") && !Match(w.c.Send("pausecodes"), "not open"); });
        r = w.c.Send("pauseload");
    }
    else if (Match(w.c.Send("saves"), "no load screen open"))
        StepUntil(w, 100000, "the main menu's Load", [&] { return Match(w.c.Send("menu load"), "^clicked"); });
    StepUntil(w, 100000, "the load screen", [&] { return !Match(w.c.Send("saves"), "no load screen open"); });
    // a re-park (in game): the game's load count (engine state `game loads=`, Content.dll loaded again): the old game still answers
    // "space" or "docked" for frames after the load screen closed, so the loaded save is looked for only once the count moved (a3: a
    // re-park came back on the old one). From the main menu the mode leaving "menu" says it (the count does not move there: a7)
    const long long loads0 = inGame ? Num(w.c.Send("engine state"), "loads") : 0;
    r = w.c.Send("loadsave " + save);
    if (!Match(r, "^loading"))
        throw std::runtime_error("loadsave " + save + ": " + r);
    // the mode the same at 15 looks in a row (about 0.3 s of the game running free): a docked save loaded from space answers
    // "space" for a moment on its way in (a7: SaveC701 from SaveC702 parked as "space")
    std::string mode, seen;
    int same = 0;
    StepUntil(w, 100000, "the loaded save", [&] {
        if (!Match(w.c.Send("saves"), "no load screen open")) // (the load screen still up)
            return same = 0, false;
        if (inGame && Num(w.c.Send("engine state"), "loads") == loads0) // (the load not begun)
            return same = 0, false;
        const std::string s = w.c.Send("state");
        std::string now;
        if (Match(s, "mode=space"))
            now = "space";
        else if (Match(s, "mode=docked") && Match(w.c.Send("hotspots"), "hotspots [1-9]"))
            now = "docked";
        same = !now.empty() && now == seen ? same + 1 : 0;
        seen = now;
        mode = now;
        return same >= 15;
    });
    if (mode == "docked")
        RoomReady(w);
    w.c.Send("set hud_fade 0");
    // (nobody's mouse ever moved here: the game's cursor is still at 0,0, and the crosshair with all that hangs on it. A player flies with
    // it about the middle; a docked world's stays off its buttons)
    if (std::smatch size; mode == "space")
        if (const std::string s = w.c.Send("state"); std::regex_search(s, size, std::regex("screen=(\\d+)x(\\d+)")))
            w.c.Send("mouse " + std::to_string(std::stoi(size[1]) / 2) + " " + std::to_string(std::stoi(size[2]) / 2));
    w.c.Hold();
    w.held = true;
    w.parkS = Now() - t0;
    ++w.parks;
    Say("park %d %s: %s, held, %.1f s%s (frames: %s)", w.k, save.c_str(), mode.c_str(), w.parkS,
        inGame ? " (parked again from the game: the pool, no restart)" : "", w.c.Send("engine rest").c_str());
}

static void GotoRoom(World& w, const std::string& label)
{
    RoomReady(w);
    auto spots = [&] { // the room's hotspot rows, without the status line ("hotspots <n> ready | busy: ...")
        std::istringstream in(w.c.Send("hotspots"));
        std::string l, o;
        while (std::getline(in, l))
            if (l.rfind("hotspots ", 0) != 0)
                o += l + "\n";
        return o;
    };
    const std::string before = spots();
    StepUntil(w, 120, ("the room button " + label).c_str(), [&] { return Match(w.c.Send("goto " + label), "^clicked"); }, 6);
    StepUntil(w, 1200, ("the room " + label).c_str(), [&] { return spots() != before; }, 2);
    RoomReady(w);
}

static void PageCheck(World& w)
{
    const double t0 = Now();
    const unsigned s0 = w.c.stepped;
    if (("\n" + w.c.Send("hotspots")).find("\nIDS_HOTSPOT_SHIPDEALER") == std::string::npos)
        GotoRoom(w, "ShipDealer");
    const double tRoom = Now() - t0;
    StepUntil(w, 120, "the ship dealer's hotspot", [&] { return Match(w.c.Send("goto IDS_HOTSPOT_SHIPDEALER"), "^clicked"); });
    // open: HUD 2's page (`basepage ships`), or the game's own window under the classic HUD (its root's cancel button visible)
    std::string page;
    StepUntil(w, 1200, "the ship dealer page", [&] {
        page = w.c.Send("basepage");
        if (Match(page, "^basepage ships "))
            return true;
        page = w.c.Send("visible ShipTraderCancelButton");
        return Match(page, "^visible");
    });
    const std::string tree = w.c.Send("uiitems");
    const double t = Now() - t0;
    Say("pagecheck %d: the ship dealer page read in %.3f s wall (room %.3f s), %u frames stepped; %zu controls listed; %s", w.k, t, tRoom,
        w.c.stepped - s0, static_cast<size_t>(std::count(tree.begin(), tree.end(), '\n')), page.substr(0, 160).c_str());
}

// The dealer's own refusal (rule row final_buy; tests\game\final_buy.ps1's window case, stepped): the classic ship dealer's final
// stage, the credits at the net - 1 (the game's window hides BUY SHIP: its ContinueButton; a press of it changes nothing), then at
// the net (it stands, the press buys).
static bool Buy(World& w)
{
    const double t0 = Now();
    auto ship = [&] {
        std::smatch m;
        const std::string s = w.c.Send("uistrip data");
        return std::regex_search(s, m, std::regex("ship \"([^\"]*)\" credits")) ? m[1].str() : std::string("?");
    };
    auto visible = [&](const char* c) { return Match(w.c.Send(std::string("visible ") + c), "^visible"); };
    w.c.Send("set hud_style 0");
    w.c.Step(30);
    GotoRoom(w, "ShipDealer");
    StepUntil(w, 120, "the ship dealer's hotspot", [&] { return Match(w.c.Send("goto IDS_HOTSPOT_SHIPDEALER"), "^clicked"); });
    StepUntil(w, 1200, "the ship dealer window", [&] { return visible("ShipTraderCancelButton"); });
    w.c.Step(60);
    int row = -1;
    for (int f = 0; f < 3 && row < 0; ++f)
    {
        w.c.Send("click ShipTraderShipNameFrame" + std::to_string(f));
        try
        {
            StepUntil(w, 60, "the buy button", [&] { return visible("ShipTraderBuyButton"); });
            w.c.Send("click ShipTraderBuyButton");
            StepUntil(w, 240, "the final stage", [&] { return Match(w.c.Send("dealprobe final"), "^final "); });
            row = f;
        }
        catch (const std::runtime_error&)
        {
        }
    }
    if (row < 0)
        throw std::runtime_error("no ship row opened the final stage");
    w.c.Step(60);
    const std::string fin = w.c.Send("dealprobe final");
    const long long net = Num(fin, "net");
    const std::string ship0 = ship();
    auto setCash = [&](long long to) {
        const long long c = Num(w.c.Send("dealprobe final"), "cash");
        if (c != to)
            w.c.Send("cash " + std::to_string(to - c));
        StepUntil(w, 120, "the credits", [&] { return Num(w.c.Send("dealprobe final"), "cash") == to; });
        w.c.Step(30);
    };
    setCash(net - 1);
    const bool hiddenBelow = !visible("ContinueButton");
    const std::string press = w.c.Send("click ContinueButton");
    w.c.Step(60);
    const bool unchanged = ship() == ship0 && Num(w.c.Send("dealprobe final"), "cash") == net - 1;
    setCash(net);
    const bool shownAt = visible("ContinueButton");
    w.c.Send("click ContinueButton");
    bool bought = false;
    try
    {
        StepUntil(w, 900, "the new ship", [&] { return ship() != ship0; });
        bought = true;
    }
    catch (const std::runtime_error&)
    {
    }
    const std::string ship1 = ship();
    const bool ok = hiddenBelow && unchanged && shownAt && bought;
    Say("buy %d: %s - row %d, %s; net %lld: at net-1 BUY SHIP hidden by the game's window %s, its press (\"%s\") changed nothing %s; at the "
        "net it stands %s, the press bought %s (%s -> %s); %.1f s wall, %u frames",
        w.k, ok ? "PROVEN" : "NOT PROVEN", row, fin.substr(0, 200).c_str(), net, hiddenBelow ? "yes" : "NO", press.substr(0, 60).c_str(),
        unchanged ? "yes" : "NO", shownAt ? "yes" : "NO", bought ? "yes" : "NO", ship0.c_str(), ship1.c_str(), Now() - t0, w.c.stepped);
    return ok;
}

static void Load()
{
    FILETIME i0, k0, u0, i1, k1, u1;
    GetSystemTimes(&i0, &k0, &u0);
    Sleep(1000);
    GetSystemTimes(&i1, &k1, &u1);
    auto q = [](FILETIME f) { return (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    const double idle = static_cast<double>(q(i1) - q(i0)), total = static_cast<double>(q(k1) - q(k0) + q(u1) - q(u0));
    MEMORYSTATUSEX ms = {sizeof ms};
    GlobalMemoryStatusEx(&ms);
    int fl = 0;
    DWORD ids[4096], got = 0;
    if (EnumProcesses(ids, sizeof ids, &got))
        for (DWORD i = 0; i < got / sizeof(DWORD); ++i)
            if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, ids[i]))
            {
                wchar_t p[MAX_PATH];
                DWORD n = MAX_PATH;
                if (QueryFullProcessImageNameW(h, 0, p, &n) && wcsstr(_wcslwr(p), L"\\freelancer.exe"))
                    ++fl;
                CloseHandle(h);
            }
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    Say("load: busy %.0f %% of %lu logical cores over 1 s; Freelancer.exe processes %d (worlds of this bench %zu); memory %.1f of %.1f GB free",
        total > 0 ? 100.0 * (1.0 - idle / total) : 0.0, si.dwNumberOfProcessors, fl, g_worlds.size(), ms.ullAvailPhys / 1073741824.0,
        ms.ullTotalPhys / 1073741824.0);
}

static void Mem(World& w)
{
    PROCESS_MEMORY_COUNTERS_EX pm = {};
    pm.cb = sizeof pm;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, w.pid);
    if (h && GetProcessMemoryInfo(h, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm), sizeof pm))
        Say("mem %d: private %.0f MB, working set %.0f MB (peak %.0f MB)", w.k, pm.PrivateUsage / 1048576.0, pm.WorkingSetSize / 1048576.0,
            pm.PeakWorkingSetSize / 1048576.0);
    if (h)
        CloseHandle(h);
}

// A stopped world's font files (its own copies: world.ps1 make): a font some module added for all processes (AddFontResource without
// FR_PRIVATE) outlives the process and keeps its file open in the system, so its name could not be deleted; each such registration of
// the world's files is removed (RemoveFontResourceEx, path by path, until Windows has none left), then each file must open alone
// (no sharing: nobody else holds it), looked at for up to 2 s while the ended process's private fonts are let go.
static std::string ReleaseFonts(const std::string& world)
{
    const std::wstring dir = benchlive::Wide(Worlds() + world +"\\Freelancer HD Edition\\DATA\\FONTS\\");
    WIN32_FIND_DATAW fd;
    std::vector<std::wstring> files;
    HANDLE f = FindFirstFileW((dir + L"*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE)
        return "fonts: no DATA\\FONTS folder";
    do
    {
        const std::wstring n = fd.cFileName;
        const size_t dot = n.find_last_of(L'.');
        const std::wstring ext = dot == std::wstring::npos ? L"" : n.substr(dot);
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (_wcsicmp(ext.c_str(), L".ttf") == 0 || _wcsicmp(ext.c_str(), L".otf") == 0))
            files.push_back(dir + n);
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    int removed = 0;
    for (const auto& p : files)
        for (int i = 0; i < 64 && RemoveFontResourceExW(p.c_str(), 0, nullptr); ++i)
            ++removed;
    std::vector<std::string> held;
    const double t0 = Now();
    for (;;)
    {
        held.clear();
        for (const auto& p : files)
        {
            const HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE)
            {
                std::string n;
                for (wchar_t c : p.substr(dir.size()))
                    n += c < 0x80 ? static_cast<char>(c) : '?';
                held.push_back(n);
            }
            else
                CloseHandle(h);
        }
        if (held.empty() || Now() - t0 > 2)
            break;
        Sleep(100);
    }
    std::string o = "fonts: " + std::to_string(files.size()) + " file(s), " + std::to_string(removed) + " shared registration(s) removed, ";
    if (held.empty())
        return o + "all free";
    for (const auto& h : held)
        o += (o.back() == ' ' ? "HELD " : ", ") + h;
    return o;
}

// the world's process CPU time (user + kernel, every thread), seconds: frames per CPU second stays comparable under other lanes' load
static double CpuSeconds(World& w)
{
    FILETIME c, e, k, u;
    if (!w.c.proc || !GetProcessTimes(w.c.proc, &c, &e, &k, &u))
        return 0;
    auto q = [](FILETIME f) { return static_cast<double>((static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime); };
    return (q(k) + q(u)) / 1e7;
}

// `cpuwatch <k> <frames>`: where a world's CPU goes during a step, thread by thread, looked at from outside every 20 ms (threads
// that live only for a moment are seen too, which a census at rest misses): each start address (module+offset) with its threads,
// the ones started during the step, and their CPU time against the process's.
static void CpuWatch(World& w, int frames)
{
    struct Seen
    {
        double first = -1, last = 0;
        uint32_t start = 0;
        bool born = false;
    };
    std::map<DWORD, Seen> seen;
    std::mutex sm;
    volatile bool stop = false;
    typedef LONG(NTAPI * QueryThreadFn)(HANDLE, int, void*, ULONG, ULONG*);
    const auto query = reinterpret_cast<QueryThreadFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread"));
    auto sample = [&](bool initial) {
        const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE)
            return;
        THREADENTRY32 t = {};
        t.dwSize = sizeof t;
        for (BOOL ok = Thread32First(snap, &t); ok; ok = Thread32Next(snap, &t))
        {
            if (t.th32OwnerProcessID != w.pid)
                continue;
            const HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, t.th32ThreadID);
            if (!h)
                continue;
            FILETIME c, e, k, u;
            double ms = -1;
            if (GetThreadTimes(h, &c, &e, &k, &u))
                ms = ((static_cast<unsigned long long>(k.dwHighDateTime) << 32 | k.dwLowDateTime) +
                      (static_cast<unsigned long long>(u.dwHighDateTime) << 32 | u.dwLowDateTime)) /
                     1e4;
            void* start = nullptr;
            if (query)
                query(h, 9, &start, sizeof start, nullptr);
            CloseHandle(h);
            std::lock_guard<std::mutex> l(sm);
            Seen& s = seen[t.th32ThreadID];
            if (s.first < 0)
                s.first = initial ? ms : 0, s.born = !initial, s.start = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(start));
            s.last = ms;
        }
        CloseHandle(snap);
    };
    sample(true);
    const double c0 = CpuSeconds(w), t0 = Now();
    std::thread watcher([&] {
        while (!stop)
            sample(false), Sleep(20);
    });
    std::string err;
    try
    {
        w.c.Step(frames);
    }
    catch (const std::exception& e)
    {
        err = e.what();
    }
    stop = true;
    watcher.join();
    sample(false);
    const double wall = Now() - t0, cpu = CpuSeconds(w) - c0;
    // the modules of the world, for the start addresses
    std::vector<std::pair<std::pair<uint32_t, uint32_t>, std::string>> mods;
    if (HANDLE p = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, w.pid))
    {
        HMODULE m[1024];
        DWORD got = 0;
        if (EnumProcessModules(p, m, sizeof m, &got))
            for (DWORD i = 0; i < got / sizeof(HMODULE) && i < 1024; ++i)
            {
                MODULEINFO mi = {};
                char name[MAX_PATH] = "?";
                GetModuleInformation(p, m[i], &mi, sizeof mi);
                GetModuleBaseNameA(p, m[i], name, MAX_PATH);
                const uint32_t b = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mi.lpBaseOfDll));
                mods.push_back({{b, b + mi.SizeOfImage}, name});
            }
        CloseHandle(p);
    }
    std::map<std::string, std::pair<int, double>> by; // start -> threads, CPU ms in the window
    int born = 0;
    double sum = 0;
    for (auto& x : seen)
    {
        char where[MAX_PATH + 32];
        sprintf_s(where, "%08X", x.second.start);
        for (auto& m : mods)
            if (x.second.start >= m.first.first && x.second.start < m.first.second)
                sprintf_s(where, "%s+0x%X", m.second.c_str(), x.second.start - m.first.first);
        const double d = std::max(0.0, x.second.last - x.second.first);
        auto& b = by[std::string(where) + (x.second.born ? " (started during the step)" : "")];
        ++b.first, b.second += d, sum += d;
        born += x.second.born;
    }
    Say("cpuwatch %d: %d frames in %.3f s wall; the process's CPU %.3f s, its threads' seen %.3f s; %zu threads seen, %d started during the step",
        w.k, frames, wall, cpu, sum / 1000, seen.size(), born);
    std::vector<std::pair<double, std::string>> rows;
    for (auto& b : by)
        rows.push_back({b.second.second, b.first + " threads=" + std::to_string(b.second.first)});
    std::sort(rows.rbegin(), rows.rend());
    for (auto& r : rows)
        if (r.first >= 1)
            Say("  %8.1f ms  %s", r.first, r.second.c_str());
    if (!err.empty())
        throw std::runtime_error(err);
}

// `settle <k|all> [max frames]`: steps the world 60 frames at a time until it is quiet at rest: held, its process spends no CPU in
// two 250 ms looks running (FLvibed's own workers, the map's influence field, the hit looks, the icons, have finished and the game's
// thread has taken their results). A rewind compared from a quiet world compares the game alone. Fails when not quiet within max frames.
static void Settle(World& w, int maxFrames)
{
    const double t0 = Now();
    int stepped = 0, quiet = 0;
    double last = 0;
    for (;;)
    {
        const double c0 = CpuSeconds(w);
        Sleep(250);
        last = CpuSeconds(w) - c0;
        quiet = last < 0.0155 ? quiet + 1 : 0; // (process times move by the scheduler's tick, 15.6 ms)
        if (quiet >= 2)
        {
            Say("settle %d: quiet at rest after %d frames stepped, %.1f s", w.k, stepped, Now() - t0);
            return;
        }
        if (quiet)
            continue;
        if (stepped >= maxFrames)
            throw std::runtime_error("settle " + std::to_string(w.k) + ": still busy at rest after " + std::to_string(stepped) +
                                     " frames (" + std::to_string(static_cast<int>(last * 1000)) + " ms CPU in 250 ms held)");
        w.c.Step(60);
        stepped += 60;
    }
}

// ---------------------------------------------------------------- the frame read back (the maintainer, 9 Dec 2026: the bench's in-game background)
static std::string WorldDir(const World& w) { return Worlds() + w.name; }

// engine shot's bare pixels (core\host\engine.cpp Shoot: 4 u32 'FLVP', 1, width, height; the rows top down, B G R A); false when
// the file is not whole
static bool ReadPix(const std::string& file, std::vector<uint32_t>& px, int& w, int& h)
{
    std::ifstream f(file, std::ios::binary);
    uint32_t head[4] = {};
    if (!f.read(reinterpret_cast<char*>(head), sizeof(head)) || head[0] != 0x50564C46 || head[1] != 1 || head[2] < 1 || head[3] < 1 ||
        head[2] > 16384 || head[3] > 16384)
        return false;
    w = static_cast<int>(head[2]), h = static_cast<int>(head[3]);
    px.assign(static_cast<size_t>(w) * h, 0);
    return static_cast<bool>(f.read(reinterpret_cast<char*>(px.data()), static_cast<std::streamsize>(px.size() * 4)));
}

// one frame stepped (no film sees it: Advance) and its back buffer read back (engine shot, core\host\engine.cpp: bare pixels in a file
// of the world's folder, gone once read). After it the world's `engine size` is refused (the readback and HD Edition's dxwrapper).
static void Grab(World& w, std::vector<uint32_t>& px, int& outW, int& outH)
{
    char pix[64];
    sprintf_s(pix, "shot_%u.pix", w.c.stepped);
    std::string r = w.c.Send(std::string("engine shot ") + pix);
    if (r.find("armed") == std::string::npos)
        throw std::runtime_error(r);
    w.c.StepBare(1);
    r = w.c.Send("engine shot");
    if (r.rfind(std::string("engine shot: ") + pix + " ", 0) != 0)
        throw std::runtime_error("the shot: " + r);
    const std::string file = WorldDir(w) + "\\" + pix;
    const bool read = ReadPix(file, px, outW, outH);
    DeleteFileA(file.c_str());
    if (!read)
        throw std::runtime_error("the shot " + file + " does not read");
}

// n frames stepped, each one a film of the world takes read back into it; `px` (n is 1): that frame read back for its asker too
static void Advance(World& w, int n, std::vector<uint32_t>* px = nullptr, int* pw = nullptr, int* ph = nullptr)
{
    std::smatch m;
    const std::string said = w.reels.empty() ? std::string() : w.c.Send("fixeddt"); // (a film's clock: "fixeddt 60", or the engine's own 1/60 s)
    const double dt = std::regex_search(said, m, std::regex("^fixeddt (\\d+)")) ? 1.0 / atoi(m[1].str().c_str()) : 1.0 / 60;
    auto due = [&](const Reel& r) { return r.step % r.every == r.from && r.film.Due(r.t); };
    auto tick = [&] {
        for (auto& r : w.reels)
            ++r->step, r->t += dt;
    };
    int bare = 0; // (frames nobody takes go in one step)
    auto flush = [&] {
        if (bare)
            w.c.StepBare(bare);
        bare = 0;
    };
    std::vector<uint32_t> own;
    for (int i = 0; i < n; ++i)
    {
        const bool taken = std::any_of(w.reels.begin(), w.reels.end(), [&](const auto& r) { return due(*r); });
        if (!taken && !px)
        {
            ++bare, tick();
            continue;
        }
        flush();
        std::vector<uint32_t>& to = px ? *px : own;
        int fw = 0, fh = 0;
        Grab(w, to, fw, fh);
        for (auto& r : w.reels)
        {
            std::string why;
            if (due(*r) && !r->film.Add(r->t, to.data(), fw, fh, why))
                throw std::runtime_error("the film: " + why);
        }
        tick();
        if (px)
            *pw = fw, *ph = fh;
    }
    flush();
}

// `shot <k> <out.png>`: the next frame drawn, written as PNG; its size
static void Shot(World& w, const std::string& png, int& outW, int& outH)
{
    std::vector<uint32_t> px;
    Advance(w, 1, &px, &outW, &outH);
    std::string written;
    if (!classic::WriteFrame(png, px.data(), outW, outH, &written) || written != png)
        throw std::runtime_error("cannot write " + png);
}

// a film of world w from its next frame on; stopped: what was made (a film of no frame fails)
static void FilmStart(World& w, const std::string& mp4, int outW, int outH, int every, int from)
{
    auto r = std::make_unique<Reel>();
    r->every = every, r->from = from;
    std::string why;
    if (!r->film.Open(mp4, outW, outH, why))
        throw std::runtime_error("film: " + why);
    w.reels.push_back(std::move(r));
    World* const at = &w;
    w.c.tape = [at](int n) { Advance(*at, n); };
}
static std::string FilmStop(World& w)
{
    std::string said, bad;
    for (auto& r : w.reels)
    {
        std::string why;
        if (r->film.Close(why))
            said += (said.empty() ? "" : "; ") + r->film.Said();
        else
            bad += (bad.empty() ? "" : "; ") + why;
    }
    w.reels.clear(), w.c.tape = nullptr;
    if (!bad.empty())
        throw std::runtime_error("film: " + bad + (said.empty() ? "" : "; made: " + said));
    return said;
}

// the game's camera (hud2 threat's camera=: core\game\screens\threat_model.h CameraKind, 0 chase, 1 cockpit)
static int CameraOf(World& w) { return static_cast<int>(Num(w.c.Send("hud2 threat"), "camera")); }

static std::string Trim(std::string s)
{
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' '))
        s.pop_back();
    return s;
}

// the checkout's commit and whether its tree is clean (git, from this program's folder's checkout)
static std::string Commit()
{
    std::string o;
    if (FILE* p = _popen(("git -C \"" + Root() + "\" rev-parse --short=9 HEAD 2>nul").c_str(), "r"))
    {
        char b[128];
        while (fgets(b, sizeof b, p))
            o += b;
        _pclose(p);
    }
    return Trim(o);
}

// ---------------------------------------------------------------- the live frame (the maintainer, 9 Dec 2026, of a plate with HUD 2 drawn
// over it: "This is still 'take old picture, edit it and paste new stuff on top' territory")
// A world made from the dev build (`make <N> dev`: FLvibed.dll and FLvibedLogic.dll, HUD 2's renderer in the logic) draws the scene and
// HUD 2 in one frame; `frame` reads that frame back as the game drew it, nothing added or pasted. HUD 2's settings (`live`, `hud`) are
// kept per world and sent again after each reload (the logic's state starts afresh). Before each frame the checkout's sources are
// looked at: a newer one the logic is built from is built (buildlock implquick: its changed sources only) and reloaded IN the world
// (`hot`) first; a newer one of the host part (FLvibed.dll: no reload) refuses the frame. The frame is read back in the device's
// Present before it is handed on (core\host\engine.cpp PresentHook): before ReShade and HD Edition's wrapper.
static std::string WorldExeDir(const World& w) { return WorldDir(w) + "\\Freelancer HD Edition\\EXE"; }
static long long FileTime(const std::string& p, long long* size = nullptr)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(p.c_str(), GetFileExInfoStandard, &a))
        return 0;
    if (size)
        *size = static_cast<long long>((static_cast<unsigned long long>(a.nFileSizeHigh) << 32) | a.nFileSizeLow);
    return static_cast<long long>((static_cast<unsigned long long>(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime);
}
static bool IsDevWorld(const World& w) { return FileTime(WorldExeDir(w) + "\\FLvibedLogic.dll") != 0; }

// the newest .cpp / .h under dir (and its folders when `deep`)
static void Newest(const std::string& dir, bool deep, long long& t, std::string& which)
{
    WIN32_FIND_DATAA f;
    const HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        const std::string n = f.cFileName, p = dir + "\\" + n;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (deep && n != "." && n != "..")
                Newest(p, true, t, which);
            continue;
        }
        const size_t dot = n.find_last_of('.');
        if (dot == std::string::npos || (_stricmp(n.c_str() + dot, ".cpp") && _stricmp(n.c_str() + dot, ".h")))
            continue;
        const long long ft = static_cast<long long>((static_cast<unsigned long long>(f.ftLastWriteTime.dwHighDateTime) << 32) | f.ftLastWriteTime.dwLowDateTime);
        if (ft > t)
            t = ft, which = p;
    } while (FindNextFileA(h, &f));
    FindClose(h);
}
// The sources' newest writes: the logic's (core\, every module's src\) and the host part's (core\host\, core\'s own files, the modules'
// src\host\ and display's src\: build.cmd :wraphost and :link)
struct Sources
{
    long long logic = 0, host = 0;
    std::string logicFile, hostFile;
};
static Sources LookSources()
{
    Sources s;
    const std::string r = Root();
    Newest(r + "\\core", true, s.logic, s.logicFile);
    Newest(r + "\\core\\host", true, s.host, s.hostFile);
    Newest(r + "\\core", false, s.host, s.hostFile);
    Newest(r + "\\modules\\display\\src", true, s.host, s.hostFile);
    WIN32_FIND_DATAA f;
    const HANDLE h = FindFirstFileA((r + "\\modules\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
            if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != '.')
            {
                Newest(r + "\\modules\\" + f.cFileName + "\\src", true, s.logic, s.logicFile);
                Newest(r + "\\modules\\" + f.cFileName + "\\src\\host", true, s.host, s.hostFile);
            }
        while (FindNextFileA(h, &f));
        FindClose(h);
    }
    return s;
}

// a debug command's answer that says it was not taken
static bool Refused(const std::string& r)
{
    return r.empty() || r.rfind("usage", 0) == 0 || r.find("unknown") != std::string::npos || r.find("FAILED") != std::string::npos ||
           r.find("refused") != std::string::npos || r.find("not a setting") != std::string::npos;
}
// HUD 2 drawn in the world: its settings sent again (after a start or a reload), then a few frames until the door says HUD 2 is the one
static void ApplyHud(World& w)
{
    for (const std::string& c : w.hud)
    {
        const std::string r = w.c.Send(c);
        if (Refused(r))
            throw std::runtime_error("'" + c + "' in " + w.name + ": " + Trim(r.substr(0, 200)));
    }
    StepUntil(w, 120, "HUD 2 selected (huddoor selected=hud2)", [&] { return Match(w.c.Send("huddoor"), "selected=hud2"); });
}

static std::string LastLines(const std::string& s, size_t n)
{
    size_t p = s.size();
    for (size_t i = 0; i < n && p > 0; ++i)
        p = s.find_last_of('\n', p - 1);
    return p == std::string::npos || p == 0 ? s : s.substr(p + 1);
}

// `hot <k|all>`: the logic built again from its changed sources (tools\build\buildlock.ps1 implquick, build.cmd), copied into each
// dev world and reloaded there (the debug command `reload`: core\loader.cpp, every module stopped and started on the new library),
// HUD 2's settings sent again. The build's and the reload's times are said.
static void Hot(const std::vector<int>& ks)
{
    const Sources src = LookSources();
    for (int k : ks)
        if (!IsDevWorld(Get(k)))
            throw std::runtime_error(Get(k).name + " is a release world (no logic DLL to reload): `stop " + std::to_string(k) + "`, `make <N> dev`, `live`");
    const double t0 = Now();
    std::string out, times;
    const int code = RunScript("implquick", out, "tools\\build\\buildlock.ps1"); // (a path: from the checkout's root, RunScript)
    const double tb = Now() - t0;
    benchlive::ReadAll(Root() + "\\build\\dev\\logic_quick_times.txt", times);
    std::replace(times.begin(), times.end(), '\n', ';');
    if (code)
        throw std::runtime_error("the logic did not build (tools\\build\\buildlock.ps1 implquick, exit " + std::to_string(code) + "):\n" + LastLines(out, 25));
    const std::string dll = Root() + "\\build\\dev\\FLvibedLogic.dll";
    long long size = 0, wsize = 0;
    const long long built = FileTime(dll, &size);
    for (int k : ks)
    {
        World& w = Get(k);
        const double t1 = Now();
        const std::string dst = WorldExeDir(w) + "\\FLvibedLogic.dll";
        const bool same = FileTime(dst, &wsize) == built && wsize == size;
        if (!same)
        {
            if (!CopyFileA(dll.c_str(), dst.c_str(), FALSE))
                throw std::runtime_error("cannot copy the logic into " + dst + " (" + std::to_string(GetLastError()) + ")");
            const std::string r = w.c.Send("reload", 60000);
            if (r.rfind("reloaded", 0) != 0)
                throw std::runtime_error("reload in " + w.name + ": " + Trim(r));
            ApplyHud(w);
        }
        w.logicSeen = std::max(w.logicSeen, src.logic);
        Say("hot %d: %s; the build %.1f s (%s), %s %.2f s", k, same ? "the world has this logic already" : "reloaded in the world", tb,
            Trim(times).c_str(), same ? "checked in" : "copied, reloaded and HUD 2's settings sent again in", Now() - t1);
    }
}

// Fresh before a frame: the host part older than the world's FLvibed.dll (else refused: no reload takes it), the logic reloaded when a
// newer source is found than the world's logic (or a hot already answered for)
static void Fresh(World& w)
{
    const Sources s = LookSources();
    const long long host = FileTime(WorldExeDir(w) + "\\FLvibed.dll");
    if (s.host > host)
        throw std::runtime_error(s.hostFile + " is newer than " + w.name + "'s FLvibed.dll (the host part: no reload takes it): `stop " +
                                 std::to_string(w.k) + "`, tools\\build\\buildlock.ps1 dev, `live` again");
    if (!IsDevWorld(w))
    {
        if (s.logic > host)
            throw std::runtime_error(s.logicFile + " is newer than " + w.name + "'s release build: a live world is the dev build's (`make <N> dev`, `live`)");
        return;
    }
    if (s.logic > std::max(FileTime(WorldExeDir(w) + "\\FLvibedLogic.dll"), w.logicSeen))
    {
        Say("frame %d: %s is newer than the world's logic: built and reloaded first", w.k, s.logicFile.c_str());
        Hot({w.k});
    }
}

// the camera by the game's own command (USER_COCKPIT_CAMERA_MODE), "" keeps it
static void View(World& w, const std::string& view)
{
    if (view.empty())
        return;
    if (view != "cockpit" && view != "third")
        throw std::runtime_error("the view is cockpit or third, not '" + view + "'");
    const int want = view == "cockpit" ? 1 : 0;
    // (a few frames first: hud2 threat's camera is the logic's own per-frame read, reset by a reload; right after one the
    // third view was missed twice, 9 Dec 2026; then up to 3 taps, each read after 30 frames)
    w.c.Step(10);
    for (int i = 0; i < 3 && CameraOf(w) != want; ++i)
    {
        w.c.Send("tap USER_COCKPIT_CAMERA_MODE");
        w.c.Step(30);
    }
    if (CameraOf(w) != want)
        throw std::runtime_error("the " + view + " view is not reached (hud2 threat camera=" + std::to_string(CameraOf(w)) + ")");
}

static long long Drawn(World& w) { return Num(w.c.Send("hud2 core status"), "drawn"); }

// The checks of a frame about to be read: HUD 2 selected and drawn by its renderer, the plate off (the whole picture)
static void ReadyForFrame(World& w)
{
    if (!Match(w.c.Send("huddoor"), "selected=hud2") || Trim(w.c.Send("hud2 core")) != "hud2 core 1")
        throw std::runtime_error("HUD 2 is not drawn in " + w.name + " (huddoor / hud2 core): `live` first");
    const std::string p = w.c.Send("engine plate off");
    if (p.rfind("engine plate off", 0) != 0)
        throw std::runtime_error("engine plate off: " + Trim(p));
}

// what a frame shows, beside it (<png>.txt)
static void FrameNote(World& w, const std::string& png, const std::string& view, int pw, int ph, long long drawn0, long long drawn1)
{
    std::string info, tap = w.c.Send("engine tap"), door = w.c.Send("huddoor");
    benchlive::ReadAll(Root() + "\\build\\dev\\build_info.txt", info);
    std::ofstream f(std::filesystem::u8path(png + ".txt"), std::ios::binary);
    f << "flbench live frame: the game's own frame (scene and HUD 2 drawn together), read back in Present before it is handed on (before "
         "ReShade)\nworld=" << w.name << " save=" << w.save << " view=" << (view.empty() ? "as it was" : view) << " size=" << pw << "x" << ph
      << " stepped=" << w.c.stepped << " camera=" << CameraOf(w) << "\nlogic=" << (IsDevWorld(w) ? "dev, reloadable" : "release")
      << "; the dev build's stamp: " << Trim(info.substr(0, info.find('\n'))) << "\nhud2 frames drawn " << drawn0 << " -> " << drawn1
      << "\n" << Trim(door.substr(0, door.find('\n'))) << "\nhud settings:";
    for (const std::string& c : w.hud)
        f << " " << c << ";";
    f << "\nthe frame's draws (engine tap; in-ui = the game's interface pass):\n";
    std::istringstream t(tap);
    for (std::string l; std::getline(t, l);)
        if (l.rfind("tap ", 0) == 0 || l.rfind("group ", 0) == 0)
            f << "  " << l << "\n";
}

// `frame <k> <out.png> [cockpit|third]`: the next frame of world k as the game drew it, fresh first (above); fails closed when HUD 2
// drew nothing in it
static void Frame(World& w, const std::string& png, const std::string& view)
{
    const double t0 = Now();
    Fresh(w);
    const double tf = Now();
    View(w, view);
    ReadyForFrame(w);
    w.c.Step(1);
    const long long d0 = Drawn(w);
    int pw = 0, ph = 0;
    Shot(w, png, pw, ph);
    const long long d1 = Drawn(w);
    if (d1 <= d0)
        throw std::runtime_error("HUD 2 drew nothing in the frame read (hud2 core status: " + Trim(w.c.Send("hud2 core status").substr(0, 200)) + ")");
    FrameNote(w, png, view, pw, ph, d0, d1);
    Say("frame %d: %s %dx%d (%s; the freshness look %.2f s, the frame %.2f s)", w.k, png.c_str(), pw, ph, view.empty() ? "the view as it was" : view.c_str(),
        tf - t0, Now() - tf);
}

// `clip <k> <frames> [cockpit|third] <out>`: that many frames in a row as the game drew them, into a film (<out>.mp4) or, a folder named,
// a PNG each (f0000.png ...); fails closed as `frame` does when HUD 2 did not draw in each
static void Clip(World& w, const std::string& dir, int n, const std::string& view)
{
    if (n < 1 || n > 3600)
        throw std::runtime_error("clip <k> <frames 1..3600> [cockpit|third] <out.mp4 | folder of a PNG a frame>");
    if (dir.size() > 4 && _stricmp(dir.c_str() + dir.size() - 4, ".mp4") == 0)
    {
        if (!w.reels.empty())
            throw std::runtime_error("clip: a film of this world is being taken (`film " + std::to_string(w.k) + " stop` first)");
        Fresh(w);
        View(w, view);
        ReadyForFrame(w);
        w.c.Step(1);
        const double t0 = Now();
        const long long d0 = Drawn(w);
        FilmStart(w, dir, 0, 0, 1, 0);
        w.c.Step(n);
        const std::string said = FilmStop(w);
        const long long d1 = Drawn(w);
        if (d1 - d0 < n)
            throw std::runtime_error("HUD 2 drew " + std::to_string(d1 - d0) + " of the clip's " + std::to_string(n) + " frames: " + dir);
        FrameNote(w, dir, view, 0, 0, d0, d1);
        Say("clip %d: %d frames in %.1f s; %s", w.k, n, Now() - t0, said.c_str());
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(dir), ec);
    char name[32];
    const double t0 = Now();
    Frame(w, dir + "\\f0000.png", view);
    for (int i = 1; i < n; ++i)
    {
        sprintf_s(name, "\\f%04d.png", i);
        int pw = 0, ph = 0;
        const long long d0 = Drawn(w);
        Shot(w, dir + name, pw, ph);
        if (Drawn(w) <= d0)
            throw std::runtime_error(std::string("HUD 2 drew nothing in the clip's frame ") + name);
    }
    const double ts = Now() - t0;
    Say("clip %d: %d frames in %.1f s (%.1f frames/s read back) into %s", w.k, n, ts, n / ts, dir.c_str());
}

// `live <k> <save> [WxH]`: world k showing the game at the save with HUD 2 drawn by the game (the dev build). Not started: made from
// the dev build when its folder holds another (no world may run then: `make` refreshes every world's folder), started on the real
// device with render on, sized (fixed from its first frame read: a readback forbids later Resets), HUD 2 selected (`set hud_style 2`
// and any `hud` settings), parked at the save, 60 frames stepped. Started already: parked again at the save.
static void Live(int k, const std::string& save, int wantW, int wantH)
{
    const double t0 = Now();
    auto it = g_worlds.find(k);
    if (it == g_worlds.end() || !it->second->pid || !it->second->c.Alive())
    {
        World probe;
        probe.name = "w" + g_instance + "_" + std::to_string(k);
        const long long host = FileTime(Root() + "\\build\\dev\\FLvibed.dll");
        if (!host || !FileTime(Root() + "\\build\\dev\\FLvibedLogic.dll"))
            throw std::runtime_error("no dev build: tools\\build\\buildlock.ps1 dev");
        if (!IsDevWorld(probe) || FileTime(WorldExeDir(probe) + "\\FLvibed.dll") != host)
        {
            for (auto& x : g_worlds)
                if (x.second->pid && x.second->c.Alive())
                    throw std::runtime_error(probe.name + "'s folder is not the dev build's and a world runs: `stop all`, then `make " +
                                             std::to_string(k + 1) + " dev`");
            std::string out;
            const int code = RunScript("-Op make -Instance " + g_instance + " -Worlds " + std::to_string(k + 1) + " -Dev", out);
            Say("%s", Trim(out).c_str());
            if (code)
                throw std::runtime_error(std::string(out.find("REFUSED (no-games mode)") != std::string::npos ? "REFUSED " : "") + "make dev failed");
        }
        StartOpt so;
        so.render = 1, so.nullDevice = false, so.sound = 0;
        Start(k, so);
        World& w = Get(k);
        const std::string sized = w.c.Send("engine size " + std::to_string(wantW) + " " + std::to_string(wantH));
        if (sized.find("SetupScreen ok") == std::string::npos)
            throw std::runtime_error("engine size: " + Trim(sized.substr(0, 200)));
        w.hud = {"set hud_style 2"};
        if (Refused(w.c.Send("set hud_style 2")))
            throw std::runtime_error("set hud_style 2 refused");
    }
    World& w = Get(k);
    Park(w, save);
    w.save = save;
    ApplyHud(w);
    w.c.Step(60);
    Say("live %d: %s at %s, HUD 2 drawn by the game; %.1f s", k, w.name.c_str(), save.c_str(), Now() - t0);
}

// `flbench scene`: the game's own frames at a save with HUD 2 drawn by the game in them (the live frame above; nothing composited): per
// size one dev world (`live`: a shot's readback forbids the next Reset), HUD 2's settings (--hud), stepped n frames, then per view the
// camera by the game's own command and the frame read (and --clip frames in a row); the world ends after its last frame.
static int SceneMain(int argc, char** argv)
{
    std::string save, out, views = "both";
    std::vector<std::pair<int, int>> sizes;
    std::vector<std::string> hudCmds;
    int frames = 120, clip = 0;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--save")
            save = next();
        else if (a == "--frames")
            frames = atoi(next().c_str());
        else if (a == "--size")
        {
            int w = 0, h = 0;
            if (sscanf_s(next().c_str(), "%dx%d", &w, &h) != 2 || w < 640 || h < 480 || w > 7680 || h > 4320)
                return fprintf(stderr, "flbench scene: --size WxH (640x480 .. 7680x4320)\n"), 1;
            sizes.push_back({w, h});
        }
        else if (a == "--view")
            views = next();
        else if (a == "--out")
            out = next();
        else if (a == "--instance")
            g_instance = next();
        else if (a == "--hud")
            hudCmds.push_back(next());
        else if (a == "--clip")
            clip = atoi(next().c_str());
        else
            save.clear(), i = argc; // (the usage below)
    }
    if (save.empty() || save.find_first_of("\\/: ") != std::string::npos || frames < 1 || frames > 36000 || clip < 0 || clip > 3600 ||
        (views != "cockpit" && views != "third" && views != "both") || !std::regex_match(g_instance, std::regex("\\d{1,2}")))
        return fprintf(stderr, "usage: flbench scene --save <name> [--frames <n, 120>] [--size WxH]... (1920x1080) [--view cockpit|third|both] "
                               "[--hud \"<debug command>\"]... [--clip <frames>] [--out <folder>] [--instance <n, 37>]\n"),
               1;
    if (sizes.empty())
        sizes.push_back({1920, 1080});
    std::vector<std::string> viewList = views == "both" ? std::vector<std::string>{"cockpit", "third"} : std::vector<std::string>{views};
    const std::string saveTag = save.substr(0, save.find('.'));
    const std::string commit = Commit();
    if (out.empty())
    {
        SYSTEMTIME t;
        GetLocalTime(&t);
        char stamp[32];
        sprintf_s(stamp, "%04u%02u%02u_%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        out = classic::ScratchRoot() + "\\scenes\\" + stamp + "_" + saveTag;
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(out), ec);
    Say("scene: save %s, %d frames, view %s, checkout %s: the game's own frames from the dev build (HUD 2 drawn by the game; nothing composited)",
        save.c_str(), frames, views.c_str(), commit.c_str());
    const double tAll = Now();
    int failed = 0;
    for (const auto& sz : sizes)
    {
        const double t0 = Now();
        char tag[32];
        sprintf_s(tag, "%dx%d", sz.first, sz.second);
        try
        {
            Live(0, save, sz.first, sz.second);
            World& w = Get(0);
            for (const std::string& c : hudCmds)
            {
                const std::string r = w.c.Send(c);
                if (Refused(r))
                    throw std::runtime_error("--hud '" + c + "': " + Trim(r.substr(0, 200)));
                w.hud.push_back(c);
            }
            w.c.Step(frames);
            for (const std::string& view : viewList)
            {
                const std::string name = saveTag + "_" + view + "_" + tag;
                const std::string scene = out + "\\scene_" + name + ".png";
                Frame(w, scene, view);
                if (clip)
                    Clip(w, out + "\\clip_" + name + ".mp4", clip, view);
            }
            const std::string fonts = (TerminateProcess(w.c.proc, 0), WaitForSingleObject(w.c.proc, 15000), ReleaseFonts(w.name));
            w.c.Close();
            w.pid = 0;
            Say("scene %s: the world ended (%s); %.1f s for this size", tag, fonts.c_str(), Now() - t0);
        }
        catch (const std::exception& e)
        {
            ++failed;
            Say("scene %s: FAILED: %s", tag, e.what());
            if (std::string(e.what()).find("REFUSED") != std::string::npos)
                break;
        }
        for (auto& x : g_worlds) // (a failed size's world ends before the next starts: one held world at a time)
            if (x.second->c.proc && x.second->pid)
            {
                TerminateProcess(x.second->c.proc, 0), WaitForSingleObject(x.second->c.proc, 15000);
                Say("scene: the world ended after a failure (%s)", ReleaseFonts(x.second->name).c_str());
                x.second->c.Close(), x.second->pid = 0;
            }
        g_worlds.clear();
    }
    if (g_job)
        CloseHandle(g_job), g_job = nullptr;
    Say("scene: %s in %.1f s; the pictures in %s", failed ? "FAILED" : "done", Now() - tAll, out.c_str());
    return failed ? 1 : 0;
}

static uint32_t Button(const std::string& b)
{
    static const std::map<std::string, uint32_t> m = {{"Up", 0x1},    {"Down", 0x2},   {"Left", 0x4},   {"Right", 0x8},    {"Start", 0x10},
                                                      {"Back", 0x20},  {"LS", 0x40},    {"RS", 0x80},    {"LB", 0x100},     {"RB", 0x200},
                                                      {"A", 0x1000},   {"B", 0x2000},   {"X", 0x4000},   {"Y", 0x8000},
                                                      {"LT", kPadLt},  {"RT", kPadRt},  {"RsUp", kPadRsUp}, {"RsDown", kPadRsDown}, {"none", 0}};
    auto it = m.find(b);
    if (it == m.end())
        throw std::runtime_error("unknown button " + b);
    return it->second;
}

// ---------------------------------------------------------------- the verbs
static int g_failed = 0;
static double g_clock = 0;

static void Verb(const std::string& line)
{
    std::istringstream in(line);
    std::string verb, a1;
    in >> verb;
    if (verb.empty() || verb[0] == '#')
        return;
    auto rest = [&] {
        std::string r;
        std::getline(in, r);
        while (!r.empty() && r[0] == ' ')
            r.erase(0, 1);
        return r;
    };
    if (verb == "make")
    {
        in >> a1;
        // (`make <N> [dev] [install=<prepared install> first=<k>]`: R1-6, worlds k.. from another install, world.ps1 -Install)
        const std::string opts = " " + rest() + " ";
        std::string more = opts.find(" dev ") != std::string::npos ? " -Dev" : "";
        std::smatch m;
        if (std::regex_search(opts, m, std::regex("\\binstall=([a-z0-9_]+)")))
            more += " -Install " + m[1].str();
        if (std::regex_search(opts, m, std::regex("\\bfirst=(\\d+)")))
            more += " -First " + m[1].str();
        std::string out;
        const int code = RunScript("-Op make -Instance " + g_instance + " -Worlds " + std::to_string(atoi(a1.c_str())) + more, out);
        Say("%s", out.c_str());
        if (code)
            throw std::runtime_error("make failed (exit " + std::to_string(code) + ")");
    }
    else if (verb == "start")
    {
        in >> a1;
        const std::string opts = " " + rest() + " ";
        StartOpt so;
        so.render = opts.find(" render=1 ") != std::string::npos ? 1 : 0;
        so.nullDevice = so.render == 0 && opts.find(" device=real ") == std::string::npos;
        so.sound = opts.find(" sound=1 ") != std::string::npos ? 1 : 0;
        so.early = opts.find(" early=0 ") == std::string::npos;
        so.testMod = opts.find(" testmod=1 ") != std::string::npos;
        std::smatch sm;
        if (std::regex_search(opts, sm, std::regex(" picks=(-|[a-z0-9_:,]+) ")))
            so.picks = sm[1].str();
        else if (opts.find(" picks=") != std::string::npos)
            throw std::runtime_error("start: picks=<choice>:<value>,... or picks=- (core\\game\\choices\\rows.h)");
        if (std::regex_search(opts, sm, std::regex(" size=(\\d{3,4})x(\\d{3,4}) ")))
            so.size = sm[1].str() + "x" + sm[2].str();
        else if (opts.find(" size=") != std::string::npos)
            throw std::runtime_error("start: size=<w>x<h> (e.g. size=1280x800)");
        const auto ks = Which(a1);
        const double t0 = Now();
        const std::string err = Each(ks, [&](int k) { Start(k, so); });
        for (int k : ks)
            if (g_worlds.count(k) && g_worlds[k]->pid && g_worlds[k]->started >= t0) // (only the worlds this start made: a failed one keeps a stopped entry)
                Say("start %d: %s pid %lu, main menu after %.1f s (render %s, device %s, sound %s, size %s)", k, g_worlds[k]->name.c_str(), g_worlds[k]->pid,
                    g_worlds[k]->menuS, so.render ? "on" : "off", so.nullDevice ? "null" : "real", so.sound ? "loaded" : "not loaded",
                    so.size.empty() ? "the instance's" : so.size.c_str());
        Say("start %s: %.1f s wall for %zu world(s)", a1.c_str(), Now() - t0, ks.size());
        if (!err.empty())
            throw std::runtime_error(err);
    }
    else if (verb == "park")
    {
        in >> a1;
        const std::string save = rest();
        const auto ks = Which(a1);
        const double t0 = Now();
        const std::string err = Each(ks, [&](int k) { Park(Get(k), save); });
        Say("park %s: %.1f s wall for %zu world(s)", a1.c_str(), Now() - t0, ks.size());
        if (!err.empty())
            throw std::runtime_error(err);
    }
    else if (verb == "hold" || verb == "run")
    {
        in >> a1;
        World& w = Get(atoi(a1.c_str()));
        if (verb == "hold")
            w.c.Hold(), w.held = true;
        else
            w.c.Send("engine run"), w.held = false;
        Say("%s %s: ok", verb.c_str(), a1.c_str());
    }
    else if (verb == "step")
    {
        int n = 0;
        in >> a1 >> n;
        const auto ks = Which(a1);
        std::map<int, double> wall, cpu;
        std::mutex wm;
        const double t0 = Now();
        const std::string err = Each(ks, [&](int k) {
            World& w = Get(k);
            const double c0 = CpuSeconds(w), s = Now();
            w.c.Step(n);
            const double t = Now() - s, c = CpuSeconds(w) - c0;
            std::lock_guard<std::mutex> l(wm);
            wall[k] = t, cpu[k] = c;
        });
        const double all = Now() - t0;
        double cpuAll = 0;
        for (auto& x : wall)
        {
            cpuAll += cpu[x.first];
            Say("step %d: %d frames in %.3f s wall = %.1f frames/s = x%.2f of 1x (60 frames/s); the world's CPU %.3f s = %.1f frames per CPU second",
                x.first, n, x.second, n / x.second, n / x.second / 60.0, cpu[x.first], cpu[x.first] > 0 ? n / cpu[x.first] : 0.0);
        }
        if (ks.size() > 1)
            Say("step %s: %zu worlds x %d frames in %.3f s wall = %.1f frames/s together = x%.2f of one 1x game; the worlds' CPU %.3f s = %.1f frames "
                "per CPU second",
                a1.c_str(), ks.size(), n, all, ks.size() * n / all, ks.size() * n / all / 60.0, cpuAll, cpuAll > 0 ? ks.size() * n / cpuAll : 0.0);
        if (!err.empty())
            throw std::runtime_error(err);
    }
    else if (verb == "read")
    {
        in >> a1;
        const std::string cmd = rest();
        Say("read %s %s:\n%s", a1.c_str(), cmd.c_str(), Get(atoi(a1.c_str())).c.Send(cmd).c_str());
    }
    else if (verb == "subs")
    {
        in >> a1;
        const std::string cmd = rest();
        World& w = Get(atoi(a1.c_str()));
        if (!w.subs.v || w.subs.pid != w.c.pid || !w.subs.Alive())
            if (const std::string no = w.subs.Open(w.name, w.c.pid, kSubtitlesChan); !no.empty())
                throw std::runtime_error("subs " + a1 + ": the subtitles' channel: " + no + " (the subtitles module not in this world?)");
        Say("subs %s %s:\n%s", a1.c_str(), cmd.c_str(), w.subs.Send(cmd).c_str());
    }
    else if (verb == "press")
    {
        std::string b;
        int frames = 2;
        in >> a1 >> b >> frames;
        World& w = Get(atoi(a1.c_str()));
        w.c.Pad(Button(b));
        w.c.Step(std::max(1, frames));
        w.c.Pad(0);
        w.c.Step(2);
        Say("press %s %s: %d frames", a1.c_str(), b.c_str(), frames);
    }
    else if (verb == "pad")
    {
        std::string b, more;
        in >> a1 >> b;
        uint32_t mask = 0;
        std::istringstream each(b);
        for (std::string one; std::getline(each, one, '+');)
            mask |= Button(one);
        float stick[4] = {};
        while (in >> more)
        {
            const bool left = more.rfind("ls=", 0) == 0;
            float* s = stick + (left ? 0 : 2);
            if ((!left && more.rfind("rs=", 0) != 0) || sscanf_s(more.c_str() + 3, "%f,%f", &s[0], &s[1]) != 2)
                throw std::runtime_error("pad <k> <button>[+<button>...]|none [ls=<x>,<y>] [rs=<x>,<y>]: " + more);
        }
        World& w = Get(atoi(a1.c_str()));
        w.c.Pad(mask), w.c.Sticks(stick);
        Say("pad %s %s: down until the next press or pad", a1.c_str(), b.c_str());
    }
    else if (verb == "until")
    {
        int max = 0;
        std::string re;
        in >> a1 >> max >> re;
        const std::string cmd = rest();
        World& w = Get(atoi(a1.c_str()));
        std::string last;
        const int n = StepUntil(w, max, ("/" + re + "/ on '" + cmd + "'").c_str(), [&] { last = w.c.Send(cmd); return Match(last, re.c_str()); });
        Say("until %s: %d frames; %s", a1.c_str(), n, last.substr(0, 200).c_str());
    }
    else if (verb == "render")
    {
        std::string how;
        in >> a1 >> how;
        for (int k : Which(a1))
            Say("render %d: %s", k, Get(k).c.Send("engine render " + how).c_str());
    }
    else if (verb == "live")
    {
        std::string save, size;
        in >> a1 >> save >> size;
        int sw = 1920, sh = 1080;
        if (save.empty() || (!size.empty() && (sscanf_s(size.c_str(), "%dx%d", &sw, &sh) != 2 || sw < 640 || sh < 480 || sw > 7680 || sh > 4320)))
            throw std::runtime_error("live <k> <save> [WxH, 640x480 .. 7680x4320; 1920x1080]");
        Live(atoi(a1.c_str()), save, sw, sh);
    }
    else if (verb == "hud")
    {
        in >> a1;
        const std::string cmd = rest();
        for (int k : Which(a1))
        {
            World& w = Get(k);
            if (cmd == "list" || cmd.empty())
            {
                std::string l;
                for (const std::string& c : w.hud)
                    l += " " + c + ";";
                Say("hud %d:%s", k, l.c_str());
                continue;
            }
            const std::string r = w.c.Send(cmd);
            if (Refused(r))
                throw std::runtime_error("'" + cmd + "' in " + w.name + ": " + Trim(r.substr(0, 200)));
            w.hud.push_back(cmd);
            Say("hud %d: %s (kept: sent again after each reload)", k, Trim(r.substr(0, 200)).c_str());
        }
    }
    else if (verb == "hot")
    {
        in >> a1;
        Hot(Which(a1));
    }
    else if (verb == "frame" || verb == "clip")
    {
        // (the path last: it may hold spaces)
        std::string n, view;
        in >> a1;
        if (verb == "clip")
            in >> n;
        std::string out = rest();
        for (const char* v : {"cockpit ", "third "})
            if (out.rfind(v, 0) == 0)
                view = std::string(v, strlen(v) - 1), out = out.substr(strlen(v));
        if (out.empty() || (verb == "frame" && (out.size() < 5 || _stricmp(out.c_str() + out.size() - 4, ".png") != 0)))
            throw std::runtime_error("frame <k> [cockpit|third] <out.png> | clip <k> <frames> [cockpit|third] <out.mp4 | folder>");
        World& w = Get(atoi(a1.c_str()));
        if (verb == "frame")
            Frame(w, out, view);
        else
            Clip(w, out, atoi(n.c_str()), view);
    }
    else if (verb == "film")
    {
        in >> a1;
        World& w = Get(atoi(a1.c_str()));
        const std::string how = rest();
        if (how == "stop")
            return Say("film %d: %s", w.k, FilmStop(w).c_str());
        std::smatch m; // (the path may hold spaces: it ends at its .mp4)
        if (!std::regex_match(how, m, std::regex("(.+\\.mp4)(?: +(\\d+)x(\\d+))?(?: +every=(\\d+) +from=(\\d+))?", std::regex::icase)))
            throw std::runtime_error("film <k> <out.mp4> [<W>x<H>] [every=<n> from=<i>] | film <k> stop");
        const auto num = [&](int i, int def) { return m[i].matched ? atoi(m[i].str().c_str()) : def; };
        const int every = num(4, 1), from = num(5, 0);
        if (every < 1 || from >= every)
            throw std::runtime_error("film: from=<i> is 0 .. every - 1");
        FilmStart(w, m[1].str(), num(2, 0), num(3, 0), every, from);
        Say("film %d: from the next step, %s", w.k, m[1].str().c_str());
    }
    else if (verb == "plate")
    {
        std::string how;
        in >> a1 >> how;
        Say("plate %s: %s", a1.c_str(), Trim(Get(atoi(a1.c_str())).c.Send("engine plate " + how)).c_str());
    }
    else if (verb == "shot")
    {
        in >> a1;
        const std::string png = rest();
        if (png.size() < 5 || _stricmp(png.c_str() + png.size() - 4, ".png") != 0)
            throw std::runtime_error("shot <k> <out.png>");
        int w = 0, h = 0;
        Shot(Get(atoi(a1.c_str())), png, w, h);
        Say("shot %s: %s %dx%d", a1.c_str(), png.c_str(), w, h);
    }
    else if (verb == "clock")
    {
        const std::string label = rest();
        const double t = Now();
        if (label != "-")
            Say("clock %s: %.3f s wall", label.c_str(), t - g_clock);
        g_clock = t;
    }
    else if (verb == "pagecheck")
    {
        in >> a1;
        PageCheck(Get(atoi(a1.c_str())));
    }
    else if (verb == "buy")
    {
        in >> a1;
        if (!Buy(Get(atoi(a1.c_str()))))
            ++g_failed;
    }
    else if (verb == "drive")
    {
        // the press drive's rows on this world (tools\bench\engine\press_drive.ps1 -World: the game nets' rows it carries, each judged on
        // stepped frames); the drive loads each row's save itself and leaves the world held; exit 0 passes, 1 (a check failed) and 6
        // (cannot judge) fail the verb
        std::string rows;
        in >> a1 >> rows;
        const std::string out = rest();
        if (rows.empty() || out.empty())
            throw std::runtime_error("drive <k> <row,row,...> <out folder> (the lane's scratch: research\\experience is shared)");
        World& w = Get(atoi(a1.c_str()));
        const double t0 = Now();
        std::string text;
        const int code = RunScript("-Instance " + g_instance + " -World " + w.name + " -WorldPid " + std::to_string(w.pid) + " -Rows " + rows +
                                       " -Out \"" + out + "\"",
                                   text, "press_drive.ps1");
        // the drive held it again at its end; this program's view of the world follows (a stale `held` would make the next park wait)
        w.held = false;
        if (w.c.Alive())
            w.c.Hold(), w.held = true;
        Say("drive %s %s (exit %d, %.1f s wall):\n%s", a1.c_str(), rows.c_str(), code, Now() - t0,
            text.size() > 12000 ? text.substr(text.size() - 12000).c_str() : text.c_str());
        if (code)
            ++g_failed;
    }
    else if (verb == "net" || verb == "nets")
    {
        // a game net's OWN script on a world (tools\test\harness\world_net.ps1: tests\game\<net>.ps1 under the harness's world mode,
        // tools\test\harness\flworld.ps1, at the world's size); `nets` runs each world's list in turn and the worlds at once. Each net's
        // folder <out>\<net>_<world>; the world held again after it; a net that exits non-zero fails the verb
        std::vector<int> ks;
        std::map<int, std::vector<std::string>> todo;
        std::string out;
        // a net: its name in tools\test\nets_reach.psd1 Nets, optionally @<w>x<h>[,<w>x<h>] (only those of its sizes) and #<row>[,<row>]
        // (only those of its rows: the net's own -Row)
        const std::regex netName("[a-z0-9_]{1,32}(@\\d{3,4}x\\d{3,4}(,\\d{3,4}x\\d{3,4})*)?(#[a-z0-9]{1,16}(,[a-z0-9]{1,16})*)?");
        if (verb == "net")
        {
            std::string name;
            in >> a1 >> name;
            out = rest();
            if (name.empty() || out.empty() || !std::regex_match(name, netName))
                throw std::runtime_error("net <k> <net>[@<w>x<h>[,...]] <out folder> (a game net of tools\\test\\nets_reach.psd1 Nets)");
            ks.push_back(atoi(a1.c_str()));
            todo[ks[0]].push_back(name);
        }
        else
        {
            // the tokens <k>:<net>[+<net>...] first, then the folder (the rest of the line: it may hold spaces)
            for (;;)
            {
                const auto at = in.tellg();
                std::string t;
                if (!(in >> t) || !std::regex_match(t, std::regex("\\d{1,2}:.+")))
                {
                    in.clear();
                    in.seekg(at);
                    break;
                }
                const size_t c = t.find(':');
                const int k = atoi(t.substr(0, c).c_str());
                if (todo.count(k))
                    throw std::runtime_error("nets: world " + std::to_string(k) + " named twice (its nets: one token, joined by +)");
                ks.push_back(k);
                std::stringstream ns(t.substr(c + 1));
                for (std::string n; std::getline(ns, n, '+');)
                {
                    if (!std::regex_match(n, netName))
                        throw std::runtime_error("nets: '" + n + "' is not a net's name");
                    todo[k].push_back(n);
                }
            }
            out = rest();
            if (out.empty() || ks.empty())
                throw std::runtime_error("nets <k>:<net>[+<net>...] ... <out folder>");
        }
        if (out.find_first_of("\"\r\n") != std::string::npos)
            throw std::runtime_error("net: the folder is one line with no quote");
        for (int k : ks)
            Get(k); // every world started before any net runs
        std::atomic<int> bad{0};
        const double t0 = Now();
        const std::string err = Each(ks, [&](int k) {
            for (const std::string& n : todo[k])
            {
                const double t1 = Now();
                std::string text;
                const size_t hash = n.find('#'), sign = n.find('@');
                const std::string base = n.substr(0, hash), rows = hash == std::string::npos ? "" : n.substr(hash + 1);
                const std::string name = base.substr(0, sign), sizes = sign == std::string::npos ? "" : base.substr(sign + 1);
                World& w = Get(k);
                std::string dir = n + "_" + w.name;
                std::replace(dir.begin(), dir.end(), '@', '_');
                std::replace(dir.begin(), dir.end(), '#', '_');
                std::replace(dir.begin(), dir.end(), ',', '_');
                // the net's cold starts (Restart above): its request restart.req in the world's folder, the answer restart.done ("pid <n>"
                // or "error <why>"), each written whole (a temporary file renamed)
                const std::string wdir = Worlds() + w.name + "\\";
                DeleteFileA((wdir + "restart.req").c_str());
                DeleteFileA((wdir + "restart.done").c_str());
                const std::function<void()> idle = [&] {
                    const std::string reqPath = wdir + "restart.req";
                    if (GetFileAttributesA(reqPath.c_str()) == INVALID_FILE_ATTRIBUTES)
                        return;
                    std::string req, answer;
                    {
                        std::ifstream f(reqPath, std::ios::binary);
                        req.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
                    }
                    DeleteFileA(reqPath.c_str());
                    const double tr = Now();
                    try
                    {
                        answer = "pid " + std::to_string(Restart(w, req));
                        Say("net %d %s: world %s started again in %.1f s, pid %lu", k, n.c_str(), w.name.c_str(), Now() - tr, w.pid);
                    }
                    catch (const std::exception& e)
                    {
                        answer = std::string("error ") + e.what();
                        std::replace(answer.begin(), answer.end(), '\r', ' ');
                        std::replace(answer.begin(), answer.end(), '\n', ' ');
                        Say("net %d %s: world %s restart failed: %s", k, n.c_str(), w.name.c_str(), answer.substr(0, 300).c_str());
                    }
                    {
                        std::ofstream f(wdir + "restart.done.tmp", std::ios::binary | std::ios::trunc);
                        f << answer << "\n";
                    }
                    MoveFileExA((wdir + "restart.done.tmp").c_str(), (wdir + "restart.done").c_str(), MOVEFILE_REPLACE_EXISTING);
                };
                const int code = RunScript("-Instance " + g_instance + " -World " + w.name + " -WorldPid " + std::to_string(w.pid) + " -Net " + name +
                                               (sizes.empty() ? "" : " -Sizes " + sizes) + (rows.empty() ? "" : " -Rows " + rows) + " -Out \"" + out + "\\" + dir + "\"",
                                           text, "tools\\test\\harness\\world_net.ps1", idle);
                DeleteFileA((wdir + "restart.done").c_str());
                w.held = false;
                if (w.c.Alive())
                    w.c.Hold(), w.held = true;
                // the net's last lines (its whole output: <out>\<net>_<world>\run.log)
                size_t at = text.size();
                for (int lines = 0; at > 0 && lines < 14; --at)
                    if (text[at - 1] == '\n' && at != text.size())
                        ++lines;
                const std::string tail = text.substr(at, 3500);
                Say("net %d %s (exit %d, %.1f s wall):\n%s", k, n.c_str(), code, Now() - t1, tail.c_str());
                if (code)
                    ++bad;
                if (!w.c.Alive())
                    throw std::runtime_error(n + ": " + w.c.Exit());
            }
        });
        Say("%s: %zu world(s), %.1f s wall; %d net(s) failed", verb.c_str(), ks.size(), Now() - t0, bad.load());
        g_failed += bad.load();
        if (!err.empty())
            throw std::runtime_error(err);
    }
    else if (verb == "check" || verb == "e1")
    {
        std::string out, args;
        if (verb == "check")
        {
            in >> a1;
            args = "-Op check -World " + Get(atoi(a1.c_str())).name;
        }
        else
        {
            std::string r;
            in >> r;
            args = "-Op e1 -Instance " + g_instance + " -BenchPid " + std::to_string(GetCurrentProcessId()) + " -Render " + r + " -Out \"" + rest() + "\"";
        }
        const int code = RunScript(args, out);
        Say("%s (exit %d):\n%s", verb.c_str(), code, out.size() > 6000 ? out.substr(out.size() - 6000).c_str() : out.c_str());
        if (code || out.find("FAILED") != std::string::npos)
            ++g_failed;
    }
    else if (verb == "load")
        Load();
    else if (verb == "cpuwatch")
    {
        int n = 600;
        in >> a1 >> n;
        CpuWatch(Get(atoi(a1.c_str())), std::max(1, n));
    }
    else if (verb == "settle")
    {
        int n = 6000;
        in >> a1 >> n;
        for (int k : Which(a1))
            Settle(Get(k), std::max(60, n));
    }
    else if (verb == "mem")
    {
        in >> a1;
        for (int k : Which(a1))
            Mem(Get(k));
    }
    else if (verb == "stop")
    {
        in >> a1;
        for (int k : Which(a1))
        {
            World& w = Get(k);
            if (!w.reels.empty())
                Say("film %d: %s", k, FilmStop(w).c_str());
            if (w.c.proc)
                TerminateProcess(w.c.proc, 0), WaitForSingleObject(w.c.proc, 15000);
            const std::string fonts = ReleaseFonts(w.name);
            Say("stop %d: ended; %s", k, fonts.c_str());
            if (fonts.find("HELD") != std::string::npos)
                ++g_failed;
            w.c.Close();
            w.pid = 0;
        }
    }
    else
        throw std::runtime_error("unknown verb '" + verb + "' (tools\\bench\\world.cpp's header lists them)");
}

int Main(int argc, char** argv)
{
    if (argc < 3)
        return fprintf(stderr, "usage: flbench world <script file | -> [--instance <n>]   (verbs: tools\\bench\\world.cpp)\n"), 1;
    for (int i = 3; i < argc; ++i)
        if (std::string(argv[i]) == "--instance" && i + 1 < argc)
            g_instance = argv[++i];
    if (!std::regex_match(g_instance, std::regex("\\d{1,2}")))
        return fprintf(stderr, "flbench world: --instance <a lane's numbered instance>\n"), 1;
    std::ifstream f;
    std::istream* in = &std::cin;
    if (std::string(argv[2]) != "-")
    {
        f.open(argv[2]);
        if (!f)
            return fprintf(stderr, "flbench world: cannot read %s\n", argv[2]), 1;
        in = &f;
    }
    g_clock = Now();
    int code = 0;
    std::string line;
    while (std::getline(*in, line))
    {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        Say("> %s", line.c_str());
        try
        {
            Verb(line);
        }
        catch (const std::exception& e)
        {
            const std::string m = e.what();
            Say("FAILED %s: %s", line.c_str(), m.c_str());
            ++g_failed;
            // The per-world wrapper prefixes "world <k>: ", so look for the gate's own words anywhere in the message.
            if (m.find("REFUSED (no-games mode)") != std::string::npos)
            {
                code = 7;
                break;
            }
            if (line.rfind("start", 0) == 0 || line.rfind("make", 0) == 0)
                break;
        }
    }
    for (auto& w : g_worlds)
        if (w.second->c.proc && w.second->pid)
        {
            TerminateProcess(w.second->c.proc, 0);
            WaitForSingleObject(w.second->c.proc, 15000);
            const std::string fonts = ReleaseFonts(w.second->name);
            Say("end %d: ended; %s", w.first, fonts.c_str());
            if (fonts.find("HELD") != std::string::npos && !code)
                ++g_failed;
        }
    if (g_job)
        CloseHandle(g_job);
    return code ? code : g_failed ? 1 : 0;
}
} // namespace benchworld
