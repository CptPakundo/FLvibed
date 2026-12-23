// `flbench core --subtitle-study <spec> [--subtitle-box] --subtitle-out <folder>` (studies.h): the subtitles as their own element in
// HUD 2's look, a DESIGN STUDY for the maintainer's card of 12 Dec (OW 1832: "Subtitles are a thing of their own - they can come
// without a background box or with one. The default is with no background box at all. ... we can still use the HoloHUD design
// language for them"; 18:06 "Yes, build it"). The game draws its look since with HUD 2's element `subs` (h2_subs.h), and this
// study draws with the same drawer (h2_subs.h PaintSubLine): one copy.
// One source each: WHAT shows and WHEN is the subtitles module's - the spec holds its own numbers read from a held world (`subs <k>
// layout` and `subs <k> pages`, tools\bench\world.cpp): the text size, the rows' pitch, the block's bottom and centre, each line's
// start, its span, its pages' rows and turns, the speaker's colour; HOW it looks is HUD 2's (h2_subs.h), the light coming and going
// by h2_comm.h TalkIn / TalkOut, bare or with --subtitle-box in the house's panel.
// Its run is over a model under the letterbox (given.bars = true) with no subtitles in it: the lines are drawn over that frame,
// not as an element of it, so the decisions' judge finds none and exits 5 - unless the add-on model's header says
// `# draws: nothing` (scene.cpp States), as the study's own bars model does (tests\unit\fixtures\hud2core\bars.txt, beside the
// specs of Juni's room scene at 1920x1080 and 1280x720, subs_juni_<WxH>.spec): then exit 0.
// The spec (one item a line, '#' a comment; text UTF-8):
//   px <n>  pitch <n>  bottom <y>  centre <x>      the module's text size, row pitch, the lowest row's bottom, the centre (px)
//   clip <seconds> <fps>                            the frames
//   line <start s> <span s> <RRGGBB> <speaker>      a line: from its start, live for its span, then going (its speaker's colour)
//   page <turn s> <row>[|<row>]                     its pages in order (turn: seconds into the line), rows as the module broke them;
//                                                   the speaker's name before the first row, as the module's inline name
#include "studies.h"

