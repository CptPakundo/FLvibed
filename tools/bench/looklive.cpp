// A draft of the live HUD editor tried in the game, or saved as the approved look (looklive.h).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "looklive.h"

#include "core_run.h"
#include "fldl_write.h"
#include "live.h"
#include "../../modules/hud/src/h2/h2_lookfile.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <vector>

namespace looklive
{
namespace
{
namespace lf = h2::lookfile;
using benchplaces::Answer;
Answer Fail(int code, const std::string& why) { return {code, "{\"ok\": false, \"error\": " + benchlive::Esc(why) + "}"}; }
std::string Trimmed(std::string s)
{
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' '))
        s.pop_back();
    return s;
}
std::vector<std::string> LinesOf(const std::string& text)
{
    std::vector<std::string> out;
    for (size_t at = 0; at < text.size();)
    {
        const size_t nl = std::min(text.find('\n', at), text.size());
        out.push_back(Trimmed(text.substr(at, nl - at))), at = nl + 1;
    }
    return out;
}
// the body's lines, "<key> <value>"; a key not in `keys`: refused
bool Asked(const std::string& body, const std::vector<std::string>& keys, std::map<std::string, std::string>& ask, std::string& why)
{
    for (const std::string& l : LinesOf(body))
    {
        if (l.empty())
            continue;
        const size_t sp = std::min(l.find(' '), l.size());
        const std::string k = l.substr(0, sp);
        if (std::find(keys.begin(), keys.end(), k) == keys.end())
        {
            std::string all;
            for (const std::string& w : keys)
                all += (all.empty() ? "" : ", ") + w;
            return why = "\"" + l + "\": the lines are " + all, false;
        }
        ask[k] = sp < l.size() ? l.substr(sp + 1) : "";
    }
    return benchplaces::Plain(ask["draft"]) || (why = "draft <name>: letters, digits, _ and -", false);
}

