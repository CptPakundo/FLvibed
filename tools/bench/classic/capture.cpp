// A reference capture read back (capture.h). The draw lines' format: tools\test\mptest\flmptest_classicref.h LogState / LogBuffers.
#include "capture.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>

namespace classic
{
namespace
{
std::vector<std::string> Split(const std::string& s, char c)
{
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= s.size())
    {
        size_t b = s.find(c, a);
        if (b == std::string::npos)
            b = s.size();
        out.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return out;
}
template <size_t N> void Floats(const std::string& s, std::array<float, N>& out)
{
    const auto p = Split(s, ',');
    for (size_t i = 0; i < N && i < p.size(); ++i)
        out[i] = strtof(p[i].c_str(), nullptr);
}
// "7:0,8:3,..." -> map (hex values)
std::map<int, u32> States(const std::string& s)
{
    std::map<int, u32> m;
    for (const auto& kv : Split(s, ','))
    {
        const size_t c = kv.find(':');
        if (c != std::string::npos)
            m[atoi(kv.substr(0, c).c_str())] = static_cast<u32>(strtoul(kv.substr(c + 1).c_str(), nullptr, 16));
    }
    return m;
}
std::vector<u8> Hex(const std::string& h)
{
    std::vector<u8> b(h.size() / 2);
    for (size_t i = 0; i < b.size(); ++i)
        b[i] = static_cast<u8>(strtoul(h.substr(i * 2, 2).c_str(), nullptr, 16));
    return b;
}
u64 Fnv(const u8* p, size_t n)
{
    u64 h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i)
        h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
u32 RowBytes(u32 fmt, u32 w)
{
    if (fmt == 0x31545844u) // DXT1
        return ((w + 3) / 4) * 8;
    if (fmt >= 0x32545844u && fmt <= 0x35545844u)
        return ((w + 3) / 4) * 16;
    // (the capture's own table, flmptest_classicref.h BytesPerPixel: 1-byte A8 / P8 / L8 since 335_)
    switch (fmt)
    {
    case 20: return w * 3;
    case 21: case 22: case 31: case 32: case 33: return w * 4;
    case 28: case 41: case 50: return w;
    default: return w * 2;
    }
}
bool Dxt(u32 fmt) { return fmt >= 0x31545844u && fmt <= 0x35545844u; }

std::shared_ptr<Texture> LoadTex(const std::string& dir, const std::string& hash, std::map<std::string, std::shared_ptr<Texture>>& cache)
{
    auto it = cache.find(hash);
    if (it != cache.end())
        return it->second;
    std::shared_ptr<Texture> t;
    std::ifstream f(dir + "\\tex_" + hash + ".bin", std::ios::binary);
    u32 hdr[4] = {};
    if (f && f.read(reinterpret_cast<char*>(hdr), 16))
    {
        std::vector<u8> all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        t = std::make_shared<Texture>();
        t->w = hdr[0], t->h = hdr[1], t->format = hdr[2], t->id = hash;
        size_t at = 0;
        for (u32 l = 0; l < hdr[3]; ++l)
        {
            const u32 lw = (std::max)(1u, t->w >> l), lh = (std::max)(1u, t->h >> l);
            const size_t n = static_cast<size_t>(RowBytes(t->format, lw)) * (Dxt(t->format) ? (lh + 3) / 4 : lh);
            if (at + n > all.size())
                break; // an older capture kept level 0 alone
            t->levels.emplace_back(all.begin() + at, all.begin() + at + n);
            at += n;
        }
    }
    cache[hash] = t;
    return t;
}
// `view <n> owner=.. ctl=.. from=.. opt12=.. state7=.. .. pose=<12> .. camxf=<12> viewxf=<12> parts=.. part=<i>:<inst>:<ARGB>:
// <drawn>:<nv>:<ni> .. own=<hex>[ FAULT]` (flmptest_classicref.h LogView)
ViewDraw ReadView(const std::string& line, size_t before)
{
    ViewDraw v;
    v.before = before;
    std::istringstream in(line);
    std::string tok;
    in >> tok >> v.draw;
    while (in >> tok)
    {
        if (tok == "FAULT")
        {
            v.fault = true;
            continue;
        }
        const size_t eq = tok.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string k = tok.substr(0, eq), val = tok.substr(eq + 1);
        if (k == "owner")
            v.owner = static_cast<u32>(strtoul(val.c_str(), nullptr, 16));
        else if (k == "ctl")
            v.ctl = static_cast<u32>(strtoul(val.c_str(), nullptr, 16));
        else if (k == "from")
            v.from = val;
        else if (k == "state7")
            v.state7 = atoi(val.c_str());
        else if (k == "pose")
            Floats(val, v.pose), v.hasPose = Split(val, ',').size() == 12;
        else if (k == "camxf")
            Floats(val, v.camxf), v.hasCam = Split(val, ',').size() == 12;
        else if (k == "viewxf")
            Floats(val, v.viewxf), v.hasView = Split(val, ',').size() == 12;
        else if (k == "part")
        {
            const auto p = Split(val, ':');
            if (p.size() != 6)
            {
                v.fault = true; // (a part the line does not hold whole: the view is not read)
                continue;
            }
            ViewPart q;
            q.index = atoi(p[0].c_str());
            q.inst = static_cast<u32>(strtoul(p[1].c_str(), nullptr, 10));
            q.argb = static_cast<u32>(strtoul(p[2].c_str(), nullptr, 16));
            q.drawn = p[3] != "0";
            q.nv = static_cast<u32>(strtoul(p[4].c_str(), nullptr, 10));
            q.ni = static_cast<u32>(strtoul(p[5].c_str(), nullptr, 10));
            v.parts.push_back(q);
        }
        else if (k == "own")
            v.own = Hex(val);
    }
    return v;
}
std::string Unstar(std::string s) // (wire.txt writes a space in a name as '*'; '-' none)
{
    std::replace(s.begin(), s.end(), '*', ' ');
    return s == "-" ? std::string() : s;
}
// wire.txt (flmptest_classicref.h "the 3D views' wire cache build"): the builds above its `frame <frame>` mark
void ReadWireLog(const std::string& dir, int frame, Capture& out)
{
    std::ifstream f(dir + "\\wire.txt");
    if (!f)
        return; // (wireLog 0: a capture before wire.txt)
    out.wireLog = -1;
    std::vector<WireBuild> builds;
    for (std::string line; std::getline(f, line);)
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const bool fault = line.size() >= 6 && line.compare(line.size() - 6, 6, " FAULT") == 0;
        std::istringstream in(line);
        std::string kind;
        in >> kind;
        if (kind == "frame")
        {
            int n = -1;
            in >> n;
            if (n == frame)
            {
                out.wireLog = 1;
                out.wireBuilds = std::move(builds);
                return;
            }
            continue;
        }
        unsigned b = 0;
        if (!(in >> b) || (kind != "build" && (builds.empty() || builds.back().id != static_cast<int>(b))))
            continue; // (a part or end line of no build above it: not read)
        if (kind == "build")
        {
            builds.emplace_back();
            builds.back().id = static_cast<int>(b);
            builds.back().fault = fault;
        }
        WireBuild& w = builds.back();
        int index = -1;
        if (kind == "part" && !(in >> index))
            continue;
        WirePart p;
        p.index = index, p.fault = fault;
        std::string tok;
        while (in >> tok)
        {
            const size_t eq = tok.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string k = tok.substr(0, eq), v = tok.substr(eq + 1);
            if (kind == "build")
            {
                if (k == "cache")
                    w.cache = static_cast<u32>(strtoul(v.c_str(), nullptr, 16));
                else if (k == "owner")
                    w.owner = static_cast<u32>(strtoul(v.c_str(), nullptr, 16));
                else if (k == "cw")
                    w.cw = static_cast<u32>(strtoul(v.c_str(), nullptr, 16));
            }
            else if (kind == "part")
            {
                if (k == "path")
                    p.path = v;
                else if (k == "inst")
                    p.inst = static_cast<u32>(strtoul(v.c_str(), nullptr, 16));
                else if (k == "name")
                    p.name = Unstar(v);
                else if (k == "arch")
                    p.arch = Unstar(v);
                else if (k == "carch")
                    p.carch = Unstar(v);
                else if (k == "xf")
                {
                    Floats(v, p.xf);
                    if (Split(v, ',').size() != 12)
                        p.fault = true;
                }
                else if (k == "nv")
                    p.nv = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
                else if (k == "ni")
                    p.ni = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
                else if (k == "wire")
                    p.wire = Hex(v);
            }
            else if (kind == "end" && k == "p")
            {
                const auto e = Split(v, ':');
                if (e.size() == 5 && e[4].size() == 1)
                {
                    WireEnd x;
                    x.inst = static_cast<u32>(strtoul(e[1].c_str(), nullptr, 16));
                    x.nv = static_cast<u32>(strtoul(e[2].c_str(), nullptr, 10));
                    x.ni = static_cast<u32>(strtoul(e[3].c_str(), nullptr, 10));
                    x.path = e[4][0];
                    w.end[atoi(e[0].c_str())] = x;
                }
            }
        }
        if (kind == "part")
            w.parts[index] = p;
        else if (kind == "end")
            w.ended = true, w.fault = w.fault || fault;
    }
}
u32 IdxCount(int prim, u32 prims)
{
    switch (prim)
    {
    case 1: return prims;
    case 2: return prims * 2;
    case 3: return prims + 1;
    case 4: return prims * 3;
    default: return prims + 2;
    }
}
} // namespace

