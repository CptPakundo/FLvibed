// HUD 2's new renderer's blocks drawn from MANAGED vertex buffers, host-free (render_blocks.h says what and why).
#include "render_blocks.h"
#include "render_state.h"

#include <algorithm>
#include <cstring>

namespace renderblocks
{
namespace
{
template <typename R, typename... A> R Vt(void* obj, int slot, A... a)
{
    using F = R(__stdcall*)(void*, A...);
    return reinterpret_cast<F>((*static_cast<void***>(obj))[slot])(obj, a...);
}
bool Ok(long hr) { return hr >= 0; }
void Rel(void*& o)
{
    if (o)
        Vt<unsigned long>(o, 2);
    o = nullptr;
}
// IDirect3DDevice8 slots (d3d8.h order), the buffer's and the texture's Lock / Unlock
enum : int
{
    GetDeviceCaps = 7, CreateTexture = 20, CreateVertexBuffer = 23, GetDepthStencilSurface = 33, GetTransform = 38, SetViewport = 40, GetViewport = 41, SetRenderState = 50, GetRenderState = 51,
    GetTexture = 60, SetTexture = 61, GetTextureStageState = 62, SetTextureStageState = 63, DrawPrimitive = 70, DrawPrimitiveUP = 72,
    SetVertexShader = 76, SetStreamSource = 83, SetPixelShader = 88, VbLock = 11, VbUnlock = 12, TxLockRect = 16, TxUnlockRect = 17,
};
constexpr unsigned long kManaged = 1, kWriteOnly = 8, kA8R8G8B8 = 21, kA8L8 = 51;
constexpr uint32_t kMost = 1u << 20; // vertices a layer at most
constexpr uint32_t kSsaa = 0x41415353u; // MAKEFOURCC('S','S','A','A'): dxwrapper's transparency supersampling (hud2_kit_d3d8.cpp)

void Put(Vtx* d, const Vtx* s, uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i)
        d[i] = {s[i].x - 0.5f, s[i].y - 0.5f, s[i].z, s[i].rhw, s[i].col, s[i].u, s[i].v};
}
using How = Gpu::How;
uint32_t StrideOf(How h) { return h == How::Over ? kOverStride : h == How::Lit ? kLitStride : kStride; }
uint32_t FvfOf(How h) { return h == How::Over ? kOverFvf : h == How::Lit ? kLitFvf : kFvf; }
// the light map's light at (u, v), its coats together, laid into a vertex's colour as stage 1 would (bilinear, clamped)
uint32_t Bake(const Light& l, float u, float v, uint32_t col)
{
    const float x = u * static_cast<float>(l.w) - 0.5f, y = v * static_cast<float>(l.h) - 0.5f;
    const int x0 = static_cast<int>(x < 0 ? 0 : x), y0 = static_cast<int>(y < 0 ? 0 : y);
    const float fx = x < 0 ? 0 : x - static_cast<float>(x0), fy = y < 0 ? 0 : y - static_cast<float>(y0);
    float c[4] = {}; // (blue, green, red of the first coat; the alpha of all)
    for (int k = 0; k < 4; ++k)
    {
        const int px = x0 + (k & 1), py = y0 + (k >> 1);
        const size_t at = static_cast<size_t>(py < l.h ? py : l.h - 1) * static_cast<size_t>(l.w) + static_cast<size_t>(px < l.w ? px : l.w - 1);
        const float w = (k & 1 ? fx : 1 - fx) * (k >> 1 ? fy : 1 - fy);
        for (int s = 0; s < 3; ++s)
            c[s] += w * static_cast<float>(l.texels[0][at] >> (8 * s) & 0xFF) / 255.0f;
        for (int t = 0; t < kCoats; ++t)
            c[3] += l.texels[t] ? w * 2 * static_cast<float>(l.texels[t][at] >> 24) / 255.0f : 0.0f;
    }
    uint32_t out = 0;
    for (int s = 0; s < 4; ++s)
    {
        const float q = static_cast<float>(col >> (8 * s) & 0xFF) * c[s] + 0.5f;
        out |= static_cast<uint32_t>(q < 255 ? q : 255.0f) << (8 * s);
    }
    return out;
}
// n vertices of layer li into d in a buffer's form; `of`, `from`: whose they are (Block::of; none: the map's first texel, a plain light)
void Put(Gpu& g, const Frame& f, int li, How how, uint8_t* d, const Vtx* s, uint32_t n, const void* of, uint32_t from)
{
    Vtx* plain = reinterpret_cast<Vtx*>(d);
    if (how == How::Plain)
        return Put(plain, s, n);
    if (how == How::Over)
    {
        OverVtx* over = reinterpret_cast<OverVtx*>(d);
        const float side = static_cast<float>(static_cast<int>(f.wash.over.side * static_cast<float>(f.H) + 0.5f));
        for (uint32_t i = 0; i < n; ++i)
        {
            Put(&over[i].v, s + i, 1), over[i].v.col = (s[i].col & 0xFF000000u) | (f.wash.over.weights & 0xFFFFFFu);
            for (int k = 0; k < 3; ++k)
                over[i].at[k][0] = (s[i].x + (k == 1 ? -side : k == 2 ? side : 0.0f)) / static_cast<float>(f.W), over[i].at[k][1] = s[i].y / static_cast<float>(f.H);
        }
        return;
    }
    LitVtx* lit = reinterpret_cast<LitVtx*>(d);
    g.uv.assign(2 * static_cast<size_t>(n), 0.0f);
    if (of)
        f.light.uv(f.light.ctx, of, li, from, n, g.uv.data());
    for (uint32_t i = 0; i < n; ++i)
    {
        const float u = g.uv[2 * static_cast<size_t>(i)], v = g.uv[2 * static_cast<size_t>(i) + 1];
        Put(how == How::Lit ? &lit[i].v : plain + i, s + i, 1);
        if (how == How::Lit)
            lit[i].lu = u, lit[i].lv = v;
        else
            plain[i].col = Bake(f.light, u, v, s[i].col);
    }
}
// the light map's textures brought up to its texels; false: the device made or locked none
bool LightTextures(Gpu& g, const Light& l)
{
    for (int c = 0; c < kCoats; ++c)
    {
        Gpu::Map& m = g.light[c];
        if (!l.texels[c]) // (a further coat no light needed yet: no texture, and no run reads it)
            continue;
        if (m.tex && (m.w != l.w || m.h != l.h))
            Rel(m.tex);
        if (!m.tex)
        {
            m.filled = false, m.w = l.w, m.h = l.h;
            if (!Ok(Vt<long>(g.dev, CreateTexture, static_cast<unsigned>(l.w), static_cast<unsigned>(l.h), 1u, 0ul, kA8R8G8B8, kManaged, &m.tex)) || !m.tex)
                return m.tex = nullptr, false;
        }
        if (m.filled && m.version == l.version[c] && m.from == l.ctx)
            continue;
        long box[4] = {0, 0, l.w, l.h};
        int ch[4] = {};
        const bool part = m.filled && l.changed && m.from == l.ctx && l.changed(l.ctx, c, m.version, ch) && ch[0] >= 0 && ch[1] >= 0 && ch[2] <= l.w && ch[3] <= l.h;
        if (part && (ch[0] >= ch[2] || ch[1] >= ch[3]))
        {
            m.version = l.version[c];
            continue;
        }
        for (int i = 0; i < 4 && part; ++i)
            box[i] = ch[i];
        struct
        {
            int pitch;
            uint8_t* bits;
        } lr = {};
        if (!Ok(Vt<long>(m.tex, TxLockRect, 0u, static_cast<void*>(&lr), part ? static_cast<const void*>(box) : static_cast<const void*>(nullptr), 0ul)) || !lr.bits)
            return m.filled = false, false;
        const size_t row = static_cast<size_t>(box[2] - box[0]) * 4;
        for (long y = box[1]; y < box[3]; ++y)
            memcpy(lr.bits + static_cast<size_t>(y - box[1]) * lr.pitch, l.texels[c] + static_cast<size_t>(y) * l.w + box[0], row);
        Vt<long>(m.tex, TxUnlockRect, 0u);
        m.filled = true, m.version = l.version[c], m.from = l.ctx;
        g.last.lightBytes += static_cast<uint64_t>(row) * static_cast<uint64_t>(box[3] - box[1]);
    }
    return true;
}

bool Texture(Gpu& g, const Frame& f)
{
    if (!f.texels || f.texW <= 0 || f.texH <= 0)
        return g.why = "no texture", false;
    if (g.tex && (g.texW != f.texW || g.texH != f.texH))
        Rel(g.tex), g.texFilled = false;
    if (!g.tex)
    {
        g.texFilled = false;
        if (!Ok(Vt<long>(g.dev, CreateTexture, static_cast<unsigned>(f.texW), static_cast<unsigned>(f.texH), 1u, 0ul, kA8R8G8B8, kManaged, &g.tex)) || !g.tex)
            return g.tex = nullptr, g.why = "the device made no texture", false;
        g.texW = f.texW, g.texH = f.texH;
    }
    if (g.texFilled && g.texVersion == f.texVersion && g.texFrom == f.texCtx)
        return true;
    // the boxes to write: what changed since the version held, else the whole
    int ch[2][4] = {};
    auto inside = [&](const int* b) { return b[0] >= 0 && b[1] >= 0 && b[2] <= f.texW && b[3] <= f.texH; };
    if (!(g.texFilled && f.texChanged && f.texCtx == g.texFrom && f.texChanged(f.texCtx, g.texVersion, ch) && inside(ch[0]) && inside(ch[1])))
    {
        ch[0][0] = ch[0][1] = 0, ch[0][2] = f.texW, ch[0][3] = f.texH;
        ch[1][0] = ch[1][1] = ch[1][2] = ch[1][3] = 0;
    }
    for (const int* b : {ch[0], ch[1]})
    {
        if (b[0] >= b[2] || b[1] >= b[3]) // (nothing written there since)
            continue;
        struct
        {
            int pitch;
            uint8_t* bits;
        } lr = {};
        const long box[4] = {b[0], b[1], b[2], b[3]}; // (a RECT: left, top, right, bottom)
        const bool whole = !b[0] && !b[1] && b[2] == f.texW && b[3] == f.texH;
        if (!Ok(Vt<long>(g.tex, TxLockRect, 0u, static_cast<void*>(&lr), whole ? static_cast<const void*>(nullptr) : static_cast<const void*>(box), 0ul)) ||
            !lr.bits)
            return g.texFilled = false, g.why = "the texture would not lock", false;
        const size_t row = static_cast<size_t>(b[2] - b[0]) * 4;
        for (int y = b[1]; y < b[3]; ++y)
            memcpy(lr.bits + static_cast<size_t>(y - b[1]) * lr.pitch, f.texels + static_cast<size_t>(y) * f.texW + b[0], row);
        Vt<long>(g.tex, TxUnlockRect, 0u);
        ++g.last.texUploads, g.last.texBytes += static_cast<uint64_t>(row) * static_cast<uint64_t>(b[3] - b[1]);
    }
    g.texFilled = true, g.texVersion = f.texVersion, g.texFrom = f.texCtx;
    return true;
}

// the frame's sheet brought up to its bands; false: the frame has none, or the device made or locked none (g.sheetWhy: never asked again)
bool SheetTexture(Gpu& g, const Sheet& s)
{
    if (s.w <= 0 || s.h <= 0 || *g.sheetWhy)
        return false;
    if (g.sheet && (g.sheetW != s.w || g.sheetH != s.h))
        Rel(g.sheet);
    if (!g.sheet)
    {
        memset(g.sheetHolds, 0, sizeof g.sheetHolds);
        if (!Ok(Vt<long>(g.dev, CreateTexture, static_cast<unsigned>(s.w), static_cast<unsigned>(s.h), 1u, 0ul, kA8L8, kManaged, &g.sheet)) || !g.sheet)
            return g.sheet = nullptr, g.sheetWhy = "the device made no A8L8 texture", false;
        g.sheetW = s.w, g.sheetH = s.h;
    }
    for (int i = 0; i < kBands; ++i)
    {
        const Band& b = s.bands[i];
        if (!b.stamp || b.stamp == g.sheetHolds[i] || !b.texels || b.w < 1 || b.w > s.w || b.h < 1 || b.h > b.rows || b.y < 0 || b.y + b.rows > s.h)
            continue;
        struct
        {
            int pitch;
            uint8_t* bits;
        } lr = {};
        const long box[4] = {0, b.y, s.w, b.y + b.rows};
        if (!Ok(Vt<long>(g.sheet, TxLockRect, 0u, static_cast<void*>(&lr), static_cast<const void*>(box), 0ul)) || !lr.bits)
            return Rel(g.sheet), g.sheetWhy = "the A8L8 texture would not lock", false;
        const size_t row = static_cast<size_t>(s.w) * sizeof(uint16_t), put = static_cast<size_t>(b.w) * sizeof(uint16_t);
        for (int y = 0; y < b.rows; ++y)
        {
            uint8_t* to = lr.bits + static_cast<size_t>(y) * lr.pitch;
            if (y < b.h)
                memcpy(to, b.texels + static_cast<size_t>(y) * b.w, put), memset(to + put, 0, row - put);
            else
                memset(to, 0, row);
        }
        Vt<long>(g.sheet, TxUnlockRect, 0u);
        g.sheetHolds[i] = b.stamp;
        ++g.last.texUploads, g.last.texBytes += static_cast<uint64_t>(row) * static_cast<uint64_t>(b.rows);
    }
    return true;
}

// layer li's buffer brought up to its blocks; false: refused (its kept runs are sent this frame instead). `how`: its vertices'
// form
bool Layout(Gpu& g, int li, const Layer& l, const Frame& f, How how = How::Plain)
{
    Gpu::Buf& b = g.layer[li];
    const uint32_t stride = StrideOf(how);
    if (StrideOf(b.how) != stride) // (another form's buffer: its vertices would not fit)
        Rel(b.vb), b.cap = 0, b.valid = false;
    const uint32_t lightVersion = how == How::Baked  ? f.light.version[0] + f.light.version[1] + f.light.version[2]
                                  : how == How::Over ? ((f.wash.over.weights * 31u + static_cast<uint32_t>(f.W)) * 65599u + static_cast<uint32_t>(f.H)) * 31u + static_cast<uint32_t>(f.wash.over.side * 65536.0f)
                                                     : 0;
    if (b.how != how || b.lightVersion != lightVersion)
        b.valid = false, b.how = how, b.lightVersion = lightVersion;
    uint64_t total = 0;
    for (int i = 0; i < l.nBlocks; ++i)
        total += l.blocks[i].n;
    if (total > kMost)
        return b.valid = false, g.why = "a layer over its vertex cap", false;
    const uint32_t n = static_cast<uint32_t>(total);
    bool same = b.valid && b.held.size() == static_cast<size_t>(l.nBlocks);
    for (int i = 0; same && i < l.nBlocks; ++i)
        same = b.held[static_cast<size_t>(i)].id == l.blocks[i].id && b.held[static_cast<size_t>(i)].n == l.blocks[i].n;
    if (same) // (the same blocks: only those whose stamp moved are written, each its own range)
    {
        for (int i = 0; i < l.nBlocks; ++i)
        {
            Gpu::Held& h = b.held[static_cast<size_t>(i)];
            if (h.stamp == l.blocks[i].stamp)
                continue;
            if (h.n)
            {
                uint8_t* p = nullptr;
                if (!Ok(Vt<long>(b.vb, VbLock, h.at * stride, h.n * stride, &p, 0ul)) || !p)
                    return b.valid = false, g.why = "a buffer would not lock", false;
                Put(g, f, li, how, p, l.blocks[i].v, h.n, l.blocks[i].of, l.blocks[i].from);
                Vt<long>(b.vb, VbUnlock);
                g.last.keptBytes += static_cast<uint64_t>(h.n) * stride;
            }
            h.stamp = l.blocks[i].stamp;
            ++g.last.blockWrites;
        }
        return true;
    }
    // (laid out again: the blocks before the first that differs stand where they stood, and are not written again)
    size_t stay = 0;
    uint32_t stayN = 0;
    if (b.valid && b.vb && b.cap >= n)
        for (; stay < b.held.size() && stay < static_cast<size_t>(l.nBlocks); ++stay)
        {
            const Gpu::Held& h = b.held[stay];
            if (h.id != l.blocks[stay].id || h.n != l.blocks[stay].n || h.stamp != l.blocks[stay].stamp)
                break;
            stayN += h.n;
        }
    b.valid = false, b.held.resize(stay);
    if (n && (!b.vb || b.cap < n))
    {
        Rel(b.vb), b.cap = 0;
        uint32_t c = 4096;
        while (c < n + n / 4)
            c *= 2;
        if (!Ok(Vt<long>(g.dev, CreateVertexBuffer, c * stride, kWriteOnly, static_cast<unsigned long>(FvfOf(how)), kManaged, &b.vb)) || !b.vb)
            return b.vb = nullptr, g.why = "the device made no vertex buffer", false;
        b.cap = c;
    }
    uint8_t* p = nullptr;
    const uint32_t fresh = n - stayN;
    if (fresh && (!Ok(Vt<long>(b.vb, VbLock, stayN * stride, fresh * stride, &p, 0ul)) || !p))
        return g.why = "a buffer would not lock", false;
    uint32_t at = stayN;
    for (int i = static_cast<int>(stay); i < l.nBlocks; ++i)
    {
        const uint32_t k = l.blocks[i].n;
        if (k)
            Put(g, f, li, how, p + static_cast<size_t>(at - stayN) * stride, l.blocks[i].v, k, l.blocks[i].of, l.blocks[i].from);
        b.held.push_back({l.blocks[i].id, l.blocks[i].stamp, k, at});
        at += k;
    }
    if (fresh)
        Vt<long>(b.vb, VbUnlock);
    b.valid = true, b.n = n;
    ++g.last.layouts, g.last.keptBytes += static_cast<uint64_t>(fresh) * stride;
    return true;
}

// The caps the wash-out pass needs, read once per device: D3DCAPS8 (53 DWORDs, d3d8caps.h order) PrimitiveMiscCaps [8],
// SrcBlendCaps [11], DestBlendCaps [12], AlphaCmpCaps [13], TextureOpCaps [36] (tools\bench\classic\lumgpu8.cpp reads the same);
// FVFCaps [35], MaxTextureBlendStages [37], MaxSimultaneousTextures [38] for the light map
const Gpu::Caps& CapsOf(Gpu& g)
{
    if (!g.caps.read)
    {
        unsigned long c[64] = {};
        g.caps.read = true;
        g.caps.ok = Ok(Vt<long>(g.dev, GetDeviceCaps, static_cast<void*>(c)));
        g.caps.misc = c[8], g.caps.srcBlend = c[11], g.caps.dstBlend = c[12], g.caps.alphaCmp = c[13], g.caps.texOps = c[36];
        g.caps.fvf = c[35], g.caps.stages = c[37], g.caps.textures = c[38];
        g.caps.maxTexW = c[22], g.caps.maxTexH = c[23]; // (MaxTextureWidth, MaxTextureHeight: SheetMost)
    }
    return g.caps;
}
// The device multiplies the light map in: two textures at once, two coordinate sets (D3DFVFCAPS_TEXCOORDCOUNTMASK 0xFFFF),
// stage 1's MODULATE and MODULATE2X (0x8, 0x10), and a stage past it for a run's own alpha (SELECTARG2 0x4)
bool Lights(const Gpu::Caps& c) { return c.ok && c.textures >= 2 && (c.fvf & 0xFFFF) >= 2 && c.stages >= 3 && (c.texOps & 0x1C) == 0x1C; }
// The device draws the wash-out pass's fallback (Wash::ceiling): the alpha test GREATEREQUAL (D3DPCMPCAPS 0x40), stage 0 SELECTARG1 and
// MODULATE (D3DTEXOPCAPS 0x2, 0x8), both factors ONE (D3DPBLENDCAPS 0x2) and MIN (D3DPMISCCAPS_BLENDOP 0x800). Anything it cannot say yes to: no.
bool Ceils(const Gpu::Caps& c)
{
    return c.ok && (c.alphaCmp & 0x40) && (c.texOps & 0xA) == 0xA && (c.srcBlend & 0x2) && (c.dstBlend & 0x2) && (c.misc & 0x800);
}

// The pass over the copy (Over; h2_wash.h NavyK says the arithmetic, tools\bench\classic\lumgpu8.cpp NavyStates proves it on
// the device): the copy on stages 0 (a pixel's left), 1 (its right), 2 and 7 (itself), the frame's texture on stage 6 for the
// alpha test. Every stage state it moves past the ones render_state.h keeps is read first (one refused: false, nothing moved) and
// put back. No argument carries a COMPLEMENT and no factor of a MULTIPLYADD any modifier: dgVoodoo 2.54 drops them there and reads the
// bare colour.
struct Stage
{
    unsigned long st, type, val;
};
constexpr unsigned long kCur = 1, kTexA = 2, kTf = 3, kTemp = 5, kAlpha = 0x20; // D3DTA: CURRENT, TEXTURE, TFACTOR, TEMP, ALPHAREPLICATE
constexpr Stage kOver[] = {
    {0, 1, 2}, {0, 2, kTexA}, {0, 4, 2}, {0, 5, 2}, {0, 11, 2},                                        // SELECTARG1(left)
    {1, 1, 7}, {1, 2, kTexA}, {1, 3, kCur}, {1, 4, 2}, {1, 5, kCur},                                   // ADD(right, current)
    {1, 11, 3}, {1, 13, 3}, {1, 14, 3}, {1, 16, 2}, {1, 17, 2}, {1, 18, 0}, {1, 24, 0},
    {2, 1, 25}, {2, 26, kTf | kAlpha}, {2, 2, kTexA}, {2, 3, kCur}, {2, 4, 2}, {2, 5, kCur},           // MULTIPLYADD(A, the pixel, current)
    {2, 11, 1}, {2, 13, 3}, {2, 14, 3}, {2, 16, 2}, {2, 17, 2}, {2, 18, 0}, {2, 24, 0},
    {3, 1, 24}, {3, 2, kCur}, {3, 3, 0}, {3, 4, 2}, {3, 5, kCur},                                      // DOTPRODUCT3(current, weights)
    {4, 1, 11}, {4, 2, kCur}, {4, 3, kCur}, {4, 4, 2}, {4, 5, kCur},                                   // ADDSMOOTH(current, current)
    {5, 1, 4}, {5, 2, kTf}, {5, 3, kCur}, {5, 4, 2}, {5, 5, kCur}, {5, 28, kTemp},                     // MODULATE(the navy, current), in TEMP
    {6, 1, 11}, {6, 2, kCur}, {6, 3, kCur}, {6, 4, 4}, {6, 5, 2}, {6, 6, 0},                           // ADDSMOOTH(current, current); the alpha test's alpha
    {6, 11, 0}, {6, 13, 3}, {6, 14, 3}, {6, 16, 2}, {6, 17, 2}, {6, 18, 0}, {6, 24, 0},
    {7, 1, 26}, {7, 26, kCur}, {7, 2, kTemp}, {7, 3, kTexA}, {7, 4, 2}, {7, 5, kCur},                  // LERP(current, TEMP, the pixel)
    {7, 11, 1}, {7, 13, 3}, {7, 14, 3}, {7, 16, 2}, {7, 17, 2}, {7, 18, 0}, {7, 24, 0},
};
constexpr int kOverN = sizeof kOver / sizeof kOver[0];
constexpr unsigned long kOverTex[] = {2, 6, 7}; // (its textures past the ones render_state.h keeps)
constexpr int kOverTexN = sizeof kOverTex / sizeof kOverTex[0];
const char* OverRefused(Gpu& g, const Wash& w)
{
    const Gpu::Caps& c = CapsOf(g);
    if (!w.over.copy)
        return "no copy of the scene from the host";
    if (!c.ok || !(c.alphaCmp & 0x40) || (c.texOps & 0x0380044A) != 0x0380044A || !(c.misc & 0x400) || c.stages < 8 || c.textures < 5 || (c.fvf & 0xFFFF) < 4)
        return "the device has not the stages";
    return nullptr;
}

// A layer's render states (the blend, the culling, no fog, no lighting, all colours written ...) and THE LAYERS' SHADERS,
// TEXTURES AND STAGES, one setter for Draw (again after the pass over the copy: it puts every stage state it moved back as the
// game left it, stage 1's coordinates and sampling among them: the light map's runs then read the game's - the subtitles' panel
// without its body and glow, 12 Dec 2026, whenever the game's last draw left stage 1 on the first coordinates) and DrawWorld.
// `zTest`: the depth tested (LESSEQUAL: the caller reads ZFUNC and puts it back), never written; else off
void LayerRs(void* dev, bool zTest)
{
    auto rs = [&](unsigned long s, unsigned long v) { Vt<long>(dev, SetRenderState, s, v); };
    rs(7, zTest ? 1 : 0), rs(14, 0), rs(8, 3), rs(15, 0), rs(27, 1), rs(19, 5), rs(20, 6), rs(171, 1), rs(22, 1), rs(28, 0), rs(29, 0), rs(52, 0),
        rs(137, 0), rs(152, 0), rs(168, 0xF);
    if (zTest)
        rs(23, 4);
}
void LayerStages(void* dev, void* tex, bool byMap)
{
    auto tss = [&](unsigned long st, unsigned long t, unsigned long v) { Vt<long>(dev, SetTextureStageState, st, t, v); };
    Vt<long>(dev, SetPixelShader, 0ul);
    Vt<long>(dev, SetVertexShader, static_cast<unsigned long>(kFvf));
    Vt<long>(dev, SetTexture, 0ul, tex);
    Vt<long>(dev, SetTexture, 1ul, static_cast<void*>(nullptr));
    tss(0, 1, 4), tss(0, 2, 2), tss(0, 3, 0), tss(0, 4, 4), tss(0, 5, 2), tss(0, 6, 0), tss(0, 11, 0), tss(0, 24, 0);
    tss(0, 13, 3), tss(0, 14, 3), tss(0, 16, 2), tss(0, 17, 2), tss(0, 18, 0);
    tss(1, 1, 1), tss(1, 4, 1);
    if (byMap) // (stage 1's sampling: the second coordinates, clamped, LINEAR, no mips)
        tss(1, 11, 1), tss(1, 24, 0), tss(1, 13, 3), tss(1, 14, 3), tss(1, 16, 2), tss(1, 17, 2), tss(1, 18, 0);
}
} // namespace

