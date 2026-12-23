// Every shipped subtitle line through the real paging code (modules\subtitles\src\impl\linebreak.*: rows, pages and page
// times, as display.cpp's Layout calls them), game-free (bundle 4 idea 3, 17 Nov 2026). The widths are the game's fonts
// measured by GDI per character (render::TextWidth sums the same advances): Agency FB (HUD 2's font, the default, drawn
// 1.2x) and Segoe UI (the fallback) from the test install's DATA\FONTS or Windows, at the 5 text sizes (display.cpp
// kSizes) x 4 screen shapes (16:9, 16:10 handheld, 4:3, 21:9), the row width display.cpp's cap (min(0.8 x width, 42
// average characters)), the name inline ("Name: text") and in its own row. Rules over all of them:
// - the pages cover the line's words in order; a page has at most two rows; a row fits the width (a lone word wider than
//   the row excepted);
// - the line's time on screen is at least its reading minimum (0.3 s a word, 1.25 s), on 0.25 s steps;
// - page times run in order inside [0, time on screen], the last to its end; a word-timed page lasts at least 0.25 s;
// - word times (word_times.tsv, rows whose text hash and word count match, as data.cpp loads them) are in order;
// - every character of the text and the speaker name is in the font (GetGlyphIndices), else the atlas draws nothing.
// Reported, not failed (findings for the review, 17 Nov 2026): pages shown for less than their own words' reading time
// (0.3 s a word); word starts past the clip's seconds (subtitles.tsv `sec`; mostly the aligner's squeezed ends, -v lists
// them). Later pages are measured without the inline name Layout repeats on them when it fits (rows only, not times).
#include "test.h"

#include "../../core/ui/linebreak.h"

#include <windows.h>

#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
std::wstring Widen(const std::string& s)
{
    std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), static_cast<int>(w.size()));
    return w;
}

std::vector<std::string> Cols(const std::string& row)
{
    std::vector<std::string> c;
    size_t a = 0;
    for (size_t b; (b = row.find('\t', a)) != std::string::npos; a = b + 1)
        c.push_back(row.substr(a, b - a));
    c.push_back(row.substr(a));
    return c;
}

// The advance of every character a font draws at one pixel size (GDI, as the atlas measures it); 0 = not in the font.
struct Advances
{
    std::map<wchar_t, int> adv;
    int Width(const std::wstring& s) const
    {
        int w = 0;
        for (wchar_t c : s)
        {
            const auto it = adv.find(c);
            w += it == adv.end() ? 0 : it->second;
        }
        return w;
    }
};
int Width(const std::wstring& s, const void* ctx) { return static_cast<const Advances*>(ctx)->Width(s); }

// The characters of `chars` the face has (GetGlyphIndicesW), and their advances at `px`.
bool Measure(const wchar_t* face, int px, const std::wstring& chars, Advances& out, std::wstring& missing)
{
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT f = CreateFontW(-px, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                          ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    HGDIOBJ old = SelectObject(dc, f);
    wchar_t got[LF_FACESIZE] = {};
    GetTextFaceW(dc, LF_FACESIZE, got);
    const bool ok = _wcsicmp(got, face) == 0;
    for (wchar_t c : chars)
    {
        WORD gi = 0;
        GetGlyphIndicesW(dc, &c, 1, &gi, GGI_MARK_NONEXISTING_GLYPHS);
        if (gi == 0xFFFF)
        {
            missing += c;
            continue;
        }
        SIZE sz = {};
        GetTextExtentPoint32W(dc, &c, 1, &sz);
        out.adv[c] = sz.cx;
    }
    SelectObject(dc, old);
    DeleteObject(f);
    DeleteDC(dc);
    return ok;
}

struct Line
{
    std::string id;
    std::wstring speaker, text;
    double sec = 0;
    std::vector<float> starts; // word starts (s), empty without a valid row
};

int Words(const std::wstring& s)
{
    int n = 0;
    bool in = false;
    for (wchar_t c : s)
    {
        const bool w = !iswspace(c);
        n += w && !in;
        in = w;
    }
    return n;
}

// FNV-1a 32 over the UTF-8 text, the aligner's text_fnv (data.cpp textFnv).
unsigned Fnv(const std::string& s)
{
    unsigned h = 2166136261u;
    for (unsigned char c : s)
        h = (h ^ c) * 16777619u;
    return h;
}
} // namespace

