// FLvibed design bench - `flbench watch`: the transition watcher's judge (audit 321_ B1; README.md "The transition watcher"). It reads one run of
// tools\bench\watch.ps1 (the DLL's per-frame UI trace uitrace.txt, core\game\uitrace.h, and the pictures grab_<tag>\ of each transition) and
// applies three rules of the design's section 4 to every transition the trace marks (`begin <tag>` .. `end <tag>`):
//   T2  under HUD 2, a game-owned control is effectively shown (state bit 1 on it and every parent, its centre on the screen, so not parked) in
//       a state that neither settled end of the transition shows: a control the room before and the screen after both leave undrawn, or a
//       control drawn there with its art taken away (+0x84 = -1, uiskin.h) drawn here with its art. HUD 2's look leaves many game controls
//       drawn under its glass at rest by design; the two settled ends are that design's own record, read from the same trace.
//   T1  such a state stands for fewer than 3 frames.
//   T7  an open's page differs from its settled picture inside a text box of the settled screen: HUD 2's texts (the trace's K / T lines: the draw kit's
//       recorder) and the game's text controls drawn there, each only in a frame that draws a text box in the same place too (a text not
//       drawn yet is the page settling, not a wrong text); a box differs when 12 % or more of its pixels are off by more than 40 in a
//       channel. Each open's per-frame numbers: t7_<tag>.tsv.
// It writes findings.md (the page: each finding with its frames, its control and a picture of the frame beside the settled one),
// findings.tsv (one line a finding: the key two runs compare) and the pictures (PNG, private). `--agree <other run>` compares the two runs'
// keys. Exit: 0 nothing found; 4 findings; 5 two runs disagree; 6 cannot judge (no trace, no marks); 1 an error.
#include "classic/records.h"
#include "fldl_write.h"
#include "watch_agree.h"
#include "watch_blink.h"
#include "watch_view.h"
#include "safefmt.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace classic // classic\framestore.cpp (classic\cmd.h): frames read as PNG or BMP
{
bool ReadFrame(const std::string& path, std::vector<uint32_t>& px, int& w, int& h);
std::string FrameFound(const std::string& path);
}

namespace benchwatch
{
namespace
{
constexpr u32 kArtTaken = 0xFFFFFFFF;
constexpr u32 kVtText = 0x5E476C, kVtTitleText = 0x5E4F24, kVtTextEdit = 0x5E501C; // core\flexe.h VtText, VtTitleText, VtTextEdit (HDE 0.7.1)

struct Incarnation // one control object's life at one address
{
    u32 ctl = 0, parent = 0, vt = 0;
    std::string name, path; // path: the names from its root down ("root/child/...")
};
struct Live
{
    int inc = -1;
    u32 state = 0, art = 0;
    bool drawn = false, projects = false;
    int r[4] = {};
    int tb[4] = {}; // a rich text's own box (format 2)
    int text = -1;  // a text control's string (its `t` line): an index into Trace::strings
    int place = -1; // its position and frame matrix: an index into Trace::places
};
struct Shown // a control drawn and on the screen in one frame
{
    int inc;
    u32 art;
    int r[4];
    int tb[4];
    int text;
    int place;
};
struct Place // a control's position (+0xA8) and frame matrix (+0x3C: 3 x 3, then the translation), as the record says
{
    float pos[3] = {}, m[12] = {};
};
struct KitItem // one of HUD 2's plates, shapes, glyphs, icons or arcs (the trace's P line)
{
    char kind = '?';
    std::array<int, 4> r{};
    int alpha = 0; // %
};
struct Frame
{
    u32 n = 0;
    long long qpc = 0;
    std::vector<std::string> marks;
    std::vector<Shown> shown;
    int texts = -1; // HUD 2's text boxes this frame: an index into Trace::texts (-1 none recorded, -2 not whole: `K ?`)
};
struct Trace
{
    long long freq = 1;
    int w = 0, h = 0;
    std::vector<Incarnation> incs;
    std::vector<Frame> frames;
    std::vector<std::vector<std::array<int, 4>>> texts;
    std::vector<std::vector<int>> textStrings; // per text set: each box's string (an index into strings; -1 = none: a trace before E1)
    std::vector<std::vector<KitItem>> kit;     // per text set: HUD 2's other drawing (the P lines; none before E1)
    std::vector<std::string> strings;
    std::unordered_map<std::string, int> stringIds;
    std::vector<Place> places;
    int Intern(const std::string& s)
    {
        auto it = stringIds.find(s);
        if (it != stringIds.end())
            return it->second;
        strings.push_back(s);
        return stringIds[s] = static_cast<int>(strings.size()) - 1;
    }
};

bool ReadAll(const std::string& path, std::string& out)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? static_cast<size_t>(n) : 0);
    const size_t got = n > 0 ? fread(&out[0], 1, out.size(), f) : 0;
    fclose(f);
    out.resize(got);
    return true;
}

// a game text control's box: a rich text's own (its control's box is empty), else the control's rectangle
std::array<int, 4> TextBox(const Shown& s)
{
    if (s.tb[2] > s.tb[0] && s.tb[3] > s.tb[1])
        return {s.tb[0], s.tb[1], s.tb[2], s.tb[3]};
    return {s.r[0], s.r[1], s.r[2], s.r[3]};
}

bool OnScreen(const Live& l, int w, int h)
{
    if (!l.projects)
        return false;
    const int cx = (l.r[0] + l.r[2]) / 2, cy = (l.r[1] + l.r[3]) / 2;
    return cx >= 0 && cy >= 0 && cx < w && cy < h;
}

bool ParseTrace(const std::string& path, Trace& t, std::string& err)
{
    std::string text;
    if (!ReadAll(path, text))
        return err = "cannot read " + path, false;
    std::unordered_map<u32, Live> live;
    std::istringstream in(text);
    std::string line;
    std::vector<std::string> pending;
    bool inFrame = false;
    int curTexts = -1; // the text set in force (a frame with no `K` line keeps the last one)
    auto closeFrame = [&]()
    {
        if (!inFrame)
            return;
        Frame& f = t.frames.back();
        f.texts = curTexts;
        for (const auto& kv : live)
            if (kv.second.drawn && OnScreen(kv.second, t.w, t.h))
            {
                const Live& l = kv.second;
                Shown s{l.inc, l.art, {l.r[0], l.r[1], l.r[2], l.r[3]}, {l.tb[0], l.tb[1], l.tb[2], l.tb[3]}, l.text, l.place};
                f.shown.push_back(s);
            }
    };
    auto rect = [](std::istringstream& a, Live& l)
    {
        std::string v[4];
        a >> v[0] >> v[1] >> v[2] >> v[3];
        l.projects = v[0] != "?";
        for (int i = 0; i < 4; ++i)
            l.r[i] = l.projects ? atoi(v[i].c_str()) : 0;
    };
    auto tbox = [](std::istringstream& a, Live& l)
    {
        std::string v;
        a >> v;
        sscanf_s(v.c_str(), "%d,%d,%d,%d", &l.tb[0], &l.tb[1], &l.tb[2], &l.tb[3]);
    };
    // position, box, matrix (format 2): the position and the matrix kept as the control's place when they changed
    auto place = [&t](std::istringstream& a, Live& l)
    {
        std::string p, b, m;
        a >> p >> b >> m;
        Place pl;
        sscanf_s(p.c_str(), "%f,%f,%f", &pl.pos[0], &pl.pos[1], &pl.pos[2]);
        sscanf_s(m.c_str(), "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f", &pl.m[0], &pl.m[1], &pl.m[2], &pl.m[3], &pl.m[4], &pl.m[5], &pl.m[6], &pl.m[7],
                 &pl.m[8], &pl.m[9], &pl.m[10], &pl.m[11]);
        if (l.place >= 0 && !memcmp(&t.places[l.place], &pl, sizeof pl))
            return;
        l.place = static_cast<int>(t.places.size());
        t.places.push_back(pl);
    };
    int version = 1;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        std::istringstream a(line.substr(2 < line.size() ? 2 : line.size()));
        const char k = line[0];
        if (line.rfind("uitrace ", 0) == 0)
        {
            sscanf_s(line.c_str(), "uitrace %d qpcfreq=%lld screen=%dx%d", &version, &t.freq, &t.w, &t.h);
            continue;
        }
        if (k == 'M')
            pending.push_back(line.substr(2));
        else if (k == 'F')
        {
            closeFrame();
            Frame f;
            a >> f.n >> f.qpc;
            f.marks.swap(pending);
            t.frames.push_back(std::move(f));
            inFrame = true;
        }
        else if (k == '+')
        {
            Incarnation inc;
            Live l;
            std::string sState, sDrawn, sArt, skip;
            a >> std::hex >> inc.ctl >> inc.parent >> inc.vt >> std::dec >> sState >> sDrawn >> sArt;
            if (version >= 2)
                a >> skip >> skip; // layer, help id
            l.state = strtoul(sState.c_str(), nullptr, 16), l.drawn = sDrawn == "1", l.art = strtoul(sArt.c_str(), nullptr, 16);
            rect(a, l);
            if (version >= 2)
            {
                place(a, l);
                tbox(a, l);
            }
            a >> inc.name;
            auto p = live.find(inc.parent);
            inc.path = (inc.parent && p != live.end() ? t.incs[p->second.inc].path + "/" : std::string()) + inc.name;
            l.inc = static_cast<int>(t.incs.size());
            t.incs.push_back(inc);
            live[inc.ctl] = l;
        }
        else if (k == '~')
        {
            u32 ctl = 0;
            std::string sState, sDrawn, sArt, skip;
            a >> std::hex >> ctl >> std::dec >> sState >> sDrawn >> sArt;
            if (version >= 2)
                a >> skip >> skip;
            auto it = live.find(ctl);
            if (it == live.end())
                continue;
            it->second.state = strtoul(sState.c_str(), nullptr, 16), it->second.drawn = sDrawn == "1";
            it->second.art = strtoul(sArt.c_str(), nullptr, 16);
            rect(a, it->second);
            if (version >= 2)
            {
                place(a, it->second);
                tbox(a, it->second);
            }
        }
        else if (k == 't') // t <ctl> <font entry> <fixed height> <colour> <string>: a text control's string
        {
            u32 ctl = 0;
            std::string font, fh, colour;
            a >> std::hex >> ctl >> std::dec >> font >> fh >> colour;
            auto it = live.find(ctl);
            if (it == live.end())
                continue;
            std::string s;
            std::getline(a, s);
            it->second.text = t.Intern(s.empty() ? s : s.substr(1));
        }
        else if (k == 'K' && inFrame)
        {
            if (line == "K ?")
                curTexts = -2;
            else
                curTexts = static_cast<int>(t.texts.size()), t.texts.emplace_back(), t.textStrings.emplace_back(), t.kit.emplace_back();
        }
        else if (k == 'P' && curTexts >= 0) // P <kind> <x0> <y0> <x1> <y1> <alpha %>: the rest of HUD 2's drawing (E1)
        {
            KitItem it;
            std::string kind;
            a >> kind >> it.r[0] >> it.r[1] >> it.r[2] >> it.r[3] >> it.alpha;
            it.kind = kind.empty() ? '?' : kind[0];
            t.kit[curTexts].push_back(it);
        }
        else if (k == 'T' && curTexts >= 0)
        {
            std::array<int, 4> r = {};
            a >> r[0] >> r[1] >> r[2] >> r[3];
            t.texts[curTexts].push_back(r);
            std::string s; // (E1: the string the box drew, after one space; a trace before E1 has none: -1)
            std::getline(a, s);
            t.textStrings[curTexts].push_back(s.empty() ? -1 : t.Intern(s.substr(1)));
        }
        else if (k == '-')
        {
            u32 ctl = 0;
            a >> std::hex >> ctl;
            live.erase(ctl);
        }
    }
    closeFrame();
    if (t.frames.empty())
        return err = "no frames in " + path, false;
    if (t.w <= 0 || t.h <= 0)
        return err = "no screen size in the trace's header", false;
    return true;
}

