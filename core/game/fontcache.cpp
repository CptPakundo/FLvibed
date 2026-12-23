// A face's raster built once and kept (fontcache.h says what and why).
#include "fontcache.h"
#include "clock.h"
#include "log.h"
#include "str.h"
#include "wholefile.h"

#include <windows.h>

#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

namespace fontcache
{
namespace
{
// a field added to render::Raster or its glyph must be written below too (the file holds every field)
struct GlyphShape
{
    float u0, v0, u1, v1;
    int w, h, ox, oy, advance;
};
struct RasterGlyphShape
{
    wchar_t c;
    render::Glyph g;
    int x, y;
};
struct RasterShape
{
    bool metrics;
    int ascent, lineHeight, underPos, underSize, texW, texH;
    std::vector<render::RasterGlyph> glyphs;
    std::vector<u8> coverage;
};
static_assert(sizeof(GlyphShape) == sizeof(render::Glyph) && sizeof(RasterGlyphShape) == sizeof(render::RasterGlyph) &&
                  sizeof(RasterShape) == sizeof(render::Raster),
              "render::Raster changed: fontcache's file must carry the new field");

constexpr char kMagic[8] = {'F', 'L', 'V', 'F', 'O', 'N', 'T', 'C'};
constexpr uint32_t kFormat = 4; // (2: the check by words, Check; 3: small letters smoothed; 4: their room after the ink; an older file is refused: built again, written anew)
constexpr size_t kMemoryMost = 64;          // rasters kept in memory (then all forgotten: a new screen asks again)
constexpr size_t kFileMost = 64u << 20;     // a file read at most
constexpr int kTexMost = 4096;              // RasterizeFont's atlas at most

std::mutex g_lock;
Counts g_counts;
std::map<std::string, render::Raster> g_memory;
std::map<std::string, std::string> g_ident; // a face's identity (its font and the system), by face / weight / slant
std::map<std::string, int> g_probe;         // a face's files checked against GDI this process: 1 equal, -1 not
bool g_saidWrite = false;

void Put32(std::string& s, uint32_t v) { s.append(reinterpret_cast<const char*>(&v), 4); }
void PutF(std::string& s, float f)
{
    uint32_t v;
    memcpy(&v, &f, 4);
    Put32(s, v);
}
void PutW(std::string& s, const std::wstring& w)
{
    Put32(s, static_cast<uint32_t>(w.size()));
    s.append(reinterpret_cast<const char*>(w.data()), w.size() * sizeof(wchar_t));
}
unsigned long long Fnv(const char* p, size_t n)
{
    unsigned long long h = 14695981039346656037ull;
    for (size_t i = 0; i < n; ++i)
        h = (h ^ static_cast<unsigned char>(p[i])) * 1099511628211ull;
    return h;
}
// the file's check: FNV-1a over 8-byte words, then the last bytes one by one. Any changed word changes it (each step is a
// bijection of the running value); a byte at a time took about 4 ms of a cold 3840 x 2160 frame's 11 faces (format 2)
unsigned long long Check(const char* p, size_t n)
{
    unsigned long long h = 14695981039346656037ull;
    size_t i = 0;
    for (; i + 8 <= n; i += 8)
    {
        unsigned long long w;
        memcpy(&w, p + i, 8);
        h = (h ^ w) * 1099511628211ull;
    }
    for (; i < n; ++i)
        h = (h ^ static_cast<unsigned char>(p[i])) * 1099511628211ull;
    return h;
}
std::string Ask(const wchar_t* face, int px, int weight, const std::wstring& chars, bool italic)
{
    std::string k;
    PutW(k, face), Put32(k, static_cast<uint32_t>(px)), Put32(k, static_cast<uint32_t>(weight)), Put32(k, italic ? 1u : 0u), PutW(k, chars);
    return k;
}

// The face's identity as GDI holds it now ('head' table, data size) and the system's (Windows' build, font smoothing);
// empty: GDI gives another face for the name (RasterizeFont refuses it too) or no table
std::string Identity(const wchar_t* face, int weight, bool italic)
{
    std::string id;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
        return id;
    HFONT hf = CreateFontW(-32, 0, 0, 0, weight, italic ? TRUE : 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                           DEFAULT_PITCH | FF_SWISS, face);
    if (hf)
    {
        const HGDIOBJ old = SelectObject(dc, hf);
        wchar_t got[LF_FACESIZE] = {};
        GetTextFaceW(dc, LF_FACESIZE, got);
        if (!_wcsicmp(got, face))
        {
            unsigned char head[64] = {};
            const DWORD n = GetFontData(dc, 0x64616568 /* 'head' */, 0, head, sizeof head);
            const DWORD all = GetFontData(dc, 0, 0, nullptr, 0);
            if (n != GDI_ERROR && n > 0)
                id.assign(reinterpret_cast<const char*>(head), n), Put32(id, all);
        }
        SelectObject(dc, old);
        DeleteObject(hf);
    }
    DeleteDC(dc);
    if (id.empty())
        return id;
    RTL_OSVERSIONINFOW v = {};
    v.dwOSVersionInfoSize = sizeof v;
    using Fn = LONG(WINAPI*)(RTL_OSVERSIONINFOW*); // (GetVersionEx answers the manifest's version)
    if (const HMODULE nt = GetModuleHandleW(L"ntdll.dll"))
        if (const Fn f = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(nt, "RtlGetVersion"))))
            f(&v);
    Put32(id, v.dwMajorVersion), Put32(id, v.dwMinorVersion), Put32(id, v.dwBuildNumber);
    BOOL on = FALSE;
    UINT type = 0, contrast = 0, orient = 0;
    SystemParametersInfoW(SPI_GETFONTSMOOTHING, 0, &on, 0);
    SystemParametersInfoW(SPI_GETFONTSMOOTHINGTYPE, 0, &type, 0);
    SystemParametersInfoW(SPI_GETFONTSMOOTHINGCONTRAST, 0, &contrast, 0);
    SystemParametersInfoW(SPI_GETFONTSMOOTHINGORIENTATION, 0, &orient, 0);
    Put32(id, on ? 1u : 0u), Put32(id, type), Put32(id, contrast), Put32(id, orient);
    return id;
}