int SheetMost(Gpu& g, void* dev, int w)
{
    if (!dev || g.dev != dev || !CapsOf(g).ok || g.caps.maxTexW < static_cast<unsigned long>(w))
        return 0;
    return static_cast<int>(g.caps.maxTexH < 0x7FFFul ? g.caps.maxTexH : 0x7FFFul);
}

std::vector<Cut> PartsOf(int W, int H, const std::vector<Cut>& cuts)
{
    std::vector<Cut> out;
    std::vector<int> ys{0, H};
    for (const Cut& c : cuts)
        for (const int y : {c.y0, c.y1})
            ys.push_back(std::clamp(y, 0, H));
    std::sort(ys.begin(), ys.end());
    size_t last = 0; // (the band before's first part)
    for (size_t i = 0; i + 1 < ys.size(); ++i)
    {
        const int y0 = ys[i], y1 = ys[i + 1];
        if (y0 == y1)
            continue;
        std::vector<Cut> in;
        for (const Cut& c : cuts)
            if (c.y0 <= y0 && c.y1 >= y1 && c.x1 > c.x0)
                in.push_back(c);
        std::sort(in.begin(), in.end(), [](const Cut& a, const Cut& b) { return a.x0 < b.x0; });
        const size_t from = out.size();
        int x = 0;
        for (const Cut& c : in)
        {
            if (c.x0 > x)
                out.push_back({x, y0, std::min(c.x0, W), y1});
            x = std::max(x, c.x1);
            if (x >= W)
                break;
        }
        if (x < W)
            out.push_back({x, y0, W, y1});
        bool same = out.size() - from == from - last && from > last; // (as the band before: one, taller)
        for (size_t k = 0; same && k < from - last; ++k)
            same = out[last + k].x0 == out[from + k].x0 && out[last + k].x1 == out[from + k].x1 && out[last + k].y1 == y0;
        if (same)
        {
            for (size_t k = last; k < from; ++k)
                out[k].y1 = y1;
            out.resize(from);
        }
        else
            last = from;
    }
    return out;
}