// ---------------------------------------------------------------- the draft's lines in the approved file
struct Part
{
    std::string name, file, key; // its look file's path, the look edited (the file's first)
    std::string approved, draft; // the two texts
    std::map<std::string, size_t> ids;
};
// read and held to the part's one reader with the draft over it (`flbench core --numbers`)
bool ReadPart(const std::string& root, const std::string& draft, const std::string& name, Part& p, std::string& why)
{
    p.name = name, p.file = root + "modules\\hud\\data\\looks\\" + name + ".tsv";
    if (!benchlive::ReadAll(p.file, p.approved))
        return why = p.file + ": cannot read it", false;
    if (!benchlive::ReadAll(root + "tools\\bench\\drafts\\" + draft + "\\" + name + ".tsv", p.draft) || lf::Lines(p.draft).empty())
        return why = "the draft " + draft + " changes nothing of " + name, false;
    std::string said;
    if (benchcorerun::Run(root, {"--numbers", name, "--draft", draft}, said, 10000) != 0)
        return why = "the draft " + draft + " is refused: " + benchcorerun::Why(said), false;
    for (const lf::Line& l : lf::Lines(p.approved))
        if (p.key.empty() && l.c[0] == "look" && l.c.size() > 1)
            p.key = l.c[1];
    return benchplaces::IdsOf(said, p.ids) || (why = name + ".tsv's line ids not read (flbench core)", false);
}
// The approved file's text with the draft's lines in it: a line in the place of the same line, a `gone` one out, a new one after
// its look's last; every other byte - comments, order, line ends - as it was. Held to the reader's own laying of a draft
// (h2_lookfile.h Over): the same lines in the same order, else refused.
bool Whole(const Part& p, std::string& text, std::string& why)
{
    lf::Row<int> rows[16] = {};
    if (p.ids.size() > std::size(rows))
        return why = p.name + ": more rows than this holds", false;
    for (lf::Row<int>& r : rows)
        r.name = "";
    size_t n = 0;
    for (const auto& id : p.ids)
        rows[n].name = id.first.c_str(), rows[n++].id = id.second;
    std::string name;
    std::vector<lf::Line> want = lf::Lines(p.approved + "\ndraft\tthe draft\n" + p.draft);
    if (!lf::Over(want, rows, h2::Drafts::Read, name, why))
        return false;
    std::vector<std::string> file; // (each with its own line end)
    for (size_t at = 0; at < p.approved.size();)
    {
        const size_t nl = std::min(p.approved.find('\n', at), p.approved.size() - 1);
        file.push_back(p.approved.substr(at, nl + 1 - at)), at = nl + 1;
    }
    const std::string end = p.approved.find("\r\n") == std::string::npos ? "\n" : "\r\n";
    const auto cells = [](const std::string& l) {
        const std::vector<lf::Line> one = lf::Lines(l);
        return one.empty() ? lf::Cells() : one[0].c;
    };
    for (const lf::Line& d : lf::Lines(p.draft))
    {
        const bool out = d.c[0] == "gone";
        const lf::Cells c = out ? lf::Cells(d.c.begin() + 1, d.c.end()) : d.c;
        std::string line;
        for (size_t k = 0; k < c.size(); ++k)
            line += (k ? "\t" : "") + c[k];
        size_t at = 0, after = file.size();
        for (; at < file.size(); ++at)
        {
            const lf::Cells f = cells(file[at]);
            if (!f.empty() && benchplaces::SameLine(p.ids, c, f))
                break;
            if (f.size() > 1 && c.size() > 1 && f[1] == c[1])
                after = at + 1;
        }
        if (at < file.size() && out)
            file.erase(file.begin() + static_cast<std::ptrdiff_t>(at));
        else if (at < file.size())
        {
            const std::string& o = file[at];
            file[at] = line + (o.back() != '\n' ? "" : o.size() > 1 && o[o.size() - 2] == '\r' ? "\r\n" : "\n");
        }
        else if (!out)
        {
            if (after && file[after - 1].back() != '\n')
                file[after - 1] += end;
            file.insert(file.begin() + static_cast<std::ptrdiff_t>(after), line + end);
        }
    }
    text.clear();
    for (const std::string& l : file)
        text += l;
    const std::vector<lf::Line> got = lf::Lines(text);
    if (got.size() != want.size() || !std::equal(got.begin(), got.end(), want.begin(), [](const lf::Line& a, const lf::Line& b) { return a.c == b.c; }))
        return why = p.name + ".tsv with the draft in it is not what its reader makes of the two: nothing done", false;
    if (text.find('\x05') != std::string::npos) // (h2_lookfile.h kAsk: read above too, the draft may have changed since)
        return why = p.name + ".tsv with the draft in it holds the character 5: nothing done", false;
    return true;
}
// the look files asked: `part`, or every one the draft changes
bool PartsOf(const std::string& root, const std::string& draft, const std::string& part, std::vector<Part>& parts, std::string& why)
{
    std::vector<std::string> names;
    if (!part.empty())
        names.push_back(part);
    else
        for (const auto& d : benchplaces::Drafted(root, draft))
            names.push_back(d.first);
    for (const std::string& n : names)
    {
        parts.emplace_back();
        if (!benchplaces::Plain(n))
            return why = "part " + n + ": no look file", false;
        if (!ReadPart(root, draft, n, parts.back(), why))
            return false;
    }
    return true;
}

// ---------------------------------------------------------------- the held world
std::string Dir(const std::string& root)
{
    const std::string dir = root + "scratch\\looktry";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}
