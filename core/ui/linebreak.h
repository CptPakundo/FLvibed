// The subtitles' line breaking (moved out of display.cpp on 29 Oct 2026 unchanged, so the unit tests can hold it:
// tests\unit\linebreak_test.cpp): words, the best two-row break, pages that follow sentences and the even split of a
// sentence too long for one page. The text width is a callback (display.cpp: the subtitle font); `nameWords` = the
// words of an inline "Name:" prefix at the block's start (0 none), inside which no row or page is cut.
// In core\ui since 9 Dec 2026: one rule for the subtitles and HUD 2's spoken line (modules\hud\src\h2\h2_edges_talk.cpp),
// and one for every text HUD 2 sets in rows (Rows: the cards, the chat, the objective).
#pragma once
#include "../game/glyphset.h"

#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace linebreak
{
struct Fit
{
    int (*width)(const std::wstring& text, const void* ctx); // pixels
    const void* ctx;
    int maxW;         // a row's width
    size_t nameWords; // the inline name prefix's words (0 none)
};

std::vector<std::wstring> SplitWords(const std::wstring& s);
std::wstring Join(const std::vector<std::wstring>& w, size_t a, size_t b);
// An article / preposition / pronoun a row should not end on.
bool WeakWord(const std::wstring& w);
// The word ends a sentence (. ? ! ...), or with !sentenceOnly a clause (, ; : en dash) too.
bool EndsClause(const std::wstring& word, bool sentenceOnly);
// Best two-row split of words[a,b): the index of the second row's first word, 0 when no split fits. Both rows fit, the
// top row a little shorter (bottom-heavy pyramid), no row ending in a weak word, a clause / sentence end preferred,
// never inside the name, never between two capitalised words of a name, and rather not where it Strands words.
size_t BestBreak(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b);
// A break before word k of the page [a,b) leaves a sentence's first one or two words at a row's end, after another sentence, or its
// last word alone at the next row's start, before another.
bool Strands(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b, size_t k);
// Words [a,b) fit on one page: one row, or two rows with a valid break.
bool FitsPage(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b);
// Splits words [a,b) (too long for one page) into the fewest pages of about equal length, at clause ends where possible.
void SplitEven(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b,
               std::vector<std::pair<size_t, size_t>>& out);
// A block's pages as word spans: whole sentences share a page while they fit in two rows that tear none of them (Strands); a
// sentence too long for one page is cut into even parts at clause ends.
std::vector<std::pair<size_t, size_t>> PageSpans(const Fit& f, const std::vector<std::wstring>& w);

// A line that stands in a PANEL fills it (the maintainer, 21 Dec 2026: "make full use of the space they have"): the fewest pages of
// `most` rows, then the fewest rows its width allows; among those the breaks that read best - at a sentence's end, else a clause's,
// no sentence's first words or last one torn off, no name or number of one cut, no row ending in a weak word, the rows about even; a
// page takes on the next sentence up to a clause's end rather than leave a row empty. Each page's rows as word spans, in order; a word
// wider than the row has one to itself. (Free-standing subtitles keep PageSpans' even pairs of rows. Fit::nameWords is not read: a
// panel has the name in a row of its own.)
using RowSpans = std::vector<std::pair<size_t, size_t>>;
std::vector<RowSpans> FillPages(const Fit& f, const std::vector<std::wstring>& w, size_t most);
// ... and where the panel is as wide as its words, the narrowest row, `least` or wider, on which FillPages takes no row more than on
// f.maxW: the same words in the same rows on the least of the screen.
int NarrowRow(const Fit& f, const std::vector<std::wstring>& w, int least);

// A reading text's rows (a card's words, a chat line, an objective): each filled with the words that fit, its own line
// breaks kept; the first row `first` wide (beside a name), the rest `room`; a first row no word fits beside the name stays
// empty. A word wider than a whole row is cut at a letter. `most` rows at most (0 as many as it needs): the last holds all
// that is left, for its caller to cut. `width(text)`: in the same unit as the rooms; or `width(at, n)`, the
// n letters of `s` from `at` on, for a text not all of one face.
// A row breaks at a space, and beside a Chinese or Japanese sign, whose texts have none (glyphset::BreaksBeside).
inline size_t NextBreak(const std::wstring& s, size_t from, size_t row) // the first place from `from` on, in a row that starts at `row`
{
    for (size_t p = from; p < s.size(); ++p)
        if (s[p] == L' ' || (p > row && (glyphset::BreaksBeside(s[p]) || glyphset::BreaksBeside(s[p - 1])) && !glyphset::SquareEnd(s[p])))
            return p;
    return std::wstring::npos;
}
template <class Width>
std::vector<std::wstring> Rows(const std::wstring& s, float first, float room, size_t most, Width&& width)
{
    const auto wide = [&](size_t from, size_t n) {
        if constexpr (std::is_invocable_v<Width&, size_t, size_t>)
            return width(from, n);
        else
            return width(s.substr(from, n));
    };
    std::vector<std::wstring> out;
    for (size_t at = 0; at < s.size();)
    {
        size_t end = s.find(L'\n', at); // (the text's own line)
        end = end == std::wstring::npos ? s.size() : end;
        if (most && out.size() + 1 == most)
        {
            std::wstring rest = s.substr(at);
            for (wchar_t& c : rest)
                c = c == L'\n' ? L' ' : c;
            out.push_back(rest);
            break;
        }
        const float r = out.empty() ? first : room;
        size_t cut = end; // where this row ends
        if (wide(at, end - at) > r)
        {
            cut = at;
            for (size_t sp = NextBreak(s, at, at); sp < end && wide(at, sp - at) <= r; sp = NextBreak(s, sp + 1, at))
                cut = sp;
            if (cut == at && out.empty() && first < room)
            {
                out.emplace_back();
                continue;
            }
            if (cut == at)
                for (cut = at + 1; cut < end && wide(at, cut + 1 - at) <= r;)
                    ++cut;
        }
        out.push_back(s.substr(at, cut - at));
        for (at = cut; at < end && s[at] == L' ';) // (the spaces and the line's end it broke at)
            ++at;
        at += at == end;
    }
    while (!out.empty() && out.back().empty())
        out.pop_back();
    return out;
}

// A line's time on screen (s, from its start; moved out of display.cpp on 17 Nov 2026 unchanged): the audio plus the linger,
// at least 0.3 s a word (BBC reading speed) and 1.25 s, rounded up to 0.25 s; `readMin` its reading minimum alone.
double Quarter(double s);
double OnScreen(double audioSeconds, double linger, int words);
double ReadMin(int words);
// Each page's [t0, t1) over `span` s on screen (moved out of display.cpp's Layout on 17 Nov 2026 unchanged): in proportion
// to the page's characters (`pageChars`: its rows' characters + 1 each) of `totalChars`, the last page to the end. With
// the line's word starts (`wordStarts`, one per text word, -1 unplaced; used when they cover the `wordCount` words after
// the `nameWords` of an inline name) a later page turns when its first word is spoken, if every page then lasts at least
// 0.25 s and the last starts by span - 0.25 s; else the estimate stands.
std::vector<std::pair<float, float>> PageTimes(const std::vector<float>& pageChars, float totalChars, float span,
                                               const std::vector<std::pair<size_t, size_t>>& spans, size_t nameWords,
                                               size_t wordCount, const std::vector<float>& wordStarts);
} // namespace linebreak
