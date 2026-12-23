// Broken files fed to the readers of game and mod files (164_ idea 4, 17 Nov 2026): a mod may replace any of them, and a bad
// offset in one is a crash in a player's game (issue 81). Three targets, bytes in, reader out: the HUD icon atlas
// (core\game\flicons_decode.cpp: UTF tree, DDS DXT1/3/5, TGA), a UTF file's leaves + their TGA images (core\game\utf.cpp),
// and an ini, text or binary BINI (core\game\ini.cpp). Each starts from a small valid seed built here (checked to reach
// the decoder's deep end) plus every file in tests\unit\fixtures\fuzz\<target>\ (the inputs that once crashed: regressions),
// then mutates them with a fixed-seed generator (bit flips, offsets set to edge values, cuts, repeats) for a time budget:
// FLVIBED_FUZZ_SECONDS per target (default 0.3 s in every test run; a real hunt: `set FLVIBED_FUZZ_SECONDS=600` and
// `build\testasan\fltest.exe fuzz_readers`). The memory detector (build.cmd testasan) catches what is silent here.
// A crash: the input is written to fuzz_crash_<target>.bin beside the exe (from a structured-exception guard, and under
// ASan from its death callback) - copy it into tests\unit\fixtures\fuzz\<target>\ with the fix.
#include "game/flicons_decode.h"
#include "game/ini.h"
#include "game/utf.h"

#include "test.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <windows.h>

#if defined(__SANITIZE_ADDRESS__)
extern "C" void __sanitizer_set_death_callback(void (*callback)(void));
#endif