void Test_subtitle_sweep()
{
    if (!NeedInstall("the shipped subtitle lines (repository data) and the game's fonts"))
        return;
    const std::string data = g_test.install + "\\..\\..\\modules\\subtitles\\data\\";
    std::vector<Line> lines;
    std::map<std::string, size_t> byKey; // id + voice
    std::map<std::string, std::string> rawText;
    {
        const std::vector<std::string> rows = ReadLines(data + "subtitles.tsv");
        bool head = false;
        for (const std::string& r : rows)
        {
            if (r.empty() || r[0] == '#')
                continue;
            if (!head)
            {
                head = true;
                continue;
            }
            const auto c = Cols(r); // id, voice, kind, source, sec, speaker, text
            if (c.size() < 7 || c[6].empty())
                continue;
            Line l;
            l.id = c[0], l.sec = atof(c[4].c_str()), l.speaker = Widen(c[5]), l.text = Widen(c[6]);
            byKey[c[0] + "\t" + c[1]] = lines.size();
            rawText[c[0] + "\t" + c[1]] = c[6];
            lines.push_back(std::move(l));
        }
    }
    CHECK(lines.size() > 20000);
    // word times as data.cpp's LoadWordTimes takes them; then the rule: in order, inside the clip
    int timed = 0, badTimes = 0, pastClip = 0;
    {
        const std::vector<std::string> rows = ReadLines(data + "word_times.tsv");
        bool head = false;
        for (const std::string& r : rows)
        {
            if (r.empty() || r[0] == '#')
                continue;
            if (!head)
            {
                head = true;
                continue;
            }
            const auto c = Cols(r); // id voice text_fnv audio_sha1 end_ms starts_ms
            if (c.size() < 6)
                continue;
            const auto it = byKey.find(c[0] + "\t" + c[1]);
            if (it == byKey.end())
                continue;
            Line& l = lines[it->second];
            std::vector<float> s;
            for (size_t a = 0; a < c[5].size();)
            {
                size_t b = c[5].find(',', a);
                if (b == std::string::npos)
                    b = c[5].size();
                s.push_back(static_cast<float>(atoi(c[5].substr(a, b - a).c_str())) / 1000.0f);
                a = b + 1;
            }
            if (strtoul(c[2].c_str(), nullptr, 16) != Fnv(rawText[it->first]) || static_cast<int>(s.size()) != Words(l.text))
                continue; // stale: the game uses the estimate
            ++timed;
            float last = 0;
            bool ordered = true, inside = true;
            for (float x : s)
                if (x >= 0)
                {
                    ordered = ordered && x >= last;
                    inside = inside && x <= l.sec + 0.05f; // (the clip's seconds are rounded to 0.01)
                    last = x;
                }
            if (!ordered && ++badTimes <= 5)
                fprintf(stderr, "  sweep: %s %s: word times out of order\n", c[0].c_str(), c[1].c_str());
            if (!inside && ++pastClip <= 8 && g_test.verbose)
                printf("  sweep: %s %s: a word starts past the clip's %.2f s (reported)\n", c[0].c_str(), c[1].c_str(), l.sec);
            l.starts = std::move(s);
        }
    }
    CHECK(timed > 10000);
    CHECK(badTimes == 0);

    // every character the lines use, in each face
    std::wstring chars;
    {
        std::set<wchar_t> set;
        for (const Line& l : lines)
            for (wchar_t c : l.speaker + l.text)
                set.insert(c);
        for (wchar_t c = 32; c < 127; ++c)
            set.insert(c);
        chars.assign(set.begin(), set.end());
    }
    const std::wstring fonts = Widen(g_test.install) + L"\\DATA\\FONTS\\";
    for (const wchar_t* file : {L"AGENCYR.TTF", L"AGENCYB.TTF", L"ARIALUNI.TTF"})
        AddFontResourceExW((fonts + file).c_str(), FR_PRIVATE, nullptr);
    struct Face
    {
        const wchar_t* name;
        float scale; // display.cpp: Agency FB text is drawn 1.2x for the same reading size
    };
    const Face faces[] = {{L"Agency FB", 1.2f}, {L"Segoe UI", 1.0f}};
    static const float kSizes[] = {0.030f, 0.036f, 0.044f, 0.054f, 0.072f}; // display.cpp kSizes
    static const int kShapes[][2] = {{1920, 1080}, {1280, 800}, {1600, 1200}, {2560, 1080}};
    const double linger = 1.0; // display.h default

    long layouts = 0, pages = 0, badLayout = 0, badTime = 0, shortPages = 0, wordTimedPages = 0;
    for (const Face& face : faces)
    {
        {
            Advances a;
            std::wstring missing;
            const bool found = Measure(face.name, 40, chars, a, missing);
            CHECK(found);
            if (!missing.empty())
            {
                fprintf(stderr, "  sweep: %ls lacks %zu characters used by the lines:", face.name, missing.size());
                for (wchar_t c : missing)
                    fprintf(stderr, " U+%04X", c);
                fprintf(stderr, "\n");
            }
            CHECK(missing.empty());
        }
        for (const float size : kSizes)
            for (const auto& shape : kShapes)
            {
                const int px = static_cast<int>(std::lround(shape[1] * size * face.scale));
                Advances a;
                std::wstring missing;
                Measure(face.name, px, chars, a, missing);
                const int avg = a.Width(L"abcdefghijklmnopqrstuvwxyz ") / 27;
                const int maxW = (std::min)(static_cast<int>(shape[0] * 0.8f), avg * 42);
                for (const Line& l : lines)
                    for (const bool inlineName : {false, true})
                    {
                        if (inlineName && l.speaker.empty())
                            continue;
                        const std::wstring prefix = inlineName ? l.speaker + L": " : L"";
                        const std::wstring all = prefix + l.text;
                        const auto w = linebreak::SplitWords(all);
                        const size_t nameWords = prefix.empty() ? 0 : linebreak::SplitWords(prefix).size();
                        const linebreak::Fit fit = {Width, &a, maxW, nameWords};
                        const auto spans = linebreak::PageSpans(fit, w);
                        ++layouts;
                        bool ok = !spans.empty();
                        size_t at = 0;
                        std::vector<float> pageChars;
                        for (const auto& sp : spans)
                        {
                            ok = ok && sp.first == at && sp.second > sp.first;
                            at = sp.second;
                            // rows as Layout makes them: one row when it fits, else the best two-row break
                            linebreak::Fit rowFit = fit;
                            if (sp.first > 0)
                                rowFit.nameWords = 0;
                            std::vector<std::wstring> rows;
                            const std::wstring one = linebreak::Join(w, sp.first, sp.second);
                            if (a.Width(one) <= maxW)
                                rows.push_back(one);
                            else if (const size_t k = linebreak::BestBreak(rowFit, w, sp.first, sp.second))
                                rows.push_back(linebreak::Join(w, sp.first, k)), rows.push_back(linebreak::Join(w, k, sp.second));
                            else
                                ok = ok && sp.second - sp.first == 1; // only a lone word too wide for the row
                            for (const std::wstring& r : rows)
                                ok = ok && (a.Width(r) <= maxW || Words(r) == 1);
                            float ch = 0;
                            for (const std::wstring& r : rows)
                                ch += static_cast<float>(r.size() + 1);
                            pageChars.push_back(rows.empty() ? static_cast<float>(one.size() + 1) : ch);
                        }
                        ok = ok && at == w.size();
                        pages += static_cast<long>(spans.size());
                        if (!ok && ++badLayout <= 5)
                            fprintf(stderr, "  sweep: %s (%ls %dpx, %d wide, name %s): bad pages\n", l.id.c_str(), face.name,
                                    px, maxW, inlineName ? "inline" : "row");
                        // the times
                        const int words = Words(l.text);
                        const double span = linebreak::OnScreen(l.sec, linger, words);
                        bool tok = span + 1e-9 >= linebreak::ReadMin(words) &&
                                   std::fabs(span * 4 - std::round(span * 4)) < 1e-6;
                        const auto times = linebreak::PageTimes(pageChars, static_cast<float>((std::max)(size_t{1}, all.size())),
                                                                static_cast<float>(span), spans, nameWords, w.size(), l.starts);
                        tok = tok && times.size() == spans.size() && !times.empty() && times[0].first == 0.0f &&
                              std::fabs(times.back().second - span) < 1e-4;
                        const bool wordTimed = spans.size() > 1 && l.starts.size() + nameWords == w.size();
                        for (size_t k = 0; k < times.size() && tok; ++k)
                        {
                            tok = times[k].second > times[k].first && (k == 0 || times[k].first >= times[k - 1].second - 1e-4f);
                            if (wordTimed && spans.size() > 1)
                                tok = tok && times[k].second - times[k].first >= 0.25f - 1e-4f;
                            const auto& sp = spans[k];
                            int pw = 0;
                            for (size_t i = (std::max)(sp.first, nameWords); i < sp.second; ++i)
                                ++pw;
                            shortPages += times[k].second - times[k].first + 1e-4 < 0.3 * pw;
                        }
                        wordTimedPages += wordTimed ? static_cast<long>(spans.size()) : 0;
                        if (!tok && ++badTime <= 5)
                            fprintf(stderr, "  sweep: %s (%ls %dpx, %d wide): bad page times\n", l.id.c_str(), face.name, px, maxW);
                    }
            }
    }
    CHECK(badLayout == 0);
    CHECK(badTime == 0);
    printf("  subtitle_sweep: %zu lines (%d word-timed) x 2 faces x 5 sizes x 4 shapes x name forms: %ld layouts, %ld pages "
           "(%ld word-timed); %ld bad layouts, %ld bad times; reported: %ld pages shown under 0.3 s a word, %d word-timed "
           "lines with a word past the clip\n",
           lines.size(), timed, layouts, pages, wordTimedPages, badLayout, badTime, shortPages, pastClip);
}