// ---- pictures
struct Grab
{
    std::string dir;
    std::vector<long long> qpc;
    int w = 0, h = 0, step = 1;
};
bool ReadGrab(const std::string& dir, Grab& g)
{
    std::string text;
    if (!ReadAll(dir + "\\qpc.txt", text))
        return false;
    g.dir = dir;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        size_t i = 0;
        long long q = 0;
        if (sscanf_s(line.c_str(), "%zu %lld", &i, &q) == 2)
            g.qpc.push_back(q);
    }
    return !g.qpc.empty();
}
// the share of the box's pixels (screen pixels, scaled to the picture) whose colour differs by more than `tol` in a channel
double DiffShare(const std::vector<u32>& a, const std::vector<u32>& b, int w, int h, int scale, const int r[4], int tol)
{
    const int x0 = std::max(0, r[0] / scale), y0 = std::max(0, r[1] / scale), x1 = std::min(w, r[2] / scale), y1 = std::min(h, r[3] / scale);
    long n = 0, d = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
        {
            const u32 p = a[static_cast<size_t>(y) * w + x], q = b[static_cast<size_t>(y) * w + x];
            ++n;
            for (int s = 0; s < 24; s += 8)
                if (abs(static_cast<int>((p >> s) & 0xFF) - static_cast<int>((q >> s) & 0xFF)) > tol)
                {
                    ++d;
                    break;
                }
        }
    return n ? static_cast<double>(d) / n : 0;
}
// a grabbed frame: the grabber's BMP, or the PNG the store's upkeep packed it into (classic\framestore.cpp)
bool ReadBmp(const std::string& path, int& w, int& h, std::vector<u32>& px)
{
    return classic::ReadFrame(path, px, w, h);
}
bool FrameThere(const std::string& path) { return !classic::FrameFound(path).empty(); }
std::string FrameFile(const Grab& g, int i)
{
    char n[32];
    sprintf_s(n, "\\f%03d.bmp", i);
    const std::string found = classic::FrameFound(g.dir + n); // (or its PNG, packed by the store's upkeep)
    return found.empty() ? g.dir + n : found;
}
// the picture of trace frame `f`: the first Present after its UI pass began and before the next frame's
int PictureOf(const Grab& g, const Trace& t, size_t f)
{
    const long long q0 = t.frames[f].qpc, q1 = f + 1 < t.frames.size() ? t.frames[f + 1].qpc : q0 + t.freq;
    for (size_t i = 0; i < g.qpc.size(); ++i)
        if (g.qpc[i] > q0 && g.qpc[i] <= q1)
            return static_cast<int>(i);
    return -1;
}
// a sheet: the flagged frame and the settled one side by side, the boxes outlined (magenta), written as PNG
void Outline(std::vector<u32>& px, int w, int h, int scale, const int r[4], int xo, int sheetW)
{
    const int x0 = std::max(0, r[0] / scale), y0 = std::max(0, r[1] / scale), x1 = std::min(w - 1, r[2] / scale), y1 = std::min(h - 1, r[3] / scale);
    for (int x = x0; x <= x1; ++x)
        px[static_cast<size_t>(y0) * sheetW + xo + x] = px[static_cast<size_t>(y1) * sheetW + xo + x] = 0xFFFF00FF;
    for (int y = y0; y <= y1; ++y)
        px[static_cast<size_t>(y) * sheetW + xo + x0] = px[static_cast<size_t>(y) * sheetW + xo + x1] = 0xFFFF00FF;
}
// a judging for the window (watch_view.h): nothing is written into the run (its pages, sheets and per-frame numbers stand as
// the command wrote them)
bool g_dry = false;
bool WriteRun(const std::string& path, const std::string& data) { return g_dry || fldl::WriteFile(path, data); }
bool Sheet(const std::string& path, const std::vector<u32>& a, const std::vector<u32>& b, int w, int h, int scale, const std::vector<std::array<int, 4>>& boxes,
           const char* comment = "FLvibed private: game pictures")
{
    if (g_dry)
        return false;
    const int sw = w * 2 + 8;
    std::vector<u32> px(static_cast<size_t>(sw) * h, 0xFF202020);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            px[static_cast<size_t>(y) * sw + x] = a[static_cast<size_t>(y) * w + x] | 0xFF000000;
            px[static_cast<size_t>(y) * sw + w + 8 + x] = b[static_cast<size_t>(y) * w + x] | 0xFF000000;
        }
    for (const auto& r : boxes)
        Outline(px, w, h, scale, r.data(), 0, sw), Outline(px, w, h, scale, r.data(), w + 8, sw);
    return fldl::WriteFile(path, fldl::PngBytes(sw, h, px, comment));
}

struct Finding
{
    std::string tag, rule, path, what;
    std::string root, parent; // grouping: the control the line stands for ("<parent>/*" for a group of siblings), its parent's path
    int count = 1;            // controls the line stands for
    bool placeOnly = false;   // flagged for its place alone (T1 when it stands there fewer than 3 frames)
    size_t first = 0, last = 0; // trace frame indices
    u32 frameN0 = 0, frameN1 = 0;
    int r[4] = {};
    int rc[4] = {}; // the control's own rectangle (the window's place when r, a rich text's box, is not a place on the screen)
    int picture = -1;
    std::string sheet;
};
std::string Key(const Finding& f) { return f.tag + "\t" + f.rule + "\t" + f.path; }

struct Transition
{
    std::string tag;
    size_t begin = 0, end = 0; // frame indices: the action's first frame, the end mark's frame
};

