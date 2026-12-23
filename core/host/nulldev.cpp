// FLvibed - the null Direct3D 8 device (nulldev.h; TEST ONLY). Route 1's world (plan 3 R1-3; the maintainer, 5 Dec 2026: "our bench
// still needs to be capable enough to go the extra mile itself"): with the render off a world needs no picture, so the device the
// game draws to is this one: every IDirect3DDevice8 method and every resource interface of the DirectX 8.1 header
// (%LOCALAPPDATA%\FLvibed\sdk\dx81\include\d3d8.h, vtable order) answered in the process, nothing sent to a GPU.
//  - Faithful where the game's logic can read back: resources keep their memory (a lock returns the same bytes the last unlock left;
//    the memory is made at the first lock), descriptions, levels, reference counts and the device's bindings (SetTexture /
//    SetStreamSource / SetIndices / SetRenderTarget hold a reference, as Direct3D 8 does); every Set* state is kept and its Get*
//    returns it; shaders keep their declarations and functions.
//  - The install's own answers for the adapter: GetDeviceCaps and GetDisplayMode ask the real IDirect3D8 (the one the game made),
//    so the game picks the same paths it picks on this PC with a real device.
//  - Draws, clears, presents, state blocks' apply / capture, patches and ProcessVertices do nothing and succeed (state blocks get
//    tokens; nothing is drawn, so what a block would restore is never seen). GetFrontBuffer and a lock of the back buffer give
//    zeros. GetAvailableTextureMem answers 0x7FF00000 (2047 MB: positive as a signed int).
//  - Every call is counted per interface and vtable slot (`engine world`): which slots the game uses is measured, not assumed.
// The vtables are plain arrays (patchable: the engine's draw tap and the subtitles' Present wrap slots of the device's, as on a real
// device). Never in a player's game: only router.cpp's CreateDevice calls Create, and only when engine::NullDevice().
#include "all.h"

#include <float.h>

#include "nulldev.h"

