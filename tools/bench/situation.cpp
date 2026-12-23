// What the bench's parts share round the HUD's drawing:
// the arch's dress reader (handed to `flbench core` in the reloadable library, core\exports.ps1), a GDI canvas and the films
// (film.h) for the sheets and clips, and `flbench motifs`. The flight HUD itself is drawn by `flbench core` alone (h2core.cpp): the
// older drawer that stood here (`flbench hud2 draw`, the old panels from a situation) went on 9 Dec 2026.
// Compiled inside bench.cpp (after timeline.cpp and the classic drawer), as timeline.cpp is: a bench-only file.
#include "situation.h"
#include "game/gamefont.h"

#include <cstring>
#include <filesystem>
#include <map>

#include "../../core/ui/presets.cpp" // (the bindings' tables: the bench's list does not link core\ui\presets.cpp otherwise)
#include "../../modules/hud/src/reticle_view.h"
#include "../../modules/hud/src/arch_dress_read.h"
#include "../../core/game/screens/motif_trace.h" // (`flbench motifs`)
#include "film.cpp" // (the one way from frames to a film: film.h)

// glyphs::FromName / Name, which presets.cpp reads the spec's tables by, without glyphs.cpp (the game's glyph atlas and
// renderer): the enum's positional names, as tests\unit\presets_test.cpp gives them
namespace glyphs
{
static const char* kBenchNames[COUNT] = {"A",  "B",  "X",  "Y",  "LB", "RB", "LT", "RT", "LS",
                                         "RS", "L3", "R3", "DU", "DD", "DL", "DR", "VIEW", "MENU"};
Id FromName(const char* name)
{
    for (int i = 0; name && i < COUNT; ++i)
        if (_stricmp(kBenchNames[i], name) == 0)
            return static_cast<Id>(i);
    return COUNT;
}
const char* Name(Id id) { return id >= 0 && id < COUNT ? kBenchNames[id] : "?"; }
} // namespace glyphs