// ---- engine runs (`--engine`, audit 332_): no picture from the game. T7 compares the strings the texts drew (the trace's T lines and
// the text controls' t lines) instead of pixels; the flagged frames are drawn natively from the records (classic\records.h)
struct TextAt
{
    std::array<int, 4> r;
    int s;     // an index into Trace::strings, -1 none
    bool hud2; // HUD 2's own (the K / T lines); else a game text control, drawn under HUD 2's glass
};
// a frame's texts: HUD 2's boxes and the game's text controls drawn, each with its string (-1: a rich text, whose string the record
// lacks: its box still counts as a place the page draws a text at, as the pixel rule's boxes)
std::vector<TextAt> TextsOf(const Trace& t, const Frame& f)
{
    std::vector<TextAt> out;
    if (f.texts >= 0)
        for (size_t i = 0; i < t.texts[f.texts].size(); ++i)
            out.push_back({t.texts[f.texts][i], i < t.textStrings[f.texts].size() ? t.textStrings[f.texts][i] : -1, true});
    for (const Shown& s : f.shown)
    {
        const u32 vt = t.incs[s.inc].vt;
        if (vt == kVtText || vt == kVtTitleText || vt == kVtTextEdit)
            out.push_back({TextBox(s), s.text, false});
    }
    return out;
}
bool SameBox(const std::array<int, 4>& a, const std::array<int, 4>& b)
{
    return abs(a[0] - b[0]) <= 2 && abs(a[1] - b[1]) <= 2 && abs(a[2] - b[2]) <= 2 && abs(a[3] - b[3]) <= 2;
}
// 0 = no text in that place, 1 = one there draws the string, -1 = texts there, none draws it
int StringThere(const std::vector<TextAt>& texts, const TextAt& b)
{
    int there = 0;
    for (const TextAt& x : texts)
        if (SameBox(x.r, b.r))
        {
            if (x.s == b.s)
                return 1;
            there = -1;
        }
    return there;
}
// HUD 2's other drawing (plates, shapes, glyphs, icons, arcs) that overlaps a box: what is drawn around and behind a text
std::vector<KitItem> ItemsAt(const Trace& t, const Frame& f, const std::array<int, 4>& r)
{
    std::vector<KitItem> out;
    if (f.texts >= 0 && static_cast<size_t>(f.texts) < t.kit.size())
        for (const KitItem& k : t.kit[f.texts])
            if (k.r[0] < r[2] && r[0] < k.r[2] && k.r[1] < r[3] && r[1] < k.r[3])
                out.push_back(k);
    return out;
}
// How much of a text's box the drawing around it changes, as a share of the box (the pixel rule's "12 % of its pixels off by more
// than 40 of 255", on the records): the box sampled every 2 px; a point differs when the strings drawn over it differ (a text whose
// string the record lacks counts as its place only) or its layers of HUD 2's other drawing do (each item's kind and alpha: a layer
// with no twin of its kind within 15 % alpha)
struct Drawing // what a frame draws in a region, from the records
{
    std::vector<TextAt> texts;
    std::vector<KitItem> items;
};
Drawing DrawingAt(const Trace& t, const Frame& f, const std::vector<TextAt>& texts, const std::array<int, 4>& r)
{
    Drawing d;
    for (const TextAt& x : texts)
        if (x.hud2 && x.r[0] < r[2] && r[0] < x.r[2] && x.r[1] < r[3] && r[1] < x.r[3]) // (HUD 2's texts: what shows over the game's)
            d.texts.push_back(x);
    d.items = ItemsAt(t, f, r);
    return d;
}
double DrawnDiff(const Drawing& now, const Drawing& settled, const std::array<int, 4>& box)
{
    // the layers over a point: each item's kind and alpha (not summed: the records carry no colour, so a highlight over a plate of
    // alpha 100 would vanish in a capped sum)
    auto cover = [](const std::vector<KitItem>& items, int x, int y)
    {
        std::vector<std::pair<char, int>> c;
        for (const KitItem& k : items)
            if (x >= k.r[0] && x < k.r[2] && y >= k.r[1] && y < k.r[3])
                c.push_back({k.kind, k.alpha});
        std::sort(c.begin(), c.end());
        return c;
    };
    auto sameLayers = [](std::vector<std::pair<char, int>> a, const std::vector<std::pair<char, int>>& b)
    {
        if (a.size() != b.size())
            return false;
        for (const auto& l : b) // each layer's twin: the same kind, alpha within 15 % (the pixel rule's 40 of 255)
        {
            auto it = std::find_if(a.begin(), a.end(), [&](const std::pair<char, int>& m) { return m.first == l.first && abs(m.second - l.second) <= 15; });
            if (it == a.end())
                return false;
            a.erase(it);
        }
        return true;
    };
    auto strings = [](const std::vector<TextAt>& texts, int x, int y)
    {
        std::vector<int> s;
        for (const TextAt& k : texts)
            if (x >= k.r[0] && x < k.r[2] && y >= k.r[1] && y < k.r[3])
                s.push_back(k.s);
        std::sort(s.begin(), s.end());
        s.erase(std::unique(s.begin(), s.end()), s.end());
        return s;
    };
    int points = 0, differ = 0;
    for (int y = box[1]; y < box[3]; y += 2)
        for (int x = box[0]; x < box[2]; x += 2)
        {
            ++points;
            differ += strings(now.texts, x, y) != strings(settled.texts, x, y) || !sameLayers(cover(now.items, x, y), cover(settled.items, x, y));
        }
    return points ? static_cast<double>(differ) / points : 0;
}
bool AnyTextThere(const std::vector<TextAt>& texts, const std::array<int, 4>& r)
{
    for (const TextAt& x : texts)
        if (SameBox(x.r, r))
            return true;
    return false;
}
std::string Short(const std::string& s)
{
    return s.size() > 48 ? s.substr(0, 45) + "..." : s;
}
// T7 on strings: an open's page shows, in a place its settled screen draws a text at, another string than the settled one
void TextT7(const Trace& t, const Transition& tr, std::vector<Finding>& found, std::vector<std::string>& notes, const std::string& run)
{
    if (tr.tag.rfind("open_", 0) != 0)
        return;
    const size_t settledF = tr.end - 1;
    std::vector<TextAt> boxes = TextsOf(t, t.frames[settledF]);
    const std::vector<TextAt> before = TextsOf(t, t.frames[tr.begin - 1]);
    boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [&](const TextAt& b)
                               {
                                   if (b.r[2] - b.r[0] < 4 || b.r[3] - b.r[1] < 4)
                                       return true;
                                   for (const TextAt& x : before) // (the room bar's words, the prompts: the room before drew them there)
                                       if (SameBox(x.r, b.r))
                                           return true;
                                   return false;
                               }),
                boxes.end());
    if (boxes.empty())
    {
        notes.push_back(tr.tag + ": no text box at the settled end (T7 not judged)");
        return;
    }
    const Frame& settled = t.frames[settledF];
    const std::vector<TextAt> settledTexts = TextsOf(t, settled);
    std::vector<Drawing> around; // what the settled page draws in each text's box
    for (const TextAt& b : boxes)
        around.push_back(DrawingAt(t, settled, settledTexts, b.r));
    if (settledF >= tr.begin + 6) // a text that still changes at the end (a ticker, a counter, a fade): left out
    {
        const Frame& e = t.frames[settledF - 6];
        const std::vector<TextAt> early = TextsOf(t, e);
        const size_t was = boxes.size();
        for (size_t bi = boxes.size(); bi-- > 0;)
            if (AnyTextThere(early, boxes[bi].r) && DrawnDiff(DrawingAt(t, e, early, boxes[bi].r), around[bi], boxes[bi].r) >= 0.12)
                boxes.erase(boxes.begin() + bi), around.erase(around.begin() + bi);
        if (boxes.size() != was)
            notes.push_back(tr.tag + ": " + std::to_string(was - boxes.size()) + " text box(es) still changing at the settled end, left out of T7");
    }
    std::string diag = "# " + std::to_string(boxes.size()) + " text boxes of the settled page (trace frame " + std::to_string(t.frames[settledF].n) +
                       ") judged\nframe\ttexts differing\tworst share\tits text\tfirst\n";
    Finding t7;
    bool any = false;
    for (size_t f = tr.begin; f < settledF; ++f)
    {
        const std::vector<TextAt> here = TextsOf(t, t.frames[f]);
        int n = 0;
        std::string first, worstText;
        double worst = 0;
        for (size_t bi = 0; bi < boxes.size(); ++bi)
        {
            const TextAt& b = boxes[bi];
            if (!AnyTextThere(here, b.r)) // (not drawn here yet: the page settling, not a wrong text)
                continue;
            const double share = DrawnDiff(DrawingAt(t, t.frames[f], here, b.r), around[bi], b.r);
            const std::string name = b.s >= 0 ? t.strings[b.s] : std::string("(a rich text)");
            if (share > worst)
                worst = share, worstText = name;
            if (share < 0.12)
                continue;
            char pct[32];
            sprintf_s(pct, "%.0f %%", 100 * share);
            std::string why = "differs in " + std::string(pct) + " of the box of '" + Short(name) + "'";
            for (const TextAt& x : here)
                if (x.s >= 0 && x.r[0] < b.r[2] && b.r[0] < x.r[2] && x.r[1] < b.r[3] && b.r[1] < x.r[3] && !AnyTextThere(settledTexts, x.r))
                {
                    why += ": '" + Short(t.strings[x.s]) + "' drawn there";
                    break;
                }
            if (!n++)
            {
                first = why;
                if (!any)
                {
                    t7.what = "a text box of the settled page, drawn in its place, " + why + " (the records' drawing, not pixels)";
                    memcpy(t7.r, b.r.data(), sizeof t7.r);
                }
            }
        }
        char d[96];
        sprintf_s(d, "%u\t%d\t%.3f\t", t.frames[f].n, n, worst);
        diag += d + Short(worstText) + "\t" + first + "\n";
        if (n)
        {
            if (!any)
                t7.first = f;
            t7.last = f, any = true;
        }
    }
    WriteRun(run + "\\t7_" + tr.tag + ".tsv", diag);
    if (any)
    {
        t7.tag = tr.tag, t7.rule = "T7", t7.path = "(text boxes)";
        found.push_back(t7);
    }
}

// The engine's report (core\host\engine.cpp): the session's model load order and which file each holder loaded when
struct EngineModels
{
    std::vector<std::string> loads;
    std::unordered_map<u32, std::vector<std::pair<long long, std::string>>> byHolder; // holder -> (stamp, file), in order
};
bool ReadEngineModels(const std::string& path, EngineModels& m)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char line[1024];
    while (fgets(line, sizeof line, f))
    {
        if (line[0] != 'h' && line[0] != 'l')
            continue;
        if (line[1] != ' ')
            continue;
        std::string s(line + 2);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
            s.pop_back();
        if (line[0] == 'l')
            m.loads.push_back(s);
        else
        {
            long long q = 0;
            unsigned holder = 0;
            char rest[900] = {};
            if (sscanf_s(s.c_str(), "%lld %x %899[^\n]", &q, &holder, rest, static_cast<unsigned>(sizeof rest)) == 3)
            {
                std::string file = rest;
                m.byHolder[holder].push_back({q, file.substr(0, file.find('|'))});
            }
        }
    }
    fclose(f);
    return true;
}
std::string ModelAt(const EngineModels& m, u32 holder, long long qpc)
{
    auto it = m.byHolder.find(holder);
    if (it == m.byHolder.end())
        return "";
    std::string file;
    for (const auto& e : it->second)
        if (e.first <= qpc)
            file = e.second;
    return file;
}
// one run judged for the window (watch_view.h): the trace, its transitions, the findings, the notes
struct Judged
{
    Trace t;
    std::vector<Transition> trs;
    std::vector<Finding> found;
    std::vector<std::string> notes;
    bool engine = false;
    int exit = 0;
    std::string error;
};
} // namespace

int Agree(const std::string& run, const std::string& other);
int JudgeAll(const std::string& run, Trace& t, bool engine, const std::string& install, Judged* into);