// this program run with `args`, its words in `out` (through a file: nothing to keep reading); its exit code, -1 not started
// or not ended in `seconds`. `wait` false: left running, out of this process's job when it may be (`left`: its handle)
int Flbench(const std::string& root, const std::string& args, int seconds, bool wait, std::string& out, HANDLE* left = nullptr)
{
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, sizeof exe);
    const std::string file = Dir(root) + (wait ? "\\call.txt" : left ? "\\beside.txt" : "\\host.txt");
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE h = CreateFileA(file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return out = "cannot write " + file, -1;
    // (that file is the one handle it is given: a host left running would keep the caller's output open, and the server's port)
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<char> room(size);
    STARTUPINFOEXA si = {};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdOutput = si.StartupInfo.hStdError = h;
    si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(room.data());
    PROCESS_INFORMATION pi = {};
    std::string line = "\"" + std::string(exe) + "\" " + args;
    const DWORD flags = CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT;
    BOOL made = FALSE;
    if (InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size))
    {
        if (UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &h, sizeof h, nullptr, nullptr))
        {
            made = CreateProcessA(nullptr, &line[0], nullptr, nullptr, TRUE, flags | (wait ? 0 : CREATE_BREAKAWAY_FROM_JOB), nullptr, root.c_str(), &si.StartupInfo, &pi);
            if (!made && !wait && GetLastError() == ERROR_ACCESS_DENIED)
                made = CreateProcessA(nullptr, &line[0], nullptr, nullptr, TRUE, flags, nullptr, root.c_str(), &si.StartupInfo, &pi);
        }
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    CloseHandle(h);
    if (!made)
        return out = "flbench " + args.substr(0, 40) + " not started (error " + std::to_string(GetLastError()) + ")", -1;
    DWORD code = 0;
    bool ended = !wait;
    if (wait && !(ended = WaitForSingleObject(pi.hProcess, static_cast<DWORD>(seconds) * 1000) == WAIT_OBJECT_0))
        TerminateProcess(pi.hProcess, 1); // (the caller alone: the host goes on, its worlds end with it)
    if (wait)
        GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    if (left)
        return *left = pi.hProcess, 0;
    CloseHandle(pi.hProcess);
    benchlive::ReadAll(file, out);
    return ended ? static_cast<int>(code) : (out += "\nno answer in " + std::to_string(seconds) + " s", -1);
}
// the test copy the worlds are made beside: FLBENCH_WORLD_INSTANCE, else the one this working copy holds (..\.flvibed\lanes.json),
// else 45, the world tool's own (tools\test\gatepool.ps1 $FLToolInstances)
std::string Instance(const std::string& root)
{
    char env[16] = "";
    if (GetEnvironmentVariableA("FLBENCH_WORLD_INSTANCE", env, sizeof env) && *env)
        return env;
    std::string lanes, path = "\"path\": \"";
    for (const char c : root.substr(0, root.size() - 1))
        path += c == '\\' ? std::string("\\\\") : std::string(1, c);
    const std::string tag = "\"instance\": \"";
    if (benchlive::ReadAll(root + "..\\.flvibed\\lanes.json", lanes))
        if (const size_t at = lanes.find(path + "\""); at != std::string::npos)
            if (const size_t i = lanes.find(tag, at); i != std::string::npos && i < lanes.find("\"name\":", at))
                if (const std::string n = lanes.substr(i + tag.size(), lanes.find('"', i + tag.size()) - i - tag.size()); !n.empty())
                    return n;
    return "45";
}
struct World
{
    std::string root, instance, k;
    // the verb lines in turn; false: one refused, or no host (and `said` its words)
    bool Call(const std::vector<std::string>& verbs, int seconds, std::string& said) const
    {
        std::string args = "world --call --instance " + instance;
        for (const std::string& v : verbs)
            args += " \"" + v + "\"";
        return Flbench(root, args, seconds, true, said) == 0;
    }
    bool Host(std::string& said) const // (one answering, else started)
    {
        if (Call({"status"}, 60, said))
            return true;
        if (said.find("no host for instance") == std::string::npos)
            return false;
        std::string none;
        if (Flbench(root, "world --host --instance " + instance + " --idle 15", 0, false, none) != 0)
            return said = none, false;
        for (int i = 0; i < 60; ++i)
        {
            Sleep(500);
            if (Call({"status"}, 60, said))
                return true;
        }
        std::string host;
        benchlive::ReadAll(Dir(root) + "\\host.txt", host);
        return said = "the world's host did not answer within 30 s: " + host, false;
    }
};
// what the host said went wrong (its words without the call's own time line)
std::string Why(const std::string& said)
{
    std::string all;
    for (const std::string& l : LinesOf(said))
        if (!l.empty() && l.compare(0, 5, "call:") != 0)
            all += (all.empty() ? "" : "\n") + l;
    return all.size() > 900 ? all.substr(all.size() - 900) : all;
}
std::string LineWith(const std::string& said, const std::string& start)
{
    for (const std::string& l : LinesOf(said))
        if (l.compare(0, start.size(), start) == 0)
            return l;
    return std::string();
}
std::string Stamp()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    char b[40];
    snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    return b;
}
} // namespace

std::string TryFile(const std::string& root, const char* name) { return Dir(root) + "\\" + name; }

