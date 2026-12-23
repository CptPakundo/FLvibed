// `flbench classic ...`: the native bench's classic-HUD drawer (audit 326_ unit C1; 328_). Two sources of draw commands, one
// drawer (cmd.h):
//   flbench classic replay --cap <capture size folder> [--frame n] [--out <bmp>] [--wrapper dxwrapper|none] [--sw]
//       [--except a,b,..] [--clear RRGGBB]
//       the game's own calls of a reference capture drawn again (level 2's replay: the drawer and the wrapper table alone);
//       --except leaves those draws out (the pixel check's mask: the other draws alone over FF00FF); [--only a,b,..] draws
//       those alone (an element's own pixels: the text's check, tools\bench\classic\text_check.ps1)
//   on either verb: --chain <folder holding the install's d3d8.dll> | system - drawn through that Direct3D 8 chain
//       (drawer8.cpp: the install's wrapper does its own rewrites) instead of the Direct3D 9 device and wrapper table
//   probes on either verb (reported, never defaults): --tss <stage>.<state>=<value>,.. forced on every draw; --shift dx,dy
//       pixels added to every transformed draw; --d3d9flags <CreateDevice flags>, --d3d9-backbuffer (the Direct3D 9 path:
//       the game's device flags, a multisampled back buffer instead of a render target; both ruled out in 328_ C1b);
//       --game-transforms on draw (the matched game draw's float transforms on each native draw; ruled out too)
//   draw reads the capture's library.txt (the session's material library, loads and deletions up to the frame) when there
//   flbench classic draw --install <game folder> --cap <capture size folder> [--frame n] [--controls a,b,..] [--size WxH]
//       [--clear RRGGBB] [--out <bmp>] [--wrapper dxwrapper|none] [--sw]
//       the named controls' art built natively from the install's files, each placed as the capture's control records say
//       (the material clocks read from the capture's draws), drawn over the flat backdrop; at the capture's size the level-2
//       check compares every native draw with the game's (states, transforms, material, texture bytes, vertices, indices) and
//       <out>.elements.txt names the capture's draws each control matched (the pixel check's regions:
//       tools\bench\classic\classic_compare.py)
// Exit: 0 drawn (and, at the capture's size, every draw matched), 1 an argument or file error, 4 a level-2 difference, 5 the
// device refused.
#include "capture.h"
#include "cmd.h"
#include "hud2_native.h"
#include "model.h"
#include "records.h"
#include "../safefmt.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

#pragma comment(lib, "version.lib")

