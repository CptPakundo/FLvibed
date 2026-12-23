// FLvibed design bench - type roles (plan U4, 30 Nov 2026): every faction's typeface family in five voices by HUD role, drawn
// through HUD 2's own kit (hud2_kit.h SetTypeScheme / VoiceScope) and Windows' GDI as the game rasterises its text.
//   flbench type fit   --install <game> [--fonts <folder>] [--data <tsv>]   what GDI makes of every faction x style (the round's probe)
//   flbench type sheet --install <game> [--fonts <folder>] [--data <tsv>] [--out <folder>] [--faction K,..] [--size WxH,..]
//                      [--list <folder>: one faction's passes as display lists, rows1\ and rows2\ as `flbench card` writes them]
//                      [--watch <seconds>: then redraw the sheets each time the data file is saved, for that long]
//   flbench type dump  [--data <tsv>]   the scheme as read (or its refusal, the line named), the numbers' bits: DumpMain
// The scheme is DATA (the maintainer, 30 Nov: keep it data-driven): tools\bench\type_scheme.tsv holds the factions, their five
// styles and the roles (its header says the columns and their sources: SCHEME.md sections 2-4, the maintainer's 30 Nov cards,
// r4.py's PX4 scene). The faces: the files the game ships (modules\hud\data\typefaces), loaded into this
// process only (FR_PRIVATE): nothing installed, nothing for the game.
// Compiled inside bench.cpp (as situation.cpp): a bench-only file reaches the bench's nets only.
#include "classic/hud2_native.h"
#include "typescheme.h" // (the table and the faces: shared with HUD 2's library, flight\host.cpp)