#include "../../../modules/hud/src/h2/h2_comm.h"
#include "../../../modules/hud/src/h2/h2_life.h"
#include "../../../modules/hud/src/h2/h2_subs.h"
#include "../fldl_write.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace flight
{
namespace
{
struct SubLine
{
    float start = 0, span = 0;
    uint32_t rgb = 0xFFFFFF;
    std::wstring speaker;
    std::vector<std::pair<float, std::vector<std::wstring>>> pages;
};
struct SubSpec
{
    float px = 0, pitch = 0, bottom = 0, centre = 0, secs = 0, fps = 0;
    std::vector<SubLine> lines;
};
std::wstring Wide(const std::string& s)
{
    if (s.empty())
        return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
// "" read; else the line refused and why
std::string ReadSpec(const std::string& file, SubSpec& s)
{
    std::ifstream f(file, std::ios::binary);
    if (!f)
        return file + " does not read";
    std::string l;
    for (int n = 1; std::getline(f, l); ++n)
    {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        if (l.empty() || l[0] == '#')
            continue;
        std::istringstream in(l);
        std::string k;
        in >> k;
        const std::string at = file + ":" + std::to_string(n) + ": ";
        auto rest = [&]() {
            std::string r;
            std::getline(in, r);
            const size_t p = r.find_first_not_of(' ');
            return p == std::string::npos ? std::string() : r.substr(p);
        };
        if (k == "px" || k == "pitch" || k == "bottom" || k == "centre")
        {
            float v = 0;
            if (!(in >> v) || !(v > 0))
                return at + k + " <number above 0>";
            (k == "px" ? s.px : k == "pitch" ? s.pitch : k == "bottom" ? s.bottom : s.centre) = v;
        }
        else if (k == "clip")
        {
            if (!(in >> s.secs >> s.fps) || !(s.secs > 0) || s.secs > 60 || !(s.fps > 0) || s.fps > 240)
                return at + "clip <seconds 0..60> <fps 1..240>";
        }
        else if (k == "line")
        {
            SubLine x;
            std::string rgb;
            if (!(in >> x.start >> x.span >> rgb) || !(x.start >= 0) || !(x.span > 0) || rgb.size() != 6)
                return at + "line <start s> <span s> <RRGGBB> <speaker>";
            x.rgb = static_cast<uint32_t>(strtoul(rgb.c_str(), nullptr, 16));
            x.speaker = Wide(rest());
            s.lines.push_back(std::move(x));
        }
        else if (k == "page")
        {
            float turn = 0;
            if (s.lines.empty() || !(in >> turn) || !(turn >= 0))
                return at + "page <turn s> <row>[|<row>] after its line";
            std::vector<std::wstring> rows;
            std::string r = rest(), one;
            std::istringstream rs(r);
            while (std::getline(rs, one, '|'))
                rows.push_back(Wide(one));
            if (rows.empty() || rows.size() > 2)
                return at + "a page holds one or two rows";
            s.lines.back().pages.push_back({turn, rows});
        }
        else
            return at + "unknown item " + k;
    }
    if (!(s.px > 0) || !(s.pitch > 0) || !(s.bottom > 0) || !(s.centre > 0) || !(s.secs > 0) || s.lines.empty())
        return file + ": px, pitch, bottom, centre, clip and a line are needed";
    for (const SubLine& x : s.lines)
        if (x.pages.empty())
            return file + ": a line with no page";
    return std::string();
}
} // namespace

std::string SubtitleStudyFrames(const std::string& spec, bool box, const h2::Frame& fr, const std::vector<uint32_t>& base, int W, int H,
                                const h2::FontSource& fonts, float b, const std::string& dir, int& frames, std::string& undone)
{
    frames = 0;
    SubSpec s;
    if (const std::string no = ReadSpec(spec, s); !no.empty())
        return undone += "--subtitle-study: " + no + "; ", std::string();
    CreateDirectoryA(dir.c_str(), nullptr);
    const float u = fr.U();
    h2::LifeNow life;
    life.moves = true; // (the motion on: the default)
    const int n = static_cast<int>(lroundf(s.secs * s.fps));
    std::string rep = "subtitle study: " + spec + (box ? ", in the house's panel" : ", bare") + "; px " + std::to_string(s.px) + " pitch " +
                      std::to_string(s.pitch) + " bottom " + std::to_string(s.bottom) + "\n";
    char buf[256];
    for (int f = 0; f < n; ++f)
    {
        const float t = f / s.fps;
        h2::Atlas at;
        h2::Lists ls;
        h2::Painter p(ls, at, fonts, fr.LookNow(), u, 17 * u, b);
        p.SetScene(fr.SceneNow());
        std::string line = "frame " + std::to_string(f);
        for (const SubLine& x : s.lines)
        {
            const float age = t - x.start;
            if (age < 0)
                continue;
            const float a = age < x.span ? h2::TalkIn(age, life) : h2::TalkOut(age - x.span, life);
            if (!(a > 0))
                continue;
            size_t pg = 0;
            for (size_t i = 1; i < x.pages.size(); ++i)
                if (age >= x.pages[i].first)
                    pg = i;
            const std::vector<std::wstring>& rows = x.pages[pg].second;
            // (the line as the game's model holds it - Model::subs, the module's rows, places and size - drawn by HUD 2's one
            // drawer, h2_subs.h PaintSubLine: the element `subs` draws the game's lines with it)
            const std::wstring name = x.speaker.empty() ? std::wstring() : x.speaker + L": ";
            const float top = s.bottom - s.pitch * static_cast<float>(rows.size());
            h2::SubLine sl;
            sl.rgb.Set(x.rgb), sl.x.Set(s.centre), sl.top.Set(top), sl.bottom.Set(s.bottom), sl.px.Set(s.px);
            for (size_t i = 0; i < rows.size(); ++i)
            {
                h2::SubRow r;
                r.text.Set(i == 0 ? name + rows[i] : rows[i]), r.name.Set(i == 0 ? static_cast<int>(name.size()) : 0);
                r.y.Set(top + s.pitch * (static_cast<float>(i) + 0.5f));
                sl.rows.push_back(r);
            }
            h2::PaintSubLine(p, sl, a, u, box, life);
            snprintf(buf, sizeof buf, " | line at %.2f s: age %.3f light %.3f page %zu, %zu row(s)", x.start, age, a, pg, rows.size());
            line += buf;
        }
        if (!p.ok)
            undone += "--subtitle-study frame " + std::to_string(f) + ": " + p.why + "; ";
        Image im;
        im.W = W, im.H = H, im.px.resize(base.size() * 3);
        for (size_t i = 0; i < base.size(); ++i)
            im.px[i * 3] = ((base[i] >> 16) & 0xFF) / 255.0f, im.px[i * 3 + 1] = ((base[i] >> 8) & 0xFF) / 255.0f, im.px[i * 3 + 2] = (base[i] & 0xFF) / 255.0f;
        ExecuteLists(ls, at, im);
        std::vector<uint32_t> out(base.size());
        for (size_t i = 0; i < out.size(); ++i)
        {
            auto c8 = [&](int c) { return static_cast<uint32_t>(std::min(1.0f, std::max(0.0f, im.px[i * 3 + c])) * 255.0f + 0.5f); };
            out[i] = 0xFF000000u | c8(0) << 16 | c8(1) << 8 | c8(2);
        }
        snprintf(buf, sizeof buf, "\\f%04d.png", f);
        if (!fldl::WriteFile(dir + buf, fldl::PngBytes(W, H, out, "flbench core subtitle study (DESIGN STUDY, not in the game)")))
            undone += "cannot write " + dir + buf + "; ";
        rep += line + "\n";
        ++frames;
    }
    return rep;
}
} // namespace flight