namespace classic
{
namespace
{
std::string Arg(int argc, char** argv, const char* name, const std::string& def = "")
{
    for (int i = 2; i + 1 < argc; ++i)
        if (!strcmp(argv[i], name))
            return argv[i + 1];
    return def;
}
bool Flag(int argc, char** argv, const char* name)
{
    for (int i = 2; i < argc; ++i)
        if (!strcmp(argv[i], name))
            return true;
    return false;
}
// A DLL's file version (its VS_FIXEDFILEINFO): false when the file or its version resource is not there
bool DllVersion(const std::string& path, unsigned& major, unsigned& minor)
{
    DWORD unused = 0;
    const DWORD n = GetFileVersionInfoSizeA(path.c_str(), &unused);
    if (!n)
        return false;
    std::vector<char> buf(n);
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    if (!GetFileVersionInfoA(path.c_str(), 0, n, buf.data()) ||
        !VerQueryValueA(buf.data(), "\\", reinterpret_cast<void**>(&fi), &len) || !fi || len < sizeof(VS_FIXEDFILEINFO))
        return false;
    major = HIWORD(fi->dwFileVersionMS), minor = LOWORD(fi->dwFileVersionMS);
    return true;
}
std::string LowerKey(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}

// The wrapper's table from the install's own files: dxwrapper.ini (D3d8to9, AnisotropicFiltering, AntiAliasing) when the
// install's EXE holds a d3d8.dll beside it; else none (the system's Direct3D 8). `which` forces one.
Wrapper WrapperOf(const std::string& root, const std::string& which)
{
    Wrapper w;
    if (which == "none")
        return w;
    std::ifstream ini(root + "\\EXE\\dxwrapper.ini");
    if (!ini && which.empty())
        return w;
    std::map<std::string, std::string> kv;
    std::string line;
    while (std::getline(ini, line))
    {
        line = line.substr(0, line.find(';'));
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        k.erase(k.find_last_not_of(" \t") + 1), k.erase(0, k.find_first_not_of(" \t"));
        v.erase(v.find_last_not_of(" \t\r") + 1), v.erase(0, v.find_first_not_of(" \t"));
        kv[LowerKey(k)] = v;
    }
    w.name = "dxwrapper (D3d8to9 " + kv["d3d8to9"] + ", AnisotropicFiltering " + kv["anisotropicfiltering"] + ", AntiAliasing " +
             kv["antialiasing"] + ")";
    w.filterToAniso = atoi(kv["anisotropicfiltering"].c_str()) != 0;
    // MAG too, or MIN only: measured per dxwrapper.dll version (326_ "PROOFS 3": 1.3.7700.25 of HD Edition 0.7.1 reads both
    // back ANISOTROPIC; 1.9.8700.25 of upstream HD Edition reads MAG LINEAR, MIN ANISOTROPIC); a version not read keeps both
    unsigned major = 0, minor = 0;
    w.magToAniso = !(DllVersion(root + "\\EXE\\dxwrapper.dll", major, minor) && (major > 1 || (major == 1 && minor >= 9)));
    if (w.filterToAniso)
        w.name += w.magToAniso ? ", MIN and MAG anisotropic" : ", MIN anisotropic, MAG as asked (dxwrapper 1.9 and later)";
    w.maxAniso = static_cast<u32>(atoi(kv["anisotropicfiltering"].c_str()) > 1 ? atoi(kv["anisotropicfiltering"].c_str()) : 0);
    w.mipToLinear = false; // the capture's calls already carry the mip filter the game ends with (POINT on stage 0): see 328_
    w.msaa = atoi(kv["antialiasing"].c_str()) != 0;
    w.msaaOffOnPointSampler = true;
    w.transparencySupersampling = w.msaa; // dxwrapper sets ADAPTIVETESS_Y 'SSAA' at each BeginScene (328_ C1b, 341_ C6c)
    return w;
}

// The install's Direct3D 8 chain: `dir` holds its d3d8.dll ("system" = the system's); the device flags as rp8.dll reads them
// from dacom.ini [RenderPipeline] (decomp RP8\RP8.cpp:2609-2627: FPU_PRESERVE 0x2, MULTITHREADED 0x4, PUREDEVICE 0x10;
// SOFTWARE_VERTEXPROCESSING 0x20, else MIXED 0x80, else HARDWARE 0x40 whatever HARDWARE_VERTEXPROCESSING says). The ini is
// the chain folder's own dacom.ini, else the install's EXE\dacom.ini.
Chain ChainOf(const std::string& dir, const std::string& install)
{
    Chain c;
    c.dir = dir == "system" ? "" : dir;
    if (!c.dir.empty()) // absolute: LoadLibraryEx's altered search path needs it
    {
        char full[MAX_PATH * 2];
        const DWORD n = GetFullPathNameA(c.dir.c_str(), sizeof full, full, nullptr);
        if (n && n < sizeof full)
            c.dir = full;
        while (c.dir.size() > 3 && (c.dir.back() == '\\' || c.dir.back() == '/'))
            c.dir.pop_back();
    }
    std::string ini = c.dir + "\\dacom.ini";
    std::ifstream f(ini);
    if (!f && !install.empty())
        ini = install + "\\EXE\\dacom.ini", f.open(ini);
    if (!f)
    {
        c.how = "no dacom.ini: rp8's default HARDWARE_VERTEXPROCESSING";
        return c;
    }
    std::map<std::string, std::string> kv;
    std::string line;
    bool in = false;
    while (std::getline(f, line))
    {
        line = line.substr(0, line.find(';'));
        line.erase(line.find_last_not_of(" \t\r") + 1), line.erase(0, line.find_first_not_of(" \t"));
        if (!line.empty() && line[0] == '[')
        {
            in = LowerKey(line) == "[renderpipeline]";
            continue;
        }
        const size_t eq = line.find('=');
        if (!in || eq == std::string::npos)
            continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        k.erase(k.find_last_not_of(" \t") + 1), v.erase(0, v.find_first_not_of(" \t"));
        kv[LowerKey(k)] = LowerKey(v);
    }
    auto on = [&](const char* k) {
        auto it = kv.find(k);
        if (it == kv.end() || it->second.empty())
            return false;
        const std::string& v = it->second;
        return v == "true" || v == "yes" || (isdigit(static_cast<unsigned char>(v[0])) && strtoul(v.c_str(), nullptr, 0) != 0);
    };
    c.behaviour = (on("fpu_preserve") ? 0x2 : 0) | (on("multithreaded") ? 0x4 : 0) | (on("puredevice") ? 0x10 : 0) |
                  (on("software_vertexprocessing") ? 0x20 : on("mixed_vertexprocessing") ? 0x80 : 0x40);
    char b[64];
    sprintf_s(b, "behaviour 0x%lX", c.behaviour);
    c.how = std::string(b) + " from " + ini + " [RenderPipeline]";
    return c;
}

bool Near(const std::array<float, 16>& a, const std::array<float, 16>& b, float eps)
{
    for (int i = 0; i < 16; ++i)
        if (std::fabs(a[i] - b[i]) > eps)
            return false;
    return true;
}

// The level-2 check of one native draw against the game's: what differs, "" when nothing
std::string Level2(const DrawCmd& n0, const DrawCmd& g, const std::string& gameTex0, const Wrapper& wr)
{
    // the native draw as the device holds it after the wrapper's table (the capture reads the device after the wrapper)
    DrawCmd n = n0;
    // (MAG only where the wrapper turns it too: 1.9.8700.25, upstream HD Edition's, turns MIN only - its captures read MAG
    // LINEAR, 326_ "PROOFS 3"; rewritten both ways, every upstream model draw read "DIFFERS tss0.16=3/game 2": 326_ "GAPS")
    if (wr.filterToAniso)
        for (int k : {16, 17})
            if ((k == 17 || wr.magToAniso) && n.st[0].tss.count(k) && n.st[0].tss[k] == 2)
                n.st[0].tss[k] = 3;
    // the stage-0 states that decide a pixel: each must be set natively
    for (int k : {1, 2, 3, 4, 5, 6, 11, 13, 14, 16, 17, 18, 24})
        if (!n.st[0].tss.count(k) && g.st[0].tss.count(k))
            n.st[0].tss[k] = 0xDEAD;
    std::ostringstream o;
    for (const auto& r : n.rs)
    {
        auto it = g.rs.find(r.first);
        if (it == g.rs.end() || it->second != r.second)
            o << " rs" << r.first << "=" << std::hex << r.second << "/game " << (it == g.rs.end() ? 0xDEAD : it->second) << std::dec;
    }
    for (const auto& r : g.rs)
        if (!n.rs.count(r.first))
            o << " rs" << r.first << " not set natively (game " << std::hex << r.second << std::dec << ")";
    for (int s = 0; s < 2; ++s)
        for (const auto& t : n.st[s].tss)
        {
            auto it = g.st[s].tss.find(t.first);
            if (it == g.st[s].tss.end() || it->second != t.second)
                o << " tss" << s << "." << t.first << "=" << t.second << "/game " << (it == g.st[s].tss.end() ? 0xDEAD : it->second);
        }
    auto ttf = n.st[0].tss.find(24);
    if (ttf != n.st[0].tss.end() && ttf->second && !Near(n.st[0].tt, g.st[0].tt, 2e-6f))
    {
        char b[200];
        sprintf_s(b, " texture transform (%.9g,%.9g,%.9g,%.9g / game %.9g,%.9g,%.9g,%.9g)", n.st[0].tt[0], n.st[0].tt[5], n.st[0].tt[8],
                  n.st[0].tt[9], g.st[0].tt[0], g.st[0].tt[5], g.st[0].tt[8], g.st[0].tt[9]);
        o << b;
    }
    if (!Near(n.world, g.world, 1e-6f))
        o << " world";
    if (!Near(n.view, g.view, 1e-6f))
        o << " view";
    if (!Near(n.proj, g.proj, 2e-6f))
    {
        char b[120];
        sprintf_s(b, " proj(%.9g,%.9g / game %.9g,%.9g)", n.proj[0], n.proj[5], g.proj[0], g.proj[5]);
        o << b;
    }
    // (the material only where lighting reads it: with D3DRS_LIGHTING off in both the device ignores it, and a draw that sets
    // none - the GL layer's quads, 326_ "GAPS" - holds whatever the draw before left)
    const auto lit = [](const DrawCmd& d) { auto l = d.rs.find(137); return l == d.rs.end() || l->second != 0; };
    for (int i = 0; i < 17 && (lit(n) || lit(g)); ++i)
        if (std::fabs(n.mat[i] - g.mat[i]) > 1e-6f)
        {
            o << " material";
            break;
        }
    const std::string nh = n.st[0].tex ? TextureHash(*n.st[0].tex) : "0";
    const std::string gh = gameTex0.substr(0, gameTex0.find(':'));
    if (nh != gh)
        o << " texture " << nh << "/game " << gh;
    else if (n.st[0].tex && g.st[0].tex && n.st[0].tex->levels.size() != g.st[0].tex->levels.size())
        o << " texture levels " << n.st[0].tex->levels.size() << "/game " << g.st[0].tex->levels.size();
    if (n.fvf != g.fvf || n.verts != g.verts)
        o << " vertices";
    if (n.idx != g.idx || n.prims != g.prims)
        o << " indices";
    return o.str();
}
} // namespace

int TextMain(int argc, char** argv);  // classic\text_verb.cpp
int FrameMain(int argc, char** argv); // classic\frame_verb.cpp (audit 335_)
int RichMain(int argc, char** argv);  // classic\rich_verb.cpp (audit 339_ C2b)
int Hud2Main(int argc, char** argv);  // classic\hud2_native.cpp
int GrabGpuMain(int argc, char** argv); // classic\grabgpu8.cpp (the held portrait copied on the card: Reset + picture, TEST-ONLY)
int LumGpuMain(int argc, char** argv);  // classic\lumgpu8.cpp (HUD 2's wash-out pass on the device vs the bench, TEST-ONLY)
int HeadGpuMain(int argc, char** argv); // classic\headgpu8.cpp (the speaker's head's two forms: the game's device vs HeadTexel, TEST-ONLY)

// ------------------------------------------------------------------ the drawer fed by control records (records.h)
struct RecordDrawer::Impl
{
    Install in;
    std::array<float, 16> proj{};
    InstallStates states;
    Wrapper wr;
    int w = 0, h = 0;
};

bool RecordDrawer::Open(const std::string& install, const std::vector<std::string>& loadOrder, int w, int h, std::string& error)
{
    auto p = std::make_shared<Impl>();
    p->w = w, p->h = h;
    if (!OpenInstall(install, p->in))
        return error = p->in.error, false;
    std::string session;
    if (!loadOrder.empty())
        LoadSession(p->in, loadOrder, session);
    std::string how;
    if (!InterfaceProjection(install, w, h, p->proj, how))
        return error = how, false;
    if (!ReadInstallStates(install, p->states))
        return error = p->states.how, false;
    p->wr = WrapperOf(install, "");
    impl_ = p;
    return true;
}

bool RecordDrawer::Draw(const std::vector<RecordControl>& controls, uint32_t clear, std::vector<uint32_t>& bgra, std::string& report)
{
    if (!impl_)
        return report += "not open\n", false;
    Impl& p = *impl_;
    std::vector<DrawCmd> cmds;
    for (const RecordControl& k : controls)
    {
        std::string err;
        auto model = LoadModel(p.in, k.model, err);
        if (!model)
        {
            report += k.name + ": " + err + "\n";
            continue;
        }
        Placement at;
        memcpy(at.m, k.m, sizeof at.m);
        memcpy(at.pos, k.pos, sizeof at.pos);
        at.proj = p.proj, at.w = p.w, at.h = p.h, at.tag = k.name, at.states = &p.states; // (the material clocks at 0: not in the record)
        if (!BuildDraws(p.in, *model, at, cmds, err))
            report += k.name + ": " + err + "\n";
    }
    Target tg;
    tg.w = p.w, tg.h = p.h, tg.clear = clear;
    Result res;
    if (!Render(tg, cmds, p.wr, res))
        return report += res.error + "\n", false;
    bgra.swap(res.bgra);
    return true;
}
int RecordDrawer::Width() const { return impl_ ? impl_->w : 0; }
int RecordDrawer::Height() const { return impl_ ? impl_->h : 0; }

namespace
{
int Verbs(int argc, char** argv);
}

int Main(int argc, char** argv)
{
    // every classic verb runs in a child no foreground process started: none of its windows may take the maintainer's foreground
    // (nofocus.h lock 1)
    int relaunched = 0;
    if (nofocus::Relaunch(relaunched))
        return relaunched;
    // an exception out of a verb ends it with its name, exit 7, nothing drawn (28 Nov 2026: a std::bad_alloc while the machine's
    // commit was spent ended a HUD 2 draw by abort(), its picture missing and no line saying why: nofocus.h "a draw that fails")
    try
    {
        return Verbs(argc, argv);
    }
    catch (const std::bad_alloc&)
    {
        fprintf(stderr, "flbench classic: OUT OF MEMORY (std::bad_alloc; nothing drawn); %s\n", nofocus::MemoryNote().c_str());
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "flbench classic: an exception ended the verb (%s; nothing drawn); %s\n", e.what(), nofocus::MemoryNote().c_str());
    }
    return 7;
}