std::string Encode(const std::string& ask, const std::string& id, const render::Raster& r)
{
    std::string s(kMagic, sizeof kMagic);
    Put32(s, kFormat);
    Put32(s, static_cast<uint32_t>(ask.size())), s += ask;
    Put32(s, static_cast<uint32_t>(id.size())), s += id;
    Put32(s, r.metrics ? 1u : 0u);
    for (int v : {r.ascent, r.lineHeight, r.underPos, r.underSize, r.texW, r.texH})
        Put32(s, static_cast<uint32_t>(v));
    Put32(s, static_cast<uint32_t>(r.glyphs.size()));
    for (const render::RasterGlyph& g : r.glyphs)
    {
        Put32(s, static_cast<uint32_t>(g.c));
        PutF(s, g.g.u0), PutF(s, g.g.v0), PutF(s, g.g.u1), PutF(s, g.g.v1);
        for (int v : {g.g.w, g.g.h, g.g.ox, g.g.oy, g.g.advance, g.x, g.y})
            Put32(s, static_cast<uint32_t>(v));
    }
    for (const render::RasterGlyph& g : r.glyphs) // each glyph's box of coverage (the rest is 0)
        for (int y = 0; y < g.g.h; ++y)
            s.append(reinterpret_cast<const char*>(r.coverage.data()) + static_cast<size_t>(g.y + y) * r.texW + g.x, static_cast<size_t>(g.g.w));
    const unsigned long long h = Check(s.data(), s.size());
    s.append(reinterpret_cast<const char*>(&h), 8);
    return s;
}

