// A back-buffer region copied on the graphics card into a render-target texture (render_copy.h says why and how).
#include "render_copy.h"

#include "game/choices/choices.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace rendercopy
{
namespace
{
uint16_t U16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
uint32_t U32(const uint8_t* p) { return U16(p) | static_cast<uint32_t>(U16(p + 2)) << 16; }
size_t Align4(size_t o) { return (o + 3) & ~static_cast<size_t>(3); }
// one node of a VS_VERSIONINFO tree (wLength, wValueLength, wType, the UTF-16 key, DWORD-aligned value, then its children);
// offsets from the resource's start (DWORD-aligned itself), every one checked against `limit`
struct Node
{
    size_t end = 0, value = 0, kids = 0;
    uint16_t vlen = 0, type = 0;
    char key[64] = {};
};
bool NodeAt(const uint8_t* b, size_t limit, size_t at, Node& o)
{
    if (at + 6 > limit)
        return false;
    const size_t len = U16(b + at);
    if (len < 6 || at + len > limit)
        return false;
    o.end = at + len, o.vlen = U16(b + at + 2), o.type = U16(b + at + 4);
    size_t k = at + 6, i = 0;
    for (;; k += 2)
    {
        if (k + 2 > o.end)
            return false;
        const uint16_t ch = U16(b + k);
        if (!ch)
            break;
        if (i + 1 < sizeof(o.key))
            o.key[i++] = ch < 128 ? static_cast<char>(ch) : '?';
    }
    o.key[i] = 0;
    o.value = Align4(k + 2);
    o.kids = Align4(o.value + (o.type == 1 ? 2u * o.vlen : o.vlen));
    if (o.value > o.end)
        o.value = o.end;
    if (o.kids > o.end)
        o.kids = o.end;
    return true;
}
// a text value (UTF-16 up to its terminator or the node's end) into `out`, ASCII-folded
void Text(const uint8_t* b, const Node& s, char* out, size_t cap)
{
    size_t i = 0;
    for (size_t p = s.value; p + 2 <= s.end && i + 1 < cap; p += 2)
    {
        const uint16_t ch = U16(b + p);
        if (!ch)
            break;
        out[i++] = ch < 128 ? static_cast<char>(ch) : '?';
    }
    out[i] = 0;
}
bool Same(const char* a, const char* b) { return _stricmp(a, b) == 0; }

template <typename R, typename... A> R Vt(void* obj, int slot, A... a)
{
    using F = R(__stdcall*)(void*, A...);
    return reinterpret_cast<F>((*static_cast<void***>(obj))[slot])(obj, a...);
}
void Rel(void*& o)
{
    if (o)
        Vt<unsigned long>(o, 2);
    o = nullptr;
}
bool Ok(long hr) { return hr >= 0; }
// IDirect3DDevice8 slots (d3d8.h order; as render.cpp), IDirect3DSurface8 GetDesc, IDirect3DTexture8 GetLevelDesc / GetSurfaceLevel
enum : int
{
    TestCooperativeLevel = 3, GetBackBuffer = 16, CreateTexture = 20, CopyRects = 28, Surface_GetDesc = 8, Tex_GetLevelDesc = 14,
    Tex_GetSurfaceLevel = 15,
    kMethods = 97, // (all of IDirect3DDevice8's)
};
// D3DSURFACE_DESC (d3d8): Format, Type, Usage, Pool, Size, MultiSampleType, Width, Height
enum : int
{
    kFormat = 0, kWidth = 6, kHeight = 7,
};
struct Rect
{
    long l, t, r, b;
};
struct Point
{
    long x, y;
};
} // namespace

bool ReadVersion(const void* res, size_t n, Code& c)
{
    const uint8_t* b = static_cast<const uint8_t*>(res);
    Node root;
    if (!b || !NodeAt(b, n, 0, root) || strcmp(root.key, "VS_VERSION_INFO") != 0)
        return false;
    if (root.vlen >= 52 && root.value + 52 <= root.end && U32(b + root.value) == 0xFEEF04BDu) // VS_FIXEDFILEINFO
    {
        for (int v = 0; v < 2; ++v) // the file version, then the product version
        {
            uint16_t* to = v ? c.prod : c.ver;
            const uint32_t ms = U32(b + root.value + 8 + 8 * v), ls = U32(b + root.value + 12 + 8 * v);
            to[0] = static_cast<uint16_t>(ms >> 16), to[1] = static_cast<uint16_t>(ms), to[2] = static_cast<uint16_t>(ls >> 16), to[3] = static_cast<uint16_t>(ls);
        }
    }
    c.company[0] = c.original[0] = c.product[0] = 0;
    for (size_t at = root.kids; at < root.end;)
    {
        Node info;
        if (!NodeAt(b, root.end, at, info))
            break;
        if (strcmp(info.key, "StringFileInfo") == 0)
            for (size_t t = info.kids; t < info.end;) // its string tables (one per language: the first value of a key wins)
            {
                Node table;
                if (!NodeAt(b, info.end, t, table))
                    break;
                for (size_t s = table.kids; s < table.end;)
                {
                    Node str;
                    if (!NodeAt(b, table.end, s, str))
                        break;
                    if (strcmp(str.key, "CompanyName") == 0 && !c.company[0])
                        Text(b, str, c.company, sizeof(c.company));
                    else if (strcmp(str.key, "OriginalFilename") == 0 && !c.original[0])
                        Text(b, str, c.original, sizeof(c.original));
                    else if (strcmp(str.key, "ProductName") == 0 && !c.product[0])
                        Text(b, str, c.product, sizeof(c.product));
                    s = Align4(str.end);
                }
                t = Align4(table.end);
            }
        at = Align4(info.end);
    }
    return true;
}

namespace
{
bool Is(const uint16_t (&v)[4], uint16_t a, uint16_t b, uint16_t c, uint16_t d) { return v[0] == a && v[1] == b && v[2] == c && v[3] == d; }
// The DxWrappers whose copy is proven, one row a file version, each measured as render_copy.h says (the allow-list): HD Edition 0.7.1's and
// 0.8's. A wrapper that copies wrongly could be told by a few pixels drawn and read back, but the read-back alone leaves every later Reset
// refused on one of them (render.cpp ReadbackSafe), and a copy that does so shows it only by that Reset, which hangs the player's game; a
// second device to try it on would be the player's to crash. So no trial in the game: a new version is closed until it has its row
constexpr uint16_t kDxWrapper[][4] = {{1, 3, 7700, 25}, {1, 9, 8700, 25}};
// The dgVoodoos whose guard is proven, by product version (their file versions are one and the same): HD Edition's two
constexpr uint16_t kDgVoodoo[][4] = {{2, 5, 4, 0}, {2, 8, 6, 2}};
template <size_t N> bool Listed(const uint16_t (&list)[N][4], const uint16_t (&ver)[4])
{
    return std::any_of(std::begin(list), std::end(list), [&ver](const uint16_t (&v)[4]) { return Is(ver, v[0], v[1], v[2], v[3]); });
}
} // namespace

Gate Decide(const Code& c, Use use)
{
    if (!c.known)
        return Gate::Closed;
    if (Same(c.company, "Microsoft Corporation") && Same(c.original, "d3d8.dll"))
        return c.systemDir ? Gate::System : Gate::Microsoft;
    if (!c.systemDir && Same(c.original, "dxwrapper.dll") && Listed(kDxWrapper, c.ver))
        return Gate::DxWrapper;
    if (use == Use::Scene && !c.systemDir && Same(c.product, "dgVoodoo") && Same(c.original, "d3d8.dll") && Is(c.ver, 4, 8, 2, 134) &&
        Listed(kDgVoodoo, c.prod) && (c.filter == Filter::AppDriven || c.filter == Filter::Forced)) // (Forced: a measured one alone, ReadFilter)
        return Gate::DgVoodoo;
    return Gate::Closed;
}

namespace
{
// a line's text without its spaces, tabs and CR at either end
void Trim(const char*& a, const char*& e)
{
    while (a < e && (*a == ' ' || *a == '\t' || *a == '\r'))
        ++a;
    while (e > a && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r'))
        --e;
}
bool Eq(const char* a, const char* e, const char* word) { return static_cast<size_t>(e - a) == strlen(word) && _strnicmp(a, word, e - a) == 0; }
// The values of [DirectX] Filtering the gate knows (the rule as data: a value opens only from this table). Forced ones: each
// measured with `flbench classic lumgpu --chain <dgVoodoo 2.86.2 with that value> --probes navy,wash --judge background --tol 6
// --size 1920x1080` and 800x600, 12 Dec 2026 (lane houses, gate\g2, gate\g4): every one the same picture as 16, the installer's
// default (half a pixel off; with the glass's rule of 23 Dec 2026 max 3 levels at 800x600), its Reset D3D_OK. 2, 4, 8, 16:
// the installer's sharpening (mod_options.iss:1353-1364), on by his word (docs\OWNER_WORDS.md:1780); bilinear, trilinear:
// the same measured picture. pointsampled: the copy one pixel off as with appdriven, the guard within one level at 512x512,
// 800x600 and 1920x1080, its Reset D3D_OK (gate\g1, gate\filt2): proven by the gate's own rule (render_copy.h Use::Scene).
// Any other documented value (pointmip, linearmip, a level 1-16 not here): not measured. dgVoodoo 2.54's file holds the level as a
// number in its binary format (kOldConf below): the same words, "appdriven" its 0.
struct FilterWord
{
    const char* word;
    Filter filter;
};
constexpr FilterWord kFilterWords[] = {
    {"appdriven", Filter::AppDriven}, {"2", Filter::Forced},        {"4", Filter::Forced},         {"8", Filter::Forced},
    {"16", Filter::Forced},           {"bilinear", Filter::Forced}, {"trilinear", Filter::Forced}, {"pointsampled", Filter::Forced},
};
Filter FilterOfWord(const char* a, const char* e)
{
    for (const FilterWord& w : kFilterWords)
        if (Eq(a, e, w.word))
            return w.filter;
    return Filter::Unknown;
}
// dgVoodoo 2.54's dgVoodoo.conf: 138 bytes, "DEGET" and its format's 2 first, the DirectX filter in the last four, 0 as shipped; the
// installer writes 2, 4, 8 or 16 there (installer source mod_options.iss:1316-1327)
constexpr size_t kOldConf = 138, kOldFilter = 0x86;
constexpr char kOldMagic[] = "DEGET\x02";
} // namespace

Filter ReadFilter(const void* bytes, size_t n, char (&said)[48])
{
    const char* t = static_cast<const char*>(bytes);
    auto doubt = [&said](const char* why) {
        strcpy_s(said, why);
        return Filter::Unknown;
    };
    if (!t)
        return doubt("not read");
    if (n > 256 * 1024)
        return doubt("over 256 KB");
    if (n == kOldConf && memcmp(t, kOldMagic, sizeof(kOldMagic) - 1) == 0)
    {
        char level[16];
        const uint32_t v = U32(static_cast<const uint8_t*>(bytes) + kOldFilter);
        sprintf_s(level, "%u", v);
        const char* word = v ? level : "appdriven";
        const Filter f = FilterOfWord(word, word + strlen(word));
        sprintf_s(said, f == Filter::Unknown ? "Filtering %s not measured" : "%s", word);
        return f;
    }
    if (memchr(t, 0, n))
        return doubt("neither of its formats");
    const char* end = t + n;
    if (n >= 3 && memcmp(t, "\xEF\xBB\xBF", 3) == 0) // (a UTF-8 mark)
        t += 3;
    bool inDx = false, sawDx = false;
    const char *va = nullptr, *ve = nullptr;
    for (const char* line = t; line < end;)
    {
        const char* nl = static_cast<const char*>(memchr(line, '\n', static_cast<size_t>(end - line)));
        const char *a = line, *e = nl ? nl : end;
        line = nl ? nl + 1 : end;
        Trim(a, e);
        if (a == e || *a == ';')
            continue;
        if (*a == '[')
        {
            inDx = Eq(a, e, "[DirectX]");
            sawDx |= inDx;
            continue;
        }
        const char* eq = static_cast<const char*>(memchr(a, '=', static_cast<size_t>(e - a)));
        if (!inDx || !eq)
            continue;
        const char *ka = a, *ke = eq;
        Trim(ka, ke);
        if (!Eq(ka, ke, "Filtering"))
            continue;
        if (va)
            return doubt("[DirectX] Filtering twice");
        va = eq + 1, ve = e;
        Trim(va, ve);
    }
    if (!sawDx)
        return doubt("no [DirectX]");
    if (!va)
        return doubt("no Filtering in [DirectX]");
    if (va == ve)
        return doubt("Filtering empty");
    size_t i = 0; // (the value said: ASCII, cut to fit)
    for (const char* p = va; p < ve && i + 1 < sizeof(said); ++p)
        said[i++] = *p > 31 && *p < 127 ? *p : '?';
    said[i] = 0;
    if (const Filter f = FilterOfWord(va, ve); f != Filter::Unknown)
        return f;
    bool documented = false; // (in the file's own list, not measured)
    for (const char* f : {"pointmip", "linearmip"})
        documented |= Eq(va, ve, f);
    int level = 0; // (an anisotropic level: 1-16, digits only)
    for (const char* p = va; p < ve && level <= 16; ++p)
        level = *p >= '0' && *p <= '9' ? level * 10 + (*p - '0') : 99;
    documented |= ve - va <= 2 && level >= 1 && level <= 16;
    char v[24]; // ("Filtering " + 23 + " not measured" = 46 characters: fits `said`)
    strncpy_s(v, said, _TRUNCATE);
    sprintf_s(said, "Filtering %s %s", v, documented ? "not measured" : "not known");
    return Filter::Unknown;
}

const char* GateName(Gate g)
{
    switch (g)
    {
    case Gate::Closed: return "closed";
    case Gate::System: return "open (the system's Direct3D 8)";
    case Gate::Microsoft: return "open (Microsoft's Direct3D 8 outside the system folder)";
    case Gate::DxWrapper: return "open (DxWrapper, a version proven on the bench)";
    case Gate::DgVoodoo: return "open for the scene (a dgVoodoo proven on the bench: its copy at most a pixel off)";
    }
    return "?";
}

namespace
{
// the module an address lies in (null: none)
HMODULE ModuleAt(const void* at)
{
    HMODULE m = nullptr;
    return GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(at), &m) ? m : nullptr;
}
// the modules a device's methods lie in and how many in each, the one of the most first
struct Shares
{
    struct One
    {
        HMODULE m = nullptr;
        int n = 0;
    } of[kMethods];
    int n = 0, methods = 0; // the modules; the methods that lie in one
    // the one that holds more than half of those methods (null: none does, so whose code it is stays unknown)
    HMODULE Most() const { return 2 * of[0].n > methods ? of[0].m : nullptr; }
};
Shares SharesOf(void* const* vt)
{
    Shares s;
    for (int i = 0; i < kMethods; ++i)
        if (const HMODULE m = ModuleAt(vt[i]))
        {
            Shares::One* o = std::find_if(s.of, s.of + s.n, [m](const Shares::One& x) { return x.m == m; });
            s.n += o == s.of + s.n;
            o->m = m, ++o->n, ++s.methods;
        }
    std::stable_sort(s.of, s.of + s.n, [](const Shares::One& a, const Shares::One& b) { return a.n > b.n; });
    return s;
}
// a module's file name, its folder into `dir` when asked (false: not named)
bool NameOf(HMODULE m, char (&name)[64], char (*dir)[MAX_PATH] = nullptr)
{
    char path[MAX_PATH] = {};
    if (!GetModuleFileNameA(m, path, MAX_PATH))
        return false;
    char* slash = strrchr(path, '\\');
    strncpy_s(name, slash ? slash + 1 : path, _TRUNCATE);
    if (slash)
        *slash = 0;
    if (dir)
        strcpy_s(*dir, path);
    return true;
}
// what a file's read said, appended to `out` (bounded: a text past `cap` is cut, its end lost, never written past it; the
// callers' buffers are sized so their worst case fits: FilterBeside's 320 holds two files' words, about 100 each, and the
// decider; CodeOf's 896 the names, the numbers, a missed step and those 320, a dgVoodoo's methods never split)
void Say(char* out, size_t cap, const char* fmt, ...)
{
    const size_t n = strlen(out);
    va_list a;
    va_start(a, fmt);
    if (n + 1 < cap)
        _vsnprintf_s(out + n, cap - n, _TRUNCATE, fmt, a);
    va_end(a);
}
// dgVoodoo's filter (Code::filter) from every dgVoodoo.conf beside the game's exe and beside its module (`dir`, the folder
// of dgVoodoo's d3d8.dll; one folder in HD Edition: read once), each file's word said into `out`, then which one decided:
// the first in doubt, else the first forced, else the first read
Filter FilterBeside(const char* dir, char* out, size_t cap)
{
    char exe[MAX_PATH] = {}, exeName[64] = {};
    const bool haveExe = NameOf(nullptr, exeName, &exe);
    if (!haveExe)
        Say(out, cap, "; dgVoodoo.conf: the exe's folder not named (its filter not known)");
    const bool one = haveExe && _stricmp(exe, dir) == 0;
    const char* folders[2] = {haveExe ? exe : nullptr, dir};
    const char* where[2] = {one ? "beside the exe and its module" : "beside the exe", "beside its module"};
    int found = 0, doubtBy = -1, forcedBy = -1, readBy = -1; // (the file: 0 the exe's, 1 the module's)
    for (int i = 0; i < 2; ++i)
    {
        if (!folders[i] || (i == 1 && one))
            continue;
        char file[MAX_PATH + 16];
        if (_snprintf_s(file, _TRUNCATE, "%s\\dgVoodoo.conf", folders[i]) < 0)
        {
            Say(out, cap, "; dgVoodoo.conf %s: its path too long", where[i]);
            doubtBy = doubtBy < 0 ? i : doubtBy;
            continue;
        }
        const HANDLE h = CreateFileA(choices::FileOr(std::string(file)).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            const unsigned long e = GetLastError();
            if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND)
            {
                Say(out, cap, "; dgVoodoo.conf %s not opened (error %lu)", where[i], e);
                doubtBy = doubtBy < 0 ? i : doubtBy;
            }
            continue;
        }
        ++found;
        std::string text(256 * 1024 + 1, '\0'); // (one byte over ReadFilter's bound: a larger file says so)
        unsigned long got = 0;
        const bool read = ReadFile(h, &text[0], static_cast<unsigned long>(text.size()), &got, nullptr) != 0;
        CloseHandle(h);
        char said[48] = {};
        const Filter f = ReadFilter(read ? text.data() : nullptr, got, said);
        Say(out, cap, "; dgVoodoo.conf %s: %s%s", where[i], f == Filter::Unknown ? "" : "Filtering ", said);
        if (f == Filter::Unknown && doubtBy < 0)
            doubtBy = i;
        if (f == Filter::Forced && forcedBy < 0)
            forcedBy = i;
        readBy = readBy < 0 ? i : readBy;
    }
    if (!haveExe)
        return Filter::Unknown; // (said first)
    if (!found && doubtBy < 0)
    {
        Say(out, cap, "; no dgVoodoo.conf beside the exe or its module (its filter not known)");
        return Filter::Unknown;
    }
    const Filter f = doubtBy >= 0 ? Filter::Unknown : forcedBy >= 0 ? Filter::Forced : Filter::AppDriven;
    const int by = doubtBy >= 0 ? doubtBy : forcedBy >= 0 ? forcedBy : readBy;
    Say(out, cap, "; the filter %s, by the dgVoodoo.conf %s", f == Filter::Unknown ? "not known" : f == Filter::Forced ? "forced, measured" : "app-driven",
        where[by]);
    return f;
}
} // namespace

