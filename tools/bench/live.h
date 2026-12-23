// The bench's live adapter (plan_050 unit 6): HUD 2's new model (modules\hud\src\h2\h2_model.h) read from its text
// (h2_text.h) - the game's, written after every stepped frame of a held hidden copy of the installed game
// (tools\bench\engine\live_model.ps1: the game side's `hud2 model`, modules\hud\src\h2_gamefill.h), or a made-up case (a
// text file: tests\unit\fixtures\hud2core\, research\experience\bench\h2cases\). A fact the text does not name stays UNKNOWN
// and is listed as such; a text that does not read (h2_text.h's fail-closed reader) or a game text cut short (its end line)
// is refused, never shown in part.
// Used by the window's server (serve.cpp: /api/live*, the Live place, web\bench_live.js) and `flbench live` (bench.cpp: the
// same without the window, the model as text). The picture: HUD 2's new renderer (hud2core B4, h2_frame.h, drawn by
// tools\bench\h2core.cpp) as a PNG in the answer.
// The model's side (its text read, its facts, its picture: live_model.h) is in HUD 2's reloadable library since hotcore
// (9 Dec 2026): this header includes no header of the renderer, so the program does not either; it hands the text over
// through ModelJson / ModelText below (core\core_proxy.cpp: the library's table) and takes text back.
#pragma once
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace benchlive
{
// A model's text read (`game`: the game side's text, which must end with its own "# end lines=<n>"), answered as the
// window's JSON (its facts, its picture drawn with `install`: `havePic` the key of the picture the asker holds) or as text for
// agents (its text as h2_text.h writes it, then every unknown fact named). False and why when the text is refused. In HUD 2's
// library (core\h2_lib.cpp); the program's are calls through the library's table (core\core_proxy.cpp).
bool ModelJson(const std::string& text, bool game, const std::string& install, const std::string& havePic, std::string& json, std::string& why);
bool ModelText(const std::string& text, bool game, std::string& out, std::string& why);

inline bool ReadAll(const std::string& path, std::string& out)
{
    std::ifstream f(std::filesystem::path(path), std::ios::binary);
    if (!f)
        return false;
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return true;
}

inline std::string Esc(const std::string& s) // a JSON string
{
    std::string o = "\"";
    for (unsigned char c : s)
    {
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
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

inline std::string Base64(const std::string& b)
{
    static constexpr char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    o.reserve((b.size() + 2) / 3 * 4);
    for (size_t i = 0; i < b.size(); i += 3)
    {
        const uint32_t n = static_cast<uint8_t>(b[i]) << 16 | (i + 1 < b.size() ? static_cast<uint8_t>(b[i + 1]) << 8 : 0) |
                           (i + 2 < b.size() ? static_cast<uint8_t>(b[i + 2]) : 0);
        o += k[n >> 18 & 63], o += k[n >> 12 & 63], o += i + 1 < b.size() ? k[n >> 6 & 63] : '=', o += i + 2 < b.size() ? k[n & 63] : '=';
    }
    return o;
}

// a text's key (FNV-1a 64, hex): what the window holds, named back so an unchanged answer is not sent again
inline std::string Key(const std::string& s)
{
    unsigned long long h = 14695981039346656037ull;
    for (unsigned char c : s)
        h = (h ^ c) * 1099511628211ull;
    char b[20];
    snprintf(b, sizeof b, "%016llx", h);
    return b;
}

// ---- the made-up cases: the fixtures in git, then the user's own (git-ignored)
inline std::vector<std::string> CaseDirs(const std::string& root)
{
    return {root + "tests\\unit\\fixtures\\hud2core", root + "research\\experience\\bench\\h2cases"};
}
inline std::vector<std::pair<std::string, std::string>> Cases(const std::string& root) // name, file
{
    std::vector<std::pair<std::string, std::string>> out;
    for (const std::string& d : CaseDirs(root))
    {
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(d), ec))
            if (e.is_regular_file() && e.path().extension() == ".txt")
                out.push_back({e.path().stem().string(), e.path().string()});
    }
    return out;
}

// ---- the session (live_model.ps1): one at a time per server, its tree in a job of this process (the engine joins it by its
// name, e0_watch.cs HoldInProveJob); `flbench live`'s is killed with it, the window's ends itself when the server ends
struct Session
{
    std::string out;      // its folder
    std::string instance, save;
    HANDLE process = nullptr, job = nullptr;
};
inline Session& Current()
{
    static Session s; // (the server's one session)
    return s;
}
inline bool Running(const Session& s)
{
    return s.process && WaitForSingleObject(s.process, 0) == WAIT_TIMEOUT;
}
inline bool SafeArg(const std::string& s) // a value placed on the script's command line: no quote, no switch, no path
{
    if (s.empty() || s.size() > 80 || s[0] == '-')
        return false;
    for (char c : s)
        if (!(isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == ' ' || c == '-'))
            return false;
    return true;
}
inline std::wstring Wide(const std::string& s)
{
    std::wstring w;
    if (s.empty())
        return w;
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    w.resize(static_cast<size_t>(n));
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
inline std::string Script(const std::string& root) { return root + "tools\\bench\\engine\\live_model.ps1"; }

// The script started hidden in a new job of this process, its output to `console`; `wait`: until it ends (its exit code;
// the job kills what is left with this process), else at once (0 started). False: nothing started, `why`. `script`: another
// engine script than live_model.ps1 (rules.h: press_drive.ps1's rule rows).
inline bool Spawn(const std::string& root, const std::string& args, const std::string& console, bool wait, Session& s, DWORD& code,
                  std::string& why, const std::string& script = std::string())
{
    const std::string line = "pwsh.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" + (script.empty() ? Script(root) : script) + "\" " + args;
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE h = CreateFileW(Wide(console).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return why = "cannot write " + console, false;
    wchar_t jobName[80];
    static unsigned s_n = 0;
    swprintf_s(jobName, L"Local\\FLbenchLiveJob_%lu_%u", GetCurrentProcessId(), ++s_n);
    HANDLE job = CreateJobObjectW(nullptr, jobName);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
    // (waited for: its tree killed with this process; the window's session instead ends itself when the server ends
    // - -Parent - so the player files are put back; its engine is bound to the script either way, FLVIBED_ENGINE_PARENT)
    li.BasicLimitInformation.LimitFlags = wait ? JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE : 0;
    if (!job || !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li))
    {
        if (job)
            CloseHandle(job);
        CloseHandle(h);
        return why = "no job to hold the session's tree: nothing started", false;
    }
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = si.hStdError = h;
    PROCESS_INFORMATION pi = {};
    std::wstring wl = Wide(line);
    SetEnvironmentVariableW(L"FLBENCH_PROVE_JOB", jobName); // (the engine joins it by this name: e0_watch.cs HoldInProveJob)
    const DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_BREAKAWAY_FROM_JOB;
    BOOL made = CreateProcessW(nullptr, wl.data(), nullptr, nullptr, TRUE, flags, nullptr, Wide(root).c_str(), &si, &pi);
    if (!made && GetLastError() == ERROR_ACCESS_DENIED)
        made = CreateProcessW(nullptr, wl.data(), nullptr, nullptr, TRUE, flags & ~CREATE_BREAKAWAY_FROM_JOB, nullptr, Wide(root).c_str(), &si, &pi);
    SetEnvironmentVariableW(L"FLBENCH_PROVE_JOB", nullptr);
    CloseHandle(h);
    if (!made)
        return CloseHandle(job), why = "pwsh.exe could not be started (error " + std::to_string(GetLastError()) + "): nothing started", false;
    if (!AssignProcessToJobObject(job, pi.hProcess))
    {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread), CloseHandle(pi.hProcess), CloseHandle(job);
        return why = "the session could not join its job: nothing started", false;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    code = 0;
    if (wait)
    {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        CloseHandle(job); // (whatever of its tree is left goes with it)
        return true;
    }
    s.process = pi.hProcess, s.job = job;
    return true;
}

// The saves the instance offers (the script's -List: the instance's own, then the test saves), as JSON rows.
inline bool Saves(const std::string& root, const std::string& instance, std::string& json, std::string& why)
{
    if (!SafeArg(instance) || instance.find_first_not_of("0123456789") != std::string::npos)
        return why = "an instance is a number (a test copy: Install\\instances\\<n>); none is assumed", false;
    char tmp[MAX_PATH] = {}, file[MAX_PATH] = {};
    GetTempPathA(MAX_PATH, tmp);
    GetTempFileNameA(tmp, "fls", 0, file);
    Session none;
    DWORD code = 1;
    if (!Spawn(root, "-Instance " + instance + " -List", file, true, none, code, why))
        return false;
    std::string text;
    ReadAll(file, text);
    DeleteFileA(file);
    if (code != 0)
        return why = text.empty() ? "the save list failed (exit " + std::to_string(code) + ")" : text.substr(0, text.find_first_of("\r\n")), false;
    json = "[";
    std::istringstream in(text);
    int n = 0;
    for (std::string l; std::getline(in, l);)
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.rfind("save\t", 0) != 0)
            continue;
        std::vector<std::string> c;
        std::istringstream cl(l);
        for (std::string x; std::getline(cl, x, '\t');)
            c.push_back(x);
        if (c.size() < 5)
            continue;
        json += std::string(n++ ? ", " : "") + "{\"name\": " + Esc(c[1]) + ", \"group\": " + Esc(c[2]) + ", \"bytes\": " + Esc(c[3]) +
                ", \"modified\": " + Esc(c[4]) + "}";
    }
    json += "]";
    return true;
}

