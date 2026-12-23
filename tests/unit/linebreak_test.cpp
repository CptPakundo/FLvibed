// modules\subtitles\src\impl\linebreak.cpp (the subtitles' row and page breaking, moved out of display.cpp 29 Oct 2026; it had no
// tests: SWEEP_2026-10-29 #10). A monospace width (10 px a character) makes the expectations exact. Then every shipped
// subtitle line (modules\subtitles\data\subtitles.tsv) is laid out at three widths: the pages cover the line's words in order,
// each page fits two rows, no cut falls inside the name prefix.
#include "test.h"

#include "../../core/ui/linebreak.h"

#include <windows.h>

using linebreak::Fit;

static int Mono(const std::wstring& s, const void*) { return static_cast<int>(s.size()) * 10; }
static Fit F(int maxChars, size_t nameWords = 0) { return {Mono, nullptr, maxChars * 10, nameWords}; }
static std::vector<std::wstring> W(const wchar_t* s) { return linebreak::SplitWords(s); }

static std::wstring Widen(const std::string& s)
{
    std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), static_cast<int>(w.size()));
    return w;
}

void Test_linebreak()
{
    // words: runs of spaces collapse; Join puts single spaces back
    CHECK(W(L"  a  bb c ").size() == 3);
    { // the pages of a line of six words, two each, 10 s: by the words' times; one taken over in the middle goes on where the voice is
        const std::vector<std::pair<size_t, size_t>> two = {{0, 2}, {2, 4}, {4, 6}};
        auto turns = [&](const std::vector<float>& words, float span) {
            const auto t = linebreak::PageTimes({10, 10, 10}, 30, span, two, 0, 6, words);
            return std::vector<float>{t[0].first, t[1].first, t[2].first};
        };
        CHECK(turns({0, 1, 2, 3, 8, 9}, 10) == (std::vector<float>{0, 2, 8}));
        CHECK(turns({0, 0, 0, 0, 3, 4}, 5) == (std::vector<float>{0, 0, 3})); // (the second page is being said)
        CHECK(turns({0, 0, 0, 0, 0, 0}, 2) == (std::vector<float>{0, 0, 0})); // (the last)
        const std::vector<float> guess = turns({}, 9);
        CHECK(guess[1] > 2.9f && guess[1] < 3.1f && turns({0, 1, 8, 8, 2, 3}, 9) == guess); // (times that do not fit: the estimate)
    }
    CHECK(linebreak::Join(W(L"a  bb c"), 0, 3) == L"a bb c");

    // one row when it fits; no break at all when it fits one row is the caller's choice (FitsPage)
    CHECK(linebreak::FitsPage(F(40), W(L"Short line."), 0, 2));

    // a sentence end wins the break: "Go now." / "The base is under attack."
    {
        const auto w = W(L"Go now. The base is under attack.");
        CHECK(linebreak::BestBreak(F(26), w, 0, w.size()) == 2);
    }
    // never after a weak word, never inside a capitalised name ("Planet / Manhattan")
    {
        const auto w = W(L"We fly to Planet Manhattan and land there");
        const size_t k = linebreak::BestBreak(F(28), w, 0, w.size());
        CHECK(k != 0);
        CHECK(!linebreak::WeakWord(w[k - 1]));
        CHECK(!(w[k - 1] == L"Planet" && w[k] == L"Manhattan"));
    }
    // the bottom-heavy pyramid: with no clause to prefer, the top row is not the longer one
    {
        const auto w = W(L"one two three four five six seven eight");
        const size_t k = linebreak::BestBreak(F(30), w, 0, w.size());
        CHECK(k != 0 && Mono(linebreak::Join(w, 0, k), nullptr) <= Mono(linebreak::Join(w, k, w.size()), nullptr));
    }
    // Rows: filled row by row, its own breaks kept, a word wider than a row cut at a letter, the last row all that is left
    {
        using L = std::vector<std::wstring>;
        auto rows = [](const wchar_t* s, size_t first, size_t room, size_t most) {
            return linebreak::Rows(s, static_cast<float>(first), static_cast<float>(room), most, [](const std::wstring& t) { return static_cast<float>(t.size()); });
        };
        CHECK(rows(L"", 5, 5, 0).empty());
        CHECK((rows(L"one two three", 7, 7, 0) == L{L"one two", L"three"}));
        CHECK((rows(L"one  two", 4, 4, 0) == L{L"one ", L"two"}));
        CHECK((rows(L"a\n\nb c\n", 9, 9, 0) == L{L"a", L"", L"b c"}));
        CHECK((rows(L"abcdefgh ij", 3, 3, 0) == L{L"abc", L"def", L"gh", L"ij"}));
        CHECK((rows(L"one two\nthree", 3, 9, 0) == L{L"one", L"two", L"three"}));
        CHECK((rows(L"three two", 3, 9, 0) == L{L"", L"three two"}));
        CHECK((rows(L"one two\nthree", 3, 3, 2) == L{L"one", L"two three"}));
        // (a text not all of one face: its letters from 4 to 6 twice as wide, by where they stand)
        const std::wstring mixed = L"one two two";
        const auto wide = [](size_t at, size_t n) {
            float w = 0;
            for (size_t i = at; i < at + n; ++i)
                w += i >= 4 && i < 7 ? 2.0f : 1.0f;
            return w;
        };
        CHECK((linebreak::Rows(mixed, 7.0f, 7.0f, 0, wide) == L{L"one", L"two", L"two"} && rows(mixed.c_str(), 7, 7, 0) == L{L"one two", L"two"}));
    }
    // the name prefix ("Juni:" = 1 word): no cut inside it; right after it only when nothing else fits
    {
        const auto w = W(L"Agent Juni: Trent, follow me to the station now.");
        const size_t k = linebreak::BestBreak(F(30, 2), w, 0, w.size());
        CHECK(k > 2);
        const auto narrow = W(L"Agent Juni: Go.");
        CHECK(linebreak::BestBreak(F(11, 2), narrow, 0, narrow.size()) == 2);
    }
    // no sentence is torn right after its first words, or before its last one, to share a page ("Alpha 1-1. This / is Planet ...",
    // the maintainer's session of 21 Dec 2026): the next takes a page of its own, but for one so short that it would flash by
    {
        const auto w = W(L"Freelancer Alpha 1-1. This is Planet Manhattan. Docking Ring cleared.");
        CHECK(linebreak::Strands(F(45), w, 0, w.size(), 4) && !linebreak::Strands(F(45), w, 0, w.size(), 3) && !linebreak::Strands(F(45), w, 0, w.size(), 7));
        CHECK(linebreak::Strands(F(45), w, 0, w.size(), 6) && !linebreak::Strands(F(45), w, 7, w.size(), 9));
        const auto s = linebreak::PageSpans(F(45), w);
        CHECK(s.size() == 2 && s[0].second == 7 && s[1].second == w.size());
        CHECK(linebreak::BestBreak(F(45), w, 0, 7) == 3);
        const auto yes = W(L"Are you still with us out there, Trent? Yes.");
        CHECK(linebreak::PageSpans(F(39), yes).size() == 1);
    }
    // a panel filled: the fewest pages, then rows; the breaks that read best among those
    {
        auto pages = [](const wchar_t* text, int chars) {
            const auto w = W(text);
            std::vector<std::wstring> out;
            for (const auto& page : linebreak::FillPages(F(chars), w, 3))
            {
                std::wstring s;
                for (const auto& r : page)
                    s += (s.empty() ? L"" : L" / ") + linebreak::Join(w, r.first, r.second);
                out.push_back(s);
            }
            return out;
        };
        using L = std::vector<std::wstring>;
        CHECK(pages(L"", 30).empty() && (pages(L"What?", 30) == L{L"What?"}));
        // (three rows needed: a sentence each; two enough: two, nothing torn)
        CHECK((pages(L"Freelancer Alpha 1-1. This is Planet Manhattan. Docking Ring cleared.", 35) ==
               L{L"Freelancer Alpha 1-1. / This is Planet Manhattan. / Docking Ring cleared."}));
        CHECK((pages(L"Freelancer Alpha 1-1. This is Planet Manhattan. Docking Ring cleared.", 50) ==
               L{L"Freelancer Alpha 1-1. / This is Planet Manhattan. Docking Ring cleared."}));
        // (no row left half empty where that costs a page)
        CHECK((pages(L"Trent, listen up. We are to escort the convoy from Fort Bush to the mining colony on Planet Pittsburgh.", 45) ==
               L{L"Trent, listen up. / We are to escort the convoy from Fort Bush / to the mining colony on Planet Pittsburgh."}));
        // (a title is no sentence's end; a name stays with its number)
        CHECK((pages(L"Hold on there, Mr. Trent, I see you now.", 26) == L{L"Hold on there, / Mr. Trent, I see you now."}));
        CHECK((pages(L"We have to go now to Freeport 7 at once.", 29) == L{L"We have to go now / to Freeport 7 at once."}));
        // (a name stays whole though the other break reads worse; cut only where it would cost a row)
        CHECK((pages(L"We go to the Planet Manhattan now, hurry", 27) == L{L"We go to the / Planet Manhattan now, hurry"}));
        CHECK((pages(L"We go to the Planet Manhattan now, hurry", 20) == L{L"We go to the Planet / Manhattan now, hurry"}));
        // (a word wider than the row has one to itself)
        CHECK((pages(L"a abcdefghijklmnop b", 8) == L{L"a / abcdefghijklmnop / b"}));
        // (a panel as wide as its words: no wider than its rows need, never under its name nor a word)
        const auto w = W(L"That's the Donau, Admiral Schultzky's flagship. Keep your distance.");
        const int unit = Mono(L"x", nullptr), narrow = linebreak::NarrowRow(F(60), w, 0);
        CHECK(narrow == 37 * unit && linebreak::FillPages(F(37), w, 3)[0].size() == linebreak::FillPages(F(60), w, 3)[0].size());
        CHECK((pages(L"That's the Donau, Admiral Schultzky's flagship. Keep your distance.", 37) ==
               L{L"That's the Donau, Admiral Schultzky's / flagship. Keep your distance."}));
        CHECK(linebreak::NarrowRow(F(60), w, 50 * unit) == 50 * unit && linebreak::NarrowRow(F(60), W(L"abcdefghij a"), 0) == 12 * unit);
        CHECK(linebreak::NarrowRow(F(8), W(L"a abcdefghijklmnop b"), 0) == 8 * unit);
    }
    // pages: two short sentences share a page; a long one is split evenly at a clause end
    {
        const auto w = W(L"Hello. Come in.");
        const auto s = linebreak::PageSpans(F(40), w);
        CHECK(s.size() == 1 && s[0].first == 0 && s[0].second == w.size());
        const auto l = W(L"We will hold the line here at the gate, and the convoy will pass behind us while the "
                         L"fighters keep the pirates busy on the far side of the field.");
        const auto p = linebreak::PageSpans(F(30), l);
        CHECK(p.size() >= 2);
        size_t at = 0;
        for (const auto& sp : p)
        {
            CHECK(sp.first == at && sp.second > sp.first);
            CHECK(linebreak::FitsPage(F(30), l, sp.first, sp.second));
            at = sp.second;
        }
        CHECK(at == l.size());
    }

    // every shipped line at three widths: full in-order coverage, every page fits (unless a single word is wider than
    // the row), no cut inside the name prefix
    if (!NeedInstall("the shipped subtitle lines (repository data)"))
        return;
    const std::vector<std::string> rows = ReadLines(g_test.install + "\\..\\..\\modules\\subtitles\\data\\subtitles.tsv");
    CHECK(rows.size() > 1000);
    int lines = 0, pages = 0, bad = 0;
    for (size_t r = 1; r < rows.size(); ++r)
    {
        // columns: id, voice, kind, source, sec, speaker, text
        std::vector<std::string> c;
        size_t a = 0;
        for (size_t b; (b = rows[r].find('\t', a)) != std::string::npos; a = b + 1)
            c.push_back(rows[r].substr(a, b - a));
        c.push_back(rows[r].substr(a));
        if (c.size() < 7 || c[6].empty())
            continue;
        ++lines;
        const std::wstring prefix = c[5].empty() ? L"" : Widen(c[5]) + L": ";
        const auto w = linebreak::SplitWords(prefix + Widen(c[6]));
        const size_t nameWords = prefix.empty() ? 0 : linebreak::SplitWords(prefix).size();
        for (const int chars : {32, 48, 70})
        {
            const Fit f = F(chars, nameWords);
            const auto spans = linebreak::PageSpans(f, w);
            size_t at = 0;
            bool ok = !spans.empty();
            for (const auto& sp : spans)
            {
                ok = ok && sp.first == at && sp.second > sp.first;
                ok = ok && (sp.second - sp.first == 1 || linebreak::FitsPage(f, w, sp.first, sp.second));
                ok = ok && !(sp.second < nameWords); // a page never ends inside the name
                at = sp.second;
            }
            ok = ok && at == w.size();
            // the panel's pages: in order, whole, each row in the width, as few rows as filling each needs, on as few pages of three
            const auto text = linebreak::SplitWords(Widen(c[6]));
            auto fits = [&](size_t a, size_t b) { return b - a == 1 || Mono(linebreak::Join(text, a, b), nullptr) <= chars * 10; };
            size_t next = 0, laid = 0, need = 0;
            const auto filled = linebreak::FillPages(F(chars), text, 3);
            for (const auto& page : filled)
                for (const auto& row : page)
                    ok = ok && page.size() <= 3 && row.first == next && row.second > row.first && fits(row.first, row.second), next = row.second, ++laid;
            for (size_t from = 0, to; from < text.size(); from = to, ++need)
                for (to = from + 1; to < text.size() && fits(from, to + 1);)
                    ++to;
            ok = ok && next == text.size() && laid == need && filled.size() == (need + 2) / 3;
            pages += static_cast<int>(spans.size());
            if (!ok && ++bad <= 5)
                fprintf(stderr, "  linebreak: line %s at %d chars: bad pages\n", c[0].c_str(), chars);
        }
    }
    CHECK(lines > 1000);
    CHECK(bad == 0);
    { // (no word alone in the last row where another break costs no row: its rows stand centred in the drawer)
        const auto w = linebreak::SplitWords(L"He is visiting Manhattan to attend a meeting with Jacobi");
        const auto p = linebreak::FillPages(F(50), w, 3);
        CHECK(p.size() == 1 && p[0].size() == 2 && p[0][1].second - p[0][1].first > 2);
    }
    if (g_test.verbose)
        printf("  linebreak: %d shipped lines laid out at 3 widths: %d pages, %d bad\n", lines, pages, bad);
}