const Code& CodeOf(void* dev, const char** what)
{
    static void* s_vt = nullptr; // the implementation last read (its vtable)
    static const Code s_none;
    static Code s_code;
    static char s_what[896] = "no device"; // (a Code's three names whole, its numbers, a missed step's words or the split, dgVoodoo's filter, the patching module)
    void** vt = dev ? *static_cast<void***>(dev) : nullptr;
    if (vt && vt != s_vt)
    {
        s_vt = vt;
        Code c;
        char path[MAX_PATH] = {}, sys[MAX_PATH] = {}, wow[MAX_PATH] = {};
        char filterSaid[320] = {};    // (dgVoodoo's: each dgVoodoo.conf's word, FilterBeside)
        const char* missed = nullptr; // (the read's step that gave nothing, and the system's error: said, the code then not known or bare)
        unsigned long error = 0;
        const Shares shares = SharesOf(vt);
        const HMODULE m = shares.Most();
        char split[288]; // (the three largest named, 64 characters each at most)
        if (!shares.n)
            missed = "its module not found", error = GetLastError();
        else if (!m)
        {
            int k = sprintf_s(split, "no module holds more than half of its %d methods:", shares.methods);
            for (int i = 0; i < shares.n && i < 3; ++i)
            {
                char by[64] = "?";
                NameOf(shares.of[i].m, by);
                k += sprintf_s(split + k, sizeof(split) - static_cast<size_t>(k), "%s %s %d", i ? "," : "", by, shares.of[i].n);
            }
            missed = split;
        }
        else if (!NameOf(m, c.name, &path))
            missed = "its module's file not named", error = GetLastError();
        else
        {
            c.known = true;
            GetSystemDirectoryA(sys, MAX_PATH);
            GetSystemWow64DirectoryA(wow, MAX_PATH);
            c.systemDir = (sys[0] && _stricmp(path, sys) == 0) || (wow[0] && _stricmp(path, wow) == 0);
            const HRSRC r = FindResourceA(m, MAKEINTRESOURCEA(1), MAKEINTRESOURCEA(16) /*RT_VERSION*/);
            const HGLOBAL g = r ? LoadResource(m, r) : nullptr;
            if (!g)
                missed = "no version resource", error = GetLastError();
            else if (!ReadVersion(LockResource(g), SizeofResource(m, r), c))
                missed = "its version resource not read";
            if (Same(c.product, "dgVoodoo"))
                c.filter = FilterBeside(path, filterSaid, sizeof(filterSaid));
        }
        s_code = c;
        int n = !c.known ? sprintf_s(s_what, "the device code at %p", static_cast<void*>(vt))
                         : sprintf_s(s_what, "%s: %s, %s %u.%u.%u.%u, %s", c.name, c.company[0] ? c.company : "no company",
                                     c.original[0] ? c.original : "no name", c.ver[0], c.ver[1], c.ver[2], c.ver[3],
                                     c.systemDir ? "the system folder" : "not the system folder");
        if (c.known && (c.product[0] || c.prod[0] || c.prod[1] || c.prod[2] || c.prod[3]))
            n += sprintf_s(s_what + n, sizeof(s_what) - static_cast<size_t>(n), "; product %s %u.%u.%u.%u", c.product[0] ? c.product : "unnamed", c.prod[0],
                           c.prod[1], c.prod[2], c.prod[3]);
        if (missed)
            n += sprintf_s(s_what + n, sizeof(s_what) - static_cast<size_t>(n), "; %s", missed);
        if (error)
            n += sprintf_s(s_what + n, sizeof(s_what) - static_cast<size_t>(n), " (error %lu)", error);
        Say(s_what, sizeof(s_what), "%s", filterSaid); // (bounded from here on)
        char by[64] = {};
        if (m && shares.n > 1 && NameOf(shares.of[1].m, by))
            Say(s_what, sizeof(s_what), "; methods patched by %s", by);
    }
    if (what)
        *what = vt ? s_what : "no device";
    return vt ? s_code : s_none;
}