namespace nulldev
{
namespace
{
enum Kind
{
    kDev,
    kTex,
    kCube,
    kVolTex,
    kSurf,
    kVol,
    kVB,
    kIB,
    kSwap,
    kKinds
};
const char* const kKindName[kKinds] = {"device", "texture", "cube", "volumetex", "surface", "volume", "vb", "ib", "swapchain"};
u32 g_calls[kKinds][97];
long g_alive = 0;
unsigned long long g_bytes = 0;
#define NCOUNT(k, s) (++g_calls[k][s])

// D3D8 resource types (D3DRESOURCETYPE)
constexpr u32 kRtSurface = 1, kRtVolume = 2, kRtTexture = 3, kRtVolumeTexture = 4, kRtCubeTexture = 5, kRtVertexBuffer = 6, kRtIndexBuffer = 7;
constexpr HRESULT kInvalidCall = MAKE_HRESULT(1, 0x876, 2156); // D3DERR_INVALIDCALL
constexpr HRESULT kNotFound = MAKE_HRESULT(1, 0x876, 2150);    // D3DERR_NOTFOUND
constexpr HRESULT kMoreData = MAKE_HRESULT(1, 0x876, 2151);    // D3DERR_MOREDATA

const GUID kIidUnknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
const GUID kIidDevice = {0x7385e5df, 0x8fe8, 0x41d5, {0x86, 0xb6, 0xd7, 0xb4, 0x85, 0x47, 0xb6, 0xcf}};
const GUID kIidResource = {0x1b36bb7b, 0x09b7, 0x410a, {0xb4, 0x45, 0x7d, 0x14, 0x30, 0xd7, 0xb3, 0x3f}};
const GUID kIidBaseTexture = {0xb4211cfa, 0x51b9, 0x4a9f, {0xab, 0x78, 0xdb, 0x99, 0xb2, 0xbb, 0x67, 0x8e}};
const GUID kIidTexture = {0xe4cdd575, 0x2866, 0x4f01, {0xb1, 0x2e, 0x7e, 0xec, 0xe1, 0xec, 0x93, 0x58}};
const GUID kIidCube = {0x3ee5b968, 0x2aca, 0x4c34, {0x8b, 0xb5, 0x7e, 0x0c, 0x3d, 0x19, 0xb7, 0x50}};
const GUID kIidVolTex = {0x4b8aaafa, 0x140f, 0x42ba, {0x91, 0x31, 0x59, 0x7e, 0xaf, 0xaa, 0x2e, 0xad}};
const GUID kIidVB = {0x8aeeeac7, 0x05f9, 0x44d4, {0xb5, 0x91, 0x00, 0x0b, 0x0d, 0xf1, 0xcb, 0x95}};
const GUID kIidIB = {0x0e689c9a, 0x053d, 0x44a0, {0x9d, 0x92, 0xdb, 0x0e, 0x3d, 0x75, 0x0f, 0x86}};
const GUID kIidSurface = {0xb96eebca, 0xb326, 0x4ea5, {0x88, 0x2f, 0x2f, 0xf5, 0xba, 0xe0, 0x21, 0xdd}};
const GUID kIidVolume = {0xbd7349f5, 0x14f1, 0x42e4, {0x9c, 0x79, 0x97, 0x23, 0x80, 0xdb, 0x40, 0xc0}};
const GUID kIidSwap = {0x928c088b, 0x76b9, 0x4c6b, {0xa5, 0x36, 0xa5, 0x90, 0x85, 0x38, 0x76, 0xcd}};

// ------------------------------------------------------------------ formats
constexpr u32 FourCC(char a, char b, char c, char d)
{
    return static_cast<u32>(static_cast<u8>(a)) | static_cast<u32>(static_cast<u8>(b)) << 8 | static_cast<u32>(static_cast<u8>(c)) << 16 |
           static_cast<u32>(static_cast<u8>(d)) << 24;
}
// bytes per pixel, or per 4x4 block when *block (the DXT formats)
u32 FormatBytes(u32 f, bool* block)
{
    *block = false;
    if (f == FourCC('D', 'X', 'T', '1'))
        return *block = true, 8;
    if (f == FourCC('D', 'X', 'T', '2') || f == FourCC('D', 'X', 'T', '3') || f == FourCC('D', 'X', 'T', '4') || f == FourCC('D', 'X', 'T', '5'))
        return *block = true, 16;
    switch (f)
    {
    case 20: // R8G8B8
        return 3;
    case 27: // R3G3B2
    case 28: // A8
    case 41: // P8
    case 50: // L8
    case 52: // A4L4
        return 1;
    case 23: case 24: case 25: case 26: case 29: case 30: case 40: case 51: case 60: case 61: case 70: case 73: case 80: case 101:
        return 2; // R5G6B5 X1R5G5B5 A1R5G5B5 A4R4G4B4 A8R3G3B2 X4R4G4B4 A8P8 A8L8 V8U8 L6V5U5 D16_LOCKABLE D15S1 D16 INDEX16
    default:
        if (f == FourCC('U', 'Y', 'V', 'Y') || f == FourCC('Y', 'U', 'Y', '2'))
            return 2;
        return 4; // A8R8G8B8 X8R8G8B8 X8L8V8U8 Q8W8V8U8 V16U16 W11V11U10 A2W10V10U10 D32 D24S8 D24X8 D24X4S4 INDEX32; an unknown one: 4
    }
}
u32 Pitch(u32 f, u32 w)
{
    bool block = false;
    const u32 b = FormatBytes(f, &block);
    return block ? ((w + 3) / 4) * b : w * b;
}
u32 Rows(u32 f, u32 h)
{
    bool block = false;
    FormatBytes(f, &block);
    return block ? (h + 3) / 4 : h;
}
u32 LevelsFor(u32 w, u32 h, u32 d, u32 asked)
{
    u32 n = 1;
    for (u32 m = std::max(w, std::max(h, d)); m > 1; m >>= 1)
        ++n;
    return asked == 0 || asked > n ? n : asked;
}

// ------------------------------------------------------------------ objects
struct Dev;
struct Obj
{
    void** vt = nullptr;
    LONG ref = 1;
    Kind kind = kSurf;
    Dev* dev = nullptr;
    Obj* container = nullptr; // a texture's level surface / volume, a cube's face: its references are the container's
    bool implicit = false;    // the back buffer, the automatic depth stencil, a swap chain's buffer: the device ends them
    u32 type = 0;             // D3DRESOURCETYPE
    u32 w = 0, h = 0, d = 1, fmt = 0, usage = 0, pool = 0, ms = 0, fvf = 0, levels = 1, lod = 0, priority = 0;
    u32 size = 0;             // bytes (a buffer's length; a surface's / volume's level size)
    u8* bits = nullptr;       // made at the first lock
    std::vector<Obj*> subs;   // a texture's levels, a cube's 6 x levels faces, a volume texture's volumes
    std::vector<std::pair<GUID, std::string>> priv;
};

void** VtOf(Kind k);

u8* Bits(Obj* o)
{
    if (!o->bits && o->size)
    {
        o->bits = new (std::nothrow) u8[o->size]();
        if (o->bits)
            g_bytes += o->size;
    }
    return o->bits;
}

void Destroy(Obj* o);
ULONG AddRefOf(Obj* o)
{
    if (o->container)
        return AddRefOf(o->container);
    return static_cast<ULONG>(++o->ref);
}
ULONG ReleaseOf(Obj* o)
{
    if (o->container)
        return ReleaseOf(o->container);
    const LONG r = --o->ref;
    if (r <= 0 && !o->implicit)
    {
        Destroy(o);
        return 0;
    }
    return static_cast<ULONG>(r < 0 ? 0 : r);
}
void Ref(Obj* o)
{
    if (o)
        AddRefOf(o);
}
void Unref(Obj* o)
{
    if (o)
        ReleaseOf(o);
}

Obj* NewObj(Kind k, Dev* d)
{
    Obj* o = new (std::nothrow) Obj();
    if (!o)
        return nullptr;
    o->vt = VtOf(k);
    o->kind = k;
    o->dev = d;
    ++g_alive;
    return o;
}

void Destroy(Obj* o)
{
    for (Obj* s : o->subs)
        Destroy(s);
    if (o->bits)
        g_bytes -= o->size, delete[] o->bits;
    --g_alive;
    delete o;
}

Obj* NewSurface(Dev* d, u32 w, u32 h, u32 fmt, u32 usage, u32 pool, u32 ms)
{
    Obj* o = NewObj(kSurf, d);
    if (!o)
        return nullptr;
    o->type = kRtSurface, o->w = std::max(1u, w), o->h = std::max(1u, h), o->fmt = fmt, o->usage = usage, o->pool = pool, o->ms = ms;
    o->size = Pitch(fmt, o->w) * Rows(fmt, o->h);
    return o;
}

// ------------------------------------------------------------------ the device's state
struct Light
{
    DWORD v[26];
    BOOL on;
};
struct Dev
{
    void** vt = nullptr;
    LONG ref = 1;
    void* d3d = nullptr; // the real IDirect3D8 (referenced)
    UINT adapter = 0;
    DWORD devType = 1, flags = 0;
    HWND focus = nullptr;
    u32 pp[13] = {};
    Obj* back = nullptr;
    Obj* autoDs = nullptr;
    Obj* rt = nullptr;
    Obj* ds = nullptr;
    DWORD rs[256] = {};
    DWORD tss[8][32] = {};
    Obj* tex[8] = {};
    float xf[512][16] = {};
    DWORD viewport[6] = {};
    float material[17] = {};
    std::map<DWORD, Light> lights;
    float clip[32][4] = {};
    DWORD vs = 0, ps = 0;
    float vsc[256][4] = {};
    float psc[32][4] = {};
    Obj* stream[16] = {};
    UINT stride[16] = {};
    Obj* ib = nullptr;
    UINT baseVertex = 0;
    DWORD clipStatus[2] = {};
    WORD gamma[768] = {};
    UINT palette = 0;
    BOOL cursor = FALSE;
    DWORD nextToken = 0, nextShader = 0;
    std::map<DWORD, std::pair<std::string, std::string>> vshaders; // handle -> declaration, function (bytes)
    std::map<DWORD, std::string> pshaders;
    std::set<DWORD> blocks;
};

typedef HRESULT(WINAPI* D3dCapsFn)(void*, UINT, DWORD, void*);
typedef HRESULT(WINAPI* D3dModeFn)(void*, UINT, void*);
typedef ULONG(WINAPI* UnkFn)(void*);

// the back buffer's size and format for the presentation parameters: a windowed 0 x 0 takes the window's client size, an unknown
// format the display's (as Direct3D fills them in)
void SizeBack(Dev* d)
{
    u32* pp = d->pp;
    if (pp[7] /* Windowed */ && (!pp[0] || !pp[1]))
    {
        RECT r = {};
        HWND w = pp[6] ? reinterpret_cast<HWND>(static_cast<uintptr_t>(pp[6])) : d->focus;
        if (w && GetClientRect(w, &r))
        {
            if (!pp[0])
                pp[0] = static_cast<u32>(std::max<LONG>(1, r.right - r.left));
            if (!pp[1])
                pp[1] = static_cast<u32>(std::max<LONG>(1, r.bottom - r.top));
        }
        if (!pp[0])
            pp[0] = 640;
        if (!pp[1])
            pp[1] = 480;
    }
    if (!pp[2] /* D3DFMT_UNKNOWN */)
    {
        u32 mode[4] = {};
        if (d->d3d && SUCCEEDED(reinterpret_cast<D3dModeFn>((*static_cast<void***>(d->d3d))[8])(d->d3d, d->adapter, mode)))
            pp[2] = mode[3];
        if (!pp[2])
            pp[2] = 22; // X8R8G8B8
    }
    if (!pp[3])
        pp[3] = 1;
}

bool MakeImplicit(Dev* d)
{
    SizeBack(d);
    d->back = NewSurface(d, d->pp[0], d->pp[1], d->pp[2], 1 /* D3DUSAGE_RENDERTARGET */, 0, d->pp[4]);
    if (!d->back)
        return false;
    d->back->implicit = true;
    if (d->pp[8] /* EnableAutoDepthStencil */)
    {
        d->autoDs = NewSurface(d, d->pp[0], d->pp[1], d->pp[9], 2 /* D3DUSAGE_DEPTHSTENCIL */, 0, d->pp[4]);
        if (!d->autoDs)
            return false;
        d->autoDs->implicit = true;
    }
    d->rt = d->back, Ref(d->rt);
    d->ds = d->autoDs, Ref(d->ds);
    return true;
}

void DropImplicit(Dev* d)
{
    Unref(d->rt), d->rt = nullptr;
    Unref(d->ds), d->ds = nullptr;
    for (Obj** o : {&d->back, &d->autoDs})
        if (*o)
            Destroy(*o), *o = nullptr;
}

void Identity(float* m)
{
    for (int i = 0; i < 16; ++i)
        m[i] = (i % 5) == 0 ? 1.0f : 0.0f;
}

void DestroyDev(Dev* d)
{
    for (Obj*& t : d->tex)
        Unref(t), t = nullptr;
    for (Obj*& s : d->stream)
        Unref(s), s = nullptr;
    Unref(d->ib), d->ib = nullptr;
    DropImplicit(d);
    if (d->d3d)
        reinterpret_cast<UnkFn>((*static_cast<void***>(d->d3d))[2])(d->d3d);
    --g_alive;
    delete d;
}

bool IidIs(REFIID a, const GUID& b) { return memcmp(&a, &b, sizeof(GUID)) == 0; }

// ------------------------------------------------------------------ IUnknown + IDirect3DResource8 (every resource; a surface and a
// volume share slots 0-6)
HRESULT WINAPI R_QueryInterface(Obj* o, REFIID iid, void** out)
{
    NCOUNT(o->kind, 0);
    if (!out)
        return E_POINTER;
    bool ok = IidIs(iid, kIidUnknown);
    switch (o->kind)
    {
    case kTex: ok = ok || IidIs(iid, kIidTexture) || IidIs(iid, kIidBaseTexture) || IidIs(iid, kIidResource); break;
    case kCube: ok = ok || IidIs(iid, kIidCube) || IidIs(iid, kIidBaseTexture) || IidIs(iid, kIidResource); break;
    case kVolTex: ok = ok || IidIs(iid, kIidVolTex) || IidIs(iid, kIidBaseTexture) || IidIs(iid, kIidResource); break;
    case kVB: ok = ok || IidIs(iid, kIidVB) || IidIs(iid, kIidResource); break;
    case kIB: ok = ok || IidIs(iid, kIidIB) || IidIs(iid, kIidResource); break;
    case kSurf: ok = ok || IidIs(iid, kIidSurface); break;
    case kVol: ok = ok || IidIs(iid, kIidVolume); break;
    case kSwap: ok = ok || IidIs(iid, kIidSwap); break;
    default: break;
    }
    if (!ok)
        return *out = nullptr, E_NOINTERFACE;
    AddRefOf(o);
    *out = o;
    return S_OK;
}
ULONG WINAPI R_AddRef(Obj* o) { return NCOUNT(o->kind, 1), AddRefOf(o); }
ULONG WINAPI R_Release(Obj* o) { return NCOUNT(o->kind, 2), ReleaseOf(o); }
ULONG WINAPI D_AddRef(Dev* d);
HRESULT WINAPI R_GetDevice(Obj* o, void** out)
{
    NCOUNT(o->kind, 3);
    if (!out)
        return kInvalidCall;
    D_AddRef(o->dev);
    *out = o->dev;
    return S_OK;
}
HRESULT WINAPI R_SetPrivateData(Obj* o, REFGUID g, const void* data, DWORD size, DWORD flags)
{
    NCOUNT(o->kind, 4);
    if (flags & 1 /* D3DSPD_IUNKNOWN */)
        return kInvalidCall; // (a held interface: not offered; nothing in the game asks it)
    for (auto& p : o->priv)
        if (IidIs(g, p.first))
            return p.second.assign(static_cast<const char*>(data), size), S_OK;
    o->priv.emplace_back(g, std::string(static_cast<const char*>(data), size));
    return S_OK;
}
HRESULT WINAPI R_GetPrivateData(Obj* o, REFGUID g, void* data, DWORD* size)
{
    NCOUNT(o->kind, 5);
    for (auto& p : o->priv)
        if (IidIs(g, p.first))
        {
            if (!size)
                return kInvalidCall;
            const DWORD have = *size;
            *size = static_cast<DWORD>(p.second.size());
            if (!data)
                return S_OK;
            if (have < p.second.size())
                return kMoreData;
            memcpy(data, p.second.data(), p.second.size());
            return S_OK;
        }
    return kNotFound;
}
HRESULT WINAPI R_FreePrivateData(Obj* o, REFGUID g)
{
    NCOUNT(o->kind, 6);
    for (size_t i = 0; i < o->priv.size(); ++i)
        if (IidIs(g, o->priv[i].first))
            return o->priv.erase(o->priv.begin() + static_cast<ptrdiff_t>(i)), S_OK;
    return kNotFound;
}
DWORD WINAPI R_SetPriority(Obj* o, DWORD p)
{
    NCOUNT(o->kind, 7);
    const DWORD was = o->priority;
    o->priority = p;
    return was;
}
DWORD WINAPI R_GetPriority(Obj* o) { return NCOUNT(o->kind, 8), o->priority; }
void WINAPI R_PreLoad(Obj* o) { NCOUNT(o->kind, 9); }
DWORD WINAPI R_GetType(Obj* o) { return NCOUNT(o->kind, 10), o->type; }
// IDirect3DBaseTexture8
DWORD WINAPI T_SetLOD(Obj* o, DWORD lod)
{
    NCOUNT(o->kind, 11);
    const DWORD was = o->lod;
    o->lod = std::min<u32>(lod, o->levels ? o->levels - 1 : 0u);
    return was;
}
DWORD WINAPI T_GetLOD(Obj* o) { return NCOUNT(o->kind, 12), o->lod; }
DWORD WINAPI T_GetLevelCount(Obj* o) { return NCOUNT(o->kind, 13), o->levels; }

// a surface's or volume's description (D3DSURFACE_DESC: Format Type Usage Pool Size MultiSampleType Width Height)
void SurfDesc(const Obj* s, u32* desc)
{
    desc[0] = s->fmt, desc[1] = kRtSurface, desc[2] = s->usage, desc[3] = s->pool, desc[4] = s->size, desc[5] = s->ms, desc[6] = s->w,
    desc[7] = s->h;
}
HRESULT LockSurface(Obj* s, u32* locked, const RECT* r)
{
    if (!locked)
        return kInvalidCall;
    u8* b = Bits(s);
    if (!b)
        return E_OUTOFMEMORY;
    const u32 pitch = Pitch(s->fmt, s->w);
    size_t off = 0;
    if (r)
    {
        bool block = false;
        const u32 bpp = FormatBytes(s->fmt, &block);
        const u32 x = static_cast<u32>(std::max<LONG>(0, r->left)), y = static_cast<u32>(std::max<LONG>(0, r->top));
        off = block ? static_cast<size_t>(y / 4) * pitch + static_cast<size_t>(x / 4) * bpp : static_cast<size_t>(y) * pitch + static_cast<size_t>(x) * bpp;
        if (off >= s->size)
            return kInvalidCall;
    }
    locked[0] = pitch;
    locked[1] = static_cast<u32>(reinterpret_cast<uintptr_t>(b + off));
    return S_OK;
}

// ------------------------------------------------------------------ IDirect3DTexture8 (14-18)
HRESULT WINAPI Tex_GetLevelDesc(Obj* o, UINT level, u32* desc)
{
    NCOUNT(kTex, 14);
    if (level >= o->subs.size() || !desc)
        return kInvalidCall;
    return SurfDesc(o->subs[level], desc), S_OK;
}
HRESULT WINAPI Tex_GetSurfaceLevel(Obj* o, UINT level, void** out)
{
    NCOUNT(kTex, 15);
    if (level >= o->subs.size() || !out)
        return kInvalidCall;
    AddRefOf(o);
    *out = o->subs[level];
    return S_OK;
}
HRESULT WINAPI Tex_LockRect(Obj* o, UINT level, u32* locked, const RECT* r, DWORD)
{
    NCOUNT(kTex, 16);
    return level < o->subs.size() ? LockSurface(o->subs[level], locked, r) : kInvalidCall;
}
HRESULT WINAPI Tex_UnlockRect(Obj* o, UINT level) { return NCOUNT(kTex, 17), level < o->subs.size() ? S_OK : kInvalidCall; }
HRESULT WINAPI Tex_AddDirtyRect(Obj*, const RECT*) { return NCOUNT(kTex, 18), S_OK; }

// ------------------------------------------------------------------ IDirect3DCubeTexture8 (14-18): faces * levels, face-major
HRESULT WINAPI Cube_GetLevelDesc(Obj* o, UINT level, u32* desc)
{
    NCOUNT(kCube, 14);
    if (level >= o->levels || !desc)
        return kInvalidCall;
    return SurfDesc(o->subs[level], desc), S_OK;
}
HRESULT WINAPI Cube_GetCubeMapSurface(Obj* o, DWORD face, UINT level, void** out)
{
    NCOUNT(kCube, 15);
    if (face > 5 || level >= o->levels || !out)
        return kInvalidCall;
    AddRefOf(o);
    *out = o->subs[face * o->levels + level];
    return S_OK;
}
HRESULT WINAPI Cube_LockRect(Obj* o, DWORD face, UINT level, u32* locked, const RECT* r, DWORD)
{
    NCOUNT(kCube, 16);
    return face <= 5 && level < o->levels ? LockSurface(o->subs[face * o->levels + level], locked, r) : kInvalidCall;
}
HRESULT WINAPI Cube_UnlockRect(Obj*, DWORD, UINT) { return NCOUNT(kCube, 17), S_OK; }
HRESULT WINAPI Cube_AddDirtyRect(Obj*, DWORD, const RECT*) { return NCOUNT(kCube, 18), S_OK; }

// ------------------------------------------------------------------ IDirect3DVolumeTexture8 (14-18) and IDirect3DVolume8
void VolDesc(const Obj* v, u32* desc) // D3DVOLUME_DESC: Format Type Usage Pool Size Width Height Depth
{
    desc[0] = v->fmt, desc[1] = kRtVolume, desc[2] = v->usage, desc[3] = v->pool, desc[4] = v->size, desc[5] = v->w, desc[6] = v->h, desc[7] = v->d;
}
HRESULT LockVolume(Obj* v, u32* locked, const u32* box)
{
    if (!locked)
        return kInvalidCall;
    u8* b = Bits(v);
    if (!b)
        return E_OUTOFMEMORY;
    const u32 row = Pitch(v->fmt, v->w), slice = row * Rows(v->fmt, v->h);
    size_t off = 0;
    if (box) // D3DBOX: Left Top Right Bottom Front Back
    {
        bool block = false;
        const u32 bpp = FormatBytes(v->fmt, &block);
        off = static_cast<size_t>(box[4]) * slice + static_cast<size_t>(block ? box[1] / 4 : box[1]) * row + static_cast<size_t>(block ? box[0] / 4 : box[0]) * bpp;
        if (off >= v->size)
            return kInvalidCall;
    }
    locked[0] = row, locked[1] = slice, locked[2] = static_cast<u32>(reinterpret_cast<uintptr_t>(b + off));
    return S_OK;
}
HRESULT WINAPI VolTex_GetLevelDesc(Obj* o, UINT level, u32* desc)
{
    NCOUNT(kVolTex, 14);
    if (level >= o->subs.size() || !desc)
        return kInvalidCall;
    return VolDesc(o->subs[level], desc), S_OK;
}
HRESULT WINAPI VolTex_GetVolumeLevel(Obj* o, UINT level, void** out)
{
    NCOUNT(kVolTex, 15);
    if (level >= o->subs.size() || !out)
        return kInvalidCall;
    AddRefOf(o);
    *out = o->subs[level];
    return S_OK;
}
HRESULT WINAPI VolTex_LockBox(Obj* o, UINT level, u32* locked, const u32* box, DWORD)
{
    NCOUNT(kVolTex, 16);
    return level < o->subs.size() ? LockVolume(o->subs[level], locked, box) : kInvalidCall;
}
HRESULT WINAPI VolTex_UnlockBox(Obj*, UINT) { return NCOUNT(kVolTex, 17), S_OK; }
HRESULT WINAPI VolTex_AddDirtyBox(Obj*, const void*) { return NCOUNT(kVolTex, 18), S_OK; }

// IDirect3DSurface8 / IDirect3DVolume8 slots 7-10
HRESULT WINAPI S_GetContainer(Obj* o, REFIID iid, void** out)
{
    NCOUNT(o->kind, 7);
    if (!out)
        return kInvalidCall;
    if (o->container)
        return R_QueryInterface(o->container, iid, out);
    if (IidIs(iid, kIidDevice) || IidIs(iid, kIidUnknown))
        return D_AddRef(o->dev), *out = o->dev, S_OK;
    return *out = nullptr, E_NOINTERFACE;
}
HRESULT WINAPI Surf_GetDesc(Obj* o, u32* desc) { return NCOUNT(kSurf, 8), desc ? (SurfDesc(o, desc), S_OK) : kInvalidCall; }
HRESULT WINAPI Surf_LockRect(Obj* o, u32* locked, const RECT* r, DWORD) { return NCOUNT(kSurf, 9), LockSurface(o, locked, r); }
HRESULT WINAPI Surf_UnlockRect(Obj*) { return NCOUNT(kSurf, 10), S_OK; }
HRESULT WINAPI Vol_GetDesc(Obj* o, u32* desc) { return NCOUNT(kVol, 8), desc ? (VolDesc(o, desc), S_OK) : kInvalidCall; }
HRESULT WINAPI Vol_LockBox(Obj* o, u32* locked, const u32* box, DWORD) { return NCOUNT(kVol, 9), LockVolume(o, locked, box); }
HRESULT WINAPI Vol_UnlockBox(Obj*) { return NCOUNT(kVol, 10), S_OK; }

// ------------------------------------------------------------------ IDirect3DVertexBuffer8 / IDirect3DIndexBuffer8 (11-13)
HRESULT WINAPI B_Lock(Obj* o, UINT offset, UINT size, u8** out, DWORD)
{
    NCOUNT(o->kind, 11);
    if (!out || offset > o->size || (size && offset + size > o->size))
        return kInvalidCall;
    u8* b = Bits(o);
    if (!b)
        return E_OUTOFMEMORY;
    *out = b + offset;
    return S_OK;
}
HRESULT WINAPI B_Unlock(Obj* o) { return NCOUNT(o->kind, 12), S_OK; }
HRESULT WINAPI VB_GetDesc(Obj* o, u32* desc) // D3DVERTEXBUFFER_DESC: Format Type Usage Pool Size FVF
{
    NCOUNT(kVB, 13);
    if (!desc)
        return kInvalidCall;
    desc[0] = 100 /* D3DFMT_VERTEXDATA */, desc[1] = kRtVertexBuffer, desc[2] = o->usage, desc[3] = o->pool, desc[4] = o->size, desc[5] = o->fvf;
    return S_OK;
}
HRESULT WINAPI IB_GetDesc(Obj* o, u32* desc) // D3DINDEXBUFFER_DESC: Format Type Usage Pool Size
{
    NCOUNT(kIB, 13);
    if (!desc)
        return kInvalidCall;
    desc[0] = o->fmt, desc[1] = kRtIndexBuffer, desc[2] = o->usage, desc[3] = o->pool, desc[4] = o->size;
    return S_OK;
}

// ------------------------------------------------------------------ IDirect3DSwapChain8 (3-4)
HRESULT WINAPI Swap_Present(Obj*, const RECT*, const RECT*, HWND, const void*) { return NCOUNT(kSwap, 3), S_OK; }
HRESULT WINAPI Swap_GetBackBuffer(Obj* o, UINT n, DWORD, void** out)
{
    NCOUNT(kSwap, 4);
    if (!out || n != 0 || o->subs.empty())
        return kInvalidCall;
    AddRefOf(o->subs[0]);
    *out = o->subs[0];
    return S_OK;
}

// ------------------------------------------------------------------ IDirect3DDevice8
HRESULT WINAPI D_QueryInterface(Dev* d, REFIID iid, void** out)
{
    NCOUNT(kDev, 0);
    if (!out)
        return E_POINTER;
    if (!IidIs(iid, kIidUnknown) && !IidIs(iid, kIidDevice))
        return *out = nullptr, E_NOINTERFACE;
    ++d->ref;
    *out = d;
    return S_OK;
}
ULONG WINAPI D_AddRef(Dev* d) { return NCOUNT(kDev, 1), static_cast<ULONG>(++d->ref); }
ULONG WINAPI D_Release(Dev* d)
{
    NCOUNT(kDev, 2);
    const LONG r = --d->ref;
    if (r <= 0)
    {
        DestroyDev(d);
        return 0;
    }
    return static_cast<ULONG>(r);
}
HRESULT WINAPI D_TestCooperativeLevel(Dev*) { return NCOUNT(kDev, 3), S_OK; }
UINT WINAPI D_GetAvailableTextureMem(Dev*) { return NCOUNT(kDev, 4), 0x7FF00000u; }
HRESULT WINAPI D_ResourceManagerDiscardBytes(Dev*, DWORD) { return NCOUNT(kDev, 5), S_OK; }
HRESULT WINAPI D_GetDirect3D(Dev* d, void** out)
{
    NCOUNT(kDev, 6);
    if (!out || !d->d3d)
        return kInvalidCall;
    reinterpret_cast<UnkFn>((*static_cast<void***>(d->d3d))[1])(d->d3d);
    *out = d->d3d;
    return S_OK;
}
HRESULT WINAPI D_GetDeviceCaps(Dev* d, void* caps)
{
    NCOUNT(kDev, 7);
    if (!caps || !d->d3d)
        return kInvalidCall;
    return reinterpret_cast<D3dCapsFn>((*static_cast<void***>(d->d3d))[13])(d->d3d, d->adapter, d->devType, caps);
}
HRESULT WINAPI D_GetDisplayMode(Dev* d, void* mode)
{
    NCOUNT(kDev, 8);
    if (!mode || !d->d3d)
        return kInvalidCall;
    return reinterpret_cast<D3dModeFn>((*static_cast<void***>(d->d3d))[8])(d->d3d, d->adapter, mode);
}
HRESULT WINAPI D_GetCreationParameters(Dev* d, u32* p)
{
    NCOUNT(kDev, 9);
    if (!p)
        return kInvalidCall;
    p[0] = d->adapter, p[1] = d->devType, p[2] = static_cast<u32>(reinterpret_cast<uintptr_t>(d->focus)), p[3] = d->flags;
    return S_OK;
}
HRESULT WINAPI D_SetCursorProperties(Dev*, UINT, UINT, void*) { return NCOUNT(kDev, 10), S_OK; }
void WINAPI D_SetCursorPosition(Dev*, UINT, UINT, DWORD) { NCOUNT(kDev, 11); }
BOOL WINAPI D_ShowCursor(Dev* d, BOOL show)
{
    NCOUNT(kDev, 12);
    const BOOL was = d->cursor;
    d->cursor = show;
    return was;
}
HRESULT WINAPI D_CreateAdditionalSwapChain(Dev* d, u32* pp, void** out)
{
    NCOUNT(kDev, 13);
    if (!pp || !out)
        return kInvalidCall;
    Obj* s = NewObj(kSwap, d);
    Obj* b = s ? NewSurface(d, pp[0] ? pp[0] : d->pp[0], pp[1] ? pp[1] : d->pp[1], pp[2] ? pp[2] : d->pp[2], 1, 0, pp[4]) : nullptr;
    if (!s || !b)
    {
        if (s)
            Destroy(s);
        return E_OUTOFMEMORY;
    }
    b->container = s; // (its references are the swap chain's)
    s->subs.push_back(b);
    *out = s;
    return S_OK;
}
HRESULT WINAPI D_Reset(Dev* d, u32* pp)
{
    NCOUNT(kDev, 14);
    if (!pp)
        return kInvalidCall;
    DropImplicit(d);
    memcpy(d->pp, pp, sizeof(d->pp));
    if (!MakeImplicit(d))
        return E_OUTOFMEMORY;
    memcpy(pp, d->pp, sizeof(d->pp));
    return S_OK;
}
HRESULT WINAPI D_Present(Dev*, const RECT*, const RECT*, HWND, const void*) { return NCOUNT(kDev, 15), S_OK; }
HRESULT WINAPI D_GetBackBuffer(Dev* d, UINT n, DWORD, void** out)
{
    NCOUNT(kDev, 16);
    if (!out || n >= std::max(1u, d->pp[3]) || !d->back)
        return kInvalidCall;
    AddRefOf(d->back);
    *out = d->back;
    return S_OK;
}
HRESULT WINAPI D_GetRasterStatus(Dev*, u32* rs)
{
    NCOUNT(kDev, 17);
    if (!rs)
        return kInvalidCall;
    rs[0] = 0, rs[1] = 0;
    return S_OK;
}
void WINAPI D_SetGammaRamp(Dev* d, DWORD, const WORD* r)
{
    NCOUNT(kDev, 18);
    if (r)
        memcpy(d->gamma, r, sizeof(d->gamma));
}
void WINAPI D_GetGammaRamp(Dev* d, WORD* r)
{
    NCOUNT(kDev, 19);
    if (r)
        memcpy(r, d->gamma, sizeof(d->gamma));
}
HRESULT WINAPI D_CreateTexture(Dev* d, UINT w, UINT h, UINT levels, DWORD usage, DWORD fmt, DWORD pool, void** out)
{
    NCOUNT(kDev, 20);
    if (!out || !w || !h)
        return kInvalidCall;
    Obj* t = NewObj(kTex, d);
    if (!t)
        return E_OUTOFMEMORY;
    t->type = kRtTexture, t->w = w, t->h = h, t->fmt = fmt, t->usage = usage, t->pool = pool, t->levels = LevelsFor(w, h, 1, levels);
    for (u32 i = 0; i < t->levels; ++i)
    {
        Obj* s = NewSurface(d, w >> i, h >> i, fmt, usage, pool, 0);
        if (!s)
            return Destroy(t), E_OUTOFMEMORY;
        s->container = t;
        t->subs.push_back(s);
    }
    *out = t;
    return S_OK;
}
HRESULT WINAPI D_CreateVolumeTexture(Dev* d, UINT w, UINT h, UINT depth, UINT levels, DWORD usage, DWORD fmt, DWORD pool, void** out)
{
    NCOUNT(kDev, 21);
    if (!out || !w || !h || !depth)
        return kInvalidCall;
    Obj* t = NewObj(kVolTex, d);
    if (!t)
        return E_OUTOFMEMORY;
    t->type = kRtVolumeTexture, t->w = w, t->h = h, t->d = depth, t->fmt = fmt, t->usage = usage, t->pool = pool;
    t->levels = LevelsFor(w, h, depth, levels);
    for (u32 i = 0; i < t->levels; ++i)
    {
        Obj* v = NewObj(kVol, d);
        if (!v)
            return Destroy(t), E_OUTOFMEMORY;
        v->type = kRtVolume, v->w = std::max(1u, w >> i), v->h = std::max(1u, h >> i), v->d = std::max(1u, depth >> i), v->fmt = fmt, v->usage = usage,
        v->pool = pool;
        v->size = Pitch(fmt, v->w) * Rows(fmt, v->h) * v->d;
        v->container = t;
        t->subs.push_back(v);
    }
    *out = t;
    return S_OK;
}
HRESULT WINAPI D_CreateCubeTexture(Dev* d, UINT edge, UINT levels, DWORD usage, DWORD fmt, DWORD pool, void** out)
{
    NCOUNT(kDev, 22);
    if (!out || !edge)
        return kInvalidCall;
    Obj* t = NewObj(kCube, d);
    if (!t)
        return E_OUTOFMEMORY;
    t->type = kRtCubeTexture, t->w = t->h = edge, t->fmt = fmt, t->usage = usage, t->pool = pool, t->levels = LevelsFor(edge, edge, 1, levels);
    for (u32 f = 0; f < 6; ++f)
        for (u32 i = 0; i < t->levels; ++i)
        {
            Obj* s = NewSurface(d, edge >> i, edge >> i, fmt, usage, pool, 0);
            if (!s)
                return Destroy(t), E_OUTOFMEMORY;
            s->container = t;
            t->subs.push_back(s);
        }
    *out = t;
    return S_OK;
}
HRESULT NewBuffer(Dev* d, Kind k, UINT length, DWORD usage, DWORD fvfOrFmt, DWORD pool, void** out)
{
    if (!out || !length)
        return kInvalidCall;
    Obj* b = NewObj(k, d);
    if (!b)
        return E_OUTOFMEMORY;
    b->type = k == kVB ? kRtVertexBuffer : kRtIndexBuffer, b->size = length, b->usage = usage, b->pool = pool;
    (k == kVB ? b->fvf : b->fmt) = fvfOrFmt;
    *out = b;
    return S_OK;
}
HRESULT WINAPI D_CreateVertexBuffer(Dev* d, UINT length, DWORD usage, DWORD fvf, DWORD pool, void** out)
{
    return NCOUNT(kDev, 23), NewBuffer(d, kVB, length, usage, fvf, pool, out);
}
HRESULT WINAPI D_CreateIndexBuffer(Dev* d, UINT length, DWORD usage, DWORD fmt, DWORD pool, void** out)
{
    return NCOUNT(kDev, 24), NewBuffer(d, kIB, length, usage, fmt, pool, out);
}
HRESULT NewLoneSurface(Dev* d, UINT w, UINT h, DWORD fmt, DWORD usage, DWORD pool, DWORD ms, void** out)
{
    if (!out || !w || !h)
        return kInvalidCall;
    Obj* s = NewSurface(d, w, h, fmt, usage, pool, ms);
    if (!s)
        return E_OUTOFMEMORY;
    *out = s;
    return S_OK;
}
HRESULT WINAPI D_CreateRenderTarget(Dev* d, UINT w, UINT h, DWORD fmt, DWORD ms, BOOL, void** out)
{
    return NCOUNT(kDev, 25), NewLoneSurface(d, w, h, fmt, 1, 0, ms, out);
}
HRESULT WINAPI D_CreateDepthStencilSurface(Dev* d, UINT w, UINT h, DWORD fmt, DWORD ms, void** out)
{
    return NCOUNT(kDev, 26), NewLoneSurface(d, w, h, fmt, 2, 0, ms, out);
}
HRESULT WINAPI D_CreateImageSurface(Dev* d, UINT w, UINT h, DWORD fmt, void** out)
{
    return NCOUNT(kDev, 27), NewLoneSurface(d, w, h, fmt, 0, 2 /* D3DPOOL_SYSTEMMEM */, 0, out);
}
// CopyRects: the bytes, when both are of one format (rects in whole pixels / blocks); else nothing (no picture is ever read)
HRESULT WINAPI D_CopyRects(Dev*, Obj* src, const RECT* rects, UINT n, Obj* dst, const POINT* points)
{
    NCOUNT(kDev, 28);
    if (!src || !dst)
        return kInvalidCall;
    if (src->fmt != dst->fmt || src->kind != kSurf || dst->kind != kSurf)
        return S_OK;
    bool block = false;
    const u32 bpp = FormatBytes(src->fmt, &block);
    const u8* sb = Bits(src);
    u8* db = Bits(dst);
    if (!sb || !db || block)
        return S_OK;
    const u32 sp = Pitch(src->fmt, src->w), dp = Pitch(dst->fmt, dst->w);
    const RECT whole = {0, 0, static_cast<LONG>(src->w), static_cast<LONG>(src->h)};
    for (UINT i = 0; i < std::max(1u, n); ++i)
    {
        const RECT r = rects && n ? rects[i] : whole;
        const LONG dx = points && n ? points[i].x : r.left, dy = points && n ? points[i].y : r.top;
        for (LONG y = r.top; y < r.bottom; ++y)
        {
            const LONG ty = dy + (y - r.top);
            if (y < 0 || ty < 0 || static_cast<u32>(y) >= src->h || static_cast<u32>(ty) >= dst->h || r.left < 0 || dx < 0)
                continue;
            const u32 cols = static_cast<u32>(std::max<LONG>(0, std::min<LONG>(r.right, static_cast<LONG>(src->w)) - r.left));
            const u32 room = dst->w > static_cast<u32>(dx) ? dst->w - static_cast<u32>(dx) : 0;
            memcpy(db + static_cast<size_t>(ty) * dp + static_cast<size_t>(dx) * bpp, sb + static_cast<size_t>(y) * sp + static_cast<size_t>(r.left) * bpp,
                   static_cast<size_t>(std::min(cols, room)) * bpp);
        }
    }
    return S_OK;
}
HRESULT WINAPI D_UpdateTexture(Dev*, Obj* src, Obj* dst)
{
    NCOUNT(kDev, 29);
    if (!src || !dst || src->kind != dst->kind)
        return kInvalidCall;
    for (size_t i = 0; i < std::min(src->subs.size(), dst->subs.size()); ++i)
        if (src->subs[i]->bits && src->subs[i]->size == dst->subs[i]->size && Bits(dst->subs[i]))
            memcpy(dst->subs[i]->bits, src->subs[i]->bits, src->subs[i]->size);
    return S_OK;
}
HRESULT WINAPI D_GetFrontBuffer(Dev*, Obj* dst)
{
    NCOUNT(kDev, 30);
    if (!dst)
        return kInvalidCall;
    if (Bits(dst))
        memset(dst->bits, 0, dst->size);
    return S_OK;
}
HRESULT WINAPI D_SetRenderTarget(Dev* d, Obj* rt, Obj* ds)
{
    NCOUNT(kDev, 31);
    if (rt)
        Ref(rt), Unref(d->rt), d->rt = rt;
    Ref(ds), Unref(d->ds), d->ds = ds; // (a null depth stencil unbinds it, as in Direct3D 8)
    return S_OK;
}
HRESULT WINAPI D_GetRenderTarget(Dev* d, void** out)
{
    NCOUNT(kDev, 32);
    if (!out || !d->rt)
        return kInvalidCall;
    Ref(d->rt);
    *out = d->rt;
    return S_OK;
}
HRESULT WINAPI D_GetDepthStencilSurface(Dev* d, void** out)
{
    NCOUNT(kDev, 33);
    if (!out)
        return kInvalidCall;
    if (!d->ds)
        return *out = nullptr, kNotFound;
    Ref(d->ds);
    *out = d->ds;
    return S_OK;
}
HRESULT WINAPI D_BeginScene(Dev*) { return NCOUNT(kDev, 34), S_OK; }
HRESULT WINAPI D_EndScene(Dev*) { return NCOUNT(kDev, 35), S_OK; }
HRESULT WINAPI D_Clear(Dev*, DWORD, const void*, DWORD, DWORD, float, DWORD) { return NCOUNT(kDev, 36), S_OK; }
HRESULT WINAPI D_SetTransform(Dev* d, DWORD s, const float* m)
{
    NCOUNT(kDev, 37);
    if (s >= 512 || !m)
        return kInvalidCall;
    memcpy(d->xf[s], m, sizeof(d->xf[s]));
    return S_OK;
}
HRESULT WINAPI D_GetTransform(Dev* d, DWORD s, float* m)
{
    NCOUNT(kDev, 38);
    if (s >= 512 || !m)
        return kInvalidCall;
    memcpy(m, d->xf[s], sizeof(d->xf[s]));
    return S_OK;
}
HRESULT WINAPI D_MultiplyTransform(Dev* d, DWORD s, const float* m)
{
    NCOUNT(kDev, 39);
    if (s >= 512 || !m)
        return kInvalidCall;
    float r[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
        {
            float v = 0;
            for (int k = 0; k < 4; ++k)
                v += d->xf[s][i * 4 + k] * m[k * 4 + j];
            r[i * 4 + j] = v;
        }
    memcpy(d->xf[s], r, sizeof(r));
    return S_OK;
}
HRESULT WINAPI D_SetViewport(Dev* d, const DWORD* v) { return NCOUNT(kDev, 40), v ? (memcpy(d->viewport, v, sizeof(d->viewport)), S_OK) : kInvalidCall; }
HRESULT WINAPI D_GetViewport(Dev* d, DWORD* v) { return NCOUNT(kDev, 41), v ? (memcpy(v, d->viewport, sizeof(d->viewport)), S_OK) : kInvalidCall; }
HRESULT WINAPI D_SetMaterial(Dev* d, const float* m) { return NCOUNT(kDev, 42), m ? (memcpy(d->material, m, sizeof(d->material)), S_OK) : kInvalidCall; }
HRESULT WINAPI D_GetMaterial(Dev* d, float* m) { return NCOUNT(kDev, 43), m ? (memcpy(m, d->material, sizeof(d->material)), S_OK) : kInvalidCall; }
HRESULT WINAPI D_SetLight(Dev* d, DWORD i, const DWORD* l)
{
    NCOUNT(kDev, 44);
    if (!l)
        return kInvalidCall;
    memcpy(d->lights[i].v, l, sizeof(Light::v));
    return S_OK;
}
HRESULT WINAPI D_GetLight(Dev* d, DWORD i, DWORD* l)
{
    NCOUNT(kDev, 45);
    auto it = d->lights.find(i);
    if (!l || it == d->lights.end())
        return kInvalidCall;
    memcpy(l, it->second.v, sizeof(Light::v));
    return S_OK;
}
HRESULT WINAPI D_LightEnable(Dev* d, DWORD i, BOOL on)
{
    NCOUNT(kDev, 46);
    auto it = d->lights.find(i);
    if (it == d->lights.end()) // (Direct3D 8 makes a default directional light for an index never set)
    {
        Light l = {};
        l.v[0] = 3 /* D3DLIGHT_DIRECTIONAL */;
        reinterpret_cast<float&>(l.v[1]) = reinterpret_cast<float&>(l.v[2]) = reinterpret_cast<float&>(l.v[3]) = 1.0f;
        reinterpret_cast<float&>(l.v[18]) = 1.0f; // Direction z
        it = d->lights.emplace(i, l).first;
    }
    it->second.on = on;
    return S_OK;
}
HRESULT WINAPI D_GetLightEnable(Dev* d, DWORD i, BOOL* on)
{
    NCOUNT(kDev, 47);
    auto it = d->lights.find(i);
    if (!on || it == d->lights.end())
        return kInvalidCall;
    *on = it->second.on;
    return S_OK;
}
HRESULT WINAPI D_SetClipPlane(Dev* d, DWORD i, const float* p) { return NCOUNT(kDev, 48), i < 32 && p ? (memcpy(d->clip[i], p, 16), S_OK) : kInvalidCall; }
HRESULT WINAPI D_GetClipPlane(Dev* d, DWORD i, float* p) { return NCOUNT(kDev, 49), i < 32 && p ? (memcpy(p, d->clip[i], 16), S_OK) : kInvalidCall; }
HRESULT WINAPI D_SetRenderState(Dev* d, DWORD s, DWORD v) { return NCOUNT(kDev, 50), s < 256 ? (d->rs[s] = v, S_OK) : kInvalidCall; }
HRESULT WINAPI D_GetRenderState(Dev* d, DWORD s, DWORD* v) { return NCOUNT(kDev, 51), s < 256 && v ? (*v = d->rs[s], S_OK) : kInvalidCall; }
HRESULT WINAPI D_BeginStateBlock(Dev*) { return NCOUNT(kDev, 52), S_OK; }
HRESULT WINAPI D_EndStateBlock(Dev* d, DWORD* token)
{
    NCOUNT(kDev, 53);
    if (!token)
        return kInvalidCall;
    *token = ++d->nextToken;
    d->blocks.insert(*token);
    return S_OK;
}
HRESULT WINAPI D_ApplyStateBlock(Dev* d, DWORD t) { return NCOUNT(kDev, 54), d->blocks.count(t) ? S_OK : kInvalidCall; }
HRESULT WINAPI D_CaptureStateBlock(Dev* d, DWORD t) { return NCOUNT(kDev, 55), d->blocks.count(t) ? S_OK : kInvalidCall; }
HRESULT WINAPI D_DeleteStateBlock(Dev* d, DWORD t) { return NCOUNT(kDev, 56), d->blocks.erase(t) ? S_OK : kInvalidCall; }
HRESULT WINAPI D_CreateStateBlock(Dev* d, DWORD, DWORD* token)
{
    NCOUNT(kDev, 57);
    if (!token)
        return kInvalidCall;
    *token = ++d->nextToken;
    d->blocks.insert(*token);
    return S_OK;
}
HRESULT WINAPI D_SetClipStatus(Dev* d, const DWORD* s) { return NCOUNT(kDev, 58), s ? (memcpy(d->clipStatus, s, 8), S_OK) : kInvalidCall; }
HRESULT WINAPI D_GetClipStatus(Dev* d, DWORD* s) { return NCOUNT(kDev, 59), s ? (memcpy(s, d->clipStatus, 8), S_OK) : kInvalidCall; }
HRESULT WINAPI D_GetTexture(Dev* d, DWORD stage, void** out)
{
    NCOUNT(kDev, 60);
    if (stage >= 8 || !out)
        return kInvalidCall;
    Ref(d->tex[stage]);
    *out = d->tex[stage];
    return S_OK;
}
HRESULT WINAPI D_SetTexture(Dev* d, DWORD stage, Obj* t)
{
    NCOUNT(kDev, 61);
    if (stage >= 8)
        return kInvalidCall;
    Ref(t), Unref(d->tex[stage]), d->tex[stage] = t;
    return S_OK;
}
HRESULT WINAPI D_GetTextureStageState(Dev* d, DWORD stage, DWORD s, DWORD* v)
{
    return NCOUNT(kDev, 62), stage < 8 && s < 32 && v ? (*v = d->tss[stage][s], S_OK) : kInvalidCall;
}
HRESULT WINAPI D_SetTextureStageState(Dev* d, DWORD stage, DWORD s, DWORD v)
{
    return NCOUNT(kDev, 63), stage < 8 && s < 32 ? (d->tss[stage][s] = v, S_OK) : kInvalidCall;
}
HRESULT WINAPI D_ValidateDevice(Dev*, DWORD* passes) { return NCOUNT(kDev, 64), passes ? (*passes = 1, S_OK) : kInvalidCall; }
HRESULT WINAPI D_GetInfo(Dev*, DWORD, void*, DWORD) { return NCOUNT(kDev, 65), S_FALSE; }
HRESULT WINAPI D_SetPaletteEntries(Dev*, UINT, const void*) { return NCOUNT(kDev, 66), S_OK; }
HRESULT WINAPI D_GetPaletteEntries(Dev*, UINT, void* e) { return NCOUNT(kDev, 67), e ? (memset(e, 0, 256 * 4), S_OK) : kInvalidCall; }
HRESULT WINAPI D_SetCurrentTexturePalette(Dev* d, UINT p) { return NCOUNT(kDev, 68), d->palette = p, S_OK; }
HRESULT WINAPI D_GetCurrentTexturePalette(Dev* d, UINT* p) { return NCOUNT(kDev, 69), p ? (*p = d->palette, S_OK) : kInvalidCall; }
HRESULT WINAPI D_DrawPrimitive(Dev*, DWORD, UINT, UINT) { return NCOUNT(kDev, 70), S_OK; }
HRESULT WINAPI D_DrawIndexedPrimitive(Dev*, DWORD, UINT, UINT, UINT, UINT) { return NCOUNT(kDev, 71), S_OK; }
HRESULT WINAPI D_DrawPrimitiveUP(Dev*, DWORD, UINT, const void*, UINT) { return NCOUNT(kDev, 72), S_OK; }
HRESULT WINAPI D_DrawIndexedPrimitiveUP(Dev*, DWORD, UINT, UINT, UINT, const void*, DWORD, const void*, UINT) { return NCOUNT(kDev, 73), S_OK; }
HRESULT WINAPI D_ProcessVertices(Dev*, UINT, UINT, UINT, void*, DWORD) { return NCOUNT(kDev, 74), S_OK; }
// a declaration's length: up to and with D3DVSD_END (0xFFFFFFFF); a function's: up to and with its end token 0x0000FFFF
size_t TokenBytes(const DWORD* t, DWORD end)
{
    size_t n = 0;
    while (t && n < 65536 && t[n] != end)
        ++n;
    return t ? (n + 1) * 4 : 0;
}
HRESULT WINAPI D_CreateVertexShader(Dev* d, const DWORD* decl, const DWORD* fn, DWORD* handle, DWORD)
{
    NCOUNT(kDev, 75);
    if (!decl || !handle)
        return kInvalidCall;
    const DWORD h = (++d->nextShader << 1) | 1; // (odd: an FVF code is never; Direct3D 8 tells the two apart by that bit)
    d->vshaders[h] = {std::string(reinterpret_cast<const char*>(decl), TokenBytes(decl, 0xFFFFFFFF)),
                      std::string(reinterpret_cast<const char*>(fn), TokenBytes(fn, 0x0000FFFF))};
    *handle = h;
    return S_OK;
}
HRESULT WINAPI D_SetVertexShader(Dev* d, DWORD h) { return NCOUNT(kDev, 76), d->vs = h, S_OK; }
HRESULT WINAPI D_GetVertexShader(Dev* d, DWORD* h) { return NCOUNT(kDev, 77), h ? (*h = d->vs, S_OK) : kInvalidCall; }
HRESULT WINAPI D_DeleteVertexShader(Dev* d, DWORD h) { return NCOUNT(kDev, 78), d->vshaders.erase(h) ? S_OK : kInvalidCall; }
HRESULT WINAPI D_SetVertexShaderConstant(Dev* d, DWORD reg, const void* c, DWORD n)
{
    NCOUNT(kDev, 79);
    if (!c || reg + n > 256)
        return kInvalidCall;
    memcpy(d->vsc[reg], c, static_cast<size_t>(n) * 16);
    return S_OK;
}
HRESULT WINAPI D_GetVertexShaderConstant(Dev* d, DWORD reg, void* c, DWORD n)
{
    NCOUNT(kDev, 80);
    if (!c || reg + n > 256)
        return kInvalidCall;
    memcpy(c, d->vsc[reg], static_cast<size_t>(n) * 16);
    return S_OK;
}
HRESULT ShaderBytes(const std::string* s, void* data, DWORD* size)
{
    if (!s || !size)
        return kInvalidCall;
    const DWORD have = *size;
    *size = static_cast<DWORD>(s->size());
    if (!data)
        return S_OK;
    if (have < s->size())
        return kMoreData;
    memcpy(data, s->data(), s->size());
    return S_OK;
}
HRESULT WINAPI D_GetVertexShaderDeclaration(Dev* d, DWORD h, void* data, DWORD* size)
{
    NCOUNT(kDev, 81);
    auto it = d->vshaders.find(h);
    return ShaderBytes(it == d->vshaders.end() ? nullptr : &it->second.first, data, size);
}
HRESULT WINAPI D_GetVertexShaderFunction(Dev* d, DWORD h, void* data, DWORD* size)
{
    NCOUNT(kDev, 82);
    auto it = d->vshaders.find(h);
    return ShaderBytes(it == d->vshaders.end() ? nullptr : &it->second.second, data, size);
}
HRESULT WINAPI D_SetStreamSource(Dev* d, UINT n, Obj* vb, UINT stride)
{
    NCOUNT(kDev, 83);
    if (n >= 16)
        return kInvalidCall;
    Ref(vb), Unref(d->stream[n]), d->stream[n] = vb, d->stride[n] = stride;
    return S_OK;
}
HRESULT WINAPI D_GetStreamSource(Dev* d, UINT n, void** vb, UINT* stride)
{
    NCOUNT(kDev, 84);
    if (n >= 16 || !vb || !stride)
        return kInvalidCall;
    Ref(d->stream[n]);
    *vb = d->stream[n], *stride = d->stride[n];
    return S_OK;
}
HRESULT WINAPI D_SetIndices(Dev* d, Obj* ib, UINT base)
{
    NCOUNT(kDev, 85);
    Ref(ib), Unref(d->ib), d->ib = ib, d->baseVertex = base;
    return S_OK;
}
HRESULT WINAPI D_GetIndices(Dev* d, void** ib, UINT* base)
{
    NCOUNT(kDev, 86);
    if (!ib || !base)
        return kInvalidCall;
    Ref(d->ib);
    *ib = d->ib, *base = d->baseVertex;
    return S_OK;
}
HRESULT WINAPI D_CreatePixelShader(Dev* d, const DWORD* fn, DWORD* handle)
{
    NCOUNT(kDev, 87);
    if (!fn || !handle)
        return kInvalidCall;
    const DWORD h = ++d->nextShader << 1;
    d->pshaders[h] = std::string(reinterpret_cast<const char*>(fn), TokenBytes(fn, 0x0000FFFF));
    *handle = h;
    return S_OK;
}
HRESULT WINAPI D_SetPixelShader(Dev* d, DWORD h) { return NCOUNT(kDev, 88), d->ps = h, S_OK; }
HRESULT WINAPI D_GetPixelShader(Dev* d, DWORD* h) { return NCOUNT(kDev, 89), h ? (*h = d->ps, S_OK) : kInvalidCall; }
HRESULT WINAPI D_DeletePixelShader(Dev* d, DWORD h) { return NCOUNT(kDev, 90), d->pshaders.erase(h) ? S_OK : kInvalidCall; }
HRESULT WINAPI D_SetPixelShaderConstant(Dev* d, DWORD reg, const void* c, DWORD n)
{
    NCOUNT(kDev, 91);
    if (!c || reg + n > 32)
        return kInvalidCall;
    memcpy(d->psc[reg], c, static_cast<size_t>(n) * 16);
    return S_OK;
}
HRESULT WINAPI D_GetPixelShaderConstant(Dev* d, DWORD reg, void* c, DWORD n)
{
    NCOUNT(kDev, 92);
    if (!c || reg + n > 32)
        return kInvalidCall;
    memcpy(c, d->psc[reg], static_cast<size_t>(n) * 16);
    return S_OK;
}
HRESULT WINAPI D_GetPixelShaderFunction(Dev* d, DWORD h, void* data, DWORD* size)
{
    NCOUNT(kDev, 93);
    auto it = d->pshaders.find(h);
    return ShaderBytes(it == d->pshaders.end() ? nullptr : &it->second, data, size);
}
HRESULT WINAPI D_DrawRectPatch(Dev*, UINT, const float*, const void*) { return NCOUNT(kDev, 94), S_OK; }
HRESULT WINAPI D_DrawTriPatch(Dev*, UINT, const float*, const void*) { return NCOUNT(kDev, 95), S_OK; }
HRESULT WINAPI D_DeletePatch(Dev*, UINT) { return NCOUNT(kDev, 96), S_OK; }

#define F(x) reinterpret_cast<void*>(x)
void* g_devVt[97] = {
    F(D_QueryInterface), F(D_AddRef), F(D_Release), F(D_TestCooperativeLevel), F(D_GetAvailableTextureMem), F(D_ResourceManagerDiscardBytes),
    F(D_GetDirect3D), F(D_GetDeviceCaps), F(D_GetDisplayMode), F(D_GetCreationParameters), F(D_SetCursorProperties), F(D_SetCursorPosition),
    F(D_ShowCursor), F(D_CreateAdditionalSwapChain), F(D_Reset), F(D_Present), F(D_GetBackBuffer), F(D_GetRasterStatus), F(D_SetGammaRamp),
    F(D_GetGammaRamp), F(D_CreateTexture), F(D_CreateVolumeTexture), F(D_CreateCubeTexture), F(D_CreateVertexBuffer), F(D_CreateIndexBuffer),
    F(D_CreateRenderTarget), F(D_CreateDepthStencilSurface), F(D_CreateImageSurface), F(D_CopyRects), F(D_UpdateTexture), F(D_GetFrontBuffer),
    F(D_SetRenderTarget), F(D_GetRenderTarget), F(D_GetDepthStencilSurface), F(D_BeginScene), F(D_EndScene), F(D_Clear), F(D_SetTransform),
    F(D_GetTransform), F(D_MultiplyTransform), F(D_SetViewport), F(D_GetViewport), F(D_SetMaterial), F(D_GetMaterial), F(D_SetLight),
    F(D_GetLight), F(D_LightEnable), F(D_GetLightEnable), F(D_SetClipPlane), F(D_GetClipPlane), F(D_SetRenderState), F(D_GetRenderState),
    F(D_BeginStateBlock), F(D_EndStateBlock), F(D_ApplyStateBlock), F(D_CaptureStateBlock), F(D_DeleteStateBlock), F(D_CreateStateBlock),
    F(D_SetClipStatus), F(D_GetClipStatus), F(D_GetTexture), F(D_SetTexture), F(D_GetTextureStageState), F(D_SetTextureStageState),
    F(D_ValidateDevice), F(D_GetInfo), F(D_SetPaletteEntries), F(D_GetPaletteEntries), F(D_SetCurrentTexturePalette),
    F(D_GetCurrentTexturePalette), F(D_DrawPrimitive), F(D_DrawIndexedPrimitive), F(D_DrawPrimitiveUP), F(D_DrawIndexedPrimitiveUP),
    F(D_ProcessVertices), F(D_CreateVertexShader), F(D_SetVertexShader), F(D_GetVertexShader), F(D_DeleteVertexShader),
    F(D_SetVertexShaderConstant), F(D_GetVertexShaderConstant), F(D_GetVertexShaderDeclaration), F(D_GetVertexShaderFunction),
    F(D_SetStreamSource), F(D_GetStreamSource), F(D_SetIndices), F(D_GetIndices), F(D_CreatePixelShader), F(D_SetPixelShader),
    F(D_GetPixelShader), F(D_DeletePixelShader), F(D_SetPixelShaderConstant), F(D_GetPixelShaderConstant), F(D_GetPixelShaderFunction),
    F(D_DrawRectPatch), F(D_DrawTriPatch), F(D_DeletePatch)};
#define RES_SLOTS F(R_QueryInterface), F(R_AddRef), F(R_Release), F(R_GetDevice), F(R_SetPrivateData), F(R_GetPrivateData), F(R_FreePrivateData)
#define RES_TAIL F(R_SetPriority), F(R_GetPriority), F(R_PreLoad), F(R_GetType)
#define BASETEX_TAIL F(T_SetLOD), F(T_GetLOD), F(T_GetLevelCount)
void* g_texVt[19] = {RES_SLOTS, RES_TAIL, BASETEX_TAIL, F(Tex_GetLevelDesc), F(Tex_GetSurfaceLevel), F(Tex_LockRect), F(Tex_UnlockRect), F(Tex_AddDirtyRect)};
void* g_cubeVt[19] = {RES_SLOTS,           RES_TAIL,          BASETEX_TAIL,          F(Cube_GetLevelDesc),
                      F(Cube_GetCubeMapSurface), F(Cube_LockRect), F(Cube_UnlockRect), F(Cube_AddDirtyRect)};
void* g_volTexVt[19] = {RES_SLOTS,          RES_TAIL,          BASETEX_TAIL,       F(VolTex_GetLevelDesc),
                        F(VolTex_GetVolumeLevel), F(VolTex_LockBox), F(VolTex_UnlockBox), F(VolTex_AddDirtyBox)};
void* g_vbVt[14] = {RES_SLOTS, RES_TAIL, F(B_Lock), F(B_Unlock), F(VB_GetDesc)};
void* g_ibVt[14] = {RES_SLOTS, RES_TAIL, F(B_Lock), F(B_Unlock), F(IB_GetDesc)};
void* g_surfVt[11] = {RES_SLOTS, F(S_GetContainer), F(Surf_GetDesc), F(Surf_LockRect), F(Surf_UnlockRect)};
void* g_volVt[11] = {RES_SLOTS, F(S_GetContainer), F(Vol_GetDesc), F(Vol_LockBox), F(Vol_UnlockBox)};
void* g_swapVt[5] = {F(R_QueryInterface), F(R_AddRef), F(R_Release), F(Swap_Present), F(Swap_GetBackBuffer)};
#undef F
#undef RES_SLOTS
#undef RES_TAIL
#undef BASETEX_TAIL

void** VtOf(Kind k)
{
    switch (k)
    {
    case kTex: return g_texVt;
    case kCube: return g_cubeVt;
    case kVolTex: return g_volTexVt;
    case kSurf: return g_surfVt;
    case kVol: return g_volVt;
    case kVB: return g_vbVt;
    case kIB: return g_ibVt;
    case kSwap: return g_swapVt;
    default: return g_devVt;
    }
}
} // namespace

HRESULT Create(void* d3d, UINT adapter, DWORD type, HWND wnd, DWORD flags, void* pp, void** out)
{
    if (!out || !pp || !d3d)
        return kInvalidCall;
    Dev* d = new (std::nothrow) Dev();
    if (!d)
        return E_OUTOFMEMORY;
    ++g_alive;
    d->vt = g_devVt;
    d->d3d = d3d;
    reinterpret_cast<UnkFn>((*static_cast<void***>(d3d))[1])(d3d); // (the device holds its IDirect3D8, as Direct3D 8's does)
    d->adapter = adapter, d->devType = type, d->focus = wnd, d->flags = flags;
    memcpy(d->pp, pp, sizeof(d->pp));
    for (auto& m : d->xf)
        Identity(m);
    if (!MakeImplicit(d))
    {
        DestroyDev(d);
        return E_OUTOFMEMORY;
    }
    memcpy(pp, d->pp, sizeof(d->pp)); // (the sizes and format filled in, as Direct3D does)
    // the x87 precision as Direct3D leaves it: without D3DCREATE_FPU_PRESERVE (0x2; dacom.ini [RenderPipeline], decomp RP8\RP8.cpp:2609-2627)
    // its CreateDevice sets single precision on the calling thread (tools\bench\classic\drawer8.cpp's FLBENCH_FPU probe). Without it the
    // game's layout ran at the CRT's 53 bits on the world: menu_pages at 1280x800, 9 Dec, coordinates off in the 6th digit (62.3676 for 62.3677)
    if (!(flags & 0x2))
    {
        unsigned cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    *out = d;
    Log("nulldev: the null Direct3D 8 device %p for window %p, back buffer %ux%u format %u, depth stencil %s", static_cast<void*>(d), wnd,
        d->pp[0], d->pp[1], d->pp[2], d->autoDs ? "automatic" : "none");
    return S_OK;
}

bool Is(const void* device) { return device && *static_cast<void* const*>(device) == static_cast<void*>(g_devVt); }

void Report(std::string& o)
{
    char line[160];
    sprintf_s(line, "nulldev objects=%ld lock_bytes=%llu", g_alive, g_bytes);
    o += line;
    for (int k = 0; k < kKinds; ++k)
    {
        std::string row;
        for (int s = 0; s < 97; ++s)
            if (g_calls[k][s])
            {
                sprintf_s(line, " %d:%u", s, g_calls[k][s]);
                row += line;
            }
        if (!row.empty())
            o += std::string(" | ") + kKindName[k] + row;
    }
    o += "\n";
}
} // namespace nulldev
