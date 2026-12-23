// The font-sourcing service (fontsource.h): the chain, a font file's family names, SHA-256, the pins, the PC's Env and the fetch
// worker.
#include "fontsource.h"

#include "gamefont.h"
#include "log.h"
#include "settings.h"
#include "ui/shared_rows.h"
#include "wholefile.h"
#include "workerguard.h"

#include <type_traits>
#define far // (common.h #undefs it; winhttp.h's FAR is `far`: empty here, as minwindef.h has it, and undefined again after)
#include <winhttp.h> // (the declarations only, for the checks below: nothing of it is called by name, so nothing is imported)
#undef far

#pragma comment(lib, "advapi32.lib") // (RegOpenKeyExW / RegQueryValueExW: the installs' registry entries; core\game\space_universe.cpp links it too)

namespace fontsrc
{
namespace
{
// ---------------------------------------------------------------- the pins
// HD Edition's GitHub repository FLHDE/freelancer-hd-edition, DATA/FONTS at commit c95732e84947311ed130817ff4d5bf4ad7dfcf07 (the last
// commit that changed AGENCYB.TTF / AGENCYR.TTF, 6 Dec 2023, read from the upstream clone research\repos\freelancer-hd-edition; the
// commit is on its main branch). Sizes and SHA-256 read on 4 Dec 2026 from that clone and from the test install's DATA\Fonts: equal
// in both, and equal to the copies HD Edition's installer put into C:\Windows\Fonts on the PC this was written on. Both are Font
// Bureau's "Agency FB" Version 1.00, name id 1 "Agency FB" (bold by its style, not its family name).
// Known, not listed (no reason to fetch them for HUD 2): AGENCYR_CR.ttf ("Agency FB Cyrillic", a recreation with no licence
// found) 72580 bytes caf771afa46c10a1216b711efc3bee4c6306e1200acdc3a51463437481c2b9fc; ARIALUNI.TTF ("Arial Unicode MS")
// 23274572 bytes 58e770f0690df91f847b2eb71b5bea357e3ebea51203682cc19b91d74810480e.
// font.download (https://font.download/font/agency-fb, the maintainer's source 4): no file pinned - its direct file address and
// bytes were not established (nothing was downloaded to hash), so source 4 finds nothing until a pin is added here.
// The house typefaces (all SIL OFL 1.1): none pinned, by decision pending (fontsource.h).
constexpr wchar_t kHdeHost[] = L"raw.githubusercontent.com";
const Pin kPins[] = {
    {L"Agency FB", L"AGENCYR.TTF", HdeGithub, kHdeHost, L"/FLHDE/freelancer-hd-edition/c95732e84947311ed130817ff4d5bf4ad7dfcf07/DATA/FONTS/AGENCYR.TTF",
     57280, "f7e5a0a5bb5cc0822952031bc09ce916485df9b4711e1ad1e0682909373922dd"},
    {L"Agency FB", L"AGENCYB.TTF", HdeGithub, kHdeHost, L"/FLHDE/freelancer-hd-edition/c95732e84947311ed130817ff4d5bf4ad7dfcf07/DATA/FONTS/AGENCYB.TTF",
     59012, "ebfd1f8335a06b66e1fc1f25e63c4d5e0f96d8229b8c5724d56b11240a7c2d55"},
};

// ---------------------------------------------------------------- small helpers
std::wstring Lower(std::wstring s)
{
    for (wchar_t& c : s)
        if (c >= L'A' && c <= L'Z')
            c = static_cast<wchar_t>(c - L'A' + L'a');
    return s;
}

// For the log: ASCII as it is, anything else '?'.
std::string Narrow(const std::wstring& w)
{
    std::string s;
    for (wchar_t c : w)
        s += c > 0 && c < 128 ? static_cast<char>(c) : '?';
    return s;
}

u32 Be16(const std::vector<u8>& b, size_t at) { return static_cast<u32>(b[at] << 8 | b[at + 1]); }
u32 Be32(const std::vector<u8>& b, size_t at) { return Be16(b, at) << 16 | Be16(b, at + 2); }

// The bytes [offset, offset + size) of a file, all of them or false (a short read is a bound that failed).
bool ReadExact(Env& env, const std::wstring& file, uint64_t offset, uint64_t size, std::vector<u8>& out)
{
    if (offset + size > 0xFFFFFFFFull || size > (1u << 24))
        return false;
    return env.Read(file, static_cast<u32>(offset), static_cast<u32>(size), out) && out.size() == size;
}

// ---------------------------------------------------------------- SHA-256 (FIPS 180-4)
constexpr u32 kK[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
    0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
    0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
    0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

u32 Rotr(u32 x, int n) { return (x >> n) | (x << (32 - n)); }

void Block(u32 h[8], const u8* p)
{
    u32 w[64];
    for (int i = 0; i < 16; ++i)
        w[i] = static_cast<u32>(p[4 * i]) << 24 | static_cast<u32>(p[4 * i + 1]) << 16 | static_cast<u32>(p[4 * i + 2]) << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; ++i)
    {
        const u32 s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const u32 s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    u32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 64; ++i)
    {
        const u32 t1 = k + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + kK[i] + w[i];
        const u32 t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        k = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += k;
}

// ---------------------------------------------------------------- the PC's Env
std::wstring RegString(HKEY root, const std::wstring& key, const wchar_t* name, REGSAM view)
{
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, key.c_str(), 0, KEY_READ | view, &h) != ERROR_SUCCESS)
        return L"";
    wchar_t buf[1024];
    DWORD type = 0, size = sizeof(buf);
    std::wstring out;
    if (RegQueryValueExW(h, name, nullptr, &type, reinterpret_cast<BYTE*>(buf), &size) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ))
        out.assign(buf, wcsnlen(buf, size / sizeof(wchar_t)));
    RegCloseKey(h);
    return out;
}

