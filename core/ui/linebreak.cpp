// core\ui\linebreak.h - the bodies as they were in display.cpp, the font width and the name
// prefix now parameters (Fit) instead of display.cpp's g_font / s_nameWords.
#include "linebreak.h"

#include <algorithm>
#include <cmath>

namespace linebreak
{
static bool InName(const Fit& f, size_t k) { return k <= f.nameWords; }

bool WeakWord(const std::wstring& w)
{
    static const wchar_t* weak[] = {L"a",     L"an",   L"the", L"to",   L"of", L"in",   L"on",  L"at",  L"for",
                                    L"and",   L"with", L"by",  L"from", L"my", L"your", L"our", L"his", L"her",
                                    L"their", L"its",  L"is",  L"be",   L"or", L"but",  L"as",  L"if",  L"no"};
    std::wstring l;
    for (wchar_t c : w)
        l += static_cast<wchar_t>(towlower(c));
    for (const wchar_t* x : weak)
        if (l == x)
            return true;
    return false;
}

std::vector<std::wstring> SplitWords(const std::wstring& s)
{
    std::vector<std::wstring> out;
    std::wstring cur;
    for (wchar_t c : s)
    {
        if (c == L' ')
        {
            if (!cur.empty())
                out.push_back(cur), cur.clear();
        }
        else
            cur += c;
    }
    if (!cur.empty())
        out.push_back(cur);
    return out;
}

std::wstring Join(const std::vector<std::wstring>& w, size_t a, size_t b)
{
    std::wstring s;
    for (size_t i = a; i < b; ++i)
        s += (i > a ? L" " : L"") + w[i];
    return s;
}

size_t BestBreak(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b)
{
    const int maxW = f.maxW;
    size_t best = 0;
    double bestCost = 1e30;
    for (size_t k = a + 1; k < b; ++k)
    {
        // never inside the name; right after it ("Name:" alone on the first row) only when nothing else fits (user, 22
        // Oct 2026: a long "Name \xB7 Faction" with a short line had no valid break, and the page was cut after the
        // name's first word - "Agent" alone, the rest uncoloured)
        if (InName(f, k) && k != f.nameWords)
            continue;
        const int w1 = f.width(Join(w, a, k), f.ctx), w2 = f.width(Join(w, k, b), f.ctx);
        if (w1 > maxW || w2 > maxW)
            continue;
        double cost = std::abs(w1 - w2) + (w1 > w2 ? (w1 - w2) * 0.5 : 0);
        if (k == f.nameWords)
            cost += maxW * 4.0;
        if (WeakWord(w[k - 1]))
            cost += maxW * 0.5;
        const wchar_t last = w[k - 1].back();
        if (last == L'.' || last == L'?' || last == L'!' || last == L'\x2026')
            cost -= maxW * 0.7; // a sentence per row reads best
        else if (last == L',' || last == L';' || last == L':' || last == L'\x2013')
            cost -= maxW * 0.3;
        // never split a name ("Fort / Bush", "Planet / Manhattan")
        if (iswupper(w[k - 1][0]) && iswupper(w[k][0]) && iswalpha(last))
            cost += maxW * 0.6;
        if (Strands(f, w, a, b, k))
            cost += maxW * 0.5;
        if (cost < bestCost)
            bestCost = cost, best = k;
    }
    return best;
}

bool Strands(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b, size_t k)
{
    if (k <= a || k >= b || EndsClause(w[k - 1], true))
        return false;
    size_t from = k; // (the broken sentence's first word on this page, and its end)
    while (from > a && from > f.nameWords && !EndsClause(w[from - 1], true))
        --from;
    if (from > a && from > f.nameWords && k - from <= 2)
        return true;
    return EndsClause(w[k], true) && k + 1 < b;
}

bool EndsClause(const std::wstring& word, bool sentenceOnly)
{
    const wchar_t c = word.back();
    if (c == L'.' || c == L'?' || c == L'!' || c == L'\x2026')
        return true;
    return !sentenceOnly && (c == L',' || c == L';' || c == L':' || c == L'\x2013');
}

bool FitsPage(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b)
{
    return f.width(Join(w, a, b), f.ctx) <= f.maxW || BestBreak(f, w, a, b) != 0;
}

void SplitEven(const Fit& f, const std::vector<std::wstring>& w, size_t a, size_t b,
               std::vector<std::pair<size_t, size_t>>& out)
{
    const int maxW = f.maxW;
    while (a < b)
    {
        if (FitsPage(f, w, a, b))
        {
            out.push_back({a, b});
            return;
        }
        const int total = f.width(Join(w, a, b), f.ctx);
        const int pages = std::max(2, (total + 2 * maxW * 9 / 10 - 1) / (2 * maxW * 9 / 10));
        const int target = total / pages;
        // the cut nearest the even share that still fits, preferring a clause end
        size_t best = 0;
        double bestCost = 1e30;
        for (size_t k = a + 1; k < b && (InName(f, k) || FitsPage(f, w, a, k)); ++k)
        {
            if (InName(f, k))
                continue;
            const int wk = f.width(Join(w, a, k), f.ctx);
            double cost = std::abs(wk - target);
            if (EndsClause(w[k - 1], false))
                cost -= maxW * 0.4;
            if (WeakWord(w[k - 1]))
                cost += maxW * 0.5;
            if (cost < bestCost)
                bestCost = cost, best = k;
        }
        if (!best) // nothing fits: one word per page, but the name whole
            best = std::max(a + 1, a < f.nameWords ? f.nameWords + 1 : 0);
        out.push_back({a, best});
        a = best;
    }
}

std::vector<std::pair<size_t, size_t>> PageSpans(const Fit& f, const std::vector<std::wstring>& w)
{
    std::vector<std::pair<size_t, size_t>> spans;
    size_t a = 0;
    while (a < w.size())
    {
        size_t e = std::max(a + 1, f.nameWords + 1); // a name ending in "." ("Dr.") is no sentence end
        while (e < w.size() && !EndsClause(w[e - 1], true))
            ++e;
        if (!FitsPage(f, w, a, e))
        {
            SplitEven(f, w, a, e, spans);
            a = e;
            continue;
        }
        // extend with further whole sentences while they fit
        for (;;)
        {
            size_t g = e + 1;
            if (e >= w.size())
                break;
            while (g < w.size() && !EndsClause(w[g - 1], true))
                ++g;
            if (!FitsPage(f, w, a, g))
                break;
            // (nor where the two rows would tear a sentence's first words or its last one off it - "Alpha 1-1. This / is Planet
            // Manhattan. ..." -: the next sentence takes a page of its own, unless it is so short that it would flash by)
            if (g - e >= 3 && f.width(Join(w, a, g), f.ctx) > f.maxW && Strands(f, w, a, g, BestBreak(f, w, a, g)))
                break;
            e = g;
        }
        spans.push_back({a, e});
        a = e;
    }
    return spans;
}

namespace
{
// a title before a name ("Mr. Trent"): its dot ends no sentence
bool Title(const std::wstring& w) { return w == L"Mr." || w == L"Mrs." || w == L"Ms." || w == L"Dr." || w == L"Prof."; }
// what a break after the row [a,k) costs the reader, in row widths; `page`: the next words stand on the next page
double BreakCost(const std::vector<std::wstring>& w, size_t a, size_t k, bool page)
{
    auto ends = [&](size_t i) { return EndsClause(w[i], true) && !Title(w[i]); };
    if (ends(k - 1))
        return -0.7;
    const std::wstring &last = w[k - 1], &next = w[k];
    const bool clause = EndsClause(last, false) && !Title(last);
    double cost = clause ? (page ? 0 : -0.3) : (page ? 0.6 : 0);
    if (WeakWord(last))
        cost += 0.5;
    // a name and its number ("Fort / Bush", "Mr. / Trent", "Alpha / 1-1"): over all that the other breaks cost, under a row more
    // (FillPages' kRow), so it is cut only where every other way takes a row or a page; and a dash at a row's start
    if (Title(last) || (iswupper(last[0]) && iswalpha(last.back()) && (iswupper(next[0]) || iswdigit(next[0]))))
        cost += 100;
    if (next == L"\x2013" || next == L"-")
        cost += 0.5;
    // a sentence's first one or two words after another's end, its last word alone in the next row
    size_t from = k;
    while (from > a && !ends(from - 1))
        --from;
    if (from > a && k - from <= 2)
        cost += 0.5;
    if (ends(k) || k + 1 == w.size())
        cost += 0.5;
    return cost;
}
} // namespace

std::vector<RowSpans> FillPages(const Fit& f, const std::vector<std::wstring>& w, size_t most)
{
    constexpr double kRow = 1000;  // (a row more: over all that its breaks could save)
    constexpr double kEmpty = 0.5; // (a page's row left empty before the next page)
    constexpr double kFlash = 0.8; // (a last page of one or two words)
    const size_t n = w.size();
    most = std::max<size_t>(1, most);
    std::vector<RowSpans> out;
    if (!n)
        return out;
    // each row that fits, by its first word: its share of the width left empty
    std::vector<std::vector<double>> left(n);
    for (size_t a = 0; a < n; ++a)
        for (size_t b = a + 1; b <= n; ++b)
        {
            const int wide = f.width(Join(w, a, b), f.ctx);
            if (wide > f.maxW && b > a + 1)
                break;
            left[a].push_back(std::max(0.0, 1.0 - static_cast<double>(wide) / std::max(1, f.maxW)));
        }
    size_t rows = 0;
    for (size_t a = 0; a < n; a += left[a].size())
        ++rows;
    // the cheapest way to each row's place on the fewest pages with each word next
    struct At
    {
        double cost = 1e30;
        size_t place = 0, word = 0; // the row before: its place and its first word
    };
    const size_t places = (rows + most - 1) / most * most;
    std::vector<At> ways((places + 1) * (n + 1));
    auto at = [&](size_t p, size_t k) -> At& { return ways[p * (n + 1) + k]; };
    auto go = [&](size_t p, size_t k, double cost, size_t fromP, size_t fromK) {
        if (At& t = at(p, k); cost < t.cost)
            t = {cost, fromP, fromK};
    };
    at(0, 0).cost = 0;
    for (size_t p = 0; p < places; ++p)
        for (size_t a = 0; a < n; ++a)
        {
            const double had = at(p, a).cost;
            if (had >= 1e30)
                continue;
            for (size_t i = 0; i < left[a].size(); ++i)
            {
                const size_t k = a + 1 + i, next = p + 1, turn = (p / most + 1) * most;
                const double cost = had + kRow + left[a][i] * left[a][i];
                if (k == n)
                    go(places, n, cost + (p > 0 && p % most == 0 && n - a <= 2 ? kFlash : 0), p, a);
                else
                {
                    if (next < turn)
                        go(next, k, cost + BreakCost(w, a, k, false), p, a);
                    if (turn < places)
                        go(turn, k, cost + BreakCost(w, a, k, true) + kEmpty * static_cast<double>(turn - next), p, a);
                }
            }
        }
    out.resize(places / most);
    for (size_t p = places, k = n; k > 0;)
    {
        const At t = at(p, k);
        RowSpans& page = out[t.place / most];
        page.insert(page.begin(), {t.word, k});
        p = t.place, k = t.word;
    }
    return out;
}

int NarrowRow(const Fit& f, const std::vector<std::wstring>& w, int least)
{
    for (const std::wstring& one : w) // (no word is cut)
        least = std::max(least, f.width(one, f.ctx));
    auto rows = [&](int wide) {
        size_t n = 0;
        for (size_t a = 0, b; a < w.size(); a = b, ++n)
            for (b = a + 1; b < w.size() && f.width(Join(w, a, b + 1), f.ctx) <= wide;)
                ++b;
        return n;
    };
    const size_t need = rows(f.maxW);
    int low = std::min(least, f.maxW), high = f.maxW; // (`high` always takes no row more)
    while (low < high)
        if (const int mid = low + (high - low) / 2; rows(mid) <= need)
            high = mid;
        else
            low = mid + 1;
    return high;
}

double Quarter(double s) { return std::ceil(s * 4.0 - 1e-9) / 4.0; } // rounded up to the next 0.25 s

double OnScreen(double audioSeconds, double linger, int words)
{
    // on screen for the audio plus a short linger, but at least 0.3 s per word (BBC reading speed)
    const double shown = std::max<double>(audioSeconds + linger, 0.3 * words);
    return Quarter(std::max(1.25, shown));
}

double ReadMin(int words) { return Quarter(std::max(1.25, 0.3 * words)); }

std::vector<std::pair<float, float>> PageTimes(const std::vector<float>& pageChars, float totalChars, float span,
                                               const std::vector<std::pair<size_t, size_t>>& spans, size_t nameWords,
                                               size_t wordCount, const std::vector<float>& wordStarts)
{
    // Pages are spread over the time on screen (audio + linger) in proportion to their characters. (Timed over the audio
    // alone for a few hours on 22 Oct 2026: the next page then came before the speaker had finished the last one, and a
    // short first page - "Hello." - flashed by; the user preferred this.)
    std::vector<std::pair<float, float>> out;
    float t = 0;
    for (float chars : pageChars)
    {
        const float t0 = t;
        t += span * chars / totalChars;
        out.emplace_back(t0, t);
    }
    if (!out.empty())
        out.back().second = span;
    // With the line's word timings (the review's forced alignment, user 22 Oct 2026: "a forced alignment model we could
    // run on the sound files"), a page turns when its first word is spoken: King's 15 s briefing turns on his pauses.
    // The first page shows from the line's start, the last holds through the linger; a page that would last under
    // 0.25 s keeps the estimate's timing (a timing that does not fit the line is not used). A line taken over in the
    // middle (core\ui\talk.h Starts: 0 for what is said by then) starts on the page that is being said.
    if (out.size() > 1 && out.size() == spans.size() && wordStarts.size() + nameWords == wordCount)
    {
        std::vector<float> t0(spans.size(), 0.0f);
        bool ok = true;
        for (size_t k = 1; k < spans.size() && ok; ++k)
        {
            const size_t i = std::max(spans[k].first, nameWords) - nameWords;
            t0[k] = wordStarts[i] >= 0 ? wordStarts[i] : out[k].first; // a word the aligner could not place: estimate
            const bool said = t0[k - 1] == 0 && wordStarts[i] >= 0 && (wordStarts[i] == 0 || (k > 1 && t0[k] < 0.25f));
            t0[k] = said ? 0 : t0[k];
            ok = said || (t0[k] >= t0[k - 1] + 0.25f && t0[k] <= span - 0.25f);
        }
        if (ok)
            for (size_t k = 0; k < spans.size(); ++k)
                out[k] = {t0[k], k + 1 < spans.size() ? t0[k + 1] : span};
    }
    return out;
}
} // namespace linebreak