struct Reader
{
    const std::string& s;
    size_t at = 0;
    bool ok = true;
    uint32_t U()
    {
        uint32_t v = 0;
        if (at + 4 > s.size())
            return ok = false, 0;
        memcpy(&v, s.data() + at, 4), at += 4;
        return v;
    }
    int I() { return static_cast<int>(U()); }
    float F()
    {
        const uint32_t v = U();
        float f;
        memcpy(&f, &v, 4);
        return f;
    }
    bool Same(const std::string& want) // a length, then exactly these bytes
    {
        const uint32_t n = U();
        if (!ok || n != want.size() || at + n > s.size() || memcmp(s.data() + at, want.data(), n))
            return ok = false;
        at += n;
        return true;
    }
};
// the file into `r` when it is whole, asks the same and was written for this identity; false otherwise (r untouched)
bool Decode(const std::string& s, const std::string& ask, const std::string& id, render::Raster& out)
{
    if (s.size() < sizeof kMagic + 12 || memcmp(s.data(), kMagic, sizeof kMagic))
        return false;
    unsigned long long h = 0;
    memcpy(&h, s.data() + s.size() - 8, 8);
    if (h != Check(s.data(), s.size() - 8))
        return false;
    const std::string body = s.substr(0, s.size() - 8);
    Reader rd{body, sizeof kMagic};
    if (rd.U() != kFormat || !rd.Same(ask) || !rd.Same(id))
        return false;
    render::Raster r;
    r.metrics = rd.U() != 0;
    r.ascent = rd.I(), r.lineHeight = rd.I(), r.underPos = rd.I(), r.underSize = rd.I(), r.texW = rd.I(), r.texH = rd.I();
    const uint32_t n = rd.U();
    if (!rd.ok || r.texW <= 0 || r.texH <= 0 || r.texW > kTexMost || r.texH > kTexMost || n > 0x10000)
        return false;
    r.glyphs.resize(n);
    for (render::RasterGlyph& g : r.glyphs)
    {
        g.c = static_cast<wchar_t>(rd.U());
        g.g.u0 = rd.F(), g.g.v0 = rd.F(), g.g.u1 = rd.F(), g.g.v1 = rd.F();
        g.g.w = rd.I(), g.g.h = rd.I(), g.g.ox = rd.I(), g.g.oy = rd.I(), g.g.advance = rd.I(), g.x = rd.I(), g.y = rd.I();
        if (!rd.ok || g.g.w < 0 || g.g.h < 0 || g.x < 0 || g.y < 0 || g.x + g.g.w > r.texW || g.y + g.g.h > r.texH)
            return false;
    }
    r.coverage.assign(static_cast<size_t>(r.texW) * r.texH, 0);
    for (const render::RasterGlyph& g : r.glyphs)
    {
        const size_t row = static_cast<size_t>(g.g.w);
        if (rd.at + row * g.g.h > body.size())
            return false;
        for (int y = 0; y < g.g.h; ++y, rd.at += row)
            memcpy(r.coverage.data() + static_cast<size_t>(g.y + y) * r.texW + g.x, body.data() + rd.at, row);
    }
    if (rd.at != body.size())
        return false;
    out = std::move(r);
    return true;
}

// the probe: '8' and '?' rasterised by GDI now, equal to the file's (metrics, boxes, advances, coverage)
bool Probe(const wchar_t* face, int px, int weight, bool italic, const render::Raster& file)
{
    render::Raster p;
    if (!render::RasterizeFont(p, face, px, weight, L"8", italic, true))
        return false;
    if (p.metrics != file.metrics || p.ascent != file.ascent || p.lineHeight != file.lineHeight || p.underPos != file.underPos ||
        p.underSize != file.underSize || p.glyphs.empty())
        return false;
    bool compared = false;
    for (const render::RasterGlyph& g : p.glyphs)
    {
        const render::RasterGlyph* f = nullptr;
        for (const render::RasterGlyph& x : file.glyphs)
            if (x.c == g.c)
                f = &x;
        if (!f)
        {
            if (g.c == L'?')
                return false; // (every raster holds '?')
            continue;
        }
        if (f->g.w != g.g.w || f->g.h != g.g.h || f->g.ox != g.g.ox || f->g.oy != g.g.oy || f->g.advance != g.g.advance)
            return false;
        for (int y = 0; y < g.g.h; ++y)
            if (memcmp(p.coverage.data() + static_cast<size_t>(g.y + y) * p.texW + g.x, file.coverage.data() + static_cast<size_t>(f->y + y) * file.texW + f->x,
                       static_cast<size_t>(g.g.w)))
                return false;
        compared = true;
    }
    return compared;
}

