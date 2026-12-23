// `flbench files`: the files a player would miss survive a write that fails or is cut half way (core\wholefile.h), an old
// settings file is carried to today's defaults once at most (core\settings.h Load), and single keys are written as Windows'
// own calls write and read them, every other byte as it was (core\iniwrite.h). No game, no unit runner; a folder of its own
// under %TEMP%, removed after.
//   flbench files [--table]    every check; exit 0 all hold, 1 one does not (named), 2 cannot judge; --table: each odd file's row
//   flbench files --cut <file> [inplace]   (its own: half of a write over <file>, then this process ends itself)
//   flbench files --loop <file> <us>       (its own: one key written to and fro, then itself ended while a write runs)
// Each way to fail is also shown on a file written in place (fopen "w"), which must lose it: a check that cannot fail proves nothing.
#include "iniwrite.h"
#include "wholefile.h"
#include "settings.h"
#include "settings_owed.h"
#include "settings_reset.h"

#include <atomic>
#include <cstdio>
#include <fcntl.h>
#include <functional>
#include <thread>

namespace benchfiles
{
namespace
{
int g_fails = 0;

void Ask(bool ok, const char* what)
{
    printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    g_fails += !ok;
}

std::string Bytes(const std::wstring& path)
{
    std::string out;
    if (FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO))
    {
        char buf[4096];
        for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
            out.append(buf, n);
        fclose(f);
    }
    return out;
}

void Put(const std::wstring& path, const std::string& bytes)
{
    if (FILE* f = _wfsopen(path.c_str(), L"wb", _SH_DENYRW))
        fwrite(bytes.data(), 1, bytes.size(), f), fclose(f);
}

int FilesIn(const std::wstring& dir)
{
    WIN32_FIND_DATAW fd;
    const HANDLE h = FindFirstFileW((dir + L"*").c_str(), &fd);
    int n = 0;
    if (h != INVALID_HANDLE_VALUE)
    {
        do
            n += !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
        while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return n;
}

void Wipe(const std::wstring& dir)
{
    WIN32_FIND_DATAW fd;
    const HANDLE h = FindFirstFileW((dir + L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            const std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..")
                continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                Wipe(dir + name + L"\\");
            else
                SetFileAttributesW((dir + name).c_str(), FILE_ATTRIBUTE_NORMAL), DeleteFileW((dir + name).c_str());
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
}

// a hidden command run to its end; its exit code, -1 not started
int Run(std::wstring line)
{
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, &line[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return -1;
    WaitForSingleObject(pi.hProcess, 30000);
    DWORD code = static_cast<DWORD>(-1);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}

// a settings file's worth of lines (about 40 KB, as FLController.ini)
std::string Lines(const char* word)
{
    std::string s;
    for (int i = 0; i < 1000; ++i)
        s += std::string(word) + " " + std::to_string(i) + " = some value of it, with words\n";
    return s;
}
std::string Crlf(const std::string& s)
{
    std::string out;
    for (const char c : s)
        out += c == '\n' ? "\r\n" : std::string(1, c);
    return out;
}

constexpr int kCutExit = 77;

double Ms(const std::function<void()>& work, int times = 41)
{
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    std::vector<double> all;
    for (int i = 0; i < times; ++i)
    {
        QueryPerformanceCounter(&a);
        work();
        QueryPerformanceCounter(&b);
        all.push_back(1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(f.QuadPart));
    }
    std::sort(all.begin(), all.end());
    return all[all.size() / 2];
}

void Writes(const std::wstring& dir)
{
    const std::wstring path = dir + L"FLController.ini";
    const std::string old = Crlf(Lines("old")), text = Lines("new");
    std::string why;

    printf("the write:\n");
    {
        wholefile::Draft d(path, wholefile::kText);
        fputs(text.c_str(), d.f);
        Ask(Bytes(path).empty() && d.Place(wholefile::kNoWait, why) && Bytes(path) == Crlf(text) && FilesIn(dir) == 1, "a draft takes its place whole, its line ends as fopen \"w\" writes them");
    }
    Put(path, old);
    {
        wholefile::Draft d(path, wholefile::kText);
        fputs(text.c_str(), d.f);
    }
    Ask(Bytes(path) == old && FilesIn(dir) == 1, "a draft never placed leaves the old file, and none of its own");
    const std::wstring deep = dir + L"FLvibed\\fonts\\a.bin";
    Ask(wholefile::Write(deep, std::string("\0\n\x1a", 3), why, wholefile::kNoWait) && Bytes(deep) == std::string("\0\n\x1a", 3), "missing folders are made, bytes stay bytes");

    printf("a write that fails:\n");
    // another program holds the file: for itself alone, then for reading with no leave to delete
    for (const DWORD share : {0ul, static_cast<DWORD>(FILE_SHARE_READ | FILE_SHARE_WRITE)})
    {
        const HANDLE open = CreateFileW(path.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr);
        why.clear();
        const bool wrote = wholefile::Write(path, text, why, wholefile::kNoWait);
        CloseHandle(open);
        Ask(!wrote && Bytes(path) == old && FilesIn(dir) == 1 && !why.empty(), share ? "the file open elsewhere (shared, not to delete): the old one whole, the reason told" : "the file locked by another handle: the old one whole, the reason told");
    }
    printf("        (\"%s\")\n", why.substr(why.find_last_of('\\') + 1).c_str());
    {
        // a scanner or an indexer: it looks, and lets the file go (Windows 10 1709 and later; an older one refuses, the old file whole)
        const HANDLE open = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        const bool wrote = wholefile::Write(path, text, why, wholefile::kNoWait);
        Ask(wrote && Bytes(path) == text && FilesIn(dir) == 1, "the file open in a scanner (shared, also to delete): written all the same");
        CloseHandle(open);
        Put(path, old);
    }
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY);
    Ask(!wholefile::Write(path, text, why) && Bytes(path) == old && FilesIn(dir) == 1, "a read-only file: whole");
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    const std::wstring bare = dir.substr(0, dir.size() - 1);
    if (Run(L"icacls.exe \"" + bare + L"\" /deny *S-1-1-0:(WD)") == 0) // (everyone, new files: the folder takes none)
    {
        const bool wrote = wholefile::Write(path, text, why);
        const int back = Run(L"icacls.exe \"" + bare + L"\" /remove:d *S-1-1-0");
        Ask(back == 0 && !wrote && Bytes(path) == old && FilesIn(dir) == 1, "a folder that takes no new file: the old one whole");
    }
    else
        Ask(false, "icacls could not close the folder: not judged");
    {
        // half of it taken, then the disk refuses the rest (the draft's handle swapped for one that cannot write)
        wholefile::Draft d(path, wholefile::kText);
        fputs(text.substr(0, text.size() / 2).c_str(), d.f), fflush(d.f);
        int nul = -1;
        _sopen_s(&nul, "NUL", _O_RDONLY, _SH_DENYNO, 0);
        _dup2(nul, _fileno(d.f)), _close(nul);
        fputs(text.substr(text.size() / 2).c_str(), d.f);
        Ask(!d.Place(wholefile::kNoWait, why) && d.error && Bytes(path) == old, "the disk refuses the second half: the old file whole");
    }
    {
        // a missing folder made first (its own error: 3), then a write cut short with no error number of Windows' (a pipe with
        // room for one of the pieces text is written in, 5 KB each): the reason told is the write's, not the folder's
        Wipe(dir + L"FLvibed\\");
        wholefile::Draft d(deep, wholefile::kText);
        HANDLE from = nullptr, to = nullptr;
        DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
        const bool pipe = d.f && CreatePipe(&from, &to, nullptr, 8000) && SetNamedPipeHandleState(to, &mode, nullptr, nullptr);
        const int end = pipe ? _open_osfhandle(reinterpret_cast<intptr_t>(to), _O_TEXT) : -1;
        if (end >= 0)
            _dup2(end, _fileno(d.f)), _close(end), fwrite(text.data(), 1, text.size(), d.f);
        DWORD held = 0;
        const bool cutShort = end >= 0 && ferror(d.f) && PeekNamedPipe(from, nullptr, 0, nullptr, &held, nullptr) && held > 0;
        const bool wrote = d.Place(wholefile::kNoWait, why);
        Ask(cutShort && !wrote && d.error == ERROR_WRITE_FAULT, "a write cut short after a missing folder: the write's reason, not the folder's");
        printf("        (error %lu)\n", d.error);
        if (from)
            CloseHandle(from);
    }
    Wipe(dir + L"FLvibed\\");

    printf("a write cut half way (the process ends itself):\n");
    wchar_t self[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const std::wstring cut = L"\"" + std::wstring(self) + L"\" files --cut \"" + path + L"\"";
    Put(path, old);
    Ask(Run(cut) == kCutExit && Bytes(path) == old, "through core\\wholefile.h: the old file whole");
    Ask(wholefile::Write(path, text, why) && Bytes(path) == text, "and the next write takes its place");
    Put(path, old);
    const int code = Run(cut + L" inplace");
    const std::string left = Bytes(path);
    Ask(code == kCutExit && left != old && left.size() < old.size(), "the same cut in a file written in place loses it (the check can fail)");
    printf("        (%zu of %zu bytes left there)\n", left.size(), old.size());

    // two threads, one file: each write whole, whichever is last
    const std::string a = Crlf(Lines("a")), b = Crlf(Lines("b"));
    Put(path, a);
    std::atomic<int> torn{0}, placed{0};
    const auto write = [&](const std::string& s)
    {
        std::string w;
        for (int i = 0; i < 200; ++i)
            placed += wholefile::Write(path, s, w, wholefile::kNoWait);
    };
    std::atomic<bool> done{false};
    std::thread look([&] {
        while (!done)
        {
            const HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE)
                continue;
            std::string s(a.size() + b.size(), '\0');
            DWORD got = 0;
            const BOOL read = ReadFile(h, &s[0], static_cast<DWORD>(s.size()), &got, nullptr);
            CloseHandle(h);
            s.resize(got);
            torn += read && s != a && s != b;
        }
    });
    std::thread one(write, a), two(write, b);
    one.join(), two.join(), done = true, look.join();
    const std::string last = Bytes(path);
    Ask(!torn && placed > 0 && (last == a || last == b), "two threads writing one file, a third reading: never a part, never a mix");
    printf("        (%d of 400 placed, the others refused whole)\n", placed.load());

    printf("the time of one write of %zu KB, the median of 41 (a measure, never a failure):\n", old.size() / 1024);
    const double inPlace = Ms([&] { if (FILE* f = _wfsopen(path.c_str(), L"w", _SH_DENYRW)) fputs(text.c_str(), f), fclose(f); });
    int refused = 0;
    const auto place = [&](wholefile::Wait wait) { wholefile::Draft d(path, wholefile::kText); fputs(text.c_str(), d.f); refused += !d.Place(wait, why); };
    const double noWait = Ms([&] { place(wholefile::kNoWait); });
    const double forDisk = Ms([&] { place(wholefile::kForDisk); });
    printf("        in place %.2f ms, kNoWait %.2f ms, kForDisk %.2f ms\n", inPlace, noWait, forDisk);
    Ask(!refused, "82 saves one right after the other: none refused");
    DeleteFileW(path.c_str());
    Ask(FilesIn(dir) == 1, "nothing left but the cut write's own half"); // (its process ended before it could take it away)
}

void Carried(const std::wstring& dir)
{
    printf("an old settings file (core\\settings.h Load):\n");
    wchar_t brief[MAX_PATH] = {};
    GetShortPathNameW(dir.c_str(), brief, MAX_PATH); // (Windows' narrow calls, as the settings use)
    const std::wstring path = brief + std::wstring(L"old.ini");
    char narrow[MAX_PATH] = {};
    WideCharToMultiByte(CP_ACP, 0, path.c_str(), -1, narrow, MAX_PATH, nullptr, nullptr);
    const std::string ini = narrow;
    int flight = -1, font = -1;
    const settings::Def defs[] = {{"hud_flight", settings::Int, &flight, 0, 1, ""}, {"font", settings::Int, &font, 0, 3, ""}};
    const settings::Carry carry[] = {{1, "hud_flight", "0", "1"}, {2, "font", "0", "3"}};
    const auto load = [&] { flight = font = -1, settings::Load("Controller", ini, defs, 2, carry, 2); };
    const std::string head = "; a comment of the player's\r\n[Controller]\r\n; help\r\n", tail = "unknown_key = 7\r\n\r\n[Autopilot]\r\nrole = 1\r\n";

    load();
    Ask(GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES, "no file: none is made (the first run writes it with its comments)");
    // the revision comes though no row was carried; nothing else in the file changes
    Put(path, head + "hud_flight = 1\r\nfont = 2\r\n" + tail);
    load();
    Ask(flight == 1 && font == 2 && Bytes(path) == head + "hud_flight = 1\r\nfont = 2\r\nunknown_key = 7\r\nsettings_rev=2\r\n\r\n[Autopilot]\r\nrole = 1\r\n",
        "no row to carry, no revision: the revision written, every other byte as it was");
    WritePrivateProfileStringA("Controller", "hud_flight", "0", ini.c_str()); // (by hand, after)
    load();
    const bool first = flight == 0;
    load();
    Ask(first && flight == 0, "the old default set by hand after that stays, also at the next start");
    Put(path, head + "hud_flight = 0\r\nfont = 0\r\n" + tail);
    load();
    Ask(flight == 1 && font == 3 && GetPrivateProfileIntA("Controller", settings::kRevKey, 0, ini.c_str()) == 2, "the old defaults are carried, with the revision");
    Put(path, head + "hud_flight = 0\r\nfont = 0\r\nsettings_rev = 1\r\n" + tail);
    load();
    Ask(flight == 0 && font == 3 && GetPrivateProfileIntA("Controller", settings::kRevKey, 0, ini.c_str()) == 2, "a file one revision behind: only the later row");
    // one that cannot be written reads as carried and keeps its bytes
    const std::string locked = head + "hud_flight = 0\r\n" + tail;
    Put(path, locked);
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY);
    load();
    Ask(flight == 1 && Bytes(path) == locked, "a read-only file reads as carried, not a byte of it changed");
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    DeleteFileW(path.c_str());
}

// ---- single keys (core\iniwrite.h) held against Windows' own calls: the same changes made to two copies of one file, by
// WritePrivateProfileString and by the writer; GetPrivateProfileString then reads every key of both, and the bytes are compared.
struct Change
{
    const char* section;
    const char* key;
    const char* value; // null: the key removed
};

std::string ReadKey(const std::string& ini, const char* section, const char* key)
{
    char buf[512] = {};
    const DWORD n = GetPrivateProfileStringA(section, key, "<none>", buf, sizeof buf, ini.c_str());
    return std::string(buf, n);
}

void SetKeys(const std::string& ini, const std::vector<Change>& changes, bool windows, std::string& why, bool& ok)
{
    ok = true;
    if (windows)
    {
        for (const Change& c : changes)
            ok = WritePrivateProfileStringA(c.section, c.key, c.value, ini.c_str()) && ok;
        return;
    }
    iniwrite::Edit edit(ini);
    for (const Change& c : changes)
        if (c.value)
            edit.Set(c.section, c.key, c.value);
        else
            edit.Remove(c.section, c.key);
    ok = edit.Write(wholefile::kNoWait, why);
}

struct Held
{
    bool ok = false, reads = false, bytes = false;
    std::string windows, ours, differs; // the two files after; the first key read otherwise
};
Held Hold(const std::string& a, const std::string& b, const std::string& file, const std::vector<Change>& changes)
{
    static const char* const kSections[] = {"S", "T", "U"};
    static const char* const kKeys[] = {"a", "b", "k", "n", "z", "c d"};
    Held h;
    std::string why;
    bool one = false, two = false;
    Put(wholefile::Wide(a), file), Put(wholefile::Wide(b), file);
    SetKeys(a, changes, true, why, one), SetKeys(b, changes, false, why, two);
    h.ok = one && two, h.reads = true;
    const iniwrite::Edit after(b);
    for (const char* s : kSections)
        for (const char* k : kKeys)
        {
            const std::string w = ReadKey(a, s, k);
            std::string own;
            if (!after.Get(s, k, own))
                own = "<none>";
            if (h.reads && (w != ReadKey(b, s, k) || w != own))
                h.reads = false, h.differs = std::string(s) + "." + k + ": Windows' file reads \"" + w + "\", ours \"" + ReadKey(b, s, k) + "\", the writer itself \"" + own + "\"";
        }
    h.windows = Bytes(wholefile::Wide(a)), h.ours = Bytes(wholefile::Wide(b));
    h.bytes = h.windows == h.ours;
    return h;
}

std::string Utf16(const std::string& s, bool mark)
{
    std::string out = mark ? "\xff\xfe" : "";
    for (const char c : s)
        out += c, out += '\0';
    return out;
}
std::string Shown(const std::string& s)
{
    std::string out;
    char hex[8];
    for (const char c : s.substr(0, 70))
        if (c == '\r' || c == '\n')
            out += c == '\r' ? "\\r" : "\\n";
        else if (static_cast<unsigned char>(c) >= 32 && static_cast<unsigned char>(c) < 127)
            out += c;
        else
            sprintf_s(hex, "\\x%02x", static_cast<unsigned char>(c)), out += hex;
    return s.size() > 70 ? out + "..." : out;
}

// a settings file of `rows` commented keys, as the first run writes it
std::string Commented(int rows)
{
    std::string s = "; a settings file\r\n[Controller]\r\n";
    for (int i = 0; i < rows; ++i)
        s += "; what this row does, its values and the reason of its default, in a line of help as long as these usually are, up to here\r\nrow_" +
             std::to_string(i) + " = " + std::to_string(i % 7) + "\r\n\r\n";
    return s + "[Other mod]\r\nkeep = me\r\n";
}

// Where the bytes may differ from Windows', each for a reason named in core\iniwrite.h.
enum May { kSame, kLeft, kLineEnd, kNoEnd, kIndent };
const char* const kMay[] = {"", "reads so already: left as it stands", "the file's own line end", "no last line end: left so", "its blanks go with it"};
struct Row
{
    const char* what;
    std::string file;
    std::vector<Change> changes;
    May may = kSame;
};

void Table(const std::string& a, const std::string& b, bool show)
{
    using namespace std::string_literals;
    const std::string whole = "; c\r\n[S]\r\na=1\r\nk = 1\r\nb=3\r\n\r\n; tail\r\n[T]\r\nz=1\r\n";
    const std::vector<Change> set = {{"S", "k", "2"}}, gone = {{"S", "k", nullptr}};
    const std::vector<Row> rows = {
        {"a key changed", whole, set},
        {"a key added", whole, {{"S", "n", "2"}}},
        {"a key removed", whole, gone},
        {"a key that is not there removed", whole, {{"S", "n", nullptr}}},
        {"a section added", whole, {{"U", "k", "2"}}},
        {"a section added, the file ends in blank lines", "[T]\r\nz=1\r\n\r\n\r\n", set},
        {"four changes at once, two sections", whole, {{"S", "k", "9"}, {"S", "n", "8"}, {"U", "k", "1"}, {"S", "a", nullptr}}},
        {"one key set twice", whole, {{"S", "k", "9"}, {"S", "k", "8"}}},
        {"added after the last key, before a comment", "[S]\r\na=1\r\n; x\r\n[T]\r\n", set},
        {"added at the file's end after blank lines", "[S]\r\na=1\r\n; x\r\n\r\n", set},
        {"added to a section with no key", "[S]\r\n; help\r\n[T]\r\n", set},
        {"added to an empty section", "[S]\r\n\r\n[T]\r\nz=1\r\n", set},
        {"two equal keys: the first", "[S]\r\nk=1\r\nk=5\r\n", set},
        {"two equal keys: the first removed", "[S]\r\nk=1\r\nk=5\r\n", gone},
        {"an indented key removed", "[S]\r\n  k=1\r\na=1\r\n", gone, kIndent},
        {"two equal sections: the first", "[S]\r\na=1\r\n[T]\r\n[S]\r\nk=1\r\n", set},
        {"other letter case", "[s]\r\nK=1\r\n", set},
        {"blanks round every name", "  [ S ]  ; c\r\n  k  =  1  \r\n", set},
        {"tabs", "[S]\r\n\tk\t=\t1\t\r\n", set},
        {"a section with no ']'", "[S\r\nk=1\r\n", set},
        {"a line with no '='", "[S]\r\nk\r\nz=1\r\n", set},
        {"the key in a comment", "[S]\r\n ;k=1\r\n", set},
        {"a key before any section", "k=1\r\n[S]\r\na=1\r\n", set},
        {"a quoted value changed", "[S]\r\nk=\"1\"\r\n", set},
        {"a quoted value written", "[S]\r\nk=1\r\n", {{"S", "k", "\" x y \""}}},
        {"a value with blanks round it", "[S]\r\nk=1\r\n", {{"S", "k", "  x y  "}}},
        {"an empty value", "[S]\r\nk=1\r\n", {{"S", "k", ""}}},
        {"a value in an empty one's place", "[S]\r\nk=   \r\n", set},
        {"a note behind the value", "[S]\r\nk=1 ; note\r\n", set},
        {"a value with '='", "[S]\r\nk=a=b\r\n", set},
        {"a section's name with a blank, a key's too", "[S]\r\nc d=1\r\n", {{"S", "c d", "2"}}},
        {"letters of the code page", "[S]\r\na=\xe9\x81\x8d\r\nk=1\r\n", {{"S", "k", "\xe9\x81"}}},
        {"UTF-8 with its mark, a comment first", "\xef\xbb\xbf; c\r\n[S]\r\nk=1\r\n", set},
        {"UTF-8 with its mark, the section first (Windows does not see it)", "\xef\xbb\xbf[S]\r\nk=1\r\n", set},
        {"UTF-16 with its mark", Utf16(whole, true), set},
        {"UTF-16 with its mark, added", Utf16(whole, true), {{"S", "n", "\xe9"}}},
        {"UTF-16 without a mark", Utf16(whole, false), set},
        {"UTF-16, big end first", "\xfe\xff\0[\0S\0]\0\r\0\n\0k\0=\0" "1\0\r\0\n"s, set, kLineEnd},
        {"zero bytes", "[S]\r\na=1\0\r\n\0\0k=1\r\n"s, set},
        {"an empty file", "", set},
        {"200 KB", Commented(1400), {{"Controller", "row_700", "x"}, {"S", "k", "2"}}},
        {"the value it has", whole, {{"S", "k", "1"}}, kLeft},
        {"the value it has, quoted", "[S]\r\nk=\"1\"\r\n", {{"S", "k", "1"}}, kLeft},
        {"LF: changed", "[S]\na=1\nk=1\nb=2\n", set},
        {"LF: added", "[S]\na=1\nb=2\n\n[T]\nz=1\n", set, kLineEnd},
        {"LF: a section added", "[T]\nz=1\n", set, kLineEnd},
        {"CR alone", "[S]\ra=1\rk=1\rb=2\r", set, kLineEnd},
        {"CR CR LF", "[S]\r\r\na=1\r\r\n[T]\r\r\n", set, kLineEnd},
        {"no last line end, that line changed", "[S]\r\nk=1", set, kNoEnd},
        {"no last line end, another line changed", "[S]\r\nk=1\r\na=1", set, kNoEnd},
        {"no last line end, a key added", "[S]\r\na=1", set},
        {"no last line end, a section added", "[T]\r\nz=1", set},
        {"no last line end, that line removed", "[S]\r\na=1\r\nk=1", gone},
        {"a Ctrl-Z at the end", "[S]\r\na=1\r\n\x1a", set, kNoEnd},
    };
    int bad = 0, same = 0;
    for (const Row& r : rows)
    {
        const Held h = Hold(a, b, r.file, r.changes);
        const bool ok = h.ok && h.reads && h.bytes == (r.may == kSame);
        bad += !ok, same += h.bytes;
        if (show || !ok)
            printf("  %s  %-66s %s%s\n", ok ? "ok  " : "FAIL", r.what, h.bytes ? "the same bytes" : kMay[r.may], h.reads ? "" : "; READS OTHERWISE");
        if (!ok || (show && !h.bytes))
            printf("          before  %s\n          Windows %s\n          ours    %s\n%s%s", Shown(r.file).c_str(), Shown(h.windows).c_str(), Shown(h.ours).c_str(), h.differs.empty() ? "" : "          ",
                   h.differs.empty() ? "" : (h.differs + "\n").c_str());
    }
    char line[160];
    sprintf_s(line, "%zu odd files: every key read as from Windows' own write, %d of them the same bytes", rows.size(), same);
    Ask(!bad, line);
}

// Files put together at random from lines Windows reads in some way of its own: plain ones (CR LF, every line ended) must come out
// byte for byte as Windows' write, the others must read the same.
void Random(const std::string& a, const std::string& b, int files)
{
    static const char* const kLines[] = {"[S]", "[T]", "[s]", " [ S ] x", "[U", "a=1", "k=x", "K = y", "k\t=1  ", "b=\"q\"", "n='", "z=1 ; n", "; k=9", " ;c", "k", "=5", "", "  ", "a==", "c d = 4", "\xe9=\xe8"};
    static const char* const kEnds[] = {"\r\n", "\n", "\r", "\r\r\n"};
    static const char* const kOdd[] = {"\x1a", "\v", "\f k=3", "[]", "a=\x1a", "\xef\xbb\xbf[S]"};
    static const char* const kSections[] = {"S", "T", "U"};
    static const char* const kKeys[] = {"a", "b", "k", "n", "z", "c d"};
    static const char* const kValues[] = {"new", "\"new 2\"", " 33", "n=w", nullptr};
    unsigned seed = 20261219;
    const auto roll = [&seed](unsigned n) { return seed = seed * 1664525u + 1013904223u, (seed >> 12) % n; };
    int plain = 0, unequal = 0, misread = 0, unicode = 0;
    for (int i = 0; i < files; ++i)
    {
        const bool isPlain = i % 3 != 0;
        std::string file;
        const unsigned lines = 1 + roll(12);
        for (unsigned l = 0; l < lines; ++l)
        {
            file += !isPlain && !roll(6) ? kOdd[roll(6)] : kLines[roll(21)];
            if (isPlain)
                file += "\r\n";
            else if (l + 1 < lines || roll(2))
                file += kEnds[roll(4)];
        }
        if (!isPlain && !roll(3))
            file = Utf16(file, roll(2) != 0), ++unicode;
        else if (IsTextUnicode(file.data(), static_cast<int>(file.size()), nullptr))
            continue; // (two or three letters Windows takes for UTF-16, and then loses its own keys in)
        std::vector<Change> changes;
        for (unsigned c = 1 + roll(3); c; --c)
            changes.push_back({kSections[roll(3)], kKeys[roll(6)], kValues[roll(5)]});
        const Held h = Hold(a, b, file, changes);
        plain += isPlain;
        const bool wrong = isPlain && !h.bytes, otherwise = !h.ok || !h.reads;
        unequal += wrong, misread += otherwise;
        if ((wrong || otherwise) && unequal + misread <= 4)
        {
            printf("        before  %s\n        Windows %s\n        ours    %s\n        %s\n        ", Shown(file).c_str(), Shown(h.windows).c_str(), Shown(h.ours).c_str(), h.differs.c_str());
            for (const Change& c : changes)
                printf("[%s] %s = %s; ", c.section, c.key, c.value ? c.value : "(removed)");
            printf("\n");
        }
    }
    char line[200];
    sprintf_s(line, "%d random files: all read as from Windows' own write (%d misread), the %d plain ones the same bytes (%d not); %d in UTF-16", files, misread, plain, unequal, unicode);
    Ask(!misread && !unequal, line);
}

FILETIME Written(const std::wstring& path)
{
    WIN32_FILE_ATTRIBUTE_DATA d{};
    GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &d);
    return d.ftLastWriteTime;
}

void Keys(const std::wstring& dir, bool show)
{
    printf("single keys (core\\iniwrite.h) against Windows' own calls:\n");
    wchar_t brief[MAX_PATH] = {};
    GetShortPathNameW(dir.c_str(), brief, MAX_PATH);
    const std::string base = str::Narrow(brief), a = base + "windows.ini", ini = base + "ours.ini";
    const std::wstring path = wholefile::Wide(ini);
    Table(a, ini, show);
    Random(a, ini, show ? 3000 : 300);

    const std::string old = Commented(300);
    const auto read = [&] { return ReadKey(ini, "Controller", "row_5"); };
    std::string why;
    const auto set = [&](const char* value) {
        iniwrite::Edit e(ini);
        e.Set("Controller", "row_5", value);
        return e.Write(wholefile::kNoWait, why);
    };
    // Windows keeps what it read of a file: each write must be in the very next read, its own writes between ours too
    Put(path, old);
    int stale = 0;
    for (int i = 0; i < 400; ++i)
    {
        const std::string v = std::to_string(1000 + i);
        if (i % 4 == 3)
            WritePrivateProfileStringA("Controller", "row_5", v.c_str(), ini.c_str());
        else
            set(v.c_str());
        stale += read() != v;
    }
    Ask(!stale, "400 writes, each read back by GetPrivateProfileString right after: none stale");
    // and a new file in the old one's place with nothing to tell them apart: the same size, the same write time (as it comes, in one
    // tick of the file system's clock; then also set by hand)
    Put(path, "[Controller]\r\nrow_5=1000\r\n");
    int twins = 0, forced = 0, missed = 0;
    for (int i = 0; i < 2000; ++i)
    {
        const std::string v = std::to_string(1000 + i);
        const FILETIME before = Written(path);
        const bool ok = read() != v || !i;
        set(v.c_str());
        FILETIME after = Written(path);
        const bool twin = !CompareFileTime(&before, &after);
        if (!twin && i % 2)
            if (const HANDLE h = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); h != INVALID_HANDLE_VALUE)
                SetFileTime(h, nullptr, nullptr, &before), CloseHandle(h), after = Written(path), forced += !CompareFileTime(&before, &after);
        twins += twin, missed += !ok || read() != v;
    }
    char same[200];
    sprintf_s(same, "a new file of the old one's size and write time (%d in one tick, %d set so), read right after: %d stale", twins, forced, missed);
    Ask(twins + forced > 500 && !missed, same);

    // a file reached through a link, as mod managers lay them
    {
        const std::wstring away = dir + L"away", link = dir + L"link.ini", real = away + L"\\real.ini", over = dir + L"over";
        const std::string text = "; mine\r\n[S]\r\nk=1\r\n", then = "; mine\r\n[S]\r\nk=2\r\n";
        const auto key = [&](const std::wstring& at) { iniwrite::Edit e(str::Narrow(at)); e.Set("S", "k", "2"); return e.Write(wholefile::kNoWait, why); };
        CreateDirectoryW(away.c_str(), nullptr);
        Put(real, text);
        if (CreateSymbolicLinkW(link.c_str(), real.c_str(), 0x2)) // (SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE: developer mode)
        {
            Ask(key(link) && Bytes(real) == then && (GetFileAttributesW(link.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) && FilesIn(away + L"\\") == 1, "a settings file that is a symbolic link: the file it leads to written, the link stays");
            DeleteFileW(real.c_str());
            why.clear();
            Ask(!key(link) && !why.empty() && GetFileAttributesW(link.c_str()) != INVALID_FILE_ATTRIBUTES && FilesIn(away + L"\\") == 0, "the link leads nowhere: nothing written, the link stays, the reason told");
            DeleteFileW(link.c_str());
        }
        else
            printf("  NOT RUN  a symbolic link to a file: Windows allows none here (error %lu)\n", GetLastError());
        Put(real, text);
        if (Run(L"cmd.exe /c mklink /J \"" + over + L"\" \"" + away + L"\"") == 0)
        {
            Ask(key(over + L"\\real.ini") && Bytes(real) == then && (GetFileAttributesW(over.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) && FilesIn(away + L"\\") == 1, "a settings file in a linked folder (a junction): the same");
            RemoveDirectoryW(over.c_str());
        }
        else
            printf("  NOT RUN  a linked folder: mklink /J failed\n");
        DeleteFileW(real.c_str()), RemoveDirectoryW(away.c_str());
    }

    Put(path, old);
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY);
    why.clear();
    Ask(set("5") && why.empty() && Bytes(path) == old, "nothing to change: no write at all (a read-only file says nothing)");
    Ask(!set("x") && !why.empty() && Bytes(path) == old, "a read-only file: the old one whole, the reason told");
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    for (const DWORD share : {0ul, static_cast<DWORD>(FILE_SHARE_READ | FILE_SHARE_WRITE), static_cast<DWORD>(FILE_SHARE_DELETE)})
    {
        // (the last: not to be read, yet a file could be put in its place: one key alone would take it)
        const HANDLE open = CreateFileW(path.c_str(), GENERIC_READ, share, nullptr, OPEN_EXISTING, 0, nullptr);
        why.clear();
        const bool wrote = set("x");
        CloseHandle(open);
        Ask(open != INVALID_HANDLE_VALUE && !wrote && Bytes(path) == old && !why.empty(),
            !share ? "the file locked: the old one whole, the reason told" : share & FILE_SHARE_READ ? "the file open in an editor: the same" : "the file locked but free to be replaced: not replaced by the one key");
        printf("        (\"%s\")\n", why.substr(why.find_last_of('\\') + 1).c_str());
    }
    // what the player keeps while the file is held open (core\settings_owed.h): owed by key, written once it can be
    {
        settings::OwedWrites owed;
        std::string value, said;
        const auto say = [&said](const char* line) { said += line; };
        bool ownersWrite = false;
        int owners = 0;
        const auto save = [&](const char*) { return ++owners, ownersWrite; };
        const HANDLE open = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        owed.Row(ini, "Controller", "row_5", "first"), owed.Row(ini, "Controller", "row_6", nullptr), owed.Section("Autopilot");
        const bool refused = !owed.Pay(save, say) && !said.empty() && Bytes(path) == old;
        owed.Row(ini, "Controller", "row_5", "second");
        Ask(open != INVALID_HANDLE_VALUE && refused && owed.Holds("Controller", "row_5", value) && value == "second" && owed.Holds("Controller", "row_6", value) && value.empty() && owed.At(2) && !owed.At(3),
            "kept while the file is held open: still owed, the newest value by key, the file as it was");
        said.clear();
        CloseHandle(open);
        Ask(!owed.Pay(save, say) && said.empty() && !owed.Holds("Controller", "row_5", value) && read() == "second" && ReadKey(ini, "Controller", "row_6") == "<none>" && owed.At(0) && !strcmp(owed.At(0), "Autopilot") && !owed.At(1),
            "let go: the next try writes it; a section whose owner still cannot write stays owed alone");
        ownersWrite = true;
        Ask(owed.Pay(save, say) && !owed.At(0) && owners == 3, "and its owner's next try ends it");
        Put(path, old);
    }
    const std::wstring bare = dir.substr(0, dir.size() - 1);
    const int files = FilesIn(dir);
    if (Run(L"icacls.exe \"" + bare + L"\" /deny *S-1-1-0:(WD)") == 0)
    {
        const bool wrote = set("x");
        Ask(Run(L"icacls.exe \"" + bare + L"\" /remove:d *S-1-1-0") == 0 && !wrote && Bytes(path) == old && FilesIn(dir) == files, "a folder that takes no new file: the old one whole");
    }
    else
        Ask(false, "icacls could not close the folder: not judged");
    const FILETIME was = Written(path);
    Ask(set("5") && Written(path).dwLowDateTime == was.dwLowDateTime && Bytes(path) == old, "the value it has: the file not written");

    // what the settings ask of it: a whole section saved with one value changed
    int rows[3] = {1, 2, 3};
    bool on = true;
    const settings::Def defs[] = {{"one", settings::Int, &rows[0], 0, 9, ""}, {"two", settings::Int, &rows[1], 0, 9, ""}, {"three", settings::Int, &rows[2], 0, 9, ""}, {"on", settings::Bool, &on, 0, 1, ""}};
    const std::string hand = "; mine\r\n[Subtitles]\r\none = 1 ; my note\r\ntwo  =  2\r\nthree=99\r\nON = yes\r\nnot_ours = 7\r\n\r\n[Other mod]\r\nkeep = me";
    Put(path, hand);
    rows[1] = 5, rows[2] = 9;
    settings::Save("Subtitles", ini, defs, 4);
    Ask(Bytes(path) == "; mine\r\n[Subtitles]\r\none = 1 ; my note\r\ntwo  =5\r\nthree=9\r\nON = yes\r\nnot_ours = 7\r\n\r\n[Other mod]\r\nkeep = me",
        "a section saved: the changed value alone written (one out of its range too), the player's note and \"yes\" left");
    printf("        (%s)\n", Shown(Bytes(path)).c_str());

    // the writer itself ended while its new file is being written, a little later each round: one of the two files each time
    wchar_t self[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const auto with = [](const char* line) { std::string s = Commented(1400); return s.replace(s.find("row_5 = 5\r\n"), 11, line); };
    const std::string first = with("row_5 =one\r\n"), second = with("row_5 =two\r\n");
    constexpr int kEnds = 40;
    int torn = 0, ended = 0, changed = 0, part = 0;
    for (int i = 0; i < kEnds; ++i)
    {
        Put(path, first);
        ended += Run(L"\"" + std::wstring(self) + L"\" files --loop \"" + path + L"\" " + std::to_wstring(i * 25)) == kCutExit;
        const std::string left = Bytes(path);
        torn += left != first && left != second, changed += left == second;
        WIN32_FIND_DATAW fd;
        const HANDLE h = FindFirstFileW((path + L".*.tmp").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        FindClose(h);
        part += Bytes(dir + fd.cFileName).size() < first.size();
        DeleteFileW((dir + fd.cFileName).c_str());
    }
    Ask(ended == kEnds && part > 0 && !torn, "ended by force while it writes 200 KB: the old file or the new one, never a part");
    printf("        (%d times; %d of them with its new file half written, %d after it took its place; %d torn)\n", ended, part, changed, torn);

    printf("the time of a save on the game's thread, the median of 41, OLD sections of 5 (a measure, never a failure):\n");
    for (const int n : {300, 1400})
    {
        const std::string text = Commented(n);
        std::vector<int> values(100);
        std::vector<std::string> names(100);
        std::vector<settings::Def> many;
        for (int i = 0; i < 100; ++i)
            values[i] = i % 7, names[i] = "row_" + std::to_string(i);
        for (int i = 0; i < 100; ++i)
            many.push_back({names[i].c_str(), settings::Int, &values[i], 0, 1000000, ""});
        int turn = 0;
        const auto windows = [&](size_t count) { values[0] = ++turn; for (size_t i = 0; i < count; ++i) WritePrivateProfileStringA("Controller", many[i].name, settings::Value(many[i]).c_str(), ini.c_str()); };
        Put(path, text);
        const double one = Ms([&] { windows(1); }), all = Ms([&] { windows(100); }, 5);
        Put(path, text);
        const double newOne = Ms([&] { values[0] = ++turn, settings::Save("Controller", ini, many.data(), 1); }), newAll = Ms([&] { values[0] = ++turn, settings::Save("Controller", ini, many.data(), 100); }),
                     none = Ms([&] { settings::Save("Controller", ini, many.data(), 100); });
        printf("        %3zu KB: one key OLD %.2f ms, NEW %.2f ms; a section of 100 rows, one changed OLD %.2f ms, NEW %.2f ms; nothing changed NEW %.2f ms\n", text.size() / 1024, one, newOne, all, newAll, none);
    }
    DeleteFileA(a.c_str()), DeleteFileA(ini.c_str());
}

// What an upgrade's first start writes (core\settings_reset.h, settings.h ApplyMerges): 0.5.0's reset, once, and a merge.
void Moved(const std::wstring& dir)
{
    printf("an older release's settings at the first start (core\\settings_reset.h, settings.h ApplyMerges):\n");
    wchar_t brief[MAX_PATH] = {};
    GetShortPathNameW(dir.c_str(), brief, MAX_PATH);
    const std::string base = str::Narrow(brief), own = base + "FLvibed.ini", pad = base + "FLController.ini";
    const std::wstring ownW = wholefile::Wide(own), padW = wholefile::Wide(pad);
    const std::wstring suffix = wholefile::Wide(settings_reset::kBackupSuffix);
    const std::string was = "; mine\r\n[Controller]\r\nrumble = 60\r\nhud_context = 1\r\nkept = 7 ; a note\r\n\r\n[Autopilot]\r\nauto_fire = 1\r\nrole = 0\r\n";
    std::string why;
    Put(padW, was);
    Put(ownW, "[Modules]\r\nhud = 0\r\n");
    const int aside = settings_reset::Run(base.c_str(), why);
    Ask(aside == 2 && Bytes(ownW) == "[FLvibed]\r\nsettings_version=3\r\nreset_told=0\r\n" && Bytes(ownW + suffix) == "[Modules]\r\nhud = 0\r\n" && Bytes(padW + suffix) == was,
        "a release that resets: the old files aside whole, the stamp and the word owed in a new one");
    Ask(settings_reset::Run(base.c_str(), why) == -1 && Bytes(ownW) == "[FLvibed]\r\nsettings_version=3\r\nreset_told=0\r\n", "once: the next start moves nothing");
    Ask(!settings_reset::ToldWords(base.c_str()).empty() && settings_reset::StampTold(base.c_str(), why) && settings_reset::ToldWords(base.c_str()).empty(),
        "the word said once, then stamped");
    DeleteFileW((ownW + suffix).c_str()), DeleteFileW((padW + suffix).c_str());
    Put(ownW, "[Modules]\r\nhud = 0\r\n[FLvibed]\r\nsettings_version = 2\r\nfirst_card = 2\r\n");
    Put(padW, was);
    Ask(settings_reset::Run(base.c_str(), why) == 2 && Bytes(ownW) == "[FLvibed]\r\nsettings_version=3\r\nfirst_card=2\r\nreset_told=0\r\n", "0.4.x's stamp: reset, the first card's stamp kept (its card is not shown again)");
    Put(padW, was);
    Ask(settings_reset::Run(base.c_str(), why) == -1 && Bytes(padW) == was, "a file of before put back by hand later is read as it is");
    {
        // again over those backups; first with the stamp refused (a folder stands where its draft goes), then with one file held
        const std::string ownOld = "[Modules]\r\nhud = 0\r\n[FLvibed]\r\nsettings_version = 2\r\nfirst_card = 2\r\n"; // (the backups of the last reset)
        const std::string own1 = "[Modules]\r\nhud = 1\r\n", pad1 = "[Controller]\r\nrumble = 7\r\n";
        const std::wstring draft = ownW + L"." + std::to_wstring(GetCurrentThreadId()) + L".tmp", asideOwn = ownW + suffix, asidePad = padW + suffix;
        const std::wstring own2 = ownW + L".2" + suffix, pad2 = padW + L".2" + suffix;
        const auto stands = [&] { return Bytes(ownW) == own1 && Bytes(padW) == pad1 && Bytes(asideOwn) == ownOld && Bytes(asidePad) == was && GetFileAttributesW(pad2.c_str()) == INVALID_FILE_ATTRIBUTES; };
        Put(ownW, own1), Put(padW, pad1);
        why.clear();
        CreateDirectoryW(draft.c_str(), nullptr);
        const int refused = settings_reset::Run(base.c_str(), why);
        RemoveDirectoryW(draft.c_str());
        Ask(refused == 0 && !why.empty() && stands(), "the stamp refused: every file back in its place, the older backups as they were, the reason told");
        printf("        (\"%s\")\n", why.substr(why.find_last_of('\\') + 1).c_str());
        const HANDLE open = CreateFileW(padW.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        why.clear();
        const int held = settings_reset::Run(base.c_str(), why);
        CloseHandle(open);
        Ask(held == 0 && !why.empty() && stands(), "one file held open: the same");
        Ask(settings_reset::Run(base.c_str(), why) == 2 && Bytes(ownW) == "[FLvibed]\r\nsettings_version=3\r\nreset_told=0\r\n" && Bytes(asideOwn) == ownOld && Bytes(asidePad) == was && Bytes(own2) == own1 && Bytes(pad2) == pad1,
            "the next start: moved aside beside the older backups (.2), none written over");
        DeleteFileW(own2.c_str()), DeleteFileW(pad2.c_str());
    }
    Ask(settings_reset::StampCardSeen(base.c_str(), why) &&Bytes(ownW) == "[FLvibed]\r\nsettings_version=3\r\nreset_told=0\r\nfirst_card=2\r\n", "the first card's stamp beside it");

    int does = 0;
    const settings::Def defs[] = {{"role", settings::Int, &does, 0, 2, ""}};
    const settings::Merge merge[] = {{"role", {"auto_fire"}, {"1", "0"}}};
    const auto load = [&] { does = 0, settings::Load("Autopilot", pad, defs, 1), settings::ApplyMerges("Autopilot", pad, defs, 1, merge, 1); };
    Put(padW, "; mine\r\n[Autopilot]\r\nauto_fire = off\r\nother = 1\r\n");
    load();
    Ask(does == 1 && Bytes(padW) == "; mine\r\n[Autopilot]\r\nother = 1\r\nrole=1\r\n", "a retired key read as the new one, and the two lines changed in one write");
    load();
    Ask(does == 1 && Bytes(padW) == "; mine\r\n[Autopilot]\r\nother = 1\r\nrole=1\r\n", "and read so from then on");
    for (const std::wstring& f : {ownW, padW, ownW + suffix, padW + suffix})
        DeleteFileW(f.c_str());
}

// (its own, for the check above) one key written to and fro until a second thread sees the new file beside it and, `us` later, ends all
int Loop(const std::string& file, int us)
{
    std::thread([beside = wholefile::Wide(file) + L".*.tmp", us] {
        WIN32_FIND_DATAW fd;
        HANDLE h = INVALID_HANDLE_VALUE;
        while (h == INVALID_HANDLE_VALUE)
            h = FindFirstFileW(beside.c_str(), &fd);
        LARGE_INTEGER f, from, now;
        QueryPerformanceFrequency(&f), QueryPerformanceCounter(&from);
        do
            QueryPerformanceCounter(&now);
        while ((now.QuadPart - from.QuadPart) * 1000000 / f.QuadPart < us);
        TerminateProcess(GetCurrentProcess(), kCutExit);
    }).detach();
    for (const ULONGLONG until = GetTickCount64() + 15000; GetTickCount64() < until;)
        for (const char* v : {"two", "one"})
        {
            std::string why;
            bool ok = false;
            SetKeys(file, {{"Controller", "row_5", v}}, false, why, ok);
        }
    return 2;
}

int Cut(const std::string& file, bool inPlace)
{
    const std::wstring path = wholefile::Wide(file);
    const std::string text = Lines("new");
    if (inPlace)
    {
        FILE* f = _wfsopen(path.c_str(), L"w", _SH_DENYRW);
        if (!f)
            return 2;
        fputs(text.substr(0, text.size() / 2).c_str(), f), fflush(f);
        TerminateProcess(GetCurrentProcess(), kCutExit);
    }
    wholefile::Draft d(path, wholefile::kText);
    if (!d.f)
        return 2;
    fputs(text.substr(0, text.size() / 2).c_str(), d.f), fflush(d.f);
    TerminateProcess(GetCurrentProcess(), kCutExit);
    return 2;
}
} // namespace

int Main(int argc, char** argv)
{
    if (argc >= 4 && !strcmp(argv[2], "--cut"))
        return Cut(argv[3], argc > 4);
    if (argc >= 4 && !strcmp(argv[2], "--loop"))
        return Loop(argv[3], argc > 4 ? atoi(argv[4]) : 0);
    const bool table = argc == 3 && !strcmp(argv[2], "--table");
    if (argc > 2 && !table)
        return fprintf(stderr, "flbench files: no options but --table\n"), 2;
    wchar_t temp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp);
    const std::wstring dir = temp + std::wstring(L"flbench_files_") + std::to_wstring(GetCurrentProcessId()) + L"\\";
    if (!CreateDirectoryW(dir.c_str(), nullptr))
        return fprintf(stderr, "flbench files: no folder to try in\n"), 2;
    Writes(dir);
    Carried(dir);
    Moved(dir);
    Keys(dir, table);
    Wipe(dir);
    printf("flbench files: %s\n", g_fails ? (std::to_string(g_fails) + " check(s) FAILED").c_str() : "all hold");
    return g_fails != 0;
}
} // namespace benchfiles
