// The bench's frames on disk (cmd.h "Frames on disk"): every picture a bench tool writes is a lossless PNG through Windows'
// own codec (WIC, part of Windows since XP SP3: no library of ours), read back as PNG or as the older 32-bit BMP; and the
// store's upkeep, research\experience\bench under a size cap with the earlier runs' and expired proofs' frames removed (the
// maintainer, 25 Nov 2026: tools stop writing uncompressed screenshots; output under a size cap and expiry; a re-run replaces
// the earlier frames, keeping its verdict text). Part of classic_all.cpp's unit.
// (<wincodec.h>: classic_all.cpp, with windows.h)
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <map>

namespace classic
{
namespace
{
bool EndsI(const std::string& s, const char* suf)
{
    const size_t n = strlen(suf);
    return s.size() >= n && _stricmp(s.c_str() + s.size() - n, suf) == 0;
}
bool IsFile(const std::string& p)
{
    const DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
std::wstring FsWide(const std::string& s)
{
    std::wstring w(static_cast<size_t>(MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], static_cast<int>(w.size()));
    w.resize(w.size() ? w.size() - 1 : 0);
    return w;
}
template <class T> void FsRel(T*& p)
{
    if (p)
        p->Release(), p = nullptr;
}
// COM for this thread for one call: initialised here, or already (either model: WIC's factory is free-threaded)
struct ComScope
{
    HRESULT hr;
    ComScope() : hr(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
    ~ComScope()
    {
        if (SUCCEEDED(hr))
            CoUninitialize();
    }
};
IWICImagingFactory* Factory()
{
    IWICImagingFactory* f = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))))
        return nullptr;
    return f;
}
// The one tEXt keyword the bench writes: the alpha byte every pixel shares when a frame is stored as RGB (a back buffer's
// X8R8G8B8 reads with alpha 0 everywhere: RGB plus this keyword is smaller, opaque in a viewer, and reads back to the same bytes)
const wchar_t* kAlphaQuery = L"/tEXt/{str=flbench-alpha}";

bool EncodePng(const std::string& path, const u32* px, int w, int h, bool rgb, int alpha, std::string& why)
{
    ComScope com;
    IWICImagingFactory* f = Factory();
    IWICStream* st = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* fr = nullptr;
    IPropertyBag2* props = nullptr;
    IWICMetadataQueryWriter* meta = nullptr;
    bool ok = false;
    std::vector<u8> row;
    do
    {
        if (!f)
        {
            why = "no Windows imaging codec (WIC)";
            break;
        }
        if (FAILED(f->CreateStream(&st)) || FAILED(st->InitializeFromFilename(FsWide(path).c_str(), GENERIC_WRITE)))
        {
            why = "cannot write " + path;
            break;
        }
        if (FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) || FAILED(enc->Initialize(st, WICBitmapEncoderNoCache)) ||
            FAILED(enc->CreateNewFrame(&fr, &props)) || FAILED(fr->Initialize(props)) ||
            FAILED(fr->SetSize(static_cast<UINT>(w), static_cast<UINT>(h))))
        {
            why = "the PNG encoder refused";
            break;
        }
        WICPixelFormatGUID fmt = rgb ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;
        const WICPixelFormatGUID want = fmt;
        if (FAILED(fr->SetPixelFormat(&fmt)) || fmt != want)
        {
            why = "the PNG encoder has no lossless format for these pixels";
            break;
        }
        if (rgb)
        {
            if (FAILED(fr->GetMetadataQueryWriter(&meta)))
            {
                why = "no metadata writer";
                break;
            }
            char a[4];
            sprintf_s(a, "%02X", alpha & 0xFF);
            PROPVARIANT v;
            PropVariantInit(&v);
            v.vt = VT_LPSTR, v.pszVal = a;
            if (FAILED(meta->SetMetadataByName(kAlphaQuery, &v)))
            {
                why = "the alpha keyword was refused";
                break;
            }
            const UINT stride = static_cast<UINT>(w) * 3;
            row.resize(static_cast<size_t>(stride) * h);
            for (size_t i = 0, n = static_cast<size_t>(w) * h; i < n; ++i)
                row[i * 3] = static_cast<u8>(px[i]), row[i * 3 + 1] = static_cast<u8>(px[i] >> 8), row[i * 3 + 2] = static_cast<u8>(px[i] >> 16);
            if (FAILED(fr->WritePixels(static_cast<UINT>(h), stride, static_cast<UINT>(row.size()), row.data())))
            {
                why = "the PNG encoder failed";
                break;
            }
        }
        else if (FAILED(fr->WritePixels(static_cast<UINT>(h), static_cast<UINT>(w) * 4, static_cast<UINT>(w) * 4 * static_cast<UINT>(h),
                                        reinterpret_cast<BYTE*>(const_cast<u32*>(px)))))
        {
            why = "the PNG encoder failed";
            break;
        }
        ok = SUCCEEDED(fr->Commit()) && SUCCEEDED(enc->Commit());
        if (!ok)
            why = "the PNG could not be finished";
    } while (false);
    FsRel(meta), FsRel(props), FsRel(fr), FsRel(enc), FsRel(st), FsRel(f);
    return ok;
}