int Main(int argc, char** argv)
{
    if (argc < 3)
        return fprintf(stderr, "usage: flbench watch <run folder> [--agree <other run folder>]\n"), 1;
    const std::string run = argv[2];
    std::string other;
    for (int i = 3; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--agree")
            other = argv[i + 1];
    if (!other.empty())
        return Agree(run, other);
    // --engine: a run of the silent engine (tools\bench\engine\e1_walk.ps1): no game pictures; --install <game folder>: draw the
    // flagged frames natively from the records (the engine's engine.txt names each holder's model)
    bool engine = false;
    std::string install;
    for (int i = 3; i < argc; ++i)
    {
        engine = engine || std::string(argv[i]) == "--engine";
        if (std::string(argv[i]) == "--install" && i + 1 < argc)
            install = argv[i + 1];
    }
    // a run whose frames were deleted (watch.ps1 without -KeepFrames) stands as judged then: judged again it would lose T7 and its pictures
    bool frameQuery = false;
    for (int i = 3; i < argc; ++i)
        frameQuery = frameQuery || std::string(argv[i]) == "--frame";
    if (!frameQuery && !engine)
    {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((run + "\\grab_*").c_str(), &fd);
        bool pruned = false;
        for (bool more = h != INVALID_HANDLE_VALUE; more && !pruned; more = FindNextFileA(h, &fd) != 0)
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !FrameThere(run + "\\" + fd.cFileName + "\\f000.bmp"))
                pruned = true;
        if (h != INVALID_HANDLE_VALUE)
            FindClose(h);
        if (pruned)
            return fprintf(stderr, "flbench watch: the run's frames are deleted: its findings.md stands as judged then (watch.ps1 -KeepFrames keeps them)\n"), 6;
    }
    Trace t;
    std::string err;
    if (!ParseTrace(run + "\\uitrace.txt", t, err))
        return fprintf(stderr, "flbench watch: cannot judge: %s\n", err.c_str()), 6;
    for (int i = 3; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "--frame") // one traced frame as the UI pass drew it: every drawn control on the screen, HUD 2's text boxes
        {
            const u32 n = static_cast<u32>(atoi(argv[i + 1]));
            for (const Frame& f : t.frames)
                if (f.n == n)
                {
                    printf("frame %u qpc %lld: %zu drawn controls on the screen\n", f.n, f.qpc, f.shown.size());
                    for (const Shown& s : f.shown)
                        printf("  %08X art=%08X %d %d %d %d %s\n", t.incs[s.inc].vt, s.art, s.r[0], s.r[1], s.r[2], s.r[3], t.incs[s.inc].path.c_str());
                    if (f.texts >= 0)
                    {
                        for (size_t k = 0; k < t.texts[f.texts].size(); ++k)
                        {
                            const auto& r = t.texts[f.texts][k];
                            const int s = k < t.textStrings[f.texts].size() ? t.textStrings[f.texts][k] : -1;
                            printf("  text %d %d %d %d %s\n", r[0], r[1], r[2], r[3], s >= 0 ? t.strings[s].c_str() : "");
                        }
                        for (const KitItem& k : t.kit[f.texts]) // (HUD 2's other drawing, E1)
                            printf("  drawn %c %d %d %d %d alpha %d %%\n", k.kind, k.r[0], k.r[1], k.r[2], k.r[3], k.alpha);
                    }
                    return 0;
                }
            return fprintf(stderr, "flbench watch: no frame %u in the trace\n", n), 1;
        }
    return JudgeAll(run, t, engine, install, nullptr);
}