namespace
{
HANDLE g_beside = nullptr; // (the window's try under way, and since when)
ULONGLONG g_since = 0;
bool Beside() { return g_beside && WaitForSingleObject(g_beside, 0) == WAIT_TIMEOUT; }
} // namespace
Answer TryBeside(const std::string& root, const std::string& install, const std::string& body)
{
    if (Beside())
        return Fail(409, "a try still runs");
    const std::string ask = TryFile(root, "ask.txt");
    DeleteFileA(TryFile(root, "try.json").c_str());
    if (!fldl::WriteFile(ask, body))
        return Fail(500, "cannot write " + ask);
    if (g_beside)
        CloseHandle(g_beside), g_beside = nullptr;
    std::string why;
    if (Flbench(root, "do looktry --root \"" + root.substr(0, root.size() - 1) + "\" --install \"" + install + "\" --body \"" + ask + "\"", 0, false, why, &g_beside) != 0)
        return Fail(500, why);
    return g_since = GetTickCount64(), Tried(root);
}
Answer Tried(const std::string& root)
{
    if (Beside())
        return {200, "{\"ok\": true, \"running\": true, \"seconds\": " + std::to_string((GetTickCount64() - g_since) / 1000) + "}"};
    std::string kept, said;
    if (benchlive::ReadAll(TryFile(root, "try.json"), kept) && !kept.empty())
        return {200, kept};
    benchlive::ReadAll(Dir(root) + "\\beside.txt", said);
    return g_beside ? Fail(500, "the try ended with no answer: " + Why(said)) : Fail(404, "no try yet");
}

