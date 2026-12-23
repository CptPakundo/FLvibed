// The layout sweep's checker (offline unit A, the audit's 157A plan item 2): one laid-out frame's drawn items (the draw
// kit's lint recorder, hud2_kit.h Drawn, through FromDrawn) and the keep-outs other owners hold in that frame in; findings
// (rule, severity, the items' indices and rects, a short reason) out. The sweep runs it over every screen size, HUD size,
// device form, state and longest real text; this file only judges one frame. Pure: no game call, no globals, no device,
// so tests\unit\hud2_sweep_test.cpp runs the code the sweep runs.
//
// An item's owner is its tag's first word ("card.icons" -> "card"): the part that drew it. The rules, all FAIL but the last:
//  overlap   two visible items of different owners whose boxes overlap (touching is fine). Same-owner items may nest or
//            overlap (a plate and its text; the owner's own spacing is hud2_lint.h panel.overlap's).
//  keepout   a visible item over a keep-out another owner holds (winplates' keep-outs, hud2_layout.h Reserved, StepOut holes).
//  cut       a text cut with the fit rule's ellipsis (Drawn::cut 'E') outside a RecAllow(kMayCut) scope; a marquee ('M')
//            is an allowed cut by design (core\game\marquee.h).
//  offscreen any part of a visible item outside the screen.
//  margin    any part outside the frame's margin, when the frame names one (the pages' and the map's deck margin).
//  floor     text or a keycap's name under the legibility floor (core\ui_meta.h kTextFloorPx, the kit's clamp).
//  untagged  an item with no tag: nobody owns it, so no rule above can judge it - the sweep fails closed.
//  badbox    an item whose box is not finite (NaN, infinity) or inverted (x1 < x0, y1 < y0): no rule above can judge it.
//  titlesafe (WARN) a visible item outside title-safe (core\ui_meta.h kTitleSafe), when the frame asks (the flight HUD).
// kMayOverlap (RecAllow with an owner) lets an item overlap that owner's items and keep-outs; either side's declaration
// counts. Units: pixels of the back buffer.
#pragma once
#include "common.h"
#include "ui_meta.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace hud2sweep
{
constexpr float kTextFloorPx = uimeta::hud2p::kTextFloorPx;
constexpr float kTitleSafe = uimeta::hud2p::kTitleSafe;
constexpr float kEdgePx = 0.5f;        // sub-pixel tolerance: a box ending on an edge, or touching another, passes
constexpr float kVisibleAlpha = 0.10f; // a fade under 10 % is not on screen yet (hud2_lint.h kVisibleAlpha's choice)
constexpr int kMayCut = 1, kMayOverlap = 2; // hud2_kit.h RecAllow's flags (the test pins them equal)

struct Rect
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
struct Item
{
    char kind = 'S'; // hud2_kit.h Drawn::kind
    Rect box;
    float size = 0;  // text / a keycap's name: the em in px
    float alpha = 1; // as drawn
    std::string tag; // RecordTag's ("" = untagged)
    std::wstring text;
    char cut = 0;   // Drawn::cut: 'E' ellipsis, 'M' marquee, 0 whole
    int allow = 0;  // RecAllow's flags
    std::string allowOwner; // kMayOverlap's owner
};
struct KeepOut
{
    std::string owner; // who holds it
    Rect box;
};
struct Frame
{
    float W = 0, H = 0;
    float margin = -1;      // px from every edge; < 0 = the frame has no margin rule
    bool titleSafe = false; // WARN outside title-safe (the flight HUD)
    std::vector<Item> items;
    std::vector<KeepOut> keeps;
};

enum class Rule
{
    Overlap,
    KeepOut,
    Cut,
    OffScreen,
    Margin,
    Floor,
    Untagged,
    TitleSafe,
    BadBox,
};
inline const char* RuleName(Rule r)
{
    switch (r)
    {
    case Rule::Overlap: return "overlap";
    case Rule::KeepOut: return "keepout";
    case Rule::Cut: return "cut";
    case Rule::OffScreen: return "offscreen";
    case Rule::Margin: return "margin";
    case Rule::Floor: return "floor";
    case Rule::Untagged: return "untagged";
    case Rule::TitleSafe: return "titlesafe";
    case Rule::BadBox: return "badbox";
    }
    return "?";
}
struct Finding
{
    Rule rule = Rule::Overlap;
    bool warn = false;
    int a = -1, b = -1; // item indices (b: the second item; -1 none)
    int keep = -1;      // keepout: the keep-out's index
    Rect ra, rb;        // a's box; b's box or the keep-out's
    std::string what;   // a short reason with the owners / tags
};
struct Result
{
    std::vector<Finding> findings;
    int fails = 0, warns = 0;
    bool Pass() const { return fails == 0; }
};

inline std::string OwnerOf(const std::string& tag) { return tag.substr(0, tag.find('.')); }

// The kit's record as an item (a template so this header needs no kit: hud2kit::Drawn or any struct with its fields).
template <class D> Item FromDrawn(const D& d)
{
    Item it;
    it.kind = d.kind, it.box = {d.x0, d.y0, d.x1, d.y1}, it.size = d.size, it.alpha = d.alpha;
    it.tag = d.tag ? d.tag : "", it.text = d.text, it.cut = d.cut, it.allow = d.allow;
    it.allowOwner = d.allowOwner ? d.allowOwner : "";
    return it;
}

// A box no other rule can judge: a coordinate not finite (NaN, infinity) or an edge past its opposite (x1 < x0, y1 < y0).
inline bool Bad(const Rect& r)
{
    return !std::isfinite(r.x0) || !std::isfinite(r.y0) || !std::isfinite(r.x1) || !std::isfinite(r.y1) || r.x1 < r.x0 || r.y1 < r.y0;
}
inline bool Overlaps(const Rect& a, const Rect& b)
{
    return std::min(a.x1, b.x1) - std::max(a.x0, b.x0) > kEdgePx && std::min(a.y1, b.y1) - std::max(a.y0, b.y0) > kEdgePx;
}
inline bool Outside(const Rect& r, float x0, float y0, float x1, float y1)
{
    return r.x0 < x0 - kEdgePx || r.y0 < y0 - kEdgePx || r.x1 > x1 + kEdgePx || r.y1 > y1 + kEdgePx;
}
// Does `it` declare that it may overlap `owner`?
inline bool MayOverlap(const Item& it, const std::string& owner)
{
    return (it.allow & kMayOverlap) && !owner.empty() && it.allowOwner == owner;
}

inline Result Check(const Frame& f)
{
    Result r;
    auto add = [&](Rule rule, bool warn, int a, int b, int keep, const Rect& ra, const Rect& rb, std::string what)
    {
        Finding x;
        x.rule = rule, x.warn = warn, x.a = a, x.b = b, x.keep = keep, x.ra = ra, x.rb = rb, x.what = std::move(what);
        r.findings.push_back(std::move(x));
        (warn ? r.warns : r.fails) += 1;
    };
    const int n = static_cast<int>(f.items.size());
    std::vector<std::string> owner(n);
    for (int i = 0; i < n; ++i)
        owner[i] = OwnerOf(f.items[i].tag);
    const float sx = (1 - kTitleSafe) * 0.5f * f.W, sy = (1 - kTitleSafe) * 0.5f * f.H;
    for (int i = 0; i < n; ++i)
    {
        const Item& it = f.items[i];
        if (it.tag.empty()) // (fails closed: even a transparent one - nobody owns it)
            add(Rule::Untagged, false, i, -1, -1, it.box, {}, "an item with no tag");
        if (Bad(it.box)) // (fails closed: even a transparent one; no other rule judges it, std::min / max would order a NaN either way)
        {
            add(Rule::BadBox, false, i, -1, -1, it.box, {}, it.tag + ": a box not finite or inverted");
            continue;
        }
        if (it.alpha < kVisibleAlpha)
            continue;
        if (it.kind == 'T' && it.cut == 'E' && !(it.allow & kMayCut))
            add(Rule::Cut, false, i, -1, -1, it.box, {}, it.tag + ": cut with an ellipsis, no RecAllow(kMayCut)");
        if ((it.kind == 'T' || it.kind == 'K') && it.size < kTextFloorPx - 0.01f)
            add(Rule::Floor, false, i, -1, -1, it.box, {}, it.tag + ": text under the floor");
        if (Outside(it.box, 0, 0, f.W, f.H))
            add(Rule::OffScreen, false, i, -1, -1, it.box, {}, it.tag + ": outside the screen");
        else if (f.margin >= 0 && Outside(it.box, f.margin, f.margin, f.W - f.margin, f.H - f.margin))
            add(Rule::Margin, false, i, -1, -1, it.box, {}, it.tag + ": outside the margin");
        if (f.titleSafe && Outside(it.box, sx, sy, f.W - sx, f.H - sy))
            add(Rule::TitleSafe, true, i, -1, -1, it.box, {}, it.tag + ": outside title-safe");
        for (int j = i + 1; j < n; ++j)
        {
            const Item& o = f.items[j];
            if (o.alpha < kVisibleAlpha || owner[i] == owner[j] || o.tag.empty() || it.tag.empty() || Bad(o.box))
                continue;
            if (Overlaps(it.box, o.box) && !MayOverlap(it, owner[j]) && !MayOverlap(o, owner[i]))
                add(Rule::Overlap, false, i, j, -1, it.box, o.box, it.tag + " over " + o.tag);
        }
        for (int k = 0; k < static_cast<int>(f.keeps.size()); ++k)
        {
            const KeepOut& ko = f.keeps[k];
            if (ko.owner != owner[i] && Overlaps(it.box, ko.box) && !MayOverlap(it, ko.owner))
                add(Rule::KeepOut, false, i, -1, k, it.box, ko.box, it.tag + " in " + ko.owner + "'s keep-out");
        }
    }
    return r;
}

// One line per finding: "FAIL overlap legend.rule over layers.card [x0,y0-x1,y1] [x0,y0-x1,y1]"; then the verdict.
inline std::string Format(const Result& r)
{
    std::string o;
    auto box = [](const Rect& b)
    {
        char s[96];
        snprintf(s, sizeof s, " [%.0f,%.0f-%.0f,%.0f]", b.x0, b.y0, b.x1, b.y1);
        return std::string(s);
    };
    for (const Finding& x : r.findings)
        o += std::string(x.warn ? "WARN " : "FAIL ") + RuleName(x.rule) + " " + x.what + box(x.ra) +
             (x.b >= 0 || x.keep >= 0 ? box(x.rb) : "") + "\n";
    o += r.fails ? "verdict FAIL" : r.warns ? "verdict WARN" : "verdict PASS";
    return o;
}
} // namespace hud2sweep