std::string TextureHash(const Texture& t)
{
    char b[32];
    sprintf_s(b, "%016llx", static_cast<unsigned long long>(t.levels.empty() ? 0 : Fnv(t.levels[0].data(), t.levels[0].size())));
    return b;
}

const Control* FindControl(const Capture& c, const std::string& name)
{
    const Control* any = nullptr;
    for (const Control& k : c.controls)
        if (k.name == name)
        {
            if (k.drawn)
                return &k;
            if (!any)
                any = &k;
        }
    return any;
}

bool ReadCapture(const std::string& dir, int frame, Capture& out)
{
    out = Capture{};
    out.dir = dir, out.frame = frame;
    const std::string base = dir + "\\frame_" + std::to_string(frame);
    std::ifstream f(base + ".draws.txt");
    if (!f)
        return out.error = "no " + base + ".draws.txt", false;
    std::map<std::string, std::shared_ptr<Texture>> cache;
    std::string line;
    std::vector<std::string> meshDraws; // (applied once the records are read)
    while (std::getline(f, line))
    {
        if (line.rfind("backbuffer ", 0) == 0)
        {
            unsigned w = 0, h = 0, fmt = 0, ms = 0;
            sscanf_s(line.c_str(), "backbuffer %ux%u format %u multisample %u", &w, &h, &fmt, &ms);
            out.w = static_cast<int>(w), out.h = static_cast<int>(h), out.multisample = static_cast<int>(ms);
            continue;
        }
        if (line.rfind("frame ", 0) == 0)
        {
            int n = 0;
            unsigned col = 0;
            sscanf_s(line.c_str(), "frame %d colour %x", &n, &col);
            out.colour = col;
            continue;
        }
        if (line.rfind("meshdraw ", 0) == 0)
        {
            meshDraws.push_back(line);
            continue;
        }
        if (line.rfind("resolve ", 0) == 0) // FLvibed's resolve of the back buffer, before the next logged draw
        {
            out.resolveBefore.push_back(out.draws.size());
            continue;
        }
        if (line.rfind("view ", 0) == 0) // a 3D view's wire draw, before the draw it makes (capture.h ViewDraw)
        {
            out.views.push_back(ReadView(line, out.draws.size()));
            continue;
        }
        if (line.rfind("gl ", 0) == 0) // the GL layer's glEnd, before the draw(s) it makes (capture.h GlCall)
        {
            GlCall g;
            unsigned from = 0, mode = 0, n = 0, ni = 0, idx = 0;
            if (sscanf_s(line.c_str(), "gl from=%x mode=%u n=%u ni=%u idx=%u", &from, &mode, &n, &ni, &idx) == 5)
            {
                g.before = out.draws.size(), g.from = from, g.mode = mode, g.n = n, g.ni = ni, g.idx = idx != 0;
                out.gls.push_back(g);
            }
            continue;
        }
        if (line.rfind("draw ", 0) != 0)
            continue;
        std::istringstream in(line);
        std::string tok, kind;
        int n = 0;
        in >> tok >> n >> kind;
        DrawCmd d;
        d.tag = "draw " + std::to_string(n);
        u32 a = 0, b = 0, c = 0, dd = 0;
        std::string verts, idx, tex0 = "0";
        while (in >> tok)
        {
            const size_t eq = tok.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string k = tok.substr(0, eq), v = tok.substr(eq + 1);
            if (k == "prim")
                d.prim = atoi(v.c_str());
            else if (k == "a")
                a = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
            else if (k == "b")
                b = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
            else if (k == "c")
                c = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
            else if (k == "d")
                dd = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
            else if (k == "fvf")
                d.fvf = static_cast<u32>(strtoul(v.c_str(), nullptr, 16));
            else if (k == "rs")
                d.rs = States(v);
            else if (k.size() == 4 && k.rfind("tss", 0) == 0)
            {
                const int s = k[3] - '0';
                d.st[s].tss = States(v);
                d.stages = (std::max)(d.stages, s + 1);
            }
            else if (k.size() == 4 && k.rfind("tex", 0) == 0)
            {
                const int s = k[3] - '0';
                const std::string hash = v.substr(0, v.find(':'));
                if (s == 0)
                    tex0 = v;
                if (hash.size() == 16)
                    d.st[s].tex = LoadTex(dir, hash, cache);
            }
            else if (k.size() == 3 && k.rfind("tt", 0) == 0)
                Floats(v, d.st[k[2] - '0'].tt);
            else if (k == "world")
                Floats(v, d.world);
            else if (k == "view")
                Floats(v, d.view);
            else if (k == "proj")
                Floats(v, d.proj);
            else if (k == "vp")
            {
                const auto p = Split(v, ',');
                for (int i = 0; i < 4 && i < static_cast<int>(p.size()); ++i)
                    d.vp[i] = static_cast<u32>(strtoul(p[i].c_str(), nullptr, 10));
                if (p.size() >= 6)
                    d.vpz[0] = strtof(p[4].c_str(), nullptr), d.vpz[1] = strtof(p[5].c_str(), nullptr);
            }
            else if (k == "mat")
                Floats(v, d.mat);
            else if (k.rfind("light", 0) == 0)
            {
                std::array<float, 26> l{};
                Floats(v, l);
                d.lights.push_back(l);
            }
            else if (k == "stride")
                d.stride = static_cast<u32>(strtoul(v.c_str(), nullptr, 10));
            else if (k == "verts")
                verts = v;
            else if (k == "idx")
                idx = v;
        }
        // the stages logged stop after the first disabled one; the drawer disables the rest
        if (verts.empty() || verts == "nolock" || !d.stride)
        {
            out.draws.push_back(d);
            out.drawTex0.push_back(tex0);
            continue;
        }
        for (const auto& hv : Split(verts, ','))
        {
            const auto bytes = Hex(hv);
            d.verts.insert(d.verts.end(), bytes.begin(), bytes.end());
        }
        if (kind == "DIP")
        {
            d.prims = dd;
            for (const auto& s : Split(idx, ','))
                if (!s.empty())
                    d.idx.push_back(static_cast<u16>(strtoul(s.c_str(), nullptr, 10) - a)); // relative to the first vertex logged
        }
        else if (kind == "DIPUP")
        {
            d.prims = c;
            for (const auto& s : Split(idx, ','))
                if (!s.empty())
                    d.idx.push_back(static_cast<u16>(strtoul(s.c_str(), nullptr, 10)));
        }
        else if (kind == "DP")
            d.prims = b;
        else // DPUP
            d.prims = a;
        out.draws.push_back(d);
        out.drawTex0.push_back(tex0);
    }
    std::ifstream u(base + ".ui.txt");
    if (!u)
        return out.error = "no " + base + ".ui.txt", false;
    std::map<u32, size_t> byCtl;
    std::map<std::pair<u32, u32>, std::string> holderModel; // (control, holder offset) -> the model its `h` line names
    while (std::getline(u, line))
    {
        if (line.rfind("+ ", 0) == 0)
        {
            std::istringstream in(line.substr(2));
            Control k;
            std::string drawn, q, pos, box, m, tbox;
            in >> std::hex >> k.ctl >> k.parent >> k.vt >> k.state >> std::dec >> drawn >> std::hex >> k.art >> k.layer >> k.hint >> std::dec;
            in >> q >> q >> q >> q >> pos >> box >> m >> tbox;
            std::getline(in >> std::ws, k.name);
            k.drawn = drawn == "1";
            if (byCtl.count(k.ctl))
                continue; // (each control once: its first record)
            const auto p = Split(pos, ','), bx = Split(box, ','), mm = Split(m, ',');
            for (int i = 0; i < 3 && i < static_cast<int>(p.size()); ++i)
                k.pos[i] = strtof(p[i].c_str(), nullptr), k.box[i] = i < static_cast<int>(bx.size()) ? strtof(bx[i].c_str(), nullptr) : 0;
            for (int i = 0; i < 12 && i < static_cast<int>(mm.size()); ++i)
                k.m[i] = strtof(mm[i].c_str(), nullptr);
            byCtl[k.ctl] = out.controls.size();
            out.controls.push_back(k);
        }
        else if (line.rfind("h ", 0) == 0)
        {
            unsigned ctl = 0, off = 0;
            char rest[600] = {};
            if (sscanf_s(line.c_str(), "h %x +%x %599[^\n]", &ctl, &off, rest, static_cast<unsigned>(sizeof rest)) == 3)
            {
                auto it = byCtl.find(ctl);
                if (it != byCtl.end())
                {
                    std::string s = rest;
                    if (off == 0x80)
                        out.controls[it->second].model = s.substr(0, s.find('|'));
                    else
                        holderModel[{ctl, off}] = s.substr(0, s.find('|'));
                }
            }
        }
        else if (line.rfind("hi ", 0) == 0)
        {
            // `hi <ctl> +<off> <inst> <tint 5> <pos 3> <ori 9>` (flmptest_classicref.h DumpControl: a holder other than +0x80)
            unsigned ctl = 0, off = 0, inst = 0;
            Control::Holder h;
            float* t = h.tint;
            float* p = h.pos;
            float* o = h.ori;
            if (sscanf_s(line.c_str(), "hi %x +%x %x %f,%f,%f,%f,%f %f,%f,%f %f,%f,%f,%f,%f,%f,%f,%f,%f", &ctl, &off, &inst, &t[0], &t[1], &t[2], &t[3],
                         &t[4], &p[0], &p[1], &p[2], &o[0], &o[1], &o[2], &o[3], &o[4], &o[5], &o[6], &o[7], &o[8]) == 20)
                if (auto it = byCtl.find(ctl); it != byCtl.end())
                {
                    h.off = off, h.inst = inst;
                    if (auto m = holderModel.find({ctl, off}); m != holderModel.end())
                        h.model = m->second;
                    out.controls[it->second].holders.push_back(h);
                }
        }
        else if (line.rfind("i ", 0) == 0)
        {
            // the model of the instance the control draws (+0x84): over the holder's last load (`h ... +80`), which a
            // holder handed another holder's instance does not follow (flmptest_classicref.h, 335_ "E2 part 3")
            unsigned ctl = 0, inst = 0;
            char rest[600] = {};
            if (sscanf_s(line.c_str(), "i %x %x %599[^\n]", &ctl, &inst, rest, static_cast<unsigned>(sizeof rest)) == 3)
                if (auto it = byCtl.find(ctl); it != byCtl.end())
                {
                    std::string s = rest;
                    out.controls[it->second].model = s.substr(0, s.find('|'));
                }
        }
        else if (line.rfind("e ", 0) == 0)
        {
            unsigned ctl = 0, inst = 0;
            float p[3] = {}, o[9] = {};
            if (sscanf_s(line.c_str(), "e %x %x %f,%f,%f %f,%f,%f,%f,%f,%f,%f,%f,%f", &ctl, &inst, &p[0], &p[1], &p[2], &o[0], &o[1], &o[2], &o[3],
                         &o[4], &o[5], &o[6], &o[7], &o[8]) == 14)
                if (auto it = byCtl.find(ctl); it != byCtl.end())
                {
                    Control& k = out.controls[it->second];
                    k.hasPose = true;
                    memcpy(k.epos, p, sizeof p), memcpy(k.eori, o, sizeof o);
                }
        }
        else if (line.rfind("r ", 0) == 0 || line.rfind("r2 ", 0) == 0 || line.rfind("r3 ", 0) == 0 || line.rfind("x ", 0) == 0)
        {
            // (each part only after the one before it read whole: r 0..0x100, r2 0x100..0x440, r3 0x440..0x4C8)
            const size_t part = line[1] == '2' ? 2 : line[1] == '3' ? 3 : 1;
            const size_t sp = line.find(' ', part > 1 ? 3 : 2);
            const u32 ctl = static_cast<u32>(strtoul(line.c_str() + (part > 1 ? 3 : 2), nullptr, 16));
            auto it = byCtl.find(ctl);
            if (it == byCtl.end() || sp == std::string::npos)
                continue;
            Control& k = out.controls[it->second];
            if (line[0] == 'x')
                k.radius = strtof(line.c_str() + sp + 1, nullptr);
            else if (part == 3 ? k.raw.size() == 0x440 : part == 2 ? k.raw.size() == 0x100 : k.raw.empty())
            {
                const auto b = Hex(line.substr(sp + 1));
                k.raw.insert(k.raw.end(), b.begin(), b.end());
            }
        }
        else if (line.rfind("standings ", 0) == 0)
        {
            // `standings <ctl> <count> <hex>` (flmptest_classicref.h DumpControl: NN_PlayerInfo's table at [+0x410])
            std::istringstream in(line.substr(10));
            std::string hex;
            unsigned ctl = 0;
            int count = -1;
            in >> std::hex >> ctl >> std::dec >> count >> hex;
            if (auto it = byCtl.find(ctl); it != byCtl.end() && count >= 0)
            {
                out.controls[it->second].standingsCount = count;
                out.controls[it->second].standings = Hex(hex);
            }
        }
        else if (line == "FAULT" || line == "FAULT\r")
            out.recordsFault = true; // (flmptest_classicref.h DumpUi: the records' walk faulted; what follows it was never written)
        else if (line.rfind("uiskip ", 0) == 0)
            out.uiSkip = atoi(line.c_str() + 7);
        else if (line.rfind("mip0 ", 0) == 0)
            out.mip0 = static_cast<int>(strtoul(line.c_str() + 5, nullptr, 10));
        else if (line.rfind("option ", 0) == 0)
        {
            int i = 0, v = 0;
            if (sscanf_s(line.c_str() + 7, "%d %d", &i, &v) == 2)
                out.options[i] = v;
        }
        else if (line.rfind("font ", 0) == 0)
        {
            char nick[64] = {};
            float h = 0;
            if (sscanf_s(line.c_str(), "font %63s %f", nick, static_cast<unsigned>(sizeof nick), &h) == 2)
                out.fontHeights[nick] = h;
        }
        else if (line.rfind("camera ", 0) == 0)
        {
            const auto b = Hex(line.substr(7));
            out.camera.resize(b.size() / 4);
            memcpy(out.camera.data(), b.data(), out.camera.size() * 4);
        }
    }
    // what each mesh draw saw (`meshdraw holder=<h> inst=<i> tint=<5> [pos=<3> ori=<9>] model=<file>|<res2>`), over the records
    // read after the pass: the holder +0x80's control takes the drawn instance's model and colour, its pose kept aside
    // (Control::drawPos; its first draw)
    for (const std::string& md : meshDraws)
    {
        unsigned holder = 0, inst = 0;
        float t[5] = {}, p[3] = {}, o[9] = {};
        if (sscanf_s(md.c_str(), "meshdraw holder=%x inst=%x tint=%f,%f,%f,%f,%f", &holder, &inst, &t[0], &t[1], &t[2], &t[3], &t[4]) != 7)
            continue;
        auto it = byCtl.find(holder - 0x80);
        if (it == byCtl.end() || out.controls[it->second].drawSeen)
            continue;
        Control& k = out.controls[it->second];
        k.drawSeen = true;
        memcpy(k.drawTint, t, sizeof t);
        const size_t pp = md.find(" pos=");
        if (pp != std::string::npos &&
            sscanf_s(md.c_str() + pp, " pos=%f,%f,%f ori=%f,%f,%f,%f,%f,%f,%f,%f,%f", &p[0], &p[1], &p[2], &o[0], &o[1], &o[2], &o[3], &o[4],
                     &o[5], &o[6], &o[7], &o[8]) == 12)
            k.drawHasPose = true, memcpy(k.drawPos, p, sizeof p), memcpy(k.drawOri, o, sizeof o);
        const size_t mp = md.find(" model=");
        if (mp != std::string::npos)
        {
            const std::string s = md.substr(mp + 7);
            if (s != "?")
                k.model = s.substr(0, s.find('|'));
        }
    }
    ReadWireLog(dir, frame, out);
    return true;
}
} // namespace classic
