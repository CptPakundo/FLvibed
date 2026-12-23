// The letters a text asks of a face past its Western ones (h2_paint.h Atlas::RunOf): asked for as they are met, made by the host's
// worker, taken in at the next frame's start. Which face draws a word's letters is core\game\letters.h's one rule (FacesOf), told
// here by what the maker says holds each. A Western text comes here for one look along its letters, no more.
#include "h2_paint.h"

#include <algorithm>
#include <atomic>
#include <cstring>

namespace h2
{
struct Atlas::WordsOf // the words asked of one face
{
    int px = 0, stroke = 0, voice = 0;
    char type[8] = {};
    bool fallback = false; // (Font::fallback: the base Body draws it)
    std::vector<std::wstring> words;
    letters::Set made;
    bool ok = false;
    bool Same(const Font& f) const { return f.px == px && f.stroke == stroke && f.voice == voice && !strcmp(f.type, type); }
};
struct Atlas::LettersAsked
{
    FontSource src;
    std::vector<WordsOf> faces;
    bool ran = false;              // (false with `done`: the worker let the job go unrun, asked again)
    std::atomic<bool> done{false}; // set last: until then only the worker touches the rest
    struct End
    {
        std::shared_ptr<LettersAsked> asked;
        ~End() { asked->done = true; }
    };
};
namespace
{
bool MakeWords(const FontSource& src, const char* type, int voice, bool fallback, int px, const std::vector<std::wstring>& words, letters::Set& out)
{
    return src.letters && src.letters(src.ctx, fallback ? "" : type, fallback ? static_cast<int>(kBody) : voice, px, words, out);
}
} // namespace

const unsigned* Atlas::MadeAt(const Font& f, wchar_t c, unsigned char face) const
{
    const uint32_t key = Font::Key(c, face);
    const auto at = std::lower_bound(f.more.begin(), f.more.end(), key, [](const std::pair<uint32_t, unsigned>& m, uint32_t k) { return m.first < k; });
    return at != f.more.end() && at->first == key ? &at->second : nullptr;
}

// the letters [a, b) of `s`, one word, each its place in `flat`: false where one is not made yet - it alone stands as its plain letter,
// else blank, the others in the face that holds those known (a word being typed keeps what it had)
bool Atlas::WordAt(const Font& f, const std::wstring& s, size_t a, size_t b, unsigned* at) const
{
    std::vector<const letters::Holds*>& holds = holds_;
    std::vector<unsigned char>& face = face_;
    holds.clear();
    const auto known = [&f](wchar_t c) -> const letters::Holds* {
        const auto k = std::lower_bound(f.faces.begin(), f.faces.end(), c, [](const letters::Holds& x, wchar_t v) { return x.c < v; });
        return k != f.faces.end() && k->c == c ? &*k : nullptr;
    };
    for (size_t i = a; i < b; ++i)
        if (const letters::Holds* const k = known(s[i]))
            holds.push_back(k);
    face.assign(b - a, letters::kOwn);
    bool all = letters::FacesOf(holds.data(), holds.size(), face.data()) && holds.size() == b - a;
    for (size_t i = a, n = 0; i < b; ++i)
    {
        const wchar_t c = s[i];
        const bool has = c < f.has.size() && f.has[c], told = n < holds.size() && holds[n]->c == c;
        const unsigned char of = told ? face[n++] : letters::kOwn;
        if (told && has && of == letters::kOwn)
            at[i] = c;
        else if (const unsigned* const made = told ? MadeAt(f, c, of) : nullptr)
            at[i] = *made, f.used[*made - Font::kMade] = turn_;
        else
        {
            const wchar_t plain = glyphset::Nearest(c);
            all = false;
            at[i] = has ? c : plain && plain < f.has.size() && f.has[plain] ? plain : letters::Silent(c) ? Font::kNothing : glyphset::Square(c) ? Font::kBlankSquare : Font::kBlank;
        }
    }
    return all;
}

Atlas::Run Atlas::RunOf(Font& f, const std::wstring& s, const FontSource& src)
{
    Run r;
    r.f_ = &f, r.s_ = &s;
    const auto lacks = [&](wchar_t c) { return letters::Beyond(c) && !(c < f.has.size() && f.has[c]); };
    if (!src.letters || std::none_of(s.begin(), s.end(), lacks))
        return r;
    r.at_.resize(s.size());
    // (every word looked up; those not there asked for together, and where they are made at once or waited for, looked up again)
    for (const bool again : {false, true})
    {
        unsigned missing = 0;
        unsigned char face = letters::kOwn; // (the last word's: the gap after it is that face's)
        for (size_t a = 0, b; a < s.size(); a = b)
        {
            for (b = a + 1; letters::InWord(s[a]) && b < s.size() && letters::InWord(s[b]);)
                ++b;
            const auto from = s.begin() + static_cast<std::ptrdiff_t>(a), to = s.begin() + static_cast<std::ptrdiff_t>(b);
            if (std::none_of(from, to, lacks))
            {
                const unsigned* const gap = s[a] == L' ' && face != letters::kOwn ? MadeAt(f, L' ', face) : nullptr;
                for (size_t i = a; i < b; ++i)
                    r.at_[i] = gap ? *gap : f.Letter(s[i]);
                if (gap)
                    f.used[*gap - Font::kMade] = turn_;
                if (letters::InWord(s[a]))
                    face = letters::kOwn;
                continue;
            }
            const bool there = WordAt(f, s, a, b, r.at_.data());
            face = there && face_[0] != letters::kBox ? face_[0] : letters::kOwn;
            if (!there)
                ++missing, again ? void() : Ask(f, std::wstring(from, to), src);
        }
        if (!missing)
            return r;
        if (!again && !laterLetters)
            MakeHere(f);
        else if (!again && holdLetters)
        {
            // (one job at a time: the one on its way first, then this text's)
            bool took = false;
            for (int job = 0; job < 2 && (lettersAsked_ || wants_); ++job)
            {
                SendLetters();
                if (!lettersAsked_ || !holdLetters(lettersAsked_->done))
                    break;
                took |= TakeAsked(false);
            }
            if (!took)
                return waits += missing, r;
        }
        else
            return waits += missing, r;
    }
    return r;
}

void Atlas::Ask(Font& f, const std::wstring& word, const FontSource& src)
{
    if (std::find(f.refused.begin(), f.refused.end(), word) != f.refused.end())
        return;
    const auto asked = [&](const std::shared_ptr<LettersAsked>& a) {
        return a && std::any_of(a->faces.begin(), a->faces.end(), [&](const WordsOf& w) { return w.Same(f) && std::find(w.words.begin(), w.words.end(), word) != w.words.end(); });
    };
    if (asked(wants_) || asked(lettersAsked_))
        return;
    if (!wants_)
        wants_ = std::make_shared<LettersAsked>(), wants_->src = src;
    auto at = std::find_if(wants_->faces.begin(), wants_->faces.end(), [&](const WordsOf& w) { return w.Same(f); });
    if (at == wants_->faces.end())
    {
        WordsOf w;
        w.px = f.px, w.stroke = f.stroke, w.voice = f.voice, w.fallback = f.fallback;
        strncpy_s(w.type, f.type, _TRUNCATE);
        at = wants_->faces.insert(at, std::move(w));
    }
    at->words.push_back(word);
}

// no worker (the bench, a test): what was asked of `f` made and taken now
void Atlas::MakeHere(Font& f)
{
    if (!wants_)
        return;
    const std::shared_ptr<LettersAsked> a = std::move(wants_);
    wants_.reset();
    for (WordsOf& w : a->faces)
        if (letters::Set made; w.Same(f) && MakeWords(a->src, w.type, w.voice, w.fallback, w.px, w.words, made))
            TakeLetters(f, made, &w.words, false);
        else if (w.Same(f))
            f.refused.insert(f.refused.end(), w.words.begin(), w.words.end());
}

void Atlas::SendLetters()
{
    if (!wants_ || lettersAsked_ || !laterLetters)
        return;
    const auto end = std::make_shared<LettersAsked::End>();
    end->asked = wants_;
    if (!laterLetters([end] {
            for (WordsOf& w : end->asked->faces)
                w.ok = MakeWords(end->asked->src, w.type, w.voice, w.fallback, w.px, w.words, w.made);
            end->asked->ran = true;
        }))
        return void(end->asked = std::make_shared<LettersAsked>()); // (it takes none: `wants_` is not done, and stands)
    lettersAsked_ = std::move(wants_), wants_.reset();
}

// what the worker has made, into the faces that asked; `start`: at a frame's start, when no text stands on a place in `flat`
bool Atlas::TakeAsked(bool start)
{
    if (!lettersAsked_ || !lettersAsked_->done)
        return false;
    const std::shared_ptr<LettersAsked> a = std::move(lettersAsked_);
    lettersAsked_.reset();
    for (WordsOf& w : a->faces)
        for (Font& f : fonts_)
            if (w.Same(f) && f.ok && a->ran)
            {
                if (w.ok)
                    TakeLetters(f, w.made, &w.words, start);
                else
                    f.refused.insert(f.refused.end(), w.words.begin(), w.words.end());
            }
    widths.clear(); // (measured with a blank in its place)
    return true;
}
bool Atlas::LettersBack()
{
    const bool came = TakeAsked(true);
    return ++turn_, came;
}

// room for so many letters more in a face. At a frame's start those looked up longest ago go for them, down to half; within a frame none
// does: a text may stand on it
bool Atlas::RoomFor(Font& f, size_t coming, bool start)
{
    if (f.more.size() + coming <= kLettersMost)
        return true;
    if (!start || coming > kLettersMost)
        return false;
    struct Kept
    {
        uint32_t key, used;
        Glyph box;
        render::Glyph g;
        std::vector<uint8_t> a;
    };
    std::vector<Kept> all;
    for (const auto& [key, at] : f.more)
    {
        Kept k{key, f.used[at - Font::kMade], f.flat[at], {}, {}};
        const render::RasterGlyph& r = f.raster.glyphs[static_cast<size_t>(k.box.src)];
        k.g = r.g;
        for (int y = 0; y < r.g.h; ++y)
        {
            const auto row = f.raster.coverage.begin() + static_cast<std::ptrdiff_t>(r.y + y) * f.raster.texW + r.x;
            k.a.insert(k.a.end(), row, row + r.g.w);
        }
        all.push_back(std::move(k));
    }
    std::stable_sort(all.begin(), all.end(), [](const Kept& a, const Kept& b) { return a.used > b.used; });
    size_t keep = std::min(all.size(), kLettersMost / 2);
    while (keep < all.size() && all[keep].used == turn_)
        ++keep;
    all.resize(std::min(keep, kLettersMost - coming));
    f.flat.resize(Font::kMade), f.more.clear(), f.used.clear();
    f.raster.glyphs.resize(f.rasterOwn), f.raster.texH = f.rowsOwn, f.x = f.h = 0, f.y = f.rowsOwn;
    f.raster.coverage.resize(static_cast<size_t>(f.raster.texW) * f.rowsOwn);
    for (const Kept& k : all)
        PutLetter(f, k.key, &k.box, k.g, k.a.data(), k.used);
    return ++lettersDropped, true;
}

// one letter: its coverage on a shelf under the raster's own rows, its box in `flat` (`was`: the one it had, its place in the texture)
void Atlas::PutLetter(Font& f, uint32_t key, const Glyph* was, const render::Glyph& box, const uint8_t* coverage, uint32_t used)
{
    render::Raster& r = f.raster;
    if (f.x + box.w > r.texW)
        f.y += f.h, f.x = f.h = 0;
    if (f.y + box.h > r.texH) // (by some rows at a time: a letter for itself would move the whole raster each time)
        r.texH = f.y + box.h + 2 * f.lineHeight, r.coverage.resize(static_cast<size_t>(r.texW) * r.texH, 0);
    for (int y = 0; y < box.h; ++y)
        std::copy_n(coverage + static_cast<std::ptrdiff_t>(y) * box.w, box.w, r.coverage.begin() + static_cast<std::ptrdiff_t>(f.y + y) * r.texW + f.x);
    r.glyphs.push_back({static_cast<wchar_t>(key & 0xFFFF), box, f.x, f.y});
    f.x += box.w, f.h = std::max(f.h, box.h);
    const int src = static_cast<int>(r.glyphs.size()) - 1;
    Glyph o = was ? *was : BoxOf(r.glyphs.back(), src, f.stroke + 1);
    o.src = src;
    f.more.insert(std::lower_bound(f.more.begin(), f.more.end(), key, [](const std::pair<uint32_t, unsigned>& m, uint32_t k) { return m.first < k; }),
                  {key, static_cast<unsigned>(f.flat.size())});
    f.flat.push_back(o), f.used.push_back(used);
}

// what the face lacks of `made`: the letters of the words asked for and their gap - a maker may answer with all it keeps -, or (`asked`
// null: a face that starts) the last kLettersAhead of all
void Atlas::TakeLetters(Font& f, const letters::Set& made, const std::vector<std::wstring>* asked, bool start)
{
    for (const letters::Holds& h : made.holds)
        if (const auto at = std::lower_bound(f.faces.begin(), f.faces.end(), h.c, [](const letters::Holds& x, wchar_t c) { return x.c < c; }); at == f.faces.end() || at->c != h.c)
            f.faces.insert(at, h);
        else if (h.asked > at->asked)
            *at = h;
    std::wstring want = L" ";
    for (size_t i = 0; asked && i < asked->size(); ++i)
        want += (*asked)[i];
    std::sort(want.begin(), want.end());
    std::vector<const letters::Glyph*> take;
    for (size_t i = made.glyphs.size(); i-- > 0 && (asked || take.size() < kLettersAhead);)
        if (const letters::Glyph& g = made.glyphs[i]; (!asked || std::binary_search(want.begin(), want.end(), g.c)) && !MadeAt(f, g.c, g.face) && g.g.w >= 0 &&
                                                       g.g.w <= f.raster.texW && g.g.h >= 0 && g.a.size() == static_cast<size_t>(g.g.w) * g.g.h)
            take.push_back(&g);
    if (take.empty() || !RoomFor(f, take.size(), start))
        return;
    for (size_t i = take.size(); i-- > 0;)
        PutLetter(f, Font::Key(take[i]->c, take[i]->face), nullptr, take[i]->g, take[i]->a.data(), turn_), ++lettersMade;
}
} // namespace h2