Answer Try(const std::string& root, const std::string& body)
{
    const ULONGLONG t0 = GetTickCount64();
    struct Alone // (one try at a time, in every process: the world, its files and its answer are one)
    {
        HANDLE h = CreateMutexA(nullptr, FALSE, "Local\\flbench_looktry");
        bool held = h && WaitForSingleObject(h, 0) != WAIT_TIMEOUT;
        ~Alone()
        {
            if (held)
                ReleaseMutex(h);
            if (h)
                CloseHandle(h);
        }
    } alone;
    if (!alone.held)
        return Fail(409, "another try runs: one at a time");
    const std::string png = TryFile(root, "try.png"), kept = TryFile(root, "try.json");
    DeleteFileA(png.c_str()), DeleteFileA(kept.c_str());
    const auto answered = [&](const Answer& a) { return fldl::WriteFile(kept, a.body), a; };
    const auto fail = [&](const std::string& what, const std::string& of) { return answered(Fail(500, what + ": " + Why(of))); };
    std::map<std::string, std::string> ask = {{"save", "SaveG004"}, {"size", "1920x1080"}, {"world", "0"}};
    std::string why, said;
    if (!Asked(body, {"draft", "save", "press", "size", "view", "world", "instance", "back"}, ask, why))
        return answered(Fail(400, why));
    int W = 0, H = 0;
    World w{root, ask["instance"].empty() ? Instance(root) : ask["instance"], ask["world"]};
    const std::string size = ask["size"], view = ask["view"];
    if (!benchplaces::Plain(ask["save"]) || sscanf_s(size.c_str(), "%dx%d", &W, &H) != 2 || size != std::to_string(W) + "x" + std::to_string(H) || w.k.size() != 1 || w.k[0] < '0' ||
        w.k[0] > '3' || (!view.empty() && view != "cockpit" && view != "third") || w.instance.find_first_not_of("0123456789") != std::string::npos ||
        (!ask["press"].empty() && (ask["press"].compare(0, 5, "USER_") != 0 || !benchplaces::Plain(ask["press"]))))
        return answered(Fail(400, "save <name>, press USER_<a key of the game>, size <W>x<H>, world 0 .. 3, view cockpit | third, instance <number>"));
    const bool back = ask.count("back") != 0;
    // the files first: a draft that is refused starts no world
    std::vector<Part> parts;
    if (!back && !PartsOf(root, ask["draft"], "", parts, why))
        return answered(Fail(400, why));
    std::vector<std::string> whole(parts.size());
    for (size_t i = 0; i < parts.size(); ++i)
        if (!Whole(parts[i], whole[i], why))
            return answered(Fail(500, why));
    if (!w.Host(said))
        return fail("the game's world (instance " + w.instance + ")", said);
    // the world as this left it (its process, its save, its size), or another's: never taken
    const std::string mine = TryFile(root, ("world" + w.k + ".txt").c_str()), want = w.instance + " " + ask["save"] + " " + (ask["press"].empty() ? "-" : ask["press"]) + " " + size;
    const auto process = [&](const std::string& status) {
        const std::string l = LineWith(status, "status " + w.k + ":");
        const size_t p = l.find(" pid ");
        return p == std::string::npos || l.find(" ENDED ") != std::string::npos ? std::string() : l.substr(p + 5, l.find(' ', p + 5) - p - 5);
    };
    std::string pid = process(said), stood;
    benchlive::ReadAll(mine, stood);
    const std::string game = root + "scratch\\worlds\\w" + w.instance + "_" + w.k + "\\Freelancer HD Edition\\";
    const bool ours = !pid.empty() && stood.compare(0, pid.size() + 1, pid + " ") == 0;
    if (!pid.empty() && !ours)
        return fail("world " + w.k + " of instance " + w.instance + " is another's", "name another one: world 1 .. 3");
    {
        // (loaded at every try: each one's frame stands as long after the load, the ship whole again; who attacks is the game's draw)
        bool running = ours;
        // (the last try's window closed first, by its own key: a load from its pause leaves it open)
        bool open = false;
        if (const size_t at = stood.find("USER_"); ours && at != std::string::npos)
            open = !w.Call({"read " + w.k + " tap " + stood.substr(at, stood.find(' ', at) - at), "step " + w.k + " 60", "read " + w.k + " hud2 core dock status"}, 60, said) ||
                   said.find(" page=0 ") == std::string::npos;
        if (ours && (open || stood.substr(stood.rfind(' ') + 1) != size)) // (a world whose frame was read takes no other size)
        {
            if (!w.Call({"stop " + w.k}, 60, said))
                return fail("stopping the world", said);
            running = false;
        }
        // (a world holds the saves of the instance it was made from; the fight's, kept with the checkout's saves, is given to it:
        // before its start, or after one that made its folder and found no such save)
        const auto given = [&] {
            std::error_code no;
            const std::string f = ask["save"] + ".fl", to = game + "SAVE\\Accts\\SinglePlayer\\" + f;
            return !std::filesystem::exists(to, no) && std::filesystem::copy_file(root + "research\\saves\\from_instances\\i3_radiation\\" + f, to, no);
        };
        const std::vector<std::string> live = {"live " + w.k + " " + ask["save"] + " " + size, "status"};
        if (!running)
            given();
        bool ok = w.Call(live, 480, said);
        if (!ok && !running) // (started here, at no save: ended here)
        {
            std::string stopped;
            w.Call({"stop " + w.k}, 60, stopped);
            if (given())
                ok = w.Call(live, 480, said);
            if (!ok)
                w.Call({"stop " + w.k}, 60, stopped);
        }
        if (!ok)
            return fail("the game at " + ask["save"], said);
        fldl::WriteFile(mine, process(said) + " " + want);
        if (!running) // (a fresh game makes the panels' icons over its first frames: made, then the save again)
        {
            std::string icons;
            if (!w.Call({"step " + w.k + " 120", live[0]}, 480, icons))
                return fail("the game at " + ask["save"], icons);
        }
    }
    // the files beside the world's game, named with no space (the game's command splits at one); one tried before and not now: back
    const std::string exe = game + "EXE\\", rel = "FLvibed\\try\\", verb = "hud2 core look ";
    std::error_code ec;
    std::filesystem::create_directories(exe + rel, ec);
    if (!w.Call({"hud " + w.k + " list"}, 60, said))
        return fail("the world's settings", said);
    const std::string list = LineWith(said, "hud " + w.k + ":");
    std::map<std::string, std::string> last, now; // (each part's last command the world keeps - sent again after a reload -, and this try's)
    for (size_t at = list.find(verb); at != std::string::npos; at = list.find(verb, at + 1))
    {
        const std::string cmd = list.substr(at, list.find(';', at) - at);
        last[cmd.substr(verb.size(), cmd.find(' ', verb.size()) - verb.size())] = cmd;
    }
    for (size_t i = 0; i < parts.size(); ++i)
    {
        if (!fldl::WriteFile(exe + rel + parts[i].name + ".tsv", whole[i]))
            return fail("cannot write", exe + rel + parts[i].name + ".tsv");
        now[parts[i].name] = verb + parts[i].name + " " + rel + parts[i].name + ".tsv " + parts[i].key;
    }
    for (const auto& l : last)
        if (!now.count(l.first))
            now[l.first] = verb + l.first + " default";
    std::vector<std::string> verbs;
    for (const auto& c : now)
        verbs.push_back((last.count(c.first) && last[c.first] == c.second ? "read " : "hud ") + w.k + " " + c.second);
    said.clear();
    if (!verbs.empty() && !w.Call(verbs, 60, said))
        return fail("the game did not take the look", said);
    for (const Part& p : parts) // (its own word that the tried file is the look drawn)
        if (said.find(verb + p.name + " TEST look ") == std::string::npos)
            return fail("the game did not take " + p.name + ".tsv", said);
    if (!ask["press"].empty() && !w.Call({"read " + w.k + " tap " + ask["press"], "step " + w.k + " 60"}, 60, said)) // (a window opened)
        return fail("the key " + ask["press"], said);
    // (the first frame of a fresh game is still being made beside it: stepped on until it stands)
    for (int tries = 0; !w.Call({"step " + w.k + " 4", "frame " + w.k + " " + (view.empty() ? "" : view + " ") + png}, 480, said); ++tries)
        if (tries >= 40 || said.find("the frame is being made") == std::string::npos)
            return fail("the game's frame", said);
        else
            Sleep(100);
    std::string names;
    for (const Part& p : parts)
        names += (names.empty() ? "" : ", ") + benchlive::Esc(p.name);
    char secs[24];
    snprintf(secs, sizeof secs, "%.1f", (GetTickCount64() - t0) / 1000.0);
    return answered({200, "{\"ok\": true, \"draft\": " + benchlive::Esc(ask["draft"]) + ", \"back\": " + (back ? "true" : "false") + ", \"parts\": [" + names + "], \"save\": " +
                              benchlive::Esc(ask["save"]) + ", \"size\": " + benchlive::Esc(size) + ", \"instance\": " + benchlive::Esc(w.instance) + ", \"world\": " + w.k + ", \"png\": " +
                              benchlive::Esc(png) + ", \"seconds\": " + secs + "}"});
}