namespace benchtype
{
namespace
{
// (the table's rows, LoadTable, LoadFaces: typescheme.h, included above)
std::string Arg(int argc, char** argv, const char* name, const char* def = "")
{
    for (int i = 2; i + 1 < argc; ++i)
        if (!strcmp(argv[i], name))
            return argv[i + 1];
    return def;
}
// a whole argument as a number in [lo, hi] (`type sheet --watch`; the table's numbers are the one reader's, h2_typefaces.cpp)
bool Number(const std::string& s, float lo, float hi, float& out)
{
    char* end = nullptr;
    const double d = strtod(s.c_str(), &end);
    if (s.empty() || !end || *end || !(d >= lo && d <= hi))
        return false;
    out = static_cast<float>(d);
    return true;
}
std::vector<std::string> Split(const std::string& s)
{
    std::vector<std::string> o;
    size_t at = 0;
    while (at <= s.size() && !s.empty())
    {
        const size_t c = s.find(',', at);
        o.push_back(s.substr(at, c == std::string::npos ? std::string::npos : c - at));
        if (c == std::string::npos)
            break;
        at = c + 1;
    }
    return o;
}
std::string Narrow(const std::wstring& w)
{
    std::string o;
    for (wchar_t c : w)
        o += c < 128 ? static_cast<char>(c) : '?';
    return o;
}


// What GDI makes of one style, measured as the round's probe (gdi_fit_r4.py probe / slant): CreateFontW as
// core\game\fontraster.cpp, the face answered by name, the gun row's width and the capital H's black box at em 20, 24, 32;
// at em 200 the weight and tmItalic of the font made and the capital I's slant (its black box wider than the upright's).
struct Fit
{
    bool ok = true;
    int w[3] = {}, cap[3] = {};
    double ratio = 0;
    int weight = 0, italic = 0;
    double slant = 0;
    bool raster = false; // render::RasterizeFont (the bench's raster call) took it at em 24
};
HFONT Make(int px, const Style& s, bool italic)
{
    return CreateFontW(-px, 0, 0, 0, s.weight, italic ? TRUE : 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, s.face.c_str());
}
Fit Measure(HDC dc, const Style& s)
{
    static const wchar_t kRow[] = L"Scrambler I x3 \x00B7 Sunfury I";
    static const MAT2 kId = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    Fit f;
    const int sizes[3] = {20, 24, 32};
    for (int k = 0; k < 3; ++k)
    {
        HFONT h = Make(sizes[k], s, s.italic);
        HGDIOBJ o = SelectObject(dc, h);
        wchar_t got[LF_FACESIZE] = {};
        GetTextFaceW(dc, LF_FACESIZE, got);
        f.ok = f.ok && _wcsicmp(got, s.face.c_str()) == 0;
        SIZE z = {};
        GetTextExtentPoint32W(dc, kRow, static_cast<int>(wcslen(kRow)), &z);
        GLYPHMETRICS gm = {};
        GetGlyphOutlineW(dc, L'H', GGO_METRICS, &gm, 0, nullptr, &kId);
        f.w[k] = z.cx, f.cap[k] = static_cast<int>(gm.gmBlackBoxY);
        f.ratio += z.cx ? gm.gmBlackBoxY / static_cast<double>(z.cx) / 3 : 0;
        SelectObject(dc, o);
        DeleteObject(h);
    }
    UINT bx[2] = {}, by[2] = {};
    for (int it = 0; it < 2; ++it)
    {
        HFONT h = Make(200, s, it ? s.italic : false);
        HGDIOBJ o = SelectObject(dc, h);
        TEXTMETRICW tm = {};
        GetTextMetricsW(dc, &tm);
        GLYPHMETRICS gm = {};
        GetGlyphOutlineW(dc, L'I', GGO_METRICS, &gm, 0, nullptr, &kId);
        bx[it] = gm.gmBlackBoxX, by[it] = gm.gmBlackBoxY;
        if (it)
            f.weight = tm.tmWeight, f.italic = tm.tmItalic;
        SelectObject(dc, o);
        DeleteObject(h);
    }
    f.slant = s.italic ? atan2(static_cast<double>(std::max(0, static_cast<int>(bx[1]) - static_cast<int>(bx[0]))), static_cast<double>(by[1])) *
                             180.0 / 3.14159265358979323846
                       : 0.0;
    render::Raster r;
    f.raster = render::RasterizeFont(r, s.face.c_str(), 24, s.weight, L"H", s.italic);
    return f;
}
// The capital H's black box at em 200 (the faction's one size scale: r4.py fscale, measured by GDI here)
double CapAt200(HDC dc, const Style& s)
{
    static const MAT2 kId = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    HFONT h = Make(200, s, false);
    HGDIOBJ o = SelectObject(dc, h);
    GLYPHMETRICS gm = {};
    GetGlyphOutlineW(dc, L'H', GGO_METRICS, &gm, 0, nullptr, &kId);
    SelectObject(dc, o);
    DeleteObject(h);
    return gm.gmBlackBoxY;
}
Style BaseStyle()
{
    Style s;
    s.face = L"Agency FB", s.weight = 700;
    return s;
}
double ScaleOf(HDC dc, const Faction& f)
{
    const double b = CapAt200(dc, f.v[hud2kit::kBody]);
    return b > 0 ? f.share / 100.0 * CapAt200(dc, BaseStyle()) / b : 1.0;
}
// The characters of `s` the style's face does not hold (GDI's glyph indices: none = 0xFFFF)
std::wstring Missing(HDC dc, const Style& st, const std::wstring& s)
{
    HFONT h = Make(24, st, st.italic);
    HGDIOBJ o = SelectObject(dc, h);
    std::vector<WORD> ix(s.size());
    std::wstring miss;
    if (GetGlyphIndicesW(dc, s.c_str(), static_cast<int>(s.size()), ix.data(), GGI_MARK_NONEXISTING_GLYPHS) == s.size())
        for (size_t i = 0; i < s.size(); ++i)
            if (ix[i] == 0xFFFF && s[i] != L' ' && miss.find(s[i]) == std::wstring::npos)
                miss += s[i];
    SelectObject(dc, o);
    DeleteObject(h);
    return miss;
}

std::string DataPath(int argc, char** argv, const std::string& root)
{
    return Arg(argc, argv, "--data", (root + "tools\\bench\\type_scheme.tsv").c_str());
}
int Open(int argc, char** argv, const std::string& root, std::string& folder, Table& table)
{
    const std::string install = Arg(argc, argv, "--install");
    if (install.empty())
        return fprintf(stderr, "flbench type: --install <game folder> (Agency FB, the base's face, is the install's)\n"), 2;
    std::string why;
    if (!LoadTable(DataPath(argc, argv, root), table, why))
        return fprintf(stderr, "flbench type: %s\n", why.c_str()), 2;
    if (kitlist::Open(kitlist::Source::Install, std::wstring(install.begin(), install.end()), why))
        return fprintf(stderr, "flbench type: the install refused: %s\n", why.c_str()), 2;
    folder = Arg(argc, argv, "--fonts", (root + "modules\\hud\\data\\typefaces").c_str());
    const int n = LoadFaces(folder, why);
    if (n < 0)
        return fprintf(stderr, "flbench type: %s\n", why.c_str()), 2;
    printf("flbench type: %d font files loaded privately from %s; %zu factions, %zu roles from %s\n", n, folder.c_str(), table.factions.size(),
           table.roles.size(), DataPath(argc, argv, root).c_str());
    return 0;
}

int FitMain(int argc, char** argv, const std::string& root)
{
    std::string folder;
    Table table;
    if (const int r = Open(argc, argv, root, folder, table))
        return r;
    HDC dc = CreateCompatibleDC(nullptr);
    const double baseRatio = Measure(dc, BaseStyle()).ratio;
    printf("GDI (CreateFontW as core/game/fontraster.cpp, plus the italic flag): row px / capital H px at em 20, 24, 32; pct against the\n"
           "base; the weight GDI made, tmItalic, the capital I's slant (deg); raster = render::RasterizeFont took it. One line per\n"
           "faction x style (Q B L I W), labelled as its line in personas_r4\\type\\logs\\gdi_fit_r4*.txt\n");
    int refused = 0;
    for (const Faction& f : table.factions)
    {
        printf("# %s %s: scale %.4f (Body's capitals = %d %% of the base's)\n", f.key.c_str(), f.family.c_str(), ScaleOf(dc, f), f.share);
        const char tiers[] = "QBLIW";
        const int voices[] = {hud2kit::kQuiet, hud2kit::kBody, hud2kit::kLoud, hud2kit::kItalic, hud2kit::kWide};
        for (int t = 0; t < 5; ++t)
        {
            const Style& s = StyleOf(f, voices[t]);
            const Fit m = Measure(dc, s);
            refused += !m.ok || !m.raster;
            printf("%c %-74s %-3s %3d/%-2d  %3d/%-2d  %3d/%-2d %7.0f %% | weight %d italic %d slant %.1f | raster %s\n", tiers[t], s.log.c_str(),
                   m.ok ? "ok" : "NO", m.w[0], m.cap[0], m.w[1], m.cap[1], m.w[2], m.cap[2], 100 * m.ratio / baseRatio, m.weight, m.italic,
                   m.slant, m.raster ? "ok" : "REFUSED");
        }
    }
    DeleteDC(dc);
    printf("flbench type fit: %d style(s) refused\n", refused);
    return refused ? 1 : 0;
}

// ---------------------------------------------------------------- the sheet
uint32_t Ink(float dim)
{
    const uint32_t c = hud2kit::kInk;
    auto ch = [&](int sh) { return static_cast<uint32_t>(((c >> sh) & 0xFF) * dim + 0.5f) << sh; };
    return 0xFF000000u | ch(16) | ch(8) | ch(0);
}
std::wstring Cased(const Role& r)
{
    std::wstring s = r.example;
    if (r.caps)
        for (wchar_t& c : s)
            c = static_cast<wchar_t>(towupper(c));
    return s;
}
struct Drawn
{
    int y0 = 0, h = 0, w = 0; // the row's box in its frame (x from kX)
    hud2kit::VoiceUsed used;
    float layoutPx = 0, textW = 0;
    bool floored = false, over = false; // under the layout floor (the guard); its mock-up line overflows (Over)
    std::wstring missing;
};
constexpr int kX = 14;
constexpr uint32_t kBack = 0x0E1222;

// One faction at one size: the kit's pass of rows [from, to) at their HUD sizes, its picture; false with `why`
// (`list`: the pass as a display list too, the bench's writer's, and `probes` one ink pixel per row from the picture - the
// "list format unchanged" check: a scheme's pass written and read back by the bench's and the replayer's readers)
bool Frame(const Table& t, const Faction& f, const hud2kit::TypeScheme& scheme, int W, int H, int from, int to, const std::string& install,
           HDC dc, std::vector<Drawn>& rows, std::vector<uint32_t>& bgra, std::string& why, std::string* list = nullptr,
           std::vector<fldl::Probe>* probes = nullptr)
{
    void* dev = kitlist::Device();
    kitlist::Take();
    hud2kit::SetTypeScheme(&scheme);
    if (!hud2kit::Begin(dev, W, H, hud2::KitTextPx(static_cast<float>(H), 1.0f)))
        return why = "the kit's Begin failed", false;
    if (!hud2kit::SchemeOn())
        return hud2kit::End(), why = "the scheme's faces did not all answer GDI (" + f.key + ")", false;
    const float floor = hud2kit::TextFloor();
    int y = 10;
    for (int i = from; i < to; ++i)
    {
        const Role& r = t.roles[static_cast<size_t>(i)];
        Drawn& d = rows[static_cast<size_t>(i)];
        d.layoutPx = r.px * H / 1080.0f;
        // (TextFloor under a scheme: the layout size drawn at the floor after its scale and lift; the ladder's smallest role sits
        // on it within float rounding: not 'floored')
        d.floored = d.layoutPx < floor * (1 - 1e-4f);
        const std::wstring s = Cased(r);
        hud2kit::VoiceScope v(r.voice);
        d.used = hud2kit::VoiceAt(d.layoutPx);
        d.h = static_cast<int>(ceilf(d.used.em * 1.45f)) + 6;
        d.y0 = y;
        // (the Quiet rule's dimming as the round's: a role drawn at full brightness x 0.80, the others keep their own; r4.py:208-211)
        const float dim = d.used.quietAsBody && r.dim > 0.95f ? r.dim * 0.80f : r.dim;
        d.textW = hud2kit::Text(static_cast<float>(kX), y + d.h * 0.5f, s, d.layoutPx, Ink(dim));
        d.w = static_cast<int>(ceilf(d.textW)) + 2 * kX;
        d.missing = Missing(dc, StyleOf(f, d.used.voice), s);
        y += d.h;
    }
    hud2kit::End();
    std::vector<kitlist::Pass> passes = kitlist::Take();
    hud2kit::SetTypeScheme(nullptr);
    if (y > H)
        return why = "the rows pass the frame's height", false;
    if (passes.empty())
        return why = "the kit submitted no pass", false;
    int pw = 0, ph = 0;
    std::string info;
    if (!classic::Hud2Picture(nullptr, passes.back(), kBack, "", install, bgra, pw, ph, info) || pw != W || ph != H)
        return why = "the picture: " + info, false;
    if (list)
    {
        fldl::Meta meta;
        meta.state = "type_" + f.key, meta.buildGame = "none", meta.buildBench = "flbench type sheet", meta.priv = true;
        if (!fldl::ListJson(meta, nullptr, passes.back(), {}, *list, why))
            return why = "the list: " + why, false;
    }
    for (int i = from; probes && i < to; ++i) // (each row's ink: the pixel whose 3x3 is brightest at its darkest - a stroke's inside)
    {
        const Drawn& d = rows[static_cast<size_t>(i)];
        auto lum = [&](int x, int y)
        {
            const uint32_t c = bgra[static_cast<size_t>(y) * W + x];
            return static_cast<int>((c >> 16 & 255) + (c >> 8 & 255) + (c & 255));
        };
        int best = -1, bx = 0, by = 0;
        for (int y = d.y0 + 1; y < std::min(d.y0 + d.h, H) - 1; ++y)
            for (int x = kX + 1; x < std::min(d.w, W) - 1; ++x)
            {
                int m = 1 << 30;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        m = std::min(m, lum(x + dx, y + dy));
                if (m > best)
                    best = m, bx = x, by = y;
            }
        if (best > 0)
            probes->push_back({std::string("row ") + std::to_string(i), bx, by, bgra[static_cast<size_t>(by) * W + bx] & 0xFFFFFF, 8, -1});
    }
    return true;
}

// The mock-up's room per line (type_scheme.tsv `line` / `room`): the texts of one line drawn at this size, their widths summed,
// against the line's room x H / 1080 (lenient: the gaps between them not counted); every role of an overflowing line marked
void Over(const Table& t, std::vector<Drawn>& rows, int H)
{
    for (size_t i = 0; i < t.roles.size(); ++i)
    {
        const Role& r = t.roles[i];
        if (r.room <= 0 || r.line == "-")
            continue;
        float sum = 0;
        for (size_t j = 0; j < t.roles.size(); ++j)
            if (t.roles[j].line == r.line)
                sum += rows[j].textW;
        rows[i].over = sum > r.room * H / 1080.0f;
    }
}
float LineWidth(const Table& t, const std::vector<Drawn>& rows, const std::string& line)
{
    float sum = 0;
    for (size_t j = 0; j < t.roles.size(); ++j)
        if (t.roles[j].line == line)
            sum += rows[j].textW;
    return sum;
}

struct SheetArgs
{
    std::string install, out, listDir;
    std::vector<std::string> keys;
    std::vector<std::pair<int, int>> wh;
};

// Every sheet asked, from `t`; the count failed
int DrawSheets(const Table& t, const SheetArgs& a, bool quiet)
{
    std::vector<const Faction*> fs;
    for (const Faction& f : t.factions)
        if (a.keys.empty() || std::find(a.keys.begin(), a.keys.end(), f.key) != a.keys.end())
            fs.push_back(&f);
    if (fs.empty())
        return fprintf(stderr, "flbench type sheet: --faction names none of the table's factions\n"), 1;
    if (!a.listDir.empty() && fs.size() != 1)
        return fprintf(stderr, "flbench type sheet: --list <folder> writes one faction's lists (--faction K)\n"), 1;
    const int count = static_cast<int>(t.roles.size());
    benchsit::MakeDirsFor(a.out + "\\x");
    const benchreplay::GamePrecision fpu;
    HDC dc = CreateCompatibleDC(nullptr);
    FILE* tsv = nullptr;
    fopen_s(&tsv, (a.out + "\\type_roles.tsv").c_str(), "w");
    if (tsv)
        fprintf(tsv, "faction\tsize\trole\tasked\tdrawn\tquiet_as_body\tset\tlayout_px\tfloored\tem\tbody_caps_px\tmissing\tsheet_y\tsheet_h\tlift"
                     "\ttext_w\tline\tline_w\troom_px\tover\n");
    int failed = 0;
    for (const Faction* f : fs)
    {
        hud2kit::TypeScheme scheme;
        for (int v = 0; v < hud2kit::kVoices; ++v)
        {
            const Style& s = StyleOf(*f, v);
            scheme.voice[v].face = s.face, scheme.voice[v].weight = s.weight, scheme.voice[v].italic = s.italic;
        }
        scheme.scale = static_cast<float>(ScaleOf(dc, *f));
        scheme.smallest = t.smallest / 1080.0f; // (the ladder: the table's smallest role)
        // per size: the roles' first and second halves as two passes (a column each), then the sheet: labels | one column per size
        struct Block
        {
            int W, H;
            float lift;
            std::vector<Drawn> rows;
            std::vector<uint32_t> px[2];
        };
        std::vector<Block> blocks;
        bool ok = true;
        for (const auto& [W, H] : a.wh)
        {
            Block b;
            b.W = W, b.H = H;
            b.lift = hud2kit::Lift(textfit::MinSize(static_cast<float>(H)), scheme.smallest * H * scheme.scale); // (the kit's, as its Begin)
            b.rows.resize(static_cast<size_t>(count));
            std::string why;
            const int half = (count + 1) / 2;
            std::string lists[2];
            std::vector<fldl::Probe> probes[2];
            const bool wantList = !a.listDir.empty();
            if (!Frame(t, *f, scheme, W, H, 0, half, a.install, dc, b.rows, b.px[0], why, wantList ? &lists[0] : nullptr, wantList ? &probes[0] : nullptr) ||
                !Frame(t, *f, scheme, W, H, half, count, a.install, dc, b.rows, b.px[1], why, wantList ? &lists[1] : nullptr,
                       wantList ? &probes[1] : nullptr))
            {
                fprintf(stderr, "flbench type sheet: %s at %dx%d: %s\n", f->key.c_str(), W, H, why.c_str());
                ok = false;
                break;
            }
            Over(t, b.rows, H);
            for (int k = 0; k < 2 && wantList; ++k) // (a folder per half, as `flbench card` writes one: test_replayer.js --bench reads it)
            {
                const std::string base = a.listDir + "\\rows" + std::to_string(k + 1) + "\\card@" + std::to_string(W) + "x" + std::to_string(H);
                benchsit::MakeDirsFor(base);
                if (!fldl::WriteFile(base + ".fldl.json", lists[k]) || !fldl::WriteFile(base + ".probes.json", fldl::ProbesJson(probes[k])))
                {
                    fprintf(stderr, "flbench type sheet: cannot write %s.*\n", base.c_str());
                    ok = false;
                    break;
                }
                printf("flbench type sheet: %s.fldl.json (%zu probes)\n", base.c_str(), probes[k].size());
            }
            if (!ok)
                break;
            blocks.push_back(std::move(b));
        }
        if (!ok)
        {
            ++failed;
            continue;
        }
        // the sheet: a title, then per role a row: its label (Segoe UI: the sheet's, not the HUD's) and its cell at each size
        const int labelW = 300, gap = 58, title = 200; // (gap: the column's marks, Q>B, floor and over, right of its cells)
        std::vector<int> colW(blocks.size(), 0);
        std::vector<int> rowH(static_cast<size_t>(count), 0);
        for (size_t bi = 0; bi < blocks.size(); ++bi)
            for (int i = 0; i < count; ++i)
                colW[bi] = std::max(colW[bi], std::min(blocks[bi].rows[i].w, blocks[bi].W)), rowH[i] = std::max(rowH[i], blocks[bi].rows[i].h);
        for (size_t bi = 0; bi < blocks.size(); ++bi)
            colW[bi] = std::max(colW[bi], 260);
        int sheetW = labelW, sheetH = title + 26;
        for (int w : colW)
            sheetW += w + gap;
        sheetW = std::max(sheetW, 1000);
        for (int h : rowH)
            sheetH += h;
        sheetH += 6 * 22 + 12;
        benchsit::Canvas cv;
        if (!cv.Make(sheetW, sheetH, 0x16192A))
        {
            ++failed;
            continue;
        }
        char line[512];
        snprintf(line, sizeof line, "%s: %s - five voices by HUD role", f->name.c_str(), f->family.c_str());
        cv.Text(10, 6, 22, line, 0xFFD65A, true);
        // (the caption in lines of at most ~120 characters: the narrowest sheet, 1000 px, shows each whole)
        cv.Text(10, 36, 15, "Drawn by the HUD Bench through HUD 2's own text kit and Windows' GDI (the game's raster). NOT RE-PROVEN; nothing seen in game.",
                0xC8CED8);
        snprintf(line, sizeof line, "Size scale %.3f (Body's capitals %d %% of Agency FB Bold's). Each role at its PX4 size x H / 1080 x the scale,", scheme.scale,
                 f->share);
        cv.Text(10, 56, 15, line, 0xC8CED8);
        cv.Text(10, 76, 15, "x the LADDER's lift: one factor per size putting the smallest role on HUD 2's floor, max(0.024 H, 14 px) - the steps kept.",
                0xC8CED8);
        cv.Text(10, 96, 15, "'floor': under the floor even so, raised to it. 'over': its mock-up line (r4.py's PX4 box x H / 1080) overflows.", 0xC8CED8);
        cv.Text(10, 116, 15, "'Q>B': a Quiet role whose Body capitals are under 12 px, drawn in Body (card 3; a full-bright one x 0.80).", 0xC8CED8);
        cv.Text(10, 136, 15, "Faces: the round's OFL files, loaded privately; the game ships none. The scheme: tools\\bench\\type_scheme.tsv.", 0xC8CED8);
        int x = labelW;
        for (size_t bi = 0; bi < blocks.size(); ++bi)
        {
            snprintf(line, sizeof line, "%dx%d (floor %.1f px, lift %.3f)", blocks[bi].W, blocks[bi].H, textfit::MinSize(static_cast<float>(blocks[bi].H)),
                     blocks[bi].lift);
            cv.Text(x + 4, title - 30, 17, line, 0xE6E6E6, true);
            x += colW[bi] + gap;
        }
        cv.Text(10, title - 30, 17, "ROLE | voice asked (drawn)", 0xE6E6E6, true);
        int y = title;
        for (int i = 0; i < count; ++i)
        {
            const Role& r = t.roles[static_cast<size_t>(i)];
            if (i % 2 == 0)
                for (int yy = y; yy < y + rowH[i] && yy < sheetH; ++yy)
                    std::fill(cv.bits + static_cast<size_t>(yy) * sheetW, cv.bits + static_cast<size_t>(yy) * sheetW + sheetW, 0x1D2136u);
            cv.Text(10, y + 2, 15, r.name, 0xE6E6E6);
            std::string sub = std::string(VoiceName(r.voice)) + (r.caps ? ", CAPS" : ", as given");
            bool asBody = false, miss = false;
            for (const Block& b : blocks)
                asBody |= b.rows[i].used.quietAsBody, miss |= !b.rows[i].missing.empty();
            if (asBody)
                sub += " (Body, dimmed, where marked)";
            if (miss)
                sub += " MISSING GLYPH";
            cv.Text(10, y + 20, 12, sub, miss ? 0xFF6060 : 0x8FA6C8);
            x = labelW;
            for (size_t bi = 0; bi < blocks.size(); ++bi)
            {
                const Block& b = blocks[bi];
                const Drawn& d = b.rows[i];
                const int half = (count + 1) / 2;
                const std::vector<uint32_t>& src = b.px[i < half ? 0 : 1];
                const int cw = std::min(colW[bi], b.W), ch = std::min(d.h, rowH[i]);
                std::vector<u32> cell(static_cast<size_t>(cw) * ch);
                for (int yy = 0; yy < ch; ++yy)
                    for (int xx = 0; xx < cw; ++xx)
                        cell[static_cast<size_t>(yy) * cw + xx] = src[static_cast<size_t>(d.y0 + yy) * b.W + xx] | 0xFF000000u;
                cv.Put(x, y + (rowH[i] - ch) / 2, cell, cw, ch);
                if (d.used.quietAsBody || d.floored || d.over)
                {
                    const std::string tag = std::string(d.used.quietAsBody ? "Q>B " : "") + (d.floored ? "floor " : "") + (d.over ? "over" : "");
                    cv.Text(x + cw + 4, y + 2, 11, tag, d.over ? 0xFF8060 : 0x8FA6C8);
                }
                x += colW[bi] + gap;
                if (tsv)
                    fprintf(tsv, "%s\t%dx%d\t%s\t%s\t%s\t%d\t%s\t%.2f\t%d\t%.2f\t%.2f\t%s\t%d\t%d\t%.4f\t%.1f\t%s\t%.1f\t%.1f\t%d\n", f->key.c_str(), b.W,
                            b.H, r.name.c_str(), VoiceName(r.voice), VoiceName(d.used.voice), d.used.quietAsBody ? 1 : 0, d.used.set.c_str(),
                            d.layoutPx, d.floored ? 1 : 0, d.used.em, d.used.capPx, Narrow(d.missing).c_str(), y, rowH[i], b.lift, d.textW,
                            r.line.c_str(), r.room > 0 ? LineWidth(t, b.rows, r.line) : 0.0f, r.room * b.H / 1080.0f, d.over ? 1 : 0);
            }
            y += rowH[i];
        }
        y += 8;
        const int voices[] = {hud2kit::kQuiet, hud2kit::kBody, hud2kit::kLoud, hud2kit::kItalic, hud2kit::kWide};
        for (int v : voices)
        {
            const Style& s = StyleOf(*f, v);
            snprintf(line, sizeof line, "%s is: %s, weight %d%s", VoiceName(v), Narrow(s.face).c_str(), s.weight, s.italic ? ", GDI's italic flag" : "");
            cv.Text(10, y, 14, line, 0xC8CED8);
            y += 22;
        }
        const std::string file = a.out + "\\type_" + f->key + ".png";
        if (!fldl::WriteFile(file, fldl::PngBytes(sheetW, sheetH, cv.Argb(), "NOT RE-PROVEN: flbench type sheet " + f->key)))
        {
            ++failed;
            continue;
        }
        if (!quiet)
            printf("flbench type sheet: %s %s (%dx%d)\n", f->key.c_str(), file.c_str(), sheetW, sheetH);
    }
    if (tsv)
        fclose(tsv);
    for (int k = 1; k <= 2 && !a.listDir.empty() && !failed; ++k) // (every texture of the run, as `flbench card`'s atlas)
    {
        std::string error;
        const std::string base = a.listDir + "\\rows" + std::to_string(k) + "\\card_atlas";
        if (!fldl::WriteAtlas(base, true, error))
            fprintf(stderr, "flbench type sheet: %s: %s\n", base.c_str(), error.c_str()), ++failed;
    }
    DeleteDC(dc);
    printf("flbench type sheet: %zu faction(s), %d failed; per role %s\\type_roles.tsv\n", fs.size(), failed, a.out.c_str());
    return failed;
}

// The file's last write, in 100 ns since 1601 (0: none)
unsigned long long WriteTime(const std::string& path)
{
    WIN32_FILE_ATTRIBUTE_DATA d = {};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d))
        return 0;
    return (static_cast<unsigned long long>(d.ftLastWriteTime.dwHighDateTime) << 32) | d.ftLastWriteTime.dwLowDateTime;
}
unsigned long long Now()
{
    FILETIME f = {};
    GetSystemTimeAsFileTime(&f);
    return (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}

int SheetMain(int argc, char** argv, const std::string& root)
{
    std::string folder;
    Table table;
    if (const int r = Open(argc, argv, root, folder, table))
        return r;
    SheetArgs a;
    a.install = Arg(argc, argv, "--install");
    a.out = Arg(argc, argv, "--out", (root + "research\\experience\\bench\\design_sheets\\type_roles").c_str());
    a.keys = Split(Arg(argc, argv, "--faction", ""));
    a.listDir = Arg(argc, argv, "--list", "");
    for (const std::string& z : Split(Arg(argc, argv, "--size", "1920x1080,1280x800,1024x768")))
    {
        int W = 0, H = 0;
        if (sscanf_s(z.c_str(), "%dx%d", &W, &H) != 2 || W < 640 || H < 480 || W > 7680 || H > 4320)
            return fprintf(stderr, "flbench type sheet: --size WxH (640x480..7680x4320), not '%s'\n", z.c_str()), 1;
        a.wh.push_back({W, H});
    }
    float watch = 0;
    const std::string w = Arg(argc, argv, "--watch", "");
    if (!w.empty() && !Number(w, 1, 4 * 3600, watch))
        return fprintf(stderr, "flbench type sheet: --watch <seconds> (1..14400), not '%s'\n", w.c_str()), 1;
    int failed = DrawSheets(table, a, false);
    if (watch <= 0)
        return failed ? 1 : 0;
    // the live sheet: the data file polled every 100 ms until the deadline; each save re-read (a table that does not read is
    // refused with its line, the last good sheets kept) and the sheets redrawn, the time from the file's write to the PNGs said
    const std::string data = DataPath(argc, argv, root);
    unsigned long long seen = WriteTime(data);
    const unsigned long long end = Now() + static_cast<unsigned long long>(watch * 1e7);
    printf("flbench type sheet: watching %s for %.0f s (save it: the sheets redraw)\n", data.c_str(), watch);
    fflush(stdout);
    while (Now() < end)
    {
        Sleep(100);
        const unsigned long long t = WriteTime(data);
        if (!t || t == seen)
            continue;
        seen = t;
        Sleep(50); // (an editor's write in parts: the file read once it stood a moment)
        Table next;
        std::string why;
        if (!LoadTable(data, next, why))
        {
            printf("flbench type sheet: the edit refused, the last good sheets kept: %s\n", why.c_str());
            fflush(stdout);
            continue;
        }
        const unsigned long long t0 = Now();
        const int f = DrawSheets(next, a, true);
        const unsigned long long t1 = Now();
        failed = f;
        table = std::move(next);
        printf("flbench type sheet: redrawn %s: draw %.0f ms; save to sheets written %.0f ms\n", f ? "WITH FAILURES" : "ok", (t1 - t0) / 1e4,
               (t1 - seen) / 1e4);
        fflush(stdout);
    }
    return failed ? 1 : 0;
}
// `flbench type role --role <name> [--faction K,..] [--size WxH] [--out <png>]`: one role across factions under three size
// rules, side by side (the maintainer's card on the faction scale, 2 Dec): (1) the mock-up's size, the faction's share
// (lift 1; HUD 2's floor still raises what falls under it: marked), (2) today's ladder (each faction its own lift, so the
// share cancels), (3) the share kept: one lift for all, the smallest faction's (its smallest role on the floor)
int RoleMain(int argc, char** argv, const std::string& root)
{
    std::string folder;
    Table t;
    if (const int r = Open(argc, argv, root, folder, t))
        return r;
    const std::string install = Arg(argc, argv, "--install"), roleName = Arg(argc, argv, "--role");
    const std::string out = Arg(argc, argv, "--out", (root + "research\\experience\\bench\\design_sheets\\type_roles\\role.png").c_str());
    std::vector<std::string> keys = Split(Arg(argc, argv, "--faction", "BASE,BR,LI,NO,OR"));
    int W = 1920, H = 1080;
    if (sscanf_s(Arg(argc, argv, "--size", "1920x1080").c_str(), "%dx%d", &W, &H) != 2 || W < 640 || H < 480 || W > 7680 || H > 4320)
        return fprintf(stderr, "flbench type role: --size WxH (640x480..7680x4320)\n"), 1;
    int ri = -1;
    for (size_t i = 0; i < t.roles.size(); ++i)
        if (t.roles[i].name == roleName)
            ri = static_cast<int>(i);
    if (ri < 0)
        return fprintf(stderr, "flbench type role: --role names none of the table's roles ('%s')\n", roleName.c_str()), 1;
    std::vector<const Faction*> fs;
    for (const std::string& k : keys)
        for (const Faction& f : t.factions)
            if (f.key == k)
                fs.push_back(&f);
    if (fs.size() != keys.size() || fs.empty())
        return fprintf(stderr, "flbench type role: --faction names a faction the table has not\n"), 1;
    const benchreplay::GamePrecision fpu;
    HDC dc = CreateCompatibleDC(nullptr);
    const float minPx = textfit::MinSize(static_cast<float>(H)), least = t.smallest / 1080.0f; // (not `small`: a Windows macro)
    std::vector<float> scale;
    float shared = 1;
    for (const Faction* f : fs)
        scale.push_back(static_cast<float>(ScaleOf(dc, *f))), shared = std::max(shared, hud2kit::Lift(minPx, least * H * scale.back()));
    // per faction and rule: the row's picture, its box, what the kit drew it at
    struct Cell
    {
        std::vector<uint32_t> px;
        Drawn d;
        float lift = 1;
    };
    std::vector<std::vector<Cell>> cells(fs.size(), std::vector<Cell>(3));
    int colW[3] = {0, 0, 0}, failed = 0;
    std::vector<int> rowH(fs.size(), 0);
    for (size_t fi = 0; fi < fs.size(); ++fi)
        for (int rule = 0; rule < 3; ++rule)
        {
            hud2kit::TypeScheme scheme;
            for (int v = 0; v < hud2kit::kVoices; ++v)
            {
                const Style& s = StyleOf(*fs[fi], v);
                scheme.voice[v].face = s.face, scheme.voice[v].weight = s.weight, scheme.voice[v].italic = s.italic;
            }
            scheme.scale = scale[fi];
            // (the kit's lift is minPx / (smallest x H x scale): the smallest asked so that it comes out at the rule's lift)
            scheme.smallest = rule == 0 ? 0.0f : rule == 1 ? least : minPx / (shared * H * scale[fi]);
            Cell& c = cells[fi][static_cast<size_t>(rule)];
            c.lift = hud2kit::Lift(minPx, scheme.smallest * H * scheme.scale);
            std::vector<Drawn> rows(t.roles.size());
            std::string why;
            if (!Frame(t, *fs[fi], scheme, W, H, ri, ri + 1, install, dc, rows, c.px, why))
            {
                fprintf(stderr, "flbench type role: %s: %s\n", fs[fi]->key.c_str(), why.c_str());
                ++failed;
                continue;
            }
            c.d = rows[static_cast<size_t>(ri)];
            colW[rule] = std::max(colW[rule], std::min(c.d.w, W)), rowH[fi] = std::max(rowH[fi], c.d.h);
        }
    DeleteDC(dc);
    if (failed)
        return 1;
    const int labelW = 230, gap = 40, title = 150, foot = 26;
    int sheetW = labelW, sheetH = title;
    for (int w : colW)
        sheetW += std::max(w, 330) + gap;
    for (int h : rowH)
        sheetH += h + foot;
    benchsit::Canvas cv;
    if (!cv.Make(sheetW, sheetH, 0x16192A))
        return 1;
    char line[512];
    snprintf(line, sizeof line, "%s (%s, %.0f px at 1080 lines) across factions at %dx%d (floor %.1f px)", t.roles[static_cast<size_t>(ri)].name.c_str(),
             VoiceName(t.roles[static_cast<size_t>(ri)].voice), t.roles[static_cast<size_t>(ri)].px, W, H, minPx);
    cv.Text(10, 6, 20, line, 0xFFD65A, true);
    cv.Text(10, 34, 15, "Drawn by the HUD Bench through HUD 2's own text kit and Windows' GDI. NOT RE-PROVEN; nothing seen in game.", 0xC8CED8);
    snprintf(line, sizeof line, "The share kept: one lift %.3f for all, the smallest faction's (its smallest role on the floor). Under each: em, Body capitals px, lift.", shared);
    cv.Text(10, 54, 15, line, 0xC8CED8);
    const char* heads[3] = {"1  the mock-up's size (the share; lift 1)", "2  today: one size for all (own lift each)", "3  the share kept (one lift for all)"};
    int x = labelW;
    for (int rule = 0; rule < 3; ++rule)
    {
        cv.Text(x, title - 34, 16, heads[rule], 0xE6E6E6, true);
        x += std::max(colW[rule], 330) + gap;
    }
    int y = title;
    for (size_t fi = 0; fi < fs.size(); ++fi)
    {
        snprintf(line, sizeof line, "%s (share %d %%, scale %.3f)", fs[fi]->key.c_str(), fs[fi]->share, scale[fi]);
        cv.Text(10, y + rowH[fi] / 2 - 8, 15, line, 0xE6E6E6);
        x = labelW;
        for (int rule = 0; rule < 3; ++rule)
        {
            const Cell& c = cells[fi][static_cast<size_t>(rule)];
            for (int yy = 0; yy < c.d.h && y + yy < sheetH && c.d.y0 + yy < H; ++yy)
                for (int xx = 0; xx < std::min(c.d.w, W) && x + xx < sheetW; ++xx)
                    cv.bits[static_cast<size_t>(y + yy) * sheetW + x + xx] = c.px[static_cast<size_t>(c.d.y0 + yy) * W + xx] & 0x00FFFFFFu;
            // (raised: the em the rule asks - the role's px x H / 1080 x the scale x the lift - under the floor)
            const bool raised = c.d.layoutPx * scale[fi] * c.lift < minPx * (1 - 1e-4f);
            snprintf(line, sizeof line, "em %.1f, capitals %.1f px, lift %.3f%s", c.d.used.em, c.d.used.capPx, c.lift, raised ? ", the FLOOR raised it" : "");
            cv.Text(x + 4, y + rowH[fi] + 3, 13, line, 0xC8CED8);
            printf("type role %s rule %d em %.2f caps %.2f lift %.4f raised %d\n", fs[fi]->key.c_str(), rule + 1, c.d.used.em, c.d.used.capPx, c.lift,
                   raised ? 1 : 0);
            x += std::max(colW[rule], 330) + gap;
        }
        y += rowH[fi] + foot;
    }
    benchsit::MakeDirsFor(out);
    if (!fldl::WriteFile(out, fldl::PngBytes(sheetW, sheetH, cv.Argb(), "NOT RE-PROVEN: flbench type role")))
        return fprintf(stderr, "flbench type role: cannot write %s\n", out.c_str()), 1;
    printf("flbench type role: %s (%dx%d)\n", out.c_str(), sheetW, sheetH);
    return 0;
}

// `flbench type dump [--data <tsv>]`: the scheme as the reader reads it - every type with its five styles and their log labels,
// every role, the least role px; the numbers' bits (%a) - or the reader's refusal with its line (exit 2). A change of the reader
// or of the file, said line for line; no install, no fonts.
int DumpMain(int argc, char** argv, const std::string& root)
{
    Table t;
    std::string why;
    if (!LoadTable(DataPath(argc, argv, root), t, why))
        return printf("refused: %s\n", why.c_str()), 2;
    for (const Faction& f : t.factions)
    {
        printf("faction\t%s\t%s\t%s\t%d\n", f.key.c_str(), f.name.c_str(), f.family.c_str(), f.share);
        for (int v = 0; v < hud2kit::kVoices; ++v)
            printf("style\t%s\t%s\t%s\t%d\t%d\n", f.key.c_str(), VoiceName(v), Narrow(f.v[v].face).c_str(), f.v[v].weight, f.v[v].italic ? 1 : 0);
        for (int v = 0; v < hud2kit::kVoices; ++v)
            printf("log\t%s\t%s\t%s\n", f.key.c_str(), VoiceName(v), f.v[v].log.c_str());
    }
    for (const Role& r : t.roles)
        printf("role\t%s\t%s\t%d\t%s\t%a\t%a\t%s\t%a\n", r.name.c_str(), VoiceName(r.voice), r.caps ? 1 : 0, Narrow(r.example).c_str(),
               static_cast<double>(r.px), static_cast<double>(r.dim), r.line.c_str(), static_cast<double>(r.room));
    printf("smallest\t%a\n", static_cast<double>(t.smallest));
    return 0;
}
} // namespace

int Main(int argc, char** argv, const std::string& root)
{
    const std::string what = argc >= 3 ? argv[2] : "";
    if (what == "dump")
        return DumpMain(argc, argv, root);
    if (what == "fit")
        return FitMain(argc, argv, root);
    if (what == "sheet")
        return SheetMain(argc, argv, root);
    if (what == "role")
        return RoleMain(argc, argv, root);
    fprintf(stderr, "flbench type fit | sheet --install <game folder> [--fonts <folder>] [--data <tsv>] [--out <folder>] [--faction K,..] [--size WxH,..] "
                    "[--list <folder>] [--watch <seconds>]\nflbench type dump [--data <tsv>]\n");
    return 1;
}
} // namespace benchtype