bool ReadAll(const std::wstring& path, std::string& out)
{
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER n = {};
    bool ok = GetFileSizeEx(f, &n) && n.QuadPart > 0 && static_cast<unsigned long long>(n.QuadPart) <= kFileMost;
    if (ok)
    {
        out.resize(static_cast<size_t>(n.QuadPart));
        DWORD got = 0;
        ok = ReadFile(f, &out[0], static_cast<DWORD>(out.size()), &got, nullptr) && got == out.size();
    }
    CloseHandle(f);
    return ok;
}

// ---- the letters made by use (Letters): one file a face, size, weight and slant
constexpr char kLetterMagic[8] = {'F', 'L', 'V', 'L', 'E', 'T', 'T', 'R'};
constexpr uint32_t kLetterFormat = 1; // (another drawing of a letter: one more; an older file is refused and made again)
struct KeptLetters
{
    letters::Set set;
    bool read = false; // (its file asked)
    size_t fresh = 0;  // the letters made since its file was written
};
std::map<std::string, KeptLetters> g_letters; // by Ask, no characters in it
std::map<std::wstring, std::set<std::wstring>> g_letterFiles; // a folder's letter files, listed once: a folder with none costs no look at a file
bool g_saidMost = false;

std::string EncodeLetters(const std::string& ask, const std::string& id, const letters::Set& l)
{
    std::string s(kLetterMagic, sizeof kLetterMagic);
    Put32(s, kLetterFormat);
    Put32(s, static_cast<uint32_t>(ask.size())), s += ask;
    Put32(s, static_cast<uint32_t>(id.size())), s += id;
    Put32(s, static_cast<uint32_t>(l.holds.size()));
    for (const letters::Holds& h : l.holds)
        Put32(s, h.c), Put32(s, h.asked), Put32(s, h.faces);
    Put32(s, static_cast<uint32_t>(l.glyphs.size()));
    for (const letters::Glyph& g : l.glyphs)
    {
        Put32(s, g.c), Put32(s, g.face);
        for (int v : {g.g.w, g.g.h, g.g.ox, g.g.oy, g.g.advance})
            Put32(s, static_cast<uint32_t>(v));
        s.append(reinterpret_cast<const char*>(g.a.data()), g.a.size());
    }
    const unsigned long long h = Check(s.data(), s.size());
    s.append(reinterpret_cast<const char*>(&h), 8);
    return s;
}
bool DecodeLetters(const std::string& s, const std::string& ask, const std::string& id, letters::Set& out)
{
    if (s.size() < sizeof kLetterMagic + 12 || memcmp(s.data(), kLetterMagic, sizeof kLetterMagic))
        return false;
    unsigned long long h = 0;
    memcpy(&h, s.data() + s.size() - 8, 8);
    if (h != Check(s.data(), s.size() - 8))
        return false;
    const std::string body = s.substr(0, s.size() - 8);
    Reader rd{body, sizeof kLetterMagic};
    if (rd.U() != kLetterFormat || !rd.Same(ask) || !rd.Same(id))
        return false;
    letters::Set l;
    const uint32_t n = rd.U();
    if (!rd.ok || n > 0x10000)
        return false;
    for (uint32_t i = 0; i < n && rd.ok; ++i)
    {
        letters::Holds k;
        k.c = static_cast<wchar_t>(rd.U()), k.asked = static_cast<u8>(rd.U()), k.faces = rd.U();
        l.holds.push_back(k);
    }
    const uint32_t m = rd.U();
    if (!rd.ok || m > kLettersMost)
        return false;
    for (uint32_t i = 0; i < m; ++i)
    {
        letters::Glyph g;
        g.c = static_cast<wchar_t>(rd.U()), g.face = static_cast<u8>(rd.U());
        g.g.w = rd.I(), g.g.h = rd.I(), g.g.ox = rd.I(), g.g.oy = rd.I(), g.g.advance = rd.I();
        if (!rd.ok || g.g.w < 0 || g.g.h < 0 || g.g.w > kTexMost || g.g.h > kTexMost || rd.at + static_cast<size_t>(g.g.w) * g.g.h > body.size())
            return false;
        const size_t size = static_cast<size_t>(g.g.w) * g.g.h;
        g.a.assign(body.begin() + static_cast<std::ptrdiff_t>(rd.at), body.begin() + static_cast<std::ptrdiff_t>(rd.at + size));
        rd.at += size;
        l.glyphs.push_back(std::move(g));
    }
    if (rd.at != body.size())
        return false;
    out = std::move(l);
    return true;
}

