// HUD 2's ONE drawer of a button as the game's own picture over its name (the maintainer, 12 Dec 19:22: the original icons
// "with the name ... in a small row just under the icon. The icons themselves should be rendered in the HoloHUD design
// language"): the picture by Painter::Pic in the asset look (decided look.assets.holo, OW 1273; weap.icons.holo, OW 1298),
// never filled and no bed behind it (README_r10 1: the group chip's fill alone); the name in the type role "Icon name"
// (h2_paint.h kRoleIconName) under it. Its states (the icons plan, .flvibed\lane_scratch\icons\plan.md (c)): rest - the name
// at 0.86, the picture at 0.86 of the look's white; hover - both whole and the thin line under the name (the maneuver row's,
// h2_edges_man.cpp); current - the focus tone (h2_winkit.h InkOf kToneFocus: the group family) and the yellow bar under the
// name (the windows' tab, h2_winparts.cpp WinTabs); refused - the look toward the dark by 0.62 (the maneuver row's Refused).
// One measure for laying out and drawing (IconCellMeasure); the picture's path, its id and its name are the caller's (the
// model's facts: h2_frame.h IconPicture; the names: h2_buttonnames.h, short and small - the maintainer, 12 Dec 22:42 "A: short,
// small" -, the game's full words in the hover help). Its key's chip (the caller's drawer: a pad face or a key word) stands left
// of the name or under it (12 Dec 22:42: "Either to the left of the name, or below it"), the same in every cell of a row, by one
// rule: IconRowKey. The places: the mode bar (h2_edges_man.cpp); the docked windows' tabs (h2_winparts.cpp
// WinTabs: no keys); the pad's left-shoulder rows (h2_lb.cpp LayRow); tools\bench\flight\icon_study.cpp the study.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_paint.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace h2
{
enum IconState : int
{
    kIconRest = 0,
    kIconHover,
    kIconCurrent,
    kIconRefused,
    kIconEmpty, // (nothing behind it: far down)
    kIconStates
};
constexpr const char* kIconStateNames[kIconStates] = {"rest", "hover", "current", "refused", "empty"};
// where a cell's key chip stands (none: no key, or none shown)
enum IconKeyAt : int
{
    kKeyNone = 0,
    kKeyLeft,  // on the name's line, left of it, the two centred under the picture as one
    kKeyUnder, // under the name (and the current one's bar)
    kKeyLine,  // the key, the picture and the name beside each other on one line, the picture as high as the key: a list of cells, where a row has no room
};
// its measures (u): the picture's side, the name's size (its type role "Icon name"'s own smallest: the small row, under the
// floors), from the picture to the name, from the name's capital to the current one's bar, the bar, from the key's chip to the name
struct IconCellLook
{
    float pic = 30, name = kRoleLeastU[kRoleIconName], gap = 4, barDrop = 3, bar = 2, keyGap = 4;
    float unit = 0; // px a unit (0: the painter's)
};
// a cell with a button's sign: in the sign's unit, its name the size of the letters in it (Painter::LabelPx)
inline IconCellLook GroupCell(float unit)
{
    IconCellLook k;
    k.unit = unit, k.name = 17;
    return k;
}
inline IconCellLook GroupCell(const Painter& p) { return GroupCell(p.GroupU()); }
// a cell's extent from its parts (px): as wide as its picture or its name's line, as tall as the picture, the gap, the name's
// capital, the bar's drop and the bar (the room kept for the bar in every state: a row's cells stand level), and the key's
// chip: beside the name (the gap grown so the chip, centred on the capital, clears the picture) or under all of it
struct IconExtent
{
    float w = 0, h = 0;
    float nameGap = 0; // from the picture's foot to the name's capital
};
constexpr IconExtent IconCellExtent(float pic, float nameW, float gap, float capH, float drop, float bar, float keyW = 0, float keyH = 0, IconKeyAt key = kKeyNone,
                                    float keyGap = 0)
{
    // (a row's cells stand level: one with no key in a row of keys beside the names keeps the chip's room, `keyH` with no `keyW`)
    const bool left = key == kKeyLeft && keyW > 0, under = key == kKeyUnder && keyW > 0;
    const float line = left ? keyW + keyGap + nameW : nameW, w0 = under && keyW > line ? keyW : line;
    const float g = key == kKeyLeft && (keyH - capH) / 2 + keyGap / 2 > gap ? (keyH - capH) / 2 + keyGap / 2 : gap;
    const float foot = pic + g + capH + drop + bar, chipFoot = key == kKeyLeft ? pic + g + capH / 2 + keyH / 2 : 0;
    return {pic > w0 ? pic : w0, under ? foot + keyGap + keyH : (chipFoot > foot ? chipFoot : foot), g};
}
// a cell laid out with its top-left at (x0, y0) (px)
struct IconCellBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float pic = 0;                       // the picture's side
    float px = 0, nameW = 0;             // the name's size as asked (the painter's floor holds it: Painter::Px) and its width
    float capTop = 0, capH = 0;          // the name's capital: from its line's top, its height
    float gap = 0, drop = 0, bar = 0;    // (px; gap: from the picture's foot to the name's capital)
    IconKeyAt key = kKeyNone;
    float keyW = 0, keyH = 0, keyGap = 0; // its key's chip (px)
    float Cx() const { return (x0 + x1) / 2; }
    bool Line() const { return key == kKeyLine; }
    float PicCx() const { return Line() ? x0 + keyW + keyGap + pic / 2 : Cx(); }
    float PicCy() const { return Line() ? (y0 + y1) / 2 : y0 + pic / 2; }
    float NameCapTop() const { return Line() ? (y0 + y1 - capH) / 2 : y0 + pic + gap; }
    // the name's middle across (beside a chip: the chip and the name centred as one)
    float NameCx() const { return Line() ? x1 - nameW / 2 : key == kKeyLeft && keyW > 0 ? Cx() + (keyW + keyGap) / 2 : Cx(); }
    // the key chip's top-left (px); false: no chip
    bool KeyAt(float& x, float& y) const
    {
        if (key == kKeyNone || !(keyW > 0))
            return false;
        if (Line())
            x = x0, y = (y0 + y1 - keyH) / 2;
        else if (key == kKeyLeft)
            x = NameCx() - nameW / 2 - keyGap - keyW, y = NameCapTop() + capH / 2 - keyH / 2;
        else
            x = Cx() - keyW / 2, y = NameCapTop() + capH + drop + bar + keyGap;
        return true;
    }
};
IconCellBox IconCellMeasure(Painter& p, const IconCellLook& k, const std::wstring& name, float x0, float y0, float keyW = 0, float keyH = 0, IconKeyAt key = kKeyNone);
// THE rule of a row's key place (the maintainer, 12 Dec 22:42 "Either to the left of the name, or below it"): left of the names
// when the row's cells so measured, `air` px apart, fit `room` px in one line; else under them. Every row of icon cells asks it
struct IconRowCell
{
    std::wstring name;
    float keyW = 0, keyH = 0; // its key's chip (0: none)
};
IconKeyAt IconRowKey(Painter& p, const IconCellLook& k, const std::vector<IconRowCell>& cells, float air, float room);
// the cell drawn in its box; false: no picture (the name drawn alone, its place kept; `said` why, for the caller's report). `turn`: its
// picture turned that many degrees about its upright axis, as the game spins a bar's button under the pointer. The game's button is a
// flat card with the picture on it (4 points, no depth: DATA\INTERFACE\Baseside\*.3db), seen by the interface's camera: as wide as the
// turn's cosine, shown mirrored from behind (the game's own turn filmed, 21 Dec 2026), its near edge a little larger and its far one a
// little smaller (kCardHalf at the bar's depth). `pulse`: where the game's colour pulse of a button under the pointer stands, 0 .. 1 of
// its round (under 0: none): from the game's normal colour 87C3E0 to its grey B9B9B9 to its far colour F5EA52 and back (Freelancer.exe
// 0x561DA0; TabPulseRgb)
bool IconCell(Painter& p, const IconCellBox& b, int id, const Picture* pic, const std::wstring& name, IconState s, std::string* said = nullptr, float turn = 0,
              float pulse = -1);
