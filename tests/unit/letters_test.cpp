// core\game\letters.h and h2_paint.h Atlas::RunOf: the letters a face lacks. Pure: which face draws a word (one for the whole word),
// what counts as a letter, a line of signs with no spaces. With GDI (Arial and Windows' own, on every PC): Cyrillic, Polish, Greek,
// Chinese, a character no font has. The atlas with a made-up maker: a Western text asks nothing and is as ever; another's letters are
// asked once, a frame's in one job, stand blank meanwhile and are there after; the most a face keeps; and the letters' own file.
#include "../../core/game/fontcache.h"
#include "../../core/game/letters.h"
#include "../../core/str.h"
#include "../../core/ui/linebreak.h"
#include "../../modules/hud/src/h2/h2_paint.h"

#include "test.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r); // (h2_paint_test.cpp: ASCII alone)
}

namespace
{
const std::wstring kRussian = L"\x041F\x0440\x0438\x0432\x0435\x0442", kPolish = L"\x0141\x00F3\x0064\x017A", kGreek = L"\x0395\x03BB\x03BB\x03AC\x03B4\x03B1", kChinese = L"\x81EA\x7531";

// a maker: every letter past the Western ones in face 1, a box as wide as `px`; U+0416 none holds; the words it was asked, in order. It
// answers with all it ever made, as the game's does (fontcache.h Letters)
struct Maker
{
    letters::Set kept;
    std::vector<std::wstring> asked;
    int loads = 0;
    bool answers = true;
};
bool MakeBoxes(void* ctx, const char*, int, int px, const std::vector<std::wstring>& words, letters::Set& out)
{
    Maker& m = *static_cast<Maker*>(ctx);
    out = letters::Set();
    m.loads += words.empty();
    for (const std::wstring& w : words)
    {
        m.asked.push_back(w);
        for (const wchar_t c : w)
        {
            letters::Set one;
            const u32 faces = c < 0x80 ? 3u : c == 0x0416 ? 0u : 2u;
            one.holds.push_back({c, letters::kAllAsked, faces});
            for (const u8 f : {u8(1), letters::kBox})
            {
                letters::Glyph g;
                g.c = c, g.face = f, g.g.w = px, g.g.h = px / 2, g.g.ox = 1, g.g.oy = 2, g.g.advance = px + 2;
                g.a.assign(static_cast<size_t>(g.g.w) * g.g.h, 200);
                one.glyphs.push_back(g);
            }
            m.kept.Take(one);
        }
        letters::Set gap; // (the face's own gap between two words)
        letters::Glyph g;
        g.c = L' ', g.face = 1, g.g.advance = 77;
        gap.glyphs.push_back(g), m.kept.Take(gap);
    }
    out = m.kept;
    return m.answers;
}
std::vector<std::function<void()>> g_jobs;
bool Later(std::function<void()> job) { return g_jobs.push_back(std::move(job)), true; }
bool HoldNow(const std::atomic<bool>& done) // (the worker, waited for)
{
    for (const auto& j : g_jobs)
        j();
    return g_jobs.clear(), done;
}
void RunJobs()
{
    for (const auto& j : g_jobs)
        j();
    g_jobs.clear();
}
} // namespace

