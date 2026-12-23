// HUD 2's LB layer as kinds (h2_lb.h): the look's file reader, and one measure, keys and paint for the four kinds -
// nearest, picker, goals, lbhints - and the card's drawer's row (LbCardDrawer). Each is one kept block made again when what it shows changes (its key: the look, its
// place, the facts it draws); the picker's ranges are live words (they change every frame while it is open).
#include "h2_lb.h"

#include "h2_buttons.h"
#include "h2_groupedit.h"
#include "h2_iconcell.h"
#include "h2_kinds.h"
#include "h2_lookfile.h"
#include "ui/lbmod.h" // (Act: the layer's actions, one list)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

namespace h2
{
namespace
{
// ---- the file's rows (h2_lookfile.h)
namespace lf = lookfile;
constexpr lf::Field<LbLook> kSets[] = {
    lf::Flag<&LbLook::hideNotReady>("hide_not_ready"),
    lf::Number<&LbLook::nearestPx>("nearest_px", "u", 0, lf::kSize),
    lf::Number<&LbLook::pickW>("pick_w", "u", 0, lf::kWide),
    lf::Number<&LbLook::pickRows>("pick_rows", "", 0, lf::kRows),
    lf::Number<&LbLook::pickPx>("pick_px", "u", 0, lf::kSize),
    lf::Number<&LbLook::pickHeadPx>("pick_head_px", "u", 0, lf::kSize),
    lf::Number<&LbLook::pickSmallPx>("pick_small_px", "u", 0, lf::kSize),
    lf::Number<&LbLook::goalW>("goal_w", "u", 0, lf::kWide),
    lf::Number<&LbLook::goalRows>("goal_rows", "", 0, lf::kRows),
    lf::Number<&LbLook::goalPx>("goal_px", "u", 0, lf::kSize),
    lf::Number<&LbLook::goalSmallPx>("goal_small_px", "u", 0, lf::kSize),
    lf::Number<&LbLook::itemH>("item_h", "u", 0, lf::kSize),
    lf::Number<&LbLook::itemGap>("item_gap", "u", 0, lf::kSize),
    lf::Number<&LbLook::itemPad>("item_pad", "u", 0, lf::kSize),
    lf::Number<&LbLook::chipGap>("chip_gap", "u", 0, lf::kSize),
    lf::Number<&LbLook::apW>("ap_w", "u", 0, lf::kWide),
    lf::Number<&LbLook::apTop>("ap_top", "u", 0, lf::kWide),
    lf::Number<&LbLook::enemyIn>("enemy_in", "u", 0, lf::kSize),
    lf::Number<&LbLook::enemyLine>("enemy_line", "u", 0, lf::kSize),
    lf::Number<&LbLook::cantTier>("cant_tier", "", 0, 1),
    lf::Number<&LbLook::goalRowsSmall>("goal_rows_small", "", 0, lf::kRows),
};
bool ReadSet(LbLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
constexpr lf::Row<LbLook> kLookRows[] = {{"set", "set key field value", 4, 4, 3, ReadSet}};
// the element's carry: the look it was measured with (its key in the kept block's)
struct LbCarry
{
    uint64_t look = 0;
    float own[4] = {};   // (the panel a mark of the whole screen draws, OwnPanel, and what it was found from)
    uint64_t ownKey = 0;
    std::vector<HitBox> presses; // (the goal panel's places to press, as its kept block was drawn: handed in again each frame)
};

// ---- drawing helpers
const wchar_t* const kCats[5] = {L"THREATS", L"MISSION", L"NAVIGATION", L"SHIPS", L"LOOT"};
const wchar_t* const kTabs[3] = {L"ACTIONS", L"QUEUE", L"SETTINGS"};
// a secondary or not-ready word's tone [P]: the key grey half way to white (Painter::Word's 10 + a family), not the
// situation's tint (pink in a fight: a greyed action would read as a danger)
constexpr int kGrey = 10 + kFamKeyGrey;
constexpr int kGlyphLB = 4, kGlyphRB = 5, kGlyphA = 0, kGlyphB = 1; // (glyphs::Id's numbers: h2_elements.cpp GlyphWord)

// a button's chip: always in its own shape (h2_buttons.h PadFace: the family unread, the Xbox pad's - never its name in a
// keycap, OW 2573); drawn or only measured; its width (0: no such button)
float Chip1(Painter& p, const Model& m, int glyph, float x, float y, bool draw)
{
    ButtonFace f;
    return PadFace(glyph, m.input.family, f) ? p.Face(x, y, f, draw) : 0;
}
// a binding's chip (the targeting press: pad.nearest), its key's when it has no glyph
float BindChip(Painter& p, const FrameIn& in, const Model& m, const Binding& b, float x, float y, bool draw)
{
    if (b.glyph.Has())
        return Chip1(p, m, b.glyph.v, x, y, draw);
    if (!b.key.Has() || b.key.v.empty())
        return 0;
    ButtonFace f;
    if (ChipFace(in.buttons, b, m.input.family, f))
        return p.Face(x, y, f, draw);
    const std::wstring s = Upper(b.key.v);
    if (draw)
        p.Chip(x, y, s, kFamKeyGrey);
    return p.KeyW(s);
}
bool On(const Fact<bool>& f) { return f.Has() && f.v; }
bool PadDevice(const Model& m) { return m.input.device.Has() && m.input.device.v == kDevicePad; }
// a row's line: the taller of its words and its chips
float LineH(Painter& p, float px) { return std::max(p.LineHeight(p.Px(px)), p.SignH()); }

// ---- the layer's items (lb.item: the chord's own button's chip - LB is the hand's, not shown - and the word)
using lbmod::Act; // (what an action is, its number and what it needs: core\ui\lbmod.h; the model keeps the number, h2_lbfill.h)
Act ActOf(const LbEntry& e) { return e.act.Has() && e.act.v >= 0 && e.act.v < lbmod::kActs ? static_cast<Act>(e.act.v) : Act::Count; }
// the actions that have a button of the game's or ours, so a picture (h2_reads.cpp LbIcons reads them): what an action is, not
// whether its picture has come
constexpr bool ButtonAct(Act a) { return a == Act::Scan || a == Act::Formation || a == Act::Comms || a == Act::Goals || a == Act::Order; }
bool DrawerAct(const LbEntry& e); // it stands in the target card's drawer (kBands)
struct Item
{
    const LbEntry* e = nullptr;
    std::wstring word;
};
// an entry the layer shows (a not-ready one left out when the look says so)
bool Offered(const LbEntry& e, const LbLook& k) { return e.button.Has() && e.word.Has() && (!k.hideNotReady || On(e.ready)); }
const LbEntry* EntryOf(const Model& m, const LbLook& k, Act act)
{
    for (const LbEntry& e : m.pad.entries)
        if (ActOf(e) == act && Offered(e, k))
            return &e;
    return nullptr;
}
Item ItemOf(const Model& m, const LbLook& k, Act act)
{
    Item it;
    it.e = EntryOf(m, k, act);
    if (it.e)
        it.word = it.e->word.v;
    return it;
}
float ItemW(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const Item& it)
{
    const float u = p.GroupU();
    return Chip1(p, m, it.e->button.v, 0, 0, false) + k.chipGap * u + p.Width(it.word, p.LabelPx());
}
float RowW(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const std::vector<Item>& its)
{
    const float u = p.GroupU();
    float w = 2 * k.itemPad * u;
    for (size_t i = 0; i < its.size(); ++i)
        w += ItemW(p, in, m, k, its[i]) + (i ? k.itemGap * u : 0);
    return w;
}
// one item on its middle `mid` from x: the chip, the word; a chord that cannot apply (shown when the look keeps it) at the
// look's tier, its chip struck through; its width
float DrawItem(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const Item& it, float x, float mid)
{
    const float u = p.GroupU();
    const float ch = p.SignH();
    const float cw = Chip1(p, m, it.e->button.v, x, mid - ch / 2, true);
    const bool ready = On(it.e->ready);
    if (!ready)
        p.Line({{x - 2 * u, mid + ch * 0.4f}, {x + cw + 2 * u, mid - ch * 0.4f}}, 2 * u, kFamKeyGrey, 1);
    p.Word(x + cw + k.chipGap * u, mid, it.word, p.LabelPx(), "lm", ready ? 1.0f : k.cantTier, ready ? 0 : kGrey);
    return cw + k.chipGap * u + p.Width(it.word, p.LabelPx());
}
// an item's chord as its icon cell has it: the chip the size of the cell's name, on the name's own smallest (as the maneuver
// row's keys: h2_edges_man.cpp NameKey); drawn or only measured; its width
float CellChip(Painter& p, const FrameIn& in, const Model& m, const Item& it, float x, float y, bool draw)
{
    return Chip1(p, m, it.e->button.v, x, y, draw);
}
// A row of items laid out: a row with an action that has a button (ButtonAct) is icon cells (h2_iconcell.h), every item of
// it, the chord's chip left of the name or under it by the rows' one rule in `room` px; any other the chips and words on one
// line. Nothing moves when a picture comes
struct RowLay
{
    std::vector<IconCellBox> cells; // (from 0, 0; empty: the one line)
    float w = 0, h = 0;             // its outline's
    float over = 0;                 // from its top to the cells (px)
};
constexpr float kCellsPad = 8; // (u: from the outline to the cells, above and below)
RowLay LayRow(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const std::vector<Item>& its, float room)
{
    const float u = p.GroupU();
    RowLay l;
    if (std::none_of(its.begin(), its.end(), [](const Item& it) { return ButtonAct(ActOf(*it.e)); }))
    {
        l.w = RowW(p, in, m, k, its), l.h = k.itemH * u;
        return l;
    }
    const IconCellLook look = GroupCell(p);
    std::vector<IconRowCell> row;
    for (const Item& it : its)
        row.push_back({it.word, CellChip(p, in, m, it, 0, 0, false), p.SignH()});
    const IconKeyAt key = IconRowKey(p, look, row, k.itemGap * u, room - 2 * k.itemPad * u);
    float x = 0;
    for (const IconRowCell& r : row)
    {
        l.cells.push_back(IconCellMeasure(p, look, r.name, x, 0, r.keyW, r.keyH, key));
        x = l.cells.back().x1 + k.itemGap * u, l.h = std::max(l.h, l.cells.back().y1);
    }
    l.w = ceilf(x - k.itemGap * u + 2 * k.itemPad * u), l.over = kCellsPad * u, l.h = ceilf(l.h + 2 * l.over);
    return l;
}
// `n` lines of a list at their closest: clear of one another and of the outline
struct LinesNear
{
    float near, edge, tall;
    LinesNear(Painter& p, float n) : near(std::max(2.0f, floorf(1.6f * p.GroupU()))), edge(floorf(kCellsPad * p.GroupU() / 2)), tall(ceilf(n * p.SignH() + (n - 1) * near + 2 * edge)) {}
};
// THE ITEMS AS A LIST: a line each - its button, its picture, its name -, the buttons in one column, the pictures in the next (empty where an action has
// none, so the words are one column too: kWordsApart), `tall` px high at the most, but never lower than its
// lines clear of one another and of the outline (a ship with parts has five: the card reaches down for them while LB is held). `tight`: beside
// who speaks there is no room for it as wide: no pictures, close together at the drawer's foot, so the line lies over as little of them as may be
RowLay LayLines(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const std::vector<Item>& its, float tall, bool tight)
{
    const float u = p.GroupU(), n = static_cast<float>(its.size());
    const LinesNear least(p, n);
    const float near = least.near, edge = least.edge;
    tall = std::max(tall, least.tall);
    const float most = floorf((tall - n * p.SignH() - 2 * edge) / std::max(1.0f, n - 1)), air = std::min(most, tight ? near : floorf(kCellsPad * u));
    IconCellLook look = GroupCell(p);
    if (tight || std::none_of(its.begin(), its.end(), [](const Item& it) { return it.e->icon.Has(); }))
        look.pic = 0;
    float keys = 0, y = 0;
    for (const Item& it : its)
        keys = std::max(keys, CellChip(p, in, m, it, 0, 0, false));
    RowLay l;
    for (const Item& it : its)
    {
        l.cells.push_back(IconCellMeasure(p, look, it.word, 0, y, keys, p.SignH(), kKeyLine));
        y = l.cells.back().y1 + air, l.w = std::max(l.w, l.cells.back().x1);
    }
    l.w = ceilf(l.w + 2 * k.itemPad * u), l.over = std::max(edge, std::min(air, floorf((tall - (y - air)) / 2))), l.h = ceilf(y - air + 2 * l.over);
    if (tight) // (its foot as far from the outline as the outline's second line asks)
        l.over = floorf(tall - (y - air) - edge), l.h = tall;
    return l;
}
// the row in its outline from (x0, y0), `w` x `h` (as laid out, or larger); a chord that cannot apply: its cell refused, its
// chip struck through, as on the one line
void DrawRow(Ctx& c, const LbLook& k, const std::vector<Item>& its, const RowLay& l, float x0, float y0, float w, float h, bool panel = true)
{
    const float u = c.p.GroupU();
    if (panel) // (in a panel's own drawer: that panel's outline holds it)
        c.PlacedPanel(x0, y0, x0 + w, y0 + h);
    float x = x0 + k.itemPad * u;
    const auto starts = [&](const IconCellBox& b) { return b.NameCx() - b.nameW / 2; };
    for (size_t i = 0; i < its.size(); ++i)
    {
        const Item& it = its[i];
        if (!l.cells.empty() && l.cells[i].Line() && fabsf(starts(l.cells[i]) - starts(l.cells[0])) > 0.5f)
            SayOnce(c.e.pending, kWordsApart + std::string("its word ") + std::to_string(i + 1));
        if (l.cells.empty())
        {
            x += DrawItem(c.p, c.in, c.m, k, it, x, y0 + l.h / 2) + k.itemGap * u;
            continue;
        }
        IconCellBox b = l.cells[i];
        b.x0 += x, b.x1 += x, b.y0 += y0 + l.over, b.y1 += y0 + l.over;
        int id = 0;
        std::string said;
        const Picture* pic = IconPicture(c.in, it.e->icon, id);
        const bool ready = On(it.e->ready);
        if (!IconCell(c.p, b, id, pic, it.word, ready ? kIconRest : kIconRefused, &said) && it.e->icon.Has()) // (none of its own: its line's column stands empty)
            SayOnce(c.e.drew, "LB action " + std::to_string(it.e->act.v) + (ButtonAct(ActOf(*it.e)) ? "" : " (it has no button)") + ": " + said);
        if (float kx = 0, ky = 0; b.KeyAt(kx, ky))
        {
            kx += b.Line() ? (b.keyW - CellChip(c.p, c.in, c.m, it, 0, 0, false)) / 2 : 0; // (in the middle of the list's column of buttons)
            CellChip(c.p, c.in, c.m, it, kx, ky, true);
            const float mid = ky + b.keyH / 2, ch = b.keyH;
            if (!ready)
                c.p.Line({{kx - 2 * u, mid + ch * 0.4f}, {kx + b.keyW + 2 * u, mid - ch * 0.4f}}, 2 * u, kFamKeyGrey, 1);
        }
    }
}

// ENEMIES NEARBY's measures (contenders.md 1.9): two bare lines - "3 ENEMIES NEARBY" (`nearestPx`, the number pink) and
// `enemyLine` under it "[chip] " and what the press does (pad.nearest_word, `itemPx`) - right-aligned `enemyIn` in from the
// card's top-right corner
struct EnemyLay
{
    std::wstring num, words;
    float w = 0, h = 0;   // the box (its right and top edges the card's corner)
    float l1 = 0, l2 = 0; // the two lines' widths
};
EnemyLay EnemyLayOf(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, float u, bool nearest)
{
    EnemyLay l;
    const int n = m.hostiles.Has() ? m.hostiles.v : 0;
    l.num = std::to_wstring(n) + L" ", l.words = n == 1 ? L"ENEMY NEARBY" : L"ENEMIES NEARBY";
    const float px = k.nearestPx * u, ipx = p.LabelPx(), line = std::max(k.enemyLine * u, p.SignH() / 2 + p.LineHeight(p.Px(k.nearestPx * u)) / 2);
    l.l1 = p.Width(l.num, p.Px(px)) + p.Width(l.words, p.Px(px));
    l.l2 = nearest ? BindChip(p, in, m, m.pad.nearest, 0, 0, false) + k.chipGap * u + p.Width(m.pad.nearestWord.v, p.Px(ipx)) : 0;
    const float in2 = k.enemyIn * u, lh1 = p.LineHeight(p.Px(px)), lh2 = std::max(p.LineHeight(p.Px(ipx)), p.SignH());
    l.w = std::max(l.l1, l.l2) + in2 + 4 * u;
    l.h = in2 + lh1 / 2 + (nearest ? line + lh2 / 2 : lh1 / 2) + 4 * u;
    return l;
}

// what each kind shows (its rows), and whether it stands
struct Shows
{
    bool stand = false;
    const char* none = nullptr;
    bool nearest = false; // (nearest: its second line, the press)
    int rows = 0;         // (picker, goals, the hints' entries, the drawer's)
};
// ENEMIES NEARBY's (and whether its second line, the targeting press, stands: LbNearestPress)
Shows NearestShows(const Model& m)
{
    Shows s;
    if (!PadDevice(m))
        return s.none = "not the pad", s;
    if (!m.target.id.IsNone())
        return s.none = m.target.id.Has() ? "a target (the card stands)" : "target.id unknown", s;
    if (!(m.hostiles.Has() && m.hostiles.v > 0))
        return s.none = "no hostiles near", s;
    s.nearest = m.pad.nearestWord.Has() && (m.pad.nearest.glyph.Has() || m.pad.nearest.key.Has());
    s.stand = true;
    return s;
}
Shows ShowsOf(const Model& m, const Row& row, const LbLook& k)
{
    Shows s;
    switch (row.kind)
    {
    case kElNearest: return NearestShows(m);
    case kElPicker:
        if (!On(m.pad.picker.open))
            return s.none = "the picker is closed", s;
        s.rows = std::min(static_cast<int>(m.pad.picker.rows.size()), std::max(1, k.pickRows));
        break;
    case kElGoals:
        if (!On(m.pad.goals.open))
            return s.none = "the goal panel is closed", s;
        s.rows = std::min(static_cast<int>(m.pad.goals.rows.size()), std::max(1, k.goalRows));
        break;
    case kElLbHints:
    case kElLbTop:
        if (!On(m.pad.on) || !On(m.pad.shown))
            return s.none = On(m.pad.on) ? "LB not held" : "the modifier is off (LB is the action wheel's)", s;
        // (the hints: the arch's row alone - the tabs' chords in their panels' drawers, LbBand, or the chip; the key column and
        // the list header's filter in their places, OW 2598)
        s.rows = static_cast<int>(std::count_if(m.pad.entries.begin(), m.pad.entries.end(), [&](const LbEntry& e) {
            if (!Offered(e, k) || !e.act.Has())
                return false;
            return row.kind == kElLbTop ? ActOf(e) == Act::Goals : ActOf(e) == Act::EngineKill || ActOf(e) == Act::Cockpit;
        }));
        if (!s.rows)
            return s.none = "nothing offered", s;
        break;
    default: return s.none = "not an LB kind", s;
    }
    s.stand = true;
    return s;
}

// the picker's and goal panel's measures (u: the panels' unit)
struct PanelLay
{
    float in = 0, headH = 0, rowH = 0, footH = 0, gap = 0, h = 0;
};
PanelLay PickLay(Painter& p, const LbLook& k, float u, int rows)
{
    PanelLay l;
    l.in = PanelGaps(p, u).inset, l.gap = PanelGaps(p, u).row; // (HUDSPACE: the flight gap system)
    l.headH = LineH(p, k.pickHeadPx * u);
    l.rowH = std::max(p.LineHeight(p.Px(k.pickPx * u)), p.SignH()); // (the one in hand has a sign)
    l.footH = p.SignH();
    l.h = 2 * l.in + l.headH + l.gap + rows * (l.rowH + l.gap) + l.footH;
    return l;
}
constexpr float kGoalMark = 16, kGoalMore = 16; // (u; a goal's row: its mark at the left, the arrows' column at the right)
// a picker's row: what its name leaves free at its right, for its range or, the focused one, the A chip and its verb
constexpr float kPickMark = 16, kPickRange = 70, kPickMost = 1.25f; // (u; the most it widens for a long name, of its own width: wider, at 4:3 and 5:4 it stood in the clear centre and lost rows)
float PickEnd(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const PickRow& r, float u)
{
    const float chip = r.verb.Has() ? Chip1(p, m, kGlyphA, 0, 0, false) + p.Width(r.verb.v, p.LabelPx()) + 16 * u : 0.0f;
    return std::max(kPickRange * u, chip);
}
// ... the panel's room: its own, wider for a name that needs it
float PickWide(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, float u)
{
    float w = k.pickW * u;
    for (const PickRow& r : m.pad.picker.rows)
        if (r.name.Has())
            w = std::max(w, ceilf(kPickMark * u + p.Width(Upper(r.name.v), p.Px(k.pickPx * u)) + PickEnd(p, in, m, k, r, u)));
    return std::min(w, kPickMost * k.pickW * u);
}
// The rows it stands with (`rows`, the run that keeps the focused one): each name whole, on more lines where the widest panel has no room for it
// on one (OW 2226), its row as much higher
struct PickRows
{
    int off = 0;
    std::vector<std::vector<std::wstring>> names; // a row each
    std::vector<float> top;                       // from the first row's
    float more = 0;                               // what those lines add to the panel
};
PickRows PickRowsOf(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, float u, int rows, const PanelLay& l)
{
    const Picker& pk = m.pad.picker;
    const int from = pk.first.Has() ? pk.first.v : 0, focus = pk.focus.Has() ? pk.focus.v : -1;
    PickRows out;
    out.off = std::max(0, std::min(focus - from - rows + 1, static_cast<int>(pk.rows.size()) - rows));
    const float wide = PickWide(p, in, m, k, u);
    float y = 0;
    for (int i = 0; i < rows; ++i)
    {
        const PickRow& r = pk.rows[static_cast<size_t>(out.off + i)];
        // (its first line beside A and its verb, in hand or not: a name does not break anew as the hand comes to it)
        const float room = wide - kPickMark * u + 1, first = room - PickEnd(p, in, m, k, r, u);
        out.names.push_back(r.name.Has() ? WordLines(p, {kRoleListRow}, Upper(r.name.v), k.pickPx * u, first, room) : std::vector<std::wstring>());
        const float add = static_cast<float>(std::max<size_t>(1, out.names.back().size()) - 1) * l.rowH;
        out.top.push_back(y), y += l.rowH + l.gap + add, out.more += add;
    }
    return out;
}
// The lines a goal's word and the line under it ask, one number each for all rows of the tab, so that no row moves as they scroll
void GoalLines(Painter& p, const LbLook& k, float u, const Goals& g, float room, int& word, int& line)
{
    word = line = 1;
    for (const GoalRow& r : g.rows)
    {
        if (r.word.Has())
            word = std::max(word, static_cast<int>(WordLines(p, {kRoleListRow}, Upper(r.word.v), k.goalPx * u, room, room).size()));
        if (r.line.Has())
            line = std::max(line, static_cast<int>(WordLines(p, {kRoleListRow}, r.line.v, k.goalSmallPx * u, room, room).size()));
    }
}
PanelLay GoalLay(Painter& p, const LbLook& k, float u, int rows, int title, int word, int line) // (`title`, `word`, `line`: their lines)
{
    PanelLay l;
    l.in = PanelGaps(p, u).inset, l.gap = PanelGaps(p, u).row; // (HUDSPACE: the flight gap system)
    l.headH = p.LineHeight(p.Px(k.goalPx * u)) + (title ? l.gap + title * p.LineHeight(p.Px(k.goalSmallPx * u)) : 0);
    l.rowH = static_cast<float>(word) * p.LineHeight(p.Px(k.goalPx * u)) + static_cast<float>(line) * p.LineHeight(p.Px(k.goalSmallPx * u));
    l.footH = p.SignH();
    l.h = 2 * l.in + l.headH + l.gap + rows * (l.rowH + l.gap) + l.gap + l.footH;
    return l;
}

// whether a box keeps kExtentGap from every other outline (a circle by its true distance)
bool Clear(const ElementOut& e, float x0, float y0, float x1, float y1, float u)
{
    const float g = kExtentGap * u - 0.5f; // (half a pixel's grace: a place set exactly the gap away is clear)
    for (const ElementOut::Other& o : e.others)
    {
        if (o.circle)
        {
            const float dx = std::max({x0 - o.cx, 0.0f, o.cx - x1}), dy = std::max({y0 - o.cy, 0.0f, o.cy - y1});
            if (dx * dx + dy * dy < (o.r + g) * (o.r + g))
                return false;
            if (o.over > 0 && x0 < o.cx + o.overW + g && o.cx - o.overW < x1 + g && o.cy - o.r - o.over < y1 + g && y0 < o.cy) // (its own panel over the crown)
                return false;
        }
        else if (x0 < o.x1 + g && o.x0 < x1 + g && y0 < o.y1 + g && o.y0 < y1 + g)
            return false;
    }
    return true;
}

const ElementOut::Other* OtherOf(const ElementOut& e, const char* id)
{
    for (const ElementOut::Other& o : e.others)
        if (o.row && o.row->id && std::strcmp(o.row->id, id) == 0)
            return &o;
    return nullptr;
}
// the top centre's ladder (contenders.md 1.8; the autopilot chip and its panel take the same rung): 1 top centre, `apTop`
// under the screen's top edge; 2 under what stands at the top in that span (the comm window, the subtitles, the banner:
// 8 u below the lowest); 3 over the list, its left edge on the list's (`listW` its width), clear of it - a place that
// exists at every size. The first that keeps clear of every other outline; none: the last (the list's) when there is a
// list, else rung 1. `over`: the room its look's ornaments need above it. Returns the rung (1..3); `w` may become the list's width on rung 3 when `listWide`
int Ladder(const ElementOut& e, const LbLook& k, float u, float W, float& w, float h, bool listWide, float over, float& x0, float& y0)
{
    x0 = W / 2 - w / 2, y0 = k.apTop * u + over;
    if (Clear(e, x0, y0, x0 + w, y0 + h, u))
        return 1;
    float low = -1;
    for (const ElementOut::Other& o : e.others)
        if (!o.circle && o.y0 < y0 + h && o.x0 < x0 + w && x0 < o.x1)
            low = std::max(low, o.y1);
    if (low >= 0 && Clear(e, x0, low + 8 * u + over, x0 + w, low + 8 * u + over + h, u))
        return y0 = low + 8 * u + over, 2;
    if (const ElementOut::Other* l = OtherOf(e, "list"))
    {
        if (listWide)
            w = l->x1 - l->x0;
        x0 = l->x0, y0 = l->y0 - kExtentGap * u - h;
        return 3;
    }
    return 1;
}

// the look's key
uint64_t LookKey(const LbLook& k)
{
    Hash h;
    h.Bytes(k.key.data(), k.key.size());
    lf::Stamp(h, kSets, k);
    return h.h;
}
std::wstring Num(int v) { return std::to_wstring(v); }

// THE PANELS THAT MARKS OF THE WHOLE SCREEN DRAW (the autopilot's chip, the row over the arch, the goals): each one's place, found from the outlines
// before it by its measure, which says it to every mark after it (ElementOut::marks), and by its paint
struct RowAt
{
    std::vector<Item> its; // (none: nothing stands)
    RowLay l;
    float x0 = 0, y0 = 0, w = 0;
    int rung = 0;
};
RowAt ArchRow(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const ElementOut& e, float u, float W)
{
    RowAt r;
    const ElementOut::Other* ar = OtherOf(e, "arch");
    for (const Act act : {Act::EngineKill, Act::Cockpit})
        if (Item it = ItemOf(m, k, act); it.e && ar)
            r.its.push_back(std::move(it));
    if (r.its.empty())
        return r;
    r.l = LayRow(p, in, m, k, r.its, W / 3), r.w = r.l.w;
    const float cx = ar->circle ? ar->cx : (ar->x0 + ar->x1) / 2, top = ar->circle ? ar->cy - ar->r - ar->over : ar->y0; // (over its plate too, shown or not)
    r.x0 = cx - r.w / 2, r.y0 = top - kExtentGap * u - r.l.h;
    return r;
}
RowAt TopRow(Painter& p, const FrameIn& in, const Model& m, const LbLook& k, const ElementOut& e, float u, float W)
{
    RowAt r;
    if (Item it = ItemOf(m, k, Act::Goals); it.e)
        r.its.push_back(std::move(it));
    if (r.its.empty())
        return r;
    r.l = LayRow(p, in, m, k, r.its, W / 3), r.w = r.l.cells.empty() ? std::max(k.apW * u, r.l.w) : r.l.w; // (a cell's outline: its own width)
    r.rung = Ladder(e, k, u, W, r.w, r.l.h, false, p.Reach(1), r.x0, r.y0);
    return r;
}
struct GoalsAt
{
    PanelLay l;
    float x0 = 0, y0 = 0, w = 0;
    int rows = 0, title = 0, word = 1, line = 1, rung = 0;
};
GoalsAt GoalsOf(Painter& p, const Model& m, const LbLook& k, const ElementOut& e, float u, float W, int rows)
{
    GoalsAt a;
    const Goals& g = m.pad.goals;
    // (a setting's help takes two lines, whatever it says: the rows stay where they are from one to the next)
    a.title = !g.title.Has() || g.title.v.empty() ? 0 : g.tab.Has() && g.tab.v == 2 ? 2 : 1;
    // its place: the top centre's ladder (contenders.md 1.8), the list's width and fewer rows on the last rung
    a.w = (k.goalW + 2 * kSpacing.inset) * u;
    GoalLines(p, k, u, g, (k.goalW - kGoalMark - kGoalMore) * u, a.word, a.line);
    // (longer rows are fewer: the panel is no higher for them)
    const PanelLay one = GoalLay(p, k, u, 1, a.title, 1, 1), more = GoalLay(p, k, u, 1, a.title, a.word, a.line);
    const auto fit = [&](int n) { return std::clamp(static_cast<int>(static_cast<float>(n) * (one.rowH + one.gap) / (more.rowH + more.gap)), std::min(n, 1), n); };
    a.rows = fit(rows), a.l = GoalLay(p, k, u, a.rows, a.title, a.word, a.line);
    a.rung = Ladder(e, k, u, W, a.w, a.l.h, true, p.Reach(1), a.x0, a.y0);
    if (a.rung == 3 && a.rows > fit(k.goalRowsSmall))
    {
        const float foot = a.y0 + a.l.h;
        a.rows = std::max(1, fit(k.goalRowsSmall)), a.l = GoalLay(p, k, u, a.rows, a.title, a.word, a.line), a.y0 = foot - a.l.h;
    }
    return a;
}
// ... its box with its ornaments, into the element's marks; found again when something it is made from changed (its kept block's own key)
void OwnPanel(const Model& m, ElementOut& e, const FrameIn& in, Painter& p, const LbLook& k, float u, float W, float H, int rows)
{
    LbCarry& st = *static_cast<LbCarry*>(e.kindState.get());
    Hash h, words, live;
    KeysLb(m, e, h, words, live);
    for (const ElementOut::Other& o : e.others)
        h.F(o.cx).F(o.cy).F(o.r).F(o.over).F(o.overW);
    if (const uint64_t key = TrimKey(h.I(rows).F(W).F(H), p, u, in); st.ownKey != key)
    {
        float x0 = 0, y0 = 0, w = 0, tall = 0;
        if (e.row->kind == kElGoals)
        {
            const GoalsAt a = GoalsOf(p, m, k, e, u, W, rows);
            x0 = a.x0, y0 = a.y0, w = a.w, tall = a.l.h;
        }
        else if (const RowAt r = e.row->kind == kElLbTop ? TopRow(p, in, m, k, e, u, W) : ArchRow(p, in, m, k, e, u, W); !r.its.empty())
            x0 = r.x0, y0 = r.y0, w = r.w, tall = r.l.h;
        const PanelSide was = p.Side();
        p.Stand(PanelSideAt(x0, x0 + w, W, EdgeGapPx(*in.layout, H)));
        const float at[4] = {x0 - p.Reach(0), y0 - p.Reach(1), x0 + w + p.Reach(2), y0 + tall + p.Reach(3)};
        p.Stand(was);
        std::copy(std::begin(at), std::end(at), st.own), st.ownKey = key;
        if (!(w > 0))
            std::fill(std::begin(st.own), std::end(st.own), 0.0f);
    }
    if (st.own[2] > st.own[0])
    {
        ElementOut::Other o;
        o.x0 = st.own[0], o.y0 = st.own[1], o.x1 = st.own[2], o.y1 = st.own[3], o.row = e.row;
        e.marks.push_back(o);
    }
}
} // namespace

bool ReadLook(const std::string& text, const std::string& key, LbLook& out, std::string& why, Drafts drafts)
{
    return lf::Read(text, key, kLookRows, out, why, drafts);
}

// the layer's faces inside the owners' panels (h2_lb.h): only with a look and the layer shown
// (they stay in their places while LB is held, the maintainer, OW 2598: "Stay where they are")
static bool FacesOn(const FrameIn& in, const Model& m) { return in.lb && On(m.pad.on) && On(m.pad.shown); }
int LbWeaponsKey(const FrameIn& in, const Model& m, bool groupRow, bool disruptorRow)
{
    if (!FacesOn(in, m))
        return -1;
    const LbEntry* e = groupRow ? EntryOf(m, *in.lb, Act::WeaponGroup) : disruptorRow ? EntryOf(m, *in.lb, Act::CruiseDisruptor) : nullptr;
    return e ? e->button.v : -1;
}
bool LbListHead(const FrameIn& in, const Model& m, int& glyph, std::wstring& word, std::wstring& shortWord)
{
    const LbEntry* e = FacesOn(in, m) ? EntryOf(m, *in.lb, Act::Filter) : nullptr;
    if (!e)
        return false;
    glyph = e->button.v;
    const std::wstring kind = m.pad.filter.Has() ? m.pad.filter.v : std::wstring();
    word = kind.empty() ? L"FILTER" : L"FILTER " + kind, shortWord = kind.empty() ? L"FILTER" : kind;
    return true;
}
bool LbNearestPress(const FrameIn& in, const Model& m) { return in.lb && NearestShows(m).nearest; }
bool LbShoulders(const Model& m) { return On(m.pad.torpedoChord) && PadDevice(m); }
float LbShoulderChip(Painter& p, const Model& m, float x, float y, bool draw)
{
    const int mod = m.pad.modifier.Has() ? m.pad.modifier.v : kGlyphLB, partner = m.pad.partner.Has() ? m.pad.partner.v : kGlyphRB;
    // (the two buttons' own shapes side by side, as every weapons key: h2_buttons.h PadPairFace - the family unread, the Xbox
    // pad's; never "LB+RB" in a keycap, OW 2573); an id with no row: nothing
    ButtonFace f;
    return PadPairFace(mod, partner, m.input.family, f) ? p.Face(x, y, f, draw) : 0;
}
// the hold mark [P]: the word HOLD small before its button (the maintainer, 9 Dec 04:47 and 05:06: "HOLD [RB]")
namespace
{
constexpr float kHoldWordPx = 11;   // the word (u)
constexpr float kHoldGap = 4;       // the word to its chip (u)
constexpr float kHoldLeast = 0.75f; // set at most this much smaller to fit; less room: a bar under the chip
} // namespace
float LbHoldW(Painter& p)
{
    const float u = p.GroupU();
    return kHoldGap * u + p.Width(L"HOLD", p.Px(kHoldWordPx * u));
}
float LbHoldLeast(Painter& p)
{
    const float u = p.GroupU();
    return kHoldGap * u + ceilf(kHoldLeast * p.Width(L"HOLD", p.Px(kHoldWordPx * u)) + 0.5f);
}
constexpr float kHoldUnder = 2; // (under its chip: the gap, u)
float LbHoldUnder(Painter& p)
{
    const float u = p.GroupU(), px = p.Px(kHoldWordPx * u * kHoldLeast);
    float top = 0, foot = 0;
    return ceilf(kHoldUnder * u + (p.InkRows(L"HOLD", px, top, foot) ? foot - top : px));
}
void LbHoldBelow(Painter& p, float x, float y, float w, float h)
{
    const float u = p.GroupU(), under = LbHoldUnder(p);
    p.Word(x + w / 2, y + h + (under + kHoldUnder * u) / 2, L"HOLD", kHoldWordPx * u * kHoldLeast, "mm", 0.85f, kGrey);
}
bool LbHoldMark(Painter& p, float x, float y, float w, float h, float before)
{
    const float u = p.GroupU(), room = before - kHoldGap * u, ww = p.Width(L"HOLD", p.Px(kHoldWordPx * u));
    const float px = kHoldWordPx * u * (ww > room ? room / ww : 1.0f); // (in the room the row has - never a wider column)
    const bool word = px >= kHoldWordPx * u * kHoldLeast;
    if (word) // (key grey, on the chip's middle)
        p.Word(x - kHoldGap * u, y + h / 2, L"HOLD", px, "rm", 0.85f, kGrey);
    else // (no room: a short bar under the chip, the chip's width less its corners)
        p.Line({{x + 3 * u, y + h + 2.5f * u}, {x + w - 3 * u, y + h + 2.5f * u}}, 2.5f, kFamKeyGrey, 1);
    return word;
}
void LbFaceKey(const Model& m, Hash& k)
{
    k.Fact(m.pad.on).Fact(m.pad.shown).Fact(m.pad.filter).Fact(m.pad.torpedoChord).Fact(m.pad.modifier).Fact(m.pad.partner);
    if (On(m.pad.shown))
        for (const LbEntry& x : m.pad.entries)
            k.Fact(x.act).Fact(x.button).Fact(x.ready);
}

// THE SHARED LB DRAWER (h2_lb.h LbBandW): ONE TABLE - each host panel with LB prompts and the actions its drawer holds while LB
// is held. A pad button only ever as its pad icon (OW 2573): one whose icon cannot be drawn (FrameIn::buttons off, the pad's
// family unknown) is no item. Only the chords that were tabs on a panel's edge are drawers; the weapons box's key column, the
// list header's filter and the arch's row stay where they are (the maintainer, OW 2598: "Stay where they are")
namespace
{
struct BandRow
{
    const char* host;
    Act acts[5]; // (Act::Count: none)
};
constexpr BandRow kBands[] = {
    {"card", {Act::Order, Act::Scan, Act::Comms, Act::Formation, Act::NextPart}}, // (what goes back, and to the whole ship: on the part's own lines, PART)
    {"nn", {Act::HudMode, Act::Count, Act::Count, Act::Count, Act::Count}},
    {"weapons", {Act::EditGroups, Act::CruiseDisruptor, Act::Count, Act::Count, Act::Count}}, // (the disruptor: where no launcher row of the box carries its chord)
};
bool DrawerAct(const LbEntry& e) { return e.act.Has() && std::find(std::begin(kBands[0].acts), std::end(kBands[0].acts), ActOf(e)) != std::end(kBands[0].acts); }
static_assert(kBands[0].host[0] == 'c', "the card's row first (DrawerAct)");
} // namespace
float LbCardTall(Painter& p) { return LinesNear(p, static_cast<float>(std::size(kBands[0].acts))).tall; }
namespace
{
bool GroupsHere(const Model& m, const char* host) { return GroupsOpen(m) && host && !strcmp(host, "weapons"); }
bool PadIcons(const FrameIn& in, const Model& m) { return in.buttons && m.input.family.Has(); }
bool DisruptorRow(const Model& m)
{
    for (const Launcher& L : m.weapons.launchers)
        if (L.kind.Has() && L.kind.v == kLaunchDisruptor)
            return true;
    return false;
}
std::vector<Item> BandActs(const FrameIn& in, const Model& m, const char* host)
{
    std::vector<Item> its;
    if (!host || !in.lb || !On(m.pad.on) || !On(m.pad.shown) || !PadIcons(in, m))
        return its;
    const LbLook& k = *in.lb;
    for (const BandRow& r : kBands)
        if (!strcmp(r.host, host))
            for (const Act act : r.acts)
                if (act != Act::Count && !(act == Act::CruiseDisruptor && DisruptorRow(m)))
                    if (Item it = ItemOf(m, k, act); it.e && PadButton(m.input.family.v, it.e->button.v))
                        its.push_back(std::move(it));
    return its;
}
// the band's items laid out one under another: with an action that has a button's picture (ButtonAct: the target card's) a list, on every screen (the
// maintainer, 23 Dec 2026: "I'd actually like that to be the default layout of that drawer"), else each its chip and its word
struct BandLay
{
    RowLay row;
    bool cells = false;
    float w = 0, h = 0; // (its items' outline, the look's pads round them)
};
BandLay LayBand(Painter& p, const FrameIn& in, const Model& m, const std::vector<Item>& its, const BandRoom& room)
{
    const float u = p.GroupU();
    const LbLook& k = *in.lb;
    BandLay b;
    const float pad = 2 * k.itemPad * u;
    b.cells = std::any_of(its.begin(), its.end(), [](const Item& it) { return ButtonAct(ActOf(*it.e)); });
    if (b.cells)
    {
        b.row = LayLines(p, in, m, k, its, room.tall, false);
        if (b.row.w > room.list)
            b.row = LayLines(p, in, m, k, its, room.tall, true);
        b.w = b.row.w, b.h = b.row.h;
        return b;
    }
    for (const Item& it : its)
        b.w = std::max(b.w, ItemW(p, in, m, k, it));
    b.w += pad, b.h = its.size() * k.itemH * u;
    return b;
}
} // namespace
float LbBandW(Painter& p, const FrameIn& in, const Model& m, const char* host, const BandRoom& room, float* high)
{
    const std::vector<Item> its = BandActs(in, m, host);
    if (its.empty())
        return 0;
    const BandLay b = LayBand(p, in, m, its, room);
    if (high)
        *high = ceilf(b.h);
    return ceilf(b.w);
}
DrawerSeat WeaponsDrawer(Painter& p, const FrameIn& in, const Model& m, float u, const DrawerBox& b)
{
    if (GroupsOpen(m)) // (the weapon groups' editor stands in the same drawer: h2_groupedit.h)
        return GroupsSeat(p, m, u, b);
    float high = 0;
    const float w = LbBandW(p, in, m, "weapons", {}, &high);
    return w > 0 ? SeatDrawer(b, w, high, kDrawerJoint * u) : DrawerSeat{};
}
void LbBand(Ctx& c, const char* host, float x0, float y0, float x1, float y1, const BandRoom& room)
{
    if (GroupsHere(c.m, host))
        return GroupsBand(c, x0, y0, x1, y1);
    const std::vector<Item> its = BandActs(c.in, c.m, host);
    if (its.empty() || !c.chrome)
        return;
    const LbLook& k = *c.in.lb;
    const float u = c.p.GroupU();
    const BandLay b = LayBand(c.p, c.in, c.m, its, room);
    const float bx = roundf((x0 + x1 - b.w) / 2), by = roundf((y0 + y1 - b.h) / 2); // (centred in the band)
    if (b.cells)
        DrawRow(c, k, its, b.row, bx, by, b.w, b.h, false);
    else
        for (size_t i = 0; i < its.size(); ++i)
            DrawItem(c.p, c.in, c.m, k, its[i], bx + k.itemPad * u, by + (i + 0.5f) * k.itemH * u);
    c.e.drew.push_back(std::string("the LB drawer of ") + host + ": " + std::to_string(its.size()) + " items");
}
void LbBandKeys(const Model& m, Hash& k)
{
    GroupsKeys(m, k);
    k.Fact(m.pad.on).Fact(m.pad.shown).Fact(m.input.family);
    for (const LbEntry& x : m.pad.entries)
        k.Fact(x.act).Fact(x.button).Fact(x.ready).Fact(x.word).I(x.icon.Has() ? IconKey(x.icon.v) : 0);
    for (const Launcher& L : m.weapons.launchers) // (the disruptor's chord: in the weapons box's drawer without a row of its own)
        k.Fact(L.kind);
}

Size MeasureLb(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float W, float H, int rowsAt)
{
    Size s;
    if (!in.lb)
    {
        s.none = "no LB look handed in (the shipped looks\\lb.tsv; bench --lb)", s.need = "lb";
        return s;
    }
    const LbLook& k = *in.lb;
    Shows sh = ShowsOf(m, row, k);
    if (!sh.stand)
        return s.none = sh.none, s;
    if (rowsAt > 0 && (row.kind == kElPicker || row.kind == kElGoals)) // (given way: fewer rows)
        sh.rows = std::min(sh.rows, rowsAt);
    if (!e.kindState)
        e.kindState = std::make_shared<LbCarry>();
    static_cast<LbCarry*>(e.kindState.get())->look = LookKey(k);
    e.pending.clear();
    switch (row.kind)
    {
    case kElNearest:
    {
        const EnemyLay l = EnemyLayOf(p, in, m, k, u, sh.nearest); // (bare lines in the card's corner: their extent and its inset)
        s.w = l.w, s.h = l.h, s.rows = sh.nearest ? 2 : 1;
        break;
    }
    case kElPicker:
        e.pending.push_back("pushing the side chat feed up while the picker stands (OW 1287 card 7): no chat element yet");
    {
        const PanelLay l = PickLay(p, k, u, sh.rows);
        s.w = PickWide(p, in, m, k, u) + 2 * kSpacing.inset * u, s.h = l.h + PickRowsOf(p, in, m, k, u, sh.rows, l).more, s.rows = sh.rows;
        break;
    }
    case kElGoals: // (the whole screen: its place the top centre's ladder, from the outlines before it)
        s.w = W, s.h = H, s.rows = sh.rows;
        break;
    case kElLbTop:
        s.w = W, s.h = H, s.rows = 0;
        break;
    default: // lbhints: the whole screen
        e.pending.push_back("the Neural Net panel's hint at its corner, top left (no HoloHUD Neural Net panel yet, OW 1232 18a)");
        s.w = W, s.h = H, s.rows = 0;
        break;
    }
    e.marks.clear();
    if (row.home == Home::Screen)
        OwnPanel(m, e, in, p, k, u, W, H, s.rows);
    return s;
}

void KeysLb(const Model& m, const ElementOut& e, Hash& kept, Hash&, Hash& live)
{
    if (!e.row)
        return;
    const LbCarry* st = static_cast<const LbCarry*>(e.kindState.get());
    kept.I(static_cast<int64_t>(st ? st->look : 0)).I(e.row->kind).F(e.x0).F(e.y0).F(e.x1).F(e.y1).Fact(m.input.family).Fact(m.input.device);
    switch (e.row->kind)
    {
    case kElNearest:
        kept.Fact(m.hostiles).Fact(m.target.id).Fact(m.pad.nearest.glyph).Fact(m.pad.nearest.key).Fact(m.pad.nearestWord).Fact(m.pad.on);
        break;
    case kElPicker:
    {
        const Picker& pk = m.pad.picker;
        kept.Fact(pk.cat).Fact(pk.focus).Fact(pk.first).Fact(pk.total);
        for (const PickCat& n : pk.cats)
            kept.Fact(n.rows);
        for (const PickRow& r : pk.rows)
        {
            kept.Fact(r.id).Fact(r.name).Fact(r.verb).Fact(r.attitude).Fact(r.waypoint).Fact(r.attacker);
            live.S(r.range.Has() ? Dist(r.range.v) : std::wstring());
        }
        NameKeys(m, kept); // (the rows' names in their standing's colour)
        break;
    }
    case kElGoals:
    {
        const Goals& g = m.pad.goals;
        kept.Fact(g.tab).Fact(g.focus).Fact(g.first).Fact(g.title).Fact(m.input.device);
        for (const GoalRow& r : g.rows)
            kept.Fact(r.word).Fact(r.line).Fact(r.ready);
        for (const ElementOut::Other& o : e.others) // (its place: the ladder over the others' outlines)
            kept.F(o.x0).F(o.y0).F(o.x1).F(o.y1).I(o.row ? o.row->kind : -1);
        break;
    }
    default: // (lbhints: its entries, the card's apart)
        kept.Fact(m.pad.shown).Fact(m.pad.on).F(e.roomW);
        for (const Launcher& L : m.weapons.launchers) // (A: the disruptor's chord beside EDIT GROUPS without its own row)
            kept.Fact(L.kind);
        for (const LbEntry& x : m.pad.entries)
            if (!DrawerAct(x))
                kept.Fact(x.act).Fact(x.button).Fact(x.ready).Fact(x.word).I(x.icon.Has() ? IconKey(x.icon.v) : 0);
        for (const ElementOut::Other& o : e.others)
            kept.F(o.x0).F(o.y0).F(o.x1).F(o.y1).I(o.row ? o.row->kind : -1);
        break;
    }
}

// the layer (lbhints; contenders.md section 3, A in place): each chord in its owner's key place, by his answers (OW
// 1288-1289): the weapon chords "At weapons box"; the contact filter "List header"; the autopilot's goals "We can try top
// center..."; the HUD's mode "Neural Net panel"; ENGINE KILL over the arch [P]. Scan, hail and formation "At target card": the
// card's own drawer (OW 2576; LbCardDrawer)
static void PaintLayer(Ctx& c, const LbLook& k)
{
    // (EDIT GROUPS and the disruptor's chord, HUD ALWAYS / HUD FADES: in the weapons box's and the Neural Net panel's drawers,
    // LbBand; the autopilot chip: the element lbtop, PaintTop)
    // ENGINE KILL (the triggers fire the groups only) and COCKPIT VIEW over the arch's crown, one row: the ship's own and
    // its view, over the ship's own gauge (COCKPIT VIEW's place: the designer's, OW 2564 named only its chord)
    const RowAt r = ArchRow(c.p, c.in, c.m, k, c.e, c.u, c.W);
    if (r.its.empty())
        return;
    DrawRow(c, k, r.its, r.l, r.x0, r.y0, r.w, r.l.h);
    c.e.drew.push_back(r.its.size() > 1 ? "ENGINE KILL and COCKPIT VIEW over the arch" : ActOf(*r.its[0].e) == Act::EngineKill ? "ENGINE KILL over the arch" : "COCKPIT VIEW over the arch");
}
// the autopilot chip (lbtop): the top centre's ladder (contenders.md 1.8), the one panel of its element, so it comes down from
// the screen's top edge and goes back up by the panels' one rule (h2_grow.h, Framed::fromTop: a drawer with no panel of its
// own to come out of - the coordinator's call of 21 Dec, for the maintainer to see)
static void PaintTop(Ctx& c, const LbLook& k)
{
    if (!c.chrome)
        return;
    Painter& p = c.p;
    const RowAt r = TopRow(p, c.in, c.m, k, c.e, c.u, c.W);
    if (r.its.empty())
        return;
    const size_t had = p.Out().frames.size();
    DrawRow(c, k, r.its, r.l, r.x0, r.y0, r.w, r.l.h);
    if (p.Out().frames.size() == had + 1)
        p.Out().frames.back().whole = true, p.Out().frames.back().fromTop = true;
    c.e.drew.push_back("the autopilot chip on the top centre's rung " + std::to_string(r.rung));
}

void PaintLb(Ctx& c)
{
    if (!c.in.lb || !c.e.row)
        return;
    const LbLook& k = *c.in.lb;
    const Model& m = c.m;
    Painter& p = c.p;
    const float u = c.u, W = c.W;
    const float x0 = c.e.x0, y0 = c.e.y0, x1 = c.e.x1, y1 = c.e.y1, in = kSpacing.inset * u, gap = kSpacing.gap * u;
    Shows sh = ShowsOf(m, *c.e.row, k);
    if (!sh.stand)
        return;
    if (c.e.row->kind == kElPicker || c.e.row->kind == kElGoals) // (the rows Measure kept: given way, fewer)
        sh.rows = std::min(sh.rows, std::max(0, c.e.rows));
    switch (c.e.row->kind)
    {
    case kElNearest:
    {
        if (!c.chrome)
            return;
        const EnemyLay l = EnemyLayOf(p, c.in, m, k, u, sh.nearest); // two bare lines, right-aligned in the card's corner
        const float px = k.nearestPx * u, rx = x1 - k.enemyIn * u;
        const float m1 = y0 + k.enemyIn * u + p.LineHeight(p.Px(px)) / 2;
        p.Word(rx - l.l1, m1, l.num, px, "lm", 1, 10 + kFamHostile);
        p.Word(rx, m1, l.words, px, "rm", 1, 0);
        if (sh.nearest)
        {
            const float ch = p.SignH(), m2 = m1 + std::max(k.enemyLine * u, ch / 2 + p.LineHeight(p.Px(px)) / 2);
            BindChip(p, c.in, m, m.pad.nearest, rx - l.l2, m2 - ch / 2, true);
            p.Word(rx, m2, m.pad.nearestWord.v, p.LabelPx(), "rm", 1, 0);
        }
        return;
    }
    case kElPicker:
    {
        const Picker& pk = m.pad.picker;
        const PanelLay l = PickLay(p, k, u, sh.rows);
        const float cx0 = x0 + in, cx1 = x1 - in, px = k.pickPx * u, spx = k.pickSmallPx * u;
        const PickRows at = PickRowsOf(p, c.in, m, k, u, sh.rows, l); // (given way to fewer rows than the pad shows: the run that keeps the focused row)
        auto rowTop = [&](int i) { return y0 + in + l.headH + l.gap + at.top[static_cast<size_t>(i)]; };
        const float rangeX = cx1; // (the ranges' right edge: the content's end - the verb on the focused row only)
        const int first = pk.first.Has() ? pk.first.v : 0, focus = pk.focus.Has() ? pk.focus.v : -1;
        const int off = at.off;
        if (c.chrome)
        {
            p.HousePanel(x0, y0, x1, y1);
            const float hm = y0 + in + l.headH / 2, ch = p.SignH();
            const int cat = pk.cat.Has() && pk.cat.v >= 0 && pk.cat.v < 5 ? pk.cat.v : -1;
            if (cat < 0)
                c.Unknown("pad.picker.cat");
            else // (the list grown, contenders.md 1.6: "< CATEGORY >" one word, the hostile count kept right)
            {
                p.Word(cx0, hm, L"<  " + std::wstring(kCats[cat]) + L"  >", k.pickHeadPx * u, "lm", 1.0f);
                if (m.hostiles.Has())
                    p.Word(cx1, hm, Num(m.hostiles.v) + L" HOSTILE", spx, "rm", 1.0f, 10 + kFamHostile);
            }
            // the rows: the focused one marked (a hollow triangle at its left, the list's SELECTED form), the name in its
            // attitude's colour, the verb small at the right; the range a live word
            for (int i = 0; i < sh.rows; ++i)
            {
                const PickRow& r = pk.rows[static_cast<size_t>(off + i)];
                const float ty = rowTop(i), my = ty + l.rowH / 2;
                const bool held = first + off + i == focus;
                if (held)
                    p.Line({{cx0, my - 6 * u}, {cx0 + 9 * u, my}, {cx0, my + 6 * u}, {cx0, my - 6 * u}}, 1.5f, kFamGroup, 1);
                // (the waypoint's own group colour; any other row the one name colour rule, h2_kinds.h NameWord)
                const bool way = r.waypoint.Has() && r.waypoint.v;
                auto say = [&](float x, float y, const std::wstring& s, float tier) {
                    if (way)
                        p.Word(x, y, s, px, "lm", tier, 10 + kFamGroup);
                    else
                        NameWord(p, m, r.attitude, r.name, x, y, s, px, "lm", tier);
                };
                if (r.name.IsUnknown())
                    c.Unknown("pad.picker.rows[].name");
                float ly = my;
                for (const std::wstring& s : at.names[static_cast<size_t>(i)])
                    say(cx0 + kPickMark * u, ly, s, held ? 1.0f : 0.86f), ly += l.rowH;
                if (held && r.verb.Has()) // (the focused row's end: an A chip and what A does; the others their range)
                {
                    const float vw = p.Width(r.verb.v, p.LabelPx()), aw = Chip1(p, m, kGlyphA, 0, 0, false);
                    Chip1(p, m, kGlyphA, cx1 - vw - 6 * u - aw, my - ch / 2, true);
                    p.Word(cx1, my, r.verb.v, p.LabelPx(), "rm", 1.0f);
                }
            }
            // the foot: B back (A is on its row)
            const float fy = y1 - in - l.footH, bw = Chip1(p, m, kGlyphB, cx0, fy, true);
            p.Word(cx0 + bw + 6 * u, fy + l.footH / 2, L"BACK", p.LabelPx(), "lm", 0.86f);
        }
        for (int i = 0; i < sh.rows; ++i) // (live: the ranges; not on the focused row - its A and verb)
        {
            const PickRow& r = pk.rows[static_cast<size_t>(off + i)];
            if (first + off + i == focus)
                continue;
            if (r.range.Has())
                c.Live(rangeX, rowTop(i) + l.rowH / 2, Dist(r.range.v), spx, "rm", 0.86f);
        }
        return;
    }
    case kElGoals:
    {
        if (!c.e.kindState) // (Measure makes it)
            return;
        std::vector<HitBox>& presses = static_cast<LbCarry*>(c.e.kindState.get())->presses;
        if (!c.chrome)
        {
            c.e.hits = presses;
            return;
        }
        presses.clear();
        const Goals& g = m.pad.goals;
        const GoalsAt at = GoalsOf(p, m, k, c.e, u, W, sh.rows);
        const PanelLay& l = at.l;
        const int title = at.title, word = at.word, line = at.line;
        const float gx0 = at.x0, gy0 = at.y0, gx1 = gx0 + at.w, gy1 = gy0 + l.h;
        sh.rows = at.rows;
        c.e.drew.push_back("goal panel on the top centre's rung " + std::to_string(at.rung) + " (" + std::to_string(sh.rows) + " rows)");
        const float cx0 = gx0 + in, cx1 = gx1 - in, px = k.goalPx * u, spx = k.goalSmallPx * u;
        c.PlacedPanel(gx0, gy0, gx1, gy1);
        p.Out().frames.back().whole = true; // (it grows and shrinks as any panel: h2_grow.h)
        // the tabs (the bumpers step them, goals.cpp): the current one lit
        const int tab = g.tab.Has() ? g.tab.v : -1;
        const float th = p.LineHeight(p.Px(px));
        float tx = cx0;
        const bool keys = !PadDevice(m); // (on the keyboard every piece is a place to press)
        auto press = [&](float ax, float ay, float bx, float by, uint32_t piece) {
            if (keys)
                presses.push_back({ax, ay, bx, by, ActionKind::Goal, piece});
        };
        for (int t = 0; t < 3; ++t)
        {
            const float tw = p.Word(tx, gy0 + in + th / 2, kTabs[t], px, "lm", t == tab ? 1.0f : 0.75f, t == tab ? 10 + kFamGroup : kGrey);
            press(tx - 12 * u, gy0, tx + tw + 12 * u, gy0 + in + th + gap / 2, kGoalTab + static_cast<uint32_t>(t));
            tx += tw + 24 * u;
        }
        if (title)
        {
            float ty = gy0 + in + th + gap;
            for (const std::wstring& s : WordLines(p, {kRoleListRow}, g.title.v, spx, cx1 - cx0, cx1 - cx0, title, 0))
                p.Word(cx0, ty, s, spx, "la", 0.86f, kGrey), ty += p.LineHeight(p.Px(spx));
        }
        const int focus = g.focus.Has() ? g.focus.v : -1;
        // (the first row its module says, so a row under the mouse stays there; never with the focus out of sight)
        const int all = static_cast<int>(g.rows.size()), most = std::max(0, all - sh.rows);
        int first = std::max(0, std::min(g.first.Has() ? g.first.v : focus - sh.rows + 1, most));
        if (focus >= 0 && focus < all)
            first = std::min(std::max(first, focus - sh.rows + 1), focus);
        const float arrows = all > sh.rows ? kGoalMore * u : 0, rowsY = gy0 + in + l.headH + l.gap; // (the column of the two arrows: more rows over or under)
        for (int up = 1; up >= 0 && arrows > 0; --up)
            if (up ? first > 0 : first < most)
            {
                const float cx = cx1 - 5 * u, cy = up ? rowsY + 6 * u : rowsY + sh.rows * (l.rowH + l.gap) - l.gap - 6 * u, d = (up ? -1 : 1) * 4 * u;
                p.Line({{cx - 5 * u, cy - d}, {cx, cy + d}, {cx + 5 * u, cy - d}}, 1.5f, kFamGroup, 1);
                press(cx1 - arrows, cy - 12 * u, cx1 + in, cy + 12 * u, up ? kGoalUp : kGoalDown);
            }
        const float rowX1 = cx1 - arrows;
        for (int i = 0; i < sh.rows; ++i)
        {
            const int at = first + i;
            const GoalRow& r = g.rows[static_cast<size_t>(at)];
            const float ty = gy0 + in + l.headH + l.gap + i * (l.rowH + l.gap), lh = p.LineHeight(p.Px(px));
            const bool ready = !(r.ready.Has() && !r.ready.v), held = at == focus;
            if (held)
                p.Line({{cx0, ty + lh / 2 - 6 * u}, {cx0 + 9 * u, ty + lh / 2}, {cx0, ty + lh / 2 + 6 * u}, {cx0, ty + lh / 2 - 6 * u}}, 1.5f,
                       kFamGroup, 1);
            const float room = (k.goalW - kGoalMark - kGoalMore) * u, tx0 = cx0 + kGoalMark * u; // (as GoalLines counted them)
            float ly = ty;
            for (const std::wstring& s : r.word.Has() ? WordLines(p, {kRoleListRow}, Upper(r.word.v), px, room, room) : std::vector<std::wstring>(1))
                p.Word(tx0, ly, s, px, "la", held ? 1.0f : 0.86f, ready ? 0 : kGrey), ly += lh;
            for (const std::wstring& s : r.line.Has() ? WordLines(p, {kRoleListRow}, r.line.v, spx, room, room) : std::vector<std::wstring>())
                p.Word(tx0, ly, s, spx, "la", held && tab == 2 ? 1.0f : 0.75f, held && tab == 2 ? 10 + kFamGroup : kGrey), ly += p.LineHeight(p.Px(spx));
            if (tab != 1) // (the queue's lines say what runs: nothing to press)
                press(gx0, ty - l.gap / 2, rowX1, ty + l.rowH + l.gap / 2, kGoalRow + static_cast<uint32_t>(at));
        }
        const float fy = gy1 - in - l.footH;
        c.e.kept.rows.push_back({1, fy}); // (its keys go with its foot; the rows over them scroll at once)
        float x = cx0;
        auto foot = [&](int glyph, const wchar_t* key, const wchar_t* word) {
            const float from = x;
            Binding b;
            keys ? b.key.Set(key) : b.glyph.Set(glyph);
            x += BindChip(p, c.in, m, b, x, fy, true) + 6 * u;
            x += p.Word(x, fy + l.footH / 2, word, p.LabelPx(), "lm", 0.86f) + 18 * p.GroupU();
            return from;
        };
        if (tab == 0 || tab == 2)
            foot(kGlyphA, L"ENTER", tab == 0 ? L"DO NOW" : L"CHANGE");
        const float from = foot(kGlyphB, L"ESC", L"CLOSE");
        press(from - 9 * u, fy - gap / 2, x - 9 * u, gy1, kGoalClose);
        c.e.hits = presses;
        return;
    }
    case kElLbTop:
        PaintTop(c, k);
        return;
    default: // lbhints
        if (c.chrome)
            PaintLayer(c, k);
        return;
    }
}
} // namespace h2