void Keep(const std::string& ask, const render::Raster& r)
{
    if (g_memory.size() >= kMemoryMost)
        g_memory.clear();
    g_memory[ask] = r;
}
} // namespace

bool Rasterize(render::Raster& out, const wchar_t* face, int px, int weight, const std::wstring& chars, bool italic, const std::wstring& dir)
{
    if (!face)
        return false;
    const std::string ask = Ask(face, px, weight, chars, italic);
    using Hold = std::lock_guard<std::mutex>; // (the tables alone: never across a file or GDI, so no caller waits for another's raster)
    {
        const Hold hold(g_lock);
        const auto m = g_memory.find(ask);
        if (m != g_memory.end())
            return out = m->second, ++g_counts.memory, true;
    }
    std::string id;
    std::wstring path;
    if (!dir.empty())
    {
        const std::string faceKey = Ask(face, 0, weight, std::wstring(), italic);
        bool known = false;
        int probe = 0;
        {
            const Hold hold(g_lock);
            const auto it = g_ident.find(faceKey);
            if (it != g_ident.end())
                id = it->second, known = true;
            probe = g_probe[faceKey];
        }
        if (!known)
        {
            id = Identity(face, weight, italic);
            const Hold hold(g_lock);
            g_ident[faceKey] = id;
        }
        if (!id.empty())
        {
            wchar_t name[40];
            swprintf_s(name, L"\\%016llx.bin", Fnv(ask.data(), ask.size()));
            path = dir + name;
            std::string file;
            render::Raster r;
            if (probe >= 0 && ReadAll(path, file))
            {
                if (Decode(file, ask, id, r))
                {
                    if (!probe)
                    {
                        probe = Probe(face, px, weight, italic, r) ? 1 : -1;
                        if (probe < 0)
                            Log("fontcache: %ls %d px: the kept raster differs from GDI's now - not used this run", face, px);
                        const Hold hold(g_lock);
                        g_probe[faceKey] = probe;
                    }
                    if (probe > 0)
                    {
                        const Hold hold(g_lock);
                        Keep(ask, r);
                        out = std::move(r);
                        return ++g_counts.disk, true;
                    }
                }
                const Hold hold(g_lock);
                ++g_counts.refused;
            }
        }
    }
    if (!render::RasterizeFont(out, face, px, weight, chars, italic, true))
        return false;
    {
        const Hold hold(g_lock);
        ++g_counts.gdi;
        Keep(ask, out);
    }
    if (!path.empty() && !out.standIn) // (a stand-in raster is never a file: the next run asks GDI again)
    {
        std::string why;
        const bool wrote = wholefile::Write(path, Encode(ask, id, out), why, wholefile::kNoWait);
        const Hold hold(g_lock);
        if (wrote)
            ++g_counts.stored;
        else if (!g_saidWrite)
            g_saidWrite = true, Log("fontcache: %s (rasters are built each run)", why.c_str());
    }
    return true;
}

