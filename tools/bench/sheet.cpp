// flbench sheet [--install <game folder>] --out <folder> [--looks A,B,C,D,E] [--states calm,underfire,battery,break]
//   [--sizes 1920x1080,1024x768] [--clips underfire,battery,break,sweep] [--clip-size WxH]   (clips on request: a look's clip
//   of 265 frames took about 100 s at 1280x800, each frame a whole HUD rasterised)
// The flight HUD's arch in every equipment look x state x size, each picture drawn by `flbench core` held in this process (core_run.h:
// the one drawing path, the rest of the HUD as the game draws it; --equip <look>, the state's model and timeline --at its moment), cut to one box per size (the union of every cell's arch box, as core reports it), 1:1, labelled with GDI:
// <out>\sheet.png + sheet.png.report.txt. Then each state of --clips: its whole timeline at --clip-size (core --middle-clip), the
// looks side by side in one grid: <out>\clip_<state>.mp4 (film.h: 60 pictures a second; ffmpeg on PATH, else none, said; each look's
// own frames are deleted as they are read) and clip_<state>_strip.png (six moments x the looks). Every picture is NOT RE-PROVEN
// (made-up states, equipment looks as variants). Exit: 0 written; 1 bad arguments or a file not written; core's own exit when it
// refused a cell; 5 a picture does not read; 7 a clip's film failed (the rest written).
// Compiled inside bench.cpp after situation.cpp (its canvas and films): a bench-only file.
#include "core_run.h"
#include "situation.h"

#include <chrono>
#include <cmath>
#include <sstream>