std::vector<std::wstring> RegSubkeys(HKEY root, const std::wstring& key, REGSAM view)
{
    std::vector<std::wstring> out;
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, key.c_str(), 0, KEY_READ | view, &h) != ERROR_SUCCESS)
        return out;
    for (DWORD i = 0; i < 4096; ++i)
    {
        wchar_t name[256];
        DWORD n = 256;
        if (RegEnumKeyExW(h, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
            break;
        out.emplace_back(name, n);
    }
    RegCloseKey(h);
    return out;
}

bool IsDir(const std::wstring& p)
{
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
bool IsFile(const std::wstring& p)
{
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// The sub-folders of `dir` (ending in a backslash), at most `cap`.
std::vector<std::wstring> SubDirs(const std::wstring& dir, size_t cap)
{
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return out;
    do
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L".."))
            out.push_back(dir + fd.cFileName + L"\\");
    while (out.size() < cap && FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}

std::wstring EnvDir(const wchar_t* var)
{
    wchar_t buf[MAX_PATH * 2];
    const DWORD n = GetEnvironmentVariableW(var, buf, MAX_PATH * 2);
    return n && n < MAX_PATH * 2 ? std::wstring(buf, n) + L"\\" : std::wstring();
}

// An install's root from a registry value or a folder: '/' as '\', no trailing backslash, an "\EXE" end taken off.
std::wstring Root(std::wstring p)
{
    for (wchar_t& c : p)
        if (c == L'/')
            c = L'\\';
    while (!p.empty() && (p.back() == L'\\' || p.back() == L' '))
        p.pop_back();
    if (p.size() > 4 && Lower(p.substr(p.size() - 4)) == L"\\exe")
        p.resize(p.size() - 4);
    return p;
}

// Steam's library folders: its own folder and every "path" of steamapps\libraryfolders.vdf (a text file of quoted pairs, its
// backslashes doubled).
std::vector<std::wstring> SteamLibraries()
{
    std::vector<std::wstring> out;
    const std::wstring steam = Root(RegString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", 0));
    if (steam.empty())
        return out;
    out.push_back(steam);
    HANDLE h = CreateFileW((steam + L"\\steamapps\\libraryfolders.vdf").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return out;
    std::string text;
    const DWORD size = GetFileSize(h, nullptr);
    if (size != INVALID_FILE_SIZE && size < (1u << 20))
    {
        text.resize(size);
        DWORD got = 0;
        if (!::ReadFile(h, &text[0], size, &got, nullptr))
            got = 0;
        text.resize(got);
    }
    CloseHandle(h);
    for (size_t at = text.find("\"path\""); at != std::string::npos; at = text.find("\"path\"", at + 6))
    {
        const size_t a = text.find('"', at + 6);
        const size_t b = a == std::string::npos ? a : text.find('"', a + 1);
        if (b == std::string::npos)
            break;
        std::wstring p;
        for (size_t i = a + 1; i < b; ++i)
        {
            if (text[i] == '\\' && i + 1 < b && text[i + 1] == '\\')
                ++i;
            p += static_cast<wchar_t>(static_cast<unsigned char>(text[i])); // (a non-ASCII path is lost: the folder then is not found)
        }
        out.push_back(Root(p));
    }
    return out;
}

struct RealEnv : Env
{
    std::vector<std::wstring> InstallFontDirs(const std::wstring& dataDir) override
    {
        std::vector<std::wstring> out{dataDir + L"FONTS\\"}, roots;
        std::vector<std::wstring> seen{Lower(Root(dataDir.size() > 5 ? dataDir.substr(0, dataDir.size() - 5) : dataDir))}; // (dataDir ends "DATA\")
        // HD Edition's installer entry (its Inno Setup AppId, tools\setup\setup.cpp:42) and the original game's key, as setup's FindGames
        const std::wstring hde = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{F40FDCDA-3A45-4CC3-9FDA-167EE480A1E0}_is1";
        for (REGSAM view : {KEY_WOW64_32KEY, KEY_WOW64_64KEY})
        {
            for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER})
                roots.push_back(RegString(root, hde, L"InstallLocation", view));
            roots.push_back(RegString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Microsoft Games\\Freelancer\\1.0", L"AppPath", view));
        }
        // Steam's libraries (Freelancer has no Steam release: a copy someone placed there counts by its folders alone)
        for (const std::wstring& lib : SteamLibraries())
            for (const std::wstring& d : SubDirs(lib + L"\\steamapps\\common\\", 1024))
                roots.push_back(d);
        // GOG Galaxy's game keys, value "path" (not verified: the PC this was written on has no GOG game)
        for (const std::wstring& id : RegSubkeys(HKEY_LOCAL_MACHINE, L"SOFTWARE\\GOG.com\\Games", KEY_WOW64_32KEY))
            roots.push_back(RegString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\GOG.com\\Games\\" + id, L"path", KEY_WOW64_32KEY));
        for (const std::wstring& raw : roots)
        {
            const std::wstring r = Root(raw);
            if (r.empty())
                continue;
            const std::wstring key = Lower(r);
            bool dup = false;
            for (const std::wstring& s : seen)
                dup = dup || s == key;
            if (dup)
                continue;
            seen.push_back(key);
            if (IsFile(r + L"\\EXE\\Freelancer.exe") && IsDir(r + L"\\DATA\\FONTS"))
                out.push_back(r + L"\\DATA\\FONTS\\");
        }
        return out;
    }

    std::vector<std::wstring> PcFontDirs() override
    {
        std::vector<std::wstring> out;
        const std::wstring local = EnvDir(L"LOCALAPPDATA");
        if (local.empty())
            return out;
        out.push_back(local + L"Microsoft\\Windows\\Fonts\\");
        for (const std::wstring& v : SubDirs(local + L"Microsoft\\FontCache\\", 16))
            for (const std::wstring& fam : SubDirs(v + L"CloudFonts\\", 1024))
                out.push_back(fam);
        return out;
    }

    std::vector<std::wstring> FontFiles(const std::wstring& dir) override
    {
        std::vector<std::wstring> out;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((dir + L"*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            return out;
        do
        {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            const std::wstring name = fd.cFileName;
            const std::wstring ext = name.size() > 4 ? Lower(name.substr(name.size() - 4)) : std::wstring();
            if (ext == L".ttf" || ext == L".otf" || ext == L".ttc")
                out.push_back(dir + name);
        } while (out.size() < 4096 && FindNextFileW(h, &fd));
        FindClose(h);
        return out;
    }

    bool Read(const std::wstring& file, u32 offset, u32 size, std::vector<u8>& out) override
    {
        out.clear();
        HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        LARGE_INTEGER at;
        at.QuadPart = offset;
        bool ok = SetFilePointerEx(h, at, nullptr, FILE_BEGIN) != 0;
        if (ok)
        {
            out.resize(size);
            DWORD got = 0;
            ok = !size || ::ReadFile(h, out.data(), size, &got, nullptr);
            out.resize(ok ? got : 0);
        }
        CloseHandle(h);
        return ok;
    }

    static int CALLBACK OnFamily(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found)
    {
        *reinterpret_cast<bool*>(found) = true;
        return 0;
    }
    bool Visible(const std::wstring& family) override
    {
        if (family.empty() || family.size() >= LF_FACESIZE)
            return false;
        HDC dc = GetDC(nullptr);
        if (!dc)
            return false;
        LOGFONTW lf = {};
        lf.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(lf.lfFaceName, family.c_str());
        bool found = false;
        EnumFontFamiliesExW(dc, &lf, OnFamily, reinterpret_cast<LPARAM>(&found), 0);
        ReleaseDC(nullptr, dc);
        return found;
    }

    bool LoadPrivate(const std::wstring& file) override { return AddFontResourceExW(file.c_str(), FR_PRIVATE, nullptr) > 0; }

    std::wstring StoreDir() override
    {
        const std::string& dll = DllDir();
        if (dll.empty())
            return L"";
        wchar_t w[MAX_PATH * 2];
        const int n = MultiByteToWideChar(CP_ACP, 0, dll.c_str(), -1, w, MAX_PATH * 2);
        return n > 1 ? std::wstring(w) + L"FLvibed\\fonts\\" : std::wstring();
    }

    bool StartFetch(const Pin& pin, const std::wstring& dest) override;
};

// ---------------------------------------------------------------- the fetch worker
// WinHTTP, loaded by full path from the system folder when a fetch starts (no import: FLvibed.dll loads as before with the setting
// off). The few declarations it needs, from winhttp.h (Windows SDK 10.0).
typedef void* Hinet;
typedef Hinet(WINAPI* HttpOpenFn)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef BOOL(WINAPI* HttpSetTimeoutsFn)(Hinet, int, int, int, int);
typedef BOOL(WINAPI* HttpSetOptionFn)(Hinet, DWORD, LPVOID, DWORD);
typedef Hinet(WINAPI* HttpConnectFn)(Hinet, LPCWSTR, WORD, DWORD);
typedef Hinet(WINAPI* HttpOpenRequestFn)(Hinet, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR*, DWORD);
typedef BOOL(WINAPI* HttpSendRequestFn)(Hinet, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL(WINAPI* HttpReceiveResponseFn)(Hinet, LPVOID);
typedef BOOL(WINAPI* HttpQueryHeadersFn)(Hinet, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
typedef BOOL(WINAPI* HttpReadDataFn)(Hinet, LPVOID, DWORD, LPDWORD);
typedef BOOL(WINAPI* HttpCloseHandleFn)(Hinet);
constexpr DWORD kAccessDefaultProxy = 0;           // WINHTTP_ACCESS_TYPE_DEFAULT_PROXY
constexpr DWORD kFlagSecure = 0x00800000;          // WINHTTP_FLAG_SECURE
constexpr DWORD kQueryStatusCode = 19;             // WINHTTP_QUERY_STATUS_CODE
constexpr DWORD kQueryFlagNumber = 0x20000000;     // WINHTTP_QUERY_FLAG_NUMBER
constexpr DWORD kOptionSecureProtocols = 84;       // WINHTTP_OPTION_SECURE_PROTOCOLS
constexpr DWORD kTls12 = 0x00000800, kTls13 = 0x00002000; // WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 / _TLS1_3
constexpr WORD kHttpsPort = 443;                   // INTERNET_DEFAULT_HTTPS_PORT
// Checked against the SDK's own winhttp.h at every build (4 Dec 2026, SDK 10.0.26100.0: all equal), so a copy that drifts fails here.
static_assert(kAccessDefaultProxy == WINHTTP_ACCESS_TYPE_DEFAULT_PROXY && kFlagSecure == WINHTTP_FLAG_SECURE &&
                  kQueryStatusCode == WINHTTP_QUERY_STATUS_CODE && kQueryFlagNumber == WINHTTP_QUERY_FLAG_NUMBER &&
                  kOptionSecureProtocols == WINHTTP_OPTION_SECURE_PROTOCOLS && kTls12 == WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 &&
                  kTls13 == WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 && kHttpsPort == INTERNET_DEFAULT_HTTPS_PORT,
              "a WinHTTP constant differs from winhttp.h");
static_assert(std::is_same_v<HttpOpenFn, decltype(&::WinHttpOpen)> && std::is_same_v<HttpSetTimeoutsFn, decltype(&::WinHttpSetTimeouts)> &&
                  std::is_same_v<HttpSetOptionFn, decltype(&::WinHttpSetOption)> && std::is_same_v<HttpConnectFn, decltype(&::WinHttpConnect)> &&
                  std::is_same_v<HttpOpenRequestFn, decltype(&::WinHttpOpenRequest)> &&
                  std::is_same_v<HttpSendRequestFn, decltype(&::WinHttpSendRequest)> &&
                  std::is_same_v<HttpReceiveResponseFn, decltype(&::WinHttpReceiveResponse)> &&
                  std::is_same_v<HttpQueryHeadersFn, decltype(&::WinHttpQueryHeaders)> &&
                  std::is_same_v<HttpReadDataFn, decltype(&::WinHttpReadData)> && std::is_same_v<HttpCloseHandleFn, decltype(&::WinHttpCloseHandle)>,
              "a WinHTTP function's type differs from winhttp.h");

struct Job
{
    Pin pin;
    std::wstring dest;
};
SRWLOCK g_lock = SRWLOCK_INIT;
std::vector<Job> g_jobs;           // waiting for the worker
std::vector<std::wstring> g_asked; // every store path queued this session (each fetched once)
HANDLE g_thread = nullptr;
bool g_running = false;            // the worker takes jobs (under g_lock)
volatile LONG g_stop = 0;

// One file: fetched whole into memory (at most its pinned size + 1), checked, written beside its place and moved in. Every outcome
// is one log line.
void Fetch(const Job& j)
{
    const std::string url = "https://" + Narrow(j.pin.host) + Narrow(j.pin.path);
    wchar_t sys[MAX_PATH];
    const UINT n = GetSystemDirectoryW(sys, MAX_PATH);
    HMODULE http = n && n < MAX_PATH ? LoadLibraryW((std::wstring(sys, n) + L"\\winhttp.dll").c_str()) : nullptr;
    if (!http)
    {
        Log("fontsrc: fetch %s not made: winhttp.dll did not load", url.c_str());
        return;
    }
    auto get = [&](const char* name) { return reinterpret_cast<void*>(GetProcAddress(http, name)); };
    const auto open = reinterpret_cast<HttpOpenFn>(get("WinHttpOpen"));
    const auto timeouts = reinterpret_cast<HttpSetTimeoutsFn>(get("WinHttpSetTimeouts"));
    const auto option = reinterpret_cast<HttpSetOptionFn>(get("WinHttpSetOption"));
    const auto connect = reinterpret_cast<HttpConnectFn>(get("WinHttpConnect"));
    const auto request = reinterpret_cast<HttpOpenRequestFn>(get("WinHttpOpenRequest"));
    const auto send = reinterpret_cast<HttpSendRequestFn>(get("WinHttpSendRequest"));
    const auto receive = reinterpret_cast<HttpReceiveResponseFn>(get("WinHttpReceiveResponse"));
    const auto query = reinterpret_cast<HttpQueryHeadersFn>(get("WinHttpQueryHeaders"));
    const auto read = reinterpret_cast<HttpReadDataFn>(get("WinHttpReadData"));
    const auto close = reinterpret_cast<HttpCloseHandleFn>(get("WinHttpCloseHandle"));
    std::string why;
    std::vector<u8> bytes;
    if (!open || !timeouts || !option || !connect || !request || !send || !receive || !query || !read || !close)
        why = "winhttp.dll lacks a function";
    else
    {
        Hinet s = open(L"FLvibed", kAccessDefaultProxy, nullptr, nullptr, 0), c = nullptr, r = nullptr;
        if (s)
        {
            timeouts(s, 10000, 10000, 15000, 15000);
            DWORD tls = kTls12 | kTls13;
            if (!option(s, kOptionSecureProtocols, &tls, sizeof(tls))) // (TLS 1.3 unknown before Windows 11: 1.2 alone)
                tls = kTls12, option(s, kOptionSecureProtocols, &tls, sizeof(tls));
            c = connect(s, j.pin.host, kHttpsPort, 0);
        }
        if (c)
            r = request(c, L"GET", j.pin.path, nullptr, nullptr, nullptr, kFlagSecure);
        DWORD status = 0, len = sizeof(status);
        if (!r || !send(r, nullptr, 0, nullptr, 0, 0, 0) || !receive(r, nullptr))
            why = "no answer (error " + std::to_string(GetLastError()) + ")";
        else if (!query(r, kQueryStatusCode | kQueryFlagNumber, nullptr, &status, &len, nullptr) || status != 200)
            why = "HTTP status " + std::to_string(status);
        else
        {
            u8 buf[16384];
            DWORD got = 0;
            while (!g_stop && bytes.size() <= j.pin.size && read(r, buf, sizeof(buf), &got) && got)
                bytes.insert(bytes.end(), buf, buf + got);
            if (g_stop)
                why = "stopped";
        }
        for (Hinet h : {r, c, s})
            if (h)
                close(h);
    }
    FreeLibrary(http);
    if (why.empty() && !Matches(j.pin, bytes, why))
        why = "refused: " + why;
    if (why.empty())
        wholefile::Write(j.dest, std::string(bytes.begin(), bytes.end()), why); // (a worker: it may wait for the disk)
    if (why.empty())
        Log("fontsrc: fetched %s (%u bytes, SHA-256 as pinned) into %s: used from the next start", url.c_str(), j.pin.size, Narrow(j.dest).c_str());
    else
        Log("fontsrc: fetch %s: %s; not used", url.c_str(), why.c_str());
}

workerguard::Fault g_fault;
DWORD WINAPI Worker(LPVOID self)
{
    for (;;)
    {
        Job j{};
        AcquireSRWLockExclusive(&g_lock);
        if (g_jobs.empty() || g_stop)
        {
            g_jobs.clear();
            g_running = false;
            ReleaseSRWLockExclusive(&g_lock);
            break;
        }
        j = g_jobs.front();
        g_jobs.erase(g_jobs.begin());
        ReleaseSRWLockExclusive(&g_lock);
        if (!workerguard::Call("fontsrc", [&] { Fetch(j); }, g_fault))
            Log("fontsrc: the fetch worker faulted (%s): %s not fetched", workerguard::Text(g_fault).c_str(), Narrow(j.pin.file).c_str());
    }
    // the worker held its own module (Start): a logic unloaded meanwhile is freed only now, after its last instruction ran
    FreeLibraryAndExitThread(static_cast<HMODULE>(self), 0);
}

bool RealEnv::StartFetch(const Pin& pin, const std::wstring& dest)
{
    AcquireSRWLockExclusive(&g_lock);
    const std::wstring key = Lower(dest);
    bool asked = false;
    for (const std::wstring& a : g_asked)
        asked = asked || a == key;
    bool ok = asked;
    if (!asked && !g_stop)
    {
        g_asked.push_back(key);
        g_jobs.push_back({pin, dest});
        ok = true;
        if (!g_running)
        {
            HMODULE self = nullptr;
            if (g_thread)
                CloseHandle(g_thread), g_thread = nullptr; // (the last worker has ended: g_running false)
            if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&Worker), &self))
                g_thread = CreateThread(nullptr, 0, Worker, self, 0, nullptr);
            if (g_thread)
                g_running = true;
            else
            {
                if (self)
                    FreeLibrary(self);
                g_jobs.clear();
                ok = false;
            }
        }
    }
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}

// The game's hook into gamefont: asked for a face the game's files and Windows did not give (gamefont.h SetSourcer).
const bool g_hooked = (gamefont::SetSourcer(&SourceFace), true);
} // namespace

const char* SourceName(int s)
{
    switch (s)
    {
    case GameFiles: return "the game's DATA\\FONTS files";
    case Windows: return "Windows' installed fonts";
    case OtherInstall: return "another Freelancer install's DATA\\FONTS";
    case PcFile: return "a font file on the PC (per-user or Office's cloud fonts)";
    case HdeGithub: return "HD Edition's GitHub copy (pinned SHA-256)";
    case FontDownload: return "font.download's copy (pinned SHA-256)";
    default: return "not found: the fallback";
    }
}

const Pin* Pins(size_t& count)
{
    count = sizeof(kPins) / sizeof(kPins[0]);
    return kPins;
}

std::string Sha256Hex(const void* data, size_t size)
{
    u32 h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const u8* p = static_cast<const u8*>(data);
    size_t i = 0;
    for (; i + 64 <= size; i += 64)
        Block(h, p + i);
    u8 tail[128] = {};
    const size_t rest = size - i;
    if (rest)
        memcpy(tail, p + i, rest);
    tail[rest] = 0x80;
    const size_t blocks = rest + 9 <= 64 ? 1 : 2;
    const uint64_t bits = static_cast<uint64_t>(size) * 8;
    for (int b = 0; b < 8; ++b)
        tail[blocks * 64 - 1 - b] = static_cast<u8>(bits >> (8 * b));
    for (size_t b = 0; b < blocks; ++b)
        Block(h, tail + 64 * b);
    static const char hex[] = "0123456789abcdef";
    std::string out;
    for (u32 v : h)
        for (int s = 28; s >= 0; s -= 4)
            out += hex[(v >> s) & 15];
    return out;
}

bool Matches(const Pin& pin, const std::vector<u8>& bytes, std::string& why)
{
    if (bytes.size() != pin.size)
        return why = std::to_string(bytes.size()) + " bytes, pinned " + std::to_string(pin.size), false;
    const std::string sha = Sha256Hex(bytes.data(), bytes.size());
    if (sha != pin.sha256)
        return why = "SHA-256 " + sha + ", pinned " + pin.sha256, false;
    return true;
}

std::vector<std::wstring> FamilyNames(Env& env, const std::wstring& file)
{
    std::vector<std::wstring> names;
    std::vector<u8> b;
    if (!ReadExact(env, file, 0, 12, b))
        return names;
    std::vector<u32> fonts{0};
    if (Be32(b, 0) == 0x74746366u) // 'ttcf': a collection, its fonts' offsets after the header
    {
        const u32 n = Be32(b, 8);
        if (!n || n > 64 || !ReadExact(env, file, 12, 4ull * n, b))
            return names;
        fonts.clear();
        for (u32 i = 0; i < n; ++i)
            fonts.push_back(Be32(b, 4 * i));
    }
    for (u32 at : fonts)
    {
        if (!ReadExact(env, file, at, 12, b))
            continue;
        const u32 version = Be32(b, 0), tables = Be16(b, 4);
        if ((version != 0x00010000u && version != 0x4F54544Fu && version != 0x74727565u) || !tables || tables > 256) // 1.0, 'OTTO', 'true'
            continue;
        if (!ReadExact(env, file, static_cast<uint64_t>(at) + 12, 16ull * tables, b))
            continue;
        u32 nameAt = 0, nameLen = 0;
        for (u32 t = 0; t < tables; ++t)
            if (Be32(b, 16 * t) == 0x6E616D65u) // 'name'
                nameAt = Be32(b, 16 * t + 8), nameLen = Be32(b, 16 * t + 12);
        if (nameLen < 6 || nameLen > (1u << 20) || !ReadExact(env, file, nameAt, nameLen, b))
            continue;
        const u32 count = Be16(b, 2), strings = Be16(b, 4);
        if (6ull + 12ull * count > b.size())
            continue;
        for (u32 r = 0; r < count; ++r)
        {
            const size_t rec = 6 + 12 * static_cast<size_t>(r);
            const u32 platform = Be16(b, rec), encoding = Be16(b, rec + 2), id = Be16(b, rec + 6), len = Be16(b, rec + 8), off = Be16(b, rec + 10);
            if ((id != 1 && id != 16) || static_cast<uint64_t>(strings) + off + len > b.size())
                continue;
            const size_t s = static_cast<size_t>(strings) + off;
            std::wstring name;
            if (platform == 0 || platform == 3) // UTF-16BE
                for (size_t k = 0; k + 1 < len; k += 2)
                    name += static_cast<wchar_t>(Be16(b, s + k));
            else if (platform == 1 && encoding == 0) // Mac Roman: its ASCII half as it is
                for (size_t k = 0; k < len; ++k)
                    name += static_cast<wchar_t>(b[s + k] < 128 ? b[s + k] : '?');
            if (name.empty())
                continue;
            bool have = false;
            for (const std::wstring& n : names)
                have = have || n == name;
            if (!have)
                names.push_back(name);
        }
    }
    return names;
}

Result Find(const std::wstring& family, const std::wstring& dataDir, int level, Env& env)
{
    Result r;
    if (level <= 0)
        return r.why = "sourcing off (hud_font_source 0)", r;
    const std::wstring want = Lower(family);
    // every file of `dir` that has the family, loaded; true when it then is visible
    auto loadDir = [&](const std::wstring& dir) -> bool
    {
        for (const std::wstring& f : env.FontFiles(dir))
        {
            bool has = false;
            for (const std::wstring& n : FamilyNames(env, f))
                has = has || Lower(n) == want;
            if (!has)
                continue;
            if (env.LoadPrivate(f))
                r.files.push_back(f);
            else
                r.why += "Windows refused " + Narrow(f) + "; ";
        }
        if (!r.files.empty() && env.Visible(family))
            return true;
        r.files.clear();
        return false;
    };
    // 1. the Freelancer installs: the running one, then the others
    const std::vector<std::wstring> dirs = env.InstallFontDirs(dataDir);
    for (size_t i = 0; i < dirs.size(); ++i)
        if (loadDir(dirs[i]))
            return r.source = i == 0 ? GameFiles : OtherInstall, r.why += "from " + Narrow(dirs[i]), r;
    r.why += "in no Freelancer install (" + std::to_string(dirs.size()) + " looked at); ";
    // 2. the PC: installed in Windows, then the files Windows has not registered
    if (env.Visible(family))
        return r.source = Windows, r.why += "installed in Windows", r;
    for (const std::wstring& d : env.PcFontDirs())
        if (loadDir(d))
            return r.source = PcFile, r.why += "from " + Narrow(d), r;
    r.why += "not on the PC; ";
    // 3. and 4. the pinned files, each source as the level allows it
    if (level < 2)
        return r.why += "downloads off (hud_font_source 1)", r;
    size_t pinCount = 0;
    const Pin* pins = Pins(pinCount);
    for (int src : {static_cast<int>(HdeGithub), static_cast<int>(FontDownload)})
    {
        if ((src == HdeGithub && level < 2) || (src == FontDownload && level < 3))
            continue;
        const std::wstring store = env.StoreDir();
        int listed = 0, fetching = 0;
        for (size_t i = 0; i < pinCount; ++i)
        {
            const Pin& p = pins[i];
            if (p.source != src || Lower(p.family) != want)
                continue;
            ++listed;
            if (store.empty())
                continue;
            const std::wstring dest = store + p.file;
            std::vector<u8> bytes;
            std::string bad;
            const bool stored = env.Read(dest, 0, p.size + 1, bytes) && !bytes.empty();
            if (stored && Matches(p, bytes, bad))
            {
                if (env.LoadPrivate(dest))
                    r.files.push_back(dest);
                else
                    r.why += "Windows refused " + Narrow(dest) + "; ";
                continue;
            }
            if (stored)
                r.why += "refused " + Narrow(dest) + " (" + bad + "): not used; ";
            if (env.StartFetch(p, dest))
                ++fetching;
        }
        if (!r.files.empty() && env.Visible(family))
            return r.source = src, r.why += "from " + Narrow(store), r;
        r.files.clear();
        if (!listed)
            r.why += std::string(SourceName(src)) + ": no file pinned for this family; ";
        else if (store.empty())
            r.why += "no store folder for fetched files; ";
        else if (fetching)
            r.why += std::string(SourceName(src)) + ": fetching " + std::to_string(fetching) + " file(s), used from the next start; ";
        else
            r.why += std::string(SourceName(src)) + ": not fetched (the worker is stopped or did not start); ";
        if (src == HdeGithub && level < 3)
            r.why += "font.download off (hud_font_source 2)";
    }
    return r;
}

int ReadLevel(const std::string& ini)
{
    int level = g_hudFontSource;
    if (ini.empty())
        return level;
    settings::Def row[] = {FLV_ROW_HUD_FONT_SOURCE}; // (the setting's own row: its name, parse and clamp; read into `level`, not the setting)
    row[0].ptr = &level;
    settings::Load("Controller", ini, row, 1, sharedrows::kCarry, sharedrows::kCarryCount); // (a 0 saved under the old default: 3)
    return level;
}

namespace
{
int g_level = -1; // the level held for this logic's life (-1: not read yet)
}

int Level()
{
    if (g_level < 0)
        g_level = ReadLevel(DllDir().empty() ? std::string() : DllDir() + "FLController.ini"); // (DllDir: set by every module's logic at its start)
    return g_level;
}

void LatchLevel(int level) { g_level = level < 0 ? -1 : level; }

std::unique_ptr<Env> PcEnv() { return std::make_unique<RealEnv>(); }

int SourceFace(const std::wstring& dataDir, const std::wstring& family)
{
    const int level = Level();
    if (level <= 0) // off: nothing runs, gamefont keeps its own answer
        return gamefont::kSourcerOff;
    RealEnv env;
    const Result r = Find(family, dataDir, level, env);
    Log("fontsrc: \"%ls\" from %s (hud_font_source %d: %s)", family.c_str(), SourceName(r.source), level, r.why.c_str());
    return r.source;
}

// Stopped stays stopped for this logic's life (the faces resolve once a session: a fetch asked after a stop waits for the next
// start, as every fetched file does).
void Stop()
{
    AcquireSRWLockExclusive(&g_lock);
    InterlockedExchange(&g_stop, 1);
    g_jobs.clear();
    HANDLE t = g_thread;
    g_thread = nullptr;
    ReleaseSRWLockExclusive(&g_lock);
    if (t)
    {
        WaitForSingleObject(t, 3000); // (a fetch longer than that ends by its own timeouts; the worker holds its module till then)
        CloseHandle(t);
    }
}
} // namespace fontsrc