bool DecodePng(const std::string& path, std::vector<u32>& px, int& w, int& h)
{
    ComScope com;
    IWICImagingFactory* f = Factory();
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* fr = nullptr;
    IWICFormatConverter* conv = nullptr;
    IWICMetadataQueryReader* meta = nullptr;
    bool ok = false;
    do
    {
        if (!f || FAILED(f->CreateDecoderFromFilename(FsWide(path).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) ||
            FAILED(dec->GetFrame(0, &fr)))
            break;
        UINT uw = 0, uh = 0;
        WICPixelFormatGUID fmt = {};
        if (FAILED(fr->GetSize(&uw, &uh)) || FAILED(fr->GetPixelFormat(&fmt)) || !uw || !uh)
            break;
        w = static_cast<int>(uw), h = static_cast<int>(uh);
        px.assign(static_cast<size_t>(uw) * uh, 0);
        if (fmt == GUID_WICPixelFormat32bppBGRA) // the pixels as stored, alpha included
        {
            ok = SUCCEEDED(fr->CopyPixels(nullptr, uw * 4, uw * 4 * uh, reinterpret_cast<BYTE*>(px.data())));
            break;
        }
        // RGB (ours, or any other PNG): converted to BGRA by WIC, then the stored alpha byte when the keyword names one
        if (FAILED(f->CreateFormatConverter(&conv)) ||
            FAILED(conv->Initialize(fr, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) ||
            FAILED(conv->CopyPixels(nullptr, uw * 4, uw * 4 * uh, reinterpret_cast<BYTE*>(px.data()))))
            break;
        ok = true;
        if (SUCCEEDED(fr->GetMetadataQueryReader(&meta)))
        {
            PROPVARIANT v;
            PropVariantInit(&v);
            if (SUCCEEDED(meta->GetMetadataByName(kAlphaQuery, &v)) && v.vt == VT_LPSTR && v.pszVal)
            {
                const u32 a = static_cast<u32>(strtoul(v.pszVal, nullptr, 16) & 0xFF) << 24;
                for (u32& p : px)
                    p = (p & 0xFFFFFFu) | a;
            }
            PropVariantClear(&v);
        }
    } while (false);
    FsRel(meta), FsRel(conv), FsRel(fr), FsRel(dec), FsRel(f);
    return ok;
}

bool ReadBmpFile(const std::string& path, std::vector<u32>& px, int& w, int& h)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    bool ok = fread(&fh, sizeof fh, 1, f) == 1 && fread(&ih, sizeof ih, 1, f) == 1 && fh.bfType == 0x4D42 && ih.biBitCount == 32;
    if (ok)
    {
        w = ih.biWidth, h = ih.biHeight < 0 ? -ih.biHeight : ih.biHeight;
        px.resize(static_cast<size_t>(w) * h);
        fseek(f, static_cast<long>(fh.bfOffBits), SEEK_SET);
        ok = fread(px.data(), 4, px.size(), f) == px.size();
        if (ok && ih.biHeight > 0) // bottom-up
            for (int y = 0; y < h / 2; ++y)
                std::swap_ranges(px.begin() + static_cast<size_t>(y) * w, px.begin() + static_cast<size_t>(y + 1) * w,
                                 px.begin() + static_cast<size_t>(h - 1 - y) * w);
    }
    fclose(f);
    return ok;
}
// RGB with the shared alpha byte as a keyword when every pixel has the same alpha, else BGRA: the same bytes back either way
bool EncodeFrame(const std::string& path, const u32* px, int w, int h, std::string& why)
{
    const size_t n = static_cast<size_t>(w) * h;
    bool sameAlpha = true;
    for (size_t i = 1; i < n && sameAlpha; ++i)
        sameAlpha = (px[i] >> 24) == (px[0] >> 24);
    if (EncodePng(path, px, w, h, sameAlpha, static_cast<int>(px[0] >> 24), why))
        return true;
    return sameAlpha && EncodePng(path, px, w, h, false, 0, why); // (no metadata writer: the alpha kept as a fourth channel)
}
} // namespace

std::string FrameName(const std::string& path)
{
    return EndsI(path, ".bmp") ? path.substr(0, path.size() - 4) + ".png" : path;
}

std::string FrameFound(const std::string& path)
{
    if (IsFile(path))
        return path;
    std::string other;
    if (EndsI(path, ".bmp"))
        other = path.substr(0, path.size() - 4) + ".png";
    else if (EndsI(path, ".png"))
        other = path.substr(0, path.size() - 4) + ".bmp";
    return !other.empty() && IsFile(other) ? other : std::string();
}

bool WriteFrame(const std::string& path, const u32* px, int w, int h, std::string* written)
{
    if (!px || w <= 0 || h <= 0)
        return false;
    const std::string out = FrameName(path);
    // written beside, then moved over the name: a reader never meets half a picture
    const std::string part = out + ".part";
    std::string why;
    bool ok = EncodeFrame(part, px, w, h, why);
    ok = ok && MoveFileExA(part.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!ok)
    {
        DeleteFileA(part.c_str());
        fprintf(stderr, "flbench: frame %s not written (%s)\n", out.c_str(), why.empty() ? "move failed" : why.c_str());
        return false;
    }
    if (EndsI(out, ".png")) // a picture of the same name from before (an older tool's BMP) would be read in its place
        DeleteFileA((out.substr(0, out.size() - 4) + ".bmp").c_str());
    if (written)
        *written = out;
    return true;
}