// the judging of a parsed trace: every marked transition by T2 / T1 / T7; the run's page, keys and sheets written (out null: the
// command), or the findings handed to the window with nothing written (out set: watch_view.h)
int JudgeAll(const std::string& run, Trace& t, bool engine, const std::string& install, Judged* into)
{
    g_dry = into != nullptr;
    struct DryEnds
    {
        ~DryEnds() { g_dry = false; }
    } dryEnds;
    // the transitions
    std::vector<Transition> trs;
    std::map<std::string, size_t> open;
    for (size_t i = 0; i < t.frames.size(); ++i)
        for (const std::string& m : t.frames[i].marks)
        {
            if (m.rfind("begin ", 0) == 0)
                open[m.substr(6)] = i;
            else if (m.rfind("end ", 0) == 0 && open.count(m.substr(4)))
                trs.push_back({m.substr(4), open[m.substr(4)], i}), open.erase(m.substr(4));
        }
    if (trs.empty())
        return fprintf(stderr, "flbench watch: cannot judge: no marked transition in the trace\n"), 6;
    constexpr size_t kRef = 10; // frames of each settled end
    std::vector<Finding> found;
    std::vector<std::string> notes;
    for (const Transition& tr : trs)
    {
        if (tr.begin < kRef || tr.end < tr.begin + kRef + 1)
        {
            notes.push_back(tr.tag + ": too short to judge");
            continue;
        }
        // the settled ends: what each shows, and whether its art stands taken away there
        std::map<std::string, bool> ref; // path -> drawn with its art taken away in every frame it was drawn at the ends
        std::map<std::string, std::vector<std::array<int, 2>>> places; // path -> the centres it is drawn at, at the ends
        auto take = [&](size_t a, size_t b)
        {
            for (size_t f = a; f < b; ++f)
                for (const Shown& s : t.frames[f].shown)
                {
                    const std::string& p = t.incs[s.inc].path;
                    auto it = ref.find(p);
                    const bool taken = s.art == kArtTaken;
                    if (it == ref.end())
                        ref[p] = taken;
                    else
                        it->second = it->second && taken;
                    places[p].push_back({(s.r[0] + s.r[2]) / 2, (s.r[1] + s.r[3]) / 2});
                }
        };
        auto elsewhere = [&](const std::string& p, const Shown& s)
        {
            const int cx = (s.r[0] + s.r[2]) / 2, cy = (s.r[1] + s.r[3]) / 2;
            for (const auto& c : places[p])
                if (abs(c[0] - cx) <= 8 && abs(c[1] - cy) <= 8)
                    return false;
            return true;
        };
        take(tr.begin - kRef, tr.begin);
        take(tr.end - kRef, tr.end);
        // T2 / T1: runs of frames in which a path shows in a state neither end shows
        std::map<std::string, Finding> runs;
        auto flush = [&](const std::string& p)
        {
            Finding& f = runs[p];
            const size_t n = f.last - f.first + 1;
            f.rule = n < 3 ? "T1+T2" : "T2";
            if (!f.placeOnly || n < 3) // (a place of its own for 3 frames or more is a slide: T1 only judges the place)
            {
                if (f.placeOnly)
                    f.rule = "T1";
                found.push_back(f);
            }
            runs.erase(p);
        };
        for (size_t f = tr.begin; f < tr.end - kRef; ++f)
        {
            std::set<std::string> now;
            for (const Shown& s : t.frames[f].shown)
            {
                const Incarnation& inc = t.incs[s.inc];
                if (inc.name.rfind("FLvibed", 0) == 0) // FLvibed's own controls (its click box, its buttons): HUD 2's, not the game's
                    continue;
                auto r = ref.find(inc.path);
                std::string what;
                if (r == ref.end())
                    what = "drawn; neither settled end draws it";
                else if (r->second && s.art != kArtTaken)
                    what = "drawn with its art; both settled ends take its art away";
                else if ((inc.vt == kVtText || inc.vt == kVtTitleText || inc.vt == kVtTextEdit) && elsewhere(inc.path, s)) // (a text: what it draws is
                                                                                                                         // its string; a mesh or a scroll
                                                                                                                         // bar drawn elsewhere showed nothing)
                {
                    char w[96];
                    sprintf_s(w, "drawn at (%d, %d), a place neither settled end draws it at", (s.r[0] + s.r[2]) / 2, (s.r[1] + s.r[3]) / 2);
                    what = w;
                }
                else
                    continue;
                now.insert(inc.path);
                auto it = runs.find(inc.path);
                if (it == runs.end())
                {
                    Finding x;
                    x.tag = tr.tag, x.path = inc.path, x.what = what, x.first = x.last = f;
                    x.placeOnly = what.rfind("drawn at (", 0) == 0;
                    const std::array<int, 4> box = TextBox(s); // (a rich text by its own box: its control's is empty)
                    memcpy(x.r, box.data(), sizeof(x.r));
                    memcpy(x.rc, s.r, sizeof(x.rc));
                    char vt[16];
                    sprintf_s(vt, "%08X", inc.vt);
                    x.what += std::string(" (vt ") + vt + ")";
                    runs[inc.path] = x;
                }
                else
                    it->second.last = f;
            }
            std::vector<std::string> gone;
            for (const auto& kv : runs)
                if (!now.count(kv.first))
                    gone.push_back(kv.first);
            for (const std::string& p : gone)
                flush(p);
        }
        std::vector<std::string> left;
        for (const auto& kv : runs)
            left.push_back(kv.first);
        for (const std::string& p : left)
            flush(p);
        // a control on its own beat through the transition is the game's blink (watch_blink.h): its runs are no findings
        {
            std::map<std::string, std::vector<benchblink::Run>> beat;
            for (const Finding& f : found)
                if (f.tag == tr.tag && f.what.rfind("drawn; neither", 0) == 0)
                    beat[f.path].push_back({f.first, f.last});
            for (auto& kv : beat)
            {
                std::sort(kv.second.begin(), kv.second.end(), [](const benchblink::Run& a, const benchblink::Run& b) { return a.first < b.first; });
                if (!benchblink::IsBlink(kv.second))
                    continue;
                const benchblink::Run& r0 = kv.second[0];
                const std::string n = benchfmt::Fmt("%s: %s blinks (%zu runs of %zu frames, every %zu frames): the game's own beat, not judged", tr.tag.c_str(),
                                                    kv.first.c_str(), kv.second.size(), r0.last - r0.first + 1, kv.second[1].first - r0.first);
                notes.push_back(n);
                found.erase(std::remove_if(found.begin(), found.end(),
                                           [&](const Finding& f) { return f.tag == tr.tag && f.path == kv.first && f.what.rfind("drawn; neither", 0) == 0; }),
                            found.end());
            }
        }
        // one finding a window: a flagged control's flagged children (same frames) fold into it; flagged siblings with no flagged parent
        // (same frames) into one line under their parent
        {
            std::vector<Finding> mine, rest;
            for (Finding& f : found)
                (f.tag == tr.tag ? mine : rest).push_back(f);
            std::sort(mine.begin(), mine.end(), [](const Finding& a, const Finding& b) { return a.path < b.path; });
            std::vector<Finding> out;
            for (const Finding& f : mine)
            {
                bool folded = false;
                for (Finding& o : out)
                    if (o.first == f.first && o.last == f.last && f.path.rfind(o.root + "/", 0) == 0)
                    {
                        ++o.count, folded = true;
                        break;
                    }
                if (folded)
                    continue;
                const size_t cut = f.path.find_last_of('/');
                const std::string parent = cut == std::string::npos ? std::string() : f.path.substr(0, cut);
                for (Finding& o : out)
                    if (o.first == f.first && o.last == f.last && !parent.empty() && o.parent == parent && o.root != o.path)
                    {
                        o.path += ", " + f.path.substr(cut + 1), ++o.count, folded = true;
                        break;
                    }
                    else if (o.first == f.first && o.last == f.last && !parent.empty() && o.parent == parent && o.root == o.path && o.count == 1 &&
                             o.path.rfind(parent + "/", 0) == 0)
                    {
                        // a second sibling: the line becomes the parent's group
                        o.path = parent + "/{" + o.path.substr(cut + 1) + ", " + f.path.substr(cut + 1), o.root = parent + "/*", ++o.count, folded = true;
                        break;
                    }
                if (folded)
                    continue;
                Finding n = f;
                n.root = f.path, n.parent = parent, n.count = 1;
                out.push_back(n);
            }
            for (Finding& o : out)
                if (o.root.size() > 2 && o.root.compare(o.root.size() - 2, 2, "/*") == 0)
                    o.path += "}";
            rest.insert(rest.end(), out.begin(), out.end());
            found.swap(rest);
        }
        if (engine) // (no picture from the game: T7 on the strings; the sheets are drawn natively below)
        {
            TextT7(t, tr, found, notes, run);
            continue;
        }
        // T7: from the first frame the drawn set equals the settled end's, pictures against the settled picture inside the page
        Grab g;
        if (!ReadGrab(run + "\\grab_" + tr.tag, g))
            continue;
        // the settled picture: the last grabbed frame inside the transition
        int settledPic = -1;
        size_t settledF = 0;
        for (size_t f = tr.end; f-- > tr.begin && settledPic < 0;)
            if ((settledPic = PictureOf(g, t, f)) >= 0)
                settledF = f;
        std::vector<u32> sp;
        int pw = 0, ph = 0;
        if (settledPic < 0 || !ReadBmp(FrameFile(g, settledPic), pw, ph, sp))
        {
            notes.push_back(tr.tag + ": no settled picture (the grab ended before the screen settled)");
            continue;
        }
        g.w = pw, g.h = ph, g.step = std::max(1, t.w / pw);
        // sheets for this transition's T1 / T2 findings: each flagged picture once, beside the settled picture, every flagged box on it
        std::map<int, std::vector<std::array<int, 4>>> sheets;
        for (Finding& f : found)
            if (f.tag == tr.tag && (f.picture = PictureOf(g, t, f.first)) >= 0)
                sheets[f.picture].push_back({f.r[0], f.r[1], f.r[2], f.r[3]});
        for (const auto& kv : sheets)
        {
            std::vector<u32> fp;
            int w2 = 0, h2 = 0;
            const std::string n = benchfmt::Fmt("find_%s_f%03d.png", tr.tag.c_str(), kv.first);
            if (ReadBmp(FrameFile(g, kv.first), w2, h2, fp) && w2 == pw && h2 == ph && Sheet(run + "\\" + n, fp, sp, pw, ph, g.step, kv.second))
                for (Finding& f : found)
                    if (f.tag == tr.tag && f.picture == kv.first)
                        f.sheet = n;
        }
        if (tr.tag.rfind("open_", 0) != 0)
            continue;
        // the text boxes of the settled screen: HUD 2's texts drawn there (the trace's K / T lines) and the game's text controls drawn there
        std::vector<std::array<int, 4>> boxes;
        const int ts = t.frames[settledF].texts;
        if (ts >= 0)
            boxes = t.texts[ts];
        for (const Shown& s : t.frames[settledF].shown)
        {
            const u32 vt = t.incs[s.inc].vt;
            if (vt == kVtText || vt == kVtTitleText || vt == kVtTextEdit)
                boxes.push_back(TextBox(s));
        }
        // the page's own texts: not the ones the room before already drew in the same place (the room bar's words, the prompts)
        std::vector<std::array<int, 4>> before;
        {
            const Frame& b = t.frames[tr.begin - 1];
            if (b.texts >= 0)
                before = t.texts[b.texts];
            for (const Shown& s : b.shown)
            {
                const u32 vt = t.incs[s.inc].vt;
                if (vt == kVtText || vt == kVtTitleText || vt == kVtTextEdit)
                    before.push_back(TextBox(s));
            }
        }
        auto same = [](const std::array<int, 4>& a, const std::array<int, 4>& b)
        { return abs(a[0] - b[0]) <= 2 && abs(a[1] - b[1]) <= 2 && abs(a[2] - b[2]) <= 2 && abs(a[3] - b[3]) <= 2; };
        boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [&](const std::array<int, 4>& r)
                                   {
                                       if ((r[2] - r[0]) / g.step < 4 || (r[3] - r[1]) / g.step < 4)
                                           return true;
                                       for (const auto& b : before)
                                           if (same(r, b))
                                               return true;
                                       return false;
                                   }),
                    boxes.end());
        if (boxes.empty())
        {
            notes.push_back(tr.tag + (ts == -2 ? ": HUD 2's texts not whole in the trace (another recorder held the kit)" : ": no text box at the settled end") +
                            " (T7 not judged)");
            continue;
        }
        // a text that still moves at the end (a ticker, a marquee the kit does not mark): off 6 frames before the settled picture too: left out
        {
            const int early = settledF >= 6 ? PictureOf(g, t, settledF - 6) : -1;
            std::vector<u32> ep;
            int w2 = 0, h2 = 0;
            if (early >= 0 && ReadBmp(FrameFile(g, early), w2, h2, ep) && w2 == pw && h2 == ph)
            {
                const size_t was = boxes.size();
                boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [&](const std::array<int, 4>& r)
                                           { return DiffShare(ep, sp, pw, ph, g.step, r.data(), 40) >= 0.12; }),
                            boxes.end());
                if (boxes.size() != was)
                    notes.push_back(tr.tag + ": " + std::to_string(was - boxes.size()) + " text box(es) still moving at the settled end, left out of T7");
            }
        }
        // a box differs in a frame when 12 % or more of its pixels are off the settled picture by more than 40 in a channel
        std::string diag = "frame\tpicture\tboxes differing\tworst share\n";
        Finding t7;
        bool any = false;
        double worst = 0;
        int worstPic = -1;
        std::vector<std::array<int, 4>> worstBoxes;
        for (size_t f = tr.begin; f < settledF; ++f)
        {
            const int pic = PictureOf(g, t, f);
            std::vector<u32> fp;
            int w2 = 0, h2 = 0;
            if (pic < 0 || !ReadBmp(FrameFile(g, pic), w2, h2, fp) || w2 != pw || h2 != ph)
                continue;
            // only the settled boxes this frame draws too, in the same place (a text not drawn yet is a settle, not a wrong text)
            std::vector<std::array<int, 4>> here;
            if (t.frames[f].texts >= 0)
                here = t.texts[t.frames[f].texts];
            for (const Shown& s : t.frames[f].shown)
            {
                const u32 vt = t.incs[s.inc].vt;
                if (vt == kVtText || vt == kVtTitleText || vt == kVtTextEdit)
                    here.push_back(TextBox(s));
            }
            auto drawnHere = [&](const std::array<int, 4>& b)
            {
                for (const auto& h : here)
                    if (abs(h[0] - b[0]) <= 2 && abs(h[1] - b[1]) <= 2 && abs(h[2] - b[2]) <= 2 && abs(h[3] - b[3]) <= 2)
                        return true;
                return false;
            };
            std::vector<std::array<int, 4>> differ;
            double most = 0;
            for (const auto& b : boxes)
            {
                if (!drawnHere(b))
                    continue;
                const double share = DiffShare(fp, sp, pw, ph, g.step, b.data(), 40);
                most = std::max(most, share);
                if (share >= 0.12)
                    differ.push_back(b);
            }
            char d[96];
            sprintf_s(d, "%u\t%d\t%zu\t%.3f\n", t.frames[f].n, pic, differ.size(), most);
            diag += d;
            if (!differ.empty())
            {
                if (!any)
                    t7.first = f;
                t7.last = f, any = true;
                if (most > worst)
                    worst = most, worstPic = pic, worstBoxes = differ;
            }
        }
        WriteRun(run + "\\t7_" + tr.tag + ".tsv", diag);
        if (any)
        {
            t7.tag = tr.tag, t7.rule = "T7", t7.path = "(text boxes)", t7.picture = worstPic;
            char w[160];
            sprintf_s(w, "a text box of the settled page, drawn in its place, differs from its settled picture: up to %.0f %% of its pixels", worst * 100);
            t7.what = w;
            std::vector<u32> fp;
            int w2 = 0, h2 = 0;
            if (ReadBmp(FrameFile(g, worstPic), w2, h2, fp))
            {
                const std::string n = benchfmt::Fmt("find_%s_f%03d_t7.png", tr.tag.c_str(), worstPic);
                t7.sheet = n;
                Sheet(run + "\\" + n, fp, sp, pw, ph, g.step, worstBoxes);
            }
            found.push_back(t7);
        }
    }
    // engine runs: each flagged frame drawn natively from its records beside the transition's settled frame (the art only: no text, icon
    // or 3D view; "native, not proven")
    std::string drawn = "none (no --install)";
    if (engine && !install.empty() && !g_dry)
    {
        EngineModels models;
        classic::RecordDrawer dr;
        std::string why;
        if (!ReadEngineModels(run + "\\engine.txt", models))
            drawn = "none (no engine.txt)";
        else if (!dr.Open(install, models.loads, t.w, t.h, why))
            drawn = "none (" + why + ")";
        else
        {
            std::map<size_t, std::vector<u32>> pics;
            std::string report;
            int made = 0;
            auto picture = [&](size_t fi) -> const std::vector<u32>*
            {
                auto it = pics.find(fi);
                if (it != pics.end())
                    return &it->second;
                const Frame& fr = t.frames[fi];
                std::vector<const Shown*> order;
                for (const Shown& s : fr.shown)
                    if (s.art != kArtTaken && s.place >= 0)
                        order.push_back(&s);
                std::sort(order.begin(), order.end(), [](const Shown* a, const Shown* b) { return a->inc < b->inc; }); // (the tree's order)
                std::vector<classic::RecordControl> ks;
                for (const Shown* s : order)
                {
                    const Incarnation& inc = t.incs[s->inc];
                    classic::RecordControl k;
                    k.model = ModelAt(models, inc.ctl + 0x80, fr.qpc);
                    if (k.model.empty())
                        continue;
                    k.name = inc.path;
                    memcpy(k.m, t.places[s->place].m, sizeof k.m);
                    memcpy(k.pos, t.places[s->place].pos, sizeof k.pos);
                    ks.push_back(k);
                }
                std::vector<u32> px;
                if (!dr.Draw(ks, 0x101010, px, report))
                    return nullptr;
                return &(pics[fi] = std::move(px));
            };
            std::map<std::pair<std::string, size_t>, std::vector<Finding*>> sheets; // (transition, flagged frame) -> its findings
            for (Finding& f : found)
                sheets[{f.tag, f.first}].push_back(&f);
            for (auto& kv : sheets)
            {
                const Transition* tr = nullptr;
                for (const Transition& x : trs)
                    if (x.tag == kv.first.first)
                        tr = &x;
                if (!tr)
                    continue;
                const std::vector<u32>* a = picture(kv.first.second);
                const std::vector<u32>* b = picture(tr->end - 1);
                if (!a || !b)
                    continue;
                std::vector<std::array<int, 4>> boxes;
                for (Finding* f : kv.second)
                    boxes.push_back({f->r[0], f->r[1], f->r[2], f->r[3]});
                const std::string n = benchfmt::Fmt("find_%s_f%u.png", kv.first.first.c_str(), t.frames[kv.first.second].n);
                if (Sheet(run + "\\" + n, *a, *b, t.w, t.h, 1, boxes, "FLvibed private: drawn natively from the engine's records (not proven)"))
                    for (Finding* f : kv.second)
                        f->sheet = n, f->picture = static_cast<int>(t.frames[kv.first.second].n), ++made;
            }
            fldl::WriteFile(run + "\\native_report.txt", report);
            drawn = std::to_string(pics.size()) + " frames drawn natively (" + std::to_string(made) + " findings with a sheet; what the builder could not draw: native_report.txt)";
        }
    }
    for (Finding& f : found)
        f.frameN0 = t.frames[f.first].n, f.frameN1 = t.frames[f.last].n;
    // the page and the keys
    std::ostringstream md, tsv;
    md << "# The transition watcher's findings\n\nRun `" << run << "`: " << t.frames.size() << " traced frames at " << t.w << "x" << t.h << ", "
       << trs.size() << " transitions, " << found.size() << " findings. Rules (tools\\bench\\README.md \"The transition watcher\"): T2 a game "
       << "control drawn in a state neither settled end shows, T1 the same for fewer than 3 frames, T7 a text box's pixels off the settled "
       << "picture while drawn in its settled place. Pictures: the flagged frame (left) beside the settled one (right), the control's box outlined.\n\n";
    if (engine)
        md << "**A run of the silent engine** (tools\\bench\\engine\\e1_walk.ps1, audit 332_): no picture was taken from the game. T7 compares "
           << "the strings the texts drew (HUD 2's text boxes and the game's text controls) with the settled page's, not pixels. Pictures: "
           << drawn << "; each is the frames' game art built from the install's own model files and placed by the records, drawn by "
           << "the bench's classic drawer: no text, icon or 3D view, native, not proven.\n\n";
    md << "| Transition | Rule | Frames (trace) | Picture | Control | What |\n|---|---|---|---|---|---|\n";
    tsv << "transition\trule\tcontrol\tframes\tpicture\n";
    for (const Finding& f : found)
    {
        md << "| " << f.tag << " | " << f.rule << " | " << f.frameN0 << "-" << f.frameN1 << " (" << (f.last - f.first + 1) << ") | "
           << (f.sheet.empty() ? std::string("-") : "[f" + std::to_string(f.picture) + "](" + f.sheet + ")") << " | `" << f.path << "`"
           << (f.count > 1 ? " (" + std::to_string(f.count) + " controls)" : std::string()) << " | " << f.what << " |\n";
        tsv << Key(f) << "\t" << (f.last - f.first + 1) << "\t" << f.picture << "\n";
    }
    if (!notes.empty())
    {
        md << "\nNot judged:\n";
        for (const std::string& n : notes)
            md << "- " << n << "\n";
    }
    md << "\nTransitions: ";
    for (const Transition& tr : trs)
        md << tr.tag << " (" << (tr.end - tr.begin) << " frames) ";
    md << "\n";
    if (into) // (the window's judging: the findings handed over, nothing written or printed)
    {
        into->trs = trs, into->found = found, into->notes = notes, into->engine = engine;
        return found.empty() ? 0 : 4;
    }
    WriteRun(run + "\\findings.md", md.str());
    WriteRun(run + "\\findings.tsv", tsv.str());
    for (const Finding& f : found)
        printf("%s %s %u-%u %s  %s\n", f.tag.c_str(), f.rule.c_str(), f.frameN0, f.frameN1, f.path.c_str(), f.sheet.c_str());
    for (const std::string& n : notes)
        printf("not judged: %s\n", n.c_str());
    printf("flbench watch: %zu transitions, %zu findings -> %s\\findings.md\n", trs.size(), found.size(), run.c_str());
    return found.empty() ? 0 : 4;
}

