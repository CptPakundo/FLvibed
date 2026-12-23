// `flbench classic text ...`: the native text (audit 326_ C2; 334_; text.h).
//   flbench classic text --install <game folder> --size WxH --font <nickname> (--text <UTF-8> | --ids <n>) [--out <bmp>]
//       the font's fit at that screen, the string's extent and pages (each page's drawn-part hash); --ids takes the string
//       from the install's resource DLLs; --out writes the first page as a grey picture for a look
//   flbench classic text --install <game folder> --cap <capture size folder> [--frame n] [--out <bmp>] [--chain <folder>|system]
//       the judge (JudgeText below): the frame's logged text calls made natively and checked; exit 4 when one differs;
//       --chain draws the composite through the install's Direct3D 8 chain (as `classic replay --chain`)
//   flbench classic text --install <game folder> --cap <capture size folder> [--frame n] --strings <UTF-8 lines file>
//       every line in every fonts.ini font at the capture's size, against every string page the frame drew (the drawn part
//       by the draw's own texture coordinates): which line and font made which page, byte for byte
// Exit: 0 done, 1 an argument or file error.
#include "capture.h"
#include "model.h"
#include "text.h"
#include "../safefmt.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>

namespace classic
{
namespace
{
std::string TArg(int argc, char** argv, const char* name, const std::string& def = "")
{
    for (int i = 2; i + 1 < argc; ++i)
        if (!strcmp(argv[i], name))
            return argv[i + 1];
    return def;
}
std::wstring FromUtf8(const std::string& s)
{
    if (s.empty())
        return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
} // namespace

// The install's string tables as the game reads them (ids >> 16 = the DLL: 0 resources.dll, then freelancer.ini [Resources]
// DLL = in order; ids & 0xFFFF the string): every string to its first ids, so a text the game drew is named by the install's
// own id. Loaded as data, never run.
std::map<std::wstring, u32> InstallStrings(const std::string& root, std::string& how)
{
    std::map<std::wstring, u32> out;
    std::vector<std::string> dlls = {"resources.dll"};
    std::ifstream ini(root + "\\EXE\\freelancer.ini");
    std::string line;
    bool inRes = false;
    while (std::getline(ini, line))
    {
        line = line.substr(0, line.find(';'));
        const size_t a = line.find_first_not_of(" \t");
        if (a == std::string::npos)
            continue;
        line = line.substr(a);
        line.erase(line.find_last_not_of(" \t\r") + 1);
        if (line[0] == '[')
            inRes = _stricmp(line.c_str(), "[Resources]") == 0;
        else if (inRes && _strnicmp(line.c_str(), "dll", 3) == 0 && line.find('=') != std::string::npos)
        {
            std::string v = line.substr(line.find('=') + 1);
            v.erase(0, v.find_first_not_of(" \t"));
            dlls.push_back(v);
        }
    }
    size_t n = 0;
    for (size_t d = 0; d < dlls.size(); ++d)
    {
        HMODULE m = LoadLibraryExA((root + "\\EXE\\" + dlls[d]).c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        if (!m)
            continue;
        for (u32 block = 1; block <= 4096; ++block)
        {
            HRSRC r = FindResourceW(m, MAKEINTRESOURCEW(block), MAKEINTRESOURCEW(6)); // RT_STRING
            if (!r)
                continue;
            const u16* p = static_cast<const u16*>(LockResource(LoadResource(m, r)));
            const DWORD size = SizeofResource(m, r) / 2;
            DWORD at = 0;
            for (u32 k = 0; k < 16 && p && at < size; ++k)
            {
                const u16 len = p[at++];
                if (len && at + len <= size)
                {
                    const std::wstring s(reinterpret_cast<const wchar_t*>(p + at), len);
                    const u32 ids = (static_cast<u32>(d) << 16) | ((block - 1) * 16 + k);
                    out.emplace(s, ids);
                    ++n;
                }
                at += len;
            }
        }
        FreeLibrary(m);
    }
    how = std::to_string(n) + " strings in " + std::to_string(dlls.size()) + " resource DLLs (resources.dll + freelancer.ini [Resources])";
    return out;
}

// A string page as the capture holds it: the draw, its texture and the part its quads show
struct CapPage
{
    size_t draw = 0;
    std::shared_ptr<const Texture> tex;
    int usedW = 0, usedH = 0, quads = 0;
    std::string hash; // UsedHash of the drawn part
};
std::vector<CapPage> CapturePages(const Capture& cap)
{
    std::vector<CapPage> out;
    for (size_t i = 0; i < cap.draws.size(); ++i)
    {
        const DrawCmd& d = cap.draws[i];
        if (d.fvf != 0x1C4 || d.stride != 32 || !d.st[0].tex || d.st[0].tex->format != 25 || d.verts.size() < 128)
            continue;
        CapPage p;
        p.draw = i, p.tex = d.st[0].tex, p.quads = static_cast<int>(d.verts.size() / 128);
        float mu = 0, mv = 0;
        for (size_t v = 0; v + 32 <= d.verts.size(); v += 32)
        {
            float u = 0, t = 0;
            memcpy(&u, &d.verts[v + 24], 4), memcpy(&t, &d.verts[v + 28], 4);
            mu = (std::max)(mu, u), mv = (std::max)(mv, t);
        }
        p.usedW = static_cast<int>(lround(mu * static_cast<float>(p.tex->w)));
        p.usedH = static_cast<int>(lround(mv * static_cast<float>(p.tex->h)));
        p.hash = UsedHash(*p.tex, p.usedW, p.usedH);
        out.push_back(p);
    }
    return out;
}

// One `textbox` / `textpaint` / `numpaint` line of a capture's draw log (tools\test\mptest\flmptest_classicref.h "the text")
struct TextLog
{
    std::string kind;
    std::map<std::string, std::string> kv;
    std::wstring text;
    bool pre = false; // (` pre`: queued before the frame's logging began, drawn by WorldUpdate's text flush 0x54B11E)
    float f(const std::string& k, int i) const
    {
        auto it = kv.find(k);
        if (it == kv.end())
            return 0;
        std::stringstream ss(it->second);
        std::string x;
        for (int n = 0; std::getline(ss, x, ','); ++n)
            if (n == i)
                return strtof(x.c_str(), nullptr);
        return 0;
    }
    u32 hex(const std::string& k) const
    {
        auto it = kv.find(k);
        return it == kv.end() ? 0 : static_cast<u32>(strtoul(it->second.c_str(), nullptr, 16));
    }
    int num(const std::string& k) const
    {
        auto it = kv.find(k);
        return it == kv.end() ? 0 : atoi(it->second.c_str());
    }
    std::string s(const std::string& k) const
    {
        auto it = kv.find(k);
        return it == kv.end() ? "" : it->second;
    }
};
// The calls queued before the frame's logging began (` pre`: the capture's flags bit 2, flmptest_classicref.h PreLog) only with
// `withFlush` and only in a frame begun at WorldUpdate's flushes (`from=hudflush`: else their draw is not in the frame); never
// otherwise, so every other reader (the boxes' numbering of --edits, the rebased text) sees the UI pass's calls alone
std::vector<TextLog> ReadTextLog(const std::string& path, bool withFlush = false)
{
    std::vector<TextLog> out;
    std::ifstream f(path);
    std::string line;
    bool hudFlush = false;
    while (std::getline(f, line))
    {
        if (!line.rfind("frame ", 0))
            hudFlush = line.find(" from=hudflush") != std::string::npos;
        if (line.rfind("textbox ", 0) && line.rfind("textpaint ", 0) && line.rfind("numpaint ", 0))
            continue;
        std::istringstream in(line);
        TextLog t;
        in >> t.kind;
        std::string tok;
        while (in >> tok)
        {
            const size_t eq = tok.find('=');
            if (eq != std::string::npos)
                t.kv[tok.substr(0, eq)] = tok.substr(eq + 1);
            else if (tok == "pre")
                t.pre = true;
        }
        if (t.pre && !(withFlush && hudFlush))
            continue;
        const std::string hx = t.s("text");
        for (size_t i = 0; i + 4 <= hx.size(); i += 4)
            t.text += static_cast<wchar_t>(strtoul(hx.substr(i, 4).c_str(), nullptr, 16));
        out.push_back(t);
    }
    return out;
}

// The frame's draws before its `uipass` line: those of WorldUpdate's flushes when the frame began there (the capture's flags
// bit 2, flmptest_classicref.h HudFlushHook: the indicators' parts, lines and names), none else. Only the paints queued before
// the frame's logging began (` pre`) may take one of these draws, the UI pass's paints never (the indicators' distance numbers
// share the HUD's number face: unit 18d walk5, a batch taken from the flush drew the HUD's numbers under the panels)
size_t FlushDraws(const std::string& path)
{
    std::ifstream f(path);
    std::string line;
    size_t n = 0;
    bool flush = false; // (the header's `from=hudflush`: a frame begun at the UI pass's entry - flags bit 1 - has a `uipass`
                        // line too, its draws before it HUD 2's under pass, not flushes)
    while (std::getline(f, line))
    {
        if (!line.rfind("frame ", 0))
            flush = line.find(" from=hudflush") != std::string::npos;
        else if (!line.rfind("draw ", 0))
            ++n;
        else if (!line.rfind("uipass", 0))
            return flush ? n : 0;
    }
    return 0;
}
std::string Utf8(const std::wstring& w)
{
    if (w.empty())
        return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}
// A vertex of a pretransformed text quad: position, colour, the texture coordinate in texels of its page
struct QuadVert
{
    float x, y, z, rhw, u, v;
    u32 c;
};
std::vector<QuadVert> TextVerts(const DrawCmd& d)
{
    std::vector<QuadVert> out;
    if (!d.st[0].tex)
        return out;
    for (size_t v = 0; v + 32 <= d.verts.size(); v += 32)
    {
        QuadVert q{};
        memcpy(&q.x, &d.verts[v], 16);
        memcpy(&q.c, &d.verts[v + 16], 4);
        memcpy(&q.u, &d.verts[v + 24], 8);
        q.u *= static_cast<float>(d.st[0].tex->w), q.v *= static_cast<float>(d.st[0].tex->h);
        out.push_back(q);
    }
    return out;
}

// Level 2 of a native text draw against the game's: every quad (position, colour, texel), the indices, the states as the device
// held them (the capture reads the device after the wrapper: MSAA off for a POINT-filtered draw). "" when equal.
std::string TextL2(const DrawCmd& n, const DrawCmd& g, const Wrapper& wr)
{
    std::string d2;
    const auto a = TextVerts(n), b = TextVerts(g);
    if (a.size() != b.size())
        d2 += " quads " + std::to_string(a.size() / 4) + "/game " + std::to_string(b.size() / 4);
    else
        for (size_t v = 0; v < a.size(); ++v)
            if (a[v].x != b[v].x || a[v].y != b[v].y || a[v].z != b[v].z || a[v].rhw != b[v].rhw || a[v].c != b[v].c ||
                fabs(a[v].u - b[v].u) > 1e-3f || fabs(a[v].v - b[v].v) > 1e-3f)
            {
                char b2[240];
                sprintf_s(b2, " vertex %zu %.9g,%.9g %08X uv %.4g,%.4g / game %.9g,%.9g %08X uv %.4g,%.4g", v, a[v].x, a[v].y, a[v].c, a[v].u,
                          a[v].v, b[v].x, b[v].y, b[v].c, b[v].u, b[v].v);
                d2 += b2;
                break;
            }
    if (n.idx != g.idx)
        d2 += " indices";
    DrawCmd nw = n;
    if (wr.msaaOffOnPointSampler && (nw.st[0].tss[16] == 1 || nw.st[0].tss[17] == 1))
        nw.rs[161] = 0;
    for (const auto& r : nw.rs)
        if (!g.rs.count(r.first) || g.rs.at(r.first) != r.second)
            d2 += " rs" + std::to_string(r.first);
    for (const auto& r : g.rs)
        if (!nw.rs.count(r.first))
            d2 += " rs" + std::to_string(r.first) + " not set natively";
    for (const auto& s : nw.st[0].tss)
        if (!g.st[0].tss.count(s.first) || g.st[0].tss.at(s.first) != s.second)
            d2 += " tss0." + std::to_string(s.first);
    return d2;
}

// The judge of the frame's text: each logged layout against the native one, each logged line's page against the native page
// byte for byte, each native quad against the game's draw (level 2), then the frame again with the game's text draws
// replaced by the native ones (<out>; <out>.elements.txt names the replaced draws for classic_compare.py). With `composite`
// (the whole frame's verb, classic\frame_verb.cpp: audit 335_) nothing is drawn: the frame's draws with the text ones replaced
// are handed back, `made` true at each draw made natively, and the judge's verdict returned as before.
int JudgeText(const std::string& install, const FontSet& fs, const Capture& cap, const TextScreen& sc, const std::vector<CapPage>& pages,
              const std::string& out, const std::string& chainDir, std::vector<DrawCmd>* composite = nullptr,
              std::vector<bool>* made = nullptr)
{
    // (with the paints queued before the frame's logging began, in a frame begun at WorldUpdate's flushes: they are matched only to
    // the draws before its `uipass` line, the UI pass's paints only to the draws after it)
    const std::vector<TextLog> logs = ReadTextLog(cap.dir + "\\frame_" + std::to_string(cap.frame) + ".draws.txt", true);
    InstallStates states;
    if (!ReadInstallStates(install, states))
        return fprintf(stderr, "flbench classic text: %s\n", states.how.c_str()), 1;
    const Wrapper wr = WrapperOf(install, "");
    std::string stringsHow;
    const std::map<std::wstring, u32> installStrings = InstallStrings(install, stringsHow);
    printf("screen: %s; wrapper %s; %s\n", sc.how.c_str(), wr.name.c_str(), stringsHow.c_str());
    int fromInstall = 0;
    std::map<std::string, std::unique_ptr<GameFont>> fonts;
    auto fontOf = [&](const TextLog& t, std::string& why) -> GameFont* {
        const std::string nick = t.s("font");
        const FontDef* def = FindFont(fs, nick);
        if (!def)
            return why = "font " + nick + " not in fonts.ini", nullptr;
        auto& slot = fonts[nick];
        if (!slot)
            slot = std::make_unique<GameFont>(*def, sc);
        if (slot->height() != t.num("lfh") || slot->lineHeight() != t.num("tmh"))
        {
            why = benchfmt::Fmt("font %s: native lfHeight %d / tmHeight %d, game %d / %d", nick.c_str(), slot->height(), slot->lineHeight(),
                                t.num("lfh"), t.num("tmh"));
        }
        return slot.get();
    };
    TextScratch scratch(fs.cap);
    std::vector<DrawCmd> draws = cap.draws;
    std::vector<bool> claimed(cap.draws.size(), false);
    const size_t flushDraws = FlushDraws(cap.dir + "\\frame_" + std::to_string(cap.frame) + ".draws.txt");
    // a page draw this paint may take: a ` pre` paint one of WorldUpdate's flush (before `uipass`), any other one of the UI pass
    auto inPass = [flushDraws](size_t draw, bool pre) { return pre ? draw < flushDraws : draw >= flushDraws; };
    std::set<std::string> equalStrings, allStrings;
    int layoutsOk = 0, layouts = 0, linesOk = 0, lines = 0, l2ok = 0, l2 = 0, numbers = 0, flushed = 0;
    std::ostringstream elements;
    elements << "element text draws";
    std::map<std::string, std::unique_ptr<NumberFace>> faces;
    std::map<std::string, DrawCmd> batches; // (by "<pre|ui> <font>": one batch per face and flush)
    std::map<std::string, std::string> numberTexts;
    for (size_t i = 0; i < logs.size(); ++i)
    {
        const TextLog& t = logs[i];
        std::string why;
        GameFont* f = fontOf(t, why);
        if (!f)
        {
            printf("%s \"%s\": %s\n", t.kind.c_str(), Utf8(t.text).c_str(), why.c_str());
            continue;
        }
        if (!why.empty())
            printf("%s\n", why.c_str());
        flushed += t.pre;
        if (t.kind == "numpaint")
        {
            // a number string: its glyphs on the font's number face, into the face's batch (one per face and flush, quads in
            // paint order)
            ++numbers;
            const std::string nick = t.s("font"), key = (t.pre ? "pre " : "ui ") + nick;
            auto& face = faces[nick];
            if (!face)
            {
                face = std::make_unique<NumberFace>();
                if (!BuildNumberFace(scratch, *f, *face))
                    printf("number face %s: %s\n", nick.c_str(), face->error.c_str());
            }
            std::vector<u8> glyphs;
            const std::string gh = t.s("glyphs");
            for (size_t k = 0; k + 2 <= gh.size(); k += 2)
                glyphs.push_back(static_cast<u8>(strtoul(gh.substr(k, 2).c_str(), nullptr, 16)));
            TextPaint p;
            p.x = t.f("origin", 0), p.y = t.f("origin", 1);
            const u32 tint = t.hex("tint"), col = t.hex("colour");
            p.tint = (tint & 0xFF000000u) | ((tint & 0xFF) << 16) | (tint & 0xFF00) | ((tint >> 16) & 0xFF);
            p.shadowColour = (tint & 0xFF000000u) | ((col & 0xFF) << 16) | (col & 0xFF00) | ((col >> 16) & 0xFF);
            p.shadow = t.num("shadow") != 0;
            p.tag = "numbers " + nick;
            PaintNumber(*face, glyphs, p, sc, states.rs, states.stage0Mip, batches[key]);
            numberTexts[key] += (numberTexts[key].empty() ? "" : " ") + Utf8(NumberText(glyphs));
            allStrings.insert(Utf8(NumberText(glyphs)) + " | " + key + " (number)");
            continue;
        }
        if (t.kind == "textbox")
        {
            // the layout: the native lines against the paints the game made next for this box
            ++layouts;
            const float box[4] = {t.f("box", 0), t.f("box", 1), t.f("box", 2), t.f("box", 3)};
            unsigned ha = 0, va = 0;
            sscanf_s(t.s("align").c_str(), "%u,%u", &ha, &va);
            const std::vector<TextLine> mine = LayoutText(*f, t.text, box, ha, va, t.num("ml") != 0, t.num("max"));
            std::vector<const TextLog*> game;
            for (size_t k = i + 1; k < logs.size() && logs[k].kind == "textpaint" && game.size() < mine.size() + 4; ++k)
                game.push_back(&logs[k]);
            bool ok = game.size() >= mine.size();
            std::ostringstream o;
            for (size_t k = 0; k < mine.size(); ++k)
            {
                if (k >= game.size())
                {
                    o << " line " << k << " not painted by the game";
                    ok = false;
                    continue;
                }
                const TextLog& g = *game[k];
                if (g.text != mine[k].text || g.f("origin", 0) != mine[k].x || g.f("origin", 1) != mine[k].y)
                {
                    o << benchfmt::Fmt(" line %zu native \"%s\" at %.9g,%.9g / game \"%s\" at %.9g,%.9g", k, Utf8(mine[k].text).c_str(), mine[k].x,
                                       mine[k].y, Utf8(g.text).c_str(), g.f("origin", 0), g.f("origin", 1));
                    ok = false;
                }
            }
            layoutsOk += ok;
            printf("layout \"%s\" %s box %s align %s%s: %zu lines %s%s\n", Utf8(t.text).c_str(), t.s("font").c_str(), t.s("box").c_str(),
                   t.s("align").c_str(), t.num("ml") ? " multi-line" : "", mine.size(), ok ? "EQUAL" : "DIFFERS", o.str().c_str());
            continue;
        }
        // a painted line: its pages natively, byte for byte, then its quads at the game's origin
        ++lines;
        TextImage img;
        if (!scratch.Rasterize(*f, t.text, img))
        {
            printf("line \"%s\": %s\n", Utf8(t.text).c_str(), img.error.c_str());
            continue;
        }
        const std::string key = Utf8(t.text) + " | " + t.s("font");
        allStrings.insert(key);
        TextPaint p;
        p.x = t.f("origin", 0), p.y = t.f("origin", 1), p.trimLeft = t.f("trims", 0), p.trimRight = t.f("trims", 1);
        const u32 tint = t.hex("tint"), col = t.hex("colour");
        // the device's colour bytes from the game's packed colours (0x412E50's packing: alpha, then bytes 0, 1, 2 as R, G, B)
        p.tint = (tint & 0xFF000000u) | ((tint & 0xFF) << 16) | (tint & 0xFF00) | ((tint >> 16) & 0xFF);
        p.shadowColour = (tint & 0xFF000000u) | ((col & 0xFF) << 16) | (col & 0xFF00) | ((col >> 16) & 0xFF);
        p.shadow = t.num("shadow") != 0;
        p.tag = "text \"" + Utf8(t.text) + "\"";
        std::vector<DrawCmd> mine;
        PaintText(img, p, sc, states.rs, states.stage0Mip, mine);
        // the logged page grid: sizes the game's pool handed (a larger page than the native one is the pool's reuse)
        std::string gamePages = t.s("pages");
        std::ostringstream o;
        bool ok = true;
        size_t pi = 0;
        for (const auto& row : img.rows)
            for (const TextPage& pg : row)
            {
                const std::string h = UsedHash(*pg.tex, pg.usedW, pg.usedH);
                // the game's draw of this page: the same drawn part, byte for byte, not yet claimed, nearest in position
                size_t best = SIZE_MAX;
                for (const CapPage& cp : pages)
                    if (!claimed[cp.draw] && inPass(cp.draw, t.pre) && cp.hash == h && cp.usedW == pg.usedW && cp.usedH == pg.usedH)
                    {
                        best = cp.draw;
                        if (pi < mine.size())
                        {
                            const auto a = TextVerts(mine[pi]), b = TextVerts(cap.draws[cp.draw]);
                            if (a.size() == b.size() && !a.empty() && a[0].x == b[0].x && a[0].y == b[0].y)
                                break;
                        }
                    }
                if (best == SIZE_MAX)
                {
                    o << " page " << pg.srcX << "," << pg.srcY << " (" << pg.usedW << "x" << pg.usedH << "): no game page with these bytes";
                    ok = false;
                    ++pi;
                    continue;
                }
                claimed[best] = true;
                o << " #" << h; // the page's identity (text_check.ps1 counts the distinct ones)
                // level 2: the quads (positions, colours, texels), the states
                ++l2;
                const DrawCmd& g = cap.draws[best];
                std::string d2;
                if (pi >= mine.size())
                    d2 = " no native quad (clipped away)";
                else
                {
                    const DrawCmd& n = mine[pi];
                    d2 = TextL2(n, g, wr);
                    if (g.st[0].tex && g.st[0].tex->w * g.st[0].tex->h != n.st[0].tex->w * n.st[0].tex->h)
                    {
                        char b3[120];
                        sprintf_s(b3, " (page %ux%u, game %ux%u: the pool's reuse)", n.st[0].tex->w, n.st[0].tex->h, g.st[0].tex->w, g.st[0].tex->h);
                        o << b3;
                    }
                    const bool posOnly = d2.empty();
                    if (posOnly)
                        ++l2ok;
                    draws[best] = n; // the composite: the game's draw replaced by the native one
                    elements << " " << best;
                }
                if (!d2.empty())
                {
                    o << " draw " << best << " L2 DIFFERS:" << d2;
                    ok = false;
                }
                else
                    o << " = draw " << best << " L2 EQUAL";
                ++pi;
            }
        if (ok)
            ++linesOk, equalStrings.insert(key);
        char idsText[64] = "not an install string (composed at run time)";
        if (auto s = installStrings.find(t.text); s != installStrings.end())
            sprintf_s(idsText, "install string ids %u", s->second), ++fromInstall;
        printf("line \"%s\" %s (%s) %d x %d: pages %s (game %s)%s\n", Utf8(t.text).c_str(), t.s("font").c_str(), idsText, img.w, img.h,
               ok ? "BYTE-EQUAL" : "DIFFER", gamePages.c_str(), o.str().c_str());
    }
    // the number batches: each face's strip byte for byte against the game's page, the whole batch's quads at level 2
    int batchesOk = 0;
    for (auto& b : batches)
    {
        const bool pre = !b.first.rfind("pre ", 0);
        const NumberFace& face = *faces[b.first.substr(b.first.find(' ') + 1)];
        if (face.strip.rows.empty() || b.second.verts.empty())
            continue;
        const TextPage& pg = face.strip.rows[0][0];
        const std::string h = UsedHash(*pg.tex, pg.usedW, pg.usedH);
        size_t best = SIZE_MAX;
        // (a batch's texture coordinates reach only the glyphs it uses: the strip's part is compared at the native strip's size)
        for (const CapPage& cp : pages)
            if (!claimed[cp.draw] && inPass(cp.draw, pre) && UsedHash(*cp.tex, pg.usedW, pg.usedH) == h)
            {
                best = cp.draw;
                break;
            }
        if (best == SIZE_MAX)
        {
            printf("numbers %s (%s): strip %dx%d: no game page with these bytes\n", b.first.c_str(), numberTexts[b.first].c_str(), pg.usedW,
                   pg.usedH);
            continue;
        }
        claimed[best] = true;
        ++l2;
        const std::string d2 = TextL2(b.second, cap.draws[best], wr);
        printf("numbers %s (%s): strip \"-.0123456789MK%%/\" %dx%d BYTE-EQUAL #%s; %zu quads = draw %zu L2 %s%s\n", b.first.c_str(),
               numberTexts[b.first].c_str(), pg.usedW, pg.usedH, h.c_str(), b.second.verts.size() / 128, best, d2.empty() ? "EQUAL" : "DIFFERS:",
               d2.c_str());
        if (d2.empty())
        {
            ++l2ok, ++batchesOk;
            for (const auto& s : allStrings)
                if (s.find(" | " + b.first + " (number)") != std::string::npos)
                    equalStrings.insert(s);
        }
        draws[best] = b.second;
        elements << " " << best;
    }
    // the game's text draws no logged line accounts for
    int orphan = 0;
    for (const CapPage& cp : pages)
        if (!claimed[cp.draw])
        {
            ++orphan;
            printf("game text draw %zu (page %ux%u drawn %dx%d, %d quads): not made natively (kept)%s\n", cp.draw, cp.tex->w, cp.tex->h, cp.usedW,
                   cp.usedH, cp.quads, cp.draw < flushDraws ? " - WorldUpdate's text flush, before the UI pass" : "");
        }
    if (composite)
    {
        if (made)
        {
            made->assign(draws.size(), false);
            std::istringstream ids(elements.str().substr(strlen("element text draws")));
            for (size_t i; ids >> i;)
                if (i < made->size())
                    (*made)[i] = true;
        }
        composite->swap(draws);
        printf("text: layouts %d of %d equal; lines %d of %d byte-equal with level 2 equal; number batches %d of %zu; %d game text draws not made "
               "natively; %d calls queued before the pass (WorldUpdate's text flush)\n",
               layoutsOk, layouts, linesOk, lines, batchesOk, batches.size(), orphan, flushed);
        return (layoutsOk == layouts && linesOk == lines && batchesOk == static_cast<int>(batches.size())) ? 0 : 4;
    }
    Target tg;
    tg.w = cap.w, tg.h = cap.h, tg.clear = cap.colour;
    Result res;
    // --chain <folder> | system: the composite drawn through the install's Direct3D 8 chain (drawer8.cpp, 328_ C1b), as the
    // replay it is compared with; else the drawer's own Direct3D 9 device and wrapper table
    if (!(chainDir.empty() ? Render(tg, draws, wr, res) : RenderChain(tg, draws, ChainOf(chainDir, install), res)))
        return fprintf(stderr, "flbench classic text: %s\n", res.error.c_str()), 5;
    if (!WriteFrame(out, res.bgra.data(), res.w, res.h))
        return 5; // (WriteFrame named why on stderr: a verb never ends well with no picture)
    std::ofstream(out + ".elements.txt") << elements.str() << "\n";
    printf("%d of %d lines are the install's own strings\n", fromInstall, lines);
    printf("layouts %d of %d equal; lines %d of %d byte-equal with level 2 equal; number strings %d in %d of %zu face batches equal; "
           "%zu distinct strings, %zu equal; draws %d of %d level-2 equal; %d text draws no logged call made (kept as the game's) -> %s\n",
           layoutsOk, layouts, linesOk, lines, numbers, batchesOk, batches.size(), allStrings.size(), equalStrings.size(), l2ok, l2, orphan,
           out.c_str());
    for (const auto& s : equalStrings)
        printf("  equal: %s\n", s.c_str());
    return (layoutsOk == layouts && linesOk == lines && batchesOk == static_cast<int>(batches.size())) ? 0 : 4;
}

int TextMain(int argc, char** argv)
{
    const std::string install = TArg(argc, argv, "--install");
    if (install.empty())
        return fprintf(stderr, "flbench classic text: --install <game folder> needed\n"), 1;
    FontSet fs;
    if (!OpenFonts(install, fs))
        return fprintf(stderr, "flbench classic text: %s\n", fs.error.c_str()), 1;
    printf("fonts: %s\n", fs.how.c_str());
    const std::string capDir = TArg(argc, argv, "--cap");
    if (capDir.empty())
    {
        int w = 0, h = 0;
        if (sscanf_s(TArg(argc, argv, "--size").c_str(), "%dx%d", &w, &h) != 2)
            return fprintf(stderr, "flbench classic text: --size WxH\n"), 1;
        const TextScreen sc = TextScreenOf(install, w, h);
        const FontDef* def = FindFont(fs, TArg(argc, argv, "--font", "HudSmall"));
        if (!def)
            return fprintf(stderr, "flbench classic text: no such font in fonts.ini\n"), 1;
        GameFont f(*def, sc);
        TextScratch scratch(fs.cap);
        TextImage img;
        std::wstring text = FromUtf8(TArg(argc, argv, "--text"));
        if (!TArg(argc, argv, "--ids").empty())
        {
            // an install string by its ids (the game's own text, read from the install's resource DLLs)
            std::string how;
            const u32 want = static_cast<u32>(strtoul(TArg(argc, argv, "--ids").c_str(), nullptr, 0));
            text.clear();
            for (const auto& s : InstallStrings(install, how))
                if (s.second == want)
                    text = s.first;
            if (text.empty())
                return fprintf(stderr, "flbench classic text: ids %u is in none of the install's string tables\n", want), 1;
        }
        const bool ok = scratch.Rasterize(f, text, img);
        printf("screen: %s\nfont %s: %s, fixed %.4f -> lfHeight %d (fit step %d), tmHeight %d\nextent %d x %d%s%s\n", sc.how.c_str(),
               def->nick.c_str(), def->face.c_str(), def->fixedHeight, f.height(), f.delta(), f.lineHeight(), img.w, img.h,
               ok ? "" : ": ", img.error.c_str());
        for (const auto& row : img.rows)
            for (const TextPage& pg : row)
                printf("  page at %d,%d: %ux%u, drawn %dx%d, hash %s\n", pg.srcX, pg.srcY, pg.tex->w, pg.tex->h, pg.usedW, pg.usedH,
                       UsedHash(*pg.tex, pg.usedW, pg.usedH).c_str());
        const std::string out = TArg(argc, argv, "--out");
        if (!out.empty() && !img.rows.empty())
        {
            const TextPage& pg = img.rows[0][0];
            std::vector<u32> px(static_cast<size_t>(pg.tex->w) * pg.tex->h);
            const u16* s = reinterpret_cast<const u16*>(pg.tex->levels[0].data());
            for (size_t i = 0; i < px.size(); ++i)
            {
                const u32 r = ((s[i] >> 10) & 31) * 255 / 31, g = ((s[i] >> 5) & 31) * 255 / 31, b = (s[i] & 31) * 255 / 31;
                px[i] = 0xFF000000u | (r << 16) | (g << 8) | b | ((s[i] & 0x8000) ? 0 : 0x000000u);
            }
            if (!WriteFrame(out, px.data(), static_cast<int>(pg.tex->w), static_cast<int>(pg.tex->h)))
                return 5; // (WriteFrame named why on stderr)
        }
        return ok ? 0 : 1;
    }
    Capture cap;
    const int frame = atoi(TArg(argc, argv, "--frame", "0").c_str());
    if (!ReadCapture(capDir, frame, cap))
        return fprintf(stderr, "flbench classic text: %s\n", cap.error.c_str()), 1;
    const TextScreen sc = TextScreenOf(install, cap.w, cap.h);
    std::vector<CapPage> pages = CapturePages(cap);
    if (TArg(argc, argv, "--strings").empty())
        return JudgeText(install, fs, cap, sc, pages, TArg(argc, argv, "--out", capDir + "\\text_" + std::to_string(frame) + ".bmp"),
                         TArg(argc, argv, "--chain"));
    std::ifstream sf(TArg(argc, argv, "--strings"));
    if (!sf)
        return fprintf(stderr, "flbench classic text: --strings <file> needed\n"), 1;
    std::vector<std::string> lines;
    std::string l;
    while (std::getline(sf, l))
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (!l.empty())
            lines.push_back(l);
    }
    printf("screen: %s; %zu string pages in the frame, %zu candidate lines\n", sc.how.c_str(), pages.size(), lines.size());
    TextScratch scratch(fs.cap);
    std::map<std::string, std::string> found; // page hash -> "line / font"
    for (const FontDef& def : fs.defs)
    {
        GameFont f(def, sc);
        if (!f.ok())
            continue;
        printf("font %-16s %-18s lfHeight %d (fit step %d)\n", def.nick.c_str(), def.face.c_str(), f.height(), f.delta());
        for (const std::string& line : lines)
        {
            TextImage img;
            if (!scratch.Rasterize(f, FromUtf8(line), img) || img.rows.size() != 1 || img.rows[0].size() != 1)
                continue;
            const TextPage& pg = img.rows[0][0];
            const std::string h = UsedHash(*pg.tex, pg.usedW, pg.usedH);
            for (const CapPage& cp : pages)
                if (cp.hash == h && cp.usedW == pg.usedW && cp.usedH == pg.usedH && !found.count(cp.hash + std::to_string(cp.draw)))
                    found[cp.hash + std::to_string(cp.draw)] = "\"" + line + "\" " + def.nick;
        }
    }
    int matched = 0;
    for (const CapPage& cp : pages)
    {
        auto it = found.find(cp.hash + std::to_string(cp.draw));
        printf("draw %zu: page %ux%u drawn %dx%d, %d quads: %s\n", cp.draw, cp.tex->w, cp.tex->h, cp.usedW, cp.usedH, cp.quads,
               it == found.end() ? "no line" : it->second.c_str());
        matched += it != found.end();
    }
    printf("%d of %zu pages made natively byte for byte\n", matched, pages.size());
    return 0;
}
} // namespace classic
