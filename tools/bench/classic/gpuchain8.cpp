// The renderer chains' real Direct3D 8 device for the bench's proofs on the card (`flbench classic grabgpu | lumgpu |
// headgpu`; TEST-ONLY: nothing a player runs): the device as rp8.dll makes it (drawer8.cpp's chains, windowed on the private
// desktop's hidden window), its read-back, two pictures' difference, the report file and the machine's load.
#include <algorithm>
#include <cstdarg>
#include <string>
#include <vector>

#include "../../../core/game/render_state.cpp" // (the state keeping the passes under test use)

namespace classic
{
namespace gpuchain
{
enum : int
{
    Dv_Reset = 14, Dv_GetBackBuffer = 16, Dv_CreateTexture = 20, Dv_CreateImageSurface = 27, Dv_CopyRects = 28, Dv_BeginScene = 34,
    Dv_EndScene = 35, Dv_Clear = 36, Dv_SetViewport = 40, Dv_SetRenderState = 50, Dv_SetTexture = 61, Dv_SetTextureStageState = 63,
    Dv_SetVertexShader = 76, Dv_SetPixelShader = 88, Tx_LockRect = 16, Tx_UnlockRect = 17, Sf_LockRect = 9, Sf_UnlockRect = 10,
};

struct Report
{
    FILE* f = nullptr;
    void Line(const char* fmt, ...)
    {
        char b[4096];
        va_list a;
        va_start(a, fmt);
        vsnprintf(b, sizeof b, fmt, a);
        va_end(a);
        printf("%s\n", b);
        if (f)
            fprintf(f, "%s\n", b), fflush(f);
    }
};

// ---- the device (windowed, COPY, X8R8G8B8, the chain's vertex processing)
struct Device
{
    void* d3d = nullptr;
    void* dev = nullptr;
    PresentParams8 pp = {};
    std::string ident, error;
    void* bb = nullptr;
    void* sys = nullptr;
    void* one = nullptr; // a 1x1 read-back: the GPU's frame finished (Direct3D 8 has no queries)
    ~Device() { Rel8(one), Rel8(sys), Rel8(bb), Rel8(dev), Rel8(d3d); }
    bool Surfaces()
    {
        Rel8(one), Rel8(sys), Rel8(bb);
        return SUCCEEDED(V8<HRESULT>(dev, Dv_GetBackBuffer, 0u, 0ul, &bb)) && bb &&
               SUCCEEDED(V8<HRESULT>(dev, Dv_CreateImageSurface, pp.w, pp.h, 22ul, &sys)) && sys &&
               SUCCEEDED(V8<HRESULT>(dev, Dv_CreateImageSurface, 1u, 1u, 22ul, &one)) && one;
    }
    HRESULT Reset()
    {
        Rel8(one), Rel8(sys), Rel8(bb);
        const HRESULT hr = V8<HRESULT>(dev, Dv_Reset, static_cast<void*>(&pp));
        if (SUCCEEDED(hr))
            Surfaces();
        return hr;
    }
    bool Read(std::vector<u32>& px)
    {
        Locked8 lr = {};
        if (!sys || FAILED(V8<HRESULT>(dev, Dv_CopyRects, bb, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr))) ||
            FAILED(V8<HRESULT>(sys, Sf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10ul /* READONLY */)))
            return false;
        px.resize(static_cast<size_t>(pp.w) * pp.h);
        for (UINT y = 0; y < pp.h; ++y)
            memcpy(&px[static_cast<size_t>(y) * pp.w], static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch, pp.w * 4);
        V8<HRESULT>(sys, Sf_UnlockRect);
        return true;
    }
    void Sync()
    {
        const RECT r = {0, 0, 1, 1};
        const POINT at = {0, 0};
        Locked8 lr = {};
        if (one && SUCCEEDED(V8<HRESULT>(dev, Dv_CopyRects, bb, &r, 1u, one, &at)) &&
            SUCCEEDED(V8<HRESULT>(one, Sf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10ul)))
            V8<HRESULT>(one, Sf_UnlockRect);
    }
};
bool Open(const Chain& chain, UINT w, UINT h, Device& d)
{
    if (!nofocus::EnterPrivateDesktop(d.error))
        return false;
    SetDllDirectoryA(chain.dir.c_str());
    const std::string path = chain.dir + "\\d3d8.dll";
    HMODULE lib = chain.dir.empty() ? LoadLibraryA("d3d8.dll") : LoadLibraryExA(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    auto create = lib ? reinterpret_cast<void*(WINAPI*)(UINT)>(GetProcAddress(lib, "Direct3DCreate8")) : nullptr;
    d.d3d = create ? create(220) : nullptr;
    if (!d.d3d)
        return d.error = "no Direct3D 8 from " + (chain.dir.empty() ? std::string("the system's d3d8.dll") : path), false;
    char ident[1024 + 8 + 16 + 16 + 4 + 64] = {};
    V8<HRESULT>(d.d3d, D8_GetAdapterIdentifier, 0u, 0ul, static_cast<void*>(ident));
    char module[MAX_PATH] = {};
    if (lib)
        GetModuleFileNameA(lib, module, MAX_PATH);
    d.ident = std::string(ident + 512) + " (driver " + ident + "); d3d8 = " + module;
    d.pp.w = w, d.pp.h = h, d.pp.format = 22 /* X8R8G8B8 */, d.pp.count = 1, d.pp.swap = 3 /* COPY */;
    d.pp.window = HiddenWindow8(), d.pp.windowed = TRUE, d.pp.autoDepth = TRUE;
    HRESULT hr = E_FAIL;
    for (DWORD depth : {chain.depthFormat, 77ul, 75ul, 80ul})
    {
        if (!depth)
            continue;
        d.pp.depthFormat = depth;
        hr = V8<HRESULT>(d.d3d, D8_CreateDevice, 0u, 1ul, d.pp.window, chain.behaviour, &d.pp, &d.dev);
        if (SUCCEEDED(hr) && d.dev)
            break;
    }
    if (!d.dev)
    {
        char b[80];
        sprintf_s(b, "CreateDevice refused (0x%08lX)", static_cast<unsigned long>(hr));
        return d.error = b, false;
    }
    return d.Surfaces() ? true : (d.error = "no back buffer / system-memory surface", false);
}

// the machine's load (gpuprobe8.cpp's): other processes' busy cores over a block
struct Load
{
    ULONGLONG idle = 0, kernel = 0, user = 0, self = 0, wall = 0;
    static ULONGLONG U(const FILETIME& f) { return (static_cast<ULONGLONG>(f.dwHighDateTime) << 32) | f.dwLowDateTime; }
    static Load Now()
    {
        Load l;
        FILETIME i, k, u, c, e, pk, pu, w;
        GetSystemTimes(&i, &k, &u);
        GetProcessTimes(GetCurrentProcess(), &c, &e, &pk, &pu);
        GetSystemTimeAsFileTime(&w);
        l.idle = U(i), l.kernel = U(k), l.user = U(u), l.self = U(pk) + U(pu), l.wall = U(w);
        return l;
    }
};
double OtherCores(const Load& a, const Load& b)
{
    const double wall = static_cast<double>(b.wall - a.wall);
    if (wall <= 0)
        return -1;
    const double busy = static_cast<double>((b.kernel - a.kernel) + (b.user - a.user) - (b.idle - a.idle));
    return (busy - static_cast<double>(b.self - a.self)) / wall;
}

// two pictures' difference: the highest channel level apart, the pixels apart at all and over `tol`
struct Apart
{
    int max = 0;
    size_t over0 = 0, overTol = 0;
};
Apart Compare(const std::vector<u32>& a, const std::vector<u32>& b, int tol)
{
    Apart r;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
    {
        int m = 0;
        for (int ch = 0; ch < 24; ch += 8)
            m = (std::max)(m, abs(static_cast<int>((a[i] >> ch) & 255) - static_cast<int>((b[i] >> ch) & 255)));
        r.max = (std::max)(r.max, m), r.over0 += m > 0, r.overTol += m > tol;
    }
    return r;
}
} // namespace gpuchain
} // namespace classic