// `--agree`: two runs' findings.tsv as each run's own judge wrote them (no judging again), by key: transition, rule, control
int Agree(const std::string& run, const std::string& other)
{
    {
        std::string a, b;
        if (!ReadAll(run + "\\findings.tsv", a) || !ReadAll(other + "\\findings.tsv", b))
            return fprintf(stderr, "flbench watch: no findings.tsv in %s or %s\n", run.c_str(), other.c_str()), 1;
        // a finding of a named control both runs make, in different transitions, is intermittent (the game's own timer decides where it
        // lands: the hover help's rest timer); a region's finding (T7's "(text boxes)") never is (watch_agree.h)
        const benchagree::Result r = benchagree::Compare(a, b);
        for (const std::string& k : r.interA)
            printf("intermittent (both runs, another transition there): %s\n", k.c_str());
        for (const std::string& k : r.onlyA)
            printf("only in this run: %s\n", k.c_str());
        for (const std::string& k : r.interB)
            printf("intermittent (both runs, another transition here): %s\n", k.c_str());
        for (const std::string& k : r.onlyB)
            printf("only in %s: %s\n", other.c_str(), k.c_str());
        const size_t only = r.onlyA.size() + r.onlyB.size(), inter = r.interA.size() + r.interB.size();
        printf("flbench watch: the two runs %s (%zu and %zu findings, %zu differ, %zu intermittent)\n", only ? "DISAGREE" : "agree", r.keysA,
               r.keysB, only, inter);
        return only ? 5 : 0;
    }
}