bool ReadFrame(const std::string& path, std::vector<u32>& px, int& w, int& h)
{
    const std::string p = FrameFound(path);
    if (p.empty())
        return false;
    unsigned char magic[8] = {};
    FILE* f = fopen(p.c_str(), "rb");
    if (!f)
        return false;
    const size_t got = fread(magic, 1, sizeof magic, f);
    fclose(f);
    if (got >= 2 && magic[0] == 'B' && magic[1] == 'M')
        return ReadBmpFile(p, px, w, h);
    if (got == 8 && memcmp(magic, "\x89PNG\r\n\x1a\n", 8) == 0)
        return DecodePng(p, px, w, h);
    return false;
}

// ---------------------------------------------------------------- the store's upkeep
namespace
{
struct Img
{
    std::string path;
    u64 size = 0;
    u64 time = 0; // FILETIME of the last write
};
struct Folder
{
    std::string rel; // under the store, "\\"-separated
    std::vector<Img> imgs;
    std::vector<Img> parts; // a frame's half-written ".png.part" / ".bmp.part" (WriteFrame, PackFrames)
    std::vector<Img> recs;  // a level 1 run's records the cap takes before any picture (IsRunRecord)
    u64 bytes = 0, newest = 0;
    u64 newestAny = 0; // the last write of any file in the folder (a walk's log, a judge's text, a frame)
    u64 recBytes = 0, recNewest = 0;
};
bool IsImage(const char* name)
{
    const std::string n = name;
    return EndsI(n, ".bmp") || EndsI(n, ".png");
}
bool IsPart(const char* name)
{
    const std::string n = name;
    return EndsI(n, ".png.part") || EndsI(n, ".bmp.part");
}
std::vector<std::string> FsParts(const std::string& rel);
bool Ieq(const std::string& a, const char* b);
// A level 1 run's records (tests\game\bench_level1.ps1: research\experience\bench\level1\<run>\): the bench's lists
// (<fixture>\*.bench.fldl.json, flbench replay --out) and the screen-space tables (space_<size>.tsv). flbench makes them again
// from the fixed records and the code; nothing reads an earlier run's (unit STORESLIM's table, 3 Dec 2026); the run's reports
// (level1.txt, cost.txt, space.txt, sweep.txt, bench.log) and its atlas are not records and stay
bool IsRunRecord(const std::string& rel, const char* name)
{
    const std::vector<std::string> p = FsParts(rel);
    if (p.size() < 2 || !Ieq(p[0], "level1"))
        return false;
    const std::string n = name;
    return EndsI(n, ".bench.fldl.json") || (p.size() == 2 && _strnicmp(name, "space_", 6) == 0 && EndsI(n, ".tsv"));
}
u64 Ft(const FILETIME& t) { return (static_cast<u64>(t.dwHighDateTime) << 32) | t.dwLowDateTime; }
u64 NowFt()
{
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    return Ft(t);
}
const u64 kFtDay = 864000000000ull;
// Every file under `dir`: images gathered per folder, every byte counted
void Walk(const std::string& root, const std::string& rel, std::map<std::string, Folder>& folders, u64& total)
{
    WIN32_FIND_DATAA fd;
    const std::string dir = rel.empty() ? root : root + "\\" + rel;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
            continue;
        const std::string sub = rel.empty() ? fd.cFileName : rel + "\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) // (a junction is someone else's folder)
                Walk(root, sub, folders, total);
            continue;
        }
        const u64 size = (static_cast<u64>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
        total += size;
        Folder& f = folders[rel];
        f.rel = rel;
        f.newestAny = std::max(f.newestAny, Ft(fd.ftLastWriteTime));
        if (IsPart(fd.cFileName))
            f.parts.push_back({dir + "\\" + fd.cFileName, size, Ft(fd.ftLastWriteTime)});
        if (IsRunRecord(rel, fd.cFileName))
        {
            f.recs.push_back({dir + "\\" + fd.cFileName, size, Ft(fd.ftLastWriteTime)});
            f.recBytes += size, f.recNewest = std::max(f.recNewest, Ft(fd.ftLastWriteTime));
        }
        if (!IsImage(fd.cFileName))
            continue;
        f.imgs.push_back({dir + "\\" + fd.cFileName, size, Ft(fd.ftLastWriteTime)});
        f.bytes += size, f.newest = std::max(f.newest, Ft(fd.ftLastWriteTime));
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
std::vector<std::string> FsParts(const std::string& rel)
{
    std::vector<std::string> p;
    size_t a = 0;
    while (a <= rel.size())
    {
        const size_t b = rel.find('\\', a);
        p.push_back(rel.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos)
            break;
        a = b + 1;
    }
    return p;
}
bool Ieq(const std::string& a, const char* b) { return _stricmp(a.c_str(), b) == 0; }
// proof\<key>\<x>\...: a run kept beside the current one (runs_*, trial*_runs, rejudge*, ...: anything but runs\), or in
// runs\ a walk's earlier attempt (<size>_<walk>_<word> beside <size>_<walk>; _sync is its own set, not an attempt)
bool EarlierRun(const std::vector<std::string>& p, const std::string& store)
{
    if (p.size() < 3 || !Ieq(p[0], "proof"))
        return false;
    if (!Ieq(p[2], "runs"))
        return true;
    if (p.size() < 4)
        return false;
    const std::string& w = p[3];
    const size_t u = w.rfind('_');
    if (u == std::string::npos || u == 0 || EndsI(w, "_sync"))
        return false;
    const DWORD a = GetFileAttributesA((store + "\\" + p[0] + "\\" + p[1] + "\\runs\\" + w.substr(0, u)).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && w.substr(0, u).find('x') != std::string::npos &&
           w.substr(0, u).find('_') != std::string::npos;
}
// The run folder a proof's folder belongs to: proof\<key>\<x>, or proof\<key>\runs\<attempt> ("" outside proof\)
std::string RunRoot(const std::vector<std::string>& p)
{
    if (p.size() < 3 || !Ieq(p[0], "proof"))
        return std::string();
    const size_t n = Ieq(p[2], "runs") ? 4 : 3;
    std::string s;
    for (size_t i = 0; i < n && i < p.size(); ++i)
        s += (i ? "\\" : "") + p[i];
    return s;
}
// Every folder's subtree (itself included): the last write of any file under it
std::map<std::string, u64> TreeNewest(const std::map<std::string, Folder>& folders)
{
    std::map<std::string, u64> t;
    for (const auto& kv : folders)
    {
        std::string rel = kv.first;
        for (;;)
        {
            u64& v = t[rel];
            v = std::max(v, kv.second.newestAny);
            if (rel.empty())
                break;
            const size_t b = rel.find_last_of('\\');
            rel = b == std::string::npos ? std::string() : rel.substr(0, b);
        }
    }
    return t;
}
// A folder written to in the last hour is in use (a walk capturing, a judge's rejudge folder, a proof running): the upkeep
// takes nothing from it but its packing waits ten minutes after the last write; a ".part" older than this is a crash's leftover
const u64 kInUseFt = 60ull * 60 * 10000000;
// What the cap may take: first a level 1 run's records (IsRunRecord: lists and tables flbench makes again, oldest run first),
// then frames a tool makes again on request - the proofs, the judges' check folders and sheets, the watcher's grabs. Never
// the references the bench reads (the engine's captures, the recorded states, the scenes, the kept looks, variants, pages,
// level 1's frames and reports, the store): over the cap with only those left, the upkeep says so and stops.
bool Disposable(const std::vector<std::string>& p)
{
    if (p.empty())
        return false;
    if (Ieq(p[0], "proof") || Ieq(p[0], "watch"))
        return true;
    for (const std::string& s : p)
        if (Ieq(s, "check") || Ieq(s, "sheets"))
            return true;
    return false;
}
double Gb(u64 b) { return static_cast<double>(b) / 1e9; }
u64 EnvNum(const char* name, u64 dflt)
{
    char v[32] = {};
    if (!GetEnvironmentVariableA(name, v, sizeof v))
        return dflt;
    char* end = nullptr;
    const unsigned long long n = strtoull(v, &end, 10);
    return end && end != v && *end == 0 ? n : dflt;
}
// FLBENCH_STORE_CAP_GB: the cap in GB (a fraction allowed; 0: no cap), else 100
double CapGb()
{
    char v[32] = {};
    if (!GetEnvironmentVariableA("FLBENCH_STORE_CAP_GB", v, sizeof v))
        return 100;
    char* end = nullptr;
    const double g = strtod(v, &end);
    return end && end != v && *end == 0 && g >= 0 ? g : 100;
}
struct Log
{
    std::string path;
    bool quiet = false;
    void operator()(const std::string& s) const
    {
        if (!quiet)
            fprintf(stderr, "flbench store: %s\n", s.c_str());
        if (FILE* f = fopen(path.c_str(), "ab"))
        {
            char t[32];
            const time_t now = time(nullptr);
            tm lt;
            localtime_s(&lt, &now);
            strftime(t, sizeof t, "%Y-%m-%d %H:%M:%S ", &lt);
            fputs(t, f), fputs(s.c_str(), f), fputs("\r\n", f), fclose(f);
        }
    }
};
// Removes files of a list (oldest first) until `need` bytes are freed (0: all of them); the bytes freed
u64 DropFiles(std::vector<Img>& files, u64 need)
{
    std::sort(files.begin(), files.end(), [](const Img& a, const Img& b) { return a.time < b.time; });
    u64 freed = 0;
    size_t kept = 0;
    for (size_t i = 0; i < files.size(); ++i)
    {
        if (need && freed >= need)
        {
            files[kept++] = files[i];
            continue;
        }
        if (DeleteFileA(files[i].path.c_str()))
            freed += files[i].size;
        else
            files[kept++] = files[i];
    }
    files.resize(kept);
    return freed;
}
// A folder's images
u64 Drop(Folder& f, u64 need)
{
    const u64 freed = DropFiles(f.imgs, need);
    f.bytes -= std::min(f.bytes, freed);
    return freed;
}
} // namespace

std::string StoreRoot()
{
    char p[MAX_PATH] = {};
    if (GetEnvironmentVariableA("FLBENCH_STORE", p, MAX_PATH) && p[0]) // (another store: the self-test's)
        return p;
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p; // <repo>\build\bench\flbench.exe
    for (int i = 0; i < 3 && s.find_last_of("\\/") != std::string::npos; ++i)
        s = s.substr(0, s.find_last_of("\\/"));
    return s + "\\research\\experience\\bench";
}

int PackFrames(const std::string& dir, u64 minAgeFt, double seconds, const std::function<void(const std::string&)>& say, u64* savedOut)
{
    std::map<std::string, Folder> folders;
    u64 total = 0;
    Walk(dir, "", folders, total);
    const u64 now = NowFt();
    const ULONGLONG t0 = GetTickCount64();
    int packed = 0, failed = 0;
    u64 before = 0, after = 0;
    bool late = false;
    for (auto& kv : folders)
    {
        // a folder still being written (a walk's capture lasts up to 25 minutes; its frame count is taken at its end) waits
        // until no file in it was written for minAge
        if (minAgeFt && now - std::min(now, kv.second.newestAny) < minAgeFt)
            continue;
        for (const Img& im : kv.second.imgs)
        {
            if (!EndsI(im.path, ".bmp") || now - im.time < minAgeFt)
                continue;
            if (seconds > 0 && (GetTickCount64() - t0) / 1000.0 > seconds)
            {
                late = true;
                break;
            }
            std::vector<u32> a, b;
            int w = 0, h = 0, w2 = 0, h2 = 0;
            const std::string png = im.path.substr(0, im.path.size() - 4) + ".png";
            if (IsFile(png)) // both: the newer one stands
            {
                WIN32_FILE_ATTRIBUTE_DATA d;
                if (GetFileAttributesExA(png.c_str(), GetFileExInfoStandard, &d) && Ft(d.ftLastWriteTime) >= im.time)
                {
                    DeleteFileA(im.path.c_str());
                    continue;
                }
            }
            if (!ReadBmpFile(im.path, a, w, h))
                continue; // (not a 32-bit BMP of ours: left as it is)
            // the PNG written beside, read back and compared before it takes the name and the BMP goes
            const std::string part = png + ".part";
            std::string why;
            if (!EncodeFrame(part, a.data(), w, h, why) || !DecodePng(part, b, w2, h2) || w2 != w || h2 != h || a != b ||
                !MoveFileExA(part.c_str(), png.c_str(), MOVEFILE_REPLACE_EXISTING) || !DeleteFileA(im.path.c_str()))
            {
                ++failed;
                DeleteFileA(part.c_str());
                say("NOT packed (" + (why.empty() ? std::string("the PNG did not read back the same") : why) + "): " + im.path);
                continue;
            }
            WIN32_FILE_ATTRIBUTE_DATA d;
            ++packed, before += im.size;
            if (GetFileAttributesExA(png.c_str(), GetFileExInfoStandard, &d))
                after += (static_cast<u64>(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
        }
        if (late)
            break;
    }
    if (packed || failed || late)
    {
        // (the folder joined as a string: in a 200-byte buffer a long path ended the process, sprintf_s's invalid-parameter
        // fast fail 0xC0000409, 27 Nov 2026)
        char gb[64];
        sprintf_s(gb, ": %.2f GB -> %.2f GB", Gb(before), Gb(after));
        say("packed " + std::to_string(packed) + " BMP frames as PNG under " + dir + gb + (failed ? " (some not packed: named above)" : "") +
            (late ? " (time budget spent: the rest next time)" : ""));
    }
    if (savedOut)
        *savedOut = before - std::min(before, after);
    return failed ? 1 : 0;
}

int StoreUpkeep(bool force, bool quiet)
{
    const std::string store = StoreRoot();
    if (GetFileAttributesA(store.c_str()) == INVALID_FILE_ATTRIBUTES)
        return 0;
    // at most once in ten minutes (the stamp's time), one process at a time (the lock); a busy lock is not an error
    const std::string stamp = store + "\\upkeep.stamp";
    WIN32_FILE_ATTRIBUTE_DATA sd;
    if (!force && GetFileAttributesExA(stamp.c_str(), GetFileExInfoStandard, &sd) && NowFt() - Ft(sd.ftLastWriteTime) < 10 * 60 * 10000000ull)
        return 0;
    HANDLE lock = CreateFileA((store + "\\upkeep.lock").c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (lock == INVALID_HANDLE_VALUE)
        return 0;
    if (HANDLE s = CreateFileA(stamp.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr); s != INVALID_HANDLE_VALUE)
        CloseHandle(s);
    Log log{store + "\\upkeep.log", quiet};
    const double capGb = CapGb();
    const u64 days = EnvNum("FLBENCH_PROOF_DAYS", 3);
    const u64 cap = static_cast<u64>(capGb * 1e9), now = NowFt();

    std::map<std::string, Folder> folders;
    u64 total = 0;
    Walk(store, "", folders, total);
    u64 freed = 0;
    const std::map<std::string, u64> tree = TreeNewest(folders);
    auto inUse = [&](const std::string& rel) {
        const auto it = tree.find(rel);
        return it != tree.end() && now - std::min(now, it->second) < kInUseFt;
    };
    // 0. a crash's half-written frames (".part", older than an hour)
    {
        size_t n = 0;
        u64 got = 0;
        for (auto& kv : folders)
            for (const Img& im : kv.second.parts)
                if (now - std::min(now, im.time) >= kInUseFt && DeleteFileA(im.path.c_str()))
                    ++n, got += im.size;
        if (n)
        {
            char s[120];
            sprintf_s(s, "removed %zu half-written frame(s) (.part, left by a crash): %.2f GB", n, Gb(got));
            log(s);
            freed += got;
        }
    }
    // 1. a re-run replaces the earlier frames: the kept runs beside a proof's current runs\ lose their pictures (their
    //    verdicts, plans, logs and judges' text stay), once nothing in that run was written for an hour (a rejudge folder
    //    whose judge still runs keeps them); 2. the proofs' frames expire after FLBENCH_PROOF_DAYS (default 3)
    for (auto& kv : folders)
    {
        Folder& f = kv.second;
        if (f.imgs.empty())
            continue;
        const std::vector<std::string> p = FsParts(f.rel);
        const char* why = nullptr;
        u64 got = 0;
        const size_t n = f.imgs.size();
        if (EarlierRun(p, store))
        {
            if (!inUse(RunRoot(p)))
                got = Drop(f, 0), why = "an earlier run of a proof (its text kept)";
        }
        else if (!p.empty() && Ieq(p[0], "proof") && days && f.newest + days * kFtDay < now)
            got = Drop(f, 0), why = "proof frames past their expiry";
        if (why && got)
        {
            char s[120];
            sprintf_s(s, ": %zu frames, %.2f GB", n - f.imgs.size(), Gb(got));
            log("removed " + f.rel + s + " (" + why + ")");
            freed += got;
        }
    }
    // 3. the cap (FLBENCH_STORE_CAP_GB, default 100) over the whole store: first the level 1 runs' records (the oldest run
    //    first: a pass keeps its reports), then the disposable folders' frames, the oldest folder first, until under it; never
    //    the newest proof (proof\<key> with the last write: the proof running or just judged) nor a run or folder in use
    if (cap && total - std::min(total, freed) > cap)
    {
        // (3a. records before any picture: the maintainer, 3 Dec 2026, "the cap stops eating pictures")
        std::vector<std::pair<std::string, Folder*>> runs; // (level1\<run>, a folder of it holding records)
        for (auto& kv : folders)
        {
            const std::vector<std::string> p = FsParts(kv.second.rel);
            if (kv.second.recs.empty() || p.size() < 2)
                continue;
            const std::string run = p[0] + "\\" + p[1];
            if (!inUse(run))
                runs.push_back({run, &kv.second});
        }
        auto runTime = [&](const std::string& run) {
            const auto it = tree.find(run);
            return it == tree.end() ? 0 : it->second;
        };
        std::sort(runs.begin(), runs.end(), [&](const std::pair<std::string, Folder*>& a, const std::pair<std::string, Folder*>& b) {
            const u64 ta = runTime(a.first), tb = runTime(b.first);
            return ta != tb ? ta < tb : a.first != b.first ? a.first < b.first : a.second->rel < b.second->rel;
        });
        for (auto& r : runs)
        {
            const u64 over = total - std::min(total, freed);
            if (over <= cap)
                break;
            Folder& f = *r.second;
            const size_t n = f.recs.size();
            const u64 got = DropFiles(f.recs, over - cap);
            if (!got)
                continue;
            f.recBytes -= std::min(f.recBytes, got);
            freed += got;
            char s[200];
            sprintf_s(s, ": %zu records, %.2f GB (over the cap of %g GB; records go before pictures)", n - f.recs.size(), Gb(got), capGb);
            log("removed " + f.rel + s);
        }
    }
    if (cap && total - std::min(total, freed) > cap)
    {
        std::string newestProof;
        u64 newestProofT = 0;
        for (const auto& kv : tree)
        {
            const std::vector<std::string> p = FsParts(kv.first);
            if (p.size() == 2 && Ieq(p[0], "proof") && kv.second >= newestProofT)
                newestProof = kv.first + "\\", newestProofT = kv.second;
        }
        std::vector<Folder*> order;
        for (auto& kv : folders)
        {
            const std::string relSlash = kv.second.rel + "\\";
            if (kv.second.imgs.empty() || !Disposable(FsParts(kv.second.rel)) || inUse(kv.second.rel) ||
                (!newestProof.empty() && _strnicmp(relSlash.c_str(), newestProof.c_str(), newestProof.size()) == 0))
                continue;
            order.push_back(&kv.second);
        }
        std::sort(order.begin(), order.end(), [](const Folder* a, const Folder* b) { return a->newest < b->newest; });
        for (Folder* f : order)
        {
            const u64 over = total - std::min(total, freed);
            if (over <= cap)
                break;
            const size_t n = f->imgs.size();
            const u64 got = Drop(*f, over - cap);
            if (!got)
                continue;
            freed += got;
            char s[160];
            sprintf_s(s, ": %zu frames, %.2f GB (over the cap of %g GB)", n - f->imgs.size(), Gb(got), capGb);
            log("removed " + f->rel + s);
        }
        if (total - std::min(total, freed) > cap)
        {
            char s[240];
            sprintf_s(s, "STILL OVER the cap: %.1f GB of %g GB, the rest references the bench reads (not removed: the engine's "
                         "captures, the recorded states, ...), the newest proof or folders in use; FLBENCH_STORE_CAP_GB raises the cap",
                      Gb(total - std::min(total, freed)), capGb);
            log(s);
        }
    }
    // 4. the frames older tools and the game's capture wrote as BMP: packed as PNG (read back and compared first), within a
    //    time budget per upkeep (FLBENCH_PACK_SECONDS, default 20; `flbench store pack` packs a folder whole)
    //    (0: no limit)
    PackFrames(store, 10 * 60 * 10000000ull, static_cast<double>(EnvNum("FLBENCH_PACK_SECONDS", 20)), log, nullptr);
    CloseHandle(lock);
    return 0;
}

namespace
{
bool SlimRead(const std::string& path, std::string& out)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f)
        return false;
    char b[65536];
    size_t n;
    out.clear();
    while ((n = fread(b, 1, sizeof b, f)) > 0)
        out.append(b, n);
    fclose(f);
    return true;
}
struct Slim
{
    bool dry = false;
    u64 now = 0;
    size_t lists = 0, listsKept = 0, tables = 0, tablesKept = 0, runsBusy = 0;
    u64 listBytes = 0, tableBytes = 0;
};
u64 FileTime(const std::string& path, u64* size = nullptr)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d))
        return 0;
    if (size)
        *size = (static_cast<u64>(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
    return Ft(d.ftLastWriteTime);
}
bool SlimGone(const Slim& s, const std::string& path) { return s.dry || DeleteFileA(path.c_str()); }
// One folder of a level 1 run: its lists of the records level1.txt calls equal bit for bit, its tables when space.txt's
// summary is a pass (states, 0 findings, 0 records failed); a report not read, or written in the last ten minutes, keeps all
void SlimFolder(Slim& s, const std::string& dir)
{
    const u64 busy = 10 * 60 * 10000000ull;
    std::string text;
    const std::string l1 = dir + "\\level1.txt";
    if (SlimRead(l1, text))
    {
        if (s.now - std::min(s.now, FileTime(l1)) < busy)
            ++s.runsBusy;
        else
        {
            std::vector<std::string> equal;
            size_t a = 0;
            while (a < text.size())
            {
                size_t b = text.find('\n', a);
                if (b == std::string::npos)
                    b = text.size();
                std::string line = text.substr(a, b - a);
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                const std::string tail = ".flstate.json (bit for bit)";
                if (line.rfind("EQUAL ", 0) == 0 && EndsI(line, tail.c_str()) && line.size() > 6 + tail.size())
                    equal.push_back(line.substr(6, line.size() - 6 - tail.size()));
                a = b + 1;
            }
            std::sort(equal.begin(), equal.end());
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((dir + "\\*.bench.fldl.json").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE)
            {
                do
                {
                    const std::string n = fd.cFileName, stem = n.substr(0, n.size() - 16);
                    const u64 size = (static_cast<u64>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
                    if (std::binary_search(equal.begin(), equal.end(), stem) && SlimGone(s, dir + "\\" + n))
                        ++s.lists, s.listBytes += size;
                    else
                        ++s.listsKept;
                } while (FindNextFileA(h, &fd));
                FindClose(h);
            }
        }
    }
    const std::string sp = dir + "\\space.txt";
    if (SlimRead(sp, text))
    {
        if (s.now - std::min(s.now, FileTime(sp)) < busy)
            ++s.runsBusy;
        else
        {
            // the summary, space_check.py's last line: "space_check: <n> states, <k> findings, ..., <f> records failed"
            const size_t at = text.rfind("space_check: ");
            const std::string sum = at == std::string::npos ? std::string() : text.substr(at, text.find('\n', at) - at);
            unsigned states = 0, findings = 1, failed = 1;
            const size_t rf = sum.rfind(" records failed");
            const size_t c = rf == std::string::npos ? std::string::npos : sum.rfind(", ", rf);
            const bool pass = sscanf_s(sum.c_str(), "space_check: %u states, %u findings,", &states, &findings) == 2 &&
                              c != std::string::npos && sscanf_s(sum.c_str() + c + 2, "%u records failed", &failed) == 1 &&
                              states > 0 && findings == 0 && failed == 0 && sum.find("cannot judge") == std::string::npos;
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((dir + "\\space_*.tsv").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE)
            {
                do
                {
                    const u64 size = (static_cast<u64>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
                    if (pass && SlimGone(s, dir + "\\" + fd.cFileName))
                        ++s.tables, s.tableBytes += size;
                    else
                        ++s.tablesKept;
                } while (FindNextFileA(h, &fd));
                FindClose(h);
            }
        }
    }
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
            strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, ".."))
            SlimFolder(s, dir + "\\" + fd.cFileName);
    while (FindNextFileA(h, &fd));
    FindClose(h);
}
} // namespace

// flbench store slim <folder> [--apply]: level 1 runs written before STORESLIM (3 Dec 2026) made as light as a run is now - the
// lists of the records their level1.txt calls equal bit for bit and the tables of a passing space check, every report kept
// (bench_level1.ps1's -KeepLists / -KeepSpace keep them in a new run); without --apply it only says what it would remove
int StoreSlim(const std::string& dir, bool dry)
{
    if (GetFileAttributesA(dir.c_str()) == INVALID_FILE_ATTRIBUTES)
        return fprintf(stderr, "flbench store slim: no folder %s\n", dir.c_str()), 1;
    Slim s;
    s.dry = dry, s.now = NowFt();
    SlimFolder(s, dir);
    const char* verb = dry ? "to remove" : "removed";
    printf("flbench store slim%s: %s: %zu lists %s (%.2f GB, equal bit for bit), %zu kept; %zu space tables %s (%.2f GB, "
           "a passing check), %zu kept; %zu reports written in the last ten minutes left whole\n",
           dry ? " (no --apply: nothing removed)" : " --apply", dir.c_str(), s.lists, verb, Gb(s.listBytes), s.listsKept,
           s.tables, verb, Gb(s.tableBytes), s.tablesKept, s.runsBusy);
    return 0;
}

// flbench store [upkeep | pack <folder> | size | slim <folder> [--apply]]
int StoreMain(int argc, char** argv)
{
    const std::string verb = argc >= 3 ? argv[2] : "upkeep";
    if (verb == "upkeep")
        return StoreUpkeep(true, false);
    if (verb == "slim" && (argc == 4 || (argc == 5 && !strcmp(argv[4], "--apply"))))
        return StoreSlim(argv[3], argc == 4);
    if (verb == "pack" && argc >= 4)
    {
        const std::string dir = argv[3];
        return PackFrames(dir, 0, 0.0, [](const std::string& s) { fprintf(stderr, "flbench store: %s\n", s.c_str()); }, nullptr);
    }
    if (verb == "size")
    {
        std::map<std::string, Folder> folders;
        u64 total = 0, imgs = 0, disposable = 0, recs = 0;
        Walk(StoreRoot(), "", folders, total);
        for (auto& kv : folders)
        {
            imgs += kv.second.bytes, recs += kv.second.recBytes;
            if (Disposable(FsParts(kv.second.rel)))
                disposable += kv.second.bytes;
        }
        printf("%s: %.2f GB, frames %.2f GB (%.2f GB the cap may remove), level 1 runs' records %.2f GB (the cap removes them first); "
               "cap %g GB, proof frames expire after %llu days\n",
               StoreRoot().c_str(), Gb(total), Gb(imgs), Gb(disposable), Gb(recs), CapGb(),
               static_cast<unsigned long long>(EnvNum("FLBENCH_PROOF_DAYS", 3)));
        return 0;
    }
    if (verb == "roundtrip" && argc >= 4) // a frame read (BMP or PNG), written as PNG beside it, read back and compared
    {
        std::vector<u32> a, b;
        int w = 0, h = 0, w2 = 0, h2 = 0;
        if (!ReadFrame(argv[3], a, w, h))
            return fprintf(stderr, "flbench store roundtrip: cannot read %s\n", argv[3]), 1;
        const std::string out = argc >= 5 ? argv[4] : std::string(argv[3]) + ".roundtrip.png";
        std::string written;
        const ULONGLONG t0 = GetTickCount64();
        if (!WriteFrame(out, a.data(), w, h, &written))
            return 1;
        const ULONGLONG t1 = GetTickCount64();
        if (!ReadFrame(written, b, w2, h2))
            return fprintf(stderr, "flbench store roundtrip: cannot read back %s\n", written.c_str()), 1;
        const bool same = w == w2 && h == h2 && a == b;
        WIN32_FILE_ATTRIBUTE_DATA d = {};
        GetFileAttributesExA(written.c_str(), GetFileExInfoStandard, &d);
        printf("%s %dx%d: %s, %lu bytes as PNG (%zu raw), written in %llu ms, read back in %llu ms\n", same ? "SAME" : "DIFFERENT", w, h,
               written.c_str(), d.nFileSizeLow, a.size() * 4, t1 - t0, GetTickCount64() - t1);
        return same ? 0 : 4;
    }
    fprintf(stderr, "usage: flbench store [upkeep | size | pack <folder> | slim <folder> [--apply] | roundtrip <frame> [<out.png>]]\n");
    return 1;
}
} // namespace classic