bool Draw(Gpu& g, void* dev, const Frame& f)
{
    g.last = Stats();
    g.why = "";
    if (!dev || f.count < 0 || f.count > kLayers || f.W <= 0 || f.H <= 0)
        return g.why = "refused frame", ++g.total.fails, false;
    if (g.dev != dev) // (another device's resources forgotten, never released: render.cpp FreeImage's rule)
        Forget(g), g.dev = dev;
    if (!Texture(g, f))
        return ++g.last.fails, ++g.total.fails, false;
    const bool sheet = SheetTexture(g, f.sheet);
    bool sendKept[kLayers + 1] = {};
    // THE STAGES PAST 0 this pass moves (a run in a light, Run::alpha; a lit layer, Frame::light) that Save does not keep: their
    // states and TEXTUREFACTOR, read alone here and put back alone before Restore (its MULTISAMPLEANTIALIAS comes last: dxwrapper
    // moves it on a filter's Set). One refused: no run in a light is drawn, the lit layers' light baked into their vertices.
    // Stage 1: COLORARG1 / 2, ALPHAARG1 / 2, TEXCOORDINDEX, ADDRESSU / V, the three filters, TEXTURETRANSFORMFLAGS (its COLOROP,
    // ALPHAOP and texture are Save's); stage 2: its ops and arguments; stage 3: its ops
    bool anyLight = false, anyLit = false;
    for (int li = 0; li < f.count; ++li)
    {
        anyLit = anyLit || (f.layers[li].lit && f.light.On());
        for (int r = 0; r < f.layers[li].nRuns && !anyLight; ++r)
            anyLight = f.layers[li].runs[r].alpha < 255;
    }
    static constexpr unsigned long kMoved[][2] = {{1, 2}, {1, 3}, {1, 5}, {1, 6}, {2, 1}, {2, 4}, {2, 2}, {2, 3}, {2, 5}, {2, 6}, {3, 1}, {3, 4},
                                                  {1, 11}, {1, 13}, {1, 14}, {1, 16}, {1, 17}, {1, 18}, {1, 24}};
    constexpr int kMovedN = static_cast<int>(sizeof kMoved / sizeof kMoved[0]), kFadeN = 6; // (a run in a light with no lit layer: the first six)
    unsigned long movedWas[kMovedN] = {}, factorWas = 0;
    const int moved = anyLit && Lights(CapsOf(g)) ? kMovedN : anyLight ? kFadeN : 0;
    bool stagesOk = moved && (CapsOf(g).texOps & 0xC) == 0xC && Ok(Vt<long>(dev, GetRenderState, 60ul, &factorWas));
    for (int i = 0; stagesOk && i < moved; ++i)
        stagesOk = Ok(Vt<long>(dev, GetTextureStageState, kMoved[i][0], kMoved[i][1], &movedWas[i]));
    const bool byMap = anyLit && stagesOk && moved == kMovedN && LightTextures(g, f.light);
    const How litHow = byMap ? How::Lit : How::Baked;
    g.last.lightHow = !anyLit ? 0 : byMap ? 1 : 2;
    auto howOf = [&](const Layer& l) { return l.lit && anyLit ? litHow : How::Plain; };
    for (int li = 0; li < f.count; ++li)
        if (!Layout(g, li, f.layers[li], f, howOf(f.layers[li])))
            sendKept[li] = true, ++g.last.fails;
    // the wash-out pass: over a copy of the scene, else its fallback where the device blends it (else the frame without it, washWhy)
    const Wash& w = f.wash;
    g.washWhy = g.copyWhy = "";
    // (over a copy of the scene where it is asked so and all of it can be: the states it moves read, the copy taken, its list
    // laid out with the copy's coordinates last - a refusal before it leaves the fallback's layout as it was)
    bool over = w.over.factor != 0 && w.list.nRuns;
    unsigned long overWas[kOverN] = {}, overRs[3] = {};
    void* overTex[kOverTexN] = {};
    if (over)
    {
        const char* no = OverRefused(g, w);
        bool read = !no && Ok(Vt<long>(dev, GetRenderState, 24ul, &overRs[0])) && Ok(Vt<long>(dev, GetRenderState, 25ul, &overRs[1])) &&
                    Ok(Vt<long>(dev, GetRenderState, 60ul, &overRs[2]));
        for (int i = 0; read && i < kOverN; ++i)
            read = Ok(Vt<long>(dev, GetTextureStageState, kOver[i].st, kOver[i].type, &overWas[i]));
        for (int i = 0; read && i < kOverTexN; ++i)
            read = Ok(Vt<long>(dev, GetTexture, kOverTex[i], &overTex[i]));
        if (!no && !read)
            no = "a state would not read";
        if (!no && (no = w.over.copy(dev, f.W, f.H, g.copy)) == nullptr && !g.copy)
            no = "no copy came";
        if (!no && !Layout(g, kLayers, w.list, f, How::Over))
            no = g.why;
        for (int i = 0; no && i < kOverTexN; ++i)
            Rel(overTex[i]);
        if (no)
            over = false, g.copyWhy = no;
    }
    bool fallback = w.fallback && !over;
    if (fallback && !Ceils(CapsOf(g)))
        fallback = false, g.washWhy = g.caps.ok ? "the device cannot blend the fallback" : "the device gave no caps";
    if (fallback && w.list.nRuns && !Layout(g, kLayers, w.list, f))
        sendKept[kLayers] = true, ++g.last.fails;
    renderstate::Saved kept;
    if (!renderstate::Save(kept, dev, renderstate::kStream0))
    {
        for (int i = 0; over && i < kOverTexN; ++i)
            Rel(overTex[i]);
        return g.why = "the device's states could not be kept", ++g.last.fails, ++g.total.fails, false;
    }
    auto rs = [&](unsigned long s, unsigned long v) { Vt<long>(dev, SetRenderState, s, v); };
    auto tss = [&](unsigned long st, unsigned long t, unsigned long v) { Vt<long>(dev, SetTextureStageState, st, t, v); };
    // the states the wash-out pass moves that Save does not keep (ALPHAREF, ALPHAFUNC, TEXTUREFACTOR): read alone, put back
    // alone; one refused: no pass (it could not be put back)
    const unsigned long washRs[3] = {24, 25, 60};
    unsigned long washWas[3] = {};
    for (int i = 0; fallback && i < 3; ++i)
        if (!Ok(Vt<long>(dev, GetRenderState, washRs[i], &washWas[i])))
            fallback = false, g.washWhy = "a render state would not read";
    int lightNow = 255, coatNow = -1; // (a run's alpha and the light map's coat the stages are set to: 255, -1 stage 1 off)
    bool ownNow = false;              // (... with the colour scaled too: a texture of the caller's own, premultiplied)
    unsigned long tess = 0;
    const bool ssaaOff = Ok(Vt<long>(dev, GetRenderState, 181ul, &tess)) && tess == kSsaa;
    if (ssaaOff)
        rs(181, 0);
    const renderstate::Viewport vp = {0, 0, static_cast<uint32_t>(f.W), static_cast<uint32_t>(f.H), 0.0f, 1.0f};
    Vt<long>(dev, SetViewport, static_cast<const void*>(&vp));
    // each part of the screen the frame is drawn in (Frame::cuts), `draw` once with its viewport; with none cut the whole, as set above
    const std::vector<Cut> parts = f.cuts.empty() ? std::vector<Cut>() : PartsOf(f.W, f.H, f.cuts);
    auto eachPart = [&](auto draw) {
        if (f.cuts.empty())
            return draw();
        for (const Cut& c : parts)
        {
            const renderstate::Viewport part = {static_cast<uint32_t>(c.x0), static_cast<uint32_t>(c.y0), static_cast<uint32_t>(c.x1 - c.x0), static_cast<uint32_t>(c.y1 - c.y0), 0.0f, 1.0f};
            if (Ok(Vt<long>(dev, SetViewport, static_cast<const void*>(&part)))) // (refused: that part without the frame, never over what was cut)
                draw();
        }
    };
    LayerRs(dev, false);
    auto layerStates = [&] { LayerStages(dev, g.tex, byMap); }; // (here, and again after the pass over the copy: LayerStages)
    layerStates();
    // the stages past 0 for a run: the light map's coat in stage 1 (-1: none), then its alpha x TFACTOR's in the next (255: none),
    // the colour passed (`premult`: MODULATE(TFACTOR's alpha, the current colour)); DISABLE ends the chain
    auto stages = [&](int coat, int alpha, bool premult = false) {
        if (coat == coatNow && alpha == lightNow && premult == ownNow)
            return;
        if (coat >= 0 && coat != coatNow)
            Vt<long>(dev, SetTexture, 1ul, g.light[coat].tex);
        if (coat >= 0 && coatNow < 0)
            tss(1, 1, 4 /*MODULATE*/), tss(1, 2, 2 /*TEXTURE*/), tss(1, 3, 1 /*CURRENT*/), tss(1, 4, 5 /*MODULATE2X*/), tss(1, 5, 2), tss(1, 6, 1);
        const unsigned long at = coat >= 0 ? 2 : 1;
        if (alpha < 255)
            tss(at, 1, premult ? 4 /*MODULATE*/ : 3 /*SELECTARG2*/), tss(at, 2, 3 | 0x20 /*TFACTOR, its alpha*/), tss(at, 3, 1), tss(at, 4, 4 /*MODULATE*/), tss(at, 5, 3 /*TFACTOR*/), tss(at, 6, 1), tss(at + 1, 1, 1), tss(at + 1, 4, 1),
                rs(60, static_cast<unsigned long>(alpha) << 24 | 0xFFFFFFu);
        else if (stagesOk || at == 1)
            tss(at, 1, 1), tss(at, 4, 1);
        coatNow = coat, lightNow = alpha, ownNow = premult;
    };
    bool ok = true;
    void* bound = nullptr; // (stream 0 as this pass set it: DrawPrimitiveUP leaves it NULL)
    void* texNow = nullptr; // (the caller's texture bound now: Run::tex; null the frame's)
    uint32_t fvf = kFvf;     // (the vertex format set)
    std::vector<uint8_t>& sc = g.scratch;
    // one list's runs (buffer li: a layer's, or kLayers the wash-out pass's), those of the pass `pass` (Run::pass)
    auto drawList = [&](int li, const Layer& l, int pass) {
        const bool bare = l.sheet && !sheet; // (no sheet: only the runs of the caller's own textures, Run::tex, are drawn)
        void* const own = l.sheet ? g.sheet : g.tex;
        if (l.sheet) // (stage 0's texture alone; the stages past it are `stages`', whatever the layer)
            Vt<long>(dev, SetTexture, 0ul, own);
        const How how = li < kLayers ? howOf(l) : How::Plain;
        const uint32_t stride = StrideOf(how);
        if (const uint32_t want = FvfOf(how); want != fvf)
            Vt<long>(dev, SetVertexShader, static_cast<unsigned long>(want)), fvf = want;
        // the live list (and, for a list whose buffer was refused, its blocks) shifted into the scratch once
        bool gathered = false;
        size_t keptAt = 0;
        auto gather = [&]() {
            if (gathered)
                return;
            gathered = true;
            sc.clear();
            auto more = [&](const Vtx* v, uint32_t n, const void* of, uint32_t from) {
                const size_t at = sc.size();
                sc.resize(at + static_cast<size_t>(n) * stride);
                Put(g, f, li, how, sc.data() + at, v, n, of, from);
            };
            for (int i = 0; i < l.nLive; ++i)
                more(l.live[i], l.liveN[i], l.liveOf ? l.liveOf[i] : nullptr, 0);
            keptAt = sc.size() / stride;
            if (sendKept[li])
                for (int i = 0; i < l.nBlocks; ++i)
                    more(l.blocks[i].v, l.blocks[i].n, l.blocks[i].of, l.blocks[i].from);
        };
        for (int r = 0; ok && r < l.nRuns; ++r)
        {
            const Run& run = l.runs[r];
            const uint32_t count = run.count - run.count % 3;
            if (!count || run.pass != pass || (bare && !run.tex) || (run.alpha < 255 && !stagesOk && run.alpha != f.alpha) || run.coat >= kCoats ||
                (run.coat && (how != How::Lit || !g.light[run.coat].tex))) // (baked: every coat in the first)
                continue;
            if (run.tex != texNow) // (the caller's own texture, premultiplied; then the frame's and the layer's blend again)
                Vt<long>(dev, SetTexture, 0ul, run.tex ? run.tex : own), rs(19, run.tex ? 2 : 5), rs(20, !run.tex && l.add ? 2 : 6), texNow = run.tex;
            const int alpha = stagesOk ? run.alpha : 255; // (no factor to be had: the frame's own alpha alone came this far, above)
            stages(how == How::Lit ? run.coat : -1, alpha, run.tex && alpha < 255);
            g.last.coatDraws += run.coat > 0;
            if (run.live || sendKept[li])
            {
                gather();
                const size_t first = run.live ? run.first : keptAt + run.first;
                if ((first + count) * stride > sc.size())
                    continue; // (a run past its list: not drawn)
                ok = Ok(Vt<long>(dev, DrawPrimitiveUP, 4ul /*TRIANGLELIST*/, count / 3, static_cast<const void*>(sc.data() + first * stride), stride));
                bound = nullptr;
                ++g.last.upDraws, g.last.liveVerts += count;
            }
            else
            {
                const Gpu::Buf& b = g.layer[li];
                if (!b.valid || !b.vb || run.first + count > b.cap)
                    continue;
                if (bound != b.vb)
                    ok = Ok(Vt<long>(dev, SetStreamSource, 0u, b.vb, stride)), bound = b.vb;
                ok = ok && Ok(Vt<long>(dev, DrawPrimitive, 4ul /*TRIANGLELIST*/, run.first, count / 3));
                ++g.last.vbDraws;
            }
            g.last.draws += ok;
        }
        if (texNow || l.sheet)
            Vt<long>(dev, SetTexture, 0ul, g.tex);
        if (texNow)
            rs(19, 5), rs(20, l.add ? 2 : 6), texNow = nullptr;
    };
    // the wash-out pass first, on the scene itself: over its copy one draw that writes the pixel anew where the alpha test
    // passes; else the alpha test, the colour the texture factor, the lesser of it and the scene; then the layers' states again. Over the
    // copy a later pass's part of it is drawn again before that pass's layers (Run::pass), in the viewport as it is
    auto overPass = [&](int pass) {
        stages(-1, 255);
        for (const Stage& s : kOver)
            tss(s.st, s.type, s.val);
        Vt<long>(dev, SetTexture, 0ul, g.copy), Vt<long>(dev, SetTexture, 1ul, g.copy), Vt<long>(dev, SetTexture, 2ul, g.copy);
        Vt<long>(dev, SetTexture, 6ul, g.tex), Vt<long>(dev, SetTexture, 7ul, g.copy);
        rs(27, 0), rs(15, 1), rs(24, w.ref > 255 ? 255 : w.ref), rs(25, 7 /*GREATEREQUAL*/), rs(60, w.over.factor);
        Vt<long>(dev, SetVertexShader, static_cast<unsigned long>(kOverFvf));
        const Gpu::Buf& b = g.layer[kLayers];
        ok = Ok(Vt<long>(dev, SetStreamSource, 0u, b.vb, kOverStride));
        auto runs = [&] {
            for (int r = 0; ok && r < w.list.nRuns; ++r)
            {
                const Run& run = w.list.runs[r];
                const uint32_t count = run.count - run.count % 3;
                if (!count || run.live || run.pass != pass || run.first + count > b.n)
                    continue;
                ok = Ok(Vt<long>(dev, DrawPrimitive, 4ul /*TRIANGLELIST*/, run.first, count / 3));
                ++g.last.vbDraws, g.last.draws += ok, g.last.washDraws += ok;
            }
        };
        if (pass)
            runs();
        else
            eachPart(runs);
        for (int i = 0; i < kOverN; ++i)
            tss(kOver[i].st, kOver[i].type, overWas[i]);
        for (int i = 0; i < kOverTexN; ++i)
            Vt<long>(dev, SetTexture, kOverTex[i], overTex[i]);
        rs(24, overRs[0]), rs(25, overRs[1]), rs(60, overRs[2]);
        // (the layers' own again: ALPHABLENDENABLE and ALPHATESTENABLE as this function set them above - the device's are render_state.h's
        // kRs, put back by Restore -, and their shaders, textures and stages: layerStates)
        rs(27, 1), rs(15, 0);
        layerStates();
        bound = nullptr, fvf = kFvf;
    };
    if (over)
        overPass(0), g.last.washCopy = ok;
    if (fallback)
    {
        rs(15, 1), rs(24, w.ref > 255 ? 255 : w.ref), rs(25, 7 /*GREATEREQUAL*/);
        tss(0, 1, 2 /*SELECTARG1*/), tss(0, 2, 3 /*TFACTOR*/);
        const uint32_t before = g.last.draws;
        rs(60, 0xFF000000u | w.ceiling), rs(19, 2 /*ONE*/), rs(20, 2), rs(171, 4 /*MIN*/);
        eachPart([&] { drawList(kLayers, w.list, 0); });
        g.last.washDraws = g.last.draws - before, g.last.washFallback = true;
        rs(15, 0), rs(19, 5), rs(171, 1), tss(0, 1, 4), tss(0, 2, 2);
    }
    eachPart([&] {
        for (int pass = 0; pass < kPasses; ++pass) // (each layer's runs of it, where there are any: Run::pass)
        {
            auto has = [&](const Layer& l) { return std::any_of(l.runs, l.runs + l.nRuns, [&](const Run& r) { return r.pass == pass; }); };
            if (pass && ok && over && has(w.list))
                overPass(pass);
            for (int li = 0; ok && li < f.count; ++li)
            {
                const Layer& l = f.layers[li];
                if (!has(l))
                    continue;
                rs(20, l.add ? 2 : 6);
                drawList(li, l, pass);
            }
        }
    });
    for (int i = 0; over && i < kOverTexN; ++i)
        Rel(overTex[i]);
    stages(-1, 255); // (stage 1 off before the restore: Save's own values then put back)
    for (int i = 0; stagesOk && i < moved; ++i)
        tss(kMoved[i][0], kMoved[i][1], movedWas[i]);
    renderstate::Restore(kept);
    for (int i = 0; fallback && i < 3; ++i)
        rs(washRs[i], washWas[i]);
    if (stagesOk)
        rs(60, factorWas);
    if (ssaaOff)
        rs(181, tess);
    if (!ok) // (a draw refused: every buffer written anew next time)
    {
        g.why = "a draw was refused";
        for (Gpu::Buf& b : g.layer)
            b.valid = false;
        ++g.last.fails;
    }
    for (int li = 0; li < f.count; ++li) // (the gauge: what the layers' buffers hold now)
        g.last.laidVerts += g.layer[li].valid ? g.layer[li].n : 0;
    ++g.last.frames;
    Stats& t = g.total;
    t.frames += g.last.frames, t.draws += g.last.draws, t.vbDraws += g.last.vbDraws, t.upDraws += g.last.upDraws, t.layouts += g.last.layouts;
    t.blockWrites += g.last.blockWrites, t.texUploads += g.last.texUploads, t.fails += g.last.fails, t.keptBytes += g.last.keptBytes;
    t.liveVerts += g.last.liveVerts, t.texBytes += g.last.texBytes, t.washDraws += g.last.washDraws;
    t.coatDraws += g.last.coatDraws, t.lightBytes += g.last.lightBytes;
    return ok;
}

