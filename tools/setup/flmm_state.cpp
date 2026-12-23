// FL Mod Manager's state in a game folder, read only (flmm_state.h says what and from where; docs\research\flmm.md the facts).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "flmm_state.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#pragma comment(lib, "advapi32.lib") // (the registry reads)

namespace flmm
{
namespace
{
std::wstring Lower(std::wstring s)
{
    for (wchar_t& c : s)
        c = static_cast<wchar_t>(towlower(c));
    return s;
}
std::wstring StripSlash(std::wstring s)
{
    while (!s.empty() && (s.back() == L'\\' || s.back() == L'/'))
        s.pop_back();
    for (wchar_t& c : s)
        if (c == L'/')
            c = L'\\';
    return s;
}
bool IsFile(const std::wstring& p)
{
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
bool IsDir(const std::wstring& p)
{
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
std::vector<char> ReadBytes(const std::wstring& p)
{
    std::ifstream f(p.c_str(), std::ios::binary);
    return f ? std::vector<char>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()) : std::vector<char>();
}
// FLMM writes File.lst and reads freelancer.ini as ANSI text (its strings are CStringA: dump.c FUN_0042d600)
std::wstring FromAnsi(const std::string& s)
{
    if (s.empty())
        return L"";
    const int n = MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
std::vector<std::wstring> TextLines(const std::wstring& p)
{
    std::vector<std::wstring> out;
    const std::vector<char> b = ReadBytes(p);
    std::string line;
    for (char c : b)
    {
        if (c == '\n')
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            out.push_back(FromAnsi(line));
            line.clear();
        }
        else
            line += c;
    }
    if (!line.empty())
    {
        if (line.back() == '\r')
            line.pop_back();
        out.push_back(FromAnsi(line));
    }
    return out;
}
void CountFiles(const std::wstring& dir, int& n)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        const std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..")
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            CountFiles(dir + L"\\" + name, n);
        else if (Lower(name) != L"file.lst" && Lower(name) != L"autodeletefolder.flmmbak")
            ++n;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
// the file's number of names and its other names (NTFS hard links: FLMM's "linking", flmm.md section 2)
void Links(const std::wstring& path, unsigned long& links, std::vector<std::wstring>& others)
{
    links = 0;
    others.clear();
    HANDLE h = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    BY_HANDLE_FILE_INFORMATION fi = {};
    if (GetFileInformationByHandle(h, &fi))
        links = fi.nNumberOfLinks;
    CloseHandle(h);
    if (links <= 1)
        return;
    // the other names: FindFirstFileNameW gives them volume-relative ("\dir\file"); the volume's root is put before them
    wchar_t vol[MAX_PATH] = {};
    if (!GetVolumePathNameW(path.c_str(), vol, MAX_PATH))
        return;
    std::wstring root = StripSlash(vol);
    std::wstring self = Lower(StripSlash(path));
    DWORD len = 0;
    std::wstring buf(1024, L'\0');
    len = static_cast<DWORD>(buf.size());
    HANDLE f = FindFirstFileNameW(path.c_str(), 0, &len, &buf[0]);
    if (f == INVALID_HANDLE_VALUE)
        return;
    do
    {
        const std::wstring full = root + std::wstring(buf.c_str());
        if (Lower(full) != self && others.size() < 4)
            others.push_back(full);
        len = static_cast<DWORD>(buf.size());
    } while (FindNextFileNameW(f, &len, &buf[0]));
    FindClose(f);
}
bool SameBytes(const std::wstring& a, const std::wstring& b)
{
    WIN32_FILE_ATTRIBUTE_DATA x = {}, y = {};
    if (!GetFileAttributesExW(a.c_str(), GetFileExInfoStandard, &x) || !GetFileAttributesExW(b.c_str(), GetFileExInfoStandard, &y))
        return false;
    if (x.nFileSizeHigh != y.nFileSizeHigh || x.nFileSizeLow != y.nFileSizeLow || x.nFileSizeHigh || x.nFileSizeLow > (64u << 20))
        return false;
    return ReadBytes(a) == ReadBytes(b);
}
std::wstring Num(size_t n) { return std::to_wstring(n); }
std::wstring RegString(HKEY k, const wchar_t* name)
{
    DWORD type = 0, size = 0;
    if (RegQueryValueExW(k, name, nullptr, &type, nullptr, &size) != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
        return L"";
    std::wstring s(size / sizeof(wchar_t) + 1, L'\0');
    if (RegQueryValueExW(k, name, nullptr, &type, reinterpret_cast<BYTE*>(&s[0]), &size) != ERROR_SUCCESS)
        return L"";
    return std::wstring(s.c_str());
}
} // namespace

std::string Utf8(const std::wstring& w)
{
    if (w.empty())
        return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}
std::wstring FromUtf8(const std::string& s)
{
    if (s.empty())
        return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

Registry ReadRegistry()
{
    Registry r;
    HKEY k = nullptr;
    // FLMM is a 32-bit program: its HKLM\Software is the 32-bit view (WOW6432Node on 64-bit Windows). KEY_READ only.
    const LONG e = RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Freelancer Mod Manager", 0, KEY_READ | KEY_WOW64_32KEY, &k);
    if (e == ERROR_FILE_NOT_FOUND)
        return r;
    if (e != ERROR_SUCCESS)
    {
        r.error = L"FLMM's settings (HKLM\\Software\\Freelancer Mod Manager) could not be read (error " + std::to_wstring(e) + L")";
        return r;
    }
    r.present = true;
    r.where = L"HKLM\\Software\\Freelancer Mod Manager (32-bit view)";
    r.flDir = RegString(k, L"FLDir");
    for (DWORD i = 0;; ++i)
    {
        wchar_t name[256];
        DWORD nameLen = 256, type = 0, data = 0, size = sizeof data;
        const LONG q = RegEnumValueW(k, i, name, &nameLen, nullptr, &type, reinterpret_cast<BYTE*>(&data), &size);
        if (q == ERROR_NO_MORE_ITEMS)
            break;
        if (q == ERROR_SUCCESS && type == REG_DWORD)
            r.flags[name] = data;
    }
    HKEY a = nullptr;
    if (RegOpenKeyExW(k, L"Activated", 0, KEY_READ | KEY_WOW64_32KEY, &a) == ERROR_SUCCESS)
    {
        for (DWORD i = 0;; ++i)
        {
            wchar_t name[512];
            DWORD nameLen = 512, type = 0, size = 0;
            LONG q = RegEnumValueW(a, i, name, &nameLen, nullptr, &type, nullptr, &size);
            if (q == ERROR_NO_MORE_ITEMS)
                break;
            if (q != ERROR_SUCCESS)
                continue;
            std::vector<BYTE> data(size + 4, 0);
            nameLen = 512;
            q = RegEnumValueW(a, i, name, &nameLen, nullptr, &type, data.data(), &size);
            if (q != ERROR_SUCCESS)
                continue;
            if (type == REG_MULTI_SZ && Lower(name) == L"order")
            {
                for (const wchar_t* p = reinterpret_cast<const wchar_t*>(data.data()); *p; p += wcslen(p) + 1)
                    r.order.push_back(p);
            }
            else if (type == REG_SZ || type == REG_EXPAND_SZ)
                r.activated[name] = reinterpret_cast<const wchar_t*>(data.data());
            else if (type == REG_DWORD)
                r.activated[name] = std::to_wstring(*reinterpret_cast<const DWORD*>(data.data()));
            else
                r.activated[name] = L"";
        }
        RegCloseKey(a);
    }
    RegCloseKey(k);
    return r;
}

State Read(const std::wstring& gameRootIn, const Registry* regIn)
{
    State s;
    const std::wstring root = StripSlash(gameRootIn);
    s.reg = regIn ? *regIn : ReadRegistry();
    // the folder FLMM manages: FLDir, else the retail installer's AppPath (FUN_0040bf70, flmm.md section 2)
    std::wstring managed = s.reg.flDir;
    if (s.reg.present && managed.empty() && !regIn)
    {
        HKEY k = nullptr;
        for (const wchar_t* key : {L"Software\\Microsoft\\Microsoft Games\\Freelancer\\1.0", L"Software\\Microsoft\\Microsoft Games\\Freelancer Trial\\1.0"})
            if (managed.empty() && RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ | KEY_WOW64_32KEY, &k) == ERROR_SUCCESS)
            {
                managed = RegString(k, L"AppPath");
                RegCloseKey(k);
            }
    }
    s.regThisFolder = s.reg.present && !managed.empty() && Lower(StripSlash(managed)) == Lower(root);
    if (!s.reg.error.empty())
        s.problems.push_back(s.reg.error);

    // ---- the records: flmmbak\<mod>\ and its File.lst
    const std::wstring bak = root + L"\\flmmbak";
    const bool hasBak = IsDir(bak);
    s.backupFolder = hasBak;
    if (hasBak)
    {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((bak + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                const std::wstring name = fd.cFileName;
                if (name == L"." || name == L".." || !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    continue;
                Mod m;
                m.name = name;
                m.record = true;
                const std::wstring dir = bak + L"\\" + name, lst = dir + L"\\File.lst";
                m.fileList = IsFile(lst);
                CountFiles(dir, m.backups);
                if (m.fileList)
                    for (std::wstring l : TextLines(lst))
                    {
                        if (l.empty())
                            continue;
                        FileEntry e;
                        e.line = l;
                        if (l[0] == L'#' || l[0] == L'*' || l[0] == L'+')
                            e.kind = l[0];
                        else if (l.find(L'\t') != std::wstring::npos)
                            e.kind = L'\t';
                        if (e.kind != L' ')
                        {
                            ++m.outside;
                            m.files.push_back(e);
                            continue;
                        }
                        while (!l.empty() && (l[0] == L'\\' || l[0] == L'/'))
                            l.erase(0, 1);
                        e.path = StripSlash(l);
                        const std::wstring game = root + L"\\" + e.path;
                        const DWORD at = GetFileAttributesW(game.c_str());
                        e.inGame = at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY);
                        e.backup = IsFile(dir + L"\\" + e.path);
                        if (e.inGame)
                        {
                            e.readOnly = (at & FILE_ATTRIBUTE_READONLY) != 0;
                            Links(game, e.links, e.others);
                        }
                        m.files.push_back(e);
                    }
                s.mods.push_back(m);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    // the registry's active mods with no record here (only when the registry manages this folder)
    auto inList = [](const std::vector<std::wstring>& v, const std::wstring& n) {
        for (const std::wstring& x : v)
            if (Lower(x) == Lower(n))
                return true;
        return false;
    };
    auto inMap = [](const std::map<std::wstring, std::wstring>& v, const std::wstring& n, std::wstring* value) {
        for (const auto& x : v)
            if (Lower(x.first) == Lower(n))
                return (value ? *value = x.second : std::wstring()), true;
        return false;
    };
    if (s.regThisFolder)
    {
        std::vector<std::wstring> named = s.reg.order;
        for (const auto& a : s.reg.activated)
            if (!inList(named, a.first))
                named.push_back(a.first);
        for (const std::wstring& n : named)
        {
            bool found = false;
            for (const Mod& m : s.mods)
                found = found || Lower(m.name) == Lower(n);
            if (!found)
            {
                Mod m;
                m.name = n;
                s.mods.push_back(m);
            }
        }
    }
    for (Mod& m : s.mods)
    {
        const bool valued = inMap(s.reg.activated, m.name, &m.options); // (first: it fills the options)
        m.inRegistry = s.regThisFolder && (valued || inList(s.reg.order, m.name));
        if (!s.regThisFolder)
            m.options.clear();
    }

    // ---- the order: FLMM's own (Activated\Order), else the times FLMM wrote each mod's File.lst (at the end of its activation;
    // a copy of the folder keeps a file's last-write time). The backups cannot decide it: of two mods writing one file, both
    // hold a backup of it (the first the original, the later the first's file), so it is not read from them.
    std::vector<Mod> ordered;
    if (s.regThisFolder && !s.reg.order.empty())
    {
        std::vector<bool> used(s.mods.size(), false);
        for (const std::wstring& n : s.reg.order)
            for (size_t i = 0; i < s.mods.size(); ++i)
                if (!used[i] && Lower(s.mods[i].name) == Lower(n))
                    used[i] = true, ordered.push_back(s.mods[i]);
        for (size_t i = 0; i < s.mods.size(); ++i)
            if (!used[i])
                ordered.push_back(s.mods[i]);
        s.orderHow = L"FLMM's own activation order (its settings: Activated\\Order)";
    }
    else if (s.mods.size() <= 1)
    {
        ordered = s.mods;
        s.orderHow = s.mods.empty() ? L"" : L"one mod";
    }
    else
    {
        // each mod's File.lst write time (0 none); two within 2 seconds, or one missing, leave the order not known
        std::vector<std::pair<unsigned long long, Mod>> timed;
        bool sure = true;
        for (const Mod& m : s.mods)
        {
            WIN32_FILE_ATTRIBUTE_DATA a = {};
            unsigned long long t = 0;
            if (m.fileList && GetFileAttributesExW((bak + L"\\" + m.name + L"\\File.lst").c_str(), GetFileExInfoStandard, &a))
                t = (static_cast<unsigned long long>(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime;
            sure = sure && t != 0;
            timed.push_back({t, m});
        }
        std::sort(timed.begin(), timed.end(), [](const auto& a, const auto& b) {
            return a.first != b.first ? a.first < b.first : Lower(a.second.name) < Lower(b.second.name);
        });
        for (size_t i = 1; i < timed.size(); ++i)
            sure = sure && timed[i].first - timed[i - 1].first >= 20000000ull; // (100 ns units: 2 s)
        for (auto& t : timed)
            ordered.push_back(t.second);
        // the mods that write a common file: only then does the order decide what the game shows
        bool shared = false;
        std::set<std::wstring> seen;
        for (const Mod& m : s.mods)
        {
            std::set<std::wstring> mine;
            for (const FileEntry& e : m.files)
                if (e.kind == L' ')
                    mine.insert(Lower(e.path));
            for (const std::wstring& p : mine)
                shared = shared || !seen.insert(p).second;
        }
        s.orderHow = sure ? L"read from the times FLMM wrote each mod's file list (FLMM's own list is not here)"
                   : shared ? L"NOT KNOWN: FLMM's own list is not here and the file lists' times do not tell (shown by those times, then by name)"
                            : L"not known, and it decides nothing: no two mods write the same file (FLMM's own list is not here)";
    }
    s.mods = ordered;

    // ---- who the game shows: the last mod in order to write a path
    {
        std::map<std::wstring, std::pair<size_t, size_t>> last;
        for (size_t i = 0; i < s.mods.size(); ++i)
            for (size_t j = 0; j < s.mods[i].files.size(); ++j)
                if (s.mods[i].files[j].kind == L' ')
                    last[Lower(s.mods[i].files[j].path)] = {i, j};
        for (const auto& l : last)
            s.mods[l.second.first].files[l.second.second].lastWriter = true;
    }

    // ---- per mod: the counts, its own copy (a hard link's other name under ...\mods\<name>\), its title, its problems
    for (Mod& m : s.mods)
    {
        int restored = 0;
        std::wstring firstMissing;
        for (const FileEntry& e : m.files)
        {
            if (e.kind != L' ')
                continue;
            if (!e.inGame)
            {
                ++m.missing;
                if (firstMissing.empty())
                    firstMissing = e.path;
                continue;
            }
            if (e.lastWriter)
                ++m.shown;
            if (e.links > 1)
                ++m.hardLinked;
            if (e.readOnly)
                ++m.readOnly;
            if (e.backup && e.lastWriter && SameBytes(root + L"\\" + e.path, root + L"\\flmmbak\\" + m.name + L"\\" + e.path))
                ++restored;
            if (m.modFolder.empty())
                for (const std::wstring& o : e.others)
                {
                    const std::wstring key = L"\\mods\\" + Lower(m.name) + L"\\";
                    const size_t at = Lower(o).find(key);
                    if (at != std::wstring::npos && IsDir(o.substr(0, at + key.size() - 1)))
                        m.modFolder = o.substr(0, at + key.size() - 1);
                }
        }
        if (!m.modFolder.empty())
            for (const wchar_t* script : {L"\\script.xml", L"\\Script.xml"})
                if (m.title.empty())
                {
                    const std::vector<char> b = ReadBytes(m.modFolder + script);
                    const std::string t(b.begin(), b.end());
                    const size_t h = t.find("<header");
                    const size_t n = h == std::string::npos ? h : t.find("name=\"", h);
                    if (n != std::string::npos && n < h + 200)
                        m.title = FromAnsi(t.substr(n + 6, t.find('"', n + 6) - n - 6));
                }
        const std::wstring label = L"\"" + m.name + L"\"";
        if (!m.record)
            s.problems.push_back(L"FLMM's settings list " + label + L" as active, but this folder has no record of it (flmmbak\\" + m.name +
                                 L"\\ is missing): it was removed by hand or the game folder was replaced, and FLMM cannot undo it.");
        else if (s.reg.present && s.regThisFolder && !m.inRegistry)
            s.problems.push_back(L"flmmbak\\" + m.name + L"\\ holds " + label + L"'s record, but FLMM's settings do not list it as active: it was "
                                 L"deactivated by hand, FLMM's settings were reset, or another FLMM activated it. Its files are still here (" +
                                 Num(m.shown) + L" shown by the game).");
        if (m.record && !m.fileList)
            s.problems.push_back(label + L" has no file list (flmmbak\\" + m.name + L"\\File.lst): which files it wrote is not known, and "
                                 L"FLMM cannot fully undo it.");
        else if (m.record && m.files.empty() && m.backups == 0)
            s.problems.push_back(label + L"'s record is empty (no files listed, no originals kept).");
        if (m.missing)
            s.problems.push_back(label + L" wrote " + Num(m.missing) + L" file" + (m.missing == 1 ? L"" : L"s") + L" that " +
                                 (m.missing == 1 ? L"is" : L"are") + L" gone from the folder (first: " + firstMissing +
                                 L"): removed by hand or by another tool.");
        if (restored)
            s.problems.push_back(label + L": " + Num(restored) + L" of its files hold the original again (the same bytes as its backup): "
                                 L"put back by hand; the mod is partly off.");
        if (m.outside)
            s.notes.push_back(label + L": " + Num(m.outside) + L" file-list line" + (m.outside == 1 ? L"" : L"s") +
                              L" name files outside the game folder or renamed ones (saves, '#' / '+' folders): not checked here.");
        if (m.hardLinked)
            s.notes.push_back(label + L": " + Num(m.hardLinked) + L" of its files are hard links (FLMM's linking was on): the game's "
                              L"file and " + (m.modFolder.empty() ? L"the mod's own copy" : L"the mod's own copy in " + m.modFolder) +
                              L" are one file, so an edit to either changes both.");
        if (m.readOnly)
            s.notes.push_back(label + L": " + Num(m.readOnly) + L" of its files are read-only (FLMM's \"make modified files read-only\").");
    }
    if (s.mods.size() > 1 && s.orderHow.rfind(L"NOT KNOWN", 0) == 0)
        s.problems.push_back(L"The order the mods were switched on in is not known (" + s.orderHow + L").");
    if (hasBak && !s.reg.present)
        s.problems.push_back(L"FL Mod Manager's settings are not on this PC (no HKLM\\Software\\Freelancer Mod Manager): the folder was moved "
                             L"or copied from elsewhere, or FLMM was removed. The mods' files are in place; switching them off needs that FLMM.");
    else if (hasBak && s.reg.present && !s.regThisFolder)
        s.problems.push_back(L"FL Mod Manager on this PC manages another folder (" + (managed.empty() ? std::wstring(L"none set") : managed) +
                             L"): this folder's mods are not the ones it lists.");

    // ---- the generated resource DLLs and their [Resources] lines
    {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((root + L"\\EXE\\flmm*.dll").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
                s.generated.push_back(fd.cFileName);
            while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        bool inRes = false;
        for (const std::wstring& l : TextLines(root + L"\\EXE\\freelancer.ini"))
        {
            std::wstring t = l;
            t.erase(0, t.find_first_not_of(L" \t"));
            if (!t.empty() && t[0] == L'[')
                inRes = Lower(t).rfind(L"[resources]", 0) == 0;
            else if (inRes && Lower(t).find(L"added by flmm") != std::wstring::npos)
                s.resourceLines.push_back(t);
        }
        for (const std::wstring& g : s.generated)
        {
            bool listed = false;
            for (const std::wstring& l : s.resourceLines)
                listed = listed || Lower(l).find(Lower(g)) != std::wstring::npos;
            if (!listed)
                s.problems.push_back(L"EXE\\" + g + L" (made by FLMM) is not in freelancer.ini's [Resources]: the game does not load its texts.");
        }
        for (const std::wstring& l : s.resourceLines)
        {
            std::wstring v = l.substr(l.find(L'=') == std::wstring::npos ? 0 : l.find(L'=') + 1);
            v = v.substr(0, v.find(L';'));
            v.erase(0, v.find_first_not_of(L" \t"));
            v.erase(v.find_last_not_of(L" \t") + 1);
            if (!v.empty() && !IsFile(root + L"\\EXE\\" + v))
                s.problems.push_back(L"freelancer.ini's [Resources] names " + v + L" (added by FLMM), but EXE\\" + v +
                                     L" is missing: its slot stays, its texts are gone.");
        }
    }
    s.any = hasBak || !s.generated.empty() || !s.resourceLines.empty() || s.regThisFolder;
    if (s.any && s.reg.present && s.regThisFolder)
    {
        auto flag = [&](const wchar_t* name, const wchar_t* words) {
            for (const auto& f : s.reg.flags)
                if (Lower(f.first) == Lower(name))
                    s.notes.push_back(std::wstring(L"FLMM's option \"") + words + L"\": " + (f.second ? L"on" : L"off"));
        };
        flag(L"EnableLinking", L"hard links instead of copies");
        flag(L"MakeFilesReadOnly", L"make modified files read-only");
        flag(L"MoveSavedGames", L"move saved games");
        flag(L"EnableModCaching", L"keep the mods' cache");
    }
    return s;
}

std::wstring ModsLine(const State& s)
{
    std::wstring o;
    for (const Mod& m : s.mods)
        if (m.record)
            o += (o.empty() ? L"" : L", ") + (m.title.empty() ? m.name : m.title);
    return o;
}
} // namespace flmm
