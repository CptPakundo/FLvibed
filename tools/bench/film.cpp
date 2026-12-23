// Frames piped into ffmpeg: film.h. Compiled inside situation.cpp (bench.cpp): a bench-only file.
#include "film.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>

namespace benchfilm
{
namespace
{
// a program started without a window, its input and its errors from and to these; null: not started
HANDLE Run(std::string line, HANDLE in, HANDLE err)
{
    STARTUPINFOA si = {};
    si.cb = sizeof si, si.dwFlags = STARTF_USESTDHANDLES, si.hStdInput = in, si.hStdError = err, si.hStdOutput = err;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(nullptr, &line[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return nullptr;
    CloseHandle(pi.hThread);
    return pi.hProcess;
}
DWORD Ended(HANDLE proc)
{
    WaitForSingleObject(proc, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(proc, &code);
    CloseHandle(proc);
    return code;
}
// a file a child may write to (or NUL)
HANDLE ForChild(const std::string& file)
{
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    const HANDLE f = CreateFileA(file.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &sa,
                                 file == "NUL" ? OPEN_EXISTING : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    return f == INVALID_HANDLE_VALUE ? nullptr : f;
}
// the encoders in their order; the last takes every size on every PC
struct Coder
{
    const char *name, *how;
};
constexpr Coder kCoders[] = {{"hevc_nvenc", "-preset p5 -rc vbr -cq 21 -b:v 0 -tag:v hvc1"},
                             {"h264_nvenc", "-preset p5 -rc vbr -cq 19 -b:v 0"},
                             {"libx264", "-preset veryfast -crf 18"}};
constexpr int kLast = static_cast<int>(sizeof kCoders / sizeof kCoders[0]) - 1;
// the first that takes this size here and now (no NVIDIA card, a size under its least or over its most: the next), tried on one
// black picture, once a size
const Coder& CoderFor(const std::string& exe, int w, int h)
{
    static std::mutex m;
    static std::map<std::pair<int, int>, int> known;
    std::lock_guard<std::mutex> l(m);
    const auto at = known.find({w, h});
    if (at != known.end())
        return kCoders[at->second];
    const HANDLE nul = ForChild("NUL");
    int i = 0;
    for (; i < kLast; ++i)
    {
        char line[MAX_PATH + 200];
        sprintf_s(line, "\"%s\" -nostdin -loglevel quiet -f lavfi -i color=s=%dx%d:r=%d -frames:v 1 -pix_fmt yuv420p -c:v %s -f null -", exe.c_str(), w, h, kRate,
                  kCoders[i].name);
        const HANDLE p = Run(line, nul, nul);
        if (p && Ended(p) == 0)
            break;
    }
    if (nul)
        CloseHandle(nul);
    return kCoders[known[{w, h}] = i];
}
int Even(int v) { return v + (v & 1); }
} // namespace

Film::Film() = default;
Film::~Film()
{
    std::string why;
    if (proc)
        Close(why);
}
bool Film::On() const { return !mp4.empty(); }
const std::string& Film::Said() const { return said; }

bool Film::Open(const std::string& file, int ow, int oh, std::string& why)
{
    if (On())
        return why = "a film is open already: " + mp4, false;
    if (file.size() < 5 || _stricmp(file.c_str() + file.size() - 4, ".mp4") != 0)
        return why = "a film is an .mp4 file, not '" + file + "'", false;
    char found[MAX_PATH] = {};
    if (!SearchPathA(nullptr, "ffmpeg.exe", nullptr, MAX_PATH, found, nullptr))
        return why = "ffmpeg.exe is not on PATH: no film", false;
    std::error_code ec;
    const std::filesystem::path dir = std::filesystem::path(file).parent_path();
    if (!dir.empty())
        std::filesystem::create_directories(dir, ec);
    if (ec)
        return why = "no folder " + dir.string(), false;
    mp4 = file, exe = found, outW = ow, outH = oh, w = h = 0, count = 0, said.clear(), last.clear();
    return true;
}

// (a frame's place is the film's picture shown at that moment; 1e-3: a moment a rounding under its picture's is that picture's)
bool Film::Due(double t) const { return On() && (!proc || std::floor((t - t0) * kRate + 1e-3) >= static_cast<double>(count)); }

bool Film::Start(int fw, int fh, std::string& why)
{
    const int sw = Even(outW > 0 ? outW : fw), sh = Even(outH > 0 ? outH : fh); // (4:2:0 takes even sizes)
    const Coder& c = CoderFor(exe, sw, sh);
    coder = c.name;
    const bool scaled = outW > 0 && outH > 0 && (outW != fw || outH != fh);
    char fit[160];
    if (scaled)
        sprintf_s(fit, "scale=%d:%d:flags=lanczos:out_color_matrix=bt709", sw, sh);
    else
        sprintf_s(fit, "pad=%d:%d,scale=out_color_matrix=bt709", sw, sh);
    std::ostringstream o;
    o << "\"" << exe << "\" -y -loglevel error -f rawvideo -pixel_format bgr0 -video_size " << fw << "x" << fh << " -framerate " << kRate << " -i - -an -vf \"" << fit
      << ",format=yuv420p\" -c:v " << c.name << " " << c.how
      << " -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv -movflags +faststart \"" << mp4 << "\"";
    HANDLE in = nullptr;
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, FALSE};
    if (!CreatePipe(&in, &pipe, &sa, 16u << 20))
        return why = "no pipe to ffmpeg", false;
    const HANDLE err = ForChild(mp4 + ".log");
    SetHandleInformation(in, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT); // (its own end alone: ours held by a child would keep the film open)
    proc = Run(o.str(), in, err);
    CloseHandle(in);
    if (err)
        CloseHandle(err);
    if (!proc)
        return CloseHandle(pipe), pipe = nullptr, why = "ffmpeg did not start: " + o.str(), false;
    w = fw, h = fh;
    return true;
}

bool Film::Write(std::string& why)
{
    const char* p = reinterpret_cast<const char*>(last.data());
    for (size_t left = last.size() * 4; left > 0;)
    {
        DWORD wrote = 0;
        if (!WriteFile(pipe, p, static_cast<DWORD>(left < (4u << 20) ? left : (4u << 20)), &wrote, nullptr) || !wrote)
        {
            std::string no;
            Close(no); // (it ended: its own words)
            return why = no.empty() ? "ffmpeg took no more pictures" : no, false;
        }
        p += wrote, left -= wrote;
    }
    ++count;
    return true;
}

bool Film::Add(double t, const uint32_t* px, int fw, int fh, std::string& why)
{
    if (!On())
        return why = "no film is open", false;
    if (!proc)
    {
        if (!Start(fw, fh, why))
            return mp4.clear(), false;
        t0 = t;
    }
    else if (fw != w || fh != h)
        return why = "the film's frames are " + std::to_string(w) + "x" + std::to_string(h) + ", this one is " + std::to_string(fw) + "x" + std::to_string(fh), false;
    for (const long long at = static_cast<long long>(std::floor((t - t0) * kRate + 1e-3)); count < at;)
        if (!Write(why))
            return false;
    last.assign(px, px + static_cast<size_t>(fw) * fh);
    return Write(why);
}

bool Film::Close(std::string& why)
{
    if (!On())
        return why = "no film is open", false;
    const std::string file = mp4, log = mp4 + ".log";
    mp4.clear();
    std::vector<uint32_t>().swap(last);
    if (!proc)
        return why = file + ": no frame came, no film", false;
    CloseHandle(pipe), pipe = nullptr;
    const DWORD code = Ended(proc);
    proc = nullptr;
    std::ostringstream words;
    words << std::ifstream(log, std::ios::binary).rdbuf();
    DeleteFileA(log.c_str());
    std::error_code ec;
    const auto bytes = std::filesystem::file_size(file, ec);
    if (code != 0 || ec || !bytes)
        return why = file + ": ffmpeg failed (exit " + std::to_string(code) + "): " + words.str().substr(0, 600), false;
    char b[200];
    sprintf_s(b, ": %lld pictures, %.1f s, %dx%d, %s, %.1f MB", count, count / static_cast<double>(kRate), Even(outW > 0 ? outW : w), Even(outH > 0 ? outH : h), coder.c_str(),
              static_cast<double>(bytes) / 1e6);
    said = file + b;
    return true;
}
} // namespace benchfilm
