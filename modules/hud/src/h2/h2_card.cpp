// HUD 2's item card (plan_050 unit 13; h2_window.h WinCard): what the row in hand is, what it would change and what it is.
// Each part is a kept sub-block of its own (h2_kinds.h Kept), so a number that changes sends that part alone, and a card
// whose row changed can be sent over several frames (WinCard::parts): the name with its class; at its foot the
// verb with its price, how many; the line that says whether it fits, the numbers' labels, the numbers, the text
// line by line.
#include "h2_winkit.h"
#include "ui/linebreak.h"

namespace h2
{
namespace
{
enum CardBlock : int // (the rows' sub-blocks are h2_list.cpp's, under other numbers)
{
    kCardName = 10,
    kCardVerb,
    kCardAmount,
    kCardSaid,
    kCardLabels,
    kCardNumbers,
    kCardText,
    kCardBar,
    kCardPurse,
    kCardPic, // its picture as a strip (WinCard::picStrip), and its name over the strip's foot
    kCardHint // the key that opens and shuts the strip (WinCard::picHint)
};
// what the player has and has left: one line where the two have room
float PurseWide(Painter& p, const WinSizes& z, const WinStat& s) { return WinWidth(p, kRoleMeterLabel, s.label, z.fact) + 8 * z.u + WinWidth(p, kRoleMeterFigure, s.value.s, z.fact); }
bool PurseOne(Painter& p, const WinSizes& z, const std::vector<WinStat>& line, float w)
{
    const float gap = 2 * z.k.cardCol * z.u;
    float all = -gap;
    for (const WinStat& s : line)
        all += PurseWide(p, z, s) + gap;
    return all <= w;
}
} // namespace

// (PaintItemCard's own steps, for a name of one line, a place line and what it stands against under it, three numbers, the credits on two
// lines, the verb: the most these take, whatever thing is in hand, so the foot stands. Where they take less one number more is said)
float WinFoldHigh(Painter& p, const WinSizes& z)
{
    const float u = z.u, ll = z.factLine, nl = WinLine(p, z.k, z.cardName), rule = z.k.cardRule * u, t = std::max(2.0f, roundf(3 * u));
    const float head = std::max(z.bigPic, nl + z.labelLine) +z.k.cardHead * u;
    const float said = (z.k.cardRule + z.k.cardUnder + z.k.cardSaid) * u + 2 * ll;
    const float numbers = static_cast<float>(kFoldStats) * (ll + z.k.cardStat * u) + (z.k.cardRule + z.k.cardHead) * u;
    const float purse = z.k.cardPurse >= 0.5f ? 2 * ll + 2 * rule : 0;
    return roundf(head + said + numbers + purse + t + 3 * rule + nl);
}

namespace
{
float FootHigh(const WinSizes& z, float lines) { return z.factLine * lines + 2 * z.k.cardRule * z.u; }                                       // (its fields, a rule over them)
float VerbHigh(const WinSizes& z, float nameLine) { return std::max(2.0f, roundf(3 * z.u)) + 3 * z.k.cardRule * z.u + nameLine; } // (its verb, its hold under it)
} // namespace
std::vector<std::wstring> WinStatWords(Painter& p, const WinSizes& z, const WinStat& s, float w)
{
    const float room = std::max(z.fact, w - WinWidth(p, kRoleMeterLabel, s.label, z.fact) - z.k.cardCol * z.u);
    return WordLines(p, {kRoleMeterFigure}, s.value.s, z.fact, room, room, s.wrap);
}
// (CardBody's own steps: the head with its class, the rule under it, then its numbers or its words, then the foot kept for them)
float WinHeadHigh(Painter& p, const WinSizes& z) { return WinLine(p, z.k, z.cardName) + z.labelLine + (z.k.cardHead + z.k.cardRule + z.k.cardUnder) * z.u; }
WinCardNeed WinCardNeeds(Painter& p, const WinSizes& z, const WinPane& q, const WinCard* k, float w)
{
    const float u = z.u, nl = WinLine(p, z.k, z.cardName);
    WinCardNeed n;
    n.chrome = WinHeadHigh(p, z) + 1;
    if (q.by == kByFacts)
    {
        n.chrome += q.verb ? VerbHigh(z, nl) : 0;
        n.wide = WinChars(p, kRoleMeterLabel, z.fact, q.chars), n.line = z.factLine + z.k.cardStat * u, n.chrome += z.k.cardRule * u;
        if (q.pic > 0) // (its picture across its top, whether it has come or not)
            n.chrome += roundf(std::min(w > 0 ? w : n.wide, q.pic * u) * 3 / 4) + z.k.cardHead * u;
        // (words among them that may take more lines: all of those counted, whatever they say now - panels are fixtures)
        if (!k || std::any_of(k->stats.begin(), k->stats.end(), [](const WinStat& s) { return s.wrap > 1; }))
            n.chrome += static_cast<float>(q.feet) * n.line;
        // (its own name on more lines: each counted on top of its facts, so that none pays for it - OW 2153, 2226)
        // (one with its picture across its top: that gives the lines up, so the card is as high whatever the name)
        const float named = k && w > 0 && !(q.pic > 0) ?static_cast<float>(std::max<size_t>(1, WinWrap(p, kRoleCardName, k->name.s, z.cardName, w).size()) - 1) * nl : 0;
        const float kept = std::max(named, !k || q.fewest > 0 ? std::max(0.0f, nl - n.line) : 0.0f);
        n.chrome += kept, n.spare = kept - named + (q.heading ? z.labelLine : 0); // (its class's line too: NumbersPress)
        return n;
    }
    n.wide = WinChars(p, kRoleCardFaction, z.read[0], q.chars) + z.k.barLane * u, n.line = WinLine(p, z.k, z.read[0]);
    if (q.pic > 0) // (its picture across its top, whether it has come or not; one shown as a strip takes less and leaves its words the rest)
        n.chrome += roundf(std::min(w > 0 ? w : n.wide, q.pic * u) * 3 / 4) + z.k.cardHead * u;
    if (q.facts > 0) // (its picture beside its head, the line that says whether it fits, its numbers)
        n.chrome += std::max(0.0f, z.bigPic - nl - z.labelLine) + z.factLine + z.k.cardSaid * u + static_cast<float>(q.facts) * (z.factLine + z.k.cardStat * u) +
                    (z.k.cardRule + z.k.cardHead) * u;
    n.chrome += (q.feet > 0 ? FootHigh(z, static_cast<float>(q.feet)) : 0) + (q.verb ? VerbHigh(z, nl) : 0) + (q.amount ? z.k.cardRule * u + z.nameLine : 0);
    return n;
}

WinFacts WinFactsOf(Painter& p, const WinSizes& z, const WinCard& k, float w, float high)
{
    WinFacts out;
    const float u = z.u, col = z.k.cardCol * u;
    const auto label = [&](const std::wstring& s) { return WinWidth(p, kRoleMeterLabel, s, z.fact); };
    const auto figure = [&](const std::wstring& s) { return WinWidth(p, kRoleMeterFigure, s, z.fact); };
    std::vector<WinFact>& lines = out.lines;
    bool names = false; // (after a line that counts them: WinStat::shownOf)
    for (const WinStat& s : k.stats)
    {
        const float room = w - (s.value.s.empty() ? 0 : figure(s.value.s) + col);
        const std::vector<std::wstring> said = s.wrap ? WinStatWords(p, z, s, w) : std::vector<std::wstring>();
        const std::vector<std::wstring> named = names && !s.apart && label(s.label) > room ? WinWrap(p, kRoleMeterLabel, s.label, z.fact, room) : std::vector<std::wstring>();
        names = names || !s.shownOf.empty();
        const float from = said.size() > 1 ? label(s.label) + col : -1;
        lines.push_back({&s, named.empty() ? s.label : named[0], said.size() > 1 ? WordsAs(said[0], s.value) : s.value, from});
        for (size_t i = 1; i < std::max(said.size(), named.size()); ++i)
            lines.push_back({&s, i < named.size() ? named[i] : L"", WordsAs(i < said.size() ? said[i] : L"", s.value), from, true});
    }
    size_t rows = std::min(std::min(lines.size(), static_cast<size_t>(std::max(0.0f, high / (z.factLine + z.k.cardStat * u)))), static_cast<size_t>(k.folded ? kFoldStats : kCardParts));
    // (never half a name, nor half the words of a wrapped line: that one is left out whole, there being no sign for more)
    while (rows > 0 && rows < lines.size() && lines[rows].second && (!lines[rows].label.empty() || lines[rows].s->wrap > 1))
        --rows;
    if (rows > 0 && rows < lines.size() && !lines[rows - 1].s->shownOf.empty()) // (none of the lines it counts has room: no "0 OF 8")
        --rows;
    lines.resize(rows);
    float cw = 0;
    for (const WinStat& s : k.stats)
        cw = std::max(cw, figure(s.change.s));
    // (an arrow after each change that is better, up, or worse, down, in a lane of its own: the sign beside it says how the
    // number moved, and where the two part - less of it is better - the label's aside says so)
    out.arrows = z.k.compareMark >= 0.5f && cw > 0;
    out.changeX = w - (out.arrows ? roundf(18 * u) : 0);
    out.valueX = out.changeX - (cw > 0 ? std::max(cw, z.k.cardChange * w) + col : 0);
    const auto roomOf = [&](const WinFact& q) { return out.valueX - (q.value.s.empty() ? 0 : figure(q.value.s) + col); };
    // (what goes on after the names: one answer for all that stand, so that none reads as another kind of thing - OW 2226)
    const bool after = std::all_of(lines.begin(), lines.end(), [&](const WinFact& q) {
        return q.s->after.empty() || (!q.second && q.label == q.s->label && label(q.label + q.s->after) <= roomOf(q));
    });
    for (size_t i = 0; i < lines.size(); ++i)
    {
        WinFact& q = lines[i];
        if (!q.s->shownOf.empty()) // (how many of the lines after it stand)
            q.value.s = std::to_wstring(std::count_if(lines.begin() + static_cast<std::ptrdiff_t>(i + 1), lines.end(), [](const WinFact& s) { return !s.second && !s.s->apart; })) + q.s->shownOf;
        if (after)
            q.label += q.s->after;
        // (a label longer than its room ends in "...", never under its value: the kit's sizing rule, 19 Dec 2026)
        if (const float room = roomOf(q); q.from < 0 && !q.label.empty() && label(q.label) > room)
            q.label = WinFit(p, kRoleMeterLabel, q.label, z.fact, room);
    }
    return out;
}

// the pieces of `a` in `n` letters of it from `at` on, counted from there
static std::vector<WinPiece> PiecesOf(const WinPara& a, int at, int n)
{
    std::vector<WinPiece> o;
    for (const WinPiece& q : a.pieces)
        if (q.at <= at)
            o.assign(1, {0, q.rgb, q.style});
        else if (q.at < at + n)
            o.push_back({q.at - at, q.rgb, q.style});
    return o;
}
// a line's letters alike from `from` on, to `to` at most: one colour, one style, raised figures or not
static WinPiece PieceAt(const std::vector<WinPiece>& pieces, size_t at)
{
    WinPiece as;
    for (const WinPiece& q : pieces)
        as = q.at <= static_cast<int>(at) ? q : as;
    return as;
}
static size_t RunEnd(const std::wstring& s, const std::vector<WinPiece>& pieces, size_t from, size_t to)
{
    const WinPiece as = PieceAt(pieces, from);
    const bool up = glyphset::SuperDigit(s[from]) != 0;
    size_t b = from + 1;
    for (; b < to; ++b)
        if (!PieceAt(pieces, b).Like(as) || (glyphset::SuperDigit(s[b]) != 0) != up)
            break;
    return b;
}
// a paragraph's lines, each run measured in the face it is drawn in
static std::vector<std::wstring> ParaLines(Painter& p, int role, const WinPara& a, float px, float room)
{
    if (std::none_of(a.pieces.begin(), a.pieces.end(), [](const WinPiece& q) { return (q.style & kStyleItalic) != 0; })) // (the one style whose face is another)
        return WinWrap(p, role, a.text.s, px, room);
    const OneBase& o = p.Base();
    return linebreak::Rows(a.text.s, o.Of(room), o.Of(room), 0, [&](size_t at, size_t n) {
        float w = 0;
        for (size_t from = at, end = at + n; from < end;)
        {
            const size_t to = RunEnd(a.text.s, a.pieces, from, end);
            w += WinWidth(p, role, a.text.s.substr(from, to - from), px, PieceAt(a.pieces, from).style), from = to;
        }
        return o.Of(w);
    });
}
// a card of numbers alone too low for all of them with its class's line: that goes before a number does
static bool NumbersPress(Painter& p, const WinSizes& z, const WinCard& k, float w, float high)
{
    if (k.kind.s.empty() || k.name.s.empty() || k.stats.empty() || !k.paras.empty() || k.pic || k.folded || !k.purse.empty() || !k.fields.empty())
        return false;
    const float names = static_cast<float>(WinWrap(p, kRoleCardName, k.name.s, z.cardName, w).size() - 1) * WinLine(p, z.k, z.cardName);
    const float said = k.said.s.empty() ? 0 : static_cast<float>(WinWrap(p, kRoleCardClass, k.said.s, z.fact, w).size()) * z.factLine + z.k.cardSaid * z.u;
    const float verb = k.verb.s.empty() && k.price.s.empty() ? 0 : VerbHigh(z, WinLine(p, z.k, z.cardName));
    return WinHeadHigh(p, z) + names + said + static_cast<float>(k.stats.size()) * (z.factLine + z.k.cardStat * z.u) + verb > high;
}
int CardStatsShown(Painter& p, const WinSizes& z, const WinCard& k, const Box4& in)
{
    const float w = in.x1 - in.x0, high = in.y1 - in.y0, names = static_cast<float>(WinWrap(p, kRoleCardName, k.name.s, z.cardName, w).size() - 1) * WinLine(p, z.k, z.cardName);
    const float said = k.said.s.empty() ? 0 : static_cast<float>(WinWrap(p, kRoleCardClass, k.said.s, z.fact, w).size()) * z.factLine + z.k.cardSaid * z.u;
    const float head = WinHeadHigh(p, z) + names + said - (k.kind.s.empty() || NumbersPress(p, z, k, w, high) ? z.labelLine : 0);
    const WinFacts f = WinFactsOf(p, z, k, w, high - head - (k.verb.s.empty() && k.price.s.empty() ? 0 : VerbHigh(z, WinLine(p, z.k, z.cardName))));
    return static_cast<int>(std::count_if(f.lines.begin(), f.lines.end(), [](const WinFact& q) { return !q.second && q.label.find(L"...") == std::wstring::npos; }));
}
// (the card under its head; `strip` > 0: its picture and name stand in a strip that high, drawn after it - PaintItemCard -, `opened` of it
// the part it takes of the words' room as it opens)
static WinCardLay CardBody(Ctx& c, const WinSizes& z, const WinCard& card, const Box4& in, WinLines& text, int verbLit, float picTop, float strip, float opened = 0)
{
    WinCard bare;
    if (NumbersPress(c.p, z, card, in.x1 - in.x0, in.y1 - in.y0))
        bare = card, bare.kind = {};
    const WinCard& k = bare.name.s.empty() ? card : bare;
    WinCardLay lay;
    const float u = z.u, w = in.x1 - in.x0;
    if (k.name.s.empty() && k.kind.s.empty() && k.paras.empty() && k.stats.empty() && k.purse.empty())
        return lay;
    const int64_t look = static_cast<int64_t>(LookKey(z.k));
    const Box4 whole{in.x0 - 4 * u, in.y0, in.x1 + 4 * u, in.y1}; // (a letter's soft edge stands a pixel out of its line: inside the panel's clear room)
    auto key = [&](int id, float high) {
        Hash q;
        q.I(id).I(look).F(u).F(w).F(high).F(z.fact);
        return q;
    };
    auto say = [](Hash& q, const WinText& t) { q.S(t.s).I(t.tone).I(t.rgb); };
    auto stands = [&](int part) { return k.parts < 0 || k.parts >= part; };
    const float ll = z.factLine, vl = z.nameLine;

    // (a picture across its top (picTop): a 4:3 box as wide as the card, at most picTop and at most half the card's height - its name
    // and words keep the rest on a short screen - its name under it. The square picture as wide as the box, its middle in it and
    // cut at it: the game's pictures stand 4:3 in the middle of a square texture, black over and under - seen in the bench world,
    // 18 Dec 2026 - and its window shows the 4:3)
    // (a card of numbers alone: they and its name whole first, the picture what they leave - a save's ship, OW 2352; under a third of its
    // own width it stands small beside the name)
    float picMost = (in.y1 - in.y0) / 2;
    if (k.pic && picTop > 0 && k.paras.empty() && !k.stats.empty())
    {
        const float lines = static_cast<float>(WinWrap(c.p, kRoleCardName, k.name.s, z.cardName, w).size());
        picMost = in.y1 - in.y0 - WinHeadHigh(c.p, z) - (lines - 1) * WinLine(c.p, z.k, z.cardName) - (2 * z.k.cardHead + z.k.cardRule) * u - static_cast<float>(k.stats.size()) * (ll + z.k.cardStat * u);
        picMost = picMost * 4 / 3 < picTop / 3 ? 0 : picMost;
    }
    const float picBox = k.pic && picTop > 0 && !(strip > 0) ? roundf(std::min({w, picTop, picMost * 4 / 3})) : 0, picH = roundf(picBox * 3 / 4);
    const float picUnder = picH > 0 ? picH + z.k.cardHead * u : 0;
    if (picH > 0)
    {
        Hash kp = key(kCardName, picH);
        kp.I(k.pic).I(PicHeld(c, k.pic)).F(picBox).I(1);
        const float x0 = roundf(in.x0 + (w - picBox) / 2);
        Kept(c, kp.h, picBox, picH, x0, in.y0, Box4{x0, in.y0, x0 + picBox, in.y0 + picH},
             [&](Painter& q) { q.Item(k.pic, PictureOf(c.in, k.pic), picBox / 2, picH / 2, picBox); });
    }
    // (its name whole: on as many lines as it needs)
    const float nameX = k.pic && !(picH > 0) ? z.bigPic + z.k.cardPic * u : 0, nl = WinLine(c.p, z.k, z.cardName);
    const std::vector<std::wstring> name = strip > 0 || k.name.s.empty() ? std::vector<std::wstring>() : WinWrap(c.p, kRoleCardName, k.name.s, z.cardName, w - nameX);
    // (its class's line under it; none where it has no class: the words have that line - an offer's terms are fields of their own)
    const float words = static_cast<float>(name.size()) * nl + (k.kind.s.empty() && k.from.s.empty() ? 0 : z.labelLine), nameH = std::max(k.pic && !(picH > 0) && !(strip > 0) ? z.bigPic : 0.0f, words),
                top = (strip > 0 ? strip : picUnder) + nameH;
    Hash kn = key(kCardName, nameH);
    kn.I(k.pic).I(PicHeld(c, k.pic)), say(kn, k.name), say(kn, k.kind), say(kn, k.from);
    if (picH > 0) // (its picture over it, not beside it)
        kn.F(picH);
    if (nameH > 0)
    Kept(c, kn.h, w, nameH, in.x0, in.y0 + (strip > 0 ? strip : picUnder), whole, [&](Painter& q) {
        float y = (nameH - words) / 2;
        if (k.pic && !(picH > 0))
            q.Item(k.pic, PictureOf(c.in, k.pic), z.bigPic / 2, nameH / 2, z.bigPic);
        for (const std::wstring& s : name)
            WinSay(q, z, kRoleCardName, nameX, y + nl / 2, WordsAs(s, k.name), z.cardName, -1), y += nl;
        WinText t = k.kind;
        const float from = k.from.s.empty() ? 0 : WinSay(q, z, kRoleCardClass, w, y + z.labelLine / 2, k.from, z.label, 1) + z.k.cardCol * u;
        t.s = WinFit(q, kRoleCardClass, t.s, z.label, w - nameX - from);
        WinSay(q, z, kRoleCardClass, nameX, y + z.labelLine / 2, t, z.label, -1);
    });
    const bool headed = top > 0; // (a card with no name of its own - a log's entry with no head word - starts with its words: no rule over them)
    float y = headed ? top + z.k.cardHead * u : 0;

    // the foot first, up from the card's own: there it stands still whatever the item says, and the text's room ends over it
    const bool amount = !k.amount.s.empty();
    const float rule = z.k.cardRule * u, t = std::max(2.0f, roundf(3 * u));
    float h = in.y1 - in.y0 - (amount ? rule + vl : 0); // (where the rest ends)
    // how many: the words at the right, a meter of them before
    if (amount)
    {
        Hash ka = key(kCardAmount, vl);
        say(ka, k.amount), ka.F(k.share);
        const float at = in.y0 + h + rule;
        Kept(c, ka.h, w, vl, in.x0, at, whole, [&](Painter& q) {
            const float x1 = w - WinSay(q, z, kRoleMeterFigure, w, vl / 2, k.amount, z.fact, 1) - z.k.cardCol * u;
            const float y0 = roundf(vl / 2 - t / 2), x = roundf(x1 * std::min(1.0f, std::max(0.0f, k.share)));
            if (x1 > 0)
                q.Fill({{0, y0}, {x1, y0}, {x1, y0 + t}, {0, y0 + t}}, kFamFrame, 0, 0.22f, q.Out().v[kLBed]);
            if (x > 0)
                q.Fill({{0, y0}, {x, y0}, {x, y0 + t}, {0, y0 + t}}, kFamFrame, 0.35f, 0.9f, q.Out().v[kLInk]);
        });
        lay.amount = {in.x0, at, in.x1, at + vl};
    }
    // what the press does and its price, as large as the item's name, a line over them
    if (!k.verb.s.empty() || !k.price.s.empty())
    {
        Hash kv = key(kCardVerb, nl);
        say(kv, k.verb), say(kv, k.price);
        const bool button = !k.verb.s.empty();
        // (its button's glyph before the word, in a plate round both: the mouse sees what to press, and the plate is what it presses)
        // (a price with no room beside all of it: the glyph goes, the prompts say it, and the word never runs into the number)
        const float pad = roundf(8 * u), least = 2 * pad + WinWidth(c.p, kRoleListHeld, k.verb.s, z.cardName) + WinWidth(c.p, kRoleListHeld, k.price.s, z.cardName) + z.gap;
        const float sign = button ? WinKey(c.p, c.in, c.m, k.verbKey, 0, 0, false) : 0, keyW = sign > 0 && least + sign + roundf(7 * u) > w ? 0 : sign;
        const float gap = keyW > 0 ? keyW + roundf(7 * u) : 0;
        const float bw = button ? roundf(pad + gap + WinWidth(c.p, kRoleListHeld, k.verb.s, z.cardName) + pad) : 0;
        const int lit = button ? verbLit : 0;
        kv.Fact(k.verbKey.glyph).Fact(k.verbKey.key).I(lit).F(keyW);
        h -= t + rule + nl;
        const float at = roundf(in.y0 + h);
        Kept(c, kv.h, w, nl, in.x0, at, whole, [&](Painter& q) {
            WinRule(q, 0, w, -rule);
            const float midY = button ? VerbPlate(q, z, bw, nl, lit, in.x0, at) : nl / 2; // (the one verb button: h2_winkit.h)
            if (keyW > 0)
                WinKey(q, c.in, c.m, k.verbKey, pad, midY, true);
            WinSay(q, z, kRoleListHeld, button ? pad + gap : 0, midY, k.verb, z.cardName, -1);
            WinSay(q, z, kRoleListHeld, w, nl / 2, k.price, z.cardName, 1);
        });
        if (button)
            lay.verb = {in.x0, at + 1, in.x0 + bw, at + nl - 1};
        h -= 2 * rule;
    }
    // what the player has and has left, over them; over that what the thing is (WinCard::fields): each on one line where all of it has
    // room - the first at the left, the last at the right, the rest evenly between - else one under the other
    for (const std::vector<WinStat>* line : {&k.purse, &k.fields})
    {
        if (line->empty() || (line == &k.purse && !(z.k.cardPurse >= 0.5f)))
            continue;
        const std::vector<WinStat>& all = *line;
        auto wide = [&](const WinStat& s) { return PurseWide(c.p, z, s); };
        const bool one = PurseOne(c.p, z, all, w);
        const float high = ll * static_cast<float>(one ? 1 : all.size());
        Hash kp = key(kCardPurse, high);
        for (const WinStat& s : all)
            kp.S(s.label), say(kp, s.value);
        h -= high;
        float spare = w; // (one line: what the words leave, shared between them)
        for (const WinStat& s : all)
            spare -= wide(s);
        Kept(c, kp.h, w, high, in.x0, roundf(in.y0 + h), whole, [&](Painter& q) {
            WinRule(q, 0, w, -rule, 0.3f);
            float before = 0; // (one line: the words left of this one)
            for (size_t i = 0; i < all.size(); ++i)
            {
                const WinStat& s = all[i];
                const float x = !one || !i ? 0 : i + 1 == all.size() ? w - wide(s) : roundf(before + spare * static_cast<float>(i) / static_cast<float>(all.size() - 1));
                const float mid = ll * (one ? 0.5f : static_cast<float>(i) + 0.5f);
                before += wide(s);
                // (the sum is never cut: its word gives way, a long one ends in "...")
                std::wstring word = one ? s.label : WinFit(q, kRoleMeterLabel, s.label, z.fact, w - 8 * u - WinWidth(q, kRoleMeterFigure, s.value.s, z.fact));
                if (s.value.s.empty() && word != s.label && word.size() >= 3) // (words alone crawl by, NEWS's ticker: no "...", the rest is coming)
                    word.resize(word.size() - 3);
                WinSay(q, z, kRoleMeterLabel, x, mid, WinText{word, s.value.tone == kToneBad ? kToneBad : kToneWord}, z.fact, -1, z.k.row);
                WinSay(q, z, kRoleMeterFigure, one ? x + wide(s) : w, mid, s.value, z.fact, 1);
            }
        });
        h -= 2 * rule;
    }

    // whether it fits, and against what the numbers stand
    const bool said = !k.said.s.empty() || !k.against.empty();
    const std::vector<std::wstring> ls = said ? WinWrap(c.p, kRoleCardClass, k.said.s, z.fact, w) : std::vector<std::wstring>();
    const std::wstring vs = k.against.empty() ? k.against : WinFit(c.p, kRoleMeterLabel, k.against, z.fact, w);
    // (beside the line where the two have room, or under it)
    const bool beside = !vs.empty() && ls.size() == 1 && WinWidth(c.p, kRoleCardClass, ls[0], z.fact) + z.k.cardCol * u + WinWidth(c.p, kRoleMeterLabel, vs, z.fact) <= w;
    const float head = headed ? (z.k.cardRule + z.k.cardUnder) * u : 0;
    const float saidH = head + (said ? static_cast<float>(ls.size() + (vs.empty() || beside ? 0 : 1)) * ll + z.k.cardSaid * u : 0);
    Hash ks = key(kCardSaid, saidH);
    say(ks, k.said), ks.S(vs);
    if (stands(2) && saidH > 0)
        Kept(c, ks.h, w, saidH, in.x0, in.y0 + y, whole, [&](Painter& q) {
            WinRule(q, 0, w, z.k.cardRule * u);
            float at = head;
            for (const std::wstring& s : ls)
                WinSay(q, z, kRoleCardClass, 0, at + ll / 2, WinText{s, k.said.tone}, z.fact, -1), at += ll;
            if (!vs.empty())
                WinSay(q, z, kRoleMeterLabel, w, beside ? at - ll / 2 : at + ll / 2, WinText{vs, kToneWord}, z.fact, 1, z.k.row);
        });
    y += saidH;

    // the numbers: what it is, what it does, the change against the mounted one; as many as the room holds
    const float step = ll + z.k.cardStat * u;
    const WinFacts facts = WinFactsOf(c.p, z, k, w, h - y);
    const std::vector<WinFact>& lines = facts.lines;
    const size_t rows = lines.size();
    if (rows > 0)
    {
        const float high = static_cast<float>(rows) * step + (z.k.cardRule + z.k.cardHead) * u;
        Hash kl = key(kCardLabels, high), kv = key(kCardNumbers, high);
        const bool arrows = facts.arrows;
        const float cx = facts.changeX, vx = facts.valueX;
        auto aside = [&](const WinStat& s) {
            return arrows && !s.aside.empty() && WinWidth(c.p, kRoleMeterLabel, s.label, z.fact) + WinWidth(c.p, kRoleMeterLabel, s.aside, z.fact) +
                       WinWidth(c.p, kRoleMeterFigure, s.value.s, z.fact) + 2 * z.k.cardCol * u <= vx;
        };
        for (const WinFact& q : lines)
        {
            kl.S(q.label).I(q.s->head ? 1 : 0), say(kv, q.value), say(kv, q.s->change), kv.S(aside(*q.s) ? q.s->aside : std::wstring());
            if (q.from >= 0)
                kv.F(q.from);
            if (q.s->share >= 0)
                kv.F(q.s->share);
        }
        auto each = [&](auto&& row) {
            for (size_t i = 0; i < rows; ++i)
                row(lines[i], (static_cast<float>(i) + 0.5f) * step);
        };
        if (stands(2))
            Kept(c, kl.h, w, high, in.x0, in.y0 + y, whole, [&](Painter& q) {
                for (size_t i = 0; i < rows; i += 2) // (a label and its number are far apart: the eye runs along the ground)
                {
                    const float b0 = roundf(static_cast<float>(i) * step), b1 = roundf(static_cast<float>(i + 1) * step);
                    q.Fill({{-4 * u, b0}, {w + 4 * u, b0}, {w + 4 * u, b1}, {-4 * u, b1}}, kFamFrame, 0.2f, z.k.cardBand, q.Out().v[kLLight]);
                }
                each([&](const WinFact& s, float mid) { // (as light as the words beside them; the word over its lines at full ink)
                    WinSay(q, z, s.s->head ? kRoleCardClass : kRoleMeterLabel, 0, mid, WinText{s.label, kToneWord}, z.fact, -1, s.s->head ? 1.0f : z.k.row);
                });
                WinRule(q, 0, w, static_cast<float>(rows) * step + z.k.cardRule * u, 0.3f);
            });
        if (stands(3))
            Kept(c, kv.h, w, high, in.x0, in.y0 + y, whole, [&](Painter& q) {
                each([&](const WinFact& line, float mid) {
                    const WinStat& s = *line.s;
                    if (aside(s)) // (here, not with the labels: those are the dearest part of a step already)
                        WinSay(q, z, kRoleMeterLabel, WinWidth(q, kRoleMeterLabel, s.label, z.fact) + z.k.cardCol * u, mid, WinText{s.aside, kToneQuiet}, z.fact, -1, 0.8f);
                    if (s.share >= 0) // (its meter: a thin line along its foot, the same ink as how many the verb takes)
                    {
                        const float y1 = roundf(mid + step / 2), y0 = y1 - std::max(2.0f, roundf(2 * u)), x = roundf(w * std::min(1.0f, s.share));
                        q.Fill({{0, y0}, {w, y0}, {w, y1}, {0, y1}}, kFamFrame, 0, 0.22f, q.Out().v[kLBed]);
                        if (x > 0)
                            q.Fill({{0, y0}, {x, y0}, {x, y1}, {0, y1}}, kFamFrame, 0.35f, 0.9f, q.Out().v[kLInk]);
                    }
                    if (line.from >= 0)
                        WinSay(q, z, kRoleMeterFigure, line.from, mid, line.value, z.fact, -1);
                    else
                        WinSay(q, z, kRoleMeterFigure, vx, mid, line.value, z.fact, 1);
                    if (line.second)
                        return;
                    WinSay(q, z, kRoleMeterFigure, cx, mid, s.change, z.fact, 1);
                    if (!arrows || s.change.s.empty() || (s.change.tone != kToneGood && s.change.tone != kToneBad) || q.Out().v[kLWords].empty())
                        return;
                    const float tip = roundf(5 * u) * (s.change.tone == kToneGood ? -1.0f : 1.0f), x = w - 6 * u;
                    const uint32_t ink = q.Out().v[kLWords].back().col; // (the number's own ink)
                    std::vector<V>& to = q.Out().v[kLInk];
                    const size_t from = to.size();
                    q.Fill({{x, mid + tip}, {x + 6 * u, mid - tip}, {x - 6 * u, mid - tip}}, kFamKeyGrey, 0, 1, to);
                    for (size_t i = from; i < to.size(); ++i)
                        to[i].col = ink | 0xFF000000u;
                });
            });
        y += high;
    }

    // the words, cut at the card's foot; a bar where more of them stand below or above
    if (k.paras.empty() || k.folded)
        return lay;
    // (the largest step that stands whole in the room there is with the picture shut, so a passage keeps its size while it stands and
    // while its picture opens over it; none that does: the first, and it scrolls - WinSizes::read. Chosen when the passage, the room or
    // the size of the HUD is another, with its lines)
    const float room = floorf(h - y + opened + 0.01f); // (whole pixels: the same on every frame of the way)
    Hash kt = key(kCardText, room);
    for (const WinPara& a : k.paras)
        kt.I(static_cast<int64_t>(WinKeyOf(a)));
    kt.Bytes(&c.p.LookOf(), sizeof(Look));
    if (text.of != kt.h) // (each paragraph wrapped on its own, in its role's letters)
    {
        text.of = kt.h;
        for (int step = z.factStep; step >= 0; --step) // (never larger than the window's stat rows)
        {
            text.size = z.read[step], text.rows.clear(), text.looks.clear(), text.pieces.clear();
            for (const WinPara& a : k.paras)
            {
                size_t at = 0; // (where the row starts in its paragraph: the wrap drops only what stands between two)
                for (std::wstring& s : ParaLines(c.p, a.head ? kRoleCardClass : kRoleCardFaction, a, text.size, w - z.k.barLane * u))
                {
                    if (const size_t found = a.pieces.empty() ? std::wstring::npos : a.text.s.find(s, at); found != std::wstring::npos)
                        at = found;
                    text.pieces.push_back(PiecesOf(a, static_cast<int>(at), static_cast<int>(s.size()))), at += s.size();
                    text.looks.push_back(a.text.tone + (a.head ? WinLines::kLookHead : 0)), text.rows.push_back(std::move(s));
                }
            }
            if (static_cast<float>(text.rows.size()) * WinLine(c.p, z.k, text.size) <= room)
                break;
        }
    }
    const float tx = text.size, tl = WinLine(c.p, z.k, tx);
    const int all = static_cast<int>(text.rows.size()), shown = std::min(all, std::max(0, static_cast<int>((h - y + 0.02f) / tl)));
    if (shown <= 0)
        return lay;
    const int first = std::min(std::max(0, k.first), all - shown);
    const Box4 cut{whole.x0, in.y0 + y, whole.x1, in.y0 + y + static_cast<float>(shown) * tl};
    lay.text = {in.x0, cut.y0, in.x1, cut.y1}, lay.first = first, lay.all = all, lay.shown = shown;
    if (all > shown) // (its bar's lane, the words' right margin and the card's inset beside it: what the mouse presses; once pressed the drag holds
                     // it, h2_dockinput.cpp ReadIns)
        lay.track = {in.x1 - z.k.barLane * u, cut.y0, whole.x1, cut.y1};
    for (int i = first; i < first + shown && stands(4 + i - first); ++i)
    {
        const std::wstring& s = text.rows[static_cast<size_t>(i)];
        const int look = static_cast<size_t>(i) < text.looks.size() ? text.looks[static_cast<size_t>(i)] : kToneWord;
        static const std::vector<WinPiece> kPlain;
        const std::vector<WinPiece>& pieces = static_cast<size_t>(i) < text.pieces.size() ? text.pieces[static_cast<size_t>(i)] : kPlain;
        const bool head = look >= WinLines::kLookHead;
        Hash kp = key(kCardText, tl);
        kp.I(i).S(s);
        if (look != kToneWord || !pieces.empty())
            kp.I(look);
        for (const WinPiece& q : pieces)
            kp.I(q.at).I(q.rgb).I(q.style);
        Kept(c, kp.h, w, tl, in.x0, cut.y0 + static_cast<float>(i - first) * tl, cut, [&](Painter& q) {
            // (raised figures - a planet's mass, 10 to the 24th - small and raised, as the game's window draws them: no face has them all)
            const int role = head ? kRoleCardClass : kRoleCardFaction, tone = head ? look - WinLines::kLookHead : look;
            float x = 0;
            for (size_t a = 0, b = 0; a < s.size(); a = b)
            {
                b = a;
                const bool up = glyphset::SuperDigit(s[a]) != 0;
                const WinPiece as = PieceAt(pieces, a);
                std::wstring run;
                for (const size_t end = RunEnd(s, pieces, a, s.size()); b < end; ++b)
                    run += up ? glyphset::SuperDigit(s[b]) : s[b];
                const float px = up ? roundf(0.62f * tx) : tx;
                WinInk ink = InkOf(z.k, tone);
                if (as.rgb)
                    ink = OwnInk(as.rgb);
                ink.tier *= z.k.row, ink.style = as.style;
                WinSay(q, role, x, 0.5f * tl - (up ? roundf(0.28f * tx) : 0), run, px, -1, ink);
                x += b < s.size() ? WinWidth(q, role, run, px, as.style) : 0;
            }
        });
    }
    if (all > shown)
        Kept(c, key(kCardBar, cut.y1 - cut.y0).I(first).I(all).h, w, cut.y1 - cut.y0, in.x0, cut.y0, cut,
             [&](Painter& q) { WinBar(q, w, 0, cut.y1 - cut.y0, static_cast<float>(first), static_cast<float>(shown), static_cast<float>(all), static_cast<float>(all - shown)); });
    return lay;
}

WinPicSeen WinSeenOf(const Picture* p)
{
    // (a texel counts that is neither clear nor near black; the window keeps the answer for its picture: h2_window.cpp WinState::seen)
    WinPicSeen s;
    if (!p || p->n <= 0 || p->argb.size() < static_cast<size_t>(p->n) * static_cast<size_t>(p->n))
        return s;
    const int n = p->n;
    int x0 = n, y0 = n, x1 = -1, y1 = -1;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
        {
            const uint32_t t = p->argb[static_cast<size_t>(y) * n + x];
            const uint32_t a = t >> 24, r = (t >> 16) & 0xFF, g = (t >> 8) & 0xFF, b = t & 0xFF;
            if (a > 8 && std::max({r, g, b}) > 12)
                x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
        }
    if (x1 >= x0 && y1 >= y0)
    {
        // (of the side the painter draws at the size it is asked - the picture's lit part, the clear room the reader leaves round it
        // not counted: h2_itemlook.cpp CutOf)
        const int in = std::max(1, static_cast<int>(lroundf(p->lit * static_cast<float>(n)))), left = (n - in) / 2;
        auto of = [&](int v) { return std::min(1.0f, std::max(0.0f, static_cast<float>(v - left) / static_cast<float>(in))); };
        s = {of(x0), of(y0), of(x1 + 1), of(y1 + 1)};
    }
    return s;
}

WinStripLay WinStrip(const WinPicSeen& s, float w, float most, WinPicMove m)
{
    WinStripLay l;
    const float sw = std::max(1e-3f, s.x1 - s.x0), sh = std::max(1e-3f, s.y1 - s.y0), a = sw / sh; // (its seen part's width over its height)
    const float open = std::min(1.0f, std::max(0.0f, m.open));
    // (the strip as wide as the card; the whole picture as wide as the card too where the room holds it, else as tall as the room and
    // narrower, in its middle: a tall picture or a square one is never cut when open. A picture wider than the strip stands whole in it:
    // open, only its name goes)
    float fullW = std::min(w, most * a), fullH = fullW / a;
    l.strip = roundf(std::min(w * kWinStripShare, w / a));
    const bool whole = w / a <= l.strip + 0.5f;
    if (whole)
        fullW = w, fullH = l.strip;
    const float wd = w + (fullW - w) * open, high = wd / a;
    l.wide = wd;
    l.high = roundf(l.strip + (fullH - l.strip) * open);
    l.shut = whole ? open < 0.5f : l.high <= l.strip + 0.5f;
    const float off = std::max(0.0f, high - l.high) / 2;
    l.size = wd / sw;
    l.cx = roundf((w - wd) / 2 - s.x0 * l.size + l.size / 2);
    l.cy = roundf(-off - s.y0 * l.size + l.size / 2);
    return l;
}

WinCardLay PaintItemCard(Ctx& c, const WinSizes& z, const WinCard& k, const Box4& in, WinLines& text, int verbLit, float picTop, WinPicMove move)
{
    const Picture* const pic = k.pic && k.picStrip && picTop > 0 ?PictureOf(c.in, k.pic) : nullptr;
    if (!pic)
        return CardBody(c, z, k, in, text, verbLit, picTop, 0);
    const float u = z.u, w = in.x1 - in.x0;
    // its strip, open as far as `move` says (at most 0.62 of the card's height: its words keep the rest)
    const WinPicSeen seen = move.known ? move.seen : WinSeenOf(pic);
    const WinStripLay s = WinStrip(seen, w, roundf((in.y1 - in.y0) * kWinStripMost), move);
    // (its words under it as it stands: open, they go down and come back as it shuts - a picture's block and a word's are not drawn in
    // the order they are asked, so neither stands over the other)
    WinPicMove shut = move;
    shut.open = 0;
    const float shutHigh = WinStrip(seen, w, roundf((in.y1 - in.y0) * kWinStripMost), shut).high;
    WinCardLay lay = CardBody(c, z, k, in, text, verbLit, picTop, s.high + z.k.cardHead * u, s.high - shutHigh);
    const float nl = WinLine(c.p, z.k, z.cardName), pad = roundf(10 * u);
    const std::vector<std::wstring> name = WinWrap(c.p, kRoleCardName, k.name.s, z.cardName, w - 2 * pad);
    const float band = static_cast<float>(name.size()) * nl + pad; // (the name over the strip's foot, on as many lines as it needs)
    // (not shut, the picture is seen whole, no name over its foot: the name is the row's in the list beside it. Shut, the foot under the
    // name darkened; the name drawn in the picture's own block, after it, so over it)
    const bool named = s.shut && !name.empty();
    const float y0 = named ? s.high - band - roundf(1.5f * nl) : s.high, y1 = named ? s.high - band : s.high;
    Hash kp;
    kp.I(kCardPic).I(static_cast<int64_t>(LookKey(z.k))).I(k.pic).I(PicHeld(c, k.pic)).F(s.size).F(s.cx).F(s.cy).F(s.high).F(w).F(y0).F(y1).F(u);
    if (named)
        kp.F(band).S(k.name.s).I(k.name.tone).I(k.name.rgb);
    // (the key that shows it whole, or shuts it, at its top right on a dark plate of its own, so it reads over any picture - while it is
    // shut, or stands open by that key; under the pointer alone it would say nothing true)
    const bool hint = !k.picHint.word.empty() && (k.picOpen ? move.open >= 1 : s.shut);
    const float hk = hint ? WinKey(c.p, c.in, c.m, k.picHint.key, 0, 0, false) : 0, hp = roundf(8 * u), hg = hk > 0 ? roundf(7 * u) : 0;
    const float hw = hint ? roundf(hk + hg + WinWidth(c.p, kRolePanelTitle, k.picHint.word, z.fact) + 2 * hp) : 0, hh = hint ? roundf(std::max(c.p.SignH(), z.factLine) + 6 * u) : 0;
    if (hint)
        kp.I(kCardHint).F(hw).F(hh).F(hk).S(k.picHint.word).Fact(k.picHint.key.glyph).Fact(k.picHint.key.key);
    const Box4 box{in.x0, in.y0, in.x1, in.y0 + s.high};
    Kept(c, kp.h, w, s.high, in.x0, in.y0, box, [&](Painter& q) {
        // (open narrower than the card - a tall or square picture, or a short card - the room beside it holds the picture again, as
        // wide as the card and darkened: the words under it are covered whole)
        if (s.wide < w - 0.5f)
        {
            const float sw = std::max(1e-3f, seen.x1 - seen.x0), sh = std::max(1e-3f, seen.y1 - seen.y0), b = std::max(w / sw, s.high / sh);
            q.ItemFoot(k.pic, pic, roundf(w / 2 + (0.5f - (seen.x0 + seen.x1) / 2) * b), roundf(s.high / 2 + (0.5f - (seen.y0 + seen.y1) / 2) * b), b, -1e9f, -1e9f,
                       kWinStripBack);
        }
        q.ItemFoot(k.pic, pic, s.cx, s.cy, s.size, y0, y1, kWinStripDark);
        float y = s.high - band + nl / 2;
        for (size_t i = 0; named && i < name.size(); ++i)
            WinSay(q, z, kRoleCardName, pad, y, WordsAs(name[i], k.name), z.cardName, -1), y += nl;
    });
    if (hint)
        Kept(c, kp.I(1).h, hw, hh, in.x1 - hw - roundf(6 * u), in.y0 + roundf(6 * u), box, [&](Painter& q) {
            Lists own; // (the picture stands in the words' layer, over every other: its plate and its key's outline go there too, in their order)
            Painter r = q.With(own);
            r.Fill(r.CutBox(0, 0, hw, hh, kCellCut), kColBlack, 0, 0.72f, own.v[kLDim]);
            WinKey(r, c.in, c.m, k.picHint.key, hp, hh / 2, true);
            WinSay(r, z, kRolePanelTitle, hp + hk + hg, hh / 2, WinText{k.picHint.word, kToneWord}, z.fact, -1);
            for (int L = 0; L < kLayers; ++L)
                if (L != kLModel)
                    q.Out().v[kLWords].insert(q.Out().v[kLWords].end(), own.v[L].begin(), own.v[L].end());
        });
    lay.pic = box;
    return lay;
}
} // namespace h2