bool Projection(void* dev, float P[16])
{
    return dev && P && Ok(Vt<long>(dev, GetTransform, 3ul /* D3DTS_PROJECTION */, static_cast<void*>(P)));
}

bool DrawWorld(Gpu& g, void* dev, const Vtx* v, uint32_t n, int W, int H, const char*& why)
{
    why = "";
    n -= n % 3;
    if (!dev || !v || !n || n > kMost)
        return why = "nothing to draw", false;
    if (g.dev != dev || !g.tex)
        return why = "no frame drawn on this device yet (its texture)", false;
    void* depth = nullptr;
    const bool tested = Ok(Vt<long>(dev, GetDepthStencilSurface, &depth)) && depth;
    Rel(depth);
    if (!tested) // (with none the device tests nothing: the list would lie over all of the world)
        return why = "the device holds no depth surface", false;
    renderstate::Viewport vp = {};
    if (!Ok(Vt<long>(dev, GetViewport, static_cast<void*>(&vp))))
        return why = "the viewport would not read", false;
    if (vp.x || vp.y || vp.w != static_cast<uint32_t>(W) || vp.h != static_cast<uint32_t>(H) || vp.minZ != 0.0f || vp.maxZ != 1.0f)
        return why = "the world's viewport is not the screen's", false;
    unsigned long zfunc = 0, tess = 0;
    if (!Ok(Vt<long>(dev, GetRenderState, 23ul /*ZFUNC*/, &zfunc)))
        return why = "ZFUNC would not read", false;
    renderstate::Saved kept;
    if (!renderstate::Save(kept, dev, renderstate::kStream0)) // (the game draws on after this: a state it could not get back is never moved)
        return why = "the device's states could not be kept", false;
    static std::vector<Vtx> sc; // (its room kept)
    sc.resize(n);
    Put(sc.data(), v, n);
    auto rs = [&](unsigned long s, unsigned long x) { Vt<long>(dev, SetRenderState, s, x); };
    const bool ssaaOff = Ok(Vt<long>(dev, GetRenderState, 181ul, &tess)) && tess == kSsaa;
    if (ssaaOff)
        rs(181, 0);
    LayerRs(dev, true); // (as Draw's layers - one that does not add - but the depth tested)
    LayerStages(dev, g.tex, false);
    const bool ok = Ok(Vt<long>(dev, DrawPrimitiveUP, 4ul /*TRIANGLELIST*/, n / 3, static_cast<const void*>(sc.data()), kStride));
    rs(23, zfunc);
    renderstate::Restore(kept);
    if (ssaaOff)
        rs(181, tess);
    if (!ok)
        why = "the draw was refused";
    return ok;
}

