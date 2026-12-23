// The pad's keyboard as a window's pane (h2_window.h kPaneLetters, LetterPad): its keys on the windows' own plates, the key in hand in the hand's
// yellow as a list's row is, a wide key with its button's sign, the prompt line under them and the shift's state at its right end. Where it
// stands: h2_winkeys.h PlaceLetters.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#include "h2_winkeys.h"

#include "h2_winlay.h"

namespace h2
{
namespace
{
// (u) a key, the room between two; the keys to the prompt line
constexpr float kKey = 54, kKeyGap = 6, kFootOver = 12;
constexpr float kLetterOf = 0.52f; // a letter at most this share of its key's height
constexpr int kLetterRow = 74, kLetterFoot = 75; // (kept pieces' numbers, beside h2_keylist.cpp's)

float KeyGap(const WinSizes& z) { return std::max(2.0f, roundf(kKeyGap * z.u)); }
float FootHigh(Painter& p, const WinSizes& z) { return ceilf(std::max(p.SignH(), z.labelLine)); }
// the clear room its keys and its prompt line ask
Box4 Need(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, const LetterPad& k, float W)
{
    const float gap = KeyGap(z), rows = static_cast<float>(LetterRowsOf(k)), cols = static_cast<float>(std::max(1, k.cols));
    float key = roundf(kKey * z.u);
    for (const LetterKey& q : k.keys) // (as wide as the widest of the wide keys' words asks: none is cut)
        if (q.word.size() > 1)
        {
            const float ask = WinKey(p, in, m, q.key, 0, 0, false) + WinWidth(p, kRolePanelTitle, q.word, z.act) + roundf(7 * z.u) + 2 * roundf(6 * z.u) + 2, span = static_cast<float>(std::max(1, q.span));
            key = std::max(key, ceilf((ask + gap) / span - gap));
        }
    const float acts = ActsRow(p, in, m, z, w, W, 0, 0, false) + z.k.cardCol * z.u + WinWidth(p, kRolePanelTitle, L"SHIFT LOCK", z.label);
    return {0, 0, std::max(cols * (key + gap) - gap, ceilf(acts)), rows * (key + gap) - gap + roundf(kFootOver * z.u) + FootHigh(p, z)};
}
// a key's plate: a button's, the one in hand's edge and light round it (h2_winkit.h InHand)
void KeyPlate(Painter& q, const WinSizes& z, const Box4& b, bool hand, float atX, float atY)
{
    ButtonPlate(q, b, z.u, 0);
    Plate(q, z, b, kPlateVerb, kPlateAtRest, atX, atY);
    if (hand)
        InHand(q, z, b, PlateBody().cut * z.u, PlateEdgePx(z.k, z.H, true, q.LookOf().edge > 0), 1);
}
// the box of the field typed into (px): a row with a caret in it, of the last window before `w` that has one; else the last question's whole box
// (what it says and its answers stand while its field is typed into); empty: none
Box4 FieldBox(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H)
{
    const Window* const first = m.windows.data();
    const Window* self = first;
    while (self < first + m.windows.size() && self != &w && self->id != w.id)
        ++self;
    for (const Window* q = self; q-- > first;)
    {
        for (size_t i = 0; i < q->panes.size(); ++i)
        {
            const WinList* const l = ListOf(*q, q->panes[i]);
            if (!l)
                continue;
            for (size_t r = 0; r < l->rows.size(); ++r)
            {
                const WinCell* const f = FieldOf(l->rows[r]);
                if (!f || f->caret < 0)
                    continue;
                const Lay a = LayOf(p, in, m, z, *q, W, H);
                if (i >= a.spots.size())
                    return a.box;
                const Box4& room = a.spots[i].in;
                const WinListLay lay = LayList(p, z, *l, room, 0);
                const float y = lay.rows.y0 + (static_cast<float>(r) - lay.first) * lay.row;
                return y >= lay.rows.y0 && y + lay.row <= lay.rows.y1 + 1 ? Box4{room.x0, y, room.x1, y + lay.row} : a.spots[i].box;
            }
        }
        if (Asks(*q))
            return LayOf(p, in, m, z, *q, W, H).box;
    }
    return {};
}
} // namespace

const LetterPad* LettersOf(const Window& w)
{
    for (const WinPane& q : w.panes)
        if (q.kind == kPaneLetters && q.at >= 0 && q.at < static_cast<int>(w.letters.size()) && !w.letters[static_cast<size_t>(q.at)].keys.empty())
            return &w.letters[static_cast<size_t>(q.at)];
    return nullptr;
}

Lay LettersLay(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H)
{
    Lay a;
    const BoxRoom r = BoxRoomOf(p, z, W, H);
    const Box4 need = Need(p, in, m, z, w, *LettersOf(w), W);
    const float edge = std::max({r.side[0], r.side[1], r.side[2], r.side[3]});
    a.box = PlaceLetters(W, H, edge, z.gap + 2 * z.u, need.x1 + 2 * z.inset, need.y1 + 2 * z.inset, FieldBox(p, in, m, z, w, W, H)).box;
    a.in = {a.box.x0 + z.inset, a.box.y0 + z.inset, a.box.x1 - z.inset, a.box.y1 - z.inset};
    a.spots.resize(w.panes.size());
    for (size_t i = 0; i < w.panes.size(); ++i)
        if (w.panes[i].kind == kPaneLetters)
        {
            a.spots[i].box = a.box, a.spots[i].in = a.in;
            break;
        }
    return a;
}

void PaintLetters(Ctx& c, const WinSizes& z, const Window& w, const LetterPad& k, const WinSpot& s)
{
    const Box4& in = s.in;
    const int rows = LetterRowsOf(k);
    const float gap = KeyGap(z), foot = FootHigh(c.p, z), wide = in.x1 - in.x0;
    // (the keys fill the room they are given: at a place handed in, or where the screen had less than they ask)
    const float keyW = (wide + gap) / static_cast<float>(std::max(1, k.cols)) - gap;
    const float keyH = floorf((in.y1 - in.y0 - foot - roundf(kFootOver * z.u) + gap) / static_cast<float>(std::max(1, rows)) - gap);
    if (!(keyW > 2 && keyH > 2))
        return;
    const float px = std::min(z.name, kLetterOf * std::min(keyW, keyH));
    if (c.w) // (every letter of both layers placed at once: a shift makes no texture grow)
    {
        RoleAs vo(c.p, kRoleListRow);
        for (wchar_t ch = L'!'; ch <= L'~'; ++ch)
            c.p.Ready(std::wstring(1, ch), px);
    }
    // a row a kept piece, so a step of the hand paints the row it leaves and the row it comes to
    for (int row = 0; row < rows; ++row)
    {
        Hash h;
        h.I(kLetterRow).I(static_cast<int64_t>(LookKey(z.k))).F(z.u).F(wide).F(keyW).F(keyH).F(px).Fact(c.m.input.family).I(row);
        for (size_t i = 0; i < k.keys.size(); ++i)
            if (SeatOf(k, i).row == row)
                h.S(k.keys[i].word).I(k.keys[i].span).Fact(k.keys[i].key.glyph).Fact(k.keys[i].key.key).I(static_cast<int>(i) == k.hand);
        const float y0 = roundf(in.y0 + static_cast<float>(row) * (keyH + gap));
        Kept(c, h.h, ceilf(wide), keyH, in.x0, y0, s.box, [&](Painter& q) {
            for (size_t i = 0; i < k.keys.size(); ++i)
            {
                const LetterSeat at = SeatOf(k, i);
                if (at.row != row)
                    continue;
                const LetterKey& key = k.keys[i];
                const bool hand = static_cast<int>(i) == k.hand;
                const Box4 b{roundf(static_cast<float>(at.col) * (keyW + gap)), 0, roundf(static_cast<float>(at.col + key.span) * (keyW + gap) - gap), keyH};
                const float mid = keyH / 2;
                KeyPlate(q, z, b, hand, in.x0, y0);
                const int tone = hand ? kToneFocus : kToneWord;
                if (key.word.size() == 1)
                {
                    WinSay(q, z, kRoleListRow, roundf((b.x0 + b.x1) / 2), mid, WinText{key.word, tone}, px, 0);
                    continue;
                }
                const float sign = WinKey(q, c.in, c.m, key.key, 0, 0, false), room = b.x1 - b.x0 - 2 * roundf(6 * z.u), lead = sign > 0 ? sign + roundf(7 * z.u) : 0;
                const std::wstring word = WinFit(q, kRolePanelTitle, key.word, z.act, std::max(0.0f, room - lead));
                const float x = roundf((b.x0 + b.x1 - lead - WinWidth(q, kRolePanelTitle, word, z.act)) / 2);
                if (sign > 0)
                    WinKey(q, c.in, c.m, key.key, x, mid, true);
                WinSay(q, z, kRolePanelTitle, x + lead, mid, WinText{word, tone}, z.act, -1);
            }
        });
    }
    Hash h;
    h.I(kLetterFoot).I(static_cast<int64_t>(LookKey(z.k))).F(z.u).F(wide).F(foot).Fact(c.m.input.family).S(k.state.s).I(k.state.tone);
    for (const WinAct& a : w.acts)
        h.I(static_cast<int64_t>(WinKeyOf(a)));
    Kept(c, h.h, ceilf(wide), foot, in.x0, roundf(in.y1 - foot), s.box, [&](Painter& q) {
        ActsRow(q, c.in, c.m, z, w, c.W, 0, foot / 2, true);
        WinSay(q, z, kRolePanelTitle, wide, foot / 2, k.state, z.label, 1);
    });
    SayOnce(c.e.drew, "the pad's keyboard: " + std::to_string(k.keys.size()) + " keys"); // (tools\bench\decided_map.h CoreFrame reads it)
}
} // namespace h2