// The session's start: the held copy hidden and muted on the save, `frames` stepped, then held for the window's steps (an
// idle limit of `hold` s); ended when `parent` (this server) ends. One at a time.
inline bool Start(const std::string& root, const std::string& instance, const std::string& save, int frames, int hold, std::string& why)
{
    Session& s = Current();
    if (Running(s))
        return why = "a session runs (" + s.save + " on instance " + s.instance + "): stop it first", false;
    if (s.process)
        CloseHandle(s.process), s.process = nullptr;
    if (s.job)
        CloseHandle(s.job), s.job = nullptr;
    if (!SafeArg(instance) || instance.find_first_not_of("0123456789") != std::string::npos)
        return why = "an instance is a number (a test copy: Install\\instances\\<n>); none is assumed", false;
    if (!SafeArg(save) || save.find(' ') != std::string::npos)
        return why = "a save is a file name (Save*.fl)", false;
    if (frames < 0 || frames > 36000 || hold < 0 || hold > 3600)
        return why = "frames 0..36000, hold 0..3600 s", false;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[32];
    snprintf(stamp, sizeof stamp, "%04u%02u%02u_%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    s.out = root + "research\\experience\\bench\\live\\" + stamp + "_" + save.substr(0, save.find('.')) + "_i" + instance;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(Wide(s.out)), ec);
    if (ec)
        return why = "cannot make " + s.out, false;
    s.instance = instance, s.save = save;
    DWORD code = 0;
    return Spawn(root,
                 "-Instance " + instance + " -Save " + save + " -Frames " + std::to_string(frames) + " -Hold " + std::to_string(hold) +
                     " -Parent " + std::to_string(GetCurrentProcessId()) + " -Out \"" + s.out + "\"",
                 s.out + "\\console.txt", false, s, code, why);
}

// A command to the held session (control.txt: `step <n>`, `stop`).
inline bool Command(const std::string& cmd, std::string& why)
{
    Session& s = Current();
    if (!Running(s))
        return why = "no session runs", false;
    std::ofstream f(std::filesystem::path(Wide(s.out + "\\control.txt")), std::ios::app | std::ios::binary);
    if (!f)
        return why = "cannot write the session's control.txt", false;
    f << cmd << "\n";
    return true;
}

// The session's state and its last frame's model, as JSON. The answer names the model text's key; `have`: the key of the
// model the asker holds - the same text again is answered "same": true with no model (neither read nor drawn again);
// `havePic`: the picture it holds (Picture), drawn with `install`.
inline std::string StateJson(const std::string& install, const std::string& have = std::string(), const std::string& havePic = std::string())
{
    Session& s = Current();
    if (s.out.empty())
        return "{\"ok\": true, \"session\": false}";
    std::string status, text, why;
    ReadAll(s.out + "\\status.txt", status);
    while (!status.empty() && (status.back() == '\n' || status.back() == '\r'))
        status.pop_back();
    const bool running = Running(s);
    std::string o = "{\"ok\": true, \"session\": true, \"running\": " + std::string(running ? "true" : "false") + ", \"out\": " + Esc(s.out) +
                    ", \"save\": " + Esc(s.save) + ", \"instance\": " + Esc(s.instance) + ", \"status\": " + Esc(status);
    if (!ReadAll(s.out + "\\model.txt", text))
        return o + ", \"model\": null}";
    const std::string key = Key(text);
    o += ", \"key\": \"" + key + "\"";
    if (!have.empty() && have == key)
        return o + ", \"same\": true}";
    std::string json;
    if (!ModelJson(text, true, install, havePic, json, why))
        return o + ", \"model\": null, \"refused\": " + Esc(why) + "}";
    return o + ", \"model\": " + json + "}";
}

// `flbench live`: the same without the window, the model as text.
//   flbench live --instance <n> --save <name> [--frames <n>]   a session: started, stepped, ended; its last model printed
//   flbench live --saves --instance <n>                         the saves it can load
//   flbench live --model <file> | --case <name>                 a model text read (the game's, or a made-up case)
inline int Main(int argc, char** argv, const std::string& root)
{
    std::string instance, save, file, cs;
    int frames = 180;
    bool saves = false;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--instance" && i + 1 < argc)
            instance = argv[++i];
        else if (a == "--save" && i + 1 < argc)
            save = argv[++i];
        else if (a == "--frames" && i + 1 < argc)
            frames = atoi(argv[++i]);
        else if (a == "--model" && i + 1 < argc)
            file = argv[++i];
        else if (a == "--case" && i + 1 < argc)
            cs = argv[++i];
        else if (a == "--saves")
            saves = true;
        else
            return fprintf(stderr, "usage: flbench live --instance <n> --save <name> [--frames <n>] | --saves --instance <n> | --model <file> | --case <name>\n"), 1;
    }
    std::string why, text;
    if (saves)
    {
        std::string json;
        if (!Saves(root, instance, json, why))
            return fprintf(stderr, "flbench live: %s\n", why.c_str()), 6;
        printf("%s\n", json.c_str());
        return 0;
    }
    bool game = true;
    if (!cs.empty())
    {
        for (const auto& c : Cases(root))
            if (c.first == cs)
                file = c.second;
        if (file.empty())
            return fprintf(stderr, "flbench live: no case %s (tests\\unit\\fixtures\\hud2core, research\\experience\\bench\\h2cases)\n", cs.c_str()), 1;
        game = false;
    }
    int exit = 0;
    if (file.empty())
    {
        if (instance.empty() || save.empty())
            return fprintf(stderr, "flbench live: --instance <n> and --save <name> (no instance is assumed)\n"), 1;
        if (!SafeArg(instance) || instance.find_first_not_of("0123456789") != std::string::npos || !SafeArg(save) || save.find(' ') != std::string::npos ||
            frames < 0 || frames > 36000)
            return fprintf(stderr, "flbench live: an instance number, a save's file name, frames 0..36000\n"), 1;
        SYSTEMTIME t;
        GetLocalTime(&t);
        char stamp[32];
        snprintf(stamp, sizeof stamp, "%04u%02u%02u_%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        const std::string out = root + "research\\experience\\bench\\live\\" + stamp + "_" + save.substr(0, save.find('.')) + "_i" + instance;
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(Wide(out)), ec);
        Session s;
        DWORD code = 1;
        fprintf(stderr, "flbench live: %s on instance %s, %d frames -> %s\n", save.c_str(), instance.c_str(), frames, out.c_str());
        if (!Spawn(root, "-Instance " + instance + " -Save " + save + " -Frames " + std::to_string(frames) + " -Out \"" + out + "\"",
                   out + "\\console.txt", true, s, code, why))
            return fprintf(stderr, "flbench live: %s\n", why.c_str()), 1;
        std::string status;
        ReadAll(out + "\\status.txt", status);
        fprintf(stderr, "flbench live: the session's exit %lu; %s", code, status.c_str());
        exit = static_cast<int>(code);
        file = out + "\\model.txt";
    }
    if (!ReadAll(file, text))
        return fprintf(stderr, "flbench live: no model %s\n", file.c_str()), exit ? exit : 1;
    std::string said;
    if (!ModelText(text, game, said, why))
        return fprintf(stderr, "flbench live: %s refused: %s\n", file.c_str(), why.c_str()), exit ? exit : 4;
    fputs(said.c_str(), stdout);
    return exit;
}
} // namespace benchlive