// ---------------------------------------------------------------- the window's view of a run (watch_view.h; audit 344_ 2.3, unit 3)
namespace
{
std::string J(const std::string& s)
{
    std::string o = "\"";
    for (const unsigned char c : s)
        if (c == '"' || c == '\\')
            o += '\\', o += static_cast<char>(c);
        else if (c == '\n')
            o += "\\n";
        else if (c < 0x20)
        {
            char b[8];
            sprintf_s(b, "\\u%04x", c);
            o += b;
        }
        else
            o += static_cast<char>(c);
    return o + "\"";
}
long long MTimeOf(const std::string& path)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a))
        return 0;
    return static_cast<long long>(((static_cast<unsigned long long>(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime) / 10000000ULL -
                                  11644473600ULL);
}
bool Exists(const std::string& path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }
// a PNG's size from its header (IHDR)
std::string Head(const std::string& path, size_t n)
{
    std::string b(n, '\0');
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return "";
    b.resize(fread(&b[0], 1, n, f));
    fclose(f);
    return b;
}
bool PngSize(const std::string& path, int& w, int& h)
{
    const std::string b = Head(path, 24);
    if (b.size() < 24 || b.compare(1, 3, "PNG") != 0)
        return false;
    auto be = [&](size_t i) { return (static_cast<unsigned char>(b[i]) << 24) | (static_cast<unsigned char>(b[i + 1]) << 16) | (static_cast<unsigned char>(b[i + 2]) << 8) | static_cast<unsigned char>(b[i + 3]); };
    w = be(16), h = be(20);
    return w > 0 && h > 0;
}
bool BmpSize(const std::string& path, int& w, int& h)
{
    const std::string b = Head(path, 26);
    if (b.size() < 26 || b[0] != 'B' || b[1] != 'M')
        return false;
    i32 bw = 0, bh = 0;
    memcpy(&bw, &b[18], 4), memcpy(&bh, &b[22], 4);
    w = bw, h = bh < 0 ? -bh : bh;
    return w > 0 && h > 0;
}
// the runs the window lists: every folder under the watcher's and the engine's evidence holding a trace and its judge's page
void FindRuns(const std::string& root, const std::string& rel, int depth, std::vector<std::string>& out)
{
    if (Exists(root + rel + "\\uitrace.txt") && Exists(root + rel + "\\findings.md"))
        out.push_back(rel);
    if (depth >= 2)
        return;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((root + rel + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::vector<std::string> dirs;
    do
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.' && strncmp(fd.cFileName, "grab_", 5) != 0)
            dirs.push_back(fd.cFileName);
    while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(dirs.begin(), dirs.end());
    for (const std::string& d : dirs)
        FindRuns(root, rel + "\\" + d, depth + 1, out);
}
// a run's findings.tsv keys (transition, rule, control) with its frames and picture columns, as its own judge wrote them
struct Stored
{
    std::string tag, rule, path;
    int frames = 0, picture = -1;
};
std::vector<Stored> ReadStored(const std::string& run)
{
    std::vector<Stored> v;
    std::string text;
    if (!ReadAll(run + "\\findings.tsv", text))
        return v;
    std::istringstream in(text);
    std::string line;
    std::getline(in, line); // (the header)
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        std::vector<std::string> c;
        std::istringstream ls(line);
        std::string x;
        while (std::getline(ls, x, '\t'))
            c.push_back(x);
        if (c.size() >= 5)
            v.push_back({c[0], c[1], c[2], atoi(c[3].c_str()), atoi(c[4].c_str())});
    }
    return v;
}
struct ViewRun
{
    long long stamp = 0;
    Judged j;
    std::vector<Stored> stored;
    std::map<std::string, Grab> grabs; // tag -> its pictures' times (the frames themselves may be deleted)
    std::map<std::string, bool> frames; // tag -> its grabbed frames are still there
    std::map<std::string, size_t> settled; // tag -> its settled frame (the last with a picture)
    int pw = 0, ph = 0;                 // a grabbed picture's size
};
std::map<std::string, std::unique_ptr<ViewRun>> g_views;
// the run judged with nothing written (kept while its trace is unchanged)
ViewRun* Viewed(const std::string& run, std::string& err)
{
    const long long stamp = MTimeOf(run + "\\uitrace.txt") ^ (MTimeOf(run + "\\findings.tsv") << 1);
    auto& slot = g_views[run];
    if (slot && slot->stamp == stamp)
        return slot.get();
    auto v = std::make_unique<ViewRun>();
    v->stamp = stamp;
    if (!ParseTrace(run + "\\uitrace.txt", v->j.t, err))
        return nullptr;
    v->j.engine = Exists(run + "\\engine.txt");
    v->j.exit = JudgeAll(run, v->j.t, v->j.engine, "", &v->j);
    if (v->j.trs.empty())
        return err = "no marked transition in the trace", nullptr;
    v->stored = ReadStored(run);
    for (const Transition& tr : v->j.trs)
    {
        Grab g;
        if (!ReadGrab(run + "\\grab_" + tr.tag, g))
            continue;
        v->frames[tr.tag] = Exists(FrameFile(g, 0));
        if (v->frames[tr.tag] && !v->pw)
            BmpSize(FrameFile(g, 0), v->pw, v->ph) || PngSize(FrameFile(g, 0), v->pw, v->ph);
        // the settled picture: the transition's last frame with a picture (as the judge takes it)
        size_t settledF = tr.end;
        for (size_t x = tr.end; x-- > tr.begin;)
            if (PictureOf(g, v->j.t, x) >= 0)
            {
                settledF = x;
                break;
            }
        v->settled[tr.tag] = settledF;
        v->grabs[tr.tag] = g;
    }
    slot = std::move(v);
    return slot.get();
}
const Transition* TransitionOf(const Judged& j, const std::string& tag)
{
    for (const Transition& tr : j.trs)
        if (tr.tag == tag)
            return &tr;
    return nullptr;
}
const Transition* TransitionAt(const Judged& j, size_t f)
{
    for (const Transition& tr : j.trs)
        if (f >= tr.begin && f <= tr.end)
            return &tr;
    return nullptr;
}
// where frame f's picture is: a grabbed frame (file f%03d.bmp), or one half of a sheet the judge wrote (left: the flagged frame,
// right: the settled one); none when the run kept no picture of it
struct Pic
{
    std::string file; // the file's path
    bool bmp = false;
    int crop[4] = {}; // x, y, w, h in the file's picture
    int step = 1;     // screen pixels per picture pixel
    bool game = true; // a frame from the game; else drawn natively from the engine's records
};
bool PicOf(const std::string& run, ViewRun& v, size_t f, Pic& p)
{
    const Transition* tr = TransitionAt(v.j, f);
    if (!tr)
        return false;
    const Trace& t = v.j.t;
    if (v.j.engine) // (the engine's sheets: find_<tag>_f<trace frame number>.png; left the flagged frame, right the frame before the end mark)
    {
        auto sheetWith = [&](size_t fi, bool right)
        {
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((run + "\\find_" + tr->tag + "_f*.png").c_str(), &fd);
            if (h == INVALID_HANDLE_VALUE)
                return false;
            bool hit = false;
            do
            {
                const std::string n = fd.cFileName;
                const u32 num = static_cast<u32>(atoi(n.c_str() + 5 + tr->tag.size() + 2));
                if (right || num == t.frames[fi].n)
                {
                    int w = 0, h2 = 0;
                    if (PngSize(run + "\\" + n, w, h2))
                    {
                        const int half = (w - 8) / 2;
                        p.file = run + "\\" + n, p.bmp = false, p.game = false, p.step = std::max(1, t.w / std::max(1, half));
                        p.crop[0] = right ? half + 8 : 0, p.crop[1] = 0, p.crop[2] = half, p.crop[3] = h2;
                        hit = true;
                    }
                }
            } while (!hit && FindNextFileA(h, &fd));
            FindClose(h);
            return hit;
        };
        return sheetWith(f, false) || (f + 1 == tr->end && sheetWith(f, true));
    }
    auto git = v.grabs.find(tr->tag);
    if (git == v.grabs.end())
        return false;
    const Grab& g = git->second;
    const int pic = PictureOf(g, t, f);
    if (pic < 0)
        return false;
    if (v.frames[tr->tag])
    {
        p.file = FrameFile(g, pic), p.bmp = true, p.game = true;
        p.step = std::max(1, t.w / std::max(1, v.pw));
        p.crop[0] = p.crop[1] = 0, p.crop[2] = v.pw, p.crop[3] = v.ph;
        return Exists(p.file);
    }
    // the frames are deleted: the sheets the judge wrote (find_<tag>_f<picture>.png, the flagged picture left, the settled right)
    const std::string n = benchfmt::Fmt("\\find_%s_f%03d.png", tr->tag.c_str(), pic);
    int w = 0, h = 0;
    if (PngSize(run + n, w, h))
    {
        const int half = (w - 8) / 2;
        p.file = run + n, p.bmp = false, p.game = true, p.step = std::max(1, t.w / std::max(1, half));
        p.crop[0] = 0, p.crop[1] = 0, p.crop[2] = half, p.crop[3] = h;
        return true;
    }
    // the settled picture: the transition's last frame with a picture, the right half of any of its sheets
    if (f != v.settled[tr->tag])
        return false;
    WIN32_FIND_DATAA fd;
    HANDLE hf = FindFirstFileA((run + "\\find_" + tr->tag + "_f*.png").c_str(), &fd);
    if (hf == INVALID_HANDLE_VALUE)
        return false;
    bool hit = false;
    do
        if (PngSize(run + "\\" + fd.cFileName, w, h))
        {
            const int half = (w - 8) / 2;
            p.file = run + "\\" + fd.cFileName, p.bmp = false, p.game = true, p.step = std::max(1, t.w / std::max(1, half));
            p.crop[0] = half + 8, p.crop[1] = 0, p.crop[2] = half, p.crop[3] = h;
            hit = true;
        }
    while (!hit && FindNextFileA(hf, &fd));
    FindClose(hf);
    return hit;
}
std::string RunOf(const std::string& root, const std::string& rel, std::string& err)
{
    if (rel.empty() || rel.find("..") != std::string::npos || rel.find(':') != std::string::npos ||
        (rel.rfind("research\\experience\\bench\\watch\\", 0) != 0 && rel.rfind("research\\experience\\bench\\engine\\", 0) != 0))
        return err = "not a watcher's or the engine's run: " + rel, "";
    return root + rel;
}
} // namespace

std::string ViewList(const std::string& root)
{
    std::vector<std::string> runs;
    FindRuns(root, "research\\experience\\bench\\watch", 0, runs);
    FindRuns(root, "research\\experience\\bench\\engine", 0, runs);
    std::string o;
    for (const std::string& rel : runs)
    {
        // the transitions and their lengths from the judge's page; the findings from its keys (no trace read: the list stays fast)
        std::string md;
        if (!ReadAll(root + rel + "\\findings.md", md))
            continue;
        const size_t at = md.rfind("\nTransitions: ");
        if (at == std::string::npos)
            continue;
        const std::vector<Stored> st = ReadStored(root + rel);
        const bool engine = Exists(root + rel + "\\engine.txt");
        const long long time = MTimeOf(root + rel + "\\uitrace.txt");
        size_t traced = 0;
        {
            const size_t c = md.find("`: ");
            if (c != std::string::npos)
                traced = static_cast<size_t>(atoll(md.c_str() + c + 3));
        }
        auto item = [&](const std::string& tag, size_t frames, int findings)
        {
            o += std::string(o.empty() ? "" : ",\n") + "{\"kind\": \"watch\", \"rel\": " + J("watch|" + rel + "|" + tag) + ", \"name\": " + J(tag) +
                 ", \"run\": " + J(rel) + ", \"engine\": " + (engine ? "true" : "false") + ", \"frames\": " + std::to_string(frames) +
                 ", \"findings\": " + std::to_string(findings) + ", \"time\": " + std::to_string(time) + "}";
        };
        item("*", traced, static_cast<int>(st.size()));
        std::istringstream in(md.substr(at + 14));
        std::string tag, n;
        while (in >> tag >> n)
        {
            if (n.empty() || n[0] != '(')
                break;
            std::string rest;
            in >> rest; // ("frames)")
            int k = 0;
            for (const Stored& s : st)
                k += s.tag == tag;
            item(tag, static_cast<size_t>(atoi(n.c_str() + 1)) + 1, k);
        }
    }
    return o;
}

std::vector<RunKeys> RunKeysList(const std::string& root)
{
    std::vector<std::string> runs;
    FindRuns(root, "research\\experience\\bench\\watch", 0, runs);
    FindRuns(root, "research\\experience\\bench\\engine", 0, runs);
    std::vector<RunKeys> out;
    for (const std::string& rel : runs)
    {
        std::string md;
        if (!ReadAll(root + rel + "\\findings.md", md))
            continue;
        const size_t at = md.rfind("\nTransitions: ");
        if (at == std::string::npos)
            continue;
        RunKeys r;
        r.rel = rel, r.engine = Exists(root + rel + "\\engine.txt"), r.time = MTimeOf(root + rel + "\\uitrace.txt");
        const size_t c = md.find("`: ");
        if (c != std::string::npos)
            r.frames = static_cast<size_t>(atoll(md.c_str() + c + 3));
        std::istringstream in(md.substr(at + 14));
        std::string tag, n, rest;
        while (in >> tag >> n && !n.empty() && n[0] == '(')
            in >> rest, ++r.transitions;
        for (const Stored& s : ReadStored(root + rel))
            r.keys.push_back({s.tag, s.rule, s.path, s.frames});
        out.push_back(std::move(r));
    }
    return out;
}

std::string ViewJson(const std::string& root, const std::string& rel, const std::string& tag, std::string& err)
{
    const std::string run = RunOf(root, rel, err);
    if (run.empty())
        return "";
    ViewRun* v = Viewed(run, err);
    if (!v)
        return "";
    const Judged& j = v->j;
    const Trace& t = j.t;
    const bool all = tag == "*";
    const Transition* tr = all ? nullptr : TransitionOf(j, tag);
    if (!all && !tr)
        return err = "no transition " + tag + " in " + rel, "";
    const size_t k0 = all ? 0 : tr->begin, k1 = all ? t.frames.size() - 1 : tr->end;
    const bool pruned = !j.engine && [&]
    {
        for (const auto& kv : v->frames)
            if ((all || kv.first == tag) && !kv.second)
                return true;
        return false;
    }();
    // the findings: judged again now from the trace (T1, T2; T7 where the pictures or the engine's strings are there); T7 of a run whose
    // frames are deleted as its judge wrote it then
    struct Row
    {
        const Finding* f;
        const Stored* s;
        size_t first, last;
    };
    std::vector<Row> rows;
    for (const Finding& f : j.found)
        if (all || f.tag == tag)
            rows.push_back({&f, nullptr, f.first, f.last});
    if (pruned)
        for (const Stored& s : v->stored)
            if ((all || s.tag == tag) && s.rule == "T7")
            {
                const Transition* x = TransitionOf(j, s.tag);
                auto g = v->grabs.find(s.tag);
                if (!x || g == v->grabs.end())
                    continue;
                for (size_t f = x->begin; f <= x->end; ++f)
                    if (PictureOf(g->second, t, f) == s.picture)
                    {
                        rows.push_back({nullptr, &s, f, f});
                        break;
                    }
            }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.first < b.first || (a.first == b.first && a.last < b.last); });
    // the judged keys against the run's own (fail closed: a difference is said, never hidden)
    std::set<std::string> now, then;
    for (const Row& r : rows)
        now.insert(r.f ? Key(*r.f) : r.s->tag + "\t" + r.s->rule + "\t" + r.s->path);
    for (const Stored& s : v->stored)
        if (all || s.tag == tag)
            then.insert(s.tag + "\t" + s.rule + "\t" + s.path);
    std::vector<std::string> notes;
    if (now != then)
    {
        size_t a = 0, b = 0;
        for (const std::string& k : now)
            a += !then.count(k);
        for (const std::string& k : then)
            b += !now.count(k);
        notes.push_back("judged again now, " + std::to_string(a) + " finding(s) the run's own findings.tsv does not hold and " + std::to_string(b) +
                        " it holds that were not found again: the run's page and this view disagree");
    }
    if (pruned)
        notes.push_back("the run's frames are deleted (watch.ps1 without -KeepFrames): only the frames its findings' sheets show have a picture, "
                        "cut from those sheets with the judge's own outlines in them; T7 stands as the run's judge wrote it");
    if (j.engine)
        notes.push_back("a run of the silent engine: no picture was taken from the game; the pictures are drawn natively from its records "
                        "(no text, icon or 3D view), not proven");
    for (const std::string& n : j.notes)
        if ((all || n.rfind(tag + ":", 0) == 0) && !(pruned && n.find("no settled picture") != std::string::npos)) // (said above for a pruned run)
            notes.push_back(all ? n : n.substr(tag.size() + 2));
    // what each rule judged here
    bool t7 = j.engine || !pruned;
    std::string o = "{\"name\": " + J(all ? "the whole walk" : tag) + ", \"kind\": \"watch\", \"engine\": " + (j.engine ? "true" : "false") +
                    ", \"verdict\": " + J(rows.empty() ? "GREEN" : "RED") + ", \"exit\": " + (rows.empty() ? "0" : "4") +
                    ", \"error\": \"\", \"w\": " + std::to_string(t.w) + ", \"h\": " + std::to_string(t.h) + ", \"frames\": " +
                    std::to_string(k1 - k0 + 1) + ",\n\"findings\": [";
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const Row& r = rows[i];
        std::string rule = r.f ? r.f->rule : r.s->rule, path = r.f ? r.f->path : r.s->path, what, box = "null", also;
        if (r.f)
        {
            what = r.f->what;
            // the place: the box the judge outlined when it is one on the screen, else the control's own rectangle; none when neither
            // is (a control drawn by its children: no rectangle of its own)
            auto place = [&](const int* b)
            {
                return b[2] - b[0] >= 6 && b[3] - b[1] >= 6 && b[0] >= -t.w / 4 && b[1] >= -t.h / 4 && b[2] <= t.w + t.w / 4 && b[3] <= t.h + t.h / 4;
            };
            const int* b = place(r.f->r) ? r.f->r : place(r.f->rc) ? r.f->rc : nullptr;
            if (b && r.f->rule != "T7")
                box = "[" + std::to_string(b[0]) + ", " + std::to_string(b[1]) + ", " + std::to_string(b[2]) + ", " + std::to_string(b[3]) + "]";
        }
        else
            what = "as the run's judge wrote it: " + std::to_string(r.s->frames) + " frame(s); its worst picture is this frame";
        // where else the same control is flagged by the same rule in this run
        std::set<std::string> elsewhere;
        for (const Stored& s : v->stored)
            if (s.rule == rule && s.path == path && s.tag != (r.f ? r.f->tag : r.s->tag))
                elsewhere.insert(s.tag);
        for (const std::string& e : elsewhere)
            also += std::string(also.empty() ? "" : ", ") + J(e);
        o += std::string(i ? ",\n" : "\n") + "{\"rule\": " + J(rule) + ", \"from\": " + std::to_string(r.first - k0) + ", \"to\": " + std::to_string(r.last - k0) +
             ", \"key\": " + J(path) + ", \"what\": " + J(what) + ", \"box\": " + box + ", \"tag\": " + J(r.f ? r.f->tag : r.s->tag) +
             ", \"count\": " + std::to_string(r.f ? r.f->count : 1) + ", \"stored\": " + (r.s ? "true" : "false") + ", \"also\": [" + also + "]}";
    }
    o += "],\n\"rules\": [{\"rule\": \"T1\", \"judged\": true}, {\"rule\": \"T2\", \"judged\": true}, {\"rule\": \"T7\", \"judged\": ";
    const bool opens = all || tag.rfind("open_", 0) == 0;
    o += std::string(opens && (t7 || Exists(run + "\\findings.tsv")) ? "true" : "false") + ", \"why\": " +
         J(!opens ? "T7 judges openings only" : t7 ? "" : "as the run's judge found it then; its frames are deleted") + "}],\n\"checks\": [], \"notes\": [";
    for (size_t i = 0; i < notes.size(); ++i)
        o += std::string(i ? ", " : "") + J(notes[i]);
    o += "],\n\"settled\": ";
    o += all ? "null" : "[" + std::to_string(tr->end - std::min<size_t>(10, tr->end - tr->begin) - k0) + ", " + std::to_string(k1 - k0) + "]";
    // how the run was made, and whether the runs beside it (main_1, main_2, ...) found the same
    {
        char made[200];
        const long long tm = MTimeOf(run + "\\uitrace.txt");
        sprintf_s(made, "%s at %d x %d", j.engine ? "Played by the game's engine with no picture" : "Recorded in a background game at normal speed", t.w, t.h);
        o += ",\n\"made\": " + J(made) + ", \"time\": " + std::to_string(tm);
        const size_t cut = run.find_last_of('\\'), us = run.find_last_of('_');
        int same = 1, of = 1;
        if (cut != std::string::npos && us != std::string::npos && us > cut)
        {
            const std::string dir = run.substr(0, cut), prefix = run.substr(cut + 1, us - cut);
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((dir + "\\" + prefix + "*").c_str(), &fd);
            for (bool more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileA(h, &fd) != 0)
            {
                const std::string other = dir + "\\" + fd.cFileName;
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || other == run || !Exists(other + "\\findings.tsv"))
                    continue;
                std::set<std::string> keys;
                for (const Stored& s : ReadStored(other))
                    if (all || s.tag == tag)
                        keys.insert(s.tag + "\t" + s.rule + "\t" + s.path);
                ++of, same += keys == then;
            }
            if (h != INVALID_HANDLE_VALUE)
                FindClose(h);
        }
        o += ", \"agree\": [" + std::to_string(same) + ", " + std::to_string(of) + "]";
    }
    o += ",\n\"per_frame\": [";
    const long long q0 = t.frames[k0].qpc;
    for (size_t f = k0; f <= k1; ++f)
    {
        std::string ev;
        for (size_t i = 0; i < t.frames[f].marks.size(); ++i)
            ev += std::string(i ? ", " : "") + J(t.frames[f].marks[i]);
        Pic p;
        std::string pic = "null";
        if (PicOf(run, *v, f, p))
            pic = "{\"crop\": [" + std::to_string(p.crop[0]) + ", " + std::to_string(p.crop[1]) + ", " + std::to_string(p.crop[2]) + ", " +
                  std::to_string(p.crop[3]) + "], \"step\": " + std::to_string(p.step) + ", \"game\": " + (p.game ? "true" : "false") + "}";
        char tt[32];
        sprintf_s(tt, "%.4f", static_cast<double>(t.frames[f].qpc - q0) / static_cast<double>(t.freq));
        o += std::string(f > k0 ? ",\n" : "\n") + "{\"t\": " + tt + ", \"n\": " + std::to_string(t.frames[f].n) + ", \"events\": [" + ev + "], \"pic\": " + pic + "}";
    }
    return o + "]}";
}