bool Letters(letters::Set& out, const wchar_t* face, int px, int weight, bool italic, const std::vector<std::wstring>& words, const std::wstring& dir)
{
    out = letters::Set();
    if (!face)
        return false;
    using Hold = std::lock_guard<std::mutex>; // (never across a file or GDI, as Rasterize)
    const std::string ask = Ask(face, px, weight, std::wstring(), italic);
    wchar_t name[40];
    swprintf_s(name, L"l%016llx.bin", Fnv(ask.data(), ask.size()));
    bool read = false, there = false, listed = true;
    {
        const Hold hold(g_lock);
        const KeptLetters& k = g_letters[ask];
        read = k.read, out = k.set;
        if (const auto at = g_letterFiles.find(dir); at != g_letterFiles.end())
            there = at->second.count(name) != 0;
        else
            listed = dir.empty();
    }
    if (!listed)
    {
        std::set<std::wstring> all;
        WIN32_FIND_DATAW fd;
        if (const HANDLE f = FindFirstFileW((dir + L"\\l*.bin").c_str(), &fd); f != INVALID_HANDLE_VALUE)
        {
            do
                all.insert(fd.cFileName);
            while (FindNextFileW(f, &fd));
            FindClose(f);
        }
        there = all.count(name) != 0;
        const Hold hold(g_lock);
        g_letterFiles.emplace(dir, std::move(all));
    }
    const letters::Face own{face, weight, italic};
    std::string id;
    if (!read && there)
    {
        id = letters::Faces(own);
        std::string file;
        letters::Set kept;
        const bool good = ReadAll(dir + L"\\" + name, file) && DecodeLetters(file, ask, id, kept);
        const Hold hold(g_lock);
        KeptLetters& k = g_letters[ask];
        if (good && !k.read)
            k.set.Take(kept), ++g_counts.disk;
        else if (!good)
            ++g_counts.refused;
        k.read = true, out = k.set;
    }
    letters::Set made;
    if (words.empty())
        return true;
    const flclock::CostTimer took;
    if (!letters::Make(own, px, words, out, made))
        return false;
    const bool grew = !made.glyphs.empty() || std::any_of(made.holds.begin(), made.holds.end(), [&](const letters::Holds& h) { return !out.Of(h.c) || out.Of(h.c)->asked < h.asked; });
    if (!grew)
        return true;
    out.Take(made);
    if (took.Ms() > 100) // (Windows opens a face it has not held yet: the letters stand blank meanwhile)
        Log("fontcache: %zu letters of %ls %d px made in %.0f ms (\"%s\" and %zu words more)", made.glyphs.size(), face, px, took.Ms(), str::Narrow(words[0]).c_str(), words.size() - 1);
    bool over = false, write = false;
    {
        const Hold hold(g_lock);
        KeptLetters& k = g_letters[ask];
        k.set.Take(made), k.read = true;
        // (a script of thousands: not its whole file for every few signs; what the last ones were is met again)
        k.fresh += made.glyphs.size(), write = !dir.empty() && k.fresh * 16 >= k.set.glyphs.size();
        if (write)
            k.fresh = 0;
        if (const size_t n = k.set.glyphs.size(); n > kLettersMost)
            k.set.glyphs.erase(k.set.glyphs.begin(), k.set.glyphs.begin() + static_cast<std::ptrdiff_t>(n - kLettersMost)), over = !std::exchange(g_saidMost, true);
        if (write)
            made = k.set, g_letterFiles[dir].insert(name); // (what the file will hold)
        ++g_counts.gdi;
    }
    if (over)
        Log("fontcache: %ls %d px has met %zu letters past the Western ones, the most kept: the first met are forgotten, and made again when shown", face, px, kLettersMost);
    if (write)
    {
        std::string why;
        const bool wrote = wholefile::Write(dir + L"\\" + name, EncodeLetters(ask, id.empty() ? letters::Faces(own) : id, made), why, wholefile::kNoWait);
        const Hold hold(g_lock);
        if (wrote)
            ++g_counts.stored;
        else if (!g_saidWrite)
            g_saidWrite = true, Log("fontcache: %s (letters are made each run)", why.c_str());
    }
    return true;
}

const std::wstring& Folder()
{
    static const std::wstring dir = [] {
        const std::string& d = DllDir();
        if (d.empty())
            return std::wstring();
        std::wstring w(static_cast<size_t>(MultiByteToWideChar(CP_ACP, 0, d.c_str(), static_cast<int>(d.size()), nullptr, 0)), L'\0');
        MultiByteToWideChar(CP_ACP, 0, d.c_str(), static_cast<int>(d.size()), &w[0], static_cast<int>(w.size()));
        return w + L"FLvibed_fontcache";
    }();
    return dir;
}

Counts Now()
{
    const std::lock_guard<std::mutex> hold(g_lock);
    return g_counts;
}

void Forget()
{
    const std::lock_guard<std::mutex> hold(g_lock);
    g_memory.clear(), g_ident.clear(), g_probe.clear(), g_letters.clear(), g_letterFiles.clear();
}
} // namespace fontcache
