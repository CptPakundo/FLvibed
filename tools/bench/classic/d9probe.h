// d9probe.h - TEST-ONLY (audit 326_ "HD DARKENING"): the Direct3D 9 device under a Direct3D 8 device that d3d8to9 made (HD
// Edition's dxwrapper), found and read without a reference taken, so that the game's capture (tools\test\mptest\flmptest_classicref.h)
// and the bench's chain drawer (drawer8.cpp) write the same lines and the two can be compared: the Direct3D 9 states the d3d8
// log cannot hold (sRGB, the adaptive-tessellation slots NVIDIA's transparency supersampling rides on, scissor, the sampler
// states as the card gets them), the device's creation flags, its render target and depth surface, its present parameters.
// Header-only, no d3d9.h (the vtable slots of d3d9.h's declaration order, named below); every read under SEH.
// Never in a player install.
#pragma once
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace d9probe
{
// IDirect3DDevice9 slots (d3d9.h order): GetCreationParameters 9, GetSwapChain 14, GetRenderTarget 38, GetDepthStencilSurface 40,
// GetRenderState 58, GetTextureStageState 66, GetSamplerState 68; IDirect3DSwapChain9 GetPresentParameters 9;
// IDirect3DSurface9 GetDesc 12. 119 methods (IDirect3DDevice9Ex: 134)
enum : int
{
    D9_GetCreationParameters = 9, D9_GetSwapChain = 14, D9_GetRenderTarget = 38, D9_GetDepthStencilSurface = 40,
    D9_SetRenderState = 57, D9_GetRenderState = 58, D9_GetTextureStageState = 66, D9_GetSamplerState = 68, D9_Methods = 119,
    SC_GetPresentParameters = 9, S9_GetDesc = 12,
};
template <typename R, typename... A> R Call(void* obj, int slot, A... a)
{
    using F = R(__stdcall*)(void*, A...);
    return reinterpret_cast<F>((*static_cast<void***>(obj))[slot])(obj, a...);
}

inline bool Executable(const void* p)
{
    MEMORY_BASIC_INFORMATION mi = {};
    if (!p || !VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT)
        return false;
    return (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}
inline std::string ModuleOf(const void* p)
{
    HMODULE m = nullptr;
    char name[MAX_PATH] = "?";
    if (p && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                static_cast<LPCSTR>(p), &m) && m)
        GetModuleFileNameA(m, name, sizeof name);
    return name;
}
// How many leading slots of the vtable at vt point at executable code (a vtable ends where the next one's RTTI locator, a
// data pointer, begins)
inline int CodeSlots(void* const* vt, int most)
{
    int n = 0;
    __try
    {
        while (n < most && Executable(vt[n]))
            ++n;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return n;
}
// The object one level below `obj`: the first pointer in its first 0x400 bytes to an object of another vtable that has at least
// IDirect3DDevice9's 119 methods (an IDirect3D9 has 17 or 20, a surface or texture fewer, the d3d8 device 97)
inline void* Below(void* obj, unsigned& at)
{
    __try
    {
        void* const own = *static_cast<void**>(obj);
        for (at = 4; at < 0x400; at += 4)
        {
            void* p = *reinterpret_cast<void**>(static_cast<BYTE*>(obj) + at);
            if (!p || (reinterpret_cast<uintptr_t>(p) & 3) || p == obj)
                continue;
            MEMORY_BASIC_INFORMATION mi = {};
            if (!VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
                continue;
            void* vt = *static_cast<void**>(p);
            if (!vt || vt == own || (reinterpret_cast<uintptr_t>(vt) & 3))
                continue;
            if (CodeSlots(static_cast<void* const*>(vt), D9_Methods) >= D9_Methods)
                return p;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return nullptr;
}
// The chain under a d3d8 device: each level's object, vtable module and offset; the last one is read (the one nearest the card)
struct Found
{
    void* device = nullptr;
    std::string path;
};
inline DWORD ReadOne(void* d9, int kind, DWORD id);
// Down the chain while each level's vtable lies in a loaded module (below ReShade's proxy lies an object of no module: the
// walk stops there); the device read is the deepest level that answers GetRenderState(ZENABLE) without a fault. Measured in
// the bench through HD Edition 0.7.1's chain: d3d8to9's device (dxwrapper.dll) -> +0xC dxwrapper's d3d9 device -> +0x8 the
// device of the folder's d3d9.dll (ReShade), which hands every call to the system's
inline Found Find(void* dev8)
{
    Found f;
    f.path = "d3d8 " + ModuleOf(*static_cast<void**>(dev8));
    std::vector<void*> levels;
    void* cur = dev8;
    for (int depth = 0; depth < 4; ++depth)
    {
        unsigned at = 0;
        void* next = Below(cur, at);
        if (!next)
            break;
        const std::string mod = ModuleOf(*static_cast<void**>(next));
        char b[48];
        sprintf_s(b, " -> +0x%X %p ", at, next);
        f.path += b + mod;
        if (mod == "?")
            break;
        levels.push_back(cur = next);
    }
    for (size_t i = levels.size(); i-- > 0;)
        if (ReadOne(levels[i], 0, 7) < 0xFFFFFFFEul)
        {
            f.device = levels[i];
            f.path += "; read at level " + std::to_string(i + 1);
            break;
        }
    return f;
}

// The Direct3D 9 render states (every one d3d9.h names but DEBUGMONITORTOKEN), the sampler states of samplers 0 and 1, the
// texture stage states of stage 0 that d3d9 adds or keeps
inline const std::vector<int>& RenderStates()
{
    static const std::vector<int> v = [] {
        std::vector<int> r = {7, 8, 9, 14, 15, 16, 19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 34, 35, 36, 37, 38, 48, 52, 53, 54, 55,
                              56, 57, 58, 59, 60, 136, 137, 139, 140, 141, 142, 143, 145, 146, 147, 148, 151, 152, 154, 155, 156,
                              157, 158, 159, 160, 161, 162, 163, 166, 167, 168, 170, 171, 172, 173, 174, 175, 176, 178, 179, 180,
                              181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 206, 207, 208, 209};
        for (int w = 128; w <= 135; ++w)
            r.push_back(w);
        for (int w = 198; w <= 205; ++w)
            r.push_back(w);
        return r;
    }();
    return v;
}
// One snapshot: "rs<id>", "s<sampler>.<type>", "t0.<type>" -> value (0xFFFFFFFF with ok = false where the call failed)
struct State
{
    std::vector<std::pair<std::string, DWORD>> v;
};
constexpr DWORD kStage0[] = {1, 2, 3, 4, 5, 6, 11, 22, 23, 24, 26, 27, 28, 32};
// kind 0 a render state, 1 / 2 sampler 0 / 1, 3 stage 0 (SEH only: no C++ object in this frame)
inline DWORD ReadOne(void* d9, int kind, DWORD id)
{
    DWORD val = 0;
    __try
    {
        const HRESULT hr = kind == 0   ? Call<HRESULT>(d9, D9_GetRenderState, id, &val)
                           : kind < 3 ? Call<HRESULT>(d9, D9_GetSamplerState, static_cast<DWORD>(kind - 1), id, &val)
                                      : Call<HRESULT>(d9, D9_GetTextureStageState, 0ul, id, &val);
        return SUCCEEDED(hr) ? val : 0xFFFFFFFFul;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0xFFFFFFFEul;
    }
}
inline State Read(void* d9)
{
    State s;
    char k[16];
    for (int r : RenderStates())
        sprintf_s(k, "rs%d", r), s.v.push_back({k, ReadOne(d9, 0, static_cast<DWORD>(r))});
    for (int smp = 0; smp < 2; ++smp)
        for (DWORD t = 1; t <= 13; ++t)
            sprintf_s(k, "s%d.%lu", smp, t), s.v.push_back({k, ReadOne(d9, 1 + smp, t)});
    for (DWORD t : kStage0)
        sprintf_s(k, "t0.%lu", t), s.v.push_back({k, ReadOne(d9, 3, t)});
    return s;
}
// `d9 <where> k=v ...`: every state on the first call (prev empty), then only those that changed since prev
inline void WriteStates(FILE* f, const char* where, const State& now, State& prev)
{
    fprintf(f, "d9 %s", where);
    for (size_t i = 0; i < now.v.size(); ++i)
        if (prev.v.size() != now.v.size() || prev.v[i].second != now.v[i].second)
            fprintf(f, " %s=%lX", now.v[i].first.c_str(), now.v[i].second);
    fprintf(f, "\n");
    prev = now;
}
// `d9dev`: the creation parameters, the render target's and depth surface's descriptions, the present parameters (each
// reference taken here given back at once; on the Direct3D 9 device, never on the d3d8 one: flmptest_classicref.h FindDevice)
inline void WriteDevice(FILE* f, void* d9)
{
    __try
    {
        struct
        {
            UINT adapter;
            DWORD type;
            HWND focus;
            DWORD flags;
        } cp = {};
        Call<HRESULT>(d9, D9_GetCreationParameters, static_cast<void*>(&cp));
        fprintf(f, "d9dev create adapter=%u type=%lu flags=0x%lX", cp.adapter, cp.type, cp.flags);
        for (int which = 0; which < 2; ++which)
        {
            void* surf = nullptr;
            const HRESULT hr = which ? Call<HRESULT>(d9, D9_GetDepthStencilSurface, &surf)
                                     : Call<HRESULT>(d9, D9_GetRenderTarget, 0ul, &surf);
            if (SUCCEEDED(hr) && surf)
            {
                DWORD d[8] = {}; // Format, Type, Usage, Pool, MultiSampleType, MultiSampleQuality, Width, Height
                Call<HRESULT>(surf, S9_GetDesc, static_cast<void*>(d));
                fprintf(f, " %s=fmt%lu,usage0x%lX,pool%lu,ms%lu,q%lu,%lux%lu", which ? "depth" : "target", d[0], d[2], d[3], d[4],
                        d[5], d[6], d[7]);
                Call<ULONG>(surf, 2);
            }
        }
        void* sc = nullptr;
        if (SUCCEEDED(Call<HRESULT>(d9, D9_GetSwapChain, 0ul, &sc)) && sc)
        {
            DWORD pp[14] = {}; // D3DPRESENT_PARAMETERS: w, h, format, count, ms type, ms quality, swap, window, windowed,
                               // auto depth, depth format, flags, refresh, interval
            Call<HRESULT>(sc, SC_GetPresentParameters, static_cast<void*>(pp));
            fprintf(f, " present=%lux%lu,fmt%lu,count%lu,ms%lu,q%lu,swap%lu,windowed%lu,autodepth%lu,depth%lu,flags0x%lX,"
                       "refresh%lu,interval0x%lX",
                    pp[0], pp[1], pp[2], pp[3], pp[4], pp[5], pp[6], pp[8], pp[9], pp[10], pp[11], pp[12], pp[13]);
            Call<ULONG>(sc, 2);
        }
        fprintf(f, "\n");
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        fprintf(f, " FAULT\n");
    }
}

// The probe's rectangles: "x0,y0,x1,y1[;...]" (inclusive)
struct Rect
{
    int x0, y0, x1, y1;
};
inline std::vector<Rect> ParseRects(const char* s)
{
    std::vector<Rect> r;
    while (s && *s)
    {
        Rect q = {};
        if (sscanf_s(s, "%d,%d,%d,%d", &q.x0, &q.y0, &q.x1, &q.y1) == 4 && q.x1 >= q.x0 && q.y1 >= q.y0)
            r.push_back(q);
        s = strchr(s, ';');
        if (s)
            ++s;
    }
    return r;
}
// `px <where> <rect> <x0,y0,x1,y1> <hex BGRX per pixel, rows top-down>` from a read-back picture (w x h, X8R8G8B8)
inline void WritePixels(FILE* f, const char* where, const std::vector<Rect>& rects, const DWORD* px, int w, int h)
{
    for (size_t i = 0; i < rects.size(); ++i)
    {
        const Rect& q = rects[i];
        fprintf(f, "px %s %zu %d,%d,%d,%d ", where, i, q.x0, q.y0, q.x1, q.y1);
        for (int y = q.y0; y <= q.y1; ++y)
            for (int x = q.x0; x <= q.x1; ++x)
                fprintf(f, "%06lX%s", x < w && y < h && x >= 0 && y >= 0 ? px[static_cast<size_t>(y) * w + x] & 0xFFFFFF : 0ul,
                        x == q.x1 && y == q.y1 ? "" : ",");
        fprintf(f, "\n");
    }
}
} // namespace d9probe