bool ViewPicture(const std::string& root, const std::string& rel, const std::string& tag, int k, std::string& png, std::string& err)
{
    const std::string run = RunOf(root, rel, err);
    if (run.empty())
        return false;
    ViewRun* v = Viewed(run, err);
    if (!v)
        return false;
    const Transition* tr = tag == "*" ? nullptr : TransitionOf(v->j, tag);
    if (tag != "*" && !tr)
        return err = "no transition " + tag, false;
    const size_t k0 = tr ? tr->begin : 0, k1 = tr ? tr->end : v->j.t.frames.size() - 1;
    if (k < 0 || k0 + static_cast<size_t>(k) > k1)
        return err = "no such frame", false;
    Pic p;
    if (!PicOf(run, *v, k0 + static_cast<size_t>(k), p))
        return err = "the run kept no picture of this frame", false;
    if (!p.bmp)
        return ReadAll(p.file, png) || (err = "cannot read " + p.file, false);
    std::vector<u32> px;
    int w = 0, h = 0;
    if (!ReadBmp(p.file, w, h, px))
        return err = "cannot read " + p.file, false;
    for (u32& x : px)
        x |= 0xFF000000u;
    png = fldl::PngBytes(w, h, px, "FLvibed private: game pictures");
    return true;
}
} // namespace benchwatch