void Test_letters()
{
    using namespace letters;
    // what is asked for, and what a word is
    CHECK(!Beyond(L'A') && !Beyond(0x2019) && !Beyond(0x2074) && Beyond(0x0416) && Beyond(0x0141) && Beyond(0x2116) && Beyond(0x4E00));
    CHECK(InWord(0x0141) && InWord(0x0416) && InWord(L'z') && !InWord(L'7') && !InWord(L' ') && !InWord(0x2019) && !InWord(0x2116) && InWord(0x0301));
    CHECK(Alphabet(0x0416).size() == 2 * 0x60 && Alphabet(0x0416)[1] == 0x0400 && Alphabet(0x4E00).empty() && Alphabet(L'e').empty() && Alphabet(0x0141).size() == 2 * 0x80);
    CHECK(str::Upper(kRussian) == L"\x041F\x0420\x0418\x0412\x0415\x0422" && str::Upper(L"\x017A\x03AC\x00F6") == L"\x0179\x0386\x00D6");
    {
        u8 f[3];
        const auto faces = [&f](u32 a, u32 b, u32 c, u8 asked) {
            const Holds h[] = {{L'a', asked, a}, {L'b', asked, b}, {L'c', asked, c}};
            const Holds* const of[] = {&h[0], &h[1], &h[2]};
            return FacesOf(of, 3, f);
        };
        CHECK(faces(1, 5, 7, 3) && f[0] == 0 && f[1] == 0 && f[2] == 0);
        CHECK(faces(5, 6, 7, 3) && f[0] == 2 && f[1] == 2 && f[2] == 2); // (only face 2 holds all three)
        CHECK(!faces(1, 2, 0, 3));                                      // (the fourth may)
        CHECK(faces(1, 2, 0, kAllAsked) && f[0] == 0 && f[1] == 1 && f[2] == kBox);
    }
    // rows of a text with no spaces break between its signs, never before a stop; a Western text as ever
    {
        const auto wide = [](const std::wstring& t) { return static_cast<float>(t.size()); };
        CHECK((linebreak::Rows(L"\x81EA\x7531\x7684\x4EBA\x3002\x597D", 4, 4, 0, wide) == std::vector<std::wstring>{L"\x81EA\x7531\x7684", L"\x4EBA\x3002\x597D"}));
        CHECK((linebreak::Rows(L"\x041F\x0440\x0438 \x0432\x0435\x0442", 4, 4, 0, wide) == std::vector<std::wstring>{L"\x041F\x0440\x0438", L"\x0432\x0435\x0442"}));
        // (Korean has spaces: its words stay whole)
        CHECK((linebreak::Rows(L"\xD504\xB9AC \xB79C\xC11C", 3, 3, 0, wide) == std::vector<std::wstring>{L"\xD504\xB9AC", L"\xB79C\xC11C"}));
        CHECK((linebreak::Rows(L"ab cdefgh i", 4, 4, 0, wide) == std::vector<std::wstring>{L"ab", L"cdef", L"gh i"}));
    }
    // Windows' faces: each word whole in one face, its letters on the asked one's line; a character no font has (U+0379, given to none): a box
    {
        const Face arial{L"Arial", 700, false};
        Set none, made;
        CHECK(!Faces(arial).empty() && Make(arial, 24, {kRussian, kPolish, kGreek, kChinese, std::wstring(1, 0x0379)}, none, made));
        for (const std::wstring& w : {kRussian, kPolish, kGreek})
            for (const wchar_t c : w)
            {
                CHECK(made.Of(c) && (made.Of(c)->faces & 1));
                if (c > 0xFF)
                    CHECK(made.Of(c, kOwn) && made.Of(c, kOwn)->g.w > 0);
            }
        const Glyph* box = made.Of(0x0379, kBox);
        CHECK(box && box->g.w > 0 && box->g.h > box->g.w && box->a[0] == 255 && box->a[static_cast<size_t>(box->g.w) * (box->g.h / 2) + box->g.w / 2] == 0);
        // Chinese: Arial has none; whichever of Windows' has it stands on Arial's line (a PC with none of them: a box)
        CHECK(made.Of(kChinese[0]) && !(made.Of(kChinese[0])->faces & 1));
        CHECK(made.Of(kRussian[0])->asked == 1 && made.Of(0x0379)->asked == kAllAsked); // (Arial holds the word: no other face opened for it)
        CHECK(!Make({L"No Such Face 17", 400, false}, 24, {kRussian}, none, made));
    }
    // what a type gives and what it draws itself: Arial as a type that gives Greek alone, its Cyrillic barred. It draws its own Polish; in
    // its place for another face (Courier New's) it gives no Polish; its Cyrillic is never drawn, not in its own words
    {
        SetScripts([] {
            Type t;
            t.faces = {{L"Arial", 400, false, {}, {{0x0370, 0x03FF}}}}, t.names = {L"Arial"}, t.barred = {{0x0400, 0x052F}};
            return std::vector<Type>{t};
        });
        Set none, own, other;
        CHECK(Make({L"Arial", 400, false}, 24, {kPolish, kRussian, kGreek}, none, own));
        CHECK(own.Of(0x0141, kOwn) && own.Of(kGreek[1], kOwn) && !own.Of(kRussian[0], kOwn) && !(own.Of(kRussian[0])->faces & 3));
        CHECK(Make({L"Webdings", 400, false}, 24, {kPolish, kRussian, kGreek}, none, other) && other.Of(kGreek[1], 1) && !other.Of(0x0141, 1) && !other.Of(kRussian[0], 1));
        SetScripts(nullptr);
    }
    // a font of the draw layer grows by the letters asked of it: those alone, its own where they were; it doubles its height as it must,
    // every glyph's box still over its ink; past the most it keeps, all of them go and what is asked is there
    {
        render::Raster r;
        CHECK(render::RasterizeFont(r, L"Arial", 24, 700, glyphset::Base()));
        render::Font f;
        f.px = 24, f.chars = glyphset::Base(), f.ascent = r.ascent;
        render::FillFont(f, r), f.grows = true;
        const render::Glyph a = *render::GlyphFor(f, L'A');
        CHECK(render::GlyphFor(f, 0x0416) == &f.blank && render::GlyphFor(f, 0x0416) == &f.blank && render::GlyphFor(f, 0x81EA) == &f.blankSquare);
        CHECK(f.asks == L"\x0416\x81EA" && f.blank.advance > 0 && render::GlyphFor(f, 0x0102)->u0 == a.u0); // (a near letter stands meanwhile)
        const auto boxes = [](size_t n, size_t first) {
            Set s;
            for (size_t i = 0; i < n; ++i)
            {
                Glyph g;
                g.c = static_cast<wchar_t>(0x4E00 + first + i), g.face = 1, g.g.w = 20, g.g.h = 22, g.g.advance = 24;
                g.a.assign(20 * 22, static_cast<u8>(1 + (first + i) % 250));
                s.holds.push_back({g.c, 2, 2}), s.glyphs.push_back(g);
            }
            return s;
        };
        const auto inked = [&f](wchar_t c, u8 v) {
            const render::Glyph* g = render::GlyphFor(f, c);
            const int x = static_cast<int>(lroundf(g->u0 * f.texW)), y = static_cast<int>(lroundf(g->v0 * f.texH));
            return g->w == 20 && f.coverage[static_cast<size_t>(y) * f.texW + x] == v && f.coverage[static_cast<size_t>(y + 21) * f.texW + x + 19] == v &&
                   f.coverage[static_cast<size_t>(y - 1) * f.texW + x] == 0;
        };
        const std::wstring two = L"\x4E01\x4E02";
        Grown g = Into(f, boxes(100, 0), &two);
        CHECK(g.put.size() == 2 && inked(0x4E01, 2) && inked(0x4E02, 3) && f.grown == 1 && f.chars.size() == f.own + 2 && !f.glyphs.count(0x4E03));
        const int before = f.texH;
        std::wstring many;
        for (int i = 0; i < 2000; ++i)
            many += static_cast<wchar_t>(0x4E00 + i);
        g = Into(f, boxes(2000, 0), &many);
        CHECK(g.put.size() == 1998 && g.taller && f.texH > before && !g.emptied && inked(0x4E01, 2) && inked(0x4E00 + 1999, 1 + 1999 % 250));
        const render::Glyph* now = render::GlyphFor(f, L'A');
        CHECK(now->w == a.w && now->advance == a.advance && fabsf(now->v0 * f.texH - a.v0 * before) < 0.01f && f.flatOf == f.glyphs.size());
        many.clear();
        for (int i = 0; i < 2500; ++i)
            many += static_cast<wchar_t>(0x4E00 + 3000 + i);
        g = Into(f, boxes(2500, 3000), &many);
        CHECK(g.emptied && !f.glyphs.count(0x4E01) && inked(0x4E00 + 3000, 1) && inked(0x4E00 + 5499, 1 + 5499 % 250) && f.chars.size() == f.own + 2500 && render::GlyphFor(f, L'A')->w == a.w);
        Set none, mark;
        const std::wstring dagger = L"\x2020";
        mark.holds.push_back({0x2020, 2, 2}), mark.glyphs.push_back(boxes(1, 0).glyphs[0]), mark.glyphs[0].c = 0x2020;
        CHECK(Into(f, mark, &dagger).put.empty()); // (a mark another face holds: the plain one stands)
    }
    // the file: what was made is kept, read once, and grows
    {
        const std::string dir = TempPath("fontcache", "letters_test");
        const std::wstring to = str::Widen(dir);
        std::error_code ec;
        std::filesystem::remove_all(to, ec), std::filesystem::create_directories(to, ec);
        fontcache::Forget();
        Set a, b;
        CHECK(fontcache::Letters(a, L"Arial", 24, 700, false, {}, to) && a.glyphs.empty());
        CHECK(std::filesystem::is_empty(to, ec)); // (a player who meets none has no file)
        CHECK(fontcache::Letters(a, L"Arial", 24, 700, false, {kRussian}, to) && a.glyphs.size() == kRussian.size());
        fontcache::Forget();
        const unsigned gdi = fontcache::Now().gdi;
        CHECK(fontcache::Letters(b, L"Arial", 24, 700, false, {}, to) && b.glyphs.size() == a.glyphs.size() && fontcache::Now().gdi == gdi);
        for (size_t i = 0; i < a.glyphs.size() && i < b.glyphs.size(); ++i)
            CHECK(a.glyphs[i].c == b.glyphs[i].c && a.glyphs[i].a == b.glyphs[i].a && a.glyphs[i].g.advance == b.glyphs[i].g.advance);
        CHECK(fontcache::Letters(b, L"Arial", 24, 700, false, {kRussian}, to) && fontcache::Now().gdi == gdi); // (nothing new: nothing made)
        CHECK(fontcache::Letters(b, L"Arial", 24, 700, false, {kGreek}, to) && b.glyphs.size() > a.glyphs.size());
        fontcache::Forget();
        std::filesystem::remove_all(to, ec);
    }
    // the atlas: no maker, or a Western text: as ever
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    {
        h2::Atlas at;
        h2::Atlas::Font* f = at.FontAt(20, 1, src);
        const h2::Atlas::Run run = at.RunOf(*f, kRussian, src);
        CHECK(run[0] == L'?' && !at.waits);
    }
    Maker m;
    src.ctx = &m, src.letters = MakeBoxes;
    {
        h2::Atlas at;
        at.laterLetters = Later;
        h2::Atlas::Font* f = at.FontAt(20, 1, src);
        CHECK(f && m.loads == 1);
        const std::wstring west = L"O\x2019Steen 42";
        const h2::Atlas::Run w = at.RunOf(*f, west, src);
        CHECK(w[0] == L'O' && w[1] == L'\'' && w[8] == L'4' && !at.waits && f->flat.size() == h2::Atlas::Font::kMade);
        // asked once, whoever asks; blank meanwhile, a letter with a near one that one; the digits and the Western word their own
        const std::wstring s = L"Go " + kRussian + L" " + kPolish + L" 7";
        const h2::Atlas::Run r0 = at.RunOf(*f, s, src);
        (void)at.RunOf(*f, s, src);
        CHECK(r0[0] == L'G' && r0[3] == h2::Atlas::Font::kBlank && r0[10] == L'L' && r0[15] == L'7' && at.waits == 4);
        CHECK(!at.LettersBack() && g_jobs.empty());
        at.SendLetters(), at.SendLetters();
        CHECK(g_jobs.size() == 1 && m.asked.empty() && !at.LettersBack());
        RunJobs();
        CHECK((m.asked == std::vector<std::wstring>{kRussian, kPolish}) && at.LettersBack() && !at.LettersBack());
        const unsigned long long waits = at.waits;
        const h2::Atlas::Run r1 = at.RunOf(*f, s, src);
        CHECK(at.waits == waits && r1[0] == L'G' && r1[3] >= h2::Atlas::Font::kMade && r1[15] == L'7');
        // (the gap after a word is its face's: before a Western word, the Western one)
        CHECK(at.Advance(*f, L' ', r1[9]) == 77 && at.Advance(*f, L' ', r1[14]) == 77 && r1[2] == L' ');
        // (the Polish word stands in one face: its plain "d" is the other face's too)
        CHECK(r1[12] >= h2::Atlas::Font::kMade && at.Advance(*f, s[12], r1[12]) == 22 && at.Advance(*f, L'd', L'd') != 22);
        const h2::Atlas::Glyph* g = at.Use(*f, r1[3]);
        CHECK(g && g->placed && g->w == 20 + 2 * 2 && at.Texels()[static_cast<size_t>(g->y + 4) * h2::Atlas::kW + g->x + 4] >> 24 == 200);
        // a word being typed keeps the letters it had: the new one alone is blank
        {
            const std::wstring more = kRussian + L"\x0429";
            const h2::Atlas::Run typed = at.RunOf(*f, more, src);
            CHECK(typed[0] == r1[3] && typed[5] == r1[8] && typed[6] == h2::Atlas::Font::kBlank && at.waits == waits + 1);
            at.waits = waits, at.SendLetters(), RunJobs(), (void)at.LettersBack();
        }
        // what no face holds: the box, asked no more
        const std::wstring lost = L"\x0416";
        (void)at.RunOf(*f, lost, src), at.SendLetters(), RunJobs();
        CHECK(at.LettersBack() && at.RunOf(*f, lost, src)[0] >= h2::Atlas::Font::kMade && at.waits == waits + 1);
        // a maker that fails is asked once
        m.answers = false;
        const std::wstring bad = L"\x0417\x0417";
        (void)at.RunOf(*f, bad, src), at.SendLetters(), RunJobs();
        CHECK(at.LettersBack() && at.RunOf(*f, bad, src)[0] == h2::Atlas::Font::kBlank);
        at.SendLetters();
        CHECK(g_jobs.empty());
        m.answers = true;
        // the most a face keeps, letters met text after text (the maker's answers hold all it ever made): past it those shown longest ago
        // go, and what was shown the frame before stands still
        std::wstring last;
        for (int i = 0; i < 150; ++i)
        {
            std::wstring many;
            for (int k = 0; k < 40; ++k)
                many += static_cast<wchar_t>(0x4E00 + 40 * i + k);
            (void)at.RunOf(*f, many, src), at.SendLetters(), RunJobs(), (void)at.LettersBack();
            const unsigned long long before = at.waits;
            const h2::Atlas::Run now = at.RunOf(*f, many, src);
            CHECK(at.waits == before && now[39] >= h2::Atlas::Font::kMade && now[39] < f->flat.size());
            if (i)
                (void)at.RunOf(*f, last, src);
            CHECK(at.waits == before);
            last = many;
        }
        // (this maker has two forms of each sign: 12000 in all, half of what is kept let go at a time)
        CHECK(at.lettersDropped >= 1 && at.lettersDropped <= 5 && f->more.size() <= h2::Atlas::kLettersMost && f->used.size() == f->more.size());
        CHECK(f->raster.coverage.size() == static_cast<size_t>(f->raster.texW) * f->raster.texH);
        at.Clear();
    }
    // a page of 2000 different signs: there after one job, and from then on it stands still
    {
        Maker all;
        h2::FontSource of = src;
        of.ctx = &all;
        h2::Atlas at;
        at.laterLetters = Later;
        h2::Atlas::Font* f = at.FontAt(20, 1, of);
        std::vector<std::wstring> page(50);
        for (int i = 0; i < 2000; ++i)
            page[static_cast<size_t>(i / 40)] += static_cast<wchar_t>(0x4E00 + i);
        for (int frame = 0; frame < 6; ++frame)
        {
            const unsigned long long waits = at.waits;
            const bool came = at.LettersBack();
            for (const std::wstring& row : page)
                (void)at.RunOf(*f, row, of);
            CHECK(came == (frame == 1) && (at.waits == waits) == (frame > 0));
            at.SendLetters(), RunJobs();
        }
        CHECK(all.asked.size() == 50 && !at.lettersDropped);
        // off the game's thread the worker is waited for: whole at once, nothing left to come back; a job let go unrun is asked again
        h2::Atlas made;
        made.laterLetters = Later, made.holdLetters = HoldNow;
        f = made.FontAt(24, 1, of);
        CHECK(made.RunOf(*f, page[0], of)[0] >= h2::Atlas::Font::kMade && !made.waits && !made.LettersBack());
        made.holdLetters = nullptr;
        const std::wstring lone = L"\x9FA0";
        (void)made.RunOf(*f, lone, of), made.SendLetters(), g_jobs.clear();
        CHECK(made.LettersBack() && made.RunOf(*f, lone, of)[0] == h2::Atlas::Font::kBlankSquare);
        made.SendLetters(), RunJobs();
        CHECK(made.LettersBack() && made.RunOf(*f, lone, of)[0] >= h2::Atlas::Font::kMade);
    }
    // with no worker (a frame it makes itself): made at once. And the painter: a word's width is its letters', its ink finite
    {
        h2::Atlas at;
        h2::Lists out;
        const h2::Look& look = h2::BaseLook();
        h2::Painter p(out, at, src, look, 1.5f, 14);
        const float plain = p.Width(L"ab", 20), w = p.Width(kRussian, 20);
        CHECK(plain > 0 && w > 0 && !at.waits && fabsf(p.Word(100, 100, kRussian, 20, "la") - w) < 0.01f && p.ok);
        CHECK(out.v[h2::kLWords].size() == kRussian.size() * 6);
        float top = 0, foot = 0;
        CHECK(p.InkRows(kRussian, 20, top, foot) && foot > top);
        CHECK(p.Fit(kRussian + kRussian, 20, w * 1.2f).find(L"...") != std::wstring::npos);
    }
}