namespace
{
typedef std::vector<u8> Bytes;

const char* g_target = "";
const Bytes* g_current = nullptr;
unsigned long g_code = 0; // the last crash's exception code (0xC0000005 an access violation, 0xE06D7363 a C++ throw)

std::string ExeDir()
{
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string p = path;
    return p.substr(0, p.find_last_of('\\') + 1);
}

void SaveCurrent()
{
    if (!g_current)
        return;
    const std::string path = ExeDir() + "fuzz_crash_" + g_target + ".bin";
    if (FILE* f = fopen(path.c_str(), "wb"))
    {
        fwrite(g_current->data(), 1, g_current->size(), f);
        fclose(f);
        fprintf(stderr, "fuzz_readers: %s crashed (exception 0x%08lX, 0 = the memory detector); input (%u bytes) written to %s\n",
                g_target, g_code, static_cast<unsigned>(g_current->size()), path.c_str());
    }
}

void OnDeath() { SaveCurrent(); }

// A C++ throw out of a reader (bad_alloc, length_error) is a crash in the game too: caught here, with its stack unwound.
bool RunCpp(void (*fn)(const Bytes&), const Bytes& in)
{
    try
    {
        fn(in);
        return true;
    }
    catch (...)
    {
        g_code = 0xE06D7363;
        return false;
    }
}

// (no C++ objects here: __try cannot unwind them)
bool Guarded(void (*fn)(const Bytes&), const Bytes& in)
{
    __try
    {
        return RunCpp(fn, in);
    }
    __except (g_code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

void Put32(Bytes& b, size_t at, u32 v)
{
    if (b.size() < at + 4)
        b.resize(at + 4);
    memcpy(&b[at], &v, 4);
}

void Put16(Bytes& b, size_t at, u16 v)
{
    if (b.size() < at + 2)
        b.resize(at + 2);
    memcpy(&b[at], &v, 2);
}

// ---- the seeds
Bytes Dds(int w, int h, u32 fourcc)
{
    Bytes d(128, 0);
    memcpy(d.data(), "DDS ", 4);
    Put32(d, 12, static_cast<u32>(h));
    Put32(d, 16, static_cast<u32>(w));
    Put32(d, 80, 4); // DDPF_FOURCC
    Put32(d, 84, fourcc);
    const size_t blocks = static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4), bytes = (fourcc >> 24) == '1' ? 8 : 16;
    for (size_t i = 0; i < blocks * bytes; ++i)
        d.push_back(static_cast<u8>(i * 37 + 11));
    return d;
}

Bytes Tga(int w, int h)
{
    Bytes t(18, 0);
    t[2] = 2;
    t[12] = static_cast<u8>(w), t[13] = static_cast<u8>(w >> 8), t[14] = static_cast<u8>(h), t[15] = static_cast<u8>(h >> 8);
    t[16] = 32, t[17] = 0x20;
    for (int i = 0; i < w * h * 4; ++i)
        t.push_back(static_cast<u8>(i * 13 + 5));
    return t;
}

// A UTF file: "\" -> montage64\MIP0 (a 128 DXT1 sheet), montage32\MIP0 (a 128 DXT5 sheet), hud_targetingelement\MIP0 (a
// 128 TGA), the layout core\game\utf.cpp reads (nodes of 44 bytes: +0 next sibling, +4 name, +8 flags 0x10 = directory,
// +16 child or data offset, +24 size).
Bytes Utf()
{
    const Bytes leaves[3] = {Dds(128, 128, 0x31545844u), Dds(128, 128, 0x35545844u), Tga(128, 128)};
    const char* dirs[3] = {"montage64", "montage32", "hud_targetingelement"};
    std::string strings;
    auto name = [&](const char* s) {
        const u32 at = static_cast<u32>(strings.size());
        strings += s;
        strings += '\0';
        return at;
    };
    const u32 root = name("\\"), mip = name("MIP0");
    u32 dirName[3];
    for (int i = 0; i < 3; ++i)
        dirName[i] = name(dirs[i]);
    const u32 kNode = 44, nodeOff = 56, nodes = 7;
    const u32 strOff = nodeOff + nodes * kNode, dataOff = strOff + static_cast<u32>(strings.size());
    Bytes b(dataOff, 0);
    memcpy(b.data(), "UTF ", 4);
    // (each block's place and size, as every real file has them: the seeking reader takes the index's end from the two sizes)
    Put32(b, 8, nodeOff), Put32(b, 12, nodes * kNode);
    Put32(b, 24, strOff), Put32(b, 28, static_cast<u32>(strings.size()));
    Put32(b, 36, dataOff);
    auto node = [&](u32 index, u32 next, u32 nm, u32 flags, u32 childOrData, u32 size) {
        const size_t at = nodeOff + index * kNode;
        Put32(b, at, next);
        Put32(b, at + 4, nm);
        Put32(b, at + 8, flags);
        Put32(b, at + 16, childOrData);
        Put32(b, at + 24, size);
    };
    node(0, 0, root, 0x10, kNode, 0);
    u32 data = 0;
    for (u32 i = 0; i < 3; ++i)
    {
        const u32 dir = 1 + i * 2, leaf = dir + 1;
        node(dir, i < 2 ? (dir + 2) * kNode : 0, dirName[i], 0x10, leaf * kNode, 0);
        node(leaf, 0, mip, 0x80, data, static_cast<u32>(leaves[i].size()));
        data += static_cast<u32>(leaves[i].size());
    }
    memcpy(&b[strOff], strings.data(), strings.size());
    for (const Bytes& l : leaves)
        b.insert(b.end(), l.begin(), l.end());
    return b;
}

Bytes TextIni()
{
    const std::string s = "; a comment\r\n[System]\r\nnickname = Li01 ; tail\r\npos = 1, -2.5, 3e2\r\n\r\n[Object]\nfoo=bar\n"
                          "=novalue\n[unclosed\nkey = a, , b\n";
    return Bytes(s.begin(), s.end());
}

Bytes Bini()
{
    // "BINI", version 1, the string table's offset; [system] {nickname = "li01", pos = 1, 2.5}
    const std::string strings = std::string("system\0nickname\0li01\0pos\0", 25);
    Bytes b(12, 0);
    memcpy(b.data(), "BINI", 4);
    Put32(b, 4, 1);
    Put16(b, 12, 0), Put16(b, 14, 2); // section: name, 2 entries
    Put16(b, 16, 7), b.push_back(1);  // nickname: 1 value
    b.push_back(3), b.resize(b.size() + 4), Put32(b, b.size() - 4, 16); // string "li01"
    Put16(b, b.size(), 21), b.push_back(2); // pos: 2 values
    b.push_back(1), b.resize(b.size() + 4), Put32(b, b.size() - 4, 1);
    float f = 2.5f;
    u32 raw;
    memcpy(&raw, &f, 4);
    b.push_back(2), b.resize(b.size() + 4), Put32(b, b.size() - 4, raw);
    Put32(b, 8, static_cast<u32>(b.size()));
    b.insert(b.end(), strings.begin(), strings.end());
    return b;
}

// ---- the targets (every result is touched, so nothing is optimised away)
volatile size_t g_sink = 0;

void Atlas(const Bytes& in)
{
    flicons::Atlas a;
    if (flicons::DecodeAtlas(in, a))
        g_sink = g_sink + a.bigPx.size() + a.smallPx.size();
}

void UtfLeaves(const Bytes& in)
{
    for (const utf::Leaf& l : utf::LeavesOf(in))
    {
        int w = 0, h = 0;
        std::vector<u32> px;
        g_sink = g_sink + l.path.size() + (utf::DecodeTga(l.data, w, h, px) ? px.size() : 0);
    }
}

// The seeking form (utf::Source: the index first, then each leaf by its own read; the .txm reader's): the same input behind a
// source that tells the truth, one that lies about its size (larger: reads past the end fail), and one whose reads come back short
std::vector<utf::Leaf> SeekLeaves(const Bytes& in, int lie)
{
    utf::Source s;
    s.size = lie == 1 ? static_cast<utf::u64>(in.size()) * 2 + 4096 : in.size();
    s.read = [&in, lie](utf::u64 at, size_t n, std::vector<u8>& out) {
        if (at > in.size() || n > in.size() - at)
            return false;
        const size_t got = lie == 2 && n > 1 ? n / 2 : n;
        out.assign(in.begin() + static_cast<std::ptrdiff_t>(at), in.begin() + static_cast<std::ptrdiff_t>(at + got));
        return true;
    };
    return utf::LeavesOf(s, std::string());
}
void UtfSeek(const Bytes& in)
{
    for (int lie = 0; lie < 3; ++lie)
        for (const utf::Leaf& l : SeekLeaves(in, lie))
            g_sink = g_sink + l.path.size() + l.data.size();
}

void Ini(const Bytes& in)
{
    for (const ini::Section& s : ini::Parse(std::vector<char>(in.begin(), in.end())))
        for (const auto& kv : s.kv)
            g_sink = g_sink + ini::Fields(kv.second).size();
}

// ---- the mutator: xorshift, fixed seed (the same run gives the same inputs)
struct Rng
{
    u32 s = 0x9E3779B9u;
    u32 Next() { return s ^= s << 13, s ^= s >> 17, s ^= s << 5; }
    u32 Below(u32 n) { return n ? Next() % n : 0; }
};

void Mutate(Bytes& b, Rng& r)
{
    static const u32 kEdge[] = {0, 1, 4, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000u,
                                0xFFFFFFFFu, 0xFFFFFFFCu, 0xFFFFFFF0u, 0xFFFFFF00u, 128, 1024, 8192, 8193};
    const int steps = 1 + static_cast<int>(r.Below(4));
    for (int i = 0; i < steps && !b.empty(); ++i)
    {
        const size_t at = r.Below(static_cast<u32>(b.size()));
        switch (r.Below(10))
        {
        case 8: // a header field (the offsets every reader starts from) to an edge value
        case 9: Put32(b, r.Below(static_cast<u32>(std::min<size_t>(b.size(), 128))) & ~3u, kEdge[r.Below(sizeof(kEdge) / 4)]); break;
        case 0: b[at] ^= static_cast<u8>(1u << r.Below(8)); break;                    // a bit
        case 1: b[at] = static_cast<u8>(r.Next()); break;                             // a byte
        case 2: Put32(b, at & ~3u, kEdge[r.Below(sizeof(kEdge) / 4)]); break;         // an aligned field to an edge value
        case 3: Put32(b, at, kEdge[r.Below(sizeof(kEdge) / 4)]); break;               // any field
        case 4: Put32(b, at & ~3u, static_cast<u32>(b.size()) + r.Below(64) - 32); break; // an offset near the end
        case 5: b.resize(at); break;                                                  // cut
        case 6: b.insert(b.begin() + at, b.begin() + at, b.begin() + std::min(b.size(), at + 1 + r.Below(64))); break; // repeat
        default: b.erase(b.begin() + at, b.begin() + std::min(b.size(), at + 1 + r.Below(64))); break; // drop
        }
    }
}

std::vector<Bytes> Fixtures(const char* target)
{
    std::vector<Bytes> out;
    WIN32_FIND_DATAA fd;
    const std::string dir = g_test.fixtures + "\\fuzz\\" + target + "\\";
    const HANDLE h = FindFirstFileA((dir + "*.bin").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return out;
    do
    {
        std::ifstream in(dir + fd.cFileName, std::ios::binary);
        out.emplace_back((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return out;
}

double Budget()
{
    char v[32] = {};
    const DWORD n = GetEnvironmentVariableA("FLVIBED_FUZZ_SECONDS", v, sizeof(v));
    const double s = n && n < sizeof(v) ? atof(v) : 0.3;
    return s > 0 ? s : 0.3;
}

// Runs one target over its seeds and the fixtures, then mutations for the budget; returns the inputs run.
long Fuzz(const char* target, void (*fn)(const Bytes&), const std::vector<Bytes>& seeds)
{
    g_target = target;
    std::vector<Bytes> corpus = seeds;
    for (Bytes& f : Fixtures(target))
        corpus.push_back(std::move(f));
    Rng r;
    long runs = 0;
    bool crashed = false;
    Bytes in;
    const auto t0 = std::chrono::steady_clock::now();
    const double budget = Budget();
    for (size_t i = 0; !crashed; ++i)
    {
        if (i < corpus.size())
            in = corpus[i];
        else
        {
            if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > budget)
                break;
            in = corpus[r.Below(static_cast<u32>(corpus.size()))];
            Mutate(in, r);
        }
        g_current = &in;
        g_code = 0;
        crashed = !Guarded(fn, in);
        ++runs;
    }
    if (crashed)
        SaveCurrent();
    g_current = nullptr;
    CHECK(!crashed);
    return runs;
}
} // namespace

void Test_fuzz_readers()
{
#if defined(__SANITIZE_ADDRESS__)
    __sanitizer_set_death_callback(OnDeath);
#else
    (void)&OnDeath;
#endif
    // the seeds reach the deep end: all three sheets decode, the leaves list, the ini reads in both forms
    const Bytes utfSeed = Utf();
    flicons::Atlas a;
    CHECK(flicons::DecodeAtlas(utfSeed, a) && a.sheetPx == 128 && !a.refused);
    {
        // a broken file is refused, not walked: a directory that is its own next sibling, named by a 20 KB run of bytes
        // (was 200000 copies of the name -> bad_alloc; fixture fuzz\flicons\dir_cycle_long_name.bin is the same bytes)
        Bytes cyc(56, 0);
        memcpy(cyc.data(), "UTF ", 4);
        const u32 nodeOff = 56, strOff = nodeOff + 2 * 44, dataOff = strOff + 2 + 20000 + 1;
        Put32(cyc, 8, nodeOff), Put32(cyc, 24, strOff), Put32(cyc, 36, dataOff);
        Put32(cyc, nodeOff + 8, 0x10), Put32(cyc, nodeOff + 16, 44);                       // "\": child at 44
        Put32(cyc, nodeOff + 44, 44), Put32(cyc, nodeOff + 48, 2), Put32(cyc, nodeOff + 52, 0x10); // next = itself
        Put32(cyc, nodeOff + 60, 44);
        cyc.resize(strOff, 0);
        cyc.push_back('\\'), cyc.push_back(0);
        cyc.insert(cyc.end(), 20000, 'A');
        cyc.push_back(0);
        flicons::Atlas c;
        bool threw = false, ok = true;
        try
        {
            ok = flicons::DecodeAtlas(cyc, c);
        }
        catch (...)
        {
            threw = true;
        }
        CHECK(!threw && !ok && c.refused && strstr(c.refused, "cycle"));
        const std::vector<Bytes> fx = Fixtures("flicons");
        CHECK(std::find(fx.begin(), fx.end(), cyc) != fx.end());
    }
    const std::vector<utf::Leaf> leaves = utf::LeavesOf(utfSeed);
    int tgaLeaves = 0;
    for (const utf::Leaf& l : leaves)
    {
        int w = 0, h = 0;
        std::vector<u32> px;
        tgaLeaves += l.path == "\\\\\\hud_targetingelement\\MIP0" && utf::DecodeTga(l.data, w, h, px) && w == 128;
    }
    CHECK(leaves.size() == 3 && tgaLeaves == 1);
    const Bytes text = TextIni(), bini = Bini();
    const std::vector<ini::Section> t = ini::Parse(std::vector<char>(text.begin(), text.end()));
    CHECK(t.size() == 3 && t[0].type == "system" && t[0].Get("pos") && *t[0].Get("pos") == "1, -2.5, 3e2");
    const std::vector<ini::Section> bs = ini::Parse(std::vector<char>(bini.begin(), bini.end()));
    CHECK(bs.size() == 1 && bs[0].type == "system" && bs[0].Get("nickname") && *bs[0].Get("nickname") == "li01" &&
          bs[0].Get("pos") && *bs[0].Get("pos") == "1, 2.5");

    long runs = 0;
    runs += Fuzz("flicons", Atlas, {utfSeed});
    runs += Fuzz("utf", UtfLeaves, {utfSeed, Tga(4, 4)});
    // the seeking form: the honest source lists what the whole-file form lists; a lying size or short reads never list a leaf
    // whose bytes it did not get (fixture fuzz\utf\path_cycle.bin through the same target: Fixtures("utf_seek") reads its own)
    {
        const std::vector<utf::Leaf> whole = utf::LeavesOf(utfSeed), seek = SeekLeaves(utfSeed, 0), lied = SeekLeaves(utfSeed, 1), shortRead = SeekLeaves(utfSeed, 2);
        bool same = whole.size() == seek.size();
        for (size_t i = 0; same && i < whole.size(); ++i)
            same = whole[i].path == seek[i].path && whole[i].data == seek[i].data;
        CHECK(same);
        CHECK(lied.size() == whole.size()); // (the leaves lie inside the real bytes: a larger told size reads them all the same)
        CHECK(shortRead.empty());           // (a short index read: no index, no leaves)
    }
    runs += Fuzz("utf_seek", UtfSeek, {utfSeed});
    runs += Fuzz("ini", Ini, {text, bini});
    if (g_test.verbose)
        printf("fuzz_readers: %ld inputs\n", runs);
}