namespace benchsit
{
namespace
{
void MakeDirsFor(const std::string& file) // (the folders up to the file's)
{
    for (size_t i = 0; i < file.size(); ++i)
        if (i && (file[i] == '\\' || file[i] == '/'))
            CreateDirectoryA(file.substr(0, i).c_str(), nullptr);
}
std::vector<u32> Cropped(const std::vector<u32>& px, int W, const int box[4])
{
    std::vector<u32> o;
    o.reserve(static_cast<size_t>(box[2] - box[0]) * (box[3] - box[1]));
    for (int y = box[1]; y < box[3]; ++y)
        o.insert(o.end(), px.begin() + static_cast<size_t>(y) * W + box[0], px.begin() + static_cast<size_t>(y) * W + box[2]);
    return o;
}
} // namespace

// The two things `flbench core` takes from the program (tools\bench\h2core.cpp, in HUD 2's reloadable library since hotcore,
// 9 Dec 2026: core\h2_lib.cpp), by names it imports (core\exports.ps1)
// The arch's dress file (modules\hud\src\arch_dress.h, arch_dress_read.h) read into `d`, its `file` set; false with `why`
bool DressReadFor(const std::string& file, archdress::Dress& d, std::string& why)
{
    std::string text;
    FILE* f = nullptr;
    if (fopen_s(&f, file.c_str(), "rb") || !f)
        return why = file + ": cannot read it", false;
    char buf[8192];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    if (!archdress::Read(text, d, why))
        return why = file + ": " + why, false;
    d.file = file;
    return true;
}

// The arch's model from HUD 2's (the fields the two share: reticle_model.h, hud2_impl.h), as the host fills both from one read.
reticlemodel::Model ArchModel(const hud2::FrameIn& in, const hud2::FrameState& st)
{
    reticlemodel::Model a;
    const hud2::Model& m = st.m;
    a.flying = in.ctx.space && !in.letterbox && !m.cine && !in.ctx.modal;
    a.hull = m.hull, a.shield = m.shield, a.shieldUp = m.shieldUp, a.power = m.power, a.speed = m.speed, a.throttle = m.throttle;
    a.kill = m.kill, a.reverse = m.reverse, a.burner = m.burner, a.boost = m.boost, a.cruise = m.cruise, a.charge = m.charge;
    a.chargeLeft = m.chargeLeft, a.cruiseWait = m.cruiseWait, a.missiles = m.missiles, a.tail = m.tail;
    return a;
}

namespace
{
// a picture to lay text and pictures on (GDI)
struct Canvas
{
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ old = nullptr;
    uint32_t* bits = nullptr;
    int w = 0, h = 0;
    Canvas() = default;
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    ~Canvas()
    {
        if (dc && old)
            SelectObject(dc, old);
        if (dc)
            DeleteDC(dc);
        if (bmp)
            DeleteObject(bmp);
    }
    bool Make(int W, int H, uint32_t fill)
    {
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader, bi.bmiHeader.biWidth = W, bi.bmiHeader.biHeight = -H;
        bi.bmiHeader.biPlanes = 1, bi.bmiHeader.biBitCount = 32, bi.bmiHeader.biCompression = BI_RGB;
        void* p = nullptr;
        if (!(dc = CreateCompatibleDC(nullptr)) || !(bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0)) || !p)
            return false;
        old = SelectObject(dc, bmp), bits = static_cast<uint32_t*>(p), w = W, h = H;
        std::fill(bits, bits + static_cast<size_t>(W) * H, fill);
        return true;
    }
    void Put(int x, int y, const std::vector<u32>& src, int sw, int sh) // (a picture at x, y, 1:1, clipped to the canvas)
    {
        GdiFlush();
        for (int r = 0; r < sh; ++r)
            if (y + r >= 0 && y + r < h)
                for (int c = 0; c < sw; ++c)
                    if (x + c >= 0 && x + c < w)
                        bits[static_cast<size_t>(y + r) * w + x + c] = src[static_cast<size_t>(r) * sw + c];
    }
    void Text(int x, int y, int px, const std::string& s, uint32_t rgb, bool bold = false)
    {
        const std::wstring ws(s.begin(), s.end());
        HFONT f = CreateFontW(-px, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HGDIOBJ o = SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255));
        TextOutW(dc, x, y, ws.c_str(), static_cast<int>(ws.size()));
        SelectObject(dc, o);
        DeleteObject(f);
    }
    // the text cut into lines no wider than maxW px (at spaces; a word wider than maxW stands alone)
    std::vector<std::string> Wrap(int px, const std::string& s, int maxW, bool bold = false)
    {
        HFONT f = CreateFontW(-px, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HGDIOBJ o = SelectObject(dc, f);
        auto wide = [&](const std::string& t) {
            const std::wstring ws(t.begin(), t.end());
            SIZE z = {};
            GetTextExtentPoint32W(dc, ws.c_str(), static_cast<int>(ws.size()), &z);
            return static_cast<int>(z.cx);
        };
        std::vector<std::string> out;
        std::string line;
        for (size_t at = 0; at < s.size();)
        {
            size_t sp = s.find(' ', at);
            if (sp == std::string::npos)
                sp = s.size();
            const std::string word = s.substr(at, sp - at), next = line.empty() ? word : line + " " + word;
            if (!line.empty() && wide(next) > maxW)
                out.push_back(line), line = word;
            else
                line = next;
            at = sp + 1;
        }
        if (!line.empty())
            out.push_back(line);
        SelectObject(dc, o);
        DeleteObject(f);
        return out;
    }
    std::vector<u32> Argb()
    {
        GdiFlush();
        std::vector<u32> o(static_cast<size_t>(w) * h);
        for (size_t i = 0; i < o.size(); ++i)
            o[i] = bits[i] | 0xFF000000u;
        return o;
    }
};
std::vector<std::string> SplitList(const std::string& s)
{
    std::vector<std::string> o;
    for (size_t at = 0; at <= s.size();)
    {
        size_t c = s.find(',', at);
        if (c == std::string::npos)
            c = s.size();
        if (c > at)
            o.push_back(s.substr(at, c - at));
        at = c + 1;
    }
    return o;
}
} // namespace