Gate GateOf(void* dev, const char** what, Use use) { return Decide(CodeOf(dev, what), use); }

const char* WhyName(Why w)
{
    switch (w)
    {
    case Why::Ok: return "ok";
    case Why::Closed: return "closed (the device code is not open for this use)";
    case Why::NoDevice: return "no device";
    case Why::Lost: return "device not operational";
    case Why::NoBackBuffer: return "no back buffer";
    case Why::Format: return "back buffer format";
    case Why::Outside: return "outside the back buffer";
    case Why::Create: return "render-target texture refused";
    case Why::Copy: return "CopyRects refused";
    }
    return "?";
}

Why CopyRegion(void* dev, int x, int y, int w, int h, void*& tex, Use use)
{
    if (!dev || w <= 0 || h <= 0)
        return Why::NoDevice;
    if (GateOf(dev, nullptr, use) == Gate::Closed)
        return Why::Closed;
    return CopyRegionUngated(dev, x, y, w, h, tex);
}

Why CopyRegionUngated(void* dev, int x, int y, int w, int h, void*& tex)
{
    if (!dev || w <= 0 || h <= 0)
        return Why::NoDevice;
    if (!Ok(Vt<long>(dev, TestCooperativeLevel)))
        return Why::Lost;
    void* bb = nullptr;
    if (!Ok(Vt<long>(dev, GetBackBuffer, 0u, 0u /*MONO*/, &bb)) || !bb)
        return Why::NoBackBuffer;
    Why why = Why::Ok;
    uint32_t desc[8] = {};
    if (!Ok(Vt<long>(bb, Surface_GetDesc, static_cast<void*>(desc))))
        why = Why::NoBackBuffer;
    else if (desc[kFormat] != 21 /*A8R8G8B8*/ && desc[kFormat] != 22 /*X8R8G8B8*/)
        why = Why::Format;
    else if (x < 0 || y < 0 || static_cast<uint32_t>(x) + static_cast<uint32_t>(w) > desc[kWidth] ||
             static_cast<uint32_t>(y) + static_cast<uint32_t>(h) > desc[kHeight])
        why = Why::Outside;
    if (why == Why::Ok && tex)
    {
        uint32_t have[8] = {};
        if (!Ok(Vt<long>(tex, Tex_GetLevelDesc, 0u, static_cast<void*>(have))) || have[kFormat] != desc[kFormat] ||
            have[kWidth] != static_cast<uint32_t>(w) || have[kHeight] != static_cast<uint32_t>(h))
            Rel(tex);
    }
    if (why == Why::Ok && !tex &&
        (!Ok(Vt<long>(dev, CreateTexture, static_cast<unsigned>(w), static_cast<unsigned>(h), 1u, 1u /*USAGE_RENDERTARGET*/,
                      desc[kFormat], 0u /*POOL_DEFAULT*/, &tex)) ||
         !tex))
        tex = nullptr, why = Why::Create;
    if (why == Why::Ok)
    {
        void* level = nullptr;
        if (!Ok(Vt<long>(tex, Tex_GetSurfaceLevel, 0u, &level)) || !level)
            why = Why::Create;
        else
        {
            const Rect r = {x, y, x + w, y + h};
            const Point p = {0, 0};
            if (!Ok(Vt<long>(dev, CopyRects, bb, static_cast<const void*>(&r), 1u, level, static_cast<const void*>(&p))))
                why = Why::Copy;
            Rel(level);
        }
    }
    Rel(bb);
    return why;
}
} // namespace rendercopy