bool Warm(Gpu& g, void* dev, int W, int H)
{
    const uint32_t texel = 0; // (clear; made again at the atlas's size by the first real frame)
    const Vtx tri[3] = {{0, 0, 0, 1, 0, 0, 0}, {1, 0, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 0, 0, 1}};
    const Vtx* const live[1] = {tri};
    const uint32_t liveN[1] = {3};
    Block b;
    b.stamp = 1, b.v = tri, b.n = 3;
    Run runs[3];
    runs[0].count = runs[1].count = runs[2].count = 3;
    runs[1].alpha = 128, runs[2].live = true;
    Frame f;
    f.count = 2;
    for (int i = 0; i < 2; ++i)
    {
        Layer& l = f.layers[i];
        l.blocks = &b, l.nBlocks = 1, l.live = live, l.liveN = liveN, l.nLive = 1, l.runs = runs, l.nRuns = 3, l.add = i == 1;
    }
    f.texels = &texel, f.texW = f.texH = 1, f.W = W, f.H = H;
    return Draw(g, dev, f);
}

void Release(Gpu& g)
{
    for (Gpu::Buf& b : g.layer)
        Rel(b.vb);
    for (Gpu::Map& m : g.light)
        Rel(m.tex);
    Rel(g.tex), Rel(g.sheet), Rel(g.copy);
    Forget(g);
}

void Lost(Gpu& g) { Rel(g.copy); }

void Forget(Gpu& g)
{
    const Stats t = g.total;
    g.dev = nullptr, g.tex = g.copy = nullptr, g.texW = g.texH = 0, g.texVersion = 0, g.texFilled = false, g.texFrom = nullptr;
    g.sheet = nullptr, g.sheetW = g.sheetH = 0, g.sheetWhy = "";
    for (Gpu::Buf& b : g.layer)
        b.vb = nullptr, b.cap = 0, b.valid = false, b.held.clear(), b.n = 0;
    for (Gpu::Map& m : g.light)
        m = Gpu::Map();
    g.caps = Gpu::Caps(), g.washWhy = g.copyWhy = ""; // (another device: its caps read again)
    g.last = Stats(), g.total = t;
}
} // namespace renderblocks