int MotifsMain(int argc, char** argv)
{
    std::string install, cells = "30x11x2,56x21x2,112x42x4";
    std::vector<std::string> files;
    float lean = 0.8f;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (i + 1 >= argc || (a != "--install" && a != "--picture" && a != "--cells" && a != "--lean"))
            return fprintf(stderr, "usage: flbench motifs --install <game folder> [--picture <png or bmp>]... [--cells <L>x<H>x<stroke>,...] [--lean <k>]\n"), 1;
        const std::string v = argv[++i];
        if (a == "--install")
            install = v;
        else if (a == "--picture")
            files.push_back(v);
        else if (a == "--cells")
            cells = v;
        else
            lean = static_cast<float>(atof(v.c_str()));
    }
    struct Cell
    {
        float len, height, stroke;
    };
    std::vector<Cell> sizes;
    for (const std::string& c : SplitList(cells))
    {
        Cell z{};
        if (sscanf_s(c.c_str(), "%fx%fx%f", &z.len, &z.height, &z.stroke) != 3 || z.len < 3 || z.height < 3 || z.stroke <= 0)
            return fprintf(stderr, "flbench motifs: --cells <length>x<height>x<least stroke> in px, not '%s'\n", c.c_str()), 1;
        sizes.push_back(z);
    }
    auto say = [&](const std::string& head, const motiftrace::Trace& t) {
        printf("%s: %s\n", head.c_str(), motiftrace::Summary(t).c_str());
        if (t.kind == "material")
            return (void)printf("    every size: its picture, as an untraced entry (a material)\n");
        for (const Cell& z : sizes)
        {
            const motiftrace::Layout l = motiftrace::Lay(t, z.len, z.height, lean, z.stroke);
            std::string what = l.drawn.empty() ? "nothing" : l.drawn == "glow" ? "the soft glow (" + l.why + (l.fail.empty() ? "" : ": " + l.fail) + ")"
                               : l.drawn == "along" ? "along the cell" : "shapes x " + std::to_string(l.copies);
            printf("    cell %.0f x %.0f px, stroke floor %.1f: %s; square %.1f px, stroke %.2f px, kept %.2f, merged %.2f, opening %.1f%s\n", z.len, z.height,
                   z.stroke, what.c_str(), l.side, l.stroke, l.kept, l.merged, l.opening,
                   motiftrace::ShortLines(t, std::min(z.len, z.height), z.stroke) ? " (short lines: HUD 2 draws the picture itself)" : "");
        }
    };
    if (!install.empty())
    {
        std::string why;
        const std::wstring wi(install.begin(), install.end());
        if (kitlist::Open(kitlist::Source::Install, wi, why))
            return fprintf(stderr, "flbench motifs: the install refused: %s\n", why.c_str()), 2;
        std::vector<kitlist::MotifPicture> pics;
        if (!kitlist::MotifPictures(pics, why))
            return fprintf(stderr, "flbench motifs: %s\n", why.c_str()), 2;
        printf("install %s: %d pictures in the arch's cells\n", install.c_str(), static_cast<int>(pics.size()));
        for (const kitlist::MotifPicture& p : pics)
            say("picture " + p.tile.tex + " (" + p.tile.lib + ", " + std::to_string(p.tile.w) + " x " + std::to_string(p.tile.h) + "; " +
                    std::to_string(p.shields) + " shields, " + std::to_string(p.ships) + " ships, first " + p.first + ")",
                p.tile.trace);
    }
    for (const std::string& f : files)
    {
        std::vector<u32> px;
        int w = 0, h = 0;
        if (!classic::ReadFrame(f, px, w, h) || w < 1 || h < 1 || px.size() != static_cast<size_t>(w) * h)
        {
            printf("file %s: does not read\n", f.c_str());
            continue;
        }
        say("file " + f + " (" + std::to_string(w) + " x " + std::to_string(h) + ")", motiftrace::Make(px.data(), w, h));
    }
    return 0;
}
} // namespace benchsit