// THE GAME'S COLOUR PULSE OF A BUTTON UNDER THE POINTER, the one part every tab row draws it by (the head's and a list's tabs through
// IconCell, the flight contact list's own filter row): its round (the game's blink clock, 0.3 s one way and 0.3 s back: UiBlinkPhase
// 0x59D570, its direction 0x59D560), where a clock `t` (s) stands in it (0 .. 1), the colour there (0xRRGGBB: the game's normal colour,
// its grey, its far colour, the grey, NnUiPulseBlendArgb 0x561DA0), which button pulses (the one under the pointer that is not the open
// one - the game's selected colour comes first - and has a picture), and the picture drawn (TabPic: Painter::Pic in `rgb`, `from` each
// layer's size before it for the caller's own touches); one that pulses is made that colour itself as the game's button is: its ink
// without Pic's share to white, its glow in it, its ink laid twice (its light rows let the lit tab under it through: measured in
// stills, 21 Dec 2026). False: not drawn
inline constexpr float kTabPulse = 0.6f;
float TabPulsePhase(double t);
uint32_t TabPulseRgb(float phase);
inline bool TabPulses(bool hand, bool open, bool picture) { return hand && !open && picture; }
bool TabPic(Painter& q, int id, const Picture* pic, float cx, float cy, float size, int fam, const uint32_t* rgb, bool pulsing, size_t* from);
} // namespace h2