namespace benchsit
{
namespace
{
constexpr uint32_t kSheetBack = 0x1A1D22, kSheetInk = 0xE6E6E6, kSheetDim = 0x9AA0A8;

// the arch's box at `size` in core's report (`== <size>: ...`, then `arch     shown  box x0,y0-x1,y1 ...`), 0.012 H round it,
// even-sized, inside the screen; false: no arch there
bool ArchBoxOf(const std::string& said, const std::string& size, int W, int H, int box[4])
{
    size_t at = said.find("\n== " + size + ":");
    if (at == std::string::npos || (at = said.find("\narch ", at + 1)) == std::string::npos)
        return false;
    const size_t b = said.find(" box ", at), nl = said.find('\n', at + 1);
    int v[4] = {};
    if (b == std::string::npos || b > nl || sscanf_s(said.c_str() + b, " box %d,%d-%d,%d", &v[0], &v[1], &v[2], &v[3]) != 4)
        return false;
    const int pad = std::max(4, static_cast<int>(0.012f * H));
    box[0] = std::max(0, v[0] - pad) & ~1, box[1] = std::max(0, v[1] - static_cast<int>(0.09f * H)) & ~1; // (over it: its plate, what an event throws)
    box[2] = std::min(W, v[2] + pad + 1), box[3] = std::min(H, v[3] + pad + 1);
    box[2] -= (box[2] - box[0]) & 1, box[3] -= (box[3] - box[1]) & 1;
    return box[2] > box[0] && box[3] > box[1];
}
void Unite(int box[4], const int b[4])
{
    box[0] = std::min(box[0], b[0]), box[1] = std::min(box[1], b[1]), box[2] = std::max(box[2], b[2]), box[3] = std::max(box[3], b[3]);
}
} // namespace

int SheetMain(int argc, char** argv, const std::string& root)
{
    using benchcorerun::ArchState;
    using benchcorerun::ArchStateOf;
    auto arg = [&](const char* n, const char* def) -> std::string {
        for (int i = 2; i + 1 < argc; ++i)
            if (!strcmp(argv[i], n))
                return argv[i + 1];
        return def;
    };
    const std::string known = " --install --out --looks --states --sizes --clips --clip-size ";
    for (int i = 2; i < argc; i += 2)
        if (i + 1 >= argc || known.find(" " + std::string(argv[i]) + " ") == std::string::npos)
            return fprintf(stderr, "usage: flbench sheet [--install <game folder>] --out <folder> [--looks A,B,..] [--states %s] "
                                   "[--sizes WxH,..] [--clips <states> | none] [--clip-size WxH]\n",
                           benchcorerun::ArchStateNames().c_str()),
                   1;
    const std::string install = arg("--install", (root + "Install\\Freelancer HD Edition").c_str()), outDir = arg("--out", "");
    const std::vector<std::string> looks = SplitList(arg("--looks", "A,B,C,D,E")), states = SplitList(arg("--states", "calm,underfire,battery,break"));
    const std::vector<std::string> sizes = SplitList(arg("--sizes", "1920x1080,1024x768"));
    const std::string clipsArg = arg("--clips", "none"), clipSize = arg("--clip-size", "1920x1080");
    const std::vector<std::string> clips = clipsArg == "none" ? std::vector<std::string>() : SplitList(clipsArg);
    if (outDir.empty() || looks.empty() || states.empty() || sizes.empty())
        return fprintf(stderr, "flbench sheet: --out <folder>, and at least one look, state and size\n"), 1;
    for (const std::string& s : states)
        if (!ArchStateOf(s))
            return fprintf(stderr, "flbench sheet: --states: %s is not one of %s\n", s.c_str(), benchcorerun::ArchStateNames().c_str()), 1;
    for (const std::string& s : clips)
        if (!ArchStateOf(s) || !ArchStateOf(s)->timeline)
            return fprintf(stderr, "flbench sheet: --clips: %s is not a state that moves (or none)\n", s.c_str()), 1;
    if (GetFileAttributesA((outDir + "\\sheet.png").c_str()) != INVALID_FILE_ATTRIBUTES)
        return fprintf(stderr, "flbench sheet: %s holds a sheet already: a new folder (its clips' frames would mix)\n", outDir.c_str()), 1;
    MakeDirsFor(outDir + "\\x");
    std::ostringstream rep;
    const auto t0 = std::chrono::steady_clock::now();
    auto since = [](std::chrono::steady_clock::time_point a) {
        return static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - a).count());
    };
    rep << "NOT RE-PROVEN: flbench sheet - the flight HUD drawn by flbench core from made-up models and timelines, equipment looks as "
           "variants (no game gave these states)\n"
        << "install " << install << "; looks " << arg("--looks", "A,B,C,D,E") << "\n";
    auto core = [&](const ArchState& st, const std::string& look, const std::vector<std::string>& more, std::string& said) {
        std::vector<std::string> a = {"--model", benchcorerun::ModelFile(root, st.model), "--install", install, "--equip", look};
        a.insert(a.end(), more.begin(), more.end());
        return benchcorerun::Run(root, a, said);
    };
    // ---- the sheet: per size a block, rows the looks, columns the states
    struct Block
    {
        int W = 0, H = 0, box[4] = {1 << 30, 1 << 30, -1, -1};
        std::vector<std::vector<u32>> cells; // [look * states + state], cut to the box
    };
    std::vector<Block> blocks(sizes.size());
    std::vector<std::string> sizeArgs;
    for (size_t i = 0; i < sizes.size(); ++i)
    {
        Block& b = blocks[i];
        if (sscanf_s(sizes[i].c_str(), "%dx%d", &b.W, &b.H) != 2 || b.W < 100 || b.H < 100 || b.W > 16384 || b.H > 16384)
            return fprintf(stderr, "flbench sheet: --sizes WxH,..: not '%s'\n", sizes[i].c_str()), 1;
        sizeArgs.push_back("--size"), sizeArgs.push_back(sizes[i]);
    }
    for (const std::string& look : looks)
        for (const std::string& sn : states)
        {
            const auto c0 = std::chrono::steady_clock::now();
            const ArchState& st = *ArchStateOf(sn);
            std::vector<std::string> more = sizeArgs;
            char at[24];
            snprintf(at, sizeof at, "%.3f", st.at);
            if (st.timeline)
                more.insert(more.end(), {"--timeline", benchcorerun::TimelineFile(root, st), "--at", at});
            more.insert(more.end(), {"--out", outDir + "\\cells\\" + look + "_" + sn});
            MakeDirsFor(outDir + "\\cells\\" + look + "_" + sn + "\\x");
            std::string said;
            if (const int r = core(st, look, more, said))
                return fprintf(stderr, "flbench sheet: look %s, %s: %s\n", look.c_str(), sn.c_str(), benchcorerun::Why(said).c_str()), r;
            for (size_t i = 0; i < sizes.size(); ++i)
            {
                int bx[4] = {};
                if (!ArchBoxOf(said, sizes[i], blocks[i].W, blocks[i].H, bx))
                    return fprintf(stderr, "flbench sheet: look %s, %s at %s: core drew no arch\n", look.c_str(), sn.c_str(), sizes[i].c_str()), 5;
                Unite(blocks[i].box, bx);
            }
            rep << "cell look " << look << " " << sn << ": " << since(c0) << " ms, every size\n";
        }
    for (size_t i = 0; i < sizes.size(); ++i)
        for (const std::string& look : looks)
            for (const std::string& sn : states)
            {
                const std::string f = outDir + "\\cells\\" + look + "_" + sn + "\\core_" + sizes[i] + ".png";
                std::vector<u32> px;
                int w = 0, h = 0;
                if (!classic::ReadFrame(f, px, w, h) || w != blocks[i].W || h != blocks[i].H)
                    return fprintf(stderr, "flbench sheet: %s does not read as %s\n", f.c_str(), sizes[i].c_str()), 5;
                blocks[i].cells.push_back(Cropped(px, w, blocks[i].box));
            }
    // the layout: a title and the legend, then per block its size line, the states' names over the columns, the looks' left
    const int sizeH = 34, headH = 30, nameW = 64, gap = 6, legPx = 20, legLine = 27, legW = 1100;
    std::vector<std::pair<std::string, bool>> legend; // (a line, bold)
    {
        Canvas m;
        if (!m.Make(1, 1, kSheetBack))
            return fprintf(stderr, "flbench sheet: no picture to measure the legend's text on\n"), 1;
        auto add = [&](const std::string& s, bool bold) {
            for (const std::string& l : m.Wrap(legPx, s, legW, bold))
                legend.push_back({l, bold});
        };
        for (const std::string& sn : states)
            add(std::string(ArchStateOf(sn)->label) + ": " + ArchStateOf(sn)->what + ".", false);
        add("Looks " + arg("--looks", "A,B,C,D,E") + ": the shield generator's equipment look, as variants. Each size's cells are cut to one box "
            "(every cell's arch united), 1:1.", false);
    }
    const int topH = 40 + static_cast<int>(legend.size()) * legLine + 12;
    int sheetW = 1200, sheetH = topH;
    for (const Block& b : blocks)
        sheetW = std::max(sheetW, nameW + static_cast<int>(states.size()) * (b.box[2] - b.box[0] + gap)),
        sheetH += sizeH + headH + static_cast<int>(looks.size()) * (b.box[3] - b.box[1] + gap);
    Canvas cv;
    if (!cv.Make(sheetW, sheetH, kSheetBack))
        return fprintf(stderr, "flbench sheet: no %dx%d picture to lay the sheet on\n", sheetW, sheetH), 1;
    cv.Text(10, 8, 22, "HUD 2's arch: looks x states x sizes, cut to the arch, 1:1 - NOT RE-PROVEN (drawn by flbench core)", kSheetInk, true);
    for (size_t i = 0; i < legend.size(); ++i)
        cv.Text(10, 40 + static_cast<int>(i) * legLine, legPx, legend[i].first, kSheetDim, legend[i].second);
    int y = topH;
    for (size_t bi = 0; bi < blocks.size(); ++bi)
    {
        const Block& b = blocks[bi];
        const int cw = b.box[2] - b.box[0], ch = b.box[3] - b.box[1];
        cv.Text(10, y + 6, 20, sizes[bi] + " (x " + std::to_string(b.box[0]) + ".." + std::to_string(b.box[2]) + ", y " + std::to_string(b.box[1]) + ".." +
                                   std::to_string(b.box[3]) + " of the screen)", kSheetInk, true);
        y += sizeH;
        for (size_t si = 0; si < states.size(); ++si)
            cv.Text(nameW + static_cast<int>(si) * (cw + gap) + 4, y + 4, 19, ArchStateOf(states[si])->label, kSheetInk);
        y += headH;
        for (size_t li = 0; li < looks.size(); ++li)
        {
            cv.Text(14, y + ch / 2 - 16, 30, looks[li], kSheetInk, true);
            for (size_t si = 0; si < states.size(); ++si)
                cv.Put(nameW + static_cast<int>(si) * (cw + gap), y, b.cells[li * states.size() + si], cw, ch);
            y += ch + gap;
        }
    }
    const std::string sheetFile = outDir + "\\sheet.png";
    if (!fldl::WriteFile(sheetFile, fldl::PngBytes(sheetW, sheetH, cv.Argb(), "NOT RE-PROVEN: flbench sheet (flbench core's pictures of made-up states)")))
        return fprintf(stderr, "flbench sheet: cannot write %s\n", sheetFile.c_str()), 1;
    for (const std::string& sn : states)
        rep << "state " << sn << ": " << ArchStateOf(sn)->what << "; the model " << ArchStateOf(sn)->model << ".txt\n";
    rep << "sheet: " << sheetFile << " (" << sheetW << "x" << sheetH << "), " << looks.size() * states.size() * sizes.size() << " cells\n";
    // ---- the clips: each state's whole timeline at the clip size, the looks side by side
    int worst = 0;
    for (const std::string& sn : clips)
    {
        const ArchState& st = *ArchStateOf(sn);
        const auto k0 = std::chrono::steady_clock::now();
        int W = 0, H = 0;
        if (sscanf_s(clipSize.c_str(), "%dx%d", &W, &H) != 2 || W < 100 || H < 100)
            return fprintf(stderr, "flbench sheet: --clip-size WxH, not '%s'\n", clipSize.c_str()), 1;
        const std::string dir = outDir + "\\clip_" + sn;
        MakeDirsFor(dir + "\\x");
        // (the box: the arch's at the still's moment; then the timeline with it as its crop)
        int box[4] = {1 << 30, 1 << 30, -1, -1};
        std::string tl, said;
        double secs = 0, fps = 60;
        {
            char at[24];
            snprintf(at, sizeof at, "%.3f", st.at);
            int bx[4] = {};
            if (const int r = core(st, looks[0], {"--size", clipSize, "--timeline", benchcorerun::TimelineFile(root, st), "--at", at, "--out", dir}, said))
                return fprintf(stderr, "flbench sheet: clip %s: %s\n", sn.c_str(), benchcorerun::Why(said).c_str()), r;
            if (!ArchBoxOf(said, clipSize, W, H, bx))
                return fprintf(stderr, "flbench sheet: clip %s: core drew no arch\n", sn.c_str()), 5;
            Unite(box, bx);
            std::ifstream f(benchcorerun::TimelineFile(root, st), std::ios::binary);
            std::ostringstream s;
            s << f.rdbuf();
            char crop[120];
            const double k = 1080.0 / H; // (a timeline's crop is in px at 1080; + 0.01: back on the same whole px)
            snprintf(crop, sizeof crop, "\ncrop\t%.5f,%.5f,%.5f,%.5f\n", (box[0] + 0.01) * k, (box[1] + 0.01) * k, (box[2] + 0.01) * k, (box[3] + 0.01) * k);
            tl = s.str() + crop;
            const size_t c = tl.find("\nclip\t");
            if (c == std::string::npos || sscanf_s(tl.c_str() + c, "\nclip\t%lf\t%lf", &secs, &fps) != 2 || !fldl::WriteFile(dir + "\\timeline.tsv", tl))
                return fprintf(stderr, "flbench sheet: clip %s: its timeline has no `clip` line, or %s cannot be written\n", sn.c_str(), dir.c_str()), 1;
        }
        for (const std::string& look : looks)
            if (const int r = core(st, look, {"--size", clipSize, "--out", dir, "--middle-clip", dir + "\\timeline.tsv", "--middle-out", dir + "\\look_" + look}, said))
                return fprintf(stderr, "flbench sheet: clip %s look %s: %s\n", sn.c_str(), look.c_str(), benchcorerun::Why(said).c_str()), r;
        // the grid: the looks' frames side by side, columns chosen so the frame is nearest 16:9, a name strip over each
        const int cw = box[2] - box[0], ch = box[3] - box[1], labelH = 28, n = static_cast<int>(looks.size()), total = static_cast<int>(lround(secs * fps)) + 1;
        int cols = 1;
        double bestD = 1e9;
        for (int c = 1; c <= n; ++c)
        {
            const int rows = (n + c - 1) / c;
            const double d = std::fabs(std::log((c * cw) / static_cast<double>(rows * (ch + labelH)) / (16.0 / 9.0)));
            if (d < bestD)
                bestD = d, cols = c;
        }
        const int rows = (n + cols - 1) / cols, gw = cols * cw, gh = rows * (ch + labelH);
        std::vector<std::vector<u32>> strip; // (six moments: [moment * looks + look])
        std::vector<int> stripAt;
        for (int m = 0; m < 6; ++m)
            if (stripAt.empty() || stripAt.back() != m * (total - 1) / 5)
                stripAt.push_back(m * (total - 1) / 5);
        benchfilm::Film film;
        std::string no;
        bool filmed = film.Open(outDir + "\\clip_" + sn + ".mp4", 0, 0, no);
        for (int f = 0; f < total; ++f)
        {
            Canvas g;
            if (!g.Make(gw, gh, kSheetBack))
                return fprintf(stderr, "flbench sheet: no %dx%d grid picture\n", gw, gh), 1;
            char from[60];
            sprintf_s(from, "\\clip_%s_%04d.png", clipSize.c_str(), f);
            for (int li = 0; li < n; ++li)
            {
                std::vector<u32> px;
                int w = 0, h = 0;
                if (!classic::ReadFrame(dir + "\\look_" + looks[li] + from, px, w, h) || w != cw || h != ch)
                    return fprintf(stderr, "flbench sheet: clip %s look %s frame %d does not read as %dx%d\n", sn.c_str(), looks[li].c_str(), f, cw, ch), 5;
                DeleteFileA((dir + "\\look_" + looks[li] + from).c_str()); // (a step of the film's, not a result)
                const int gx = (li % cols) * cw, gy = (li / cols) * (ch + labelH);
                char t[96];
                sprintf_s(t, "look %s   %s   t %.2f s", looks[li].c_str(), st.label, f / fps);
                g.Text(gx + 8, gy + 4, 19, t, li ? kSheetDim : kSheetInk, !li);
                g.Put(gx, gy + labelH, px, cw, ch);
                if (std::find(stripAt.begin(), stripAt.end(), f) != stripAt.end())
                    strip.push_back(std::move(px));
            }
            if (filmed && film.Due(f / fps))
                filmed = film.Add(f / fps, g.Argb().data(), gw, gh, no);
        }
        filmed = filmed && film.Close(no);
        // the contact strip: six moments (columns) x the looks (rows)
        {
            Canvas s;
            const int sw = static_cast<int>(stripAt.size()) * (cw + gap), sh = labelH + n * (ch + gap);
            if (s.Make(sw, sh, kSheetBack))
            {
                for (size_t m = 0; m < stripAt.size(); ++m)
                {
                    char t[64];
                    sprintf_s(t, "%s   t %.2f s", st.label, stripAt[m] / fps);
                    s.Text(static_cast<int>(m) * (cw + gap) + 6, 4, 19, t, kSheetInk);
                    for (int li = 0; li < n; ++li)
                        s.Put(static_cast<int>(m) * (cw + gap), labelH + li * (ch + gap), strip[m * n + li], cw, ch);
                }
                for (int li = 0; li < n; ++li)
                    s.Text(6, labelH + li * (ch + gap) + 4, 22, looks[li], kSheetInk, true);
                fldl::WriteFile(outDir + "\\clip_" + sn + "_strip.png", fldl::PngBytes(sw, sh, s.Argb(), "NOT RE-PROVEN: flbench sheet clip " + sn + ", six moments"));
            }
        }
        rep << "clip " << sn << ": " << st.what << "; " << total << " frames " << gw << "x" << gh << " (" << cols << " x " << rows << " looks, each " << cw << "x" << ch
            << " cut from " << clipSize << "), " << fps << " a second; "
            << (filmed ? "-> " + film.Said() : "no film: " + no + " (the strip stands)") << "; strip " << outDir << "\\clip_" << sn << "_strip.png; " << since(k0)
            << " ms\n";
        if (!filmed)
            worst = 7;
    }
    rep << "all in " << since(t0) << " ms\n";
    fldl::WriteFile(sheetFile + ".report.txt", rep.str());
    fputs(rep.str().c_str(), stdout);
    return worst;
}
} // namespace benchsit
