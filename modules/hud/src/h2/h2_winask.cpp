// A question's box (h2_window.h kPaneText, kPaneFacts; docs\design\hud2_skin.md 6.2): one plate over everything - its title, its words,
// what runs out, its answers on plates - where its regions stand and how the two that are its own are drawn. Every box of the game's that
// asks or says something is a description of this kind, so a size, a gap or a line of one is said here once.
// The sizing rule's 1 and 2 (WinPaneBy): as wide as its widest region asks in the face in use, never in u; as high as its lines.
#include "h2_gauge.h" // GaugeAmber
#include "h2_winlay.h"

#include "ui/linebreak.h"

namespace h2
{
bool Asks(const Window& w)
{
    return w.frame == kFrameWindow && std::any_of(w.panes.begin(), w.panes.end(), [](const WinPane& q) { return q.kind == kPaneText || q.kind == kPaneFacts || q.kind == kPaneActs; });
}
namespace
{
constexpr float kAskChars = 46; // the longest line of a question's words, in characters, where its description names none ...
constexpr float kBesideMost = 0.4f; // the widest one that stands beside the flight's middle, of the screen's width
constexpr float kAskStep = 6, kAskCharsMost = 76; // ... and how far it may go, by how many at a time, for a box of many lines
float TextPx(const WinSizes& z) { return z.read[1]; }
// The buttons of a paragraph (WinPara::keys), each one's width: measured once, not for every word of the wrap
std::vector<float> KeyWidths(Painter& p, const FrameIn& in, const Model& m, const std::vector<Binding>& keys)
{
    std::vector<float> wide;
    for (const Binding& k : keys)
        wide.push_back(WinKey(p, in, m, k, 0, 0, false));
    return wide;
}
// Words with such buttons in them from `x` on: how wide, and `key(n, x)` where the n-th button stands, `words(s, x)` where words do. A button's
// own room is its picture's alone: the blanks round it are the text's
template <class K, class T> float MixedWords(const std::wstring& s, const std::vector<float>& keys, float x, K key, T words)
{
    const float from = x;
    for (size_t at = 0; at < s.size();)
    {
        const size_t n = static_cast<size_t>(s[at] - kKeyMark);
        if (s[at] >= kKeyMark && n < keys.size())
        {
            key(n, x), x += keys[n], ++at;
            continue;
        }
        size_t end = at;
        while (end < s.size() && !(s[end] >= kKeyMark && static_cast<size_t>(s[end] - kKeyMark) < keys.size()))
            ++end;
        x += words(s.substr(at, end - at), x), at = end;
    }
    return x - from;
}
float MixedWide(Painter& p, const std::wstring& s, const std::vector<float>& keys, float px)
{
    return MixedWords(s, keys, 0, [](size_t, float) {}, [&](const std::wstring& t, float) { return WinWidth(p, kRoleCardFaction, t, px); });
}
float MeterHigh(const WinSizes& z) { return std::max(2.0f, roundf(3 * z.u)); }
float FactHigh(const WinSizes& z, const WinStat& f) { return roundf(z.labelLine) + (f.share >= 0 ? roundf(z.k.cardRule * z.u) + MeterHigh(z) : 0); }
} // namespace

Lay AskLay(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H)
{
    Lay a;
    BoxRoom r = BoxRoomOf(p, z, W, H);
    if (w.live && !w.top) // (over a flight, at the screen's side: the middle, where the player aims, stays clear)
        r.w = std::min(r.w, kBesideMost * W - 2 * r.pad);
    const size_t n = w.panes.size();
    float most = 0, high = 0;
    // the title, whole: on more lines where the screen is narrower than it
    if (!w.title.s.empty())
    {
        a.title = WinWrap(p, kRolePanelTitle, w.title.s, HeadPx(z, w), r.w);
        a.titleLine = roundf(WinLine(p, z.k, HeadPx(z, w)));
        for (const std::wstring& s : a.title)
            most = std::max(most, WinWidth(p, kRolePanelTitle, s, HeadPx(z, w)));
        high = static_cast<float>(a.title.size()) * a.titleLine;
    }
    std::vector<float> tall(n), over(n);
    // its words at so many characters a line: the lines, how many the box keeps room for (Window::alike) and the widest of them
    const auto one = [&](const std::vector<WinPara>& paras, float room, std::vector<WinText>& out, std::vector<int>& of) {
        float wide = 0;
        out.clear(), of.clear();
        for (size_t i = 0; i < paras.size(); ++i)
        {
            const WinPara& t = paras[i];
            const std::vector<float> keys = KeyWidths(p, in, m, t.keys);
            const auto width = [&](const std::wstring& s) { return keys.empty() ? WinWidth(p, kRoleCardFaction, s, TextPx(z)) : MixedWide(p, s, keys, TextPx(z)); };
            const std::vector<std::wstring> rows = t.keys.empty() ? WinWrap(p, kRoleCardFaction, t.text.s, TextPx(z), room) : linebreak::Rows(t.text.s, room, room, 0, width);
            for (const std::wstring& s : rows)
                out.push_back({s, t.text.tone}), of.push_back(static_cast<int>(i)), wide = std::max(wide, width(s));
            if (rows.empty()) // (an empty paragraph: a blank line)
                out.push_back({}), of.push_back(static_cast<int>(i));
        }
        return wide;
    };
    const auto wrapped = [&](float chars, float least, std::vector<WinText>& out, std::vector<int>& of, size_t& rows) {
        const float room = std::min(r.w, std::max(least, WinChars(p, kRoleCardFaction, TextPx(z), chars)));
        float wide = one(w.paras, room, out, of);
        rows = out.size();
        std::vector<WinText> other;
        std::vector<int> its;
        for (const WinWords& k : w.alike)
            wide = std::max(wide, one(k.paras, room, other, its)), rows = std::max(rows, other.size());
        return wide;
    };
    size_t textRows = 0;
    // (what stands under the words, their gaps with it)
    float under = 0;
    for (const WinPane& q : w.panes)
        if (q.kind == kPaneFacts && !w.facts.empty())
        {
            under += r.pad + z.gap * static_cast<float>(w.facts.size() - 1);
            for (const WinStat& f : w.facts)
                under += FactHigh(z, f);
        }
        else if (q.kind == kPaneActs && !w.acts.empty())
            under += r.pad + ActsHigh(p, in, m, z, w, r.w);
    for (size_t i = 0; i < n; ++i)
    {
        const WinPane& q = w.panes[i];
        if (q.kind == kPaneText)
        {
            a.textLine = roundf(WinLine(p, z.k, TextPx(z)));
            if (std::any_of(w.paras.begin(), w.paras.end(), [](const WinPara& t) { return !t.keys.empty(); })) // (its lines as high as the signs in them)
                a.textLine = std::max(a.textLine, roundf(p.SignH() + 4 * z.u));
            // (a long title has made the box wider already: its words use that too)
            const float least = most;
            float wide = wrapped(q.chars > 0 ? q.chars : kAskChars, least, a.text, a.textOf, textRows);
            const auto highWith = [&](size_t rows) { return high + z.gap + 2 * z.u + static_cast<float>(rows) * a.textLine + under; };
            // long words make a box near a square, never a tower: wider until it is no higher than wide (the maintainer, 21 Dec 2026: "Tutorial
            // boxes are a bit narrow, they could be more square-ish"), as far as a line is easily read
            for (float chars = kAskChars + kAskStep; q.chars <= 0 && chars <= kAskCharsMost && std::max(most, wide) < highWith(textRows); chars += kAskStep)
                wide = wrapped(chars, least, a.text, a.textOf, textRows);
            most = std::max(most, wide), tall[i] = static_cast<float>(textRows) * a.textLine;
        }
        else if (q.kind == kPaneFacts)
            for (const WinStat& f : w.facts)
            {
                const float value = std::max(WinWidth(p, kRoleMeterFigure, f.value.s, z.label), WinWidth(p, kRoleMeterFigure, f.widest, z.label));
                most = std::max(most, WinWidth(p, kRoleMeterLabel, f.label, z.label) + 2 * z.k.cardCol * z.u + value);
                tall[i] += (tall[i] > 0 ? z.gap : 0) + FactHigh(z, f);
            }
        else if (q.kind == kPaneActs && !w.acts.empty())
        {
            const float wide = ActsWide(p, in, m, z, w), k = static_cast<float>(ActsPer(p, in, m, z, w, r.w));
            most = std::max(most, k * wide + (k - 1) * ActsGap(z)), tall[i] = roundf(ActsHigh(p, in, m, z, w, r.w));
        }
        else if (const WinList* l = ListOf(w, q))
            most = std::max(most, ListNeed(p, z, *l)), tall[i] = ListHigh(p, z, *l, std::max(1, static_cast<int>(l->rows.size())), q.feet);
        // (the words close under the title they belong to; what is read and what is pressed each clear of them)
        over[i] = tall[i] > 0 && high > 0 ? roundf(q.kind == kPaneText ? z.gap + 2 * z.u : r.pad) : 0;
        high += over[i] + tall[i];
    }
    // words the screen has no room for (a mod's offer, a long tutorial): as many whole lines of them as stand, the rest by the bar beside
    // them, so the answers are always on the screen
    a.textShown = static_cast<int>(a.text.size());
    for (size_t i = 0; i < n; ++i)
        if (const float past = high - r.h; past > 0.5f && w.panes[i].kind == kPaneText && textRows > 1)
        {
            const int rows = std::clamp(static_cast<int>((tall[i] - past) / a.textLine), 1, static_cast<int>(textRows));
            a.textShown = std::min(rows, a.textShown);
            const float now = static_cast<float>(rows) * a.textLine;
            high += now - tall[i], tall[i] = now;
        }
    a.textFirst = std::clamp(w.first, 0, static_cast<int>(a.text.size()) - a.textShown);
    a.cut = most > r.w + 0.5f || high > r.h + 0.5f;
    a.box = BoxAt(w, r, W, H, ceilf(std::min(most, r.w)) + 2 * r.pad, high + 2 * r.pad);
    a.in = {a.box.x0 + r.pad, a.box.y0 + r.pad, a.box.x1 - r.pad, a.box.y1 - r.pad};
    float y = a.in.y0 + static_cast<float>(a.title.size()) * a.titleLine;
    for (size_t i = 0; i < n; ++i)
    {
        y += over[i];
        WinSpot s;
        if (tall[i] > 0)
            s.in = {roundf(a.in.x0), roundf(y), roundf(a.in.x1), roundf(y + tall[i])}, s.box = {a.box.x0, s.in.y0, a.box.x1, s.in.y1};
        a.spots.push_back(s), y += tall[i];
        if (w.panes[i].kind == kPaneText && a.textShown < static_cast<int>(a.text.size())) // (all of the clear room at their right: wide enough to grab)
            a.textTrack = {a.in.x1, s.in.y0, a.box.x1, s.in.y1};
    }
    return a;
}

// its title and its words: they stand while it does (the window's words block)
void AskWords(Painter& q, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, const Lay& a)
{
    const float mid = roundf((a.in.x0 + a.in.x1) / 2);
    if (w.risk)
    {
        const Look amber = GaugeAmber(q);
        Painter t = q.With(amber);
        const float in = roundf(6 * z.u), top = a.box.y0 + in, high = std::max(2.0f, roundf(2 * z.u));
        t.Fill({{a.in.x0, top}, {a.in.x1, top}, {a.in.x1, top + high}, {a.in.x0, top + high}}, kFamFrame, 0, 0.9f, q.Out().v[kLInk]);
    }
    float y = a.in.y0;
    for (const std::wstring& s : a.title)
        WinSay(q, z, kRolePanelTitle, mid, y + a.titleLine / 2, WinText{s, w.title.tone}, HeadPx(z, w), 0), y += a.titleLine;
    for (size_t i = 0; i < a.spots.size(); ++i)
        if (w.panes[i].kind == kPaneText)
        {
            y = a.spots[i].in.y0;
            for (int k = a.textFirst; k < a.textFirst + a.textShown; ++k)
            {
                const WinText& t = a.text[static_cast<size_t>(k)];
                const float at = y + a.textLine / 2;
                if (const std::vector<Binding>& keys = w.paras[static_cast<size_t>(a.textOf[static_cast<size_t>(k)])].keys; keys.empty())
                    WinSay(q, z, kRoleCardFaction, mid, at, t, TextPx(z), 0);
                else
                {
                    const std::vector<float> wide = KeyWidths(q, in, m, keys);
                    MixedWords(
                        t.s, wide, roundf(mid - MixedWide(q, t.s, wide, TextPx(z)) / 2), [&](size_t n, float x) { WinKey(q, in, m, keys[n], x, at, true); },
                        [&](const std::wstring& s, float x) { return WinSay(q, z, kRoleCardFaction, x, at, WordsAs(s, t), TextPx(z), -1); });
                }
                y += a.textLine;
            }
            if (const Box4& t = a.textTrack; t.x1 > t.x0)
                WinBar(q, roundf(t.x0 + z.k.barLane * z.u), t.y0, t.y1, static_cast<float>(a.textFirst), static_cast<float>(a.textShown), static_cast<float>(a.text.size()),
                       static_cast<float>(static_cast<int>(a.text.size()) - a.textShown));
        }
}

namespace
{
constexpr int kAskFact = 44, kAskMeter = 45; // (kept pieces' numbers, beside h2_winparts.cpp's)
} // namespace
// what runs out, a line each: the words are one piece, the meter another, so a time that falls sends a few points a pixel and a word a second
void AskFacts(Ctx& c, const WinSizes& z, const Window& w, const WinSpot& s)
{
    const float wide = s.in.x1 - s.in.x0, ll = roundf(z.labelLine), t = MeterHigh(z);
    float y = s.in.y0;
    for (const WinStat& f : w.facts)
    {
        Hash k;
        k.I(kAskFact).I(static_cast<int64_t>(LookKey(z.k))).F(z.u).F(wide).S(f.label).S(f.value.s).I(f.value.tone);
        Kept(c, k.h, wide, ll, s.in.x0, y, s.box, [&](Painter& q) {
            WinSay(q, z, kRoleMeterLabel, 0, ll / 2, WinText{f.label, kToneQuiet}, z.label, -1);
            WinSay(q, z, kRoleMeterFigure, wide, ll / 2, f.value, z.label, 1);
        });
        if (f.share >= 0)
        {
            const float x = roundf(wide * std::min(1.0f, f.share));
            Hash j;
            j.I(kAskMeter).I(static_cast<int64_t>(LookKey(z.k))).F(z.u).F(wide).F(x);
            Kept(c, j.h, wide, t, s.in.x0, y + ll + roundf(z.k.cardRule * z.u), s.box, [&](Painter& q) {
                q.Fill({{0, 0}, {wide, 0}, {wide, t}, {0, t}}, kFamFrame, 0, 0.22f, q.Out().v[kLBed]);
                if (x > 0)
                    q.Fill({{0, 0}, {x, 0}, {x, t}, {0, t}}, kFamFrame, 0.35f, 0.9f, q.Out().v[kLInk]);
            });
        }
        y += FactHigh(z, f) + z.gap;
    }
}
} // namespace h2