namespace
{
int Verbs(int argc, char** argv)
{
    if (argc < 3)
        return fprintf(stderr, "usage: flbench classic replay|draw|text|frame ... (tools\\bench\\classic\\classic.cpp)\n"), 1;
    // --code-exe <decrypted Freelancer.exe> on any verb: an install whose own exe is SafeDisc-encrypted on disk (the CD's)
    // reads its code from a decrypted exe of the same build (model.h SetCodeExe; audit 326_ E4)
    if (!Arg(argc, argv, "--code-exe").empty())
    {
        std::string why;
        if (Arg(argc, argv, "--install").empty() || !SetCodeExe(Arg(argc, argv, "--install"), Arg(argc, argv, "--code-exe"), why))
            return fprintf(stderr, "flbench classic: --code-exe refused: %s\n", why.empty() ? "--install needed" : why.c_str()), 1;
        printf("code: %s\n", why.c_str());
    }
    if (!strcmp(argv[2], "text"))
        return TextMain(argc, argv);
    if (!strcmp(argv[2], "frame"))
        return FrameMain(argc, argv);
    if (!strcmp(argv[2], "rich"))
        return RichMain(argc, argv);
    if (!strcmp(argv[2], "hud2"))
        return Hud2Main(argc, argv); // classic\hud2_native.cpp (audit 341_)
    if (!strcmp(argv[2], "grabgpu"))
        return GrabGpuMain(argc, argv);
    if (!strcmp(argv[2], "lumgpu"))
        return LumGpuMain(argc, argv);
    if (!strcmp(argv[2], "headgpu"))
        return HeadGpuMain(argc, argv);
    const std::string verb = argv[2], capDir = Arg(argc, argv, "--cap"), install = Arg(argc, argv, "--install");
    const int frame = atoi(Arg(argc, argv, "--frame", "0").c_str());
    Capture cap;
    if (capDir.empty() || !ReadCapture(capDir, frame, cap))
        return fprintf(stderr, "flbench classic: %s\n", capDir.empty() ? "--cap <capture size folder> needed" : cap.error.c_str()), 1;
    const Wrapper wr = WrapperOf(install.empty() ? capDir + "\\..\\..\\none" : install, Arg(argc, argv, "--wrapper", install.empty() ? "dxwrapper-default" : ""));
    Target tg;
    tg.w = cap.w, tg.h = cap.h, tg.clear = cap.colour, tg.softwareVertexProcessing = Flag(argc, argv, "--sw");
    tg.behaviour = strtoul(Arg(argc, argv, "--d3d9flags", "0").c_str(), nullptr, 0); // probes of the Direct3D 9 path
    tg.backBuffer = Flag(argc, argv, "--d3d9-backbuffer");
    std::string out = Arg(argc, argv, "--out");
    Result res;
    // --chain <folder holding the install's d3d8.dll> | system: draw through that Direct3D 8 chain instead of this drawer's own
    // Direct3D 9 device and wrapper table (drawer8.cpp)
    const bool useChain = !Arg(argc, argv, "--chain").empty();
    const Chain chain = useChain ? ChainOf(Arg(argc, argv, "--chain"), install) : Chain{};
    // --tss <stage>.<state>=<value>[,...]: a stage state forced on every replayed draw (a probe of what the card does: which
    // filter, mip filter or anisotropy reproduces the game's pixels; reported, never a default)
    for (int i = 2; i + 1 < argc; ++i)
        if (!strcmp(argv[i], "--tss"))
        {
            std::stringstream ss(argv[i + 1]);
            std::string item;
            while (std::getline(ss, item, ','))
            {
                int s = 0, k = 0;
                unsigned v = 0;
                if (sscanf_s(item.c_str(), "%d.%d=%u", &s, &k, &v) == 3 && s >= 0 && s < 4)
                    for (DrawCmd& d : cap.draws)
                        d.st[s].tss[k] = v;
            }
        }
    // [--rs-draws a,b,..|all] --rs <state>=<value>[,...] (repeatable, in order): a render state forced on the replayed draws
    // the last --rs-draws names (positions in the frame; every draw before any) - a probe like --tss: which device state
    // reproduces the game's pixels; reported, never a default
    {
        std::vector<bool> pick;
        for (int a = 2; a + 1 < argc; ++a)
        {
            if (!strcmp(argv[a], "--rs-draws"))
            {
                pick.clear();
                if (strcmp(argv[a + 1], "all") != 0)
                {
                    pick.assign(cap.draws.size(), false);
                    std::stringstream ss(argv[a + 1]);
                    std::string x;
                    while (std::getline(ss, x, ','))
                        if (!x.empty() && static_cast<size_t>(atoi(x.c_str())) < pick.size())
                            pick[static_cast<size_t>(atoi(x.c_str()))] = true;
                }
                continue;
            }
            if (strcmp(argv[a], "--rs") != 0)
                continue;
            std::stringstream ss(argv[a + 1]);
            std::string item;
            while (std::getline(ss, item, ','))
            {
                int k = 0;
                unsigned v = 0;
                if (sscanf_s(item.c_str(), "%d=%u", &k, &v) == 2)
                    for (size_t i = 0; i < cap.draws.size(); ++i)
                        if (pick.empty() || pick[i])
                            cap.draws[i].rs[k] = v;
            }
        }
    }
    // --shift dx,dy: every transformed draw moved by a fraction of a pixel (a probe of the rasterisation's offset between the
    // game's device path and this one; reported, never a default)
    {
        float dx = 0, dy = 0;
        if (sscanf_s(Arg(argc, argv, "--shift").c_str(), "%f,%f", &dx, &dy) == 2)
            for (DrawCmd& d : cap.draws)
                if ((d.fvf & 0xE) != 4 && d.vp[2] && d.vp[3])
                    d.proj[8] += 2 * dx / static_cast<float>(d.vp[2]) * d.proj[11],
                        d.proj[9] -= 2 * dy / static_cast<float>(d.vp[3]) * d.proj[11];
    }
    if (verb == "replay")
    {
        Wrapper w = wr;
        if (install.empty() && Arg(argc, argv, "--wrapper") != "none")
            w.name = "dxwrapper (assumed: no --install)", w.filterToAniso = true, w.magToAniso = true, w.msaa = true, w.msaaOffOnPointSampler = true,
            w.transparencySupersampling = true;
        // --except a,b,..: those draws (positions in the frame) left out - the other draws alone, the pixel check's mask of
        // what is not an element's (classic_compare.py --others)
        std::vector<DrawCmd> draws = cap.draws;
        // --only a,b,..: those draws alone (an element's own pixels over a backdrop no art uses: the text's check, 334_)
        const std::string except = Arg(argc, argv, "--except"), only = Arg(argc, argv, "--only");
        if (!except.empty() || !only.empty())
        {
            std::vector<bool> drop(draws.size(), !only.empty());
            std::stringstream ss(only.empty() ? except : only);
            std::string x;
            while (std::getline(ss, x, ','))
                if (!x.empty() && static_cast<size_t>(atoi(x.c_str())) < drop.size())
                    drop[static_cast<size_t>(atoi(x.c_str()))] = only.empty();
            std::vector<DrawCmd> kept;
            for (size_t i = 0; i < draws.size(); ++i)
                if (!drop[i])
                    kept.push_back(draws[i]);
            draws.swap(kept);
        }
        if (!Arg(argc, argv, "--clear").empty())
            tg.clear = static_cast<u32>(strtoul(Arg(argc, argv, "--clear").c_str(), nullptr, 16));
        // --warm: every texture drawn once before the picture (hud2_native.h WarmUp: the card's first use of a texture, 341_;
        // the game's textures are warm unless it uploaded them in the frame: audit 335_ "E2 part 4")
        if (Flag(argc, argv, "--warm"))
        {
            // --warm-n N: the warm-up drawn N times (a probe of how much history the card needs)
            const int n = (std::max)(1, atoi(Arg(argc, argv, "--warm-n", "1").c_str()));
            std::vector<DrawCmd> warm, all;
            WarmUp(draws, tg.clear, tg.w, tg.h, warm);
            const bool present = Flag(argc, argv, "--warm-present"); // each warm-up ends its frame (drawer8: a Present)
            DrawCmd mark;
            mark.tag = "present";
            for (int i = 0; i < n; ++i)
            {
                all.insert(all.end(), warm.begin(), warm.end());
                if (present)
                    all.push_back(mark), all.push_back(warm.back()); // (a discarded back buffer: the backdrop filled again)
            }
            draws.insert(draws.begin(), all.begin(), all.end());
        }
        if (!(useChain ? RenderChain(tg, draws, chain, res) : Render(tg, draws, w, res)))
            return fprintf(stderr, "flbench classic: %s\n", res.error.c_str()), 5;
        if (out.empty())
            out = capDir + "\\replay_" + std::to_string(frame) + ".bmp";
        if (!WriteFrame(out, res.bgra.data(), res.w, res.h))
            return 5; // (WriteFrame named why on stderr: a verb never ends well with no picture)
        printf("replay frame %d: %d draws drawn, %d failed, %s; %s -> %s\n", frame, res.drawn, res.failed, res.device.c_str(),
               useChain ? ("the install's chain (" + chain.how + ")").c_str() : ("wrapper " + w.name).c_str(), out.c_str());
        return 0;
    }
    if (verb != "draw")
        return fprintf(stderr, "flbench classic: unknown verb %s\n", verb.c_str()), 1;
    if (install.empty())
        return fprintf(stderr, "flbench classic draw: --install <game folder> needed\n"), 1;
    const std::string size = Arg(argc, argv, "--size");
    if (!size.empty() && sscanf_s(size.c_str(), "%dx%d", &tg.w, &tg.h) != 2)
        return fprintf(stderr, "flbench classic draw: --size WxH\n"), 1;
    const bool atCaptureSize = tg.w == cap.w && tg.h == cap.h;
    const std::string clear = Arg(argc, argv, "--clear");
    if (!clear.empty())
        tg.clear = static_cast<u32>(strtoul(clear.c_str(), nullptr, 16));
    Install in;
    if (!OpenInstall(install, in))
        return fprintf(stderr, "flbench classic: %s\n", in.error.c_str()), 1;
    // the session's model load order (the capture's loads.txt): the global material and texture libraries
    std::string sessionReport;
    {
        std::ifstream lf(capDir + "\\loads.txt");
        std::vector<std::string> order;
        std::string l;
        while (std::getline(lf, l))
            if (!l.empty())
                order.push_back(l);
        if (order.empty())
            sessionReport = "session: no loads.txt: each model's own libraries only\n";
        else
            LoadSession(in, order, sessionReport);
        // the material library as the game held it at this frame, loads and deletions (library.txt: 328_ C1b); without the
        // log, the first definition in load order stands (wrong when a group was deleted before a later file defined the name)
        if (!LoadSessionLog(in, capDir + "\\library.txt", frame, sessionReport))
            sessionReport += "session: no library.txt: materials by first load (deletions not known)\n";
    }
    std::array<float, 16> proj{};
    std::string how;
    if (!InterfaceProjection(install, tg.w, tg.h, proj, how))
        return fprintf(stderr, "flbench classic: %s\n", how.c_str()), 1;
    InstallStates states;
    if (!ReadInstallStates(install, states))
        return fprintf(stderr, "flbench classic: %s\n", states.how.c_str()), 1;
    std::vector<std::string> names;
    {
        std::stringstream ss(Arg(argc, argv, "--controls", "NNBackground,ManeuverFrame,ManeuverTab"));
        std::string x;
        while (std::getline(ss, x, ','))
            names.push_back(x);
    }
    std::vector<DrawCmd> cmds;
    std::vector<std::pair<std::string, std::pair<size_t, size_t>>> spans; // control -> its native draws [a, b)
    std::ostringstream report;
    report << "classic draw " << tg.w << "x" << tg.h << " from " << install << "\ncamera: " << how << "\nwrapper: " << wr.name << "\n"
           << "install states: " << states.how << "\n" << sessionReport;
    int problems = 0;
    for (const std::string& name : names)
    {
        const Control* k = FindControl(cap, name);
        if (!k || k->model.empty())
        {
            report << name << ": " << (k ? "no model recorded for it" : "not in the capture's records") << "\n";
            ++problems;
            continue;
        }
        std::string err;
        auto model = LoadModel(in, k->model, err);
        if (!model)
        {
            report << name << ": " << err << "\n";
            ++problems;
            continue;
        }
        Placement at;
        memcpy(at.m, k->m, sizeof at.m);
        memcpy(at.pos, k->pos, sizeof at.pos);
        at.proj = proj, at.w = tg.w, at.h = tg.h, at.tag = name, at.states = &states;
        // the mesh holder's colour, a HUDIconMaterial's ambient and alpha (model.h Placement::tint)
        k->Tint(at.tint);
        // the material clocks: from the capture's draw of each animated material (the same world, the material's texture); the
        // materials as BuildDraws takes them (ResolveMaterial: the session's animation binding). The control's place only (this
        // verb's captures hold no engine pose): a part away from the origin is clocked by the frame verb (frame_verb.cpp)
        for (u32 crc : MaterialsOf(in, *model))
            if (const MatDef* md = ResolveMaterial(in, *model, crc); md && md->anim)
                for (size_t i = 0; i < cap.draws.size(); ++i)
                {
                    const DrawCmd& g = cap.draws[i];
                    auto f = g.st[0].tss.find(24);
                    if (f == g.st[0].tss.end() || !f->second || std::fabs(g.world[12] - k->pos[0]) > 1e-6f || std::fabs(g.world[13] - k->pos[1]) > 1e-6f)
                        continue;
                    std::shared_ptr<Texture> tex;
                    if (auto s = in.sessionTex.find(LowerKey(md->dt)); s != in.sessionTex.end())
                        tex = s->second;
                    else if (auto o = model->textures.find(LowerKey(md->dt)); o != model->textures.end())
                        tex = o->second;
                    if (!tex || tex->levels.empty() || cap.drawTex0[i].substr(0, 16) != TextureHash(*tex))
                        continue;
                    at.animTime[LowerKey(md->name)] = AnimTimeOf(*md->anim, g.st[0].tt);
                    const std::string b = benchfmt::Fmt("%s: %s clock %.6f s (from the capture's draw %zu)\n", name.c_str(), md->name.c_str(),
                                                        at.animTime[LowerKey(md->name)], i);
                    report << b;
                    break;
                }
        const size_t a = cmds.size();
        if (!BuildDraws(in, *model, at, cmds, err))
        {
            report << name << ": " << err << "\n";
            ++problems;
            continue;
        }
        spans.push_back({name, {a, cmds.size()}});
        report << name << ": " << k->model << ", " << (cmds.size() - a) << " draws\n";
    }
    // level 2: each native draw against the game's draw with the same world, vertices and indices
    std::ostringstream elements;
    int l2bad = 0;
    if (atCaptureSize)
        for (const auto& sp : spans)
        {
            elements << "element " << sp.first << " draws";
            for (size_t i = sp.second.first; i < sp.second.second; ++i)
            {
                const DrawCmd& n = cmds[i];
                size_t best = SIZE_MAX;
                for (size_t j = 0; j < cap.draws.size() && best == SIZE_MAX; ++j)
                    if (Near(n.world, cap.draws[j].world, 1e-5f) && n.verts == cap.draws[j].verts && n.idx == cap.draws[j].idx)
                        best = j;
                if (best == SIZE_MAX)
                {
                    report << "  L2 " << n.tag << ": NO game draw with its world, vertices and indices";
                    for (size_t j = 0; j < cap.draws.size(); ++j)
                        if (Near(n.world, cap.draws[j].world, 1e-5f) && n.verts.size() == cap.draws[j].verts.size())
                            report << " (game draw " << j << ": vertices " << (n.verts == cap.draws[j].verts ? "equal" : "differ")
                                   << ", indices " << (n.idx == cap.draws[j].idx ? "equal" : "differ") << ")";
                    report << "\n";
                    ++l2bad;
                    continue;
                }
                elements << " " << best;
                const std::string d = Level2(n, cap.draws[best], cap.drawTex0[best], wr);
                // a probe (--game-transforms): the game's own float transforms on the matched native draw (whether a
                // difference below level 2's tolerance moves a pixel)
                if (Flag(argc, argv, "--game-transforms"))
                    cmds[i].world = cap.draws[best].world, cmds[i].view = cap.draws[best].view, cmds[i].proj = cap.draws[best].proj,
                    cmds[i].st[0].tt = cap.draws[best].st[0].tt;
                report << "  L2 " << n.tag << " = game draw " << best << (d.empty() ? ": EQUAL" : ": DIFFERS" + d) << "\n";
                if (!d.empty())
                    ++l2bad;
            }
            elements << "\n";
        }
    if (!(useChain ? RenderChain(tg, cmds, chain, res) : Render(tg, cmds, wr, res)))
        return fprintf(stderr, "flbench classic: %s\n", res.error.c_str()), 5;
    if (out.empty())
        out = capDir + "\\native_" + std::to_string(frame) + ".bmp";
    if (!WriteFrame(out, res.bgra.data(), res.w, res.h))
        return 5; // (WriteFrame named why on stderr)
    if (useChain)
        report << "chain: " << chain.how << "\n";
    report << "device: " << res.device << "; " << res.drawn << " drawn, " << res.failed << " failed -> " << out << "\n";
    if (atCaptureSize)
        report << "level 2: " << (l2bad ? std::to_string(l2bad) + " draws differ" : "every native draw EQUAL to the game's") << "\n";
    std::ofstream(out + ".report.txt") << report.str();
    if (atCaptureSize)
        std::ofstream(out + ".elements.txt") << elements.str();
    fputs(report.str().c_str(), stdout);
    return problems ? 1 : l2bad ? 4 : 0;
}
} // namespace
} // namespace classic