namespace
{
// `text` in the place of `file`, which must still hold `was` (a file of another's making meanwhile: kept, refused); whole or not
bool Swap(const std::string& root, const std::string& file, const std::string& was, const std::string& text, std::string& why)
{
    const std::string beside = TryFile(root, "save.tsv");
    std::string now;
    if (!benchlive::ReadAll(file, now) || now != was)
        return why = file + " changed while it was being saved", false;
    if (!fldl::WriteFile(beside, text) || !benchlive::ReadAll(beside, now) || now != text)
        return why = "cannot write " + beside, false;
    return MoveFileExA(beside.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0 ||
           (why = "cannot write " + file + " (error " + std::to_string(GetLastError()) + ")", false);
}
// "OW:<line>": a line of docs\OWNER_WORDS.md with the maintainer's own words: a line of an entry (below the first `##` heading)
// that quotes them, or one inside a quotation begun above it; the notes around them, the headings and empty lines are not
bool WordStands(const std::string& root, const std::string& word, std::string& why)
{
    std::string text;
    const std::string n = word.compare(0, 3, "OW:") == 0 ? word.substr(3) : "";
    if (n.empty() || n.size() > 6 || n.find_first_not_of("0123456789") != std::string::npos)
        return why = "word OW:<line>: the line of docs\\OWNER_WORDS.md that asks for this look; without it the window's own button saves", false;
    const std::vector<std::string> lines = benchlive::ReadAll(root + "docs\\OWNER_WORDS.md", text) ? LinesOf(text) : std::vector<std::string>();
    const size_t at = std::stoul(n);
    bool entries = false, open = false, theirs = false;
    for (size_t i = 0; i < lines.size() && i < at; ++i)
    {
        const std::string& l = lines[i];
        const bool head = l.compare(0, 1, "#") == 0;
        entries = entries || l.compare(0, 3, "## ") == 0;
        if (head || l.compare(0, 2, "- ") == 0) // (a new entry: a quotation left open by a slip above ends here)
            open = false;
        const bool odd = std::count(l.begin(), l.end(), '"') % 2 != 0, quotes = l.find('"') != std::string::npos;
        theirs = entries && !head && !l.empty() && l[0] != '>' && (open || quotes); // ('>': a line of ours they answer)
        open = open != odd;
    }
    return (at >= 1 && at <= lines.size() && theirs) || (why = word + ": docs\\OWNER_WORDS.md has none of the maintainer's own words on that line", false);
}
} // namespace
Answer Save(const std::string& root, bool press, const std::string& body)
{
    std::map<std::string, std::string> ask;
    std::string why;
    if (!Asked(body, {"draft", "part", "word", "older"}, ask, why) || (!press && !WordStands(root, ask["word"], why)))
        return Fail(400, why);
    const std::string draft = ask["draft"], word = press ? "-" : ask["word"], record = root + "tools\\bench\\decided\\live_presses.tsv";
    std::vector<Part> parts;
    if (!PartsOf(root, draft, ask["part"], parts, why))
        return Fail(400, why);
    if (parts.empty())
        return Fail(400, "the draft " + draft + " changes nothing: nothing to save");
    // everything made before the first file is touched: the new files, the record with their rows
    std::string rows, names, files, kept;
    if (!benchlive::ReadAll(record, kept) || kept.empty() || kept.back() != '\n')
        return Fail(500, record + ": cannot read it");
    const std::string end = kept.size() > 1 && kept[kept.size() - 2] == '\r' ? "\r\n" : "\n", head = Stamp() + "\t" + (press ? "the window's button" : "flbench do looksave") + "\t" + word + "\t" + draft;
    std::vector<std::string> whole(parts.size());
    std::string older;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        if (!Whole(parts[i], whole[i], why))
            return Fail(500, why);
        for (const benchplaces::Change& c : benchplaces::Changes(parts[i].draft, parts[i].approved, parts[i].ids))
        {
            rows += head + "\t" + parts[i].name + "\t" + c.what + "\t" + c.from + "\t" + c.to + end;
            if (!c.older.empty())
                older += "; " + parts[i].name + " " + c.what + ": approved now " + c.from + ", when it was drafted " + c.older + ", the draft " + c.to;
        }
        names += (names.empty() ? "" : ", ") + benchlive::Esc(parts[i].name);
        files += (files.empty() ? "" : ", ") + benchlive::Esc("modules/hud/data/looks/" + parts[i].name + ".tsv");
    }
    if (!older.empty() && !ask.count("older"))
        return Fail(409, "the draft " + draft + " is older than the approved look it changes: nothing saved (the line `older` saves it all the same)" + older);
    const std::string drafts = root + "tools\\bench\\drafts\\" + draft + "\\";
    for (const Part& p : parts)
        if (std::string now; !benchlive::ReadAll(drafts + p.name + ".tsv", now) || now != p.draft)
            return Fail(409, "the draft's " + p.name + " changed meanwhile: nothing saved, save again");
    // the files, then the record; one that fails puts every one back
    size_t done = 0;
    while (done < parts.size() && Swap(root, parts[done].file, parts[done].approved, whole[done], why))
        ++done;
    if (done < parts.size() || !Swap(root, record, kept, kept + rows, why))
    {
        std::string no, left;
        for (size_t i = 0; i < done; ++i)
            if (!Swap(root, parts[i].file, whole[i], parts[i].approved, no))
                left += "; " + parts[i].name + ".tsv is left as saved (" + no + ")";
        return Fail(500, "nothing saved: " + why + left);
    }
    std::string stays;
    for (const Part& p : parts)
        if (!DeleteFileA((drafts + p.name + ".tsv").c_str()))
            stays += (stays.empty() ? "" : ", ") + benchlive::Esc(p.name);
    return {200, "{\"ok\": true, \"draft\": " + benchlive::Esc(draft) + ", \"parts\": [" + names + "], \"files\": [" + files + "], \"rows\": " + benchlive::Esc(rows) +
                     ", \"record\": \"tools/bench/decided/live_presses.tsv\", \"draftLeft\": [" + stays + "], \"committed\": false}"};
}
} // namespace looklive
