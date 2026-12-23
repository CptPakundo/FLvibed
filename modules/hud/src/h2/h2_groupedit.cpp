// The weapon groups' editor in the weapons box's drawer: h2_groupedit.h.
#include "h2_groupedit.h"

#include "h2_buttons.h"
#include "h2_kinds.h"
#include "h2_panels_kit.h" // (WidthAs, WidestWord)
#include "h2_winkit.h"     // (WinBar)
#include "ui/padboxes.h"   // (kGroupsShown)

#include <algorithm>
#include <cmath>

namespace h2
{
using namespace panelkit;
namespace
{
// (u; the weapons box's own size for a gun's name: h2_panels_weapons.cpp kWeapRow)
constexpr float kName = 24;
constexpr float kPad = 12, kBetween = 18, kUnder = 6, kChipGap = 5, kDigitGap = 6, kNameMost = 210;
constexpr int kGroups = padboxes::kGroupsShown;
constexpr int kGrey = 10 + kFamKeyGrey; // (h2_lb.cpp's secondary words)
struct Press
{
    int glyph, also; // (h2_buttons.h; -1: none)
    const wchar_t* word;
};
constexpr Press kPresses[] = {{buttons::kA, -1, L"ON / OFF"}, {buttons::kDU, buttons::kDD, L"WEAPON"}, {buttons::kB, -1, L"DONE"}};
constexpr int kControls = 1 + static_cast<int>(sizeof kPresses / sizeof kPresses[0]); // (the groups' line, then the presses)

bool Yes(const Fact<bool>& f) { return f.Has() && f.v; }
float Button(Painter& p, const Model& m, int glyph, float x, float mid, bool draw)
{
    ButtonFace f;
    return glyph >= 0 && PadFace(glyph, m.input.family, f) ? p.Face(x, mid - p.SignH() / 2, f, draw) : 0;
}
// a group's number (Painter::GroupMark), dimmed while no gun is in it
float Digit(Painter& p, int group, bool held, bool guns, float x, float mid, bool draw)
{
    RoleAs vo(p, kRoleGroupDigit);
    if (draw)
        p.GroupMark(x + p.GroupW() / 2, mid, group, held, held || guns ? 1.0f : 0.5f);
    return p.GroupW();
}
// "[LB] 1 2 3 [RB]": its width
float GroupsLine(Painter& p, const Model& m, float x, float mid, bool draw)
{
    const float u = p.GroupU();
    const GroupEdit& e = m.pad.groupEdit;
    const float from = x;
    x += Button(p, m, buttons::kLB, x, mid, draw) + 2 * kChipGap * u;
    for (int g = 1; g <= kGroups; ++g)
        x += Digit(p, g, e.group.Has() && e.group.v == g, !e.with.Has() || !e.with.v || (e.with.v >> (g - 1) & 1), x, mid, draw) + (g < kGroups ? kDigitGap : 2 * kChipGap) * u;
    return x + Button(p, m, buttons::kRB, x, mid, draw) - from;
}
float PressLine(Painter& p, const Model& m, const Press& a, float x, float mid, bool draw)
{
    const float u = p.GroupU();
    const float from = x;
    for (const int g : {a.glyph, a.also})
        if (const float w = Button(p, m, GroupsButton(m.pad.groupEdit, g), x, mid, draw); w > 0)
            x += w + kChipGap * u;
    return x + (draw ? p.Word(x, mid, a.word, p.LabelPx(), "lm", 1) : p.Width(a.word, p.LabelPx())) - from;
}
float ControlLine(Painter& p, const Model& m, int i, float x, float mid, bool draw)
{
    return i == 0 ? GroupsLine(p, m, x, mid, draw) : PressLine(p, m, kPresses[i - 1], x, mid, draw);
}
float TickSide(const Painter& p) { return roundf(0.8f * p.SignH()); }
constexpr const wchar_t* kNoGuns = L"No guns mounted";
std::wstring NameOf(const GroupGun& g) { return g.name.Has() && !g.name.v.empty() ? g.name.v : std::wstring(L"Gun"); }
// the guns' names, each whole: past its room it goes on under itself (WordLines, as in the weapons box's rows)
struct Names
{
    std::vector<std::vector<std::wstring>> lines;
    float w = 0, more = 0; // the widest line; from a line to the next one of the same name
    float Under(int i) const { return static_cast<float>(lines[static_cast<size_t>(i)].size() - 1) * more; } // (a name's height past its first line)
};
Names NamesOf(Painter& p, const GroupEdit& e, float u)
{
    Names n;
    const float px = kName * u;
    float room = kNameMost * u;
    for (const GroupGun& g : e.guns) // (no word is broken)
        room = std::max(room, WidestWord(p, kRoleGunRow, NameOf(g), px) + 1);
    for (const GroupGun& g : e.guns)
    {
        n.lines.push_back(WordLines(p, {kRoleGunRow}, NameOf(g), px, room, room));
        if (n.lines.back().empty())
            n.lines.back().emplace_back();
        for (const std::wstring& s : n.lines.back())
            n.w = std::max(n.w, WidthAs(p, kRoleGunRow, s, px));
    }
    n.more = LineStep(p, kRoleGunRow, px);
    return n;
}

struct Sizes
{
    float control = 0, gun = 0; // the words' width, the list's (every gun's name in it, so it keeps it while the list goes)
    float bar = 0;              // the position bar's room (0: every gun is in sight)
    float line = 0;             // a line's height, the room to the next with it
    float more = 0;             // the names' further lines, the most any guns in sight together have (the drawer keeps its size while the list goes)
    float w = 0, h = 0, all = 0; // (all: the height its lines take)
};
// `rows` of guns, `under` the words or beside them
Sizes SizesOf(Painter& p, const Model& m, const Names& names, float u, int rows, bool under)
{
    Sizes s;
    const GroupEdit& e = m.pad.groupEdit;
    const int guns = static_cast<int>(e.guns.size()), sight = std::min(guns, rows);
    s.bar = guns > rows ? kBarU * u : 0;
    for (int i = 0; i < kControls; ++i)
        s.control = std::max(s.control, ControlLine(p, m, i, 0, 0, false));
    s.gun = guns ? TickSide(p) + 2 * kChipGap * u + names.w : WidthAs(p, kRoleGunRow, kNoGuns, kName * u);
    for (int from = 0; from + sight <= guns; ++from)
    {
        float more = 0;
        for (int i = from; i < from + sight; ++i)
            more += names.Under(i);
        s.more = std::max(s.more, more);
    }
    s.gun += 2 * kChipGap * u; // (the mark round the one in hand)
    {
        RoleAs vo(p, kRoleGunRow);
        s.line = std::max(p.SignH(), p.LineHeight(p.Px(kName * u))) + PanelGaps(p, u).row;
    }
    s.w = (under ? std::max(s.control, s.gun + s.bar) : s.control + kBetween * u + s.gun + s.bar) + 2 * kPad * u;
    const float words = static_cast<float>(kControls) * s.line, list = static_cast<float>(rows) * s.line + s.more;
    s.all = (under ? words + kUnder * u + list : std::max(words, list)) - PanelGaps(p, u).row;
    s.h = s.all + 2 * PanelGaps(p, u).inset;
    return s;
}
// the box of a gun, ticked while it is in the group (two strokes, as a setting's: h2_keylist.cpp kSetOn)
void Tick(Painter& p, float x, float y, float w, bool on, float tier)
{
    const float u = p.U();
    p.Ring(p.CutBox(x, y, x + w, y + w, 3), 1.2f, on ? kFamGroup : kFamKeyGrey, 0.8f * tier);
    if (!on)
        return;
    const float s = std::max(1.5f, 1.6f * u), x0 = x + 0.22f * w, y0 = y + 0.52f * w, x1 = x + 0.43f * w, y1 = y + 0.74f * w, x2 = x + 0.8f * w, y2 = y + 0.27f * w;
    p.Fill({{x0, y0 - s}, {x1, y1 - s}, {x1, y1 + s}, {x0, y0 + s}}, kFamGroup, 0, tier, p.Out().v[kLInk]);
    p.Fill({{x1, y1 - s}, {x2, y2 - s}, {x2, y2 + s}, {x1, y1 + s}}, kFamGroup, 0, tier, p.Out().v[kLInk]);
}
} // namespace

bool GroupsOpen(const Model& m) { return Yes(m.pad.groupEdit.open); }

DrawerSeat GroupsSeat(Painter& p, const Model& m, float u, const DrawerBox& b)
{
    const int guns = std::max(1, static_cast<int>(m.pad.groupEdit.guns.size())); // (none: the line that says so)
    const Names names = NamesOf(p, m.pad.groupEdit, u);
    const auto seat = [&](int rows, bool under) {
        const Sizes s = SizesOf(p, m, names, u, rows, under);
        DrawerSeat d = SeatDrawer(b, ceilf(s.w), ceilf(s.h), kDrawerJoint * u);
        d.rows = rows, d.under = under;
        return d;
    };
    const DrawerSeat beside = seat(kControls, false);
    // (under the words, as many as there is room for, where that covers less: never over the box's top, never fewer than the gun in hand and
    // its two neighbours, and none hidden that is in sight beside the words)
    for (int rows = guns; rows >= (guns > kControls ? 3 : guns); --rows)
        if (const DrawerSeat d = seat(rows, true); !(d.rise > 0))
            return d.left < beside.left ? d : beside;
    return beside;
}

void GroupsKeys(const Model& m, Hash& k)
{
    const GroupEdit& e = m.pad.groupEdit;
    k.Fact(e.open);
    if (!GroupsOpen(m))
        return;
    k.Fact(e.group).Fact(e.with).Fact(e.focus).Fact(e.accept).Fact(e.back).Fact(m.input.family);
    for (const GroupGun& g : e.guns)
        k.Fact(g.name).Fact(g.on).Fact(g.can);
}

void GroupsBand(Ctx& c, float x0, float y0, float x1, float y1)
{
    if (!c.chrome || !GroupsOpen(c.m))
        return;
    Painter& p = c.p;
    const Model& m = c.m;
    const GroupEdit& e = m.pad.groupEdit;
    const float u = c.u;
    const int rows = std::max(1, c.e.seat.rows);
    const bool under = c.e.seat.under;
    const Names names = NamesOf(p, e, u);
    const Sizes s = SizesOf(p, m, names, u, rows, under);
    const int guns = static_cast<int>(e.guns.size()), from = GunsFrom(guns, rows, e.focus.Has() ? e.focus.v : 0);
    const float top = roundf((y0 + y1 - s.all) / 2), half = (s.line - PanelGaps(p, u).row) / 2;
    const auto mid = [&](int line) { return top + half + static_cast<float>(line) * s.line; };
    float x = roundf((x0 + x1 - s.w) / 2 + kPad * u);
    for (int i = 0; i < kControls; ++i)
        ControlLine(p, m, i, x, mid(i), true);
    if (!under)
        x += s.control + kBetween * u;
    float gy = mid(under ? kControls : 0) + (under ? kUnder * u : 0); // (a gun's first line's middle, from the first one down)
    if (s.bar > 0)
        WinBar(p, roundf(under ? x + s.w - 2 * kPad * u : x + s.gun + s.bar), roundf(gy - half), roundf(gy + static_cast<float>(rows - 1) * s.line + s.more + half), static_cast<float>(from), static_cast<float>(rows), static_cast<float>(guns), static_cast<float>(guns - rows));
    RoleAs vo(p, kRoleGunRow);
    if (!guns)
        p.Word(x, gy, kNoGuns, kName * u, "lm", 0.75f, kGrey);
    for (int i = from; i < std::min(guns, from + rows); ++i)
    {
        const GroupGun& g = e.guns[static_cast<size_t>(i)];
        const float gx = x, side = TickSide(p), more = names.Under(i);
        const bool on = Yes(g.on), can = !(g.can.Has() && !g.can.v), hand = e.focus.Has() && e.focus.v == i;
        const float tier = can ? 1.0f : 0.4f;
        if (hand)
        {
            const float up = roundf(half + PanelGaps(p, u).row / 2 - 1);
            const std::vector<P> round = p.CutBox(gx - kChipGap * u, gy - up, gx + s.gun - 2 * kChipGap * u + kChipGap * u, gy + more + up, 4);
            HandLight(p, round, 1.7f * u, 0.7f), p.Ring(round, 1.7f, kFamGroup, 0.9f); // (the panel's own ground in it, its name in the yellow: h2_winkit.h InHand's rule)
        }
        Tick(p, gx, roundf(gy - side / 2), side, on, tier);
        float y = gy;
        for (const std::wstring& line : names.lines[static_cast<size_t>(i)])
            p.Word(gx + side + 2 * kChipGap * u, y, line, kName * u, "lm", hand ? 1.0f : on ? 0.95f * tier : 0.65f * tier, !can ? kGrey : hand ? 10 + kFamGroup : 0), y += names.more;
        gy += s.line + more;
    }
    c.e.drew.push_back("the weapon groups' editor in the weapons box's drawer: " + std::to_string(guns) + " guns" + (guns > rows ? ", " + std::to_string(rows) + " in sight from the " + std::to_string(from + 1) + ". on" : ""));
}
} // namespace h2
